#include "source/GcLib/pch.h"

#include "Thread.hpp"
#include "GstdUtility.hpp"

using namespace gstd;

//*******************************************************************
//Thread
//*******************************************************************
Thread::~Thread() {
	this->Stop();
	this->Join();
}

void Thread::Start() {
	if (status_ != STOP) {
		this->Stop();
		this->Join();
	}
	jthread_ = std::jthread([this](std::stop_token st) {
		status_ = RUN;
		try {
			_Run();
		}
		catch (...) {
			// Errors unhandled (preserves original behaviour)
		}
		status_ = STOP;
	});
}

void Thread::Stop() {
	if (status_ == RUN) {
		status_ = REQUEST_STOP;
		jthread_.request_stop();   // sets jthread stop_token for new-style subclasses
	}
}

bool Thread::IsStop() {
	return !jthread_.joinable() || status_ == STOP;
}

DWORD Thread::Join(DWORD mills) {
	if (!jthread_.joinable())
		return WAIT_OBJECT_0;

	// Use the native Win32 handle for timed wait, then hand ownership back to jthread.
	HANDLE h = jthread_.native_handle();
	DWORD res = ::WaitForSingleObject(h, mills);
	if (res != WAIT_TIMEOUT) {
		jthread_.join();   // marks jthread as no longer joinable
	}
	return res;
}

//*******************************************************************
//StaticLock
//*******************************************************************
std::recursive_mutex* StaticLock::mtx_ = nullptr;

StaticLock::StaticLock() {
	if (mtx_ == nullptr)
		mtx_ = new std::recursive_mutex();
	mtx_->lock();
}
StaticLock::~StaticLock() {
	mtx_->unlock();
}

//*******************************************************************
//ThreadSignal
//*******************************************************************
ThreadSignal::ThreadSignal(bool bManualReset)
	: manualReset_(bManualReset) {}

DWORD ThreadSignal::Wait(int mills) {
	std::unique_lock<std::mutex> lock(mtx_);
	bool signalled;
	if (mills == INFINITE) {
		cv_.wait(lock, [this] { return signaled_; });
		signalled = true;
	}
	else {
		signalled = cv_.wait_for(lock, std::chrono::milliseconds(mills),
			[this] { return signaled_; });
	}
	if (signalled && !manualReset_)
		signaled_ = false;   // auto-reset: consumed by this waiter
	return signalled ? WAIT_OBJECT_0 : WAIT_TIMEOUT;
}

void ThreadSignal::SetSignal(bool bOn) {
	{
		std::lock_guard<std::mutex> lock(mtx_);
		signaled_ = bOn;
	}
	if (bOn)
		cv_.notify_all();
}
