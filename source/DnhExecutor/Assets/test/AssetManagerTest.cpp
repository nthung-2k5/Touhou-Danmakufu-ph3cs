// Standalone correctness test for AssetManager<T> - deliberately independent of SDL/GPU/GcLib
// (Assets/*.hpp pulls in only Core/, Archive/ and Configuration/ headers, and this file avoids
// ever calling FileManager::getFileStream(), so nothing from File/FileManager.cpp needs to be
// linked either) so it builds and runs even while the rest of the DnhExecutor target does not.
// See CMakeLists.txt (add_executable(AssetManagerTest ...)) for how this is wired up.
//
// Covers, by defect number from the asset-system refactor plan:
//   #1  re-entrant/concurrent getOrCreate() on the same key must not deadlock or duplicate-load
//   #7  a failed load is never cached
//   #8  async argument capture must not use-after-move (double std::forward)
//   #9  no lock-order inversion between the cache and finalization queue
//   #12 unload() finds a cache entry under either its raw or sanitized-equivalent key
//   #16 prune() reclaims cache slots whose asset has been destroyed
// Run under a thread sanitizer build for the concurrency-sensitive cases.

#include "Assets/AssetManager.hpp"

#include <chrono>
#include <iostream>
#include <thread>

using namespace danmakufu;

namespace {
int gFailures = 0;
} // namespace

#define CHECK(cond)                                                                                                    \
  do {                                                                                                                 \
    if (!(cond)) {                                                                                                     \
      std::cerr << "FAILED: " #cond " (" << __FILE__ << ":" << __LINE__ << ")\n";                                      \
      ++gFailures;                                                                                                     \
    }                                                                                                                  \
  } while (0)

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

class TestManager final : public AssetManager<TestAsset> {
public:
  explicit TestManager(tf::Executor &executor) : AssetManager{"Test", executor} {}

  Rc<TestAsset> create(const String &key) { return getOrCreate<TestLoader>(key); }

  Rc<TestAsset> createAsync(const String &key) { return getOrCreateAsync<TestLoader>(key); }
};

void testBasicCaching() {
  tf::Executor exec(1);
  TestManager mgr{exec};

  const Rc<TestAsset> a = mgr.create("foo");
  CHECK(a != nullptr);
  CHECK(a->state() == AssetState::Ready);

  const Rc<TestAsset> b = mgr.create("foo");
  CHECK(a.get() == b.get()); // cache hit: same object, not a second load
  CHECK(mgr.cachedCount() == 1);
}

void testFailureNotCached() {
  tf::Executor exec(1);
  TestManager mgr{exec};

  const Rc<TestAsset> a = mgr.create("fail1");
  CHECK(a != nullptr); // caller still gets the Error-state asset back...
  CHECK(a->state() == AssetState::Error);
  CHECK(mgr.cachedCount() == 0); // ...but it must NOT be cached (#7)
  CHECK(mgr.find("fail1") == nullptr);
}

void testUnload() {
  tf::Executor exec(1);
  TestManager mgr{exec};

  const Rc<TestAsset> a = mgr.create("bar");
  CHECK(mgr.find("bar") != nullptr);

  mgr.unload("bar"); // #12: must find the entry even without going through sanitize() first
  CHECK(mgr.find("bar") == nullptr);
  CHECK(a != nullptr); // the caller's own Rc is unaffected - unload() only drops the lookup
}

void testUnloadByRcDoesNotEvictNewerEntry() {
  tf::Executor exec(1);
  TestManager mgr{exec};

  const Rc<TestAsset> stale = mgr.create("baz");
  mgr.unload("baz"); // drop the lookup, but `stale` itself is still alive

  const Rc<TestAsset> fresh = mgr.create("baz"); // reloads under the same name -> a new object
  CHECK(stale.get() != fresh.get());

  mgr.unload(stale); // must be a no-op: "baz" no longer maps to `stale`
  CHECK(mgr.find("baz").get() == fresh.get());
}

void testPrune() {
  tf::Executor exec(1);
  TestManager mgr{exec};

  {
    const Rc<TestAsset> a = mgr.create("temp");
    CHECK(mgr.cachedCount() == 1);
  } // `a` destroyed here - the cache's weak_ptr is now expired

  mgr.prune(); // #16
  CHECK(mgr.cachedCount() == 0);
}

void testConcurrentGetOrCreateSameKey() {
  tf::Executor exec(4);
  TestManager mgr{exec};

  constexpr int kThreads = 8;
  Array<Rc<TestAsset>, kThreads> results{};
  Vec<std::thread> threads;
  threads.reserve(kThreads);
  for (int i = 0; i < kThreads; ++i) {
    threads.emplace_back([&, i] { results[i] = mgr.create("shared"); });
  }
  for (std::thread &t : threads)
    t.join();

  // #1: no two threads may ever end up with two DIFFERENT TestAsset objects for the same
  // key - every non-null result must point at the same object. A thread that loses the
  // race to start the load gets nullptr (logged as a concurrent/recursive load), never an
  // independent second load of "shared". (Which threads "win" depends on scheduling - a
  // thread arriving after the winner already cached the result also legitimately gets a
  // non-null hit, so this only asserts consistency, not a specific winner count.)
  TestAsset *winner = nullptr;
  int successes = 0;
  for (const Rc<TestAsset> &r : results) {
    if (!r) continue;
    ++successes;
    if (!winner)
      winner = r.get();
    else
      CHECK(r.get() == winner);
  }
  CHECK(successes >= 1);
  CHECK(mgr.cachedCount() == 1);
}

void drainUntilFinished(TestManager &mgr, const Rc<TestAsset> &asset) {
  for (int i = 0; i < 200 && !asset->isFinished(); ++i) {
    mgr.update();
    std::this_thread::sleep_for(std::chrono::milliseconds(5));
  }
}

void testAsyncRoundTrip() {
  tf::Executor exec(2);
  TestManager mgr{exec};

  const Rc<TestAsset> a = mgr.createAsync("async1");
  CHECK(a != nullptr);

  drainUntilFinished(mgr, a); // #3/#6: nothing finalizes an async load except update()
  CHECK(a->state() == AssetState::Ready);
  CHECK(mgr.find("async1").get() == a.get());
}

void testAsyncFailureNotCached() {
  tf::Executor exec(2);
  TestManager mgr{exec};

  const Rc<TestAsset> a = mgr.createAsync("fail_async");
  drainUntilFinished(mgr, a);

  CHECK(a->state() == AssetState::Error);
  CHECK(mgr.find("fail_async") == nullptr); // #7 for the async path too
}

void testAsyncManyDoNotUseAfterMove() {
  // #8: the old double-std::forward capture was a use-after-move risk for by-value loader
  // arguments. TestLoader takes none, so this instead stresses the capture/dispatch path
  // itself under TSan by firing many concurrent async loads with distinct keys.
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

  for (const Rc<TestAsset> &a : assets)
    CHECK(a->state() == AssetState::Ready);
  CHECK(mgr.cachedCount() == static_cast<usize>(kCount));
}
} // namespace

int main() {
  testBasicCaching();
  testFailureNotCached();
  testUnload();
  testUnloadByRcDoesNotEvictNewerEntry();
  testPrune();
  testConcurrentGetOrCreateSameKey();
  testAsyncRoundTrip();
  testAsyncFailureNotCached();
  testAsyncManyDoNotUseAfterMove();

  if (gFailures == 0) {
    std::cout << "All AssetManager tests passed.\n";
    return 0;
  }

  std::cerr << gFailures << " AssetManager test(s) failed.\n";
  return 1;
}
