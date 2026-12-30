#pragma once

#include "danmakufu/core/Macros.hpp"

#include "danmakufu/assets/AssetManager.hpp"

#include <SDL3_mixer/SDL_mixer.h>

namespace danmakufu {
enum class AudioFileFormat : uint8_t {
  Unknown, // Invalid / not recognised from the extension
  Wave,    // WAVE RIFF
  Ogg,     // Ogg Vorbis
  MP3,     // MPEG Audio Layer 3
  Flac,    // FLAC lossless
  Opus,    // Ogg Opus
};

// Whether the mixer (and so every MIX_Audio / MIX_Track belonging to it) is currently alive.
// MIX_DestroyMixer destroys its tracks and MIX_Quit destroys every audio object, so anything that
// outlives AudioManager (an Rc held past the asset managers' teardown) must skip its own MIX_Destroy* call.
bool audioMixerAlive();

//****************************************************************************
// AudioSource
//	One decoded (WAV) or compressed-in-RAM (ogg/mp3/flac/opus) piece of audio. It is a pure,
//	shareable asset: playback state lives on a MIX_Track owned by each AudioPlayer, so any number
//	of players can play the same source at once.
//****************************************************************************
class AudioSource final : public Asset {
public:
  class Loader;

  explicit AudioSource(String name) : Asset{MOVE(name)} {}

  ~AudioSource() override;

  [[nodiscard]] MIX_Audio *audio() const { return mAudio; }

  GETTER(format, mFormat)
  GETTER(channels, mChannels)
  GETTER(sampleRate, mSampleRate)
  GETTER(averageBytesPerSecond, mChannels * mSampleRate * mBytesPerSample)
  GETTER(blockAlign, mChannels *mBytesPerSample)
  GETTER(bytesPerSample, mBytesPerSample)

  GETTER(length, mSampleRate != 0 ? static_cast<float>(mLengthSamples) / static_cast<float>(mSampleRate) : 0.f)
  GETTER(lengthSamples, mLengthSamples)

private:
  MIX_Audio *mAudio{nullptr};

  AudioFileFormat mFormat{};
  uint32_t mChannels{};
  uint32_t mSampleRate{};
  uint32_t mBytesPerSample{};

  uint64_t mLengthSamples{};
};

class AudioSource::Loader final : public AssetLoader<AudioSource> {
  Rc<Stream> mStream;
  MIX_Mixer *mMixer;

public:
  // Decoding only touches the IOStream we hand SDL_mixer (the Stream itself was opened on the
  // calling thread by getOrCreateFromFile), and MIX_LoadAudio_IO is thread-safe.
  static constexpr bool kBackgroundSafe = true;

  explicit Loader(const Rc<AudioSource> &asset, Rc<Stream> stream, MIX_Mixer *mixer)
      : AssetLoader{asset}, mStream{MOVE(stream)}, mMixer{mixer} {}

protected:
  bool loadInBackground() override;
  bool finalizeOnMainThread() override;

  void fallback() override {
    // TODO: handle fallback
  }
};
} // namespace danmakufu
