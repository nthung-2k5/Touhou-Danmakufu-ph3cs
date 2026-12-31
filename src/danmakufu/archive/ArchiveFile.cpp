#include "danmakufu/archive/ArchiveFile.hpp"

#include "danmakufu/core/Functional.hpp"
#include "danmakufu/archive/CompressorStream.hpp"

#include "danmakufu/Version.hpp"

#include "danmakufu/core/Log.hpp"
#include "danmakufu/core/Memory.hpp"
#include "danmakufu/core/VLArray.hpp"

#include <cassert>

using namespace danmakufu;

Result<ArchiveFile, String> ArchiveFile::open(const path_t &archivePath) {
  if (!fs::is_regular_file(archivePath)) return Err("File does not exist: " + archivePath.string());

  FileInputStream file{archivePath};
  if (!file.isOpen()) {
    return Err("Failed to open archive file: " + archivePath.string());
  }

  // Read and verify the archive header
  ArchiveFileHeader header{};
  if (file.read(memory::asWritableBytes(header)) != sizeof(header)) {
    return Err("File is too small to be a data archive");
  }

  if (!ranges::equal(header.magic, ArchiveEncryption::HEADER_ARCHIVEFILE)) {
    return Err("File is not a data archive");
  }

  if (header.version != DATA_VERSION_ARCHIVE) {
    return Err("Archive version not compatible with engine version");
  }

  MasterKey masterKey;
  // Derive master key from the stored salt
  if (!ArchiveEncryption::deriveKey(masterKey, ArchiveEncryption::ARCHIVE_ENCRYPTION_KEY, header.salt)) {
    return Err("Archive key derivation failed");
  }

  // The entry table's location comes from the file itself: make sure it lies inside the file before it sizes a buffer
  const auto fileSize = static_cast<int64_t>(file.length());
  if (header.headerOffset < static_cast<int64_t>(sizeof(ArchiveFileHeader)) ||
      header.headerSizeEncrypted < ARCHIVE_MAC_SIZE ||
      header.headerOffset + static_cast<int64_t>(header.headerSizeEncrypted) > fileSize) {
    return Err("Archive is truncated or corrupt");
  }

  // Read the encrypted+compressed entry table
  file.seek(header.headerOffset);
  VLArray<byte> encodedHeader(header.headerSizeEncrypted);
  file.read(encodedHeader);

  // Decrypt
  const size_t decSize = header.headerSizeEncrypted - ARCHIVE_MAC_SIZE;
  VLArray<byte> decodedHeader(decSize);
  if (!ArchiveEncryption::decrypt(decodedHeader, encodedHeader, header.headerNonce, masterKey)) {
    return Err("Failed to decrypt archive header");
  }

  // Decompress
  MemoryStream compressedHeader(decodedHeader);
  MemoryStream bufInfo;
  if (!CompressorStream::inflate(compressedHeader, bufInfo, decSize)) {
    return Err("Failed to decompress archive header");
  }

  bufInfo.seek(0);

  // Deserialize entries
  BinaryReader reader{bufInfo};
  EntryMap entryMap;

  String normalizedArchivePath = archivePath.parent_path().generic_string();
  if (!normalizedArchivePath.empty()) normalizedArchivePath += '/';
  for (uint32_t index = 0; index < header.entryCount; ++index) {
    ArchiveFileEntry entry;

    (void)reader.read<uint32_t>(); // entry size
    entry.readEntryRecord(reader);
    entry.index = index;
    entry.fullPath = normalizedArchivePath + entry.path;

    entryMap.insert_or_assign(entry.path, entry);
  }

  return ArchiveFile{std::make_shared<FileInputStream>(MOVE(file)), masterKey, MOVE(entryMap)};
}

BTreeSet<String> ArchiveFile::fileList() const {
  return mEntryMap | views::values | views::transform(&ArchiveFileEntry::path) | ranges::to<BTreeSet<String>>();
}

Option<ConstRef<ArchiveFileEntry>> ArchiveFile::entryByPath(const String &name) const {
  return findOptional(mEntryMap, name);
}

Box<MemoryStream> ArchiveFile::entryBuffer(const ArchiveFileEntry &entry) {
  // Archive file somehow closed; try to reopen
  assert(mFile->isOpen());

  // Empty file
  if (entry.sizeStored == 0) return std::make_unique<MemoryStream>();

  // The entry's place comes from the archive: make sure it lies inside the file before it sizes a buffer
  const auto fileSize = static_cast<int64_t>(mFile->length());
  if (entry.sizeStored < ARCHIVE_MAC_SIZE || entry.offsetPos < 0 || entry.offsetPos > fileSize ||
      static_cast<int64_t>(entry.sizeStored) > fileSize - entry.offsetPos) {
    DNH_LOG_ERROR("CreateEntryBuffer: [{}] does not lie inside its archive", entry.path);
    return {};
  }

  // Read encrypted bytes
  mFile->seek(entry.offsetPos);
  VLArray<byte> encBuf(entry.sizeStored);
  if (mFile->read(encBuf) != entry.sizeStored) {
    DNH_LOG_ERROR("CreateEntryBuffer: Could not read [{}]", entry.path);
    return {};
  }

  // Derive per-entry key and decrypt
  Array<byte, ARCHIVE_KEY_SIZE> entryKey;
  ArchiveEncryption::deriveEntryKey(entryKey, mMasterKey, entry.index);

  const size_t decSize = entry.sizeStored - ARCHIVE_MAC_SIZE;
  VLArray<byte> decBuf(decSize);
  if (!ArchiveEncryption::decrypt(decBuf, encBuf, entry.nonce, entryKey)) {
    DNH_LOG_ERROR("CreateEntryBuffer: Decryption failed for [{}]", entry.path);
    return {};
  }

  auto res = std::make_unique<MemoryStream>();

  switch (entry.compressionType) {
  case ArchiveFileEntry::CompressionType::NONE: {
    res = std::make_unique<MemoryStream>(decBuf);
    break;
  }
  case ArchiveFileEntry::CompressionType::ZSTD: {
    // Input and output must be separate streams: a MemoryStream has a single position shared by reads and writes.
    MemoryStream compressed{ReadOnlySpan<byte>{decBuf.data(), decBuf.size()}};

    size_t sizeVerify = 0;
    if (const auto oSize = CompressorStream::inflate(compressed, *res, decSize)) {
      sizeVerify = *oSize;
    } else {
      DNH_LOG_ERROR("CreateEntryBuffer: Decompression failed for [{}]", entry.path);
      return {};
    }

    if (sizeVerify != entry.sizeFull) {
      DNH_LOG_ERROR(
        "CreateEntryBuffer: Size mismatch; expected {} bytes, got {} bytes\r\n\t[{}]",
        entry.sizeFull,
        sizeVerify,
        entry.path
      );
    }
    break;
  }
  }

  res->seek(0);
  return res;
}
