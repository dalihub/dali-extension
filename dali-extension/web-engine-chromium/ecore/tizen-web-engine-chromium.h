#ifndef DALI_TIZEN_WEB_ENGINE_CHROMIUM_H
#define DALI_TIZEN_WEB_ENGINE_CHROMIUM_H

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

// EXTERNAL INCLUDES
#include <dali/integration-api/adaptor-framework/web-engine-native-handle-provider.h>
#include "tizen-web-engine-manager.h"
#include <Evas.h>

#include <dali/devel-api/adaptor-framework/web-engine/web-engine-browser-controls.h>
#include <dali/devel-api/adaptor-framework/web-engine/web-engine-browser-media.h>
#include <dali/devel-api/adaptor-framework/web-engine/web-engine-plugin.h>
#include <dali/public-api/events/hover-event.h>
#include <dali/public-api/images/native-image-interface.h>

#include <ewk_view_internal.h>

#include <functional>
#include <memory>
#include <unordered_map>

#include <tbm_surface.h>

namespace DALI_NAMESPACE
{
class PixelData;

namespace Plugin
{
/**
 * @brief A class implements Dali::WebEnginePlugin for tizen chromium.
 */
class TizenWebEngineChromium : public Dali::WebEnginePlugin, public Dali::WebEngineBrowserView, public Dali::WebEngineBrowserMediaView, public Dali::Integration::WebEngineNativeHandleProvider
{
public:
  Dali::Any GetNativeHandle() const override;

  bool CreateWithProfile(uint32_t width, uint32_t height, WebEngineManager::ProfilePtr profile);
  bool InitializeNativeImageRendering(uint32_t width, uint32_t height, const std::string& locale, const std::string& timezoneId) override;
  WebEngineDirectRenderingSessionPtr InitializeDirectRendering(uint32_t width, uint32_t height, const std::string& locale, const std::string& timezoneId) override;
  /**
   * @brief Constructor.
   */
  TizenWebEngineChromium();

  /**
   * @brief Destructor.
   */
  ~TizenWebEngineChromium() override;

  // WebEnginePlugin Interface

  /**
   * @copydoc Dali::WebEnginePlugin::Create()
   */
  void Create(uint32_t width, uint32_t height, const std::string& locale, const std::string& timezoneID) override;

  /**
   * @copydoc Dali::WebEnginePlugin::Create()
   */
  void Create(uint32_t width, uint32_t height, uint32_t argc, char** argv) override;

  /**
   * @copydoc Dali::WebEnginePlugin::Destroy()
   */
  void Destroy() override;

  /**
   * @copydoc Dali::WebEnginePlugin::IsIncognito()
   */
  bool IsIncognito() const override;

  /**
   * @copydoc Dali::WebEnginePlugin::GetSettings()
   */
  Dali::WebEngineSettings& GetSettings() const override;

  /**
   * @copydoc Dali::WebEnginePlugin::GetBackForwardList()
   */
  Dali::WebEngineBackForwardList& GetBackForwardList() const override;

  /**
   * @copydoc Dali::WebEnginePlugin::LoadUrl()
   */
  void LoadUrl(const std::string& url) override;

  /**
   * @copydoc Dali::WebEnginePlugin::GetNativeImage()
   */
  NativeImagePtr GetNativeImage() override;

  /**
   * @copydoc Dali::WebEnginePlugin::ChangeOrientation()
   */
  void ChangeOrientation(int orientation) override;

  /**
   * @copydoc Dali::WebEnginePlugin::GetTitle()
   */
  std::string GetTitle() const override;

  /**
   * @copydoc Dali::WebEnginePlugin::GetFavicon()
   */
  Dali::PixelData GetFavicon() const override;

  /**
   * @copydoc Dali::WebEnginePlugin::GetUrl()
   */
  std::string GetUrl() const override;

  /**
   * @copydoc Dali::WebEnginePlugin::LoadHtmlString()
   */
  void LoadHtmlString(const std::string& string) override;

  /**
   * @copydoc Dali::WebEnginePlugin::LoadHtmlStringOverrideCurrentEntry()
   */
  bool LoadHtmlStringOverrideCurrentEntry(const std::string& html, const std::string& basicUri, const std::string& unreachableUrl) override;

  /**
   * @copydoc Dali::WebEnginePlugin::LoadContents()
   */
  bool LoadContents(const int8_t* contents, uint32_t contentSize, const std::string& mimeType, const std::string& encoding, const std::string& baseUri) override;

  /**
   * @copydoc Dali::WebEnginePlugin::Reload()
   */
  void Reload() override;

  /**
   * @copydoc Dali::WebEnginePlugin::ReloadWithoutCache()
   */
  bool ReloadWithoutCache() override;

  /**
   * @copydoc Dali::WebEnginePlugin::StopLoading()
   */
  void StopLoading() override;

  /**
   * @copydoc Dali::WebEnginePlugin::Suspend()
   */
  void Suspend() override;

  /**
   * @copydoc Dali::WebEnginePlugin::Resume()
   */
  void Resume() override;

  /**
   * @copydoc Dali::WebEnginePlugin::SuspendNetworkLoading()
   */
  void SuspendNetworkLoading() override;

  /**
   * @copydoc Dali::WebEnginePlugin::ResumeNetworkLoading()
   */
  void ResumeNetworkLoading() override;

  /**
   * @copydoc Dali::WebEnginePlugin::AddCustomHeader()
   */
  bool AddCustomHeader(const std::string& name, const std::string& value) override;

  /**
   * @copydoc Dali::WebEnginePlugin::RemoveCustomHeader()
   */
  bool RemoveCustomHeader(const std::string& name) override;

  /**
   * @copydoc Dali::WebEnginePlugin::StartInspectorServer()
   */
  uint32_t StartInspectorServer(uint32_t port) override;

  /**
   * @copydoc Dali::WebEnginePlugin::StopInspectorServer()
   */
  bool StopInspectorServer() override;

  /**
   * @copydoc Dali::WebEnginePlugin::ScrollBy()
   */
  void ScrollBy(int32_t deltaX, int32_t deltaY) override;

  /**
   * @copydoc Dali::WebEnginePlugin::ScrollEdgeBy()
   */
  bool ScrollEdgeBy(int32_t deltaX, int32_t deltaY) override;

  /**
   * @copydoc Dali::WebEnginePlugin::SetScrollPosition()
   */
  void SetScrollPosition(int32_t x, int32_t y) override;

  /**
   * @copydoc Dali::WebEnginePlugin::GetScrollPosition()
   */
  Dali::Vector2 GetScrollPosition() const override;

  /**
   * @copydoc Dali::WebEnginePlugin::GetScrollSize()
   */
  Dali::Vector2 GetScrollSize() const override;

  /**
   * @copydoc Dali::WebEnginePlugin::GetContentSize()
   */
  Dali::Vector2 GetContentSize() const override;

  /**
   * @copydoc Dali::WebEnginePlugin::CanGoForward()
   */
  bool CanGoForward() override;

  /**
   * @copydoc Dali::WebEnginePlugin::GoForward()
   */
  void GoForward() override;

  /**
   * @copydoc Dali::WebEnginePlugin::CanGoBack()
   */
  bool CanGoBack() override;

  /**
   * @copydoc Dali::WebEnginePlugin::GoBack()
   */
  void GoBack() override;

  /**
   * @copydoc Dali::WebEnginePlugin::EvaluateJavaScript()
   */
  void EvaluateJavaScript(const std::string& script, JavaScriptMessageHandlerCallback resultHandler) override;

  /**
   * @copydoc Dali::WebEnginePlugin::AddJavaScriptMessageHandler()
   */
  void AddJavaScriptMessageHandler(const std::string& exposedObjectName, JavaScriptMessageHandlerCallback handler) override;

  /**
   * @copydoc Dali::WebEnginePlugin::AddJavaScriptEntireMessageHandler()
   */
  void AddJavaScriptEntireMessageHandler(const std::string& exposedObjectName, JavaScriptEntireMessageHandlerCallback handler) override;

  /**
   * @copydoc Dali::WebEnginePlugin::RegisterJavaScriptAlertCallback()
   */
  void RegisterJavaScriptAlertCallback(JavaScriptAlertCallback callback) override;

  /**
   * @copydoc Dali::WebEnginePlugin::JavaScriptAlertReply()
   */
  void JavaScriptAlertReply() override;

  /**
   * @copydoc Dali::WebEnginePlugin::RegisterJavaScriptConfirmCallback()
   */
  void RegisterJavaScriptConfirmCallback(JavaScriptConfirmCallback callback) override;

  /**
   * @copydoc Dali::WebEnginePlugin::JavaScriptConfirmReply()
   */
  void JavaScriptConfirmReply(bool confirmed) override;

  /**
   * @copydoc Dali::WebEnginePlugin::RegisterJavaScriptPromptCallback()
   */
  void RegisterJavaScriptPromptCallback(JavaScriptPromptCallback callback) override;

  /**
   * @copydoc Dali::WebEnginePlugin::JavaScriptPromptReply()
   */
  void JavaScriptPromptReply(const std::string& result) override;

  /**
   * @copydoc Dali::WebEnginePlugin::CreateHitTest()
   */
  std::unique_ptr<Dali::WebEngineHitTest> CreateHitTest(int32_t x, int32_t y, Dali::WebEngineHitTest::HitTestMode mode) override;

  /**
   * @copydoc Dali::WebEnginePlugin::CreateHitTestAsynchronously()
   */
  bool CreateHitTestAsynchronously(int32_t x, int32_t y, Dali::WebEngineHitTest::HitTestMode mode, WebEngineHitTestCreatedCallback callback) override;

  /**
   * @copydoc Dali::WebEnginePlugin::ClearHistory()
   */
  void ClearHistory() override;

  /**
   * @copydoc Dali::WebEnginePlugin::ClearAllTilesResources()
   */
  void ClearAllTilesResources() override;

  /**
   * @copydoc Dali::WebEnginePlugin::GetUserAgent()
   */
  std::string GetUserAgent() const override;

  /**
   * @copydoc Dali::WebEnginePlugin::SetUserAgent()
   */
  void SetUserAgent(const std::string& userAgent) override;

  /**
   * @copydoc Dali::WebEnginePlugin::SetSize()
   */
  void SetSize(uint32_t width, uint32_t height) override;

  /**
   * @copydoc Dali::WebEnginePlugin::SetDocumentBackgroundColor()
   */
  void SetDocumentBackgroundColor(Dali::Vector4 color) override;

  /**
   * @copydoc Dali::WebEnginePlugin::ClearTilesWhenHidden()
   */
  void ClearTilesWhenHidden(bool cleared) override;

  /**
   * @copydoc Dali::WebEnginePlugin::SetTileCoverAreaMultiplier()
   */
  void SetTileCoverAreaMultiplier(float multiplier) override;

  /**
   * @copydoc Dali::WebEnginePlugin::EnableCursorByClient()
   */
  void EnableCursorByClient(bool enabled) override;

  /**
   * @copydoc Dali::WebEnginePlugin::GetSelectedText()
   */
  std::string GetSelectedText() const override;

  /**
   * @copydoc Dali::WebEnginePlugin::SendTouchEvent()
   */
  bool SendTouchEvent(const Dali::TouchEvent& touch) override;

  /**
   * @copydoc Dali::WebEnginePlugin::SendKeyEvent()
   */
  bool SendKeyEvent(const Dali::KeyEvent& event) override;

  /**
   * @copydoc Dali::WebEnginePlugin::SetFocus()
   */
  void SetFocus(bool focused) override;

  /**
   * @copydoc Dali::WebEnginePlugin::SetImePositionAndAlignment()
   */
  bool SetImePositionAndAlignment(Dali::Vector2 position, int alignment) override;

  /**
   * @copydoc Dali::WebEnginePlugin::SetCursorThemeName()
   */
  void SetCursorThemeName(const std::string themeName) override;

  /**
   * @copydoc Dali::WebEnginePlugin::EnableMouseEvents()
   */
  void EnableMouseEvents(bool enabled) override;

  /**
   * @copydoc Dali::WebEnginePlugin::EnableKeyEvents()
   */
  void EnableKeyEvents(bool enabled) override;

  /**
   * @copydoc Dali::WebEnginePlugin::SetPageZoomFactor()
   */
  void SetPageZoomFactor(float zoomFactor) override;

  /**
   * @copydoc Dali::WebEnginePlugin::GetPageZoomFactor()
   */
  float GetPageZoomFactor() const override;

  /**
   * @copydoc Dali::WebEnginePlugin::SetTextZoomFactor()
   */
  void SetTextZoomFactor(float zoomFactor) override;

  /**
   * @copydoc Dali::WebEnginePlugin::GetTextZoomFactor()
   */
  float GetTextZoomFactor() const override;

  /**
   * @copydoc Dali::WebEnginePlugin::GetLoadProgressPercentage()
   */
  float GetLoadProgressPercentage() const override;

  /**
   * @copydoc Dali::WebEnginePlugin::SetScaleFactor()
   */
  void SetScaleFactor(float scaleFactor, Dali::Vector2 point) override;

  /**
   * @copydoc Dali::WebEnginePlugin::GetScaleFactor()
   */
  float GetScaleFactor() const override;

  /**
   * @copydoc Dali::WebEnginePlugin::ActivateAccessibility()
   */
  void ActivateAccessibility(bool activated) override;

  bool RequestPageVisibility(PageVisibilityState state) override;
  void SetAtkUsageAllowed(bool allowed) override;
  void SetCloseRequestedCallback(std::function<void()> callback) override;
  void SetImeOpenedCallback(std::function<void()> callback) override;
  void SetImeClosedCallback(std::function<void()> callback) override;
  void SetSoftwareAudioDecodingEnabled(bool enabled) override;
  void SetMousePointerSupportEnabled(bool enabled) override;
  void SetMediaPlaybackLoadStartedCallback(std::function<void(Dali::WebEngineMediaPlaybackInfo&)> callback) override;
  void SetMediaPlaybackVideoReadyCallback(std::function<void(Dali::WebEngineMediaPlaybackInfo&)> callback) override;
  void SetMediaPlaybackReadyCallback(std::function<void(Dali::WebEngineMediaPlaybackInfo&)> callback) override;
  void SetMediaPlaybackStartedCallback(std::function<void(Dali::WebEngineMediaPlaybackInfo&)> callback) override;
  void SetMediaPlaybackFinishedCallback(std::function<void(Dali::WebEngineMediaPlaybackInfo&)> callback) override;
  void SetMediaPlaybackStoppedCallback(std::function<void(Dali::WebEngineMediaPlaybackInfo&)> callback) override;
  void SetAudioTracksChangedCallback(std::function<void(const Dali::WebEngineAudioTracksInfo&)> callback) override;
  void SetDrmInitDataReceivedCallback(std::function<void(const Dali::WebEngineDrmInitData&)> callback) override;
  void SetDrmInitCompletedCallback(std::function<void(Dali::WebEngineDrmInitCompletionInfo&)> callback) override;
  void SetDrmErrorCallback(std::function<void(const Dali::WebEngineDrmError&)> callback) override;
  void SetMediaPlayerMessageReceivedCallback(std::function<void(const std::string&)> callback) override;
  void SetSubtitlePlaybackStartedCallback(std::function<void(const Dali::WebEngineSubtitleTrackInfo&)> callback) override;
  void SetSubtitlePlaybackPausedCallback(std::function<void()> callback) override;
  void SetSubtitlePlaybackResumedCallback(std::function<void()> callback) override;
  void SetSubtitlePlaybackStoppedCallback(std::function<void()> callback) override;
  void SetSubtitleVisibilityChangedCallback(std::function<void(bool)> callback) override;
  void SetSubtitleSeekStartedCallback(std::function<void(double)> callback) override;
  void SetSubtitleSeekCompletedCallback(std::function<void()> callback) override;
  void SetSubtitleDataReceivedCallback(std::function<void(const Dali::WebEngineSubtitleData&)> callback) override;
  void SetSubtitleLanguages(const std::string& languages) override;
  void SetDownloadableFontDescriptorReceivedCallback(std::function<void(const Dali::WebEngineDownloadableFontDescriptor&)> callback) override;
  void SetParentalRatingCheckRequestedCallback(std::function<void(const Dali::WebEngineParentalRatingInfo&)> callback) override;
  void SetParentalRatingCheckResult(const std::string& mediaUrl, bool passed) override;
  void SetBroadcastDecoder(HardwareDecoder decoder) override;
  HardwareDecoderCapability GetHardwareDecoderCapability() override;
  void ReleaseMediaPlayers() override;
  void SetNextMediaForMediaSwitch(int32_t mediaId) override;
  void PlayMedia(int32_t mediaId) override;
  void PauseMedia(int32_t mediaId) override;
  void SetMediaVisibility(int32_t mediaId, bool visible) override;
  void SetMediaGeometry(const Dali::Rect<int32_t>& geometry) override;
  double GetMediaCurrentTime() override;
  bool SetActiveDrmSystem(const std::string& drmSystemId) override;
  bool SetMediaTranslatedUrl(const std::string& url) override;

  /**
   * @copydoc Dali::WebEnginePlugin::GetAccessibilityAddress()
   */
  Devel::Accessibility::Address GetAccessibilityAddress() override;

  /**
   * @copydoc Dali::WebEnginePlugin::SetVisibility()
   */
  bool SetVisibility(bool visible) override;

  /**
   * @copydoc Dali::WebEnginePlugin::HighlightText()
   */
  bool HighlightText(const std::string& text, Dali::WebEnginePlugin::FindOption options, uint32_t maxMatchCount) override;

  /**
   * @copydoc Dali::WebEnginePlugin::AddDynamicCertificatePath()
   */
  void AddDynamicCertificatePath(const std::string& host, const std::string& certPath) override;

  /**
   * @copydoc Dali::WebEnginePlugin::GetScreenshot()
   */
  Dali::PixelData GetScreenshot(Dali::BoundsInteger viewArea, float scaleFactor) override;

  /**
   * @copydoc Dali::WebEnginePlugin::GetScreenshotAsynchronously()
   */
  bool GetScreenshotAsynchronously(Dali::BoundsInteger viewArea, float scaleFactor, ScreenshotCapturedCallback callback) override;

  /**
   * @copydoc Dali::WebEnginePlugin::CheckVideoPlayingAsynchronously()
   */
  bool CheckVideoPlayingAsynchronously(VideoPlayingCallback callback) override;

  /**
   * @copydoc Dali::WebEnginePlugin::UpdateDisplayArea()
   */
  void UpdateDisplayArea(Dali::BoundsInteger displayArea) override;

  /**
   * @copydoc Dali::WebEnginePlugin::EnableVideoHole()
   */
  void EnableVideoHole(bool enabled) override;

  /**
   * @copydoc Dali::WebEnginePlugin::SendHoverEvent()
   */
  bool SendHoverEvent(const Dali::HoverEvent& event) override;

  /**
   * @copydoc Dali::WebEnginePlugin::SendWheelEvent()
   */
  bool SendWheelEvent(const Dali::WheelEvent& event) override;

  /**
   * @copydoc Dali::WebEnginePlugin::ExitFullscreen()
   */
  void ExitFullscreen() override;

  /**
   * @copydoc Dali::WebEnginePlugin::RegisterFrameRenderedCallback()
   */
  void RegisterFrameRenderedCallback(WebEngineFrameRenderedCallback callback) override;

  /**
   * @copydoc Dali::WebEnginePlugin::RegisterPageLoadStartedCallback()
   */
  void RegisterPageLoadStartedCallback(WebEnginePageLoadCallback callback) override;

  /**
   * @copydoc Dali::WebEnginePlugin::RegisterPageLoadInProgressCallback()
   */
  void RegisterPageLoadInProgressCallback(WebEnginePageLoadCallback callback) override;

  /**
   * @copydoc Dali::WebEnginePlugin::RegisterPageLoadFinishedCallback()
   */
  void RegisterPageLoadFinishedCallback(WebEnginePageLoadCallback callback) override;

  /**
   * @copydoc Dali::WebEnginePlugin::RegisterPageLoadErrorCallback()
   */
  void RegisterPageLoadErrorCallback(WebEnginePageLoadErrorCallback callback) override;

  /**
   * @copydoc Dali::WebEnginePlugin::RegisterScrollEdgeReachedCallback()
   */
  void RegisterScrollEdgeReachedCallback(WebEngineScrollEdgeReachedCallback callback) override;

  /**
   * @copydoc Dali::WebEnginePlugin::RegisterOverScrolledCallback()
   */
  void RegisterOverScrolledCallback(WebEngineOverScrolledCallback callback) override;

  /**
   * @copydoc Dali::WebEnginePlugin::RegisterUrlChangedCallback()
   */
  void RegisterUrlChangedCallback(WebEngineUrlChangedCallback callback) override;

  /**
   * @copydoc Dali::WebEnginePlugin::RegisterFormRepostDecidedCallback()
   */
  void RegisterFormRepostDecidedCallback(WebEngineFormRepostDecidedCallback callback) override;

  /**
   * @copydoc Dali::WebEnginePlugin::RegisterConsoleMessageReceivedCallback()
   */
  void RegisterConsoleMessageReceivedCallback(WebEngineConsoleMessageReceivedCallback callback) override;

  /**
   * @copydoc Dali::WebEnginePlugin::RegisterResponsePolicyDecidedCallback()
   */
  void RegisterResponsePolicyDecidedCallback(WebEngineResponsePolicyDecidedCallback callback) override;

  /**
   * @copydoc Dali::WebEnginePlugin::RegisterNavigationPolicyDecidedCallback()
   */
  void RegisterNavigationPolicyDecidedCallback(WebEngineNavigationPolicyDecidedCallback callback) override;

  /**
   * @copydoc Dali::WebEnginePlugin::RegisterNewWindowPolicyDecidedCallback()
   */
  void RegisterNewWindowPolicyDecidedCallback(WebEngineNewWindowPolicyDecidedCallback callback) override;

  /**
   * @copydoc Dali::WebEnginePlugin::RegisterNewWindowCreatedCallback()
   */
  void RegisterNewWindowCreatedCallback(WebEngineNewWindowCreatedCallback callback) override;

  /**
   * @copydoc Dali::WebEnginePlugin::RegisterGeolocationPermissionCallback()
   */
  void RegisterGeolocationPermissionCallback(GeolocationPermissionCallback callback) override;

  /**
   * @copydoc Dali::WebEnginePlugin::RegisterCertificateConfirmedCallback()
   */
  void RegisterCertificateConfirmedCallback(WebEngineCertificateCallback callback) override;

  /**
   * @copydoc Dali::WebEnginePlugin::RegisterSslCertificateChangedCallback()
   */
  void RegisterSslCertificateChangedCallback(WebEngineCertificateCallback callback) override;

  /**
   * @copydoc Dali::WebEnginePlugin::RegisterHttpAuthHandlerCallback()
   */
  void RegisterHttpAuthHandlerCallback(WebEngineHttpAuthHandlerCallback callback) override;

  /**
   * @copydoc Dali::WebEnginePlugin::RegisterContextMenuShownCallback()
   */
  void RegisterContextMenuShownCallback(WebEngineContextMenuShownCallback callback) override;

  /**
   * @copydoc Dali::WebEnginePlugin::RegisterContextMenuHiddenCallback()
   */
  void RegisterContextMenuHiddenCallback(WebEngineContextMenuHiddenCallback callback) override;

  /**
   * @copydoc Dali::WebEnginePlugin::RegisterFullscreenEnteredCallback()
   */
  void RegisterFullscreenEnteredCallback(WebEngineFullscreenEnteredCallback callback) override;

  /**
   * @copydoc Dali::WebEnginePlugin::RegisterFullscreenExitedCallback()
   */
  void RegisterFullscreenExitedCallback(WebEngineFullscreenExitedCallback callback) override;

  /**
   * @copydoc Dali::WebEnginePlugin::RegisterTextFoundCallback()
   */
  void RegisterTextFoundCallback(WebEngineTextFoundCallback callback) override;

  /**
   * @copydoc Dali::WebEnginePlugin::GetPlainTextAsynchronously()
   */
  void GetPlainTextAsynchronously(PlainTextReceivedCallback callback) override;

  /**
   * @copydoc Dali::WebEnginePlugin::RegisterWebAuthDisplayQRCallback()
   */
  void RegisterWebAuthDisplayQRCallback(WebEngineWebAuthDisplayQRCallback callback) override;

  /**
   * @copydoc Dali::WebEnginePlugin::RegisterWebAuthResponseCallback()
   */
  void RegisterWebAuthResponseCallback(WebEngineWebAuthResponseCallback callback) override;

  /**
   * @copydoc Dali::WebEnginePlugin::RegisterFileChooserRequestedCallback()
   */
  void RegisterFileChooserRequestedCallback(WebEngineFileChooserRequestedCallback callback) override;

  /**
   * @copydoc Dali::WebEnginePlugin::RegisterWebProcessCrashedCallback()
   */
  void RegisterWebProcessCrashedCallback(WebEngineWebProcessCrashedCallback callback) override;

  /**
   * @copydoc Dali::WebEnginePlugin::WebAuthenticationCancel()
   */
  void WebAuthenticationCancel() override;

  /**
   * @copydoc Dali::WebEnginePlugin::RegisterUserMediaPermissionRequestCallback()
   */
  void RegisterUserMediaPermissionRequestCallback(WebEngineUserMediaPermissionRequestCallback callback) override;

  /**
   * @copydoc Dali::WebEnginePlugin::RegisterDeviceConnectionChangedCallback()
   */
  void RegisterDeviceConnectionChangedCallback(WebEngineDeviceConnectionChangedCallback callback) override;

  /**
   * @copydoc Dali::WebEnginePlugin::RegisterDeviceListGetCallback()
   */
  void RegisterDeviceListGetCallback(WebEngineDeviceListGetCallback callback) override;

  /**
   * @copydoc Dali::WebEnginePlugin::FeedMouseWheel()
   */
  void FeedMouseWheel(bool yDirection, int step, int x, int y) override;

  /**
   * @copydoc Dali::WebEnginePlugin::SetVideoHole()
   */
  void SetVideoHole(bool enabled, bool isWaylandWindow) override;

  /**
   * @copydoc Dali::WebEnginePlugin::RemoveJavaScriptMessageHandler()
   */
  void RemoveJavaScriptMessageHandler(const std::string& exposedObjectName) override;

  /**
   * @copydoc Dali::WebEnginePlugin::RegisterPlaybackVideoReadyCallback()
   */
  void RegisterPlaybackVideoReadyCallback(WebEnginePlaybackVideoReadyCallback callback) override;

  /**
   * @copydoc Dali::WebEnginePlugin::RegisterPlaybackVideoStartedCallback()
   */
  void RegisterPlaybackVideoStartedCallback(WebEnginePlaybackVideoStartedCallback callback) override;

  /**
   * @copydoc Dali::WebEnginePlugin::RegisterPlaybackVideoFinishedCallback()
   */
  void RegisterPlaybackVideoFinishedCallback(WebEnginePlaybackVideoFinishedCallback callback) override;

  /**
   * @copydoc Dali::WebEnginePlugin::RegisterPlaybackVideoStoppedCallback()
   */
  void RegisterPlaybackVideoStoppedCallback(WebEnginePlaybackVideoStoppedCallback callback) override;

  /**
   * @copydoc Dali::WebEnginePlugin::RegisterPlaybackVideoPausedCallback()
   */
  void RegisterPlaybackVideoPausedCallback(WebEnginePlaybackVideoPausedCallback callback) override;

private:
  static Dali::PixelData ConvertImageColorSpace(Evas_Object* image);

  static void      OnFrameRendered(void* data, Evas_Object*, void* buffer);
  static void      OnLoadStarted(void* data, Evas_Object*, void*);
  static void      OnLoadInProgress(void* data, Evas_Object*, void*);
  static void      OnLoadFinished(void* data, Evas_Object*, void*);
  static void      OnLoadError(void* data, Evas_Object*, void* rawError);
  static void      OnUrlChanged(void* data, Evas_Object*, void* newUrl);
  static void      OnConsoleMessageReceived(void* data, Evas_Object*, void* eventInfo);
  static void      OnDeviceConnectionChanged(void* data, Evas_Object* obj, void* info);
  static void      OnDeviceListGet(EwkMediaDeviceInfo* device_list, int size, void* user_data);
  static void      OnEdgeLeft(void* data, Evas_Object*, void*);
  static void      OnEdgeRight(void* data, Evas_Object*, void*);
  static void      OnEdgeTop(void* data, Evas_Object*, void*);
  static void      OnEdgeBottom(void* data, Evas_Object*, void*);
  static void      OnOverScrolledLeft(void* data, Evas_Object*, void*);
  static void      OnOverScrolledRight(void* data, Evas_Object*, void*);
  static void      OnOverScrolledTop(void* data, Evas_Object*, void*);
  static void      OnOverScrolledBottom(void* data, Evas_Object*, void*);
  static void      OnFormRepostDecided(void* data, Evas_Object*, void* eventInfo);
  static void      OnResponsePolicyDecided(void* data, Evas_Object*, void* policy);
  static void      OnNavigationPolicyDecided(void* data, Evas_Object*, void* policy);
  static void      OnNewWindowPolicyDecided(void* data, Evas_Object*, void* policy);
  static void      OnNewWindowCreated(void* data, Evas_Object*, void* out_view);
  static void OnCloseRequested(void* data, Evas_Object* view, void* eventInfo);
  static void OnImeOpened(void* data, Evas_Object* view, void* eventInfo);
  static void OnImeClosed(void* data, Evas_Object* view, void* eventInfo);
  static void      OnCertificateConfirmed(void* data, Evas_Object*, void* eventInfo);
  static void      OnSslCertificateChanged(void* data, Evas_Object*, void* eventInfo);
  static void      OnContextMenuShown(void* data, Evas_Object*, void* eventInfo);
  static void      OnContextMenuHidden(void* data, Evas_Object*, void* eventInfo);
  static void      OnFullscreenEntered(void* data, Evas_Object*, void* eventInfo);
  static void      OnFullscreenExited(void* data, Evas_Object*, void* eventInfo);
  static void      OnTextFound(void* data, Evas_Object*, void* eventInfo);
  static void      OnAuthenticationChallenged(Evas_Object*, Ewk_Auth_Challenge* authChallenge, void* data);
  static void      OnJavaScriptEvaluated(Evas_Object* o, const char* result, void* data);
  static void      OnJavaScriptInjected(Evas_Object* o, Ewk_Script_Message message);
  static void      OnJavaScriptEntireMessageReceived(Evas_Object* o, Ewk_Script_Message message);
  static Eina_Bool OnJavaScriptAlert(Evas_Object* o, const char* alert_text, void*);
  static Eina_Bool OnJavaScriptConfirm(Evas_Object* o, const char* message, void*);
  static Eina_Bool OnJavaScriptPrompt(Evas_Object* o, const char* message, const char* default_value, void*);
  static void      OnHitTestCreated(Evas_Object*, int x, int y, int hitTestMode, Ewk_Hit_Test* hitTest, void* data);
  static void      OnScreenshotCaptured(Evas_Object* image, void* data);
  static void      OnVideoPlaying(Evas_Object*, Eina_Bool isPlaying, void* data);
  static void      OnPlainTextReceived(Evas_Object* o, const char* plainText, void* data);
  static Eina_Bool OnGeolocationPermission(Evas_Object*, Ewk_Geolocation_Permission_Request* request, void* data);
  static Eina_Bool OnUserMediaPermissonRequest(Evas_Object*, Ewk_User_Media_Permission_Request* request, void* data);
  static void      OnWebAuthDisplayQR(void* data, Evas_Object*, void* contents);
  static void      OnWebAuthResponse(void* data, Evas_Object*, void*);
  static void      OnFileChooserRequested(void* data, Evas_Object*, void* request);
  static void      OnWebProcessCrashed(void* data, Evas_Object*, void*);
  static void      OnPlaybackVideoReady(void* data, Evas_Object*, void*);
  static void      OnPlaybackVideoStarted(void* data, Evas_Object*, void*);
  static void      OnPlaybackVideoFinished(void* data, Evas_Object*, void*);
  static void      OnPlaybackVideoStopped(void* data, Evas_Object*, void*);
  static void      OnPlaybackVideoPaused(void* data, Evas_Object*, void*);
  static void OnMediaPlaybackLoad(void* data, Evas_Object* view, void* eventInfo);
  static void OnMediaPlaybackVideoReady(void* data, Evas_Object* view, void* eventInfo);
  static void OnMediaPlaybackReady(void* data, Evas_Object* view, void* eventInfo);
  static void OnMediaPlaybackStart(void* data, Evas_Object* view, void* eventInfo);
  static void OnMediaPlaybackFinish(void* data, Evas_Object* view, void* eventInfo);
  static void OnMediaPlaybackStop(void* data, Evas_Object* view, void* eventInfo);
  static void OnAudioTracksCount(void* data, Evas_Object* view, void* eventInfo);
  static void OnDrmInitData(void* data, Evas_Object* view, void* eventInfo);
  static void OnDrmInitComplete(void* data, Evas_Object* view, void* eventInfo);
  static void OnDrmError(void* data, Evas_Object* view, void* eventInfo);
  static void OnMediaPlayerMessage(void* data, Evas_Object* view, void* eventInfo);
  static void OnSubtitlePlay(void* data, Evas_Object* view, void* eventInfo);
  static void OnSubtitlePause(void* data, Evas_Object* view, void* eventInfo);
  static void OnSubtitleResume(void* data, Evas_Object* view, void* eventInfo);
  static void OnSubtitleStop(void* data, Evas_Object* view, void* eventInfo);
  static void OnSubtitleShow(void* data, Evas_Object* view, void* eventInfo);
  static void OnSubtitleHide(void* data, Evas_Object* view, void* eventInfo);
  static void OnSubtitleSeekStart(void* data, Evas_Object* view, void* eventInfo);
  static void OnSubtitleSeekCompleted(void* data, Evas_Object* view, void* eventInfo);
  static void OnSubtitleData(void* data, Evas_Object* view, void* eventInfo);
  static void OnDownloadableFontDescriptor(void* data, Evas_Object* view, void* eventInfo);
  static void OnParentalRatingCheckRequested(void* data, Evas_Object* view, void* eventInfo);

  void UpdateImage(tbm_surface_h buffer);
  void InitWebView();
  template<typename Function>
  static void ForEachViewEventCallback(Function function);
  void RegisterViewEventCallbacks();
  void UnregisterViewEventCallbacks();
  WebEngineManager::ProfilePtr mProfile;
  bool FeedMouseEvent(const TouchEvent& touch);
  bool FeedTouchEvent(const TouchEvent& touch);

  /**
   * @brief Destroy and re-create native image.
   */
  void ResetDaliImageSource();

  // ewk web view.
  Dali::NativeImagePtr                                              mDaliImageSrc;
  Evas_Object*                                                      mWebView;
  uint32_t                                                          mWidth;
  uint32_t                                                          mHeight;
  bool                                                              mIsIncognito;
  std::unique_ptr<WebEngineBackForwardList>                         mWebEngineBackForwardList;
  std::unique_ptr<WebEngineSettings>                                mWebEngineSettings;
  std::unordered_map<std::string, JavaScriptMessageHandlerCallback> mJavaScriptInjectedCallbacks;
  Dali::WebEngineUserMediaPermissionRequest*                        mWebUserMediaPermissionRequest;
  Dali::WebEngineDeviceListGet*                                     mDeviceListGet;

  // callback.
  WebEnginePageLoadCallback                   mLoadStartedCallback;
  WebEnginePageLoadCallback                   mLoadInProgressCallback;
  WebEnginePageLoadCallback                   mLoadFinishedCallback;
  WebEnginePageLoadErrorCallback              mLoadErrorCallback;
  WebEngineUrlChangedCallback                 mUrlChangedCallback;
  WebEngineScrollEdgeReachedCallback          mScrollEdgeReachedCallback;
  WebEngineOverScrolledCallback               mOverScrolledCallback;
  WebEngineFormRepostDecidedCallback          mFormRepostDecidedCallback;
  WebEngineConsoleMessageReceivedCallback     mConsoleMessageReceivedCallback;
  WebEngineResponsePolicyDecidedCallback      mResponsePolicyDecidedCallback;
  WebEngineNavigationPolicyDecidedCallback    mNavigationPolicyDecidedCallback;
  WebEngineNewWindowPolicyDecidedCallback     mNewWindowPolicyDecidedCallback;
  WebEngineNewWindowCreatedCallback           mNewWindowCreatedCallback;
  WebEngineFrameRenderedCallback              mFrameRenderedCallback;
  WebEngineCertificateCallback                mCertificateConfirmedCallback;
  std::function<void()> mCloseRequestedCallback;
  std::function<void()> mImeOpenedCallback;
  std::function<void()> mImeClosedCallback;
  WebEngineCertificateCallback                mSslCertificateChangedCallback;
  WebEngineHttpAuthHandlerCallback            mHttpAuthHandlerCallback;
  WebEngineContextMenuShownCallback           mContextMenuShownCallback;
  WebEngineContextMenuHiddenCallback          mContextMenuHiddenCallback;
  WebEngineFullscreenEnteredCallback          mFullscreenEnteredCallback;
  WebEngineFullscreenExitedCallback           mFullscreenExitedCallback;
  WebEngineTextFoundCallback                  mTextFoundCallback;
  WebEngineHitTestCreatedCallback             mHitTestCreatedCallback;
  JavaScriptAlertCallback                     mJavaScriptAlertCallback;
  JavaScriptConfirmCallback                   mJavaScriptConfirmCallback;
  JavaScriptPromptCallback                    mJavaScriptPromptCallback;
  ScreenshotCapturedCallback                  mScreenshotCapturedCallback;
  VideoPlayingCallback                        mVideoPlayingCallback;
  GeolocationPermissionCallback               mGeolocationPermissionCallback;
  PlainTextReceivedCallback                   mPlainTextReceivedCallback;
  JavaScriptMessageHandlerCallback            mJavaScriptEvaluatedCallback;
  JavaScriptEntireMessageHandlerCallback      mJavaScriptEntireMessageReceivedCallback;
  WebEngineWebAuthDisplayQRCallback           mWebAuthDisplayQRCallback;
  WebEngineWebAuthResponseCallback            mWebAuthResponseCallback;
  WebEngineFileChooserRequestedCallback       mFileChooserRequestedCallback;
  WebEngineWebProcessCrashedCallback          mWebProcessCrashedCallback;
  WebEngineUserMediaPermissionRequestCallback mUserMediaPermissionRequestCallback;
  WebEngineDeviceConnectionChangedCallback    mDeviceConnectionChangedCallback;
  WebEngineDeviceListGetCallback              mDeviceListGetCallback;
  WebEnginePlaybackVideoReadyCallback         mPlaybackVideoReadyCallback;
  WebEnginePlaybackVideoStartedCallback       mPlaybackVideoStartedCallback;
  WebEnginePlaybackVideoFinishedCallback      mPlaybackVideoFinishedCallback;
  WebEnginePlaybackVideoStoppedCallback       mPlaybackVideoStoppedCallback;
  WebEnginePlaybackVideoPausedCallback        mPlaybackVideoPausedCallback;

  std::function<void(Dali::WebEngineMediaPlaybackInfo&)> mMediaPlaybackLoadCallback;
  std::function<void(Dali::WebEngineMediaPlaybackInfo&)> mMediaPlaybackVideoReadyCallback;
  std::function<void(Dali::WebEngineMediaPlaybackInfo&)> mMediaPlaybackReadyCallback;
  std::function<void(Dali::WebEngineMediaPlaybackInfo&)> mMediaPlaybackStartCallback;
  std::function<void(Dali::WebEngineMediaPlaybackInfo&)> mMediaPlaybackFinishCallback;
  std::function<void(Dali::WebEngineMediaPlaybackInfo&)> mMediaPlaybackStopCallback;
  std::function<void(const Dali::WebEngineAudioTracksInfo&)> mAudioTracksChangedCallback;
  std::function<void(const Dali::WebEngineDrmInitData&)> mDrmInitDataReceivedCallback;
  std::function<void(Dali::WebEngineDrmInitCompletionInfo&)> mDrmInitCompletedCallback;
  std::function<void(const Dali::WebEngineDrmError&)> mDrmErrorCallback;
  std::function<void(const std::string&)> mMediaPlayerMessageReceivedCallback;
  std::function<void(const Dali::WebEngineSubtitleTrackInfo&)> mSubtitlePlaybackStartedCallback;
  std::function<void()> mSubtitlePlaybackPausedCallback;
  std::function<void()> mSubtitlePlaybackResumedCallback;
  std::function<void()> mSubtitlePlaybackStoppedCallback;
  std::function<void(bool)> mSubtitleVisibilityChangedCallback;
  std::function<void(double)> mSubtitleSeekStartedCallback;
  std::function<void()> mSubtitleSeekCompletedCallback;
  std::function<void(const Dali::WebEngineSubtitleData&)> mSubtitleDataReceivedCallback;
  std::function<void(const Dali::WebEngineDownloadableFontDescriptor&)> mDownloadableFontDescriptorReceivedCallback;
  std::function<void(const Dali::WebEngineParentalRatingInfo&)> mParentalRatingCheckRequestedCallback;
};
} // namespace Plugin
} //namespace DALI_NAMESPACE

#endif
