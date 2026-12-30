#pragma once

#include "danmakufu/debug_ui/AssetInfoPanel.hpp"
#include "danmakufu/graphics/GL.hpp"
#include "danmakufu/graphics/Graphics.hpp"
#include "danmakufu/graphics/ShaderTranslator.hpp"
#include "danmakufu/graphics/Texture.hpp"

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

  // GL program name, for glUseProgram (a material's is its root's).
  [[nodiscard]] GLuint handle() const { return mRoot ? mRoot->mProgram.get() : mProgram.get(); }

  // ---- materials (Godot's ShaderMaterial) ----
  // A material is a Program of its own that draws with the GL program of `base` (or of base's root, if base is a material itself)
  // but keeps its own values: everything that takes a Program takes a material, and objects with different materials are drawn in
  // different batches. It is not an asset of the shader cache; `base` must be Ready. A material made from a material starts with a
  // copy of its values (Godot's duplicate()).
  static Rc<Program> material(const Rc<Program> &base);
  // The program a material draws with (itself for one that is not a material)
  [[nodiscard]] const Program &root() const { return mRoot ? *mRoot : *this; }
  [[nodiscard]] bool isMaterial() const { return mRoot != nullptr; }

  // The draw state a file in the shader language sets with render_mode in place of the object's own (nothing for plain GLSL)
  [[nodiscard]] const ShaderRenderOverrides &renderOverrides() const { return root().mOverrides; }

  // Stable per-instance identity (e.g. for sorting draws by program).
  u64 id() const { return mId; }

  // ---- values a script gives a user-authored shader (the old ObjShader_SetFloat / SetFloatArray / SetTexture) ----
  // They belong to the program, so every object drawn with it sees them. A name the shader does not declare is ignored. Declare them
  // in the GLSL source as plain `uniform float name;` / `uniform vec2 name;` ... / `uniform sampler2D name;`; a texture goes to a
  // texture unit from 1 up (unit 0 is the object's own texture).
  //
  // Every uniform of the shader gets, in this order: this program's value, its root's (for a material: the values given to the shader
  // file itself act as the materials' defaults), or the value the GLSL source initialises it with (zero if none). So a material never
  // sees another's values. Numbers fill the uniform by its declared type: floats, ints, bools (non-zero), vectors, mat3/mat4 (column by
  // column) and arrays of them; fewer numbers than it holds set only its first elements.
  void setFloats(const String &name, Span<const float> values);
  void setTexture(const String &name, Rc<Texture> texture);
  // Back to the default above
  void resetValue(const String &name);
  // The numbers the uniform `name` would get now (nothing for a sampler or a name the shader does not declare)
  [[nodiscard]] Vec<float> currentFloats(const String &name) const;

  // Sends the values to the program: call it with the program in use, before the draw. `screen` is what the screen-texture
  // samplers get (see readsScreen).
  void applyUniforms(const Texture *screen = nullptr);

  // True if the shader samples the screen: a sampler with hint_screen_texture or SCREEN_TEXTURE in the shader language, or a GLSL
  // `uniform sampler2D g_ScreenTexture;` it uses
  [[nodiscard]] bool readsScreen() const { return root().mReadsScreen; }

private:
  friend class Loader;

  struct UniformValue {
    Vec<float> floats; // empty for a texture
    Rc<Texture> texture;
  };

  // A uniform of the shader's own (not one of the engine's blocks, nor a g_ name), as the linked program reports it
  struct Parameter {
    String name;     // without "[0]" for an array
    GLint location;  // of element 0
    GLenum type;     // GL_FLOAT_VEC3, GL_SAMPLER_2D, ...
    GLint arraySize; // 1 if not an array
    u32 components;  // numbers per element (16 for a mat4); 0 for a sampler
    GLint unit;      // texture unit of a sampler (1 up); -1 otherwise
    bool screen;     // a sampler that gets the screen texture
    Vec<float> defaults;
  };

  const UniformValue *valueOf(const String &name) const;
  void reflect();

  gl::Program mProgram;
  ShaderRenderOverrides mOverrides;
  Vec<String> mScreenSamplers; // the samplers with hint_screen_texture
  bool mReadsScreen{false};
  Rc<Program> mRoot; // set for a material
  u64 mId{nextId()};
  HashMap<String, UniformValue> mUniforms;
  Vec<Parameter> mParameters; // the root's, read once it is linked
  u64 mVersion{0};            // bumped when a value changes
  // What the GL program holds now: the program (root or material) whose values were sent last, and the versions they had
  u64 mAppliedId{0}; // (an id, not a pointer: a new material can reuse a freed one's address)
  u64 mAppliedVersion{0}, mAppliedRootVersion{0};

  static u64 nextId();
};

class Program::Loader final : public AssetLoader<Program> {
  Rc<Stream> mStream;

  // Populated by loadInBackground() (pure CPU: read the source text). Compiling/linking is GL work
  // and so happens in finalizeOnMainThread() on the context thread.
  String mSource;
  ShaderRenderOverrides mOverrides; // of a file in the shader language
  Vec<String> mScreenSamplers;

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
  HashMap<String, Rc<Program>> mBuiltins;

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
