#pragma once

#include "Archive/ArchiveFile.hpp"
#include "Configuration/RecordBuffer.hpp"

#include "Core/Exception.hpp"
#include "Core/Path.hpp"
#include "Core/Thread.hpp"

#include "Utility/DirectoryTree.hpp"

namespace danmakufu {
// This file manager only handle assets in game, if you want to handle "external" ones, use the Stream API directly
class FileManager final : public Singleton<FileManager> {
  friend class Singleton;

  FileManager();
  ~FileManager() override;

  mutable Mutex mMutex; // guards mDirectoryTree/mLoadedArchives/mArchives/mArchiveEntries -
                        // getFileStream() can be called off the main thread, not just from it

  struct ArchiveEntryStore {
    const ArchiveFile *archive;
    const ArchiveFileEntry *entry;
    Box<MemoryStream> dataStream;
  };

  DirectoryTree mDirectoryTree;
  HashSet<String> mLoadedArchives;
  Vec<Box<ArchiveFile>> mArchives; // owns every opened archive - ArchiveEntryStore::archive points into this
  BTreeMap<String, ArchiveEntryStore> mArchiveEntries;

public:
  void reset(const path_t &path = Path::getExecutableDirectory(), bool updateDirectoryTree = false);

  bool addArchiveFile(Str archivePath);

  bool fileExists(Str path) const;

  // Directory exists only if it contains at least one file/directory
  bool directoryExists(Str path) const;

  Rc<Stream> getFileStream(Str path) const;
};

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