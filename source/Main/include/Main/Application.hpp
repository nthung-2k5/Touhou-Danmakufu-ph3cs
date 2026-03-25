#pragma once
#include <SDL3/SDL_events.h>

namespace danmakufu {
//****************************************************************************
// Application
//****************************************************************************
class Application final {
  bool mRunning{true};
  bool mActive{true};

protected:
  bool initializeImpl();

public:
  Application() = default;
  ~Application() = default;

  static Application &instance() {
    static Application instance;
    return instance;
  }

  Application(const Application &) = delete;
  Application(Application &&) = delete;

  Application &operator=(const Application &) = delete;
  Application &operator=(Application &&) = delete;

  bool initialize();
  bool loop();
  bool onEvent(SDL_Event &event);
  bool finalize();

  bool isActive() const { return this->mActive; }
  void setActive(const bool active) { this->mActive = active; }

  bool isRunning() const { return mRunning; }
  void end() { mRunning = false; }
};
} // namespace danmakufu