#pragma once

namespace danmakufu {

struct WindowConfiguration {
  String title;
  int width;
  int height;
  Option<int> minWidth;
  Option<int> minHeight;
  Option<int> maxWidth;
  Option<int> maxHeight;
  Option<int> multiSamples;
  Option<bool> vsync;
  bool resizable;
};

class DnhImGuiWindow;

class BaseWindow {
  SDL::Window mWindow;
  SDL::GPUDevice mGPUDevice;

  bool mInitialized{true};

protected:
  friend DnhImGuiWindow;

  SDL::WindowRef window() const { return mWindow; }

  SDL::GPUDeviceRef gpuDevice() const { return mGPUDevice; }

  static void quit();

public:
  explicit BaseWindow(const WindowConfiguration &config);
  virtual ~BaseWindow() = default;

  bool isWindowVisible() const;

  void setWindowVisible(bool visible);

  virtual bool loop();

  virtual bool onEvent(const SDL::Event &event);

  void moveWindowCenter();

  GETTER(isInitialized, mInitialized);
};
} // namespace danmakufu
