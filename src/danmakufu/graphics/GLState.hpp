#pragma once

#include "danmakufu/graphics/GL.hpp"
#include "danmakufu/graphics/RenderState.hpp"

namespace danmakufu {
//****************************************************************************
// GLState
//	Redundant-state filter over the GL pipeline state the renderer toggles per draw
//	(program, VAO, FBO, blend, cull, depth). The renderer is the only code that changes
//	this state; ImGui's backend saves/restores what it touches, and anything else that
//	pokes GL directly must call initialize() again afterwards.
//
//	Coordinate convention: every offscreen pass runs with glClipControl(GL_UPPER_LEFT,
//	GL_ZERO_TO_ONE) so the engine's D3D-style matrices (GLM_FORCE_LEFT_HANDED +
//	GLM_FORCE_DEPTH_ZERO_TO_ONE), top-left viewport rects, v=0-is-top UVs and top-row-first
//	image uploads all keep working unchanged. The default framebuffer is the one exception:
//	the window system shows its row 0 at the *bottom*, so the final present passes flip to
//	GL_LOWER_LEFT (see clipOriginUpperLeft()).
//****************************************************************************
class GLState final {
  friend class Graphics; // the one owner: Graphics::glState()

  GLuint mProgram{0};
  GLuint mVertexArray{0};
  GLuint mFramebuffer{0};

  BlendMode mBlend{BlendMode::RESET};
  GLenum mCull{0};
  bool mCullKnown{false};
  bool mDepthTest{false};
  bool mDepthWrite{true};
  bool mClipUpperLeft{true};

  GLState() = default;

public:
  // Call once after the context exists: puts the context into the renderer's baseline state.
  void initialize();

  void useProgram(GLuint program);
  void bindVertexArray(GLuint vao);
  void bindFramebuffer(GLuint fbo);
  [[nodiscard]] GLuint framebuffer() const { return mFramebuffer; }

  void blend(BlendMode mode);
  void cull(CullMode mode);
  void depth(bool test, bool write);

  // true = D3D/Vulkan-style top-left origin (offscreen targets); false = GL default bottom-left
  // (the window's default framebuffer).
  void clipOriginUpperLeft(bool upperLeft);

  // Sets the whole fixed-function state a PipelineKey describes in one call.
  void apply(BlendMode mode, CullMode cullMode, bool depthTest, bool depthWrite, bool hasDepthTarget);
};
} // namespace danmakufu
