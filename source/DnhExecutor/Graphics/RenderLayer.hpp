#pragma once

#include "Shader.hpp"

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
// SubLayer
//	Layers subdivide into script-controlled draw order buckets, replacing the
//	old per-priority object bucket (DxScriptObjectManager::RenderList). Default
//	64 per layer, grown on demand.
//****************************************************************************
struct SubLayer {
  Vec<RenderObject *> queue;

  // Forces every object drawn from this sub-layer to use this shader instead of its own
  // material.shader/default built-in shader, replacing the old per-priority-bucket shader
  // binding (DxScriptObjectManager::SetShader(shader, min, max)). Null = no override.
  Rc<Program> shaderOverride;
  bool visible{true};
  // World only: whether the script's 2D camera moves what is drawn here. Unset: the original's rule, up to the camera-focus-permit
  // sub-layer (FrameRenderer::CAMERA_FOCUS_PERMIT_SUBLAYER). A named draw layer sets it for its own sub-layer.
  Option<bool> followsCamera;

  void clear() { queue.clear(); }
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

  Array<Vec<SubLayer>, LAYER_COUNT> mLayers;
  Array<Rc<Texture>, LAYER_COUNT> mTargets; // color+depth bundled per Texture

  // Per-RenderLayer post-composite effect (distinct from SubLayer::shaderOverride): when set,
  // compositing this layer back into the frame accumulator runs a full-screen pass through
  // this shader (Graphics/shaders/composite.glsl's contract) instead of a plain framebuffer blit.
  Array<Rc<Program>, LAYER_COUNT> mLayerEffects;

public:
  RenderLayerStack();

  SubLayer &subLayer(RenderLayer layer, size_t index);

  Vec<SubLayer> &sublayers(const RenderLayer layer) { return mLayers[+layer]; }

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
