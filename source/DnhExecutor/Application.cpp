#include "Main/Application.hpp"

#include "Configuration/DnhConfiguration.hpp"
#include "Core/Path.hpp"
#include "Input/Input.hpp"
#include "MainWindow.hpp"
#include "Utility/System.hpp"

#include "Core/Log.hpp"
#include <quill/Frontend.h>
#include <quill/sinks/FileSink.h>

using namespace danmakufu;

static MainWindow *window;

bool Application::initialize() {
  System::testSIMDSupport();

  DnhConfiguration::initialize();

  const auto &config = DnhConfiguration::instance();
  Vec<Rc<quill::Sink>> sinks;

  if (config.writeLogToFile) {
    quill::FileSinkConfig cfg;
    cfg.set_open_mode('w');

    auto fileSink = quill::Frontend::create_or_get_sink<quill::FileSink>(
      Path::getExecutableNameWithoutExtension() + ".log", cfg, quill::FileEventNotifier{}
    );
    sinks.emplace_back(fileSink);
  }

  if (config.showLogWindow) {
    // TODO: Add log window
  }

  Log::initialize(sinks);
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
