#include "Stg/StgSheet.hpp"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <initializer_list>
#include <limits>

#define TOML_EXCEPTIONS 0
#include <toml++/toml.h>

namespace danmakufu::stg {
namespace {

// Thrown and caught in this file only: danmakufu's Exception logs itself, and the caller reports a refused sheet once
struct SheetError {
  String message;
};

[[noreturn]] void fail(const toml::source_region &where, const String &message) {
  throw SheetError{std::format("line {}: {}", where.begin.line, message)};
}

[[noreturn]] void fail(const toml::node &node, const String &message) { fail(node.source(), message); }

template <class T>
struct Word {
  Str name;
  T value;
};

constexpr Word<BlendMode> BLENDS[] = {
    {"ALPHA", BlendMode::ALPHA},       {"ADD", BlendMode::ADD_RGB},       {"ADD_RGB", BlendMode::ADD_RGB},
    {"ADD_ARGB", BlendMode::ADD_ARGB}, {"MULTIPLY", BlendMode::MULTIPLY}, {"SUBTRACT", BlendMode::SUBTRACT},
    {"SHADOW", BlendMode::SHADOW},     {"ALPHA_INV", BlendMode::ALPHA_INV},
};

constexpr Word<StgItemKind::MoveType> MOVES[] = {
    {"TO_POSITION", StgItemKind::MoveType::ToPosition},
    {"DOWN", StgItemKind::MoveType::Down},
    {"TO_PLAYER", StgItemKind::MoveType::ToPlayer},
    {"NONE", StgItemKind::MoveType::None},
};

constexpr Word<bool> PLAYER_DOWN[] = {{"keep", false}, {"award", true}};

// ---- Values. `what` is the key, for the messages.

template <class T, size_t N>
T readWord(const toml::node &node, const Str what, const Word<T> (&words)[N]) {
  const auto text = node.value_exact<String>();
  String all;
  for (const auto &[name, value] : words) {
    if (text && *text == name) return value;
    all += std::format("{}\"{}\"", all.empty() ? "" : ", ", name);
  }
  fail(node, std::format("{} is one of {}", what, all));
}

int readInt(const toml::node &node, const Str what, const int least = std::numeric_limits<int>::min(),
            const int most = std::numeric_limits<int>::max()) {
  const auto value = node.value_exact<int64_t>();
  if (!value) fail(node, std::format("{} is a whole number", what));
  if (*value < least || *value > most) {
    if (most == std::numeric_limits<int>::max()) fail(node, std::format("{} is at least {}, not {}", what, least, *value));
    fail(node, std::format("{} is from {} to {}, not {}", what, least, most, *value));
  }
  return static_cast<int>(*value);
}

double readNumber(const toml::node &node, const Str what) {
  const auto value = node.is_number() ? node.value<double>() : Option<double>{};
  if (!value || !std::isfinite(*value)) fail(node, std::format("{} is a number", what));
  return *value;
}

bool readBool(const toml::node &node, const Str what) {
  const auto value = node.value_exact<bool>();
  if (!value) fail(node, std::format("{} is true or false", what));
  return *value;
}

const toml::array &readList(const toml::node &node, const Str what, const size_t count, const Str parts) {
  const auto *list = node.as_array();
  if (!list || list->size() != count) fail(node, std::format("{} is a list of {}: [{}]", what, count, parts));
  return *list;
}

irect readRect(const toml::node &node, const Str what) {
  const auto &list = readList(node, what, 4, "left, top, right, bottom");
  return irect::fromLTRB(readInt(list[0], what), readInt(list[1], what), readInt(list[2], what), readInt(list[3], what));
}

D3DCOLOR readColor(const toml::node &node, const Str what) {
  const auto &list = readList(node, what, 3, "red, green, blue");
  const auto channel = [&](const size_t at) { return static_cast<uint32_t>(readInt(list[at], what, 0, 255)); };
  return D3DCOLOR_ARGB(255, channel(0), channel(1), channel(2));
}

vec2 readPoint(const toml::node &node, const Str what, const Str parts = "x, y") {
  const auto &list = readList(node, what, 2, parts);
  return {static_cast<float>(readNumber(list[0], what)), static_cast<float>(readNumber(list[1], what))};
}

const toml::table &readTable(const toml::node &node, const Str what, const Str example) {
  const auto *table = node.as_table();
  if (!table) fail(node, std::format("{} is written {}", what, example));
  return *table;
}

void allowKeys(const toml::table &table, const Str where, const std::initializer_list<Str> known) {
  for (const auto &[key, node] : table) {
    if (std::ranges::find(known, key.str()) == known.end()) fail(key.source(), std::format("{} is not a key of {}", key.str(), where));
  }
}

const toml::node &need(const toml::table &table, const Str key, const Str where) {
  const auto *node = table.get(key);
  if (!node) fail(table, std::format("{} needs {}", where, key));
  return *node;
}

// ---- What shots and items share

// `rect` or `frames`
void readPictures(const toml::table &block, const Str where, Vec<SheetFrame> &frames, bool &animated) {
  const auto *rect = block.get("rect");
  const auto *list = block.get("frames");
  if (!rect == !list) fail(block, std::format("{} needs either rect or frames{}", where, rect ? ", not both" : ""));
  if (rect) {
    frames.push_back({1, readRect(*rect, "rect")});
    return;
  }

  animated = true;
  const auto *entries = list->as_array();
  if (!entries || entries->empty()) fail(*list, "frames is a list of { time = 4, rect = [left, top, right, bottom] }");
  for (const auto &entry : *entries) {
    const auto &frame = readTable(entry, "a frame", "{ time = 4, rect = [left, top, right, bottom] }");
    allowKeys(frame, "a frame", {"time", "rect"});
    frames.push_back({readInt(need(frame, "time", "a frame"), "time", 1), readRect(need(frame, "rect", "a frame"), "rect")});
  }
}

// The id of [shot.<key>]: the key itself if it is a whole number, else the block's `id`
int readId(const toml::key &key, const toml::table &block, const Str where) {
  const Str name = key.str();
  int number = 0;
  const auto [end, result] = std::from_chars(name.data(), name.data() + name.size(), number);
  const bool numeric = !name.empty() && end == name.data() + name.size() && result == std::errc{};

  const auto *id = block.get("id");
  if (numeric && id) fail(*id, std::format("{} has its id in its name already", where));
  if (numeric) return number;
  if (!id) fail(key.source(), std::format("{} needs an id", where));
  return readInt(*id, "id");
}

// Hands each block of [kind.<name>] to `read`, which returns the block's id
template <class Read>
void readBlocks(const toml::table &root, const Str kind, const Str other, Read &&read) {
  if (const auto *wrong = root.get(other)) fail(*wrong, std::format("this is a sheet of {}s, not of {}s", other, kind));

  const auto *node = root.get(kind);
  if (!node) throw SheetError{std::format("the sheet has no [{}.<name>]", kind)};
  const auto *blocks = node->as_table();
  if (!blocks) fail(*node, std::format("write each {} as [{}.<name>]", kind, kind));

  BTreeMap<int, toml::source_region> given; // where each id is given (the blocks come by name, not as written)
  for (const auto &[key, value] : *blocks) {
    const String where = std::format("{}.{}", kind, key.str());
    const auto *block = value.as_table();
    if (!block) fail(key.source(), std::format("write each {} as [{}.<name>]", kind, kind));
    const int id = readId(key, *block, where);
    if (const auto [seen, isNew] = given.emplace(id, key.source()); !isNew) {
      const bool isLater = key.source().begin.line >= seen->second.begin.line;
      const auto &first = isLater ? seen->second : key.source();
      const auto &second = isLater ? key.source() : seen->second;
      fail(second, std::format("the id {} is given twice, at lines {} and {}", id, first.begin.line, second.begin.line));
    }
    read(*block, id, where);
  }
}

String readImage(const toml::table &root) {
  const auto *node = root.get("image");
  if (!node) throw SheetError{"the sheet names no picture: image = \"./file.png\""};
  const auto image = node->value_exact<String>();
  if (!image || image->empty()) fail(*node, "image is the path of a picture, in quotes");
  return *image;
}

template <class Sheet, class Read>
bool parseSheet(const Str text, Sheet &out, String *error, Read &&read) {
  try {
    if (text.starts_with("\xFF\xFE") || text.starts_with("\xFE\xFF")) throw SheetError{"the file is UTF-16: save it as UTF-8"};
    const toml::parse_result result = toml::parse(text);
    if (!result) fail(result.error().source(), String(result.error().description()));
    Sheet sheet;
    read(result.table(), sheet);
    out = std::move(sheet);
    return true;
  } catch (const SheetError &e) {
    if (error) *error = e.message;
    return false;
  }
}

// ---- Shots

// { circle = 3, at = [0, 4] }, { capsule = 3, from = [0, 0], to = [0, 18] } or { rect = [6, 12], at = [0, 4], angle = 45, corner = 2 }
void readHitAreas(const toml::node &node, ShotSheet::Shot &shot) {
  const auto *list = node.as_array();
  if (!list || list->empty()) fail(node, "collision is a list of hit areas, such as [ { circle = 3 } ]");

  for (const auto &entry : *list) {
    const auto &area = readTable(entry, "a hit area", "{ circle = 3 }, { capsule = ... } or { rect = ... }");
    const auto number = [&](const Str key) {
      const auto *value = area.get(key);
      return value ? static_cast<float>(readNumber(*value, key)) : 0.f;
    };
    const auto at = [&] {
      const auto *value = area.get("at");
      return value ? readPoint(*value, "at") : vec2{0.f, 0.f};
    };

    if (area.contains("circle")) {
      allowKeys(area, "a circle", {"circle", "at"});
      const vec2 center = at();
      shot.circles.emplace_back(center.x, center.y, number("circle"));
    } else if (area.contains("capsule")) {
      allowKeys(area, "a capsule", {"capsule", "from", "to"});
      const vec2 from = readPoint(need(area, "from", "a capsule"), "from");
      const vec2 to = readPoint(need(area, "to", "a capsule"), "to");
      shot.boxes.push_back(geometry::RoundedBox::Capsule(from.x, from.y, to.x, to.y, number("capsule")));
    } else if (const auto *rect = area.get("rect")) {
      allowKeys(area, "a hit rectangle", {"rect", "at", "angle", "corner"});
      const vec2 size = readPoint(*rect, "rect", "width, height");
      const vec2 center = at();
      shot.boxes.push_back(geometry::RoundedBox::Rect(center.x, center.y, size.x, size.y,
                                              static_cast<float>(Math::DegreeToRadian(number("angle"))), number("corner")));
    } else {
      fail(area, "a hit area has one of circle, capsule and rect");
    }
  }
}

void readSpin(const toml::node &node, ShotSheet::Shot &shot) {
  if (const auto *range = node.as_table()) {
    allowKeys(*range, "angular_velocity", {"min", "max"});
    shot.angularVelocityMin = Math::DegreeToRadian(readNumber(need(*range, "min", "angular_velocity"), "min"));
    shot.angularVelocityMax = Math::DegreeToRadian(readNumber(need(*range, "max", "angular_velocity"), "max"));
    return;
  }
  if (!node.is_number()) fail(node, "angular_velocity is a number, or { min = -3, max = 3 }");
  shot.angularVelocityMin = shot.angularVelocityMax = Math::DegreeToRadian(readNumber(node, "angular_velocity"));
}

// -1 is a delay with no graphic of its own
void readDelay(const toml::table &delay, Option<int> &id, Option<D3DCOLOR> &color) {
  if (const auto *node = delay.get("id")) id = readInt(*node, "id", -1);
  if (const auto *node = delay.get("color")) color = readColor(*node, "color");
}

ShotSheet::Shot readShot(const toml::table &block, const int id, const Str where) {
  allowKeys(block, "a shot",
            {"id", "rect", "frames", "render", "alpha", "delay", "angular_velocity", "fixed_angle", "collision"});
  if (id < 0) fail(block, std::format("{} has the id {}: a shot's is 0 or more", where, id));

  ShotSheet::Shot shot;
  shot.id = id;
  readPictures(block, where, shot.frames, shot.animated);
  if (const auto *node = block.get("render")) shot.render = readWord(*node, "render", BLENDS);
  if (const auto *node = block.get("alpha")) shot.alpha = readInt(*node, "alpha", 0, 255);
  if (const auto *node = block.get("delay")) {
    const auto &delay = readTable(*node, "delay", "{ id = 1, color = [red, green, blue], render = \"ADD\" }");
    allowKeys(delay, "a shot's delay", {"id", "color", "render"});
    readDelay(delay, shot.delayId, shot.delayColor);
    if (const auto *render = delay.get("render")) shot.delayRender = readWord(*render, "render", BLENDS);
  }
  if (const auto *node = block.get("angular_velocity")) readSpin(*node, shot);
  if (const auto *node = block.get("fixed_angle")) shot.fixedAngle = readBool(*node, "fixed_angle");

  if (const auto *node = block.get("collision")) {
    readHitAreas(*node, shot);
  } else {
    // no hit area given: a circle made from the picture's size
    const irect &rect = shot.frames[0].rect;
    const float radius = static_cast<float>(std::min(std::abs(rect.width()), std::abs(rect.height()))) / 3.0f - 3.0f;
    shot.circles.emplace_back(0.f, 0.f, radius);
  }
  return shot;
}

// ---- Items

ItemSheet::Item readItem(const toml::table &block, const int id, const Str where) {
  allowKeys(block, "an item",
            {"id", "rect", "frames", "render", "alpha", "scale", "out", "out_color", "out_y", "out_from", "start_move", "add_score",
             "score_text", "get_event", "on_player_down", "bonus_score"});
  if (id < 0 && !isBuiltInItem(id)) {
    fail(block, std::format("{} has the id {}: an item's is 0 or more, or that of a built-in item", where, id));
  }

  ItemSheet::Item item;
  item.id = id;
  StgItemKind &kind = item.kind;
  readPictures(block, where, item.frames, item.animated);
  if (const auto *node = block.get("render")) item.render = readWord(*node, "render", BLENDS);
  if (const auto *node = block.get("alpha")) item.alpha = readInt(*node, "alpha", 0, 255);
  if (const auto *node = block.get("scale")) kind.scale = static_cast<float>(readNumber(*node, "scale"));
  if (const auto *node = block.get("out")) item.out = readRect(*node, "out");
  if (const auto *node = block.get("out_color")) kind.outColor = readColor(*node, "out_color");
  if (const auto *node = block.get("out_y")) kind.outY = static_cast<float>(readNumber(*node, "out_y"));
  if (const auto *node = block.get("out_from")) kind.outFrom = static_cast<float>(readNumber(*node, "out_from"));
  if (const auto *node = block.get("start_move")) kind.startMove = readWord(*node, "start_move", MOVES);
  if (const auto *node = block.get("add_score")) kind.addScore = readBool(*node, "add_score");
  if (const auto *node = block.get("score_text")) kind.scoreText = readBool(*node, "score_text");
  if (const auto *node = block.get("get_event")) kind.getEvent = readBool(*node, "get_event");
  if (const auto *node = block.get("on_player_down")) kind.awardOnPlayerDown = readWord(*node, "on_player_down", PLAYER_DOWN);
  if (const auto *node = block.get("bonus_score")) {
    const auto &bonus = readTable(*node, "bonus_score", "{ base = 300, per_graze = 0.25 }");
    allowKeys(bonus, "bonus_score", {"base", "per_graze"});
    if (const auto *value = bonus.get("base")) kind.bonusBase = readNumber(*value, "base");
    if (const auto *value = bonus.get("per_graze")) kind.bonusPerGraze = readNumber(*value, "per_graze");
  }
  return item;
}

} // namespace

bool ShotSheet::parse(const Str text, ShotSheet &out, String *error) {
  return parseSheet(text, out, error, [](const toml::table &root, ShotSheet &sheet) {
    readBlocks(root, "shot", "item",
               [&](const toml::table &block, const int id, const Str where) { sheet.shots.push_back(readShot(block, id, where)); });
    std::ranges::sort(sheet.shots, {}, &Shot::id);

    allowKeys(root, "a shot sheet", {"image", "delay", "shot"});
    sheet.image = readImage(root);
    if (const auto *node = root.get("delay")) {
      const auto &delay = readTable(*node, "delay", "{ id = 1, color = [red, green, blue] }");
      allowKeys(delay, "the sheet's delay", {"id", "color"});
      readDelay(delay, sheet.delayId, sheet.delayColor);
    }
  });
}

bool ItemSheet::parse(const Str text, ItemSheet &out, String *error) {
  return parseSheet(text, out, error, [](const toml::table &root, ItemSheet &sheet) {
    readBlocks(root, "item", "shot",
               [&](const toml::table &block, const int id, const Str where) { sheet.items.push_back(readItem(block, id, where)); });
    std::ranges::sort(sheet.items, {}, &Item::id);

    allowKeys(root, "an item sheet", {"image", "item"});
    sheet.image = readImage(root);
  });
}

} // namespace danmakufu::stg
