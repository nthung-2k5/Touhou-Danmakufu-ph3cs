#include "danmakufu/scene/ScriptCatalog.hpp"

#include <chrono>
#include "danmakufu/core/Log.hpp"
#include "danmakufu/core/Path.hpp"
#include "danmakufu/scripting/ScriptHost.hpp"
#include "danmakufu/Engine.hpp"

using namespace danmakufu;

namespace {
String lower(String s) {
  ranges::transform(s, s.begin(), [](const unsigned char c) { return static_cast<char>(std::tolower(c)); });
  return s;
}

Vec<String> &extraRootList() {
  static Vec<String> roots;
  return roots;
}

Vec<ScriptEntry> scanFolder(const ScriptFilter filter, const path_t &absolute, const String &directory, const bool includeHidden) {
  const String table = engine().scriptHost().enumerateScripts(absolute.generic_string(), true);
  return listScripts(table, filter, absolute, directory, includeHidden);
}

Vec<ScriptEntry> scan(const ScriptFilter filter, const String &directory, const bool includeHidden) {
  Vec<ScriptEntry> result;

  const path_t absolute = Path::getExecutableDirectory() / directory; // (an absolute `directory`, an extra root, stays as it is)
  std::error_code ec;
  if (fs::is_directory(absolute, ec)) result = scanFolder(filter, absolute, directory, includeHidden);

  // The extra roots belong to the top: as folders of their own in Directory mode, their scripts mixed in everywhere else
  if (directory == ScriptCatalog::ROOT) {
    for (const String &root : extraRootList()) {
      if (!fs::is_directory(path_t{root}, ec)) continue;

      Vec<ScriptEntry> inRoot = scanFolder(filter, path_t{root}, root, includeHidden);
      if (filter != ScriptFilter::Directory) {
        ranges::move(inRoot, std::back_inserter(result));
      } else if (!inRoot.empty()) { // like any folder, only when there is something in it
        ScriptEntry folder;
        folder.kind = ScriptKind::Directory;
        folder.title = root;
        folder.folder = root;
        result.push_back(MOVE(folder));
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

String ScriptCatalog::addExtraRoot(const path_t &directory) {
  String root = fs::absolute(directory).lexically_normal().generic_string();
  if (!root.ends_with('/')) root += '/';
  if (!isExtraRoot(root)) extraRootList().push_back(root);
  return root;
}

const Vec<String> &ScriptCatalog::extraRoots() { return extraRootList(); }

bool ScriptCatalog::isExtraRoot(const String &directory) {
  return ranges::find(extraRootList(), directory) != extraRootList().end();
}

ScriptCatalog::ScriptCatalog(const ScriptFilter filter, String directory, const bool includeHidden)
    : mFilter{filter}, mDirectory{MOVE(directory)} {
  mFuture = std::async(std::launch::async, [filter, dir = mDirectory, includeHidden]() {
    try {
      return scan(filter, dir, includeHidden);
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
