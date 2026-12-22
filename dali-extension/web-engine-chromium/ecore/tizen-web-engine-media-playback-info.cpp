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

#include "tizen-web-engine-media-playback-info.h"

namespace DALI_NAMESPACE
{
namespace Plugin
{

TizenWebEngineMediaPlaybackInfo::TizenWebEngineMediaPlaybackInfo(Ewk_Media_Playback_Info* info)
: mEwkInfo(info)
{
}

TizenWebEngineMediaPlaybackInfo::~TizenWebEngineMediaPlaybackInfo()
{
}

std::string TizenWebEngineMediaPlaybackInfo::GetUrl() const
{
  const char* url = ewk_media_playback_info_media_url_get(mEwkInfo);
  return url ? std::string(url) : std::string();
}

std::string TizenWebEngineMediaPlaybackInfo::GetMimeType() const
{
  const char* mimeType = ewk_media_playback_info_mime_type_get(mEwkInfo);
  return mimeType ? std::string(mimeType) : std::string();
}

int32_t TizenWebEngineMediaPlaybackInfo::GetMediaId() const
{
  return ewk_media_playback_info_video_id_get(mEwkInfo);
}

Dali::WebEngineBrowserMediaView::HardwareDecoder TizenWebEngineMediaPlaybackInfo::GetDecoder() const
{
  switch(ewk_media_playback_info_decoder_get(mEwkInfo))
  {
    case EWK_HARDWARE_DECODERS_MAIN:
    {
      return Dali::WebEngineBrowserMediaView::HardwareDecoder::MAIN;
    }
    case EWK_HARDWARE_DECODERS_SUB:
    {
      return Dali::WebEngineBrowserMediaView::HardwareDecoder::SUB;
    }
    case EWK_HARDWARE_DECODERS_BOTH:
    {
      return Dali::WebEngineBrowserMediaView::HardwareDecoder::BOTH;
    }
    default:
    {
      return Dali::WebEngineBrowserMediaView::HardwareDecoder::NONE;
    }
  }
}

void TizenWebEngineMediaPlaybackInfo::SetTranslatedUrl(const std::string& url)
{
  ewk_media_playback_info_translated_url_set(mEwkInfo, url.c_str());
}

void TizenWebEngineMediaPlaybackInfo::SetDrmInfo(const std::string& drmInfo)
{
  ewk_media_playback_info_drm_info_set(mEwkInfo, drmInfo.c_str());
}

void TizenWebEngineMediaPlaybackInfo::SetMediaResourceAcquired(bool acquired)
{
  ewk_media_playback_info_media_resource_acquired_set(mEwkInfo, acquired ? EINA_TRUE : EINA_FALSE);
}

} // namespace Plugin
} //namespace DALI_NAMESPACE
