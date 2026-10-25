#pragma once

#include "Graphics/RenderObject.hpp"

namespace danmakufu {
//****************************************************************************
// Scene
//	One screen of the executor (title, script select, running stage). The active scene's update()
//	runs once per frame, before the frame is rendered: it does its own logic and enqueues everything
//	it wants drawn into FrameRenderer (the renderer is collect-then-draw, so nothing persists).
//****************************************************************************
class Scene {
public:
  virtual ~Scene() = default;

  virtual void update() = 0;
};

// Sub-layer order used by the scenes on RenderLayer::Background / Stage.
namespace SceneLayer {
constexpr u16 BACKGROUND = 0;
constexpr u16 CONTENT = 10;
constexpr u16 CONTENT_GLOW = 20;
constexpr u16 INFO = 30;
constexpr u16 FPS = 50;
constexpr u16 FADE = 60;
} // namespace SceneLayer

//****************************************************************************
// SceneManager
//	Owns the active Scene. change() is deferred to the next update() so a scene can request its own
//	replacement from inside update(); the new scene appears immediately and a black quad fades out over
//	10 frames on top (the original captured the last frame instead - see plan M10).
//****************************************************************************
class SceneManager final : public Singleton<SceneManager> {
  friend class Singleton;
  SceneManager();

  static constexpr int FADE_FRAMES = 10;

  Box<Scene> mCurrent;
  std::function<Box<Scene>()> mPending;
  int mFadeFrame{FADE_FRAMES};
  Box<Sprite2D> mFadeQuad;
  Box<class FpsLabel> mFps;

public:
  ~SceneManager() override;

  // Replaces the active scene at the start of the next update(); `factory` runs then.
  void change(std::function<Box<Scene>()> factory);

  template <class T, class... Args> void change(Args... args) {
    change([=]() -> Box<Scene> { return std::make_unique<T>(args...); });
  }

  // Runs the active scene, the FPS counter and the fade overlay. Call once per frame.
  void update();

  // Destroys the active scene (before the GL/asset teardown).
  void shutdown();

  [[nodiscard]] bool hasScene() const { return mCurrent != nullptr; }
};
} // namespace danmakufu
