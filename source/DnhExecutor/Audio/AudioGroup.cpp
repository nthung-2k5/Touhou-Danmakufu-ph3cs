#include "AudioGroup.hpp"

#include "Core/Exception.hpp"

using namespace danmakufu;

//*******************************************************************
// AudioGroup
//*******************************************************************
AudioGroup::AudioGroup(ma_engine *engine) {
  if (const auto result = ma_sound_group_init(engine, 0, nullptr, mGroup.get()); result != MA_SUCCESS) {
    throw Exception(std::format("AudioGroup: ma_sound_group_init failure. [{}]", ma_result_description(result)));
  }
}

void AudioGroup::volume(const float value) {
  mVolume = std::clamp(value, 0.f, 1.f);
  ma_sound_group_set_volume(mGroup.get(), value);
}
