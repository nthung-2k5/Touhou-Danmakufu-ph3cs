#pragma once
#ifdef _WIN32
#include <windows.h>
#elif __APPLE__
#include <mach-o/dyld.h>
#else
#include <unistd.h>
#endif

class Path {
  // static path_t getExecutableDirectoryImpl() {
  //   const path_t path(SDL_GetBasePath());
  //   return fs::canonical(path);
  // }

  static path_t getExecutablePathImpl() {
#ifdef _WIN32
    Array<wchar_t, MAX_PATH> buffer;
    GetModuleFileNameW(nullptr, buffer.data(), buffer.size());
    return buffer.data();

#elif __APPLE__
    Array<char, 1024> buffer;
    uint32_t size = buffer.size();
    if (_NSGetExecutablePath(buffer, &size) == 0) {
      return buffer.data();
    }

    return "";
#else // Linux / POSIX
    Array<char, PATH_MAX> buffer;
    ssize_t count = readlink("/proc/self/exe", buffer.data(), buffer.size());
    if (count != -1) {
      return String(buffer, count);
    }

    return "";
#endif
  }

public:
  // static String GetFileDirectory(const String &path);
  // static String GetDirectoryName(const String &path);

  // static String GetFileNameWithoutExtension(const String &path);
  // static String GetFileExtension(const String &path);

  // Returns the directory of the executable.
  static path_t getExecutableDirectory() {
    static path_t path(getExecutablePath().parent_path());
    return path;
  }

  static path_t getExecutablePath() {
    static path_t path(fs::canonical(getExecutablePathImpl()));
    return path;
  }

  static String getExecutableName() {
    static String name(getExecutablePath().filename().string());
    return name;
  }

  static String getExecutableNameWithoutExtension() {
    static String name(getExecutablePath().stem().string());
    return name;
  }

  // Like C# Path.Combine, but the beginning is the module directory
  static path_t makePath(const std::initializer_list<Str> paths) {
    path_t res = getExecutableDirectory();
    for (const path_t path : paths) {
      res /= path;
    }
    return res;
  }

  // Returns the path relative to the executable's directory.
  static path_t getRelativePath(const path_t &path, const path_t &baseDir = getExecutableDirectory()) {
    return fs::relative(path, baseDir);
  }

  static String absolute(const String &path, const bool mustExists = false) {
    const path_t fsPath = mustExists ? fs::canonical(path) : fs::weakly_canonical(path);
    return fsPath.generic_string();
  }

  static String relative(const String &path, const bool mustExists = false) {
    const path_t fsPath = mustExists ? fs::relative(path) : fs::proximate(path);
    return fsPath.generic_string();
  }

  /**
   * Sanitizes a path by ensuring it's relative, doesn't contain parent directory references, and is in a portable
   * (forward slashes separator) format. Returns None if the path is invalid or unsafe.
   */
  static Option<String> sanitize(const String &path) {
    try {
      const path_t fsPath = fs::proximate(path);
      if (fsPath.is_absolute()) return None;

      String genericPath = fsPath.generic_string();
      if (genericPath.starts_with("../")) return None;

      return genericPath;
    } catch (const fs::filesystem_error &) {
      return None;
    }
  }

  static constexpr Str getDirectoryName(const Str path) {
    if (path.empty()) return {};

    // Find the last occurrence of either slash
    const size_t lastSlash = path.find_last_of("/\\");

    // If no slash is found, there is no directory component
    if (lastSlash == Str::npos) {
      return {};
    }

    // If the path ends with a slash, we need to find the slash before that
    // to mimic .NET behavior where GetDirectoryName("C:/Users/") returns "C:/Users"
    if (lastSlash == path.size() - 1) {
      const Str sub = path.substr(0, lastSlash);
      const size_t secondLastSlash = sub.find_last_of("/\\");
      if (secondLastSlash == Str::npos) return {};
      return path.substr(0, secondLastSlash);
    }

    return path.substr(0, lastSlash);
  }

  static bool isRelativeTo(const path_t &path, const path_t &base = getExecutableDirectory()) {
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
    const path_t moduleDir = getExecutableDirectory();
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