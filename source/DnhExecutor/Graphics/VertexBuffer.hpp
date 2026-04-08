#pragma once
#include "Vertex.hpp"

#include <globjects/Buffer.h>

namespace danmakufu {
enum class BufferType { Vertex = +GL_ARRAY_BUFFER, Index = +GL_ELEMENT_ARRAY_BUFFER };

enum class BufferUsage { Static = +GL_STATIC_DRAW, Dynamic = +GL_DYNAMIC_DRAW, Stream = +GL_STREAM_DRAW };

struct BufferUpdateParams {
  ReadOnlySpan<byte> data;
  size_t offset = 0;
};

class GraphicBuffer final {
public:
  GraphicBuffer(String name, BufferType type, BufferUsage usage, size_t size);

  GraphicBuffer(const GraphicBuffer &) = delete;
  GraphicBuffer &operator=(const GraphicBuffer &) = delete;

  GraphicBuffer(GraphicBuffer &&other) noexcept;
  GraphicBuffer& operator=(GraphicBuffer&& other) noexcept;

  void bind() const;

  void update(ReadOnlySpan<byte> data, size_t offset = 0);

  void grow(size_t newSize);

  GLuint id() const { return mBuffer->id(); }

  size_t capacity() const { return mCapacity; }

private:
  Box<globjects::Buffer> mBuffer{new globjects::Buffer};
  String mName;
  BufferType mType;
  BufferUsage mUsage;
  size_t mCapacity;
};

class BufferManager final : Singleton<BufferManager> {
  friend class Singleton;

public:
  // Create or retrieve a buffer
  GraphicBuffer *createBuffer(const String &name, BufferType type, BufferUsage usage, size_t size);

  template <typename T> void updateBuffer(const String &name, Span<T> data, size_t elementOffset = 0);

  GraphicBuffer *buffer(const String &name);

private:
  HashMap<String, Box<GraphicBuffer>> mBuffers;
};
} // namespace danmakufu