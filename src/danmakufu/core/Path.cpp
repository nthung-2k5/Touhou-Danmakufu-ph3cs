#include "danmakufu/core/Path.hpp"

#ifdef _WIN32
#include <windows.h>
#elif __APPLE__
#include <mach-o/dyld.h>
#else
#include <climits>
#include <unistd.h>
#endif

using namespace danmakufu;

path_t Path::getExecutablePathImpl() {
#ifdef _WIN32
  Array<wchar_t, MAX_PATH> buffer;
  GetModuleFileNameW(nullptr, buffer.data(), static_cast<DWORD>(buffer.size()));
  return buffer.data();

#elif __APPLE__
  uint32_t size = 0;
  _NSGetExecutablePath(nullptr, &size); // fails, but tells how much room the path needs
  String buffer(size, '\0');
  if (_NSGetExecutablePath(buffer.data(), &size) == 0) {
    return path_t(buffer.c_str());
  }

  return "";
#else // Linux / POSIX
  Array<char, PATH_MAX> buffer;
  const ssize_t count = readlink("/proc/self/exe", buffer.data(), buffer.size());
  if (count > 0) {
    return path_t(String(buffer.data(), static_cast<size_t>(count)));
  }

  return "";
#endif
}

namespace {
// Of a name as the system spells it (UTF-16 on Windows): converting one to a narrow string throws if the code page lacks a letter
path_t::string_type asciiLower(path_t::string_type s) {
  for (auto &c : s)
    if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
  return s;
}
} // namespace

Option<path_t> Path::findIgnoringCase(const path_t &path) {
  path_t resolved = path.root_path();
  for (const path_t &part : path.relative_path()) {
    if (part.empty() || part == ".") continue;
    if (part == "..") {
      resolved /= part;
      continue;
    }

    std::error_code ec;
    path_t exact = resolved / part;
    if (fs::exists(exact, ec)) {
      resolved = MOVE(exact);
      continue;
    }

    const path_t::string_type wanted = asciiLower(part.native());
    Option<path_t::string_type> match;
    for (fs::directory_iterator it(resolved.empty() ? path_t(".") : resolved, ec), end; !ec && it != end;
         it.increment(ec)) {
      path_t::string_type real = it->path().filename().native();
      if (asciiLower(real) != wanted) continue;
      if (!match || real < *match) match = MOVE(real);
    }
    if (!match) return None;
    resolved /= *match;
  }
  return resolved;
}
