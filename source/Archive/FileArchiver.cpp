#include "FileArchiver.hpp"

#include "CompressorStream.hpp"
#include <Version.hpp>

using namespace danmakufu;

//*******************************************************************
// FileArchiver
//*******************************************************************
FileArchiver::FileArchiver() {}

FileArchiver::~FileArchiver() {}

bool FileArchiver::createArchiveFile(const path_t &baseDir, const path_t &archivePath, CbSetStatus cbStatus,
                                     CbSetProgress cbProgress) const {
  if (cbStatus) cbStatus("");
  if (cbProgress) cbProgress(0.0f);

  // 1. Generate random salt and derive master key
  uint8_t salt[ARCHIVE_SALT_SIZE];
  ArchiveEncryption::generateSalt(salt);

  uint8_t masterKey[ARCHIVE_KEY_SIZE];
  if (!ArchiveEncryption::deriveKey(masterKey, ArchiveEncryption::ARCHIVE_ENCRYPTION_KEY, salt))
    throw Exception("Key derivation failed");

  // 2. Open output file directly (encryption is now inline)
  FileOutputStream fileArchive(archivePath);
  if (!fileArchive.isOpen()) {
    throw Exception(std::format("Cannot create an archive at [{}].", archivePath.string()));
  }

  try {
    // 3. Write a placeholder header (will be overwritten at the end)
    ArchiveFileHeader header{};
    memcpy(header.magic, ArchiveEncryption::HEADER_ARCHIVEFILE, ArchiveFileHeader::MAGIC_LENGTH);
    header.version = DATA_VERSION_ARCHIVE;
    header.entryCount = static_cast<uint32_t>(mEntryList.size());
    memcpy(header.salt, salt, ARCHIVE_SALT_SIZE);
    fileArchive.write({reinterpret_cast<byte *>(&header), sizeof(ArchiveFileHeader)});

    if (cbProgress) cbProgress(0.1f);
    float progressStep = (0.75f - 0.10f) / static_cast<float>(mEntryList.size());

    // 4. Compress and encrypt each file entry
    size_t iEntry = 0;
    for (auto &entry : mEntryList) {
      if (cbStatus) cbStatus(std::format("Processing [{}]", entry->path));

      path_t filePath = baseDir / entry->path;
      FileInputStream file(filePath);
      if (!file.isOpen()) throw Exception(std::format("Cannot open file for reading. [{}]", entry->path));

      entry->sizeFull = file.getLength();

      // Small files don't benefit from compression
      if (entry->sizeFull < 0x100) entry->compressionType = ArchiveFileEntry::CT_NONE;

      // Compress
      Box<Stream> compBuf;
      size_t sizeCompressed = entry->sizeFull;

      if (entry->compressionType == ArchiveFileEntry::CT_ZSTD && entry->sizeFull > 0) {
        compBuf = std::make_unique<MemoryStream>();
        if (auto oRes = CompressorStream::deflate(file, *compBuf, entry->sizeFull)) {
          sizeCompressed = *oRes;
          file.close();
        } else {
          throw Exception("CompressorStream::deflate failed");
        }
      } else {
        entry->compressionType = ArchiveFileEntry::CT_NONE;
        if (entry->sizeFull > 0) compBuf.reset(&file);
      }

      entry->offsetPos = fileArchive.getPosition();

      if (sizeCompressed > 0) {
        // Derive per-entry key and generate a fresh nonce
        byte entryKey[ARCHIVE_KEY_SIZE];
        ArchiveEncryption::deriveEntryKey(entryKey, masterKey, iEntry);
        ArchiveEncryption::generateNonce(entry->nonce);

        // Read compressed bytes
        compBuf->seek(0);
        auto compData = std::make_unique<byte[]>(sizeCompressed);
        auto compDataSpan = Span<byte>{compData.get(), sizeCompressed};
        compBuf->read(compDataSpan);

        // Encrypt and write
        entry->sizeStored = static_cast<uint32_t>(sizeCompressed + ARCHIVE_MAC_SIZE);
        auto encBuf = std::make_unique<byte[]>(entry->sizeStored);
        if (!ArchiveEncryption::encrypt(encBuf.get(), compDataSpan, entry->nonce, entryKey))
          throw Exception("Encryption failed");

        fileArchive.write({encBuf.get(), entry->sizeStored});
      } else {
        entry->sizeStored = 0;
      }

      if (cbProgress) cbProgress(0.1f + progressStep * static_cast<float>(iEntry));
      ++iEntry;
    }

    if (cbStatus) cbStatus("Writing entry table");
    if (cbProgress) cbProgress(0.75f);

    // 5. Serialize entry table, compress, encrypt, write
    MemoryStream entryBuf;
    size_t totalEntrySize = 0;
    {
      BinaryWriter writer{entryBuf};

      for (auto &entry : mEntryList) {
        uint32_t sz = static_cast<uint32_t>(entry->getRecordSize());
        writer << sz;
        entry->writeEntryRecord(writer);
        totalEntrySize += sz + sizeof(uint32_t);
      }
    }

    // Compress the entry table
    MemoryStream entryCompBuf;
    entryBuf.seek(0);
    if (!CompressorStream::deflate(entryBuf, entryCompBuf, totalEntrySize))
      throw Exception("Failed to compress entry table.");

    size_t entryCompSize = entryCompBuf.getLength();
    auto entryCompData = std::make_unique<byte[]>(entryCompSize);
    auto entryCompDataSpan = Span<byte>{entryCompData.get(), entryCompSize};
    entryCompBuf.read(entryCompDataSpan);

    // Encrypt the entry table with the master key
    ArchiveEncryption::generateNonce(header.headerNonce);
    header.headerSizeEncrypted = static_cast<uint32_t>(entryCompSize + ARCHIVE_MAC_SIZE);
    header.headerSizeOriginal = static_cast<uint32_t>(totalEntrySize);
    header.headerOffset = fileArchive.getPosition();

    auto encHeader = std::make_unique<byte[]>(header.headerSizeEncrypted);
    if (!ArchiveEncryption::encrypt(encHeader.get(), entryCompDataSpan, header.headerNonce, masterKey))
      throw Exception("Header encryption failed.");

    fileArchive.write({encHeader.get(), header.headerSizeEncrypted});

    // 6. Overwrite the placeholder header with final values
    fileArchive.seek(0);
    fileArchive.write({reinterpret_cast<byte *>(&header), sizeof(ArchiveFileHeader)});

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
