#pragma once

#include "Std.hpp"

enum class SeekOrigin { Begin, Current, End };

// --- Base Stream Interface ---

class Stream {
public:
  virtual ~Stream() = default;

  Stream() = default;
  Stream(Stream &&) = default;
  Stream &operator=(Stream &&) = default;
  Stream(const Stream &) = delete;
  Stream &operator=(const Stream &) = delete;

  // Core abstract methods
  virtual int64_t getPosition() = 0;
  virtual void setPosition(int64_t position) = 0;
  virtual int64_t getLength() const = 0;
  virtual void setLength(int64_t length) = 0;
  virtual int64_t seek(int64_t offset, SeekOrigin origin = SeekOrigin::Begin) = 0;
  virtual void flush() = 0;

  // Core read/write via span
  virtual size_t read(Span<byte> buffer) = 0;
  virtual size_t write(ReadOnlySpan<byte> buffer) = 0;

  // Convenience methods with default implementations
  virtual int readByte() {
    byte c;
    if (read(Span<byte>(&c, 1)) == 1) {
      return c;
    }
    return -1; // -1 indicates End of Stream
  }

  virtual void writeByte(byte value) { write(ReadOnlySpan<byte>(&value, 1)); }

  virtual void copyTo(Stream &destination) {
    Vec<byte> buffer(8192); // 8KB chunks
    size_t bytesRead;
    while ((bytesRead = read(buffer) > 0)) {
      destination.write(buffer);
    }
  }
};

// --- Memory Stream ---

class MemoryStream : public Stream {
  Vec<char> mBuffer;
  int64_t mPosition = 0;

public:
  MemoryStream() = default;

  explicit MemoryStream(Vec<char> initialBuffer) : mBuffer(std::move(initialBuffer)) {}

  MemoryStream(MemoryStream &&) = default;
  MemoryStream &operator=(MemoryStream &&) = default;

  MemoryStream clone() const { return MemoryStream(mBuffer); }

  Vec<char> toArray() const { return mBuffer; }

  // Returns a read-only view of the internal buffer without copying
  ReadOnlySpan<char> getBuffer() const { return mBuffer; }

  // Returns a mutable view of the internal buffer without copying
  Span<char> getBuffer() { return mBuffer; }

  int64_t getPosition() override { return mPosition; }

  void setPosition(const int64_t position) override {
    if (position < 0 || position > static_cast<int64_t>(mBuffer.size())) {
      throw std::out_of_range("Position out of bounds");
    }
    mPosition = position;
  }

  int64_t getLength() const override { return mBuffer.size(); }

  void setLength(const int64_t length) override {
    if (length < 0) throw std::invalid_argument("Length cannot be negative");
    mBuffer.resize(static_cast<size_t>(length));
    if (mPosition > length) mPosition = length;
  }

  int64_t seek(const int64_t offset, const SeekOrigin origin = SeekOrigin::Begin) override {
    int64_t newPos = 0;
    switch (origin) {
    case SeekOrigin::Begin:
      newPos = offset;
      break;
    case SeekOrigin::Current:
      newPos = mPosition + offset;
      break;
    case SeekOrigin::End:
      newPos = static_cast<int64_t>(mBuffer.size()) + offset;
      break;
    }
    setPosition(newPos);
    return mPosition;
  }

  void flush() override { /* No-op for memory */ }

  size_t read(Span<byte> buffer) override {
    if (mPosition >= static_cast<int64_t>(mBuffer.size())) return 0;

    const size_t available = mBuffer.size() - static_cast<size_t>(mPosition);
    const size_t bytesToRead = std::min(buffer.size(), available);

    ranges::copy_n(mBuffer.begin() + mPosition, bytesToRead, buffer.begin());
    mPosition += bytesToRead;
    return bytesToRead;
  }

  size_t write(ReadOnlySpan<byte> buffer) override {
    if (buffer.empty()) return 0;

    if (const size_t requiredSize = static_cast<size_t>(mPosition) + buffer.size(); requiredSize > mBuffer.size()) {
      mBuffer.resize(requiredSize);
    }

    ranges::copy(buffer, mBuffer.begin() + mPosition);
    mPosition += buffer.size();
    return buffer.size();
  }
};

// --- File Input Stream ---

class FileInputStream : public Stream {
  std::ifstream mStream;
  path_t mPath;

public:
  explicit FileInputStream(const path_t &path) : mPath(path) {
    mStream.open(mPath, std::ios::binary);
  }

  FileInputStream(FileInputStream &&) = default;
  FileInputStream &operator=(FileInputStream &&) = default;

  std::ifstream &baseStream() { return mStream; }

  const path_t &getName() const { return mPath; }

  int64_t getPosition() override { return mStream.tellg(); }

  bool isOpen() const { return mStream.is_open(); }

  void close() { mStream.close(); }

  void setPosition(const int64_t position) override { mStream.seekg(position, std::ios::beg); }

  int64_t getLength() const override { return static_cast<int64_t>(fs::file_size(mPath)); }

  void setLength(int64_t) override { throw std::logic_error("Cannot set length on a read-only stream"); }

  int64_t seek(const int64_t offset, const SeekOrigin origin = SeekOrigin::Begin) override {
    const auto dir = origin == SeekOrigin::Begin     ? std::ios::beg
                     : origin == SeekOrigin::Current ? std::ios::cur
                                                     : std::ios::end;
    mStream.seekg(offset, dir);
    return getPosition();
  }

  void flush() override { /* No-op for input stream */ }

  size_t read(Span<byte> buffer) override {
    if (!mStream) return 0;
    mStream.read(reinterpret_cast<char *>(buffer.data()), buffer.size());
    return static_cast<size_t>(mStream.gcount());
  }

  size_t write(ReadOnlySpan<byte>) override { throw std::logic_error("Cannot write to a read-only stream"); }
};

// --- File Output Stream ---

class FileOutputStream : public Stream {
  std::ofstream mStream;
  path_t mPath;

public:
  explicit FileOutputStream(const path_t &path, const bool append = false) : mPath(path) {
    const auto mode = std::ios::binary | (append ? std::ios::app : std::ios::trunc);
    mStream.open(mPath, mode);
  }

  FileOutputStream(FileOutputStream &&) = default;
  FileOutputStream &operator=(FileOutputStream &&) = default;

  std::ofstream &baseStream() { return mStream; }

  const path_t &getName() const { return mPath; }

  int64_t getPosition() override { return mStream.tellp(); }

  bool isOpen() const { return mStream.is_open(); }

  void close() { mStream.close(); }

  void setPosition(const int64_t position) override { mStream.seekp(position, std::ios::beg); }

  int64_t getLength() const override { return static_cast<int64_t>(fs::file_size(mPath)); }

  void setLength(const int64_t length) override {
    mStream.close();
    fs::resize_file(mPath, static_cast<uintmax_t>(length));
    mStream.open(mPath, std::ios::binary | std::ios::app); // Reopen safely
  }

  int64_t seek(const int64_t offset, const SeekOrigin origin = SeekOrigin::Begin) override {
    const auto dir = origin == SeekOrigin::Begin     ? std::ios::beg
                     : origin == SeekOrigin::Current ? std::ios::cur
                                                     : std::ios::end;
    mStream.seekp(offset, dir);
    return getPosition();
  }

  void flush() override {
    if (mStream) mStream.flush();
  }

  size_t read(Span<byte>) override { throw std::logic_error("Cannot read from a write-only stream"); }

  size_t write(const ReadOnlySpan<byte> buffer) override {
    if (!mStream) return 0;
    mStream.write(reinterpret_cast<const char *>(buffer.data()), buffer.size());
    return buffer.size();
  }
};

// --- Bidirectional File Stream ---

class FileStream : public Stream {
  std::fstream mStream;
  path_t mPath;

public:
  explicit FileStream(const path_t &path, bool truncate = false) : mPath(path) {
    auto mode = std::ios::binary | std::ios::in | std::ios::out;
    if (truncate) mode |= std::ios::trunc;

    mStream.open(mPath, mode);
    if (!mStream.is_open() && !truncate) {
      std::ofstream create(mPath); // Create if missing
      create.close();
      mStream.open(mPath, mode);
    }
  }

  FileStream(FileStream &&) = default;
  FileStream &operator=(FileStream &&) = default;

  std::fstream &baseStream() { return mStream; }

  const path_t &getName() const { return mPath; }

  int64_t getPosition() override { return mStream.tellg(); }

  bool isOpen() const { return mStream.is_open(); }

  void close() { mStream.close(); }

  void setPosition(const int64_t position) override {
    mStream.seekg(position, std::ios::beg);
    mStream.seekp(position, std::ios::beg);
  }

  int64_t getLength() const override { return static_cast<int64_t>(fs::file_size(mPath)); }

  void setLength(const int64_t length) override {
    mStream.close();
    fs::resize_file(mPath, static_cast<uintmax_t>(length));
    mStream.open(mPath, std::ios::binary | std::ios::in | std::ios::out);
  }

  int64_t seek(const int64_t offset, const SeekOrigin origin = SeekOrigin::Begin) override {
    const auto dir = origin == SeekOrigin::Begin     ? std::ios::beg
                     : origin == SeekOrigin::Current ? std::ios::cur
                                                     : std::ios::end;
    mStream.seekg(offset, dir);
    mStream.seekp(offset, dir);
    return getPosition();
  }

  void flush() override {
    if (mStream) mStream.flush();
  }

  size_t read(Span<byte> buffer) override {
    if (!mStream) return 0;
    mStream.read(reinterpret_cast<char *>(buffer.data()), buffer.size());
    return static_cast<size_t>(mStream.gcount());
  }

  size_t write(const ReadOnlySpan<byte> buffer) override {
    if (!mStream) return 0;
    mStream.write(reinterpret_cast<const char *>(buffer.data()), buffer.size());
    return buffer.size();
  }
};

namespace File {
inline Result<FileInputStream, String> OpenRead(const path_t &path) {
  FileInputStream stream(path);
  if (!stream.isOpen()) {
    return std::unexpected("Failed to open file for reading: " + path.string());
  }
  return stream;
}

inline Result<FileOutputStream, String> OpenWrite(const path_t &path) {
  FileOutputStream stream(path);
  if (!stream.isOpen()) {
    return std::unexpected("Failed to open file for writing: " + path.string());
  }
  return stream;
}

inline Result<FileStream, String> Open(const path_t &path) {
  FileStream stream(path);
  if (!stream.isOpen()) {
    return std::unexpected("Failed to open or create file: " + path.string());
  }
  return stream;
}

inline Result<FileStream, String> Create(const path_t &path) {
  FileStream stream(path, true);
  if (!stream.isOpen()) {
    return std::unexpected("Failed to create file: " + path.string());
  }
  return stream;
}
} // namespace File