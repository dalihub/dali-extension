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

#ifndef DALI_EXTENSION_WEB_ENGINE_LWE_BACKEND_TIZEN_H
#define DALI_EXTENSION_WEB_ENGINE_LWE_BACKEND_TIZEN_H

#include "../common/web-engine-lwe-backend.h"

#include <dali/devel-api/adaptor-framework/native-image-queue.h>
#include <dali/extension-api/adaptor-framework/event-thread-callback.h>
#include <dali/public-api/adaptor-framework/timer.h>
#include <dali/public-api/signals/connection-tracker.h>

#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <tbm_surface.h>
#include <tbm_surface_queue.h>

#include <pthread.h>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>

namespace DALI_NAMESPACE
{
namespace Plugin
{
class WebEngineLweBackendTizen : public WebEngineLweBackend
{
public:
  WebEngineLweBackendTizen();
  ~WebEngineLweBackendTizen() override;

  LWE::WebContainer*            Create(uint32_t width, uint32_t height, const std::string& locale, const std::string& timezoneId) override;
  LWE::WebContainer*            Create(uint32_t width, uint32_t height, uint32_t argc, char** argv) override;
  void                          Destroy() override;
  void                          SetSize(uint32_t width, uint32_t height) override;
  void                          UpdateDisplayArea(uint32_t width, uint32_t height) override;
  Dali::NativeImagePtr          GetNativeImage() override;
  Dali::NativeImageInterfacePtr GetNativeImageInterface() override;
  void                          SetFrameRenderedCallback(FrameRenderedCallback callback) override;
  void                          DispatchToEventThread(Task task) override;

private:
#ifndef OVER_TIZEN_VERSION_9
  void LegacyUpdateBuffer();
#endif

  bool InitRenderingContext();
  void DestroyRenderingContext();
  bool InitRenderingSurface(uint32_t width = 0u, uint32_t height = 0u);
  void DestroyRenderingSurface();
  void TryRendering();
  void PrepareLweRendering();
  void OnIdle();
  void TryReleaseIdleSurface();
  void OnActive();
  void OnFrameSwapped();
  void ResetImageQueue();
  void OnBufferReleased();
#ifndef OVER_TIZEN_VERSION_9
  void UpdateImage(tbm_surface_h image);
#endif

private:
#ifndef OVER_TIZEN_VERSION_9
  size_t   mOutputWidth;
  size_t   mOutputHeight;
  size_t   mOutputStride;
  uint8_t* mOutputBuffer;

  pthread_mutex_t mOutputBufferMutex;
  tbm_surface_h   mTbmSurface;

  Dali::Extension::EventThreadCallback mUpdateBufferTrigger;
#endif

  LWE::WebContainer*   mWebContainer;
  Dali::NativeImagePtr mNativeImage;

  EGLNativeDisplayType mNativeDisplay;
  EGLDisplay           mEglDisplay;
  EGLConfig            mEglConfig;
  EGLSurface           mEglSurface;
  EGLContext           mEglContext;

  // DALi owns the queue LWE renders into: it acquires the newest buffer when
  // it renders the WebView and releases the one it replaces only after that
  // frame, so LWE never renders over a buffer still on screen.
  Dali::NativeImageQueuePtr                             mImageQueue;
  tbm_surface_queue_h                                   mTbmQueue;
  uintptr_t                                             mReleaseNotifierId;
  std::unique_ptr<Dali::Extension::EventThreadCallback> mBufferReleasedTrigger;
  Dali::ConnectionTracker                               mBufferWaitConnections;
  Dali::Timer                                           mBufferWaitTimer;
  bool                                                  mRenderingWaitsForBuffer;

  std::function<void()> mLweRenderingFunction;
  std::atomic_bool      mLweRenderingRequested;
  std::atomic_bool      mInIdleState;
  std::atomic_bool      mIdleReleasePending;
  std::atomic_bool      mDestroying;

  FrameRenderedCallback mFrameRenderedCallback;
};

} // namespace Plugin
} //namespace DALI_NAMESPACE

#endif // DALI_EXTENSION_WEB_ENGINE_LWE_BACKEND_TIZEN_H
