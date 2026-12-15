/*
 * Copyright (c) 2026 Samsung Electronics Co., Ltd.
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 * http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 *
 */

#include "web-engine-lwe-backend.h"
#include "web-engine-lwe-context.h"
#include "web-engine-lwe-cookie-manager.h"
#include "web-engine-lwe.h"

#include <LWEWebView.h>
#include <dali/devel-api/adaptor-framework/lifecycle-controller.h>
#include <dali/extension-api/adaptor-framework/event-thread-callback.h>
#include <dali/integration-api/debug.h>
#include <dali/public-api/signals/callback.h>
#include <dali/public-api/signals/slot-delegate.h>
#include "../../web-engine-common/web-engine-arguments.h"

namespace DALI_NAMESPACE
{
namespace Plugin
{
namespace
{
class LweRuntime
{
public:
  LweRuntime()
  : mDelegate(this)
  {
  }
  WebEngineArguments                                    arguments;
  WebEngineLweContext                                   context;
  WebEngineLweCookieManager                             cookies;
  bool                                                  available   = false;
  bool                                                  ownsEngine  = false;
  bool                                                  terminating = false;
  uint32_t                                              views       = 0u;
  SlotDelegate<LweRuntime>                              mDelegate;
  std::unique_ptr<Dali::Extension::EventThreadCallback> finalizeTrigger;

  void FinalizeIfIdle()
  {
    if(views == 0u && available)
    {
      Finalize();
    }
  }

  void Terminate()
  {
    terminating = true;
    WebEngineLwe::DestroyAllViews();
    finalizeTrigger.reset();
    Finalize();
  }

  void Finalize()
  {
    available = false;
    if(ownsEngine && LWE::LWE::IsInitialized())
    {
      LWE::LWE::Finalize();
    }
    ownsEngine = false;
  }
};
LweRuntime& Runtime()
{
  static LweRuntime runtime;
  return runtime;
}
WebEngineArgumentsResult StoreArguments(uint32_t argc, const char* const* argv)
{
  return Runtime().arguments.Store(argc, argv);
}
void ReadArguments(uint32_t* argc, const char* const** argv)
{
  Runtime().arguments.Read(argc, argv);
}
void* DefaultProfile()
{
  return InitializeWebEngineLwe() ? &Runtime() : nullptr;
}
void* CreateProfile(bool, const char*)
{
  // Not implemented: LWE has no independent named/incognito profile or injected-bundle connection.
  DALI_LOG_ERROR("LWE does not support independent named contexts, incognito or injected bundles\n");
  return nullptr;
}
void DestroyProfile(void*)
{
}
WebEngineContext* ProfileContext(void*)
{
  return InitializeWebEngineLwe() ? &Runtime().context : nullptr;
}
WebEngineCookieManager* ProfileCookies(void*)
{
  return InitializeWebEngineLwe() ? &Runtime().cookies : nullptr;
}
bool CreateView(WebEnginePlugin* plugin, void* profile, uint32_t width, uint32_t height)
{
  return profile == &Runtime() && static_cast<WebEngineLwe*>(plugin)->CreateDefaultView(width, height);
}
WebEngineDirectRenderingSessionPtr CreateDirectRenderingView(WebEnginePlugin*, void*, uint32_t, uint32_t)
{
  // Not implemented: the native backend has no profile-aware external-target rendering connection.
  return {};
}
const WebEngineProfileApi profileApi{1, sizeof(WebEngineProfileApi), StoreArguments, ReadArguments, InitializeWebEngineLwe,
                                     DefaultProfile, CreateProfile, DestroyProfile, ProfileContext, ProfileCookies, CreateView, CreateDirectRenderingView};
} //namespace

bool InitializeWebEngineLwe()
{
  auto& runtime = Runtime();
  if(runtime.terminating)
  {
    return false;
  }
  if(runtime.available)
  {
    return true;
  }
  if(!runtime.arguments.started)
  {
    runtime.arguments.PrepareNative(false);
    runtime.arguments.started = true;
  }
  const bool wasInitialized = LWE::LWE::IsInitialized();
  runtime.available         = InitializeWebEngineLweBackend(runtime.arguments.Count(), runtime.arguments.Data());
  runtime.ownsEngine        = runtime.available && !wasInitialized;
  if(runtime.available && !runtime.finalizeTrigger)
  {
    runtime.finalizeTrigger = std::make_unique<Dali::Extension::EventThreadCallback>(Dali::Callback<void()>::New(&runtime, &LweRuntime::FinalizeIfIdle));
    Dali::LifecycleController::Get().TerminateSignal().Connect(runtime.mDelegate, &LweRuntime::Terminate);
  }
  return runtime.available;
}

bool AcquireWebEngineLwe()
{
  if(!InitializeWebEngineLwe())
  {
    return false;
  }
  ++Runtime().views;
  return true;
}

void ReleaseWebEngineLwe()
{
  auto& runtime = Runtime();
  if(--runtime.views == 0u && !runtime.terminating)
  {
    // The last view can be destroyed from a callback on the LWE stack.
    // Unload only after returning to the DALi event loop.
    runtime.finalizeTrigger->Trigger();
  }
}
} // namespace Plugin
} // namespace DALI_NAMESPACE

extern "C" DALI_EXPORT_API Dali::WebEnginePlugin* CreateWebEnginePlugin()
{
  return new Dali::Plugin::WebEngineLwe(Dali::Plugin::CreateWebEngineLweBackend());
}

extern "C" DALI_EXPORT_API void DestroyWebEnginePlugin(Dali::WebEnginePlugin* plugin)
{
  delete plugin;
}

// LWE has a single context. The legacy entry points have always returned it
// for incognito queries too, and DALi Toolkit (NUI) callers rely on that.
extern "C" DALI_EXPORT_API Dali::WebEngineContext* GetWebEngineContext(bool /*incognito*/)
{
  return Dali::Plugin::ProfileContext(nullptr);
}

extern "C" DALI_EXPORT_API Dali::WebEngineCookieManager* GetWebEngineCookieManager(bool /*incognito*/)
{
  return Dali::Plugin::ProfileCookies(nullptr);
}

extern "C" DALI_EXPORT_API const Dali::WebEngineProfileApi* GetWebEngineProfileApi(uint32_t version)
{
  return version == 1 ? &Dali::Plugin::profileApi : nullptr;
}
