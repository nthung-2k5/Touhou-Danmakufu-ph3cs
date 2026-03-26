#include "System.hpp"

#include <Core/Exception.hpp>

#ifdef _WIN32
#include <dwrite.h>
#include <windows.h>
#pragma comment(lib, "dwrite.lib")
#elifdef __APPLE__
#include <CoreText/CoreText.h>
#include <Foundation/Foundation.h>
#elifdef __linux__
#include <fontconfig/fontconfig.h>
#endif

//*******************************************************************
// System
//*******************************************************************
// Vector compile checks
#ifdef __L_MATH_VECTORIZE
#if !defined(_XM_X64_) && !defined(_XM_X86_)
#if defined(_M_AMD64) || defined(_AMD64_)
#define _XM_X64_
#elif defined(_M_IX86) || defined(_X86_)
#define _XM_X86_
#endif
#endif

#if (!defined(_XM_X86_) && !defined(_XM_X64_))
#error Compilation on vectorized mode requires x86 intrinsics
#endif
#endif

void System::testSIMDSupport() {
#ifdef __L_MATH_VECTORIZE
  const bool hasSSE = cpuInfo.FlagSSE();
  const bool hasSSE2 = cpuInfo.FlagSSE2();
  const bool hasSSE3 = cpuInfo.FlagPNI();
  const bool hasSSE41 = cpuInfo.FlagSSE4_1();

  if (!hasSSE || !hasSSE2 || !hasSSE3 || !hasSSE41) {
    String err = "The game cannot start because your CPU lacks the required vector instruction sets(s):\r\n  ";
    if (!hasSSE) err += " SSE";
    if (!hasSSE2) err += " SSE2";
    if (!hasSSE3) err += " SSE3";
    if (!hasSSE41) err += " SSE4.1";
    throw Exception(err);
  }
#endif
}

Result<path_t, String> System::getSystemFontFilePath(const String &faceName) {
  if (faceName.empty()) return std::unexpected("Face name cannot be empty.");

#ifdef _WIN32
  // --- Windows Implementation (DirectWrite) ---
  IDWriteFactory *factory = nullptr;
  DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory), reinterpret_cast<IUnknown **>(&factory));

  IDWriteFontCollection *collection = nullptr;
  factory->GetSystemFontCollection(&collection);

  uint32_t index = 0;
  BOOL exists = FALSE;
  const WString wFaceName(faceName.begin(), faceName.end());
  collection->FindFamilyName(wFaceName.c_str(), &index, &exists);

  if (exists == 0) return std::unexpected("Font family not found.");

  IDWriteFontFamily *family = nullptr;
  collection->GetFontFamily(index, &family);

  IDWriteFont *font = nullptr;
  family->GetFirstMatchingFont(DWRITE_FONT_WEIGHT_NORMAL, DWRITE_FONT_STRETCH_NORMAL, DWRITE_FONT_STYLE_NORMAL, &font);

  IDWriteFontFace *fontFace = nullptr;
  font->CreateFontFace(&fontFace);

  uint32_t numberOfFiles = 0;
  fontFace->GetFiles(&numberOfFiles, nullptr);

  if (numberOfFiles == 0) return std::unexpected("No font files associated with this face.");

  IDWriteFontFile *fontFile = nullptr;
  fontFace->GetFiles(&numberOfFiles, &fontFile);

  const void *referenceKey = nullptr;
  uint32_t referenceKeySize = 0;
  fontFile->GetReferenceKey(&referenceKey, &referenceKeySize);

  IDWriteFontFileLoader *loader = nullptr;
  fontFile->GetLoader(&loader);

  // This part simplifies finding local paths (works for most system fonts)
  IDWriteLocalFontFileLoader *localLoader = nullptr;
  if (SUCCEEDED(
          loader->QueryInterface(__uuidof(IDWriteLocalFontFileLoader), reinterpret_cast<void **>(&localLoader)))) {
    uint32_t pathLength = 0;
    localLoader->GetFilePathLengthFromKey(referenceKey, referenceKeySize, &pathLength);

    WString pathBuf(pathLength, L'\0');
    localLoader->GetFilePathFromKey(referenceKey, referenceKeySize, pathBuf.data(), pathLength + 1);

    return pathBuf;
  }
  return std::unexpected("Could not resolve local path for font.");

#elifdef __APPLE__
  // --- macOS Implementation (CoreText) ---
  @autoreleasepool {
    NSString *nsFaceName = [NSString stringWithUTF8String:faceName.data()];
    CTFontDescriptorRef desc = CTFontDescriptorCreateWithNameAndSize((CFStringRef)nsFaceName, 0.0);
    CFURLRef url = (CFURLRef)CTFontDescriptorCopyAttribute(desc, kCTFontURLAttribute);

    if (!url) return std::unexpected("Font not found.");

    UInt8 path[PATH_MAX];
    if (CFURLGetFileSystemRepresentation(url, true, path, PATH_MAX)) {
      fs::path resultPath((const char *)path);
      CFRelease(url);
      CFRelease(desc);
      return resultPath;
    }
    return std::unexpected("Failed to convert font URL to path.");
  }

#elifdef __linux__
  // --- Linux Implementation (Fontconfig) ---
  FcConfig *config = FcInitLoadConfigAndFonts();
  FcPattern *pat = FcNameParse(reinterpret_cast<const FcChar8 *>(faceName.data()));

  FcConfigSubstitute(config, pat, FcMatchPattern);
  FcDefaultSubstitute(pat);

  FcResult result;
  FcPattern *font = FcFontMatch(config, pat, &result);

  if (font) {
    FcChar8 *file = nullptr;
    if (FcPatternGetString(font, FC_FILE, 0, &file) == FcResultMatch) {
      fs::path fontPath(reinterpret_cast<char *>(file));
      FcPatternDestroy(font);
      FcPatternDestroy(pat);
      return fontPath;
    }
  }
  return std::unexpected("Font not found via Fontconfig.");
#else
  return std::unexpected("Unsupported platform.");
#endif
}