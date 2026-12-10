#include "Path.hpp"

#ifdef _WIN32
#include <windows.h>
#elif __APPLE__
#include <mach-o/dyld.h>
#else
#include <climits>
#include <unistd.h>
#endif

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
String asciiLower(String s) {
  ranges::transform(s, s.begin(), [](const unsigned char c) { return static_cast<char>(std::tolower(c)); });
  return s;
}
} // namespace

Option<path_t> Path::findIgnoringCase(const path_t &path) {
  path_t resolved = path.root_path();
  for (const path_t &part : path.relative_path()) {
    const String name = part.generic_string();
    if (name.empty() || name == ".") continue;
    if (name == "..") {
      resolved /= part;
      continue;
    }

    std::error_code ec;
    path_t exact = resolved / part;
    if (fs::exists(exact, ec)) {
      resolved = MOVE(exact);
      continue;
    }

    const String wanted = asciiLower(name);
    Option<String> match;
    for (fs::directory_iterator it(resolved.empty() ? path_t(".") : resolved, ec), end; !ec && it != end;
         it.increment(ec)) {
      String real = it->path().filename().generic_string();
      if (asciiLower(real) != wanted) continue;
      if (!match || real < *match) match = MOVE(real);
    }
    if (!match) return None;
    resolved /= *match;
  }
  return resolved;
}
