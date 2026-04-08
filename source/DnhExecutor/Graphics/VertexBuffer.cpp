#include "VertexBuffer.hpp"

#include "Core/Memory.hpp"

using namespace danmakufu;
using namespace globjects;

GraphicBuffer::GraphicBuffer(String name, const BufferType type, const BufferUsage usage, const size_t size)
    : mName(MOVE(name)), mType(type), mUsage(usage), mCapacity(size) {
  // Allocate initial storage
  mBuffer->setData(mCapacity, nullptr, static_cast<GLenum>(mUsage));
}

GraphicBuffer::GraphicBuffer(GraphicBuffer &&other) noexcept
    : mBuffer(MOVE(other.mBuffer)), mName(MOVE(other.mName)), mType(other.mType), mUsage(other.mUsage),
      mCapacity(std::exchange(other.mCapacity, 0)) { /* ... */ }

GraphicBuffer &GraphicBuffer::operator=(GraphicBuffer &&other) noexcept {
  if (this != &other) {
    mBuffer = MOVE(other.mBuffer);
    mName = MOVE(other.mName);
    mType = other.mType;
    mUsage = other.mUsage;
    mCapacity = std::exchange(other.mCapacity, 0);
  }

  return *this;
}

void GraphicBuffer::bind() const { mBuffer->bind(static_cast<GLenum>(mType)); }

void GraphicBuffer::update(const ReadOnlySpan<byte> data, const size_t offset) {
  if (offset + data.size() > mCapacity) {
    grow(offset + data.size());
  }
  mBuffer->setSubData(offset, data.size(), data.data());
}

void GraphicBuffer::grow(const size_t newSize) {
  if (newSize <= mCapacity) return;

  // Double capacity or match newSize
  mCapacity = std::max(mCapacity * 2, newSize);

  auto newBuffer = std::make_unique<Buffer>();
  newBuffer->setData(mCapacity, nullptr, static_cast<GLenum>(mUsage));

  // Copy old data to new buffer
  mBuffer->copySubData(newBuffer.get(), 0, 0, mCapacity / 2);

  mBuffer = MOVE(newBuffer);
}

GraphicBuffer *BufferManager::createBuffer(const String &name, BufferType type, BufferUsage usage, size_t size) {
  auto buffer = std::make_unique<GraphicBuffer>(name, type, usage, size);
  auto *ptr = buffer.get();
  mBuffers[name] = MOVE(buffer);
  return ptr;
}

GraphicBuffer *BufferManager::buffer(const String &name) {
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