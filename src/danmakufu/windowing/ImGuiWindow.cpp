#include "danmakufu/windowing/ImGuiWindow.hpp"

#include <imgui.h>
#include <imgui_impl_sdl3.h>
#include <glad/gl.h>
#include <imgui_impl_opengl3.h>
#include <imgui_internal.h>

using namespace danmakufu;

#define NO_INIT                                                                                                        \
  {                                                                                                                    \
    mInitialized = false;                                                                                              \
    return;                                                                                                            \
  }

// ------------------------------------------------------------------------
bool BaseImGuiWindow::initializeImGui() {
  IMGUI_CHECKVERSION();

  if (!ImGui::CreateContext()) return false;

  mIo = &ImGui::GetIO();
  mIo->IniFilename = nullptr;          // Disable default save/load of imgui.ini
  mIo->ConfigDpiScaleFonts = true;     // Enable automatic DPI-based font scaling
  mIo->ConfigDpiScaleViewports = true; // Enable automatic DPI-based scaling of multi-viewports
  return true;
}

void BaseImGuiWindow::initializeSystemFonts() {
  if (!mIo || !ImGui::GetCurrentContext()) return;

  // The first of these that exists is the UI font; with none, ImGui keeps its built-in one.
  static constexpr const char *candidates[] = {
#ifdef _WIN32
    "C:/Windows/Fonts/arial.ttf",
    "C:/Windows/Fonts/segoeui.ttf",
#elifdef __APPLE__
    "/System/Library/Fonts/Supplemental/Arial.ttf",
    "/System/Library/Fonts/Helvetica.ttc",
#else
    "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",           // Debian, Ubuntu
    "/usr/share/fonts/dejavu-sans-fonts/DejaVuSans.ttf",         // Fedora
    "/usr/share/fonts/TTF/DejaVuSans.ttf",                       // Arch
    "/usr/share/fonts/truetype/liberation/LiberationSans-Regular.ttf",
    "/usr/share/fonts/liberation-sans/LiberationSans-Regular.ttf",
#endif
  };

  // The first of these that exists fills in the letters the UI font lacks: file names are often Japanese.
  static constexpr const char *japanese[] = {
#ifdef _WIN32
    "C:/Windows/Fonts/YuGothM.ttc",
    "C:/Windows/Fonts/meiryo.ttc",
    "C:/Windows/Fonts/msgothic.ttc",
#elifdef __APPLE__
    "/System/Library/Fonts/Hiragino Sans GB.ttc",
    "/System/Library/Fonts/Supplemental/Arial Unicode.ttf",
#else
    "/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc",    // Debian, Ubuntu
    "/usr/share/fonts/google-noto-sans-cjk-fonts/NotoSansCJK-Regular.ttc", // Fedora
    "/usr/share/fonts/noto-cjk/NotoSansCJK-Regular.ttc",         // Arch
#endif
  };

  const auto addFirst = [&](const Span<const char *const> files, const ImFontConfig &config) {
    for (const char *file : files) {
      std::error_code ec;
      if (fs::exists(file, ec) && mIo->Fonts->AddFontFromFileTTF(file, 0.0f, &config) != nullptr) return true;
    }
    return false;
  };

  if (!addFirst(candidates, {})) return;
  ImFontConfig fallback;
  fallback.MergeMode = true;
  addFirst(japanese, fallback);
}

void BaseImGuiWindow::setImGuiStyle(const ImGuiStyle &style) {
  if (ImGui::GetCurrentContext() == nullptr) return;

  ranges::copy(style.Colors, defaultStyleColors.begin());

  ImGui::GetStyle() = style;
}

bool BaseImGuiWindow::loop() {
  // With more than one GL window (e.g. the log window next to the game window) each has its own
  // context: make this window's current for the duration of the frame, then put back whatever was
  // current before so the caller's rendering carries on in the right context.
  SDL_Window *previousWindow = SDL_GL_GetCurrentWindow();
  SDL_GLContext previousContext = SDL_GL_GetCurrentContext();
  SDL_GL_MakeCurrent(mWindow.get(), mGLContext);

  ImGui_ImplOpenGL3_NewFrame();
  ImGui_ImplSDL3_NewFrame();
  ImGui::NewFrame();

  processGui();

  ImGui::Render();
  ImDrawData *drawData = ImGui::GetDrawData();
  const bool isMinimized = drawData->DisplaySize.x <= 0.0f || drawData->DisplaySize.y <= 0.0f;

  if (!isMinimized) {
    int width = 0, height = 0;
    SDL_GetWindowSizeInPixels(mWindow.get(), &width, &height);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(0, 0, width, height);
    glClearColor(0.f, 0.f, 0.f, 1.f);
    glClear(GL_COLOR_BUFFER_BIT);

    ImGui_ImplOpenGL3_RenderDrawData(drawData);
  }

  SDL_GL_SwapWindow(mWindow.get());

  if (previousContext && previousContext != mGLContext) SDL_GL_MakeCurrent(previousWindow, previousContext);

  return true;
}

bool BaseImGuiWindow::onEvent(const SDL::Event &event) {
  if (event.type == SDL::EVENT_KEY_DOWN) {
    if (event.key.key == SDLK_LALT || event.key.key == SDLK_RALT) {
      return true; // Prevent Alt key from triggering menu bar shortcuts (e.g. Alt+F for File menu)
    }
  }

  ImGui_ImplSDL3_ProcessEvent(&event);
  return true;
}

DnhImGuiWindow::DnhImGuiWindow(const WindowConfiguration &config)
    : BaseWindow{config}, BaseImGuiWindow{BaseWindow::window(), BaseWindow::glContext()} {
  if (!isInitialized()) return;

  if (!initializeImGui()) NO_INIT;

  if (!ImGui_ImplSDL3_InitForOpenGL(window().get(), glContext())) NO_INIT;

  if (!ImGui_ImplOpenGL3_Init("#version 460")) NO_INIT;

  initializeSystemFonts();
  ImGui::PushFont(Io()->Fonts->Fonts.front(), 0);
}

DnhImGuiWindow::~DnhImGuiWindow() {
  if (isInitialized()) {
    // Context is still alive here: BaseWindow's destructor (which destroys it) runs after this one.
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplSDL3_Shutdown();
    ImGui::DestroyContext();
  }
}

bool DnhImGuiWindow::loop() {
  BaseImGuiWindow::loop();
  return BaseWindow::loop();
}

bool DnhImGuiWindow::onEvent(const SDL::Event &event) {
  BaseImGuiWindow::onEvent(event);
  return BaseWindow::onEvent(event);
}

// ------------------------------------------------------------------------
void ImGuiExt::WrappedTooltip(const char *text) {
  if (!ImGui::BeginTooltip()) return;

  // A tooltip stays inside the window it is shown in, so its text may be as wide as that less the tooltip's own margins - and no
  // wider than is comfortable to read
  const ImGuiStyle &style = ImGui::GetStyle();
  const float margins = 2.0f * (style.WindowPadding.x + style.WindowBorderSize + style.DisplaySafeAreaPadding.x);
  const float width = ImMin(ImGui::GetFontSize() * 25.0f, ImGui::GetMainViewport()->WorkSize.x - margins);
  ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + ImMax(width, 1.0f));
  ImGui::TextUnformatted(text);
  ImGui::PopTextWrapPos();

  ImGui::EndTooltip();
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

    ImGui::GetWindowDrawList()->AddRect(
      frameRect.Min, frameRect.Max, ImColor(ImGui::GetStyleColorVec4(ImGuiCol_Border)), halfFrame.x
    );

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
