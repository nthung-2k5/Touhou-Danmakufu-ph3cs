#include "danmakufu/graphics/RenderState.hpp"

using namespace danmakufu;

namespace {
constexpr BlendFunc make(
  const GLenum srcColor, const GLenum dstColor, const GLenum colorOp, const GLenum srcAlpha, const GLenum dstAlpha,
  const GLenum alphaOp
) {
  return BlendFunc{true, srcColor, dstColor, colorOp, srcAlpha, dstAlpha, alphaOp};
}
} // namespace

BlendFunc danmakufu::blendFunc(const BlendMode mode) {
  switch (mode) {
  default:
  case BlendMode::NONE:
    return BlendFunc{};

  // ALPHA_INV shares ALPHA's blend factors; the RGB inversion is done in the pixel shader
  // via the ObjectData invert-RGB flag.
  case BlendMode::ALPHA:
  case BlendMode::ALPHA_INV:
    return make(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_FUNC_ADD, GL_ONE, GL_ONE_MINUS_SRC_ALPHA, GL_FUNC_ADD);

  case BlendMode::ADD_RGB:
    return make(GL_ONE, GL_ONE, GL_FUNC_ADD, GL_ONE, GL_ONE, GL_FUNC_ADD);

  case BlendMode::ADD_ARGB:
    return make(GL_SRC_ALPHA, GL_ONE, GL_FUNC_ADD, GL_ONE, GL_ONE_MINUS_SRC_ALPHA, GL_FUNC_ADD);

  case BlendMode::MULTIPLY:
    return make(GL_ZERO, GL_SRC_COLOR, GL_FUNC_ADD, GL_ONE, GL_ONE_MINUS_SRC_ALPHA, GL_FUNC_ADD);

  case BlendMode::SUBTRACT:
    return make(
      GL_SRC_ALPHA, GL_ONE, GL_FUNC_REVERSE_SUBTRACT, GL_ONE, GL_ONE_MINUS_SRC_ALPHA, GL_FUNC_REVERSE_SUBTRACT
    );

  case BlendMode::SHADOW:
    return make(GL_ZERO, GL_ONE_MINUS_SRC_COLOR, GL_FUNC_ADD, GL_ONE, GL_ONE_MINUS_SRC_ALPHA, GL_FUNC_ADD);

  case BlendMode::INV_DESTRGB:
    return make(
      GL_ONE_MINUS_DST_COLOR, GL_ONE_MINUS_SRC_COLOR, GL_FUNC_ADD, GL_ONE, GL_ONE_MINUS_SRC_ALPHA, GL_FUNC_ADD
    );
  }
}

GLenum danmakufu::cullFace(const CullMode mode) {
  switch (mode) {
  default:
  case CullMode::NONE:
    return 0;
  case CullMode::CLOCKWISE:
    return GL_FRONT;
  case CullMode::COUNTER_CLOCKWISE:
    return GL_BACK;
  }
}

GLenum danmakufu::primitiveMode(const PrimitiveType type) {
  switch (type) {
  default:
  case PrimitiveType::LineList:
    return GL_LINES;
  case PrimitiveType::LineStrip:
    return GL_LINE_STRIP;
  case PrimitiveType::TriangleList:
    return GL_TRIANGLES;
  case PrimitiveType::TriangleStrip:
    return GL_TRIANGLE_STRIP;
  }
}

GLenum danmakufu::magFilter(const TextureFilter filter) {
  switch (filter) {
  default:
  case TextureFilter::None:
  case TextureFilter::Point:
    return GL_NEAREST;
  case TextureFilter::Linear:
  case TextureFilter::Anisotropic:
    return GL_LINEAR;
  }
}

GLenum danmakufu::minFilter(const TextureFilter filter, const TextureFilter mipFilter) {
  const bool linear = filter == TextureFilter::Linear || filter == TextureFilter::Anisotropic;
  const bool mipLinear = mipFilter == TextureFilter::Linear || mipFilter == TextureFilter::Anisotropic;
  // FILTER_NONE on the mip filter means "no mipmapping" - sample level 0 only.
  if (mipFilter == TextureFilter::None) return linear ? GL_LINEAR : GL_NEAREST;
  if (linear) return mipLinear ? GL_LINEAR_MIPMAP_LINEAR : GL_LINEAR_MIPMAP_NEAREST;
  return mipLinear ? GL_NEAREST_MIPMAP_LINEAR : GL_NEAREST_MIPMAP_NEAREST;
}
