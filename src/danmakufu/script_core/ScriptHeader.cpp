#include "danmakufu/script_core/ScriptHeader.hpp"

using namespace danmakufu;

namespace {
constexpr char RECORD_SEPARATOR = '\x1e';
constexpr char FIELD_SEPARATOR = '\x1f';
constexpr char ITEM_SEPARATOR = '\x1d';

constexpr Str WHITESPACE = " \t\r";

Str trim(Str text) {
  const usize first = text.find_first_not_of(WHITESPACE);
  if (first == Str::npos) return {};
  return text.substr(first, text.find_last_not_of(WHITESPACE) - first + 1);
}

bool equalsIgnoreCase(const Str a, const Str b) {
  return ranges::equal(a, b, [](const char x, const char y) {
    return std::tolower(static_cast<unsigned char>(x)) == std::tolower(static_cast<unsigned char>(y));
  });
}

Option<ScriptHeaderKind> parseKind(const Str value) {
  constexpr std::pair<Str, ScriptHeaderKind> KINDS[] = {
    {"single", ScriptHeaderKind::Single}, {"plural", ScriptHeaderKind::Plural}, {"stage", ScriptHeaderKind::Stage},
    {"package", ScriptHeaderKind::Package}, {"player", ScriptHeaderKind::Player},
  };
  for (const auto &[name, kind] : KINDS) {
    if (equalsIgnoreCase(value, name)) return kind;
  }
  return {};
}

bool parseBool(const Str value, const bool fallback) {
  if (equalsIgnoreCase(value, "true")) return true;
  if (equalsIgnoreCase(value, "false")) return false;
  return fallback;
}

Vec<String> splitList(const Str value) {
  Vec<String> items;
  usize start = 0;
  while (start <= value.size()) {
    usize end = value.find(',', start);
    if (end == Str::npos) end = value.size();
    if (const Str item = trim(value.substr(start, end - start)); !item.empty()) items.emplace_back(item);
    start = end + 1;
  }
  return items;
}

String clean(const Str value) {
  String out;
  for (const char c : value) {
    if (c != RECORD_SEPARATOR && c != FIELD_SEPARATOR && c != ITEM_SEPARATOR) out += c;
  }
  return out;
}
} // namespace

Option<ScriptHeader> danmakufu::parseScriptHeader(const Str source, const Str defaultId) {
  ScriptHeader header;
  Option<ScriptHeaderKind> kind;

  usize pos = 0;
  while (pos < source.size()) {
    usize end = source.find('\n', pos);
    if (end == Str::npos) end = source.size();
    Str line = trim(source.substr(pos, end - pos));
    pos = end + 1;

    // a byte-order mark in front of the first line is not part of it
    if (line.starts_with("\xEF\xBB\xBF")) line.remove_prefix(3);

    if (line.empty()) continue;
    if (!line.starts_with("--")) break; // the header ends where the code begins
    if (!line.starts_with("--@")) continue; // an ordinary comment

    line.remove_prefix(3);
    const usize split = line.find_first_of(WHITESPACE);
    const Str key = line.substr(0, split);
    const Str value = split == Str::npos ? Str{} : trim(line.substr(split));

    if (key == "kind") {
      kind = parseKind(value);
    } else if (key == "id") {
      header.id = value;
    } else if (key == "title") {
      header.title = value;
    } else if (key == "text") {
      header.text = value;
    } else if (key == "image") {
      header.image = value;
    } else if (key == "replayName") {
      header.replayName = value;
    } else if (key == "background") {
      header.background = value;
    } else if (key == "system") {
      header.system = value;
    } else if (key == "stage") {
      header.stage = parseBool(value, header.stage);
    } else if (key == "customHud") {
      header.customHud = parseBool(value, header.customHud);
    } else if (key == "hidden") {
      header.hidden = parseBool(value, header.hidden);
    } else if (key == "players") {
      header.players = splitList(value);
    }
  }

  if (!kind) return {};
  header.kind = *kind;
  if (header.id.empty()) header.id = defaultId;
  return header;
}

String danmakufu::serializeCatalogRecord(const Str path, const Str entry, const ScriptHeader &header) {
  Vec<String> fields = {
    clean(path),
    clean(entry),
    std::to_string(static_cast<int>(header.kind)),
    clean(header.id),
    clean(header.title),
    clean(header.text),
    clean(header.image),
    clean(header.replayName),
    clean(header.background),
    clean(header.system),
  };

  String players;
  for (const String &player : header.players) {
    if (!players.empty()) players += ITEM_SEPARATOR;
    players += clean(player);
  }
  fields.push_back(MOVE(players));
  fields.emplace_back(header.hidden ? "1" : "0");

  String record;
  for (usize i = 0; i < fields.size(); ++i) {
    if (i > 0) record += FIELD_SEPARATOR;
    record += fields[i];
  }
  record += RECORD_SEPARATOR;
  return record;
}
