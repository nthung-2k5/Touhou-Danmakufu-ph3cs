#include "Shader.hpp"

#include "Core/Log.hpp"

#include "Assets/AssetRegistry.hpp"
#include "Graphics.hpp"
#include "shaders/Builtin.hpp"

#include "Core/Exception.hpp"
#include "Core/Memory.hpp"
#include "Engine.hpp"

using namespace danmakufu;

//*******************************************************************
// Program
//*******************************************************************
namespace {
// Compiles one stage of `source`. The engine owns the #version line and the stage define, so a
// user-supplied "#version" is dropped (with a warning) rather than producing a confusing
// "must be first token" error. "#line 1" keeps reported line numbers equal to the file's.
Option<gl::Shader> compileStage(const GLenum type, const String &programName, const String &source) {
  const bool vertex = type == GL_VERTEX_SHADER;

  // Only a #version directive at the start of a line counts (the text may legitimately appear in
  // comments, e.g. this contract's own documentation).
  String body = source;
  for (size_t lineStart = 0; lineStart < body.size();) {
    size_t first = lineStart;
    while (first < body.size() && (body[first] == ' ' || body[first] == '\t')) ++first;
    const size_t lineEnd = std::min(body.find('\n', lineStart), body.size());

    if (body.compare(first, 8, "#version") == 0) {
      DNH_LOG_WARNING("Shader [{}]: ignoring '#version' line - the engine always compiles as GLSL 4.60 core", programName);
      body.replace(first, lineEnd - first, "//");
      break;
    }
    lineStart = lineEnd + 1;
  }

  const String header = std::format(
    "#version 460 core\n#define {} 1\n#line 1\n", vertex ? "VERTEX_SHADER" : "FRAGMENT_SHADER"
  );
  const Array<const GLchar *, 2> parts{header.c_str(), body.c_str()};

  gl::Shader shader{glCreateShader(type)};
  glShaderSource(shader.get(), static_cast<GLsizei>(parts.size()), parts.data(), nullptr);
  glCompileShader(shader.get());

  GLint ok = GL_FALSE;
  glGetShaderiv(shader.get(), GL_COMPILE_STATUS, &ok);
  if (ok == GL_TRUE) return shader;

  GLint logLength = 0;
  glGetShaderiv(shader.get(), GL_INFO_LOG_LENGTH, &logLength);
  String log(static_cast<size_t>(std::max(logLength, 1)), '\0');
  glGetShaderInfoLog(shader.get(), logLength, nullptr, log.data());

  DNH_LOG_ERROR("Shader [{}]: {} stage failed to compile:\n{}", programName, vertex ? "vertex" : "fragment", log);
  return None;
}
} // namespace

void Program::setFloats(const String &name, const Span<const float> values) {
  UniformValue &value = mUniforms[name];
  value.floats.assign(values.begin(), values.end());
  value.texture = nullptr;
}

void Program::setTexture(const String &name, Rc<Texture> texture) {
  UniformValue &value = mUniforms[name];
  value.floats.clear();
  value.texture = MOVE(texture);
}

void Program::applyUniforms() {
  if (mUniforms.empty()) return;

  GLuint nextUnit = 1;
  for (const auto &[name, value] : mUniforms) {
    auto found = mLocations.find(name);
    if (found == mLocations.end()) found = mLocations.emplace(name, glGetUniformLocation(handle(), name.c_str())).first;
    const GLint location = found->second;

    if (value.texture) {
      const GLuint unit = nextUnit++;
      if (location < 0 || value.texture->state() != AssetState::Ready) continue;
      glBindTextureUnit(unit, value.texture->handle());
      glBindSampler(unit, 0);
      glProgramUniform1i(handle(), location, static_cast<GLint>(unit));
      continue;
    }

    if (location < 0) continue;
    const GLfloat *data = value.floats.data();
    switch (value.floats.size()) {
    case 1: glProgramUniform1fv(handle(), location, 1, data); break;
    case 2: glProgramUniform2fv(handle(), location, 1, data); break;
    case 3: glProgramUniform3fv(handle(), location, 1, data); break;
    case 4: glProgramUniform4fv(handle(), location, 1, data); break;
    case 9: glProgramUniformMatrix3fv(handle(), location, 1, GL_FALSE, data); break;
    case 16: glProgramUniformMatrix4fv(handle(), location, 1, GL_FALSE, data); break;
    default: break; // (a size no uniform type has: ignored)
    }
  }
}

u64 Program::nextId() {
  static std::atomic<u64> counter{1};
  return counter.fetch_add(1, std::memory_order::relaxed);
}

bool Program::Loader::loadInBackground() {
  mSource.assign(mStream->length(), '\0');
  mStream->read(memory::asWritableBytes(mSource));

  if (mSource.empty()) {
    DNH_LOG_ERROR("Program: shader source is empty [{}]", name());
    return false;
  }

  return true;
}

bool Program::Loader::finalizeOnMainThread() {
  auto vertex = compileStage(GL_VERTEX_SHADER, name(), mSource);
  if (!vertex) return false;

  auto fragment = compileStage(GL_FRAGMENT_SHADER, name(), mSource);
  if (!fragment) return false;

  gl::Program program{glCreateProgram()};
  glAttachShader(program.get(), vertex->get());
  glAttachShader(program.get(), fragment->get());
  glLinkProgram(program.get());
  glDetachShader(program.get(), vertex->get());
  glDetachShader(program.get(), fragment->get());

  GLint ok = GL_FALSE;
  glGetProgramiv(program.get(), GL_LINK_STATUS, &ok);
  if (ok != GL_TRUE) {
    GLint logLength = 0;
    glGetProgramiv(program.get(), GL_INFO_LOG_LENGTH, &logLength);
    String log(static_cast<size_t>(std::max(logLength, 1)), '\0');
    glGetProgramInfoLog(program.get(), logLength, nullptr, log.data());

    DNH_LOG_ERROR("Shader [{}]: failed to link:\n{}", name(), log);
    return false;
  }

  glObjectLabel(GL_PROGRAM, program.get(), static_cast<GLsizei>(name().size()), name().c_str());

  asset().mProgram = MOVE(program);
  mSource.clear();
  return true;
}

void Program::Loader::fallback() { DNH_LOG_ERROR("Failed to load shader [{}]", name()); }

//*******************************************************************
// ShaderManager
//*******************************************************************
ShaderManager::ShaderManager(tf::Executor &executor) : AssetManager{"Shader", executor} {
  static constexpr Array<Pair<Str, Str>, 8> BUILTINS{{
    {"sprite2d", BuiltinShaders::sprite2d},
    {"sprite3d", BuiltinShaders::sprite3d},
    {"unlit3d", BuiltinShaders::unlit3d},
    {"instanced2d", BuiltinShaders::instanced2d},
    {"instanced3d", BuiltinShaders::instanced3d},
    {"hitbox", BuiltinShaders::hitbox},
    {"composite", BuiltinShaders::composite},
    {"display", BuiltinShaders::display},
  }};

  for (const auto &[name, source] : BUILTINS) {
    const String nameStr{name};
    Rc<Program> program = createFromText(nameStr, String{source});

    if (!program || !program->isFinished() || program->state() != AssetState::Ready) {
      throw Exception(std::format("ShaderManager: failed to compile built-in shader [{}]", nameStr));
    }

    mBuiltins.insert_or_assign(nameStr, program);
  }
  mSprite2d = builtin("sprite2d");
  mSprite3d = builtin("sprite3d");
  mInstanced2d = builtin("instanced2d");
  mInstanced3d = builtin("instanced3d");

  mInfoPanel = std::make_shared<AssetInfoPanel<Program>>("Shader", *this, infoColumns());
}

ShaderManager &ShaderManager::instance() { return engine().graphics().assets().shaders(); }

Rc<Program> ShaderManager::createFromFile(const String &path) {
  return getOrCreateFromFile<Program::Loader>(path);
}

Rc<Program> ShaderManager::createFromText(const String &name, const String &source) {
  const auto stream = std::make_shared<MemoryStream>(memory::asBytes(source));
  return getOrCreate<Program::Loader>(name, stream);
}

Rc<Program> ShaderManager::builtin(const String &name) const {
  if (const auto itr = mBuiltins.find(name); itr != mBuiltins.end()) {
    return itr->second;
  }

  DNH_LOG_ERROR("ShaderManager: unknown built-in shader [{}]", name);
  return nullptr;
}

//****************************************************************************
// ShaderManager info panel columns
//****************************************************************************
Vec<AssetColumn<Program>> ShaderManager::infoColumns() {
  ShaderManager *self = this;

  Vec<AssetColumn<Program>> columns;
  columns.reserve(4);

  // NOTE: every field is spelled out explicitly below, even defaults - see the identical
  // comment in Graphics/Texture.cpp::infoColumns() for why.
  columns.push_back(
    {
      .header = "Address",
      .width = 0.f,
      .stretch = true,
      .defaultSort = true,
      .tooltip = false,
      .text = [](const Rc<Program> &p) { return std::format("{}", static_cast<void *>(p.get())); },
      .order = [](const Rc<Program> &a, const Rc<Program> &b) { return a.get() <=> b.get(); },
    }
  );
  columns.push_back(
    {
      .header = "Name",
      .width = 220.f,
      .stretch = true,
      .defaultSort = false,
      .tooltip = true,
      .text = [](const Rc<Program> &p) { return p->name(); },
      .order = [](const Rc<Program> &a, const Rc<Program> &b) { return a->name() <=> b->name(); },
    }
  );
  columns.push_back(
    {
      .header = "Uses",
      .width = 0.f,
      .stretch = false,
      .defaultSort = false,
      .tooltip = false,
      .text = [](const Rc<Program> &p) { return std::to_string(p.use_count() - 1); },
      .order = [](const Rc<Program> &a, const Rc<Program> &b) { return a.use_count() <=> b.use_count(); },
    }
  );
  columns.push_back(
    {
      .header = "Builtin",
      .width = 0.f,
      .stretch = false,
      .defaultSort = false,
      .tooltip = false,
      .text =
        [self](const Rc<Program> &p) { return self->mBuiltins.contains(p->name()) ? String{"yes"} : String{"no"}; },
      .order = nullptr,
    }
  );

  return columns;
}
