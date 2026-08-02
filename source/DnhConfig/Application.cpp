#include "Main/Application.hpp"

#include "Core/Log.hpp"
#include "Input/Input.hpp"
#include "MainWindow.hpp"

using namespace danmakufu;

static MainWindow *window;

bool Application::initialize() {
  Log::initialize();
  window = new MainWindow();
  return window->isInitialized();
}

bool Application::loop() {
  Input::instance().update();
  return window->loop();
}

bool Application::onEvent(const SDL::Event &ev) {
  Input::instance().onEvent(ev);
  return window->onEvent(ev);
}

bool Application::finalize() {
  delete window;
  return true;
}
