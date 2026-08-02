#pragma once
#include "Windowing/Window.hpp"

namespace danmakufu {
class MainWindow: public BaseWindow {
public:
  explicit MainWindow();

  bool loop() override;
  bool onEvent(const SDL::Event &event) override;
};
}
