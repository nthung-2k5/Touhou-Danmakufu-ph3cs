#include "AudioSource.hpp"

#include "AudioPlayer.hpp"

using namespace danmakufu;

bool AudioSource::Loader::loadInBackground() {
  const String &path = asset().name();

  // TODO: heuristic, wait until miniaudio 0.12
  if (path.ends_with(".wav")) {
    asset().mFormat = AudioFileFormat::Wave;
  } else if (path.ends_with(".ogg")) {
    asset().mFormat = AudioFileFormat::Ogg;
  } else if (path.ends_with(".flac")) {
    asset().mFormat = AudioFileFormat::Flac;
  } else if (path.ends_with(".mp3")) {
    asset().mFormat = AudioFileFormat::MP3;
  } else {
    DNH_LOG_ERROR("AudioManager: Unsupported audio format [{}]", path);
    return false;
  }

  const Box<ma_fence, decltype(&ma_fence_uninit)> fence{new ma_fence, ma_fence_uninit};
  if (mAsyncLoading && ma_fence_init(fence.get()) != MA_SUCCESS) {
    DNH_LOG_ERROR("AudioManager: Failed to initialize synchronization primitive for async loading.");
    return false;
  }

  // Use streaming for Ogg/FLAC/MP3 or large files; decode into memory for WAV
  ma_uint32 flags = MA_SOUND_FLAG_NO_SPATIALIZATION;
  flags |= asset().mFormat != AudioFileFormat::Wave ? MA_SOUND_FLAG_STREAM : MA_SOUND_FLAG_DECODE;

  if (mAsyncLoading) {
    flags |= MA_SOUND_FLAG_ASYNC;
  }

  if (const auto result = ma_sound_init_from_file(
        mEngine, path.c_str(), flags, nullptr, fence.get(), asset().mSound.get()
      );
      result != MA_SUCCESS) {
    DNH_LOG_ERROR("AudioManager: Failed to create player for [{}]. [{}]", path, ma_result_description(result));
    return false;
  }

  if (mAsyncLoading) {
    ma_fence_wait(fence.get());
  }

  ma_format pcmFormat;

  ma_sound_get_data_format(
    asset().mSound.get(), &pcmFormat, &asset().mChannels, &asset().mSampleRate, nullptr, MA_MAX_CHANNELS
  );
  ma_sound_get_length_in_pcm_frames(asset().mSound.get(), &asset().mLengthSamples);
  asset().mBytesPerSample = ma_get_bytes_per_sample(pcmFormat);

  return true;
}

bool AudioSource::Loader::finalizeOnMainThread() { return true; }