#pragma once

#include "danmakufu/input/Input.hpp"

namespace danmakufu {
//****************************************************************************
// MenuCursor
//	Cursor/paging/key-repeat logic of the original MenuTask (legacy Common.cpp:27-126), minus the
//	task machinery: items are laid out in pages of `perPage` rows; Up/Down move (wrapping) inside the page,
//	Left/Right change page when enabled. Holding a direction repeats it after 15 frames, every 5 frames.
//	OK/Cancel only register after both keys have been released at least once (so the press that opened the
//	scene doesn't fall straight through).
//****************************************************************************
class MenuCursor {
public:
  enum class Result { None, Moved, Ok, Cancel };

  explicit MenuCursor(const int perPage = 10, const bool pageChangeX = false)
      : mPerPage{std::max(1, perPage)}, mPageChangeX{pageChangeX} {}

  void itemCount(const int count) {
    mItemCount = std::max(0, count);
    clampToPage();
  }

  [[nodiscard]] int itemCount() const { return mItemCount; }

  [[nodiscard]] int perPage() const { return mPerPage; }

  [[nodiscard]] int page() const { return mPage; }

  [[nodiscard]] int pageCount() const { return std::max(1, (mItemCount - 1) / mPerPage + 1); }

  // Row inside the current page (0-based) / absolute item index (-1 when the menu is empty).
  [[nodiscard]] int cursor() const { return mCursor; }

  [[nodiscard]] int selected() const { return mItemCount == 0 ? -1 : mPage * mPerPage + mCursor; }

  [[nodiscard]] int itemsOnPage() const { return std::clamp(mItemCount - mPage * mPerPage, 0, mPerPage); }

  // Frames the current item has been selected for (drives the pulsing highlight).
  [[nodiscard]] int frameSelected() const { return mFrameSelected; }

  void select(const int index) {
    if (mItemCount == 0) return;
    const int clamped = std::clamp(index, 0, mItemCount - 1);
    mPage = clamped / mPerPage;
    mCursor = clamped % mPerPage;
    mFrameSelected = 0;
  }

  // Requires the key-free gate again (e.g. after switching to another list).
  void waitKeyFree() { mKeyFree = false; }

  Result update(bool active = true);

private:
  void clampToPage() {
    mPage = std::clamp(mPage, 0, pageCount() - 1);
    mCursor = std::clamp(mCursor, 0, std::max(0, itemsOnPage() - 1));
  }

  int mPerPage;
  bool mPageChangeX;
  int mItemCount{0};
  int mPage{0};
  int mCursor{0};
  int mFrameSelected{0};
  bool mKeyFree{false};
  Array<int, 4> mHold{}; // left, right, up, down repeat counters
};
} // namespace danmakufu
