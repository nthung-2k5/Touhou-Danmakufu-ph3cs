#pragma once

#include "../Objects/gstd/Task.hpp"
#include "RenderObject.hpp"

namespace danmakufu {
//****************************************************************************
// TransitionEffect
//	Base for full-screen scene-transition effects (fade in/out between stages, title<->game,
//	etc.), driven by the old task-based scene layer (System.cpp's TransitionManager/
//	SystemTransitionEffectTask + gstd::TaskBase, Objects/gstd/Task.hpp) - that integration point
//	is a separate, already-deferred gap (SceneManager/SystemController, see plan M2.3; Task.hpp
//	itself also transitively includes the still-missing Utility/GstdUtility.hpp), not touched
//	here. This class's own logic is self-contained and ported to the SDL3 GPU collect/enqueue
//	architecture: Render() no longer draws immediately, it enqueues into FrameRenderer's collect
//	pass for the frame - see DxScriptRenderObject::Render()'s identical precedent
//	(Objects/DxObject.cpp).
//****************************************************************************
class TransitionEffect {
public:
  TransitionEffect() = default;
  virtual ~TransitionEffect() = default;

  virtual void Work() = 0;
  virtual void Render() = 0;

  virtual bool IsEnd() { return true; }
};

//****************************************************************************
// TransitionEffect_FadeOut
//	Fades a captured screenshot (typically the outgoing scene's render target) from opaque to
//	fully transparent over `frame` frames, revealing whatever renders underneath it.
//****************************************************************************
class TransitionEffect_FadeOut : public TransitionEffect {
protected:
  float diffAlpha_{0.f};
  float alpha_{255.f};
  Box<Sprite2D> sprite_;

public:
  void Work() override;
  void Render() override;
  bool IsEnd() override;

  void Initialize(int frame, Rc<Texture> texture);
};

//****************************************************************************
// TransitionEffectTask
//	gstd::TaskBase-driven wrapper (see Objects/gstd/Task.hpp) - unchanged in shape from the old
//	D3D9 code; System.cpp's SystemTransitionEffectTask still calls Work()/Render() through
//	TaskManager's function-dispatch exactly as before.
//****************************************************************************
class TransitionEffectTask : public gstd::TaskBase {
protected:
  Rc<TransitionEffect> effect_;

public:
  TransitionEffectTask() = default;
  ~TransitionEffectTask() override = default;

  void SetTransition(Rc<TransitionEffect> effect) { effect_ = MOVE(effect); }

  virtual void Work();
  virtual void Render();
};
} // namespace danmakufu
