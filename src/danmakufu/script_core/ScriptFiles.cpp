#include "danmakufu/script_core/ScriptFiles.hpp"

#include <chrono>
#include <atomic>
#include <format>
#include <fstream>

using namespace danmakufu;

namespace {
std::unexpected<String> failed(const Str what, const path_t &path, const std::error_code &ec) {
  return std::unexpected(std::format("{} [{}]: {}", what, path.generic_string(), ec.message()));
}

std::unexpected<String> failed(const Str what, const path_t &path) {
  return std::unexpected(std::format("{} [{}]", what, path.generic_string()));
}

// Makes the folder a new file goes into.
FileResult<void> ensureParent(const path_t &target) {
  std::error_code ec;
  const path_t parent = target.parent_path();
  if (parent.empty()) return {};
  fs::create_directories(parent, ec);
  if (ec) return failed("cannot create folder", parent, ec);
  return {};
}

i64 toUnixSeconds(const fs::file_time_type time) {
  // file_time_type's epoch is implementation-defined; the offset to the system clock is measured, not assumed
  const auto systemNow = std::chrono::system_clock::now();
  const auto fileNow = fs::file_time_type::clock::now();
  const auto converted = systemNow + std::chrono::duration_cast<std::chrono::system_clock::duration>(time - fileNow);
  return std::chrono::duration_cast<std::chrono::seconds>(converted.time_since_epoch()).count();
}

std::atomic<unsigned> temporaryCounter{0};
} // namespace

FileResult<String> ScriptFiles::read(const Str path) const {
  const FileResult<path_t> target = mPolicy.resolve(path, FileAccess::Read);
  if (!target) return std::unexpected(target.error());

  std::error_code ec;
  if (!fs::is_regular_file(*target, ec)) return failed("not a file", *target);

  const u64 size = fs::file_size(*target, ec);
  if (ec) return failed("cannot read", *target, ec);
  if (size > MAX_READ_BYTES) return failed(std::format("file is larger than {} MiB", MAX_READ_BYTES >> 20), *target);

  std::ifstream in{*target, std::ios::binary};
  if (!in) return failed("cannot open", *target);

  String data(static_cast<usize>(size), '\0');
  in.read(data.data(), static_cast<std::streamsize>(data.size()));
  if (static_cast<usize>(in.gcount()) != data.size()) return failed("cannot read", *target);
  return data;
}

FileResult<void> ScriptFiles::write(const Str path, const Str data, const FileAccess access) const {
  const FileResult<path_t> target = mPolicy.resolve(path, access);
  if (!target) return std::unexpected(target.error());

  if (auto parent = ensureParent(*target); !parent) return parent;

  // Written beside the target and renamed over it, so a crash or a full disk never leaves half a file in its place
  path_t temporary = *target;
  temporary += std::format(".tmp{}", temporaryCounter++);
  {
    std::ofstream out{temporary, std::ios::binary | std::ios::trunc};
    out.write(data.data(), static_cast<std::streamsize>(data.size()));
    out.flush();
    if (!out) {
      std::error_code ignored;
      fs::remove(temporary, ignored);
      return failed("cannot write", *target);
    }
  }

  std::error_code ec;
  fs::rename(temporary, *target, ec);
  if (ec) {
    std::error_code ignored;
    fs::remove(temporary, ignored);
    return failed("cannot replace", *target, ec);
  }
  return {};
}

FileResult<void> ScriptFiles::append(const Str path, const Str data) const {
  const FileResult<path_t> target = mPolicy.resolve(path, FileAccess::Write);
  if (!target) return std::unexpected(target.error());

  if (auto parent = ensureParent(*target); !parent) return parent;

  std::ofstream out{*target, std::ios::binary | std::ios::app};
  out.write(data.data(), static_cast<std::streamsize>(data.size()));
  out.flush();
  if (!out) return failed("cannot write", *target);
  return {};
}

FileResult<bool> ScriptFiles::exists(const Str path) const {
  const FileResult<path_t> target = mPolicy.resolve(path, FileAccess::Read);
  if (!target) return std::unexpected(target.error());

  std::error_code ec;
  const bool found = fs::exists(*target, ec);
  return found && !ec;
}

FileResult<FileStat> ScriptFiles::stat(const Str path) const {
  const FileResult<path_t> target = mPolicy.resolve(path, FileAccess::Read);
  if (!target) return std::unexpected(target.error());

  std::error_code ec;
  const fs::file_status status = fs::status(*target, ec);
  if (ec || !fs::exists(status)) return failed("no such file", *target);

  FileStat result;
  result.isDirectory = fs::is_directory(status);
  if (!result.isDirectory) {
    result.size = fs::file_size(*target, ec);
    if (ec) result.size = 0;
  }
  const fs::file_time_type time = fs::last_write_time(*target, ec);
  if (!ec) result.modified = toUnixSeconds(time);
  return result;
}

FileResult<Vec<DirectoryEntry>> ScriptFiles::list(const Str path) const {
  const FileResult<path_t> target = mPolicy.resolve(path, FileAccess::Read);
  if (!target) return std::unexpected(target.error());

  std::error_code ec;
  if (!fs::is_directory(*target, ec)) return failed("not a folder", *target);

  Vec<DirectoryEntry> entries;
  for (fs::directory_iterator it{*target, ec}, end; !ec && it != end; it.increment(ec)) {
    DirectoryEntry entry;
    entry.name = it->path().filename().generic_string();

    std::error_code entryEc;
    entry.isDirectory = it->is_directory(entryEc);
    if (!entry.isDirectory) {
      entry.size = it->file_size(entryEc);
      if (entryEc) entry.size = 0;
    }
    entries.push_back(MOVE(entry));
  }
  if (ec) return failed("cannot list", *target, ec);

  ranges::sort(entries, {}, &DirectoryEntry::name);
  return entries;
}

FileResult<void> ScriptFiles::makeDirectory(const Str path) const {
  const FileResult<path_t> target = mPolicy.resolve(path, FileAccess::Write);
  if (!target) return std::unexpected(target.error());

  std::error_code ec;
  fs::create_directories(*target, ec);
  if (ec) return failed("cannot create folder", *target, ec);
  if (!fs::is_directory(*target, ec)) return failed("not a folder", *target);
  return {};
}

FileResult<void> ScriptFiles::remove(const Str path) const {
  const FileResult<path_t> target = mPolicy.resolve(path, FileAccess::Write);
  if (!target) return std::unexpected(target.error());

  std::error_code ec;
  if (!fs::exists(fs::symlink_status(*target, ec))) return failed("no such file", *target);

  fs::remove(*target, ec); // a file, or a folder that is empty
  if (ec) return failed("cannot remove", *target, ec);
  return {};
}

FileResult<void> ScriptFiles::rename(const Str from, const Str to) const {
  const FileResult<path_t> source = mPolicy.resolve(from, FileAccess::Write);
  if (!source) return std::unexpected(source.error());
  const FileResult<path_t> destination = mPolicy.resolve(to, FileAccess::Write);
  if (!destination) return std::unexpected(destination.error());

  if (auto parent = ensureParent(*destination); !parent) return parent;

  std::error_code ec;
  fs::rename(*source, *destination, ec);
  if (ec) return failed("cannot move", *source, ec);
  return {};
}
