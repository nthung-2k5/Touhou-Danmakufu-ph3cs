#include "Application.hpp"

// You're going to run it through the executable anyway
#define MAGNUM_MATH_IMPLEMENTATION
// ReSharper disable once CppUnusedIncludeDirective
#include <Util/MagnumMath.hpp>

#define SDL_MAIN_USE_CALLBACKS
#include <SDL3/SDL_main.h>

using namespace danmakufu;

//*******************************************************************
// Application
//*******************************************************************
bool Application::initialize() {
  if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS | SDL_INIT_GAMEPAD | SDL_INIT_JOYSTICK)) return false;

  SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);

  return initializeImpl();
}

SDL_AppResult SDL_AppInit(void **/*appstate*/, int /*argc*/, char **/*argv*/) {
  if (!Application::instance().initialize()) {
    return SDL_APP_FAILURE;
  }

  return SDL_APP_CONTINUE;
}

SDL_AppResult SDL_AppIterate(void */*appstate*/) {
  if (!Application::instance().isActive()) {
    std::this_thread::sleep_for(std::chrono::milliseconds(10));
    return SDL_APP_CONTINUE;
  }

  try {
    if (!Application::instance().loop()) return SDL_APP_SUCCESS;
  } catch (const std::exception & e) {
    std::cout << e.what() << '\n';
    return SDL_APP_FAILURE;
  }
  return SDL_APP_CONTINUE;
}

SDL_AppResult SDL_AppEvent(void */*appstate*/, SDL_Event *event) {
  switch (event->type) {
  case SDL_EVENT_WINDOW_FOCUS_LOST:
    Application::instance().setActive(false);
    break;
  case SDL_EVENT_WINDOW_FOCUS_GAINED:
    Application::instance().setActive(true);
    break;
  default:
    break;
  }

  return Application::instance().onEvent(*event) ? SDL_APP_CONTINUE : SDL_APP_SUCCESS;
}

void SDL_AppQuit(void */*appstate*/, SDL_AppResult /*result*/) {
  Application::instance().finalize();
  SDL_Quit();
}