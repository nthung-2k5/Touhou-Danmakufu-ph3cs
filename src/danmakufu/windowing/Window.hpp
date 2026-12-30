#pragma once

#include "danmakufu/core/Macros.hpp"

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
  SDL_GLContext mGLContext{nullptr}; // OpenGL 4.6 core context, current on the creating (main) thread

  bool mInitialized{true};

protected:
  friend DnhImGuiWindow;

  SDL::WindowRef window() const { return mWindow; }

  SDL_GLContext glContext() const { return mGLContext; }

  // Presents the back buffer (call after all drawing for the frame is done).
  void swapBuffers() const;

public:
  // Makes this window's GL context current on the calling thread (needed when several GL windows
  // exist and another one was used last).
  void makeCurrent() const;

  // Places this window just to the right of `other` (top-aligned), for secondary tool windows.
  void positionRightOf(const BaseWindow &other);

protected:

  static void quit();

public:
  explicit BaseWindow(const WindowConfiguration &config);
  virtual ~BaseWindow();

  BaseWindow(const BaseWindow &) = delete;
  BaseWindow &operator=(const BaseWindow &) = delete;

  bool isWindowVisible() const;

  void setWindowVisible(bool visible);

  virtual bool loop();

  virtual bool onEvent(const SDL::Event &event);

  void moveWindowCenter();

  GETTER(isInitialized, mInitialized);
};
} // namespace danmakufu
