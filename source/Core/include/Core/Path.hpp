#pragma once
#include "Std.hpp"

class Path {
public:
  // static String GetFileDirectory(const String &path);
  // static String GetDirectoryName(const String &path);
  // static String GetFileName(const String &path);
  // static String GetDriveName(const String &path);
  // static String GetFileNameWithoutExtension(const String &path);
  // static String GetFileExtension(const String &path);

  // Returns the path of the executable.
  static path_t getModuleName() {}

  // Returns the directory of the executable.
  static path_t getModuleDirectory() {
    static path_t path(SDL_GetBasePath());
    return path;
  }

  // Returns the path relative to the executable's directory.
  static Option<path_t> getRelativePath(const path_t &path, const path_t &baseDir = getModuleDirectory()) {
    return fs::relative(path, baseDir);
  }

  // // Replaces the executable's directory with the specified string
  static Option<path_t> ReduceModuleDirectory(const String &path, String replace = "../") {}

  // static String GetRelativeDirectory(const String &from, const String &to);
  // static String ExtendRelativeToFull(const String &dir, String path);
  //
  // static String Canonicalize(const String &srcPath);
  //
  // // Replaces all the '/' characters with '\\' (at the very least).
  // static String MakePreferred(const String &srcPath);

  static path_t GetCanonical(const path_t &srcPath) { return fs::weakly_canonical(srcPath); }
};