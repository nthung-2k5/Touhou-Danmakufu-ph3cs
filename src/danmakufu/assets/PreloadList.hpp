#pragma once

#include "danmakufu/assets/Asset.hpp"

namespace danmakufu {
// How a preload a script asked for stands (the values cross to the scripts: AssetLoad.cs, assetload.lua)
enum class PreloadState : int32_t {
  None = 0, // never asked for, or let go of since
  Loading = 1,
  Ready = 2,
  Failed = 3, // no such file, or it could not be decoded
};

//****************************************************************************
// PreloadList<T>
//	The background loads scripts asked for, by the path they gave. It keeps an asset alive from the request until it is let go
//	of (the managers' caches only hold weak references), and remembers the loads that failed so that the script can be told.
//	Main thread only; the asset's own state is what the worker thread changes.
//****************************************************************************
template <class T>
  requires std::derived_from<T, Asset>
class PreloadList {
  HashMap<String, Rc<T>> mLoads; // null: there was nothing to load

public:
  // Whether asking for `path` again would change nothing: it is loaded or on its way. (A failed load may be tried again.)
  [[nodiscard]] bool has(const String &path) const {
    const PreloadState now = state(path);
    return now == PreloadState::Loading || now == PreloadState::Ready;
  }

  // `asset` is what the manager gave for `path`: null if the file does not exist. False if the load has failed already.
  bool add(const String &path, Rc<T> asset) {
    mLoads.insert_or_assign(path, MOVE(asset));
    return state(path) != PreloadState::Failed;
  }

  [[nodiscard]] PreloadState state(const String &path) const {
    const auto it = mLoads.find(path);
    return it == mLoads.end() ? PreloadState::None : stateOf(it->second);
  }

  [[nodiscard]] int32_t pending() const {
    return static_cast<int32_t>(ranges::count_if(mLoads, [](const auto &load) { return stateOf(load.second) == PreloadState::Loading; }));
  }

  // One still on its way is loaded to its end and then freed
  void remove(const String &path) { mLoads.erase(path); }

  void clear() { mLoads.clear(); }

private:
  static PreloadState stateOf(const Rc<T> &asset) {
    if (!asset || asset->state() == AssetState::Error) return PreloadState::Failed;
    return asset->state() == AssetState::Ready ? PreloadState::Ready : PreloadState::Loading;
  }
};
} // namespace danmakufu
