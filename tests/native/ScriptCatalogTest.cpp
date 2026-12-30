// What the script-select screen lists (scene/ScriptListing.cpp), from real script files read by the Luau catalog.
#include <doctest/doctest.h>

#include "danmakufu/scene/ScriptCatalog.hpp"
#include "danmakufu/script_core/ScriptHeader.hpp"
#include "danmakufu/luau/LuauCatalog.hpp"
#include "TestSupport.hpp"

using namespace danmakufu;

namespace {
struct Game {
  TempDir dir;

  void put(const String &name, const String &text) const {
    fs::create_directories((dir / name).parent_path());
    writeFile(dir / name, Vec<byte>(text.begin(), text.end()));
  }

  // The rows as "folder/" and script titles, sorted
  [[nodiscard]] Vec<String> list(const ScriptFilter filter, const String &sub = "", const bool includeHidden = false) const {
    const path_t root = dir.path() / "script" / sub; // (ends with a separator, as the engine's do)
    Vec<String> rows;
    for (const ScriptEntry &e : listScripts(enumerateLuauScripts(root, true), filter, root, "script/" + sub, includeHidden)) {
      rows.push_back(e.kind == ScriptKind::Directory ? e.folder : e.title);
    }
    ranges::sort(rows);
    return rows;
  }
};
} // namespace

TEST_CASE("script catalog: a folder is listed only when it leads to a script") {
  const Game game;
  game.put("script/top.lua", "--@kind single\n--@title Top\n");
  game.put("script/direct/a.lua", "--@kind stage\n--@title A\n");
  game.put("script/deep/er/still/b.lua", "--@kind stage\n--@title B\n");
  game.put("script/library/lib.lua", "return {}\n");
  game.put("script/untitled/u.lua", "--@kind single\n");
  game.put("script/player/p.lua", "--@kind player\n--@title P\n");
  game.put("script/secret/s.lua", "--@kind stage\n--@title S\n--@hidden true\n");
  game.put("script/art/x.png", "x");
  fs::create_directories(game.dir / "script/empty/nested");

  CHECK(game.list(ScriptFilter::Directory) == Vec<String>{"Top", "script/deep/", "script/direct/"});

  // the same one level down, where the way to the script goes on
  CHECK(game.list(ScriptFilter::Directory, "deep/") == Vec<String>{"script/deep/er/"});
  CHECK(game.list(ScriptFilter::Directory, "direct/") == Vec<String>{"A"});
  CHECK(game.list(ScriptFilter::Directory, "empty/").empty());
}

TEST_CASE("script catalog: a hidden script is listed only when asked for") {
  const Game game;
  game.put("script/game/Package.lua", "--@kind package\n--@title Game\n--@stage false\n");
  game.put("script/game/Stage1.lua", "--@kind stage\n--@title Stage 1\n--@hidden true\n");
  game.put("script/game/Hero.lua", "--@kind player\n--@title Hero\n--@hidden true\n");

  CHECK(game.list(ScriptFilter::All) == Vec<String>{"Game"});
  CHECK(game.list(ScriptFilter::Directory, "game/") == Vec<String>{"Game"});
  CHECK(game.list(ScriptFilter::Stage).empty());
  CHECK(game.list(ScriptFilter::Player).empty());

  // the player select looks through all of them, for a stage that names its player
  CHECK(game.list(ScriptFilter::Player, "", true) == Vec<String>{"Hero"});
}

TEST_CASE("script catalog: a path with a doubled separator is still in its folder") {
  // the C# scan appends to the folder it is given, whose name ends with a separator already
  const ScriptHeader header{.kind = ScriptHeaderKind::Stage, .title = "C#"};
  const path_t root{"C:/game/script/"};
  const String table = serializeCatalogRecord("C:/game/script//cs/a.dll", "N.A", header) +
                       serializeCatalogRecord("C:/game/script//b.dll", "N.B", header);

  const Vec<ScriptEntry> rows = listScripts(table, ScriptFilter::Directory, root, "script/", false);
  REQUIRE(rows.size() == 2);
  CHECK(rows[0].entry == "N.B");
  CHECK(rows[1].folder == "script/cs/");
}
