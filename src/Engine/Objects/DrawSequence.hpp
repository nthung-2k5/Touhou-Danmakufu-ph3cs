#pragma once

#include "Core/Types.hpp"

#include <span>

namespace danmakufu {
class DxScriptObjectBase;

//****************************************************************************
// DrawSequence
//	The ranks (DrawKey::rank) of the objects scripts draw with. An object gets the highest rank when it is made, so equal drawOrders
//	draw in creation order; the moves below give it another one. They touch no other object's drawOrder, and none changes the order
//	objects are updated in. `all` is every living object, the moved one included.
//****************************************************************************
class DrawSequence {
  f64 mTop{0.0};
  f64 mBottom{1.0};

  void renumber(std::span<DxScriptObjectBase *const> all);

public:
  void add(DxScriptObjectBase &obj);

  // In front of / behind every other object of its sub-layer. Takes their highest / lowest drawOrder if its own is not that far.
  void bringToFront(DxScriptObjectBase &obj, std::span<DxScriptObjectBase *const> all);
  void sendToBack(DxScriptObjectBase &obj, std::span<DxScriptObjectBase *const> all);

  // Just in front of / just behind `target`, on its layer and with its drawOrder. Nothing for an object next to itself.
  void bringInFrontOf(DxScriptObjectBase &obj, const DxScriptObjectBase &target, std::span<DxScriptObjectBase *const> all);
  void sendBehind(DxScriptObjectBase &obj, const DxScriptObjectBase &target, std::span<DxScriptObjectBase *const> all);

private:
  void placeBeside(DxScriptObjectBase &obj, const DxScriptObjectBase &target, bool inFront, std::span<DxScriptObjectBase *const> all);
};
} // namespace danmakufu
