#include <doctest/doctest.h>

#include "danmakufu/core/Path.hpp"
#include "danmakufu/utility/ScriptPath.hpp"
#include "TestSupport.hpp"

using namespace danmakufu;

TEST_CASE("path: file name is the part after the last separator") {
  CHECK(Path::fileName("a/b/c.txt") == "c.txt");
  CHECK(Path::fileName("a\\b\\c.txt") == "c.txt");
  CHECK(Path::fileName("c.txt") == "c.txt");
  CHECK(Path::fileName("dir/") == "");
}

TEST_CASE("path: directory name follows .NET GetDirectoryName") {
  CHECK(Path::getDirectoryName("a/b/c.txt") == "a/b");
  CHECK(Path::getDirectoryName("a\\b\\c.txt") == "a\\b");
  CHECK(Path::getDirectoryName("c.txt").empty());
  CHECK(Path::getDirectoryName("").empty());
  // a trailing separator names the directory itself, so its parent is the answer
  CHECK(Path::getDirectoryName("C:/Users/") == "C:");
  CHECK(Path::getDirectoryName("a/b/") == "a");
}

TEST_CASE("path: sanitize keeps safe relative paths and rejects escapes") {
  CHECK(Path::sanitize("script/a.txt") == String{"script/a.txt"});
  CHECK(Path::sanitize("script/./sub/../a.txt") == String{"script/a.txt"});
  CHECK_FALSE(Path::sanitize("../outside.txt").has_value());
  CHECK_FALSE(Path::sanitize("a/../../outside.txt").has_value());
}

TEST_CASE("path: sanitize accepts absolute paths under an allowed root (--script-dir)") {
  TempDir root;    // outside the current folder, like a script project's bin/Debug
  TempDir outside; // another folder, never allowed
  const String file = (root.path() / "img" / "boss.png").generic_string();
  const String elsewhere = (outside.path() / "boss.png").generic_string();
  REQUIRE_FALSE(Path::sanitize(file).has_value());

  Path::allowRoot(root.path());
  const String expected = fs::absolute(root.path() / "img" / "boss.png").lexically_normal().generic_string();
  CHECK(Path::sanitize(file) == expected);
  CHECK(Path::sanitize((root.path() / "img/../img/./boss.png").generic_string()) == expected); // .. and . are normalized
#ifdef _WIN32
  CHECK(Path::sanitize((root.path() / "img\\boss.png").string()) == expected); // so are backslashes
#endif
  CHECK_FALSE(Path::sanitize(elsewhere).has_value());
  // .. cannot climb out of the allowed root
  CHECK_FALSE(Path::sanitize((root.path() / ".." / outside.path().filename() / "boss.png").generic_string()).has_value());
  // the root itself is a folder, not a file in it
  CHECK_FALSE(Path::sanitize(root.path().generic_string()).has_value());
  // relative paths are unchanged
  CHECK(Path::sanitize("script/a.txt") == String{"script/a.txt"});
}

TEST_CASE("path: narrow strings are UTF-8, whatever the system's code page") {
  const path_t path{u8"\u661F\u7B26/\u0416 \u05D0.txt"};
  const String text = "\u661F\u7B26/\u0416 \u05D0.txt";
  CHECK(path.generic_string() == text);
  CHECK(path_t{text} == path);
  CHECK(Path::sanitize(text) == text);
}

TEST_CASE("path: the executable's own location") {
  const path_t exe = Path::getExecutablePath();
  CHECK(exe.is_absolute());
  CHECK(fs::is_regular_file(exe));
  CHECK(Path::getExecutableDirectory() == exe.parent_path());
  CHECK(Path::getExecutableName() == exe.filename().string());
  CHECK(Path::getExecutableNameWithoutExtension() == exe.stem().string());
}

TEST_CASE("path: makePath is relative to the executable directory") {
  CHECK(Path::makePath({"script", "x.dll"}) == Path::getExecutableDirectory() / "script" / "x.dll");
  CHECK(Path::makePath({}) == Path::getExecutableDirectory());
}

TEST_CASE("path: isRelativeTo compares whole components") {
  const path_t base = Path::getExecutableDirectory();
  CHECK(Path::isRelativeTo(base / "a" / "b", base));
  CHECK(Path::isRelativeTo(base, base));
  CHECK_FALSE(Path::isRelativeTo(base.parent_path(), base));

  // a sibling whose name merely starts with the base's last component is not inside it
  const path_t sibling = base.parent_path() / (base.filename().string() + "_other");
  CHECK_FALSE(Path::isRelativeTo(sibling, base));

  CHECK_THROWS_AS(Path::isRelativeTo("relative/path", base), std::invalid_argument);
}

TEST_CASE("path: findIgnoringCase resolves a path spelled with the wrong case") {
  TempDir dir;
  writeFile(dir / "img/Boss/Sprite.png", {});

  const auto found = Path::findIgnoringCase(dir.path() / "IMG/boss/SPRITE.PNG");
  REQUIRE(found.has_value());
  CHECK(fs::equivalent(*found, dir.path() / "img/Boss/Sprite.png")); // on a case-insensitive file system any spelling already resolves

  // a component that exists as written is kept as it is
  CHECK(Path::findIgnoringCase(dir.path() / "img/Boss/Sprite.png") == dir.path() / "img/Boss/Sprite.png");
  // .. and . pass through
  CHECK(Path::findIgnoringCase(dir.path() / "img/./BOSS/../boss/sprite.png").has_value());
}

TEST_CASE("path: findIgnoringCase reports files that do not exist") {
  TempDir dir;
  writeFile(dir / "a/b.txt", {});

  CHECK_FALSE(Path::findIgnoringCase(dir.path() / "a/c.txt").has_value());
  CHECK_FALSE(Path::findIgnoringCase(dir.path() / "x/b.txt").has_value());
}

TEST_CASE("path: a sheet's image is relative to the sheet only when it starts with ./ or ../") {
  const String sheet = "C:/game/script/x/shots.txt";
  const auto resolved = [&](const char *image) { return PathProperty::ResolveFrom(sheet, image); };

  CHECK(resolved("./a.png") == "C:/game/script/x/a.png");
  CHECK(resolved("../a.png") == "C:/game/script/a.png");
  CHECK(resolved("../../a.png") == "C:/game/a.png");
  CHECK(resolved("./../img/a.png") == "C:/game/script/img/a.png");
  CHECK(resolved("./img/./a.png") == "C:/game/script/x/img/a.png");

  // anything else is taken as it is, whatever comes later in it
  CHECK(resolved("script/img/a.png") == "script/img/a.png");
  CHECK(resolved("script/img/../a.png") == "script/a.png");
  CHECK(resolved("script/dir./a.png") == "script/dir./a.png");
  CHECK(resolved("D:/art/a.png") == "D:/art/a.png");

  // a sheet named from the game folder
  CHECK(PathProperty::ResolveFrom("script/x/shots.txt", "../a.png") == "script/a.png");
}
