#include "danmakufu/main/Application.hpp"

#include <chrono>
#include <iostream>
#include <thread>

#define SDL3PP_MAIN_USE_CLASS_CALLBACKS
#include <SDL3pp/SDL3pp_main.h>

using namespace danmakufu;

#ifdef _WIN32
// Laptops with two graphics chips (an integrated one and a discrete one) pick the integrated chip for a program unless the driver is
// told otherwise. The NVIDIA (Optimus) and AMD (PowerXpress / Switchable Graphics) drivers look for these two exported values in the
// executable at start-up and, when set, run the program on the discrete chip. They must be exported from the executable itself, which
// is why they sit here (this file is compiled into it) and not in a library.
extern "C" {
__declspec(dllexport) unsigned long NvOptimusEnablement = 1;
__declspec(dllexport) int AmdPowerXpressRequestHighPerformance = 1;
}
#endif

SDL::AppResult Application::Init() {
  SDL::Init(SDL::INIT_VIDEO | SDL::INIT_AUDIO | SDL::INIT_EVENTS | SDL::INIT_GAMEPAD | SDL::INIT_JOYSTICK);

  return initialize() ? SDL::APP_CONTINUE : SDL::APP_FAILURE;
}

SDL::AppResult Application::Iterate() {
  if (!isActive() && !runUnfocused()) {
    std::this_thread::sleep_for(std::chrono::milliseconds(10));
    return SDL::APP_CONTINUE;
  }

  try {
    if (!loop()) return SDL::APP_SUCCESS;
  } catch (const std::exception &e) {
    std::cout << e.what() << '\n';
    return SDL::APP_FAILURE;
  }
  return SDL::APP_CONTINUE;
}

SDL::AppResult Application::Event(const SDL::Event &ev) {
  switch (ev.type) {
  case SDL::EVENT_WINDOW_FOCUS_LOST:
    isActive(false);
    break;
  case SDL::EVENT_WINDOW_FOCUS_GAINED:
    isActive(true);
    break;
  default:
    break;
  }

  return onEvent(ev) ? SDL::APP_CONTINUE : SDL::APP_SUCCESS;
}

void Application::quit(SDL::AppResult /*result*/) {
  finalize();
  SDL::Quit();
}

SDL::AppInterface *SDL_AppCreate(int argc, char *argv[]) { return new Application(argc, argv); }