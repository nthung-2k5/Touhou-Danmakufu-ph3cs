#pragma once

#include <miniaudio.h>

namespace danmakufu {
//*******************************************************************
// AudioGroup
//*******************************************************************
class AudioGroup final {
public:
  static constexpr auto BGM = 0;
  static constexpr auto SE = 1;

  explicit AudioGroup(ma_engine *engine);

  GETTER(volume, mVolume)
  void volume(float value);

  GETTER(group, mGroup.get())

private:
  float mVolume{1.f}; // 0~1
  Box<ma_sound_group, decltype(&ma_sound_group_uninit)> mGroup{new ma_sound_group, ma_sound_group_uninit};
};
} // namespace danmakufu
