#include "AssetRegistry.hpp"

#include "Core/Exception.hpp"

using namespace danmakufu;

namespace {
Box<AssetRegistry> sInstance;
}

void AssetRegistry::initialize() {
  if (sInstance) {
    DNH_LOG_WARNING("AssetRegistry::initialize() called more than once - ignoring.");
    return;
  }

  sInstance = Box<AssetRegistry>(new AssetRegistry());
  AssetRegistry &reg = *sInstance;

  // Construction order matters: it is also the pump order below and, since Box<T>
  // members are destroyed in reverse declaration order, the teardown order - see the
  // class comment in AssetRegistry.hpp.
  reg.mTextures = Box<TextureManager>(new TextureManager(reg.mExecutor));
  reg.mShaders = Box<ShaderManager>(new ShaderManager(reg.mExecutor));
  reg.mMeshes = Box<MeshManager>(new MeshManager(reg.mExecutor));
  reg.mAudio = Box<AudioManager>(new AudioManager(reg.mExecutor));

  reg.mPumpOrder = {reg.mTextures.get(), reg.mShaders.get(), reg.mMeshes.get(), reg.mAudio.get()};

  // Needs Graphics::instance().renderSize() and registers with Graphics
  // (defaultBackBufferRenderTarget/secondaryRenderTarget) - deliberately not part of
  // TextureManager's own constructor, which only builds TARGET_TRANSITION (a synthetic
  // 0x0-then-resized target that doesn't depend on Graphics being fully set up yet).
  reg.mTextures->initializeBackBuffers();
}

void AssetRegistry::shutdown() {
  if (!sInstance) return;

  sInstance->clearAll();

  for (const IAssetManager *mgr : sInstance->mPumpOrder) {
    if (const usize count = mgr->cachedCount(); count != 0) {
      // Not fatal: clearAll() already dropped every manager-owned name->asset lookup, so
      // this only means something OUTSIDE the managers (a script's DxScriptResourceCache,
      // a render object, ...) still holds an Rc<T> across shutdown - a lifetime bug
      // elsewhere, not something shutdown() can or should force-fix by invalidating a
      // handle a live object still depends on.
      DNH_LOG_ERROR(
        "AssetRegistry::shutdown(): [{}] still has {} live asset(s) - something outside the asset "
        "managers is still holding a reference past shutdown().",
        mgr->typeName(),
        count
      );
    }
  }

  sInstance.reset(); // destroys mAudio, mMeshes, mShaders, mTextures, in that order
}

AssetRegistry &AssetRegistry::instance() {
  if (!sInstance) {
    throw Exception("AssetRegistry::instance() called before initialize() (or after shutdown()).");
  }
  return *sInstance;
}

void AssetRegistry::update() {
  for (IAssetManager *mgr : mPumpOrder)
    mgr->update();
}

void AssetRegistry::clearAll() {
  for (IAssetManager *mgr : mPumpOrder)
    mgr->clear();
}
