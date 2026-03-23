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
  mWindow.reset(SDL_CreateWindow(config.title.c_str(), config.width, config.height,
                                 SDL_WINDOW_OPENGL | SDL_WINDOW_HIGH_PIXEL_DENSITY));
  if (!mWindow) NO_INIT

  SDL_SetWindowMinimumSize(mWindow.get(), config.minWidth.value_or(0), config.minHeight.value_or(0));
  SDL_SetWindowMaximumSize(mWindow.get(), config.maxWidth.value_or(0), config.maxHeight.value_or(0));
  SDL_SetWindowResizable(mWindow.get(), config.resizable);

  mGLContext.reset(SDL_GL_CreateContext(mWindow.get()));

  glbinding::initialize(SDL_GL_GetProcAddress);

  if (!mGLContext) NO_INIT

}

void BaseWindow::moveWindowCenter() const {
  SDL_SetWindowPosition(mWindow.get(), SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED);
}

static SDL_Rect getMonitorRect(const SDL_DisplayID id) {
  SDL_Rect rect;
  SDL_GetDisplayBounds(id, &rect);
  return rect;
}

SDL_Rect BaseWindow::getActiveMonitorRect() const { return getMonitorRect(SDL_GetDisplayForWindow(mWindow.get())); }

SDL_Rect BaseWindow::getPrimaryMonitorRect() { return getMonitorRect(SDL_GetPrimaryDisplay()); }

void BaseWindow::setMouseVisible(const bool visible) {
  if (visible) {
    SDL_ShowCursor();
  } else {
    SDL_HideCursor();
  }
}
