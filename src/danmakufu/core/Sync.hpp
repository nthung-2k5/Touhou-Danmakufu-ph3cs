#pragma once

#include "danmakufu/core/Std.hpp"

#include <atomic>
#include <mutex>

namespace danmakufu {
using AtomicBool = std::atomic<bool>;
using AtomicI32 = std::atomic<int32_t>;
using AtomicU32 = std::atomic<uint32_t>;
using AtomicI64 = std::atomic<int64_t>;
using AtomicU64 = std::atomic<uint64_t>;
using AtomicISize = std::atomic<std::ptrdiff_t>;
using AtomicUSize = std::atomic<std::size_t>;
using AtomicF32 = std::atomic<float>;
using AtomicF64 = std::atomic<double>;

// Mutex is NON-recursive (std::mutex), like Rust's Mutex<T>. Re-locking it on the same thread (e.g. a helper that
// re-enters a public method that also locks) is a self-deadlock, not a no-op: do not assume recursive acquire is safe
// anywhere in this codebase.
using Mutex = std::mutex;
using Lock = std::scoped_lock<Mutex>;
} // namespace danmakufu
