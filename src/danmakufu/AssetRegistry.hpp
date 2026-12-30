#pragma once

#include "danmakufu/audio/Audio.hpp"
#include "danmakufu/graphics/Mesh.hpp"
#include "danmakufu/graphics/Shader.hpp"
#include "danmakufu/graphics/Texture.hpp"

namespace danmakufu {
//****************************************************************************
// AssetRegistry
//	Owns every concrete AssetManager<T> (TextureManager, ShaderManager, MeshManager,
//	AudioManager) plus the single tf::Executor they share, and is itself owned by Graphics
//	(Graphics::assets()), which makes it in initialize() and tears it down in its destructor, so construction order,
//	per-frame pump order, and teardown order are all in exactly one place instead of
//	four independent function-local-static singletons with unspecified relative lifetime.
//
//	Construction order (Texture -> Shader -> Mesh -> Audio) is also pump order; Box<T>
//	members are destroyed in reverse declaration order, so Texture (which Mesh::Loader's
//	material resolution calls back into at load time) outlives Mesh. Texture must also be
//	constructed after the GL context exists (initialize() must run on the context thread)
//	rather than at the point each manager first happens to get used - the old
//	TextureManager()/instance() ordering bug this replaces (see TextureManager's ctor).
//****************************************************************************
class AssetRegistry final {
  friend class Graphics;

  tf::Executor mExecutor;

  Box<TextureManager> mTextures;
  Box<ShaderManager> mShaders;
  Box<MeshManager> mMeshes;
  Box<AudioManager> mAudio;

  Array<IAssetManager *, 4> mPumpOrder{};

  AssetRegistry() = default;

public:
  AssetRegistry(const AssetRegistry &) = delete;
  AssetRegistry &operator=(const AssetRegistry &) = delete;

  // Constructs every manager (Texture first) and builds Texture's primary/secondary/reserved
  // render targets. Graphics::initialize() calls it on the GL-context thread, once the GL state is
  // up and the render size TextureManager::initializeBackBuffers() reads is known, and after
  // Graphics::assets() already returns this object (a manager's constructor may look itself up).
  void initialize();

  // Drops every manager's cache. ~Graphics() calls it before the window (and with it
  // the GL context) is destroyed - ~Texture/~Program delete GL objects, which needs a live
  // context (gl::Handle silently skips deletion once none is current) - and then destroys this
  // object, which destroys the managers in reverse construction order.
  //
  // This only guarantees the managers themselves release what THEY own strongly (e.g.
  // ShaderManager::mBuiltins). Assets a consumer elsewhere still holds an Rc<T> to are not
  // affected by this call and must be released by that consumer first - shutdown() does
  // not, and cannot, reach into unrelated owners. cachedCount() across all four managers
  // is checked at the end of this call (debug builds log an error, not a crash) as a
  // trip-wire for that.
  void shutdown();

  // Drains every manager's completed background loads and prunes expired cache entries.
  // Call exactly once per frame, main thread only (see Application::loop()).
  void update();

  void clearAll();

  TextureManager &textures() const { return *mTextures; }

  ShaderManager &shaders() const { return *mShaders; }

  MeshManager &meshes() const { return *mMeshes; }

  AudioManager &audio() const { return *mAudio; }
};
} // namespace danmakufu
