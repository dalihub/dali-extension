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

#include "tizen-web-engine-manager.h"
#include <ewk_intercept_request_internal.h>
#include <ewk_context_product.h>
#include "tizen-web-engine-context.h"
#include "tizen-web-engine-request-interceptor.h"
#include "tizen-web-engine-security-origin.h"

#include <ewk_context.h>
#include <ewk_context_internal.h>
#include <ewk_context_product.h>

#include <limits>

namespace DALI_NAMESPACE
{
namespace Plugin
{
namespace
{
uint32_t GetRequestBodySize(Ewk_Intercept_Request* request)
{
  const int64_t length = ewk_intercept_request_body_length_get(request);
  if(length <= 0 || length > static_cast<int64_t>(std::numeric_limits<uint32_t>::max()))
  {
    return 0;
  }
  return static_cast<uint32_t>(length);
}
} // namespace

Dali::Any TizenWebEngineContext::GetNativeHandle() const
{
  if(!WebEngineManager::IsAvailable() || !mEwkContext)
  {
    return {};
  }
  return Dali::Any(mEwkContext);
}

TizenWebEngineContext::TizenWebEngineContext(Ewk_Context* context)
: mWebSecurityOriginAcquiredCallback(nullptr),
  mWebStorageUsageAcquiredCallback(nullptr),
  mWebFormPasswordAcquiredCallback(nullptr),
  mWebDownloadStartedCallback(nullptr),
  mWebMimeOverriddenCallback(nullptr),
  mWebRequestInterceptedCallback(nullptr),
  mEwkContext(context)
{
}

TizenWebEngineContext::~TizenWebEngineContext()
{
  StopAsyncRequests();
  UnregisterContextCallbacks();
}

void TizenWebEngineContext::UnregisterContextCallbacks()
{
  ewk_context_intercept_request_callback_set(mEwkContext, nullptr, nullptr);
  ewk_context_did_start_download_callback_set(mEwkContext, nullptr, nullptr);
  ewk_context_mime_override_callback_set(mEwkContext, nullptr, nullptr);
}

Dali::WebEngineContext::CacheModel TizenWebEngineContext::GetCacheModel() const
{
  return static_cast<Dali::WebEngineContext::CacheModel>(ewk_context_cache_model_get(mEwkContext));
}

void TizenWebEngineContext::SetCacheModel(Dali::WebEngineContext::CacheModel cacheModel)
{
  ewk_context_cache_model_set(mEwkContext, static_cast<Ewk_Cache_Model>(cacheModel));
}

void TizenWebEngineContext::SetProxyUri(const std::string& uri)
{
  ewk_context_proxy_uri_set(mEwkContext, uri.c_str());
}

std::string TizenWebEngineContext::GetProxyUri() const
{
  const char* uri = ewk_context_proxy_uri_get(mEwkContext);
  return uri ? std::string(uri) : std::string();
}

void TizenWebEngineContext::SetProxyBypassRule(const std::string& proxy, const std::string& bypass)
{
  ewk_context_proxy_set(mEwkContext, proxy.c_str(), bypass.c_str());
}

std::string TizenWebEngineContext::GetProxyBypassRule() const
{
  const char* rule = ewk_context_proxy_bypass_rule_get(mEwkContext);
  return rule ? std::string(rule) : std::string();
}

void TizenWebEngineContext::SetDefaultProxyAuth(const std::string& username, const std::string& password)
{
  ewk_context_proxy_default_auth_set(mEwkContext, username.c_str(), password.c_str());
}

void TizenWebEngineContext::SetCertificateFilePath(const std::string& certificatePath)
{
  ewk_context_certificate_file_set(mEwkContext, certificatePath.c_str());
}

std::string TizenWebEngineContext::GetCertificateFilePath() const
{
  const char* path = ewk_context_certificate_file_get(mEwkContext);
  return path ? std::string(path) : std::string();
}

void TizenWebEngineContext::DeleteAllWebDatabase()
{
  ewk_context_web_database_delete_all(mEwkContext);
}

bool TizenWebEngineContext::GetWebDatabaseOrigins(Dali::WebEngineContext::WebEngineSecurityOriginAcquiredCallback callback)
{
  mWebSecurityOriginAcquiredCallback = callback;
  return ewk_context_web_database_origins_get(mEwkContext, &TizenWebEngineContext::OnSecurityOriginsAcquired, this);
}

bool TizenWebEngineContext::DeleteWebDatabase(WebEngineSecurityOrigin& origin)
{
  TizenWebEngineSecurityOrigin* engineOrigin = static_cast<TizenWebEngineSecurityOrigin*>(&origin);
  return ewk_context_web_database_delete(mEwkContext, engineOrigin->GetSecurityOrigin());
}

bool TizenWebEngineContext::GetWebStorageOrigins(Dali::WebEngineContext::WebEngineSecurityOriginAcquiredCallback callback)
{
  mWebSecurityOriginAcquiredCallback = callback;
  return ewk_context_web_storage_origins_get(mEwkContext, &TizenWebEngineContext::OnSecurityOriginsAcquired, this);
}

bool TizenWebEngineContext::GetWebStorageUsageForOrigin(WebEngineSecurityOrigin& origin, Dali::WebEngineContext::WebEngineStorageUsageAcquiredCallback callback)
{
  mWebStorageUsageAcquiredCallback           = callback;
  TizenWebEngineSecurityOrigin* engineOrigin = static_cast<TizenWebEngineSecurityOrigin*>(&origin);
  return ewk_context_web_storage_usage_for_origin_get(mEwkContext, engineOrigin->GetSecurityOrigin(), &TizenWebEngineContext::OnStorageUsageAcquired, this);
}

void TizenWebEngineContext::DeleteAllWebStorage()
{
  ewk_context_web_storage_delete_all(mEwkContext);
}

bool TizenWebEngineContext::DeleteWebStorage(WebEngineSecurityOrigin& origin)
{
  TizenWebEngineSecurityOrigin* engineOrigin = static_cast<TizenWebEngineSecurityOrigin*>(&origin);
  return ewk_context_web_storage_origin_delete(mEwkContext, engineOrigin->GetSecurityOrigin());
}

void TizenWebEngineContext::DeleteLocalFileSystem()
{
  ewk_context_local_file_system_all_delete(mEwkContext);
}

void TizenWebEngineContext::ClearCache()
{
  ewk_context_cache_clear(mEwkContext);
}

bool TizenWebEngineContext::DeleteApplicationCache(WebEngineSecurityOrigin& origin)
{
  TizenWebEngineSecurityOrigin* engineOrigin = static_cast<TizenWebEngineSecurityOrigin*>(&origin);
  return ewk_context_application_cache_delete(mEwkContext, engineOrigin->GetSecurityOrigin());
}

void TizenWebEngineContext::GetFormPasswordList(Dali::WebEngineContext::WebEngineFormPasswordAcquiredCallback callback)
{
  mWebFormPasswordAcquiredCallback = callback;
  ewk_context_form_password_data_list_get(mEwkContext, &TizenWebEngineContext::OnFormPasswordsAcquired, this);
}

void TizenWebEngineContext::RegisterDownloadStartedCallback(Dali::WebEngineContext::WebEngineDownloadStartedCallback callback)
{
  mWebDownloadStartedCallback = callback;
  if(mWebDownloadStartedCallback)
  {
    ewk_context_did_start_download_callback_set(mEwkContext, &TizenWebEngineContext::OnDownloadStarted, this);
  }
  else
  {
    ewk_context_did_start_download_callback_set(mEwkContext, nullptr, nullptr);
  }
}

void TizenWebEngineContext::RegisterMimeOverriddenCallback(Dali::WebEngineContext::WebEngineMimeOverriddenCallback callback)
{
  if(!WebEngineManager::IsAvailable() || !mEwkContext)
  {
    return;
  }
  // Keep the native bridge while the context is alive. The native callback
  // holder can still be on the engine stack during an application callback.
  if(callback && !mMimeBridgeInstalled)
  {
    ewk_context_mime_override_callback_set(mEwkContext, &TizenWebEngineContext::OnMimeOverridden, this);
    mMimeBridgeInstalled = true;
  }
  mWebMimeOverriddenCallback = std::move(callback);
}

uint32_t TizenWebEngineContext::StartInspectorServer(uint32_t port)
{
  return ewk_context_inspector_server_start(mEwkContext, port);
}

bool TizenWebEngineContext::StopInspectorServer()
{
  return ewk_context_inspector_server_stop(mEwkContext);
}

void TizenWebEngineContext::RegisterRequestInterceptedCallback(Dali::WebEngineContext::WebEngineRequestInterceptedCallback callback)
{
  DALI_ASSERT_ALWAYS(!mAsyncRequests && "Cannot mix legacy and asynchronous interception");
  mWebRequestInterceptedCallback = callback;
  if(mWebRequestInterceptedCallback)
  {
    ewk_context_intercept_request_callback_set(mEwkContext, &TizenWebEngineContext::OnRequestIntercepted, this);
  }
  else
  {
    ewk_context_intercept_request_callback_set(mEwkContext, nullptr, nullptr);
  }
}

bool TizenWebEngineContext::SetMaxRefreshRate(int32_t rate)
{
  if(!mEwkContext || rate < 1 || rate > 60)
  {
    return false;
  }
  ewk_context_max_refresh_rate_set(mEwkContext, rate);
  return true;
}

bool TizenWebEngineContext::SetCacheEnabled(bool enabled)
{
  return ewk_context_cache_disabled_set(mEwkContext, !enabled);
}

bool TizenWebEngineContext::SetCertificatePath(const std::string& path)
{
  return ewk_context_certificate_file_set(mEwkContext, path.c_str());
}

bool TizenWebEngineContext::RequestDeleteAllWebStorage()
{
  return ewk_context_web_storage_delete_all(mEwkContext);
}

void TizenWebEngineContext::SetTimeOffset(double offset)
{
  ewk_context_time_offset_set(mEwkContext, offset);
}

void TizenWebEngineContext::SetTimeZoneOffset(double zoneOffset, double daylightSavingTime)
{
  ewk_context_timezone_offset_set(mEwkContext, zoneOffset, daylightSavingTime);
}

void TizenWebEngineContext::EnableCache(bool cacheEnabled)
{
  ewk_context_cache_disabled_set(mEwkContext, !cacheEnabled);
}

bool TizenWebEngineContext::IsCacheEnabled() const
{
  return !ewk_context_cache_disabled_get(mEwkContext);
}

void TizenWebEngineContext::SetAppId(const std::string& appId)
{
  ewk_context_tizen_app_id_set(mEwkContext, appId.c_str());
}

bool TizenWebEngineContext::SetAppVersion(const std::string& appVersion)
{
  return ewk_context_tizen_app_version_set(mEwkContext, appVersion.c_str());
}

void TizenWebEngineContext::SetApplicationType(const ApplicationType applicationType)
{
  ewk_context_application_type_set(mEwkContext, static_cast<Ewk_Application_Type>(applicationType));
}

void TizenWebEngineContext::SetTimeOffset(float timeOffset)
{
  ewk_context_time_offset_set(mEwkContext, double(timeOffset));
}

void TizenWebEngineContext::SetTimeZoneOffset(float timeZoneOffset, float daylightSavingTime)
{
  ewk_context_timezone_offset_set(mEwkContext, double(timeZoneOffset), double(daylightSavingTime));
}

void TizenWebEngineContext::SetDefaultZoomFactor(float zoomFactor)
{
  ewk_context_default_zoom_factor_set(mEwkContext, double(zoomFactor));
}

float TizenWebEngineContext::GetDefaultZoomFactor() const
{
  return (float)ewk_context_default_zoom_factor_get(mEwkContext);
}

void TizenWebEngineContext::RegisterUrlSchemesAsCorsEnabled(const std::vector<std::string>& schemes)
{
  Eina_List* list = nullptr;
  for(std::vector<std::string>::const_iterator it = schemes.begin(); it != schemes.end(); ++it)
  {
    list = eina_list_append(list, (*it).c_str());
  }
  // EWK copies scheme strings during the call; only list nodes are owned here.
  ewk_context_register_url_schemes_as_cors_enabled(mEwkContext, list);
  eina_list_free(list);
}

void TizenWebEngineContext::RegisterJsPluginMimeTypes(const std::vector<std::string>& mimeTypes)
{
  Eina_List* list = nullptr;
  for(std::vector<std::string>::const_iterator it = mimeTypes.begin(); it != mimeTypes.end(); ++it)
  {
    list = eina_list_append(list, (*it).c_str());
  }
  ewk_context_register_jsplugin_mime_types(mEwkContext, list);
  eina_list_free(list);
}

bool TizenWebEngineContext::DeleteAllApplicationCache()
{
  return ewk_context_application_cache_delete_all(mEwkContext);
}

bool TizenWebEngineContext::DeleteAllWebIndexedDatabase()
{
  return ewk_context_web_indexed_database_delete_all(mEwkContext);
}

void TizenWebEngineContext::DeleteFormPasswordDataList(const std::vector<std::string>& list)
{
  Eina_List* eList = nullptr;
  for(std::vector<std::string>::const_iterator it = list.begin(); it != list.end(); ++it)
  {
    eList = eina_list_append(eList, (*it).c_str());
  }
  ewk_context_form_password_data_list_free(mEwkContext, eList);
  eina_list_free(eList);
}

void TizenWebEngineContext::DeleteAllFormPasswordData()
{
  ewk_context_form_password_data_delete_all(mEwkContext);
}

void TizenWebEngineContext::DeleteAllFormCandidateData()
{
  ewk_context_form_candidate_data_delete_all(mEwkContext);
}

bool TizenWebEngineContext::FreeUnusedMemory()
{
  return ewk_context_notify_low_memory(mEwkContext);
}

void TizenWebEngineContext::RequestIntercepted(Dali::WebEngineRequestInterceptorPtr interceptor)
{
  if(mWebRequestInterceptedCallback)
  {
    mWebRequestInterceptedCallback(interceptor);
  }
}

void TizenWebEngineContext::StopAsyncRequests()
{
  if(mAsyncRequests)
  {
    mAsyncRequests->Close();
  }
}

bool TizenWebEngineContext::EnsureAsyncRequests()
{
#if defined(OS_TIZEN_TV)
  if(!mAsyncRequests)
  {
    DALI_ASSERT_ALWAYS(!mWebRequestInterceptedCallback && "Cannot mix legacy and asynchronous interception");
    mAsyncRequests = AsyncRequests::Bridge::New();
    ewk_context_intercept_request_cancel_callback_set(mEwkContext, &TizenWebEngineContext::OnAsyncInvalidation, mAsyncRequests->Token());
    ewk_context_intercept_request_callback_set(mEwkContext, &TizenWebEngineContext::OnAsyncRequest, mAsyncRequests->Token());
  }
  return true;
#else
  return false;
#endif
}

bool TizenWebEngineContext::SetRequestInterceptedCallback(InterceptedCallback callback)
{
  return EnsureAsyncRequests() && mAsyncRequests->SetIntercepted(std::move(callback));
}

bool TizenWebEngineContext::SetRequestCancelledCallback(CancelledCallback callback)
{
  return EnsureAsyncRequests() && mAsyncRequests->SetCancelled(std::move(callback));
}

void TizenWebEngineContext::SetRequestOrigin(Dali::WebEnginePlugin* plugin, uint32_t id)
{
  AsyncRequests::Origins::Set(WebEngineManager::Get().Find(plugin), id);
}

void TizenWebEngineContext::OnAsyncInvalidation(Ewk_Context*, Ewk_Intercept_Request* request, void* token)
{
  if(auto bridge = AsyncRequests::Bridge::Find(token))
  {
    bridge->Invalidate(request);
  }
}

void TizenWebEngineContext::OnAsyncRequest(Ewk_Context*, Ewk_Intercept_Request* request, void* token)
{
  auto bridge = AsyncRequests::Bridge::Find(token);
  if(!bridge)
  {
    ewk_intercept_request_ignore(request);
    return;
  }
  AsyncRequests::Metadata metadata{};
  metadata.viewId = AsyncRequests::Origins::Get(ewk_intercept_request_view_get(request));
  const char* url = ewk_intercept_request_url_get(request);
  const char* method = ewk_intercept_request_http_method_get(request);
  metadata.url = url ? url : "";
  metadata.method = method ? method : "";

  const Eina_Hash* headers = ewk_intercept_request_headers_get(request);
  if(headers)
  {
    eina_hash_foreach(headers, [](const Eina_Hash*, const void* key, void* value, void* data) -> Eina_Bool
    {
      static_cast<Dali::Property::Map*>(data)->Insert(static_cast<const char*>(key), static_cast<const char*>(value));
      return EINA_TRUE;
    }, &metadata.headers);
  }

  AsyncRequests::Operations operations;
  operations.ignore = [request] { return ewk_intercept_request_ignore(request); };
  operations.status = [request](int32_t code, const std::string& text)
  {
    return ewk_intercept_request_response_status_set(request, code, text.c_str());
  };
  operations.header = [request](const std::string& name, const std::string& value)
  {
    return ewk_intercept_request_response_header_add(request, name.c_str(), value.c_str());
  };
  operations.response = [request](const std::string& responseHeaders, const uint8_t* body, uint32_t length)
  {
    static const uint8_t empty = 0;
    return ewk_intercept_request_response_set(request, responseHeaders.c_str(), reinterpret_cast<const char*>(body ? body : &empty), length);
  };
  operations.body = [request](const uint8_t* body, uint32_t length)
  {
    static const uint8_t empty = 0;
    return ewk_intercept_request_response_body_set(request, reinterpret_cast<const char*>(body ? body : &empty), length);
  };
  operations.chunk = [request](const uint8_t* body, uint32_t length)
  {
    return ewk_intercept_request_response_write_chunk(request, reinterpret_cast<const char*>(body), length);
  };
  operations.requestBody = [request]() -> const uint8_t*
  {
    if(GetRequestBodySize(request) == 0)
    {
      return nullptr;
    }
    return reinterpret_cast<const uint8_t*>(ewk_intercept_request_body_get(request));
  };
  operations.requestBodySize = [request]() { return GetRequestBodySize(request); };
  bridge->Intercept(request, std::move(metadata), std::move(operations));
}

void TizenWebEngineContext::OnRequestIntercepted(Ewk_Context*, Ewk_Intercept_Request* request, void* userData)
{
  TizenWebEngineContext*               pThis          = static_cast<TizenWebEngineContext*>(userData);
  Dali::WebEngineRequestInterceptorPtr webInterceptor = TizenWebEngineRequestInterceptor::New(request);
  pThis->RequestIntercepted(webInterceptor);
}

void TizenWebEngineContext::OnSecurityOriginsAcquired(Eina_List* origins, void* userData)
{
  TizenWebEngineContext*                                      pThis = static_cast<TizenWebEngineContext*>(userData);
  std::vector<std::unique_ptr<Dali::WebEngineSecurityOrigin>> originsList;

  Eina_List* it   = nullptr;
  void*      data = nullptr;
  EINA_LIST_FOREACH(origins, it, data)
  {
    if(data)
    {
      Ewk_Security_Origin*                           securityOrigin = static_cast<Ewk_Security_Origin*>(data);
      std::unique_ptr<Dali::WebEngineSecurityOrigin> origin(new TizenWebEngineSecurityOrigin(securityOrigin));
      originsList.push_back(std::move(origin));
    }
  }

  pThis->mWebSecurityOriginAcquiredCallback(originsList);
}

void TizenWebEngineContext::OnStorageUsageAcquired(uint64_t usage, void* userData)
{
  TizenWebEngineContext* pThis = static_cast<TizenWebEngineContext*>(userData);
  pThis->mWebStorageUsageAcquiredCallback(usage);
}

void TizenWebEngineContext::OnFormPasswordsAcquired(Eina_List* list, void* userData)
{
  TizenWebEngineContext*                                             pThis = static_cast<TizenWebEngineContext*>(userData);
  std::vector<std::unique_ptr<Dali::WebEngineContext::PasswordData>> passwordDataList;

  Eina_List* it   = nullptr;
  void*      data = nullptr;
  EINA_LIST_FOREACH(list, it, data)
  {
    if(data)
    {
      Ewk_Password_Data*                                    ewkPassword = static_cast<Ewk_Password_Data*>(data);
      std::unique_ptr<Dali::WebEngineContext::PasswordData> passwordData(new Dali::WebEngineContext::PasswordData());
      passwordData->url            = ewkPassword->url;
      passwordData->useFingerprint = ewkPassword->useFingerprint;
      passwordDataList.push_back(std::move(passwordData));
    }
  }

  pThis->mWebFormPasswordAcquiredCallback(passwordDataList);
}

void TizenWebEngineContext::OnDownloadStarted(const char* downloadUrl, void* userData)
{
  TizenWebEngineContext* pThis = static_cast<TizenWebEngineContext*>(userData);
  pThis->mWebDownloadStartedCallback(downloadUrl);
}

Eina_Bool TizenWebEngineContext::OnMimeOverridden(const char* url, const char* defaultMime, char** newMime, void* userData)
{
  auto* self = static_cast<TizenWebEngineContext*>(userData);
  auto callback = self->mWebMimeOverriddenCallback;
  std::string overridingMime;
  if(!newMime || !callback || !callback(url ? url : "", defaultMime ? defaultMime : "", overridingMime) || overridingMime.empty())
  {
    return false;
  }
  // The engine owns the replacement string when this callback succeeds.
  *newMime = strdup(overridingMime.c_str());
  return *newMime != nullptr;
}

} // namespace Plugin
} //namespace DALI_NAMESPACE
