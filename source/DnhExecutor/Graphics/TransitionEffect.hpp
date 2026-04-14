#pragma once

#include "RenderObject.hpp"

namespace danmakufu {
//*******************************************************************
// TransitionEffect
//*******************************************************************
class TransitionEffect {
public:
  TransitionEffect();
  virtual ~TransitionEffect();

  virtual void Work() = 0;
  virtual void Render() = 0;

  virtual bool IsEnd() { return true; }
};

//*******************************************************************
// TransitionEffect_FadeOut
//*******************************************************************
class TransitionEffect_FadeOut : public TransitionEffect {
protected:
  double diffAlpha_;
  double alpha_;
  Rc<Sprite2D> sprite_;

public:
  virtual void Work();
  virtual void Render();
  virtual bool IsEnd();
  void Initialize(int frame, Rc<Texture> texture);
};

//*******************************************************************
// TransitionEffectTask
//*******************************************************************
class TransitionEffectTask : public gstd::TaskBase {
protected:
  Rc<TransitionEffect> effect_;

public:
  TransitionEffectTask();
  ~TransitionEffectTask();

  void SetTransition(Rc<TransitionEffect> effect);
  virtual void Work();
  virtual void Render();
};
} // namespace danmakufu