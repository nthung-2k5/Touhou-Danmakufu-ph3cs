#pragma once
#include "ArchiveEncryption.hpp"
#include "Util/Memory.hpp"

namespace danmakufu {
//*******************************************************************
// ArchiveFileEntry
//*******************************************************************
#pragma pack(push, 1)

struct ArchiveFileHeader {
  enum : uint32_t { MAGIC_LENGTH = 8 };

  char magic[MAGIC_LENGTH]; // "DNHA3\0\0\0"
  uint32_t version;
  uint32_t entryCount;
  uint64_t headerOffset;                   // file offset of the encrypted entry table
  uint32_t headerSizeEncrypted;            // encrypted size (compressed + MAC)
  uint32_t headerSizeOriginal;             // original (pre-compression) size
  uint8_t salt[ARCHIVE_SALT_SIZE];         // 16 bytes — BLAKE2b salt for key derivation
  uint8_t headerNonce[ARCHIVE_NONCE_SIZE]; // 24 bytes — nonce for header decryption
};

#pragma pack(pop)

class ArchiveFileEntry {
public:
  enum TypeCompression : uint8_t {
    CT_NONE = 0,
    CT_ZSTD = 1,
  };

  String path;
  TypeCompression compressionType;
  uint32_t sizeFull;                 // original uncompressed size
  uint32_t sizeStored;               // encrypted size on disk (= compressed_size + ARCHIVE_MAC_SIZE)
  int64_t offsetPos;                 // byte offset in the archive file
  uint8_t nonce[ARCHIVE_NONCE_SIZE]; // 24 bytes — per-entry encryption nonce

  uint32_t index; // entry index (populated during Open(), NOT serialized)

  path_t fullPath; // without module dir

  ArchiveFileEntry() : compressionType(CT_NONE), sizeFull(0), sizeStored(0), offsetPos(0), nonce{}, index(0) {}

  explicit ArchiveFileEntry(const String &path)
      : path(path), compressionType(CT_NONE), sizeFull(0), sizeStored(0), offsetPos(0), nonce{}, index(0) {}

  size_t getRecordSize() const {
    return sizeof(path.size()) + path.size() * sizeof(char) + sizeof(compressionType) + sizeof(sizeFull) +
           sizeof(sizeStored) + sizeof(offsetPos) + sizeof(uint64_t) + ARCHIVE_NONCE_SIZE;
  }

  void writeEntryRecord(BinaryWriter &writer) const;
  void readEntryRecord(BinaryReader &reader);
};
} // namespace danmakufu
