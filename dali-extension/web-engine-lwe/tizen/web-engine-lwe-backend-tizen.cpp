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

#include "web-engine-lwe-backend-tizen.h"

#include <LWEWebView.h>

#include <dali/devel-api/adaptor-framework/application-devel.h>
#include <dali/integration-api/adaptor-framework/adaptor.h>
#include <dali/integration-api/debug.h>
#include <dali/public-api/adaptor-framework/native-image.h>
#include <dali/public-api/object/any.h>
#include <dali/public-api/signals/callback.h>

#include <tbm_dummy_display.h>
#include <vconf/vconf.h>

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <unordered_map>
#include <utility>

namespace DALI_NAMESPACE
{
namespace Plugin
{
namespace
{
#ifndef OVER_TIZEN_VERSION_9
#define DB_NAME_LOCAL_STORAGE "LWE_localStorage.db"
#define DB_NAME_COOKIES "LWE_Cookies.db"
#define DB_NAME_CACHE "LWE_Cache.db"

class MutexLocker
{
public:
  explicit MutexLocker(pthread_mutex_t& mutex)
  : mMutex(mutex)
  {
    pthread_mutex_lock(&mMutex);
  }

  ~MutexLocker()
  {
    pthread_mutex_unlock(&mMutex);
  }

private:
  pthread_mutex_t& mMutex;
};
#endif

constexpr int               TBM_SURFACE_QUEUE_LENGTH = 3;
PFNEGLCREATESYNCKHRPROC     gEglCreateSyncKHR        = nullptr;
PFNEGLDESTROYSYNCKHRPROC    gEglDestroySyncKHR       = nullptr;
PFNEGLCLIENTWAITSYNCKHRPROC gEglClientWaitSyncKHR    = nullptr;

// DALi's render thread releases buffers, and a queue can outlive the backend
// that registered for its release notification (the WebView's visual holds the
// queue until it is replaced). The notification carries an id rather than the
// backend, and an id found here is still registered.
std::mutex                                                           gReleaseNotifierMutex;
std::unordered_map<uintptr_t, Dali::Extension::EventThreadCallback*> gReleaseNotifiers;
uintptr_t                                                            gNextReleaseNotifierId = 1u;

void OnTbmSurfaceDequeuable(tbm_surface_queue_h, void* data)
{
  std::lock_guard<std::mutex> lock(gReleaseNotifierMutex);
  auto                        iter = gReleaseNotifiers.find(reinterpret_cast<uintptr_t>(data));
  if(iter != gReleaseNotifiers.end())
  {
    iter->second->Trigger();
  }
}

std::string GetLanguage()
{
  char* language = vconf_get_str(VCONFKEY_LANGSET);
  if(!language)
  {
    DALI_LOG_ERROR("WebEngineLwe: failed to get VCONFKEY_LANGSET\n");
    return {};
  }

  std::string result(language);
  free(language);
  return result;
}

std::string GetTimezone()
{
  char* timezone = vconf_get_str(VCONFKEY_SETAPPL_TIMEZONE_ID);
  if(!timezone)
  {
    DALI_LOG_ERROR("WebEngineLwe: failed to get VCONFKEY_SETAPPL_TIMEZONE_ID\n");
    return {};
  }

  std::string result(timezone);
  free(timezone);
  return result;
}

/**
 * @brief Creates the native image the web engine renders into.
 * LWE renders pre-multiplied colors, so the image declares it.
 */
Dali::NativeImagePtr CreateNativeImage()
{
  Dali::NativeImagePtr nativeImage = Dali::NativeImage::New(0u, 0u, Dali::NativeImage::COLOR_DEPTH_DEFAULT);
  if(nativeImage)
  {
    nativeImage->SetAlphaPreMultiplied(true);
  }
  return nativeImage;
}
} // unnamed namespace

WebEngineLweBackendTizen::WebEngineLweBackendTizen()
#ifndef OVER_TIZEN_VERSION_9
: mOutputWidth(0u),
  mOutputHeight(0u),
  mOutputStride(0u),
  mOutputBuffer(nullptr),
  mTbmSurface(nullptr),
  mUpdateBufferTrigger(Dali::Callback<void()>::New(this, &WebEngineLweBackendTizen::LegacyUpdateBuffer)),
  mWebContainer(nullptr),
#else
: mWebContainer(nullptr),
#endif
  mNativeImage(CreateNativeImage()),
  mNativeDisplay(nullptr),
  mEglDisplay(EGL_NO_DISPLAY),
  mEglConfig(nullptr),
  mEglSurface(EGL_NO_SURFACE),
  mEglContext(EGL_NO_CONTEXT),
  mTbmQueue(nullptr),
  mReleaseNotifierId(0u),
  mBufferWaitConnections(),
  mBufferWaitTimer(),
  mRenderingWaitsForBuffer(false),
  mLweRenderingRequested(false),
  mInIdleState(false),
  mIdleReleasePending(false),
  mDestroying(false)
{
#ifndef OVER_TIZEN_VERSION_9
  pthread_mutex_init(&mOutputBufferMutex, nullptr);
#endif
}

WebEngineLweBackendTizen::~WebEngineLweBackendTizen()
{
  Destroy();
#ifndef OVER_TIZEN_VERSION_9
  pthread_mutex_destroy(&mOutputBufferMutex);
#endif
}

bool InitializeWebEngineLweBackend(uint32_t argc, char** argv)
{
  if(LWE::LWE::IsInitialized())
  {
    return true;
  }
#ifdef OVER_TIZEN_VERSION_9
  for(uint32_t index = 0u; index < argc; ++index)
  {
    if(argv[index])
    {
      if(std::strstr(argv[index], "--prefer-updated-version"))
      {
        LWE::LWE::SetVersionPreference(true);
      }
      else if(std::strstr(argv[index], "--prefer-platform-version"))
      {
        LWE::LWE::SetVersionPreference(false);
      }
    }
  }
#else
  (void)argc;
  (void)argv;
#endif
  if(!LWE::LWE::IsInitialized())
  {
    const std::string dataPath = Dali::DevelApplication::GetDataPath();
#ifdef OVER_TIZEN_VERSION_9
    LWE::LWE::Initialize((dataPath + "/StarFishStorage").c_str());
#else
    LWE::LWE::Initialize((dataPath + DB_NAME_LOCAL_STORAGE).c_str(),
                         (dataPath + DB_NAME_COOKIES).c_str(),
                         (dataPath + DB_NAME_CACHE).c_str());
#endif
  }
  return LWE::LWE::IsInitialized();
}

LWE::WebContainer* WebEngineLweBackendTizen::Create(uint32_t width, uint32_t height, uint32_t argc, char** argv)
{
  (void)argc;
  (void)argv;
  return Create(width, height, GetLanguage(), GetTimezone());
}

LWE::WebContainer* WebEngineLweBackendTizen::Create(uint32_t           width,
                                                    uint32_t           height,
                                                    const std::string& locale,
                                                    const std::string& timezoneId)
{
  if(!AcquireRuntime())
  {
    return nullptr;
  }

  mDestroying              = false;
  mLweRenderingRequested   = false;
  mInIdleState             = false;
  mIdleReleasePending      = false;
  mRenderingWaitsForBuffer = false;

  if(!mBufferReleasedTrigger)
  {
    mBufferReleasedTrigger = std::make_unique<Dali::Extension::EventThreadCallback>(Dali::Callback<void()>::New(this, &WebEngineLweBackendTizen::OnBufferReleased));
    std::lock_guard<std::mutex> lock(gReleaseNotifierMutex);
    mReleaseNotifierId                    = gNextReleaseNotifierId++;
    gReleaseNotifiers[mReleaseNotifierId] = mBufferReleasedTrigger.get();
  }

#ifndef OVER_TIZEN_VERSION_9
  mOutputWidth  = width;
  mOutputHeight = height;
  mOutputStride = width * sizeof(uint32_t);
  mOutputBuffer = nullptr;
#endif

  if(!InitRenderingContext())
  {
    Destroy();
    return nullptr;
  }

  gEglCreateSyncKHR     = reinterpret_cast<PFNEGLCREATESYNCKHRPROC>(eglGetProcAddress("eglCreateSyncKHR"));
  gEglDestroySyncKHR    = reinterpret_cast<PFNEGLDESTROYSYNCKHRPROC>(eglGetProcAddress("eglDestroySyncKHR"));
  gEglClientWaitSyncKHR = reinterpret_cast<PFNEGLCLIENTWAITSYNCKHRPROC>(eglGetProcAddress("eglClientWaitSyncKHR"));

#ifdef OVER_TIZEN_VERSION_9
  LWE::WebContainer::WebContainerArguments arguments{
    .width            = static_cast<unsigned>(width),
    .height           = static_cast<unsigned>(height),
    .devicePixelRatio = 1.0,
    .defaultFontName  = "serif",
    .locale           = locale.data(),
    .timezoneID       = timezoneId.data(),
  };

  LWE::WebContainer::RendererGLConfiguration configuration;
  configuration.onMakeCurrent = [this](LWE::WebContainer*)
  {
    if(!eglMakeCurrent(mEglDisplay, mEglSurface, mEglSurface, mEglContext))
    {
      DALI_LOG_ERROR("WebEngineLwe: eglMakeCurrent failed: %d\n", static_cast<int>(eglGetError()));
    }
  };
  configuration.onSwapBuffers = [this](LWE::WebContainer*, bool)
  {
    // eglSwapBuffers() hands the buffer to the queue, where DALi's render
    // thread may acquire it at once; let the GPU finish it first.
    EGLSyncKHR sync = gEglCreateSyncKHR ? gEglCreateSyncKHR(mEglDisplay, EGL_SYNC_FENCE_KHR, nullptr) : EGL_NO_SYNC_KHR;
    if(sync != EGL_NO_SYNC_KHR)
    {
      gEglClientWaitSyncKHR(mEglDisplay, sync, EGL_SYNC_FLUSH_COMMANDS_BIT_KHR, EGL_FOREVER_KHR);
      gEglDestroySyncKHR(mEglDisplay, sync);
    }
    if(!eglSwapBuffers(mEglDisplay, mEglSurface))
    {
      DALI_LOG_ERROR("WebEngineLwe: eglSwapBuffers failed: %d\n", static_cast<int>(eglGetError()));
    }
    eglMakeCurrent(mEglDisplay, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
    mLweRenderingRequested = false;
    OnFrameSwapped();
  };
  configuration.onCreateSharedContext = [this](LWE::WebContainer*) -> uintptr_t
  {
    const EGLint attributes[] = {EGL_CONTEXT_MAJOR_VERSION, 3, EGL_NONE};
    return reinterpret_cast<uintptr_t>(eglCreateContext(mEglDisplay, mEglConfig, mEglContext, attributes));
  };
  configuration.onDestroyContext = [this](LWE::WebContainer*, uintptr_t context)
  {
    return eglDestroyContext(mEglDisplay, reinterpret_cast<EGLContext>(context));
  };
  configuration.onClearCurrentContext = [this](LWE::WebContainer*)
  {
    return eglMakeCurrent(mEglDisplay, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
  };
  configuration.onMakeCurrentWithContext = [this](LWE::WebContainer*, uintptr_t context)
  {
    return eglMakeCurrent(mEglDisplay, mEglSurface, mEglSurface, reinterpret_cast<EGLContext>(context));
  };
  configuration.onGetProcAddress = [](LWE::WebContainer*, const char* name) -> void*
  {
    return reinterpret_cast<void*>(eglGetProcAddress(name));
  };
  configuration.onIsSupportedExtension = [](LWE::WebContainer*, const char* name)
  {
    const char* extensions = eglQueryString(eglGetCurrentDisplay(), EGL_EXTENSIONS);
    return extensions && std::strstr(extensions, name);
  };

  mWebContainer = LWE::WebContainer::CreateGL(arguments, configuration);
  if(!mWebContainer)
  {
    DALI_LOG_ERROR("WebEngineLwe: failed to create LWE GL WebContainer\n");
    Destroy();
    return nullptr;
  }
  // Establish the requested output size before reporting initialization success.
  // CreateGL may not expose its final size until SetSize below.
  if(!InitRenderingSurface(width, height))
  {
    Destroy();
    return nullptr;
  }
  mWebContainer->RegisterSetNeedsRenderingCallback(
    [this](LWE::WebContainer*, const std::function<void()>& render)
  {
    // A new rendering request supersedes any deferred idle release.
    mIdleReleasePending = false;
    if(!mLweRenderingFunction)
    {
      mLweRenderingFunction = render;
    }
    if(!mLweRenderingRequested.exchange(true))
    {
      PrepareLweRendering();
    }
  });
  mWebContainer->RegisterOnIdleHandler([this](LWE::WebContainer*)
  {
    OnIdle();
  });
  mWebContainer->LoadURL("about:blank");
#else
  mWebContainer = LWE::WebContainer::Create(mOutputWidth,
                                            mOutputHeight,
                                            1.0,
                                            "",
                                            locale.data(),
                                            timezoneId.data());
  if(!mWebContainer)
  {
    DALI_LOG_ERROR("WebEngineLwe: failed to create LWE WebContainer\n");
    Destroy();
    return nullptr;
  }

  mWebContainer->RegisterPreRenderingHandler([this]() -> LWE::WebContainer::RenderInfo
  {
    if(!mOutputBuffer)
    {
      mOutputBuffer = static_cast<uint8_t*>(malloc(mOutputWidth * mOutputHeight * sizeof(uint32_t)));
      mOutputStride = mOutputWidth * sizeof(uint32_t);
    }

    LWE::WebContainer::RenderInfo result;
    result.updatedBufferAddress = mOutputBuffer;
    result.bufferStride         = mOutputStride;
    return result;
  });

  mWebContainer->RegisterOnRenderedHandler(
    [this](LWE::WebContainer*, const LWE::WebContainer::RenderResult& renderResult)
  {
    if(renderResult.updatedWidth != mOutputWidth || renderResult.updatedHeight != mOutputHeight || !mTbmSurface)
    {
      return;
    }

    {
      MutexLocker        lock(mOutputBufferMutex);
      tbm_surface_info_s surfaceInfo;
      if(tbm_surface_map(mTbmSurface, TBM_SURF_OPTION_READ | TBM_SURF_OPTION_WRITE, &surfaceInfo) != TBM_SURFACE_ERROR_NONE)
      {
        DALI_LOG_ERROR("WebEngineLwe: failed to map tbm_surface\n");
        return;
      }

      DALI_ASSERT_ALWAYS(surfaceInfo.format == TBM_FORMAT_ARGB8888 && "Unsupported LWE TBM format");
      const uint32_t sourceStride = static_cast<uint32_t>(renderResult.updatedWidth * sizeof(uint32_t));
      auto*          source       = static_cast<uint8_t*>(renderResult.updatedBufferAddress);
      auto*          destination  = static_cast<uint8_t*>(surfaceInfo.planes[0].ptr);
      const size_t   targetStride = surfaceInfo.planes[0].stride;

      if(targetStride == sourceStride)
      {
        std::memcpy(destination, source, surfaceInfo.planes[0].size);
      }
      else
      {
        for(size_t y = 0u; y < renderResult.updatedHeight; ++y)
        {
          std::memcpy(destination + y * targetStride, source + y * sourceStride, sourceStride);
        }
      }

      if(tbm_surface_unmap(mTbmSurface) != TBM_SURFACE_ERROR_NONE)
      {
        DALI_LOG_ERROR("WebEngineLwe: failed to unmap tbm_surface\n");
      }
    }
    mUpdateBufferTrigger.Trigger();
  });

  if(!mNativeImage)
  {
    DALI_LOG_ERROR("WebEngineLwe: failed to create native image\n");
    Destroy();
    return nullptr;
  }
  SetSize(width, height);
  if(!mTbmSurface || !mOutputBuffer)
  {
    Destroy();
    return nullptr;
  }
#endif

  return mWebContainer;
}

void WebEngineLweBackendTizen::Destroy()
{
  // Notifier and native display allocation can precede both of these handles.
  mDestroying = true;
  if(mWebContainer)
  {
    mWebContainer->Destroy();
    mWebContainer = nullptr;
  }
  DestroyRenderingContext();
  ResetImageQueue();
  if(mBufferReleasedTrigger)
  {
    {
      std::lock_guard<std::mutex> lock(gReleaseNotifierMutex);
      gReleaseNotifiers.erase(mReleaseNotifierId);
      mReleaseNotifierId = 0u;
    }
    mBufferReleasedTrigger.reset();
  }

#ifndef OVER_TIZEN_VERSION_9
  if(mTbmSurface)
  {
    if(tbm_surface_destroy(mTbmSurface) != TBM_SURFACE_ERROR_NONE)
    {
      DALI_LOG_ERROR("WebEngineLwe: failed to destroy tbm_surface\n");
    }
    mTbmSurface = nullptr;
  }
  free(mOutputBuffer);
  mOutputBuffer = nullptr;
#endif

  mLweRenderingFunction    = {};
  mLweRenderingRequested   = false;
  mInIdleState             = false;
  mIdleReleasePending      = false;
  mRenderingWaitsForBuffer = false;

  mDestroying = false;
  ReleaseRuntime();
}

void WebEngineLweBackendTizen::SetSize(uint32_t width, uint32_t height)
{
  DALI_ASSERT_ALWAYS(mWebContainer);
  if(mWebContainer->Width() != width || mWebContainer->Height() != height)
  {
    mWebContainer->ResizeTo(width, height);
  }

#ifndef OVER_TIZEN_VERSION_9
  if(mOutputWidth != width || mOutputHeight != height || !mTbmSurface)
  {
    auto* buffer = static_cast<uint8_t*>(malloc(static_cast<size_t>(width) * height * sizeof(uint32_t)));
    if(!buffer)
    {
      DALI_LOG_ERROR("WebEngineLwe: failed to allocate output buffer\n");
      return;
    }
    tbm_surface_h surface = tbm_surface_create(width, height, TBM_FORMAT_ARGB8888);
    if(!surface)
    {
      free(buffer);
      DALI_LOG_ERROR("WebEngineLwe: failed to create output TBM surface\n");
      return;
    }

    mOutputWidth                  = width;
    mOutputHeight                 = height;
    mOutputStride                 = width * sizeof(uint32_t);
    tbm_surface_h previousSurface = mTbmSurface;
    mTbmSurface                   = surface;
    mNativeImage->SetSource(Dali::Any(mTbmSurface));
    if(previousSurface && tbm_surface_destroy(previousSurface) != TBM_SURFACE_ERROR_NONE)
    {
      DALI_LOG_ERROR("WebEngineLwe: failed to destroy previous tbm_surface\n");
    }
    free(mOutputBuffer);
    mOutputBuffer = buffer;
  }
#endif
}

void WebEngineLweBackendTizen::UpdateDisplayArea(uint32_t width, uint32_t height)
{
#ifdef OVER_TIZEN_VERSION_9
  // The WebView replaces its visual with the image it gets after this, so the
  // next frame goes to a new queue. The old visual keeps the old queue alive
  // and shows its last frame until then.
  DestroyRenderingSurface();
  ResetImageQueue();
#else
  mNativeImage = CreateNativeImage();
#endif
  SetSize(width, height);
}

Dali::NativeImagePtr WebEngineLweBackendTizen::GetNativeImage()
{
  return mNativeImage;
}

Dali::NativeImageInterfacePtr WebEngineLweBackendTizen::GetNativeImageInterface()
{
#ifdef OVER_TIZEN_VERSION_9
  if(mImageQueue)
  {
    return mImageQueue;
  }
#endif
  return mNativeImage;
}

void WebEngineLweBackendTizen::SetFrameRenderedCallback(FrameRenderedCallback callback)
{
  mFrameRenderedCallback = std::move(callback);
}

void WebEngineLweBackendTizen::DispatchToEventThread(Task task)
{
  if(task)
  {
    task();
  }
}

bool WebEngineLweBackendTizen::InitRenderingContext()
{
  if(mEglContext != EGL_NO_CONTEXT)
  {
    return true;
  }

  mNativeDisplay = reinterpret_cast<EGLNativeDisplayType>(tbm_dummy_display_create());
  if(!mNativeDisplay)
  {
    DALI_LOG_ERROR("WebEngineLwe: failed to create TBM dummy display\n");
    return false;
  }

  mEglDisplay = eglGetDisplay(mNativeDisplay);
  if(mEglDisplay == EGL_NO_DISPLAY)
  {
    DALI_LOG_ERROR("WebEngineLwe: failed to get EGL display\n");
    return false;
  }
  if(eglInitialize(mEglDisplay, nullptr, nullptr) != EGL_TRUE)
  {
    DALI_LOG_ERROR("WebEngineLwe: failed to initialize EGL\n");
    return false;
  }

  EGLint configCount = 0;
  if(eglGetConfigs(mEglDisplay, nullptr, 0, &configCount) != EGL_TRUE)
  {
    DALI_LOG_ERROR("WebEngineLwe: failed to query EGL configs\n");
    return false;
  }

  const EGLint configAttributes[] = {
    EGL_RENDERABLE_TYPE, EGL_OPENGL_ES2_BIT,
    EGL_SURFACE_TYPE, EGL_WINDOW_BIT,
    EGL_RED_SIZE, 8,
    EGL_GREEN_SIZE, 8,
    EGL_BLUE_SIZE, 8,
    EGL_ALPHA_SIZE, 8,
    EGL_DEPTH_SIZE, 0,
    EGL_STENCIL_SIZE, 8,
    EGL_SAMPLE_BUFFERS, 1,
    EGL_SAMPLES, 4,
    EGL_NONE};

  if(eglChooseConfig(mEglDisplay, configAttributes, &mEglConfig, 1, &configCount) != EGL_TRUE || configCount <= 0)
  {
    DALI_LOG_ERROR("WebEngineLwe: failed to choose EGL config\n");
    return false;
  }

  const EGLint contextAttributes[] = {EGL_CONTEXT_CLIENT_VERSION, 3, EGL_NONE};
  mEglContext                      = eglCreateContext(mEglDisplay, mEglConfig, EGL_NO_CONTEXT, contextAttributes);
  if(mEglContext == EGL_NO_CONTEXT)
  {
    DALI_LOG_ERROR("WebEngineLwe: failed to create EGL context\n");
    return false;
  }
  return true;
}

void WebEngineLweBackendTizen::DestroyRenderingContext()
{
  DestroyRenderingSurface();

  if(mEglDisplay != EGL_NO_DISPLAY)
  {
    if(mEglContext != EGL_NO_CONTEXT)
    {
      eglDestroyContext(mEglDisplay, mEglContext);
      mEglContext = EGL_NO_CONTEXT;
    }
    eglTerminate(mEglDisplay);
    mEglDisplay = EGL_NO_DISPLAY;
  }

  if(mNativeDisplay)
  {
    tbm_dummy_display_destroy(reinterpret_cast<tbm_dummy_display*>(mNativeDisplay));
    mNativeDisplay = nullptr;
  }
}

bool WebEngineLweBackendTizen::InitRenderingSurface(uint32_t requestedWidth, uint32_t requestedHeight)
{
  if(mEglSurface != EGL_NO_SURFACE)
  {
    return true;
  }
  if(!mWebContainer)
  {
    return false;
  }

  const uint32_t width  = static_cast<uint32_t>(std::max(requestedWidth ? static_cast<size_t>(requestedWidth) : mWebContainer->Width(), static_cast<size_t>(1u)));
  const uint32_t height = static_cast<uint32_t>(std::max(requestedHeight ? static_cast<size_t>(requestedHeight) : mWebContainer->Height(), static_cast<size_t>(1u)));
  if(!mImageQueue)
  {
    mImageQueue = Dali::NativeImageQueue::New(TBM_SURFACE_QUEUE_LENGTH, width, height, Dali::NativeImageQueue::ColorFormat::BGRA8888);
    if(!mImageQueue)
    {
      DALI_LOG_ERROR("WebEngineLwe: failed to create native image queue\n");
      return false;
    }

    // LWE renders pre-multiplied colors. A texture reads the declaration when it is created.
    mImageQueue->SetAlphaPreMultiplied(true);

    mTbmQueue = Dali::AnyCast<tbm_surface_queue_h>(mImageQueue->GetNativeImageQueue());
    if(!mTbmQueue)
    {
      mImageQueue.Reset();
      DALI_LOG_ERROR("WebEngineLwe: native image queue has no TBM queue\n");
      return false;
    }
    uintptr_t notifierId;
    {
      std::lock_guard<std::mutex> lock(gReleaseNotifierMutex);
      notifierId = mReleaseNotifierId;
    }
    tbm_surface_queue_add_dequeuable_cb(mTbmQueue, OnTbmSurfaceDequeuable, reinterpret_cast<void*>(notifierId));
  }
  else if(static_cast<uint32_t>(tbm_surface_queue_get_width(mTbmQueue)) != width ||
          static_cast<uint32_t>(tbm_surface_queue_get_height(mTbmQueue)) != height)
  {
    mImageQueue->SetSize(width, height);
  }

  mEglSurface = eglCreateWindowSurface(mEglDisplay,
                                       mEglConfig,
                                       reinterpret_cast<EGLNativeWindowType>(mTbmQueue),
                                       nullptr);
  if(mEglSurface == EGL_NO_SURFACE)
  {
    DALI_LOG_ERROR("WebEngineLwe: failed to create EGL window surface\n");
    return false;
  }
  return true;
}

void WebEngineLweBackendTizen::DestroyRenderingSurface()
{
  if(mEglDisplay != EGL_NO_DISPLAY)
  {
    eglMakeCurrent(mEglDisplay, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
  }

  if(mEglSurface != EGL_NO_SURFACE)
  {
    eglDestroySurface(mEglDisplay, mEglSurface);
    mEglSurface = EGL_NO_SURFACE;
  }

  // A render waiting for this surface's queue would never be resumed once the
  // queue is replaced; retry it against the next surface.
  if(mRenderingWaitsForBuffer)
  {
    mBufferWaitTimer.Stop();
    mRenderingWaitsForBuffer = false;
    if(!mDestroying && mWebContainer)
    {
      mWebContainer->AddIdleCallback([](void* data)
      {
        static_cast<WebEngineLweBackendTizen*>(data)->TryRendering();
      }, this);
    }
  }
}

void WebEngineLweBackendTizen::ResetImageQueue()
{
  if(mTbmQueue)
  {
    uintptr_t notifierId;
    {
      std::lock_guard<std::mutex> lock(gReleaseNotifierMutex);
      notifierId = mReleaseNotifierId;
    }
    tbm_surface_queue_remove_dequeuable_cb(mTbmQueue, OnTbmSurfaceDequeuable, reinterpret_cast<void*>(notifierId));
    mTbmQueue = nullptr;
  }
  mImageQueue.Reset();
}

void WebEngineLweBackendTizen::TryRendering()
{
  if(mDestroying || !mWebContainer)
  {
    return;
  }

  if(mTbmQueue &&
     (static_cast<size_t>(tbm_surface_queue_get_width(mTbmQueue)) != mWebContainer->Width() ||
      static_cast<size_t>(tbm_surface_queue_get_height(mTbmQueue)) != mWebContainer->Height()))
  {
    DestroyRenderingSurface();
  }
  if(!InitRenderingSurface())
  {
    mLweRenderingRequested = false;
    return;
  }
  OnActive();

  if(!tbm_surface_queue_can_dequeue(mTbmQueue, 0))
  {
    // A transparent actor can be culled indefinitely while its page still
    // needs animation frames to signal readiness. Give DALi time to consume
    // normally before discarding one queued image. IgnoreSourceImage never
    // takes the surface currently held by the renderer.
    if(!mBufferWaitTimer)
    {
      constexpr uint32_t BUFFER_WAIT_MS = 50u;
      mBufferWaitTimer = Dali::Timer::New(BUFFER_WAIT_MS);
      mBufferWaitTimer.TickSignal().Connect(&mBufferWaitConnections, [this]()
      {
        if(mDestroying || !mRenderingWaitsForBuffer || !mTbmQueue)
        {
          return false;
        }
        if(!tbm_surface_queue_can_dequeue(mTbmQueue, 0))
        {
          mImageQueue->IgnoreSourceImage();
        }
        // The normal dequeue notification resumes rendering.
        return true;
      });
    }
    mBufferWaitTimer.Start();
    mRenderingWaitsForBuffer = true;
    return;
  }

  if(mLweRenderingFunction)
  {
    // Image delivery unbinds the context; restore it before rendering.
    if(eglMakeCurrent(mEglDisplay, mEglSurface, mEglSurface, mEglContext) == EGL_FALSE)
    {
      DALI_LOG_ERROR("WebEngineLwe: eglMakeCurrent before rendering failed: %d\n", static_cast<int>(eglGetError()));
      mLweRenderingRequested = false;
      return;
    }
    mLweRenderingFunction();
  }
}

void WebEngineLweBackendTizen::OnBufferReleased()
{
  if(mDestroying || !mWebContainer || !mRenderingWaitsForBuffer)
  {
    return;
  }
  mBufferWaitTimer.Stop();
  mRenderingWaitsForBuffer = false;
  mWebContainer->AddIdleCallback([](void* data)
  {
    static_cast<WebEngineLweBackendTizen*>(data)->TryRendering();
  }, this);
}

void WebEngineLweBackendTizen::OnFrameSwapped()
{
  if(mDestroying || !mWebContainer)
  {
    return;
  }

  if(Dali::Adaptor::IsAvailable())
  {
    Dali::Adaptor::Get().RequestProcessEventsAndUpdate();
  }
  if(mFrameRenderedCallback)
  {
    mFrameRenderedCallback();
  }
  TryReleaseIdleSurface();
}

void WebEngineLweBackendTizen::PrepareLweRendering()
{
  if(mDestroying || !mWebContainer)
  {
    return;
  }

  mWebContainer->AddIdleCallback([](void* data)
  {
    static_cast<WebEngineLweBackendTizen*>(data)->TryRendering();
  }, this);
}

void WebEngineLweBackendTizen::OnIdle()
{
  mIdleReleasePending = true;
  TryReleaseIdleSurface();
}

void WebEngineLweBackendTizen::TryReleaseIdleSurface()
{
  // LWE idle notifications and rendering retries run on the LWE event loop.
  // Idle does not imply that the last frame has been handed to DALi.
  if(mDestroying || !mWebContainer || !mIdleReleasePending || mLweRenderingRequested)
  {
    return;
  }

  mIdleReleasePending = false;
  if(mInIdleState.exchange(true))
  {
    return;
  }

  // DALi keeps showing the buffer it holds; the rest of the queue is freed
  // the next time it renders the WebView.
  DestroyRenderingSurface();
  if(mImageQueue)
  {
    mImageQueue->FreeReleasedBuffers();
    if(Dali::Adaptor::IsAvailable())
    {
      Dali::Adaptor::Get().RequestProcessEventsAndUpdate();
    }
  }
}

void WebEngineLweBackendTizen::OnActive()
{
  if(!mInIdleState.exchange(false))
  {
    return;
  }
  InitRenderingSurface();
}

#ifndef OVER_TIZEN_VERSION_9
void WebEngineLweBackendTizen::LegacyUpdateBuffer()
{
  UpdateImage(mTbmSurface);
}
#endif

#ifndef OVER_TIZEN_VERSION_9
void WebEngineLweBackendTizen::UpdateImage(tbm_surface_h image)
{
  if(!mWebContainer || !image)
  {
    return;
  }

  if(static_cast<int>(mWebContainer->Width()) != tbm_surface_get_width(image) ||
     static_cast<int>(mWebContainer->Height()) != tbm_surface_get_height(image))
  {
    DALI_LOG_DEBUG_INFO("WebEngineLwe: image and WebContainer sizes do not match\n");
    return;
  }

  MutexLocker lock(mOutputBufferMutex);
  mNativeImage->SetSource(Dali::Any(image));
  if(Dali::Adaptor::IsAvailable())
  {
    Dali::Adaptor::Get().RequestProcessEventsAndUpdate();
  }
  if(mFrameRenderedCallback)
  {
    mFrameRenderedCallback();
  }
}
#endif

std::unique_ptr<WebEngineLweBackend> CreateWebEngineLweBackend()
{
  return std::make_unique<WebEngineLweBackendTizen>();
}

void ClearWebEngineLweCookies()
{
}

} // namespace Plugin
} //namespace DALI_NAMESPACE
