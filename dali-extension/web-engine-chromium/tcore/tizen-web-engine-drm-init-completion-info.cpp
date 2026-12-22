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

#include "tizen-web-engine-drm-init-completion-info.h"

// EXTERNAL INCLUDES
#include <dali/integration-api/debug.h>
#include <limits>
#include <type_traits>

namespace DALI_NAMESPACE
{
namespace Plugin
{

TizenWebEngineDrmInitCompletionInfo::TizenWebEngineDrmInitCompletionInfo(wv_drm_init_complete_s* info)
: mWvInfo(info)
{
}

TizenWebEngineDrmInitCompletionInfo::~TizenWebEngineDrmInitCompletionInfo()
{
}

const uint8_t* TizenWebEngineDrmInitCompletionInfo::GetPsshData() const
{
  return mWvInfo->pssh_data;
}

uint32_t TizenWebEngineDrmInitCompletionInfo::GetPsshDataSize() const
{
  return mWvInfo->pssh_data_length;
}

void TizenWebEngineDrmInitCompletionInfo::SetDecryptor(uint64_t decryptor)
{
  using Decryptor = decltype(mWvInfo->decryptor);
  // Pass only values that fit in the bit width of the native field.
  if(decryptor > std::numeric_limits<std::make_unsigned_t<Decryptor>>::max())
  {
    DALI_LOG_ERROR("The decryptor does not fit in the native field and is not passed to the web engine.\n");
    return;
  }
  mWvInfo->decryptor = static_cast<Decryptor>(decryptor);
}

} // namespace Plugin
} //namespace DALI_NAMESPACE
