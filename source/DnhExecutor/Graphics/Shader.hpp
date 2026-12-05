#pragma once

#include "Assets/AssetInfoPanel.hpp"
#include "GL.hpp"
#include "Graphics.hpp"
#include "Texture.hpp"

namespace danmakufu {
class AssetRegistry;

//****************************************************************************
// Program
//	A linked GL vertex+fragment program, compiled at runtime from ONE GLSL 4.60 core source
//	file. The engine compiles that file twice - prepending
//	    #version 460 core
//	    #define VERTEX_SHADER      (resp. FRAGMENT_SHADER)
//	- so stage-specific code is wrapped in #ifdef VERTEX_SHADER / #ifdef FRAGMENT_SHADER.
//	Do not write a #version line yourself. The binding contract (uniform block bindings, texture
//	unit, vertex input locations) every Program, built-in or user-authored, must follow is
//	documented at the top of Graphics/shaders/sprite2d.glsl.
//****************************************************************************
class Program final : public Asset {
public:
  class Loader;
  using Asset::name;

  explicit Program(const String &name) : Asset{name} {}

  ~Program() override = default;

  // GL program name, for glUseProgram.
  [[nodiscard]] GLuint handle() const { return mProgram.get(); }

  // Stable per-instance identity (e.g. for sorting draws by program).
  u64 id() const { return mId; }

  // ---- values a script gives a user-authored shader (the old ObjShader_SetFloat / SetFloatArray / SetTexture) ----
  // They belong to the program, so every object drawn with it sees them. A name the shader does not declare is ignored. Declare them
  // in the GLSL source as plain `uniform float name;` / `uniform vec2 name;` ... / `uniform sampler2D name;`; a texture goes to a
  // texture unit from 1 up (unit 0 is the object's own texture).
  void setFloats(const String &name, Span<const float> values);
  void setTexture(const String &name, Rc<Texture> texture);

  // Sends the values to the program: call it with the program in use, before the draw.
  void applyUniforms();

private:
  friend class Loader;

  struct UniformValue {
    Vec<float> floats; // empty for a texture
    Rc<Texture> texture;
  };

  gl::Program mProgram;
  u64 mId{nextId()};
  Dictionary<UniformValue> mUniforms;
  Dictionary<GLint> mLocations; // glGetUniformLocation results (-1: not in the program)

  static u64 nextId();
};

class Program::Loader final : public AssetLoader<Program> {
  Rc<Stream> mStream;

  // Populated by loadInBackground() (pure CPU: read the source text). Compiling/linking is GL work
  // and so happens in finalizeOnMainThread() on the context thread.
  String mSource;

protected:
  bool loadInBackground() override;
  bool finalizeOnMainThread() override;
  void fallback() override;

public:
  static constexpr bool kBackgroundSafe = true;

  Loader(const Rc<Program> &asset, const Rc<Stream> &stream) : AssetLoader{asset}, mStream{stream} {}
};

//****************************************************************************
// ShaderManager
//****************************************************************************
class ShaderManager final : public AssetManager<Program> {
  friend class AssetRegistry;

  explicit ShaderManager(tf::Executor &executor);

  Rc<AssetInfoPanel<Program>> mInfoPanel;
  Dictionary<Rc<Program>> mBuiltins;

  Vec<AssetColumn<Program>> infoColumns();

public:
  // Public so Box<ShaderManager> (AssetRegistry.hpp) can destroy it via the default
  // deleter - see TextureManager's identical comment. The constructor stays private.
  ~ShaderManager() override = default;

  static ShaderManager &instance();

  Rc<Program> program(const String &name) const { return find(name); }

  Rc<Program> createFromFile(const String &path);
  Rc<Program> createFromText(const String &name, const String &source);

  // Built-in shaders (Graphics/shaders/*.glsl, embedded via the generated Builtin.hpp),
  // compiled once synchronously in the constructor and held as strong references so the
  // weak-pointer asset cache never evicts them. Names match the .glsl file's basename
  // (e.g. "sprite2d", "instanced3d", "display").
  Rc<Program> builtin(const String &name) const;

  // The built-in shaders objects draw with when given none of their own: asked for by every draw call, so these are neither
  // looked up by name nor copied
  const Rc<Program> &sprite2d() const { return mSprite2d; }
  const Rc<Program> &sprite3d() const { return mSprite3d; }
  const Rc<Program> &instanced2d() const { return mInstanced2d; }
  const Rc<Program> &instanced3d() const { return mInstanced3d; }

private:
  Rc<Program> mSprite2d, mSprite3d, mInstanced2d, mInstanced3d;

public:

  Rc<AssetInfoPanel<Program>> infoPanel() const { return mInfoPanel; }
};
} // namespace danmakufu
