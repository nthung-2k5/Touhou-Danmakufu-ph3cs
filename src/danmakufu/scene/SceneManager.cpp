#include "danmakufu/scene/Scene.hpp"

#include "danmakufu/graphics/FrameRenderer.hpp"
#include "danmakufu/graphics/Graphics.hpp"
#include "danmakufu/configuration/DnhConfiguration.hpp"
#include "danmakufu/scene/Label.hpp"
#include "danmakufu/debug_ui/ScriptErrorOverlay.hpp"
#include "danmakufu/utility/FpsController.hpp"
#include "danmakufu/Engine.hpp"

namespace danmakufu {
//****************************************************************************
// FpsLabel
//	The "60.00fps" counter at the bottom right of every screen (legacy System.cpp:369-401).
//****************************************************************************
class FpsLabel {
  Box<Label> mLabel;
  String mShown;
  int mFramesSinceRebuild{1000};

public:
  void update() {
    // (a game with a counter of its own hides this one: nothing is built for it, and the text is not read in vain - making the
    // glyphs takes the image library's lock, which a picture being decoded by a worker holds for as long as it takes)
    if (!DnhConfiguration::instance().showFps) return;
    // Rebuilding the glyph objects every frame is wasteful; refresh a few times a second.
    if (++mFramesSinceRebuild >= 15) {
      mFramesSinceRebuild = 0;

      String text = std::format("{:.2f}fps", engine().fps().currentRenderFps());
      if (text != mShown || !mLabel) {
        mShown = std::move(text);

        const auto width = static_cast<int>(engine().graphics().renderWidth()) - 8;
        mLabel = std::make_unique<Label>(
          mShown, vec2{0.f, static_cast<float>(engine().graphics().renderHeight()) - 20.f},
          LabelStyle{
            .size = 14.f,
            .top = {160, 160, 255, 255},
            .bottom = {64, 64, 255, 255},
            .borderColor = {255, 255, 255, 255},
            .maxWidth = width,
            .horizontalAlignment = TextAlignment::Right,
          }
        );
      }
    }

    if (mLabel && DnhConfiguration::instance().showFps) mLabel->enqueue(RenderLayer::Stage, SceneLayer::FPS);
  }
};

SceneManager::SceneManager() {
  mFadeQuad = std::make_unique<Sprite2D>();
  mFadeQuad->layer = RenderLayer::Stage;
  mFadeQuad->subLayer = SceneLayer::FADE;
  mFps = std::make_unique<FpsLabel>();
}

SceneManager::~SceneManager() {
  mPending = nullptr;
  mCurrent.reset();
}

void SceneManager::change(std::function<Box<Scene>()> factory) { mPending = std::move(factory); }

void SceneManager::update() {
  if (mPending) {
    const auto factory = std::move(mPending);
    mPending = nullptr;

    mCurrent.reset(); // the old scene cleans up before the next one starts
    mCurrent = factory();
    mFadeFrame = 0;
  }

  if (mCurrent) mCurrent->update();

  mFps->update();
  engine().errorOverlay().update();

  if (mFadeFrame < FADE_FRAMES) {
    const Graphics &graphics = engine().graphics();
    mFadeQuad->destinationRect(
      rect{0.f, 0.f, static_cast<float>(graphics.renderWidth()), static_cast<float>(graphics.renderHeight())}
    );
    mFadeQuad->color = u8color4(0, 0, 0, static_cast<u8>(255 * (FADE_FRAMES - mFadeFrame) / FADE_FRAMES));
    engine().frameRenderer().layers().enqueue(*mFadeQuad);
    ++mFadeFrame;
  }
}
} // namespace danmakufu
