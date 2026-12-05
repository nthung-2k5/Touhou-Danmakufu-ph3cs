#include "FileManager.hpp"

#include "Core/Log.hpp"
#include "Core/Path.hpp"

#include <cassert>

using namespace danmakufu;

FileManager::FileManager() = default;

FileManager::~FileManager() = default;

bool FileManager::addArchiveFile(Str archivePath) {
  String path;
  try {
    path = Path::relative(archivePath, true);
  } catch (const fs::filesystem_error &e) {
    DNH_LOG_ERROR("Failed to resolve archive path [{}]: {}", archivePath, e.what());
    return false;
  }

  if (path.starts_with("../")) {
    DNH_LOG_ERROR("Archive file [{}] is not located in the base directory", path);
    return false;
  }

  Lock lock(mMutex);

  // Archive already loaded
  if (mLoadedArchives.contains(path)) {
    DNH_LOG_WARNING("Archive already loaded [{}]", path);
    return true;
  }

  auto archiveFile = ArchiveFile::open(path);
  if (!archiveFile) {
    DNH_LOG_ERROR("Failed to open archive file [{}]: {}", path, archiveFile.error());
    return false;
  }

  // FileManager owns every opened archive for its lifetime - each ArchiveEntryStore below
  // keeps a raw, non-owning pointer into it (`.archive`), so the archive must outlive
  // every entry that points into it. A previous version of this function instead did
  // `const Box<ArchiveFile> archive{&*archiveFile};`, constructing a unique_ptr from the
  // address of archiveFile's (stack-local Result's) payload - that deleted non-heap memory
  // at scope exit and left every stored pointer dangling immediately afterward.
  const Box<ArchiveFile> &archive = mArchives.emplace_back(std::make_unique<ArchiveFile>(MOVE(*archiveFile)));

  Vec<String> newPaths;
  newPaths.reserve(archive->getEntryMap().size());

  for (const auto &entry : archive->getEntryMap() | views::values) {
    if (mArchiveEntries.contains(entry.fullPath)) {
      DNH_LOG_WARNING("Archive file entry already exists [{}]. Overriding", entry.fullPath);
    }

    ArchiveEntryStore entryStore = {
      .archive = archive.get(),
      .entry = &entry,
      .dataStream = archive->entryBuffer(entry),
    };

    newPaths.push_back(entry.fullPath);
    mArchiveEntries.insert_or_assign(entry.fullPath, MOVE(entryStore));
  }

  // So fileExists()/directoryExists() can see archive-backed files too, not just loose
  // ones from reset()'s directory scan - getFileStream() could already reach them, but the
  // directory tree never learned about them.
  mDirectoryTree.insertAll(newPaths);

  assert(mLoadedArchives.emplace(path).second);
  return true;
}

bool FileManager::fileExists(const Str path) const {
  const auto simplePath = Path::sanitize(path);
  if (!simplePath) return false;

  Lock lock(mMutex);
  return mDirectoryTree.isFile(*simplePath);
}

bool FileManager::directoryExists(const Str path) const {
  const auto simplePath = Path::sanitize(path);
  if (!simplePath) return false;

  Lock lock(mMutex);
  return mDirectoryTree.isDirectory(*simplePath);
}

Rc<Stream> FileManager::getFileStream(const Str requested) const {
  // Scripts written on Windows spell their paths with backslashes
  String path(requested);
  ranges::replace(path, '\\', '/');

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
  {
    Lock lock(mMutex);
    if (const auto entry = findOptional(mArchiveEntries, *normalizedPath)) {
      return std::make_shared<MemoryStream>(*entry->get().dataStream);
    }
  }

  // Last resort: the same file spelled with other case (those scripts also get the case wrong, which a
  // case-insensitive file system forgives and others do not)
  if (const Option<path_t> onDisk = Path::findIgnoringCase(*normalizedPath)) {
    if (std::error_code ec; fs::is_regular_file(*onDisk, ec)) {
      DNH_LOG_WARNING("File [{}] found as [{}]: the case of the path differs", *normalizedPath, onDisk->generic_string());
      return std::make_shared<FileInputStream>(*onDisk);
    }
  }

  DNH_LOG_ERROR("File not found in physical storage or archives [{}]", *normalizedPath);
  return nullptr;
}

void FileManager::reset(const path_t &path, const bool updateDirectoryTree) {
  fs::current_path(fs::canonical(path));

  Lock lock(mMutex);

  mLoadedArchives.clear();
  mArchiveEntries.clear();
  mArchives.clear();

  mDirectoryTree.clear();

  if (updateDirectoryTree) {
    mDirectoryTree.insertAll(
      fs::directory_iterator(path) |
      views::filter([](const fs::directory_entry &entry) { return entry.is_regular_file(); }) |
      views::transform([](const fs::directory_entry &entry) {
        return entry.path().lexically_relative(fs::current_path()).generic_string();
      })
    );
  }
}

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
