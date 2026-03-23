#pragma once
#include <SDL3/SDL.h>

namespace danmakufu {
//****************************************************************************
// Application
//****************************************************************************
class Application final {
  bool Running{true};
  bool Active{true};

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

  [[nodiscard]] bool isActive() const { return this->Active; }
  void setActive(const bool active) { this->Active = active; }

  [[nodiscard]] bool isRunning() const { return Running; }
  void end() { Running = false; }
};
} // namespace danmakufu