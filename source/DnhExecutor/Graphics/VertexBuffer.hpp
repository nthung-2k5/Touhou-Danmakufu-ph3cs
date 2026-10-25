#pragma once

#include "GL.hpp"

namespace danmakufu {
// Which binding point the buffer is used with. (Replaces the SDL GPU usage flag this enum used to
// alias; the access-pattern hint below never mapped onto any GPU API flag.)
enum class BufferType : u8 { Vertex, Index };

enum class BufferUsage : u8 { Static, Dynamic, Stream };

struct BufferUpdateParams {
  ReadOnlySpan<byte> data;
  size_t offset = 0;
};

//****************************************************************************
// GraphicsBuffer
//	GL buffer object with immutable, dynamically-updatable storage (glNamedBufferStorage +
//	GL_DYNAMIC_STORAGE_BIT). Growth reallocates and GPU-copies the old contents. Buffers are
//	attached to a VAO per draw (glVertexArrayVertexBuffer / glVertexArrayElementBuffer) - see
//	PipelineCache::vertexArray() and RenderObject::recordIndexed().
//****************************************************************************
class GraphicsBuffer {
public:
  GraphicsBuffer(const String &name, BufferType type, BufferUsage usage, size_t size);

  GraphicsBuffer(const GraphicsBuffer &) = delete;
  GraphicsBuffer &operator=(const GraphicsBuffer &) = delete;

  GraphicsBuffer(GraphicsBuffer &&other) noexcept = default;
  GraphicsBuffer &operator=(GraphicsBuffer &&other) noexcept = default;

  void bindAsIndexBuffer(GLuint vao) const;

  // `stride` is the byte size of one element in this stream (vertex or instance struct).
  void bindAsVertexBuffer(GLuint vao, u32 bindingSlot, u32 stride, u32 offset = 0) const;

  void update(ReadOnlySpan<byte> data, size_t offset = 0);

  void grow(size_t newSize);

  GLuint handle() const { return mBuffer.get(); }

  size_t capacity() const { return mCapacity; }

private:
  void allocate(size_t size);

  gl::Buffer mBuffer;
  String mName;
  BufferType mType;
  BufferUsage mUsage;
  size_t mCapacity;
};

// Per-frame ring allocator for transient geometry (SpriteList2D, immediate-mode draws).
class TransientBuffer {
  GraphicsBuffer mBuffer;
  size_t mCursor{0};

public:
  TransientBuffer(const String &name, const BufferType type, const size_t initialCapacity)
      : mBuffer{name, type, BufferUsage::Stream, initialCapacity} {}

  size_t append(const ReadOnlySpan<byte> data) {
    const size_t offset = mCursor;
    mBuffer.update(data, offset);
    mCursor += data.size();
    return offset;
  }

  void reset() { mCursor = 0; }

  GraphicsBuffer &buffer() { return mBuffer; }
};

class BufferManager final : Singleton<BufferManager> {
  friend class Singleton;

public:
  GraphicsBuffer *createBuffer(const String &name, BufferType type, BufferUsage usage, size_t size);

  template <typename T> void updateBuffer(const String &name, Span<T> data, size_t elementOffset = 0);

  GraphicsBuffer *buffer(const String &name);

private:
  HashMap<String, Box<GraphicsBuffer>> mBuffers;
};

//****************************************************************************
// UniformStream
//	Replaces the old per-draw "push uniform data" model. One persistently-mapped UBO is split into
//	three frame-sized regions; each draw sub-allocates its uniform blocks from the current
//	region (aligned to GL_UNIFORM_BUFFER_OFFSET_ALIGNMENT) and binds the range to a fixed
//	binding point (see the GLSL contract in Graphics/shaders/*.glsl). A fence per region keeps
//	the CPU from overwriting data the GPU is still reading.
//
//	Identical consecutive pushes to the same binding (typically the camera) are skipped: the
//	binding point still refers to the earlier, identical range.
//****************************************************************************
class UniformStream final : public Singleton<UniformStream> {
  friend class Singleton;

public:
  // GLSL `layout(std140, binding = N)` points - keep in sync with Graphics/shaders/*.glsl.
  enum Binding : u32 {
    CAMERA = 0,
    OBJECT = 1,
    FOG = 2,
    LIGHT = 3,
    BINDING_COUNT = 4,
  };

private:
  static constexpr size_t REGION_COUNT = 3;
  static constexpr size_t REGION_SIZE = 8u * 1024u * 1024u;

  gl::Buffer mBuffer;
  byte *mMapped{nullptr};
  size_t mAlignment{256};

  size_t mRegion{0};
  size_t mCursor{0};
  Array<GLsync, REGION_COUNT> mFences{};

  struct LastPush {
    Vec<byte> data;
    bool valid{false};
  };
  Array<LastPush, BINDING_COUNT> mLast{};

  UniformStream() = default;

  void waitForRegion(size_t region);
  void invalidateCache();

public:
  ~UniformStream() override;

  // Call once after the GL context exists.
  void initialize();
  void shutdown();

  // Frame bracket - FrameRenderer::render() calls these around all scene drawing.
  void beginFrame();
  void endFrame();

  void push(Binding binding, const void *data, size_t size);

  template <typename T> void push(const Binding binding, const T &value) { push(binding, &value, sizeof(T)); }
};
} // namespace danmakufu
