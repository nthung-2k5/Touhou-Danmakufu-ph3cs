#pragma once

#include "../Objects/gstd/Task.hpp"
#include "RenderObject.hpp"

namespace danmakufu {
//****************************************************************************
// TransitionEffect
//	Base for full-screen scene-transition effects (fade in/out between stages, title<->game,
//	etc.). The old task-based scene layer that drove it (TransitionManager/
//	SystemTransitionEffectTask + gstd::TaskBase, Objects/gstd/Task.hpp) is not wired up; this
//	class's own logic is self-contained and works with the SDL3 GPU collect/enqueue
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
