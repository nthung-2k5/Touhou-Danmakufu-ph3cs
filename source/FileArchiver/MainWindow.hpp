#pragma once
#include "Core/Thread.hpp"
#include "Windowing/ImGuiWindow.hpp"

//*******************************************************************
// FileEntryInfo
//*******************************************************************
struct FileEntryInfo {
  String path;
  String displayName;
  bool isDirectory;

  bool included = true;

  FileEntryInfo *parent = nullptr;
  LinkedList<Box<FileEntryInfo>> children;

  FileEntryInfo *addChild(FileEntryInfo *node) {
    node->parent = parent;
    children.push_back(Box<FileEntryInfo>(node));
    return children.back().get();
  }

  void sort();
};

//*******************************************************************
// MainWindow
//*******************************************************************
class ArchiverThread;

class MainWindow final : public danmakufu::DnhImGuiWindow {
  enum {
    COL_FILENAME = 0,
    COL_DIRECTORY,
    COL_FULLPATH,
  };

  path_t mPathSaveBaseDir;
  path_t mArchiveSavePath;
  path_t mBasePath;
  path_t mArchivePath;

  Box<FileEntryInfo> mDirectoryRootNode;
  HashMap<String, FileEntryInfo *> mDirectoryNodeMap;
  Vec<FileEntryInfo *> mFilesList;

  bool mArchiveEnabled{false};

  Box<ArchiverThread> mArchiverWorkThread;

protected:
  void setImGuiStyle(float scale) override;

private:
  void loadEnvironment();
  void saveEnvironment() const;

  void addFileFromDialog();

  void addFilesInDirectory(const path_t &dirBase);
  void removeAllFiles();

  void processGui() override;
  void processFileTree() const;

  void startArchive();

public:
  MainWindow();
  ~MainWindow() override;
};

//*******************************************************************
// ArchiverThread
//*******************************************************************
class ArchiverThread final : public danmakufu::WorkerThread {
  // File formats excluded from compression
  static BTreeSet<String> CompressExcludeList;

  Vec<FileEntryInfo *> mListFile;
  path_t mPathBaseDir;
  path_t mArchivePath;

  String mArchiverStatus;
  float mProgress{0};

  String mErr;

  void run(std::stop_token token) override;

public:
  ArchiverThread(const Vec<FileEntryInfo *> &listFile, path_t pathBaseDir, path_t archivePath);

  const String &getArchiverStatus() { return mArchiverStatus; }

  float getProgress() const { return mProgress; }

  String &getError() { return mErr; }
};