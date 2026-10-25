#pragma once

#include "Audio.hpp"

// Same export convention as GcLib/DxScriptInterop.hpp: a plain C ABI exported from this executable and
// resolved from managed code via P/Invoke (managed/Danmakufu.Host/Sound.cs).
#ifndef DNH_INTEROP_API
#if defined(_WIN32)
#define DNH_INTEROP_API extern "C" __declspec(dllexport)
#else
#define DNH_INTEROP_API extern "C" __attribute__((visibility("default")))
#endif
#endif

namespace danmakufu {
//****************************************************************************
// SoundRegistry
//	Handle table for script-controlled AudioPlayers (int32 handles, -1 = failure) plus the sources a
//	script preloaded and wants to keep cached. Fire-and-forget sounds (PlayBGM/PlaySE) never get a
//	handle - AudioManager owns them until they finish.
//****************************************************************************
class SoundRegistry final : public Singleton<SoundRegistry> {
  friend class Singleton;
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
  // sources hold MIX_Audio) - called from Application::finalize().
  void clear() {
    mPlayers.clear();
    mPreloaded.clear();
  }
};
} // namespace danmakufu
