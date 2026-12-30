#include "danmakufu/script_core/ReplayFile.hpp"

#include "danmakufu/core/Log.hpp"
#include "danmakufu/script_core/BinaryIO.hpp"
#include "danmakufu/script_core/Deflate.hpp"

#include <ctime>
#include <format>
#include <fstream>

using namespace danmakufu;

namespace {
constexpr Str MAGIC = "DNHR";
constexpr u8 VERSION = 3; // 1 had no common data and no user data, 2 no starting states

// .NET ticks (100 ns) of 1970-01-01 00:00:00
constexpr i64 UNIX_EPOCH_TICKS = 621355968000000000LL;
constexpr i64 TICKS_PER_SECOND = 10000000LL;

// Days since 1970-01-01 of a civil date (proleptic Gregorian), after Howard Hinnant's algorithm.
i64 daysFromCivil(i64 year, const int month, const int day) {
  year -= month <= 2;
  const i64 era = (year >= 0 ? year : year - 399) / 400;
  const auto yearOfEra = static_cast<unsigned>(year - era * 400);
  const unsigned dayOfYear = (153U * static_cast<unsigned>(month + (month > 2 ? -3 : 9)) + 2U) / 5U + static_cast<unsigned>(day) - 1U;
  const unsigned dayOfEra = yearOfEra * 365U + yearOfEra / 4U - yearOfEra / 100U + dayOfYear;
  return era * 146097 + static_cast<i64>(dayOfEra) - 719468;
}

// The civil date of a day count since 1970-01-01, the inverse of daysFromCivil.
void civilFromDays(i64 days, i64 &year, int &month, int &day) {
  days += 719468;
  const i64 era = (days >= 0 ? days : days - 146096) / 146097;
  const auto dayOfEra = static_cast<unsigned>(days - era * 146097);
  const unsigned yearOfEra = (dayOfEra - dayOfEra / 1460 + dayOfEra / 36524 - dayOfEra / 146096) / 365;
  year = static_cast<i64>(yearOfEra) + era * 400;
  const unsigned dayOfYear = dayOfEra - (365 * yearOfEra + yearOfEra / 4 - yearOfEra / 100);
  const unsigned monthIndex = (5 * dayOfYear + 2) / 153;
  day = static_cast<int>(dayOfYear - (153 * monthIndex + 2) / 5 + 1);
  month = static_cast<int>(monthIndex < 10 ? monthIndex + 3 : monthIndex - 9);
  if (month <= 2) ++year;
}

std::tm localTime(const std::time_t time) {
  std::tm out{};
#ifdef _WIN32
  localtime_s(&out, &time);
#else
  localtime_r(&time, &out);
#endif
  return out;
}
// Common data areas: how many, then each one's name, length and bytes
void putAreas(ByteWriter &out, const std::map<String, String> &areas) {
  out.putI32(static_cast<i32>(areas.size()));
  for (const auto &[name, blob] : areas) {
    out.putString(name);
    out.putI32(static_cast<i32>(blob.size()));
    out.putRaw({reinterpret_cast<const byte *>(blob.data()), blob.size()});
  }
}

// False if what the file claims cannot be true
[[nodiscard]] bool getAreas(ByteReader &in, std::map<String, String> &areas) {
  const i32 count = in.getI32();
  if (count < 0 || count > ReplayFile::MAX_AREAS_PER_STAGE) return false;
  for (i32 i = 0; i < count; ++i) {
    String name = in.getString();
    const i32 length = in.getI32();
    if (length < 0 || length > ReplayFile::MAX_BLOB_BYTES || static_cast<usize>(length) > in.remaining()) return false;
    const ReadOnlySpan<byte> blob = in.getRaw(static_cast<usize>(length));
    areas[MOVE(name)] = String{reinterpret_cast<const char *>(blob.data()), blob.size()};
  }
  return true;
}

void putOptional(ByteWriter &out, const Option<double> &value) {
  out.putBool(value.has_value());
  if (value) out.putF64(*value);
}

Option<double> getOptional(ByteReader &in) {
  if (!in.getBool()) return {};
  return in.getF64();
}
} // namespace

i64 ReplayFile::nowTicks() {
  const std::time_t now = std::time(nullptr);
  const std::tm local = localTime(now);

  const i64 days = daysFromCivil(local.tm_year + 1900, local.tm_mon + 1, local.tm_mday);
  const i64 seconds = days * 86400 + local.tm_hour * 3600 + local.tm_min * 60 + local.tm_sec;
  return UNIX_EPOCH_TICKS + seconds * TICKS_PER_SECOND;
}

String ReplayFile::formatTicks(const i64 ticks) {
  const i64 total = (ticks - UNIX_EPOCH_TICKS) / TICKS_PER_SECOND;
  i64 days = total / 86400;
  i64 secondsOfDay = total % 86400;
  if (secondsOfDay < 0) {
    secondsOfDay += 86400;
    --days;
  }

  i64 year = 0;
  int month = 0;
  int day = 0;
  civilFromDays(days, year, month, day);
  return std::format("{:04}/{:02}/{:02} {:02}:{:02}", year, month, day, secondsOfDay / 3600, secondsOfDay % 3600 / 60);
}

Vec<byte> ReplayFile::serialize() const {
  ByteWriter out;
  out.putRaw({reinterpret_cast<const byte *>(MAGIC.data()), MAGIC.size()});
  out.putU8(VERSION);
  out.putString(userName);
  out.putString(playerName);
  out.putString(comment);
  out.putI64(dateTicks);
  out.putI64(totalScore);

  out.putI32(static_cast<i32>(stages.size()));
  for (const StageReplay &stage : stages) {
    out.putU32(stage.seed);
    out.putI64(stage.score);
    out.putI32(static_cast<i32>(stage.keys.size()));

    // The key words are mostly repeats: deflate them
    ByteWriter words;
    for (const u32 key : stage.keys) words.putU32(key);
    const Vec<byte> packed = deflateRaw(words.bytes());
    out.putI32(static_cast<i32>(packed.size()));
    out.putRaw(packed);

    putAreas(out, stage.commonData);
  }

  out.putI32(static_cast<i32>(userData.size()));
  out.putRaw({reinterpret_cast<const byte *>(userData.data()), userData.size()});

  // The bullet program records, one a stage, after everything else: a file written before them simply ends here.
  for (const StageReplay &stage : stages) {
    out.putI32(stage.programs ? static_cast<i32>(stage.programs->size()) : -1); // -1: none (recorded without programs)
    if (stage.programs) out.putRaw({reinterpret_cast<const byte *>(stage.programs->data()), stage.programs->size()});
  }

  // What each stage started with: the state carried over, if any, and the common data areas
  for (const StageReplay &stage : stages) {
    out.putBool(stage.start.has_value());
    if (stage.start) {
      out.putI64(stage.start->score);
      out.putI64(stage.start->graze);
      out.putI64(stage.start->point);
      out.putF64(stage.start->life);
      out.putF64(stage.start->spell);
      out.putF64(stage.start->power);
      out.putI32(stage.start->deathbombFrames);
      putOptional(out, stage.start->x);
      putOptional(out, stage.start->y);
    }
    putAreas(out, stage.startAreas);
  }
  return out.bytes();
}

Option<ReplayFile> ReplayFile::parse(const ReadOnlySpan<byte> data) {
  try {
    ByteReader in{data};

    const ReadOnlySpan<byte> magic = in.getRaw(MAGIC.size());
    if (!std::equal(magic.begin(), magic.end(), MAGIC.begin(), [](const byte a, const char b) { return a == static_cast<byte>(b); })) {
      return {};
    }
    const u8 version = in.getU8();
    if (version < 1 || version > VERSION) return {};

    ReplayFile file;
    file.userName = in.getString();
    file.playerName = in.getString();
    file.comment = in.getString();
    file.dateTicks = in.getI64();
    file.totalScore = in.getI64();

    // The counts come straight from the file: check them before they size an allocation.
    const i32 stageCount = in.getI32();
    if (stageCount < 0 || stageCount > MAX_STAGES) return {};

    for (i32 i = 0; i < stageCount; ++i) {
      StageReplay stage;
      stage.seed = in.getU32();
      stage.score = in.getI64();

      const i32 keyCount = in.getI32();
      const i32 packedLength = in.getI32();
      if (keyCount < 0 || keyCount > MAX_FRAMES_PER_STAGE || packedLength < 0 ||
          static_cast<usize>(packedLength) > in.remaining()) {
        return {};
      }

      const ReadOnlySpan<byte> packed = in.getRaw(static_cast<usize>(packedLength));
      const Option<Vec<byte>> words = inflateRaw(packed, static_cast<usize>(keyCount) * sizeof(u32));
      if (!words) return {};

      ByteReader wordReader{*words};
      stage.keys.reserve(static_cast<usize>(keyCount));
      for (i32 k = 0; k < keyCount; ++k) stage.keys.push_back(wordReader.getU32());

      if (version >= 2 && !getAreas(in, stage.commonData)) return {};

      file.stages.push_back(MOVE(stage));
    }

    if (version >= 2) {
      const i32 length = in.getI32();
      if (length < 0 || length > MAX_BLOB_BYTES || static_cast<usize>(length) > in.remaining()) return {};
      const ReadOnlySpan<byte> blob = in.getRaw(static_cast<usize>(length));
      file.userData.assign(reinterpret_cast<const char *>(blob.data()), blob.size());

      // Bullet program records, when the file has them (it was written since they exist; from version 3 on it always has)
      if (version >= 3 || in.remaining() > 0) {
        for (StageReplay &stage : file.stages) {
          const i32 length = in.getI32();
          if (length < -1 || length > MAX_BLOB_BYTES || (length > 0 && static_cast<usize>(length) > in.remaining())) return {};
          if (length >= 0) {
            const ReadOnlySpan<byte> blob = in.getRaw(static_cast<usize>(length));
            stage.programs = String{reinterpret_cast<const char *>(blob.data()), blob.size()};
          }
        }
      }
    }

    if (version >= 3) {
      for (StageReplay &stage : file.stages) {
        if (in.getBool()) {
          StageState start;
          start.score = in.getI64();
          start.graze = in.getI64();
          start.point = in.getI64();
          start.life = in.getF64();
          start.spell = in.getF64();
          start.power = in.getF64();
          start.deathbombFrames = in.getI32();
          start.x = getOptional(in);
          start.y = getOptional(in);
          stage.start = start;
        }
        if (!getAreas(in, stage.startAreas)) return {};
      }
    }
    return file;
  } catch (const FormatError &) {
    return {};
  }
}

bool ReplayFile::save(const path_t &file) const {
  std::error_code ec;
  if (const path_t directory = fs::absolute(file, ec).parent_path(); !ec && !directory.empty()) {
    fs::create_directories(directory, ec);
  }

  const Vec<byte> data = serialize();
  std::ofstream out{file, std::ios::binary | std::ios::trunc};
  out.write(reinterpret_cast<const char *>(data.data()), static_cast<std::streamsize>(data.size()));
  out.flush();
  if (!out) {
    DNH_LOG_ERROR("ReplayFile: could not write [{}]", file.generic_string());
    return false;
  }
  return true;
}

Option<ReplayFile> ReplayFile::load(const path_t &file) {
  std::ifstream in{file, std::ios::binary};
  if (!in) return {};

  const Vec<byte> data{std::istreambuf_iterator<char>{in}, std::istreambuf_iterator<char>{}};
  Option<ReplayFile> replay = parse(data);
  if (replay) replay->path = file.generic_string();
  return replay;
}

String ReplayStore::pathOf(const int index) const { return std::format("{}{}_replay{:02}.rpy", DIRECTORY, mName, index); }

Option<ReplayFile> ReplayStore::load(const int index) const {
  const String path = pathOf(index);
  std::error_code ec;
  if (!fs::exists(path, ec)) return {};

  Option<ReplayFile> file = ReplayFile::load(path);
  if (file) file->index = index;
  return file;
}

Vec<ReplayFile> ReplayStore::loadAll() const {
  Vec<ReplayFile> list;
  for (int i = FIRST_INDEX; i <= LAST_INDEX; ++i) {
    if (Option<ReplayFile> file = load(i)) list.push_back(MOVE(*file));
  }
  return list;
}

bool ReplayStore::save(ReplayFile &file, const int index) const {
  file.index = index;
  return file.save(pathOf(index));
}
