#pragma once

#include "danmakufu/core/Types.hpp"

namespace danmakufu {
//****************************************************************************
// LayerOrder
//	The order the sub-layers of one RenderLayer are drawn in, bottom first. A sub-layer's number is only its name: the engine's own
//	(0 to ENGINE_COUNT - 1) start in the order of their numbers, and the ones scripts define (from ENGINE_COUNT on) are put next to
//	any other, so there is always room for one more.
//****************************************************************************
class LayerOrder final {
  Vec<u16> mIds; // bottom to top

  [[nodiscard]] size_t find(int id) const; // mIds.size() if it is not there

public:
  static constexpr u16 ENGINE_COUNT = 128;
  // The highest of the engine's sub-layers that has a name in the scripts ("transition"). What is above it is the engine's alone.
  static constexpr u16 SCRIPT_TOP = 100;
  static constexpr int OPEN_END = -1;

  LayerOrder() { reset(); }

  // Only the engine's own sub-layers, in the order of their numbers
  void reset();

  // Puts `id` right above or below `reference`; one that is there already moves. False (and nothing done) if `id` is one of the
  // engine's own or there is no `reference`.
  bool insert(u16 id, u16 reference, bool above);

  [[nodiscard]] Span<const u16> all() const { return mIds; }

  // From `low` to `high`, both included; OPEN_END for `high` is the top of what scripts draw on. Empty if one of them does not
  // exist or `low` is above `high`.
  [[nodiscard]] Span<const u16> range(int low, int high) const;

  // The ones right below and right above `id`, where there is one
  [[nodiscard]] Array<Option<u16>, 2> neighbours(u16 id) const;
};
} // namespace danmakufu
