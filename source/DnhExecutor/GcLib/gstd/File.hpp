#pragma once

#include "../pch.h"

#include "../../Util/thread.ixx"
#include "../../Utility/Utility.hpp"

namespace gstd {
class ByteBuffer;
class FileManager;
//*******************************************************************
// Writer
//*******************************************************************
class Writer {
public:
  virtual ~Writer() {};

  virtual DWORD Write(LPVOID buf, DWORD size) = 0;

  template <typename T> DWORD Write(T &data) { return Write(&data, sizeof(T)); }
  template <typename T> DWORD WriteValue(T data) { return Write(&data, sizeof(T)); }

  void WriteBoolean(bool b) { Write(b); }
  void WriteCharacter(char ch) { Write(ch); }
  void WriteShort(short num) { Write(num); }
  void WriteInteger(int num) { Write(num); }
  void WriteInteger64(int64_t num) { Write(num); }
  void WriteFloat(float num) { Write(num); }
  void WriteDouble(double num) { Write(num); }

  template <typename E> void WriteString(std::basic_string<E, std::char_traits<E>, std::allocator<E>> str) {
    Write(str.data(), str.size() * sizeof(E));
  }
};

//*******************************************************************
// Reader
//*******************************************************************
class Reader {
public:
  virtual ~Reader() {};

  virtual size_t GetSize() const = 0;

  virtual DWORD Read(LPVOID buf, DWORD size) = 0;
  template <typename T> DWORD Read(T &data) { return Read(&data, sizeof(T)); }
  bool ReadBoolean() {
    bool res;
    Read(res);
    return res;
  }
  char ReadCharacter() {
    char res;
    Read(res);
    return res;
  }
  short ReadShort() {
    short res;
    Read(res);
    return res;
  }
  int ReadInteger() {
    int num;
    Read(num);
    return num;
  }
  int64_t ReadInteger64() {
    int64_t num;
    Read(num);
    return num;
  }
  float ReadFloat() {
    float num;
    Read(num);
    return num;
  }
  double ReadDouble() {
    double num;
    Read(num);
    return num;
  }

  template <typename T> T ReadValue() {
    T tmp{};
    Read(tmp);
    return tmp;
  }

  _NODISCARD virtual std::string ReadToString() {
    size_t size = GetSize();

    std::string res;
    res.reserve(size);
    res.resize(size);

    Read(res.data(), size);

    return res;
  }

protected:
  template <typename T> _NODISCARD std::vector<T> ReadToVec() {
    size_t size = GetSize();
    size_t elems = size / sizeof(T);

    std::vector<T> res;
    res.reserve(elems);
    res.resize(elems);

    Read(res.data(), size);

    return res;
  }
};

//*******************************************************************
// ByteBuffer
//*******************************************************************
class ByteBuffer : public Writer, public Reader {
protected:
  std::vector<byte> data_;
  size_t offset_;

public:
  ByteBuffer();
  ByteBuffer(size_t size);
  ByteBuffer(std::stringstream &src);
  virtual ~ByteBuffer() = default;

  void Clear();

  void SetSize(size_t size);
  void Reserve(size_t newReserve);

  size_t GetSize() const override { return data_.size(); }
  _NODISCARD size_t GetOffset() const { return offset_; }

  void Seek(size_t pos);
  virtual DWORD Write(LPVOID buf, DWORD size);
  virtual DWORD Read(LPVOID buf, DWORD size);

  _NODISCARD char *GetPointer(size_t offset = 0);
  _NODISCARD const char *GetPointer(size_t offset = 0) const;

  _NODISCARD std::vector<char> ReadToCharVec();
  _NODISCARD std::vector<byte> ReadToByteVec();
  _NODISCARD std::string ReadToString() override;
};

//*******************************************************************
// File
//*******************************************************************
class File : public Writer, public Reader {
  static std::wstring lastError_;
  static std::map<std::wstring, size_t> mapFileUseCount_;

public:
  enum AccessType : DWORD {
    READ = 0x1,
    WRITE = 0x2,
    WRITEONLY = 0x4,
  };

protected:
  std::fstream hFile_;
  std::wstring path_;
  DWORD perms_;

  optional<size_t> fileSize_;

protected:
  size_t _GetSize();

public:
  File();
  File(const std::wstring &path);
  virtual ~File();

  static const std::wstring &GetLastError() { return lastError_; }

  static bool CreateFileDirectory(const std::wstring &path);
  static bool IsExists(const std::wstring &path);
  static bool IsDirectory(const std::wstring &path);

  static bool IsEqualsPath(const std::wstring &path1, const std::wstring &path2);
  static std::vector<std::wstring> GetFilePathList(const std::wstring &dir, bool bSearchArchive = false);
  static std::vector<std::wstring> GetDirectoryPathList(const std::wstring &dir, bool bSearchArchive = false);

  void Delete();
  bool IsExists() const;
  bool IsDirectory() const;

  bool IsOpen() const { return hFile_.is_open(); }

  size_t GetSize() const override;
  std::wstring &GetPath() { return path_; }

  const std::fstream &GetFileHandle() const { return hFile_; }
  std::fstream &GetFileHandle() { return hFile_; }

  virtual bool Open();
  bool Open(DWORD typeAccess);
  void Close();

  virtual DWORD Write(LPVOID buf, DWORD size);
  virtual DWORD Read(LPVOID buf, DWORD size);

  bool SetFilePointerBegin(AccessType type = READ) { return this->Seek(0, std::ios::beg, type); }
  bool SetFilePointerEnd(AccessType type = READ) { return this->Seek(0, std::ios::end, type); }
  bool Seek(size_t offset, DWORD way, AccessType type = READ);
  size_t GetFilePointer(AccessType type = READ);

  _NODISCARD std::vector<char> ReadToCharVec();
  _NODISCARD std::vector<byte> ReadToByteVec();
  _NODISCARD std::string ReadToString() override;
};

//*******************************************************************
// FileReader
//*******************************************************************
class FileReader : public Reader {
  friend FileManager;

protected:
  std::wstring pathOriginal_;

  void _SetOriginalPath(const std::wstring &path) { pathOriginal_ = path; }

public:
  virtual bool Open() = 0;
  virtual void Close() = 0;

  virtual bool SetFilePointerBegin(File::AccessType type = File::READ) = 0;
  virtual bool SetFilePointerEnd(File::AccessType type = File::READ) = 0;
  virtual bool Seek(size_t offset, File::AccessType type = File::READ) = 0;
  virtual size_t GetFilePointer(File::AccessType type = File::READ) = 0;

  virtual bool IsArchived() const { return false; }
  virtual bool IsCompressed() const { return false; }

  std::wstring &GetOriginalPath() { return pathOriginal_; }

  _NODISCARD std::vector<char> ReadToCharVec();
  _NODISCARD std::vector<byte> ReadToByteVec();
  _NODISCARD std::string ReadToString() override;
};

class ArchiveFileEntry;
class ArchiveFile;
#if defined(DNH_PROJ_CONFIG)
class ArchiveFileEntry {};
class ArchiveFile {};
#endif


} // namespace gstd