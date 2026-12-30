#include "danmakufu/archive/FileArchiver.hpp"

#include "danmakufu/archive/CompressorStream.hpp"
#include "danmakufu/core/Exception.hpp"
#include "danmakufu/core/VLArray.hpp"

#include "danmakufu/core/Memory.hpp"

#include "danmakufu/Version.hpp"

#include <cassert>
#include <memory>

using namespace danmakufu;

FileArchiver::FileArchiver() = default;

FileArchiver::~FileArchiver() = default;

bool FileArchiver::createArchiveFile(
  const path_t &baseDir, const path_t &archivePath, const CbSetStatus &cbStatus, const CbSetProgress &cbProgress
) const {
  if (cbStatus) cbStatus("Generating master key");
  if (cbProgress) cbProgress(0.0f);

  // 1. Generate random salt and derive master key
  Array<byte, ARCHIVE_SALT_SIZE> salt;
  ArchiveEncryption::generateSalt(salt);

  Array<byte, ARCHIVE_KEY_SIZE> masterKey;
  if (!ArchiveEncryption::deriveKey(masterKey, ArchiveEncryption::ARCHIVE_ENCRYPTION_KEY, salt)) {
    throw Exception("Key derivation failed");
  }

  // 2. Open output file directly (encryption is now inline)
  FileOutputStream fileArchive(archivePath);
  if (!fileArchive.isOpen()) {
    throw Exception(std::format("Cannot create an archive at [{}].", archivePath.string()));
  }

  try {
    // 3. Write a placeholder header (will be overwritten at the end)
    ArchiveFileHeader header{};
    ranges::copy(ArchiveEncryption::HEADER_ARCHIVEFILE, header.magic.begin());
    header.version = DATA_VERSION_ARCHIVE;
    header.entryCount = static_cast<uint32_t>(mEntryList.size());
    header.salt = salt;
    fileArchive.write(memory::asBytes(header));

    if (cbProgress) cbProgress(0.1f);
    float progressStep = (0.9f - 0.1f) / mEntryList.size();

    // 4. Compress and encrypt each file entry
    size_t processedEntries = 0;
    for (const auto &entry : mEntryList) {
      if (cbStatus) cbStatus(std::format("Processing [{}]", entry->path));

      path_t filePath = baseDir / entry->path;
      Box<FileInputStream> file = std::make_unique<FileInputStream>(filePath);
      if (!file->isOpen()) throw Exception(std::format("Cannot open file for reading. [{}]", entry->path));

      entry->sizeFull = static_cast<uint32_t>(file->length());

      // Small files don't benefit from compression
      if (entry->sizeFull < 0x100) entry->compressionType = ArchiveFileEntry::CompressionType::NONE;

      // Compress
      Box<Stream> compBuf;
      size_t sizeCompressed = entry->sizeFull;

      if (entry->compressionType == ArchiveFileEntry::CompressionType::ZSTD && entry->sizeFull > 0) {
        compBuf = std::make_unique<MemoryStream>();
        if (auto oRes = CompressorStream::deflate(*file, *compBuf, entry->sizeFull)) {
          if (*oRes < entry->sizeFull) {
            sizeCompressed = *oRes;
            file.reset();
          } else {
            // Already-compressed data (png, jpg, ogg) comes out of zstd slightly larger: store it as it is.
            entry->compressionType = ArchiveFileEntry::CompressionType::NONE;
            file->seek(0);
            compBuf = MOVE(file);
          }
        } else {
          throw Exception("CompressorStream::deflate failed");
        }
      } else {
        entry->compressionType = ArchiveFileEntry::CompressionType::NONE;
        if (entry->sizeFull > 0) compBuf = MOVE(file);
      }

      entry->offsetPos = fileArchive.position();

      if (sizeCompressed > 0) {
        // Derive per-entry key and generate a fresh nonce
        Array<byte, ARCHIVE_KEY_SIZE> entryKey;
        ArchiveEncryption::deriveEntryKey(entryKey, masterKey, processedEntries);
        ArchiveEncryption::generateNonce(entry->nonce);

        // Read compressed bytes
        compBuf->seek(0);
        VLArray<byte> compData(sizeCompressed);
        compBuf->read(compData);

        // Encrypt and write
        entry->sizeStored = static_cast<uint32_t>(sizeCompressed + ARCHIVE_MAC_SIZE);
        VLArray<byte> encBuf(entry->sizeStored);
        if (!ArchiveEncryption::encrypt(encBuf, compData, entry->nonce, entryKey)) {
          throw Exception("Encryption failed");
        }

        fileArchive.write(encBuf);
      } else {
        entry->sizeStored = 0;
      }

      if (cbProgress) cbProgress(0.1f + progressStep * processedEntries);
      ++processedEntries;
    }

    if (cbStatus) cbStatus("Writing entry table");
    if (cbProgress) cbProgress(0.9f);

    // 5. Serialize entry table, compress, encrypt, write
    MemoryStream entryBuf;
    size_t totalEntrySize = 0;
    {
      BinaryWriter writer{entryBuf};

      for (const auto &entry : mEntryList) {
        auto size = static_cast<uint32_t>(entry->getRecordSize());
        writer << size;
        entry->writeEntryRecord(writer);
        totalEntrySize += size + sizeof(uint32_t);
      }
    }

    // Compress the entry table
    MemoryStream entryCompBuf;
    entryBuf.seek(0);
    if (!CompressorStream::deflate(entryBuf, entryCompBuf, totalEntrySize)) {
      throw Exception("Failed to compress entry table.");
    }

    ReadOnlySpan<byte> entryCompData = entryCompBuf.getBuffer();

    // Encrypt the entry table with the master key
    ArchiveEncryption::generateNonce(header.headerNonce);
    header.headerSizeEncrypted = static_cast<uint32_t>(entryCompData.size() + ARCHIVE_MAC_SIZE);
    header.headerSizeOriginal = static_cast<uint32_t>(totalEntrySize);
    header.headerOffset = fileArchive.position();

    VLArray<byte> encHeader(header.headerSizeEncrypted);
    if (!ArchiveEncryption::encrypt(encHeader, entryCompData, header.headerNonce, masterKey))
      throw Exception("Header encryption failed.");

    fileArchive.write(encHeader);

    // 6. Overwrite the placeholder header with final values
    fileArchive.seek(0);
    fileArchive.write(memory::asBytes(header));

    fileArchive.close();
  } catch (...) {
    fileArchive.close();
    fs::remove(archivePath);
    throw;
  }

  if (cbStatus) cbStatus("Done");
  if (cbProgress) cbProgress(1.0f);

  return true;
}
