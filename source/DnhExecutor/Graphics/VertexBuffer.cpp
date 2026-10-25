#include "VertexBuffer.hpp"

#include "Core/Log.hpp"
#include "Core/Memory.hpp"

using namespace danmakufu;

//****************************************************************************
// GraphicsBuffer
//****************************************************************************
GraphicsBuffer::GraphicsBuffer(const String &name, const BufferType type, const BufferUsage usage, const size_t size)
    : mName(name), mType(type), mUsage(usage), mCapacity(std::max<size_t>(size, 1)) {
  allocate(mCapacity);
}

void GraphicsBuffer::allocate(const size_t size) {
  GLuint id = 0;
  glCreateBuffers(1, &id);
  // Immutable storage + DYNAMIC_STORAGE so glNamedBufferSubData can update it. BufferUsage
  // (Static/Dynamic/Stream) is only an access-pattern hint and has no GL storage-flag equivalent.
  glNamedBufferStorage(id, static_cast<GLsizeiptr>(size), nullptr, GL_DYNAMIC_STORAGE_BIT);
  glObjectLabel(GL_BUFFER, id, static_cast<GLsizei>(mName.size()), mName.c_str());
  mBuffer.reset(id);
}

void GraphicsBuffer::bindAsVertexBuffer(const GLuint vao, const u32 bindingSlot, const u32 stride, const u32 offset)
  const {
  glVertexArrayVertexBuffer(vao, bindingSlot, mBuffer.get(), offset, static_cast<GLsizei>(stride));
}

void GraphicsBuffer::bindAsIndexBuffer(const GLuint vao) const { glVertexArrayElementBuffer(vao, mBuffer.get()); }

void GraphicsBuffer::update(const ReadOnlySpan<byte> data, const size_t offset) {
  if (data.empty()) return;

  if (offset + data.size() > mCapacity) {
    grow(offset + data.size());
  }

  glNamedBufferSubData(
    mBuffer.get(), static_cast<GLintptr>(offset), static_cast<GLsizeiptr>(data.size()), data.data()
  );
}

void GraphicsBuffer::grow(const size_t newSize) {
  if (newSize <= mCapacity) return;

  // Double capacity or match newSize
  const size_t oldCapacity = mCapacity;
  gl::Buffer old = MOVE(mBuffer);

  mCapacity = std::max(mCapacity * 2, newSize);
  allocate(mCapacity);

  // Copy existing contents from the old buffer to the new one on the GPU
  if (old && oldCapacity > 0) {
    glCopyNamedBufferSubData(old.get(), mBuffer.get(), 0, 0, static_cast<GLsizeiptr>(oldCapacity));
  }
}

//****************************************************************************
// BufferManager
//****************************************************************************
GraphicsBuffer *BufferManager::createBuffer(const String &name, BufferType type, BufferUsage usage, size_t size) {
  auto buffer = std::make_unique<GraphicsBuffer>(name, type, usage, size);
  auto *ptr = buffer.get();
  mBuffers[name] = MOVE(buffer);
  return ptr;
}

GraphicsBuffer *BufferManager::buffer(const String &name) {
  if (const auto it = mBuffers.find(name); it != mBuffers.end()) {
    return it->second.get();
  }
  return nullptr;
}

template <typename T> void BufferManager::updateBuffer(const String &name, Span<T> data, const size_t elementOffset) {
  if (const auto it = mBuffers.find(name); it != mBuffers.end()) {
    auto byteSpan = memory::asBytes(data);
    it->second->update(byteSpan, elementOffset * sizeof(T));
  }
}

//****************************************************************************
// UniformStream
//****************************************************************************
UniformStream::~UniformStream() { shutdown(); }

void UniformStream::initialize() {
  if (mBuffer) return;

  GLint alignment = 256;
  glGetIntegerv(GL_UNIFORM_BUFFER_OFFSET_ALIGNMENT, &alignment);
  mAlignment = static_cast<size_t>(std::max(alignment, 1));

  GLuint id = 0;
  glCreateBuffers(1, &id);
  constexpr GLbitfield flags = GL_MAP_WRITE_BIT | GL_MAP_PERSISTENT_BIT | GL_MAP_COHERENT_BIT;
  glNamedBufferStorage(id, static_cast<GLsizeiptr>(REGION_SIZE * REGION_COUNT), nullptr, flags);
  glObjectLabel(GL_BUFFER, id, -1, "UniformStream");
  mBuffer.reset(id);

  mMapped = static_cast<byte *>(
    glMapNamedBufferRange(id, 0, static_cast<GLsizeiptr>(REGION_SIZE * REGION_COUNT), flags)
  );
  if (!mMapped) {
    DNH_LOG_ERROR("UniformStream: failed to persistently map the uniform buffer");
    mBuffer.reset();
    return;
  }

  mRegion = 0;
  mCursor = 0;
  invalidateCache();
}

void UniformStream::shutdown() {
  if (gl::contextAlive()) {
    for (GLsync &fence : mFences) {
      if (fence) glDeleteSync(fence);
    }
    if (mBuffer && mMapped) glUnmapNamedBuffer(mBuffer.get());
  }
  mFences.fill(nullptr);
  mMapped = nullptr;
  mBuffer.reset();
}

void UniformStream::invalidateCache() {
  for (auto &last : mLast)
    last.valid = false;
}

void UniformStream::waitForRegion(const size_t region) {
  GLsync &fence = mFences[region];
  if (!fence) return;

  // Normally already signalled (the region was last used REGION_COUNT frames ago).
  const GLenum result = glClientWaitSync(fence, GL_SYNC_FLUSH_COMMANDS_BIT, 1'000'000'000ull);
  if (result == GL_TIMEOUT_EXPIRED || result == GL_WAIT_FAILED) {
    DNH_LOG_WARNING("UniformStream: waiting for a uniform region timed out");
  }
  glDeleteSync(fence);
  fence = nullptr;
}

void UniformStream::beginFrame() {
  if (!mMapped) return;

  mRegion = (mRegion + 1) % REGION_COUNT;
  waitForRegion(mRegion);
  mCursor = 0;
  invalidateCache();
}

void UniformStream::endFrame() {
  if (!mMapped) return;

  if (mFences[mRegion]) glDeleteSync(mFences[mRegion]);
  mFences[mRegion] = glFenceSync(GL_SYNC_GPU_COMMANDS_COMPLETE, 0);
}

void UniformStream::push(const Binding binding, const void *data, const size_t size) {
  if (!mMapped) return;

  LastPush &last = mLast[binding];
  if (last.valid && last.data.size() == size && std::memcmp(last.data.data(), data, size) == 0) {
    return; // the binding point still refers to an identical, earlier range
  }

  const size_t aligned = (size + mAlignment - 1) / mAlignment * mAlignment;
  if (mCursor + aligned > REGION_SIZE) {
    // More uniform blocks than the region holds in one frame: wait for the GPU to drain
    // everything submitted so far, then reuse the region from the start.
    DNH_LOG_WARNING("UniformStream: region exhausted mid-frame, stalling the pipeline to recycle it");
    glFinish();
    mCursor = 0;
    invalidateCache();
  }

  const size_t offset = mRegion * REGION_SIZE + mCursor;
  std::memcpy(mMapped + offset, data, size);
  glBindBufferRange(GL_UNIFORM_BUFFER, binding, mBuffer.get(), static_cast<GLintptr>(offset), static_cast<GLsizeiptr>(size));
  mCursor += aligned;

  last.data.assign(static_cast<const byte *>(data), static_cast<const byte *>(data) + size);
  last.valid = true;
}
