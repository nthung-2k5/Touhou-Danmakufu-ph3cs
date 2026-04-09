#include "Window.hpp"

#include <glbinding/glbinding.h>

using namespace danmakufu;

#define NO_INIT                                                                                                        \
  {                                                                                                                    \
    mInitialized = false;                                                                                              \
    return;                                                                                                            \
  }

void BaseWindow::quit() {
  SDL_Event event = {SDL_EVENT_QUIT};
  SDL_PushEvent(&event);
}

//****************************************************************************
// BaseWindow
//****************************************************************************
BaseWindow::BaseWindow(const WindowConfiguration &config)
    : mWindow{nullptr, &SDL_DestroyWindow}, mGLContext{nullptr, &SDL_GL_DestroyContext} {
  // TODO: create a hidden window to cap the MSAA samples
  if (config.multiSamples) {
    SDL_GL_SetAttribute(SDL_GL_MULTISAMPLEBUFFERS, 1);
    SDL_GL_SetAttribute(SDL_GL_MULTISAMPLESAMPLES, *config.multiSamples);
  }

  SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);

  mWindow.reset(SDL_CreateWindow(
    config.title.c_str(), config.width, config.height, SDL_WINDOW_OPENGL | SDL_WINDOW_HIGH_PIXEL_DENSITY
  ));
  if (!mWindow) NO_INIT

  SDL_SetWindowMinimumSize(mWindow.get(), config.minWidth.value_or(0), config.minHeight.value_or(0));
  SDL_SetWindowMaximumSize(mWindow.get(), config.maxWidth.value_or(0), config.maxHeight.value_or(0));
  SDL_SetWindowResizable(mWindow.get(), config.resizable);

  mGLContext.reset(SDL_GL_CreateContext(mWindow.get()));

  glbinding::initialize(SDL_GL_GetProcAddress);

  if (!mGLContext) NO_INIT
}

bool BaseWindow::isWindowVisible() const { return (SDL_GetWindowFlags(mWindow.get()) & SDL_WINDOW_HIDDEN) == 0U; }

void BaseWindow::setWindowVisible(const bool visible) const {
  if (visible) {
    SDL_ShowWindow(mWindow.get());
  } else {
    SDL_HideWindow(mWindow.get());
  }
}

bool BaseWindow::loop() { return true; }

bool BaseWindow::onEvent(SDL_Event &event) {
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

void BaseWindow::moveWindowCenter() const {
  SDL_SetWindowPosition(mWindow.get(), SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED);
}

static SDL_Rect getMonitorRect(const SDL_DisplayID id) {
  SDL_Rect rect;
  SDL_GetDisplayBounds(id, &rect);
  return rect;
}
