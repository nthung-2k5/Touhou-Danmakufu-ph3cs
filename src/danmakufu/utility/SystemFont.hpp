#pragma once



namespace danmakufu {
//================================================================
// Font
//
// A previous Asset-based Font/Font::Loader lived here, but had zero constructors
// anywhere in the tree (not wired into any manager, no std::make_shared<Font> call site) and
// its ctor silently discarded the size/style parameters it declared - entirely dead code,
// removed rather than fixed in place. The real text path (text/TextRenderer.cpp) doesn't
// use it: TextRenderer caches glyph *textures*, and the open fonts separately via
// TextRenderer::font (TextRenderer.cpp), one SDL::Font per font file and size, shared by every Text.
//
// If a Font asset type returns, its identity is (path, size, style), not just the path -
// AssetManager<T>::getOrCreateFromFile(String key, const String &path, Args&&...) exists
// specifically for this case:
//   static String key(Str path, float size, SDL::FontStyleFlags style)
//     { return std::format("{}|{}|{}", path, size, +style); }
//   getOrCreateFromFile<Font::Loader>(Font::key(path, size, style), path, size, style);
//
// SystemFont::GOTHIC/MINCHO below are what survives of the removed class -
// TextRenderer::defaultFontPath (text/TextRenderer.cpp) genuinely uses GOTHIC as the default font. These are absolute OS
// paths (e.g. C:\Windows\Fonts\meiryo.ttc), which Path::sanitize() rejects and FileManager
// cannot resolve - system fonts are loaded directly (SDL::Font{path, size}), bypassing
// FileManager entirely, same as TextRenderer::initializeSystemFonts presumably already does.
namespace SystemFont {
#ifdef SDL_PLATFORM_WINDOWS
static constexpr auto GOTHIC = R"(C:\Windows\Fonts\meiryo.ttc)";
static constexpr auto MINCHO = R"(C:\Windows\Fonts\yumin.ttf)";
#elif SDL_PLATFORM_MACOS
static constexpr auto GOTHIC = "/System/Library/Fonts/Supplemental/Hiragino Sans W3.ttc";
static constexpr auto MINCHO = "/System/Library/Fonts/Supplemental/Hiragino Mincho ProN.ttc";
#elif SDL_PLATFORM_LINUX // this is for Ubuntu/Debian/Mint only, sorry other distros :((
static constexpr auto GOTHIC = "/usr/share/fonts/truetype/noto/NotoSansCJK-Regular.ttc";
static constexpr auto MINCHO = "/usr/share/fonts/truetype/noto/NotoSerifCJK-Regular.ttc";
#endif
} // namespace SystemFont
} // namespace danmakufu
