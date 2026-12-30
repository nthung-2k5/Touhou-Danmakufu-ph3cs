// Correctness tests for AssetManager<T>, independent of SDL/GPU: Assets/*.hpp pulls in only Core/,
// Archive/ and Configuration/ headers, and nothing here calls FileManager::getFileStream().
//
// Covers, by defect number from the asset-system refactor:
//   #1  re-entrant/concurrent getOrCreate() on the same key must not deadlock or duplicate-load
//   #7  a failed load is never cached
//   #8  async argument capture must not use-after-move (double std::forward)
//   #9  no lock-order inversion between the cache and finalization queue
//   #12 unload() finds a cache entry under either its raw or sanitized-equivalent key
//   #16 prune() reclaims cache slots whose asset has been destroyed
// Run under a thread sanitizer build for the concurrency-sensitive cases.

#include <doctest/doctest.h>

#include "danmakufu/assets/AssetManager.hpp"
#include "danmakufu/assets/PreloadList.hpp"

#include <chrono>
#include <thread>

using namespace danmakufu;

namespace {
class TestAsset final : public Asset {
public:
  explicit TestAsset(const String &name) : Asset{name} {}
};

// Synchronous, no real I/O - succeeds unless the key starts with "fail".
class TestLoader final : public AssetLoader<TestAsset> {
public:
  static constexpr bool kBackgroundSafe = true; // no real I/O here, safe to dispatch to a worker

  explicit TestLoader(const Rc<TestAsset> &asset) : AssetLoader{asset} {}

protected:
  bool loadInBackground() override { return !asset().name().starts_with("fail"); }

  bool finalizeOnMainThread() override { return true; }

  void fallback() override {}
};

// Its main-thread work is three steps that take longer than a frame may spend on finalizing
class SteppedLoader final : public AssetLoader<TestAsset> {
public:
  static constexpr bool kBackgroundSafe = true;

  explicit SteppedLoader(const Rc<TestAsset> &asset, int &steps) : AssetLoader{asset}, mSteps{&steps} {}

protected:
  bool loadInBackground() override { return true; }

  bool finalizeStepOnMainThread() override {
    if (*mSteps == 3) return false;
    ++*mSteps;
    std::this_thread::sleep_for(std::chrono::milliseconds(5));
    return *mSteps < 3;
  }

  bool finalizeOnMainThread() override { return *mSteps == 3; }

  void fallback() override {}

private:
  int *mSteps;
};

// Needs another asset, which it does not wait for in update()
class DependentLoader final : public AssetLoader<TestAsset> {
public:
  static constexpr bool kBackgroundSafe = true;

  explicit DependentLoader(const Rc<TestAsset> &asset, const bool &ready) : AssetLoader{asset}, mReady{&ready} {}

protected:
  bool loadInBackground() override { return true; }

  bool canFinalizeOnMainThread() override { return *mReady; }

  bool finalizeOnMainThread() override { return true; }

  void fallback() override {}

private:
  const bool *mReady;
};

class TestManager final : public AssetManager<TestAsset> {
public:
  explicit TestManager(tf::Executor &executor) : AssetManager{"Test", executor} {}

  Rc<TestAsset> create(const String &key) { return getOrCreate<TestLoader>(key); }

  Rc<TestAsset> createAsync(const String &key) { return getOrCreateAsync<TestLoader>(key); }

  Rc<TestAsset> createStepped(const String &key, int &steps) { return getOrCreate<SteppedLoader>(key, steps); }

  Rc<TestAsset> createSteppedAsync(const String &key, int &steps) {
    return getOrCreateAsync<SteppedLoader>(key, std::ref(steps));
  }

  Rc<TestAsset> createLater(const String &key) { return getOrCreateLater<TestLoader>(key); }

  Rc<TestAsset> createSteppedLater(const String &key, int &steps) { return getOrCreateLater<SteppedLoader>(key, steps); }

  Rc<TestAsset> createDependent(const String &key, const bool &ready) { return getOrCreateLater<DependentLoader>(key, ready); }
};

void drainUntilFinished(TestManager &mgr, const Rc<TestAsset> &asset) {
  for (int i = 0; i < 200 && !asset->isFinished(); ++i) {
    mgr.update();
    std::this_thread::sleep_for(std::chrono::milliseconds(5));
  }
}
} // namespace

TEST_CASE("asset manager: a second request hits the cache") {
  tf::Executor exec(1);
  TestManager mgr{exec};

  const Rc<TestAsset> a = mgr.create("foo");
  REQUIRE(a != nullptr);
  CHECK(a->state() == AssetState::Ready);

  const Rc<TestAsset> b = mgr.create("foo");
  CHECK(a.get() == b.get()); // same object, not a second load
  CHECK(mgr.cachedCount() == 1);
}

TEST_CASE("asset manager: a failed load is returned but never cached (#7)") {
  tf::Executor exec(1);
  TestManager mgr{exec};

  const Rc<TestAsset> a = mgr.create("fail1");
  REQUIRE(a != nullptr); // the caller still gets the Error-state asset back...
  CHECK(a->state() == AssetState::Error);
  CHECK(mgr.cachedCount() == 0); // ...but it must not be cached
  CHECK(mgr.find("fail1") == nullptr);
}

TEST_CASE("asset manager: unload drops the lookup only (#12)") {
  tf::Executor exec(1);
  TestManager mgr{exec};

  const Rc<TestAsset> a = mgr.create("bar");
  CHECK(mgr.find("bar") != nullptr);

  mgr.unload("bar"); // must find the entry even without going through sanitize() first
  CHECK(mgr.find("bar") == nullptr);
  CHECK(a != nullptr); // the caller's own Rc is unaffected
}

TEST_CASE("asset manager: unloading a stale Rc does not evict a newer entry") {
  tf::Executor exec(1);
  TestManager mgr{exec};

  const Rc<TestAsset> stale = mgr.create("baz");
  mgr.unload("baz"); // drop the lookup, but `stale` itself is still alive

  const Rc<TestAsset> fresh = mgr.create("baz"); // reloads under the same name -> a new object
  CHECK(stale.get() != fresh.get());

  mgr.unload(stale); // must be a no-op: "baz" no longer maps to `stale`
  CHECK(mgr.find("baz").get() == fresh.get());
}

TEST_CASE("asset manager: prune reclaims slots of destroyed assets (#16)") {
  tf::Executor exec(1);
  TestManager mgr{exec};

  {
    const Rc<TestAsset> a = mgr.create("temp");
    CHECK(mgr.cachedCount() == 1);
  } // `a` destroyed here - the cache's weak_ptr is now expired

  mgr.prune();
  CHECK(mgr.cachedCount() == 0);
}

TEST_CASE("asset manager: concurrent requests for one key never load it twice (#1)") {
  tf::Executor exec(4);
  TestManager mgr{exec};

  constexpr int kThreads = 8;
  Array<Rc<TestAsset>, kThreads> results{};
  Vec<std::thread> threads;
  threads.reserve(kThreads);
  for (int i = 0; i < kThreads; ++i) {
    threads.emplace_back([&, i] { results[i] = mgr.create("shared"); });
  }
  for (std::thread &t : threads) t.join();

  // No two threads may end up with two different assets for the same key. A thread that loses
  // the race to start the load gets nullptr (logged as a concurrent/recursive load), never an
  // independent second load; one arriving after the winner cached the result gets a normal hit.
  // So this asserts consistency, not a specific winner count.
  TestAsset *winner = nullptr;
  int successes = 0;
  for (const Rc<TestAsset> &r : results) {
    if (!r) continue;
    ++successes;
    if (!winner) {
      winner = r.get();
    } else {
      CHECK(r.get() == winner);
    }
  }
  CHECK(successes >= 1);
  CHECK(mgr.cachedCount() == 1);
}

TEST_CASE("asset manager: an async load finishes through update() (#3, #6)") {
  tf::Executor exec(2);
  TestManager mgr{exec};

  const Rc<TestAsset> a = mgr.createAsync("async1");
  REQUIRE(a != nullptr);

  drainUntilFinished(mgr, a); // nothing finalizes an async load except update()
  CHECK(a->state() == AssetState::Ready);
  CHECK(mgr.find("async1").get() == a.get());
}

TEST_CASE("asset manager: a failed async load is not cached either (#7)") {
  tf::Executor exec(2);
  TestManager mgr{exec};

  const Rc<TestAsset> a = mgr.createAsync("fail_async");
  REQUIRE(a != nullptr);
  drainUntilFinished(mgr, a);

  CHECK(a->state() == AssetState::Error);
  CHECK(mgr.find("fail_async") == nullptr);
}

TEST_CASE("asset manager: many concurrent async loads (#8)") {
  // The old double-std::forward capture was a use-after-move risk for by-value loader arguments.
  // TestLoader takes none, so this stresses the capture/dispatch path itself (most useful under
  // TSan) by firing many concurrent async loads with distinct keys.
  tf::Executor exec(4);
  TestManager mgr{exec};

  constexpr int kCount = 32;
  Vec<Rc<TestAsset>> assets;
  assets.reserve(kCount);
  for (int i = 0; i < kCount; ++i) {
    assets.push_back(mgr.createAsync(std::format("many_{}", i)));
  }

  for (int i = 0; i < 200; ++i) {
    mgr.update();
    if (ranges::all_of(assets, [](const Rc<TestAsset> &a) { return a->isFinished(); })) break;
    std::this_thread::sleep_for(std::chrono::milliseconds(5));
  }

  for (const Rc<TestAsset> &a : assets) CHECK(a->state() == AssetState::Ready);
  CHECK(mgr.cachedCount() == static_cast<usize>(kCount));
}

TEST_CASE("asset manager: a synchronous request for an asset being preloaded waits for it instead of failing") {
  tf::Executor executor;
  TestManager mgr{executor};
  const Rc<TestAsset> preloading = mgr.createAsync("preload_then_sync");
  REQUIRE(preloading);
  const Rc<TestAsset> direct = mgr.create("preload_then_sync"); // pumps update() until the worker's result is finalized
  REQUIRE(direct);
  CHECK(direct == preloading);
  CHECK(direct->state() == AssetState::Ready);
}

TEST_CASE("asset manager: finalization is spread over frames but everything finishes") {
  tf::Executor executor;
  TestManager mgr{executor};
  Vec<Rc<TestAsset>> assets;
  for (int i = 0; i < 200; ++i) assets.push_back(mgr.createAsync(std::format("spread_{}", i)));
  for (int frame = 0; frame < 2000; ++frame) {
    mgr.update();
    if (std::ranges::all_of(assets, [](const Rc<TestAsset> &a) { return a->isFinished(); })) break;
    std::this_thread::sleep_for(std::chrono::milliseconds(1));
  }
  for (const Rc<TestAsset> &a : assets) CHECK(a->state() == AssetState::Ready);
}

TEST_CASE("asset manager: a load with a lot of main-thread work does one step of it a frame") {
  tf::Executor exec(1);
  TestManager mgr{exec};

  int steps = 0;
  const Rc<TestAsset> background = mgr.createSteppedAsync("background", steps);
  exec.wait_for_all();
  mgr.update();
  CHECK(steps == 1);
  CHECK_FALSE(background->isFinished());
  mgr.update();
  CHECK(steps == 2);
  CHECK_FALSE(background->isFinished());

  SUBCASE("until it is done") { mgr.update(); }
  SUBCASE("or the asset is asked for: then the rest at once") { CHECK(mgr.createStepped("background", steps) == background); }
  CHECK(steps == 3);
  CHECK(background->state() == AssetState::Ready);

  int syncSteps = 0;
  CHECK(mgr.createStepped("now", syncSteps)->state() == AssetState::Ready); // on the calling thread all of it, at once
  CHECK(syncSteps == 3);
}

TEST_CASE("asset manager: a load that waits for another is left alone, and does not hold up those behind it") {
  tf::Executor exec(1);
  TestManager mgr{exec};

  bool ready = false;
  const Rc<TestAsset> dependent = mgr.createDependent("dependent", ready);
  const Rc<TestAsset> behind = mgr.createLater("behind");
  for (int frame = 0; frame < 3; ++frame) mgr.update();
  CHECK_FALSE(dependent->isFinished());
  CHECK(behind->state() == AssetState::Ready);

  SUBCASE("until what it waits for is there") {
    ready = true;
    mgr.update();
  }
  SUBCASE("or it is needed at once") { mgr.finish(dependent); }
  CHECK(dependent->state() == AssetState::Ready);
  CHECK(mgr.find("dependent") == dependent);
}

TEST_CASE("asset manager: what is decoded already is finalized by update()") {
  tf::Executor exec(1);
  TestManager mgr{exec};

  int steps = 0;
  const Rc<TestAsset> later = mgr.createSteppedLater("later", steps);
  CHECK(steps == 0);
  CHECK(mgr.has("later"));
  CHECK(mgr.createSteppedLater("later", steps) == later); // on its way: the same one
  mgr.update();
  CHECK(steps == 1);
  mgr.finish(later);
  CHECK(steps == 3);
  CHECK(later->state() == AssetState::Ready);
  mgr.finish(later); // nothing left to do
  CHECK(mgr.createSteppedLater("later", steps) == later); // now from the cache

  const Rc<TestAsset> failed = mgr.createLater("fail_later");
  CHECK(failed->state() == AssetState::Error);
  CHECK_FALSE(mgr.has("fail_later")); // may be asked for again
}

TEST_CASE("asset manager: asking again for an asset being preloaded gives the same one") {
  tf::Executor executor(1);
  std::atomic<bool> go{false};
  executor.silent_async([&go] {
    while (!go) std::this_thread::yield(); // the only worker is busy: the load below cannot have finished
  });
  TestManager mgr{executor};
  const Rc<TestAsset> first = mgr.createAsync("twice");
  const Rc<TestAsset> second = mgr.createAsync("twice");
  go = true;
  REQUIRE(first);
  CHECK(first == second);
  drainUntilFinished(mgr, first);
  CHECK(first->state() == AssetState::Ready);
  CHECK(mgr.createAsync("twice") == first); // now from the cache
}

TEST_CASE("preload list: how a load stands, failures included") {
  tf::Executor executor(2);
  TestManager mgr{executor};
  PreloadList<TestAsset> list;
  CHECK(list.state("a") == PreloadState::None);

  CHECK(list.add("a", mgr.createAsync("a")));
  CHECK(list.has("a"));
  CHECK(list.state("a") == PreloadState::Loading); // nothing is ready before an update()
  CHECK(list.pending() == 1);

  list.add("broken", mgr.createAsync("fail_broken"));
  CHECK_FALSE(list.add("missing", nullptr));
  CHECK(list.state("missing") == PreloadState::Failed);
  CHECK_FALSE(list.has("missing")); // may be asked for again

  for (int i = 0; i < 400 && list.pending() > 0; ++i) {
    mgr.update();
    std::this_thread::sleep_for(std::chrono::milliseconds(5));
  }
  CHECK(list.state("a") == PreloadState::Ready);
  CHECK(list.state("broken") == PreloadState::Failed);
  CHECK(mgr.find("a") != nullptr); // the list keeps it alive

  list.remove("a");
  CHECK(list.state("a") == PreloadState::None);
  CHECK(mgr.find("a") == nullptr);
}
