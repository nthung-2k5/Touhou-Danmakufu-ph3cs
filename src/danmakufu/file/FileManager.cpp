#include "danmakufu/file/FileManager.hpp"

#include "danmakufu/core/Sync.hpp"
#include "danmakufu/core/Log.hpp"
#include "danmakufu/core/Path.hpp"

using namespace danmakufu;

namespace {
bool equalIgnoringCase(const Str a, const Str b) {
  return ranges::equal(a, b, [](const unsigned char x, const unsigned char y) { return std::tolower(x) == std::tolower(y); });
}
} // namespace

FileManager::FileManager() = default;

FileManager::~FileManager() = default;

bool FileManager::addArchiveFile(const Str archivePath) {
  const Option<String> path = Path::sanitize(archivePath);
  if (!path || path_t{*path}.is_absolute()) {
    DNH_LOG_ERROR("Archive file [{}] is not located in the game folder", archivePath);
    return false;
  }

  Lock lock(mMutex);

  if (mLoadedArchives.contains(*path)) {
    DNH_LOG_WARNING("Archive already loaded [{}]", *path);
    return true;
  }

  auto archiveFile = ArchiveFile::open(*path);
  if (!archiveFile) {
    DNH_LOG_ERROR("Failed to open archive file [{}]: {}", *path, archiveFile.error());
    return false;
  }

  // On the heap: PackedFile keeps pointers into it
  const Box<ArchiveFile> &archive = mArchives.emplace_back(std::make_unique<ArchiveFile>(MOVE(*archiveFile)));

  for (const auto &entry : archive->getEntryMap() | views::values) {
    mPackedFiles.insert_or_assign(entry.fullPath, PackedFile{.archive = archive.get(), .entry = &entry});
  }

  mLoadedArchives.insert(*path);
  DNH_LOG_INFO("Loaded archive [{}]: {} files", *path, archive->getEntryMap().size());
  return true;
}

Option<FileManager::PackedFile> FileManager::findPacked(const String &path, const bool ignoreCase) const {
  Lock lock(mMutex);
  if (!ignoreCase) {
    const auto found = mPackedFiles.find(path);
    return found != mPackedFiles.end() ? Option<PackedFile>{found->second} : None;
  }

  for (const auto &[name, file] : mPackedFiles) {
    if (!equalIgnoringCase(name, path)) continue;
    DNH_LOG_WARNING("File [{}] found in an archive as [{}]: the case of the path differs", path, name);
    return file;
  }
  return None;
}

Rc<Stream> FileManager::openPacked(const PackedFile &file, const String &path) const {
  Lock lock(mDecodeMutex);
  Box<MemoryStream> data = file.archive->entryBuffer(*file.entry);
  if (!data) DNH_LOG_ERROR("File [{}] is damaged in its archive", path);
  return data;
}

bool FileManager::fileExists(const Str path) const {
  const Option<String> normalizedPath = Path::sanitize(path);
  if (!normalizedPath) return false;

  if (std::error_code ec; fs::is_regular_file(*normalizedPath, ec)) return true;

  Lock lock(mMutex);
  return ranges::any_of(mPackedFiles | views::keys, [&](const String &name) { return equalIgnoringCase(name, *normalizedPath); });
}

Rc<Stream> FileManager::getFileStream(const Str requested) const {
  // Scripts written on Windows spell their paths with backslashes
  String path(requested);
  ranges::replace(path, '\\', '/');

  // Before anything is opened: scripts name these files, and may only have those of the game folder
  const Option<String> normalizedPath = Path::sanitize(path);
  if (!normalizedPath) {
    DNH_LOG_ERROR("File path [{}] is not valid, or not in the game folder", path);
    return nullptr;
  }

  // A loose file wins over a packed one
  if (std::error_code ec; fs::is_regular_file(*normalizedPath, ec)) return std::make_shared<FileInputStream>(*normalizedPath);

  if (const auto packed = findPacked(*normalizedPath, false)) return openPacked(*packed, *normalizedPath);

  // Last resort: the same file spelled with other case (those scripts also get the case wrong, which a case-insensitive file system
  // forgives and others do not)
  if (const Option<path_t> onDisk = Path::findIgnoringCase(*normalizedPath)) {
    if (std::error_code ec; fs::is_regular_file(*onDisk, ec)) {
      DNH_LOG_WARNING("File [{}] found as [{}]: the case of the path differs", *normalizedPath, onDisk->generic_string());
      return std::make_shared<FileInputStream>(*onDisk);
    }
  }

  if (const auto packed = findPacked(*normalizedPath, true)) return openPacked(*packed, *normalizedPath);

  DNH_LOG_ERROR("File not found in physical storage or archives [{}]", *normalizedPath);
  return nullptr;
}

void FileManager::reset(const path_t &path) {
  fs::current_path(fs::canonical(path));

  Lock lock(mMutex);

  mLoadedArchives.clear();
  mPackedFiles.clear();
  mArchives.clear();
}
