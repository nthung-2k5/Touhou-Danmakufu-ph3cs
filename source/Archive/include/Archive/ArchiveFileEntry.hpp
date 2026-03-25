#pragma once
#include "ArchiveEncryption.hpp"

#include <Util/IO.hpp>
#include <utility>

namespace danmakufu {
//*******************************************************************
// ArchiveFileEntry
//*******************************************************************
#pragma pack(push, 1)

struct ArchiveFileHeader {
  static constexpr uint32_t MAGIC_LENGTH = ArchiveEncryption::HEADER_ARCHIVEFILE.size();

  Array<char, MAGIC_LENGTH> magic; // "DNHA3\0\0\0"
  uint32_t version;
  uint32_t entryCount;
  uint64_t headerOffset;                          // file offset of the encrypted entry table
  uint32_t headerSizeEncrypted;                   // encrypted size (compressed + MAC)
  uint32_t headerSizeOriginal;                    // original (pre-compression) size
  Array<uint8_t, ARCHIVE_SALT_SIZE> salt;         // 16 bytes — BLAKE2b salt for key derivation
  Array<uint8_t, ARCHIVE_NONCE_SIZE> headerNonce; // 24 bytes — nonce for header decryption
};

#pragma pack(pop)

class ArchiveFileEntry {
public:
  enum class CompressionType : uint8_t {
    NONE = 0,
    ZSTD = 1,
  };

  String path;
  CompressionType compressionType;
  uint32_t sizeFull;                        // original uncompressed size
  uint32_t sizeStored;                      // encrypted size on disk (= compressed_size + ARCHIVE_MAC_SIZE)
  usize offsetPos;                          // byte offset in the archive file
  Array<uint8_t, ARCHIVE_NONCE_SIZE> nonce; // 24 bytes — per-entry encryption nonce

  uint32_t index; // entry index (populated during Open(), NOT serialized)

  path_t fullPath; // without module dir

  ArchiveFileEntry()
      : compressionType(CompressionType::NONE), sizeFull(0), sizeStored(0), offsetPos(0), nonce{}, index(0) {}

  explicit ArchiveFileEntry(String path)
      : path(std::move(path)), compressionType(CompressionType::NONE), sizeFull(0), sizeStored(0), offsetPos(0),
        nonce{}, index(0) {}

  size_t getRecordSize() const {
    return leb128_size(path.size()) + path.size() * sizeof(char) + sizeof(compressionType) + sizeof(sizeFull) +
           sizeof(sizeStored) + sizeof(offsetPos) + ARCHIVE_NONCE_SIZE;
  }

  void writeEntryRecord(BinaryWriter &writer) const {
    writer << path << compressionType << sizeFull << sizeStored << offsetPos << nonce;
    // 'index' is runtime-only and is NOT serialized
  }

  void readEntryRecord(BinaryReader &reader) {
    reader >> path >> compressionType >> sizeFull >> sizeStored >> offsetPos >> nonce;
  }
};
} // namespace danmakufu
