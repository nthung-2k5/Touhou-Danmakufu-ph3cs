#pragma once
#include "Std.hpp"

namespace danmakufu {
//****************************************************************************
// Thread
//  Uses std::jthread (C++20) for cooperative cancellation.
//  Subclasses override run(); check GetStatus() == REQUEST_STOP to yield.
//****************************************************************************
class Thread {
public:
  enum class Status : u8 {
    RUN,
    STOP,
    REQUEST_STOP,
  };

protected:
  std::jthread thread;
  std::atomic<Status> status{Status::STOP};

  std::mutex joinMutex;
  std::condition_variable joinCv;
  bool finished{true};

  virtual void run(std::stop_token token) = 0;

public:
  Thread() = default;
  virtual ~Thread() {
    this->Thread::stop();
    this->join();
  }

  virtual void start() {
    if (status != Status::STOP) {
      this->stop();
      this->join();
    }
    {
      std::lock_guard lock(joinMutex);
      finished = false;
    }
    thread = std::jthread([this](const std::stop_token &st) {
      status = Status::RUN;
      try {
        run(st);
      } catch (...) {
        // Errors unhandled (preserves original behavior)
      }
      status = Status::STOP;
      {
        std::lock_guard lock(joinMutex);
        finished = true;
      }
      joinCv.notify_all();
    });
  }

  virtual void stop() {
    if (status == Status::RUN) {
      status = Status::REQUEST_STOP;
      thread.request_stop(); // sets jthread stop_token for new-style subclasses
    }
  }

  bool isStopped() const { return !thread.joinable() || status == Status::STOP; }

  // Timed join — returns true or false (timeout).
  // mills == 0 (default) waits unconditionally.
  bool join(const uint32_t mills = 0) {
    if (!thread.joinable()) return true;

    std::unique_lock lock(joinMutex);
    if (mills == 0) {
      joinCv.wait(lock, [this] { return finished; });
      if (thread.joinable()) thread.join();
      return true;
    }

    if (joinCv.wait_for(lock, std::chrono::milliseconds(mills), [this] { return finished; })) {
      if (thread.joinable()) thread.join();
      return true;
    }

    return false;
  }

  Status getStatus() const { return status.load(std::memory_order_acquire); }
};

//****************************************************************************
// CriticalSection
//  Backed by std::recursive_mutex; keeps Enter/Leave API for compat.
//****************************************************************************
class CriticalSection {
  std::recursive_mutex mutex;

public:
  CriticalSection() = default;
  ~CriticalSection() = default;

  void enter() { mutex.lock(); }
  void leave() { mutex.unlock(); }
};

//****************************************************************************
// Lock
//	RAII scope guard over CriticalSection
//****************************************************************************
class Lock {
protected:
  CriticalSection *cs;

public:
  explicit Lock(CriticalSection &cs) : cs(&cs) { this->cs->enter(); }

  explicit Lock(CriticalSection *cs) : Lock(*cs) {}
  virtual ~Lock() { cs->leave(); }
};

//****************************************************************************
// StaticLock
//	Basic mutex locking
//****************************************************************************
class StaticLock {
protected:
  static inline std::recursive_mutex *mutex{nullptr};

public:
  StaticLock() {
    if (mutex == nullptr) mutex = new std::recursive_mutex();
    mutex->lock();
  }

  ~StaticLock() { mutex->unlock(); }
};

//****************************************************************************
// ThreadSignal
//  Condition-variable based event signal.
//  Supports manual-reset (stays signaled until explicitly cleared) and
//  auto-reset (clears after one waiter is released) semantics.
//****************************************************************************
class ThreadSignal {
  std::mutex mutex;
  std::condition_variable cv;
  bool mSignaled{false};
  bool manualReset;

public:
  explicit ThreadSignal(const bool manualReset = false) : manualReset(manualReset) {}
  virtual ~ThreadSignal() = default;

  // Returns true if signaled, false if timed out.
  bool wait(const int mills = 0) {
    std::unique_lock lock(mutex);
    bool signaled = false;
    if (mills == 0) {
      cv.wait(lock, [this] { return mSignaled; });
      signaled = true;
    } else {
      signaled = cv.wait_for(lock, std::chrono::milliseconds(mills), [this] { return mSignaled; });
    }
    if (signaled && !manualReset) mSignaled = false; // auto-reset: consumed by this waiter
    return signaled;
  }

  void setSignal(const bool on = true) {
    {
      std::lock_guard lock(mutex);
      mSignaled = on;
    }
    if (on) cv.notify_all();
  }
};
} // namespace danmakufu
