#pragma once

#include "danmakufu/core/Macros.hpp"

#include "danmakufu/windowing/Window.hpp"

// #define IMGUI_DISABLE_OBSOLETE_FUNCTIONS // TODO: move from vcpkg to CPM to allow this
#include <imgui.h>
#include <imgui_internal.h>

namespace danmakufu {
// ------------------------------------------------------------------------
class BaseImGuiWindow {
protected:
  ImGuiIO *mIo{nullptr};

  SDL::WindowRef mWindow;
  SDL_GLContext mGLContext; // not owned - the BaseWindow (or whoever created it) owns the context

  GETTER(window, mWindow);
  GETTER(glContext, mGLContext);
  GETTER(Io, mIo);

public:
  BaseImGuiWindow(const SDL::WindowRef window, const SDL_GLContext glContext)
      : mWindow{window}, mGLContext{glContext} {}

  virtual ~BaseImGuiWindow() = default;

  BaseImGuiWindow(const BaseImGuiWindow &other) = delete;
  BaseImGuiWindow &operator=(const BaseImGuiWindow &other) = delete;

  BaseImGuiWindow(BaseImGuiWindow &&other) noexcept = default;
  BaseImGuiWindow &operator=(BaseImGuiWindow &&other) noexcept = default;

  Array<ImVec4, ImGuiCol_COUNT> defaultStyleColors;

protected:
  bool initializeImGui();
  void initializeSystemFonts();

  virtual void setImGuiStyle(float scale) = 0;

  void setImGuiStyle(const ImGuiStyle &style);

  virtual void processGui() = 0;

public:
  virtual bool loop();
  virtual bool onEvent(const SDL::Event &event);
};

class DnhImGuiWindow : public BaseWindow, public BaseImGuiWindow {
protected:
  using BaseImGuiWindow::glContext;
  using BaseImGuiWindow::window;

public:
  explicit DnhImGuiWindow(const WindowConfiguration &config);
  ~DnhImGuiWindow() override;

  bool loop() override;
  bool onEvent(const SDL::Event &event) override;
};

namespace ImGuiExt { // NOLINT(*-identifier-naming)
void BeginGroupPanel(ImVector<ImRect> *stack, const char *name, const ImVec2 &size = ImVec2(0.0f, 0.0f));
void EndGroupPanel(ImVector<ImRect> *stack); // NOLINT(*-identifier-naming)

// A tooltip for a sentence or more: ImGui::SetTooltip draws one long line, which is cut off at the edge of the window.
void WrappedTooltip(const char *text); // NOLINT(*-identifier-naming)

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
