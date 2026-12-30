#pragma once

namespace danmakufu {
class Path {
  static path_t getExecutablePathImpl();

public:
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

  static String absolute(const Str path, const bool mustExists = false) {
    const path_t fsPath = mustExists ? fs::canonical(path) : fs::weakly_canonical(path);
    return fsPath.generic_string();
  }

  static String relative(const Str path, const bool mustExists = false) {
    const path_t fsPath = mustExists ? fs::relative(path) : fs::proximate(path);
    return fsPath.generic_string();
  }

  static Str fileName(const Str path) {
    const size_t last_slash = path.find_last_of("/\\");

    if (last_slash == std::string_view::npos) {
      return path; // No slash found, the whole thing is the filename
    }

    return path.substr(last_slash + 1);
  }

  /**
   * Lets sanitize() accept files under `directory`, a folder outside the executable's folder, by their absolute path. For
   * --script-dir (a C# script project's output folder, run with `dotnet run`): its scripts see their folder as an absolute
   * path and load their pictures and sounds from it. Call at start-up only, before any other thread runs.
   */
  static void allowRoot(const path_t &directory) {
    String root = fs::absolute(directory).lexically_normal().generic_string();
    if (!root.ends_with('/')) root += '/';
    if (ranges::find(allowedRoots(), root) == allowedRoots().end()) allowedRoots().push_back(MOVE(root));
  }

  /**
   * Sanitizes a path by ensuring it's relative, doesn't contain parent directory references, and is in a portable
   * (forward slashes separator) format. Returns None if the path is invalid or unsafe. A path under a folder given to
   * allowRoot() is the exception: it comes back absolute (normalized, forward slashes). Text that is not UTF-8 is an invalid
   * path on Windows.
   */
  static Option<String> sanitize(const Str path) {
    try {
      const path_t fsPath = fs::proximate(path);
      String genericPath = fsPath.generic_string();
      if (!fsPath.is_absolute() && !genericPath.starts_with("../") && genericPath != "..") return genericPath;

      return underAllowedRoot(path);
    } catch (const std::system_error &) { // fs::filesystem_error, or what MSVC throws for a path that is not UTF-8
      return None;
    }
  }

private:
  static Vec<String> &allowedRoots() {
    static Vec<String> roots;
    return roots;
  }

  // The absolute form of `path` if it lies under a folder given to allowRoot() (the case of the letters is ignored on Windows)
  static Option<String> underAllowedRoot(const Str path) {
    if (allowedRoots().empty()) return None;

    String absolute = fs::absolute(path_t{path}).lexically_normal().generic_string();
    for (const String &root : allowedRoots()) {
      if (absolute.size() <= root.size()) continue;
#ifdef _WIN32
      const bool inside = std::equal(root.begin(), root.end(), absolute.begin(), [](const unsigned char a, const unsigned char b) {
        return std::tolower(a) == std::tolower(b);
      });
#else
      const bool inside = absolute.starts_with(root);
#endif
      if (inside) return absolute;
    }
    return None;
  }

public:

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

  static path_t getCanonical(const path_t &srcPath) { return fs::weakly_canonical(srcPath); }

  // For file systems that tell "Img/Boss.PNG" from "img/boss.png" (scripts written on Windows often get the case of
  // an asset path wrong): the path as it is actually spelled on disk, found by matching every component ignoring
  // ASCII case. A component that exists as written is kept; of several that differ only in case, the smallest wins,
  // so the answer does not depend on directory order. None when some component does not exist at all.
  static Option<path_t> findIgnoringCase(const path_t &path);
};
} // namespace danmakufu
