#include "danmakufu/MainWindow.hpp"

#include "danmakufu/configuration/DnhConfiguration.hpp"
#include "danmakufu/core/Exception.hpp"
#include "danmakufu/core/Log.hpp"
#include "danmakufu/graphics/FrameRenderer.hpp"
#include "danmakufu/utility/FpsController.hpp"
#include "danmakufu/Engine.hpp"

using namespace danmakufu;

MainWindow::MainWindow(Application &application, const DnhConfiguration &config)
    : BaseWindow{{
        .title = config.windowTitle,
        .width = config.windowSize().x,
        .height = config.windowSize().y,
        .multiSamples = config.multiSamples,
        .vsync = config.useVSync,
        .resizable = false,
      }},
      mApplication{application}, mConfig{config} {
  if (config.showCursor) {
    SDL::ShowCursor();
  } else {
    SDL::HideCursor();
  }

  screenMode(config.screenMode, true);
}

void MainWindow::toggleScreenMode() {
  if (mScreenMode == ScreenMode::WINDOWED) {
    screenMode(ScreenMode::FULLSCREEN);
  } else {
    screenMode(ScreenMode::WINDOWED);
  }
}

void MainWindow::screenMode(const ScreenMode mode, const bool allowRepeat) {
  if (!allowRepeat && mode == mScreenMode) return;

  mApplication.isActive(true);

  if (!mConfig.borderlessFullscreen) {
    if (const SDL::DisplayMode *m = window().GetDisplay().GetFullscreenModes().front()) {
      window().SetFullscreenMode(*m);
    } else {
      window().SetFullscreenMode(None);
    }
  } else {
    window().SetFullscreenMode(None);
  }

  try {
    SDL::SetWindowFullscreen(window().get(), mode == ScreenMode::FULLSCREEN);
  } catch (const SDL::Error &err) {
    throw Exception(std::format("Failed to change screen mode. {}", err.what()));
  }

  if (!mConfig.showCursor) {
    SDL::HideCursor();
  } else {
    SDL::ShowCursor();
  }

  mScreenMode = mode;
}

bool MainWindow::loop() {
  if (!BaseWindow::loop()) return false;

  int pixelWidth = 0, pixelHeight = 0;
  SDL_GetWindowSizeInPixels(window().get(), &pixelWidth, &pixelHeight);

  // A minimized window reports 0x0 - nothing to present into.
  if (pixelWidth > 0 && pixelHeight > 0) {
    const float deltaSeconds = 1.0f / static_cast<float>(std::max(1, engine().fps().fps()));
    engine().frameRenderer().render(
      uvec2{static_cast<u32>(pixelWidth), static_cast<u32>(pixelHeight)}, deltaSeconds
    );
  }

  swapBuffers();

  return true;
}

bool MainWindow::onEvent(const SDL::Event &event) {
  switch (event.type) {
  case SDL::EVENT_WINDOW_MAXIMIZED:
    screenMode(ScreenMode::FULLSCREEN);
    return true;
  case SDL::EVENT_WINDOW_FOCUS_LOST:
    mApplication.isActive(false);
    return true;
  case SDL::EVENT_WINDOW_FOCUS_GAINED:
    mApplication.isActive(true);
    return true;
  default:
    return BaseWindow::onEvent(event);
  }
}