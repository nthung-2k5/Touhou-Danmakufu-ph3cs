#pragma once

#include "danmakufu/core/Types.hpp"

#include <span>

namespace danmakufu::script {
class ObjectBase;

//****************************************************************************
// DrawSequence
//	The ranks (DrawKey::rank) of the objects scripts draw with. An object gets the highest rank when it is made, so equal drawOrders
//	draw in creation order; the moves below give it another one. They touch no other object's drawOrder, and none changes the order
//	objects are updated in. `all` is every living object, the moved one included.
//****************************************************************************
class DrawSequence {
  f64 mTop{0.0};
  f64 mBottom{1.0};

  void renumber(std::span<ObjectBase *const> all);

public:
  void add(ObjectBase &obj);

  // In front of / behind every other object of its sub-layer. Takes their highest / lowest drawOrder if its own is not that far.
  void bringToFront(ObjectBase &obj, std::span<ObjectBase *const> all);
  void sendToBack(ObjectBase &obj, std::span<ObjectBase *const> all);

  // Just in front of / just behind `target`, on its layer and with its drawOrder. Nothing for an object next to itself.
  void bringInFrontOf(ObjectBase &obj, const ObjectBase &target, std::span<ObjectBase *const> all);
  void sendBehind(ObjectBase &obj, const ObjectBase &target, std::span<ObjectBase *const> all);

private:
  void placeBeside(ObjectBase &obj, const ObjectBase &target, bool inFront, std::span<ObjectBase *const> all);
};
} // namespace danmakufu::script
