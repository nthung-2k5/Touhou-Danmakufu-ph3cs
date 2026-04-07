#pragma once
#include "Exception.hpp"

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

  virtual SDL_IOStream *baseStream() = 0;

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

    position(std::clamp(start + offset, 0LL, static_cast<isize>(mBuffer.size())));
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

  SDL_IOStream *baseStream() override { return SDL_IOFromMem(mBuffer.data(), mBuffer.size()); }
};

// --- Base File Stream ---
class BaseFileStream : public Stream {
  path_t mPath;

protected:
  Box<SDL_IOStream, decltype(&SDL_CloseIO)> mStream;

  explicit BaseFileStream(const path_t &path, const char *mode)
      : mPath(MOVE(path)), mStream{SDL_IOFromFile(mPath.string().c_str(), mode), SDL_CloseIO} {}

  explicit BaseFileStream(path_t path, SDL_IOStream *stream) : mPath(MOVE(path)), mStream{stream, SDL_CloseIO} {}

public:
  SDL_IOStream *baseStream() override { return mStream.get(); }

  const path_t &path() const { return mPath; }

  isize position() override { return SDL_TellIO(mStream.get()); }

  bool isOpen() const { return mStream != nullptr; }

  void close() { mStream.reset(); }

  void flush() override {
    if (mStream) SDL_FlushIO(mStream.get());
  }

  void position(const isize position) override { SDL_SeekIO(mStream.get(), position, SDL_IO_SEEK_CUR); }

  usize length() const override { return fs::file_size(mPath); }

  isize seek(const isize offset, const SeekOrigin origin = SeekOrigin::Begin) override {
    SDL_IOWhence whence{};
    switch (origin) {
    case SeekOrigin::Begin:
      whence = SDL_IO_SEEK_SET;
      break;
    case SeekOrigin::Current:
      whence = SDL_IO_SEEK_CUR;
      break;
    case SeekOrigin::End:
      whence = SDL_IO_SEEK_END;
      break;
    default:
      std::unreachable();
    }

    return SDL_SeekIO(mStream.get(), offset, whence);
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

  usize read(Span<byte> buffer) override {
    if (!mStream) return 0;

    return SDL_ReadIO(mStream.get(), buffer.data(), buffer.size());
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
        mStream.reset(SDL_IOFromFile(path.string().c_str(), "wb"));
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
    mStream.reset(); // Close current stream before resizing
    fs::resize_file(path(), length);
    mStream.reset(SDL_IOFromFile(path().string().c_str(), "rb+")); // Reopen safely
  }

  usize read(Span<byte> /*buffer*/) override { throw std::logic_error("Cannot read from a write-only stream"); }

  usize write(const ReadOnlySpan<byte> buffer) override {
    if (!mStream) return 0;

    return SDL_WriteIO(mStream.get(), buffer.data(), buffer.size());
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
} // namespace File