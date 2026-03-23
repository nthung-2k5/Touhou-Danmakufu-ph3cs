#include "Main/Application.hpp"

#include "MainWindow.hpp"
#include "Archive/ArchiveFile.hpp"

using namespace danmakufu;

MainWindow* window;

bool Application::initializeImpl() {
  if (!ArchiveEncryption::init()) return false;
  window = new MainWindow();
  return window->isInitialized();
}

bool Application::loop() {
  return window->loop();
}

bool Application::onEvent(SDL_Event &event) {
  return window->onEvent(event);
}

bool Application::finalize() {
  delete window;
  return true;
}