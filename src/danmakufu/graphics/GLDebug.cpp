#include "danmakufu/graphics/GL.hpp"

#include "danmakufu/core/Log.hpp"

using namespace danmakufu;

namespace {
const char *sourceName(const GLenum source) {
  switch (source) {
  case GL_DEBUG_SOURCE_API:
    return "API";
  case GL_DEBUG_SOURCE_WINDOW_SYSTEM:
    return "WindowSystem";
  case GL_DEBUG_SOURCE_SHADER_COMPILER:
    return "ShaderCompiler";
  case GL_DEBUG_SOURCE_THIRD_PARTY:
    return "ThirdParty";
  case GL_DEBUG_SOURCE_APPLICATION:
    return "Application";
  default:
    return "Other";
  }
}

void GLAD_API_PTR debugCallback(
  const GLenum source, const GLenum type, const GLuint id, const GLenum severity, const GLsizei length,
  const GLchar *message, const void * /*userParam*/
) {
  const std::string_view text{message, static_cast<size_t>(length)};

  switch (severity) {
  case GL_DEBUG_SEVERITY_HIGH:
    DNH_LOG_ERROR("GL [{}] id={} type=0x{:x}: {}", sourceName(source), id, type, text);
    break;
  case GL_DEBUG_SEVERITY_MEDIUM:
    DNH_LOG_WARNING("GL [{}] id={} type=0x{:x}: {}", sourceName(source), id, type, text);
    break;
  case GL_DEBUG_SEVERITY_LOW:
    DNH_LOG_INFO("GL [{}] id={} type=0x{:x}: {}", sourceName(source), id, type, text);
    break;
  default:
    DNH_LOG_DEBUG("GL [{}] id={} type=0x{:x}: {}", sourceName(source), id, type, text);
    break;
  }
}
} // namespace

void danmakufu::gl::installDebugCallback() {
  GLint flags = 0;
  glGetIntegerv(GL_CONTEXT_FLAGS, &flags);
  if ((flags & GL_CONTEXT_FLAG_DEBUG_BIT) == 0) return;

  glEnable(GL_DEBUG_OUTPUT);
  glEnable(GL_DEBUG_OUTPUT_SYNCHRONOUS); // callbacks arrive on the offending call's stack
  glDebugMessageCallback(debugCallback, nullptr);
  glDebugMessageControl(GL_DONT_CARE, GL_DONT_CARE, GL_DONT_CARE, 0, nullptr, GL_TRUE);
  // Pure notifications (buffer usage hints etc.) are chatty on NVIDIA and not actionable.
  glDebugMessageControl(GL_DONT_CARE, GL_DONT_CARE, GL_DEBUG_SEVERITY_NOTIFICATION, 0, nullptr, GL_FALSE);
  // NVIDIA's "Buffer object ... is being copied/moved from VIDEO memory to HOST memory": the driver moving a buffer
  // the engine rewrites every frame (a shot batch's vertices, a primitive a script edits each frame) to where streamed
  // data belongs, once per buffer. Medium severity, but the driver's own placement decision, not a fault.
  constexpr GLuint bufferMovedToHost = 131186;
  glDebugMessageControl(GL_DEBUG_SOURCE_API, GL_DEBUG_TYPE_PERFORMANCE, GL_DONT_CARE, 1, &bufferMovedToHost, GL_FALSE);
}
