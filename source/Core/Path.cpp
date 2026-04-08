#include "Path.hpp"

#ifdef _WIN32
#include <windows.h>
#elif __APPLE__
#include <mach-o/dyld.h>
#else
#include <unistd.h>
#endif

path_t Path::getExecutablePathImpl() {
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
