#include "danmakufu/graphics/Graphics.hpp"

#include "danmakufu/graphics/Camera.hpp"
#include "danmakufu/text/TextRenderer.hpp"
#include "danmakufu/graphics/FrameRenderer.hpp"
#include "danmakufu/graphics/GLState.hpp"
#include "danmakufu/MainWindow.hpp"

#include "danmakufu/debug_ui/SystemPanel.hpp"
#include "danmakufu/graphics/Texture.hpp"

#include "danmakufu/AssetRegistry.hpp"
#include "danmakufu/configuration/DnhConfiguration.hpp"
#include "danmakufu/core/DisplayScaling.hpp"
#include "danmakufu/core/Exception.hpp"
#include "danmakufu/core/Log.hpp"
#include "danmakufu/main/Application.hpp"

#include <glm/ext/matrix_clip_space.hpp>
#include "danmakufu/Engine.hpp"

using namespace danmakufu;

float Graphics::gCoordinatesMultiplier = 1.0f;

Graphics::Graphics() : mCamera{new WorldCamera(*this)}, mCamera2D{new ScreenCamera(*this)} {}

void Graphics::initialize(const MainWindow &window, const GraphicsConfig &config) {
  DNH_LOG_DEBUG("Graphics: Initialize");

  Graphics &inst = *this;
  inst.mConfig = config;
  inst.mWindow = &window;

  // The GL context was created, made current and loaded by BaseWindow; put it into the
  // renderer's baseline state and start the per-frame uniform ring.
  gl::installDebugCallback();
  inst.mGLState.initialize();
  inst.mUniforms.initialize();

  inst.resetCamera();
  inst.resetDeviceState();
  inst.resetDisplaySettings();

  // The asset managers: TextureManager builds the primary render target from the render size set above and hands it
  // back through defaultBackBufferRenderTarget(). mAssets is set before initialize() runs, as a manager may look itself
  // up while it is being made.
  inst.mAssets = Box<AssetRegistry>(new AssetRegistry());
  inst.mAssets->initialize();

  inst.mTextRenderer = Box<TextRenderer>(new TextRenderer());

  DNH_LOG_DEBUG("Graphics: Initialized");
}

Graphics::~Graphics() {
  DNH_LOG_DEBUG("Graphics: Finalizing");

  // Glyph textures first, then the asset managers (whose leak check counts what is still held outside them), then this
  // object's own targets, then the GL plumbing every draw used.
  mTextRenderer.reset();
  if (mAssets) {
    mAssets->shutdown();
    mAssets.reset(); // destroys the managers in reverse construction order
  }

  mCurrentFramebuffer.reset();
  mSecondaryRenderTarget.reset();
  mPrimaryRenderTarget.reset();
  resetDisplaySettings();

  mPipelines.clear();
  mUniforms.shutdown();

  DNH_LOG_DEBUG("Graphics: Finalized.");
}

AssetRegistry &Graphics::assets() {
  if (!mAssets) throw Exception("Graphics::assets() called before Graphics::initialize().");
  return *mAssets;
}

TextRenderer &Graphics::textRenderer() {
  if (!mTextRenderer) throw Exception("Graphics::textRenderer() called before Graphics::initialize().");
  return *mTextRenderer;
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

namespace {
constexpr float DEPTH_RANGE_2D = 2048.f;
}

void Graphics::depthWriting(const bool enable) { mPreviousDepthWrite = enable; }

void Graphics::blendMode(const BlendMode mode) { mPreviousBlendMode = mode; }

void Graphics::viewport(const int x, const int y, const int width, const int height) {
  mViewportRect = irect{x, y, width, height};
  // The depth range is wide on purpose: a 2D object turned about its x or y axis (ObjRender_SetAngleXYZ) puts its corners at
  // +-sin(angle) * half its size in z, and the default [-1, 1] range would clip all of it but a sliver along the axis.
  mViewportMatrix = glm::ortho(
    static_cast<float>(x), static_cast<float>(x + width), static_cast<float>(y + height), static_cast<float>(y),
    -DEPTH_RANGE_2D, DEPTH_RANGE_2D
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
  mWorldViewportMatrix =
    glm::ortho(-mWorldShake.x, w - mWorldShake.x, h - mWorldShake.y, -mWorldShake.y, -DEPTH_RANGE_2D, DEPTH_RANGE_2D);
}

vec2 Graphics::mousePosition() const {
  float x = 0.f, y = 0.f;
  SDL::GetMouseState(&x, &y);
  return vec2{x, y};
}

vec2 Graphics::frameFromMouse(const vec2 mouse) const {
  if (!mWindow) return mouse;
  SDL_Window *window = mWindow->window().get();

  // The mouse is in window units, the picture in pixels (they differ on a high-density display).
  int pointsW = 0, pointsH = 0, pixelsW = 0, pixelsH = 0;
  SDL_GetWindowSize(window, &pointsW, &pointsH);
  SDL_GetWindowSizeInPixels(window, &pixelsW, &pixelsH);
  const glm::dvec2 pixel{
    pointsW > 0 ? mouse.x * pixelsW / pointsW : mouse.x, pointsH > 0 ? mouse.y * pixelsH / pointsH : mouse.y
  };

  const glm::dvec2 frame = frameFromWindow(
    engine().frameRenderer().displayFit(), pixel, glm::ivec2{static_cast<int>(renderWidth()), static_cast<int>(renderHeight())}
  );
  return vec2{static_cast<float>(frame.x), static_cast<float>(frame.y)};
}

glm::ivec2 Graphics::monitorSize() const {
  if (!mWindow) return {};
  SDL_Rect bounds{};
  const SDL_DisplayID display = SDL_GetDisplayForWindow(mWindow->window().get());
  if (display == 0 || !SDL_GetDisplayBounds(display, &bounds)) return {};
  return {bounds.w, bounds.h};
}

void Graphics::windowTitle(const String &title) {
  if (mWindow) SDL_SetWindowTitle(mWindow->window().get(), title.c_str());
}

vec2 Graphics::stageFromMouse(const vec2 mouse) const {
  const vec2 frame = frameFromMouse(mouse);

  // The stage frame sits at its rectangle. (Its content is drawn shifted by the shake, see updateWorldMatrix; that is left out on
  // purpose - the player would be steered back and forth by every frame of a shake.)
  return vec2{
    frame.x - static_cast<float>(mWorldViewportRect.x()),
    frame.y - static_cast<float>(mWorldViewportRect.y()),
  };
}

bool Graphics::windowHasFocus() const {
  return mWindow && (SDL_GetWindowFlags(mWindow->window().get()) & SDL_WINDOW_INPUT_FOCUS) != 0;
}

void Graphics::captureMouse(const bool capture, const bool hide) {
  if (!mWindow) return;
  SDL_SetWindowMouseGrab(mWindow->window().get(), capture);
  // Without a capture the cursor is what the game's own setting says (the config's "hide mouse cursor").
  const bool hidden = capture ? hide : !mConfig.showCursor;
  if (hidden) {
    SDL::HideCursor();
  } else {
    SDL::ShowCursor();
  }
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
