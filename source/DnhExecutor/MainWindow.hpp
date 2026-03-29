#pragma once
#include "Windowing/Window.hpp"

namespace danmakufu {
class MainWindow: public BaseWindow {
public:
  explicit MainWindow();

  bool loop() override;
  bool onEvent(SDL_Event &event) override;
};
}
