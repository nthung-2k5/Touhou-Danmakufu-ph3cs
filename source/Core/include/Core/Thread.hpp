#pragma once
#include "Std.hpp"

namespace danmakufu {
//****************************************************************************
// WorkerThread
//  Uses std::jthread (C++20) for cooperative cancellation.
//  Subclasses override run(); check GetStatus() == REQUEST_STOP to yield.
//****************************************************************************
class WorkerThread {
public:
  enum class Status : u8 {
    RUN,
    STOP,
    REQUEST_STOP,
  };

protected:
  std::jthread mThread;
  std::atomic<Status> mStatus{Status::STOP};

  Mutex mJoinMutex;
  std::condition_variable joinCv;
  bool mFinished{true};

  virtual void run(std::stop_token token) = 0;

public:
  WorkerThread() = default;

  virtual ~WorkerThread() {
    this->WorkerThread::stop();
    this->join();
  }

  virtual void start() {
    if (mStatus != Status::STOP) {
      this->stop();
      this->join();
    }
    {
      Lock lock(mJoinMutex);
      mFinished = false;
    }
    mThread = std::jthread([this](const std::stop_token &st) {
      mStatus = Status::RUN;
      try {
        run(st);
      } catch (...) {
        // Errors unhandled (preserves original behavior)
      }
      mStatus = Status::STOP;
      {
        Lock lock(mJoinMutex);
        mFinished = true;
      }
      joinCv.notify_all();
    });
  }

  virtual void stop() {
    if (mStatus == Status::RUN) {
      mStatus = Status::REQUEST_STOP;
      mThread.request_stop(); // sets jthread stop_token for new-style subclasses
    }
  }

  bool isStopped() const { return !mThread.joinable() || mStatus == Status::STOP; }

  // Timed join — returns true or false (timeout).
  // mills == 0 (default) waits unconditionally.
  bool join(const uint32_t mills = 0) {
    if (!mThread.joinable()) return true;

    std::unique_lock lock(mJoinMutex);
    if (mills == 0) {
      joinCv.wait(lock, [this] { return mFinished; });
      if (mThread.joinable()) mThread.join();
      return true;
    }

    if (joinCv.wait_for(lock, std::chrono::milliseconds(mills), [this] { return mFinished; })) {
      if (mThread.joinable()) mThread.join();
      return true;
    }

    return false;
  }

  Status getStatus() const { return mStatus.load(std::memory_order_acquire); }
};

//****************************************************************************
// StaticLock
//	Basic mutex locking
//****************************************************************************
class StaticLock {
protected:
  static inline Mutex *mutex{nullptr};

public:
  StaticLock() {
    if (mutex == nullptr) mutex = new Mutex;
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
  Mutex mMutex;
  std::condition_variable cv;
  bool mSignaled{false};
  bool manualReset;

public:
  explicit ThreadSignal(const bool manualReset = false) : manualReset(manualReset) {}

  virtual ~ThreadSignal() = default;

  // Returns true if signaled, false if timed out.
  bool wait(const int mills = 0) {
    std::unique_lock lock(mMutex);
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
      Lock lock(mMutex);
      mSignaled = on;
    }
    if (on) cv.notify_all();
  }
};
} // namespace danmakufu
