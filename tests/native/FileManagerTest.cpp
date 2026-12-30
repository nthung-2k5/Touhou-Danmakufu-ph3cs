#include <doctest/doctest.h>

#include "TestSupport.hpp"

#include "danmakufu/archive/FileArchiver.hpp"
#include "danmakufu/file/FileManager.hpp"

#include <thread>

using namespace danmakufu;

namespace danmakufu {
struct FileManagerTest {
  static Box<FileManager> create() { return Box<FileManager>(new FileManager()); }
};
} // namespace danmakufu

namespace {
// A game folder that is the current folder while it exists, with a file manager on it.
class GameFolder {
public:
  GameFolder() : mBefore{fs::current_path()}, mFiles{FileManagerTest::create()} { mFiles->reset(mFolder.path()); }

  ~GameFolder() {
    mFiles.reset(); // closes the archives, so that the folder can be removed
    fs::current_path(mBefore);
  }

  GameFolder(const GameFolder &) = delete;
  GameFolder &operator=(const GameFolder &) = delete;

  FileManager *operator->() const { return mFiles.get(); }

  void write(const String &path, const Str text) const { writeFile(mFolder / path, bytes(text)); }

  // Packs files into an archive; none of them is left as a loose file.
  void pack(const String &archivePath, const Vec<std::pair<String, String>> &files) const {
    const TempDir source;
    FileArchiver archiver;
    for (const auto &[path, text] : files) {
      writeFile(source / path, bytes(text));
      archiver.addEntry(std::make_unique<ArchiveFileEntry>(path));
    }
    fs::create_directories((mFolder / archivePath).parent_path());
    REQUIRE(archiver.createArchiveFile(source.path(), mFolder / archivePath, {}, {}));
  }

  // What a file holds, or "(none)" if it cannot be opened.
  [[nodiscard]] String read(const Str path) const {
    const Rc<Stream> stream = mFiles->getFileStream(path);
    if (!stream) return "(none)";
    String text(stream->length(), '\0');
    stream->read(Span<byte>(reinterpret_cast<byte *>(text.data()), text.size()));
    return text;
  }

  [[nodiscard]] path_t operator/(const path_t &path) const { return mFolder / path; }

private:
  static Vec<byte> bytes(const Str text) {
    const auto *data = reinterpret_cast<const byte *>(text.data());
    return {data, data + text.size()};
  }

  path_t mBefore;
  TempDir mFolder;
  Box<FileManager> mFiles;
};
} // namespace

TEST_CASE("files: a packed file opens like a loose one") {
  GameFolder game;
  game.pack("game.dat", {{"script/MyGame/a.txt", "packed"}, {"empty.txt", ""}});
  CHECK(game.read("script/MyGame/a.txt") == "(none)");
  CHECK_FALSE(game->fileExists("script/MyGame/a.txt"));

  REQUIRE(game->addArchiveFile("game.dat"));
  CHECK(game->fileExists("script/MyGame/a.txt"));
  CHECK(game.read("script/MyGame/a.txt") == "packed");
  CHECK(game.read("script/MyGame/a.txt") == "packed"); // each open starts at the beginning
  CHECK(game.read("empty.txt").empty());

  // the spellings loose files are found by
  CHECK(game.read("script\\MyGame\\a.txt") == "packed");
  CHECK(game.read("./script/MyGame/../MyGame/a.txt") == "packed");
  CHECK(game.read((game / "script/MyGame/a.txt").generic_string()) == "packed");
  CHECK(game.read("Script/mygame/A.TXT") == "packed");
  CHECK(game->fileExists("Script/mygame/A.TXT"));

  CHECK(game.read("script/MyGame/b.txt") == "(none)");
  CHECK_FALSE(game->fileExists("script/MyGame"));

  game->reset(game / "");
  CHECK_FALSE(game->fileExists("script/MyGame/a.txt"));
}

TEST_CASE("files: a loose file wins over a packed one, a later archive over an earlier one") {
  GameFolder game;
  game.pack("game.dat", {{"a.txt", "first"}, {"b.txt", "first"}, {"c.txt", "first"}});
  game.pack("patch.dat", {{"b.txt", "patch"}, {"c.txt", "patch"}});
  game.write("c.txt", "loose");
  REQUIRE(game->addArchiveFile("game.dat"));
  REQUIRE(game->addArchiveFile("patch.dat"));
  REQUIRE(game->addArchiveFile("./game.dat")); // loaded already: not put on top again

  CHECK(game.read("a.txt") == "first");
  CHECK(game.read("b.txt") == "patch");
  CHECK(game.read("c.txt") == "loose");
}

// Japanese, Cyrillic and Hebrew at once: no ANSI code page but UTF-8 holds them all
TEST_CASE("files: a name that no old code page holds opens loose and packed") {
  const String folder = "script/\u661F\u7B26";
  const String name = folder + "/\u30DF\u30C3\u30C9 \u0416 \u05D0.txt";
  GameFolder game;

  SUBCASE("loose") {
    writeFile(game / path_t{std::u8string{name.begin(), name.end()}}, {byte{'x'}}); // written without a code page
    CHECK(game->fileExists(name));
    CHECK(game.read(name) == "x");
    CHECK(game.read((game / name).generic_string()) == "x");
    CHECK(game.read("Script" + name.substr(6)) == "x");
    CHECK(File::GetFilePathList((game / folder).generic_string()) == Vec<String>{(game / name).generic_string()});
  }
  SUBCASE("packed") {
    game.pack("\u661F.dat", {{name, "packed"}});
    REQUIRE(game->addArchiveFile("\u661F.dat"));
    CHECK(game->fileExists(name));
    CHECK(game.read(name) == "packed");
    CHECK(game.read("Script" + name.substr(6)) == "packed");
  }
  SUBCASE("in the way of another file") {
    game.write(name, "");
    game.pack("game.dat", {{folder + "/a.txt", "packed"}});
    REQUIRE(game->addArchiveFile("game.dat"));
    CHECK(game.read(folder + "/A.txt") == "packed"); // looks through the folder's names
    CHECK(game.read(folder + "/b.txt") == "(none)");
  }
}

TEST_CASE("files: a path that is not UTF-8 is a missing file") {
  GameFolder game;
  CHECK(game.read("script/\x90\xAF.txt") == "(none)"); // Shift-JIS
  CHECK_FALSE(game->fileExists("script/\x90\xAF.txt"));
  CHECK_FALSE(game->addArchiveFile("\x90\xAF.dat"));
}

TEST_CASE("files: the paths in an archive start from its folder") {
  GameFolder game;
  game.pack("script/MyGame/art.dat", {{"img/a.txt", "packed"}});
  REQUIRE(game->addArchiveFile("script/MyGame/art.dat"));
  CHECK(game.read("script/MyGame/img/a.txt") == "packed");
  CHECK(game.read("img/a.txt") == "(none)");
}

TEST_CASE("files: an archive that cannot be used is refused") {
  GameFolder game;
  game.write("fake.dat", "not an archive");
  CHECK_FALSE(game->addArchiveFile("fake.dat"));
  CHECK_FALSE(game->addArchiveFile("missing.dat"));

  const TempDir elsewhere;
  game.pack("game.dat", {{"a.txt", "packed"}});
  fs::rename(game / "game.dat", elsewhere / "game.dat");
  CHECK_FALSE(game->addArchiveFile((elsewhere / "game.dat").generic_string()));
}

TEST_CASE("files: a damaged packed file is a missing file") {
  GameFolder game;
  game.pack("game.dat", {{"a.txt", "packed"}});
  Vec<byte> raw = readFile(game / "game.dat");
  raw[sizeof(ArchiveFileHeader) + 2] ^= byte{0x01}; // the first file's bytes follow the header
  writeFile(game / "game.dat", raw);

  REQUIRE(game->addArchiveFile("game.dat"));
  CHECK(game.read("a.txt") == "(none)");
}

TEST_CASE("files: packed files can be opened from several threads at once") {
  GameFolder game;
  Vec<std::pair<String, String>> files;
  for (int i = 0; i < 16; ++i) files.emplace_back(std::format("{}.txt", i), String(5000, static_cast<char>('a' + i)));
  game.pack("game.dat", files);
  REQUIRE(game->addArchiveFile("game.dat"));

  std::atomic<int> wrong{0};
  Vec<std::thread> threads;
  for (int t = 0; t < 4; ++t) {
    threads.emplace_back([&] {
      for (const auto &[path, text] : files)
        if (game.read(path) != text) ++wrong;
    });
  }
  for (std::thread &thread : threads) thread.join();
  CHECK(wrong == 0);
}
