#pragma once

#include "../../Audio/Audio.hpp"
#include "Interop.hpp"

// Sound for scripts (script/stdlib/sound.lua).

namespace danmakufu {
class ScriptWorld;

//****************************************************************************
// SoundRegistry
//	Handle table for script-controlled AudioPlayers (int32 handles, -1 = failure) plus the sources a
//	script preloaded and wants to keep cached. Fire-and-forget sounds (PlayBGM/PlaySE) never get a
//	handle - AudioManager owns them until they finish.
//****************************************************************************
class SoundRegistry final {
  friend class ScriptWorld; // the one owner: ScriptWorld::sounds()
  SoundRegistry() = default;

  HashMap<int32_t, Rc<AudioPlayer>> mPlayers;
  HashMap<String, Rc<AudioSource>> mPreloaded;
  int32_t mNextHandle = 1;

public:
  int32_t add(Rc<AudioPlayer> player);
  void remove(int32_t handle);
  AudioPlayer *get(int32_t handle);

  bool preload(const String &path);
  void unload(const String &path);

  // Must run before AssetRegistry::shutdown() (players hold MIX_Tracks of the manager's mixer and
  // sources hold MIX_Audio). ScriptWorld::reset() and ScriptWorld::shutdown() call it.
  void clear() {
    mPlayers.clear();
    mPreloaded.clear();
  }
};
} // namespace danmakufu

//****************************************************************************
// Exports (defined in AudioInterop.cpp)
//****************************************************************************
DNH_INTEROP_API int32_t Dnh_Sound_Preload(const char *path);
DNH_INTEROP_API void Dnh_Sound_Unload(const char *path);
DNH_INTEROP_API int32_t Dnh_Sound_Create(const char *path, int32_t division);
DNH_INTEROP_API void Dnh_Sound_Delete(int32_t handle);
DNH_INTEROP_API void Dnh_Sound_Play(int32_t handle);
DNH_INTEROP_API void Dnh_Sound_Pause(int32_t handle);
DNH_INTEROP_API void Dnh_Sound_Stop(int32_t handle, int32_t fadeMs);
DNH_INTEROP_API int32_t Dnh_Sound_IsPlaying(int32_t handle);
DNH_INTEROP_API int32_t Dnh_Sound_IsPaused(int32_t handle);
DNH_INTEROP_API void Dnh_Sound_SetVolume(int32_t handle, float volume);
DNH_INTEROP_API float Dnh_Sound_GetVolume(int32_t handle);
DNH_INTEROP_API void Dnh_Sound_SetPan(int32_t handle, float pan);
DNH_INTEROP_API float Dnh_Sound_GetPan(int32_t handle);
DNH_INTEROP_API void Dnh_Sound_SetPitch(int32_t handle, float pitch);
DNH_INTEROP_API float Dnh_Sound_GetPitch(int32_t handle);
DNH_INTEROP_API void Dnh_Sound_SetLoop(int32_t handle, int32_t enable);
DNH_INTEROP_API int32_t Dnh_Sound_GetLoop(int32_t handle);
DNH_INTEROP_API void Dnh_Sound_SetLoopTimeSeconds(int32_t handle, float start, float end);
DNH_INTEROP_API void Dnh_Sound_SetLoopTimeSamples(int32_t handle, int64_t start, int64_t end);
DNH_INTEROP_API void Dnh_Sound_SeekSeconds(int32_t handle, float seconds);
DNH_INTEROP_API void Dnh_Sound_SeekSamples(int32_t handle, int64_t samples);
DNH_INTEROP_API void Dnh_Sound_SetDivision(int32_t handle, int32_t division);
DNH_INTEROP_API int32_t Dnh_Sound_GetDivision(int32_t handle);
DNH_INTEROP_API void Dnh_Sound_Fade(int32_t handle, float ratePerSecond);
DNH_INTEROP_API float Dnh_Sound_GetPositionSeconds(int32_t handle);
DNH_INTEROP_API int64_t Dnh_Sound_GetPositionSamples(int32_t handle);
// Source info: format (AudioFileFormat), channels, sampleRate, bytesPerSample, lengthSamples, lengthSeconds.
DNH_INTEROP_API int32_t Dnh_Sound_GetInfo(int32_t handle, int32_t what);
DNH_INTEROP_API int64_t Dnh_Sound_GetLengthSamples(int32_t handle);
DNH_INTEROP_API float Dnh_Sound_GetLengthSeconds(int32_t handle);
// Plays `path` looping in the BGM division. loopEnd <= 0 loops at the end of the file.
DNH_INTEROP_API int32_t Dnh_Sound_PlayBGM(const char *path, float loopStart, float loopEnd);
DNH_INTEROP_API int32_t Dnh_Sound_PlaySE(const char *path);
// Stops every player (fire-and-forget or handle-owned) currently playing `path`.
DNH_INTEROP_API void Dnh_Sound_StopPath(const char *path, int32_t fadeMs);
DNH_INTEROP_API void Dnh_Sound_StopAll(int32_t fadeMs);
DNH_INTEROP_API void Dnh_Sound_SetDivisionVolume(int32_t division, float volume);
DNH_INTEROP_API float Dnh_Sound_GetDivisionVolume(int32_t division);
