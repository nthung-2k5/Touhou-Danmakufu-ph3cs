#include "danmakufu/interop/TextInterop.hpp"

#include "danmakufu/Engine.hpp"
#include "danmakufu/graphics/ArgbColor.hpp"
#include "danmakufu/graphics/FrameRenderer.hpp"
#include "danmakufu/graphics/Graphics.hpp"
#include "danmakufu/script/TextObject.hpp"
#include "danmakufu/interop/InteropSupport.hpp"
#include "danmakufu/scripting/ScriptWorld.hpp"
#include "danmakufu/text/TextRenderer.hpp"

using namespace danmakufu;
using namespace danmakufu::interop;

namespace {
script::TextObject *getText(const int32_t handle) { return dynamic_cast<script::TextObject *>(getObject(handle)); }
} // namespace

//****************************************************************************
// Tier 3: Text
//****************************************************************************
int32_t Dnh_Font_Load(const char *pathUtf8, const char *aliasUtf8) {
  if (!pathUtf8 || !*pathUtf8) return 0;
  return engine().graphics().textRenderer().addFontFromFile(pathUtf8, aliasUtf8 ? aliasUtf8 : "") ? 1 : 0;
}

int32_t Dnh_Text_Create() {
  auto obj = std::make_shared<script::TextObject>();
  return engine().scriptWorld().objects().add(MOVE(obj));
}

void Dnh_Text_SetText(const int32_t handle, const char *textUtf8) {
  if (script::TextObject *obj = getText(handle)) obj->SetText(textUtf8 ? String{textUtf8} : String{});
}

void Dnh_Text_SetFontSize(const int32_t handle, const int32_t size) {
  if (script::TextObject *obj = getText(handle)) obj->SetFontSize(size);
}

int32_t Dnh_Text_SetFontFamily(const int32_t handle, const char *familyUtf8) {
  script::TextObject *obj = getText(handle);
  if (!obj || !familyUtf8) return 0;
  return obj->SetFontType(String{familyUtf8}) ? 1 : 0;
}

void Dnh_Text_SetFontBold(const int32_t handle, const int32_t bold) {
  if (script::TextObject *obj = getText(handle)) obj->SetFontWeight(bold ? 700 : 400);
}

void Dnh_Text_SetFontItalic(const int32_t handle, const int32_t italic) {
  if (script::TextObject *obj = getText(handle)) obj->SetFontItalic(italic != 0);
}

void Dnh_Text_SetFontUnderline(const int32_t handle, const int32_t underline) {
  if (script::TextObject *obj = getText(handle)) obj->SetFontUnderLine(underline != 0);
}

void Dnh_Text_SetFontColorTop(const int32_t handle, const int32_t r, const int32_t g, const int32_t b) {
  if (script::TextObject *obj = getText(handle)) obj->SetFontColorTop(static_cast<byte>(r), static_cast<byte>(g), static_cast<byte>(b));
}

void Dnh_Text_SetFontColorBottom(const int32_t handle, const int32_t r, const int32_t g, const int32_t b) {
  if (script::TextObject *obj = getText(handle)) {
    obj->SetFontColorBottom(static_cast<byte>(r), static_cast<byte>(g), static_cast<byte>(b));
  }
}

void Dnh_Text_SetFontBorderWidth(const int32_t handle, const int32_t width) {
  if (script::TextObject *obj = getText(handle)) obj->SetFontBorderWidth(width);
}

void Dnh_Text_SetFontBorderType(const int32_t handle, const int32_t type) {
  if (script::TextObject *obj = getText(handle)) obj->SetFontBorderType(static_cast<TextBorderType>(type));
}

void Dnh_Text_SetFontBorderColor(const int32_t handle, const int32_t r, const int32_t g, const int32_t b) {
  if (script::TextObject *obj = getText(handle)) {
    obj->SetFontBorderColor(static_cast<byte>(r), static_cast<byte>(g), static_cast<byte>(b));
  }
}

void Dnh_Text_SetMaxWidth(const int32_t handle, const int32_t width) {
  if (script::TextObject *obj = getText(handle)) obj->SetMaxWidth(width);
}

void Dnh_Text_SetMaxHeight(const int32_t handle, const int32_t height) {
  if (script::TextObject *obj = getText(handle)) obj->SetMaxHeight(height);
}

void Dnh_Text_SetLinePitch(const int32_t handle, const float pitch) {
  if (script::TextObject *obj = getText(handle)) obj->SetLinePitch(pitch);
}

void Dnh_Text_SetSidePitch(const int32_t handle, const float pitch) {
  if (script::TextObject *obj = getText(handle)) obj->SetSidePitch(pitch);
}

void Dnh_Text_SetFixedWidth(const int32_t handle, const float width) {
  if (script::TextObject *obj = getText(handle)) obj->SetFixedWidth(width);
}

void Dnh_Text_SetHorizontalAlignment(const int32_t handle, const int32_t alignment) {
  if (script::TextObject *obj = getText(handle)) obj->SetHorizontalAlignment(static_cast<TextAlignment>(alignment));
}

void Dnh_Text_SetVerticalAlignment(const int32_t handle, const int32_t alignment) {
  if (script::TextObject *obj = getText(handle)) obj->SetVerticalAlignment(static_cast<TextAlignment>(alignment));
}

void Dnh_Text_SetTransCenter(const int32_t handle, const float x, const float y) {
  if (script::TextObject *obj = getText(handle)) obj->SetTransCenter(vec2{x, y});
}

void Dnh_Text_SetAutoTransCenter(const int32_t handle, const int32_t enable) {
  if (script::TextObject *obj = getText(handle)) obj->SetAutoTransCenter(enable != 0);
}

int32_t Dnh_Text_GetLineCount(const int32_t handle) {
  script::TextObject *obj = getText(handle);
  return obj ? static_cast<int32_t>(obj->GetTextCountCU().size()) : 0;
}

int32_t Dnh_Text_GetLineLength(const int32_t handle, const int32_t line) {
  script::TextObject *obj = getText(handle);
  if (!obj || line < 0) return 0;
  const Vec<size_t> counts = obj->GetTextCountCU();
  return static_cast<size_t>(line) < counts.size() ? static_cast<int32_t>(counts[static_cast<size_t>(line)]) : 0;
}

void Dnh_Text_SetSyntacticAnalysis(const int32_t handle, const int32_t enable) {
  if (script::TextObject *obj = getText(handle)) obj->SetSyntacticAnalysis(enable != 0);
}

void Dnh_Text_SetVertexColor(const int32_t handle, const int32_t r, const int32_t g, const int32_t b, const int32_t a) {
  if (script::TextObject *obj = getText(handle)) {
    const ArgbColor color = (static_cast<ArgbColor>(a) << 24) | (static_cast<ArgbColor>(r) << 16) |
                           (static_cast<ArgbColor>(g) << 8) | static_cast<ArgbColor>(b);
    obj->SetVertexColor(color);
  }
}

int32_t Dnh_Text_GetTotalWidth(const int32_t handle) {
  script::TextObject *obj = getText(handle);
  return obj ? static_cast<int32_t>(obj->GetTotalWidth()) : 0;
}

int32_t Dnh_Text_GetTotalHeight(const int32_t handle) {
  script::TextObject *obj = getText(handle);
  return obj ? static_cast<int32_t>(obj->GetTotalHeight()) : 0;
}
