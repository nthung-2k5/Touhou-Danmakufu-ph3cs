#include <doctest/doctest.h>

#include "Core/Path.hpp"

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
