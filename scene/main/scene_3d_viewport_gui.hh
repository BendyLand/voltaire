/**************************************************************************/
/*  scene_3d_viewport_gui.hh                                              */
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

#ifndef SCENE_3D_VIEWPORT_GUI_H
#define SCENE_3D_VIEWPORT_GUI_H

#include "core/io/ip.hh"

#ifdef TOOLS_ENABLED

#endif // TOOLS_ENABLED


#include "core/string/ustring.hh"
#include "core/io/ip.hh"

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

#include "core/string/ustring.hh"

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

#ifndef DISABLE_DEPRECATED
	virtual void _on_bone_pose_update_bind_compat_90575(int p_bone_index);
	static void _bind_compatibility_methods();
#endif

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

class ImporterMesh;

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

#include "core/string/ustring.hh"

#ifndef NAVIGATION_3D_DISABLED
class NavigationMesh;
class NavigationMeshSourceGeometryData3D;
#endif // NAVIGATION_3D_DISABLED
class Skin;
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

class AudioListener2D;
class Button;
class Camera2D;
class CanvasLayer;
class Control;
class DirAccess;
class Font;
class ItemList;
class Label;
class LineEdit;
class MenuButton;
class OptionButton;
class Panel;
class SceneTreeTimer;
class ScrollContainer;
class Separator;
class StyleBox;
class ThemeContext;
class ThemeOwner;
class Timer;
class Viewport;
class World2D;

#ifndef _3D_DISABLED
class AudioListener3D;
class Camera3D;
class Node3D;
class World3D;
#endif // _3D_DISABLED

namespace PopupTracker
{
	enum HideReason
	{
		HIDE_REASON_NONE,
		HIDE_REASON_CANCELED,
		HIDE_REASON_UNFOCUSED,
	};

	using State = Pair<LocalVector<Window*>, Pair<bool, HideReason>>;

	void configure_window(Window* p_window);
	void initialize_visible_parents(State& r_state, Window* p_window);
	void deinitialize_visible_parents(State& r_state, Window* p_window);
	void post_popup(State& r_state);
	bool handle_cancel_input(State& r_state, const Window* p_window, const InputEvent& p_event);
	bool handle_parent_focused(State& r_state, const Window* p_window);
	void close_pressed(State& r_state, Window* p_window);
	Rect2i adjust_popup_rect(const Window* p_window);
} // namespace PopupTracker

namespace ViewportEnums
{
enum Scaling3DMode
{
	SCALING_3D_MODE_BILINEAR,
	SCALING_3D_MODE_FSR,
	SCALING_3D_MODE_FSR2,
	SCALING_3D_MODE_METALFX_SPATIAL,
	SCALING_3D_MODE_METALFX_TEMPORAL,
	SCALING_3D_MODE_NEAREST,
	SCALING_3D_MODE_MAX
};

enum PositionalShadowAtlasQuadrantSubdiv
{
	SHADOW_ATLAS_QUADRANT_SUBDIV_DISABLED,
	SHADOW_ATLAS_QUADRANT_SUBDIV_1,
	SHADOW_ATLAS_QUADRANT_SUBDIV_4,
	SHADOW_ATLAS_QUADRANT_SUBDIV_16,
	SHADOW_ATLAS_QUADRANT_SUBDIV_64,
	SHADOW_ATLAS_QUADRANT_SUBDIV_256,
	SHADOW_ATLAS_QUADRANT_SUBDIV_1024,
	SHADOW_ATLAS_QUADRANT_SUBDIV_MAX,
};

enum MSAA
{
	MSAA_DISABLED,
	MSAA_2X,
	MSAA_4X,
	MSAA_8X,
	MSAA_MAX
};

enum AnisotropicFiltering
{
	ANISOTROPY_DISABLED,
	ANISOTROPY_2X,
	ANISOTROPY_4X,
	ANISOTROPY_8X,
	ANISOTROPY_16X,
	ANISOTROPY_MAX
};

enum ScreenSpaceAA
{
	SCREEN_SPACE_AA_DISABLED,
	SCREEN_SPACE_AA_FXAA,
	SCREEN_SPACE_AA_SMAA,
	SCREEN_SPACE_AA_MAX
};

enum RenderInfo
{
	RENDER_INFO_OBJECTS_IN_FRAME,
	RENDER_INFO_PRIMITIVES_IN_FRAME,
	RENDER_INFO_DRAW_CALLS_IN_FRAME,
	RENDER_INFO_MAX
};

enum RenderInfoType
{
	RENDER_INFO_TYPE_VISIBLE,
	RENDER_INFO_TYPE_SHADOW,
	RENDER_INFO_TYPE_CANVAS,
	RENDER_INFO_TYPE_MAX
};

enum DebugDraw
{
	DEBUG_DRAW_DISABLED,
	DEBUG_DRAW_UNSHADED,
	DEBUG_DRAW_LIGHTING,
	DEBUG_DRAW_OVERDRAW,
	DEBUG_DRAW_WIREFRAME,
	DEBUG_DRAW_NORMAL_BUFFER,
	DEBUG_DRAW_VOXEL_GI_ALBEDO,
	DEBUG_DRAW_VOXEL_GI_LIGHTING,
	DEBUG_DRAW_VOXEL_GI_EMISSION,
	DEBUG_DRAW_SHADOW_ATLAS,
	DEBUG_DRAW_DIRECTIONAL_SHADOW_ATLAS,
	DEBUG_DRAW_SCENE_LUMINANCE,
	DEBUG_DRAW_SSAO,
	DEBUG_DRAW_SSIL,
	DEBUG_DRAW_PSSM_SPLITS,
	DEBUG_DRAW_DECAL_ATLAS,
	DEBUG_DRAW_SDFGI,
	DEBUG_DRAW_SDFGI_PROBES,
	DEBUG_DRAW_GI_BUFFER,
	DEBUG_DRAW_DISABLE_LOD,
	DEBUG_DRAW_CLUSTER_OMNI_LIGHTS,
	DEBUG_DRAW_CLUSTER_SPOT_LIGHTS,
	DEBUG_DRAW_CLUSTER_DECALS,
	DEBUG_DRAW_CLUSTER_REFLECTION_PROBES,
	DEBUG_DRAW_OCCLUDERS,
	DEBUG_DRAW_MOTION_VECTORS,
	DEBUG_DRAW_INTERNAL_BUFFER,
	DEBUG_DRAW_CLUSTER_AREA_LIGHTS,
	DEBUG_DRAW_AREA_LIGHT_ATLAS,
};

enum DefaultCanvasItemTextureFilter
{
	DEFAULT_CANVAS_ITEM_TEXTURE_FILTER_NEAREST,
	DEFAULT_CANVAS_ITEM_TEXTURE_FILTER_LINEAR,
	DEFAULT_CANVAS_ITEM_TEXTURE_FILTER_LINEAR_WITH_MIPMAPS,
	DEFAULT_CANVAS_ITEM_TEXTURE_FILTER_NEAREST_WITH_MIPMAPS,
	DEFAULT_CANVAS_ITEM_TEXTURE_FILTER_PARENT_NODE,
	DEFAULT_CANVAS_ITEM_TEXTURE_FILTER_MAX
};

enum DefaultCanvasItemTextureRepeat
{
	DEFAULT_CANVAS_ITEM_TEXTURE_REPEAT_DISABLED,
	DEFAULT_CANVAS_ITEM_TEXTURE_REPEAT_ENABLED,
	DEFAULT_CANVAS_ITEM_TEXTURE_REPEAT_MIRROR,
	DEFAULT_CANVAS_ITEM_TEXTURE_REPEAT_PARENT_NODE,
	DEFAULT_CANVAS_ITEM_TEXTURE_REPEAT_MAX,
};

enum SDFOversize
{
	SDF_OVERSIZE_100_PERCENT,
	SDF_OVERSIZE_120_PERCENT,
	SDF_OVERSIZE_150_PERCENT,
	SDF_OVERSIZE_200_PERCENT,
	SDF_OVERSIZE_MAX
};

enum SDFScale
{
	SDF_SCALE_100_PERCENT,
	SDF_SCALE_50_PERCENT,
	SDF_SCALE_25_PERCENT,
	SDF_SCALE_MAX
};

enum VRSMode
{
	VRS_DISABLED,
	VRS_TEXTURE,
	VRS_XR,
	VRS_MAX
};

enum VRSUpdateMode
{
	VRS_UPDATE_DISABLED,
	VRS_UPDATE_ONCE,
	VRS_UPDATE_ALWAYS,
	VRS_UPDATE_MAX
};

enum SubWindowDrag
{
	SUB_WINDOW_DRAG_DISABLED,
	SUB_WINDOW_DRAG_MOVE,
	SUB_WINDOW_DRAG_CLOSE,
	SUB_WINDOW_DRAG_RESIZE,
};

enum SubWindowResize
{
	SUB_WINDOW_RESIZE_DISABLED,
	SUB_WINDOW_RESIZE_TOP_LEFT,
	SUB_WINDOW_RESIZE_TOP,
	SUB_WINDOW_RESIZE_TOP_RIGHT,
	SUB_WINDOW_RESIZE_LEFT,
	SUB_WINDOW_RESIZE_RIGHT,
	SUB_WINDOW_RESIZE_BOTTOM_LEFT,
	SUB_WINDOW_RESIZE_BOTTOM,
	SUB_WINDOW_RESIZE_BOTTOM_RIGHT,
	SUB_WINDOW_RESIZE_MAX
};

enum ClearMode
{
	CLEAR_MODE_ALWAYS,
	CLEAR_MODE_NEVER,
	CLEAR_MODE_ONCE
};

enum UpdateMode
{
	UPDATE_DISABLED,
	UPDATE_ONCE,
	UPDATE_WHEN_VISIBLE,
	UPDATE_WHEN_PARENT_VISIBLE,
	UPDATE_ALWAYS
};

enum Mode
{
	MODE_WINDOWED = DisplayServerEnums::WINDOW_MODE_WINDOWED,
	MODE_MINIMIZED = DisplayServerEnums::WINDOW_MODE_MINIMIZED,
	MODE_MAXIMIZED = DisplayServerEnums::WINDOW_MODE_MAXIMIZED,
	MODE_FULLSCREEN = DisplayServerEnums::WINDOW_MODE_FULLSCREEN,
	MODE_EXCLUSIVE_FULLSCREEN = DisplayServerEnums::WINDOW_MODE_EXCLUSIVE_FULLSCREEN,
};

enum Flags
{
	FLAG_RESIZE_DISABLED = DisplayServerEnums::WINDOW_FLAG_RESIZE_DISABLED,
	FLAG_BORDERLESS = DisplayServerEnums::WINDOW_FLAG_BORDERLESS,
	FLAG_ALWAYS_ON_TOP = DisplayServerEnums::WINDOW_FLAG_ALWAYS_ON_TOP,
	FLAG_TRANSPARENT = DisplayServerEnums::WINDOW_FLAG_TRANSPARENT,
	FLAG_NO_FOCUS = DisplayServerEnums::WINDOW_FLAG_NO_FOCUS,
	FLAG_POPUP = DisplayServerEnums::WINDOW_FLAG_POPUP,
	FLAG_EXTEND_TO_TITLE = DisplayServerEnums::WINDOW_FLAG_EXTEND_TO_TITLE,
	FLAG_MOUSE_PASSTHROUGH = DisplayServerEnums::WINDOW_FLAG_MOUSE_PASSTHROUGH,
	FLAG_SHARP_CORNERS = DisplayServerEnums::WINDOW_FLAG_SHARP_CORNERS,
	FLAG_EXCLUDE_FROM_CAPTURE = DisplayServerEnums::WINDOW_FLAG_EXCLUDE_FROM_CAPTURE,
	FLAG_POPUP_WM_HINT = DisplayServerEnums::WINDOW_FLAG_POPUP_WM_HINT,
	FLAG_MINIMIZE_DISABLED = DisplayServerEnums::WINDOW_FLAG_MINIMIZE_DISABLED,
	FLAG_MAXIMIZE_DISABLED = DisplayServerEnums::WINDOW_FLAG_MAXIMIZE_DISABLED,
	FLAG_MAX = DisplayServerEnums::WINDOW_FLAG_MAX,
};

enum ContentScaleMode
{
	CONTENT_SCALE_MODE_DISABLED,
	CONTENT_SCALE_MODE_CANVAS_ITEMS,
	CONTENT_SCALE_MODE_VIEWPORT,
};

enum ContentScaleAspect
{
	CONTENT_SCALE_ASPECT_IGNORE,
	CONTENT_SCALE_ASPECT_KEEP,
	CONTENT_SCALE_ASPECT_KEEP_WIDTH,
	CONTENT_SCALE_ASPECT_KEEP_HEIGHT,
	CONTENT_SCALE_ASPECT_EXPAND,
};

enum ContentScaleStretch
{
	CONTENT_SCALE_STRETCH_FRACTIONAL,
	CONTENT_SCALE_STRETCH_INTEGER,
};

enum LayoutDirection
{
	LAYOUT_DIRECTION_INHERITED,
	LAYOUT_DIRECTION_APPLICATION_LOCALE,
	LAYOUT_DIRECTION_LTR,
	LAYOUT_DIRECTION_RTL,
	LAYOUT_DIRECTION_SYSTEM_LOCALE,
	LAYOUT_DIRECTION_MAX,
#ifndef DISABLE_DEPRECATED
	LAYOUT_DIRECTION_LOCALE = LAYOUT_DIRECTION_APPLICATION_LOCALE,
#endif // DISABLE_DEPRECATED
};

enum WindowInitialPosition
{
	WINDOW_INITIAL_POSITION_ABSOLUTE,
	WINDOW_INITIAL_POSITION_CENTER_PRIMARY_SCREEN,
	WINDOW_INITIAL_POSITION_CENTER_MAIN_WINDOW_SCREEN,
	WINDOW_INITIAL_POSITION_CENTER_OTHER_SCREEN,
	WINDOW_INITIAL_POSITION_CENTER_SCREEN_WITH_MOUSE_FOCUS,
	WINDOW_INITIAL_POSITION_CENTER_SCREEN_WITH_KEYBOARD_FOCUS,
};

enum class FileSortOption
{
	NAME,
	NAME_REVERSE,
	TYPE,
	TYPE_REVERSE,
	MODIFIED_TIME,
	MODIFIED_TIME_REVERSE,
	MAX
};

enum Access
{
	ACCESS_RESOURCES,
	ACCESS_USERDATA,
	ACCESS_FILESYSTEM,
};

enum FileMode
{
	FILE_MODE_OPEN_FILE,
	FILE_MODE_OPEN_FILES,
	FILE_MODE_OPEN_DIR,
	FILE_MODE_OPEN_ANY,
	FILE_MODE_SAVE_FILE,
};

enum DisplayMode
{
	DISPLAY_THUMBNAILS,
	DISPLAY_LIST,
	DISPLAY_MAX
};

enum ItemMenu
{
	ITEM_MENU_COPY_PATH,
	ITEM_MENU_DELETE,
	ITEM_MENU_REFRESH,
	ITEM_MENU_NEW_FOLDER,
	ITEM_MENU_SHOW_IN_EXPLORER,
	ITEM_MENU_SHOW_BUNDLE_CONTENT,
	ITEM_MENU_GO_UP,
	ITEM_MENU_TOGGLE_HIDDEN,
	ITEM_MENU_FIND,
	ITEM_MENU_FOCUS_PATH,
};

enum Customization
{
	CUSTOMIZATION_HIDDEN_FILES,
	CUSTOMIZATION_CREATE_FOLDER,
	CUSTOMIZATION_FILE_FILTER,
	CUSTOMIZATION_FILE_SORT,
	CUSTOMIZATION_FAVORITES,
	CUSTOMIZATION_RECENT,
	CUSTOMIZATION_LAYOUT,
	CUSTOMIZATION_OVERWRITE_WARNING,
	CUSTOMIZATION_DELETE,
	CUSTOMIZATION_MAX
};
} // namespace ViewportEnums

struct ViewportState
{
	using SubWindow = Pair<Pair<Window*, RID>, Pair<Rect2i, bool>>;

	Viewport* parent = nullptr;
	Viewport* gui_parent = nullptr;
	HashSet<CanvasLayer*> canvas_layers;

	bool use_font_oversampling = true;
	float font_oversampling = 1.0f;
	float font_oversampling_override = 0.0f;

	RID viewport;
	RID current_canvas;
	RID subwindow_canvas;

	Transform2D canvas_transform;
	Transform2D global_canvas_transform;
	Transform2D stretch_transform;

	Size2i size = Size2i(512, 512);
	int view_count = 1;
	Size2 size_2d_override;
	bool size_allocated = false;

	RID contact_2d_debug;
	RID contact_3d_debug_multimesh;
	RID contact_3d_debug_instance;

	bool transparent_bg = false;
	bool use_hdr_2d = false;

	bool snap_controls_to_pixels = true;
	bool snap_2d_transforms_to_pixel = false;
	bool snap_2d_vertices_to_pixel = false;

#if !defined(PHYSICS_2D_DISABLED) || !defined(PHYSICS_3D_DISABLED)
	bool physics_object_picking = false;
	bool physics_object_picking_sort = false;
	bool physics_object_picking_first_only = false;
	List<InputEvent> physics_picking_events;
	Transform3D physics_last_object_transform;
	Transform3D physics_last_camera_transform;
#endif

	bool handle_input_locally = true;
	bool local_input_handled = false;
	bool propagate_shortcuts_to_parent = false;
	bool shortcut_use_focus_owner = true;

	Ref<World2D> world_2d;

	String input_group;
	String shortcut_input_group;
	String unhandled_input_group;
	String unhandled_key_input_group;

	bool disable_3d = false;
	RID texture_rid;

	ViewportEnums::DebugDraw debug_draw = ViewportEnums::DEBUG_DRAW_DISABLED;

	int positional_shadow_atlas_size = 2048;
	bool positional_shadow_atlas_16_bits = true;
	ViewportEnums::PositionalShadowAtlasQuadrantSubdiv positional_shadow_atlas_quadrant_subdiv[4];

	ViewportEnums::MSAA msaa_2d = ViewportEnums::MSAA_DISABLED;
	ViewportEnums::MSAA msaa_3d = ViewportEnums::MSAA_DISABLED;
	ViewportEnums::ScreenSpaceAA screen_space_aa = ViewportEnums::SCREEN_SPACE_AA_DISABLED;
	bool use_taa = false;

	ViewportEnums::Scaling3DMode scaling_3d_mode = ViewportEnums::SCALING_3D_MODE_BILINEAR;
	float scaling_3d_scale = 1.0f;
	float fsr_sharpness = 0.2f;
	float texture_mipmap_bias = 0.0f;
	ViewportEnums::AnisotropicFiltering anisotropic_filtering_level = ViewportEnums::ANISOTROPY_4X;
	bool use_debanding = false;
	float mesh_lod_threshold = 1.0f;
	bool use_occlusion_culling = false;

	Ref<ViewportTexture> default_texture;
	HashSet<ViewportTexture*> viewport_textures;

	ViewportEnums::SDFOversize sdf_oversize = ViewportEnums::SDF_OVERSIZE_120_PERCENT;
	ViewportEnums::SDFScale sdf_scale = ViewportEnums::SDF_SCALE_50_PERCENT;
	uint32_t canvas_cull_mask = 0xffffffff;

	ViewportEnums::VRSMode vrs_mode = ViewportEnums::VRS_DISABLED;
	ViewportEnums::VRSUpdateMode vrs_update_mode = ViewportEnums::VRS_UPDATE_ONCE;
	Ref<Texture2D> vrs_texture;

	bool gui_mouse_in_viewport = false;
	Control* gui_mouse_focus = nullptr;
	Control* gui_mouse_click_grabber = nullptr;
	uint32_t gui_mouse_focus_mask = 0;
	Control* gui_key_focus = nullptr;
	bool gui_hide_focus = false;
	bool gui_sending_mouse_enter_exit_notifications = false;
	Window* gui_subwindow_over = nullptr;
	Window* gui_windowmanager_window_over = nullptr;
	Control* gui_drag_mouse_over = nullptr;
	Control* gui_tooltip_control = nullptr;
	Window* gui_tooltip_popup = nullptr;
	Label* gui_tooltip_label = nullptr;
	String gui_tooltip_text;
	Point2 gui_tooltip_pos;
	Point2 gui_last_mouse_pos;
	Point2 gui_drag_accum;
	bool gui_drag_attempted = false;
	String gui_drag_description;
	Ref<SceneTreeTimer> gui_tooltip_timer;
	double gui_tooltip_delay = 0.0;
	bool gui_roots_order_dirty = false;
	List<Control*> gui_roots;
	int gui_canvas_sort_index = 0;
	bool gui_dragging = false;
	bool gui_global_dragging = false;
	bool gui_drag_successful = false;
	Control* gui_target_control = nullptr;
	bool gui_embed_subwindows_hint = false;
	int gui_drag_threshold = 10;

	Window* gui_subwindow_focused = nullptr;
	Window* gui_currently_dragged_subwindow = nullptr;
	ViewportEnums::SubWindowDrag gui_subwindow_drag = ViewportEnums::SUB_WINDOW_DRAG_DISABLED;
	Vector2 gui_subwindow_drag_from;
	Vector2 gui_subwindow_drag_pos;
	Rect2i gui_subwindow_drag_close_rect;
	bool gui_subwindow_drag_close_inside = false;
	ViewportEnums::SubWindowResize gui_subwindow_resize_mode = ViewportEnums::SUB_WINDOW_RESIZE_DISABLED;
	Rect2i gui_subwindow_resize_from_rect;

	Vector<SubWindow> gui_sub_windows;

	ViewportEnums::DefaultCanvasItemTextureFilter default_canvas_item_texture_filter =
		ViewportEnums::DEFAULT_CANVAS_ITEM_TEXTURE_FILTER_LINEAR;
	mutable RenderingServerEnums::CanvasItemTextureFilter default_canvas_item_texture_filter_cache =
		RenderingServerEnums::CANVAS_ITEM_TEXTURE_FILTER_LINEAR;
	ViewportEnums::DefaultCanvasItemTextureRepeat default_canvas_item_texture_repeat =
		ViewportEnums::DEFAULT_CANVAS_ITEM_TEXTURE_REPEAT_DISABLED;
	mutable RenderingServerEnums::CanvasItemTextureRepeat default_canvas_item_texture_repeat_cache =
		RenderingServerEnums::CANVAS_ITEM_TEXTURE_REPEAT_DISABLED;

	bool disable_input = false;
	bool disable_input_override = false;
	uint64_t event_count = 0;

	AudioListener2D* audio_listener_2d = nullptr;
	bool is_audio_listener_2d_enabled = false;
	RID internal_audio_listener_2d;
	Camera2D* camera_2d = nullptr;

#ifndef _3D_DISABLED
#ifndef XR_DISABLED
	bool use_xr = false;
#endif
	AudioListener3D* audio_listener_3d = nullptr;
	HashSet<AudioListener3D*> audio_listener_3d_set;
	bool is_audio_listener_3d_enabled = false;
	RID internal_audio_listener_3d;
	Camera3D* camera_3d = nullptr;
	HashSet<Camera3D*> camera_3d_set;
	Ref<World3D> world_3d;
	Ref<World3D> own_world_3d;
#endif
};

struct SubViewportState
{
	ViewportEnums::UpdateMode update_mode = ViewportEnums::UPDATE_WHEN_VISIBLE;
	ViewportEnums::ClearMode clear_mode = ViewportEnums::CLEAR_MODE_ALWAYS;
	bool size_2d_override_stretch = false;
};

struct WindowState
{
	static constexpr int DEFAULT_WINDOW_SIZE = 100;

	DisplayServerEnums::WindowID window_id = DisplayServerEnums::INVALID_WINDOW_ID;
	bool initialized = false;

	String title;
	String displayed_title;
	mutable int current_screen = 0;
	mutable Point2i position;
	mutable Size2i size = Size2i(DEFAULT_WINDOW_SIZE, DEFAULT_WINDOW_SIZE);
	mutable Size2i min_size;
	mutable Size2i max_size;
	mutable Vector<Vector2> mpath;
	mutable ViewportEnums::Mode mode = ViewportEnums::MODE_WINDOWED;
	mutable ViewportEnums::Mode toggle_fullscreen_previous_mode = ViewportEnums::MODE_WINDOWED;
	mutable bool flags[ViewportEnums::FLAG_MAX] = {};
	bool visible = true;
	bool focused = false;
	ViewportEnums::WindowInitialPosition initial_position =
		ViewportEnums::WINDOW_INITIAL_POSITION_ABSOLUTE;
	bool force_native = false;
	mutable bool hdr_output_requested = false;

	bool fullscreen_shortcut_enabled = false;
	bool transient = false;
	bool transient_to_focused = false;
	bool exclusive = false;
	bool wrap_controls = false;
	bool updating_child_controls = false;
	bool updating_embedded_window = false;
	bool clamp_to_embedder = false;
	bool unparent_when_invisible = false;
	bool keep_title_visible = false;

	ViewportEnums::LayoutDirection layout_dir = ViewportEnums::LAYOUT_DIRECTION_INHERITED;

	Size2i content_scale_size;
	ViewportEnums::ContentScaleMode content_scale_mode = ViewportEnums::CONTENT_SCALE_MODE_DISABLED;
	ViewportEnums::ContentScaleAspect content_scale_aspect = ViewportEnums::CONTENT_SCALE_ASPECT_IGNORE;
	ViewportEnums::ContentScaleStretch content_scale_stretch = ViewportEnums::CONTENT_SCALE_STRETCH_FRACTIONAL;
	real_t content_scale_factor = 1.0;

	RID accessibility_title_element;
	RID accessibility_announcement_element;
	String announcement;
	String accessibility_name;
	String accessibility_description;

	Size2i max_size_used;
	Rect2i nonclient_area;

	Window* transient_parent = nullptr;
	Window* exclusive_child = nullptr;
	HashSet<Window*> transient_children;

	ThemeOwner* theme_owner = nullptr;
	Ref<Theme> theme;
	String theme_type_variation;

	bool bulk_theme_override = false;
	Theme::ThemeIconMap theme_icon_override;
	Theme::ThemeStyleMap theme_style_override;
	Theme::ThemeFontMap theme_font_override;
	Theme::ThemeFontSizeMap theme_font_size_override;
	Theme::ThemeColorMap theme_color_override;
	Theme::ThemeConstantMap theme_constant_override;

	mutable HashMap<String, Theme::ThemeIconMap> theme_icon_cache;
	mutable HashMap<String, Theme::ThemeStyleMap> theme_style_cache;
	mutable HashMap<String, Theme::ThemeFontMap> theme_font_cache;
	mutable HashMap<String, Theme::ThemeFontSizeMap> theme_font_size_cache;
	mutable HashMap<String, Theme::ThemeColorMap> theme_color_cache;
	mutable HashMap<String, Theme::ThemeConstantMap> theme_constant_cache;

	Ref<StyleBox> tc_embedded_border;
	Ref<StyleBox> tc_embedded_unfocused_border;
	Ref<Font> tc_title_font;
	int tc_title_font_size = 0;
	Color tc_title_color;
	int tc_title_height = 0;
	Color tc_title_outline_modulate;
	int tc_title_outline_size = 0;
	Ref<Texture2D> tc_close;
	Ref<Texture2D> tc_close_pressed;
	int tc_close_h_offset = 0;
	int tc_close_v_offset = 0;
	int tc_resize_margin = 0;

	Viewport* embedder = nullptr;
	Transform2D window_transform;
	bool mouse_in_window = false;
};

struct PopupState
{
	PopupTracker::State tracker = {{}, {false, PopupTracker::HIDE_REASON_NONE}};
	bool is_panel = false;
	Panel* panel = nullptr;
	bool close_on_accept = false;
	Ref<StyleBox> tc_panel_style;
	mutable Rect2i pre_popup_rect;
};

struct PopupMenuItem;
struct PopupMenuState;
struct DialogState;
struct FileDialogState;

class Viewport : public Node
{
public:
	enum ViewportKind
	{
		VIEWPORT_SUB_VIEWPORT,
		VIEWPORT_WINDOW,
		VIEWPORT_POPUP,
		VIEWPORT_POPUP_MENU,
		VIEWPORT_DIALOG,
		VIEWPORT_FILE_DIALOG,
	};

	using Scaling3DMode = ViewportEnums::Scaling3DMode;
	static constexpr Scaling3DMode SCALING_3D_MODE_BILINEAR = ViewportEnums::SCALING_3D_MODE_BILINEAR;
	static constexpr Scaling3DMode SCALING_3D_MODE_FSR = ViewportEnums::SCALING_3D_MODE_FSR;
	static constexpr Scaling3DMode SCALING_3D_MODE_FSR2 = ViewportEnums::SCALING_3D_MODE_FSR2;
	static constexpr Scaling3DMode SCALING_3D_MODE_METALFX_SPATIAL = ViewportEnums::SCALING_3D_MODE_METALFX_SPATIAL;
	static constexpr Scaling3DMode SCALING_3D_MODE_METALFX_TEMPORAL = ViewportEnums::SCALING_3D_MODE_METALFX_TEMPORAL;
	static constexpr Scaling3DMode SCALING_3D_MODE_NEAREST = ViewportEnums::SCALING_3D_MODE_NEAREST;
	static constexpr Scaling3DMode SCALING_3D_MODE_MAX = ViewportEnums::SCALING_3D_MODE_MAX;

	using PositionalShadowAtlasQuadrantSubdiv = ViewportEnums::PositionalShadowAtlasQuadrantSubdiv;
	static constexpr PositionalShadowAtlasQuadrantSubdiv SHADOW_ATLAS_QUADRANT_SUBDIV_DISABLED = ViewportEnums::SHADOW_ATLAS_QUADRANT_SUBDIV_DISABLED;
	static constexpr PositionalShadowAtlasQuadrantSubdiv SHADOW_ATLAS_QUADRANT_SUBDIV_1 = ViewportEnums::SHADOW_ATLAS_QUADRANT_SUBDIV_1;
	static constexpr PositionalShadowAtlasQuadrantSubdiv SHADOW_ATLAS_QUADRANT_SUBDIV_4 = ViewportEnums::SHADOW_ATLAS_QUADRANT_SUBDIV_4;
	static constexpr PositionalShadowAtlasQuadrantSubdiv SHADOW_ATLAS_QUADRANT_SUBDIV_16 = ViewportEnums::SHADOW_ATLAS_QUADRANT_SUBDIV_16;
	static constexpr PositionalShadowAtlasQuadrantSubdiv SHADOW_ATLAS_QUADRANT_SUBDIV_64 = ViewportEnums::SHADOW_ATLAS_QUADRANT_SUBDIV_64;
	static constexpr PositionalShadowAtlasQuadrantSubdiv SHADOW_ATLAS_QUADRANT_SUBDIV_256 = ViewportEnums::SHADOW_ATLAS_QUADRANT_SUBDIV_256;
	static constexpr PositionalShadowAtlasQuadrantSubdiv SHADOW_ATLAS_QUADRANT_SUBDIV_1024 = ViewportEnums::SHADOW_ATLAS_QUADRANT_SUBDIV_1024;
	static constexpr PositionalShadowAtlasQuadrantSubdiv SHADOW_ATLAS_QUADRANT_SUBDIV_MAX = ViewportEnums::SHADOW_ATLAS_QUADRANT_SUBDIV_MAX;

	using MSAA = ViewportEnums::MSAA;
	static constexpr MSAA MSAA_DISABLED = ViewportEnums::MSAA_DISABLED;
	static constexpr MSAA MSAA_2X = ViewportEnums::MSAA_2X;
	static constexpr MSAA MSAA_4X = ViewportEnums::MSAA_4X;
	static constexpr MSAA MSAA_8X = ViewportEnums::MSAA_8X;
	static constexpr MSAA MSAA_MAX = ViewportEnums::MSAA_MAX;

	using AnisotropicFiltering = ViewportEnums::AnisotropicFiltering;
	static constexpr AnisotropicFiltering ANISOTROPY_DISABLED = ViewportEnums::ANISOTROPY_DISABLED;
	static constexpr AnisotropicFiltering ANISOTROPY_2X = ViewportEnums::ANISOTROPY_2X;
	static constexpr AnisotropicFiltering ANISOTROPY_4X = ViewportEnums::ANISOTROPY_4X;
	static constexpr AnisotropicFiltering ANISOTROPY_8X = ViewportEnums::ANISOTROPY_8X;
	static constexpr AnisotropicFiltering ANISOTROPY_16X = ViewportEnums::ANISOTROPY_16X;
	static constexpr AnisotropicFiltering ANISOTROPY_MAX = ViewportEnums::ANISOTROPY_MAX;

	using ScreenSpaceAA = ViewportEnums::ScreenSpaceAA;
	static constexpr ScreenSpaceAA SCREEN_SPACE_AA_DISABLED = ViewportEnums::SCREEN_SPACE_AA_DISABLED;
	static constexpr ScreenSpaceAA SCREEN_SPACE_AA_FXAA = ViewportEnums::SCREEN_SPACE_AA_FXAA;
	static constexpr ScreenSpaceAA SCREEN_SPACE_AA_SMAA = ViewportEnums::SCREEN_SPACE_AA_SMAA;
	static constexpr ScreenSpaceAA SCREEN_SPACE_AA_MAX = ViewportEnums::SCREEN_SPACE_AA_MAX;

	using RenderInfo = ViewportEnums::RenderInfo;
	static constexpr RenderInfo RENDER_INFO_OBJECTS_IN_FRAME = ViewportEnums::RENDER_INFO_OBJECTS_IN_FRAME;
	static constexpr RenderInfo RENDER_INFO_PRIMITIVES_IN_FRAME = ViewportEnums::RENDER_INFO_PRIMITIVES_IN_FRAME;
	static constexpr RenderInfo RENDER_INFO_DRAW_CALLS_IN_FRAME = ViewportEnums::RENDER_INFO_DRAW_CALLS_IN_FRAME;
	static constexpr RenderInfo RENDER_INFO_MAX = ViewportEnums::RENDER_INFO_MAX;

	using RenderInfoType = ViewportEnums::RenderInfoType;
	static constexpr RenderInfoType RENDER_INFO_TYPE_VISIBLE = ViewportEnums::RENDER_INFO_TYPE_VISIBLE;
	static constexpr RenderInfoType RENDER_INFO_TYPE_SHADOW = ViewportEnums::RENDER_INFO_TYPE_SHADOW;
	static constexpr RenderInfoType RENDER_INFO_TYPE_CANVAS = ViewportEnums::RENDER_INFO_TYPE_CANVAS;
	static constexpr RenderInfoType RENDER_INFO_TYPE_MAX = ViewportEnums::RENDER_INFO_TYPE_MAX;

	using DebugDraw = ViewportEnums::DebugDraw;
	static constexpr DebugDraw DEBUG_DRAW_DISABLED = ViewportEnums::DEBUG_DRAW_DISABLED;
	static constexpr DebugDraw DEBUG_DRAW_UNSHADED = ViewportEnums::DEBUG_DRAW_UNSHADED;
	static constexpr DebugDraw DEBUG_DRAW_LIGHTING = ViewportEnums::DEBUG_DRAW_LIGHTING;
	static constexpr DebugDraw DEBUG_DRAW_OVERDRAW = ViewportEnums::DEBUG_DRAW_OVERDRAW;
	static constexpr DebugDraw DEBUG_DRAW_WIREFRAME = ViewportEnums::DEBUG_DRAW_WIREFRAME;
	static constexpr DebugDraw DEBUG_DRAW_NORMAL_BUFFER = ViewportEnums::DEBUG_DRAW_NORMAL_BUFFER;
	static constexpr DebugDraw DEBUG_DRAW_VOXEL_GI_ALBEDO = ViewportEnums::DEBUG_DRAW_VOXEL_GI_ALBEDO;
	static constexpr DebugDraw DEBUG_DRAW_VOXEL_GI_LIGHTING = ViewportEnums::DEBUG_DRAW_VOXEL_GI_LIGHTING;
	static constexpr DebugDraw DEBUG_DRAW_VOXEL_GI_EMISSION = ViewportEnums::DEBUG_DRAW_VOXEL_GI_EMISSION;
	static constexpr DebugDraw DEBUG_DRAW_SHADOW_ATLAS = ViewportEnums::DEBUG_DRAW_SHADOW_ATLAS;
	static constexpr DebugDraw DEBUG_DRAW_DIRECTIONAL_SHADOW_ATLAS = ViewportEnums::DEBUG_DRAW_DIRECTIONAL_SHADOW_ATLAS;
	static constexpr DebugDraw DEBUG_DRAW_SCENE_LUMINANCE = ViewportEnums::DEBUG_DRAW_SCENE_LUMINANCE;
	static constexpr DebugDraw DEBUG_DRAW_SSAO = ViewportEnums::DEBUG_DRAW_SSAO;
	static constexpr DebugDraw DEBUG_DRAW_SSIL = ViewportEnums::DEBUG_DRAW_SSIL;
	static constexpr DebugDraw DEBUG_DRAW_PSSM_SPLITS = ViewportEnums::DEBUG_DRAW_PSSM_SPLITS;
	static constexpr DebugDraw DEBUG_DRAW_DECAL_ATLAS = ViewportEnums::DEBUG_DRAW_DECAL_ATLAS;
	static constexpr DebugDraw DEBUG_DRAW_SDFGI = ViewportEnums::DEBUG_DRAW_SDFGI;
	static constexpr DebugDraw DEBUG_DRAW_SDFGI_PROBES = ViewportEnums::DEBUG_DRAW_SDFGI_PROBES;
	static constexpr DebugDraw DEBUG_DRAW_GI_BUFFER = ViewportEnums::DEBUG_DRAW_GI_BUFFER;
	static constexpr DebugDraw DEBUG_DRAW_DISABLE_LOD = ViewportEnums::DEBUG_DRAW_DISABLE_LOD;
	static constexpr DebugDraw DEBUG_DRAW_CLUSTER_OMNI_LIGHTS = ViewportEnums::DEBUG_DRAW_CLUSTER_OMNI_LIGHTS;
	static constexpr DebugDraw DEBUG_DRAW_CLUSTER_SPOT_LIGHTS = ViewportEnums::DEBUG_DRAW_CLUSTER_SPOT_LIGHTS;
	static constexpr DebugDraw DEBUG_DRAW_CLUSTER_DECALS = ViewportEnums::DEBUG_DRAW_CLUSTER_DECALS;
	static constexpr DebugDraw DEBUG_DRAW_CLUSTER_REFLECTION_PROBES = ViewportEnums::DEBUG_DRAW_CLUSTER_REFLECTION_PROBES;
	static constexpr DebugDraw DEBUG_DRAW_OCCLUDERS = ViewportEnums::DEBUG_DRAW_OCCLUDERS;
	static constexpr DebugDraw DEBUG_DRAW_MOTION_VECTORS = ViewportEnums::DEBUG_DRAW_MOTION_VECTORS;
	static constexpr DebugDraw DEBUG_DRAW_INTERNAL_BUFFER = ViewportEnums::DEBUG_DRAW_INTERNAL_BUFFER;
	static constexpr DebugDraw DEBUG_DRAW_CLUSTER_AREA_LIGHTS = ViewportEnums::DEBUG_DRAW_CLUSTER_AREA_LIGHTS;
	static constexpr DebugDraw DEBUG_DRAW_AREA_LIGHT_ATLAS = ViewportEnums::DEBUG_DRAW_AREA_LIGHT_ATLAS;

	using DefaultCanvasItemTextureFilter = ViewportEnums::DefaultCanvasItemTextureFilter;
	static constexpr DefaultCanvasItemTextureFilter DEFAULT_CANVAS_ITEM_TEXTURE_FILTER_NEAREST = ViewportEnums::DEFAULT_CANVAS_ITEM_TEXTURE_FILTER_NEAREST;
	static constexpr DefaultCanvasItemTextureFilter DEFAULT_CANVAS_ITEM_TEXTURE_FILTER_LINEAR = ViewportEnums::DEFAULT_CANVAS_ITEM_TEXTURE_FILTER_LINEAR;
	static constexpr DefaultCanvasItemTextureFilter DEFAULT_CANVAS_ITEM_TEXTURE_FILTER_LINEAR_WITH_MIPMAPS = ViewportEnums::DEFAULT_CANVAS_ITEM_TEXTURE_FILTER_LINEAR_WITH_MIPMAPS;
	static constexpr DefaultCanvasItemTextureFilter DEFAULT_CANVAS_ITEM_TEXTURE_FILTER_NEAREST_WITH_MIPMAPS = ViewportEnums::DEFAULT_CANVAS_ITEM_TEXTURE_FILTER_NEAREST_WITH_MIPMAPS;
	static constexpr DefaultCanvasItemTextureFilter DEFAULT_CANVAS_ITEM_TEXTURE_FILTER_PARENT_NODE = ViewportEnums::DEFAULT_CANVAS_ITEM_TEXTURE_FILTER_PARENT_NODE;
	static constexpr DefaultCanvasItemTextureFilter DEFAULT_CANVAS_ITEM_TEXTURE_FILTER_MAX = ViewportEnums::DEFAULT_CANVAS_ITEM_TEXTURE_FILTER_MAX;

	using DefaultCanvasItemTextureRepeat = ViewportEnums::DefaultCanvasItemTextureRepeat;
	static constexpr DefaultCanvasItemTextureRepeat DEFAULT_CANVAS_ITEM_TEXTURE_REPEAT_DISABLED = ViewportEnums::DEFAULT_CANVAS_ITEM_TEXTURE_REPEAT_DISABLED;
	static constexpr DefaultCanvasItemTextureRepeat DEFAULT_CANVAS_ITEM_TEXTURE_REPEAT_ENABLED = ViewportEnums::DEFAULT_CANVAS_ITEM_TEXTURE_REPEAT_ENABLED;
	static constexpr DefaultCanvasItemTextureRepeat DEFAULT_CANVAS_ITEM_TEXTURE_REPEAT_MIRROR = ViewportEnums::DEFAULT_CANVAS_ITEM_TEXTURE_REPEAT_MIRROR;
	static constexpr DefaultCanvasItemTextureRepeat DEFAULT_CANVAS_ITEM_TEXTURE_REPEAT_PARENT_NODE = ViewportEnums::DEFAULT_CANVAS_ITEM_TEXTURE_REPEAT_PARENT_NODE;
	static constexpr DefaultCanvasItemTextureRepeat DEFAULT_CANVAS_ITEM_TEXTURE_REPEAT_MAX = ViewportEnums::DEFAULT_CANVAS_ITEM_TEXTURE_REPEAT_MAX;

	using SDFOversize = ViewportEnums::SDFOversize;
	static constexpr SDFOversize SDF_OVERSIZE_100_PERCENT = ViewportEnums::SDF_OVERSIZE_100_PERCENT;
	static constexpr SDFOversize SDF_OVERSIZE_120_PERCENT = ViewportEnums::SDF_OVERSIZE_120_PERCENT;
	static constexpr SDFOversize SDF_OVERSIZE_150_PERCENT = ViewportEnums::SDF_OVERSIZE_150_PERCENT;
	static constexpr SDFOversize SDF_OVERSIZE_200_PERCENT = ViewportEnums::SDF_OVERSIZE_200_PERCENT;
	static constexpr SDFOversize SDF_OVERSIZE_MAX = ViewportEnums::SDF_OVERSIZE_MAX;

	using SDFScale = ViewportEnums::SDFScale;
	static constexpr SDFScale SDF_SCALE_100_PERCENT = ViewportEnums::SDF_SCALE_100_PERCENT;
	static constexpr SDFScale SDF_SCALE_50_PERCENT = ViewportEnums::SDF_SCALE_50_PERCENT;
	static constexpr SDFScale SDF_SCALE_25_PERCENT = ViewportEnums::SDF_SCALE_25_PERCENT;
	static constexpr SDFScale SDF_SCALE_MAX = ViewportEnums::SDF_SCALE_MAX;

	enum
	{
		SUBWINDOW_CANVAS_LAYER = 1024,
		DEFAULT_WINDOW_SIZE = 100,
	};

	using VRSMode = ViewportEnums::VRSMode;
	static constexpr VRSMode VRS_DISABLED = ViewportEnums::VRS_DISABLED;
	static constexpr VRSMode VRS_TEXTURE = ViewportEnums::VRS_TEXTURE;
	static constexpr VRSMode VRS_XR = ViewportEnums::VRS_XR;
	static constexpr VRSMode VRS_MAX = ViewportEnums::VRS_MAX;

	using VRSUpdateMode = ViewportEnums::VRSUpdateMode;
	static constexpr VRSUpdateMode VRS_UPDATE_DISABLED = ViewportEnums::VRS_UPDATE_DISABLED;
	static constexpr VRSUpdateMode VRS_UPDATE_ONCE = ViewportEnums::VRS_UPDATE_ONCE;
	static constexpr VRSUpdateMode VRS_UPDATE_ALWAYS = ViewportEnums::VRS_UPDATE_ALWAYS;
	static constexpr VRSUpdateMode VRS_UPDATE_MAX = ViewportEnums::VRS_UPDATE_MAX;

	using SubWindowDrag = ViewportEnums::SubWindowDrag;
	static constexpr SubWindowDrag SUB_WINDOW_DRAG_DISABLED = ViewportEnums::SUB_WINDOW_DRAG_DISABLED;
	static constexpr SubWindowDrag SUB_WINDOW_DRAG_MOVE = ViewportEnums::SUB_WINDOW_DRAG_MOVE;
	static constexpr SubWindowDrag SUB_WINDOW_DRAG_CLOSE = ViewportEnums::SUB_WINDOW_DRAG_CLOSE;
	static constexpr SubWindowDrag SUB_WINDOW_DRAG_RESIZE = ViewportEnums::SUB_WINDOW_DRAG_RESIZE;

	using SubWindowResize = ViewportEnums::SubWindowResize;
	static constexpr SubWindowResize SUB_WINDOW_RESIZE_DISABLED = ViewportEnums::SUB_WINDOW_RESIZE_DISABLED;
	static constexpr SubWindowResize SUB_WINDOW_RESIZE_TOP_LEFT = ViewportEnums::SUB_WINDOW_RESIZE_TOP_LEFT;
	static constexpr SubWindowResize SUB_WINDOW_RESIZE_TOP = ViewportEnums::SUB_WINDOW_RESIZE_TOP;
	static constexpr SubWindowResize SUB_WINDOW_RESIZE_TOP_RIGHT = ViewportEnums::SUB_WINDOW_RESIZE_TOP_RIGHT;
	static constexpr SubWindowResize SUB_WINDOW_RESIZE_LEFT = ViewportEnums::SUB_WINDOW_RESIZE_LEFT;
	static constexpr SubWindowResize SUB_WINDOW_RESIZE_RIGHT = ViewportEnums::SUB_WINDOW_RESIZE_RIGHT;
	static constexpr SubWindowResize SUB_WINDOW_RESIZE_BOTTOM_LEFT = ViewportEnums::SUB_WINDOW_RESIZE_BOTTOM_LEFT;
	static constexpr SubWindowResize SUB_WINDOW_RESIZE_BOTTOM = ViewportEnums::SUB_WINDOW_RESIZE_BOTTOM;
	static constexpr SubWindowResize SUB_WINDOW_RESIZE_BOTTOM_RIGHT = ViewportEnums::SUB_WINDOW_RESIZE_BOTTOM_RIGHT;
	static constexpr SubWindowResize SUB_WINDOW_RESIZE_MAX = ViewportEnums::SUB_WINDOW_RESIZE_MAX;

	// SubViewport enums
	using ClearMode = ViewportEnums::ClearMode;
	static constexpr ClearMode CLEAR_MODE_ALWAYS = ViewportEnums::CLEAR_MODE_ALWAYS;
	static constexpr ClearMode CLEAR_MODE_NEVER = ViewportEnums::CLEAR_MODE_NEVER;
	static constexpr ClearMode CLEAR_MODE_ONCE = ViewportEnums::CLEAR_MODE_ONCE;

	using UpdateMode = ViewportEnums::UpdateMode;
	static constexpr UpdateMode UPDATE_DISABLED = ViewportEnums::UPDATE_DISABLED;
	static constexpr UpdateMode UPDATE_ONCE = ViewportEnums::UPDATE_ONCE;
	static constexpr UpdateMode UPDATE_WHEN_VISIBLE = ViewportEnums::UPDATE_WHEN_VISIBLE;
	static constexpr UpdateMode UPDATE_WHEN_PARENT_VISIBLE = ViewportEnums::UPDATE_WHEN_PARENT_VISIBLE;
	static constexpr UpdateMode UPDATE_ALWAYS = ViewportEnums::UPDATE_ALWAYS;

	// Window enums
	using Mode = ViewportEnums::Mode;
	static constexpr Mode MODE_WINDOWED = ViewportEnums::MODE_WINDOWED;
	static constexpr Mode MODE_MINIMIZED = ViewportEnums::MODE_MINIMIZED;
	static constexpr Mode MODE_MAXIMIZED = ViewportEnums::MODE_MAXIMIZED;
	static constexpr Mode MODE_FULLSCREEN = ViewportEnums::MODE_FULLSCREEN;
	static constexpr Mode MODE_EXCLUSIVE_FULLSCREEN = ViewportEnums::MODE_EXCLUSIVE_FULLSCREEN;

	using Flags = ViewportEnums::Flags;
	static constexpr Flags FLAG_RESIZE_DISABLED = ViewportEnums::FLAG_RESIZE_DISABLED;
	static constexpr Flags FLAG_BORDERLESS = ViewportEnums::FLAG_BORDERLESS;
	static constexpr Flags FLAG_ALWAYS_ON_TOP = ViewportEnums::FLAG_ALWAYS_ON_TOP;
	static constexpr Flags FLAG_TRANSPARENT = ViewportEnums::FLAG_TRANSPARENT;
	static constexpr Flags FLAG_NO_FOCUS = ViewportEnums::FLAG_NO_FOCUS;
	static constexpr Flags FLAG_POPUP = ViewportEnums::FLAG_POPUP;
	static constexpr Flags FLAG_EXTEND_TO_TITLE = ViewportEnums::FLAG_EXTEND_TO_TITLE;
	static constexpr Flags FLAG_MOUSE_PASSTHROUGH = ViewportEnums::FLAG_MOUSE_PASSTHROUGH;
	static constexpr Flags FLAG_SHARP_CORNERS = ViewportEnums::FLAG_SHARP_CORNERS;
	static constexpr Flags FLAG_EXCLUDE_FROM_CAPTURE = ViewportEnums::FLAG_EXCLUDE_FROM_CAPTURE;
	static constexpr Flags FLAG_POPUP_WM_HINT = ViewportEnums::FLAG_POPUP_WM_HINT;
	static constexpr Flags FLAG_MINIMIZE_DISABLED = ViewportEnums::FLAG_MINIMIZE_DISABLED;
	static constexpr Flags FLAG_MAXIMIZE_DISABLED = ViewportEnums::FLAG_MAXIMIZE_DISABLED;
	static constexpr Flags FLAG_MAX = ViewportEnums::FLAG_MAX;

	using ContentScaleMode = ViewportEnums::ContentScaleMode;
	static constexpr ContentScaleMode CONTENT_SCALE_MODE_DISABLED = ViewportEnums::CONTENT_SCALE_MODE_DISABLED;
	static constexpr ContentScaleMode CONTENT_SCALE_MODE_CANVAS_ITEMS = ViewportEnums::CONTENT_SCALE_MODE_CANVAS_ITEMS;
	static constexpr ContentScaleMode CONTENT_SCALE_MODE_VIEWPORT = ViewportEnums::CONTENT_SCALE_MODE_VIEWPORT;

	using ContentScaleAspect = ViewportEnums::ContentScaleAspect;
	static constexpr ContentScaleAspect CONTENT_SCALE_ASPECT_IGNORE = ViewportEnums::CONTENT_SCALE_ASPECT_IGNORE;
	static constexpr ContentScaleAspect CONTENT_SCALE_ASPECT_KEEP = ViewportEnums::CONTENT_SCALE_ASPECT_KEEP;
	static constexpr ContentScaleAspect CONTENT_SCALE_ASPECT_KEEP_WIDTH = ViewportEnums::CONTENT_SCALE_ASPECT_KEEP_WIDTH;
	static constexpr ContentScaleAspect CONTENT_SCALE_ASPECT_KEEP_HEIGHT = ViewportEnums::CONTENT_SCALE_ASPECT_KEEP_HEIGHT;
	static constexpr ContentScaleAspect CONTENT_SCALE_ASPECT_EXPAND = ViewportEnums::CONTENT_SCALE_ASPECT_EXPAND;

	using ContentScaleStretch = ViewportEnums::ContentScaleStretch;
	static constexpr ContentScaleStretch CONTENT_SCALE_STRETCH_FRACTIONAL = ViewportEnums::CONTENT_SCALE_STRETCH_FRACTIONAL;
	static constexpr ContentScaleStretch CONTENT_SCALE_STRETCH_INTEGER = ViewportEnums::CONTENT_SCALE_STRETCH_INTEGER;

	using LayoutDirection = ViewportEnums::LayoutDirection;
	static constexpr LayoutDirection LAYOUT_DIRECTION_INHERITED = ViewportEnums::LAYOUT_DIRECTION_INHERITED;
	static constexpr LayoutDirection LAYOUT_DIRECTION_APPLICATION_LOCALE = ViewportEnums::LAYOUT_DIRECTION_APPLICATION_LOCALE;
	static constexpr LayoutDirection LAYOUT_DIRECTION_LTR = ViewportEnums::LAYOUT_DIRECTION_LTR;
	static constexpr LayoutDirection LAYOUT_DIRECTION_RTL = ViewportEnums::LAYOUT_DIRECTION_RTL;
	static constexpr LayoutDirection LAYOUT_DIRECTION_SYSTEM_LOCALE = ViewportEnums::LAYOUT_DIRECTION_SYSTEM_LOCALE;
	static constexpr LayoutDirection LAYOUT_DIRECTION_MAX = ViewportEnums::LAYOUT_DIRECTION_MAX;
#ifndef DISABLE_DEPRECATED
	static constexpr LayoutDirection LAYOUT_DIRECTION_LOCALE = ViewportEnums::LAYOUT_DIRECTION_LOCALE;
#endif

	using WindowInitialPosition = ViewportEnums::WindowInitialPosition;
	static constexpr WindowInitialPosition WINDOW_INITIAL_POSITION_ABSOLUTE = ViewportEnums::WINDOW_INITIAL_POSITION_ABSOLUTE;
	static constexpr WindowInitialPosition WINDOW_INITIAL_POSITION_CENTER_PRIMARY_SCREEN = ViewportEnums::WINDOW_INITIAL_POSITION_CENTER_PRIMARY_SCREEN;
	static constexpr WindowInitialPosition WINDOW_INITIAL_POSITION_CENTER_MAIN_WINDOW_SCREEN = ViewportEnums::WINDOW_INITIAL_POSITION_CENTER_MAIN_WINDOW_SCREEN;
	static constexpr WindowInitialPosition WINDOW_INITIAL_POSITION_CENTER_OTHER_SCREEN = ViewportEnums::WINDOW_INITIAL_POSITION_CENTER_OTHER_SCREEN;
	static constexpr WindowInitialPosition WINDOW_INITIAL_POSITION_CENTER_SCREEN_WITH_MOUSE_FOCUS = ViewportEnums::WINDOW_INITIAL_POSITION_CENTER_SCREEN_WITH_MOUSE_FOCUS;
	static constexpr WindowInitialPosition WINDOW_INITIAL_POSITION_CENTER_SCREEN_WITH_KEYBOARD_FOCUS = ViewportEnums::WINDOW_INITIAL_POSITION_CENTER_SCREEN_WITH_KEYBOARD_FOCUS;

	// Popup & PopupMenu
	using HideReason = PopupTracker::HideReason;
	static constexpr HideReason HIDE_REASON_NONE = PopupTracker::HIDE_REASON_NONE;
	static constexpr HideReason HIDE_REASON_CANCELED = PopupTracker::HIDE_REASON_CANCELED;
	static constexpr HideReason HIDE_REASON_UNFOCUSED = PopupTracker::HIDE_REASON_UNFOCUSED;
	static constexpr int ITEM_PROPERTY_SIZE = 10;

	// FileDialog enums
	static constexpr int MAX_RECENTS = 20;
	using FileSortOption = ViewportEnums::FileSortOption;
	using Access = ViewportEnums::Access;
	static constexpr Access ACCESS_RESOURCES = ViewportEnums::ACCESS_RESOURCES;
	static constexpr Access ACCESS_USERDATA = ViewportEnums::ACCESS_USERDATA;
	static constexpr Access ACCESS_FILESYSTEM = ViewportEnums::ACCESS_FILESYSTEM;

	using FileMode = ViewportEnums::FileMode;
	static constexpr FileMode FILE_MODE_OPEN_FILE = ViewportEnums::FILE_MODE_OPEN_FILE;
	static constexpr FileMode FILE_MODE_OPEN_FILES = ViewportEnums::FILE_MODE_OPEN_FILES;
	static constexpr FileMode FILE_MODE_OPEN_DIR = ViewportEnums::FILE_MODE_OPEN_DIR;
	static constexpr FileMode FILE_MODE_OPEN_ANY = ViewportEnums::FILE_MODE_OPEN_ANY;
	static constexpr FileMode FILE_MODE_SAVE_FILE = ViewportEnums::FILE_MODE_SAVE_FILE;

	using DisplayMode = ViewportEnums::DisplayMode;
	static constexpr DisplayMode DISPLAY_THUMBNAILS = ViewportEnums::DISPLAY_THUMBNAILS;
	static constexpr DisplayMode DISPLAY_LIST = ViewportEnums::DISPLAY_LIST;
	static constexpr DisplayMode DISPLAY_MAX = ViewportEnums::DISPLAY_MAX;

	using ItemMenu = ViewportEnums::ItemMenu;
	static constexpr ItemMenu ITEM_MENU_COPY_PATH = ViewportEnums::ITEM_MENU_COPY_PATH;
	static constexpr ItemMenu ITEM_MENU_DELETE = ViewportEnums::ITEM_MENU_DELETE;
	static constexpr ItemMenu ITEM_MENU_REFRESH = ViewportEnums::ITEM_MENU_REFRESH;
	static constexpr ItemMenu ITEM_MENU_NEW_FOLDER = ViewportEnums::ITEM_MENU_NEW_FOLDER;
	static constexpr ItemMenu ITEM_MENU_SHOW_IN_EXPLORER = ViewportEnums::ITEM_MENU_SHOW_IN_EXPLORER;
	static constexpr ItemMenu ITEM_MENU_SHOW_BUNDLE_CONTENT = ViewportEnums::ITEM_MENU_SHOW_BUNDLE_CONTENT;
	static constexpr ItemMenu ITEM_MENU_GO_UP = ViewportEnums::ITEM_MENU_GO_UP;
	static constexpr ItemMenu ITEM_MENU_TOGGLE_HIDDEN = ViewportEnums::ITEM_MENU_TOGGLE_HIDDEN;
	static constexpr ItemMenu ITEM_MENU_FIND = ViewportEnums::ITEM_MENU_FIND;
	static constexpr ItemMenu ITEM_MENU_FOCUS_PATH = ViewportEnums::ITEM_MENU_FOCUS_PATH;

	using Customization = ViewportEnums::Customization;
	static constexpr Customization CUSTOMIZATION_HIDDEN_FILES = ViewportEnums::CUSTOMIZATION_HIDDEN_FILES;
	static constexpr Customization CUSTOMIZATION_CREATE_FOLDER = ViewportEnums::CUSTOMIZATION_CREATE_FOLDER;
	static constexpr Customization CUSTOMIZATION_FILE_FILTER = ViewportEnums::CUSTOMIZATION_FILE_FILTER;
	static constexpr Customization CUSTOMIZATION_FILE_SORT = ViewportEnums::CUSTOMIZATION_FILE_SORT;
	static constexpr Customization CUSTOMIZATION_FAVORITES = ViewportEnums::CUSTOMIZATION_FAVORITES;
	static constexpr Customization CUSTOMIZATION_RECENT = ViewportEnums::CUSTOMIZATION_RECENT;
	static constexpr Customization CUSTOMIZATION_LAYOUT = ViewportEnums::CUSTOMIZATION_LAYOUT;
	static constexpr Customization CUSTOMIZATION_OVERWRITE_WARNING = ViewportEnums::CUSTOMIZATION_OVERWRITE_WARNING;
	static constexpr Customization CUSTOMIZATION_DELETE = ViewportEnums::CUSTOMIZATION_DELETE;
	static constexpr Customization CUSTOMIZATION_MAX = ViewportEnums::CUSTOMIZATION_MAX;

	typedef void (*RegisterFunc)(Viewport*);
	inline static RegisterFunc register_func = nullptr;
	inline static RegisterFunc unregister_func = nullptr;

	using SubWindow = ViewportState::SubWindow;
	using Item = PopupMenuItem;
	using Option = Pair<String, Pair<Vector<String>, int>>;

	enum
	{
		NOTIFICATION_VISIBILITY_CHANGED = 30,
		NOTIFICATION_POST_POPUP = 31,
		NOTIFICATION_THEME_CHANGED = 32
	};

private:
	friend class Texture2D;
	friend class Control;
	friend class CanvasLayer;
	friend class AudioListener2D;
	friend class Camera2D;
	friend class OptionButton;
	friend class MenuButton;
#ifndef _3D_DISABLED
	friend class AudioListener3D;
	friend class Camera3D;
#endif

	ViewportKind vp_kind = VIEWPORT_WINDOW;
	ViewportState vp;
	mutable SubViewportState* sub_vp_state = nullptr;
	mutable WindowState* win_state = nullptr;
	mutable PopupState* popup_state = nullptr;
	mutable PopupMenuState* popup_menu_state = nullptr;
	mutable DialogState* dialog_state = nullptr;
	mutable FileDialogState* file_dialog_state = nullptr;

	SubViewportState* _ensure_sub_vp_state() const;
	WindowState* _ensure_window_state() const;
	PopupState* _ensure_popup_state() const;
	PopupMenuState* _ensure_popup_menu_state() const;
	DialogState* _ensure_dialog_state() const;
	FileDialogState* _ensure_file_dialog_state() const;

	void _init_window_kind();

	static Window* focused_window;
	static int root_layout_direction;
	static HashMap<NativeMenu::SystemMenus, PopupMenu*> system_menus;
	inline static bool default_show_hidden_files = false;
	static inline DisplayMode default_display_mode = DISPLAY_THUMBNAILS;
	inline static LocalVector<String> global_favorites;
	inline static LocalVector<String> global_recents;

	// Viewport internal helpers
	void _update_audio_listener_2d();
	static void _propagate_drag_notification(Node* p_node, int p_what);
	void _update_global_transform();
	void _update_viewport_path();
	bool _can_hide_focus_state();
	void _on_settings_changed();
	void _refresh_texture_filter_cache() const;
	void _refresh_texture_repeat_cache() const;

	void _gui_call_input(Control* p_control, const InputEvent& p_input);
	void _gui_call_notification(Control* p_control, int p_what);
	void _gui_sort_roots();
	Control* _gui_find_control_at_pos(
		CanvasItem* p_node, const Point2& p_global, const Transform2D& p_xform);
	void _gui_input_event(InputEvent p_event);
	void _perform_drop(Control* p_control = nullptr);
	void _gui_cleanup_internal_state(InputEvent p_event);
	void _push_shortcut_input_internal(const InputEvent& p_event);
	void _push_unhandled_input_internal(const InputEvent& p_event);
	InputEvent _make_input_local(const InputEvent& ev);
	List<Control*>::Element* _gui_add_root_control(Control* p_control);
	void _gui_remove_root_control(List<Control*>::Element* RI);
	String _gui_get_tooltip(
		Control* p_control, const Vector2& p_pos, Control** r_tooltip_owner = nullptr);
	void _gui_cancel_tooltip();
	void _gui_show_tooltip();
	void _gui_show_tooltip_at(const Point2i& p_pos);
	void _gui_remove_control(Control* p_control);
	void _gui_hide_control(Control* p_control);
	void _gui_update_mouse_over();
	void _gui_force_drag_start();
	void _gui_force_drag_cancel();
	void _gui_set_drag_preview(Control* p_base, Control* p_control);
	Control* _gui_get_drag_preview();
	void _gui_remove_focus_for_window(Node* p_window);
	void _gui_unfocus_control(Control* p_control);
	bool _gui_control_has_focus(const Control* p_control, bool p_ignore_hidden_focus = false);
	void _gui_control_grab_focus(Control* p_control, bool p_hide_focus = false);
	void _gui_grab_click_focus(Control* p_control);
	void _post_gui_grab_click_focus();
	void _gui_accept_event();
	bool _gui_drop(Control* p_at_control, Point2 p_at_pos, bool p_just_check);

	void _canvas_layer_add(CanvasLayer* p_canvas_layer);
	void _canvas_layer_remove(CanvasLayer* p_canvas_layer);
	void _drop_mouse_over(Control* p_until_control = nullptr);
	void _drop_mouse_focus();
	void _drop_physics_mouseover(bool p_paused_only = false);
	void _update_canvas_items(Node* p_node);

	void _sub_window_update_order();
	void _sub_window_register(Window* p_window);
	void _sub_window_update(Window* p_window);
	void _sub_window_grab_focus(Window* p_window);
	void _sub_window_remove(Window* p_window);
	int _sub_window_find(Window* p_window) const;
	bool _sub_windows_forward_input(const InputEvent& p_event);
	SubWindowResize _sub_window_get_resize_margin(Window* p_subwindow, const Point2& p_point);

	void _update_mouse_over(const InputEvent& p_mm);
	void _update_mouse_over(Vector2 p_pos);
	void _mouse_leave_viewport();
	bool _can_consume_input_events() const;

	void _process_dirty_canvas_parent_orders();
	void _propagate_world_2d_changed(Node* p_node);
	void _window_start_drag(Window* p_window);
	void _window_start_resize(SubWindowResize p_edge, Window* p_window);

	void _audio_listener_2d_set(AudioListener2D* p_audio_listener);
	void _audio_listener_2d_remove(AudioListener2D* p_audio_listener);
	void _camera_2d_set(Camera2D* p_camera_2d);
#ifndef PHYSICS_2D_DISABLED
	void _cleanup_mouseover_colliders(
		bool p_clean_all_frames, bool p_paused_only, uint64_t p_frame_reference = 0);
#endif

#ifndef _3D_DISABLED
	void _update_audio_listener_3d();
	void _listener_transform_3d_changed_notify();
	void _audio_listener_3d_set(AudioListener3D* p_listener);
	bool _audio_listener_3d_add(AudioListener3D* p_listener);
	void _audio_listener_3d_remove(AudioListener3D* p_listener);
	void _audio_listener_3d_make_next_current(AudioListener3D* p_exclude);
#ifndef PHYSICS_3D_DISABLED
	void _collision_object_3d_input_event(Node3D* p_object, Camera3D* p_camera,
		const InputEvent& p_input_event, const Vector3& p_pos, const Vector3& p_normal,
		int p_shape);
#endif
	void _camera_3d_transform_changed_notify();
	void _camera_3d_set(Camera3D* p_camera);
	bool _camera_3d_add(Camera3D* p_camera);
	void _camera_3d_remove(Camera3D* p_camera);
	void _camera_3d_make_next_current(Camera3D* p_exclude);
	void _own_world_3d_changed();
	void _propagate_enter_world_3d(Node* p_node);
	void _propagate_exit_world_3d(Node* p_node);
#endif

	// SubViewport internal helpers
	void _internal_set_size(const Size2i& p_size, const int p_view_count = 1, bool p_force = false);

	// Window internal helpers
	void _update_viewport_for_hdr_output();
	void _update_child_controls();
	void _update_embedded_window();
	void _make_window();
	void _clear_window();
	void _update_from_window();
	void _accessibility_notify_enter(Node* p_node);
	void _accessibility_notify_exit(Node* p_node);
	void _accessibility_activate();
	void _accessibility_deactivate();
	bool _try_parent_dialog(Node* p_from_node);
	Size2i _clamp_limit_size(const Size2i& p_limit_size);
	Size2i _clamp_window_size(const Size2i& p_size);
	void _validate_limit_size();
	void _update_viewport_size();
	void _update_window_size();
	void _propagate_window_notification(Node* p_node, int p_notification);
	void _update_window_callbacks();
	void _clear_transient();
	void _make_transient();
	void _set_transient_exclusive_child(bool p_clear_invalid = false);
	void _theme_changed();
	void _notify_theme_override_changed();
	void _invalidate_theme_cache();
	void _settings_changed();
	void _window_input(const InputEvent& p_ev);
	void _window_input_text(const String& p_text, bool p_emit_signal = false);
	void _window_drop_files(const Vector<String>& p_files);
	void _rect_changed_callback(const Rect2i& p_callback);
	void _event_callback(DisplayServerEnums::WindowEvent p_event);
	void _update_displayed_title();

	// Popup & PopupMenu internal helpers
	void _update_shadow_offsets() const;
	void _popup_update_child_rects() const;
	void _close_pressed();
	String _get_accel_text(const PopupMenuItem& p_item) const;
	int _get_mouse_over(const Point2& p_over) const;
	void _mouse_over_update(const Point2& p_over);
	int _get_item_height(int p_idx) const;
	int _get_items_total_height() const;
	Size2 _get_item_icon_size(int p_idx) const;
	void _shape_item(int p_idx) const;
	void _activate_submenu(int p_over, bool p_by_keyboard = false);
	void _submenu_timeout();
	bool _is_mouse_moving_toward_submenu(const Vector2& p_relative, bool p_is_submenu_left,
		const Vector2& p_mouse_position, const Vector<Point2>& p_active_submenu_target_line) const;
	void _close_or_suspend();
	void _close_suspended_timeout();
	void _ref_shortcut(Ref<Shortcut> p_sc);
	void _unref_shortcut(Ref<Shortcut> p_sc);
	void _shortcut_changed();
	void _draw_items();
	void _update_search_bar_visibility();
	void _items_focus_entered();
	void _search_bar_text_changed(const String& p_new_text);
	void _search_bar_focus_entered();
	void _filter_items(const String& p_query);
	void _menu_changed();
	void _input_from_window_internal(const InputEvent& p_event);
	bool _set_item_accelerator(int p_index, const InputEvent& p_ie);
	void _set_item_checkable_type(int p_index, int p_checkable_type);
	int _get_item_checkable_type(int p_index) const;
	void _native_popup(const Rect2i& p_rect);
	String _atr(int p_idx, const String& p_text) const;
	void _submenu_hidden();

	// Dialog & FileDialog internal helpers
	void _text_submitted(const String& p_text);
	void _ok_pressed();
	void _dialog_cancel_pressed();
	void _dialog_update_child_rects();
	void _file_dialog_cancel_pressed();
	void update_dir();
	void update_file_name();
	void update_file_list();
	void update_filename_filter();
	void update_filters();
	void _empty_clicked(const Vector2& p_pos, MouseButton p_button);
	void _item_clicked(int p_item, const Vector2& p_pos, MouseButton p_button);
	void _popup_menu(const Vector2& p_pos, int p_for_item);
	void _focus_file_text();
	int _get_selected_file_idx();
	String _get_item_path(int p_idx) const;
	void _file_list_multi_selected(int p_item, bool p_selected);
	void _file_list_selected(int p_item);
	void _file_list_item_activated(int p_item);
	void _select_drive(int p_idx);
	void _dir_submitted(String p_dir);
	void _action_pressed();
	void _save_confirm_pressed();
	void _filter_selected(int);
	void _filename_filter_changed();
	void _filename_filter_selected();
	void _file_list_select_first();
	void _delete_confirm();
	void _make_dir_confirm();
	void _go_up();
	void _go_back();
	void _go_forward();
	void _push_history();
	void _change_dir(const String& p_new_dir);
	void _update_drives(bool p_select = true);
	void _favorite_selected(int p_item);
	void _favorite_pressed();
	void _favorite_move_up();
	void _favorite_move_down();
	void _update_favorite_list();
	void _update_fav_buttons();
	void _recent_selected(int p_item);
	void _save_to_recent();
	void _update_recent_list();
	bool _path_matches_access(const String& p_path) const;
	void _invalidate();
	void _setup_button(Button* p_button, const Ref<Texture2D>& p_icon);
	void _native_popup();
	void _native_dialog_cb(bool p_ok, const Vector<String>& p_files, int p_filter);
	bool _is_open_should_be_disabled();
	void _thumbnail_callback(const Ref<Texture2D>& p_texture, const String& p_path);
	void _update_option_controls();
	void _option_changed_checkbox_toggled(bool p_pressed, const String& p_name);
	void _option_changed_item_selected(int p_idx, const String& p_name);
	bool _can_use_native_popup() const;
	bool _should_use_native_popup() const;
	void _item_menu_id_pressed(int p_option);
	void _dir_contents_changed() {}
	bool _should_hide_file(const String& p_file) const { (void)p_file; return false; }
	Color _get_folder_color(const String& p_path) const;
	Vector2i _get_list_mode_icon_size() const;
	void _clear_changed_status();

protected:
	bool _set_size(const Size2i& p_size, const int p_view_count, const Size2& p_size_2d_override,
		bool p_allocated);
	void _check_xr_size();
	Size2i _get_size() const;
	Size2 _get_size_2d_override() const;
	int _get_view_count() const;
	bool _is_size_allocated() const;

	void _popup_base(const Rect2i& p_screen_rect = Rect2i());
	void _window_popup_base(const Rect2i& p_screen_rect = Rect2i());
	void _pre_popup(const Size2i& p_size);
	Rect2i _popup_adjust_rect() const;
	void _post_popup();
	void _update_theme_item_cache();
	void _input_from_window(const InputEvent& p_event);
	String _get_accessibility_name() const;
	bool _property_can_revert(const String& p_name) const;

	void _notification(int p_what);
	void _window_notification(int p_what);
	VOLTAIRE_NOTIFICATION(Viewport, Node)

	virtual void add_child_notify(Node* p_child) override;
	virtual void remove_child_notify(Node* p_child) override;

#if !defined(PHYSICS_2D_DISABLED) || !defined(PHYSICS_3D_DISABLED)
	void _process_picking();
#endif

#ifndef DISABLE_DEPRECATED
	void _add_shortcut_bind_compat_36493(
		const Ref<Shortcut>& p_shortcut, int p_id = -1, bool p_global = false);
	void _add_icon_shortcut_bind_compat_36493(const Ref<Texture2D>& p_icon,
		const Ref<Shortcut>& p_shortcut, int p_id = -1, bool p_global = false);
	void _clear_bind_compat_79965();
	void _set_system_menu_root_bind_compat_87452(const String& p_special);
	String _get_system_menu_root_bind_compat_87452() const;
	void _add_filter_bind_compat_111439(const String& p_filter, const String& p_description = "");
	static void _bind_compatibility_methods();
#endif

public:
	ViewportKind get_viewport_kind() const { return vp_kind; }

	// ---- Base Viewport API ----
	void canvas_parent_mark_dirty(Node* p_node);
	void canvas_item_top_level_changed();
	uint64_t get_processed_events_count() const { return vp.event_count; }
	void cancel_tooltip();
	void show_tooltip(Control* p_control);
	void update_canvas_items();
	Rect2 get_visible_rect() const;
	RID get_viewport_rid() const;

	void set_world_2d(const Ref<World2D>& p_world_2d);
	Ref<World2D> get_world_2d() const;
	Ref<World2D> find_world_2d() const;

	void set_canvas_transform(const Transform2D& p_transform);
	Transform2D get_canvas_transform() const;
	void set_global_canvas_transform(const Transform2D& p_transform);
	Transform2D get_global_canvas_transform() const;
	Transform2D get_stretch_transform() const;
	Transform2D get_final_transform() const;

	void gui_set_root_order_dirty();
	void set_transparent_background(bool p_enable);
	bool has_transparent_background() const;
	void set_use_hdr_2d(bool p_enable);
	bool is_using_hdr_2d() const;
	Ref<ViewportTexture> get_texture() const;

	void set_positional_shadow_atlas_size(int p_size);
	int get_positional_shadow_atlas_size() const;
	void set_positional_shadow_atlas_16_bits(bool p_16_bits);
	bool get_positional_shadow_atlas_16_bits() const;
	void set_positional_shadow_atlas_quadrant_subdiv(
		int p_quadrant, PositionalShadowAtlasQuadrantSubdiv p_subdiv);
	PositionalShadowAtlasQuadrantSubdiv get_positional_shadow_atlas_quadrant_subdiv(
		int p_quadrant) const;

	void set_msaa_2d(MSAA p_msaa);
	MSAA get_msaa_2d() const;
	void set_msaa_3d(MSAA p_msaa);
	MSAA get_msaa_3d() const;
	void set_screen_space_aa(ScreenSpaceAA p_screen_space_aa);
	ScreenSpaceAA get_screen_space_aa() const;
	void set_use_taa(bool p_use_taa);
	bool is_using_taa() const;

	void set_use_oversampling(bool p_oversampling);
	bool is_using_oversampling() const;
	void set_oversampling_override(float p_oversampling);
	float get_oversampling_override() const;
	float get_oversampling() const { return vp.font_oversampling; }

	void set_scaling_3d_mode(Scaling3DMode p_scaling_3d_mode);
	Scaling3DMode get_scaling_3d_mode() const;
	void set_scaling_3d_scale(float p_scaling_3d_scale);
	float get_scaling_3d_scale() const;
	void set_fsr_sharpness(float p_fsr_sharpness);
	float get_fsr_sharpness() const;
	void set_texture_mipmap_bias(float p_texture_mipmap_bias);
	float get_texture_mipmap_bias() const;
	void set_anisotropic_filtering_level(AnisotropicFiltering p_anisotropic_filtering_level);
	AnisotropicFiltering get_anisotropic_filtering_level() const;
	void set_use_debanding(bool p_use_debanding);
	bool is_using_debanding() const;
	void set_mesh_lod_threshold(float p_pixels);
	float get_mesh_lod_threshold() const;
	void set_use_occlusion_culling(bool p_us_occlusion_culling);
	bool is_using_occlusion_culling() const;

	Vector2 get_camera_coords(const Vector2& p_viewport_coords) const;
	Vector2 get_camera_rect_size() const;

	void _push_text_input(const String& p_text, bool p_emit_text_changed_signal = false);
	void push_text_input(const String& p_text);
	void push_input(const InputEvent& p_event, bool p_local_coords = false);
#ifndef DISABLE_DEPRECATED
	void push_unhandled_input(const InputEvent& p_event, bool p_local_coords = false);
#endif
	void notify_mouse_entered();
	void notify_mouse_exited();

	void set_disable_input(bool p_disable);
	bool is_input_disabled() const;
	void set_disable_input_override(bool p_disable);

	Vector2 get_mouse_position() const;
	void warp_mouse(const Vector2& p_position);
	Point2 wrap_mouse_in_rect(const Vector2& p_relative, const Rect2& p_rect);
	void update_mouse_cursor_state();

#if !defined(PHYSICS_2D_DISABLED) || !defined(PHYSICS_3D_DISABLED)
	void set_physics_object_picking(bool p_enable);
	bool get_physics_object_picking();
	void set_physics_object_picking_sort(bool p_enable);
	bool get_physics_object_picking_sort();
	void set_physics_object_picking_first_only(bool p_enable);
	bool get_physics_object_picking_first_only();
#endif

	String gui_get_drag_description() const;
	void gui_set_drag_description(const String& p_description);
	void gui_reset_canvas_sort_index();
	int gui_get_canvas_sort_index();
	void gui_release_focus();
	Control* gui_get_focus_owner() const;
	Control* gui_get_hovered_control() const;
	Window* get_focused_subwindow() const { return vp.gui_subwindow_focused; }

	PackedStringArray get_configuration_warnings() const override;

	void set_debug_draw(DebugDraw p_debug_draw);
	DebugDraw get_debug_draw() const;
	int get_render_info(RenderInfoType p_type, RenderInfo p_info);

	void set_snap_controls_to_pixels(bool p_enable);
	bool is_snap_controls_to_pixels_enabled() const;
	void set_snap_2d_transforms_to_pixel(bool p_enable);
	bool is_snap_2d_transforms_to_pixel_enabled() const;
	void set_snap_2d_vertices_to_pixel(bool p_enable);
	bool is_snap_2d_vertices_to_pixel_enabled() const;

	void set_input_as_handled();
	bool is_input_handled() const;
	void set_handle_input_locally(bool p_enable);
	bool is_handling_input_locally() const;
	void set_propagate_shortcuts_to_parent(bool p_enable);
	bool gui_shortcut_use_focus_owner() const;

	bool gui_is_dragging() const;
	bool gui_is_drag_successful() const;
	void gui_cancel_drag();
	void gui_perform_drop_at(const Point2& p_pos, Control* p_control = nullptr);
	Control* gui_find_control(const Point2& p_global);

	void set_sdf_oversize(SDFOversize p_sdf_oversize);
	SDFOversize get_sdf_oversize() const;
	void set_sdf_scale(SDFScale p_sdf_scale);
	SDFScale get_sdf_scale() const;

	void set_default_canvas_item_texture_filter(DefaultCanvasItemTextureFilter p_filter);
	DefaultCanvasItemTextureFilter get_default_canvas_item_texture_filter() const;
	void _update_texture_filter_changed(bool p_propagate);

	void set_default_canvas_item_texture_repeat(DefaultCanvasItemTextureRepeat p_repeat);
	DefaultCanvasItemTextureRepeat get_default_canvas_item_texture_repeat() const;
	void _update_texture_repeat_changed(bool p_propagate);

	void set_vrs_mode(VRSMode p_vrs_mode);
	VRSMode get_vrs_mode() const;
	void set_vrs_update_mode(VRSUpdateMode p_vrs_update_mode);
	VRSUpdateMode get_vrs_update_mode() const;
	void set_vrs_texture(Ref<Texture2D> p_texture);
	Ref<Texture2D> get_vrs_texture() const;

	DisplayServerEnums::WindowID get_window_id() const;

	void set_embedding_subwindows(bool p_embed);
	bool is_embedding_subwindows() const;
	void subwindow_set_popup_safe_rect(Window* p_window, const Rect2i& p_rect);
	Rect2i subwindow_get_popup_safe_rect(Window* p_window) const;

	void set_drag_threshold(int p_threshold);
	int get_drag_threshold() const;

	Viewport* get_parent_viewport() const;
	Window* get_base_window();

	void set_canvas_cull_mask(uint32_t p_layers);
	uint32_t get_canvas_cull_mask() const;
	void set_canvas_cull_mask_bit(uint32_t p_layer, bool p_enable);
	bool get_canvas_cull_mask_bit(uint32_t p_layer) const;

#ifdef TOOLS_ENABLED
	bool is_visible_subviewport() const;
#endif

	bool is_size_2d_override_stretch_enabled() const;
	Transform2D get_screen_transform() const;
	Transform2D get_screen_transform_internal(bool p_absolute_position = false) const;
	Transform2D get_popup_base_transform_native() const;
	Transform2D get_popup_base_transform() const;
	Viewport* get_section_root_viewport() const;
	bool is_attached_in_viewport() const;
	bool is_sub_viewport() const { return vp_kind == VIEWPORT_SUB_VIEWPORT; }

#if DEBUG_ENABLED
	void enable_camera_2d_override(bool p_enable);
	bool is_camera_2d_override_enabled() const;
	Camera2D* get_overridden_camera_2d() const;
	Camera2D* get_override_camera_2d() const;
#endif

	AudioListener2D* get_audio_listener_2d() const;
	void set_as_audio_listener_2d(bool p_enable);
	bool is_audio_listener_2d() const;
	Camera2D* get_camera_2d() const;
	void assign_next_enabled_camera_2d(const String& p_camera_group);

#ifndef _3D_DISABLED
	AudioListener3D* get_audio_listener_3d() const;
	void set_as_audio_listener_3d(bool p_enable);
	bool is_audio_listener_3d() const;
	Camera3D* get_camera_3d() const;
#if DEBUG_ENABLED
	void enable_camera_3d_override(bool p_enable);
	bool is_camera_3d_override_enabled() const;
	Camera3D* get_overridden_camera_3d() const;
	Camera3D* get_override_camera_3d() const;
#endif
	void set_disable_3d(bool p_disable);
	bool is_3d_disabled() const;
	void set_world_3d(const Ref<World3D>& p_world_3d);
	Ref<World3D> get_world_3d() const;
	Ref<World3D> find_world_3d() const;
	void set_use_own_world_3d(bool p_use_own_world_3d);
	bool is_using_own_world_3d() const;
#ifndef XR_DISABLED
	void set_use_xr(bool p_use_xr);
	bool is_using_xr() const;
#ifndef DISABLE_DEPRECATED
	bool _is_using_xr_115799();
#endif
#endif
#endif

	// ---- SubViewport API ----
	void set_size_force(const Size2i& p_size);
	void set_view_count(const int p_view_count);
	int get_view_count() const;
	void set_size_2d_override(const Size2i& p_size);
	Size2i get_size_2d_override() const;
	void set_size_2d_override_stretch(bool p_enable);
	void set_update_mode(UpdateMode p_mode);
	UpdateMode get_update_mode() const;
	void set_clear_mode(ClearMode p_mode);
	ClearMode get_clear_mode() const;

	// ---- Window API ----
	PackedStringArray get_accessibility_configuration_warnings() const;
	static void set_root_layout_direction(int p_root_dir);
	static Window* get_from_id(DisplayServerEnums::WindowID p_window_id);

	RID get_accessibility_element() const override;
	virtual RID get_focused_accessibility_element() const override;

	void set_title(const String& p_title);
	String get_title() const;
	String get_displayed_title() const;

	void set_initial_position(WindowInitialPosition p_initial_position);
	WindowInitialPosition get_initial_position() const;

	void set_force_native(bool p_force_native);
	bool get_force_native() const;

	void set_current_screen(int p_screen);
	int get_current_screen() const;

	void set_position(const Point2i& p_position);
	Point2i get_position() const;
	void move_to_center();

	void set_size(const Size2i& p_size);
	Size2i get_size() const;
	void reset_size();

	Point2i get_position_with_decorations() const;
	Size2i get_size_with_decorations() const;

	void set_max_size(const Size2i& p_max_size);
	Size2i get_max_size() const;
	void set_min_size(const Size2i& p_min_size);
	Size2i get_min_size() const;

	void set_mode(Mode p_mode);
	Mode get_mode() const;
	void set_fullscreen_shortcut_enabled(bool p_enabled);
	bool is_fullscreen_shortcut_enabled() const;

	void set_flag(Flags p_flag, bool p_enabled);
	bool get_flag(Flags p_flag) const;
	bool is_popup() const;

	void set_hdr_output_requested(bool p_enabled);
	bool is_hdr_output_requested() const;
	float get_output_max_linear_value() const;
	bool is_maximize_allowed() const;

	void request_attention();
	void set_taskbar_progress_value(float p_value);
	void set_taskbar_progress_state(DisplayServerEnums::ProgressState p_state);
#ifndef DISABLE_DEPRECATED
	void move_to_foreground();
#endif

	void set_visible(bool p_visible);
	void _window_set_visible(bool p_visible);
	bool is_visible() const;
	void show();
	void hide();
	void activate_standalone_viewport(const Size2i& p_size);
#ifndef VOLTAIRE_GAME_MODULE
	void activate_offscreen_preview(const Size2i& p_size, RID p_parent_viewport = RID());
#endif

	void set_transient(bool p_transient);
	bool is_transient() const;
	void set_transient_to_focused(bool p_transient_to_focused);
	bool is_transient_to_focused() const;
	void set_exclusive(bool p_exclusive);
	bool is_exclusive() const;
	void set_clamp_to_embedder(bool p_enable);
	bool is_clamped_to_embedder() const;
	void set_unparent_when_invisible(bool p_unparent);
	bool is_in_edited_scene_root() const;
	bool can_draw() const;
	void set_ime_active(bool p_active);
	void set_ime_position(const Point2i& p_pos);
	bool is_embedded() const;
	Viewport* get_embedder() const;

	void set_content_scale_size(const Size2i& p_size);
	Size2i get_content_scale_size() const;
	void set_content_scale_mode(ContentScaleMode p_mode);
	ContentScaleMode get_content_scale_mode() const;
	void set_content_scale_aspect(ContentScaleAspect p_aspect);
	ContentScaleAspect get_content_scale_aspect() const;
	void set_content_scale_stretch(ContentScaleStretch p_stretch);
	ContentScaleStretch get_content_scale_stretch() const;
	void set_keep_title_visible(bool p_title_visible);
	bool get_keep_title_visible() const;
	void set_content_scale_factor(real_t p_factor);
	real_t get_content_scale_factor() const;

	void set_nonclient_area(const Rect2i& p_rect);
	Rect2i get_nonclient_area() const;
	void set_mouse_passthrough_polygon(const Vector<Vector2>& p_region);
	Vector<Vector2> get_mouse_passthrough_polygon() const;

	void set_wrap_controls(bool p_enable);
	bool is_wrapping_controls() const;
	void child_controls_changed();

	Window* get_exclusive_child() const { return _ensure_window_state()->exclusive_child; }
	const HashSet<Window*>& get_transient_children() const { return _ensure_window_state()->transient_children; }
	Window* get_parent_visible_window() const;
	Window* get_non_popup_window() const;

	void popup(const Rect2i& p_screen_rect = Rect2i());
	void popup_on_parent(const Rect2i& p_parent_rect);
	void popup_centered(const Size2i& p_minsize = Size2i());
	void popup_centered_ratio(float p_ratio = 0.8);
	void popup_centered_clamped(const Size2i& p_size = Size2i(), float p_fallback_ratio = 0.75);

	void popup_exclusive(Node* p_from_node, const Rect2i& p_screen_rect = Rect2i());
	void popup_exclusive_on_parent(Node* p_from_node, const Rect2i& p_parent_rect);
	void popup_exclusive_centered(Node* p_from_node, const Size2i& p_minsize = Size2i());
	void popup_exclusive_centered_ratio(Node* p_from_node, float p_ratio = 0.8);
	void popup_exclusive_centered_clamped(
		Node* p_from_node, const Size2i& p_size = Size2i(), float p_fallback_ratio = 0.75);

	Rect2i fit_rect_in_parent(Rect2i p_rect, const Rect2i& p_parent_rect) const;
	Size2 get_contents_minimum_size() const;
	Size2 get_clamped_minimum_size() const;

	void grab_focus();
	bool has_focus() const;
	bool has_focus_or_active_popup() const;
	void start_drag();
	void start_resize(DisplayServerEnums::WindowResizeEdge p_edge);
	Rect2i get_usable_parent_rect() const;

	void set_accessibility_name(const String& p_name);
	String get_accessibility_name() const;
	void set_accessibility_description(const String& p_description);
	String get_accessibility_description() const;
	void accessibility_announcement(const String& p_announcement);
	virtual Transform2D get_accessibility_transform() const override;

	void set_layout_direction(LayoutDirection p_direction);
	LayoutDirection get_layout_direction() const;
	bool is_layout_rtl() const;

#ifndef DISABLE_DEPRECATED
	void set_use_font_oversampling(bool p_oversampling);
	bool is_using_font_oversampling() const;
	void set_auto_translate(bool p_enable);
	bool is_auto_translating() const;
#endif

	void set_theme_owner_node(Node* p_node);
	Node* get_theme_owner_node() const;
	bool has_theme_owner_node() const;
	void set_theme_context(ThemeContext* p_context, bool p_propagate = true);
	void set_theme(const Ref<Theme>& p_theme);
	Ref<Theme> get_theme() const;
	void set_theme_type_variation(const String& p_theme_type);
	String get_theme_type_variation() const;
	void begin_bulk_theme_override();
	void end_bulk_theme_override();

	void add_theme_icon_override(const String& p_name, const Ref<Texture2D>& p_icon);
	void add_theme_style_override(const String& p_name, const Ref<StyleBox>& p_style);
	void add_theme_font_override(const String& p_name, const Ref<Font>& p_font);
	void add_theme_font_size_override(const String& p_name, int p_font_size);
	void add_theme_color_override(const String& p_name, const Color& p_color);
	void add_theme_constant_override(const String& p_name, int p_constant);

	void remove_theme_icon_override(const String& p_name);
	void remove_theme_style_override(const String& p_name);
	void remove_theme_font_override(const String& p_name);
	void remove_theme_font_size_override(const String& p_name);
	void remove_theme_color_override(const String& p_name);
	void remove_theme_constant_override(const String& p_name);

	Ref<Texture2D> get_theme_icon(const String& p_name, const String& p_theme_type = String()) const;
	Ref<StyleBox> get_theme_stylebox(const String& p_name, const String& p_theme_type = String()) const;
	Ref<Font> get_theme_font(const String& p_name, const String& p_theme_type = String()) const;
	int get_theme_font_size(const String& p_name, const String& p_theme_type = String()) const;
	Color get_theme_color(const String& p_name, const String& p_theme_type = String()) const;
	int get_theme_constant(const String& p_name, const String& p_theme_type = String()) const;
#ifdef TOOLS_ENABLED
	Ref<Texture2D> get_editor_theme_icon(const String& p_name) const;
#endif

	bool has_theme_icon_override(const String& p_name) const;
	bool has_theme_stylebox_override(const String& p_name) const;
	bool has_theme_font_override(const String& p_name) const;
	bool has_theme_font_size_override(const String& p_name) const;
	bool has_theme_color_override(const String& p_name) const;
	bool has_theme_constant_override(const String& p_name) const;

	bool has_theme_icon(const String& p_name, const String& p_theme_type = String()) const;
	bool has_theme_stylebox(const String& p_name, const String& p_theme_type = String()) const;
	bool has_theme_font(const String& p_name, const String& p_theme_type = String()) const;
	bool has_theme_font_size(const String& p_name, const String& p_theme_type = String()) const;
	bool has_theme_color(const String& p_name, const String& p_theme_type = String()) const;
	bool has_theme_constant(const String& p_name, const String& p_theme_type = String()) const;

	float get_theme_default_base_scale() const;
	Ref<Font> get_theme_default_font() const;
	int get_theme_default_font_size() const;

	Rect2i get_parent_rect() const;
	static Window* get_focused_window() { return focused_window; }
	Size2 _get_contents_minimum_size() const;

	// ---- Popup & PopupMenu API ----
	HideReason get_hide_reason() const;
	void _parent_focused();

	void set_panel_enabled(bool p_enabled);
	bool is_panel_enabled() const { return _ensure_popup_state()->is_panel; }
	Panel* get_panel() const { return _ensure_popup_state()->panel; }
	void set_close_on_accept(bool p_enable) { _ensure_popup_state()->close_on_accept = p_enable; }
	bool is_closing_on_accept() const { return _ensure_popup_state()->close_on_accept; }

	RID bind_global_menu();
	void unbind_global_menu();
	bool is_system_menu() const;
	void set_system_menu(NativeMenu::SystemMenus p_system_menu_id);
	NativeMenu::SystemMenus get_system_menu() const;

	void add_item(const String& p_label, int p_id = -1, Key p_accel = Key::NONE);
	void add_icon_item(const Ref<Texture2D>& p_icon, const String& p_label, int p_id = -1, Key p_accel = Key::NONE);
	void add_check_item(const String& p_label, int p_id = -1, Key p_accel = Key::NONE);
	void add_icon_check_item(const Ref<Texture2D>& p_icon, const String& p_label, int p_id = -1, Key p_accel = Key::NONE);
	void add_radio_check_item(const String& p_label, int p_id = -1, Key p_accel = Key::NONE);
	void add_icon_radio_check_item(const Ref<Texture2D>& p_icon, const String& p_label, int p_id = -1, Key p_accel = Key::NONE);
	void add_multistate_item(const String& p_label, int p_max_states, int p_default_state = 0, int p_id = -1, Key p_accel = Key::NONE);

	void add_shortcut(const Ref<Shortcut>& p_shortcut, int p_id = -1, bool p_global = false, bool p_allow_echo = false);
	void add_icon_shortcut(const Ref<Texture2D>& p_icon, const Ref<Shortcut>& p_shortcut, int p_id = -1, bool p_global = false, bool p_allow_echo = false);
	void add_check_shortcut(const Ref<Shortcut>& p_shortcut, int p_id = -1, bool p_global = false);
	void add_icon_check_shortcut(const Ref<Texture2D>& p_icon, const Ref<Shortcut>& p_shortcut, int p_id = -1, bool p_global = false);
	void add_radio_check_shortcut(const Ref<Shortcut>& p_shortcut, int p_id = -1, bool p_global = false);
	void add_icon_radio_check_shortcut(const Ref<Texture2D>& p_icon, const Ref<Shortcut>& p_shortcut, int p_id = -1, bool p_global = false);

	void add_submenu_item(const String& p_label, const String& p_submenu, int p_id = -1);
	void add_submenu_node_item(const String& p_label, PopupMenu* p_submenu, int p_id = -1);

	void set_item_text(int p_idx, const String& p_text);
	void set_item_text_direction(int p_idx, Control::TextDirection p_text_direction);
	void set_item_language(int p_idx, const String& p_language);
	void set_item_auto_translate_mode(int p_idx, AutoTranslateMode p_mode);
	void set_item_icon(int p_idx, const Ref<Texture2D>& p_icon);
	void set_item_icon_max_width(int p_idx, int p_width);
	void set_item_icon_modulate(int p_idx, const Color& p_modulate);
	void set_item_checked(int p_idx, bool p_checked);
	void set_item_indeterminate(int p_idx, bool p_indeterminate);
	void set_item_id(int p_idx, int p_id);
	void set_item_accelerator(int p_idx, Key p_accel);
	void set_item_disabled(int p_idx, bool p_disabled);
	void set_item_submenu(int p_idx, const String& p_submenu);
	void set_item_submenu_node(int p_idx, PopupMenu* p_submenu);
	void set_item_as_separator(int p_idx, bool p_separator);
	void set_item_as_checkable(int p_idx, bool p_checkable);
	void set_item_as_radio_checkable(int p_idx, bool p_radio_checkable);
	void set_item_tooltip(int p_idx, const String& p_tooltip);
	void set_item_shortcut(int p_idx, const Ref<Shortcut>& p_shortcut, bool p_global = false);
	void set_item_indent(int p_idx, int p_indent);
	void set_item_max_states(int p_idx, int p_max_states);
	void set_item_multistate(int p_idx, int p_state);
	void toggle_item_multistate(int p_idx);
	void set_item_shortcut_disabled(int p_idx, bool p_disabled);
	void set_item_index(int p_idx, int p_target_idx);
	void toggle_item_checked(int p_idx);

	String get_item_text(int p_idx) const;
	String get_item_xl_text(int p_idx) const;
	Control::TextDirection get_item_text_direction(int p_idx) const;
	String get_item_language(int p_idx) const;
	AutoTranslateMode get_item_auto_translate_mode(int p_idx) const;
	int get_item_idx_from_text(const String& text) const;
	Ref<Texture2D> get_item_icon(int p_idx) const;
	int get_item_icon_max_width(int p_idx) const;
	Color get_item_icon_modulate(int p_idx) const;
	bool is_item_checked(int p_idx) const;
	bool is_item_indeterminate(int p_idx) const;
	int get_item_id(int p_idx) const;
	int get_item_index(int p_id) const;
	Key get_item_accelerator(int p_idx) const;
	bool is_item_disabled(int p_idx) const;
	String get_item_submenu(int p_idx) const;
	PopupMenu* get_item_submenu_node(int p_idx) const;
	bool is_item_separator(int p_idx) const;
	bool is_item_checkable(int p_idx) const;
	bool is_item_radio_checkable(int p_idx) const;
	bool is_item_shortcut_disabled(int p_idx) const;
	bool is_item_shortcut_global(int p_idx) const;
	String get_item_tooltip(int p_idx) const;
	Ref<Shortcut> get_item_shortcut(int p_idx) const;
	int get_item_indent(int p_idx) const;
	int get_item_max_states(int p_idx) const;
	int get_item_state(int p_idx) const;

	void set_focused_item(int p_idx);
	int get_focused_item() const;
	void set_item_count(int p_count);
	int get_item_count() const;
	void set_prefer_native_menu(bool p_enabled);
	bool is_prefer_native_menu() const;

	void set_search_bar_enabled(bool p_enabled);
	bool is_search_bar_enabled() const;
	void set_search_bar_min_item_count(int p_count);
	int get_search_bar_min_item_count() const;
	void set_search_bar_fuzzy_search_enabled(bool p_enabled);
	bool is_search_bar_fuzzy_search_enabled() const;
	void set_search_bar_fuzzy_search_max_misses(int p_max_misses);
	int get_search_bar_fuzzy_search_max_misses() const;

	bool is_native_menu() const;
	void scroll_to_item(int p_idx);
	bool activate_item_by_event(const InputEvent& p_event, bool p_for_global_only = false);
	void activate_item(int p_idx);
	void _about_to_popup();
	void _about_to_close();
	void remove_item(int p_idx);
	void add_separator(const String& p_text = String(), int p_id = -1);
	void clear(bool p_free_submenus = true);
	void add_autohide_area(const Rect2& p_area);
	void clear_autohide_areas();

	void set_hide_on_item_selection(bool p_enabled);
	bool is_hide_on_item_selection() const;
	void set_hide_on_checkable_item_selection(bool p_enabled);
	bool is_hide_on_checkable_item_selection() const;
	void set_hide_on_multistate_item_selection(bool p_enabled);
	bool is_hide_on_multistate_item_selection() const;
	void set_submenu_popup_delay(float p_time);
	float get_submenu_popup_delay() const;
	void set_allow_search(bool p_allow);
	bool get_allow_search() const;
	void set_shrink_height(bool p_shrink);
	bool get_shrink_height() const;
	void set_shrink_width(bool p_shrink);
	bool get_shrink_width() const;

	// ---- Dialog & FileDialog API ----
	Label* get_label();
	Button* get_ok_button();
	Button* get_cancel_button();
	void set_cancel_button_enabled(bool p_enabled);
	bool is_cancel_button_enabled() const;
	void set_cancel_button_text(String p_cancel_button_text);
	String get_cancel_button_text() const;
	static void set_swap_cancel_ok(bool p_swap);
	void set_hide_on_ok(bool p_hide);
	bool get_hide_on_ok() const;
	void set_close_on_escape(bool p_enable);
	bool get_close_on_escape() const;
	void set_text(String p_text);
	String get_text() const;
	void set_autowrap(bool p_autowrap);
	bool has_autowrap() const;
	void set_ok_button_text(String p_ok_button_text);
	String get_ok_button_text() const;

	void popup_file_dialog();
	void clear_filters();
	void add_filter(
		const String& p_filter, const String& p_description = "", const String& p_mime = "");
	void set_filters(const Vector<String>& p_filters);
	Vector<String> get_filters() const;
	void set_filename_filter(const String& p_filename_filter);
	String get_filename_filter() const;
	Vector<String> get_selected_files() const;

	String get_current_dir() const;
	String get_current_file() const;
	String get_current_path() const;
	void set_current_dir(const String& p_dir);
	void set_current_file(const String& p_file);
	void set_current_path(const String& p_path);

	String get_option_name(int p_option) const;
	Vector<String> get_option_values(int p_option) const;
	int get_option_default(int p_option) const;
	void set_option_name(int p_option, const String& p_name);
	void set_option_values(int p_option, const Vector<String>& p_values);
	void set_option_default(int p_option, int p_index);
	void add_option(const String& p_name, const Vector<String>& p_values, int p_index);
	void set_option_count(int p_count);
	int get_option_count() const;

	void set_root_subfolder(const String& p_root);
	String get_root_subfolder() const;
	void set_mode_overrides_title(bool p_override);
	bool is_mode_overriding_title() const;
	void set_use_native_dialog(bool p_native);
	bool get_use_native_dialog() const;
	void set_file_mode(FileMode p_mode);
	FileMode get_file_mode() const;
	DisplayMode get_display_mode() const;

	static void set_favorite_list(const PackedStringArray& p_favorites);
	static PackedStringArray get_favorite_list();
	static void set_recent_list(const PackedStringArray& p_recents);
	static PackedStringArray get_recent_list();
	bool is_customization_flag_enabled(Customization p_flag) const;

	Control* get_vbox();
	LineEdit* get_line_edit();
	ItemList* get_file_item_list();

	void set_access(Access p_access);
	Access get_access() const;
	bool is_showing_hidden_files() const;
	void set_show_filename_filter(bool p_show);
	bool get_show_filename_filter() const;
	static void set_default_show_hidden_files(bool p_show);
	static void set_default_display_mode(DisplayMode p_mode);
	void invalidate();
	void deselect_all();

	Viewport(ViewportKind p_kind = VIEWPORT_WINDOW);
	Viewport(ViewportKind p_kind, bool p_flag);
	~Viewport();
};

inline Viewport* node_as_viewport(Node* p_node) { return (p_node && (p_node->node_type_flags & Node::NODE_FLAG_VIEWPORT)) ? static_cast<Viewport*>(p_node) : nullptr; }
inline const Viewport* node_as_viewport(const Node* p_node) { return (p_node && (p_node->node_type_flags & Node::NODE_FLAG_VIEWPORT)) ? static_cast<const Viewport*>(p_node) : nullptr; }


#include "core/io/ip.hh"

#ifndef PHYSICS_2D_DISABLED

#endif // PHYSICS_2D_DISABLED

class VisibleOnScreenNotifier2D;
class Viewport;
struct SpatialIndexer2D;

class World2D : public Resource
{
	RID canvas;
#ifndef NAVIGATION_2D_DISABLED
	mutable RID navigation_map;
#endif // NAVIGATION_2D_DISABLED
#ifndef PHYSICS_2D_DISABLED
	mutable RID space;
#endif // PHYSICS_2D_DISABLED

	HashSet<Viewport*> viewports;

protected:
	friend class Viewport;

public:
	RID get_canvas() const;
#ifndef NAVIGATION_2D_DISABLED
	RID get_navigation_map() const;
#endif // NAVIGATION_2D_DISABLED

#ifndef PHYSICS_2D_DISABLED
	RID get_space() const;
	PhysicsDirectSpaceState2D* get_direct_space_state();
#endif // PHYSICS_2D_DISABLED

	void register_viewport(Viewport* p_viewport);
	void remove_viewport(Viewport* p_viewport);

	_FORCE_INLINE_ const HashSet<Viewport*>& get_viewports() { return viewports; }

	World2D();
	~World2D();
};


inline Window* node_as_window(Node* p_node) { return (p_node && (p_node->node_type_flags & Node::NODE_FLAG_WINDOW)) ? static_cast<Window*>(p_node) : nullptr; }
inline const Window* node_as_window(const Node* p_node) { return (p_node && (p_node->node_type_flags & Node::NODE_FLAG_WINDOW)) ? static_cast<const Window*>(p_node) : nullptr; }

#include "core/os/os.hh"

class Button;
class ButtonGroup;

class Button : public Control
{
public:
	enum ActionMode
	{
		ACTION_MODE_BUTTON_PRESS,
		ACTION_MODE_BUTTON_RELEASE,
	};

	enum DrawMode
	{
		DRAW_NORMAL,
		DRAW_PRESSED,
		DRAW_HOVER,
		DRAW_DISABLED,
		DRAW_HOVER_PRESSED,
	};

	enum Style
	{
		STYLE_STANDARD,
		STYLE_CHECK_BOX,
		STYLE_CHECK_BUTTON,
		STYLE_LINK,
		STYLE_TEXTURE,
		STYLE_COLOR_SWATCH,
	};

	enum UnderlineMode
	{
		UNDERLINE_MODE_ALWAYS,
		UNDERLINE_MODE_ON_HOVER,
		UNDERLINE_MODE_NEVER,
	};

	enum StretchMode
	{
		STRETCH_SCALE,
		STRETCH_TILE,
		STRETCH_KEEP,
		STRETCH_KEEP_CENTERED,
		STRETCH_KEEP_ASPECT,
		STRETCH_KEEP_ASPECT_CENTERED,
		STRETCH_KEEP_ASPECT_COVERED,
	};

	uint32_t button_mask = 0;
	int click_margin = 0;
	int touch_index = -1;
	ActionMode action_mode = ACTION_MODE_BUTTON_RELEASE;

	bool toggle_mode = false;
	bool shortcut_in_tooltip = true;
	bool was_mouse_pressed = false;
	bool keep_pressed_outside = false;
	bool shortcut_feedback = true;
	bool in_shortcut_feedback = false;

	bool button_pressed = false;
	bool hovering = false;
	bool press_attempt = false;
	bool pressing_inside = false;
	bool pressed_down_with_focus = false;
	bool disabled = false;

	Ref<Shortcut> shortcut;
	Ref<ButtonGroup> button_group;
	Ref<Texture2D> tex_normal;
	Ref<Texture2D> tex_pressed;
	Ref<Texture2D> tex_hover;
	Ref<Texture2D> tex_disabled;
	Ref<Texture2D> tex_focused;
	Ref<BitMap> tex_click_mask;
	StretchMode tex_stretch_mode = STRETCH_KEEP;
	Rect2 tex_texture_region;
	Rect2 tex_position_rect;
	bool tex_ignore_texture_size = false;
	bool tex_tile = false;
	bool tex_hflip = false;
	bool tex_vflip = false;

private:
	Style style = STYLE_STANDARD;
	bool flat = false;
	String text;
	String xl_text;
	Ref<TextParagraph> text_buf;
	Ref<TextLine> link_text_buf;

	UnderlineMode underline_mode = UNDERLINE_MODE_ALWAYS;
	String uri;
	Color swatch_color;

	String language;
	TextDirection text_direction = TEXT_DIRECTION_AUTO;
	TextServer::AutowrapMode autowrap_mode = TextServer::AUTOWRAP_OFF;
	uint32_t autowrap_flags_trim = TextServer::BREAK_TRIM_END_EDGE_SPACES;
	TextServer::OverrunBehavior overrun_behavior = TextServer::OVERRUN_NO_TRIMMING;

	Ref<Texture2D> icon;
	bool expand_icon = false;
	bool clip_text = false;
	HorizontalAlignment alignment = HORIZONTAL_ALIGNMENT_CENTER;
	HorizontalAlignment horizontal_icon_alignment = HORIZONTAL_ALIGNMENT_LEFT;
	VerticalAlignment vertical_icon_alignment = VERTICAL_ALIGNMENT_CENTER;
	float _internal_margin[4] = {};

		Ref<StyleBox> tc_normal;
		Ref<StyleBox> tc_normal_mirrored;
		Ref<StyleBox> tc_pressed;
		Ref<StyleBox> tc_pressed_mirrored;
		Ref<StyleBox> tc_hover;
		Ref<StyleBox> tc_hover_mirrored;
		Ref<StyleBox> tc_hover_pressed;
		Ref<StyleBox> tc_hover_pressed_mirrored;
		Ref<StyleBox> tc_disabled;
		Ref<StyleBox> tc_disabled_mirrored;
		Ref<StyleBox> tc_focus;

		Size2 tc_max_style_size;
		float tc_style_margin_left = 0;
		float tc_style_margin_right = 0;
		float tc_style_margin_top = 0;
		float tc_style_margin_bottom = 0;

		bool tc_align_to_largest_stylebox = false;

		Color tc_font_color;
		Color tc_font_focus_color;
		Color tc_font_pressed_color;
		Color tc_font_hover_color;
		Color tc_font_hover_pressed_color;
		Color tc_font_disabled_color;

		Ref<Font> tc_font;
		int tc_font_size = 0;
		int tc_outline_size = 0;
		Color tc_font_outline_color;

		Color tc_icon_normal_color;
		Color tc_icon_focus_color;
		Color tc_icon_pressed_color;
		Color tc_icon_hover_color;
		Color tc_icon_hover_pressed_color;
		Color tc_icon_disabled_color;

		Ref<Texture2D> tc_icon;

		Ref<Texture2D> tc_checked;
		Ref<Texture2D> tc_unchecked;
		Ref<Texture2D> tc_checked_disabled;
		Ref<Texture2D> tc_unchecked_disabled;
		Ref<Texture2D> tc_checked_mirrored;
		Ref<Texture2D> tc_unchecked_mirrored;
		Ref<Texture2D> tc_checked_disabled_mirrored;
		Ref<Texture2D> tc_unchecked_disabled_mirrored;
		Ref<Texture2D> tc_radio_checked;
		Ref<Texture2D> tc_radio_unchecked;
		Ref<Texture2D> tc_radio_checked_disabled;
		Ref<Texture2D> tc_radio_unchecked_disabled;

		Color tc_check_checked_color = Color(1, 1, 1);
		Color tc_check_unchecked_color = Color(1, 1, 1);

		int tc_h_separation = 0;
		int tc_check_v_offset = 0;
		int tc_underline_spacing = 0;
		int tc_icon_max_width = 0;
		int tc_line_spacing = 0;

	void _shape(Ref<TextParagraph> p_paragraph = Ref<TextParagraph>(), String p_text = "") const;
	void _update_style_margins(const Ref<StyleBox>& p_stylebox);
	Size2 _get_check_icon_size() const;

protected:
	virtual void _update_theme_item_cache() override;

	void _set_internal_margin(Side p_side, float p_value);
	virtual void _queue_update_size_cache();
	virtual String _get_translated_text(const String& p_text) const;

	Size2 _fit_icon_size(const Size2& p_size) const;
	Ref<StyleBox> _get_current_stylebox() const;
	Size2 _get_largest_stylebox_size() const;
	void _notification(int p_what);
	VOLTAIRE_NOTIFICATION(Button, Control)

	virtual String _get_accessibility_name() const override;

public:
	Style get_style() const { return style; }
	void set_style(Style p_style);

	DrawMode get_draw_mode() const;
	bool is_pressed() const { return toggle_mode ? button_pressed : press_attempt; }
	bool is_pressing() const { return press_attempt; }
	bool is_hovered() const { return hovering; }
	bool is_disabled() const { return disabled; }
	bool is_radio() const { return button_group.is_valid(); }

	void set_pressed(bool p_pressed);
	void set_pressed_no_signal(bool p_pressed);
	void set_toggle_mode(bool p_on);
	bool is_toggle_mode() const { return toggle_mode; }
	void set_disabled(bool p_disabled);

	void set_shortcut_in_tooltip(bool p_on);
	bool is_shortcut_in_tooltip_enabled() const { return shortcut_in_tooltip; }

	void set_action_mode(ActionMode p_mode) { action_mode = p_mode; }
	ActionMode get_action_mode() const { return action_mode; }

	void set_keep_pressed_outside(bool p_on) { keep_pressed_outside = p_on; }
	bool is_keep_pressed_outside() const { return keep_pressed_outside; }

	void set_shortcut_feedback(bool p_enable) { shortcut_feedback = p_enable; }
	bool is_shortcut_feedback() const { return shortcut_feedback; }

	void set_button_mask(uint32_t p_mask) { button_mask = p_mask; }
	uint32_t get_button_mask() const { return button_mask; }

	void set_shortcut(const Ref<Shortcut>& p_shortcut);
	Ref<Shortcut> get_shortcut() const { return shortcut; }

	void set_button_group(const Ref<ButtonGroup>& p_group);
	Ref<ButtonGroup> get_button_group() const { return button_group; }

	virtual void pressed();
	virtual void toggled(bool p_pressed);

	virtual bool has_point(const Point2& p_point) const override;
	virtual CursorShape get_cursor_shape(const Point2& p_pos = Point2()) const override;
	virtual Size2 get_minimum_size() const override;
	PackedStringArray get_configuration_warnings() const override;

	Size2 get_minimum_size_for_text_and_icon(const String& p_text, Ref<Texture2D> p_icon) const;

	void set_text(const String& p_text);
	String get_text() const;

	void set_uri(const String& p_uri);
	String get_uri() const { return uri; }
	void set_underline_mode(UnderlineMode p_mode) { underline_mode = p_mode; }
	UnderlineMode get_underline_mode() const { return underline_mode; }

	void set_swatch_color(const Color& p_color);
	Color get_swatch_color() const { return swatch_color; }

	void set_texture_normal(const Ref<Texture2D>& p_normal) { tex_normal = p_normal; }
	void set_texture_pressed(const Ref<Texture2D>& p_pressed) { tex_pressed = p_pressed; }
	void set_texture_hover(const Ref<Texture2D>& p_hover) { tex_hover = p_hover; }
	void set_texture_disabled(const Ref<Texture2D>& p_disabled) { tex_disabled = p_disabled; }
	void set_texture_focused(const Ref<Texture2D>& p_focused) { tex_focused = p_focused; }
	void set_click_mask(const Ref<BitMap>& p_click_mask) { tex_click_mask = p_click_mask; }

	Ref<Texture2D> get_texture_normal() const { return tex_normal; }
	Ref<Texture2D> get_texture_pressed() const { return tex_pressed; }
	Ref<Texture2D> get_texture_hover() const { return tex_hover; }
	Ref<Texture2D> get_texture_disabled() const { return tex_disabled; }
	Ref<Texture2D> get_texture_focused() const { return tex_focused; }
	Ref<BitMap> get_click_mask() const { return tex_click_mask; }

	void set_ignore_texture_size(bool p_ignore) { tex_ignore_texture_size = p_ignore; }
	bool get_ignore_texture_size() const { return tex_ignore_texture_size; }
	void set_stretch_mode(StretchMode p_mode) { tex_stretch_mode = p_mode; }
	StretchMode get_stretch_mode() const { return tex_stretch_mode; }
	void set_flip_h(bool p_flip) { tex_hflip = p_flip; }
	bool is_flipped_h() const { return tex_hflip; }
	void set_flip_v(bool p_flip) { tex_vflip = p_flip; }
	bool is_flipped_v() const { return tex_vflip; }

	void set_text_overrun_behavior(TextServer::OverrunBehavior p_behavior);
	TextServer::OverrunBehavior get_text_overrun_behavior() const;

	void set_autowrap_mode(TextServer::AutowrapMode p_mode);
	TextServer::AutowrapMode get_autowrap_mode() const;

	void set_autowrap_trim_flags(uint32_t p_flags);
	uint32_t get_autowrap_trim_flags() const;

	void set_text_direction(TextDirection p_text_direction);
	TextDirection get_text_direction() const;

	void set_language(const String& p_language);
	String get_language() const;

	void set_button_icon(const Ref<Texture2D>& p_icon) { icon = p_icon; }
	Ref<Texture2D> get_button_icon() const;

	void set_expand_icon(bool p_enabled);
	bool is_expand_icon() const;

	void set_flat(bool p_enabled);
	bool is_flat() const;

	void set_clip_text(bool p_enabled);
	bool get_clip_text() const;

	void set_text_alignment(HorizontalAlignment p_alignment);
	HorizontalAlignment get_text_alignment() const;

	void set_icon_alignment(HorizontalAlignment p_alignment);
	void set_vertical_icon_alignment(VerticalAlignment p_alignment);
	HorizontalAlignment get_icon_alignment() const;
	VerticalAlignment get_vertical_icon_alignment() const;

	Button(const String& p_text = String(), Style p_style = STYLE_STANDARD);
	~Button();
};

class ButtonGroup : public Resource
{
	friend class Button;
	HashSet<Button*> buttons;
	bool allow_unpress = false;

public:
	Button* get_pressed_button();
	void get_buttons(List<Button*>* r_buttons);
	void set_allow_unpress(bool p_enabled) { allow_unpress = p_enabled; }
	bool is_allow_unpress() const { return allow_unpress; }
	ButtonGroup();
};

#include "core/os/os.hh"
#include "core/string/ustring.hh"


#include "core/io/ip.hh"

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

class Slider : public Control
{
public:
	enum TickPosition
	{
		TICK_POSITION_BOTTOM_RIGHT,
		TICK_POSITION_TOP_LEFT,
		TICK_POSITION_BOTH,
		TICK_POSITION_CENTER,
	};

private:
	int ticks = 0;
	TickPosition ticks_position = TICK_POSITION_BOTTOM_RIGHT;

	bool mouse_inside = false;
	Orientation orientation;
	double custom_step = -1.0;
	bool editable = true;
	bool scrollable = true;

	const float DEFAULT_GAMEPAD_EVENT_DELAY_MS = 0.5;
	const float GAMEPAD_EVENT_REPEAT_RATE_MS = 1.0 / 20;
	float gamepad_event_delay_ms = DEFAULT_GAMEPAD_EVENT_DELAY_MS;

		Ref<StyleBox> tc_slider_style;
		Ref<StyleBox> tc_grabber_area_style;
		Ref<StyleBox> tc_grabber_area_hl_style;

		Ref<Texture2D> tc_grabber_icon;
		Ref<Texture2D> tc_grabber_hl_icon;
		Ref<Texture2D> tc_grabber_disabled_icon;
		Ref<Texture2D> tc_tick_icon;

		bool tc_center_grabber = false;
		int tc_grabber_offset = 0;
		int tc_tick_offset = 0;

protected:
	bool ticks_on_borders = false;

	void _notification(int p_what);
	VOLTAIRE_NOTIFICATION(Slider, Control)

public:
	NumericRange range = make_numeric_range();

	Orientation get_orientation() const { return orientation; }

	double get_value() const { return tuple_get<0>(range); }
	double get_min() const { return tuple_get<1>(range); }
	double get_max() const { return tuple_get<2>(range); }
	double get_step() const { return tuple_get<3>(range); }
	double get_page() const { return tuple_get<4>(range); }
	double get_as_ratio() const { return num_range_get_as_ratio(range); }

	void set_value(double p_val)
	{
		if (num_range_set_value(range, p_val)) {
			queue_redraw();
		}
		queue_accessibility_update();
	}

	void set_value_no_signal(double p_val)
	{
		if (num_range_set_value(range, p_val)) {
			queue_redraw();
		}
	}

	void set_min(double p_min)
	{
		if (num_range_set_min(range, p_min)) {
			queue_redraw();
			queue_accessibility_update();
		}
	}

	void set_max(double p_max)
	{
		if (num_range_set_max(range, p_max)) {
			queue_redraw();
			queue_accessibility_update();
		}
	}

	void set_step(double p_step)
	{
		if (num_range_set_step(range, p_step)) {
			queue_accessibility_update();
		}
	}

	void set_page(double p_page)
	{
		if (num_range_set_page(range, p_page)) {
			queue_redraw();
			queue_accessibility_update();
		}
	}

	void set_as_ratio(double p_value)
	{
		if (num_range_set_as_ratio(range, p_value)) {
			queue_redraw();
		}
		queue_accessibility_update();
	}

	void set_allow_greater(bool p_allow) { tuple_get<6>(range) = p_allow; }
	bool is_greater_allowed() const { return tuple_get<6>(range); }
	void set_allow_lesser(bool p_allow) { tuple_get<7>(range) = p_allow; }
	bool is_lesser_allowed() const { return tuple_get<7>(range); }
	void set_use_rounded_values(bool p_enable) { tuple_get<8>(range) = p_enable; }
	bool is_using_rounded_values() const { return tuple_get<8>(range); }
	bool is_ratio_exp() const { return tuple_get<5>(range); }

	virtual Size2 get_minimum_size() const override;
	PackedStringArray get_configuration_warnings() const override
	{
		PackedStringArray warnings = Control::get_configuration_warnings();
		num_range_append_configuration_warnings(range, warnings);
		return warnings;
	}

	void set_custom_step(double p_custom_step);
	double get_custom_step() const;

	void set_ticks(int p_count);
	int get_ticks() const;

	void set_ticks_on_borders(bool);
	bool get_ticks_on_borders() const;

	void set_ticks_position(TickPosition p_ticks_position);
	TickPosition get_ticks_position() const;

	void set_editable(bool p_editable);
	bool is_editable() const;

	void set_scrollable(bool p_scrollable);
	bool is_scrollable() const;

	Slider(Orientation p_orientation = HORIZONTAL);
};

class TextureProgressBar : public Control
{
	Ref<Texture2D> under;
	Ref<Texture2D> progress;
	Ref<Texture2D> over;

protected:
	void _notification(int p_what);
	VOLTAIRE_NOTIFICATION(TextureProgressBar, Control)

public:
	enum FillMode
	{
		FILL_LEFT_TO_RIGHT = 0,
		FILL_RIGHT_TO_LEFT,
		FILL_TOP_TO_BOTTOM,
		FILL_BOTTOM_TO_TOP,
		FILL_CLOCKWISE,
		FILL_COUNTER_CLOCKWISE,
		FILL_BILINEAR_LEFT_AND_RIGHT,
		FILL_BILINEAR_TOP_AND_BOTTOM,
		FILL_CLOCKWISE_AND_COUNTER_CLOCKWISE,
		FILL_MODE_MAX,
	};

	NumericRange range = make_numeric_range();

	double get_value() const { return tuple_get<0>(range); }
	double get_min() const { return tuple_get<1>(range); }
	double get_max() const { return tuple_get<2>(range); }
	double get_step() const { return tuple_get<3>(range); }
	double get_page() const { return tuple_get<4>(range); }
	double get_as_ratio() const { return num_range_get_as_ratio(range); }

	void set_value(double p_val)
	{
		if (num_range_set_value(range, p_val)) {
			queue_redraw();
		}
		queue_accessibility_update();
	}

	void set_value_no_signal(double p_val)
	{
		if (num_range_set_value(range, p_val)) {
			queue_redraw();
		}
	}

	void set_min(double p_min)
	{
		if (num_range_set_min(range, p_min)) {
			queue_redraw();
			queue_accessibility_update();
		}
	}

	void set_max(double p_max)
	{
		if (num_range_set_max(range, p_max)) {
			queue_redraw();
			queue_accessibility_update();
		}
	}

	void set_step(double p_step)
	{
		if (num_range_set_step(range, p_step)) {
			queue_accessibility_update();
		}
	}

	void set_page(double p_page)
	{
		if (num_range_set_page(range, p_page)) {
			queue_redraw();
			queue_accessibility_update();
		}
	}

	void set_as_ratio(double p_value)
	{
		if (num_range_set_as_ratio(range, p_value)) {
			queue_redraw();
		}
		queue_accessibility_update();
	}

	void set_fill_mode(int p_fill);
	int get_fill_mode();

	void set_progress_offset(Point2 p_offset);
	Point2 get_progress_offset() const;

	void set_radial_initial_angle(float p_angle);
	float get_radial_initial_angle();

	void set_fill_degrees(float p_angle);
	float get_fill_degrees();

	void set_radial_center_offset(const Point2& p_off);
	Point2 get_radial_center_offset();

	void set_under_texture(const Ref<Texture2D>& p_texture);
	Ref<Texture2D> get_under_texture() const;

	void set_progress_texture(const Ref<Texture2D>& p_texture);
	Ref<Texture2D> get_progress_texture() const;

	void set_over_texture(const Ref<Texture2D>& p_texture);
	Ref<Texture2D> get_over_texture() const;

	void set_stretch_margin(Side p_side, int p_size);
	int get_stretch_margin(Side p_side) const;

	void set_nine_patch_stretch(bool p_stretch);
	bool get_nine_patch_stretch() const;

	void set_tint_under(const Color& p_tint);
	Color get_tint_under() const;

	void set_tint_progress(const Color& p_tint);
	Color get_tint_progress() const;

	void set_tint_over(const Color& p_tint);
	Color get_tint_over() const;

	Size2 get_minimum_size() const override;
	PackedStringArray get_configuration_warnings() const override
	{
		PackedStringArray warnings = Control::get_configuration_warnings();
		num_range_append_configuration_warnings(range, warnings);
		return warnings;
	}

	TextureProgressBar();

private:
	FillMode mode = FILL_LEFT_TO_RIGHT;
	Point2 progress_offset;
	float rad_init_angle = 0.0;
	float rad_max_degrees = 360.0;
	Point2 rad_center_off;
	bool nine_patch_stretch = false;
	int stretch_margin[4] = {};
	Color tint_under = Color(1, 1, 1);
	Color tint_progress = Color(1, 1, 1);
	Color tint_over = Color(1, 1, 1);

	void _set_texture(Ref<Texture2D>* p_destination, const Ref<Texture2D>& p_texture);
	void _texture_changed();
	Point2 unit_val_to_uv(float val);
	Point2 get_relative_center();
	void draw_nine_patch_stretched(
		const Ref<Texture2D>& p_texture, FillMode p_mode, double p_ratio, const Color& p_modulate);
};

class ScrollBar : public Control
{
	enum HighlightStatus
	{
		HIGHLIGHT_NONE,
		HIGHLIGHT_DECR,
		HIGHLIGHT_RANGE,
		HIGHLIGHT_INCR,
	};

	static bool focus_by_default;

	Orientation orientation;
	Size2 size;
	float custom_step = -1.0;

	HighlightStatus highlight = HIGHLIGHT_NONE;

	bool incr_active = false;
	bool decr_active = false;

	double get_grabber_size() const;
	double get_grabber_min_size() const;
	double get_area_size() const;
	double get_grabber_offset() const;

	static void set_can_focus_by_default(bool p_can_focus);

	Node* drag_node = nullptr;
	NodePath drag_node_path;
	bool drag_node_enabled = true;

	Vector2 drag_node_speed;
	Vector2 drag_node_accum;
	Vector2 drag_node_from;
	Vector2 last_drag_node_accum;
	float time_since_motion = 0.0;
	bool drag_node_touching = false;
	bool drag_node_touching_deaccel = false;

	bool scrolling = false;
	double target_scroll = 0.0;
	bool smooth_scroll_enabled = false;

	void _drag_node_exit();
	void _drag_node_input(const InputEvent& p_input);

protected:
		Ref<StyleBox> tc_scroll_style;
		Ref<StyleBox> tc_scroll_focus_style;
		Ref<StyleBox> tc_scroll_offset_style;
		Ref<StyleBox> tc_grabber_style;
		Ref<StyleBox> tc_grabber_hl_style;
		Ref<StyleBox> tc_grabber_pressed_style;

		Ref<Texture2D> tc_increment_icon;
		Ref<Texture2D> tc_increment_hl_icon;
		Ref<Texture2D> tc_increment_pressed_icon;
		Ref<Texture2D> tc_decrement_icon;
		Ref<Texture2D> tc_decrement_hl_icon;
		Ref<Texture2D> tc_decrement_pressed_icon;

		int tc_padding_left = 0;
		int tc_padding_top = 0;
		int tc_padding_right = 0;
		int tc_padding_bottom = 0;


public:
	static inline const int PAGE_DIVISOR = 8;

	NumericRange range = make_numeric_range();

	Orientation get_orientation() const { return orientation; }

	double get_value() const { return tuple_get<0>(range); }
	double get_min() const { return tuple_get<1>(range); }
	double get_max() const { return tuple_get<2>(range); }
	double get_step() const { return tuple_get<3>(range); }
	double get_page() const { return tuple_get<4>(range); }
	double get_as_ratio() const { return num_range_get_as_ratio(range); }

	void set_value(double p_val)
	{
		if (num_range_set_value(range, p_val)) {
			queue_redraw();
		}
		queue_accessibility_update();
	}

	void set_value_no_signal(double p_val)
	{
		if (num_range_set_value(range, p_val)) {
			queue_redraw();
		}
	}

	void set_min(double p_min)
	{
		if (num_range_set_min(range, p_min)) {
			queue_redraw();
			queue_accessibility_update();
		}
	}

	void set_max(double p_max)
	{
		if (num_range_set_max(range, p_max)) {
			queue_redraw();
			queue_accessibility_update();
		}
	}

	void set_step(double p_step)
	{
		if (num_range_set_step(range, p_step)) {
			queue_accessibility_update();
		}
	}

	void set_page(double p_page)
	{
		if (num_range_set_page(range, p_page)) {
			queue_redraw();
			queue_accessibility_update();
		}
	}

	void set_as_ratio(double p_value)
	{
		if (num_range_set_as_ratio(range, p_value)) {
			queue_redraw();
		}
		queue_accessibility_update();
	}

	void set_allow_greater(bool p_allow) { tuple_get<6>(range) = p_allow; }
	bool is_greater_allowed() const { return tuple_get<6>(range); }
	void set_allow_lesser(bool p_allow) { tuple_get<7>(range) = p_allow; }
	bool is_lesser_allowed() const { return tuple_get<7>(range); }
	void set_use_rounded_values(bool p_enable) { tuple_get<8>(range) = p_enable; }
	bool is_using_rounded_values() const { return tuple_get<8>(range); }
	bool is_ratio_exp() const { return tuple_get<5>(range); }

	void scroll(double p_amount);
	void scroll_to(double p_position);

	void set_custom_step(float p_custom_step);
	float get_custom_step() const;

	void set_drag_node(const NodePath& p_path);
	NodePath get_drag_node() const;
	void set_drag_node_enabled(bool p_enable);

	void set_smooth_scroll_enabled(bool p_enable);
	bool is_smooth_scroll_enabled() const;

	virtual Size2 get_minimum_size() const override;
	PackedStringArray get_configuration_warnings() const override
	{
		PackedStringArray warnings = Control::get_configuration_warnings();
		num_range_append_configuration_warnings(range, warnings);
		return warnings;
	}

	ScrollBar(Orientation p_orientation = VERTICAL);
	~ScrollBar();
};

class Panel;
class TextureRect;

class ScrollContainer : public Control
{
public:
	enum ScrollMode
	{
		SCROLL_MODE_DISABLED = 0,
		SCROLL_MODE_AUTO,
		SCROLL_MODE_SHOW_ALWAYS,
		SCROLL_MODE_SHOW_NEVER,
		SCROLL_MODE_RESERVE,
		SCROLL_MODE_MAXIMIZE_FIRST,
	};

	enum ScrollHintMode
	{
		SCROLL_HINT_MODE_DISABLED,
		SCROLL_HINT_MODE_ALL,
		SCROLL_HINT_MODE_TOP_AND_LEFT,
		SCROLL_HINT_MODE_BOTTOM_AND_RIGHT,
	};

private:
	ScrollBar* h_scroll = nullptr;
	ScrollBar* v_scroll = nullptr;
	Panel* focus_panel = nullptr;

	mutable Size2 largest_child_min_size; // The largest one among the min sizes of all available
										  // child controls.

	void _update_scrollbars();

	Vector2 drag_speed;
	Vector2 drag_accum;
	Vector2 drag_from;
	Vector2 last_drag_accum;
	float time_since_motion = 0.0f;
	bool drag_touching = false;
	bool drag_touching_deaccel = false;
	bool beyond_deadzone = false;
	bool scroll_on_drag_hover = false;

	TextureRect* scroll_hint_top_left = nullptr;
	TextureRect* scroll_hint_bottom_right = nullptr;

	ScrollMode horizontal_scroll_mode = SCROLL_MODE_AUTO;
	ScrollMode vertical_scroll_mode = SCROLL_MODE_AUTO;

	int deadzone = 0;
	bool follow_focus = false;
	int scroll_border = 20;
	int scroll_speed = 12;
	bool scroll_horizontal_by_default = false;

	ScrollHintMode scroll_hint_mode = SCROLL_HINT_MODE_DISABLED;
	bool tile_scroll_hint = false;

	bool following = false;
	Vector2 scroll_diff;

		Ref<StyleBox> tc_panel_style;
		Ref<StyleBox> tc_focus_style;

		Ref<Texture2D> tc_scroll_hint_vertical;
		Ref<Texture2D> tc_scroll_hint_horizontal;

		Color tc_scroll_hint_vertical_color;
		Color tc_scroll_hint_horizontal_color;

		int tc_scrollbar_h_separation = 0;
		int tc_scrollbar_v_separation = 0;

	void _cancel_drag();

	bool _is_h_scroll_visible() const;
	bool _is_v_scroll_visible() const;

	Rect2 _get_margins() const;

	bool draw_focus_border = false;
	bool focus_border_is_drawn = false;
	bool child_has_focus();

	Size2 _get_minimum_size(bool p_use_desired_sizes) const;

	Rect2 _get_local_visible_rect() const;

protected:
	Size2 get_minimum_size() const override;
	Size2 get_desired_size() const override;
	Size2 get_inner_combined_maximum_size() const override;

	void _gui_focus_changed(Control* p_control);
	void _reposition_children();


	bool _updating_scrollbars = false;
	void _update_scrollbar_position();
	void _scroll_moved(float);

public:
	void set_h_scroll(int p_pos);
	int get_h_scroll() const;

	void set_v_scroll(int p_pos);
	int get_v_scroll() const;

	void set_horizontal_custom_step(float p_custom_step);
	float get_horizontal_custom_step() const;

	void set_vertical_custom_step(float p_custom_step);
	float get_vertical_custom_step() const;

	void set_horizontal_scroll_mode(ScrollMode p_mode);
	ScrollMode get_horizontal_scroll_mode() const;

	void set_vertical_scroll_mode(ScrollMode p_mode);
	ScrollMode get_vertical_scroll_mode() const;

	void set_scroll_horizontal_by_default(bool p_enable);
	bool is_scroll_horizontal_by_default() const;

	void set_deadzone(int p_deadzone);
	int get_deadzone() const;

	ScrollHintMode get_scroll_hint_mode() const;

	void set_tile_scroll_hint(bool p_enable);
	bool is_scroll_hint_tiled();

	bool is_following_focus() const;
	void set_follow_focus(bool p_follow);

	void set_scroll_on_drag_hover(bool p_scroll);

	ScrollBar* get_h_scroll_bar();
	ScrollBar* get_v_scroll_bar();
	void ensure_control_visible(Control* p_control);

	PackedStringArray get_configuration_warnings() const override;

	void set_draw_focus_border(bool p_draw);
	bool get_draw_focus_border();

	ScrollContainer() = default;
};

class FoldableGroup;
class TextLine;

class FoldableContainer : public Control
{
public:
	enum TitlePosition
	{
		POSITION_TOP,
		POSITION_BOTTOM,
		POSITION_MAX
	};

private:
	bool folded = false;
	String title;
	Ref<FoldableGroup> foldable_group;
	String language;
	TextDirection title_text_direction = TEXT_DIRECTION_AUTO;
	HorizontalAlignment title_alignment = HORIZONTAL_ALIGNMENT_LEFT;
	TextServer::OverrunBehavior overrun_behavior = TextServer::OVERRUN_NO_TRIMMING;
	TitlePosition title_position = POSITION_TOP;

	Ref<TextLine> text_buf;
	bool changing_group = false;
	bool is_hovering = false;
	mutable Vector2 title_minimum_size;

	LocalVector<Control*> title_controls;

		Ref<StyleBox> tc_title_style;
		Ref<StyleBox> tc_title_hover_style;
		Ref<StyleBox> tc_title_collapsed_style;
		Ref<StyleBox> tc_title_collapsed_hover_style;
		Ref<StyleBox> tc_panel_style;
		Ref<StyleBox> tc_focus_style;

		Color tc_title_font_color;
		Color tc_title_hovered_font_color;
		Color tc_title_collapsed_font_color;
		Color tc_title_font_outline_color;

		Ref<Font> tc_title_font;
		int tc_title_font_size = 0;
		int tc_title_font_outline_size = 0;

		Ref<Texture2D> tc_expanded_arrow;
		Ref<Texture2D> tc_expanded_arrow_mirrored;
		Ref<Texture2D> tc_folded_arrow;
		Ref<Texture2D> tc_folded_arrow_mirrored;

		int tc_h_separation = 0;

	Ref<StyleBox> _get_title_style() const;
	Ref<Texture2D> _get_title_icon() const;
	Rect2 _get_title_rect() const;

	int _get_h_separation() const { return MAX(tc_h_separation, 0); }

	real_t _get_title_controls_width() const;

	void _update_title_min_size() const;
	void _shape();
	HorizontalAlignment _get_actual_alignment() const;
	void _update_group();
	void _draw_flippable_stylebox(const Ref<StyleBox> p_stylebox, const Rect2& p_rect);

protected:
	virtual bool has_point(const Point2& p_point) const override;
	virtual void gui_input(const InputEvent& p_event);
	virtual String get_tooltip(const Point2& p_pos) const;
	void _notification(int p_what);
	VOLTAIRE_NOTIFICATION(FoldableContainer, Control)

public:
	void fold();
	void expand();

	void set_folded(bool p_folded);
	bool is_folded() const;

	void set_foldable_group(const Ref<FoldableGroup>& p_group);
	Ref<FoldableGroup> get_foldable_group() const;

	void set_title(const String& p_text);
	String get_title() const;

	void set_title_alignment(HorizontalAlignment p_alignment);
	HorizontalAlignment get_title_alignment() const;

	void set_title_text_direction(TextDirection p_text_direction);
	TextDirection get_title_text_direction() const;

	void set_title_text_overrun_behavior(TextServer::OverrunBehavior p_overrun_behavior);
	TextServer::OverrunBehavior get_title_text_overrun_behavior() const;

	void set_language(const String& p_language);
	String get_language() const;

	void set_title_position(TitlePosition p_title_position);
	TitlePosition get_title_position() const;

	void add_title_bar_control(Control* p_control);
	void remove_title_bar_control(Control* p_control);

	virtual Size2 get_minimum_size() const override;
	virtual Size2 get_desired_size() const override;
	virtual Size2 get_inner_combined_maximum_size() const override;

	virtual Vector<int> get_allowed_size_flags_horizontal() const override
	{
		return {SIZE_FILL, SIZE_SHRINK_BEGIN, SIZE_SHRINK_CENTER, SIZE_SHRINK_END};
	}

	virtual Vector<int> get_allowed_size_flags_vertical() const override
	{
		return {SIZE_FILL, SIZE_SHRINK_BEGIN, SIZE_SHRINK_CENTER, SIZE_SHRINK_END};
	}

	FoldableContainer(const String& p_text = String());
	~FoldableContainer();
};

class FoldableGroup : public Resource
{
	friend class FoldableContainer;

	HashSet<FoldableContainer*> containers;
	bool allow_folding_all = false;
	bool updating_group = false;

protected:

public:
	FoldableContainer* get_expanded_container() const;

	void get_containers(List<FoldableContainer*>* r_containers) const;

	void set_allow_folding_all(bool p_enabled);
	bool is_allow_folding_all() const;

	FoldableGroup();
};

class Separator : public Control
{
		int tc_separation = 0;
		Ref<StyleBox> tc_separator_style;

protected:
	Orientation orientation = Orientation::HORIZONTAL;

	void _notification(int p_what);
	VOLTAIRE_NOTIFICATION(Separator, Control)

public:
	Orientation get_orientation() const { return orientation; }
	void set_orientation(Orientation p_orientation)
	{
		if (orientation != p_orientation) {
			orientation = p_orientation;
			update_minimum_size();
			queue_redraw();
		}
	}

	virtual Size2 get_minimum_size() const override;

	Separator(Orientation p_orientation = HORIZONTAL);
	~Separator();
};

class TextureRect;
class SplitContainer;

class SplitContainerDragger : public Control
{
	friend class SplitContainer;

	bool dragging = false;
	int drag_from = 0;
	int start_drag_split_offset = 0;
	bool mouse_inside = false;

	Rect2 split_bar_rect;
	TextureRect* touch_dragger = nullptr;

	void _touch_dragger_mouse_exited();
	void _touch_dragger_gui_input(const InputEvent& p_event);

protected:
	virtual String _get_accessibility_name() const override;

public:
	int dragger_index = -1;

	virtual CursorShape get_cursor_shape(const Point2& p_pos = Point2i()) const override;

	void set_touch_dragger_enabled(bool p_enabled);
	void update_touch_dragger();
	void stop_dragging();

	SplitContainerDragger();
};

class SplitContainer : public Control
{
	friend class SplitContainerDragger;

public:
	enum DraggerVisibility
	{
		DRAGGER_VISIBLE,
		DRAGGER_HIDDEN,
		DRAGGER_HIDDEN_COLLAPSED
	};

private:
	bool show_drag_area = false;
	int drag_area_margin_begin = 0;
	int drag_area_margin_end = 0;
	int drag_area_offset = 0;

	PackedInt32Array split_offsets;
	LocalVector<int> default_dragger_positions;
	LocalVector<int> dragger_positions;
	LocalVector<Control*> valid_children;
	LocalVector<SplitContainerDragger*> dragging_area_controls;

	bool vertical = false;
	bool collapsed = false;
	DraggerVisibility dragger_visibility = DRAGGER_VISIBLE;
	bool dragging_enabled = true;
	bool split_offset_pending = false;
	bool can_use_desired_sizes = false;
	bool initialized = false;

	bool touch_dragger_enabled = false;
	bool drag_nested_intersections = false;
	int force_show_grabber_icon = -1;

		Color tc_touch_dragger_color;
		Color tc_touch_dragger_pressed_color;
		Color tc_touch_dragger_hover_color;
		int tc_separation = 0;
		int tc_minimum_grab_thickness = 0;
		bool tc_autohide = false;
		Ref<Texture2D> tc_touch_dragger_icon;
		Ref<Texture2D> tc_touch_dragger_icon_h;
		Ref<Texture2D> tc_touch_dragger_icon_v;
		Ref<Texture2D> tc_grabber_icon;
		Ref<Texture2D> tc_grabber_icon_h;
		Ref<Texture2D> tc_grabber_icon_v;
		float tc_base_scale = 1.0;
		Ref<StyleBox> tc_split_bar_background;

	Ref<Texture2D> _get_grabber_icon() const;
	Ref<Texture2D> _get_touch_dragger_icon() const;
	Point2i _get_valid_range(int p_dragger_index) const;

	PackedInt32Array _get_desired_sizes() const;
	void _set_desired_sizes(const PackedInt32Array& p_desired_sizes, int p_priority_index = -1);

	void _update_default_dragger_positions();
	void _update_dragger_positions(int p_clamp_index = -1);
	int _get_separation() const;
	void _resort();
	void _update_draggers();
	void _on_child_visibility_changed(Control* p_control);
	void _add_valid_child(Control* p_control);
	void _remove_valid_child(Control* p_control);

	void _remove_nested_descendent(SplitContainer* p_nested_sc);
	void _update_nested_descendent(SplitContainer* p_nested_sc, Control* p_direct_child);
	void _update_nested_ancestors(bool p_remove = false);
	void _update_all_nested_descendents(Control* p_control, Control* p_first_child = nullptr);

	Size2 _get_minimum_size(bool p_use_desired_sizes) const;

protected:
	bool is_fixed = false;


	virtual void add_child_notify(Node* p_child) override;
	virtual void remove_child_notify(Node* p_child) override;
	virtual void move_child_notify(Node* p_child) override;

#ifndef DISABLE_DEPRECATED
	void _clamp_split_offset_bind_compat_90411();
	static void _bind_compatibility_methods();
#endif // DISABLE_DEPRECATED

public:
	void set_split_offset(int p_offset, int p_index = 0);
	int get_split_offset(int p_index = 0) const;

	void set_split_offsets(const PackedInt32Array& p_offsets);
	PackedInt32Array get_split_offsets() const;

	void clamp_split_offset(int p_priority_index = 0);

	void set_collapsed(bool p_collapsed);
	bool is_collapsed() const;

	void set_dragger_visibility(DraggerVisibility p_visibility);
	DraggerVisibility get_dragger_visibility() const;

	void set_vertical(bool p_vertical);
	bool is_vertical() const;

	void set_dragging_enabled(bool p_enabled);
	bool is_dragging_enabled() const;

	virtual Size2 get_minimum_size() const override;
	virtual Size2 get_desired_size() const override;

	virtual Vector<int> get_allowed_size_flags_horizontal() const override;
	virtual Vector<int> get_allowed_size_flags_vertical() const override;

	void set_drag_area_margin_begin(int p_margin);
	int get_drag_area_margin_begin() const;

	void set_drag_area_margin_end(int p_margin);
	int get_drag_area_margin_end() const;

	void set_drag_area_offset(int p_offset);
	int get_drag_area_offset() const;

	void set_show_drag_area_enabled(bool p_enabled);
	bool is_show_drag_area_enabled() const;

	void set_touch_dragger_enabled(bool p_enabled);
	bool is_touch_dragger_enabled() const;

	void show_grabber_icon(int p_index);

	void set_drag_nested_intersections(bool p_enabled);
	bool is_dragging_nested_intersections() const;

#ifndef DISABLE_DEPRECATED
	Control* get_drag_area_control() { return dragging_area_controls[0]; }

	void _set_split_offset_first(int p_offset) { set_split_offset(p_offset); }

	int _get_split_offset_first() const { return get_split_offset(); }
#endif

	SplitContainer(bool p_vertical = false);
};

class SubViewportContainer : public Control
{
	bool stretch = false;
	int shrink = 1;
	bool mouse_target = false;

	void _notify_viewports(int p_notification);
	bool _is_propagated_in_gui_input(const InputEvent& p_event);
	void _send_event_to_viewports(const InputEvent& p_event);
	void _propagate_nonpositional_event(const InputEvent& p_event);

protected:

	virtual void add_child_notify(Node* p_child) override;
	virtual void remove_child_notify(Node* p_child) override;

public:
	void set_stretch(bool p_enable);
	bool is_stretch_enabled() const;

	virtual void input(const InputEvent& p_event) override;
	virtual void unhandled_input(const InputEvent& p_event) override;
	virtual void gui_input(const InputEvent& p_event);
	void set_stretch_shrink(int p_shrink);
	int get_stretch_shrink() const;
	void recalc_force_viewport_sizes();

	void set_mouse_target(bool p_enable);
	bool is_mouse_target_enabled();

	virtual Size2 get_minimum_size() const override;

	virtual Vector<int> get_allowed_size_flags_horizontal() const override;
	virtual Vector<int> get_allowed_size_flags_vertical() const override;

	PackedStringArray get_configuration_warnings() const override;

	SubViewportContainer();
};

#endif // SCENE_3D_VIEWPORT_GUI_H
