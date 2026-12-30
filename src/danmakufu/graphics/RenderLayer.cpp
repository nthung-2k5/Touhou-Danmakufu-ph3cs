#include "danmakufu/graphics/RenderLayer.hpp"

#include "danmakufu/graphics/RenderObject.hpp"
#include "danmakufu/graphics/Texture.hpp"
#include "danmakufu/Engine.hpp"

using namespace danmakufu;

void SubLayer::add(RenderObject &obj) {
  if (!queue.empty() && obj.drawKey < queue.back()->drawKey) unsorted = true;
  queue.push_back(&obj);
}

void SubLayer::sort() {
  if (!unsorted) return;
  ranges::stable_sort(queue, {}, [](const RenderObject *obj) { return obj->drawKey; });
  unsorted = false;
}

RenderLayerStack::RenderLayerStack() {
  for (auto &subs : mLayers)
    subs.resize(DEFAULT_SUBLAYER_COUNT);
}

SubLayer &RenderLayerStack::subLayer(const RenderLayer layer, const size_t index) {
  Vec<SubLayer> &subs = sublayers(layer);
  if (index >= subs.size()) subs.resize(index + 1);
  return subs[index];
}

void RenderLayerStack::define(
  const RenderLayer layer, const u16 id, const u16 reference, const bool above, const bool followsCamera
) {
  LayerOrder &order = mOrders[+layer];
  if (!order.insert(id, reference, above)) return;

  const auto [below, over] = order.neighbours(id);
  const auto hidden = [&](const Option<u16> &neighbour) { return neighbour && !subLayer(layer, *neighbour).visible; };
  const auto hiddenNow = [&](const Option<u16> &neighbour) { return neighbour && !subLayer(layer, *neighbour).isVisible(); };
  const bool visible = !(hidden(below) && hidden(over));
  const bool visibleNow = !(hiddenNow(below) && hiddenNow(over));

  SubLayer &sub = subLayer(layer, id);
  sub.setVisible(visible, false);
  if (visibleNow != visible) sub.setVisible(visibleNow, true);
  if (layer == RenderLayer::World) sub.followsCamera = followsCamera;
}

void RenderLayerStack::forgetDefined() {
  for (LayerOrder &order : mOrders) order.reset();
  for (auto &subs : mLayers) {
    if (subs.size() > LayerOrder::ENGINE_COUNT) subs.resize(LayerOrder::ENGINE_COUNT);
  }
}

void RenderLayerStack::setVisible(const RenderLayer layer, const int low, const int high, const bool visible, const bool byStage) {
  for (const u16 id : order(layer).range(low, high)) subLayer(layer, id).setVisible(visible, byStage);
}

void RenderLayerStack::enqueue(RenderObject &obj) {
  if (!obj.visible) return;

  // A hidden sub-layer still collects its objects: it is only skipped when drawn to the screen, while
  // render-to-texture passes (FrameRenderer::requestTexturePass) can still draw it.
  subLayer(obj.layer, obj.subLayer).add(obj);
}

void RenderLayerStack::clear() {
  for (auto &subs : mLayers)
    for (auto &sub : subs)
      sub.clear();
}

void RenderLayerStack::allocateTargets(const uvec2 size) {
  static constexpr Array<Str, LAYER_COUNT> NAMES{"__LAYER_BACKGROUND__", "__LAYER_WORLD__", "__LAYER_STAGE__"};

  for (size_t i = 0; i < LAYER_COUNT; ++i) {
    // Only World is ever bound with a depth-stencil target (see FrameRenderer::drawLayer) -
    // Background/Stage skip the allocation entirely.
    const bool includeDepth = static_cast<RenderLayer>(i) == RenderLayer::World;
    mTargets[i] = TextureManager::instance().createRenderTarget(
      String{NAMES[i]}, size.x, size.y, includeDepth, static_cast<u32>(std::max(0, engine().graphics().graphicsConfig().multiSamples))
    );
  }
}
