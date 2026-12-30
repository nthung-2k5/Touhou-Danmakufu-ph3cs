#pragma once

#include "danmakufu/graphics/GL.hpp"
#include "danmakufu/graphics/RenderState.hpp"

namespace danmakufu {
//****************************************************************************
// SamplerKey
//****************************************************************************
struct SamplerKey {
  TextureFilter minFilter{TextureFilter::Linear};
  TextureFilter magFilter{TextureFilter::Linear};
  TextureFilter mipFilter{TextureFilter::Linear};
  bool wrap{false}; // repeat the texture outside 0..1 instead of clamping to its edge

  bool operator==(const SamplerKey &) const = default;
};
} // namespace danmakufu

template <> struct std::hash<danmakufu::SamplerKey> {
  size_t operator()(const danmakufu::SamplerKey &key) const noexcept {
    return std::hash<uint8_t>{}(static_cast<uint8_t>(key.minFilter)) ^ (std::hash<uint8_t>{}(static_cast<uint8_t>(key.magFilter)) << 1) ^
           (std::hash<uint8_t>{}(static_cast<uint8_t>(key.mipFilter)) << 2) ^
           (std::hash<uint8_t>{}(key.wrap ? 1 : 0) << 3);
  }
};

namespace danmakufu {
//****************************************************************************
// PipelineCache
//  OpenGL has no pipeline objects, so what this caches is the part of a "pipeline" that does
//  take real GL objects: one VAO per vertex format (attribute layout + instance divisors) and
//  one sampler object per filter combination. Blend/cull/depth are applied per draw through
//  GLState (see graphics/GLState.hpp).
//****************************************************************************
class PipelineCache final {
  friend class Graphics; // the one owner: Graphics::pipelines()

  struct FormatEntry {
    gl::VertexArray vao;
    Array<u32, 2> strides{}; // per binding slot: [0] = vertex, [1] = instance
  };

  Array<FormatEntry, 5> mFormats; // indexed by VertexFormat
  HashMap<SamplerKey, gl::Sampler> mSamplers;

  PipelineCache() = default;

  FormatEntry &entry(VertexFormat format);

public:
  ~PipelineCache() { clear(); }

  // The VAO describing `format`'s attribute layout (an empty VAO for VertexFormat::None, which
  // core profile still requires for glDrawArrays).
  GLuint vertexArray(VertexFormat format);

  // Byte size of one element of `format`'s stream at `slot` (0 = vertices, 1 = instances).
  u32 stride(VertexFormat format, u32 slot);

  GLuint sampler(const SamplerKey &key);

  void clear();
};
} // namespace danmakufu
