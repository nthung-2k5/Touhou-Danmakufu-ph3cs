#include <doctest/doctest.h>

#include "ScriptCore/BinaryIO.hpp"
#include "ScriptCore/ReplayFile.hpp"
#include "TestSupport.hpp"

using namespace danmakufu;

namespace {
// tests/replays/exrumia_synthetic.rpy was written by the managed ReplayFile: it is the cross-language fixture.
path_t syntheticReplay() { return path_t{DNH_TEST_REPLAYS_DIR} / "exrumia_synthetic.rpy"; }

ReplayFile sample() {
  ReplayFile file;
  file.userName = "tester";
  file.playerName = "ReimuA";
  file.comment = "\xE3\x83\x86\xE3\x82\xB9\xE3\x83\x88"; // non-ASCII
  file.dateTicks = 638000000000000000LL;
  file.totalScore = 1234567890123LL;

  StageReplay first;
  first.seed = 0xDEADBEEFU;
  first.score = 4242;
  for (u32 i = 0; i < 600; ++i) first.keys.push_back(i / 30 % 4); // runs of repeated words, like real input
  file.stages.push_back(first);

  StageReplay second;
  second.seed = 7;
  second.score = -1; // (never happens, but the field is signed)
  second.keys = {1, 2, 3};
  second.commonData["score"] = String{"a\0b\xFF", 4}; // (the engine does not look inside: any bytes)
  second.commonData["empty"] = "";
  second.programs = "0123456789abcdef shots/split.bullet\n"; // (the first stage has none: recorded before programs)
  second.start = StageState{.score = -5, .graze = 12, .point = 34, .life = 1.5, .spell = 0, .power = 3.25, .deathbombFrames = 9, .y = 401.25};
  second.startAreas["run"] = String{"g\0", 2};
  second.startAreas["score"] = "at the start"; // (apart from the one the stage kept under that name)
  file.stages.push_back(second);
  file.userData = "user data of the file";
  return file;
}

void expectSame(const ReplayFile &a, const ReplayFile &b) {
  CHECK(a.userName == b.userName);
  CHECK(a.playerName == b.playerName);
  CHECK(a.comment == b.comment);
  CHECK(a.dateTicks == b.dateTicks);
  CHECK(a.totalScore == b.totalScore);
  REQUIRE(a.stages.size() == b.stages.size());
  for (usize i = 0; i < a.stages.size(); ++i) {
    CHECK(a.stages[i].seed == b.stages[i].seed);
    CHECK(a.stages[i].score == b.stages[i].score);
    CHECK(a.stages[i].keys == b.stages[i].keys);
    CHECK(a.stages[i].commonData == b.stages[i].commonData);
    CHECK(a.stages[i].programs == b.stages[i].programs);
    CHECK(a.stages[i].start == b.stages[i].start);
    CHECK(a.stages[i].startAreas == b.stages[i].startAreas);
  }
  CHECK(a.userData == b.userData);
}
} // namespace

TEST_CASE("replay file: the file the managed host wrote reads back") {
  const Option<ReplayFile> file = ReplayFile::load(syntheticReplay());
  REQUIRE(file.has_value());

  CHECK(file->userName == "regression");
  CHECK(file->playerName == "ReimuA");
  CHECK(file->comment == "synthetic replay for the regression test");
  CHECK(file->totalScore == 0);
  REQUIRE(file->stages.size() == 1);
  CHECK(file->stages[0].seed == 0x1234ABCDU);
  CHECK(file->stages[0].frames() == 2400);
  CHECK(file->stages[0].isRecorded());
  CHECK_FALSE(file->stages[0].programs.has_value()); // version 1: older than programs, so nothing to check
}

TEST_CASE("replay file: an empty program record stays apart from none") {
  ReplayFile file;
  file.stages.emplace_back().programs = "";
  file.stages.emplace_back();
  const Option<ReplayFile> back = ReplayFile::parse(file.serialize());
  REQUIRE(back.has_value());
  CHECK(back->stages[0].programs == Option<String>{""});
  CHECK_FALSE(back->stages[1].programs.has_value());
}

TEST_CASE("replay file: what is written reads back identically") {
  const ReplayFile original = sample();
  const Option<ReplayFile> back = ReplayFile::parse(original.serialize());
  REQUIRE(back.has_value());
  expectSame(original, *back);
}

TEST_CASE("replay file: the fixture survives a rewrite") {
  const Option<ReplayFile> file = ReplayFile::load(syntheticReplay());
  REQUIRE(file.has_value());

  const Option<ReplayFile> again = ReplayFile::parse(file->serialize());
  REQUIRE(again.has_value());
  expectSame(*file, *again);
}

TEST_CASE("replay file: the header follows the documented layout") {
  ReplayFile file;
  file.userName = "u";
  const Vec<byte> data = file.serialize();

  CHECK(String{reinterpret_cast<const char *>(data.data()), 4} == "DNHR");
  CHECK(data[4] == 3);         // version
  CHECK(data[5] == 1);         // "u": length 1
  CHECK(data[6] == 'u');
  CHECK(data[7] == 0);         // player name: empty
  CHECK(data[8] == 0);         // comment: empty
  CHECK(data.size() == 9 + 8 + 8 + 4 + 4); // date, score, stage count, the length of the user data (0)
}

TEST_CASE("replay file: a stage with no keys round-trips") {
  ReplayFile file;
  file.stages.emplace_back();
  const Option<ReplayFile> back = ReplayFile::parse(file.serialize());
  REQUIRE(back.has_value());
  REQUIRE(back->stages.size() == 1);
  CHECK_FALSE(back->stages[0].isRecorded());
}

TEST_CASE("replay file: save creates the folder and load records where it came from") {
  TempDir dir;
  const ReplayFile original = sample();
  REQUIRE(original.save(dir / "deep/er/one.rpy"));

  const Option<ReplayFile> back = ReplayFile::load(dir / "deep/er/one.rpy");
  REQUIRE(back.has_value());
  expectSame(original, *back);
  CHECK(back->path == (dir / "deep/er/one.rpy").generic_string());
}

TEST_CASE("replay file: a missing file, a foreign file and a newer version are not replays") {
  TempDir dir;
  CHECK_FALSE(ReplayFile::load(dir / "nothing.rpy").has_value());

  writeFile(dir / "text.rpy", noiseBytes(300));
  CHECK_FALSE(ReplayFile::load(dir / "text.rpy").has_value());

  Vec<byte> newer = sample().serialize();
  newer[4] = 4;
  CHECK_FALSE(ReplayFile::parse(newer).has_value());

  Vec<byte> wrongMagic = sample().serialize();
  wrongMagic[0] = 'X';
  CHECK_FALSE(ReplayFile::parse(wrongMagic).has_value());
}

// The file as version 2 wrote it: without the starting states that end it and areas (see ReplayFile.hpp for the layout)
static Vec<byte> asVersion2(const ReplayFile &file) {
  Vec<byte> data = file.serialize();
  for (const StageReplay &stage : file.stages) {
    usize bytes = 1 + 4; // has a state, area count
    if (stage.start) bytes += 6 * 8 + 4 + 2 + (stage.start->x ? 8 : 0) + (stage.start->y ? 8 : 0);
    for (const auto &[name, blob] : stage.startAreas) bytes += 1 + name.size() + 4 + blob.size();
    data.resize(data.size() - bytes);
  }
  data[4] = 2;
  return data;
}

// The bullet program records end a version 2 file: one i32 a stage, and the text of those that have one
static usize programRecordBytes(const ReplayFile &file) {
  usize bytes = 0;
  for (const StageReplay &stage : file.stages) bytes += 4 + (stage.programs ? stage.programs->size() : 0);
  return bytes;
}

TEST_CASE("replay file: a truncated file is refused at every length") {
  const ReplayFile original = sample();
  const Vec<byte> data = original.serialize();
  for (usize length = 0; length < data.size(); ++length) {
    CAPTURE(length);
    CHECK_FALSE(ReplayFile::parse(ReadOnlySpan<byte>{data.data(), length}).has_value());
  }
  CHECK(ReplayFile::parse(data).has_value());

  const Vec<byte> old = asVersion2(original);
  const usize withoutPrograms = old.size() - programRecordBytes(original); // where a file from before programs ends
  for (usize length = 0; length < old.size(); ++length) {
    if (length == withoutPrograms) continue;
    CAPTURE(length);
    CHECK_FALSE(ReplayFile::parse(ReadOnlySpan<byte>{old.data(), length}).has_value());
  }
}

TEST_CASE("replay file: a version 2 file from before bullet programs reads, with no records") {
  const ReplayFile original = sample();
  const Vec<byte> data = asVersion2(original);
  const Option<ReplayFile> back = ReplayFile::parse(ReadOnlySpan<byte>{data.data(), data.size() - programRecordBytes(original)});
  REQUIRE(back.has_value());
  REQUIRE(back->stages.size() == 2);
  CHECK_FALSE(back->stages[0].programs.has_value());
  CHECK_FALSE(back->stages[1].programs.has_value());
  CHECK(back->stages[1].commonData == original.stages[1].commonData);
  CHECK(back->userData == original.userData);
}

TEST_CASE("replay file: counts that cannot be true are refused before they size anything") {
  // header of an empty replay: magic, version, three empty strings, date, score
  ByteWriter header;
  header.putRaw({reinterpret_cast<const byte *>("DNHR"), 4});
  header.putU8(1);
  header.putString("");
  header.putString("");
  header.putString("");
  header.putI64(0);
  header.putI64(0);

  const auto withStages = [&](const i32 stageCount) {
    ByteWriter w = header;
    w.putI32(stageCount);
    return w.bytes();
  };
  CHECK(ReplayFile::parse(withStages(0)).has_value());
  CHECK_FALSE(ReplayFile::parse(withStages(-1)).has_value());
  CHECK_FALSE(ReplayFile::parse(withStages(ReplayFile::MAX_STAGES + 1)).has_value());

  const auto withStage = [&](const i32 keyCount, const i32 packedLength) {
    ByteWriter w = header;
    w.putI32(1);
    w.putU32(1);
    w.putI64(0);
    w.putI32(keyCount);
    w.putI32(packedLength);
    w.putRaw(noiseBytes(16));
    return w.bytes();
  };
  CHECK_FALSE(ReplayFile::parse(withStage(-1, 4)).has_value());
  CHECK_FALSE(ReplayFile::parse(withStage(ReplayFile::MAX_FRAMES_PER_STAGE + 1, 4)).has_value());
  CHECK_FALSE(ReplayFile::parse(withStage(10, -1)).has_value());
  CHECK_FALSE(ReplayFile::parse(withStage(10, 1000)).has_value()); // more packed bytes than the file has
  CHECK_FALSE(ReplayFile::parse(withStage(10, 16)).has_value());   // 16 bytes of noise are not a deflate stream of 10 words
}

TEST_CASE("replay file: now is a plausible .NET timestamp") {
  const i64 ticks = ReplayFile::nowTicks();
  CHECK(ticks > 637000000000000000LL); // 2019
  CHECK(ticks < 700000000000000000LL); // 2219
}

TEST_CASE("replay file: a date is shown as year/month/day hour:minute") {
  constexpr i64 UNIX_EPOCH = 621355968000000000LL;
  constexpr i64 SECOND = 10000000LL;

  CHECK(ReplayFile::formatTicks(UNIX_EPOCH) == "1970/01/01 00:00");
  CHECK(ReplayFile::formatTicks(637134336000000000LL) == "2020/01/01 00:00");
  CHECK(ReplayFile::formatTicks(637134336000000000LL + (13 * 3600 + 45 * 60 + 59) * SECOND) == "2020/01/01 13:45");
  CHECK(ReplayFile::formatTicks(UNIX_EPOCH + 951782400LL * SECOND) == "2000/02/29 00:00");   // a leap day
  CHECK(ReplayFile::formatTicks(UNIX_EPOCH + 1798718400LL * SECOND) == "2026/12/31 12:00");
  CHECK(ReplayFile::formatTicks(UNIX_EPOCH - 1 * SECOND) == "1969/12/31 23:59");             // before the epoch
  CHECK(ReplayFile::formatTicks(0) == "0001/01/01 00:00");
}

TEST_CASE("replay store: slots are named like the original's and numbered 1 to 99") {
  const ReplayStore store{"MyPackage"};
  CHECK(store.pathOf(1) == "replay/MyPackage_replay01.rpy");
  CHECK(store.pathOf(10) == "replay/MyPackage_replay10.rpy");
  CHECK(store.pathOf(99) == "replay/MyPackage_replay99.rpy");
}

TEST_CASE("replay store: saves into a slot and finds it again") {
  // The store's paths are relative to the working directory: work in a scratch one, and put the old one back whatever happens.
  struct WorkingDirectory {
    path_t previous = fs::current_path();
    explicit WorkingDirectory(const path_t &to) { fs::current_path(to); }
    ~WorkingDirectory() { fs::current_path(previous); }
  };

  TempDir dir;
  const WorkingDirectory scratch{dir.path()};

  const ReplayStore store{"Pkg"};
  CHECK_FALSE(store.load(3).has_value());
  CHECK(store.loadAll().empty());

  ReplayFile file = sample();
  CHECK(store.save(file, 3));
  CHECK(file.index == 3);

  const Option<ReplayFile> back = store.load(3);
  REQUIRE(back.has_value());
  CHECK(back->index == 3);
  expectSame(file, *back);

  ReplayFile other = sample();
  other.userName = "second";
  CHECK(store.save(other, 17));

  const Vec<ReplayFile> all = store.loadAll();
  REQUIRE(all.size() == 2);
  CHECK(all[0].index == 3);
  CHECK(all[1].index == 17);
  CHECK(all[1].userName == "second");
}

TEST_CASE("replay file: common data and user data survive a save, and an old file reads without them") {
  const ReplayFile original = sample();
  REQUIRE(original.stages[1].commonData.size() == 2);

  const Option<ReplayFile> back = ReplayFile::parse(original.serialize());
  REQUIRE(back.has_value());
  CHECK(back->stages[0].commonData.empty());
  CHECK(back->stages[1].commonData.at("score") == String{"a\0b\xFF", 4});
  CHECK(back->userData == "user data of the file");

  // version 1, as an earlier engine wrote it: the same fields without those
  ByteWriter v1;
  v1.putRaw({reinterpret_cast<const byte *>("DNHR"), 4});
  v1.putU8(1);
  v1.putString("old");
  v1.putString("Reimu");
  v1.putString("");
  v1.putI64(1);
  v1.putI64(2);
  v1.putI32(0);
  const Option<ReplayFile> old = ReplayFile::parse(v1.bytes());
  REQUIRE(old.has_value());
  CHECK(old->userName == "old");
  CHECK(old->userData.empty());
}

TEST_CASE("replay file: a claim of too many areas or too many bytes is refused") {
  ByteWriter header;
  header.putRaw({reinterpret_cast<const byte *>("DNHR"), 4});
  header.putU8(2);
  header.putString("");
  header.putString("");
  header.putString("");
  header.putI64(0);
  header.putI64(0);

  const auto withStageAreas = [&](const i32 areaCount, const i32 blobLength) {
    ByteWriter w = header;
    w.putI32(1);
    w.putU32(1);
    w.putI64(0);
    w.putI32(0); // no keys
    w.putI32(0); // nothing packed
    w.putI32(areaCount);
    w.putString("area");
    w.putI32(blobLength);
    w.putRaw(noiseBytes(8));
    w.putI32(0); // user data
    return w.bytes();
  };
  CHECK_FALSE(ReplayFile::parse(withStageAreas(-1, 4)).has_value());
  CHECK_FALSE(ReplayFile::parse(withStageAreas(ReplayFile::MAX_AREAS_PER_STAGE + 1, 4)).has_value());
  CHECK_FALSE(ReplayFile::parse(withStageAreas(1, -1)).has_value());
  CHECK_FALSE(ReplayFile::parse(withStageAreas(1, ReplayFile::MAX_BLOB_BYTES + 1)).has_value());
  CHECK_FALSE(ReplayFile::parse(withStageAreas(1, 1000)).has_value()); // more bytes than the file has
  CHECK(ReplayFile::parse(withStageAreas(1, 8)).has_value());

  ByteWriter noStages = header;
  noStages.putI32(0);
  ByteWriter bigUserData = noStages;
  bigUserData.putI32(ReplayFile::MAX_BLOB_BYTES + 1);
  CHECK_FALSE(ReplayFile::parse(bigUserData.bytes()).has_value());
  ByteWriter shortUserData = noStages;
  shortUserData.putI32(50);
  CHECK_FALSE(ReplayFile::parse(shortUserData.bytes()).has_value());
}

TEST_CASE("replay file: a version 2 file reads with no starting states") {
  const ReplayFile original = sample();
  const Option<ReplayFile> back = ReplayFile::parse(asVersion2(original));
  REQUIRE(back.has_value());
  CHECK_FALSE(back->stages[1].start.has_value());
  CHECK(back->stages[1].startAreas.empty());
  CHECK(back->stages[1].commonData == original.stages[1].commonData);
  CHECK(back->stages[1].programs == original.stages[1].programs);
}

TEST_CASE("replay file: the score earned in a stage leaves out what was carried in") {
  StageReplay stage;
  stage.score = 1500;
  CHECK(stage.earnedScore() == 1500);
  stage.start = StageState{.score = 1000};
  CHECK(stage.earnedScore() == 500);
}
