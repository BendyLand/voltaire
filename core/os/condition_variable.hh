/**************************************************************************/
/*  condition_variable.hh                                                 */
/**************************************************************************/
/*                         This file is part of:                          */
/*                            VOLTAIRE ENGINE                             */
/*                https://github.com/BendyLand/Voltaire                   */
/**************************************************************************/
/* Copyright (c) 2026-present Bland Logic LLC.                            */
/* Copyright (c) 2014-2026 Godot Engine contributors (see AUTHORS.md).    */
/* Copyright (c) 2007-2014 Juan Linietsky, Ariel Manzur.                  */
/*                                                                        */
/* Permission is hereby granted, free of charge, to any person obtaining  */
/* a copy of this software and associated documentation files (the        */
/* "Software"), to deal in the Software without restriction, including    */
/* without limitation the rights to use, copy, modify, merge, publish,    */
/* distribute, sublicense, and/or sell copies of the Software, and to     */
/* permit persons to whom the Software is furnished to do so, subject to  */
/* the following conditions:                                              */
/*                                                                        */
/* The above copyright notice and this permission notice shall be         */
/* included in all copies or substantial portions of the Software.        */
/*                                                                        */
/* THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND,        */
/* EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF     */
/* MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. */
/* IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY   */
/* CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT,   */
/* TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE      */
/* SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.                 */
/**************************************************************************/

#pragma once

#include "core/os/mutex.hh"
#include "core/typedefs.hh"

// ---------------------------------------------------------------------------
// SafeBinaryMutex & ConditionVariable
// ---------------------------------------------------------------------------

#if defined(UNIX_ENABLED)

template <int Tag>
class SafeBinaryMutex {
	friend class MutexLock<SafeBinaryMutex<Tag>>;

public:
	struct TLSData {
		uint32_t count = 0;
	};
	static TLSData make_tls_data(SafeBinaryMutex<Tag> &) { return TLSData{ 0 }; }

private:
#ifdef THREADS_ENABLED
	mutable pthread_mutex_t mutex = PTHREAD_MUTEX_INITIALIZER;
#endif
	static thread_local TLSData tls_data;

public:
	_ALWAYS_INLINE_ void lock() const {
#ifdef THREADS_ENABLED
		if (++tls_data.count == 1) {
			pthread_mutex_lock(&mutex);
		}
#endif
	}

	_ALWAYS_INLINE_ void unlock() const {
#ifdef THREADS_ENABLED
		DEV_ASSERT(tls_data.count);
		if (--tls_data.count == 0) {
			pthread_mutex_unlock(&mutex);
		}
#endif
	}

#ifdef THREADS_ENABLED
	_ALWAYS_INLINE_ pthread_mutex_t *_get_pthread_mutex() const {
		return &mutex;
	}

	_ALWAYS_INLINE_ SafeBinaryMutex() {}

	_ALWAYS_INLINE_ ~SafeBinaryMutex() {
		DEV_ASSERT(!tls_data.count);
		pthread_mutex_destroy(&mutex);
	}
#endif
};

class ConditionVariable {
#ifdef THREADS_ENABLED
	mutable pthread_cond_t condition = PTHREAD_COND_INITIALIZER;
#endif

public:
#ifdef THREADS_ENABLED
	ConditionVariable() = default;
	~ConditionVariable() { pthread_cond_destroy(&condition); }
	ConditionVariable(const ConditionVariable &) = delete;
	ConditionVariable &operator=(const ConditionVariable &) = delete;
#endif

	template <typename BinaryMutexT>
	_ALWAYS_INLINE_ void wait(const MutexLock<BinaryMutexT> &p_lock) const {
#ifdef THREADS_ENABLED
		pthread_cond_wait(&condition, p_lock._get_mutex()._get_pthread_mutex());
#endif
	}

	template <int Tag>
	_ALWAYS_INLINE_ void wait(const MutexLock<SafeBinaryMutex<Tag>> &p_lock) const {
#ifdef THREADS_ENABLED
		pthread_cond_wait(&condition, p_lock._get_mutex()._get_pthread_mutex());
#endif
	}

	_ALWAYS_INLINE_ void notify_one() const {
#ifdef THREADS_ENABLED
		pthread_cond_signal(&condition);
#endif
	}

	_ALWAYS_INLINE_ void notify_all() const {
#ifdef THREADS_ENABLED
		pthread_cond_broadcast(&condition);
#endif
	}
};

#else // !UNIX_ENABLED

#ifdef THREADS_ENABLED
VLTR_CLANG_WARNING_PUSH_AND_IGNORE("-Wundefined-var-template")
VLTR_CLANG_WARNING_POP
#endif

template <int Tag>
class SafeBinaryMutex {
	friend class MutexLock<SafeBinaryMutex<Tag>>;

#ifdef THREADS_ENABLED
	using StdMutexType = THREADING_NAMESPACE::mutex;
	mutable THREADING_NAMESPACE::mutex mutex;
#endif

#ifdef THREADS_ENABLED
	using TLSData = std::pair<THREADING_NAMESPACE::unique_lock<THREADING_NAMESPACE::mutex>, uint32_t>;
	static TLSData make_tls_data(SafeBinaryMutex<Tag> &p_mutex) {
		return TLSData(THREADING_NAMESPACE::unique_lock<THREADING_NAMESPACE::mutex>(p_mutex.mutex, THREADING_NAMESPACE::defer_lock), 0);
	}
#else
	using TLSData = uint32_t;
	static TLSData make_tls_data(SafeBinaryMutex<Tag> &) { return 0; }
#endif
	static thread_local TLSData tls_data;

public:
	_ALWAYS_INLINE_ void lock() const {
#ifdef THREADS_ENABLED
		if (++tls_data.second == 1) {
			tls_data.first.lock();
		}
#endif
	}

	_ALWAYS_INLINE_ void unlock() const {
#ifdef THREADS_ENABLED
		DEV_ASSERT(tls_data.second);
		if (--tls_data.second == 0) {
			tls_data.first.unlock();
		}
#endif
	}

#ifdef THREADS_ENABLED
	_ALWAYS_INLINE_ THREADING_NAMESPACE::unique_lock<THREADING_NAMESPACE::mutex> &_get_lock() const {
		return const_cast<THREADING_NAMESPACE::unique_lock<THREADING_NAMESPACE::mutex> &>(tls_data.first);
	}

	_ALWAYS_INLINE_ SafeBinaryMutex() {}

	_ALWAYS_INLINE_ ~SafeBinaryMutex() {
		DEV_ASSERT(!tls_data.second);
	}
#endif
};

template <int Tag>
class MutexLock<SafeBinaryMutex<Tag>> {

#ifdef THREADS_ENABLED
	const SafeBinaryMutex<Tag> &mutex;

public:
	explicit MutexLock(const SafeBinaryMutex<Tag> &p_mutex) :
			mutex(p_mutex) {
		mutex.lock();
	}

	~MutexLock() {
		mutex.unlock();
	}

	_ALWAYS_INLINE_ void temp_relock() const {
		mutex.lock();
	}

	_ALWAYS_INLINE_ void temp_unlock() const {
		mutex.unlock();
	}

	_ALWAYS_INLINE_ const SafeBinaryMutex<Tag> &_get_mutex() const {
		return mutex;
	}
#else
public:
	MutexLock(const SafeBinaryMutex<Tag> &p_mutex) {}

	void temp_relock() const {}
	void temp_unlock() const {}
#endif
};

#ifdef THREADS_ENABLED
#ifdef MINGW_ENABLED
#define MINGW_STDTHREAD_REDUNDANCY_WARNING
#include <thirdparty/mingw-std-threads/mingw.condition_variable.h>
#define THREADING_NAMESPACE mingw_stdthread
#else
#include <condition_variable>
#define THREADING_NAMESPACE std
#endif
#endif // THREADS_ENABLED

class ConditionVariable {
#ifdef THREADS_ENABLED
	mutable THREADING_NAMESPACE::condition_variable condition;
#endif

public:
	template <typename BinaryMutexT>
	_ALWAYS_INLINE_ void wait(const MutexLock<BinaryMutexT> &p_lock) const {
#ifdef THREADS_ENABLED
		condition.wait(p_lock._get_lock());
#endif
	}

	template <int Tag>
	_ALWAYS_INLINE_ void wait(const MutexLock<SafeBinaryMutex<Tag>> &p_lock) const {
#ifdef THREADS_ENABLED
		condition.wait(p_lock._get_mutex()._get_lock());
#endif
	}

	_ALWAYS_INLINE_ void notify_one() const {
#ifdef THREADS_ENABLED
		condition.notify_one();
#endif
	}

	_ALWAYS_INLINE_ void notify_all() const {
#ifdef THREADS_ENABLED
		condition.notify_all();
#endif
	}
};

#endif // UNIX_ENABLED
