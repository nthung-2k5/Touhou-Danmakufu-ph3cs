#pragma once

#include "../pch.h"

#include "File.hpp"
#include "ArchiveEncryption.hpp"

namespace gstd {
	//*******************************************************************
	//ArchiveFileEntry
	//*******************************************************************
	class FileArchiver;
	class ArchiveFile;

#pragma pack(push, 1)
	struct ArchiveFileHeader {
		enum : uint32_t { MAGIC_LENGTH = 8 };

		char     magic[MAGIC_LENGTH];              // "DNHA3\0\0\0"
		uint32_t version;
		uint32_t entryCount;
		uint64_t headerOffset;                     // file offset of the encrypted entry table
		uint32_t headerSizeEncrypted;              // encrypted size (compressed + MAC)
		uint32_t headerSizeOriginal;               // original (pre-compression) size
		uint8_t  salt[ARCHIVE_SALT_SIZE];          // 16 bytes — BLAKE2b salt for key derivation
		uint8_t  headerNonce[ARCHIVE_NONCE_SIZE];  // 24 bytes — nonce for header decryption
	};
#pragma pack(pop)

	class ArchiveFileEntry {
	public:
		enum TypeCompression : uint8_t {
			CT_NONE = 0,
			CT_ZSTD = 1,
		};

		std::wstring path;
		TypeCompression compressionType;
		uint32_t sizeFull;        // original uncompressed size
		uint32_t sizeStored;      // encrypted size on disk (= compressed_size + ARCHIVE_MAC_SIZE)
		uint64_t offsetPos;       // byte offset in the archive file
		uint8_t  nonce[ARCHIVE_NONCE_SIZE]; // 24 bytes — per-entry encryption nonce

		uint32_t index;           // entry index (populated during Open(), NOT serialised)

		std::wstring fullPath;    // without module dir

		ArchiveFileEntry() :
			compressionType(CT_NONE),
			sizeFull(0), sizeStored(0), offsetPos(0),
			nonce{}, index(0) {}
		ArchiveFileEntry(const std::wstring& path) :
			path(path),
			compressionType(CT_NONE),
			sizeFull(0), sizeStored(0), offsetPos(0),
			nonce{}, index(0) {}

		size_t GetRecordSize() const {
			return (path.size() * sizeof(wchar_t) + sizeof(uint32_t)   // string + length prefix
				+ sizeof(TypeCompression) + sizeof(uint32_t) * 2 + sizeof(uint64_t)
				+ ARCHIVE_NONCE_SIZE);
		}

		void _WriteEntryRecord(std::stringstream& buf);
		void _ReadEntryRecord(std::stringstream& buf);
	};

	//*******************************************************************
	//FileArchiver
	//*******************************************************************
	class FileArchiver {
	public:
		using CbSetStatus   = std::function<void(const std::wstring&)>;
		using CbSetProgress = std::function<void(float)>;
	private:
		std::list<unique_ptr<ArchiveFileEntry>> listEntry_;
	public:
		FileArchiver();
		virtual ~FileArchiver();

		void AddEntry(unique_ptr<ArchiveFileEntry>&& entry) {
			listEntry_.push_back(MOVE(entry));
		}
		bool CreateArchiveFile(const std::wstring& baseDir, const std::wstring& pathArchive,
			CbSetStatus cbStatus, CbSetProgress cbProgress);
	};

	//*******************************************************************
	//ArchiveFile
	//*******************************************************************
	class ArchiveFile {
		std::wstring basePath_;
		std::wstring baseDir_;

		shared_ptr<File> file_;
		size_t globalReadOffset_;
		uint8_t masterKey_[ARCHIVE_KEY_SIZE];

		std::map<std::wstring, ArchiveFileEntry> mapEntry_;
	public:
		ArchiveFile(const std::wstring& path, size_t readOffset);
		virtual ~ArchiveFile();

		bool OpenFile();

		bool Open();
		void Close();

		shared_ptr<File> GetFile() { return file_; }
		const std::wstring& GetPath() const { return basePath_; }
		const std::wstring& GetBaseDirectory() const { return baseDir_; }

		auto& GetEntryMap() { return mapEntry_; }
		const auto& GetEntryMap() const { return mapEntry_; }

		std::set<std::wstring> GetFileList() const;
		const ArchiveFileEntry* GetEntryByPath(const std::wstring& name) const;

		unique_ptr<ByteBuffer> CreateEntryBuffer(ArchiveFileEntry* entry);
	};
}