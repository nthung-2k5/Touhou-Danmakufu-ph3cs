#pragma once
#include "Std.hpp"
#include <SDL3/SDL.h>

class Path {
public:
  // static String GetFileDirectory(const String &path);
  // static String GetDirectoryName(const String &path);
  // static String GetFileName(const String &path);
  // static String GetDriveName(const String &path);
  // static String GetFileNameWithoutExtension(const String &path);
  // static String GetFileExtension(const String &path);

  // Returns the path of the executable.
  // static String getModuleName();

  // Returns the directory of the executable.
  static path_t getModuleDirectory() {
    static path_t path(SDL_GetBasePath());
    return path;
  }

  // Returns the directory of the path relative to the executable's directory.
  // static String GetDirectoryWithoutModuleDirectory(const String &path);
  //
  // // Returns the the path relative to the executable's directory.
  // static String GetPathWithoutModuleDirectory(const String &path);
  //
  // // Replaces the executable's directory with the specified string
  // static String ReduceModuleDirectory(const String &path, String rep = L"../");
  //
  // static String GetRelativeDirectory(const String &from, const String &to);
  // static String ExtendRelativeToFull(const String &dir, String path);
  //
  // // Replaces all the '\\' characters with '/'.
  // static String ReplaceYenToSlash(const String &path);
  //
  // // Appends a '/' at the back if one doesn't already exist.
  // static String AppendSlash(const String &path);
  //
  // static String Canonicalize(const String &srcPath);
  //
  // // Replaces all the '/' characters with '\\' (at the very least).
  // static String MakePreferred(const String &srcPath);
  //
  // static String GetUnique(const String &srcPath);
};