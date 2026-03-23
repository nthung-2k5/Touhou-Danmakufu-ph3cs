#include "ArchiveFile.hpp"
#include "CompressorStream.hpp"
#include <Version.hpp>

using namespace danmakufu;

//*******************************************************************
// ArchiveFile
//*******************************************************************
ArchiveFile::ArchiveFile(const String &path, const size_t readOffset)
    : mBasePath{path}, mFile{new FileInputStream}, mGlobalReadOffset{readOffset} {
  mBaseDir = PathProperty::GetDirectoryWithoutModuleDirectory(path);
  mBaseDir = PathProperty::ReplaceYenToSlash(mBaseDir);
  mBaseDir = PathProperty::AppendSlash(mBaseDir);
}

bool ArchiveFile::OpenFile() const {
  if (!mFile->is_open()) {
    mFile->open(mBasePath, std::ios::in | std::ios::binary);
    return mFile->is_open();
  }
  return true;
}

bool ArchiveFile::Open() {
  if (!this->OpenFile()) return false;
  if (mEntryMap.size() != 0) return true;

  bool res = true;
  try {
    // Read and verify the archive header (stored in plaintext)
    ArchiveFileHeader header{};
    mFile->seekg(static_cast<std::streamoff>(mGlobalReadOffset), std::ios::beg);
    mFile->read(reinterpret_cast<char *>(&header), sizeof(ArchiveFileHeader));

    if (memcmp(header.magic, ArchiveEncryption::HEADER_ARCHIVEFILE, ArchiveFileHeader::MAGIC_LENGTH) != 0) {
      Logger::WriteError("File is not a ph3sx data archive");
      throw Exception();
    }
    if (header.version != DATA_VERSION_ARCHIVE) {
      Logger::WriteError("Core version not compatible with engine version");
      throw Exception();
    }

    // Derive master key from the stored salt
    if (!ArchiveEncryption::DeriveKey(mMasterKey, ArchiveEncryption::ARCHIVE_ENCRYPTION_KEY, header.salt)) {
      Logger::WriteError("Core key derivation failed");
      throw Exception();
    }

    // Read the encrypted+compressed entry table
    mFile->seekg(static_cast<std::streamoff>(mGlobalReadOffset + header.headerOffset), std::ios::beg);
    ByteBuffer encHeaderBuf(header.headerSizeEncrypted);
    mFile->read(encHeaderBuf.GetPointer(), static_cast<std::streamsize>(header.headerSizeEncrypted));

    // Decrypt
    size_t decSize = header.headerSizeEncrypted - ARCHIVE_MAC_SIZE;
    const auto decHeaderBuf = std::make_unique<uint8_t[]>(decSize);
    if (!ArchiveEncryption::Decrypt(decHeaderBuf.get(), reinterpret_cast<const uint8_t *>(encHeaderBuf.GetPointer()),
                                    header.headerSizeEncrypted, header.headerNonce, mMasterKey)) {
      Logger::WriteError("Failed to decrypt archive header");
      throw Exception();
    }

    // Decompress
    ByteBuffer compBuf(decSize);
    memcpy(compBuf.GetPointer(), decHeaderBuf.get(), decSize);

    std::stringstream bufInfo;
    if (!CompressorStream::inflate(compBuf, bufInfo, decSize)) {
      Logger::WriteError("Failed to decompress archive header");
      throw Exception();
    }

    bufInfo.clear();
    bufInfo.seekg(0, std::ios::beg);
    mFile->clear();

    // Deserialise entries
    Poco::BinaryReader reader{bufInfo};
    for (uint32_t iEntry = 0; iEntry < header.entryCount; ++iEntry) {
      ArchiveFileEntry entry;

      uint32_t sizeEntry = 0;
      reader >> sizeEntry;
      entry.readEntryRecord(reader);
      entry.index = iEntry;

      mEntryMap.insert(std::make_pair(mBaseDir + entry.path, entry));
    }

    res = true;
  } catch (...) {
    res = false;
  }

  return res;
}

void ArchiveFile::Close() {
  mFile->close();
  mEntryMap.clear();
}

BTreeSet<String> ArchiveFile::GetFileList() const {
  BTreeSet<String> res;
  for (const auto &entry : mEntryMap | views::values)
    res.insert(entry.path);
  return res;
}

const ArchiveFileEntry *ArchiveFile::GetEntryByPath(const String &name) const {
  const auto itr = mEntryMap.find(name);
  if (itr != mEntryMap.end()) return &itr->second;
  return nullptr;
}

Box<MemoryStream> ArchiveFile::CreateEntryBuffer(ArchiveFileEntry *entry) {
  // Core file somehow closed; try to reopen
  if (!OpenFile()) {
    Logger::WriteError(std::format("CreateEntryBuffer: Cannot open archive file for reading.\r\n"
                                   L"\t[{}] in [{}]",
                                   entry->fullPath, PathProperty::ReduceModuleDirectory(GetPath()).c_str()));
    return {};
  }

  // Empty file
  if (entry->sizeStored == 0) return std::make_unique<MemoryStream>();

  // Read encrypted bytes
  mFile->seekg(static_cast<std::streamoff>(mGlobalReadOffset + entry->offsetPos), std::ios::beg);
  MemoryStream encBuf(entry->sizeStored);
  mFile->read(encBuf.getBuffer().data(), entry->sizeStored);
  mFile->clear();

  // Derive per-entry key and decrypt
  uint8_t entryKey[ARCHIVE_KEY_SIZE];
  ArchiveEncryption::deriveEntryKey(entryKey, mMasterKey, entry->index);

  size_t decSize = entry->sizeStored - ARCHIVE_MAC_SIZE;
  const auto decBuf = std::make_unique<uint8_t[]>(decSize);
  if (!ArchiveEncryption::decrypt(decBuf.get(), encBuf.getBuffer(), entry->sizeStored, entry->nonce, entryKey)) {
    Logger::WriteError(std::format(L"CreateEntryBuffer: Decryption failed for [{}]", entry->path));
    return {};
  }

  auto res = std::make_unique<MemoryStream>();

  switch (entry->compressionType) {
  case ArchiveFileEntry::CT_NONE: {
    res.reset(new MemoryStream(decSize));
    memcpy(res->GetPointer(), decBuf.get(), decSize);
    break;
  }
  case ArchiveFileEntry::CT_ZSTD: {
    ByteBuffer rawBuf(decSize);
    memcpy(rawBuf.GetPointer(), decBuf.get(), decSize);

    size_t sizeVerif = 0;
    if (auto oSize = CompressorStream::inflate(rawBuf, *res, decSize))
      sizeVerif = *oSize;
    else {
      Logger::WriteError(std::format(L"CreateEntryBuffer: Decompression failed for [%s]", entry->path.c_str()));
      return {};
    }

    if (sizeVerif != entry->sizeFull) {
      Logger::WriteError(std::format(L"CreateEntryBuffer: Size mismatch; expected %d bytes, got %d bytes\r\n\t[%s]",
                                     entry->sizeFull, sizeVerif, entry->path.c_str()));
    }
    break;
  }
  }

  res->seek(0);
  return res;
}
