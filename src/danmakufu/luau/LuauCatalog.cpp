#include "danmakufu/luau/LuauCatalog.hpp"

#include "danmakufu/script_core/ScriptHeader.hpp"

#include <fstream>

using namespace danmakufu;

namespace {
// The header is at the top of the file; this much of it is plenty.
constexpr usize HEADER_BYTES = 16 * 1024;

bool isLuauFile(const path_t &path) {
  String extension = path.extension().generic_string();
  ranges::transform(extension, extension.begin(), [](const unsigned char c) { return static_cast<char>(std::tolower(c)); });
  return extension == ".lua" || extension == ".luau";
}

String readHead(const path_t &path) {
  std::ifstream in{path, std::ios::binary};
  String head(HEADER_BYTES, '\0');
  in.read(head.data(), static_cast<std::streamsize>(head.size()));
  head.resize(static_cast<usize>(in.gcount()));
  return head;
}

void collect(const path_t &directory, const bool recursive, Vec<path_t> &out) {
  std::error_code ec;
  if (recursive) {
    for (fs::recursive_directory_iterator it{directory, fs::directory_options::skip_permission_denied, ec}, end; !ec && it != end;
         it.increment(ec)) {
      if (it->is_regular_file(ec) && isLuauFile(it->path())) out.push_back(it->path());
    }
  } else {
    for (fs::directory_iterator it{directory, ec}, end; !ec && it != end; it.increment(ec)) {
      if (it->is_regular_file(ec) && isLuauFile(it->path())) out.push_back(it->path());
    }
  }
}
} // namespace

Option<ScriptHeader> danmakufu::readLuauScriptHeader(const path_t &file) {
  return parseScriptHeader(readHead(file), file.stem().generic_string());
}

String danmakufu::enumerateLuauScripts(const path_t &directory, const bool recursive) {
  Vec<path_t> files;
  collect(directory, recursive, files);
  ranges::sort(files); // the same listing whatever order the filesystem returns

  String table;
  for (const path_t &file : files) {
    const Option<ScriptHeader> header = readLuauScriptHeader(file);
    if (!header) continue;

    table += serializeCatalogRecord(file.generic_string(), "", *header);
  }
  return table;
}
