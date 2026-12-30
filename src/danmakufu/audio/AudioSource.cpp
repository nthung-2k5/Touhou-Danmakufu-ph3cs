#include "danmakufu/audio/AudioSource.hpp"

#include "danmakufu/audio/AudioIOStream.hpp"
#include "danmakufu/core/Log.hpp"

using namespace danmakufu;

static AudioFileFormat formatFromExtension(const String &path) {
  const auto endsWith = [&](const Str ext) {
    return path.size() >= ext.size() &&
           ranges::equal(path | views::drop(path.size() - ext.size()), ext, [](const char a, const char b) {
             return std::tolower(static_cast<unsigned char>(a)) == b;
           });
  };

  if (endsWith(".wav")) return AudioFileFormat::Wave;
  if (endsWith(".ogg")) return AudioFileFormat::Ogg;
  if (endsWith(".flac")) return AudioFileFormat::Flac;
  if (endsWith(".mp3")) return AudioFileFormat::MP3;
  if (endsWith(".opus")) return AudioFileFormat::Opus;
  return AudioFileFormat::Unknown;
}

AudioSource::~AudioSource() {
  // MIX_Quit() already freed every MIX_Audio if the mixer is gone.
  if (mAudio && audioMixerAlive()) MIX_DestroyAudio(mAudio);
}

bool AudioSource::Loader::loadInBackground() {
  const String &path = asset().name();
  asset().mFormat = formatFromExtension(path);

  // Same policy as before: WAV is decoded up front, everything compressed stays compressed in RAM
  // and is decoded on the fly while playing.
  const bool predecode = asset().mFormat == AudioFileFormat::Wave;

  SDL_IOStream *io = openAudioIOStream(MOVE(mStream));
  if (!io) {
    DNH_LOG_ERROR("AudioManager: Failed to open stream for [{}]. [{}]", path, SDL_GetError());
    return false;
  }

  asset().mAudio = MIX_LoadAudio_IO(mMixer, io, predecode, true);
  if (!asset().mAudio) {
    DNH_LOG_ERROR("AudioManager: Failed to load [{}]. [{}]", path, SDL_GetError());
    return false;
  }

  SDL_AudioSpec spec{};
  if (MIX_GetAudioFormat(asset().mAudio, &spec)) {
    asset().mChannels = static_cast<uint32_t>(spec.channels);
    asset().mSampleRate = static_cast<uint32_t>(spec.freq);
    asset().mBytesPerSample = SDL_AUDIO_BITSIZE(spec.format) / 8U;
  }

  const Sint64 duration = MIX_GetAudioDuration(asset().mAudio);
  asset().mLengthSamples = duration > 0 ? static_cast<uint64_t>(duration) : 0;

  return true;
}

bool AudioSource::Loader::finalizeOnMainThread() { return true; }
