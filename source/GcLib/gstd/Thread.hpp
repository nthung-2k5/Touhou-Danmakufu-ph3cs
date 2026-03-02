#pragma once

#include "../pch.h"

namespace gstd {
	//****************************************************************************
	//Thread
	//  Uses std::jthread (C++20) for cooperative cancellation.
	//  Subclasses override _Run(); check GetStatus() == REQUEST_STOP to yield.
	//****************************************************************************
	class Thread {
	public:
		enum Status {
			RUN,
			STOP,
			REQUEST_STOP,
		};
	protected:
		std::jthread jthread_;
		std::atomic<Status> status_{ STOP };

		virtual void _Run() = 0;
	public:
		Thread() = default;
		virtual ~Thread();

		virtual void Start();
		virtual void Stop();
		bool IsStop();

		// Timed join — returns WAIT_OBJECT_0 or WAIT_TIMEOUT (Win32 constants).
		// mills == INFINITE (default) waits unconditionally.
		DWORD Join(DWORD mills = INFINITE);

		Status GetStatus() { return status_.load(); }
	};

	//****************************************************************************
	//CriticalSection
	//  Backed by std::recursive_mutex; keeps Enter/Leave API for compat.
	//****************************************************************************
	class CriticalSection {
		std::recursive_mutex mtx_;
	public:
		CriticalSection() = default;
		~CriticalSection() = default;

		void Enter() { mtx_.lock(); }
		void Leave() { mtx_.unlock(); }
	};

	//****************************************************************************
	//Lock
	//	RAII scope guard over CriticalSection
	//****************************************************************************
	class Lock {
	protected:
		CriticalSection* cs_;
	public:
		Lock(CriticalSection& cs) { cs_ = &cs; cs_->Enter(); }
		Lock(CriticalSection* cs) { cs_ = cs; cs_->Enter(); }
		virtual ~Lock() { cs_->Leave(); }
	};

	//****************************************************************************
	//StaticLock
	//	Basic mutex locking
	//****************************************************************************
	class StaticLock {
	protected:
		static std::recursive_mutex* mtx_;
	public:
		StaticLock();
		~StaticLock();
	};

	//****************************************************************************
	//ThreadSignal
	//  Condition-variable based event signal.
	//  Supports manual-reset (stays signalled until explicitly cleared) and
	//  auto-reset (clears after one waiter is released) semantics.
	//****************************************************************************
	class ThreadSignal {
		std::mutex mtx_;
		std::condition_variable cv_;
		bool signaled_{ false };
		bool manualReset_;
	public:
		ThreadSignal(bool bManualReset = false);
		virtual ~ThreadSignal() = default;

		// Returns WAIT_OBJECT_0 if signalled, WAIT_TIMEOUT if timed out.
		DWORD Wait(int mills = INFINITE);
		void SetSignal(bool bOn = true);
	};
}