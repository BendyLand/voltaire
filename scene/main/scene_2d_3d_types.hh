/**************************************************************************/
/*  scene_2d_3d_types.hh                                                  */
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

#ifndef SCENE_TREE_H
#include "scene/main/scene_tree.hh"
#endif

#ifndef SCENE_2D_3D_TYPES_H
#define SCENE_2D_3D_TYPES_H

#include "core/string/ustring.hh"

class Area2D : public Node2D {
public:
	enum SpaceOverride {
		SPACE_OVERRIDE_DISABLED,
		SPACE_OVERRIDE_COMBINE,
		SPACE_OVERRIDE_COMBINE_REPLACE,
		SPACE_OVERRIDE_REPLACE,
		SPACE_OVERRIDE_REPLACE_COMBINE
	};

	using DisableMode = CollisionState2D::DisableMode;

private:
	CollisionState2D collision_state;

	SpaceOverride gravity_space_override = SPACE_OVERRIDE_DISABLED;
	Vector2 gravity_vec = Vector2(0, 1);
	real_t gravity = 980.0f;
	bool gravity_is_point = false;
	real_t gravity_point_unit_distance = 0.0f;

	SpaceOverride linear_damp_space_override = SPACE_OVERRIDE_DISABLED;
	SpaceOverride angular_damp_space_override = SPACE_OVERRIDE_DISABLED;
	real_t linear_damp = 0.1f;
	real_t angular_damp = 1.0f;

	int priority = 0;

	bool monitoring = false;
	bool monitorable = false;
	bool locked = false;

	bool audio_bus_override = false;
	String audio_bus;

	void _clear_monitoring();

protected:
	void _notification(int p_what);
	VOLTAIRE_NOTIFICATION(Area2D, Node2D)

public:
	Area2D();
	~Area2D();

	virtual CollisionState2D *get_collision_state_2d() override { return &collision_state; }
	virtual const CollisionState2D *get_collision_state_2d() const override { return &collision_state; }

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
	void set_pickable(bool p_enabled) { collision_state.set_pickable(this, p_enabled); }
	bool is_pickable() const { return collision_state.pickable; }

	// Inline shape API.
	int add_inline_shape(const Ref<Shape2D> &p_shape, const Transform2D &p_xform = Transform2D(), bool p_disabled = false) {
		return collision_state.add_inline_shape(p_shape, p_xform, p_disabled);
	}
	void set_inline_shape(int p_index, const Ref<Shape2D> &p_shape) { collision_state.set_inline_shape(p_index, p_shape); }
	Ref<Shape2D> get_inline_shape(int p_index) const { return collision_state.get_inline_shape(p_index); }
	void remove_inline_shape(int p_index) { collision_state.remove_inline_shape(p_index); }
	void clear_inline_shapes() { collision_state.clear_inline_shapes(); }
	int get_inline_shape_count() const { return collision_state.get_inline_shape_count(); }

	void set_gravity_space_override_mode(SpaceOverride p_mode);
	SpaceOverride get_gravity_space_override_mode() const;

	void set_gravity_is_point(bool p_enabled);
	bool is_gravity_a_point() const;

	void set_gravity_point_unit_distance(real_t p_scale);
	real_t get_gravity_point_unit_distance() const;

	void set_gravity_point_center(const Vector2 &p_center);
	const Vector2 &get_gravity_point_center() const;

	void set_gravity_direction(const Vector2 &p_direction);
	const Vector2 &get_gravity_direction() const;

	void set_gravity(real_t p_gravity);
	real_t get_gravity() const;

	void set_linear_damp_space_override_mode(SpaceOverride p_mode);
	SpaceOverride get_linear_damp_space_override_mode() const;

	void set_angular_damp_space_override_mode(SpaceOverride p_mode);
	SpaceOverride get_angular_damp_space_override_mode() const;

	void set_linear_damp(real_t p_linear_damp);
	real_t get_linear_damp() const;

	void set_angular_damp(real_t p_angular_damp);
	real_t get_angular_damp() const;

	void set_priority(int p_priority);
	int get_priority() const;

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

	virtual PackedStringArray get_configuration_warnings() const override;
};

class CollisionShape2D : public Node2D {
	Ref<Shape2D> shape;
	Rect2 rect = Rect2(-Point2(10, 10), Point2(20, 20));
	uint32_t owner_id = 0;
	CollisionState2D *collision_state = nullptr;
	bool disabled = false;
	bool one_way_collision = false;
	real_t one_way_collision_margin = 1.0f;
	Vector2 one_way_collision_direction = Vector2(0.0f, 1.0f);

	void _shape_changed();
	void _update_in_shape_owner(bool p_xform_only = false);

	Color debug_color = Color(0.0, 0.0, 0.0, 0.0);
	Color _get_default_debug_color() const;

protected:
	void _notification(int p_what);
	VOLTAIRE_NOTIFICATION(CollisionShape2D, Node2D)

#ifdef DEBUG_ENABLED
	bool _property_can_revert(const String &p_name) const;
#endif // DEBUG_ENABLED

public:
#ifdef DEBUG_ENABLED
	virtual bool _edit_is_selected_on_click(const Point2 &p_point, double p_tolerance) const override;
#else
	virtual bool _edit_is_selected_on_click(const Point2 &p_point, double p_tolerance) const;
#endif // DEBUG_ENABLED

	void set_shape(const Ref<Shape2D> &p_shape);
	Ref<Shape2D> get_shape() const;

	void set_disabled(bool p_disabled);
	bool is_disabled() const;

	void set_one_way_collision(bool p_enable);
	bool is_one_way_collision_enabled() const;

	void set_one_way_collision_margin(real_t p_margin);
	real_t get_one_way_collision_margin() const;

	void set_one_way_collision_direction(const Vector2 &p_direction);
	Vector2 get_one_way_collision_direction() const;

	void set_debug_color(const Color &p_color);
	Color get_debug_color() const;

	PackedStringArray get_configuration_warnings() const override;

	CollisionShape2D();
};

inline CollisionShape2D* node_as_collision_shape_2d(Node* p_node) { return (p_node && (p_node->node_type_flags & Node::NODE_FLAG_COLLISION_SHAPE_2D)) ? static_cast<CollisionShape2D*>(p_node) : nullptr; }
inline const CollisionShape2D* node_as_collision_shape_2d(const Node* p_node) { return (p_node && (p_node->node_type_flags & Node::NODE_FLAG_COLLISION_SHAPE_2D)) ? static_cast<const CollisionShape2D*>(p_node) : nullptr; }

#include "core/io/ip.hh"

class PhysicsBody2D;

class Joint2D;
class Skeleton2D;

class PhysicsBody2D : public Node2D {
public:
	enum BodyMode {
		MODE_STATIC,
		MODE_ANIMATABLE,
		MODE_CHARACTER,
		MODE_RIGID,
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

	enum CCDMode {
		CCD_MODE_DISABLED,
		CCD_MODE_CAST_RAY,
		CCD_MODE_CAST_SHAPE,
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

	using DisableMode = CollisionState2D::DisableMode;


private:
	BodyMode mode = MODE_STATIC;
	CollisionState2D collision_state;

	// Static / Animatable properties.
	Vector2 constant_linear_velocity;
	real_t constant_angular_velocity = 0.0f;
	bool sync_to_physics = true;
	Transform2D last_valid_transform;

	// Rigid / PhysicalBone properties.
	Ref<PhysicsMaterial> physics_material_override;
	bool can_sleep = true;
	bool lock_rotation = false;
	bool freeze = false;
	FreezeMode freeze_mode = FREEZE_MODE_STATIC;

	real_t mass = 1.0f;
	real_t inertia = 0.0f;
	CenterOfMassMode center_of_mass_mode = CENTER_OF_MASS_MODE_AUTO;
	Vector2 center_of_mass;
	real_t gravity_scale = 1.0f;

	DampMode linear_damp_mode = DAMP_MODE_COMBINE;
	DampMode angular_damp_mode = DAMP_MODE_COMBINE;
	real_t linear_damp = 0.0f;
	real_t angular_damp = 0.0f;

	Vector2 linear_velocity;
	real_t angular_velocity = 0.0f;
	bool sleeping = false;
	int max_contacts_reported = 0;
	int contact_count = 0;
	bool custom_integrator = false;
	CCDMode ccd_mode = CCD_MODE_DISABLED;

	// CharacterMover2D flattened fields.
	real_t cm_margin = 0.08f;
	MotionMode cm_motion_mode = MOTION_MODE_GROUNDED;
	PlatformOnLeave cm_platform_on_leave = PLATFORM_ON_LEAVE_ADD_VELOCITY;
	bool cm_floor_constant_speed = false;
	bool cm_floor_stop_on_slope = true;
	bool cm_floor_block_on_wall = true;
	bool cm_slide_on_ceiling = true;
	int cm_max_slides = 4;
	int cm_platform_layer = 0;
	real_t cm_floor_max_angle = Math::deg_to_rad((real_t)45.0);
	real_t cm_floor_snap_length = 1.0f;
	real_t cm_wall_min_slide_angle = Math::deg_to_rad((real_t)15.0);
	Vector2 cm_up_direction = Vector2(0.0f, -1.0f);
	uint32_t cm_platform_floor_layers = UINT32_MAX;
	uint32_t cm_platform_wall_layers = 0;
	Vector2 cm_velocity;
	Vector2 cm_floor_normal;
	Vector2 cm_platform_velocity;
	Vector2 cm_wall_normal;
	Vector2 cm_last_motion;
	Vector2 cm_previous_position;
	Vector2 cm_real_velocity;
	RID cm_platform_rid;
	bool cm_on_floor = false;
	bool cm_on_ceiling = false;
	bool cm_on_wall = false;
	Vector<PS2DT::MotionResult> cm_motion_results;
	// PhysicalBoneState2D flattened fields.
	Skeleton2D *pbs_parent_skeleton = nullptr;
	int pbs_bone2d_index = -1;
	NodePath pbs_bone2d_nodepath;
	bool pbs_follow_bone_when_simulating = false;
	Joint2D *pbs_child_joint = nullptr;
	bool pbs_auto_configure_joint = true;
	bool pbs_simulate_physics = false;
	bool pbs_internal_simulate_physics = false;

	void _apply_server_body_mode();
	void _reload_physics_characteristics();
	static void _body_state_changed_callback(void *p_instance, PhysicsDirectBodyState2D *p_state);
	void _body_state_changed(PhysicsDirectBodyState2D *p_state);

	void _position_at_bone2d();
	void _start_bone_physics_simulation();
	void _stop_bone_physics_simulation();

protected:
	void _notification(int p_what);
	VOLTAIRE_NOTIFICATION(PhysicsBody2D, Node2D)

public:
	PhysicsBody2D(BodyMode p_mode = MODE_STATIC);
	~PhysicsBody2D();

	void set_body_mode(BodyMode p_mode);
	BodyMode get_body_mode() const { return mode; }

	virtual CollisionState2D *get_collision_state_2d() override { return &collision_state; }
	virtual const CollisionState2D *get_collision_state_2d() const override { return &collision_state; }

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
	void set_pickable(bool p_enabled) { collision_state.set_pickable(this, p_enabled); }
	bool is_pickable() const { return collision_state.pickable; }

	// Inline shape slots (direct collision shapes without child CollisionShape2D).
	int add_inline_shape(const Ref<Shape2D> &p_shape, const Transform2D &p_xform = Transform2D(), bool p_disabled = false) {
		return collision_state.add_inline_shape(p_shape, p_xform, p_disabled);
	}
	void set_inline_shape(int p_index, const Ref<Shape2D> &p_shape) { collision_state.set_inline_shape(p_index, p_shape); }
	Ref<Shape2D> get_inline_shape(int p_index) const { return collision_state.get_inline_shape(p_index); }
	void set_inline_shape_transform(int p_index, const Transform2D &p_xform) { collision_state.set_inline_shape_transform(p_index, p_xform); }
	Transform2D get_inline_shape_transform(int p_index) const { return collision_state.get_inline_shape_transform(p_index); }
	void set_inline_shape_disabled(int p_index, bool p_disabled) { collision_state.set_inline_shape_disabled(p_index, p_disabled); }
	bool is_inline_shape_disabled(int p_index) const { return collision_state.is_inline_shape_disabled(p_index); }
	void remove_inline_shape(int p_index) { collision_state.remove_inline_shape(p_index); }
	void clear_inline_shapes() { collision_state.clear_inline_shapes(); }
	int get_inline_shape_count() const { return collision_state.get_inline_shape_count(); }

	// Common PhysicsBody2D motion & exceptions.
	bool move_and_collide(const PS2DT::MotionParameters &p_parameters, PS2DT::MotionResult &r_result, bool p_test_only = false, bool p_cancel_sliding = true);
	bool test_move(const Transform2D &p_from, const Vector2 &p_motion, PS2DT::MotionResult *r_result = nullptr, real_t p_margin = 0.08f, bool p_recovery_as_collision = false);
	Vector2 get_gravity() const;
	void add_collision_exception_with(Node *rp_node);
	void remove_collision_exception_with(Node *rp_node);

	// Static / Animatable API.
	void set_physics_material_override(const Ref<PhysicsMaterial> &p_physics_material_override);
	Ref<PhysicsMaterial> get_physics_material_override() const { return physics_material_override; }
	void set_constant_linear_velocity(const Vector2 &p_vel);
	Vector2 get_constant_linear_velocity() const { return constant_linear_velocity; }
	void set_constant_angular_velocity(real_t p_vel);
	real_t get_constant_angular_velocity() const { return constant_angular_velocity; }
	void set_sync_to_physics(bool p_enable);
	bool is_sync_to_physics_enabled() const { return sync_to_physics; }

	// RigidBody API.
	void set_lock_rotation_enabled(bool p_lock_rotation);
	bool is_lock_rotation_enabled() const { return lock_rotation; }
	void set_freeze_enabled(bool p_freeze);
	bool is_freeze_enabled() const { return freeze; }
	void set_freeze_mode(FreezeMode p_freeze_mode);
	FreezeMode get_freeze_mode() const { return freeze_mode; }

	void set_mass(real_t p_mass);
	real_t get_mass() const { return mass; }
	void set_inertia(real_t p_inertia);
	real_t get_inertia() const { return inertia; }
	void set_center_of_mass_mode(CenterOfMassMode p_mode);
	CenterOfMassMode get_center_of_mass_mode() const { return center_of_mass_mode; }
	void set_center_of_mass(const Vector2 &p_center_of_mass);
	const Vector2 &get_center_of_mass() const { return center_of_mass; }

	void set_gravity_scale(real_t p_gravity_scale);
	real_t get_gravity_scale() const { return gravity_scale; }
	void set_linear_damp_mode(DampMode p_mode);
	DampMode get_linear_damp_mode() const { return linear_damp_mode; }
	void set_angular_damp_mode(DampMode p_mode);
	DampMode get_angular_damp_mode() const { return angular_damp_mode; }
	void set_linear_damp(real_t p_linear_damp);
	real_t get_linear_damp() const { return linear_damp; }
	void set_angular_damp(real_t p_angular_damp);
	real_t get_angular_damp() const { return angular_damp; }

	void set_linear_velocity(const Vector2 &p_velocity);
	Vector2 get_linear_velocity() const { return linear_velocity; }
	void set_axis_velocity(const Vector2 &p_axis);
	void set_angular_velocity(real_t p_velocity);
	real_t get_angular_velocity() const { return angular_velocity; }

	void set_use_custom_integrator(bool p_enable);
	bool is_using_custom_integrator() const { return custom_integrator; }
	void set_sleeping(bool p_sleeping);
	bool is_sleeping() const { return sleeping; }
	void set_can_sleep(bool p_active);
	bool is_able_to_sleep() const { return can_sleep; }
	void set_max_contacts_reported(int p_amount);
	int get_max_contacts_reported() const { return max_contacts_reported; }
	int get_contact_count() const { return contact_count; }
	void set_continuous_collision_detection_mode(CCDMode p_mode);
	CCDMode get_continuous_collision_detection_mode() const { return ccd_mode; }

	void apply_central_impulse(const Vector2 &p_impulse);
	void apply_impulse(const Vector2 &p_impulse, const Vector2 &p_position = Vector2());
	void apply_torque_impulse(real_t p_torque);
	void apply_central_force(const Vector2 &p_force);
	void apply_force(const Vector2 &p_force, const Vector2 &p_position = Vector2());
	void apply_torque(real_t p_torque);
	void add_constant_central_force(const Vector2 &p_force);
	void add_constant_force(const Vector2 &p_force, const Vector2 &p_position = Vector2());
	void add_constant_torque(real_t p_torque);
	void set_constant_force(const Vector2 &p_force);
	Vector2 get_constant_force() const;
	void set_constant_torque(real_t p_torque);
	real_t get_constant_torque() const;

	// CharacterMover2D API.
	bool move_and_slide();
	void apply_floor_snap();
	const Vector2 &get_velocity() const { return cm_velocity; }
	void set_velocity(const Vector2 &p_velocity) { cm_velocity = p_velocity; }
	const Vector2 &get_up_direction() const { return cm_up_direction; }
	void set_up_direction(const Vector2 &p_up_direction);
	bool is_on_floor() const { return cm_on_floor; }
	bool is_on_floor_only() const { return cm_on_floor && !cm_on_wall && !cm_on_ceiling; }
	bool is_on_wall() const { return cm_on_wall; }
	bool is_on_wall_only() const { return cm_on_wall && !cm_on_floor && !cm_on_ceiling; }
	bool is_on_ceiling() const { return cm_on_ceiling; }
	bool is_on_ceiling_only() const { return cm_on_ceiling && !cm_on_floor && !cm_on_wall; }
	const Vector2 &get_last_motion() const { return cm_last_motion; }
	Vector2 get_position_delta() const { return get_global_transform().columns[2] - cm_previous_position; }
	const Vector2 &get_floor_normal() const { return cm_floor_normal; }
	const Vector2 &get_wall_normal() const { return cm_wall_normal; }
	const Vector2 &get_real_velocity() const { return cm_real_velocity; }
	real_t get_floor_angle(const Vector2 &p_up_direction = Vector2(0.0f, -1.0f)) const;
	const Vector2 &get_platform_velocity() const { return cm_platform_velocity; }
	int get_slide_collision_count() const { return cm_motion_results.size(); }
	PS2DT::MotionResult get_slide_collision(int p_bounce) const;
	void set_safe_margin(real_t p_margin) { cm_margin = p_margin; }
	real_t get_safe_margin() const { return cm_margin; }
	void set_motion_mode(MotionMode p_mode) { cm_motion_mode = p_mode; }
	MotionMode get_motion_mode() const { return cm_motion_mode; }
	void set_platform_on_leave(PlatformOnLeave p_on_leave) { cm_platform_on_leave = p_on_leave; }
	PlatformOnLeave get_platform_on_leave() const { return cm_platform_on_leave; }
	void set_max_slides(int p_max_slides);
	int get_max_slides() const { return cm_max_slides; }
	void set_floor_max_angle(real_t p_radians) { cm_floor_max_angle = p_radians; }
	real_t get_floor_max_angle() const { return cm_floor_max_angle; }
	void set_floor_snap_length(real_t p_len);
	real_t get_floor_snap_length() const { return cm_floor_snap_length; }
	void set_wall_min_slide_angle(real_t p_radians) { cm_wall_min_slide_angle = p_radians; }
	real_t get_wall_min_slide_angle() const { return cm_wall_min_slide_angle; }

	// PhysicalBoneState2D API.
	Joint2D *get_joint() const { return pbs_child_joint; }
	bool get_auto_configure_joint() const { return pbs_auto_configure_joint; }
	void set_auto_configure_joint(bool p_auto_configure);
	void set_simulate_physics(bool p_simulate);
	bool get_simulate_physics() const { return pbs_simulate_physics; }
	bool is_simulating_physics() const { return pbs_internal_simulate_physics; }
	void set_bone2d_nodepath(const NodePath &p_nodepath) { pbs_bone2d_nodepath = p_nodepath; }
	NodePath get_bone2d_nodepath() const { return pbs_bone2d_nodepath; }
	void set_bone2d_index(int p_bone_idx) { pbs_bone2d_index = p_bone_idx; }
	int get_bone2d_index() const { return pbs_bone2d_index; }
	void set_follow_bone_when_simulating(bool p_follow);
	bool get_follow_bone_when_simulating() const { return pbs_follow_bone_when_simulating; }

	virtual PackedStringArray get_configuration_warnings() const override;
};

inline PhysicsBody2D* node_as_physics_body_2d(Node* p_node) { return (p_node && (p_node->node_type_flags & Node::NODE_FLAG_PHYSICS_BODY_2D)) ? static_cast<PhysicsBody2D*>(p_node) : nullptr; }
inline const PhysicsBody2D* node_as_physics_body_2d(const Node* p_node) { return (p_node && (p_node->node_type_flags & Node::NODE_FLAG_PHYSICS_BODY_2D)) ? static_cast<const PhysicsBody2D*>(p_node) : nullptr; }

class Sprite2D : public Node2D
{
	Ref<Texture2D> texture;

#ifdef TOOLS_ENABLED
	bool dragging_to_resize_rect = false;
#endif // TOOLS_ENABLED

	bool centered = true;
	Point2 offset;

	bool hflip = false;
	bool vflip = false;
	bool region_enabled = false;
	Rect2 region_rect;
	bool region_filter_clip_enabled = false;

	int frame = 0;

	int vframes = 1;
	int hframes = 1;

	void _get_rects(Rect2& r_src_rect, Rect2& r_dst_rect, bool& r_filter_clip_enabled) const;
	Point2 _get_rect_offset(const Size2i& p_size) const;

	void _texture_changed();
	void _emit_region_rect_enabled();

protected:
	void _notification(int p_what);
	VOLTAIRE_NOTIFICATION(Sprite2D, Node2D)

public:
#ifdef DEBUG_ENABLED
	virtual bool _edit_is_selected_on_click(
		const Point2& p_point, double p_tolerance) const override;

	virtual Rect2 _edit_get_rect() const override;
	virtual bool _edit_use_rect() const override;
#endif // DEBUG_ENABLED

	bool is_pixel_opaque(const Point2& p_point) const;
	bool is_editor_region_rect_draggable() const;

	void set_texture(const Ref<Texture2D>& p_texture);
	Ref<Texture2D> get_texture() const;

	void set_centered(bool p_center);
	bool is_centered() const;

	void set_offset(const Point2& p_offset);
	Point2 get_offset() const;

	void set_flip_h(bool p_flip);
	bool is_flipped_h() const;

	void set_flip_v(bool p_flip);
	bool is_flipped_v() const;

	void set_region_enabled(bool p_enabled);
	bool is_region_enabled() const;

	void set_region_filter_clip_enabled(bool p_enabled);
	bool is_region_filter_clip_enabled() const;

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

	Rect2 get_rect() const;
	virtual Rect2 get_anchorable_rect() const override;

	Sprite2D();
};

inline Sprite2D* node_as_sprite_2d(Node* p_node) { return (p_node && (p_node->node_type_flags & Node::NODE_FLAG_SPRITE_2D)) ? static_cast<Sprite2D*>(p_node) : nullptr; }
inline const Sprite2D* node_as_sprite_2d(const Node* p_node) { return (p_node && (p_node->node_type_flags & Node::NODE_FLAG_SPRITE_2D)) ? static_cast<const Sprite2D*>(p_node) : nullptr; }

class NavigationPolygon;
class NavigationMeshSourceGeometryData2D;

class Polygon2D : public Node2D
{
	Vector<Vector2> polygon;
	Vector<Vector2> uv;
	Vector<Color> vertex_colors;
	int internal_vertices = 0;

	using Bone = Pair<NodePath, Vector<float>>;

	Vector<Bone> bone_weights;

	Color color = Color(1, 1, 1);
	Ref<Texture2D> texture;

	Size2 tex_scale = Vector2(1, 1);
	Vector2 tex_ofs;
	real_t tex_rot = 0.0;
	bool invert = false;
	real_t invert_border = 100.0;
	bool antialiased = false;

	Vector2 offset;
	mutable bool rect_cache_dirty = true;
	mutable Rect2 item_rect;

	NodePath skeleton;

	void _skeleton_bone_setup_changed();

	RID mesh;
	int last_len = 0;
	int last_index_count = 0;
	bool last_has_uv = false;
	bool last_has_color = false;
	bool last_has_bones = false;

protected:

public:
#ifdef TOOLS_ENABLED
	virtual void _edit_set_pivot(const Point2& p_pivot) override;
	virtual Point2 _edit_get_pivot() const override;
	virtual bool _edit_use_pivot() const override;
#endif // TOOLS_ENABLED

#ifdef DEBUG_ENABLED
	virtual Rect2 _edit_get_rect() const override;
	virtual bool _edit_use_rect() const override;

	virtual bool _edit_is_selected_on_click(
		const Point2& p_point, double p_tolerance) const override;
#endif // DEBUG_ENABLED

	void set_polygon(const Vector<Vector2>& p_polygon);
	Vector<Vector2> get_polygon() const;

	void set_internal_vertex_count(int p_count);
	int get_internal_vertex_count() const;

	void set_uv(const Vector<Vector2>& p_uv);
	Vector<Vector2> get_uv() const;

	void set_color(const Color& p_color);
	Color get_color() const;

	void set_vertex_colors(const Vector<Color>& p_colors);
	Vector<Color> get_vertex_colors() const;

	void set_texture(const Ref<Texture2D>& p_texture);
	Ref<Texture2D> get_texture() const;

	void set_texture_offset(const Vector2& p_offset);
	Vector2 get_texture_offset() const;

	void set_texture_rotation(real_t p_rot);
	real_t get_texture_rotation() const;

	void set_texture_scale(const Size2& p_scale);
	Size2 get_texture_scale() const;

	void set_invert(bool p_invert);
	bool get_invert() const;

	void set_antialiased(bool p_antialiased);
	bool get_antialiased() const;

	void set_invert_border(real_t p_invert_border);
	real_t get_invert_border() const;

	void set_offset(const Vector2& p_offset);
	Vector2 get_offset() const;

	void add_bone(
		const NodePath& p_path = NodePath(), const Vector<float>& p_weights = Vector<float>());
	int get_bone_count() const;
	NodePath get_bone_path(int p_index) const;
	const Vector<float>& get_bone_weights(int p_index) const _LIFETIME_BOUND_;
	void erase_bone(int p_idx);
	void clear_bones();
	void set_bone_weights(int p_index, const Vector<float>& p_weights);
	void set_bone_path(int p_index, const NodePath& p_path);

	void set_skeleton(const NodePath& p_skeleton);
	NodePath get_skeleton() const;

#ifndef NAVIGATION_2D_DISABLED
private:
	static RID _navmesh_source_geometry_parser;
#endif // NAVIGATION_2D_DISABLED

public:
#ifndef NAVIGATION_2D_DISABLED
	static void navmesh_parse_init();
	static void navmesh_parse_source_geometry(const Ref<NavigationPolygon>& p_navigation_mesh,
		Ref<NavigationMeshSourceGeometryData2D> p_source_geometry_data, Node* p_node);
#endif // NAVIGATION_2D_DISABLED

	Polygon2D();
	~Polygon2D();
};

#include "core/io/ip.hh"

// ---------------------------------------------------------------------------
// SkeletonModificationStack2D
// ---------------------------------------------------------------------------

class Skeleton2D;
class SkeletonModification2D;
class Bone2D;

class SkeletonModificationStack2D : public Resource
{
	friend class Skeleton2D;
	friend class SkeletonModification2D;

protected:

public:
	Skeleton2D* skeleton = nullptr;
	bool is_setup = false;
	bool enabled = false;
	float strength = 1.0;

	enum EXECUTION_MODE
	{
		execution_mode_process,
		execution_mode_physics_process
	};

	Vector<Ref<SkeletonModification2D>> modifications;

	void setup();
	void execute(float p_delta, int p_execution_mode);

	bool editor_gizmo_dirty = false;
	void draw_editor_gizmos();
	void set_editor_gizmos_dirty(bool p_dirty);

	void enable_all_modifications(bool p_enable);
	Ref<SkeletonModification2D> get_modification(int p_mod_idx) const;
	void add_modification(Ref<SkeletonModification2D> p_mod);
	void delete_modification(int p_mod_idx);
	void set_modification(int p_mod_idx, Ref<SkeletonModification2D> p_mod);

	void set_modification_count(int p_count);
	int get_modification_count() const;

	void set_skeleton(Skeleton2D* p_skeleton);
	Skeleton2D* get_skeleton() const;

	bool get_is_setup() const;

	void set_enabled(bool p_enabled);
	bool get_enabled() const;

	void set_strength(float p_strength);
	float get_strength() const;

	SkeletonModificationStack2D();
};

class Bone2D;
class Node2D;

class SkeletonModification2D final : public Resource {
	friend class Skeleton2D;
	friend class Bone2D;

public:
	enum Type {
		MODIFICATION_NONE,
		MODIFICATION_LOOKAT,
		MODIFICATION_CCDIK,
		MODIFICATION_FABRIK,
		MODIFICATION_JIGGLE,
		MODIFICATION_TWOBONEIK,
		MODIFICATION_PHYSICALBONES,
		MODIFICATION_STACKHOLDER,
	};

	using JointData = FlatTuple<int, NodePath, NodePath, bool, bool, float, float, bool, bool, bool, Vector2, bool, bool, float, float, float, bool, Vector2, Vector2, Vector2, Vector2, Vector2, Vector2, Vector2, bool>;
	static inline JointData make_joint_data() {
		return JointData(-1, NodePath(), NodePath(), false, false, 0.0f, float(Math::TAU), false, true, true, Vector2(), false, false, 3.0f, 0.75f, 0.75f, false, Vector2(0, 6.0f), Vector2(), Vector2(), Vector2(), Vector2(), Vector2(), Vector2(), false);
	}

private:
	Type modification_type = MODIFICATION_NONE;

	SkeletonModificationStack2D *stack = nullptr;
	int execution_mode = 0; // 0 = process
	NodePath target_node;

	bool enabled = true;
	bool is_setup = false;

	int bone_idx = -1;
	NodePath bone2d_node;
	float additional_rotation = 0.0f;
	bool enable_constraint = false;
	float constraint_angle_min = 0.0f;
	float constraint_angle_max = float(Math::TAU);
	bool constraint_angle_invert = false;
	bool constraint_in_localspace = true;
	Vector<JointData> chain;
	NodePath tip_node;
	Vector<Transform2D> transform_chain;
	float chain_tolerance = 0.01f;
	int chain_max_iterations = 10;
	Transform2D target_global_pose;
	Transform2D origin_global_pose;
	float stiffness = 3.0f;
	float mass = 0.75f;
	float damping = 0.75f;
	bool use_gravity = false;
	Vector2 gravity = Vector2(0, 6.0f);
	bool use_colliders = false;
	uint32_t collision_mask = 1;
	float target_minimum_distance = 0.0f;
	float target_maximum_distance = 0.0f;
	bool flip_bend_direction = false;
	NodePath joint_one_bone2d_node;
	int joint_one_bone_idx = -1;
	NodePath joint_two_bone2d_node;
	int joint_two_bone_idx = -1;
#ifdef TOOLS_ENABLED
	bool editor_draw_min_max = false;
#endif // TOOLS_ENABLED
	bool simulation_active = false;
	Ref<SkeletonModificationStack2D> held_modification_stack;

	void _alloc_mode_data(Type p_type);
	void _free_mode_data();
	void _ensure_mode(Type p_expected);

	SkeletonModification2D *_get_lookat() { return modification_type == MODIFICATION_LOOKAT ? this : nullptr; }
	const SkeletonModification2D *_get_lookat() const { return modification_type == MODIFICATION_LOOKAT ? this : nullptr; }
	SkeletonModification2D *_get_ccdik() { return modification_type == MODIFICATION_CCDIK ? this : nullptr; }
	const SkeletonModification2D *_get_ccdik() const { return modification_type == MODIFICATION_CCDIK ? this : nullptr; }
	SkeletonModification2D *_get_fabrik() { return modification_type == MODIFICATION_FABRIK ? this : nullptr; }
	const SkeletonModification2D *_get_fabrik() const { return modification_type == MODIFICATION_FABRIK ? this : nullptr; }
	SkeletonModification2D *_get_jiggle() { return modification_type == MODIFICATION_JIGGLE ? this : nullptr; }
	const SkeletonModification2D *_get_jiggle() const { return modification_type == MODIFICATION_JIGGLE ? this : nullptr; }
	SkeletonModification2D *_get_twoboneik() { return modification_type == MODIFICATION_TWOBONEIK ? this : nullptr; }
	const SkeletonModification2D *_get_twoboneik() const { return modification_type == MODIFICATION_TWOBONEIK ? this : nullptr; }
	SkeletonModification2D *_get_physicalbones() { return modification_type == MODIFICATION_PHYSICALBONES ? this : nullptr; }
	const SkeletonModification2D *_get_physicalbones() const { return modification_type == MODIFICATION_PHYSICALBONES ? this : nullptr; }
	SkeletonModification2D *_get_stackholder() { return modification_type == MODIFICATION_STACKHOLDER ? this : nullptr; }
	const SkeletonModification2D *_get_stackholder() const { return modification_type == MODIFICATION_STACKHOLDER ? this : nullptr; }

	Node2D *_resolve_node_2d(const NodePath &p_path) const;
	Bone2D *_resolve_bone_2d(const NodePath &p_path, int &r_bone_idx) const;

	void _execute_lookat(float p_delta);
	void _execute_ccdik(float p_delta);
	void _execute_ccdik_joint(int p_joint_idx, Node2D *p_target, Node2D *p_tip);
	void _execute_fabrik(float p_delta);
	void _fabrik_chain_backwards();
	void _fabrik_chain_forwards();
	void _execute_jiggle(float p_delta);
	void _execute_jiggle_joint(int p_joint_idx, Node2D *p_target, float p_delta);
	void _update_jiggle_joint_data();
	void _execute_twoboneik(float p_delta);
	void _execute_physicalbones(float p_delta);
	void _execute_stackholder(float p_delta);

	bool _print_execution_error(bool p_condition, const String &p_message);

	virtual void reset_state() override;

public:
	bool editor_draw_gizmo = false;

	SkeletonModification2D(Type p_type = MODIFICATION_NONE);
	~SkeletonModification2D();

	void set_modification_type(Type p_type);
	Type get_modification_type() const { return modification_type; }

	void _execute(float p_delta);
	void _setup_modification(SkeletonModificationStack2D *p_stack);
	void _draw_editor_gizmo();

	void set_editor_draw_gizmo(bool p_draw_gizmo);
	bool get_editor_draw_gizmo() const;

	void set_enabled(bool p_enabled);
	bool get_enabled() const;

	Ref<SkeletonModificationStack2D> get_modification_stack();
	void set_is_setup(bool p_setup);
	bool get_is_setup() const;

	void set_execution_mode(int p_mode);
	int get_execution_mode() const;

	float clamp_angle(float p_angle, float p_min_bound, float p_max_bound, bool p_invert_clamp = false);
	void editor_draw_angle_constraints(Bone2D *p_operation_bone, float p_min_bound, float p_max_bound, bool p_constraint_enabled, bool p_constraint_in_localspace, bool p_constraint_inverted);

	// Shared target node (LookAt, CCDIK, FABRIK, Jiggle, TwoBoneIK).
	void set_target_node(const NodePath &p_target_node);
	NodePath get_target_node() const;

	// LookAt accessors.
	void set_bone2d_node(const NodePath &p_target_node);
	NodePath get_bone2d_node() const;
	void set_bone_index(int p_idx);
	int get_bone_index() const;
	void set_additional_rotation(float p_rotation);
	float get_additional_rotation() const;
	void set_enable_constraint(bool p_constraint);
	bool get_enable_constraint() const;
	void set_constraint_angle_min(float p_angle_min);
	float get_constraint_angle_min() const;
	void set_constraint_angle_max(float p_angle_max);
	float get_constraint_angle_max() const;
	void set_constraint_angle_invert(bool p_invert);
	bool get_constraint_angle_invert() const;
	void set_constraint_in_localspace(bool p_constraint_in_localspace);
	bool get_constraint_in_localspace() const;

	// CCDIK accessors.
	void set_tip_node(const NodePath &p_tip_node);
	NodePath get_tip_node() const;
	int get_ccdik_data_chain_length() const;
	void set_ccdik_data_chain_length(int p_new_length);
	void set_ccdik_joint_bone2d_node(int p_joint_idx, const NodePath &p_target_node);
	NodePath get_ccdik_joint_bone2d_node(int p_joint_idx) const;
	void set_ccdik_joint_bone_index(int p_joint_idx, int p_bone_idx);
	int get_ccdik_joint_bone_index(int p_joint_idx) const;
	void set_ccdik_joint_rotate_from_joint(int p_joint_idx, bool p_rotate_from_joint);
	bool get_ccdik_joint_rotate_from_joint(int p_joint_idx) const;
	void set_ccdik_joint_enable_constraint(int p_joint_idx, bool p_constraint);
	bool get_ccdik_joint_enable_constraint(int p_joint_idx) const;
	void set_ccdik_joint_constraint_angle_min(int p_joint_idx, float p_angle_min);
	float get_ccdik_joint_constraint_angle_min(int p_joint_idx) const;
	void set_ccdik_joint_constraint_angle_max(int p_joint_idx, float p_angle_max);
	float get_ccdik_joint_constraint_angle_max(int p_joint_idx) const;
	void set_ccdik_joint_constraint_angle_invert(int p_joint_idx, bool p_invert);
	bool get_ccdik_joint_constraint_angle_invert(int p_joint_idx) const;
	void set_ccdik_joint_constraint_in_localspace(int p_joint_idx, bool p_constraint_in_localspace);
	bool get_ccdik_joint_constraint_in_localspace(int p_joint_idx) const;
	void set_ccdik_joint_editor_draw_gizmo(int p_joint_idx, bool p_draw_gizmo);
	bool get_ccdik_joint_editor_draw_gizmo(int p_joint_idx) const;

	// FABRIK accessors.
	int get_fabrik_data_chain_length() const;
	void set_fabrik_data_chain_length(int p_new_length);
	void set_fabrik_joint_bone2d_node(int p_joint_idx, const NodePath &p_target_node);
	NodePath get_fabrik_joint_bone2d_node(int p_joint_idx) const;
	void set_fabrik_joint_bone_index(int p_joint_idx, int p_bone_idx);
	int get_fabrik_joint_bone_index(int p_joint_idx) const;
	void set_fabrik_joint_magnet_position(int p_joint_idx, Vector2 p_magnet_position);
	Vector2 get_fabrik_joint_magnet_position(int p_joint_idx) const;
	void set_fabrik_joint_use_target_rotation(int p_joint_idx, bool p_use_target_rotation);
	bool get_fabrik_joint_use_target_rotation(int p_joint_idx) const;
	void set_chain_tolerance(float p_tolerance);
	float get_chain_tolerance() const;
	void set_chain_max_iterations(int p_iterations);
	int get_chain_max_iterations() const;

	// Jiggle accessors.
	void reset();
	void set_stiffness(float p_stiffness);
	float get_stiffness() const;
	void set_mass(float p_mass);
	float get_mass() const;
	void set_damping(float p_damping);
	float get_damping() const;
	void set_use_gravity(bool p_use_gravity);
	bool get_use_gravity() const;
	void set_gravity(Vector2 p_gravity);
	Vector2 get_gravity() const;
	void set_use_colliders(bool p_use_colliders);
	bool get_use_colliders() const;
	void set_collision_mask(int p_mask);
	int get_collision_mask() const;
	int get_jiggle_data_chain_length() const;
	void set_jiggle_data_chain_length(int p_new_length);
	void set_jiggle_joint_bone2d_node(int p_joint_idx, const NodePath &p_target_node);
	NodePath get_jiggle_joint_bone2d_node(int p_joint_idx) const;
	void set_jiggle_joint_bone_index(int p_joint_idx, int p_bone_idx);
	int get_jiggle_joint_bone_index(int p_joint_idx) const;
	void set_jiggle_joint_override(int p_joint_idx, bool p_override);
	bool get_jiggle_joint_override(int p_joint_idx) const;
	void set_jiggle_joint_stiffness(int p_joint_idx, float p_stiffness);
	float get_jiggle_joint_stiffness(int p_joint_idx) const;
	void set_jiggle_joint_mass(int p_joint_idx, float p_mass);
	float get_jiggle_joint_mass(int p_joint_idx) const;
	void set_jiggle_joint_damping(int p_joint_idx, float p_damping);
	float get_jiggle_joint_damping(int p_joint_idx) const;
	void set_jiggle_joint_use_gravity(int p_joint_idx, bool p_use_gravity);
	bool get_jiggle_joint_use_gravity(int p_joint_idx) const;
	void set_jiggle_joint_gravity(int p_joint_idx, Vector2 p_gravity);
	Vector2 get_jiggle_joint_gravity(int p_joint_idx) const;

	// TwoBoneIK accessors.
	void set_target_minimum_distance(float p_minimum_distance);
	float get_target_minimum_distance() const;
	void set_target_maximum_distance(float p_maximum_distance);
	float get_target_maximum_distance() const;
	void set_flip_bend_direction(bool p_flip_direction);
	bool get_flip_bend_direction() const;
	void set_joint_one_bone2d_node(const NodePath &p_node);
	NodePath get_joint_one_bone2d_node() const;
	void set_joint_one_bone_idx(int p_bone_idx);
	int get_joint_one_bone_idx() const;
	void set_joint_two_bone2d_node(const NodePath &p_node);
	NodePath get_joint_two_bone2d_node() const;
	void set_joint_two_bone_idx(int p_bone_idx);
	int get_joint_two_bone_idx() const;
#ifdef TOOLS_ENABLED
	void set_editor_draw_min_max(bool p_draw);
	bool get_editor_draw_min_max() const;
#endif // TOOLS_ENABLED

	// PhysicalBones accessors.
	int get_physical_bone_chain_length() const;
	void set_physical_bone_chain_length(int p_new_length);
	void set_physical_bone_node(int p_joint_idx, const NodePath &p_path);
	NodePath get_physical_bone_node(int p_joint_idx) const;
	void fetch_physical_bones();
	void start_simulation(const Vector<String> &p_bones = Vector<String>());
	void stop_simulation(const Vector<String> &p_bones = Vector<String>());

	// StackHolder accessors.
	void set_held_modification_stack(Ref<SkeletonModificationStack2D> p_held_stack);
	Ref<SkeletonModificationStack2D> get_held_modification_stack() const;
};

class Skeleton2D;

class Bone2D : public Node2D
{
	friend class Skeleton2D;
#ifdef TOOLS_ENABLED
#endif

	Bone2D* parent_bone = nullptr;
	Skeleton2D* skeleton = nullptr;
	Transform2D rest;

	bool autocalculate_length_and_angle = true;
	real_t length = 16;
	real_t bone_angle = 0;

	int skeleton_index = -1;

	void calculate_length_and_rotation();

#ifdef TOOLS_ENABLED
	RID editor_gizmo_rid;
	bool _editor_get_bone_shape(
		Vector<Vector2>* p_shape, Vector<Vector2>* p_outline_shape, Bone2D* p_other_bone);
	bool _editor_show_bone_gizmo = true;
#endif // TOOLS ENABLED

protected:

public:
	Transform2D cache_transform;
	bool copy_transform_to_cache = true;

	Transform2D get_rest() const;
	void apply_rest();
	Transform2D get_skeleton_rest() const;

	PackedStringArray get_configuration_warnings() const override;

	void set_autocalculate_length_and_angle(bool p_autocalculate);
	bool get_autocalculate_length_and_angle() const;
	void set_length(real_t p_length);
	real_t get_length() const;
	void set_bone_angle(real_t p_angle);
	real_t get_bone_angle() const;

	int get_index_in_skeleton() const;

#ifdef TOOLS_ENABLED
	void _editor_set_show_bone_gizmo(bool p_show_gizmo);
	bool _editor_get_show_bone_gizmo() const;
#endif // TOOLS_ENABLED

	Bone2D();
	~Bone2D();
};

inline Bone2D* node_as_bone_2d(Node* p_node) { return (p_node && (p_node->node_type_flags & Node::NODE_FLAG_BONE_2D)) ? static_cast<Bone2D*>(p_node) : nullptr; }
inline const Bone2D* node_as_bone_2d(const Node* p_node) { return (p_node && (p_node->node_type_flags & Node::NODE_FLAG_BONE_2D)) ? static_cast<const Bone2D*>(p_node) : nullptr; }

class SkeletonModificationStack2D;

class Skeleton2D : public Node2D
{
	friend class Bone2D;
#ifdef TOOLS_ENABLED
#endif

	using Bone = FlatTuple<Bone2D*, int, Transform2D, Transform2D, Transform2D, real_t, bool>;

	LocalVector<Bone> bones;

	bool bone_setup_dirty = true;
	void _make_bone_setup_dirty();
	void _update_bone_setup();

	bool transform_dirty = true;
	void _make_transform_dirty();
	void _update_transform();

	RID skeleton;

	Ref<SkeletonModificationStack2D> modification_stack;

	///////////////////////////////////////////////////////
	// INTERPOLATION
	Camera2D::Node2DInterpolationData _interpolation_data = {{}, {UINT32_MAX, false}};

	void _update_process_mode();
	void _ensure_update_interpolation_data();

protected:
	virtual void _physics_interpolated_changed() override;
	///////////////////////////////////////////////////////

	void _notification(int p_what);
	VOLTAIRE_NOTIFICATION(Skeleton2D, Node2D)

public:
	int get_bone_count() const;
	Bone2D* get_bone(int p_idx);

	RID get_skeleton() const;

	void set_bone_local_pose_override(
		int p_bone_idx, Transform2D p_override, real_t p_amount, bool p_persistent = true);
	Transform2D get_bone_local_pose_override(int p_bone_idx);

	Ref<SkeletonModificationStack2D> get_modification_stack() const;
	void set_modification_stack(Ref<SkeletonModificationStack2D> p_stack);
	void execute_modifications(real_t p_delta, int p_execution_mode);

	Skeleton2D();
	~Skeleton2D();
};

class Line2D : public Node2D
{
public:
	enum LineJointMode
	{
		LINE_JOINT_SHARP = 0,
		LINE_JOINT_BEVEL,
		LINE_JOINT_ROUND
	};

	enum LineCapMode
	{
		LINE_CAP_NONE = 0,
		LINE_CAP_BOX,
		LINE_CAP_ROUND
	};

	enum LineTextureMode
	{
		LINE_TEXTURE_NONE = 0,
		LINE_TEXTURE_TILE,
		LINE_TEXTURE_STRETCH
	};

#ifdef DEBUG_ENABLED
	virtual Rect2 _edit_get_rect() const override;
	virtual bool _edit_use_rect() const override;
	virtual bool _edit_is_selected_on_click(
		const Point2& p_point, double p_tolerance) const override;
#endif

	Line2D();

	void set_points(const Vector<Vector2>& p_points);
	Vector<Vector2> get_points() const;

	void set_point_position(int i, Vector2 pos);
	Vector2 get_point_position(int i) const;

	int get_point_count() const;

	void clear_points();

	void add_point(Vector2 pos, int atpos = -1);
	void remove_point(int i);

	void set_closed(bool p_closed);
	bool is_closed() const;

	void set_width(float width);
	float get_width() const;

	void set_curve(const Ref<Curve>& curve);
	Ref<Curve> get_curve() const;

	void set_default_color(Color color);
	Color get_default_color() const;

	void set_gradient(const Ref<Gradient>& gradient);
	Ref<Gradient> get_gradient() const;

	void set_texture(const Ref<Texture2D>& texture);
	Ref<Texture2D> get_texture() const;

	void set_texture_mode(const LineTextureMode mode);
	LineTextureMode get_texture_mode() const;

	void set_joint_mode(LineJointMode mode);
	LineJointMode get_joint_mode() const;

	void set_begin_cap_mode(LineCapMode mode);
	LineCapMode get_begin_cap_mode() const;

	void set_end_cap_mode(LineCapMode mode);
	LineCapMode get_end_cap_mode() const;

	void set_sharp_limit(float limit);
	float get_sharp_limit() const;

	void set_round_precision(int precision);
	int get_round_precision() const;

	void set_antialiased(bool p_antialiased);
	bool get_antialiased() const;

protected:
	void _notification(int p_what);
	VOLTAIRE_NOTIFICATION(Line2D, Node2D)
	void _draw();

private:
	void _gradient_changed();
	void _curve_changed();

private:
	Vector<Vector2> _points;
	LineJointMode _joint_mode = LINE_JOINT_SHARP;
	LineCapMode _begin_cap_mode = LINE_CAP_NONE;
	LineCapMode _end_cap_mode = LINE_CAP_NONE;
	bool _closed = false;
	float _width = 10.0;
	Ref<Curve> _curve;
	Color _default_color = Color(1, 1, 1);
	Ref<Gradient> _gradient;
	Ref<Texture2D> _texture;
	LineTextureMode _texture_mode = LINE_TEXTURE_NONE;
	float _sharp_limit = 2.f;
	int _round_precision = 8;
	bool _antialiased = false;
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

class LightOccluder2D : public Node2D
{
	RID occluder;
	int mask = 1;
	Ref<OccluderPolygon2D> occluder_polygon;
	bool sdf_collision = false;
	void _poly_changed();

	virtual void _physics_interpolated_changed() override;

protected:

public:
#ifdef DEBUG_ENABLED
	virtual Rect2 _edit_get_rect() const override;
	virtual bool _edit_is_selected_on_click(
		const Point2& p_point, double p_tolerance) const override;
#endif // DEBUG_ENABLED

	void set_occluder_polygon(const Ref<OccluderPolygon2D>& p_polygon);
	Ref<OccluderPolygon2D> get_occluder_polygon() const;

	void set_occluder_light_mask(int p_mask);
	int get_occluder_light_mask() const;

	void set_as_sdf_collision(bool p_enable);
	bool is_set_as_sdf_collision() const;

	PackedStringArray get_configuration_warnings() const override;

	LightOccluder2D();
	~LightOccluder2D();
};

class Parallax2D : public Node2D
{
	static constexpr real_t DEFAULT_LIMIT = 10000000;

	String group_name;
	Size2 scroll_scale = Size2(1, 1);
	Point2 scroll_offset;
	Point2 screen_offset;
	Vector2 repeat_size;
	int repeat_times = 1;
	Point2 limit_begin = Point2(-DEFAULT_LIMIT, -DEFAULT_LIMIT);
	Point2 limit_end = Point2(DEFAULT_LIMIT, DEFAULT_LIMIT);
	Point2 autoscroll;
	bool follow_viewport = true;
	bool ignore_camera_scroll = false;

	void _update_process();
	void _update_repeat();
	void _update_scroll();

protected:
#ifdef TOOLS_ENABLED
	void _edit_set_position(const Point2& p_position) override;
#endif // TOOLS_ENABLED
	void _camera_moved(const Transform2D& p_transform, const Point2& p_screen_offset,
		const Point2& p_adj_screen_offset);
	void _notification(int p_what);
	VOLTAIRE_NOTIFICATION(Parallax2D, Node2D)

public:
	void set_scroll_scale(const Size2& p_scale);
	Size2 get_scroll_scale() const;

	void set_repeat_size(const Size2& p_repeat_size);
	Size2 get_repeat_size() const;

	void set_repeat_times(int p_repeat_times);
	int get_repeat_times() const;

	void set_autoscroll(const Point2& p_autoscroll);
	Point2 get_autoscroll() const;

	void set_scroll_offset(const Point2& p_offset);
	Point2 get_scroll_offset() const;

	void set_screen_offset(const Point2& p_offset);
	Point2 get_screen_offset() const;

	void set_limit_begin(const Point2& p_offset);
	Point2 get_limit_begin() const;

	void set_limit_end(const Point2& p_offset);
	Point2 get_limit_end() const;

	void set_follow_viewport(bool p_follow);
	bool get_follow_viewport();

	void set_ignore_camera_scroll(bool p_ignore);
	bool is_ignore_camera_scroll();

	Parallax2D() = default;
};

class ParallaxLayer : public Node2D
{
	Point2 orig_offset;
	Point2 orig_scale;
	Size2 motion_scale = Size2(1, 1);
	Vector2 motion_offset;
	Vector2 mirroring;
	void _update_mirroring();

protected:
	void _notification(int p_what);
	VOLTAIRE_NOTIFICATION(ParallaxLayer, Node2D)

public:
	void set_motion_offset(const Size2& p_offset);
	Size2 get_motion_offset() const;

	void set_motion_scale(const Size2& p_scale);
	Size2 get_motion_scale() const;

	void set_mirroring(const Size2& p_mirroring);
	Size2 get_mirroring() const;

	void set_base_offset_and_scale(const Point2& p_offset, real_t p_scale);

	PackedStringArray get_configuration_warnings() const override;
	ParallaxLayer() { node_type_flags |= NODE_FLAG_PARALLAX_LAYER; }
};

inline ParallaxLayer* node_as_parallax_layer(Node* p_node) { return (p_node && (p_node->node_type_flags & Node::NODE_FLAG_PARALLAX_LAYER)) ? static_cast<ParallaxLayer*>(p_node) : nullptr; }
inline const ParallaxLayer* node_as_parallax_layer(const Node* p_node) { return (p_node && (p_node->node_type_flags & Node::NODE_FLAG_PARALLAX_LAYER)) ? static_cast<const ParallaxLayer*>(p_node) : nullptr; }

class Timer;

class Path2D : public Node2D
{
	Ref<Curve2D> curve;

	void _curve_changed();

#ifdef DEBUG_ENABLED
	RID debug_mesh_rid;
	RID debug_instance;

	void _debug_create();
	void _debug_update();
	void _debug_free();
#endif // DEBUG_ENABLED

protected:
	void _notification(int p_what);
	VOLTAIRE_NOTIFICATION(Path2D, Node2D)

public:
#ifdef DEBUG_ENABLED
	virtual Rect2 _edit_get_rect() const override;
	virtual bool _edit_use_rect() const override;
	virtual bool _edit_is_selected_on_click(
		const Point2& p_point, double p_tolerance) const override;
#endif

	void set_curve(const Ref<Curve2D>& p_curve);
	Ref<Curve2D> get_curve() const;
};

class PathFollow2D : public Node2D
{
private:
	Path2D* path = nullptr;
	real_t progress = 0.0;
	Timer* update_timer = nullptr;
	real_t h_offset = 0.0;
	real_t v_offset = 0.0;
	bool cubic = true;
	bool loop = true;
	bool rotates = true;

	void _update_transform();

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

	void set_rotation_enabled(bool p_enabled);
	bool is_rotation_enabled() const;

	void set_cubic_interpolation_enabled(bool p_enabled);
	bool is_cubic_interpolation_enabled() const;

	PackedStringArray get_configuration_warnings() const override;
};

class NavigationMeshSourceGeometryData2D;

class NavigationAgent2D final : public Node
{
	Node2D* agent_parent = nullptr;

	RID agent;
	RID map_override;

	bool avoidance_enabled = false;
	uint32_t avoidance_layers = 1;
	uint32_t avoidance_mask = 1;
	real_t avoidance_priority = 1.0;
	uint32_t navigation_layers = 1;
	NavigationPathQueryParameters2D::PathfindingAlgorithm pathfinding_algorithm =
		NavigationPathQueryParameters2D::PathfindingAlgorithm::PATHFINDING_ALGORITHM_ASTAR;
	NavigationPathQueryParameters2D::PathPostProcessing path_postprocessing =
		NavigationPathQueryParameters2D::PathPostProcessing::PATH_POSTPROCESSING_CORRIDORFUNNEL;
	uint32_t path_metadata_flags =
		NavigationPathQueryParameters2D::PathMetadataFlags::PATH_METADATA_INCLUDE_ALL;

	real_t path_desired_distance = 20.0;
	real_t target_desired_distance = 10.0;
	real_t radius = NavigationDefaults2D::AVOIDANCE_AGENT_RADIUS;
	real_t neighbor_distance = NavigationDefaults2D::AVOIDANCE_AGENT_NEIGHBOR_DISTANCE;
	int max_neighbors = NavigationDefaults2D::AVOIDANCE_AGENT_MAX_NEIGHBORS;
	real_t time_horizon_agents = NavigationDefaults2D::AVOIDANCE_AGENT_TIME_HORIZON_AGENTS;
	real_t time_horizon_obstacles = NavigationDefaults2D::AVOIDANCE_AGENT_TIME_HORIZON_OBSTACLES;
	real_t max_speed = NavigationDefaults2D::AVOIDANCE_AGENT_MAX_SPEED;
	real_t path_max_distance = 100.0;
	bool simplify_path = false;
	real_t simplify_epsilon = 0.0;
	float path_return_max_length = 0.0;
	float path_return_max_radius = 0.0;
	int path_search_max_polygons = NavigationDefaults2D::path_search_max_polygons;
	float path_search_max_distance = 0.0;

	Vector2 target_position;

	Ref<NavigationPathQueryParameters2D> navigation_query;
	Ref<NavigationPathQueryResult2D> navigation_result;
	int navigation_path_index = 0;

	Vector2 safe_velocity;

	Vector2 velocity;
	bool velocity_submitted = false;

	Vector2 velocity_forced;
	bool velocity_forced_submitted = false;

	bool target_position_submitted = false;

	bool target_reached = false;
	bool navigation_finished = true;
	bool last_waypoint_reached = false;

	bool debug_enabled = false;
	float debug_path_custom_point_size = 4.0;
	float debug_path_custom_line_width = -1.0;
	bool debug_use_custom = false;
	Color debug_path_custom_color = Color(1.0, 1.0, 1.0, 1.0);

#ifdef DEBUG_ENABLED
	bool debug_path_dirty = true;
	RID debug_path_instance;
#endif // DEBUG_ENABLED

protected:
	void _notification(int p_what);
	VOLTAIRE_NOTIFICATION(NavigationAgent2D, Node)

public:
	NavigationAgent2D();
	~NavigationAgent2D();

	RID get_rid() const { return agent; }

	void set_avoidance_enabled(bool p_enabled);
	bool get_avoidance_enabled() const;

	void set_agent_parent(Node* p_agent_parent);

	void set_navigation_layers(uint32_t p_navigation_layers);
	uint32_t get_navigation_layers() const;

	void set_navigation_layer_value(int p_layer_number, bool p_value);
	bool get_navigation_layer_value(int p_layer_number) const;

	void set_pathfinding_algorithm(
		const NavigationPathQueryParameters2D::PathfindingAlgorithm p_pathfinding_algorithm);

	NavigationPathQueryParameters2D::PathfindingAlgorithm get_pathfinding_algorithm() const
	{
		return pathfinding_algorithm;
	}

	void set_path_postprocessing(
		const NavigationPathQueryParameters2D::PathPostProcessing p_path_postprocessing);

	NavigationPathQueryParameters2D::PathPostProcessing get_path_postprocessing() const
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

	void set_target_position(Vector2 p_position);
	Vector2 get_target_position() const;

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

	Vector2 get_next_path_position();

	Ref<NavigationPathQueryResult2D> get_current_navigation_result() const
	{
		return navigation_result;
	}

	const Vector<Vector2>& get_current_navigation_path() const
	{
		return navigation_result->get_path();
	}

	int get_current_navigation_path_index() const { return navigation_path_index; }

	real_t distance_to_target() const;
	bool is_target_reached() const;
	bool is_target_reachable();
	bool is_navigation_finished();
	Vector2 get_final_position();

	void set_velocity(const Vector2 p_velocity);

	Vector2 get_velocity() { return velocity; }

	void set_velocity_forced(const Vector2 p_velocity);

	void _avoidance_done(Vector2 p_new_velocity);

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

	void set_debug_path_custom_line_width(float p_line_width);
	float get_debug_path_custom_line_width() const;

private:
	bool _is_target_reachable() const;
	Vector2 _get_final_position() const;

	void _update_navigation();
	void _advance_waypoints(const Vector2& p_origin);
	void _request_repath();

	bool _is_last_waypoint() const;
	void _move_to_next_waypoint();
	bool _is_within_waypoint_distance(const Vector2& p_origin) const;
	bool _is_within_target_distance(const Vector2& p_origin) const;

	void _trigger_waypoint_reached();
	void _transition_to_navigation_finished();
	void _transition_to_target_reached();

#ifdef DEBUG_ENABLED
	void _navigation_debug_changed();
	void _update_debug_path();
#endif // DEBUG_ENABLED
};

class NavigationLink2D final : public Node2D
{
	bool enabled = true;
	RID link;
	RID map_override;
	bool bidirectional = true;
	uint32_t navigation_layers = 1;
	Vector2 end_position;
	Vector2 start_position;
	real_t enter_cost = 0.0;
	real_t travel_cost = 1.0;

#ifdef DEBUG_ENABLED
	void _update_debug_mesh();
#endif // DEBUG_ENABLED

protected:
	void _notification(int p_what);
	VOLTAIRE_NOTIFICATION(NavigationLink2D, Node2D)

public:
#ifdef DEBUG_ENABLED
	Rect2 _edit_get_rect() const override;
	bool _edit_is_selected_on_click(
		const Point2& p_point, double p_tolerance) const override;
#endif // DEBUG_ENABLED
	RID get_rid() const;

	void set_enabled(bool p_enabled);

	bool is_enabled() const { return enabled; }

	void set_navigation_map(RID p_navigation_map);
	RID get_navigation_map() const;

	void set_bidirectional(bool p_bidirectional);

	bool is_bidirectional() const { return bidirectional; }

	void set_navigation_layers(uint32_t p_navigation_layers);

	uint32_t get_navigation_layers() const { return navigation_layers; }

	void set_navigation_layer_value(int p_layer_number, bool p_value);
	bool get_navigation_layer_value(int p_layer_number) const;

	void set_start_position(Vector2 p_position);

	Vector2 get_start_position() const { return start_position; }

	void set_end_position(Vector2 p_position);

	Vector2 get_end_position() const { return end_position; }

	void set_global_start_position(Vector2 p_position);
	Vector2 get_global_start_position() const;

	void set_global_end_position(Vector2 p_position);
	Vector2 get_global_end_position() const;

	void set_enter_cost(real_t p_enter_cost);

	real_t get_enter_cost() const { return enter_cost; }

	void set_travel_cost(real_t p_travel_cost);

	real_t get_travel_cost() const { return travel_cost; }

	PackedStringArray get_configuration_warnings() const override;

	NavigationLink2D();
	~NavigationLink2D();

private:
	void _link_enter_navigation_map();
	void _link_exit_navigation_map();
	void _link_update_transform();
};

class NavigationObstacle2D final : public Node2D
{
	RID obstacle;
	RID map_before_pause;
	RID map_override;
	RID map_current;

	real_t radius = 0.0;

	Vector<Vector2> vertices;
	bool vertices_are_clockwise = true;
	bool vertices_are_valid = true;

	bool avoidance_enabled = true;
	uint32_t avoidance_layers = 1;

	Transform2D previous_transform;

	Vector2 velocity;
	Vector2 previous_velocity;
	bool velocity_submitted = false;

	bool affect_navigation_mesh = false;
	bool carve_navigation_mesh = false;

#ifdef DEBUG_ENABLED
private:
	RID debug_canvas_item;
	RID debug_mesh_rid;

	void _update_fake_agent_radius_debug();
	void _update_static_obstacle_debug();
#endif // DEBUG_ENABLED

protected:
	void _notification(int p_what);
	VOLTAIRE_NOTIFICATION(NavigationObstacle2D, Node2D)

public:
	NavigationObstacle2D();
	~NavigationObstacle2D();

	RID get_rid() const { return obstacle; }

	void set_avoidance_enabled(bool p_enabled);
	bool get_avoidance_enabled() const;

	void set_navigation_map(RID p_navigation_map);
	RID get_navigation_map() const;

	void set_radius(real_t p_radius);

	real_t get_radius() const { return radius; }

	void set_vertices(const Vector<Vector2>& p_vertices);

	const Vector<Vector2>& get_vertices() const { return vertices; }

	bool are_vertices_clockwise() const { return vertices_are_clockwise; }

	bool are_vertices_valid() const { return vertices_are_valid; }

	void set_avoidance_layers(uint32_t p_layers);
	uint32_t get_avoidance_layers() const;

	void set_avoidance_mask(uint32_t p_mask);
	uint32_t get_avoidance_mask() const;

	void set_avoidance_layer_value(int p_layer_number, bool p_value);
	bool get_avoidance_layer_value(int p_layer_number) const;

	void set_velocity(const Vector2 p_velocity);

	Vector2 get_velocity() const { return velocity; }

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
	static void navmesh_parse_source_geometry(const Ref<NavigationPolygon>& p_navigation_mesh,
		Ref<NavigationMeshSourceGeometryData2D> p_source_geometry_data, Node* p_node);

private:
	void _update_map(RID p_map);
	void _update_position(const Vector2 p_position);
	void _update_transform();
};

class NavigationRegion2D final : public Node2D
{
	bool enabled = true;
	bool use_edge_connections = true;

	RID region;
	RID map_override;
	uint32_t navigation_layers = 1;
	real_t enter_cost = 0.0;
	real_t travel_cost = 1.0;
	Ref<NavigationPolygon> navigation_polygon;

	void _navigation_polygon_changed();

	Rect2 bounds;

#ifdef DEBUG_ENABLED
private:
	RID debug_mesh_rid;
	RID debug_instance_rid;

	bool debug_mesh_dirty = true;

	void _set_debug_visible(bool p_visible);
	void _update_debug_mesh();
	void _update_debug_edge_connections_mesh();
	void _update_debug_baking_rect();
	void _navigation_map_changed(RID p_map);
	void _navigation_debug_changed();
#endif // DEBUG_ENABLED

protected:
	void _notification(int p_what);
	VOLTAIRE_NOTIFICATION(NavigationRegion2D, Node2D)

public:
#ifdef DEBUG_ENABLED
	Rect2 _edit_get_rect() const override;
	bool _edit_is_selected_on_click(
		const Point2& p_point, double p_tolerance) const override;
#endif // DEBUG_ENABLED
	RID get_rid() const;

	void set_enabled(bool p_enabled);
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

	void set_navigation_polygon(const Ref<NavigationPolygon>& p_navigation_polygon);
	Ref<NavigationPolygon> get_navigation_polygon() const;

	PackedStringArray get_configuration_warnings() const override;

	void bake_navigation_polygon(bool p_on_thread);
	void _bake_finished();
	bool is_baking() const;

	Rect2 get_bounds() const { return bounds; }

	NavigationRegion2D();
	~NavigationRegion2D();

private:
	void _update_bounds();
	void _region_enter_navigation_map();
	void _region_exit_navigation_map();
	void _region_update_transform();
};

#include "core/io/ip.hh"
#include "core/string/ustring.hh"
#include "core/io/ip.hh"
#include "core/templates/rb_set.hh"

#ifndef PHYSICS_2D_DISABLED

#endif // PHYSICS_2D_DISABLED

#ifndef NAVIGATION_2D_DISABLED

#endif // NAVIGATION_2D_DISABLED

#ifndef DISABLE_DEPRECATED
#endif

class TileMap;
class TileSetSource;
class TileData;

union TileMapCell
{
	int16_t _i16[4];
	uint64_t _u64t;

	static uint32_t hash(const TileMapCell& p_hash) { return hash_one_uint64(p_hash._u64t); }

	TileMapCell(int p_source_id = -1, Vector2i p_atlas_coords = Vector2i(-1, -1),
		int p_alternative_tile = -1)
	{ // default are INVALID_SOURCE, INVALID_ATLAS_COORDS, INVALID_TILE_ALTERNATIVE
		_i16[0] = p_source_id;
		set_atlas_coords(p_atlas_coords);
		_i16[3] = p_alternative_tile;
	}

	Vector2i get_atlas_coords() const { return Vector2i(_i16[1], _i16[2]); }

	void set_atlas_coords(const Vector2i& r_coords)
	{
		_i16[1] = r_coords.x;
		_i16[2] = r_coords.y;
	}

	bool operator<(const TileMapCell& p_other) const
	{
		if (_i16[0] == p_other._i16[0]) {
			if (_i16[1] == p_other._i16[1]) {
				if (_i16[2] == p_other._i16[2]) {
					return _i16[3] < p_other._i16[3];
				}
				else {
					return _i16[2] < p_other._i16[2];
				}
			}
			else {
				return _i16[1] < p_other._i16[1];
			}
		}
		else {
			return _i16[0] < p_other._i16[0];
		}
	}

	bool operator!=(const TileMapCell& p_other) const
	{
		return !(_i16[0] == p_other._i16[0] && _i16[1] == p_other._i16[1] &&
				 _i16[2] == p_other._i16[2] && _i16[3] == p_other._i16[3]);
	}

	bool operator==(const TileMapCell& p_other) const
	{
		return _i16[0] == p_other._i16[0] && _i16[1] == p_other._i16[1] &&
			   _i16[2] == p_other._i16[2] && _i16[3] == p_other._i16[3];
	}
};

class TileMapPattern : public Resource
{
	Size2i size;
	HashMap<Vector2i, TileMapCell> pattern;

	void _set_tile_data(const Vector<int>& p_data);
	Vector<int> _get_tile_data() const;

public:
	void set_cell(const Vector2i& p_coords, int p_source_id, const Vector2i p_atlas_coords,
		int p_alternative_tile = 0);
	bool has_cell(const Vector2i& p_coords) const;
	void remove_cell(const Vector2i& p_coords, bool p_update_size = true);
	int get_cell_source_id(const Vector2i& p_coords) const;
	Vector2i get_cell_atlas_coords(const Vector2i& p_coords) const;
	int get_cell_alternative_tile(const Vector2i& p_coords) const;

	const HashMap<Vector2i, TileMapCell>& get_pattern() const { return pattern; }

	TypedArray<Vector2i> get_used_cells() const;

	Size2i get_size() const;
	void set_size(const Size2i& p_size);
	bool is_empty() const;

	void clear();
};

class TileSet : public Resource
{

public:
	static const int INVALID_SOURCE; // -1;

	enum CellNeighbor
	{
		CELL_NEIGHBOR_RIGHT_SIDE = 0,
		CELL_NEIGHBOR_RIGHT_CORNER,
		CELL_NEIGHBOR_BOTTOM_RIGHT_SIDE,
		CELL_NEIGHBOR_BOTTOM_RIGHT_CORNER,
		CELL_NEIGHBOR_BOTTOM_SIDE,
		CELL_NEIGHBOR_BOTTOM_CORNER,
		CELL_NEIGHBOR_BOTTOM_LEFT_SIDE,
		CELL_NEIGHBOR_BOTTOM_LEFT_CORNER,
		CELL_NEIGHBOR_LEFT_SIDE,
		CELL_NEIGHBOR_LEFT_CORNER,
		CELL_NEIGHBOR_TOP_LEFT_SIDE,
		CELL_NEIGHBOR_TOP_LEFT_CORNER,
		CELL_NEIGHBOR_TOP_SIDE,
		CELL_NEIGHBOR_TOP_CORNER,
		CELL_NEIGHBOR_TOP_RIGHT_SIDE,
		CELL_NEIGHBOR_TOP_RIGHT_CORNER,
		CELL_NEIGHBOR_MAX,
	};

	static const char* CELL_NEIGHBOR_ENUM_TO_TEXT[];

	enum TerrainMode
	{
		TERRAIN_MODE_MATCH_CORNERS_AND_SIDES = 0,
		TERRAIN_MODE_MATCH_CORNERS,
		TERRAIN_MODE_MATCH_SIDES,
	};

	enum TileShape
	{
		TILE_SHAPE_SQUARE,
		TILE_SHAPE_ISOMETRIC,
		TILE_SHAPE_HALF_OFFSET_SQUARE,
		TILE_SHAPE_HEXAGON,
	};

	enum TileLayout
	{
		TILE_LAYOUT_STACKED,
		TILE_LAYOUT_STACKED_OFFSET,
		TILE_LAYOUT_STAIRS_RIGHT,
		TILE_LAYOUT_STAIRS_DOWN,
		TILE_LAYOUT_DIAMOND_RIGHT,
		TILE_LAYOUT_DIAMOND_DOWN,
	};

	enum TileOffsetAxis
	{
		TILE_OFFSET_AXIS_HORIZONTAL,
		TILE_OFFSET_AXIS_VERTICAL,
	};


	class TerrainsPattern
	{
		bool valid = false;
		int terrain = -1;
		int bits[TileSet::CELL_NEIGHBOR_MAX] = {};
		bool is_valid_bit[TileSet::CELL_NEIGHBOR_MAX] = {};

		int not_empty_terrains_count = 0;

	public:
		bool is_valid() const;
		bool is_erase_pattern() const;

		bool operator<(const TerrainsPattern& p_terrains_pattern) const;
		bool operator==(const TerrainsPattern& p_terrains_pattern) const;

		bool operator!=(const TerrainsPattern& p_terrains_pattern) const
		{
			return !operator==(p_terrains_pattern);
		}

		void set_terrain(int p_terrain);
		int get_terrain() const;

		void set_terrain_peering_bit(TileSet::CellNeighbor p_peering_bit, int p_terrain);
		int get_terrain_peering_bit(TileSet::CellNeighbor p_peering_bit) const;

		TerrainsPattern(const TileSet* p_tile_set, int p_terrain_set);

		TerrainsPattern() {}
	};

private:
	// --- TileSet data ---
	// Basic shape and layout.
	TileShape tile_shape = TILE_SHAPE_SQUARE;
	TileLayout tile_layout = TILE_LAYOUT_STACKED;
	TileOffsetAxis tile_offset_axis = TILE_OFFSET_AXIS_HORIZONTAL;
	Size2i tile_size = Size2i(16, 16); // Size2(64, 64);

	// Rendering.
	bool uv_clipping = false;

	using OcclusionLayer = Pair<uint32_t, bool>;

	Vector<OcclusionLayer> occlusion_layers;

	Ref<ArrayMesh> tile_lines_mesh;
	Ref<ArrayMesh> tile_filled_mesh;
	mutable bool tile_meshes_dirty = true;

	// Terrains
	using Terrain = Pair<String, Color>;
	using TerrainSet = Pair<TerrainMode, Vector<Terrain>>;

	Vector<TerrainSet> terrain_sets;

	HashMap<TerrainMode, Ref<ArrayMesh>> terrain_meshes;
	HashMap<TerrainMode, HashMap<CellNeighbor, Ref<ArrayMesh>>> terrain_peering_bits_meshes;
	bool terrain_bits_meshes_dirty = true;

	LocalVector<RBMap<TileSet::TerrainsPattern, RBSet<TileMapCell>>>
		per_terrain_pattern_tiles; // Cached data.
	bool terrains_cache_dirty = true;
	void _update_terrains_cache();

	// Navigation
	Vector<uint32_t> navigation_layers;

	HashMap<String, int> custom_data_layers_by_name;

	// Per Atlas source data.
	HashMap<int, Ref<TileSetSource>> sources;
	Vector<int> source_ids;
	int next_source_id = 0;
	// ---------------------

	LocalVector<Ref<TileMapPattern>> patterns;

	void _compute_next_source_id();
	void _source_changed();

	// Tile proxies
	RBMap<int, int> source_level_proxies;

	// Helpers
	Vector<Point2> _get_square_terrain_polygon(Vector2i p_size);
	Vector<Point2> _get_square_corner_or_side_terrain_peering_bit_polygon(
		Vector2i p_size, TileSet::CellNeighbor p_bit);
	Vector<Point2> _get_square_corner_terrain_peering_bit_polygon(
		Vector2i p_size, TileSet::CellNeighbor p_bit);
	Vector<Point2> _get_square_side_terrain_peering_bit_polygon(
		Vector2i p_size, TileSet::CellNeighbor p_bit);

	Vector<Point2> _get_isometric_terrain_polygon(Vector2i p_size);
	Vector<Point2> _get_isometric_corner_or_side_terrain_peering_bit_polygon(
		Vector2i p_size, TileSet::CellNeighbor p_bit);
	Vector<Point2> _get_isometric_corner_terrain_peering_bit_polygon(
		Vector2i p_size, TileSet::CellNeighbor p_bit);
	Vector<Point2> _get_isometric_side_terrain_peering_bit_polygon(
		Vector2i p_size, TileSet::CellNeighbor p_bit);

	Vector<Point2> _get_half_offset_terrain_polygon(
		Vector2i p_size, float p_overlap, TileSet::TileOffsetAxis p_offset_axis);
	Vector<Point2> _get_half_offset_corner_or_side_terrain_peering_bit_polygon(Vector2i p_size,
		float p_overlap, TileSet::TileOffsetAxis p_offset_axis, TileSet::CellNeighbor p_bit);
	Vector<Point2> _get_half_offset_corner_terrain_peering_bit_polygon(Vector2i p_size,
		float p_overlap, TileSet::TileOffsetAxis p_offset_axis, TileSet::CellNeighbor p_bit);
	Vector<Point2> _get_half_offset_side_terrain_peering_bit_polygon(Vector2i p_size,
		float p_overlap, TileSet::TileOffsetAxis p_offset_axis, TileSet::CellNeighbor p_bit);

protected:
public:
	// --- Accessors for TileSet data ---

	// -- Shape and layout --
	void set_tile_shape(TileShape p_shape);
	TileShape get_tile_shape() const;
	void set_tile_layout(TileLayout p_layout);
	TileLayout get_tile_layout() const;
	void set_tile_offset_axis(TileOffsetAxis p_alignment);
	TileOffsetAxis get_tile_offset_axis() const;
	void set_tile_size(Size2i p_size);
	Size2i get_tile_size() const;

	// -- Sources management --
	int get_next_source_id() const;
	int get_source_count() const;
	int get_source_id(int p_index) const;
	int add_source(Ref<TileSetSource> p_tile_set_source, int p_source_id_override = -1);
	void set_source_id(int p_source_id, int p_new_id);
	void remove_source(int p_source_id);
	void remove_source_ptr(TileSetSource* p_tile_set_source); // Not exposed
	bool has_source(int p_source_id) const;
	Ref<TileSetSource> get_source(int p_source_id) const;

	// Rendering
	void set_uv_clipping(bool p_uv_clipping);
	bool is_uv_clipping() const;

	int get_occlusion_layers_count() const;
	void add_occlusion_layer(int p_index = -1);
	void move_occlusion_layer(int p_from_index, int p_to_pos);
	void remove_occlusion_layer(int p_index);
	void set_occlusion_layer_light_mask(int p_layer_index, int p_light_mask);
	int get_occlusion_layer_light_mask(int p_layer_index) const;
	void set_occlusion_layer_sdf_collision(int p_layer_index, bool p_sdf_collision);
	bool get_occlusion_layer_sdf_collision(int p_layer_index) const;

#ifndef PHYSICS_2D_DISABLED
	// Physics
	int get_physics_layers_count() const;
	void add_physics_layer(int p_index = -1);
	void move_physics_layer(int p_from_index, int p_to_pos);
	void remove_physics_layer(int p_index);
	void set_physics_layer_collision_layer(int p_layer_index, uint32_t p_layer);
	uint32_t get_physics_layer_collision_layer(int p_layer_index) const;
	void set_physics_layer_collision_mask(int p_layer_index, uint32_t p_mask);
	uint32_t get_physics_layer_collision_mask(int p_layer_index) const;
	void set_physics_layer_collision_priority(int p_layer_index, real_t p_priority);
	real_t get_physics_layer_collision_priority(int p_layer_index) const;
	void set_physics_layer_physics_material(
		int p_layer_index, Ref<PhysicsMaterial> p_physics_material);
	Ref<PhysicsMaterial> get_physics_layer_physics_material(int p_layer_index) const;
#endif // PHYSICS_2D_DISABLED

	// Terrain sets
	int get_terrain_sets_count() const;
	void add_terrain_set(int p_index = -1);
	void move_terrain_set(int p_from_index, int p_to_pos);
	void remove_terrain_set(int p_index);
	void set_terrain_set_mode(int p_terrain_set, TerrainMode p_terrain_mode);
	TerrainMode get_terrain_set_mode(int p_terrain_set) const;

	// Terrains
	int get_terrains_count(int p_terrain_set) const;
	void add_terrain(int p_terrain_set, int p_index = -1);
	void move_terrain(int p_terrain_set, int p_from_index, int p_to_pos);
	void remove_terrain(int p_terrain_set, int p_index);
	void clear_terrains(int p_terrain_set);
	void set_terrain_name(int p_terrain_set, int p_terrain_index, String p_name);
	String get_terrain_name(int p_terrain_set, int p_terrain_index) const;
	void set_terrain_color(int p_terrain_set, int p_terrain_index, Color p_color);
	Color get_terrain_color(int p_terrain_set, int p_terrain_index) const;
	bool is_valid_terrain_peering_bit_for_mode(
		TileSet::TerrainMode p_terrain_mode, TileSet::CellNeighbor p_peering_bit) const;
	bool is_valid_terrain_peering_bit(int p_terrain_set, TileSet::CellNeighbor p_peering_bit) const;

#ifndef NAVIGATION_2D_DISABLED
	// Navigation
	int get_navigation_layers_count() const;
	void add_navigation_layer(int p_index = -1);
	void move_navigation_layer(int p_from_index, int p_to_pos);
	void remove_navigation_layer(int p_index);
	void set_navigation_layer_layers(int p_layer_index, uint32_t p_layers);
	uint32_t get_navigation_layer_layers(int p_layer_index) const;
	void set_navigation_layer_layer_value(int p_layer_index, int p_layer_number, bool p_value);
	bool get_navigation_layer_layer_value(int p_layer_index, int p_layer_number) const;
#endif // NAVIGATION_2D_DISABLED

	// Custom data
	int get_custom_data_layers_count() const;
	void add_custom_data_layer(int p_index = -1);
	void move_custom_data_layer(int p_from_index, int p_to_pos);
	void remove_custom_data_layer(int p_index);
	int get_custom_data_layer_by_name(String p_value) const;
	void set_custom_data_layer_name(int p_layer_id, String p_value);
	bool has_custom_data_layer_by_name(const String& p_value) const;
	String get_custom_data_layer_name(int p_layer_id) const;

	// Tiles proxies.
	void set_source_level_tile_proxy(int p_source_from, int p_source_to);
	int get_source_level_tile_proxy(int p_source_from);
	bool has_source_level_tile_proxy(int p_source_from);
	void remove_source_level_tile_proxy(int p_source_from);

	void set_coords_level_tile_proxy(
		int p_source_from, Vector2i p_coords_from, int p_source_to, Vector2i p_coords_to);
	bool has_coords_level_tile_proxy(int p_source_from, Vector2i p_coords_from);
	void remove_coords_level_tile_proxy(int p_source_from, Vector2i p_coords_from);

	void set_alternative_level_tile_proxy(int p_source_from, Vector2i p_coords_from,
		int p_alternative_from, int p_source_to, Vector2i p_coords_to, int p_alternative_to);
	bool has_alternative_level_tile_proxy(
		int p_source_from, Vector2i p_coords_from, int p_alternative_from);
	void remove_alternative_level_tile_proxy(
		int p_source_from, Vector2i p_coords_from, int p_alternative_from);

	void cleanup_invalid_tile_proxies();
	void clear_tile_proxies();

	// Patterns.
	int add_pattern(Ref<TileMapPattern> p_pattern, int p_index = -1);
	Ref<TileMapPattern> get_pattern(int p_index);
	void remove_pattern(int p_index);
	int get_patterns_count();

	// Terrains.
	RBSet<TerrainsPattern> get_terrains_pattern_set(int p_terrain_set);
	RBSet<TileMapCell> get_tiles_for_terrains_pattern(
		int p_terrain_set, TerrainsPattern p_terrain_tile_pattern);
	TileMapCell get_random_tile_from_terrains_pattern(
		int p_terrain_set, TerrainsPattern p_terrain_tile_pattern);

	// Helpers
	Vector<Vector2> get_tile_shape_polygon() const;
	void draw_tile_shape(CanvasItem* p_canvas_item, Transform2D p_transform, Color p_color,
		bool p_filled = false, Ref<Texture2D> p_texture = Ref<Texture2D>()) const;

	// Used by TileMap/TileMapLayer
	Vector2 map_to_local(const Vector2i& p_pos) const;
	Vector2i local_to_map(const Vector2& p_pos) const;
	bool is_existing_neighbor(TileSet::CellNeighbor p_cell_neighbor) const;
	Vector2i get_neighbor_cell(
		const Vector2i& p_coords, TileSet::CellNeighbor p_cell_neighbor) const;
	TypedArray<Vector2i> get_surrounding_cells(const Vector2i& p_coords) const;
	Vector2i map_pattern(const Vector2i& p_position_in_tilemap, const Vector2i& p_coords_in_pattern,
		Ref<TileMapPattern> p_pattern) const;
	void draw_cells_outline(CanvasItem* p_canvas_item, const RBSet<Vector2i>& p_cells,
		Color p_color, Transform2D p_transform = Transform2D()) const;

	Vector<Point2> get_terrain_polygon(int p_terrain_set);
	Vector<Point2> get_terrain_peering_bit_polygon(int p_terrain_set, TileSet::CellNeighbor p_bit);
	void draw_terrains(
		CanvasItem* p_canvas_item, Transform2D p_transform, const TileData* p_tile_data);
	Vector<Vector<Ref<Texture2D>>> generate_terrains_icons(Size2i p_size);

	// Resource management
	virtual void reset_state() override;

	// Helpers.
	static Vector2i transform_coords_layout(const Vector2i& p_coords,
		TileSet::TileOffsetAxis p_offset_axis, TileSet::TileLayout p_from_layout,
		TileSet::TileLayout p_to_layout);

	TileSet();
	~TileSet();
};

class TileSetSource final : public Resource
{
public:
	enum Kind
	{
		KIND_ATLAS = 0,
		KIND_SCENES_COLLECTION,
	};

	enum TileAnimationMode
	{
		TILE_ANIMATION_MODE_DEFAULT,
		TILE_ANIMATION_MODE_RANDOM_START_TIMES,
		TILE_ANIMATION_MODE_MAX,
	};

	enum TransformBits
	{
		TRANSFORM_FLIP_H = 1 << 12,
		TRANSFORM_FLIP_V = 1 << 13,
		TRANSFORM_TRANSPOSE = 1 << 14,
	};

	static const int16_t UNTRANSFORM_MASK =
		~(TRANSFORM_FLIP_H + TRANSFORM_FLIP_V + TRANSFORM_TRANSPOSE);

	static const Vector2i INVALID_ATLAS_COORDS; // Vector2i(-1, -1);
	static const int INVALID_TILE_ALTERNATIVE;	// -1;

	// Atlas tile size, animation frames, and alternative TileData entries.
	struct TileAlternativesData
	{
		Vector2i size_in_atlas = Vector2i(1, 1);
		Vector2i texture_offset;
		int animation_columns = 0;
		Vector2i animation_separation;
		real_t animation_speed = 1.0;
		TileAnimationMode animation_mode = TILE_ANIMATION_MODE_DEFAULT;
		LocalVector<real_t> animation_frames_durations;
		HashMap<int, TileData*> alternatives;
		Vector<int> alternatives_ids;
		int next_alternative_id = 1;
	};

	// Texture-atlas tile source state (KIND_ATLAS).
	struct AtlasData
	{
		Ref<Texture2D> texture;
		Vector2i margins;
		Vector2i separation;
		Size2i texture_region_size = Size2i(16, 16);
		HashMap<Vector2i, TileAlternativesData> tiles;
		Vector<Vector2i> tiles_ids;
		HashMap<Vector2i, Vector2i> coords_mapping_cache;
		bool use_texture_padding = true;
		Ref<CanvasTexture> padded_texture;
		bool padded_texture_needs_update = false;
	};

	// PackedScene collection tile source state (KIND_SCENES_COLLECTION).
	struct ScenesCollectionData
	{
		struct SceneData
		{
			Ref<PackedScene> scene;
			bool display_placeholder = false;
		};

		Vector<int> scenes_ids;
		HashMap<int, SceneData> scenes;
		int next_scene_id = 1;
	};

private:
	Kind kind = KIND_ATLAS;
	const TileSet* tile_set = nullptr;
	bool initializing = true;
	AtlasData* atlas_data = nullptr;
	ScenesCollectionData* scenes_data = nullptr;

	TileData* _get_atlas_tile_data(Vector2i p_atlas_coords, int p_alternative_tile);
	const TileData* _get_atlas_tile_data(Vector2i p_atlas_coords, int p_alternative_tile) const;
	void _compute_next_alternative_id(const Vector2i p_atlas_coords);
	void _compute_next_scene_alternative_id();
	void _clear_coords_mapping_cache(Vector2i p_atlas_coords);
	void _create_coords_mapping_cache(Vector2i p_atlas_coords);
	void _queue_update_padded_texture();
	Ref<ImageTexture> _create_padded_image_texture(const Ref<Texture2D>& p_source);
	void _update_padded_texture();
	void _try_emit_changed();

public:
	Kind get_source_kind() const { return kind; }

	// Not exposed.
	void set_tile_set(const TileSet* p_tile_set);
	TileSet* get_tile_set() const;
	void notify_tile_data_properties_should_change();
	void add_occlusion_layer(int p_index);
	void move_occlusion_layer(int p_from_index, int p_to_pos);
	void remove_occlusion_layer(int p_index);
	void add_physics_layer(int p_index);
	void move_physics_layer(int p_from_index, int p_to_pos);
	void remove_physics_layer(int p_index);
	void add_terrain_set(int p_index);
	void move_terrain_set(int p_from_index, int p_to_pos);
	void remove_terrain_set(int p_index);
	void add_terrain(int p_terrain_set, int p_index);
	void move_terrain(int p_terrain_set, int p_from_index, int p_to_pos);
	void remove_terrain(int p_terrain_set, int p_index);
	void add_navigation_layer(int p_index);
	void move_navigation_layer(int p_from_index, int p_to_pos);
	void remove_navigation_layer(int p_index);
	void add_custom_data_layer(int p_index);
	void move_custom_data_layer(int p_from_index, int p_to_pos);
	void remove_custom_data_layer(int p_index);
	void reset_state() override;

	// Shared tiles & alternative tiles API.
	int get_tiles_count() const;
	Vector2i get_tile_id(int p_index) const;
	bool has_tile(Vector2i p_atlas_coords) const;
	int get_alternative_tiles_count(const Vector2i p_atlas_coords) const;
	int get_alternative_tile_id(const Vector2i p_atlas_coords, int p_index) const;
	bool has_alternative_tile(const Vector2i p_atlas_coords, int p_alternative_tile) const;

	// KIND_ATLAS API.
	void set_texture(Ref<Texture2D> p_texture);
	Ref<Texture2D> get_texture() const;
	void set_margins(Vector2i p_margins);
	Vector2i get_margins() const;
	void set_separation(Vector2i p_separation);
	Vector2i get_separation() const;
	void set_texture_region_size(Vector2i p_tile_size);
	Vector2i get_texture_region_size() const;

	void set_use_texture_padding(bool p_use_padding);
	bool get_use_texture_padding() const;

	void create_tile(const Vector2i p_atlas_coords, const Vector2i p_size = Vector2i(1, 1));
	void remove_tile(Vector2i p_atlas_coords);
	void move_tile_in_atlas(Vector2i p_atlas_coords,
		Vector2i p_new_atlas_coords = INVALID_ATLAS_COORDS, Vector2i p_new_size = Vector2i(-1, -1));
	Vector2i get_tile_size_in_atlas(Vector2i p_atlas_coords) const;

	bool has_room_for_tile(Vector2i p_atlas_coords, Vector2i p_size, int p_animation_columns,
		Vector2i p_animation_separation, int p_frames_count,
		Vector2i p_ignored_tile = INVALID_ATLAS_COORDS) const;
	PackedVector2Array get_tiles_to_be_removed_on_change(Ref<Texture2D> p_texture,
		Vector2i p_margins, Vector2i p_separation, Vector2i p_texture_region_size);
	Vector2i get_tile_at_coords(Vector2i p_atlas_coords) const;

	bool has_tiles_outside_texture() const;
	Vector<Vector2i> get_tiles_outside_texture() const;
	void clear_tiles_outside_texture();

	void set_tile_animation_columns(const Vector2i p_atlas_coords, int p_frame_columns);
	int get_tile_animation_columns(const Vector2i p_atlas_coords) const;
	void set_tile_animation_separation(const Vector2i p_atlas_coords, const Vector2i p_separation);
	Vector2i get_tile_animation_separation(const Vector2i p_atlas_coords) const;
	void set_tile_animation_speed(const Vector2i p_atlas_coords, real_t p_speed);
	real_t get_tile_animation_speed(const Vector2i p_atlas_coords) const;
	void set_tile_animation_mode(const Vector2i p_atlas_coords, const TileAnimationMode p_mode);
	TileAnimationMode get_tile_animation_mode(const Vector2i p_atlas_coords) const;
	void set_tile_animation_frames_count(const Vector2i p_atlas_coords, int p_frames_count);
	int get_tile_animation_frames_count(const Vector2i p_atlas_coords) const;
	void set_tile_animation_frame_duration(
		const Vector2i p_atlas_coords, int p_frame_index, real_t p_duration);
	real_t get_tile_animation_frame_duration(
		const Vector2i p_atlas_coords, int p_frame_index) const;
	real_t get_tile_animation_total_duration(const Vector2i p_atlas_coords) const;

	int create_alternative_tile(const Vector2i p_atlas_coords, int p_alternative_id_override = -1);
	void remove_alternative_tile(const Vector2i p_atlas_coords, int p_alternative_tile);
	void set_alternative_tile_id(
		const Vector2i p_atlas_coords, int p_alternative_tile, int p_new_id);
	int get_next_alternative_tile_id(const Vector2i p_atlas_coords) const;

	TileData* get_tile_data(const Vector2i p_atlas_coords, int p_alternative_tile) const;

	Vector2i get_atlas_grid_size() const;
	Rect2i get_tile_texture_region(Vector2i p_atlas_coords, int p_frame = 0) const;
	bool is_position_in_tile_texture_region(
		const Vector2i p_atlas_coords, int p_alternative_tile, Vector2 p_position) const;
	bool is_rect_in_tile_texture_region(
		const Vector2i p_atlas_coords, int p_alternative_tile, Rect2 p_rect) const;

	static int alternative_no_transform(int p_alternative_id);

	Ref<Texture2D> get_runtime_texture() const;
	Rect2i get_runtime_tile_texture_region(Vector2i p_atlas_coords, int p_frame = 0) const;

	// KIND_SCENES_COLLECTION API.
	int get_scene_tiles_count() { return get_alternative_tiles_count(Vector2i()); }
	int get_scene_tile_id(int p_index) { return get_alternative_tile_id(Vector2i(), p_index); }
	bool has_scene_tile_id(int p_id) { return has_alternative_tile(Vector2i(), p_id); }

	int create_scene_tile(
		Ref<PackedScene> p_packed_scene = Ref<PackedScene>(), int p_id_override = -1);
	void set_scene_tile_id(int p_id, int p_new_id);
	void set_scene_tile_scene(int p_id, Ref<PackedScene> p_packed_scene);
	Ref<PackedScene> get_scene_tile_scene(int p_id) const;
	void set_scene_tile_display_placeholder(int p_id, bool p_packed_scene);
	bool get_scene_tile_display_placeholder(int p_id) const;
	void remove_scene_tile(int p_id);
	int get_next_scene_tile_id() const;

	TileSetSource(Kind p_kind = KIND_ATLAS);
	~TileSetSource();
};

using TileSetAtlasSource = TileSetSource;
using TileSetScenesCollectionSource = TileSetSource;

class TileData
{
private:
	const TileSet* tile_set = nullptr;
	bool allow_transform = true;

	// Rendering
	bool flip_h = false;
	bool flip_v = false;
	bool transpose = false;
	Vector2i texture_origin;
	Ref<Material> material;
	Color modulate = Color(1.0, 1.0, 1.0, 1.0);
	int z_index = 0;
	int y_sort_origin = 0;

	using PolygonOccluderTileData = Pair<Ref<OccluderPolygon2D>, HashMap<int, Ref<OccluderPolygon2D>>>;
	mutable Vector<Vector<PolygonOccluderTileData>> occluders;

#ifndef PHYSICS_2D_DISABLED
	int physics_layers_count = 0;
#endif // PHYSICS_2D_DISABLED

	// Terrain
	int terrain_set = -1;
	int terrain = -1;
	int terrain_peering_bits[16] = {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1};

#ifndef NAVIGATION_2D_DISABLED
	// Navigation
	using NavigationLayerTileData = Pair<Ref<NavigationPolygon>, HashMap<int, Ref<NavigationPolygon>>>;
	mutable Vector<NavigationLayerTileData> navigation;
#endif // NAVIGATION_2D_DISABLED

	// Misc
	double probability = 1.0;

#ifndef DISABLE_DEPRECATED
#ifndef NAVIGATION_2D_DISABLED
	Ref<NavigationPolygon> _get_navigation_polygon_bind_compat_84660(int p_layer_id) const;
#endif // NAVIGATION_2D_DISABLED
	Ref<OccluderPolygon2D> _get_occluder_bind_compat_84660(int p_layer_id) const;

	static void _bind_compatibility_methods();
#endif

public:
	// Not exposed.
	void set_tile_set(const TileSet* p_tile_set);
	void notify_tile_data_properties_should_change();
	void add_occlusion_layer(int p_index);
	void move_occlusion_layer(int p_from_index, int p_to_pos);
	void remove_occlusion_layer(int p_index);
#ifndef PHYSICS_2D_DISABLED
	void add_physics_layer(int p_index);
	void move_physics_layer(int p_from_index, int p_to_pos);
	void remove_physics_layer(int p_index);
#endif // PHYSICS_2D_DISABLED
	void add_terrain_set(int p_index);
	void move_terrain_set(int p_from_index, int p_to_pos);
	void remove_terrain_set(int p_index);
	void add_terrain(int p_terrain_set, int p_index);
	void move_terrain(int p_terrain_set, int p_from_index, int p_to_pos);
	void remove_terrain(int p_terrain_set, int p_index);
	void add_navigation_layer(int p_index);
	void move_navigation_layer(int p_from_index, int p_to_pos);
	void remove_navigation_layer(int p_index);
	void add_custom_data_layer(int p_index);
	void move_custom_data_layer(int p_from_index, int p_to_pos);
	void remove_custom_data_layer(int p_index);
	void set_allow_transform(bool p_allow_transform);
	bool is_allowing_transform() const;

	// To duplicate a TileData object, needed for runtiume update.
	TileData* duplicate();

	// Rendering
	void set_flip_h(bool p_flip_h);
	bool get_flip_h() const;
	void set_flip_v(bool p_flip_v);
	bool get_flip_v() const;
	void set_transpose(bool p_transpose);
	bool get_transpose() const;

	void set_texture_origin(Vector2i p_texture_origin);
	Vector2i get_texture_origin() const;
	void set_material(Ref<Material> p_material);
	Ref<Material> get_material() const;
	void set_modulate(Color p_modulate);
	Color get_modulate() const;
	void set_z_index(int p_z_index);
	int get_z_index() const;
	void set_y_sort_origin(int p_y_sort_origin);
	int get_y_sort_origin() const;

#ifndef DISABLE_DEPRECATED
	void set_occluder(int p_layer_id, Ref<OccluderPolygon2D> p_occluder_polygon);
	Ref<OccluderPolygon2D> get_occluder(int p_layer_id, bool p_flip_h = false,
		bool p_flip_v = false, bool p_transpose = false) const;
#endif // DISABLE_DEPRECATED

	void set_occluder_polygons_count(int p_layer_id, int p_polygons_count);
	int get_occluder_polygons_count(int p_layer_id) const;
	void add_occluder_polygon(int p_layer_id);
	void remove_occluder_polygon(int p_layer_id, int p_polygon_index);
	void set_occluder_polygon(
		int p_layer_id, int p_polygon_index, const Ref<OccluderPolygon2D>& p_occluder_polygon);
	Ref<OccluderPolygon2D> get_occluder_polygon(int p_layer_id, int p_polygon_index,
		bool p_flip_h = false, bool p_flip_v = false, bool p_transpose = false) const;

#ifndef PHYSICS_2D_DISABLED
	// Physics
	void set_constant_linear_velocity(int p_layer_id, const Vector2& p_velocity);
	Vector2 get_constant_linear_velocity(int p_layer_id) const;
	void set_constant_angular_velocity(int p_layer_id, real_t p_velocity);
	real_t get_constant_angular_velocity(int p_layer_id) const;
	void set_collision_polygons_count(int p_layer_id, int p_shapes_count);
	int get_collision_polygons_count(int p_layer_id) const;
	void add_collision_polygon(int p_layer_id);
	void remove_collision_polygon(int p_layer_id, int p_polygon_index);
	void set_collision_polygon_points(
		int p_layer_id, int p_polygon_index, Vector<Vector2> p_polygon);
	Vector<Vector2> get_collision_polygon_points(int p_layer_id, int p_polygon_index) const;
	void set_collision_polygon_one_way(int p_layer_id, int p_polygon_index, bool p_one_way);
	bool is_collision_polygon_one_way(int p_layer_id, int p_polygon_index) const;
	void set_collision_polygon_one_way_margin(
		int p_layer_id, int p_polygon_index, float p_one_way_margin);
	float get_collision_polygon_one_way_margin(int p_layer_id, int p_polygon_index) const;
	int get_collision_polygon_shapes_count(int p_layer_id, int p_polygon_index) const;
	Ref<Shape2D> get_collision_polygon_shape(int p_layer_id, int p_polygon_index,
		int shape_index, bool p_flip_h = false, bool p_flip_v = false,
		bool p_transpose = false) const;
#endif // PHYSICS_2D_DISABLED

	// Terrain
	void set_terrain_set(int p_terrain_id);
	int get_terrain_set() const;
	void set_terrain(int p_terrain_id);
	int get_terrain() const;
	void set_terrain_peering_bit(TileSet::CellNeighbor p_peering_bit, int p_terrain_id);
	int get_terrain_peering_bit(TileSet::CellNeighbor p_peering_bit) const;
	bool is_valid_terrain_peering_bit(TileSet::CellNeighbor p_peering_bit) const;

	TileSet::TerrainsPattern get_terrains_pattern() const; // Not exposed.

#ifndef NAVIGATION_2D_DISABLED
	// Navigation
	void set_navigation_polygon(int p_layer_id, Ref<NavigationPolygon> p_navigation_polygon);
	Ref<NavigationPolygon> get_navigation_polygon(int p_layer_id, bool p_flip_h = false,
		bool p_flip_v = false, bool p_transpose = false) const;
#endif // NAVIGATION_2D_DISABLED

	// Misc
	void set_probability(float p_probability);
	float get_probability() const;

	// Custom data.
	bool has_custom_data(const String& p_layer_name) const;

	// Polygons.
	static PackedVector2Array get_transformed_vertices(const PackedVector2Array& p_vertices,
		bool p_flip_h, bool p_flip_v, bool p_transpose, bool p_preserve_winding_order = false);
};

#ifndef NAVIGATION_2D_DISABLED
class NavigationMeshSourceGeometryData2D;
#endif // NAVIGATION_2D_DISABLED
class TileMap;

enum TileMapLayerDataFormat
{
	TILE_MAP_LAYER_DATA_FORMAT_0 = 0,
	TILE_MAP_LAYER_DATA_FORMAT_MAX,
};

class TerrainConstraint
{
private:
	Ref<TileSet> tile_set;
	Vector2i base_cell_coords;
	int bit = -1;
	int terrain = -1;

	int priority = 1;

public:
	bool operator<(const TerrainConstraint& p_other) const
	{
		if (base_cell_coords == p_other.base_cell_coords) {
			return bit < p_other.bit;
		}
		return base_cell_coords < p_other.base_cell_coords;
	}

	String to_string() const
	{
		return vformat("Constraint {pos:%s, bit:%d, terrain:%d, priority:%d}", base_cell_coords,
			bit, terrain, priority);
	}

	Vector2i get_base_cell_coords() const { return base_cell_coords; }

	bool is_center_bit() const { return bit == 0; }

	HashMap<Vector2i, TileSet::CellNeighbor> get_overlapping_coords_and_peering_bits() const;

	void set_terrain(int p_terrain) { terrain = p_terrain; }

	int get_terrain() const { return terrain; }

	void set_priority(int p_priority) { priority = p_priority; }

	int get_priority() const { return priority; }

	TerrainConstraint(Ref<TileSet> p_tile_set, const Vector2i& p_position,
		int p_terrain); // For the center terrain bit
	TerrainConstraint(Ref<TileSet> p_tile_set, const Vector2i& p_position,
		const TileSet::CellNeighbor& p_bit, int p_terrain); // For peering bits

	TerrainConstraint() {}
};

class RenderingQuadrant;

struct CellData
{
	Vector2i coords;
	TileMapCell cell;

	// Rendering.
	Ref<RenderingQuadrant> rendering_quadrant;
	SelfList<CellData> rendering_quadrant_list_element;
	LocalVector<LocalVector<RID>> occluders;


	// Navigation.
	LocalVector<RID> navigation_regions;

	// Scenes.
	String scene;

	// Runtime TileData cache.
	TileData* runtime_tile_data_cache = nullptr;

	// List elements.
	SelfList<CellData> dirty_list_element;

	bool operator<(const CellData& p_other) const { return coords < p_other.coords; }

	// For those, copy everything but SelfList elements.
	void operator=(const CellData& p_other)
	{
		coords = p_other.coords;
		cell = p_other.cell;
		occluders = p_other.occluders;
		navigation_regions = p_other.navigation_regions;
		scene = p_other.scene;
		runtime_tile_data_cache = p_other.runtime_tile_data_cache;
	}

	CellData(const CellData& p_other)
		: rendering_quadrant_list_element(this), dirty_list_element(this)
	{
		coords = p_other.coords;
		cell = p_other.cell;
		occluders = p_other.occluders;
		navigation_regions = p_other.navigation_regions;
		scene = p_other.scene;
		runtime_tile_data_cache = p_other.runtime_tile_data_cache;
	}

	CellData()
		: rendering_quadrant_list_element(this), dirty_list_element(this)
	{
	}
};

class RenderingQuadrant : public RefCounted
{
public:

	Vector2i quadrant_coords;
	SelfList<CellData>::List cells;
	List<RID> canvas_items;
	Vector2 canvas_items_position;

	SelfList<RenderingQuadrant> dirty_quadrant_list_element;

	RenderingQuadrant() : dirty_quadrant_list_element(this) {}

	~RenderingQuadrant() { cells.clear(); }
};


class TileMapLayer : public Node2D
{
public:
	enum HighlightMode
	{
		HIGHLIGHT_MODE_DEFAULT,
		HIGHLIGHT_MODE_ABOVE,
		HIGHLIGHT_MODE_BELOW,
	};

	enum DebugVisibilityMode
	{
		DEBUG_VISIBILITY_MODE_DEFAULT,
		DEBUG_VISIBILITY_MODE_FORCE_SHOW,
		DEBUG_VISIBILITY_MODE_FORCE_HIDE,
	};

	enum DirtyFlags
	{
		DIRTY_FLAGS_LAYER_ENABLED = 0,

		DIRTY_FLAGS_LAYER_IN_TREE,
		DIRTY_FLAGS_LAYER_IN_CANVAS,
		DIRTY_FLAGS_LAYER_LOCAL_TRANSFORM,
		DIRTY_FLAGS_LAYER_VISIBILITY,
		DIRTY_FLAGS_LAYER_SELF_MODULATE,
		DIRTY_FLAGS_LAYER_Y_SORT_ENABLED,
		DIRTY_FLAGS_LAYER_Y_SORT_ORIGIN,
		DIRTY_FLAGS_LAYER_X_DRAW_ORDER_REVERSED,
		DIRTY_FLAGS_LAYER_Z_INDEX,
		DIRTY_FLAGS_LAYER_LIGHT_MASK,
		DIRTY_FLAGS_LAYER_TEXTURE_FILTER,
		DIRTY_FLAGS_LAYER_TEXTURE_REPEAT,
		DIRTY_FLAGS_LAYER_RENDERING_QUADRANT_SIZE,
		DIRTY_FLAGS_LAYER_COLLISION_ENABLED,
		DIRTY_FLAGS_LAYER_USE_KINEMATIC_BODIES,
		DIRTY_FLAGS_LAYER_PHYSICS_QUADRANT_SIZE,
		DIRTY_FLAGS_LAYER_COLLISION_VISIBILITY_MODE,
		DIRTY_FLAGS_LAYER_OCCLUSION_ENABLED,
		DIRTY_FLAGS_LAYER_NAVIGATION_ENABLED,
		DIRTY_FLAGS_LAYER_NAVIGATION_MAP,
		DIRTY_FLAGS_LAYER_NAVIGATION_VISIBILITY_MODE,
		DIRTY_FLAGS_LAYER_RUNTIME_UPDATE,
		DIRTY_FLAGS_LAYER_HIGHLIGHT_MODE,

		DIRTY_FLAGS_LAYER_INDEX_IN_TILE_MAP_NODE, // For compatibility.

		DIRTY_FLAGS_LAYER_GROUP_SELECTED_LAYERS,
		DIRTY_FLAGS_LAYER_GROUP_HIGHLIGHT_SELECTED,

		DIRTY_FLAGS_TILE_SET,

		DIRTY_FLAGS_MAX,
	};

private:
	static constexpr float FP_ADJUST = 0.00001;

	// Properties.
	HashMap<Vector2i, CellData> tile_map_layer_data;

	bool enabled = true;
	Ref<TileSet> tile_set;

	HighlightMode highlight_mode = HIGHLIGHT_MODE_DEFAULT;

	int y_sort_origin = 0;
	bool x_draw_order_reversed = false;
	int rendering_quadrant_size = 16;

	bool collision_enabled = true;
	bool use_kinematic_bodies = false;
	int physics_quadrant_size = 16;
	DebugVisibilityMode collision_visibility_mode = DEBUG_VISIBILITY_MODE_DEFAULT;

	bool occlusion_enabled = true;

	bool navigation_enabled = true;
	RID navigation_map_override;
	DebugVisibilityMode navigation_visibility_mode = DEBUG_VISIBILITY_MODE_DEFAULT;

	// Internal.
	bool pending_update = false;

	// For keeping compatibility with TileMap.
	TileMap* tile_map_node = nullptr;
	int layer_index_in_tile_map_node = -1;

	// Dirty flag. Allows knowing what was modified since the last update.
	bool dirty_flags[DIRTY_FLAGS_MAX] = {false};
	SelfList<CellData>::List dirty_cell_list;

	// Rect cache.
	mutable Rect2 rect_cache;
	mutable bool rect_cache_dirty = true;
	mutable Rect2i used_rect_cache;
	mutable bool used_rect_cache_dirty = true;

	// Runtime tile data.
	bool _runtime_update_tile_data_was_cleaned_up = false;
	void _build_runtime_update_tile_data(bool p_force_cleanup);
	void _build_runtime_update_tile_data_for_cell(CellData& r_cell_data,
		bool p_use_tilemap_for_runtime, bool p_auto_add_to_dirty_list = false);
	bool _runtime_update_needs_all_cells_cleaned_up = false;
	void _clear_runtime_update_tile_data();
	void _clear_runtime_update_tile_data_for_cell(CellData& r_cell_data);
	void _update_cells_callback(bool p_force_cleanup);

	// Coords to quadrant coords
	Vector2i _coords_to_quadrant_coords(const Vector2i& p_coords, const int p_quadrant_size) const;

	// Per-system methods.
#ifdef DEBUG_ENABLED
	void _debug_update(bool p_force_cleanup);
#endif // DEBUG_ENABLED

	HashMap<Vector2i, Ref<RenderingQuadrant>> rendering_quadrant_map;
	bool _rendering_was_cleaned_up = true;
	bool _occlusion_was_cleaned_up = true;
	void _rendering_update(bool p_force_cleanup);
	void _rendering_notification(int p_what);
	Color _highlight_color(const Color& p_modulate) const;
	void _rendering_quadrants_update_cell(
		CellData& r_cell_data, SelfList<RenderingQuadrant>::List& r_dirty_rendering_quadrant_list);
	void _rendering_occluders_clear_cell(CellData& r_cell_data);
	void _rendering_occluders_update_cell(CellData& r_cell_data);
#ifdef DEBUG_ENABLED
	void _rendering_draw_cell_debug(
		const RID& p_canvas_item, const Vector2& p_quadrant_pos, const CellData& r_cell_data);
#endif // DEBUG_ENABLED

#ifndef PHYSICS_2D_DISABLED
	HashMap<RID, Vector2i> bodies_coords; // Mapping for RID to coords.
	bool _physics_was_cleaned_up = true;
	void _physics_update(bool p_force_cleanup);
	void _physics_notification(int p_what);
	void _physics_clear_cell(CellData& r_cell_data);
	void _physics_update_cell(CellData& r_cell_data);
#endif // PHYSICS_2D_DISABLED

#ifndef NAVIGATION_2D_DISABLED
	bool _navigation_was_cleaned_up = true;
	void _navigation_update(bool p_force_cleanup);
	void _navigation_notification(int p_what);
	void _navigation_clear_cell(CellData& r_cell_data);
	void _navigation_update_cell(CellData& r_cell_data);
#ifdef DEBUG_ENABLED
	void _navigation_draw_cell_debug(
		const RID& p_canvas_item, const Vector2& p_quadrant_pos, const CellData& r_cell_data);
#endif // DEBUG_ENABLED
#endif // NAVIGATION_2D_DISABLED

	bool _scenes_was_cleaned_up = true;
	void _scenes_update(bool p_force_cleanup);
	void _scenes_clear_cell(CellData& r_cell_data);
	void _scenes_update_cell(CellData& r_cell_data);
#ifdef DEBUG_ENABLED
	void _scenes_draw_cell_debug(
		const RID& p_canvas_item, const Vector2& p_quadrant_pos, const CellData& r_cell_data);
#endif // DEBUG_ENABLED
	void _set_scene_transform_with_alternative(
		Node2D* p_scene, const Vector2& p_cell_position, const int p_alternative_id);

	// Terrains.
	TileSet::TerrainsPattern _get_best_terrain_pattern_for_constraints(int p_terrain_set,
		const Vector2i& p_position, const RBSet<TerrainConstraint>& p_constraints,
		TileSet::TerrainsPattern p_current_pattern) const;
	RBSet<TerrainConstraint> _get_terrain_constraints_from_added_pattern(const Vector2i& p_position,
		int p_terrain_set, TileSet::TerrainsPattern p_terrains_pattern) const;
	RBSet<TerrainConstraint> _get_terrain_constraints_from_painted_cells_list(
		const RBSet<Vector2i>& p_painted, int p_terrain_set, bool p_ignore_empty_terrains) const;

	void _tile_set_changed();

	void _renamed();
	void _update_notify_local_transform();

	// Internal updates.
	void _queue_internal_update();
	void _deferred_internal_update();
	void _internal_update(bool p_force_cleanup);

	virtual void _physics_interpolated_changed() override;

protected:

	virtual void _update_self_texture_filter(
		RSE::CanvasItemTextureFilter p_texture_filter) override;
	virtual void _update_self_texture_repeat(
		RSE::CanvasItemTextureRepeat p_texture_repeat) override;

public:
#ifdef TOOLS_ENABLED
	virtual bool _edit_is_selected_on_click(
		const Point2& p_point, double p_tolerance) const override;
#endif

	// TileMap node.
	void set_as_tile_map_internal_node(int p_index);

	int get_index_in_tile_map() const { return layer_index_in_tile_map_node; }

	const HashMap<Vector2i, CellData>& get_tile_map_layer_data() const
	{
		return tile_map_layer_data;
	}

	// Rect caching.
	Rect2 get_rect(bool& r_changed) const;

	// Terrains.
	HashMap<Vector2i, TileSet::TerrainsPattern> terrain_fill_constraints(
		const Vector<Vector2i>& p_to_replace, int p_terrain_set,
		const RBSet<TerrainConstraint>& p_constraints) const; // Not exposed.
	HashMap<Vector2i, TileSet::TerrainsPattern> terrain_fill_connect(
		const Vector<Vector2i>& p_coords_array, int p_terrain_set, int p_terrain,
		bool p_ignore_empty_terrains = true) const; // Not exposed.
	HashMap<Vector2i, TileSet::TerrainsPattern> terrain_fill_path(
		const Vector<Vector2i>& p_coords_array, int p_terrain_set, int p_terrain,
		bool p_ignore_empty_terrains = true) const; // Not exposed.
	HashMap<Vector2i, TileSet::TerrainsPattern> terrain_fill_pattern(
		const Vector<Vector2i>& p_coords_array, int p_terrain_set,
		TileSet::TerrainsPattern p_terrains_pattern,
		bool p_ignore_empty_terrains = true) const; // Not exposed.

	// Not exposed to users.
	TileMapCell get_cell(const Vector2i& p_coords) const;

	static void compute_transformed_tile_dest_rect(Rect2& r_dest_rect, bool& r_transpose,
		const Vector2& p_position, const Vector2& p_dest_rect_size, const TileData* p_tile_data,
		int p_alternative_tile);
	static void draw_tile(RID p_canvas_item, const Vector2& p_position,
		const Ref<TileSet> p_tile_set, int p_atlas_source_id, const Vector2i& p_atlas_coords,
		int p_alternative_tile, int p_frame = -1, const TileData* p_tile_data_override = nullptr,
		real_t p_normalized_animation_offset = 0.0);

	////////////// Exposed functions //////////////

	// --- Cells manipulation ---
	// Generic cells manipulations and data access.
	void set_cell(const Vector2i& p_coords, int p_source_id = TileSet::INVALID_SOURCE,
		const Vector2i& p_atlas_coords = TileSetSource::INVALID_ATLAS_COORDS,
		int p_alternative_tile = 0);
	void erase_cell(const Vector2i& p_coords);
	void fix_invalid_tiles();
	void clear();

	int get_cell_source_id(const Vector2i& p_coords) const;
	Vector2i get_cell_atlas_coords(const Vector2i& p_coords) const;
	int get_cell_alternative_tile(const Vector2i& p_coords) const;
	TileData* get_cell_tile_data(
		const Vector2i& p_coords) const; // Helper method to make accessing the data easier.

	TypedArray<Vector2i> get_used_cells() const;
	TypedArray<Vector2i> get_used_cells_by_id(int p_source_id = TileSet::INVALID_SOURCE,
		const Vector2i& p_atlas_coords = TileSetSource::INVALID_ATLAS_COORDS,
		int p_alternative_tile = TileSetSource::INVALID_TILE_ALTERNATIVE) const;
	Rect2i get_used_rect() const;

	bool is_cell_flipped_h(const Vector2i& p_coords) const;
	bool is_cell_flipped_v(const Vector2i& p_coords) const;
	bool is_cell_transposed(const Vector2i& p_coords) const;

	// Patterns.
	Ref<TileMapPattern> get_pattern(TypedArray<Vector2i> p_coords_array);
	void set_pattern(const Vector2i& p_position, const Ref<TileMapPattern> p_pattern);

	// Terrains.
	void set_cells_terrain_connect(TypedArray<Vector2i> p_cells, int p_terrain_set, int p_terrain,
		bool p_ignore_empty_terrains = true);
	void set_cells_terrain_path(TypedArray<Vector2i> p_path, int p_terrain_set, int p_terrain,
		bool p_ignore_empty_terrains = true);

#ifndef PHYSICS_2D_DISABLED
	// --- Physics helpers ---
	bool has_body_rid(RID p_physics_body) const;
	Vector2i get_coords_for_body_rid(RID p_physics_body) const; // For finding tiles from collision.
#endif															// PHYSICS_2D_DISABLED

	// --- Runtime ---
	void update_internals();
	void notify_runtime_tile_data_update();

	// --- Shortcuts to methods defined in TileSet ---
	Vector2i map_pattern(const Vector2i& p_position_in_tilemap, const Vector2i& p_coords_in_pattern,
		Ref<TileMapPattern> p_pattern);
	TypedArray<Vector2i> get_surrounding_cells(const Vector2i& p_coords);
	Vector2i get_neighbor_cell(
		const Vector2i& p_coords, TileSet::CellNeighbor p_cell_neighbor) const;
	Vector2 map_to_local(const Vector2i& p_pos) const;
	Vector2i local_to_map(const Vector2& p_pos) const;

	// --- Accessors ---
	void set_tile_map_data_from_array(const Vector<uint8_t>& p_data);
	Vector<uint8_t> get_tile_map_data_as_array() const;

	void set_enabled(bool p_enabled);
	bool is_enabled() const;
	void set_tile_set(const Ref<TileSet>& p_tile_set);
	Ref<TileSet> get_tile_set() const;

	void set_highlight_mode(HighlightMode p_highlight_mode);
	HighlightMode get_highlight_mode() const;

	virtual void set_self_modulate(const Color& p_self_modulate) override;
	virtual void set_y_sort_enabled(bool p_y_sort_enabled) override;
	void set_y_sort_origin(int p_y_sort_origin);
	int get_y_sort_origin() const;
	void set_x_draw_order_reversed(bool p_x_draw_order_reversed);
	bool is_x_draw_order_reversed() const;
	virtual void set_z_index(int p_z_index);
	virtual void set_light_mask(int p_light_mask) override;
	void set_rendering_quadrant_size(int p_size);
	int get_rendering_quadrant_size() const;

	void set_collision_enabled(bool p_enabled);
	bool is_collision_enabled() const;
	void set_use_kinematic_bodies(bool p_use_kinematic_bodies);
	bool is_using_kinematic_bodies() const;
	void set_collision_visibility_mode(DebugVisibilityMode p_show_collision);
	DebugVisibilityMode get_collision_visibility_mode() const;
	void set_physics_quadrant_size(int p_size);
	int get_physics_quadrant_size() const;

	void set_occlusion_enabled(bool p_enabled);
	bool is_occlusion_enabled() const;

	void set_navigation_enabled(bool p_enabled);
	bool is_navigation_enabled() const;
	void set_navigation_map(RID p_map);
	RID get_navigation_map() const;
	void set_navigation_visibility_mode(DebugVisibilityMode p_show_navigation);
	DebugVisibilityMode get_navigation_visibility_mode() const;

private:
#ifndef NAVIGATION_2D_DISABLED
	static RID _navmesh_source_geometry_parser;
#endif // NAVIGATION_2D_DISABLED

public:
#ifndef NAVIGATION_2D_DISABLED
	static void navmesh_parse_init();
	static void navmesh_parse_source_geometry(const Ref<NavigationPolygon>& p_navigation_mesh,
		Ref<NavigationMeshSourceGeometryData2D> p_source_geometry_data, Node* p_node);
#endif // NAVIGATION_2D_DISABLED

	TileMapLayer();
	~TileMapLayer();
};

#include "core/io/ip.hh"

class CameraAttributes;
class Camera3D;
class Compositor;
class VisibleOnScreenNotifier3D;
struct SpatialIndexer;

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

	HashSet<Camera3D*> cameras;

protected:

	friend class Camera3D;

	void _register_camera(Camera3D* p_camera);
	void _remove_camera(Camera3D* p_camera);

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

	_FORCE_INLINE_ const HashSet<Camera3D*>& get_cameras() const { return cameras; }

#ifndef PHYSICS_3D_DISABLED
	PhysicsDirectSpaceState3D* get_direct_space_state();
#endif // PHYSICS_3D_DISABLED

	World3D();
	~World3D();
};

struct CollisionState3D;


class Node3D : public Node
{
	friend struct RenderInstance3D;

public:
	// Edit mode for the rotation.
	// THIS MODE ONLY AFFECTS HOW DATA IS EDITED AND SAVED
	// IT DOES _NOT_ AFFECT THE TRANSFORM LOGIC (see comment in TransformDirty).
	enum RotationEditMode
	{
		ROTATION_EDIT_MODE_EULER,
		ROTATION_EDIT_MODE_QUATERNION,
		ROTATION_EDIT_MODE_BASIS,
	};

private:
	// For the sake of ease of use, Node3D can operate with Transforms (Basis+Origin),
	// Quaternion/Scale and Euler Rotation/Scale. Transform and Quaternion are stored in
	// data.local_transform Basis (so quaternion is not really stored, but converted back/forth from
	// 3x3 matrix on demand). Euler needs to be kept separate because converting to Basis and back
	// may result in a different vector (which is troublesome for users editing in the inspector,
	// not only because of the numerical precision loss but because they expect these rotations to
	// be consistent, or support "redundant" rotations for animation interpolation, like going from
	// 0 to 720 degrees).
	//
	// As such, the system works in a way where if the local transform is set (via
	// transform/basis/quaternion), the EULER rotation and scale becomes dirty. It will remain dirty
	// until reading back is attempted (for performance reasons). Likewise, if the Euler rotation
	// scale are set, the local transform will become dirty (and again, will not become valid again
	// until read).
	//
	// All this is transparent from outside the Node3D API, which allows everything to works by
	// calling these functions in exchange.
	//
	// Additionally, setting either transform, quaternion, Euler rotation or scale makes the global
	// transform dirty, which will be updated when read again.
	//
	// NOTE: Again, RotationEditMode is _independent_ of this mechanism, it is only meant to expose
	// the right set of properties for editing (editor) and saving (to scene, in order to keep the
	// same values and avoid data loss on conversions). It has zero influence in the logic described
	// above.
	enum TransformDirty
	{
		DIRTY_NONE = 0,
		DIRTY_EULER_ROTATION_AND_SCALE = 1,
		DIRTY_LOCAL_TRANSFORM = 2,
		DIRTY_GLOBAL_TRANSFORM = 4,
		DIRTY_GLOBAL_INTERPOLATED_TRANSFORM = 8,
	};

	using ClientPhysicsInterpolationData = Pair<Pair<Transform3D, Transform3D>, Pair<uint64_t, uint64_t>>;

	mutable SelfList<Node> xform_change{this};
	SelfList<Node3D> _client_physics_interpolation_node_3d_list{this};

	// This Data struct is to avoid namespace pollution in derived classes.

public:
	struct Data
	{
		// Interpolated global transform - correct on the frame only.
		// Only used with FTI.
		Transform3D global_transform_interpolated;

		// Current xforms are either
		// * Used for everything (when not using FTI)
		// * Correct on the physics tick (when using FTI)
		mutable Transform3D global_transform;
		mutable Transform3D local_transform;

		// Only used with FTI.
		Transform3D local_transform_prev;

		mutable EulerOrder euler_rotation_order = EulerOrder::YXZ;
		mutable Vector3 euler_rotation;
		mutable Vector3 scale = Vector3(1, 1, 1);
		mutable RotationEditMode rotation_edit_mode = ROTATION_EDIT_MODE_EULER;

		mutable MTNumeric<uint32_t> dirty;

		Viewport* viewport = nullptr;

		bool top_level : 1 = false;
		bool inside_world : 1 = false;

		bool vi_visible : 1 = false;

		bool ignore_notification : 1 = false;
		bool notify_local_transform : 1 = false;
		bool notify_transform : 1 = false;

		bool visible : 1 = true;
		bool disable_scale : 1 = false;

		// Scene tree interpolation.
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

		// An unordered vector of `Spatial` children only.
		// This is a subset of the `Node::children`, purely
		// an optimization for faster traversal.
		LocalVector<Node3D*> node3d_children;
		uint32_t index_in_parent = UINT32_MAX;

		ClientPhysicsInterpolationData* client_physics_interpolation_data = nullptr;

#ifdef TOOLS_ENABLED
		bool gizmos_requested : 1 = false;
		bool gizmos_disabled : 1 = false;
		bool gizmos_dirty : 1 = false;
		bool transform_gizmo_visible : 1 = false;
#endif

	} data;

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

#include "core/io/ip.hh"
#include "core/math/vector2.hh"
#include "core/io/ip.hh"

namespace PhysicsServer3DTypes
{

using RayParameters = PhysicsRayParametersT<Vector3>;
using RayResult = PhysicsRayResultT<Vector3>;
using ShapeResult = PhysicsShapeResult;
using PointParameters = PhysicsPointParametersT<Vector3>;

using ShapeParameters = PhysicsShapeParametersT<Vector3, Transform3D>;

using ShapeRestInfo = PhysicsShapeRestInfoT<Vector3>;

using MotionParameters = FlatTuple<Transform3D, Vector3, real_t, int, bool, HashSet<RID>, bool>;
inline MotionParameters make_motion_params(const Transform3D& p_from = Transform3D(), const Vector3& p_motion = Vector3(), real_t p_margin = 0.001)
{
	return MotionParameters(p_from, p_motion, p_margin, 1, false, HashSet<RID>(), false);
}

using MotionCollision = Pair<Pair<FixedArray<Vector3, 4>, real_t>, Pair<RID, Pair<int, int>>>;
inline constexpr int MOTION_MAX_COLLISIONS = 32;
using MotionResult = FlatTuple<Vector3, Vector3, real_t, real_t, real_t, FixedArray<MotionCollision, MOTION_MAX_COLLISIONS>, int>;

#ifndef DISABLE_DEPRECATED
// Graveyard.
#endif

} // namespace PhysicsServer3DTypes

// Alias to make it easier to use.
#define PS3DT PhysicsServer3DTypes

#include "core/io/ip.hh"

#include "core/io/ip.hh"

#include "core/io/ip.hh"

class Resource;

class JoltBody3D;
class JoltSpace3D;

class PhysicsDirectSpaceState3D final
{
	JoltSpace3D* space = nullptr;

public:
	PhysicsDirectSpaceState3D() = default;
	explicit PhysicsDirectSpaceState3D(JoltSpace3D* p_space);

	bool intersect_ray(
		const PS3DT::RayParameters& p_parameters, PS3DT::RayResult& r_result);
	int intersect_point(const PS3DT::PointParameters& p_parameters,
		PS3DT::ShapeResult* r_results, int p_result_max);
	int intersect_shape(const PS3DT::ShapeParameters& p_parameters,
		PS3DT::ShapeResult* r_results, int p_result_max);
	bool cast_motion(const PS3DT::ShapeParameters& p_parameters, real_t& r_closest_safe,
		real_t& r_closest_unsafe, PS3DT::ShapeRestInfo* r_info = nullptr);
	bool collide_shape(const PS3DT::ShapeParameters& p_parameters, Vector3* r_results,
		int p_result_max, int& r_result_count);
	bool rest_info(
		const PS3DT::ShapeParameters& p_parameters, PS3DT::ShapeRestInfo* r_info);
	Vector3 get_closest_point_to_object_volume(
		RID p_object, Vector3 p_point) const;

	bool body_test_motion(const JoltBody3D& p_body, const PS3DT::MotionParameters& p_parameters,
		PS3DT::MotionResult* r_result) const;

	JoltSpace3D& get_space() const { return *space; }
};

class JoltBody3D;

class PhysicsDirectBodyState3D final
{
	JoltBody3D* body = nullptr;

public:
	PhysicsDirectBodyState3D() = default;
	explicit PhysicsDirectBodyState3D(JoltBody3D* p_body);

	Vector3 get_total_gravity() const;
	real_t get_total_angular_damp() const;
	real_t get_total_linear_damp() const;

	Vector3 get_center_of_mass() const;
	Vector3 get_center_of_mass_local() const;
	Basis get_principal_inertia_axes() const;
	real_t get_inverse_mass() const;
	Vector3 get_inverse_inertia() const;
	Basis get_inverse_inertia_tensor() const;

	void set_linear_velocity(const Vector3& p_velocity);
	Vector3 get_linear_velocity() const;

	void set_angular_velocity(const Vector3& p_velocity);
	Vector3 get_angular_velocity() const;

	void set_transform(const Transform3D& p_transform);
	Transform3D get_transform() const;

	Vector3 get_velocity_at_local_position(const Vector3& p_position) const;

	void apply_central_impulse(const Vector3& p_impulse);
	void apply_impulse(const Vector3& p_impulse, const Vector3& p_position = Vector3());
	void apply_torque_impulse(const Vector3& p_impulse);

	void apply_central_force(const Vector3& p_force);
	void apply_force(const Vector3& p_force, const Vector3& p_position = Vector3());
	void apply_torque(const Vector3& p_torque);

	void add_constant_central_force(const Vector3& p_force);
	void add_constant_force(const Vector3& p_force, const Vector3& p_position = Vector3());
	void add_constant_torque(const Vector3& p_torque);

	void set_constant_force(const Vector3& p_force);
	Vector3 get_constant_force() const;

	void set_constant_torque(const Vector3& p_torque);
	Vector3 get_constant_torque() const;

	void set_sleep_state(bool p_sleep);
	bool is_sleeping() const;

	void set_collision_layer(uint32_t p_layer);
	uint32_t get_collision_layer() const;

	void set_collision_mask(uint32_t p_mask);
	uint32_t get_collision_mask() const;

	int get_contact_count() const;

	Vector3 get_contact_local_position(int p_contact_idx) const;
	Vector3 get_contact_local_normal(int p_contact_idx) const;
	Vector3 get_contact_impulse(int p_contact_idx) const;
	int get_contact_local_shape(int p_contact_idx) const;
	Vector3 get_contact_local_velocity_at_position(int p_contact_idx) const;

	RID get_contact_collider(int p_contact_idx) const;
	Vector3 get_contact_collider_position(int p_contact_idx) const;
	int get_contact_collider_shape(int p_contact_idx) const;
	Vector3 get_contact_collider_velocity_at_position(int p_contact_idx) const;

	real_t get_step() const;
	void integrate_forces();

	PhysicsDirectSpaceState3D* get_space_state();
};

namespace PhysicsServer3DEnums
{

/* SHAPE API */

enum ShapeType
{
	SHAPE_WORLD_BOUNDARY,  ///< plane:"plane"
	SHAPE_SEPARATION_RAY,  ///< float:"length"
	SHAPE_SPHERE,		   ///< float:"radius"
	SHAPE_BOX,			   ///< vec3:"extents"
	SHAPE_CAPSULE,		   ///< dict( float:"radius", float:"height"):capsule
	SHAPE_CYLINDER,		   ///< dict( float:"radius", float:"height"):cylinder
	SHAPE_CONVEX_POLYGON,  ///< array of planes:"planes"
	SHAPE_CONCAVE_POLYGON, ///< vector3 array:"triangles" , or Dictionary with "indices" (int array)
						   ///< and "triangles" (Vector3 array)
	SHAPE_HEIGHTMAP, ///< dict( int:"width", int:"depth",float:"cell_size", float_array:"heights"
	SHAPE_SOFT_BODY, ///< Used internally, can't be created from the physics server.
	SHAPE_CUSTOM,	 ///< Server-Implementation based custom shape, calling shape_create() with this
					 ///< value will result in an error
};

/* SPACE API */

enum SpaceParameter
{
	SPACE_PARAM_CONTACT_RECYCLE_RADIUS,
	SPACE_PARAM_CONTACT_MAX_SEPARATION,
	SPACE_PARAM_CONTACT_MAX_ALLOWED_PENETRATION,
	SPACE_PARAM_CONTACT_DEFAULT_BIAS,
	SPACE_PARAM_BODY_LINEAR_VELOCITY_SLEEP_THRESHOLD,
	SPACE_PARAM_BODY_ANGULAR_VELOCITY_SLEEP_THRESHOLD,
	SPACE_PARAM_BODY_TIME_TO_SLEEP,
	SPACE_PARAM_SOLVER_ITERATIONS,
};

/* AREA API */

enum AreaParameter
{
	AREA_PARAM_GRAVITY_OVERRIDE_MODE,
	AREA_PARAM_GRAVITY,
	AREA_PARAM_GRAVITY_VECTOR,
	AREA_PARAM_GRAVITY_IS_POINT,
	AREA_PARAM_GRAVITY_POINT_UNIT_DISTANCE,
	AREA_PARAM_LINEAR_DAMP_OVERRIDE_MODE,
	AREA_PARAM_LINEAR_DAMP,
	AREA_PARAM_ANGULAR_DAMP_OVERRIDE_MODE,
	AREA_PARAM_ANGULAR_DAMP,
	AREA_PARAM_PRIORITY,
	AREA_PARAM_WIND_FORCE_MAGNITUDE,
	AREA_PARAM_WIND_SOURCE,
	AREA_PARAM_WIND_DIRECTION,
	AREA_PARAM_WIND_ATTENUATION_FACTOR,
};

enum AreaSpaceOverrideMode
{
	AREA_SPACE_OVERRIDE_DISABLED,
	AREA_SPACE_OVERRIDE_COMBINE,
	AREA_SPACE_OVERRIDE_COMBINE_REPLACE,
	AREA_SPACE_OVERRIDE_REPLACE,
	AREA_SPACE_OVERRIDE_REPLACE_COMBINE
};

/* BODY API */

enum BodyMode
{
	BODY_MODE_STATIC,
	BODY_MODE_KINEMATIC,
	BODY_MODE_RIGID,
	BODY_MODE_RIGID_LINEAR,
};

enum BodyDampMode
{
	BODY_DAMP_MODE_COMBINE,
	BODY_DAMP_MODE_REPLACE,
};

enum BodyParameter
{
	BODY_PARAM_BOUNCE,
	BODY_PARAM_FRICTION,
	BODY_PARAM_MASS, ///< unused for static, always infinite
	BODY_PARAM_INERTIA,
	BODY_PARAM_CENTER_OF_MASS,
	BODY_PARAM_GRAVITY_SCALE,
	BODY_PARAM_LINEAR_DAMP_MODE,
	BODY_PARAM_ANGULAR_DAMP_MODE,
	BODY_PARAM_LINEAR_DAMP,
	BODY_PARAM_ANGULAR_DAMP,
	BODY_PARAM_MAX,
};

enum BodyState
{
	BODY_STATE_TRANSFORM,
	BODY_STATE_LINEAR_VELOCITY,
	BODY_STATE_ANGULAR_VELOCITY,
	BODY_STATE_SLEEPING,
	BODY_STATE_CAN_SLEEP
};

enum BodyAxis
{
	BODY_AXIS_LINEAR_X = 1 << 0,
	BODY_AXIS_LINEAR_Y = 1 << 1,
	BODY_AXIS_LINEAR_Z = 1 << 2,
	BODY_AXIS_ANGULAR_X = 1 << 3,
	BODY_AXIS_ANGULAR_Y = 1 << 4,
	BODY_AXIS_ANGULAR_Z = 1 << 5
};

/* JOINT API */

enum JointType
{
	JOINT_TYPE_PIN,
	JOINT_TYPE_HINGE,
	JOINT_TYPE_SLIDER,
	JOINT_TYPE_CONE_TWIST,
	JOINT_TYPE_6DOF,
	JOINT_TYPE_MAX,

};

enum PinJointParam
{
	PIN_JOINT_BIAS,
	PIN_JOINT_DAMPING,
	PIN_JOINT_IMPULSE_CLAMP
};

enum HingeJointParam
{
	HINGE_JOINT_BIAS,
	HINGE_JOINT_LIMIT_UPPER,
	HINGE_JOINT_LIMIT_LOWER,
	HINGE_JOINT_LIMIT_BIAS,
	HINGE_JOINT_LIMIT_SOFTNESS,
	HINGE_JOINT_LIMIT_RELAXATION,
	HINGE_JOINT_MOTOR_TARGET_VELOCITY,
	HINGE_JOINT_MOTOR_MAX_IMPULSE,
	HINGE_JOINT_MAX
};

enum HingeJointFlag
{
	HINGE_JOINT_FLAG_USE_LIMIT,
	HINGE_JOINT_FLAG_ENABLE_MOTOR,
	HINGE_JOINT_FLAG_MAX
};

enum SliderJointParam
{
	SLIDER_JOINT_LINEAR_LIMIT_UPPER,
	SLIDER_JOINT_LINEAR_LIMIT_LOWER,
	SLIDER_JOINT_LINEAR_LIMIT_SOFTNESS,
	SLIDER_JOINT_LINEAR_LIMIT_RESTITUTION,
	SLIDER_JOINT_LINEAR_LIMIT_DAMPING,
	SLIDER_JOINT_LINEAR_MOTION_SOFTNESS,
	SLIDER_JOINT_LINEAR_MOTION_RESTITUTION,
	SLIDER_JOINT_LINEAR_MOTION_DAMPING,
	SLIDER_JOINT_LINEAR_ORTHOGONAL_SOFTNESS,
	SLIDER_JOINT_LINEAR_ORTHOGONAL_RESTITUTION,
	SLIDER_JOINT_LINEAR_ORTHOGONAL_DAMPING,

	SLIDER_JOINT_ANGULAR_LIMIT_UPPER,
	SLIDER_JOINT_ANGULAR_LIMIT_LOWER,
	SLIDER_JOINT_ANGULAR_LIMIT_SOFTNESS,
	SLIDER_JOINT_ANGULAR_LIMIT_RESTITUTION,
	SLIDER_JOINT_ANGULAR_LIMIT_DAMPING,
	SLIDER_JOINT_ANGULAR_MOTION_SOFTNESS,
	SLIDER_JOINT_ANGULAR_MOTION_RESTITUTION,
	SLIDER_JOINT_ANGULAR_MOTION_DAMPING,
	SLIDER_JOINT_ANGULAR_ORTHOGONAL_SOFTNESS,
	SLIDER_JOINT_ANGULAR_ORTHOGONAL_RESTITUTION,
	SLIDER_JOINT_ANGULAR_ORTHOGONAL_DAMPING,
	SLIDER_JOINT_MAX
};

enum ConeTwistJointParam
{
	CONE_TWIST_JOINT_SWING_SPAN,
	CONE_TWIST_JOINT_TWIST_SPAN,
	CONE_TWIST_JOINT_BIAS,
	CONE_TWIST_JOINT_SOFTNESS,
	CONE_TWIST_JOINT_RELAXATION,
	CONE_TWIST_MAX
};

enum G6DOFJointAxisParam
{
	G6DOF_JOINT_LINEAR_LOWER_LIMIT,
	G6DOF_JOINT_LINEAR_UPPER_LIMIT,
	G6DOF_JOINT_LINEAR_LIMIT_SOFTNESS,
	G6DOF_JOINT_LINEAR_RESTITUTION,
	G6DOF_JOINT_LINEAR_DAMPING,
	G6DOF_JOINT_LINEAR_MOTOR_TARGET_VELOCITY,
	G6DOF_JOINT_LINEAR_MOTOR_FORCE_LIMIT,
	G6DOF_JOINT_LINEAR_SPRING_STIFFNESS,
	G6DOF_JOINT_LINEAR_SPRING_DAMPING,
	G6DOF_JOINT_LINEAR_SPRING_EQUILIBRIUM_POINT,
	G6DOF_JOINT_ANGULAR_LOWER_LIMIT,
	G6DOF_JOINT_ANGULAR_UPPER_LIMIT,
	G6DOF_JOINT_ANGULAR_LIMIT_SOFTNESS,
	G6DOF_JOINT_ANGULAR_DAMPING,
	G6DOF_JOINT_ANGULAR_RESTITUTION,
	G6DOF_JOINT_ANGULAR_FORCE_LIMIT,
	G6DOF_JOINT_ANGULAR_ERP,
	G6DOF_JOINT_ANGULAR_MOTOR_TARGET_VELOCITY,
	G6DOF_JOINT_ANGULAR_MOTOR_FORCE_LIMIT,
	G6DOF_JOINT_ANGULAR_SPRING_STIFFNESS,
	G6DOF_JOINT_ANGULAR_SPRING_DAMPING,
	G6DOF_JOINT_ANGULAR_SPRING_EQUILIBRIUM_POINT,
	G6DOF_JOINT_LINEAR_DRIVE_FORCE_LIMIT,
	G6DOF_JOINT_ANGULAR_DRIVE_TORQUE_LIMIT,
	G6DOF_JOINT_MAX
};

enum G6DOFJointAxisFlag
{
	G6DOF_JOINT_FLAG_ENABLE_LINEAR_LIMIT,
	G6DOF_JOINT_FLAG_ENABLE_ANGULAR_LIMIT,
	G6DOF_JOINT_FLAG_ENABLE_ANGULAR_SPRING,
	G6DOF_JOINT_FLAG_ENABLE_LINEAR_SPRING,
	G6DOF_JOINT_FLAG_ENABLE_ANGULAR_MOTOR,
#ifndef DISABLE_DEPRECATED
	G6DOF_JOINT_FLAG_ENABLE_MOTOR = G6DOF_JOINT_FLAG_ENABLE_ANGULAR_MOTOR,
#endif // DISABLE_DEPRECATED
	G6DOF_JOINT_FLAG_ENABLE_LINEAR_MOTOR,
	G6DOF_JOINT_FLAG_MAX
};

/* QUERY API */

enum AreaBodyStatus
{
	AREA_BODY_ADDED,
	AREA_BODY_REMOVED
};

enum ProcessInfo
{
	INFO_ACTIVE_OBJECTS,
	INFO_COLLISION_PAIRS,
	INFO_ISLAND_COUNT
};

#ifndef DISABLE_DEPRECATED
// Graveyard.
#endif

} // namespace PhysicsServer3DEnums

// Alias to make it easier to use.
#define PS3DE PhysicsServer3DEnums

#include "core/io/ip.hh"
#include "core/math/vector2.hh"
#include "core/string/ustring.hh"

using PhysicsServer3DRenderingServerHandler = FlatTuple<RID, int, Vector<uint8_t>, uint32_t, uint32_t, uint32_t, uint32_t, uint8_t*>;
inline bool ps3d_rsh_is_ready(const PhysicsServer3DRenderingServerHandler& r_h, RID p_mesh_rid) { return tuple_get<0>(r_h).is_valid() && tuple_get<0>(r_h) == p_mesh_rid; }
void ps3d_rsh_prepare(PhysicsServer3DRenderingServerHandler& r_h, RID p_mesh_rid, int p_surface);
void ps3d_rsh_clear(PhysicsServer3DRenderingServerHandler& r_h);
void ps3d_rsh_open(PhysicsServer3DRenderingServerHandler& r_h);
void ps3d_rsh_close(PhysicsServer3DRenderingServerHandler& r_h);
void ps3d_rsh_commit_changes(PhysicsServer3DRenderingServerHandler& r_h);
void ps3d_rsh_set_vertex(PhysicsServer3DRenderingServerHandler& r_h, int p_vertex_id, const Vector3& p_vertex);
void ps3d_rsh_set_normal(PhysicsServer3DRenderingServerHandler& r_h, int p_vertex_id, const Vector3& p_normal);
void ps3d_rsh_set_aabb(PhysicsServer3DRenderingServerHandler& r_h, const AABB& p_aabb);

#include "core/io/ip.hh"

class JoltPhysicsServer3D;
class PhysicsDirectSpaceState3D;
template <typename T> class TypedArray;

template <typename T> class Ref;

namespace PhysicsServer3D
{
	inline JoltPhysicsServer3D* server = nullptr;

	void initialize(bool p_on_separate_thread = false);
	void finalize();
	_FORCE_INLINE_ bool is_initialized() { return server != nullptr; }
	_FORCE_INLINE_ JoltPhysicsServer3D* get_driver() { return server; }

	void soft_body_update_rendering_server(RID p_body, PhysicsServer3DRenderingServerHandler* rp_rendering_server_handler);
	RID shape_create(PS3DE::ShapeType p_shape);
	RID world_boundary_shape_create();
	RID separation_ray_shape_create();
	RID sphere_shape_create();
	RID box_shape_create();
	RID capsule_shape_create();
	RID cylinder_shape_create();
	RID convex_polygon_shape_create();
	RID concave_polygon_shape_create();
	RID heightmap_shape_create();
	RID custom_shape_create();
	void shape_set_custom_solver_bias(RID p_shape, real_t p_bias);
	PS3DE::ShapeType shape_get_type(RID p_shape);
	void shape_set_margin(RID p_shape, real_t p_margin);
	real_t shape_get_margin(RID p_shape);
	real_t shape_get_custom_solver_bias(RID p_shape);
	RID space_create();
	void space_set_active(RID p_space, bool p_active);
	bool space_is_active(RID p_space);
	void space_set_param(RID p_space, PS3DE::SpaceParameter p_param, real_t p_value);
	real_t space_get_param(RID p_space, PS3DE::SpaceParameter p_param);
	PhysicsDirectSpaceState3D* space_get_direct_state(RID p_space);
	void space_set_debug_contacts(RID p_space, int p_max_contacts);
	Vector<Vector3> space_get_contacts(RID p_space);
	int space_get_contact_count(RID p_space);
	RID area_create();
	void area_set_space(RID p_area, RID p_space);
	RID area_get_space(RID p_area);
	void area_add_shape(RID p_area, RID p_shape, const Transform3D& p_transform = Transform3D(), bool p_disabled = false);
	void area_set_shape(RID p_area, int p_shape_idx, RID p_shape);
	void area_set_shape_transform(RID p_area, int p_shape_idx, const Transform3D& p_transform);
	int area_get_shape_count(RID p_area);
	RID area_get_shape(RID p_area, int p_shape_idx);
	Transform3D area_get_shape_transform(RID p_area, int p_shape_idx);
	void area_remove_shape(RID p_area, int p_shape_idx);
	void area_clear_shapes(RID p_area);
	void area_set_shape_disabled(RID p_area, int p_shape_idx, bool p_disabled);
	void area_set_transform(RID p_area, const Transform3D& p_transform);
	Transform3D area_get_transform(RID p_area);
	void area_set_collision_layer(RID p_area, uint32_t p_layer);
	uint32_t area_get_collision_layer(RID p_area);
	void area_set_collision_mask(RID p_area, uint32_t p_mask);
	uint32_t area_get_collision_mask(RID p_area);
	void area_set_monitorable(RID p_area, bool p_monitorable);
	void area_set_ray_pickable(RID p_area, bool p_enable);
	RID body_create();
	void body_set_space(RID p_body, RID p_space);
	RID body_get_space(RID p_body);
	void body_set_mode(RID p_body, PS3DE::BodyMode p_mode);
	PS3DE::BodyMode body_get_mode(RID p_body);
	void body_add_shape(RID p_body, RID p_shape, const Transform3D& p_transform = Transform3D(), bool p_disabled = false);
	void body_set_shape(RID p_body, int p_shape_idx, RID p_shape);
	void body_set_shape_transform(RID p_body, int p_shape_idx, const Transform3D& p_transform);
	int body_get_shape_count(RID p_body);
	RID body_get_shape(RID p_body, int p_shape_idx);
	Transform3D body_get_shape_transform(RID p_body, int p_shape_idx);
	void body_remove_shape(RID p_body, int p_shape_idx);
	void body_clear_shapes(RID p_body);
	void body_set_shape_disabled(RID p_body, int p_shape_idx, bool p_disabled);
	void body_set_enable_continuous_collision_detection(RID p_body, bool p_enable);
	bool body_is_continuous_collision_detection_enabled(RID p_body);
	void body_set_collision_layer(RID p_body, uint32_t p_layer);
	uint32_t body_get_collision_layer(RID p_body);
	void body_set_collision_mask(RID p_body, uint32_t p_mask);
	uint32_t body_get_collision_mask(RID p_body);
	void body_set_collision_priority(RID p_body, real_t p_priority);
	real_t body_get_collision_priority(RID p_body);
	void body_set_user_flags(RID p_body, uint32_t p_flags);
	uint32_t body_get_user_flags(RID p_body);
	void body_reset_mass_properties(RID p_body);
	void body_apply_central_impulse(RID p_body, const Vector3& p_impulse);
	void body_apply_impulse(RID p_body, const Vector3& p_impulse, const Vector3& p_position = Vector3());
	void body_apply_torque_impulse(RID p_body, const Vector3& p_impulse);
	void body_apply_central_force(RID p_body, const Vector3& p_force);
	void body_apply_force(RID p_body, const Vector3& p_force, const Vector3& p_position = Vector3());
	void body_apply_torque(RID p_body, const Vector3& p_torque);
	void body_add_constant_central_force(RID p_body, const Vector3& p_force);
	void body_add_constant_force(RID p_body, const Vector3& p_force, const Vector3& p_position = Vector3());
	void body_add_constant_torque(RID p_body, const Vector3& p_torque);
	void body_set_constant_force(RID p_body, const Vector3& p_force);
	Vector3 body_get_constant_force(RID p_body);
	void body_set_constant_torque(RID p_body, const Vector3& p_torque);
	Vector3 body_get_constant_torque(RID p_body);
	void body_set_axis_velocity(RID p_body, const Vector3& p_axis_velocity);
	void body_set_axis_lock(RID p_body, PS3DE::BodyAxis p_axis, bool p_lock);
	bool body_is_axis_locked(RID p_body, PS3DE::BodyAxis p_axis);
	void body_add_collision_exception(RID p_body, RID p_body_b);
	void body_remove_collision_exception(RID p_body, RID p_body_b);
	void body_get_collision_exceptions(RID p_body, List<RID>* p_exceptions);
	void body_set_max_contacts_reported(RID p_body, int p_contacts);
	int body_get_max_contacts_reported(RID p_body);
	void body_set_contacts_reported_depth_threshold(RID p_body, real_t p_threshold);
	real_t body_get_contacts_reported_depth_threshold(RID p_body);
	void body_set_omit_force_integration(RID p_body, bool p_omit);
	bool body_is_omitting_force_integration(RID p_body);
	void body_set_ray_pickable(RID p_body, bool p_enable);
	PhysicsDirectBodyState3D* body_get_direct_state(RID p_body);
	bool body_test_motion(RID p_body, const PS3DT::MotionParameters& p_parameters, PS3DT::MotionResult* r_result = nullptr);
	RID soft_body_create();
	void soft_body_set_space(RID p_body, RID p_space);
	RID soft_body_get_space(RID p_body);
	void soft_body_set_mesh(RID p_body, RID p_mesh);
	AABB soft_body_get_bounds(RID p_body);
	void soft_body_set_collision_layer(RID p_body, uint32_t p_layer);
	uint32_t soft_body_get_collision_layer(RID p_body);
	void soft_body_set_collision_mask(RID p_body, uint32_t p_mask);
	uint32_t soft_body_get_collision_mask(RID p_body);
	void soft_body_add_collision_exception(RID p_body, RID p_body_b);
	void soft_body_remove_collision_exception(RID p_body, RID p_body_b);
	void soft_body_get_collision_exceptions(RID p_body, List<RID>* p_exceptions);
	void soft_body_set_transform(RID p_body, const Transform3D& p_transform);
	void soft_body_set_ray_pickable(RID p_body, bool p_enable);
	void soft_body_set_simulation_precision(RID p_body, int p_simulation_precision);
	int soft_body_get_simulation_precision(RID p_body);
	void soft_body_set_total_mass(RID p_body, real_t p_total_mass);
	real_t soft_body_get_total_mass(RID p_body);
	void soft_body_set_linear_stiffness(RID p_body, real_t p_stiffness);
	real_t soft_body_get_linear_stiffness(RID p_body);
	void soft_body_set_shrinking_factor(RID p_body, real_t p_shrinking_factor);
	real_t soft_body_get_shrinking_factor(RID p_body);
	void soft_body_set_pressure_coefficient(RID p_body, real_t p_pressure_coefficient);
	real_t soft_body_get_pressure_coefficient(RID p_body);
	void soft_body_set_damping_coefficient(RID p_body, real_t p_damping_coefficient);
	real_t soft_body_get_damping_coefficient(RID p_body);
	void soft_body_set_drag_coefficient(RID p_body, real_t p_drag_coefficient);
	real_t soft_body_get_drag_coefficient(RID p_body);
	void soft_body_move_point(RID p_body, int p_point_index, const Vector3& p_global_position);
	Vector3 soft_body_get_point_global_position(RID p_body, int p_point_index);
	void soft_body_apply_point_impulse(RID p_body, int p_point_index, const Vector3& p_impulse);
	void soft_body_apply_point_force(RID p_body, int p_point_index, const Vector3& p_force);
	void soft_body_apply_central_impulse(RID p_body, const Vector3& p_impulse);
	void soft_body_apply_central_force(RID p_body, const Vector3& p_force);
	void soft_body_remove_all_pinned_points(RID p_body);
	void soft_body_pin_point(RID p_body, int p_point_index, bool p_pin);
	bool soft_body_is_point_pinned(RID p_body, int p_point_index);
	RID joint_create();
	void joint_clear(RID p_joint);
	PS3DE::JointType joint_get_type(RID p_joint);
	void joint_set_solver_priority(RID p_joint, int p_priority);
	int joint_get_solver_priority(RID p_joint);
	void joint_disable_collisions_between_bodies(RID p_joint, bool p_disable);
	bool joint_is_disabled_collisions_between_bodies(RID p_joint);
	void joint_make_pin(RID p_joint, RID p_body_A, const Vector3& p_local_A, RID p_body_B, const Vector3& p_local_B);
	void pin_joint_set_param(RID p_joint, PS3DE::PinJointParam p_param, real_t p_value);
	real_t pin_joint_get_param(RID p_joint, PS3DE::PinJointParam p_param);
	void pin_joint_set_local_a(RID p_joint, const Vector3& p_A);
	Vector3 pin_joint_get_local_a(RID p_joint);
	void pin_joint_set_local_b(RID p_joint, const Vector3& p_B);
	Vector3 pin_joint_get_local_b(RID p_joint);
	void joint_make_hinge(RID p_joint, RID p_body_A, const Transform3D& p_hinge_A, RID p_body_B, const Transform3D& p_hinge_B);
	void joint_make_hinge_simple(RID p_joint, RID p_body_A, const Vector3& p_pivot_A, const Vector3& p_axis_A, RID p_body_B, const Vector3& p_pivot_B, const Vector3& p_axis_B);
	void hinge_joint_set_param(RID p_joint, PS3DE::HingeJointParam p_param, real_t p_value);
	real_t hinge_joint_get_param(RID p_joint, PS3DE::HingeJointParam p_param);
	void hinge_joint_set_flag(RID p_joint, PS3DE::HingeJointFlag p_flag, bool p_enabled);
	bool hinge_joint_get_flag(RID p_joint, PS3DE::HingeJointFlag p_flag);
	void joint_make_slider(RID p_joint, RID p_body_A, const Transform3D& p_local_frame_A, RID p_body_B, const Transform3D& p_local_frame_B);
	void slider_joint_set_param(RID p_joint, PS3DE::SliderJointParam p_param, real_t p_value);
	real_t slider_joint_get_param(RID p_joint, PS3DE::SliderJointParam p_param);
	void joint_make_cone_twist(RID p_joint, RID p_body_A, const Transform3D& p_local_frame_A, RID p_body_B, const Transform3D& p_local_frame_B);
	void cone_twist_joint_set_param(RID p_joint, PS3DE::ConeTwistJointParam p_param, real_t p_value);
	real_t cone_twist_joint_get_param(RID p_joint, PS3DE::ConeTwistJointParam p_param);
	void joint_make_generic_6dof(RID p_joint, RID p_body_A, const Transform3D& p_local_frame_A, RID p_body_B, const Transform3D& p_local_frame_B);
	void generic_6dof_joint_set_param(RID p_joint, Vector3::Axis, PS3DE::G6DOFJointAxisParam p_param, real_t p_value);
	real_t generic_6dof_joint_get_param(RID p_joint, Vector3::Axis, PS3DE::G6DOFJointAxisParam p_param);
	void generic_6dof_joint_set_flag(RID p_joint, Vector3::Axis, PS3DE::G6DOFJointAxisFlag p_flag, bool p_enable);
	bool generic_6dof_joint_get_flag(RID p_joint, Vector3::Axis, PS3DE::G6DOFJointAxisFlag p_flag);
	void generic_6dof_joint_set_angular_target_rotation(RID p_joint, const Quaternion& p_target_rotation);
	Quaternion generic_6dof_joint_get_angular_target_rotation(RID p_joint);
	void free_rid(RID p_rid);
	void set_active(bool p_active);
	void init();
	void step(real_t p_step);
	void sync();
	void flush_queries();
	void end_sync();
	void finish();
	bool is_flushing_queries();
	int get_process_info(PS3DE::ProcessInfo p_info);
#ifndef DISABLE_DEPRECATED
	[[deprecated("Use `free_rid()` instead.")]] inline void free(RID p_rid) { free_rid(p_rid); }
#endif // DISABLE_DEPRECATED

} // namespace PhysicsServer3D

namespace PhysicsServer3DConstants {

constexpr int MAX_CONTACTS_REPORTED_3D_MAX = 4096;

} // namespace PhysicsServer3DConstants

// Alias to make it easier to use.
#define PS3DC PhysicsServer3DConstants

#endif // SCENE_2D_3D_TYPES_H
