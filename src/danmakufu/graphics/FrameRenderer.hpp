#pragma once

#include "danmakufu/graphics/RenderLayer.hpp"
#include "danmakufu/graphics/UBO.hpp"

#include "danmakufu/core/DisplayScaling.hpp"

namespace danmakufu {
//****************************************************************************
// FrameRenderer
//	Drives one frame's scene rendering: draws the three RenderLayers into
//	their offscreen targets, composites them back into the frame accumulator,
//	then draws the accumulator through the active DisplaySettings into the
//	window's default framebuffer.
//
//	Frame flow (see graphics/RenderLayer.hpp for what a "layer" is):
//	  for layer in {Background, World, Stage}:
//	    blit(accumulator -> layer.target)          // seed, so dest-reading blend
//	                                                // modes (MULTIPLY, SHADOW, ...) see
//	                                                // what's already been drawn
//	    bind layer.target's FBO (Background clears colour; World also clears depth)
//	      for sub in layer.sublayers (ascending, visible):
//	        for obj in sub.queue: obj->record(ctx)   // ctx.shaderOverride = sub.shaderOverride
//	    composite layer.target -> accumulator (blit, or a full-screen pass through
//	                                            layerEffect(layer) if one is set)
//	  drawDisplay(accumulator -> default framebuffer, through DisplaySettings::mDisplayMatrix)
//	  drawOverlay(secondaryRenderTarget -> default framebuffer, then clear it)
//
//	Everything above the display pass runs with a top-left clip origin (GLState); the two
//	present passes switch to the default framebuffer's bottom-left origin and back.
//
//	MainWindow::loop() calls render() once per frame on the GL-context thread and swaps buffers
//	afterwards.
//****************************************************************************
class FrameRenderer final {
  friend class Engine; // the one owner: engine().frameRenderer()

  RenderLayerStack mLayers;
  float mTime{0.f};
  DisplayFit mDisplayFit; // where the last frame landed in the window

  FrameRenderer() = default;

  // A queued "render this into a texture" request (ObjRender RenderToTexture A1/B1 of the old API), run at the
  // start of render() in request order, before the layers are drawn.
  struct TexturePass {
    Rc<Texture> target;
    bool clear{false};
    RenderLayer layer{RenderLayer::World};
    int subLow{0}; // a range of `layer`'s sub-layers (LayerOrder::range)
    int subHigh{0};
    Rc<RenderObject> object; // set: draw just this object (full-target orthographic) instead of a sub-layer range
    // set: only fill the target (or the part of it in fillRect, in pixels from its top-left corner) with this colour, nothing drawn
    Option<Array<GLfloat, 4>> fillColor;
    Option<irect> fillRect;
  };
  Vec<TexturePass> mTexturePasses;
  bool mCaptureRequested{false};
  bool mTransitionRequested{false};
  bool mUseBackdrop{false};

  enum class TransitionPhase : u8 { Idle, Held, Fading };
  TransitionPhase mTransitionPhase{TransitionPhase::Idle};
  float mTransitionAlpha{0.f};
  float mTransitionStep{0.f};
  Option<irect> mTransitionRect; // the part of the screen the held picture covers (nothing: all of it)

  Rc<Texture> mBackdrop; // created on first capture
  Rc<Texture> mTransition; // likewise
  Rc<Texture> mLastFrame;  // the picture of the frame before, always (what captureTransition keeps)

  // The screen texture (hint_screen_texture): a copy of the framebuffer being drawn into, made at the first draw in each render
  // priority whose shader reads it. A new epoch starts with every sub-layer and every object pass.
  Rc<Texture> mScreenCopy;
  u64 mScreenEpoch{1};
  u64 mScreenCopiedEpoch{0};
  uvec2 mDrawSize{0U}; // of the framebuffer being drawn into

  void runTexturePasses();

  // Draws sub-layers [subMin, subMax] of `layer` into whatever framebuffer is bound (`target` supplies the size
  // and depth info). Hidden sub-layers are skipped unless `ignoreVisibility`.
  void drawSublayers(
    RenderLayer layer, const Texture &target, Span<const u16> subLayers, bool ignoreVisibility, bool useScreenCamera = false
  );

  void drawLayer(RenderLayer layer, const Rc<Texture> &accumulator);
  void compositeLayer(RenderLayer layer, const Rc<Texture> &accumulator);
  void drawTransitionOverlay(const Rc<Texture> &accumulator);
  void drawDisplay(uvec2 windowSize);
  void drawOverlay(uvec2 windowSize);

  // Draws a 3-vertex fullscreen triangle with `program`, sampling `source` on unit 0 and
  // reading ObjectData from `objectData`.
  void drawFullscreen(const Program &program, const Texture &source, const ObjectData &objectData, bool nearest = false) const;

public:
  void initialize();

  RenderLayerStack &layers() { return mLayers; }

  // What the screen-reading shaders sample: what has been drawn into the current framebuffer so far, copied at the first such draw of
  // the current render priority (so objects of that priority drawn after it are not in it). Null if there is no copy to make.
  const Texture *screenTexture();

  static constexpr const char *SCREEN_TEXTURE = "__SCREEN_TEXTURE__";

  // Render sub-layers [subMin, subMax] of `layer` (hidden ones included) into `target` this frame; `clear` empties it
  // first. World content is laid out as on screen, i.e. inside the STG frame rectangle of the target.
  // Freezes this frame's finished picture (all three layers composited, before it is presented) into a private texture...
  void captureBackdrop() { mCaptureRequested = true; }

  // Keeps what is on screen when the next frame starts (the last frame drawn) in the transition render target, for a script to
  // fade out over the scene that follows (the old RenderSceneToTransitionTexture).
  void captureTransition() { mTransitionRequested = true; }

  // Captures the last drawn frame into mTransition and holds it at full opacity until
  // releaseTransition() is called. Survives stage teardowns and guarantees zero black frames while
  // the next stage loads or primes its first frame.
  // With `frameOnly` it covers only the stage frame, where that is now, so what is drawn around it (a package's HUD) stays live. A
  // picture already held is kept; holding the whole screen then widens it.
  void holdTransition(bool frameOnly = false);

  // Begins fading a held transition out over `fadeFrames` frames (<= 0 clears immediately).
  void releaseTransition(int fadeFrames);

  // Immediately clears any held or fading engine transition overlay.
  void clearTransition();

  // What scripts call the texture that holds it (a sprite takes it like any texture name).
  static constexpr const char *TRANSITION_TARGET = "__SCENE_TRANSITION__";

  // The last world sub-layer the script's 2D camera works on by default (GetCameraFocusPermitPriorityI): what is drawn above it is
  // not moved, unless its sub-layer says otherwise (SubLayer::followsCamera).
  static constexpr size_t CAMERA_FOCUS_PERMIT_SUBLAYER = 69;

  // ... which, once enabled, the background layer starts every frame from (instead of transparent): the stage's last
  // frame behind the end scene. It is copied into the layer, not drawn, so the layer's own objects go on top as usual.
  void useBackdrop(const bool enable) { mUseBackdrop = enable; }

  void requestTexturePass(const Rc<Texture> &target, RenderLayer layer, int subLow, int subHigh, bool clear);

  // Draw `object` (screen coordinates, whether or not it is visible) into `target` this frame; it is kept until then.
  void requestObjectPass(const Rc<Texture> &target, Rc<RenderObject> object, bool clear);

  // Fill `target` with `color` (straight RGBA, 0-1) this frame, in order with the other passes: all of it (its depth too), or only
  // `rect`, in pixels from its top-left corner (ClearRenderTargetA1-A3).
  void requestFillPass(const Rc<Texture> &target, const Array<GLfloat, 4> &color, Option<irect> rect);

  // Where the frame was last drawn in the window, in window pixels (top-left origin): the window minus the black bars. A window
  // position maps to a frame position through it (the frame is renderSize big).
  const DisplayFit &displayFit() const { return mDisplayFit; }

  // Renders the full scene into the window's default framebuffer (size in pixels). The caller
  // swaps buffers afterwards.
  void render(uvec2 windowSize, float deltaSeconds);
};
} // namespace danmakufu
