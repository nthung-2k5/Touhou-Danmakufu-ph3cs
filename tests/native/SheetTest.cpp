#include <doctest/doctest.h>

#include "Stage/SheetReader.hpp"
#include "TestSupport.hpp"

#include <numbers>

using namespace danmakufu;
using namespace danmakufu::stage;

// Shot and item sheets (Stage/SheetReader.hpp). That a stage draws and hits by them is checked through the executor
// (tests/stages/collision/ShapeCheck.lua, tests/stages/scene/ItemCheck.lua).

namespace {
constexpr double DEGREE = std::numbers::pi / 180.0;

void checkRect(const irect &rect, const int left, const int top, const int right, const int bottom) {
  CHECK(rect.left() == left);
  CHECK(rect.top() == top);
  CHECK(rect.right() == right);
  CHECK(rect.bottom() == bottom);
}

template <class Sheet>
void refuse(const String &text, const String &expected) {
  Sheet sheet;
  sheet.image = "untouched";
  String error;
  CHECK_FALSE(Sheet::parse(text, sheet, &error));
  CHECK_MESSAGE(error.find(expected) != String::npos, error);
  CHECK(sheet.image == "untouched");
}

// A shot with one more key, at line 5
void refuseShot(const String &key, const String &expected) {
  refuse<ShotSheet>("image = \"./a.png\"\n[shot.A]\nid = 1\nrect = [0, 0, 8, 8]\n" + key + "\n", expected);
}

void refuseItem(const String &key, const String &expected) {
  refuse<ItemSheet>("image = \"./a.png\"\n[item.A]\nid = 1\nrect = [0, 0, 8, 8]\n" + key + "\n", expected);
}
} // namespace

TEST_CASE("a shot sheet is read") {
  const String text = R"(# every key
image = "./shots.png"
delay = { id = 7, color = [255, 128, 0] }

[shot.Needle]
id = 3
rect = [1, 2, 33, 50]
render = "ADD"
alpha = 64
delay = { id = -1, color = [1, 2, 3], render = "MULTIPLY" }
angular_velocity = { min = -3, max = 1.5 }
fixed_angle = true
collision = [
  { circle = 4 },
  { circle = 2.5, at = [1, -2] },
  { capsule = 3, from = [0, 0], to = [0, 18] },
  { rect = [24, 8], at = [10, 5], angle = 90, corner = 2 },
]

[shot.2]
frames = [
  { time = 4, rect = [16, 0, 32, 16] },
  { time = 6, rect = [32, 0, 48, 16] },
]
angular_velocity = 90
)";
  ShotSheet sheet;
  String error;
  REQUIRE_MESSAGE(ShotSheet::parse(text, sheet, &error), error);
  CHECK(sheet.image == "./shots.png");
  CHECK(sheet.delayId == 7);
  CHECK(sheet.delayColor == D3DCOLOR_ARGB(255, 255, 128, 0));
  REQUIRE(sheet.shots.size() == 2);

  const auto &animated = sheet.shots[0]; // by id, not as written
  CHECK(animated.id == 2);
  CHECK(animated.animated);
  REQUIRE(animated.frames.size() == 2);
  CHECK(animated.frames[1].time == 6);
  checkRect(animated.frames[1].rect, 32, 0, 48, 16);
  CHECK(animated.render == BlendMode::ALPHA);
  CHECK(animated.alpha == 255);
  CHECK_FALSE(animated.delayId);
  CHECK_FALSE(animated.delayColor);
  CHECK_FALSE(animated.delayRender);
  CHECK_FALSE(animated.fixedAngle);
  CHECK(animated.angularVelocityMin == doctest::Approx(90 * DEGREE));
  CHECK(animated.angularVelocityMax == animated.angularVelocityMin);

  const auto &needle = sheet.shots[1];
  CHECK(needle.id == 3);
  CHECK_FALSE(needle.animated);
  REQUIRE(needle.frames.size() == 1);
  checkRect(needle.frames[0].rect, 1, 2, 33, 50);
  CHECK(needle.render == BlendMode::ADD_RGB);
  CHECK(needle.alpha == 64);
  CHECK(needle.delayId == -1);
  CHECK(needle.delayColor == D3DCOLOR_ARGB(255, 1, 2, 3));
  CHECK(needle.delayRender == BlendMode::MULTIPLY);
  CHECK(needle.fixedAngle);
  CHECK(needle.angularVelocityMin == doctest::Approx(-3 * DEGREE));
  CHECK(needle.angularVelocityMax == doctest::Approx(1.5 * DEGREE));
  REQUIRE(needle.circles.size() == 2);
  CHECK(needle.circles[0].GetR() == 4);
  CHECK(needle.circles[0].GetX() == 0);
  CHECK(needle.circles[1].GetR() == 2.5f);
  CHECK(needle.circles[1].GetX() == 1);
  CHECK(needle.circles[1].GetY() == -2);
  REQUIRE(needle.boxes.size() == 2);
  CHECK(needle.boxes[0].GetRadius() == 3);
  CHECK(needle.boxes[0].GetCenter().y == 9);
  CHECK(needle.boxes[1].GetRadius() == 2);
  CHECK(needle.boxes[1].GetCenter().x == 10);
  CHECK(needle.boxes[1].GetHalf().x == 10);
  CHECK(needle.boxes[1].GetAxis().y == doctest::Approx(1));
}

TEST_CASE("a shot without a hit area gets a circle made from its first picture") {
  ShotSheet sheet;
  REQUIRE(ShotSheet::parse("image = \"a.png\"\n[shot.1]\nrect = [0, 0, 32, 48]\n"
                           "[shot.2]\nframes = [ { time = 1, rect = [60, 0, 0, 90] }, { time = 1, rect = [0, 0, 6, 6] } ]\n",
                           sheet, nullptr));
  REQUIRE(sheet.shots[0].circles.size() == 1);
  CHECK(sheet.shots[0].circles[0].GetR() == 32 / 3.0f - 3.0f);
  CHECK(sheet.shots[1].circles[0].GetR() == 17); // turned round: its size counts
}

TEST_CASE("an item sheet is read") {
  const String text = R"(image = "./../items.png"
[item.OneUp]
id = -65536
rect = [0, 0, 8, 8]

[item.Big]
id = 5
rect = [0, 0, 16, 16]
render = "ADD_ARGB"
alpha = 100
scale = 0.75
out = [113, 1, 126, 10]
out_color = [236, 0, 235]
out_y = 6
out_from = 0
start_move = "TO_PLAYER"
add_score = false
score_text = false
get_event = false
on_player_down = "award"
bonus_score = { base = 300, per_graze = 0.25 }
)";
  ItemSheet sheet;
  String error;
  REQUIRE_MESSAGE(ItemSheet::parse(text, sheet, &error), error);
  CHECK(sheet.image == "./../items.png");
  REQUIRE(sheet.items.size() == 2);

  const auto &plain = sheet.items[0];
  CHECK(plain.id == static_cast<int>(stage::ItemType::OneUp));
  CHECK_FALSE(plain.out);
  CHECK(plain.kind.scale == 1);
  CHECK(plain.kind.outColor == 0xffffffff);
  CHECK_FALSE(plain.kind.outY);
  CHECK_FALSE(plain.kind.outFrom);
  CHECK(plain.kind.startMove == stage::ItemKind::MoveType::ToPosition);
  CHECK(plain.kind.addScore);
  CHECK(plain.kind.scoreText);
  CHECK(plain.kind.getEvent);
  CHECK_FALSE(plain.kind.awardOnPlayerDown);

  const auto &big = sheet.items[1];
  CHECK(big.id == 5);
  checkRect(big.frames.at(0).rect, 0, 0, 16, 16);
  CHECK(big.render == BlendMode::ADD_ARGB);
  CHECK(big.alpha == 100);
  CHECK(big.kind.scale == 0.75f);
  REQUIRE(big.out);
  checkRect(*big.out, 113, 1, 126, 10);
  CHECK(big.kind.outColor == D3DCOLOR_ARGB(255, 236, 0, 235));
  CHECK(big.kind.outY == 6.f);
  CHECK(big.kind.outFrom == 0.f);
  CHECK(big.kind.startMove == stage::ItemKind::MoveType::ToPlayer);
  CHECK_FALSE(big.kind.addScore);
  CHECK_FALSE(big.kind.scoreText);
  CHECK_FALSE(big.kind.getEvent);
  CHECK(big.kind.awardOnPlayerDown);
  CHECK(big.kind.bonusBase == 300);
  CHECK(big.kind.bonusPerGraze == 0.25);
}

// tests/sheets: the same files go through the reader of the C# build (Danmakufu.Analyzers.Tests), so the two agree
namespace {
bool parseAny(const String &text, String &error) {
  if (text.find("[item.") == String::npos) {
    ShotSheet sheet;
    return ShotSheet::parse(text, sheet, &error);
  }
  ItemSheet sheet;
  return ItemSheet::parse(text, sheet, &error);
}

template <class Check>
int forEachSheet(const path_t &folder, Check &&check) {
  int count = 0;
  for (const auto &entry : fs::recursive_directory_iterator(folder)) {
    if (entry.path().extension() != ".toml") continue;
    const Vec<byte> data = readFile(entry.path());
    const String name = entry.path().filename().string();
    INFO(name);
    check(String(reinterpret_cast<const char *>(data.data()), data.size()));
    ++count;
  }
  return count;
}
} // namespace

TEST_CASE("the sample sheets and those of the game folder are read") {
  for (const path_t folder : {path_t(DNH_TEST_SHEETS_DIR) / "valid", path_t(DNH_TEST_GAME_DIR)}) {
    const int count = forEachSheet(folder, [](const String &text) {
      String error;
      CHECK_MESSAGE(parseAny(text, error), error);
    });
    CHECK(count >= 2);
  }
}

TEST_CASE("the sample sheets with a mistake are refused at its line") {
  const int count = forEachSheet(path_t(DNH_TEST_SHEETS_DIR) / "refused", [](const String &text) {
    const size_t end = text.find_first_of("\r\n");
    const String expected = text.substr(2, end - 2) + ": "; // the first line of each is `# line 6`
    String error;
    CHECK_FALSE(parseAny(text, error));
    CHECK_MESSAGE(error.starts_with(expected), error);
  });
  CHECK(count > 0);
}

TEST_CASE("a sheet with a mistake is refused as a whole, with the line") {
  SUBCASE("the file") {
    refuse<ShotSheet>("image = \"./a.png\"\n[shot.1]\nrect = [0, 0\n", "line ");
    refuse<ShotSheet>("[shot.1]\nrect = [0, 0, 1, 1]\n", "names no picture");
    refuse<ShotSheet>("image = 3\n[shot.1]\nrect = [0, 0, 1, 1]\n", "line 1: image is the path");
    refuse<ShotSheet>("image = \"./a.png\"\n", "no [shot.<name>]");
    refuse<ShotSheet>("image = \"./a.png\"\ndelay_id = 1\n[shot.1]\nrect = [0, 0, 1, 1]\n", "line 2: delay_id is not a key of a shot sheet");
    refuse<ShotSheet>("image = \"./a.png\"\ndelay = { render = \"ADD\" }\n[shot.1]\nrect = [0, 0, 1, 1]\n", "line 2: render is not a key");
    refuse<ShotSheet>("image = \"./a.png\"\n[item.1]\nrect = [0, 0, 1, 1]\n", "a sheet of items, not of shots");
    refuse<ItemSheet>("image = \"./a.png\"\n[shot.1]\nrect = [0, 0, 1, 1]\n", "a sheet of shots, not of items");
    refuse<ShotSheet>("image = \"./a.png\"\n[[shot]]\nid = 1\n", "write each shot as [shot.<name>]");
    refuse<ShotSheet>(String("\xFF\xFE#\0", 4), "save it as UTF-8");
  }
  SUBCASE("ids") {
    refuse<ShotSheet>("image = \"./a.png\"\n[shot.A]\nrect = [0, 0, 1, 1]\n", "line 2: shot.A needs an id");
    refuse<ShotSheet>("image = \"./a.png\"\n[shot.4]\nid = 4\nrect = [0, 0, 1, 1]\n", "line 3: shot.4 has its id in its name");
    refuse<ShotSheet>("image = \"./a.png\"\n[shot.B]\nid = 4\nrect = [0, 0, 1, 1]\n[shot.4]\nrect = [0, 0, 1, 1]\n",
                      "line 5: the id 4 is given twice, at lines 2 and 5");
    refuse<ShotSheet>("image = \"./a.png\"\n[shot.-1]\nrect = [0, 0, 1, 1]\n", "a shot's is 0 or more");
    refuse<ItemSheet>("image = \"./a.png\"\n[item.-65528]\nrect = [0, 0, 1, 1]\n", "that of a built-in item");
    refuse<ShotSheet>("image = \"./a.png\"\n[shot.A]\nid = \"1\"\nrect = [0, 0, 1, 1]\n", "line 3: id is a whole number");
  }
  SUBCASE("pictures") {
    refuse<ShotSheet>("image = \"./a.png\"\n[shot.1]\n", "needs either rect or frames");
    refuseShot("frames = [ { time = 1, rect = [0, 0, 1, 1] } ]", "not both");
    refuse<ShotSheet>("image = \"./a.png\"\n[shot.1]\nrect = [0, 0, 1]\n", "line 3: rect is a list of 4");
    refuse<ShotSheet>("image = \"./a.png\"\n[shot.1]\nrect = [0, 0, 1, 1.5]\n", "line 3: rect is a whole number");
    refuse<ShotSheet>("image = \"./a.png\"\n[shot.1]\nframes = []\n", "frames is a list of");
    refuse<ShotSheet>("image = \"./a.png\"\n[shot.1]\nframes = [ { time = 0, rect = [0, 0, 1, 1] } ]\n", "time is at least 1, not 0");
    refuse<ShotSheet>("image = \"./a.png\"\n[shot.1]\nframes = [ { rect = [0, 0, 1, 1] } ]\n", "a frame needs time");
  }
  SUBCASE("the keys of a shot") {
    refuseShot("colision = [ { circle = 3 } ]", "line 5: colision is not a key of a shot");
    refuseShot("render = \"add\"", "line 5: render is one of \"ALPHA\", \"ADD\"");
    refuseShot("render = 1", "render is one of");
    refuseShot("alpha = 256", "alpha is from 0 to 255, not 256");
    refuseShot("delay = 3", "delay is written");
    refuseShot("delay = { color = [1, 2, 300] }", "color is from 0 to 255");
    refuseShot("angular_velocity = \"3\"", "angular_velocity is a number, or");
    refuseShot("angular_velocity = inf", "angular_velocity is a number");
    refuseShot("angular_velocity = { min = 1 }", "angular_velocity needs max");
    refuseShot("fixed_angle = 1", "fixed_angle is true or false");
    refuseShot("collision = 3", "collision is a list of hit areas");
    refuseShot("collision = []", "collision is a list of hit areas");
    refuseShot("collision = [ { at = [0, 0] } ]", "one of circle, capsule and rect");
    refuseShot("collision = [ { circle = 3, angle = 4 } ]", "angle is not a key of a circle");
    refuseShot("collision = [ { capsule = 3, from = [0, 0] } ]", "a capsule needs to");
    refuseShot("collision = [ { rect = [3] } ]", "rect is a list of 2: [width, height]");
    refuseShot("scale = 2", "scale is not a key of a shot");
  }
  SUBCASE("the keys of an item") {
    refuseItem("collision = [ { circle = 3 } ]", "line 5: collision is not a key of an item");
    refuseItem("start_move = \"SIDEWAYS\"", "line 5: start_move is one of");
    refuseItem("on_player_down = true", "on_player_down is one of \"keep\", \"award\"");
    refuseItem("bonus_score = 300", "bonus_score is written");
    refuseItem("add_score = \"no\"", "add_score is true or false");
  }
}
