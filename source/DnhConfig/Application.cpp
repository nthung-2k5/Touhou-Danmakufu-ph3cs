#include "Main/Application.hpp"

#include <Core/Log.hpp>
#include "Input/Input.hpp"
#include "MainWindow.hpp"

using namespace danmakufu;

MainWindow* window;

bool Application::initializeImpl() {
  Log::initialize();
  window = new MainWindow();
  return window->isInitialized();
}

bool Application::loop() {
  Input::instance().update();
  return window->loop();
}

bool Application::onEvent(SDL_Event &event) {
  Input::instance().onEvent(event);
  return window->onEvent(event);
}

bool Application::finalize() {
  delete window;
  return true;
}
