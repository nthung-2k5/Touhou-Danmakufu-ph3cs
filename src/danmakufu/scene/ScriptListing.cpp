// What the script-select screen lists, worked out from the backends' table alone: no engine, so the tests can run it.
#include "danmakufu/scene/ScriptCatalog.hpp"

#include "danmakufu/core/Path.hpp"

using namespace danmakufu;

namespace {
Vec<String> split(const String &text, const char separator) {
  Vec<String> parts;
  size_t start = 0;
  while (true) {
    const size_t end = text.find(separator, start);
    if (end == String::npos) {
      parts.push_back(text.substr(start));
      return parts;
    }
    parts.push_back(text.substr(start, end - start));
    start = end + 1;
  }
}

// Relative to the executable where that makes sense; absolute for a file outside its folder (an extra root), where a relative path
// would only be a chain of "../", and on another drive, where there is none (fs::relative then returns an empty path, no error).
String relativeToExe(const path_t &absolute) {
  std::error_code ec;
  const path_t rel = fs::relative(absolute, Path::getExecutableDirectory(), ec);
  const bool outside = ec || rel.empty() || rel.generic_string().starts_with("..");
  return (outside ? absolute : rel).lexically_normal().generic_string();
}

// "./art.png" is relative to the script's folder, anything else to the executable.
String resolveImage(const String &image, const String &assemblyPath) {
  if (image.empty()) return {};
  if (image.starts_with("./") || image.starts_with(".\\")) {
    return (path_t{assemblyPath}.parent_path() / image.substr(2)).lexically_normal().generic_string();
  }
  return path_t{image}.lexically_normal().generic_string();
}

bool accepts(const ScriptFilter filter, const ScriptKind kind) {
  switch (filter) {
  case ScriptFilter::Single:
    return kind == ScriptKind::Single;
  case ScriptFilter::Plural:
    return kind == ScriptKind::Plural;
  case ScriptFilter::Stage:
    return kind == ScriptKind::Stage;
  case ScriptFilter::Package:
    return kind == ScriptKind::Package;
  case ScriptFilter::Player:
    return kind == ScriptKind::Player;
  case ScriptFilter::All:
  case ScriptFilter::Directory:
    return kind != ScriptKind::Player; // player scripts are only offered by the player-select
  }
  return false;
}

struct ScannedScript {
  path_t file; // as the backend found it
  ScriptEntry entry;
};

Vec<ScannedScript> parseTable(const String &table) {
  Vec<ScannedScript> scripts;

  for (const String &record : split(table, '\x1e')) {
    if (record.empty()) continue;

    const Vec<String> f = split(record, '\x1f');
    if (f.size() < 11) continue;

    ScriptEntry entry;
    entry.path = relativeToExe(f[0]);
    entry.entry = f[1];
    entry.kind = static_cast<ScriptKind>(std::clamp(std::atoi(f[2].c_str()), 0, 4));
    entry.id = f[3];
    entry.title = f[4];
    entry.text = f[5];
    entry.image = resolveImage(f[6], entry.path);
    entry.replayName = f[7];
    entry.background = f[8];
    entry.system = f[9];
    if (!f[10].empty()) entry.players = split(f[10], '\x1d');
    entry.hidden = f.size() > 11 && f[11] == "1";

    scripts.push_back({path_t{f[0]}, MOVE(entry)});
  }

  return scripts;
}
} // namespace

Vec<ScriptEntry> danmakufu::listScripts(
  const String &table, const ScriptFilter filter, const path_t &root, const String &directory, const bool includeHidden
) {
  Vec<ScriptEntry> result;
  Vec<String> folders;

  path_t base = root.lexically_normal();
  if (!base.has_filename()) base = base.parent_path(); // without a trailing separator

  for (ScannedScript &script : parseTable(table)) {
    ScriptEntry &entry = script.entry;
    if (entry.title.empty() || !accepts(filter, entry.kind)) continue; // like the original: no title, no listing
    if (entry.hidden && !includeHidden) continue;

    if (filter == ScriptFilter::Directory) {
      const path_t inside = script.file.lexically_normal().lexically_relative(base);
      if (inside.has_parent_path()) { // further down: it makes the folder it is under worth showing
        const String name = inside.begin()->generic_string();
        if (ranges::find(folders, name) == folders.end()) folders.push_back(name);
        continue;
      }
    }
    result.push_back(MOVE(entry));
  }

  for (const String &name : folders) {
    ScriptEntry folder;
    folder.kind = ScriptKind::Directory;
    folder.title = name;
    folder.folder = directory + name + "/";
    result.push_back(MOVE(folder));
  }
  return result;
}
