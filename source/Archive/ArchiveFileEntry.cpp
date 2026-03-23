#include "ArchiveFileEntry.hpp"

using namespace danmakufu;

//*******************************************************************
// ArchiveFileEntry
//*******************************************************************
void ArchiveFileEntry::writeEntryRecord(BinaryWriter &writer) const {
  writer << path << compressionType << sizeFull << sizeStored << offsetPos;
  writer << ReadOnlySpan<uint8_t>{nonce, ARCHIVE_NONCE_SIZE};
  // 'index' is runtime-only and is NOT serialized
}

void ArchiveFileEntry::readEntryRecord(BinaryReader &reader) {
  reader >> path >> compressionType >> sizeFull >> sizeStored >> offsetPos;
  reader >> Span<uint8_t>{nonce, ARCHIVE_NONCE_SIZE};
}
