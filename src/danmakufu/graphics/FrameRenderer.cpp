#include "danmakufu/graphics/FrameRenderer.hpp"

#include "danmakufu/graphics/Camera.hpp"
#include "danmakufu/core/Log.hpp"
#include "danmakufu/graphics/GLState.hpp"
#include "danmakufu/graphics/Graphics.hpp"
#include "danmakufu/graphics/RenderObject.hpp"
#include "danmakufu/graphics/Texture.hpp"
#include "danmakufu/Engine.hpp"

using namespace danmakufu;

namespace {
// Background/Stage have no active camera - a flat orthographic projection mapping pixel
// space directly to clip space (identical to Graphics::viewportMatrix()) stands in for both
// the 2D and 3D camera slots RenderContext expects, so RenderObject::recordIndexed doesn't
// need a third code path for "no camera".
CameraData orthoCameraData(const mat4 &viewportMatrix) {
  return CameraData{
    .viewProjectionMatrix = viewportMatrix,
    .viewMatrix = mat4{1.f},
    .projectionMatrix = viewportMatrix,
    .viewPosition = vec3{0.f},
  };
}

// The default framebuffer's origin is its bottom-left, the fit's is the top-left.
void setDisplayViewport(const DisplayFit &fit, const uvec2 windowSize) {
  glViewport(
    fit.x, static_cast<GLint>(windowSize.y) - fit.y - fit.height, static_cast<GLsizei>(fit.width), static_cast<GLsizei>(fit.height)
  );
}

void blit(const Texture &from, const Texture &to) {
  glBlitNamedFramebuffer(
    from.framebuffer(),
    to.framebuffer(),
    0,
    0,
    static_cast<GLint>(from.width()),
    static_cast<GLint>(from.height()),
    0,
    0,
    static_cast<GLint>(to.width()),
    static_cast<GLint>(to.height()),
    GL_COLOR_BUFFER_BIT,
    GL_NEAREST
  );
}
} // namespace

void FrameRenderer::initialize() {
  FrameRenderer &inst = *this;
  inst.mLayers.allocateTargets(engine().graphics().renderSize());

  // The pictures the transition effect keeps (see captureTransition). Made now, not in the middle of a frame: creating a render target
  // there leaves the GL state the display pass relies on changed.
  const uvec2 size = engine().graphics().renderSize();
  inst.mLastFrame = TextureManager::instance().createRenderTarget("__LAST_FRAME__", size.x, size.y, false);
  inst.mTransition = TextureManager::instance().createRenderTarget(TRANSITION_TARGET, size.x, size.y, false);
  inst.mScreenCopy = TextureManager::instance().createRenderTarget(SCREEN_TEXTURE, size.x, size.y, false);
}

const Texture *FrameRenderer::screenTexture() {
  if (!mScreenCopy || mScreenCopy->state() != AssetState::Ready) return nullptr;
  if (mScreenCopiedEpoch == mScreenEpoch) return mScreenCopy.get();

  // From whatever is bound (a layer's target, its multisampled twin - the blit resolves it - or a render target of a texture pass)
  const GLuint source = engine().graphics().glState().framebuffer();
  if (source == 0) return nullptr;
  const auto width = static_cast<GLint>(std::min(mDrawSize.x, mScreenCopy->width()));
  const auto height = static_cast<GLint>(std::min(mDrawSize.y, mScreenCopy->height()));
  glBlitNamedFramebuffer(
    source, mScreenCopy->framebuffer(), 0, 0, width, height, 0, 0, width, height, GL_COLOR_BUFFER_BIT, GL_NEAREST
  );
  mScreenCopiedEpoch = mScreenEpoch;
  return mScreenCopy.get();
}

void FrameRenderer::drawLayer(const RenderLayer layer, const Rc<Texture> &accumulator) {
  Rc<Texture> &target = mLayers.target(layer);
  if (!target || target->state() != AssetState::Ready) return;

  const bool isWorld = layer == RenderLayer::World;
  const bool accumulatorReady = accumulator && accumulator->state() == AssetState::Ready;

  // Seed the layer target with whatever's been composited so far, so blend modes that read
  // the destination (MULTIPLY, SHADOW, INV_DESTRGB, ALPHA) see the correct backdrop.
  // Background starts the frame, so it has nothing to seed from - it clears to transparent
  // below instead.
  // With MSAA the layer is drawn into the target's multisampled twin and resolved into the plain
  // texture afterwards (see the end of this function); otherwise straight into the texture's FBO.
  const bool multisampled = target->samples() > 1;
  const GLuint drawFbo = multisampled ? target->msaaFramebuffer() : target->framebuffer();

  if (layer != RenderLayer::Background && accumulatorReady) {
    // A single-sample -> multisample blit replicates each pixel across its samples.
    glBlitNamedFramebuffer(
      accumulator->framebuffer(), drawFbo, 0, 0, static_cast<GLint>(accumulator->width()),
      static_cast<GLint>(accumulator->height()), 0, 0, static_cast<GLint>(target->width()),
      static_cast<GLint>(target->height()), GL_COLOR_BUFFER_BIT, GL_NEAREST
    );
  }

  GLState &state = engine().graphics().glState();
  state.bindFramebuffer(drawFbo);
  state.clipOriginUpperLeft(true);

  if (layer == RenderLayer::Background) {
    constexpr Array<GLfloat, 4> transparent{0.f, 0.f, 0.f, 0.f};
    glClearNamedFramebufferfv(drawFbo, GL_COLOR, 0, transparent.data());

    if (mUseBackdrop && mBackdrop && mBackdrop->state() == AssetState::Ready) {
      glBlitNamedFramebuffer(
        mBackdrop->framebuffer(), drawFbo, 0, 0, static_cast<GLint>(mBackdrop->width()),
        static_cast<GLint>(mBackdrop->height()), 0, 0, static_cast<GLint>(target->width()),
        static_cast<GLint>(target->height()), GL_COLOR_BUFFER_BIT, GL_NEAREST
      );
    }
  }

  const bool hasDepth = isWorld && target->hasDepth();
  if (hasDepth) {
    // Depth clears honour the depth write mask.
    state.depth(false, true);
    constexpr GLfloat farDepth = 1.0f;
    glClearNamedFramebufferfv(drawFbo, GL_DEPTH, 0, &farDepth);
  }

  drawSublayers(layer, *target, mLayers.order(layer).all(), false, isWorld);

  if (multisampled) target->resolve();
}

void FrameRenderer::drawSublayers(
  const RenderLayer layer, const Texture &target, const Span<const u16> subLayers, const bool ignoreVisibility,
  const bool useScreenCamera
) {
  const bool isWorld = layer == RenderLayer::World;
  const bool hasDepth = isWorld && target.hasDepth();

  Graphics &graphics = engine().graphics();

  if (isWorld) {
    const irect frame = graphics.worldViewportRect();
    glViewport(frame.x(), frame.y(), frame.width(), frame.height());
  } else {
    glViewport(0, 0, static_cast<GLsizei>(target.width()), static_cast<GLsizei>(target.height()));
  }

  const CameraData ortho = orthoCameraData(isWorld ? graphics.worldViewportMatrix() : graphics.viewportMatrix());
  const CameraData world = graphics.camera()->uniform();
  // The script's 2D camera (Set2DCameraFocusX ...) moves, turns and scales what is drawn in the stage frame, up to the camera-focus-
  // permit sub-layer; what is drawn above it (the HUD) stays where it is. Its matrix works on the frame's own coordinates.
  const CameraData screenCamera = orthoCameraData(graphics.worldViewportMatrix() * graphics.camera2D()->cameraMatrix());

  mDrawSize = uvec2{target.width(), target.height()};
  auto &subs = mLayers.sublayers(layer);
  for (const u16 i : subLayers) {
    if (i >= subs.size()) continue; // (nothing was ever drawn on it)
    SubLayer &sub = subs[i];
    if ((!sub.isVisible() && !ignoreVisibility) || sub.queue.empty()) continue;
    sub.sort();
    ++mScreenEpoch; // each render priority sees the screen as it is when its first screen-reading object is drawn

    const RenderContext ctx{
      .camera2D = useScreenCamera && isWorld && sub.followsCamera.value_or(i <= CAMERA_FOCUS_PERMIT_SUBLAYER) ? screenCamera : ortho,
      .camera3D = isWorld ? world : ortho, // only 3D content picks up `world`.
      .fog = graphics.fogState(),
      .light = graphics.lightState(),
      .hasDepthTarget = hasDepth,
      .time = mTime,
      .shaderOverride = sub.shaderOverride,
      .targetSize = vec2{target.width(), target.height()},
    };

    for (RenderObject *obj : sub.queue) {
      if (obj) obj->record(ctx);
    }
  }
}

void FrameRenderer::requestTexturePass(
  const Rc<Texture> &target, const RenderLayer layer, const int subLow, const int subHigh, const bool clear
) {
  if (!target) return;
  mTexturePasses.push_back(TexturePass{.target = target, .clear = clear, .layer = layer, .subLow = subLow, .subHigh = subHigh});
}

void FrameRenderer::requestObjectPass(const Rc<Texture> &target, Rc<RenderObject> object, const bool clear) {
  if (!target || !object) return;
  mTexturePasses.push_back(TexturePass{.target = target, .clear = clear, .object = MOVE(object)});
}

void FrameRenderer::requestFillPass(const Rc<Texture> &target, const Array<GLfloat, 4> &color, const Option<irect> rect) {
  if (!target) return;
  mTexturePasses.push_back(TexturePass{.target = target, .fillColor = color, .fillRect = rect});
}

void FrameRenderer::runTexturePasses() {
  if (mTexturePasses.empty()) return;

  GLState &state = engine().graphics().glState();
  Graphics &graphics = engine().graphics();

  for (const TexturePass &pass : mTexturePasses) {
    if (pass.target->state() != AssetState::Ready || pass.target->framebuffer() == 0) continue;

    state.bindFramebuffer(pass.target->framebuffer());
    state.clipOriginUpperLeft(true);

    if (pass.fillColor) {
      // Rows of a render target run from its top (see GLState's clip-origin note), so the rectangle needs no flip
      if (pass.fillRect) {
        const irect &r = *pass.fillRect;
        glEnable(GL_SCISSOR_TEST);
        glScissor(r.left(), r.top(), std::max(r.size.x, 0), std::max(r.size.y, 0));
        glClearNamedFramebufferfv(pass.target->framebuffer(), GL_COLOR, 0, pass.fillColor->data());
        glDisable(GL_SCISSOR_TEST);
      } else {
        glClearNamedFramebufferfv(pass.target->framebuffer(), GL_COLOR, 0, pass.fillColor->data());
        if (pass.target->hasDepth()) {
          state.depth(false, true);
          constexpr GLfloat farDepth = 1.0f;
          glClearNamedFramebufferfv(pass.target->framebuffer(), GL_DEPTH, 0, &farDepth);
        }
      }
      continue;
    }

    if (pass.clear) {
      constexpr Array<GLfloat, 4> transparent{0.f, 0.f, 0.f, 0.f};
      glClearNamedFramebufferfv(pass.target->framebuffer(), GL_COLOR, 0, transparent.data());
      if (pass.target->hasDepth()) {
        state.depth(false, true); // depth clears honour the depth write mask
        constexpr GLfloat farDepth = 1.0f;
        glClearNamedFramebufferfv(pass.target->framebuffer(), GL_DEPTH, 0, &farDepth);
      }
    }

    if (pass.object) {
      glViewport(0, 0, static_cast<GLsizei>(pass.target->width()), static_cast<GLsizei>(pass.target->height()));

      const CameraData ortho = orthoCameraData(graphics.viewportMatrix());
      const RenderContext ctx{
        .camera2D = ortho,
        .camera3D = ortho,
        .fog = graphics.fogState(),
        .light = graphics.lightState(),
        .hasDepthTarget = false,
        .time = mTime,
        .shaderOverride = nullptr,
        .targetSize = vec2{pass.target->width(), pass.target->height()},
      };
      mDrawSize = uvec2{pass.target->width(), pass.target->height()};
      ++mScreenEpoch;

      const bool wasVisible = pass.object->visible;
      pass.object->visible = true; // the source object is typically kept hidden from the normal pass
      pass.object->record(ctx);
      pass.object->visible = wasVisible;
    } else {
      drawSublayers(pass.layer, *pass.target, mLayers.order(pass.layer).range(pass.subLow, pass.subHigh), true);
    }
  }

  mTexturePasses.clear();
}

void FrameRenderer::drawFullscreen(
  const Program &program, const Texture &source, const ObjectData &objectData, const bool nearest
) const {
  GLState &state = engine().graphics().glState();
  PipelineCache &cache = engine().graphics().pipelines();

  state.useProgram(program.handle());
  state.bindVertexArray(cache.vertexArray(VertexFormat::None)); // positions come from gl_VertexID

  glBindTextureUnit(0, source.handle());
  SamplerKey sampler{};
  if (nearest) {
    sampler.minFilter = sampler.magFilter = TextureFilter::Point;
    sampler.mipFilter = TextureFilter::None;
  }
  glBindSampler(0, cache.sampler(sampler));

  engine().graphics().uniforms().push(UniformStream::OBJECT, objectData);

  glDrawArrays(GL_TRIANGLES, 0, 3);
}

void FrameRenderer::compositeLayer(const RenderLayer layer, const Rc<Texture> &accumulator) {
  const Rc<Texture> &target = mLayers.target(layer);
  if (!target || target->state() != AssetState::Ready || !accumulator || accumulator->state() != AssetState::Ready)
    return;

  const Rc<Program> &effect = mLayers.layerEffect(layer);
  if (!effect || effect->state() != AssetState::Ready) {
    // No per-layer effect: a straight framebuffer blit is equivalent to (and cheaper than) a
    // full-screen textured pass.
    blit(*target, *accumulator);
    return;
  }

  GLState &state = engine().graphics().glState();
  state.bindFramebuffer(accumulator->framebuffer());
  state.clipOriginUpperLeft(true);
  state.apply(BlendMode::NONE, CullMode::NONE, false, false, false);
  glViewport(0, 0, static_cast<GLsizei>(accumulator->width()), static_cast<GLsizei>(accumulator->height()));

  const ObjectData objectData{
    .modelMatrix = mat4{1.f},
    .color = vec4{1.f},
    .time = mTime,
    .flags = 0,
  };
  drawFullscreen(*effect, *target, objectData);
}

void FrameRenderer::holdTransition(const bool frameOnly) {
  if (mTransitionPhase != TransitionPhase::Held) {
    mTransitionRequested = true;
    mTransitionRect.reset();
    if (frameOnly) mTransitionRect = engine().graphics().worldViewportRect();
  } else if (!frameOnly) {
    mTransitionRect.reset();
  }
  mTransitionPhase = TransitionPhase::Held;
  mTransitionAlpha = 1.f;
  mTransitionStep = 0.f;
}

void FrameRenderer::releaseTransition(const int fadeFrames) {
  if (mTransitionPhase == TransitionPhase::Idle) return;
  if (fadeFrames <= 0) {
    clearTransition();
    return;
  }
  mTransitionPhase = TransitionPhase::Fading;
  mTransitionStep = 1.f / static_cast<float>(fadeFrames);
}

void FrameRenderer::clearTransition() {
  mTransitionPhase = TransitionPhase::Idle;
  mTransitionAlpha = 0.f;
  mTransitionStep = 0.f;
  mTransitionRect.reset();
}

void FrameRenderer::drawTransitionOverlay(const Rc<Texture> &accumulator) {
  if (mTransitionPhase == TransitionPhase::Idle) return;
  if (!mTransition || mTransition->state() != AssetState::Ready || !accumulator || accumulator->framebuffer() == 0) return;

  const Rc<Program> shader = ShaderManager::instance().builtin("composite");
  if (!shader || shader->state() != AssetState::Ready) return;

  GLState &state = engine().graphics().glState();
  state.bindFramebuffer(accumulator->framebuffer());
  state.clipOriginUpperLeft(true);
  state.apply(BlendMode::ALPHA, CullMode::NONE, false, false, false);
  glViewport(0, 0, static_cast<GLsizei>(accumulator->width()), static_cast<GLsizei>(accumulator->height()));

  const ObjectData objectData{
    .modelMatrix = mat4{1.f},
    .color = vec4{1.f, 1.f, 1.f, std::clamp(mTransitionAlpha, 0.f, 1.f)},
    .time = mTime,
    .flags = 0,
  };
  if (mTransitionRect) {
    // (rows of a render target run from its top, as in runTexturePasses)
    glEnable(GL_SCISSOR_TEST);
    glScissor(mTransitionRect->left(), mTransitionRect->top(), std::max(mTransitionRect->size.x, 0), std::max(mTransitionRect->size.y, 0));
  }
  drawFullscreen(*shader, *mTransition, objectData);
  if (mTransitionRect) glDisable(GL_SCISSOR_TEST);

  if (mTransitionPhase == TransitionPhase::Fading) {
    mTransitionAlpha -= mTransitionStep;
    if (mTransitionAlpha <= 0.f) {
      clearTransition();
    }
  }
}

void FrameRenderer::drawDisplay(const uvec2 windowSize) {
  Graphics &graphics = engine().graphics();
  const Texture &primary = graphics.defaultBackBufferRenderTarget();
  if (primary.state() != AssetState::Ready) return;

  const DisplaySettings *display = graphics.displaySettings();
  const Rc<Program> shader = display->shader && display->shader->state() == AssetState::Ready
                               ? display->shader
                               : ShaderManager::instance().builtin("display");
  if (!shader || shader->state() != AssetState::Ready) return;

  GLState &state = engine().graphics().glState();
  // The window system shows the default framebuffer's row 0 at the bottom, so unlike every
  // offscreen pass this one uses GL's native lower-left origin (see GLState).
  state.bindFramebuffer(0);
  state.clipOriginUpperLeft(false);
  state.apply(BlendMode::NONE, CullMode::NONE, false, false, false);

  // The picture keeps its proportions: the window around it stays black (the clear ignores the viewport).
  mDisplayFit = fitDisplay(
    ivec2{windowSize}, ivec2{static_cast<int>(primary.width()), static_cast<int>(primary.height())}, graphics.scalingMode()
  );
  constexpr Array<GLfloat, 4> black{0.f, 0.f, 0.f, 1.f};
  glClearNamedFramebufferfv(0, GL_COLOR, 0, black.data());
  setDisplayViewport(mDisplayFit, windowSize);

  // The built-in shader knows the mode by its number; a shader the game's display settings name just draws the picture
  const ObjectData objectData{
    .modelMatrix = display->mDisplayMatrix,
    .color = vec4{1.f},
    .time = mTime,
    .flags = static_cast<u32>(mDisplayFit.mode),
  };
  drawFullscreen(*shader, primary, objectData, scalingUsesNearestSampler(mDisplayFit.mode));
}

void FrameRenderer::drawOverlay(const uvec2 windowSize) {
  const Graphics &graphics = engine().graphics();
  const Rc<Texture> &overlay = graphics.secondaryRenderTarget();
  if (!overlay || overlay->state() != AssetState::Ready) return;

  const Rc<Program> shader = ShaderManager::instance().builtin("composite");
  if (!shader || shader->state() != AssetState::Ready) return;

  GLState &state = engine().graphics().glState();
  state.bindFramebuffer(0);
  state.clipOriginUpperLeft(false);
  state.apply(BlendMode::ALPHA, CullMode::NONE, false, false, false);

  setDisplayViewport(mDisplayFit, windowSize); // (the fit of the display pass just before)

  const ObjectData objectData{
    .modelMatrix = mat4{1.f},
    .color = vec4{1.f},
    .time = mTime,
    .flags = 0,
  };
  drawFullscreen(*shader, *overlay, objectData, scalingUsesNearestSampler(mDisplayFit.mode));

  // The overlay is a persistent "draw once, present every frame until redrawn" surface (the
  // legacy secondary back buffer) - clear it now so next frame starts blank unless a script
  // draws to it again.
  constexpr Array<GLfloat, 4> transparent{0.f, 0.f, 0.f, 0.f};
  glClearNamedFramebufferfv(overlay->framebuffer(), GL_COLOR, 0, transparent.data());
}

void FrameRenderer::render(const uvec2 windowSize, const float deltaSeconds) {
  mTime += deltaSeconds;

  Graphics &graphics = engine().graphics();
  graphics.camera()->updateWorldViewMatrix(); // (the camera setters do not flag a change, and it is cheap)
  if (graphics.camera()->isProjectionMatrixChanged()) graphics.camera()->updateProjectionMatrix();
  graphics.camera()->updateViewProjectionMatrix();
  // The 2D camera's clip is the stage frame, in the frame's own coordinates
  {
    const irect frame = graphics.worldViewportRect();
    graphics.camera2D()->clip(irect{0, 0, frame.width(), frame.height()});
  }
  graphics.camera2D()->updateMatrix();

  engine().graphics().uniforms().beginFrame();

  const Rc<Texture> accumulator = graphics.primaryRenderTarget();

  // The transition picture is the frame before this one, and this frame already draws it (the fading sprite is made in the frame that
  // asks for the capture): copy it before anything is drawn. It comes from the copy of the last frame, not from the accumulator, which
  // cannot be copied at the start of a frame.
  if (mTransitionRequested) {
    mTransitionRequested = false;
    if (mTransition && mTransition->state() == AssetState::Ready && mLastFrame && mLastFrame->state() == AssetState::Ready) {
      blit(*mLastFrame, *mTransition);
      // A frame's alpha is 0 where nothing was drawn, but the window showed black there: the kept picture is opaque
      constexpr Array<GLfloat, 4> opaque{0.f, 0.f, 0.f, 1.f};
      glColorMask(GL_FALSE, GL_FALSE, GL_FALSE, GL_TRUE);
      glClearNamedFramebufferfv(mTransition->framebuffer(), GL_COLOR, 0, opaque.data());
      glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    }
  }

  // Render-to-texture requests first: the layers below may sample the results.
  runTexturePasses();

  for (const RenderLayer layer : {RenderLayer::Background, RenderLayer::World, RenderLayer::Stage}) {
    drawLayer(layer, accumulator);
    compositeLayer(layer, accumulator);
  }

  // Engine-owned hold/fade transition overlay sits above all layers and survives stage teardown.
  drawTransitionOverlay(accumulator);

  // Kept for the next frame, which may ask for it as its transition picture
  if (mLastFrame && mLastFrame->state() == AssetState::Ready) blit(*accumulator, *mLastFrame);

  if (mCaptureRequested) {
    mCaptureRequested = false;
    if (!mBackdrop) {
      mBackdrop = TextureManager::instance().createRenderTarget(
        "__BACKDROP__", accumulator->width(), accumulator->height(), false
      );
    }
    if (mBackdrop && mBackdrop->state() == AssetState::Ready) blit(*accumulator, *mBackdrop);
  }

  drawDisplay(windowSize);
  drawOverlay(windowSize);

  // Leave the context in the renderer's baseline (top-left origin, default framebuffer) so the
  // next frame - and anything else sharing the context - starts from a known state.
  engine().graphics().glState().clipOriginUpperLeft(true);

  engine().graphics().uniforms().endFrame();

  mLayers.clear();
}
