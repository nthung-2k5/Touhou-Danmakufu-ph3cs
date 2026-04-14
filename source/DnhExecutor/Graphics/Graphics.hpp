#pragma once

#include "Configuration/DnhConfiguration.hpp"
#include "Types.hpp"
#include "UBO.hpp"
#include "VertexBuffer.hpp"

#include "Core/Math.hpp"
#include "Core/Types.hpp"
#include "Windowing/Window.hpp"

using namespace gl;

namespace danmakufu {
class MainWindow;
class WorldCamera;
class ScreenCamera;
class Texture;
class Shader;

//*******************************************************************
// GraphicsConfig
//*******************************************************************
struct GraphicsConfig {
  bool showWindow{true};
  bool showCursor{true};

  bool bWindowed{true};
  bool borderlessFullscreen{true};

  ivec2 renderSize{640, 480};
  ivec2 windowSize{640, 480};

  ColorMode colorMode{ColorMode::COLOR_MODE_32BIT};
  int multiSamples{0};

  bool vsync{false};
};

struct DisplaySettings {
  mat4 mDisplayMatrix;
  Rc<Shader> shader;
};

class SystemInfoPanel;

class Graphics final : public Singleton<Graphics> {
  friend class WorldCamera;
  friend class Singleton;

public:
  static float g_dxCoordsMul_;

private:
  MainWindow *mWindow;
  GraphicsConfig mConfig;
  Rc<SystemInfoPanel> mSystemPanel;
  ScreenMode mScreenMode;

  bool mMainRenderLoop{true};
  bool mAllowFramebufferSwitch{true};
  BlendMode mPreviousBlendMode;

  Rc<WorldCamera> mCamera;
  Rc<ScreenCamera> mCamera2D;

  CameraData mCameraData{
    .viewProjectionMatrix = mat4{1.f},
    .viewMatrix = mat4{1.f},
    .projectionMatrix = mat4{1.f},
    .viewPosition = vec3{},
  };

  mat4 mViewportMatrix;

  //-----------------------------------------------------------

  Rc<Texture> mDefaultFramebuffer;
  Rc<Texture> mCurrentFramebuffer;

  uvec2 mDefaultFramebufferSize{1024, 512};

  DisplaySettings mWindowedDisplaySettings;
  DisplaySettings mFullscreenDisplaySettings;

  //-----------------------------------------------------------

  Box<BufferManager> mBufferManager{nullptr};

  FogData mFogData{
    .color = {0, 0, 0, 0},
    .start = 0,
    .end = 1,
    .density = 0,
    .mode = FogMode::Linear,
  };

  LightData mLightData{
    .direction = {-1, -1, -1},
    .enable = 0,
    .ambient = {128, 128, 128, 255},
    .diffuse = {128, 128, 128, 255},
    .specular = {0, 0, 0, 255},
  };

public:
  Graphics();
  ~Graphics() override;

  static bool initialize(const MainWindow *window, const GraphicsConfig &config);

  GETTER(screenMode, mScreenMode)

  const GraphicsConfig &graphicsConfig() const { return mConfig; }

  void systemPanel(const Rc<SystemInfoPanel> &panel) { mSystemPanel = panel; }

  void resetCamera();
  void ResetDeviceState();
  void ResetDisplaySettings();

  bool begin(bool bMainRender, bool clear);
  bool begin(bool clear);
  void end();

  //-----------------------------------------------------------

  void clearFramebuffer();
  void clearFramebuffer(irect rect);

  PROPERTY(defaultBackBufferRenderTarget, mDefaultFramebuffer)

  void framebuffer(const Rc<Texture> &texture);
  void defaultFramebuffer();

  Rc<Texture> framebuffer() { return mCurrentFramebuffer; }

  ivec2 defaultRenderTargetSize() const { return mDefaultFramebufferSize; }

  DisplaySettings *windowedDisplaySettings() { return &mWindowedDisplaySettings; }

  DisplaySettings *fullscreenDisplaySettings() { return &mFullscreenDisplaySettings; }

  DisplaySettings *displaySettings() {
    return screenMode() == ScreenMode::WINDOWED ? &mWindowedDisplaySettings : &mFullscreenDisplaySettings;
  }

  void updateDefaultFramebufferSize();

  //-----------------------------------------------------------

  // Render states
  void isLightingEnabled(bool enable);
  void cullingMode(CullMode mode);
  void depthTesting(bool enable);
  void depthWriting(bool enable);

  BlendMode blendMode() const { return mPreviousBlendMode; }

  void blendMode(BlendMode mode, int stage = 0);

  void fogMode(FogMode mode);
  bool isFogEnabled() const;

  void fog(FogMode mode, u8color4 color, float start, float end, float density);

  bool isMainRenderLoop() const { return mMainRenderLoop; }

  PROPERTY(allowFramebufferSwitch, mAllowFramebufferSwitch)

  FogData &fogState() { return mFogData; }

  void directionalLight(vec3 direction);

  uint32_t multisamples() const;

  void antiAliasing(bool enable);

  void viewport(int x, int y, int width, int height);
  void resetViewport();

  const mat4 &viewportMatrix() const { return mViewportMatrix; }

  uvec2 renderSize() const { return mConfig.renderSize; }

  u32 renderWidth() const { return mConfig.renderSize.x; }

  u32 renderHeight() const { return mConfig.renderSize.y; }

  u32 windowWidth() const { return mConfig.windowSize.x; }

  u32 windowHeight() const { return mConfig.windowSize.y; }

  vec2 mousePosition() const;

  const Rc<WorldCamera> &camera() { return mCamera; }

  const Rc<ScreenCamera> &camera2D() { return mCamera2D; }

  void saveFramebufferToFile(const String &path) const;
};

//*******************************************************************
// MainWindow
//*******************************************************************
class MainWindow final : public BaseWindow {
  friend class Graphics;

  const DnhConfiguration &mConfig;
  ScreenMode mScreenMode;

public:
  explicit MainWindow(const DnhConfiguration &config);
  ~MainWindow() override = default;

  void toggleScreenMode();
  void screenMode(ScreenMode mode, bool allowRepeat = false);

  using BaseWindow::loop;
  using BaseWindow::onEvent;

  bool loop() override;
  bool onEvent(SDL_Event &event) override;
};
} // namespace danmakufu
