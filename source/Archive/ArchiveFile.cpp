#include "ArchiveFile.hpp"
#include "CompressorStream.hpp"
#include <Version.hpp>

#include <Util/Log.hpp>
#include <Util/Memory.hpp>
#include <Util/VLArray.hpp>
#include <memory>

using namespace danmakufu;

//*******************************************************************
// ArchiveFile
//*******************************************************************
ArchiveFile::ArchiveFile(String path, const size_t readOffset)
    : mBasePath{MOVE(path)}, mFile(new FileInputStream(mBasePath)), mGlobalReadOffset{readOffset} {
  mBaseDir = fs::relative(mBasePath).parent_path().string();
}

bool ArchiveFile::open() {
  if (!mFile->isOpen()) return false;
  if (!mEntryMap.empty()) return true;

  try {
    // Read and verify the archive header (stored in plaintext)
    ArchiveFileHeader header{};
    mFile->seek(mGlobalReadOffset);
    mFile->read(memory::asWritableBytes(header));

    if (ranges::equal(header.magic, ArchiveEncryption::HEADER_ARCHIVEFILE)) {
      Log::Error() << "File is not a ph3sx data archive";
      throw Exception();
    }

    if (header.version != DATA_VERSION_ARCHIVE) {
      Log::Error() << "Archive version not compatible with engine version";
      throw Exception();
    }

    // Derive master key from the stored salt
    if (!ArchiveEncryption::deriveKey(mMasterKey, ArchiveEncryption::ARCHIVE_ENCRYPTION_KEY, header.salt)) {
      Log::Error() << "Archive key derivation failed";
      throw Exception();
    }

    // Read the encrypted+compressed entry table
    assert(mFile->getPosition() == mGlobalReadOffset + sizeof(ArchiveFileHeader));
    mFile->seek(mGlobalReadOffset + header.headerOffset);
    MemoryStream encHeaderBuf(header.headerSizeEncrypted);
    mFile->copyTo(encHeaderBuf);

    // Decrypt
    const size_t decSize = header.headerSizeEncrypted - ARCHIVE_MAC_SIZE;
    MemoryStream decHeaderBuf(decSize);
    if (!ArchiveEncryption::decrypt(decHeaderBuf.getBuffer(), encHeaderBuf.getBuffer(), header.headerNonce,
                                    mMasterKey)) {
      Log::Error() << "Failed to decrypt archive header";
      throw Exception();
    }

    // Decompress
    MemoryStream compBuf(decSize);
    decHeaderBuf.seek(0);
    decHeaderBuf.copyTo(compBuf);

    compBuf.seek(0);
    MemoryStream bufInfo;
    if (!CompressorStream::inflate(compBuf, bufInfo, decSize)) {
      Log::Error() << "Failed to decompress archive header";
      throw Exception();
    }

    bufInfo.seek(0);

    // Deserialize entries
    BinaryReader reader{bufInfo};
    for (uint32_t index = 0; index < header.entryCount; ++index) {
      ArchiveFileEntry entry;

      auto entrySize = reader.read<uint32_t>();
      entry.readEntryRecord(reader);
      entry.index = index;

      mEntryMap.insert(std::make_pair(mBaseDir / entry.path, entry));
    }

    return true;
  } catch (...) {
    return false;
  }
}

void ArchiveFile::close() {
  mFile->close();
  mEntryMap.clear();
}

BTreeSet<String> ArchiveFile::getFileList() const {
  BTreeSet<String> res;
  for (const auto &entry : mEntryMap | views::values) {
    res.insert(entry.path);
  }
  return res;
}

const ArchiveFileEntry *ArchiveFile::getEntryByPath(const String &name) const {
  const auto itr = mEntryMap.find(name);
  if (itr != mEntryMap.end()) return &itr->second;
  return nullptr;
}

Box<MemoryStream> ArchiveFile::createEntryBuffer(ArchiveFileEntry *entry) {
  // Archive file somehow closed; try to reopen
  if (!mFile->isOpen()) {
    Log::Error() << std::format("CreateEntryBuffer: Cannot open archive file for reading.\r\n"
                                   L"\t[{}] in [{}]",
                                   entry->fullPath, PathProperty::ReduceModuleDirectory(getPath()).c_str()));
    return nullptr;
  }

  // Empty file
  if (entry->sizeStored == 0) return std::make_unique<MemoryStream>();

  // Read encrypted bytes
  mFile->seek(mGlobalReadOffset + entry->offsetPos);
  VLArray<byte> encBuf(entry->sizeStored);
  mFile->read(encBuf);

  // Derive per-entry key and decrypt
  Array<byte, ARCHIVE_KEY_SIZE> entryKey;
  ArchiveEncryption::deriveEntryKey(entryKey, mMasterKey, entry->index);

  const size_t decSize = entry->sizeStored - ARCHIVE_MAC_SIZE;
  VLArray<byte> decBuf(decSize);
  if (!ArchiveEncryption::decrypt(decBuf, encBuf, entry->nonce, entryKey)) {
    Log::Error() << std::format("CreateEntryBuffer: Decryption failed for [{}]", entry->path);
    return {};
  }

  auto res = std::make_unique<MemoryStream>();

  switch (entry->compressionType) {
  case ArchiveFileEntry::CompressionType::NONE: {
    res = std::make_unique<MemoryStream>(decBuf);
    break;
  }
  case ArchiveFileEntry::CompressionType::ZSTD: {
    res = std::make_unique<MemoryStream>(decBuf);

    size_t sizeVerif = 0;
    if (const auto oSize = CompressorStream::inflate(*res, *res, decSize)) {
      sizeVerif = *oSize;
    } else {
      Log::Error() << std::format("CreateEntryBuffer: Decompression failed for [{}]", entry->path);
      return {};
    }

    if (sizeVerif != entry->sizeFull) {
      Log::Error() << std::format("CreateEntryBuffer: Size mismatch; expected {} bytes, got {} bytes\r\n\t[{}]",
                                entry->sizeFull, sizeVerif, entry->path);
    }
    break;
  }
  }

  res->seek(0);
  return res;
}
