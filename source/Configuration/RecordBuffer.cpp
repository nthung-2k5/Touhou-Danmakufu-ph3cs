#include "RecordBuffer.hpp"

#include <Core/Memory.hpp>

//*******************************************************************
// RecordEntry
//*******************************************************************
void RecordEntry::writeEntryRecord(BinaryWriter &writer) const { writer << mKey << mStream.getBuffer(); }

void RecordEntry::readEntryRecord(BinaryReader &reader) {
  Vec<byte> buffer;
  reader >> mKey >> buffer;

  mStream = MemoryStream(buffer);
}

//*******************************************************************
// RecordBuffer
//*******************************************************************
RecordBuffer::RecordBuffer() = default;

void RecordBuffer::clear() { mEntryMap.clear(); }

Option<Ref<RecordEntry>> RecordBuffer::getEntry(const String &key) { return findOptional(mEntryMap, key); }

Option<Ref<const RecordEntry>> RecordBuffer::getEntry(const String &key) const { return findOptional(mEntryMap, key); }

bool RecordBuffer::exists(const String &key) const { return mEntryMap.contains(key); }

Vec<String> RecordBuffer::getKeyList() const {
  Vec<String> res;
  for (const auto &key : mEntryMap | views::keys) {
    res.push_back(key);
  }
  return res;
}

void RecordBuffer::write(BinaryWriter &writer) {
  writer.writeLEB128(mEntryMap.size());

  for (auto &entry : mEntryMap | views::values) {
    entry.writeEntryRecord(writer);
  }
}

void RecordBuffer::read(BinaryReader &reader) {
  this->clear();

  for (auto countEntry = reader.readLEB128(); size_t i : views::iota(0ULL, countEntry)) {
    RecordEntry entry;
    entry.readEntryRecord(reader);

    auto key = entry.getKey();
    mEntryMap.insert_or_assign(key, MOVE(entry));
  }
}

bool RecordBuffer::writeToFile(const path_t &path, const uint32_t version) {
  FileOutputStream file{path};

  if (!file.isOpen()) return false;

  BinaryWriter writer{file};
  writer << HEADER << version;

  write(writer);

  return true;
}

bool RecordBuffer::readFromFile(const path_t &path, const uint32_t version) {
  FileInputStream file{path};

  if (!file.isOpen()) return false;

  if (file.length() < HEADER.size() + sizeof(version)) return false;

  BinaryReader reader{file};

  Array<char, HEADER.size()> header;
  reader >> header;

  if (!ranges::equal(HEADER, header)) return false;

  if (reader.read<uint32_t>() != version) return false;

  read(reader);
  return true;
}

size_t RecordBuffer::getEntrySize(const String &key) {
  return findOptional(mEntryMap, key)
      .transform([](const RecordEntry &entry) { return entry.getStreamRef().length(); })
      .value_or(0U);
}

bool RecordBuffer::getRecord(const String &key, const Span<byte> buf) {
  if (const auto entry = findOptional(mEntryMap, key)) {
    auto &buffer = entry->get().mStream;
    buffer.seek(0);
    buffer.read(buf);

    return true;
  }
  return false;
}

Option<String> RecordBuffer::getRecordAsString(const String &key) {
  return findOptional(mEntryMap, key).transform([](RecordEntry &entry) {
    auto &buffer = entry.mStream;
    buffer.seek(0);

    String res;

    res.resize(buffer.length());
    if (!res.empty()) {
      buffer.read(memory::asWritableBytes(res));
    }

    return res;
  });
}

Option<RecordBuffer> RecordBuffer::getRecordAsRecordBuffer(const String &key) {
  return findOptional(mEntryMap, key).transform([](RecordEntry &entry) {
    auto &buffer = entry.mStream;
    buffer.seek(0);

    BinaryReader reader{buffer};
    RecordBuffer res;
    res.read(reader);

    return res;
  });
}

Option<MemoryStream> RecordBuffer::getRecordAsByteBuffer(const String &key) {
  return findOptional(mEntryMap, key).transform([](const RecordEntry &entry) { return entry.mStream; });
}

void RecordBuffer::setRecord(const String &key, const ReadOnlySpan<byte> buf) {
  RecordEntry entry;
  entry.setKey(key);

  auto &buffer = entry.getStreamRef();
  buffer.length(buf.size());
  buffer.write(buf);

  mEntryMap[key] = MOVE(entry);
}

void RecordBuffer::setRecordAsRecordBuffer(const String &key, RecordBuffer &record) {
  RecordEntry entry;
  entry.setKey(key);

  BinaryWriter writer{entry.getStreamRef()};
  record.write(writer);

  mEntryMap[key] = MOVE(entry);
}

void RecordBuffer::setRecordAsByteBuffer(const String &key, MemoryStream &&buffer) {
  RecordEntry entry;
  entry.setKey(key);

  entry.mStream = MOVE(buffer);
  mEntryMap[key] = MOVE(entry);
}
