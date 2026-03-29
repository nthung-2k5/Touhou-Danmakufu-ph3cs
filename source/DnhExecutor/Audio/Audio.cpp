#include "Audio.hpp"

#include "Core/Path.hpp"
#include "Utility/System.hpp"

#include "File/FileManager.hpp"
#include <Core/Exception.hpp>

using namespace danmakufu;

//*******************************************************************
// Custom file-reader decoder callbacks for miniaudio
//*******************************************************************
static ma_result _MaReaderRead(ma_decoder *pDecoder, void *pBufferOut, size_t bytesToRead, size_t *pBytesRead) {
  auto *stream = static_cast<Stream *>(pDecoder->pUserData);
  *pBytesRead = stream->read({static_cast<byte *>(pBufferOut), bytesToRead});
  return MA_SUCCESS;
}

static ma_result _MaReaderSeek(ma_decoder *pDecoder, const ma_int64 byteOffset, const ma_seek_origin origin) {
  auto *stream = static_cast<Stream *>(pDecoder->pUserData);

  SeekOrigin streamOrigin{};
  switch (origin) {
  case ma_seek_origin_start:
    streamOrigin = SeekOrigin::Begin;
    break;
  case ma_seek_origin_current:
    streamOrigin = SeekOrigin::Current;
    break;
  case ma_seek_origin_end:
    streamOrigin = SeekOrigin::End;
    break;
  default:
    std::unreachable();
  }

  stream->seek(byteOffset, streamOrigin);
  return MA_SUCCESS;
}

//*******************************************************************
// AudioManager
//*******************************************************************
AudioManager::AudioManager() {
  createAudioDivision(AudioGroup::BGM);
  createAudioDivision(AudioGroup::SE);

  DNH_LOG_DEBUG("AudioManager: Initializing");

  mEngine.reset(new ma_engine);
  if (const ma_result result = ma_engine_init(nullptr, mEngine.get()); result != MA_SUCCESS) {
    throw Exception(std::format("AudioManager: ma_engine_init failure. [{}]", result));
  }

  // Initialize sound groups for each division
  for (const auto &group : mGroupMap | views::values) {
    group->initialize(mEngine.get());
  }

  // Audio manager thread manages fade, deletion, and the LogWindow Sound panel
  mAudioThread.reset(new AudioThread(*this));
  mAudioThread->start();

  DNH_LOG_DEBUG("AudioManager: Initialized");
}

AudioManager::~AudioManager() {
  DNH_LOG_DEBUG("AudioManager: Finalizing");

  if (mAudioThread) {
    mAudioThread->stop();
    mAudioThread->join();
  }

  this->clear();

  panelInfo_ = nullptr;
  DNH_LOG_DEBUG("AudioManager: Finalized");
}

void AudioManager::clear() {
  try {
    Lock lock(mMutex);

    ranges::for_each(mManagedPlayerList | views::filter([](const auto &p) { return p != nullptr; }),
                     [](const Rc<AudioPlayer> &p) { p->stop(); });

    mAudioSourceMap.clear();
  } catch (...) {
  }
}

Rc<AudioSourceData> AudioManager::getAudioSource(const String &path, const bool create) {
  Rc<AudioSourceData> res;
  try {
    Lock lock(mMutex);

    if (const auto itr = mAudioSourceMap.find(path); itr != mAudioSourceMap.end()) {
      res = itr->second;
    } else if (create) {
      res = createAudioSource(path);
    }
  } catch (...) {
  }

  return res;
}

Rc<AudioSourceData> AudioManager::createAudioSource(const path_t &path) {
  FileManager &fileManager = FileManager::instance();

  Rc<AudioSourceData> res;

  path = Path::getCanonical(path);
  path_t pathReduce = Path::ReduceModuleDirectory(path);
  try {
    const Rc<Stream> reader = fileManager.getFileStream(path);
    if (!reader) {
      throw Exception::FileNotFound(path);
    }

    const size_t sizeFile = reader->length();
    if (sizeFile <= 64) throw Exception("Audio file invalid.");

    Array<byte, 4> header;
    reader->read(header);

    const Str headerView{reinterpret_cast<const char *>(header.data()), header.size()};

    auto format = AudioFileFormat::Unknown;
    if (headerView == "RIFF") {
      format = AudioFileFormat::Wave;
    } else if (headerView == "OggS") {
      format = AudioFileFormat::Ogg;
    } else if (headerView == "fLaC") {
      format = AudioFileFormat::Flac;
    } else if (headerView.starts_with("ID3") || (header.at(0) == 0xFF && (header.at(1) & 0xE0) == 0xE0)) {
      format = AudioFileFormat::MP3;
    }

    if (format == AudioFileFormat::Unknown) throw Exception("Unsupported audio format.");

    res = std::make_shared<AudioSourceData>();
    res->path = path;
    res->pathHash = fs::hash_value(path);
    res->format = format;
    res->audioSize = sizeFile; // Will be updated to PCM bytes in createPlayer
    res->channels = 0;
    res->sampleRate = 0;

    {
      Lock lock(mMutex);
      mAudioSourceMap[path] = res;
    }

    DNH_LOG_DEBUG("AudioManager: Audio loaded [{}]", pathReduce);
  } catch (Exception &e) {
    res = nullptr;
    DNH_LOG_DEBUG("AudioManager: Audio load failed [{}]\r\n\t{}", pathReduce, e.what());
  }

  return res;
}

Rc<AudioPlayer> AudioManager::createPlayer(const Rc<AudioSourceData> &source) {
  if (source == nullptr) return nullptr;

  const path_t &path = source->path;
  String pathReduce = Path::ReduceModuleDirectory(path);

  Rc<AudioPlayer> res;

  try {
    FileManager &fileManager = FileManager::instance();
    const Rc<Stream> reader = fileManager.getFileStream(path);

    if (!reader) {
      throw Exception::FileNotFound(path);
    }

    res = std::make_shared<AudioPlayer>(*this);

    // Initialize decoder using our custom file-reader callbacks
    const ma_decoder_config decoderConfig = ma_decoder_config_init_default();
    ma_result result = ma_decoder_init(_MaReaderRead, _MaReaderSeek, reader.get(), &decoderConfig, res->mDecoder.get());
    if (result != MA_SUCCESS) throw Exception("ma_decoder_init failure");

    res->mNativeSampleRate = res->mDecoder->outputSampleRate;

    // Update source metadata (populated on first player creation for this source)
    if (source->channels == 0) {
      source->channels = res->mDecoder->outputChannels;
      source->sampleRate = res->mDecoder->outputSampleRate;

      ma_uint64 totalFrames = 0;
      if (ma_decoder_get_length_in_pcm_frames(res->mDecoder.get(), &totalFrames) == MA_SUCCESS && totalFrames > 0) {
        source->audioSize = totalFrames * source->channels * sizeof(uint16_t);
      }
    }

    // Use streaming for Ogg/FLAC/MP3 or large files; decode into memory for small WAV
    ma_uint32 flags = MA_SOUND_FLAG_NO_SPATIALIZATION;
    const bool stream = source->format != AudioFileFormat::Wave || source->audioSize > 1024ULL * 1024ULL;
    flags |= stream ? MA_SOUND_FLAG_STREAM : MA_SOUND_FLAG_DECODE;

    // Get the sound group from the default group (will be overridden by setAudioGroup)
    result = ma_sound_init_from_data_source(mEngine.get(), &res->mDecoder, flags, nullptr, res->mSound.get());
    if (result != MA_SUCCESS) {
      throw Exception("ma_sound_init_from_data_source failure");
    }

    res->mFile = reader;
    res->mPath = path;
    res->mPathHash = fs::hash_value(path);
    res->mAudioSource = source;

    {
      Lock lock(mMutex);
      mManagedPlayerList.push_back(res);
    }
  } catch (Exception &e) {
    res = nullptr;
    Log::Debug() << std::format("AudioManager: Sound player create failed [{}]\r\n\t{}", pathReduce, e.what());
  }
  return res;
}

Rc<AudioPlayer> AudioManager::getPlayer(const String &path) {
  Rc<AudioPlayer> res;
  {
    Lock lock(mMutex);

    const size_t hash = fs::hash_value(path);

    const auto itr = ranges::find_if(
        mManagedPlayerList, [hash](const Rc<AudioPlayer> &player) { return player && player->getPathHash() == hash; });
    res = itr != mManagedPlayerList.end() ? *itr : nullptr;
  }
  return res;
}

AudioGroup *AudioManager::createAudioDivision(int index) {
  if (const auto itr = mGroupMap.find(index); itr != mGroupMap.end()) return itr->second.get();

  auto [itr, ok] = mGroupMap.emplace(index, std::make_unique<AudioGroup>());
  return itr->second.get();
}

AudioGroup *AudioManager::getAudioGroup(const int index) {
  const auto itr = mGroupMap.find(index);
  return itr != mGroupMap.end() ? itr->second.get() : nullptr;
}

void AudioManager::setFadeDeleteAll() {
  try {
    Lock lock(mMutex);

    ranges::for_each(mManagedPlayerList | views::filter([](const auto &p) { return p != nullptr; }),
                     [](const Rc<AudioPlayer> &p) { p->setFadeDelete(AudioPlayer::FADE_DEFAULT); });
  } catch (...) {
  }
}

// AudioManager::AudioThread
void AudioManager::AudioThread::run(const std::stop_token token) {
  while (!token.stop_requested()) {
    mCurrentTime = System::getCpuTimeCount();

    {
      Lock lock(mManager.mMutex);
      fade();
      arrange();
    }

    if (mManager.panelInfo_ != nullptr && !token.stop_requested()) mManager.panelInfo_->Update(manager);

    mPreviousTime = mCurrentTime;
    std::this_thread::sleep_for(stdch::milliseconds(100));
  }
}

void AudioManager::AudioThread::arrange() {
  {
    auto &playerList = mManager.mManagedPlayerList;
    for (auto itr = playerList.begin(); itr != playerList.end();) {
      AudioPlayer *player = itr->get();
      if (player == nullptr) {
        itr = playerList.erase(itr);
        continue;
      }

      const bool isPlaying = player->isPlaying();
      bool shouldDelete = player->mQueueDelete || (player->mAutoDelete && !isPlaying);
      if (!shouldDelete && itr->use_count() == 1) {
        shouldDelete = !isPlaying;
      }

      if (shouldDelete) {
        player->stop();
        itr = playerList.erase(itr);
      } else {
        ++itr;
      }
    }
  }

  {
    auto &sourceMap = mManager.mAudioSourceMap;
    for (auto itr = sourceMap.begin(); itr != sourceMap.end();) {
      Rc<AudioSourceData> source = itr->second;
      if (source == nullptr) {
        itr = sourceMap.erase(itr);
        continue;
      }

      if (source.use_count() == 2) {
        Logger::WriteTop(
            std::format("AudioManager: Released data [{}]", Path::ReduceModuleDirectory(source->path).c_str()));
        itr = sourceMap.erase(itr);
      } else {
        ++itr;
      }
    }
  }
}

void AudioManager::AudioThread::fade() const {
  const uint64_t timeGap = mCurrentTime - mPreviousTime;

  auto &listPlayer = mManager.mManagedPlayerList;
  ranges::for_each(listPlayer | views::filter([](const auto &p) { return p && p->getFadeVolumeRate() != 0; }),
                   [timeGap](const Rc<AudioPlayer> &player) {
                     float fadeRate = player->getFadeVolumeRate();
                     float volumeRate = player->getVolumeRate();
                     fadeRate *= static_cast<float>(timeGap) / 1000.f;
                     volumeRate += fadeRate;
                     player->setVolumeRate(volumeRate);

                     if (volumeRate <= 0 && player->mFadeAndDelete) {
                       player->stop();
                       player->queueDelete();
                     }
                   });
}

//*******************************************************************
// SoundInfoPanel
//*******************************************************************
SoundInfoPanel::SoundInfoPanel() {}

void SoundInfoPanel::update(AudioManager *manager) {
  if (manager == nullptr) {
    mDisplayList.clear();
    return;
  }

  Lock lock(Logger::GetTop()->GetLock());

  auto &mapData = manager->mAudioSourceMap;
  mDisplayList.resize(mapData.size());

  int iTex = 0;
  for (auto &[path, data] : mapData) {
    const int countRef = data.use_count();

    String fileName = Path::GetFileName(path);
    String pathReduce = Path::ReduceModuleDirectory(path);

    SoundDisplay displayData = {
        (uintptr_t)data.get(),
        StringUtility::FromAddress((uintptr_t)data.get()),
        STR_MULTI(fileName),
        STR_MULTI(pathReduce),
        countRef,
        data->format,
        data->audioSize,
        data->channels,
        data->sampleRate,
    };

    mDisplayList[iTex++] = displayData;
  }

  if (SoundDisplay::imguiSortSpecs) {
    if (mDisplayList.size() > 1) {
      ranges::sort(mDisplayList, SoundDisplay::compare);
    }
  }
}

static constexpr const char *audioFormatToString(const AudioFileFormat format) {
  switch (format) {
  case AudioFileFormat::Wave:
    return "wave";
  case AudioFileFormat::Ogg:
    return "ogg";
  case AudioFileFormat::MP3:
    return "mp3";
  case AudioFileFormat::Flac:
    return "flac";
  default:
    return "unknown";
  }
}

void SoundInfoPanel::processGui() {
  if (const float height = ImGui::GetContentRegionAvail().y - 16;
      ImGui::BeginChild("psound_child_table", ImVec2(0, height), 0, ImGuiWindowFlags_HorizontalScrollbar)) {
    constexpr ImGuiTableFlags flags = ImGuiTableFlags_Reorderable | ImGuiTableFlags_Resizable |
                                      ImGuiTableFlags_ScrollX | ImGuiTableFlags_ScrollY |
                                      ImGuiTableFlags_NoHostExtendX | ImGuiTableFlags_RowBg | ImGuiTableFlags_Sortable;

    if (ImGui::BeginTable("psound_table", 6, flags)) {
      ImGui::TableSetupScrollFreeze(0, 1);

      constexpr auto sortDef = ImGuiTableColumnFlags_DefaultSort;
      constexpr auto sortNone = ImGuiTableColumnFlags_NoSort;
      constexpr auto colFlags = ImGuiTableColumnFlags_WidthStretch;
      ImGui::TableSetupColumn("Address", sortDef, 0, +SoundDisplay::Column::Address);
      ImGui::TableSetupColumn("Name", colFlags | sortDef, 120, +SoundDisplay::Column::Name);
      ImGui::TableSetupColumn("Path", colFlags | sortDef, 200, +SoundDisplay::Column::FullPath);
      ImGui::TableSetupColumn("Uses", sortDef, 0, +SoundDisplay::Column::Uses);
      ImGui::TableSetupColumn("Size", colFlags | sortDef, 80, +SoundDisplay::Column::Size);
      ImGui::TableSetupColumn("Format", sortDef, 0, +SoundDisplay::Column::Format);

      ImGui::TableHeadersRow();

      if (ImGuiTableSortSpecs *specs = ImGui::TableGetSortSpecs()) {
        if (specs->SpecsDirty) {
          SoundDisplay::imguiSortSpecs = specs;
          if (mDisplayList.size() > 1) {
            ranges::sort(mDisplayList, SoundDisplay::compare);
          }
          specs->SpecsDirty = false;
        }
      }

      {
        ImGui::PushFont(nullptr, 15);

#define _SETCOL(_i, _s)                                                                                                \
  ImGui::TableSetColumnIndex(_i);                                                                                      \
  ImGui::Text((_s).c_str());

        ImGuiListClipper clipper;
        clipper.Begin(mDisplayList.size());
        while (clipper.Step()) {
          for (size_t i = clipper.DisplayStart; i < clipper.DisplayEnd; ++i) {
            const SoundDisplay &item = mDisplayList[i];

            ImGui::TableNextRow();

            _SETCOL(0, item.strAddress);

            _SETCOL(1, item.fileName);
            if (ImGui::IsItemHovered()) ImGui::SetTooltip(item.fileName.c_str());

            _SETCOL(2, item.fullPath);
            if (ImGui::IsItemHovered()) ImGui::SetTooltip(item.fullPath.c_str());

            _SETCOL(3, std::to_string(item.countRef));

            _SETCOL(4, std::format("{} KB", item.audioSize / 1024U));
            if (ImGui::IsItemHovered()) ImGui::SetTooltip(std::to_string(item.audioSize).c_str());

            ImGui::TableSetColumnIndex(5);
            ImGui::Text(audioFormatToString(item.format));
            if (ImGui::IsItemHovered()) {
              ImGui::BeginTooltipEx(ImGuiTooltipFlags_OverridePrevious, ImGuiWindowFlags_None);
              if (item.channels > 0 && item.sampleRate > 0)
                ImGui::Text("%u Hz, %u ch", item.sampleRate, item.channels);
              else
                ImGui::Text("(metadata pending)");
              ImGui::EndTooltip();
            }
          }
        }

        ImGui::PopFont();

#undef _SETCOL
      }

      ImGui::EndTable();
    }
  }
  ImGui::EndChild();
}

const ImGuiTableSortSpecs *SoundInfoPanel::SoundDisplay::imguiSortSpecs = nullptr;

bool SoundInfoPanel::SoundDisplay::compare(const SoundDisplay &a, const SoundDisplay &b) {
  for (int i = 0; i < imguiSortSpecs->SpecsCount; ++i) {
    const ImGuiTableColumnSortSpecs &spec = imguiSortSpecs->Specs[i];
    std::strong_ordering res = std::strong_ordering::equal;

    switch (static_cast<Column>(spec.ColumnUserID)) {
    case Column::Address:
      res = a.address <=> b.address;
      break;
    case Column::Name:
      res = a.fileName <=> b.fileName;
      break;
    case Column::FullPath:
      res = a.fullPath <=> b.fullPath;
      break;
    case Column::Uses:
      res = a.countRef <=> b.countRef;
      break;
    case Column::Format:
      res = static_cast<int>(a.format) <=> static_cast<int>(b.format);
      break;
    case Column::Size:
      res = a.audioSize <=> b.audioSize;
      break;
    default:
      break;
    }

    if (res != 0) {
      // If Ascending, we want true if res < 0 (a < b)
      // If Descending, we want true if res > 0 (a > b)
      return spec.SortDirection == ImGuiSortDirection_Ascending ? res < 0 : res > 0;
    }
  }

  // Fallback tie-breaker
  return a.address < b.address;
}

//*******************************************************************
// AudioGroup
//*******************************************************************
bool AudioGroup::initialize(ma_engine *engine) {
  mGroup.reset(new ma_sound_group);
  if (ma_sound_group_init(engine, 0, nullptr, mGroup.get()) != MA_SUCCESS) return false;

  // Apply current volume
  setVolumeRate(mVolumeRate);
  return true;
}

void AudioGroup::setVolumeRate(const float rate) {
  mVolumeRate = rate;
  if (mGroup) ma_sound_group_set_volume(mGroup.get(), rate / 100.f);
}

//*******************************************************************
// AudioSourceData
//*******************************************************************
void AudioSourceData::release() {
  format = AudioFileFormat::Unknown;
  audioSize = 0;
  channels = 0;
  sampleRate = 0;
}

//*******************************************************************
// AudioPlayer
//*******************************************************************
AudioPlayer::AudioPlayer(AudioManager &manager) : mManager{manager} {}

AudioPlayer::~AudioPlayer() = default;

void AudioPlayer::setAudioGroup(const AudioGroup &group) const {
  ma_node_detach_output_bus(mSound.get(), 0);
  ma_node_attach_output_bus(mSound.get(), 0, group.getGroup(), 0);
}

void AudioPlayer::setAudioGroup(const int index) {
  Lock lock(mMutex);
  if (const AudioGroup *group = mManager.getAudioGroup(index)) setAudioGroup(*group);
}

bool AudioPlayer::play() {
  if (!isSoundInitialized()) return false;

  if (mFadeAndDelete.load(memory_order::acquire)) setVolumeRate(100);
  mFadeAndDelete.store(false, memory_order::release);
  setFade(0);

  ma_sound_set_looping(mSound.get(), mPlayStyle.loop ? MA_TRUE : MA_FALSE);

  {
    Lock lock(mMutex);
    if (mPlayStyle.loop) {
      const ma_uint64 loopStart = mPlayStyle.loopEndSamples;
      const ma_uint64 loopEnd = std::max(static_cast<uint64_t>(mPlayStyle.loopEndSamples), 0ULL);
      ma_data_source_set_loop_point_in_pcm_frames(ma_sound_get_data_source(mSound.get()), loopStart, loopEnd);
    }
  }

  ma_sound_start(mSound.get());
  return true;
}

bool AudioPlayer::pause() {
  if (!isSoundInitialized()) return false;
  ma_sound_stop(mSound.get());
  return true;
}

bool AudioPlayer::stop() {
  if (!isSoundInitialized()) return false;
  {
    Lock lock(mMutex);
    ma_sound_stop(mSound.get());
    ma_sound_seek_to_pcm_frame(mSound.get(),
                               static_cast<usize>(std::max(0.f, mPlayStyle.startTime) * mNativeSampleRate));
  }
  return true;
}

bool AudioPlayer::isPlaying() const { return isSoundInitialized() && ma_sound_is_playing(mSound.get()) != 0U; }

bool AudioPlayer::seek(const float time) {
  if (!isSoundInitialized()) return false;
  ma_sound_seek_to_second(mSound.get(), time);
  return true;
}

bool AudioPlayer::seek(const usize sample) {
  if (!isSoundInitialized()) return false;
  ma_sound_seek_to_pcm_frame(mSound.get(), sample);
  return true;
}

float AudioPlayer::getVolumeRate() const { return mVolumeRate; }

bool AudioPlayer::setVolumeRate(const float rateVolume) {
  mVolumeRate.store(std::clamp(rateVolume, 0.f, 100.f), memory_order::release);

  if (isSoundInitialized()) {
    ma_sound_set_volume(mSound.get(), mVolumeRate.load(memory_order::acquire) / 100.f);
  }

  return true;
}

bool AudioPlayer::setPanRate(float panRate) {
  if (isSoundInitialized()) {
    panRate = std::clamp(panRate, -100.f, 100.f);
    ma_sound_set_pan(mSound.get(), panRate / 100.f);
  }
  return true;
}

float AudioPlayer::getFadeVolumeRate() const { return mVolumeRateFadePerSec.load(memory_order::acquire); }

void AudioPlayer::setFade(const float rateVolumeFadePerSec) {
  mVolumeRateFadePerSec.store(rateVolumeFadePerSec, memory_order::release);
}

void AudioPlayer::setFadeDelete(const float volumeFadePerSec) {
  Lock lock(mMutex);
  mFadeAndDelete = true;
  setFade(volumeFadePerSec);
}

usize AudioPlayer::getPlaybackPosition() const {
  if (!isSoundInitialized()) return 0;
  ma_uint64 cursor = 0;
  ma_sound_get_cursor_in_pcm_frames(mSound.get(), &cursor);
  return cursor;
}

void AudioPlayer::setFrequency(const uint32_t freq) {
  if (!isSoundInitialized() || mNativeSampleRate == 0) return;
  ma_sound_set_pitch(mSound.get(), static_cast<float>(freq) / static_cast<float>(mNativeSampleRate));
}
