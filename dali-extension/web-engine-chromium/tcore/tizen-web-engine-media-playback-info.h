#ifndef DALI_PLUGIN_TIZEN_WEB_ENGINE_MEDIA_PLAYBACK_INFO_H
#define DALI_PLUGIN_TIZEN_WEB_ENGINE_MEDIA_PLAYBACK_INFO_H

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
#include <dali/devel-api/adaptor-framework/web-engine/web-engine-browser-media.h>
#include <wv_media_playback_info.h>
#include <wv_media_playback_info_product.h>
#include <string>

namespace DALI_NAMESPACE
{
namespace Plugin
{
/**
 * @brief A class TizenWebEngineMediaPlaybackInfo for media playback information.
 *
 * The object refers to the playback information of the web engine, which is valid only during the playback callback.
 */
class TizenWebEngineMediaPlaybackInfo : public Dali::WebEngineMediaPlaybackInfo
{
public:
  /**
   * @brief Constructor.
   */
  explicit TizenWebEngineMediaPlaybackInfo(wv_media_playback_info_h info);

  /**
   * @brief Destructor.
   */
  ~TizenWebEngineMediaPlaybackInfo() override;

  /**
   * @copydoc Dali::WebEngineMediaPlaybackInfo::GetUrl()
   */
  std::string GetUrl() const override;

  /**
   * @copydoc Dali::WebEngineMediaPlaybackInfo::GetMimeType()
   */
  std::string GetMimeType() const override;

  /**
   * @copydoc Dali::WebEngineMediaPlaybackInfo::GetMediaId()
   */
  int32_t GetMediaId() const override;

  /**
   * @copydoc Dali::WebEngineMediaPlaybackInfo::GetDecoder()
   */
  Dali::WebEngineBrowserMediaView::HardwareDecoder GetDecoder() const override;

  /**
   * @copydoc Dali::WebEngineMediaPlaybackInfo::SetTranslatedUrl()
   */
  void SetTranslatedUrl(const std::string& url) override;

  /**
   * @copydoc Dali::WebEngineMediaPlaybackInfo::SetDrmInfo()
   */
  void SetDrmInfo(const std::string& drmInfo) override;

  /**
   * @copydoc Dali::WebEngineMediaPlaybackInfo::SetMediaResourceAcquired()
   */
  void SetMediaResourceAcquired(bool acquired) override;

private:
  wv_media_playback_info_h mWvInfo;
};

} // namespace Plugin
} //namespace DALI_NAMESPACE

#endif // DALI_PLUGIN_TIZEN_WEB_ENGINE_MEDIA_PLAYBACK_INFO_H
