#include <doctest/doctest.h>

#include "Configuration/DnhConfiguration.hpp"
#include "Core/Path.hpp"
#include "ScriptCore/ScriptFiles.hpp"
#include "TestSupport.hpp"

using namespace danmakufu;

namespace {
// A game folder with a file in it, and a folder beside it that the game does not own.
struct Game {
  TempDir dir;
  path_t root = dir / "game";
  path_t outside = dir / "elsewhere";

  Game() {
    writeFile(root / "data/readme.txt", {'h', 'i'});
    writeFile(outside / "secret.txt", {'s'});
  }

  [[nodiscard]] FilePolicy policy(const FileAccessLevel level, Vec<path_t> protectedFolders = {}) const {
    return FilePolicy{level, root, MOVE(protectedFolders)};
  }

  [[nodiscard]] ScriptFiles files(const FileAccessLevel level) const { return ScriptFiles{policy(level)}; }

  [[nodiscard]] String outsidePath() const { return (outside / "secret.txt").generic_string(); }
};

bool allowed(const FileResult<path_t> &result) { return result.has_value(); }

String bytesToString(const Vec<byte> &bytes) { return {reinterpret_cast<const char *>(bytes.data()), bytes.size()}; }
} // namespace

TEST_CASE("file policy: sandbox reads the game folder and writes nothing") {
  const Game game;
  const FilePolicy policy = game.policy(FileAccessLevel::SANDBOX);

  CHECK(allowed(policy.resolve("data/readme.txt", FileAccess::Read)));
  CHECK(allowed(policy.resolve("data", FileAccess::Read)));
  CHECK(allowed(policy.resolve((game.root / "data/readme.txt").generic_string(), FileAccess::Read))); // absolute, but inside

  const FileResult<path_t> write = policy.resolve("data/new.txt", FileAccess::Write);
  REQUIRE_FALSE(write.has_value());
  CHECK(write.error().find("scripting.fileAccess") != String::npos);
}

TEST_CASE("file policy: common data may go in the data folder, even in the sandbox") {
  const Game game;
  const FilePolicy policy = game.policy(FileAccessLevel::SANDBOX);

  CHECK(allowed(policy.resolve("data/slot1.dat", FileAccess::Save)));
  CHECK(allowed(policy.resolve("data/deep/er/slot1.dat", FileAccess::Save)));
  CHECK_FALSE(allowed(policy.resolve("script/slot1.dat", FileAccess::Save)));
  CHECK_FALSE(allowed(policy.resolve("data/../script/slot1.dat", FileAccess::Save)));
  CHECK_FALSE(allowed(policy.resolve("database/slot1.dat", FileAccess::Save))); // a sibling that starts with the same letters
  CHECK_FALSE(allowed(policy.resolve("data/run.bat", FileAccess::Save)));       // nothing the system would run
  CHECK_FALSE(allowed(policy.resolve("data/slot1.dat", FileAccess::Write)));    // a script's own write is not a save
}

TEST_CASE("file policy: nothing outside the game folder at sandbox or game level") {
  const Game game;
  for (const FileAccessLevel level : {FileAccessLevel::SANDBOX, FileAccessLevel::GAME}) {
    const FilePolicy policy = game.policy(level);
    CAPTURE(static_cast<int>(level));

    CHECK_FALSE(allowed(policy.resolve("../elsewhere/secret.txt", FileAccess::Read)));
    CHECK_FALSE(allowed(policy.resolve("data/../../elsewhere/secret.txt", FileAccess::Read)));
    CHECK_FALSE(allowed(policy.resolve(game.outsidePath(), FileAccess::Read)));
    CHECK_FALSE(allowed(policy.resolve("..", FileAccess::Read)));

    // a folder next to the game whose name merely starts with the game folder's
    writeFile(game.dir / "game_other/x.txt", {'x'});
    CHECK_FALSE(allowed(policy.resolve("../game_other/x.txt", FileAccess::Read)));
  }
}

TEST_CASE("file policy: dots that stay inside the game folder are fine") {
  const Game game;
  const FilePolicy policy = game.policy(FileAccessLevel::GAME);

  const FileResult<path_t> resolved = policy.resolve("data/../data/./readme.txt", FileAccess::Read);
  REQUIRE(resolved.has_value());
  CHECK(resolved->filename() == "readme.txt");
  CHECK(allowed(policy.resolve("", FileAccess::Read)) == false);
}

#ifdef _WIN32
TEST_CASE("file policy: backslashes and drive tricks do not lead out either") {
  const Game game;
  const FilePolicy policy = game.policy(FileAccessLevel::GAME);

  CHECK(allowed(policy.resolve("data\\readme.txt", FileAccess::Read)));
  CHECK_FALSE(allowed(policy.resolve("data\\..\\..\\elsewhere\\secret.txt", FileAccess::Read)));
  CHECK_FALSE(allowed(policy.resolve("\\Windows\\System32", FileAccess::Read)));
  CHECK_FALSE(allowed(policy.resolve("\\\\?\\C:\\Windows", FileAccess::Read)));

  // A drive-relative path ("C:Windows") is combined with the game folder like any relative one when the drive is the same, and
  // goes nowhere useful otherwise: whatever it becomes, it is the path that is opened, and it must be inside the game folder.
  if (const FileResult<path_t> driveRelative = policy.resolve("C:Windows", FileAccess::Read)) {
    CHECK(Path::isRelativeTo(*driveRelative, policy.root()));
  }
}
#endif

TEST_CASE("file policy: a path with a null character or no text is refused") {
  const Game game;
  const FilePolicy policy = game.policy(FileAccessLevel::FULL);

  CHECK_FALSE(allowed(policy.resolve("", FileAccess::Read)));
  CHECK_FALSE(allowed(policy.resolve(Str{"data/a\0b", 8}, FileAccess::Read)));
}

TEST_CASE("file policy: game level writes inside the game folder") {
  const Game game;
  const FilePolicy policy = game.policy(FileAccessLevel::GAME);

  CHECK(allowed(policy.resolve("data/new.txt", FileAccess::Write)));
  CHECK(allowed(policy.resolve("brand/new/folder/x.txt", FileAccess::Write)));
  CHECK(allowed(policy.resolve("anything.txt", FileAccess::Save)));
  CHECK_FALSE(allowed(policy.resolve("../elsewhere/new.txt", FileAccess::Write)));
}

TEST_CASE("file policy: game level cannot touch what would raise its own access") {
  const Game game;
  const FilePolicy policy = game.policy(FileAccessLevel::GAME, {game.root / "script/stdlib"});

  // the definition that grants the access, the saved settings, anything the system would run
  for (const char *name : {"th_dnh.def", "TH_DNH.DEF", "config.dat", "game.exe", "lib.dll", "x.so", "run.bat", "run.PS1", "x.sh"}) {
    CAPTURE(name);
    const FileResult<path_t> result = policy.resolve(name, FileAccess::Write);
    REQUIRE_FALSE(result.has_value());
    CHECK(result.error().find("protected") != String::npos);
    CHECK(allowed(policy.resolve(name, FileAccess::Read))); // reading them is fine
  }
  CHECK_FALSE(allowed(policy.resolve("sub/th_dnh.def", FileAccess::Write)));

  // the runtime's own library
  CHECK_FALSE(allowed(policy.resolve("script/stdlib/types.lua", FileAccess::Write)));
  CHECK(allowed(policy.resolve("script/stdlib/types.lua", FileAccess::Read)));
  CHECK(allowed(policy.resolve("script/mine.lua", FileAccess::Write)));
}

TEST_CASE("file policy: full level goes anywhere, protected files included") {
  const Game game;
  const FilePolicy policy = game.policy(FileAccessLevel::FULL, {game.root / "script/stdlib"});

  CHECK(allowed(policy.resolve(game.outsidePath(), FileAccess::Read)));
  CHECK(allowed(policy.resolve(game.outsidePath(), FileAccess::Write)));
  CHECK(allowed(policy.resolve("../elsewhere/new.txt", FileAccess::Write)));
  CHECK(allowed(policy.resolve("th_dnh.def", FileAccess::Write)));
  CHECK(allowed(policy.resolve("script/stdlib/types.lua", FileAccess::Write)));
}

TEST_CASE("file policy: a link inside the game folder cannot lead out of it") {
  const Game game;

  std::error_code ec;
  fs::create_directory_symlink(game.outside, game.root / "link", ec);
  if (ec) return; // creating links needs a privilege on some systems: nothing to check there

  for (const FileAccessLevel level : {FileAccessLevel::SANDBOX, FileAccessLevel::GAME}) {
    const FilePolicy policy = game.policy(level);
    CHECK_FALSE(allowed(policy.resolve("link/secret.txt", FileAccess::Read)));
  }
  CHECK(allowed(game.policy(FileAccessLevel::FULL).resolve("link/secret.txt", FileAccess::Read)));
}

TEST_CASE("script files: what is written reads back, bytes and all") {
  const Game game;
  const ScriptFiles files = game.files(FileAccessLevel::GAME);

  // A literal with its NUL inside, by length (a chain of string + string trips GCC 14's -Wstringop-overflow in Release)
  static constexpr char bytes[] = "line1\r\nline2\n\0binary\xFF"
                                  "end";
  const String data(bytes, sizeof(bytes) - 1);
  REQUIRE(files.write("out/deep/file.bin", data).has_value());

  const FileResult<String> back = files.read("out/deep/file.bin");
  REQUIRE(back.has_value());
  CHECK(*back == data);
}

TEST_CASE("script files: a rewrite replaces the file and leaves nothing behind") {
  const Game game;
  const ScriptFiles files = game.files(FileAccessLevel::GAME);

  REQUIRE(files.write("data/x.txt", "a much longer first version").has_value());
  REQUIRE(files.write("data/x.txt", "short").has_value());
  CHECK(*files.read("data/x.txt") == "short");

  const FileResult<Vec<DirectoryEntry>> entries = files.list("data");
  REQUIRE(entries.has_value());
  CHECK(entries->size() == 2); // readme.txt and x.txt: no temporary file left over
}

TEST_CASE("script files: append adds to the end and creates the file") {
  const Game game;
  const ScriptFiles files = game.files(FileAccessLevel::GAME);

  REQUIRE(files.append("log/run.txt", "one\n").has_value());
  REQUIRE(files.append("log/run.txt", "two\n").has_value());
  CHECK(*files.read("log/run.txt") == "one\ntwo\n");
}

TEST_CASE("script files: asking about a file") {
  const Game game;
  const ScriptFiles files = game.files(FileAccessLevel::SANDBOX);

  CHECK(*files.exists("data/readme.txt"));
  CHECK(*files.exists("data"));
  CHECK_FALSE(*files.exists("data/missing.txt"));
  CHECK_FALSE(files.exists(game.outsidePath()).has_value()); // not allowed: an error, not "false"

  const FileResult<FileStat> stat = files.stat("data/readme.txt");
  REQUIRE(stat.has_value());
  CHECK_FALSE(stat->isDirectory);
  CHECK(stat->size == 2);
  CHECK(stat->modified > 1500000000); // a plausible time

  CHECK(files.stat("data")->isDirectory);
  CHECK_FALSE(files.stat("nothing").has_value());
}

TEST_CASE("script files: listing a folder is sorted and says what is a folder") {
  const Game game;
  const ScriptFiles files = game.files(FileAccessLevel::GAME);
  writeFile(game.root / "list/b.txt", {'b', 'b'});
  writeFile(game.root / "list/a.txt", {'a'});
  fs::create_directories(game.root / "list/sub");

  const FileResult<Vec<DirectoryEntry>> entries = files.list("list");
  REQUIRE(entries.has_value());
  REQUIRE(entries->size() == 3);
  CHECK((*entries)[0].name == "a.txt");
  CHECK((*entries)[0].size == 1);
  CHECK((*entries)[1].name == "b.txt");
  CHECK((*entries)[2].name == "sub");
  CHECK((*entries)[2].isDirectory);

  CHECK_FALSE(files.list("data/readme.txt").has_value()); // not a folder
}

TEST_CASE("script files: folders, removing and moving") {
  const Game game;
  const ScriptFiles files = game.files(FileAccessLevel::GAME);

  REQUIRE(files.makeDirectory("a/b/c").has_value());
  REQUIRE(files.makeDirectory("a/b/c").has_value()); // already there is fine
  CHECK(files.stat("a/b/c")->isDirectory);

  REQUIRE(files.write("a/b/c/f.txt", "x").has_value());
  CHECK_FALSE(files.remove("a/b/c").has_value()); // not empty
  REQUIRE(files.remove("a/b/c/f.txt").has_value());
  REQUIRE(files.remove("a/b/c").has_value());
  CHECK_FALSE(files.remove("a/b/c").has_value()); // already gone

  REQUIRE(files.write("m/one.txt", "1").has_value());
  REQUIRE(files.write("m/two.txt", "2").has_value());
  REQUIRE(files.rename("m/one.txt", "m/two.txt").has_value()); // replaces
  CHECK(*files.read("m/two.txt") == "1");
  CHECK_FALSE(*files.exists("m/one.txt"));

  REQUIRE(files.rename("m/two.txt", "n/moved/three.txt").has_value()); // into a folder that is made
  CHECK(*files.read("n/moved/three.txt") == "1");
}

TEST_CASE("script files: the policy is applied to every operation") {
  const Game game;
  const ScriptFiles sandbox = game.files(FileAccessLevel::SANDBOX);

  CHECK_FALSE(sandbox.write("data/x.txt", "x").has_value());
  CHECK_FALSE(sandbox.append("data/x.txt", "x").has_value());
  CHECK_FALSE(sandbox.makeDirectory("data/new").has_value());
  CHECK_FALSE(sandbox.remove("data/readme.txt").has_value());
  CHECK_FALSE(sandbox.rename("data/readme.txt", "data/other.txt").has_value());
  CHECK(*sandbox.read("data/readme.txt") == "hi"); // untouched
  CHECK_FALSE(*sandbox.exists("data/other.txt"));

  // common data is the one write a sandboxed script may do
  CHECK(sandbox.write("data/slot.dat", "s", FileAccess::Save).has_value());
  CHECK_FALSE(sandbox.write("script/slot.dat", "s", FileAccess::Save).has_value());

  const ScriptFiles gameLevel = game.files(FileAccessLevel::GAME);
  CHECK_FALSE(gameLevel.rename("data/readme.txt", "../elsewhere/stolen.txt").has_value());
  CHECK_FALSE(gameLevel.rename(game.outsidePath(), "data/stolen.txt").has_value());
  CHECK_FALSE(gameLevel.remove(game.outsidePath()).has_value());
  CHECK(bytesToString(readFile(game.outside / "secret.txt")) == "s");
}

TEST_CASE("script files: a missing or non-file read says so") {
  const Game game;
  const ScriptFiles files = game.files(FileAccessLevel::GAME);

  CHECK_FALSE(files.read("data/missing.txt").has_value());
  CHECK_FALSE(files.read("data").has_value());
}

TEST_CASE("configuration: the file access level is sandbox, game or full in any case") {
  CHECK(DnhConfiguration::parseFileAccessLevel("sandbox") == FileAccessLevel::SANDBOX);
  CHECK(DnhConfiguration::parseFileAccessLevel("Game") == FileAccessLevel::GAME);
  CHECK(DnhConfiguration::parseFileAccessLevel("FULL") == FileAccessLevel::FULL);
  CHECK_FALSE(DnhConfiguration::parseFileAccessLevel("").has_value());
  CHECK_FALSE(DnhConfiguration::parseFileAccessLevel("everything").has_value());
  CHECK_FALSE(DnhConfiguration::parseFileAccessLevel("full ").has_value());

  CHECK(String{DnhConfiguration::fileAccessLevelName(FileAccessLevel::GAME)} == "game");
}

namespace {
// loadDefinitionText changes the process-wide configuration: put back what a test touched.
class DefinitionSandbox {
public:
  DefinitionSandbox() {
    const auto &c = DnhConfiguration::instance();
    mAccess = c.scriptFileAccess;
    mTitle = c.windowTitle;
    mWidth = c.renderWidth;
    mHeight = c.renderHeight;
    mShowFps = c.showFps;
    mFps = c.standardFps;
    mSkip = c.fastModeSpeed;
    mUnfocused = c.enableUnfocusedProcessing;
    mPackagePath = c.packageScriptPath;
    mPackageType = c.packageTypeName;
    mSizes = c.windowSizeList;
  }

  DefinitionSandbox(const DefinitionSandbox &) = delete;
  DefinitionSandbox &operator=(const DefinitionSandbox &) = delete;

  ~DefinitionSandbox() {
    auto &c = DnhConfiguration::instance();
    c.scriptFileAccess = mAccess;
    c.windowTitle = mTitle;
    c.renderWidth = mWidth;
    c.renderHeight = mHeight;
    c.showFps = mShowFps;
    c.standardFps = mFps;
    c.fastModeSpeed = mSkip;
    c.enableUnfocusedProcessing = mUnfocused;
    c.packageScriptPath = mPackagePath;
    c.packageTypeName = mPackageType;
    c.windowSizeList = mSizes;
  }

private:
  FileAccessLevel mAccess{};
  String mTitle;
  int mWidth{}, mHeight{};
  bool mShowFps{}, mUnfocused{};
  uint32_t mFps{};
  int mSkip{};
  path_t mPackagePath;
  String mPackageType;
  Vec<glm::ivec2> mSizes;
};
} // namespace

TEST_CASE("configuration: th_dnh.def grants the file access level, and defaults to the sandbox") {
  const DefinitionSandbox sandbox;
  auto &cfg = DnhConfiguration::instance();

  REQUIRE(cfg.loadDefinitionText("[window]\ntitle = \"x\"\n"));
  CHECK(cfg.scriptFileAccess == FileAccessLevel::SANDBOX);
  CHECK(cfg.windowTitle == "x");

  REQUIRE(cfg.loadDefinitionText("[scripting]\nfileAccess = \"game\"\n"));
  CHECK(cfg.scriptFileAccess == FileAccessLevel::GAME);

  REQUIRE(cfg.loadDefinitionText("[scripting]\nfileAccess = \"Full\"\n"));
  CHECK(cfg.scriptFileAccess == FileAccessLevel::FULL);

  REQUIRE(cfg.loadDefinitionText("[scripting]\nfileAccess = \"sandbox\"\n"));
  CHECK(cfg.scriptFileAccess == FileAccessLevel::SANDBOX);
}

TEST_CASE("configuration: an unreadable file access setting falls back to the sandbox, never wider") {
  const DefinitionSandbox sandbox;
  auto &cfg = DnhConfiguration::instance();

  REQUIRE(cfg.loadDefinitionText("[scripting]\nfileAccess = \"full\"\n"));
  REQUIRE(cfg.scriptFileAccess == FileAccessLevel::FULL);

  // a typo, a wrong type, and a file that is not there at all each reset to the sandbox
  REQUIRE(cfg.loadDefinitionText("[scripting]\nfileAccess = \"fulll\"\n"));
  CHECK(cfg.scriptFileAccess == FileAccessLevel::SANDBOX);

  REQUIRE(cfg.loadDefinitionText("[scripting]\nfileAccess = \"full\"\n"));
  REQUIRE(cfg.loadDefinitionText("[scripting]\nfileAccess = 3\n"));
  CHECK(cfg.scriptFileAccess == FileAccessLevel::SANDBOX);

  REQUIRE(cfg.loadDefinitionText("[scripting]\nfileAccess = \"full\"\n"));
  REQUIRE(cfg.loadDefinitionText("[window]\ntitle = \"no scripting section\"\n"));
  CHECK(cfg.scriptFileAccess == FileAccessLevel::SANDBOX);

  CHECK_FALSE(cfg.loadDefinitionText("this is = = not toml"));
}

TEST_CASE("file policy: while a replay plays, a script cannot write at any level but can still read") {
  const Game game;
  for (const FileAccessLevel level : {FileAccessLevel::SANDBOX, FileAccessLevel::GAME, FileAccessLevel::FULL}) {
    ScriptFiles files = game.files(level);
    files.setWritesBlocked(true);

    CHECK_FALSE(allowed(files.policy().resolve("data/new.txt", FileAccess::Write)));
    CHECK(files.read("data/readme.txt").has_value());
    CHECK_FALSE(files.write("data/new.txt", "x").has_value());

    files.setWritesBlocked(false); // the replay is over
    if (level != FileAccessLevel::SANDBOX) CHECK(files.write("data/new.txt", "x").has_value());
  }
}

TEST_CASE("file policy: common data is not saved during a replay either") {
  const Game game;
  ScriptFiles files = game.files(FileAccessLevel::SANDBOX);
  files.setWritesBlocked(true);
  CHECK_FALSE(allowed(files.policy().resolve("data/common.dat", FileAccess::Save)));
}

TEST_CASE("game name: the folder under script/ of the script that was started") {
  CHECK(gameNameOf("script/MyGame/Main.lua") == "MyGame");
  CHECK(gameNameOf("script/MyGame/stages/One.lua") == "MyGame");
  CHECK(gameNameOf("./script/MyGame/../Other/Main.dll") == "Other");
  CHECK(gameNameOf("script/Alone.lua") == "Alone"); // no folder of its own: the file's name
  CHECK(gameNameOf("Alone.lua") == "Alone");
  CHECK(gameNameOf("MyGame/Main.dll") == "MyGame"); // not under script/
  CHECK(gameNameOf("../games/Main.lua") == "games");
  CHECK(gameNameOf(path_t{u8"script/東方/Main.lua"}) == reinterpret_cast<const char *>(u8"東方"));
  CHECK(gameNameOf(fs::absolute("some/where/MyGame/Main.lua")) == "MyGame");
  CHECK(gameNameOf("") == "game");
}
