#pragma once

#include "Window.hpp"

#include <SDL3/SDL.h>
#include <imgui.h>
#include <imgui_internal.h>

namespace danmakufu {
struct ImGuiAddFont {
  using GlyphRange = Vec<Pair<ImWchar, ImWchar>>;

  String name;

  String font;
  float size;

  Vec<ImWchar> rangesEx;

  ImGuiAddFont(String name, String font, const float size) : name(MOVE(name)), font(MOVE(font)), size(size) {}

  ImGuiAddFont(const String &name, const String &font, float size, const GlyphRange &ranges);
};

// ------------------------------------------------------------------------

class DnhImGuiWindow : public BaseWindow {
protected:
  ImGuiIO *Io{nullptr};

  HashMap<String, String> mSystemFontPathMap;
  Vec<ImGuiAddFont> mUserFontData;
  HashMap<String, ImFont *> mFontMap;

public:
  Array<ImVec4, ImGuiCol_COUNT> defaultStyleColors;

protected:
  void addUserFont(const ImGuiAddFont &font);
  void initializeSystemFonts();

  virtual void resetFont();

  virtual void setImGuiStyle(float scale) = 0;

  void setImGuiStyle(const ImGuiStyle &style);

  virtual void processGui() = 0;

public:
  explicit DnhImGuiWindow(const WindowConfiguration &config);
  ~DnhImGuiWindow() override;

  bool loop() override;
  bool onEvent(SDL_Event &event) override;

  HashMap<String, ImFont *> &getFontMap() { return mFontMap; }

  ImFont *getFont(const String &name) { return mFontMap[name]; }
};

namespace ImGuiExt { // NOLINT(*-identifier-naming)
void BeginGroupPanel(ImVector<ImRect> *stack, const char *name, const ImVec2 &size = ImVec2(0.0f, 0.0f));
void EndGroupPanel(ImVector<ImRect> *stack); // NOLINT(*-identifier-naming)

template <typename T>
  requires std::is_enum_v<T>
bool EnumRadioButton(const char *label, T *currentVal, T buttonVal) {
  if (ImGui::RadioButton(label, *currentVal == buttonVal)) {
    *currentVal = buttonVal;
    return true;
  }
  return false;
}

template <typename Fn>
  requires std::is_function_v<void(Fn())>
void Disabled(const bool disable, Fn fnInnerGui) { // NOLINT(*-identifier-naming)
  if (disable) ImGui::BeginDisabled();
  fnInnerGui();
  if (disable) ImGui::EndDisabled();
}
} // namespace ImGuiExt
} // namespace danmakufu
