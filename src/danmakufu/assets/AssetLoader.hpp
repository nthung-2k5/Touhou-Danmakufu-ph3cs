#pragma once

#include <concepts>
#include "danmakufu/assets/Asset.hpp"

namespace danmakufu {
//****************************************************************************
// AssetLoader<T>
//	Two-phase loader contract for a single asset instance. load() runs
//	loadInBackground() (currently the calling thread; a background taskflow
//	worker once kBackgroundSafe lets AssetManager<T>::getOrCreateAsync route
//	through it), finalize() runs finalizeOnMainThread() on the main thread.
//****************************************************************************
template <class T>
  requires std::derived_from<T, Asset>
class AssetLoader {
  Rc<T> mAsset;

protected:
  T &asset() const { return *mAsset; }

  // Stage 1: Heavy lifting. Safe to run off the main thread only if the concrete loader
  // sets kBackgroundSafe = true (see below) - do not touch GPU/device APIs here unless
  // that contract is met. Returns true on success, false on error.
  virtual bool loadInBackground() = 0;

  // Stage 2: Engine API calls (GPU uploads, device-owning calls). Always runs on the main
  // thread. Returns true on success, false on error.
  virtual bool finalizeOnMainThread() = 0;

  // Main thread: whether finalizeOnMainThread() can run without waiting for another load (a model's textures). Until then a background
  // load is left in the queue; one that is needed at once is finalized all the same, and waits. May be called many times.
  virtual bool canFinalizeOnMainThread() { return true; }

  // One piece of the main-thread work, for a loader with a lot of it (a large picture); true while there is more. Runs before
  // finalizeOnMainThread(), over several frames for a background load, so that no single frame does it all.
  virtual bool finalizeStepOnMainThread() { return false; }

  virtual void fallback() = 0;

public:
  // Concrete loaders that do all their work through APIs documented safe to call from any
  // thread (e.g. pure CPU image decode, shader source reads) may override this to true so
  // AssetManager<T>::getOrCreateAsync can dispatch loadInBackground() to a worker thread.
  // Left false is always correct; true is an opt-in the loader author must justify.
  static constexpr bool kBackgroundSafe = false;

  Rc<T> asAsset() const { return mAsset; }

  virtual ~AssetLoader() = default;

  explicit AssetLoader(Rc<T> asset) : mAsset{MOVE(asset)} {}

  const String &name() const { return mAsset->name(); }

  bool load() {
    if (mAsset->state() != AssetState::Loading) {
      return false;
    }

    if (!loadInBackground()) {
      mAsset->state(AssetState::Error);
      fallback();
      return false;
    }

    mAsset->state(AssetState::Loaded);
    return true;
  }

  bool canFinalize() { return mAsset->state() != AssetState::Loaded || canFinalizeOnMainThread(); }

  // Does a piece of what finalize() has to do; true while there is more, which finalize() does if it is called now
  bool finalizeStep() { return mAsset->state() == AssetState::Loaded && finalizeStepOnMainThread(); }

  bool finalize() {
    if (mAsset->state() != AssetState::Loaded) {
      return false;
    }

    while (finalizeStepOnMainThread()) {}

    if (!finalizeOnMainThread()) {
      mAsset->state(AssetState::Error);
      fallback();
      return false;
    }

    mAsset->state(AssetState::Ready);
    return true;
  }
};
} // namespace danmakufu
