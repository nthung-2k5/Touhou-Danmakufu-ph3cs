#pragma once
#include "ArchiveEncryption.hpp"
#include "ArchiveFileEntry.hpp"
#include "Util/Memory.hpp"
#include "Util/Stream.hpp"

namespace danmakufu {
//*******************************************************************
// ArchiveFile
//*******************************************************************
class ArchiveFile {
  String mBasePath;
  String mBaseDir;

  Rc<FileInputStream> mFile;
  size_t mGlobalReadOffset;
  uint8_t mMasterKey[ARCHIVE_KEY_SIZE]{};

  BTreeMap<String, ArchiveFileEntry> mEntryMap;

public:
  ArchiveFile(const String &path, size_t readOffset);

  bool OpenFile() const;

  bool Open();
  void Close();

  Rc<FileInputStream> GetFile() { return mFile; }

  const String &GetPath() const { return mBasePath; }

  const String &GetBaseDirectory() const { return mBaseDir; }

  auto &GetEntryMap() { return mEntryMap; }

  const auto &GetEntryMap() const { return mEntryMap; }

  BTreeSet<String> GetFileList() const;
  const ArchiveFileEntry *GetEntryByPath(const String &name) const;

  Box<MemoryStream> CreateEntryBuffer(ArchiveFileEntry *entry);
};
} // namespace danmakufu