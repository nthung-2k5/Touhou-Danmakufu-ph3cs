#pragma once

#include "danmakufu/stage/Intersection.hpp"

namespace danmakufu::stage {
// The hit area in a slot of a shot's list, made anew when the slot holds none yet or one of another shape
template <class T>
T *targetInSlot(IntersectionObject::IntersectionPairType &slot, const IntersectionTarget::Shape shape) {
  if (!slot.second || slot.second->GetShape() != shape) slot.second = std::make_shared<T>();
  return static_cast<T *>(slot.second.get());
}
} // namespace danmakufu::stage
