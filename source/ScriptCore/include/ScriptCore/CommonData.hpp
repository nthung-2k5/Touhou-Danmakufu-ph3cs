#pragma once

#include <map>
#include <variant>

namespace danmakufu {
// A number, a bool, a string, or an array of those. Numbers are doubles whatever they were set from, like the old engine's one
// number type.
struct CommonValue {
  std::variant<double, bool, String, Vec<CommonValue>> value;

  CommonValue() : value{0.0} {}
  CommonValue(const double number) : value{number} {}
  CommonValue(const bool flag) : value{flag} {}
  CommonValue(String text) : value{MOVE(text)} {}
  CommonValue(const char *text) : value{String{text}} {}
  CommonValue(Vec<CommonValue> items) : value{MOVE(items)} {}

  bool operator==(const CommonValue &) const = default;
};

//****************************************************************************
// CommonData
//	Named values that outlive a script - the old SetCommonData / GetAreaCommonData family. Values live in areas ("default"
//	unless named); every script in the process sees the same data, so a package script can hand things to its stages. An area
//	can be saved to and loaded from a file.
//
//	The file is this engine's own ("DNHC" header, a version and tagged values), in .NET BinaryWriter's number/string format. It is
//	written as version 1; version 2, the C# host's, also loads: its exact numbers (64-bit integers, decimals) come in as the nearest double.
//	Keys are written in ordinal byte order so a given area always produces the same file.
//****************************************************************************
class CommonData {
public:
  static constexpr Str DEFAULT_AREA = "default";

  void set(Str key, CommonValue value, Str area = DEFAULT_AREA);

  // The value of `key`, or nothing if it is missing.
  [[nodiscard]] const CommonValue *find(Str key, Str area = DEFAULT_AREA) const;

  // Typed reads: the fallback when the key is missing or holds another type.
  [[nodiscard]] double getNumber(Str key, double fallback, Str area = DEFAULT_AREA) const;
  [[nodiscard]] bool getBool(Str key, bool fallback, Str area = DEFAULT_AREA) const;
  [[nodiscard]] String getString(Str key, const String &fallback, Str area = DEFAULT_AREA) const;

  [[nodiscard]] bool contains(Str key, Str area = DEFAULT_AREA) const { return find(key, area) != nullptr; }
  bool remove(Str key, Str area = DEFAULT_AREA);
  [[nodiscard]] bool containsArea(Str area) const { return mAreas.contains(String{area}); }

  // Every key of the area, in ordinal order (empty when there is no such area).
  [[nodiscard]] Vec<String> keys(Str area = DEFAULT_AREA) const;
  [[nodiscard]] Vec<String> areaNames() const;

  void clearArea(Str area) { mAreas.erase(String{area}); }
  void clearAll() { mAreas.clear(); }

  // Writes the area to `file` (creating the folder). False, with the reason logged, if that failed.
  [[nodiscard]] bool save(const path_t &file, Str area = DEFAULT_AREA) const;

  // Replaces the area with the contents of `file`; false (and the area untouched) if it is missing or not valid.
  [[nodiscard]] bool load(const path_t &file, Str area = DEFAULT_AREA);

  [[nodiscard]] Vec<byte> serialize(Str area = DEFAULT_AREA) const;
  [[nodiscard]] bool parse(ReadOnlySpan<byte> data, Str area = DEFAULT_AREA);

private:
  using Area = std::map<String, CommonValue, std::less<>>; // sorted by key bytes: that is the file's order

  std::map<String, Area, std::less<>> mAreas;
};
} // namespace danmakufu
