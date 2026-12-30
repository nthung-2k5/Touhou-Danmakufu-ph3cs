#include "danmakufu/graphics/Pipeline.hpp"

using namespace danmakufu;

namespace {
void describeAttribute(const GLuint vao, const VertexAttribute &attr) {
  GLint size = 4;
  GLenum type = GL_FLOAT;
  GLboolean normalized = GL_FALSE;

  switch (attr.format) {
  case VertexElementFormat::Float2:
    size = 2;
    break;
  case VertexElementFormat::Float3:
    size = 3;
    break;
  case VertexElementFormat::Float4:
    size = 4;
    break;
  case VertexElementFormat::UByte4Norm:
    size = 4;
    type = GL_UNSIGNED_BYTE;
    normalized = GL_TRUE;
    break;
  }

  glEnableVertexArrayAttrib(vao, attr.location);
  glVertexArrayAttribFormat(vao, attr.location, size, type, normalized, attr.offset);
  glVertexArrayAttribBinding(vao, attr.location, attr.bufferSlot);
}
} // namespace

void PipelineCache::clear() {
  for (auto &format : mFormats)
    format.vao.reset();
  mSamplers.clear();
}

PipelineCache::FormatEntry &PipelineCache::entry(const VertexFormat format) {
  FormatEntry &e = mFormats[static_cast<size_t>(format)];
  if (e.vao) return e;

  VertexInputLayout layout;
  switch (format) {
  default:
  case VertexFormat::None:
    break;
  case VertexFormat::Vertex2D:
    layout = createVertexInputLayout<Vertex2D>();
    break;
  case VertexFormat::Vertex3D:
    layout = createVertexInputLayout<Vertex3D>();
    break;
  case VertexFormat::Vertex2DInstanced:
    layout = createInstancedInputLayout<Vertex2D, InstanceData>();
    break;
  case VertexFormat::Vertex3DInstanced:
    layout = createInstancedInputLayout<Vertex3D, InstanceData>();
    break;
  }

  GLuint vao = 0;
  glCreateVertexArrays(1, &vao);
  e.vao.reset(vao);

  for (const VertexBufferLayout &buffer : layout.buffers) {
    glVertexArrayBindingDivisor(vao, buffer.slot, buffer.perInstance ? 1 : 0);
    e.strides[buffer.slot] = buffer.pitch;
  }

  for (const VertexAttribute &attr : layout.attributes) {
    describeAttribute(vao, attr);
  }

  return e;
}

GLuint PipelineCache::vertexArray(const VertexFormat format) { return entry(format).vao.get(); }

u32 PipelineCache::stride(const VertexFormat format, const u32 slot) { return entry(format).strides[slot]; }

GLuint PipelineCache::sampler(const SamplerKey &key) {
  if (const auto itr = mSamplers.find(key); itr != mSamplers.end()) {
    return itr->second.get();
  }

  GLuint id = 0;
  glCreateSamplers(1, &id);
  glSamplerParameteri(id, GL_TEXTURE_MIN_FILTER, static_cast<GLint>(minFilter(key.minFilter, key.mipFilter)));
  glSamplerParameteri(id, GL_TEXTURE_MAG_FILTER, static_cast<GLint>(magFilter(key.magFilter)));
  const GLint wrapMode = key.wrap ? GL_REPEAT : GL_CLAMP_TO_EDGE;
  glSamplerParameteri(id, GL_TEXTURE_WRAP_S, wrapMode);
  glSamplerParameteri(id, GL_TEXTURE_WRAP_T, wrapMode);
  glSamplerParameteri(id, GL_TEXTURE_WRAP_R, GL_CLAMP_TO_EDGE);
  glSamplerParameterf(id, GL_TEXTURE_MIN_LOD, 0.0f);
  glSamplerParameterf(id, GL_TEXTURE_MAX_LOD, 1000.0f);
  if (key.minFilter == TextureFilter::Anisotropic || key.magFilter == TextureFilter::Anisotropic) {
    glSamplerParameterf(id, GL_TEXTURE_MAX_ANISOTROPY, 4.0f); // core since 4.6
  }

  return mSamplers.emplace(key, gl::Sampler{id}).first->second.get();
}
