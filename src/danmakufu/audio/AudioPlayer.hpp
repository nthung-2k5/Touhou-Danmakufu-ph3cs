#pragma once

#include "danmakufu/core/Macros.hpp"
#include <atomic>

#include "danmakufu/audio/AudioSource.hpp"

namespace danmakufu {
class AudioManager;

// The mixing "divisions" scripts group sounds into; each has its own master volume
// (AudioManager::divisionVolume) applied through a MIX_Mixer tag.
enum class AudioDivision : int { BGM = 0, SE = 1, VOICE = 2 };

constexpr int AUDIO_DIVISION_COUNT = 3;

//****************************************************************************
// AudioPlayer
//	One playing instance of an AudioSource, backed by its own MIX_Track - several players may share
//	one AudioSource. Create through AudioManager::createPlayer() (the manager steps fades and
//	reaps finished auto-delete players in update()).
//
//	Loop end: SDL_mixer only has loop *start* + loop count. A loop that ends at the end of the file
//	uses the native (gapless) loop; a loop ending earlier plays up to that frame and restarts from
//	loop start inside the track-stopped callback (documented to be gapless).
//****************************************************************************
class AudioPlayer final {
  friend class AudioManager;

  // Touched by the mixing thread (track-stopped callback) as well as the game thread.
  struct LoopState {
    std::atomic<bool> restartOnStop{false}; // loop-end emulation armed
    std::atomic<Sint64> loopStart{0};
    std::atomic<Sint64> loopEnd{0};
  };

  AudioManager &mManager;
  Rc<AudioSource> mSource;
  MIX_Track *mTrack{nullptr};
  Box<LoopState> mLoopState;

  struct Loop {
    bool enable{};
    u64 startFrame{};
    u64 endFrame{}; // 0 = end of the file
  } mLoop;

  float mVolume{1.f}; // 0~1
  float mPan{0.f};    // -1 (left) ~ 1 (right)
  float mPitch{1.f};
  AudioDivision mDivision{AudioDivision::SE};

  Sint64 mStartFrame{0}; // where the next play() begins (set by seek() while not playing)
  float mFadeRate{0.f};  // volume change per second (0 = none)
  bool mAutoDelete{false};
  bool mWasPlaying{false};

  void applyGain() const;
  void applyPan() const;
  void armLoop(SDL_PropertiesID props) const;
  void stepFade(float dt);

public:
  AudioPlayer(AudioManager &manager, Rc<AudioSource> source);
  ~AudioPlayer();

  AudioPlayer(const AudioPlayer &) = delete;
  AudioPlayer &operator=(const AudioPlayer &) = delete;

  [[nodiscard]] const Rc<AudioSource> &source() const { return mSource; }

  [[nodiscard]] bool isValid() const { return mTrack != nullptr; }

  void division(AudioDivision division);

  GETTER(division, mDivision)

  // Plays from the current position (resumes when paused, otherwise from the last seek / the start).
  void play();
  void pause();
  // Stops (optionally fading out over `fadeMs`) and rewinds.
  void stop(int fadeMs = 0);

  [[nodiscard]] bool isPlaying() const;
  [[nodiscard]] bool isPaused() const;

  void seek(float seconds);
  void seek(usize samples);

  GETTER(volume, mVolume)
  void volume(float value);

  GETTER(pan, mPan)
  void pan(float rate);

  GETTER(pitch, mPitch)
  void pitch(float scale);

  GETTER(loop, mLoop.enable)
  void loop(bool enable);
  void loopTime(u64 startSample, u64 endSample);
  void loopTime(float startSeconds, float endSeconds);

  // Ramps the volume towards 1 (rate > 0) or 0 (rate < 0) by |rate| per second; 0 cancels.
  void fade(float rate);

  // Destroy automatically once playback has finished (fire-and-forget SE/BGM).
  PROPERTY(autoDelete, mAutoDelete)

  [[nodiscard]] usize playbackPosition() const;
  [[nodiscard]] float playbackPositionSeconds() const;
};
} // namespace danmakufu
