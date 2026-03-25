#pragma once
#include "ArchiveFileEntry.hpp"

namespace danmakufu {
//*******************************************************************
// FileArchiver
//*******************************************************************
class FileArchiver {
public:
  using CbSetStatus = Action<const String &>;
  using CbSetProgress = Action<float>;

private:
  LinkedList<Box<ArchiveFileEntry>> mEntryList;

public:
  FileArchiver();
  virtual ~FileArchiver();

  void addEntry(Box<ArchiveFileEntry> &&entry) { mEntryList.push_back(MOVE(entry)); }

  bool createArchiveFile(const path_t &baseDir, const path_t &archivePath, const CbSetStatus& cbStatus,
                         const CbSetProgress& cbProgress) const;
};
} // namespace danmakufu