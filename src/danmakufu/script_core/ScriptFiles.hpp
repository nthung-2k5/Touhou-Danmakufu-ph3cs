#pragma once

#include "danmakufu/core/Types.hpp"

#include <expected>

namespace danmakufu {
// What a script wants to do with a path.
enum class FileAccess : u8 {
  Read,  // read, list, stat, test for existence
  Write, // create, overwrite, append, rename, remove
  Save,  // a common data file: like Write, but a sandboxed script may use the save folder
};

template <class T> using FileResult = std::expected<T, String>; // the error is a message for the script

// The name a game's saves go under (data/<name>/...), from the path of the script that was started, relative to the game folder: its
// folder under script/ ("script/MyGame/stages/One.lua" is "MyGame"), or the file's own name if it is in no folder of its own.
String gameNameOf(const path_t &script);

//****************************************************************************
// FilePolicy
//	Decides which files a script may touch. The level is granted by the game's th_dnh.def (scripting.fileAccess), never by a
//	script:
//	  SANDBOX  reads inside the game folder; writes nothing, except common data files in <game>/data/
//	  GAME     reads and writes inside the game folder - but not the files that would let a script widen its own access
//	           (th_dnh.def, config.dat, executables and libraries, the script runtime's own folder)
//	  FULL     reads and writes anywhere the user can; the user has trusted these scripts
//
//	A script's path is UTF-8 with '/' or '\'; a relative one starts at the game folder. A path is judged by where it really
//	leads: ".." and symbolic links are resolved first, so neither can step out of the game folder.
//****************************************************************************
class FilePolicy {
public:
  static constexpr Str SAVE_FOLDER = "data";

  FilePolicy(FileAccessLevel level, const path_t &gameRoot, Vec<path_t> protectedFolders = {});

  [[nodiscard]] FileAccessLevel level() const { return mLevel; }
  [[nodiscard]] const path_t &root() const { return mRoot; }

  // The real path `path` leads to, or why the script may not have it.
  [[nodiscard]] FileResult<path_t> resolve(Str path, FileAccess access) const;

  // While a replay plays back, a script's writes and saves are refused whatever its level: playing a recording back must not
  // change the disk.
  void setWritesBlocked(const bool blocked) { mWritesBlocked = blocked; }
  [[nodiscard]] bool writesBlocked() const { return mWritesBlocked; }

private:
  bool mWritesBlocked{false};
  [[nodiscard]] bool isProtected(const path_t &target) const;

  FileAccessLevel mLevel;
  path_t mRoot; // canonical
  Vec<path_t> mProtectedFolders; // canonical
};

struct DirectoryEntry {
  String name;
  bool isDirectory{false};
  u64 size{0}; // 0 for folders
};

struct FileStat {
  bool isDirectory{false};
  u64 size{0};
  i64 modified{0}; // seconds since 1970-01-01 UTC
};

//****************************************************************************
// ScriptFiles
//	The file operations a script gets, each one checked by the FilePolicy. Failures come back as a message instead of an
//	exception: a missing file is an ordinary thing for a script to ask about.
//****************************************************************************
class ScriptFiles {
public:
  // A file larger than this is not read into memory.
  static constexpr u64 MAX_READ_BYTES = 256ULL * 1024 * 1024;

  explicit ScriptFiles(FilePolicy policy) : mPolicy{MOVE(policy)} {}

  [[nodiscard]] const FilePolicy &policy() const { return mPolicy; }
  void setWritesBlocked(const bool blocked) { mPolicy.setWritesBlocked(blocked); }

  // The file's bytes (a Luau string holds any bytes, so this serves text and binary alike).
  [[nodiscard]] FileResult<String> read(Str path) const;

  // Replaces the file with `data` (the old one is only replaced once the new one is complete), creating its folder.
  // `access` is Write for a script's own files and Save for common data.
  [[nodiscard]] FileResult<void> write(Str path, Str data, FileAccess access = FileAccess::Write) const;

  // Adds `data` to the end of the file, creating it (and its folder) if need be.
  [[nodiscard]] FileResult<void> append(Str path, Str data) const;

  // True if something exists at the path. A path the script may not read is an error, not "false".
  [[nodiscard]] FileResult<bool> exists(Str path) const;

  [[nodiscard]] FileResult<FileStat> stat(Str path) const;

  // The folder's entries sorted by name.
  [[nodiscard]] FileResult<Vec<DirectoryEntry>> list(Str path) const;

  // Creates the folder and any missing parents; fine if it is already there.
  [[nodiscard]] FileResult<void> makeDirectory(Str path) const;

  // Removes a file or an empty folder.
  [[nodiscard]] FileResult<void> remove(Str path) const;

  // Moves a file or folder, replacing an existing file.
  [[nodiscard]] FileResult<void> rename(Str from, Str to) const;

private:
  FilePolicy mPolicy;
};
} // namespace danmakufu
