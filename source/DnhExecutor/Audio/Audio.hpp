#pragma once

#include "Assets/AssetManager.hpp"
#include "Utility/ImGuiLogWindow.hpp"

#include "Core/Thread.hpp"

#include "AudioGroup.hpp"
#include "AudioSource.hpp"

#include <miniaudio.h>

namespace danmakufu {
//*******************************************************************
// AudioManager (does not have AssetManager because it has miniaudio as its asset manager)
//*******************************************************************
class AudioManager final : public AssetManager<AudioSource>, public Singleton<AudioManager> {
  friend class Singleton;

public:
  class InfoPanel;

private:
  Box<ma_resource_manager, decltype(&ma_resource_manager_uninit)> mResManager{new ma_resource_manager,
                                                                              ma_resource_manager_uninit};
  Box<ma_engine, decltype(&ma_engine_uninit)> mEngine{new ma_engine, ma_engine_uninit};

  Mutex mMutex;

  HashMap<int, Box<AudioGroup>> mAudioGroups;

  Rc<InfoPanel> mInfoPanel;

  AudioManager();
  ~AudioManager() override;

  void createAudioGroup(int index);

public:
  Rc<AudioSource> source(const String &path);

  Rc<AudioSource> create(const String &path);
  Rc<AudioSource> createAsync(const String &path);

  AudioGroup *audioGroup(int index);
};

//*******************************************************************
// AudioManager::InfoPanel
//*******************************************************************
class AudioManager::InfoPanel final : public LogPanel {
  struct SourceDisplay {
    enum class Column : uint8_t {
      Address,
      Name,
      FullPath,
      Uses,
      Format,
      Size,
    };

    void *address;
    String fileName;
    String fullPath;
    long usageCount;
    AudioFileFormat format;
    uint64_t audioSize;
    uint32_t channels;
    uint32_t sampleRate;

    explicit SourceDisplay(const Rc<AudioSource> &data);

    static const ImGuiTableSortSpecs *imguiSortSpecs;
    static bool compare(const SourceDisplay &a, const SourceDisplay &b);
  };

  Vec<SourceDisplay> mDisplayList;

  AudioManager &mManager{instance()};

public:
  InfoPanel();

  void update() override;
  void processGui() override;
};
} // namespace danmakufu
