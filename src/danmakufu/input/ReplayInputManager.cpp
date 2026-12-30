#include "danmakufu/input/ReplayInputManager.hpp"

#include "danmakufu/core/VLArray.hpp"

using namespace danmakufu;

//*******************************************************************
// ReplayInputManager
//*******************************************************************
ReplayInputManager::ReplayInputManager(Input &input) : mInput{input} {}

void ReplayInputManager::addData(ReplayData &&data) { mReplayData[data.frame].emplace_back(data); }

void ReplayInputManager::addTarget(const VirtualKey key) { mTargetKeys[key] = KeyState::KEY_FREE; }

void ReplayInputManager::update() {
  if (mState == State::RECORD) {
    if (mFrame == 0) {
      // In the first frame, store initial states of all keys
      for (auto &[vk, state] : mTargetKeys) {
        // Read actual state
        state = mInput.getVirtualKeyState(vk);

        ReplayData data = {.id = vk, .frame = mFrame, .state = state};
        addData(MOVE(data));
      }
    } else {
      // Record state changes
      for (auto &[vk, oldState] : mTargetKeys) {
        if (const KeyState currentState = mInput.getVirtualKeyState(vk); currentState != oldState) {
          ReplayData data = {.id = vk, .frame = mFrame, .state = currentState};
          addData(MOVE(data));

          oldState = currentState;
        }
      }
    }
  } else if (mState == State::REPLAY) {
    // Load state changes for the current frame (if one exists)
    if (const auto currentFrameData = findOptional(mReplayData, mFrame)) {
      for (auto &keyData : currentFrameData->get()) {
        mTargetKeys[keyData.id] = keyData.state;
      }
    }

    // Apply the current replay key state (overwriting existing realtime key data)
    for (auto &[idKey, state] : mTargetKeys) {
      mInput.getVirtualKey(idKey)->state = state;
    }
  }

  ++mFrame;
}

bool ReplayInputManager::isTargetKeyCode(const SDL_Scancode key) const {
  return ranges::any_of(mTargetKeys | views::keys, [&](const auto &vk) {
    const Rc<InputMapping> mapping = mInput.getVirtualKey(vk);
    return mapping && key == mapping->scancode;
  });
}

void ReplayInputManager::readRecord(RecordBuffer &record) {
  if (const auto replayDataCount = record.getRecordAs<uint32_t>("count")) {
    VLArray<ReplayData> data(*replayDataCount);

    record.getRecord("data", memory::asWritableBytes(data.asSpan()));

    for (ReplayData frame : data) {
      addData(MOVE(frame));
    }
  }
}

void ReplayInputManager::writeRecord(RecordBuffer &record) {
  // Flatten frames data from map
  const Vec<ReplayData> flattenedData = mReplayData | views::values | views::join | ranges::to<Vec<ReplayData>>();

  record.setRecord<uint32_t>("count", static_cast<uint32_t>(flattenedData.size()));
  record.setRecord("data", memory::asBytes(flattenedData));
}
