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

// CLASS HEADER
#include <tizen-video-player.h>
#include <tizen_core_wl.h>

// EXTERNAL INCLUDES
#include <dali/devel-api/adaptor-framework/environment-variable.h>
#include <dali/devel-api/adaptor-framework/window-devel.h>
#include <dali/devel-api/threading/mutex.h>
#include <dali/integration-api/constraint-integ.h>
#include <dali/integration-api/debug.h>
#include <glib.h>
#include <system_info.h>

#include <memory>
#include <mutex>
#include <new>

#ifdef OVER_TIZEN_VERSION_11
#include <wayland-egl-tizen.h>
#endif
// INTERNAL INCLUDES

namespace DALI_NAMESPACE
{
namespace Plugin
{
#ifdef OVER_TIZEN_VERSION_11
/**
 * @brief State shared by the player (event thread) and the EGL window pre-commit callback (render side).
 *
 * The wrapper sends requests on proxy wrappers of the video shell surface objects, so it must not be
 * used once the surface is destroyed. Every use and the destruction are serialized by the mutex, and
 * the wrapper is set to nullptr on destruction so that an already queued callback becomes a no-op.
 */
struct VideoShellSyncState
{
  std::mutex                                  mutex;
  tizen_core_wl_video_shell_surface_wrapper_h wrapper{nullptr};
};
#endif

namespace
{
const char* TIZEN_GLIB_CONTEXT_ENV = "TIZEN_GLIB_CONTEXT";

static constexpr uint32_t VIDEO_PLAYER_CONSTRAINT_TAG = Dali::ConstraintTagRanges::CORE_CONSTRAINT_TAG_MAX + 1u + (Dali::ConstraintTagRanges::INTERNAL_TAG_MAX_COUNT_PER_DERIVATION) * 4 + 123u;

static player_h ExtractPlayerHandle(const Dali::VideoPlayerPlugin::VideoSourceDescriptor& source)
{
  if(source.GetNativeSession().IsType<player_h>())
  {
    return AnyCast<player_h>(source.GetNativeSession());
  }
  if(source.GetNativeSession().IsType<void*>())
  {
    return static_cast<player_h>(AnyCast<void*>(source.GetNativeSession()));
  }
  return nullptr;
}

static void MediaPacketVideoDecodedCb(media_packet_h packet, void* user_data)
{
  TizenVideoPlayer* player = static_cast<TizenVideoPlayer*>(user_data);

  if(player == NULL)
  {
    DALI_LOG_ERROR("Decoded callback got Null pointer as user_data.\n");
    return;
  }

  player->PushPacket(packet);
  player->TriggerUiUpdate();
}

static GMainContext* GetTizenGlibContext()
{
  static GMainContext* context = nullptr;

  if(!context)
  {
    const char* env = Dali::EnvironmentVariable::GetEnvironmentVariable(TIZEN_GLIB_CONTEXT_ENV);
    if(env)
    {
      context = (GMainContext*)strtoul(env, nullptr, 10);
    }
  }

  return context;
}

static void EmitPlaybackFinishedSignal(void* user_data)
{
  TizenVideoPlayer* player = static_cast<TizenVideoPlayer*>(user_data);
  if(player)
  {
    player->OnPlaybackFinished();
  }
}

// ToDo: VD player_set_play_position() doesn't work when callback pointer is NULL.
// We should check whether this callback is needed in platform.
static void PlayerSeekCompletedCb(void* data)
{
}

int LogPlayerError(int error)
{
  int ret = 0;
  if(error != PLAYER_ERROR_NONE)
  {
    ret = error;
    switch(error)
    {
      case PLAYER_ERROR_OUT_OF_MEMORY:
      {
        DALI_LOG_ERROR("Player error: Out of memory\n");
      }
      break;
      case PLAYER_ERROR_INVALID_PARAMETER:
      {
        DALI_LOG_ERROR("Player error: Invalid parameter\n");
      }
      break;
      case PLAYER_ERROR_NO_SUCH_FILE:
      {
        DALI_LOG_ERROR("Player error: No such file\n");
      }
      break;
      case PLAYER_ERROR_INVALID_OPERATION:
      {
        DALI_LOG_ERROR("Player error: Invalid operation\n");
      }
      break;
      case PLAYER_ERROR_FILE_NO_SPACE_ON_DEVICE:
      {
        DALI_LOG_ERROR("Player error: No space on device\n");
      }
      break;
      case PLAYER_ERROR_FEATURE_NOT_SUPPORTED_ON_DEVICE:
      {
        DALI_LOG_ERROR("Player error: Not supported feature on device\n");
      }
      break;
      case PLAYER_ERROR_SEEK_FAILED:
      {
        DALI_LOG_ERROR("Player error: Seek failed\n");
      }
      break;
      case PLAYER_ERROR_INVALID_STATE:
      {
        DALI_LOG_ERROR("Player error: Invalid state\n");
      }
      break;
      case PLAYER_ERROR_NOT_SUPPORTED_FILE:
      {
        DALI_LOG_ERROR("Player error: Not supported file\n");
      }
      break;
      case PLAYER_ERROR_INVALID_URI:
      {
        DALI_LOG_ERROR("Player error: Invalid uri\n");
      }
      break;
      case PLAYER_ERROR_SOUND_POLICY:
      {
        DALI_LOG_ERROR("Player error: Sound policy\n");
      }
      break;
      case PLAYER_ERROR_CONNECTION_FAILED:
      {
        DALI_LOG_ERROR("Player error: Connection failed\n");
      }
      break;
      case PLAYER_ERROR_VIDEO_CAPTURE_FAILED:
      {
        DALI_LOG_ERROR("Player error: Video capture failed\n");
      }
      break;
      case PLAYER_ERROR_DRM_EXPIRED:
      {
        DALI_LOG_ERROR("Player error: DRM expired\n");
      }
      break;
      case PLAYER_ERROR_DRM_NO_LICENSE:
      {
        DALI_LOG_ERROR("Player error: No license\n");
      }
      break;
      case PLAYER_ERROR_DRM_FUTURE_USE:
      {
        DALI_LOG_ERROR("Player error: License for future use\n");
      }
      break;
      case PLAYER_ERROR_DRM_NOT_PERMITTED:
      {
        DALI_LOG_ERROR("Player error: Format not permitted\n");
      }
      break;
      case PLAYER_ERROR_RESOURCE_LIMIT:
      {
        DALI_LOG_ERROR("Player error: Resource limit\n");
      }
      break;
      case PLAYER_ERROR_PERMISSION_DENIED:
      {
        DALI_LOG_ERROR("Player error: Permission denied\n");
      }
      break;
      case PLAYER_ERROR_SERVICE_DISCONNECTED:
      {
        DALI_LOG_ERROR("Player error: Service disconnected\n");
      }
      break;
      case PLAYER_ERROR_BUFFER_SPACE:
      {
        DALI_LOG_ERROR("Player error: Buffer space\n");
      }
      break;
      case PLAYER_ERROR_NOT_SUPPORTED_VIDEO_CODEC:
      {
        DALI_LOG_ERROR("Player error: The target should not support the codec type\n");
      }
      break;
      default:
      {
        DALI_LOG_ERROR("Player error: Unknown error code ( %d ) \n", error);
      }
      break;
    }
  }
  return ret;
}

const char* const VIDEO_PLAYER_SIZE_NAME("videoPlayerSize");

#ifdef OVER_TIZEN_VERSION_11
struct BufferCommitData
{
  std::shared_ptr<VideoShellSyncState> syncState; ///< Keeps the shared state alive until this callback has run
  int32_t                              x;
  int32_t                              y;
  int32_t                              width;
  int32_t                              height;
};

static void eglWindowBufferPreCommit(void* data)
{
  // The callback is registered with ONCE, so this is the only user of the data: release it here.
  std::unique_ptr<BufferCommitData> bufferCommitData(static_cast<BufferCommitData*>(data));
  if(!bufferCommitData || !bufferCommitData->syncState)
  {
    DALI_LOG_ERROR("user data is nullptrs\n");
    return;
  }

  // Held for the whole wrapper use, so that the event thread cannot destroy the wrapper
  // (and then the video shell surface) in the middle of these requests.
  std::scoped_lock lock(bufferCommitData->syncState->mutex);

  tizen_core_wl_video_shell_surface_wrapper_h wrapper = bufferCommitData->syncState->wrapper;
  if(!wrapper)
  {
    // The video shell was torn down after this callback had been queued.
    // Its wayland objects are gone, so any request would be a protocol error (invalid object).
    DALI_LOG_RELEASE_INFO("eglWindowBufferPreCommit: video shell wrapper is already destroyed, skip\n");
    return;
  }

  DALI_LOG_RELEASE_INFO("eglWindowBufferPreCommit: wrapper: %p\n", wrapper);
  tizen_core_wl_video_shell_surface_wrapper_update_geometry(wrapper, bufferCommitData->x, bufferCommitData->y, bufferCommitData->width, bufferCommitData->height);
  tizen_core_wl_video_shell_surface_wrapper_commit(wrapper);
}

struct VideoShellSyncConstraint
{
public:
  VideoShellSyncConstraint(std::shared_ptr<VideoShellSyncState> syncState, Dali::Window window, int screenWidth, int screenHeight)
  {
    mWindow    = window;
    mSyncState = std::move(syncState);

    mHalfScreenWidth  = static_cast<float>(screenWidth) / 2;
    mHalfScreenHeight = static_cast<float>(screenHeight) / 2;
    DALI_LOG_RELEASE_INFO("create videoShell constraint: sync state %p\n", mSyncState.get());
  }

  void operator()(Vector3& current, const PropertyInputContainer& inputs)
  {
    // Fetched fresh every time instead of captured once at Constraint-creation time: the
    // window's EGL surface (mEglWindow) is created lazily on first render, so it is still
    // null when this constraint is set up during SceneConnection(). By the time operator()
    // runs, rendering is already underway and the EGL window is guaranteed to exist.
    wl_egl_window* eglWindowBuffer = Dali::AnyCast<wl_egl_window*>(DevelWindow::GetNativeBuffer(mWindow));
    if(!eglWindowBuffer)
    {
      DALI_LOG_ERROR("VideoShellSyncConstraint, EGL window buffer is not ready yet\n");
      return;
    }

    const Vector3& size          = inputs[0]->GetVector3();
    const Vector3& worldScale    = inputs[1]->GetVector3();
    const Vector3& worldPosition = inputs[2]->GetVector3();

    Vector3 actorSize = size * worldScale;
    Vector2 screenPosition(mHalfScreenWidth + worldPosition.x, mHalfScreenHeight + worldPosition.y);

    //1. Update VideoView area
    DisplayArea area;
    area.x      = screenPosition.x - actorSize.x / 2;
    area.y      = screenPosition.y - actorSize.y / 2;
    area.width  = actorSize.x;
    area.height = actorSize.y;

    // A removed constraint can still be applied until the update side processes the removal.
    // Do not queue a callback for a video shell that is already torn down.
    {
      std::scoped_lock lock(mSyncState->mutex);
      if(!mSyncState->wrapper)
      {
        return;
      }
    }

    // Owned by eglWindowBufferPreCommit(), which deletes it.
    BufferCommitData* bufferCommitData = new(std::nothrow) BufferCommitData();
    if(!bufferCommitData)
    {
      DALI_LOG_ERROR("Fail to allocate BufferCommitData!!");
      return;
    }

    bufferCommitData->syncState = mSyncState;
    bufferCommitData->x         = area.x;
    bufferCommitData->y         = area.y;
    bufferCommitData->width     = area.width;
    bufferCommitData->height    = area.height;

    DALI_LOG_DEBUG_INFO("Setup the eglWindow PreCommit Callback with sync state : %p, (%d,%d)(%d x %d)\n", mSyncState.get(), bufferCommitData->x, bufferCommitData->y, bufferCommitData->width, bufferCommitData->height);

    // callback option 0 : Once, 1 : continuos
    wl_egl_window_tizen_set_pre_commit_callback(eglWindowBuffer, eglWindowBufferPreCommit, bufferCommitData, ONCE);
  }

private:
  Dali::Window                         mWindow;
  std::shared_ptr<VideoShellSyncState> mSyncState;
  float                                mHalfScreenWidth;
  float                                mHalfScreenHeight;
};
#endif

// Global map to store and get constraint helper from multiple thread safely.
static std::mutex gHelperMutex;
static int32_t    gHelperId = 0;

static std::unordered_map<int32_t, IntrusivePtr<VideoConstraintHelper>> gHelperMap;

void AddConstraintHelper(int32_t helperId, IntrusivePtr<VideoConstraintHelper> helper)
{
  std::scoped_lock lock(gHelperMutex);
  DALI_LOG_DEBUG_INFO("Add helper for id[%d], helper[%p]\n", helperId, helper.Get());
  gHelperMap.insert({helperId, helper});
}

void RemoveConstraintHelper(int32_t helperId)
{
  std::scoped_lock lock(gHelperMutex);
  DALI_LOG_DEBUG_INFO("Remove helper for id[%d]\n", helperId);
  gHelperMap.erase(helperId);
}

void VideoFrameBufferUpdateConstraint(float& current, const Dali::PropertyInputContainer& inputs)
{
  IntrusivePtr<VideoConstraintHelper> mVideoHandler;
  {
    std::scoped_lock lock(gHelperMutex);

    int32_t helperId = inputs[0]->GetInteger();

    auto iter = gHelperMap.find(helperId);
    if(iter != gHelperMap.end())
    {
      mVideoHandler = iter->second;
    }
  }

  if(DALI_LIKELY(mVideoHandler))
  {
    current = mVideoHandler->UpdateInterpolationFactor();
    if(mVideoHandler->UpdateVideoFrameBuffer())
    {
      current = 0.0f;
    }
  }
}

/**
 * @brief Whether set play positoin accurately or not.
 *  If true, we set play position to the nearest frame position. but this might be considerably slow, accurately.
 *  If false, we set play position to the nearest key frame position. this might be faster but less accurate.
 * see player_set_play_position()
 */
constexpr bool ACCURATE_PLAY_POSITION_SET = true;

} // unnamed namespace

TizenVideoPlayer::TizenVideoPlayer(Dali::Actor actor, Dali::VideoSyncMode syncMode)
: VideoPlayerBase(syncMode, actor),
  mPlayer(NULL),
  mPlayerState(PLAYER_STATE_NONE),
  mBackgroundColor(Dali::Vector4(1.0f, 1.0f, 1.0f, 0.0f)),
  mTargetType(NATIVE_IMAGE),
  mStreamInfo(NULL),
  mStreamType(SOUND_STREAM_TYPE_MEDIA),
  mTcoreWlWindow(nullptr),
  mTcoreSubVideoWindow(nullptr),
  mVideoFrameBufferProgressPropertyIndex(Property::INVALID_INDEX),
  mVideoConstraintHelperId(0),
  mIsMovedHandle(false),
  mIsSceneConnected(false),
  mIsExternalPlayer(false),
#ifdef OVER_TIZEN_VERSION_11
  mTcoreVideoShellSurface(nullptr),
#endif
  mVideoShellSizePropertyIndex(Property::INVALID_INDEX)
{
}

TizenVideoPlayer::TizenVideoPlayer(Dali::VideoPlayerPlugin::VideoSourceDescriptor source, Dali::VideoSyncMode syncMode, Dali::Actor actor)
: VideoPlayerBase(syncMode, actor),
  mPlayer(nullptr),
  mPlayerState(PLAYER_STATE_NONE),
  mBackgroundColor(Dali::Vector4(1.0f, 1.0f, 1.0f, 0.0f)),
  mTargetType(NATIVE_IMAGE),
  mStreamInfo(NULL),
  mStreamType(SOUND_STREAM_TYPE_MEDIA),
  mTcoreWlWindow(nullptr),
  mTcoreSubVideoWindow(nullptr),
  mVideoFrameBufferProgressPropertyIndex(Property::INVALID_INDEX),
  mVideoConstraintHelperId(0),
  mIsMovedHandle(false),
  mIsSceneConnected(false),
  mIsExternalPlayer(true),
#ifdef OVER_TIZEN_VERSION_11
  mTcoreVideoShellSurface(nullptr),
#endif
  mVideoShellSizePropertyIndex(Property::INVALID_INDEX)
{
  mPlayer = ExtractPlayerHandle(source);
  if(!mPlayer)
  {
    DALI_LOG_ERROR("TizenVideoPlayer source initialized with invalid player handle.\n");
  }
  else
  {
    DALI_LOG_RELEASE_INFO("TizenVideoPlayer source: %p\n", mPlayer);
  }
  GetPlayerState(&mPlayerState);
}

TizenVideoPlayer::~TizenVideoPlayer()
{
  if(mSyncMode == Dali::VideoSyncMode::ENABLED)
  {
    DestroyVideoShellConstraint();
  }

  DestroyVideoConstraint();
  if(mTcoreSubVideoWindow)
  {
    tizen_core_wl_subsurface_destroy(mTcoreSubVideoWindow);
    mTcoreSubVideoWindow = nullptr;
  }

#ifdef OVER_TIZEN_VERSION_11
  // The wrapper must be destroyed before the video shell surface.
  DestroyVideoShellSurfaceWrapper();
  if(mTcoreVideoShellSurface)
  {
    tizen_core_wl_video_shell_surface_destroy(mTcoreVideoShellSurface);
    mTcoreVideoShellSurface = nullptr;
  }
#endif

  DestroyPlayer();
}

void TizenVideoPlayer::GetPlayerState(player_state_e* state) const
{
  *state = PLAYER_STATE_NONE;
  if(mPlayer != NULL && player_get_state(mPlayer, state) != PLAYER_ERROR_NONE)
  {
    DALI_LOG_ERROR("player_get_state error: Invalid parameter\n");
    *state = PLAYER_STATE_NONE;
  }
}

void TizenVideoPlayer::OnPlaybackFinished()
{
  if(mPlaybackFinishedSource || (FinishedSignal().Empty() && EventSignal().Empty()))
  {
    return;
  }

  // MMPlayer delivers completion on its main context, which can differ from the UI context.
  GMainContext* context = GetTizenGlibContext();
  if(context)
  {
    mPlaybackFinishedSource = g_idle_source_new();
    g_source_set_callback(
      mPlaybackFinishedSource,
      [](gpointer userData) -> gboolean
    {
      auto*    player                 = static_cast<TizenVideoPlayer*>(userData);
      GSource* source                 = player->mPlaybackFinishedSource;
      player->mPlaybackFinishedSource = nullptr;
      g_source_unref(source);
      player->TriggerUiUpdate();
      player->EmitFinishedSignal();
      player->Stop();
      return G_SOURCE_REMOVE;
    },
      this,
      nullptr);
    g_source_attach(mPlaybackFinishedSource, context);
  }
  else
  {
    TriggerUiUpdate();
    EmitFinishedSignal();
    Stop();
  }
}

bool TizenVideoPlayer::UnregisterPlayerCallbacks()
{
  if(mVideoFrameCallbackRegistered)
  {
    player_state_e state;
    GetPlayerState(&state);
    if(state != PLAYER_STATE_READY && state != PLAYER_STATE_IDLE)
    {
      DALI_LOG_ERROR("Stop the player and wait for READY before releasing its NativeImage view (state=%d).\n", state);
      return false;
    }
    int error = player_unset_media_packet_video_frame_decoded_cb(mPlayer);
    if(LogPlayerError(error))
    {
      DALI_LOG_ERROR("UnregisterPlayerCallbacks, decoded callback could not be unregistered\n");
      return false;
    }
    mVideoFrameCallbackRegistered = false;
  }

  if(mCompletedCallbackRegistered)
  {
    int error = player_unset_completed_cb(mPlayer);
    if(LogPlayerError(error))
    {
      DALI_LOG_ERROR("UnregisterPlayerCallbacks, completed callback could not be unregistered\n");
      return false;
    }
    mCompletedCallbackRegistered = false;
  }

  if(mPlaybackFinishedSource)
  {
    g_source_destroy(mPlaybackFinishedSource);
    g_source_unref(mPlaybackFinishedSource);
    mPlaybackFinishedSource = nullptr;
  }
  mEventCallback.reset();
  return true;
}

void TizenVideoPlayer::SetRenderingTarget(Any target)
{
  DestroyPlayer();
  if(mVideoFrameCallbackRegistered || mCompletedCallbackRegistered)
  {
    return;
  }

  mNativeImagePtr = NULL;

  if(target.IsType<Dali::NativeImagePtr>())
  {
    if(mSyncMode == Dali::VideoSyncMode::ENABLED)
    {
      DestroyVideoShellConstraint();
    }
    mTargetType = TizenVideoPlayer::NATIVE_IMAGE;

    Dali::NativeImagePtr nativeImagePtr = AnyCast<Dali::NativeImagePtr>(target);

    DALI_LOG_RELEASE_INFO("target is not underlay mode\n");
    InitializeTextureStreamMode(nativeImagePtr);
  }
  else if(target.IsType<tizen_core_wl_window_h>())
  {
    mTargetType = TizenVideoPlayer::WINDOW_SURFACE;

    if(mSyncMode == Dali::VideoSyncMode::ENABLED)
    {
      InitializeVideoShell(Dali::AnyCast<tizen_core_wl_window_h>(target));
    }

    DALI_LOG_RELEASE_INFO("target is underlay mode\n");
    InitializeUnderlayMode(Dali::AnyCast<tizen_core_wl_window_h>(target));
  }
  else
  {
    DALI_LOG_ERROR("SetRenderingTarget, Video rendering target is unknown\n");
  }
}

void TizenVideoPlayer::InitializeTextureStreamMode(Dali::NativeImagePtr nativeImagePtr)
{
  int error;
  int ret = 0;

  mNativeImagePtr = nativeImagePtr;

  if(mPlayerState == PLAYER_STATE_NONE)
  {
    if(!mIsExternalPlayer)
    {
      error = player_create(&mPlayer);
      ret   = LogPlayerError(error);
      if(ret)
      {
        DALI_LOG_ERROR("InitializeTextureStreamMode, player_create() is failed\n");
      }
    }
  }

  GetPlayerState(&mPlayerState);

  if(mPlayerState == PLAYER_STATE_IDLE)
  {
    error                        = player_set_completed_cb(mPlayer, EmitPlaybackFinishedSignal, this);
    mCompletedCallbackRegistered = (error == PLAYER_ERROR_NONE);
    ret                          = LogPlayerError(error);
    if(ret)
    {
      DALI_LOG_ERROR("InitializeTextureStreamMode, player_set_completed_cb() is failed\n");
    }

    error                         = player_set_media_packet_video_frame_decoded_cb(mPlayer, MediaPacketVideoDecodedCb, this);
    mVideoFrameCallbackRegistered = (error == PLAYER_ERROR_NONE);
    ret                           = LogPlayerError(error);
    if(ret)
    {
      DALI_LOG_ERROR("InitializeTextureStreamMode, player_set_media_packet_video_frame_decoded_cb() is failed\n");
    }

    error = sound_manager_create_stream_information(mStreamType, NULL, NULL, &mStreamInfo);
    ret   = LogPlayerError(error);
    if(ret)
    {
      DALI_LOG_ERROR("InitializeTextureStreamMode, sound_manager_create_stream_information() is failed\n");
    }

    error = player_set_sound_stream_info(mPlayer, mStreamInfo);
    ret   = LogPlayerError(error);
    if(ret)
    {
      DALI_LOG_ERROR("InitializeTextureStreamMode, player_set_sound_stream_info() is failed\n");
    }

    error = player_set_display_mode(mPlayer, PLAYER_DISPLAY_MODE_FULL_SCREEN);
    ret   = LogPlayerError(error);
    if(ret)
    {
      DALI_LOG_ERROR("InitializeTextureStreamMode, player_set_display_mode() is failed\n");
    }

    error = player_set_display(mPlayer, PLAYER_DISPLAY_TYPE_NONE, NULL);
    ret   = LogPlayerError(error);
    if(ret)
    {
      DALI_LOG_ERROR("InitializeTextureStreamMode, player_set_display() is failed\n");
    }

    if(mCodecType != Dali::VideoPlayerPlugin::CodecType::DEFAULT)
    {
      player_codec_type_e type = (mCodecType == Dali::VideoPlayerPlugin::CodecType::HW) ? PLAYER_CODEC_TYPE_HW : PLAYER_CODEC_TYPE_SW;
      error                    = player_set_video_codec_type(mPlayer, type);
      ret                      = LogPlayerError(error);
      if(ret)
      {
        DALI_LOG_ERROR("InitializeTextureStreamMode, player_set_video_codec_type() is failed\n");
      }
    }
    error = player_set_display_visible(mPlayer, true);
    ret   = LogPlayerError(error);
    if(ret)
    {
      DALI_LOG_ERROR("InitializeTextureStreamMode, player_set_display_visible() is failed\n");
    }

    InitializeUiUpdateCallback();
  }
}

void TizenVideoPlayer::InitializeVideoShell(tizen_core_wl_window_h tcoreWlWindow)
{
#ifdef OVER_TIZEN_VERSION_11
  if(mTcoreWlWindow != tcoreWlWindow)
  {
    mTcoreWlWindow = tcoreWlWindow;
    // check previous video subsurface and destroy
    if(mTcoreVideoShellSurface)
    {
      // The wrapper must be destroyed before the video shell surface.
      DestroyVideoShellSurfaceWrapper();
      tizen_core_wl_video_shell_surface_destroy(mTcoreVideoShellSurface);
      mTcoreVideoShellSurface = nullptr;
    }

    // Create tcore video shell surface
    tizen_core_wl_video_shell_surface_create(mTcoreWlWindow, &mTcoreVideoShellSurface);
    if(!mTcoreVideoShellSurface)
    {
      DALI_LOG_ERROR("InitializeVideoShell, tizen_core_wl_video_shell_surface_create() is failed\n");
      return;
    }

    tizen_core_wl_video_shell_surface_place_below(mTcoreVideoShellSurface, nullptr);
    tizen_core_wl_video_shell_surface_map(mTcoreVideoShellSurface);

    const char* videoShellHandle = nullptr;
    tizen_core_wl_video_shell_surface_get_handle(mTcoreVideoShellSurface, &videoShellHandle);

    DALI_LOG_RELEASE_INFO("VideoShell(%p) handle: %s\n", mTcoreVideoShellSurface, videoShellHandle);
  }
#else
  DALI_LOG_ERROR("InitializeVideoShell, tcore video shell NOT SUPPORT THIS TIZEN VERSION!\n");
#endif
}

/////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void TizenVideoPlayer::SetTcoreDisplayForUnderlay()
{
#ifdef OVER_TIZEN_VERSION_11
  if(mSyncMode == Dali::VideoSyncMode::ENABLED && mTcoreVideoShellSurface)
  {
    const char* videoShellHandle = nullptr;
    tizen_core_wl_video_shell_surface_get_handle(mTcoreVideoShellSurface, &videoShellHandle);
    if(videoShellHandle)
    {
      int error = player_set_display(mPlayer, PLAYER_DISPLAY_TYPE_OVERLAY_SYNC_UI2, const_cast<void*>(static_cast<const void*>(videoShellHandle)));
      int ret   = LogPlayerError(error);
      if(ret)
      {
        DALI_LOG_ERROR("SetTcoreDisplayForUnderlay, player_set_display(OVERLAY_SYNC_UI2) is failed\n");
      }
      return;
    }
    DALI_LOG_ERROR("SetTcoreDisplayForUnderlay, video shell handle is not available, falling back to plain overlay\n");
  }
#endif

  int error = player_set_display(mPlayer, PLAYER_DISPLAY_TYPE_OVERLAY2, static_cast<void*>(mTcoreWlWindow));
  int ret   = LogPlayerError(error);
  if(ret)
  {
    DALI_LOG_ERROR("SetTcoreDisplayForUnderlay, player_set_display(OVERLAY2) is failed\n");
  }
}

void TizenVideoPlayer::InitializeUnderlayMode(tizen_core_wl_window_h tcoreWlWindow)
{
  int error;
  int ret = 0;

  mTcoreWlWindow = tcoreWlWindow;

  GetPlayerState(&mPlayerState);

  DALI_LOG_RELEASE_INFO("InitializeUnderlayMode mPlayerState : %d", mPlayerState);
  if(mIsExternalPlayer)
  {
    // ------ MMPlayer external player branch ------
    if(mPlayerState != PLAYER_STATE_IDLE)
    {
      DALI_LOG_ERROR("External player must be IDLE to bind display (state=%d). Attach the view before player_prepare().\n", mPlayerState);
      return;
    }

    if(!mTcoreWlWindow)
    {
      DALI_LOG_ERROR("InitializeUnderlayMode, failed to get window handle\n");
      return;
    }
    tizen_core_wl_window_set_alpha(mTcoreWlWindow, false);

    error = player_set_display_mode(mPlayer, PLAYER_DISPLAY_MODE_DST_ROI);
    ret   = LogPlayerError(error);
    if(ret)
    {
      DALI_LOG_ERROR("InitializeUnderlayMode, player_set_display_mode() is failed\n");
    }

    error = player_set_display_roi_area(mPlayer, 0, 0, 1, 1);
    ret   = LogPlayerError(error);
    if(ret)
    {
      DALI_LOG_ERROR("InitializeUnderlayMode, player_set_display_roi_area() is failed\n");
    }

    SetTcoreDisplayForUnderlay();

    error = player_set_display_visible(mPlayer, true);
    ret   = LogPlayerError(error);
    if(ret)
    {
      DALI_LOG_ERROR("InitializeUnderlayMode, player_set_display_visible() is failed\n");
    }
    return;
  }

  if(mPlayerState == PLAYER_STATE_NONE)
  {
    error = player_create(&mPlayer);
    ret   = LogPlayerError(error);
    if(ret)
    {
      DALI_LOG_ERROR("InitializeUnderlayMode, player_create() is failed\n");
    }
  }

  GetPlayerState(&mPlayerState);
  if(mPlayerState == PLAYER_STATE_IDLE)
  {
    error                        = player_set_completed_cb(mPlayer, EmitPlaybackFinishedSignal, this);
    mCompletedCallbackRegistered = (error == PLAYER_ERROR_NONE);
    ret                          = LogPlayerError(error);
    if(ret)
    {
      DALI_LOG_ERROR("InitializeUnderlayMode, player_set_completed_cb() is failed\n");
    }

    error = sound_manager_create_stream_information(mStreamType, NULL, NULL, &mStreamInfo);
    ret   = LogPlayerError(error);
    if(ret)
    {
      DALI_LOG_ERROR("InitializeUnderlayMode, sound_manager_create_stream_information() is failed\n");
    }

    error = player_set_sound_stream_info(mPlayer, mStreamInfo);
    ret   = LogPlayerError(error);
    if(ret)
    {
      DALI_LOG_ERROR("InitializeUnderlayMode, player_set_sound_stream_info() is failed\n");
    }

    if(mCodecType != Dali::VideoPlayerPlugin::CodecType::DEFAULT)
    {
      player_codec_type_e type = (mCodecType == Dali::VideoPlayerPlugin::CodecType::HW) ? PLAYER_CODEC_TYPE_HW : PLAYER_CODEC_TYPE_SW;
      error                    = player_set_video_codec_type(mPlayer, type);
      ret                      = LogPlayerError(error);
      if(ret)
      {
        DALI_LOG_ERROR("InitializeUnderlayMode, player_set_video_codec_type() is failed\n");
      }
    }

    if(!mTcoreWlWindow)
    {
      DALI_LOG_ERROR("InitializeUnderlayMode, failed to get window handle\n");
      return;
    }
    tizen_core_wl_window_set_alpha(mTcoreWlWindow, false);

    error = player_set_display_mode(mPlayer, PLAYER_DISPLAY_MODE_DST_ROI);
    ret   = LogPlayerError(error);
    if(ret)
    {
      DALI_LOG_ERROR("InitializeUnderlayMode, player_set_display_mode() is failed\n");
    }

    error = player_set_display_roi_area(mPlayer, 0, 0, 1, 1);
    ret   = LogPlayerError(error);
    if(ret)
    {
      DALI_LOG_ERROR("InitializeUnderlayMode, player_set_display_roi_area() is failed\n");
    }

    SetTcoreDisplayForUnderlay();

    error = player_set_display_visible(mPlayer, true);
    ret   = LogPlayerError(error);
    if(ret)
    {
      DALI_LOG_ERROR("InitializeUnderlayMode, player_set_display_visible() is failed\n");
    }
  }
}

void TizenVideoPlayer::DestroyMediaPacket(void* packet)
{
  if(packet != NULL)
  {
    int error = media_packet_destroy(static_cast<media_packet_h>(packet));
    if(error != MEDIA_PACKET_ERROR_NONE)
    {
      DALI_LOG_ERROR("Media packet destroy error: %d\n", error);
    }
  }
}

Any TizenVideoPlayer::GetSurfaceFromPacket(void* packet)
{
  if(!packet) return Any();

  tbm_surface_h tbmSurface = NULL;
  int           error      = media_packet_get_tbm_surface(static_cast<media_packet_h>(packet), &tbmSurface);
  if(error != MEDIA_PACKET_ERROR_NONE)
  {
    DALI_LOG_ERROR("media_packet_get_tbm_surface error: %d\n", error);
    return Any();
  }

  return Any(tbmSurface);
}

void TizenVideoPlayer::DestroyPlayer()
{
  DALI_LOG_RELEASE_INFO("TizenVideoPlayer DestroyPlayer\n");

  // A transferred handle may already have been destroyed by its new owner.
  if(mPlayer && !mIsMovedHandle)
  {
    GetPlayerState(&mPlayerState);
    if(!mIsExternalPlayer &&
       (mPlayerState == PLAYER_STATE_PLAYING || mPlayerState == PLAYER_STATE_PAUSED))
    {
      DoStop();
      GetPlayerState(&mPlayerState);
    }

    if(!UnregisterPlayerCallbacks())
    {
      return;
    }
    // MMPlayer requires every decoded packet to be returned before unprepare.
    ClearPackets();

    if(!mIsExternalPlayer)
    {
      if(mPlayerState != PLAYER_STATE_NONE && mPlayerState != PLAYER_STATE_IDLE)
      {
        int error = player_unprepare(mPlayer);
        if(LogPlayerError(error))
        {
          DALI_LOG_ERROR("DestroyPlayer, player_unprepare() is failed\n");
        }
      }
      int error = player_destroy(mPlayer);
      if(LogPlayerError(error))
      {
        DALI_LOG_ERROR("DestroyPlayer, player_destroy() is failed\n");
      }
      mPlayer = nullptr;
    }
  }
  else
  {
    if(mPlaybackFinishedSource)
    {
      g_source_destroy(mPlaybackFinishedSource);
      g_source_unref(mPlaybackFinishedSource);
      mPlaybackFinishedSource = nullptr;
    }
    mEventCallback.reset();
    ClearPackets();
  }

  if(mStreamInfo != nullptr)
  {
    int error = sound_manager_destroy_stream_information(mStreamInfo);
    if(LogPlayerError(error))
    {
      DALI_LOG_ERROR("DestroyPlayer, sound_manager_destroy_stream_information() is failed\n");
    }
  }
  mPlayerState = PLAYER_STATE_NONE;
  mStreamInfo  = nullptr;
}

void TizenVideoPlayer::DoSetCodecType(Dali::VideoPlayerPlugin::CodecType type)
{
  int error;
  int ret = 0;

  if(mPlayerState != PLAYER_STATE_NONE)
  {
    GetPlayerState(&mPlayerState);

    if(mPlayerState == PLAYER_STATE_IDLE &&
       mCodecType != Dali::VideoPlayerPlugin::CodecType::DEFAULT)
    {
      player_codec_type_e codecType = (mCodecType == Dali::VideoPlayerPlugin::CodecType::HW) ? PLAYER_CODEC_TYPE_HW : PLAYER_CODEC_TYPE_SW;
      error                         = player_set_video_codec_type(mPlayer, codecType);
      ret                           = LogPlayerError(error);
      if(ret)
      {
        DALI_LOG_ERROR("SetCodecType, player_set_video_codec_type() is failed\n");
      }
    }
  }
}

Dali::VideoPlayerPlugin::CodecType TizenVideoPlayer::GetCodecType() const
{
  Dali::VideoPlayerPlugin::CodecType type = VideoPlayerBase::GetCodecType();
  int                                ret  = 0;

  if(mPlayerState != PLAYER_STATE_NONE)
  {
    player_codec_type_e codecType = PLAYER_CODEC_TYPE_HW;
    int                 error     = player_get_video_codec_type(mPlayer, &codecType);
    if(error != PLAYER_ERROR_NONE)
    {
      ret = LogPlayerError(error);
      if(ret)
      {
        DALI_LOG_ERROR("GetCodecType, player_get_video_codec_type() is failed\n");
      }
      return type;
    }

    switch(codecType)
    {
      case PLAYER_CODEC_TYPE_HW:
      {
        type = Dali::VideoPlayerPlugin::CodecType::HW;
        break;
      }
      case PLAYER_CODEC_TYPE_SW:
      {
        type = Dali::VideoPlayerPlugin::CodecType::SW;
        break;
      }
      default:
      {
        type = Dali::VideoPlayerPlugin::CodecType::DEFAULT;
        break;
      }
    }
  }

  return type;
}

void TizenVideoPlayer::DoSetDisplayMode(Dali::VideoPlayerPlugin::DisplayMode::Type mode)
{
  if(mPlayer != NULL)
  {
    int error = player_set_display_mode(mPlayer, static_cast<player_display_mode_e>(mode));
    int ret   = LogPlayerError(error);
    if(ret)
    {
      DALI_LOG_ERROR("SetDisplayMode, player_set_display_mode() is failed\n");
    }
  }
}

Dali::VideoPlayerPlugin::DisplayMode::Type TizenVideoPlayer::GetDisplayMode() const
{
  if(mPlayer != NULL)
  {
    player_display_mode_e mode;
    int                   error = player_get_display_mode(mPlayer, &mode);
    if(error == PLAYER_ERROR_NONE)
    {
      return static_cast<Dali::VideoPlayerPlugin::DisplayMode::Type>(mode);
    }
  }

  return VideoPlayerBase::GetDisplayMode();
}

void TizenVideoPlayer::StartSynchronization()
{
  DALI_LOG_RELEASE_INFO("sync VideoPlayer\n");
  //ecore_wl2_subsurface_sync_set(mTcoreSubVideoWindow, EINA_TRUE);
}

void TizenVideoPlayer::FinishSynchronization()
{
  // Finish
  DALI_LOG_RELEASE_INFO("desync VideoPlayer\n");
  //ecore_wl2_subsurface_sync_set(mTcoreSubVideoWindow, EINA_FALSE);
}

void TizenVideoPlayer::CreateVideoShellConstraint()
{
#ifdef OVER_TIZEN_VERSION_11
  DALI_LOG_RELEASE_INFO("Create Video Shell Constraint\n");
  if(mVideoShellSizePropertyIndex == Property::INVALID_INDEX)
  {
    if(mVideoShellSizePropertyConstraint)
    {
      mVideoShellSizePropertyConstraint.Remove();
    }

    Actor syncActor = mSyncActor.GetHandle();
    if(syncActor)
    {
      mVideoShellSizePropertyIndex = syncActor.RegisterProperty(VIDEO_PLAYER_SIZE_NAME, Vector3::ZERO);

      int                     width, height;
      tizen_core_wl_display_h wl2_display = nullptr;
      if(!mTcoreWlWindow || tizen_core_wl_window_get_display(mTcoreWlWindow, &wl2_display) != TIZEN_CORE_WL_ERROR_NONE || !wl2_display)
      {
        DALI_LOG_ERROR("CreateVideoShellConstraint, failed to get display from window\n");
        return;
      }
      tizen_core_wl_screen_h screen = nullptr;
      tizen_core_wl_display_get_preferred_screen(wl2_display, &screen);
      int screenX = 0;
      int screenY = 0;
      tizen_core_wl_screen_get_geometry(screen, &screenX, &screenY, &width, &height);

      Window window = Window::Get(syncActor);

      // Release the previous wrapper, if any, before creating a new one.
      DestroyVideoShellSurfaceWrapper();

      tizen_core_wl_video_shell_surface_wrapper_h tcoreVideoShellSurfaceWrapper = nullptr;
      tizen_core_wl_video_shell_surface_wrapper_create(mTcoreVideoShellSurface, &tcoreVideoShellSurfaceWrapper);
      if(!tcoreVideoShellSurfaceWrapper)
      {
        // The constraint is still created; it does nothing while the wrapper is nullptr.
        DALI_LOG_ERROR("CreateVideoShellConstraint, tizen_core_wl_video_shell_surface_wrapper_create() is failed\n");
      }

      mVideoShellSyncState          = std::make_shared<VideoShellSyncState>();
      mVideoShellSyncState->wrapper = tcoreVideoShellSurfaceWrapper;

      const char* videoShellHandle = nullptr;
      tizen_core_wl_video_shell_surface_get_handle(mTcoreVideoShellSurface, &videoShellHandle);
      DALI_LOG_RELEASE_INFO("VideoShell(%p) handle: %s\n", mTcoreVideoShellSurface, videoShellHandle);

      mVideoShellSizePropertyConstraint = Constraint::New<Vector3>(syncActor,
                                                                   mVideoShellSizePropertyIndex,
                                                                   VideoShellSyncConstraint(mVideoShellSyncState, window, width, height));

      mVideoShellSizePropertyConstraint.AddSource(LocalSource(Actor::Property::SIZE));
      mVideoShellSizePropertyConstraint.AddSource(LocalSource(Actor::Property::WORLD_SCALE));
      mVideoShellSizePropertyConstraint.AddSource(LocalSource(Actor::Property::WORLD_POSITION));
    }
  }
#else
  DALI_LOG_ERROR("Video Shell Constraint NOT SUPPORT THIS TIZEN VERSION!\n");
#endif
}

void TizenVideoPlayer::DestroyVideoShellConstraint()
{
#ifdef OVER_TIZEN_VERSION_11
  DALI_LOG_RELEASE_INFO("Destroy VideoShell Constraint: %d\n", mVideoShellSizePropertyIndex);
  if(mVideoShellSizePropertyIndex != Property::INVALID_INDEX)
  {
    mVideoShellSizePropertyConstraint.Remove();
    mVideoShellSizePropertyIndex = Property::INVALID_INDEX;
  }
  // A pre-commit callback may already be queued on an EGL window buffer and cannot be cancelled.
  // Invalidating the wrapper here turns it into a no-op before the video shell surface goes away.
  DestroyVideoShellSurfaceWrapper();
#else
  DALI_LOG_ERROR("Video Shell Constraint NOT SUPPORT THIS TIZEN VERSION!\n");
#endif
}

void TizenVideoPlayer::DestroyVideoShellSurfaceWrapper()
{
#ifdef OVER_TIZEN_VERSION_11
  if(mVideoShellSyncState)
  {
    {
      // Waits for a pre-commit callback that is using the wrapper right now.
      std::scoped_lock lock(mVideoShellSyncState->mutex);
      if(mVideoShellSyncState->wrapper)
      {
        DALI_LOG_RELEASE_INFO("Destroy VideoShell surface wrapper: %p\n", mVideoShellSyncState->wrapper);
        tizen_core_wl_video_shell_surface_wrapper_destroy(mVideoShellSyncState->wrapper);
        mVideoShellSyncState->wrapper = nullptr;
      }
    }
    // Queued callbacks and the constraint functor keep their own references.
    mVideoShellSyncState.reset();
  }
#endif
}

void TizenVideoPlayer::RaiseAbove(Any videoSurface)
{
  // TODO: SR Video shell's designed is completed,
  // it will be re-designed and implemented.
  // Until it is completed, the below code will be commented.

  //  tizen_core_wl_subsurface_h  surface = AnyCast<tizen_core_wl_subsurface_h >(videoSurface);
  //  ecore_wl2_subsurface_place_surface_above(mTcoreSubVideoWindow, surface);
}

void TizenVideoPlayer::LowerBelow(Any videoSurface)
{
  // TODO: SR Video shell's designed is completed,
  // it will be re-designed and implemented.
  // Until it is completed, the below code will be commented.

  //  tizen_core_wl_subsurface_h  surface = AnyCast<tizen_core_wl_subsurface_h >(videoSurface);
  //  ecore_wl2_subsurface_place_surface_below(mTcoreSubVideoWindow, surface);
}

void TizenVideoPlayer::RaiseToTop()
{
  // TODO: SR Video shell's designed is completed,
  // it will be re-designed and implemented.
  // Until it is completed, the below code will be commented.

  //  ecore_wl2_subsurface_place_surface_above(mTcoreSubVideoWindow, NULL);
}

void TizenVideoPlayer::LowerToBottom()
{
  // TODO: SR Video shell's designed is completed,
  // it will be re-designed and implemented.
  // Until it is completed, the below code will be commented.

  //  ecore_wl2_subsurface_place_surface_below(mTcoreSubVideoWindow, NULL);
}

Any TizenVideoPlayer::GetVideoPlayerSurface()
{
  return mTcoreSubVideoWindow;
}

void TizenVideoPlayer::SceneConnection()
{
  DALI_LOG_RELEASE_INFO("Scene is connected\n");

  if(mSyncMode == Dali::VideoSyncMode::ENABLED && mVideoShellSizePropertyIndex == Property::INVALID_INDEX)
  {
    CreateVideoShellConstraint();
    if(mVideoShellSizePropertyConstraint)
    {
      DALI_LOG_RELEASE_INFO("mVideoShellSizePropertyConstraint(%d).ApplyPost()\n", mVideoShellSizePropertyIndex);
      mVideoShellSizePropertyConstraint.ApplyPost();
    }
    else
    {
      DALI_LOG_ERROR("mVideoShellSizePropertyConstraint() creation failed!\n");
    }
  }

  if(mVideoFrameBufferProgressPropertyConstraint)
  {
    player_state_e playerState;
    GetPlayerState(&playerState);
    if(playerState == PLAYER_STATE_PLAYING)
    {
      mVideoFrameBufferProgressPropertyConstraint.SetApplyRate(Dali::Constraint::ApplyRate::APPLY_ALWAYS);
    }
    else
    {
      mVideoFrameBufferProgressPropertyConstraint.SetApplyRate(Dali::Constraint::ApplyRate::APPLY_ONCE);
    }
  }
  mIsSceneConnected = true;
}

void TizenVideoPlayer::SceneDisconnection()
{
  DALI_LOG_RELEASE_INFO("Scene is disconnected\n");

  if(mSyncMode == Dali::VideoSyncMode::ENABLED && mVideoShellSizePropertyIndex != Property::INVALID_INDEX)
  {
    DALI_LOG_RELEASE_INFO("mVideoShellSizePropertyConstraint(%d).Remove()\n", mVideoShellSizePropertyIndex);
    DestroyVideoShellConstraint();
  }

  if(mVideoFrameBufferProgressPropertyConstraint)
  {
    mVideoFrameBufferProgressPropertyConstraint.SetApplyRate(Dali::Constraint::ApplyRate::APPLY_ONCE);
  }
  mIsSceneConnected = false;
}

void TizenVideoPlayer::SetAutoRotationEnabled(bool enable)
{
  if(!mNativeImagePtr)
  {
    DALI_LOG_ERROR("SetAutoRotationEnabled is only for native image rendering target.\n");
    return;
  }

  DALI_LOG_RELEASE_INFO("SetAutoRotationEnabled not yet supported.\n");
}

bool TizenVideoPlayer::IsAutoRotationEnabled() const
{
  if(!mNativeImagePtr)
  {
    DALI_LOG_ERROR("IsAutoRotationEnabled is only for native image rendering target.\n");
    return false;
  }

  DALI_LOG_RELEASE_INFO("IsAutoRotationEnabled not yet supported.\n");
  return false;
}

void TizenVideoPlayer::SetLetterBoxEnabled(bool enable)
{
  if(!mNativeImagePtr)
  {
    DALI_LOG_ERROR("SetLetterBoxEnabled is only for native image rendering target.\n");
    return;
  }

  DALI_LOG_RELEASE_INFO("SetLetterBoxEnabled not yet supported.\n");
}

bool TizenVideoPlayer::IsLetterBoxEnabled() const
{
  if(!mNativeImagePtr)
  {
    DALI_LOG_ERROR("IsLetterBoxEnabled is only for native image rendering target.\n");
    return false;
  }

  DALI_LOG_RELEASE_INFO("IsLetterBoxEnabled not yet supported.\n");
  return false;
}

void TizenVideoPlayer::SetFrameInterpolationInterval(float intervalSeconds)
{
  mInterpolationInterval = intervalSeconds;
  if(mVideoConstraintHelper)
  {
    mVideoConstraintHelper->SetFrameInterpolationInterval(mInterpolationInterval);
  }
}

void TizenVideoPlayer::EnableOffscreenFrameRendering(bool useOffScreenFrame, Dali::NativeImagePtr previousFrameBufferNativeImagePtr, Dali::NativeImagePtr currentFrameBufferNativeImagePtr)
{
  Actor syncActor = mSyncActor.GetHandle();
  if(syncActor)
  {
    if(previousFrameBufferNativeImagePtr == nullptr || currentFrameBufferNativeImagePtr == nullptr)
    {
      mVideoFrameBufferProgressPropertyConstraint.Remove();
      DestroyVideoConstraint();
      return;
    }

    if(mVideoConstraintHelper)
    {
      DestroyVideoConstraint();
    }

    mVideoConstraintHelper = VideoConstraintHelper::New();
    mVideoConstraintHelper->SetVideoFrameBufferNativeImage(previousFrameBufferNativeImagePtr, currentFrameBufferNativeImagePtr);
    mVideoConstraintHelper->SetFrameInterpolationInterval(mInterpolationInterval);

    mVideoConstraintHelperId = gHelperId++;
    AddConstraintHelper(mVideoConstraintHelperId, mVideoConstraintHelper);
    auto idIndex = syncActor.RegisterProperty("helperId", Property::Value(mVideoConstraintHelperId));

    mVideoFrameBufferProgressPropertyIndex      = syncActor.RegisterProperty("uInterpolationFactor", 0.0f);
    mVideoFrameBufferProgressPropertyConstraint = Constraint::New<float>(syncActor, mVideoFrameBufferProgressPropertyIndex, VideoFrameBufferUpdateConstraint);
    mVideoFrameBufferProgressPropertyConstraint.AddSource(LocalSource(idIndex));
    Dali::Integration::ConstraintSetInternalTag(mVideoFrameBufferProgressPropertyConstraint, VIDEO_PLAYER_CONSTRAINT_TAG);

    player_state_e playerState;
    GetPlayerState(&playerState);
    if(playerState == PLAYER_STATE_PLAYING)
    {
      mVideoFrameBufferProgressPropertyConstraint.SetApplyRate(Dali::Constraint::ApplyRate::APPLY_ALWAYS);
    }
    else
    {
      mVideoFrameBufferProgressPropertyConstraint.SetApplyRate(Dali::Constraint::ApplyRate::APPLY_ONCE);
    }
    mVideoFrameBufferProgressPropertyConstraint.Apply();
  }
}

void TizenVideoPlayer::DestroyVideoConstraint()
{
  if(mVideoConstraintHelper)
  {
    RemoveConstraintHelper(mVideoConstraintHelperId);
    mVideoConstraintHelper.Reset();
  }
}

void TizenVideoPlayer::SetVideoFrameBuffer(Dali::NativeImagePtr source)
{
  auto nativeSource = source->GetNativeImage();
  if(nativeSource.IsType<tbm_surface_h>())
  {
    auto tbmSource = AnyCast<tbm_surface_h>(nativeSource);
    mVideoConstraintHelper->SetVideoFrameBuffer(tbmSource);
  }
}

// Template Method Pattern: Primitive operations implementation

bool TizenVideoPlayer::IsPlayerReady()
{
  if(!mPlayer) return false;

  player_state_e playerState;
  if(player_get_state(mPlayer, &playerState) == PLAYER_ERROR_NONE)
  {
    return playerState != PLAYER_STATE_NONE;
  }
  return false;
}

void TizenVideoPlayer::DoInitializePlayer()
{
  int error;
  int ret = 0;

  if(!mIsExternalPlayer)
  {
    error = player_create(&mPlayer);
    ret   = LogPlayerError(error);
    if(ret)
    {
      DALI_LOG_ERROR("DoInitializePlayer, player_create() is failed\n");
    }
  }
}

void TizenVideoPlayer::DoPlay()
{
  GetPlayerState(&mPlayerState);
  DALI_LOG_RELEASE_INFO("DoPlay current state : %d ", mPlayerState);
  if(mPlayerState == PLAYER_STATE_READY || mPlayerState == PLAYER_STATE_PAUSED)
  {
    int error = player_start(mPlayer);
    int ret   = LogPlayerError(error);
    if(ret)
    {
      DALI_LOG_ERROR("DoPlay, player_start() is failed\n");
    }
  }
}

void TizenVideoPlayer::DoPause()
{
  GetPlayerState(&mPlayerState);
  DALI_LOG_RELEASE_INFO("DoPause current state : %d ", mPlayerState);
  if(mPlayerState == PLAYER_STATE_PLAYING)
  {
    int error = player_pause(mPlayer);
    int ret   = LogPlayerError(error);
    if(ret)
    {
      DALI_LOG_ERROR("DoPause, player_pause() is failed\n");
    }

    if(mNativeImagePtr)
    {
      ClearPackets();
    }
  }
}

void TizenVideoPlayer::DoStop()
{
  GetPlayerState(&mPlayerState);
  DALI_LOG_RELEASE_INFO("DoStop current state : %d ", mPlayerState);
  if(mPlayerState == PLAYER_STATE_PLAYING || mPlayerState == PLAYER_STATE_PAUSED)
  {
    int error = player_stop(mPlayer);
    int ret   = LogPlayerError(error);
    if(ret)
    {
      DALI_LOG_ERROR("DoStop, player_stop() is failed\n");
    }

    if(mNativeImagePtr)
    {
      ClearPackets();
    }
  }
}

void TizenVideoPlayer::DoSetMute(bool mute)
{
  GetPlayerState(&mPlayerState);
  DALI_LOG_RELEASE_INFO("DoSetMute current state : %d ", mPlayerState);
  if(mPlayerState == PLAYER_STATE_IDLE ||
     mPlayerState == PLAYER_STATE_READY ||
     mPlayerState == PLAYER_STATE_PLAYING ||
     mPlayerState == PLAYER_STATE_PAUSED)
  {
    int error = player_set_mute(mPlayer, mute);
    int ret   = LogPlayerError(error);
    if(ret)
    {
      DALI_LOG_ERROR("DoSetMute, player_set_mute() is failed\n");
    }
  }
}

void TizenVideoPlayer::DoSetVolume(float left, float right)
{
  GetPlayerState(&mPlayerState);
  DALI_LOG_RELEASE_INFO("DoSetVolume current state : %d ", mPlayerState);
  if(mPlayerState != PLAYER_STATE_NONE)
  {
    int error = player_set_volume(mPlayer, left, right);
    int ret   = LogPlayerError(error);
    if(ret)
    {
      DALI_LOG_ERROR("DoSetVolume, player_set_volume() is failed\n");
    }
  }
}

void TizenVideoPlayer::DoSetLooping(bool looping)
{
  GetPlayerState(&mPlayerState);
  DALI_LOG_RELEASE_INFO("DoSetLooping current state : %d ", mPlayerState);
  if(mPlayerState != PLAYER_STATE_NONE)
  {
    int error = player_set_looping(mPlayer, looping);
    int ret   = LogPlayerError(error);
    if(ret)
    {
      DALI_LOG_ERROR("DoSetLooping, player_set_looping() is failed\n");
    }
  }
}

void TizenVideoPlayer::DoSetUrl(const std::string& url)
{
  int error;
  int ret = 0;

  GetPlayerState(&mPlayerState);
  DALI_LOG_RELEASE_INFO("DoSetUrl [%s] current state : %d", url.c_str(), mPlayerState);

  if(mIsExternalPlayer)
  {
    DALI_LOG_ERROR("DoSetUrl is unsupported for external MMPlayer source.\n");
    return;
  }

  if(mPlayerState != PLAYER_STATE_NONE && mPlayerState != PLAYER_STATE_IDLE)
  {
    DoStop();
    if(!UnregisterPlayerCallbacks())
    {
      return;
    }
    ClearPackets();

    error = player_unprepare(mPlayer);
    ret   = LogPlayerError(error);
    if(ret)
    {
      DALI_LOG_ERROR("DoSetUrl, player_unprepare() is failed\n");
      return;
    }

    error                        = player_set_completed_cb(mPlayer, EmitPlaybackFinishedSignal, this);
    mCompletedCallbackRegistered = (error == PLAYER_ERROR_NONE);
    if(LogPlayerError(error))
    {
      DALI_LOG_ERROR("DoSetUrl, completed callback could not be registered\n");
    }

    if(mNativeImagePtr)
    {
      error                         = player_set_media_packet_video_frame_decoded_cb(mPlayer, MediaPacketVideoDecodedCb, this);
      mVideoFrameCallbackRegistered = (error == PLAYER_ERROR_NONE);
      ret                           = LogPlayerError(error);
      if(ret)
      {
        DALI_LOG_ERROR("DoSetUrl, player_set_media_packet_video_frame_decoded_cb() is failed\n");
      }
      if(mVideoFrameCallbackRegistered)
      {
        InitializeUiUpdateCallback();
      }
    }
    else
    {
      if(!mTcoreWlWindow)
      {
        DALI_LOG_ERROR("DoSetUrl, failed to get window handle\n");
        return;
      }

      SetTcoreDisplayForUnderlay();
    }

    GetPlayerState(&mPlayerState);
    ret = LogPlayerError(error);
  }

  if(mPlayerState == PLAYER_STATE_IDLE)
  {
    error = player_set_uri(mPlayer, mUrl.c_str());
    ret   = LogPlayerError(error);
    if(ret)
    {
      DALI_LOG_ERROR("DoSetUrl, player_set_uri() is failed\n");
    }

    error = player_prepare(mPlayer);
    ret   = LogPlayerError(error);
    if(ret)
    {
      DALI_LOG_ERROR("DoSetUrl, player_prepare() is failed\n");
    }
  }
}

int TizenVideoPlayer::DoGetPlayPosition()
{
  int error;
  int millisecond = 0;

  GetPlayerState(&mPlayerState);
  DALI_LOG_RELEASE_INFO("DoGetPlayPosition current state : %d ", mPlayerState);
  if(mPlayerState == PLAYER_STATE_IDLE ||
     mPlayerState == PLAYER_STATE_READY ||
     mPlayerState == PLAYER_STATE_PLAYING ||
     mPlayerState == PLAYER_STATE_PAUSED)
  {
    error   = player_get_play_position(mPlayer, &millisecond);
    int ret = LogPlayerError(error);
    if(ret)
    {
      DALI_LOG_ERROR("DoGetPlayPosition, player_get_play_position() is failed\n");
    }
  }

  return millisecond;
}

void TizenVideoPlayer::DoSetPlayPosition(int millisecond)
{
  int error;
  int ret = 0;
  GetPlayerState(&mPlayerState);
  DALI_LOG_RELEASE_INFO("DoSetPlayPosition current state : %d ", mPlayerState);

  if(mIsExternalPlayer && mPlayerState == PLAYER_STATE_IDLE)
  {
    DALI_LOG_ERROR("DoSetPlayPosition cannot prepare external MMPlayer source.\n");
    return;
  }

  if(mPlayerState == PLAYER_STATE_IDLE)
  {
    error = player_prepare(mPlayer);
    ret   = LogPlayerError(error);
    if(ret)
    {
      DALI_LOG_ERROR("DoSetPlayPosition, player_prepare() is failed\n");
    }

    GetPlayerState(&mPlayerState);
  }

  if(mPlayerState == PLAYER_STATE_READY ||
     mPlayerState == PLAYER_STATE_PLAYING ||
     mPlayerState == PLAYER_STATE_PAUSED)
  {
    error = player_set_play_position(mPlayer, millisecond, ACCURATE_PLAY_POSITION_SET, PlayerSeekCompletedCb, NULL);
    ret   = LogPlayerError(error);
    if(ret)
    {
      DALI_LOG_ERROR("DoSetPlayPosition, player_set_play_position() is failed\n");
    }
  }
}

void TizenVideoPlayer::DoSetDisplayRotation(Dali::VideoPlayerPlugin::DisplayRotation rotation)
{
  if(mNativeImagePtr)
  {
    DALI_LOG_ERROR("DoSetDisplayRotation is only for window rendering target.\n");
    return;
  }

  GetPlayerState(&mPlayerState);
  DALI_LOG_RELEASE_INFO("DoSetDisplayRotation current state : %d ", mPlayerState);

  if(mPlayerState != PLAYER_STATE_NONE)
  {
    int error = player_set_display_rotation(mPlayer, static_cast<player_display_rotation_e>(rotation));
    int ret   = LogPlayerError(error);
    if(ret)
    {
      DALI_LOG_ERROR("DoSetDisplayRotation, player_set_display_rotation() is failed\n");
    }
  }
}

Dali::VideoPlayerPlugin::DisplayRotation TizenVideoPlayer::DoGetDisplayRotation()
{
  if(mNativeImagePtr)
  {
    return Dali::VideoPlayerPlugin::ROTATION_NONE;
  }

  GetPlayerState(&mPlayerState);
  DALI_LOG_RELEASE_INFO("DoGetDisplayRotation current state : %d ", mPlayerState);

  player_display_rotation_e rotation = PLAYER_DISPLAY_ROTATION_NONE;
  if(mPlayerState != PLAYER_STATE_NONE)
  {
    int error = player_get_display_rotation(mPlayer, &rotation);
    int ret   = LogPlayerError(error);
    if(ret)
    {
      DALI_LOG_ERROR("DoGetDisplayRotation, player_get_display_rotation() is failed\n");
    }
  }
  return static_cast<Dali::VideoPlayerPlugin::DisplayRotation>(rotation);
}

void TizenVideoPlayer::DoSetDisplayArea(DisplayArea area)
{
  if(mNativeImagePtr)
  {
    return;
  }

  area.x = (area.x < 0) ? 0 : area.x;
  area.y = (area.y < 0) ? 0 : area.y;

  GetPlayerState(&mPlayerState);
  DALI_LOG_RELEASE_INFO("DoSetDisplayArea current state : %d ", mPlayerState);

  if(mPlayerState == PLAYER_STATE_IDLE ||
     mPlayerState == PLAYER_STATE_READY ||
     mPlayerState == PLAYER_STATE_PLAYING ||
     mPlayerState == PLAYER_STATE_PAUSED)
  {
    int error = player_set_display_roi_area(mPlayer, area.x, area.y, area.width, area.height);
    int ret   = LogPlayerError(error);
    if(ret)
    {
      DALI_LOG_ERROR("DoSetDisplayArea, player_set_display_roi_area() is failed\n");
    }
  }
}

void TizenVideoPlayer::DoInitializeTextureStreamMode(Dali::NativeImagePtr nativeImagePtr)
{
  DestroyPlayer();
  if(mVideoFrameCallbackRegistered || mCompletedCallbackRegistered)
  {
    return;
  }
  if(mSyncMode == Dali::VideoSyncMode::ENABLED)
  {
    DestroyVideoShellConstraint();
  }
  mTargetType = TizenVideoPlayer::NATIVE_IMAGE;

  DALI_LOG_RELEASE_INFO("target is not underlay mode\n");
  InitializeTextureStreamMode(nativeImagePtr);
}

Any TizenVideoPlayer::DoGetMediaPlayer()
{
  mIsMovedHandle = !mIsExternalPlayer;
  return Any((void*)mPlayer);
}

// Hook methods for post-processing
void TizenVideoPlayer::OnAfterPlay()
{
  if(mVideoConstraintHelper)
  {
    mVideoConstraintHelper->ResetFirstFrameFlag();
  }
  if(mVideoFrameBufferProgressPropertyConstraint)
  {
    mVideoFrameBufferProgressPropertyConstraint.SetApplyRate(Dali::Constraint::ApplyRate::APPLY_ALWAYS);
  }
}

void TizenVideoPlayer::OnAfterPause()
{
  if(mVideoFrameBufferProgressPropertyConstraint)
  {
    mVideoFrameBufferProgressPropertyConstraint.SetApplyRate(Dali::Constraint::ApplyRate::APPLY_ONCE);
  }
}

void TizenVideoPlayer::OnAfterStop()
{
  if(mVideoFrameBufferProgressPropertyConstraint)
  {
    mVideoFrameBufferProgressPropertyConstraint.SetApplyRate(Dali::Constraint::ApplyRate::APPLY_ONCE);
  }
}

} // namespace Plugin
} //namespace DALI_NAMESPACE
