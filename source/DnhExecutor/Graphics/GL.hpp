#pragma once

// Thin OpenGL 4.6 core helpers shared by the renderer: move-only RAII handles for GL object
// names and the KHR_debug message hook. glad's loader is initialized by BaseWindow (see
// Windowing/Window.cpp) once the context exists; every GL call in the engine runs on the
// thread that owns that context (the main thread) - loaders do their CPU work in
// loadInBackground() and all GL work in finalizeOnMainThread().

#include <glad/gl.h>

namespace danmakufu::gl {
// Singletons that (transitively) own GL objects are destroyed at static-destruction time, after
// the window - and with it the GL context - may already be gone. Deleting through a dead
// context is undefined behavior, and the driver frees everything with the context anyway, so
// deleters become no-ops once no context is current on this thread.
inline bool contextAlive() { return SDL_GL_GetCurrentContext() != nullptr; }

template <class Deleter> class Handle {
  GLuint mId{0};

public:
  Handle() = default;

  explicit Handle(const GLuint id) : mId{id} {}

  ~Handle() { reset(); }

  Handle(const Handle &) = delete;
  Handle &operator=(const Handle &) = delete;

  Handle(Handle &&other) noexcept : mId{std::exchange(other.mId, 0)} {}

  Handle &operator=(Handle &&other) noexcept {
    if (this != &other) {
      reset();
      mId = std::exchange(other.mId, 0);
    }
    return *this;
  }

  void reset(const GLuint id = 0) {
    if (mId != 0 && contextAlive()) Deleter{}(mId);
    mId = id;
  }

  GLuint release() { return std::exchange(mId, 0); }

  [[nodiscard]] GLuint get() const { return mId; }

  [[nodiscard]] explicit operator bool() const { return mId != 0; }
};

struct BufferDeleter {
  void operator()(GLuint id) const { glDeleteBuffers(1, &id); }
};

struct TextureDeleter {
  void operator()(GLuint id) const { glDeleteTextures(1, &id); }
};

struct FramebufferDeleter {
  void operator()(GLuint id) const { glDeleteFramebuffers(1, &id); }
};

struct VertexArrayDeleter {
  void operator()(GLuint id) const { glDeleteVertexArrays(1, &id); }
};

struct SamplerDeleter {
  void operator()(GLuint id) const { glDeleteSamplers(1, &id); }
};

struct ProgramDeleter {
  void operator()(GLuint id) const { glDeleteProgram(id); }
};

struct ShaderDeleter {
  void operator()(GLuint id) const { glDeleteShader(id); }
};

using Buffer = Handle<BufferDeleter>;
using Texture = Handle<TextureDeleter>;
using Framebuffer = Handle<FramebufferDeleter>;
using VertexArray = Handle<VertexArrayDeleter>;
using Sampler = Handle<SamplerDeleter>;
using Program = Handle<ProgramDeleter>;
using Shader = Handle<ShaderDeleter>;

// Installs a synchronous KHR_debug callback that forwards driver messages to the engine log.
// No-op when the context wasn't created with SDL_GL_CONTEXT_DEBUG_FLAG (Release builds).
void installDebugCallback();
} // namespace danmakufu::gl
