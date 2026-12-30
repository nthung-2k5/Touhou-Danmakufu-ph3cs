#pragma once



namespace danmakufu {
//================================================================
// ErrorUtility
class ErrorUtility {
public:
  enum {
    ERROR_FILE_NOTFOUND,
    ERROR_PARSE,
    ERROR_END_OF_FILE,
    ERROR_OUTOFRANGE_INDEX,
  };

  // Message text for an errno value; the no-argument form uses the current errno.
  static String GetLastErrorMessage(uint32_t error);

  static String GetLastErrorMessage();

  static String GetErrorMessage(int type);
  static String GetFileNotFoundErrorMessage(const String &path, bool bErrorExtended = false);

  static String GetParseErrorMessage(const int line, const String &what) {
    return GetParseErrorMessage("", line, what);
  }

  static String GetParseErrorMessage(const String &path, int line, const String &what);
};
} // namespace danmakufu
