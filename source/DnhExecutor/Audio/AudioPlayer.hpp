#pragma once

#include "Assets/AssetManager.hpp"
#include "AudioGroup.hpp"
#include "AudioSource.hpp"

#include <miniaudio.h>

namespace danmakufu {
//*******************************************************************
// AudioPlayer
//*******************************************************************
class AudioPlayer final {
  struct LoopStyle {
    bool enable{};                                                                // Enable loop
    std::variant<Pair<float>, Pair<u64>> range{Pair{0ULL, static_cast<u64>(-1)}}; // Loop range (in seconds or samples)
  };

  Box<AudioSource> mSource{nullptr};

  LoopStyle mLoopStyle{};

  float mVolume{1.f}; // 0~1
  float mPan{0.f};
  float mPitch{1.f};

  AudioGroup *mGroup{nullptr};

  ma_sound* sound() const { return mSource ? mSource->mSound.get() : nullptr; }

  bool isInitialized() const { return mSource != nullptr; }

public:
  explicit AudioPlayer();
  ~AudioPlayer();

  void load(Box<AudioSource> source);

  void audioGroup(AudioGroup *group);

  void play();
  void pause();
  void stop();

  bool isPlaying() const;

  void seek(float seconds);
  void seek(usize samples);

  GETTER(volume, mVolume)
  void volume(float value);

  GETTER(pan, mPan)
  void pan(float rate);

  GETTER(pitch, mPitch)
  void pitch(float scale);

  PROPERTY(loop, mLoopStyle.enable)
  void loopTime(u64 startSample, u64 endSample);
  void loopTime(float startSeconds, float endSeconds);

  void fade(float rate);

  usize playbackPosition() const;
  float playbackPositionSeconds() const;
};
} // namespace danmakufu
