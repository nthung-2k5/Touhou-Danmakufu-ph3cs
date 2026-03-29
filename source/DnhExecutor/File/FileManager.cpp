#include "FileManager.hpp"

// TODO: maybe consider PhysFS?
// #include <physfs.h>

#include <Core/Log.hpp>
#include <Core/Path.hpp>

using namespace danmakufu;

//*******************************************************************
// FileManager
//*******************************************************************
FileManager::FileManager() {
  // if (PHYSFS_init(nullptr) == 0) {
  //   throw Exception("PHYSFS_init() failed");
  // }

  mLoadThread = std::make_shared<LoadThread>();
  mLoadThread->start();
}

FileManager::~FileManager() {
  Lock lock(mMutex);
  if (mLoadThread) {
    mLoadThread->stop();
    mLoadThread->join();
    mLoadThread = nullptr;
  }

  // if (PHYSFS_deinit() == 0) {
  //   DNH_LOG_ERROR("PHYSFS_deinit() failed");
  // }
}

bool FileManager::addArchiveFile(path_t archivePath) {
  try {
    archivePath = fs::canonical(archivePath);
  } catch (const fs::filesystem_error &e) {
    DNH_LOG_ERROR("Failed to resolve archive path [{}]: {}", archivePath.string(), e.what());
    return false;
  }

  String archivePathString = archivePath.generic_string();

  // Archive already loaded
  if (mArchives.contains(archivePath)) {
    DNH_LOG_WARNING("Archive already loaded [{}]", archivePathString);
    return true;
  }

  if (!archivePathString.starts_with(mBaseDirectory)) {
    DNH_LOG_ERROR("Archive file [{}] is not located in the base directory [{}]", archivePathString, mBaseDirectory);
    return false;
  }

  auto archiveFile = ArchiveFile::open(archivePath);
  if (!archiveFile) {
    DNH_LOG_ERROR("Failed to open archive file [{}]: {}", archivePathString, archiveFile.error());
    return false;
  }

  Box<ArchiveFile> archive{&*archiveFile};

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

  mArchives.insert_or_assign(archivePath, MOVE(archive));
  return true;
}

bool FileManager::removeArchiveFile(const path_t &archivePath) {
  return mArchives.erase(fs::canonical(archivePath)) > 0;
}

Option<ConstRef<Box<ArchiveFile>>> FileManager::getArchiveFile(const path_t &archivePath) const {
  return findOptional(mArchives, fs::canonical(archivePath));
}

Option<ConstRef<FileManager::ArchiveEntryStore>> FileManager::getArchiveFileEntry(const path_t &path) const {
  return findOptional(mArchiveEntries, Path::normalize(path));
}

Vec<String> FileManager::getArchiveFilesInDirectory(const String &directory, const bool searchRecursive) const {
  const String normalizedDirectory = Path::normalize(directory);

  return mArchiveEntries | views::values | views::filter([&](const ArchiveEntryStore &entryStore) {
           const Str parentPath = Path::getDirectoryName(entryStore.entry->fullPath);
           return parentPath == normalizedDirectory ||
                  (searchRecursive && parentPath.starts_with(normalizedDirectory + "/"));
         }) |
         views::transform([](const ArchiveEntryStore &entryStore) { return entryStore.entry->fullPath; }) |
         ranges::to<Vec<String>>();
}

BTreeSet<String> FileManager::getArchiveSubDirectoriesInDirectory(const String &dir) const {
  BTreeSet<String> res;

  String dirNoModule = Path::GetPathWithoutModuleDirectory(dir);
  dirNoModule = Path::AppendSlash(dirNoModule);

  for (const auto &entryData : mArchiveEntries | views::values) {
    ArchiveFileEntry *pEntry = entryData.entry;

    if (pEntry->fullPath._Starts_with(dirNoModule)) {
      size_t pos = pEntry->fullPath.find_first_of(L"/", dirNoModule.size());

      if (pos != String::npos) { // If the substr is a directory
        String subDir = pEntry->fullPath.substr(0, pos);
        subDir = Path::AppendSlash(subDir);

        res.insert(subDir);
      }
    }
  }

  return res;
}

bool FileManager::isArchiveFileExists(const path_t &path) const {
  const auto entry = getArchiveFileEntry(path);
  return entry && entry->get().entry != nullptr;
}

bool FileManager::isArchiveDirectoryExists(const path_t &dir) const {
  String moduleDir = Path::GetModuleDirectory();
  if (dir.find(moduleDir) != String::npos) {
    String dir = Path::AppendSlash(dir.substr(moduleDir.size()));

    for (auto &[path, _] : mArchiveEntries) {
      String entryDir = Path::GetFileDirectory(path);
      if (entryDir._Starts_with(dir)) return true;
    }
  }
  return false;
}

bool FileManager::clearArchiveFileCache() {
  mArchives.clear();
  mArchiveEntries.clear();
  return true;
}

Rc<Stream> FileManager::getFileStream(const path_t &path) const {
  const auto normalizedPath = Path::normalize(path);

  Rc<Stream> res = nullptr;
  // Find physical file first
  if (std::error_code ec; fs::is_regular_file(normalizedPath, ec)) {
    res = std::make_shared<FileInputStream>(normalizedPath);
  } else {
    // Cannot find a physical file, search in the archive entries.
    if (const auto entry = getArchiveFileEntry(normalizedPath)) {
      res = std::make_shared<MemoryStream>(*entry->get().dataStream);
    } else {
      DNH_LOG_ERROR("File not found in physical storage or archives [{}]", normalizedPath);
    }
  }

  return res;
}

void FileManager::setBaseDirectory(const path_t &path) {
  fs::current_path(fs::canonical(path));
  mBaseDirectory = fs::current_path().generic_string() + "/";
}

void FileManager::addLoadThreadEvent(const Rc<LoadThreadEvent> &event) {
  Lock lock(mMutex);
  if (mLoadThread) mLoadThread->addEvent(event);
}

void FileManager::addLoadThreadListener(LoadThreadListener *listener) {
  Lock lock(mMutex);
  if (mLoadThread) mLoadThread->addListener(listener);
}

void FileManager::removeLoadThreadListener(LoadThreadListener *listener) {
  Lock lock(mMutex);
  if (mLoadThread) mLoadThread->removeListener(listener);
}

void FileManager::waitForLoadThreadComplete() {
  while (!mLoadThread->isLoadThreadComplete())
    ::Sleep(1);
}

// FileManager::LoadThread
FileManager::LoadThread::LoadThread() = default;

FileManager::LoadThread::~LoadThread() = default;

void FileManager::LoadThread::run(const std::stop_token token) {
  while (!token.stop_requested()) {
    mSignal.wait(10);

    while (!token.stop_requested()) {
      Rc<LoadThreadEvent> event = nullptr;
      {
        Lock lock(mEventMutex);

        if (mEvents.empty()) break;
        event = mEvents.front();
        mEvents.pop_front();
      }
      if (event) {
        Lock lock(mListenerMutex);

        for (const auto &listener : mListeners) {
          if (event->listener() == listener) listener->CallFromLoadThread(event);
        }
      }
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(10));
  }

  {
    Lock lock(mListenerMutex);
    mListeners.clear();
  }
}

void FileManager::LoadThread::stop() {
  WorkerThread::stop();
  mSignal.signal();
}

bool FileManager::LoadThread::isLoadThreadComplete() {
  bool res = false;
  {
    Lock lock(mEventMutex);
    res = mEvents.empty();
  }
  return res;
}

bool FileManager::LoadThread::isLoadThreadExists(const String &path) {
  const bool res = false;
  {
    Lock lock(mEventMutex);
    // res = listPath_.find(path) != listPath_.end();
  }
  return res;
}

void FileManager::LoadThread::addEvent(const Rc<LoadThreadEvent> &event) {
  Lock lock(mEventMutex);
  if (const String path = event->path(); isLoadThreadExists(path)) return;
  mEvents.push_back(event);
  // listPath_.insert(path);
  mSignal.signal();
  mSignal.signal(false);
}

void FileManager::LoadThread::addListener(LoadThreadListener *listener) {
  Lock lock(mListenerMutex);

  if (const auto find = ranges::find(mListeners, listener); find != mListeners.end()) return;

  mListeners.push_back(listener);
}

void FileManager::LoadThread::removeListener(LoadThreadListener *listener) {
  Lock lock(mListenerMutex);

  std::erase(mListeners, listener);
}

//*******************************************************************
// ManagedFileInputStream
//*******************************************************************
// ManagedFileInputStream::ManagedFileInputStream(const Rc<Stream> &stream, ArchiveFileEntry *entry)
//     : mStream(stream), mEntry(entry) {
//   if (mEntry == nullptr) {
//     mType = Type::NORMAL;
//   } else {
//     switch (mEntry->compressionType) {
//     case ArchiveFileEntry::CompressionType::NONE:
//       mType = Type::ARCHIVED;
//       break;
//     case ArchiveFileEntry::CompressionType::ZSTD:
//       mType = Type::ARCHIVED_COMPRESSED;
//       break;
//     }
//   }
// }
//
// ManagedFileInputStream::~ManagedFileInputStream() { ManagedFileInputStream::close(); }
//
// bool ManagedFileInputStream::isArchived() { return mType != Type::NORMAL; }
//
// bool ManagedFileInputStream::isCompressed() { return mType == Type::ARCHIVED_COMPRESSED; }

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
