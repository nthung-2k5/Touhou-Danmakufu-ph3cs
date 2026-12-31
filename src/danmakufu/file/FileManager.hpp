#pragma once

#include "danmakufu/core/Sync.hpp"
#include "danmakufu/archive/ArchiveFile.hpp"

#include "danmakufu/core/Path.hpp"

namespace danmakufu {
//****************************************************************************
// FileManager
//	Opens the files a game is made of: loose files in the game folder, and files packed in the .dat archives that th_dnh.def
//	names (package.archives). A loose file wins over a packed one, and an archive added later wins over an earlier one, so a
//	fixed file can be shipped beside an archive or in a second one.
//
//	This file manager only handles assets in the game; for "external" files, use the Stream API directly.
//****************************************************************************
class FileManager final {
  friend class Engine; // the one owner: engine().files()
  friend struct FileManagerTest;

  FileManager();

public:
  ~FileManager();

private:
  struct PackedFile {
    ArchiveFile *archive;
    const ArchiveFileEntry *entry;
  };

  mutable Mutex mMutex;       // guards the members below: files are opened off the main thread too
  mutable Mutex mDecodeMutex; // held while an entry is read: every read of an archive shares its file position

  HashSet<String> mLoadedArchives;
  Vec<Box<ArchiveFile>> mArchives;       // owns every opened archive: PackedFile points into it
  BTreeMap<String, PackedFile> mPackedFiles; // by path, relative to the game folder

  // The packed file of that path, its case as written or ignored. Locks mMutex.
  Option<PackedFile> findPacked(const String &path, bool ignoreCase) const;
  Rc<Stream> openPacked(const PackedFile &file, const String &path) const;

public:
  // Makes `path` the current folder, which relative paths start from, and lets go of every archive.
  void reset(const path_t &path = Path::getExecutableDirectory());

  // Makes the files of an archive in the game folder available. Their paths start from the archive's own folder: "script/a.png" in
  // "game.dat" is script/a.png, and "a.png" in "script/game.dat" is the same file. Only the list of files is read here; a
  // file is decoded when it is opened. False (and logged) if the archive cannot be read.
  bool addArchiveFile(Str archivePath);

  // Whether getFileStream would find the file, loose or packed. Logs nothing.
  bool fileExists(Str path) const;

  // Any thread. Null (and logged) if there is no such file, a packed one is damaged, or the path leads out of the game folder
  // (see Path::sanitize).
  Rc<Stream> getFileStream(Str path) const;
};
} // namespace danmakufu
