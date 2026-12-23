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

#include <dali-extension/web-engine-common/web-engine-async-request.h>
#include <atomic>
#include <cassert>
#include <future>
#include <chrono>
#include <limits>

using namespace Dali::Plugin::AsyncRequests;

struct Native
{
  int calls{0};
  int ignored{0};
  int full{0};
  int chunks{0};
  Operations Ops()
  {
    Operations ops;
    ops.ignore = [&] { ++calls; ++ignored; return true; };
    ops.status = [&](int32_t, const std::string&) { ++calls; return true; };
    ops.header = [&](const std::string&, const std::string&) { ++calls; return true; };
    ops.response = [&](const std::string&, const uint8_t*, uint32_t) { ++calls; ++full; return true; };
    ops.body = [&](const uint8_t*, uint32_t) { ++calls; ++full; return true; };
    ops.chunk = [&](const uint8_t*, uint32_t n) { ++calls; ++chunks; return n != 0; };
    return ops;
  }
};
Metadata Info()
{
  Metadata info{};
  info.viewId = 123;
  info.url = "same-url";
  info.method = "GET";
  info.headers.Insert("header", "value");
  return info;
}

void ResponseLengthBoundary()
{
  auto bridge = Bridge::New();
  Native native;
  Dali::WebEngineAsyncRequestPtr retained;
  bridge->SetIntercepted([&](auto request) { retained = request; });
  auto operations = native.Ops();
  const auto maximum = std::numeric_limits<uint32_t>::max();
  uint32_t received = 0;
  operations.response = [&](const std::string&, const uint8_t*, uint32_t length) { received = length; return true; };
  operations.body = [&](const uint8_t*, uint32_t length) { received = length; return true; };
  operations.chunk = [&](const uint8_t*, uint32_t length) { received = length; return true; };
  const uint8_t body = 0;
  bridge->Intercept(&native, Info(), operations);
  assert(retained->SetResponse("headers", &body, maximum));
  assert(received == maximum);
  bridge->Invalidate(&native);
  bridge->Intercept(&native, Info(), operations);
  received = 0;
  assert(retained->SetResponseBody(&body, maximum));
  assert(received == maximum);
  bridge->Invalidate(&native);
  bridge->Intercept(&native, Info(), operations);
  received = 0;
  assert(retained->WriteResponseChunk(&body, maximum));
  assert(received == maximum);
  bridge->Invalidate(&native);
}

void ResponseAndCancellation()
{
  auto bridge = Bridge::New();
  Native native;
  Dali::WebEngineAsyncRequestPtr retained;
  bridge->SetIntercepted([&](auto request) { retained = request; });
  uint64_t cancelled = 0;
  bridge->SetCancelled([&](uint64_t id, uint32_t viewId, const auto&, const auto&, const auto&)
  {
    cancelled = id;
    assert(viewId == 123);
    // Reentrant response after invalidation fails without a native call.
    assert(!retained->Ignore());
  });
  bridge->Intercept(&native, Info(), native.Ops());
  auto firstId = retained->GetRequestId();
  assert(retained->GetWebViewId() == 123);
  assert(!retained->Ignore());
  std::thread worker([&]
  {
    assert(retained->SetResponseStatus(200, "OK"));
    assert(retained->SetResponse("HTTP/1.1 200 OK\r\n\r\n", nullptr, 0));
    assert(!retained->SetResponseBody(nullptr, 0));
  });
  worker.join();
  bridge->Invalidate(&native);
  assert(cancelled == 0);
  bridge->Intercept(&native, Info(), native.Ops());
  assert(firstId != retained->GetRequestId());
  bridge->Invalidate(&native);
  assert(cancelled == retained->GetRequestId());
  assert(retained->GetUrl() == "same-url");
  auto count = native.calls;
  retained.reset();
  assert(native.calls == count);
}

void StreamingAndAbandonment()
{
  auto bridge = Bridge::New();
  Native native;
  Dali::WebEngineAsyncRequestPtr retained;
  bridge->SetIntercepted([&](auto request)
  {
    assert(!request->WriteResponseChunk(reinterpret_cast<const uint8_t*>("x"), 1));
    retained = request;
  });
  bridge->Intercept(&native, Info(), native.Ops());
  assert(!retained->WriteResponseChunk(nullptr, 1));
  assert(retained->WriteResponseChunk(reinterpret_cast<const uint8_t*>("x"), 1));
  assert(!retained->SetResponseStatus(201, "late"));
  assert(!retained->SetResponseBody(nullptr, 0));
  assert(!retained->WriteResponseChunk(nullptr, 0));
  assert(!retained->WriteResponseChunk(reinterpret_cast<const uint8_t*>("x"), 1));
  assert(native.chunks == 2);
  bridge->Invalidate(&native);

  bridge->Intercept(&native, Info(), native.Ops());
  retained.reset();
  assert(native.full == 1); // Asynchronous abandonment sends an empty 503.
  bridge->Invalidate(&native);

  bridge->SetIntercepted([](auto) {});
  bridge->Intercept(&native, Info(), native.Ops());
  assert(native.ignored == 1); // Callback-scoped abandonment passes through.

  bridge->SetIntercepted({});
  bridge->Intercept(&native, Info(), native.Ops());
  assert(native.ignored == 2);
}

void InvalidationGate()
{
  auto bridge = Bridge::New();
  Native native;
  Dali::WebEngineAsyncRequestPtr retained;
  bridge->SetIntercepted([&](auto request) { retained = request; });
  std::promise<void> entered, release;
  auto proceed = release.get_future().share();
  auto operations = native.Ops();
  operations.response = [&](const auto&, auto, auto)
  {
    entered.set_value();
    proceed.wait();
    ++native.full;
    return true;
  };
  bridge->Intercept(&native, Info(), std::move(operations));
  auto response = std::async(std::launch::async, [&] { return retained->SetResponse("headers", nullptr, 0); });
  entered.get_future().wait();
  auto invalidation = std::async(std::launch::async, [&] { bridge->Invalidate(&native); });
  assert(invalidation.wait_for(std::chrono::milliseconds(20)) == std::future_status::timeout);
  release.set_value();
  assert(response.get());
  invalidation.get();
  assert(!retained->SetResponse("late", nullptr, 0));
}

void ObserverDrainAndShutdown()
{
  auto bridge = Bridge::New();
  Native native;
  std::promise<void> entered, release;
  auto proceed = release.get_future().share();
  bridge->SetIntercepted([&](auto) { entered.set_value(); proceed.wait(); });
  auto interception = std::async(std::launch::async, [&] { bridge->Intercept(&native, Info(), native.Ops()); });
  entered.get_future().wait();
  auto removal = std::async(std::launch::async, [&] { return bridge->SetIntercepted({}); });
  assert(removal.wait_for(std::chrono::milliseconds(20)) == std::future_status::timeout);
  release.set_value();
  interception.get();
  assert(removal.get());
  assert(native.ignored == 1);

  Dali::WebEngineAsyncRequestPtr retained;
  bridge->SetIntercepted([&](auto request) { retained = request; });
  bridge->Intercept(&native, Info(), native.Ops());
  bridge->Close();
  auto count = native.calls;
  assert(!retained->SetResponse("late", nullptr, 0));
  retained.reset();
  assert(native.calls == count);
  auto token = bridge->Token();
  bridge.reset();
  assert(!Bridge::Find(token));
}

void EarlyWriterStopAndValidation()
{
  auto bridge = Bridge::New();
  Native native;
  Dali::WebEngineAsyncRequestPtr retained;
  bridge->SetIntercepted([&](auto request) { retained = request; });
  auto operations = native.Ops();
  operations.chunk = [&](auto, auto) { ++native.chunks; return false; };
  int cancelled = 0;
  bridge->SetCancelled([&](auto, auto, const auto&, const auto&, const auto&) { ++cancelled; });
  bridge->Intercept(&native, Info(), std::move(operations));
  Dali::Property::Map invalidHeaders;
  invalidHeaders.Insert("valid", "string");
  invalidHeaders.Insert("invalid", 42);
  assert(!retained->AddResponseHeaders(invalidHeaders));
  assert(native.calls == 0);
  assert(retained->WriteResponseChunk(reinterpret_cast<const uint8_t*>("x"), 1) == false);
  assert(!retained->SetResponseStatus(200, "late"));
  bridge->Invalidate(&native);
  assert(cancelled == 1);
}

void WorkerResponseBeforeCallbackReturns()
{
  auto bridge = Bridge::New();
  Native native;
  bridge->SetIntercepted([&](auto request)
  {
    std::thread worker([request]
    {
      assert(request->SetResponse("headers", nullptr, 0));
    });
    worker.join();
  });
  bridge->Intercept(&native, Info(), native.Ops());
  assert(native.full == 1);
  assert(native.ignored == 0);
  bridge->Invalidate(&native);
}

void RequestBodyOnlyDuringCallback()
{
  auto bridge = Bridge::New();
  Native native;
  static const uint8_t body[] = {'{', 0, '}'};
  int bodyCalls = 0;
  auto operations = native.Ops();
  operations.requestBody = [&]() -> const uint8_t* { ++bodyCalls; return body; };
  operations.requestBodySize = [&]() -> uint32_t { ++bodyCalls; return sizeof(body); };

  Dali::WebEngineAsyncRequestPtr retained;
  bool inCallback = false;
  bool fromWorker = false;
  bridge->SetIntercepted([&](auto request)
  {
    inCallback = request->GetBody() == body && request->GetBodySize() == sizeof(body);
    std::thread worker([&]
    {
      fromWorker = request->GetBody() == nullptr && request->GetBodySize() == 0;
    });
    worker.join();
    retained = request;
  });
  bridge->Intercept(&native, Info(), operations);
  assert(inCallback);
  assert(fromWorker);
  assert(bodyCalls == 2);
  assert(retained->GetBody() == nullptr);
  assert(retained->GetBodySize() == 0);
  assert(bodyCalls == 2);
  bridge->Invalidate(&native);

  bool unsupported = false;
  bridge->SetIntercepted([&](auto request)
  {
    unsupported = request->GetBody() == nullptr && request->GetBodySize() == 0;
  });
  bridge->Intercept(&native, Info(), native.Ops());
  assert(unsupported);
  bridge->Invalidate(&native);
}

enum class Submission
{
  RESPONSE,
  BODY,
  CHUNK
};

void ShutdownRace(Submission submission, bool closeFirst, bool observeCancellation)
{
  auto bridge = Bridge::New();
  Native native;
  Dali::WebEngineAsyncRequestPtr retained;
  bridge->SetIntercepted([&](auto request) { retained = request; });
  int notifications = 0;
  if(observeCancellation)
  {
    bridge->SetCancelled([&](auto, auto, const auto&, const auto&, const auto&)
    {
      ++notifications;
    });
  }

  std::promise<void> entered, release, invalidationStarted;
  auto proceed = release.get_future().share();
  std::atomic<bool> nativeCallActive{false};
  auto nativeCall = [&]
  {
    ++native.calls;
    nativeCallActive = true;
    entered.set_value();
    proceed.wait();
    nativeCallActive = false;
    return true;
  };
  auto operations = native.Ops();
  operations.response = [&](const auto&, auto, auto) { return nativeCall(); };
  operations.body = [&](auto, auto) { return nativeCall(); };
  operations.chunk = [&](auto, auto) { return nativeCall(); };
  bridge->Intercept(&native, Info(), std::move(operations));
  const auto requestId = retained->GetRequestId();
  if(submission != Submission::RESPONSE)
  {
    assert(retained->SetResponseStatus(200, "OK"));
    assert(retained->AddResponseHeader("Content-Type", "application/octet-stream"));
  }

  auto response = std::async(std::launch::async, [&]
  {
    switch(submission)
    {
      case Submission::RESPONSE:
        return retained->SetResponse("HTTP/1.1 200 OK\r\n\r\n", nullptr, 0);
      case Submission::BODY:
        return retained->SetResponseBody(nullptr, 0);
      case Submission::CHUNK:
        return retained->WriteResponseChunk(reinterpret_cast<const uint8_t*>("x"), 1);
    }
    return false;
  });
  assert(entered.get_future().wait_for(std::chrono::seconds(2)) == std::future_status::ready);

  auto invalidate = [&]
  {
    invalidationStarted.set_value();
    bridge->Invalidate(&native);
    // The engine may release its last request reference after this returns.
    assert(!nativeCallActive.load());
  };
  auto close = [&]
  {
    bridge->Close();
    // The owner may tear down native views and contexts after this returns.
    assert(!nativeCallActive.load());
  };
  auto waitForClosing = [&]
  {
    // Public handler admission confirms Close has stopped accepting work.
    // No application callback is running, so this does not wait on the worker.
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(2);
    while(bridge->SetIntercepted({}))
    {
      assert(std::chrono::steady_clock::now() < deadline);
      std::this_thread::yield();
    }
  };

  std::future<void> invalidation;
  std::future<void> shutdown;
  if(closeFirst)
  {
    shutdown = std::async(std::launch::async, close);
    waitForClosing();
    invalidation = std::async(std::launch::async, invalidate);
  }
  else
  {
    invalidation = std::async(std::launch::async, invalidate);
    assert(invalidationStarted.get_future().wait_for(std::chrono::seconds(2)) == std::future_status::ready);
    assert(invalidation.wait_for(std::chrono::milliseconds(20)) == std::future_status::timeout);
    shutdown = std::async(std::launch::async, close);
    waitForClosing();
  }
  assert(invalidation.wait_for(std::chrono::milliseconds(20)) == std::future_status::timeout);
  assert(shutdown.wait_for(std::chrono::milliseconds(20)) == std::future_status::timeout);

  release.set_value();
  assert(response.get());
  assert(invalidation.wait_for(std::chrono::seconds(2)) == std::future_status::ready);
  assert(shutdown.wait_for(std::chrono::seconds(2)) == std::future_status::ready);
  invalidation.get();
  shutdown.get();
  assert(notifications == 0);

  const auto calls = native.calls;
  assert(retained->GetRequestId() == requestId);
  assert(retained->GetUrl() == "same-url");
  assert(retained->GetHeaders().Count() == 1);
  assert(!retained->SetResponse("late", nullptr, 0));
  assert(!retained->SetResponseBody(nullptr, 0));
  assert(!retained->WriteResponseChunk(reinterpret_cast<const uint8_t*>("x"), 1));
  retained.reset();
  assert(native.calls == calls);
}

void ShutdownAndInvalidationRaces()
{
  for(auto submission : {Submission::RESPONSE, Submission::BODY, Submission::CHUNK})
  {
    for(bool observeCancellation : {false, true})
    {
      ShutdownRace(submission, false, observeCancellation);
      ShutdownRace(submission, true, observeCancellation);
    }
  }
}

namespace
{
std::vector<std::string> nativeFailureMessages;

void CaptureNativeFailure(Dali::Integration::Log::DebugPriority priority, std::string& message)
{
  assert(priority == Dali::Integration::Log::ERROR);
  nativeFailureMessages.push_back(message);
}
}

void NativeFailureLogging()
{
  Dali::Integration::Log::InstallLogFunction(CaptureNativeFailure);
  auto bridge = Bridge::New();
  Native native;
  Dali::WebEngineAsyncRequestPtr retained;
  bridge->SetIntercepted([&](auto request) { retained = request; });
  auto operations = native.Ops();
  operations.status = [&](auto, const auto&) { ++native.calls; return false; };
  operations.header = [&](const auto&, const auto&) { ++native.calls; return false; };
  operations.body = [&](auto, auto) { ++native.calls; return false; };
  bridge->Intercept(&native, Info(), operations);
  auto checkFailure = [&](const char* operation)
  {
    assert(nativeFailureMessages.size() == 1);
    const auto& message = nativeFailureMessages.front();
    assert(message.find(operation) != std::string::npos);
    assert(message.find("requestId=" + std::to_string(retained->GetRequestId())) != std::string::npos);
    nativeFailureMessages.clear();
  };

  Dali::Property::Map invalidHeaders;
  invalidHeaders.Insert("invalid", 42);
  assert(!retained->SetResponseStatus(99, "invalid"));
  assert(!retained->AddResponseHeaders(invalidHeaders));
  assert(!retained->SetResponseBody(nullptr, 1));
  assert(native.calls == 0);
  assert(nativeFailureMessages.empty());

  assert(!retained->SetResponseStatus(200, "OK"));
  assert(nativeFailureMessages.size() == 1);
  assert(nativeFailureMessages.front().find("statusCode=200") != std::string::npos);
  checkFailure("Native SetResponseStatus failed");
  assert(!retained->AddResponseHeader("name", "value"));
  checkFailure("Native AddResponseHeader failed");
  Dali::Property::Map headers;
  headers.Insert("name", "value");
  assert(!retained->AddResponseHeaders(headers));
  checkFailure("Native AddResponseHeaders failed");
  // Logging preparation failures must not consume response capability.
  assert(retained->SetResponse("HTTP/1.1 200 OK\r\n\r\n", nullptr, 0));
  bridge->Invalidate(&native);

  bridge->Intercept(&native, Info(), operations);
  assert(!retained->SetResponseBody(nullptr, 0));
  checkFailure("Native SetResponseBody failed");
  const auto calls = native.calls;
  assert(!retained->SetResponseStatus(200, "late"));
  assert(!retained->AddResponseHeader("name", "late"));
  assert(!retained->AddResponseHeaders(headers));
  assert(!retained->SetResponseBody(nullptr, 0));
  assert(native.calls == calls);
  assert(nativeFailureMessages.empty());
  bridge->Invalidate(&native);

  bridge->Intercept(&native, Info(), native.Ops());
  assert(retained->SetResponseStatus(200, "OK"));
  assert(retained->AddResponseHeader("name", "value"));
  assert(retained->AddResponseHeaders(headers));
  assert(retained->WriteResponseChunk(reinterpret_cast<const uint8_t*>("x"), 1));
  assert(!retained->WriteResponseChunk(nullptr, 0));
  assert(nativeFailureMessages.empty());
  bridge->Invalidate(&native);
  bridge->Intercept(&native, Info(), native.Ops());
  assert(retained->SetResponseBody(nullptr, 0));
  assert(nativeFailureMessages.empty());
  bridge->Invalidate(&native);
  Dali::Integration::Log::UninstallLogFunction();
}

int main()
{
  ResponseLengthBoundary();
  ResponseAndCancellation();
  StreamingAndAbandonment();
  InvalidationGate();
  ObserverDrainAndShutdown();
  EarlyWriterStopAndValidation();
  WorkerResponseBeforeCallbackReturns();
  RequestBodyOnlyDuringCallback();
  ShutdownAndInvalidationRaces();
  NativeFailureLogging();
}
