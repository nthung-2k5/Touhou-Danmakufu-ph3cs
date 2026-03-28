#pragma once
#include <algorithm>

#include "Std.hpp"

class Path {
  static path_t getModuleDirectoryImpl() {
    const path_t path(SDL_GetBasePath());
    return fs::canonical(path);
  }

public:
  // static String GetFileDirectory(const String &path);
  // static String GetDirectoryName(const String &path);

  // static String GetFileNameWithoutExtension(const String &path);
  // static String GetFileExtension(const String &path);

  // Returns the directory of the executable.
  static path_t getModuleDirectory() {
    static path_t path(getModuleDirectoryImpl());
    return path;
  }

  // Like C# Path.Combine, but the beginning is the module directory
  static path_t makePath(const std::initializer_list<Str> paths) {
    path_t res = getModuleDirectory();
    for (const path_t path : paths) {
      res /= path;
    }
    return res;
  }

  // Returns the path relative to the executable's directory.
  static path_t getRelativePath(const path_t &path, const path_t &baseDir = getModuleDirectory()) {
    return fs::relative(path, baseDir);
  }

  /**
   * Normalizes the given path by resolving any symbolic links, redundant separators, and relative components.
   * For absolute paths, it checks if the path exists on the filesystem and returns its canonical form. For relative
   * paths, it ensures that there are no parent references (../) and returns the normalized path. If the path is
   * invalid, it returns an error message.
   * @param path The path to normalize. It can be either absolute or relative. If it's absolute, it must exist on the
   * filesystem. If it's relative, it must not contain any parent references (../).
   * @return A Result containing the normalized path if successful, or an error message if the path is invalid.
   */
  static Result<path_t, String> normalize(const path_t &path) {
    if (path.is_absolute()) {
      if (fs::exists(path)) {
        return fs::canonical(path);
      }

      return std::unexpected("Error: Absolute path does not exist.");
    }

    for (const auto &part : path) {
      if (part == "..") {
        return std::unexpected("[Parent Relative] Error: Parent references (../) are not allowed.");
      }
    }

    const fs::path normalized = path.lexically_normal();

    if (normalized == ".") {
      return std::unexpected("Error: Path cannot be just '.'");
    }

    return fs::weakly_canonical(normalized);
  }

  static bool isRelativeTo(const path_t &path, const path_t &base = getModuleDirectory()) {
    if (!path.is_absolute() || !base.is_absolute()) {
      throw std::invalid_argument("Both target and base paths must be absolute.");
    }

    // A path cannot be inside a base that has more components than it
    const auto distancePath = std::distance(path.begin(), path.end());
    const auto distanceBase = std::distance(base.begin(), base.end());

    if (distancePath < distanceBase) return false;

    // Compare component by component
    auto [itrBase, itrPath] = ranges::mismatch(base, path);

    // If we reached the end of the base path, target starts with base
    return itrBase == base.end();
  }

  // Replaces the executable's directory with the specified string
  static path_t ReduceModuleDirectory(const path_t &path, const path_t &prefix = "../") {
    const path_t moduleDir = getModuleDirectory();
    path_t res = getCanonical(path);

    // Check if 'path' is inside 'dirModule'
    if (auto [root, relative] = std::ranges::mismatch(moduleDir, res); root == moduleDir.end()) {
      // Match found: create a new path starting with 'prefix' followed by the remainder
      path_t result = prefix;
      for (; relative != res.end(); ++relative) {
        result /= *relative; // The /= operator handles OS-specific separators
      }
      return result;
    }

    return res;
  }

  // static String GetRelativeDirectory(const String &from, const String &to);
  // static String ExtendRelativeToFull(const String &dir, String path);

  static path_t getCanonical(const path_t &srcPath) { return fs::weakly_canonical(srcPath); }
};