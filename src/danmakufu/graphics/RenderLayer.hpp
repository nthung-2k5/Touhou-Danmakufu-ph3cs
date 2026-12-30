#pragma once

#include "danmakufu/graphics/LayerOrder.hpp"
#include "danmakufu/graphics/Shader.hpp"

#include <compare>
#include <limits>

namespace danmakufu {
class RenderObject;
class Texture;

//****************************************************************************
// RenderLayer
//  Background: 2D, drawn first, no camera (full-screen orthographic), no depth.
//  World:      3D scene + playfield 2D, world camera for 3D verts / screen
//              camera for 2D verts, viewport clipped to the STG frame, depth
//              test+write on (cleared once per frame).
//  Stage:      2D, drawn last (HUD etc.), no camera, no depth.
//****************************************************************************
enum class RenderLayer : u8 {
  Background = 0,
  World = 1,
  Stage = 2,
  Count = 3,
};

//****************************************************************************
// DrawKey
//	Where an object goes among the others of its sub-layer: by `order` (a script's drawOrder; higher is in front), then by `rank`
//	(see script::DrawSequence, which ranks the objects scripts make in the order they were made), then in the order they were queued. What the
//	engine draws itself (bullets, items, enemies, the player ...) has no rank: in front of the script objects of order 0.
//****************************************************************************
struct DrawKey {
  static constexpr f64 NO_RANK = std::numeric_limits<f64>::infinity();

  f64 order{0.0}; // never NaN
  f64 rank{NO_RANK};

  friend auto operator<=>(const DrawKey &, const DrawKey &) = default;
};

//****************************************************************************
// SubLayer
//	Layers subdivide into script-controlled draw order buckets, replacing the
//	old per-priority object bucket (script::ObjectManager::RenderList). Default
//	64 per layer, grown on demand.
//****************************************************************************
struct SubLayer {
  Vec<RenderObject *> queue;

  // Forces every object drawn from this sub-layer to use this shader instead of its own
  // material.shader/default built-in shader, replacing the old per-priority-bucket shader
  // binding (script::ObjectManager::SetShader(shader, min, max)). Null = no override.
  Rc<Program> shaderOverride;
  bool visible{true};
  // What the running stage set instead, dropped when the stage ends: a package's own choice then counts again.
  Option<bool> stageVisible;
  // World only: whether the script's 2D camera moves what is drawn here. Unset: the original's rule, up to the camera-focus-permit
  // sub-layer (FrameRenderer::CAMERA_FOCUS_PERMIT_SUBLAYER). A named draw layer sets it for its own sub-layer.
  Option<bool> followsCamera;
  bool unsorted{false}; // something was queued behind what came before it

  [[nodiscard]] bool isVisible() const { return stageVisible.value_or(visible); }

  void setVisible(const bool shown, const bool byStage) {
    if (byStage) {
      stageVisible = shown;
    } else {
      visible = shown;
      stageVisible.reset();
    }
  }

  void add(RenderObject &obj);

  // Puts the queue in the order of its objects' drawKey. Nothing to do unless a script changed an object's place.
  void sort();

  void clear() {
    queue.clear();
    unsorted = false;
  }
};

//****************************************************************************
// RenderLayerStack
//	Owns the three RenderLayers' sub-layer buckets and offscreen targets.
//	FrameRenderer walks this once per frame: enqueue() during the object work
//	pass, then draw the three layers in order and composite them back into the
//	frame accumulator (see FrameRenderer.hpp for the full flow).
//****************************************************************************
class RenderLayerStack {
  static constexpr size_t LAYER_COUNT = static_cast<size_t>(RenderLayer::Count);
  static constexpr size_t DEFAULT_SUBLAYER_COUNT = 64;

  Array<Vec<SubLayer>, LAYER_COUNT> mLayers; // by number, which says nothing about the order: see mOrders
  Array<LayerOrder, LAYER_COUNT> mOrders;
  Array<Rc<Texture>, LAYER_COUNT> mTargets; // color+depth bundled per Texture

  // Per-RenderLayer post-composite effect (distinct from SubLayer::shaderOverride): when set,
  // compositing this layer back into the frame accumulator runs a full-screen pass through
  // this shader (Graphics/shaders/composite.glsl's contract) instead of a plain framebuffer blit.
  Array<Rc<Program>, LAYER_COUNT> mLayerEffects;

public:
  RenderLayerStack();

  SubLayer &subLayer(RenderLayer layer, size_t index);

  Vec<SubLayer> &sublayers(const RenderLayer layer) { return mLayers[+layer]; }

  // The order the sub-layers of `layer` are drawn in
  [[nodiscard]] const LayerOrder &order(const RenderLayer layer) const { return mOrders[+layer]; }

  // Makes the sub-layer `id` (LayerOrder::ENGINE_COUNT or more) of `layer`, right above or below `reference`. It is hidden if both its
  // neighbours are: it is then inside a range that a script has hidden. `followsCamera` counts for the world only.
  void define(RenderLayer layer, u16 id, u16 reference, bool above, bool followsCamera);

  // Drops the sub-layers define() made. Only while no script runs: theirs are the names.
  void forgetDefined();

  // Shows or hides the sub-layers from `low` to `high` on screen (see LayerOrder::range); `byStage`: only until the stage ends
  void setVisible(RenderLayer layer, int low, int high, bool visible, bool byStage);

  // Queues `obj` into its declared (layer, subLayer). No-op if obj.visible is false.
  void enqueue(RenderObject &obj);

  void clear();

  // (Re)allocates the three offscreen layer targets at `size` (background/stage) and `size`
  // with a depth buffer (world). Called on init and whenever the render size changes.
  void allocateTargets(uvec2 size);

  Rc<Texture> &target(const RenderLayer layer) { return mTargets[+layer]; }

  Rc<Program> &layerEffect(const RenderLayer layer) { return mLayerEffects[+layer]; }
};
} // namespace danmakufu
