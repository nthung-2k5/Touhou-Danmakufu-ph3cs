#include "FileManager.hpp"

// TODO: maybe consider PhysFS?
// #include <physfs.h>

#include "Core/Log.hpp"
#include "Core/Path.hpp"

using namespace danmakufu;

//*******************************************************************
// FileManager
//*******************************************************************
FileManager::FileManager() {
  // if (PHYSFS_init(nullptr) == 0) {
  //   throw Exception("PHYSFS_init() failed");
  // }
}

FileManager::~FileManager() {
  // if (PHYSFS_deinit() == 0) {
  //   DNH_LOG_ERROR("PHYSFS_deinit() failed");
  // }
}

bool FileManager::addArchiveFile(const String& archivePath) {
  String path;
  try {
    path = Path::relative(archivePath, true);
  } catch (const fs::filesystem_error &e) {
    DNH_LOG_ERROR("Failed to resolve archive path [{}]: {}", archivePath, e.what());
    return false;
  }

  // Archive already loaded
  if (mLoadedArchives.contains(path)) {
    DNH_LOG_WARNING("Archive already loaded [{}]", path);
    return true;
  }

  if (path.starts_with("../")) {
    DNH_LOG_ERROR("Archive file [{}] is not located in the base directory", path);
    return false;
  }

  auto archiveFile = ArchiveFile::open(path);
  if (!archiveFile) {
    DNH_LOG_ERROR("Failed to open archive file [{}]: {}", path, archiveFile.error());
    return false;
  }

  const Box<ArchiveFile> archive{&*archiveFile};

  for (const auto &entry : archive->getEntryMap() | views::values) {
    if (mArchiveEntries.contains(entry.fullPath)) {
      DNH_LOG_WARNING("Archive file entry already exists [{}]. Overriding", entry.fullPath);
    }

    ArchiveEntryStore entryStore = {
      .archive = archive.get(),
      .entry = &entry,
      .dataStream = archive->entryBuffer(entry),
    };

    mArchiveEntries.insert_or_assign(entry.fullPath, MOVE(entryStore));
  }

  assert(mLoadedArchives.emplace(path).second);
  return true;
}

bool FileManager::fileExists(const String &path) const {
  const auto simplePath = Path::sanitize(path);
  if (!simplePath) return false;

  return mDirectoryTree.isFile(*simplePath);
}

bool FileManager::directoryExists(const String &path) const {
  const auto simplePath = Path::sanitize(path);
  if (!simplePath) return false;

  return mDirectoryTree.isDirectory(*simplePath);
}

Rc<Stream> FileManager::getFileStream(const String &path) const {
  // Find physical file first
  if (std::error_code ec; fs::is_regular_file(path, ec)) {
    return std::make_shared<FileInputStream>(path);
  }

  const Option<String> normalizedPath = Path::sanitize(path);
  if (!normalizedPath) {
    DNH_LOG_ERROR("Failed to normalize file path [{}]", path);
    return nullptr;
  }

  // Cannot find a physical file, search in the archive entries.
  if (const auto entry = findOptional(mArchiveEntries, *normalizedPath)) {
    return std::make_shared<MemoryStream>(*entry->get().dataStream);
  }

  DNH_LOG_ERROR("File not found in physical storage or archives [{}]", *normalizedPath);
  return nullptr;
}

void FileManager::reset(const path_t &path, const bool updateDirectoryTree) {
  fs::current_path(fs::canonical(path));

  mLoadedArchives.clear();
  mArchiveEntries.clear();

  mDirectoryTree.clear();

  if (updateDirectoryTree) {
    mDirectoryTree.insertAll(fs::directory_iterator(path) |
                             views::filter([](const fs::directory_entry &entry) { return entry.is_regular_file(); }) |
                             views::transform([](const fs::directory_entry &entry) {
                               return entry.path().lexically_relative(fs::current_path()).generic_string();
                             }));
  }
}

//*******************************************************************
// SystemValueManager
//*******************************************************************
const String SystemValueManager::RECORD_SYSTEM = "__RECORD_SYSTEM__";
const String SystemValueManager::RECORD_SYSTEM_GLOBAL = "__RECORD_SYSTEM_GLOBAL__";

SystemValueManager::SystemValueManager() {
  mRecordMap[RECORD_SYSTEM] = std::make_unique<RecordBuffer>();
  mRecordMap[RECORD_SYSTEM_GLOBAL] = std::make_unique<RecordBuffer>();
}

SystemValueManager::~SystemValueManager() = default;

void SystemValueManager::clearRecordBuffer(const String &key) {
  if (!exists(key)) return;
  mRecordMap[key]->clear();
}

bool SystemValueManager::exists(const String &key) const { return mRecordMap.contains(key); }

bool SystemValueManager::exists(const String &keyRecord, const String &keyValue) const {
  const RecordBuffer *record = getRecordBuffer(keyRecord);
  return record != nullptr && record->exists(keyValue);
}

const RecordBuffer *SystemValueManager::getRecordBuffer(const String &key) const {
  if (const auto itr = mRecordMap.find(key); itr != mRecordMap.end()) return itr->second.get();
  return nullptr;
}

// static PHYSFS_Io *createArchiverEntryIo(MemoryStream *mem) {
//   static auto read = [](PHYSFS_Io *io, void *buf, PHYSFS_uint64 len) {
//     auto *stream = static_cast<MemoryStream *>(io->opaque);
//     const auto bytesRead = stream->read({ static_cast<byte *>(buf), len });
//     return static_cast<PHYSFS_sint64>(bytesRead);
//   };
//
//   static auto write = [](PHYSFS_Io * /*io*/, const void * /*buffer*/, PHYSFS_uint64 /*len*/) {
//     // This should never be called since the stream is read-only
//     return -1LL;
//   };
//
//   static auto seek = [](PHYSFS_Io *io, const PHYSFS_uint64 offset) {
//     auto *stream = static_cast<MemoryStream *>(io->opaque);
//     if (offset > stream->length()) {
//       return 0;
//     }
//     stream->position(static_cast<isize>(offset));
//     return 1;
//   };
//
//   static auto tell = [](PHYSFS_Io *io) {
//     auto *stream = static_cast<MemoryStream *>(io->opaque);
//     return stream->position();
//   };
//
//   static auto length = [](PHYSFS_Io *io) {
//     const auto *stream = static_cast<MemoryStream *>(io->opaque);
//     return static_cast<isize>(stream->length());
//   };
//
//   static auto duplicate = [](PHYSFS_Io *io) {
//     const auto *stream = static_cast<MemoryStream *>(io->opaque);
//     auto *newStream = new MemoryStream(*stream);
//     return createArchiverEntryIo(newStream);
//   };
//
//   static auto flush = [](PHYSFS_Io * /*io*/) {
//     // No-op since it's a memory stream
//     return 0;
//   };
//
//   static auto destroy = [](PHYSFS_Io *io) {
//     const auto *stream = static_cast<MemoryStream *>(io->opaque);
//     delete stream;
//   };
//
//   return new PHYSFS_Io{
//     .version = 0,
//     .opaque = mem,
//     .read = read,
//     .write = write,
//     .seek = seek,
//     .tell = tell,
//     .length = length,
//     .duplicate = duplicate,
//     .flush = flush,
//     .destroy = destroy,
//   };
// }
//
// PHYSFS_Archiver archiver = {
//   .version = 0,
//   .info = { .extension = "dat",
//             .description = "Archive file format used by ph3sx engine",
//             .author = "Touhou Danmakufu",
//             .supportsSymlinks = 0 },
//   .openArchive = [](PHYSFS_Io *io, const char *name, const int forWrite, int *claimed) -> void * {
//     assert(io != nullptr);
//     if (forWrite) {
//       PHYSFS_setErrorCode(PHYSFS_ERR_READ_ONLY);
//       return nullptr;
//     }
//     auto archive = ArchiveFile::open(name);
//     if (!archive) {
//       DNH_LOG_ERROR("Failed to open archive {} [{}]", name, archive.error());
//       *claimed = 0;
//       return nullptr;
//     }
//
//     *claimed = 1;
//     io->destroy(io); // unnecessary
//     return &archive.value();
//   },
//   .enumerate =
//       [](void *opaque, const char *dirname, const PHYSFS_EnumerateCallback cb, const char *origdir,
//          void *callbackdata) {
//         for (auto *archive = static_cast<ArchiveFile *>(opaque);
//              const auto &entry : archive->getEntryMap() | views::values) {
//           if (entry.path.starts_with(dirname)) {
//             const String relativePath = entry.path.substr(strlen(dirname));
//             if (!relativePath.empty() && relativePath.front() == '/') {
//               const auto result = cb(callbackdata, origdir, relativePath.c_str());
//
//               if (result == PHYSFS_ENUM_ERROR) {
//                 PHYSFS_setErrorCode(PHYSFS_ERR_APP_CALLBACK);
//                 return PHYSFS_ENUM_ERROR;
//               }
//               if (result == PHYSFS_ENUM_STOP) {
//                 break;
//               }
//             }
//           }
//         }
//
//         return PHYSFS_ENUM_OK;
//       },
//   .openRead = [](void *opaque, const char *filename) -> PHYSFS_Io * {
//     auto *archive = static_cast<ArchiveFile *>(opaque);
//     const auto entry = archive->entryByPath(filename);
//     if (!entry) {
//       PHYSFS_setErrorCode(PHYSFS_ERR_NOT_FOUND);
//       return nullptr;
//     }
//
//     Box<MemoryStream> entryBuf = archive->entryBuffer(*entry);
//     if (!entryBuf) {
//       PHYSFS_setErrorCode(PHYSFS_ERR_IO);
//       return nullptr;
//     }
//
//     return createArchiverEntryIo(entryBuf.release());
//   },
//   .openWrite = [](void * /*opaque*/, const char * /*filename*/) -> PHYSFS_Io * {
//     PHYSFS_setErrorCode(PHYSFS_ERR_READ_ONLY);
//     return nullptr;
//   },
//   .openAppend = [](void * /*opaque*/, const char * /*filename*/) -> PHYSFS_Io * {
//     PHYSFS_setErrorCode(PHYSFS_ERR_READ_ONLY);
//     return nullptr;
//   },
//   .remove =
//       [](void * /*opaque*/, const char * /*filename*/) {
//         PHYSFS_setErrorCode(PHYSFS_ERR_READ_ONLY);
//         return 0;
//       },
//
//   .mkdir =
//       [](void * /*opaque*/, const char * /*filename*/) {
//         PHYSFS_setErrorCode(PHYSFS_ERR_READ_ONLY);
//         return 0;
//       },
//   .closeArchive =
//       [](void *opaque) {
//         delete static_cast<ArchiveFile *>(opaque);
//       },
// };
