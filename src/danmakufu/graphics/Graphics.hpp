#pragma once

#include "danmakufu/core/Macros.hpp"
#include "danmakufu/graphics/GLState.hpp"
#include "danmakufu/graphics/Pipeline.hpp"
#include "danmakufu/graphics/RenderState.hpp"
#include "danmakufu/graphics/UBO.hpp"
#include "danmakufu/graphics/VertexBuffer.hpp"

#include "danmakufu/core/Math.hpp"
#include "danmakufu/core/Types.hpp"

namespace danmakufu {
class AssetRegistry;
class TextRenderer;
class MainWindow;
class WorldCamera;
class ScreenCamera;
class Texture;
class Program;

struct GraphicsConfig {
  bool showWindow{true};
  bool showCursor{true};

  bool bWindowed{true};
  bool borderlessFullscreen{true};

  ivec2 renderSize{640, 480};
  ivec2 windowSize{640, 480};

  ColorMode colorMode{ColorMode::COLOR_MODE_32BIT};
  ScalingMode scalingMode{ScalingMode::BILINEAR};
  int multiSamples{0};

  bool vsync{false};
};

struct DisplaySettings {
  mat4 mDisplayMatrix{1.f};
  Rc<Program> shader;
};

class SystemInfoPanel;

class Graphics final {
  friend class WorldCamera;

public:
  static float gCoordinatesMultiplier;

private:
  // Everything that holds GL objects. initialize() makes them in this order and the destructor releases them in the
  // reverse one (Engine destroys this object while the window's GL context is still alive).
  GLState mGLState;
  PipelineCache mPipelines;
  UniformStream mUniforms;
  Box<AssetRegistry> mAssets;
  Box<TextRenderer> mTextRenderer;

  const MainWindow *mWindow{nullptr};
  GraphicsConfig mConfig;
  Rc<SystemInfoPanel> mSystemPanel;
  ScreenMode mScreenMode{ScreenMode::WINDOWED};

  bool mMainRenderLoop{true};
  bool mAllowFramebufferSwitch{true};
  BlendMode mPreviousBlendMode{BlendMode::RESET};
  CullMode mPreviousCullMode{CullMode::NONE};
  bool mPreviousDepthTest{false};
  bool mPreviousDepthWrite{false};

  Box<WorldCamera> mCamera;
  Box<ScreenCamera> mCamera2D;

  CameraData mCameraData{
    .viewProjectionMatrix = mat4{1.f},
    .viewMatrix = mat4{1.f},
    .projectionMatrix = mat4{1.f},
    .viewPosition = vec3{},
  };

  mat4 mViewportMatrix{1.f};
  irect mViewportRect;

  // Where the World layer (the STG playfield) is drawn: the stage frame on screen. Objects in it use
  // frame-local coordinates, so its matrix maps (0,0)-(width,height) onto that rectangle.
  mat4 mWorldViewportMatrix{1.f};
  irect mWorldViewportRect;
  vec2 mWorldShake{0.f};

  void updateWorldMatrix();

  //-----------------------------------------------------------

  Rc<Texture> mPrimaryRenderTarget;
  Rc<Texture> mSecondaryRenderTarget;
  Rc<Texture> mCurrentFramebuffer;

  DisplaySettings mWindowedDisplaySettings;
  DisplaySettings mFullscreenDisplaySettings;

  //-----------------------------------------------------------

  FogData mFogData{
    .color = {0, 0, 0, 0},
    .start = 0,
    .end = 1,
    .density = 0,
    .mode = FogMode::None,
  };

  LightData mLightData{
    .direction = {-1, -1, -1},
    .enable = 0,
    .ambient = {0.5f, 0.5f, 0.5f, 1.f},
    .diffuse = {0.5f, 0.5f, 0.5f, 1.f},
    .specular = {0, 0, 0, 1.f},
  };

public:
  Graphics();
  // Releases every GL object this object owns, directly or through the asset managers: glyph textures, the asset
  // managers (whose leak check counts what is still held outside them), the render targets, the GL plumbing.
  ~Graphics();

  // Brings up the GL state, the uniform stream, the asset managers (with the primary render target) and the text renderer.
  void initialize(const MainWindow &window, const GraphicsConfig &config);

  GLState &glState() { return mGLState; }

  PipelineCache &pipelines() { return mPipelines; }

  UniformStream &uniforms() { return mUniforms; }

  // Throw before initialize().
  AssetRegistry &assets();
  TextRenderer &textRenderer();

  GETTER(screenMode, mScreenMode)

  const GraphicsConfig &graphicsConfig() const { return mConfig; }

  // How the frame is scaled up to the window; may change while running (takes effect on the next frame).
  ScalingMode scalingMode() const { return mConfig.scalingMode; }

  void scalingMode(const ScalingMode mode) { mConfig.scalingMode = mode; }

  void systemPanel(const Rc<SystemInfoPanel> &panel) { mSystemPanel = panel; }

  void resetCamera();
  void resetDeviceState();
  void resetDisplaySettings();

  //-----------------------------------------------------------

  PROPERTY(secondaryRenderTarget, mSecondaryRenderTarget)

  Texture &defaultBackBufferRenderTarget() { return *mPrimaryRenderTarget; }

  // Shared-ownership accessor for call sites that need an Rc<Texture> alongside the other
  // render targets (e.g. FrameRenderer::render()'s layer accumulator), rather than the
  // shared_ptr aliasing-constructor workaround this needed back when mPrimaryRenderTarget
  // was a Box<Texture>.
  Rc<Texture> primaryRenderTarget() const { return mPrimaryRenderTarget; }

  void defaultBackBufferRenderTarget(Rc<Texture> texture) { mPrimaryRenderTarget = MOVE(texture); }

  void framebuffer(const Rc<Texture> &texture);
  void defaultFramebuffer();

  Rc<Texture> framebuffer() { return mCurrentFramebuffer; }

  DisplaySettings *windowedDisplaySettings() { return &mWindowedDisplaySettings; }

  DisplaySettings *fullscreenDisplaySettings() { return &mFullscreenDisplaySettings; }

  DisplaySettings *displaySettings() {
    return screenMode() == ScreenMode::WINDOWED ? &mWindowedDisplaySettings : &mFullscreenDisplaySettings;
  }

  //-----------------------------------------------------------

  // Render states
  void cullingMode(CullMode mode);
  void depthTesting(bool enable);
  void depthWriting(bool enable);

  BlendMode blendMode() const { return mPreviousBlendMode; }

  void blendMode(BlendMode mode);

  bool isMainRenderLoop() const { return mMainRenderLoop; }

  PROPERTY(allowFramebufferSwitch, mAllowFramebufferSwitch)

  FogData &fogState() { return mFogData; }

  LightData &lightState() { return mLightData; }

  void viewport(int x, int y, int width, int height);
  void resetViewport();

  const mat4 &viewportMatrix() const { return mViewportMatrix; }

  GETTER(viewportRect, mViewportRect)

  // The STG frame on screen (set by stage::StageInfo::SetStgFrameRect); defaults to the whole render area.
  void worldViewport(int x, int y, int width, int height);
  const mat4 &worldViewportMatrix() const { return mWorldViewportMatrix; }
  // Content inside the stage frame is drawn shifted by this many pixels (screen shake); the frame itself stays put.
  void worldShake(vec2 offset);
  GETTER(worldViewportRect, mWorldViewportRect)

  uvec2 renderSize() const { return mConfig.renderSize; }

  u32 renderWidth() const { return mConfig.renderSize.x; }

  u32 renderHeight() const { return mConfig.renderSize.y; }

  u32 windowWidth() const { return mConfig.windowSize.x; }

  u32 windowHeight() const { return mConfig.windowSize.y; }

  vec2 mousePosition() const;

  // Where a mouse position (as Input reports it: window coordinates) points to in the STG frame's own coordinates, the ones the
  // stage's objects have - through the letterbox and the frame rectangle (not the screen shake: a mouse that stands still points
  // to the same place however the picture is shaking). Outside the frame it is outside 0..width/height.
  [[nodiscard]] vec2 stageFromMouse(vec2 mouse) const;

  // Where a mouse position points to in the picture the game draws (the render area, 640x480 by default, y down) - the coordinates of
  // GetMouseX / GetMouseY. Outside the picture (in the letterbox, or off the window) it is outside 0..width/height.
  [[nodiscard]] vec2 frameFromMouse(vec2 mouse) const;

  // The size of the monitor the window is on, in pixels (GetMonitorWidth / GetMonitorHeight); 0, 0 if it cannot be told.
  [[nodiscard]] glm::ivec2 monitorSize() const;

  // The text on the window's title bar (SetWindowTitle).
  void windowTitle(const String &title);

  // Keeps the cursor inside the window (and hides it, if `hide`); false gives both back. Only while the window has the focus.
  void captureMouse(bool capture, bool hide);

  [[nodiscard]] bool windowHasFocus() const;

  const Box<WorldCamera> &camera() { return mCamera; }

  const Box<ScreenCamera> &camera2D() { return mCamera2D; }

  void saveFramebufferToFile(const String &path);
};
} // namespace danmakufu
