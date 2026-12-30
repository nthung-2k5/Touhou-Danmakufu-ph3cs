#pragma once

#include <SDL3pp/SDL3pp_main_class.h>

#include <algorithm>
#include <string>
#include <vector>

namespace danmakufu {
class Application final : public SDL::AppInterface {
  bool mRunning{true};
  bool mActive{true};
  static inline bool sRunUnfocused{false};
  std::vector<std::string> mArgs; // argv[1..] up to "--"
  static inline std::vector<std::string> sScriptArguments; // what follows "--"

protected:
  bool initialize();
  bool loop();
  bool onEvent(const SDL::Event &ev);
  bool finalize();

public:
  Application() = default;

  Application(const int argc, char *argv[]) : mArgs(argv + (argc > 0 ? 1 : 0), argv + (argc > 0 ? argc : 0)) {
    if (const auto end = std::ranges::find(mArgs, "--"); end != mArgs.end()) {
      sScriptArguments.assign(end + 1, mArgs.end());
      mArgs.erase(end, mArgs.end());
    }
  }
  ~Application() override = default;

  Application(const Application &) = delete;
  Application(Application &&) = delete;

  Application &operator=(const Application &) = delete;
  Application &operator=(Application &&) = delete;

  SDL::AppResult Init() override;
  SDL::AppResult Iterate() override;
  SDL::AppResult Event(const SDL::Event &ev) override;
  void quit(SDL::AppResult result) override;

  // The engine's own flags
  const std::vector<std::string> &args() const { return mArgs; }

  // The arguments after "--", which the engine leaves to the scripts. One command line for the process, so scripts can reach it
  // without the application.
  static const std::vector<std::string> &scriptArguments() { return sScriptArguments; }

  bool isActive() const { return this->mActive; }

  void isActive(const bool active) { this->mActive = active; }

  // Whether the game keeps running while another window has the focus (it waits otherwise): th_dnh.def's window.unfocusedProcessing,
  // and SetEnableUnfocusedProcessing from a script. One setting for the process, so scripts can reach it without the application.
  static bool runUnfocused() { return sRunUnfocused; }

  static void runUnfocused(const bool run) { sRunUnfocused = run; }

  bool isRunning() const { return mRunning; }

  void end() { mRunning = false; }
};
} // namespace danmakufu