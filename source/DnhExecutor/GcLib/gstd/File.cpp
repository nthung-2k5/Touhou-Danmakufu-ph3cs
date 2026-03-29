#include "source/GcLib/pch.h"

#include "../../Utility/GstdUtility.hpp"
#include "File.hpp"

#if defined(DNH_PROJ_EXECUTOR)
#include "Logger.hpp"
#endif

#if defined(DNH_PROJ_EXECUTOR) || defined(DNH_PROJ_FILEARCHIVER)
#include "../../archive/ArchiveFile.hpp"
#endif

using namespace gstd;

//*******************************************************************
// ByteBuffer
//*******************************************************************
ByteBuffer::ByteBuffer() : offset_(0) {}
ByteBuffer::ByteBuffer(size_t size) : ByteBuffer() { SetSize(size); }
ByteBuffer::ByteBuffer(std::stringstream &src) : ByteBuffer() {
  std::streampos org = src.tellg();
  auto &srcData = src.str();

  offset_ = org;

  data_.resize(srcData.size());
  memcpy(data_.data(), srcData.data(), srcData.size());
}

void ByteBuffer::Clear() {
  data_.clear();
  offset_ = 0;
}

void ByteBuffer::SetSize(size_t size) { data_.resize(size); }
void ByteBuffer::Reserve(size_t newReserve) { data_.reserve(newReserve); }

void ByteBuffer::Seek(size_t pos) {
  offset_ = pos;
  if (offset_ > GetSize()) offset_ = GetSize();
}
DWORD ByteBuffer::Write(LPVOID buf, DWORD size) {
  if (size == 0) return 0;

  if (offset_ + size >= data_.size()) data_.resize(offset_ + size);

  memcpy(&data_[offset_], buf, size);
  offset_ += size;

  return size;
}
DWORD ByteBuffer::Read(LPVOID buf, DWORD size) {
  if (offset_ + size > GetSize()) return 0;

  memcpy(buf, &data_[offset_], size);
  offset_ += size;

  return size;
}

char *ByteBuffer::GetPointer(size_t offset) {
#if _DEBUG
  if (offset > GetSize()) throw gstd::wexception("ByteBuffer: Index out of bounds.");
#endif
  return reinterpret_cast<char *>(&data_[offset]);
}
const char *ByteBuffer::GetPointer(size_t offset) const {
#if _DEBUG
  if (offset > GetSize()) throw gstd::wexception("ByteBuffer: Index out of bounds.");
#endif
  return reinterpret_cast<const char *>(&data_[offset]);
}

std::vector<char> ByteBuffer::ReadToCharVec() {
  Seek(0);
  return ReadToVec<char>();
}
std::vector<byte> ByteBuffer::ReadToByteVec() {
  Seek(0);
  return ReadToVec<byte>();
}
std::string ByteBuffer::ReadToString() {
  Seek(0);
  return Reader::ReadToString();
}

//*******************************************************************
// File
//*******************************************************************
std::wstring File::lastError_ = L"";
std::map<std::wstring, size_t> File::mapFileUseCount_ = {};

bool File::CreateFileDirectory(const std::wstring &path) {
#ifdef __L_STD_FILESYSTEM
  stdfs::path dir = stdfs::path(path).parent_path();
  if (stdfs::exists(dir)) return true;

  return stdfs::create_directories(dir);
#else
  std::wstring dir = PathProperty::GetFileDirectory(path_);
  if (File::IsExists(dir)) return true;

  std::vector<std::wstring> str = StringUtility::Split(dir, L"\\/");
  std::wstring tPath = L"";
  for (int iDir = 0; iDir < str.size(); iDir++) {
    tPath += str[iDir] + L"\\";
    WIN32_FIND_DATA fData;
    HANDLE hFile = ::FindFirstFile(tPath.c_str(), &fData);
    if (hFile == INVALID_HANDLE_VALUE) {
      SECURITY_ATTRIBUTES attr;
      attr.nLength = sizeof(SECURITY_ATTRIBUTES);
      attr.lpSecurityDescriptor = nullptr;
      attr.bInheritHandle = FALSE;
      ::CreateDirectory(tPath.c_str(), &attr);
    }
    ::FindClose(hFile);
  }
#endif
  return true;
}
bool File::IsExists(const std::wstring &path) {
#ifdef __L_STD_FILESYSTEM
  path_t _p = path;
  bool exist = stdfs::exists(_p);
  stdfs::file_status status = stdfs::status(_p);
  bool res = exist && stdfs::is_regular_file(status);
#else
  bool res = PathFileExists(path.c_str()) == TRUE;
#endif
  return res;
}
bool File::IsDirectory(const std::wstring &path) {
#ifdef __L_STD_FILESYSTEM
  path_t _p = path;
  bool exist = stdfs::exists(_p);
  stdfs::file_status status = stdfs::status(_p);
  bool res = exist && stdfs::is_directory(status);
#else
  WIN32_FIND_DATA fData;
  HANDLE hFile = ::FindFirstFile(path.c_str(), &fData);
  bool res = hFile != INVALID_HANDLE_VALUE ? true : false;
  if (res) res = (FILE_ATTRIBUTE_DIRECTORY & fData.dwFileAttributes) > 0;

  ::FindClose(hFile);
#endif
  return res;
}

bool File::IsEqualsPath(const std::wstring &path1, const std::wstring &path2) {
#ifdef __L_STD_FILESYSTEM
  bool res = (path_t(path1) == path_t(path2));
#else
  path1 = PathProperty::GetUnique(path1);
  path2 = PathProperty::GetUnique(path2);
  bool res = (wcscmp(path1.c_str(), path2.c_str()) == 0);
#endif
  return res;
}
std::vector<std::wstring> File::GetFilePathList(const std::wstring &dir, bool bSearchArchive) {
  std::set<std::wstring> res;

#ifdef __L_STD_FILESYSTEM
  path_t p = dir;
  if (stdfs::exists(p) && stdfs::is_directory(p)) {
    for (auto &itr : stdfs::directory_iterator(p)) {
      if (!itr.is_directory()) res.insert(PathProperty::ReplaceYenToSlash(itr.path()));
    }
  }
#else
  WIN32_FIND_DATA data;
  HANDLE hFind;
  std::wstring findDir = dir + L"*.*";
  hFind = FindFirstFile(findDir.c_str(), &data);
  do {
    std::wstring name = data.cFileName;
    if ((data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && (name != L".." && name != L".")) {
      // ディレクトリ
      std::wstring tDir = dir + name;
      tDir += L"\\";

      continue;
    }
    if (wcscmp(data.cFileName, L"..") == 0 || wcscmp(data.cFileName, L".") == 0) continue;

    // ファイル
    std::wstring path = dir + name;

    res.push_back(path);

  } while (FindNextFile(hFind, &data));
  FindClose(hFind);
#endif

#if defined(DNH_PROJ_EXECUTOR)
  if (bSearchArchive) {
    std::wstring moduleDir = PathProperty::GetModuleDirectory();
    std::wstring dirUnique = PathProperty::GetUnique(dir);
    auto listArchiveEntry = FileManager::GetBase()->GetArchiveFilesInDirectory(dirUnique, false);
    for (auto &iEntry : listArchiveEntry) {
      res.insert(moduleDir + iEntry->fullPath);
    }
  }
#endif

  return std::vector<std::wstring>(res.begin(), res.end());
}
std::vector<std::wstring> File::GetDirectoryPathList(const std::wstring &dir, bool bSearchArchive) {
  std::set<std::wstring> res;

#ifdef __L_STD_FILESYSTEM
  path_t p = dir;
  if (stdfs::exists(p) && stdfs::is_directory(p)) {
    for (auto &itr : stdfs::directory_iterator(dir)) {
      if (itr.is_directory()) {
        std::wstring str = PathProperty::AppendSlash(PathProperty::ReplaceYenToSlash(itr.path()));
        res.insert(str);
      }
    }
  }
#else
  WIN32_FIND_DATA data;
  HANDLE hFind;
  std::wstring findDir = dir + L"*.*";
  hFind = FindFirstFile(findDir.c_str(), &data);
  do {
    std::wstring name = data.cFileName;
    if ((data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && (name != L".." && name != L".")) {
      // ディレクトリ
      std::wstring tDir = dir + name;
      tDir += L"\\";
      res.push_back(tDir);
      continue;
    }
    if (wcscmp(data.cFileName, L"..") == 0 || wcscmp(data.cFileName, L".") == 0) continue;

    // ファイル

  } while (FindNextFile(hFind, &data));
  FindClose(hFind);
#endif

#if defined(DNH_PROJ_EXECUTOR)
  if (bSearchArchive) {
    std::wstring moduleDir = PathProperty::GetModuleDirectory();
    std::wstring dirUnique = PathProperty::GetUnique(dir);
    auto listArchiveEntry = FileManager::GetBase()->GetArchiveSubDirectoriesInDirectory(dirUnique);
    for (auto &iDir : listArchiveEntry) {
      std::wstring dir = PathProperty::GetFileDirectory(moduleDir + iDir);
      res.insert(dir);
    }
  }
#endif

  return std::vector<std::wstring>(res.begin(), res.end());
}

File::File() {
  path_ = L"";
  perms_ = 0;
}
File::File(const std::wstring &path) : File() { path_ = path; }
File::~File() { Close(); }

void File::Delete() {
  Close();
  ::DeleteFile(path_.c_str());
}
bool File::IsExists() const {
  if (IsOpen()) return true;
  return IsExists(path_);
}
bool File::IsDirectory() const { return IsDirectory(path_); }

size_t File::_GetSize() {
  size_t prev = GetFilePointer();

  SetFilePointerEnd();
  size_t size = GetFilePointer();

  Seek(prev, std::ios::beg);

  return size;
}
size_t File::GetSize() const {
  if (fileSize_) return *fileSize_;

  // File not opened
  try {
    return stdfs::file_size(path_);
  } catch (stdfs::filesystem_error &) {
    return 0;
  }
}

bool File::Open() { return this->Open(AccessType::READ); }
bool File::Open(DWORD typeAccess) {
  this->Close();

  constexpr const std::ios::openmode ACC_READ = std::ios::in;
  constexpr const std::ios::openmode ACC_READWRITE = std::ios::in | std::ios::out;
  constexpr const std::ios::openmode ACC_NEWWRITEONLY = std::ios::out | std::ios::trunc;

  std::ios::openmode modeAccess = 0;
  if (typeAccess == READ)
    modeAccess = ACC_READ;
  else if (typeAccess == WRITE)
    modeAccess = ACC_READWRITE;
  else if (typeAccess == WRITEONLY)
    modeAccess = ACC_NEWWRITEONLY;

  if (modeAccess == 0) return false;
  perms_ = typeAccess;

  Close();

  hFile_.exceptions(std::ios::failbit);
  try {
    try {
      hFile_.open(path_, modeAccess | std::ios::binary);
    } catch (std::system_error &e) {
      if (typeAccess == WRITE) // Open failed, file might not exist, try creating one
        hFile_.open(path_, ACC_NEWWRITEONLY | std::ios::in | std::ios::binary);
      else
        throw e;
    }
  } catch (std::system_error &) {
    int code = errno;
    lastError_ = StringUtility::FormatToWide("%s (code=%d)", strerror(code), code);
  }
  hFile_.exceptions(0);

  if (hFile_.is_open()) {
#if _DEBUG
    auto itr = mapFileUseCount_.find(path_);
    if (itr != mapFileUseCount_.end())
      ++(itr->second);
    else
      mapFileUseCount_.insert(std::make_pair(path_, 1));
#endif
    fileSize_ = _GetSize();

    return true;
  }
  return false;
}
void File::Close() {
#if _DEBUG
  if (IsOpen()) {
    auto itr = mapFileUseCount_.find(path_);
    if (itr != mapFileUseCount_.end()) --(itr->second);
  }
#endif
  hFile_ = std::fstream();
  perms_ = 0;
}

DWORD File::Read(LPVOID buf, DWORD size) {
  if (!IsOpen()) return 0;
  hFile_.clear();
  hFile_.read((char *)buf, size);
  return hFile_.gcount();
}
DWORD File::Write(LPVOID buf, DWORD size) {
  if (!IsOpen()) return 0;
  hFile_.write((char *)buf, size);
  return hFile_.good();
}

bool File::Seek(size_t offset, DWORD way, AccessType type) {
  if (!IsOpen()) return false;
  hFile_.clear();
  if (type == READ)
    hFile_.seekg(offset, way);
  else
    hFile_.seekp(offset, way);
  return hFile_.good();
}
size_t File::GetFilePointer(AccessType type) {
  if (!IsOpen()) return 0;
  if (type == READ)
    return hFile_.tellg();
  else
    return hFile_.tellp();
}

std::vector<char> File::ReadToCharVec() {
  SetFilePointerBegin();
  return ReadToVec<char>();
}
std::vector<byte> File::ReadToByteVec() {
  SetFilePointerBegin();
  return ReadToVec<byte>();
}
std::string File::ReadToString() {
  SetFilePointerBegin();
  return Reader::ReadToString();
}

//*******************************************************************
// FileReader
//*******************************************************************

std::vector<char> FileReader::ReadToCharVec() {
  SetFilePointerBegin();
  return ReadToVec<char>();
}
std::vector<byte> FileReader::ReadToByteVec() {
  SetFilePointerBegin();
  return ReadToVec<byte>();
}
std::string FileReader::ReadToString() {
  SetFilePointerBegin();
  return Reader::ReadToString();
}
