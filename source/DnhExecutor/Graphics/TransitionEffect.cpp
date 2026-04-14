#include "TransitionEffect.hpp"

using namespace danmakufu;

//*******************************************************************
// TransitionEffect
//*******************************************************************
TransitionEffect::TransitionEffect() {}

TransitionEffect::~TransitionEffect() {}

//*******************************************************************
// TransitionEffect_FadeOut
//*******************************************************************
void TransitionEffect_FadeOut::Work() {
  if (sprite_ == nullptr) return;
  alpha_ -= diffAlpha_;
  alpha_ = std::max(alpha_, 0.0);
  sprite_->SetAlpha((int)alpha_);
}

void TransitionEffect_FadeOut::Render() {
  if (sprite_ == nullptr) return;

  Graphics *graphics = Graphics::GetBase();
  graphics->blendMode(MODE_BLEND_ALPHA);
  graphics->depthTesting(false);
  graphics->depthWriting(false);
  sprite_->Render();
}

bool TransitionEffect_FadeOut::IsEnd() {
  bool res = (alpha_ <= 0);
  return res;
}

void TransitionEffect_FadeOut::Initialize(int frame, Rc<Texture> texture) {
  diffAlpha_ = 255.0 / frame;
  alpha_ = 255.0;

  Graphics *graphics = Graphics::GetBase();
  LONG width = graphics->renderWidth();
  LONG height = graphics->renderHeight();

  DxRect<int> rect(0, 0, width, height);

  sprite_.reset(new Sprite2D());
  sprite_->SetTexture(texture);
  sprite_->SetVertex(rect, rect, D3DCOLOR_ARGB(static_cast<int>(alpha_), 255, 255, 255));
}

//*******************************************************************
// TransitionEffectTask
//*******************************************************************
TransitionEffectTask::TransitionEffectTask() {}

TransitionEffectTask::~TransitionEffectTask() {}

void TransitionEffectTask::SetTransition(Rc<TransitionEffect> effect) { effect_ = effect; }

void TransitionEffectTask::Work() {
  if (effect_) effect_->Work();
}

void TransitionEffectTask::Render() {
  if (effect_) effect_->Render();
}
