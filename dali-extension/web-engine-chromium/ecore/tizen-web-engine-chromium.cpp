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

#include "tizen-web-engine-chromium.h"

#include "tizen-web-engine-back-forward-list.h"
#include "tizen-web-engine-certificate.h"
#include "tizen-web-engine-console-message.h"
#include "tizen-web-engine-context-menu-item.h"
#include "tizen-web-engine-context-menu.h"
#include "tizen-web-engine-context.h"
#include "tizen-web-engine-device-list-get.h"
#include "tizen-web-engine-drm-init-completion-info.h"
#include "tizen-web-engine-file-chooser-request.h"
#include "tizen-web-engine-form-repost-decision.h"
#include "tizen-web-engine-hit-test.h"
#include "tizen-web-engine-http-auth-handler.h"
#include "tizen-web-engine-load-error.h"
#include "tizen-web-engine-manager.h"
#include "tizen-web-engine-media-playback-info.h"
#include "tizen-web-engine-policy-decision.h"
#include "tizen-web-engine-settings.h"
#include "tizen-web-engine-user-media-permission-request.h"

#include <Ecore_Evas.h>
#include <Ecore_Input_Evas.h>
#include <Ecore_Wl2.h>

#include <dali/integration-api/adaptor-framework/adaptor.h>
#include <dali/integration-api/debug.h>
#include <dali/public-api/events/key-event.h>
#include <dali/public-api/events/touch-event.h>
#include <dali/public-api/images/pixel-data.h>

#include <ewk_main_internal.h>
#include <ewk_media_downloadable_font_info_product.h>
#include <ewk_media_parental_rating_info_product.h>
#include <ewk_media_playback_info_product.h>
#include <ewk_media_subtitle_info_product.h>
#include <ewk_settings.h>
#include <ewk_settings_product.h>
#include <ewk_view_internal.h>
#include <ewk_view_product.h>

using namespace Dali;

namespace DALI_NAMESPACE
{
namespace Plugin
{
namespace
{
template<typename Callback, typename... Args>
void ExecuteCallback(Callback callback, Args... args)
{
  if(callback)
  {
    callback(args...);
  }
}

template<typename Callback, typename Arg>
void ExecuteCallback(Callback callback, std::unique_ptr<Arg> arg)
{
  if(callback)
  {
    callback(std::move(arg));
  }
}

template<typename Callback, typename Arg, typename... Args>
void ExecuteCallback(Callback callback, std::unique_ptr<Arg> arg, Args... args)
{
  if(callback)
  {
    callback(std::move(arg), args...);
  }
}

template<typename Callback, typename Arg>
void ExecuteCallback(Callback callback, Arg*& arg)
{
  if(callback)
  {
    callback(arg);
  }
}

template<typename Callback, typename Arg, typename... Args>
void ExecuteCallback2(Callback callback, Arg*& arg, Args... args)
{
  if(callback)
  {
    callback(arg, args...);
  }
}

template<typename Callback, typename... Args>
void ExecuteCallbackForward(const Callback& callback, Args&&... args)
{
  // Invoke a copy so that the callback can replace or reset itself during the call.
  auto callbackCopy = callback;
  if(callbackCopy)
  {
    callbackCopy(std::forward<Args>(args)...);
  }
}

template<typename Ret, typename Callback, typename... Args>
Ret ExecuteCallbackReturn(Callback callback, Args... args)
{
  Ret returnVal = Ret();
  if(callback)
  {
    returnVal = callback(args...);
  }
  return returnVal;
}

template<typename Ret, typename Callback, typename Arg>
Ret ExecuteCallbackReturn(Callback callback, std::unique_ptr<Arg> arg)
{
  Ret returnVal = Ret();
  if(callback)
  {
    returnVal = callback(std::move(arg));
  }
  return returnVal;
}

/**
 * @brief Creates the native image the web engine renders into.
 * The web engine renders pre-multiplied colors, so the image declares it.
 */
NativeImagePtr CreateNativeImage()
{
  NativeImagePtr nativeImage = NativeImage::New(0, 0, NativeImage::COLOR_DEPTH_DEFAULT);
  if(nativeImage)
  {
    nativeImage->SetAlphaPreMultiplied(true);
  }
  return nativeImage;
}

} // Anonymous namespace

Dali::Any TizenWebEngineChromium::GetNativeHandle() const
{
  if(!WebEngineManager::IsAvailable() || !mWebView)
  {
    return {};
  }
  return Dali::Any(mWebView);
}

TizenWebEngineChromium::TizenWebEngineChromium()
: mDaliImageSrc(CreateNativeImage()),
  mWebView(nullptr),
  mWidth(0),
  mHeight(0),
  mIsIncognito(false),
  mWebUserMediaPermissionRequest(nullptr),
  mDeviceListGet(nullptr)
{
}

TizenWebEngineChromium::~TizenWebEngineChromium()
{
  Destroy();
}

bool TizenWebEngineChromium::InitializeNativeImageRendering(uint32_t width, uint32_t height, const std::string& locale, const std::string& timezoneId)
{
  if(mWebView)
  {
    return false;
  }
  Create(width, height, locale, timezoneId);
  return mWebView != nullptr;
}

WebEngineDirectRenderingSessionPtr TizenWebEngineChromium::InitializeDirectRendering(uint32_t, uint32_t, const std::string&, const std::string&)
{
  // Not implemented: the native backend has no external-target rendering connection.
  return {};
}

void TizenWebEngineChromium::Create(uint32_t width, uint32_t height, const std::string& locale, const std::string& timezoneID)
{
  CreateWithProfile(width, height, WebEngineManager::Get().GetDefaultProfile());
}

void TizenWebEngineChromium::Create(uint32_t width, uint32_t height, uint32_t, char**)
{
  Create(width, height, "", "");
}

bool TizenWebEngineChromium::CreateWithProfile(uint32_t width, uint32_t height, WebEngineManager::ProfilePtr profile)
{
  if(!WebEngineManager::IsAvailable() || !profile || !profile->context)
  {
    return false;
  }
  Destroy();
  mProfile     = std::move(profile);
  mIsIncognito = mProfile->incognito;
  mWidth       = width;
  mHeight      = height;
  mWebView     = ewk_view_add_with_context(ecore_evas_get(WebEngineManager::Get().GetWindow()), mProfile->context);
  if(!mWebView)
  {
    DALI_LOG_ERROR("Native view creation with profile failed\n");
    mProfile.reset();
    return false;
  }
  InitWebView();
  WebEngineManager::Get().Add(mWebView, this);
  return true;
}

void TizenWebEngineChromium::InitWebView()
{
  ewk_view_offscreen_rendering_enabled_set(mWebView, true);

  Ecore_Wl2_Window* win = AnyCast<Ecore_Wl2_Window*>(Adaptor::Get().GetNativeWindowHandle());
  ewk_view_ime_window_set(mWebView, win);

  Ewk_Settings* settings = ewk_view_settings_get(mWebView);
  mWebEngineSettings.reset(new TizenWebEngineSettings(settings));

  Ewk_Back_Forward_List* backForwardList = ewk_view_back_forward_list_get(mWebView);
  mWebEngineBackForwardList.reset(new TizenWebEngineBackForwardList(backForwardList));

  ewk_settings_viewport_meta_tag_set(settings, false);

  ewk_settings_drag_drop_enabled_set(settings, false);

  RegisterViewEventCallbacks();
  ewk_view_media_device_list_get(mWebView, TizenWebEngineChromium::OnDeviceListGet, this);

  evas_object_resize(mWebView, mWidth, mHeight);
  evas_object_show(mWebView);
}

template<typename Function>
void TizenWebEngineChromium::ForEachViewEventCallback(Function function)
{
  struct ViewEventCallback
  {
    const char* event;
    Evas_Smart_Cb callback;
  };

  // Every view event callback is registered and removed through this table only.
  static const ViewEventCallback viewEventCallbacks[] = {
    {"offscreen,frame,rendered", &TizenWebEngineChromium::OnFrameRendered},
    {"load,started", &TizenWebEngineChromium::OnLoadStarted},
    {"load,progress", &TizenWebEngineChromium::OnLoadInProgress},
    {"load,finished", &TizenWebEngineChromium::OnLoadFinished},
    {"load,error", &TizenWebEngineChromium::OnLoadError},
    {"url,changed", &TizenWebEngineChromium::OnUrlChanged},
    {"console,message", &TizenWebEngineChromium::OnConsoleMessageReceived},
    {"edge,left", &TizenWebEngineChromium::OnEdgeLeft},
    {"edge,right", &TizenWebEngineChromium::OnEdgeRight},
    {"edge,top", &TizenWebEngineChromium::OnEdgeTop},
    {"edge,bottom", &TizenWebEngineChromium::OnEdgeBottom},
    {"overscrolled,left", &TizenWebEngineChromium::OnOverScrolledLeft},
    {"overscrolled,right", &TizenWebEngineChromium::OnOverScrolledRight},
    {"overscrolled,top", &TizenWebEngineChromium::OnOverScrolledTop},
    {"overscrolled,bottom", &TizenWebEngineChromium::OnOverScrolledBottom},
    {"form,repost,warning,show", &TizenWebEngineChromium::OnFormRepostDecided},
    {"policy,response,decide", &TizenWebEngineChromium::OnResponsePolicyDecided},
    {"policy,navigation,decide", &TizenWebEngineChromium::OnNavigationPolicyDecided},
    {"policy,newwindow,decide", &TizenWebEngineChromium::OnNewWindowPolicyDecided},
    {"create,window", &TizenWebEngineChromium::OnNewWindowCreated},
    {"request,certificate,confirm", &TizenWebEngineChromium::OnCertificateConfirmed},
    {"close,window", &TizenWebEngineChromium::OnCloseRequested},
    {"editorclient,ime,opened", &TizenWebEngineChromium::OnImeOpened},
    {"editorclient,ime,closed", &TizenWebEngineChromium::OnImeClosed},
    {"ssl,certificate,changed", &TizenWebEngineChromium::OnSslCertificateChanged},
    {"contextmenu,show", &TizenWebEngineChromium::OnContextMenuShown},
    {"contextmenu,hide", &TizenWebEngineChromium::OnContextMenuHidden},
    {"fullscreen,enterfullscreen", &TizenWebEngineChromium::OnFullscreenEntered},
    {"fullscreen,exitfullscreen", &TizenWebEngineChromium::OnFullscreenExited},
    {"text,found", &TizenWebEngineChromium::OnTextFound},
    {"webauthn,display,qr", &TizenWebEngineChromium::OnWebAuthDisplayQR},
    {"webauthn,response", &TizenWebEngineChromium::OnWebAuthResponse},
    {"file,chooser,request", &TizenWebEngineChromium::OnFileChooserRequested},
    {"webprocess,crashed", &TizenWebEngineChromium::OnWebProcessCrashed},
    {"notification,playback,ready", &TizenWebEngineChromium::OnPlaybackVideoReady},
    {"notification,playback,start", &TizenWebEngineChromium::OnPlaybackVideoStarted},
    {"notification,playback,finish", &TizenWebEngineChromium::OnPlaybackVideoFinished},
    {"notification,playback,stop", &TizenWebEngineChromium::OnPlaybackVideoStopped},
    {"notification,playback,pause", &TizenWebEngineChromium::OnPlaybackVideoPaused},
    // Browser media notifications for Dali::WebEngineBrowserMediaView. The legacy playback
    // callbacks above stay registered for DALi Toolkit (NUI) on the same events.
    {"notification,playback,load", &TizenWebEngineChromium::OnMediaPlaybackLoad},
    {"notification,playback,videoready", &TizenWebEngineChromium::OnMediaPlaybackVideoReady},
    {"notification,playback,ready", &TizenWebEngineChromium::OnMediaPlaybackReady},
    {"notification,playback,start", &TizenWebEngineChromium::OnMediaPlaybackStart},
    {"notification,playback,finish", &TizenWebEngineChromium::OnMediaPlaybackFinish},
    {"notification,playback,stop", &TizenWebEngineChromium::OnMediaPlaybackStop},
    {"notify,audio,tracks,count", &TizenWebEngineChromium::OnAudioTracksCount},
    {"drm,init,data", &TizenWebEngineChromium::OnDrmInitData},
    {"drm,init,complete", &TizenWebEngineChromium::OnDrmInitComplete},
    {"drm,error", &TizenWebEngineChromium::OnDrmError},
    {"update,event,data", &TizenWebEngineChromium::OnMediaPlayerMessage},
    {"notify,subtitle,play", &TizenWebEngineChromium::OnSubtitlePlay},
    {"notify,video,pause", &TizenWebEngineChromium::OnSubtitlePause},
    {"notify,video,resume", &TizenWebEngineChromium::OnSubtitleResume},
    {"notify,subtitle,stop", &TizenWebEngineChromium::OnSubtitleStop},
    {"notify,video,show", &TizenWebEngineChromium::OnSubtitleShow},
    {"notify,video,hide", &TizenWebEngineChromium::OnSubtitleHide},
    {"notify,subtitle,seek,start", &TizenWebEngineChromium::OnSubtitleSeekStart},
    {"notify,subtitle,seek,completed", &TizenWebEngineChromium::OnSubtitleSeekCompleted},
    {"on,subtitle,data", &TizenWebEngineChromium::OnSubtitleData},
    {"on,downloadable,font", &TizenWebEngineChromium::OnDownloadableFontDescriptor},
    {"on,parentalrating,info", &TizenWebEngineChromium::OnParentalRatingCheckRequested},
    {"device,connection,changed", &TizenWebEngineChromium::OnDeviceConnectionChanged},
  };

  for(const auto& viewEventCallback : viewEventCallbacks)
  {
    function(viewEventCallback.event, viewEventCallback.callback);
  }
}

void TizenWebEngineChromium::RegisterViewEventCallbacks()
{
  ForEachViewEventCallback([this](const char* event, Evas_Smart_Cb callback)
  {
    evas_object_smart_callback_add(mWebView, event, callback, this);
  });
}

void TizenWebEngineChromium::UnregisterViewEventCallbacks()
{
  ForEachViewEventCallback([this](const char* event, Evas_Smart_Cb callback)
  {
    if(!evas_object_smart_callback_del_full(mWebView, event, callback, this))
    {
      DALI_LOG_ERROR("Failed to remove the view event callback [%s]\n", event);
    }
  });
}

void TizenWebEngineChromium::Destroy()
{
  mJavaScriptInjectedCallbacks.clear();

  if(mWebView != nullptr)
  {
    UnregisterViewEventCallbacks();
    WebEngineManager::Get().Remove(mWebView);
  }

  if(mWebView)
  {
    evas_object_del(mWebView);
    mWebView = nullptr;
  }
  mWebEngineSettings.reset();
  mWebEngineBackForwardList.reset();
  mProfile.reset();
}

bool TizenWebEngineChromium::IsIncognito() const
{
  return mIsIncognito;
}

void TizenWebEngineChromium::LoadUrl(const std::string& path)
{
  if(!mWebView)
  {
    return;
  }

  ewk_view_url_set(mWebView, path.c_str());
}

std::string TizenWebEngineChromium::GetTitle() const
{
  if(!mWebView)
  {
    return {};
  }

  const char* title = ewk_view_title_get(mWebView);
  return title ? std::string(title) : std::string();
}

Dali::PixelData TizenWebEngineChromium::GetFavicon() const
{
  if(!mWebView)
  {
    return {};
  }

  Evas_Object* iconObject = ewk_view_favicon_get(mWebView);
  if(!iconObject)
  {
    return Dali::PixelData();
  }
  return ConvertImageColorSpace(iconObject);
}

NativeImagePtr TizenWebEngineChromium::GetNativeImage()
{
  return mDaliImageSrc;
}

void TizenWebEngineChromium::ChangeOrientation(int orientation)
{
  DALI_LOG_RELEASE_INFO("#ChangeOrientation : %d\n", orientation);

  if(!mWebView)
  {
    return;
  }

  ewk_view_orientation_send(mWebView, orientation);
}

std::string TizenWebEngineChromium::GetUrl() const
{
  if(!mWebView)
  {
    return {};
  }

  const char* url = ewk_view_url_get(mWebView);
  return url ? std::string(url) : std::string();
}

void TizenWebEngineChromium::LoadHtmlString(const std::string& html)
{
  if(!mWebView)
  {
    return;
  }

  ewk_view_html_string_load(mWebView, html.c_str(), 0, 0);
}

bool TizenWebEngineChromium::LoadHtmlStringOverrideCurrentEntry(const std::string& html, const std::string& basicUri, const std::string& unreachableUrl)
{
  char* cBasicUri       = basicUri.length() ? (char*)basicUri.c_str() : nullptr;
  char* cUnreachableUrl = unreachableUrl.length() ? (char*)unreachableUrl.c_str() : nullptr;

  if(!mWebView)
  {
    return false;
  }

  return ewk_view_html_string_override_current_entry_load(mWebView, html.c_str(), cBasicUri, cUnreachableUrl);
}

bool TizenWebEngineChromium::LoadContents(const int8_t* contents, uint32_t contentSize, const std::string& mimeType, const std::string& encoding, const std::string& baseUri)
{
  char* cMimeType = mimeType.length() ? (char*)mimeType.c_str() : nullptr;
  char* cEncoding = encoding.length() ? (char*)encoding.c_str() : nullptr;
  char* cBaseUri  = baseUri.length() ? (char*)baseUri.c_str() : nullptr;

  if(!mWebView)
  {
    return false;
  }

  return ewk_view_contents_set(mWebView, (const char*)contents, contentSize, cMimeType, cEncoding, cBaseUri);
}

void TizenWebEngineChromium::Reload()
{
  if(!mWebView)
  {
    return;
  }

  ewk_view_reload(mWebView);
}

bool TizenWebEngineChromium::ReloadWithoutCache()
{
  if(!mWebView)
  {
    return false;
  }

  return ewk_view_reload_bypass_cache(mWebView);
}

void TizenWebEngineChromium::StopLoading()
{
  if(!mWebView)
  {
    return;
  }

  ewk_view_stop(mWebView);
}

void TizenWebEngineChromium::Suspend()
{
  if(!mWebView)
  {
    return;
  }

  ewk_view_suspend(mWebView);
}

void TizenWebEngineChromium::Resume()
{
  if(!mWebView)
  {
    return;
  }

  ewk_view_resume(mWebView);
}

void TizenWebEngineChromium::SuspendNetworkLoading()
{
  if(!mWebView)
  {
    return;
  }

  ewk_view_suspend_network_loading(mWebView);
}

void TizenWebEngineChromium::ResumeNetworkLoading()
{
  if(!mWebView)
  {
    return;
  }

  ewk_view_resume_network_loading(mWebView);
}

bool TizenWebEngineChromium::AddCustomHeader(const std::string& name, const std::string& value)
{
  if(!mWebView)
  {
    return false;
  }

  return ewk_view_custom_header_add(mWebView, name.c_str(), value.c_str());
}

bool TizenWebEngineChromium::RemoveCustomHeader(const std::string& name)
{
  if(!mWebView)
  {
    return false;
  }

  return ewk_view_custom_header_remove(mWebView, name.c_str());
}

uint32_t TizenWebEngineChromium::StartInspectorServer(uint32_t port)
{
  if(!mWebView)
  {
    return {};
  }

  return ewk_view_inspector_server_start(mWebView, port);
}

bool TizenWebEngineChromium::StopInspectorServer()
{
  if(!mWebView)
  {
    return false;
  }

  return ewk_view_inspector_server_stop(mWebView);
}

void TizenWebEngineChromium::ScrollBy(int32_t deltaX, int32_t deltaY)
{
  if(!mWebView)
  {
    return;
  }

  ewk_view_scroll_by(mWebView, deltaX, deltaY);
}

bool TizenWebEngineChromium::ScrollEdgeBy(int32_t deltaX, int32_t deltaY)
{
  if(!mWebView)
  {
    return false;
  }

  return ewk_view_edge_scroll_by(mWebView, deltaX, deltaY);
}

void TizenWebEngineChromium::SetScrollPosition(int32_t x, int32_t y)
{
  if(!mWebView)
  {
    return;
  }

  ewk_view_scroll_set(mWebView, x, y);
}

Dali::Vector2 TizenWebEngineChromium::GetScrollPosition() const
{
  int x = 0, y = 0;

  if(!mWebView)
  {
    return {};
  }

  ewk_view_scroll_pos_get(mWebView, &x, &y);
  return Dali::Vector2(x, y);
}

Dali::Vector2 TizenWebEngineChromium::GetScrollSize() const
{
  int width = 0, height = 0;

  if(!mWebView)
  {
    return {};
  }

  ewk_view_scroll_size_get(mWebView, &width, &height);
  return Dali::Vector2(width, height);
}

Dali::Vector2 TizenWebEngineChromium::GetContentSize() const
{
  int width = 0, height = 0;

  if(!mWebView)
  {
    return {};
  }

  ewk_view_contents_size_get(mWebView, &width, &height);
  return Dali::Vector2(width, height);
}

bool TizenWebEngineChromium::CanGoForward()
{
  if(!mWebView)
  {
    return false;
  }

  return ewk_view_forward_possible(mWebView);
}

void TizenWebEngineChromium::GoForward()
{
  if(!mWebView)
  {
    return;
  }

  ewk_view_forward(mWebView);
}

bool TizenWebEngineChromium::CanGoBack()
{
  if(!mWebView)
  {
    return false;
  }

  return ewk_view_back_possible(mWebView);
}

void TizenWebEngineChromium::GoBack()
{
  if(!mWebView)
  {
    return;
  }

  ewk_view_back(mWebView);
}

void TizenWebEngineChromium::EvaluateJavaScript(const std::string& script, JavaScriptMessageHandlerCallback resultHandler)
{
  mJavaScriptEvaluatedCallback = resultHandler;

  if(!mWebView)
  {
    return;
  }

  ewk_view_script_execute(mWebView, script.c_str(), &TizenWebEngineChromium::OnJavaScriptEvaluated, this);
}

void TizenWebEngineChromium::AddJavaScriptMessageHandler(const std::string& exposedObjectName, JavaScriptMessageHandlerCallback handler)
{
  mJavaScriptInjectedCallbacks.erase(exposedObjectName);
  mJavaScriptInjectedCallbacks.insert(std::pair<std::string, JavaScriptMessageHandlerCallback>(exposedObjectName, handler));

  if(!mWebView)
  {
    return;
  }

  ewk_view_javascript_message_handler_add(mWebView, &TizenWebEngineChromium::OnJavaScriptInjected, exposedObjectName.c_str());
}

void TizenWebEngineChromium::AddJavaScriptEntireMessageHandler(const std::string& exposedObjectName, JavaScriptEntireMessageHandlerCallback handler)
{
  mJavaScriptEntireMessageReceivedCallback = handler;

  if(!mWebView)
  {
    return;
  }

  ewk_view_javascript_message_handler_add(mWebView, &TizenWebEngineChromium::OnJavaScriptEntireMessageReceived, exposedObjectName.c_str());
}

void TizenWebEngineChromium::RegisterJavaScriptAlertCallback(JavaScriptAlertCallback callback)
{
  mJavaScriptAlertCallback = callback;

  if(!mWebView)
  {
    return;
  }

  if(mJavaScriptAlertCallback)
  {
    ewk_view_javascript_alert_callback_set(mWebView, &TizenWebEngineChromium::OnJavaScriptAlert, this);
  }
  else
  {
    ewk_view_javascript_alert_callback_set(mWebView, nullptr, nullptr);
  }
}

void TizenWebEngineChromium::JavaScriptAlertReply()
{
  if(!mWebView)
  {
    return;
  }

  ewk_view_javascript_alert_reply(mWebView);
}

void TizenWebEngineChromium::RegisterJavaScriptConfirmCallback(JavaScriptConfirmCallback callback)
{
  mJavaScriptConfirmCallback = callback;

  if(!mWebView)
  {
    return;
  }

  if(mJavaScriptConfirmCallback)
  {
    ewk_view_javascript_confirm_callback_set(mWebView, &TizenWebEngineChromium::OnJavaScriptConfirm, this);
  }
  else
  {
    ewk_view_javascript_confirm_callback_set(mWebView, nullptr, nullptr);
  }
}

void TizenWebEngineChromium::JavaScriptConfirmReply(bool confirmed)
{
  if(!mWebView)
  {
    return;
  }

  ewk_view_javascript_confirm_reply(mWebView, confirmed);
}

void TizenWebEngineChromium::RegisterJavaScriptPromptCallback(JavaScriptPromptCallback callback)
{
  mJavaScriptPromptCallback = callback;

  if(!mWebView)
  {
    return;
  }

  if(mJavaScriptPromptCallback)
  {
    ewk_view_javascript_prompt_callback_set(mWebView, &TizenWebEngineChromium::OnJavaScriptPrompt, this);
  }
  else
  {
    ewk_view_javascript_prompt_callback_set(mWebView, nullptr, nullptr);
  }
}

void TizenWebEngineChromium::JavaScriptPromptReply(const std::string& result)
{
  if(!mWebView)
  {
    return;
  }

  ewk_view_javascript_prompt_reply(mWebView, result.c_str());
}

void TizenWebEngineChromium::ClearHistory()
{
  if(!mWebView)
  {
    return;
  }

  ewk_view_back_forward_list_clear(mWebView);
}

void TizenWebEngineChromium::ClearAllTilesResources()
{
  if(!mWebView)
  {
    return;
  }

  ewk_view_clear_all_tiles_resources(mWebView);
}

std::string TizenWebEngineChromium::GetUserAgent() const
{
  if(!mWebView)
  {
    return {};
  }

  const char* agent = ewk_view_user_agent_get(mWebView);
  return agent ? std::string(agent) : std::string();
}

void TizenWebEngineChromium::SetUserAgent(const std::string& userAgent)
{
  if(!mWebView)
  {
    return;
  }

  ewk_view_user_agent_set(mWebView, userAgent.c_str());
}

Dali::WebEngineSettings& TizenWebEngineChromium::GetSettings() const
{
  static TizenWebEngineSettings dummy(nullptr);
  return mWebEngineSettings ? *mWebEngineSettings : dummy;
}

Dali::WebEngineBackForwardList& TizenWebEngineChromium::GetBackForwardList() const
{
  static TizenWebEngineBackForwardList dummy(nullptr);
  return mWebEngineBackForwardList ? *mWebEngineBackForwardList : dummy;
}

std::unique_ptr<Dali::WebEngineHitTest> TizenWebEngineChromium::CreateHitTest(int32_t x, int32_t y, Dali::WebEngineHitTest::HitTestMode mode)
{
  // sync...
  Evas*                                   evas    = ecore_evas_get(WebEngineManager::Get().GetWindow());

  if(!mWebView)
  {
    return {};
  }

  Ewk_Hit_Test*                           hitTest = ewk_view_hit_test_new(mWebView, x, y, (int)mode);
  std::unique_ptr<Dali::WebEngineHitTest> webHitTest(new TizenWebEngineHitTest(hitTest, evas, true));
  return webHitTest;
}

bool TizenWebEngineChromium::CreateHitTestAsynchronously(int32_t x, int32_t y, Dali::WebEngineHitTest::HitTestMode mode, WebEngineHitTestCreatedCallback callback)
{
  mHitTestCreatedCallback = callback;

  if(!mWebView)
  {
    return false;
  }

  bool result             = ewk_view_hit_test_request(mWebView, x, y, (int)mode, &TizenWebEngineChromium::OnHitTestCreated, this);
  return result;
}

void TizenWebEngineChromium::SetSize(uint32_t width, uint32_t height)
{
  mWidth  = width;
  mHeight = height;

  if(!mWebView)
  {
    return;
  }

  evas_object_resize(mWebView, mWidth, mHeight);
}

void TizenWebEngineChromium::SetDocumentBackgroundColor(Dali::Vector4 color)
{
  if(!mWebView)
  {
    return;
  }

  ewk_view_bg_color_set(mWebView, color.r * 255, color.g * 255, color.b * 255, color.a * 255);
}

void TizenWebEngineChromium::ClearTilesWhenHidden(bool cleared)
{
  if(!mWebView)
  {
    return;
  }

  ewk_view_clear_tiles_on_hide_enabled_set(mWebView, cleared);
}

void TizenWebEngineChromium::SetTileCoverAreaMultiplier(float multiplier)
{
  if(!mWebView)
  {
    return;
  }

  ewk_view_tile_cover_area_multiplier_set(mWebView, multiplier);
}

void TizenWebEngineChromium::EnableCursorByClient(bool enabled)
{
  if(!mWebView)
  {
    return;
  }

  ewk_view_set_cursor_by_client(mWebView, enabled);
}

std::string TizenWebEngineChromium::GetSelectedText() const
{
  if(!mWebView)
  {
    return {};
  }

  const char* text = ewk_view_text_selection_text_get(mWebView);
  return text ? std::string(text) : std::string();
}

bool TizenWebEngineChromium::SendTouchEvent(const Dali::TouchEvent& touch)
{
#if defined(OS_TIZEN_TV)
  return FeedMouseEvent(touch);
#else
  return FeedTouchEvent(touch);
#endif
}

bool TizenWebEngineChromium::FeedMouseEvent(const TouchEvent& touch)
{
  Ewk_Mouse_Button_Type type = (Ewk_Mouse_Button_Type)0;
  switch(touch.GetMouseButton(0))
  {
    case MouseButton::PRIMARY:
    {
      type = EWK_Mouse_Button_Left;
      break;
    }
    case MouseButton::TERTIARY:
    {
      type = EWK_Mouse_Button_Middle;
      break;
    }
    case MouseButton::SECONDARY:
    {
      type = EWK_Mouse_Button_Right;
      break;
    }
    default:
    {
      break;
    }
  }

  if(!mWebView)
  {
    return false;
  }

  switch(touch.GetState(0))
  {
    case PointState::DOWN:
    {
      float x = touch.GetScreenPosition(0).x;
      float y = touch.GetScreenPosition(0).y;
      ewk_view_feed_mouse_down(mWebView, type, x, y);
      break;
    }
    case PointState::UP:
    {
      float x = touch.GetScreenPosition(0).x;
      float y = touch.GetScreenPosition(0).y;
      ewk_view_feed_mouse_up(mWebView, type, x, y);
      break;
    }
    case PointState::MOTION:
    {
      float x = touch.GetScreenPosition(0).x;
      float y = touch.GetScreenPosition(0).y;
      ewk_view_feed_mouse_move(mWebView, x, y);
      break;
    }
    default:
    {
      break;
    }
  }
  return false;
}

bool TizenWebEngineChromium::FeedTouchEvent(const TouchEvent& touch)
{
  Ewk_Touch_Event_Type   type  = EWK_TOUCH_START;
  Evas_Touch_Point_State state = EVAS_TOUCH_POINT_DOWN;

  bool fed = false;

  if(!mWebView)
  {
    return false;
  }

  for(std::size_t i = 0; i < touch.GetPointCount(); i++)
  {
    switch(touch.GetState(i))
    {
      case PointState::DOWN:
      {
        type  = EWK_TOUCH_START;
        state = EVAS_TOUCH_POINT_DOWN;
        break;
      }
      case PointState::UP:
      {
        type  = EWK_TOUCH_END;
        state = EVAS_TOUCH_POINT_UP;
        break;
      }
      case PointState::MOTION:
      {
        type  = EWK_TOUCH_MOVE;
        state = EVAS_TOUCH_POINT_MOVE;
        break;
      }
      case PointState::INTERRUPTED:
      {
        type  = EWK_TOUCH_CANCEL;
        state = EVAS_TOUCH_POINT_CANCEL;
        break;
      }
      default:
      {
        break;
      }
    }

    Eina_List*      pointList = 0;
    Ewk_Touch_Point point;
    point.id    = i;
    point.x     = touch.GetScreenPosition(i).x;
    point.y     = touch.GetScreenPosition(i).y;
    point.state = state;
    pointList   = eina_list_append(pointList, &point);
    fed         = ewk_view_feed_touch_event(mWebView, type, pointList, 0);
    eina_list_free(pointList);
    if(!fed)
    {
      break;
    }
  }
  return fed;
}

void TizenWebEngineChromium::ResetDaliImageSource()
{
  mDaliImageSrc = CreateNativeImage();
}

bool TizenWebEngineChromium::SendKeyEvent(const Dali::KeyEvent& keyEvent)
{
  void* evasKeyEvent = 0;

  if(!mWebView)
  {
    return false;
  }

  if(keyEvent.GetState() == Dali::KeyEvent::DOWN)
  {
    Evas_Event_Key_Down downEvent;
    memset(&downEvent, 0, sizeof(Evas_Event_Key_Down));

    downEvent.timestamp = keyEvent.GetTime();
    downEvent.keyname   = const_cast<char*>(keyEvent.GetKeyName().CStr());
    downEvent.key       = keyEvent.GetLogicalKey().CStr();
    downEvent.string    = keyEvent.GetKeyString().CStr();
    downEvent.keycode   = keyEvent.GetKeyCode();
    Evas* evas          = ecore_evas_get(WebEngineManager::Get().GetWindow());
    ecore_event_evas_modifier_lock_update(evas, (unsigned int)keyEvent.GetKeyModifier());
    downEvent.modifiers = const_cast<Evas_Modifier*>(evas_key_modifier_get(evas));
    downEvent.locks     = const_cast<Evas_Lock*>(evas_key_lock_get(evas));
    downEvent.dev       = evas_device_get(evas, keyEvent.GetDeviceName().CStr());

    evasKeyEvent = static_cast<void*>(&downEvent);
    ewk_view_send_key_event(mWebView, evasKeyEvent, true);
  }
  else
  {
    Evas_Event_Key_Up upEvent;
    memset(&upEvent, 0, sizeof(Evas_Event_Key_Up));

    upEvent.timestamp = keyEvent.GetTime();
    upEvent.keyname   = const_cast<char*>(keyEvent.GetKeyName().CStr());
    upEvent.key       = keyEvent.GetLogicalKey().CStr();
    upEvent.string    = keyEvent.GetKeyString().CStr();
    upEvent.keycode   = keyEvent.GetKeyCode();
    Evas* evas        = ecore_evas_get(WebEngineManager::Get().GetWindow());
    ecore_event_evas_modifier_lock_update(evas, (unsigned int)keyEvent.GetKeyModifier());
    upEvent.modifiers = const_cast<Evas_Modifier*>(evas_key_modifier_get(evas));
    upEvent.locks     = const_cast<Evas_Lock*>(evas_key_lock_get(evas));
    upEvent.dev       = evas_device_get(evas, keyEvent.GetDeviceName().CStr());

    evasKeyEvent = static_cast<void*>(&upEvent);
    ewk_view_send_key_event(mWebView, evasKeyEvent, false);
  }
  return false;
}

bool TizenWebEngineChromium::SendHoverEvent(const Dali::HoverEvent& event)
{
  if(!mWebView)
  {
    return false;
  }

  switch(event.GetState(0))
  {
    case PointState::MOTION:
    {
      float x = event.GetScreenPosition(0).x;
      float y = event.GetScreenPosition(0).y;
      ewk_view_feed_mouse_move(mWebView, x, y);
      break;
    }
    default:
    {
      break;
    }
  }
  return false;
}

bool TizenWebEngineChromium::SendWheelEvent(const Dali::WheelEvent& wheel)
{
  Eina_Bool direction = wheel.GetDirection() ? false : true;
  int       step      = wheel.GetDelta();
  float     x         = wheel.GetPoint().x;
  float     y         = wheel.GetPoint().y;

  if(!mWebView)
  {
    return false;
  }

  ewk_view_feed_mouse_wheel(mWebView, direction, step, x, y);
  return false;
}

void TizenWebEngineChromium::ExitFullscreen()
{
  if(!mWebView)
  {
    return;
  }

  ewk_view_fullscreen_exit(mWebView);
}

void TizenWebEngineChromium::SetFocus(bool focused)
{
  ecore_evas_focus_set(WebEngineManager::Get().GetWindow(), focused);

  if(!mWebView)
  {
    return;
  }

  ewk_view_focus_set(mWebView, focused);
}

bool TizenWebEngineChromium::SetImePositionAndAlignment(Dali::Vector2 position, int alignment)
{
  if(!mWebView)
  {
    return false;
  }

#ifdef OVER_TIZEN_VERSION_9
  return ewk_view_ime_position_align_set(mWebView, position.x, position.y, (Ewk_Ime_Position_Align)alignment);
#else
  return false;
#endif
}

void TizenWebEngineChromium::SetCursorThemeName(const std::string themeName)
{
  Ecore_Wl2_Display* display = ecore_wl2_connected_display_get(nullptr);
  Ecore_Wl2_Input*   input   = ecore_wl2_input_default_input_get(display);
  ecore_wl2_input_cursor_theme_name_set(input, themeName.c_str());
}

void TizenWebEngineChromium::EnableMouseEvents(bool enabled)
{
  if(!mWebView)
  {
    return;
  }

  ewk_view_mouse_events_enabled_set(mWebView, enabled);
}

void TizenWebEngineChromium::EnableKeyEvents(bool enabled)
{
  if(!mWebView)
  {
    return;
  }

  ewk_view_key_events_enabled_set(mWebView, enabled);
}

void TizenWebEngineChromium::SetPageZoomFactor(float zoomFactor)
{
  if(!mWebView)
  {
    return;
  }

  ewk_view_page_zoom_set(mWebView, zoomFactor);
}

float TizenWebEngineChromium::GetPageZoomFactor() const
{
  if(!mWebView)
  {
    return -1.0f;
  }

  return ewk_view_page_zoom_get(mWebView);
}

void TizenWebEngineChromium::SetTextZoomFactor(float zoomFactor)
{
  if(!mWebView)
  {
    return;
  }

  ewk_view_text_zoom_set(mWebView, zoomFactor);
}

float TizenWebEngineChromium::GetTextZoomFactor() const
{
  if(!mWebView)
  {
    return -1.0f;
  }

  return ewk_view_text_zoom_get(mWebView);
}

float TizenWebEngineChromium::GetLoadProgressPercentage() const
{
  if(!mWebView)
  {
    return -1.0f;
  }

  return ewk_view_load_progress_get(mWebView);
}

void TizenWebEngineChromium::SetScaleFactor(float scaleFactor, Dali::Vector2 point)
{
  if(!mWebView)
  {
    return;
  }

  ewk_view_scale_set(mWebView, scaleFactor, point.x, point.y);
}

float TizenWebEngineChromium::GetScaleFactor() const
{
  if(!mWebView)
  {
    return -1.0f;
  }

  return ewk_view_scale_get(mWebView);
}

bool TizenWebEngineChromium::RequestPageVisibility(PageVisibilityState state)
{
  if(!mWebView)
  {
    return false;
  }

  return ewk_view_page_visibility_state_set(mWebView, static_cast<Ewk_Page_Visibility_State>(state), false);
}

void TizenWebEngineChromium::SetAtkUsageAllowed(bool allowed)
{
  if(!mWebView)
  {
    return;
  }

  ewk_view_atk_deactivation_by_app(mWebView, allowed);
}

void TizenWebEngineChromium::SetSoftwareAudioDecodingEnabled(bool enabled)
{
  if(!mWebView)
  {
    return;
  }

  ewk_view_sw_audio_decoding_set(mWebView, enabled);
}

void TizenWebEngineChromium::SetMousePointerSupportEnabled(bool enabled)
{
  if(!mWebView)
  {
    return;
  }

  ewk_view_mouse_pointer_support_set(mWebView, enabled);
}

void TizenWebEngineChromium::ActivateAccessibility(bool activated)
{
  if(!mWebView)
  {
    return;
  }

  ewk_view_atk_deactivation_by_app(mWebView, activated);
}

void TizenWebEngineChromium::FeedMouseWheel(bool yDirection, int step, int x, int y)
{
  if(!mWebView)
  {
    return;
  }

  ewk_view_feed_mouse_wheel(mWebView, (Eina_Bool)yDirection, step, x, y);
}

void TizenWebEngineChromium::SetVideoHole(bool enabled, bool isWaylandWindow)
{
  Ecore_Wl2_Window* win = AnyCast<Ecore_Wl2_Window*>(Adaptor::Get().GetNativeWindowHandle());

  if(!mWebView)
  {
    return;
  }

  ewk_view_set_support_video_hole(mWebView, win, enabled, isWaylandWindow ? EINA_TRUE : EINA_FALSE);
}

Devel::Accessibility::Address TizenWebEngineChromium::GetAccessibilityAddress()
{
  static const char plugIdKey[] = "__PlugID";
  static const char rootPath[]  = "root";

  std::string_view plugId;

  if(!mWebView)
  {
    return {};
  }

  if(auto* data = static_cast<const char*>(evas_object_data_get(mWebView, plugIdKey)))
  {
    plugId = {data};
  }

  // We expect plugId to be of the form ":1.23:/org/a11y/atspi/accessible/root"
  auto pos = plugId.rfind(':');
  if(pos == std::string_view::npos || pos == 0)
  {
    DALI_LOG_ERROR("Cannot parse PlugID set by Chromium: %s = \"%s\"", plugIdKey, plugId.data());
    return {};
  }

  return {std::string{plugId.substr(0, pos)}, rootPath};
}

bool TizenWebEngineChromium::SetVisibility(bool visible)
{
  if(!mWebView)
  {
    return false;
  }

  return ewk_view_visibility_set(mWebView, visible);
}

bool TizenWebEngineChromium::HighlightText(const std::string& text, Dali::WebEnginePlugin::FindOption options, uint32_t maxMatchCount)
{
  if(!mWebView)
  {
    return false;
  }

  return ewk_view_text_find(mWebView, text.c_str(), (Ewk_Find_Options)options, maxMatchCount);
}

void TizenWebEngineChromium::AddDynamicCertificatePath(const std::string& host, const std::string& certPath)
{
  if(!mWebView)
  {
    return;
  }

  ewk_view_add_dynamic_certificate_path(mWebView, host.c_str(), certPath.c_str());
}

Dali::PixelData TizenWebEngineChromium::GetScreenshot(Dali::BoundsInteger viewArea, float scaleFactor)
{
  Eina_Rectangle rect;
  EINA_RECTANGLE_SET(&rect, viewArea.x, viewArea.y, viewArea.width, viewArea.height);
  Evas*        evas           = ecore_evas_get(WebEngineManager::Get().GetWindow());

  if(!mWebView)
  {
    return {};
  }

  Evas_Object* snapShotObject = ewk_view_screenshot_contents_get(mWebView, rect, scaleFactor, evas);
  if(!snapShotObject)
  {
    return Dali::PixelData();
  }
  return ConvertImageColorSpace(snapShotObject);
}

bool TizenWebEngineChromium::GetScreenshotAsynchronously(Dali::BoundsInteger viewArea, float scaleFactor, ScreenshotCapturedCallback callback)
{
  mScreenshotCapturedCallback = callback;
  Eina_Rectangle rect;
  EINA_RECTANGLE_SET(&rect, viewArea.x, viewArea.y, viewArea.width, viewArea.height);
  Evas* evas = ecore_evas_get(WebEngineManager::Get().GetWindow());

  if(!mWebView)
  {
    return false;
  }

  return ewk_view_screenshot_contents_get_async(mWebView, rect, scaleFactor, evas, &TizenWebEngineChromium::OnScreenshotCaptured, this);
}

bool TizenWebEngineChromium::CheckVideoPlayingAsynchronously(VideoPlayingCallback callback)
{
  mVideoPlayingCallback = callback;

  if(!mWebView)
  {
    return false;
  }

  return ewk_view_is_video_playing(mWebView, &TizenWebEngineChromium::OnVideoPlaying, this);
}

void TizenWebEngineChromium::GetPlainTextAsynchronously(PlainTextReceivedCallback callback)
{
  mPlainTextReceivedCallback = callback;

  if(!mWebView)
  {
    return;
  }

  ewk_view_plain_text_get(mWebView, &TizenWebEngineChromium::OnPlainTextReceived, this);
}

void TizenWebEngineChromium::WebAuthenticationCancel()
{
  if(!mWebView)
  {
    return;
  }

#ifdef OVER_TIZEN_VERSION_9
  ewk_view_webauthn_cancel(mWebView);
#endif
}

void TizenWebEngineChromium::RemoveJavaScriptMessageHandler(const std::string& exposedObjectName)
{
  // NOT IMPLEMENTED: Chromium has no corresponding operation.
}

void TizenWebEngineChromium::RegisterGeolocationPermissionCallback(GeolocationPermissionCallback callback)
{
  mGeolocationPermissionCallback = callback;

  if(!mWebView)
  {
    return;
  }

  ewk_view_geolocation_permission_callback_set(mWebView, &TizenWebEngineChromium::OnGeolocationPermission, this);
}

void TizenWebEngineChromium::RegisterUserMediaPermissionRequestCallback(WebEngineUserMediaPermissionRequestCallback callback)
{
  mUserMediaPermissionRequestCallback = callback;

  if(!mWebView)
  {
    return;
  }

  ewk_view_user_media_permission_callback_set(mWebView, &TizenWebEngineChromium::OnUserMediaPermissonRequest, this);
}

void TizenWebEngineChromium::UpdateDisplayArea(Dali::BoundsInteger displayArea)
{
  // Size was changed. Destroy previous native image, and create new one.
  ResetDaliImageSource();
  SetSize(displayArea.width, displayArea.height);

  if(!mWebView)
  {
    return;
  }

  evas_object_move(mWebView, displayArea.x, displayArea.y);
  evas_object_geometry_set(mWebView, displayArea.x, displayArea.y, displayArea.width, displayArea.height);
}

void TizenWebEngineChromium::EnableVideoHole(bool enabled)
{
  Ecore_Wl2_Window* win = AnyCast<Ecore_Wl2_Window*>(Adaptor::Get().GetNativeWindowHandle());

  if(!mWebView)
  {
    return;
  }

  ewk_view_set_support_video_hole(mWebView, win, enabled, EINA_FALSE);
}

void TizenWebEngineChromium::RegisterFrameRenderedCallback(WebEngineFrameRenderedCallback callback)
{
  mFrameRenderedCallback = callback;
}

void TizenWebEngineChromium::RegisterPageLoadStartedCallback(WebEnginePageLoadCallback callback)
{
  mLoadStartedCallback = callback;
}

void TizenWebEngineChromium::RegisterPageLoadInProgressCallback(WebEnginePageLoadCallback callback)
{
  mLoadInProgressCallback = callback;
}

void TizenWebEngineChromium::RegisterPageLoadFinishedCallback(WebEnginePageLoadCallback callback)
{
  mLoadFinishedCallback = callback;
}

void TizenWebEngineChromium::RegisterPageLoadErrorCallback(WebEnginePageLoadErrorCallback callback)
{
  mLoadErrorCallback = callback;
}

void TizenWebEngineChromium::RegisterScrollEdgeReachedCallback(WebEngineScrollEdgeReachedCallback callback)
{
  mScrollEdgeReachedCallback = callback;
}

void TizenWebEngineChromium::RegisterOverScrolledCallback(WebEngineOverScrolledCallback callback)
{
  mOverScrolledCallback = callback;
}

void TizenWebEngineChromium::RegisterUrlChangedCallback(WebEngineUrlChangedCallback callback)
{
  mUrlChangedCallback = callback;
}

void TizenWebEngineChromium::RegisterFormRepostDecidedCallback(WebEngineFormRepostDecidedCallback callback)
{
  mFormRepostDecidedCallback = callback;
}

void TizenWebEngineChromium::RegisterConsoleMessageReceivedCallback(WebEngineConsoleMessageReceivedCallback callback)
{
  mConsoleMessageReceivedCallback = callback;
}

void TizenWebEngineChromium::RegisterResponsePolicyDecidedCallback(WebEngineResponsePolicyDecidedCallback callback)
{
  mResponsePolicyDecidedCallback = callback;
}

void TizenWebEngineChromium::RegisterNavigationPolicyDecidedCallback(WebEngineNavigationPolicyDecidedCallback callback)
{
  mNavigationPolicyDecidedCallback = callback;
}

void TizenWebEngineChromium::RegisterNewWindowPolicyDecidedCallback(WebEngineNewWindowPolicyDecidedCallback callback)
{
  mNewWindowPolicyDecidedCallback = callback;
}

void TizenWebEngineChromium::RegisterNewWindowCreatedCallback(WebEngineNewWindowCreatedCallback callback)
{
  mNewWindowCreatedCallback = callback;
}

void TizenWebEngineChromium::RegisterCertificateConfirmedCallback(WebEngineCertificateCallback callback)
{
  mCertificateConfirmedCallback = callback;
}

void TizenWebEngineChromium::RegisterSslCertificateChangedCallback(WebEngineCertificateCallback callback)
{
  mSslCertificateChangedCallback = callback;
}

void TizenWebEngineChromium::RegisterHttpAuthHandlerCallback(WebEngineHttpAuthHandlerCallback callback)
{
  mHttpAuthHandlerCallback = callback;

  if(!mWebView)
  {
    return;
  }

  if(mHttpAuthHandlerCallback)
  {
    ewk_view_authentication_callback_set(mWebView, &TizenWebEngineChromium::OnAuthenticationChallenged, this);
  }
  else
  {
    ewk_view_authentication_callback_set(mWebView, nullptr, nullptr);
  }
}

void TizenWebEngineChromium::RegisterContextMenuShownCallback(WebEngineContextMenuShownCallback callback)
{
  mContextMenuShownCallback = callback;
}

void TizenWebEngineChromium::RegisterContextMenuHiddenCallback(WebEngineContextMenuHiddenCallback callback)
{
  mContextMenuHiddenCallback = callback;
}

void TizenWebEngineChromium::RegisterFullscreenEnteredCallback(WebEngineFullscreenEnteredCallback callback)
{
  mFullscreenEnteredCallback = callback;
}

void TizenWebEngineChromium::RegisterFullscreenExitedCallback(WebEngineFullscreenExitedCallback callback)
{
  mFullscreenExitedCallback = callback;
}

void TizenWebEngineChromium::RegisterTextFoundCallback(WebEngineTextFoundCallback callback)
{
  mTextFoundCallback = callback;
}

void TizenWebEngineChromium::RegisterWebAuthDisplayQRCallback(WebEngineWebAuthDisplayQRCallback callback)
{
  mWebAuthDisplayQRCallback = callback;
}

void TizenWebEngineChromium::RegisterWebAuthResponseCallback(WebEngineWebAuthResponseCallback callback)
{
  mWebAuthResponseCallback = callback;
}

void TizenWebEngineChromium::RegisterFileChooserRequestedCallback(WebEngineFileChooserRequestedCallback callback)
{
  mFileChooserRequestedCallback = callback;
}

void TizenWebEngineChromium::RegisterWebProcessCrashedCallback(WebEngineWebProcessCrashedCallback callback)
{
  mWebProcessCrashedCallback = callback;
}

void TizenWebEngineChromium::RegisterDeviceConnectionChangedCallback(WebEngineDeviceConnectionChangedCallback callback)
{
  mDeviceConnectionChangedCallback = callback;
}

void TizenWebEngineChromium::RegisterDeviceListGetCallback(WebEngineDeviceListGetCallback callback)
{
  mDeviceListGetCallback = callback;

  if(!mWebView)
  {
    return;
  }

  ewk_view_media_device_list_get(mWebView, TizenWebEngineChromium::OnDeviceListGet, this);
}

void TizenWebEngineChromium::RegisterPlaybackVideoReadyCallback(WebEnginePlaybackVideoReadyCallback callback)
{
  mPlaybackVideoReadyCallback = callback;
}

void TizenWebEngineChromium::RegisterPlaybackVideoStartedCallback(WebEnginePlaybackVideoStartedCallback callback)
{
  mPlaybackVideoStartedCallback = callback;
}

void TizenWebEngineChromium::RegisterPlaybackVideoFinishedCallback(WebEnginePlaybackVideoFinishedCallback callback)
{
  mPlaybackVideoFinishedCallback = callback;
}

void TizenWebEngineChromium::RegisterPlaybackVideoStoppedCallback(WebEnginePlaybackVideoStoppedCallback callback)
{
  mPlaybackVideoStoppedCallback = callback;
}

void TizenWebEngineChromium::RegisterPlaybackVideoPausedCallback(WebEnginePlaybackVideoPausedCallback callback)
{
  mPlaybackVideoPausedCallback = callback;
}

Dali::PixelData TizenWebEngineChromium::ConvertImageColorSpace(Evas_Object* image)
{
  // color-space is argb8888.
  uint8_t* pixelBuffer = (uint8_t*)evas_object_image_data_get(image, false);
  if(!pixelBuffer)
  {
    return Dali::PixelData();
  }

  int width = 0, height = 0;
  evas_object_image_size_get(image, &width, &height);

  uint32_t bufferSize      = width * height * 4;
  uint8_t* convertedBuffer = new uint8_t[bufferSize];
  std::memcpy(convertedBuffer, pixelBuffer, bufferSize);

  return Dali::PixelData::New(convertedBuffer, bufferSize, width, height, Dali::Pixel::Format::RGBA8888, Dali::PixelData::ReleaseFunction::DELETE_ARRAY);
}

void TizenWebEngineChromium::UpdateImage(tbm_surface_h buffer)
{
  if(!buffer)
  {
    return;
  }

  uint32_t width  = tbm_surface_get_width(buffer);
  uint32_t height = tbm_surface_get_height(buffer);

  // Upldate source only if buffer size is equal with current image
  if(mWidth == width && mHeight == height)
  {
    Any source(buffer);
    mDaliImageSrc->SetSource(source);
    Dali::Adaptor::Get().RequestProcessEventsAndUpdate();
    ExecuteCallback(mFrameRenderedCallback);
  }
  else
  {
    DALI_LOG_DEBUG_INFO("(WebEngine) WebEngine size not matched with buffer (WebEngine size is %ux%u, but buffer size is %ux%u)\n", mWidth, mHeight, width, height);
  }
}

void TizenWebEngineChromium::OnFrameRendered(void* data, Evas_Object*, void* buffer)
{
  auto pThis = static_cast<TizenWebEngineChromium*>(data);
  pThis->UpdateImage(static_cast<tbm_surface_h>(buffer));
}

void TizenWebEngineChromium::OnLoadStarted(void* data, Evas_Object*, void*)
{
  auto pThis = static_cast<TizenWebEngineChromium*>(data);
  DALI_LOG_RELEASE_INFO("#LoadStarted : %s\n", pThis->GetUrl().c_str());
  ExecuteCallback(pThis->mLoadStartedCallback, pThis->GetUrl());
}

void TizenWebEngineChromium::OnLoadInProgress(void* data, Evas_Object*, void*)
{
  auto pThis = static_cast<TizenWebEngineChromium*>(data);
  DALI_LOG_RELEASE_INFO("#LoadInProgress : %s\n", pThis->GetUrl().c_str());
  ExecuteCallback(pThis->mLoadInProgressCallback, pThis->GetUrl().c_str());
}

void TizenWebEngineChromium::OnLoadFinished(void* data, Evas_Object*, void*)
{
  auto pThis = static_cast<TizenWebEngineChromium*>(data);
  DALI_LOG_RELEASE_INFO("#LoadFinished : %s\n", pThis->GetUrl().c_str());
  ExecuteCallback(pThis->mLoadFinishedCallback, pThis->GetUrl());
}

void TizenWebEngineChromium::OnLoadError(void* data, Evas_Object*, void* rawError)
{
  auto                                      pThis = static_cast<TizenWebEngineChromium*>(data);
  Ewk_Error*                                error = static_cast<Ewk_Error*>(rawError);
  std::unique_ptr<Dali::WebEngineLoadError> loadError(new TizenWebEngineLoadError(error));
  DALI_LOG_RELEASE_INFO("#LoadError : %s\n", loadError->GetUrl().c_str());
  ExecuteCallback(pThis->mLoadErrorCallback, std::move(loadError));
}

void TizenWebEngineChromium::OnUrlChanged(void* data, Evas_Object*, void* newUrl)
{
  auto        pThis = static_cast<TizenWebEngineChromium*>(data);
  std::string url;
  if(newUrl != nullptr)
  {
    url = static_cast<char*>(newUrl);
    DALI_LOG_RELEASE_INFO("#UrlChanged : %s\n", url.c_str());
  }
  ExecuteCallback(pThis->mUrlChangedCallback, url);
}

void TizenWebEngineChromium::OnConsoleMessageReceived(void* data, Evas_Object*, void* eventInfo)
{
  auto                                           pThis   = static_cast<TizenWebEngineChromium*>(data);
  Ewk_Console_Message*                           message = static_cast<Ewk_Console_Message*>(eventInfo);
  std::unique_ptr<Dali::WebEngineConsoleMessage> webConsoleMessage(new TizenWebEngineConsoleMessage(message));
  DALI_LOG_RELEASE_INFO("#ConsoleMessageReceived : %s\n", webConsoleMessage->GetSource().c_str());
  ExecuteCallback(pThis->mConsoleMessageReceivedCallback, std::move(webConsoleMessage));
}

void TizenWebEngineChromium::OnDeviceConnectionChanged(void* data, Evas_Object* obj, void* info)
{
  auto pThis       = static_cast<TizenWebEngineChromium*>(data);
  int* device_type = (int*)info;

  DALI_LOG_RELEASE_INFO("#DeviceConnectionChanged : device_type=%d\n", *device_type);
  ExecuteCallback(pThis->mDeviceConnectionChangedCallback, *device_type);
}

void TizenWebEngineChromium::OnDeviceListGet(EwkMediaDeviceInfo* device_list, int size, void* user_data)
{
  auto pThis = static_cast<TizenWebEngineChromium*>(user_data);

  pThis->mDeviceListGet = new TizenWebEngineDeviceListGet(device_list, size);
  ExecuteCallback(pThis->mDeviceListGetCallback, pThis->mDeviceListGet, (int32_t)size);
}

void TizenWebEngineChromium::OnEdgeLeft(void* data, Evas_Object*, void*)
{
  DALI_LOG_RELEASE_INFO("#ScrollEdgeReached : LEFT\n");
  auto pThis = static_cast<TizenWebEngineChromium*>(data);
  ExecuteCallback(pThis->mScrollEdgeReachedCallback, Dali::WebEnginePlugin::ScrollEdge::LEFT);
}

void TizenWebEngineChromium::OnEdgeRight(void* data, Evas_Object*, void*)
{
  DALI_LOG_RELEASE_INFO("#ScrollEdgeReached : RIGHT\n");
  auto pThis = static_cast<TizenWebEngineChromium*>(data);
  ExecuteCallback(pThis->mScrollEdgeReachedCallback, Dali::WebEnginePlugin::ScrollEdge::RIGHT);
}

void TizenWebEngineChromium::OnEdgeTop(void* data, Evas_Object*, void*)
{
  DALI_LOG_RELEASE_INFO("#ScrollEdgeReached : TOP\n");
  auto pThis = static_cast<TizenWebEngineChromium*>(data);
  ExecuteCallback(pThis->mScrollEdgeReachedCallback, Dali::WebEnginePlugin::ScrollEdge::TOP);
}

void TizenWebEngineChromium::OnEdgeBottom(void* data, Evas_Object*, void*)
{
  DALI_LOG_RELEASE_INFO("#ScrollEdgeReached : BOTTOM\n");
  auto pThis = static_cast<TizenWebEngineChromium*>(data);
  ExecuteCallback(pThis->mScrollEdgeReachedCallback, Dali::WebEnginePlugin::ScrollEdge::BOTTOM);
}

void TizenWebEngineChromium::OnOverScrolledLeft(void* data, Evas_Object*, void*)
{
  DALI_LOG_RELEASE_INFO("#OverScrolled : LEFT\n");
  auto pThis = static_cast<TizenWebEngineChromium*>(data);
  ExecuteCallback(pThis->mOverScrolledCallback, Dali::WebEnginePlugin::OverScrolled::LEFT);
}

void TizenWebEngineChromium::OnOverScrolledRight(void* data, Evas_Object*, void*)
{
  DALI_LOG_RELEASE_INFO("#OverScrolled : RIGHT\n");
  auto pThis = static_cast<TizenWebEngineChromium*>(data);
  ExecuteCallback(pThis->mOverScrolledCallback, Dali::WebEnginePlugin::OverScrolled::RIGHT);
}

void TizenWebEngineChromium::OnOverScrolledTop(void* data, Evas_Object*, void*)
{
  DALI_LOG_RELEASE_INFO("#OverScrolled : TOP\n");
  auto pThis = static_cast<TizenWebEngineChromium*>(data);
  ExecuteCallback(pThis->mOverScrolledCallback, Dali::WebEnginePlugin::OverScrolled::TOP);
}

void TizenWebEngineChromium::OnOverScrolledBottom(void* data, Evas_Object*, void*)
{
  DALI_LOG_RELEASE_INFO("#OverScrolled : BOTTOM\n");
  auto pThis = static_cast<TizenWebEngineChromium*>(data);
  ExecuteCallback(pThis->mOverScrolledCallback, Dali::WebEnginePlugin::OverScrolled::BOTTOM);
}

void TizenWebEngineChromium::OnFormRepostDecided(void* data, Evas_Object*, void* eventInfo)
{
  DALI_LOG_RELEASE_INFO("#FormRepostDecidedRequest\n");
  auto                                               pThis           = static_cast<TizenWebEngineChromium*>(data);
  Ewk_Form_Repost_Decision_Request*                  decisionRequest = static_cast<Ewk_Form_Repost_Decision_Request*>(eventInfo);
  std::unique_ptr<Dali::WebEngineFormRepostDecision> webDecisionRequest(new TizenWebEngineFormRepostDecision(decisionRequest));
  ExecuteCallback(pThis->mFormRepostDecidedCallback, std::move(webDecisionRequest));
}

void TizenWebEngineChromium::OnResponsePolicyDecided(void* data, Evas_Object*, void* policy)
{
  DALI_LOG_RELEASE_INFO("#ResponsePolicyDecided.\n");
  auto                                           pThis          = static_cast<TizenWebEngineChromium*>(data);
  Ewk_Policy_Decision*                           policyDecision = static_cast<Ewk_Policy_Decision*>(policy);
  std::unique_ptr<Dali::WebEnginePolicyDecision> webPolicyDecision(new TizenWebEnginePolicyDecision(policyDecision));
  ExecuteCallback(pThis->mResponsePolicyDecidedCallback, std::move(webPolicyDecision));
}

void TizenWebEngineChromium::OnNavigationPolicyDecided(void* data, Evas_Object*, void* policy)
{
  DALI_LOG_RELEASE_INFO("#NavigationPolicyDecided.\n");
  auto                                           pThis          = static_cast<TizenWebEngineChromium*>(data);
  Ewk_Policy_Decision*                           policyDecision = static_cast<Ewk_Policy_Decision*>(policy);
  std::unique_ptr<Dali::WebEnginePolicyDecision> webPolicyDecision(new TizenWebEnginePolicyDecision(policyDecision));
  ExecuteCallback(pThis->mNavigationPolicyDecidedCallback, std::move(webPolicyDecision));
}

void TizenWebEngineChromium::OnNewWindowPolicyDecided(void* data, Evas_Object*, void* policy)
{
  DALI_LOG_RELEASE_INFO("#NewWindowPolicyDecided.\n");
  auto                                           pThis          = static_cast<TizenWebEngineChromium*>(data);
  Ewk_Policy_Decision*                           policyDecision = static_cast<Ewk_Policy_Decision*>(policy);
  std::unique_ptr<Dali::WebEnginePolicyDecision> webPolicyDecision(new TizenWebEnginePolicyDecision(policyDecision));
  ExecuteCallback(pThis->mNewWindowPolicyDecidedCallback, std::move(webPolicyDecision));
}

void TizenWebEngineChromium::OnNewWindowCreated(void* data, Evas_Object*, void* out_view)
{
  DALI_LOG_RELEASE_INFO("#NewWindowCreated.\n");
  auto                   pThis     = static_cast<TizenWebEngineChromium*>(data);
  Dali::WebEnginePlugin* outPlugin = nullptr;
  ExecuteCallback(pThis->mNewWindowCreatedCallback, outPlugin);
  if(outPlugin)
  {
    *static_cast<Evas_Object**>(out_view) = WebEngineManager::Get().Find(outPlugin);
  }
  else
  {
    DALI_LOG_ERROR("Failed to create a new window.\n");
  }
}

void TizenWebEngineChromium::SetCloseRequestedCallback(std::function<void()> callback)
{
  mCloseRequestedCallback = std::move(callback);
}

void TizenWebEngineChromium::OnCloseRequested(void* data, Evas_Object*, void*)
{
  auto* self = static_cast<TizenWebEngineChromium*>(data);
  ExecuteCallback(self->mCloseRequestedCallback);
}

void TizenWebEngineChromium::SetImeOpenedCallback(std::function<void()> callback)
{
  mImeOpenedCallback = std::move(callback);
}

void TizenWebEngineChromium::OnImeOpened(void* data, Evas_Object*, void*)
{
  auto* self = static_cast<TizenWebEngineChromium*>(data);
  ExecuteCallback(self->mImeOpenedCallback);
}

void TizenWebEngineChromium::SetImeClosedCallback(std::function<void()> callback)
{
  mImeClosedCallback = std::move(callback);
}

void TizenWebEngineChromium::OnImeClosed(void* data, Evas_Object*, void*)
{
  auto* self = static_cast<TizenWebEngineChromium*>(data);
  ExecuteCallback(self->mImeClosedCallback);
}

void TizenWebEngineChromium::OnCertificateConfirmed(void* data, Evas_Object*, void* eventInfo)
{
  DALI_LOG_RELEASE_INFO("#CertificateConfirmed.\n");
  auto                                        pThis          = static_cast<TizenWebEngineChromium*>(data);
  Ewk_Certificate_Policy_Decision*            policyDecision = static_cast<Ewk_Certificate_Policy_Decision*>(eventInfo);
  std::unique_ptr<Dali::WebEngineCertificate> webPolicyDecision(new TizenWebEngineCertificate(policyDecision));
  ExecuteCallback(pThis->mCertificateConfirmedCallback, std::move(webPolicyDecision));
}

void TizenWebEngineChromium::OnSslCertificateChanged(void* data, Evas_Object*, void* eventInfo)
{
  DALI_LOG_RELEASE_INFO("#SslCertificateChanged.\n");
  auto                                        pThis = static_cast<TizenWebEngineChromium*>(data);
  Ewk_Certificate_Info*                       info  = static_cast<Ewk_Certificate_Info*>(eventInfo);
  std::unique_ptr<Dali::WebEngineCertificate> webCertiInfo(new TizenWebEngineCertificate(info));
  ExecuteCallback(pThis->mSslCertificateChangedCallback, std::move(webCertiInfo));
}

void TizenWebEngineChromium::OnContextMenuShown(void* data, Evas_Object*, void* eventInfo)
{
  DALI_LOG_RELEASE_INFO("#ContextMenuShown.\n");
  auto                                        pThis = static_cast<TizenWebEngineChromium*>(data);
  Ewk_Context_Menu*                           menu  = (Ewk_Context_Menu*)eventInfo;
  std::unique_ptr<Dali::WebEngineContextMenu> contextMenu(new TizenWebEngineContextMenu(menu));
  ExecuteCallback(pThis->mContextMenuShownCallback, std::move(contextMenu));
}

void TizenWebEngineChromium::OnContextMenuHidden(void* data, Evas_Object*, void* eventInfo)
{
  DALI_LOG_RELEASE_INFO("#ContextMenuHidden.\n");
  auto                                        pThis = static_cast<TizenWebEngineChromium*>(data);
  Ewk_Context_Menu*                           menu  = (Ewk_Context_Menu*)eventInfo;
  std::unique_ptr<Dali::WebEngineContextMenu> contextMenu(new TizenWebEngineContextMenu(menu));
  ExecuteCallback(pThis->mContextMenuHiddenCallback, std::move(contextMenu));
}

void TizenWebEngineChromium::OnFullscreenEntered(void* data, Evas_Object*, void*)
{
  auto pThis = static_cast<TizenWebEngineChromium*>(data);
  DALI_LOG_RELEASE_INFO("#FullscreenEntered.\n");
  ExecuteCallback(pThis->mFullscreenEnteredCallback);
}

void TizenWebEngineChromium::OnFullscreenExited(void* data, Evas_Object*, void*)
{
  auto pThis = static_cast<TizenWebEngineChromium*>(data);
  DALI_LOG_RELEASE_INFO("#FullscreenExited.\n");
  ExecuteCallback(pThis->mFullscreenExitedCallback);
}

void TizenWebEngineChromium::OnTextFound(void* data, Evas_Object*, void* eventInfo)
{
  auto     pThis = static_cast<TizenWebEngineChromium*>(data);
  uint32_t count = *((uint32_t*)(eventInfo));
  DALI_LOG_RELEASE_INFO("#TextFound, count:%u.\n", count);
  ExecuteCallback(pThis->mTextFoundCallback, count);
}

void TizenWebEngineChromium::OnWebAuthDisplayQR(void* data, Evas_Object*, void* contents)
{
  auto        pThis = static_cast<TizenWebEngineChromium*>(data);
  std::string result;
  if(contents != nullptr)
  {
    result = static_cast<char*>(contents);
    DALI_LOG_RELEASE_INFO("#WebAuthDisplayQR : %s\n", result.c_str());
  }
  ExecuteCallback(pThis->mWebAuthDisplayQRCallback, result);
}

void TizenWebEngineChromium::OnWebAuthResponse(void* data, Evas_Object*, void*)
{
  auto pThis = static_cast<TizenWebEngineChromium*>(data);
  DALI_LOG_RELEASE_INFO("#WebAuthResponse \n");
  ExecuteCallback(pThis->mWebAuthResponseCallback);
}

void TizenWebEngineChromium::OnFileChooserRequested(void* data, Evas_Object*, void* request)
{
  DALI_LOG_RELEASE_INFO("#FileChooserRequested.\n");
  auto                                               pThis      = static_cast<TizenWebEngineChromium*>(data);
  Ewk_File_Chooser_Request*                          ewkRequest = (Ewk_File_Chooser_Request*)request;
  std::unique_ptr<Dali::WebEngineFileChooserRequest> engineRequest(new TizenWebEngineFileChooserRequest(ewkRequest));
  ExecuteCallback(pThis->mFileChooserRequestedCallback, std::move(engineRequest));
}

void TizenWebEngineChromium::OnWebProcessCrashed(void* data, Evas_Object*, void*)
{
  DALI_LOG_RELEASE_INFO("#WebProcessCrashed.\n");
  auto pThis = static_cast<TizenWebEngineChromium*>(data);
  ExecuteCallback(pThis->mWebProcessCrashedCallback);
}

void TizenWebEngineChromium::OnAuthenticationChallenged(Evas_Object*, Ewk_Auth_Challenge* authChallenge, void* data)
{
  DALI_LOG_RELEASE_INFO("#AuthenticationChallenged.\n");
  auto                                            pThis = static_cast<TizenWebEngineChromium*>(data);
  std::unique_ptr<Dali::WebEngineHttpAuthHandler> authHandler(new TizenWebEngineHttpAuthHandler(authChallenge));
  ExecuteCallback(pThis->mHttpAuthHandlerCallback, std::move(authHandler));
}

void TizenWebEngineChromium::OnJavaScriptEvaluated(Evas_Object*, const char* result, void* data)
{
  auto        pThis = static_cast<TizenWebEngineChromium*>(data);
  std::string jsResult;
  if(result != nullptr)
  {
    jsResult = result;
  }
  ExecuteCallback(pThis->mJavaScriptEvaluatedCallback, jsResult);
}

void TizenWebEngineChromium::OnJavaScriptInjected(Evas_Object* o, Ewk_Script_Message message)
{
  auto plugin = WebEngineManager::Get().Find(o);
  if(plugin)
  {
    auto        pThis = static_cast<TizenWebEngineChromium*>(plugin);
    std::string resultText;
    if(message.body != nullptr)
    {
      resultText = static_cast<char*>(message.body);
    }

    std::string key            = static_cast<const char*>(message.name);
    auto        targetCallback = pThis->mJavaScriptInjectedCallbacks.find(key);

    if(targetCallback != pThis->mJavaScriptInjectedCallbacks.end())
    {
      ExecuteCallback(targetCallback->second, resultText);
    }
  }
}

void TizenWebEngineChromium::OnJavaScriptEntireMessageReceived(Evas_Object* o, Ewk_Script_Message message)
{
  auto plugin = WebEngineManager::Get().Find(o);
  if(plugin)
  {
    auto        pThis       = static_cast<TizenWebEngineChromium*>(plugin);
    std::string messageName = static_cast<const char*>(message.name);
    std::string messageBody;
    if(message.body != nullptr)
    {
      messageBody = static_cast<char*>(message.body);
    }
    ExecuteCallback(pThis->mJavaScriptEntireMessageReceivedCallback, messageName, messageBody);
  }
}

Eina_Bool TizenWebEngineChromium::OnJavaScriptAlert(Evas_Object* o, const char* alert_text, void* data)
{
  auto        pThis = static_cast<TizenWebEngineChromium*>(data);
  std::string alertText;
  if(alert_text != nullptr)
  {
    alertText = alert_text;
  }
  return ExecuteCallbackReturn<bool>(pThis->mJavaScriptAlertCallback, alertText);
}

Eina_Bool TizenWebEngineChromium::OnJavaScriptConfirm(Evas_Object* o, const char* message, void* data)
{
  auto        pThis = static_cast<TizenWebEngineChromium*>(data);
  std::string messageText;
  if(message != nullptr)
  {
    messageText = message;
  }
  return ExecuteCallbackReturn<bool>(pThis->mJavaScriptConfirmCallback, messageText);
}

Eina_Bool TizenWebEngineChromium::OnJavaScriptPrompt(Evas_Object* o, const char* message, const char* default_value, void* data)
{
  auto        pThis = static_cast<TizenWebEngineChromium*>(data);
  std::string messageText;
  if(message != nullptr)
  {
    messageText = message;
  }
  std::string defaultValueText;
  if(default_value != nullptr)
  {
    defaultValueText = default_value;
  }
  return ExecuteCallbackReturn<bool>(pThis->mJavaScriptPromptCallback, messageText, defaultValueText);
}

void TizenWebEngineChromium::OnHitTestCreated(Evas_Object*, int x, int y, int hitTestMode, Ewk_Hit_Test* hitTest, void* data)
{
  auto                                    pThis = static_cast<TizenWebEngineChromium*>(data);
  Evas*                                   evas  = ecore_evas_get(WebEngineManager::Get().GetWindow());
  std::unique_ptr<Dali::WebEngineHitTest> webHitTest(new TizenWebEngineHitTest(hitTest, evas, false));
  ExecuteCallbackReturn<bool>(pThis->mHitTestCreatedCallback, std::move(webHitTest));
}

void TizenWebEngineChromium::OnScreenshotCaptured(Evas_Object* image, void* data)
{
  DALI_LOG_RELEASE_INFO("#ScreenshotCaptured.\n");
  auto            pThis     = static_cast<TizenWebEngineChromium*>(data);
  Dali::PixelData pixelData = ConvertImageColorSpace(image);
  ExecuteCallback(pThis->mScreenshotCapturedCallback, pixelData);
}

void TizenWebEngineChromium::OnVideoPlaying(Evas_Object*, Eina_Bool isPlaying, void* data)
{
  auto pThis = static_cast<TizenWebEngineChromium*>(data);
  ExecuteCallback(pThis->mVideoPlayingCallback, isPlaying);
}

void TizenWebEngineChromium::OnPlainTextReceived(Evas_Object* o, const char* plainText, void* data)
{
  auto        pThis = static_cast<TizenWebEngineChromium*>(data);
  std::string resultText;
  if(plainText != nullptr)
  {
    resultText = plainText;
  }
  ExecuteCallback(pThis->mPlainTextReceivedCallback, resultText);
}

Eina_Bool TizenWebEngineChromium::OnGeolocationPermission(Evas_Object*, Ewk_Geolocation_Permission_Request* request, void* data)
{
  auto                       pThis          = static_cast<TizenWebEngineChromium*>(data);
  const Ewk_Security_Origin* securityOrigin = ewk_geolocation_permission_request_origin_get(request);
  std::string                host           = ewk_security_origin_host_get(securityOrigin);
  std::string                protocol       = ewk_security_origin_protocol_get(securityOrigin);
  return ExecuteCallbackReturn<bool>(pThis->mGeolocationPermissionCallback, host, protocol);
}

Eina_Bool TizenWebEngineChromium::OnUserMediaPermissonRequest(Evas_Object*, Ewk_User_Media_Permission_Request* request, void* data)
{
  auto pThis                            = static_cast<TizenWebEngineChromium*>(data);
  pThis->mWebUserMediaPermissionRequest = new TizenWebEngineUserMediaPermissionRequest(request);

  DALI_LOG_RELEASE_INFO("#UserMediaPermissonRequest: pThis:%p, request:%p\n", pThis, request);

  std::string msg = ewk_user_media_permission_request_message_get(request);
  ExecuteCallback2(pThis->mUserMediaPermissionRequestCallback, pThis->mWebUserMediaPermissionRequest, msg);
  return msg.empty() ? false : true;
}

void TizenWebEngineChromium::OnPlaybackVideoReady(void* data, Evas_Object*, void*)
{
  auto pThis = static_cast<TizenWebEngineChromium*>(data);
  DALI_LOG_RELEASE_INFO("#PlaybackVideoReady.\n");
  ExecuteCallback(pThis->mPlaybackVideoReadyCallback);
}

void TizenWebEngineChromium::OnPlaybackVideoStarted(void* data, Evas_Object*, void*)
{
  auto pThis = static_cast<TizenWebEngineChromium*>(data);
  DALI_LOG_RELEASE_INFO("#PlaybackVideoStarted.\n");
  ExecuteCallback(pThis->mPlaybackVideoStartedCallback);
}

void TizenWebEngineChromium::OnPlaybackVideoFinished(void* data, Evas_Object*, void*)
{
  auto pThis = static_cast<TizenWebEngineChromium*>(data);
  DALI_LOG_RELEASE_INFO("#PlaybackVideoFinished.\n");
  ExecuteCallback(pThis->mPlaybackVideoFinishedCallback);
}

void TizenWebEngineChromium::OnPlaybackVideoStopped(void* data, Evas_Object*, void*)
{
  auto pThis = static_cast<TizenWebEngineChromium*>(data);
  DALI_LOG_RELEASE_INFO("#PlaybackVideoStopped.\n");
  ExecuteCallback(pThis->mPlaybackVideoStoppedCallback);
}

void TizenWebEngineChromium::OnPlaybackVideoPaused(void* data, Evas_Object*, void*)
{
  auto pThis = static_cast<TizenWebEngineChromium*>(data);
  DALI_LOG_RELEASE_INFO("#PlaybackVideoPaused.\n");
  ExecuteCallback(pThis->mPlaybackVideoPausedCallback);
}

void TizenWebEngineChromium::SetMediaPlaybackLoadStartedCallback(std::function<void(Dali::WebEngineMediaPlaybackInfo&)> callback)
{
  mMediaPlaybackLoadCallback = std::move(callback);
}

void TizenWebEngineChromium::SetMediaPlaybackVideoReadyCallback(std::function<void(Dali::WebEngineMediaPlaybackInfo&)> callback)
{
  mMediaPlaybackVideoReadyCallback = std::move(callback);
}

void TizenWebEngineChromium::SetMediaPlaybackReadyCallback(std::function<void(Dali::WebEngineMediaPlaybackInfo&)> callback)
{
  mMediaPlaybackReadyCallback = std::move(callback);
}

void TizenWebEngineChromium::SetMediaPlaybackStartedCallback(std::function<void(Dali::WebEngineMediaPlaybackInfo&)> callback)
{
  mMediaPlaybackStartCallback = std::move(callback);
}

void TizenWebEngineChromium::SetMediaPlaybackFinishedCallback(std::function<void(Dali::WebEngineMediaPlaybackInfo&)> callback)
{
  mMediaPlaybackFinishCallback = std::move(callback);
}

void TizenWebEngineChromium::SetMediaPlaybackStoppedCallback(std::function<void(Dali::WebEngineMediaPlaybackInfo&)> callback)
{
  mMediaPlaybackStopCallback = std::move(callback);
}

void TizenWebEngineChromium::SetAudioTracksChangedCallback(std::function<void(const Dali::WebEngineAudioTracksInfo&)> callback)
{
  mAudioTracksChangedCallback = std::move(callback);
}

void TizenWebEngineChromium::SetDrmInitDataReceivedCallback(std::function<void(const Dali::WebEngineDrmInitData&)> callback)
{
  mDrmInitDataReceivedCallback = std::move(callback);
}

void TizenWebEngineChromium::SetDrmInitCompletedCallback(std::function<void(Dali::WebEngineDrmInitCompletionInfo&)> callback)
{
  mDrmInitCompletedCallback = std::move(callback);
}

void TizenWebEngineChromium::SetDrmErrorCallback(std::function<void(const Dali::WebEngineDrmError&)> callback)
{
  mDrmErrorCallback = std::move(callback);
}

void TizenWebEngineChromium::SetMediaPlayerMessageReceivedCallback(std::function<void(const std::string&)> callback)
{
  mMediaPlayerMessageReceivedCallback = std::move(callback);
}

void TizenWebEngineChromium::SetSubtitlePlaybackStartedCallback(std::function<void(const Dali::WebEngineSubtitleTrackInfo&)> callback)
{
  mSubtitlePlaybackStartedCallback = std::move(callback);
}

void TizenWebEngineChromium::SetSubtitlePlaybackPausedCallback(std::function<void()> callback)
{
  mSubtitlePlaybackPausedCallback = std::move(callback);
}

void TizenWebEngineChromium::SetSubtitlePlaybackResumedCallback(std::function<void()> callback)
{
  mSubtitlePlaybackResumedCallback = std::move(callback);
}

void TizenWebEngineChromium::SetSubtitlePlaybackStoppedCallback(std::function<void()> callback)
{
  mSubtitlePlaybackStoppedCallback = std::move(callback);
}

void TizenWebEngineChromium::SetSubtitleVisibilityChangedCallback(std::function<void(bool)> callback)
{
  mSubtitleVisibilityChangedCallback = std::move(callback);
}

void TizenWebEngineChromium::SetSubtitleSeekStartedCallback(std::function<void(double)> callback)
{
  mSubtitleSeekStartedCallback = std::move(callback);
}

void TizenWebEngineChromium::SetSubtitleSeekCompletedCallback(std::function<void()> callback)
{
  mSubtitleSeekCompletedCallback = std::move(callback);
}

void TizenWebEngineChromium::SetSubtitleDataReceivedCallback(std::function<void(const Dali::WebEngineSubtitleData&)> callback)
{
  mSubtitleDataReceivedCallback = std::move(callback);
}

void TizenWebEngineChromium::SetSubtitleLanguages(const std::string& languages)
{
  if(mWebView)
  {
    ewk_media_set_subtitle_lang(mWebView, languages.c_str());
  }
}

void TizenWebEngineChromium::SetDownloadableFontDescriptorReceivedCallback(std::function<void(const Dali::WebEngineDownloadableFontDescriptor&)> callback)
{
  mDownloadableFontDescriptorReceivedCallback = std::move(callback);
}

void TizenWebEngineChromium::SetParentalRatingCheckRequestedCallback(std::function<void(const Dali::WebEngineParentalRatingInfo&)> callback)
{
  mParentalRatingCheckRequestedCallback = std::move(callback);
}

void TizenWebEngineChromium::SetParentalRatingCheckResult(const std::string& mediaUrl, bool passed)
{
  if(mWebView)
  {
    ewk_media_set_parental_rating_result(mWebView, mediaUrl.c_str(), passed);
  }
}

void TizenWebEngineChromium::SetBroadcastDecoder(HardwareDecoder decoder)
{
  if(!mWebView)
  {
    return;
  }

  Ewk_Hardware_Decoders nativeDecoder = EWK_HARDWARE_DECODERS_NONE;
  switch(decoder)
  {
    case HardwareDecoder::MAIN:
    {
      nativeDecoder = EWK_HARDWARE_DECODERS_MAIN;
      break;
    }
    case HardwareDecoder::SUB:
    {
      nativeDecoder = EWK_HARDWARE_DECODERS_SUB;
      break;
    }
    case HardwareDecoder::BOTH:
    {
      nativeDecoder = EWK_HARDWARE_DECODERS_BOTH;
      break;
    }
    case HardwareDecoder::NONE:
    {
      break;
    }
  }
  ewk_view_broadcast_decoder_set(mWebView, nativeDecoder);
}

Dali::WebEngineBrowserMediaView::HardwareDecoderCapability TizenWebEngineChromium::GetHardwareDecoderCapability()
{
  if(!mWebView)
  {
    return HardwareDecoderCapability::UNKNOWN;
  }

  switch(ewk_view_board_decoding_capabilities_get(mWebView))
  {
    case EWK_BOARD_DECODING_CAPABILITIES_SINGLE:
    {
      return HardwareDecoderCapability::SINGLE;
    }
    case EWK_BOARD_DECODING_CAPABILITIES_DOUBLE_FHD:
    {
      return HardwareDecoderCapability::DOUBLE_FHD;
    }
    case EWK_BOARD_DECODING_CAPABILITIES_FHD_AND_UHD:
    {
      return HardwareDecoderCapability::FHD_AND_UHD;
    }
    default:
    {
      return HardwareDecoderCapability::UNKNOWN;
    }
  }
}

void TizenWebEngineChromium::ReleaseMediaPlayers()
{
  if(mWebView)
  {
    ewk_view_release_players(mWebView);
  }
}

void TizenWebEngineChromium::SetNextMediaForMediaSwitch(int32_t mediaId)
{
  if(mWebView)
  {
    ewk_view_next_player_for_media_switch_set(mWebView, mediaId);
  }
}

void TizenWebEngineChromium::PlayMedia(int32_t mediaId)
{
  if(mWebView)
  {
    ewk_view_player_play(mWebView, mediaId);
  }
}

void TizenWebEngineChromium::PauseMedia(int32_t mediaId)
{
  if(mWebView)
  {
    ewk_view_player_pause(mWebView, mediaId);
  }
}

void TizenWebEngineChromium::SetMediaVisibility(int32_t mediaId, bool visible)
{
  if(mWebView)
  {
    ewk_view_player_set_visibility(mWebView, mediaId, visible);
  }
}

void TizenWebEngineChromium::SetMediaGeometry(const Dali::Rect<int32_t>& geometry)
{
  if(!mWebView)
  {
    return;
  }

  Eina_Rectangle area;
  area.x = geometry.x;
  area.y = geometry.y;
  area.w = geometry.width;
  area.h = geometry.height;
  ewk_view_set_video_geometry(mWebView, area);
}

double TizenWebEngineChromium::GetMediaCurrentTime()
{
  return mWebView ? ewk_view_media_current_time_get(mWebView) : 0.0;
}

bool TizenWebEngineChromium::SetActiveDrmSystem(const std::string& drmSystemId)
{
  return mWebView && ewk_view_active_drm_set(mWebView, drmSystemId.c_str());
}

bool TizenWebEngineChromium::SetMediaTranslatedUrl(const std::string& url)
{
  return mWebView && ewk_media_translated_url_set(mWebView, url.c_str());
}

void TizenWebEngineChromium::OnMediaPlaybackLoad(void* data, Evas_Object*, void* eventInfo)
{
  auto pThis = static_cast<TizenWebEngineChromium*>(data);
  if(!eventInfo)
  {
    return;
  }
  TizenWebEngineMediaPlaybackInfo info(static_cast<Ewk_Media_Playback_Info*>(eventInfo));
  ExecuteCallbackForward(pThis->mMediaPlaybackLoadCallback, info);
}

void TizenWebEngineChromium::OnMediaPlaybackVideoReady(void* data, Evas_Object*, void* eventInfo)
{
  auto pThis = static_cast<TizenWebEngineChromium*>(data);
  if(!eventInfo)
  {
    return;
  }
  TizenWebEngineMediaPlaybackInfo info(static_cast<Ewk_Media_Playback_Info*>(eventInfo));
  ExecuteCallbackForward(pThis->mMediaPlaybackVideoReadyCallback, info);
}

void TizenWebEngineChromium::OnMediaPlaybackReady(void* data, Evas_Object*, void* eventInfo)
{
  auto pThis = static_cast<TizenWebEngineChromium*>(data);
  if(!eventInfo)
  {
    return;
  }
  TizenWebEngineMediaPlaybackInfo info(static_cast<Ewk_Media_Playback_Info*>(eventInfo));
  ExecuteCallbackForward(pThis->mMediaPlaybackReadyCallback, info);
}

void TizenWebEngineChromium::OnMediaPlaybackStart(void* data, Evas_Object*, void* eventInfo)
{
  auto pThis = static_cast<TizenWebEngineChromium*>(data);
  if(!eventInfo)
  {
    return;
  }
  TizenWebEngineMediaPlaybackInfo info(static_cast<Ewk_Media_Playback_Info*>(eventInfo));
  ExecuteCallbackForward(pThis->mMediaPlaybackStartCallback, info);
}

void TizenWebEngineChromium::OnMediaPlaybackFinish(void* data, Evas_Object*, void* eventInfo)
{
  auto pThis = static_cast<TizenWebEngineChromium*>(data);
  if(!eventInfo)
  {
    return;
  }
  TizenWebEngineMediaPlaybackInfo info(static_cast<Ewk_Media_Playback_Info*>(eventInfo));
  ExecuteCallbackForward(pThis->mMediaPlaybackFinishCallback, info);
}

void TizenWebEngineChromium::OnMediaPlaybackStop(void* data, Evas_Object*, void* eventInfo)
{
  auto pThis = static_cast<TizenWebEngineChromium*>(data);
  if(!eventInfo)
  {
    return;
  }
  TizenWebEngineMediaPlaybackInfo info(static_cast<Ewk_Media_Playback_Info*>(eventInfo));
  ExecuteCallbackForward(pThis->mMediaPlaybackStopCallback, info);
}

void TizenWebEngineChromium::OnAudioTracksCount(void* data, Evas_Object*, void* eventInfo)
{
  auto pThis = static_cast<TizenWebEngineChromium*>(data);
  auto info = static_cast<Ewk_Audio_Tracks_Info*>(eventInfo);
  if(!info)
  {
    return;
  }
  Dali::WebEngineAudioTracksInfo tracksInfo;
  tracksInfo.mediaId = ewk_audio_tracks_info_video_id_get(info);
  tracksInfo.trackCount = ewk_audio_tracks_info_count_get(info);
  ExecuteCallbackForward(pThis->mAudioTracksChangedCallback, tracksInfo);
}

void TizenWebEngineChromium::OnDrmInitData(void* data, Evas_Object*, void* eventInfo)
{
  auto pThis = static_cast<TizenWebEngineChromium*>(data);
  auto info = static_cast<Ewk_DRM_Init_Data_Info*>(eventInfo);
  if(!info)
  {
    return;
  }
  Dali::WebEngineDrmInitData initData;
  initData.dataType = info->init_type;
  if(info->data && info->data_length > 0)
  {
    auto bytes = static_cast<const uint8_t*>(info->data);
    initData.data.assign(bytes, bytes + info->data_length);
  }
  ExecuteCallbackForward(pThis->mDrmInitDataReceivedCallback, initData);
}

void TizenWebEngineChromium::OnDrmInitComplete(void* data, Evas_Object*, void* eventInfo)
{
  auto pThis = static_cast<TizenWebEngineChromium*>(data);
  if(!eventInfo)
  {
    return;
  }
  TizenWebEngineDrmInitCompletionInfo info(static_cast<Ewk_DRM_Init_Complete_Info*>(eventInfo));
  ExecuteCallbackForward(pThis->mDrmInitCompletedCallback, info);
}

void TizenWebEngineChromium::OnDrmError(void* data, Evas_Object*, void* eventInfo)
{
  auto pThis = static_cast<TizenWebEngineChromium*>(data);
  auto info = static_cast<Ewk_DRM_Error_Info*>(eventInfo);
  if(!info)
  {
    return;
  }
  Dali::WebEngineDrmError error;
  error.code = info->error_code;
  error.description = info->error_string ? std::string(info->error_string) : std::string();
  ExecuteCallbackForward(pThis->mDrmErrorCallback, error);
}

void TizenWebEngineChromium::OnMediaPlayerMessage(void* data, Evas_Object*, void* eventInfo)
{
  auto pThis = static_cast<TizenWebEngineChromium*>(data);
  auto message = static_cast<const char*>(eventInfo);
  if(!message)
  {
    return;
  }
  ExecuteCallbackForward(pThis->mMediaPlayerMessageReceivedCallback, std::string(message));
}

void TizenWebEngineChromium::OnSubtitlePlay(void* data, Evas_Object*, void* eventInfo)
{
  auto pThis = static_cast<TizenWebEngineChromium*>(data);
  auto info = static_cast<Ewk_Media_Subtitle_Info*>(eventInfo);
  if(!info)
  {
    return;
  }
  Dali::WebEngineSubtitleTrackInfo trackInfo;
  trackInfo.id = ewk_media_subtitle_info_id_get(info);
  const char* url = ewk_media_subtitle_info_url_get(info);
  trackInfo.url = url ? std::string(url) : std::string();
  const char* language = ewk_media_subtitle_info_lang_get(info);
  trackInfo.language = language ? std::string(language) : std::string();
  ExecuteCallbackForward(pThis->mSubtitlePlaybackStartedCallback, trackInfo);
}

void TizenWebEngineChromium::OnSubtitlePause(void* data, Evas_Object*, void*)
{
  auto pThis = static_cast<TizenWebEngineChromium*>(data);
  ExecuteCallbackForward(pThis->mSubtitlePlaybackPausedCallback);
}

void TizenWebEngineChromium::OnSubtitleResume(void* data, Evas_Object*, void*)
{
  auto pThis = static_cast<TizenWebEngineChromium*>(data);
  ExecuteCallbackForward(pThis->mSubtitlePlaybackResumedCallback);
}

void TizenWebEngineChromium::OnSubtitleStop(void* data, Evas_Object*, void*)
{
  auto pThis = static_cast<TizenWebEngineChromium*>(data);
  ExecuteCallbackForward(pThis->mSubtitlePlaybackStoppedCallback);
}

void TizenWebEngineChromium::OnSubtitleShow(void* data, Evas_Object*, void*)
{
  auto pThis = static_cast<TizenWebEngineChromium*>(data);
  ExecuteCallbackForward(pThis->mSubtitleVisibilityChangedCallback, true);
}

void TizenWebEngineChromium::OnSubtitleHide(void* data, Evas_Object*, void*)
{
  auto pThis = static_cast<TizenWebEngineChromium*>(data);
  ExecuteCallbackForward(pThis->mSubtitleVisibilityChangedCallback, false);
}

void TizenWebEngineChromium::OnSubtitleSeekStart(void* data, Evas_Object*, void* eventInfo)
{
  auto pThis = static_cast<TizenWebEngineChromium*>(data);
  auto seconds = static_cast<const double*>(eventInfo);
  ExecuteCallbackForward(pThis->mSubtitleSeekStartedCallback, seconds ? *seconds : 0.0);
}

void TizenWebEngineChromium::OnSubtitleSeekCompleted(void* data, Evas_Object*, void*)
{
  auto pThis = static_cast<TizenWebEngineChromium*>(data);
  ExecuteCallbackForward(pThis->mSubtitleSeekCompletedCallback);
}

void TizenWebEngineChromium::OnSubtitleData(void* data, Evas_Object*, void* eventInfo)
{
  auto pThis = static_cast<TizenWebEngineChromium*>(data);
  auto info = static_cast<Ewk_Media_Subtitle_Data*>(eventInfo);
  if(!info)
  {
    return;
  }
  Dali::WebEngineSubtitleData subtitleData;
  subtitleData.trackId = ewk_media_subtitle_data_id_get(info);
  subtitleData.timestamp = ewk_media_subtitle_data_timestamp_get(info);
  unsigned size = ewk_media_subtitle_data_size_get(info);
  auto bytes = static_cast<const uint8_t*>(ewk_media_subtitle_data_get(info));
  if(bytes && size > 0)
  {
    subtitleData.data.assign(bytes, bytes + size);
  }
  ExecuteCallbackForward(pThis->mSubtitleDataReceivedCallback, subtitleData);
}

void TizenWebEngineChromium::OnDownloadableFontDescriptor(void* data, Evas_Object*, void* eventInfo)
{
  auto pThis = static_cast<TizenWebEngineChromium*>(data);
  auto info = static_cast<Ewk_Media_Downloadable_Font_Info*>(eventInfo);
  if(!info)
  {
    return;
  }
  Dali::WebEngineDownloadableFontDescriptor descriptor;
  descriptor.schemeIdUri = info->schemeIdUri ? std::string(info->schemeIdUri) : std::string();
  descriptor.value = info->value ? std::string(info->value) : std::string();
  descriptor.data = info->data ? std::string(info->data) : std::string();
  descriptor.propertyType = info->type;
  ExecuteCallbackForward(pThis->mDownloadableFontDescriptorReceivedCallback, descriptor);
}

void TizenWebEngineChromium::OnParentalRatingCheckRequested(void* data, Evas_Object*, void* eventInfo)
{
  auto pThis = static_cast<TizenWebEngineChromium*>(data);
  auto info = static_cast<Ewk_Media_Parental_Rating_Info*>(eventInfo);
  if(!info)
  {
    return;
  }
  Dali::WebEngineParentalRatingInfo ratingInfo;
  ratingInfo.rating = info->parentalInfoStr ? std::string(info->parentalInfoStr) : std::string();
  ratingInfo.mediaUrl = info->url ? std::string(info->url) : std::string();
  ExecuteCallbackForward(pThis->mParentalRatingCheckRequestedCallback, ratingInfo);
}

} // namespace Plugin
} //namespace DALI_NAMESPACE

extern "C" DALI_EXPORT_API Dali::WebEnginePlugin* CreateWebEnginePlugin()
{
  return new Dali::Plugin::TizenWebEngineChromium();
}

extern "C" DALI_EXPORT_API void DestroyWebEnginePlugin(Dali::WebEnginePlugin* plugin)
{
  if(plugin)
  {
    delete plugin;
  }
}
