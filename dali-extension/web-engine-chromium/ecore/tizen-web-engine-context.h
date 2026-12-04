#ifndef DALI_PLUGIN_WEB_ENGINE_CONTEXT_H
#define DALI_PLUGIN_WEB_ENGINE_CONTEXT_H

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
#include <Eina.h>
#include <dali/devel-api/adaptor-framework/web-engine/web-engine-async-request.h>
#include <dali/integration-api/adaptor-framework/web-engine-native-handle-provider.h>
#include "../../web-engine-common/web-engine-async-request.h"

#include <dali/devel-api/adaptor-framework/web-engine/web-engine-browser-controls.h>
#include <dali/devel-api/adaptor-framework/web-engine/web-engine-context.h>
#include <dali/devel-api/threading/mutex.h>
#include <dali/extension-api/adaptor-framework/event-thread-callback.h>

#include <memory>
#include <queue>
#include <string>

#include <ewk_intercept_request.h>

struct Ewk_Context;

namespace DALI_NAMESPACE
{
namespace Plugin
{
/**
 * @brief A class TizenWebEngineContext for context of chromium.
 */
class TizenWebEngineContext : public Dali::WebEngineContext, public Dali::WebEngineContextConfiguration, public Dali::WebEngineAsyncRequestContext, public Dali::WebEngineBrowserContext, public Dali::Integration::WebEngineNativeHandleProvider
{
public:
  Dali::Any GetNativeHandle() const override;

  bool SetCacheEnabled(bool enabled) override;
  bool SetCertificatePath(const std::string& path) override;
  bool RequestDeleteAllWebStorage() override;
  void SetTimeOffset(double offset) override;
  void SetTimeZoneOffset(double zoneOffset, double daylightSavingTime) override;
  bool SetMaxRefreshRate(int32_t rate) override;

  /**
   * @brief Constructor.
   */
  explicit TizenWebEngineContext(Ewk_Context* context);

  /**
   * @brief Destructor.
   */
  ~TizenWebEngineContext();
  void StopAsyncRequests();
  bool SetRequestInterceptedCallback(InterceptedCallback callback) override;
  bool SetRequestCancelledCallback(CancelledCallback callback) override;
  void SetRequestOrigin(Dali::WebEnginePlugin* plugin, uint32_t id) override;

  /**
   * @brief Unregister some callbacks of Context.
   */
  void UnregisterContextCallbacks();

  /**
   * @copydoc Dali::WebEngineContext::GetCacheModel()
   */
  CacheModel GetCacheModel() const override;

  /**
   * @copydoc Dali::WebEngineContext::SetCacheModel()
   */
  void SetCacheModel(CacheModel cacheModel) override;

  /**
   * @copydoc Dali::WebEngineContext::SetProxyUri()
   */
  void SetProxyUri(const std::string& uri) override;

  /**
   * @copydoc Dali::WebEngineContext::GetProxyUri()
   */
  std::string GetProxyUri() const override;

  /**
   * @copydoc Dali::WebEngineContext::SetProxyBypassRule()
   */
  void SetProxyBypassRule(const std::string& proxy, const std::string& bypass) override;

  /**
   * @copydoc Dali::WebEngineContext::GetProxyBypassRule()
   */
  std::string GetProxyBypassRule() const override;

  /**
   * @copydoc Dali::WebEngineContext::SetDefaultProxyAuth()
   */
  void SetDefaultProxyAuth(const std::string& username, const std::string& password) override;

  /**
   * @copydoc Dali::WebEngineContext::SetCertificateFilePath()
   */
  void SetCertificateFilePath(const std::string& certificatePath) override;

  /**
   * @copydoc Dali::WebEngineContext::GetCertificateFilePath()
   */
  std::string GetCertificateFilePath() const override;

  /**
   * @copydoc Dali::WebEngineContext::DeleteAllWebDatabase()
   */
  void DeleteAllWebDatabase() override;

  /**
   * @copydoc Dali::WebEngineContext::GetWebDatabaseOrigins()
   */
  bool GetWebDatabaseOrigins(WebEngineSecurityOriginAcquiredCallback callback) override;

  /**
   * @copydoc Dali::WebEngineContext::DeleteWebDatabase()
   */
  bool DeleteWebDatabase(WebEngineSecurityOrigin& origin) override;

  /**
   * @copydoc Dali::WebEngineContext::GetWebStorageOrigins()
   */
  bool GetWebStorageOrigins(WebEngineSecurityOriginAcquiredCallback callback) override;

  /**
   * @copydoc Dali::WebEngineContext::GetWebStorageUsageForOrigin()
   */
  bool GetWebStorageUsageForOrigin(WebEngineSecurityOrigin& origin, WebEngineStorageUsageAcquiredCallback callback) override;

  /**
   * @copydoc Dali::WebEngineContext::DeleteAllWebStorage()
   */
  void DeleteAllWebStorage() override;

  /**
   * @copydoc Dali::WebEngineContext::DeleteWebStorage()
   */
  bool DeleteWebStorage(WebEngineSecurityOrigin& origin) override;

  /**
   * @copydoc Dali::WebEngineContext::DeleteLocalFileSystem()
   */
  void DeleteLocalFileSystem() override;

  /**
   * @copydoc Dali::WebEngineContext::ClearCache()
   */
  void ClearCache() override;

  /**
   * @copydoc Dali::WebEngineContext::DeleteApplicationCache()
   */
  bool DeleteApplicationCache(WebEngineSecurityOrigin& origin) override;

  /**
   * @copydoc Dali::WebEngineContext::GetFormPasswordList()
   */
  void GetFormPasswordList(WebEngineFormPasswordAcquiredCallback callback) override;

  /**
   * @copydoc Dali::WebEngineContext::RegisterDownloadStartedCallback()
   */
  void RegisterDownloadStartedCallback(WebEngineDownloadStartedCallback callback) override;

  /**
   * @copydoc Dali::WebEngineContext::RegisterMimeOverriddenCallback()
   */
  void RegisterMimeOverriddenCallback(WebEngineMimeOverriddenCallback callback) override;

  uint32_t StartInspectorServer(uint32_t port) override;
  bool StopInspectorServer() override;

  /**
   * @copydoc Dali::WebEngineContext::RegisterRequestInterceptedCallback()
   */
  void RegisterRequestInterceptedCallback(WebEngineRequestInterceptedCallback callback) override;

  /**
   * @copydoc Dali::WebEngineContext::EnableCache()
   */
  void EnableCache(bool cacheEnabled) override;

  /**
   * @copydoc Dali::WebEngineContext::IsCacheEnabled()
   */
  bool IsCacheEnabled() const override;

  /**
   * @copydoc Dali::WebEngineContext::SetAppId()
   */
  void SetAppId(const std::string& appID) override;

  /**
   * @copydoc Dali::WebEngineContext::SetAppVersion()
   */
  bool SetAppVersion(const std::string& appVersion) override;

  /**
   * @copydoc Dali::WebEngineContext::SetApplicationType()
   */
  void SetApplicationType(const ApplicationType applicationType) override;

  /**
   * @copydoc Dali::WebEngineContext::SetTimeOffset()
   */
  void SetTimeOffset(float timeOffset) override;

  /**
   * @copydoc Dali::WebEngineContext::SetTimeZoneOffset()
   */
  void SetTimeZoneOffset(float timeZoneOffset, float daylightSavingTime) override;

  /**
   * @copydoc Dali::WebEngineContext::SetDefaultZoomFactor()
   */
  void SetDefaultZoomFactor(float zoomFactor) override;

  /**
   * @copydoc Dali::WebEngineContext::GetDefaultZoomFactor()
   */
  float GetDefaultZoomFactor() const override;

  /**
   * @copydoc Dali::WebEngineContext::RegisterUrlSchemesAsCorsEnabled()
   */
  void RegisterUrlSchemesAsCorsEnabled(const std::vector<std::string>& schemes) override;

  /**
   * @copydoc Dali::WebEngineContext::RegisterJsPluginMimeTypes()
   */
  void RegisterJsPluginMimeTypes(const std::vector<std::string>& mimeTypes) override;

  /**
   * @copydoc Dali::WebEngineContext::DeleteAllApplicationCache()
   */
  bool DeleteAllApplicationCache() override;

  /**
   * @copydoc Dali::WebEngineContext::DeleteAllWebIndexedDatabase()
   */
  bool DeleteAllWebIndexedDatabase() override;

  /**
   * @copydoc Dali::WebEngineContext::DeleteFormPasswordDataList()
   */
  void DeleteFormPasswordDataList(const std::vector<std::string>& list) override;

  /**
   * @copydoc Dali::WebEngineContext::DeleteAllFormPasswordData()
   */
  void DeleteAllFormPasswordData() override;

  /**
   * @copydoc Dali::WebEngineContext::DeleteAllFormCandidateData()
   */
  void DeleteAllFormCandidateData() override;

  /**
   * @copydoc Dali::WebEngineContext::FreeUnusedMemory()
   */
  bool FreeUnusedMemory() override;

private:
  /**
   * @brief Callback to be called when http request need be intercepted.
   * @param [in] interceptor The http request interceptor.
   */
  void RequestIntercepted(Dali::WebEngineRequestInterceptorPtr interceptor);

  /**
   * @brief Callback for intercepting http request.
   *
   * @param[in] context context of web engine
   * @param[in] request http request
   * @param[in] data data for callback
   */
  bool                                   EnsureAsyncRequests();
  static void                            OnAsyncRequest(Ewk_Context*, Ewk_Intercept_Request*, void*);
  static void                            OnAsyncInvalidation(Ewk_Context*, Ewk_Intercept_Request*, void*);
  std::shared_ptr<AsyncRequests::Bridge> mAsyncRequests;

  static void OnRequestIntercepted(Ewk_Context* context, Ewk_Intercept_Request* request, void* data);

  /**
   * @brief Callback for getting security origins.
   *
   * @param[in] origins security origins list
   * @param[in] data data for callback
   */
  static void OnSecurityOriginsAcquired(Eina_List* origins, void* data);

  /**
   * @brief Callback for getting storage.
   *
   * @param[in] usage usage for storage
   * @param[in] data data for callback
   */
  static void OnStorageUsageAcquired(uint64_t usage, void* data);

  /**
   * @brief Callback for getting form passwords.
   *
   * @param[in] list list for form password
   * @param[in] data data for callback
   */
  static void OnFormPasswordsAcquired(Eina_List* list, void* data);

  /**
   * @brief Callback for download started.
   *
   * @param[in] downloadUrl url to download
   * @param[in] data data for callback
   */
  static void OnDownloadStarted(const char* downloadUrl, void* data);

  /**
   * @brief Callback for overriding default mime type.
   *
   * @param[in] url url for which the mime type can be overridden
   * @param[in] mime current mime type
   * @param[out] newMime a new mime type for url
   * @param[in] data data for callback
   *
   * @return true in case mime should be overridden by the contents of new mime,
   * false otherwise.
   */
  static Eina_Bool OnMimeOverridden(const char* url, const char* mime, char** newMime, void* data);

private:
  WebEngineSecurityOriginAcquiredCallback mWebSecurityOriginAcquiredCallback;
  WebEngineStorageUsageAcquiredCallback   mWebStorageUsageAcquiredCallback;
  WebEngineFormPasswordAcquiredCallback   mWebFormPasswordAcquiredCallback;
  WebEngineDownloadStartedCallback        mWebDownloadStartedCallback;
  WebEngineMimeOverriddenCallback         mWebMimeOverriddenCallback;
  bool                                    mMimeBridgeInstalled{false};
  WebEngineRequestInterceptedCallback     mWebRequestInterceptedCallback;
  Ewk_Context*                            mEwkContext;
};

} // namespace Plugin
} //namespace DALI_NAMESPACE

#endif // DALI_PLUGIN_WEB_ENGINE_CONTEXT_H
