#pragma once
#include "Core/Std.hpp"

namespace danmakufu {
enum class AssetState : uint8_t { Loading, Loaded, Ready, Error };

//****************************************************************************
// Asset
//	Base for every cacheable engine resource (Texture, Program, Mesh, AudioSource, ...).
//	Identity type, not a value type: an Asset is always constructed inside an AssetManager
//	via std::make_shared and is looked up elsewhere by name through a weak-pointer cache
//	(AssetManager<T>::mCache). Copying makes no sense (two objects can't share one cache
//	slot) and moving is actively dangerous - it would leave the cache's weak_ptr pointing
//	at a husk while the "real" object (now holding the moved-from state) lives somewhere
//	else under a name nothing can look up. So: no copy, no move, ever. If a concrete asset
//	type needs a distinct destination for its payload (e.g. handing a render target to a
//	non-asset owner), copy out the specific fields you need instead of moving the Asset.
//****************************************************************************
class Asset {
public:
  explicit Asset(String name) : mName{MOVE(name)} {}

  Asset(const Asset &other) = delete;
  Asset &operator=(const Asset &other) = delete;
  Asset(Asset &&other) = delete;
  Asset &operator=(Asset &&other) = delete;

  virtual ~Asset() = default;

  const String &name() const { return mName; }

  AssetState state() const { return mState.load(std::memory_order::acquire); }

  void state(const AssetState state) { mState.store(state, std::memory_order::release); }

  bool isFinished() const { return state() >= AssetState::Ready; }

private:
  String mName;
  std::atomic<AssetState> mState{AssetState::Loading};

protected:
  template <typename T> T readyOrElse(T value, T fallback) const {
    return state() == AssetState::Ready ? value : fallback;
  }
};
} // namespace danmakufu
