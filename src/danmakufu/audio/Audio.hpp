#pragma once

#include "danmakufu/core/Sync.hpp"
#include "danmakufu/core/Time.hpp"
#include "danmakufu/debug_ui/AssetInfoPanel.hpp"
#include "danmakufu/assets/AssetManager.hpp"

#include "danmakufu/audio/AudioPlayer.hpp"
#include "danmakufu/audio/AudioSource.hpp"

namespace danmakufu {
//****************************************************************************
// AudioManager
//	Owns the SDL_mixer mixer (one playback device), the cache of AudioSources and the per-division
//	master volumes. Mixing runs on SDL's audio thread; the game thread only creates/controls
//	players (all MIX_* calls are thread-safe) and calls update() once a frame.
//****************************************************************************
class AudioManager final : public AssetManager<AudioSource> {
  friend class AssetRegistry;

  MIX_Mixer *mMixer{nullptr};

  Array<float, AUDIO_DIVISION_COUNT> mDivisionVolume{1.f, 1.f, 1.f};

  Mutex mMutex;
  Vec<Weak<AudioPlayer>> mPlayers; // every live player, for fades
  Vec<Rc<AudioPlayer>> mOwned;     // fire-and-forget players, dropped once they finish

  stdch::steady_clock::time_point mLastUpdate{stdch::steady_clock::now()};

  Rc<AssetInfoPanel<AudioSource>> mInfoPanel;

  explicit AudioManager(tf::Executor &executor);

  static Vec<AssetColumn<AudioSource>> infoColumns();

public:
  ~AudioManager() override;

  static AudioManager &instance();

  [[nodiscard]] MIX_Mixer *mixer() const { return mMixer; }

  Rc<AudioSource> source(const String &path) const { return find(path); }

  // Loads (or returns the cached) source. Null for an invalid path / missing file, an Error-state
  // asset when decoding failed.
  Rc<AudioSource> create(const String &path);

  // The same on a worker thread: the source is Ready once update() has seen the worker finish; a create() of the same path meanwhile
  // waits for it.
  Rc<AudioSource> createAsync(const String &path);

  // A new player on `source` (not started). Null if the source is not ready.
  Rc<AudioPlayer> createPlayer(const Rc<AudioSource> &source, AudioDivision division = AudioDivision::SE);

  // Creates and immediately starts a player that the manager owns until it finishes.
  Rc<AudioPlayer> playOneShot(
    const Rc<AudioSource> &source, AudioDivision division, bool loop = false, float loopStart = 0.f, float loopEnd = 0.f
  );

  // Master volume of a division (0~1), applied to every player in it.
  [[nodiscard]] float divisionVolume(AudioDivision division) const;
  void divisionVolume(AudioDivision division, float volume);

  static const char *divisionTag(AudioDivision division);

  void stopAll(int fadeMs = 0);

  // Stops every player (script-owned or one-shot) currently using the source loaded from `path`.
  void stopPath(const String &path, int fadeMs = 0);

  // Steps volume fades and reaps finished one-shots; also pumps the asset cache.
  void update() override;

  Rc<AssetInfoPanel<AudioSource>> infoPanel() const { return mInfoPanel; }
};
} // namespace danmakufu
