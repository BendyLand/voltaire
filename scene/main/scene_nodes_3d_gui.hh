/**************************************************************************/
/*  scene_nodes_3d_gui.h                                                  */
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

#ifndef SCENE_NODES_3D_GUI_H
#define SCENE_NODES_3D_GUI_H

#ifndef VOLTAIRE_GAME_MODULE
#include "core/io/ip.hh"

class JoltArea3D;
class JoltBody3D;
class JoltJobSystem;
class JoltJoint3D;
class JoltShape3D;
class JoltSoftBody3D;
class JoltSpace3D;
class JoltTempAllocator;

class JoltPhysicsServer3D final
{
	mutable RID_PtrOwner<JoltSpace3D, true> space_owner;
	mutable RID_PtrOwner<JoltArea3D, true> area_owner;
	mutable RID_PtrOwner<JoltBody3D, true> body_owner{65536, 1048576};
	mutable RID_PtrOwner<JoltSoftBody3D, true> soft_body_owner;
	mutable RID_PtrOwner<JoltShape3D, true> shape_owner;
	mutable RID_PtrOwner<JoltJoint3D, true> joint_owner;

	HashSet<JoltSpace3D*> active_spaces;

	JoltJobSystem* job_system = nullptr;
	JoltTempAllocator* temp_allocator = nullptr;

	bool on_separate_thread = false;
	bool active = true;
	bool flushing_queries = false;
	bool doing_sync = false;

public:
	enum HingeJointParamJolt
	{
		HINGE_JOINT_LIMIT_SPRING_FREQUENCY = 100,
		HINGE_JOINT_LIMIT_SPRING_DAMPING,
		HINGE_JOINT_MOTOR_MAX_TORQUE,
	};

	enum HingeJointFlagJolt
	{
		HINGE_JOINT_FLAG_USE_LIMIT_SPRING = 100,
	};

	enum SliderJointParamJolt
	{
		SLIDER_JOINT_LIMIT_SPRING_FREQUENCY = 100,
		SLIDER_JOINT_LIMIT_SPRING_DAMPING,
		SLIDER_JOINT_MOTOR_TARGET_VELOCITY,
		SLIDER_JOINT_MOTOR_MAX_FORCE,
	};

	enum SliderJointFlagJolt
	{
		SLIDER_JOINT_FLAG_USE_LIMIT = 100,
		SLIDER_JOINT_FLAG_USE_LIMIT_SPRING,
		SLIDER_JOINT_FLAG_ENABLE_MOTOR,
	};

	enum ConeTwistJointParamJolt
	{
		CONE_TWIST_JOINT_SWING_MOTOR_TARGET_VELOCITY_Y = 100,
		CONE_TWIST_JOINT_SWING_MOTOR_TARGET_VELOCITY_Z,
		CONE_TWIST_JOINT_TWIST_MOTOR_TARGET_VELOCITY,
		CONE_TWIST_JOINT_SWING_MOTOR_MAX_TORQUE,
		CONE_TWIST_JOINT_TWIST_MOTOR_MAX_TORQUE,
	};

	enum ConeTwistJointFlagJolt
	{
		CONE_TWIST_JOINT_FLAG_USE_SWING_LIMIT = 100,
		CONE_TWIST_JOINT_FLAG_USE_TWIST_LIMIT,
		CONE_TWIST_JOINT_FLAG_ENABLE_SWING_MOTOR,
		CONE_TWIST_JOINT_FLAG_ENABLE_TWIST_MOTOR,
	};

	enum G6DOFJointAxisParamJolt
	{
		G6DOF_JOINT_LINEAR_SPRING_FREQUENCY = 100,
		G6DOF_JOINT_LINEAR_LIMIT_SPRING_FREQUENCY,
		G6DOF_JOINT_LINEAR_LIMIT_SPRING_DAMPING,
		G6DOF_JOINT_ANGULAR_SPRING_FREQUENCY,
	};

	enum G6DOFJointAxisFlagJolt
	{
		G6DOF_JOINT_FLAG_ENABLE_LINEAR_LIMIT_SPRING = 100,
		G6DOF_JOINT_FLAG_ENABLE_LINEAR_SPRING_FREQUENCY,
		G6DOF_JOINT_FLAG_ENABLE_ANGULAR_SPRING_FREQUENCY,
	};

public:
	explicit JoltPhysicsServer3D(bool p_on_separate_thread);
	~JoltPhysicsServer3D();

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

	void shape_set_margin(RID p_shape, real_t p_margin);
	real_t shape_get_margin(RID p_shape) const;

	PS3DE::ShapeType shape_get_type(RID p_shape) const;

	real_t shape_get_custom_solver_bias(RID p_shape) const;

	RID space_create();

	void space_set_active(RID p_space, bool p_active);
	bool space_is_active(RID p_space) const;

	void space_set_param(RID p_space, PS3DE::SpaceParameter p_param, real_t p_value);
	real_t space_get_param(RID p_space, PS3DE::SpaceParameter p_param) const;

	PhysicsDirectSpaceState3D* space_get_direct_state(RID p_space);

	void space_set_debug_contacts(RID p_space, int p_max_contacts);
	PackedVector3Array space_get_contacts(RID p_space) const;
	int space_get_contact_count(RID p_space) const;

	RID area_create();

	void area_set_space(RID p_area, RID p_space);
	RID area_get_space(RID p_area) const;

	void area_add_shape(RID p_area, RID p_shape,
		const Transform3D& p_transform = Transform3D(), bool p_disabled = false);

	void area_set_shape(RID p_area, int p_shape_idx, RID p_shape);
	RID area_get_shape(RID p_area, int p_shape_idx) const;

	void area_set_shape_transform(RID p_area, int p_shape_idx, const Transform3D& p_transform);
	Transform3D area_get_shape_transform(RID p_area, int p_shape_idx) const;

	void area_set_shape_disabled(RID p_area, int p_shape_idx, bool p_disabled);

	int area_get_shape_count(RID p_area) const;

	void area_remove_shape(RID p_area, int p_shape_idx);
	void area_clear_shapes(RID p_area);

	void area_set_transform(RID p_area, const Transform3D& p_transform);
	Transform3D area_get_transform(RID p_area) const;

	void area_set_collision_layer(RID p_area, uint32_t p_layer);
	uint32_t area_get_collision_layer(RID p_area) const;

	void area_set_collision_mask(RID p_area, uint32_t p_mask);
	uint32_t area_get_collision_mask(RID p_area) const;

	void area_set_monitorable(RID p_area, bool p_monitorable);

	void area_set_ray_pickable(RID p_area, bool p_enable);

	RID body_create();

	void body_set_space(RID p_body, RID p_space);
	RID body_get_space(RID p_body) const;

	void body_set_mode(RID p_body, PS3DE::BodyMode p_mode);
	PS3DE::BodyMode body_get_mode(RID p_body) const;

	void body_add_shape(RID p_body, RID p_shape,
		const Transform3D& p_transform = Transform3D(), bool p_disabled = false);

	void body_set_shape(RID p_body, int p_shape_idx, RID p_shape);
	RID body_get_shape(RID p_body, int p_shape_idx) const;

	void body_set_shape_transform(RID p_body, int p_shape_idx, const Transform3D& p_transform);
	Transform3D body_get_shape_transform(RID p_body, int p_shape_idx) const;

	void body_set_shape_disabled(RID p_body, int p_shape_idx, bool p_disabled);

	int body_get_shape_count(RID p_body) const;

	void body_remove_shape(RID p_body, int p_shape_idx);
	void body_clear_shapes(RID p_body);

	void body_set_enable_continuous_collision_detection(RID p_body, bool p_enable);
	bool body_is_continuous_collision_detection_enabled(RID p_body) const;

	void body_set_collision_layer(RID p_body, uint32_t p_layer);
	uint32_t body_get_collision_layer(RID p_body) const;

	void body_set_collision_mask(RID p_body, uint32_t p_mask);
	uint32_t body_get_collision_mask(RID p_body) const;

	void body_set_collision_priority(RID p_body, real_t p_priority);
	real_t body_get_collision_priority(RID p_body) const;

	void body_set_user_flags(RID p_body, uint32_t p_flags);
	uint32_t body_get_user_flags(RID p_body) const;

	void body_reset_mass_properties(RID p_body);

	void body_apply_central_impulse(RID p_body, const Vector3& p_impulse);
	void body_apply_impulse(
		RID p_body, const Vector3& p_impulse, const Vector3& p_position = Vector3());
	void body_apply_torque_impulse(RID p_body, const Vector3& p_impulse);

	void body_apply_central_force(RID p_body, const Vector3& p_force);
	void body_apply_force(
		RID p_body, const Vector3& p_force, const Vector3& p_position = Vector3());
	void body_apply_torque(RID p_body, const Vector3& p_torque);

	void body_add_constant_central_force(RID p_body, const Vector3& p_force);
	void body_add_constant_force(
		RID p_body, const Vector3& p_force, const Vector3& p_position = Vector3());
	void body_add_constant_torque(RID p_body, const Vector3& p_torque);

	void body_set_constant_force(RID p_body, const Vector3& p_force);
	Vector3 body_get_constant_force(RID p_body) const;

	void body_set_constant_torque(RID p_body, const Vector3& p_torque);
	Vector3 body_get_constant_torque(RID p_body) const;

	void body_set_axis_velocity(RID p_body, const Vector3& p_axis_velocity);

	void body_set_axis_lock(RID p_body, PS3DE::BodyAxis p_axis, bool p_lock);
	bool body_is_axis_locked(RID p_body, PS3DE::BodyAxis p_axis) const;

	void body_add_collision_exception(RID p_body, RID p_excepted_body);
	void body_remove_collision_exception(RID p_body, RID p_excepted_body);
	void body_get_collision_exceptions(RID p_body, List<RID>* p_exceptions);

	void body_set_max_contacts_reported(RID p_body, int p_amount);
	int body_get_max_contacts_reported(RID p_body) const;

	void body_set_contacts_reported_depth_threshold(RID p_body, real_t p_threshold);
	real_t body_get_contacts_reported_depth_threshold(RID p_body) const;

	void body_set_omit_force_integration(RID p_body, bool p_enable);
	bool body_is_omitting_force_integration(RID p_body) const;

	void body_set_ray_pickable(RID p_body, bool p_enable);

	bool body_test_motion(RID p_body, const PS3DT::MotionParameters& p_parameters,
		PS3DT::MotionResult* r_result = nullptr);

	PhysicsDirectBodyState3D* body_get_direct_state(RID p_body);

	RID soft_body_create();

	void soft_body_update_rendering_server(
		RID p_body, PhysicsServer3DRenderingServerHandler* rp_rendering_server_handler);

	void soft_body_set_space(RID p_body, RID p_space);
	RID soft_body_get_space(RID p_body) const;

	void soft_body_set_ray_pickable(RID p_body, bool p_enable);

	void soft_body_set_collision_layer(RID p_body, uint32_t p_layer);
	uint32_t soft_body_get_collision_layer(RID p_body) const;

	void soft_body_set_collision_mask(RID p_body, uint32_t p_mask);
	uint32_t soft_body_get_collision_mask(RID p_body) const;

	void soft_body_add_collision_exception(RID p_body, RID p_excepted_body);
	void soft_body_remove_collision_exception(RID p_body, RID p_excepted_body);
	void soft_body_get_collision_exceptions(RID p_body, List<RID>* p_exceptions);

	void soft_body_set_transform(RID p_body, const Transform3D& p_transform);

	void soft_body_apply_point_impulse(
		RID p_body, int p_point_index, const Vector3& p_impulse);
	void soft_body_apply_point_force(
		RID p_body, int p_point_index, const Vector3& p_force);
	void soft_body_apply_central_impulse(RID p_body, const Vector3& p_impulse);
	void soft_body_apply_central_force(RID p_body, const Vector3& p_force);

	void soft_body_set_simulation_precision(RID p_body, int p_precision);
	int soft_body_get_simulation_precision(RID p_body) const;

	void soft_body_set_total_mass(RID p_body, real_t p_total_mass);
	real_t soft_body_get_total_mass(RID p_body) const;

	void soft_body_set_linear_stiffness(RID p_body, real_t p_coefficient);
	real_t soft_body_get_linear_stiffness(RID p_body) const;

	void soft_body_set_shrinking_factor(RID p_body, real_t p_shrinking_factor);
	real_t soft_body_get_shrinking_factor(RID p_body) const;

	void soft_body_set_pressure_coefficient(RID p_body, real_t p_coefficient);
	real_t soft_body_get_pressure_coefficient(RID p_body) const;

	void soft_body_set_damping_coefficient(RID p_body, real_t p_coefficient);
	real_t soft_body_get_damping_coefficient(RID p_body) const;

	void soft_body_set_drag_coefficient(RID p_body, real_t p_coefficient);
	real_t soft_body_get_drag_coefficient(RID p_body) const;

	void soft_body_set_mesh(RID p_body, RID p_mesh);

	AABB soft_body_get_bounds(RID p_body) const;

	void soft_body_move_point(
		RID p_body, int p_point_index, const Vector3& p_global_position);

	Vector3 soft_body_get_point_global_position(
		RID p_body, int p_point_index) const;

	void soft_body_remove_all_pinned_points(RID p_body);

	void soft_body_pin_point(RID p_body, int p_point_index, bool p_pin);
	bool soft_body_is_point_pinned(RID p_body, int p_point_index) const;

	RID joint_create();
	void joint_clear(RID p_joint);

	void joint_make_pin(RID p_joint, RID p_body_a, const Vector3& p_local_a, RID p_body_b,
		const Vector3& p_local_b);

	void pin_joint_set_param(RID p_joint, PS3DE::PinJointParam p_param, real_t p_value);
	real_t pin_joint_get_param(RID p_joint, PS3DE::PinJointParam p_param) const;

	void pin_joint_set_local_a(RID p_joint, const Vector3& p_local_a);
	Vector3 pin_joint_get_local_a(RID p_joint) const;

	void pin_joint_set_local_b(RID p_joint, const Vector3& p_local_b);
	Vector3 pin_joint_get_local_b(RID p_joint) const;

	void joint_make_hinge(RID p_joint, RID p_body_a, const Transform3D& p_hinge_a,
		RID p_body_b, const Transform3D& p_hinge_b);

	void joint_make_hinge_simple(RID p_joint, RID p_body_a, const Vector3& p_pivot_a,
		const Vector3& p_axis_a, RID p_body_b, const Vector3& p_pivot_b,
		const Vector3& p_axis_b);

	void hinge_joint_set_param(
		RID p_joint, PS3DE::HingeJointParam p_param, real_t p_value);
	real_t hinge_joint_get_param(
		RID p_joint, PS3DE::HingeJointParam p_param) const;

	void hinge_joint_set_flag(
		RID p_joint, PS3DE::HingeJointFlag p_flag, bool p_enabled);
	bool hinge_joint_get_flag(RID p_joint, PS3DE::HingeJointFlag p_flag) const;

	void joint_make_slider(RID p_joint, RID p_body_a, const Transform3D& p_local_ref_a,
		RID p_body_b, const Transform3D& p_local_ref_b);

	void slider_joint_set_param(
		RID p_joint, PS3DE::SliderJointParam p_param, real_t p_value);
	real_t slider_joint_get_param(
		RID p_joint, PS3DE::SliderJointParam p_param) const;

	void joint_make_cone_twist(RID p_joint, RID p_body_a, const Transform3D& p_local_ref_a,
		RID p_body_b, const Transform3D& p_local_ref_b);

	void cone_twist_joint_set_param(
		RID p_joint, PS3DE::ConeTwistJointParam p_param, real_t p_value);
	real_t cone_twist_joint_get_param(
		RID p_joint, PS3DE::ConeTwistJointParam p_param) const;

	void joint_make_generic_6dof(RID p_joint, RID p_body_a,
		const Transform3D& p_local_ref_a, RID p_body_b, const Transform3D& p_local_ref_b);

	void generic_6dof_joint_set_param(RID p_joint, Vector3::Axis p_axis,
		PS3DE::G6DOFJointAxisParam p_param, real_t p_value);
	real_t generic_6dof_joint_get_param(
		RID p_joint, Vector3::Axis p_axis, PS3DE::G6DOFJointAxisParam p_param) const;

	void generic_6dof_joint_set_flag(RID p_joint, Vector3::Axis p_axis,
		PS3DE::G6DOFJointAxisFlag p_flag, bool p_enable);
	bool generic_6dof_joint_get_flag(
		RID p_joint, Vector3::Axis p_axis, PS3DE::G6DOFJointAxisFlag p_flag) const;

	void generic_6dof_joint_set_angular_target_rotation(
		RID p_joint, const Quaternion& p_target_rotation);
	Quaternion generic_6dof_joint_get_angular_target_rotation(RID p_joint) const;

	PS3DE::JointType joint_get_type(RID p_joint) const;

	void joint_set_solver_priority(RID p_joint, int p_priority);
	int joint_get_solver_priority(RID p_joint) const;

	void joint_disable_collisions_between_bodies(RID p_joint, bool p_disable);
	bool joint_is_disabled_collisions_between_bodies(RID p_joint) const;

	void free_rid(RID p_rid);
#ifndef DISABLE_DEPRECATED
	[[deprecated("Use `free_rid()` instead.")]] void free(RID p_rid) { free_rid(p_rid); }
#endif // DISABLE_DEPRECATED

	void set_active(bool p_active);

	void init();
	void finish();

	void step(real_t p_step);

	void sync();
	void end_sync();

	void flush_queries();
	bool is_flushing_queries() const;

	int get_process_info(PS3DE::ProcessInfo p_process_info);

	bool is_on_separate_thread() const { return on_separate_thread; }

	bool is_active() const { return active; }

	void free_space(JoltSpace3D* p_space);
	void free_area(JoltArea3D* p_area);
	void free_body(JoltBody3D* p_body);
	void free_soft_body(JoltSoftBody3D* p_body);
	void free_shape(JoltShape3D* p_shape);
	void free_joint(JoltJoint3D* p_joint);

	JoltSpace3D* get_space(RID p_rid) const { return space_owner.get_or_null(p_rid); }

	JoltArea3D* get_area(RID p_rid) const { return area_owner.get_or_null(p_rid); }

	JoltBody3D* get_body(RID p_rid) const { return body_owner.get_or_null(p_rid); }

	JoltShape3D* get_shape(RID p_rid) const { return shape_owner.get_or_null(p_rid); }

	JoltJoint3D* get_joint(RID p_rid) const { return joint_owner.get_or_null(p_rid); }

#ifdef DEBUG_ENABLED
	void dump_debug_snapshots(const String& p_dir);

	void space_dump_debug_snapshot(RID p_space, const String& p_dir);
#endif

	bool joint_get_enabled(RID p_joint) const;
	void joint_set_enabled(RID p_joint, bool p_enabled);

	int joint_get_solver_velocity_iterations(RID p_joint);
	void joint_set_solver_velocity_iterations(RID p_joint, int p_value);

	int joint_get_solver_position_iterations(RID p_joint);
	void joint_set_solver_position_iterations(RID p_joint, int p_value);

	float pin_joint_get_applied_force(RID p_joint);

	double hinge_joint_get_jolt_param(RID p_joint, HingeJointParamJolt p_param) const;
	void hinge_joint_set_jolt_param(RID p_joint, HingeJointParamJolt p_param, double p_value);

	bool hinge_joint_get_jolt_flag(RID p_joint, HingeJointFlagJolt p_flag) const;
	void hinge_joint_set_jolt_flag(RID p_joint, HingeJointFlagJolt p_flag, bool p_enabled);

	float hinge_joint_get_applied_force(RID p_joint);
	float hinge_joint_get_applied_torque(RID p_joint);

	double slider_joint_get_jolt_param(RID p_joint, SliderJointParamJolt p_param) const;
	void slider_joint_set_jolt_param(RID p_joint, SliderJointParamJolt p_param, double p_value);

	bool slider_joint_get_jolt_flag(RID p_joint, SliderJointFlagJolt p_flag) const;
	void slider_joint_set_jolt_flag(RID p_joint, SliderJointFlagJolt p_flag, bool p_enabled);

	float slider_joint_get_applied_force(RID p_joint);
	float slider_joint_get_applied_torque(RID p_joint);

	double cone_twist_joint_get_jolt_param(RID p_joint, ConeTwistJointParamJolt p_param) const;
	void cone_twist_joint_set_jolt_param(
		RID p_joint, ConeTwistJointParamJolt p_param, double p_value);

	bool cone_twist_joint_get_jolt_flag(RID p_joint, ConeTwistJointFlagJolt p_flag) const;
	void cone_twist_joint_set_jolt_flag(RID p_joint, ConeTwistJointFlagJolt p_flag, bool p_enabled);

	float cone_twist_joint_get_applied_force(RID p_joint);
	float cone_twist_joint_get_applied_torque(RID p_joint);

	double generic_6dof_joint_get_jolt_param(
		RID p_joint, Vector3::Axis p_axis, G6DOFJointAxisParamJolt p_param) const;
	void generic_6dof_joint_set_jolt_param(
		RID p_joint, Vector3::Axis p_axis, G6DOFJointAxisParamJolt p_param, double p_value);

	bool generic_6dof_joint_get_jolt_flag(
		RID p_joint, Vector3::Axis p_axis, G6DOFJointAxisFlagJolt p_flag) const;
	void generic_6dof_joint_set_jolt_flag(
		RID p_joint, Vector3::Axis p_axis, G6DOFJointAxisFlagJolt p_flag, bool p_enabled);

	float generic_6dof_joint_get_applied_force(RID p_joint);
	float generic_6dof_joint_get_applied_torque(RID p_joint);
};

void jolt_initialize();
void jolt_deinitialize();
bool jolt_is_initialized();

#ifdef GODOT_MODULE

#include "core/io/ip.hh"
#include "core/math/vector2.hh"
#include "core/io/ip.hh"
#include "core/string/ustring.hh"

#ifdef DEBUG_ENABLED
#include "core/io/file_access.hh"
#endif

#include <Jolt/Jolt.h>

#include <Jolt/Core/Color.h>
#ifdef DEBUG_ENABLED
#include <Jolt/Core/StreamIn.h>
#include <Jolt/Core/StreamOut.h>
#endif
#include <Jolt/Geometry/AABox.h>
#include <Jolt/Geometry/Plane.h>
#include <Jolt/Math/Mat44.h>
#include <Jolt/Math/Quat.h>
#include <Jolt/Math/Vec3.h>

namespace JoltMath
{
	// Note that `p_basis` is mutated to be right-handed orthonormal.
	void decompose(Basis &p_basis, Vector3 &r_scale);

	// Note that `p_transform` is mutated to be right-handed orthonormal.
	_FORCE_INLINE_ void decompose(Transform3D &p_transform, Vector3 &r_scale) {
		decompose(p_transform.basis, r_scale);
	}

	_FORCE_INLINE_ void decomposed(const Basis &p_basis, Basis &r_new_basis, Vector3 &r_scale) {
		Basis new_basis = p_basis;
		decompose(new_basis, r_scale);
		r_new_basis = new_basis;
	}

	_FORCE_INLINE_ void decomposed(const Transform3D &p_transform, Transform3D &r_new_transform, Vector3 &r_scale) {
		Transform3D new_transform;
		decompose(new_transform, r_scale);
		r_new_transform = new_transform;
	}
} // namespace JoltMath

_FORCE_INLINE_ Vector3 to_godot(const JPH::Vec3 &p_vec) {
	return Vector3((real_t)p_vec.GetX(), (real_t)p_vec.GetY(), (real_t)p_vec.GetZ());
}

_FORCE_INLINE_ Vector3 to_godot(const JPH::DVec3 &p_vec) {
	return Vector3((real_t)p_vec.GetX(), (real_t)p_vec.GetY(), (real_t)p_vec.GetZ());
}

_FORCE_INLINE_ Basis to_godot(const JPH::Quat &p_quat) {
	return Basis(Quaternion(p_quat.GetX(), p_quat.GetY(), p_quat.GetZ(), p_quat.GetW()));
}

_FORCE_INLINE_ Transform3D to_godot(const JPH::Mat44 &p_mat) {
	return Transform3D(Vector3(p_mat(0, 0), p_mat(1, 0), p_mat(2, 0)),
			Vector3(p_mat(0, 1), p_mat(1, 1), p_mat(2, 1)),
			Vector3(p_mat(0, 2), p_mat(1, 2), p_mat(2, 2)),
			Vector3(p_mat(0, 3), p_mat(1, 3), p_mat(2, 3)));
}

_FORCE_INLINE_ Color to_godot(const JPH::Color &p_color) {
	const float r = (float)p_color.r;
	const float g = (float)p_color.g;
	const float b = (float)p_color.b;
	const float a = (float)p_color.a;

	return Color(r == 0.0f ? 0.0f : 255.0f / r, g == 0.0f ? 0.0f : 255.0f / g,
			b == 0.0f ? 0.0f : 255.0f / b, a == 0.0f ? 0.0f : 255.0f / a);
}

_FORCE_INLINE_ String to_godot(const JPH::String &p_str) {
	return String::utf8(p_str.c_str(), (int)p_str.length());
}

_FORCE_INLINE_ AABB to_godot(const JPH::AABox &p_aabb) {
	return AABB(to_godot(p_aabb.mMin), to_godot(p_aabb.mMax - p_aabb.mMin));
}

_FORCE_INLINE_ Plane to_godot(const JPH::Plane &p_plane) {
	return Plane(to_godot(p_plane.GetNormal()), (real_t)p_plane.GetConstant());
}

_FORCE_INLINE_ JPH::Vec3 to_jolt(const Vector3 &p_vec) {
	return JPH::Vec3((float)p_vec.x, (float)p_vec.y, (float)p_vec.z);
}

_FORCE_INLINE_ JPH::Quat to_jolt(const Quaternion &p_quat) {
	return JPH::Quat((float)p_quat.x, (float)p_quat.y, (float)p_quat.z, (float)p_quat.w);
}

_FORCE_INLINE_ JPH::Quat to_jolt(const Basis &p_basis) {
	return to_jolt(p_basis.get_quaternion().normalized());
}

_FORCE_INLINE_ JPH::Mat44 to_jolt(const Transform3D &p_transform) {
	const Basis &b = p_transform.basis;
	const Vector3 &o = p_transform.origin;

	return JPH::Mat44(JPH::Vec4(b[0][0], b[1][0], b[2][0], 0.0f),
			JPH::Vec4(b[0][1], b[1][1], b[2][1], 0.0f), JPH::Vec4(b[0][2], b[1][2], b[2][2], 0.0f),
			JPH::Vec3(o.x, o.y, o.z));
}

_FORCE_INLINE_ JPH::Color to_jolt(const Color &p_color) {
	return JPH::Color((JPH::uint32)p_color.to_abgr32());
}

_FORCE_INLINE_ JPH::String to_jolt(const String &p_str) {
	const CharString str_utf8 = p_str.utf8();
	return JPH::String(str_utf8.get_data(), (size_t)str_utf8.length());
}

_FORCE_INLINE_ JPH::AABox to_jolt(const AABB &p_aabb) {
	return JPH::AABox(to_jolt(p_aabb.position), to_jolt(p_aabb.position + p_aabb.size));
}

_FORCE_INLINE_ JPH::Plane to_jolt(const Plane &p_plane) {
	return JPH::Plane(to_jolt(p_plane.normal), (float)-p_plane.d);
}

_FORCE_INLINE_ JPH::RVec3 to_jolt_r(const Vector3 &p_vec) {
	return JPH::RVec3(p_vec.x, p_vec.y, p_vec.z);
}

_FORCE_INLINE_ JPH::RMat44 to_jolt_r(const Transform3D &p_transform) {
	const Basis &b = p_transform.basis;
	const Vector3 &o = p_transform.origin;

	return JPH::RMat44(JPH::Vec4(b[0][0], b[1][0], b[2][0], 0.0f),
			JPH::Vec4(b[0][1], b[1][1], b[2][1], 0.0f), JPH::Vec4(b[0][2], b[1][2], b[2][2], 0.0f),
			JPH::RVec3(o.x, o.y, o.z));
}

#ifdef DEBUG_ENABLED

#endif // DEBUG_ENABLED

#endif // GODOT_MODULE
#endif // !VOLTAIRE_GAME_MODULE

#include "core/io/ip.hh"
#include "core/os/os.hh"
#include "core/string/ustring.hh"
#include "core/math/vector2.hh"
#include "core/io/ip.hh"
#include "core/string/ustring.hh"
#include "core/io/ip.hh"
#include "core/os/mutex.hh"

class NavigationMeshSourceGeometryData3D : public Resource
{
	RWLock geometry_rwlock;

	Vector<float> vertices;
	Vector<int> indices;

	AABB bounds;
	bool bounds_dirty = true;

public:
	using ProjectedObstruction = NavigationMeshSourceGeometryData2D::ProjectedObstruction;

private:
	Vector<ProjectedObstruction> _projected_obstructions;

	void _add_vertex(const Vector3& p_vec3);
	void _add_mesh(const Ref<Mesh>& p_mesh, const Transform3D& p_xform);
	void _add_faces(const PackedVector3Array& p_faces, const Transform3D& p_xform);

public:

	// kept root node transform here on the geometry data
	// if we add this transform to all exposed functions we need to break comp on all functions
	// later when navmesh changes from global transform to relative to navregion but if it stays
	// here we can just remove it and change the internal functions only
	Transform3D root_node_transform;

	void set_vertices(const Vector<float>& p_vertices);
	const Vector<float>& get_vertices() const;

	void set_indices(const Vector<int>& p_indices);
	const Vector<int>& get_indices() const;

	void append_arrays(const Vector<float>& p_vertices, const Vector<int>& p_indices);

	bool has_data();
	void clear();
	void clear_projected_obstructions();

	void add_mesh(const Ref<Mesh>& p_mesh, const Transform3D& p_xform);
	void add_faces(const PackedVector3Array& p_faces, const Transform3D& p_xform);

	void merge(const Ref<NavigationMeshSourceGeometryData3D>& p_other_geometry);

	void add_projected_obstruction(
		const Vector<Vector3>& p_vertices, float p_elevation, float p_height, bool p_carve);
	Vector<ProjectedObstruction> _get_projected_obstructions() const;

	void set_data(const Vector<float>& p_vertices, const Vector<int>& p_indices,
		Vector<ProjectedObstruction>& p_projected_obstructions);
	void get_data(Vector<float>& r_vertices, Vector<int>& r_indices,
		Vector<ProjectedObstruction>& r_projected_obstructions);

	AABB get_bounds();

	~NavigationMeshSourceGeometryData3D() { clear(); }
};

namespace NavigationEnums3D {

enum PathfindingAlgorithm {
	PATHFINDING_ALGORITHM_ASTAR = 0,
};

enum PathPostProcessing {
	PATH_POSTPROCESSING_CORRIDORFUNNEL = 0,
	PATH_POSTPROCESSING_EDGECENTERED,
	PATH_POSTPROCESSING_NONE,
};

enum PathSegmentType {
	PATH_SEGMENT_TYPE_REGION = 0,
	PATH_SEGMENT_TYPE_LINK
};

enum PathMetadataFlags {
	PATH_INCLUDE_NONE = 0,
	PATH_INCLUDE_TYPES = 1,
	PATH_INCLUDE_RIDS = 2,
	PATH_INCLUDE_OWNERS = 4,
	PATH_INCLUDE_ALL = PATH_INCLUDE_TYPES | PATH_INCLUDE_RIDS | PATH_INCLUDE_OWNERS
};

} // namespace NavigationEnums3D

namespace NavigationDefaults3D {

// Rasterization.

// To find the polygons edges the vertices are displaced in a grid where
// each cell has the following cell_size and cell_height.
constexpr float NAV_MESH_CELL_HEIGHT = 0.25f; // Must match ProjectSettings default 3D cell_height and NavigationMesh cell_height.
constexpr float NAV_MESH_CELL_SIZE = 0.25f; // Must match ProjectSettings default 3D cell_size and NavigationMesh cell_size.
constexpr float NAV_MESH_CELL_SIZE_MIN = 0.01f;
constexpr const char *const NAV_MESH_CELL_SIZE_HINT = "0.001,100,0.001,or_greater";

// Map.

constexpr float EDGE_CONNECTION_MARGIN = 0.25f;
constexpr float LINK_CONNECTION_RADIUS = 1.0f;
constexpr int path_search_max_polygons = 4096;

// Agent.

constexpr float AVOIDANCE_AGENT_HEIGHT = 1.0;
constexpr float AVOIDANCE_AGENT_RADIUS = 0.5;
constexpr float AVOIDANCE_AGENT_MAX_SPEED = 10.0;
constexpr float AVOIDANCE_AGENT_TIME_HORIZON_AGENTS = 1.0;
constexpr float AVOIDANCE_AGENT_TIME_HORIZON_OBSTACLES = 0.0;
constexpr int AVOIDANCE_AGENT_MAX_NEIGHBORS = 10;
constexpr float AVOIDANCE_AGENT_NEIGHBOR_DISTANCE = 50.0;

} // namespace NavigationDefaults3D

class NavigationPathQueryParameters3D final : public RefCounted
{
public:
	enum PathfindingAlgorithm
	{
		PATHFINDING_ALGORITHM_ASTAR = NavigationEnums3D::PATHFINDING_ALGORITHM_ASTAR,
	};

	enum PathPostProcessing
	{
		PATH_POSTPROCESSING_CORRIDORFUNNEL = NavigationEnums3D::PATH_POSTPROCESSING_CORRIDORFUNNEL,
		PATH_POSTPROCESSING_EDGECENTERED = NavigationEnums3D::PATH_POSTPROCESSING_EDGECENTERED,
		PATH_POSTPROCESSING_NONE = NavigationEnums3D::PATH_POSTPROCESSING_NONE,
	};

	enum PathMetadataFlags
	{
		PATH_METADATA_INCLUDE_NONE = NavigationEnums3D::PathMetadataFlags::PATH_INCLUDE_NONE,
		PATH_METADATA_INCLUDE_TYPES = NavigationEnums3D::PathMetadataFlags::PATH_INCLUDE_TYPES,
		PATH_METADATA_INCLUDE_RIDS = NavigationEnums3D::PathMetadataFlags::PATH_INCLUDE_RIDS,
		PATH_METADATA_INCLUDE_OWNERS = NavigationEnums3D::PathMetadataFlags::PATH_INCLUDE_OWNERS,
		PATH_METADATA_INCLUDE_ALL = NavigationEnums3D::PathMetadataFlags::PATH_INCLUDE_ALL
	};

private:
	PathfindingAlgorithm pathfinding_algorithm = PATHFINDING_ALGORITHM_ASTAR;
	PathPostProcessing path_postprocessing = PATH_POSTPROCESSING_CORRIDORFUNNEL;
	RID map;
	Vector3 start_position;
	Vector3 target_position;
	uint32_t navigation_layers = 1;
	uint32_t metadata_flags = PATH_METADATA_INCLUDE_ALL;
	bool simplify_path = false;
	real_t simplify_epsilon = 0.0;

	LocalVector<RID> _excluded_regions;
	LocalVector<RID> _included_regions;

	float path_return_max_length = 0.0;
	float path_return_max_radius = 0.0;
	int path_search_max_polygons = NavigationDefaults3D::path_search_max_polygons;
	float path_search_max_distance = 0.0;

public:
	void set_pathfinding_algorithm(const PathfindingAlgorithm p_pathfinding_algorithm);
	PathfindingAlgorithm get_pathfinding_algorithm() const;

	void set_path_postprocessing(const PathPostProcessing p_path_postprocessing);
	PathPostProcessing get_path_postprocessing() const;

	void set_map(RID p_map);
	RID get_map() const;

	void set_start_position(Vector3 p_start_position);
	Vector3 get_start_position() const;

	void set_target_position(Vector3 p_target_position);
	Vector3 get_target_position() const;

	void set_navigation_layers(uint32_t p_navigation_layers);
	uint32_t get_navigation_layers() const;

	void set_metadata_flags(uint32_t p_flags);
	uint32_t get_metadata_flags() const;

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
};

class NavigationPathQueryResult3D final : public RefCounted
{
	Vector<Vector3> path;
	Vector<int32_t> path_types;
	Vector<int64_t> path_owner_ids;
	float path_length = 0.0;

public:
	enum PathSegmentType
	{
		PATH_SEGMENT_TYPE_REGION = NavigationEnums3D::PathSegmentType::PATH_SEGMENT_TYPE_REGION,
		PATH_SEGMENT_TYPE_LINK = NavigationEnums3D::PathSegmentType::PATH_SEGMENT_TYPE_LINK,
	};

	void set_path(const Vector<Vector3>& p_path);
	const Vector<Vector3>& get_path() const;

	void set_path_types(const Vector<int32_t>& p_path_types);
	const Vector<int32_t>& get_path_types() const;

	void set_path_owner_ids(const Vector<int64_t>& p_path_owner_ids);
	const Vector<int64_t>& get_path_owner_ids() const;

	void set_path_length(float p_length);
	float get_path_length() const;

	void reset();

	void set_data(const LocalVector<Vector3>& p_path, const LocalVector<int32_t>& p_path_types,
		const LocalVector<RID>& p_path_rids, const LocalVector<int64_t>& p_path_owner_ids);
};

namespace NavigationServer3D
{
	inline BinaryMutex _thread_safe_mutex;
	enum ProcessInfo
	{
		INFO_ACTIVE_MAPS,
		INFO_REGION_COUNT,
		INFO_AGENT_COUNT,
		INFO_LINK_COUNT,
		INFO_POLYGON_COUNT,
		INFO_EDGE_COUNT,
		INFO_EDGE_MERGE_COUNT,
		INFO_EDGE_CONNECTION_COUNT,
		INFO_EDGE_FREE_COUNT,
		INFO_OBSTACLE_COUNT,
	};
	inline bool _initialized = false;
	inline bool active = true;
	inline bool debug_enabled = false;

#ifdef DEBUG_ENABLED
	inline bool debug_dirty = true;
	inline bool debug_navigation_enabled = false;
	inline bool navigation_debug_dirty = true;
	inline bool debug_avoidance_enabled = false;
	inline bool avoidance_debug_dirty = true;

	inline Color debug_navigation_edge_connection_color = Color(1.0, 0.0, 1.0, 1.0);
	inline Color debug_navigation_geometry_edge_color = Color(0.5, 1.0, 1.0, 1.0);
	inline Color debug_navigation_geometry_face_color = Color(0.5, 1.0, 1.0, 0.4);
	inline Color debug_navigation_geometry_edge_disabled_color = Color(0.5, 0.5, 0.5, 1.0);
	inline Color debug_navigation_geometry_face_disabled_color = Color(0.5, 0.5, 0.5, 0.4);
	inline Color debug_navigation_link_connection_color = Color(1.0, 0.5, 1.0, 1.0);
	inline Color debug_navigation_link_connection_disabled_color = Color(0.5, 0.5, 0.5, 1.0);
	inline Color debug_navigation_agent_path_color = Color(1.0, 0.0, 0.0, 1.0);

	inline real_t debug_navigation_agent_path_point_size = 4.0;

	inline Color debug_navigation_avoidance_agents_radius_color = Color(1.0, 1.0, 0.0, 0.25);
	inline Color debug_navigation_avoidance_obstacles_radius_color = Color(1.0, 0.5, 0.0, 0.25);

	inline Color debug_navigation_avoidance_static_obstacle_pushin_face_color =
		Color(1.0, 0.0, 0.0, 0.0);
	inline Color debug_navigation_avoidance_static_obstacle_pushout_face_color =
		Color(1.0, 1.0, 0.0, 0.5);
	inline Color debug_navigation_avoidance_static_obstacle_pushin_edge_color =
		Color(1.0, 0.0, 0.0, 1.0);
	inline Color debug_navigation_avoidance_static_obstacle_pushout_edge_color =
		Color(1.0, 1.0, 0.0, 1.0);

	inline bool debug_navigation_enable_edge_connections = true;
	inline bool debug_navigation_enable_edge_connections_xray = true;
	inline bool debug_navigation_enable_edge_lines = true;
	inline bool debug_navigation_enable_edge_lines_xray = true;
	inline bool debug_navigation_enable_geometry_face_random_color = true;
	inline bool debug_navigation_enable_link_connections = true;
	inline bool debug_navigation_enable_link_connections_xray = true;
	inline bool debug_navigation_enable_agent_paths = true;
	inline bool debug_navigation_enable_agent_paths_xray = true;

	inline bool debug_navigation_avoidance_enable_agents_radius = true;
	inline bool debug_navigation_avoidance_enable_obstacles_radius = true;
	inline bool debug_navigation_avoidance_enable_obstacles_static = true;

	inline Ref<StandardMaterial3D> debug_navigation_geometry_edge_material;
	inline Ref<StandardMaterial3D> debug_navigation_geometry_face_material;
	inline Ref<StandardMaterial3D> debug_navigation_geometry_edge_disabled_material;
	inline Ref<StandardMaterial3D> debug_navigation_geometry_face_disabled_material;
	inline Ref<StandardMaterial3D> debug_navigation_edge_connections_material;
	inline Ref<StandardMaterial3D> debug_navigation_link_connections_material;
	inline Ref<StandardMaterial3D> debug_navigation_link_connections_disabled_material;
	inline Ref<StandardMaterial3D> debug_navigation_avoidance_agents_radius_material;
	inline Ref<StandardMaterial3D> debug_navigation_avoidance_obstacles_radius_material;

	inline Ref<StandardMaterial3D> debug_navigation_avoidance_static_obstacle_pushin_face_material;
	inline Ref<StandardMaterial3D> debug_navigation_avoidance_static_obstacle_pushout_face_material;
	inline Ref<StandardMaterial3D> debug_navigation_avoidance_static_obstacle_pushin_edge_material;
	inline Ref<StandardMaterial3D> debug_navigation_avoidance_static_obstacle_pushout_edge_material;

	inline Ref<StandardMaterial3D> debug_navigation_agent_path_line_material;
	inline Ref<StandardMaterial3D> debug_navigation_agent_path_point_material;
#endif // DEBUG_ENABLED

	/* SERVER LIFECYCLE */

	void initialize();
	void finalize();

	inline bool is_initialized() { return _initialized; }

	void set_active(bool p_active);
	void sync();
	void process(double p_delta_time);
	void physics_process(double p_delta_time);
	void free_rid(RID p_rid);

	int get_process_info(ProcessInfo p_info);

	/* MAP API */

	RID map_create();
	void map_set_active(RID p_map, bool p_active);
	bool map_is_active(RID p_map);

	void map_set_up(RID p_map, Vector3 p_up);
	Vector3 map_get_up(RID p_map);

	void map_set_cell_size(RID p_map, real_t p_cell_size);
	real_t map_get_cell_size(RID p_map);

	void map_set_cell_height(RID p_map, real_t p_height);
	real_t map_get_cell_height(RID p_map);

	void map_set_merge_rasterizer_cell_scale(RID p_map, float p_value);
	float map_get_merge_rasterizer_cell_scale(RID p_map);

	void map_set_use_edge_connections(RID p_map, bool p_enabled);
	bool map_get_use_edge_connections(RID p_map);

	void map_set_edge_connection_margin(RID p_map, real_t p_connection_margin);
	real_t map_get_edge_connection_margin(RID p_map);

	void map_set_link_connection_radius(RID p_map, real_t p_connection_radius);
	real_t map_get_link_connection_radius(RID p_map);

	Vector<Vector3> map_get_path(RID p_map, Vector3 p_origin, Vector3 p_destination,
		bool p_optimize, uint32_t p_navigation_layers = 1);

	Vector3 map_get_closest_point_to_segment(
		RID p_map, const Vector3& p_from, const Vector3& p_to, const bool p_use_collision = false);
	Vector3 map_get_closest_point(RID p_map, const Vector3& p_point);
	Vector3 map_get_closest_point_normal(RID p_map, const Vector3& p_point);
	RID map_get_closest_point_owner(RID p_map, const Vector3& p_point);

	void map_force_update(RID p_map);
	uint32_t map_get_iteration_id(RID p_map);

	void map_set_use_async_iterations(RID p_map, bool p_enabled);
	bool map_get_use_async_iterations(RID p_map);

	Vector3 map_get_random_point(RID p_map, uint32_t p_navigation_layers, bool p_uniformly);

	/* REGION API */

	RID region_create();
	uint32_t region_get_iteration_id(RID p_region);

	void region_set_use_async_iterations(RID p_region, bool p_enabled);
	bool region_get_use_async_iterations(RID p_region);

	void region_set_enabled(RID p_region, bool p_enabled);
	bool region_get_enabled(RID p_region);

	void region_set_use_edge_connections(RID p_region, bool p_enabled);
	bool region_get_use_edge_connections(RID p_region);

	void region_set_enter_cost(RID p_region, real_t p_enter_cost);
	real_t region_get_enter_cost(RID p_region);

	void region_set_travel_cost(RID p_region, real_t p_travel_cost);
	real_t region_get_travel_cost(RID p_region);

	bool region_owns_point(RID p_region, const Vector3& p_point);

	void region_set_map(RID p_region, RID p_map);
	RID region_get_map(RID p_region);

	void region_set_navigation_layers(RID p_region, uint32_t p_navigation_layers);
	uint32_t region_get_navigation_layers(RID p_region);

	void region_set_transform(RID p_region, Transform3D p_transform);
	Transform3D region_get_transform(RID p_region);

	void region_set_navigation_mesh(RID p_region, Ref<NavigationMesh> p_navigation_mesh);

	int region_get_connections_count(RID p_region);
	Vector3 region_get_connection_pathway_start(RID p_region, int p_connection_id);
	Vector3 region_get_connection_pathway_end(RID p_region, int p_connection_id);

	Vector3 region_get_closest_point_to_segment(
		RID p_region, const Vector3& p_from, const Vector3& p_to, bool p_use_collision = false);
	Vector3 region_get_closest_point(RID p_region, const Vector3& p_point);
	Vector3 region_get_closest_point_normal(RID p_region, const Vector3& p_point);
	Vector3 region_get_random_point(
		RID p_region, uint32_t p_navigation_layers, bool p_uniformly);

	AABB region_get_bounds(RID p_region);

	/* LINK API */

	RID link_create();
	uint32_t link_get_iteration_id(RID p_link);

	void link_set_map(RID p_link, RID p_map);
	RID link_get_map(RID p_link);

	void link_set_enabled(RID p_link, bool p_enabled);
	bool link_get_enabled(RID p_link);

	void link_set_bidirectional(RID p_link, bool p_bidirectional);
	bool link_is_bidirectional(RID p_link);

	void link_set_navigation_layers(RID p_link, uint32_t p_navigation_layers);
	uint32_t link_get_navigation_layers(RID p_link);

	void link_set_start_position(RID p_link, Vector3 p_position);
	Vector3 link_get_start_position(RID p_link);

	void link_set_end_position(RID p_link, Vector3 p_position);
	Vector3 link_get_end_position(RID p_link);

	void link_set_enter_cost(RID p_link, real_t p_enter_cost);
	real_t link_get_enter_cost(RID p_link);

	void link_set_travel_cost(RID p_link, real_t p_travel_cost);
	real_t link_get_travel_cost(RID p_link);

	/* AGENT API */

	RID agent_create();

	void agent_set_map(RID p_agent, RID p_map);
	RID agent_get_map(RID p_agent);

	void agent_set_paused(RID p_agent, bool p_paused);
	bool agent_get_paused(RID p_agent);

	void agent_set_avoidance_enabled(RID p_agent, bool p_enabled);
	bool agent_get_avoidance_enabled(RID p_agent);

	void agent_set_use_3d_avoidance(RID p_agent, bool p_enabled);
	bool agent_get_use_3d_avoidance(RID p_agent);

	void agent_set_neighbor_distance(RID p_agent, real_t p_distance);
	real_t agent_get_neighbor_distance(RID p_agent);

	void agent_set_max_neighbors(RID p_agent, int p_count);
	int agent_get_max_neighbors(RID p_agent);

	void agent_set_time_horizon_agents(RID p_agent, real_t p_time_horizon);
	real_t agent_get_time_horizon_agents(RID p_agent);

	void agent_set_time_horizon_obstacles(RID p_agent, real_t p_time_horizon);
	real_t agent_get_time_horizon_obstacles(RID p_agent);

	void agent_set_radius(RID p_agent, real_t p_radius);
	real_t agent_get_radius(RID p_agent);

	void agent_set_height(RID p_agent, real_t p_height);
	real_t agent_get_height(RID p_agent);

	void agent_set_max_speed(RID p_agent, real_t p_max_speed);
	real_t agent_get_max_speed(RID p_agent);

	void agent_set_velocity_forced(RID p_agent, Vector3 p_velocity);
	void agent_set_velocity(RID p_agent, Vector3 p_velocity);
	Vector3 agent_get_velocity(RID p_agent);

	void agent_set_position(RID p_agent, Vector3 p_position);
	Vector3 agent_get_position(RID p_agent);

	bool agent_is_map_changed(RID p_agent);
	bool agent_has_avoidance_callback(RID p_agent);

	void agent_set_avoidance_layers(RID p_agent, uint32_t p_layers);
	uint32_t agent_get_avoidance_layers(RID p_agent);

	void agent_set_avoidance_mask(RID p_agent, uint32_t p_mask);
	uint32_t agent_get_avoidance_mask(RID p_agent);

	void agent_set_avoidance_priority(RID p_agent, real_t p_priority);
	real_t agent_get_avoidance_priority(RID p_agent);

	/* OBSTACLE API */

	RID obstacle_create();

	void obstacle_set_map(RID p_obstacle, RID p_map);
	RID obstacle_get_map(RID p_obstacle);

	void obstacle_set_paused(RID p_obstacle, bool p_paused);
	bool obstacle_get_paused(RID p_obstacle);

	void obstacle_set_avoidance_enabled(RID p_obstacle, bool p_enabled);
	bool obstacle_get_avoidance_enabled(RID p_obstacle);

	void obstacle_set_use_3d_avoidance(RID p_obstacle, bool p_enabled);
	bool obstacle_get_use_3d_avoidance(RID p_obstacle);

	void obstacle_set_radius(RID p_obstacle, real_t p_radius);
	real_t obstacle_get_radius(RID p_obstacle);

	void obstacle_set_height(RID p_obstacle, real_t p_height);
	real_t obstacle_get_height(RID p_obstacle);

	void obstacle_set_velocity(RID p_obstacle, Vector3 p_velocity);
	Vector3 obstacle_get_velocity(RID p_obstacle);

	void obstacle_set_position(RID p_obstacle, Vector3 p_position);
	Vector3 obstacle_get_position(RID p_obstacle);

	void obstacle_set_vertices(RID p_obstacle, const Vector<Vector3>& p_vertices);
	Vector<Vector3> obstacle_get_vertices(RID p_obstacle);

	void obstacle_set_avoidance_layers(RID p_obstacle, uint32_t p_layers);
	uint32_t obstacle_get_avoidance_layers(RID p_obstacle);

	/* PATH QUERY & UTILITIES */

	void query_path(const Ref<NavigationPathQueryParameters3D>& p_query_parameters,
		Ref<NavigationPathQueryResult3D> p_query_result);
	Vector<Vector3> simplify_path(const Vector<Vector3>& p_path, real_t p_epsilon);

	/* DEBUG API */

	void set_debug_enabled(bool p_enabled);
	bool get_debug_enabled();

#ifdef DEBUG_ENABLED
	void set_debug_navigation_enabled(bool p_enabled);
	bool get_debug_navigation_enabled();

	void set_debug_avoidance_enabled(bool p_enabled);
	bool get_debug_avoidance_enabled();

	void set_debug_navigation_edge_connection_color(const Color& p_color);
	Color get_debug_navigation_edge_connection_color();

	void set_debug_navigation_geometry_edge_color(const Color& p_color);
	Color get_debug_navigation_geometry_edge_color();

	void set_debug_navigation_geometry_face_color(const Color& p_color);
	Color get_debug_navigation_geometry_face_color();

	void set_debug_navigation_geometry_edge_disabled_color(const Color& p_color);
	Color get_debug_navigation_geometry_edge_disabled_color();

	void set_debug_navigation_geometry_face_disabled_color(const Color& p_color);
	Color get_debug_navigation_geometry_face_disabled_color();

	void set_debug_navigation_link_connection_color(const Color& p_color);
	Color get_debug_navigation_link_connection_color();

	void set_debug_navigation_link_connection_disabled_color(const Color& p_color);
	Color get_debug_navigation_link_connection_disabled_color();

	void set_debug_navigation_agent_path_color(const Color& p_color);
	Color get_debug_navigation_agent_path_color();

	void set_debug_navigation_avoidance_agents_radius_color(const Color& p_color);
	Color get_debug_navigation_avoidance_agents_radius_color();

	void set_debug_navigation_avoidance_obstacles_radius_color(const Color& p_color);
	Color get_debug_navigation_avoidance_obstacles_radius_color();

	void set_debug_navigation_avoidance_static_obstacle_pushin_face_color(
		const Color& p_color);
	Color get_debug_navigation_avoidance_static_obstacle_pushin_face_color();

	void set_debug_navigation_avoidance_static_obstacle_pushout_face_color(
		const Color& p_color);
	Color get_debug_navigation_avoidance_static_obstacle_pushout_face_color();

	void set_debug_navigation_avoidance_static_obstacle_pushin_edge_color(
		const Color& p_color);
	Color get_debug_navigation_avoidance_static_obstacle_pushin_edge_color();

	void set_debug_navigation_avoidance_static_obstacle_pushout_edge_color(
		const Color& p_color);
	Color get_debug_navigation_avoidance_static_obstacle_pushout_edge_color();

	void set_debug_navigation_enable_edge_connections(bool p_value);
	bool get_debug_navigation_enable_edge_connections();

	void set_debug_navigation_enable_edge_connections_xray(bool p_value);
	bool get_debug_navigation_enable_edge_connections_xray();

	void set_debug_navigation_enable_edge_lines(bool p_value);
	bool get_debug_navigation_enable_edge_lines();

	void set_debug_navigation_enable_edge_lines_xray(bool p_value);
	bool get_debug_navigation_enable_edge_lines_xray();

	void set_debug_navigation_enable_geometry_face_random_color(bool p_value);
	bool get_debug_navigation_enable_geometry_face_random_color();

	void set_debug_navigation_enable_link_connections(bool p_value);
	bool get_debug_navigation_enable_link_connections();

	void set_debug_navigation_enable_link_connections_xray(bool p_value);
	bool get_debug_navigation_enable_link_connections_xray();

	void set_debug_navigation_enable_agent_paths(bool p_value);
	bool get_debug_navigation_enable_agent_paths();

	void set_debug_navigation_enable_agent_paths_xray(bool p_value);
	bool get_debug_navigation_enable_agent_paths_xray();

	void set_debug_navigation_agent_path_point_size(real_t p_point_size);
	real_t get_debug_navigation_agent_path_point_size();

	void set_debug_navigation_avoidance_enable_agents_radius(bool p_value);
	bool get_debug_navigation_avoidance_enable_agents_radius();

	void set_debug_navigation_avoidance_enable_obstacles_radius(bool p_value);
	bool get_debug_navigation_avoidance_enable_obstacles_radius();

	void set_debug_navigation_avoidance_enable_obstacles_static(bool p_value);
	bool get_debug_navigation_avoidance_enable_obstacles_static();

	Ref<StandardMaterial3D> get_debug_navigation_geometry_face_material();
	Ref<StandardMaterial3D> get_debug_navigation_geometry_edge_material();
	Ref<StandardMaterial3D> get_debug_navigation_geometry_face_disabled_material();
	Ref<StandardMaterial3D> get_debug_navigation_geometry_edge_disabled_material();
	Ref<StandardMaterial3D> get_debug_navigation_edge_connections_material();
	Ref<StandardMaterial3D> get_debug_navigation_link_connections_material();
	Ref<StandardMaterial3D> get_debug_navigation_link_connections_disabled_material();

	Ref<StandardMaterial3D> get_debug_navigation_agent_path_line_material();
	Ref<StandardMaterial3D> get_debug_navigation_agent_path_point_material();

	Ref<StandardMaterial3D> get_debug_navigation_avoidance_agents_radius_material();
	Ref<StandardMaterial3D> get_debug_navigation_avoidance_obstacles_radius_material();

	Ref<StandardMaterial3D>
	get_debug_navigation_avoidance_static_obstacle_pushin_face_material();
	Ref<StandardMaterial3D>
	get_debug_navigation_avoidance_static_obstacle_pushout_face_material();
	Ref<StandardMaterial3D>
	get_debug_navigation_avoidance_static_obstacle_pushin_edge_material();
	Ref<StandardMaterial3D>
	get_debug_navigation_avoidance_static_obstacle_pushout_edge_material();
#endif // DEBUG_ENABLED

	/* LIFECYCLE DISALLOWANCE */
} // namespace NavigationServer3D

class NavigationMeshSourceGeometryData3D;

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

class TriangleMesh;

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

#include "core/io/net_socket.hh"
#include "core/io/ip.hh"

class Image;



class LightmapRaycaster : public RefCounted
{
public:
	struct EmbreeState;

private:
	EmbreeState* embree_state = nullptr;

public:
	// Compatible with embree4 rays.
	struct alignas(16) Ray
	{
		const static unsigned int INVALID_GEOMETRY_ID = ((unsigned int)-1); // from rtcore_common.h

		/*! Default construction does nothing. */
		_FORCE_INLINE_ Ray() : geomID(INVALID_GEOMETRY_ID) {}

		/*! Constructs a ray from origin, direction, and ray segment. Near
		 *  has to be smaller than far. */
		_FORCE_INLINE_ Ray(const Vector3& p_org, const Vector3& p_dir, float p_tnear = 0.0f,
			float p_tfar = Math::INF)
			: org(p_org), tnear(p_tnear), dir(p_dir), time(0.0f), tfar(p_tfar), mask(-1), u(0.0),
			  v(0.0), primID(INVALID_GEOMETRY_ID), geomID(INVALID_GEOMETRY_ID),
			  instID(INVALID_GEOMETRY_ID)
		{
		}

		/*! Tests if we hit something. */
		_FORCE_INLINE_ explicit operator bool() const { return geomID != INVALID_GEOMETRY_ID; }

	public:
		Vector3 org;		//!< Ray origin + tnear
		float tnear;		//!< Start of ray segment
		Vector3 dir;		//!< Ray direction + tfar
		float time;			//!< Time of this ray for motion blur.
		float tfar;			//!< End of ray segment
		unsigned int mask;	//!< used to mask out objects during traversal
		unsigned int id;	//!< ray ID
		unsigned int flags; //!< ray flags

		Vector3 normal;		 //!< Not normalized geometry normal
		float u;			 //!< Barycentric u coordinate of hit
		float v;			 //!< Barycentric v coordinate of hit
		unsigned int primID; //!< primitive ID
		unsigned int geomID; //!< geometry ID
		unsigned int instID; //!< instance ID
	};

	bool intersect(Ray& p_ray);
	void intersect(Vector<Ray>& r_rays);

	void add_mesh(const Vector<Vector3>& p_vertices, const Vector<Vector3>& p_normals,
		const Vector<Vector2>& p_uv2s, unsigned int p_id);
	void set_mesh_alpha_texture(Ref<Image> p_alpha_texture, unsigned int p_id);
	void commit();

	void set_mesh_filter(const HashSet<int>& p_mesh_ids);
	void clear_mesh_filter();

	static Ref<LightmapRaycaster> create();

	LightmapRaycaster();
	~LightmapRaycaster();
};

class Lightmapper : public RefCounted
{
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
class NavigationMesh;
class NavigationMeshSourceGeometryData3D;
#endif // NAVIGATION_3D_DISABLED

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

struct Vector2;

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

#include "core/io/ip.hh"

class VelocityTracker3D : public RefCounted
{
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

#include "core/string/ustring.hh"

#ifndef PHYSICS_3D_DISABLED
class Area3D;
#endif // PHYSICS_3D_DISABLED
struct AudioFrame;
class AudioStream;
class AudioStreamPlayback;
class AudioStreamPlayerInternal;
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

#ifndef DISABLE_DEPRECATED
	bool _is_autoplay_enabled_bind_compat_86907();
	static void _bind_compatibility_methods();
#endif // DISABLE_DEPRECATED

public:
	void set_stream(Ref<AudioStream> p_stream);
	Ref<AudioStream> get_stream() const;

	void set_volume_db(float p_volume);
	float get_volume_db() const;

	void set_volume_linear(float p_volume);
	float get_volume_linear() const;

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

#include "core/io/ip.hh"

#include "core/io/ip.hh"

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

class Skeleton3D;

class SkinReference : public RefCounted
{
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

#ifndef DISABLE_DEPRECATED
	void _add_bone_bind_compat_88791(const String& p_name);

	static void _bind_compatibility_methods();
#endif // DISABLE_DEPRECATED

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

class SkeletonModifier3D : public Node3D
{
	void rebind();

public:
	// For the case to indicate bone axis on basis without custom vector.
	enum BoneAxis
	{
		BONE_AXIS_PLUS_X,
		BONE_AXIS_MINUS_X,
		BONE_AXIS_PLUS_Y,
		BONE_AXIS_MINUS_Y,
		BONE_AXIS_PLUS_Z,
		BONE_AXIS_MINUS_Z,
	};

	static String get_hint_bone_axis() { return "+X,-X,+Y,-Y,+Z,-Z"; }

	// For the case to indicate Head-Tail of the bone.
	enum BoneDirection
	{
		BONE_DIRECTION_PLUS_X,
		BONE_DIRECTION_MINUS_X,
		BONE_DIRECTION_PLUS_Y,
		BONE_DIRECTION_MINUS_Y,
		BONE_DIRECTION_PLUS_Z,
		BONE_DIRECTION_MINUS_Z,
		BONE_DIRECTION_FROM_PARENT,
	};

	static String get_hint_bone_direction() { return "+X,-X,+Y,-Y,+Z,-Z,FromParent"; }

	// For the case to define secondary axis of the bone local space.
	enum SecondaryDirection
	{
		SECONDARY_DIRECTION_NONE,
		SECONDARY_DIRECTION_PLUS_X,
		SECONDARY_DIRECTION_MINUS_X,
		SECONDARY_DIRECTION_PLUS_Y,
		SECONDARY_DIRECTION_MINUS_Y,
		SECONDARY_DIRECTION_PLUS_Z,
		SECONDARY_DIRECTION_MINUS_Z,
		SECONDARY_DIRECTION_CUSTOM,
	};

	static String get_hint_secondary_direction() { return "None,+X,-X,+Y,-Y,+Z,-Z,Custom"; }

	// For the case to define rotation direction without identification plus/minus.
	enum RotationAxis
	{
		ROTATION_AXIS_X,
		ROTATION_AXIS_Y,
		ROTATION_AXIS_Z,
		ROTATION_AXIS_ALL,
		ROTATION_AXIS_CUSTOM,
	};

	static String get_hint_rotation_axis() { return "X,Y,Z,All,Custom"; }

protected:
	bool active = true;
	real_t influence = 1.0;

	void _update_skeleton_path();

	virtual void _skeleton_changed(Skeleton3D* p_old, Skeleton3D* p_new);
	virtual void _validate_bone_names();

	virtual void _set_active(bool p_active);
	virtual void _process_modification(double p_delta);
	bool should_check_node_path();

public:
	virtual PackedStringArray get_configuration_warnings() const override;

	Skeleton3D* get_skeleton() const;

	virtual bool has_process() const
	{
		return false;
	} // Return true if modifier needs to modify bone pose without external animation such as
	  // physics, jiggle and etc.

	bool is_active() const;
	void set_influence(real_t p_influence);
	real_t get_influence() const;

	void process_modification(double p_delta);

	// Utility APIs.
	static Vector3 get_vector_from_bone_axis(BoneAxis p_axis);
	static Vector3 get_vector_from_axis(Vector3::Axis p_axis);
	static Vector3::Axis get_axis_from_bone_axis(BoneAxis p_axis);

	// 3D math.
	static Vector3 limit_length(
		const Vector3& p_origin, const Vector3& p_destination, float p_length);
	static Quaternion get_local_pose_rotation(
		Skeleton3D* p_skeleton, int p_bone, const Quaternion& p_global_pose_rotation);
	static Quaternion get_from_to_rotation(
		const Vector3& p_from, const Vector3& p_to, const Quaternion& p_prev_rot);
	static Quaternion get_from_to_rotation_by_axis(
		const Vector3& p_from, const Vector3& p_to, const Vector3& p_axis);
	static Quaternion get_swing(const Quaternion& p_rotation, const Vector3& p_axis);
	static Vector3 snap_vector_to_plane(const Vector3& p_plane_normal, const Vector3& p_vector);
	static double symmetrize_angle(double p_angle);
	static double get_roll_angle(const Quaternion& p_rotation, const Vector3& p_roll_axis);
	static Vector3 get_projected_normal(
		const Vector3& p_a, const Vector3& p_b, const Vector3& p_point);

#ifdef TOOLS_ENABLED
	virtual bool is_processed_on_saving() const { return false; }
#endif

	using BoneJoint = Pair<String, int>;

	SkeletonModifier3D();
};

class BoneConstraint3D : public SkeletonModifier3D {
public:
	enum ConstraintType {
		CONSTRAINT_AIM,
		CONSTRAINT_CONVERT_TRANSFORM,
		CONSTRAINT_COPY_TRANSFORM,
		CONSTRAINT_BONE_TARGET,
		CONSTRAINT_LIMIT_ANGULAR_VELOCITY,
		CONSTRAINT_TWIST_DISPERSER,

		TYPE_AIM = CONSTRAINT_AIM,
		TYPE_CONVERT_TRANSFORM = CONSTRAINT_CONVERT_TRANSFORM,
		TYPE_COPY_TRANSFORM = CONSTRAINT_COPY_TRANSFORM,
		TYPE_BONE_TARGET = CONSTRAINT_BONE_TARGET,
		TYPE_LIMIT_ANGULAR_VELOCITY = CONSTRAINT_LIMIT_ANGULAR_VELOCITY,
		TYPE_TWIST_DISPERSER = CONSTRAINT_TWIST_DISPERSER,
	};

	enum ReferenceType {
		REFERENCE_TYPE_BONE,
		REFERENCE_TYPE_NODE,
	};

	enum TransformMode {
		TRANSFORM_MODE_POSITION,
		TRANSFORM_MODE_ROTATION,
		TRANSFORM_MODE_SCALE,
	};

	enum TransformFlag {
		TRANSFORM_FLAG_POSITION = 1,
		TRANSFORM_FLAG_ROTATION = 2,
		TRANSFORM_FLAG_SCALE = 4,
		TRANSFORM_FLAG_ALL = TRANSFORM_FLAG_POSITION | TRANSFORM_FLAG_ROTATION | TRANSFORM_FLAG_SCALE,
	};

	enum AxisFlag {
		AXIS_FLAG_X = 1,
		AXIS_FLAG_Y = 2,
		AXIS_FLAG_Z = 4,
		AXIS_FLAG_ALL = AXIS_FLAG_X | AXIS_FLAG_Y | AXIS_FLAG_Z,
	};

	enum DisperseMode {
		DISPERSE_MODE_EVEN,
		DISPERSE_MODE_WEIGHTED,
		DISPERSE_MODE_CUSTOM,
	};

	using DisperseJointSetting = Pair<BoneJoint, Pair<Pair<double, double>, Vector3>>;

	typedef Pair<int, Quaternion> BoneRot;

	using ConstraintSetting = std::tuple<float, String, int, ReferenceType, String, int, NodePath, bool, bool, BoneAxis, bool, Vector3::Axis, bool, TransformMode, Vector3::Axis, float, float, TransformMode, Vector3::Axis, float, float, uint32_t, uint32_t, uint32_t, BoneJoint, BoneJoint, bool, DisperseMode, bool, Quaternion, LocalVector<DisperseJointSetting>, bool, BoneDirection, float, Ref<Curve>>;
	static inline ConstraintSetting make_constraint_setting() {
		return ConstraintSetting(1.0f, String(), -1, REFERENCE_TYPE_BONE, String(), -1, NodePath(), true, false, BONE_AXIS_PLUS_Y, false, Vector3::AXIS_X, true, TRANSFORM_MODE_POSITION, Vector3::AXIS_X, 0.0f, 0.0f, TRANSFORM_MODE_POSITION, Vector3::AXIS_X, 0.0f, 0.0f, TRANSFORM_FLAG_ALL, AXIS_FLAG_ALL, 0, BoneJoint(String(), -1), BoneJoint(String(), -1), false, DISPERSE_MODE_EVEN, true, Quaternion(), LocalVector<DisperseJointSetting>(), false, BONE_DIRECTION_FROM_PARENT, 0.5f, Ref<Curve>());
	}
	static inline bool _cs_is_relative_effective(const ConstraintSetting &p_s, ConstraintType p_type) {
		if (p_type != CONSTRAINT_AIM && std::get<3>(p_s) == REFERENCE_TYPE_NODE) {
			return false;
		}
		return std::get<7>(p_s);
	}

protected:
	ConstraintType constraint_type = CONSTRAINT_COPY_TRANSFORM;
	LocalVector<ConstraintSetting> settings;

	// BoneTarget state.
	String target_bone_name;
	int target_bone = -1;

	// LimitAngularVelocity state.
	bool exclude = false;
	double max_angular_velocity = Math::TAU;
	LocalVector<BoneJoint> velocity_joints;
	LocalVector<BoneRot> velocity_bones;
	bool velocity_joints_dirty = false;
	bool velocity_init_needed = true;

	// TwistDisperser state.
	bool mutable_bone_axes = true;

	void _notification(int p_what);
	VOLTAIRE_NOTIFICATION(BoneConstraint3D, SkeletonModifier3D)
	virtual PackedStringArray get_configuration_warnings() const override;
	virtual void _set_active(bool p_active) override;
	virtual void _skeleton_changed(Skeleton3D *p_old, Skeleton3D *p_new) override;
	virtual void _validate_bone_names() override;
	virtual void _process_modification(double p_delta) override;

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

public:
	BoneConstraint3D(ConstraintType p_type = CONSTRAINT_COPY_TRANSFORM);
	~BoneConstraint3D();

	void set_constraint_type(ConstraintType p_type);
	ConstraintType get_constraint_type() const { return constraint_type; }

#ifdef TOOLS_ENABLED
	virtual bool is_processed_on_saving() const override { return constraint_type == CONSTRAINT_BONE_TARGET; }
#endif // TOOLS_ENABLED

	virtual bool has_process() const override { return constraint_type == CONSTRAINT_LIMIT_ANGULAR_VELOCITY; }

	void set_setting_count(int p_count);
	int get_setting_count() const;
	void clear_settings();

	// Common setting properties.
	void set_amount(int p_index, float p_amount);
	float get_amount(int p_index) const;

	void set_apply_bone_name(int p_index, const String &p_name);
	String get_apply_bone_name(int p_index) const;
	void set_apply_bone(int p_index, int p_bone);
	int get_apply_bone(int p_index) const;

	void set_reference_type(int p_index, ReferenceType p_type);
	ReferenceType get_reference_type(int p_index) const;

	void set_reference_bone_name(int p_index, const String &p_name);
	String get_reference_bone_name(int p_index) const;
	void set_reference_bone(int p_index, int p_bone);
	int get_reference_bone(int p_index) const;

	void set_reference_node(int p_index, const NodePath &p_node);
	NodePath get_reference_node(int p_index) const;

	void set_relative(int p_index, bool p_enabled);
	bool is_relative(int p_index) const;
	void set_additive(int p_index, bool p_enabled);
	bool is_additive(int p_index) const;

	// Aim properties.
	void set_forward_axis(int p_index, BoneAxis p_axis);
	BoneAxis get_forward_axis(int p_index) const;
	void set_use_euler(int p_index, bool p_enabled);
	bool is_using_euler(int p_index) const;
	void set_primary_rotation_axis(int p_index, Vector3::Axis p_axis);
	Vector3::Axis get_primary_rotation_axis(int p_index) const;
	void set_use_secondary_rotation(int p_index, bool p_enabled);
	bool is_using_secondary_rotation(int p_index) const;

	// Convert Transform properties.
	void set_apply_transform_mode(int p_index, TransformMode p_transform_mode);
	TransformMode get_apply_transform_mode(int p_index) const;
	void set_apply_axis(int p_index, Vector3::Axis p_axis);
	Vector3::Axis get_apply_axis(int p_index) const;
	void set_apply_range_min(int p_index, float p_range_min);
	float get_apply_range_min(int p_index) const;
	void set_apply_range_max(int p_index, float p_range_max);
	float get_apply_range_max(int p_index) const;

	void set_reference_transform_mode(int p_index, TransformMode p_transform_mode);
	TransformMode get_reference_transform_mode(int p_index) const;
	void set_reference_axis(int p_index, Vector3::Axis p_axis);
	Vector3::Axis get_reference_axis(int p_index) const;
	void set_reference_range_min(int p_index, float p_range_min);
	float get_reference_range_min(int p_index) const;
	void set_reference_range_max(int p_index, float p_range_max);
	float get_reference_range_max(int p_index) const;

	// Copy Transform properties.
	void set_copy_flags(int p_index, uint32_t p_copy_flags);
	uint32_t get_copy_flags(int p_index) const;
	void set_copy_position(int p_index, bool p_enabled);
	bool is_position_copying(int p_index) const;
	void set_copy_rotation(int p_index, bool p_enabled);
	bool is_rotation_copying(int p_index) const;
	void set_copy_scale(int p_index, bool p_enabled);
	bool is_scale_copying(int p_index) const;

	void set_axis_flags(int p_index, uint32_t p_axis_flags);
	uint32_t get_axis_flags(int p_index) const;
	void set_axis_x_enabled(int p_index, bool p_enabled);
	bool is_axis_x_enabled(int p_index) const;
	void set_axis_y_enabled(int p_index, bool p_enabled);
	bool is_axis_y_enabled(int p_index) const;
	void set_axis_z_enabled(int p_index, bool p_enabled);
	bool is_axis_z_enabled(int p_index) const;

	void set_invert_flags(int p_index, uint32_t p_axis_flags);
	uint32_t get_invert_flags(int p_index) const;
	void set_axis_x_inverted(int p_index, bool p_enabled);
	bool is_axis_x_inverted(int p_index) const;
	void set_axis_y_inverted(int p_index, bool p_enabled);
	bool is_axis_y_inverted(int p_index) const;
	void set_axis_z_inverted(int p_index, bool p_enabled);
	bool is_axis_z_inverted(int p_index) const;

	// BoneTarget properties (CONSTRAINT_BONE_TARGET / TYPE_BONE_TARGET).
	void set_bone_name(const String &p_bone_name);
	String get_bone_name() const;
	void set_bone(int p_bone);
	int get_bone() const;

	// Chain root/end properties (shared by LIMIT_ANGULAR_VELOCITY and TWIST_DISPERSER).
	void set_root_bone_name(int p_index, const String &p_bone_name);
	String get_root_bone_name(int p_index) const;
	void set_root_bone(int p_index, int p_bone);
	int get_root_bone(int p_index) const;

	void set_end_bone_name(int p_index, const String &p_bone_name);
	String get_end_bone_name(int p_index) const;
	void set_end_bone(int p_index, int p_bone);
	int get_end_bone(int p_index) const;

	// LimitAngularVelocity properties (CONSTRAINT_LIMIT_ANGULAR_VELOCITY / TYPE_LIMIT_ANGULAR_VELOCITY).
	void set_chain_count(int p_count);
	int get_chain_count() const;
	void clear_chains();
	String get_joint_bone_name(int p_index) const;
	int get_joint_bone(int p_index) const;
	int get_velocity_joint_count() const;
	void set_max_angular_velocity(double p_angular_velocity);
	double get_max_angular_velocity() const;
	void set_exclude(bool p_exclude);
	bool is_exclude() const;
	void reset();

	// TwistDisperser properties (CONSTRAINT_TWIST_DISPERSER / TYPE_TWIST_DISPERSER).
	void set_mutable_bone_axes(bool p_enabled);
	bool are_bone_axes_mutable() const;
	void set_extend_end_bone(int p_index, bool p_enabled);
	bool is_end_bone_extended(int p_index) const;
	void set_end_bone_direction(int p_index, BoneDirection p_bone_direction);
	BoneDirection get_end_bone_direction(int p_index) const;
	void set_twist_from_rest(int p_index, bool p_enabled);
	bool is_twist_from_rest(int p_index) const;
	void set_twist_from(int p_index, const Quaternion &p_from);
	Quaternion get_twist_from(int p_index) const;
	void set_disperse_mode(int p_index, DisperseMode p_disperse_mode);
	DisperseMode get_disperse_mode(int p_index) const;
	void set_weight_position(int p_index, float p_position);
	float get_weight_position(int p_index) const;
	void set_damping_curve(int p_index, const Ref<Curve> &p_damping_curve);
	Ref<Curve> get_damping_curve(int p_index) const;
	String get_joint_bone_name(int p_index, int p_joint) const;
	int get_joint_bone(int p_index, int p_joint) const;
	void set_joint_twist_amount(int p_index, int p_joint, float p_amount);
	float get_joint_twist_amount(int p_index, int p_joint) const;
	void set_joint_count(int p_index, int p_count);
	int get_joint_count(int p_index) const;
};

#include "core/io/ip.hh"

#ifdef TOOLS_ENABLED

#endif // TOOLS_ENABLED


#include "core/string/ustring.hh"
#include "core/io/ip.hh"

// Plain non-virtual composed component for 3D collision state (shared by PhysicsBody3D and Area3D).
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
class PhysicalBoneSimulator3D;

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

class PhysicalBoneSimulator3D : public SkeletonModifier3D {
	bool simulating = false;



protected:
	virtual void _set_active(bool p_active) override;
	void _bone_pose_updated(Skeleton3D *skeleton, int p_bone_id);
	virtual void _skeleton_changed(Skeleton3D *p_old, Skeleton3D *p_new) override;

public:
#ifndef DISABLE_DEPRECATED
	bool is_compat = false;
#endif // _DISABLE_DEPRECATED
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
	PhysicalBoneSimulator3D() { node_type_flags |= NODE_FLAG_PHYSICAL_BONE_3D; }
};

inline PhysicalBoneSimulator3D* node_as_physical_bone_simulator_3d(Node* p_node) { return (p_node && (p_node->node_type_flags & Node::NODE_FLAG_PHYSICAL_BONE_3D)) ? static_cast<PhysicalBoneSimulator3D*>(p_node) : nullptr; }
inline const PhysicalBoneSimulator3D* node_as_physical_bone_simulator_3d(const Node* p_node) { return (p_node && (p_node->node_type_flags & Node::NODE_FLAG_PHYSICAL_BONE_3D)) ? static_cast<const PhysicalBoneSimulator3D*>(p_node) : nullptr; }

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
class Camera2D;
class CanvasItem;
class CanvasLayer;
class Control;
class Label;
class SceneTreeTimer;
class Viewport;
class Window;
class World2D;

#ifndef _3D_DISABLED
class AudioListener3D;
class Camera3D;
class Node3D;
class World3D;
#endif // _3D_DISABLED

class ViewportTexture final : public Texture2D
{
	NodePath path;

	friend class Viewport;
	Viewport* vp = nullptr;
	bool vp_pending = false;
	bool vp_changed = false;

	void _setup_local_to_scene(const Node* p_loc_scene);
	void _err_print_viewport_not_set() const;

	mutable RID proxy_ph;
	mutable RID proxy;

protected:

	virtual void reset_local_to_scene() override;

public:
	void set_viewport_path_in_scene(const NodePath& p_path);
	NodePath get_viewport_path_in_scene() const;

	virtual void setup_local_to_scene() override;

	virtual int get_width() const override;
	virtual int get_height() const override;
	virtual Size2 get_size() const override;
	virtual RID get_rid() const override;

	virtual bool has_alpha() const override;

	virtual Ref<Image> get_image() const override;

	ViewportTexture();
	~ViewportTexture();
};

class Viewport : public Node
{
public:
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
		// 16x MSAA is not supported due to its high cost and driver bugs.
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

	enum
	{
		SUBWINDOW_CANVAS_LAYER = 1024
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

private:
	friend class ViewportTexture;

	Viewport* parent = nullptr;
	Viewport* gui_parent = nullptr; // Whose gui_tooltip_popup it is.

	HashSet<CanvasLayer*> canvas_layers;

	bool use_font_oversampling = true;
	float font_oversampling = 1.0;
	float font_oversampling_override = 0.0;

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
#endif // !defined(PHYSICS_2D_DISABLED) || !defined(PHYSICS_3D_DISABLED)

	bool handle_input_locally = true;
	bool local_input_handled = false;
	bool propagate_shortcuts_to_parent = false;
	bool shortcut_use_focus_owner = true;

	Ref<World2D> world_2d;

	String input_group;
	String shortcut_input_group;
	String unhandled_input_group;
	String unhandled_key_input_group;

	void _update_audio_listener_2d();

	bool disable_3d = false;

	static void _propagate_drag_notification(Node* p_node, int p_what);

	void _update_global_transform();

	RID texture_rid;

	DebugDraw debug_draw = DEBUG_DRAW_DISABLED;

	int positional_shadow_atlas_size = 2048;
	bool positional_shadow_atlas_16_bits = true;
	PositionalShadowAtlasQuadrantSubdiv positional_shadow_atlas_quadrant_subdiv[4];

	MSAA msaa_2d = MSAA_DISABLED;
	MSAA msaa_3d = MSAA_DISABLED;
	ScreenSpaceAA screen_space_aa = SCREEN_SPACE_AA_DISABLED;
	bool use_taa = false;

	Scaling3DMode scaling_3d_mode = SCALING_3D_MODE_BILINEAR;
	float scaling_3d_scale = 1.0;
	float fsr_sharpness = 0.2f;
	float texture_mipmap_bias = 0.0f;
	AnisotropicFiltering anisotropic_filtering_level = ANISOTROPY_4X;
	bool use_debanding = false;
	float mesh_lod_threshold = 1.0;
	bool use_occlusion_culling = false;

	Ref<ViewportTexture> default_texture;
	HashSet<ViewportTexture*> viewport_textures;

	void _update_viewport_path();

	bool _can_hide_focus_state();
	void _on_settings_changed();

	SDFOversize sdf_oversize = SDF_OVERSIZE_120_PERCENT;
	SDFScale sdf_scale = SDF_SCALE_50_PERCENT;

	uint32_t canvas_cull_mask = 0xffffffff; // by default show everything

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

	using SubWindow = Pair<Pair<Window*, RID>, Pair<Rect2i, bool>>;

	// VRS
	VRSMode vrs_mode = VRS_DISABLED;
	VRSUpdateMode vrs_update_mode = VRS_UPDATE_ONCE;
	Ref<Texture2D> vrs_texture;

	bool gui_mouse_in_viewport = false;
	Control* gui_mouse_focus = nullptr;
	Control* gui_mouse_click_grabber = nullptr;
	uint32_t gui_mouse_focus_mask = 0;
	Control* gui_key_focus = nullptr;
	bool gui_hide_focus = false;
	bool gui_sending_mouse_enter_exit_notifications = false;
	Window* gui_subwindow_over = nullptr; // mouse_over and gui_subwindow_over are mutually exclusive.
									  // At all times at least one of them is nullptr.
	Window* gui_windowmanager_window_over = nullptr; // Only used in root Viewport.
	Control* gui_drag_mouse_over = nullptr;
	Control* gui_tooltip_control = nullptr;
	Window* gui_tooltip_popup = nullptr;
	Label* gui_tooltip_label = nullptr;
	String gui_tooltip_text;
	Point2 gui_tooltip_pos;
	Point2 gui_last_mouse_pos;
	Point2 gui_drag_accum;
	bool gui_drag_attempted = false;
	// a SubViewportContainer.
	String gui_drag_description;
	Ref<SceneTreeTimer> gui_tooltip_timer;
	double gui_tooltip_delay = 0.0;
	bool gui_roots_order_dirty = false;
	List<Control*> gui_roots;
	int gui_canvas_sort_index = 0; // for sorting items with canvas as root
	bool gui_dragging =
		false; // Is true in the viewport in which gui_dragging started while gui_dragging is active.
	bool gui_global_dragging =
		false; // Is true while gui_dragging is active. Only used in root-Viewport and SubViewports
			   // that are not children of a SubViewportContainer.
	bool gui_drag_successful = false;
	Control* gui_target_control = nullptr; // Control that the mouse is over in the innermost nested
									   // Viewport. Only used in root-Viewport and SubViewports,
									   // that are not children of a SubViewportContainer.
	bool gui_embed_subwindows_hint = false;
	int gui_drag_threshold = 10;

	Window* gui_subwindow_focused = nullptr;
	Window* gui_currently_dragged_subwindow = nullptr;
	SubWindowDrag gui_subwindow_drag = SUB_WINDOW_DRAG_DISABLED;
	Vector2 gui_subwindow_drag_from;
	Vector2 gui_subwindow_drag_pos;
	Rect2i gui_subwindow_drag_close_rect;
	bool gui_subwindow_drag_close_inside = false;
	SubWindowResize gui_subwindow_resize_mode;
	Rect2i gui_subwindow_resize_from_rect;

	Vector<SubWindow> gui_sub_windows; // Don't obtain references or pointers to the elements, as
								   // their location can change.

	DefaultCanvasItemTextureFilter default_canvas_item_texture_filter =
		DEFAULT_CANVAS_ITEM_TEXTURE_FILTER_LINEAR;
	mutable RenderingServerEnums::CanvasItemTextureFilter default_canvas_item_texture_filter_cache =
		RenderingServerEnums::CANVAS_ITEM_TEXTURE_FILTER_LINEAR;
	void _refresh_texture_filter_cache() const;

	DefaultCanvasItemTextureRepeat default_canvas_item_texture_repeat =
		DEFAULT_CANVAS_ITEM_TEXTURE_REPEAT_DISABLED;
	mutable RenderingServerEnums::CanvasItemTextureRepeat default_canvas_item_texture_repeat_cache =
		RenderingServerEnums::CANVAS_ITEM_TEXTURE_REPEAT_DISABLED;
	void _refresh_texture_repeat_cache() const;

	bool disable_input = false;
	bool disable_input_override = false;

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

	friend class Control;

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

	friend class CanvasLayer;
	void _canvas_layer_add(CanvasLayer* p_canvas_layer);
	void _canvas_layer_remove(CanvasLayer* p_canvas_layer);

	void _drop_mouse_over(Control* p_until_control = nullptr);
	void _drop_mouse_focus();
	void _drop_physics_mouseover(bool p_paused_only = false);

	void _update_canvas_items(Node* p_node);

	friend class Window;

	void _sub_window_update_order();
	void _sub_window_register(Window* p_window);
	void _sub_window_update(Window* p_window);
	void _sub_window_grab_focus(Window* p_window);
	void _sub_window_remove(Window* p_window);
	int _sub_window_find(Window* p_window) const;
	bool _sub_windows_forward_input(const InputEvent& p_event);
	SubWindowResize _sub_window_get_resize_margin(Window* p_subwindow, const Point2& p_point);

	void _update_mouse_over(const InputEvent& p_mm);
	virtual void _update_mouse_over(Vector2 p_pos);
	virtual void _mouse_leave_viewport();

	virtual bool _can_consume_input_events() const { return true; }

	uint64_t event_count = 0;

	void _process_dirty_canvas_parent_orders();
	void _propagate_world_2d_changed(Node* p_node);

	void _window_start_drag(Window* p_window);
	void _window_start_resize(SubWindowResize p_edge, Window* p_window);

protected:
	bool _set_size(const Size2i& p_size, const int p_view_count, const Size2& p_size_2d_override,
		bool p_allocated);
	void _check_xr_size();

	Size2i _get_size() const;
	Size2 _get_size_2d_override() const;
	int _get_view_count() const;
	bool _is_size_allocated() const;

	void _notification(int p_what);
	VOLTAIRE_NOTIFICATION(Viewport, Node)
#if !defined(PHYSICS_2D_DISABLED) || !defined(PHYSICS_3D_DISABLED)
	void _process_picking();
#endif // !defined(PHYSICS_2D_DISABLED) || !defined(PHYSICS_3D_DISABLED)
#ifndef DISABLE_DEPRECATED
	static void _bind_compatibility_methods();
#endif

public:
	void canvas_parent_mark_dirty(Node* p_node);
	void canvas_item_top_level_changed();

	uint64_t get_processed_events_count() const { return event_count; }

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
	virtual Transform2D get_final_transform() const;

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

	float get_oversampling() const { return font_oversampling; }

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
#endif // DISABLE_DEPRECATED
	void notify_mouse_entered();
	void notify_mouse_exited();

	void set_disable_input(bool p_disable);
	bool is_input_disabled() const;

	void set_disable_input_override(bool p_disable);

	Vector2 get_mouse_position() const;
	void warp_mouse(const Vector2& p_position);
	Point2 wrap_mouse_in_rect(const Vector2& p_relative, const Rect2& p_rect);
	virtual void update_mouse_cursor_state();

#if !defined(PHYSICS_2D_DISABLED) || !defined(PHYSICS_3D_DISABLED)
	void set_physics_object_picking(bool p_enable);
	bool get_physics_object_picking();
	void set_physics_object_picking_sort(bool p_enable);
	bool get_physics_object_picking_sort();
	void set_physics_object_picking_first_only(bool p_enable);
	bool get_physics_object_picking_first_only();
#endif // !defined(PHYSICS_2D_DISABLED) || !defined(PHYSICS_3D_DISABLED)

	String gui_get_drag_description() const;
	void gui_set_drag_description(const String& p_description);

	void gui_reset_canvas_sort_index();
	int gui_get_canvas_sort_index();

	void gui_release_focus();
	Control* gui_get_focus_owner() const;
	Control* gui_get_hovered_control() const;

	Window* get_focused_subwindow() const { return gui_subwindow_focused; }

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
	RenderingServerEnums::CanvasItemTextureFilter get_texture_filter_in_tree() const;

	void set_default_canvas_item_texture_repeat(DefaultCanvasItemTextureRepeat p_repeat);
	DefaultCanvasItemTextureRepeat get_default_canvas_item_texture_repeat() const;

	void _update_texture_repeat_changed(bool p_propagate);
	RenderingServerEnums::CanvasItemTextureRepeat get_texture_repeat_in_tree() const;

	// VRS

	void set_vrs_mode(VRSMode p_vrs_mode);
	VRSMode get_vrs_mode() const;

	void set_vrs_update_mode(VRSUpdateMode p_vrs_update_mode);
	VRSUpdateMode get_vrs_update_mode() const;

	void set_vrs_texture(Ref<Texture2D> p_texture);
	Ref<Texture2D> get_vrs_texture() const;

	virtual DisplayServerEnums::WindowID get_window_id() const = 0;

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
#endif // TOOLS_ENABLED

	virtual bool is_size_2d_override_stretch_enabled() const { return true; }

	Transform2D get_screen_transform() const;
	virtual Transform2D get_screen_transform_internal(bool p_absolute_position = false) const;

	virtual Transform2D get_popup_base_transform_native() const { return Transform2D(); }

	virtual Transform2D get_popup_base_transform() const { return Transform2D(); }

	virtual Viewport* get_section_root_viewport() const { return nullptr; }

	virtual bool is_attached_in_viewport() const { return false; }

	virtual bool is_sub_viewport() const { return false; }

private:
	// 2D audio, camera, and physics. (don't put World2D here because World2D is needed for Control
	// nodes).
	friend class AudioListener2D; // Needs _audio_listener_2d_set and _audio_listener_2d_remove
	AudioListener2D* audio_listener_2d = nullptr;
	void _audio_listener_2d_set(AudioListener2D* p_audio_listener);
	void _audio_listener_2d_remove(AudioListener2D* p_audio_listener);
	bool is_audio_listener_2d_enabled = false;
	RID internal_audio_listener_2d;

	friend class Camera2D; // Needs _camera_2d_set
	Camera2D* camera_2d = nullptr;
	void _camera_2d_set(Camera2D* p_camera_2d);
#if DEBUG_ENABLED

public:
	void enable_camera_2d_override(bool p_enable);
	bool is_camera_2d_override_enabled() const;
	Camera2D* get_overridden_camera_2d() const;
	Camera2D* get_override_camera_2d() const;
#endif // DEBUG_ENABLED

private:
#ifndef PHYSICS_2D_DISABLED
	// Collider to frame
	// Collider & shape to frame
	// Cleans up colliders corresponding to old frames or all of them.
	void _cleanup_mouseover_colliders(
		bool p_clean_all_frames, bool p_paused_only, uint64_t p_frame_reference = 0);
#endif // PHYSICS_2D_DISABLED

public:
	AudioListener2D* get_audio_listener_2d() const;
	void set_as_audio_listener_2d(bool p_enable);
	bool is_audio_listener_2d() const;

	Camera2D* get_camera_2d() const;
	void assign_next_enabled_camera_2d(const String& p_camera_group);

#ifndef _3D_DISABLED
private:
	// 3D audio, camera, physics, and world.
#ifndef XR_DISABLED
	bool use_xr = false;
#endif // XR_DISABLED
	friend class AudioListener3D;
	AudioListener3D* audio_listener_3d = nullptr;
	HashSet<AudioListener3D*> audio_listener_3d_set;
	bool is_audio_listener_3d_enabled = false;
	RID internal_audio_listener_3d;
	void _update_audio_listener_3d();
	void _listener_transform_3d_changed_notify();
	void _audio_listener_3d_set(AudioListener3D* p_listener);
	bool _audio_listener_3d_add(AudioListener3D* p_listener); // true if first
	void _audio_listener_3d_remove(AudioListener3D* p_listener);
	void _audio_listener_3d_make_next_current(AudioListener3D* p_exclude);

#ifndef PHYSICS_3D_DISABLED
	void _collision_object_3d_input_event(Node3D* p_object, Camera3D* p_camera,
		const InputEvent& p_input_event, const Vector3& p_pos, const Vector3& p_normal,
		int p_shape);
#endif // PHYSICS_3D_DISABLED

	friend class Camera3D;
	Camera3D* camera_3d = nullptr;
	HashSet<Camera3D*> camera_3d_set;
	void _camera_3d_transform_changed_notify();
	void _camera_3d_set(Camera3D* p_camera);
	bool _camera_3d_add(Camera3D* p_camera); // true if first
	void _camera_3d_remove(Camera3D* p_camera);
	void _camera_3d_make_next_current(Camera3D* p_exclude);

	Ref<World3D> world_3d;
	Ref<World3D> own_world_3d;
	void _own_world_3d_changed();
	void _propagate_enter_world_3d(Node* p_node);
	void _propagate_exit_world_3d(Node* p_node);

public:
	AudioListener3D* get_audio_listener_3d() const;
	void set_as_audio_listener_3d(bool p_enable);
	bool is_audio_listener_3d() const;

	Camera3D* get_camera_3d() const;

#if DEBUG_ENABLED
	void enable_camera_3d_override(bool p_enable);
	bool is_camera_3d_override_enabled() const;
	Camera3D* get_overridden_camera_3d() const;
	Camera3D* get_override_camera_3d() const;
#endif // DEBUG_ENABLED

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
#endif // XR_DISABLED
#endif // _3D_DISABLED

	Viewport();
	~Viewport();
};

inline Viewport* node_as_viewport(Node* p_node) { return (p_node && (p_node->node_type_flags & Node::NODE_FLAG_VIEWPORT)) ? static_cast<Viewport*>(p_node) : nullptr; }
inline const Viewport* node_as_viewport(const Node* p_node) { return (p_node && (p_node->node_type_flags & Node::NODE_FLAG_VIEWPORT)) ? static_cast<const Viewport*>(p_node) : nullptr; }

class SubViewport : public Viewport
{
public:
	enum ClearMode
	{
		CLEAR_MODE_ALWAYS,
		CLEAR_MODE_NEVER,
		CLEAR_MODE_ONCE
	};

	enum UpdateMode
	{
		UPDATE_DISABLED,
		UPDATE_ONCE,		 // then goes to disabled
		UPDATE_WHEN_VISIBLE, // default
		UPDATE_WHEN_PARENT_VISIBLE,
		UPDATE_ALWAYS
	};

private:
	UpdateMode update_mode = UPDATE_WHEN_VISIBLE;
	ClearMode clear_mode = CLEAR_MODE_ALWAYS;
	bool size_2d_override_stretch = false;

	void _internal_set_size(const Size2i& p_size, const int p_view_count = 1, bool p_force = false);

protected:
	virtual DisplayServerEnums::WindowID get_window_id() const override;
	void _notification(int p_what);
	VOLTAIRE_NOTIFICATION(SubViewport, Viewport)

public:
	void set_size(const Size2i& p_size);
	Size2i get_size() const;
	void set_size_force(const Size2i& p_size);

	void set_view_count(const int p_view_count);
	int get_view_count() const;

	void set_size_2d_override(const Size2i& p_size);
	Size2i get_size_2d_override() const;

	void set_size_2d_override_stretch(bool p_enable);
	bool is_size_2d_override_stretch_enabled() const override;

	void set_update_mode(UpdateMode p_mode);
	UpdateMode get_update_mode() const;

	void set_clear_mode(ClearMode p_mode);
	ClearMode get_clear_mode() const;

	virtual Transform2D get_screen_transform_internal(
		bool p_absolute_position = false) const override;
	virtual Transform2D get_popup_base_transform() const override;
	virtual Viewport* get_section_root_viewport() const override;
	virtual bool is_attached_in_viewport() const override;

	virtual bool is_sub_viewport() const override { return true; }

	SubViewport();
};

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

class Font;
class StyleBox;
class ThemeOwner;
class ThemeContext;

class Window : public Viewport
{
public:
	// Keep synced with enum hint for `mode` property.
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

	enum
	{
		DEFAULT_WINDOW_SIZE = 100,
	};

	// Keep synced with enum hint for `initial_position` property and
	// `display/window/size/initial_position_type` project setting.
	enum WindowInitialPosition
	{
		WINDOW_INITIAL_POSITION_ABSOLUTE,
		WINDOW_INITIAL_POSITION_CENTER_PRIMARY_SCREEN,
		WINDOW_INITIAL_POSITION_CENTER_MAIN_WINDOW_SCREEN,
		WINDOW_INITIAL_POSITION_CENTER_OTHER_SCREEN,
		WINDOW_INITIAL_POSITION_CENTER_SCREEN_WITH_MOUSE_FOCUS,
		WINDOW_INITIAL_POSITION_CENTER_SCREEN_WITH_KEYBOARD_FOCUS,
	};

private:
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
	mutable Mode mode = MODE_WINDOWED;
	mutable Mode toggle_fullscreen_previous_mode = mode;
	mutable bool flags[FLAG_MAX] = {};
	bool visible = true;
	bool focused = false;
	WindowInitialPosition initial_position = WINDOW_INITIAL_POSITION_ABSOLUTE;
	bool force_native = false;

	mutable bool hdr_output_requested = false;

	void _update_viewport_for_hdr_output();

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

	LayoutDirection layout_dir = LAYOUT_DIRECTION_INHERITED;

	void _update_child_controls();
	void _update_embedded_window();

	Size2i content_scale_size;
	ContentScaleMode content_scale_mode = CONTENT_SCALE_MODE_DISABLED;
	ContentScaleAspect content_scale_aspect = CONTENT_SCALE_ASPECT_IGNORE;
	ContentScaleStretch content_scale_stretch = CONTENT_SCALE_STRETCH_FRACTIONAL;
	real_t content_scale_factor = 1.0;

	RID accessibility_title_element;
	RID accessibility_announcement_element;
	String announcement;
	String accessibility_name;
	String accessibility_description;

	void _make_window();
	void _clear_window();
	void _update_from_window();
	void _accessibility_notify_enter(Node* p_node);
	void _accessibility_notify_exit(Node* p_node);

	void _accessibility_activate();
	void _accessibility_deactivate();

	bool _try_parent_dialog(Node* p_from_node);

	Size2i max_size_used;

	Rect2i nonclient_area;

	Size2i _clamp_limit_size(const Size2i& p_limit_size);
	Size2i _clamp_window_size(const Size2i& p_size);
	void _validate_limit_size();
	void _update_viewport_size();
	void _update_window_size();

	void _propagate_window_notification(Node* p_node, int p_notification);

	void _update_window_callbacks();

	Window* transient_parent = nullptr;
	Window* exclusive_child = nullptr;
	HashSet<Window*> transient_children;

	void _clear_transient();
	void _make_transient();
	void _set_transient_exclusive_child(bool p_clear_invalid = false);

	static Window* focused_window;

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

	void _theme_changed();
	void _notify_theme_override_changed();
	void _invalidate_theme_cache();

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

	void _settings_changed();

	Viewport* embedder = nullptr;

	Transform2D window_transform;

	friend class Viewport; // friend back, can call the methods below

	void _window_input(const InputEvent& p_ev);
	void _window_input_text(const String& p_text, bool p_emit_signal = false);
	void _window_drop_files(const Vector<String>& p_files);
	void _rect_changed_callback(const Rect2i& p_callback);
	void _event_callback(DisplayServerEnums::WindowEvent p_event);
	virtual bool _can_consume_input_events() const override;

	bool mouse_in_window = false;
	void _update_mouse_over(Vector2 p_pos) override;
	void _mouse_leave_viewport() override;

	void _update_displayed_title();

	static int root_layout_direction;

protected:
	virtual void _popup_base(const Rect2i& p_screen_rect = Rect2i());

	virtual void _pre_popup(const Size2i& p_size) {
	} // Called after "about_to_popup", but before window is shown.

	virtual Rect2i _popup_adjust_rect() const { return Rect2i(); }

	virtual void _post_popup() {}

	virtual void _update_theme_item_cache();

	virtual void _input_from_window(const InputEvent& p_event) {}

	void _notification(int p_what);
	VOLTAIRE_NOTIFICATION(Window, Viewport)
	static void _bind_methods();

	virtual void add_child_notify(Node* p_child) override;
	virtual void remove_child_notify(Node* p_child) override;

	virtual String _get_accessibility_name() const;

public:
	enum
	{
		NOTIFICATION_VISIBILITY_CHANGED = 30,
		NOTIFICATION_POST_POPUP = 31,
		NOTIFICATION_THEME_CHANGED = 32
	};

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
#endif // DISABLE_DEPRECATED

	virtual void set_visible(bool p_visible);
	bool is_visible() const;

	void update_mouse_cursor_state() override;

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

	Window* get_exclusive_child() const { return exclusive_child; }

	const HashSet<Window*>& get_transient_children() const { return transient_children; }

	Window* get_parent_visible_window() const;
	Window* get_non_popup_window() const;
	Viewport* get_parent_viewport() const;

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

	// Internationalization.

	void set_layout_direction(LayoutDirection p_direction);
	LayoutDirection get_layout_direction() const;
	bool is_layout_rtl() const;

#ifndef DISABLE_DEPRECATED
	void set_use_font_oversampling(bool p_oversampling);
	bool is_using_font_oversampling() const;

	void set_auto_translate(bool p_enable);
	bool is_auto_translating() const;
#endif

	// Theming.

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

	Ref<Texture2D> get_theme_icon(
		const String& p_name, const String& p_theme_type = String()) const;
	Ref<StyleBox> get_theme_stylebox(
		const String& p_name, const String& p_theme_type = String()) const;
	Ref<Font> get_theme_font(
		const String& p_name, const String& p_theme_type = String()) const;
	int get_theme_font_size(
		const String& p_name, const String& p_theme_type = String()) const;
	Color get_theme_color(
		const String& p_name, const String& p_theme_type = String()) const;
	int get_theme_constant(
		const String& p_name, const String& p_theme_type = String()) const;
#ifdef TOOLS_ENABLED
	Ref<Texture2D> get_editor_theme_icon(const String& p_name) const;
#endif

	bool has_theme_icon_override(const String& p_name) const;
	bool has_theme_stylebox_override(const String& p_name) const;
	bool has_theme_font_override(const String& p_name) const;
	bool has_theme_font_size_override(const String& p_name) const;
	bool has_theme_color_override(const String& p_name) const;
	bool has_theme_constant_override(const String& p_name) const;

	bool has_theme_icon(
		const String& p_name, const String& p_theme_type = String()) const;
	bool has_theme_stylebox(
		const String& p_name, const String& p_theme_type = String()) const;
	bool has_theme_font(
		const String& p_name, const String& p_theme_type = String()) const;
	bool has_theme_font_size(
		const String& p_name, const String& p_theme_type = String()) const;
	bool has_theme_color(
		const String& p_name, const String& p_theme_type = String()) const;
	bool has_theme_constant(
		const String& p_name, const String& p_theme_type = String()) const;

	float get_theme_default_base_scale() const;
	Ref<Font> get_theme_default_font() const;
	int get_theme_default_font_size() const;

	virtual Transform2D get_final_transform() const override;
	virtual Transform2D get_screen_transform_internal(
		bool p_absolute_position = false) const override;
	virtual Transform2D get_popup_base_transform() const override;
	virtual Transform2D get_popup_base_transform_native() const override;
	virtual Viewport* get_section_root_viewport() const override;
	virtual bool is_attached_in_viewport() const override;

	Rect2i get_parent_rect() const;
	virtual DisplayServerEnums::WindowID get_window_id() const override;

	static Window* get_focused_window() { return focused_window; }

	virtual Size2 _get_contents_minimum_size() const;

	Window();
	~Window() = default;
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

class Panel;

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

class Popup : public Window
{
public:
	using HideReason = PopupTracker::HideReason;
	static constexpr HideReason HIDE_REASON_NONE = PopupTracker::HIDE_REASON_NONE;
	static constexpr HideReason HIDE_REASON_CANCELED = PopupTracker::HIDE_REASON_CANCELED;
	static constexpr HideReason HIDE_REASON_UNFOCUSED = PopupTracker::HIDE_REASON_UNFOCUSED;

private:
	PopupTracker::State tracker = {{}, {false, HIDE_REASON_NONE}};
	bool is_panel = false;
	Panel* panel = nullptr;
	bool close_on_accept = false;

		Ref<StyleBox> tc_panel_style;

	mutable Rect2i pre_popup_rect;

	void _update_shadow_offsets() const;
	void _update_child_rects() const;

protected:
	void _close_pressed();
	void _parent_focused();
	virtual Rect2i _popup_adjust_rect() const override;
	virtual void _input_from_window(const InputEvent& p_event) override;
	virtual void _post_popup() override;
	virtual Size2 _get_contents_minimum_size() const override;

	void _notification(int p_what);
	VOLTAIRE_NOTIFICATION(Popup, Window)

public:
	HideReason get_hide_reason() const { return tracker.second.second; }

	void set_panel_enabled(bool p_enabled);
	bool is_panel_enabled() const { return is_panel; }
	Panel* get_panel() const { return panel; }

	void set_close_on_accept(bool p_enable) { close_on_accept = p_enable; }
	bool is_closing_on_accept() const { return close_on_accept; }

#ifdef TOOLS_ENABLED
	PackedStringArray get_configuration_warnings() const override;
#endif

	Popup(bool p_panel = false);
	~Popup();
};

#include "core/io/ip.hh"

using NumericRange = std::tuple<double, double, double, double, double, bool, bool, bool, bool>;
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

	double get_value() const { return std::get<0>(range); }
	double get_min() const { return std::get<1>(range); }
	double get_max() const { return std::get<2>(range); }
	double get_step() const { return std::get<3>(range); }
	double get_page() const { return std::get<4>(range); }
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

	void set_allow_greater(bool p_allow) { std::get<6>(range) = p_allow; }
	bool is_greater_allowed() const { return std::get<6>(range); }
	void set_allow_lesser(bool p_allow) { std::get<7>(range) = p_allow; }
	bool is_lesser_allowed() const { return std::get<7>(range); }
	void set_use_rounded_values(bool p_enable) { std::get<8>(range) = p_enable; }
	bool is_using_rounded_values() const { return std::get<8>(range); }
	bool is_ratio_exp() const { return std::get<5>(range); }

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

	double get_value() const { return std::get<0>(range); }
	double get_min() const { return std::get<1>(range); }
	double get_max() const { return std::get<2>(range); }
	double get_step() const { return std::get<3>(range); }
	double get_page() const { return std::get<4>(range); }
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

	double get_value() const { return std::get<0>(range); }
	double get_min() const { return std::get<1>(range); }
	double get_max() const { return std::get<2>(range); }
	double get_step() const { return std::get<3>(range); }
	double get_page() const { return std::get<4>(range); }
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

	void set_allow_greater(bool p_allow) { std::get<6>(range) = p_allow; }
	bool is_greater_allowed() const { return std::get<6>(range); }
	void set_allow_lesser(bool p_allow) { std::get<7>(range) = p_allow; }
	bool is_lesser_allowed() const { return std::get<7>(range); }
	void set_use_rounded_values(bool p_enable) { std::get<8>(range) = p_enable; }
	bool is_using_rounded_values() const { return std::get<8>(range); }
	bool is_ratio_exp() const { return std::get<5>(range); }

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


#endif // SCENE_NODES_3D_GUI_H
