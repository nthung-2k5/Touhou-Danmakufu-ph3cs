#pragma once
#include "ArchiveEncryption.hpp"
#include "ArchiveFileEntry.hpp"
#include <Core/Stream.hpp>

namespace danmakufu {
//*******************************************************************
// ArchiveFile
//*******************************************************************
class ArchiveFile {
  String mBasePath;
  path_t mBaseDir;

  Rc<FileInputStream> mFile;
  size_t mGlobalReadOffset;
  Array<uint8_t, ARCHIVE_KEY_SIZE> mMasterKey;

  BTreeMap<path_t, ArchiveFileEntry> mEntryMap;

public:
  ArchiveFile(String path, size_t readOffset);

  bool open();
  void close();

  Rc<FileInputStream> getFile() { return mFile; }

  const String &getPath() const { return mBasePath; }

  const path_t &getBaseDirectory() const { return mBaseDir; }

  auto &getEntryMap() { return mEntryMap; }

  const auto &getEntryMap() const { return mEntryMap; }

  BTreeSet<String> getFileList() const;
  const ArchiveFileEntry *getEntryByPath(const String &name) const;

  Box<MemoryStream> createEntryBuffer(ArchiveFileEntry *entry);
};
} // namespace danmakufu