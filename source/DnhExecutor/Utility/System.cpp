#include "System.hpp"

#include "Core/Exception.hpp"
#include "Core/Unicode.hpp"

#include <SDL3/SDL_cpuinfo.h>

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
struct FontFace {
  path_t path;
  bool regular{false};
  bool bold{false};
  bool italic{false};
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

// Registers the faces of the font whose table directory starts at `offset`.
void indexFont(std::ifstream &file, const uint64_t offset, const path_t &path, FontIndex &index) {
  uint8_t header[12];
  if (!readAt(file, offset, header, sizeof(header))) return;

  const uint32_t version = be32(header);
  if (version != 0x00010000 && version != 0x4F54544F /*OTTO*/ && version != 0x74727565 /*true*/) return;

  const uint16_t tableCount = be16(header + 4);
  Vec<uint8_t> directory(static_cast<size_t>(tableCount) * 16);
  if (!readAt(file, offset + 12, directory.data(), directory.size())) return;

  uint32_t nameOffset = 0;
  uint32_t nameLength = 0;
  for (size_t i = 0; i < tableCount; ++i) {
    const uint8_t *record = directory.data() + i * 16;
    if (be32(record) == 0x6E616D65 /*name*/) {
      nameOffset = be32(record + 8);
      nameLength = be32(record + 12);
      break;
    }
  }
  if (nameLength < 6 || nameLength > (1u << 22)) return;

  Vec<uint8_t> table(nameLength);
  if (!readAt(file, nameOffset, table.data(), table.size())) return;

  const uint16_t recordCount = be16(table.data() + 2);
  const uint32_t stringBase = be16(table.data() + 4);
  if (6 + static_cast<size_t>(recordCount) * 12 > table.size()) return;

  // name IDs: 1 family, 2 subfamily, 16 typographic family, 17 typographic subfamily
  Vec<String> families;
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

    if (nameId == 1 || nameId == 16) {
      families.push_back(MOVE(text));
    } else if (nameId == 2 && subfamily.empty()) {
      subfamily = asciiLower(text);
    } else if (nameId == 17 && typoSubfamily.empty()) {
      typoSubfamily = asciiLower(text);
    }
  }

  const String &style = typoSubfamily.empty() ? subfamily : typoSubfamily;
  const bool bold = style.find("bold") != String::npos;
  const bool italic = style.find("italic") != String::npos || style.find("oblique") != String::npos;
  const bool regular = !bold && !italic && (style.empty() || style == "regular" || style == "normal");
  for (const String &family : families) {
    auto &faces = index[asciiLower(family)];
    // collections list the same family under several name IDs/languages: keep one entry per file+style
    if (ranges::none_of(faces, [&](const FontFace &f) {
          return f.path == path && f.regular == regular && f.bold == bold && f.italic == italic;
        })) {
      faces.push_back({path, regular, bold, italic});
    }
  }
}

void readFamiliesFromMemory(Span<const u8> data, const uint64_t offset, Vec<String> &out) {
  if (offset + 12 > data.size()) return;
  const uint8_t *header = data.data() + offset;

  const uint32_t version = be32(header);
  if (version != 0x00010000 && version != 0x4F54544F /*OTTO*/ && version != 0x74727565 /*true*/) return;

  const uint16_t tableCount = be16(header + 4);
  if (offset + 12 + static_cast<uint64_t>(tableCount) * 16 > data.size()) return;

  uint32_t nameOffset = 0;
  uint32_t nameLength = 0;
  for (size_t i = 0; i < tableCount; ++i) {
    const uint8_t *record = header + 12 + i * 16;
    if (be32(record) == 0x6E616D65 /*name*/) {
      nameOffset = be32(record + 8);
      nameLength = be32(record + 12);
      break;
    }
  }
  if (nameLength < 6 || nameLength > (1u << 22) || static_cast<uint64_t>(nameOffset) + nameLength > data.size()) return;

  const uint8_t *table = data.data() + nameOffset;
  const uint16_t recordCount = be16(table + 2);
  const uint32_t stringBase = be16(table + 4);
  if (6 + static_cast<size_t>(recordCount) * 12 > nameLength) return;

  for (size_t i = 0; i < recordCount; ++i) {
    const uint8_t *record = table + 6 + i * 12;
    const uint16_t platform = be16(record);
    const uint16_t nameId = be16(record + 6);
    const uint32_t length = be16(record + 8);
    const uint32_t start = stringBase + be16(record + 10);
    if (nameId != 1 && nameId != 16) continue;
    if (start + length > nameLength) continue;

    const uint8_t *strData = table + start;
    String text;
    if (platform == 3 || platform == 0) {
      std::u16string wide(length / 2, u'\0');
      for (size_t k = 0; k < wide.size(); ++k) wide[k] = static_cast<char16_t>(be16(strData + k * 2));
      text = Unicode::toUtf8(wide);
    } else if (platform == 1) {
      text.assign(reinterpret_cast<const char *>(strData), length);
      if (ranges::any_of(text, [](const unsigned char c) { return c >= 0x80; })) continue;
    } else {
      continue;
    }
    if (!text.empty() && ranges::none_of(out, [&](const String &existing) { return existing == text; })) {
      out.push_back(MOVE(text));
    }
  }
}

void indexFontFile(const path_t &path, FontIndex &index) {
  std::ifstream file(path, std::ios::binary);
  if (!file) return;

  uint8_t header[12];
  if (!readAt(file, 0, header, sizeof(header))) return;

  if (be32(header) == 0x74746366 /*ttcf*/) {
    const uint32_t count = std::min<uint32_t>(be32(header + 8), 64);
    Vec<uint8_t> offsets(static_cast<size_t>(count) * 4);
    if (!readAt(file, 12, offsets.data(), offsets.size())) return;
    for (size_t i = 0; i < count; ++i) indexFont(file, be32(offsets.data() + i * 4), path, index);
  } else {
    indexFont(file, 0, path, index);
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

  const auto &faces = it->second;
  if (bold || italic) {
    if (const auto exact = ranges::find_if(faces, [&](const FontFace &f) { return f.bold == bold && f.italic == italic; });
        exact != faces.end()) {
      return exact->path;
    }
  }
  // Prefer the family's regular face; otherwise any face of it.
  const auto regular = ranges::find_if(faces, [](const FontFace &f) { return f.regular; });
  return (regular != faces.end() ? *regular : faces.front()).path;
}

Vec<String> System::readFontFamilyNames(const Span<const u8> data) {
  Vec<String> out;
  if (data.size() < 12) return out;

  if (be32(data.data()) == 0x74746366 /*ttcf*/) {
    const uint32_t count = std::min<uint32_t>(be32(data.data() + 8), 64);
    if (12 + static_cast<size_t>(count) * 4 > data.size()) return out;
    for (size_t i = 0; i < count; ++i) {
      readFamiliesFromMemory(data, be32(data.data() + 12 + i * 4), out);
    }
  } else {
    readFamiliesFromMemory(data, 0, out);
  }
  return out;
}
