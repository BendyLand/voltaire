/**************************************************************************/
/*  scene_nodes_3d.hh                                                     */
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
#ifndef SCENE_MAIN_SCENE_NODES_3D_HH
#define SCENE_MAIN_SCENE_NODES_3D_HH

#include "scene/main/scene_node_core.hh"

class Node3D;
struct CollisionState3D;
class SkeletonModifier3D;
using PhysicalBoneSimulator3D = SkeletonModifier3D;


namespace Node3DEnums
{
enum RotationEditMode
{
	ROTATION_EDIT_MODE_EULER,
	ROTATION_EDIT_MODE_QUATERNION,
	ROTATION_EDIT_MODE_BASIS,
};
} // namespace Node3DEnums

struct Node3DState
{
	using ClientPhysicsInterpolationData = Pair<Pair<Transform3D, Transform3D>, Pair<uint64_t, uint64_t>>;

	Transform3D global_transform_interpolated;
	mutable Transform3D global_transform;
	mutable Transform3D local_transform;
	Transform3D local_transform_prev;

	mutable EulerOrder euler_rotation_order = EulerOrder::YXZ;
	mutable Vector3 euler_rotation;
	mutable Vector3 scale = Vector3(1, 1, 1);
	mutable Node3DEnums::RotationEditMode rotation_edit_mode = Node3DEnums::ROTATION_EDIT_MODE_EULER;

	mutable NodeMTNumeric<uint32_t> dirty;

	Viewport* viewport = nullptr;

	bool top_level : 1 = false;
	bool inside_world : 1 = false;
	bool vi_visible : 1 = false;
	bool ignore_notification : 1 = false;
	bool notify_local_transform : 1 = false;
	bool notify_transform : 1 = false;
	bool visible : 1 = true;
	bool disable_scale : 1 = false;

	bool fti_on_frame_xform_list : 1 = false;
	bool fti_on_frame_property_list : 1 = false;
	bool fti_on_tick_xform_list : 1 = false;
	bool fti_on_tick_property_list : 1 = false;
	bool fti_global_xform_interp_set : 1 = false;
	bool fti_frame_xform_force_update : 1 = false;
	bool fti_is_identity_xform : 1 = true;
	bool fti_processed : 1 = false;

	RID visibility_parent;
	Node3D* parent = nullptr;
	LocalVector<Node3D*> node3d_children;
	uint32_t index_in_parent = UINT32_MAX;
	ClientPhysicsInterpolationData* client_physics_interpolation_data = nullptr;

#ifdef TOOLS_ENABLED
	bool gizmos_requested : 1 = false;
	bool gizmos_disabled : 1 = false;
	bool gizmos_dirty : 1 = false;
	bool transform_gizmo_visible : 1 = false;
#endif
};

class Node3D : public Node
{
	friend struct RenderInstance3D;

public:
	using RotationEditMode = Node3DEnums::RotationEditMode;
	static constexpr RotationEditMode ROTATION_EDIT_MODE_EULER = Node3DEnums::ROTATION_EDIT_MODE_EULER;
	static constexpr RotationEditMode ROTATION_EDIT_MODE_QUATERNION = Node3DEnums::ROTATION_EDIT_MODE_QUATERNION;
	static constexpr RotationEditMode ROTATION_EDIT_MODE_BASIS = Node3DEnums::ROTATION_EDIT_MODE_BASIS;

private:
	enum TransformDirty
	{
		DIRTY_NONE = 0,
		DIRTY_EULER_ROTATION_AND_SCALE = 1,
		DIRTY_LOCAL_TRANSFORM = 2,
		DIRTY_GLOBAL_TRANSFORM = 4,
		DIRTY_GLOBAL_INTERPOLATED_TRANSFORM = 8,
	};

	using ClientPhysicsInterpolationData = Node3DState::ClientPhysicsInterpolationData;

	mutable SelfList<Node> xform_change{this};
	SelfList<Node3D> _client_physics_interpolation_node_3d_list{this};

public:
	using Data = Node3DState;
	Node3DState data;

private:
	NodePath visibility_parent_path;

	_FORCE_INLINE_ uint32_t _read_dirty_mask() const
	{
		return is_group_processing() ? data.dirty.mt.get() : data.dirty.st;
	}

	_FORCE_INLINE_ bool _test_dirty_bits(uint32_t p_bits) const
	{
		return (is_group_processing() ? data.dirty.mt.get() : data.dirty.st) & p_bits;
	}

	void _replace_dirty_mask(uint32_t p_mask) const;
	void _set_dirty_bits(uint32_t p_bits) const;
	void _clear_dirty_bits(uint32_t p_bits) const;

	void _update_gizmos();
	void _notify_dirty();
	void _propagate_transform_changed(Node3D* p_origin);

	void _propagate_visibility_changed();

	void _propagate_visibility_parent();
	void _update_visibility_parent(bool p_update_root);
	void _propagate_transform_changed_deferred();

protected:
	_FORCE_INLINE_ void set_ignore_transform_notification(bool p_ignore)
	{
		data.ignore_notification = p_ignore;
	}

	_FORCE_INLINE_ void _update_local_transform() const;
	_FORCE_INLINE_ void _update_rotation_and_scale() const;

	void _set_vi_visible(bool p_visible) { data.vi_visible = p_visible; }

	bool _is_vi_visible() const { return data.vi_visible; }

	Transform3D _get_global_transform_interpolated(real_t p_interpolation_fraction);

	const Transform3D& _get_cached_global_transform_interpolated() const
	{
		return data.global_transform_interpolated;
	}

	void _disable_client_physics_interpolation();

	// Calling this announces to the FTI system that a node has been moved,
	// or requires an update in terms of interpolation
	// (e.g. changing Camera zoom even if position hasn't changed).
	void fti_notify_node_changed(bool p_transform_changed = true);

	// Opportunity after FTI to update the servers
	// with global_transform_interpolated,
	// and any custom interpolated data in derived classes.
	// Make sure to call the parent class fti_update_servers(),
	// so all data is updated to the servers.
public:
	virtual void fti_update_servers_xform() {}

	virtual void fti_update_servers_property() {}

	// Pump the FTI data, also gives a chance for inherited classes
	// to pump custom data, but they *must* call the base class here too.
	// This is the opportunity for classes to move current values for
	// transforms and properties to stored previous values,
	// and this should take place both on ticks, and during resets.
	virtual void fti_pump_xform();

	virtual void fti_pump_property() {}

protected:
	void _notification(int p_what);
	VOLTAIRE_NOTIFICATION(Node3D, Node)
	static void _bind_methods();

	bool _property_can_revert(const String& p_name) const;

public:
	enum
	{
		NOTIFICATION_TRANSFORM_CHANGED = 2000, // Keep in sync with SceneTree.
		NOTIFICATION_ENTER_WORLD = 41,
		NOTIFICATION_EXIT_WORLD = 42,
		NOTIFICATION_VISIBILITY_CHANGED = 43,
		NOTIFICATION_LOCAL_TRANSFORM_CHANGED = 44,
	};

	Node3D* get_parent_node_3d() const;

	Ref<World3D> get_world_3d() const;

	void set_position(const Vector3& p_position);

	void set_rotation_edit_mode(RotationEditMode p_mode);
	RotationEditMode get_rotation_edit_mode() const;

	void set_rotation_order(EulerOrder p_order);
	void set_rotation(const Vector3& p_euler_rad);
	void set_rotation_degrees(const Vector3& p_euler_degrees);
	void set_scale(const Vector3& p_scale);

	void set_global_position(const Vector3& p_position);
	void set_global_basis(const Basis& p_basis);
	void set_global_rotation(const Vector3& p_euler_rad);
	void set_global_rotation_degrees(const Vector3& p_euler_degrees);

	Vector3 get_position() const;

	EulerOrder get_rotation_order() const;
	Vector3 get_rotation() const;
	Vector3 get_rotation_degrees() const;
	Vector3 get_scale() const;

	Vector3 get_global_position() const;
	Basis get_global_basis() const;
	Vector3 get_global_rotation() const;
	Vector3 get_global_rotation_degrees() const;

	void set_transform(const Transform3D& p_transform);
	void set_basis(const Basis& p_basis);
	void set_quaternion(const Quaternion& p_quaternion);
	void set_global_transform(const Transform3D& p_transform);

	Transform3D get_transform() const;
	Basis get_basis() const;
	Quaternion get_quaternion() const;
	Transform3D get_global_transform() const;

	Transform3D get_global_transform_interpolated();
	bool update_client_physics_interpolation_data();

#ifdef TOOLS_ENABLED
	virtual Transform3D get_global_gizmo_transform() const;
	virtual Transform3D get_local_gizmo_transform() const;

	virtual void set_transform_gizmo_visible(bool p_enabled)
	{
		data.transform_gizmo_visible = p_enabled;
	}

	virtual bool is_transform_gizmo_visible() const { return data.transform_gizmo_visible; }
#endif
	void reparent(Node* p_parent, bool p_keep_global_transform);
	void set_disable_gizmos(bool p_enabled);
	void update_gizmos();
	void clear_subgizmo_selection();
	void clear_gizmos();

	void set_as_top_level(bool p_enabled);
	void set_as_top_level_keep_local(bool p_enabled);
	bool is_set_as_top_level() const;

	void set_disable_scale(bool p_enabled);
	bool is_scale_disabled() const;

	_FORCE_INLINE_ bool is_inside_world() const { return data.inside_world; }

	Transform3D get_relative_transform(const Node* p_parent) const;

	void rotate(const Vector3& p_axis, real_t p_angle);
	void rotate_x(real_t p_angle);
	void rotate_y(real_t p_angle);
	void rotate_z(real_t p_angle);
	void translate(const Vector3& p_offset);
	void scale(const Vector3& p_ratio);

	void rotate_object_local(const Vector3& p_axis, real_t p_angle);
	void scale_object_local(const Vector3& p_scale);
	void translate_object_local(const Vector3& p_offset);

	void global_rotate(const Vector3& p_axis, real_t p_angle);
	void global_scale(const Vector3& p_scale);
	void global_translate(const Vector3& p_offset);

	void look_at(
		const Vector3& p_target, const Vector3& p_up = Vector3::UP, bool p_use_model_front = false);
	void look_at_from_position(const Vector3& p_pos, const Vector3& p_target,
		const Vector3& p_up = Vector3::UP, bool p_use_model_front = false);

	Vector3 to_local(Vector3 p_global) const;
	Vector3 to_global(Vector3 p_local) const;

	void set_notify_transform(bool p_enabled);
	bool is_transform_notification_enabled() const;

	void set_notify_local_transform(bool p_enabled);
	bool is_local_transform_notification_enabled() const;

	void orthonormalize();
	void set_identity();

	void set_visible(bool p_visible);
	void show();
	void hide();
	bool is_visible() const;
	bool is_visible_in_tree() const;

	void force_update_transform();

	void set_visibility_parent(const NodePath& p_path);
	NodePath get_visibility_parent() const;

	virtual bool has_render_instance() const { return false; }
	virtual CollisionState3D* get_collision_state_3d() { return nullptr; }
	virtual const CollisionState3D* get_collision_state_3d() const { return nullptr; }

	Node3D() { node_type_flags |= NODE_FLAG_NODE_3D; }
	~Node3D();
};

inline Node3D* node_as_node_3d(Node* p_node) { return (p_node && (p_node->node_type_flags & Node::NODE_FLAG_NODE_3D)) ? static_cast<Node3D*>(p_node) : nullptr; }
inline const Node3D* node_as_node_3d(const Node* p_node) { return (p_node && (p_node->node_type_flags & Node::NODE_FLAG_NODE_3D)) ? static_cast<const Node3D*>(p_node) : nullptr; }
class NavigationAgent3D final : public Node
{
	Node3D* agent_parent = nullptr;

	RID agent;
	RID map_override;

	bool avoidance_enabled = false;
	bool use_3d_avoidance = false;
	uint32_t avoidance_layers = 1;
	uint32_t avoidance_mask = 1;
	real_t avoidance_priority = 1.0;
	uint32_t navigation_layers = 1;
	NavigationPathQueryParameters3D::PathfindingAlgorithm pathfinding_algorithm =
		NavigationPathQueryParameters3D::PathfindingAlgorithm::PATHFINDING_ALGORITHM_ASTAR;
	NavigationPathQueryParameters3D::PathPostProcessing path_postprocessing =
		NavigationPathQueryParameters3D::PathPostProcessing::PATH_POSTPROCESSING_CORRIDORFUNNEL;
	uint32_t path_metadata_flags =
		NavigationPathQueryParameters3D::PathMetadataFlags::PATH_METADATA_INCLUDE_ALL;

	real_t path_desired_distance = 1.0;
	real_t target_desired_distance = 1.0;
	real_t height = NavigationDefaults3D::AVOIDANCE_AGENT_HEIGHT;
	real_t radius = NavigationDefaults3D::AVOIDANCE_AGENT_RADIUS;
	real_t path_height_offset = 0.0;
	real_t neighbor_distance = NavigationDefaults3D::AVOIDANCE_AGENT_NEIGHBOR_DISTANCE;
	int max_neighbors = NavigationDefaults3D::AVOIDANCE_AGENT_MAX_NEIGHBORS;
	real_t time_horizon_agents = NavigationDefaults3D::AVOIDANCE_AGENT_TIME_HORIZON_AGENTS;
	real_t time_horizon_obstacles = NavigationDefaults3D::AVOIDANCE_AGENT_TIME_HORIZON_OBSTACLES;
	real_t max_speed = NavigationDefaults3D::AVOIDANCE_AGENT_MAX_SPEED;
	real_t path_max_distance = 5.0;
	bool simplify_path = false;
	real_t simplify_epsilon = 0.0;
	float path_return_max_length = 0.0;
	float path_return_max_radius = 0.0;
	int path_search_max_polygons = NavigationDefaults3D::path_search_max_polygons;
	float path_search_max_distance = 0.0;

	Vector3 target_position;

	Ref<NavigationPathQueryParameters3D> navigation_query;
	Ref<NavigationPathQueryResult3D> navigation_result;
	int navigation_path_index = 0;

	Vector3 safe_velocity;

	Vector3 velocity;
	bool velocity_submitted = false;

	Vector3 velocity_forced;
	bool velocity_forced_submitted = false;

	bool keep_y_velocity = true;
	float stored_y_velocity = 0.0;

	bool target_position_submitted = false;
	bool target_reached = false;
	bool navigation_finished = true;
	bool last_waypoint_reached = false;

	bool debug_enabled = false;
	float debug_path_custom_point_size = 4.0;
	bool debug_use_custom = false;
	Color debug_path_custom_color = Color(1.0, 1.0, 1.0, 1.0);
#ifdef DEBUG_ENABLED
	bool debug_path_dirty = true;
	RID debug_path_instance;
	Ref<ArrayMesh> debug_path_mesh;
	Ref<StandardMaterial3D> debug_agent_path_line_custom_material;
	Ref<StandardMaterial3D> debug_agent_path_point_custom_material;
#endif // DEBUG_ENABLED

protected:
	void _notification(int p_what);
	VOLTAIRE_NOTIFICATION(NavigationAgent3D, Node)

public:
	NavigationAgent3D();
	~NavigationAgent3D();

	RID get_rid() const { return agent; }

	void set_avoidance_enabled(bool p_enabled);
	bool get_avoidance_enabled() const;

	void set_agent_parent(Node* p_agent_parent);

	void set_navigation_layers(uint32_t p_navigation_layers);
	uint32_t get_navigation_layers() const;

	void set_navigation_layer_value(int p_layer_number, bool p_value);
	bool get_navigation_layer_value(int p_layer_number) const;

	void set_pathfinding_algorithm(
		const NavigationPathQueryParameters3D::PathfindingAlgorithm p_pathfinding_algorithm);

	NavigationPathQueryParameters3D::PathfindingAlgorithm get_pathfinding_algorithm() const
	{
		return pathfinding_algorithm;
	}

	void set_path_postprocessing(
		const NavigationPathQueryParameters3D::PathPostProcessing p_path_postprocessing);

	NavigationPathQueryParameters3D::PathPostProcessing get_path_postprocessing() const
	{
		return path_postprocessing;
	}

	void set_path_metadata_flags(uint32_t p_flags);

	uint32_t get_path_metadata_flags() const { return path_metadata_flags; }

	void set_navigation_map(RID p_navigation_map);
	RID get_navigation_map() const;

	void set_path_desired_distance(real_t p_dd);

	real_t get_path_desired_distance() const { return path_desired_distance; }

	void set_target_desired_distance(real_t p_dd);

	real_t get_target_desired_distance() const { return target_desired_distance; }

	void set_radius(real_t p_radius);

	real_t get_radius() const { return radius; }

	void set_height(real_t p_height);

	real_t get_height() const { return height; }

	void set_path_height_offset(real_t p_path_height_offset);

	real_t get_path_height_offset() const { return path_height_offset; }

	void set_use_3d_avoidance(bool p_use_3d_avoidance);

	bool get_use_3d_avoidance() const { return use_3d_avoidance; }

	void set_keep_y_velocity(bool p_enabled);
	bool get_keep_y_velocity() const;

	void set_neighbor_distance(real_t p_distance);

	real_t get_neighbor_distance() const { return neighbor_distance; }

	void set_max_neighbors(int p_count);

	int get_max_neighbors() const { return max_neighbors; }

	void set_time_horizon_agents(real_t p_time_horizon);

	real_t get_time_horizon_agents() const { return time_horizon_agents; }

	void set_time_horizon_obstacles(real_t p_time_horizon);

	real_t get_time_horizon_obstacles() const { return time_horizon_obstacles; }

	void set_max_speed(real_t p_max_speed);

	real_t get_max_speed() const { return max_speed; }

	void set_path_max_distance(real_t p_pmd);
	real_t get_path_max_distance();

	void set_target_position(Vector3 p_position);
	Vector3 get_target_position() const;

	void set_simplify_path(bool p_enabled);
	bool get_simplify_path() const;

	void set_simplify_epsilon(real_t p_epsilon);
	real_t get_simplify_epsilon() const;

	void set_path_return_max_length(float p_length);
	float get_path_return_max_length() const;

	void set_path_return_max_radius(float p_radius);
	float get_path_return_max_radius() const;

	void set_path_search_max_polygons(int p_max_polygons);
	int get_path_search_max_polygons() const;

	void set_path_search_max_distance(float p_distance);
	float get_path_search_max_distance() const;

	float get_path_length() const;

	Vector3 get_next_path_position();

	Ref<NavigationPathQueryResult3D> get_current_navigation_result() const
	{
		return navigation_result;
	}

	const Vector<Vector3>& get_current_navigation_path() const
	{
		return navigation_result->get_path();
	}

	int get_current_navigation_path_index() const { return navigation_path_index; }

	real_t distance_to_target() const;
	bool is_target_reached() const;
	bool is_target_reachable();
	bool is_navigation_finished();
	Vector3 get_final_position();

	void set_velocity(const Vector3 p_velocity);

	Vector3 get_velocity() { return velocity; }

	void set_velocity_forced(const Vector3 p_velocity);

	void _avoidance_done(Vector3 p_new_velocity);

	PackedStringArray get_configuration_warnings() const override;

	void set_avoidance_layers(uint32_t p_layers);
	uint32_t get_avoidance_layers() const;

	void set_avoidance_mask(uint32_t p_mask);
	uint32_t get_avoidance_mask() const;

	void set_avoidance_layer_value(int p_layer_number, bool p_value);
	bool get_avoidance_layer_value(int p_layer_number) const;

	void set_avoidance_mask_value(int p_mask_number, bool p_value);
	bool get_avoidance_mask_value(int p_mask_number) const;

	void set_avoidance_priority(real_t p_priority);
	real_t get_avoidance_priority() const;

	void set_debug_enabled(bool p_enabled);
	bool get_debug_enabled() const;

	void set_debug_use_custom(bool p_enabled);
	bool get_debug_use_custom() const;

	void set_debug_path_custom_color(Color p_color);
	Color get_debug_path_custom_color() const;

	void set_debug_path_custom_point_size(float p_point_size);
	float get_debug_path_custom_point_size() const;

private:
	bool _is_target_reachable() const;
	Vector3 _get_final_position() const;

	void _update_navigation();
	void _advance_waypoints(const Vector3& p_origin);
	void _request_repath();

	bool _is_last_waypoint() const;
	void _move_to_next_waypoint();
	bool _is_within_waypoint_distance(const Vector3& p_origin) const;
	bool _is_within_target_distance(const Vector3& p_origin) const;

	void _trigger_waypoint_reached();
	void _transition_to_navigation_finished();
	void _transition_to_target_reached();

#ifdef DEBUG_ENABLED
	void _navigation_debug_changed();
	void _update_debug_path();
#endif // DEBUG_ENABLED
};

class NavigationLink3D final : public Node3D
{
	bool enabled = true;
	RID link;
	RID map_override;
	bool bidirectional = true;
	uint32_t navigation_layers = 1;
	Vector3 end_position;
	Vector3 start_position;
	real_t enter_cost = 0.0;
	real_t travel_cost = 1.0;

#ifdef DEBUG_ENABLED
	RID debug_instance;
	Ref<ArrayMesh> debug_mesh;

	void _update_debug_mesh();
#endif // DEBUG_ENABLED

protected:
	void _notification(int p_what);
	VOLTAIRE_NOTIFICATION(NavigationLink3D, Node3D)

public:
	NavigationLink3D();
	~NavigationLink3D();

	RID get_rid() const;

	bool is_enabled() const { return enabled; }

	void set_navigation_map(RID p_navigation_map);
	RID get_navigation_map() const;

	bool is_bidirectional() const { return bidirectional; }

	void set_navigation_layers(uint32_t p_navigation_layers);

	uint32_t get_navigation_layers() const { return navigation_layers; }

	void set_navigation_layer_value(int p_layer_number, bool p_value);
	bool get_navigation_layer_value(int p_layer_number) const;

	Vector3 get_start_position() const { return start_position; }

	Vector3 get_end_position() const { return end_position; }

	Vector3 get_global_start_position() const;

	Vector3 get_global_end_position() const;

	void set_enter_cost(real_t p_enter_cost);

	real_t get_enter_cost() const { return enter_cost; }

	void set_travel_cost(real_t p_travel_cost);

	real_t get_travel_cost() const { return travel_cost; }

	PackedStringArray get_configuration_warnings() const override;

private:
	void _link_enter_navigation_map();
	void _link_exit_navigation_map();
	void _link_update_transform();
};

class NavigationObstacle3D final : public Node3D
{
	RID obstacle;
	RID map_before_pause;
	RID map_override;
	RID map_current;

	real_t height = 1.0;
	real_t radius = 0.0;

	Vector<Vector3> vertices;
	bool vertices_are_clockwise = true;
	bool vertices_are_valid = true;

	bool avoidance_enabled = true;
	uint32_t avoidance_layers = 1;

	bool use_3d_avoidance = false;

	Vector3 velocity;
	Vector3 previous_velocity;
	bool velocity_submitted = false;

	bool affect_navigation_mesh = false;
	bool carve_navigation_mesh = false;

#ifdef DEBUG_ENABLED
	RID fake_agent_radius_debug_instance_rid;
	RID fake_agent_radius_debug_mesh_rid;

	RID static_obstacle_debug_instance_rid;
	RID static_obstacle_debug_mesh_rid;

private:
	void _update_debug();
	void _update_fake_agent_radius_debug();
	void _update_static_obstacle_debug();
	void _clear_debug();
#endif // DEBUG_ENABLED

protected:
	void _notification(int p_what);
	VOLTAIRE_NOTIFICATION(NavigationObstacle3D, Node3D)

public:
	NavigationObstacle3D();
	~NavigationObstacle3D();

	RID get_rid() const { return obstacle; }

	void set_avoidance_enabled(bool p_enabled);
	bool get_avoidance_enabled() const;

	void set_navigation_map(RID p_navigation_map);
	RID get_navigation_map() const;

	void set_radius(real_t p_radius);

	real_t get_radius() const { return radius; }

	void set_height(real_t p_height);

	real_t get_height() const { return height; }

	void set_vertices(const Vector<Vector3>& p_vertices);

	const Vector<Vector3>& get_vertices() const { return vertices; }

	bool are_vertices_clockwise() const { return vertices_are_clockwise; }

	bool are_vertices_valid() const { return vertices_are_valid; }

	void set_avoidance_layers(uint32_t p_layers);
	uint32_t get_avoidance_layers() const;

	void set_avoidance_layer_value(int p_layer_number, bool p_value);
	bool get_avoidance_layer_value(int p_layer_number) const;

	void set_use_3d_avoidance(bool p_use_3d_avoidance);

	bool get_use_3d_avoidance() const { return use_3d_avoidance; }

	void set_velocity(const Vector3 p_velocity);

	Vector3 get_velocity() const { return velocity; }

	void _avoidance_done(Vector3 p_new_velocity); // Dummy

	void set_affect_navigation_mesh(bool p_enabled);
	bool get_affect_navigation_mesh() const;

	void set_carve_navigation_mesh(bool p_enabled);
	bool get_carve_navigation_mesh() const;

	PackedStringArray get_configuration_warnings() const override;

private:
	static RID _navmesh_source_geometry_parser;

public:
	static void navmesh_parse_init();
	static void navmesh_parse_source_geometry(const Ref<NavigationMesh>& p_navigation_mesh,
		Ref<NavigationMeshSourceGeometryData3D> p_source_geometry_data, Node* p_node);

private:
	void _update_map(RID p_map);
	void _update_position(const Vector3 p_position);
	void _update_transform();
	void _update_use_3d_avoidance(bool p_use_3d_avoidance);
};

class NavigationRegion3D final : public Node3D
{
	bool enabled = true;
	bool use_edge_connections = true;

	RID region;
	RID map_override;
	uint32_t navigation_layers = 1;
	real_t enter_cost = 0.0;
	real_t travel_cost = 1.0;
	Ref<NavigationMesh> navigation_mesh;

	void _navigation_mesh_changed();

	AABB bounds;

#ifdef DEBUG_ENABLED
	RID debug_instance;
	RID debug_edge_connections_instance;
	Ref<ArrayMesh> debug_mesh;
	Ref<ArrayMesh> debug_edge_connections_mesh;

private:
	void _update_debug_mesh();
	void _update_debug_edge_connections_mesh();
	void _navigation_map_changed(RID p_map);
	void _navigation_debug_changed();
#endif // DEBUG_ENABLED

protected:
	void _notification(int p_what);
	VOLTAIRE_NOTIFICATION(NavigationRegion3D, Node3D)

public:
	RID get_rid() const;

	bool is_enabled() const;

	void set_navigation_map(RID p_navigation_map);
	RID get_navigation_map() const;

	void set_use_edge_connections(bool p_enabled);
	bool get_use_edge_connections() const;

	void set_navigation_layers(uint32_t p_navigation_layers);
	uint32_t get_navigation_layers() const;

	void set_navigation_layer_value(int p_layer_number, bool p_value);
	bool get_navigation_layer_value(int p_layer_number) const;

	RID get_region_rid() const;

	void set_enter_cost(real_t p_enter_cost);
	real_t get_enter_cost() const;

	void set_travel_cost(real_t p_travel_cost);
	real_t get_travel_cost() const;

	void set_navigation_mesh(const Ref<NavigationMesh>& p_navigation_mesh);
	Ref<NavigationMesh> get_navigation_mesh() const;

	void bake_navigation_mesh(bool p_on_thread);
	void _bake_finished();
	bool is_baking() const;

	PackedStringArray get_configuration_warnings() const override;

	AABB get_bounds() const { return bounds; }

	NavigationRegion3D();
	~NavigationRegion3D();

private:
	void _update_bounds();
	void _region_enter_navigation_map();
	void _region_exit_navigation_map();
	void _region_update_transform();
};

class Path3D : public Node3D
{
private:
	Ref<Curve3D> curve;
	RID debug_instance;
	Color debug_custom_color;
	Ref<ArrayMesh> debug_mesh;
	Ref<Material> debug_material;

	void _update_debug_mesh();
	void _update_debug_path_material();
	void _curve_changed();

protected:

public:
	void set_curve(const Ref<Curve3D>& p_curve);
	Ref<Curve3D> get_curve() const;

	const Color& get_debug_custom_color() const;
	void set_debug_custom_color(const Color& p_color);

	Ref<StandardMaterial3D> get_debug_material();

	Path3D();
	~Path3D();
};

inline Path3D* node_as_path_3d(Node* p_node) { return (p_node && (p_node->node_type_flags & Node::NODE_FLAG_PATH_3D)) ? static_cast<Path3D*>(p_node) : nullptr; }
inline const Path3D* node_as_path_3d(const Node* p_node) { return (p_node && (p_node->node_type_flags & Node::NODE_FLAG_PATH_3D)) ? static_cast<const Path3D*>(p_node) : nullptr; }

class PathFollow3D : public Node3D
{
public:
	enum RotationMode
	{
		ROTATION_NONE,
		ROTATION_Y,
		ROTATION_XY,
		ROTATION_XYZ,
		ROTATION_ORIENTED
	};

private:
	Path3D* path = nullptr;
	real_t progress = 0.0;
	real_t h_offset = 0.0;
	real_t v_offset = 0.0;
	bool cubic = true;
	bool loop = true;
	bool tilt_enabled = true;
	bool use_model_front = false;
	RotationMode rotation_mode = ROTATION_XYZ;

protected:

public:
	void set_progress(real_t p_progress);
	real_t get_progress() const;

	void set_h_offset(real_t p_h_offset);
	real_t get_h_offset() const;

	void set_v_offset(real_t p_v_offset);
	real_t get_v_offset() const;

	void set_progress_ratio(real_t p_ratio);
	real_t get_progress_ratio() const;

	void set_loop(bool p_loop);
	bool has_loop() const;

	void set_tilt_enabled(bool p_enabled);
	bool is_tilt_enabled() const;

	RotationMode get_rotation_mode() const;

	void set_use_model_front(bool p_use_model_front);
	bool is_using_model_front() const;

	void set_cubic_interpolation_enabled(bool p_enabled);
	bool is_cubic_interpolation_enabled() const;

	PackedStringArray get_configuration_warnings() const override;

	void update_transform();

	static Transform3D correct_posture(
		Transform3D p_transform, PathFollow3D::RotationMode p_rotation_mode);
};

/*
	XRNode3D is a consolidated helper node that binds to an XRTracker
	(supporting generic tracker, controller, and anchor modes).

	It must be a child node of an XROrigin3D node.
*/

class XRNode3D final : public Node3D
{
public:
	enum Mode
	{
		MODE_TRACKER,
		MODE_CONTROLLER,
		MODE_ANCHOR,
	};

private:
	Mode mode = MODE_TRACKER;
	String tracker_name;
	String pose_name = SceneString(default_);
	bool has_tracking_data = false;
	bool show_when_tracked = false;
	Vector3 size;

	Ref<XRTracker> tracker;

	void _bind_tracker();
	void _unbind_tracker();
	void _changed_tracker(const String& p_tracker_name, int p_tracker_type);
	void _removed_tracker(const String& p_tracker_name, int p_tracker_type);

	void _pose_changed(const Ref<XRPose>& p_pose);
	void _pose_lost_tracking(const Ref<XRPose>& p_pose);
	void _set_has_tracking_data(bool p_has_tracking_data);

	void _update_visibility();

	void _button_pressed(const String& p_name);
	void _button_released(const String& p_name);
	void _input_float_changed(const String& p_name, float p_value);
	void _input_vector2_changed(const String& p_name, Vector2 p_value);
	void _profile_changed(const String& p_role);

public:
	void set_mode(Mode p_mode);
	Mode get_mode() const { return mode; }

	void set_tracker(const String& p_tracker_name);
	String get_tracker() const;

	void set_pose_name(const String& p_pose);
	String get_pose_name() const;

	bool get_is_active() const;
	bool get_has_tracking_data() const;

	void set_show_when_tracked(bool p_show);
	bool get_show_when_tracked() const;

	void trigger_haptic_pulse(const String& p_action_name, double p_frequency, double p_amplitude,
		double p_duration_sec, double p_delay_sec = 0);

	Ref<XRPose> get_pose();

	// Controller methods (MODE_CONTROLLER)
	bool is_button_pressed(const String& p_name) const;
	XRTracker::InputValue get_input(const String& p_name) const;
	float get_float(const String& p_name) const;
	Vector2 get_vector2(const String& p_name) const;
	XRTracker::TrackerHand get_tracker_hand() const;

	// Anchor methods (MODE_ANCHOR)
	Vector3 get_size() const;
	Plane get_plane() const;

	PackedStringArray get_configuration_warnings() const override;

	XRNode3D(Mode p_mode = MODE_TRACKER);
	~XRNode3D();
};

/*
	XROrigin3D is a special spatial node that acts as our origin point mapping our real world center
	of our tracking volume into our virtual world.
*/

class XROrigin3D final : public Node3D
{
private:
	bool current = false;
	static Vector<XROrigin3D*> origin_nodes; // all origin nodes in tree

	void _set_current(bool p_enabled, bool p_update_others);

protected:
	virtual void _physics_interpolated_changed() override;

public:
	PackedStringArray get_configuration_warnings() const override;

	real_t get_world_scale() const;
	void set_world_scale(real_t p_world_scale);

	void set_current(bool p_enabled);
	bool is_current() const;

	XROrigin3D() { node_type_flags |= NODE_FLAG_XR_ORIGIN_3D; }
};

inline XROrigin3D* node_as_xr_origin_3d(Node* p_node) { return (p_node && (p_node->node_type_flags & Node::NODE_FLAG_XR_ORIGIN_3D)) ? static_cast<XROrigin3D*>(p_node) : nullptr; }
inline const XROrigin3D* node_as_xr_origin_3d(const Node* p_node) { return (p_node && (p_node->node_type_flags & Node::NODE_FLAG_XR_ORIGIN_3D)) ? static_cast<const XROrigin3D*>(p_node) : nullptr; }
struct RenderInstance3D
{
	enum GetFacesFlags
	{
		FACES_SOLID = 1,
		FACES_ENCLOSING = 2,
		FACES_DYNAMIC = 4,
	};

	enum ShadowCastingSetting
	{
		SHADOW_CASTING_SETTING_OFF = RSE::SHADOW_CASTING_SETTING_OFF,
		SHADOW_CASTING_SETTING_ON = RSE::SHADOW_CASTING_SETTING_ON,
		SHADOW_CASTING_SETTING_DOUBLE_SIDED = RSE::SHADOW_CASTING_SETTING_DOUBLE_SIDED,
		SHADOW_CASTING_SETTING_SHADOWS_ONLY = RSE::SHADOW_CASTING_SETTING_SHADOWS_ONLY,
	};

	enum GIMode
	{
		GI_MODE_DISABLED,
		GI_MODE_STATIC,
		GI_MODE_DYNAMIC,
	};

	enum LightmapScale
	{
		LIGHTMAP_SCALE_1X,
		LIGHTMAP_SCALE_2X,
		LIGHTMAP_SCALE_4X,
		LIGHTMAP_SCALE_8X,
		LIGHTMAP_SCALE_MAX,
	};

	enum VisibilityRangeFadeMode
	{
		VISIBILITY_RANGE_FADE_DISABLED = RSE::VISIBILITY_RANGE_FADE_DISABLED,
		VISIBILITY_RANGE_FADE_SELF = RSE::VISIBILITY_RANGE_FADE_SELF,
		VISIBILITY_RANGE_FADE_DEPENDENCIES = RSE::VISIBILITY_RANGE_FADE_DEPENDENCIES,
	};

	RID base;
	RID instance;
	uint32_t layers = 1;
	float sorting_offset = 0.0f;
	bool sorting_use_aabb_center = true;

	ShadowCastingSetting shadow_casting_setting = SHADOW_CASTING_SETTING_ON;
	Ref<Material> material_override;
	Ref<Material> material_overlay;

	float visibility_range_begin = 0.0f;
	float visibility_range_end = 0.0f;
	float visibility_range_begin_margin = 0.0f;
	float visibility_range_end_margin = 0.0f;
	VisibilityRangeFadeMode visibility_range_fade_mode = VISIBILITY_RANGE_FADE_DISABLED;

	float transparency = 0.0f;
	float lod_bias = 1.0f;
	mutable HashMap<String, String> instance_shader_parameter_property_remap;

	float extra_cull_margin = 0.0f;
	AABB custom_aabb;
	float lightmap_texel_scale = 1.0f;
	GIMode gi_mode = GI_MODE_STATIC;
	bool ignore_occlusion_culling = false;

	void update_visibility(Node3D* p_owner);
	void set_instance_use_identity_transform(Node3D* p_owner, bool p_enable);
	void fti_update_servers_xform(Node3D* p_owner);
	void notification(Node3D* p_owner, int p_what);

	RID get_instance() const;

	void set_base(const RID& p_base);
	RID get_base() const;

	void set_layer_mask(uint32_t p_mask);
	uint32_t get_layer_mask() const;

	void set_layer_mask_value(int p_layer_number, bool p_enable);
	bool get_layer_mask_value(int p_layer_number) const;

	void set_sorting_offset(float p_offset);
	float get_sorting_offset() const;

	void set_sorting_use_aabb_center(bool p_enabled);
	bool is_sorting_use_aabb_center() const;

	void set_cast_shadows_setting(ShadowCastingSetting p_shadow_casting_setting);
	ShadowCastingSetting get_cast_shadows_setting() const;

	float get_transparency() const;
	float get_visibility_range_begin() const;
	float get_visibility_range_end() const;
	float get_visibility_range_begin_margin() const;
	float get_visibility_range_end_margin() const;
	VisibilityRangeFadeMode get_visibility_range_fade_mode() const;

	void set_material_override(const Ref<Material>& p_material);
	Ref<Material> get_material_override() const;

	void set_material_overlay(const Ref<Material>& p_material);
	Ref<Material> get_material_overlay() const;

	void set_extra_cull_margin(float p_margin);
	float get_extra_cull_margin() const;

	void set_lod_bias(float p_bias);
	float get_lod_bias() const;

	void set_gi_mode(GIMode p_mode);
	GIMode get_gi_mode() const;

	void set_lightmap_texel_scale(float p_scale);
	float get_lightmap_texel_scale() const;

	AABB get_custom_aabb() const;

	void set_ignore_occlusion_culling(bool p_enabled);
	bool is_ignoring_occlusion_culling() const;

	const String* _instance_uniform_get_remap(const String& p_name) const;
	void append_geometry_warnings(PackedStringArray& r_warnings) const;

	RenderInstance3D() = default;
	~RenderInstance3D();
};

class Decal : public Node3D
{
public:
	RenderInstance3D render_instance;

	enum DecalTexture
	{
		TEXTURE_ALBEDO,
		TEXTURE_NORMAL,
		TEXTURE_ORM,
		TEXTURE_EMISSION,
		TEXTURE_MAX
	};

private:
	RID decal;
	Vector3 size = Vector3(2, 2, 2);
	Ref<Texture2D> textures[TEXTURE_MAX];
	real_t emission_energy = 1.0;
	real_t albedo_mix = 1.0;
	Color modulate = Color(1, 1, 1, 1);
	uint32_t cull_mask = (1 << 20) - 1;
	real_t normal_fade = 0.0;
	real_t upper_fade = 0.3;
	real_t lower_fade = 0.3;
	bool distance_fade_enabled = false;
	real_t distance_fade_begin = 40.0;
	real_t distance_fade_length = 10.0;

protected:
	void _notification(int p_what);
	VOLTAIRE_NOTIFICATION(Decal, Node3D)
	virtual void fti_update_servers_xform() override;

public:
	virtual bool has_render_instance() const override { return true; }
	RID get_instance() const { return render_instance.get_instance(); }
	void set_base(const RID& p_base) { render_instance.set_base(p_base); }
	RID get_base() const { return render_instance.get_base(); }

	virtual PackedStringArray get_configuration_warnings() const override;

	Vector3 get_size() const;

	void set_texture(DecalTexture p_type, const Ref<Texture2D>& p_texture);
	Ref<Texture2D> get_texture(DecalTexture p_type) const;

	void set_emission_energy(real_t p_energy);
	real_t get_emission_energy() const;

	void set_albedo_mix(real_t p_mix);
	real_t get_albedo_mix() const;

	void set_modulate(Color p_modulate);
	Color get_modulate() const;

	void set_upper_fade(real_t p_energy);
	real_t get_upper_fade() const;

	void set_lower_fade(real_t p_fade);
	real_t get_lower_fade() const;

	void set_normal_fade(real_t p_fade);
	real_t get_normal_fade() const;

	void set_enable_distance_fade(bool p_enable);
	bool is_distance_fade_enabled() const;

	void set_distance_fade_begin(real_t p_distance);
	real_t get_distance_fade_begin() const;

	void set_distance_fade_length(real_t p_length);
	real_t get_distance_fade_length() const;

	uint32_t get_cull_mask() const;

	AABB get_aabb() const;

	Decal();
	~Decal();
};

class Label3D : public Node3D
{
public:
	RenderInstance3D render_instance;

	enum DrawFlags
	{
		FLAG_SHADED,
		FLAG_DOUBLE_SIDED,
		FLAG_DISABLE_DEPTH_TEST,
		FLAG_FIXED_SIZE,
		FLAG_MAX
	};

	enum AlphaCutMode
	{
		ALPHA_CUT_DISABLED,
		ALPHA_CUT_DISCARD,
		ALPHA_CUT_OPAQUE_PREPASS,
		ALPHA_CUT_HASH,
		ALPHA_CUT_MAX
	};

private:
	real_t pixel_size = 0.005;
	bool flags[FLAG_MAX] = {};
	AlphaCutMode alpha_cut = ALPHA_CUT_DISABLED;
	float alpha_scissor_threshold = 0.5;
	float alpha_hash_scale = 1.0;
	StandardMaterial3D::AlphaAntiAliasing alpha_antialiasing_mode =
		StandardMaterial3D::ALPHA_ANTIALIASING_OFF;
	float alpha_antialiasing_edge = 0.0f;

	AABB aabb;

	mutable Ref<TriangleMesh> triangle_mesh;
	RID mesh;

	HorizontalAlignment horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER;
	VerticalAlignment vertical_alignment = VERTICAL_ALIGNMENT_CENTER;
	String text;
	String xl_text;
	bool uppercase = false;

	TextServer::AutowrapMode autowrap_mode = TextServer::AUTOWRAP_OFF;
	uint32_t autowrap_flags_trim =
		TextServer::BREAK_TRIM_START_EDGE_SPACES | TextServer::BREAK_TRIM_END_EDGE_SPACES;
	uint32_t jst_flags = TextServer::JUSTIFICATION_WORD_BOUND | TextServer::JUSTIFICATION_KASHIDA |
						 TextServer::JUSTIFICATION_SKIP_LAST_LINE |
						 TextServer::JUSTIFICATION_DO_NOT_SKIP_SINGLE_LINE;
	float width = 500.0;

	int font_size = 32;
	Ref<Font> font_override;
	mutable Ref<Font> theme_font;
	Color modulate = Color(1, 1, 1, 1);
	Point2 lbl_offset;
	int outline_render_priority = -1;
	int render_priority = 0;

	int outline_size = 12;
	Color outline_modulate = Color(0, 0, 0, 1);

	float line_spacing = 0.f;

	String language;
	TextServer::Direction text_direction = TextServer::DIRECTION_AUTO;
	TextServer::StructuredTextParser st_parser = TextServer::STRUCTURED_TEXT_DEFAULT;

	RID text_rid;
	Vector<RID> lines_rid;

	StandardMaterial3D::BillboardMode billboard_mode = StandardMaterial3D::BILLBOARD_DISABLED;
	StandardMaterial3D::TextureFilter texture_filter =
		StandardMaterial3D::TEXTURE_FILTER_LINEAR_WITH_MIPMAPS;

	bool pending_update = false;

	bool dirty_lines = true;
	bool dirty_font = true;
	bool dirty_text = true;

	void _generate_glyph_surfaces(const Glyph& p_glyph, Vector2& r_offset, const Color& p_modulate,
		int p_priority = 0, int p_outline_size = 0);

protected:
	void _notification(int p_what);
	VOLTAIRE_NOTIFICATION(Label3D, Node3D)
	virtual void fti_update_servers_xform() override;
	void _font_changed();
	void _queue_update();

	void _shape();

public:
	virtual bool has_render_instance() const override { return true; }
	RID get_instance() const { return render_instance.get_instance(); }
	void set_base(const RID& p_base) { render_instance.set_base(p_base); }
	RID get_base() const { return render_instance.get_base(); }
	void set_horizontal_alignment(HorizontalAlignment p_alignment);
	HorizontalAlignment get_horizontal_alignment() const;

	void set_vertical_alignment(VerticalAlignment p_alignment);
	VerticalAlignment get_vertical_alignment() const;

	void set_render_priority(int p_priority);
	int get_render_priority() const;

	void set_outline_render_priority(int p_priority);
	int get_outline_render_priority() const;

	void set_text(const String& p_string);
	String get_text() const;

	void set_text_direction(TextServer::Direction p_text_direction);
	TextServer::Direction get_text_direction() const;

	void set_language(const String& p_language);
	String get_language() const;

	void set_structured_text_bidi_override(TextServer::StructuredTextParser p_parser);
	TextServer::StructuredTextParser get_structured_text_bidi_override() const;

	void set_uppercase(bool p_uppercase);
	bool is_uppercase() const;

	void set_font(const Ref<Font>& p_font);
	Ref<Font> get_font() const;
	Ref<Font> _get_font_or_default() const;

	void set_font_size(int p_size);
	int get_font_size() const;

	void set_outline_size(int p_size);
	int get_outline_size() const;

	void set_line_spacing(float p_size);
	float get_line_spacing() const;

	void set_modulate(const Color& p_color);
	Color get_modulate() const;

	void set_outline_modulate(const Color& p_color);
	Color get_outline_modulate() const;

	void set_autowrap_mode(TextServer::AutowrapMode p_mode);
	TextServer::AutowrapMode get_autowrap_mode() const;

	void set_autowrap_trim_flags(uint32_t p_flags);
	uint32_t get_autowrap_trim_flags() const;

	void set_justification_flags(uint32_t p_flags);
	uint32_t get_justification_flags() const;

	void set_width(float p_width);
	float get_width() const;

	void set_pixel_size(real_t p_amount);
	real_t get_pixel_size() const;

	void set_offset(const Point2& p_offset);
	Point2 get_offset() const;

	void set_draw_flag(DrawFlags p_flag, bool p_enable);
	bool get_draw_flag(DrawFlags p_flag) const;

	void set_alpha_cut_mode(AlphaCutMode p_mode);
	AlphaCutMode get_alpha_cut_mode() const;

	void set_alpha_scissor_threshold(float p_threshold);
	float get_alpha_scissor_threshold() const;

	void set_alpha_hash_scale(float p_hash_scale);
	float get_alpha_hash_scale() const;

	void set_alpha_antialiasing(StandardMaterial3D::AlphaAntiAliasing p_alpha_aa);
	StandardMaterial3D::AlphaAntiAliasing get_alpha_antialiasing() const;

	void set_alpha_antialiasing_edge(float p_edge);
	float get_alpha_antialiasing_edge() const;

	void set_billboard_mode(StandardMaterial3D::BillboardMode p_mode);
	StandardMaterial3D::BillboardMode get_billboard_mode() const;

	void set_texture_filter(StandardMaterial3D::TextureFilter p_filter);
	StandardMaterial3D::TextureFilter get_texture_filter() const;

	AABB get_aabb() const;
	Ref<TriangleMesh> generate_triangle_mesh() const;

	Label3D();
	~Label3D();
};



class OccluderInstance3D : public Node3D
{
public:
	RenderInstance3D render_instance;

private:
	Ref<Occluder3D> occluder;
	uint32_t bake_mask = 0xFFFFFFFF;
	float bake_simplification_dist = 0.1f;

	void _bake_node(Node* p_node, PackedVector3Array& r_vertices, PackedInt32Array& r_indices);

	bool _is_editable_3d_polygon() const;
	Ref<Resource> _get_editable_3d_polygon_resource() const;

protected:
	void _notification(int p_what);
	VOLTAIRE_NOTIFICATION(OccluderInstance3D, Node3D)
	virtual void fti_update_servers_xform() override;

public:
	virtual bool has_render_instance() const override { return true; }
	RID get_instance() const { return render_instance.get_instance(); }
	void set_base(const RID& p_base) { render_instance.set_base(p_base); }
	RID get_base() const { return render_instance.get_base(); }

	virtual PackedStringArray get_configuration_warnings() const override;

	enum BakeError
	{
		BAKE_ERROR_OK,
		BAKE_ERROR_NO_SAVE_PATH,
		BAKE_ERROR_NO_MESHES,
		BAKE_ERROR_CANT_SAVE,
	};

	void set_occluder(const Ref<Occluder3D>& p_occluder);
	Ref<Occluder3D> get_occluder() const;

	AABB get_aabb() const;

	uint32_t get_bake_mask() const;

	void set_bake_simplification_distance(float p_dist);
	float get_bake_simplification_distance() const;

	bool get_bake_mask_value(int p_layer_number) const;

	BakeError bake_scene(Node* p_from_node, String p_occluder_path = "");
	static void bake_single_node(const Node3D* p_node, float p_simplification_distance,
		PackedVector3Array& r_vertices, PackedInt32Array& r_indices);

	OccluderInstance3D();
	~OccluderInstance3D();
};


class Sprite3D : public Node3D
{
public:
	enum DrawFlags
	{
		FLAG_TRANSPARENT,
		FLAG_SHADED,
		FLAG_DOUBLE_SIDED,
		FLAG_DISABLE_DEPTH_TEST,
		FLAG_FIXED_SIZE,
		FLAG_MAX
	};

	enum AlphaCutMode
	{
		ALPHA_CUT_DISABLED,
		ALPHA_CUT_DISCARD,
		ALPHA_CUT_OPAQUE_PREPASS,
		ALPHA_CUT_HASH,
		ALPHA_CUT_MAX
	};

	RenderInstance3D render_instance;

private:
	mutable Ref<TriangleMesh> triangle_mesh;

	bool color_dirty = true;
	Color color_accum;

	Sprite3D* parent_sprite = nullptr;
	List<Sprite3D*> children;
	List<Sprite3D*>::Element* pI = nullptr;

	bool centered = true;
	Point2 offset;

	bool hflip = false;
	bool vflip = false;

	Color modulate = Color(1, 1, 1, 1);
	int render_priority = 0;

	Vector3::Axis axis = Vector3::AXIS_Z;
	real_t pixel_size = 0.01;
	AABB aabb;

	RID mesh;
	RID material;

	RID last_shader;
	RID last_texture;

	bool flags[FLAG_MAX] = {};
	AlphaCutMode alpha_cut = ALPHA_CUT_DISABLED;
	float alpha_scissor_threshold = 0.5;
	float alpha_hash_scale = 1.0;
	StandardMaterial3D::AlphaAntiAliasing alpha_antialiasing_mode =
		StandardMaterial3D::ALPHA_ANTIALIASING_OFF;
	float alpha_antialiasing_edge = 0.0f;
	StandardMaterial3D::BillboardMode billboard_mode = StandardMaterial3D::BILLBOARD_DISABLED;
	StandardMaterial3D::TextureFilter texture_filter =
		StandardMaterial3D::TEXTURE_FILTER_LINEAR_WITH_MIPMAPS;
	bool redraw_needed = false;
	bool pending_update = false;

	uint32_t mesh_surface_offsets[RSE::ARRAY_MAX];
	PackedByteArray vertex_buffer;
	PackedByteArray attribute_buffer;
	uint32_t vertex_stride = 0;
	uint32_t normal_tangent_stride = 0;
	uint32_t attrib_stride = 0;
	uint32_t skin_stride = 0;
	uint32_t mesh_surface_format = 0;

	// Single-texture sprite state
	Ref<Texture2D> texture;
	bool region = false;
	Rect2 region_rect;
	int frame = 0;
	int vframes = 1;
	int hframes = 1;

	// Optional SpriteFrames animation state (used when frames.is_valid())
	Ref<SpriteFrames> frames;
	String autoplay;
	bool playing = false;
	String animation = SceneString(default_);
	float speed_scale = 1.0;
	float custom_speed_scale = 1.0;
	real_t frame_speed_scale = 1.0;
	real_t frame_progress = 0.0;

	void _im_update();
	void _propagate_color_changed();
	Color _get_color_accum();
	void _draw();
	void draw_texture_rect(Ref<Texture2D> p_texture, Rect2 p_dst_rect, Rect2 p_src_rect);
	void _queue_redraw();

	double _get_frame_duration();
	void _calc_frame_speed_scale();
	void _stop_internal(bool p_reset);

protected:
	void _notification(int p_what);
	VOLTAIRE_NOTIFICATION(Sprite3D, Node3D)
	virtual void fti_update_servers_xform() override;

public:
	virtual bool has_render_instance() const override { return true; }
	RID get_instance() const { return render_instance.get_instance(); }
	void set_base(const RID& p_base) { render_instance.set_base(p_base); }
	RID get_base() const { return render_instance.get_base(); }

	void set_centered(bool p_center);
	bool is_centered() const;

	void set_offset(const Point2& p_offset);
	Point2 get_offset() const;

	void set_flip_h(bool p_flip);
	bool is_flipped_h() const;

	void set_flip_v(bool p_flip);
	bool is_flipped_v() const;

	void set_render_priority(int p_priority);
	int get_render_priority() const;

	void set_modulate(const Color& p_color);
	Color get_modulate() const;

	void set_pixel_size(real_t p_amount);
	real_t get_pixel_size() const;

	void set_axis(Vector3::Axis p_axis);
	Vector3::Axis get_axis() const;

	void set_draw_flag(DrawFlags p_flag, bool p_enable);
	bool get_draw_flag(DrawFlags p_flag) const;

	void set_alpha_cut_mode(AlphaCutMode p_mode);
	AlphaCutMode get_alpha_cut_mode() const;

	void set_alpha_scissor_threshold(float p_threshold);
	float get_alpha_scissor_threshold() const;

	void set_alpha_hash_scale(float p_hash_scale);
	float get_alpha_hash_scale() const;

	void set_alpha_antialiasing(StandardMaterial3D::AlphaAntiAliasing p_alpha_aa);
	StandardMaterial3D::AlphaAntiAliasing get_alpha_antialiasing() const;

	void set_alpha_antialiasing_edge(float p_edge);
	float get_alpha_antialiasing_edge() const;

	void set_billboard_mode(StandardMaterial3D::BillboardMode p_mode);
	StandardMaterial3D::BillboardMode get_billboard_mode() const;

	void set_texture_filter(StandardMaterial3D::TextureFilter p_filter);
	StandardMaterial3D::TextureFilter get_texture_filter() const;

	// Static/sheet texture API
	void set_texture(const Ref<Texture2D>& p_texture);
	Ref<Texture2D> get_texture() const;

	void set_region_enabled(bool p_region);
	bool is_region_enabled() const;

	void set_region_rect(const Rect2& p_region_rect);
	Rect2 get_region_rect() const;

	void set_frame(int p_frame);
	int get_frame() const;

	void set_frame_coords(const Vector2i& p_coord);
	Vector2i get_frame_coords() const;

	void set_vframes(int p_amount);
	int get_vframes() const;

	void set_hframes(int p_amount);
	int get_hframes() const;

	// SpriteFrames animation API
	void set_sprite_frames(const Ref<SpriteFrames>& p_frames);
	Ref<SpriteFrames> get_sprite_frames() const;

	void play(const String& p_name = String(), float p_custom_scale = 1.0f, bool p_from_end = false);
	void play_backwards(const String& p_name = String());
	void pause();
	void stop();

	bool is_playing() const;

	void set_animation(const String& p_name);
	String get_animation() const;

	void set_autoplay(const String& p_name);
	String get_autoplay() const;

	void set_frame_progress(real_t p_progress);
	real_t get_frame_progress() const;

	void set_speed_scale(float p_speed_scale);
	float get_speed_scale() const;
	float get_playing_speed() const;

	Rect2 get_item_rect() const;
	AABB get_aabb() const;
	Ref<TriangleMesh> generate_triangle_mesh() const;

	virtual PackedStringArray get_configuration_warnings() const override;

#ifdef TOOLS_ENABLED
	void get_argument_options(
		const String& p_function, int p_idx, List<String>* r_options) const;
#endif

	Sprite3D();
	~Sprite3D();
};

class Light3D : public Node3D
{
public:
	enum Param
	{
		PARAM_ENERGY = RSE::LIGHT_PARAM_ENERGY,
		PARAM_INDIRECT_ENERGY = RSE::LIGHT_PARAM_INDIRECT_ENERGY,
		PARAM_VOLUMETRIC_FOG_ENERGY = RSE::LIGHT_PARAM_VOLUMETRIC_FOG_ENERGY,
		PARAM_SPECULAR = RSE::LIGHT_PARAM_SPECULAR,
		PARAM_RANGE = RSE::LIGHT_PARAM_RANGE,
		PARAM_SIZE = RSE::LIGHT_PARAM_SIZE,
		PARAM_ATTENUATION = RSE::LIGHT_PARAM_ATTENUATION,
		PARAM_SPOT_ANGLE = RSE::LIGHT_PARAM_SPOT_ANGLE,
		PARAM_SPOT_ATTENUATION = RSE::LIGHT_PARAM_SPOT_ATTENUATION,
		PARAM_SHADOW_MAX_DISTANCE = RSE::LIGHT_PARAM_SHADOW_MAX_DISTANCE,
		PARAM_SHADOW_SPLIT_1_OFFSET = RSE::LIGHT_PARAM_SHADOW_SPLIT_1_OFFSET,
		PARAM_SHADOW_SPLIT_2_OFFSET = RSE::LIGHT_PARAM_SHADOW_SPLIT_2_OFFSET,
		PARAM_SHADOW_SPLIT_3_OFFSET = RSE::LIGHT_PARAM_SHADOW_SPLIT_3_OFFSET,
		PARAM_SHADOW_FADE_START = RSE::LIGHT_PARAM_SHADOW_FADE_START,
		PARAM_SHADOW_NORMAL_BIAS = RSE::LIGHT_PARAM_SHADOW_NORMAL_BIAS,
		PARAM_SHADOW_BIAS = RSE::LIGHT_PARAM_SHADOW_BIAS,
		PARAM_SHADOW_PANCAKE_SIZE = RSE::LIGHT_PARAM_SHADOW_PANCAKE_SIZE,
		PARAM_SHADOW_OPACITY = RSE::LIGHT_PARAM_SHADOW_OPACITY,
		PARAM_SHADOW_BLUR = RSE::LIGHT_PARAM_SHADOW_BLUR,
		PARAM_TRANSMITTANCE_BIAS = RSE::LIGHT_PARAM_TRANSMITTANCE_BIAS,
		PARAM_INTENSITY = RSE::LIGHT_PARAM_INTENSITY,
		PARAM_MAX = RSE::LIGHT_PARAM_MAX
	};

	enum BakeMode
	{
		BAKE_DISABLED,
		BAKE_STATIC,
		BAKE_DYNAMIC,
	};

	enum DirectionalShadowMode
	{
		DIRECTIONAL_SHADOW_ORTHOGONAL,
		DIRECTIONAL_SHADOW_PARALLEL_2_SPLITS,
		DIRECTIONAL_SHADOW_PARALLEL_4_SPLITS,
	};

	enum SkyMode
	{
		SKY_MODE_LIGHT_AND_SKY,
		SKY_MODE_LIGHT_ONLY,
		SKY_MODE_SKY_ONLY,
	};

	enum OmniShadowMode
	{
		OMNI_SHADOW_DUAL_PARABOLOID,
		OMNI_SHADOW_CUBE,
	};

	RenderInstance3D render_instance;

private:
	RSE::LightType type = RSE::LIGHT_DIRECTIONAL;
	RID light;

	Color color = Color(1, 1, 1);
	real_t param[PARAM_MAX] = {};
	bool shadow = false;
	bool negative = false;
	bool reverse_cull = false;
	uint32_t cull_mask = 0xFFFFFFFF;
	uint32_t shadow_caster_mask = 0xFFFFFFFF;
	bool distance_fade_enabled = false;
	real_t distance_fade_begin = 40.0;
	real_t distance_fade_shadow = 50.0;
	real_t distance_fade_length = 10.0;
	bool editor_only = false;
	BakeMode bake_mode = BAKE_DYNAMIC;
	Ref<Texture2D> projector;
	Color correlated_color = Color(1.0, 1.0, 1.0);
	float temperature = 6500.0;

	// Directional-specific state
	bool blend_splits = false;
	DirectionalShadowMode directional_shadow_mode = DIRECTIONAL_SHADOW_PARALLEL_4_SPLITS;
	SkyMode sky_mode = SKY_MODE_LIGHT_AND_SKY;

	// Omni-specific state
	OmniShadowMode omni_shadow_mode = OMNI_SHADOW_CUBE;

	// Area-specific state
	Vector2 area_size = Vector2(1.0, 1.0);
	Ref<Texture2D> area_texture;
	bool area_normalize_energy = true;

	void _create_light_rid();
	void _free_light_rid();
	void _update_visibility();

	virtual void owner_changed_notify() override;

protected:
	void _notification(int p_what);
	VOLTAIRE_NOTIFICATION(Light3D, Node3D)
	virtual void fti_update_servers_xform() override;

public:
	virtual bool has_render_instance() const override { return true; }
	RID get_instance() const { return render_instance.get_instance(); }
	void set_base(const RID& p_base) { render_instance.set_base(p_base); }
	RID get_base() const { return render_instance.get_base(); }

	void set_light_type(RSE::LightType p_type);
	RSE::LightType get_light_type() const { return type; }

	void set_editor_only(bool p_editor_only);
	bool is_editor_only() const;

	void set_param(Param p_param, real_t p_value);
	real_t get_param(Param p_param) const;

	void set_shadow(bool p_enable);
	bool has_shadow() const;

	void set_negative(bool p_enable);
	bool is_negative() const;

	void set_enable_distance_fade(bool p_enable);
	bool is_distance_fade_enabled() const;

	void set_distance_fade_begin(real_t p_distance);
	real_t get_distance_fade_begin() const;

	void set_distance_fade_shadow(real_t p_distance);
	real_t get_distance_fade_shadow() const;

	void set_distance_fade_length(real_t p_length);
	real_t get_distance_fade_length() const;

	void set_cull_mask(uint32_t p_cull_mask);
	uint32_t get_cull_mask() const;

	void set_color(const Color& p_color);
	Color get_color() const;

	void set_shadow_reverse_cull_face(bool p_enable);
	bool get_shadow_reverse_cull_face() const;

	void set_shadow_caster_mask(uint32_t p_caster_mask);
	uint32_t get_shadow_caster_mask() const;

	void set_bake_mode(BakeMode p_mode);
	BakeMode get_bake_mode() const;

	void set_projector(const Ref<Texture2D>& p_texture);
	Ref<Texture2D> get_projector() const;

	float get_temperature() const;
	Color get_correlated_color() const;

	// Directional light parameters
	void set_directional_shadow_mode(DirectionalShadowMode p_mode);
	DirectionalShadowMode get_directional_shadow_mode() const { return directional_shadow_mode; }

	void set_blend_splits(bool p_enable);
	bool is_blend_splits_enabled() const { return blend_splits; }

	void set_sky_mode(SkyMode p_mode);
	SkyMode get_sky_mode() const { return sky_mode; }

	// Omni light parameters
	void set_omni_shadow_mode(OmniShadowMode p_mode);
	OmniShadowMode get_omni_shadow_mode() const { return omni_shadow_mode; }

	// Area light parameters
	void set_area_size(const Vector2& p_size);
	Vector2 get_area_size() const { return area_size; }

	void set_area_texture(const Ref<Texture2D>& p_texture);
	Ref<Texture2D> get_area_texture() const { return area_texture; }

	void set_area_normalize_energy(bool p_enable);
	bool is_area_normalizing_energy() const { return area_normalize_energy; }

	AABB get_aabb() const;
	virtual PackedStringArray get_configuration_warnings() const override;

	Light3D(RSE::LightType p_type = RSE::LIGHT_DIRECTIONAL);
	~Light3D();
};

inline Light3D* node_as_light_3d(Node* p_node) { return (p_node && (p_node->node_type_flags & Node::NODE_FLAG_LIGHT_3D)) ? static_cast<Light3D*>(p_node) : nullptr; }
inline const Light3D* node_as_light_3d(const Node* p_node) { return (p_node && (p_node->node_type_flags & Node::NODE_FLAG_LIGHT_3D)) ? static_cast<const Light3D*>(p_node) : nullptr; }
class MultiMeshInstance3D : public Node3D
{
public:
	RenderInstance3D render_instance;

private:
	Ref<MultiMesh> multimesh;

	void _refresh_interpolated();

protected:
	virtual void _physics_interpolated_changed() override;
	virtual void fti_update_servers_xform() override;
	void _notification(int p_what);
	VOLTAIRE_NOTIFICATION(MultiMeshInstance3D, Node3D)

public:
	virtual bool has_render_instance() const override { return true; }
	RID get_instance() const { return render_instance.get_instance(); }
	void set_base(const RID& p_base) { render_instance.set_base(p_base); }
	RID get_base() const { return render_instance.get_base(); }

	void set_multimesh(const Ref<MultiMesh>& p_multimesh);
	Ref<MultiMesh> get_multimesh() const;

	AABB get_aabb() const;

private:
#ifndef NAVIGATION_3D_DISABLED
	static RID _navmesh_source_geometry_parser;
#endif // NAVIGATION_3D_DISABLED

public:
#ifndef NAVIGATION_3D_DISABLED
	static void navmesh_parse_init();
	static void navmesh_parse_source_geometry(const Ref<NavigationMesh>& p_navigation_mesh,
		Ref<NavigationMeshSourceGeometryData3D> p_source_geometry_data, Node* p_node);
#endif // NAVIGATION_3D_DISABLED

	MultiMeshInstance3D() = default;
	~MultiMeshInstance3D() = default;
};
namespace InterpolatedPropertyFuncs {
float lerp(float p_a, float p_b, float p_fraction);
double lerp(double p_a, double p_b, float p_fraction);
Vector2 lerp(const Vector2 &p_a, const Vector2 &p_b, float p_fraction);
} //namespace InterpolatedPropertyFuncs

// This class is intended to reduce the boiler plate involved to
// support custom properties to be physics interpolated.

template <class T>
class InterpolatedProperty {
	// Only needs interpolating / updating the servers when
	// curr and prev are different.
	bool _needs_interpolating = false;

	// Each time we hit a physics tick, curr = prev,
	// BUT the server may be out of date, and needs an update
	// on the next frame, OR taking the node off the property update list.
	bool _server_stale = false;

	T _interpolated;
	T curr;
	T prev;

public:
	// FTI depends on the constant flow between current values
	// (on the current tick) and stored previous values (on the previous tick).
	// These should be updated both on each tick, and also on resets.
	void pump() {
		prev = curr;
		_needs_interpolating = false;
		_server_stale = true;
	}
	void reset() { pump(); }

	void set_interpolated_value(const T &p_val) {
		_interpolated = p_val;
	}
	const T &interpolated() const { return _interpolated; }

	// Returns true if an update to the server is needed.
	bool interpolate(float p_interpolation_fraction) {
		if (_needs_interpolating) {
			_interpolated = InterpolatedPropertyFuncs::lerp(prev, curr, p_interpolation_fraction);
			return true;
		}
		if (_server_stale) {
			_interpolated = curr;
			_server_stale = false;
			return true;
		}
		return false;
	}

	operator T() const {
		return curr;
	}

	bool operator==(const T &p_o) const {
		return p_o == curr;
	}

	bool operator!=(const T &p_o) const {
		return p_o != curr;
	}

	InterpolatedProperty &operator=(T p_val) {
		curr = p_val;
		_interpolated = p_val;
		_needs_interpolating = true;
		return *this;
	}
	InterpolatedProperty(T p_val) {
		curr = p_val;
		_interpolated = p_val;
		pump();
	}
	InterpolatedProperty() {
		// Ensure either the constructor is run,
		// or the memory is zeroed if using a fundamental type.
		_interpolated = T{};
		curr = T{};
		prev = T{};
	}
};


class VelocityTracker3D
{
	VOLTAIRE_REFCOUNT_BODY(VelocityTracker3D)
private:
	using PositionHistory = Pair<uint64_t, Vector3>;

	bool physics_step = false;
	Vector<PositionHistory> position_history;
	int position_history_len = 0;

public:
	void reset(const Vector3& p_new_pos);
	void set_track_physics_step(bool p_track_physics_step);
	bool is_tracking_physics_step() const;
	void update_position(const Vector3& p_position);
	Vector3 get_tracked_linear_velocity() const;

	VelocityTracker3D();
};

class Camera3D : public Node3D
{
public:
	enum ProjectionType
	{
		PROJECTION_PERSPECTIVE,
		PROJECTION_ORTHOGONAL,
		PROJECTION_FRUSTUM
	};

	enum KeepAspect
	{
		KEEP_WIDTH,
		KEEP_HEIGHT
	};

	enum DopplerTracking
	{
		DOPPLER_TRACKING_DISABLED,
		DOPPLER_TRACKING_IDLE_STEP,
		DOPPLER_TRACKING_PHYSICS_STEP
	};

private:
	bool force_change = false;
	bool current = false;
	Viewport* viewport = nullptr;

	ProjectionType mode = PROJECTION_PERSPECTIVE;

	InterpolatedProperty<real_t> fov = 75.0;
	InterpolatedProperty<real_t> size = 1.0;
	InterpolatedProperty<Vector2> frustum_offset;
	// _ prefix to avoid conflict with Windows defines.
	InterpolatedProperty<real_t> _near = 0.05;
	InterpolatedProperty<real_t> _far = 4000.0;
	real_t v_offset = 0.0;
	real_t h_offset = 0.0;
	KeepAspect keep_aspect = KEEP_HEIGHT;

	RID camera;
	RID scenario_id;

	uint32_t layers = 0xfffff;

	Ref<Environment> environment;
	Ref<CameraAttributes> attributes;
	Ref<Compositor> compositor;
	void _attributes_changed();

	friend class Viewport;
	void _update_audio_listener_state();

	DopplerTracking doppler_tracking = DOPPLER_TRACKING_DISABLED;
	Ref<VelocityTracker3D> velocity_tracker;

#ifndef PHYSICS_3D_DISABLED
	RID pyramid_shape;
	Vector<Vector3> pyramid_shape_points;
#endif // PHYSICS_3D_DISABLED

	bool _desired_process_internal = false;
	bool _desired_physics_process_internal = false;

	bool xr_enabled = false;
	String tracker_name = "head";
	String pose_name = "default";
	Ref<XRTracker> tracker;

	void _bind_tracker();
	void _unbind_tracker();
	void _changed_tracker(const String& p_tracker_name, int p_tracker_type);
	void _removed_tracker(const String& p_tracker_name, int p_tracker_type);
	void _pose_changed(const Ref<XRPose>& p_pose);

	void _update_process_mode();

protected:
	void set_desired_process_modes(bool p_process_internal, bool p_physics_process_internal);

	virtual void _physics_interpolated_changed() override;
	Transform3D _get_adjusted_camera_transform(const Transform3D& p_xform) const;

	void _update_camera();
	void _request_camera_update();

	virtual void fti_pump_property() override;
	virtual void fti_update_servers_property() override;
	virtual void fti_update_servers_xform() override;

	void _notification(int p_what);
	VOLTAIRE_NOTIFICATION(Camera3D, Node3D)

	Projection _get_camera_projection(real_t p_near) const;

public:
	enum
	{
		NOTIFICATION_BECAME_CURRENT = 50,
		NOTIFICATION_LOST_CURRENT = 51
	};

	void set_xr_enabled(bool p_enabled);
	bool is_xr_enabled() const { return xr_enabled; }

	PackedStringArray get_configuration_warnings() const override;

	void set_projection(Camera3D::ProjectionType p_mode);
	void set_perspective(real_t p_fovy_degrees, real_t p_z_near, real_t p_z_far);
	void set_orthogonal(real_t p_size, real_t p_z_near, real_t p_z_far);
	void set_frustum(real_t p_size, Vector2 p_offset, real_t p_z_near, real_t p_z_far);
	void set_fov(real_t p_fov);
	void set_size(real_t p_size);
	void set_far(real_t p_far);
	void set_near(real_t p_near);
	void set_frustum_offset(Vector2 p_offset);
	void set_cull_mask(uint32_t p_layers);
	void set_cull_mask_value(int p_layer_number, bool p_enable);
	void set_environment(const Ref<Environment>& p_env);
	void set_compositor(const Ref<Compositor>& p_compositor);
	void _sync_camera_projection();

	void make_current();
	void clear_current(bool p_enable_next = true);
	void set_current(bool p_enabled);
	bool is_current() const;

	RID get_camera() const;

	real_t get_fov() const;
	real_t get_size() const;
	real_t get_far() const;
	real_t get_near() const;
	Vector2 get_frustum_offset() const;

	ProjectionType get_projection() const;

	Transform3D get_camera_transform() const;
	Projection get_camera_projection() const;

	Vector3 project_ray_normal(const Point2& p_pos) const;
	Vector3 project_ray_origin(const Point2& p_pos) const;
	Vector3 project_local_ray_normal(const Point2& p_pos) const;
	Point2 unproject_position(const Vector3& p_pos) const;
	bool is_position_behind(const Vector3& p_pos) const;
	Vector3 project_position(const Point2& p_point, real_t p_z_depth) const;

	Vector<Vector3> get_near_plane_points() const;

	uint32_t get_cull_mask() const;

	bool get_cull_mask_value(int p_layer_number) const;

	Vector<Plane> get_frustum() const;
	bool is_position_in_frustum(const Vector3& p_position) const;

	Ref<Environment> get_environment() const;

	void set_attributes(const Ref<CameraAttributes>& p_effects);
	Ref<CameraAttributes> get_attributes() const;

	Ref<Compositor> get_compositor() const;

	void set_keep_aspect_mode(KeepAspect p_aspect);
	KeepAspect get_keep_aspect_mode() const;

	void set_v_offset(real_t p_offset);
	real_t get_v_offset() const;

	void set_h_offset(real_t p_offset);
	real_t get_h_offset() const;

	DopplerTracking get_doppler_tracking() const;

	Vector3 get_doppler_tracked_velocity() const;

#ifndef PHYSICS_3D_DISABLED
	RID get_pyramid_shape_rid();
#endif // PHYSICS_3D_DISABLED

	Camera3D(bool p_xr = false);
	~Camera3D();
};

inline Camera3D* node_as_camera_3d(Node* p_node) { return (p_node && (p_node->node_type_flags & Node::NODE_FLAG_CAMERA_3D)) ? static_cast<Camera3D*>(p_node) : nullptr; }
inline const Camera3D* node_as_camera_3d(const Node* p_node) { return (p_node && (p_node->node_type_flags & Node::NODE_FLAG_CAMERA_3D)) ? static_cast<const Camera3D*>(p_node) : nullptr; }

class AudioListener3D : public Node3D
{
public:
	enum DopplerTracking
	{
		DOPPLER_TRACKING_DISABLED,
		DOPPLER_TRACKING_IDLE_STEP,
		DOPPLER_TRACKING_PHYSICS_STEP,
	};

	void make_current();
	void clear_current();
	bool is_current() const;

	virtual Transform3D get_listener_transform() const;

	void set_doppler_tracking(DopplerTracking p_tracking);
	DopplerTracking get_doppler_tracking() const;

	Vector3 get_doppler_tracked_velocity() const;

	AudioListener3D();
	~AudioListener3D();

private:
	bool force_change = false;
	bool current = false;

	RID scenario_id;

	friend class Viewport;
	void _update_audio_listener_state();

	DopplerTracking doppler_tracking = DOPPLER_TRACKING_DISABLED;
	Ref<VelocityTracker3D> velocity_tracker;

protected:
	void _update_listener();
	virtual void _request_listener_update();

	void _notification(int p_what);
	VOLTAIRE_NOTIFICATION(AudioListener3D, Node3D)

};


#ifndef PHYSICS_3D_DISABLED
class Area3D;
#endif // PHYSICS_3D_DISABLED
class VelocityTracker3D;

class AudioStreamPlayer3D : public Node3D
{
public:
	enum AttenuationModel
	{
		ATTENUATION_INVERSE_DISTANCE,
		ATTENUATION_INVERSE_SQUARE_DISTANCE,
		ATTENUATION_LOGARITHMIC,
		ATTENUATION_DISABLED,
	};

	enum DopplerTracking
	{
		DOPPLER_TRACKING_DISABLED,
		DOPPLER_TRACKING_IDLE_STEP,
		DOPPLER_TRACKING_PHYSICS_STEP
	};

private:
	enum
	{
		MAX_OUTPUTS = 8,
		MAX_INTERSECT_AREAS = 32

	};

	static constexpr int64_t VOLUME_VECTOR_SIZE = AudioServer::MAX_CHANNELS_PER_BUS;

	AudioStreamPlayerInternal* internal = nullptr;

	SafeNumeric<float> setplay{-1.0};
	Ref<AudioStreamPlayback> setplayback;

	AttenuationModel attenuation_model = ATTENUATION_INVERSE_DISTANCE;
	float unit_size = 10.0;
	float max_db = 3.0;
	// Internally used to take doppler tracking into account.
	float actual_pitch_scale = 1.0;

	uint64_t last_mix_count = -1;
	bool force_update_panning = false;

	static void _calc_output_vol(const Vector3& source_dir, real_t tightness,
		FixedVector<AudioFrame, VOLUME_VECTOR_SIZE>& output);
	static AudioFrame _calc_output_vol_stereo(const Vector3& source_dir, real_t panning_strength);

#ifndef PHYSICS_3D_DISABLED
	void _calc_reverb_vol(Area3D* area, Vector3 listener_area_pos,
		const FixedVector<AudioFrame, VOLUME_VECTOR_SIZE>& direct_path_vol,
		FixedVector<AudioFrame, VOLUME_VECTOR_SIZE>& reverb_vol);
#endif // PHYSICS_3D_DISABLED

	static void _listener_changed_cb(void* self)
	{
		reinterpret_cast<AudioStreamPlayer3D*>(self)->force_update_panning = true;
	}

	void _set_playing(bool p_enable);
	bool _is_active() const;
	String _get_actual_bus();
#ifndef PHYSICS_3D_DISABLED
	Area3D* _get_overriding_area();
#endif // PHYSICS_3D_DISABLED
	Vector<AudioFrame> _update_panning();

	uint32_t area_mask = 0;

	AudioServer::PlaybackType playback_type = AudioServer::PlaybackType::PLAYBACK_TYPE_DEFAULT;

	bool emission_angle_enabled = false;
	float emission_angle = 45.0;
	float emission_angle_filter_attenuation_db = -12.0;
	float attenuation_filter_cutoff_hz = 5000.0;
	float attenuation_filter_db = -24.0;

	float linear_attenuation = 0;

	float max_distance = 0.0;
	bool was_further_than_max_distance_last_frame = false;

	Ref<VelocityTracker3D> velocity_tracker;

	DopplerTracking doppler_tracking = DOPPLER_TRACKING_DISABLED;

	float _get_attenuation_db(float p_distance) const;

	float panning_strength = 1.0f;
	float cached_global_panning_strength = 0.5f;

	/// Hash map storing the bus volumes during the panning update.
	/// This hash map is stored as member for efficiency reasons.
	HashMap<String, Vector<AudioFrame>> bus_volumes;

protected:
	void _notification(int p_what);
	VOLTAIRE_NOTIFICATION(AudioStreamPlayer3D, Node3D)


public:
	void set_stream(Ref<AudioStream> p_stream);
	Ref<AudioStream> get_stream() const;

	void set_volume_db(float p_volume);
	float get_volume_db() const;

	void set_volume_linear(float p_volume);
	float get_volume_linear() const;

	void set_unit_size(float p_size) { unit_size = MAX(0.01f, p_size); }
	float get_unit_size() const;

	void set_max_db(float p_boost);
	float get_max_db() const;

	void set_pitch_scale(float p_pitch_scale);
	float get_pitch_scale() const;

	void play(float p_from_pos = 0.0);
	void seek(float p_seconds);
	void stop();
	bool is_playing() const;
	float get_playback_position();

	void set_bus(const String& p_bus);
	String get_bus() const;

	void set_max_polyphony(int p_max_polyphony);
	int get_max_polyphony() const;

	void set_autoplay(bool p_enable);
	bool is_autoplay_enabled() const;

	void set_max_distance(float p_meters) { max_distance = MAX(0.0f, p_meters); }
	float get_max_distance() const;

	void set_area_mask(uint32_t p_mask);
	uint32_t get_area_mask() const;

	bool is_emission_angle_enabled() const;

	float get_emission_angle() const;

	void set_emission_angle_filter_attenuation_db(float p_angle_attenuation_db);
	float get_emission_angle_filter_attenuation_db() const;

	void set_attenuation_filter_cutoff_hz(float p_hz);
	float get_attenuation_filter_cutoff_hz() const;

	void set_attenuation_filter_db(float p_db);
	float get_attenuation_filter_db() const;

	AttenuationModel get_attenuation_model() const;

	void set_doppler_tracking(DopplerTracking p_tracking);
	DopplerTracking get_doppler_tracking() const;

	void set_stream_paused(bool p_pause);
	bool get_stream_paused() const;

	void set_panning_strength(float p_panning_strength);
	float get_panning_strength() const;

	bool has_stream_playback();
	Ref<AudioStreamPlayback> get_stream_playback();

	AudioServer::PlaybackType get_playback_type() const;
	void set_playback_type(AudioServer::PlaybackType p_playback_type);

	AudioStreamPlayer3D();
	~AudioStreamPlayer3D();
};

class WorldEnvironment : public Node
{
	Ref<Environment> environment;
	Ref<CameraAttributes> camera_attributes;
	Ref<Compositor> compositor;

	void _update_current_environment();
	void _update_current_camera_attributes();
	void _update_current_compositor();

protected:
	void _notification(int p_what);
	VOLTAIRE_NOTIFICATION(WorldEnvironment, Node)

public:
	void set_environment(const Ref<Environment>& p_env);
	Ref<Environment> get_environment() const;

	void set_camera_attributes(const Ref<CameraAttributes>& p_camera_attributes);
	Ref<CameraAttributes> get_camera_attributes() const;

	void set_compositor(const Ref<Compositor>& p_compositor);
	Ref<Compositor> get_compositor() const;

	PackedStringArray get_configuration_warnings() const override;

	WorldEnvironment();
};

inline WorldEnvironment* node_as_world_environment(Node* p_node) { return (p_node && (p_node->node_type_flags & Node::NODE_FLAG_WORLD_ENVIRONMENT)) ? static_cast<WorldEnvironment*>(p_node) : nullptr; }
inline const WorldEnvironment* node_as_world_environment(const Node* p_node) { return (p_node && (p_node->node_type_flags & Node::NODE_FLAG_WORLD_ENVIRONMENT)) ? static_cast<const WorldEnvironment*>(p_node) : nullptr; }




class Skeleton3D;
class Skeleton3D;

class SkinReference
{
	VOLTAIRE_REFCOUNT_BODY(SkinReference)
private:
	friend class Skeleton3D;

	Skeleton3D* skeleton_node = nullptr;
	RID skeleton;
	Ref<Skin> skin;
	uint32_t bind_count = 0;
	uint64_t skeleton_version = 0;
	Vector<uint32_t> skin_bone_indices;
	uint32_t* skin_bone_indices_ptrs = nullptr;

protected:

public:
	// Public for use as signal callback.
	void _skin_changed();

	RID get_skeleton() const;
	Ref<Skin> get_skin() const;
	~SkinReference();
};

class Skeleton3D : public Node3D
{
#ifdef TOOLS_ENABLED
	bool saving = false;
#endif // TOOLS_ENABLED

#if !defined(DISABLE_DEPRECATED) && !defined(PHYSICS_3D_DISABLED)
	bool animate_physical_bones = true;
	Node* simulator = nullptr;
#endif // _DISABLE_DEPRECATED && PHYSICS_3D_DISABLED

public:
	enum ModifierCallbackModeProcess
	{
		MODIFIER_CALLBACK_MODE_PROCESS_PHYSICS,
		MODIFIER_CALLBACK_MODE_PROCESS_IDLE,
		MODIFIER_CALLBACK_MODE_PROCESS_MANUAL,
	};

private:
	friend class SkinReference;

	enum UpdateFlag
	{
		UPDATE_FLAG_NONE = 1,
		UPDATE_FLAG_MODIFIER = 2,
		UPDATE_FLAG_POSE = 4,
	};

	void _update_deferred(UpdateFlag p_update_flag = UPDATE_FLAG_POSE);
	uint8_t update_flags = UPDATE_FLAG_NONE;
	bool updating = false; // Is updating now?
	double update_delta = 0.0;

	struct Bone
	{
		String name;

		int parent = -1;
		Vector<int> child_bones;

		Transform3D rest;
		Transform3D global_rest;

		bool enabled = true;
		bool pose_cache_dirty = true;
		Transform3D pose_cache;
		Vector3 pose_position;
		Quaternion pose_rotation;
		Vector3 pose_scale = Vector3(1, 1, 1);
		Transform3D global_pose;
		int nested_set_offset = 0; // Offset in nested set of bone hierarchy.
		int nested_set_span = 0;   // Subtree span in nested set of bone hierarchy.

		bool modifier_applied = false;
		Transform3D modifier_pose_cache;

		void make_bone_modified()
		{
			modifier_applied = true;
			modifier_pose_cache = pose_cache;
		}

		void update_pose_cache()
		{
			if (pose_cache_dirty) {
				pose_cache.basis.set_quaternion_scale(pose_rotation, pose_scale);
				pose_cache.origin = pose_position;
				pose_cache_dirty = false;
			}
		}

#ifndef DISABLE_DEPRECATED
		Transform3D pose_global_no_override;
		real_t global_pose_override_amount = 0.0;
		bool global_pose_override_reset = false;
		Transform3D global_pose_override;
#endif // _DISABLE_DEPRECATED
	};


	HashSet<SkinReference*> skin_bindings;
	void _skin_changed();

	mutable LocalVector<Bone> bones;
	mutable bool process_order_dirty = false;

	mutable Vector<int> parentless_bones;
	AHashMap<String, int> name_to_bone_index;

	mutable String concatenated_bone_names;
	void _update_bone_names() const;

	void _make_dirty();
	mutable bool dirty = false;
	mutable bool rest_dirty = false;

	bool show_rest_only = false;
	float motion_scale = 1.0;

	uint64_t version = 1;

	void _update_process_order() const;

	// To process modifiers.
	ModifierCallbackModeProcess modifier_callback_mode_process =
		MODIFIER_CALLBACK_MODE_PROCESS_IDLE;
	bool modifiers_dirty = false;
	void _find_modifiers();
	void _process_modifiers();
	void _process_changed();
	void _make_modifiers_dirty();
	bool modifier_updating = false; // Is modifier updating now?

	// Global bone pose calculation.
	mutable LocalVector<int>
		nested_set_offset_to_bone_index; // Map from Bone::nested_set_offset to bone index.
	mutable LocalVector<bool> bone_global_pose_dirty; // Indexable with Bone::nested_set_offset.
	void _update_bones_nested_set() const;
	int _update_bone_nested_set(int p_bone, int p_offset) const;
	void _make_bone_global_poses_dirty() const;
	void _make_bone_global_pose_subtree_dirty(int p_bone) const;
	void _update_bone_global_pose(int p_bone) const;


protected:
	void _notification(int p_what);
	VOLTAIRE_NOTIFICATION(Skeleton3D, Node3D)
	TypedArray<String> _get_bone_meta_list_bind(int p_bone) const;

	virtual void add_child_notify(Node* p_child) override;
	virtual void move_child_notify(Node* p_child) override;
	virtual void remove_child_notify(Node* p_child) override;

public:
	enum
	{
		NOTIFICATION_UPDATE_SKELETON = 50
	};

	// Skeleton creation API
	uint64_t get_version() const;
	int add_bone(const String& p_name);
	int find_bone(const String& p_name) const;
	String get_bone_name(int p_bone) const;
	void set_bone_name(int p_bone, const String& p_name);
	String get_concatenated_bone_names() const;

	bool is_bone_parent_of(int p_bone_id, int p_parent_bone_id) const;

	void set_bone_parent(int p_bone, int p_parent);
	int get_bone_parent(int p_bone) const;

	void unparent_bone_and_rest(int p_bone);

	Vector<int> get_bone_children(int p_bone) const;
	Vector<int> get_parentless_bones() const;

	int get_bone_count() const;

	void set_bone_rest(int p_bone, const Transform3D& p_rest);
	Transform3D get_bone_rest(int p_bone) const;
	Transform3D get_bone_global_rest(int p_bone) const;

	void set_bone_enabled(int p_bone, bool p_enabled);
	bool is_bone_enabled(int p_bone) const;

	void set_show_rest_only(bool p_enabled);
	bool is_show_rest_only() const;
	void clear_bones();

	void set_motion_scale(float p_motion_scale);
	float get_motion_scale() const;

	// bone metadata
	void get_bone_meta_list(int p_bone, List<String>* p_list) const;
	bool has_bone_meta(int p_bone, const String& p_key) const;

	// Posing API
	Transform3D get_bone_pose(int p_bone) const;
	Vector3 get_bone_pose_position(int p_bone) const;
	Quaternion get_bone_pose_rotation(int p_bone) const;
	Vector3 get_bone_pose_scale(int p_bone) const;
	void set_bone_pose(int p_bone, const Transform3D& p_pose);
	void set_bone_pose_position(int p_bone, const Vector3& p_position);
	void set_bone_pose_rotation(int p_bone, const Quaternion& p_rotation);
	void set_bone_pose_scale(int p_bone, const Vector3& p_scale);

	Transform3D get_bone_global_pose(int p_bone) const;
	void set_bone_global_pose(int p_bone, const Transform3D& p_pose);

	void reset_bone_pose(int p_bone);
	void reset_bone_poses();

	void localize_rests(); // Used for loaders and tools.

	Ref<Skin> create_skin_from_rest_transforms();

	Ref<SkinReference> register_skin(const Ref<Skin>& p_skin);

	void force_update_all_dirty_bones();
	void _force_update_all_dirty_bones() const;
	void force_update_all_bone_transforms();
	void _force_update_all_bone_transforms() const;
	void force_update_bone_children_transforms(int bone_idx);
	void _force_update_bone_children_transforms(int bone_idx) const;
	void force_update_deferred();

	void set_modifier_callback_mode_process(ModifierCallbackModeProcess p_mode);
	ModifierCallbackModeProcess get_modifier_callback_mode_process() const;

	void advance(double p_delta);

#ifndef DISABLE_DEPRECATED
	Transform3D get_bone_global_pose_no_override(int p_bone) const;
	void clear_bones_global_pose_override();
	Transform3D get_bone_global_pose_override(int p_bone) const;
	void set_bone_global_pose_override(
		int p_bone, const Transform3D& p_pose, real_t p_amount, bool p_persistent = false);

	Node* get_simulator();
#ifndef PHYSICS_3D_DISABLED
	void set_animate_physical_bones(bool p_enabled);
	bool get_animate_physical_bones() const;
	void physical_bones_stop_simulation();
	void physical_bones_start_simulation_on(const TypedArray<String>& p_bones);
	void physical_bones_add_collision_exception(RID p_exception);
	void physical_bones_remove_collision_exception(RID p_exception);
#endif // PHYSICS_3D_DISABLED
#endif // _DISABLE_DEPRECATED

public:
	Skeleton3D();
	~Skeleton3D();
};
class PhysicsBody3D;
class SkeletonModifier3D;


#ifdef TOOLS_ENABLED

#endif // TOOLS_ENABLED



// Composed 3D collision state shared by PhysicsBody3D and Area3D.
// Supports both inline ShapeSlots directly on the body/area and child CollisionShape3D/CollisionPolygon3D owners.
struct CollisionState3D {
	enum DisableMode {
		DISABLE_MODE_REMOVE,
		DISABLE_MODE_MAKE_STATIC,
		DISABLE_MODE_KEEP_ACTIVE,
	};

	using ShapeSlot = CollisionShapeSlotT<Transform3D, Shape3D>;

	using ShapeBase = Pair<RID, Pair<Ref<Shape3D>, int>>;
	using ShapeData = Pair<Pair<Transform3D, Node *>, Pair<Vector<ShapeBase>, bool>>;

	RID rid;
	bool area = false;
	uint32_t collision_layer = 1;
	uint32_t collision_mask = 1;
	real_t collision_priority = 1.0f;
	uint32_t callback_lock = 0;
	DisableMode disable_mode = DISABLE_MODE_REMOVE;
	PS3DE::BodyMode body_mode = PS3DE::BODY_MODE_STATIC;
	bool only_update_transform_changes = false;
	bool capture_input_on_drag = false;
	bool ray_pickable = true;

	int total_subshapes = 0;
	uint32_t next_owner_id = 1;
	RBMap<uint32_t, ShapeData> shapes;
	LocalVector<ShapeSlot> inline_shapes;

	int debug_shapes_count = 0;
	Transform3D debug_shape_old_transform;

	void init(bool p_area, PS3DE::BodyMode p_mode = PS3DE::BODY_MODE_STATIC);
	void free_rid();

	_FORCE_INLINE_ void lock_callback() { callback_lock++; }
	_FORCE_INLINE_ void unlock_callback() {
		ERR_FAIL_COND(callback_lock == 0);
		callback_lock--;
	}

	void handle_notification(Node3D *p_owner, int p_what);
	void on_transform_changed(const Node3D *p_owner);
	void clear_debug_shapes();

	void apply_disabled(Node3D *p_owner);
	void apply_enabled(Node3D *p_owner);
	void update_pickable(const Node3D *p_owner);
	void set_body_mode(const Node3D *p_owner, PS3DE::BodyMode p_mode);

	void set_collision_layer(uint32_t p_layer);
	void set_collision_mask(uint32_t p_mask);
	void set_collision_layer_value(int p_layer_number, bool p_value);
	bool get_collision_layer_value(int p_layer_number) const;
	void set_collision_mask_value(int p_layer_number, bool p_value);
	bool get_collision_mask_value(int p_layer_number) const;
	void set_collision_priority(real_t p_priority);
	void set_disable_mode(Node3D *p_owner, DisableMode p_mode);
	void set_ray_pickable(const Node3D *p_owner, bool p_ray_pickable);

	// Inline shape slots (no child CollisionShape3D node required).
	int add_inline_shape(const Ref<Shape3D> &p_shape, const Transform3D &p_xform = Transform3D(), bool p_disabled = false);
	void set_inline_shape(int p_index, const Ref<Shape3D> &p_shape);
	Ref<Shape3D> get_inline_shape(int p_index) const;
	void set_inline_shape_transform(int p_index, const Transform3D &p_xform);
	Transform3D get_inline_shape_transform(int p_index) const;
	void set_inline_shape_disabled(int p_index, bool p_disabled);
	bool is_inline_shape_disabled(int p_index) const;
	void remove_inline_shape(int p_index);
	void clear_inline_shapes();
	int get_inline_shape_count() const { return (int)inline_shapes.size(); }

	// Shape owner API (for inline slots & child CollisionShape3D / CollisionPolygon3D).
	uint32_t create_shape_owner(Node *p_owner = nullptr);
	void remove_shape_owner(uint32_t p_owner);
	void get_shape_owners(List<uint32_t> *r_owners) const;
	PackedInt32Array get_shape_owners_array() const;

	void shape_owner_set_transform(uint32_t p_owner, const Transform3D &p_transform);
	Transform3D shape_owner_get_transform(uint32_t p_owner) const;
	void shape_owner_set_disabled(uint32_t p_owner, bool p_disabled);
	bool is_shape_owner_disabled(uint32_t p_owner) const;

	void shape_owner_add_shape(uint32_t p_owner, const Ref<Shape3D> &p_shape);
	int shape_owner_get_shape_count(uint32_t p_owner) const;
	Ref<Shape3D> shape_owner_get_shape(uint32_t p_owner, int p_shape) const;
	int shape_owner_get_shape_index(uint32_t p_owner, int p_shape) const;
	void shape_owner_remove_shape(uint32_t p_owner, int p_shape);
	void shape_owner_clear_shapes(uint32_t p_owner);
	uint32_t shape_find_owner(int p_shape_index) const;

	bool has_any_shapes() const { return !shapes.is_empty(); }
};

class PhysicsBody3D;

class VehicleWheel3D : public Node3D {
	friend class PhysicsBody3D;

	using WheelXform = Pair<Pair<Vector3, Vector3>, Pair<Vector3, real_t>>;

	real_t fti_curr_rotation = 0.0f;
	real_t fti_curr_rotation_delta = 0.0f;
	WheelXform fti_curr;
	WheelXform fti_prev;
	bool fti_unset = true;
	bool fti_reset_queued = false;

	void fti_rotate(real_t p_delta) {
		fti_curr_rotation += p_delta;
		fti_curr_rotation_delta = p_delta;
		double wrapped = Math::fmod(fti_curr_rotation + Math::PI, Math::TAU);
		if (wrapped < 0) {
			wrapped += Math::TAU;
		}
		fti_curr_rotation = wrapped - Math::PI;
	}

	void fti_pump() {
		fti_prev = fti_curr;
		fti_curr_rotation_delta = 0.0f;
	}

	void fti_update_world_xform(Transform3D &r_xform, real_t p_interpolation_fraction);

	Transform3D m_worldTransform;
	Transform3D local_xform;
	bool engine_traction = false;
	bool steers = false;

	Vector3 m_chassisConnectionPointCS;
	Vector3 m_wheelDirectionCS;
	Vector3 m_wheelAxleCS;

	real_t m_suspensionRestLength = 0.15f;
	real_t m_maxSuspensionTravel = 0.2f;
	real_t m_wheelRadius = 0.5f;

	real_t m_suspensionStiffness = 5.88f;
	real_t m_wheelsDampingCompression = 0.83f;
	real_t m_wheelsDampingRelaxation = 0.88f;
	real_t m_frictionSlip = 10.5f;
	real_t m_maxSuspensionForce = 6000.0f;
	bool m_bIsFrontWheel = false;

	PhysicsBody3D *body = nullptr;

	real_t m_steering = 0.0f;
	real_t m_rotation = 0.0f;
	real_t m_deltaRotation = 0.0f;
	real_t m_rpm = 0.0f;
	real_t m_rollInfluence = 0.1f;
	real_t m_engineForce = 0.0f;
	real_t m_brake = 0.0f;

	real_t m_clippedInvContactDotSuspension = 1.0f;
	real_t m_suspensionRelativeVelocity = 0.0f;
	real_t m_wheelsSuspensionForce = 0.0f;
	real_t m_skidInfo = 0.0f;

	Vector3 rc_contactNormalWS;
	Vector3 rc_contactPointWS;
	real_t rc_suspensionLength = 0.0f;
	Vector3 rc_hardPointWS;
	Vector3 rc_wheelDirectionWS;
	Vector3 rc_wheelAxleWS;
	bool rc_isInContact = false;
	PhysicsBody3D *rc_groundObject = nullptr;

	void _update(PhysicsDirectBodyState3D *s);

protected:
	void _notification(int p_what);
	VOLTAIRE_NOTIFICATION(VehicleWheel3D, Node3D)

public:
	void set_radius(real_t p_radius) { m_wheelRadius = p_radius; }
	real_t get_radius() const { return m_wheelRadius; }

	void set_suspension_rest_length(real_t p_length) { m_suspensionRestLength = p_length; }
	real_t get_suspension_rest_length() const { return m_suspensionRestLength; }

	void set_suspension_travel(real_t p_length) { m_maxSuspensionTravel = p_length; }
	real_t get_suspension_travel() const { return m_maxSuspensionTravel; }

	void set_suspension_stiffness(real_t p_value) { m_suspensionStiffness = p_value; }
	real_t get_suspension_stiffness() const { return m_suspensionStiffness; }

	void set_suspension_max_force(real_t p_value) { m_maxSuspensionForce = p_value; }
	real_t get_suspension_max_force() const { return m_maxSuspensionForce; }

	void set_damping_compression(real_t p_value) { m_wheelsDampingCompression = p_value; }
	real_t get_damping_compression() const { return m_wheelsDampingCompression; }

	void set_damping_relaxation(real_t p_value) { m_wheelsDampingRelaxation = p_value; }
	real_t get_damping_relaxation() const { return m_wheelsDampingRelaxation; }

	void set_friction_slip(real_t p_value) { m_frictionSlip = p_value; }
	real_t get_friction_slip() const { return m_frictionSlip; }

	void set_use_as_traction(bool p_enable) { engine_traction = p_enable; }
	bool is_used_as_traction() const { return engine_traction; }

	void set_use_as_steering(bool p_enabled) { steers = p_enabled; }
	bool is_used_as_steering() const { return steers; }

	bool is_in_contact() const { return rc_isInContact; }
	Vector3 get_contact_point() const { return rc_contactPointWS; }
	Vector3 get_contact_normal() const { return rc_contactNormalWS; }
	Node3D *get_contact_body() const;

	void set_roll_influence(real_t p_value) { m_rollInfluence = p_value; }
	real_t get_roll_influence() const { return m_rollInfluence; }

	real_t get_skidinfo() const { return m_skidInfo; }
	real_t get_rpm() const { return m_rpm; }

	void set_engine_force(real_t p_engine_force) { m_engineForce = p_engine_force; }
	real_t get_engine_force() const { return m_engineForce; }

	void set_brake(real_t p_brake) { m_brake = p_brake; }
	real_t get_brake() const { return m_brake; }

	void set_steering(real_t p_steering) { m_steering = p_steering; }
	real_t get_steering() const { return m_steering; }

	virtual PackedStringArray get_configuration_warnings() const override;

	VehicleWheel3D() = default;
};

class PhysicsBody3D : public Node3D {
	friend class VehicleWheel3D;

public:
	enum BodyMode {
		MODE_STATIC,
		MODE_ANIMATABLE,
		MODE_CHARACTER,
		MODE_RIGID,
		MODE_VEHICLE,
		MODE_PHYSICAL_BONE,
	};

	enum FreezeMode {
		FREEZE_MODE_STATIC,
		FREEZE_MODE_KINEMATIC,
	};

	enum CenterOfMassMode {
		CENTER_OF_MASS_MODE_AUTO,
		CENTER_OF_MASS_MODE_CUSTOM,
	};

	enum DampMode {
		DAMP_MODE_COMBINE,
		DAMP_MODE_REPLACE,
	};

	enum MotionMode {
		MOTION_MODE_GROUNDED,
		MOTION_MODE_FLOATING,
	};

	enum PlatformOnLeave {
		PLATFORM_ON_LEAVE_ADD_VELOCITY,
		PLATFORM_ON_LEAVE_ADD_UPWARD_VELOCITY,
		PLATFORM_ON_LEAVE_DO_NOTHING,
	};

	enum BoneJointType {
		BONE_JOINT_NONE,
		BONE_JOINT_PIN,
		BONE_JOINT_CONE,
		BONE_JOINT_HINGE,
		BONE_JOINT_SLIDER,
		BONE_JOINT_6DOF,
	};

	using DisableMode = CollisionState3D::DisableMode;

	enum FloorFlagBits : uint8_t {
		CM_FLOOR_BIT = 1,
		CM_WALL_BIT = 2,
		CM_CEILING_BIT = 4,
		CM_ALL_BITS = 7,
	};

private:
	BodyMode mode = MODE_STATIC;
	CollisionState3D collision_state;
	uint16_t locked_axis = 0;

	// Static / Animatable properties.
	Vector3 constant_linear_velocity;
	Vector3 constant_angular_velocity;
	bool sync_to_physics = true;
	Transform3D last_valid_transform;

	// Rigid / Vehicle / PhysicalBone properties.
	Ref<PhysicsMaterial> physics_material_override;
	bool can_sleep = true;
	bool lock_rotation = false;
	bool freeze = false;
	FreezeMode freeze_mode = FREEZE_MODE_STATIC;

	real_t mass = 1.0f;
	Vector3 inertia;
	CenterOfMassMode center_of_mass_mode = CENTER_OF_MASS_MODE_AUTO;
	Vector3 center_of_mass;
	Basis inverse_inertia_tensor;
	real_t gravity_scale = 1.0f;

	DampMode linear_damp_mode = DAMP_MODE_COMBINE;
	DampMode angular_damp_mode = DAMP_MODE_COMBINE;
	real_t linear_damp = 0.0f;
	real_t angular_damp = 0.0f;

	Vector3 linear_velocity;
	Vector3 angular_velocity;
	bool sleeping = false;
	bool ccd = false;
	int max_contacts_reported = 0;
	int contact_count = 0;
	bool custom_integrator = false;
	bool contact_monitor = false;

	// CharacterMover3D flattened fields.
	real_t cm_margin = 0.001f;
	MotionMode cm_motion_mode = MOTION_MODE_GROUNDED;
	PlatformOnLeave cm_platform_on_leave = PLATFORM_ON_LEAVE_ADD_VELOCITY;
	uint8_t cm_flags = 0;
	bool cm_floor_constant_speed = false;
	bool cm_floor_stop_on_slope = true;
	bool cm_floor_block_on_wall = true;
	bool cm_slide_on_ceiling = true;
	int cm_max_slides = 6;
	int cm_platform_layer = 0;
	RID cm_platform_rid;
	uint32_t cm_platform_floor_layers = UINT32_MAX;
	uint32_t cm_platform_wall_layers = 0;
	real_t cm_floor_snap_length = 0.1f;
	real_t cm_floor_max_angle = Math::deg_to_rad((real_t)45.0);
	real_t cm_wall_min_slide_angle = Math::deg_to_rad((real_t)15.0);
	Vector3 cm_up_direction = Vector3(0.0f, 1.0f, 0.0f);
	Vector3 cm_velocity;
	Vector3 cm_floor_normal;
	Vector3 cm_wall_normal;
	Vector3 cm_ceiling_normal;
	Vector3 cm_last_motion;
	Vector3 cm_platform_velocity;
	Vector3 cm_platform_angular_velocity;
	Vector3 cm_platform_ceiling_velocity;
	Vector3 cm_previous_position;
	Vector3 cm_real_velocity;
	Vector<PS3DT::MotionResult> cm_motion_results;
	// VehicleRig3D flattened fields.
	real_t vr_engine_force = 0.0f;
	real_t vr_brake = 0.0f;
	real_t vr_pitch_control = 0.0f;
	real_t vr_steering = 0.0f;
	real_t vr_speed_km_hour = 0.0f;
	HashSet<RID> vr_exclude;
	Vector<Vector3> vr_forward_ws;
	Vector<Vector3> vr_axle;
	Vector<real_t> vr_forward_impulse;
	Vector<real_t> vr_side_impulse;
	Vector<VehicleWheel3D *> vr_wheels;
	// PhysicalBoneState3D flattened fields.
	real_t pbs_bias = 0.3f;
	real_t pbs_damping = 1.0f;
	real_t pbs_impulse_clamp = 0.0f;
	real_t pbs_swing_span = Math::PI * 0.25f;
	real_t pbs_twist_span = Math::PI;
	real_t pbs_softness = 0.8f;
	real_t pbs_relaxation = 1.0f;
	bool pbs_angular_limit_enabled = false;
	real_t pbs_angular_limit_upper = Math::PI * 0.5f;
	real_t pbs_angular_limit_lower = -Math::PI * 0.5f;
	real_t pbs_angular_limit_bias = 0.3f;
	real_t pbs_angular_limit_softness = 0.9f;
	real_t pbs_angular_limit_relaxation = 1.0f;
	real_t pbs_angular_limit_restitution = 0.7f;
	real_t pbs_angular_limit_damping = 1.0f;
	real_t pbs_linear_limit_upper = 1.0f;
	real_t pbs_linear_limit_lower = -1.0f;
	real_t pbs_linear_limit_softness = 1.0f;
	real_t pbs_linear_limit_restitution = 0.7f;
	real_t pbs_linear_limit_damping = 1.0f;
	BoneJointType pbs_joint_type = BONE_JOINT_NONE;
	Transform3D pbs_joint_offset;
	RID pbs_joint;
	Transform3D pbs_body_offset;
	Transform3D pbs_body_offset_inverse;
	bool pbs_simulate_physics = false;
	bool pbs_internal_simulate_physics = false;
	int pbs_bone_id = -1;
	String pbs_bone_name;
	real_t pbs_bounce = 0.0f;
	real_t pbs_friction = 1.0f;
#ifdef TOOLS_ENABLED
	bool pbs_gizmo_move_joint = false;
#endif

	void _apply_server_body_mode();
	void _update_kinematic_motion();
	void _body_state_changed(PhysicsDirectBodyState3D *p_state);

	// Character helpers.
	void _set_collision_direction(const PS3DT::MotionResult &p_result, uint8_t &r_state, uint8_t p_apply_state = CM_ALL_BITS);
	bool _on_floor_if_snapped(bool p_was_on_floor, bool p_vel_dir_facing_up);
	void _snap_on_floor(bool p_was_on_floor, bool p_vel_dir_facing_up);

	// Vehicle helpers.
	void _resolve_single_bilateral(PhysicsDirectBodyState3D *s, const Vector3 &pos1, PhysicsBody3D *body2, const Vector3 &pos2, const Vector3 &normal, real_t &impulse, real_t p_rollInfluence);
	real_t _calc_rolling_friction(PhysicsDirectBodyState3D *s, PhysicsBody3D *body1, const Vector3 &frictionPosWorld, const Vector3 &frictionDirectionWorld, real_t maxImpulse);
	void _update_vehicle_friction(PhysicsDirectBodyState3D *s);
	void _update_vehicle_suspension(PhysicsDirectBodyState3D *s);
	real_t _vehicle_ray_cast(int p_idx, PhysicsDirectBodyState3D *s);
	void _update_wheel_transform(VehicleWheel3D &wheel, PhysicsDirectBodyState3D *s);
	void _update_wheel(int p_idx, PhysicsDirectBodyState3D *s);
	void _update_vehicle_process_mode();
	void _step_vehicle(PhysicsDirectBodyState3D *p_state);

	// Physical bone helpers.
	void _start_bone_physics_simulation();
	void _stop_bone_physics_simulation();

protected:
	void _notification(int p_what);
	VOLTAIRE_NOTIFICATION(PhysicsBody3D, Node3D)
	virtual void _physics_interpolated_changed() override;
	virtual void fti_pump_xform() override;

public:
	PhysicsBody3D(BodyMode p_mode = MODE_STATIC);
	~PhysicsBody3D();

	void set_body_mode(BodyMode p_mode);
	BodyMode get_body_mode() const { return mode; }

	virtual CollisionState3D *get_collision_state_3d() override { return &collision_state; }
	virtual const CollisionState3D *get_collision_state_3d() const override { return &collision_state; }

	_FORCE_INLINE_ RID get_rid() const { return collision_state.rid; }

	// Collision state forwarding.
	void set_collision_layer(uint32_t p_layer) { collision_state.set_collision_layer(p_layer); }
	uint32_t get_collision_layer() const { return collision_state.collision_layer; }
	void set_collision_mask(uint32_t p_mask) { collision_state.set_collision_mask(p_mask); }
	uint32_t get_collision_mask() const { return collision_state.collision_mask; }
	void set_collision_layer_value(int p_layer_number, bool p_value) { collision_state.set_collision_layer_value(p_layer_number, p_value); }
	bool get_collision_layer_value(int p_layer_number) const { return collision_state.get_collision_layer_value(p_layer_number); }
	void set_collision_mask_value(int p_layer_number, bool p_value) { collision_state.set_collision_mask_value(p_layer_number, p_value); }
	bool get_collision_mask_value(int p_layer_number) const { return collision_state.get_collision_mask_value(p_layer_number); }
	void set_collision_priority(real_t p_priority) { collision_state.set_collision_priority(p_priority); }
	real_t get_collision_priority() const { return collision_state.collision_priority; }
	void set_disable_mode(DisableMode p_mode) { collision_state.set_disable_mode(this, p_mode); }
	DisableMode get_disable_mode() const { return collision_state.disable_mode; }
	void set_ray_pickable(bool p_ray_pickable) { collision_state.set_ray_pickable(this, p_ray_pickable); }
	bool is_ray_pickable() const { return collision_state.ray_pickable; }
	void set_capture_input_on_drag(bool p_capture) { collision_state.capture_input_on_drag = p_capture; }
	bool get_capture_input_on_drag() const { return collision_state.capture_input_on_drag; }

	// Inline shape slots (direct collision shapes without child CollisionShape3D).
	int add_inline_shape(const Ref<Shape3D> &p_shape, const Transform3D &p_xform = Transform3D(), bool p_disabled = false) {
		return collision_state.add_inline_shape(p_shape, p_xform, p_disabled);
	}
	void set_inline_shape(int p_index, const Ref<Shape3D> &p_shape) { collision_state.set_inline_shape(p_index, p_shape); }
	Ref<Shape3D> get_inline_shape(int p_index) const { return collision_state.get_inline_shape(p_index); }
	void set_inline_shape_transform(int p_index, const Transform3D &p_xform) { collision_state.set_inline_shape_transform(p_index, p_xform); }
	Transform3D get_inline_shape_transform(int p_index) const { return collision_state.get_inline_shape_transform(p_index); }
	void set_inline_shape_disabled(int p_index, bool p_disabled) { collision_state.set_inline_shape_disabled(p_index, p_disabled); }
	bool is_inline_shape_disabled(int p_index) const { return collision_state.is_inline_shape_disabled(p_index); }
	void remove_inline_shape(int p_index) { collision_state.remove_inline_shape(p_index); }
	void clear_inline_shapes() { collision_state.clear_inline_shapes(); }
	int get_inline_shape_count() const { return collision_state.get_inline_shape_count(); }

	// Common PhysicsBody3D motion, locks & exceptions.
	bool move_and_collide(const PS3DT::MotionParameters &p_parameters, PS3DT::MotionResult &r_result, bool p_test_only = false, bool p_cancel_sliding = true);
	bool test_move(const Transform3D &p_from, const Vector3 &p_motion, PS3DT::MotionResult *r_result = nullptr, real_t p_margin = 0.001f, bool p_recovery_as_collision = false, int p_max_collisions = 1);
	Vector3 get_gravity() const;

	void set_axis_lock(PS3DE::BodyAxis p_axis, bool p_lock);
	bool get_axis_lock(PS3DE::BodyAxis p_axis) const;

	void add_collision_exception_with(Node *rp_node);
	void remove_collision_exception_with(Node *rp_node);

	// Static / Animatable API.
	void set_physics_material_override(const Ref<PhysicsMaterial> &p_physics_material_override);
	Ref<PhysicsMaterial> get_physics_material_override() const { return physics_material_override; }
	void set_constant_linear_velocity(const Vector3 &p_vel) { constant_linear_velocity = p_vel; }
	Vector3 get_constant_linear_velocity() const { return constant_linear_velocity; }
	void set_constant_angular_velocity(const Vector3 &p_vel) { constant_angular_velocity = p_vel; }
	Vector3 get_constant_angular_velocity() const { return constant_angular_velocity; }
	void set_sync_to_physics(bool p_enable);
	bool is_sync_to_physics_enabled() const { return sync_to_physics; }

	// Rigid / Dynamic API.
	void set_lock_rotation_enabled(bool p_lock_rotation);
	bool is_lock_rotation_enabled() const { return lock_rotation; }
	void set_freeze_enabled(bool p_freeze);
	bool is_freeze_enabled() const { return freeze; }
	void set_freeze_mode(FreezeMode p_freeze_mode);
	FreezeMode get_freeze_mode() const { return freeze_mode; }

	void set_mass(real_t p_mass);
	real_t get_mass() const { return mass; }
	real_t get_inverse_mass() const;

	void set_inertia(const Vector3 &p_inertia) { inertia = p_inertia; }
	const Vector3 &get_inertia() const { return inertia; }
	Basis get_inverse_inertia_tensor() const { return inverse_inertia_tensor; }

	void set_center_of_mass_mode(CenterOfMassMode p_mode) { center_of_mass_mode = p_mode; }
	CenterOfMassMode get_center_of_mass_mode() const { return center_of_mass_mode; }
	void set_center_of_mass(const Vector3 &p_center_of_mass) { center_of_mass = p_center_of_mass; }
	const Vector3 &get_center_of_mass() const { return center_of_mass; }

	void set_linear_velocity(const Vector3 &p_velocity) { linear_velocity = p_velocity; }
	Vector3 get_linear_velocity() const;
	void set_axis_velocity(const Vector3 &p_axis);
	void set_angular_velocity(const Vector3 &p_velocity) { angular_velocity = p_velocity; }
	Vector3 get_angular_velocity() const;

	void set_gravity_scale(real_t p_gravity_scale) { gravity_scale = p_gravity_scale; }
	real_t get_gravity_scale() const { return gravity_scale; }

	void set_linear_damp_mode(DampMode p_mode) { linear_damp_mode = p_mode; }
	DampMode get_linear_damp_mode() const { return linear_damp_mode; }
	void set_angular_damp_mode(DampMode p_mode) { angular_damp_mode = p_mode; }
	DampMode get_angular_damp_mode() const { return angular_damp_mode; }
	void set_linear_damp(real_t p_linear_damp) { linear_damp = p_linear_damp; }
	real_t get_linear_damp() const { return linear_damp; }
	void set_angular_damp(real_t p_angular_damp) { angular_damp = p_angular_damp; }
	real_t get_angular_damp() const { return angular_damp; }

	void set_use_custom_integrator(bool p_enable);
	bool is_using_custom_integrator() const { return custom_integrator; }
	void set_sleeping(bool p_sleeping) { sleeping = p_sleeping; }
	bool is_sleeping() const { return sleeping; }
	void set_can_sleep(bool p_active) { can_sleep = p_active; }
	bool is_able_to_sleep() const { return can_sleep; }
	void set_contact_monitor(bool p_enabled) { contact_monitor = p_enabled; }
	bool is_contact_monitor_enabled() const { return contact_monitor; }
	void set_max_contacts_reported(int p_amount);
	int get_max_contacts_reported() const { return max_contacts_reported; }
	int get_contact_count() const { return contact_count; }
	void set_use_continuous_collision_detection(bool p_enable);
	bool is_using_continuous_collision_detection() const { return ccd; }

	void apply_central_impulse(const Vector3 &p_impulse);
	void apply_impulse(const Vector3 &p_impulse, const Vector3 &p_position = Vector3());
	void apply_torque_impulse(const Vector3 &p_impulse);
	void apply_central_force(const Vector3 &p_force);
	void apply_force(const Vector3 &p_force, const Vector3 &p_position = Vector3());
	void apply_torque(const Vector3 &p_torque);
	void add_constant_central_force(const Vector3 &p_force);
	void add_constant_force(const Vector3 &p_force, const Vector3 &p_position = Vector3());
	void add_constant_torque(const Vector3 &p_torque);
	void set_constant_force(const Vector3 &p_force);
	Vector3 get_constant_force() const;
	void set_constant_torque(const Vector3 &p_torque);
	Vector3 get_constant_torque() const;

	// CharacterMover3D API.
	bool move_and_slide();
	void apply_floor_snap();
	const Vector3 &get_velocity() const { return cm_velocity; }
	void set_velocity(const Vector3 &p_velocity) { cm_velocity = p_velocity; }
	const Vector3 &get_up_direction() const { return cm_up_direction; }
	void set_up_direction(const Vector3 &p_up_direction);
	bool is_on_floor() const { return (cm_flags & CM_FLOOR_BIT) != 0; }
	bool is_on_floor_only() const { return cm_flags == CM_FLOOR_BIT; }
	bool is_on_wall() const { return (cm_flags & CM_WALL_BIT) != 0; }
	bool is_on_wall_only() const { return cm_flags == CM_WALL_BIT; }
	bool is_on_ceiling() const { return (cm_flags & CM_CEILING_BIT) != 0; }
	bool is_on_ceiling_only() const { return cm_flags == CM_CEILING_BIT; }
	const Vector3 &get_last_motion() const { return cm_last_motion; }
	Vector3 get_position_delta() const { return get_global_transform().origin - cm_previous_position; }
	const Vector3 &get_floor_normal() const { return cm_floor_normal; }
	const Vector3 &get_wall_normal() const { return cm_wall_normal; }
	const Vector3 &get_real_velocity() const { return cm_real_velocity; }
	real_t get_floor_angle(const Vector3 &p_up_direction = Vector3(0.0f, 1.0f, 0.0f)) const;
	const Vector3 &get_platform_velocity() const { return cm_platform_velocity; }
	const Vector3 &get_platform_angular_velocity() const { return cm_platform_angular_velocity; }
	int get_slide_collision_count() const { return cm_motion_results.size(); }
	PS3DT::MotionResult get_slide_collision(int p_bounce) const;
	void set_safe_margin(real_t p_margin) { cm_margin = p_margin; }
	real_t get_safe_margin() const { return cm_margin; }
	bool is_floor_stop_on_slope_enabled() const { return cm_floor_stop_on_slope; }
	void set_floor_stop_on_slope_enabled(bool p_enabled) { cm_floor_stop_on_slope = p_enabled; }
	bool is_floor_constant_speed_enabled() const { return cm_floor_constant_speed; }
	void set_floor_constant_speed_enabled(bool p_enabled) { cm_floor_constant_speed = p_enabled; }
	bool is_floor_block_on_wall_enabled() const { return cm_floor_block_on_wall; }
	void set_floor_block_on_wall_enabled(bool p_enabled) { cm_floor_block_on_wall = p_enabled; }
	bool is_slide_on_ceiling_enabled() const { return cm_slide_on_ceiling; }
	void set_slide_on_ceiling_enabled(bool p_enabled) { cm_slide_on_ceiling = p_enabled; }
	int get_max_slides() const { return cm_max_slides; }
	void set_max_slides(int p_max_slides);
	real_t get_floor_max_angle() const { return cm_floor_max_angle; }
	void set_floor_max_angle(real_t p_radians) { cm_floor_max_angle = p_radians; }
	real_t get_floor_snap_length() const { return cm_floor_snap_length; }
	void set_floor_snap_length(real_t p_floor_snap_length);
	real_t get_wall_min_slide_angle() const { return cm_wall_min_slide_angle; }
	void set_wall_min_slide_angle(real_t p_radians) { cm_wall_min_slide_angle = p_radians; }
	uint32_t get_platform_floor_layers() const { return cm_platform_floor_layers; }
	void set_platform_floor_layers(uint32_t p_exclude_layer) { cm_platform_floor_layers = p_exclude_layer; }
	uint32_t get_platform_wall_layers() const { return cm_platform_wall_layers; }
	void set_platform_wall_layers(uint32_t p_exclude_layer) { cm_platform_wall_layers = p_exclude_layer; }
	void set_motion_mode(MotionMode p_mode) { cm_motion_mode = p_mode; }
	MotionMode get_motion_mode() const { return cm_motion_mode; }
	void set_platform_on_leave(PlatformOnLeave p_on_leave) { cm_platform_on_leave = p_on_leave; }
	PlatformOnLeave get_platform_on_leave() const { return cm_platform_on_leave; }

	// VehicleRig3D API.
	void set_engine_force(real_t p_engine_force);
	real_t get_engine_force() const { return vr_engine_force; }
	void set_brake(real_t p_brake);
	real_t get_brake() const { return vr_brake; }
	void set_steering(real_t p_steering);
	real_t get_steering() const { return vr_steering; }

	// PhysicalBoneState3D API.
	PhysicalBoneSimulator3D *get_simulator() const;
	int get_bone_id() const { return pbs_bone_id; }
	RID get_joint_rid() const { return pbs_joint; }
	void set_bone_joint_type(BoneJointType p_joint_type) { pbs_joint_type = p_joint_type; }
	BoneJointType get_bone_joint_type() const { return pbs_joint_type; }
	void set_joint_offset(const Transform3D &p_offset) { pbs_joint_offset = p_offset; }
	const Transform3D &get_joint_offset() const { return pbs_joint_offset; }
	Vector3 get_joint_rotation() const { return pbs_joint_offset.basis.get_euler_normalized(); }
	void set_body_offset(const Transform3D &p_offset);
	const Transform3D &get_body_offset() const { return pbs_body_offset; }
	void set_simulate_physics(bool p_simulate);
	bool get_simulate_physics() const { return pbs_simulate_physics; }
	bool is_simulating_physics() const { return pbs_internal_simulate_physics; }
	void set_bone_name(const String &p_name) { pbs_bone_name = p_name; }
	const String &get_bone_name() const { return pbs_bone_name; }
	void set_friction(real_t p_friction) { pbs_friction = p_friction; }
	real_t get_friction() const { return pbs_friction; }
	void set_bounce(real_t p_bounce) { pbs_bounce = p_bounce; }
	real_t get_bounce() const { return pbs_bounce; }
	void reset_physics_simulation_state();

#ifdef TOOLS_ENABLED
	void _set_gizmo_move_joint(bool p_move_joint) { pbs_gizmo_move_joint = p_move_joint; }
	virtual Transform3D get_global_gizmo_transform() const override;
	virtual Transform3D get_local_gizmo_transform() const override;
#endif

	virtual PackedStringArray get_configuration_warnings() const override;
};

inline PhysicsBody3D* node_as_physics_body_3d(Node* p_node) { return (p_node && (p_node->node_type_flags & Node::NODE_FLAG_PHYSICS_BODY_3D)) ? static_cast<PhysicsBody3D*>(p_node) : nullptr; }
inline const PhysicsBody3D* node_as_physics_body_3d(const Node* p_node) { return (p_node && (p_node->node_type_flags & Node::NODE_FLAG_PHYSICS_BODY_3D)) ? static_cast<const PhysicsBody3D*>(p_node) : nullptr; }

class PhysicsBody3D;


class Area3D : public Node3D {
public:
	enum SpaceOverride {
		SPACE_OVERRIDE_DISABLED,
		SPACE_OVERRIDE_COMBINE,
		SPACE_OVERRIDE_COMBINE_REPLACE,
		SPACE_OVERRIDE_REPLACE,
		SPACE_OVERRIDE_REPLACE_COMBINE
	};

	using DisableMode = CollisionState3D::DisableMode;

private:
	CollisionState3D collision_state;

	SpaceOverride gravity_space_override = SPACE_OVERRIDE_DISABLED;
	Vector3 gravity_vec = Vector3(0, -1, 0);
	real_t gravity = 9.8f;
	bool gravity_is_point = false;
	real_t gravity_point_unit_distance = 0.0f;

	SpaceOverride linear_damp_space_override = SPACE_OVERRIDE_DISABLED;
	SpaceOverride angular_damp_space_override = SPACE_OVERRIDE_DISABLED;
	real_t angular_damp = 0.1f;
	real_t linear_damp = 0.1f;

	int priority = 0;

	real_t wind_force_magnitude = 0.0f;
	real_t wind_attenuation_factor = 0.0f;
	NodePath wind_source_path;

	bool monitoring = false;
	bool monitorable = false;
	bool locked = false;

	bool audio_bus_override = false;
	String audio_bus;

	bool use_reverb_bus = false;
	String reverb_bus;
	float reverb_amount = 0.0f;
	float reverb_uniformity = 0.0f;

	void _clear_monitoring();
	void _initialize_wind();

protected:
	void _notification(int p_what);
	VOLTAIRE_NOTIFICATION(Area3D, Node3D)

public:
	Area3D();
	~Area3D();

	virtual CollisionState3D *get_collision_state_3d() override { return &collision_state; }
	virtual const CollisionState3D *get_collision_state_3d() const override { return &collision_state; }

	_FORCE_INLINE_ RID get_rid() const { return collision_state.rid; }

	void set_collision_layer(uint32_t p_layer) { collision_state.set_collision_layer(p_layer); }
	uint32_t get_collision_layer() const { return collision_state.collision_layer; }
	void set_collision_mask(uint32_t p_mask) { collision_state.set_collision_mask(p_mask); }
	uint32_t get_collision_mask() const { return collision_state.collision_mask; }
	void set_collision_layer_value(int p_layer_number, bool p_value) { collision_state.set_collision_layer_value(p_layer_number, p_value); }
	bool get_collision_layer_value(int p_layer_number) const { return collision_state.get_collision_layer_value(p_layer_number); }
	void set_collision_mask_value(int p_layer_number, bool p_value) { collision_state.set_collision_mask_value(p_layer_number, p_value); }
	bool get_collision_mask_value(int p_layer_number) const { return collision_state.get_collision_mask_value(p_layer_number); }
	void set_disable_mode(DisableMode p_mode) { collision_state.set_disable_mode(this, p_mode); }
	DisableMode get_disable_mode() const { return collision_state.disable_mode; }
	void set_ray_pickable(bool p_ray_pickable) { collision_state.set_ray_pickable(this, p_ray_pickable); }
	bool is_ray_pickable() const { return collision_state.ray_pickable; }
	void set_capture_input_on_drag(bool p_capture) { collision_state.capture_input_on_drag = p_capture; }
	bool get_capture_input_on_drag() const { return collision_state.capture_input_on_drag; }

	// Inline shape API.
	int add_inline_shape(const Ref<Shape3D> &p_shape, const Transform3D &p_xform = Transform3D(), bool p_disabled = false) {
		return collision_state.add_inline_shape(p_shape, p_xform, p_disabled);
	}
	void set_inline_shape(int p_index, const Ref<Shape3D> &p_shape) { collision_state.set_inline_shape(p_index, p_shape); }
	Ref<Shape3D> get_inline_shape(int p_index) const { return collision_state.get_inline_shape(p_index); }
	void remove_inline_shape(int p_index) { collision_state.remove_inline_shape(p_index); }
	void clear_inline_shapes() { collision_state.clear_inline_shapes(); }
	int get_inline_shape_count() const { return collision_state.get_inline_shape_count(); }

	void set_gravity_space_override_mode(SpaceOverride p_mode);
	SpaceOverride get_gravity_space_override_mode() const;

	void set_gravity_is_point(bool p_enabled);
	bool is_gravity_a_point() const;

	void set_gravity_point_unit_distance(real_t p_scale);
	real_t get_gravity_point_unit_distance() const;

	void set_gravity_point_center(const Vector3 &p_center);
	const Vector3 &get_gravity_point_center() const;

	void set_gravity_direction(const Vector3 &p_direction);
	const Vector3 &get_gravity_direction() const;

	void set_gravity(real_t p_gravity);
	real_t get_gravity() const;

	void set_linear_damp_space_override_mode(SpaceOverride p_mode);
	SpaceOverride get_linear_damp_space_override_mode() const;

	void set_angular_damp_space_override_mode(SpaceOverride p_mode);
	SpaceOverride get_angular_damp_space_override_mode() const;

	void set_angular_damp(real_t p_angular_damp);
	real_t get_angular_damp() const;

	void set_linear_damp(real_t p_linear_damp);
	real_t get_linear_damp() const;

	void set_priority(int p_priority);
	int get_priority() const;

	void set_wind_force_magnitude(real_t p_wind_force_magnitude);
	real_t get_wind_force_magnitude() const;

	void set_wind_attenuation_factor(real_t p_wind_attenuation_factor);
	real_t get_wind_attenuation_factor() const;

	void set_wind_source_path(const NodePath &p_wind_source_path);
	const NodePath &get_wind_source_path() const;

	void set_monitoring(bool p_enable);
	bool is_monitoring() const;

	void set_monitorable(bool p_enable);
	bool is_monitorable() const;

	bool has_overlapping_bodies() const;
	bool has_overlapping_areas() const;

	bool overlaps_area(Node *rp_area) const;
	bool overlaps_body(Node *rp_body) const;

	void set_audio_bus_override(bool p_override);
	bool is_overriding_audio_bus() const;

	void set_audio_bus_name(const String &p_audio_bus);
	String get_audio_bus_name() const;

	void set_use_reverb_bus(bool p_enable);
	bool is_using_reverb_bus() const;

	void set_reverb_bus_name(const String &p_audio_bus);
	String get_reverb_bus_name() const;

	void set_reverb_amount(float p_amount);
	float get_reverb_amount() const;

	void set_reverb_uniformity(float p_uniformity);
	float get_reverb_uniformity() const;

	virtual PackedStringArray get_configuration_warnings() const override;
};

class CollisionShape3D : public Node3D {
	Ref<Shape3D> shape;

	uint32_t owner_id = 0;
	CollisionState3D *collision_state = nullptr;

	Color debug_color;
	bool debug_fill = true;
	bool disabled = false;

	Color _get_default_debug_color() const;

#ifdef DEBUG_ENABLED
	void _shape_changed();
#endif // DEBUG_ENABLED

#ifndef DISABLE_DEPRECATED
	void resource_changed(Ref<Resource> res);
#endif

protected:
	void _update_in_shape_owner(bool p_xform_only = false);
	void _notification(int p_what);
	VOLTAIRE_NOTIFICATION(CollisionShape3D, Node3D)

public:
	void make_convex_from_siblings();

	void set_shape(const Ref<Shape3D> &p_shape);
	Ref<Shape3D> get_shape() const;

	void set_disabled(bool p_disabled);
	bool is_disabled() const;

	void set_debug_color(const Color &p_color);
	Color get_debug_color() const;

	void set_debug_fill_enabled(bool p_enable);
	bool get_debug_fill_enabled() const;

	void _detach_collision_state()
	{
		collision_state = nullptr;
		owner_id = 0;
	}

	PackedStringArray get_configuration_warnings() const override;

	CollisionShape3D();
	~CollisionShape3D();
};

inline CollisionShape3D* node_as_collision_shape_3d(Node* p_node) { return (p_node && (p_node->node_type_flags & Node::NODE_FLAG_COLLISION_SHAPE_3D)) ? static_cast<CollisionShape3D*>(p_node) : nullptr; }
inline const CollisionShape3D* node_as_collision_shape_3d(const Node* p_node) { return (p_node && (p_node->node_type_flags & Node::NODE_FLAG_COLLISION_SHAPE_3D)) ? static_cast<const CollisionShape3D*>(p_node) : nullptr; }

class BoneAttachment3D : public Node3D
{
	bool bound = false;
	String bone_name;
	int bone_idx = -1;

	bool override_pose = false;
	bool _override_dirty = false;
	bool overriding = false;

	bool use_external_skeleton = false;
	NodePath external_skeleton_node;

	void _check_bind();
	void _check_unbind();

	bool updating = false;
	void _transform_changed();
	void _update_external_skeleton_cache();

protected:
	void _notification(int p_what);
	VOLTAIRE_NOTIFICATION(BoneAttachment3D, Node3D)


public:
	virtual PackedStringArray get_configuration_warnings() const override;

	Skeleton3D* get_skeleton();

	void set_bone_name(const String& p_name);
	String get_bone_name() const;

	void set_bone_idx(const int& p_idx);
	int get_bone_idx() const;

	void set_override_pose(bool p_override_pose);
	bool get_override_pose() const;

	void set_use_external_skeleton(bool p_use_external_skeleton);
	bool get_use_external_skeleton() const;
	void set_external_skeleton(NodePath p_external_skeleton);
	NodePath get_external_skeleton() const;

	virtual void on_skeleton_update();

#ifdef TOOLS_ENABLED
	virtual void notify_rebind_required();
#endif

	BoneAttachment3D() = default;
};
class ImporterMeshInstance3D : public Node3D
{
	Ref<ImporterMesh> mesh;
	Ref<Skin> skin;
	NodePath skeleton_path;
	Vector<Ref<Material>> surface_materials;
	uint32_t layer_mask = 1;
	RenderInstance3D::ShadowCastingSetting shadow_casting_setting =
		RenderInstance3D::SHADOW_CASTING_SETTING_ON;
	float visibility_range_begin = 0.0;
	float visibility_range_end = 0.0;
	float visibility_range_begin_margin = 0.0;
	float visibility_range_end_margin = 0.0;
	RenderInstance3D::VisibilityRangeFadeMode visibility_range_fade_mode =
		RenderInstance3D::VISIBILITY_RANGE_FADE_DISABLED;

public:
	void set_mesh(const Ref<ImporterMesh>& p_mesh);
	Ref<ImporterMesh> get_mesh() const;

	void set_skin(const Ref<Skin>& p_skin);
	Ref<Skin> get_skin() const;

	void set_surface_material(int p_idx, const Ref<Material>& p_material);
	Ref<Material> get_surface_material(int p_idx) const;

	void set_skeleton_path(const NodePath& p_path);
	NodePath get_skeleton_path() const;

	void set_layer_mask(const uint32_t p_layer_mask);
	uint32_t get_layer_mask() const;

	void set_cast_shadows_setting(RenderInstance3D::ShadowCastingSetting p_shadow_casting_setting);
	RenderInstance3D::ShadowCastingSetting get_cast_shadows_setting() const;

	float get_visibility_range_begin() const;
	float get_visibility_range_end() const;
	float get_visibility_range_begin_margin() const;
	float get_visibility_range_end_margin() const;

	RenderInstance3D::VisibilityRangeFadeMode get_visibility_range_fade_mode() const;
};


#ifndef NAVIGATION_3D_DISABLED
#endif // NAVIGATION_3D_DISABLED
class SkinReference;

class MeshInstance3D : public Node3D
{
public:
	RenderInstance3D render_instance;

protected:
	Ref<Mesh> mesh;
	Ref<Skin> skin;
	Ref<Skin> skin_internal;
	Ref<SkinReference> skin_ref;
	NodePath skeleton_path;

	LocalVector<float> blend_shape_tracks;
	HashMap<String, int> blend_shape_properties;
	Vector<Ref<Material>> surface_override_materials;

	void _resolve_skeleton_path();

	bool surface_index_0 = false;

	void _notification(int p_what);
	VOLTAIRE_NOTIFICATION(MeshInstance3D, Node3D)
	virtual void fti_update_servers_xform() override;

	bool _property_can_revert(const String& p_name) const;

public:
	virtual bool has_render_instance() const override { return true; }
	RID get_instance() const { return render_instance.get_instance(); }
	void set_base(const RID& p_base) { render_instance.set_base(p_base); }
	RID get_base() const { return render_instance.get_base(); }
	void set_layer_mask(uint32_t p_mask) { render_instance.set_layer_mask(p_mask); }
	uint32_t get_layer_mask() const { return render_instance.get_layer_mask(); }
	void set_cast_shadows_setting(RenderInstance3D::ShadowCastingSetting p_setting)
	{
		render_instance.set_cast_shadows_setting(p_setting);
	}
	RenderInstance3D::ShadowCastingSetting get_cast_shadows_setting() const
	{
		return render_instance.get_cast_shadows_setting();
	}
	void set_material_override(const Ref<Material>& p_material)
	{
		render_instance.set_material_override(p_material);
	}
	Ref<Material> get_material_override() const { return render_instance.get_material_override(); }
	void set_material_overlay(const Ref<Material>& p_material)
	{
		render_instance.set_material_overlay(p_material);
	}
	Ref<Material> get_material_overlay() const { return render_instance.get_material_overlay(); }
	void set_gi_mode(RenderInstance3D::GIMode p_mode) { render_instance.set_gi_mode(p_mode); }
	RenderInstance3D::GIMode get_gi_mode() const { return render_instance.get_gi_mode(); }

	void set_mesh(const Ref<Mesh>& p_mesh);
	Ref<Mesh> get_mesh() const;

	void set_skin(const Ref<Skin>& p_skin);
	Ref<Skin> get_skin() const;

	void set_skeleton_path(const NodePath& p_skeleton);
	NodePath get_skeleton_path();

	Ref<SkinReference> get_skin_reference() const;

	int get_blend_shape_count() const;
	int find_blend_shape_by_name(const String& p_name);
	float get_blend_shape_value(int p_blend_shape) const;
	void set_blend_shape_value(int p_blend_shape, float p_value);

	int get_surface_override_material_count() const;
	void set_surface_override_material(int p_surface, const Ref<Material>& p_material);
	Ref<Material> get_surface_override_material(int p_surface) const;
	Ref<Material> get_active_material(int p_surface) const;

#ifndef PHYSICS_3D_DISABLED
	Node* create_trimesh_collision_node();
	void create_trimesh_collision();

	Node* create_convex_collision_node(bool p_clean = true, bool p_simplify = false);
	void create_convex_collision(bool p_clean = true, bool p_simplify = false);

	Node* create_multiple_convex_collisions_node(
		const Ref<MeshConvexDecompositionSettings>& p_settings =
			Ref<MeshConvexDecompositionSettings>());
	void create_multiple_convex_collisions(const Ref<MeshConvexDecompositionSettings>& p_settings =
											   Ref<MeshConvexDecompositionSettings>());
#endif // PHYSICS_3D_DISABLED

	MeshInstance3D* create_debug_tangents_node();
	void create_debug_tangents();

	AABB get_aabb() const;

	Ref<ArrayMesh> bake_mesh_from_current_blend_shape_mix(
		Ref<ArrayMesh> p_existing = Ref<ArrayMesh>());
	Ref<ArrayMesh> bake_mesh_from_current_skeleton_pose(
		Ref<ArrayMesh> p_existing = Ref<ArrayMesh>());

	Ref<TriangleMesh> generate_triangle_mesh() const;

#ifndef NAVIGATION_3D_DISABLED
private:
	static RID _navmesh_source_geometry_parser;

public:
	static void navmesh_parse_init();
	static void navmesh_parse_source_geometry(const Ref<NavigationMesh>& p_navigation_mesh,
		Ref<NavigationMeshSourceGeometryData3D> p_source_geometry_data, Node* p_node);
#endif // NAVIGATION_3D_DISABLED

	virtual PackedStringArray get_configuration_warnings() const override;

	MeshInstance3D();
};

inline MeshInstance3D* node_as_mesh_instance_3d(Node* p_node) { return (p_node && (p_node->node_type_flags & Node::NODE_FLAG_MESH_INSTANCE_3D)) ? static_cast<MeshInstance3D*>(p_node) : nullptr; }
inline const MeshInstance3D* node_as_mesh_instance_3d(const Node* p_node) { return (p_node && (p_node->node_type_flags & Node::NODE_FLAG_MESH_INSTANCE_3D)) ? static_cast<const MeshInstance3D*>(p_node) : nullptr; }
#ifndef _3D_DISABLED
#endif // _3D_DISABLED






namespace SkeletonModifier3DEnums
{
enum ModifierKind { MODIFIER_BASE, MODIFIER_BONE_CONSTRAINT, MODIFIER_PHYSICAL_BONE_SIMULATOR, MODIFIER_LOOK_AT, MODIFIER_RETARGET, MODIFIER_SPRING_BONE_SIMULATOR, MODIFIER_IK, MODIFIER_XR_BODY };
enum BoneAxis { BONE_AXIS_PLUS_X, BONE_AXIS_MINUS_X, BONE_AXIS_PLUS_Y, BONE_AXIS_MINUS_Y, BONE_AXIS_PLUS_Z, BONE_AXIS_MINUS_Z };
enum BoneDirection { BONE_DIRECTION_PLUS_X, BONE_DIRECTION_MINUS_X, BONE_DIRECTION_PLUS_Y, BONE_DIRECTION_MINUS_Y, BONE_DIRECTION_PLUS_Z, BONE_DIRECTION_MINUS_Z, BONE_DIRECTION_FROM_PARENT };
enum SecondaryDirection { SECONDARY_DIRECTION_NONE, SECONDARY_DIRECTION_PLUS_X, SECONDARY_DIRECTION_MINUS_X, SECONDARY_DIRECTION_PLUS_Y, SECONDARY_DIRECTION_MINUS_Y, SECONDARY_DIRECTION_PLUS_Z, SECONDARY_DIRECTION_MINUS_Z, SECONDARY_DIRECTION_CUSTOM };
enum RotationAxis { ROTATION_AXIS_X, ROTATION_AXIS_Y, ROTATION_AXIS_Z, ROTATION_AXIS_ALL, ROTATION_AXIS_CUSTOM };
enum ConstraintType {
	CONSTRAINT_AIM, CONSTRAINT_CONVERT_TRANSFORM, CONSTRAINT_COPY_TRANSFORM, CONSTRAINT_BONE_TARGET, CONSTRAINT_LIMIT_ANGULAR_VELOCITY, CONSTRAINT_TWIST_DISPERSER,
	TYPE_AIM = CONSTRAINT_AIM, TYPE_CONVERT_TRANSFORM = CONSTRAINT_CONVERT_TRANSFORM, TYPE_COPY_TRANSFORM = CONSTRAINT_COPY_TRANSFORM,
	TYPE_BONE_TARGET = CONSTRAINT_BONE_TARGET, TYPE_LIMIT_ANGULAR_VELOCITY = CONSTRAINT_LIMIT_ANGULAR_VELOCITY, TYPE_TWIST_DISPERSER = CONSTRAINT_TWIST_DISPERSER,
};
enum ReferenceType { REFERENCE_TYPE_BONE, REFERENCE_TYPE_NODE };
enum TransformMode { TRANSFORM_MODE_POSITION, TRANSFORM_MODE_ROTATION, TRANSFORM_MODE_SCALE };
enum TransformFlag { TRANSFORM_FLAG_POSITION = 1, TRANSFORM_FLAG_ROTATION = 2, TRANSFORM_FLAG_SCALE = 4, TRANSFORM_FLAG_ALL = 7 };
enum AxisFlag { AXIS_FLAG_X = 1, AXIS_FLAG_Y = 2, AXIS_FLAG_Z = 4, AXIS_FLAG_ALL = 7 };
enum DisperseMode { DISPERSE_MODE_EVEN, DISPERSE_MODE_WEIGHTED, DISPERSE_MODE_CUSTOM };
enum OriginFrom { ORIGIN_FROM_SELF, ORIGIN_FROM_SPECIFIC_BONE, ORIGIN_FROM_EXTERNAL_NODE };
enum CenterFrom { CENTER_FROM_WORLD_ORIGIN, CENTER_FROM_NODE, CENTER_FROM_BONE };
enum SolverType { SOLVER_TWO_BONE, SOLVER_SPLINE, SOLVER_CCD, SOLVER_FABRIK, SOLVER_JACOBIAN };
enum TargetMode { TARGET_BODY, TARGET_HAND };
enum BodyUpdate { BODY_UPDATE_UPPER_BODY = 1, BODY_UPDATE_LOWER_BODY = 2, BODY_UPDATE_HANDS = 4 };
enum BoneUpdate { BONE_UPDATE_FULL, BONE_UPDATE_ROTATION_ONLY, BONE_UPDATE_MAX };

using BoneJoint = Pair<String, int>;
using DisperseJointSetting = Pair<BoneJoint, Pair<Pair<double, double>, Vector3>>;
using BoneRot = Pair<int, Quaternion>;
using ConstraintSetting = FlatTuple<float, String, int, ReferenceType, String, int, NodePath, bool, bool, BoneAxis, bool, Vector3::Axis, bool, TransformMode, Vector3::Axis, float, float, TransformMode, Vector3::Axis, float, float, uint32_t, uint32_t, uint32_t, BoneJoint, BoneJoint, bool, DisperseMode, bool, Quaternion, LocalVector<DisperseJointSetting>, bool, BoneDirection, float, Ref<Curve>>;
using SpringBone3DJointSetting = FlatTuple<String, int, RotationAxis, Vector3, float, float, float, float, Vector3>;
using SpringBone3DSetting = FlatTuple<bool, String, int, String, int, bool, BoneDirection, float, CenterFrom, NodePath, String, int, bool, float, Ref<Curve>, float, Ref<Curve>, float, Ref<Curve>, float, Ref<Curve>, Vector3, RotationAxis, Vector3, LocalVector<SpringBone3DJointSetting*>, bool, LocalVector<NodePath>, LocalVector<NodePath>, bool, Transform3D, Transform3D>;
using IKModifier3DSolverInfo = FlatTuple<Quaternion, Quaternion, Quaternion, Quaternion, Vector3, Vector3, float>;
using JointSetting = Pair<RotationAxis, Vector3>;
} // namespace SkeletonModifier3DEnums

struct SkeletonModifier3DState
{
	SkeletonModifier3DEnums::ModifierKind kind = SkeletonModifier3DEnums::MODIFIER_BASE;
	bool active = true;
	real_t influence = 1.0;
};

struct BoneConstraint3DState
{
	SkeletonModifier3DEnums::ConstraintType constraint_type = SkeletonModifier3DEnums::CONSTRAINT_COPY_TRANSFORM;
	LocalVector<SkeletonModifier3DEnums::ConstraintSetting> settings;
	String target_bone_name;
	int target_bone = -1;
	bool exclude = false;
	double max_angular_velocity = Math::TAU;
	LocalVector<SkeletonModifier3DEnums::BoneJoint> velocity_joints;
	LocalVector<SkeletonModifier3DEnums::BoneRot> velocity_bones;
	bool velocity_joints_dirty = false;
	bool velocity_init_needed = true;
	bool mutable_bone_axes = true;
};

struct PhysicalBoneSimulator3DState
{
	bool simulating = false;
#ifndef DISABLE_DEPRECATED
	bool is_compat = false;
#endif
};

struct LookAtModifier3DState;
struct RetargetModifier3DState;
struct SpringBoneSimulator3DState;
struct IKChainSetting;
struct IKModifier3DState;
struct XRBodyModifier3DState;

class SkeletonModifier3D : public Node3D
{
	void rebind();

public:
	using ModifierKind = SkeletonModifier3DEnums::ModifierKind;
	static constexpr ModifierKind MODIFIER_BASE = SkeletonModifier3DEnums::MODIFIER_BASE;
	static constexpr ModifierKind MODIFIER_BONE_CONSTRAINT = SkeletonModifier3DEnums::MODIFIER_BONE_CONSTRAINT;
	static constexpr ModifierKind MODIFIER_PHYSICAL_BONE_SIMULATOR = SkeletonModifier3DEnums::MODIFIER_PHYSICAL_BONE_SIMULATOR;
	static constexpr ModifierKind MODIFIER_LOOK_AT = SkeletonModifier3DEnums::MODIFIER_LOOK_AT;
	static constexpr ModifierKind MODIFIER_RETARGET = SkeletonModifier3DEnums::MODIFIER_RETARGET;
	static constexpr ModifierKind MODIFIER_SPRING_BONE_SIMULATOR = SkeletonModifier3DEnums::MODIFIER_SPRING_BONE_SIMULATOR;
	static constexpr ModifierKind MODIFIER_IK = SkeletonModifier3DEnums::MODIFIER_IK;
	static constexpr ModifierKind MODIFIER_XR_BODY = SkeletonModifier3DEnums::MODIFIER_XR_BODY;

	using BoneAxis = SkeletonModifier3DEnums::BoneAxis;
	static constexpr BoneAxis BONE_AXIS_PLUS_X = SkeletonModifier3DEnums::BONE_AXIS_PLUS_X;
	static constexpr BoneAxis BONE_AXIS_MINUS_X = SkeletonModifier3DEnums::BONE_AXIS_MINUS_X;
	static constexpr BoneAxis BONE_AXIS_PLUS_Y = SkeletonModifier3DEnums::BONE_AXIS_PLUS_Y;
	static constexpr BoneAxis BONE_AXIS_MINUS_Y = SkeletonModifier3DEnums::BONE_AXIS_MINUS_Y;
	static constexpr BoneAxis BONE_AXIS_PLUS_Z = SkeletonModifier3DEnums::BONE_AXIS_PLUS_Z;
	static constexpr BoneAxis BONE_AXIS_MINUS_Z = SkeletonModifier3DEnums::BONE_AXIS_MINUS_Z;
	static String get_hint_bone_axis() { return "+X,-X,+Y,-Y,+Z,-Z"; }

	using BoneDirection = SkeletonModifier3DEnums::BoneDirection;
	static constexpr BoneDirection BONE_DIRECTION_PLUS_X = SkeletonModifier3DEnums::BONE_DIRECTION_PLUS_X;
	static constexpr BoneDirection BONE_DIRECTION_MINUS_X = SkeletonModifier3DEnums::BONE_DIRECTION_MINUS_X;
	static constexpr BoneDirection BONE_DIRECTION_PLUS_Y = SkeletonModifier3DEnums::BONE_DIRECTION_PLUS_Y;
	static constexpr BoneDirection BONE_DIRECTION_MINUS_Y = SkeletonModifier3DEnums::BONE_DIRECTION_MINUS_Y;
	static constexpr BoneDirection BONE_DIRECTION_PLUS_Z = SkeletonModifier3DEnums::BONE_DIRECTION_PLUS_Z;
	static constexpr BoneDirection BONE_DIRECTION_MINUS_Z = SkeletonModifier3DEnums::BONE_DIRECTION_MINUS_Z;
	static constexpr BoneDirection BONE_DIRECTION_FROM_PARENT = SkeletonModifier3DEnums::BONE_DIRECTION_FROM_PARENT;
	static String get_hint_bone_direction() { return "+X,-X,+Y,-Y,+Z,-Z,FromParent"; }

	using SecondaryDirection = SkeletonModifier3DEnums::SecondaryDirection;
	static constexpr SecondaryDirection SECONDARY_DIRECTION_NONE = SkeletonModifier3DEnums::SECONDARY_DIRECTION_NONE;
	static constexpr SecondaryDirection SECONDARY_DIRECTION_PLUS_X = SkeletonModifier3DEnums::SECONDARY_DIRECTION_PLUS_X;
	static constexpr SecondaryDirection SECONDARY_DIRECTION_MINUS_X = SkeletonModifier3DEnums::SECONDARY_DIRECTION_MINUS_X;
	static constexpr SecondaryDirection SECONDARY_DIRECTION_PLUS_Y = SkeletonModifier3DEnums::SECONDARY_DIRECTION_PLUS_Y;
	static constexpr SecondaryDirection SECONDARY_DIRECTION_MINUS_Y = SkeletonModifier3DEnums::SECONDARY_DIRECTION_MINUS_Y;
	static constexpr SecondaryDirection SECONDARY_DIRECTION_PLUS_Z = SkeletonModifier3DEnums::SECONDARY_DIRECTION_PLUS_Z;
	static constexpr SecondaryDirection SECONDARY_DIRECTION_MINUS_Z = SkeletonModifier3DEnums::SECONDARY_DIRECTION_MINUS_Z;
	static constexpr SecondaryDirection SECONDARY_DIRECTION_CUSTOM = SkeletonModifier3DEnums::SECONDARY_DIRECTION_CUSTOM;
	static String get_hint_secondary_direction() { return "None,+X,-X,+Y,-Y,+Z,-Z,Custom"; }

	using RotationAxis = SkeletonModifier3DEnums::RotationAxis;
	static constexpr RotationAxis ROTATION_AXIS_X = SkeletonModifier3DEnums::ROTATION_AXIS_X;
	static constexpr RotationAxis ROTATION_AXIS_Y = SkeletonModifier3DEnums::ROTATION_AXIS_Y;
	static constexpr RotationAxis ROTATION_AXIS_Z = SkeletonModifier3DEnums::ROTATION_AXIS_Z;
	static constexpr RotationAxis ROTATION_AXIS_ALL = SkeletonModifier3DEnums::ROTATION_AXIS_ALL;
	static constexpr RotationAxis ROTATION_AXIS_CUSTOM = SkeletonModifier3DEnums::ROTATION_AXIS_CUSTOM;
	static String get_hint_rotation_axis() { return "X,Y,Z,All,Custom"; }

	using ConstraintType = SkeletonModifier3DEnums::ConstraintType;
	static constexpr ConstraintType CONSTRAINT_AIM = SkeletonModifier3DEnums::CONSTRAINT_AIM;
	static constexpr ConstraintType CONSTRAINT_CONVERT_TRANSFORM = SkeletonModifier3DEnums::CONSTRAINT_CONVERT_TRANSFORM;
	static constexpr ConstraintType CONSTRAINT_COPY_TRANSFORM = SkeletonModifier3DEnums::CONSTRAINT_COPY_TRANSFORM;
	static constexpr ConstraintType CONSTRAINT_BONE_TARGET = SkeletonModifier3DEnums::CONSTRAINT_BONE_TARGET;
	static constexpr ConstraintType CONSTRAINT_LIMIT_ANGULAR_VELOCITY = SkeletonModifier3DEnums::CONSTRAINT_LIMIT_ANGULAR_VELOCITY;
	static constexpr ConstraintType CONSTRAINT_TWIST_DISPERSER = SkeletonModifier3DEnums::CONSTRAINT_TWIST_DISPERSER;
	static constexpr ConstraintType TYPE_AIM = CONSTRAINT_AIM;
	static constexpr ConstraintType TYPE_CONVERT_TRANSFORM = CONSTRAINT_CONVERT_TRANSFORM;
	static constexpr ConstraintType TYPE_COPY_TRANSFORM = CONSTRAINT_COPY_TRANSFORM;
	static constexpr ConstraintType TYPE_BONE_TARGET = CONSTRAINT_BONE_TARGET;
	static constexpr ConstraintType TYPE_LIMIT_ANGULAR_VELOCITY = CONSTRAINT_LIMIT_ANGULAR_VELOCITY;
	static constexpr ConstraintType TYPE_TWIST_DISPERSER = CONSTRAINT_TWIST_DISPERSER;

	using ReferenceType = SkeletonModifier3DEnums::ReferenceType;
	static constexpr ReferenceType REFERENCE_TYPE_BONE = SkeletonModifier3DEnums::REFERENCE_TYPE_BONE;
	static constexpr ReferenceType REFERENCE_TYPE_NODE = SkeletonModifier3DEnums::REFERENCE_TYPE_NODE;

	using TransformMode = SkeletonModifier3DEnums::TransformMode;
	static constexpr TransformMode TRANSFORM_MODE_POSITION = SkeletonModifier3DEnums::TRANSFORM_MODE_POSITION;
	static constexpr TransformMode TRANSFORM_MODE_ROTATION = SkeletonModifier3DEnums::TRANSFORM_MODE_ROTATION;
	static constexpr TransformMode TRANSFORM_MODE_SCALE = SkeletonModifier3DEnums::TRANSFORM_MODE_SCALE;

	using TransformFlag = SkeletonModifier3DEnums::TransformFlag;
	static constexpr TransformFlag TRANSFORM_FLAG_POSITION = SkeletonModifier3DEnums::TRANSFORM_FLAG_POSITION;
	static constexpr TransformFlag TRANSFORM_FLAG_ROTATION = SkeletonModifier3DEnums::TRANSFORM_FLAG_ROTATION;
	static constexpr TransformFlag TRANSFORM_FLAG_SCALE = SkeletonModifier3DEnums::TRANSFORM_FLAG_SCALE;
	static constexpr TransformFlag TRANSFORM_FLAG_ALL = SkeletonModifier3DEnums::TRANSFORM_FLAG_ALL;

	using AxisFlag = SkeletonModifier3DEnums::AxisFlag;
	static constexpr AxisFlag AXIS_FLAG_X = SkeletonModifier3DEnums::AXIS_FLAG_X;
	static constexpr AxisFlag AXIS_FLAG_Y = SkeletonModifier3DEnums::AXIS_FLAG_Y;
	static constexpr AxisFlag AXIS_FLAG_Z = SkeletonModifier3DEnums::AXIS_FLAG_Z;
	static constexpr AxisFlag AXIS_FLAG_ALL = SkeletonModifier3DEnums::AXIS_FLAG_ALL;

	using DisperseMode = SkeletonModifier3DEnums::DisperseMode;
	static constexpr DisperseMode DISPERSE_MODE_EVEN = SkeletonModifier3DEnums::DISPERSE_MODE_EVEN;
	static constexpr DisperseMode DISPERSE_MODE_WEIGHTED = SkeletonModifier3DEnums::DISPERSE_MODE_WEIGHTED;
	static constexpr DisperseMode DISPERSE_MODE_CUSTOM = SkeletonModifier3DEnums::DISPERSE_MODE_CUSTOM;

	using OriginFrom = SkeletonModifier3DEnums::OriginFrom;
	static constexpr OriginFrom ORIGIN_FROM_SELF = SkeletonModifier3DEnums::ORIGIN_FROM_SELF;
	static constexpr OriginFrom ORIGIN_FROM_SPECIFIC_BONE = SkeletonModifier3DEnums::ORIGIN_FROM_SPECIFIC_BONE;
	static constexpr OriginFrom ORIGIN_FROM_EXTERNAL_NODE = SkeletonModifier3DEnums::ORIGIN_FROM_EXTERNAL_NODE;

	using CenterFrom = SkeletonModifier3DEnums::CenterFrom;
	static constexpr CenterFrom CENTER_FROM_WORLD_ORIGIN = SkeletonModifier3DEnums::CENTER_FROM_WORLD_ORIGIN;
	static constexpr CenterFrom CENTER_FROM_NODE = SkeletonModifier3DEnums::CENTER_FROM_NODE;
	static constexpr CenterFrom CENTER_FROM_BONE = SkeletonModifier3DEnums::CENTER_FROM_BONE;

	using SolverType = SkeletonModifier3DEnums::SolverType;
	static constexpr SolverType SOLVER_TWO_BONE = SkeletonModifier3DEnums::SOLVER_TWO_BONE;
	static constexpr SolverType SOLVER_SPLINE = SkeletonModifier3DEnums::SOLVER_SPLINE;
	static constexpr SolverType SOLVER_CCD = SkeletonModifier3DEnums::SOLVER_CCD;
	static constexpr SolverType SOLVER_FABRIK = SkeletonModifier3DEnums::SOLVER_FABRIK;
	static constexpr SolverType SOLVER_JACOBIAN = SkeletonModifier3DEnums::SOLVER_JACOBIAN;

	using TargetMode = SkeletonModifier3DEnums::TargetMode;
	static constexpr TargetMode TARGET_BODY = SkeletonModifier3DEnums::TARGET_BODY;
	static constexpr TargetMode TARGET_HAND = SkeletonModifier3DEnums::TARGET_HAND;

	using BodyUpdate = SkeletonModifier3DEnums::BodyUpdate;
	static constexpr BodyUpdate BODY_UPDATE_UPPER_BODY = SkeletonModifier3DEnums::BODY_UPDATE_UPPER_BODY;
	static constexpr BodyUpdate BODY_UPDATE_LOWER_BODY = SkeletonModifier3DEnums::BODY_UPDATE_LOWER_BODY;
	static constexpr BodyUpdate BODY_UPDATE_HANDS = SkeletonModifier3DEnums::BODY_UPDATE_HANDS;

	using BoneUpdate = SkeletonModifier3DEnums::BoneUpdate;
	static constexpr BoneUpdate BONE_UPDATE_FULL = SkeletonModifier3DEnums::BONE_UPDATE_FULL;
	static constexpr BoneUpdate BONE_UPDATE_ROTATION_ONLY = SkeletonModifier3DEnums::BONE_UPDATE_ROTATION_ONLY;
	static constexpr BoneUpdate BONE_UPDATE_MAX = SkeletonModifier3DEnums::BONE_UPDATE_MAX;

	using BoneJoint = SkeletonModifier3DEnums::BoneJoint;
	using DisperseJointSetting = SkeletonModifier3DEnums::DisperseJointSetting;
	using BoneRot = SkeletonModifier3DEnums::BoneRot;
	using ConstraintSetting = SkeletonModifier3DEnums::ConstraintSetting;
	using SpringBone3DJointSetting = SkeletonModifier3DEnums::SpringBone3DJointSetting;
	using SpringBone3DSetting = SkeletonModifier3DEnums::SpringBone3DSetting;
	using IKModifier3DSolverInfo = SkeletonModifier3DEnums::IKModifier3DSolverInfo;
	using JointSetting = SkeletonModifier3DEnums::JointSetting;
	using ChainSetting = IKChainSetting;
	using JointData = Pair<int, int>;

	static inline ConstraintSetting make_constraint_setting() {
		return ConstraintSetting(1.0f, String(), -1, REFERENCE_TYPE_BONE, String(), -1, NodePath(), true, false, BONE_AXIS_PLUS_Y, false, Vector3::AXIS_X, true, TRANSFORM_MODE_POSITION, Vector3::AXIS_X, 0.0f, 0.0f, TRANSFORM_MODE_POSITION, Vector3::AXIS_X, 0.0f, 0.0f, TRANSFORM_FLAG_ALL, AXIS_FLAG_ALL, 0, BoneJoint(String(), -1), BoneJoint(String(), -1), false, DISPERSE_MODE_EVEN, true, Quaternion(), LocalVector<DisperseJointSetting>(), false, BONE_DIRECTION_FROM_PARENT, 0.5f, Ref<Curve>());
	}
	static inline bool _cs_is_relative_effective(const ConstraintSetting &p_s, ConstraintType p_type) {
		if (p_type != CONSTRAINT_AIM && tuple_get<3>(p_s) == REFERENCE_TYPE_NODE) {
			return false;
		}
		return tuple_get<7>(p_s);
	}
	static inline SpringBone3DJointSetting make_joint_setting() {
		return SpringBone3DJointSetting(String(), -1, ROTATION_AXIS_ALL, Vector3(1, 0, 0), 0.1f, 1.0f, 0.0f, 0.0f, Vector3(0, -1, 0));
	}
	static inline Vector3 _joint_get_rotation_axis_vector(const SpringBone3DJointSetting& p_j) {
		switch (tuple_get<2>(p_j)) {
		case ROTATION_AXIS_X: return Vector3(1, 0, 0);
		case ROTATION_AXIS_Y: return Vector3(0, 1, 0);
		case ROTATION_AXIS_Z: return Vector3(0, 0, 1);
		case ROTATION_AXIS_ALL: return Vector3(0, 0, 0);
		case ROTATION_AXIS_CUSTOM: return tuple_get<3>(p_j);
		}
		return Vector3();
	}
	static Vector3 _js_get_rotation_axis_vector(const JointSetting &p_js);
	static Vector3 _js_get_projected_rotation(const JointSetting &p_js, const Quaternion &p_offset, const Vector3 &p_vector);

private:
	SkeletonModifier3DState mod;
	mutable BoneConstraint3DState* bc_state = nullptr;
	mutable PhysicalBoneSimulator3DState* pbs_state = nullptr;
	mutable LookAtModifier3DState* la_state = nullptr;
	mutable RetargetModifier3DState* rt_state = nullptr;
	mutable SpringBoneSimulator3DState* sb_state = nullptr;
	mutable IKModifier3DState* ik_state = nullptr;
	mutable XRBodyModifier3DState* xr_state = nullptr;

	BoneConstraint3DState* _ensure_bone_constraint_state() const;
	PhysicalBoneSimulator3DState* _ensure_physical_bone_state() const;
	LookAtModifier3DState* _ensure_look_at_state() const;
	RetargetModifier3DState* _ensure_retarget_state() const;
	SpringBoneSimulator3DState* _ensure_spring_bone_state() const;
	IKModifier3DState* _ensure_ik_state() const;
	XRBodyModifier3DState* _ensure_xr_body_state() const;
	void _ik_cleanup();
	void _xr_cleanup();

	// Per-kind lifecycle & overlapped dispatch targets
	void _bc_notification(int p_what);
	void _rt_notification(int p_what);
	void _sb_notification(int p_what);
	void _ik_notification(int p_what);
	void _xr_notification(int p_what);

	void _bc_skeleton_changed(Skeleton3D* p_old, Skeleton3D* p_new);
	void _pbs_skeleton_changed(Skeleton3D* p_old, Skeleton3D* p_new);
	void _rt_skeleton_changed(Skeleton3D* p_old, Skeleton3D* p_new);
	void _sb_skeleton_changed(Skeleton3D* p_old, Skeleton3D* p_new);
	void _ik_skeleton_changed(Skeleton3D* p_old, Skeleton3D* p_new);
	void _xr_skeleton_changed(Skeleton3D* p_old, Skeleton3D* p_new);

	void _bc_validate_bone_names();
	void _sb_validate_bone_names();
	void _ik_validate_bone_names();

	void _bc_set_active(bool p_active);
	void _pbs_set_active(bool p_active);
	void _rt_set_active(bool p_active);

	void _bc_process_modification(double p_delta);
	void _la_process_modification(double p_delta);
	void _rt_process_modification(double p_delta);
	void _sb_process_modification(double p_delta);
	void _ik_process_modification(double p_delta);
	void _xr_process_modification(double p_delta);

	PackedStringArray _bc_get_configuration_warnings() const;
	PackedStringArray _la_get_configuration_warnings() const;
	PackedStringArray _rt_get_configuration_warnings() const;
	PackedStringArray _ik_get_configuration_warnings() const;
	PackedStringArray _xr_get_configuration_warnings() const;

	// Per-kind overlapped property helpers
	void _bc_set_setting_count(int p_count); int _bc_get_setting_count() const; void _bc_clear_settings();
	void _sb_set_setting_count(int p_count); int _sb_get_setting_count() const; void _sb_clear_settings();
	void _ik_set_setting_count(int p_count); int _ik_get_setting_count() const; void _ik_clear_settings();

	void _bc_set_mutable_bone_axes(bool p_enabled); bool _bc_are_bone_axes_mutable() const;
	void _sb_set_mutable_bone_axes(bool p_enabled); bool _sb_are_bone_axes_mutable() const;
	void _ik_set_mutable_bone_axes(bool p_enabled); bool _ik_are_bone_axes_mutable() const;

	void _bc_set_root_bone_name(int p_index, const String& p_bone_name); String _bc_get_root_bone_name(int p_index) const;
	void _bc_set_root_bone(int p_index, int p_bone); int _bc_get_root_bone(int p_index) const;
	String _sb_get_root_bone_name(int p_index) const; int _sb_get_root_bone(int p_index) const;
	void _ik_set_root_bone_name(int p_index, const String& p_bone_name); String _ik_get_root_bone_name(int p_index) const;
	void _ik_set_root_bone(int p_index, int p_bone); int _ik_get_root_bone(int p_index) const;

	void _bc_set_end_bone_name(int p_index, const String& p_bone_name); String _bc_get_end_bone_name(int p_index) const;
	void _bc_set_end_bone(int p_index, int p_bone); int _bc_get_end_bone(int p_index) const;
	String _sb_get_end_bone_name(int p_index) const; void _sb_set_end_bone(int p_index, int p_bone); int _sb_get_end_bone(int p_index) const;
	void _ik_set_end_bone_name(int p_index, const String& p_bone_name); String _ik_get_end_bone_name(int p_index) const;
	void _ik_set_end_bone(int p_index, int p_bone); int _ik_get_end_bone(int p_index) const;

	void _bc_set_extend_end_bone(int p_index, bool p_enabled); bool _bc_is_end_bone_extended(int p_index) const;
	void _sb_set_extend_end_bone(int p_index, bool p_enabled); bool _sb_is_end_bone_extended(int p_index) const;
	void _ik_set_extend_end_bone(int p_index, bool p_enabled); bool _ik_is_end_bone_extended(int p_index) const;

	void _bc_set_end_bone_direction(int p_index, BoneDirection p_dir); BoneDirection _bc_get_end_bone_direction(int p_index) const;
	void _sb_set_end_bone_direction(int p_index, BoneDirection p_dir); BoneDirection _sb_get_end_bone_direction(int p_index) const;
	void _ik_set_end_bone_direction(int p_index, BoneDirection p_dir); BoneDirection _ik_get_end_bone_direction(int p_index) const;

	void _sb_set_end_bone_length(int p_index, float p_length); float _sb_get_end_bone_length(int p_index) const;
	void _ik_set_end_bone_length(int p_index, float p_length); float _ik_get_end_bone_length(int p_index) const;

	String _bc_get_joint_bone_name(int p_index, int p_joint) const; int _bc_get_joint_bone(int p_index, int p_joint) const;
	void _bc_set_joint_count(int p_index, int p_count); int _bc_get_joint_count(int p_index) const;
	String _sb_get_joint_bone_name(int p_index, int p_joint) const; int _sb_get_joint_bone(int p_index, int p_joint) const;
	int _sb_get_joint_count(int p_index) const;
	String _ik_get_joint_bone_name(int p_index, int p_joint) const; int _ik_get_joint_bone(int p_index, int p_joint) const;
	void _ik_set_joint_count(int p_index, int p_count); int _ik_get_joint_count(int p_index) const;

	void _sb_set_joint_rotation_axis(int p_index, int p_joint, RotationAxis p_axis);
	RotationAxis _sb_get_joint_rotation_axis(int p_index, int p_joint) const;
	Vector3 _sb_get_joint_rotation_axis_vector(int p_index, int p_joint) const;
	void _ik_set_joint_rotation_axis(int p_index, int p_joint, RotationAxis p_axis);
	RotationAxis _ik_get_joint_rotation_axis(int p_index, int p_joint) const;
	Vector3 _ik_get_joint_rotation_axis_vector(int p_index, int p_joint) const;

	String _bc_get_bone_name() const; int _bc_get_bone() const;
	String _la_get_bone_name() const; int _la_get_bone() const;

	// BoneConstraint3D internal helpers
	void _process_aim(int p_index, Skeleton3D *p_skeleton, int p_apply_bone, const Vector3 &p_target, float p_amount);
	void _process_convert(int p_index, Skeleton3D *p_skeleton, int p_apply_bone, const Transform3D &p_destination, float p_amount);
	void _process_copy(int p_index, Skeleton3D *p_skeleton, int p_apply_bone, const Transform3D &p_destination, float p_amount);
	void _process_bone_target(Skeleton3D *p_skeleton);
	void _process_limit_angular_velocity(Skeleton3D *p_skeleton, double p_delta);
	void _process_twist_disperser(Skeleton3D *p_skeleton);
	void _make_velocity_joints_dirty();
	void _update_velocity_joints();
	bool _is_velocity_joint_contained(int p_bone) const;
	void _make_all_twist_joints_dirty();
	void _make_twist_joints_dirty(int p_index);
	void _update_twist_joints(int p_index);
	void _update_twist_curve(int p_index);

	// PhysicalBoneSimulator3D internal helpers
	void _bone_pose_updated(Skeleton3D *skeleton, int p_bone_id);

	// LookAtModifier3D internal helpers
	float remap_damped(float p_from, float p_to, float p_damp_threshold, float p_value) const;
	double get_bspline_y(const Vector2& p_from, const Vector2& p_control, const Vector2& p_to, double p_x) const;
	bool is_intersecting_axis(const Vector3& p_prev, const Vector3& p_current, Vector3::Axis p_flipping_axis, Vector3::Axis p_check_axis, bool p_check_plane = false) const;
	Transform3D look_at_with_axes(const Transform3D& p_rest);
	void init_transition();

	// RetargetModifier3D internal helpers
	void _update_child_skeletons();
	void _reset_child_skeleton_poses();
	void _reset_child_skeletons();
	void _retarget_global_pose();
	void _retarget_pose();
	void _profile_changed(Ref<SkeletonProfile> p_old, Ref<SkeletonProfile> p_new);

	// SpringBoneSimulator3D internal helpers
	void _find_collisions();
	void _process_collisions();
	void _make_collisions_dirty();
	void _init_joints(Skeleton3D* p_skeleton, SpringBone3DSetting* p_setting);
	void _make_joints_dirty(int p_index, bool p_reset = false);

	// IKModifier3D internal helpers
#ifdef TOOLS_ENABLED
	void _sb_make_gizmo_dirty();
	void _ik_make_gizmo_dirty();
	void _make_gizmo_dirty();
	void _update_mutable_info();
#endif
	void _make_all_joints_dirty();
	void _init_joints(Skeleton3D *p_skeleton, int p_index);
	void _update_joints(int p_index);
	void _clear_joints(int p_index);
	void _make_simulation_dirty(int p_index);
	void _update_bone_axis(Skeleton3D *p_skeleton, int p_index);
	void _validate_axes(Skeleton3D *p_skeleton) const;
	void _validate_axis(Skeleton3D *p_skeleton, int p_index, int p_joint) const;
	void _validate_pole_directions(Skeleton3D *p_skeleton) const;
	void _validate_pole_direction(Skeleton3D *p_skeleton, int p_index) const;
	Transform3D _get_two_bone_global_rest(Skeleton3D *p_skeleton, int p_bone, int p_root) const;
	void _process_ik(Skeleton3D *p_skeleton, double p_delta);
	void _process_iterate_joints(double p_delta, Skeleton3D *p_skeleton, ChainSetting *p_setting, const Vector3 &p_destination);
	void _solve_ccd_iteration(Skeleton3D *p_skeleton, ChainSetting *p_setting, const Vector3 &p_destination);
	void _solve_fabrik_iteration(Skeleton3D *p_skeleton, ChainSetting *p_setting, const Vector3 &p_destination);
	void _solve_jacobian_iteration(Skeleton3D *p_skeleton, ChainSetting *p_setting, const Vector3 &p_destination);
	void _process_spline_joints(double p_delta, Skeleton3D *p_skeleton, ChainSetting *p_setting, Ref<Curve3D> p_curve, const Transform3D &p_curve_space);
	void _process_two_bone_joints(double p_delta, Skeleton3D *p_skeleton, ChainSetting *p_setting, const Vector3 &p_destination, const Vector3 &p_pole_destination);

	// XRBodyModifier3D internal helpers
	void _get_joint_data();
	void _get_body_joint_data();
	void _get_hand_joint_data();
	void _process_body_modification(Skeleton3D *p_skeleton);
	void _process_hand_modification(Skeleton3D *p_skeleton);
	void _tracker_changed(const String &p_tracker_name, int p_tracker_type);

protected:
	void _notification(int p_what);
	VOLTAIRE_NOTIFICATION(SkeletonModifier3D, Node3D)

	void _update_skeleton_path();
	void _skeleton_changed(Skeleton3D* p_old, Skeleton3D* p_new);
	void _validate_bone_names();
	void _set_active(bool p_active);
	void _process_modification(double p_delta);
	bool should_check_node_path();

public:
	ModifierKind get_modifier_kind() const { return mod.kind; }
	virtual PackedStringArray get_configuration_warnings() const override;

	Skeleton3D* get_skeleton() const;
	bool has_process() const;
	bool is_active() const;
	void set_influence(real_t p_influence);
	real_t get_influence() const;
	void process_modification(double p_delta);

	static Vector3 get_vector_from_bone_axis(BoneAxis p_axis);
	static Vector3 get_vector_from_axis(Vector3::Axis p_axis);
	static Vector3::Axis get_axis_from_bone_axis(BoneAxis p_axis);
	static Vector3 limit_length(const Vector3& p_origin, const Vector3& p_destination, float p_length);
	static Quaternion get_local_pose_rotation(Skeleton3D* p_skeleton, int p_bone, const Quaternion& p_global_pose_rotation);
	static Quaternion get_from_to_rotation(const Vector3& p_from, const Vector3& p_to, const Quaternion& p_prev_rot);
	static Quaternion get_from_to_rotation_by_axis(const Vector3& p_from, const Vector3& p_to, const Vector3& p_axis);
	static Quaternion get_swing(const Quaternion& p_rotation, const Vector3& p_axis);
	static Vector3 snap_vector_to_plane(const Vector3& p_plane_normal, const Vector3& p_vector);
	static double symmetrize_angle(double p_angle);
	static double get_roll_angle(const Quaternion& p_rotation, const Vector3& p_roll_axis);
	static Vector3 get_projected_normal(const Vector3& p_a, const Vector3& p_b, const Vector3& p_point);
	static Vector3 get_bone_axis(Skeleton3D *p_skeleton, int p_end_bone, BoneDirection p_direction, bool p_mutable_bone_axes);
	static Vector3::Axis get_secondary_rotation_axis(BoneAxis p_forward_axis, Vector3::Axis p_primary_rotation_axis);
	static Vector3 get_basis_vector_from_bone_axis(const Basis& p_basis, BoneAxis p_axis);
	static Vector2 get_projection_vector(const Vector3& p_vector, Vector3::Axis p_axis);

#ifdef TOOLS_ENABLED
	bool is_processed_on_saving() const;
	static Transform3D get_bone_global_rest_mutable(Skeleton3D *p_skeleton, int p_bone);
	Transform3D get_chain_root_global_rest(int p_index) const;
	Vector3 get_bone_vector(int p_index, int p_joint) const;
#endif

	// Shared / dispatched modifier API
	void set_setting_count(int p_count); int get_setting_count() const; void clear_settings();
	void set_mutable_bone_axes(bool p_enabled); bool are_bone_axes_mutable() const;
	void set_root_bone_name(int p_index, const String &p_bone_name); String get_root_bone_name(int p_index) const;
	void set_root_bone(int p_index, int p_bone); int get_root_bone(int p_index) const;
	void set_end_bone_name(int p_index, const String &p_bone_name); String get_end_bone_name(int p_index) const;
	void set_end_bone(int p_index, int p_bone); int get_end_bone(int p_index) const;
	void set_extend_end_bone(int p_index, bool p_enabled); bool is_end_bone_extended(int p_index) const;
	void set_end_bone_direction(int p_index, BoneDirection p_bone_direction); BoneDirection get_end_bone_direction(int p_index) const;
	void set_end_bone_length(int p_index, float p_length); float get_end_bone_length(int p_index) const;
	String get_joint_bone_name(int p_index, int p_joint) const; int get_joint_bone(int p_index, int p_joint) const;
	void set_joint_count(int p_index, int p_count); int get_joint_count(int p_index) const;
	void set_joint_rotation_axis(int p_index, int p_joint, RotationAxis p_axis); RotationAxis get_joint_rotation_axis(int p_index, int p_joint) const;
	void set_joint_rotation_axis_vector(int p_index, int p_joint, const Vector3 &p_vector); Vector3 get_joint_rotation_axis_vector(int p_index, int p_joint) const;
	void set_bone_name(const String &p_bone_name); String get_bone_name() const;
	void set_bone(int p_bone); int get_bone() const;

	// BoneConstraint3D API
	void set_constraint_type(ConstraintType p_type);
	ConstraintType get_constraint_type() const { return _ensure_bone_constraint_state()->constraint_type; }
	void set_amount(int p_index, float p_amount); float get_amount(int p_index) const;
	void set_apply_bone_name(int p_index, const String &p_name); String get_apply_bone_name(int p_index) const;
	void set_apply_bone(int p_index, int p_bone); int get_apply_bone(int p_index) const;
	void set_reference_type(int p_index, ReferenceType p_type); ReferenceType get_reference_type(int p_index) const;
	void set_reference_bone_name(int p_index, const String &p_name); String get_reference_bone_name(int p_index) const;
	void set_reference_bone(int p_index, int p_bone); int get_reference_bone(int p_index) const;
	void set_reference_node(int p_index, const NodePath &p_node); NodePath get_reference_node(int p_index) const;
	void set_relative(int p_index, bool p_enabled); bool is_relative(int p_index) const;
	void set_additive(int p_index, bool p_enabled); bool is_additive(int p_index) const;
	void set_forward_axis(int p_index, BoneAxis p_axis); BoneAxis get_forward_axis(int p_index) const;
	void set_use_euler(int p_index, bool p_enabled); bool is_using_euler(int p_index) const;
	void set_primary_rotation_axis(int p_index, Vector3::Axis p_axis); Vector3::Axis get_primary_rotation_axis(int p_index) const;
	void set_use_secondary_rotation(int p_index, bool p_enabled); bool is_using_secondary_rotation(int p_index) const;
	void set_apply_transform_mode(int p_index, TransformMode p_transform_mode); TransformMode get_apply_transform_mode(int p_index) const;
	void set_apply_axis(int p_index, Vector3::Axis p_axis); Vector3::Axis get_apply_axis(int p_index) const;
	void set_apply_range_min(int p_index, float p_range_min); float get_apply_range_min(int p_index) const;
	void set_apply_range_max(int p_index, float p_range_max); float get_apply_range_max(int p_index) const;
	void set_reference_transform_mode(int p_index, TransformMode p_transform_mode); TransformMode get_reference_transform_mode(int p_index) const;
	void set_reference_axis(int p_index, Vector3::Axis p_axis); Vector3::Axis get_reference_axis(int p_index) const;
	void set_reference_range_min(int p_index, float p_range_min); float get_reference_range_min(int p_index) const;
	void set_reference_range_max(int p_index, float p_range_max); float get_reference_range_max(int p_index) const;
	void set_copy_flags(int p_index, uint32_t p_copy_flags); uint32_t get_copy_flags(int p_index) const;
	void set_copy_position(int p_index, bool p_enabled); bool is_position_copying(int p_index) const;
	void set_copy_rotation(int p_index, bool p_enabled); bool is_rotation_copying(int p_index) const;
	void set_copy_scale(int p_index, bool p_enabled); bool is_scale_copying(int p_index) const;
	void set_axis_flags(int p_index, uint32_t p_axis_flags); uint32_t get_axis_flags(int p_index) const;
	void set_axis_x_enabled(int p_index, bool p_enabled); bool is_axis_x_enabled(int p_index) const;
	void set_axis_y_enabled(int p_index, bool p_enabled); bool is_axis_y_enabled(int p_index) const;
	void set_axis_z_enabled(int p_index, bool p_enabled); bool is_axis_z_enabled(int p_index) const;
	void set_invert_flags(int p_index, uint32_t p_axis_flags); uint32_t get_invert_flags(int p_index) const;
	void set_axis_x_inverted(int p_index, bool p_enabled); bool is_axis_x_inverted(int p_index) const;
	void set_axis_y_inverted(int p_index, bool p_enabled); bool is_axis_y_inverted(int p_index) const;
	void set_axis_z_inverted(int p_index, bool p_enabled); bool is_axis_z_inverted(int p_index) const;
	void set_chain_count(int p_count); int get_chain_count() const; void clear_chains();
	String get_joint_bone_name(int p_index) const; int get_joint_bone(int p_index) const;
	int get_velocity_joint_count() const;
	void set_max_angular_velocity(double p_angular_velocity); double get_max_angular_velocity() const;
	void set_exclude(bool p_exclude); bool is_exclude() const;
	void reset();
	void set_twist_from_rest(int p_index, bool p_enabled); bool is_twist_from_rest(int p_index) const;
	void set_twist_from(int p_index, const Quaternion &p_from); Quaternion get_twist_from(int p_index) const;
	void set_disperse_mode(int p_index, DisperseMode p_disperse_mode); DisperseMode get_disperse_mode(int p_index) const;
	void set_weight_position(int p_index, float p_position); float get_weight_position(int p_index) const;
	void set_damping_curve(int p_index, const Ref<Curve> &p_damping_curve); Ref<Curve> get_damping_curve(int p_index) const;
	void set_joint_twist_amount(int p_index, int p_joint, float p_amount); float get_joint_twist_amount(int p_index, int p_joint) const;

	// PhysicalBoneSimulator3D API
	bool is_simulating_physics() const;
	int get_bone_count() const;
	Transform3D get_bone_global_pose(int p_bone) const;
	void set_bone_global_pose(int p_bone, const Transform3D &p_pose);
	PhysicsBody3D *get_physical_bone(int p_bone);
	PhysicsBody3D *get_physical_bone_parent(int p_bone);
	void physical_bones_stop_simulation();
	void physical_bones_start_simulation_on(const TypedArray<String> &p_bones);
	void physical_bones_add_collision_exception(RID p_exception);
	void physical_bones_remove_collision_exception(RID p_exception);

	// LookAtModifier3D API
	BoneAxis get_forward_axis() const;
	Vector3::Axis get_primary_rotation_axis() const;
	void set_use_secondary_rotation(bool p_enabled); bool is_using_secondary_rotation() const;
	void set_relative(bool p_enabled); bool is_relative() const;
	void set_origin_from(OriginFrom p_origin_from); OriginFrom get_origin_from() const;
	String get_origin_bone_name() const; int get_origin_bone() const;
	void set_origin_external_node(const NodePath& p_external_node); NodePath get_origin_external_node() const;
	void set_origin_offset(const Vector3& p_offset); Vector3 get_origin_offset() const;
	void set_origin_safe_margin(float p_margin); float get_origin_safe_margin() const;
	void set_target_node(const NodePath& p_target_node); NodePath get_target_node() const;
	void set_duration(float p_duration); float get_duration() const;
	void set_transition_type(Tween::TransitionType p_transition_type); Tween::TransitionType get_transition_type() const;
	void set_ease_type(Tween::EaseType p_ease_type); Tween::EaseType get_ease_type() const;
	void set_use_angle_limitation(bool p_enabled); bool is_using_angle_limitation() const;
	void set_symmetry_limitation(bool p_enabled); bool is_limitation_symmetry() const;
	void set_primary_limit_angle(float p_angle); float get_primary_limit_angle() const;
	void set_primary_damp_threshold(float p_power); float get_primary_damp_threshold() const;
	void set_primary_positive_limit_angle(float p_angle); float get_primary_positive_limit_angle() const;
	void set_primary_positive_damp_threshold(float p_power); float get_primary_positive_damp_threshold() const;
	void set_primary_negative_limit_angle(float p_angle); float get_primary_negative_limit_angle() const;
	void set_primary_negative_damp_threshold(float p_power); float get_primary_negative_damp_threshold() const;
	void set_secondary_limit_angle(float p_angle); float get_secondary_limit_angle() const;
	void set_secondary_damp_threshold(float p_power); float get_secondary_damp_threshold() const;
	void set_secondary_positive_limit_angle(float p_angle); float get_secondary_positive_limit_angle() const;
	void set_secondary_positive_damp_threshold(float p_power); float get_secondary_positive_damp_threshold() const;
	void set_secondary_negative_limit_angle(float p_angle); float get_secondary_negative_limit_angle() const;
	void set_secondary_negative_damp_threshold(float p_power); float get_secondary_negative_damp_threshold() const;
	float get_interpolation_remaining() const;
	bool is_interpolating() const;
	bool is_target_within_limitation() const;

	// RetargetModifier3D API
	void set_use_global_pose(bool p_use_global_pose); bool is_using_global_pose() const;
	void set_enable_flags(uint32_t p_enable_flags); uint32_t get_enable_flags() const;
	void set_position_enabled(bool p_enabled); bool is_position_enabled() const;
	void set_rotation_enabled(bool p_enabled); bool is_rotation_enabled() const;
	void set_scale_enabled(bool p_enabled); bool is_scale_enabled() const;
	void set_profile(Ref<SkeletonProfile> p_profile); Ref<SkeletonProfile> get_profile() const;

	// SpringBoneSimulator3D API
	void set_center_from(int p_index, CenterFrom p_center_from); CenterFrom get_center_from(int p_index) const;
	void set_center_node(int p_index, const NodePath& p_node_path); NodePath get_center_node(int p_index) const;
	String get_center_bone_name(int p_index) const; int get_center_bone(int p_index) const;
	void set_rotation_axis(int p_index, RotationAxis p_axis); RotationAxis get_rotation_axis(int p_index) const;
	void set_rotation_axis_vector(int p_index, const Vector3& p_vector); Vector3 get_rotation_axis_vector(int p_index) const;
	void set_radius(int p_index, float p_radius); float get_radius(int p_index) const;
	void set_radius_damping_curve(int p_index, const Ref<Curve>& p_damping_curve); Ref<Curve> get_radius_damping_curve(int p_index) const;
	void set_stiffness(int p_index, float p_stiffness); float get_stiffness(int p_index) const;
	void set_stiffness_damping_curve(int p_index, const Ref<Curve>& p_damping_curve); Ref<Curve> get_stiffness_damping_curve(int p_index) const;
	void set_drag(int p_index, float p_drag); float get_drag(int p_index) const;
	void set_drag_damping_curve(int p_index, const Ref<Curve>& p_damping_curve); Ref<Curve> get_drag_damping_curve(int p_index) const;
	void set_gravity(int p_index, float p_gravity); float get_gravity(int p_index) const;
	void set_gravity_damping_curve(int p_index, const Ref<Curve>& p_damping_curve); Ref<Curve> get_gravity_damping_curve(int p_index) const;
	void set_gravity_direction(int p_index, const Vector3& p_gravity_direction); Vector3 get_gravity_direction(int p_index) const;
	void set_individual_config(int p_index, bool p_enabled); bool is_config_individual(int p_index) const;
	void set_joint_radius(int p_index, int p_joint, float p_radius); float get_joint_radius(int p_index, int p_joint) const;
	void set_joint_stiffness(int p_index, int p_joint, float p_stiffness); float get_joint_stiffness(int p_index, int p_joint) const;
	void set_joint_drag(int p_index, int p_joint, float p_drag); float get_joint_drag(int p_index, int p_joint) const;
	void set_joint_gravity(int p_index, int p_joint, float p_gravity); float get_joint_gravity(int p_index, int p_joint) const;
	void set_joint_gravity_direction(int p_index, int p_joint, const Vector3& p_gravity_direction); Vector3 get_joint_gravity_direction(int p_index, int p_joint) const;
	void set_enable_all_child_collisions(int p_index, bool p_enabled); bool are_all_child_collisions_enabled(int p_index) const;
	void set_exclude_collision_path(int p_index, int p_collision, const NodePath& p_node_path); NodePath get_exclude_collision_path(int p_index, int p_collision) const;
	void set_exclude_collision_count(int p_index, int p_count); int get_exclude_collision_count(int p_index) const; void clear_exclude_collisions(int p_index);
	void set_collision_path(int p_index, int p_collision, const NodePath& p_node_path); NodePath get_collision_path(int p_index, int p_collision) const;
	void set_collision_count(int p_index, int p_count); int get_collision_count(int p_index) const; void clear_collisions(int p_index);
	void set_external_force(const Vector3& p_force); Vector3 get_external_force() const;

	// IKModifier3D API
	void set_solver_type(SolverType p_solver_type); SolverType get_solver_type() const;
	bool is_iterative_solver() const;
	void set_max_iterations(int p_max_iterations); int get_max_iterations() const;
	void set_min_distance(double p_min_distance); double get_min_distance() const;
	void set_angular_delta_limit(double p_angular_delta_limit); double get_angular_delta_limit() const;
	void set_deterministic(bool p_deterministic); bool is_deterministic() const;
	void set_middle_bone_name(int p_index, const String &p_bone_name); String get_middle_bone_name(int p_index) const;
	void set_middle_bone(int p_index, int p_bone); int get_middle_bone(int p_index) const;
	void set_use_virtual_end(int p_index, bool p_enabled); bool is_using_virtual_end(int p_index) const;
	void set_target_node(int p_index, const NodePath &p_target_node); NodePath get_target_node(int p_index) const;
	void set_pole_node(int p_index, const NodePath &p_pole_node); NodePath get_pole_node(int p_index) const;
	void set_pole_direction(int p_index, SecondaryDirection p_axis); SecondaryDirection get_pole_direction(int p_index) const;
	void set_pole_direction_vector(int p_index, const Vector3 &p_vector); Vector3 get_pole_direction_vector(int p_index) const;
	bool is_valid(int p_index) const;
	void set_path_3d(int p_index, const NodePath &p_path_3d); NodePath get_path_3d(int p_index) const;
	void set_tilt_enabled(int p_index, bool p_enabled); bool is_tilt_enabled(int p_index) const;
	void set_tilt_fade_in(int p_index, int p_size); int get_tilt_fade_in(int p_index) const;
	void set_tilt_fade_out(int p_index, int p_size); int get_tilt_fade_out(int p_index) const;

	// XRBodyModifier3D API
	void set_target_mode(TargetMode p_mode); TargetMode get_target_mode() const;
	void set_tracker_name(const String &p_tracker_name); String get_tracker_name() const;
	void set_body_tracker(const String &p_tracker_name); String get_body_tracker() const;
	void set_hand_tracker(const String &p_tracker_name); String get_hand_tracker() const;
	void set_body_update(uint32_t p_body_update); uint32_t get_body_update() const;
	void set_bone_update(BoneUpdate p_bone_update); BoneUpdate get_bone_update() const;

	SkeletonModifier3D(ModifierKind p_kind = MODIFIER_BASE);
	SkeletonModifier3D(ConstraintType p_type);
	SkeletonModifier3D(SolverType p_solver_type);
	SkeletonModifier3D(TargetMode p_target_mode);
	~SkeletonModifier3D();
};

using BoneConstraint3D = SkeletonModifier3D;
using PhysicalBoneSimulator3D = SkeletonModifier3D;
using LookAtModifier3D = SkeletonModifier3D;
using RetargetModifier3D = SkeletonModifier3D;
using SpringBoneSimulator3D = SkeletonModifier3D;
using IKModifier3D = SkeletonModifier3D;
using XRBodyModifier3D = SkeletonModifier3D;

inline PhysicalBoneSimulator3D* node_as_physical_bone_simulator_3d(Node* p_node) { return (p_node && (p_node->node_type_flags & Node::NODE_FLAG_PHYSICAL_BONE_3D)) ? static_cast<PhysicalBoneSimulator3D*>(p_node) : nullptr; }
inline const PhysicalBoneSimulator3D* node_as_physical_bone_simulator_3d(const Node* p_node) { return (p_node && (p_node->node_type_flags & Node::NODE_FLAG_PHYSICAL_BONE_3D)) ? static_cast<const PhysicalBoneSimulator3D*>(p_node) : nullptr; }
inline SpringBoneSimulator3D* node_as_spring_bone_simulator_3d(Node* p_node) { return (p_node && (p_node->node_type_flags & Node::NODE_FLAG_SPRING_BONE_3D)) ? static_cast<SpringBoneSimulator3D*>(p_node) : nullptr; }
inline const SpringBoneSimulator3D* node_as_spring_bone_simulator_3d(const Node* p_node) { return (p_node && (p_node->node_type_flags & Node::NODE_FLAG_SPRING_BONE_3D)) ? static_cast<const SpringBoneSimulator3D*>(p_node) : nullptr; }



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


public:
	MixerKind get_mixer_kind() const { return mixer_kind; }

	/* ---- Shared AnimationMixer API ---- */
	Error add_animation_library(
		const String& p_name, const Ref<AnimationLibrary>& p_animation_library);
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

inline Skeleton3D* node_as_skeleton_3d(Node* p_node) { return (p_node && (p_node->node_type_flags & Node::NODE_FLAG_SKELETON_3D)) ? static_cast<Skeleton3D*>(p_node) : nullptr; }
inline const Skeleton3D* node_as_skeleton_3d(const Node* p_node) { return (p_node && (p_node->node_type_flags & Node::NODE_FLAG_SKELETON_3D)) ? static_cast<const Skeleton3D*>(p_node) : nullptr; }
inline AnimationMixer* node_as_animation_mixer(Node* p_node) { return (p_node && (p_node->node_type_flags & Node::NODE_FLAG_ANIMATION_MIXER)) ? static_cast<AnimationMixer*>(p_node) : nullptr; }
inline const AnimationMixer* node_as_animation_mixer(const Node* p_node) { return (p_node && (p_node->node_type_flags & Node::NODE_FLAG_ANIMATION_MIXER)) ? static_cast<const AnimationMixer*>(p_node) : nullptr; }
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



using CSGBrushFace = FlatTuple<FixedArray<Vector3, 3>, FixedArray<Vector2, 3>, AABB, bool, bool, int>;
using CSGBrush = Pair<Vector<CSGBrushFace>, Vector<Ref<Material>>>;
inline void csg_brush_regen_face_aabbs(CSGBrush& r_b)
{
	for (int i = 0; i < r_b.first.size(); i++) {
		tuple_get<2>(r_b.first.write[i]) = AABB();
		tuple_get<2>(r_b.first.write[i]).position = tuple_get<0>(r_b.first[i])[0];
		tuple_get<2>(r_b.first.write[i]).expand_to(tuple_get<0>(r_b.first[i])[1]);
		tuple_get<2>(r_b.first.write[i]).expand_to(tuple_get<0>(r_b.first[i])[2]);
	}
}
void csg_brush_build_from_faces(CSGBrush& r_b, const Vector<Vector3>& p_vertices, const Vector<Vector2>& p_uvs,
	const Vector<bool>& p_smooth, const Vector<Ref<Material>>& p_materials,
	const Vector<bool>& p_invert_faces);
void csg_brush_copy_from(CSGBrush& r_b, const CSGBrush& p_brush, const Transform3D& p_xform);

#ifndef PHYSICS_3D_DISABLED

#endif // PHYSICS_3D_DISABLED
class CSGShape3D : public Node3D
{
public:
	enum ShapeType
	{
		SHAPE_COMBINER,
		SHAPE_BOX,
		SHAPE_SPHERE,
		SHAPE_CYLINDER,
		SHAPE_TORUS,
		SHAPE_MESH,
		SHAPE_POLYGON,
	};

	enum Operation
	{
		OPERATION_UNION,
		OPERATION_INTERSECTION,
		OPERATION_SUBTRACTION,
	};

	enum PolygonMode
	{
		POLYGON_MODE_DEPTH,
		POLYGON_MODE_SPIN,
		POLYGON_MODE_PATH,
	};

	enum PathIntervalType
	{
		PATH_INTERVAL_DISTANCE,
		PATH_INTERVAL_SUBDIVIDE,
	};

	enum PathRotation
	{
		PATH_ROTATION_POLYGON,
		PATH_ROTATION_PATH,
		PATH_ROTATION_PATH_FOLLOW,
	};

	RenderInstance3D render_instance;

private:
	ShapeType shape_type = SHAPE_BOX;
	Operation operation = OPERATION_UNION;
	CSGShape3D* parent_shape = nullptr;

	CSGBrush* brush = nullptr;
	AABB node_aabb;

	bool dirty = false;
	bool last_visible = false;
	float snap = 0.001f;

	bool autosmooth = false;
	float smoothing_angle = 50.0f;

#ifndef PHYSICS_3D_DISABLED
	bool use_collision = false;
	uint32_t collision_layer = 1;
	uint32_t collision_mask = 1;
	real_t collision_priority = 1.0;
	Ref<Shape3D> root_collision_shape;
	RID root_collision_body;
	RID root_collision_debug_instance;
	Transform3D debug_shape_old_transform;
#endif // PHYSICS_3D_DISABLED

	bool calculate_tangents = true;
	Ref<ArrayMesh> root_mesh;

	// Shared primitive fields
	bool flip_faces = false;
	bool smooth_faces = true;
	Ref<Material> material;

	// Box / Cylinder / Sphere / Torus parameters
	Vector3 size = Vector3(1, 1, 1);
	float radius = 0.5f;
	float height = 2.0f;
	float inner_radius = 0.5f;
	float outer_radius = 1.0f;
	int radial_segments = 12;
	int rings = 6;
	int sides = 8;
	int ring_sides = 6;
	bool cone = false;

	// Mesh parameters
	Ref<Mesh> mesh;

	// Polygon parameters
	Vector<Vector2> polygon;
	PolygonMode polygon_mode = POLYGON_MODE_DEPTH;
	float depth = 1.0f;
	float spin_degrees = 360.0f;
	int spin_sides = 8;
	NodePath path_node;
	PathIntervalType path_interval_type = PATH_INTERVAL_DISTANCE;
	float path_interval = 1.0f;
	float path_simplify_angle = 0.0f;
	PathRotation path_rotation = PATH_ROTATION_PATH_FOLLOW;
	bool path_rotation_accurate = false;
	bool path_local = false;
	Path3D* path = nullptr;
	bool path_continuous_u = true;
	real_t path_u_distance = 1.0;
	bool path_joined = false;

#ifndef PHYSICS_3D_DISABLED
	void _update_collision_faces();
	bool _is_debug_collision_shape_visible();
	void _update_debug_collision_shape();
	void _clear_debug_collision_shape();
	void _on_transform_changed();
	Vector<Vector3> _get_brush_collision_faces();
#endif // PHYSICS_3D_DISABLED

	CSGBrush* _create_brush_from_arrays(const Vector<Vector3>& p_vertices,
		const Vector<Vector2>& p_uv, const Vector<bool>& p_smooth,
		const Vector<Ref<Material>>& p_materials);
	CSGBrush* _build_brush();
	CSGBrush* _build_box_brush();
	CSGBrush* _build_sphere_brush();
	CSGBrush* _build_cylinder_brush();
	CSGBrush* _build_torus_brush();
	CSGBrush* _build_mesh_brush();
	CSGBrush* _build_polygon_brush();
	CSGBrush* _get_brush();

	void _make_dirty(bool p_parent_removing = false);
	void _path_exited();
	bool _is_editable_3d_polygon() const;
	bool _has_editable_3d_polygon_no_depth() const;

protected:
	void _notification(int p_what);
	VOLTAIRE_NOTIFICATION(CSGShape3D, Node3D)
	virtual void fti_update_servers_xform() override;
	PackedStringArray get_configuration_warnings() const override;

public:
	virtual bool has_render_instance() const override { return true; }
	RID get_instance() const { return render_instance.get_instance(); }
	void set_base(const RID& p_base) { render_instance.set_base(p_base); }
	RID get_base() const { return render_instance.get_base(); }

	void set_shape_type(ShapeType p_type);
	ShapeType get_shape_type() const { return shape_type; }

	void update_shape();

	void set_operation(Operation p_operation);
	Operation get_operation() const;

	Vector<Vector3> get_brush_faces();
	AABB get_aabb() const;

#ifndef PHYSICS_3D_DISABLED
	void set_use_collision(bool p_enable);
	bool is_using_collision() const;

	void set_collision_layer(uint32_t p_layer);
	uint32_t get_collision_layer() const;

	void set_collision_mask(uint32_t p_mask);
	uint32_t get_collision_mask() const;

	void set_collision_layer_value(int p_layer_number, bool p_value);
	bool get_collision_layer_value(int p_layer_number) const;

	void set_collision_mask_value(int p_layer_number, bool p_value);
	bool get_collision_mask_value(int p_layer_number) const;

	RID _get_root_collision_instance() const;

	void set_collision_priority(real_t p_priority);
	real_t get_collision_priority() const;

	void set_autosmooth(bool p_smooth);
	bool is_autosmooth() const;

	void set_smoothing_angle(const float p_angle);
	float get_smoothing_angle() const;
#endif // PHYSICS_3D_DISABLED

#ifndef DISABLE_DEPRECATED
	void set_snap(float p_snap);
	float get_snap() const;
#endif // DISABLE_DEPRECATED

	void set_calculate_tangents(bool p_calculate_tangents);
	bool is_calculating_tangents() const;

	bool is_root_shape() const;

	Ref<ArrayMesh> bake_static_mesh();
#ifndef PHYSICS_3D_DISABLED
	Ref<Shape3D> bake_collision_shape();
#endif // PHYSICS_3D_DISABLED

	Ref<TriangleMesh> generate_triangle_mesh() const;

	// Primitive / Shape parameters
	void set_flip_faces(bool p_invert);
	bool get_flip_faces() const;

	void set_smooth_faces(bool p_smooth_faces);
	bool get_smooth_faces() const;

	void set_material(const Ref<Material>& p_material);
	Ref<Material> get_material() const;

	void set_size(const Vector3& p_size);
	Vector3 get_size() const { return size; }

	void set_radius(float p_radius);
	float get_radius() const { return radius; }

	void set_height(float p_height);
	float get_height() const { return height; }

	void set_inner_radius(float p_radius);
	float get_inner_radius() const { return inner_radius; }

	void set_outer_radius(float p_radius);
	float get_outer_radius() const { return outer_radius; }

	void set_radial_segments(int p_segments);
	int get_radial_segments() const { return radial_segments; }

	void set_rings(int p_rings);
	int get_rings() const { return rings; }

	void set_sides(int p_sides);
	int get_sides() const { return sides; }

	void set_ring_sides(int p_ring_sides);
	int get_ring_sides() const { return ring_sides; }

	void set_cone(bool p_cone);
	bool is_cone() const { return cone; }

	void set_mesh(const Ref<Mesh>& p_mesh);
	Ref<Mesh> get_mesh() const { return mesh; }

	void set_polygon(const Vector<Vector2>& p_polygon);
	Vector<Vector2> get_polygon() const { return polygon; }

	void set_polygon_mode(PolygonMode p_mode);
	PolygonMode get_polygon_mode() const { return polygon_mode; }

	void set_depth(float p_depth);
	float get_depth() const { return depth; }

	void set_spin_degrees(float p_degrees);
	float get_spin_degrees() const { return spin_degrees; }

	void set_spin_sides(int p_sides);
	int get_spin_sides() const { return spin_sides; }

	void set_path_node(const NodePath& p_path);
	NodePath get_path_node() const { return path_node; }

	void set_path_interval_type(PathIntervalType p_type);
	PathIntervalType get_path_interval_type() const { return path_interval_type; }

	void set_path_interval(float p_interval);
	float get_path_interval() const { return path_interval; }

	void set_path_simplify_angle(float p_angle);
	float get_path_simplify_angle() const { return path_simplify_angle; }

	void set_path_rotation(PathRotation p_rotation);
	PathRotation get_path_rotation() const { return path_rotation; }

	void set_path_rotation_accurate(bool p_accurate);
	bool get_path_rotation_accurate() const { return path_rotation_accurate; }

	void set_path_local(bool p_local);
	bool is_path_local() const { return path_local; }

	void set_path_continuous_u(bool p_enable);
	bool is_path_continuous_u() const { return path_continuous_u; }

	void set_path_u_distance(real_t p_distance);
	real_t get_path_u_distance() const { return path_u_distance; }

	void set_path_joined(bool p_joined);
	bool is_path_joined() const { return path_joined; }

#ifndef NAVIGATION_3D_DISABLED
private:
	static RID _navmesh_source_geometry_parser;

public:
	static void navmesh_parse_init();
	static void navmesh_parse_source_geometry(const Ref<NavigationMesh>& p_navigation_mesh,
		Ref<NavigationMeshSourceGeometryData3D> p_source_geometry_data, Node* p_node);
#endif // NAVIGATION_3D_DISABLED

	CSGShape3D(ShapeType p_type = SHAPE_BOX);
	~CSGShape3D();
};
#ifndef PHYSICS_3D_DISABLED
#endif // PHYSICS_3D_DISABLED

class GridMap : public Node3D
{
	enum DebugVisibilityMode
	{
		DEBUG_VISIBILITY_MODE_DEFAULT,
		DEBUG_VISIBILITY_MODE_FORCE_SHOW,
		DEBUG_VISIBILITY_MODE_FORCE_HIDE,
	};

	enum
	{
		MAP_DIRTY_TRANSFORMS = 1,
		MAP_DIRTY_INSTANCES = 2,
	};

	union IndexKey
	{
		int16_t coords[3];
		uint64_t key = 0;

		static uint32_t hash(const IndexKey& p_key) { return hash_one_uint64(p_key.key); }

		_FORCE_INLINE_ bool operator<(const IndexKey& p_key) const { return key < p_key.key; }

		_FORCE_INLINE_ bool operator==(const IndexKey& p_key) const { return key == p_key.key; }

		_FORCE_INLINE_ operator Vector3i() const { return Vector3i(coords[0], coords[1], coords[2]); }

		uint32_t hash() const { return operator Vector3i().hash(); }

		IndexKey(Vector3i p_vector)
		{
			coords[0] = (int16_t)p_vector.x;
			coords[1] = (int16_t)p_vector.y;
			coords[2] = (int16_t)p_vector.z;
		}

		IndexKey() {}
	};

	using Cell = uint32_t;
	using Octant = FlatTuple<HashSet<IndexKey>, RID, RID, RID, Ref<ArrayMesh>, bool, RID>;

	union OctantKey
	{
		int16_t coords[4];
		uint64_t key = 0;

		static uint32_t hash(const OctantKey& p_key) { return hash_one_uint64(p_key.key); }

		_FORCE_INLINE_ bool operator==(const OctantKey& p_key) const { return key == p_key.key; }

		OctantKey() {}
	};

	OctantKey get_octant_key_from_index_key(const IndexKey& p_index_key) const;
	OctantKey get_octant_key_from_cell_coords(const Vector3i& p_cell_coords) const;

#ifndef PHYSICS_3D_DISABLED
	uint32_t collision_layer = 1;
	uint32_t collision_mask = 1;
	real_t collision_priority = 1.0;
	DebugVisibilityMode collision_visibility_mode = DEBUG_VISIBILITY_MODE_DEFAULT;
	Ref<PhysicsMaterial> physics_material;
#endif // PHYSICS_3D_DISABLED
	bool bake_navigation = false;
	RID map_override;

	Transform3D last_transform;

	bool _in_tree = false;
	Vector3 cell_size = Vector3(2, 2, 2);
	int octant_size = 8;
	bool center_x = true;
	bool center_y = true;
	bool center_z = true;
	float cell_scale = 1.0;

	bool recreating_octants = false;

	Ref<MeshLibrary> mesh_library;

	HashMap<OctantKey, Octant*, OctantKey> octant_map;
	HashMap<IndexKey, Cell, IndexKey> cell_map;

	void _recreate_octant_data();


	_FORCE_INLINE_ Vector3 _octant_get_offset(const OctantKey& p_key) const
	{
		return Vector3(p_key.coords[0], p_key.coords[1], p_key.coords[2]) * cell_size * octant_size;
	}

#ifndef PHYSICS_3D_DISABLED
	void _update_physics_bodies_collision_properties();
	void _update_physics_bodies_characteristics();
#endif // PHYSICS_3D_DISABLED
	void _octant_enter_world(const OctantKey& p_key);
	void _octant_exit_world(const OctantKey& p_key);
	bool _octant_update(const OctantKey& p_key);
	void _octant_clean_up(const OctantKey& p_key);
	void _octant_transform(const OctantKey& p_key);
#if defined(DEBUG_ENABLED) && !defined(NAVIGATION_3D_DISABLED)
	void _update_octant_navigation_debug_edge_connections_mesh(const OctantKey& p_key);
	void _navigation_map_changed(RID p_map);
	void _update_navigation_debug_edge_connections();
#endif // defined(DEBUG_ENABLED) && !defined(NAVIGATION_3D_DISABLED)
	bool awaiting_update = false;

	void _queue_octants_dirty();
	void _update_octants_callback();

#ifndef DISABLE_DEPRECATED
	void resource_changed(const Ref<Resource>& p_res);
#endif

	void _clear_internal();

	Vector3 _get_offset() const;

	Vector<RID> baked_meshes;

	bool debug_show_octants = false;
	Color debug_octant_color = Color(1.0, 1.0, 1.0, 1.0);
#ifdef DEBUG_ENABLED
	bool debug_dirty = false;
	Ref<StandardMaterial3D> debug_octant_line_material;

	void _debug_update();
	void _debug_update_octants();
	void _debug_clear_octants();

	RID debug_octant_line_mesh_rid;

	using OctantDebug = Pair<RID, RID>;

	HashMap<OctantKey, OctantDebug*, OctantKey> debug_octant_map;

#endif // DEBUG_ENABLED

protected:
	void _notification(int p_what);
	VOLTAIRE_NOTIFICATION(GridMap, Node3D)
	void _update_visibility();

public:
	enum
	{
		INVALID_CELL_ITEM = -1
	};

#ifndef PHYSICS_3D_DISABLED
	void set_collision_layer(uint32_t p_layer);
	uint32_t get_collision_layer() const;

	void set_collision_mask(uint32_t p_mask);
	uint32_t get_collision_mask() const;

	void set_collision_layer_value(int p_layer_number, bool p_value);
	bool get_collision_layer_value(int p_layer_number) const;

	void set_collision_mask_value(int p_layer_number, bool p_value);
	bool get_collision_mask_value(int p_layer_number) const;

	void set_collision_priority(real_t p_priority);
	real_t get_collision_priority() const;

	void set_collision_visibility_mode(DebugVisibilityMode p_visibility_mode);
	DebugVisibilityMode get_collision_visibility_mode() const;

	void set_physics_material(Ref<PhysicsMaterial> p_material);
	Ref<PhysicsMaterial> get_physics_material() const;

#endif // PHYSICS_3D_DISABLED

	void set_bake_navigation(bool p_bake_navigation);
	bool is_baking_navigation();

#ifndef NAVIGATION_3D_DISABLED
	void set_navigation_map(RID p_navigation_map);
	RID get_navigation_map() const;
#endif // NAVIGATION_3D_DISABLED

	void set_mesh_library(const Ref<MeshLibrary>& p_mesh_library);
	Ref<MeshLibrary> get_mesh_library() const;

	void set_cell_size(const Vector3& p_size);
	Vector3 get_cell_size() const;

	void set_octant_size(int p_size);
	int get_octant_size() const;

	void set_center_x(bool p_enable);
	bool get_center_x() const;
	void set_center_y(bool p_enable);
	bool get_center_y() const;
	void set_center_z(bool p_enable);
	bool get_center_z() const;

	void set_cell_item(const Vector3i& p_position, int p_item, int p_rot = 0);
	int get_cell_item(const Vector3i& p_position) const;
	int get_cell_item_orientation(const Vector3i& p_position) const;
	Basis get_cell_item_basis(const Vector3i& p_position) const;
	Basis get_basis_with_orthogonal_index(int p_index) const;
	int get_orthogonal_index_from_basis(const Basis& p_basis) const;

	Vector3i local_to_map(const Vector3& p_local_position) const;
	Vector3 map_to_local(const Vector3i& p_map_position) const;

	void set_cell_scale(float p_scale);
	float get_cell_scale() const;

	TypedArray<Vector3i> get_used_cells() const;
	TypedArray<Vector3i> get_used_cells_by_item(int p_item) const;

	TypedArray<Vector3i> get_used_octants() const;
	TypedArray<Vector3i> get_used_octants_by_item(int p_item) const;

	TypedArray<Vector3i> get_used_cells_in_octant(const Vector3i& p_octant_coords) const;
	TypedArray<Vector3i> get_used_cells_in_octant_by_item(
		const Vector3i& p_octant_coords, int p_item) const;

	// Fastpath functions for native modules that do not use Variant/TypedArray.
	LocalVector<IndexKey> get_index_keys_in_bounds(
		const AABB& p_bounds, bool p_used_only = true) const;
	LocalVector<OctantKey> get_octant_keys_in_bounds(
		const AABB& p_bounds, bool p_used_only = true) const;

	TypedArray<Vector3i> get_octants_in_bounds(const AABB& p_bounds) const;
	TypedArray<Vector3i> get_used_octants_in_bounds(const AABB& p_bounds) const;

	Vector3i get_octant_coords_from_cell_coords(const Vector3i& p_cell_coords) const;

#ifndef PHYSICS_3D_DISABLED
	RID get_physics_body_from_octant_coord(const Vector3i& p_octant_coords) const;
#endif

	void clear_baked_meshes();
	void make_baked_meshes(bool p_gen_lightmap_uv = false, float p_lightmap_uv_texel_size = 0.1);

	void clear();

	RID get_bake_mesh_instance(int p_idx);

	void set_debug_show_octants(bool p_enable);
	bool get_debug_show_octants() const;

	void set_debug_octant_color(const Color& p_color);
	Color get_debug_octant_color() const;

#ifndef NAVIGATION_3D_DISABLED
private:
	static RID _navmesh_source_geometry_parser;
#endif // NAVIGATION_3D_DISABLED

public:
#ifndef NAVIGATION_3D_DISABLED
	static void navmesh_parse_init();
	static void navmesh_parse_source_geometry(const Ref<NavigationMesh>& p_navigation_mesh,
		Ref<NavigationMeshSourceGeometryData3D> p_source_geometry_data, Node* p_node);
#endif // NAVIGATION_3D_DISABLED

	GridMap();
	~GridMap();
};




#endif // SCENE_MAIN_SCENE_NODES_3D_HH
