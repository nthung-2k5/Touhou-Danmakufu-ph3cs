#pragma once
#include "danmakufu/configuration/RecordBuffer.hpp"
#include "danmakufu/core/Types.hpp"
#include "danmakufu/input/Input.hpp"

namespace danmakufu {
//*******************************************************************
// ReplayInputManager
//*******************************************************************
class ReplayInputManager {
public:
  enum class State : uint8_t {
    RECORD,
    REPLAY,
  };

protected:
#pragma pack(push, 2)

  struct ReplayData {
    VirtualKey id;
    uint32_t frame;
    KeyState state;
  };

#pragma pack(pop)

  State mState{State::RECORD};
  uint32_t mFrame{0};

  BTreeMap<VirtualKey, KeyState> mTargetKeys;

  BTreeMap<uint32_t, Vec<ReplayData>> mReplayData;

  Input &mInput;

private:
  void addData(ReplayData &&data);

public:
  explicit ReplayInputManager(Input &input);

  virtual ~ReplayInputManager() = default;

  void SetManageState(const State state) { mState = state; }

  void addTarget(VirtualKey key);
  bool isTargetKeyCode(SDL_Scancode key) const;

  void update();
  void readRecord(RecordBuffer &record);
  void writeRecord(RecordBuffer &record);
};
} // namespace danmakufu
