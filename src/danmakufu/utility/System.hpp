#pragma once

#include "danmakufu/core/Time.hpp"

namespace danmakufu {
class System {
public:
  static void testSIMDSupport();

  // An x86 CPU's family, model and stepping from CPUID leaf 1, decoded as Intel and AMD define the displayed
  // values; nothing on other CPUs.
  struct CpuSignature {
    int family, model, stepping;
  };
  static Option<CpuSignature> getCpuSignature();

  static stdch::steady_clock::time_point cpuTime() { return stdch::steady_clock::now(); }

  // In millis
  static uint64_t getCpuTimeCount() {
    return stdch::duration_cast<stdch::milliseconds>(cpuTime().time_since_epoch()).count();
  }

  // Get a font filepath from family name and optional bold/italic style preference.
  static Result<path_t, String> getSystemFontFilePath(const String &faceName, bool bold = false, bool italic = false);

  struct FontStyle {
    bool regular{false};
    bool bold{false}; // any bold: semibold and extra bold too, see `weight`
    bool italic{false};
    bool plain{false}; // named just Regular, Bold, Italic or Bold Italic (not Narrow Bold, Semibold ...)
    int weight{400};   // 100-900, 700 being Bold

    [[nodiscard]] bool sameStyle(const FontStyle &o) const {
      return (regular && o.regular) || (bold == o.bold && italic == o.italic && plain == o.plain && weight == o.weight);
    }
  };

  // The face of a family for a bold/italic wish: of those with that very style the plainest one, closest to the usual weight;
  // without one the regular face, or else the first. `faces` must not be empty.
  template <typename Face>
  static const Face &pickFace(const Vec<Face> &faces, const bool bold, const bool italic) {
    const Face *best = nullptr;
    if (bold || italic) {
      const auto rank = [&](const Face &f) { return Pair<bool, int>{!f.plain, std::abs(f.weight - (bold ? 700 : 400))}; };
      for (const Face &face : faces) {
        if (face.bold == bold && face.italic == italic && (!best || rank(face) < rank(*best))) best = &face;
      }
    }
    if (best) return *best;
    for (const Face &face : faces) {
      if (face.regular) return face;
    }
    return faces.front();
  }

  // One font of an in-memory font file (.ttf/.otf/.ttc): its number in the file, its lowercase family names (IDs 1 and 16) and style.
  struct FontFileFace {
    int index{0};
    Vec<String> families;
    FontStyle style;
  };
  static Vec<FontFileFace> readFontFaces(Span<const u8> data);
};
} // namespace danmakufu
