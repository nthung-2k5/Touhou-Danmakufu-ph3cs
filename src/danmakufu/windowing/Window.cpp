#include "danmakufu/windowing/Window.hpp"

#include "danmakufu/core/Log.hpp"

#include <glad/gl.h>

using namespace danmakufu;

#define NO_INIT                                                                                                        \
  {                                                                                                                    \
    mInitialized = false;                                                                                              \
    return;                                                                                                            \
  }

void BaseWindow::quit() {
  SDL::Event event = {SDL::EVENT_QUIT};
  SDL::PushEvent(&event);
}

namespace {
// Context attributes must be set before the window is created. The window itself renders
// into offscreen FBOs (see graphics/FrameRenderer.cpp) and only blits to the default
// framebuffer, so it needs no depth/stencil bits of its own; MSAA lives on the FBOs.
SDL::Window createGLWindow(const WindowConfiguration &config) {
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 4);
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 6);
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
  SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 0);
  SDL_GL_SetAttribute(SDL_GL_STENCIL_SIZE, 0);
#ifndef NDEBUG
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_FLAGS, SDL_GL_CONTEXT_DEBUG_FLAG);
#endif

  return SDL::Window{
    config.title.c_str(), {.x = config.width, .y = config.height}, SDL::WINDOW_OPENGL | SDL::WINDOW_HIGH_PIXEL_DENSITY
  };
}
} // namespace

BaseWindow::BaseWindow(const WindowConfiguration &config) : mWindow{createGLWindow(config)} {
  if (!mWindow) {
    DNH_LOG_ERROR("Failed to create the window: {}", SDL_GetError());
    NO_INIT
  }

  mWindow.SetMinimumSize({.x = config.minWidth.value_or(0), .y = config.minHeight.value_or(0)});
  mWindow.SetMaximumSize({.x = config.maxWidth.value_or(0), .y = config.maxHeight.value_or(0)});
  mWindow.SetResizable(config.resizable);

  mGLContext = SDL_GL_CreateContext(mWindow.get());
  if (!mGLContext) {
    DNH_LOG_ERROR("Failed to create an OpenGL 4.6 core context: {}", SDL_GetError());
    NO_INIT
  }

  SDL_GL_MakeCurrent(mWindow.get(), mGLContext);

  if (!gladLoadGL(reinterpret_cast<GLADloadfunc>(SDL_GL_GetProcAddress))) {
    DNH_LOG_ERROR("Failed to load the OpenGL functions: {}", SDL_GetError());
    NO_INIT
  }

  // vsync: 1 = on, 0 = off. Adaptive (-1) is not requested - falls back to 0/1 semantics.
  SDL_GL_SetSwapInterval(config.vsync.value_or(true) ? 1 : 0);
}

BaseWindow::~BaseWindow() {
  if (mGLContext) SDL_GL_DestroyContext(mGLContext);
}

void BaseWindow::makeCurrent() const { SDL_GL_MakeCurrent(mWindow.get(), mGLContext); }

void BaseWindow::positionRightOf(const BaseWindow &other) {
  int x = 0, y = 0, w = 0, h = 0;
  SDL_GetWindowPosition(other.mWindow.get(), &x, &y);
  SDL_GetWindowSize(other.mWindow.get(), &w, &h);
  SDL_SetWindowPosition(mWindow.get(), x + w + 8, y);
}

void BaseWindow::swapBuffers() const { SDL_GL_SwapWindow(mWindow.get()); }

bool BaseWindow::isWindowVisible() const { return (mWindow.GetFlags() & SDL::WINDOW_HIDDEN) == 0U; }

void BaseWindow::setWindowVisible(const bool visible) {
  if (visible) {
    mWindow.Show();
  } else {
    mWindow.Hide();
  }
}

bool BaseWindow::loop() { return true; }

bool BaseWindow::onEvent(const SDL::Event &event) {
  switch (event.type) {
  case SDL::EVENT_QUIT:
    return false;
  case SDL::EVENT_WINDOW_CLOSE_REQUESTED:
    if (event.window.windowID == mWindow.GetID()) return false;
  default:
    break;
  }
  return true;
}

void BaseWindow::moveWindowCenter() {
  mWindow.SetPosition({.x = SDL::WINDOWPOS_CENTERED, .y = SDL::WINDOWPOS_CENTERED});
}
