/**************************************************************************/
/*  scene_world_animation_resources.hh                                    */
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
#ifndef SCENE_RESOURCES_WORLD_ANIMATION_RESOURCES_HH
#define SCENE_RESOURCES_WORLD_ANIMATION_RESOURCES_HH

#include "servers/display/display_server.hh"

// ---------------------------------------------------------------------------
// Scene-Only Geometry, Mesh & Theme Resources (Curve2D, Curve3D, ImporterMesh, MeshLibrary, StyleBox, Theme)
// ---------------------------------------------------------------------------

class Curve2D : public Resource
{
	using Point = Pair<Pair<Vector2, Vector2>, Vector2>;

	static inline PropertyListHelper base_property_helper;
	PropertyListHelper property_helper;

	LocalVector<Point> points;


	mutable bool baked_cache_dirty = false;
	mutable PackedVector2Array baked_point_cache;
	mutable PackedVector2Array baked_forward_vector_cache;
	mutable Vector<real_t> baked_dist_cache;
	mutable real_t baked_max_ofs = 0.0;

	void mark_dirty();

	static Vector2 _calculate_tangent(const Vector2& p_begin, const Vector2& p_control_1,
		const Vector2& p_control_2, const Vector2& p_end, const real_t p_t);
	void _bake() const;

	real_t bake_interval = 5.0;

	using Interval = Pair<int, real_t>;

	Interval _find_interval(real_t p_offset) const;
	Vector2 _sample_baked(Interval p_interval, bool p_cubic) const;
	Transform2D _sample_posture(Interval p_interval) const;

	void _bake_segment2d(RBMap<real_t, Vector2>& r_bake, real_t p_begin, real_t p_end,
		const Vector2& p_a, const Vector2& p_out, const Vector2& p_b, const Vector2& p_in,
		int p_depth, int p_max_depth, real_t p_tol) const;
	void _bake_segment2d_even_length(RBMap<real_t, Vector2>& r_bake, real_t p_begin, real_t p_end,
		const Vector2& p_a, const Vector2& p_out, const Vector2& p_b, const Vector2& p_in,
		int p_depth, int p_max_depth, real_t p_length) const;

	void _add_point(const Vector2& p_position, const Vector2& p_in = Vector2(),
		const Vector2& p_out = Vector2(), int p_atpos = -1);
	void _remove_point(int p_index);

	Vector<RBMap<real_t, Vector2>> _tessellate_even_length(
		int p_max_stages = 5, real_t p_length = 0.2) const;
	bool _filter_property(const String& p_name, int p_index) const;

protected:
	bool _property_can_revert(const String& p_name) const
	{
		return property_helper.property_can_revert(p_name);
	}

public:
	int get_point_count() const;
	void set_point_count(int p_count);
	void add_point(const Vector2& p_position, const Vector2& p_in = Vector2(),
		const Vector2& p_out = Vector2(), int p_atpos = -1);
	void set_point_position(int p_index, const Vector2& p_position);
	Vector2 get_point_position(int p_index) const;
	void set_point_in(int p_index, const Vector2& p_in);
	Vector2 get_point_in(int p_index) const;
	void set_point_out(int p_index, const Vector2& p_out);
	Vector2 get_point_out(int p_index) const;
	void remove_point(int p_index);
	void clear_points();

	Vector2 sample(int p_index, real_t p_offset) const;
	Vector2 samplef(real_t p_findex) const;

	void set_bake_interval(real_t p_tolerance);
	real_t get_bake_interval() const;

	real_t get_baked_length() const;
	Vector2 sample_baked(real_t p_offset, bool p_cubic = false) const;
	Transform2D sample_baked_with_rotation(real_t p_offset, bool p_cubic = false) const;
	PackedVector2Array get_points() const;
	PackedVector2Array get_baked_points() const; // useful for going through
	Vector2 get_closest_point(const Vector2& p_to_point) const;
	real_t get_closest_offset(const Vector2& p_to_point) const;

	PackedVector2Array tessellate(
		int p_max_stages = 5, real_t p_tolerance = 4) const; // useful for display
	PackedVector2Array tessellate_even_length(
		int p_max_stages = 5, real_t p_length = 20.0) const; // Useful for baking.

	Curve2D();
};

class Curve3D : public Resource
{
	using Point = FlatTuple<Vector3, Vector3, Vector3, real_t>;

	static inline PropertyListHelper base_property_helper;
	PropertyListHelper property_helper;

	LocalVector<Point> points;
#ifdef TOOLS_ENABLED
	// For Path3DGizmo.
	mutable Vector<size_t> points_in_cache;
#endif

	bool closed = false;

	mutable bool baked_cache_dirty = false;
	mutable PackedVector3Array baked_point_cache;
	mutable Vector<real_t> baked_tilt_cache;
	mutable PackedVector3Array baked_up_vector_cache;
	mutable PackedVector3Array baked_forward_vector_cache;
	mutable Vector<real_t> baked_dist_cache;
	mutable real_t baked_max_ofs = 0.0;

	void mark_dirty();

	static Vector3 _calculate_tangent(const Vector3& p_begin, const Vector3& p_control_1,
		const Vector3& p_control_2, const Vector3& p_end, const real_t p_t);
	void _bake() const;

	using Interval = Pair<int, real_t>;

	Interval _find_interval(real_t p_offset) const;
	Vector3 _sample_baked(Interval p_interval, bool p_cubic) const;
	real_t _sample_baked_tilt(Interval p_interval) const;
	Basis _sample_posture(Interval p_interval, bool p_apply_tilt = false) const;
	Basis _compose_posture(int p_index) const;

	real_t bake_interval = 0.2;
	bool up_vector_enabled = true;

	void _bake_segment3d(RBMap<real_t, Vector3>& r_bake, real_t p_begin, real_t p_end,
		const Vector3& p_a, const Vector3& p_out, const Vector3& p_b, const Vector3& p_in,
		int p_depth, int p_max_depth, real_t p_tol) const;
	void _bake_segment3d_even_length(RBMap<real_t, Vector3>& r_bake, real_t p_begin, real_t p_end,
		const Vector3& p_a, const Vector3& p_out, const Vector3& p_b, const Vector3& p_in,
		int p_depth, int p_max_depth, real_t p_length) const;

	void _add_point(const Vector3& p_position, const Vector3& p_in = Vector3(),
		const Vector3& p_out = Vector3(), int p_atpos = -1);
	void _remove_point(int p_index);

	Vector<RBMap<real_t, Vector3>> _tessellate_even_length(
		int p_max_stages = 5, real_t p_length = 0.2) const;
	bool _filter_property(const String& p_name, int p_index) const;

protected:
	bool _property_can_revert(const String& p_name) const
	{
		return property_helper.property_can_revert(p_name);
	}

public:
#ifdef TOOLS_ENABLED
	// For Path3DGizmo.
	Basis get_point_baked_posture(int p_index, bool p_apply_tilt = false) const;
#endif

	int get_point_count() const;
	void set_point_count(int p_count);
	void add_point(const Vector3& p_position, const Vector3& p_in = Vector3(),
		const Vector3& p_out = Vector3(), int p_atpos = -1);
	void set_point_position(int p_index, const Vector3& p_position);
	Vector3 get_point_position(int p_index) const;
	void set_point_tilt(int p_index, real_t p_tilt);
	real_t get_point_tilt(int p_index) const;
	void set_point_in(int p_index, const Vector3& p_in);
	Vector3 get_point_in(int p_index) const;
	void set_point_out(int p_index, const Vector3& p_out);
	Vector3 get_point_out(int p_index) const;
	void remove_point(int p_index);
	void clear_points();

	Vector3 sample(int p_index, real_t p_offset) const;
	Vector3 samplef(real_t p_findex) const;

	void set_closed(bool p_closed);
	bool is_closed() const;
	void set_bake_interval(real_t p_tolerance);
	real_t get_bake_interval() const;
	void set_up_vector_enabled(bool p_enable);
	bool is_up_vector_enabled() const;

	real_t get_baked_length() const;
	Vector3 sample_baked(real_t p_offset, bool p_cubic = false) const;
	Transform3D sample_baked_with_rotation(
		real_t p_offset, bool p_cubic = false, bool p_apply_tilt = false) const;
	real_t sample_baked_tilt(real_t p_offset) const;
	Vector3 sample_baked_up_vector(real_t p_offset, bool p_apply_tilt = false) const;
	PackedVector3Array get_baked_points() const; // Useful for going through.
	Vector<real_t> get_baked_tilts() const;		 // useful for going through
	PackedVector3Array get_baked_up_vectors() const;
	Vector<real_t> get_baked_dist_cache() const;
	Vector3 get_closest_point(const Vector3& p_to_point) const;
	real_t get_closest_offset(const Vector3& p_to_point) const;
	PackedVector3Array get_points() const;

	PackedVector3Array tessellate(
		int p_max_stages = 5, real_t p_tolerance = 4) const; // Useful for display.
	PackedVector3Array tessellate_even_length(
		int p_max_stages = 5, real_t p_length = 0.2) const; // Useful for baking.

	Curve3D();
};


using BlendShape = Pair<uint32_t, uint32_t>;

class ImporterMesh : public Resource
{
	using SurfaceLOD = Pair<Vector<int>, float>;
	using Surface = FlatTuple<Mesh::PrimitiveType, Vector<BlendShape>, Vector<SurfaceLOD>, Ref<Material>, String, uint64_t>;

	Vector<Surface> surfaces;
	Vector<String> blend_shapes;
	Mesh::BlendShapeMode blend_shape_mode = Mesh::BLEND_SHAPE_MODE_NORMALIZED;

	Ref<ArrayMesh> mesh;

	Ref<ImporterMesh> shadow_mesh;

	Size2i lightmap_size_hint;

protected:

public:
	void add_blend_shape(const String& p_name);
	int get_blend_shape_count() const;
	String get_blend_shape_name(int p_blend_shape) const;

	static String validate_blend_shape_name(const String& p_name);

	int get_surface_count() const;

	void set_blend_shape_mode(Mesh::BlendShapeMode p_blend_shape_mode);
	Mesh::BlendShapeMode get_blend_shape_mode() const;

	Mesh::PrimitiveType get_surface_primitive_type(int p_surface);
	String get_surface_name(int p_surface) const;
	void set_surface_name(int p_surface, const String& p_name);
	int get_surface_lod_count(int p_surface) const;
	Vector<int> get_surface_lod_indices(int p_surface, int p_lod) const;
	float get_surface_lod_size(int p_surface, int p_lod) const;
	Ref<Material> get_surface_material(int p_surface) const;
	uint64_t get_surface_format(int p_surface) const;

	void set_surface_material(int p_surface, const Ref<Material>& p_material);

	void optimize_indices();

	void create_shadow_mesh();
	Ref<ImporterMesh> get_shadow_mesh() const;

	Vector<Face3> get_faces() const;
#ifndef PHYSICS_3D_DISABLED
	Vector<Ref<Shape3D>> convex_decompose(
		const Ref<MeshConvexDecompositionSettings>& p_settings) const;
	Ref<Shape3D> create_convex_shape(
		bool p_clean = true, bool p_simplify = false) const;
	Ref<Shape3D> create_trimesh_shape() const;
#endif // PHYSICS_3D_DISABLED
	Ref<NavigationMesh> create_navigation_mesh();
	Error lightmap_unwrap_cached(const Transform3D& p_base_transform, float p_texel_size,
		const Vector<uint8_t>& p_src_cache, Vector<uint8_t>& r_dst_cache);

	void set_lightmap_size_hint(const Size2i& p_size);
	Size2i get_lightmap_size_hint() const;

	bool has_mesh() const;
	Ref<ArrayMesh> get_mesh(const Ref<ArrayMesh>& p_base = Ref<ArrayMesh>());
	static Ref<ImporterMesh> from_mesh(const Ref<Mesh>& p_mesh);
	void clear();
};


#ifndef PHYSICS_3D_DISABLED

#endif // PHYSICS_3D_DISABLED

class MeshLibrary : public Resource
{
	static inline PropertyListHelper base_property_helper;
	PropertyListHelper property_helper;
	bool init_property = false;

	bool _validate_index(int p_idx);

public:
#ifndef PHYSICS_3D_DISABLED
	using ShapeData = Pair<Ref<Shape3D>, Transform3D>;
#endif // PHYSICS_3D_DISABLED

	using Item = FlatTuple<String, String, Ref<Mesh>, Transform3D, RSE::ShadowCastingSetting, Vector<ShapeData>, Ref<Texture2D>, Ref<NavigationMesh>, Transform3D, uint32_t>;
	static inline Item make_item()
	{
		return Item(String(), String(), Ref<Mesh>(), Transform3D(), RSE::SHADOW_CASTING_SETTING_ON, Vector<ShapeData>(), Ref<Texture2D>(), Ref<NavigationMesh>(), Transform3D(), 1);
	}

private:
	RBMap<int, Item> item_map;

protected:
	bool _property_can_revert(const String& p_name) const
	{
		return property_helper.property_can_revert(p_name);
	}

	virtual void reset_state() override;

public:
	void create_item(int p_item);
	void set_item_name(int p_item, const String& p_name);
	void set_item_category(int p_item, const String& p_category);
	void set_item_mesh(int p_item, const Ref<Mesh>& p_mesh);
	void set_item_mesh_transform(int p_item, const Transform3D& p_transform);
	void set_item_mesh_cast_shadow(int p_item, RSE::ShadowCastingSetting p_shadow_casting_setting);
#ifndef NAVIGATION_3D_DISABLED
	void set_item_navigation_mesh(int p_item, const Ref<NavigationMesh>& p_navigation_mesh);
	void set_item_navigation_mesh_transform(int p_item, const Transform3D& p_transform);
	void set_item_navigation_layers(int p_item, uint32_t p_navigation_layers);
#endif // NAVIGATION_3D_DISABLED

#ifndef PHYSICS_3D_DISABLED
	void set_item_shapes(int p_item, const Vector<ShapeData>& p_shapes);
#endif // PHYSICS_3D_DISABLED
	void set_item_preview(int p_item, const Ref<Texture2D>& p_preview);

	String get_item_name(int p_item) const;
	String get_item_category(int p_item) const;
	Ref<Mesh> get_item_mesh(int p_item) const;
	Transform3D get_item_mesh_transform(int p_item) const;
	RSE::ShadowCastingSetting get_item_mesh_cast_shadow(int p_item) const;
	Ref<NavigationMesh> get_item_navigation_mesh(int p_item) const;
	Transform3D get_item_navigation_mesh_transform(int p_item) const;
	uint32_t get_item_navigation_layers(int p_item) const;
#ifndef PHYSICS_3D_DISABLED
	Vector<ShapeData> get_item_shapes(int p_item) const;
#endif // PHYSICS_3D_DISABLED
	Ref<Texture2D> get_item_preview(int p_item) const;

	void remove_item(int p_item);
	bool has_item(int p_item) const;

	void clear();

	int find_item_by_name(const String& p_name) const;

	Vector<int> get_item_list() const;

	int get_item_count() const { return item_map.size(); }

	int get_last_unused_item_id() const;

	MeshLibrary();
};



class SceneReplicationConfig final : public Resource
{
public:
	enum ReplicationMode
	{
		REPLICATION_MODE_NEVER,
		REPLICATION_MODE_ALWAYS,
		REPLICATION_MODE_ON_CHANGE,
	};

private:
	using ReplicationProperty = Pair<NodePath, Pair<bool, ReplicationMode>>;

	List<ReplicationProperty> properties;
	List<ReplicationProperty>::Element* _find_prop(const NodePath& p_path)
	{
		for (List<ReplicationProperty>::Element* E = properties.front(); E; E = E->next()) {
			if (E->get().first == p_path) {
				return E;
			}
		}
		return nullptr;
	}
	List<NodePath> spawn_props;
	List<NodePath> sync_props;
	List<NodePath> watch_props;
	bool dirty = false;

	void _update();

public:
	virtual void reset_state() override; // Required since we use variable amount of properties.

	void add_property(const NodePath& p_path, int p_index = -1);
	void remove_property(const NodePath& p_path);
	bool has_property(const NodePath& p_path) const;

	int property_get_index(const NodePath& p_path) const;
	bool property_get_spawn(const NodePath& p_path);
	void property_set_spawn(const NodePath& p_path, bool p_enabled);

	bool property_get_sync(const NodePath& p_path);
	void property_set_sync(const NodePath& p_path, bool p_enabled);

	bool property_get_watch(const NodePath& p_path);
	void property_set_watch(const NodePath& p_path, bool p_enabled);

	ReplicationMode property_get_replication_mode(const NodePath& p_path);
	void property_set_replication_mode(const NodePath& p_path, ReplicationMode p_mode);

	const List<NodePath>& get_spawn_properties();
	const List<NodePath>& get_sync_properties();
	const List<NodePath>& get_watch_properties();

	SceneReplicationConfig() {}
};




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
	_FORCE_INLINE_ real_t _interpolate(const real_t& p_a, const real_t& p_b, real_t p_c) const;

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
class OccluderPolygon2D : public Resource
{
public:
	enum CullMode
	{
		CULL_DISABLED,
		CULL_CLOCKWISE,
		CULL_COUNTER_CLOCKWISE
	};

private:
	RID occ_polygon;
	Vector<Vector2> polygon;
	bool closed = true;
	CullMode cull = CULL_DISABLED;

	mutable Rect2 item_rect;
	mutable bool rect_cache_dirty = true;

protected:

public:
#ifdef DEBUG_ENABLED
	virtual Rect2 _edit_get_rect() const;
	virtual bool _edit_is_selected_on_click(const Point2& p_point, double p_tolerance) const;
#endif // DEBUG_ENABLED
	void set_polygon(const Vector<Vector2>& p_polygon);
	Vector<Vector2> get_polygon() const;

	void set_closed(bool p_closed);
	bool is_closed() const;

	void set_cull_mode(CullMode p_mode);
	CullMode get_cull_mode() const;

	virtual RID get_rid() const override;
	OccluderPolygon2D();
	~OccluderPolygon2D();
};
class World3D : public Resource
{
private:
	RID scenario;
	mutable RID space;
#ifndef NAVIGATION_3D_DISABLED
	mutable RID navigation_map;
#endif // NAVIGATION_3D_DISABLED

	Ref<Environment> environment;
	Ref<Environment> fallback_environment;
	Ref<CameraAttributes> camera_attributes;
	Ref<Compositor> compositor;

	HashSet<void*> cameras;

protected:

	friend class Camera3D;

	void _register_camera(void* p_camera);
	void _remove_camera(void* p_camera);

public:
	RID get_space() const;
#ifndef NAVIGATION_3D_DISABLED
	RID get_navigation_map() const;
#endif // NAVIGATION_3D_DISABLED
	RID get_scenario() const;

	void set_environment(const Ref<Environment>& p_environment);
	Ref<Environment> get_environment() const;

	void set_fallback_environment(const Ref<Environment>& p_environment);
	Ref<Environment> get_fallback_environment() const;

	void set_camera_attributes(const Ref<CameraAttributes>& p_camera_attributes);
	Ref<CameraAttributes> get_camera_attributes() const;

	void set_compositor(const Ref<Compositor>& p_compositor);
	Ref<Compositor> get_compositor() const;

	_FORCE_INLINE_ const HashSet<void*>& get_cameras() const { return cameras; }

#ifndef PHYSICS_3D_DISABLED
	PhysicsDirectSpaceState3D* get_direct_space_state();
#endif // PHYSICS_3D_DISABLED

	World3D();
	~World3D();
};
class Occluder3D : public Resource
{
public:
	enum OccluderType
	{
		OCCLUDER_ARRAY,
		OCCLUDER_QUAD,
		OCCLUDER_BOX,
		OCCLUDER_SPHERE,
		OCCLUDER_POLYGON,
	};

private:
	static constexpr int RINGS = 7;
	static constexpr int RADIAL_SEGMENTS = 7;

	OccluderType occluder_type = OCCLUDER_ARRAY;

	RID occluder;
	PackedVector3Array vertices;
	PackedInt32Array indices;
	AABB aabb;

	PackedVector3Array array_vertices;
	PackedInt32Array array_indices;
	Size2 quad_size = Vector2(1.0f, 1.0f);
	Vector3 box_size = Vector3(1.0f, 1.0f, 1.0f);
	float radius = 1.0f;
	Vector<Vector2> polygon;

	mutable Ref<ArrayMesh> debug_mesh;
	mutable Vector<Vector3> debug_lines;

	bool _has_editable_3d_polygon_no_depth() const;

protected:
	void _update();
	void _update_arrays(PackedVector3Array& r_vertices, PackedInt32Array& r_indices);

public:
	void set_occluder_type(OccluderType p_type);
	OccluderType get_occluder_type() const;

	void set_arrays(PackedVector3Array p_vertices, PackedInt32Array p_indices);
	void set_vertices(PackedVector3Array p_vertices);
	void set_indices(PackedInt32Array p_indices);

	PackedVector3Array get_vertices() const;
	PackedInt32Array get_indices() const;

	void set_quad_size(const Size2& p_size);
	Size2 get_quad_size() const;

	void set_box_size(const Vector3& p_size);
	Vector3 get_box_size() const;

	void set_radius(float p_radius);
	float get_radius() const;

	void set_polygon(const Vector<Vector2>& p_polygon);
	Vector<Vector2> get_polygon() const;

	Vector<Vector3> get_debug_lines() const;
	Ref<ArrayMesh> get_debug_mesh() const;
	AABB get_aabb() const;

	virtual RID get_rid() const override;
	Occluder3D(OccluderType p_type = OCCLUDER_ARRAY);
	virtual ~Occluder3D();
};


static const float SPRITE_FRAME_MINIMUM_DURATION = 0.01;

class SpriteFrames : public Resource
{
public:
	enum LoopMode
	{
		LOOP_NONE,
		LOOP_LINEAR,
		LOOP_PINGPONG,
	};

private:
	using Frame = AtlasTexture::Frame;

	using Anim = Pair<Pair<double, LoopMode>, Vector<Frame>>;

	HashMap<String, Anim> animations;

protected:

public:
	void add_animation(const String& p_anim);
	bool has_animation(const String& p_anim) const;
	void duplicate_animation(const String& p_from, const String& p_to);
	void remove_animation(const String& p_anim);
	void rename_animation(const String& p_prev, const String& p_next);

	void get_animation_list(List<String>* r_animations) const;
	Vector<String> get_animation_names() const;

	void set_animation_speed(const String& p_anim, double p_fps);
	double get_animation_speed(const String& p_anim) const;

#ifndef DISABLE_DEPRECATED
	void set_animation_loop(const String& p_anim, bool p_loop);
	bool get_animation_loop(const String& p_anim) const;
#endif

	void set_animation_loop_mode(const String& p_anim, LoopMode p_loop_mode);
	LoopMode get_animation_loop_mode(const String& p_anim) const;

	void add_frame(const String& p_anim, const Ref<Texture2D>& p_texture,
		float p_duration = 1.0, int p_at_pos = -1);
	void set_frame(const String& p_anim, int p_idx, const Ref<Texture2D>& p_texture,
		float p_duration = 1.0);
	void remove_frame(const String& p_anim, int p_idx);

	int get_frame_count(const String& p_anim) const;

	_FORCE_INLINE_ Ref<Texture2D> get_frame_texture(const String& p_anim, int p_idx) const
	{
		HashMap<String, Anim>::ConstIterator E = animations.find(p_anim);
		ERR_FAIL_COND_V_MSG(
			!E, Ref<Texture2D>(), "Animation '" + String(p_anim) + "' doesn't exist.");
		ERR_FAIL_COND_V(p_idx < 0, Ref<Texture2D>());
		if (p_idx >= E->value.second.size()) {
			return Ref<Texture2D>();
		}

		return E->value.second[p_idx].first;
	}

	_FORCE_INLINE_ float get_frame_duration(const String& p_anim, int p_idx) const
	{
		HashMap<String, Anim>::ConstIterator E = animations.find(p_anim);
		ERR_FAIL_COND_V_MSG(!E, 1.0, "Animation '" + String(p_anim) + "' doesn't exist.");
		ERR_FAIL_COND_V(p_idx < 0, 1.0);
		if (p_idx >= E->value.second.size()) {
			return 1.0;
		}

		return E->value.second[p_idx].second;
	}

	void clear(const String& p_anim);
	void clear_all();

#ifdef TOOLS_ENABLED
	virtual void get_argument_options(
		const String& p_function, int p_idx, List<String>* r_options) const;
#endif

	SpriteFrames();
};

class Lightmapper
{
	VOLTAIRE_REFCOUNT_BODY(Lightmapper)
public:
	struct RDState;

private:
	RDState* rd_state = nullptr;

public:
	enum GenerateProbes
	{
		GENERATE_PROBES_DISABLED,
		GENERATE_PROBES_SUBDIV_4,
		GENERATE_PROBES_SUBDIV_8,
		GENERATE_PROBES_SUBDIV_16,
		GENERATE_PROBES_SUBDIV_32,
	};

	enum LightType
	{
		LIGHT_TYPE_DIRECTIONAL,
		LIGHT_TYPE_OMNI,
		LIGHT_TYPE_SPOT,
		LIGHT_TYPE_AREA,
	};

	enum BakeError
	{
		BAKE_OK,
		BAKE_ERROR_TEXTURE_EXCEEDS_MAX_SIZE,
		BAKE_ERROR_LIGHTMAP_CANT_PRE_BAKE_MESHES,
		BAKE_ERROR_ATLAS_TOO_SMALL,
		BAKE_ERROR_USER_ABORTED,
	};

	enum BakeQuality
	{
		BAKE_QUALITY_LOW,
		BAKE_QUALITY_MEDIUM,
		BAKE_QUALITY_HIGH,
		BAKE_QUALITY_ULTRA,
	};

	typedef bool (*BakeStepFunc)(
		float, const String&, void*, bool); // step index, step total, step description, userdata

	/* Per-mesh geometry and baked surface albedo/emission inputs for Lightmapper. */
	struct MeshData
	{
		Vector<Vector3> points;
		Vector<Vector2> uv2;
		Vector<Vector3> normal;
		Vector<RID> material;
		Ref<Image> albedo_on_uv2;
		Ref<Image> emission_on_uv2;
	};

	void add_mesh(const MeshData& p_mesh);
	void add_directional_light(const String& p_name, bool p_static, const Vector3& p_direction,
		const Color& p_color, float p_energy, float p_indirect_energy, float p_angular_distance,
		float p_shadow_blur);
	void add_omni_light(const String& p_name, bool p_static, const Vector3& p_position,
		const Color& p_color, float p_energy, float p_indirect_energy, float p_range,
		float p_attenuation, float p_size, float p_shadow_blur);
	void add_spot_light(const String& p_name, bool p_static, const Vector3& p_position,
		const Vector3& p_direction, const Color& p_color, float p_energy, float p_indirect_energy,
		float p_range, float p_attenuation, float p_spot_angle, float p_spot_attenuation,
		float p_size, float p_shadow_blur);
	void add_area_light(const String& p_name, bool p_static, const Vector3& p_position,
		const Vector3& p_direction, const Color& p_color, float p_energy, float p_indirect_energy,
		float p_range, float p_attenuation, const Vector3& p_area_width,
		const Vector3& p_area_height, float p_size, float p_shadow_blur,
		const Rect2& p_texture_rect, float p_max_mipmap);
	void add_area_light_atlas(
		const Vector2i& p_size, int p_mipmap_count, const PackedByteArray& p_atlas_data);
	void add_probe(const Vector3& p_position);
	BakeError bake(BakeQuality p_quality, bool p_use_denoiser, float p_denoiser_strength,
		int p_denoiser_range, int p_bounces, float p_bounce_indirect_energy, float p_bias,
		int p_max_texture_size, bool p_bake_sh, bool p_bake_shadowmask, bool p_texture_for_bounces,
		GenerateProbes p_generate_probes, const Ref<Image>& p_environment_panorama,
		const Basis& p_environment_transform, BakeStepFunc p_step_function = nullptr,
		void* p_step_userdata = nullptr, float p_exposure_normalization = 1.0,
		float p_supersampling_factor = 1.0);

	int get_bake_texture_count() const;
	Ref<Image> get_bake_texture(int p_index) const;
	int get_shadowmask_texture_count() const;
	Ref<Image> get_shadowmask_texture(int p_index) const;
	int get_bake_mesh_count() const;
	Rect2 get_bake_mesh_uv_scale(int p_index) const;
	int get_bake_mesh_texture_slice(int p_index) const;

	int get_bake_probe_count() const;
	Vector3 get_bake_probe_point(int p_probe) const;
	Vector<Color> get_bake_probe_sh(int p_probe) const;

	static Ref<Lightmapper> create();

	Lightmapper();
	~Lightmapper();
};

class MultiMesh : public Resource
{
public:
	enum TransformFormat
	{
		TRANSFORM_2D = RSE::MULTIMESH_TRANSFORM_2D,
		TRANSFORM_3D = RSE::MULTIMESH_TRANSFORM_3D
	};

	enum PhysicsInterpolationQuality
	{
		INTERP_QUALITY_FAST,
		INTERP_QUALITY_HIGH,
	};

private:
	Ref<Mesh> mesh;
	RID multimesh;
	TransformFormat transform_format = TRANSFORM_2D;
	AABB custom_aabb;
	bool use_colors = false;
	bool use_custom_data = false;
	int instance_count = 0;
	int visible_instance_count = -1;
	PhysicsInterpolationQuality _physics_interpolation_quality = INTERP_QUALITY_FAST;

protected:

#ifndef DISABLE_DEPRECATED
	// Kept for compatibility from 3.x to 4.0.
	void _set_transform_array(const Vector<Vector3>& p_array);
	Vector<Vector3> _get_transform_array() const;

	void _set_transform_2d_array(const Vector<Vector2>& p_array);
	Vector<Vector2> _get_transform_2d_array() const;

	void _set_color_array(const Vector<Color>& p_array);
	Vector<Color> _get_color_array() const;

	void _set_custom_data_array(const Vector<Color>& p_array);
	Vector<Color> _get_custom_data_array() const;
#endif
	void set_buffer(const Vector<float>& p_buffer);
	Vector<float> get_buffer() const;

	void set_buffer_interpolated(
		const Vector<float>& p_buffer_curr, const Vector<float>& p_buffer_prev);

public:
	void set_mesh(const Ref<Mesh>& p_mesh);
	Ref<Mesh> get_mesh() const;

	void set_use_colors(bool p_enable);
	bool is_using_colors() const;

	void set_use_custom_data(bool p_enable);
	bool is_using_custom_data() const;

	void set_transform_format(TransformFormat p_transform_format);
	TransformFormat get_transform_format() const;

	void set_instance_count(int p_count);
	int get_instance_count() const;

	void set_visible_instance_count(int p_count);
	int get_visible_instance_count() const;

	void set_physics_interpolation_quality(PhysicsInterpolationQuality p_quality);

	PhysicsInterpolationQuality get_physics_interpolation_quality() const
	{
		return _physics_interpolation_quality;
	}

	void set_instance_transform(int p_instance, const Transform3D& p_transform);
	void set_instance_transform_2d(int p_instance, const Transform2D& p_transform);
	Transform3D get_instance_transform(int p_instance) const;
	Transform2D get_instance_transform_2d(int p_instance) const;

	void set_instance_color(int p_instance, const Color& p_color);
	Color get_instance_color(int p_instance) const;

	void set_instance_custom_data(int p_instance, const Color& p_custom_data);
	Color get_instance_custom_data(int p_instance) const;

	void reset_instance_physics_interpolation(int p_instance);
	void reset_instances_physics_interpolation();

	void set_physics_interpolated(bool p_interpolated);

	void set_custom_aabb(const AABB& p_custom);
	AABB get_custom_aabb() const;

	virtual AABB get_aabb() const;

	virtual RID get_rid() const override;

	MultiMesh();
	~MultiMesh();
};

#ifndef NAVIGATION_3D_DISABLED
#endif // NAVIGATION_3D_DISABLED



class Skin : public Resource
{
	using Bind = Pair<Pair<int, String>, Transform3D>;

	Vector<Bind> binds;

	Bind* binds_ptr = nullptr;
	int bind_count = 0;

protected:
	virtual void reset_state() override;

public:
	void set_bind_count(int p_size);

	inline int get_bind_count() const { return bind_count; }

	void add_bind(int p_bone, const Transform3D& p_pose);
	void add_named_bind(const String& p_name, const Transform3D& p_pose);

	void set_bind_bone(int p_index, int p_bone);
	void set_bind_pose(int p_index, const Transform3D& p_pose);
	void set_bind_name(int p_index, const String& p_name);

	inline int get_bind_bone(int p_index) const
	{
		ERR_FAIL_INDEX_V(p_index, bind_count, -1);
		return binds_ptr[p_index].first.first;
	}

	inline String get_bind_name(int p_index) const
	{
		ERR_FAIL_INDEX_V(p_index, bind_count, String());
		return binds_ptr[p_index].first.second;
	}

	inline Transform3D get_bind_pose(int p_index) const
	{
		ERR_FAIL_INDEX_V(p_index, bind_count, Transform3D());
		return binds_ptr[p_index].second;
	}

	void clear_binds();

	Skin() = default;
};

typedef int BoneId;



using NumericRange = FlatTuple<double, double, double, double, double, bool, bool, bool, bool>;
inline NumericRange make_numeric_range()
{
	return NumericRange{0.0, 0.0, 100.0, 1.0, 0.0, false, false, false, false};
}
double num_range_snapped_r128(double p_value, double p_step);
double num_range_calc_value(const NumericRange& r_r, double p_val, double p_step);
bool num_range_set_value(NumericRange& r_r, double p_val);
bool num_range_set_min(NumericRange& r_r, double p_min);
bool num_range_set_max(NumericRange& r_r, double p_max);
bool num_range_set_step(NumericRange& r_r, double p_step);
bool num_range_set_page(NumericRange& r_r, double p_page);
bool num_range_set_as_ratio(NumericRange& r_r, double p_ratio);
double num_range_get_as_ratio(const NumericRange& r_r);
void num_range_append_configuration_warnings(const NumericRange& r_r, PackedStringArray& r_warnings);


class LabelSettings : public Resource
{
public:
	using StackedOutlineData = Pair<int32_t, Color>;

	using StackedShadowData = Pair<Pair<Vector2, Color>, int32_t>;

private:
	real_t line_spacing = 3;
	real_t paragraph_spacing = 0;

	Ref<Font> font;
	int font_size = Font::DEFAULT_FONT_SIZE;
	Color font_color = Color(1, 1, 1);

	int outline_size = 0;
	Color outline_color = Color(1, 1, 1);

	int shadow_size = 1;
	Color shadow_color = Color(0, 0, 0, 0);
	Vector2 shadow_offset = Vector2(1, 1);

	Vector<StackedOutlineData> stacked_outline_data;
	Vector<StackedShadowData> stacked_shadow_data;

	static inline PropertyListHelper stacked_outline_base_property_helper;
	static inline PropertyListHelper stacked_shadow_base_property_helper;
	PropertyListHelper stacked_outline_property_helper;
	PropertyListHelper stacked_shadow_property_helper;

	void _font_changed();

protected:

	bool _property_can_revert(const String& p_name) const
	{
		return stacked_outline_property_helper.property_can_revert(p_name) ||
			   stacked_shadow_property_helper.property_can_revert(p_name);
	}

public:
	void set_line_spacing(real_t p_spacing);
	real_t get_line_spacing() const;

	void set_paragraph_spacing(real_t p_spacing);
	real_t get_paragraph_spacing() const;

	void set_font(const Ref<Font>& p_font);
	Ref<Font> get_font() const;

	void set_font_size(int p_size);
	int get_font_size() const;

	void set_font_color(const Color& p_color);
	Color get_font_color() const;

	void set_outline_size(int p_size);
	int get_outline_size() const;

	void set_outline_color(const Color& p_color);
	Color get_outline_color() const;

	void set_shadow_size(int p_size);
	int get_shadow_size() const;

	void set_shadow_color(const Color& p_color);
	Color get_shadow_color() const;

	void set_shadow_offset(const Vector2& p_offset);
	Vector2 get_shadow_offset() const;

	Vector<StackedOutlineData> get_stacked_outline_data() const;
	int get_stacked_outline_count() const;
	void set_stacked_outline_count(int p_count);
	void add_stacked_outline(int p_index = -1);
	void move_stacked_outline(int p_from_index, int p_to_position);
	void remove_stacked_outline(int p_index);
	void set_stacked_outline_size(int p_index, int p_size);
	int get_stacked_outline_size(int p_index) const;
	void set_stacked_outline_color(int p_index, const Color& p_color);
	Color get_stacked_outline_color(int p_index) const;

	Vector<StackedShadowData> get_stacked_shadow_data() const;
	int get_stacked_shadow_count() const;
	void set_stacked_shadow_count(int p_count);
	void add_stacked_shadow(int p_index = -1);
	void move_stacked_shadow(int p_from_index, int p_to_position);
	void remove_stacked_shadow(int p_index);
	void set_stacked_shadow_offset(int p_index, const Vector2& p_offset);
	Vector2 get_stacked_shadow_offset(int p_index) const;
	void set_stacked_shadow_color(int p_index, const Color& p_color);
	Color get_stacked_shadow_color(int p_index) const;
	void set_stacked_shadow_outline_size(int p_index, int p_size);
	int get_stacked_shadow_outline_size(int p_index) const;

	LabelSettings() {}
};


#endif // SCENE_RESOURCES_WORLD_ANIMATION_RESOURCES_HH
