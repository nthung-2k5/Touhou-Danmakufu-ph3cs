#include "ScriptCore/CommonData.hpp"

#include "Core/Log.hpp"
#include "ScriptCore/BinaryIO.hpp"

#include <cmath>
#include <fstream>

using namespace danmakufu;

namespace {
constexpr u32 MAGIC = 0x43484E44; // "DNHC" little-endian
// Written as version 1 (numbers are doubles here). Version 2 is what the C# host writes: it adds exact numbers, which are read here
// as the nearest double.
constexpr i32 VERSION = 1;
constexpr i32 EXACT_NUMBERS_VERSION = 2;
constexpr int MAX_DEPTH = 32;

enum class Tag : u8 { Number, Bool, Text, Array, Integer, Unsigned, Decimal };

// A .NET decimal as BinaryWriter writes it (the low, middle and high 32 bits of the 96-bit whole number, then the flags: the scale
// in bits 16-23, the sign in bit 31), as the nearest double
double readDecimal(ByteReader &in) {
  const u32 low = in.getU32();
  const u32 middle = in.getU32();
  const u32 high = in.getU32();
  const u32 flags = in.getU32();
  const u32 scale = (flags >> 16) & 0xFF;
  if (scale > 28) throw FormatError("bad decimal scale");
  const double whole = static_cast<double>(high) * 18446744073709551616.0 + static_cast<double>(middle) * 4294967296.0 + low;
  const double value = whole / std::pow(10.0, static_cast<double>(scale));
  return (flags & 0x80000000u) != 0 ? -value : value;
}

void writeValue(ByteWriter &out, const CommonValue &value) {
  struct Visitor {
    ByteWriter &out;
    void operator()(const double number) const {
      out.putU8(static_cast<u8>(Tag::Number));
      out.putF64(number);
    }
    void operator()(const bool flag) const {
      out.putU8(static_cast<u8>(Tag::Bool));
      out.putBool(flag);
    }
    void operator()(const String &text) const {
      out.putU8(static_cast<u8>(Tag::Text));
      out.putString(text);
    }
    void operator()(const Vec<CommonValue> &items) const {
      out.putU8(static_cast<u8>(Tag::Array));
      out.putI32(static_cast<i32>(items.size()));
      for (const CommonValue &item : items) writeValue(out, item);
    }
  };
  std::visit(Visitor{out}, value.value);
}

CommonValue readValue(ByteReader &in, const int depth = 0) {
  if (depth > MAX_DEPTH) throw FormatError("nested too deeply");

  switch (static_cast<Tag>(in.getU8())) {
  case Tag::Number:
    return in.getF64();
  case Tag::Integer:
    return static_cast<double>(in.getI64());
  case Tag::Unsigned:
    return static_cast<double>(static_cast<u64>(in.getI64()));
  case Tag::Decimal:
    return readDecimal(in);
  case Tag::Bool:
    return in.getBool();
  case Tag::Text:
    return in.getString();
  case Tag::Array: {
    const i32 length = in.getI32();
    if (length < 0 || static_cast<usize>(length) > in.remaining()) throw FormatError("array longer than the file");

    Vec<CommonValue> items;
    items.reserve(static_cast<usize>(length));
    for (i32 i = 0; i < length; ++i) items.push_back(readValue(in, depth + 1));
    return items;
  }
  }
  throw FormatError("unknown value tag");
}
} // namespace

void CommonData::set(const Str key, CommonValue value, const Str area) {
  mAreas[String{area}].insert_or_assign(String{key}, MOVE(value));
}

const CommonValue *CommonData::find(const Str key, const Str area) const {
  const auto areaIt = mAreas.find(area);
  if (areaIt == mAreas.end()) return nullptr;

  const auto it = areaIt->second.find(key);
  return it == areaIt->second.end() ? nullptr : &it->second;
}

double CommonData::getNumber(const Str key, const double fallback, const Str area) const {
  const CommonValue *value = find(key, area);
  if (const auto *number = value ? std::get_if<double>(&value->value) : nullptr) return *number;
  return fallback;
}

bool CommonData::getBool(const Str key, const bool fallback, const Str area) const {
  const CommonValue *value = find(key, area);
  if (const auto *flag = value ? std::get_if<bool>(&value->value) : nullptr) return *flag;
  return fallback;
}

String CommonData::getString(const Str key, const String &fallback, const Str area) const {
  const CommonValue *value = find(key, area);
  if (const auto *text = value ? std::get_if<String>(&value->value) : nullptr) return *text;
  return fallback;
}

bool CommonData::remove(const Str key, const Str area) {
  const auto areaIt = mAreas.find(area);
  if (areaIt == mAreas.end()) return false;

  const auto it = areaIt->second.find(key);
  if (it == areaIt->second.end()) return false;
  areaIt->second.erase(it);
  return true;
}

Vec<String> CommonData::keys(const Str area) const {
  Vec<String> result;
  if (const auto areaIt = mAreas.find(area); areaIt != mAreas.end()) {
    for (const auto &[key, value] : areaIt->second) result.push_back(key);
  }
  return result;
}

Vec<String> CommonData::areaNames() const {
  Vec<String> result;
  for (const auto &[name, area] : mAreas) result.push_back(name);
  return result;
}

Vec<byte> CommonData::serialize(const Str area) const {
  ByteWriter out;
  out.putU32(MAGIC);
  out.putI32(VERSION);

  const auto areaIt = mAreas.find(area);
  out.putI32(areaIt == mAreas.end() ? 0 : static_cast<i32>(areaIt->second.size()));
  if (areaIt != mAreas.end()) {
    for (const auto &[key, value] : areaIt->second) {
      out.putString(key);
      writeValue(out, value);
    }
  }
  return out.bytes();
}

bool CommonData::parse(const ReadOnlySpan<byte> data, const Str area) {
  try {
    ByteReader in{data};
    if (in.getU32() != MAGIC) return false;
    if (const i32 version = in.getI32(); version != VERSION && version != EXACT_NUMBERS_VERSION) return false;

    const i32 count = in.getI32();
    Area loaded;
    for (i32 i = 0; i < count; ++i) {
      String key = in.getString();
      loaded.insert_or_assign(MOVE(key), readValue(in));
    }

    mAreas.insert_or_assign(String{area}, MOVE(loaded));
    return true;
  } catch (const FormatError &) {
    return false;
  }
}

bool CommonData::save(const path_t &file, const Str area) const {
  std::error_code ec;
  if (const path_t directory = fs::absolute(file, ec).parent_path(); !ec && !directory.empty()) {
    fs::create_directories(directory, ec);
  }

  const Vec<byte> data = serialize(area);
  std::ofstream out{file, std::ios::binary | std::ios::trunc};
  out.write(reinterpret_cast<const char *>(data.data()), static_cast<std::streamsize>(data.size()));
  out.flush();
  if (!out) {
    DNH_LOG_ERROR("CommonData: could not write [{}]", file.generic_string());
    return false;
  }
  return true;
}

bool CommonData::load(const path_t &file, const Str area) {
  std::ifstream in{file, std::ios::binary};
  if (!in) return false;

  const Vec<byte> data{std::istreambuf_iterator<char>{in}, std::istreambuf_iterator<char>{}};
  return parse(data, area);
}
