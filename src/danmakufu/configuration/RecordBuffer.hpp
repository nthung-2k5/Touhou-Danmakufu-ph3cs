#pragma once

#include "danmakufu/core/Functional.hpp"
#include "danmakufu/core/Memory.hpp"

#include "danmakufu/core/IO.hpp"
#include "danmakufu/core/Stream.hpp"

namespace danmakufu {
class RecordBuffer;

class RecordEntry final {
public:
  RecordEntry() = default;

  RecordEntry(const RecordEntry &other) : mKey{other.mKey}, mStream{MOVE(other.mStream.clone())} {}

  RecordEntry(RecordEntry &&) = default;
  ~RecordEntry() = default;

  friend void swap(RecordEntry &first, RecordEntry &second) noexcept {
    using std::swap;
    swap(first.mKey, second.mKey);
    swap(first.mStream, second.mStream);
  }

  RecordEntry &operator=(RecordEntry other) {
    swap(*this, other);
    return *this;
  }

private:
  friend RecordBuffer;

  String mKey;
  MemoryStream mStream;

  void writeEntryRecord(BinaryWriter &writer) const;
  void readEntryRecord(BinaryReader &reader);

public:
  void setKey(const String &key) { mKey = key; }

  String &getKey() { return mKey; }

  MemoryStream &getStreamRef() { return mStream; }

  const MemoryStream &getStreamRef() const { return mStream; }
};

class RecordBuffer {
public:
  static constexpr ReadOnlySpan<char, 8> HEADER{"DNHCNFG\0", 8};

private:
  HashMap<String, RecordEntry> mEntryMap;

public:
  RecordBuffer();

  void clear();

  size_t getEntryCount() const { return mEntryMap.size(); }

  Option<Ref<RecordEntry>> getEntry(const String &key);
  Option<ConstRef<RecordEntry>> getEntry(const String &key) const;

  bool exists(const String &key) const;
  Vec<String> getKeyList() const;

  void write(BinaryWriter &writer);
  void read(BinaryReader &reader);

  bool writeToFile(const path_t &path, uint32_t version);
  bool readFromFile(const path_t &path, uint32_t version);

  size_t getEntrySize(const String &key);

  // --------------------------------------------------------------------------------
  // Record get

  bool getRecord(const String &key, Span<byte> buf);

  template <typename T> bool getRecord(const String &key, T &data) {
    return getRecord(key, memory::asWritableBytes(data));
  }

  template <typename T>
    requires std::is_default_constructible_v<T>
  Option<T> getRecordAs(const String &key) {
    if (T res{}; getRecord(key, res)) return res;
    return {};
  }

  template <typename T> T getRecordOr(const String &key, T def) {
    getRecord(key, def);
    return MOVE(def);
  }

  // --------------------------------------------------------------------------------

  Option<bool> getRecordAsBoolean(const String &key) { return getRecordAs<bool>(key); }

  Option<int> getRecordAsInteger(const String &key) { return getRecordAs<int>(key); }

  Option<float> getRecordAsFloat(const String &key) { return getRecordAs<float>(key); }

  Option<double> getRecordAsDouble(const String &key) { return getRecordAs<double>(key); }

  bool getRecordAsBoolean(const String &key, const bool def) { return getRecordOr(key, def); }

  int getRecordAsInteger(const String &key, const int def) { return getRecordOr(key, def); }

  float getRecordAsFloat(const String &key, const float def) { return getRecordOr(key, def); }

  double getRecordAsDouble(const String &key, const double def) { return getRecordOr(key, def); }

  Option<String> getRecordAsString(const String &key);

  String getRecordAsString(const String &key, String def) {
    if (auto res = getRecordAsString(key)) return MOVE(*res);
    return MOVE(def);
  }

  Option<RecordBuffer> getRecordAsRecordBuffer(const String &key);
  Option<MemoryStream> getRecordAsByteBuffer(const String &key);

  // --------------------------------------------------------------------------------
  // Record set

  void setRecord(const String &key, ReadOnlySpan<byte> buf);

  template <memory::unmanaged T> void setRecord(const String &key, const T &data) {
    // asBytes() of a scalar is a fixed-extent span, which is itself "unmanaged": passed on as it is, it would
    // match this template again (T = the span) and recurse forever. A dynamic-extent span picks the overload above.
    setRecord(key, ReadOnlySpan<byte>{memory::asBytes(data)});
  }

  void setRecordAsString(const String &key, const String &data) { setRecord(key, memory::asBytes(data)); }

  void setRecordAsRecordBuffer(const String &key, RecordBuffer &record);
  void setRecordAsByteBuffer(const String &key, MemoryStream &&buffer);
};
} // namespace danmakufu
