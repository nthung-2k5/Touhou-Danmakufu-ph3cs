#include "Window.hpp"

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

//****************************************************************************
// BaseWindow
//****************************************************************************
BaseWindow::BaseWindow(const WindowConfiguration &config)
    : mWindow{config.title.c_str(), {.x = config.width, .y = config.height}, SDL::WINDOW_HIGH_PIXEL_DENSITY} {
  // TODO: create a hidden window to cap the MSAA samples
  // if (config.multiSamples) {
  //   SDL::GL_SetAttribute(SDL::GL_MULTISAMPLEBUFFERS, 1);
  //   SDL::GL_SetAttribute(SDL::GL_MULTISAMPLESAMPLES, *config.multiSamples);
  // }
  //
  // SDL::GL_SetAttribute(SDL::GL_CONTEXT_MAJOR_VERSION, 3);
  // SDL::GL_SetAttribute(SDL::GL_CONTEXT_MINOR_VERSION, 3);
  // SDL::GL_SetAttribute(SDL::GL_CONTEXT_PROFILE_MASK, SDL::GL_CONTEXT_PROFILE_CORE);

  if (!mWindow) NO_INIT

  mWindow.SetMinimumSize({.x = config.minWidth.value_or(0), .y = config.minHeight.value_or(0)});
  mWindow.SetMaximumSize({.x = config.maxWidth.value_or(0), .y = config.maxHeight.value_or(0)});
  mWindow.SetResizable(config.resizable);

  mGPUDevice = {
    SDL::GPU_SHADERFORMAT_SPIRV | SDL::GPU_SHADERFORMAT_DXIL | SDL::GPU_SHADERFORMAT_MSL |
      SDL::GPU_SHADERFORMAT_METALLIB,
    true,
    nullptr,
  };

  if (!mGPUDevice) NO_INIT

  try {
    mGPUDevice.ClaimWindow(mWindow);
  } catch (...) NO_INIT

    mGPUDevice.SetSwapchainParameters(
      mWindow,
      SDL::GPU_SWAPCHAINCOMPOSITION_SDR,
      config.vsync.value_or(true) ? SDL::GPU_PRESENTMODE_VSYNC : SDL::GPU_PRESENTMODE_IMMEDIATE
    );
}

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
