#include "danmakufu/audio/AudioPlayer.hpp"

#include <atomic>

#include "danmakufu/audio/Audio.hpp"
#include "danmakufu/core/Log.hpp"

using namespace danmakufu;

namespace {
// Stops the temporary SDL_PropertiesID leaking on every exit path.
struct PlayProps {
  SDL_PropertiesID id{SDL_CreateProperties()};

  ~PlayProps() { SDL_DestroyProperties(id); }

  PlayProps(const PlayProps &) = delete;
  PlayProps &operator=(const PlayProps &) = delete;
  PlayProps() = default;

  void number(const char *name, const Sint64 value) const { SDL_SetNumberProperty(id, name, value); }
};
} // namespace

AudioPlayer::AudioPlayer(AudioManager &manager, Rc<AudioSource> source)
    : mManager{manager}, mSource{MOVE(source)}, mLoopState{std::make_unique<LoopState>()} {
  if (!mSource || mSource->state() != AssetState::Ready || !mSource->audio()) return;

  mTrack = MIX_CreateTrack(mManager.mixer());
  if (!mTrack) {
    DNH_LOG_ERROR("AudioPlayer: Failed to create a track for [{}]. [{}]", mSource->name(), SDL_GetError());
    return;
  }

  if (!MIX_SetTrackAudio(mTrack, mSource->audio())) {
    DNH_LOG_ERROR("AudioPlayer: Failed to assign [{}] to a track. [{}]", mSource->name(), SDL_GetError());
    MIX_DestroyTrack(mTrack);
    mTrack = nullptr;
    return;
  }

  // Runs on the mixing thread when the track runs out of audio. For a loop whose end lies before the
  // end of the file the track was told to stop at that frame; restarting it here continues without a gap.
  MIX_SetTrackStoppedCallback(
    mTrack,
    [](void *userdata, MIX_Track *track) {
      const auto *state = static_cast<LoopState *>(userdata);
      if (!state->restartOnStop.load(std::memory_order::acquire)) return;

      const PlayProps props;
      props.number(MIX_PROP_PLAY_START_FRAME_NUMBER, state->loopStart.load(std::memory_order::relaxed));
      props.number(MIX_PROP_PLAY_MAX_FRAME_NUMBER, state->loopEnd.load(std::memory_order::relaxed));
      MIX_PlayTrack(track, props.id);
    },
    mLoopState.get()
  );

  MIX_TagTrack(mTrack, mManager.divisionTag(mDivision));
}

AudioPlayer::~AudioPlayer() {
  if (!mTrack || !audioMixerAlive()) return;

  mLoopState->restartOnStop.store(false, std::memory_order::release);
  MIX_SetTrackStoppedCallback(mTrack, nullptr, nullptr);
  MIX_DestroyTrack(mTrack);
}

void AudioPlayer::division(const AudioDivision division) {
  if (division == mDivision) return;

  if (mTrack) {
    MIX_UntagTrack(mTrack, mManager.divisionTag(mDivision));
    MIX_TagTrack(mTrack, mManager.divisionTag(division));
  }
  mDivision = division;
}

void AudioPlayer::applyGain() const {
  if (mTrack) MIX_SetTrackGain(mTrack, mVolume);
}

void AudioPlayer::applyPan() const {
  if (!mTrack) return;

  if (mPan == 0.f) {
    // Back to the track's natural channel layout.
    MIX_SetTrackStereo(mTrack, nullptr);
    return;
  }

  const MIX_StereoGains gains{
    .left = 1.f - std::max(0.f, mPan),
    .right = 1.f - std::max(0.f, -mPan),
  };
  MIX_SetTrackStereo(mTrack, &gains);
}

void AudioPlayer::armLoop(const SDL_PropertiesID props) const {
  mLoopState->restartOnStop.store(false, std::memory_order::release);
  if (!mLoop.enable) return;

  const auto start = static_cast<Sint64>(mLoop.startFrame);
  const auto end = static_cast<Sint64>(mLoop.endFrame);
  const auto length = static_cast<Sint64>(mSource->lengthSamples());

  if (end <= 0 || end >= length) {
    // Loop ends where the file ends: SDL_mixer's own loop, restarting at the loop start.
    SDL_SetNumberProperty(props, MIX_PROP_PLAY_LOOPS_NUMBER, -1);
    SDL_SetNumberProperty(props, MIX_PROP_PLAY_LOOP_START_FRAME_NUMBER, start);
    return;
  }

  // Loop end is not supported natively: stop at `end` and let the stopped callback restart at `start`.
  mLoopState->loopStart.store(start, std::memory_order::relaxed);
  mLoopState->loopEnd.store(end, std::memory_order::relaxed);
  SDL_SetNumberProperty(props, MIX_PROP_PLAY_MAX_FRAME_NUMBER, end);
  mLoopState->restartOnStop.store(true, std::memory_order::release);
}

void AudioPlayer::play() {
  if (!mTrack) return;

  if (MIX_TrackPaused(mTrack)) {
    MIX_ResumeTrack(mTrack);
    mWasPlaying = true;
    return;
  }

  const PlayProps props;
  props.number(MIX_PROP_PLAY_START_FRAME_NUMBER, mStartFrame);
  armLoop(props.id);

  if (!MIX_PlayTrack(mTrack, props.id)) {
    DNH_LOG_ERROR("AudioPlayer: Failed to play [{}]. [{}]", mSource->name(), SDL_GetError());
    return;
  }
  mWasPlaying = true;
}

void AudioPlayer::pause() {
  if (mTrack) MIX_PauseTrack(mTrack);
}

void AudioPlayer::stop(const int fadeMs) {
  if (!mTrack) return;

  mLoopState->restartOnStop.store(false, std::memory_order::release); // an explicit stop must not loop
  mFadeRate = 0.f;
  mStartFrame = 0;
  MIX_StopTrack(mTrack, fadeMs > 0 ? MIX_TrackMSToFrames(mTrack, fadeMs) : 0);
}

bool AudioPlayer::isPlaying() const { return mTrack && MIX_TrackPlaying(mTrack) && !MIX_TrackPaused(mTrack); }

bool AudioPlayer::isPaused() const { return mTrack && MIX_TrackPaused(mTrack); }

void AudioPlayer::seek(const usize samples) {
  if (!mTrack) return;

  if (MIX_TrackPlaying(mTrack) || MIX_TrackPaused(mTrack)) {
    MIX_SetTrackPlaybackPosition(mTrack, static_cast<Sint64>(samples));
  } else {
    mStartFrame = static_cast<Sint64>(samples);
  }
}

void AudioPlayer::seek(const float seconds) {
  if (!mSource) return;
  seek(static_cast<usize>(std::max(0.f, seconds) * static_cast<float>(mSource->sampleRate())));
}

void AudioPlayer::volume(const float value) {
  mVolume = std::clamp(value, 0.f, 1.f);
  applyGain();
}

void AudioPlayer::pan(const float rate) {
  mPan = std::clamp(rate, -1.f, 1.f);
  applyPan();
}

void AudioPlayer::pitch(const float scale) {
  mPitch = std::clamp(scale, 0.01f, 100.f);
  if (mTrack) MIX_SetTrackFrequencyRatio(mTrack, mPitch);
}

void AudioPlayer::loop(const bool enable) { mLoop.enable = enable; }

void AudioPlayer::loopTime(const u64 startSample, const u64 endSample) {
  mLoop.startFrame = startSample;
  mLoop.endFrame = endSample;
}

void AudioPlayer::loopTime(const float startSeconds, const float endSeconds) {
  if (!mSource) return;

  const auto rate = static_cast<float>(mSource->sampleRate());
  loopTime(static_cast<u64>(std::max(0.f, startSeconds) * rate), static_cast<u64>(std::max(0.f, endSeconds) * rate));
}

void AudioPlayer::fade(const float rate) { mFadeRate = rate; }

void AudioPlayer::stepFade(const float dt) {
  if (mFadeRate == 0.f) return;

  mVolume = std::clamp(mVolume + mFadeRate * dt, 0.f, 1.f);
  if (mVolume <= 0.f || mVolume >= 1.f) mFadeRate = 0.f; // reached the target
  applyGain();
}

usize AudioPlayer::playbackPosition() const {
  if (!mTrack) return 0;

  const Sint64 position = MIX_GetTrackPlaybackPosition(mTrack);
  return position > 0 ? static_cast<usize>(position) : 0;
}

float AudioPlayer::playbackPositionSeconds() const {
  if (!mSource || mSource->sampleRate() == 0) return 0.f;
  return static_cast<float>(playbackPosition()) / static_cast<float>(mSource->sampleRate());
}
