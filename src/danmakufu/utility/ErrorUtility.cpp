#include "danmakufu/utility/ErrorUtility.hpp"

using namespace danmakufu;

//*******************************************************************
// ErrorUtility
//*******************************************************************
String ErrorUtility::GetLastErrorMessage() { return GetLastErrorMessage(static_cast<uint32_t>(errno)); }

String ErrorUtility::GetLastErrorMessage(const uint32_t error) {
  return std::generic_category().message(static_cast<int>(error));
}

String ErrorUtility::GetErrorMessage(const int type) {
  String res = "Unknown error";
  if (type == ERROR_FILE_NOTFOUND)
    res = "Cannot open file";
  else if (type == ERROR_PARSE)
    res = "Parse failed";
  else if (type == ERROR_END_OF_FILE)
    res = "End of file error";
  else if (type == ERROR_OUTOFRANGE_INDEX)
    res = "Invalid index";
  return res;
}

String ErrorUtility::GetFileNotFoundErrorMessage(const String &path, const bool bErrorExtended) {
  String res = GetErrorMessage(ERROR_FILE_NOTFOUND);
  res += std::format(" \"{}\"", path);
  if (bErrorExtended) {
    // auto sysErr = std::system_error(errno, std::system_category());
    // res += std::format("\r\n  System: {} (code={})", sysErr.code().message(), sysErr.code().value());
    res += std::format("\r\n    System: {}", GetLastErrorMessage());
  }
  return res;
}

String ErrorUtility::GetParseErrorMessage(const String &path, int line, const String &what) {
  String res = GetErrorMessage(ERROR_PARSE);
  res += std::format(" path[{}] line[{}] msg[{}]", path, line, what);
  return res;
}
