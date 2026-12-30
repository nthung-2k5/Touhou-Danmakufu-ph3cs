#pragma once



namespace danmakufu {
//================================================================
// PathProperty
class PathProperty {
public:
  static String GetFileDirectory(const String &path);
  static String GetFileName(const String &path);
  static String GetFileExtension(const String &path);

  // Returns the directory of the executable.
  static const String &GetModuleDirectory();

  // Replaces the executable's directory with the specified string
  static String ReduceModuleDirectory(const String &path, String rep = "../");

  // Replaces all the '\\' characters with '/'.
  static String ReplaceYenToSlash(const String &path);

  static String Canonicalize(const String &srcPath);

  static String GetUnique(const String &srcPath);

  // A path written in the data file `file` (the image of a shot or item sheet), normalized as by GetUnique: one that starts with
  // "./" or "../" is relative to the file's folder, any other is taken as it is (relative to the game folder, or absolute).
  static String ResolveFrom(const String &file, const String &path);
};
} // namespace danmakufu
