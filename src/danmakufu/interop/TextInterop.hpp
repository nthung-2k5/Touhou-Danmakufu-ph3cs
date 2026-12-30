#pragma once

#include "danmakufu/interop/Interop.hpp"

// --- Tier 3: Text (ObjText) ---
// Loads a .ttf/.otf/.ttc font file (including from archives) and registers it under its path,
// its OpenType family names, and optional alias (empty string = none). Returns 1 on success, 0 on failure.
DNH_INTEROP_API int32_t Dnh_Font_Load(const char *pathUtf8, const char *aliasUtf8);
DNH_INTEROP_API int32_t Dnh_Text_Create();
DNH_INTEROP_API void Dnh_Text_SetText(int32_t handle, const char *textUtf8);
DNH_INTEROP_API void Dnh_Text_SetFontSize(int32_t handle, int32_t size);
// ObjText_SetFontType: the font family by name, among the installed fonts. 1 if it was found and is in use now, 0 if not (the font stays as it was).
DNH_INTEROP_API int32_t Dnh_Text_SetFontFamily(int32_t handle, const char *familyUtf8);
DNH_INTEROP_API void Dnh_Text_SetFontBold(int32_t handle, int32_t bold);
DNH_INTEROP_API void Dnh_Text_SetFontItalic(int32_t handle, int32_t italic);
DNH_INTEROP_API void Dnh_Text_SetFontUnderline(int32_t handle, int32_t underline);
DNH_INTEROP_API void Dnh_Text_SetFontColorTop(int32_t handle, int32_t r, int32_t g, int32_t b);
DNH_INTEROP_API void Dnh_Text_SetFontColorBottom(int32_t handle, int32_t r, int32_t g, int32_t b);
DNH_INTEROP_API void Dnh_Text_SetFontBorderWidth(int32_t handle, int32_t width);
DNH_INTEROP_API void Dnh_Text_SetFontBorderType(int32_t handle, int32_t type); // danmakufu::TextBorderType
DNH_INTEROP_API void Dnh_Text_SetFontBorderColor(int32_t handle, int32_t r, int32_t g, int32_t b);
DNH_INTEROP_API void Dnh_Text_SetMaxWidth(int32_t handle, int32_t width);
DNH_INTEROP_API void Dnh_Text_SetMaxHeight(int32_t handle, int32_t height);
DNH_INTEROP_API void Dnh_Text_SetLinePitch(int32_t handle, float pitch);
DNH_INTEROP_API void Dnh_Text_SetSidePitch(int32_t handle, float pitch);
DNH_INTEROP_API void Dnh_Text_SetFixedWidth(int32_t handle, float width);
DNH_INTEROP_API void Dnh_Text_SetHorizontalAlignment(int32_t handle, int32_t alignment); // danmakufu::TextAlignment
DNH_INTEROP_API void Dnh_Text_SetVerticalAlignment(int32_t handle, int32_t alignment);
DNH_INTEROP_API void Dnh_Text_SetSyntacticAnalysis(int32_t handle, int32_t enable);
DNH_INTEROP_API void Dnh_Text_SetVertexColor(int32_t handle, int32_t r, int32_t g, int32_t b, int32_t a);
// ObjText_SetTransCenter / SetAutoTransCenter: the point the text turns and scales about (the middle of the text when auto).
DNH_INTEROP_API void Dnh_Text_SetTransCenter(int32_t handle, float x, float y);
DNH_INTEROP_API void Dnh_Text_SetAutoTransCenter(int32_t handle, int32_t enable);
// ObjText_GetTextLengthCU / CUL: how many lines the laid-out text has, and how many glyphs (code units) each has.
DNH_INTEROP_API int32_t Dnh_Text_GetLineCount(int32_t handle);
DNH_INTEROP_API int32_t Dnh_Text_GetLineLength(int32_t handle, int32_t line);
DNH_INTEROP_API int32_t Dnh_Text_GetTotalWidth(int32_t handle);
DNH_INTEROP_API int32_t Dnh_Text_GetTotalHeight(int32_t handle);
