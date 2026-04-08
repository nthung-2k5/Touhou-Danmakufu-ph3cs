#include "Graphics.hpp"

#include "Camera.hpp"

#include "SystemPanel.hpp"
#include "Texture.hpp"

#include "Configuration/DnhConfiguration.hpp"
#include "Core/Exception.hpp"
#include "Core/Log.hpp"
#include "Main/Application.hpp"

#include <SDL3_image/SDL_image.h>

#include <glm/ext/matrix_clip_space.hpp>
#include <glm/ext/matrix_transform.hpp>

#include <globjects/Program.h>

using namespace danmakufu;
using namespace Magnum::Math::Literals;

//*******************************************************************
// Graphics
//*******************************************************************
float Graphics::g_dxCoordsMul_ = 1.0f;

Graphics::Graphics(): mCamera{new WorldCamera(*this)}, mCamera2D{new ScreenCamera(*this)} {
  mPreviousBlendMode = BlendMode::RESET;
}

Graphics::~Graphics() {
  DNH_LOG_DEBUG("Graphics: Finalizing");
  DNH_LOG_DEBUG("Graphics: Finalized.");
}

bool Graphics::initialize(const MainWindow *window, const GraphicsConfig &config) {
  DNH_LOG_DEBUG("Graphics: Initialize");

  Graphics &inst = instance();
  inst.mConfig = config;

  /*
  if (config.useDynamicScaling) {
          dxBackBufferW = config.sizeScreenDisplay_.x;
          dxBackBufferH = config.sizeScreenDisplay_.y;

          float coordRateX = dxBackBufferW / (float)config.sizeScreen_.x;
          float coordRateY = dxBackBufferH / (float)config.sizeScreen_.y;

          //g_dxCoordsMul_ = std::min(coordRateX, coordRateY);
          g_dxCoordsMul_ = 1.0f;
  }
  */

  // Check and set multisampling type

  pDevice_->GetRenderTarget(0, &pBackSurf_);
  pDevice_->GetDepthStencilSurface(&pZBuffer_);

  instance().mBufferManager.reset(new BufferManager());
  instance().mBufferManager->initialize(this);

  instance().resetCamera();
  instance().ResetDeviceState();
  instance().ResetDisplaySettings();

  instance().begin(true, true);
  instance().end();

  DNH_LOG_DEBUG("Graphics: Initialized");
  return true;
}

void Graphics::resetCamera() {
  if (mCamera) {
    mCamera->reset();
    mCamera->updateWorldViewMatrix();
    mCamera->updateProjectionMatrix();
    mCamera->updateViewProjectionMatrix();
  } else {
    static constexpr vec3 viewFrom{100, 300, -500};
    const mat4 viewMat = glm::lookAt(viewFrom, {0, 0, 0}, {0, -1, 0});

    static constexpr float FOV = glm::radians(45.0);
    const mat4 persMat = glm::perspective(FOV, static_cast<float>(renderWidth()) / renderHeight(), 10.0f, 2000.0f);

    mCameraData.viewMatrix = persMat * viewMat;
    mCameraData.projectionMatrix = mat4{};
    mCameraData.viewProjectionMatrix = mCameraData.viewMatrix;
    mCameraData.viewPosition = viewFrom;
  }

  if (mCamera2D) {
    mCamera2D->resetAll();
  }
}

void Graphics::ResetDeviceState() {
  cullingMode(CullMode::NONE);

  isLightingEnabled(true);
  mLightData.ambient = {.75f, .75f, .75f, 1.f};
  directionalLight({-1, -1, -1});

  antiAliasing(false);

  blendMode(BlendMode::ALPHA);

  depthTesting(false);
  depthWriting(false);

  fog(FogMode::None, {}, 0, 0, 0);

  updateDefaultFramebufferSize();
  resetViewport();
}

void Graphics::ResetDisplaySettings() {
  mWindowedDisplaySettings = {};
  mFullscreenDisplaySettings = {};
}

bool Graphics::begin(const bool clear) { return begin(true, clear); }

bool Graphics::begin(const bool bMainRender, const bool clear) {
  if (clear) clearFramebuffer();
  mMainRenderLoop = bMainRender;

  if (mCamera->isViewMatrixChanged() || mCamera->isProjectionMatrixChanged()) {
    if (mCamera->isViewMatrixChanged()) mCamera->updateWorldViewMatrix();
    if (mCamera->isProjectionMatrixChanged()) mCamera->updateProjectionMatrix();
    mCamera->updateViewProjectionMatrix();
  }

  // TODO: set all uniforms

  return true;
}

void Graphics::end() {
  globjects::VertexArray::unbind();
  globjects::Program::release();
}

void Graphics::clearFramebuffer() {
  if (mCurrentFramebuffer) {
    glClearColor(0.0f, 0.0f, 0.0f, 0.0f);
  } else {
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
  }

  glClearDepthf(1.0f);

  glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
}

void Graphics::clearFramebuffer(const irect rect) {
  glEnable(GL_SCISSOR_TEST);
  glScissor(rect.x(), mConfig.renderSize.y - (rect.y() + rect.height()), rect.width(), rect.height());

  clearFramebuffer();

  glDisable(GL_SCISSOR_TEST);
}

void Graphics::framebuffer(const Rc<Texture> &texture) {
  if (mCurrentFramebuffer == texture) return;

  if (texture && texture->type() != TextureType::RENDER_TARGET) {
    DNH_LOG_WARNING("Graphics: Attempted to set a non-render target texture as framebuffer.");
    return;
  }

  mCurrentFramebuffer = texture;
  if (!texture) {
    if (mDefaultFramebuffer) {
      mDefaultFramebuffer->framebuffer()->bind();
    } else {
      defaultFramebuffer();
    }
  } else {
    texture->framebuffer()->bind();
  }
}

void Graphics::defaultFramebuffer() { globjects::Framebuffer::defaultFBO()->bind(); }

void Graphics::updateDefaultFramebufferSize() {
  mDefaultFramebufferSize = uvec2{std::bit_ceil(renderWidth()), std::bit_ceil(renderHeight())};
}

void Graphics::isLightingEnabled(const bool enable) { mLightData.enable = enable; }

void Graphics::cullingMode(const CullMode mode) {
  if (mode == CullMode::NONE) {
    glDisable(GL_CULL_FACE);
  } else {
    glEnable(GL_CULL_FACE);

    glFrontFace(mode == CullMode::CLOCKWISE ? GL_CCW : GL_CW); // flippity flip
    glCullFace(GL_BACK);
  }
}

void Graphics::depthTesting(const bool enable) {
  if (enable) {
    glEnable(GL_DEPTH_TEST);
  } else {
    glDisable(GL_DEPTH_TEST);
  }
}

void Graphics::depthWriting(const bool enable) { glDepthMask(enable ? GL_TRUE : GL_FALSE); }

void Graphics::blendMode(const BlendMode mode, int stage) {
  if (mode == mPreviousBlendMode) return;

  // TODO: Handle RESET
  if (mPreviousBlendMode == BlendMode::RESET) {
    pDevice_->SetTextureStageState(stage, D3DTSS_COLOROP, D3DTOP_MODULATE);
    pDevice_->SetTextureStageState(stage, D3DTSS_COLORARG2, D3DTA_DIFFUSE);
    pDevice_->SetTextureStageState(stage, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
    pDevice_->SetTextureStageState(stage, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
    pDevice_->SetTextureStageState(stage, D3DTSS_ALPHAARG2, D3DTA_CURRENT);
    pDevice_->SetRenderState(D3DRS_SEPARATEALPHABLENDENABLE, TRUE);
  }
  mPreviousBlendMode = mode;

  pDevice_->SetTextureStageState(stage, D3DTSS_ALPHAOP, D3DTOP_MODULATE);
  pDevice_->SetTextureStageState(stage, D3DTSS_COLORARG1, D3DTA_TEXTURE);

  if (mode == BlendMode::NONE) {
    glDisable(GL_BLEND);
  } else {
    glEnable(GL_BLEND);
  }

  switch (mode) {
  case BlendMode::NONE: // No blending
    // Technically not needed if GL_BLEND is disabled, but for completeness:
    glBlendEquation(GL_FUNC_ADD);
    glBlendFuncSeparate(GL_ONE, GL_ZERO, GL_ONE, GL_ZERO);
    break;
  case BlendMode::ALPHA_INV: // Alpha + Invert
    // TODO: invert must be done in shader:
    // color = vec4(1.0 - texColor.rgb, texColor.a);
    [[fallthrough]];
  case BlendMode::ALPHA: // Alpha
    glBlendEquation(GL_FUNC_ADD);
    glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    break;
  case BlendMode::ADD_RGB: // Add - Alpha
    glBlendEquation(GL_FUNC_ADD);
    glBlendFuncSeparate(GL_ONE, GL_ONE, GL_ONE, GL_ONE);
    break;
  case BlendMode::ADD_ARGB: // Add + Alpha
    glBlendEquation(GL_FUNC_ADD);
    glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    break;
  case BlendMode::MULTIPLY: // Multiply
    glBlendEquation(GL_FUNC_ADD);
    glBlendFuncSeparate(GL_ZERO, GL_SRC_COLOR, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    break;
  case BlendMode::SUBTRACT: // Subtract
    glBlendEquation(GL_FUNC_REVERSE_SUBTRACT);
    glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    break;
  case BlendMode::SHADOW: // Invert + Multiply
    glBlendEquation(GL_FUNC_ADD);
    glBlendFuncSeparate(GL_ZERO, GL_ONE_MINUS_SRC_COLOR, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    break;
  case BlendMode::INV_DESTRGB: // Dest invert
    glBlendEquation(GL_FUNC_ADD);
    glBlendFuncSeparate(GL_ONE_MINUS_DST_COLOR, GL_ONE_MINUS_SRC_COLOR, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    break;
  case BlendMode::RESET:
    break;
  }

  // Reverse Subtract
  // glBlendEquation(GL_FUNC_REVERSE_SUBTRACT);
  // glBlendFunc(GL_SRC_ALPHA, GL_ONE);

  // Highlight
  // glBlendEquation(GL_FUNC_ADD);
  // glBlendFunc(GL_DST_COLOR, GL_ONE);
}

void Graphics::fogMode(const FogMode mode) { mFogData.mode = mode; }

bool Graphics::isFogEnabled() const { return mFogData.mode != FogMode::None; }

void Graphics::fog(const FogMode mode, const u8color4 color, const float start, const float end, const float density) {
  mFogData.mode = mode;
  mFogData.color = color;
  mFogData.start = start;
  mFogData.end = end;
  mFogData.density = density;
}

void Graphics::directionalLight(const vec3 direction) {
  mLightData.direction = direction;
  mLightData.ambient = {0.5f, 0.5f, 0.5f, 1.0f};
  mLightData.diffuse = {0.5f, 0.5f, 0.5f, 1.0f};
  mLightData.specular = {0.0f, 0.0f, 0.0f, 1.0f};
}

uint32_t Graphics::multisamples() const {
  int samples = 0;
  SDL_GL_GetAttribute(SDL_GL_MULTISAMPLESAMPLES, &samples);
  return static_cast<uint32_t>(samples);
}

void Graphics::antiAliasing(const bool enable) {
  if (enable) {
    glEnable(GL_MULTISAMPLE);
  } else {
    glDisable(GL_MULTISAMPLE);
  }
}

void Graphics::viewport(const int x, const int y, const int width, const int height) {
  glViewport(x, y, width, height);
  mViewportMatrix = glm::ortho(x, x + width, y + height, y);
}

void Graphics::resetViewport() { viewport(0, 0, renderWidth(), renderHeight()); }

vec2 Graphics::mousePosition() const {
  vec2 res{};
  SDL_GetMouseState(&res.x, &res.y);

  return res;
}

void Graphics::saveFramebufferToFile(const String &path) const {
  mCurrentFramebuffer->framebuffer()->bind(GL_READ_FRAMEBUFFER);

  const Box<SDL_Surface, decltype(&SDL_DestroySurface)> surface{
    SDL_CreateSurface(renderWidth(), renderHeight(), SDL_PIXELFORMAT_RGBA32), SDL_DestroySurface};
  if (!surface) {
    DNH_LOG_ERROR("Failed to create surface for saving framebuffer: {}", SDL_GetError());
    return;
  }

  // 2. Read the data
  glPixelStorei(GL_PACK_ALIGNMENT, 1); // Ensure no padding for odd widths
  glReadPixels(0, 0, renderWidth(), renderHeight(), GL_RGBA, GL_UNSIGNED_BYTE, surface->pixels);

  // 3. Flip the image vertically (OpenGL's origin is bottom-left)
  SDL_FlipSurface(surface.get(), SDL_FLIP_VERTICAL);

  // 4. Save the surface to a file
  if (!IMG_Save(surface.get(), path.c_str())) {
    DNH_LOG_ERROR("Failed to save framebuffer: {}", SDL_GetError());
  }

  mCurrentFramebuffer->framebuffer()->unbind(GL_READ_FRAMEBUFFER);
}

//*******************************************************************
// MainWindow
//*******************************************************************
MainWindow::MainWindow(const DnhConfiguration &config)
    : BaseWindow{{
        .title = config.windowTitle,
        .width = config.windowSize().x,
        .height = config.windowSize().y,
        .multiSamples = config.multiSamples,
        .resizable = false,
      }},
      mConfig{config} {
  if (config.showCursor) {
    SDL_ShowCursor();
  } else {
    SDL_HideCursor();
  }

  screenMode(config.screenMode, true);

  if (config.useVSync) {
    if (!SDL_GL_SetSwapInterval(-1) && !SDL_GL_SetSwapInterval(1)) { // Adaptive VSync first, then normal VSync
      DNH_LOG_ERROR("Failed to set VSync");
    }
  }
}

void MainWindow::toggleScreenMode() {
  if (mScreenMode == ScreenMode::WINDOWED) {
    screenMode(ScreenMode::FULLSCREEN);
  } else {
    screenMode(ScreenMode::WINDOWED);
  }
}

void MainWindow::screenMode(const ScreenMode mode, const bool allowRepeat) {
  if (!allowRepeat && mode == mScreenMode) return;

  Application::instance().isActive(true);

  if (!mConfig.borderlessFullscreen) {
    const SDL_DisplayMode *m = *SDL_GetFullscreenDisplayModes(SDL_GetDisplayForWindow(mWindow.get()), nullptr);
    SDL_SetWindowFullscreenMode(mWindow.get(), m);
  } else {
    SDL_SetWindowFullscreenMode(mWindow.get(), nullptr);
  }

  if (!SDL_SetWindowFullscreen(mWindow.get(), mode == ScreenMode::FULLSCREEN)) {
    throw Exception(std::format("Failed to change screen mode. {}", SDL_GetError()));
  }

  if (!mConfig.showCursor) {
    SDL_HideCursor();
  } else {
    SDL_ShowCursor();
  }

  mScreenMode = mode;
}

bool MainWindow::loop() { return BaseWindow::loop(); }

bool MainWindow::onEvent(SDL_Event &event) {
  switch (event.type) {
  case SDL_EVENT_WINDOW_MAXIMIZED:
    screenMode(ScreenMode::FULLSCREEN);
    return true;
  case SDL_EVENT_WINDOW_FOCUS_LOST:
    Application::instance().isActive(false);
    return true;
  case SDL_EVENT_WINDOW_FOCUS_GAINED:
    Application::instance().isActive(true);
    return true;
  default:
    return BaseWindow::onEvent(event);
  }
}
