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

#include <dali/devel-api/adaptor-framework/web-engine/web-engine-profile.h>
#include <dali/integration-api/debug.h>

#include <windows.h>

#include <cstdio>
#include <filesystem>
#include <string>

namespace
{
constexpr int32_t CHROMIUM = 0;
bool              factoryCalled{false};

void RecordMessage(Dali::Integration::Log::DebugPriority, std::string& message)
{
  std::fputs(message.c_str(), stderr);
  if(message.find("Windows Chromium WebEngine backend is not implemented") != std::string::npos)
  {
    factoryCalled = true;
  }
}
} // unnamed namespace

int wmain(int argc, wchar_t** argv)
{
  if(argc != 2)
  {
    return 1;
  }

  Dali::Integration::Log::InstallLogFunction(RecordMessage);
  auto engine = Dali::WebEngine::New(CHROMIUM);
  Dali::Integration::Log::UninstallLogFunction();
  if(engine || !factoryCalled)
  {
    std::fputs("Expected the Chromium factory to report an unavailable backend\n", stderr);
    return 1;
  }

  // Inspect the DLL that the adaptor loaded, without loading it a second time.
  auto    installedPath = std::filesystem::path(argv[1]).make_preferred();
  HMODULE module        = GetModuleHandleW(installedPath.c_str());
  if(!module || !GetProcAddress(module, "CreateWebEnginePlugin"))
  {
    std::fputs("The installed Chromium plugin or its factory was not found\n", stderr);
    return 1;
  }

  using Destroy = void (*)(Dali::WebEnginePlugin*);
  using GetApi  = const Dali::WebEngineProfileApi* (*)(uint32_t);
  auto destroy  = reinterpret_cast<Destroy>(GetProcAddress(module, "DestroyWebEnginePlugin"));
  auto getApi   = reinterpret_cast<GetApi>(GetProcAddress(module, "GetWebEngineProfileApi"));
  if(!destroy || !getApi || getApi(1) || getApi(0))
  {
    std::fputs("Unexpected Chromium plugin exports or profile API\n", stderr);
    return 1;
  }
  destroy(nullptr);
  if(Dali::WebEngineRuntime::GetDefaultProfile())
  {
    std::fputs("Unexpected default profile for the Chromium plugin stub\n", stderr);
    return 1;
  }
  return 0;
}
