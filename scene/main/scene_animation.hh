/**************************************************************************/
/*  scene_animation.hh                                                    */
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

#ifndef SCENE_ANIMATION_H
#define SCENE_ANIMATION_H

#include "scene/main/scene_tree.hh"
#include "core/io/ip.hh"
#include "core/string/ustring.hh"

#define ANIM_MIN_LENGTH 0.001

class Animation : public Resource
{
public:
	typedef uint64_t TrackCacheID;

	static inline String PARAMETERS_BASE_PATH = "parameters/";
	static constexpr real_t DEFAULT_STEP = 1.0 / 30;

	enum TrackType : uint8_t
	{
		TYPE_VALUE,		  // Set a value in a property, can be interpolated.
		TYPE_POSITION_3D, // Position 3D track, can be compressed.
		TYPE_ROTATION_3D, // Rotation 3D track, can be compressed.
		TYPE_SCALE_3D,	  // Scale 3D track, can be compressed.
		TYPE_BLEND_SHAPE, // Blend Shape track, can be compressed.
		TYPE_METHOD,	  // Call any method on a specific node.
		TYPE_BEZIER,	  // Bezier curve.
		TYPE_AUDIO,
		TYPE_ANIMATION,
	};

	enum InterpolationType : uint8_t
	{
		INTERPOLATION_NEAREST,
		INTERPOLATION_LINEAR,
		INTERPOLATION_CUBIC,
		INTERPOLATION_LINEAR_ANGLE,
		INTERPOLATION_CUBIC_ANGLE,
	};

	enum UpdateMode : uint8_t
	{
		UPDATE_CONTINUOUS,
		UPDATE_DISCRETE,
		UPDATE_CAPTURE,
	};

	enum LoopMode : uint8_t
	{
		LOOP_NONE,
		LOOP_LINEAR,
		LOOP_PINGPONG,
	};

	// LoopedFlag is used in Animataion to "process the keys at both ends correct".
	enum LoopedFlag : uint8_t
	{
		LOOPED_FLAG_NONE,
		LOOPED_FLAG_END,
		LOOPED_FLAG_START,
	};

	enum FindMode : uint8_t
	{
		FIND_MODE_NEAREST,
		FIND_MODE_APPROX,
		FIND_MODE_EXACT,
	};

#ifdef TOOLS_ENABLED
	enum HandleMode
	{
		HANDLE_MODE_FREE,
		HANDLE_MODE_LINEAR,
		HANDLE_MODE_BALANCED,
		HANDLE_MODE_MIRRORED,
	};

	enum HandleSetMode
	{
		HANDLE_SET_MODE_NONE,
		HANDLE_SET_MODE_RESET,
		HANDLE_SET_MODE_AUTO,
	};
#endif // TOOLS_ENABLED

	template <typename T> struct TKey
	{
		real_t transition = 1.0;
		double time = 0.0; // Time in secs.
		T value;
	};


	using BezierKey = Pair<Pair<Vector2, Vector2>, Pair<real_t, int>>;

	using AudioKey = Pair<Ref<Resource>, Vector2>;

	struct Track
	{
		TrackType type = TrackType::TYPE_ANIMATION;
		InterpolationType interpolation = INTERPOLATION_LINEAR;
		UpdateMode update_mode = UPDATE_CONTINUOUS;
		bool loop_wrap = true;
		NodePath path; // Path to something.
		String concatenated_path;
		bool imported = false;
		bool enabled = true;
		bool use_blend = true;
		int32_t compressed_track = -1;

		LocalVector<TKey<Vector3>> positions;
		LocalVector<TKey<Quaternion>> rotations;
		LocalVector<TKey<Vector3>> scales;
		LocalVector<TKey<float>> blend_shapes;
		LocalVector<TKey<BezierKey>> bezier_values;
		LocalVector<TKey<AudioKey>> audio_values;
		LocalVector<TKey<String>> animation_values;

		TrackCacheID get_unique_id() const
		{
			uint64_t h = concatenated_path.hash();
			return (TrackCacheID)((h << 8) | (uint8_t)type);
		}

		Track() = default;
		explicit Track(TrackType p_type) : type(p_type) {}
		~Track() = default;
	};

private:
	const int32_t POSITION_TRACK_SIZE = 5;
	const int32_t ROTATION_TRACK_SIZE = 6;
	const int32_t SCALE_TRACK_SIZE = 5;
	const int32_t BLEND_SHAPE_TRACK_SIZE = 3;

	/* Marker */

	using MarkerKey = Pair<double, String>;

	LocalVector<MarkerKey> marker_names;  // time -> name
	HashMap<String, double> marker_times; // name -> time
	HashMap<String, Color> marker_colors; // name -> color

	LocalVector<Track*> tracks;
#ifdef TOOLS_ENABLED
	HashSet<String> folded_groups;
	bool folded_groups_dirty =
		false; // Set when changing folding state to access .cfg to store the state.
#endif		   // TOOLS_ENABLED

	template <typename T, typename V> int _insert(double p_time, T& p_keys, const V& p_value);

	int _marker_insert(double p_time, LocalVector<MarkerKey>& p_keys, const MarkerKey& p_value);
	int _marker_find(const LocalVector<MarkerKey>& p_keys, double p_time) const;

	template <typename K>
	inline int _find(const LocalVector<K>& p_keys, double p_time, bool p_backward = false,
		bool p_limit = false) const;

	_FORCE_INLINE_ Vector3 _interpolate(const Vector3& p_a, const Vector3& p_b, real_t p_c) const;
	_FORCE_INLINE_ Quaternion _interpolate(
		const Quaternion& p_a, const Quaternion& p_b, real_t p_c) const;

	_FORCE_INLINE_ Vector3 _cubic_interpolate_in_time(const Vector3& p_pre_a, const Vector3& p_a,
		const Vector3& p_b, const Vector3& p_post_b, real_t p_c, real_t p_pre_a_t, real_t p_b_t,
		real_t p_post_b_t) const;
	_FORCE_INLINE_ Quaternion _cubic_interpolate_in_time(const Quaternion& p_pre_a,
		const Quaternion& p_a, const Quaternion& p_b, const Quaternion& p_post_b, real_t p_c,
		real_t p_pre_a_t, real_t p_b_t, real_t p_post_b_t) const;
	_FORCE_INLINE_ real_t _cubic_interpolate_in_time(const real_t& p_pre_a, const real_t& p_a,
		const real_t& p_b, const real_t& p_post_b, real_t p_c, real_t p_pre_a_t, real_t p_b_t,
		real_t p_post_b_t) const;

	template <typename T>
	_FORCE_INLINE_ T _interpolate(const LocalVector<TKey<T>>& p_keys, double p_time,
		InterpolationType p_interp, bool p_loop_wrap, bool* p_ok, bool p_backward = false) const;

	template <typename T>
	_FORCE_INLINE_ void _track_get_key_indices_in_range(const LocalVector<T>& p_array,
		double from_time, double to_time, LocalVector<int>* r_indices, bool p_is_backward) const;

	double length = 1.0;
	real_t step = DEFAULT_STEP;
	LoopMode loop_mode = LOOP_NONE;
	bool capture_included = false;
	void _check_capture_included();

	enum
	{
		COMPRESSION_BLEND_SHAPE_RANGE = 8
	};

	using CompressionPage = Pair<Vector<uint8_t>, double>;

	uint32_t compression_fps = 120;
	LocalVector<CompressionPage> compression_pages;
	LocalVector<AABB> compression_bounds;
	bool compression_enabled = false;

	Vector3i _compress_key(
		uint32_t p_track, const AABB& p_bounds, int32_t p_key = -1, float p_time = 0.0);
	bool _rotation_interpolate_compressed(
		uint32_t p_compressed_track, double p_time, Quaternion& r_ret) const;
	bool _pos_scale_interpolate_compressed(
		uint32_t p_compressed_track, double p_time, Vector3& r_ret) const;
	bool _blend_shape_interpolate_compressed(
		uint32_t p_compressed_track, double p_time, float& r_ret) const;
	template <uint32_t COMPONENTS>
	bool _fetch_compressed(uint32_t p_compressed_track, double p_time, Vector3i& r_current_value,
		double& r_current_time, Vector3i& r_next_value, double& r_next_time,
		uint32_t* key_index = nullptr) const;
	template <uint32_t COMPONENTS>
	bool _fetch_compressed_by_index(
		uint32_t p_compressed_track, int p_index, Vector3i& r_value, double& r_time) const;
	int _get_compressed_key_count(uint32_t p_compressed_track) const;
	template <uint32_t COMPONENTS>
	void _get_compressed_key_indices_in_range(uint32_t p_compressed_track, double p_time,
		double p_delta, LocalVector<int>* r_indices) const;
	_FORCE_INLINE_ Quaternion _uncompress_quaternion(const Vector3i& p_value) const;
	_FORCE_INLINE_ Vector3 _uncompress_pos_scale(
		uint32_t p_compressed_track, const Vector3i& p_value) const;
	_FORCE_INLINE_ float _uncompress_blend_shape(const Vector3i& p_value) const;

private:
	bool _float_track_optimize_key(const TKey<float> t0, const TKey<float> t1, const TKey<float> t2,
		real_t p_allowed_velocity_err, real_t p_allowed_precision_error, bool p_is_nearest);
	bool _vector2_track_optimize_key(const TKey<Vector2> t0, const TKey<Vector2> t1,
		const TKey<Vector2> t2, real_t p_allowed_velocity_err, real_t p_allowed_angular_error,
		real_t p_allowed_precision_error, bool p_is_nearest);
	bool _vector3_track_optimize_key(const TKey<Vector3> t0, const TKey<Vector3> t1,
		const TKey<Vector3> t2, real_t p_allowed_velocity_err, real_t p_allowed_angular_error,
		real_t p_allowed_precision_error, bool p_is_nearest);
	bool _quaternion_track_optimize_key(const TKey<Quaternion> t0, const TKey<Quaternion> t1,
		const TKey<Quaternion> t2, real_t p_allowed_velocity_err, real_t p_allowed_angular_error,
		real_t p_allowed_precision_error, bool p_is_nearest);

	void _position_track_optimize(int p_idx, real_t p_allowed_velocity_err,
		real_t p_allowed_angular_err, real_t p_allowed_precision_error);
	void _rotation_track_optimize(int p_idx, real_t p_allowed_velocity_err,
		real_t p_allowed_angular_error, real_t p_allowed_precision_error);
	void _scale_track_optimize(int p_idx, real_t p_allowed_velocity_err,
		real_t p_allowed_angular_err, real_t p_allowed_precision_error);
	void _blend_shape_track_optimize(
		int p_idx, real_t p_allowed_velocity_err, real_t p_allowed_precision_error);
	void _value_track_optimize(int p_idx, real_t p_allowed_velocity_err,
		real_t p_allowed_angular_err, real_t p_allowed_precision_error);

protected:
	virtual void reset_state() override;

	static bool inform_variant_array(
		int& r_min, int& r_max); // Returns true if max and min are swapped.

#ifndef DISABLE_DEPRECATED
	Vector3 _position_track_interpolate_bind_compat_86629(int p_track, double p_time) const;
	Quaternion _rotation_track_interpolate_bind_compat_86629(int p_track, double p_time) const;
	Vector3 _scale_track_interpolate_bind_compat_86629(int p_track, double p_time) const;
	float _blend_shape_track_interpolate_bind_compat_86629(int p_track, double p_time) const;
	int _track_find_key_bind_compat_92861(
		int p_track, double p_time, FindMode p_find_mode = FIND_MODE_NEAREST) const;
	static void _bind_compatibility_methods();
#endif // DISABLE_DEPRECATED

public:
	int add_track(TrackType p_type, int p_at_pos = -1);
	void remove_track(int p_track);

	_FORCE_INLINE_ const LocalVector<Track*>& get_tracks() { return tracks; }

	bool is_capture_included() const;

	int get_track_count() const;
	TrackType track_get_type(int p_track) const;

	void track_set_path(int p_track, const NodePath& p_path);
	NodePath track_get_path(int p_track) const;
	int find_track(const NodePath& p_path, const TrackType p_type) const;

	TrackCacheID track_get_unique_id(int p_track) const;

	void track_move_up(int p_track);
	void track_move_down(int p_track);
	void track_move_to(int p_track, int p_to_index);
	void track_swap(int p_track, int p_with_track);

	void track_set_imported(int p_track, bool p_imported);
	bool track_is_imported(int p_track) const;

	void track_set_enabled(int p_track, bool p_enabled);
	bool track_is_enabled(int p_track) const;

	void track_set_key_transition(int p_track, int p_key_idx, real_t p_transition);
	void track_set_key_time(int p_track, int p_key_idx, double p_time);
	int track_find_key(int p_track, double p_time, FindMode p_find_mode = FIND_MODE_NEAREST,
		bool p_limit = false, bool p_backward = false) const;
	void track_remove_key(int p_track, int p_idx);
	void track_remove_key_at_time(int p_track, double p_time);
	int track_get_key_count(int p_track) const;
	double track_get_key_time(int p_track, int p_key_idx) const;
	real_t track_get_key_transition(int p_track, int p_key_idx) const;
	bool track_is_compressed(int p_track) const;

	int position_track_insert_key(int p_track, double p_time, const Vector3& p_position);
	Error position_track_get_key(int p_track, int p_key, Vector3* r_position) const;
	Error try_position_track_interpolate(
		int p_track, double p_time, Vector3* r_interpolation, bool p_backward = false) const;
	Vector3 position_track_interpolate(int p_track, double p_time, bool p_backward = false) const;

	int rotation_track_insert_key(int p_track, double p_time, const Quaternion& p_rotation);
	Error rotation_track_get_key(int p_track, int p_key, Quaternion* r_rotation) const;
	Error try_rotation_track_interpolate(
		int p_track, double p_time, Quaternion* r_interpolation, bool p_backward = false) const;
	Quaternion rotation_track_interpolate(
		int p_track, double p_time, bool p_backward = false) const;

	int scale_track_insert_key(int p_track, double p_time, const Vector3& p_scale);
	Error scale_track_get_key(int p_track, int p_key, Vector3* r_scale) const;
	Error try_scale_track_interpolate(
		int p_track, double p_time, Vector3* r_interpolation, bool p_backward = false) const;
	Vector3 scale_track_interpolate(int p_track, double p_time, bool p_backward = false) const;

	int blend_shape_track_insert_key(int p_track, double p_time, float p_blend);
	Error blend_shape_track_get_key(int p_track, int p_key, float* r_blend) const;
	Error try_blend_shape_track_interpolate(
		int p_track, double p_time, float* r_blend, bool p_backward = false) const;
	float blend_shape_track_interpolate(int p_track, double p_time, bool p_backward = false) const;

	void track_set_interpolation_type(int p_track, InterpolationType p_interp);
	InterpolationType track_get_interpolation_type(int p_track) const;

	int bezier_track_insert_key(int p_track, double p_time, real_t p_value,
		const Vector2& p_in_handle, const Vector2& p_out_handle);
	void bezier_track_set_key_value(int p_track, int p_index, real_t p_value);
	void bezier_track_set_key_in_handle(int p_track, int p_index, const Vector2& p_handle,
		real_t p_balanced_value_time_ratio = 1.0);
	void bezier_track_set_key_out_handle(int p_track, int p_index, const Vector2& p_handle,
		real_t p_balanced_value_time_ratio = 1.0);
	real_t bezier_track_get_key_value(int p_track, int p_index) const;
	Vector2 bezier_track_get_key_in_handle(int p_track, int p_index) const;
	Vector2 bezier_track_get_key_out_handle(int p_track, int p_index) const;
#ifdef TOOLS_ENABLED
	void bezier_track_set_key_handle_mode(int p_track, int p_index, HandleMode p_mode,
		HandleSetMode p_set_mode = HANDLE_SET_MODE_NONE);
	HandleMode bezier_track_get_key_handle_mode(int p_track, int p_index) const;
	bool bezier_track_calculate_handles(int p_track, int p_index, HandleMode p_mode,
		HandleSetMode p_set_mode, Vector2* r_in_handle, Vector2* r_out_handle);
	bool bezier_track_calculate_handles(float p_time, float p_prev_time, float p_prev_value,
		float p_next_time, float p_next_value, HandleMode p_mode, HandleSetMode p_set_mode,
		Vector2* r_in_handle, Vector2* r_out_handle);
#endif // TOOLS_ENABLED

	real_t bezier_track_interpolate(int p_track, double p_time) const;

	int audio_track_insert_key(int p_track, double p_time, const Ref<Resource>& p_stream,
		real_t p_start_offset = 0, real_t p_end_offset = 0);
	void audio_track_set_key_stream(int p_track, int p_key, const Ref<Resource>& p_stream);
	void audio_track_set_key_start_offset(int p_track, int p_key, real_t p_offset);
	void audio_track_set_key_end_offset(int p_track, int p_key, real_t p_offset);
	Ref<Resource> audio_track_get_key_stream(int p_track, int p_key) const;
	real_t audio_track_get_key_start_offset(int p_track, int p_key) const;
	real_t audio_track_get_key_end_offset(int p_track, int p_key) const;
	void audio_track_set_use_blend(int p_track, bool p_enable);
	bool audio_track_is_use_blend(int p_track) const;

	int animation_track_insert_key(int p_track, double p_time, const String& p_animation);
	void animation_track_set_key_animation(int p_track, int p_key, const String& p_animation);
	String animation_track_get_key_animation(int p_track, int p_key) const;

	void track_set_interpolation_loop_wrap(int p_track, bool p_enable);
	bool track_get_interpolation_loop_wrap(int p_track) const;

	void value_track_set_update_mode(int p_track, UpdateMode p_mode);
	UpdateMode value_track_get_update_mode(int p_track) const;

	String method_track_get_name(int p_track, int p_key_idx) const;

	void track_get_key_indices_in_range(int p_track, double p_time, double p_delta, double p_start,
		double p_end, LocalVector<int>* r_indices,
		Animation::LoopedFlag p_looped_flag = Animation::LOOPED_FLAG_NONE) const;

	void add_marker(const String& p_name, double p_time);
	void remove_marker(const String& p_name);
	bool has_marker(const String& p_name) const;
	String get_marker_at_time(double p_time) const;
	String get_next_marker(double p_time) const;
	String get_prev_marker(double p_time) const;
	double get_marker_time(const String& p_time) const;
	PackedStringArray get_marker_names() const;
	Color get_marker_color(const String& p_name) const;
	void set_marker_color(const String& p_name, const Color& p_color);

	void set_length(double p_length);

	_FORCE_INLINE_ double get_length() const { return length; }

	void set_loop_mode(LoopMode p_loop_mode);

	_FORCE_INLINE_ LoopMode get_loop_mode() const { return loop_mode; }

	void set_step(real_t p_step);
	real_t get_step() const;

	void clear();

	void optimize(real_t p_allowed_velocity_err = 0.01, real_t p_allowed_angular_err = 0.01,
		int p_precision = 3);
	void compress(uint32_t p_page_size = 8192, uint32_t p_fps = 120,
		float p_split_tolerance =
			4.0); // 4.0 seems to be the split tolerance sweet spot from many tests.

#ifdef TOOLS_ENABLED
	const HashSet<String>& editor_get_folded_groups() const { return folded_groups; }

	void editor_clear_folded_groups() { folded_groups.clear(); }

	void editor_add_folded_group(const String& p_group_name) { folded_groups.insert(p_group_name); }

	void editor_remove_folded_group(const String& p_group_name)
	{
		folded_groups.erase(p_group_name);
	}

	bool editor_is_group_folded(const String& p_group_name) const
	{
		return folded_groups.has(p_group_name);
	}

	void editor_set_group_folded(const String& p_group_name, bool p_folded)
	{
		if (editor_is_group_folded(p_group_name) == p_folded) {
			return; // Do nothing.
		}
		if (p_folded) {
			editor_add_folded_group(p_group_name);
		}
		else {
			editor_remove_folded_group(p_group_name);
		}
		folded_groups_dirty = true;
	}

	bool editor_is_folding_dirty() const { return folded_groups_dirty; }

	void editor_set_folding_dirty(bool p_dirty) { folded_groups_dirty = p_dirty; }
#endif // TOOLS_ENABLED

	// Helper functions for Rotation.
	static double interpolate_via_rest(double p_from, double p_to, double p_weight,
		double p_rest = 0.0); // Deterministic slerp to prevent to cross the inverted rest axis.
	static Quaternion interpolate_via_rest(const Quaternion& p_from, const Quaternion& p_to,
		real_t p_weight,
		const Quaternion& p_rest =
			Quaternion()); // Deterministic slerp to prevent to cross the inverted rest axis.

	// Helper functions for Variant.
	static bool is_less_or_equal_approx(double a, double b)
	{
		return a < b || Math::is_equal_approx(a, b);
	}

	static bool is_less_approx(double a, double b) { return a < b && !Math::is_equal_approx(a, b); }

	static bool is_greater_or_equal_approx(double a, double b)
	{
		return a > b || Math::is_equal_approx(a, b);
	}

	static bool is_greater_approx(double a, double b)
	{
		return a > b && !Math::is_equal_approx(a, b);
	}

	static TrackType get_cache_type(TrackType p_type);

	Animation() = default;
	~Animation();
};

class SkeletonProfile : public Resource
{
public:
	enum TailDirection
	{
		TAIL_DIRECTION_AVERAGE_CHILDREN,
		TAIL_DIRECTION_SPECIFIC_CHILD,
		TAIL_DIRECTION_END
	};

protected:
	bool is_read_only = false;

	using SkeletonProfileGroup = Pair<String, Ref<Texture2D>>;

	using SkeletonProfileBone = Pair<Pair<Pair<String, String>, Pair<TailDirection, String>>, Pair<Pair<Transform3D, Vector2>, Pair<String, bool>>>;

	String root_bone;
	String scale_base_bone;

	Vector<SkeletonProfileGroup> groups;
	Vector<SkeletonProfileBone> bones;

public:
	String get_root_bone();
	void set_root_bone(const String& p_bone_name);

	String get_scale_base_bone();
	void set_scale_base_bone(const String& p_bone_name);

	int get_group_size();
	void set_group_size(int p_size);

	String get_group_name(int p_group_idx) const;
	void set_group_name(int p_group_idx, const String& p_group_name);

	Ref<Texture2D> get_texture(int p_group_idx) const;
	void set_texture(int p_group_idx, const Ref<Texture2D>& p_texture);

	int get_bone_size();
	void set_bone_size(int p_size);

	int find_bone(const String& p_bone_name) const;

	PackedStringArray get_bone_names();
	String get_bone_name(int p_bone_idx) const;
	void set_bone_name(int p_bone_idx, const String& p_bone_name);

	String get_bone_parent(int p_bone_idx) const;
	void set_bone_parent(int p_bone_idx, const String& p_bone_parent);

	TailDirection get_tail_direction(int p_bone_idx) const;
	void set_tail_direction(int p_bone_idx, TailDirection p_tail_direction);

	String get_bone_tail(int p_bone_idx) const;
	void set_bone_tail(int p_bone_idx, const String& p_bone_tail);

	Transform3D get_reference_pose(int p_bone_idx) const;
	void set_reference_pose(int p_bone_idx, const Transform3D& p_reference_pose);

	Vector2 get_handle_offset(int p_bone_idx) const;
	void set_handle_offset(int p_bone_idx, const Vector2& p_handle_offset);

	String get_group(int p_bone_idx) const;
	void set_group(int p_bone_idx, const String& p_group);

	bool is_required(int p_bone_idx) const;
	void set_required(int p_bone_idx, bool p_required);

	bool has_bone(const String& p_bone_name);
	bool is_humanoid() const { return is_read_only; }

	static Ref<SkeletonProfile> create_humanoid();

	SkeletonProfile(bool p_humanoid = false);
	~SkeletonProfile();
};

class BoneMap : public Resource
{
	Ref<SkeletonProfile> profile;
	HashMap<String, String> bone_map;

	void _update_profile();
	void _validate_bone_map();

public:
	Ref<SkeletonProfile> get_profile() const;
	void set_profile(const Ref<SkeletonProfile>& p_profile);

	int get_skeleton_bone_name_count(const String& p_skeleton_bone_name) const;

	String get_skeleton_bone_name(const String& p_profile_bone_name) const;
	void set_skeleton_bone_name(
		const String& p_profile_bone_name, const String& p_skeleton_bone_name);
	void _set_skeleton_bone_name(const String& p_profile_bone_name,
		const String& p_skeleton_bone_name); // Avoid to emit signal for editor.

	String find_profile_bone_name(const String& p_skeleton_bone_name) const;

	BoneMap();
	~BoneMap();
};

#include "core/io/ip.hh"

class AnimationLibrary : public Resource
{
	void _animation_changed(const String& p_name);

	friend class AnimationMixer; // For faster access.
	RBMap<String, Ref<Animation>> animations;

public:
	static bool is_valid_animation_name(const String& p_name);
	static bool is_valid_library_name(const String& p_name);
	static String validate_library_name(const String& p_name);

	Error add_animation(const String& p_name, const Ref<Animation>& p_animation);
	void remove_animation(const String& p_name);
	void rename_animation(const String& p_name, const String& p_new_name);
	bool has_animation(const String& p_name) const;
	Ref<Animation> get_animation(const String& p_name) const;
	void get_animation_list(LocalVector<String>* p_animations) const;
	int get_animation_list_size() const;

#ifdef TOOLS_ENABLED
	virtual void get_argument_options(
		const String& p_function, int p_idx, List<String>* r_options) const;
#endif

	AnimationLibrary();
};


namespace AnimationMixerEnums
{
enum AnimationCallbackModeProcess
{
	ANIMATION_CALLBACK_MODE_PROCESS_PHYSICS,
	ANIMATION_CALLBACK_MODE_PROCESS_IDLE,
	ANIMATION_CALLBACK_MODE_PROCESS_MANUAL,
};

enum AnimationCallbackModeMethod
{
	ANIMATION_CALLBACK_MODE_METHOD_DEFERRED,
	ANIMATION_CALLBACK_MODE_METHOD_IMMEDIATE,
};

enum AnimationCallbackModeDiscrete
{
	ANIMATION_CALLBACK_MODE_DISCRETE_DOMINANT,
	ANIMATION_CALLBACK_MODE_DISCRETE_RECESSIVE,
	ANIMATION_CALLBACK_MODE_DISCRETE_FORCE_CONTINUOUS,
};
} // namespace AnimationMixerEnums

struct AnimationTrackCache
{
	bool root_motion = false;
	uint64_t setup_pass = 0;
	Animation::TrackType type = Animation::TrackType::TYPE_ANIMATION;
	NodePath path;
	int blend_idx = -1;
	real_t total_weight = 0.0;
	uint64_t animation_instance_weight_applied_at = 0;

	int bone_idx = -1;
	bool loc_used = false;
	bool rot_used = false;
	bool scale_used = false;
	Vector3 init_loc = Vector3(0, 0, 0);
	Quaternion init_rot = Quaternion(0, 0, 0, 1);
	Vector3 init_scale = Vector3(1, 1, 1);
	Vector3 loc;
	Quaternion rot;
	Vector3 scale;

	float init_value = 0.0f;
	float value = 0.0f;
	int shape_index = -1;

	Vector<String> subpath;
	bool is_init = false;
	bool use_continuous = false;
	bool use_discrete = false;
	bool is_using_angle = false;
	bool is_variant_interpolatable = true;

	Ref<AudioStream> audio_stream;
	Ref<AudioStreamPlayback> audio_stream_playback;
	AudioServer::PlaybackType playback_type = {};
	String bus;

	bool playing = false;

	AnimationTrackCache() = default;
	explicit AnimationTrackCache(Animation::TrackType p_type) : type(p_type) {}
	AnimationTrackCache(const AnimationTrackCache&) = default;
	AnimationTrackCache& operator=(const AnimationTrackCache&) = default;
	~AnimationTrackCache() = default;
};

struct AnimationMixerState
{
	using AnimationLibraryData = Pair<String, Ref<AnimationLibrary>>;
	using AnimationData = Pair<Ref<Animation>, String>;
	using PlaybackInfo = FlatTuple<double, double, double, double, bool, bool, Animation::LoopedFlag, real_t, LocalVector<real_t>*>;
	using AnimationInstance = Pair<Ref<Animation>, PlaybackInfo>;

#ifdef TOOLS_ENABLED
	bool editing = false;
	bool dummy = false;
#endif // TOOLS_ENABLED
	bool reset_on_save = true;
	bool is_VLTRVIRTUAL_CALL_post_process_key_value = true;

	LocalVector<AnimationLibraryData> animation_libraries;
	AHashMap<String, AnimationData> animation_set;
	uint64_t animation_set_update_pass = 1;

	AnimationMixerEnums::AnimationCallbackModeProcess callback_mode_process =
		AnimationMixerEnums::ANIMATION_CALLBACK_MODE_PROCESS_IDLE;
	AnimationMixerEnums::AnimationCallbackModeMethod callback_mode_method =
		AnimationMixerEnums::ANIMATION_CALLBACK_MODE_METHOD_DEFERRED;
	AnimationMixerEnums::AnimationCallbackModeDiscrete callback_mode_discrete =
		AnimationMixerEnums::ANIMATION_CALLBACK_MODE_DISCRETE_RECESSIVE;
	int audio_max_polyphony = 32;
	NodePath root_node;

	bool processing = false;
	bool active = true;

	bool cache_valid = false;
	uint64_t setup_pass = 1;

	AHashMap<Animation::TrackCacheID, AnimationTrackCache*> track_cache;
	AHashMap<Ref<Animation>, LocalVector<AnimationTrackCache*>> animation_track_num_to_track_cache;
	HashSet<AnimationTrackCache*> playing_caches;
	Vector<Node*> playing_audio_stream_players;

	AudioServer::PlaybackType playback_type;

	LocalVector<AnimationInstance> animation_instances;
	uint64_t animation_instance_weight_pass_counter = 0;
	AHashMap<NodePath, int> track_map;
	uint64_t track_map_version = 1;
	int track_count = 0;
	bool deterministic = false;

	NodePath root_motion_track;
	bool root_motion_local = false;
	Vector3 root_motion_position = Vector3(0, 0, 0);
	Quaternion root_motion_rotation = Quaternion(0, 0, 0, 1);
	Vector3 root_motion_scale = Vector3(0, 0, 0);
	Vector3 root_motion_position_accumulator = Vector3(0, 0, 0);
	Quaternion root_motion_rotation_accumulator = Quaternion(0, 0, 0, 1);
	Vector3 root_motion_scale_accumulator = Vector3(1, 1, 1);
};

struct AnimationPlayerState
{
	using BlendKey = Pair<String, String>;

	AHashMap<String, String> animation_next_set;
	String finished_anim;
	float speed_scale = 1.0f;
	double default_blend_time = 0.0;

	bool auto_capture = true;
	double auto_capture_duration = -1.0;
	Tween::TransitionType auto_capture_transition_type = Tween::TRANS_LINEAR;
	Tween::EaseType auto_capture_ease_type = Tween::EASE_IN;

	bool pb_is_enabled = false;
	String pb_animation_name;
	double pb_animation_length = 0.0;
	double pb_pos = 0.0;
	float pb_speed_scale = 1.0f;
	double pb_start_time = 0.0;
	double pb_end_time = 0.0;

	String playback_assigned;
	bool playback_seeked = false;
	bool playback_internal_seeked = false;
	bool playback_started = false;

	HashMap<BlendKey, double> blend_times;
	List<String> playback_queue;
	bool end_reached = false;
	bool end_notify = false;
	String autoplay;
	bool movie_quit_on_finish = false;
	bool clear_cache_on_stop = true;
	bool playing = false;

	double pb_get_start_time() const
	{
		if (pb_is_enabled && (Animation::is_less_approx(pb_start_time, 0) ||
								 Animation::is_greater_approx(pb_start_time, pb_animation_length))) {
			return 0;
		}
		return pb_start_time;
	}

	double pb_get_end_time() const
	{
		if (pb_is_enabled && (Animation::is_less_approx(pb_end_time, 0) ||
								 Animation::is_greater_approx(pb_end_time, pb_animation_length))) {
			return pb_animation_length;
		}
		return pb_end_time;
	}
};

struct AnimationTreeState;
class AnimationNode;
struct AnimationNodeInstance;

class AnimationMixer : public Node
{
	friend class AnimationNode;

public:
	enum MixerKind
	{
		MIXER_BASE,
		MIXER_PLAYER,
		MIXER_TREE,
	};

	using AnimationCallbackModeProcess = AnimationMixerEnums::AnimationCallbackModeProcess;
	static constexpr AnimationCallbackModeProcess ANIMATION_CALLBACK_MODE_PROCESS_PHYSICS =
		AnimationMixerEnums::ANIMATION_CALLBACK_MODE_PROCESS_PHYSICS;
	static constexpr AnimationCallbackModeProcess ANIMATION_CALLBACK_MODE_PROCESS_IDLE =
		AnimationMixerEnums::ANIMATION_CALLBACK_MODE_PROCESS_IDLE;
	static constexpr AnimationCallbackModeProcess ANIMATION_CALLBACK_MODE_PROCESS_MANUAL =
		AnimationMixerEnums::ANIMATION_CALLBACK_MODE_PROCESS_MANUAL;

	using AnimationCallbackModeMethod = AnimationMixerEnums::AnimationCallbackModeMethod;
	static constexpr AnimationCallbackModeMethod ANIMATION_CALLBACK_MODE_METHOD_DEFERRED =
		AnimationMixerEnums::ANIMATION_CALLBACK_MODE_METHOD_DEFERRED;
	static constexpr AnimationCallbackModeMethod ANIMATION_CALLBACK_MODE_METHOD_IMMEDIATE =
		AnimationMixerEnums::ANIMATION_CALLBACK_MODE_METHOD_IMMEDIATE;

	using AnimationCallbackModeDiscrete = AnimationMixerEnums::AnimationCallbackModeDiscrete;
	static constexpr AnimationCallbackModeDiscrete ANIMATION_CALLBACK_MODE_DISCRETE_DOMINANT =
		AnimationMixerEnums::ANIMATION_CALLBACK_MODE_DISCRETE_DOMINANT;
	static constexpr AnimationCallbackModeDiscrete ANIMATION_CALLBACK_MODE_DISCRETE_RECESSIVE =
		AnimationMixerEnums::ANIMATION_CALLBACK_MODE_DISCRETE_RECESSIVE;
	static constexpr AnimationCallbackModeDiscrete ANIMATION_CALLBACK_MODE_DISCRETE_FORCE_CONTINUOUS =
		AnimationMixerEnums::ANIMATION_CALLBACK_MODE_DISCRETE_FORCE_CONTINUOUS;

#ifndef DISABLE_DEPRECATED
	enum AnimationProcessCallback
	{
		ANIMATION_PROCESS_PHYSICS,
		ANIMATION_PROCESS_IDLE,
		ANIMATION_PROCESS_MANUAL,
	};

	enum AnimationMethodCallMode
	{
		ANIMATION_METHOD_CALL_DEFERRED,
		ANIMATION_METHOD_CALL_IMMEDIATE,
	};
#endif // DISABLE_DEPRECATED

	using AnimationLibraryData = AnimationMixerState::AnimationLibraryData;
	using AnimationData = AnimationMixerState::AnimationData;
	using PlaybackInfo = AnimationMixerState::PlaybackInfo;
	using AnimationInstance = AnimationMixerState::AnimationInstance;
	using TrackCache = AnimationTrackCache;
	using BlendKey = AnimationPlayerState::BlendKey;

private:
	MixerKind mixer_kind = MIXER_PLAYER;
	AnimationMixerState mx;
	mutable AnimationPlayerState* player_state = nullptr;
	mutable AnimationTreeState* tree_state = nullptr;

	AnimationPlayerState* _ensure_player_state() const;
	AnimationTreeState* _ensure_tree_state() const;

	Vector<String> _get_animation_list() const
	{
		Vector<String> ret;
		LocalVector<String> animations = get_sorted_animation_list();
		ret.resize(animations.size());
		for (uint32_t i = 0; i < animations.size(); ++i) {
			ret.write[i] = animations[i];
		}
		return ret;
	}

	void _animation_set_cache_update();
	void _animation_added(const String& p_name, const String& p_library);
	void _animation_removed(const String& p_name, const String& p_library);
	void _animation_renamed(
		const String& p_name, const String& p_to_name, const String& p_library);
	void _animation_changed(const String& p_name);
	void _rename_animation(const String& p_from_name, const String& p_to_name);

	void _set_process(bool p_process, bool p_force = false);
	void _clear_caches(bool p_clear_track_cache = true);
	void _clear_audio_streams();
	void _clear_playing_caches();
	bool _update_caches();
	void _create_track_num_to_track_cache_for_animation(const Ref<Animation>& p_animation);

	uint32_t _get_libraries_property_usage() const;
	void _notification(int p_what);
	VOLTAIRE_NOTIFICATION(AnimationMixer, Node)

	void _node_removed(Node* p_node);
	void _set_active(bool p_active);
	void _remove_animation(const String& p_name);

	void _process_animation(double p_delta, bool p_update_only = false);
	bool _blend_pre_process(
		double p_delta, int p_track_count, const AHashMap<NodePath, int>& p_track_map);
	void _blend_capture(double p_delta);
	void _blend_calc_total_weight();
	void _blend_process(double p_delta, bool p_update_only = false);
	void _blend_post_process();
	void blend_capture(double p_delta);

	// Player helpers
	void _play(const String& p_name, double p_custom_blend = -1, float p_custom_scale = 1.0,
		bool p_from_end = false);
	void _capture(const String& p_name, bool p_from_end = false, double p_duration = -1.0,
		Tween::TransitionType p_trans_type = Tween::TRANS_LINEAR,
		Tween::EaseType p_ease_type = Tween::EASE_IN);
	void _process_playback_data(double p_delta, float p_blend, bool p_seeked,
		bool p_internal_seeked, bool p_started);
	void _blend_playback_data(double p_delta, bool p_started);
	void _stop_internal(bool p_reset, bool p_keep_state);
	void _check_immediately_after_start();
	float get_current_blend_amount();

	// Tree helpers
	void _update_properties() const;
	void _update_connections();
	void _add_validation_error(
		const String& p_path, const String& p_error, int p_input_index = -1) const;
	void _update_properties_for_node(
		const String& p_base_path, const Ref<AnimationNode>& p_node) const;
	void _tree_changed();
	void _setup_animation_player();
	void _animation_player_changed();

#ifndef DISABLE_DEPRECATED
	void _set_process_callback_bind_compat_80813(AnimationProcessCallback p_mode);
	AnimationProcessCallback _get_process_callback_bind_compat_80813() const;
	void _set_method_call_mode_bind_compat_80813(AnimationMethodCallMode p_mode);
	AnimationMethodCallMode _get_method_call_mode_bind_compat_80813() const;
	void _set_root_bind_compat_80813(const NodePath& p_root);
	NodePath _get_root_bind_compat_80813() const;
	void _seek_bind_compat_80813(double p_time, bool p_update = false);
	void _play_bind_compat_84906(const String& p_name = String(), double p_custom_blend = -1,
		float p_custom_scale = 1.0, bool p_from_end = false);
	void _play_backwards_bind_compat_84906(
		const String& p_name = String(), double p_custom_blend = -1);
	Vector<String> _get_queue_bind_compat_110767();
	String _get_current_animation_bind_compat_110767() const;
	void _set_current_animation_bind_compat_110767(const String& p_animation);
	String _get_assigned_animation_bind_compat_110767() const;
	void _set_assigned_animation_bind_compat_110767(const String& p_animation);
	String _get_autoplay_bind_compat_110767() const;
	void _set_autoplay_bind_compat_110767(const String& p_name);
	void _set_tree_root_bind_compat_80813(const Ref<AnimationNode>& p_root);
	Ref<AnimationNode> _get_tree_root_bind_compat_80813() const;
	static void _bind_compatibility_methods();
#endif // DISABLE_DEPRECATED

public:
	MixerKind get_mixer_kind() const { return mixer_kind; }

	/* ---- Shared AnimationMixer API ---- */
	void get_animation_library_list(LocalVector<String>* p_animations) const;
	Ref<AnimationLibrary> get_animation_library(const String& p_name) const;
	bool has_animation_library(const String& p_name) const;
	const String& find_animation_library(const Ref<Animation>& p_animation) const;
	void remove_animation_library(const String& p_name);
	void rename_animation_library(const String& p_name, const String& p_new_name);

	LocalVector<String> get_sorted_animation_list() const;
	void get_animation_list(LocalVector<String>* p_animations) const;
	const Ref<Animation>& get_animation(const String& p_name) const;
	const Ref<Animation>& get_animation_or_null(const String& p_name) const;
	bool has_animation(const String& p_name) const;
	String find_animation(const Ref<Animation>& p_animation) const;

	void set_active(bool p_active);
	bool is_active() const;

	void set_deterministic(bool p_deterministic);
	bool is_deterministic() const;

	void set_root_node(const NodePath& p_path);
	NodePath get_root_node() const;

	void set_callback_mode_process(AnimationCallbackModeProcess p_mode);
	AnimationCallbackModeProcess get_callback_mode_process() const;
	AnimationCallbackModeMethod get_callback_mode_method() const;
	void set_callback_mode_discrete(AnimationCallbackModeDiscrete p_mode);
	AnimationCallbackModeDiscrete get_callback_mode_discrete() const;

	void set_audio_max_polyphony(int p_audio_max_polyphony);
	int get_audio_max_polyphony() const;

	void set_root_motion_track(const NodePath& p_track);
	NodePath get_root_motion_track() const;
	void set_root_motion_local(bool p_enabled);
	bool is_root_motion_local() const;

	Vector3 get_root_motion_position() const;
	Quaternion get_root_motion_rotation() const;
	Vector3 get_root_motion_scale() const;
	Vector3 get_root_motion_position_accumulator() const;
	Quaternion get_root_motion_rotation_accumulator() const;
	Vector3 get_root_motion_scale_accumulator() const;

	void make_animation_instance(const String& p_name, const PlaybackInfo& p_playback_info);
	void clear_animation_instances();
	void advance(double p_time);
	void clear_caches();

	void set_reset_on_save_enabled(bool p_enabled);
	bool is_reset_on_save_enabled() const;
	bool can_apply_reset() const;
	void reset();

#ifdef TOOLS_ENABLED
	void set_editing(bool p_editing);
	bool is_editing() const;
	void set_dummy(bool p_dummy);
	bool is_dummy() const;
	void get_argument_options(
		const String& p_function, int p_idx, List<String>* r_options) const;
#endif // TOOLS_ENABLED

	PackedStringArray get_configuration_warnings() const override;

	/* ---- AnimationPlayer API ---- */
	void animation_set_next(const String& p_animation, const String& p_next);
	String animation_get_next(const String& p_animation) const;
	void set_blend_time(const String& p_animation1, const String& p_animation2, double p_time);
	double get_blend_time(const String& p_animation1, const String& p_animation2) const;
	void set_default_blend_time(double p_default);
	double get_default_blend_time() const;

	void set_auto_capture(bool p_auto_capture);
	bool is_auto_capture() const;
	void set_auto_capture_duration(double p_auto_capture_duration);
	double get_auto_capture_duration() const;
	void set_auto_capture_transition_type(Tween::TransitionType p_auto_capture_transition_type);
	Tween::TransitionType get_auto_capture_transition_type() const;
	void set_auto_capture_ease_type(Tween::EaseType p_auto_capture_ease_type);
	Tween::EaseType get_auto_capture_ease_type() const;

	void play(const String& p_name = String(), double p_custom_blend = -1,
		float p_custom_scale = 1.0, bool p_from_end = false);
	void play_section_with_markers(const String& p_name = String(),
		const String& p_start_marker = String(), const String& p_end_marker = String(),
		double p_custom_blend = -1, float p_custom_scale = 1.0, bool p_from_end = false);
	void play_section(const String& p_name = String(), double p_start_time = -1,
		double p_end_time = -1, double p_custom_blend = -1, float p_custom_scale = 1.0,
		bool p_from_end = false);
	void play_backwards(const String& p_name = String(), double p_custom_blend = -1);
	void play_section_with_markers_backwards(const String& p_name = String(),
		const String& p_start_marker = String(), const String& p_end_marker = String(),
		double p_custom_blend = -1);
	void play_section_backwards(const String& p_name = String(), double p_start_time = -1,
		double p_end_time = -1, double p_custom_blend = -1);
	void play_with_capture(const String& p_name = String(), double p_duration = -1.0,
		double p_custom_blend = -1, float p_custom_scale = 1.0, bool p_from_end = false,
		Tween::TransitionType p_trans_type = Tween::TRANS_LINEAR,
		Tween::EaseType p_ease_type = Tween::EASE_IN);
	void queue(const String& p_name);
	void clear_queue();
	void pause();
	void stop(bool p_keep_state = false);
	bool is_playing() const;
	String get_current_animation() const;
	void set_current_animation(const String& p_animation);
	String get_assigned_animation() const;
	void set_assigned_animation(const String& p_animation);
	bool is_valid() const;

	void set_speed_scale(float p_speed);
	float get_speed_scale() const;
	float get_playing_speed() const;

	void set_autoplay(const String& p_name);
	String get_autoplay() const;

	void set_movie_quit_on_finish_enabled(bool p_enabled);
	bool is_movie_quit_on_finish_enabled() const;

	void set_clear_cache_on_stop_enabled(bool p_enabled);
	bool is_clear_cache_on_stop_enabled() const;

	void seek_internal(double p_time, bool p_update = false, bool p_update_only = false,
		bool p_is_internal_seek = false);
	void seek(double p_time, bool p_update = false, bool p_update_only = false);

	double get_current_animation_position() const;
	double get_current_animation_length() const;

	void set_section_with_markers(
		const String& p_start_marker = String(), const String& p_end_marker = String());
	void set_section(double p_start_time = -1, double p_end_time = -1);
	void reset_section();

	double get_section_start_time() const;
	double get_section_end_time() const;
	bool has_section() const;

	/* ---- AnimationTree API ---- */
	AnimationNodeInstance& get_node_instance_by_path(const String& p_path);
	AnimationNodeInstance* get_node_instance_by_path_or_null(const String& p_path) const;
#if TOOLS_ENABLED
	Ref<AnimationNode> get_animation_node_by_path(const String& p_path) const;
#endif
	void set_animation_player(const NodePath& p_path);
	NodePath get_animation_player() const;
	void set_root_animation_node(const Ref<AnimationNode>& p_animation_node);
	Ref<AnimationNode> get_root_animation_node() const;
	void set_tree_root(const Ref<AnimationNode>& p_animation_node)
	{
		set_root_animation_node(p_animation_node);
	}
	Ref<AnimationNode> get_tree_root() const { return get_root_animation_node(); }
	void set_advance_expression_base_node(const NodePath& p_path);
	NodePath get_advance_expression_base_node() const;
	bool is_state_invalid() const;
	const AHashMap<String, Pair<LocalVector<String>, LocalVector<Pair<int, String>>>>& get_invalid_instances() const;
	real_t get_connection_activity(const String& p_path, int p_connection) const;
#ifdef TOOLS_ENABLED
	String get_editor_error_message() const;
#endif

	AnimationMixer(MixerKind p_kind = MIXER_PLAYER);
	~AnimationMixer();
};

using AnimationPlayer = AnimationMixer;
using AnimationTree = AnimationMixer;
/**
 * 31540000 seconds mean 1 year... is it too long? It must be longer than any Animation
 * length and Transition xfade time to prevent time inversion for AnimationNodeStateMachine.
 */
#define HUGE_LENGTH 31540000

#ifdef TOOLS_ENABLED
#define ENABLE_ACTIVITY_TRACKING
#endif

struct AnimationNodeInstance;
class AnimationNodeStateMachineTransition;
class AnimationNodeStateMachinePlayback;

class AnimationNode final : public Resource
{
public:
	friend class AnimationMixer;
	friend class AnimationNodeStateMachinePlayback;

	enum Kind
	{
		KIND_BASE = 0,
		KIND_BLEND_NODE,
		KIND_BLEND_TREE,
		KIND_BLEND_SPACE_1D,
		KIND_BLEND_SPACE_2D,
		KIND_STATE_MACHINE,
	};

	enum FilterAction
	{
		FILTER_IGNORE,
		FILTER_PASS,
		FILTER_STOP,
		FILTER_BLEND
	};

	enum StateEndpoint
	{
		ENDPOINT_NONE,
		ENDPOINT_START,
		ENDPOINT_END,
	};

	enum NodeType
	{
		NODE_ANIMATION,
		NODE_ONESHOT,
		NODE_ADD,
		NODE_BLEND,
		NODE_SUB,
		NODE_TIME_SCALE,
		NODE_TIME_SEEK,
		NODE_TRANSITION,
		NODE_OUTPUT,
	};

	enum PlayMode
	{
		PLAY_MODE_FORWARD,
		PLAY_MODE_BACKWARD,
	};

	enum OneShotRequest
	{
		ONE_SHOT_REQUEST_NONE,
		ONE_SHOT_REQUEST_FIRE,
		ONE_SHOT_REQUEST_ABORT,
		ONE_SHOT_REQUEST_FADE_OUT,
	};

	enum MixMode
	{
		MIX_MODE_BLEND,
		MIX_MODE_ADD,
	};

	enum InputFlag : uint8_t { INPUT_AUTO_ADVANCE = 1, INPUT_BREAK_LOOP = 2, INPUT_RESET = 4 };

	enum ConnectionError
	{
		CONNECTION_OK,
		CONNECTION_ERROR_NO_INPUT,
		CONNECTION_ERROR_NO_INPUT_INDEX,
		CONNECTION_ERROR_NO_OUTPUT,
		CONNECTION_ERROR_SAME_NODE,
		CONNECTION_ERROR_CONNECTION_EXISTS,
	};

	enum Dimension
	{
		DIMENSION_1D,
		DIMENSION_2D,
	};

	enum BlendMode
	{
		BLEND_MODE_INTERPOLATED,
		BLEND_MODE_DISCRETE,
		BLEND_MODE_DISCRETE_CARRY,
	};

	enum SyncMode
	{
		SYNC_MODE_NONE,
		SYNC_MODE_INDEPENDENT,
		SYNC_MODE_CYCLIC_MUTABLE,
		SYNC_MODE_CYCLIC_CONSTANT,
	};

	enum StateMachineType
	{
		STATE_MACHINE_TYPE_ROOT,
		STATE_MACHINE_TYPE_NESTED,
		STATE_MACHINE_TYPE_GROUPED,
	};

	enum
	{
		MAX_BLEND_POINTS = 64
	};

	// Leaf and operator blend node state (KIND_BLEND_NODE).
	struct BlendNodeData
	{
		NodeType node_type = NODE_ANIMATION;
		String backward = "backward";
		String animation;
		mutable uint32_t animation_version = 1;
		PlayMode play_mode = PLAY_MODE_FORWARD;
		bool advance_on_start = false;
		bool use_custom_timeline = false;
		double timeline_length = 1.0;
		Animation::LoopMode loop_mode = Animation::LOOP_NONE;
		bool stretch_time_scale = true;
		double start_offset = 0.0;

		double fade_in = 0.0;
		Ref<Curve> fade_in_curve;
		double fade_out = 0.0;
		Ref<Curve> fade_out_curve;
		bool auto_restart = false;
		double auto_restart_delay = 1.0;
		double auto_restart_random_delay = 0.0;
		MixMode mix = MIX_MODE_BLEND;
		bool break_loop_at_end = false;
		bool abort_on_reset = false;
		String request = PNAME("request");
		String active = PNAME("active");
		String internal_active = PNAME("internal_active");
		String fade_in_remaining = "fade_in_remaining";
		String fade_out_remaining = "fade_out_remaining";
		String time_to_restart = "time_to_restart";

		String add_amount = PNAME("add_amount");
		String blend_amount = PNAME("blend_amount");
		String sub_amount = PNAME("sub_amount");
		bool three_way = false;

		String scale = PNAME("scale");
		String seek_request = PNAME("seek_request");
		bool explicit_elapse = true;

		LocalVector<uint8_t> input_data;
		String prev_xfading = "prev_xfading";
		String prev_index = "prev_index";
		String current_index = PNAME("current_index");
		String current_state = PNAME("current_state");
		String transition_request = PNAME("transition_request");
		double xfade_time = 0.0;
		Ref<Curve> xfade_curve;
		bool allow_transition_to_self = false;
		bool pending_update = false;
	};

	// Blend tree graph state (KIND_BLEND_TREE).
	struct BlendTreeData
	{
		struct TreeNodeEntry
		{
			Ref<AnimationNode> node;
			Vector2 position;
			LocalVector<String> connections;
		};

		AHashMap<String, TreeNodeEntry> nodes;
		Vector2 graph_offset;
	};

	// 1D and 2D blend space state (KIND_BLEND_SPACE_1D, KIND_BLEND_SPACE_2D).
	struct BlendSpaceData
	{
		struct BlendPoint
		{
			String name;
			Ref<AnimationNode> node;
			Vector2 position;
		};

		BlendPoint blend_points[MAX_BLEND_POINTS];
		int blend_points_used = 0;
		Vector<Vector3i> triangles;
		String blend_position = "blend_position";
		String closest = "closest";
		Vector2 max_space = Vector2(1, 1);
		Vector2 min_space = Vector2(-1, -1);
		Vector2 snap = Vector2(0.1f, 0.1f);
		String value_label = "value";
		String x_label = "x";
		String y_label = "y";
		BlendMode blend_mode = BLEND_MODE_INTERPOLATED;
		bool auto_triangles = true;
		bool triangles_dirty = false;
		SyncMode sync_mode = SYNC_MODE_NONE;
		double cyclic_length = 0.0;
		double inverted_cycle_length = 0.0;
		LocalVector<double> cached_lengths;
		bool lengths_dirty = true;
		bool is_contain_invalid_point = false;
	};

	// Animation state machine graph and transition state (KIND_STATE_MACHINE).
	struct StateMachineData
	{
		struct StateEntry
		{
			Ref<AnimationNode> node;
			Vector2 position;
		};

		StateMachineType state_machine_type = STATE_MACHINE_TYPE_ROOT;
		HashMap<String, StateEntry> states;
		bool allow_transition_to_self = false;
		bool reset_ends = false;
		String playback = "playback";
		Vector2 graph_offset;
	};

	static LocalVector<String> (*get_editable_animation_list)();

	bool closable = false;
	LocalVector<String> inputs;
	HashSet<NodePath> filter;
	bool filter_enabled = false;

	using NodeTimeInfo = FlatTuple<double, double, double, Animation::LoopMode, bool, bool>;
	static _FORCE_INLINE_ bool _nti_is_looping(const NodeTimeInfo& p_nti)
	{
		return tuple_get<3>(p_nti) != Animation::LOOP_NONE;
	}
	static _FORCE_INLINE_ double _nti_get_remain(const NodeTimeInfo& p_nti, bool p_break_loop = false)
	{
		if ((_nti_is_looping(p_nti) && !p_break_loop) || tuple_get<5>(p_nti)) {
			return HUGE_LENGTH;
		}
		if (_nti_is_looping(p_nti) && p_break_loop && tuple_get<4>(p_nti)) {
			return 0;
		}
		double remain = tuple_get<0>(p_nti) - tuple_get<1>(p_nti);
		if (Math::is_zero_approx(remain)) {
			return 0;
		}
		return remain;
	}

	using InputError = Pair<int, String>;
	using InvalidInstance = Pair<LocalVector<String>, LocalVector<InputError>>;
	using ProcessState = FlatTuple<AnimationTree*, const AHashMap<NodePath, int>*, bool, bool, bool, AHashMap<String, InvalidInstance>, uint64_t>;

	static thread_local ProcessState* tls_process_state;
	static thread_local AnimationNodeInstance* current_instance;

	void _update_filter_cache(
		const ProcessState& p_process_state, const AnimationNodeInstance& p_instance);

	void validate_node(const AnimationTree* p_tree, const String& p_path) const;

	NodeTimeInfo _blend_node(ProcessState& p_process_state, AnimationNodeInstance& p_instance,
		AnimationNodeInstance& p_other, AnimationMixer::PlaybackInfo p_playback_info,
		FilterAction p_filter = FILTER_IGNORE, bool p_sync = true, bool p_test_only = false,
		real_t* r_activity = nullptr);
	NodeTimeInfo _pre_process(ProcessState& p_process_state, AnimationNodeInstance& p_instance,
		const AnimationMixer::PlaybackInfo& p_playback_info, bool p_test_only = false);

private:
	Kind kind = KIND_BASE;
	BlendNodeData* blend_data = nullptr;
	BlendTreeData* tree_data = nullptr;
	BlendSpaceData* space_data = nullptr;
	StateMachineData* sm_data = nullptr;

	bool root_node = false;
	bool sync = false;
	StateEndpoint endpoint_type = ENDPOINT_NONE;
	mutable uint32_t filters_version = 1;

	String current_length = "current_length";
	String current_position = "current_position";
	String current_delta = "current_delta";

	void _mark_filters_dirty();
	void _add_node(const Ref<AnimationNode>& p_node);
	void _remove_node(const Ref<AnimationNode>& p_node);
	void _tree_changed();

	// KIND_BLEND_NODE helpers
	void _init_blend_node_inputs();
	void _update_animation_cache(AnimationTree* p_tree, AnimationNodeInstance& p_instance) const;

	// KIND_BLEND_TREE helpers
	void _child_node_changed(const String& p_node);
	void _initialize_node_tree();

	// KIND_BLEND_SPACE_1D / KIND_BLEND_SPACE_2D helpers
	void _set_triangles(const Vector<int>& p_triangles);
	Vector<int> _get_triangles() const;
#ifndef DISABLE_DEPRECATED
	void _retry_set_triangles(const Vector<int>& p_triangles);
	void _add_blend_point_bind_compat_110369(
		const Ref<AnimationNode>& p_node, float p_position, int p_at_index = -1);
	void _add_blend_point_bind_compat_110369(
		const Ref<AnimationNode>& p_node, const Vector2& p_position, int p_at_index = -1);
	static void _bind_compatibility_methods();
#endif
	void _blend_triangle(
		const Vector2& p_pos, const LocalVector<Vector2>& p_points, LocalVector<float>& r_weights);
	void _update_triangles();
	void _queue_auto_triangles();
	void _check_can_sync();

	// KIND_STATE_MACHINE helpers
	bool _can_connect(const String& p_name);
	bool _check_advance_condition(const Ref<AnimationNode> p_state_machine,
		const Ref<AnimationNodeStateMachineTransition> p_transition) const;

public:
	Kind get_kind() const { return kind; }

	_FORCE_INLINE_ double get_process_delta(AnimationNodeInstance& p_instance,
		const AnimationMixer::PlaybackInfo& p_playback_info) const
	{
		return tuple_get<1>(p_playback_info);
	}

	NodeTimeInfo _process(ProcessState& p_process_state, AnimationNodeInstance& p_instance,
		const AnimationMixer::PlaybackInfo& p_playback_info, bool p_test_only = false);

	void blend_animation(ProcessState& p_process_state, AnimationNodeInstance& p_instance,
		const String& p_animation, AnimationMixer::PlaybackInfo& p_playback_info);
	NodeTimeInfo blend_node(ProcessState& p_process_state, AnimationNodeInstance& p_instance,
		AnimationNodeInstance* p_other, const AnimationMixer::PlaybackInfo& p_playback_info,
		FilterAction p_filter = FILTER_IGNORE, bool p_sync = true, bool p_test_only = false);
	NodeTimeInfo blend_input(ProcessState& p_process_state, AnimationNodeInstance& p_instance,
		int p_input, const AnimationMixer::PlaybackInfo& p_playback_info,
		FilterAction p_filter = FILTER_IGNORE, bool p_sync = true, bool p_test_only = false);

	void blend_animation_ex(const String& p_animation, double p_time, double p_delta,
		bool p_seeked, bool p_is_external_seeking, real_t p_blend,
		Animation::LoopedFlag p_looped_flag = Animation::LOOPED_FLAG_NONE);
	double blend_node_ex(const String& p_sub_path, const Ref<AnimationNode>& p_node,
		double p_time, bool p_seek, bool p_is_external_seeking, real_t p_blend,
		FilterAction p_filter = FILTER_IGNORE, bool p_sync = true, bool p_test_only = false);
	double blend_input_ex(int p_input, double p_time, bool p_seek, bool p_is_external_seeking,
		real_t p_blend, FilterAction p_filter = FILTER_IGNORE, bool p_sync = true,
		bool p_test_only = false);

	void add_validation_error(const AnimationTree* p_tree, const String& p_path,
		const String& p_error, int p_input_index = -1) const;
	void make_invalid(
		ProcessState& p_process_state, AnimationNodeInstance& p_instance, const String& p_reason);

	void reset_state() override;
	bool is_parameter_read_only(const String& p_parameter) const;

	using ChildNode = Pair<String, Ref<AnimationNode>>;
	void get_child_nodes(LocalVector<ChildNode>* r_child_nodes);
	String get_caption() const;

	bool add_input(const String& p_name);
	void remove_input(int p_index);
	bool set_input_name(int p_input, const String& p_name);
	String get_input_name(int p_input) const;
	int get_input_count() const;
	int find_input(const String& p_name) const;

	void set_filter_path(const NodePath& p_path, bool p_enable);
	bool is_path_filtered(const NodePath& p_path) const;
	void set_filter_enabled(bool p_enable);
	bool is_filter_enabled() const;
	void set_deletable(bool p_closable);
	bool is_deletable() const;
	bool is_process_testing() const;
	bool has_filter() const;

#ifdef TOOLS_ENABLED
	void get_argument_options(
		const String& p_function, int p_idx, List<String>* r_options) const;
#endif

	bool is_root_node() const { return root_node; }
	void set_use_sync(bool p_sync);
	bool is_using_sync() const;

	void set_endpoint_type(StateEndpoint p_endpoint)
	{
		endpoint_type = p_endpoint;
		if (p_endpoint != ENDPOINT_NONE) {
			root_node = true;
		}
	}
	StateEndpoint get_endpoint_type() const { return endpoint_type; }

	Ref<AnimationNode> get_child_by_name(const String& p_name) const;
	Ref<AnimationNode> find_node_by_path(const String& p_name) const;

	// KIND_BLEND_NODE API
	NodeType get_node_type() const { return blend_data ? blend_data->node_type : NODE_ANIMATION; }
	bool is_three_way() const { return blend_data ? blend_data->three_way : false; }

	void set_animation(const String& p_name);
	String get_animation() const;
	void set_play_mode(PlayMode p_play_mode);
	PlayMode get_play_mode() const;
	void set_backward(
		AnimationNodeInstance& p_instance, ProcessState& p_process_state, bool p_backward);
	bool is_backward(AnimationNodeInstance& p_instance, ProcessState& p_process_state) const;
	void set_advance_on_start(bool p_advance_on_start);
	bool is_advance_on_start() const;
	void set_use_custom_timeline(bool p_use_custom_timeline);
	bool is_using_custom_timeline() const;
	void set_timeline_length(double p_length);
	double get_timeline_length() const;
	void set_stretch_time_scale(bool p_stretch_time_scale);
	bool is_stretching_time_scale() const;
	void set_start_offset(double p_offset);
	double get_start_offset() const;
	void set_loop_mode(Animation::LoopMode p_loop_mode);
	Animation::LoopMode get_loop_mode() const;

	void set_fade_in_time(double p_time);
	double get_fade_in_time() const;
	void set_fade_in_curve(const Ref<Curve>& p_curve);
	Ref<Curve> get_fade_in_curve() const;
	void set_fade_out_time(double p_time);
	double get_fade_out_time() const;
	void set_fade_out_curve(const Ref<Curve>& p_curve);
	Ref<Curve> get_fade_out_curve() const;
	void set_auto_restart_enabled(bool p_enabled);
	void set_auto_restart_delay(double p_time);
	void set_auto_restart_random_delay(double p_time);
	bool is_auto_restart_enabled() const;
	double get_auto_restart_delay() const;
	double get_auto_restart_random_delay() const;
	void set_mix_mode(MixMode p_mix);
	MixMode get_mix_mode() const;
	void set_break_loop_at_end(bool p_enable);
	bool is_loop_broken_at_end() const;
	void set_abort_on_reset(bool p_enable);
	bool is_aborted_on_reset() const;
	void set_explicit_elapse(bool p_enable);
	bool is_explicit_elapse() const;

	void set_input_count(int p_inputs);
	void set_input_as_auto_advance(int p_input, bool p_enable);
	bool is_input_set_as_auto_advance(int p_input) const;
	void set_input_break_loop_at_end(int p_input, bool p_enable);
	bool is_input_loop_broken_at_end(int p_input) const;
	void set_input_reset(int p_input, bool p_enable);
	bool is_input_reset(int p_input) const;
	void set_xfade_time(double p_fade);
	double get_xfade_time() const;
	void set_xfade_curve(const Ref<Curve>& p_curve);
	Ref<Curve> get_xfade_curve() const;

	// Shared KIND_BLEND_NODE (NODE_TRANSITION) & KIND_STATE_MACHINE API
	void set_allow_transition_to_self(bool p_enable);
	bool is_allow_transition_to_self() const;

	// Shared KIND_BLEND_TREE & KIND_STATE_MACHINE graph API
	void add_node(const String& p_name, const Ref<AnimationNode>& p_node,
		const Vector2& p_position = Vector2());
	void replace_node(const String& p_name, Ref<AnimationNode> p_node);
	Ref<AnimationNode> get_node(const String& p_name) const;
	void remove_node(const String& p_name);
	void rename_node(const String& p_name, const String& p_new_name);
	bool has_node(const String& p_name) const;
	String get_node_name(const Ref<AnimationNode>& p_node) const;
	LocalVector<String> get_node_list() const;
	void set_node_position(const String& p_name, const Vector2& p_position);
	Vector2 get_node_position(const String& p_name) const;
	void set_graph_offset(const Vector2& p_graph_offset);
	Vector2 get_graph_offset() const;

	// KIND_BLEND_TREE API
	const LocalVector<String>* get_node_connection_array(const String& p_name) const;
	void connect_node(
		const String& p_input_node, int p_input_index, const String& p_output_node);
	void disconnect_node(const String& p_node, int p_input_index);
	ConnectionError can_connect_node(
		const String& p_input_node, int p_input_index, const String& p_output_node) const;

	// KIND_BLEND_SPACE_1D / KIND_BLEND_SPACE_2D API
	Dimension get_dimension() const { return kind == KIND_BLEND_SPACE_2D ? DIMENSION_2D : DIMENSION_1D; }
	void add_blend_point(const Ref<AnimationNode>& p_node, float p_position,
		int p_at_index = -1, const String& p_name = String());
	void add_blend_point(const Ref<AnimationNode>& p_node, const Vector2& p_position,
		int p_at_index = -1, const String& p_name = String());
	void set_blend_point_position(int p_point, float p_position);
	void set_blend_point_position(int p_point, const Vector2& p_position);
	Vector2 get_blend_point_position(int p_point) const;
	float get_blend_point_position_1d(int p_point) const;
	void set_blend_point_node(int p_point, const Ref<AnimationNode>& p_node);
	Ref<AnimationNode> get_blend_point_node(int p_point) const;
	void set_blend_point_name(int p_point, const String& p_name);
	const String& get_blend_point_name(int p_point) const;
	int find_blend_point_by_name(const String& p_name) const;
	void remove_blend_point(int p_point);
	int get_blend_point_count() const;
	void reorder_blend_point(int p_from_index, int p_to_index);

	bool has_triangle(int p_x, int p_y, int p_z) const;
	void add_triangle(int p_x, int p_y, int p_z, int p_at_index = -1);
	int get_triangle_point(int p_triangle, int p_point);
	void remove_triangle(int p_triangle);
	int get_triangle_count() const;
	Vector2 get_closest_point(const Vector2& p_point);
	void set_auto_triangles(bool p_enable);
	bool get_auto_triangles() const;

	void set_min_space(float p_min);
	void set_min_space(const Vector2& p_min);
	Vector2 get_min_space() const;
	float get_min_space_1d() const;
	void set_max_space(float p_max);
	void set_max_space(const Vector2& p_max);
	Vector2 get_max_space() const;
	float get_max_space_1d() const;
	void set_snap(float p_snap);
	void set_snap(const Vector2& p_snap);
	Vector2 get_snap() const;
	float get_snap_1d() const;

	void set_value_label(const String& p_label);
	String get_value_label() const;
	void set_x_label(const String& p_label);
	String get_x_label() const;
	void set_y_label(const String& p_label);
	String get_y_label() const;
	void set_blend_mode(BlendMode p_blend_mode);
	BlendMode get_blend_mode() const;
	void set_cyclic_length(double p_length);
	double get_cyclic_length() const;
	void set_sync_mode(SyncMode p_sync_mode);
	SyncMode get_sync_mode() const;

	// KIND_STATE_MACHINE API
	bool has_transition(const String& p_from, const String& p_to) const;
	bool has_transition_from(const String& p_from) const;
	bool has_transition_to(const String& p_to) const;
	int find_transition(const String& p_from, const String& p_to) const;
	Vector<int> find_transition_from(const String& p_from) const;
	Vector<int> find_transition_to(const String& p_to) const;
	Ref<AnimationNodeStateMachineTransition> get_transition(int p_transition) const;
	String get_transition_from(int p_transition) const;
	String get_transition_to(int p_transition) const;
	int get_transition_count() const;
	bool is_transition_across_group(int p_transition) const;
	void remove_transition_by_index(const int p_transition);
	void remove_transition(const String& p_from, const String& p_to);
	void set_state_machine_type(StateMachineType p_state_machine_type);
	StateMachineType get_state_machine_type() const;
	void set_reset_ends(bool p_enable);
	bool are_ends_reset() const;
	bool can_edit_node(const String& p_name) const;
	Vector<String> get_nodes_with_transitions_from(const String& p_node) const;
	Vector<String> get_nodes_with_transitions_to(const String& p_node) const;

	AnimationNode(Kind p_kind = KIND_BASE);
	AnimationNode(NodeType p_type, bool p_three_way = false);
	explicit AnimationNode(Dimension p_dimension);
	~AnimationNode();
};

using AnimationNodeBlendNode = AnimationNode;
using AnimationNodeBlendTree = AnimationNode;
using AnimationNodeBlendSpace = AnimationNode;
using AnimationNodeStateMachine = AnimationNode;

// Per instance data, for a node.
// These get created/destroyed when the root AnimationNode is updated, so you cannot use it to store
// persistent data.
struct AnimationNodeInstance
{
	// This makes it faster to access the most commonly used parameters, since we just index an
	// array instead of doing a hash lookup. But unfortunately, these are still Variants, which are
	// quite slow, They are also pointers, which cause a level of indirection.
	//
	// In an ideal world, get_parameter and set_parameter are removed, and everything is made
	// strongly typed (without variant). But that is a ton of work, and this is a good enough
	// optimization for now.
	mutable LocalVector<AnimationNodeInstance*>
		connection_instances; // AnimationNodeInstance* | nullptr
	mutable LocalVector<real_t> track_weights;
	mutable bool blended = false;
	mutable LocalVector<int> filtered_track_indices_cache;
	mutable uint32_t filters_version = 0;
	mutable AHashMap<String, AnimationNodeInstance*>
		child_instances; // Child Name -> AnimationNodeInstance*

	// Multiple AnimationNodeInstances can share the same resource btw.
	Ref<AnimationNode> resource;

	// TODO: these fields are only used during initialization, editor, or slow paths;
	// consider moving them out of this struct.
	String path; // e.g. "parameters/node_name/sub_node_name/"

#ifdef ENABLE_ACTIVITY_TRACKING
	using Activity = Pair<uint64_t, real_t>;
	LocalVector<Activity> input_activity;
#endif

	// Cache for AnimationNodeAnimation
	Ref<Animation> cached_animation;
	uint32_t cached_animation_version = 0;

	// Macro to define all slots.
	// slot index, enum name, member name, variant type, native type
	// you can reuse slot index for different nodes if they don't overlap.
	// Just make sure you update SLOT_MAX accordingly.
#define ANIM_SLOT_LIST(X)                                                                          \
	/* Core parameters. */                                                                         \
	X(0, CURRENT_LENGTH, current_length, Variant::FLOAT, double)                                   \
	X(1, CURRENT_POSITION, current_position, Variant::FLOAT, double)                               \
	X(2, CURRENT_DELTA, current_delta, Variant::FLOAT, double)                                     \
	/* AnimationNodeTimeScale. */                                                                  \
	X(3, TIME_SCALE, scale, Variant::FLOAT, double)                                                \
	/* AnimationNodeTimeSeek. */                                                                   \
	X(3, SEEK_REQUEST, seek_request, Variant::FLOAT, double)                                       \
	/* AnimationNodeAdd2, AnimationNodeAdd3. */                                                    \
	X(3, ADD_AMOUNT, add_amount, Variant::FLOAT, double)                                           \
	/* AnimationNodeBlend2, AnimationNodeBlend3. */                                                \
	X(3, BLEND_AMOUNT, blend_amount, Variant::FLOAT, double)                                       \
	/* AnimationNodeSub2. */                                                                       \
	X(3, SUB_AMOUNT, sub_amount, Variant::FLOAT, double)                                           \
	/* AnimationNodeOneShot. */                                                                    \
	X(3, ONESHOT_TIME_TO_RESTART, time_to_restart, Variant::FLOAT, double)                         \
	X(4, ONESHOT_FADE_IN_REMAINING, fade_in_remaining, Variant::FLOAT, double)                     \
	X(5, ONESHOT_FADE_OUT_REMAINING, fade_out_remaining, Variant::FLOAT, double)                   \
	X(6, ONESHOT_ACTIVE, active, Variant::BOOL, bool)                                              \
	X(7, ONESHOT_INTERNAL_ACTIVE, internal_active, Variant::BOOL, bool)                            \
	X(8, ONESHOT_REQUEST, request, Variant::INT, int)                                              \
	/* AnimationNodeAnimation */                                                                   \
	X(3, ANIMATION_BACKWARD, backward, Variant::BOOL, bool)                                        \
	/* AnimationNodeTransition TODO: Make ref & */                                                 \
	X(3, TRANSITION_REQUEST, transition_request, Variant::STRING, String)                          \
	X(4, CURRENT_INDEX, current_index, Variant::INT, int)                                          \
	X(5, PREV_INDEX, prev_index, Variant::INT, int)                                                \
	X(6, PREV_XFADING, prev_xfading, Variant::FLOAT, double)                                       \
	X(7, CURRENT_STATE, current_state, Variant::STRING, String)                                    \
	/* AnimationNodeBlendSpace1D and AnimationNodeBlendSpace2D,                                    \
	We currently cannot do blend_position, due to type same name but different type */             \
	X(3, CLOSEST, closest, Variant::INT, int)

	enum Slot : uint8_t
	{

#define SLOT_ENUM(index, e, _member, _variant_type, _native_type) SLOT_##e = index,
		ANIM_SLOT_LIST(SLOT_ENUM)
#undef SLOT_ENUM
			SLOT_MAX = 9
	};

#define DEFINE_SET_PARAMETER_METHOD(_index, e, member, _variant_type, native_type)                 \
	_FORCE_INLINE_ void set_parameter_##member(const native_type p_value, bool p_test_only)        \
	{                                                                                              \
		if (p_test_only) {                                                                         \
			return;                                                                                \
		}                                                                                          \
		Variant& prop = *parameter_ptrs_by_slot[SLOT_##e];                                         \
		prop = p_value;                                                                            \
	}
#undef DEFINE_SET_PARAMETER_METHOD

#define DEFINE_GET_PARAMETER_METHOD(_index, e, member, _variant_type, native_type)                 \
	_FORCE_INLINE_ native_type get_parameter_##member() const                                      \
	{                                                                                              \
		return *parameter_ptrs_by_slot[SLOT_##e];                                                  \
	}
#undef DEFINE_GET_PARAMETER_METHOD

	_FORCE_INLINE_ AnimationNodeInstance* get_child_instance_by_path_or_null(
		const String& p_path)
	{
		AnimationNodeInstance** instance_ptr = child_instances.getptr(p_path);
		if (!instance_ptr) {
			return nullptr;
		}
		AnimationNodeInstance* instance = *instance_ptr;
		return instance;
	}

	_FORCE_INLINE_ AnimationNodeInstance& get_child_instance_by_path(const String& p_path)
	{
		AnimationNodeInstance** instance_ptr = child_instances.getptr(p_path);
		CRASH_COND_MSG(
			!instance_ptr, "No child instance found for path: \"" + String(p_path) + "\".");
		AnimationNodeInstance* instance = *instance_ptr;
		CRASH_COND_MSG(
			!instance, "Child instance pointer is null for path: \"" + String(p_path) + "\".");
		return *instance;
	}

	_FORCE_INLINE_ bool is_blended() const { return blended; }
};

struct AnimationTreeState
{
	Ref<AnimationNode> root_animation_node;
	NodePath advance_expression_base_node = NodePath(String("."));
	AnimationNode::ProcessState process_state;
	uint64_t process_pass = 1;
	uint64_t last_track_map_version = 0;
	bool started = true;
	mutable AHashMap<String, AnimationNodeInstance> instance_map;
	mutable bool properties_dirty = true;
	mutable bool validation_dirty = true;
	NodePath animation_player;
};

inline AnimationNodeInstance& AnimationMixer::get_node_instance_by_path(const String& p_path)
{
	AnimationNodeInstance* instance = _ensure_tree_state()->instance_map.getptr(p_path);
	CRASH_COND_MSG(
		instance == nullptr, vformat(R"(No instance found for path "%s".)", String(p_path)));
	return *instance;
}

inline AnimationNodeInstance* AnimationMixer::get_node_instance_by_path_or_null(const String& p_path) const
{
	return _ensure_tree_state()->instance_map.getptr(p_path);
}

#if TOOLS_ENABLED
inline Ref<AnimationNode> AnimationMixer::get_animation_node_by_path(const String& p_path) const
{
	Ref<AnimationNode> current = _ensure_tree_state()->root_animation_node;
	int name_count = String(p_path).substr(0, String(p_path).length() - 1).count("/");
	for (int i = 0; i < name_count; i++) {
		if (current.is_null()) {
			return Ref<AnimationNode>();
		}
		String child_name = String(String(p_path).get_slicec('/', i + 1));
		current = current->get_child_by_name(child_name);
	}
	return current;
}
#endif

#endif // SCENE_ANIMATION_H
