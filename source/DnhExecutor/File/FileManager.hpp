#pragma once

#include "Archive/ArchiveFile.hpp"
#include "Configuration/RecordBuffer.hpp"

#include "Core/Exception.hpp"
#include "Core/Path.hpp"
#include "Core/Thread.hpp"

#include "Utility/DirectoryTree.hpp"

namespace danmakufu {
//*******************************************************************
// FileManager
//*******************************************************************

// This file manager only handle assets in game, if you want to handle "external" ones, use the Stream API directly
class FileManager final : public Singleton<FileManager> {
  friend class Singleton;

  FileManager();
  ~FileManager() override;

  Mutex mMutex;

  struct ArchiveEntryStore {
    const ArchiveFile *archive;
    const ArchiveFileEntry *entry;
    Box<MemoryStream> dataStream;
  };

  DirectoryTree mDirectoryTree;
  HashSet<String> mLoadedArchives;
  BTreeMap<String, ArchiveEntryStore> mArchiveEntries;

public:
  void reset(const path_t &path = Path::getExecutableDirectory(), bool updateDirectoryTree = false);

  bool addArchiveFile(const String& archivePath);

  bool fileExists(const String& path) const;

  // Directory exists only if it contains at least one file/directory
  bool directoryExists(const String& path) const;

  Rc<Stream> getFileStream(const String &path) const;
};

//*******************************************************************
// SystemValueManager
//*******************************************************************
class SystemValueManager final : Singleton<SystemValueManager> {
  friend class Singleton;

public:
  const static String RECORD_SYSTEM;
  const static String RECORD_SYSTEM_GLOBAL;

private:
  SystemValueManager();
  ~SystemValueManager() override;

  BTreeMap<String, Box<RecordBuffer>> mRecordMap;

public:
  void clearRecordBuffer(const String &key);

  bool exists(const String &key) const;
  bool exists(const String &keyRecord, const String &keyValue) const;

  const RecordBuffer *getRecordBuffer(const String &key) const;
};
} // namespace danmakufu