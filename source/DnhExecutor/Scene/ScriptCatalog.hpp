#pragma once

#include <future>

namespace danmakufu {
enum class ScriptKind : int { Single = 0, Plural = 1, Stage = 2, Package = 3, Player = 4, Directory = 5 };

// Which scripts a select screen lists (the title menu items).
enum class ScriptFilter : int { All = 0, Single, Plural, Stage, Package, Directory, Player };

// One row of the script-select list: a script (a [Script] class inside a managed DLL) or a folder.
struct ScriptEntry {
  ScriptKind kind{ScriptKind::Single};

  String assemblyPath; // DLL path relative to the executable, '/' separated (empty for folders)
  String typeName;     // script class inside the DLL
  String id;
  String title;
  String text;
  String image;        // preview image path relative to the executable (may not exist)
  String replayName;
  String background;
  String system;
  Vec<String> players;

  String folder; // folders only: "script/sample/" (always ends with '/')

  // Path as the info block shows it: relative to script/, plus the class for managed scripts.
  [[nodiscard]] String displayPath() const;

  // Stable key used to restore the cursor after a rescan / when coming back from a stage.
  [[nodiscard]] String key() const { return kind == ScriptKind::Directory ? folder : assemblyPath + "::" + typeName; }
};

//****************************************************************************
// ScriptCatalog
//	Background scan of the script folder. The [Script] metadata comes from the managed host
//	(DotNetHost::enumerateScripts - reads the DLL metadata without loading any script); folders are listed with
//	std::filesystem. Poll ready() from the main thread, then read entries(). The sort matches the original:
//	folders first, then case-insensitive by path.
//****************************************************************************
class ScriptCatalog {
public:
  static constexpr const char *ROOT = "script/";

  // `directory` is relative to the executable and ends with '/' (ROOT for the top). Directory mode lists
  // that folder's own scripts and sub-folders; every other mode scans the whole tree below it.
  ScriptCatalog(ScriptFilter filter, String directory);

  ScriptCatalog(const ScriptCatalog &) = delete;
  ScriptCatalog &operator=(const ScriptCatalog &) = delete;

  [[nodiscard]] ScriptFilter filter() const { return mFilter; }

  [[nodiscard]] const String &directory() const { return mDirectory; }

  // True once the scan finished (also true for a failed scan, which just yields no entries).
  [[nodiscard]] bool ready();

  [[nodiscard]] const Vec<ScriptEntry> &entries() const { return mEntries; }

  // Waits for the scan; for tools/tests.
  void wait();

private:
  ScriptFilter mFilter;
  String mDirectory;
  std::future<Vec<ScriptEntry>> mFuture;
  Vec<ScriptEntry> mEntries;
  bool mReady{false};
};

[[nodiscard]] const char *scriptFilterName(ScriptFilter filter);
[[nodiscard]] const char *scriptKindName(ScriptKind kind);
} // namespace danmakufu
