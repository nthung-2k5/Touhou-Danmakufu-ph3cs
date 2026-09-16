#include "ImGuiWindow.hpp"

#include <imgui.h>
#include <imgui_impl_sdl3.h>
#include <imgui_impl_sdlgpu3.h>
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
    mIo->Fonts->AddFontFromFileTTF(ss.str().c_str());
  }
}

void BaseImGuiWindow::setImGuiStyle(const ImGuiStyle &style) {
  if (ImGui::GetCurrentContext() == nullptr) return;

  ranges::copy(style.Colors, defaultStyleColors.begin());

  ImGui::GetStyle() = style;
}

bool BaseImGuiWindow::loop() {
  ImGui_ImplSDLGPU3_NewFrame();
  ImGui_ImplSDL3_NewFrame();
  ImGui::NewFrame();

  processGui();

  ImGui::Render();
  ImDrawData *drawData = ImGui::GetDrawData();
  const bool isMinimized = drawData->DisplaySize.x <= 0.0f || drawData->DisplaySize.y <= 0.0f;

  SDL::GPUCommandBuffer commandBuffer = mGPUDevice.AcquireCommandBuffer(); // Acquire a GPU command buffer

  const SDL::GPUTexture swapchainTexture = commandBuffer.WaitAndAcquireSwapchainTexture(mWindow, nullptr, nullptr);

  if (swapchainTexture && !isMinimized) {
    // This is mandatory: call ImGui_ImplSDLGPU3_PrepareDrawData() to upload the vertex/index buffer!
    ImGui_ImplSDLGPU3_PrepareDrawData(drawData, commandBuffer);

    const SDL::GPUColorTargetInfo targetInfo = {
      .texture = swapchainTexture,
      .mip_level = 0,
      .layer_or_depth_plane = 0,
      .clear_color = SDL::FColor{0, 0, 0, 1},
      .load_op = SDL::GPU_LOADOP_CLEAR,
      .store_op = SDL::GPU_STOREOP_STORE,
      .cycle = false,
    };
    SDL::GPURenderPass renderPass = commandBuffer.BeginRenderPass({{targetInfo}}, None);

    ImGui_ImplSDLGPU3_RenderDrawData(drawData, commandBuffer, renderPass);

    renderPass.End();
  }

  commandBuffer.Submit();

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
    : BaseWindow{config}, BaseImGuiWindow{BaseWindow::window(), BaseWindow::gpuDevice()} {
  if (!isInitialized()) return;

  if (!initializeImGui()) NO_INIT;

  if (!ImGui_ImplSDL3_InitForSDLGPU(window().get())) NO_INIT;

  ImGui_ImplSDLGPU3_InitInfo initInfo = {
    .Device = gpuDevice().get(),
    .ColorTargetFormat = gpuDevice().GetSwapchainTextureFormat(window()),
    .MSAASamples = SDL::GPU_SAMPLECOUNT_1,
    .SwapchainComposition = SDL::GPU_SWAPCHAINCOMPOSITION_SDR,
    .PresentMode = SDL::GPU_PRESENTMODE_VSYNC,
  };

  if (!ImGui_ImplSDLGPU3_Init(&initInfo)) NO_INIT;

  initializeSystemFonts();
  ImGui::PushFont(Io()->Fonts->Fonts.front(), 0);
}

DnhImGuiWindow::~DnhImGuiWindow() {
  if (isInitialized()) {
    gpuDevice().WaitForIdle();
    ImGui_ImplSDLGPU3_Shutdown();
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
