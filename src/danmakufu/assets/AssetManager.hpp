#pragma once

#include "danmakufu/core/Sync.hpp"
#include <concepts>
#include "danmakufu/assets/AssetLoader.hpp"
#include "danmakufu/core/Log.hpp"
#include "danmakufu/core/Path.hpp"
#include "danmakufu/file/FileManager.hpp"

#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <taskflow/taskflow.hpp>
#include "danmakufu/Engine.hpp"

namespace danmakufu {
class FileManager;

//****************************************************************************
// IAssetManager
//	Non-template hook so AssetRegistry can pump/prune/tear down every concrete asset
//	manager (TextureManager, ShaderManager, MeshManager, AudioManager, ...) uniformly,
//	without needing to know each one's asset type T.
//****************************************************************************
class IAssetManager {
public:
  virtual ~IAssetManager() = default;

  virtual Str typeName() const = 0;

  // Drains completed background loads onto the main thread (finalizeOnMainThread) and
  // then prunes expired cache entries. Call exactly once per frame, main thread only.
  virtual void update() = 0;

  // Reclaims cache slots whose weak_ptr has expired. update() already does this; call
  // directly only if you need it between frames (e.g. after a bulk unload).
  virtual void prune() = 0;

  // Drops every name -> asset lookup. Assets a caller still holds an Rc<T> to keep
  // working; they simply stop being findable/shareable by name until reloaded.
  virtual void clear() = 0;

  virtual usize cachedCount() const = 0;
};

//****************************************************************************
// AssetManager<T>
//	Generic weak-pointer cache + two-phase loader driver shared by every asset type.
//	The cache maps an asset's name to a Weak<T>; strong ownership always lives with
//	callers. Concrete managers (TextureManager, ...) are thin wrappers that call
//	getOrCreate()/getOrCreateFromFile() with the right Loader and arguments - see those
//	for the locking contract: the cache mutex is only ever held for O(1) map operations,
//	never across a load (file IO / decode / GPU upload).
//****************************************************************************
template <class T>
  requires std::derived_from<T, Asset>
class AssetManager : public IAssetManager {
  Str mTypeName;
  tf::Executor &mExecutor; // shared across every manager - owned by AssetRegistry, not here

  Vec<Box<AssetLoader<T>>> mPendingFinalization;
  Mutex mQueueMutex;
  std::condition_variable mLoadDone; // with mQueueMutex: a worker is done with a load (queued it, or it failed)

  // --- The cache ---
  mutable HashMap<String, Weak<T>> mCache; // mutable: lookupLocked() reclaims stale entries
  HashSet<String> mInFlight;          // keys currently being loaded (sync or async)
  HashMap<String, Rc<T>> mAsyncInFlight; // the ones of mInFlight that a worker thread is decoding (or that wait to be finalized)
  mutable Mutex mCacheMutex;          // protects mCache and mInFlight together

  // Must be called with mCacheMutex held. Returns a live, non-Error asset on a genuine
  // cache hit; otherwise erases whatever stale/expired/permanently-failed entry it found
  // (if any) and returns nullptr, so the caller can proceed to (re)load.
  Rc<T> lookupLocked(const String &key) const {
    const auto itr = mCache.find(key);
    if (itr == mCache.end()) return nullptr;

    if (Rc<T> cached = itr->second.lock()) {
      if (cached->state() != AssetState::Error) return cached;
      // Cached but permanently failed - fall through and erase so a retry can happen.
    }

    mCache.erase(itr);
    return nullptr;
  }

  // RAII cleanup for the mInFlight reservation taken in getOrCreate()/getOrCreateAsync().
  // Without this, a loader constructor, load(), or finalize() that throws would leave the
  // key stuck in mInFlight forever - every future load of that name would then fail with
  // "Concurrent/recursive load" even though nothing is actually still loading it.
  class InFlightGuard {
    AssetManager &mManager;
    String mKey;
    bool mArmed = true;

  public:
    InFlightGuard(AssetManager &manager, String key) : mManager{manager}, mKey{MOVE(key)} {}

    InFlightGuard(const InFlightGuard &) = delete;
    InFlightGuard &operator=(const InFlightGuard &) = delete;

    ~InFlightGuard() {
      if (mArmed) {
        Lock lock(mManager.mCacheMutex);
        mManager.mInFlight.erase(mKey);
      }
    }

    // Call once loading is done (success or documented failure) to erase the reservation
    // under the SAME lock acquisition as whatever else the caller needs to do (e.g. the
    // cache insert on success) - disarms the destructor's own erase so it doesn't run twice.
    void release() { mArmed = false; }
  };

  // A step of finishing a background load. One that throws fails that asset only (as in the background part): it is not left
  // marked as loading, and the loads queued behind it go on. `onError` is the answer then.
  template <class F> static bool guarded(AssetLoader<T> &loader, F &&step, const bool onError = false) {
    try {
      return step();
    } catch (const std::exception &e) {
      DNH_LOG_ERROR("Asset [{}]: exception while its load was finished: {}", loader.name(), e.what());
    } catch (...) {
      DNH_LOG_ERROR("Asset [{}]: unknown exception while its load was finished", loader.name());
    }
    loader.asAsset()->state(AssetState::Error);
    return onError;
  }

  // Main thread only: pumps finished background loads (finalizing them on this thread) until `key` is no longer being loaded
  // asynchronously, so that a synchronous request for an asset that is being preloaded just waits for it.
  void waitForAsync(const String &key) {
    // only the asset that is waited for is finalized: finalizing everything that has finished decoding would be a GPU upload of the
    // whole batch on this frame
    Box<AssetLoader<T>> mine;
    {
      std::unique_lock queue(mQueueMutex);
      for (;;) {
        const auto it = std::ranges::find_if(mPendingFinalization, [&](const Box<AssetLoader<T>> &l) { return l && l->name() == key; });
        if (it != mPendingFinalization.end()) {
          mine = MOVE(*it);
          mPendingFinalization.erase(it);
          break;
        }
        {
          Lock lock(mCacheMutex); // (inside mQueueMutex here; nothing locks them the other way round)
          if (!mAsyncInFlight.contains(key)) return;
        }
        mLoadDone.wait(queue); // still being decoded by a worker
      }
    }
    const bool ok = guarded(*mine, [&] { return mine->finalize(); });
    Lock lock(mCacheMutex);
    mInFlight.erase(key);
    mAsyncInFlight.erase(key);
    if (ok) mCache.insert_or_assign(key, mine->asAsset());
  }

protected:
  AssetManager(Str typeName, tf::Executor &executor) : mTypeName{typeName}, mExecutor{executor} {}

  ~AssetManager() override { waitForWorkers(); }

  // For a manager whose loaders use something it destroys itself (the audio mixer): no load is running once this returns.
  void waitForWorkers() { mExecutor.wait_for_all(); }

  // Key is used verbatim - for synthetic names ("__RENDERTARGET_TRANSITION__", "sprite2d",
  // a script-supplied logical name, ...) that are not filesystem paths and must not be
  // sanitized. See getOrCreateFromFile() for the path-keyed variant.
  template <class L, class... Args>
    requires std::derived_from<L, AssetLoader<T>>
  Rc<T> getOrCreate(String key, Args &&...args) {
    for (;;) {
      bool waitForWorker = false;
      {
        Lock lock(mCacheMutex);
        if (Rc<T> hit = lookupLocked(key)) return hit;
        if (mAsyncInFlight.contains(key)) {
          waitForWorker = true; // a preload of this very asset is under way: let it finish instead of loading it twice
        } else if (!mInFlight.insert(key).second) {
          DNH_LOG_ERROR("Concurrent/recursive load of asset [{}]", key);
          return nullptr;
        } else {
          break;
        }
      }
      if (waitForWorker) waitForAsync(key);
    }
    InFlightGuard guard{*this, key}; // erases the mInFlight reservation even if L throws

    // --- unlocked: file IO, decode, GPU upload happen here ---
    const auto loadStarted = std::chrono::steady_clock::now();
    Rc<T> asset = std::make_shared<T>(key);
    L loader(asset, std::forward<Args>(args)...);
    const bool ok = loader.load() && loader.finalize();
    // A load on the calling thread stalls the frame: say so when it is long enough to be seen
    const double loadMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - loadStarted).count();
    if (loadMs >= 2.0) DNH_LOG_INFO("Synchronous {} load took {:.1f} ms: [{}]", mTypeName, loadMs, key);

    Lock lock(mCacheMutex);
    guard.release();
    mInFlight.erase(key);
    if (ok) mCache.insert_or_assign(MOVE(key), asset);
    return asset; // Error-state asset on failure, but never cached
  }

  // Key = Path::sanitize(path). Resolves the stream through FileManager and passes it to
  // L as the first loader argument (ahead of args...). Returns nullptr only for an
  // invalid name or a missing file (both logged) - a cache hit is never null.
  template <class L, class... Args>
    requires std::derived_from<L, AssetLoader<T>>
  Rc<T> getOrCreateFromFile(const String &path, Args &&...args) {
    const Option<String> key = Path::sanitize(path);
    if (!key) {
      DNH_LOG_ERROR("Invalid asset path: {}", path);
      return nullptr;
    }
    return getOrCreateFromFile<L>(*key, path, std::forward<Args>(args)...);
  }

  // Explicit-key overload for asset types whose identity is richer than the raw path
  // (e.g. a font's identity is path+size+style). `key` drives the cache/mInFlight;
  // `path` is still sanitized and resolved for the actual file read.
  template <class L, class... Args>
    requires std::derived_from<L, AssetLoader<T>>
  Rc<T> getOrCreateFromFile(String key, const String &path, Args &&...args) {
    {
      Lock lock(mCacheMutex);
      if (Rc<T> hit = lookupLocked(key)) return hit;
    }

    const Option<String> sanitizedPath = Path::sanitize(path);
    if (!sanitizedPath) {
      DNH_LOG_ERROR("Invalid asset path: {}", path);
      return nullptr;
    }

    Rc<Stream> fileStream = engine().files().getFileStream(*sanitizedPath);
    if (!fileStream) {
      DNH_LOG_ERROR("Failed to load asset [{}]: File not found", *sanitizedPath);
      return nullptr;
    }

    return getOrCreate<L>(MOVE(key), fileStream, std::forward<Args>(args)...);
  }

  // Async counterparts. L must opt in via `static constexpr bool kBackgroundSafe = true;`
  // (see AssetLoader<T>) - this is checked at compile time so a loader that hasn't been
  // reviewed for thread safety can't be dispatched to a worker by accident.
  //
  // A key already being loaded asynchronously gives the asset of that load, to poll state() on. One being loaded
  // synchronously right now (from inside its own loader, or by another thread) is logged and refused.
  template <class L, class... Args>
    requires std::derived_from<L, AssetLoader<T>>
  Rc<T> getOrCreateAsync(String key, Args &&...args) {
    static_assert(L::kBackgroundSafe, "Loader is not marked kBackgroundSafe - see AssetLoader<T>::kBackgroundSafe.");

    Rc<T> asset;
    {
      Lock lock(mCacheMutex);
      if (Rc<T> hit = lookupLocked(key)) return hit;
      if (const auto it = mAsyncInFlight.find(key); it != mAsyncInFlight.end()) return it->second;
      if (!mInFlight.insert(key).second) {
        DNH_LOG_ERROR("Concurrent/recursive load of asset [{}]", key);
        return nullptr;
      }
      asset = std::make_shared<T>(key);
      mAsyncInFlight.emplace(key, asset);
    }

    // Args are captured once and consumed once (the lambda runs exactly one time), as
    // plain captured members rather than a second std::forward - forwarding twice from
    // the same capture is a use-after-move waiting to happen for by-value arguments.
    mExecutor.silent_async([this, asset, key, ... args = std::forward<Args>(args)]() mutable {
      try {
        Box<AssetLoader<T>> loader = std::make_unique<L>(asset, args...);
        const bool loaded = loader->load(); // Stage 1, this worker thread

        if (loaded) {
          asset.reset(); // the loader has it: if this were the last reference, the GPU objects would be freed on this thread
          Lock lock(mQueueMutex);
          mPendingFinalization.emplace_back(MOVE(loader));
          mLoadDone.notify_all();
          return;
        }
      } catch (const std::exception &e) {
        DNH_LOG_ERROR("Asset [{}]: exception during background load: {}", key, e.what());
        if (asset) asset->state(AssetState::Error);
      } catch (...) {
        DNH_LOG_ERROR("Asset [{}]: unknown exception during background load", key);
        if (asset) asset->state(AssetState::Error);
      }

      // Reached only on a false/thrown load(): no loader was queued for update() to drain,
      // so the mInFlight reservation must be released here instead.
      {
        Lock lock(mCacheMutex);
        mInFlight.erase(key);
        mAsyncInFlight.erase(key);
      }
      Lock lock(mQueueMutex); // so that it does not fall between waitForAsync's look at the maps and its wait
      mLoadDone.notify_all();
    });

    return asset;
  }

  // For an asset whose background part is done already (a picture a worker has decoded): the rest is left to update(), as that of
  // getOrCreateAsync() is. The loader's load() runs here.
  template <class L, class... Args>
    requires std::derived_from<L, AssetLoader<T>>
  Rc<T> getOrCreateLater(String key, Args &&...args) {
    Rc<T> asset;
    {
      Lock lock(mCacheMutex);
      if (Rc<T> hit = lookupLocked(key)) return hit;
      if (const auto it = mAsyncInFlight.find(key); it != mAsyncInFlight.end()) return it->second;
      if (!mInFlight.insert(key).second) {
        DNH_LOG_ERROR("Concurrent/recursive load of asset [{}]", key);
        return nullptr;
      }
    }
    InFlightGuard guard{*this, key}; // until the load is in the queue

    asset = std::make_shared<T>(key);
    Box<AssetLoader<T>> loader = std::make_unique<L>(asset, std::forward<Args>(args)...);
    if (!loader->load()) return asset;
    {
      Lock lock(mCacheMutex);
      guard.release();
      mAsyncInFlight.emplace(MOVE(key), asset);
    }
    Lock lock(mQueueMutex);
    mPendingFinalization.emplace_back(MOVE(loader));
    mLoadDone.notify_all();
    return asset;
  }

  // Reads the file synchronously on the calling thread (FileManager/archive access is
  // not guaranteed safe from a worker) and dispatches only the decode step async.
  template <class L, class... Args>
    requires std::derived_from<L, AssetLoader<T>>
  Rc<T> getOrCreateFromFileAsync(const String &path, Args &&...args) {
    static_assert(L::kBackgroundSafe, "Loader is not marked kBackgroundSafe - see AssetLoader<T>::kBackgroundSafe.");

    const Option<String> key = Path::sanitize(path);
    if (!key) {
      DNH_LOG_ERROR("Invalid asset path: {}", path);
      return nullptr;
    }

    {
      Lock lock(mCacheMutex);
      if (Rc<T> hit = lookupLocked(*key)) return hit;
      if (const auto it = mAsyncInFlight.find(*key); it != mAsyncInFlight.end()) return it->second;
    }

    Rc<Stream> fileStream = engine().files().getFileStream(*key);
    if (!fileStream) {
      DNH_LOG_ERROR("Failed to load asset [{}]: File not found", *key);
      return nullptr;
    }

    return getOrCreateAsync<L>(MOVE(*key), fileStream, std::forward<Args>(args)...);
  }

public:
  // Main thread only: ends the background load of `asset` now, if it is under way, waiting for its worker if need be
  void finish(const Rc<T> &asset) { waitForAsync(asset->name()); }

  Str typeName() const override { return mTypeName; }

  // Direct-lookup accessor for concrete managers' texture()/program()/mesh()/source().
  Rc<T> find(const String &key) const {
    Lock lock(mCacheMutex);
    return lookupLocked(key);
  }

  // Whether `key` is cached or being loaded. For any thread: unlike find() it never holds the asset, whose last reference must not be
  // dropped off the main thread.
  bool has(const String &key) const {
    Lock lock(mCacheMutex);
    const auto it = mCache.find(key);
    return mInFlight.contains(key) || (it != mCache.end() && !it->second.expired());
  }

  // Point-in-time list of every currently-live cached asset, safe to iterate without
  // holding any lock (each entry is a strong Rc<T> taken under the lock, then released).
  Vec<Rc<T>> snapshot() const {
    Lock lock(mCacheMutex);
    Vec<Rc<T>> out;
    out.reserve(mCache.size());
    for (const auto &w : mCache | views::values)
      if (Rc<T> rc = w.lock()) out.push_back(rc);
    return out;
  }

  usize cachedCount() const override {
    Lock lock(mCacheMutex);
    return mCache.size();
  }

  // Removes the cache entry for `name`. Tries the name as given first (so synthetic,
  // non-path keys work), then its sanitized form if that differs - loadFromFile-style
  // callers key on the sanitized path, so unload() must be able to find that too.
  void unload(const String &name) {
    const Option<String> sanitized = Path::sanitize(name); // computed outside the lock
    Lock lock(mCacheMutex);
    if (mCache.erase(name) > 0) return;
    if (sanitized && *sanitized != name) mCache.erase(*sanitized);
  }

  // Removes the cache entry for `asset`, but only if it is still the entry mapped under
  // that name - never evicts a different, newer asset that happens to reuse the name.
  void unload(const Rc<T> &asset) {
    if (!asset) return;
    Lock lock(mCacheMutex);
    if (const auto itr = mCache.find(asset->name()); itr != mCache.end() && itr->second.lock() == asset) {
      mCache.erase(itr);
    }
  }

  void clear() override {
    Lock lock(mCacheMutex);
    mCache.clear();
  }

  void prune() override {
    Lock lock(mCacheMutex);
    std::erase_if(mCache, [](const auto &kv) { return kv.second.expired(); });
  }

  enum class DrainMode { Budgeted, Everything };

  // Finalizing is a GPU upload: with a lot of preloads finishing at once, doing them all in one frame would freeze the screen,
  // so a frame finalizes for about this long (and always at least one, or one step of one: AssetLoader::finalizeStep).
  static constexpr auto kFinalizeBudget = std::chrono::microseconds(3000);

  void update() override { update(DrainMode::Budgeted); }

  void update(const DrainMode mode) {
    Vec<Box<AssetLoader<T>>> pending;
    {
      Lock lock(mQueueMutex);
      pending.swap(mPendingFinalization);
    }

    const auto started = std::chrono::steady_clock::now();
    usize done = 0;
    Vec<Box<AssetLoader<T>>> left; // for the next frame
    for (bool first = true; done < pending.size(); first = false) {
      if (!first && mode == DrainMode::Budgeted && std::chrono::steady_clock::now() - started >= kFinalizeBudget) break;
      Box<AssetLoader<T>> &loader = pending[done];
      if (loader && !guarded(*loader, [&] { return loader->canFinalize(); }, true)) {
        left.push_back(MOVE(loader)); // it waits for another load; those behind it need not
        ++done;
        continue;
      }
      if (loader && guarded(*loader, [&] { return loader->finalizeStep(); })) continue; // it has more to do, in this frame or the next
      ++done;
      if (!loader) continue;

      const String key = loader->name();
      const bool ok = guarded(*loader, [&] { return loader->finalize(); }); // main thread: GPU uploads etc. happen here

      Lock lock(mCacheMutex);
      mInFlight.erase(key);
      mAsyncInFlight.erase(key);
      if (ok) mCache.insert_or_assign(key, loader->asAsset());
    }

    std::move(pending.begin() + static_cast<ptrdiff_t>(done), pending.end(), std::back_inserter(left)); // (out of budget)
    if (!left.empty()) {
      // back at the front of the queue
      Lock lock(mQueueMutex);
      mPendingFinalization.insert(
        mPendingFinalization.begin(), std::make_move_iterator(left.begin()), std::make_move_iterator(left.end())
      );
    }

    prune();
  }
};
} // namespace danmakufu
