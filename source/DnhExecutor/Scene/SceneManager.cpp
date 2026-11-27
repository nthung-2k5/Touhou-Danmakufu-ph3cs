#include "Scene.hpp"

#include "Graphics/FrameRenderer.hpp"
#include "Graphics/Graphics.hpp"
#include "Configuration/DnhConfiguration.hpp"
#include "Label.hpp"
#include "ScriptErrorOverlay.hpp"
#include "Utility/FpsController.hpp"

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

      String text = std::format("{:.2f}fps", FpsController::instance().currentRenderFps());
      if (text != mShown || !mLabel) {
        mShown = std::move(text);

        const auto width = static_cast<int>(Graphics::instance().renderWidth()) - 8;
        mLabel = std::make_unique<Label>(
          mShown, vec2{0.f, static_cast<float>(Graphics::instance().renderHeight()) - 20.f},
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

SceneManager::~SceneManager() = default;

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
  ScriptErrorOverlay::instance().update();

  if (mFadeFrame < FADE_FRAMES) {
    const Graphics &graphics = Graphics::instance();
    mFadeQuad->destinationRect(
      rect{0.f, 0.f, static_cast<float>(graphics.renderWidth()), static_cast<float>(graphics.renderHeight())}
    );
    mFadeQuad->color = u8color4(0, 0, 0, static_cast<u8>(255 * (FADE_FRAMES - mFadeFrame) / FADE_FRAMES));
    FrameRenderer::instance().layers().enqueue(*mFadeQuad);
    ++mFadeFrame;
  }
}

void SceneManager::shutdown() {
  mPending = nullptr;
  mCurrent.reset();
  ScriptErrorOverlay::instance().shutdown();
  mFps.reset();
  mFadeQuad.reset();
}
} // namespace danmakufu
