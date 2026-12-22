#include <doctest/doctest.h>

#include "ScriptCore/ScriptHeader.hpp"

using namespace danmakufu;

TEST_CASE("script header: the block at the top declares the script") {
  const Option<ScriptHeader> header = parseScriptHeader(
    "--@kind stage\n"
    "--@id rumia_ex\n"
    "--@title EX Rumia, the stage\n"
    "--@text A longer description [r] with markup\n"
    "--@image ./Title.png\n"
    "--@replayName RumiaEx\n"
    "--@background script/bg.lua\n"
    "--@system script/system.lua\n"
    "--@stage true\n"
    "--@customHud true\n"
    "--@hidden true\n"
    "--@players ReimuA, ReimuB ,Marisa\n"
    "\n"
    "local x = 1\n",
    "fallback"
  );

  REQUIRE(header.has_value());
  CHECK(header->kind == ScriptHeaderKind::Stage);
  CHECK(header->id == "rumia_ex");
  CHECK(header->title == "EX Rumia, the stage");
  CHECK(header->text == "A longer description [r] with markup");
  CHECK(header->image == "./Title.png");
  CHECK(header->replayName == "RumiaEx");
  CHECK(header->background == "script/bg.lua");
  CHECK(header->system == "script/system.lua");
  CHECK(header->stage);
  CHECK(header->customHud);
  CHECK(header->hidden);
  CHECK(header->players == Vec<String>{"ReimuA", "ReimuB", "Marisa"});
}

TEST_CASE("script header: defaults match the managed attribute") {
  const Option<ScriptHeader> header = parseScriptHeader("--@kind single\n--@title T\n", "my_script");

  REQUIRE(header.has_value());
  CHECK(header->kind == ScriptHeaderKind::Single);
  CHECK(header->id == "my_script"); // the file's name when none is given
  CHECK(header->stage);
  CHECK_FALSE(header->customHud);
  CHECK_FALSE(header->hidden);
  CHECK(header->text.empty());
  CHECK(header->players.empty());
}

TEST_CASE("script header: every kind, in any case") {
  const std::pair<const char *, ScriptHeaderKind> kinds[] = {
    {"single", ScriptHeaderKind::Single}, {"Plural", ScriptHeaderKind::Plural}, {"STAGE", ScriptHeaderKind::Stage},
    {"package", ScriptHeaderKind::Package}, {"player", ScriptHeaderKind::Player},
  };
  for (const auto &[name, kind] : kinds) {
    CAPTURE(name);
    const Option<ScriptHeader> header = parseScriptHeader(String{"--@kind "} + name + "\n", "x");
    REQUIRE(header.has_value());
    CHECK(header->kind == kind);
  }
}

TEST_CASE("script header: a file without a (valid) kind is a library, not a script") {
  CHECK_FALSE(parseScriptHeader("--@title Only a title\n", "x").has_value());
  CHECK_FALSE(parseScriptHeader("--@kind bogus\n--@title T\n", "x").has_value());
  CHECK_FALSE(parseScriptHeader("local x = 1\n", "x").has_value());
  CHECK_FALSE(parseScriptHeader("", "x").has_value());
}

TEST_CASE("script header: comments and blank lines may be mixed in, the code ends the block") {
  const Option<ScriptHeader> header = parseScriptHeader(
    "-- Boss script\n"
    "\n"
    "--@kind plural\n"
    "   --@title   Indented and padded   \n"
    "--[[ a comment ]]\n"
    "local x = 1\n"
    "--@id too_late\n",
    "fallback"
  );

  REQUIRE(header.has_value());
  CHECK(header->kind == ScriptHeaderKind::Plural);
  CHECK(header->title == "Indented and padded");
  CHECK(header->id == "fallback"); // the directive after the code is not part of the header
}

TEST_CASE("script header: line endings and a byte-order mark are tolerated") {
  const Option<ScriptHeader> header = parseScriptHeader("\xEF\xBB\xBF--@kind stage\r\n--@title Windows\r\n", "x");

  REQUIRE(header.has_value());
  CHECK(header->kind == ScriptHeaderKind::Stage);
  CHECK(header->title == "Windows");
}

TEST_CASE("script header: unknown keys and malformed booleans are ignored") {
  const Option<ScriptHeader> header = parseScriptHeader(
    "--@kind stage\n--@future thing\n--@stage maybe\n--@customHud\n--@title T\n", "x"
  );

  REQUIRE(header.has_value());
  CHECK(header->stage); // "maybe" keeps the default
  CHECK_FALSE(header->customHud);
  CHECK(header->title == "T");
}

TEST_CASE("script header: UTF-8 text passes through untouched") {
  const Option<ScriptHeader> header = parseScriptHeader("--@kind package\n--@title \xE3\x83\x91\xE3\x83\x83\n", "x");

  REQUIRE(header.has_value());
  CHECK(header->title == "\xE3\x83\x91\xE3\x83\x83");
}

TEST_CASE("script header: the catalog record has the fields the script list reads, in order") {
  ScriptHeader header;
  header.kind = ScriptHeaderKind::Package;
  header.id = "pkg";
  header.title = "Title";
  header.text = "Text";
  header.image = "./a.png";
  header.replayName = "Rep";
  header.background = "bg";
  header.system = "sys";
  header.players = {"p1", "p2"};

  CHECK(
    serializeCatalogRecord("E:/game/script/pkg.lua", "", header) ==
    String("E:/game/script/pkg.lua\x1f"
           "\x1f"
           "3\x1f"
           "pkg\x1f"
           "Title\x1f"
           "Text\x1f"
           "./a.png\x1f"
           "Rep\x1f"
           "bg\x1f"
           "sys\x1f"
           "p1\x1d"
           "p2\x1f" "0\x1e")
  );
}

TEST_CASE("script header: separator characters in a value cannot break the record") {
  ScriptHeader header;
  header.title = String("a\x1f") + "b\x1e" + "c\x1d" + "d";

  const String record = serializeCatalogRecord("p", "e", header);
  CHECK(record.find("abcd") != String::npos);
  CHECK(ranges::count(record, '\x1e') == 1);
  CHECK(ranges::count(record, '\x1f') == 11); // twelve fields
}
