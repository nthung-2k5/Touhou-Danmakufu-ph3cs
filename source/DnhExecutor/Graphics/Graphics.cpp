#include "Graphics.hpp"

#include "Camera.hpp"
#include "GLState.hpp"
#include "MainWindow.hpp"

#include "SystemPanel.hpp"
#include "Texture.hpp"

#include "Configuration/DnhConfiguration.hpp"
#include "Core/DisplayScaling.hpp"
#include "Core/Log.hpp"
#include "Main/Application.hpp"

#include <glm/ext/matrix_clip_space.hpp>

using namespace danmakufu;

float Graphics::gCoordinatesMultiplier = 1.0f;

Graphics::Graphics() : mCamera{new WorldCamera(*this)}, mCamera2D{new ScreenCamera(*this)} {}

Graphics::~Graphics() {
  DNH_LOG_DEBUG("Graphics: Finalizing");
  DNH_LOG_DEBUG("Graphics: Finalized.");
}

bool Graphics::initialize(const MainWindow *window, const GraphicsConfig &config) {
  DNH_LOG_DEBUG("Graphics: Initialize");

  Graphics &inst = instance();
  inst.mConfig = config;
  inst.mWindow = window;

  // The GL context was created, made current and loaded by BaseWindow; put it into the
  // renderer's baseline state and start the per-frame uniform ring.
  gl::installDebugCallback();
  GLState::instance().initialize();
  UniformStream::instance().initialize();

  inst.mBufferManager = std::make_unique<BufferManager>();

  inst.resetCamera();
  inst.resetDeviceState();
  inst.resetDisplaySettings();

  // The primary render target isn't created here - AssetRegistry::initialize() (called
  // right after this) constructs TextureManager, which builds it
  // and assigns it via defaultBackBufferRenderTarget(). Nothing above touches
  // mPrimaryRenderTarget.

  DNH_LOG_DEBUG("Graphics: Initialized");
  return true;
}

void Graphics::resetCamera() {
  mCamera->reset();
  mCamera->updateWorldViewMatrix();
  mCamera->updateProjectionMatrix();
  mCamera->updateViewProjectionMatrix();

  mCamera2D->resetAll();
}

void Graphics::resetDeviceState() {
  cullingMode(CullMode::NONE);
  blendMode(BlendMode::ALPHA);
  depthTesting(false);
  depthWriting(false);

  mFogData = FogData{
    .color = {0, 0, 0, 0},
    .start = 0,
    .end = 1,
    .density = 0,
    .mode = FogMode::None,
  };

  mLightData = LightData{
    .direction = {-1, -1, -1},
    .enable = 0,
    .ambient = {0.5f, 0.5f, 0.5f, 1.f},
    .diffuse = {0.5f, 0.5f, 0.5f, 1.f},
    .specular = {0, 0, 0, 1.f},
  };

  resetViewport();
}

void Graphics::resetDisplaySettings() {
  mWindowedDisplaySettings = DisplaySettings{};
  mFullscreenDisplaySettings = DisplaySettings{};
}

void Graphics::framebuffer(const Rc<Texture> &texture) {
  if (texture && texture->type() != TextureType::RENDER_TARGET) {
    DNH_LOG_WARNING("Graphics: Attempted to set a non-render-target texture as the active framebuffer.");
    return;
  }

  mCurrentFramebuffer = texture;
}

void Graphics::defaultFramebuffer() { mCurrentFramebuffer = nullptr; }

// Blend/cull/depth are applied per draw from each RenderObject's own state (see
// RenderObject::recordIndexed -> GLState::apply), not as standalone GPU calls. These setters only
// track the "current" value for scripts/debug UI that query it (e.g. a future
// ObjRender_GetBlendType) - they have no direct GPU effect by themselves.
void Graphics::cullingMode(const CullMode mode) { mPreviousCullMode = mode; }

void Graphics::depthTesting(const bool enable) { mPreviousDepthTest = enable; }

void Graphics::depthWriting(const bool enable) { mPreviousDepthWrite = enable; }

void Graphics::blendMode(const BlendMode mode) { mPreviousBlendMode = mode; }

void Graphics::viewport(const int x, const int y, const int width, const int height) {
  mViewportRect = irect{x, y, width, height};
  mViewportMatrix = glm::ortho(
    static_cast<float>(x), static_cast<float>(x + width), static_cast<float>(y + height), static_cast<float>(y)
  );
}

void Graphics::resetViewport() {
  viewport(0, 0, static_cast<int>(renderWidth()), static_cast<int>(renderHeight()));
  worldViewport(0, 0, static_cast<int>(renderWidth()), static_cast<int>(renderHeight()));
}

void Graphics::worldViewport(const int x, const int y, const int width, const int height) {
  mWorldViewportRect = irect{x, y, width, height};
  updateWorldMatrix();
}

void Graphics::worldShake(const vec2 offset) {
  mWorldShake = offset;
  updateWorldMatrix();
}

void Graphics::updateWorldMatrix() {
  // frame-local coordinates: (0,0) is the frame's top-left corner
  // (a window onto frame-local space that is moved by -shake shows the content moved by +shake)
  const float w = static_cast<float>(mWorldViewportRect.width()), h = static_cast<float>(mWorldViewportRect.height());
  mWorldViewportMatrix = glm::ortho(-mWorldShake.x, w - mWorldShake.x, h - mWorldShake.y, -mWorldShake.y);
}

vec2 Graphics::mousePosition() const {
  float x = 0.f, y = 0.f;
  SDL::GetMouseState(&x, &y);
  return vec2{x, y};
}

void Graphics::saveFramebufferToFile(const String &path) {
  if (!mPrimaryRenderTarget) return;

  const Texture &target = *mPrimaryRenderTarget;
  const u32 width = target.width();
  const u32 height = target.height();
  if (width == 0 || height == 0) return;

  // Render targets are top-row-first (see GLState's clip-origin note), so the readback is
  // already in image orientation - no flip.
  Vec<byte> pixels(static_cast<size_t>(width) * height * 4);
  glGetTextureImage(
    target.handle(), 0, GL_RGBA, GL_UNSIGNED_BYTE, static_cast<GLsizei>(pixels.size()), pixels.data()
  );

  try {
    const SDL::Surface surface{{.x = static_cast<int>(width), .y = static_cast<int>(height)}, SDL::PIXELFORMAT_RGBA32};
    for (u32 y = 0; y < height; ++y) {
      std::memcpy(
        static_cast<byte *>(surface->pixels) + static_cast<size_t>(y) * surface->pitch,
        pixels.data() + static_cast<size_t>(y) * width * 4,
        static_cast<size_t>(width) * 4
      );
    }
    try {
      SDL::Save(surface, path.c_str());
    } catch (const SDL::Error &err) {
      DNH_LOG_ERROR("Graphics: Failed to save framebuffer to [{}]: {}", path, err.str());
    }
  } catch (const SDL::Error &err) {
    DNH_LOG_ERROR("Graphics: Failed to create surface for saving framebuffer: {}", err.str());
  }
}
