#include "RecordBuffer.hpp"

//*******************************************************************
// RecordEntry
//*******************************************************************
void RecordEntry::writeEntryRecord(BinaryWriter &writer) { writer << mKey << mStream.getBuffer(); }

void RecordEntry::readEntryRecord(BinaryReader &reader) {
  Vec<char> buffer;
  reader >> mKey >> buffer;

  mStream = MemoryStream(buffer);
}

//*******************************************************************
// RecordBuffer
//*******************************************************************
RecordBuffer::RecordBuffer() {}

RecordBuffer::~RecordBuffer() { this->clear(); }

void RecordBuffer::clear() { mEntryMap.clear(); }

RecordEntry *RecordBuffer::getEntry(const String &key) {
  const auto itr = mEntryMap.find(key);
  if (itr != mEntryMap.end()) return &itr->second;
  return nullptr;
}

const RecordEntry *RecordBuffer::getEntry(const String &key) const {
  const auto itr = mEntryMap.find(key);
  if (itr != mEntryMap.cend()) return &itr->second;
  return nullptr;
}

bool RecordBuffer::exists(const String &key) const { return mEntryMap.contains(key); }

Vec<String> RecordBuffer::getKeyList() const {
  Vec<String> res;
  for (const auto &key : mEntryMap | views::keys)
    res.push_back(key);
  return res;
}

void RecordBuffer::write(BinaryWriter &writer) {
  writer << mEntryMap.size();

  for (auto &entry : mEntryMap | views::values) {
    entry.writeEntryRecord(writer);
  }
}

void RecordBuffer::read(BinaryReader &reader) {
  this->clear();

  decltype(mEntryMap.size()) countEntry = 0;
  reader >> countEntry;

  for ([[maybe_unused]] size_t _ : views::iota(0ULL, countEntry)) {
    RecordEntry entry;
    entry.readEntryRecord(reader);

    auto &key = entry.getKey();
    mEntryMap[key] = MOVE(entry);
  }
}

bool RecordBuffer::writeToFile(const path_t &path, const uint32_t version, const ReadOnlySpan<char> header) {
  FileOutputStream file{path};

  if (!file.isOpen()) return false;

  BinaryWriter writer{file};
  writer << header << version;

  write(writer);

  return true;
}

bool RecordBuffer::readFromFile(const path_t &path, const uint32_t version, const ReadOnlySpan<char> header) {
  FileInputStream file{path};

  if (!file.isOpen()) return false;

  if (file.getLength() < header.size() + sizeof(version)) return false;

  BinaryReader reader{file};

  const auto fHead = std::make_unique<char[]>(header.size());
  const Span<char> fHeadSpan{fHead.get(), header.size()};
  reader >> fHeadSpan;

  if (ranges::equal(header, fHeadSpan)) return false;

  uint32_t fVersion;
  reader >> fVersion;

  if (fVersion != version) return false;

  read(reader);
  return true;
}

size_t RecordBuffer::getEntrySize(const String &key) {
  const auto itr = mEntryMap.find(key);
  if (itr == mEntryMap.end()) return 0U;

  return itr->second.getStreamRef().getLength();
}

bool RecordBuffer::getRecord(const String &key, const Span<byte> buf) {
  const auto itr = mEntryMap.find(key);
  if (itr == mEntryMap.end()) return false;

  auto &buffer = itr->second.getStreamRef();
  buffer.seek(0);
  buffer.read(buf);

  return true;
}

Option<String> RecordBuffer::getRecordAsString(const String &key) {
  const auto itr = mEntryMap.find(key);
  if (itr == mEntryMap.end()) return None;

  auto &buffer = itr->second.getStreamRef();
  buffer.seek(0);

  String res;

  res.resize(buffer.getLength());
  if (!res.empty()) {
    buffer.read({reinterpret_cast<byte *>(res.data()), res.size()});
  }

  return MOVE(res);
}

Option<RecordBuffer> RecordBuffer::getRecordAsRecordBuffer(const String &key) {
  const auto itr = mEntryMap.find(key);
  if (itr == mEntryMap.end()) return {};

  auto &buffer = itr->second.getStreamRef();
  buffer.seek(0);

  BinaryReader reader{buffer};
  RecordBuffer res;
  res.read(reader);

  return MOVE(res);
}

Option<MemoryStream> RecordBuffer::getRecordAsByteBuffer(const String &key) {
  const auto itr = mEntryMap.find(key);
  if (itr == mEntryMap.end()) return None;

  auto &buffer = itr->second.getStreamRef();
  buffer.seek(0);

  return MOVE(buffer);
}

void RecordBuffer::setRecord(const String &key, const ReadOnlySpan<byte> buf) {
  RecordEntry entry;
  entry.setKey(key);

  auto &buffer = entry.getStreamRef();
  buffer.setLength(buf.size());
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
