#pragma once

#include "Assets/AssetManager.hpp"

#include <miniaudio.h>

namespace danmakufu {
enum class AudioFileFormat : uint8_t {
  Unknown, // Invalid
  Wave,    // WAVE RIFF
  Ogg,     // Ogg Vorbis
  MP3,     // MPEG Audio Layer 3
  Flac,    // FLAC lossless
};

class AudioSource final : public Asset {
public:
  class Loader;
  Box<ma_sound, decltype(&ma_sound_uninit)> mSound{new ma_sound, ma_sound_uninit};

  explicit AudioSource(String name) : Asset{MOVE(name)} {}

  ~AudioSource() override = default;

  GETTER(format, mFormat)
  GETTER(channels, mChannels)
  GETTER(sampleRate, mSampleRate)
  GETTER(averageBytesPerSecond, mChannels * mSampleRate * mBytesPerSample)
  GETTER(blockAlign, mChannels * mBytesPerSample)
  GETTER(bytesPerSample, mBytesPerSample)

  GETTER(length, static_cast<float>(mLengthSamples) / mSampleRate)
  GETTER(lengthSamples, mLengthSamples)

private:
  AudioFileFormat mFormat{};
  uint32_t mChannels{};
  uint32_t mSampleRate{};
  uint32_t mBytesPerSample{};

  uint64_t mLengthSamples{};
};

class AudioSource::Loader final : public AssetLoader<AudioSource> {
  ma_engine *mEngine;
  bool mAsyncLoading;

protected:
  bool loadInBackground() override;
  bool finalizeOnMainThread() override;

  void fallback() override {
    // TODO: handle fallback
  }

public:
  explicit Loader(const Rc<AudioSource> &asset, ma_engine *engine, const bool async)
      : AssetLoader{asset}, mEngine{engine}, mAsyncLoading{async} {}
};
} // namespace danmakufu
