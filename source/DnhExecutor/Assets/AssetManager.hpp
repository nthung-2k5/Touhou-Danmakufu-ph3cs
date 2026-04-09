#pragma once
#include "Core/Log.hpp"
#include "Core/Path.hpp"
#include "File/FileManager.hpp"

#include <taskflow/taskflow.hpp>

namespace danmakufu {
class FileManager;

enum class AssetState : uint8_t { Loading, Loaded, Ready, Error };

class Asset {
public:
  Asset(const Asset &other) = delete;

  Asset(Asset &&other) noexcept
      : mName{std::move(other.mName)}, mState{other.mState.exchange(AssetState::Error, memory_order::acq_rel)} {}

  Asset &operator=(const Asset &other) = delete;

  Asset &operator=(Asset &&other) noexcept {
    if (this == &other) return *this;
    mName = std::move(other.mName);
    mState = other.mState.exchange(AssetState::Error, memory_order::acq_rel);
    return *this;
  }

private:
  String mName;
  std::atomic<AssetState> mState{AssetState::Loading};

protected:
  template <typename T> T readyOrElse(T value, T fallback) const {
    return state() == AssetState::Ready ? value : fallback;
  }

public:
  explicit Asset(String name) : mName{MOVE(name)} {}

  const String &name() const { return mName; }

  AssetState state() const { return mState.load(memory_order::acquire); }

  void state(const AssetState state) { mState.store(state, memory_order::release); }

  bool isFinished() const { return state() >= AssetState::Ready; }

  virtual ~Asset() = default;
};

template <class T>
  requires std::derived_from<T, Asset>
class AssetLoader {
  Rc<T> mAsset;

protected:
  T &asset() const { return *mAsset; }

  // Stage 1: Heavy lifting (Runs on Taskflow Worker). Returns true on success, false on error
  virtual bool loadInBackground(const Rc<Stream> &stream) = 0;

  // Stage 2: Engine API calls (Runs on Main Thread). Returns true on success, false on error
  virtual bool finalizeOnMainThread() = 0;

  virtual void fallback() = 0;

public:
  virtual ~AssetLoader() = default;

  explicit AssetLoader(Rc<T> asset) : mAsset{MOVE(asset)} {}

  const String &name() const { return mAsset->name(); }

  bool load(const Rc<Stream> &stream) {
    if (mAsset->state() != AssetState::Loading) {
      return false;
    }

    if (!loadInBackground(stream)) {
      mAsset->state(AssetState::Error);
      fallback();
      return false;
    }

    mAsset->state(AssetState::Loaded);
    return true;
  }

  bool finalize() {
    if (mAsset->state() != AssetState::Loaded) {
      return false;
    }

    if (!finalizeOnMainThread()) {
      mAsset->state(AssetState::Error);
      fallback();
      return false;
    }

    mAsset->state(AssetState::Ready);
    return true;
  }
};

template <class T>
  requires std::derived_from<T, Asset>
class AssetManager {
  static FileManager *mFileManager;

  tf::Executor mExecutor;

  Vec<Box<AssetLoader<T>>> mPendingFinalization;
  Mutex mQueueMutex;

  // --- The Cache ---
  // Maps the asset's name to a weak_ptr.
  Dictionary<Weak<T>> mCache;
  Mutex mCacheMutex; // Protects concurrent reads/writes to the map

  std::variant<Pair<String, Rc<Stream>>, Rc<T>> streamOrCache(const String &name) {
    const Option<String> sanitizedName = Path::sanitize(name);
    if (!sanitizedName) {
      DNH_LOG_ERROR("Invalid asset name: {}", name);
      return nullptr;
    }

    if (const Rc<T> cachedAsset = fetchCache(*sanitizedName)) {
      return cachedAsset;
    }

    Rc<Stream> fileStream = mFileManager->getFileStream(*sanitizedName);
    if (!fileStream) {
      DNH_LOG_ERROR("Failed to load asset [{}]: File not found", *sanitizedName);
      return nullptr;
    }

    return Pair{*sanitizedName, fileStream};
  }

protected:
  virtual ~AssetManager() { mExecutor.wait_for_all(); }

  Vec<Rc<T>> validAssets() {
    Lock lock(mCacheMutex);
    return mCache | views::values | std::views::filter([](const Weak<T> &pair) { return !pair.expired(); }) |
           std::views::transform([](const Weak<T> &pair) { return pair.lock(); }) | ranges::to<Vec<Rc<T>>>();
  }

  Rc<T> fetchCache(const String &name) {
    Lock lock(mCacheMutex);
    if (const auto itr = mCache.find(name); itr != mCache.end()) {
      // .lock() attempts to convert the weak_ptr into a shared_ptr.
      // If the asset is still alive in the game, this succeeds.
      if (const Rc<T> cachedAsset = itr->second.lock()) {
        // Cast it back to the requested derived type (e.g., Texture)
        return cachedAsset;
      }

      mCache.erase(itr); // Asset was destroyed, remove the stale entry from cache
      // If .lock() returns null, the asset previously existed but was
      // destroyed by the engine. We will just overwrite it below.
    }
    return nullptr;
  }

  template <class L, typename... Args>
    requires std::derived_from<L, AssetLoader<T>>
  Rc<T> load(const String &name, const Rc<Stream> &stream, Args &&...args) {
    Rc<T> asset = std::make_shared<T>(name);

    if (L loader(asset, std::forward<Args>(args)...); loader.load(stream) && loader.finalize()) {
      Lock lock(mCacheMutex);
      mCache.insert_or_assign(name, MOVE(asset));
    }

    return asset;
  }

  template <class L, typename... Args>
    requires std::derived_from<L, AssetLoader<T>>
  Rc<T> loadAsync(const String &name, const Rc<Stream> &stream, Args &&...args) {
    Rc<T> asset = std::make_shared<T>(name);

    {
      Lock lock(mCacheMutex);
      mCache.insert_or_assign(name, asset);
    }

    mExecutor.silent_async([this, asset, ... args = std::forward<Args>(args), stream] mutable {
      if (Box<AssetLoader<T>> loader = std::make_unique<L>(asset, std::forward<Args>(args)...); loader->load(stream)) {
        Lock lock(mQueueMutex);
        mPendingFinalization.emplace_back(MOVE(loader));
      }
    });

    return asset;
  }

  template <class L, typename... Args>
    requires std::derived_from<L, AssetLoader<T>>
  Rc<T> loadFromFile(const String &name, Args &&...args) {
    return std::visit<Rc<T>>(overloaded{
                               [this, ... args = std::forward<Args>(args)](const Pair<String, Rc<Stream>> &data) {
                                 const auto &[sanitizedName, fileStream] = data;
                                 return load<L>(sanitizedName, fileStream, std::forward<Args>(args)...);
                               },
                               [](const Rc<T> &cache) { return cache; },
                             },
                             streamOrCache(name));
  }

  template <class L, typename... Args>
    requires std::derived_from<L, AssetLoader<T>>
  Rc<T> loadFromFileAsync(const String &name, Args &&...args) {
    return std::visit<Rc<T>>(overloaded{
                               [this, ... args = std::forward<Args>(args)](const Pair<String, Rc<Stream>> &data) {
                                 const auto &[sanitizedName, fileStream] = data;
                                 return loadAsync<L>(sanitizedName, fileStream, std::forward<Args>(args)...);
                               },
                               [](const Rc<T> &cache) { return cache; },
                             },
                             streamOrCache(name));
  }

public:
  static void initialize(FileManager *fileManager) { mFileManager = fileManager; }

  void clear() {
    Lock lock(mCacheMutex);
    mCache.clear();
  }

  void unload(const String &name) {
    // const Option<String> sanitizedName = Path::sanitize(name);
    // if (!sanitizedName) {
    //   DNH_LOG_ERROR("Invalid asset name: {}", name);
    //   return;
    // }

    Lock lock(mCacheMutex);
    // mCache.erase(*sanitizedName);
    mCache.erase(name);
  }

  void update() {
    Lock lock(mQueueMutex);

    for (Box<AssetLoader<T>> &loader : mPendingFinalization) {
      if (!loader) { // Happens when the user "cancel" the async loading by destroying the Rc
        Lock cacheLock(mCacheMutex);
        mCache.erase(loader->name());
        continue;
      }

      loader->finalize();
    }

    mPendingFinalization.clear();
  };
};
} // namespace danmakufu
