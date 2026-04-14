#include "Audio.hpp"

#include "Core/Path.hpp"

#include "Core/Exception.hpp"
#include "File/FileManager.hpp"

using namespace danmakufu;

//*******************************************************************
// Custom VFS callbacks for miniaudio
//*******************************************************************
ma_result (*onInfo)(ma_vfs *pVFS, ma_vfs_file file, ma_file_info *pInfo);
static ma_vfs_callbacks vfsCallbacks = {
  .onOpen =
    [](ma_vfs *, const char *pFilePath, const ma_uint32 openMode, ma_vfs_file *pFile) {
      if (openMode != MA_OPEN_MODE_READ) {
        return MA_NOT_IMPLEMENTED;
      }

      const FileManager &fileManager = FileManager::instance();
      Rc<Stream> *wrapper = new Rc(fileManager.getFileStream(pFilePath));

      *pFile = wrapper;
      return MA_SUCCESS;
    },
  .onOpenW =
    [](ma_vfs *pVFS, const wchar_t *pFilePath, const ma_uint32 openMode, ma_vfs_file *pFile) {
      // Death to Windows
      Array<char, 4096> utf8Path;
      std::wcstombs(utf8Path.data(), pFilePath, utf8Path.size());

      return vfsCallbacks.onOpen(pVFS, utf8Path.data(), openMode, pFile);
    },
  .onClose =
    [](ma_vfs *, const ma_vfs_file file) {
      const auto wrapper = static_cast<Rc<Stream> *>(file);
      delete wrapper;

      return MA_SUCCESS;
    },
  .onRead =
    [](ma_vfs *, const ma_vfs_file file, void *pDst, const size_t sizeInBytes, size_t *pBytesRead) {
      const auto stream = *static_cast<Rc<Stream> *>(file);
      *pBytesRead = stream->read(Span<byte>{static_cast<byte *>(pDst), sizeInBytes});

      return MA_SUCCESS;
    },
  .onWrite = nullptr,
  .onSeek =
    [](ma_vfs *, const ma_vfs_file file, const ma_int64 offset, const ma_seek_origin origin) {
      const auto stream = *static_cast<Rc<Stream> *>(file);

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

      stream->seek(offset, streamOrigin);
      return MA_SUCCESS;
    },
  .onTell =
    [](ma_vfs *, const ma_vfs_file file, ma_int64 *pCursor) {
      const auto stream = *static_cast<Rc<Stream> *>(file);
      *pCursor = stream->position();

      return MA_SUCCESS;
    },
  .onInfo =
    [](ma_vfs *, const ma_vfs_file file, ma_file_info *pInfo) {
      const auto stream = *static_cast<Rc<Stream> *>(file);
      pInfo->sizeInBytes = stream->length();

      return MA_SUCCESS;
    },
};

//*******************************************************************
// AudioManager
//*******************************************************************
AudioManager::AudioManager() {
  createAudioGroup(AudioGroup::BGM);
  createAudioGroup(AudioGroup::SE);

  DNH_LOG_DEBUG("AudioManager: Initializing");

  ma_resource_manager_config rmConfig = ma_resource_manager_config_init();
  rmConfig.pVFS = &vfsCallbacks;

  if (const ma_result result = ma_resource_manager_init(&rmConfig, mResManager.get()); result != MA_SUCCESS) {
    throw Exception(std::format("AudioManager: ma_resource_manager_init failure. [{}]", ma_result_description(result)));
  }

  ma_engine_config engineConfig = ma_engine_config_init();
  engineConfig.pResourceManager = mResManager.get();

  if (const ma_result result = ma_engine_init(&engineConfig, mEngine.get()); result != MA_SUCCESS) {
    throw Exception(std::format("AudioManager: ma_engine_init failure. [{}]", ma_result_description(result)));
  }

  // Initialize sound groups for each division
  createAudioGroup(AudioGroup::BGM);
  createAudioGroup(AudioGroup::SE);

  DNH_LOG_DEBUG("AudioManager: Initialized");
}

AudioManager::~AudioManager() {
  DNH_LOG_DEBUG("AudioManager: Finalizing");
  DNH_LOG_DEBUG("AudioManager: Finalized");
}

void AudioManager::createAudioGroup(const int index) {
  if (mAudioGroups.contains(index)) return;

  mAudioGroups.insert_or_assign(index, std::make_unique<AudioGroup>(mEngine.get()));
}

Rc<AudioSource> AudioManager::source(const String &path) { return fetchCache(path); }

Rc<AudioSource> AudioManager::create(const String &path) {
  Lock lock(this->lock());

  if (const auto src = source(path)) {
    return src;
  }

  return load<AudioSource::Loader>(path, mEngine.get(), false);
}

Rc<AudioSource> AudioManager::createAsync(const String &path) {
  Lock lock(this->lock());

  if (const auto src = source(path)) {
    return src;
  }

  return loadAsync<AudioSource::Loader>(path, mEngine.get(), true);
}

AudioGroup *AudioManager::audioGroup(const int index) {
  return findOptional(mAudioGroups, index)
    .transform([](const Box<AudioGroup> &group) { return group.get(); })
    .value_or(nullptr);
}

//*******************************************************************
// AudioManager::InfoPanel
//*******************************************************************
AudioManager::InfoPanel::InfoPanel() : LogPanel{"Sound"} {}

void AudioManager::InfoPanel::update() {
  auto assets = mManager.validAssets();
  mDisplayList.assign_range(assets | views::transform([](const Rc<AudioSource> &data) { return SourceDisplay(data); }));

  if (SourceDisplay::imguiSortSpecs) {
    if (mDisplayList.size() > 1) {
      ranges::sort(mDisplayList, SourceDisplay::compare);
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

void AudioManager::InfoPanel::processGui() {
  if (const float height = ImGui::GetContentRegionAvail().y - 16;
      ImGui::BeginChild("psound_child_table", ImVec2(0, height), 0, ImGuiWindowFlags_HorizontalScrollbar)) {
    constexpr ImGuiTableFlags flags = ImGuiTableFlags_Reorderable | ImGuiTableFlags_Resizable |
                                      ImGuiTableFlags_ScrollX | ImGuiTableFlags_ScrollY |
                                      ImGuiTableFlags_NoHostExtendX | ImGuiTableFlags_RowBg | ImGuiTableFlags_Sortable;

    if (ImGui::BeginTable("psound_table", 6, flags)) {
      ImGui::TableSetupScrollFreeze(0, 1);

      constexpr auto sortDef = ImGuiTableColumnFlags_DefaultSort;
      constexpr auto colFlags = ImGuiTableColumnFlags_WidthStretch;
      ImGui::TableSetupColumn("Address", sortDef, 0, +SourceDisplay::Column::Address);
      ImGui::TableSetupColumn("Name", colFlags | sortDef, 120, +SourceDisplay::Column::Name);
      ImGui::TableSetupColumn("Path", colFlags | sortDef, 200, +SourceDisplay::Column::FullPath);
      ImGui::TableSetupColumn("Uses", sortDef, 0, +SourceDisplay::Column::Uses);
      ImGui::TableSetupColumn("Size", colFlags | sortDef, 80, +SourceDisplay::Column::Size);
      ImGui::TableSetupColumn("Format", sortDef, 0, +SourceDisplay::Column::Format);

      ImGui::TableHeadersRow();

      if (ImGuiTableSortSpecs *specs = ImGui::TableGetSortSpecs()) {
        if (specs->SpecsDirty) {
          SourceDisplay::imguiSortSpecs = specs;
          if (mDisplayList.size() > 1) {
            ranges::sort(mDisplayList, SourceDisplay::compare);
          }
          specs->SpecsDirty = false;
        }
      }

      {
        ImGui::PushFont(nullptr, 15);
#define SETCOL_FORMAT(f, s)                                                                                            \
  ImGui::TableNextColumn();                                                                                            \
  ImGui::Text(f, s);

#define SETCOL(s)                                                                                                      \
  ImGui::TableNextColumn();                                                                                            \
  ImGui::TextUnformatted((s).c_str());

        ImGuiListClipper clipper;
        clipper.Begin(static_cast<int>(mDisplayList.size()));
        while (clipper.Step()) {
          for (int i = clipper.DisplayStart; i < clipper.DisplayEnd; ++i) {
            const SourceDisplay &item = mDisplayList.at(i);

            ImGui::TableNextRow();

            SETCOL_FORMAT("%p", item.address);

            SETCOL(item.fileName);
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", item.fileName.c_str());

            SETCOL(item.fullPath);
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", item.fullPath.c_str());

            SETCOL_FORMAT("%ld", item.usageCount);

            SETCOL_FORMAT("%llu KB", item.audioSize / 1024U);
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("%llu", item.audioSize);

            ImGui::TableSetColumnIndex(5);
            ImGui::TextUnformatted(audioFormatToString(item.format));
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
      }

      ImGui::EndTable();
    }
  }
  ImGui::EndChild();
}

AudioManager::InfoPanel::SourceDisplay::SourceDisplay(const Rc<AudioSource> &data)
    : address{data.get()}, fileName{Path::fileName(data->name())}, fullPath{data->name()},
      usageCount{data.use_count() - 1}, format{data->format()},
      audioSize{data->lengthSamples() * data->channels() * data->bytesPerSample()}, channels{data->channels()},
      sampleRate{data->sampleRate()} {}

const ImGuiTableSortSpecs *AudioManager::InfoPanel::SourceDisplay::imguiSortSpecs = nullptr;

bool AudioManager::InfoPanel::SourceDisplay::compare(const SourceDisplay &a, const SourceDisplay &b) {
  for (int i = 0; i < imguiSortSpecs->SpecsCount; ++i) {
    const ImGuiTableColumnSortSpecs &spec = imguiSortSpecs->Specs[i];
    std::strong_ordering rcmp = std::strong_ordering::equal;

    switch (static_cast<Column>(spec.ColumnUserID)) {
    case Column::Address:
      rcmp = a.address <=> b.address;
      break;
    case Column::Name:
      rcmp = a.fileName <=> b.fileName;
      break;
    case Column::FullPath:
      rcmp = a.fullPath <=> b.fullPath;
      break;
    case Column::Uses:
      rcmp = a.usageCount <=> b.usageCount;
      break;
    case Column::Format:
      rcmp = +a.format <=> +b.format;
      break;
    case Column::Size:
      rcmp = a.audioSize <=> b.audioSize;
      break;
    default:
      break;
    }

    if (rcmp != 0) {
      if (spec.SortDirection == ImGuiSortDirection_Ascending) {
        return rcmp < 0;
      }
      return rcmp > 0;
    }
  }

  // Final fallback
  return a.address < b.address;
}
