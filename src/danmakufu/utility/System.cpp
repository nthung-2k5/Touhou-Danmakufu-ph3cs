#include "danmakufu/utility/System.hpp"

#include "danmakufu/core/Exception.hpp"
#include "danmakufu/core/Unicode.hpp"

#include <SDL3/SDL_cpuinfo.h>

#include <functional>

#if defined(_M_AMD64) || defined(_AMD64_) || defined(__x86_64__) || defined(_M_IX86) || defined(_X86_) || defined(__i386__)
#define DNH_X86 1
#if defined(_MSC_VER)
#include <intrin.h>
#else
#include <cpuid.h>
#endif
#endif

#include <fstream>
#include <future>
#include <thread>

using namespace danmakufu;

//*******************************************************************
// System
//*******************************************************************
// An x86 CPU must have SSE up to SSE4.1, as the original engine required; other CPUs (arm64) have nothing to check
void System::testSIMDSupport() {
#ifdef DNH_X86
  const bool hasSSE = SDL_HasSSE();
  const bool hasSSE2 = SDL_HasSSE2();
  const bool hasSSE3 = SDL_HasSSE3();
  const bool hasSSE41 = SDL_HasSSE41();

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

Option<System::CpuSignature> System::getCpuSignature() {
#ifdef DNH_X86
  u32 eax = 0;
#if defined(_MSC_VER)
  int regs[4]{};
  __cpuid(regs, 1);
  eax = static_cast<u32>(regs[0]);
#else
  u32 ebx = 0, ecx = 0, edx = 0;
  if (__get_cpuid(1, &eax, &ebx, &ecx, &edx) == 0) return {};
#endif
  int family = static_cast<int>(eax >> 8 & 0xF);
  int model = static_cast<int>(eax >> 4 & 0xF);
  // The extended family counts only from family 15 on, the extended model only for families 6 and 15 and up.
  if (family == 0xF) family += static_cast<int>(eax >> 20 & 0xFF);
  if (family == 0x6 || family >= 0xF) model += static_cast<int>(eax >> 16 & 0xF) << 4;
  return CpuSignature{.family = family, .model = model, .stepping = static_cast<int>(eax & 0xF)};
#else
  return {};
#endif
}

//*******************************************************************
// System font lookup
//   Family name -> font file, by reading the `name` tables of the font files in the OS font
//   folders (TrueType/OpenType, including .ttc collections). Matches every localized family name
//   in the table, so both "MS Gothic" and "ＭＳ ゴシック" find the same file.
//*******************************************************************
namespace {
struct FontFace : System::FontStyle {
  path_t path;
};

using FontIndex = HashMap<String, Vec<FontFace>>;

String asciiLower(String s) {
  ranges::transform(s, s.begin(), [](const unsigned char c) { return static_cast<char>(std::tolower(c)); });
  return s;
}

uint16_t be16(const uint8_t *p) { return static_cast<uint16_t>(p[0] << 8 | p[1]); }

uint32_t be32(const uint8_t *p) { return static_cast<uint32_t>(p[0]) << 24 | p[1] << 16 | p[2] << 8 | p[3]; }

bool readAt(std::ifstream &file, const uint64_t offset, uint8_t *dst, const size_t size) {
  file.clear();
  file.seekg(static_cast<std::streamoff>(offset));
  return static_cast<bool>(file.read(reinterpret_cast<char *>(dst), static_cast<std::streamsize>(size)));
}

// Reads `size` bytes at `offset` of a font file into `dst`; false if they are not all there.
using FontReader = std::function<bool(uint64_t offset, uint8_t *dst, size_t size)>;

struct FontNames {
  Vec<String> families; // lowercase, each once
  System::FontStyle style;
};

// The family names and the style of the font whose table directory starts at `offset`.
Option<FontNames> readFontNames(const FontReader &read, const uint64_t offset) {
  uint8_t header[12];
  if (!read(offset, header, sizeof(header))) return None;

  const uint32_t version = be32(header);
  if (version != 0x00010000 && version != 0x4F54544F /*OTTO*/ && version != 0x74727565 /*true*/) return None;

  const uint16_t tableCount = be16(header + 4);
  Vec<uint8_t> directory(static_cast<size_t>(tableCount) * 16);
  if (!read(offset + 12, directory.data(), directory.size())) return None;

  uint32_t nameOffset = 0;
  uint32_t nameLength = 0;
  Option<int> weight;
  for (size_t i = 0; i < tableCount; ++i) {
    const uint8_t *record = directory.data() + i * 16;
    const uint32_t tag = be32(record);
    if (tag == 0x6E616D65 /*name*/) {
      nameOffset = be32(record + 8);
      nameLength = be32(record + 12);
    } else if (tag == 0x4F532F32 /*OS/2*/) {
      uint8_t weightClass[2]; // usWeightClass
      if (read(static_cast<uint64_t>(be32(record + 8)) + 4, weightClass, sizeof(weightClass))) weight = be16(weightClass);
    }
  }
  if (nameLength < 6 || nameLength > (1u << 22)) return None;

  Vec<uint8_t> table(nameLength);
  if (!read(nameOffset, table.data(), table.size())) return None;

  const uint16_t recordCount = be16(table.data() + 2);
  const uint32_t stringBase = be16(table.data() + 4);
  if (6 + static_cast<size_t>(recordCount) * 12 > table.size()) return None;

  // name IDs: 1 family, 2 subfamily, 16 typographic family, 17 typographic subfamily
  FontNames res;
  String subfamily;
  String typoSubfamily;
  for (size_t i = 0; i < recordCount; ++i) {
    const uint8_t *record = table.data() + 6 + i * 12;
    const uint16_t platform = be16(record);
    const uint16_t nameId = be16(record + 6);
    const uint32_t length = be16(record + 8);
    const uint32_t start = stringBase + be16(record + 10);
    if (nameId != 1 && nameId != 2 && nameId != 16 && nameId != 17) continue;
    if (start + length > table.size()) continue;

    const uint8_t *data = table.data() + start;
    String text;
    if (platform == 3 || platform == 0) { // Windows / Unicode: UTF-16BE
      std::u16string wide(length / 2, u'\0');
      for (size_t k = 0; k < wide.size(); ++k) wide[k] = static_cast<char16_t>(be16(data + k * 2));
      text = Unicode::toUtf8(wide);
    } else if (platform == 1) { // Macintosh: only the ASCII subset is usable
      text.assign(reinterpret_cast<const char *>(data), length);
      if (ranges::any_of(text, [](const unsigned char c) { return c >= 0x80; })) continue;
    } else {
      continue;
    }
    if (text.empty()) continue;

    text = asciiLower(MOVE(text));
    if (nameId == 1 || nameId == 16) {
      if (!ranges::contains(res.families, text)) res.families.push_back(MOVE(text));
    } else if (nameId == 2 && subfamily.empty()) {
      subfamily = MOVE(text);
    } else if (nameId == 17 && typoSubfamily.empty()) {
      typoSubfamily = MOVE(text);
    }
  }

  const String &name = typoSubfamily.empty() ? subfamily : typoSubfamily;
  System::FontStyle &style = res.style;
  style.bold = name.find("bold") != String::npos;
  style.italic = name.find("italic") != String::npos || name.find("oblique") != String::npos;
  style.regular = !style.bold && !style.italic && (name.empty() || name == "regular" || name == "normal");
  style.plain = style.regular || name == "bold" || name == "italic" || name == "oblique" || name == "bold italic" ||
                name == "bold oblique";
  style.weight = weight.value_or(style.bold ? 700 : 400);
  return res;
}

// Where the table directories of the fonts in a file start: one, or several for a collection (.ttc).
Vec<uint64_t> fontOffsets(const FontReader &read) {
  uint8_t header[12];
  if (!read(0, header, sizeof(header))) return {};
  if (be32(header) != 0x74746366 /*ttcf*/) return {0};

  const uint32_t count = std::min<uint32_t>(be32(header + 8), 64);
  Vec<uint8_t> offsets(static_cast<size_t>(count) * 4);
  if (!read(12, offsets.data(), offsets.size())) return {};
  Vec<uint64_t> res;
  for (size_t i = 0; i < count; ++i) res.push_back(be32(offsets.data() + i * 4));
  return res;
}

void indexFontFile(const path_t &path, FontIndex &index) {
  std::ifstream file(path, std::ios::binary);
  if (!file) return;

  const FontReader read = [&](const uint64_t offset, uint8_t *dst, const size_t size) { return readAt(file, offset, dst, size); };
  for (const uint64_t offset : fontOffsets(read)) {
    const auto names = readFontNames(read, offset);
    if (!names) continue;
    for (const String &family : names->families) {
      auto &faces = index[family];
      // the fonts of a collection can share a family: keep one entry per file+style
      if (ranges::none_of(faces, [&](const FontFace &f) { return f.path == path && f.sameStyle(names->style); })) {
        faces.push_back({names->style, path});
      }
    }
  }
}

Vec<path_t> systemFontDirectories() {
  const auto env = [](const char *name) -> String {
    const char *value = SDL_GetEnvironmentVariable(SDL_GetEnvironment(), name);
    return value ? value : "";
  };

  Vec<path_t> dirs;
#ifdef _WIN32
  String windir = env("WINDIR");
  if (windir.empty()) windir = env("SystemRoot");
  if (windir.empty()) windir = "C:\\Windows";
  dirs.emplace_back(path_t(windir) / "Fonts");
  if (const String local = env("LOCALAPPDATA"); !local.empty()) dirs.emplace_back(path_t(local) / "Microsoft/Windows/Fonts");
#elifdef __APPLE__
  dirs.emplace_back("/System/Library/Fonts");
  dirs.emplace_back("/Library/Fonts");
  if (const String home = env("HOME"); !home.empty()) dirs.emplace_back(path_t(home) / "Library/Fonts");
#else
  dirs.emplace_back("/usr/share/fonts");
  dirs.emplace_back("/usr/local/share/fonts");
  if (const String home = env("HOME"); !home.empty()) {
    dirs.emplace_back(path_t(home) / ".fonts");
    dirs.emplace_back(path_t(home) / ".local/share/fonts");
  }
#endif
  return dirs;
}

// Built on first use. Opening a few hundred font files is I/O-bound (every open can trigger a virus
// scan), so the files are indexed by several threads.
const FontIndex &systemFontIndex() {
  static const FontIndex index = [] {
    Vec<path_t> files;
    for (const path_t &dir : systemFontDirectories()) {
      std::error_code ec;
      for (fs::recursive_directory_iterator it(dir, fs::directory_options::skip_permission_denied, ec), end;
           !ec && it != end; it.increment(ec)) {
        if (!it->is_regular_file(ec)) continue;
        const String ext = asciiLower(it->path().extension().string());
        if (ext == ".ttf" || ext == ".ttc" || ext == ".otf" || ext == ".otc") files.push_back(it->path());
      }
    }

    const size_t workers = std::clamp<size_t>(std::thread::hardware_concurrency(), 1, 8);
    Vec<FontIndex> partial(workers);
    Vec<std::future<void>> jobs;
    for (size_t w = 0; w < workers; ++w) {
      jobs.push_back(std::async(std::launch::async, [&files, &partial, w, workers] {
        for (size_t i = w; i < files.size(); i += workers) indexFontFile(files[i], partial[w]);
      }));
    }
    for (auto &job : jobs) job.get();

    FontIndex res;
    for (auto &part : partial) {
      for (auto &[name, faces] : part) {
        auto &dst = res[name];
        dst.insert(dst.end(), std::make_move_iterator(faces.begin()), std::make_move_iterator(faces.end()));
      }
    }
    // the threads finish in any order: keep the "any face" fallback deterministic
    for (auto &faces : res | views::values) {
      ranges::sort(faces, [](const FontFace &x, const FontFace &y) { return x.path < y.path; });
    }
    return res;
  }();
  return index;
}
} // namespace

Result<path_t, String> System::getSystemFontFilePath(const String &faceName, const bool bold, const bool italic) {
  if (faceName.empty()) return std::unexpected("Face name cannot be empty.");

  const FontIndex &index = systemFontIndex();
  const auto it = index.find(asciiLower(faceName));
  if (it == index.end() || it->second.empty()) return std::unexpected("Font family not found.");

  return System::pickFace(it->second, bold, italic).path;
}

Vec<System::FontFileFace> System::readFontFaces(const Span<const u8> data) {
  const FontReader read = [&](const uint64_t offset, uint8_t *dst, const size_t size) {
    if (offset > data.size() || size > data.size() - offset) return false;
    std::memcpy(dst, data.data() + offset, size);
    return true;
  };

  Vec<FontFileFace> out;
  const Vec<uint64_t> offsets = fontOffsets(read);
  for (size_t i = 0; i < offsets.size(); ++i) {
    if (auto names = readFontNames(read, offsets[i])) {
      out.push_back({static_cast<int>(i), MOVE(names->families), names->style});
    }
  }
  return out;
}
