#include "danmakufu/script/DrawSequence.hpp"

#include "danmakufu/script/ScriptObject.hpp"

#include <algorithm>

using namespace danmakufu;
using namespace danmakufu::script;

namespace {
bool sameLayer(const ObjectBase &a, const ObjectBase &b) {
  return a.GetRenderLayer() == b.GetRenderLayer() && a.GetRenderSubLayer() == b.GetRenderSubLayer();
}
} // namespace

void DrawSequence::add(ObjectBase &obj) { obj.SetDrawKey({.order = obj.GetDrawKey().order, .rank = ++mTop}); }

void DrawSequence::bringToFront(ObjectBase &obj, const std::span<ObjectBase *const> all) {
  f64 order = obj.GetDrawKey().order;
  for (const ObjectBase *other : all)
    if (sameLayer(*other, obj)) order = std::max(order, other->GetDrawKey().order);
  obj.SetDrawKey({.order = order, .rank = ++mTop});
}

void DrawSequence::sendToBack(ObjectBase &obj, const std::span<ObjectBase *const> all) {
  f64 order = obj.GetDrawKey().order;
  for (const ObjectBase *other : all)
    if (sameLayer(*other, obj)) order = std::min(order, other->GetDrawKey().order);
  obj.SetDrawKey({.order = order, .rank = --mBottom});
}

void DrawSequence::bringInFrontOf(
  ObjectBase &obj, const ObjectBase &target, const std::span<ObjectBase *const> all
) {
  placeBeside(obj, target, true, all);
}

void DrawSequence::sendBehind(
  ObjectBase &obj, const ObjectBase &target, const std::span<ObjectBase *const> all
) {
  placeBeside(obj, target, false, all);
}

void DrawSequence::placeBeside(
  ObjectBase &obj, const ObjectBase &target, const bool inFront, const std::span<ObjectBase *const> all
) {
  if (&obj == &target) return;

  // Halfway to the next rank on that side (of any layer: nothing is between the two then, whatever layer it is on)
  const auto halfway = [&]() -> Option<f64> {
    const f64 from = target.GetDrawKey().rank;
    Option<f64> next;
    for (const ObjectBase *other : all) {
      const f64 rank = other->GetDrawKey().rank;
      if (other == &obj || (inFront ? rank <= from : rank >= from)) continue;
      if (!next || (inFront ? rank < *next : rank > *next)) next = rank;
    }
    if (!next) return inFront ? ++mTop : --mBottom;
    const f64 middle = from + (*next - from) / 2.0;
    return middle == from || middle == *next ? Option<f64>{} : Option<f64>{middle};
  };

  Option<f64> rank = halfway();
  if (!rank) { // no number left between the two
    renumber(all);
    rank = halfway();
  }

  obj.SetRenderLayer(target.GetRenderLayer());
  obj.SetRenderSubLayer(target.GetRenderSubLayer());
  obj.SetDrawKey({.order = target.GetDrawKey().order, .rank = *rank});
}

void DrawSequence::renumber(const std::span<ObjectBase *const> all) {
  Vec<ObjectBase *> sorted(all.begin(), all.end());
  ranges::stable_sort(sorted, {}, [](const ObjectBase *obj) { return obj->GetDrawKey().rank; });
  mTop = 0.0;
  mBottom = 1.0;
  for (ObjectBase *obj : sorted) add(*obj);
}
