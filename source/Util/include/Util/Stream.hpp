#pragma once

#include <algorithm>
#include <utility>

enum class SeekOrigin : uint8_t { Begin, Current, End };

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
  virtual usize getPosition() = 0;
  virtual void setPosition(usize position) = 0;
  virtual usize getLength() const = 0;
  virtual void setLength(usize length) = 0;

  virtual usize seek(usize offset, SeekOrigin origin = SeekOrigin::Begin) = 0;
  virtual void flush() = 0;

  // Core read/write via span
  virtual size_t read(Span<byte> buffer) = 0;
  virtual size_t write(ReadOnlySpan<byte> buffer) = 0;

  // Convenience methods with default implementations
  virtual byte readByte() {
    byte c = 0;
    if (read(Span<byte>(&c, 1)) == 1) {
      return c;
    }

    throw std::runtime_error("Failed to read byte from stream");
  }

  virtual void writeByte(byte value) { write(ReadOnlySpan<byte>(&value, 1)); }

  virtual void copyTo(Stream &destination) {
    Array<byte, 8192> buffer; // 8KB chunks
    while (read(buffer) > 0) {
      destination.write(buffer);
    }
  }
};

// --- Memory Stream ---

class MemoryStream : public Stream {
  Vec<byte> mBuffer;
  usize mPosition = 0;

public:
  MemoryStream() = default;

  explicit MemoryStream(const usize initialCapacity) { mBuffer.resize(initialCapacity); }

  explicit MemoryStream(Vec<byte> initialBuffer) : mBuffer(std::move(initialBuffer)) {}

  explicit MemoryStream(ReadOnlySpan<byte> initialBuffer) : mBuffer(initialBuffer.begin(), initialBuffer.end()) {}

  MemoryStream(MemoryStream &&) = default;
  MemoryStream &operator=(MemoryStream &&) = default;

  MemoryStream clone() const { return MemoryStream(mBuffer); }

  Vec<byte> toArray() const { return mBuffer; }

  // Returns a read-only view of the internal buffer without copying
  ReadOnlySpan<byte> getBuffer() const { return mBuffer; }

  // Returns a mutable view of the internal buffer without copying
  Span<byte> getBuffer() { return mBuffer; }

  usize getPosition() override { return mPosition; }

  void setPosition(const usize position) override { mPosition = std::min(position, mBuffer.size()); }

  usize getLength() const override { return mBuffer.size(); }

  void setLength(const usize length) override {
    mBuffer.resize(length);
    mPosition = std::min(mPosition, length);
  }

  usize seek(const usize offset, const SeekOrigin origin = SeekOrigin::Begin) override {
    usize newPos = 0;
    switch (origin) {
    case SeekOrigin::Begin:
      newPos = offset;
      break;
    case SeekOrigin::Current:
      newPos = mPosition + offset;
      break;
    case SeekOrigin::End:
      newPos = mBuffer.size() + offset;
      break;
    }

    setPosition(newPos);
    return mPosition;
  }

  void flush() override { /* No-op for memory */ }

  size_t read(Span<byte> buffer) override {
    if (std::cmp_greater_equal(mPosition, mBuffer.size())) return 0;

    const size_t available = mBuffer.size() - mPosition;
    const size_t bytesToRead = std::min(buffer.size(), available);

    ranges::copy_n(mBuffer.begin() + mPosition, bytesToRead, buffer.begin());
    mPosition += bytesToRead;
    return bytesToRead;
  }

  size_t write(ReadOnlySpan<byte> buffer) override {
    if (buffer.empty()) return 0;

    if (const size_t requiredSize = mPosition + buffer.size(); requiredSize > mBuffer.size()) {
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
  explicit FileInputStream(path_t path) : mPath(std::move(path)) { mStream.open(mPath, std::ios::binary); }

  FileInputStream(FileInputStream &&) = default;
  FileInputStream &operator=(FileInputStream &&) = default;

  std::ifstream &baseStream() { return mStream; }

  const path_t &getName() const { return mPath; }

  usize getPosition() override { return mStream.tellg(); }

  bool isOpen() const { return mStream.is_open(); }

  void close() { mStream.close(); }

  void setPosition(const usize position) override { mStream.seekg(position, std::ios::beg); }

  usize getLength() const override { return static_cast<int64_t>(fs::file_size(mPath)); }

  void setLength(usize /*length*/) override { throw std::logic_error("Cannot set length on a read-only stream"); }

  usize seek(const usize offset, const SeekOrigin origin = SeekOrigin::Begin) override {
    std::ios_base::seekdir dir;
    switch (origin) {
    case SeekOrigin::Begin:
      dir = std::ios::beg;
      break;
    case SeekOrigin::Current:
      dir = std::ios::cur;
      break;
    case SeekOrigin::End:
      dir = std::ios::end;
      break;
    default:
      std::unreachable();
    }

    mStream.seekg(offset, dir);
    return getPosition();
  }

  void flush() override { /* No-op for input stream */ }

  size_t read(Span<byte> buffer) override {
    if (!mStream) return 0;
    mStream.read(reinterpret_cast<char *>(buffer.data()), buffer.size());
    return static_cast<size_t>(mStream.gcount());
  }

  size_t write(ReadOnlySpan<byte> /*buffer*/) override { throw std::logic_error("Cannot write to a read-only stream"); }
};

// --- File Output Stream ---

class FileOutputStream : public Stream {
  std::ofstream mStream;
  path_t mPath;

public:
  explicit FileOutputStream(path_t path, const bool append = false) : mPath(std::move(path)) {
    const auto mode = std::ios::binary | (append ? std::ios::app : std::ios::trunc);
    mStream.open(mPath, mode);
  }

  FileOutputStream(FileOutputStream &&) = default;
  FileOutputStream &operator=(FileOutputStream &&) = default;

  std::ofstream &baseStream() { return mStream; }

  const path_t &getName() const { return mPath; }

  usize getPosition() override { return mStream.tellp(); }

  bool isOpen() const { return mStream.is_open(); }

  void close() { mStream.close(); }

  void setPosition(const usize position) override { mStream.seekp(position, std::ios::beg); }

  usize getLength() const override { return fs::file_size(mPath); }

  void setLength(const usize length) override {
    mStream.close();
    fs::resize_file(mPath, length);
    mStream.open(mPath, std::ios::binary | std::ios::app); // Reopen safely
  }

  usize seek(const usize offset, const SeekOrigin origin = SeekOrigin::Begin) override {
    std::ios_base::seekdir dir;
    switch (origin) {
    case SeekOrigin::Begin:
      dir = std::ios::beg;
      break;
    case SeekOrigin::Current:
      dir = std::ios::cur;
      break;
    case SeekOrigin::End:
      dir = std::ios::end;
      break;
    default:
      std::unreachable();
    }

    mStream.seekp(offset, dir);
    return getPosition();
  }

  void flush() override {
    if (mStream) mStream.flush();
  }

  size_t read(Span<byte> /*buffer*/) override { throw std::logic_error("Cannot read from a write-only stream"); }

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
  explicit FileStream(path_t path, bool truncate = false) : mPath(std::move(path)) {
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

  usize getPosition() override { return mStream.tellg(); }

  bool isOpen() const { return mStream.is_open(); }

  void close() { mStream.close(); }

  void setPosition(const usize position) override {
    mStream.seekg(position, std::ios::beg);
    mStream.seekp(position, std::ios::beg);
  }

  usize getLength() const override { return fs::file_size(mPath); }

  void setLength(const usize length) override {
    mStream.close();
    fs::resize_file(mPath, length);
    mStream.open(mPath, std::ios::binary | std::ios::in | std::ios::out);
  }

  usize seek(const usize offset, const SeekOrigin origin = SeekOrigin::Begin) override {
    std::ios_base::seekdir dir;
    switch (origin) {
    case SeekOrigin::Begin:
      dir = std::ios::beg;
      break;
    case SeekOrigin::Current:
      dir = std::ios::cur;
      break;
    case SeekOrigin::End:
      dir = std::ios::end;
      break;
    default:
      std::unreachable();
    }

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