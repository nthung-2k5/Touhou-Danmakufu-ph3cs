#include "danmakufu/main/Application.hpp"

#include "danmakufu/archive/ArchiveFile.hpp"
#include "danmakufu/apps/archiver/MainWindow.hpp"

#include "danmakufu/core/Log.hpp"

using namespace danmakufu;

static MainWindow *window;

bool Application::initialize() {
  Log::initialize();
  if (!ArchiveEncryption::init()) return false;
  window = new MainWindow();
  return window->isInitialized();
}

bool Application::loop() { return window->loop(); }

bool Application::onEvent(const SDL::Event &ev) { return window->onEvent(ev); }

bool Application::finalize() {
  delete window;
  return true;
}