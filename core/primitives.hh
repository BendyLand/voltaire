/**************************************************************************/
/*  primitives.hh                                                         */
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

static_assert(__cplusplus >= 201703L, "Minimum of C++17 required.");

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <type_traits>
#include <utility>

#if defined(_WIN32)
#include <malloc.h>
#elif defined(__ANDROID__)
#include <alloca.h>
#include <malloc.h>
#elif defined(__APPLE__)
#include <alloca.h>
#ifndef PLATFORM_THREAD_OVERRIDE
#define PLATFORM_THREAD_OVERRIDE
#endif
#ifndef PTHREAD_RENAME_SELF
#define PTHREAD_RENAME_SELF
#endif
#ifndef _weakify
#define _weakify(var) __weak typeof(var) GDWeak_##var = var;
#endif
#ifndef _strongify
#define _strongify(var) \
	_Pragma("clang diagnostic push") \
			_Pragma("clang diagnostic ignored \"-Wshadow\"") \
					__strong typeof(var) var = GDWeak_##var; \
	_Pragma("clang diagnostic pop")
#endif
#elif defined(__FreeBSD__) || defined(__OpenBSD__) || defined(__NetBSD__)
#include <stdlib.h>
#ifdef __NetBSD__
#ifndef PTHREAD_NETBSD_SET_NAME
#define PTHREAD_NETBSD_SET_NAME
#endif
#else
#ifndef PTHREAD_BSD_SET_NAME
#define PTHREAD_BSD_SET_NAME
#endif
#endif
#else
#include <alloca.h>
#endif

#ifdef REAL_T_IS_DOUBLE
typedef double real_t;
#else
typedef float real_t;
#endif

#if defined(__has_feature)
#define VLTR_HAS_FEATURE(m_feature) __has_feature(m_feature)
#else
#define VLTR_HAS_FEATURE(m_feature) 0
#endif

#if defined(__has_cpp_attribute)
#define VLTR_HAS_CPP_ATTRIBUTE(m_feature) __has_cpp_attribute(m_feature)
#else
#define VLTR_HAS_CPP_ATTRIBUTE(m_feature) 0
#endif

#if (VLTR_HAS_FEATURE(address_sanitizer) || defined(__SANITIZE_ADDRESS__)) && !defined(ASAN_ENABLED)
#error Address sanitizer was enabled without defining `ASAN_ENABLED`
#endif

#if (VLTR_HAS_FEATURE(leak_sanitizer) || defined(__SANITIZE_LEAKS__)) && !defined(LSAN_ENABLED)
#error Leak sanitizer was enabled without defining `LSAN_ENABLED`
#endif

#if (VLTR_HAS_FEATURE(memory_sanitizer) || defined(__SANITIZE_MEMORY__)) && !defined(MSAN_ENABLED)
#error Memory sanitizer was enabled without defining `MSAN_ENABLED`
#endif

#if (VLTR_HAS_FEATURE(thread_sanitizer) || defined(__SANITIZE_THREAD__)) && !defined(TSAN_ENABLED)
#error Thread sanitizer was enabled without defining `TSAN_ENABLED`
#endif

#if (VLTR_HAS_FEATURE(undefined_behavior_sanitizer) || defined(__UNDEFINED_SANITIZER__)) &&        \
	!defined(UBSAN_ENABLED)
#error Undefined behavior sanitizer was enabled without defining `UBSAN_ENABLED`
#endif

// Turn argument to string constant:
// https://gcc.gnu.org/onlinedocs/cpp/Stringizing.html#Stringizing
#ifndef _STR
#define _STR(m_x) #m_x
#define _MKSTR(m_x) _STR(m_x)
#endif

// Should always inline no matter what.
#ifndef _ALWAYS_INLINE_
#if defined(__GNUC__)
#define _ALWAYS_INLINE_ __attribute__((always_inline)) inline
#elif defined(_MSC_VER)
#define _ALWAYS_INLINE_ __forceinline
#else
#define _ALWAYS_INLINE_ inline
#endif
#endif

// Should always inline, except in dev builds because it makes debugging harder,
// or `size_enabled` builds where inlining is actively avoided.
#ifndef _FORCE_INLINE_
#if defined(DEV_ENABLED) || defined(SIZE_EXTRA)
#define _FORCE_INLINE_ inline
#else
#define _FORCE_INLINE_ _ALWAYS_INLINE_
#endif
#endif

// Should never inline.
#ifndef _NO_INLINE_
#if defined(__GNUC__)
#define _NO_INLINE_ __attribute__((noinline))
#elif defined(_MSC_VER)
#define _NO_INLINE_ __declspec(noinline)
#else
#define _NO_INLINE_
#endif
#endif

// In some cases [[nodiscard]] will get false positives,
// we can prevent the warning in specific cases by preceding the call with a cast.
#ifndef _ALLOW_DISCARD_
#define _ALLOW_DISCARD_ (void)
#endif

#if VLTR_HAS_CPP_ATTRIBUTE(clang::lifetimebound)
#define _LIFETIME_BOUND_ [[clang::lifetimebound]]
#elif VLTR_HAS_CPP_ATTRIBUTE(gnu::lifetimebound)
#define _LIFETIME_BOUND_ [[gnu::lifetimebound]]
#elif VLTR_HAS_CPP_ATTRIBUTE(msvc::lifetimebound)
#define _LIFETIME_BOUND_ [[msvc::lifetimebound]]
#elif VLTR_HAS_CPP_ATTRIBUTE(lifetimebound)
#define _LIFETIME_BOUND_ [[lifetimebound]]
#else
#define _LIFETIME_BOUND_
#endif

// Make room for our constexpr's below by overriding potential system-specific macros.
#undef SIGN
#undef MIN
#undef MAX
#undef CLAMP

template <typename T> constexpr const T SIGN(const T p_value)
{
	return p_value > 0 ? +1.0f : (p_value < 0 ? -1.0f : 0.0f);
}

template <typename T, typename T2> constexpr auto MIN(const T p_left, const T2 p_right)
{
	return p_left < p_right ? p_left : p_right;
}

template <typename T, typename T2> constexpr auto MAX(const T p_left, const T2 p_right)
{
	return p_left > p_right ? p_left : p_right;
}

template <typename T, typename T2, typename T3>
constexpr auto CLAMP(const T p_value, const T2 p_min, const T3 p_max)
{
	return p_value < p_min ? p_min : (p_value > p_max ? p_max : p_value);
}

// Like std::size, but without requiring any additional includes.
template <typename T, size_t SIZE> constexpr size_t std_size(const T (&)[SIZE]) { return SIZE; }

// Generic swap template without <algorithm> / std::swap overhead.
template <typename T>
constexpr void vltr_swap(T& p_a, T& p_b) noexcept
{
	T tmp = static_cast<T&&>(p_a);
	p_a = static_cast<T&&>(p_b);
	p_b = static_cast<T&&>(tmp);
}

#ifndef SWAP
#define SWAP(m_x, m_y) vltr_swap((m_x), (m_y))
#endif // SWAP

// ---------------------------------------------------------------------------
// Lightweight C-Style Atomic, FixedArray & Non-Recursive FlatTuple Primitives
// ---------------------------------------------------------------------------

#if defined(__GNUC__) || defined(__clang__)

enum AtomicMemoryOrder : int
{
	ATOMIC_MEM_RELAXED = __ATOMIC_RELAXED,
	ATOMIC_MEM_ACQUIRE = __ATOMIC_ACQUIRE,
	ATOMIC_MEM_RELEASE = __ATOMIC_RELEASE,
	ATOMIC_MEM_ACQ_REL = __ATOMIC_ACQ_REL,
	ATOMIC_MEM_SEQ_CST = __ATOMIC_SEQ_CST,
};

inline void atomic_thread_fence_acquire() noexcept { __atomic_thread_fence(__ATOMIC_ACQUIRE); }
inline void atomic_thread_fence_release() noexcept { __atomic_thread_fence(__ATOMIC_RELEASE); }
inline void atomic_signal_fence_acquire() noexcept { __atomic_signal_fence(__ATOMIC_ACQUIRE); }
inline void atomic_signal_fence_release() noexcept { __atomic_signal_fence(__ATOMIC_RELEASE); }

template <typename T>
struct Atomic
{
	static_assert(std::is_trivially_copyable_v<T>, "Atomic<T> requires trivially copyable T.");
	T _val;

	constexpr Atomic() noexcept : _val{} {}
	constexpr Atomic(T p_val) noexcept : _val(p_val) {}
	Atomic(const Atomic&) = delete;
	Atomic& operator=(const Atomic&) = delete;

	static constexpr int _fail_order(int p_order) noexcept
	{
		return (p_order == __ATOMIC_ACQ_REL || p_order == __ATOMIC_RELEASE) ? __ATOMIC_ACQUIRE : p_order;
	}

	__attribute__((always_inline)) T load(int p_order = __ATOMIC_SEQ_CST) const noexcept
	{
		T out;
		__atomic_load(&_val, &out, p_order);
		return out;
	}

	__attribute__((always_inline)) void store(T p_val, int p_order = __ATOMIC_SEQ_CST) noexcept
	{
		__atomic_store(&_val, &p_val, p_order);
	}

	__attribute__((always_inline)) T exchange(T p_val, int p_order = __ATOMIC_SEQ_CST) noexcept
	{
		T out;
		__atomic_exchange(&_val, &p_val, &out, p_order);
		return out;
	}

	__attribute__((always_inline)) bool compare_exchange_weak(
		T& p_expected, T p_desired, int p_success = __ATOMIC_SEQ_CST, int p_failure = -1) noexcept
	{
		const int fail = (p_failure < 0) ? _fail_order(p_success) : _fail_order(p_failure);
		return __atomic_compare_exchange(&_val, &p_expected, &p_desired, true, p_success, fail);
	}

	__attribute__((always_inline)) bool compare_exchange_strong(
		T& p_expected, T p_desired, int p_success = __ATOMIC_SEQ_CST, int p_failure = -1) noexcept
	{
		const int fail = (p_failure < 0) ? _fail_order(p_success) : _fail_order(p_failure);
		return __atomic_compare_exchange(&_val, &p_expected, &p_desired, false, p_success, fail);
	}

	__attribute__((always_inline)) T fetch_add(T p_val, int p_order = __ATOMIC_SEQ_CST) noexcept
	{
		return __atomic_fetch_add(&_val, p_val, p_order);
	}

	__attribute__((always_inline)) T fetch_sub(T p_val, int p_order = __ATOMIC_SEQ_CST) noexcept
	{
		return __atomic_fetch_sub(&_val, p_val, p_order);
	}

	__attribute__((always_inline)) T fetch_or(T p_val, int p_order = __ATOMIC_SEQ_CST) noexcept
	{
		return __atomic_fetch_or(&_val, p_val, p_order);
	}

	__attribute__((always_inline)) T fetch_and(T p_val, int p_order = __ATOMIC_SEQ_CST) noexcept
	{
		return __atomic_fetch_and(&_val, p_val, p_order);
	}

	__attribute__((always_inline)) T fetch_xor(T p_val, int p_order = __ATOMIC_SEQ_CST) noexcept
	{
		return __atomic_fetch_xor(&_val, p_val, p_order);
	}

	__attribute__((always_inline)) operator T() const noexcept { return load(); }
	__attribute__((always_inline)) T operator=(T p_val) noexcept { store(p_val); return p_val; }
	__attribute__((always_inline)) T operator++() noexcept { return __atomic_add_fetch(&_val, 1, __ATOMIC_SEQ_CST); }
	__attribute__((always_inline)) T operator++(int) noexcept { return __atomic_fetch_add(&_val, 1, __ATOMIC_SEQ_CST); }
	__attribute__((always_inline)) T operator--() noexcept { return __atomic_sub_fetch(&_val, 1, __ATOMIC_SEQ_CST); }
	__attribute__((always_inline)) T operator--(int) noexcept { return __atomic_fetch_sub(&_val, 1, __ATOMIC_SEQ_CST); }
	__attribute__((always_inline)) T operator+=(T p_val) noexcept { return __atomic_add_fetch(&_val, p_val, __ATOMIC_SEQ_CST); }
	__attribute__((always_inline)) T operator-=(T p_val) noexcept { return __atomic_sub_fetch(&_val, p_val, __ATOMIC_SEQ_CST); }
	__attribute__((always_inline)) T operator|=(T p_val) noexcept { return __atomic_or_fetch(&_val, p_val, __ATOMIC_SEQ_CST); }
	__attribute__((always_inline)) T operator&=(T p_val) noexcept { return __atomic_and_fetch(&_val, p_val, __ATOMIC_SEQ_CST); }
};

using AtomicBool = Atomic<bool>;

#else // MSVC / non-GNU fallback

#include <atomic>

enum AtomicMemoryOrder : int
{
	ATOMIC_MEM_RELAXED = static_cast<int>(std::memory_order_relaxed),
	ATOMIC_MEM_ACQUIRE = static_cast<int>(std::memory_order_acquire),
	ATOMIC_MEM_RELEASE = static_cast<int>(std::memory_order_release),
	ATOMIC_MEM_ACQ_REL = static_cast<int>(std::memory_order_acq_rel),
	ATOMIC_MEM_SEQ_CST = static_cast<int>(std::memory_order_seq_cst),
};

inline void atomic_thread_fence_acquire() noexcept { std::atomic_thread_fence(std::memory_order_acquire); }
inline void atomic_thread_fence_release() noexcept { std::atomic_thread_fence(std::memory_order_release); }
inline void atomic_signal_fence_acquire() noexcept { std::atomic_signal_fence(std::memory_order_acquire); }
inline void atomic_signal_fence_release() noexcept { std::atomic_signal_fence(std::memory_order_release); }

template <typename T>
struct Atomic
{
	std::atomic<T> _val;
	constexpr Atomic() noexcept : _val{} {}
	constexpr Atomic(T p_val) noexcept : _val(p_val) {}
	Atomic(const Atomic&) = delete;
	Atomic& operator=(const Atomic&) = delete;
	T load(int p_order = ATOMIC_MEM_SEQ_CST) const noexcept { return _val.load(static_cast<std::memory_order>(p_order)); }
	void store(T p_val, int p_order = ATOMIC_MEM_SEQ_CST) noexcept { _val.store(p_val, static_cast<std::memory_order>(p_order)); }
	T exchange(T p_val, int p_order = ATOMIC_MEM_SEQ_CST) noexcept { return _val.exchange(p_val, static_cast<std::memory_order>(p_order)); }
	bool compare_exchange_weak(T& p_exp, T p_des, int p_succ = ATOMIC_MEM_SEQ_CST, int p_fail = -1) noexcept {
		if (p_fail < 0) return _val.compare_exchange_weak(p_exp, p_des, static_cast<std::memory_order>(p_succ));
		return _val.compare_exchange_weak(p_exp, p_des, static_cast<std::memory_order>(p_succ), static_cast<std::memory_order>(p_fail));
	}
	bool compare_exchange_strong(T& p_exp, T p_des, int p_succ = ATOMIC_MEM_SEQ_CST, int p_fail = -1) noexcept {
		if (p_fail < 0) return _val.compare_exchange_strong(p_exp, p_des, static_cast<std::memory_order>(p_succ));
		return _val.compare_exchange_strong(p_exp, p_des, static_cast<std::memory_order>(p_succ), static_cast<std::memory_order>(p_fail));
	}
	T fetch_add(T p_val, int p_order = ATOMIC_MEM_SEQ_CST) noexcept { return _val.fetch_add(p_val, static_cast<std::memory_order>(p_order)); }
	T fetch_sub(T p_val, int p_order = ATOMIC_MEM_SEQ_CST) noexcept { return _val.fetch_sub(p_val, static_cast<std::memory_order>(p_order)); }
	T fetch_or(T p_val, int p_order = ATOMIC_MEM_SEQ_CST) noexcept { return _val.fetch_or(p_val, static_cast<std::memory_order>(p_order)); }
	T fetch_and(T p_val, int p_order = ATOMIC_MEM_SEQ_CST) noexcept { return _val.fetch_and(p_val, static_cast<std::memory_order>(p_order)); }
	T fetch_xor(T p_val, int p_order = ATOMIC_MEM_SEQ_CST) noexcept { return _val.fetch_xor(p_val, static_cast<std::memory_order>(p_order)); }
	operator T() const noexcept { return _val.load(); }
	T operator=(T p_val) noexcept { _val.store(p_val); return p_val; }
	T operator++() noexcept { return ++_val; }
	T operator++(int) noexcept { return _val++; }
	T operator--() noexcept { return --_val; }
	T operator--(int) noexcept { return _val--; }
	T operator+=(T p_val) noexcept { return _val += p_val; }
	T operator-=(T p_val) noexcept { return _val -= p_val; }
	T operator|=(T p_val) noexcept { return _val |= p_val; }
	T operator&=(T p_val) noexcept { return _val &= p_val; }
};

using AtomicBool = Atomic<bool>;

#endif

// Plain C-style fixed-size aggregate array (drop-in replacement for std::array<T, N>).
template <typename T, size_t N>
struct FixedArray
{
	T elems[N > 0 ? N : 1];

	constexpr T& operator[](size_t p_idx) noexcept { return elems[p_idx]; }
	constexpr const T& operator[](size_t p_idx) const noexcept { return elems[p_idx]; }
	constexpr T* data() noexcept { return elems; }
	constexpr const T* data() const noexcept { return elems; }
	constexpr size_t size() const noexcept { return N; }
	constexpr bool empty() const noexcept { return N == 0; }
	constexpr T* begin() noexcept { return elems; }
	constexpr T* end() noexcept { return elems + N; }
	constexpr const T* begin() const noexcept { return elems; }
	constexpr const T* end() const noexcept { return elems + N; }

	constexpr void fill(const T& p_val)
	{
		for (size_t i = 0; i < N; ++i) {
			elems[i] = p_val;
		}
	}

	constexpr bool operator==(const FixedArray& p_other) const
	{
		for (size_t i = 0; i < N; ++i) {
			if (!(elems[i] == p_other.elems[i])) {
				return false;
			}
		}
		return true;
	}

	constexpr bool operator!=(const FixedArray& p_other) const { return !(*this == p_other); }

	constexpr bool operator<(const FixedArray& p_other) const
	{
		for (size_t i = 0; i < N; ++i) {
			if (elems[i] < p_other.elems[i]) {
				return true;
			}
			if (p_other.elems[i] < elems[i]) {
				return false;
			}
		}
		return false;
	}
};

// O(1)-depth non-recursive flat tuple (replaces recursive std::tuple + std::get<I>).
template <size_t I, typename T>
struct _FlatTupleLeaf
{
	T value{};
	constexpr _FlatTupleLeaf() = default;
	template <typename U>
	constexpr explicit _FlatTupleLeaf(U&& p_val) : value(static_cast<U&&>(p_val)) {}
};

template <typename Seq, typename... Ts>
struct _FlatTupleImpl;

template <size_t... Is, typename... Ts>
struct _FlatTupleImpl<std::index_sequence<Is...>, Ts...> : _FlatTupleLeaf<Is, Ts>...
{
	constexpr _FlatTupleImpl() = default;

	template <typename... Us,
		typename = std::enable_if_t<sizeof...(Us) == sizeof...(Ts) && (sizeof...(Ts) >= 1) &&
			!(sizeof...(Us) == 1 && (std::is_same_v<std::decay_t<Us>, _FlatTupleImpl> && ...))>>
	constexpr _FlatTupleImpl(Us&&... p_args) : _FlatTupleLeaf<Is, Ts>(static_cast<Us&&>(p_args))... {}

	constexpr bool _eq(const _FlatTupleImpl& p_other) const
	{
		return ((static_cast<const _FlatTupleLeaf<Is, Ts>&>(*this).value ==
				 static_cast<const _FlatTupleLeaf<Is, Ts>&>(p_other).value) && ...);
	}

	constexpr bool _lt(const _FlatTupleImpl& p_other) const
	{
		int cmp = 0;
		(void)(((static_cast<const _FlatTupleLeaf<Is, Ts>&>(*this).value <
					static_cast<const _FlatTupleLeaf<Is, Ts>&>(p_other).value)
					? (cmp = -1, true)
					: ((static_cast<const _FlatTupleLeaf<Is, Ts>&>(p_other).value <
						   static_cast<const _FlatTupleLeaf<Is, Ts>&>(*this).value)
							  ? (cmp = 1, true)
							  : false)) || ...);
		return cmp < 0;
	}
};

template <typename... Ts>
struct FlatTuple : _FlatTupleImpl<std::make_index_sequence<sizeof...(Ts)>, Ts...>
{
	using _Base = _FlatTupleImpl<std::make_index_sequence<sizeof...(Ts)>, Ts...>;

	constexpr FlatTuple() = default;
	constexpr FlatTuple(const FlatTuple&) = default;
	constexpr FlatTuple(FlatTuple&&) = default;
	constexpr FlatTuple& operator=(const FlatTuple&) = default;
	constexpr FlatTuple& operator=(FlatTuple&&) = default;

	template <int D = 0,
		typename = std::enable_if_t<(D == 0) && (sizeof...(Ts) >= 1) &&
			(std::is_copy_constructible_v<Ts> && ...)>>
	constexpr FlatTuple(const Ts&... p_args) : _Base(p_args...) {}

	template <typename... Us,
		typename = std::enable_if_t<sizeof...(Us) == sizeof...(Ts) && (sizeof...(Ts) >= 1) &&
			!(sizeof...(Us) == 1 && (std::is_same_v<std::decay_t<Us>, FlatTuple> && ...)) &&
			!(std::is_same_v<const Ts&, Us&&> && ...)>>
	constexpr FlatTuple(Us&&... p_args) : _Base(static_cast<Us&&>(p_args)...) {}

	constexpr bool operator==(const FlatTuple& p_other) const { return this->_eq(p_other); }
	constexpr bool operator!=(const FlatTuple& p_other) const { return !this->_eq(p_other); }
	constexpr bool operator<(const FlatTuple& p_other) const { return this->_lt(p_other); }
	constexpr bool operator>(const FlatTuple& p_other) const { return p_other._lt(*this); }
	constexpr bool operator<=(const FlatTuple& p_other) const { return !p_other._lt(*this); }
	constexpr bool operator>=(const FlatTuple& p_other) const { return !this->_lt(p_other); }
};

template <size_t I, typename T>
constexpr T& _flat_tuple_get_leaf(_FlatTupleLeaf<I, T>& p_leaf) noexcept { return p_leaf.value; }

template <size_t I, typename T>
constexpr const T& _flat_tuple_get_leaf(const _FlatTupleLeaf<I, T>& p_leaf) noexcept { return p_leaf.value; }

template <size_t I, typename T>
constexpr T&& _flat_tuple_get_leaf(_FlatTupleLeaf<I, T>&& p_leaf) noexcept { return static_cast<T&&>(p_leaf.value); }

template <size_t I, typename... Ts>
constexpr decltype(auto) tuple_get(FlatTuple<Ts...>& p_tuple) noexcept { return _flat_tuple_get_leaf<I>(p_tuple); }

template <size_t I, typename... Ts>
constexpr decltype(auto) tuple_get(const FlatTuple<Ts...>& p_tuple) noexcept { return _flat_tuple_get_leaf<I>(p_tuple); }

template <size_t I, typename... Ts>
constexpr decltype(auto) tuple_get(FlatTuple<Ts...>&& p_tuple) noexcept
{
	return _flat_tuple_get_leaf<I>(static_cast<FlatTuple<Ts...>&&>(p_tuple));
}

// Swap 16, 32 and 64 bits value for endianness.
#if defined(__GNUC__)
#define BSWAP16(x) __builtin_bswap16(x)
#define BSWAP32(x) __builtin_bswap32(x)
#define BSWAP64(x) __builtin_bswap64(x)
#elif defined(_MSC_VER)
#define BSWAP16(x) _byteswap_ushort(x)
#define BSWAP32(x) _byteswap_ulong(x)
#define BSWAP64(x) _byteswap_uint64(x)
#else
static inline uint16_t BSWAP16(uint16_t x) { return (x >> 8) | (x << 8); }

static inline uint32_t BSWAP32(uint32_t x)
{
	return ((x << 24) | ((x << 8) & 0x00FF0000) | ((x >> 8) & 0x0000FF00) | (x >> 24));
}

static inline uint64_t BSWAP64(uint64_t x)
{
	x = (x & 0x00000000FFFFFFFF) << 32 | (x & 0xFFFFFFFF00000000) >> 32;
	x = (x & 0x0000FFFF0000FFFF) << 16 | (x & 0xFFFF0000FFFF0000) >> 16;
	x = (x & 0x00FF00FF00FF00FF) << 8 | (x & 0xFF00FF00FF00FF00) >> 8;
	return x;
}
#endif

// Generic comparator used in Map, List, etc.
template <typename T> struct Comparator
{
	_ALWAYS_INLINE_ bool operator()(const T& p_a, const T& p_b) const { return (p_a < p_b); }
};


#if defined(__GNUC__)
#define likely(x) __builtin_expect(!!(x), 1)
#define unlikely(x) __builtin_expect(!!(x), 0)
#else
#define likely(x) x
#define unlikely(x) x
#endif

#if defined(__GNUC__)
#define _PRINTF_FORMAT_ATTRIBUTE_2_0 __attribute__((format(printf, 2, 0)))
#define _PRINTF_FORMAT_ATTRIBUTE_2_3 __attribute__((format(printf, 2, 3)))
#else
#define _PRINTF_FORMAT_ATTRIBUTE_2_0
#define _PRINTF_FORMAT_ATTRIBUTE_2_3
#endif

// This is needed due to a strange OpenGL API that expects a pointer
// type for an argument that is actually an offset.
#define CAST_INT_TO_UCHAR_PTR(ptr) ((uint8_t*)(uintptr_t)(ptr))



// Limit the depth of recursive algorithms when dealing with Array/Dictionary
#define MAX_RECURSION 100

// Macro VLTR_IS_DEFINED() allows to check if a macro is defined. It needs to be defined to anything
// (say 1) to work.
#define __VLTRARG_PLACEHOLDER_1 false,
#define __gd_take_second_arg(__ignored, val, ...) val
#define ____gd_is_defined(arg1_or_junk) __gd_take_second_arg(arg1_or_junk true, false)
#define ___gd_is_defined(val) ____gd_is_defined(__VLTRARG_PLACEHOLDER_##val)
#define VLTR_IS_DEFINED(x) ___gd_is_defined(x)

// Whether the default value of a type is just all-0 bytes.
// This can most commonly be exploited by using memset for these types instead of loop-construct.
// Trivially constructible types are also zero-constructible.
template <typename T>
inline constexpr bool is_zero_constructible_v = std::is_trivially_constructible_v<T>;

template <typename T>
inline constexpr bool is_zero_constructible_v<const T> = is_zero_constructible_v<T>;

template <typename T>
inline constexpr bool is_zero_constructible_v<volatile T> = is_zero_constructible_v<T>;

template <typename T>
inline constexpr bool is_zero_constructible_v<const volatile T> = is_zero_constructible_v<T>;

#if VLTR_HAS_CPP_ATTRIBUTE(gnu::warn_unused)
// https://gcc.gnu.org/onlinedocs/gcc/C_002b_002b-Attributes.html#index-warn_005funused
#define _WARN_UNUSED_ [[gnu::warn_unused]]
#else
#define _WARN_UNUSED_
#endif

// Warning suppression helper macros.
#if defined(__clang__)
#define VLTR_CLANG_PRAGMA(m_content) _Pragma(#m_content)
#define VLTR_CLANG_WARNING_PUSH VLTR_CLANG_PRAGMA(clang diagnostic push)
#define VLTR_CLANG_WARNING_IGNORE(m_warning) VLTR_CLANG_PRAGMA(clang diagnostic ignored m_warning)
#define VLTR_CLANG_WARNING_POP VLTR_CLANG_PRAGMA(clang diagnostic pop)
#define VLTR_CLANG_WARNING_PUSH_AND_IGNORE(m_warning)                                              \
	VLTR_CLANG_WARNING_PUSH VLTR_CLANG_WARNING_IGNORE(m_warning)
#else
#define VLTR_CLANG_PRAGMA(m_content)
#define VLTR_CLANG_WARNING_PUSH
#define VLTR_CLANG_WARNING_IGNORE(m_warning)
#define VLTR_CLANG_WARNING_POP
#define VLTR_CLANG_WARNING_PUSH_AND_IGNORE(m_warning)
#endif

#ifndef GODOT_CLANG_WARNING_PUSH
#define GODOT_CLANG_WARNING_PUSH VLTR_CLANG_WARNING_PUSH
#define GODOT_CLANG_WARNING_IGNORE(m_warning) VLTR_CLANG_WARNING_IGNORE(m_warning)
#define GODOT_CLANG_WARNING_POP VLTR_CLANG_WARNING_POP
#define GODOT_CLANG_WARNING_PUSH_AND_IGNORE(m_warning) VLTR_CLANG_WARNING_PUSH_AND_IGNORE(m_warning)
#define GODOT_GCC_WARNING_PUSH VLTR_GCC_WARNING_PUSH
#define GODOT_GCC_WARNING_IGNORE(m_warning) VLTR_GCC_WARNING_IGNORE(m_warning)
#define GODOT_GCC_WARNING_POP VLTR_GCC_WARNING_POP
#define GODOT_GCC_WARNING_PUSH_AND_IGNORE(m_warning) VLTR_GCC_WARNING_PUSH_AND_IGNORE(m_warning)
#define GODOT_MSVC_WARNING_PUSH VLTR_MSVC_WARNING_PUSH
#define GODOT_MSVC_WARNING_IGNORE(m_warning) VLTR_MSVC_WARNING_IGNORE(m_warning)
#define GODOT_MSVC_WARNING_POP VLTR_MSVC_WARNING_POP
#define GODOT_MSVC_WARNING_PUSH_AND_IGNORE(m_warning) VLTR_MSVC_WARNING_PUSH_AND_IGNORE(m_warning)
#endif

#if defined(__GNUC__) && !defined(__clang__)
#define VLTR_GCC_PRAGMA(m_content) _Pragma(#m_content)
#define VLTR_GCC_WARNING_PUSH VLTR_GCC_PRAGMA(GCC diagnostic push)
#define VLTR_GCC_WARNING_IGNORE(m_warning) VLTR_GCC_PRAGMA(GCC diagnostic ignored m_warning)
#define VLTR_GCC_WARNING_POP VLTR_GCC_PRAGMA(GCC diagnostic pop)
#define VLTR_GCC_WARNING_PUSH_AND_IGNORE(m_warning)                                                \
	VLTR_GCC_WARNING_PUSH VLTR_GCC_WARNING_IGNORE(m_warning)
#else
#define VLTR_GCC_PRAGMA(m_content)
#define VLTR_GCC_WARNING_PUSH
#define VLTR_GCC_WARNING_IGNORE(m_warning)
#define VLTR_GCC_WARNING_POP
#define VLTR_GCC_WARNING_PUSH_AND_IGNORE(m_warning)
#endif

#if defined(_MSC_VER) && !defined(__clang__)
#define VLTR_MSVC_PRAGMA(m_command) __pragma(m_command)
#define VLTR_MSVC_WARNING_PUSH VLTR_MSVC_PRAGMA(warning(push))
#define VLTR_MSVC_WARNING_IGNORE(m_warning) VLTR_MSVC_PRAGMA(warning(disable : m_warning))
#define VLTR_MSVC_WARNING_POP VLTR_MSVC_PRAGMA(warning(pop))
#define VLTR_MSVC_WARNING_PUSH_AND_IGNORE(m_warning)

VLTR_MSVC_WARNING_PU
SH VLTR_MSVC_WARNING_IGNORE(m_warning)
#else
#define VLTR_MSVC_PRAGMA(m_command)
#define VLTR_MSVC_WARNING_PUSH
#define VLTR_MSVC_WARNING_IGNORE(m_warning)
#define VLTR_MSVC_WARNING_POP
#define VLTR_MSVC_WARNING_PUSH_AND_IGNORE(m_warning)
#endif

// Deprecation warning suppression helper macros.
#if defined(__clang__)
#define VLTR_PUSH_IGNORE_DEPRECATION()                                                             \
	VLTR_CLANG_WARNING_PUSH_AND_IGNORE("-Wdeprecated-declarations")
#define VLTR_POP_IGNORE_DEPRECATION() VLTR_CLANG_WARNING_POP
#endif

#if defined(__GNUC__) && !defined(__clang__)
#define VLTR_PUSH_IGNORE_DEPRECATION() VLTR_GCC_WARNING_PUSH_AND_IGNORE("-Wdeprecated-declarations")
#define VLTR_POP_IGNORE_DEPRECATION() VLTR_GCC_WARNING_POP
#endif

#if defined(_MSC_VER) && !defined(__clang__)
#define VLTR_PUSH_IGNORE_DEPRECATION() VLTR_MSVC_WARNING_PUSH_AND_IGNORE(4996)
#define VLTR_POP_IGNORE_DEPRECATION() VLTR_MSVC_WARNING_POP
#endif

template <typename T, typename = void> inline constexpr bool is_fully_defined_v = false;
template <typename T>
inline constexpr bool is_fully_defined_v<T, std::void_t<decltype(sizeof(T))>> = true;

#ifndef SCU_BUILD_ENABLED
/// Enforces the requirement that a class is not fully defined.
/// This can be used to reduce include coupling and keep compile times low.
/// The check must be made at the top of the corresponding .cpp file of a header.
#define STATIC_ASSERT_INCOMPLETE_TYPE(m_keyword, m_type)                                           \
	m_keyword m_type;                                                                              \
	static_assert(!is_fully_defined_v<m_type>, #m_type                                             \
		" was unexpectedly fully defined. Please check the include hierarchy of '" __FILE__        \
		"' and remove includes that resolve the " #m_keyword ".");
#else
#define STATIC_ASSERT_INCOMPLETE_TYPE(m_keyword, m_type)
#endif

#define _VLTR_VARNAME_CONCAT_B_(m_ignore, m_name) m_name
#define _VLTR_VARNAME_CONCAT_A_(m_a, m_b, m_c) _VLTR_VARNAME_CONCAT_B_(hello there, m_a##m_b##m_c)
#define _VLTR_VARNAME_CONCAT_(m_a, m_b, m_c) _VLTR_VARNAME_CONCAT_A_(m_a, m_b, m_c)
#define VLTR_UNIQUE_NAME(m_name) _VLTR_VARNAME_CONCAT_(m_name, _, __COUNTER__)


// ---------------------------------------------------------------------------
// Pair & KeyValue
// ---------------------------------------------------------------------------

template <typename F, typename S> struct Pair
{
	F first{};
	S second{};

	constexpr Pair() = default;

	constexpr Pair(const F& p_first, const S& p_second) : first(p_first), second(p_second) {}

	constexpr bool operator==(const Pair& p_other) const
	{
		return first == p_other.first && second == p_other.second;
	}

	constexpr bool operator!=(const Pair& p_other) const
	{
		return first != p_other.first || second != p_other.second;
	}

	constexpr bool operator<(const Pair& p_other) const
	{
		return first == p_other.first ? (second < p_other.second) : (first < p_other.first);
	}

	constexpr bool operator<=(const Pair& p_other) const
	{
		return first == p_other.first ? (second <= p_other.second) : (first < p_other.first);
	}

	constexpr bool operator>(const Pair& p_other) const
	{
		return first == p_other.first ? (second > p_other.second) : (first > p_other.first);
	}

	constexpr bool operator>=(const Pair& p_other) const
	{
		return first == p_other.first ? (second >= p_other.second) : (first > p_other.first);
	}
};


// Pair is zero-constructible if and only if both constrained types are zero-constructible.
template <typename F, typename S>
inline constexpr bool is_zero_constructible_v<Pair<F, S>> = is_zero_constructible_v<F> && is_zero_constructible_v<S>;

template <typename K, typename V> struct KeyValue
{
	const K key{};
	V value{};

	KeyValue& operator=(const KeyValue& p_kv) = delete;
	KeyValue& operator=(KeyValue&& p_kv) = delete;

	constexpr KeyValue(const KeyValue& p_kv) = default;
	constexpr KeyValue(KeyValue&& p_kv) = default;

	constexpr KeyValue(const K& p_key, const V& p_value) : key(p_key), value(p_value) {}


	constexpr KeyValue(const Pair<K, V>& p_pair) : key(p_pair.first), value(p_pair.second) {}

	constexpr bool operator==(const KeyValue& p_other) const
	{
		return key == p_other.key && value == p_other.value;
	}

	constexpr bool operator!=(const KeyValue& p_other) const
	{
		return key != p_other.key || value != p_other.value;
	}

	constexpr bool operator<(const KeyValue& p_other) const
	{
		return key == p_other.key ? (value < p_other.value) : (key < p_other.key);
	}

	constexpr bool operator<=(const KeyValue& p_other) const
	{
		return key == p_other.key ? (value <= p_other.value) : (key < p_other.key);
	}

	constexpr bool operator>(const KeyValue& p_other) const
	{
		return key == p_other.key ? (value > p_other.value) : (key > p_other.key);
	}

	constexpr bool operator>=(const KeyValue& p_other) const
	{
		return key == p_other.key ? (value >= p_other.value) : (key > p_other.key);
	}
};

// KeyValue is zero-constructible if and only if both constrained types are zero-constructible.
template <typename K, typename V>
inline constexpr bool is_zero_constructible_v<KeyValue<K, V>> = is_zero_constructible_v<K> && is_zero_constructible_v<V>;


namespace Math {

/* Functions to handle powers of 2 and shifting. */

// Returns `true` if a positive integer is a power of 2, `false` otherwise.
template <typename T>
constexpr bool is_power_of_2(const T p_x) {
	return p_x && ((p_x & (p_x - 1)) == 0);
}

// Function to find the next power of 2 to an integer.
constexpr uint64_t next_power_of_2(uint64_t p_number) {
	if (p_number == 0) {
		return 0;
	}

	--p_number;
	p_number |= p_number >> 1;
	p_number |= p_number >> 2;
	p_number |= p_number >> 4;
	p_number |= p_number >> 8;
	p_number |= p_number >> 16;
	p_number |= p_number >> 32;

	return ++p_number;
}

constexpr uint32_t next_power_of_2(uint32_t p_number) {
	if (p_number == 0) {
		return 0;
	}

	--p_number;
	p_number |= p_number >> 1;
	p_number |= p_number >> 2;
	p_number |= p_number >> 4;
	p_number |= p_number >> 8;
	p_number |= p_number >> 16;

	return ++p_number;
}

// Function to find the previous power of 2 to an integer.
constexpr uint64_t previous_power_of_2(uint64_t p_number) {
	p_number |= p_number >> 1;
	p_number |= p_number >> 2;
	p_number |= p_number >> 4;
	p_number |= p_number >> 8;
	p_number |= p_number >> 16;
	p_number |= p_number >> 32;
	return p_number - (p_number >> 1);
}

constexpr uint32_t previous_power_of_2(uint32_t p_number) {
	p_number |= p_number >> 1;
	p_number |= p_number >> 2;
	p_number |= p_number >> 4;
	p_number |= p_number >> 8;
	p_number |= p_number >> 16;
	return p_number - (p_number >> 1);
}

// Function to find the closest power of 2 to an integer.
constexpr uint64_t closest_power_of_2(uint64_t p_number) {
	uint64_t nx = next_power_of_2(p_number);
	uint64_t px = previous_power_of_2(p_number);
	return (nx - p_number) > (p_number - px) ? px : nx;
}

constexpr uint32_t closest_power_of_2(uint32_t p_number) {
	uint32_t nx = next_power_of_2(p_number);
	uint32_t px = previous_power_of_2(p_number);
	return (nx - p_number) > (p_number - px) ? px : nx;
}

// Get a shift value from a power of 2.
constexpr int32_t get_shift_from_power_of_2(uint64_t p_bits) {
	for (uint64_t i = 0; i < (uint64_t)64; i++) {
		if (p_bits == (uint64_t)((uint64_t)1 << i)) {
			return i;
		}
	}

	return -1;
}

constexpr int32_t get_shift_from_power_of_2(uint32_t p_bits) {
	for (uint32_t i = 0; i < (uint32_t)32; i++) {
		if (p_bits == (uint32_t)((uint32_t)1 << i)) {
			return i;
		}
	}

	return -1;
}

template <typename T>
constexpr T nearest_power_of_2_templated(T p_number) {
	--p_number;

	// The number of operations on x is the base two logarithm
	// of the number of bits in the type. Add three to account
	// for sizeof(T) being in bytes.
	constexpr size_t shift_steps = get_shift_from_power_of_2((uint64_t)sizeof(T)) + 3;

	// If the compiler is smart, it unrolls this loop.
	// If it's dumb, this is a bit slow.
	for (size_t i = 0; i < shift_steps; i++) {
		p_number |= p_number >> (1 << i);
	}

	return ++p_number;
}

// Function to find the nearest (bigger) power of 2 to an integer.
constexpr uint64_t nearest_shift(uint64_t p_number) {
	uint64_t i = 63;
	do {
		i--;
		if (p_number & ((uint64_t)1 << i)) {
			return i + (uint64_t)1;
		}
	} while (i != 0);

	return 0;
}

constexpr uint32_t nearest_shift(uint32_t p_number) {
	uint32_t i = 31;
	do {
		i--;
		if (p_number & ((uint32_t)1 << i)) {
			return i + (uint32_t)1;
		}
	} while (i != 0);

	return 0;
}

// constexpr function to find the floored log2 of a number
template <typename T>
constexpr T floor_log2(T p_x) {
	return p_x < 2 ? p_x : 1 + floor_log2(p_x >> 1);
}

// Get the number of bits needed to represent the number.
// IE, if you pass in 8, you will get 4.
// If you want to know how many bits are needed to store 8 values however, pass in (8 - 1).
template <typename T>
constexpr T get_num_bits(T p_x) {
	return floor_log2(p_x);
}

} //namespace Math


