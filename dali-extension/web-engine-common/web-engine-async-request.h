#pragma once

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

#include <dali/devel-api/adaptor-framework/web-engine/web-engine-async-request.h>
#include <dali/integration-api/debug.h>
#include <dali/public-api/common/dali-common.h>
#include <algorithm>
#include <atomic>
#include <condition_variable>
#include <limits>
#include <map>
#include <mutex>
#include <thread>
#include <utility>
#include <vector>

namespace DALI_NAMESPACE
{
namespace Plugin
{
namespace AsyncRequests
{
class Origins
{
public:
  static void Set(void* view, uint32_t id)
  {
    std::lock_guard<std::mutex> lock(Mutex());
    if(id) Values()[view] = id;
    else Values().erase(view);
  }
  static uint32_t Get(void* view)
  {
    std::lock_guard<std::mutex> lock(Mutex());
    auto found = Values().find(view);
    return found == Values().end() ? 0 : found->second;
  }

private:
  static std::mutex& Mutex()
  {
    static auto* mutex = new std::mutex; return *mutex;
  }
  static std::map<void*, uint32_t>& Values()
  {
    static auto* values = new std::map<void*, uint32_t>;
    return *values;
  }
};

struct Metadata
{
  uint64_t id;
  uint32_t viewId;
  std::string url;
  std::string method;
  Property::Map headers;
};

struct Operations
{
  std::function<bool()> ignore;
  std::function<bool(int32_t, const std::string&)> status;
  std::function<bool(const std::string&, const std::string&)> header;
  std::function<bool(const std::string&, const uint8_t*, uint32_t)> response;
  std::function<bool(const uint8_t*, uint32_t)> body;
  std::function<bool(const uint8_t*, uint32_t)> chunk;
  std::function<const uint8_t*()> requestBody;
  std::function<uint32_t()> requestBodySize;
};

struct State
{
  enum class Phase { PREPARING, STREAMING, SUBMITTED, PASSED_THROUGH, STOPPED, INVALIDATED };
  std::mutex gate;
  Metadata metadata;
  Operations operations;
  Phase phase{Phase::PREPARING};
  bool intercepting{true};
  bool pending{true};
  std::thread::id interceptionThread{std::this_thread::get_id()};

  bool Active() const
  {
    return phase == Phase::PREPARING || phase == Phase::STREAMING;
  }

  void Abandon()
  {
    std::lock_guard<std::mutex> lock(gate);
    if(!Active()) return;
    pending = false;
    if(phase == Phase::STREAMING)
    {
      phase = Phase::SUBMITTED;
      operations.chunk(nullptr, 0);
    }
    else if(intercepting && interceptionThread == std::this_thread::get_id())
    {
      phase = Phase::PASSED_THROUGH;
      operations.ignore();
    }
    else
    {
      phase = Phase::SUBMITTED;
      operations.response("HTTP/1.1 503 Service Unavailable\r\nContent-Length: 0\r\n\r\n", nullptr, 0);
    }
  }
};

class Request final : public WebEngineAsyncRequest
{
public:
  explicit Request(std::shared_ptr<State> state) : mState(std::move(state)) {}
  ~Request() override
  {
    mState->Abandon();
  }
  uint64_t GetRequestId() const override
  {
    return mState->metadata.id;
  }
  uint32_t GetWebViewId() const override
  {
    return mState->metadata.viewId;
  }
  std::string GetUrl() const override
  {
    return mState->metadata.url;
  }
  std::string GetMethod() const override
  {
    return mState->metadata.method;
  }
  Property::Map GetHeaders() const override
  {
    std::lock_guard<std::mutex> lock(mState->gate);
    return mState->metadata.headers;
  }
  bool Ignore() override
  {
    std::lock_guard<std::mutex> lock(mState->gate);
    if(mState->phase != State::Phase::PREPARING || !mState->intercepting ||
       mState->interceptionThread != std::this_thread::get_id()) return false;
    mState->phase = State::Phase::PASSED_THROUGH;
    mState->pending = false;
    return mState->operations.ignore();
  }
  bool SetResponseStatus(int32_t code, const std::string& text) override
  {
    std::lock_guard<std::mutex> lock(mState->gate);
    if(code < 100 || code > 599 || mState->phase != State::Phase::PREPARING)
    {
      return false;
    }
    const bool result = mState->operations.status(code, text);
    if(!result)
    {
      DALI_LOG_ERROR("Native SetResponseStatus failed (requestId=%llu, statusCode=%d)\n", static_cast<unsigned long long>(mState->metadata.id), static_cast<int>(code));
    }
    return result;
  }
  bool AddResponseHeader(const std::string& name, const std::string& value) override
  {
    std::lock_guard<std::mutex> lock(mState->gate);
    if(mState->phase != State::Phase::PREPARING)
    {
      return false;
    }
    const bool result = mState->operations.header(name, value);
    if(!result)
    {
      DALI_LOG_ERROR("Native AddResponseHeader failed (requestId=%llu)\n", static_cast<unsigned long long>(mState->metadata.id));
    }
    return result;
  }
  bool AddResponseHeaders(const Property::Map& headers) override
  {
    std::vector<std::pair<std::string, std::string>> copied;
    for(uint32_t i = 0; i < headers.Count(); ++i)
    {
      const auto& key = headers.GetKeyAt(i);
      String value;
      if(key.type != Property::Key::Type::STRING || !headers.GetValue(i).Get(value))
      {
        return false;
      }
      copied.emplace_back(key.stringKey.CStr(), value.CStr());
    }
    std::lock_guard<std::mutex> lock(mState->gate);
    if(mState->phase != State::Phase::PREPARING)
    {
      return false;
    }
    for(const auto& header : copied)
    {
      if(!mState->operations.header(header.first, header.second))
      {
        DALI_LOG_ERROR("Native AddResponseHeaders failed (requestId=%llu)\n", static_cast<unsigned long long>(mState->metadata.id));
        return false;
      }
    }
    return true;
  }
  bool SetResponse(const std::string& headers, const uint8_t* body, uint32_t length) override
  {
    return Submit(body, length, [&] { return mState->operations.response(headers, body, length); });
  }
  bool SetResponseBody(const uint8_t* body, uint32_t length) override
  {
    return Submit(body, length, [&]
    {
      const bool result = mState->operations.body(body, length);
      if(!result)
      {
        DALI_LOG_ERROR("Native SetResponseBody failed (requestId=%llu)\n", static_cast<unsigned long long>(mState->metadata.id));
      }
      return result;
    });
  }
  bool WriteResponseChunk(const uint8_t* body, uint32_t length) override
  {
    if((body == nullptr) != (length == 0))
    {
      return false;
    }
    std::lock_guard<std::mutex> lock(mState->gate);
    if(!mState->Active() || mState->intercepting)
    {
      return false;
    }
    if(length == 0)
    {
      mState->phase = State::Phase::SUBMITTED;
      mState->pending = false;
    }
    else
    {
      mState->phase = State::Phase::STREAMING;
    }
    const bool result = mState->operations.chunk(body, length);
    if(!result && length != 0) mState->phase = State::Phase::STOPPED;
    return result;
  }
  const uint8_t* GetBody() const override
  {
    std::lock_guard<std::mutex> lock(mState->gate);
    if(!IsInInterceptionCallback() || !mState->operations.requestBody)
    {
      return nullptr;
    }
    return mState->operations.requestBody();
  }
  uint32_t GetBodySize() const override
  {
    std::lock_guard<std::mutex> lock(mState->gate);
    if(!IsInInterceptionCallback() || !mState->operations.requestBodySize)
    {
      return 0;
    }
    return mState->operations.requestBodySize();
  }

private:
  bool IsInInterceptionCallback() const
  {
    return mState->intercepting && mState->interceptionThread == std::this_thread::get_id();
  }
  template<typename Function>
  bool Submit(const uint8_t* body, uint32_t length, Function function)
  {
    if(!body && length != 0)
    {
      return false;
    }
    std::lock_guard<std::mutex> lock(mState->gate);
    if(mState->phase != State::Phase::PREPARING)
    {
      return false;
    }
    mState->phase = State::Phase::SUBMITTED;
    mState->pending = false;
    return function();
  }
  std::shared_ptr<State> mState;
};

/**
 * One permanent native bridge per context. Opaque numeric tokens prevent stale
 * callbacks from dereferencing destroyed contexts. Registry locks are never held
 * across native calls, waits or application callbacks.
 */
class Bridge : public std::enable_shared_from_this<Bridge>
{
public:
  using Intercepted = WebEngineAsyncRequestContext::InterceptedCallback;
  using Cancelled = WebEngineAsyncRequestContext::CancelledCallback;
  static std::shared_ptr<Bridge> New()
  {
    auto bridge = std::make_shared<Bridge>();
    std::lock_guard<std::mutex> lock(TokensMutex());
    const auto token = NextId();
    DALI_ASSERT_ALWAYS(token <= std::numeric_limits<uintptr_t>::max());
    bridge->mToken = static_cast<uintptr_t>(token);
    Tokens().emplace(bridge->mToken, bridge);
    return bridge;
  }
  static std::shared_ptr<Bridge> Find(void* token)
  {
    std::lock_guard<std::mutex> lock(TokensMutex());
    auto found = Tokens().find(reinterpret_cast<uintptr_t>(token));
    return found == Tokens().end() ? nullptr : found->second.lock();
  }
  void* Token() const
  {
    return reinterpret_cast<void*>(mToken);
  }
  ~Bridge()
  {
    Close();
    std::lock_guard<std::mutex> lock(TokensMutex());
    Tokens().erase(mToken);
  }
  bool SetIntercepted(Intercepted callback)
  {
    DALI_ASSERT_ALWAYS(std::find(Current().begin(), Current().end(), this) == Current().end() && "Register outside callbacks of the same profile");
    std::unique_lock<std::mutex> lock(mMutex);
    auto previous = std::move(mIntercepted);
    mCondition.wait(lock, [&] { return mInFlight == 0; });
    const bool accepting = mAccepting;
    if(accepting) mIntercepted = std::move(callback);
    lock.unlock();
    return accepting;
  }
  bool SetCancelled(Cancelled callback)
  {
    DALI_ASSERT_ALWAYS(std::find(Current().begin(), Current().end(), this) == Current().end() && "Register outside callbacks of the same profile");
    std::unique_lock<std::mutex> lock(mMutex);
    auto previous = std::move(mCancelled);
    mCondition.wait(lock, [&] { return mInFlight == 0; });
    const bool accepting = mAccepting;
    if(accepting) mCancelled = std::move(callback);
    lock.unlock();
    return accepting;
  }
  void Intercept(void* native, Metadata metadata, Operations operations)
  {
    auto state = std::make_shared<State>();
    metadata.id = NextId();
    state->metadata = std::move(metadata);
    state->operations = std::move(operations);
    Intercepted callback;
    {
      std::lock_guard<std::mutex> lock(mMutex);
      if(mAccepting)
      {
        mRequests.emplace(native, state);
        callback = mIntercepted;
        if(callback) ++mInFlight;
      }
    }
    auto request = std::make_shared<Request>(state);
    if(callback)
    {
      Invoke([&] { callback(request); });
    }
    else
    {
      request->Ignore();
    }
    // Last application wrapper release during interception passes through.
    request.reset();
    bool passedThrough;
    {
      std::lock_guard<std::mutex> lock(state->gate);
      state->intercepting = false;
      passedThrough = state->phase == State::Phase::PASSED_THROUGH;
    }
    if(passedThrough)
    {
      std::lock_guard<std::mutex> lock(mMutex);
      mRequests.erase(native);
    }
  }
  void Invalidate(void* native)
  {
    std::shared_ptr<State> state;
    {
      std::lock_guard<std::mutex> lock(mMutex);
      auto found = mRequests.find(native);
      if(found == mRequests.end()) return;
      // Close must still find this request while we wait for a native call.
      state = found->second;
    }
    bool notify;
    {
      std::lock_guard<std::mutex> lock(state->gate);
      notify = state->pending && state->phase != State::Phase::INVALIDATED;
      state->phase = State::Phase::INVALIDATED;
      state->operations = {};
    }
    Cancelled callback;
    {
      std::lock_guard<std::mutex> lock(mMutex);
      auto found = mRequests.find(native);
      if(found != mRequests.end() && found->second == state)
      {
        mRequests.erase(found);
      }
      if(notify && mAccepting)
      {
        callback = mCancelled;
        if(callback) ++mInFlight;
      }
    }
    if(callback)
    {
      const auto& info = state->metadata;
      Invoke([&] { callback(info.id, info.viewId, info.url, info.method, info.headers); });
    }
  }
  void Close()
  {
    DALI_ASSERT_ALWAYS(std::find(Current().begin(), Current().end(), this) == Current().end() && "Destroy outside callbacks of the same profile");
    std::map<void*, std::shared_ptr<State>> requests;
    Intercepted previousIntercepted;
    Cancelled previousCancelled;
    {
      std::unique_lock<std::mutex> lock(mMutex);
      mAccepting = false;
      previousIntercepted = std::move(mIntercepted);
      previousCancelled = std::move(mCancelled);
      mCondition.wait(lock, [&] { return mInFlight == 0; });
      // Native invalidation callbacks must keep finding requests until their
      // in-flight calls finish. An empty registry would let a loader release
      // its native request while a worker still uses it.
      requests = mRequests;
    }
    for(auto& entry : requests)
    {
      std::lock_guard<std::mutex> lock(entry.second->gate);
      entry.second->phase = State::Phase::INVALIDATED;
      entry.second->operations = {};
    }
    {
      std::lock_guard<std::mutex> lock(mMutex);
      for(const auto& entry : requests)
      {
        auto found = mRequests.find(entry.first);
        if(found != mRequests.end() && found->second == entry.second)
        {
          mRequests.erase(found);
        }
      }
    }
  }

private:
  template<typename Function>
  void Invoke(Function function)
  {
    struct Invocation
    {
      Bridge& owner;
      ~Invocation()
      {
        Current().pop_back();
        std::lock_guard<std::mutex> lock(owner.mMutex);
        --owner.mInFlight;
        owner.mCondition.notify_all();
      }
    } invocation{*this};
    Current().push_back(this);
    function();
  }
  static std::vector<Bridge*>& Current()
  {
    static thread_local std::vector<Bridge*> current;
    return current;
  }
  static uint64_t NextId()
  {
    static std::atomic<uint64_t> next{1};
    const auto id = next.fetch_add(1);
    DALI_ASSERT_ALWAYS(id != 0 && "Request identity exhausted");
    return id;
  }
  static std::mutex& TokensMutex()
  {
    static auto* mutex = new std::mutex; return *mutex;
  }
  static std::map<uintptr_t, std::weak_ptr<Bridge>>& Tokens()
  {
    static auto* tokens = new std::map<uintptr_t, std::weak_ptr<Bridge>>;
    return *tokens;
  }
  uintptr_t mToken{0};
  std::mutex mMutex;
  std::condition_variable mCondition;
  bool mAccepting{true};
  size_t mInFlight{0};
  Intercepted mIntercepted;
  Cancelled mCancelled;
  std::map<void*, std::shared_ptr<State>> mRequests;
};
} // namespace AsyncRequests
} // namespace Plugin
} // namespace DALI_NAMESPACE
