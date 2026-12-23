// ImGuiExt::WrappedTooltip (Windowing/ImGuiWindow.cpp), laid out by ImGui without a window or a graphics card.
#include <doctest/doctest.h>

#include "Windowing/ImGuiWindow.hpp"

#include <imgui.h>
#include <imgui_internal.h>

using namespace danmakufu;

namespace {
// About as long as the longest hint of the config window
constexpr const char *HINT =
  "In a stage the player walks to the mouse cursor. Left button bombs; right button turns the mouse control off and on. "
  "Arrow keys take over while pressed.";

// Whether the tooltip `show` opens with the mouse at `mouse` lies inside a window of `window` pixels
template <class Show> bool fits(const ImVec2 window, const ImVec2 mouse, Show show) {
  ImGui::CreateContext();
  ImGuiIO &io = ImGui::GetIO();
  io.IniFilename = nullptr;
  io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures; // (nothing is drawn, so no texture is ever asked for)
  io.DisplaySize = window;

  for (int frame = 0; frame < 4; ++frame) { // a window's size is known from its second frame on
    io.DeltaTime = 1.f / 60.f;
    io.AddMousePosEvent(mouse.x, mouse.y);
    ImGui::NewFrame();
    ImGui::PushFont(nullptr, 16); // as the config window
    show();
    ImGui::PopFont();
    ImGui::Render();
  }

  bool found = false, inside = true;
  for (const ImGuiWindow *w : ImGui::GetCurrentContext()->Windows) {
    if (!(w->Flags & ImGuiWindowFlags_Tooltip) || !w->Active) continue;
    found = true;
    inside = inside && w->Pos.x >= 0 && w->Pos.y >= 0 && w->Pos.x + w->Size.x <= window.x && w->Pos.y + w->Size.y <= window.y;
    // all of the text is in it: nothing is left to scroll to
    inside = inside && w->ContentSize.x <= w->InnerRect.GetWidth() && w->ContentSize.y <= w->InnerRect.GetHeight();
  }
  ImGui::DestroyContext();
  return found && inside;
}
} // namespace

TEST_CASE("tooltip: a long hint stays inside the window wherever the mouse is") {
  // the config window as it opens, at its smallest, and enlarged
  for (const ImVec2 window : {ImVec2{560, 600}, ImVec2{440, 320}, ImVec2{1280, 720}}) {
    for (const float x : {0.f, 0.5f, 0.99f}) {
      for (const float y : {0.f, 0.5f, 0.99f}) {
        CAPTURE(window.x);
        CAPTURE(x);
        CAPTURE(y);
        CHECK(fits(window, {window.x * x, window.y * y}, [] { ImGuiExt::WrappedTooltip(HINT); }));
      }
    }
  }

  // what it replaces does not fit the config window
  CHECK_FALSE(fits({560, 600}, {100, 100}, [] { ImGui::SetTooltip("%s", HINT); }));
}
