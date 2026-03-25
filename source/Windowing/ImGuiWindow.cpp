#include "ImGuiWindow.hpp"

#include <SDL3/SDL.h>
#include <glbinding/gl/gl.h>
#include <imgui.h>
#include <imgui_impl_opengl3.h>
#include <imgui_impl_sdl3.h>
#include <imgui_internal.h>

using namespace gl;
using namespace danmakufu;

#define NO_INIT                                                                                                        \
  {                                                                                                                    \
    mInitialized = false;                                                                                              \
    return;                                                                                                            \
  }

// ------------------------------------------------------------------------

ImGuiAddFont::ImGuiAddFont(const String &name, const String &font, const float size, const GlyphRange &ranges)
    : ImGuiAddFont(name, font, size) {
  for (const auto &[from, to] : ranges) {
    rangesEx.push_back(from);
    rangesEx.push_back(to);
  }
  rangesEx.push_back(0);
}
// ------------------------------------------------------------------------
DnhImGuiWindow::DnhImGuiWindow(const WindowConfiguration &config) : BaseWindow(config) {
  if (!isInitialized()) return;
  IMGUI_CHECKVERSION();

  if (!ImGui::CreateContext()) NO_INIT

  Io = &ImGui::GetIO();
  Io->ConfigFlags |= ImGuiConfigFlags_DockingEnable;
  Io->IniFilename = nullptr;      // Disable default save/load of imgui.ini
  Io->ConfigDpiScaleFonts = true; // Enable automatic DPI-based font scaling (in docking branch: also scales non-font
  // sizes, but we bake a fixed style scale in resetFont() so it doesn't matter)
  Io->ConfigDpiScaleViewports =
      true; // Enable automatic DPI-based scaling of multi-viewports, so that on a 4K display the ImGui windows created
  // by other viewports are also scaled to be the right size (in docking branch: also scales non-font sizes,
  // but we bake a fixed style scale in resetFont() so it doesn't matter)

  if (!ImGui_ImplSDL3_InitForOpenGL(mWindow.get(), mGLContext.get())) NO_INIT;
  if (!ImGui_ImplOpenGL3_Init("#version 130")) NO_INIT;

  initializeSystemFonts();
}

DnhImGuiWindow::~DnhImGuiWindow() {
  ImGui_ImplOpenGL3_Shutdown();
  ImGui_ImplSDL3_Shutdown();
  ImGui::DestroyContext();
}

void DnhImGuiWindow::addUserFont(const ImGuiAddFont &font) { mUserFontData.push_back(font); }

void DnhImGuiWindow::resetFont() {
  initializeSystemFonts();

  if (!Io || !ImGui::GetCurrentContext()) return;

  // Setup scaling
  // const float scale = SDL_GetDisplayContentScale(SDL_GetDisplayForWindow(mWindow.get()));
  // ImGuiStyle &style = ImGui::GetStyle();
  // style.ScaleAllSizes(scale); // Bake a fixed style scale. (until we have a solution for dynamic style scaling,
  // changing this requires resetting Style + calling this again)

  Io->Fonts->Clear();
  mFontMap.clear();

  for (const auto &[name, font, size, rangesEx] : mUserFontData) {
    const char* baseFont = mSystemFontPathMap[font].c_str();

    if (rangesEx.empty()) {
      mFontMap[name] = Io->Fonts->AddFontFromFileTTF(baseFont, size);
    } else {
      mFontMap[name] = Io->Fonts->AddFontFromFileTTF(baseFont, size, nullptr, rangesEx.data());
    }
  }

  Io->Fonts->Build();
}

void DnhImGuiWindow::initializeSystemFonts() {
  if (mSystemFontPathMap.empty()) {
    for (const auto &i : {"Arial"}) {
      StringStream ss;
      ss <<
#ifdef _WIN32
          R"(C:\Windows\Fonts\)"
#elifdef __linux__
          "/usr/share/fonts/truetype/"
#elifdef __APPLE__
          "/System/Library/Fonts/"
#endif
         << i << ".ttf";
      mSystemFontPathMap[i] = ss.str();
    }
  }
}

void DnhImGuiWindow::setImGuiStyle(const ImGuiStyle &style) {
  if (ImGui::GetCurrentContext() == nullptr) return;

  std::copy_n(style.Colors, defaultStyleColors.size(), defaultStyleColors.data());

  ImGui::GetStyle() = style;
}

bool DnhImGuiWindow::loop() {
  ImGui_ImplOpenGL3_NewFrame();
  ImGui_ImplSDL3_NewFrame();
  ImGui::NewFrame();

  processGui();

  ImGui::EndFrame();
  glViewport(0, 0, static_cast<int>(Io->DisplaySize.x), static_cast<int>(Io->DisplaySize.y));
  glClearColor(0, 0, 0, 1);
  glClear(GL_COLOR_BUFFER_BIT);
  ImGui::Render();
  ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
  SDL_GL_SwapWindow(mWindow.get());
  return true;
}
bool DnhImGuiWindow::onEvent(SDL_Event &event) {
  switch (event.type) {
  case SDL_EVENT_KEY_DOWN:
    if (event.key.key == SDLK_LALT || event.key.key == SDLK_RALT) {
      return true;
    }
  case SDL_EVENT_WINDOW_DISPLAY_SCALE_CHANGED:
    resetFont();
    break;
  default:
    break;
  }
  ImGui_ImplSDL3_ProcessEvent(&event);
  return BaseWindow::onEvent(event);
}

// ------------------------------------------------------------------------
// https://github.com/ocornut/imgui/issues/1496#issuecomment-655048353
void ImGuiExt::BeginGroupPanel(ImVector<ImRect> *stack, const char *name, const ImVec2 &size) {
  ImGui::BeginGroup();

  const auto itemSpacing = ImGui::GetStyle().ItemSpacing;
  ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(0.0f, 0.0f));
  ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0.0f, 0.0f));

  const auto frameHeight = ImGui::GetFrameHeight();
  ImGui::BeginGroup();

  ImVec2 effectiveSize = size;
  effectiveSize.x = size.x < 0.0f ? ImGui::GetContentRegionAvail().x : size.x;

  ImGui::Dummy(ImVec2(effectiveSize.x, 0.0f));

  ImGui::Dummy(ImVec2(frameHeight * 0.5f, 0.0f));
  ImGui::SameLine(0.0f, 0.0f);
  ImGui::BeginGroup();
  ImGui::Dummy(ImVec2(frameHeight * 0.5f, 0.0f));
  ImGui::SameLine(0.0f, 0.0f);
  ImGui::TextUnformatted(name);
  const auto labelMin = ImGui::GetItemRectMin();
  const auto labelMax = ImGui::GetItemRectMax();
  ImGui::SameLine(0.0f, 0.0f);
  ImGui::Dummy(ImVec2(0.0, frameHeight + itemSpacing.y));
  ImGui::BeginGroup();

  // ImGui::GetWindowDrawList()->AddRect(labelMin, labelMax, IM_COL32(255, 0, 255, 255));

  ImGui::PopStyleVar(2);

  ImGui::GetCurrentWindow()->ContentRegionRect.Max.x -= frameHeight * 0.5f;
  ImGui::GetCurrentWindow()->WorkRect.Max.x -= frameHeight * 0.5f;
  ImGui::GetCurrentWindow()->InnerRect.Max.x -= frameHeight * 0.5f;

  ImGui::GetCurrentWindow()->Size.x -= frameHeight;

  const auto itemWidth = ImGui::CalcItemWidth();
  ImGui::PushItemWidth(ImMax(0.0f, itemWidth - frameHeight));

  stack->push_back(ImRect(labelMin, labelMax));
}
void ImGuiExt::EndGroupPanel(ImVector<ImRect> *stack) {
  ImGui::PopItemWidth();

  const auto itemSpacing = ImGui::GetStyle().ItemSpacing;

  ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(0.0f, 0.0f));
  ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0.0f, 0.0f));

  const auto frameHeight = ImGui::GetFrameHeight();

  ImGui::EndGroup();

  // ImGui::GetWindowDrawList()->AddRectFilled(ImGui::GetItemRectMin(), ImGui::GetItemRectMax(), IM_COL32(0, 255, 0,
  // 64), 4.0f);

  ImGui::EndGroup();

  ImGui::SameLine(0.0f, 0.0f);
  ImGui::Dummy(ImVec2(frameHeight * 0.5f, 0.0f));
  ImGui::Dummy(ImVec2(0.0, frameHeight - frameHeight * 0.5f - itemSpacing.y));

  ImGui::EndGroup();

  const auto itemMin = ImGui::GetItemRectMin();
  const auto itemMax = ImGui::GetItemRectMax();
  // ImGui::GetWindowDrawList()->AddRectFilled(itemMin, itemMax, IM_COL32(255, 0, 0, 64), 4.0f);

  auto labelRect = stack->back();
  stack->pop_back();

  auto imVec2Add = [](const ImVec2 &v1, const ImVec2 &v2) -> ImVec2 { return {v1.x + v2.x, v1.y + v2.y}; };
  auto imVec2Sub = [](const ImVec2 &v1, const ImVec2 &v2) -> ImVec2 { return {v1.x - v2.x, v1.y - v2.y}; };

  const auto halfFrame = ImVec2(frameHeight * 0.25f * 0.5f, frameHeight * 0.5f);
  const auto frameRect = ImRect(imVec2Add(itemMin, halfFrame), imVec2Sub(itemMax, ImVec2(halfFrame.x, 0.0f)));
  labelRect.Min.x -= itemSpacing.x;
  labelRect.Max.x += itemSpacing.x;

  for (int i = 0; i < 4; ++i) {
    switch (i) {
      // left half-plane
    case 0:
      ImGui::PushClipRect(ImVec2(-FLT_MAX, -FLT_MAX), ImVec2(labelRect.Min.x, FLT_MAX), true);
      break;
      // right half-plane
    case 1:
      ImGui::PushClipRect(ImVec2(labelRect.Max.x, -FLT_MAX), ImVec2(FLT_MAX, FLT_MAX), true);
      break;
      // top
    case 2:
      ImGui::PushClipRect(ImVec2(labelRect.Min.x, -FLT_MAX), ImVec2(labelRect.Max.x, labelRect.Min.y), true);
      break;
      // bottom
    case 3:
      ImGui::PushClipRect(ImVec2(labelRect.Min.x, labelRect.Max.y), ImVec2(labelRect.Max.x, FLT_MAX), true);
      break;
    default:
      break;
    }

    ImGui::GetWindowDrawList()->AddRect(frameRect.Min, frameRect.Max,
                                        ImColor(ImGui::GetStyleColorVec4(ImGuiCol_Border)), halfFrame.x);

    ImGui::PopClipRect();
  }

  ImGui::PopStyleVar(2);

  ImGui::GetCurrentWindow()->ContentRegionRect.Max.x += frameHeight * 0.5f;
  ImGui::GetCurrentWindow()->WorkRect.Max.x += frameHeight * 0.5f;
  ImGui::GetCurrentWindow()->InnerRect.Max.x += frameHeight * 0.5f;

  ImGui::GetCurrentWindow()->Size.x += frameHeight;

  ImGui::Dummy(ImVec2(0.0f, 0.0f));

  ImGui::EndGroup();
}
