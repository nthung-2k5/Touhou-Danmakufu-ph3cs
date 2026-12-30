#include "danmakufu/interop/AudioInterop.hpp"
#include "danmakufu/scripting/ScriptWorld.hpp"

#include "danmakufu/core/Log.hpp"
#include "danmakufu/core/Path.hpp"
#include "danmakufu/Engine.hpp"

using namespace danmakufu;

//****************************************************************************
// SoundRegistry
//****************************************************************************
int32_t SoundRegistry::add(Rc<AudioPlayer> player) {
  const int32_t handle = mNextHandle++;
  const ResourceScope scope = engine().scriptWorld().activeScope();
  mPlayers.emplace(handle, PlayerEntry{.player = MOVE(player), .scope = scope});
  return handle;
}

void SoundRegistry::remove(const int32_t handle) { mPlayers.erase(handle); }

AudioPlayer *SoundRegistry::get(const int32_t handle) {
  const auto it = mPlayers.find(handle);
  return it != mPlayers.end() ? it->second.player.get() : nullptr;
}

void SoundRegistry::trackOneShot(const Rc<AudioPlayer> &player) {
  if (!player || engine().scriptWorld().activeScope() != ResourceScope::Stage) return;
  std::erase_if(mStageOneShots, [](const Weak<AudioPlayer> &weak) { return weak.expired(); });
  mStageOneShots.push_back(player);
}

void SoundRegistry::clearScope(const ResourceScope scope) {
  if (scope == ResourceScope::Stage) {
    for (const auto &weak : mStageOneShots) {
      if (const Rc<AudioPlayer> player = weak.lock()) player->stop(0);
    }
    mStageOneShots.clear();
  }

  for (auto it = mPlayers.begin(); it != mPlayers.end();) {
    if (it->second.scope == scope) {
      if (it->second.player) it->second.player->stop(0);
      it = mPlayers.erase(it);
    } else {
      ++it;
    }
  }
}

bool SoundRegistry::preload(const String &path) {
  const Option<String> key = Path::sanitize(path);
  if (!key) return false;
  if (mPreloaded.contains(*key)) return true;

  Rc<AudioSource> source = AudioManager::instance().create(path);
  if (!source || source->state() != AssetState::Ready) return false;

  mPreloaded.emplace(*key, MOVE(source));
  return true;
}

void SoundRegistry::unload(const String &path) {
  if (const Option<String> key = Path::sanitize(path)) {
    mPreloaded.erase(*key);
    mBackground.remove(*key);
  }
}

bool SoundRegistry::preloadAsync(const String &path) {
  const Option<String> key = Path::sanitize(path);
  if (!key) return false;
  return mBackground.has(*key) || mBackground.add(*key, AudioManager::instance().createAsync(path));
}

PreloadState SoundRegistry::preloadState(const String &path) const {
  const Option<String> key = Path::sanitize(path);
  return key ? mBackground.state(*key) : PreloadState::Failed;
}

//****************************************************************************
// C-ABI shim
//****************************************************************************
namespace {
AudioDivision toDivision(const int32_t value) {
  return static_cast<AudioDivision>(std::clamp(value, 0, AUDIO_DIVISION_COUNT - 1));
}

// Loads (or fetches the cached) source and checks it decoded.
Rc<AudioSource> loadSource(const char *path) {
  if (!path) return nullptr;

  Rc<AudioSource> source = AudioManager::instance().create(path);
  if (!source || source->state() != AssetState::Ready) return nullptr;
  return source;
}
} // namespace

DNH_INTEROP_API int32_t Dnh_Sound_Preload(const char *path) { return path && engine().scriptWorld().sounds().preload(path); }

DNH_INTEROP_API int32_t Dnh_Sound_PreloadAsync(const char *path) {
  return path && engine().scriptWorld().sounds().preloadAsync(path);
}

DNH_INTEROP_API int32_t Dnh_Sound_PreloadState(const char *path) {
  return static_cast<int32_t>(path ? engine().scriptWorld().sounds().preloadState(path) : PreloadState::Failed);
}

DNH_INTEROP_API void Dnh_Sound_Unload(const char *path) {
  if (path) engine().scriptWorld().sounds().unload(path);
}

DNH_INTEROP_API int32_t Dnh_Sound_Create(const char *path, const int32_t division) {
  const Rc<AudioSource> source = loadSource(path);
  if (!source) return -1;

  Rc<AudioPlayer> player = AudioManager::instance().createPlayer(source, toDivision(division));
  if (!player) return -1;

  return engine().scriptWorld().sounds().add(MOVE(player));
}

DNH_INTEROP_API void Dnh_Sound_Delete(const int32_t handle) { engine().scriptWorld().sounds().remove(handle); }

DNH_INTEROP_API void Dnh_Sound_Play(const int32_t handle) {
  if (AudioPlayer *p = engine().scriptWorld().sounds().get(handle)) p->play();
}

DNH_INTEROP_API void Dnh_Sound_Pause(const int32_t handle) {
  if (AudioPlayer *p = engine().scriptWorld().sounds().get(handle)) p->pause();
}

DNH_INTEROP_API void Dnh_Sound_Stop(const int32_t handle, const int32_t fadeMs) {
  if (AudioPlayer *p = engine().scriptWorld().sounds().get(handle)) p->stop(fadeMs);
}

DNH_INTEROP_API int32_t Dnh_Sound_IsPlaying(const int32_t handle) {
  const AudioPlayer *p = engine().scriptWorld().sounds().get(handle);
  return p && p->isPlaying();
}

DNH_INTEROP_API int32_t Dnh_Sound_IsPaused(const int32_t handle) {
  const AudioPlayer *p = engine().scriptWorld().sounds().get(handle);
  return p && p->isPaused();
}

DNH_INTEROP_API void Dnh_Sound_SetVolume(const int32_t handle, const float volume) {
  if (AudioPlayer *p = engine().scriptWorld().sounds().get(handle)) p->volume(volume);
}

DNH_INTEROP_API float Dnh_Sound_GetVolume(const int32_t handle) {
  const AudioPlayer *p = engine().scriptWorld().sounds().get(handle);
  return p ? p->volume() : 0.f;
}

DNH_INTEROP_API void Dnh_Sound_SetPan(const int32_t handle, const float pan) {
  if (AudioPlayer *p = engine().scriptWorld().sounds().get(handle)) p->pan(pan);
}

DNH_INTEROP_API float Dnh_Sound_GetPan(const int32_t handle) {
  const AudioPlayer *p = engine().scriptWorld().sounds().get(handle);
  return p ? p->pan() : 0.f;
}

DNH_INTEROP_API void Dnh_Sound_SetPitch(const int32_t handle, const float pitch) {
  if (AudioPlayer *p = engine().scriptWorld().sounds().get(handle)) p->pitch(pitch);
}

DNH_INTEROP_API float Dnh_Sound_GetPitch(const int32_t handle) {
  const AudioPlayer *p = engine().scriptWorld().sounds().get(handle);
  return p ? p->pitch() : 1.f;
}

DNH_INTEROP_API void Dnh_Sound_SetLoop(const int32_t handle, const int32_t enable) {
  if (AudioPlayer *p = engine().scriptWorld().sounds().get(handle)) p->loop(enable != 0);
}

DNH_INTEROP_API int32_t Dnh_Sound_GetLoop(const int32_t handle) {
  const AudioPlayer *p = engine().scriptWorld().sounds().get(handle);
  return p && p->loop();
}

DNH_INTEROP_API void Dnh_Sound_SetLoopTimeSeconds(const int32_t handle, const float start, const float end) {
  if (AudioPlayer *p = engine().scriptWorld().sounds().get(handle)) p->loopTime(start, end);
}

DNH_INTEROP_API void Dnh_Sound_SetLoopTimeSamples(const int32_t handle, const int64_t start, const int64_t end) {
  if (AudioPlayer *p = engine().scriptWorld().sounds().get(handle)) {
    p->loopTime(static_cast<u64>(std::max<int64_t>(0, start)), static_cast<u64>(std::max<int64_t>(0, end)));
  }
}

DNH_INTEROP_API void Dnh_Sound_SeekSeconds(const int32_t handle, const float seconds) {
  if (AudioPlayer *p = engine().scriptWorld().sounds().get(handle)) p->seek(seconds);
}

DNH_INTEROP_API void Dnh_Sound_SeekSamples(const int32_t handle, const int64_t samples) {
  if (AudioPlayer *p = engine().scriptWorld().sounds().get(handle)) p->seek(static_cast<usize>(std::max<int64_t>(0, samples)));
}

DNH_INTEROP_API void Dnh_Sound_SetDivision(const int32_t handle, const int32_t division) {
  if (AudioPlayer *p = engine().scriptWorld().sounds().get(handle)) p->division(toDivision(division));
}

DNH_INTEROP_API int32_t Dnh_Sound_GetDivision(const int32_t handle) {
  const AudioPlayer *p = engine().scriptWorld().sounds().get(handle);
  return p ? static_cast<int32_t>(p->division()) : 0;
}

DNH_INTEROP_API void Dnh_Sound_Fade(const int32_t handle, const float ratePerSecond) {
  if (AudioPlayer *p = engine().scriptWorld().sounds().get(handle)) p->fade(ratePerSecond);
}

DNH_INTEROP_API float Dnh_Sound_GetPositionSeconds(const int32_t handle) {
  const AudioPlayer *p = engine().scriptWorld().sounds().get(handle);
  return p ? p->playbackPositionSeconds() : 0.f;
}

DNH_INTEROP_API int64_t Dnh_Sound_GetPositionSamples(const int32_t handle) {
  const AudioPlayer *p = engine().scriptWorld().sounds().get(handle);
  return p ? static_cast<int64_t>(p->playbackPosition()) : 0;
}

// Source info: format (AudioFileFormat), channels, sampleRate, bytesPerSample, lengthSamples, lengthSeconds.
DNH_INTEROP_API int32_t Dnh_Sound_GetInfo(const int32_t handle, const int32_t what) {
  const AudioPlayer *p = engine().scriptWorld().sounds().get(handle);
  if (!p) return 0;

  const AudioSource &src = *p->source();
  switch (what) {
  case 0:
    return static_cast<int32_t>(src.format());
  case 1:
    return static_cast<int32_t>(src.channels());
  case 2:
    return static_cast<int32_t>(src.sampleRate());
  case 3:
    return static_cast<int32_t>(src.bytesPerSample());
  default:
    return 0;
  }
}

DNH_INTEROP_API int64_t Dnh_Sound_GetLengthSamples(const int32_t handle) {
  const AudioPlayer *p = engine().scriptWorld().sounds().get(handle);
  return p ? static_cast<int64_t>(p->source()->lengthSamples()) : 0;
}

DNH_INTEROP_API float Dnh_Sound_GetLengthSeconds(const int32_t handle) {
  const AudioPlayer *p = engine().scriptWorld().sounds().get(handle);
  return p ? p->source()->length() : 0.f;
}

// --- fire-and-forget + global controls ---

static int32_t playTracked(const char *path, const AudioDivision division, const bool loop, const float loopStart, const float loopEnd) {
  const Rc<AudioSource> source = loadSource(path);
  if (!source) return 0;
  const Rc<AudioPlayer> player = AudioManager::instance().playOneShot(source, division, loop, loopStart, loopEnd);
  engine().scriptWorld().sounds().trackOneShot(player);
  return player ? 1 : 0;
}

// Plays `path` looping in the BGM division. loopEnd <= 0 loops at the end of the file.
DNH_INTEROP_API int32_t Dnh_Sound_PlayBGM(const char *path, const float loopStart, const float loopEnd) {
  return playTracked(path, AudioDivision::BGM, true, loopStart, loopEnd);
}

DNH_INTEROP_API int32_t Dnh_Sound_PlaySE(const char *path) {
  return playTracked(path, AudioDivision::SE, false, 0.f, 0.f);
}

// Stops every player (fire-and-forget or handle-owned) currently playing `path`.
DNH_INTEROP_API void Dnh_Sound_StopPath(const char *path, const int32_t fadeMs) {
  if (path) AudioManager::instance().stopPath(path, fadeMs);
}

DNH_INTEROP_API void Dnh_Sound_StopAll(const int32_t fadeMs) { AudioManager::instance().stopAll(fadeMs); }

DNH_INTEROP_API void Dnh_Sound_SetDivisionVolume(const int32_t division, const float volume) {
  AudioManager::instance().divisionVolume(toDivision(division), volume);
}

DNH_INTEROP_API float Dnh_Sound_GetDivisionVolume(const int32_t division) {
  return AudioManager::instance().divisionVolume(toDivision(division));
}
