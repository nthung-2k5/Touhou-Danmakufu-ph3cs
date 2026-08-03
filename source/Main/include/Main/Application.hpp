#pragma once

#include <SDL3pp/SDL3pp_main_class.h>

namespace danmakufu {
//****************************************************************************
// Application
//****************************************************************************
class Application final : public SDL::AppInterface {
  bool mRunning{true};
  bool mActive{true};

protected:
  bool initialize();
  bool loop();
  bool onEvent(const SDL::Event &ev);
  bool finalize();

public:
  Application() = default;
  ~Application() override = default;

  Application(const Application &) = delete;
  Application(Application &&) = delete;

  Application &operator=(const Application &) = delete;
  Application &operator=(Application &&) = delete;

  SDL::AppResult Init() override;
  SDL::AppResult Iterate() override;
  SDL::AppResult Event(const SDL::Event &ev) override;
  void quit(SDL::AppResult result) override;

  bool isActive() const { return this->mActive; }

  void isActive(const bool active) { this->mActive = active; }

  bool isRunning() const { return mRunning; }

  void end() { mRunning = false; }
};
} // namespace danmakufu