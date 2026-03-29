#pragma once

#include "Utility/ImGuiLogWindow.hpp"

#include <Core/Stream.hpp>
#include <Core/Thread.hpp>

#include <miniaudio.h>

namespace danmakufu {
class AudioGroup;
class SoundInfoPanel;
struct AudioSourceData;
class AudioPlayer;

enum class AudioFileFormat : uint8_t {
  Unknown, // Invalid
  Wave,    // WAVE RIFF
  Ogg,     // Ogg Vorbis
  MP3,     // MPEG Audio Layer 3
  Flac,    // FLAC lossless
};

//*******************************************************************
// AudioManager
//*******************************************************************
class AudioManager final : public Singleton<AudioManager> {
  friend class Singleton;

public:
  class AudioThread;
  friend AudioThread;
  friend SoundInfoPanel;

private:
  Box<ma_engine, decltype(&ma_engine_uninit)> mEngine{nullptr, ma_engine_uninit};

  Mutex mMutex;
  Box<AudioThread> mAudioThread;

  LinkedList<Rc<AudioPlayer>> mManagedPlayerList;
  BTreeMap<String, Rc<AudioSourceData>> mAudioSourceMap;
  BTreeMap<int, Box<AudioGroup>> mGroupMap;

  Rc<SoundInfoPanel> panelInfo_;

  Rc<AudioSourceData> createAudioSource(const path_t &path);

  AudioManager();
  ~AudioManager() override;

public:
  void clear();

  ma_engine &getEngine() const { return *mEngine; }

  Mutex &getLock() { return mMutex; }

  Rc<AudioSourceData> getAudioSource(const String &path, bool create = false);
  Rc<AudioPlayer> createPlayer(const Rc<AudioSourceData> &source);
  Rc<AudioPlayer> getPlayer(const String &path);

  AudioGroup *createAudioDivision(int index);
  AudioGroup *getAudioGroup(int index);

  void SetInfoPanel(const Rc<SoundInfoPanel> &panel) {
    Lock lock(mMutex);
    panelInfo_ = panel;
  }

  void setFadeDeleteAll();
};

class AudioManager::AudioThread final : public WorkerThread {
  friend AudioManager;

  AudioManager &mManager;

  uint64_t mCurrentTime{};
  uint64_t mPreviousTime{};

  explicit AudioThread(AudioManager &manager) : mManager(manager) {}

  void arrange();
  void fade() const;

protected:
  void run(std::stop_token token) override;
};

//*******************************************************************
// SoundInfoPanel
//*******************************************************************
class SoundInfoPanel final : public ILoggerPanel {
  struct SoundDisplay {
    enum class Column: uint8_t {
      Address,
      Name,
      FullPath,
      Uses,
      Format,
      Size,
    };

    uintptr_t address;
    String strAddress;
    String fileName;
    String fullPath;
    int countRef;
    AudioFileFormat format;
    uint64_t audioSize;
    uint32_t channels;
    uint32_t sampleRate;

    static const ImGuiTableSortSpecs *imguiSortSpecs;
    static bool compare(const SoundDisplay &a, const SoundDisplay &b);
  };

private:
  Vec<SoundDisplay> mDisplayList;

public:
  SoundInfoPanel();

  void update() override {}

  void update(AudioManager *manager);
  void processGui() override;
};

//*******************************************************************
// AudioGroup
//*******************************************************************
class AudioGroup final {
public:
  static constexpr auto BGM = 0;
  static constexpr auto SE = 1;

private:
  float mVolumeRate{100}; // 0~100
  Box<ma_sound_group, decltype(&ma_sound_group_uninit)> mGroup{nullptr, ma_sound_group_uninit};

public:
  bool initialize(ma_engine *engine);

  void setVolumeRate(float rate);

  float getVolumeRate() const { return mVolumeRate; }

  ma_sound_group *getGroup() const { return mGroup.get(); }
};

//*******************************************************************
// AudioSourceData
//*******************************************************************
struct AudioSourceData {
  path_t path{};
  size_t pathHash{};

  AudioFileFormat format{AudioFileFormat::Unknown};
  uint64_t audioSize{}; // In bytes
  uint32_t channels{};
  uint32_t sampleRate{};

  void release();
};

//*******************************************************************
// AudioPlayer
//*******************************************************************
class AudioPlayer final {
  friend AudioManager;
  friend AudioManager::AudioThread;

public:
  struct PlayStyle {
    bool loop{};                // Loop enable
    int64_t loopStartSamples{}; // Loop start (in samples)
    int64_t loopEndSamples{};   // Loop end (in samples)
    float startTime{-1};        // Starting time (in seconds)
  };

  static constexpr auto FADE_DEFAULT = 20;

private:
  AudioManager &mManager;
  Mutex mMutex;

  path_t mPath{};
  size_t mPathHash{};

  Rc<AudioSourceData> mAudioSource;
  Rc<Stream> mFile;

  Box<ma_sound, decltype(&ma_sound_uninit)> mSound{nullptr, ma_sound_uninit};
  Box<ma_decoder, decltype(&ma_decoder_uninit)> mDecoder{nullptr, ma_decoder_uninit};

  bool isSoundInitialized() const { return mSound && mDecoder; }

  ma_uint32 mNativeSampleRate{};

  PlayStyle mPlayStyle{};

  bool mQueueDelete{};
  AtomicBool mFadeAndDelete;
  bool mAutoDelete{};           // Allows deletion when the sound ends
  AtomicF32 mVolumeRate{100.f}; // 0~100
  AtomicF32 mVolumeRateFadePerSec{0};

public:
  explicit AudioPlayer(AudioManager &manager);
  ~AudioPlayer();

  Mutex &getLock() { return mMutex; }

  void setAudioGroup(const AudioGroup &group) const;
  void setAudioGroup(int index);

  path_t &getPath() { return mPath; }

  size_t getPathHash() const { return mPathHash; }

  Rc<AudioSourceData> getAudioSource() { return mAudioSource; }

  bool play();
  bool pause();
  bool stop();

  bool isPlaying() const;

  void queueDelete() { mQueueDelete = true; }

  bool seek(float time);
  bool seek(usize sample);

  bool setVolumeRate(float rateVolume);
  float getVolumeRate() const;

  bool setPanRate(float panRate);

  void setFade(float rateVolumeFadePerSec);
  void setFadeDelete(float volumeFadePerSec);
  float getFadeVolumeRate() const;

  void setAutoDelete(const bool value = true) { mAutoDelete = value; }

  PlayStyle &getPlayStyle() { return mPlayStyle; }

  usize getPlaybackPosition() const;

  void setFrequency(uint32_t freq);
};
} // namespace danmakufu
