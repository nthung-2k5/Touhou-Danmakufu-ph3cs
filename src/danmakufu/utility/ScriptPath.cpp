#include "danmakufu/utility/ScriptPath.hpp"

#include "danmakufu/core/Path.hpp"
#include "danmakufu/utility/StringUtils.hpp"

using namespace danmakufu;

namespace {
struct SplitPath {
  Str drive;
  Str dir;
  Str name;
  Str ext;
};

// Same decomposition as the CRT's _splitpath: an optional "X:" drive, the directory up to and
// including the last separator, then the file name and the extension (from the last '.' of the
// file name). The pieces view into `path`.
SplitPath splitPath(const Str path) {
  SplitPath res;
  size_t dirStart = 0;
  if (path.size() >= 2 && path[1] == ':') {
    res.drive = path.substr(0, 2);
    dirStart = 2;
  }

  size_t nameStart = dirStart;
  if (const size_t sep = path.find_last_of("/\\"); sep != Str::npos && sep >= dirStart) nameStart = sep + 1;
  res.dir = path.substr(dirStart, nameStart - dirStart);

  const Str file = path.substr(nameStart);
  if (const size_t dot = file.rfind('.'); dot != Str::npos) {
    res.name = file.substr(0, dot);
    res.ext = file.substr(dot);
  } else {
    res.name = file;
  }
  return res;
}

struct NormalizedPath {
  String root; // "", "C:", "C:/", "/" or "//" (UNC)
  Vec<String> segments;
  bool trailingSlash{false};
};

// Lexical normalization: separators become '/', "." segments and empty segments are dropped, ".."
// folds into the previous segment (and is dropped at a root). Never touches the file system.
NormalizedPath normalizePath(const String &srcPath) {
  const String p = StringUtils::replace(srcPath, '\\', '/');

  NormalizedPath res;
  size_t pos = 0;
  if (p.size() >= 2 && p[1] == ':') {
    res.root = p.substr(0, 2);
    pos = 2;
  }
  if (pos < p.size() && p[pos] == '/') {
    if (res.root.empty() && pos + 1 < p.size() && p[pos + 1] == '/' && (pos + 2 >= p.size() || p[pos + 2] != '/')) {
      res.root = "//";
      pos += 2;
    } else {
      res.root += '/';
      ++pos;
    }
  }
  const bool rooted = !res.root.empty() && res.root.back() == '/';

  const Str rest = Str(p).substr(pos);
  for (size_t start = 0; start <= rest.size();) {
    size_t end = rest.find('/', start);
    if (end == Str::npos) end = rest.size();
    const Str seg = rest.substr(start, end - start);
    start = end + 1;

    if (seg.empty() || seg == ".") continue;
    if (seg == "..") {
      if (!res.segments.empty() && res.segments.back() != "..") {
        res.segments.pop_back();
      } else if (!rooted) {
        res.segments.emplace_back(seg);
      }
      continue;
    }
    res.segments.emplace_back(seg);
  }
  res.trailingSlash = !p.empty() && p.back() == '/' && !res.segments.empty();
  return res;
}

String toUtf8String(const path_t &path) {
  const auto u8 = path.u8string();
  return String(reinterpret_cast<const char *>(u8.data()), u8.size());
}
} // namespace

//*******************************************************************
// PathProperty
//*******************************************************************
String PathProperty::GetFileDirectory(const String &path) {
  const auto [drive, dir, name, ext] = splitPath(path);
  return String(drive) + String(dir);
}

String PathProperty::GetFileName(const String &path) {
  const auto [drive, dir, name, ext] = splitPath(path);
  return String(name) + String(ext);
}

String PathProperty::GetFileExtension(const String &path) { return String(splitPath(path).ext); }

// The executable's directory, with a trailing separator.
const String &PathProperty::GetModuleDirectory() {
  static const String moduleDir =
    toUtf8String(Path::getExecutableDirectory()) + static_cast<char>(path_t::preferred_separator);
  return moduleDir;
}

String PathProperty::ReduceModuleDirectory(const String &path, String rep) {
  const String &dirModule = GetModuleDirectory();
  String res = GetUnique(path);
  if (res.find(dirModule) != String::npos) {
    res = res.substr(dirModule.size());
    res = rep + res;
  }
  return res;
}

String PathProperty::ReplaceYenToSlash(const String &path) { return StringUtils::replace(path, '\\', '/'); }

// Lexically normalized, with backslash separators (what shlwapi's PathCanonicalize produced).
String PathProperty::Canonicalize(const String &srcPath) {
  const NormalizedPath n = normalizePath(srcPath);

  String res = n.root;
  for (size_t i = 0; i < n.segments.size(); ++i) {
    if (i > 0) res += '/';
    res += n.segments[i];
  }
  if (n.trailingSlash) res += '/';
  return StringUtils::replace(res, '/', '\\');
}

String PathProperty::GetUnique(const String &srcPath) {
  const String p = Canonicalize(srcPath);
  return ReplaceYenToSlash(p);
}

String PathProperty::ResolveFrom(const String &file, const String &path) {
  // Only the start counts: "./" is also inside every "../" further on, which GetUnique takes care of
  const bool relativeToFile = path.starts_with("./") || path.starts_with("../");
  return GetUnique(relativeToFile ? GetFileDirectory(file) + path : path);
}
