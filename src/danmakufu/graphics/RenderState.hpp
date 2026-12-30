#pragma once

#include "danmakufu/core/Types.hpp"
#include "danmakufu/graphics/GL.hpp"
#include "danmakufu/graphics/Vertex.hpp"

namespace danmakufu {
enum class CullMode : uint8_t {
  NONE,
  CLOCKWISE,
  COUNTER_CLOCKWISE,
};

enum class PrimitiveType : uint8_t {
  LineList,
  LineStrip,
  TriangleList,
  TriangleStrip,
};

enum class VertexFormat : uint8_t {
  None, // no vertex buffer at all - procedural fullscreen-triangle shaders (composite/display)
  Vertex2D,
  Vertex3D,
  Vertex2DInstanced,
  Vertex3DInstanced,
};

// FILTER_NONE means "no filtering" (nearest, no mip), matching the script constant FILTER_NONE.
enum class TextureFilter : uint8_t {
  None,
  Point,
  Linear,
  Anisotropic,
};

// OpenGL-side translations of the engine's render-state enums (see RenderState.cpp).
struct BlendFunc {
  bool enable{false};
  GLenum srcColor{GL_ONE};
  GLenum dstColor{GL_ZERO};
  GLenum colorOp{GL_FUNC_ADD};
  GLenum srcAlpha{GL_ONE};
  GLenum dstAlpha{GL_ZERO};
  GLenum alphaOp{GL_FUNC_ADD};
};

BlendFunc blendFunc(BlendMode mode);

// 0 = culling disabled. Winding: the engine's matrices/geometry were authored for a top-left,
// y-down window space, which the renderer reproduces with glClipControl(GL_UPPER_LEFT); the
// on-screen "clockwise" front face of that convention is GL_CCW in GL's own terms (see
// GLState::initialize()), so CLOCKWISE here means "cull the on-screen-clockwise faces".
GLenum cullFace(CullMode mode);

GLenum primitiveMode(PrimitiveType type);

GLenum magFilter(TextureFilter filter);
// Combines the minification filter with the mip filter into one GL min-filter enum.
GLenum minFilter(TextureFilter filter, TextureFilter mipFilter);
} // namespace danmakufu
