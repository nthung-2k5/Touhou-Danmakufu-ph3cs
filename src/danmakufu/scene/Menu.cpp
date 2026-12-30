#include "danmakufu/scene/Menu.hpp"

using namespace danmakufu;

namespace {
// PUSH fires immediately; HOLD fires every 5th frame once held for more than 15.
bool fires(const KeyState state, int &counter) {
  if (state == KeyState::KEY_PUSH) {
    counter = 0;
    return true;
  }
  if (state == KeyState::KEY_HOLD) {
    ++counter;
    return counter % 5 == 4 && counter > 15;
  }
  counter = 0;
  return false;
}
} // namespace

MenuCursor::Result MenuCursor::update(const bool active) {
  Input &input = Input::instance();

  const KeyState ok = input.getVirtualKeyState(VirtualKey::KEY_OK);
  const KeyState cancel = input.getVirtualKeyState(VirtualKey::KEY_CANCEL);

  if (!active) {
    mKeyFree = false;
    return Result::None;
  }
  if (!mKeyFree) {
    mKeyFree = ok == KeyState::KEY_FREE && cancel == KeyState::KEY_FREE;
    ++mFrameSelected;
    return Result::None;
  }

  ++mFrameSelected;
  clampToPage();

  Result result = Result::None;
  const auto moveTo = [&](const int page, const int cursor) {
    const int oldSelected = selected();
    mPage = page;
    mCursor = cursor;
    clampToPage();
    if (selected() != oldSelected) {
      mFrameSelected = 0;
      result = Result::Moved;
    }
  };

  const int items = itemsOnPage();

  // One direction per frame, checked in the original order: Left, Right, Up, Down.
  if (fires(input.getVirtualKeyState(VirtualKey::KEY_LEFT), mHold[0])) {
    if (mPageChangeX && pageCount() > 1) moveTo((mPage + pageCount() - 1) % pageCount(), mCursor);
  } else if (fires(input.getVirtualKeyState(VirtualKey::KEY_RIGHT), mHold[1])) {
    if (mPageChangeX && pageCount() > 1) moveTo((mPage + 1) % pageCount(), mCursor);
  } else if (fires(input.getVirtualKeyState(VirtualKey::KEY_UP), mHold[2])) {
    if (items > 1) moveTo(mPage, mCursor == 0 ? items - 1 : mCursor - 1);
  } else if (fires(input.getVirtualKeyState(VirtualKey::KEY_DOWN), mHold[3])) {
    if (items > 1) moveTo(mPage, mCursor + 1 >= items ? 0 : mCursor + 1);
  }

  if (result != Result::None) return result;

  if (ok == KeyState::KEY_PUSH && mItemCount > 0) return Result::Ok;
  if (cancel == KeyState::KEY_PUSH) return Result::Cancel;
  return Result::None;
}
