#pragma once
#include "SDL3pp.h"

namespace SDL {
/**
 * Base class for SDL3PP_MAIN_USE_CLASS_CALLBACKS main callback classes.
 *
 * This is an alternative that already includes exception handling and logging,
 * so you have sensible behavior for C++.
 *
 * Also, you can just override the functions you need, and rely on the default
 * behavior of the others, which is to continue iterating until a quit event is
 * received, at which point it will exit with success.
 */
struct AppInterface
{
  virtual ~AppInterface() = default;

  /**
   * Called to initialize the app. This is called once at startup.
   *
   * @return SDL::APP_CONTINUE to continue running the app, otherwise
   * SDL::APP_SUCCESS to exit with success and SDL::APP_FAILURE to exit with
   * failure.
   */
  virtual SDL::AppResult Init() { return SDL::APP_CONTINUE; }

  /**
   * Called to iterate the app.
   *
   * This is called repeatedly until it returns something other than
   * SDL::APP_CONTINUE.
   *
   * @return SDL::APP_CONTINUE to continue running the app, otherwise
   * SDL::APP_SUCCESS to exit with success and SDL::APP_FAILURE to exit with
   * failure.
   */
  virtual SDL::AppResult Iterate() { return SDL::APP_CONTINUE; }

  /**
   * Called to handle an event.
   *
   * This is called when an event is received.
   *
   * @param ev The event to handle.
   * @return SDL::APP_CONTINUE to continue running the app, otherwise
   * SDL::APP_SUCCESS to exit with success and SDL::APP_FAILURE to exit with
   * failure.
   */
  virtual SDL::AppResult Event(const SDL::Event& ev)
  {
    return ev.type == SDL_EVENT_QUIT ? SDL::APP_SUCCESS : SDL::APP_CONTINUE;
  }

  /**
   * Called to quit the app.
   *
   * This is called when the app is quitting.
   *
   * @param result The result of the app.
   */
  virtual void quit(SDL::AppResult result) {}
};
} // namespace SDL