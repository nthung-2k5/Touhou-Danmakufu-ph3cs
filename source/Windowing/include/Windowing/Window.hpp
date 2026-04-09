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
  Box<SDL_Window, decltype(&SDL_DestroyWindow)> mWindow;
  Box<SDL_GLContextState, decltype(&SDL_GL_DestroyContext)> mGLContext;

  bool mInitialized{true};

  static void quit();

public:
  explicit BaseWindow(const WindowConfiguration &config);
  virtual ~BaseWindow() = default;

  bool isWindowVisible() const;

  void setWindowVisible(bool visible) const;

  virtual bool loop();

  virtual bool onEvent(SDL_Event &event);

  void moveWindowCenter() const;

  bool isInitialized() const { return mInitialized; }
};
} // namespace danmakufu
