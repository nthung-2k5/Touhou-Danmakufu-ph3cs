#include "MainWindow.hpp"

#include "Archive/FileArchiver.hpp"
#include "Constant.hpp"

#include <Core/Exception.hpp>
#include <Core/Path.hpp>

#include <Version.hpp>

using namespace danmakufu;

static const String FILE_ARCHIVER_VERSION_STRING = String(WINDOW_TITLE) + " " + String(DNH_VERSION);

//*******************************************************************
// FileEntryInfo
//*******************************************************************
void FileEntryInfo::sort() {
  // < operator
  children.sort([](const Box<FileEntryInfo> &left, const Box<FileEntryInfo> &right) {
    if (left->isDirectory != right->isDirectory) return left->isDirectory;
    if (left->isDirectory) {
      // Both are directories
      return left->path < right->path;
    }
    // Both are files
    return left->displayName < right->displayName;
  });

  ranges::for_each(children | views::filter([](const Box<FileEntryInfo> &child) { return child->isDirectory; }),
                   [](const Box<FileEntryInfo> &child) { child->sort(); });
}

//*******************************************************************
// MainWindow
//*******************************************************************
MainWindow::~MainWindow() { saveEnvironment(); }

MainWindow::MainWindow()
    : DnhImGuiWindow{{.title = FILE_ARCHIVER_VERSION_STRING,
                      .width = 800,
                      .height = 600,
                      .minWidth = 280,
                      .minHeight = 240,
                      .maxWidth = None,
                      .maxHeight = None,
                      .resizable = true}} {
  setImGuiStyle(1);

  for (auto size : {8, 14, 16, 20, 24}) {
    const String key = std::format("Arial{}", size);
    addUserFont(ImGuiAddFont(key, "Arial", size));
  }

  for (auto size : {18, 20}) {
    String key = std::format("Arial{}_Ex", size);
    addUserFont(ImGuiAddFont(key, "Arial", size,
                             {
                                 {0x0020, 0x00FF}, // ASCII
                                 {0x2190, 0x2199}, // Arrows
                             }));
  }

  DnhImGuiWindow::resetFont();
  moveWindowCenter();

  for (auto size : {8, 16, 24}) {
    const String key = std::format("Arial{}", size);
    addUserFont(ImGuiAddFont(key, "Arial", size));
  }

  DnhImGuiWindow::resetFont();
}

void MainWindow::loadEnvironment() {
  const path_t path = Path::getModuleDirectory() / PathEnvironment;

  FileInputStream file(path);
  if (!file.isOpen()) return;

  BinaryReader reader(file);
  String dummy;
  reader >> dummy;
  mPathSaveBaseDir = dummy;

  dummy.clear();
  reader >> dummy;
  mArchiveSavePath = dummy;
}

void MainWindow::saveEnvironment() const {
  const path_t path = Path::getModuleDirectory() / PathEnvironment;

  FileOutputStream file(path);
  if (!file.isOpen()) return;

  BinaryWriter writer(file);

  writer << mPathSaveBaseDir.string() << mArchiveSavePath.string();
}

void MainWindow::setImGuiStyle(const float scale) {
  ImGuiStyle style;
  ImGui::StyleColorsLight(&style);

  style.ChildBorderSize = style.FrameBorderSize = style.PopupBorderSize = style.TabBorderSize = style.WindowBorderSize =
      1.0f;
  style.ChildRounding = style.FrameRounding = style.GrabRounding = style.PopupRounding = style.ScrollbarRounding =
      style.TabRounding = style.WindowRounding = 0.0f;
  // style.ScaleAllSizes(scale);

  style.Colors[ImGuiCol_Button] = ImVec4(0.73f, 0.73f, 0.73f, 0.40f);
  style.Colors[ImGuiCol_ButtonHovered] = ImVec4(0.62f, 0.80f, 1.00f, 1.00f);
  style.Colors[ImGuiCol_ButtonActive] = ImVec4(0.06f, 0.53f, 0.98f, 1.00f);

  DnhImGuiWindow::setImGuiStyle(style);
}

void MainWindow::processGui() {
  const ImGuiViewport *viewport = ImGui::GetMainViewport();

  constexpr ImGuiWindowFlags flags =
      ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings;
  ImGui::SetNextWindowPos(viewport->WorkPos);
  ImGui::SetNextWindowSize(viewport->WorkSize);

  static bool helpPopup = false;
  static bool versionPopup = false;

  ImGui::PushFont(mFontMap["Arial16"]);

  const bool archiveInProgress = mArchiverWorkThread != nullptr;

  if (ImGui::Begin("MainWindow", nullptr, flags)) {
    if (archiveInProgress) ImGui::BeginDisabled();
    {
      if (ImGui::BeginMainMenuBar()) {
        if (ImGui::BeginMenu("File")) {
          if (ImGui::MenuItem("Open Folder", "Ctrl+O")) {
            addFileFromDialog();
          }
          ImGui::Separator();
          if (ImGui::MenuItem("Exit", "Alt+F4")) {
            quit();
          }
          ImGui::EndMenu();
        }
        ImGui::Separator();
        if (ImGui::BeginMenu("Help")) {
          if (ImGui::MenuItem("How to Use", "Ctrl+H")) {
            helpPopup = true;
          }
          if (ImGui::MenuItem("Version", "Ctrl+V")) {
            versionPopup = true;
          }
          ImGui::EndMenu();
        }
        ImGui::Separator();
        ImGui::EndMainMenuBar();
      }

      // WinAPI MessageBox would've been easier, but this looks way cooler

      // A workaround as BeginPopupModal doesn't work inside BeginMainMenuBar
      auto createPopup = [&](bool *requestPopup, const char *title, const Action<> &cbDisplay,
                             const Option<float> widthOverride = None) {
        const float popupSize = viewport->WorkSize.x * 0.75f;

        if (*requestPopup) {
          ImGui::OpenPopup(title);
          *requestPopup = false;
        }

        const ImVec2 center = ImGui::GetMainViewport()->GetCenter();
        ImGui::SetNextWindowSize(ImVec2(widthOverride.value_or(popupSize), 0), ImGuiCond_Appearing);
        ImGui::SetNextWindowPos(center, ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
        if (ImGui::BeginPopupModal(title, nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
          cbDisplay();

          const float available = ImGui::GetContentRegionAvail().x;
          constexpr float buttonWidth = 120.0f;
          ImGui::SetCursorPosX(ImGui::GetCursorPosX() + (available - buttonWidth) * 0.5f);

          ImGui::SetItemDefaultFocus();
          if (ImGui::Button("Close", ImVec2(buttonWidth, 0))) ImGui::CloseCurrentPopup();

          ImGui::EndPopup();
        }
      };

      createPopup(&helpPopup, "Help", [] {
        ImGui::TextWrapped(
            "Select the base directory with the \"Add\" button. All files in the directory will be added.\n"
            "Toggle file/directory inclusion with the checkboxes.\n"
            "To rescan the directory for file changes without having to browse again, use the \"Rescan\" button.\n"
            "To clear all files, use the \"Clear\" button.\n"
            "To start archiving the selected files, use the \"Start Archive\" button.",
            "Help");
      });
      createPopup(&versionPopup, "Version", [] { ImGui::TextUnformatted(FILE_ARCHIVER_VERSION_STRING.c_str()); }, 0);
    }

    {
      const float ht = ImGui::GetContentRegionAvail().y - 60;

      {
        constexpr ImGuiWindowFlags windowFlags = ImGuiWindowFlags_None | ImGuiWindowFlags_MenuBar;
        ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, 5.0f);

        if (const ImVec2 size(ImGui::GetContentRegionAvail().x - 120, ht);
            ImGui::BeginChild("ChildW_FileTreeView", size, ImGuiChildFlags_Borders, windowFlags)) {
          if (ImGui::BeginMenuBar()) {
            ImGui::Text("Files");
            ImGui::EndMenuBar();
          }
          processFileTree();
        }
        ImGui::EndChild();
        ImGui::PopStyleVar();
      }

      ImGui::SameLine();

      {
        constexpr ImGuiWindowFlags windowFlags = ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse;
        ImGui::BeginChild("ChildW_SideButtons", ImVec2(0, ht), ImGuiChildFlags_None, windowFlags);

        const float availW = ImGui::GetContentRegionAvail().x;
        const ImVec2 size(availW, 0);

        if (ImGui::Button("Open Folder", size)) {
          addFileFromDialog();
        }

        const bool disabled = mBasePath.empty();

        if (disabled) ImGui::BeginDisabled();
        if (ImGui::Button("Rescan", size)) {
          if (!mBasePath.empty()) addFilesInDirectory(mBasePath);
        }
        if (ImGui::Button("Clear", size)) {
          mBasePath = "";
          removeAllFiles();
        }
        if (disabled) ImGui::EndDisabled();

        ImGui::EndChild();
      }
    }

    {
      ImGui::Dummy(ImVec2(0, 8));

      ImGui::PushFont(mFontMap["Arial24"]);

      Func<size_t, const Box<FileEntryInfo> &> countIncluded = [&](const Box<FileEntryInfo> &entry) -> size_t {
        if (!entry->isDirectory && entry->included) return 1;
        size_t res = 0;
        for (auto &child : entry->children) {
          res += countIncluded(child);
        }
        return res;
      };

      const size_t total = mDirectoryRootNode ? countIncluded(mDirectoryRootNode) : 0;

      if (total == 0) ImGui::BeginDisabled();
      if (ImGui::Button("Start Archive", ImVec2(0, 36))) {
        startArchive();
      }
      if (total == 0) ImGui::EndDisabled();

      ImGui::PopFont();
    }
  }
  if (archiveInProgress) {
    ImGui::EndDisabled();

    const char *title = mArchiverWorkThread->getStatus() == WorkerThread::Status::RUN ? "Archiving..." : "Finished";
    const float popupSize = viewport->WorkSize.x * 0.75f;

    ImGui::OpenPopup(title);

    const ImVec2 center = ImGui::GetMainViewport()->GetCenter();
    ImGui::SetNextWindowSize(ImVec2(popupSize, 0), ImGuiCond_Always);
    ImGui::SetNextWindowPos(center, ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
    if (ImGui::BeginPopupModal(title, nullptr, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoCollapse)) {
      if (mArchiverWorkThread->getStatus() == WorkerThread::Status::RUN) {
        const String &status = mArchiverWorkThread->getArchiverStatus();
        const float progress = mArchiverWorkThread->getProgress();

        ImGui::TextWrapped(status.c_str());
        ImGui::NewLine();

        ImGui::ProgressBar(progress, ImVec2(-1, 0));
      } else {
        const String &err = mArchiverWorkThread->getError();
        if (err.empty()) {
          // Success

          ImGui::TextWrapped("Archive creation successful.\n\n[%s]", mArchivePath.string().c_str());
        } else {
          // Failed

          ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1, 0.15f, 0.15f, 1));
          ImGui::TextWrapped("Failed to create the archive.\n\n");
          ImGui::PopStyleColor();

          ImGui::TextWrapped("  %s", err.c_str());
        }

        const float wd = ImGui::GetContentRegionAvail().x;
        const float size = 120 + ImGui::GetStyle().FramePadding.x * 2;
        ImGui::SetCursorPosX((wd - size) / 2);

        ImGui::SetItemDefaultFocus();
        if (ImGui::Button("Close", ImVec2(120, 0))) {
          mArchiverWorkThread->join(10);
          mArchiverWorkThread = nullptr;
          mArchivePath = "";

          ImGui::CloseCurrentPopup();
        }
      }

      ImGui::EndPopup();
    }
  }

  ImGui::End();

  ImGui::PopFont();
}

void MainWindow::processFileTree() {
  if (!mDirectoryRootNode) return;

  static FileEntryInfo *selectedNode = mDirectoryRootNode.get();

  static ImGuiTableFlags tableFlags =
      ImGuiTableFlags_Resizable | ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollY | ImGuiTableFlags_BordersOuter;

  if (ImGui::BeginTable("FileTreeTable", 2, tableFlags)) {
    ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthFixed | ImGuiTableColumnFlags_IndentDisable,
                            ImGui::GetFrameHeight());
    ImGui::TableSetupColumn("Name", ImGuiTableColumnFlags_WidthStretch | ImGuiTableColumnFlags_IndentEnable);

    Action<FileEntryInfo *> renderRow = [&](FileEntryInfo *item) {
      ImGui::PushID(item);
      ImGui::TableNextRow();

      ImGui::TableNextColumn();
      ImGui::AlignTextToFramePadding();

      ImGui::PushFont(mFontMap["Arial8"]);
      ImGui::SetCursorPosY(ImGui::GetCursorPosY() + ImGui::GetStyle().FramePadding.y);
      if (ImGui::Checkbox("##checked", &item->included)) {
        Action<FileEntryInfo *, bool> syncDown = [&](FileEntryInfo *node, const bool val) {
          node->included = val;
          for (auto &child : node->children)
            syncDown(child.get(), val);
        };
        syncDown(item, item->included);
      }
      ImGui::PopFont();

      ImGui::TableNextColumn();

      ImGuiTreeNodeFlags nodeFlags = ImGuiTreeNodeFlags_OpenOnArrow | ImGuiTreeNodeFlags_SpanAllColumns;

      if (item->children.empty()) {
        nodeFlags |= ImGuiTreeNodeFlags_Leaf | ImGuiTreeNodeFlags_NoTreePushOnOpen;
      }
      if (item == selectedNode) {
        nodeFlags |= ImGuiTreeNodeFlags_Selected;
      }
      if (item->isDirectory && item == mDirectoryRootNode.get()) {
        nodeFlags |= ImGuiTreeNodeFlags_DefaultOpen;
      }

      const bool open = ImGui::TreeNodeEx("##node", nodeFlags, "%s", item->displayName.c_str());

      if (ImGui::IsItemClicked() && !ImGui::IsItemToggledOpen()) {
        selectedNode = item;
      }

      if (open && !item->children.empty()) {
        for (auto &child : item->children) {
          renderRow(child.get());
        }
        ImGui::TreePop();
      }

      ImGui::PopID();
    };

    renderRow(mDirectoryRootNode.get());

    ImGui::EndTable();
  }
}

void MainWindow::addFileFromDialog() {
  Option<String> defaultFolder{None};

  if (!mPathSaveBaseDir.empty()) {
    defaultFolder = path_t(mPathSaveBaseDir).make_preferred().string();
  }

  SDL_ShowOpenFolderDialog(
      [](void *userdata, const char *const *filelist, int /*filter*/) {
        MainWindow &window = *static_cast<MainWindow *>(userdata);
        if (*filelist) {
          const path_t dirBase{*filelist};
          window.mPathSaveBaseDir = dirBase;
          window.mBasePath = dirBase;
          window.addFilesInDirectory(dirBase);
        }
      },
      this, mWindow.get(),
      defaultFolder.and_then([](const String &folder) { return Option{folder.c_str()}; }).value_or(nullptr), false);
}

void MainWindow::addFilesInDirectory(const path_t &dirBase) {
  removeAllFiles();

  if (fs::is_directory(dirBase)) {
    auto *root = new FileEntryInfo;
    root->path = "";
    root->displayName = "/";
    root->isDirectory = true;

    Action<FileEntryInfo *, const path_t &> addFiles;
    addFiles = [&](FileEntryInfo *parent, const path_t &dir) {
      for (const auto &itr : fs::directory_iterator(dir)) {
        if (itr.is_directory()) {
          const path_t &dirPath = itr.path();
          path_t relativePath = fs::relative(dirPath, dirBase) / "";
          String relativePathStr = relativePath.generic_string();

          auto *const directory = new FileEntryInfo;
          directory->path = relativePathStr;
          directory->displayName = relativePathStr;
          directory->isDirectory = true;

          parent->addChild(directory);
          mDirectoryNodeMap[relativePathStr] = directory;

          addFiles(directory, dirPath);
        } else {
          const path_t &path = itr.path();
          path_t relativePath = fs::relative(path, dirBase);

          auto *file = new FileEntryInfo;
          file->path = relativePath.generic_string();
          file->displayName = relativePath.filename().generic_string();
          file->isDirectory = false;

          mFilesList.push_back(file);
          parent->addChild(file);
        }
      }
    };

    addFiles(root, dirBase);

    root->sort();
    mDirectoryRootNode.reset(root);
  }

  mArchiveEnabled = !mFilesList.empty();
}

void MainWindow::removeAllFiles() {
  mDirectoryNodeMap.clear();
  mFilesList.clear();
  mDirectoryRootNode = nullptr;

  mArchiveEnabled = false;
}

void MainWindow::startArchive() {
  static constexpr auto FILTERS = std::to_array<SDL_DialogFileFilter>(
      {{.name = ".dat archive", .pattern = "dat"}, {.name = "All files", .pattern = "*"}});

  Option<String> defaultFolder{None};

  if (!mArchiveSavePath.empty()) {
    defaultFolder = path_t(mArchiveSavePath).make_preferred().string();
  }

  SDL_ShowSaveFileDialog(
      [](void *userdata, const char *const *filelist, int /*filter*/) {
        MainWindow &window = *static_cast<MainWindow *>(userdata);
        if (*filelist) {
          const path_t path{*filelist};

          window.mArchiveSavePath = path.parent_path();
          window.mArchivePath = path;

          Vec<FileEntryInfo *> listFileArchive =
              window.mFilesList |
              views::filter([](const FileEntryInfo *file) { return !file->isDirectory && file->included; }) |
              ranges::to<std::vector>();

          window.mArchiverWorkThread =
              std::make_unique<ArchiverThread>(listFileArchive, window.mBasePath, window.mArchivePath);
          window.mArchiverWorkThread->start();
        }
      },
      this, mWindow.get(), FILTERS.data(), FILTERS.size(),
      defaultFolder.and_then([](const String &folder) { return Option{folder.c_str()}; }).value_or(nullptr));
}

//*******************************************************************
// ArchiverThread
//*******************************************************************
ArchiverThread::ArchiverThread(const Vec<FileEntryInfo *> &listFile, path_t pathBaseDir, path_t archivePath)
    : mListFile(listFile), mPathBaseDir(MOVE(pathBaseDir)), mArchivePath{std::move(archivePath)} {}

using namespace std::literals::chrono_literals;

BTreeSet<String> ArchiverThread::CompressExcludeList = {".png", ".jpg", ".jpeg", ".ogg",
                                                        ".mp3", ".mp4", ".zip",  ".rar"};

void ArchiverThread::run(std::stop_token token) {
  FileArchiver archiver;

  for (FileEntryInfo *file : mListFile) {
    auto entry = std::make_unique<ArchiveFileEntry>(file->path);

    String ext = path_t(file->path).extension().string();
    const bool shouldCompress = !CompressExcludeList.contains(ext);
    entry->compressionType =
        shouldCompress ? ArchiveFileEntry::CompressionType::ZSTD : ArchiveFileEntry::CompressionType::NONE;

    archiver.addEntry(MOVE(entry));
  }

  std::this_thread::sleep_for(100ms);

  try {
    const FileArchiver::CbSetStatus cbSetStatus = [&](const String &msg) { mArchiverStatus = msg; };
    const FileArchiver::CbSetProgress cbSetProgress = [&](const float progress) { mProgress = progress; };

    (void)archiver.createArchiveFile(mPathBaseDir, mArchivePath, cbSetStatus, cbSetProgress);

    mErr = "";
  } catch (const Exception &e) {
    mErr = e.what();
  }
}