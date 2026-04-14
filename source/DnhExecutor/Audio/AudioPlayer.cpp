#include "AudioPlayer.hpp"

using namespace danmakufu;

//*******************************************************************
// AudioPlayer
//*******************************************************************
AudioPlayer::AudioPlayer() = default;

AudioPlayer::~AudioPlayer() = default;

void AudioPlayer::load(Box<AudioSource> source) {
  stop();

  if (source == mSource) return;
  mSource = MOVE(source);

  mLoopStyle = {};

  if (mSource) {
    ma_sound_set_volume(sound(), mVolume);
    ma_sound_set_pan(sound(), mPan);
    ma_sound_set_pitch(sound(), mPitch);

    ma_node_detach_output_bus(sound(), 0);
    ma_node_attach_output_bus(sound(), 0, mGroup ? mGroup->group() : nullptr, 0);
  }
}

void AudioPlayer::audioGroup(AudioGroup *group) {
  mGroup = group;

  if (!isInitialized()) return;

  ma_node_detach_output_bus(sound(), 0);
  ma_node_attach_output_bus(sound(), 0, mGroup ? mGroup->group() : nullptr, 0);
}

void AudioPlayer::play() {
  if (!isInitialized() || ma_sound_is_playing(sound()) == MA_TRUE) return;

  fade(0);

  ma_sound_set_looping(sound(), mLoopStyle.enable ? MA_TRUE : MA_FALSE);

  if (mLoopStyle.enable) {
    Pair<u64> range;

    if (const auto sampleRange = std::get_if<Pair<u64>>(&mLoopStyle.range)) {
      range = *sampleRange;
    } else {
      const auto [startSeconds, endSeconds] = std::get<Pair<float>>(mLoopStyle.range);
      range.first = static_cast<u64>(startSeconds * mSource->sampleRate());
      range.second = endSeconds != 0.f ? static_cast<u64>(endSeconds * mSource->sampleRate()) : static_cast<u64>(-1);
    }

    ma_data_source_set_loop_point_in_pcm_frames(ma_sound_get_data_source(sound()), range.first, range.second);
  }

  ma_sound_start(sound());
}

void AudioPlayer::pause() {
  if (!isInitialized()) return;

  ma_sound_stop(sound());
}

void AudioPlayer::stop() {
  if (!isInitialized()) return;

  ma_sound_stop(sound());
  ma_sound_seek_to_pcm_frame(sound(), 0);
}

bool AudioPlayer::isPlaying() const { return isInitialized() && ma_sound_is_playing(sound()) == MA_TRUE; }

void AudioPlayer::seek(const float seconds) {
  if (!isInitialized()) return;

  ma_sound_seek_to_second(sound(), seconds);
}

void AudioPlayer::seek(const usize samples) {
  if (!isInitialized()) return;

  ma_sound_seek_to_pcm_frame(sound(), samples);
}

void AudioPlayer::volume(const float value) {
  mVolume = std::clamp(value, 0.f, 1.f);

  if (isInitialized()) {
    ma_sound_set_volume(sound(), mVolume);
  }
}

void AudioPlayer::pan(const float rate) {
  mPan = std::clamp(rate, -1.f, 1.f);

  if (isInitialized()) {
    ma_sound_set_pan(sound(), mPan);
  }
}

void AudioPlayer::pitch(const float scale) {
  mPitch = std::max(0.f, scale);

  if (isInitialized()) {
    ma_sound_set_pitch(sound(), mPitch);
  }
}

void AudioPlayer::loopTime(const u64 startSample, const u64 endSample) {
  auto range = Pair{startSample, endSample};
  if (range.second == 0) range.second = static_cast<u64>(-1);
  mLoopStyle.range = range;
}

void AudioPlayer::loopTime(const float startSeconds, const float endSeconds) {
  mLoopStyle.range = Pair{std::max(0.f, startSeconds), std::max(0.f, endSeconds)};
}

void AudioPlayer::fade(const float rate) {
  if (!isInitialized()) return;

  if (rate == 0.f) {
    ma_sound_reset_fade(sound());
    return;
  }

  const float begin = volume();
  const float end = rate > 0 ? 1.f : 0.f;
  const float fadeRate = std::abs(rate);

  ma_sound_set_fade_in_milliseconds(sound(), begin, end, (end - begin) / fadeRate * 1000);
}

usize AudioPlayer::playbackPosition() const {
  if (!isInitialized()) return 0;

  ma_uint64 cursor = 0;
  ma_sound_get_cursor_in_pcm_frames(sound(), &cursor);
  return cursor;
}

float AudioPlayer::playbackPositionSeconds() const {
  if (!isInitialized()) return 0;

  float cursor = 0;
  ma_sound_get_cursor_in_seconds(sound(), &cursor);
  return cursor;
}
