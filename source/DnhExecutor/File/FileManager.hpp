#pragma once

#include "Core/Sync.hpp"
#include "Archive/ArchiveFile.hpp"

#include "Core/Exception.hpp"
#include "Core/Path.hpp"
#include "Core/Thread.hpp"

#include "Utility/DirectoryTree.hpp"

namespace danmakufu {
// This file manager only handle assets in game, if you want to handle "external" ones, use the Stream API directly
class FileManager final {
  friend class Engine; // the one owner: engine().files()

  FileManager();

public:
  ~FileManager();

private:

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
} // namespace danmakufu