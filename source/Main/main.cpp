#include "Application.hpp"

#define SDL3PP_MAIN_USE_CLASS_CALLBACKS
#include <SDL3pp/SDL3pp_main.h>

using namespace danmakufu;

//*******************************************************************
// Application
//*******************************************************************
SDL::AppResult Application::Init() {
  if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS | SDL_INIT_GAMEPAD | SDL_INIT_JOYSTICK)) return SDL::APP_FAILURE;

  return initialize() ? SDL::APP_CONTINUE : SDL::APP_FAILURE;
}

SDL::AppResult Application::Iterate() {
  if (!isActive()) {
    std::this_thread::sleep_for(std::chrono::milliseconds(10));
    return SDL_APP_CONTINUE;
  }

  try {
    if (!loop()) return SDL_APP_SUCCESS;
  } catch (const std::exception &e) {
    std::cout << e.what() << '\n';
    return SDL_APP_FAILURE;
  }
  return SDL_APP_CONTINUE;
}

SDL::AppResult Application::Event(const SDL::Event &ev) {
  switch (ev.type) {
  case SDL_EVENT_WINDOW_FOCUS_LOST:
    isActive(false);
    break;
  case SDL_EVENT_WINDOW_FOCUS_GAINED:
    isActive(true);
    break;
  default:
    break;
  }

  return onEvent(ev) ? SDL_APP_CONTINUE : SDL_APP_SUCCESS;
}

void Application::quit(SDL::AppResult /*result*/) {
  finalize();
  SDL_Quit();
}

SDL::AppInterface *SDL_AppCreate(int argc, char *argv[]) {
  return new Application();
}