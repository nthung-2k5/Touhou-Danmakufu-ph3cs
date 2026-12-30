#pragma once
#include "Main/Application.hpp"
#include "Windowing/Window.hpp"

enum class ScreenMode : uint8_t;
struct DnhConfiguration;

namespace danmakufu {
class MainWindow final : public BaseWindow {
  friend class Graphics;

  Application &mApplication;
  const DnhConfiguration &mConfig;
  ScreenMode mScreenMode;

public:
  explicit MainWindow(Application &application, const DnhConfiguration &config);
  ~MainWindow() override = default;

  void toggleScreenMode();
  void screenMode(ScreenMode mode, bool allowRepeat = false);

  bool loop() override;
  bool onEvent(const SDL::Event &event) override;
};
} // namespace danmakufu
