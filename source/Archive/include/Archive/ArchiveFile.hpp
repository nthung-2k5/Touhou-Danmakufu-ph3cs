#pragma once
#include "ArchiveEncryption.hpp"
#include "ArchiveFileEntry.hpp"

#include "Core/Stream.hpp"

namespace danmakufu {
//*******************************************************************
// ArchiveFile
//*******************************************************************
class ArchiveFile final {
  using MasterKey = Array<byte, ARCHIVE_KEY_SIZE>;
  using EntryMap = BTreeMap<String, ArchiveFileEntry>;

  Rc<FileInputStream> mFile;
  MasterKey mMasterKey;

  EntryMap mEntryMap;

  ArchiveFile(const Rc<FileInputStream> &mFile, const MasterKey &mMasterKey, EntryMap mEntryMap)
      : mFile{ mFile }, mMasterKey{ mMasterKey }, mEntryMap{ std::move(mEntryMap) } {}

public:
  static Result<ArchiveFile, String> open(const path_t &archivePath);

  const EntryMap &getEntryMap() const { return mEntryMap; }

  BTreeSet<String> fileList() const;
  Option<ConstRef<ArchiveFileEntry>> entryByPath(const String &name) const;

  Box<MemoryStream> entryBuffer(const ArchiveFileEntry &entry);
};
} // namespace danmakufu