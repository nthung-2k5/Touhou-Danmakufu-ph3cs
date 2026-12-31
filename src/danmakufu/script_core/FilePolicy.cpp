#include "danmakufu/script_core/ScriptFiles.hpp"

#include "danmakufu/core/Path.hpp"

using namespace danmakufu;

namespace {
String lowerAscii(String text) {
  ranges::transform(text, text.begin(), [](const unsigned char c) { return static_cast<char>(std::tolower(c)); });
  return text;
}

path_t fromUtf8(const Str text) {
  return path_t{std::u8string{reinterpret_cast<const char8_t *>(text.data()), text.size()}};
}

// Files that would let a script at the GAME level widen its own access: the definition that grants it, the saved settings,
// and anything the operating system would run.
bool isSensitiveFile(const path_t &target) {
  const String name = lowerAscii(target.filename().generic_string());
  if (name == "th_dnh.def" || name == "config.dat") return true;

  const String extension = lowerAscii(target.extension().generic_string());
  for (const Str executable : {".exe", ".dll", ".so", ".dylib", ".bat", ".cmd", ".com", ".ps1", ".sh", ".msi", ".scr", ".pif", ".cpl", ".msc",
                               ".lnk", ".url", ".vbs", ".vbe", ".js", ".jse", ".wsf", ".wsh", ".hta", ".reg"}) {
    if (extension == executable) return true;
  }
  return false;
}

// Whether Windows would write to another file than the name says: it drops dots and spaces at the end of a name ("x.exe." makes
// x.exe), and what follows a colon names a stream of the file ("x.exe::$DATA" is x.exe).
bool isMisleadingName([[maybe_unused]] const path_t &target, [[maybe_unused]] const path_t &root) {
#ifdef _WIN32
  for (const path_t &part : target.lexically_relative(root)) {
    const std::u8string name = part.u8string();
    if (name.empty() || name == u8"." || name == u8"..") continue;
    if (name.ends_with(u8'.') || name.ends_with(u8' ') || name.contains(u8':')) return true;
  }
#endif
  return false;
}

// Never throws: a path the filesystem layer cannot make sense of is simply not a path the script may have.
Option<path_t> canonicalOrNone(const path_t &path) {
  std::error_code ec;
  path_t result = fs::weakly_canonical(path, ec);
  if (ec) return {};
  return result;
}
} // namespace

String danmakufu::gameNameOf(const path_t &script) {
  Vec<path_t> parts;
  for (const path_t &part : script.lexically_normal().relative_path()) {
    if (part != "..") parts.push_back(part);
  }
  if (parts.size() > 1 && parts.front() == "script") parts.erase(parts.begin());

  // a script outside the game folder has no folder of its own under script/: the one it is in
  if (script.is_absolute() && parts.size() > 1) parts.erase(parts.begin(), parts.end() - 2);

  path_t name;
  if (!parts.empty()) name = parts.size() > 1 ? parts.front() : parts.front().stem();
  const std::u8string text = name.u8string();
  return text.empty() ? String{"game"} : String{reinterpret_cast<const char *>(text.data()), text.size()};
}

FilePolicy::FilePolicy(const FileAccessLevel level, const path_t &gameRoot, Vec<path_t> protectedFolders)
    : mLevel{level}, mRoot{canonicalOrNone(fs::absolute(gameRoot)).value_or(fs::absolute(gameRoot))} {
  for (const path_t &folder : protectedFolders) {
    if (const Option<path_t> resolved = canonicalOrNone(fs::absolute(folder))) mProtectedFolders.push_back(*resolved);
  }
}

bool FilePolicy::isProtected(const path_t &target) const {
  if (isSensitiveFile(target)) return true;
  return ranges::any_of(mProtectedFolders, [&](const path_t &folder) { return Path::isRelativeTo(target, folder); });
}

FileResult<path_t> FilePolicy::resolve(const Str path, const FileAccess access) const {
  if (path.empty()) return std::unexpected("empty path");
  if (path.find('\0') != Str::npos) return std::unexpected("path contains a null character");

  if (access != FileAccess::Read && mWritesBlocked) {
    return std::unexpected(String{"permission denied: files cannot be changed while a replay is playing: "} + String{path});
  }

  const path_t given = fromUtf8(path);
  const Option<path_t> resolved = canonicalOrNone(given.is_absolute() ? given : mRoot / given);
  if (!resolved || !resolved->is_absolute()) return std::unexpected(String{"invalid path: "} + String{path});
  const path_t &target = *resolved;

  const bool wantsWrite = access != FileAccess::Read;

  if (mLevel == FileAccessLevel::FULL) return target; // the user trusted these scripts with the disk

  if (!Path::isRelativeTo(target, mRoot)) {
    return std::unexpected(String{"permission denied: outside the game folder (scripting.fileAccess is "} +
                           (mLevel == FileAccessLevel::SANDBOX ? "sandbox" : "game") + "): " + String{path});
  }

  if (!wantsWrite) return target;

  if (isMisleadingName(target, mRoot)) {
    return std::unexpected(String{"permission denied: a name may not end with a dot or a space, or hold a colon: "} + String{path});
  }

  if (mLevel == FileAccessLevel::SANDBOX) {
    // Only common data files, and only in the save folder
    if (access == FileAccess::Save && Path::isRelativeTo(target, mRoot / SAVE_FOLDER) && !isProtected(target)) return target;
    return std::unexpected(String{"permission denied: writing needs scripting.fileAccess = \"game\" or \"full\" in th_dnh.def: "} +
                           String{path});
  }

  // GAME: the game folder, minus what could raise the script's own access
  if (isProtected(target)) {
    return std::unexpected(String{"permission denied: this file is protected at scripting.fileAccess = \"game\": "} + String{path});
  }
  return target;
}
