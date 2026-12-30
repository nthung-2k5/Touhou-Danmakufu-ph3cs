#pragma once
#include "danmakufu/core/Exception.hpp"

namespace danmakufu {
enum class SeekOrigin : uint8_t { Begin, Current, End };

// --- Base Stream Interface ---
class Stream {
public:
  virtual ~Stream() = default;

  // Core abstract methods
  virtual isize position() = 0;
  virtual void position(isize position) = 0;
  virtual usize length() const = 0;
  virtual void length(usize length) = 0;

  virtual isize seek(isize offset, SeekOrigin origin = SeekOrigin::Begin) = 0;
  virtual void flush() = 0;

  virtual SDL::IOStreamRef baseStream() = 0;

  // Core read/write via span
  virtual usize read(Span<byte> buffer) = 0;
  virtual usize write(ReadOnlySpan<byte> buffer) = 0;

  usize read(byte *buffer, const usize length) { return read(Span<byte>(buffer, length)); }

  usize write(const byte *buffer, const usize length) { return write(ReadOnlySpan<byte>(buffer, length)); }

  // Convenience methods with default implementations
  byte readByte() {
    byte c = 0;
    if (read(Span<byte>(&c, 1)) == 1) {
      return c;
    }

    throw std::runtime_error("Failed to read byte from stream");
  }

  size_t writeByte(byte value) { return write(ReadOnlySpan<byte>(&value, 1)); }

  void copyTo(Stream &destination) {
    Array<byte, 8192> buffer; // 8KB chunks
    while (read(buffer) > 0) {
      destination.write(buffer);
    }
  }
};

// --- Memory Stream ---
class MemoryStream : public Stream {
  Vec<byte> mBuffer;
  isize mPosition = 0;

public:
  MemoryStream() = default;

  explicit MemoryStream(const usize initialCapacity) { mBuffer.resize(initialCapacity); }

  explicit MemoryStream(Vec<byte> initialBuffer) : mBuffer(MOVE(initialBuffer)) {}

  explicit MemoryStream(ReadOnlySpan<byte> initialBuffer) : mBuffer(initialBuffer.begin(), initialBuffer.end()) {}

  MemoryStream(const MemoryStream &other) : Stream(other), mBuffer(other.mBuffer) {}

  MemoryStream &operator=(const MemoryStream &other) {
    if (this == &other) return *this;
    Stream::operator=(other);
    mBuffer = other.mBuffer;
    return *this;
  }

  MemoryStream(MemoryStream &&) = default;
  MemoryStream &operator=(MemoryStream &&) = default;

  ~MemoryStream() override = default;

  MemoryStream clone() const { return *this; }

  Vec<byte> toArray() const { return mBuffer; }

  // Returns a read-only view of the internal buffer without copying
  ReadOnlySpan<byte> getBuffer() const { return mBuffer; }

  // Returns a mutable view of the internal buffer without copying
  Span<byte> getBuffer() { return mBuffer; }

  isize position() override { return mPosition; }

  void position(const isize position) override { mPosition = std::min(position, static_cast<isize>(mBuffer.size())); }

  usize length() const override { return mBuffer.size(); }

  void length(const usize length) override {
    mBuffer.resize(length);
    mPosition = std::min(mPosition, static_cast<isize>(length));
  }

  isize seek(const isize offset, const SeekOrigin origin = SeekOrigin::Begin) override {
    isize start = 0;
    switch (origin) {
    case SeekOrigin::Begin:
      start = 0;
      break;
    case SeekOrigin::Current:
      start = mPosition;
      break;
    case SeekOrigin::End:
      start = static_cast<isize>(mBuffer.size());
      break;
    }

    position(std::clamp(start + offset, isize{0}, static_cast<isize>(mBuffer.size())));
    return mPosition;
  }

  void flush() override { /* No-op for memory */ }

  usize read(Span<byte> buffer) override {
    if (std::cmp_greater_equal(mPosition, mBuffer.size())) return 0;

    const usize available = mBuffer.size() - mPosition;
    const isize bytesToRead = static_cast<isize>(std::min(buffer.size(), available));

    ranges::copy_n(mBuffer.begin() + mPosition, bytesToRead, buffer.begin());
    mPosition += bytesToRead;
    return bytesToRead;
  }

  usize write(ReadOnlySpan<byte> buffer) override {
    if (buffer.empty()) return 0;

    if (const size_t requiredSize = mPosition + buffer.size(); requiredSize > mBuffer.size()) {
      mBuffer.resize(requiredSize);
    }

    ranges::copy(buffer, mBuffer.begin() + mPosition);
    mPosition += static_cast<isize>(buffer.size());
    return static_cast<isize>(buffer.size());
  }

  SDL::IOStreamRef baseStream() override { return SDL::IOStream::FromMem(mBuffer).release(); }
};

// --- Base File Stream ---
class BaseFileStream : public Stream {
  path_t mPath;

protected:
  SDL::IOStream mStream;

  explicit BaseFileStream(const path_t &path, const char *mode)
      : mPath(MOVE(path)), mStream{SDL::IOStream::FromFile(mPath.string(), mode)} {}

  explicit BaseFileStream(path_t path, SDL::IOStream &&stream) : mPath(MOVE(path)), mStream{MOVE(stream)} {}

public:
  SDL::IOStreamRef baseStream() override { return mStream; }

  const path_t &path() const { return mPath; }

  isize position() override { return mStream.Tell(); }

  bool isOpen() const { return mStream.get() != nullptr; }

  void close() { mStream.Close(); }

  void flush() override {
    if (mStream) mStream.Flush();
  }

  void position(const isize position) override { mStream.Seek(position, SDL::IO_SEEK_SET); }

  usize length() const override { return fs::file_size(mPath); }

  isize seek(const isize offset, const SeekOrigin origin = SeekOrigin::Begin) override {
    SDL::IOWhence whence{};
    switch (origin) {
    case SeekOrigin::Begin:
      whence = SDL::IO_SEEK_SET;
      break;
    case SeekOrigin::Current:
      whence = SDL::IO_SEEK_CUR;
      break;
    case SeekOrigin::End:
      whence = SDL::IO_SEEK_END;
      break;
    default:
      std::unreachable();
    }

    return mStream.Seek(offset, whence);
  }
};

// --- File Input Stream ---
class FileInputStream : public BaseFileStream {
public:
  explicit FileInputStream(const path_t &path) : BaseFileStream{path, "rb"} {}

  FileInputStream(const FileInputStream &other) = delete;
  FileInputStream &operator=(const FileInputStream &other) = delete;

  FileInputStream(FileInputStream &&) = default;
  FileInputStream &operator=(FileInputStream &&) = default;

  ~FileInputStream() override = default;

  using BaseFileStream::length;

  void length(usize /*length*/) override { throw std::logic_error("Cannot set length on a read-only stream"); }

  usize read(const Span<byte> buffer) override {
    if (!mStream) return 0;

    return mStream.Read(buffer);
  }

  usize write(ReadOnlySpan<byte> /*buffer*/) override { throw std::logic_error("Cannot write to a read-only stream"); }
};

// --- File Output Stream ---
class FileOutputStream : public BaseFileStream {
public:
  explicit FileOutputStream(const path_t &path, const bool truncate = true)
      : BaseFileStream{path, truncate ? "wb" : "rb+"} {
    if (!isOpen()) {
      if (!truncate) {
        mStream = SDL::IOStream::FromFile(path.string(), "rb+");
      }

      if (!isOpen()) {
        throw Exception("Failed to open file for writing: " + path.string());
      }
    }
  }

  FileOutputStream(const FileOutputStream &other) = delete;
  FileOutputStream &operator=(const FileOutputStream &other) = delete;

  FileOutputStream(FileOutputStream &&) = default;
  FileOutputStream &operator=(FileOutputStream &&) = default;

  ~FileOutputStream() override = default;

  using BaseFileStream::length;

  void length(const usize length) override {
    mStream.Close(); // Close current stream before resizing
    fs::resize_file(path(), length);
    mStream = SDL::IOStream::FromFile(path().string(), "rb+"); // Reopen safely
  }

  usize read(Span<byte> /*buffer*/) override { throw std::logic_error("Cannot read from a write-only stream"); }

  usize write(const ReadOnlySpan<byte> buffer) override {
    if (!mStream) return 0;

    return mStream.Write(buffer);
  }
};

namespace File {
inline Result<FileInputStream, String> openRead(const path_t &path) {
  FileInputStream stream(path);
  if (!stream.isOpen()) {
    return std::unexpected("Failed to open file for reading: " + path.string());
  }
  return stream;
}

inline Result<FileOutputStream, String> openWrite(const path_t &path) {
  // if not exists, the file mode be wb, which means create if not exists
  FileOutputStream stream(path, !fs::is_regular_file(path));
  if (!stream.isOpen()) {
    return std::unexpected("Failed to open file for writing: " + path.string());
  }
  return stream;
}

inline Result<FileOutputStream, String> create(const path_t &path) {
  FileOutputStream stream(path, true);
  if (!stream.isOpen()) {
    return std::unexpected("Failed to create file: " + path.string());
  }
  return stream;
}

// Regular files directly inside `dir` (non-recursive), as generic-format full paths.
inline Vec<String> GetFilePathList(const String &dir) {
  Vec<String> res;
  std::error_code ec;
  for (auto &entry : fs::directory_iterator(dir, ec)) {
    if (entry.is_regular_file(ec)) res.push_back(entry.path().generic_string());
  }
  return res;
}

// Directories directly inside `dir` (non-recursive), as generic-format full paths.
inline Vec<String> GetDirectoryPathList(const String &dir) {
  Vec<String> res;
  std::error_code ec;
  for (auto &entry : fs::directory_iterator(dir, ec)) {
    if (entry.is_directory(ec)) res.push_back(entry.path().generic_string());
  }
  return res;
}

inline void CreateFileDirectory(const String &dir) {
  std::error_code ec;
  fs::create_directories(dir, ec);
}

inline bool IsExists(const String &path) {
  std::error_code ec;
  return fs::is_regular_file(path, ec);
}

inline bool IsDirectory(const String &path) {
  std::error_code ec;
  return fs::is_directory(path, ec);
}
} // namespace File
} // namespace danmakufu
