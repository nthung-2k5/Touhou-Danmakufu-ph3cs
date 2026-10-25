#include "TransitionEffect.hpp"

#include "FrameRenderer.hpp"

using namespace danmakufu;

//*******************************************************************
// TransitionEffect_FadeOut
//*******************************************************************
void TransitionEffect_FadeOut::Work() {
  if (!sprite_) return;
  alpha_ = std::max(alpha_ - diffAlpha_, 0.f);
  sprite_->color.a() = static_cast<u8>(alpha_);
}

void TransitionEffect_FadeOut::Render() {
  if (!sprite_) return;
  sprite_->layer = RenderLayer::Stage;
  FrameRenderer::instance().layers().enqueue(*sprite_);
}

bool TransitionEffect_FadeOut::IsEnd() { return alpha_ <= 0.f; }

void TransitionEffect_FadeOut::Initialize(const int frame, Rc<Texture> texture) {
  diffAlpha_ = 255.f / static_cast<float>(frame);
  alpha_ = 255.f;

  const u32 width = Graphics::instance().renderWidth();
  const u32 height = Graphics::instance().renderHeight();

  sprite_ = std::make_unique<Sprite2D>();
  sprite_->material.texture = MOVE(texture);
  sprite_->sourceRect(irect{0, 0, static_cast<int>(width), static_cast<int>(height)});
  sprite_->destinationRect(rect{0.f, 0.f, static_cast<float>(width), static_cast<float>(height)});
  sprite_->color = u8color4(255, 255, 255, static_cast<u8>(alpha_));
  // blendMode/depthTest/depthWrite are left at Sprite2D's own defaults (BlendMode::ALPHA, both
  // false) - exactly what the old code set explicitly via Graphics::blendMode/depthTesting/
  // depthWriting before its immediate-mode Render() call; per-object state on the new
  // RenderObject makes that redundant here.
}

//*******************************************************************
// TransitionEffectTask
//*******************************************************************
void TransitionEffectTask::Work() {
  if (effect_) effect_->Work();
}

void TransitionEffectTask::Render() {
  if (effect_) effect_->Render();
}
