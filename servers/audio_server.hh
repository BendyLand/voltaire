/**************************************************************************/
/*  audio_server.hh                                                       */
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

#include <cfloat>
#include <climits>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <initializer_list>
#include <type_traits>

#include "core/primitives.hh"
#include "core/version_generated.gen.h"
#include "core/typedefs.hh"
#include "core/os/memory.hh"
#include "core/templates/list.hh"
#include "core/templates/rb_set.hh"
#include "core/templates/ref_counted.hh"
#include "core/string/ustring.hh"
#include "core/os/mutex.hh"
#include "core/math/vector2.hh"
#include "core/os/condition_variable.hh"
#include "core/math/math_3d.hh"
#include "core/templates/hash_map.hh"
#include "core/math/geometry.hh"
#include "core/io/file_access.hh"
#include "core/io/ip.hh"
#include "core/io/resource.hh"
#include "core/io/resource_io.hh"
#include "core/io/net_socket.hh"
#include "core/os/os.hh"

#include <thirdparty/misc/qoa.h>

static _FORCE_INLINE_ float undenormalize(float p_value) {
	union {
		uint32_t i;
		float f;
	} v;

	v.f = p_value;

	// original: return (v.i & 0x7f800000) == 0 ? 0.0f : f;
	// version from Tim Blechmann:
	return (v.i & 0x7f800000) < 0x08000000 ? 0.0f : p_value;
}

static const float AUDIO_PEAK_OFFSET = 0.0000000001f;
static const float AUDIO_MIN_PEAK_DB = -200.0f; // linear_to_db(AUDIO_PEAK_OFFSET)

struct AudioFrame {
	// Left and right samples.
	float left = 0.0f;
	float right = 0.0f;

	constexpr float &operator[](int p_idx) {
		// The pointer math below assumes that the elements are placed back-to-back, like an array.
		// This is always true in practice, but technically not guaranteed; we safety-check it here.
		static_assert(offsetof(AudioFrame, left) == 0 * sizeof(float));
		static_assert(offsetof(AudioFrame, right) == 1 * sizeof(float));
		static_assert(sizeof(AudioFrame) == 2 * sizeof(float));

		DEV_ASSERT((unsigned int)p_idx < 2);
		return (&left)[p_idx];
	}
	constexpr const float &operator[](int p_idx) const {
		DEV_ASSERT((unsigned int)p_idx < 2);
		return (&left)[p_idx];
	}

	constexpr AudioFrame operator+(const AudioFrame &p_frame) const { return AudioFrame(left + p_frame.left, right + p_frame.right); }
	constexpr AudioFrame operator-(const AudioFrame &p_frame) const { return AudioFrame(left - p_frame.left, right - p_frame.right); }
	constexpr AudioFrame operator*(const AudioFrame &p_frame) const { return AudioFrame(left * p_frame.left, right * p_frame.right); }
	constexpr AudioFrame operator/(const AudioFrame &p_frame) const { return AudioFrame(left / p_frame.left, right / p_frame.right); }

	constexpr AudioFrame operator+(float p_sample) const { return AudioFrame(left + p_sample, right + p_sample); }
	constexpr AudioFrame operator-(float p_sample) const { return AudioFrame(left - p_sample, right - p_sample); }
	constexpr AudioFrame operator*(float p_sample) const { return AudioFrame(left * p_sample, right * p_sample); }
	constexpr AudioFrame operator/(float p_sample) const { return AudioFrame(left / p_sample, right / p_sample); }

	constexpr void operator+=(const AudioFrame &p_frame) {
		left += p_frame.left;
		right += p_frame.right;
	}
	constexpr void operator-=(const AudioFrame &p_frame) {
		left -= p_frame.left;
		right -= p_frame.right;
	}
	constexpr void operator*=(const AudioFrame &p_frame) {
		left *= p_frame.left;
		right *= p_frame.right;
	}
	constexpr void operator/=(const AudioFrame &p_frame) {
		left /= p_frame.left;
		right /= p_frame.right;
	}

	constexpr void operator+=(float p_sample) {
		left += p_sample;
		right += p_sample;
	}
	constexpr void operator-=(float p_sample) {
		left -= p_sample;
		right -= p_sample;
	}
	constexpr void operator*=(float p_sample) {
		left *= p_sample;
		right *= p_sample;
	}
	constexpr void operator/=(float p_sample) {
		left /= p_sample;
		right /= p_sample;
	}

	_ALWAYS_INLINE_ void undenormalize() {
		left = ::undenormalize(left);
		right = ::undenormalize(right);
	}

	_FORCE_INLINE_ AudioFrame lerp(const AudioFrame &p_b, float p_t) const {
		AudioFrame res = *this;

		res.left += (p_t * (p_b.left - left));
		res.right += (p_t * (p_b.right - right));

		return res;
	}

	constexpr explicit operator Vector2() const {
		return Vector2(left, right);
	}

	constexpr AudioFrame() = default;

	constexpr AudioFrame(float p_left, float p_right) :
			left(p_left), right(p_right) {}
	constexpr explicit AudioFrame(const Vector2 &p_v2) :
			left(p_v2.x), right(p_v2.y) {}
};

constexpr AudioFrame operator*(float p_scalar, const AudioFrame &p_frame) {
	return AudioFrame(p_frame.left * p_scalar, p_frame.right * p_scalar);
}

constexpr AudioFrame operator*(int32_t p_scalar, const AudioFrame &p_frame) {
	return AudioFrame(p_frame.left * p_scalar, p_frame.right * p_scalar);
}

constexpr AudioFrame operator*(int64_t p_scalar, const AudioFrame &p_frame) {
	return AudioFrame(p_frame.left * p_scalar, p_frame.right * p_scalar);
}

template <>
inline constexpr bool is_zero_constructible_v<AudioFrame> = true;


#include <initializer_list>

// Design goals for these classes:
// - Accessing this list with an iterator will never result in a use-after free,
//   even if the element being accessed has been logically removed from the list on
//   another thread.
// - Logical deletion from the list will not result in deallocation at that time,
//   instead the node will be deallocated at a later time when it is safe to do so.
// - No blocking synchronization primitives will be used.

// This is used in very specific areas of the engine where it's critical that these guarantees are held.

template <typename T, typename A = DefaultAllocator>
class SafeList {
	struct SafeListNode {
		Atomic<SafeListNode *> next = nullptr;

		// If the node is logically deleted, this pointer will typically point
		// to the previous list item in time that was also logically deleted.
		Atomic<SafeListNode *> graveyard_next = nullptr;

		void (*deletion_fn)(T) = nullptr;

		T val;
	};

	static_assert(std::is_trivially_copyable_v<T> && sizeof(T) <= sizeof(void *));

	Atomic<SafeListNode *> head = nullptr;
	Atomic<SafeListNode *> graveyard_head = nullptr;

	Atomic<unsigned int> active_iterator_count = 0;

public:
	class Iterator {
		friend class SafeList;

		SafeListNode *cursor = nullptr;
		SafeList *list = nullptr;

		Iterator(SafeListNode *p_cursor, SafeList *p_list) :
				cursor(p_cursor), list(p_list) {
			list->active_iterator_count++;
		}

	public:
		Iterator(const Iterator &p_other) :
				cursor(p_other.cursor), list(p_other.list) {
			list->active_iterator_count++;
		}

		~Iterator() {
			list->active_iterator_count--;
		}

	public:
		T &operator*() {
			return cursor->val;
		}

		Iterator &operator++() {
			cursor = cursor->next;
			return *this;
		}

		// These two operators are mostly useful for comparisons to nullptr.
		bool operator==(const void *p_other) const {
			return cursor == p_other;
		}

		bool operator!=(const void *p_other) const {
			return cursor != p_other;
		}

		// These two allow easy range-based for loops.
		bool operator==(const Iterator &p_other) const {
			return cursor == p_other.cursor;
		}

		bool operator!=(const Iterator &p_other) const {
			return cursor != p_other.cursor;
		}
	};

public:
	// Calling this will cause an allocation.
	void insert(T p_value) {
		SafeListNode *new_node = memnew_allocator(SafeListNode, A);
		new_node->val = p_value;
		SafeListNode *expected_head = nullptr;
		do {
			expected_head = head.load();
			new_node->next.store(expected_head);
		} while (!head.compare_exchange_strong(/* expected= */ expected_head, /* new= */ new_node));
	}

	Iterator find(T p_value) {
		for (Iterator it = begin(); it != end(); ++it) {
			if (*it == p_value) {
				return it;
			}
		}
		return end();
	}

	void erase(T p_value, void (*p_deletion_fn)(T)) {
		Iterator tmp = find(p_value);
		erase(tmp, p_deletion_fn);
	}

	void erase(T p_value) {
		Iterator tmp = find(p_value);
		erase(tmp, nullptr);
	}

	void erase(Iterator &p_iterator, void (*p_deletion_fn)(T)) {
		p_iterator.cursor->deletion_fn = p_deletion_fn;
		erase(p_iterator);
	}

	void erase(Iterator &p_iterator) {
		if (find(p_iterator.cursor->val) == nullptr) {
			// Not in the list, nothing to do.
			return;
		}
		// First, remove the node from the list.
		while (true) {
			Iterator prev = begin();
			SafeListNode *expected_head = prev.cursor;
			for (; prev != end(); ++prev) {
				if (prev.cursor && prev.cursor->next.load() == p_iterator.cursor) {
					break;
				}
			}
			if (prev != end()) {
				// There exists a node before this.
				prev.cursor->next.store(p_iterator.cursor->next.load());
				// Done.
				break;
			} else {
				if (head.compare_exchange_strong(/* expected= */ expected_head, /* new= */ p_iterator.cursor->next.load())) {
					// Successfully reassigned the head pointer before another thread changed it to something else.
					break;
				}
				// Fall through upon failure, try again.
			}
		}
		// Then queue it for deletion by putting it in the node graveyard.
		// Don't touch `next` because an iterator might still be pointing at this node.
		SafeListNode *expected_head = nullptr;
		do {
			expected_head = graveyard_head.load();
			p_iterator.cursor->graveyard_next.store(expected_head);
		} while (!graveyard_head.compare_exchange_strong(/* expected= */ expected_head, /* new= */ p_iterator.cursor));
	}

	Iterator begin() {
		return Iterator(head.load(), this);
	}

	Iterator end() {
		return Iterator(nullptr, this);
	}

	// Calling this will cause zero to many deallocations.
	bool maybe_cleanup() {
		SafeListNode *cursor = nullptr;
		SafeListNode *new_graveyard_head = nullptr;
		do {
			// The access order here is theoretically important.
			cursor = graveyard_head.load();
			if (active_iterator_count.load() != 0) {
				// It's not safe to clean up with an active iterator, because that iterator
				// could be pointing to an element that we want to delete.
				return false;
			}
			// Any iterator created after this point will never point to a deleted node.
			// Swap it out with the current graveyard head.
		} while (!graveyard_head.compare_exchange_strong(/* expected= */ cursor, /* new= */ new_graveyard_head));
		// Our graveyard list is now unreachable by any active iterators,
		// detached from the main graveyard head and ready for deletion.
		while (cursor) {
			SafeListNode *tmp = cursor;
			cursor = cursor->graveyard_next;
			if (tmp->deletion_fn) {
				tmp->deletion_fn(tmp->val);
			}
			memdelete_allocator<SafeListNode, A>(tmp);
		}
		return true;
	}

	_FORCE_INLINE_ SafeList() {}
	_FORCE_INLINE_ SafeList(std::initializer_list<T> p_init) {
		for (const T &E : p_init) {
			insert(E);
		}
	}

	~SafeList() {
#ifdef DEBUG_ENABLED
		if (!maybe_cleanup()) {
			ERR_PRINT("There are still iterators around when destructing a SafeList. Memory will be leaked. This is a bug.");
		}
#else
		maybe_cleanup();
#endif
	}
};


struct AudioEffectState;

class AudioEffectInstance final
{
	VOLTAIRE_REFCOUNT_BODY(AudioEffectInstance)

public:
	AudioEffectState* state = nullptr;

	void process(const AudioFrame* p_src_frames, AudioFrame* p_dst_frames, int p_frame_count);
	bool process_silence() const;

	static Ref<AudioEffectInstance> create(AudioEffectState* p_state);

	~AudioEffectInstance();
};

struct AudioEffectConfig;

class AudioEffect final : public Resource
{
public:
	enum Type
	{
		EFFECT_AMPLIFY,
		EFFECT_CAPTURE,
		EFFECT_CHORUS,
		EFFECT_COMPRESSOR,
		EFFECT_DELAY,
		EFFECT_DISTORTION,
		EFFECT_EQ,
		EFFECT_FILTER,
		EFFECT_HARD_LIMITER,
		EFFECT_LIMITER,
		EFFECT_PANNER,
		EFFECT_PHASER,
		EFFECT_PITCH_SHIFT,
		EFFECT_RECORD,
		EFFECT_REVERB,
		EFFECT_SPECTRUM_ANALYZER,
		EFFECT_STEREO_ENHANCE,
	};

private:
	Type effect_type = EFFECT_AMPLIFY;
	AudioEffectConfig* config = nullptr;

	void _init_config(Type p_type);
	void _free_config();

public:
	Type get_effect_type() const { return effect_type; }
	void set_effect_type(Type p_type);

	AudioEffectConfig* get_config() const { return config; }

	Ref<AudioEffectInstance> instantiate();

	AudioEffect(Type p_type = EFFECT_AMPLIFY);
	AudioEffect(const AudioEffect&) = delete;
	AudioEffect& operator=(const AudioEffect&) = delete;
	~AudioEffect();
};


class AudioFilterSW {
public:
	using Coeffs = FixedArray<double, 5>;

	enum Mode {
		BANDPASS,
		HIGHPASS,
		LOWPASS,
		NOTCH,
		PEAK,
		BANDLIMIT,
		LOWSHELF,
		HIGHSHELF
	};

	class Processor { // Simple filter processor.
		AudioFilterSW *filter = nullptr;
		Coeffs coeffs;
		// History.
		float ha1 = 0.0f;
		float ha2 = 0.0f;
		float hb1 = 0.0f;
		float hb2 = 0.0f;
		Coeffs incr_coeffs;

	public:
		void set_filter(AudioFilterSW *p_filter, bool p_clear_history = true);
		void process(float *p_samples, int p_amount, int p_stride = 1, bool p_interpolate = false);
		void update_coeffs(int p_interp_buffer_len = 0);
		_ALWAYS_INLINE_ void process_one(float &p_sample);
		_ALWAYS_INLINE_ void process_one_interp(float &p_sample);

		Processor();
	};

private:
	float cutoff = 5000.0f;
	float resonance = 0.5f;
	float gain = 1.0f;
	float sampling_rate = 44100.0f;
	int stages = 1;
	Mode mode = LOWPASS;

public:
	float get_response(float p_freq, Coeffs *p_coeffs);

	void set_mode(Mode p_mode);
	void set_cutoff(float p_cutoff);
	void set_resonance(float p_resonance);
	void set_gain(float p_gain);
	void set_sampling_rate(float p_srate);
	void set_stages(int p_stages); //adjust for multiple stages

	void prepare_coefficients(Coeffs *p_coeffs);

	AudioFilterSW() {}
};

/* inline methods */

void AudioFilterSW::Processor::process_one(float &p_sample) {
	float pre = p_sample;
	p_sample = (p_sample * coeffs[2] + hb1 * coeffs[3] + hb2 * coeffs[4] + ha1 * coeffs[0] + ha2 * coeffs[1]);
	ha2 = ha1;
	hb2 = hb1;
	hb1 = pre;
	ha1 = p_sample;
}

void AudioFilterSW::Processor::process_one_interp(float &p_sample) {
	float pre = p_sample;
	p_sample = (p_sample * coeffs[2] + hb1 * coeffs[3] + hb2 * coeffs[4] + ha1 * coeffs[0] + ha2 * coeffs[1]);
	ha2 = ha1;
	hb2 = hb1;
	hb1 = pre;
	ha1 = p_sample;

	coeffs[2] += incr_coeffs[2];
	coeffs[3] += incr_coeffs[3];
	coeffs[4] += incr_coeffs[4];
	coeffs[0] += incr_coeffs[0];
	coeffs[1] += incr_coeffs[1];
}


class AudioSample;
class AudioStream;
class AudioStreamPlayback;
class AudioSamplePlayback;

struct AudioDriverOps;

struct AudioDriver
{
	enum SpeakerMode
	{
		SPEAKER_MODE_STEREO,
		SPEAKER_SURROUND_31,
		SPEAKER_SURROUND_51,
		SPEAKER_SURROUND_71,
	};

	const AudioDriverOps* ops = nullptr;
	void* userdata = nullptr;

	uint64_t _last_mix_time = 0;
	uint64_t _last_mix_frames = 0;

	Thread _dummy_thread;
	Mutex _dummy_mutex;
	int32_t* _dummy_samples_in = nullptr;
	static void _dummy_thread_func(void* p_udata);
	uint32_t _dummy_buffer_frames = 4096;
	int32_t _dummy_mix_rate = -1;
	int _dummy_speaker_mode = 0;
	int _dummy_channels = 0;
	SafeFlag _dummy_active;
	SafeFlag _dummy_exit_thread;
	bool _dummy_use_threads = true;

#ifdef DEBUG_ENABLED
	SafeNumeric<uint64_t> prof_ticks;
	SafeNumeric<uint64_t> prof_time;
#endif

	Vector<int32_t> input_buffer;
	unsigned int input_position = 0;
	unsigned int input_size = 0;

	void audio_server_process(int p_frames, int32_t* p_buffer, bool p_update_mix_time = true);
	void update_mix_time(int p_frames);
	void input_buffer_init(int driver_buffer_frames);
	void input_buffer_write(int32_t sample);

	int _get_configured_mix_rate();

#ifdef DEBUG_ENABLED
	void start_counting_ticks();
	void stop_counting_ticks();
#else
	_FORCE_INLINE_ void start_counting_ticks() {}
	_FORCE_INLINE_ void stop_counting_ticks() {}
#endif

	double get_time_since_last_mix(); // useful for video -> audio sync
	double get_time_to_next_mix();

	const char* get_name() const;
	Error init();
	void start();
	int get_mix_rate() const;
	int get_input_mix_rate() const;
	SpeakerMode get_speaker_mode() const;
	float get_latency();
	void lock();
	void unlock();
	void finish();

	void set_use_threads(bool p_use_threads);
	void set_speaker_mode(SpeakerMode p_mode);
	void set_mix_rate(int p_rate);
	uint32_t get_channels() const;
	void mix_audio(int p_frames, int32_t* p_buffer);

	PackedStringArray get_output_device_list();
	String get_output_device();
	void set_output_device(const String& p_name);

	Error input_start();
	Error input_stop();

	PackedStringArray get_input_device_list();
	String get_input_device();
	void set_input_device(const String& p_name);

	SpeakerMode get_speaker_mode_by_total_channels(int p_channels) const;
	int get_total_channels_by_speaker_mode(SpeakerMode p_mode) const;

	Vector<int32_t> get_input_buffer() { return input_buffer; }
	unsigned int get_input_position() { return input_position; }
	unsigned int get_input_size() { return input_size; }

#ifdef DEBUG_ENABLED
	uint64_t get_profiling_time() const { return prof_time.get(); }
	void reset_profiling_time() { prof_time.set(0); }
#endif

	bool is_stream_registered_as_sample(const Ref<AudioStream>& p_stream) const;
	void register_sample(const Ref<AudioSample>& p_sample);
	void unregister_sample(const Ref<AudioSample>& p_sample);
	void start_sample_playback(const Ref<AudioSamplePlayback>& p_playback);
	void stop_sample_playback(const Ref<AudioSamplePlayback>& p_playback);
	void set_sample_playback_pause(const Ref<AudioSamplePlayback>& p_playback, bool p_paused);
	double get_sample_playback_position(const Ref<AudioSamplePlayback>& p_playback);
	void update_sample_playback_pitch_scale(
		const Ref<AudioSamplePlayback>& p_playback, float p_pitch_scale = 0.0f);
	void set_sample_playback_bus_volumes_linear(const Ref<AudioSamplePlayback>& p_playback,
		const HashMap<String, Vector<AudioFrame>>& p_bus_volumes);
};

struct AudioDriverOps
{
	const char* (*get_name)(void* p_ud) = nullptr;
	Error (*init)(void* p_ud) = nullptr;
	void (*start)(void* p_ud) = nullptr;
	int (*get_mix_rate)(void* p_ud) = nullptr;
	int (*get_input_mix_rate)(void* p_ud) = nullptr;
	AudioDriver::SpeakerMode (*get_speaker_mode)(void* p_ud) = nullptr;
	float (*get_latency)(void* p_ud) = nullptr;
	void (*lock)(void* p_ud) = nullptr;
	void (*unlock)(void* p_ud) = nullptr;
	void (*finish)(void* p_ud) = nullptr;
	PackedStringArray (*get_output_device_list)(void* p_ud) = nullptr;
	String (*get_output_device)(void* p_ud) = nullptr;
	void (*set_output_device)(void* p_ud, const String& p_name) = nullptr;
	Error (*input_start)(void* p_ud) = nullptr;
	Error (*input_stop)(void* p_ud) = nullptr;
	PackedStringArray (*get_input_device_list)(void* p_ud) = nullptr;
	String (*get_input_device)(void* p_ud) = nullptr;
	void (*set_input_device)(void* p_ud, const String& p_name) = nullptr;
	bool (*is_stream_registered_as_sample)(void* p_ud, const Ref<AudioStream>& p_stream) = nullptr;
	void (*register_sample)(void* p_ud, const Ref<AudioSample>& p_sample) = nullptr;
	void (*unregister_sample)(void* p_ud, const Ref<AudioSample>& p_sample) = nullptr;
	void (*start_sample_playback)(void* p_ud, const Ref<AudioSamplePlayback>& p_playback) = nullptr;
	void (*stop_sample_playback)(void* p_ud, const Ref<AudioSamplePlayback>& p_playback) = nullptr;
	void (*set_sample_playback_pause)(
		void* p_ud, const Ref<AudioSamplePlayback>& p_playback, bool p_paused) = nullptr;
	double (*get_sample_playback_position)(
		void* p_ud, const Ref<AudioSamplePlayback>& p_playback) = nullptr;
	void (*update_sample_playback_pitch_scale)(
		void* p_ud, const Ref<AudioSamplePlayback>& p_playback, float p_pitch_scale) = nullptr;
	void (*set_sample_playback_bus_volumes_linear)(void* p_ud,
		const Ref<AudioSamplePlayback>& p_playback,
		const HashMap<String, Vector<AudioFrame>>& p_bus_volumes) = nullptr;
};

#define VOLTAIRE_AUDIO_DRIVER_EMBED_BASE \
	AudioDriver base; \
	using SpeakerMode = AudioDriver::SpeakerMode; \
	static constexpr SpeakerMode SPEAKER_MODE_STEREO = AudioDriver::SPEAKER_MODE_STEREO; \
	static constexpr SpeakerMode SPEAKER_SURROUND_31 = AudioDriver::SPEAKER_SURROUND_31; \
	static constexpr SpeakerMode SPEAKER_SURROUND_51 = AudioDriver::SPEAKER_SURROUND_51; \
	static constexpr SpeakerMode SPEAKER_SURROUND_71 = AudioDriver::SPEAKER_SURROUND_71; \
	_FORCE_INLINE_ void audio_server_process(int p_frames, int32_t* p_buffer, bool p_update_mix_time = true) { base.audio_server_process(p_frames, p_buffer, p_update_mix_time); } \
	_FORCE_INLINE_ void update_mix_time(int p_frames) { base.update_mix_time(p_frames); } \
	_FORCE_INLINE_ void input_buffer_init(int p_frames) { base.input_buffer_init(p_frames); } \
	_FORCE_INLINE_ void input_buffer_write(int32_t p_sample) { base.input_buffer_write(p_sample); } \
	_FORCE_INLINE_ int _get_configured_mix_rate() { return base._get_configured_mix_rate(); } \
	_FORCE_INLINE_ void start_counting_ticks() { base.start_counting_ticks(); } \
	_FORCE_INLINE_ void stop_counting_ticks() { base.stop_counting_ticks(); } \
	_FORCE_INLINE_ SpeakerMode get_speaker_mode_by_total_channels(int p_channels) const { return base.get_speaker_mode_by_total_channels(p_channels); } \
	_FORCE_INLINE_ int get_total_channels_by_speaker_mode(SpeakerMode p_mode) const { return base.get_total_channels_by_speaker_mode(p_mode); } \
	_FORCE_INLINE_ Vector<int32_t>& get_input_buffer() { return base.input_buffer; }

namespace AudioDriverManager
{
inline constexpr int MAX_DRIVERS = 10;
inline constexpr int DEFAULT_MIX_RATE = 44100;

extern AudioDriver* drivers[MAX_DRIVERS];
extern int driver_count;
extern AudioDriver dummy_driver;
extern AudioDriver* active_driver;

void add_driver(AudioDriver* p_driver);
void initialize(int p_driver);
int get_driver_count();
AudioDriver* get_driver(int p_driver);

_FORCE_INLINE_ AudioDriver* get_active_driver() { return active_driver; }
void set_active_driver(AudioDriver* p_driver);
_FORCE_INLINE_ AudioDriver* get_dummy_driver() { return &dummy_driver; }
} // namespace AudioDriverManager


namespace AudioServer
{
	// re-expose this here, as AudioDriver is not exposed to script
	enum SpeakerMode
	{
		SPEAKER_MODE_STEREO,
		SPEAKER_SURROUND_31,
		SPEAKER_SURROUND_51,
		SPEAKER_SURROUND_71,
	};

	enum PlaybackType
	{
		PLAYBACK_TYPE_DEFAULT,
		PLAYBACK_TYPE_STREAM,
		PLAYBACK_TYPE_SAMPLE,
		PLAYBACK_TYPE_MAX
	};

	enum
	{
		AUDIO_DATA_INVALID_ID = -1,
		MAX_CHANNELS_PER_BUS = 4,
		MAX_BUSES_PER_PLAYBACK = 6,
		LOOKAHEAD_BUFFER_SIZE = 64,
	};

	typedef void (*AudioCallback)(void* p_userdata);


	// Stereo channel buffer and effect instance state for an AudioServer mix bus.
	struct BusChannel
	{
		bool used = false;
		bool active = false;
		AudioFrame peak_volume = AudioFrame(0, 0);
		Vector<AudioFrame> buffer;
		Vector<Ref<AudioEffectInstance>> effect_instances;
		uint64_t last_mix_with_audio = 0;
	};

	// Audio effect slot attached to an AudioServer mix bus.
	struct BusEffect
	{
		Ref<AudioEffect> effect;
		bool enabled = false;
		uint64_t prof_time = 0;
	};

	// Mix bus state (routing, solo/mute/bypass flags, channels, and effect chain).
	struct Bus
	{
		String name;
		bool solo = false;
		bool mute = false;
		bool bypass = false;
		bool soloed = false;
		Vector<BusChannel> channels;
		Vector<BusEffect> effects;
		float volume_db = 0.0f;
		String send;
		int index_cache = 0;
	};

	using AudioStreamPlaybackBusDetails = Pair<FixedArray<bool, MAX_BUSES_PER_PLAYBACK>, Pair<FixedArray<String, MAX_BUSES_PER_PLAYBACK>, FixedArray<FixedArray<AudioFrame, MAX_CHANNELS_PER_BUS>, MAX_BUSES_PER_PLAYBACK>>>;

	struct AudioStreamPlaybackListNode
	{
		// The state machine for audio stream playbacks is as follows:
		// 1. The playback is created and added to the playback list in the playing state.
		// 2. The playback is (maybe) paused, and the state is set to FADE_OUT_TO_PAUSE.
		// 2.1. The playback is mixed after being paused, and the audio server thread atomically
		// sets the state to PAUSED after performing a brief fade-out.
		// 3. The playback is (maybe) deleted, and the state is set to FADE_OUT_TO_DELETION.
		// 3.1. The playback is mixed after being deleted, and the audio server thread atomically
		// sets the state to AWAITING_DELETION after performing a brief fade-out. 		NOTE: The playback
		// is not deallocated at this time because allocation and deallocation are not
		// realtime-safe.
		// 4. The playback is removed and deallocated on the main thread using the SafeList
		// maybe_cleanup method.
		enum PlaybackState
		{
			PAUSED = 0,	 // Paused. Keep this stream playback around though so it can be restarted.
			PLAYING = 1, // Playing. Fading may still be necessary if volume changes!
			FADE_OUT_TO_PAUSE = 2,	  // About to pause.
			FADE_OUT_TO_DELETION = 3, // About to stop.
			AWAITING_DELETION = 4,
		};

		// If zero or positive, a place in the stream to seek to during the next mix.
		SafeNumeric<float> setseek;
		SafeNumeric<float> pitch_scale;
		SafeNumeric<float> highshelf_gain;
		SafeNumeric<float>
			attenuation_filter_cutoff_hz; // This isn't used unless highshelf_gain is nonzero.
		AudioFilterSW::Processor filter_process[8];
		// Updating this ref after the list node is created breaks consistency guarantees, don't do
		// it!
		Ref<AudioStreamPlayback> stream_playback;
		// Playback state determines the fate of a particular AudioStreamListNode during the mix
		// step. Must be atomically replaced.
		Atomic<PlaybackState> state = AWAITING_DELETION;
		// This data should only ever be modified by an atomic replacement of the pointer.
		Atomic<AudioStreamPlaybackBusDetails*> bus_details = nullptr;
		// Previous bus details should only be accessed on the audio thread.
		AudioStreamPlaybackBusDetails* prev_bus_details = nullptr;
		// The next few samples are stored here so we have some time to fade audio out if it ends
		// abruptly at the beginning of the next mix.
		AudioFrame lookahead[LOOKAHEAD_BUFFER_SIZE];
	};

	using CallbackItem = Pair<AudioCallback, void*>;

	struct Data
	{
		uint64_t mix_time = 0;
		int mix_size = 0;

		uint32_t buffer_size = 0;
		uint64_t mix_count = 0;
		uint64_t mix_frames = 0;
#ifdef DEBUG_ENABLED
		SafeNumeric<uint64_t> prof_time;
#endif

		float channel_disable_threshold_db = 0.0f;
		uint32_t channel_disable_frames = 0;

		int channel_count = 0;
		int to_mix = 0;

		float playback_speed_scale = 1.0f;

		bool tag_used_audio_streams = false;

#ifdef DEBUG_ENABLED
		bool debug_mute = false;
#endif // DEBUG_ENABLED

		bool input_device_active = false;
		int input_buffer_ofs = 0;

		SafeList<AudioStreamPlaybackListNode*> playback_list;
		SafeList<AudioStreamPlaybackBusDetails*> bus_details_graveyard;
		SafeList<AudioStreamPlaybackBusDetails*> bus_details_graveyard_frame_old;

		Vector<Vector<AudioFrame>> temp_buffer; // temp_buffer for each level
		Vector<AudioFrame> mix_buffer;
		Vector<Bus*> buses;
		HashMap<String, Bus*> bus_map;

		SafeList<CallbackItem*> update_callback_list;
		SafeList<CallbackItem*> mix_callback_list;
		SafeList<CallbackItem*> listener_changed_callback_list;

		LocalVector<Ref<AudioSamplePlayback>> sample_playback_list;
	};

	inline Data* data = nullptr;

	void _delete_stream_playback(Ref<AudioStreamPlayback> p_playback);
	void _delete_stream_playback_list_node(AudioStreamPlaybackListNode* p_node);

	void _cleanup_lists();
	void _update_bus_effects(int p_bus);
	void init_channels_and_buffers();

	void _mix_step();
	void _mix_step_for_channel(AudioFrame* p_out_buf, AudioFrame* p_source_buf,
		AudioFrame p_vol_start, AudioFrame p_vol_final, float p_attenuation_filter_cutoff_hz,
		float p_highshelf_gain, AudioFilterSW::Processor* p_processor_l,
		AudioFilterSW::Processor* p_processor_r);

	// Should only be called on the main thread.
	AudioStreamPlaybackListNode* _find_playback_list_node(Ref<AudioStreamPlayback> p_playback);

	void _driver_process(int p_frames, int32_t* p_buffer);


	SpeakerMode get_speaker_mode();

	_FORCE_INLINE_ int get_channel_count()
	{
		switch (get_speaker_mode()) {
		case SPEAKER_MODE_STEREO:
			return 1;
		case SPEAKER_SURROUND_31:
			return 2;
		case SPEAKER_SURROUND_51:
			return 3;
		case SPEAKER_SURROUND_71:
			return 4;
		}
		ERR_FAIL_V(1);
	}

	// Do not use from outside audio thread.
	bool thread_has_channel_mix_buffer(int p_bus, int p_buffer);
	AudioFrame* thread_get_channel_mix_buffer(int p_bus, int p_buffer);
	int thread_get_mix_buffer_size();
	int thread_find_bus_index(const String& p_name);

#ifdef DEBUG_ENABLED
	void set_debug_mute(bool p_mute);
	bool get_debug_mute();
#endif // DEBUG_ENABLED

	void set_bus_count(int p_count);
	int get_bus_count();

	void remove_bus(int p_index);
	void add_bus(int p_at_pos = -1);

	void move_bus(int p_bus, int p_to_pos);

	void set_bus_name(int p_bus, const String& p_name);
	String get_bus_name(int p_bus);
	int get_bus_index(const String& p_bus_name);

	int get_bus_channels(int p_bus);

	void set_bus_volume_db(int p_bus, float p_volume_db);
	float get_bus_volume_db(int p_bus);

	void set_bus_volume_linear(int p_bus, float p_volume_linear);
	float get_bus_volume_linear(int p_bus);

	void set_bus_send(int p_bus, const String& p_send);
	String get_bus_send(int p_bus);

	void set_bus_solo(int p_bus, bool p_enable);
	bool is_bus_solo(int p_bus);

	void set_bus_mute(int p_bus, bool p_enable);
	bool is_bus_mute(int p_bus);

	void set_bus_bypass_effects(int p_bus, bool p_enable);
	bool is_bus_bypassing_effects(int p_bus);

	void add_bus_effect(int p_bus, const Ref<AudioEffect>& p_effect, int p_at_pos = -1);
	void remove_bus_effect(int p_bus, int p_effect);

	int get_bus_effect_count(int p_bus);
	Ref<AudioEffect> get_bus_effect(int p_bus, int p_effect);
	Ref<AudioEffectInstance> get_bus_effect_instance(int p_bus, int p_effect, int p_channel = 0);

	void swap_bus_effects(int p_bus, int p_effect, int p_by_effect);

	void set_bus_effect_enabled(int p_bus, int p_effect, bool p_enabled);
	bool is_bus_effect_enabled(int p_bus, int p_effect);

	float get_bus_peak_volume_left_db(int p_bus, int p_channel);
	float get_bus_peak_volume_right_db(int p_bus, int p_channel);

	bool is_bus_channel_active(int p_bus, int p_channel);

	void set_playback_speed_scale(float p_scale);
	float get_playback_speed_scale();

	// Convenience method.
	void start_playback_stream(Ref<AudioStreamPlayback> p_playback, const String& p_bus,
		Vector<AudioFrame> p_volume_db_vector, float p_start_time = 0, float p_pitch_scale = 1);
	// Expose all parameters.
	void start_playback_stream(Ref<AudioStreamPlayback> p_playback,
		const HashMap<String, Vector<AudioFrame>>& p_bus_volumes, float p_start_time = 0,
		float p_pitch_scale = 1, float p_highshelf_gain = 0, float p_attenuation_cutoff_hz = 0);
	void stop_playback_stream(Ref<AudioStreamPlayback> p_playback);

	void set_playback_bus_exclusive(
		Ref<AudioStreamPlayback> p_playback, const String& p_bus, Vector<AudioFrame> p_volumes);
	void set_playback_bus_volumes_linear(Ref<AudioStreamPlayback> p_playback,
		const HashMap<String, Vector<AudioFrame>>& p_bus_volumes);
	void set_playback_all_bus_volumes_linear(
		Ref<AudioStreamPlayback> p_playback, Vector<AudioFrame> p_volumes);
	void set_playback_pitch_scale(Ref<AudioStreamPlayback> p_playback, float p_pitch_scale);
	void set_playback_paused(Ref<AudioStreamPlayback> p_playback, bool p_paused);
	void set_playback_highshelf_params(
		Ref<AudioStreamPlayback> p_playback, float p_gain, float p_attenuation_cutoff_hz);

	bool is_playback_active(Ref<AudioStreamPlayback> p_playback);
	float get_playback_position(Ref<AudioStreamPlayback> p_playback);
	bool is_playback_paused(Ref<AudioStreamPlayback> p_playback);

	uint64_t get_mix_count();
	uint64_t get_mixed_frames();

	String get_driver_name();

	void notify_listener_changed();

	void init();
	void finish();
	void update();
	void load_default_bus_layout();

	/* MISC config */

	void lock();
	void unlock();

	SpeakerMode get_speaker_mode();
	float get_mix_rate();
	float get_input_mix_rate();

	float read_output_peak_db();

	double get_output_latency();
	double get_time_to_next_mix();
	double get_time_since_last_mix();

	void add_listener_changed_callback(AudioCallback p_callback, void* p_userdata);
	void remove_listener_changed_callback(AudioCallback p_callback, void* p_userdata);

	void add_update_callback(AudioCallback p_callback, void* p_userdata);
	void remove_update_callback(AudioCallback p_callback, void* p_userdata);

	void add_mix_callback(AudioCallback p_callback, void* p_userdata);
	void remove_mix_callback(AudioCallback p_callback, void* p_userdata);

	PackedStringArray get_output_device_list();
	String get_output_device();
	void set_output_device(const String& p_name);

	PackedStringArray get_input_device_list();
	String get_input_device();
	void set_input_device(const String& p_name);
	Error set_input_device_active(bool p_is_active);
	int get_input_frames_available();
	int get_input_buffer_length_frames();
	PackedVector2Array get_input_frames(int p_frames);

	void set_enable_tagging_used_audio_streams(bool p_enable);

#ifdef TOOLS_ENABLED
	void get_argument_options(
		const String& p_function, int p_idx, List<String>* r_options);
#endif

	PlaybackType get_default_playback_type();

	bool is_stream_registered_as_sample(const Ref<AudioStream>& p_stream);
	void register_stream_as_sample(const Ref<AudioStream>& p_stream);
	void unregister_stream_as_sample(const Ref<AudioStream>& p_stream);
	void register_sample(const Ref<AudioSample>& p_sample);
	void unregister_sample(const Ref<AudioSample>& p_sample);
	void start_sample_playback(const Ref<AudioSamplePlayback>& p_playback);
	void stop_sample_playback(const Ref<AudioSamplePlayback>& p_playback);
	void set_sample_playback_pause(const Ref<AudioSamplePlayback>& p_playback, bool p_paused);
	bool is_sample_playback_active(const Ref<AudioSamplePlayback>& p_playback);
	double get_sample_playback_position(const Ref<AudioSamplePlayback>& p_playback);
	void update_sample_playback_pitch_scale(
		const Ref<AudioSamplePlayback>& p_playback, float p_pitch_scale = 0.0f);

	void initialize();
	void finalize();
	_FORCE_INLINE_ bool is_initialized() { return data != nullptr; }

} // namespace AudioServer






struct AudioRBResampler {
	uint32_t rb_bits;
	uint32_t rb_len;
	uint32_t rb_mask;
	uint32_t read_buff_len;
	uint32_t channels;
	uint32_t src_mix_rate;
	uint32_t target_mix_rate;
	double playback_speed = 1.0;

	SafeNumeric<int> rb_read_pos;
	SafeNumeric<int> rb_write_pos;

	int32_t offset; //contains the fractional remainder of the resampler
	enum {
		MIX_FRAC_BITS = 13,
		MIX_FRAC_LEN = (1 << MIX_FRAC_BITS),
		MIX_FRAC_MASK = MIX_FRAC_LEN - 1,
	};

	float *read_buf = nullptr;
	float *rb = nullptr;

	template <int C>
	uint32_t _resample(AudioFrame *p_dest, int p_todo, int32_t p_increment);

public:
	_FORCE_INLINE_ void flush() {
		rb_read_pos.set(0);
		rb_write_pos.set(0);
		offset = 0;
	}

	_FORCE_INLINE_ bool is_ready() const {
		return rb != nullptr;
	}

	_FORCE_INLINE_ int get_total() const {
		return rb_len - 1;
	}

	_FORCE_INLINE_ int get_writer_space() const {
		int space, r, w;

		r = rb_read_pos.get();
		w = rb_write_pos.get();

		if (r == w) {
			space = rb_len - 1;
		} else if (w < r) {
			space = r - w - 1;
		} else {
			space = (rb_len - w) + (r - 1);
		}

		return space;
	}

	_FORCE_INLINE_ int get_reader_space() const {
		int space, r, w;

		r = rb_read_pos.get();
		w = rb_write_pos.get();

		if (r == w) {
			space = 0;
		} else if (w < r) {
			space = rb_len - r + w;
		} else {
			space = w - r;
		}

		return space;
	}

	_FORCE_INLINE_ bool has_data() const {
		return rb && rb_read_pos.get() != rb_write_pos.get();
	}

	_FORCE_INLINE_ float *get_write_buffer() { return read_buf; }
	_FORCE_INLINE_ void write(uint32_t p_frames) {
		ERR_FAIL_COND(p_frames >= rb_len);

		int wp = rb_write_pos.get();

		switch (channels) {
			case 1: {
				for (uint32_t i = 0; i < p_frames; i++) {
					rb[wp] = read_buf[i];
					wp = (wp + 1) & rb_mask;
				}
			} break;
			case 2: {
				for (uint32_t i = 0; i < p_frames; i++) {
					rb[(wp << 1) + 0] = read_buf[(i << 1) + 0];
					rb[(wp << 1) + 1] = read_buf[(i << 1) + 1];
					wp = (wp + 1) & rb_mask;
				}
			} break;
			case 4: {
				for (uint32_t i = 0; i < p_frames; i++) {
					rb[(wp << 2) + 0] = read_buf[(i << 2) + 0];
					rb[(wp << 2) + 1] = read_buf[(i << 2) + 1];
					rb[(wp << 2) + 2] = read_buf[(i << 2) + 2];
					rb[(wp << 2) + 3] = read_buf[(i << 2) + 3];
					wp = (wp + 1) & rb_mask;
				}
			} break;
			case 6: {
				for (uint32_t i = 0; i < p_frames; i++) {
					rb[(wp * 6) + 0] = read_buf[(i * 6) + 0];
					rb[(wp * 6) + 1] = read_buf[(i * 6) + 1];
					rb[(wp * 6) + 2] = read_buf[(i * 6) + 2];
					rb[(wp * 6) + 3] = read_buf[(i * 6) + 3];
					rb[(wp * 6) + 4] = read_buf[(i * 6) + 4];
					rb[(wp * 6) + 5] = read_buf[(i * 6) + 5];
					wp = (wp + 1) & rb_mask;
				}
			} break;
			case 8: {
				for (uint32_t i = 0; i < p_frames; i++) {
					rb[(wp << 3) + 0] = read_buf[(i << 3) + 0];
					rb[(wp << 3) + 1] = read_buf[(i << 3) + 1];
					rb[(wp << 3) + 2] = read_buf[(i << 3) + 2];
					rb[(wp << 3) + 3] = read_buf[(i << 3) + 3];
					rb[(wp << 3) + 4] = read_buf[(i << 3) + 4];
					rb[(wp << 3) + 5] = read_buf[(i << 3) + 5];
					rb[(wp << 3) + 6] = read_buf[(i << 3) + 6];
					rb[(wp << 3) + 7] = read_buf[(i << 3) + 7];
					wp = (wp + 1) & rb_mask;
				}
			} break;
		}

		rb_write_pos.set(wp);
	}

	int get_channel_count() const;

	Error setup(int p_channels, int p_src_mix_rate, int p_target_mix_rate, int p_buffer_msec, int p_minbuff_needed = -1);
	void clear();
	bool mix(AudioFrame *p_dest, int p_frames);
	int get_num_of_ready_frames();
	void set_playback_speed(double p_playback_speed);
	double get_playback_speed() const;

	AudioRBResampler();
	~AudioRBResampler();
};


class AudioStream;

class AudioSamplePlayback final
{
	VOLTAIRE_REFCOUNT_BODY(AudioSamplePlayback)

public:
	Ref<AudioStream> stream;
	Ref<AudioStreamPlayback> stream_playback;

	float offset = 0.0f;
	float pitch_scale = 1.0;
	Vector<AudioFrame> volume_vector;
	String bus;
};

class AudioSample final
{
	VOLTAIRE_REFCOUNT_BODY(AudioSample)

public:
	enum LoopMode
	{
		LOOP_DISABLED,
		LOOP_FORWARD,
		LOOP_PINGPONG,
		LOOP_BACKWARD,
	};

	Ref<AudioStream> stream;
	Vector<AudioFrame> data;
	int num_channels = 1;
	int sample_rate = 44100;
	LoopMode loop_mode = LOOP_DISABLED;
	int loop_begin = 0;
	int loop_end = 0;
};

///////////

#include <thirdparty/misc/qoa.h>

class OggPacketSequence;

/**
 * Tagged audio stream resource supporting generator, polyphonic, WAV, MP3, Ogg Vorbis, and
 * interactive streams.
 */
class AudioStream final : public Resource
{
public:
	enum Kind
	{
		KIND_EMPTY,
		KIND_GENERATOR,
		KIND_POLYPHONIC,
		KIND_WAV,
		KIND_MP3,
		KIND_OGG_VORBIS,
		KIND_INTERACTIVE,
	};

	// KIND_GENERATOR enums
	enum SourceMode
	{
		SOURCE_BUFFER,
		SOURCE_MICROPHONE,
	};

	enum GeneratorMixRate
	{
		MIX_RATE_OUTPUT,
		MIX_RATE_INPUT,
		MIX_RATE_CUSTOM,
		MIX_RATE_MAX,
	};

	// KIND_POLYPHONIC enums
	enum PolyphonicMode
	{
		MODE_POLYPHONIC,
		MODE_RANDOMIZER,
	};

	enum RandomizerPlaybackMode
	{
		PLAYBACK_RANDOM_NO_REPEATS,
		PLAYBACK_RANDOM,
		PLAYBACK_SEQUENTIAL,
	};

	// KIND_WAV enums
	enum WAVFormat
	{
		FORMAT_8_BITS,
		FORMAT_16_BITS,
		FORMAT_IMA_ADPCM,
		FORMAT_QOA,
	};

	enum WAVLoopMode
	{
		LOOP_DISABLED,
		LOOP_FORWARD,
		LOOP_PINGPONG,
		LOOP_BACKWARD,
	};

	// KIND_INTERACTIVE enums
	enum InteractiveMode
	{
		MODE_CLIPS,
		MODE_PLAYLIST,
		MODE_SYNCHRONIZED,
	};

	enum TransitionFromTime
	{
		TRANSITION_FROM_TIME_IMMEDIATE,
		TRANSITION_FROM_TIME_NEXT_BEAT,
		TRANSITION_FROM_TIME_NEXT_BAR,
		TRANSITION_FROM_TIME_END,
		TRANSITION_FROM_TIME_MAX,
	};

	enum TransitionToTime
	{
		TRANSITION_TO_TIME_SAME_POSITION,
		TRANSITION_TO_TIME_START,
		TRANSITION_TO_TIME_PREVIOUS_POSITION,
		TRANSITION_TO_TIME_MAX,
	};

	enum FadeMode
	{
		FADE_DISABLED,
		FADE_IN,
		FADE_OUT,
		FADE_CROSS,
		FADE_AUTOMATIC,
		FADE_MAX,
	};

	enum AutoAdvanceMode
	{
		AUTO_ADVANCE_DISABLED,
		AUTO_ADVANCE_ENABLED,
		AUTO_ADVANCE_RETURN_TO_HOLD,
	};

	enum
	{
		CLIP_ANY = -1,
		MAX_TAGGED_OFFSETS = 8,
	};

	/* Procedural ring-buffer or live microphone stream configuration (KIND_GENERATOR). */
	struct GeneratorData
	{
		SourceMode source_mode = SOURCE_BUFFER;
		GeneratorMixRate mix_rate_mode = MIX_RATE_CUSTOM;
		float mix_rate = 44100.0f;
		float buffer_len = 0.5f;
		HashSet<AudioStreamPlayback*> playbacks;
	};

	/* Polyphonic multi-voice mixer and weighted randomizer stream pool data (KIND_POLYPHONIC). */
	struct PolyphonicData
	{
		using PoolEntry = Pair<Ref<AudioStream>, float>;

		PolyphonicMode mode = MODE_POLYPHONIC;
		int polyphony = 32;
		AudioServer::PlaybackType playback_type = AudioServer::PlaybackType::PLAYBACK_TYPE_DEFAULT;
		HashSet<AudioStreamPlayback*> playbacks;
		Vector<PoolEntry> audio_stream_pool;
		float random_pitch_scale = 1.0f;
		float random_volume_offset_db = 0.0f;
		Ref<AudioStream> last_playback;
		RandomizerPlaybackMode playback_mode = PLAYBACK_RANDOM_NO_REPEATS;
	};

	/* Raw PCM / IMA-ADPCM / QOA wave sample buffer and loop range data (KIND_WAV). */
	struct WAVData
	{
		WAVFormat format = FORMAT_8_BITS;
		WAVLoopMode loop_mode = LOOP_DISABLED;
		bool stereo = false;
		int64_t loop_begin = 0;
		int64_t loop_end = 0;
		uint32_t mix_rate = 44100;
		TightLocalVector<uint8_t, uint64_t> data;
	};

	/* Opaque MP3 / Ogg Vorbis compressed stream payload & beat metadata (KIND_MP3, KIND_OGG_VORBIS). */
	struct CompressedData;

	/* Opaque interactive clips, transitions, playlist & synchronized stream data (KIND_INTERACTIVE). */
	struct InteractiveData;

private:
	friend class AudioStreamPlayback;

	Kind kind = KIND_EMPTY;

	uint64_t tagged_frame = 0;
	uint64_t offset_count = 0;
	float tagged_offsets[MAX_TAGGED_OFFSETS] = {};

	GeneratorData* gen_data = nullptr;
	PolyphonicData* poly_data = nullptr;
	WAVData* wav_data = nullptr;
	CompressedData* comp_data = nullptr;
	InteractiveData* inter_data = nullptr;

	Ref<AudioStreamPlayback> _instance_playback_random();
	Ref<AudioStreamPlayback> _instance_playback_no_repeats();
	Ref<AudioStreamPlayback> _instance_playback_sequential();

	void _init_interactive_data();
	void _free_interactive_data();
	void _set_interactive_loop(bool p_loop);
	Ref<AudioStreamPlayback> _instantiate_interactive_playback();
	double _get_interactive_bpm() const;
	int _get_interactive_beat_count() const;
	int _get_interactive_bar_beats() const;
	bool _has_interactive_loop() const;
	double _get_interactive_length() const;

	void _init_compressed_data();
	void _free_compressed_data();
	Ref<AudioStreamPlayback> _instantiate_compressed_playback();
	void _set_mp3_data(const Vector<uint8_t>& p_data);
	Vector<uint8_t> _get_mp3_data() const;
	void _set_compressed_loop(bool p_enable);
	double _get_compressed_bpm() const;
	bool _has_compressed_loop() const;
	int _get_compressed_bar_beats() const;
	int _get_compressed_beat_count() const;
	double _get_compressed_length() const;

public:
	Kind get_kind() const { return kind; }

	Ref<AudioStreamPlayback> instantiate_playback();

	double get_bpm() const;
	bool has_loop() const;
	int get_bar_beats() const;
	int get_beat_count() const;

	double get_length() const;
	bool is_monophonic() const;
	String get_stream_name() const;

	void tag_used(float p_offset);
	uint64_t get_tagged_frame() const;
	uint32_t get_tagged_frame_count() const;
	float get_tagged_frame_offset(int p_index) const;

	bool can_be_sampled() const;
	Ref<AudioSample> generate_sample() const;
	bool is_meta_stream() const;

	// Shared / cross-kind setters & getters (WAV / Generator / MP3 / Ogg / Interactive)
	void set_mix_rate(float p_mix_rate);
	float get_mix_rate() const;
	void set_data(const Vector<uint8_t>& p_data);
	Vector<uint8_t> get_data() const;
	void set_loop(bool p_enable);

	// KIND_GENERATOR API
	void set_source_mode(SourceMode p_mode);
	SourceMode get_source_mode() const;
	float _get_target_rate() const;
	void set_mix_rate_mode(GeneratorMixRate p_mix_rate_mode);
	GeneratorMixRate get_mix_rate_mode() const;
	void set_buffer_length(float p_seconds);
	float get_buffer_length() const;

	// KIND_POLYPHONIC API
	void set_polyphonic_mode(PolyphonicMode p_mode);
	PolyphonicMode get_polyphonic_mode() const;
	void set_polyphony(int p_voices);
	int get_polyphony() const;
	void add_stream(int p_index, Ref<AudioStream> p_stream, float p_weight = 1.0f);
	void move_stream(int p_index_from, int p_index_to);
	void remove_stream(int p_index);
	void set_stream(int p_index, Ref<AudioStream> p_stream);
	Ref<AudioStream> get_stream(int p_index) const;
	void set_stream_probability_weight(int p_index, float p_weight);
	float get_stream_probability_weight(int p_index) const;
	void set_streams_count(int p_count);
	int get_streams_count() const;
	void set_random_pitch_semitones(float p_pitch_semitones);
	float get_random_pitch_semitones() const;
	void set_random_pitch(float p_pitch_scale);
	float get_random_pitch() const;
	void set_random_volume_offset_db(float p_volume_offset_db);
	float get_random_volume_offset_db() const;
	void set_playback_mode(RandomizerPlaybackMode p_playback_mode);
	RandomizerPlaybackMode get_playback_mode() const;

	// KIND_WAV API
	void set_format(WAVFormat p_format);
	WAVFormat get_format() const;
	void set_loop_mode(WAVLoopMode p_loop_mode);
	WAVLoopMode get_loop_mode() const;
	void set_loop_begin(int p_frame);
	int get_loop_begin() const;
	void set_loop_end(int p_frame);
	int get_loop_end() const;
	void set_stereo(bool p_enable);
	bool is_stereo() const;
	Error save_to_wav(const String& p_path);

	// KIND_MP3 / KIND_OGG_VORBIS API
	static Ref<AudioStream> load_mp3_from_buffer(const Vector<uint8_t>& p_stream_data);
	static Ref<AudioStream> load_mp3_from_file(const String& p_path);
	static Ref<AudioStream> load_ogg_vorbis_from_buffer(const Vector<uint8_t>& p_stream_data);
	static Ref<AudioStream> load_ogg_vorbis_from_file(const String& p_path);
	void set_loop_offset(double p_seconds);
	double get_loop_offset() const;
	void set_bpm(double p_bpm);
	void set_beat_count(int p_beat_count);
	void set_bar_beats(int p_bar_beats);
	void set_packet_sequence(Ref<OggPacketSequence> p_packet_sequence);
	Ref<OggPacketSequence> get_packet_sequence() const;

	// KIND_INTERACTIVE API
	void set_interactive_mode(InteractiveMode p_mode);
	InteractiveMode get_interactive_mode() const;
	void set_clip_count(int p_count);
	int get_clip_count() const;
	void set_initial_clip(int p_clip);
	int get_initial_clip() const;
	void set_clip_name(int p_clip, const String& p_name);
	String get_clip_name(int p_clip) const;
	void set_clip_stream(int p_clip, const Ref<AudioStream>& p_stream);
	Ref<AudioStream> get_clip_stream(int p_clip) const;
	void set_clip_auto_advance(int p_clip, AutoAdvanceMode p_mode);
	AutoAdvanceMode get_clip_auto_advance(int p_clip) const;
	void set_clip_auto_advance_next_clip(int p_clip, int p_index);
	int get_clip_auto_advance_next_clip(int p_clip) const;
	void add_transition(int p_from_clip, int p_to_clip, TransitionFromTime p_from_time,
		TransitionToTime p_to_time, FadeMode p_fade_mode, float p_fade_beats,
		bool p_use_filler_flip = false, int p_filler_clip = -1, bool p_hold_previous = false);
	TransitionFromTime get_transition_from_time(int p_from_clip, int p_to_clip) const;
	TransitionToTime get_transition_to_time(int p_from_clip, int p_to_clip) const;
	FadeMode get_transition_fade_mode(int p_from_clip, int p_to_clip) const;
	float get_transition_fade_beats(int p_from_clip, int p_to_clip) const;
	bool is_transition_using_filler_clip(int p_from_clip, int p_to_clip) const;
	int get_transition_filler_clip(int p_from_clip, int p_to_clip) const;
	bool is_transition_holding_previous(int p_from_clip, int p_to_clip) const;
	bool has_transition(int p_from_clip, int p_to_clip) const;
	void erase_transition(int p_from_clip, int p_to_clip);
	PackedInt32Array get_transition_list() const;
	void set_stream_count(int p_count);
	int get_stream_count() const;
	void set_fade_time(float p_time);
	float get_fade_time() const;
	void set_shuffle(bool p_shuffle);
	bool get_shuffle() const;
	void set_list_stream(int p_stream_index, Ref<AudioStream> p_stream);
	Ref<AudioStream> get_list_stream(int p_stream_index) const;
	void set_sync_stream(int p_stream_index, Ref<AudioStream> p_stream);
	Ref<AudioStream> get_sync_stream(int p_stream_index) const;
	void set_sync_stream_volume(int p_stream_index, float p_db);
	float get_sync_stream_volume(int p_stream_index) const;
#ifdef TOOLS_ENABLED
	String _get_streams_hint() const;
#endif

	static void _compress_ima_adpcm(const Vector<float>& p_data, Vector<uint8_t>& r_dst_data)
	{
		static const int16_t _ima_adpcm_step_table[89] = {7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19,
			21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88, 97, 107, 118, 130, 143,
			157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658, 724,
			796, 876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024,
			3327, 3660, 4026, 4428, 4871, 5358, 5894, 6484, 7132, 7845, 8630, 9493, 10442, 11487,
			12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767};

		static const int8_t _ima_adpcm_index_table[16] = {
			-1, -1, -1, -1, 2, 4, 6, 8, -1, -1, -1, -1, 2, 4, 6, 8};

		int datalen = p_data.size();
		int datamax = datalen;
		if (datalen & 1) {
			datalen++;
		}

		r_dst_data.resize(datalen / 2 + 4);
		uint8_t* w = r_dst_data.ptrw();

		int i, step_idx = 0, prev = 0;
		uint8_t* out = w;
		const float* in = p_data.ptr();

		*(out++) = 0;
		*(out++) = 0;
		*(out++) = 0;
		*(out++) = 0;

		for (i = 0; i < datalen; i++) {
			int step, diff, vpdiff, mask;
			uint8_t nibble;
			int16_t xm_sample = (i >= datamax) ? 0 : CLAMP(in[i] * 32767.0, -32768, 32767);

			diff = (int)xm_sample - prev;
			nibble = 0;
			step = _ima_adpcm_step_table[step_idx];
			vpdiff = step >> 3;
			if (diff < 0) {
				nibble = 8;
				diff = -diff;
			}
			mask = 4;
			while (mask) {
				if (diff >= step) {
					nibble |= mask;
					diff -= step;
					vpdiff += step;
				}
				step >>= 1;
				mask >>= 1;
			}

			if (nibble & 8) {
				prev -= vpdiff;
			} else {
				prev += vpdiff;
			}
			prev = CLAMP(prev, -32768, 32767);
			step_idx = CLAMP(step_idx + _ima_adpcm_index_table[nibble], 0, 88);

			if (i & 1) {
				*out |= nibble << 4;
				out++;
			} else {
				*out = nibble;
			}
		}
	}

	static void _compress_qoa(
		const Vector<float>& p_data, Vector<uint8_t>& dst_data, qoa_desc* p_desc)
	{
		uint32_t frames_len = (p_desc->samples + QOA_FRAME_LEN - 1) / QOA_FRAME_LEN *
							  (QOA_LMS_LEN * 4 * p_desc->channels + 8);
		uint32_t slices_len =
			(p_desc->samples + QOA_SLICE_LEN - 1) / QOA_SLICE_LEN * 8 * p_desc->channels;
		dst_data.resize(8 + frames_len + slices_len);

		for (uint32_t c = 0; c < p_desc->channels; c++) {
			memset(p_desc->lms[c].history, 0, sizeof(p_desc->lms[c].history));
			memset(p_desc->lms[c].weights, 0, sizeof(p_desc->lms[c].weights));
			p_desc->lms[c].weights[2] = -(1 << 13);
			p_desc->lms[c].weights[3] = (1 << 14);
		}

		TightLocalVector<int16_t> data16;
		data16.resize(QOA_FRAME_LEN * p_desc->channels);

		uint8_t* dst_ptr = dst_data.ptrw();
		dst_ptr += qoa_encode_header(p_desc, dst_data.ptrw());

		uint32_t frame_len = QOA_FRAME_LEN;
		for (uint32_t s = 0; s < p_desc->samples; s += frame_len) {
			frame_len = MIN(frame_len, p_desc->samples - s);
			for (uint32_t i = 0; i < frame_len * p_desc->channels; i++) {
				data16[i] = CLAMP(p_data[s * p_desc->channels + i] * 32767.0, -32768, 32767);
			}
			dst_ptr += qoa_encode_frame(data16.ptr(), p_desc, frame_len, dst_ptr);
		}
	}

	explicit AudioStream(Kind p_kind = KIND_EMPTY);
	~AudioStream();
};

/**
 * Tagged audio stream playback state for active stream instances.
 */
class AudioStreamPlayback final
{
	VOLTAIRE_REFCOUNT_BODY(AudioStreamPlayback)

public:
	enum Kind
	{
		KIND_EMPTY,
		KIND_GENERATOR,
		KIND_POLYPHONIC,
		KIND_WAV,
		KIND_COMPRESSED,
		KIND_INTERACTIVE,
	};

	typedef int64_t PolyphonicID;

	enum
	{
		INVALID_ID = -1,
		FP_BITS = 16, // fixed-point fraction bits used for cubic resampling
		FP_LEN = (1 << FP_BITS),
		FP_MASK = FP_LEN - 1,
		INTERNAL_BUFFER_LEN = 128,
		CUBIC_INTERP_HISTORY = 4,
	};

	/* Procedural ring-buffer & microphone playback state (KIND_GENERATOR). */
	struct GeneratorState
	{
		Ref<AudioStream> generator;
		RingBuffer<AudioFrame> buffer;
		int skips = 0;
		bool active = false;
		bool using_microphone = false;
		float mixed = 0.0f;
		unsigned int input_ofs = 0;
	};

	/* Single active voice slot inside a polyphonic mixer (KIND_POLYPHONIC). */
	struct PolyphonicVoice
	{
		SafeFlag active;
		SafeFlag pending_play;
		SafeFlag finish_request;
		float play_offset = 0.0f;
		float pitch_scale = 1.0f;
		Ref<AudioStream> stream;
		Ref<AudioStreamPlayback> stream_playback;
		float prev_volume_db = 0.0f;
		float volume_db = 0.0f;
		uint32_t id = 0;

		PolyphonicVoice() : active(false), pending_play(false), finish_request(false) {}
	};

	/* Polyphonic multi-voice mixer & randomizer playback state (KIND_POLYPHONIC). */
	struct PolyphonicState
	{
		AudioStream::PolyphonicMode mode = AudioStream::MODE_POLYPHONIC;
		Ref<AudioStream> parent_stream;
		LocalVector<PolyphonicVoice> streams;
		AudioFrame mix_buffer[INTERNAL_BUFFER_LEN];
		bool active = false;
		uint32_t id_counter = 1;
		Ref<AudioStreamPlayback> randomizer_playback;
		Ref<AudioStreamPlayback> randomizer_playing;
		float pitch_scale = 1.0f;
		float volume_scale = 1.0f;
	};

	/* Raw PCM / IMA-ADPCM / QOA wave sample decoder state (KIND_WAV). */
	struct WAVState
	{
		int16_t ima_step_index[2] = {};
		int32_t ima_predictor[2] = {};
		int16_t ima_loop_step_index[2] = {};
		int32_t ima_loop_predictor[2] = {};
		int32_t ima_last_nibble[2] = {};
		int32_t ima_loop_pos[2] = {};
		int32_t ima_window_ofs[2] = {};
		qoa_desc qoa_desc_val = {};
		uint64_t qoa_data_ofs = 0;
		uint32_t qoa_frame_len = 0;
		TightLocalVector<int16_t> qoa_dec;
		int64_t offset = 0;
		int8_t sign = 1;
		bool active = false;
		Ref<AudioStream> base;
	};

	/* Opaque MP3 / Ogg Vorbis streaming decoder state (KIND_COMPRESSED). */
	struct CompressedState;

	/* Opaque interactive clips, playlist & synchronized mixer state (KIND_INTERACTIVE). */
	struct InteractiveState;

private:
	friend class AudioStream;

	Kind kind = KIND_EMPTY;

	// Cubic resampler buffer state (used by KIND_GENERATOR, KIND_WAV, KIND_COMPRESSED)
	AudioFrame internal_buffer[INTERNAL_BUFFER_LEN + CUBIC_INTERP_HISTORY];
	unsigned int internal_buffer_end = (unsigned int)-1;
	uint64_t mix_offset = 0;

	// Hardware sample playback association
	bool _is_sample = false;
	Ref<AudioSamplePlayback> sample_playback;

	GeneratorState* gen_state = nullptr;
	PolyphonicState* poly_state = nullptr;
	WAVState* wav_state = nullptr;
	CompressedState* comp_state = nullptr;
	InteractiveState* inter_state = nullptr;

	void begin_resample();
	int _mix_resampled(AudioFrame* p_buffer, float p_rate_scale, int p_frames);
	int _mix_internal(AudioFrame* p_buffer, int p_frames);
	int _mix_wav_internal(AudioFrame* p_buffer, int p_frames);
	void _start_wav(double p_from_pos);
	void _seek_wav(double p_time);

	template <typename Depth, bool is_stereo, bool is_ima_adpcm, bool is_qoa>
	void _decode_wav_samples(const Depth* p_src, AudioFrame* p_dst, int64_t& p_offset,
		int8_t& p_increment, uint32_t p_amount);

	PolyphonicVoice* _find_polyphonic_stream(int64_t p_id);
	const PolyphonicVoice* _find_polyphonic_stream(int64_t p_id) const;

	void _init_compressed_state();
	void _free_compressed_state();
	int _mix_compressed_internal(AudioFrame* p_buffer, int p_frames);
	float _get_compressed_sampling_rate() const;
	void _start_compressed(double p_from_pos);
	void _stop_compressed();
	bool _is_compressed_playing() const;
	int _get_compressed_loop_count() const;
	double _get_compressed_playback_position() const;
	void _seek_compressed(double p_time);
	void _tag_compressed_streams();

	void _init_interactive_state();
	void _free_interactive_state();
	void _update_interactive_playback_instances();
	void _start_interactive(double p_from_pos);
	void _stop_interactive();
	void _seek_interactive(double p_time);
	int _mix_interactive(AudioFrame* p_buffer, float p_rate_scale, int p_frames);
	void _tag_interactive_streams();
	int _get_interactive_loop_count() const;
	double _get_interactive_playback_position() const;
	bool _is_interactive_playing() const;

protected:
	PackedVector2Array _mix_audio_bind(float p_rate_scale, int p_frames);

public:
	Kind get_kind() const { return kind; }

	void start(double p_from_pos = 0.0);
	void stop();
	bool is_playing() const;

	int get_loop_count() const;

	double get_playback_position() const;
	void seek(double p_time);

	void tag_used_streams();

	int mix(AudioFrame* p_buffer, float p_rate_scale, int p_frames);
	float get_stream_sampling_rate() const;

	void set_is_sample(bool p_is_sample) { _is_sample = p_is_sample; }
	bool get_is_sample() const { return _is_sample; }
	Ref<AudioSamplePlayback> get_sample_playback() const { return sample_playback; }
	void set_sample_playback(const Ref<AudioSamplePlayback>& p_playback);

	Vector<AudioFrame> mix_audio(float p_rate_scale, int p_frames);
	void start_playback(double p_from_pos = 0.0);
	void stop_playback();
	void seek_playback(double p_time);

	// KIND_GENERATOR playback API
	bool push_frame(const Vector2& p_frame);
	bool can_push_buffer(int p_frames) const;
	bool push_buffer(const PackedVector2Array& p_frames);
	int get_frames_available() const;
	int get_skips() const;
	void clear_buffer();

	// KIND_POLYPHONIC playback API
	PolyphonicID play_stream(const Ref<AudioStream>& p_stream, float p_from_offset = 0.0f,
		float p_volume_db = 0.0f, float p_pitch_scale = 1.0f,
		AudioServer::PlaybackType p_playback_type =
			AudioServer::PlaybackType::PLAYBACK_TYPE_DEFAULT,
		const String& p_bus = "Master");
	void set_stream_volume(PolyphonicID p_stream_id, float p_volume_db);
	void set_stream_pitch_scale(PolyphonicID p_stream_id, float p_pitch_scale);
	bool is_stream_playing(PolyphonicID p_stream_id) const;
	void stop_stream(PolyphonicID p_stream_id);

	// KIND_INTERACTIVE playback API
	void switch_to_clip_by_name(const String& p_name);
	void switch_to_clip(int p_index);
	int get_current_clip_index() const;

	explicit AudioStreamPlayback(Kind p_kind = KIND_EMPTY);
	~AudioStreamPlayback();
};





class MovieWriter final
{
public:
	enum Format
	{
		FORMAT_PNG_WAV,
		FORMAT_OGV,
		FORMAT_MJPEG,
	};

	struct OGVState;

private:
	enum
	{
		MAX_WRITERS = 8,
		MAX_TRAILING_ZEROS = 8,
	};

	Format format = FORMAT_PNG_WAV;
	uint64_t fps = 0;
	uint64_t mix_rate = 48000;
	AudioServer::SpeakerMode speaker_mode = AudioServer::SPEAKER_MODE_STEREO;
	uint32_t audio_channels = 0;
	uint32_t audio_bit_depth = 16;
	uint32_t frame_count = 0;
	uint32_t audio_block_size = 0;
	uint32_t wav_data_size_pos = 0;
	float quality = 0.75f;

	Vector2i movie_size;
	float cpu_time = 0.0f;
	float gpu_time = 0.0f;
	uint64_t encoding_time_usec = 0;

	String project_name;
	String base_path;
	LocalVector<int32_t> audio_mix_buffer;
	Vector<uint32_t> jpg_frame_sizes;

	uint64_t total_frames_ofs = 0;
	uint64_t total_frames_ofs2 = 0;
	uint64_t total_frames_ofs3 = 0;
	uint64_t total_audio_frames_ofs4 = 0;
	uint64_t movi_data_ofs = 0;

	Ref<FileAccess> f;
	OGVState* ogv = nullptr;

	static MovieWriter* writers[MAX_WRITERS];
	static uint32_t writer_count;

	String zeros_str(uint32_t p_index);
	Error _write_begin_ogv(const Size2i& p_movie_size, uint32_t p_fps, const String& p_base_path);
	Error _write_frame_ogv(const Ref<Image>& p_image, const int32_t* p_audio_data);
	void _write_end_ogv();
	Error _write_begin_mjpeg(const Size2i& p_movie_size, uint32_t p_fps, const String& p_base_path);
	Error _write_frame_mjpeg(const Ref<Image>& p_image, const int32_t* p_audio_data);
	void _write_end_mjpeg();

public:
	explicit MovieWriter(Format p_format = FORMAT_PNG_WAV);
	~MovieWriter();

	uint32_t get_audio_mix_rate() const { return (uint32_t)mix_rate; }
	AudioServer::SpeakerMode get_audio_speaker_mode() const { return speaker_mode; }

	Error write_begin(const Size2i& p_movie_size, uint32_t p_fps, const String& p_base_path);
	Error write_frame(const Ref<Image>& p_image, const int32_t* p_audio_data);
	void write_end();

	bool handles_file(const String& p_path) const;
	void get_supported_extensions(List<String>* r_extensions) const;

	static void add_writer(MovieWriter* p_writer);
	static MovieWriter* find_writer_for_file(const String& p_file);

	void begin(const Size2i& p_movie_size, uint32_t p_fps, const String& p_base_path);
	void add_frame();
	void end();
};

