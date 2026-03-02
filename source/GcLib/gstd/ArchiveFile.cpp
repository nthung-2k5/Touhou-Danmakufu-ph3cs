#include "source/GcLib/pch.h"
#include "ArchiveFile.hpp"

#include "Logger.hpp"
#include "CompressorStream.hpp"

using namespace gstd;

//*******************************************************************
//ArchiveFileEntry
//*******************************************************************
void ArchiveFileEntry::_WriteEntryRecord(std::stringstream& buf) {
	uint32_t nameSize = (uint32_t)path.size();
	buf.write((char*)&nameSize, sizeof(uint32_t));
	buf.write((char*)path.data(), nameSize * sizeof(wchar_t));

	buf.write((char*)&compressionType, sizeof(TypeCompression));
	buf.write((char*)&sizeFull,   sizeof(uint32_t));
	buf.write((char*)&sizeStored, sizeof(uint32_t));
	buf.write((char*)&offsetPos,  sizeof(uint64_t));
	buf.write((char*)nonce,       ARCHIVE_NONCE_SIZE);
	// 'index' is runtime-only and is NOT serialised
}
void ArchiveFileEntry::_ReadEntryRecord(std::stringstream& buf) {
	uint32_t pathSize = 0;
	buf.read((char*)&pathSize, sizeof(uint32_t));
	path.resize(pathSize);
	buf.read((char*)path.data(), pathSize * sizeof(wchar_t));

	buf.read((char*)&compressionType, sizeof(TypeCompression));
	buf.read((char*)&sizeFull,   sizeof(uint32_t));
	buf.read((char*)&sizeStored, sizeof(uint32_t));
	buf.read((char*)&offsetPos,  sizeof(uint64_t));
	buf.read((char*)nonce,       ARCHIVE_NONCE_SIZE);
}

//*******************************************************************
//FileArchiver
//*******************************************************************
FileArchiver::FileArchiver() {}
FileArchiver::~FileArchiver() {}

bool FileArchiver::CreateArchiveFile(const std::wstring& baseDir, const std::wstring& pathArchive,
	CbSetStatus cbStatus, CbSetProgress cbProgress)
{
	if (cbStatus)   cbStatus(L"");
	if (cbProgress) cbProgress(0.0f);

	// 1. Generate random salt and derive master key
	uint8_t salt[ARCHIVE_SALT_SIZE];
	ArchiveEncryption::GenerateSalt(salt);

	uint8_t masterKey[ARCHIVE_KEY_SIZE];
	if (!ArchiveEncryption::DeriveKey(masterKey, ArchiveEncryption::ARCHIVE_ENCRYPTION_KEY, salt))
		throw gstd::wexception("Key derivation failed");

	// 2. Open output file directly (encryption is now inline)
	std::fstream fileArchive;
	fileArchive.open(pathArchive, std::ios::in | std::ios::out | std::ios::binary | std::ios::trunc);
	if (!fileArchive.is_open()) {
		throw gstd::wexception(StringUtility::Format(
			L"Cannot create an archive at [%s].", pathArchive.c_str()).c_str());
	}

	try {
		// 3. Write a placeholder header (will be overwritten at the end)
		ArchiveFileHeader header{};
		memcpy(header.magic, ArchiveEncryption::HEADER_ARCHIVEFILE, ArchiveFileHeader::MAGIC_LENGTH);
		header.version    = DATA_VERSION_ARCHIVE;
		header.entryCount = (uint32_t)listEntry_.size();
		memcpy(header.salt, salt, ARCHIVE_SALT_SIZE);
		fileArchive.write((char*)&header, sizeof(ArchiveFileHeader));

		if (cbProgress) cbProgress(0.1f);
		float progressStep = (0.75f - 0.10f) / (float)listEntry_.size();

		// 4. Compress and encrypt each file entry
		size_t iEntry = 0;
		for (auto& entry : listEntry_) {
			if (cbStatus)
				cbStatus(StringUtility::Format(L"Processing [%s]", entry->path.c_str()));

			std::wstring filePath = baseDir + entry->path;
			std::ifstream file(filePath, std::ios::binary);
			if (!file.is_open())
				throw gstd::wexception(StringUtility::Format(
					L"Cannot open file for reading. [%s]", entry->path.c_str()));

			file.seekg(0, std::ios::end);
			entry->sizeFull = (uint32_t)file.tellg();
			file.seekg(0, std::ios::beg);

			// Small files don't benefit from compression
			if (entry->sizeFull < 0x100)
				entry->compressionType = ArchiveFileEntry::CT_NONE;

			// Compress
			std::stringstream compBuf;
			size_t sizeCompressed = entry->sizeFull;

			if (entry->compressionType == ArchiveFileEntry::CT_ZSTD && entry->sizeFull > 0) {
				if (auto oRes = CompressorStream::Deflate(file, compBuf, entry->sizeFull))
					sizeCompressed = *oRes;
				else
					throw gstd::wexception("CompressorStream::Deflate failed");
			}
			else {
				entry->compressionType = ArchiveFileEntry::CT_NONE;
				if (entry->sizeFull > 0)
					compBuf << file.rdbuf();
			}
			file.close();

			entry->offsetPos = (uint64_t)fileArchive.tellp();

			if (sizeCompressed > 0) {
				// Derive per-entry key and generate a fresh nonce
				uint8_t entryKey[ARCHIVE_KEY_SIZE];
				ArchiveEncryption::DeriveEntryKey(entryKey, masterKey, (uint64_t)iEntry);
				ArchiveEncryption::GenerateNonce(entry->nonce);

				// Read compressed bytes
				compBuf.seekg(0);
				std::string compData(sizeCompressed, '\0');
				compBuf.read(compData.data(), (std::streamsize)sizeCompressed);

				// Encrypt and write
				entry->sizeStored = (uint32_t)(sizeCompressed + ARCHIVE_MAC_SIZE);
				auto encBuf = make_unique<uint8_t[]>(entry->sizeStored);
				if (!ArchiveEncryption::Encrypt(encBuf.get(),
					reinterpret_cast<const uint8_t*>(compData.data()),
					sizeCompressed, entry->nonce, entryKey))
					throw gstd::wexception("Encryption failed");

				fileArchive.write(reinterpret_cast<char*>(encBuf.get()), entry->sizeStored);
			}
			else {
				entry->sizeStored = 0;
			}

			if (cbProgress)
				cbProgress(0.1f + progressStep * (float)iEntry);
			++iEntry;
		}

		if (cbStatus)   cbStatus(L"Writing entry table");
		if (cbProgress) cbProgress(0.75f);

		// 5. Serialise entry table, compress, encrypt, write
		std::stringstream entryBuf;
		size_t totalEntrySize = 0;
		for (auto& entry : listEntry_) {
			uint32_t sz = (uint32_t)entry->GetRecordSize();
			entryBuf.write((char*)&sz, sizeof(uint32_t));
			entry->_WriteEntryRecord(entryBuf);
			totalEntrySize += sz + sizeof(uint32_t);
		}

		// Compress the entry table
		std::stringstream entryCompBuf;
		entryBuf.seekg(0);
		if (!CompressorStream::Deflate(entryBuf, entryCompBuf, totalEntrySize))
			throw gstd::wexception("Failed to compress entry table.");

		entryCompBuf.seekg(0, std::ios::end);
		size_t entryCompSize = (size_t)entryCompBuf.tellg();
		entryCompBuf.seekg(0);
		std::string entryCompData(entryCompSize, '\0');
		entryCompBuf.read(entryCompData.data(), (std::streamsize)entryCompSize);

		// Encrypt the entry table with the master key
		ArchiveEncryption::GenerateNonce(header.headerNonce);
		header.headerSizeEncrypted = (uint32_t)(entryCompSize + ARCHIVE_MAC_SIZE);
		header.headerSizeOriginal  = (uint32_t)totalEntrySize;
		header.headerOffset        = (uint64_t)fileArchive.tellp();

		auto encHeader = make_unique<uint8_t[]>(header.headerSizeEncrypted);
		if (!ArchiveEncryption::Encrypt(encHeader.get(),
			reinterpret_cast<const uint8_t*>(entryCompData.data()),
			entryCompSize, header.headerNonce, masterKey))
			throw gstd::wexception("Header encryption failed.");

		fileArchive.write(reinterpret_cast<char*>(encHeader.get()), header.headerSizeEncrypted);

		// 6. Overwrite the placeholder header with final values
		fileArchive.seekp(0, std::ios::beg);
		fileArchive.write((char*)&header, sizeof(ArchiveFileHeader));

		fileArchive.close();
	}
	catch (...) {
		fileArchive.close();
		::DeleteFileW(pathArchive.c_str());
		throw;
	}

	if (cbStatus)   cbStatus(L"Done");
	if (cbProgress) cbProgress(1.0f);

	return true;
}

//*******************************************************************
//ArchiveFile
//*******************************************************************
ArchiveFile::ArchiveFile(const std::wstring& path, size_t readOffset) {
	file_.reset(new File(path));

	basePath_ = path;
	baseDir_  = PathProperty::GetDirectoryWithoutModuleDirectory(path);
	baseDir_  = PathProperty::ReplaceYenToSlash(baseDir_);
	baseDir_  = PathProperty::AppendSlash(baseDir_);

	globalReadOffset_ = readOffset;
	memset(masterKey_, 0, sizeof(masterKey_));
}
ArchiveFile::~ArchiveFile() {
	Close();
}

bool ArchiveFile::OpenFile() {
	if (!file_->IsOpen()) {
		bool res = file_->Open(File::AccessType::READ);
		return res;
	}
	return true;
}
bool ArchiveFile::Open() {
	if (!this->OpenFile())
		return false;
	if (mapEntry_.size() != 0)
		return true;

	std::fstream& stream = file_->GetFileHandle();

	bool res = true;
	try {
		// Read and verify the archive header (stored in plaintext)
		ArchiveFileHeader header{};
		stream.seekg((std::streamoff)globalReadOffset_, std::ios::beg);
		stream.read((char*)&header, sizeof(ArchiveFileHeader));

		if (memcmp(header.magic, ArchiveEncryption::HEADER_ARCHIVEFILE, ArchiveFileHeader::MAGIC_LENGTH) != 0) {
			Logger::WriteError("File is not a ph3sx data archive");
			throw wexception();
		}
		if (header.version != DATA_VERSION_ARCHIVE) {
			Logger::WriteError("Archive version not compatible with engine version");
			throw wexception();
		}

		// Derive master key from the stored salt
		if (!ArchiveEncryption::DeriveKey(masterKey_,
			ArchiveEncryption::ARCHIVE_ENCRYPTION_KEY, header.salt))
		{
			Logger::WriteError("Archive key derivation failed");
			throw wexception();
		}

		// Read the encrypted+compressed entry table
		stream.seekg((std::streamoff)(globalReadOffset_ + header.headerOffset), std::ios::beg);
		ByteBuffer encHeaderBuf(header.headerSizeEncrypted);
		stream.read(encHeaderBuf.GetPointer(), (std::streamsize)header.headerSizeEncrypted);

		// Decrypt
		size_t decSize = header.headerSizeEncrypted - ARCHIVE_MAC_SIZE;
		auto decHeaderBuf = make_unique<uint8_t[]>(decSize);
		if (!ArchiveEncryption::Decrypt(decHeaderBuf.get(),
			reinterpret_cast<const uint8_t*>(encHeaderBuf.GetPointer()),
			header.headerSizeEncrypted, header.headerNonce, masterKey_))
		{
			Logger::WriteError("Failed to decrypt archive header");
			throw wexception();
		}

		// Decompress
		ByteBuffer compBuf(decSize);
		memcpy(compBuf.GetPointer(), decHeaderBuf.get(), decSize);

		std::stringstream bufInfo;
		if (!CompressorStream::Inflate(compBuf, bufInfo, decSize)) {
			Logger::WriteError("Failed to decompress archive header");
			throw wexception();
		}

		bufInfo.clear();
		bufInfo.seekg(0, std::ios::beg);
		stream.clear();

		// Deserialise entries
		for (uint32_t iEntry = 0; iEntry < header.entryCount; ++iEntry) {
			ArchiveFileEntry entry;

			uint32_t sizeEntry = 0;
			bufInfo.read((char*)&sizeEntry, sizeof(uint32_t));
			entry._ReadEntryRecord(bufInfo);
			entry.index = iEntry;

			mapEntry_.insert(std::make_pair(baseDir_ + entry.path, entry));
		}

		res = true;
	}
	catch (...) {
		res = false;
	}

	return res;
}
void ArchiveFile::Close() {
	file_->Close();
	mapEntry_.clear();
}

std::set<std::wstring> ArchiveFile::GetFileList() const {
	std::set<std::wstring> res;
	for (auto& [path, entry] : mapEntry_)
		res.insert(entry.path);
	return res;
}
const ArchiveFileEntry* ArchiveFile::GetEntryByPath(const std::wstring& name) const {
	auto itr = mapEntry_.find(name);
	if (itr != mapEntry_.end())
		return &itr->second;
	return nullptr;
}

unique_ptr<ByteBuffer> ArchiveFile::CreateEntryBuffer(ArchiveFileEntry* entry) {
	// Archive file somehow closed; try to reopen
	if (!file_->IsOpen())
		OpenFile();

	std::fstream& stream = file_->GetFileHandle();
	if (!stream.is_open()) {
		Logger::WriteError(StringUtility::Format(
			L"CreateEntryBuffer: Cannot open archive file for reading.\r\n"
			L"\t[%s] in [%s]", entry->fullPath.c_str(),
			PathProperty::ReduceModuleDirectory(GetPath()).c_str()));
		return {};
	}

	// Empty file
	if (entry->sizeStored == 0)
		return make_unique<ByteBuffer>();

	// Read encrypted bytes
	stream.seekg((std::streamoff)(globalReadOffset_ + entry->offsetPos), std::ios::beg);
	ByteBuffer encBuf(entry->sizeStored);
	stream.read(encBuf.GetPointer(), (std::streamsize)entry->sizeStored);
	stream.clear();

	// Derive per-entry key and decrypt
	uint8_t entryKey[ARCHIVE_KEY_SIZE];
	ArchiveEncryption::DeriveEntryKey(entryKey, masterKey_, entry->index);

	size_t decSize = entry->sizeStored - ARCHIVE_MAC_SIZE;
	auto decBuf = make_unique<uint8_t[]>(decSize);
	if (!ArchiveEncryption::Decrypt(decBuf.get(),
		reinterpret_cast<const uint8_t*>(encBuf.GetPointer()),
		entry->sizeStored, entry->nonce, entryKey))
	{
		Logger::WriteError(StringUtility::Format(
			L"CreateEntryBuffer: Decryption failed for [%s]", entry->path.c_str()));
		return {};
	}

	auto res = make_unique<ByteBuffer>();

	switch (entry->compressionType) {
	case ArchiveFileEntry::CT_NONE:
	{
		res.reset(new ByteBuffer(decSize));
		memcpy(res->GetPointer(), decBuf.get(), decSize);
		break;
	}
	case ArchiveFileEntry::CT_ZSTD:
	{
		ByteBuffer rawBuf(decSize);
		memcpy(rawBuf.GetPointer(), decBuf.get(), decSize);

		size_t sizeVerif = 0;
		if (auto oSize = CompressorStream::Inflate(rawBuf, *res, decSize))
			sizeVerif = *oSize;
		else {
			Logger::WriteError(StringUtility::Format(
				L"CreateEntryBuffer: Decompression failed for [%s]", entry->path.c_str()));
			return {};
		}

		if (sizeVerif != entry->sizeFull) {
			Logger::WriteError(StringUtility::Format(
				L"CreateEntryBuffer: Size mismatch; expected %d bytes, got %d bytes\r\n\t[%s]",
				entry->sizeFull, sizeVerif, entry->path.c_str()));
		}
		break;
	}
	}

	res->Seek(0);
	return res;
}

