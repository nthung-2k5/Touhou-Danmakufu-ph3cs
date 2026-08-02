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
  bool resizable;
};

//****************************************************************************
// BaseWindow
//****************************************************************************
class BaseWindow {
protected:
  SDL::Window mWindow;
  SDL::GPUDevice mGPUDevice;

  bool mInitialized{true};

  static void quit();

public:
  explicit BaseWindow(const WindowConfiguration &config);
  virtual ~BaseWindow() = default;

  bool isWindowVisible() const;

  void setWindowVisible(bool visible);

  virtual bool loop();

  virtual bool onEvent(const SDL::Event &event);

  void moveWindowCenter();

  bool isInitialized() const { return mInitialized; }
};
} // namespace danmakufu
