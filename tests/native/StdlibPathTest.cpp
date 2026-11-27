// @std/path: pure Luau, so it runs on the real runtime. The expected strings are worked out by hand from the rules in the module's
// comments (the Python os.path ones where it says so), not read back from the code.
#include <doctest/doctest.h>

#include "ScriptLuau/LuauRuntime.hpp"
#include "TestSupport.hpp"

using namespace danmakufu;

namespace {
using Lines = Vec<String>;

// Runs `body` as the initialize of a script that lives in script/MyGame/ of a scratch game folder holding:
//   data/a.txt, data/b.dat, data/sub/ (with sub/inner.txt), data/zeta/
// `check(name, got, want)` compares values; every miss prints a line, and a script that got through prints "ok".
Lines run(const Str body, const FileAccessLevel level = FileAccessLevel::GAME) {
  TempDir dir;
  writeFile(dir / "data/a.txt", noiseBytes(4));
  writeFile(dir / "data/b.dat", noiseBytes(4));
  writeFile(dir / "data/sub/inner.txt", noiseBytes(4));
  fs::create_directories(dir / "data/zeta");

  LuauRuntime runtime{dir.path(), level, {path_t{DNH_TEST_STDLIB_DIR}}};
  Lines log;
  runtime.setPrintHandler([&](bool, const String &text) { log.push_back(text); });

  const String source = String{R"lua(
    local failures = 0
    local function show(value)
      if type(value) ~= "table" then return tostring(value) end
      local parts = {}
      for index, item in ipairs(value) do parts[index] = show(item) end
      return "{" .. table.concat(parts, ",") .. "}"
    end
    local function check(name, got, want)
      if show(got) ~= show(want) then
        failures = failures + 1
        print("FAIL " .. name .. ": got " .. show(got) .. ", want " .. show(want))
      end
    end
    local function run()
  )lua"} + String{body} +
                        R"lua(
    end
    return { initialize = function() run() if failures == 0 then print("ok") end end }
  )lua";
  REQUIRE(runtime.loadSource("t.lua", source, "script/MyGame/") != nullptr);
  return log;
}

String join(const Lines &lines) {
  String all;
  for (const String &line : lines) all += line + "\n";
  return all;
}
} // namespace

TEST_CASE("path: join") {
  const Lines log = run(R"lua(
    local P = require("@std/path")
    check("plain", P.join("script/MyGame", "img", "boss.png"), "script/MyGame/img/boss.png")
    check("one", P.join("a"), "a")
    check("none", P.join(), "")
    check("empty parts", P.join("", "a", "", "b", ""), "a/b")
    check("trailing slash", P.join("a/", "b"), "a/b")
    check("trailing backslash", P.join("a\\", "b"), "a\\b")
    check("absolute starts over", P.join("a", "/b", "c"), "/b/c")
    check("drive starts over", P.join("a", "C:/b", "c"), "C:/b/c")
    check("drive-relative does not", P.join("a", "C:b"), "a/C:b")
    check("root", P.join("/", "a"), "/a")
    check("not tidied", P.join("a", "../b"), "a/../b")
    check("not a string", (pcall(P.join, "a", 5)), false)
    check("nil", (pcall(P.join, "a", nil)), false)
  )lua");
  CHECK_MESSAGE(log == Lines{"ok"}, join(log));
}

TEST_CASE("path: directory, name, stem and extension") {
  const Lines log = run(R"lua(
    local P = require("@std/path")
    local function parts(path) return { P.directory(path), P.name(path), P.stem(path), P.extension(path) } end
    check("usual", parts("script/a/b.txt"), { "script/a/", "b.txt", "b", ".txt" })
    check("no folder", parts("b.txt"), { "", "b.txt", "b", ".txt" })
    check("backslash", parts("script\\a\\b.txt"), { "script\\a\\", "b.txt", "b", ".txt" })
    check("mixed", parts("script/a\\b.txt"), { "script/a\\", "b.txt", "b", ".txt" })
    check("two dots", parts("x/archive.tar.gz"), { "x/", "archive.tar.gz", "archive.tar", ".gz" })
    check("no extension", parts("x/README"), { "x/", "README", "README", "" })
    check("hidden", parts("x/.hidden"), { "x/", ".hidden", ".hidden", "" })
    check("hidden with extension", parts("x/.a.b"), { "x/", ".a.b", ".a", ".b" })
    check("trailing dot", parts("x/a."), { "x/", "a.", "a", "." })
    check("folder", parts("x/folder/"), { "x/folder/", "", "", "" })
    check("dot", parts("x/."), { "x/", ".", ".", "" })
    check("dotdot", parts("x/.."), { "x/", "..", "..", "" })
    check("root", parts("/a"), { "/", "a", "a", "" })
    check("empty", parts(""), { "", "", "", "" })
    check("a dot in a folder", parts("v1.2/file"), { "v1.2/", "file", "file", "" })
    check("not a string", (pcall(P.name, 5)), false)
  )lua");
  CHECK_MESSAGE(log == Lines{"ok"}, join(log));
}

TEST_CASE("path: withExtension") {
  const Lines log = run(R"lua(
    local P = require("@std/path")
    check("replace", P.withExtension("a/b.txt", ".png"), "a/b.png")
    check("without the dot", P.withExtension("a/b.txt", "png"), "a/b.png")
    check("add", P.withExtension("a/b", "png"), "a/b.png")
    check("remove", P.withExtension("a/b.txt", nil), "a/b")
    check("remove, empty", P.withExtension("a/b.txt", ""), "a/b")
    check("only the last", P.withExtension("a/b.tar.gz", "zip"), "a/b.tar.zip")
    check("hidden has none", P.withExtension("a/.hidden", "x"), "a/.hidden.x")
    check("a dot in a folder", P.withExtension("v1.2/file", "x"), "v1.2/file.x")
    check("backslash", P.withExtension("a\\b.txt", "x"), "a\\b.x")
  )lua");
  CHECK_MESSAGE(log == Lines{"ok"}, join(log));
}

TEST_CASE("path: isAbsolute") {
  const Lines log = run(R"lua(
    local P = require("@std/path")
    check("slash", P.isAbsolute("/a"), true)
    check("backslash", P.isAbsolute("\\a"), true)
    check("drive", P.isAbsolute("C:/a"), true)
    check("drive backslash", P.isAbsolute("d:\\a"), true)
    check("drive alone", P.isAbsolute("C:"), false)
    check("drive-relative", P.isAbsolute("C:a"), false)
    check("relative", P.isAbsolute("a/b"), false)
    check("dot", P.isAbsolute("./a"), false)
    check("empty", P.isAbsolute(""), false)
  )lua");
  CHECK_MESSAGE(log == Lines{"ok"}, join(log));
}

TEST_CASE("path: normalize") {
  const Lines log = run(R"lua(
    local P = require("@std/path")
    check("tidy", P.normalize("script/a/../b/./c.png"), "script/b/c.png")
    check("backslashes", P.normalize("script\\a\\b.png"), "script/a/b.png")
    check("repeated", P.normalize("a//b///c"), "a/b/c")
    check("trailing kept", P.normalize("a/b/"), "a/b/")
    check("trailing after dotdot", P.normalize("a/b/../"), "a/")
    check("the game folder", P.normalize("a/.."), "")
    check("dot", P.normalize("."), "")
    check("dot slash", P.normalize("./"), "")
    check("empty", P.normalize(""), "")
    check("leading dotdot stays", P.normalize("../a"), "../a")
    check("dotdots pile up", P.normalize("../../a/b/../.."), "../..")
    check("cancelled then not", P.normalize("a/../../b"), "../b")
    check("root", P.normalize("/"), "/")
    check("rooted", P.normalize("/a/./b"), "/a/b")
    check("root has no parent", P.normalize("/../a"), "/a")
    check("drive", P.normalize("C:\\a\\..\\b"), "C:/b")
    check("drive has no parent", P.normalize("C:/../a"), "C:/a")
    check("drive alone", P.normalize("C:"), "C:")
    check("idempotent", P.normalize(P.normalize("a/./b/../c//d/")), "a/c/d/")
  )lua");
  CHECK_MESSAGE(log == Lines{"ok"}, join(log));
}

TEST_CASE("path: relative") {
  const Lines log = run(R"lua(
    local P = require("@std/path")
    check("below", P.relative("a/b/c.png", "a"), "b/c.png")
    check("beside", P.relative("a/x/c.png", "a/y"), "../x/c.png")
    check("up two", P.relative("c.png", "a/b"), "../../c.png")
    check("same", P.relative("a/b", "a/b"), "")
    check("same, with a slash and a dot", P.relative("a/b/", "./a/./b"), "")
    check("from the game folder", P.relative("a/b", ""), "a/b")
    check("to the game folder", P.relative("", "a/b"), "../..")
    check("tidies first", P.relative("a/b/../c", "a"), "c")
    check("absolute", P.relative("/a/b", "/a/c"), "../b")
    check("one absolute", P.relative("/a", "a"), nil)
    check("two drives", P.relative("C:/a", "D:/a"), nil)
    check("same drive", P.relative("C:/a/b", "C:/a"), "b")
    check("no way back from dotdot", P.relative("a", "../b"), nil)
    check("both outside", P.relative("../a", "../b"), "../a")
    check("round trip", P.normalize(P.join("a/y", P.relative("a/x/c.png", "a/y"))), "a/x/c.png")
  )lua");
  CHECK_MESSAGE(log == Lines{"ok"}, join(log));
}

TEST_CASE("path: fromScript starts at the folder of the running script") {
  const Lines log = run(R"lua(
    local P = require("@std/path")
    check("the folder", script.directory(), "script/MyGame/")
    check("beside", P.fromScript("img/boss.png"), "script/MyGame/img/boss.png")
    check("up", P.fromScript("../shared/x.png"), "script/shared/x.png")
    check("above the game folder", P.fromScript("../../../x"), "../x")
    check("itself", P.fromScript(""), "script/MyGame/")
    check("absolute", P.fromScript("/abs/./x"), "/abs/x")
  )lua");
  CHECK_MESSAGE(log == Lines{"ok"}, join(log));
}

TEST_CASE("path: files and folders on disk") {
  const Lines log = run(R"lua(
    local P = require("@std/path")
    check("file", P.isFile("data/a.txt"), true)
    check("a folder is not a file", P.isFile("data/sub"), false)
    check("missing", P.isFile("data/none.txt"), false)
    check("folder", P.isDirectory("data/sub"), true)
    check("a file is not a folder", P.isDirectory("data/a.txt"), false)
    check("missing folder", P.isDirectory("data/none"), false)

    check("files", P.listFiles("data"), { "data/a.txt", "data/b.dat" })
    check("files, slash", P.listFiles("data/"), { "data/a.txt", "data/b.dat" })
    check("folders", P.listDirectories("data"), { "data/sub", "data/zeta" })
    check("inside", P.listFiles("data/sub"), { "data/sub/inner.txt" })
    check("none inside", P.listDirectories("data/sub"), {})

    local list, reason = P.listFiles("data/none")
    check("missing: no list", list, nil)
    check("missing: a reason", type(reason), "string")
    check("not a folder", (P.listFiles("data/a.txt")), nil)
  )lua");
  CHECK_MESSAGE(log == Lines{"ok"}, join(log));
}

TEST_CASE("path: what the sandbox does not allow reads as absent") {
  const Lines log = run(
      R"lua(
    local P = require("@std/path")
    check("outside, file", P.isFile("../outside.txt"), false)
    check("outside, folder", P.isDirectory(".."), false)
    local list, reason = P.listFiles("..")
    check("outside, list", list, nil)
    check("outside, reason", type(reason), "string")
  )lua",
      FileAccessLevel::SANDBOX);
  CHECK_MESSAGE(log == Lines{"ok"}, join(log));
}
