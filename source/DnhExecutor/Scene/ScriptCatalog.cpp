#include "ScriptCatalog.hpp"

#include <chrono>
#include "Core/Log.hpp"
#include "Core/Path.hpp"
#include "Scripting/ScriptHost.hpp"
#include "Engine.hpp"

using namespace danmakufu;

namespace {
String lower(String s) {
  ranges::transform(s, s.begin(), [](const unsigned char c) { return static_cast<char>(std::tolower(c)); });
  return s;
}

Vec<String> split(const String &text, const char separator) {
  Vec<String> parts;
  size_t start = 0;
  while (true) {
    const size_t end = text.find(separator, start);
    if (end == String::npos) {
      parts.push_back(text.substr(start));
      return parts;
    }
    parts.push_back(text.substr(start, end - start));
    start = end + 1;
  }
}

// Relative to the executable where that makes sense; absolute for a file outside its folder (an extra root), where a relative path
// would only be a chain of "../", and on another drive, where there is none (fs::relative then returns an empty path, no error).
String relativeToExe(const path_t &absolute) {
  std::error_code ec;
  const path_t rel = fs::relative(absolute, Path::getExecutableDirectory(), ec);
  const bool outside = ec || rel.empty() || rel.generic_string().starts_with("..");
  return (outside ? absolute : rel).lexically_normal().generic_string();
}

// "./art.png" is relative to the script's folder, anything else to the executable.
String resolveImage(const String &image, const String &assemblyPath) {
  if (image.empty()) return {};
  if (image.starts_with("./") || image.starts_with(".\\")) {
    return (path_t{assemblyPath}.parent_path() / image.substr(2)).lexically_normal().generic_string();
  }
  return path_t{image}.lexically_normal().generic_string();
}

bool accepts(const ScriptFilter filter, const ScriptKind kind) {
  switch (filter) {
  case ScriptFilter::Single:
    return kind == ScriptKind::Single;
  case ScriptFilter::Plural:
    return kind == ScriptKind::Plural;
  case ScriptFilter::Stage:
    return kind == ScriptKind::Stage;
  case ScriptFilter::Package:
    return kind == ScriptKind::Package;
  case ScriptFilter::Player:
    return kind == ScriptKind::Player;
  case ScriptFilter::All:
  case ScriptFilter::Directory:
    return kind != ScriptKind::Player; // player scripts are only offered by the player-select
  }
  return false;
}

Vec<ScriptEntry> parseTable(const String &table) {
  Vec<ScriptEntry> entries;

  for (const String &record : split(table, '\x1e')) {
    if (record.empty()) continue;

    const Vec<String> f = split(record, '\x1f');
    if (f.size() < 11) continue;

    ScriptEntry entry;
    entry.path = relativeToExe(f[0]);
    entry.entry = f[1];
    entry.kind = static_cast<ScriptKind>(std::clamp(std::atoi(f[2].c_str()), 0, 4));
    entry.id = f[3];
    entry.title = f[4];
    entry.text = f[5];
    entry.image = resolveImage(f[6], entry.path);
    entry.replayName = f[7];
    entry.background = f[8];
    entry.system = f[9];
    if (!f[10].empty()) entry.players = split(f[10], '\x1d');

    entries.push_back(MOVE(entry));
  }

  return entries;
}

Vec<String> &extraRootList() {
  static Vec<String> roots;
  return roots;
}

// The scripts in `absolute` (and below it, unless Directory mode) that `filter` lists
void addScripts(Vec<ScriptEntry> &result, const ScriptFilter filter, const path_t &absolute) {
  const String blob = engine().scriptHost().enumerateScripts(absolute.generic_string(), filter != ScriptFilter::Directory);
  for (ScriptEntry &entry : parseTable(blob)) {
    if (entry.title.empty() || !accepts(filter, entry.kind)) continue; // like the original: no title, no listing
    result.push_back(MOVE(entry));
  }
}

Vec<ScriptEntry> scan(const ScriptFilter filter, const String &directory) {
  Vec<ScriptEntry> result;

  const path_t absolute = Path::getExecutableDirectory() / directory; // (an absolute `directory`, an extra root, stays as it is)
  std::error_code ec;
  if (fs::is_directory(absolute, ec)) {
    if (filter == ScriptFilter::Directory) {
      for (const auto &item : fs::directory_iterator(absolute, ec)) {
        if (!item.is_directory(ec)) continue;

        ScriptEntry folder;
        folder.kind = ScriptKind::Directory;
        folder.title = item.path().filename().generic_string();
        folder.folder = directory + folder.title + "/";
        result.push_back(MOVE(folder));
      }
    }

    addScripts(result, filter, absolute);
  }

  // The extra roots belong to the top: as folders of their own in Directory mode, their scripts mixed in everywhere else
  if (directory == ScriptCatalog::ROOT) {
    for (const String &root : extraRootList()) {
      if (!fs::is_directory(path_t{root}, ec)) continue;

      if (filter == ScriptFilter::Directory) {
        ScriptEntry folder;
        folder.kind = ScriptKind::Directory;
        folder.title = root;
        folder.folder = root;
        result.push_back(MOVE(folder));
      } else {
        addScripts(result, filter, path_t{root});
      }
    }

    // An extra root inside script/ would list its scripts twice
    ranges::sort(result, {}, &ScriptEntry::key);
    result.erase(ranges::unique(result, {}, &ScriptEntry::key).begin(), result.end());
  }

  // Folders first, then case-insensitive by path (the original used CompareStringW with NORM_IGNORECASE).
  ranges::sort(result, [](const ScriptEntry &a, const ScriptEntry &b) {
    const bool aDir = a.kind == ScriptKind::Directory;
    const bool bDir = b.kind == ScriptKind::Directory;
    if (aDir != bDir) return aDir;
    return lower(a.key()) < lower(b.key());
  });

  return result;
}
} // namespace

String ScriptEntry::displayPath() const {
  if (kind == ScriptKind::Directory) return folder;

  String shown = path;
  if (shown.starts_with(ScriptCatalog::ROOT)) shown.erase(0, std::char_traits<char>::length(ScriptCatalog::ROOT));
  return entry.empty() ? shown : shown + " (" + entry + ")";
}

void ScriptCatalog::addExtraRoot(const path_t &directory) {
  String root = fs::absolute(directory).lexically_normal().generic_string();
  if (!root.ends_with('/')) root += '/';
  if (!isExtraRoot(root)) extraRootList().push_back(MOVE(root));
}

const Vec<String> &ScriptCatalog::extraRoots() { return extraRootList(); }

bool ScriptCatalog::isExtraRoot(const String &directory) {
  return ranges::find(extraRootList(), directory) != extraRootList().end();
}

ScriptCatalog::ScriptCatalog(const ScriptFilter filter, String directory)
    : mFilter{filter}, mDirectory{MOVE(directory)} {
  mFuture = std::async(std::launch::async, [filter, dir = mDirectory]() {
    try {
      return scan(filter, dir);
    } catch (const std::exception &e) {
      DNH_LOG_ERROR("ScriptCatalog: scan of [{}] failed: {}", dir, e.what());
      return Vec<ScriptEntry>{};
    }
  });
}

bool ScriptCatalog::ready() {
  if (mReady) return true;
  if (mFuture.wait_for(std::chrono::seconds(0)) != std::future_status::ready) return false;

  mEntries = mFuture.get();
  mReady = true;
  return true;
}

void ScriptCatalog::wait() {
  if (mReady) return;
  mFuture.wait();
  (void)ready();
}

const char *danmakufu::scriptFilterName(const ScriptFilter filter) {
  switch (filter) {
  case ScriptFilter::All:
    return "All";
  case ScriptFilter::Single:
    return "Single";
  case ScriptFilter::Plural:
    return "Plural";
  case ScriptFilter::Stage:
    return "Stage";
  case ScriptFilter::Package:
    return "Package";
  case ScriptFilter::Directory:
    return "Directory";
  case ScriptFilter::Player:
    return "Player";
  }
  return "";
}

const char *danmakufu::scriptKindName(const ScriptKind kind) {
  switch (kind) {
  case ScriptKind::Single:
    return "Single";
  case ScriptKind::Plural:
    return "Plural";
  case ScriptKind::Stage:
    return "Stage";
  case ScriptKind::Package:
    return "Package";
  case ScriptKind::Player:
    return "Player";
  case ScriptKind::Directory:
    return "Directory";
  }
  return "";
}
