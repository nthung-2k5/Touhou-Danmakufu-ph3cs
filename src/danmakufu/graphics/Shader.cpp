#include "danmakufu/graphics/Shader.hpp"

#include <atomic>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <format>

#include "danmakufu/core/Log.hpp"

#include "danmakufu/AssetRegistry.hpp"
#include "danmakufu/graphics/Graphics.hpp"
#include "danmakufu/graphics/shaders/Builtin.hpp"

#include "danmakufu/core/Exception.hpp"
#include "danmakufu/core/Memory.hpp"
#include "danmakufu/Engine.hpp"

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
  log.resize(std::strlen(log.c_str())); // (the length GL reports counts the terminating NUL)

  DNH_LOG_ERROR("Shader [{}]: {} stage failed to compile:\n{}", programName, vertex ? "vertex" : "fragment", log);
  return None;
}
} // namespace

Rc<Program> Program::material(const Rc<Program> &base) {
  auto result = std::make_shared<Program>(base->name());
  result->mRoot = base->mRoot ? base->mRoot : base;
  if (base->mRoot) result->mUniforms = base->mUniforms; // a copy of a material starts with its values
  result->state(AssetState::Ready);
  return result;
}

void Program::setFloats(const String &name, const Span<const float> values) {
  UniformValue &value = mUniforms[name];
  value.floats.assign(values.begin(), values.end());
  value.texture = nullptr;
  ++mVersion;
}

void Program::setTexture(const String &name, Rc<Texture> texture) {
  UniformValue &value = mUniforms[name];
  value.floats.clear();
  value.texture = MOVE(texture);
  ++mVersion;
}

void Program::resetValue(const String &name) {
  if (mUniforms.erase(name) > 0) ++mVersion;
}

const Program::UniformValue *Program::valueOf(const String &name) const {
  if (const auto found = mUniforms.find(name); found != mUniforms.end()) return &found->second;
  if (mRoot) {
    if (const auto found = mRoot->mUniforms.find(name); found != mRoot->mUniforms.end()) return &found->second;
  }
  return nullptr;
}

namespace {
// Numbers per element of a uniform type the scripts can set (0: a sampler; nothing: a type they cannot)
Option<u32> componentsOf(const GLenum type) {
  switch (type) {
  case GL_FLOAT: case GL_INT: case GL_UNSIGNED_INT: case GL_BOOL: return 1U;
  case GL_FLOAT_VEC2: case GL_INT_VEC2: case GL_UNSIGNED_INT_VEC2: case GL_BOOL_VEC2: return 2U;
  case GL_FLOAT_VEC3: case GL_INT_VEC3: case GL_UNSIGNED_INT_VEC3: case GL_BOOL_VEC3: return 3U;
  case GL_FLOAT_VEC4: case GL_INT_VEC4: case GL_UNSIGNED_INT_VEC4: case GL_BOOL_VEC4: case GL_FLOAT_MAT2: return 4U;
  case GL_FLOAT_MAT3: return 9U;
  case GL_FLOAT_MAT4: return 16U;
  case GL_SAMPLER_2D: return 0U;
  default: return None;
  }
}

enum class Scalar : u8 { Float, Int, Uint };

Scalar scalarOf(const GLenum type) {
  switch (type) {
  case GL_INT: case GL_INT_VEC2: case GL_INT_VEC3: case GL_INT_VEC4:
  case GL_BOOL: case GL_BOOL_VEC2: case GL_BOOL_VEC3: case GL_BOOL_VEC4: return Scalar::Int;
  case GL_UNSIGNED_INT: case GL_UNSIGNED_INT_VEC2: case GL_UNSIGNED_INT_VEC3: case GL_UNSIGNED_INT_VEC4: return Scalar::Uint;
  default: return Scalar::Float;
  }
}

bool isBool(const GLenum type) {
  return type == GL_BOOL || type == GL_BOOL_VEC2 || type == GL_BOOL_VEC3 || type == GL_BOOL_VEC4;
}

// Sends `count` elements of `data` (components each) to the uniform at `location`, converted to its type
void upload(const GLuint program, const GLint location, const GLenum type, const GLsizei count, const float *data, const u32 components) {
  switch (type) {
  case GL_FLOAT: glProgramUniform1fv(program, location, count, data); return;
  case GL_FLOAT_VEC2: glProgramUniform2fv(program, location, count, data); return;
  case GL_FLOAT_VEC3: glProgramUniform3fv(program, location, count, data); return;
  case GL_FLOAT_VEC4: glProgramUniform4fv(program, location, count, data); return;
  case GL_FLOAT_MAT2: glProgramUniformMatrix2fv(program, location, count, GL_FALSE, data); return;
  case GL_FLOAT_MAT3: glProgramUniformMatrix3fv(program, location, count, GL_FALSE, data); return;
  case GL_FLOAT_MAT4: glProgramUniformMatrix4fv(program, location, count, GL_FALSE, data); return;
  default: break;
  }

  const size_t total = static_cast<size_t>(count) * components;
  if (scalarOf(type) == Scalar::Uint) {
    Vec<GLuint> values(total);
    for (size_t i = 0; i < total; ++i) values[i] = static_cast<GLuint>(std::max(0.f, std::round(data[i])));
    switch (components) {
    case 1: glProgramUniform1uiv(program, location, count, values.data()); break;
    case 2: glProgramUniform2uiv(program, location, count, values.data()); break;
    case 3: glProgramUniform3uiv(program, location, count, values.data()); break;
    default: glProgramUniform4uiv(program, location, count, values.data()); break;
    }
    return;
  }

  const bool boolean = isBool(type);
  Vec<GLint> values(total);
  for (size_t i = 0; i < total; ++i) {
    values[i] = boolean ? (data[i] != 0.f ? 1 : 0) : static_cast<GLint>(std::round(data[i]));
  }
  switch (components) {
  case 1: glProgramUniform1iv(program, location, count, values.data()); break;
  case 2: glProgramUniform2iv(program, location, count, values.data()); break;
  case 3: glProgramUniform3iv(program, location, count, values.data()); break;
  default: glProgramUniform4iv(program, location, count, values.data()); break;
  }
}
} // namespace

void Program::reflect() {
  mParameters.clear();
  mAppliedId = 0;
  mReadsScreen = false;
  const GLuint program = mProgram.get();

  GLint count = 0;
  glGetProgramInterfaceiv(program, GL_UNIFORM, GL_ACTIVE_RESOURCES, &count);

  GLint nextUnit = 1;
  for (GLint i = 0; i < count; ++i) {
    constexpr GLenum properties[] = {GL_NAME_LENGTH, GL_TYPE, GL_LOCATION, GL_BLOCK_INDEX, GL_ARRAY_SIZE};
    GLint values[std::size(properties)]{};
    glGetProgramResourceiv(
      program, GL_UNIFORM, static_cast<GLuint>(i), static_cast<GLsizei>(std::size(properties)), properties,
      static_cast<GLsizei>(std::size(values)), nullptr, values
    );
    const auto [nameLength, type, location, blockIndex, arraySize] = std::to_array(values);
    if (blockIndex != -1 || location < 0) continue; // a member of the engine's uniform blocks

    const Option<u32> components = componentsOf(static_cast<GLenum>(type));
    if (!components) continue;

    String name(static_cast<size_t>(std::max(nameLength, 1)), '\0');
    glGetProgramResourceName(program, GL_UNIFORM, static_cast<GLuint>(i), nameLength, nullptr, name.data());
    name.resize(std::strlen(name.c_str()));
    if (name.ends_with("[0]")) name.resize(name.size() - 3);
    const bool screen = name == "g_ScreenTexture" || std::ranges::contains(mScreenSamplers, name);
    if (!screen && (name.starts_with("g_") || name.starts_with("gl_"))) continue; // the engine's own

    Parameter parameter{
      .name = name,
      .location = location,
      .type = static_cast<GLenum>(type),
      .arraySize = std::max(arraySize, 1),
      .components = *components,
      .unit = -1,
      .screen = screen && *components == 0,
    };

    if (parameter.components == 0) {
      if (parameter.arraySize != 1) continue; // (arrays of samplers: not settable)
      GLint binding = 0;
      glGetUniformiv(program, location, &binding);
      parameter.defaults = {static_cast<float>(binding)};
      parameter.unit = nextUnit++;
      mReadsScreen = mReadsScreen || parameter.screen;
      mParameters.push_back(MOVE(parameter));
      continue;
    }

    // What the source initialises each element to, before any script value reaches the program
    parameter.defaults.resize(static_cast<size_t>(parameter.arraySize) * parameter.components);
    for (GLint element = 0; element < parameter.arraySize; ++element) {
      const GLint elementLocation =
        parameter.arraySize == 1 ? location
                                 : glGetUniformLocation(program, std::format("{}[{}]", name, element).c_str());
      if (elementLocation < 0) continue;
      float *out = parameter.defaults.data() + static_cast<size_t>(element) * parameter.components;
      switch (scalarOf(parameter.type)) {
      case Scalar::Float: {
        GLfloat buffer[16]{};
        glGetUniformfv(program, elementLocation, buffer);
        std::copy_n(buffer, parameter.components, out);
        break;
      }
      case Scalar::Int: {
        GLint buffer[4]{};
        glGetUniformiv(program, elementLocation, buffer);
        for (u32 c = 0; c < parameter.components; ++c) out[c] = static_cast<float>(buffer[c]);
        break;
      }
      case Scalar::Uint: {
        GLuint buffer[4]{};
        glGetUniformuiv(program, elementLocation, buffer);
        for (u32 c = 0; c < parameter.components; ++c) out[c] = static_cast<float>(buffer[c]);
        break;
      }
      }
    }
    mParameters.push_back(MOVE(parameter));
  }
}

Vec<float> Program::currentFloats(const String &name) const {
  for (const Parameter &parameter : root().mParameters) {
    if (parameter.name != name) continue;
    if (parameter.components == 0) return {};
    Vec<float> result = parameter.defaults;
    if (const UniformValue *value = valueOf(name); value && !value->texture) {
      std::copy_n(value->floats.begin(), std::min(value->floats.size(), result.size()), result.begin());
    }
    // As the shader sees them: an int or uint rounded, a bool 0 or 1
    const Scalar scalar = scalarOf(parameter.type);
    if (scalar != Scalar::Float) {
      const bool boolean = isBool(parameter.type);
      for (float &number : result) {
        number = boolean ? (number != 0.f ? 1.f : 0.f) : std::round(scalar == Scalar::Uint ? std::max(0.f, number) : number);
      }
    }
    return result;
  }
  return {};
}

void Program::applyUniforms(const Texture *screen) {
  Program &root = mRoot ? *mRoot : *this;
  if (root.mParameters.empty()) return;
  const GLuint program = root.mProgram.get();

  // The numbers stay in the program until another program's values replace them; the texture units are shared by every draw
  const bool current =
    root.mAppliedId == mId && root.mAppliedVersion == mVersion && root.mAppliedRootVersion == root.mVersion;

  for (const Parameter &parameter : root.mParameters) {
    const UniformValue *value = valueOf(parameter.name);

    if (parameter.screen) {
      if (screen) {
        glBindTextureUnit(static_cast<GLuint>(parameter.unit), screen->handle());
        glBindSampler(static_cast<GLuint>(parameter.unit), 0);
      }
      if (!current) glProgramUniform1i(program, parameter.location, parameter.unit);
      continue;
    }

    if (parameter.components == 0) {
      const bool hasTexture = value && value->texture && value->texture->state() == AssetState::Ready;
      if (hasTexture) {
        glBindTextureUnit(static_cast<GLuint>(parameter.unit), value->texture->handle());
        glBindSampler(static_cast<GLuint>(parameter.unit), 0);
      }
      if (!current) {
        const GLint unit = value && value->texture ? parameter.unit : static_cast<GLint>(parameter.defaults[0]);
        glProgramUniform1i(program, parameter.location, unit);
      }
      continue;
    }

    if (current) continue;
    const float *data = parameter.defaults.data();
    Vec<float> merged;
    if (value && !value->floats.empty()) {
      merged = parameter.defaults;
      std::copy_n(value->floats.begin(), std::min(value->floats.size(), merged.size()), merged.begin());
      data = merged.data();
    }
    upload(program, parameter.location, parameter.type, parameter.arraySize, data, parameter.components);
  }

  root.mAppliedId = mId;
  root.mAppliedVersion = mVersion;
  root.mAppliedRootVersion = root.mVersion;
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

  // A file in the engine's Godot-style shader language (`shader_type canvas_item;` ...) becomes GLSL here
  if (isShaderLanguage(mSource)) {
    Vec<String> errors;
    Option<TranslatedShader> translated = translateShader(mSource, errors);
    if (!translated) {
      for (const String &error : errors) DNH_LOG_ERROR("Shader [{}]: {}", name(), error);
      return false;
    }
    mSource = MOVE(translated->glsl);
    mOverrides = translated->overrides;
    mScreenSamplers = MOVE(translated->screenSamplers);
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
    log.resize(std::strlen(log.c_str()));

    DNH_LOG_ERROR("Shader [{}]: failed to link:\n{}", name(), log);
    return false;
  }

  glObjectLabel(GL_PROGRAM, program.get(), static_cast<GLsizei>(name().size()), name().c_str());

  asset().mProgram = MOVE(program);
  asset().mOverrides = mOverrides;
  asset().mScreenSamplers = mScreenSamplers;
  asset().reflect();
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
  // comment in graphics/Texture.cpp::infoColumns() for why.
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
