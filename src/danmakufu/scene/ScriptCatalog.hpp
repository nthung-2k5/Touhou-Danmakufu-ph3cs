#pragma once

#include <future>

namespace danmakufu {
enum class ScriptKind : int { Single = 0, Plural = 1, Stage = 2, Package = 3, Player = 4, Directory = 5 };

// Which scripts a select screen lists (the title menu items).
enum class ScriptFilter : int { All = 0, Single, Plural, Stage, Package, Directory, Player };

// One row of the script-select list: a script (a .lua file) or a folder.
struct ScriptEntry {
  ScriptKind kind{ScriptKind::Single};

  String path;  // script file relative to the executable, '/' separated (empty for folders)
  String entry; // which script inside the file: (unused by Luau, whose files hold one script each)
  String id;
  String title;
  String text;
  String image;        // preview image path relative to the executable (may not exist)
  String replayName;
  String background;
  String system;
  Vec<String> players;
  bool hidden{false};  // the script asks not to be listed (--@hidden true, [Script(Hidden = true)])

  String folder; // folders only: "script/sample/" (always ends with '/')

  // Path as the info block shows it: relative to script/, .
  [[nodiscard]] String displayPath() const;

  // Stable key used to restore the cursor after a rescan / when coming back from a stage.
  [[nodiscard]] String key() const { return kind == ScriptKind::Directory ? folder : path + "::" + entry; }
};

//****************************************************************************
// ScriptCatalog
//	Background scan of the script folder. The script metadata comes from the script backends
//	(ScriptHost::enumerateScripts - reads it from the files without running any script); a folder is listed when there is a
//	script to list in it or further down. Poll ready() from the main thread, then read entries(). The sort matches the original:
//	folders first, then case-insensitive by path.
//****************************************************************************
class ScriptCatalog {
public:
  static constexpr const char *ROOT = "script/";

  // `directory` is relative to the executable and ends with '/' (ROOT for the top). Directory mode lists
  // that folder's own scripts and sub-folders; every other mode scans the whole tree below it. A scan of ROOT also takes in
  // the extra roots: the other modes list their scripts too, Directory mode shows each as a folder of its own.
  // Hidden scripts are left out unless `includeHidden`, for the scenes that look for a script somebody named.
  ScriptCatalog(ScriptFilter filter, String directory, bool includeHidden = false);

  // Script folders outside script/ that the engine was started with (--script-dir: a script project's output folder, which
  // `dotnet run` passes). Absolute, '/' separated, ending with '/'. Set once at startup, before any scan.
  // Returns the root as extraRoots() has it.
  static String addExtraRoot(const path_t &directory);
  [[nodiscard]] static const Vec<String> &extraRoots();
  [[nodiscard]] static bool isExtraRoot(const String &directory);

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

// What a scan lists, from the backends' table of the scripts in and below the folder `root` (which the list calls `directory`),
// unsorted. Directory mode gives the scripts in `root` itself and the folders in it that lead to one, the other modes every script.
[[nodiscard]] Vec<ScriptEntry> listScripts(
  const String &table, ScriptFilter filter, const path_t &root, const String &directory, bool includeHidden
);

[[nodiscard]] const char *scriptFilterName(ScriptFilter filter);
[[nodiscard]] const char *scriptKindName(ScriptKind kind);
} // namespace danmakufu
