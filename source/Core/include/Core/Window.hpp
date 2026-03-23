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
  virtual ~BaseWindow() = default;
  explicit BaseWindow(const WindowConfiguration& config);

  [[nodiscard]] bool isWindowVisible() const { return !(SDL_GetWindowFlags(mWindow.get()) & SDL_WINDOW_HIDDEN); }
  void setWindowVisible(const bool visible) const {
    if (visible) {
      SDL_ShowWindow(mWindow.get());
    } else {
      SDL_HideWindow(mWindow.get());
    }
  }

  virtual bool loop() { return true; }
  virtual bool onEvent(SDL_Event &event) {
    switch (event.type) {
    case SDL_EVENT_QUIT:
      return false;
    case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
      if (event.window.windowID == SDL_GetWindowID(mWindow.get())) return false;
    default:
      break;
    }
    return true;
  }

  void moveWindowCenter() const;

  [[nodiscard]] bool isInitialized() const { return mInitialized; }

  [[nodiscard]] SDL_Rect getActiveMonitorRect() const;
  static SDL_Rect getPrimaryMonitorRect();
  static void setMouseVisible(bool visible);
};
} // namespace danmakufu
