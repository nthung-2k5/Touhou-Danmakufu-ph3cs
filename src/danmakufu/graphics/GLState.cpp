#include "danmakufu/graphics/GLState.hpp"

using namespace danmakufu;

void GLState::initialize() {
  glClipControl(GL_UPPER_LEFT, GL_ZERO_TO_ONE);
  mClipUpperLeft = true;

  // With the flipped (upper-left) clip origin the on-screen winding of a triangle is inverted
  // in GL's own window space, so the engine's on-screen-clockwise front face is GL_CCW here.
  glFrontFace(GL_CCW);

  glDisable(GL_SCISSOR_TEST);
  glDisable(GL_STENCIL_TEST);
  glDisable(GL_FRAMEBUFFER_SRGB);
  glDepthFunc(GL_LEQUAL);
  glDepthRange(0.0, 1.0);

  mProgram = mVertexArray = mFramebuffer = 0;
  glUseProgram(0);
  glBindVertexArray(0);
  // (framebuffer 0 is already bound on a fresh context; the cache starts at 0 to match)

  // Force the next blend()/cull()/depth() call to issue GL calls.
  mBlend = BlendMode::RESET;
  mCullKnown = false;
  mDepthTest = true;
  mDepthWrite = false;
  depth(false, true);
}

void GLState::useProgram(const GLuint program) {
  if (program == mProgram) return;
  glUseProgram(program);
  mProgram = program;
}

void GLState::bindVertexArray(const GLuint vao) {
  if (vao == mVertexArray) return;
  glBindVertexArray(vao);
  mVertexArray = vao;
}

void GLState::bindFramebuffer(const GLuint fbo) {
  if (fbo == mFramebuffer) return;
  glBindFramebuffer(GL_FRAMEBUFFER, fbo);
  mFramebuffer = fbo;
}

void GLState::blend(const BlendMode mode) {
  if (mode == mBlend) return;
  mBlend = mode;

  const BlendFunc f = blendFunc(mode);
  if (!f.enable) {
    glDisable(GL_BLEND);
    return;
  }

  glEnable(GL_BLEND);
  glBlendFuncSeparate(f.srcColor, f.dstColor, f.srcAlpha, f.dstAlpha);
  glBlendEquationSeparate(f.colorOp, f.alphaOp);
}

void GLState::cull(const CullMode mode) {
  const GLenum face = cullFace(mode);
  if (mCullKnown && face == mCull) return;
  mCull = face;
  mCullKnown = true;

  if (face == 0) {
    glDisable(GL_CULL_FACE);
  } else {
    glEnable(GL_CULL_FACE);
    glCullFace(face);
  }
}

void GLState::depth(const bool test, const bool write) {
  if (test != mDepthTest) {
    if (test) {
      glEnable(GL_DEPTH_TEST);
    } else {
      glDisable(GL_DEPTH_TEST);
    }
    mDepthTest = test;
  }

  if (write != mDepthWrite) {
    glDepthMask(write ? GL_TRUE : GL_FALSE);
    mDepthWrite = write;
  }
}

void GLState::clipOriginUpperLeft(const bool upperLeft) {
  if (upperLeft == mClipUpperLeft) return;
  glClipControl(upperLeft ? GL_UPPER_LEFT : GL_LOWER_LEFT, GL_ZERO_TO_ONE);
  mClipUpperLeft = upperLeft;
}

void GLState::apply(
  const BlendMode mode, const CullMode cullMode, const bool depthTest, const bool depthWrite, const bool hasDepthTarget
) {
  blend(mode);
  cull(cullMode);
  // Without a depth attachment depth testing is a no-op in GL, but keep it off so the cached
  // state matches what a depth-less pass actually wants.
  depth(depthTest && hasDepthTarget, depthWrite && hasDepthTarget);
}
