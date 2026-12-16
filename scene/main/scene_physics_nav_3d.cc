/**************************************************************************/
/*  scene_physics_nav_3d.cc                                               */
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

#include <cfloat>
#include <climits>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "core/typedefs.hh"
#include "core/version_generated.gen.h"
#include "core/os/memory.hh"
#include "core/os/mutex.hh"
#include "core/os/condition_variable.hh"
#include "core/os/os.hh"
#include "core/string/ustring.hh"
#include "core/math/vector2.hh"
#include "core/templates/rb_set.hh"
#include "core/io/file_access.hh"
#include "core/io/net_socket.hh"
#include "core/io/packet_peer_dtls.hh"
#include "core/io/packet_peer_udp.hh"
#include "core/io/ip.hh"
#include "servers/display/display_server.hh"
#include "scene/main/scene_tree.hh"

#if !defined(_3D_DISABLED)
#include "servers/display/display_server.hh"

#include "servers/display/display_server.hh"

namespace {


} // namespace

// ---------------------------------------------------------------------------
// VehicleWheel3D
// ---------------------------------------------------------------------------

void VehicleWheel3D::fti_update_world_xform(Transform3D &r_xform, real_t p_interpolation_fraction) {
	if (!fti_unset) {
		real_t f = p_interpolation_fraction;

		Vector3 i_up = fti_prev.first.first.lerp(fti_curr.first.first, f).normalized();
		Vector3 i_right = fti_prev.first.second.lerp(fti_curr.first.second, f).normalized();
		Vector3 fwd = i_up.cross(i_right).normalized();

		Vector3 i_origin = fti_prev.second.first.lerp(fti_curr.second.first, f);
		real_t i_steering = Math::lerp(fti_prev.second.second, fti_curr.second.second, f);

		real_t rotation = Math::lerp(fti_curr_rotation - fti_curr_rotation_delta, fti_curr_rotation, f);

		Basis steeringMat(i_up, i_steering);
		Basis rotatingMat(i_right, rotation);
		Basis basis2(i_right[0], i_up[0], fwd[0], i_right[1], i_up[1], fwd[1], i_right[2], i_up[2], fwd[2]);

		r_xform.set_basis(steeringMat * rotatingMat * basis2);
		r_xform.set_origin(i_origin);
	}
}

void VehicleWheel3D::_update(PhysicsDirectBodyState3D *s) {
	if (rc_isInContact) {
		real_t project = rc_contactNormalWS.dot(rc_wheelDirectionWS);
		Vector3 relpos = rc_contactPointWS - s->get_transform().origin;
		Vector3 chassis_velocity_at_contact = s->get_linear_velocity() + s->get_angular_velocity().cross(relpos);
		real_t projVel = rc_contactNormalWS.dot(chassis_velocity_at_contact);
		if (project >= real_t(-0.1)) {
			m_suspensionRelativeVelocity = 0.0f;
			m_clippedInvContactDotSuspension = 10.0f;
		} else {
			real_t inv = real_t(-1.0) / project;
			m_suspensionRelativeVelocity = projVel * inv;
			m_clippedInvContactDotSuspension = inv;
		}
	} else {
		rc_suspensionLength = m_suspensionRestLength;
		m_suspensionRelativeVelocity = 0.0f;
		rc_contactNormalWS = -rc_wheelDirectionWS;
		m_clippedInvContactDotSuspension = 1.0f;
	}
}

void VehicleWheel3D::_notification(int p_what) {
	switch (p_what) {
		case NOTIFICATION_PARENTED: {
			PhysicsBody3D *parent_body = node_as_physics_body_3d(get_parent());
			if (parent_body && parent_body->get_body_mode() == PhysicsBody3D::MODE_VEHICLE) {
				body = parent_body;
				local_xform = get_transform();
				m_chassisConnectionPointCS = local_xform.origin;
				m_wheelDirectionCS = -local_xform.basis.get_column(Vector3::AXIS_Y).normalized();
				m_wheelAxleCS = local_xform.basis.get_column(Vector3::AXIS_X).normalized();
				body->vr_wheels.push_back(this);
			}
		} break;
		case NOTIFICATION_UNPARENTED: {
			if (body) {
				body->vr_wheels.erase(this);
				body = nullptr;
			}
		} break;
	}
}

Node3D *VehicleWheel3D::get_contact_body() const {
	return rc_groundObject;
}

PackedStringArray VehicleWheel3D::get_configuration_warnings() const {
	PackedStringArray warnings = Node3D::get_configuration_warnings();
	const PhysicsBody3D *parent_body = node_as_physics_body_3d(get_parent());
	if (!parent_body || parent_body->get_body_mode() != PhysicsBody3D::MODE_VEHICLE) {
		warnings.push_back(RTR("VehicleWheel3D serves to provide a wheel system to a PhysicsBody3D in MODE_VEHICLE. Please use it as a child of a vehicle PhysicsBody3D."));
	}
	return warnings;
}

// ---------------------------------------------------------------------------
// PhysicsBody3D
// ---------------------------------------------------------------------------

PhysicsBody3D::PhysicsBody3D(BodyMode p_mode) :
		mode(p_mode) {
	node_type_flags |= NODE_FLAG_PHYSICS_BODY_3D;
	collision_state.init(false, PS3DE::BODY_MODE_STATIC);
	set_notify_transform(true);
	if (mode == MODE_VEHICLE) {
		mass = 40.0f;
		vr_exclude.insert(get_rid());
	} else if (mode == MODE_PHYSICAL_BONE) {
		pbs_joint = PhysicsServer3D::joint_create();
	}
	_apply_server_body_mode();
}

PhysicsBody3D::~PhysicsBody3D() {
	if (pbs_joint.is_valid() && PhysicsServer3D::is_initialized()) {
		PhysicsServer3D::free_rid(pbs_joint);
	}
	collision_state.free_rid();
}

void PhysicsBody3D::set_body_mode(BodyMode p_mode) {
	if (mode == p_mode) {
		return;
	}
	mode = p_mode;
	if (mode == MODE_VEHICLE) {
		vr_exclude.insert(get_rid());
	} else if (mode == MODE_PHYSICAL_BONE && !pbs_joint.is_valid()) {
		pbs_joint = PhysicsServer3D::joint_create();
	}
	_apply_server_body_mode();
	update_configuration_warnings();
}

void PhysicsBody3D::_apply_server_body_mode() {
	switch (mode) {
		case MODE_STATIC: {
			collision_state.set_body_mode(this, PS3DE::BODY_MODE_STATIC);
		} break;
		case MODE_ANIMATABLE:
		case MODE_CHARACTER: {
			collision_state.set_body_mode(this, PS3DE::BODY_MODE_KINEMATIC);
		} break;
		case MODE_RIGID:
		case MODE_VEHICLE:
		case MODE_PHYSICAL_BONE: {
			if (mode == MODE_PHYSICAL_BONE && !pbs_internal_simulate_physics) {
				collision_state.set_body_mode(this, PS3DE::BODY_MODE_STATIC);
				break;
			}
			if (freeze) {
				collision_state.set_body_mode(this, freeze_mode == FREEZE_MODE_STATIC ? PS3DE::BODY_MODE_STATIC : PS3DE::BODY_MODE_KINEMATIC);
			} else if (lock_rotation) {
				collision_state.set_body_mode(this, PS3DE::BODY_MODE_RIGID_LINEAR);
			} else {
				collision_state.set_body_mode(this, PS3DE::BODY_MODE_RIGID);
			}
		} break;
	}
}

void PhysicsBody3D::_update_kinematic_motion() {
#ifdef TOOLS_ENABLED
	if (Engine::is_editor_hint()) {
		return;
	}
#endif
	if (mode == MODE_ANIMATABLE && sync_to_physics) {
		collision_state.only_update_transform_changes = true;
		set_notify_local_transform(true);
	} else {
		collision_state.only_update_transform_changes = false;
		set_notify_local_transform(false);
	}
}

void PhysicsBody3D::_notification(int p_what) {
	collision_state.handle_notification(this, p_what);

	switch (p_what) {
		case NOTIFICATION_ENTER_TREE: {
#ifdef TOOLS_ENABLED
			if (Engine::is_editor_hint() && (mode == MODE_RIGID || mode == MODE_VEHICLE || mode == MODE_PHYSICAL_BONE)) {
				set_notify_local_transform(true);
			}
#endif
			if (mode == MODE_ANIMATABLE) {
				_update_kinematic_motion();
				set_physics_process_internal(true);
			} else if (mode == MODE_VEHICLE) {
				_update_vehicle_process_mode();
				set_physics_process_internal(true);
			} else if (mode == MODE_RIGID) {
				set_physics_process_internal(true);
			}
		} break;
		case NOTIFICATION_INTERNAL_PHYSICS_PROCESS: {
			if (mode == MODE_ANIMATABLE && sync_to_physics) {
				PhysicsDirectBodyState3D *st = PhysicsServer3D::body_get_direct_state(get_rid());
				if (st) {
					st->set_transform(get_global_transform());
				}
			} else if ((mode == MODE_RIGID || mode == MODE_VEHICLE) && !freeze) {
				PhysicsDirectBodyState3D *st = PhysicsServer3D::body_get_direct_state(get_rid());
				if (st) {
					_body_state_changed(st);
				}
			}
		} break;
		case NOTIFICATION_INTERNAL_PROCESS: {
			if (mode == MODE_VEHICLE) {
				real_t f = Engine::get_physics_interpolation_fraction();
				Transform3D xform;
				Transform3D inv_vehicle_xform = get_global_transform_interpolated().affine_inverse();
				for (int i = 0; i < vr_wheels.size(); i++) {
					VehicleWheel3D &w = *vr_wheels[i];
					w.fti_update_world_xform(xform, f);
					w.set_transform(inv_vehicle_xform * xform);
				}
			}
		} break;
		case NOTIFICATION_RESET_PHYSICS_INTERPOLATION: {
			if (mode == MODE_VEHICLE) {
				_update_vehicle_process_mode();
				for (int i = 0; i < vr_wheels.size(); i++) {
					vr_wheels[i]->fti_reset_queued = true;
				}
			}
		} break;
	}
}

void PhysicsBody3D::_physics_interpolated_changed() {
	if (mode == MODE_VEHICLE) {
		_update_vehicle_process_mode();
	}
	Node3D::_physics_interpolated_changed();
}

void PhysicsBody3D::fti_pump_xform() {
	if (mode == MODE_VEHICLE) {
		for (int i = 0; i < vr_wheels.size(); i++) {
			vr_wheels[i]->fti_pump();
		}
	}
	Node3D::fti_pump_xform();
}

void PhysicsBody3D::_body_state_changed(PhysicsDirectBodyState3D *p_state) {
	if (mode == MODE_ANIMATABLE) {
		linear_velocity = p_state->get_linear_velocity();
		angular_velocity = p_state->get_angular_velocity();
		if (!sync_to_physics) {
			return;
		}
		last_valid_transform = p_state->get_transform();
		set_notify_local_transform(false);
		set_global_transform(last_valid_transform);
		set_notify_local_transform(true);
		collision_state.on_transform_changed(this);
		return;
	}

	Transform3D new_transform = p_state->get_transform();
	if (new_transform != get_global_transform()) {
		set_ignore_transform_notification(true);
		set_global_transform(new_transform);
		set_ignore_transform_notification(false);
	}

	linear_velocity = p_state->get_linear_velocity();
	angular_velocity = p_state->get_angular_velocity();
	inverse_inertia_tensor = p_state->get_inverse_inertia_tensor();
	contact_count = p_state->get_contact_count();
	sleeping = p_state->is_sleeping();

	if (mode == MODE_VEHICLE) {
		_step_vehicle(p_state);
	}
}

// Common motion, locks & exceptions.

bool PhysicsBody3D::move_and_collide(const PS3DT::MotionParameters &p_parameters, PS3DT::MotionResult &r_result, bool p_test_only, bool p_cancel_sliding) {
	bool colliding = PhysicsServer3D::body_test_motion(get_rid(), p_parameters, &r_result);

	if (p_cancel_sliding) {
		real_t motion_length = tuple_get<1>(p_parameters).length();
		real_t precision = 0.001f;

		if (colliding) {
			precision += motion_length * (tuple_get<4>(r_result) - tuple_get<3>(r_result));
			if (tuple_get<5>(r_result)[0].first.second > tuple_get<2>(p_parameters) + precision) {
				p_cancel_sliding = false;
			}
		}

		if (p_cancel_sliding) {
			Vector3 motion_normal;
			if (motion_length > CMP_EPSILON) {
				motion_normal = tuple_get<1>(p_parameters) / motion_length;
			}

			real_t projected_length = tuple_get<0>(r_result).dot(motion_normal);
			Vector3 recovery = tuple_get<0>(r_result) - motion_normal * projected_length;
			if (recovery.length() < tuple_get<2>(p_parameters) + precision) {
				tuple_get<0>(r_result) = motion_normal * projected_length;
				tuple_get<1>(r_result) = tuple_get<1>(p_parameters) - tuple_get<0>(r_result);
			}
		}
	}

	for (int i = 0; i < 3; i++) {
		if (locked_axis & (1 << i)) {
			tuple_get<0>(r_result)[i] = 0;
		}
	}

	if (!p_test_only) {
		Transform3D gt = tuple_get<0>(p_parameters);
		gt.origin += tuple_get<0>(r_result);
		set_global_transform(gt);
	}

	return colliding;
}

bool PhysicsBody3D::test_move(const Transform3D &p_from, const Vector3 &p_motion, PS3DT::MotionResult *r_result, real_t p_margin, bool p_recovery_as_collision, int p_max_collisions) {
	ERR_FAIL_COND_V(!is_inside_tree(), false);

	PS3DT::MotionResult temp_result;
	PS3DT::MotionResult *r = r_result ? r_result : &temp_result;

	PS3DT::MotionParameters parameters = PS3DT::make_motion_params(p_from, p_motion, p_margin);
	tuple_get<6>(parameters) = p_recovery_as_collision;
	tuple_get<3>(parameters) = p_max_collisions;

	return PhysicsServer3D::body_test_motion(get_rid(), parameters, r);
}

Vector3 PhysicsBody3D::get_gravity() const {
	PhysicsDirectBodyState3D *state = PhysicsServer3D::body_get_direct_state(get_rid());
	ERR_FAIL_NULL_V(state, Vector3());
	return state->get_total_gravity();
}

void PhysicsBody3D::set_axis_lock(PS3DE::BodyAxis p_axis, bool p_lock) {
	if (p_lock) {
		locked_axis |= p_axis;
	} else {
		locked_axis &= (~p_axis);
	}
	PhysicsServer3D::body_set_axis_lock(get_rid(), p_axis, p_lock);
}

bool PhysicsBody3D::get_axis_lock(PS3DE::BodyAxis p_axis) const {
	return (locked_axis & p_axis) != 0;
}

void PhysicsBody3D::add_collision_exception_with(Node *rp_node) {
	ERR_FAIL_NULL(rp_node);
	PhysicsBody3D *other = node_as_physics_body_3d(rp_node);
	ERR_FAIL_NULL_MSG(other, "Collision exception target must be a PhysicsBody3D.");
	PhysicsServer3D::body_add_collision_exception(get_rid(), other->get_rid());
}

void PhysicsBody3D::remove_collision_exception_with(Node *rp_node) {
	ERR_FAIL_NULL(rp_node);
	PhysicsBody3D *other = node_as_physics_body_3d(rp_node);
	ERR_FAIL_NULL_MSG(other, "Collision exception target must be a PhysicsBody3D.");
	PhysicsServer3D::body_remove_collision_exception(get_rid(), other->get_rid());
}

// Static / Animatable / Rigid API.

void PhysicsBody3D::set_physics_material_override(const Ref<PhysicsMaterial> &p_physics_material_override) {
	physics_material_override = p_physics_material_override;
}

void PhysicsBody3D::set_sync_to_physics(bool p_enable) {
	if (sync_to_physics == p_enable) {
		return;
	}
	sync_to_physics = p_enable;
	if (is_inside_tree()) {
		_update_kinematic_motion();
	}
}

void PhysicsBody3D::set_lock_rotation_enabled(bool p_lock_rotation) {
	if (lock_rotation == p_lock_rotation) {
		return;
	}
	lock_rotation = p_lock_rotation;
	_apply_server_body_mode();
}

void PhysicsBody3D::set_freeze_enabled(bool p_freeze) {
	if (freeze == p_freeze) {
		return;
	}
	freeze = p_freeze;
	_apply_server_body_mode();
}

void PhysicsBody3D::set_freeze_mode(FreezeMode p_freeze_mode) {
	if (freeze_mode == p_freeze_mode) {
		return;
	}
	freeze_mode = p_freeze_mode;
	_apply_server_body_mode();
}

void PhysicsBody3D::set_mass(real_t p_mass) {
	ERR_FAIL_COND(p_mass <= 0);
	mass = p_mass;
}

real_t PhysicsBody3D::get_inverse_mass() const {
	if (mode == MODE_RIGID || mode == MODE_VEHICLE || mode == MODE_PHYSICAL_BONE) {
		return mass > 0.0f ? (1.0f / mass) : 0.0f;
	}
	return 0.0f;
}

Vector3 PhysicsBody3D::get_linear_velocity() const {
	if (mode == MODE_CHARACTER) {
		return cm_real_velocity;
	}
	if (mode == MODE_STATIC) {
		return constant_linear_velocity;
	}
	return linear_velocity;
}

void PhysicsBody3D::set_axis_velocity(const Vector3 &p_axis) {
	PhysicsServer3D::body_set_axis_velocity(get_rid(), p_axis);
}

Vector3 PhysicsBody3D::get_angular_velocity() const {
	if (mode == MODE_STATIC) {
		return constant_angular_velocity;
	}
	return angular_velocity;
}

void PhysicsBody3D::set_use_custom_integrator(bool p_enable) {
	if (custom_integrator == p_enable) {
		return;
	}
	custom_integrator = p_enable;
	PhysicsServer3D::body_set_omit_force_integration(get_rid(), p_enable);
}

void PhysicsBody3D::set_max_contacts_reported(int p_amount) {
	ERR_FAIL_INDEX_MSG(p_amount, PS3DC::MAX_CONTACTS_REPORTED_3D_MAX, "Max contacts reported allocates memory and must not be set too high.");
	max_contacts_reported = p_amount;
	PhysicsServer3D::body_set_max_contacts_reported(get_rid(), p_amount);
}

void PhysicsBody3D::set_use_continuous_collision_detection(bool p_enable) {
	ccd = p_enable;
	PhysicsServer3D::body_set_enable_continuous_collision_detection(get_rid(), p_enable);
}

void PhysicsBody3D::apply_central_impulse(const Vector3 &p_impulse) {
	PhysicsServer3D::body_apply_central_impulse(get_rid(), p_impulse);
}

void PhysicsBody3D::apply_impulse(const Vector3 &p_impulse, const Vector3 &p_position) {
	PhysicsServer3D::body_apply_impulse(get_rid(), p_impulse, p_position);
}

void PhysicsBody3D::apply_torque_impulse(const Vector3 &p_impulse) {
	PhysicsServer3D::body_apply_torque_impulse(get_rid(), p_impulse);
}

void PhysicsBody3D::apply_central_force(const Vector3 &p_force) {
	PhysicsServer3D::body_apply_central_force(get_rid(), p_force);
}

void PhysicsBody3D::apply_force(const Vector3 &p_force, const Vector3 &p_position) {
	PhysicsServer3D::body_apply_force(get_rid(), p_force, p_position);
}

void PhysicsBody3D::apply_torque(const Vector3 &p_torque) {
	PhysicsServer3D::body_apply_torque(get_rid(), p_torque);
}

void PhysicsBody3D::add_constant_central_force(const Vector3 &p_force) {
	PhysicsServer3D::body_add_constant_central_force(get_rid(), p_force);
}

void PhysicsBody3D::add_constant_force(const Vector3 &p_force, const Vector3 &p_position) {
	PhysicsServer3D::body_add_constant_force(get_rid(), p_force, p_position);
}

void PhysicsBody3D::add_constant_torque(const Vector3 &p_torque) {
	PhysicsServer3D::body_add_constant_torque(get_rid(), p_torque);
}

void PhysicsBody3D::set_constant_force(const Vector3 &p_force) {
	PhysicsServer3D::body_set_constant_force(get_rid(), p_force);
}

Vector3 PhysicsBody3D::get_constant_force() const {
	return PhysicsServer3D::body_get_constant_force(get_rid());
}

void PhysicsBody3D::set_constant_torque(const Vector3 &p_torque) {
	PhysicsServer3D::body_set_constant_torque(get_rid(), p_torque);
}

Vector3 PhysicsBody3D::get_constant_torque() const {
	return PhysicsServer3D::body_get_constant_torque(get_rid());
}

// CharacterMover3D

void PhysicsBody3D::_set_collision_direction(const PS3DT::MotionResult &p_result, uint8_t &r_state, uint8_t p_apply_state) {
	r_state = 0;
	if (cm_motion_mode == MOTION_MODE_GROUNDED && cm_up_direction != Vector3()) {
		for (int i = tuple_get<6>(p_result) - 1; i >= 0; i--) {
			const Vector3 &col_normal = tuple_get<5>(p_result)[i].first.first[1];
			real_t floor_angle = Math::acos(col_normal.dot(cm_up_direction));
			if (floor_angle <= cm_floor_max_angle + 0.01f) {
				r_state |= CM_FLOOR_BIT;
				if (p_apply_state & CM_FLOOR_BIT) {
					cm_floor_normal = col_normal;
				}
			} else if (floor_angle >= (Math::PI - cm_floor_max_angle - 0.01f)) {
				r_state |= CM_CEILING_BIT;
				if (p_apply_state & CM_CEILING_BIT) {
					cm_ceiling_normal = col_normal;
				}
			} else {
				r_state |= CM_WALL_BIT;
				if (p_apply_state & CM_WALL_BIT) {
					cm_wall_normal = col_normal;
				}
			}
		}
	} else {
		if (tuple_get<6>(p_result) > 0) {
			r_state |= CM_WALL_BIT;
			if (p_apply_state & CM_WALL_BIT) {
				cm_wall_normal = tuple_get<5>(p_result)[0].first.first[1];
			}
		}
	}
}

void PhysicsBody3D::apply_floor_snap() {
	if (cm_flags & CM_FLOOR_BIT) {
		return;
	}

	real_t length = MAX(cm_floor_snap_length, cm_margin);
	PS3DT::MotionParameters parameters = PS3DT::make_motion_params(get_global_transform(), -cm_up_direction * length, cm_margin);
	tuple_get<3>(parameters) = 4;
	tuple_get<6>(parameters) = true;
	tuple_get<4>(parameters) = true;

	PS3DT::MotionResult result;
	if (move_and_collide(parameters, result, true, false)) {
		uint8_t result_state = 0;
		_set_collision_direction(result, result_state, CM_FLOOR_BIT);

		if (result_state & CM_FLOOR_BIT) {
			cm_flags |= CM_FLOOR_BIT;
			if (tuple_get<0>(result).length() > cm_margin) {
				tuple_get<0>(result) = cm_up_direction * cm_up_direction.dot(tuple_get<0>(result));
			} else {
				tuple_get<0>(result) = Vector3();
			}
			tuple_get<0>(parameters).origin += tuple_get<0>(result);
			set_global_transform(tuple_get<0>(parameters));
		}
	}
}

void PhysicsBody3D::_snap_on_floor(bool p_was_on_floor, bool p_vel_dir_facing_up) {
	if ((cm_flags & CM_FLOOR_BIT) || !p_was_on_floor || p_vel_dir_facing_up) {
		return;
	}
	apply_floor_snap();
}

bool PhysicsBody3D::_on_floor_if_snapped(bool p_was_on_floor, bool p_vel_dir_facing_up) {
	if (cm_up_direction == Vector3() || (cm_flags & CM_FLOOR_BIT) || !p_was_on_floor || p_vel_dir_facing_up) {
		return false;
	}

	real_t length = MAX(cm_floor_snap_length, cm_margin);
	PS3DT::MotionParameters parameters = PS3DT::make_motion_params(get_global_transform(), -cm_up_direction * length, cm_margin);
	tuple_get<3>(parameters) = 4;
	tuple_get<6>(parameters) = true;
	tuple_get<4>(parameters) = true;

	PS3DT::MotionResult result;
	if (move_and_collide(parameters, result, true, false)) {
		uint8_t result_state = 0;
		_set_collision_direction(result, result_state, 0);
		return (result_state & CM_FLOOR_BIT) != 0;
	}
	return false;
}

bool PhysicsBody3D::move_and_slide() {
	double delta = Engine::is_in_physics_frame() ? get_physics_process_delta_time() : get_process_delta_time();
	if (delta <= 0.0) {
		return false;
	}

	Transform3D gt = get_global_transform();
	cm_previous_position = gt.origin;

	bool was_on_floor = (cm_flags & CM_FLOOR_BIT) != 0;
	cm_flags = 0;
	cm_motion_results.clear();
	cm_last_motion = Vector3();

	Vector3 motion = cm_velocity * delta;
	for (int iteration = 0; iteration < cm_max_slides; ++iteration) {
		PS3DT::MotionParameters parameters = PS3DT::make_motion_params(get_global_transform(), motion, cm_margin);
		tuple_get<3>(parameters) = 6;
		tuple_get<6>(parameters) = true;

		PS3DT::MotionResult result;
		bool collided = move_and_collide(parameters, result, false, false);
		cm_last_motion = tuple_get<0>(result);

		if (collided) {
			cm_motion_results.push_back(result);
			uint8_t step_flags = 0;
			_set_collision_direction(result, step_flags);
			cm_flags |= step_flags;

			if (tuple_get<1>(result).is_zero_approx()) {
				break;
			}
			const Vector3 &hit_normal = tuple_get<5>(result)[0].first.first[1];
			motion = tuple_get<1>(result).slide(hit_normal);
			cm_velocity = cm_velocity.slide(hit_normal);
		} else {
			break;
		}
	}

	if (cm_motion_mode == MOTION_MODE_GROUNDED) {
		bool vel_dir_facing_up = cm_velocity.dot(cm_up_direction) > 0;
		_snap_on_floor(was_on_floor, vel_dir_facing_up);
	}

	cm_real_velocity = (get_global_transform().origin - cm_previous_position) / delta;
	return !cm_motion_results.is_empty();
}

void PhysicsBody3D::set_up_direction(const Vector3 &p_up_direction) {
	ERR_FAIL_COND_MSG(p_up_direction == Vector3(), "up_direction can't be equal to Vector3.ZERO, consider using Floating motion mode instead.");
	cm_up_direction = p_up_direction.normalized();
}

real_t PhysicsBody3D::get_floor_angle(const Vector3 &p_up_direction) const {
	ERR_FAIL_COND_V(p_up_direction == Vector3(), 0.0f);
	return Math::acos(cm_floor_normal.dot(p_up_direction));
}

PS3DT::MotionResult PhysicsBody3D::get_slide_collision(int p_bounce) const {
	ERR_FAIL_INDEX_V(p_bounce, cm_motion_results.size(), PS3DT::MotionResult());
	return cm_motion_results[p_bounce];
}

void PhysicsBody3D::set_max_slides(int p_max_slides) {
	ERR_FAIL_COND(p_max_slides < 1);
	cm_max_slides = p_max_slides;
}

void PhysicsBody3D::set_floor_snap_length(real_t p_floor_snap_length) {
	ERR_FAIL_COND(p_floor_snap_length < 0);
	cm_floor_snap_length = p_floor_snap_length;
}

// VehicleRig3D


void PhysicsBody3D::_update_wheel_transform(VehicleWheel3D &wheel, PhysicsDirectBodyState3D *s) {
	wheel.rc_isInContact = false;
	Transform3D chassisTrans = s->get_transform();
	wheel.rc_hardPointWS = chassisTrans.xform(wheel.m_chassisConnectionPointCS);
	wheel.rc_wheelDirectionWS = chassisTrans.get_basis().xform(wheel.m_wheelDirectionCS).normalized();
	wheel.rc_wheelAxleWS = chassisTrans.get_basis().xform(wheel.m_wheelAxleCS).normalized();
}

void PhysicsBody3D::_update_wheel(int p_idx, PhysicsDirectBodyState3D *s) {
	VehicleWheel3D &wheel = *vr_wheels[p_idx];
	_update_wheel_transform(wheel, s);

	Vector3 up = -wheel.rc_wheelDirectionWS;
	const Vector3 &right = wheel.rc_wheelAxleWS;
	Vector3 fwd = up.cross(right).normalized();

	Vector3 origin = wheel.rc_hardPointWS + wheel.rc_wheelDirectionWS * wheel.rc_suspensionLength;

	if (is_physics_interpolated_and_enabled()) {
		wheel.fti_curr.first = Pair<Vector3, Vector3>(up, right);
		wheel.fti_curr.second = Pair<Vector3, real_t>(origin, wheel.m_steering);
		if (wheel.fti_unset || wheel.fti_reset_queued) {
			wheel.fti_unset = false;
			wheel.fti_reset_queued = false;
			wheel.fti_pump();
		}
	}

	Basis steeringMat(up, wheel.m_steering);
	Basis rotatingMat(right, wheel.m_rotation);
	Basis basis2(right[0], up[0], fwd[0], right[1], up[1], fwd[1], right[2], up[2], fwd[2]);

	wheel.m_worldTransform.set_basis(steeringMat * rotatingMat * basis2);
	wheel.m_worldTransform.set_origin(origin);
}

void PhysicsBody3D::_update_vehicle_suspension(PhysicsDirectBodyState3D *s) {
	for (int w_it = 0; w_it < vr_wheels.size(); w_it++) {
		VehicleWheel3D &wheel_info = *vr_wheels[w_it];
		if (wheel_info.rc_isInContact) {
			real_t length_diff = wheel_info.m_suspensionRestLength - wheel_info.rc_suspensionLength;
			real_t force = wheel_info.m_suspensionStiffness * length_diff * wheel_info.m_clippedInvContactDotSuspension;

			real_t projected_rel_vel = wheel_info.m_suspensionRelativeVelocity;
			real_t susp_damping = projected_rel_vel < 0.0f ? wheel_info.m_wheelsDampingCompression : wheel_info.m_wheelsDampingRelaxation;
			force -= susp_damping * projected_rel_vel;

			wheel_info.m_wheelsSuspensionForce = MAX(force * mass, real_t(0.0));
		} else {
			wheel_info.m_wheelsSuspensionForce = 0.0f;
		}
	}
}

void PhysicsBody3D::_resolve_single_bilateral(PhysicsDirectBodyState3D *s, const Vector3 &pos1,
		PhysicsBody3D *body2, const Vector3 &pos2, const Vector3 &normal, real_t &impulse, real_t p_rollInfluence) {
	if (normal.length_squared() > real_t(1.1)) {
		impulse = 0.0f;
		return;
	}

	Vector3 rel_pos1 = pos1 - s->get_transform().origin;
	Vector3 rel_pos2 = body2 ? (pos2 - body2->get_global_transform().origin) : Vector3();

	Vector3 vel1 = s->get_linear_velocity() + s->get_angular_velocity().cross(rel_pos1);
	Vector3 vel2 = body2 ? (body2->get_linear_velocity() + body2->get_angular_velocity().cross(rel_pos2)) : Vector3();
	real_t rel_vel = normal.dot(vel1 - vel2);

	real_t b2invmass = body2 ? body2->get_inverse_mass() : 0.0f;
	real_t contactDamping = 0.2f;
	if (p_rollInfluence > 0.0f) {
		contactDamping = MIN(contactDamping, s->get_step() / p_rollInfluence);
	}

	real_t massTerm = 1.0f / ((1.0f / mass) + b2invmass);
	impulse = -contactDamping * rel_vel * massTerm;
}

real_t PhysicsBody3D::_calc_rolling_friction(PhysicsDirectBodyState3D *s, PhysicsBody3D *body1,
		const Vector3 &contactPosWorld, const Vector3 &frictionDirectionWorld, real_t maxImpulse) {
	Vector3 r0 = contactPosWorld - s->get_transform().origin;
	Vector3 c0 = r0.cross(frictionDirectionWorld);
	Vector3 vec = s->get_inverse_inertia_tensor().xform_inv(c0).cross(r0);
	real_t denom0 = s->get_inverse_mass() + frictionDirectionWorld.dot(vec);
	real_t jacDiagABInv = denom0 != 0.0f ? (1.0f / denom0) : 0.0f;

	Vector3 rel_pos2 = body1 ? (contactPosWorld - body1->get_global_transform().origin) : Vector3();
	Vector3 vel1 = s->get_linear_velocity() + s->get_angular_velocity().cross(r0);
	Vector3 vel2 = body1 ? (body1->get_linear_velocity() + body1->get_angular_velocity().cross(rel_pos2)) : Vector3();

	real_t vrel = frictionDirectionWorld.dot(vel1 - vel2);
	real_t j1 = -vrel * jacDiagABInv;
	return CLAMP(j1, -maxImpulse, maxImpulse);
}

void PhysicsBody3D::_update_vehicle_friction(PhysicsDirectBodyState3D *s) {
	int numWheel = vr_wheels.size();
	if (!numWheel) {
		return;
	}

	vr_forward_ws.resize(numWheel);
	vr_axle.resize(numWheel);
	vr_forward_impulse.resize(numWheel);
	vr_side_impulse.resize(numWheel);

	for (int i = 0; i < numWheel; i++) {
		vr_side_impulse.write[i] = 0.0f;
		vr_forward_impulse.write[i] = 0.0f;

		VehicleWheel3D &wheelInfo = *vr_wheels[i];
		if (wheelInfo.rc_isInContact) {
			Basis wheelBasis0 = wheelInfo.m_worldTransform.basis;
			vr_axle.write[i] = wheelBasis0.get_column(Vector3::AXIS_X);
			const Vector3 &surfNormalWS = wheelInfo.rc_contactNormalWS;
			real_t proj = vr_axle[i].dot(surfNormalWS);
			vr_axle.write[i] = (vr_axle[i] - surfNormalWS * proj).normalized();
			vr_forward_ws.write[i] = surfNormalWS.cross(vr_axle[i]).normalized();

			_resolve_single_bilateral(s, wheelInfo.rc_contactPointWS,
					wheelInfo.rc_groundObject,
					wheelInfo.rc_contactPointWS, vr_axle[i], vr_side_impulse.write[i],
					wheelInfo.m_rollInfluence);
		}
	}

	bool sliding = false;
	for (int wheel = 0; wheel < numWheel; wheel++) {
		VehicleWheel3D &wheelInfo = *vr_wheels[wheel];
		real_t rollingFriction = 0.0f;
		if (wheelInfo.rc_isInContact) {
			if (wheelInfo.m_engineForce != 0.0f) {
				rollingFriction = -wheelInfo.m_engineForce * s->get_step();
			} else {
				real_t maxImpulse = wheelInfo.m_brake ? wheelInfo.m_brake : 0.0f;
				rollingFriction = _calc_rolling_friction(s, wheelInfo.rc_groundObject,
						wheelInfo.rc_contactPointWS, vr_forward_ws[wheel], maxImpulse);
			}
		}

		vr_forward_impulse.write[wheel] = 0.0f;
		wheelInfo.m_skidInfo = 1.0f;

		if (wheelInfo.rc_isInContact) {
			real_t maximp = wheelInfo.m_wheelsSuspensionForce * s->get_step() * wheelInfo.m_frictionSlip;
			real_t maximpSquared = maximp * maximp;
			vr_forward_impulse.write[wheel] = rollingFriction;

			real_t x = vr_forward_impulse[wheel] * 0.5f;
			real_t y = vr_side_impulse[wheel];
			real_t impulseSquared = x * x + y * y;
			if (impulseSquared > maximpSquared) {
				sliding = true;
				wheelInfo.m_skidInfo *= maximp / Math::sqrt(impulseSquared);
			}
		}
	}

	if (sliding) {
		for (int wheel = 0; wheel < numWheel; wheel++) {
			if (vr_side_impulse[wheel] != 0.0f && vr_wheels[wheel]->m_skidInfo < 1.0f) {
				vr_forward_impulse.write[wheel] *= vr_wheels[wheel]->m_skidInfo;
				vr_side_impulse.write[wheel] *= vr_wheels[wheel]->m_skidInfo;
			}
		}
	}

	for (int wheel = 0; wheel < numWheel; wheel++) {
		VehicleWheel3D &wheelInfo = *vr_wheels[wheel];
		Vector3 rel_pos = wheelInfo.rc_contactPointWS - s->get_transform().origin;
		if (vr_forward_impulse[wheel] != 0.0f) {
			s->apply_impulse(vr_forward_ws[wheel] * vr_forward_impulse[wheel], rel_pos);
		}
		if (vr_side_impulse[wheel] != 0.0f) {
			Vector3 sideImp = vr_axle[wheel] * vr_side_impulse[wheel];
			Vector3 vChassisWorldUp = s->get_transform().basis.transposed()[1];
			rel_pos -= vChassisWorldUp * (vChassisWorldUp.dot(rel_pos) * (1.0f - wheelInfo.m_rollInfluence));
			s->apply_impulse(sideImp, rel_pos);
		}
	}
}

real_t PhysicsBody3D::_vehicle_ray_cast(int p_idx, PhysicsDirectBodyState3D *s) {
	VehicleWheel3D &wheel = *vr_wheels[p_idx];
	_update_wheel_transform(wheel, s);

	real_t raylen = wheel.m_suspensionRestLength + wheel.m_wheelRadius;
	Vector3 rayvector = wheel.rc_wheelDirectionWS * raylen;
	const Vector3 &source = wheel.rc_hardPointWS;
	wheel.rc_contactPointWS = source + rayvector;

	PhysicsDirectSpaceState3D *ss = s->get_space_state();
	if (ss) {
		PS3DT::RayParameters ray_params = make_physics_ray_params<Vector3>();
		tuple_get<0>(ray_params) = source;
		tuple_get<1>(ray_params) = source + rayvector;
		tuple_get<2>(ray_params) = vr_exclude;
		tuple_get<3>(ray_params) = collision_state.collision_mask;

		PS3DT::RayResult rr = make_physics_ray_result<Vector3>();
		if (ss->intersect_ray(ray_params, rr)) {
			real_t param = source.distance_to(tuple_get<0>(rr)) / raylen;
			wheel.rc_contactNormalWS = tuple_get<1>(rr);
			wheel.rc_isInContact = true;
			wheel.rc_groundObject = nullptr;
			real_t hit_dist = param * raylen;
			wheel.rc_suspensionLength = CLAMP(hit_dist - wheel.m_wheelRadius, wheel.m_suspensionRestLength - wheel.m_maxSuspensionTravel, wheel.m_suspensionRestLength + wheel.m_maxSuspensionTravel);
			wheel.rc_contactPointWS = tuple_get<0>(rr);
			wheel._update(s);
			return hit_dist;
		}
	}

	wheel.rc_suspensionLength = wheel.m_suspensionRestLength;
	wheel.rc_groundObject = nullptr;
	wheel._update(s);
	return -1.0f;
}

void PhysicsBody3D::_update_vehicle_process_mode() {
	set_process_internal(is_physics_interpolated_and_enabled());
}

void PhysicsBody3D::_step_vehicle(PhysicsDirectBodyState3D *p_state) {
	real_t step = p_state->get_step();
	bool use_fti = is_physics_interpolated_and_enabled();

	for (int i = 0; i < vr_wheels.size(); i++) {
		_update_wheel(i, p_state);
	}

	for (int i = 0; i < vr_wheels.size(); i++) {
		_vehicle_ray_cast(i, p_state);
		if (!use_fti) {
			vr_wheels[i]->set_transform(p_state->get_transform().inverse() * vr_wheels[i]->m_worldTransform);
		}
	}

	_update_vehicle_suspension(p_state);

	for (int i = 0; i < vr_wheels.size(); i++) {
		VehicleWheel3D &wheel = *vr_wheels[i];
		real_t suspensionForce = MIN(wheel.m_wheelsSuspensionForce, wheel.m_maxSuspensionForce);
		Vector3 impulse = wheel.rc_contactNormalWS * suspensionForce * step;
		Vector3 relative_position = wheel.rc_contactPointWS - p_state->get_transform().origin;
		p_state->apply_impulse(impulse, relative_position);
	}

	_update_vehicle_friction(p_state);

	for (int i = 0; i < vr_wheels.size(); i++) {
		VehicleWheel3D &wheel = *vr_wheels[i];
		Vector3 relpos = wheel.rc_hardPointWS - p_state->get_transform().origin;
		Vector3 vel = p_state->get_linear_velocity() + p_state->get_angular_velocity().cross(relpos);

		if (wheel.rc_isInContact) {
			const Transform3D &chassisWorldTransform = p_state->get_transform();
			Vector3 fwd(chassisWorldTransform.basis[0][Vector3::AXIS_Z],
					chassisWorldTransform.basis[1][Vector3::AXIS_Z],
					chassisWorldTransform.basis[2][Vector3::AXIS_Z]);
			if (wheel.steers) {
				fwd = Basis(Vector3(0, 1, 0), wheel.m_steering).xform(fwd);
			}
			real_t proj = fwd.dot(wheel.rc_contactNormalWS);
			fwd = (fwd - wheel.rc_contactNormalWS * proj).normalized();
			wheel.m_deltaRotation = (fwd.dot(vel) * step) / wheel.m_wheelRadius;
		}

		wheel.m_rotation += wheel.m_deltaRotation;
		if (use_fti) {
			wheel.fti_rotate(wheel.m_deltaRotation);
		}
		wheel.m_rpm = ((wheel.m_deltaRotation / step) * 60.0f) / Math::TAU;
		wheel.m_deltaRotation *= 0.99f;
	}
}

void PhysicsBody3D::set_engine_force(real_t p_engine_force) {
	vr_engine_force = p_engine_force;
	for (int i = 0; i < vr_wheels.size(); i++) {
		if (vr_wheels[i]->engine_traction) {
			vr_wheels[i]->m_engineForce = p_engine_force;
		}
	}
}

void PhysicsBody3D::set_brake(real_t p_brake) {
	vr_brake = p_brake;
	for (int i = 0; i < vr_wheels.size(); i++) {
		vr_wheels[i]->m_brake = p_brake;
	}
}

void PhysicsBody3D::set_steering(real_t p_steering) {
	vr_steering = p_steering;
	for (int i = 0; i < vr_wheels.size(); i++) {
		if (vr_wheels[i]->steers) {
			vr_wheels[i]->m_steering = p_steering;
		}
	}
}

// PhysicalBoneState3D

PhysicalBoneSimulator3D *PhysicsBody3D::get_simulator() const {
	return node_as_physical_bone_simulator_3d(get_parent());
}

void PhysicsBody3D::set_body_offset(const Transform3D &p_offset) {
	pbs_body_offset = p_offset;
	pbs_body_offset_inverse = p_offset.affine_inverse();
	if (get_simulator()) {
		pbs_joint_offset.origin = pbs_body_offset_inverse.origin;
	}
}

void PhysicsBody3D::set_simulate_physics(bool p_simulate) {
	if (pbs_simulate_physics == p_simulate) {
		return;
	}
	pbs_simulate_physics = p_simulate;
	reset_physics_simulation_state();
}

void PhysicsBody3D::reset_physics_simulation_state() {
	if (pbs_simulate_physics) {
		_start_bone_physics_simulation();
	} else {
		_stop_bone_physics_simulation();
	}
}

void PhysicsBody3D::_start_bone_physics_simulation() {
	if (pbs_internal_simulate_physics) {
		return;
	}
	pbs_internal_simulate_physics = true;
	_apply_server_body_mode();
}

void PhysicsBody3D::_stop_bone_physics_simulation() {
	if (!pbs_internal_simulate_physics) {
		return;
	}
	pbs_internal_simulate_physics = false;
	_apply_server_body_mode();
}

#ifdef TOOLS_ENABLED
Transform3D PhysicsBody3D::get_global_gizmo_transform() const {
	if (mode == MODE_PHYSICAL_BONE && pbs_gizmo_move_joint) {
		return get_global_transform() * pbs_joint_offset;
	}
	return Node3D::get_global_gizmo_transform();
}

Transform3D PhysicsBody3D::get_local_gizmo_transform() const {
	if (mode == MODE_PHYSICAL_BONE && pbs_gizmo_move_joint) {
		return get_transform() * pbs_joint_offset;
	}
	return Node3D::get_local_gizmo_transform();
}
#endif

PackedStringArray PhysicsBody3D::get_configuration_warnings() const {
	PackedStringArray warnings = Node3D::get_configuration_warnings();

	if (!collision_state.has_any_shapes()) {
		warnings.push_back(RTR("This node has no shape, so it can't collide or interact with other objects.\nConsider adding an inline Shape3D or a CollisionShape3D / CollisionPolygon3D child."));
	}

	if (SceneTree::is_fti_enabled_in_project() && !is_physics_interpolated()) {
		warnings.push_back(RTR("PhysicsBody3D will not work correctly on a non-interpolated branch of the SceneTree.\nCheck the node's inherited physics_interpolation_mode."));
	}

	if (mode == MODE_RIGID || mode == MODE_VEHICLE) {
		Vector3 scale = get_transform().get_basis().get_scale();
		if (Math::abs(scale.x - 1.0f) > 0.05f || Math::abs(scale.y - 1.0f) > 0.05f || Math::abs(scale.z - 1.0f) > 0.05f) {
			warnings.push_back(RTR("Scale changes to Rigid/Vehicle PhysicsBody3D will be overridden by the physics engine when running.\nPlease change the size in collision shapes instead."));
		}
	}

	return warnings;
}

#include "servers/display/display_server.hh"

#include "servers/display/display_server.hh"

#include "servers/display/display_server.hh"

// ---------------------------------------------------------------------------
// PhysicalBoneSimulator3D (flattened into SkeletonModifier3D)
// ---------------------------------------------------------------------------

void SkeletonModifier3D::_bone_pose_updated(Skeleton3D *p_skeleton, int p_bone_id) {
	(void)p_skeleton;
	ERR_FAIL_UNSIGNED_INDEX((uint32_t)p_bone_id, 0u);
}

void SkeletonModifier3D::_pbs_set_active(bool p_active) { (void)p_active; }

bool SkeletonModifier3D::is_simulating_physics() const {
	return _ensure_physical_bone_state()->simulating;
}

int SkeletonModifier3D::get_bone_count() const {
	return 0;
}

PhysicsBody3D *SkeletonModifier3D::get_physical_bone(int p_bone) {
	ERR_FAIL_INDEX_V(p_bone, 0, nullptr);
	return nullptr;
}

PhysicsBody3D *SkeletonModifier3D::get_physical_bone_parent(int p_bone) {
	ERR_FAIL_INDEX_V(p_bone, 0, nullptr);
	return nullptr;
}

Transform3D SkeletonModifier3D::get_bone_global_pose(int p_bone) const {
	ERR_FAIL_INDEX_V(p_bone, 0, Transform3D());
	return Transform3D();
}

void SkeletonModifier3D::set_bone_global_pose(int p_bone, const Transform3D &p_pose) {
	(void)p_pose;
	ERR_FAIL_INDEX(p_bone, 0);
}

void SkeletonModifier3D::_pbs_skeleton_changed(Skeleton3D *p_old_skeleton, Skeleton3D *p_new_skeleton) {
	(void)p_old_skeleton;
	(void)p_new_skeleton;
}

#include "servers/display/display_server.hh"

#include "servers/display/display_server.hh"
#include "servers/display/display_server.hh"

// ---------------------------------------------------------------------------
// CollisionState3D
// ---------------------------------------------------------------------------

void CollisionState3D::init(bool p_area, PS3DE::BodyMode p_mode) {
	area = p_area;
	body_mode = p_mode;
	if (area) {
		rid = PhysicsServer3D::area_create();
	} else {
		rid = PhysicsServer3D::body_create();
		PhysicsServer3D::body_set_mode(rid, body_mode);
	}
}

void CollisionState3D::free_rid() {
	clear_debug_shapes();
	if (rid.is_valid() && PhysicsServer3D::is_initialized()) {
		PhysicsServer3D::free_rid(rid);
	}
	rid = RID();
}

void CollisionState3D::clear_debug_shapes() {
	if (!Renderer::data) {
		debug_shapes_count = 0;
		return;
	}
	for (KeyValue<uint32_t, ShapeData> &E : shapes) {
		ShapeData &sd = E.value;
		for (int i = 0; i < sd.second.first.size(); i++) {
			if (sd.second.first[i].first.is_valid()) {
				Renderer::free_rid(sd.second.first[i].first);
				sd.second.first.write[i].first = RID();
			}
		}
	}
	debug_shapes_count = 0;
}

void CollisionState3D::on_transform_changed(const Node3D *p_owner) {
	if (debug_shapes_count > 0 && !debug_shape_old_transform.is_equal_approx(p_owner->get_global_transform())) {
		debug_shape_old_transform = p_owner->get_global_transform();
		for (KeyValue<uint32_t, ShapeData> &E : shapes) {
			ShapeData &sd = E.value;
			if (sd.second.second) {
				continue;
			}
			const ShapeBase *shape_bases = sd.second.first.ptr();
			for (int i = 0; i < sd.second.first.size(); i++) {
				if (shape_bases[i].first.is_null()) {
					continue;
				}
				Renderer::instance_set_transform(shape_bases[i].first, debug_shape_old_transform * sd.first.first);
			}
		}
	}
}

void CollisionState3D::handle_notification(Node3D *p_owner, int p_what) {
	switch (p_what) {
		case Node::NOTIFICATION_ENTER_TREE: {
			p_owner->set_notify_transform(true);
			if (area) {
				PhysicsServer3D::area_set_transform(rid, p_owner->get_global_transform());
			}
			if (p_owner->is_enabled() && p_owner->get_world_3d().is_valid()) {
				RID space = p_owner->get_world_3d()->get_space();
				if (area) {
					PhysicsServer3D::area_set_space(rid, space);
				} else {
					PhysicsServer3D::body_set_space(rid, space);
					PhysicsDirectBodyState3D *st = PhysicsServer3D::body_get_direct_state(rid);
					if (st) {
						st->set_transform(p_owner->get_global_transform());
					}
				}
			}
			update_pickable(p_owner);
		} break;
		case Node3D::NOTIFICATION_TRANSFORM_CHANGED: {
			on_transform_changed(p_owner);
			if (!only_update_transform_changes) {
				if (area) {
					PhysicsServer3D::area_set_transform(rid, p_owner->get_global_transform());
				} else {
					PhysicsDirectBodyState3D *st = PhysicsServer3D::body_get_direct_state(rid);
					if (st) {
						st->set_transform(p_owner->get_global_transform());
					}
				}
			}
		} break;
		case Node3D::NOTIFICATION_VISIBILITY_CHANGED: {
			update_pickable(p_owner);
		} break;
		case Node::NOTIFICATION_EXIT_TREE: {
			clear_debug_shapes();
			if (callback_lock == 0) {
				if (area) {
					PhysicsServer3D::area_set_space(rid, RID());
				} else {
					PhysicsServer3D::body_set_space(rid, RID());
				}
			}
		} break;
		case Node::NOTIFICATION_DISABLED: {
			apply_disabled(p_owner);
		} break;
		case Node::NOTIFICATION_ENABLED: {
			apply_enabled(p_owner);
		} break;
	}
}

void CollisionState3D::set_collision_layer(uint32_t p_layer) {
	collision_layer = p_layer;
	if (area) {
		PhysicsServer3D::area_set_collision_layer(rid, p_layer);
	} else {
		PhysicsServer3D::body_set_collision_layer(rid, p_layer);
	}
}

void CollisionState3D::set_collision_mask(uint32_t p_mask) {
	collision_mask = p_mask;
	if (area) {
		PhysicsServer3D::area_set_collision_mask(rid, p_mask);
	} else {
		PhysicsServer3D::body_set_collision_mask(rid, p_mask);
	}
}

void CollisionState3D::set_collision_layer_value(int p_layer_number, bool p_value) {
	ERR_FAIL_COND_MSG(p_layer_number < 1 || p_layer_number > 32, "Collision layer number must be between 1 and 32 inclusive.");
	uint32_t layer_new = collision_layer;
	if (p_value) {
		layer_new |= 1 << (p_layer_number - 1);
	} else {
		layer_new &= ~(1 << (p_layer_number - 1));
	}
	set_collision_layer(layer_new);
}

bool CollisionState3D::get_collision_layer_value(int p_layer_number) const {
	ERR_FAIL_COND_V_MSG(p_layer_number < 1 || p_layer_number > 32, false, "Collision layer number must be between 1 and 32 inclusive.");
	return collision_layer & (1 << (p_layer_number - 1));
}

void CollisionState3D::set_collision_mask_value(int p_layer_number, bool p_value) {
	ERR_FAIL_COND_MSG(p_layer_number < 1 || p_layer_number > 32, "Collision layer number must be between 1 and 32 inclusive.");
	uint32_t mask = collision_mask;
	if (p_value) {
		mask |= 1 << (p_layer_number - 1);
	} else {
		mask &= ~(1 << (p_layer_number - 1));
	}
	set_collision_mask(mask);
}

bool CollisionState3D::get_collision_mask_value(int p_layer_number) const {
	ERR_FAIL_COND_V_MSG(p_layer_number < 1 || p_layer_number > 32, false, "Collision layer number must be between 1 and 32 inclusive.");
	return collision_mask & (1 << (p_layer_number - 1));
}

void CollisionState3D::set_collision_priority(real_t p_priority) {
	collision_priority = p_priority;
	if (!area) {
		PhysicsServer3D::body_set_collision_priority(rid, p_priority);
	}
}

void CollisionState3D::set_disable_mode(Node3D *p_owner, DisableMode p_mode) {
	if (disable_mode == p_mode) {
		return;
	}
	bool disabled = p_owner->is_inside_tree() && !p_owner->is_enabled();
	if (disabled) {
		apply_enabled(p_owner);
	}
	disable_mode = p_mode;
	if (disabled) {
		apply_disabled(p_owner);
	}
}

void CollisionState3D::apply_disabled(Node3D *p_owner) {
	switch (disable_mode) {
		case DISABLE_MODE_REMOVE: {
			if (p_owner->is_inside_tree()) {
				if (callback_lock > 0) {
					ERR_PRINT("Disabling a collision node during a physics callback is not allowed.");
				} else {
					if (area) {
						PhysicsServer3D::area_set_space(rid, RID());
					} else {
						PhysicsServer3D::body_set_space(rid, RID());
					}
				}
			}
		} break;
		case DISABLE_MODE_MAKE_STATIC: {
			if (!area && (body_mode != PS3DE::BODY_MODE_STATIC)) {
				PhysicsServer3D::body_set_mode(rid, PS3DE::BODY_MODE_STATIC);
			}
		} break;
		case DISABLE_MODE_KEEP_ACTIVE: {
		} break;
	}
}

void CollisionState3D::apply_enabled(Node3D *p_owner) {
	switch (disable_mode) {
		case DISABLE_MODE_REMOVE: {
			if (p_owner->is_inside_tree() && p_owner->get_world_3d().is_valid()) {
				RID space = p_owner->get_world_3d()->get_space();
				if (area) {
					PhysicsServer3D::area_set_space(rid, space);
				} else {
					PhysicsServer3D::body_set_space(rid, space);
				}
			}
		} break;
		case DISABLE_MODE_MAKE_STATIC: {
			if (!area && (body_mode != PS3DE::BODY_MODE_STATIC)) {
				PhysicsServer3D::body_set_mode(rid, body_mode);
			}
		} break;
		case DISABLE_MODE_KEEP_ACTIVE: {
		} break;
	}
}

void CollisionState3D::set_body_mode(const Node3D *p_owner, PS3DE::BodyMode p_mode) {
	ERR_FAIL_COND(area);
	if (body_mode == p_mode) {
		return;
	}
	body_mode = p_mode;
	if (p_owner->is_inside_tree() && !p_owner->is_enabled() && (disable_mode == DISABLE_MODE_MAKE_STATIC)) {
		return;
	}
	PhysicsServer3D::body_set_mode(rid, p_mode);
}

void CollisionState3D::set_ray_pickable(const Node3D *p_owner, bool p_ray_pickable) {
	ray_pickable = p_ray_pickable;
	update_pickable(p_owner);
}

void CollisionState3D::update_pickable(const Node3D *p_owner) {
	if (!p_owner->is_inside_tree()) {
		return;
	}
	bool pick = ray_pickable && p_owner->is_visible_in_tree();
	if (area) {
		PhysicsServer3D::area_set_ray_pickable(rid, pick);
	} else {
		PhysicsServer3D::body_set_ray_pickable(rid, pick);
	}
}

// Inline shape slots.

int CollisionState3D::add_inline_shape(const Ref<Shape3D> &p_shape, const Transform3D &p_xform, bool p_disabled) {
	ShapeSlot slot;
	slot.first.first = p_xform;
	slot.first.second = p_shape;
	slot.second.first = p_disabled;
	slot.second.second = create_shape_owner();
	shape_owner_set_transform(slot.second.second, p_xform);
	shape_owner_set_disabled(slot.second.second, p_disabled);
	if (p_shape.is_valid()) {
		shape_owner_add_shape(slot.second.second, p_shape);
	}
	int idx = (int)inline_shapes.size();
	inline_shapes.push_back(slot);
	return idx;
}

void CollisionState3D::set_inline_shape(int p_index, const Ref<Shape3D> &p_shape) {
	ERR_FAIL_INDEX(p_index, (int)inline_shapes.size());
	ShapeSlot &slot = inline_shapes[p_index];
	slot.first.second = p_shape;
	shape_owner_clear_shapes(slot.second.second);
	if (p_shape.is_valid()) {
		shape_owner_add_shape(slot.second.second, p_shape);
	}
}

Ref<Shape3D> CollisionState3D::get_inline_shape(int p_index) const {
	ERR_FAIL_INDEX_V(p_index, (int)inline_shapes.size(), Ref<Shape3D>());
	return inline_shapes[p_index].first.second;
}

void CollisionState3D::set_inline_shape_transform(int p_index, const Transform3D &p_xform) {
	ERR_FAIL_INDEX(p_index, (int)inline_shapes.size());
	inline_shapes[p_index].first.first = p_xform;
	shape_owner_set_transform(inline_shapes[p_index].second.second, p_xform);
}

Transform3D CollisionState3D::get_inline_shape_transform(int p_index) const {
	ERR_FAIL_INDEX_V(p_index, (int)inline_shapes.size(), Transform3D());
	return inline_shapes[p_index].first.first;
}

void CollisionState3D::set_inline_shape_disabled(int p_index, bool p_disabled) {
	ERR_FAIL_INDEX(p_index, (int)inline_shapes.size());
	inline_shapes[p_index].second.first = p_disabled;
	shape_owner_set_disabled(inline_shapes[p_index].second.second, p_disabled);
}

bool CollisionState3D::is_inline_shape_disabled(int p_index) const {
	ERR_FAIL_INDEX_V(p_index, (int)inline_shapes.size(), false);
	return inline_shapes[p_index].second.first;
}

void CollisionState3D::remove_inline_shape(int p_index) {
	ERR_FAIL_INDEX(p_index, (int)inline_shapes.size());
	remove_shape_owner(inline_shapes[p_index].second.second);
	inline_shapes.remove_at(p_index);
}

void CollisionState3D::clear_inline_shapes() {
	for (uint32_t i = 0; i < inline_shapes.size(); i++) {
		remove_shape_owner(inline_shapes[i].second.second);
	}
	inline_shapes.clear();
}

// Shape owners.

uint32_t CollisionState3D::create_shape_owner(Node *p_owner) {
	uint32_t id = next_owner_id++;
	ShapeData sd;
	sd.first.second = p_owner;
	shapes[id] = sd;
	return id;
}

void CollisionState3D::remove_shape_owner(uint32_t p_owner) {
	ERR_FAIL_COND(!shapes.has(p_owner));
	shape_owner_clear_shapes(p_owner);
	shapes.erase(p_owner);
}

void CollisionState3D::get_shape_owners(List<uint32_t> *r_owners) const {
	for (const KeyValue<uint32_t, ShapeData> &E : shapes) {
		r_owners->push_back(E.key);
	}
}

PackedInt32Array CollisionState3D::get_shape_owners_array() const {
	PackedInt32Array ret;
	for (const KeyValue<uint32_t, ShapeData> &E : shapes) {
		ret.push_back(E.key);
	}
	return ret;
}

void CollisionState3D::shape_owner_set_transform(uint32_t p_owner, const Transform3D &p_transform) {
	ERR_FAIL_COND(!shapes.has(p_owner));
	ShapeData &sd = shapes[p_owner];
	sd.first.first = p_transform;
	for (int i = 0; i < sd.second.first.size(); i++) {
		if (area) {
			PhysicsServer3D::area_set_shape_transform(rid, sd.second.first[i].second.second, p_transform);
		} else {
			PhysicsServer3D::body_set_shape_transform(rid, sd.second.first[i].second.second, p_transform);
		}
	}
}

Transform3D CollisionState3D::shape_owner_get_transform(uint32_t p_owner) const {
	ERR_FAIL_COND_V(!shapes.has(p_owner), Transform3D());
	return shapes[p_owner].first.first;
}

void CollisionState3D::shape_owner_set_disabled(uint32_t p_owner, bool p_disabled) {
	ERR_FAIL_COND(!shapes.has(p_owner));
	ShapeData &sd = shapes[p_owner];
	if (sd.second.second == p_disabled) {
		return;
	}
	sd.second.second = p_disabled;
	for (int i = 0; i < sd.second.first.size(); i++) {
		if (area) {
			PhysicsServer3D::area_set_shape_disabled(rid, sd.second.first[i].second.second, p_disabled);
		} else {
			PhysicsServer3D::body_set_shape_disabled(rid, sd.second.first[i].second.second, p_disabled);
		}
	}
}

bool CollisionState3D::is_shape_owner_disabled(uint32_t p_owner) const {
	ERR_FAIL_COND_V(!shapes.has(p_owner), false);
	return shapes[p_owner].second.second;
}

void CollisionState3D::shape_owner_add_shape(uint32_t p_owner, const Ref<Shape3D> &p_shape) {
	ERR_FAIL_COND(!shapes.has(p_owner));
	ERR_FAIL_COND(p_shape.is_null());
	ShapeData &sd = shapes[p_owner];
	ShapeBase s(RID(), Pair<Ref<Shape3D>, int>(p_shape, total_subshapes));
	if (area) {
		PhysicsServer3D::area_add_shape(rid, p_shape->get_rid(), sd.first.first, sd.second.second);
	} else {
		PhysicsServer3D::body_add_shape(rid, p_shape->get_rid(), sd.first.first, sd.second.second);
	}
	sd.second.first.push_back(s);
	total_subshapes++;
}

int CollisionState3D::shape_owner_get_shape_count(uint32_t p_owner) const {
	ERR_FAIL_COND_V(!shapes.has(p_owner), 0);
	return shapes[p_owner].second.first.size();
}

Ref<Shape3D> CollisionState3D::shape_owner_get_shape(uint32_t p_owner, int p_shape) const {
	ERR_FAIL_COND_V(!shapes.has(p_owner), Ref<Shape3D>());
	ERR_FAIL_INDEX_V(p_shape, shapes[p_owner].second.first.size(), Ref<Shape3D>());
	return shapes[p_owner].second.first[p_shape].second.first;
}

int CollisionState3D::shape_owner_get_shape_index(uint32_t p_owner, int p_shape) const {
	ERR_FAIL_COND_V(!shapes.has(p_owner), -1);
	ERR_FAIL_INDEX_V(p_shape, shapes[p_owner].second.first.size(), -1);
	return shapes[p_owner].second.first[p_shape].second.second;
}

void CollisionState3D::shape_owner_remove_shape(uint32_t p_owner, int p_shape) {
	ERR_FAIL_COND(!shapes.has(p_owner));
	ERR_FAIL_INDEX(p_shape, shapes[p_owner].second.first.size());

	int index_to_remove = shapes[p_owner].second.first[p_shape].second.second;
	RID debug_rid = shapes[p_owner].second.first[p_shape].first;
	if (debug_rid.is_valid() && Renderer::data) {
		Renderer::free_rid(debug_rid);
		debug_shapes_count--;
	}
	if (area) {
		PhysicsServer3D::area_remove_shape(rid, index_to_remove);
	} else {
		PhysicsServer3D::body_remove_shape(rid, index_to_remove);
	}

	shapes[p_owner].second.first.remove_at(p_shape);

	for (KeyValue<uint32_t, ShapeData> &E : shapes) {
		for (int i = 0; i < E.value.second.first.size(); i++) {
			if (E.value.second.first[i].second.second > index_to_remove) {
				E.value.second.first.write[i].second.second -= 1;
			}
		}
	}
	total_subshapes--;
}

void CollisionState3D::shape_owner_clear_shapes(uint32_t p_owner) {
	ERR_FAIL_COND(!shapes.has(p_owner));
	while (shape_owner_get_shape_count(p_owner) > 0) {
		shape_owner_remove_shape(p_owner, 0);
	}
}

uint32_t CollisionState3D::shape_find_owner(int p_shape_index) const {
	ERR_FAIL_INDEX_V(p_shape_index, total_subshapes, UINT32_MAX);
	for (const KeyValue<uint32_t, ShapeData> &E : shapes) {
		for (int i = 0; i < E.value.second.first.size(); i++) {
			if (E.value.second.first[i].second.second == p_shape_index) {
				return E.key;
			}
		}
	}
	ERR_FAIL_V_MSG(UINT32_MAX, "Can't find owner for shape index " + itos(p_shape_index) + ".");
}

#include "servers/display/display_server.hh"

#include "servers/display/display_server.hh"

// ---------------------------------------------------------------------------
// Area3D
// ---------------------------------------------------------------------------

Area3D::Area3D() {
	collision_state.init(true);
	set_notify_transform(true);
	set_monitoring(true);
	set_monitorable(true);
}

Area3D::~Area3D() {
	collision_state.free_rid();
}

void Area3D::_notification(int p_what) {
	collision_state.handle_notification(this, p_what);
	switch (p_what) {
		case NOTIFICATION_ENTER_TREE: {
			_initialize_wind();
		} break;
		case NOTIFICATION_EXIT_TREE:
		case NOTIFICATION_DISABLED: {
			_clear_monitoring();
		} break;
	}
}

void Area3D::set_gravity_space_override_mode(SpaceOverride p_mode) {
	gravity_space_override = p_mode;
}

Area3D::SpaceOverride Area3D::get_gravity_space_override_mode() const {
	return gravity_space_override;
}

void Area3D::set_gravity_is_point(bool p_enabled) {
	gravity_is_point = p_enabled;
}

bool Area3D::is_gravity_a_point() const {
	return gravity_is_point;
}

void Area3D::set_gravity_point_unit_distance(real_t p_scale) {
	gravity_point_unit_distance = p_scale;
}

real_t Area3D::get_gravity_point_unit_distance() const {
	return gravity_point_unit_distance;
}

void Area3D::set_gravity_point_center(const Vector3 &p_center) {
	gravity_vec = p_center;
}

const Vector3 &Area3D::get_gravity_point_center() const {
	return gravity_vec;
}

void Area3D::set_gravity_direction(const Vector3 &p_direction) {
	gravity_vec = p_direction;
}

const Vector3 &Area3D::get_gravity_direction() const {
	return gravity_vec;
}

void Area3D::set_gravity(real_t p_gravity) {
	gravity = p_gravity;
}

real_t Area3D::get_gravity() const {
	return gravity;
}

void Area3D::set_linear_damp_space_override_mode(SpaceOverride p_mode) {
	linear_damp_space_override = p_mode;
}

Area3D::SpaceOverride Area3D::get_linear_damp_space_override_mode() const {
	return linear_damp_space_override;
}

void Area3D::set_angular_damp_space_override_mode(SpaceOverride p_mode) {
	angular_damp_space_override = p_mode;
}

Area3D::SpaceOverride Area3D::get_angular_damp_space_override_mode() const {
	return angular_damp_space_override;
}

void Area3D::set_linear_damp(real_t p_linear_damp) {
	linear_damp = p_linear_damp;
}

real_t Area3D::get_linear_damp() const {
	return linear_damp;
}

void Area3D::set_angular_damp(real_t p_angular_damp) {
	angular_damp = p_angular_damp;
}

real_t Area3D::get_angular_damp() const {
	return angular_damp;
}

void Area3D::set_priority(int p_priority) {
	priority = p_priority;
}

int Area3D::get_priority() const {
	return priority;
}

void Area3D::set_wind_force_magnitude(real_t p_wind_force_magnitude) {
	wind_force_magnitude = p_wind_force_magnitude;
	if (is_inside_tree()) {
		_initialize_wind();
	}
}

real_t Area3D::get_wind_force_magnitude() const {
	return wind_force_magnitude;
}

void Area3D::set_wind_attenuation_factor(real_t p_wind_force_attenuation_factor) {
	wind_attenuation_factor = p_wind_force_attenuation_factor;
	if (is_inside_tree()) {
		_initialize_wind();
	}
}

real_t Area3D::get_wind_attenuation_factor() const {
	return wind_attenuation_factor;
}

void Area3D::set_wind_source_path(const NodePath &p_wind_source_path) {
	wind_source_path = p_wind_source_path;
	if (is_inside_tree()) {
		_initialize_wind();
	}
}

const NodePath &Area3D::get_wind_source_path() const {
	return wind_source_path;
}

void Area3D::set_monitoring(bool p_enable) {
	if (p_enable == monitoring) {
		return;
	}
	monitoring = p_enable;
	if (!monitoring) {
		_clear_monitoring();
	}
}

bool Area3D::is_monitoring() const {
	return monitoring;
}

void Area3D::set_monitorable(bool p_enable) {
	ERR_FAIL_COND_MSG(locked || (is_inside_tree() && PhysicsServer3D::is_flushing_queries()),
			"Function blocked during in/out signal. Use set_deferred(\"monitorable\", true/false).");
	if (p_enable == monitorable) {
		return;
	}
	monitorable = p_enable;
	PhysicsServer3D::area_set_monitorable(get_rid(), monitorable);
}

bool Area3D::is_monitorable() const {
	return monitorable;
}

bool Area3D::has_overlapping_bodies() const {
	return false;
}

bool Area3D::has_overlapping_areas() const {
	return false;
}

bool Area3D::overlaps_area(Node *rp_area) const {
	return false;
}

bool Area3D::overlaps_body(Node *rp_body) const {
	return false;
}

void Area3D::set_audio_bus_override(bool p_override) {
	audio_bus_override = p_override;
}

bool Area3D::is_overriding_audio_bus() const {
	return audio_bus_override;
}

void Area3D::set_audio_bus_name(const String &p_audio_bus) {
	audio_bus = p_audio_bus;
}

String Area3D::get_audio_bus_name() const {
	for (int i = 0; i < AudioServer::get_bus_count(); i++) {
		if (AudioServer::get_bus_name(i) == audio_bus) {
			return audio_bus;
		}
	}
	return SceneString(Master);
}

void Area3D::set_use_reverb_bus(bool p_enable) {
	use_reverb_bus = p_enable;
}

bool Area3D::is_using_reverb_bus() const {
	return use_reverb_bus;
}

void Area3D::set_reverb_bus_name(const String &p_audio_bus) {
	reverb_bus = p_audio_bus;
}

String Area3D::get_reverb_bus_name() const {
	for (int i = 0; i < AudioServer::get_bus_count(); i++) {
		if (AudioServer::get_bus_name(i) == reverb_bus) {
			return reverb_bus;
		}
	}
	return SceneString(Master);
}

void Area3D::set_reverb_amount(float p_amount) {
	reverb_amount = p_amount;
}

float Area3D::get_reverb_amount() const {
	return reverb_amount;
}

void Area3D::set_reverb_uniformity(float p_uniformity) {
	reverb_uniformity = p_uniformity;
}

float Area3D::get_reverb_uniformity() const {
	return reverb_uniformity;
}

void Area3D::_initialize_wind() {}

void Area3D::_clear_monitoring() {}

PackedStringArray Area3D::get_configuration_warnings() const {
	PackedStringArray warnings = Node3D::get_configuration_warnings();
	if (!collision_state.has_any_shapes()) {
		warnings.push_back(RTR("This node has no shape, so it can't collide or interact with other objects.\nAdd inline shapes or a CollisionShape3D / CollisionPolygon3D child."));
	}
	return warnings;
}

#include "servers/display/display_server.hh"

// ---------------------------------------------------------------------------
// CollisionShape3D
// ---------------------------------------------------------------------------

void CollisionShape3D::_update_in_shape_owner(bool p_xform_only) {
	if (!collision_state) {
		return;
	}
	collision_state->shape_owner_set_transform(owner_id, get_transform());
	if (p_xform_only) {
		return;
	}
	collision_state->shape_owner_set_disabled(owner_id, disabled);
}

void CollisionShape3D::_notification(int p_what) {
	switch (p_what) {
		case NOTIFICATION_PARENTED: {
			Node3D *parent_3d = node_as_node_3d(get_parent());
			collision_state = parent_3d ? parent_3d->get_collision_state_3d() : nullptr;
			if (collision_state) {
				owner_id = collision_state->create_shape_owner(this);
				if (shape.is_valid()) {
					collision_state->shape_owner_add_shape(owner_id, shape);
				}
				_update_in_shape_owner();
			}
		} break;
		case NOTIFICATION_ENTER_TREE: {
			if (collision_state) {
				_update_in_shape_owner();
			}
		} break;
		case NOTIFICATION_LOCAL_TRANSFORM_CHANGED: {
			if (collision_state) {
				_update_in_shape_owner(true);
			}
		} break;
		case NOTIFICATION_UNPARENTED: {
			if (collision_state) {
				collision_state->remove_shape_owner(owner_id);
			}
			owner_id = 0;
			collision_state = nullptr;
		} break;
	}
}

#ifndef DISABLE_DEPRECATED
void CollisionShape3D::resource_changed(Ref<Resource> res) {}
#endif

Ref<Shape3D> CollisionShape3D::get_shape() const {
	return shape;
}

void CollisionShape3D::set_shape(const Ref<Shape3D> &p_shape) {
	if (shape == p_shape) {
		return;
	}
	shape = p_shape;
	if (shape.is_valid()) {
		shape->set_debug_color(debug_color);
		shape->set_debug_fill(debug_fill);
	}
	if (collision_state) {
		collision_state->shape_owner_clear_shapes(owner_id);
		if (shape.is_valid()) {
			collision_state->shape_owner_add_shape(owner_id, shape);
		}
		_update_in_shape_owner();
	}
	update_configuration_warnings();
}

void CollisionShape3D::set_disabled(bool p_disabled) {
	disabled = p_disabled;
	if (collision_state) {
		collision_state->shape_owner_set_disabled(owner_id, p_disabled);
	}
}

bool CollisionShape3D::is_disabled() const {
	return disabled;
}

Color CollisionShape3D::_get_default_debug_color() const {
	return SceneTree::get_debug_collisions_color();
}

void CollisionShape3D::set_debug_color(const Color &p_color) {
	if (debug_color == p_color) {
		return;
	}
	debug_color = p_color;
	if (shape.is_valid()) {
		shape->set_debug_color(p_color);
	}
}

Color CollisionShape3D::get_debug_color() const {
	return debug_color;
}

void CollisionShape3D::set_debug_fill_enabled(bool p_enable) {
	if (debug_fill == p_enable) {
		return;
	}
	debug_fill = p_enable;
	if (shape.is_valid()) {
		shape->set_debug_fill(p_enable);
	}
}

bool CollisionShape3D::get_debug_fill_enabled() const {
	return debug_fill;
}

#ifdef DEBUG_ENABLED
void CollisionShape3D::_shape_changed() {
	if (shape.is_valid()) {
		if (shape->get_debug_color() != debug_color) {
			set_debug_color(shape->get_debug_color());
		}
		if (shape->get_debug_fill() != debug_fill) {
			set_debug_fill_enabled(shape->get_debug_fill());
		}
	}
}
#endif // DEBUG_ENABLED

CollisionShape3D::CollisionShape3D() {
	node_type_flags |= NODE_FLAG_COLLISION_SHAPE_3D;
	set_notify_local_transform(true);
	debug_color = _get_default_debug_color();
}

CollisionShape3D::~CollisionShape3D() {}

PackedStringArray CollisionShape3D::get_configuration_warnings() const {
	return PackedStringArray();
}

#include "servers/display/display_server.hh"

// ---------------------------------------------------------------------------
// CollisionPolygon3D
// ---------------------------------------------------------------------------

class CollisionPolygon3D : public Node3D {
	real_t margin = 0.04f;

protected:
	real_t depth = 1.0f;
	AABB aabb = AABB(Vector3(-1, -1, -1), Vector3(2, 2, 2));
	Vector<Point2> polygon;

	uint32_t owner_id = 0;
	CollisionState3D *collision_state = nullptr;

	Color debug_color;
	bool debug_fill = true;
	bool disabled = false;

	Color _get_default_debug_color() const;
	void _update_in_shape_owner(bool p_xform_only = false);
	bool _is_editable_3d_polygon() const;
	void _notification(int p_what);
	VOLTAIRE_NOTIFICATION(CollisionPolygon3D, Node3D)

public:
	real_t get_depth() const;
	Vector<Point2> get_polygon() const;

	void set_disabled(bool p_disabled);
	bool is_disabled() const;

	Color get_debug_color() const;
	bool get_debug_fill_enabled() const;

	virtual AABB get_item_rect() const;
	real_t get_margin() const;

	PackedStringArray get_configuration_warnings() const override;

	CollisionPolygon3D();
};

#include "servers/display/display_server.hh"

void CollisionPolygon3D::_update_in_shape_owner(bool p_xform_only) {
	if (!collision_state) {
		return;
	}
	collision_state->shape_owner_set_transform(owner_id, get_transform());
	if (p_xform_only) {
		return;
	}
	collision_state->shape_owner_set_disabled(owner_id, disabled);
}

void CollisionPolygon3D::_notification(int p_what) {
	switch (p_what) {
		case NOTIFICATION_PARENTED: {
			Node3D *parent_3d = node_as_node_3d(get_parent());
			collision_state = parent_3d ? parent_3d->get_collision_state_3d() : nullptr;
			if (collision_state) {
				owner_id = collision_state->create_shape_owner(this);
				_update_in_shape_owner();
			}
		} break;
		case NOTIFICATION_ENTER_TREE: {
			if (collision_state) {
				_update_in_shape_owner();
			}
		} break;
		case NOTIFICATION_LOCAL_TRANSFORM_CHANGED: {
			if (collision_state) {
				_update_in_shape_owner(true);
			}
		} break;
		case NOTIFICATION_UNPARENTED: {
			if (collision_state) {
				collision_state->remove_shape_owner(owner_id);
			}
			owner_id = 0;
			collision_state = nullptr;
		} break;
	}
}

Vector<Point2> CollisionPolygon3D::get_polygon() const {
	return polygon;
}

AABB CollisionPolygon3D::get_item_rect() const {
	return aabb;
}

real_t CollisionPolygon3D::get_depth() const {
	return depth;
}

void CollisionPolygon3D::set_disabled(bool p_disabled) {
	disabled = p_disabled;
	if (collision_state) {
		collision_state->shape_owner_set_disabled(owner_id, p_disabled);
	}
}

bool CollisionPolygon3D::is_disabled() const {
	return disabled;
}

Color CollisionPolygon3D::_get_default_debug_color() const {
	return SceneTree::get_debug_collisions_color();
}

Color CollisionPolygon3D::get_debug_color() const {
	return debug_color;
}

bool CollisionPolygon3D::get_debug_fill_enabled() const {
	return debug_fill;
}

real_t CollisionPolygon3D::get_margin() const {
	return margin;
}

bool CollisionPolygon3D::_is_editable_3d_polygon() const {
	return true;
}

CollisionPolygon3D::CollisionPolygon3D() {
	set_notify_local_transform(true);
	debug_color = _get_default_debug_color();
}

PackedStringArray CollisionPolygon3D::get_configuration_warnings() const {
	return PackedStringArray();
}

#include "servers/display/display_server.hh"
#include "servers/display/display_server.hh"

// ---------------------------------------------------------------------------
// RayCast3D
// ---------------------------------------------------------------------------

class RayCast3D : public Node3D
{
	bool enabled = true;
	bool collided = false;
	RID against_rid;
	int against_shape = 0;
	Vector3 collision_point;
	Vector3 collision_normal;
	int collision_face_index = -1;

	Vector3 target_position = Vector3(0, -1, 0);
	HashSet<RID> exclude;

	uint32_t collision_mask = 1;
	bool exclude_parent_body = true;

	Ref<Material> debug_material;
	Color debug_shape_custom_color = Color(0.0, 0.0, 0.0);
	int debug_shape_thickness = 2;
	Vector<Vector3> debug_shape_vertices;
	Vector<Vector3> debug_line_vertices;

	void _create_debug_shape();
	void _update_debug_shape();
	void _update_debug_shape_material(bool p_check_collision = false);
	void _update_debug_shape_vertices();
	void _clear_debug_shape();

	bool collide_with_areas = false;
	bool collide_with_bodies = true;

	bool hit_from_inside = false;
	bool hit_back_faces = true;

	RID debug_instance;
	Ref<ArrayMesh> debug_mesh;

protected:
	void _update_raycast_state();

public:
	void set_collide_with_areas(bool p_enabled);
	bool is_collide_with_areas_enabled() const;

	void set_collide_with_bodies(bool p_enabled);
	bool is_collide_with_bodies_enabled() const;

	void set_hit_from_inside(bool p_enabled);
	bool is_hit_from_inside_enabled() const;

	void set_hit_back_faces(bool p_enabled);
	bool is_hit_back_faces_enabled() const;

	bool is_enabled() const;

	Vector3 get_target_position() const;

	void set_collision_mask(uint32_t p_mask);
	uint32_t get_collision_mask() const;

	void set_collision_mask_value(int p_layer_number, bool p_value);
	bool get_collision_mask_value(int p_layer_number) const;

	void set_exclude_parent_body(bool p_exclude_parent_body);
	bool get_exclude_parent_body() const;

	const Color& get_debug_shape_custom_color() const;
	void set_debug_shape_custom_color(const Color& p_color);

	const Vector<Vector3>& get_debug_shape_vertices() const;
	const Vector<Vector3>& get_debug_line_vertices() const;

	Ref<StandardMaterial3D> get_debug_material();

	int get_debug_shape_thickness() const;

	void force_raycast_update();
	bool is_colliding() const;
	RID get_collider_rid() const;
	int get_collider_shape() const;
	Vector3 get_collision_point() const;
	Vector3 get_collision_normal() const;
	int get_collision_face_index() const;

	void add_exception_rid(const RID& p_rid);
	void add_exception(const Node3D* rp_node);
	void remove_exception_rid(const RID& p_rid);
	void remove_exception(const Node3D* rp_node);
	void clear_exceptions();

	RayCast3D() = default;
};

#include "servers/display/display_server.hh"
#include "servers/display/display_server.hh"

Vector3 RayCast3D::get_target_position() const { return target_position; }

void RayCast3D::set_collision_mask(uint32_t p_mask) { collision_mask = p_mask; }

uint32_t RayCast3D::get_collision_mask() const { return collision_mask; }

void RayCast3D::set_collision_mask_value(int p_layer_number, bool p_value)
{
	ERR_FAIL_COND_MSG(
		p_layer_number < 1, "Collision layer number must be between 1 and 32 inclusive.");
	ERR_FAIL_COND_MSG(
		p_layer_number > 32, "Collision layer number must be between 1 and 32 inclusive.");
	uint32_t mask = get_collision_mask();
	if (p_value) {
		mask |= 1 << (p_layer_number - 1);
	}
	else {
		mask &= ~(1 << (p_layer_number - 1));
	}
	set_collision_mask(mask);
}

bool RayCast3D::get_collision_mask_value(int p_layer_number) const
{
	ERR_FAIL_COND_V_MSG(
		p_layer_number < 1, false, "Collision layer number must be between 1 and 32 inclusive.");
	ERR_FAIL_COND_V_MSG(
		p_layer_number > 32, false, "Collision layer number must be between 1 and 32 inclusive.");
	return get_collision_mask() & (1 << (p_layer_number - 1));
}

bool RayCast3D::is_colliding() const { return collided; }

RID RayCast3D::get_collider_rid() const { return against_rid; }

int RayCast3D::get_collider_shape() const { return against_shape; }

Vector3 RayCast3D::get_collision_point() const { return collision_point; }

Vector3 RayCast3D::get_collision_normal() const { return collision_normal; }

int RayCast3D::get_collision_face_index() const { return collision_face_index; }

bool RayCast3D::is_enabled() const { return enabled; }

bool RayCast3D::get_exclude_parent_body() const { return exclude_parent_body; }

void RayCast3D::force_raycast_update() { _update_raycast_state(); }

void RayCast3D::add_exception_rid(const RID& p_rid) { exclude.insert(p_rid); }

void RayCast3D::add_exception(const Node3D* rp_node)
{
	ERR_FAIL_NULL(rp_node);
	const CollisionState3D* state = rp_node->get_collision_state_3d();
	ERR_FAIL_NULL_MSG(state, "The passed Node must have a CollisionState3D (PhysicsBody3D or Area3D).");
	add_exception_rid(state->rid);
}

void RayCast3D::remove_exception_rid(const RID& p_rid) { exclude.erase(p_rid); }

void RayCast3D::remove_exception(const Node3D* rp_node)
{
	ERR_FAIL_NULL(rp_node);
	const CollisionState3D* state = rp_node->get_collision_state_3d();
	ERR_FAIL_NULL_MSG(state, "The passed Node must have a CollisionState3D (PhysicsBody3D or Area3D).");
	remove_exception_rid(state->rid);
}

void RayCast3D::set_collide_with_areas(bool p_enabled) { collide_with_areas = p_enabled; }

bool RayCast3D::is_collide_with_areas_enabled() const { return collide_with_areas; }

void RayCast3D::set_collide_with_bodies(bool p_enabled) { collide_with_bodies = p_enabled; }

bool RayCast3D::is_collide_with_bodies_enabled() const { return collide_with_bodies; }

void RayCast3D::set_hit_from_inside(bool p_enabled) { hit_from_inside = p_enabled; }

bool RayCast3D::is_hit_from_inside_enabled() const { return hit_from_inside; }

void RayCast3D::set_hit_back_faces(bool p_enabled) { hit_back_faces = p_enabled; }

bool RayCast3D::is_hit_back_faces_enabled() const { return hit_back_faces; }

int RayCast3D::get_debug_shape_thickness() const { return debug_shape_thickness; }

void RayCast3D::_update_debug_shape_vertices()
{
	debug_shape_vertices.clear();
	debug_line_vertices.clear();

	if (target_position == Vector3()) {
		return;
	}

	debug_line_vertices.push_back(Vector3());
	debug_line_vertices.push_back(target_position);

	if (debug_shape_thickness > 1) {
		float scale_factor = 100.0;
		Vector3 dir = Vector3(target_position).normalized();
		// Draw truncated pyramid
		Vector3 normal = (std::abs(dir.x) + std::abs(dir.y) > CMP_EPSILON)
							 ? Vector3(-dir.y, dir.x, 0).normalized()
							 : Vector3(0, -dir.z, dir.y).normalized();
		normal *= debug_shape_thickness / scale_factor;
		int vertices_strip_order[14] = {4, 5, 0, 1, 2, 5, 6, 4, 7, 0, 3, 2, 7, 6};
		for (int v = 0; v < 14; v++) {
			Vector3 vertex = vertices_strip_order[v] < 4 ? normal : normal / 3.0 + target_position;
			debug_shape_vertices.push_back(
				vertex.rotated(dir, Math::PI * (0.5 * (vertices_strip_order[v] % 4) + 0.25)));
		}
	}
}

const Vector<Vector3>& RayCast3D::get_debug_shape_vertices() const { return debug_shape_vertices; }

const Vector<Vector3>& RayCast3D::get_debug_line_vertices() const { return debug_line_vertices; }

void RayCast3D::set_debug_shape_custom_color(const Color& p_color)
{
	debug_shape_custom_color = p_color;
	if (debug_material.is_valid()) {
		_update_debug_shape_material();
	}
}

Ref<StandardMaterial3D> RayCast3D::get_debug_material()
{
	_update_debug_shape_material();
	return debug_material;
}

const Color& RayCast3D::get_debug_shape_custom_color() const { return debug_shape_custom_color; }

void RayCast3D::_create_debug_shape()
{
	_update_debug_shape_material();

	if (!debug_instance.is_valid()) {
		debug_instance = Renderer::instance_create();
	}

	if (debug_mesh.is_null()) {
		debug_mesh.instantiate();
	}
}

void RayCast3D::_update_debug_shape_material(bool p_check_collision)
{
	if (debug_material.is_null()) {
		Ref<StandardMaterial3D> material = memnew(StandardMaterial3D);
		debug_material = material;

		material->set_shading_mode(StandardMaterial3D::SHADING_MODE_UNSHADED);
		// Use double-sided rendering so that the RayCast can be seen if the camera is inside.
		material->set_cull_mode(StandardMaterial3D::CULL_DISABLED);
		material->set_transparency(StandardMaterial3D::TRANSPARENCY_ALPHA);
	}

	Color color = debug_shape_custom_color;
	if (color == Color(0.0, 0.0, 0.0)) {
		// Use the default debug shape color defined in the Project Settings.
		color = SceneTree::get_debug_collisions_color();
	}

	if (p_check_collision && collided) {
		if ((color.get_h() < 0.055 || color.get_h() > 0.945) && color.get_s() > 0.5 &&
			color.get_v() > 0.5) {
			// If base color is already quite reddish, highlight collision with green color
			color = Color(0.0, 1.0, 0.0, color.a);
		}
		else {
			// Else, highlight collision with red color
			color = Color(1.0, 0, 0, color.a);
		}
	}

	Ref<StandardMaterial3D> material = static_cast<Ref<StandardMaterial3D>>(debug_material);
}

void RayCast3D::_clear_debug_shape()
{
	ERR_FAIL_NULL(Renderer::data);
	if (debug_instance.is_valid()) {
		Renderer::free_rid(debug_instance);
		debug_instance = RID();
	}
	if (debug_mesh.is_valid()) {
		Renderer::free_rid(debug_mesh->get_rid());
		debug_mesh = Ref<ArrayMesh>();
	}
}

void RayCast3D::_update_raycast_state() {}

#include "servers/display/display_server.hh"
#include "servers/display/display_server.hh"
#include "servers/display/display_server.hh"
#include "servers/display/display_server.hh"

// ---------------------------------------------------------------------------
// ShapeCast3D
// ---------------------------------------------------------------------------

class ShapeCast3D : public Node3D
{
	bool enabled = true;
#ifndef DISABLE_DEPRECATED
	void resource_changed(Ref<Resource> p_res);
#endif

	Ref<Shape3D> shape;
	RID shape_rid;
	Vector3 target_position = Vector3(0, -1, 0);

	HashSet<RID> exclude;
	real_t margin = 0.0;
	uint32_t collision_mask = 1;
	bool exclude_parent_body = true;
	bool collide_with_areas = false;
	bool collide_with_bodies = true;

	Ref<Material> debug_material;
	Color debug_shape_custom_color = Color(0.0, 0.0, 0.0);
	Vector<Vector3> debug_shape_vertices;
	Vector<Vector3> debug_line_vertices;

	void _create_debug_shape();
	void _update_debug_shape();
	void _update_debug_shape_material(bool p_check_collision = false);
	void _update_debug_shape_vertices();
	void _clear_debug_shape();

	// Result
	int max_results = 32;
	Vector<PS3DT::ShapeRestInfo> result;
	bool collided = false;
	real_t collision_safe_fraction = 1.0;
	real_t collision_unsafe_fraction = 1.0;

	RID debug_instance;
	Ref<ArrayMesh> debug_mesh;

protected:
	void _update_shapecast_state();

public:
	void set_collide_with_areas(bool p_clip);
	bool is_collide_with_areas_enabled() const;

	void set_collide_with_bodies(bool p_clip);
	bool is_collide_with_bodies_enabled() const;

	bool is_enabled() const;

	void set_shape(const Ref<Shape3D>& p_shape);
	Ref<Shape3D> get_shape() const;

	Vector3 get_target_position() const;

	void set_margin(real_t p_margin);
	real_t get_margin() const;

	void set_max_results(int p_max_results);
	int get_max_results() const;

	void set_collision_mask(uint32_t p_mask);
	uint32_t get_collision_mask() const;

	void set_collision_mask_value(int p_layer_number, bool p_value);
	bool get_collision_mask_value(int p_layer_number) const;

	void set_exclude_parent_body(bool p_exclude_parent_body);
	bool get_exclude_parent_body() const;

	const Color& get_debug_shape_custom_color() const;
	void set_debug_shape_custom_color(const Color& p_color);

	const Vector<Vector3>& get_debug_shape_vertices() const;
	const Vector<Vector3>& get_debug_line_vertices() const;

	Ref<StandardMaterial3D> get_debug_material();

	int get_collision_count() const;
	RID get_collider_rid(int p_idx) const;
	int get_collider_shape(int p_idx) const;
	Vector3 get_collision_point(int p_idx) const;
	Vector3 get_collision_normal(int p_idx) const;

	real_t get_closest_collision_safe_fraction() const;
	real_t get_closest_collision_unsafe_fraction() const;

	void force_shapecast_update();
	bool is_colliding() const;

	void add_exception_rid(const RID& p_rid);
	void add_exception(const Node3D* rp_node);
	void remove_exception_rid(const RID& p_rid);
	void remove_exception(const Node3D* rp_node);
	void clear_exceptions();

	virtual PackedStringArray get_configuration_warnings() const override;
};

bool ShapeCast3D::is_enabled() const { return enabled; }

Vector3 ShapeCast3D::get_target_position() const { return target_position; }

void ShapeCast3D::set_margin(real_t p_margin) { margin = p_margin; }

real_t ShapeCast3D::get_margin() const { return margin; }

void ShapeCast3D::set_max_results(int p_max_results) { max_results = p_max_results; }

int ShapeCast3D::get_max_results() const { return max_results; }

void ShapeCast3D::set_collision_mask(uint32_t p_mask) { collision_mask = p_mask; }

uint32_t ShapeCast3D::get_collision_mask() const { return collision_mask; }

void ShapeCast3D::set_collision_mask_value(int p_layer_number, bool p_value)
{
	ERR_FAIL_COND_MSG(
		p_layer_number < 1, "Collision layer number must be between 1 and 32 inclusive.");
	ERR_FAIL_COND_MSG(
		p_layer_number > 32, "Collision layer number must be between 1 and 32 inclusive.");
	uint32_t mask = get_collision_mask();
	if (p_value) {
		mask |= 1 << (p_layer_number - 1);
	}
	else {
		mask &= ~(1 << (p_layer_number - 1));
	}
	set_collision_mask(mask);
}

bool ShapeCast3D::get_collision_mask_value(int p_layer_number) const
{
	ERR_FAIL_COND_V_MSG(
		p_layer_number < 1, false, "Collision layer number must be between 1 and 32 inclusive.");
	ERR_FAIL_COND_V_MSG(
		p_layer_number > 32, false, "Collision layer number must be between 1 and 32 inclusive.");
	return get_collision_mask() & (1 << (p_layer_number - 1));
}

int ShapeCast3D::get_collision_count() const { return result.size(); }

bool ShapeCast3D::is_colliding() const { return collided; }

RID ShapeCast3D::get_collider_rid(int p_idx) const
{
	ERR_FAIL_INDEX_V_MSG(p_idx, result.size(), RID(), "No collider RID found.");
	return tuple_get<2>(result[p_idx]);
}

int ShapeCast3D::get_collider_shape(int p_idx) const
{
	ERR_FAIL_INDEX_V_MSG(p_idx, result.size(), -1, "No collider shape found.");
	return tuple_get<3>(result[p_idx]);
}

Vector3 ShapeCast3D::get_collision_point(int p_idx) const
{
	ERR_FAIL_INDEX_V_MSG(p_idx, result.size(), Vector3(), "No collision point found.");
	return tuple_get<0>(result[p_idx]);
}

Vector3 ShapeCast3D::get_collision_normal(int p_idx) const
{
	ERR_FAIL_INDEX_V_MSG(p_idx, result.size(), Vector3(), "No collision normal found.");
	return tuple_get<1>(result[p_idx]);
}

real_t ShapeCast3D::get_closest_collision_safe_fraction() const { return collision_safe_fraction; }

real_t ShapeCast3D::get_closest_collision_unsafe_fraction() const
{
	return collision_unsafe_fraction;
}

#ifndef DISABLE_DEPRECATED
void ShapeCast3D::resource_changed(Ref<Resource> p_res) {}
#endif

Ref<Shape3D> ShapeCast3D::get_shape() const { return shape; }

bool ShapeCast3D::get_exclude_parent_body() const { return exclude_parent_body; }

void ShapeCast3D::_update_shapecast_state()
{
	result.clear();

	ERR_FAIL_COND_MSG(shape.is_null(),
		"Null reference to shape. ShapeCast3D requires a Shape3D to sweep for collisions.");

	Ref<World3D> w3d = get_world_3d();
	ERR_FAIL_COND(w3d.is_null());

	PhysicsDirectSpaceState3D* dss =
		PhysicsServer3D::space_get_direct_state(w3d->get_space());
	ERR_FAIL_NULL(dss);

	Transform3D gt = get_global_transform();

	PS3DT::ShapeParameters params = make_physics_shape_params<Vector3, Transform3D>();
	tuple_get<0>(params) = shape_rid;
	tuple_get<1>(params) = gt;
	tuple_get<2>(params) = gt.basis.xform(target_position);
	tuple_get<3>(params) = margin;
	tuple_get<4>(params) = exclude;
	tuple_get<5>(params) = collision_mask;
	tuple_get<6>(params) = collide_with_bodies;
	tuple_get<7>(params) = collide_with_areas;

	collision_safe_fraction = 0.0;
	collision_unsafe_fraction = 0.0;

	if (target_position != Vector3()) {
		dss->cast_motion(params, collision_safe_fraction, collision_unsafe_fraction);
		if (collision_unsafe_fraction < 1.0) {
			// Move shape transform to the point of impact,
			// so we can collect contact info at that point.
			gt.set_origin(
				gt.get_origin() + tuple_get<2>(params) * (collision_unsafe_fraction + CMP_EPSILON));
			tuple_get<1>(params) = gt;
		}
	}
	// Regardless of whether the shape is stuck or it's moved along
	// the motion vector, we'll only consider static collisions from now on.
	tuple_get<2>(params) = Vector3();

	bool intersected = true;
	while (intersected && result.size() < max_results) {
		PS3DT::ShapeRestInfo info;
		intersected = dss->rest_info(params, &info);
		if (intersected) {
			result.push_back(info);
			tuple_get<4>(params).insert(tuple_get<2>(info));
		}
	}
	collided = !result.is_empty();
}

void ShapeCast3D::force_shapecast_update() { _update_shapecast_state(); }

void ShapeCast3D::add_exception_rid(const RID& p_rid) { exclude.insert(p_rid); }

void ShapeCast3D::add_exception(const Node3D* rp_node)
{
	ERR_FAIL_NULL(rp_node);
	const CollisionState3D* state = rp_node->get_collision_state_3d();
	ERR_FAIL_NULL_MSG(state, "The passed Node must have a CollisionState3D (PhysicsBody3D or Area3D).");
	add_exception_rid(state->rid);
}

void ShapeCast3D::remove_exception_rid(const RID& p_rid) { exclude.erase(p_rid); }

void ShapeCast3D::remove_exception(const Node3D* rp_node)
{
	ERR_FAIL_NULL(rp_node);
	const CollisionState3D* state = rp_node->get_collision_state_3d();
	ERR_FAIL_NULL_MSG(state, "The passed Node must have a CollisionState3D (PhysicsBody3D or Area3D).");
	remove_exception_rid(state->rid);
}

void ShapeCast3D::clear_exceptions() { exclude.clear(); }

void ShapeCast3D::set_collide_with_areas(bool p_clip) { collide_with_areas = p_clip; }

bool ShapeCast3D::is_collide_with_areas_enabled() const { return collide_with_areas; }

void ShapeCast3D::set_collide_with_bodies(bool p_clip) { collide_with_bodies = p_clip; }

bool ShapeCast3D::is_collide_with_bodies_enabled() const { return collide_with_bodies; }

void ShapeCast3D::_update_debug_shape_vertices()
{
	debug_shape_vertices.clear();
	debug_line_vertices.clear();

	if (shape.is_valid()) {
		debug_shape_vertices.append_array(shape->get_debug_mesh_lines());
		for (int i = 0; i < debug_shape_vertices.size(); i++) {
			debug_shape_vertices.set(
				i, debug_shape_vertices[i] +
					   Vector3(target_position * get_closest_collision_safe_fraction()));
		}
	}

	if (target_position == Vector3()) {
		return;
	}

	debug_line_vertices.push_back(Vector3());
	debug_line_vertices.push_back(target_position);
}

const Vector<Vector3>& ShapeCast3D::get_debug_shape_vertices() const
{
	return debug_shape_vertices;
}

const Vector<Vector3>& ShapeCast3D::get_debug_line_vertices() const { return debug_line_vertices; }

void ShapeCast3D::set_debug_shape_custom_color(const Color& p_color)
{
	debug_shape_custom_color = p_color;
	if (debug_material.is_valid()) {
		_update_debug_shape_material();
	}
}

Ref<StandardMaterial3D> ShapeCast3D::get_debug_material()
{
	_update_debug_shape_material();
	return debug_material;
}

const Color& ShapeCast3D::get_debug_shape_custom_color() const { return debug_shape_custom_color; }

void ShapeCast3D::_create_debug_shape()
{
	_update_debug_shape_material();

	if (!debug_instance.is_valid()) {
		debug_instance = Renderer::instance_create();
	}

	if (debug_mesh.is_null()) {
		debug_mesh.instantiate();
	}
}

void ShapeCast3D::_update_debug_shape_material(bool p_check_collision)
{
	if (debug_material.is_null()) {
		Ref<StandardMaterial3D> material = memnew(StandardMaterial3D);
		debug_material = material;

		material->set_shading_mode(StandardMaterial3D::SHADING_MODE_UNSHADED);
		// Use double-sided rendering so that the RayCast can be seen if the camera is inside.
		material->set_cull_mode(StandardMaterial3D::CULL_DISABLED);
		material->set_transparency(StandardMaterial3D::TRANSPARENCY_ALPHA);
	}

	Color color = debug_shape_custom_color;
	if (color == Color(0.0, 0.0, 0.0)) {
		// Use the default debug shape color defined in the Project Settings.
		color = SceneTree::get_debug_collisions_color();
	}

	if (p_check_collision && collided) {
		if ((color.get_h() < 0.055 || color.get_h() > 0.945) && color.get_s() > 0.5 &&
			color.get_v() > 0.5) {
			// If base color is already quite reddish, highlight collision with green color
			color = Color(0.0, 1.0, 0.0, color.a);
		}
		else {
			// Else, highlight collision with red color
			color = Color(1.0, 0, 0, color.a);
		}
	}

	Ref<StandardMaterial3D> material = static_cast<Ref<StandardMaterial3D>>(debug_material);
}

void ShapeCast3D::_clear_debug_shape()
{
	ERR_FAIL_NULL(Renderer::data);
	if (debug_instance.is_valid()) {
		Renderer::free_rid(debug_instance);
		debug_instance = RID();
	}
	if (debug_mesh.is_valid()) {
		Renderer::free_rid(debug_mesh->get_rid());
		debug_mesh = Ref<ArrayMesh>();
	}
}

#include "servers/display/display_server.hh"
#include "servers/display/display_server.hh"

// ---------------------------------------------------------------------------
// SpringArm3D
// ---------------------------------------------------------------------------

class SpringArm3D : public Node3D
{
	Ref<Shape3D> shape;
	HashSet<RID> excluded_objects;
	real_t spring_length = 1.0;
	real_t current_spring_length = 0.0;
	uint32_t mask = 1;
	real_t margin = 0.01;

protected:
	void _notification(int p_what);
	VOLTAIRE_NOTIFICATION(SpringArm3D, Node3D)

public:
	real_t get_length() const;
	void set_shape(Ref<Shape3D> p_shape);
	Ref<Shape3D> get_shape() const;
	void set_mask(uint32_t p_mask);
	uint32_t get_mask();
	void add_excluded_object(RID p_rid);
	bool remove_excluded_object(RID p_rid);
	void clear_excluded_objects();
	real_t get_hit_length();
	void set_margin(real_t p_margin);
	real_t get_margin();

private:
	void process_spring();
};

void SpringArm3D::_notification(int p_what)
{
	switch (p_what) {
	case NOTIFICATION_ENTER_TREE: {
		if (!Engine::is_editor_hint()) {
			set_physics_process_internal(true);
		}
	} break;

	case NOTIFICATION_EXIT_TREE: {
		if (!Engine::is_editor_hint()) {
			set_physics_process_internal(false);
		}
	} break;

	case NOTIFICATION_INTERNAL_PHYSICS_PROCESS: {
		process_spring();
	} break;
	}
}

real_t SpringArm3D::get_length() const { return spring_length; }

void SpringArm3D::set_shape(Ref<Shape3D> p_shape) { shape = p_shape; }

Ref<Shape3D> SpringArm3D::get_shape() const { return shape; }

void SpringArm3D::set_mask(uint32_t p_mask) { mask = p_mask; }

uint32_t SpringArm3D::get_mask() { return mask; }

real_t SpringArm3D::get_margin() { return margin; }

void SpringArm3D::set_margin(real_t p_margin) { margin = p_margin; }

void SpringArm3D::add_excluded_object(RID p_rid) { excluded_objects.insert(p_rid); }

bool SpringArm3D::remove_excluded_object(RID p_rid) { return excluded_objects.erase(p_rid); }

void SpringArm3D::clear_excluded_objects() { excluded_objects.clear(); }

real_t SpringArm3D::get_hit_length() { return current_spring_length; }

void SpringArm3D::process_spring() {}

#include "servers/display/display_server.hh"

// ---------------------------------------------------------------------------
// Joint3D
// ---------------------------------------------------------------------------

class Joint3D : public Node3D {
public:
	enum JointType {
		JOINT_PIN,
		JOINT_HINGE,
		JOINT_SLIDER,
		JOINT_CONE_TWIST,
		JOINT_6DOF,
	};

	using PinParam = PS3DE::PinJointParam;
	using HingeParam = PS3DE::HingeJointParam;
	using HingeFlag = PS3DE::HingeJointFlag;
	using SliderParam = PS3DE::SliderJointParam;
	using ConeTwistParam = PS3DE::ConeTwistJointParam;
	using G6DOFParam = PS3DE::G6DOFJointAxisParam;
	using G6DOFFlag = PS3DE::G6DOFJointAxisFlag;

private:
	JointType joint_type = JOINT_PIN;
	RID ba, bb;
	RID joint;
	NodePath a;
	NodePath b;
	int solver_priority = 1;
	bool exclude_from_collision = true;
	String warning;
	bool configured = false;

	// Pin parameters.
	real_t pin_params[3] = { 0.3f, 1.0f, 0.0f };

	// Hinge parameters & flags.
	real_t hinge_params[PS3DE::HINGE_JOINT_MAX] = {};
	bool hinge_flags[PS3DE::HINGE_JOINT_FLAG_MAX] = {};

	// Slider parameters.
	real_t slider_params[PS3DE::SLIDER_JOINT_MAX] = {};

	// Cone twist parameters.
	static constexpr int CONE_TWIST_PARAM_MAX = 5;
	real_t cone_params[CONE_TWIST_PARAM_MAX] = {};

	// Generic 6DOF parameters & flags.
	real_t g6dof_params[3][PS3DE::G6DOF_JOINT_MAX] = {};
	bool g6dof_flags[3][PS3DE::G6DOF_JOINT_FLAG_MAX] = {};
	bool linear_drive_force_limit_set[3] = {};
	bool angular_drive_torque_limit_set[3] = {};
	Quaternion angular_target_rotation;
	bool has_angular_target_rotation = false;

	void _init_defaults();
	void _disconnect_signals();
	void _update_joint(bool p_only_free = false);
	void _configure_joint(RID p_joint, PhysicsBody3D *body_a, PhysicsBody3D *body_b);
	bool _should_replay_g6dof_param(Vector3::Axis p_axis, G6DOFParam p_param) const;

protected:
	void _notification(int p_what);
	VOLTAIRE_NOTIFICATION(Joint3D, Node3D)
	_FORCE_INLINE_ bool is_configured() const { return configured; }

public:
	Joint3D(JointType p_type = JOINT_PIN);
	~Joint3D();

	void set_joint_type(JointType p_type);
	JointType get_joint_type() const { return joint_type; }

	virtual PackedStringArray get_configuration_warnings() const override;

	void set_node_a(const NodePath &p_node_a);
	NodePath get_node_a() const { return a; }

	void set_node_b(const NodePath &p_node_b);
	NodePath get_node_b() const { return b; }

	void set_solver_priority(int p_priority);
	int get_solver_priority() const { return solver_priority; }

	void set_exclude_nodes_from_collision(bool p_enable);
	bool get_exclude_nodes_from_collision() const { return exclude_from_collision; }

	// Pin API.
	void set_pin_param(PinParam p_param, real_t p_value);
	real_t get_pin_param(PinParam p_param) const;

	// Hinge API.
	void set_hinge_param(HingeParam p_param, real_t p_value);
	real_t get_hinge_param(HingeParam p_param) const;
	void set_hinge_flag(HingeFlag p_flag, bool p_enabled);
	bool get_hinge_flag(HingeFlag p_flag) const;

	// Slider API.
	void set_slider_param(SliderParam p_param, real_t p_value);
	real_t get_slider_param(SliderParam p_param) const;

	// ConeTwist API.
	void set_cone_twist_param(ConeTwistParam p_param, real_t p_value);
	real_t get_cone_twist_param(ConeTwistParam p_param) const;

	// Generic 6DOF API.
	void set_g6dof_param(Vector3::Axis p_axis, G6DOFParam p_param, real_t p_value);
	real_t get_g6dof_param(Vector3::Axis p_axis, G6DOFParam p_param) const;
	void set_g6dof_flag(Vector3::Axis p_axis, G6DOFFlag p_flag, bool p_enabled);
	bool get_g6dof_flag(Vector3::Axis p_axis, G6DOFFlag p_flag) const;

	void set_param_x(G6DOFParam p_param, real_t p_value) { set_g6dof_param(Vector3::AXIS_X, p_param, p_value); }
	real_t get_param_x(G6DOFParam p_param) const { return get_g6dof_param(Vector3::AXIS_X, p_param); }
	void set_param_y(G6DOFParam p_param, real_t p_value) { set_g6dof_param(Vector3::AXIS_Y, p_param, p_value); }
	real_t get_param_y(G6DOFParam p_param) const { return get_g6dof_param(Vector3::AXIS_Y, p_param); }
	void set_param_z(G6DOFParam p_param, real_t p_value) { set_g6dof_param(Vector3::AXIS_Z, p_param, p_value); }
	real_t get_param_z(G6DOFParam p_param) const { return get_g6dof_param(Vector3::AXIS_Z, p_param); }

	void set_flag_x(G6DOFFlag p_flag, bool p_enabled) { set_g6dof_flag(Vector3::AXIS_X, p_flag, p_enabled); }
	bool get_flag_x(G6DOFFlag p_flag) const { return get_g6dof_flag(Vector3::AXIS_X, p_flag); }
	void set_flag_y(G6DOFFlag p_flag, bool p_enabled) { set_g6dof_flag(Vector3::AXIS_Y, p_flag, p_enabled); }
	bool get_flag_y(G6DOFFlag p_flag) const { return get_g6dof_flag(Vector3::AXIS_Y, p_flag); }
	void set_flag_z(G6DOFFlag p_flag, bool p_enabled) { set_g6dof_flag(Vector3::AXIS_Z, p_flag, p_enabled); }
	bool get_flag_z(G6DOFFlag p_flag) const { return get_g6dof_flag(Vector3::AXIS_Z, p_flag); }

	void set_angular_target_rotation(const Quaternion &p_target_rotation);
	Quaternion get_angular_target_rotation() const;
	bool has_target_rotation() const { return has_angular_target_rotation; }
	void clear_angular_target_rotation();

	RID get_rid() const { return joint; }
};

void Joint3D::_init_defaults() {
	pin_params[PS3DE::PIN_JOINT_BIAS] = 0.3f;
	pin_params[PS3DE::PIN_JOINT_DAMPING] = 1.0f;
	pin_params[PS3DE::PIN_JOINT_IMPULSE_CLAMP] = 0.0f;

	hinge_params[PS3DE::HINGE_JOINT_BIAS] = 0.3f;
	hinge_params[PS3DE::HINGE_JOINT_LIMIT_UPPER] = Math::PI * 0.5f;
	hinge_params[PS3DE::HINGE_JOINT_LIMIT_LOWER] = -Math::PI * 0.5f;
	hinge_params[PS3DE::HINGE_JOINT_LIMIT_BIAS] = 0.3f;
	hinge_params[PS3DE::HINGE_JOINT_LIMIT_SOFTNESS] = 0.9f;
	hinge_params[PS3DE::HINGE_JOINT_LIMIT_RELAXATION] = 1.0f;
	hinge_params[PS3DE::HINGE_JOINT_MOTOR_TARGET_VELOCITY] = 1.0f;
	hinge_params[PS3DE::HINGE_JOINT_MOTOR_MAX_IMPULSE] = 1.0f;
	hinge_flags[PS3DE::HINGE_JOINT_FLAG_USE_LIMIT] = false;
	hinge_flags[PS3DE::HINGE_JOINT_FLAG_ENABLE_MOTOR] = false;

	slider_params[PS3DE::SLIDER_JOINT_LINEAR_LIMIT_UPPER] = 1.0f;
	slider_params[PS3DE::SLIDER_JOINT_LINEAR_LIMIT_LOWER] = -1.0f;
	slider_params[PS3DE::SLIDER_JOINT_LINEAR_LIMIT_SOFTNESS] = 1.0f;
	slider_params[PS3DE::SLIDER_JOINT_LINEAR_LIMIT_RESTITUTION] = 0.7f;
	slider_params[PS3DE::SLIDER_JOINT_LINEAR_LIMIT_DAMPING] = 1.0f;
	slider_params[PS3DE::SLIDER_JOINT_LINEAR_MOTION_SOFTNESS] = 1.0f;
	slider_params[PS3DE::SLIDER_JOINT_LINEAR_MOTION_RESTITUTION] = 0.7f;
	slider_params[PS3DE::SLIDER_JOINT_LINEAR_MOTION_DAMPING] = 0.0f;
	slider_params[PS3DE::SLIDER_JOINT_LINEAR_ORTHOGONAL_SOFTNESS] = 1.0f;
	slider_params[PS3DE::SLIDER_JOINT_LINEAR_ORTHOGONAL_RESTITUTION] = 0.7f;
	slider_params[PS3DE::SLIDER_JOINT_LINEAR_ORTHOGONAL_DAMPING] = 1.0f;
	slider_params[PS3DE::SLIDER_JOINT_ANGULAR_LIMIT_UPPER] = 0.0f;
	slider_params[PS3DE::SLIDER_JOINT_ANGULAR_LIMIT_LOWER] = 0.0f;
	slider_params[PS3DE::SLIDER_JOINT_ANGULAR_LIMIT_SOFTNESS] = 1.0f;
	slider_params[PS3DE::SLIDER_JOINT_ANGULAR_LIMIT_RESTITUTION] = 0.7f;
	slider_params[PS3DE::SLIDER_JOINT_ANGULAR_LIMIT_DAMPING] = 0.0f;
	slider_params[PS3DE::SLIDER_JOINT_ANGULAR_MOTION_SOFTNESS] = 1.0f;
	slider_params[PS3DE::SLIDER_JOINT_ANGULAR_MOTION_RESTITUTION] = 0.7f;
	slider_params[PS3DE::SLIDER_JOINT_ANGULAR_MOTION_DAMPING] = 1.0f;
	slider_params[PS3DE::SLIDER_JOINT_ANGULAR_ORTHOGONAL_SOFTNESS] = 1.0f;
	slider_params[PS3DE::SLIDER_JOINT_ANGULAR_ORTHOGONAL_RESTITUTION] = 0.7f;
	slider_params[PS3DE::SLIDER_JOINT_ANGULAR_ORTHOGONAL_DAMPING] = 1.0f;

	cone_params[PS3DE::CONE_TWIST_JOINT_SWING_SPAN] = Math::PI * 0.25f;
	cone_params[PS3DE::CONE_TWIST_JOINT_TWIST_SPAN] = Math::PI;
	cone_params[PS3DE::CONE_TWIST_JOINT_BIAS] = 0.3f;
	cone_params[PS3DE::CONE_TWIST_JOINT_SOFTNESS] = 0.8f;
	cone_params[PS3DE::CONE_TWIST_JOINT_RELAXATION] = 1.0f;

	for (int ax = 0; ax < 3; ax++) {
		g6dof_params[ax][PS3DE::G6DOF_JOINT_LINEAR_LIMIT_SOFTNESS] = 0.7f;
		g6dof_params[ax][PS3DE::G6DOF_JOINT_LINEAR_RESTITUTION] = 0.5f;
		g6dof_params[ax][PS3DE::G6DOF_JOINT_LINEAR_DAMPING] = 1.0f;
		g6dof_params[ax][PS3DE::G6DOF_JOINT_ANGULAR_LIMIT_SOFTNESS] = 0.5f;
		g6dof_params[ax][PS3DE::G6DOF_JOINT_ANGULAR_DAMPING] = 1.0f;
		g6dof_params[ax][PS3DE::G6DOF_JOINT_ANGULAR_ERP] = 0.5f;
		g6dof_flags[ax][PS3DE::G6DOF_JOINT_FLAG_ENABLE_LINEAR_LIMIT] = true;
		g6dof_flags[ax][PS3DE::G6DOF_JOINT_FLAG_ENABLE_ANGULAR_LIMIT] = true;
	}
}

Joint3D::Joint3D(JointType p_type) :
		joint_type(p_type) {
	_init_defaults();
	set_notify_transform(true);
	joint = PhysicsServer3D::joint_create();
}

Joint3D::~Joint3D() {
	if (joint.is_valid() && PhysicsServer3D::is_initialized()) {
		PhysicsServer3D::free_rid(joint);
	}
}

void Joint3D::set_joint_type(JointType p_type) {
	if (joint_type == p_type) {
		return;
	}
	joint_type = p_type;
	_update_joint();
}

void Joint3D::_disconnect_signals() {}

void Joint3D::_update_joint(bool p_only_free) {
	if (configured) {
		PhysicsServer3D::joint_clear(joint);
		ba = RID();
		bb = RID();
		configured = false;
	}

	if (p_only_free || !is_inside_tree()) {
		warning = String();
		return;
	}

	Node *node_a = a.is_empty() ? nullptr : get_node_or_null(a);
	Node *node_b = b.is_empty() ? nullptr : get_node_or_null(b);

	PhysicsBody3D *body_a = node_as_physics_body_3d(node_a);
	PhysicsBody3D *body_b = node_as_physics_body_3d(node_b);

	if (!body_a && body_b) {
		SWAP(body_a, body_b);
	}

	if (!body_a) {
		warning = RTR("Node A and Node B must be PhysicsBody3Ds");
		update_configuration_warnings();
		return;
	}

	if (body_a == body_b) {
		warning = RTR("Node A and Node B must be different PhysicsBody3Ds");
		update_configuration_warnings();
		return;
	}

	warning = String();
	update_configuration_warnings();

	ba = body_a->get_rid();
	bb = body_b ? body_b->get_rid() : RID();

	_configure_joint(joint, body_a, body_b);
	PhysicsServer3D::joint_set_solver_priority(joint, solver_priority);
	PhysicsServer3D::joint_disable_collisions_between_bodies(joint, exclude_from_collision);
	configured = true;
}

bool Joint3D::_should_replay_g6dof_param(Vector3::Axis p_axis, G6DOFParam p_param) const {
	if (p_param == PS3DE::G6DOF_JOINT_LINEAR_DRIVE_FORCE_LIMIT) {
		return linear_drive_force_limit_set[p_axis];
	}
	if (p_param == PS3DE::G6DOF_JOINT_ANGULAR_DRIVE_TORQUE_LIMIT) {
		return angular_drive_torque_limit_set[p_axis];
	}
	return true;
}

void Joint3D::_configure_joint(RID p_joint, PhysicsBody3D *body_a, PhysicsBody3D *body_b) {
	Transform3D gt = get_global_transform();

	if (joint_type == JOINT_PIN) {
		Vector3 pinpos = gt.origin;
		Vector3 local_a = body_a->to_local(pinpos);
		Vector3 local_b = body_b ? body_b->to_local(pinpos) : pinpos;
		PhysicsServer3D::joint_make_pin(p_joint, body_a->get_rid(), local_a, body_b ? body_b->get_rid() : RID(), local_b);
		for (int i = 0; i < 3; i++) {
			PhysicsServer3D::pin_joint_set_param(p_joint, PinParam(i), pin_params[i]);
		}
		return;
	}

	Transform3D local_a = (body_a->get_global_transform().affine_inverse() * gt).orthonormalized();
	Transform3D local_b = (body_b ? (body_b->get_global_transform().affine_inverse() * gt) : gt).orthonormalized();
	RID rid_b = body_b ? body_b->get_rid() : RID();

	switch (joint_type) {
		case JOINT_HINGE: {
			PhysicsServer3D::joint_make_hinge(p_joint, body_a->get_rid(), local_a, rid_b, local_b);
			for (int i = 0; i < PS3DE::HINGE_JOINT_MAX; i++) {
				PhysicsServer3D::hinge_joint_set_param(p_joint, HingeParam(i), hinge_params[i]);
			}
			for (int i = 0; i < PS3DE::HINGE_JOINT_FLAG_MAX; i++) {
				PhysicsServer3D::hinge_joint_set_flag(p_joint, HingeFlag(i), hinge_flags[i]);
			}
		} break;
		case JOINT_SLIDER: {
			PhysicsServer3D::joint_make_slider(p_joint, body_a->get_rid(), local_a, rid_b, local_b);
			for (int i = 0; i < PS3DE::SLIDER_JOINT_MAX; i++) {
				PhysicsServer3D::slider_joint_set_param(p_joint, SliderParam(i), slider_params[i]);
			}
		} break;
		case JOINT_CONE_TWIST: {
			PhysicsServer3D::joint_make_cone_twist(p_joint, body_a->get_rid(), local_a, rid_b, local_b);
			for (int i = 0; i < CONE_TWIST_PARAM_MAX; i++) {
				PhysicsServer3D::cone_twist_joint_set_param(p_joint, ConeTwistParam(i), cone_params[i]);
			}
		} break;
		case JOINT_6DOF: {
			PhysicsServer3D::joint_make_generic_6dof(p_joint, body_a->get_rid(), local_a, rid_b, local_b);
			for (int ax = 0; ax < 3; ax++) {
				Vector3::Axis axis = Vector3::Axis(ax);
				for (int i = 0; i < PS3DE::G6DOF_JOINT_MAX; i++) {
					G6DOFParam param = G6DOFParam(i);
					if (_should_replay_g6dof_param(axis, param)) {
						PhysicsServer3D::generic_6dof_joint_set_param(p_joint, axis, param, g6dof_params[ax][i]);
					}
				}
				for (int i = 0; i < PS3DE::G6DOF_JOINT_FLAG_MAX; i++) {
					PhysicsServer3D::generic_6dof_joint_set_flag(p_joint, axis, G6DOFFlag(i), g6dof_flags[ax][i]);
				}
			}
			if (has_angular_target_rotation) {
				PhysicsServer3D::generic_6dof_joint_set_angular_target_rotation(p_joint, angular_target_rotation);
			}
		} break;
		default:
			break;
	}
}

void Joint3D::_notification(int p_what) {
	switch (p_what) {
		case NOTIFICATION_POST_ENTER_TREE: {
			if (is_configured()) {
				_disconnect_signals();
			}
			_update_joint();
		} break;
		case NOTIFICATION_TRANSFORM_CHANGED: {
			if (is_inside_tree()) {
				_update_joint();
			}
		} break;
		case NOTIFICATION_EXIT_TREE: {
			if (is_configured()) {
				_disconnect_signals();
			}
			_update_joint(true);
		} break;
	}
}

void Joint3D::set_node_a(const NodePath &p_node_a) {
	if (a == p_node_a) {
		return;
	}
	if (is_configured()) {
		_disconnect_signals();
	}
	a = p_node_a;
	_update_joint();
}

void Joint3D::set_node_b(const NodePath &p_node_b) {
	if (b == p_node_b) {
		return;
	}
	if (is_configured()) {
		_disconnect_signals();
	}
	b = p_node_b;
	_update_joint();
}

void Joint3D::set_solver_priority(int p_priority) {
	solver_priority = p_priority;
	if (joint.is_valid()) {
		PhysicsServer3D::joint_set_solver_priority(joint, solver_priority);
	}
}

void Joint3D::set_exclude_nodes_from_collision(bool p_enable) {
	if (exclude_from_collision == p_enable) {
		return;
	}
	if (is_configured()) {
		_disconnect_signals();
	}
	_update_joint(true);
	exclude_from_collision = p_enable;
	_update_joint();
}

void Joint3D::set_pin_param(PinParam p_param, real_t p_value) {
	ERR_FAIL_INDEX(p_param, 3);
	pin_params[p_param] = p_value;
	if (is_configured() && joint_type == JOINT_PIN) {
		PhysicsServer3D::pin_joint_set_param(joint, p_param, p_value);
	}
}

real_t Joint3D::get_pin_param(PinParam p_param) const {
	ERR_FAIL_INDEX_V(p_param, 3, 0.0f);
	return pin_params[p_param];
}

void Joint3D::set_hinge_param(HingeParam p_param, real_t p_value) {
	ERR_FAIL_INDEX(p_param, PS3DE::HINGE_JOINT_MAX);
	hinge_params[p_param] = p_value;
	if (is_configured() && joint_type == JOINT_HINGE) {
		PhysicsServer3D::hinge_joint_set_param(joint, p_param, p_value);
	}
}

real_t Joint3D::get_hinge_param(HingeParam p_param) const {
	ERR_FAIL_INDEX_V(p_param, PS3DE::HINGE_JOINT_MAX, 0.0f);
	return hinge_params[p_param];
}

void Joint3D::set_hinge_flag(HingeFlag p_flag, bool p_enabled) {
	ERR_FAIL_INDEX(p_flag, PS3DE::HINGE_JOINT_FLAG_MAX);
	hinge_flags[p_flag] = p_enabled;
	if (is_configured() && joint_type == JOINT_HINGE) {
		PhysicsServer3D::hinge_joint_set_flag(joint, p_flag, p_enabled);
	}
}

bool Joint3D::get_hinge_flag(HingeFlag p_flag) const {
	ERR_FAIL_INDEX_V(p_flag, PS3DE::HINGE_JOINT_FLAG_MAX, false);
	return hinge_flags[p_flag];
}

void Joint3D::set_slider_param(SliderParam p_param, real_t p_value) {
	ERR_FAIL_INDEX(p_param, PS3DE::SLIDER_JOINT_MAX);
	slider_params[p_param] = p_value;
	if (is_configured() && joint_type == JOINT_SLIDER) {
		PhysicsServer3D::slider_joint_set_param(joint, p_param, p_value);
	}
}

real_t Joint3D::get_slider_param(SliderParam p_param) const {
	ERR_FAIL_INDEX_V(p_param, PS3DE::SLIDER_JOINT_MAX, 0.0f);
	return slider_params[p_param];
}

void Joint3D::set_cone_twist_param(ConeTwistParam p_param, real_t p_value) {
	ERR_FAIL_INDEX(p_param, CONE_TWIST_PARAM_MAX);
	cone_params[p_param] = p_value;
	if (is_configured() && joint_type == JOINT_CONE_TWIST) {
		PhysicsServer3D::cone_twist_joint_set_param(joint, p_param, p_value);
	}
}

real_t Joint3D::get_cone_twist_param(ConeTwistParam p_param) const {
	ERR_FAIL_INDEX_V(p_param, CONE_TWIST_PARAM_MAX, 0.0f);
	return cone_params[p_param];
}

void Joint3D::set_g6dof_param(Vector3::Axis p_axis, G6DOFParam p_param, real_t p_value) {
	ERR_FAIL_INDEX(p_axis, 3);
	ERR_FAIL_INDEX(p_param, PS3DE::G6DOF_JOINT_MAX);
	g6dof_params[p_axis][p_param] = p_value;
	if (p_param == PS3DE::G6DOF_JOINT_LINEAR_DRIVE_FORCE_LIMIT) {
		linear_drive_force_limit_set[p_axis] = true;
	} else if (p_param == PS3DE::G6DOF_JOINT_ANGULAR_DRIVE_TORQUE_LIMIT) {
		angular_drive_torque_limit_set[p_axis] = true;
	}
	if (is_configured() && joint_type == JOINT_6DOF) {
		PhysicsServer3D::generic_6dof_joint_set_param(joint, p_axis, p_param, p_value);
	}
}

real_t Joint3D::get_g6dof_param(Vector3::Axis p_axis, G6DOFParam p_param) const {
	ERR_FAIL_INDEX_V(p_axis, 3, 0.0f);
	ERR_FAIL_INDEX_V(p_param, PS3DE::G6DOF_JOINT_MAX, 0.0f);
	return g6dof_params[p_axis][p_param];
}

void Joint3D::set_g6dof_flag(Vector3::Axis p_axis, G6DOFFlag p_flag, bool p_enabled) {
	ERR_FAIL_INDEX(p_axis, 3);
	ERR_FAIL_INDEX(p_flag, PS3DE::G6DOF_JOINT_FLAG_MAX);
	g6dof_flags[p_axis][p_flag] = p_enabled;
	if (is_configured() && joint_type == JOINT_6DOF) {
		PhysicsServer3D::generic_6dof_joint_set_flag(joint, p_axis, p_flag, p_enabled);
	}
}

bool Joint3D::get_g6dof_flag(Vector3::Axis p_axis, G6DOFFlag p_flag) const {
	ERR_FAIL_INDEX_V(p_axis, 3, false);
	ERR_FAIL_INDEX_V(p_flag, PS3DE::G6DOF_JOINT_FLAG_MAX, false);
	return g6dof_flags[p_axis][p_flag];
}

void Joint3D::set_angular_target_rotation(const Quaternion &p_target_rotation) {
	ERR_FAIL_COND_MSG(!(p_target_rotation.is_finite() && p_target_rotation.length_squared() > CMP_EPSILON),
			"Angular target rotation must be a finite, non-zero quaternion.");
	angular_target_rotation = p_target_rotation.normalized();
	has_angular_target_rotation = true;
	if (is_configured() && joint_type == JOINT_6DOF) {
		PhysicsServer3D::generic_6dof_joint_set_angular_target_rotation(joint, angular_target_rotation);
	}
}

Quaternion Joint3D::get_angular_target_rotation() const {
	if (has_angular_target_rotation) {
		return angular_target_rotation;
	}
	if (is_configured() && joint_type == JOINT_6DOF) {
		return PhysicsServer3D::generic_6dof_joint_get_angular_target_rotation(joint);
	}
	return Quaternion();
}

void Joint3D::clear_angular_target_rotation() {
	if (!has_angular_target_rotation) {
		return;
	}
	has_angular_target_rotation = false;
	angular_target_rotation = Quaternion();
	if (is_configured() && joint_type == JOINT_6DOF) {
		for (int ax = 0; ax < 3; ax++) {
			PhysicsServer3D::generic_6dof_joint_set_param(joint, Vector3::Axis(ax),
					PS3DE::G6DOF_JOINT_ANGULAR_SPRING_EQUILIBRIUM_POINT,
					g6dof_params[ax][PS3DE::G6DOF_JOINT_ANGULAR_SPRING_EQUILIBRIUM_POINT]);
		}
	}
}

PackedStringArray Joint3D::get_configuration_warnings() const {
	PackedStringArray warnings = Node3D::get_configuration_warnings();
	if (!warning.is_empty()) {
		warnings.push_back(warning);
	}
	return warnings;
}

#include "servers/display/display_server.hh"
#include "servers/display/display_server.hh"
#include "servers/display/display_server.hh"

// ---------------------------------------------------------------------------
// SoftBody3D
// ---------------------------------------------------------------------------

class MeshInstance3D;
class PhysicsBody3D;

class SoftBody3D : public Node3D
{
public:
	enum DisableMode
	{
		DISABLE_MODE_REMOVE,
		DISABLE_MODE_KEEP_ACTIVE,
	};

	using PinnedPoint = Pair<Pair<int, NodePath>, Pair<Node3D*, Vector3>>;

	RenderInstance3D render_instance;

private:
	Ref<Mesh> mesh;
	PhysicsServer3DRenderingServerHandler* rendering_server_handler = nullptr;

	RID physics_rid;

	DisableMode disable_mode = DISABLE_MODE_REMOVE;

	RID owned_mesh;
	uint32_t collision_mask = 1;
	uint32_t collision_layer = 1;
	NodePath parent_collision_ignore;
	Vector<PinnedPoint> pinned_points;
	bool simulation_started = false;
	bool pinned_points_cache_dirty = true;

	Ref<ArrayMesh> debug_mesh_cache;
	MeshInstance3D* debug_mesh = nullptr;

	bool capture_input_on_drag = false;
	bool ray_pickable = true;

	void _update_pickable();

	void _update_physics_server();
	void _draw_soft_mesh();

	void _prepare_physics_server();
	void _become_mesh_owner();

protected:
	void _notification(int p_what);
	VOLTAIRE_NOTIFICATION(SoftBody3D, Node3D)
	virtual void fti_update_servers_xform() override;
	PackedStringArray get_configuration_warnings() const override;

public:
	virtual bool has_render_instance() const override { return true; }

	void set_mesh(const Ref<Mesh>& p_mesh);
	Ref<Mesh> get_mesh() const { return mesh; }
	AABB get_aabb() const { return mesh.is_valid() ? mesh->get_aabb() : AABB(); }

	RID get_physics_rid() const { return physics_rid; }

	void set_collision_mask(uint32_t p_mask);
	uint32_t get_collision_mask() const;

	void set_collision_layer(uint32_t p_layer);
	uint32_t get_collision_layer() const;

	void set_collision_layer_value(int p_layer_number, bool p_value);
	bool get_collision_layer_value(int p_layer_number) const;

	void set_collision_mask_value(int p_layer_number, bool p_value);
	bool get_collision_mask_value(int p_layer_number) const;

	void set_disable_mode(DisableMode p_mode);
	DisableMode get_disable_mode() const;

	void set_parent_collision_ignore(const NodePath& p_parent_collision_ignore);
	const NodePath& get_parent_collision_ignore() const;
	int get_point_count() const;

	void set_pinned_points_indices(Vector<PinnedPoint> p_pinned_points_indices);
	Vector<PinnedPoint> get_pinned_points_indices();

	void set_simulation_precision(int p_simulation_precision);
	int get_simulation_precision();

	void set_total_mass(real_t p_total_mass);
	real_t get_total_mass();

	void set_linear_stiffness(real_t p_linear_stiffness);
	real_t get_linear_stiffness();

	void set_shrinking_factor(real_t p_shrinking_factor);
	real_t get_shrinking_factor();

	void set_pressure_coefficient(real_t p_pressure_coefficient);
	real_t get_pressure_coefficient();

	void set_damping_coefficient(real_t p_damping_coefficient);
	real_t get_damping_coefficient();

	void set_drag_coefficient(real_t p_drag_coefficient);
	real_t get_drag_coefficient();

	void add_collision_exception_with(Node* rp_node);
	void remove_collision_exception_with(Node* rp_node);

	Vector3 get_point_transform(int p_point_index);

	void pin_point(int p_point_index, bool pin,
		const NodePath& p_spatial_attachment_path = NodePath(), int p_insert_at = -1);
	bool is_point_pinned(int p_point_index) const;

	void _pin_point_deferred(int p_point_index, bool pin, const NodePath p_spatial_attachment_path);

	void set_ray_pickable(bool p_ray_pickable);
	bool is_ray_pickable() const;

	void apply_impulse(int p_point_index, const Vector3& p_impulse);
	void apply_force(int p_point_index, const Vector3& p_force);
	void apply_central_impulse(const Vector3& p_impulse);
	void apply_central_force(const Vector3& p_force);

	SoftBody3D();
	~SoftBody3D();

private:
	void _make_cache_dirty();
	void _update_cache_pin_points_datas();

	void _pin_point_on_physics_server(int p_point_index, bool pin);
	void _add_pinned_point(
		int p_point_index, const NodePath& p_spatial_attachment_path, int p_insert_at = -1);
	void _reset_points_offsets();

	void _remove_pinned_point(int p_point_index);
	int _get_pinned_point(int p_point_index, PinnedPoint*& r_point) const;
	int _has_pinned_point(int p_point_index) const;
};

void SoftBody3D::_update_pickable()
{
	if (!is_inside_tree()) {
		return;
	}
	bool pickable = ray_pickable && is_visible_in_tree();
	PhysicsServer3D::soft_body_set_ray_pickable(physics_rid, pickable);
}

void SoftBody3D::set_mesh(const Ref<Mesh>& p_mesh)
{
	mesh = p_mesh;
	render_instance.set_base(mesh.is_valid() ? mesh->get_rid() : RID());
	if (is_inside_tree()) {
		_prepare_physics_server();
	}
}

void SoftBody3D::fti_update_servers_xform()
{
	render_instance.fti_update_servers_xform(this);
}

void SoftBody3D::_notification(int p_what)
{
	render_instance.notification(this, p_what);

	switch (p_what) {
	case NOTIFICATION_ENTER_WORLD: {
		if (Engine::is_editor_hint()) {
		}

		RID space = get_world_3d()->get_space();
		PhysicsServer3D::soft_body_set_space(physics_rid, space);
		_prepare_physics_server();
	} break;

	case NOTIFICATION_READY: {
		if (!parent_collision_ignore.is_empty()) {
			add_collision_exception_with(get_node(parent_collision_ignore));
		}
	} break;

	case NOTIFICATION_TRANSFORM_CHANGED: {
		if (Engine::is_editor_hint()) {
			_reset_points_offsets();
			return;
		}

		PhysicsServer3D::soft_body_set_transform(
			physics_rid, get_global_transform());

		set_notify_transform(false);
		// Required to be top level with Transform at center of world in order to modify
		// Renderer only to support custom Transform
		set_as_top_level(true);
		set_transform(Transform3D());
		set_notify_transform(true);
	} break;

	case NOTIFICATION_VISIBILITY_CHANGED: {
		_update_pickable();
	} break;

	case NOTIFICATION_EXIT_WORLD: {
		PhysicsServer3D::soft_body_set_space(physics_rid, RID());
	} break;

	case NOTIFICATION_DISABLED: {
		if (is_inside_tree() && (disable_mode == DISABLE_MODE_REMOVE)) {
			_prepare_physics_server();
		}
	} break;

	case NOTIFICATION_ENABLED: {
		if (is_inside_tree() && (disable_mode == DISABLE_MODE_REMOVE)) {
			_prepare_physics_server();
		}
	} break;
	}
}

PackedStringArray SoftBody3D::get_configuration_warnings() const
{
	PackedStringArray warnings = Node3D::get_configuration_warnings();
	render_instance.append_geometry_warnings(warnings);

	if (mesh.is_null()) {
		warnings.push_back(RTR("This body will be ignored until you set a mesh."));
	}

	return warnings;
}

void SoftBody3D::_update_physics_server()
{
	if (!simulation_started) {
		return;
	}

	_update_cache_pin_points_datas();
	// Submit bone attachment
	const int pinned_points_indices_size = pinned_points.size();
	const PinnedPoint* r = pinned_points.ptr();
	for (int i = 0; i < pinned_points_indices_size; ++i) {
		if (r[i].second.first) {
			PhysicsServer3D::soft_body_move_point(physics_rid, r[i].first.first,
				r[i].second.first->get_global_transform().xform(r[i].second.second));
		}
	}
}

void SoftBody3D::set_collision_mask(uint32_t p_mask)
{
	collision_mask = p_mask;
	PhysicsServer3D::soft_body_set_collision_mask(physics_rid, p_mask);
}

uint32_t SoftBody3D::get_collision_mask() const { return collision_mask; }

void SoftBody3D::set_collision_layer(uint32_t p_layer)
{
	collision_layer = p_layer;
	PhysicsServer3D::soft_body_set_collision_layer(physics_rid, p_layer);
}

uint32_t SoftBody3D::get_collision_layer() const { return collision_layer; }

void SoftBody3D::set_collision_layer_value(int p_layer_number, bool p_value)
{
	ERR_FAIL_COND_MSG(
		p_layer_number < 1, "Collision layer number must be between 1 and 32 inclusive.");
	ERR_FAIL_COND_MSG(
		p_layer_number > 32, "Collision layer number must be between 1 and 32 inclusive.");
	uint32_t collision_layer_new = get_collision_layer();
	if (p_value) {
		collision_layer_new |= 1 << (p_layer_number - 1);
	}
	else {
		collision_layer_new &= ~(1 << (p_layer_number - 1));
	}
	set_collision_layer(collision_layer_new);
}

bool SoftBody3D::get_collision_layer_value(int p_layer_number) const
{
	ERR_FAIL_COND_V_MSG(
		p_layer_number < 1, false, "Collision layer number must be between 1 and 32 inclusive.");
	ERR_FAIL_COND_V_MSG(
		p_layer_number > 32, false, "Collision layer number must be between 1 and 32 inclusive.");
	return get_collision_layer() & (1 << (p_layer_number - 1));
}

void SoftBody3D::set_collision_mask_value(int p_layer_number, bool p_value)
{
	ERR_FAIL_COND_MSG(
		p_layer_number < 1, "Collision layer number must be between 1 and 32 inclusive.");
	ERR_FAIL_COND_MSG(
		p_layer_number > 32, "Collision layer number must be between 1 and 32 inclusive.");
	uint32_t mask = get_collision_mask();
	if (p_value) {
		mask |= 1 << (p_layer_number - 1);
	}
	else {
		mask &= ~(1 << (p_layer_number - 1));
	}
	set_collision_mask(mask);
}

bool SoftBody3D::get_collision_mask_value(int p_layer_number) const
{
	ERR_FAIL_COND_V_MSG(
		p_layer_number < 1, false, "Collision layer number must be between 1 and 32 inclusive.");
	ERR_FAIL_COND_V_MSG(
		p_layer_number > 32, false, "Collision layer number must be between 1 and 32 inclusive.");
	return get_collision_mask() & (1 << (p_layer_number - 1));
}

void SoftBody3D::set_disable_mode(DisableMode p_mode)
{
	if (disable_mode == p_mode) {
		return;
	}

	disable_mode = p_mode;

	if (mesh.is_valid() && is_inside_tree() && !is_enabled()) {
		_prepare_physics_server();
	}
}

SoftBody3D::DisableMode SoftBody3D::get_disable_mode() const { return disable_mode; }

void SoftBody3D::set_parent_collision_ignore(const NodePath& p_parent_collision_ignore)
{
	parent_collision_ignore = p_parent_collision_ignore;
}

const NodePath& SoftBody3D::get_parent_collision_ignore() const { return parent_collision_ignore; }

void SoftBody3D::set_pinned_points_indices(Vector<SoftBody3D::PinnedPoint> p_pinned_points_indices)
{
	pinned_points = p_pinned_points_indices;
	for (int i = pinned_points.size() - 1; 0 <= i; --i) {
		pin_point(p_pinned_points_indices[i].first.first, true);
	}
}

Vector<SoftBody3D::PinnedPoint> SoftBody3D::get_pinned_points_indices() { return pinned_points; }

int SoftBody3D::get_simulation_precision()
{
	return PhysicsServer3D::soft_body_get_simulation_precision(physics_rid);
}

void SoftBody3D::set_simulation_precision(int p_simulation_precision)
{
	PhysicsServer3D::soft_body_set_simulation_precision(
		physics_rid, p_simulation_precision);
}

real_t SoftBody3D::get_total_mass()
{
	return PhysicsServer3D::soft_body_get_total_mass(physics_rid);
}

void SoftBody3D::set_total_mass(real_t p_total_mass)
{
	PhysicsServer3D::soft_body_set_total_mass(physics_rid, p_total_mass);
}

void SoftBody3D::set_linear_stiffness(real_t p_linear_stiffness)
{
	PhysicsServer3D::soft_body_set_linear_stiffness(
		physics_rid, p_linear_stiffness);
}

real_t SoftBody3D::get_linear_stiffness()
{
	return PhysicsServer3D::soft_body_get_linear_stiffness(physics_rid);
}

void SoftBody3D::set_shrinking_factor(real_t p_shrinking_factor)
{
	PhysicsServer3D::soft_body_set_shrinking_factor(
		physics_rid, p_shrinking_factor);
}

real_t SoftBody3D::get_shrinking_factor()
{
	return PhysicsServer3D::soft_body_get_shrinking_factor(physics_rid);
}

real_t SoftBody3D::get_pressure_coefficient()
{
	return PhysicsServer3D::soft_body_get_pressure_coefficient(physics_rid);
}

void SoftBody3D::set_pressure_coefficient(real_t p_pressure_coefficient)
{
	PhysicsServer3D::soft_body_set_pressure_coefficient(
		physics_rid, p_pressure_coefficient);
}

real_t SoftBody3D::get_damping_coefficient()
{
	return PhysicsServer3D::soft_body_get_damping_coefficient(physics_rid);
}

void SoftBody3D::set_damping_coefficient(real_t p_damping_coefficient)
{
	PhysicsServer3D::soft_body_set_damping_coefficient(
		physics_rid, p_damping_coefficient);
}

real_t SoftBody3D::get_drag_coefficient()
{
	return PhysicsServer3D::soft_body_get_drag_coefficient(physics_rid);
}

void SoftBody3D::set_drag_coefficient(real_t p_drag_coefficient)
{
	PhysicsServer3D::soft_body_set_drag_coefficient(
		physics_rid, p_drag_coefficient);
}

Vector3 SoftBody3D::get_point_transform(int p_point_index)
{
	return PhysicsServer3D::soft_body_get_point_global_position(
		physics_rid, p_point_index);
}

int SoftBody3D::get_point_count() const
{
	if (mesh.is_null()) {
		return 0;
	}

	const int vertex_count = mesh->surface_get_array_len(0);
	ERR_FAIL_COND_V(vertex_count < 0, 0);
	return vertex_count;
}

void SoftBody3D::apply_impulse(int p_point_index, const Vector3& p_impulse)
{
	PhysicsServer3D::soft_body_apply_point_impulse(
		physics_rid, p_point_index, p_impulse);
}

void SoftBody3D::apply_force(int p_point_index, const Vector3& p_force)
{
	PhysicsServer3D::soft_body_apply_point_force(
		physics_rid, p_point_index, p_force);
}

void SoftBody3D::apply_central_impulse(const Vector3& p_impulse)
{
	PhysicsServer3D::soft_body_apply_central_impulse(physics_rid, p_impulse);
}

void SoftBody3D::apply_central_force(const Vector3& p_force)
{
	PhysicsServer3D::soft_body_apply_central_force(physics_rid, p_force);
}

void SoftBody3D::pin_point(
	int p_point_index, bool pin, const NodePath& p_spatial_attachment_path, int p_insert_at)
{
	ERR_FAIL_COND_MSG(p_insert_at < -1 || p_insert_at >= pinned_points.size(),
		"Invalid index for pin point insertion position.");
	_pin_point_on_physics_server(p_point_index, pin);
	if (pin) {
		_add_pinned_point(p_point_index, p_spatial_attachment_path, p_insert_at);
	}
	else {
		_remove_pinned_point(p_point_index);
	}
}

void SoftBody3D::_pin_point_deferred(
	int p_point_index, bool pin, const NodePath p_spatial_attachment_path)
{
	pin_point(p_point_index, pin, p_spatial_attachment_path);
	_make_cache_dirty();
}

bool SoftBody3D::is_point_pinned(int p_point_index) const
{
	return -1 != _has_pinned_point(p_point_index);
}

void SoftBody3D::set_ray_pickable(bool p_ray_pickable)
{
	ray_pickable = p_ray_pickable;
	_update_pickable();
}

bool SoftBody3D::is_ray_pickable() const { return ray_pickable; }

SoftBody3D::SoftBody3D()
{
	rendering_server_handler = memnew(PhysicsServer3DRenderingServerHandler);
	if (PhysicsServer3D::is_initialized()) {
		physics_rid = PhysicsServer3D::soft_body_create();
	}
}

SoftBody3D::~SoftBody3D()
{
	memdelete(rendering_server_handler);
	if (physics_rid.is_valid() && PhysicsServer3D::is_initialized()) {
		PhysicsServer3D::free_rid(physics_rid);
	}
}

void SoftBody3D::_make_cache_dirty() { pinned_points_cache_dirty = true; }

void SoftBody3D::_pin_point_on_physics_server(int p_point_index, bool pin)
{
	PhysicsServer3D::soft_body_pin_point(physics_rid, p_point_index, pin);
}

void SoftBody3D::_remove_pinned_point(int p_point_index)
{
	const int id(_has_pinned_point(p_point_index));
	if (-1 != id) {
		pinned_points.remove_at(id);
	}
}

int SoftBody3D::_get_pinned_point(int p_point_index, SoftBody3D::PinnedPoint*& r_point) const
{
	const int id = _has_pinned_point(p_point_index);
	if (-1 == id) {
		r_point = nullptr;
		return -1;
	}
	else {
		r_point = const_cast<SoftBody3D::PinnedPoint*>(&pinned_points.ptr()[id]);
		return id;
	}
}

int SoftBody3D::_has_pinned_point(int p_point_index) const
{
	const PinnedPoint* r = pinned_points.ptr();
	for (int i = pinned_points.size() - 1; 0 <= i; --i) {
		if (p_point_index == r[i].first.first) {
			return i;
		}
	}
	return -1;
}

void SoftBody3D::_prepare_physics_server() {}

void SoftBody3D::_update_cache_pin_points_datas() {}

void SoftBody3D::_reset_points_offsets() {}

void SoftBody3D::_add_pinned_point(int, NodePath const&, int) {}

void SoftBody3D::add_collision_exception_with(Node*) {}

#include "servers/display/display_server.hh"

#include <cfloat> // FLT_MAX

#include "servers/display/display_server.hh"

// ---------------------------------------------------------------------------
// Shape3D
// ---------------------------------------------------------------------------

RID Shape3D::_create_shape_rid(ShapeType p_type)
{
	switch (p_type) {
	case SHAPE_WORLD_BOUNDARY:
		return PhysicsServer3D::shape_create(PS3DE::SHAPE_WORLD_BOUNDARY);
	case SHAPE_SEPARATION_RAY:
		return PhysicsServer3D::shape_create(PS3DE::SHAPE_SEPARATION_RAY);
	case SHAPE_SPHERE:
		return PhysicsServer3D::shape_create(PS3DE::SHAPE_SPHERE);
	case SHAPE_BOX:
		return PhysicsServer3D::shape_create(PS3DE::SHAPE_BOX);
	case SHAPE_CAPSULE:
		return PhysicsServer3D::shape_create(PS3DE::SHAPE_CAPSULE);
	case SHAPE_CYLINDER:
		return PhysicsServer3D::shape_create(PS3DE::SHAPE_CYLINDER);
	case SHAPE_CONVEX_POLYGON:
		return PhysicsServer3D::shape_create(PS3DE::SHAPE_CONVEX_POLYGON);
	case SHAPE_CONCAVE_POLYGON:
		return PhysicsServer3D::shape_create(PS3DE::SHAPE_CONCAVE_POLYGON);
	case SHAPE_HEIGHTMAP:
		return PhysicsServer3D::shape_create(PS3DE::SHAPE_HEIGHTMAP);
	}
	return RID();
}

void Shape3D::_ensure_heightmap_initialized()
{
	if (shape_type == SHAPE_HEIGHTMAP && map_data.size() != map_width * map_depth) {
		map_data.resize(map_width * map_depth);
		real_t* w = map_data.ptrw();
		for (int i = 0; i < map_width * map_depth; i++) {
			w[i] = 0.0;
		}
	}
}

void Shape3D::set_shape_type(ShapeType p_type)
{
	if (shape_type == p_type) {
		return;
	}
	if (shape.is_valid() && PhysicsServer3D::is_initialized()) {
		PhysicsServer3D::free_rid(shape);
	}
	shape_type = p_type;
	shape = _create_shape_rid(shape_type);
	_ensure_heightmap_initialized();
	if (custom_bias != 0.0) {
		PhysicsServer3D::shape_set_custom_solver_bias(shape, custom_bias);
	}
	if (margin != 0.04) {
		PhysicsServer3D::shape_set_margin(shape, margin);
	}
	_update_shape();
}

// World boundary

void Shape3D::set_plane(const Plane& p_plane)
{
	plane = p_plane;
	_update_shape();
}

const Plane& Shape3D::get_plane() const { return plane; }

// Separation ray

void Shape3D::set_length(float p_length)
{
	length = p_length;
	_update_shape();
}

float Shape3D::get_length() const { return length; }

void Shape3D::set_slide_on_slope(bool p_active)
{
	slide_on_slope = p_active;
	_update_shape();
}

bool Shape3D::get_slide_on_slope() const { return slide_on_slope; }

// Sphere / Capsule / Cylinder

void Shape3D::set_radius(float p_radius)
{
	ERR_FAIL_COND_MSG(p_radius < 0.0f, "Shape3D radius cannot be negative.");
	radius = p_radius;
	if (shape_type == SHAPE_CAPSULE && height < radius * 2.0f) {
		height = radius * 2.0f;
	}
	_update_shape();
}

float Shape3D::get_radius() const { return radius; }

void Shape3D::set_height(float p_height)
{
	ERR_FAIL_COND_MSG(p_height < 0.0f, "Shape3D height cannot be negative.");
	height = p_height;
	if (shape_type == SHAPE_CAPSULE && radius > height * 0.5f) {
		radius = height * 0.5f;
	}
	_update_shape();
}

float Shape3D::get_height() const { return height; }

void Shape3D::set_mid_height(real_t p_mid_height)
{
	ERR_FAIL_COND_MSG(p_mid_height < 0.0f, "Shape3D mid-height cannot be negative.");
	height = p_mid_height + radius * 2.0f;
	_update_shape();
}

real_t Shape3D::get_mid_height() const { return height - radius * 2.0f; }

// Box

void Shape3D::set_size(const Vector3& p_size)
{
	ERR_FAIL_COND_MSG(
		p_size.x < 0 || p_size.y < 0 || p_size.z < 0, "Shape3D size cannot be negative.");
	size = p_size;
	_update_shape();
}

Vector3 Shape3D::get_size() const { return size; }

// Convex polygon

void Shape3D::set_points(const Vector<Vector3>& p_points)
{
	points = p_points;
	_update_shape();
}

Vector<Vector3> Shape3D::get_points() const { return points; }

// Concave polygon

void Shape3D::set_faces(const Vector<Vector3>& p_faces)
{
	faces = p_faces;
	_update_shape();
}

Vector<Vector3> Shape3D::get_faces() const { return faces; }

void Shape3D::set_backface_collision_enabled(bool p_enabled)
{
	backface_collision = p_enabled;
	if (!faces.is_empty()) {
		_update_shape();
	}
}

bool Shape3D::is_backface_collision_enabled() const { return backface_collision; }

// Heightmap

void Shape3D::set_map_width(int p_new)
{
	if (p_new < 1) {
		// ignore
	}
	else if (map_width != p_new) {
		_ensure_heightmap_initialized();
		int was_size = map_width * map_depth;
		map_width = p_new;

		int new_size = map_width * map_depth;
		map_data.resize(new_size);

		real_t* w = map_data.ptrw();
		while (was_size < new_size) {
			w[was_size++] = 0.0;
		}

		_update_shape();
	}
}

int Shape3D::get_map_width() const { return map_width; }

void Shape3D::set_map_depth(int p_new)
{
	if (p_new < 1) {
		// ignore
	}
	else if (map_depth != p_new) {
		_ensure_heightmap_initialized();
		int was_size = map_width * map_depth;
		map_depth = p_new;

		int new_size = map_width * map_depth;
		map_data.resize(new_size);

		real_t* w = map_data.ptrw();
		while (was_size < new_size) {
			w[was_size++] = 0.0;
		}

		_update_shape();
	}
}

int Shape3D::get_map_depth() const { return map_depth; }

void Shape3D::set_map_data(Vector<real_t> p_new)
{
	int expected_size = (map_width * map_depth);
	if (p_new.size() != expected_size) {
		return;
	}

	map_data.resize(expected_size);
	real_t* w = map_data.ptrw();
	const real_t* r = p_new.ptr();
	for (int i = 0; i < expected_size; i++) {
		real_t val = r[i];
		w[i] = val;
		if (i == 0) {
			min_height = val;
			max_height = val;
		}
		else {
			if (min_height > val) {
				min_height = val;
			}
			if (max_height < val) {
				max_height = val;
			}
		}
	}

	_update_shape();
}

Vector<real_t> Shape3D::get_map_data() const { return map_data; }

real_t Shape3D::get_min_height() const { return min_height; }

real_t Shape3D::get_max_height() const { return max_height; }

void Shape3D::update_map_data_from_image(
	const Ref<Image>& p_image, real_t p_height_min, real_t p_height_max)
{
	ERR_FAIL_COND_MSG(
		p_image.is_null(), "Heightmap update image requires a valid Image reference.");
	ERR_FAIL_COND_MSG(p_image->get_format() != Image::FORMAT_RF &&
						  p_image->get_format() != Image::FORMAT_RH &&
						  p_image->get_format() != Image::FORMAT_R8,
		"Heightmap update image requires Image in format FORMAT_RF (32 bit), FORMAT_RH (16 bit), "
		"or FORMAT_R8 (8 bit).");
	ERR_FAIL_COND_MSG(
		p_image->get_width() < 2, "Heightmap update image requires a minimum Image width of 2.");
	ERR_FAIL_COND_MSG(
		p_image->get_height() < 2, "Heightmap update image requires a minimum Image height of 2.");
	ERR_FAIL_COND_MSG(p_height_min > p_height_max,
		"Heightmap update image requires height_max to be greater than height_min.");

	map_width = p_image->get_width();
	map_depth = p_image->get_height();
	map_data.resize(map_width * map_depth);

	real_t new_min_height = FLT_MAX;
	real_t new_max_height = -FLT_MAX;

	float remap_height_min = float(p_height_min);
	float remap_height_max = float(p_height_max);

	real_t* map_data_ptrw = map_data.ptrw();

	switch (p_image->get_format()) {
	case Image::FORMAT_RF: {
		const float* image_data_ptr = (float*)p_image->get_data().ptr();

		for (int i = 0; i < map_data.size(); i++) {
			float pixel_value = image_data_ptr[i];

			DEV_ASSERT(pixel_value >= 0.0 && pixel_value <= 1.0);

			real_t height_value =
				Math::remap(pixel_value, 0.0f, 1.0f, remap_height_min, remap_height_max);

			if (height_value < new_min_height) {
				new_min_height = height_value;
			}
			if (height_value > new_max_height) {
				new_max_height = height_value;
			}

			map_data_ptrw[i] = height_value;
		}

	} break;

	case Image::FORMAT_RH: {
		const uint16_t* image_data_ptr = (uint16_t*)p_image->get_data().ptr();

		for (int i = 0; i < map_data.size(); i++) {
			float pixel_value = Math::half_to_float(image_data_ptr[i]);

			DEV_ASSERT(pixel_value >= 0.0 && pixel_value <= 1.0);

			real_t height_value =
				Math::remap(pixel_value, 0.0f, 1.0f, remap_height_min, remap_height_max);

			if (height_value < new_min_height) {
				new_min_height = height_value;
			}
			if (height_value > new_max_height) {
				new_max_height = height_value;
			}

			map_data_ptrw[i] = height_value;
		}

	} break;

	case Image::FORMAT_R8: {
		const uint8_t* image_data_ptr = (uint8_t*)p_image->get_data().ptr();

		for (int i = 0; i < map_data.size(); i++) {
			float pixel_value = float(image_data_ptr[i] / 255.0);

			DEV_ASSERT(pixel_value >= 0.0 && pixel_value <= 1.0);

			real_t height_value =
				Math::remap(pixel_value, 0.0f, 1.0f, remap_height_min, remap_height_max);

			if (height_value < new_min_height) {
				new_min_height = height_value;
			}
			if (height_value > new_max_height) {
				new_max_height = height_value;
			}

			map_data_ptrw[i] = height_value;
		}

	} break;

	default: {
		return;
	}
	}

	min_height = new_min_height;
	max_height = new_max_height;

	_update_shape();
}

// Debug & bounds

Vector<Vector3> Shape3D::get_debug_mesh_lines() const
{
	switch (shape_type) {
	case SHAPE_WORLD_BOUNDARY: {
		Plane p = plane;
		Vector3 n1 = p.get_any_perpendicular_normal();
		Vector3 n2 = p.normal.cross(n1).normalized();

		Vector3 pface[4] = {
			p.normal * p.d + n1 * 10.0 + n2 * 10.0,
			p.normal * p.d + n1 * 10.0 + n2 * -10.0,
			p.normal * p.d + n1 * -10.0 + n2 * -10.0,
			p.normal * p.d + n1 * -10.0 + n2 * 10.0,
		};

		Vector<Vector3> wb_points = {pface[0], pface[1], pface[1], pface[2], pface[2], pface[3],
			pface[3], pface[0], p.normal * p.d, p.normal * p.d + p.normal * 3};
		return wb_points;
	}
	case SHAPE_SEPARATION_RAY: {
		return {Vector3(), Vector3(0, 0, length)};
	}
	case SHAPE_SPHERE: {
		Vector<Vector3> sphere_points;
		for (int i = 0; i <= 360; i++) {
			float ra = Math::deg_to_rad((float)i);
			float rb = Math::deg_to_rad((float)i + 1);
			Point2 a = Vector2(Math::sin(ra), Math::cos(ra)) * radius;
			Point2 b = Vector2(Math::sin(rb), Math::cos(rb)) * radius;

			sphere_points.push_back(Vector3(a.x, 0, a.y));
			sphere_points.push_back(Vector3(b.x, 0, b.y));
			sphere_points.push_back(Vector3(0, a.x, a.y));
			sphere_points.push_back(Vector3(0, b.x, b.y));
			sphere_points.push_back(Vector3(a.x, a.y, 0));
			sphere_points.push_back(Vector3(b.x, b.y, 0));
		}
		return sphere_points;
	}
	case SHAPE_BOX: {
		return Vector<Vector3>();
	}
	case SHAPE_CAPSULE: {
		Vector<Vector3> capsule_points;
		Vector3 d(0, height * 0.5f - radius, 0);
		for (int i = 0; i < 360; i++) {
			float ra = Math::deg_to_rad((float)i);
			float rb = Math::deg_to_rad((float)i + 1);
			Point2 a = Vector2(Math::sin(ra), Math::cos(ra)) * radius;
			Point2 b = Vector2(Math::sin(rb), Math::cos(rb)) * radius;

			capsule_points.push_back(Vector3(a.x, 0, a.y) + d);
			capsule_points.push_back(Vector3(b.x, 0, b.y) + d);

			capsule_points.push_back(Vector3(a.x, 0, a.y) - d);
			capsule_points.push_back(Vector3(b.x, 0, b.y) - d);

			if (i % 90 == 0) {
				capsule_points.push_back(Vector3(a.x, 0, a.y) + d);
				capsule_points.push_back(Vector3(a.x, 0, a.y) - d);
			}

			Vector3 dud = i < 180 ? d : -d;

			capsule_points.push_back(Vector3(0, a.x, a.y) + dud);
			capsule_points.push_back(Vector3(0, b.x, b.y) + dud);
			capsule_points.push_back(Vector3(a.y, a.x, 0) + dud);
			capsule_points.push_back(Vector3(b.y, b.x, 0) + dud);
		}
		return capsule_points;
	}
	case SHAPE_CYLINDER: {
		Vector<Vector3> cylinder_points;
		Vector3 d(0, height * 0.5, 0);
		for (int i = 0; i < 360; i++) {
			float ra = Math::deg_to_rad((float)i);
			float rb = Math::deg_to_rad((float)i + 1);
			Point2 a = Vector2(Math::sin(ra), Math::cos(ra)) * radius;
			Point2 b = Vector2(Math::sin(rb), Math::cos(rb)) * radius;

			cylinder_points.push_back(Vector3(a.x, 0, a.y) + d);
			cylinder_points.push_back(Vector3(b.x, 0, b.y) + d);

			cylinder_points.push_back(Vector3(a.x, 0, a.y) - d);
			cylinder_points.push_back(Vector3(b.x, 0, b.y) - d);

			if (i % 90 == 0) {
				cylinder_points.push_back(Vector3(a.x, 0, a.y) + d);
				cylinder_points.push_back(Vector3(a.x, 0, a.y) - d);
			}
		}
		return cylinder_points;
	}
	case SHAPE_CONVEX_POLYGON: {
		return Vector<Vector3>();
	}
	case SHAPE_CONCAVE_POLYGON: {
		HashSet<DrawEdge> edges;

		int index_count = faces.size();
		ERR_FAIL_COND_V((index_count % 3) != 0, Vector<Vector3>());

		const Vector3* r = faces.ptr();

		for (int i = 0; i < index_count; i += 3) {
			for (int j = 0; j < 3; j++) {
				edges.insert(make_draw_edge(r[i + j], r[i + ((j + 1) % 3)]));
			}
		}

		Vector<Vector3> concave_points;
		concave_points.resize(edges.size() * 2);
		int idx = 0;
		for (const DrawEdge& E : edges) {
			concave_points.write[idx + 0] = E.first;
			concave_points.write[idx + 1] = E.second;
			idx += 2;
		}
		return concave_points;
	}
	case SHAPE_HEIGHTMAP: {
		Vector<Vector3> hm_points;
		if ((map_width != 0) && (map_depth != 0) && map_data.size() >= map_width * map_depth) {
			Vector2 hm_size(map_width - 1, map_depth - 1);
			Vector2 start = hm_size * -0.5;

			const real_t* r = map_data.ptr();

			hm_points.resize(((map_width - 1) * map_depth * 2) + (map_width * (map_depth - 1) * 2) +
							 ((map_width - 1) * (map_depth - 1) * 2));

			int r_offset = 0;
			int w_offset = 0;
			for (int d = 0; d < map_depth; d++) {
				Vector3 h_pt(start.x, 0.0, start.y);

				for (int w = 0; w < map_width; w++) {
					h_pt.y = r[r_offset++];

					if (w != map_width - 1) {
						hm_points.write[w_offset++] = h_pt;
						hm_points.write[w_offset++] = Vector3(h_pt.x + 1.0, r[r_offset], h_pt.z);
					}

					if (d != map_depth - 1) {
						hm_points.write[w_offset++] = h_pt;
						hm_points.write[w_offset++] =
							Vector3(h_pt.x, r[r_offset + map_width - 1], h_pt.z + 1.0);
					}

					if ((w != map_width - 1) && (d != map_depth - 1)) {
						hm_points.write[w_offset++] = Vector3(h_pt.x + 1.0, r[r_offset], h_pt.z);
						hm_points.write[w_offset++] =
							Vector3(h_pt.x, r[r_offset + map_width - 1], h_pt.z + 1.0);
					}

					h_pt.x += 1.0;
				}

				start.y += 1.0;
			}
		}
		return hm_points;
	}
	}
	return Vector<Vector3>();
}

Ref<ArrayMesh> Shape3D::get_debug_arraymesh_faces(const Color& p_modulate) const
{
	(void)p_modulate;
	switch (shape_type) {
	case SHAPE_WORLD_BOUNDARY:
	case SHAPE_SEPARATION_RAY:
	case SHAPE_SPHERE:
	case SHAPE_BOX:
	case SHAPE_CAPSULE:
	case SHAPE_CYLINDER:
	case SHAPE_CONVEX_POLYGON:
	case SHAPE_CONCAVE_POLYGON:
	case SHAPE_HEIGHTMAP:
	default:
		return memnew(ArrayMesh);
	}
}

real_t Shape3D::get_enclosing_radius() const
{
	switch (shape_type) {
	case SHAPE_WORLD_BOUNDARY:
		return 0;
	case SHAPE_SEPARATION_RAY:
		return length;
	case SHAPE_SPHERE:
		return radius;
	case SHAPE_BOX:
		return size.length() / 2;
	case SHAPE_CAPSULE:
		return height * 0.5f;
	case SHAPE_CYLINDER:
		return Vector2(radius, height * 0.5).length();
	case SHAPE_CONVEX_POLYGON: {
		const Vector3* read = points.ptr();
		real_t r = 0.0;
		for (int i = 0; i < points.size(); i++) {
			r = MAX(read[i].length_squared(), r);
		}
		return Math::sqrt(r);
	}
	case SHAPE_CONCAVE_POLYGON: {
		const Vector3* read = faces.ptr();
		real_t r = 0.0;
		for (int i = 0; i < faces.size(); i++) {
			r = MAX(read[i].length_squared(), r);
		}
		return Math::sqrt(r);
	}
	case SHAPE_HEIGHTMAP:
		return Vector3(real_t(map_width), max_height - min_height, real_t(map_depth)).length();
	}
	return 0;
}

void Shape3D::add_vertices_to_array(Vector<Vector3>& array, const Transform3D& p_xform)
{
	Vector<Vector3> toadd = get_debug_mesh_lines();

	if (toadd.size()) {
		int base = array.size();
		array.resize(base + toadd.size());
		Vector3* w = array.ptrw();
		for (int i = 0; i < toadd.size(); i++) {
			w[i + base] = p_xform.xform(toadd[i]);
		}
	}
}

void Shape3D::set_custom_solver_bias(real_t p_bias)
{
	custom_bias = p_bias;
	PhysicsServer3D::shape_set_custom_solver_bias(shape, custom_bias);
}

real_t Shape3D::get_custom_solver_bias() const { return custom_bias; }

real_t Shape3D::get_margin() const { return margin; }

void Shape3D::set_margin(real_t p_margin)
{
	margin = p_margin;
	PhysicsServer3D::shape_set_margin(shape, margin);
}

void Shape3D::set_debug_color(const Color& p_color)
{
	if (p_color == debug_color) {
		return;
	}

	debug_color = p_color;
#ifdef DEBUG_ENABLED
	debug_properties_edited = true;
#endif // DEBUG_ENABLED
	_update_shape();
}

Color Shape3D::get_debug_color() const { return debug_color; }

void Shape3D::set_debug_fill(bool p_fill)
{
	if (p_fill == debug_fill) {
		return;
	}

	debug_fill = p_fill;
#ifdef DEBUG_ENABLED
	debug_properties_edited = true;
#endif // DEBUG_ENABLED
	_update_shape();
}

bool Shape3D::get_debug_fill() const { return debug_fill; }

void physics_3d_sync_shape_params(RID p_shape, int p_type, const Plane& p_plane, float p_length,
	bool p_slide_on_slope, float p_radius, float p_height, const Vector3& p_size,
	const Vector<Vector3>& p_points, const Vector<Vector3>& p_faces, bool p_backface_collision,
	const Vector<real_t>& p_map_data, int p_map_width, int p_map_depth);

void Shape3D::_update_shape()
{
	if (shape.is_valid() && PhysicsServer3D::is_initialized()) {
		physics_3d_sync_shape_params(shape, (int)shape_type, plane, length, slide_on_slope, radius,
			height, size, points, faces, backface_collision, map_data, map_width, map_depth);
	}
	emit_changed();
	debug_mesh_cache.unref();
}

Shape3D::Shape3D(ShapeType p_type) : shape_type(p_type)
{
	shape = _create_shape_rid(shape_type);
	_ensure_heightmap_initialized();
	_update_shape();
}

Shape3D::~Shape3D()
{
	ERR_FAIL_COND(!PhysicsServer3D::is_initialized());
	PhysicsServer3D::free_rid(shape);
}

Ref<ArrayMesh> Shape3D::get_debug_mesh()
{
	if (debug_mesh_cache.is_null()) {
		debug_mesh_cache.instantiate();
	}
	return debug_mesh_cache;
}
#endif // !defined(_3D_DISABLED)
#if !defined(_3D_DISABLED)
#include "servers/display/display_server.hh"

#include "servers/display/display_server.hh"
#include "servers/display/display_server.hh"

class CameraAttributes;
class Light3D;
class Mesh;
class Sky;

// ---------------------------------------------------------------------------
// LightmapGIData
// ---------------------------------------------------------------------------

class LightmapGIData : public Resource
{
public:
	enum ShadowmaskMode
	{
		SHADOWMASK_MODE_NONE,
		SHADOWMASK_MODE_REPLACE,
		SHADOWMASK_MODE_OVERLAY,
		SHADOWMASK_MODE_ONLY,
	};

private:
	// The 'merged' texture atlases actually used by the renderer.
	Ref<TextureLayered> combined_light_texture;
	Ref<TextureLayered> combined_shadowmask_texture;

	bool uses_spherical_harmonics = false;
	bool interior = false;

	bool _uses_packed_directional = false;

	RID lightmap;
	AABB bounds;
	float baked_exposure = 1.0;
	uint32_t lightprobe_hash = 0;

	using User = Pair<Pair<NodePath, int32_t>, Pair<Rect2, int>>;

	Vector<User> users;

	void _reset_lightmap_textures();
	void _reset_shadowmask_textures();

protected:

public:
	void add_user(const NodePath& p_path, const Rect2& p_uv_scale, int p_slice_index,
		int32_t p_sub_instance = -1);
	int get_user_count() const;
	NodePath get_user_path(int p_user) const;
	int32_t get_user_sub_instance(int p_user) const;
	Rect2 get_user_lightmap_uv_scale(int p_user) const;
	int get_user_lightmap_slice_index(int p_user) const;
	void clear_users();

#ifndef DISABLE_DEPRECATED
	void set_light_texture(const Ref<TextureLayered>& p_light_texture);
	Ref<TextureLayered> get_light_texture() const;
#endif

	void set_uses_spherical_harmonics(bool p_enable);
	bool is_using_spherical_harmonics() const;

	void _set_uses_packed_directional(bool p_enable);
	bool _is_using_packed_directional() const;

	void update_shadowmask_mode(ShadowmaskMode p_mode);
	ShadowmaskMode get_shadowmask_mode() const;

	bool is_interior() const;
	float get_baked_exposure() const;

	void set_capture_data(const AABB& p_bounds, bool p_interior, const PackedVector3Array& p_points,
		const PackedColorArray& p_point_sh, const PackedInt32Array& p_tetrahedra,
		const PackedInt32Array& p_bsp_tree, float p_baked_exposure, uint32_t p_lightprobe_hash);
	PackedVector3Array get_capture_points() const;
	PackedColorArray get_capture_sh() const;
	PackedInt32Array get_capture_tetrahedra() const;
	PackedInt32Array get_capture_bsp_tree() const;
	uint32_t get_lightprobe_hash() const;

	AABB get_capture_bounds() const;

	void clear();

	void clear_shadowmask_textures();
	bool has_shadowmask_textures();

	virtual RID get_rid() const override;
	LightmapGIData();
	~LightmapGIData();
};

void LightmapGIData::add_user(
	const NodePath& p_path, const Rect2& p_uv_scale, int p_slice_index, int32_t p_sub_instance)
{
	users.push_back({{p_path, p_sub_instance}, {p_uv_scale, p_slice_index}});
}

int LightmapGIData::get_user_count() const { return users.size(); }

NodePath LightmapGIData::get_user_path(int p_user) const
{
	ERR_FAIL_INDEX_V(p_user, users.size(), NodePath());
	return users[p_user].first.first;
}

int32_t LightmapGIData::get_user_sub_instance(int p_user) const
{
	ERR_FAIL_INDEX_V(p_user, users.size(), -1);
	return users[p_user].first.second;
}

Rect2 LightmapGIData::get_user_lightmap_uv_scale(int p_user) const
{
	ERR_FAIL_INDEX_V(p_user, users.size(), Rect2());
	return users[p_user].second.first;
}

int LightmapGIData::get_user_lightmap_slice_index(int p_user) const
{
	ERR_FAIL_INDEX_V(p_user, users.size(), -1);
	return users[p_user].second.second;
}

void LightmapGIData::clear_users() { users.clear(); }

RID LightmapGIData::get_rid() const { return lightmap; }

void LightmapGIData::clear() { users.clear(); }

void LightmapGIData::_reset_lightmap_textures()
{
	Renderer::lightmap_set_textures(lightmap,
		combined_light_texture.is_valid() ? combined_light_texture->get_rid() : RID(),
		uses_spherical_harmonics);
}

void LightmapGIData::_reset_shadowmask_textures()
{
	Renderer::lightmap_set_shadowmask_textures(lightmap,
		combined_shadowmask_texture.is_valid() ? combined_shadowmask_texture->get_rid() : RID());
}

void LightmapGIData::set_uses_spherical_harmonics(bool p_enable)
{
	uses_spherical_harmonics = p_enable;
	_reset_lightmap_textures();
}

bool LightmapGIData::is_using_spherical_harmonics() const { return uses_spherical_harmonics; }

void LightmapGIData::_set_uses_packed_directional(bool p_enable)
{
	_uses_packed_directional = p_enable;
}

bool LightmapGIData::_is_using_packed_directional() const { return _uses_packed_directional; }

void LightmapGIData::update_shadowmask_mode(ShadowmaskMode p_mode)
{
	Renderer::lightmap_set_shadowmask_mode(lightmap, (RSE::ShadowmaskMode)p_mode);
}

LightmapGIData::ShadowmaskMode LightmapGIData::get_shadowmask_mode() const
{
	return (ShadowmaskMode)Renderer::lightmap_get_shadowmask_mode(lightmap);
}

void LightmapGIData::set_capture_data(const AABB& p_bounds, bool p_interior,
	const PackedVector3Array& p_points, const PackedColorArray& p_point_sh,
	const PackedInt32Array& p_tetrahedra, const PackedInt32Array& p_bsp_tree,
	float p_baked_exposure, uint32_t p_lightprobe_hash)
{
	if (p_points.size()) {
		int pc = p_points.size();
		ERR_FAIL_COND(pc * 9 != p_point_sh.size());
		ERR_FAIL_COND((p_tetrahedra.size() % 4) != 0);
		ERR_FAIL_COND((p_bsp_tree.size() % 6) != 0);
		Renderer::lightmap_set_probe_capture_data(
			lightmap, p_points, p_point_sh, p_tetrahedra, p_bsp_tree);
		Renderer::lightmap_set_probe_bounds(lightmap, p_bounds);
		Renderer::lightmap_set_probe_interior(lightmap, p_interior);
	}
	else {
		Renderer::lightmap_set_probe_capture_data(lightmap, PackedVector3Array(),
			PackedColorArray(), PackedInt32Array(), PackedInt32Array());
		Renderer::lightmap_set_probe_bounds(lightmap, AABB());
		Renderer::lightmap_set_probe_interior(lightmap, false);
	}
	Renderer::lightmap_set_baked_exposure_normalization(lightmap, p_baked_exposure);
	baked_exposure = p_baked_exposure;
	lightprobe_hash = p_lightprobe_hash;
	interior = p_interior;
	bounds = p_bounds;
}

PackedVector3Array LightmapGIData::get_capture_points() const
{
	return Renderer::lightmap_get_probe_capture_points(lightmap);
}

PackedColorArray LightmapGIData::get_capture_sh() const
{
	return Renderer::lightmap_get_probe_capture_sh(lightmap);
}

PackedInt32Array LightmapGIData::get_capture_tetrahedra() const
{
	return Renderer::lightmap_get_probe_capture_tetrahedra(lightmap);
}

PackedInt32Array LightmapGIData::get_capture_bsp_tree() const
{
	return Renderer::lightmap_get_probe_capture_bsp_tree(lightmap);
}

uint32_t LightmapGIData::get_lightprobe_hash() const { return lightprobe_hash; }

AABB LightmapGIData::get_capture_bounds() const { return bounds; }

bool LightmapGIData::is_interior() const { return interior; }

float LightmapGIData::get_baked_exposure() const { return baked_exposure; }

LightmapGIData::LightmapGIData() { lightmap = Renderer::lightmap_create(); }

LightmapGIData::~LightmapGIData()
{
	ERR_FAIL_NULL(Renderer::data);
	Renderer::free_rid(lightmap);
}

bool LightmapGIData::has_shadowmask_textures() { return false; }

// ---------------------------------------------------------------------------
// LightmapGI
// ---------------------------------------------------------------------------

class LightmapGI : public Node3D
{
public:
	RenderInstance3D render_instance;

	enum BakeQuality
	{
		BAKE_QUALITY_LOW,
		BAKE_QUALITY_MEDIUM,
		BAKE_QUALITY_HIGH,
		BAKE_QUALITY_ULTRA,
	};

	enum GenerateProbes
	{
		GENERATE_PROBES_DISABLED,
		GENERATE_PROBES_SUBDIV_4,
		GENERATE_PROBES_SUBDIV_8,
		GENERATE_PROBES_SUBDIV_16,
		GENERATE_PROBES_SUBDIV_32,
	};

	enum BakeError
	{
		BAKE_ERROR_OK,
		BAKE_ERROR_NO_SCENE_ROOT,
		BAKE_ERROR_FOREIGN_DATA,
		BAKE_ERROR_NO_LIGHTMAPPER,
		BAKE_ERROR_NO_SAVE_PATH,
		BAKE_ERROR_NO_MESHES,
		BAKE_ERROR_MESHES_INVALID,
		BAKE_ERROR_CANT_CREATE_IMAGE,
		BAKE_ERROR_USER_ABORTED,
		BAKE_ERROR_TEXTURE_SIZE_TOO_SMALL,
		BAKE_ERROR_LIGHTMAP_TOO_SMALL,
		BAKE_ERROR_ATLAS_TOO_SMALL,
	};

	enum EnvironmentMode
	{
		ENVIRONMENT_MODE_DISABLED,
		ENVIRONMENT_MODE_SCENE,
		ENVIRONMENT_MODE_CUSTOM_SKY,
		ENVIRONMENT_MODE_CUSTOM_COLOR,
	};

private:
	BakeQuality bake_quality = BAKE_QUALITY_MEDIUM;
	bool use_denoiser = true;
	float denoiser_strength = 0.1f;
	int denoiser_range = 10;
	int bounces = 3;
	float bounce_indirect_energy = 1.0;
	float bias = 0.0005;
	float texel_scale = 1.0;
	int max_texture_size = 16384;
	bool supersampling_enabled = false;
	float supersampling_factor = 2.0;
	bool interior = false;
	EnvironmentMode environment_mode = ENVIRONMENT_MODE_SCENE;
	Ref<Sky> environment_custom_sky;
	Color environment_custom_color = Color(1, 1, 1);
	float environment_custom_energy = 1.0;
	bool directional = false;
	bool use_texture_for_bounces = true;
	LightmapGIData::ShadowmaskMode shadowmask_mode = LightmapGIData::SHADOWMASK_MODE_NONE;
	GenerateProbes gen_probes = GENERATE_PROBES_SUBDIV_8;
	Ref<CameraAttributes> camera_attributes;

	Ref<LightmapGIData> light_data;
	Node* last_owner = nullptr;


	void _assign_lightmaps();
	void _clear_lightmaps();

	using BSPSimplex = Pair<Vector4i, Vector4i>;

	static constexpr int32_t BSP_EMPTY_LEAF = INT32_MIN;
	using BSPNode = Pair<Plane, Vector2i>;

	int _bsp_get_simplex_side(const LocalVector<Vector3>& p_points,
		const LocalVector<BSPSimplex>& p_simplices, const Plane& p_plane, uint32_t p_simplex) const;
	int32_t _compute_bsp_tree(const LocalVector<Vector3>& p_points,
		const LocalVector<Plane>& p_planes, LocalVector<int32_t>& planes_tested,
		const LocalVector<BSPSimplex>& p_simplices, const LocalVector<int32_t>& p_simplex_indices,
		LocalVector<BSPNode>& bsp_nodes);

	struct GenProbesOctree
	{
		Vector3i offset;
		uint32_t size = 0;
		GenProbesOctree* children[8] = {
			nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr};

		~GenProbesOctree()
		{
			for (int i = 0; i < 8; i++) {
				memdelete(children[i]);
			}
		}
	};

	void _plot_triangle_into_octree(
		GenProbesOctree* p_cell, float p_cell_size, const Vector3* p_triangle);
	void _gen_new_positions_from_octree(const GenProbesOctree* p_cell, float p_cell_size,
		const Vector<Vector3>& probe_positions, LocalVector<Vector3>& new_probe_positions,
		HashMap<Vector3i, bool>& positions_used, const AABB& p_bounds);

protected:
	void _notification(int p_what);
	VOLTAIRE_NOTIFICATION(LightmapGI, Node3D)
	virtual void fti_update_servers_xform() override;

public:
	virtual bool has_render_instance() const override { return true; }
	RID get_instance() const { return render_instance.get_instance(); }
	void set_base(const RID& p_base) { render_instance.set_base(p_base); }
	RID get_base() const { return render_instance.get_base(); }

	Ref<LightmapGIData> get_light_data() const;

	void set_bake_quality(BakeQuality p_quality);
	BakeQuality get_bake_quality() const;

	void set_use_denoiser(bool p_enable);
	bool is_using_denoiser() const;

	void set_denoiser_strength(float p_denoiser_strength);
	float get_denoiser_strength() const;

	void set_denoiser_range(int p_denoiser_range);
	int get_denoiser_range() const;

	void set_directional(bool p_enable);
	bool is_directional() const;

	LightmapGIData::ShadowmaskMode get_shadowmask_mode() const;

	void set_use_texture_for_bounces(bool p_enable);
	bool is_using_texture_for_bounces() const;

	void set_interior(bool p_interior);
	bool is_interior() const;

	void set_environment_mode(EnvironmentMode p_mode);
	EnvironmentMode get_environment_mode() const;

	void set_environment_custom_sky(const Ref<Sky>& p_sky);
	Ref<Sky> get_environment_custom_sky() const;

	void set_environment_custom_color(const Color& p_color);
	Color get_environment_custom_color() const;

	void set_environment_custom_energy(float p_energy);
	float get_environment_custom_energy() const;

	void set_bounces(int p_bounces);
	int get_bounces() const;

	void set_bounce_indirect_energy(float p_indirect_energy);
	float get_bounce_indirect_energy() const;

	void set_bias(float p_bias);
	float get_bias() const;

	void set_texel_scale(float p_multiplier);
	float get_texel_scale() const;

	void set_max_texture_size(int p_size);
	int get_max_texture_size() const;

	void set_supersampling_enabled(bool p_enable);
	bool is_supersampling_enabled() const;

	void set_supersampling_factor(float p_factor);
	float get_supersampling_factor() const;

	void set_generate_probes(GenerateProbes p_generate_probes);
	GenerateProbes get_generate_probes() const;

	void set_camera_attributes(const Ref<CameraAttributes>& p_camera_attributes);
	Ref<CameraAttributes> get_camera_attributes() const;

	AABB get_aabb() const;

	BakeError bake(Node* p_from_node, String p_image_data_path = "",
		Lightmapper::BakeStepFunc p_bake_step = nullptr, void* p_bake_userdata = nullptr);

	virtual PackedStringArray get_configuration_warnings() const override;

	LightmapGI();
};

#include "core/version_generated.gen.h" // IWYU pragma: keep. For lightmapper_rd.
#include "servers/display/display_server.hh"
#include "servers/display/display_server.hh"

#include "servers/display/display_server.hh"
#include "servers/display/display_server.hh"

#ifdef MODULE_LIGHTMAPPER_RD_ENABLED
#include "servers/display/display_server.hh"
#endif

#if defined(ANDROID_ENABLED) || defined(APPLE_EMBEDDED_ENABLED)
#endif

int LightmapGI::_bsp_get_simplex_side(const LocalVector<Vector3>& p_points,
	const LocalVector<BSPSimplex>& p_simplices, const Plane& p_plane, uint32_t p_simplex) const
{
	int over = 0;
	int under = 0;
	const BSPSimplex& s = p_simplices[p_simplex];
	for (int i = 0; i < 4; i++) {
		const Vector3 v = p_points[s.first[i]];
		// The tolerance used here comes from experiments on scenes up to
		// 1000x1000x100 meters. If it's any smaller, some simplices will
		// appear to self-intersect due to a lack of precision in Plane.
		if (p_plane.has_point(v, 1.0 / (1 << 13))) {
			// Coplanar.
		}
		else if (p_plane.is_point_over(v)) {
			over++;
		}
		else {
			under++;
		}
	}

	ERR_FAIL_COND_V(under == 0 && over == 0,
		-2); // should never happen, we discarded flat simplices before, but in any case drop it
			 // from the bsp tree and throw an error
	if (under == 0) {
		return 1; // all over
	}
	else if (over == 0) {
		return -1; // all under
	}
	else {
		return 0; // crossing
	}
}

int32_t LightmapGI::_compute_bsp_tree(const LocalVector<Vector3>& p_points,
	const LocalVector<Plane>& p_planes, LocalVector<int32_t>& planes_tested,
	const LocalVector<BSPSimplex>& p_simplices, const LocalVector<int32_t>& p_simplex_indices,
	LocalVector<BSPNode>& bsp_nodes)
{
	ERR_FAIL_COND_V(p_simplex_indices.size() < 2, -1);

	int32_t node_index = (int32_t)bsp_nodes.size();
	bsp_nodes.push_back(BSPNode(Plane(), Vector2i(BSP_EMPTY_LEAF, BSP_EMPTY_LEAF)));

	// test with all the simplex planes
	Plane best_plane;
	float best_plane_score = -1.0;

	for (const int idx : p_simplex_indices) {
		const BSPSimplex& s = p_simplices[idx];
		for (int j = 0; j < 4; j++) {
			uint32_t plane_index = s.second[j];
			if (planes_tested[plane_index] == node_index) {
				continue; // tested this plane already
			}

			planes_tested[plane_index] = node_index;

			static const int face_order[4][3] = {{0, 1, 2}, {0, 2, 3}, {0, 1, 3}, {1, 2, 3}};

			// despite getting rid of plane duplicates, we should still use here the actual plane to
			// avoid numerical error from thinking this same simplex is intersecting rather than on
			// a side
			Vector3 v0 = p_points[s.first[face_order[j][0]]];
			Vector3 v1 = p_points[s.first[face_order[j][1]]];
			Vector3 v2 = p_points[s.first[face_order[j][2]]];

			Plane plane(v0, v1, v2);

			// test with all the simplices
			int over_count = 0;
			int under_count = 0;

			for (const int& index : p_simplex_indices) {
				int side = _bsp_get_simplex_side(p_points, p_simplices, plane, index);
				if (side == -2) {
					continue; // this simplex is invalid, skip for now
				}
				else if (side < 0) {
					under_count++;
				}
				else if (side > 0) {
					over_count++;
				}
			}

			if (under_count == 0 && over_count == 0) {
				continue; // most likely precision issue with a flat simplex, do not try this plane
			}

			if (under_count > over_count) { // make sure under is always less than over, so we can
											// compute the same ratio
				SWAP(under_count, over_count);
			}

			float score = 0; // by default, score is 0 (worst)
			if (over_count > 0) {
				// Simplices that are intersected by the plane are moved into both the over
				// and under subtrees which makes the entire tree deeper, so the best plane
				// will have the least intersections while separating the simplices evenly.
				float balance = float(under_count) / over_count;
				float separation = float(over_count + under_count) / p_simplex_indices.size();
				score = balance * separation * separation;
			}

			if (score > best_plane_score) {
				best_plane = plane;
				best_plane_score = score;
			}
		}
	}

	// We often end up with two (or on rare occasions, three) simplices that are
	// either disjoint or share one vertex and don't have a separating plane
	// among their faces. The fallback is to loop through new planes created
	// with one vertex of the first simplex and two vertices of the second until
	// we find a winner.
	if (best_plane_score == 0) {
		const BSPSimplex& simplex0 = p_simplices[p_simplex_indices[0]];
		const BSPSimplex& simplex1 = p_simplices[p_simplex_indices[1]];

		for (uint32_t i = 0; i < 4 && !best_plane_score; i++) {
			Vector3 v0 = p_points[simplex0.first[i]];
			for (uint32_t j = 0; j < 3 && !best_plane_score; j++) {
				if (simplex0.first[i] == simplex1.first[j]) {
					break;
				}
				Vector3 v1 = p_points[simplex1.first[j]];
				for (uint32_t k = j + 1; k < 4; k++) {
					if (simplex0.first[i] == simplex1.first[k]) {
						break;
					}
					Vector3 v2 = p_points[simplex1.first[k]];

					Plane plane = Plane(v0, v1, v2);
					if (plane ==
						Plane()) { // When v0, v1, and v2 are collinear, they can't form a plane.
						continue;
					}
					int32_t side0 =
						_bsp_get_simplex_side(p_points, p_simplices, plane, p_simplex_indices[0]);
					int32_t side1 =
						_bsp_get_simplex_side(p_points, p_simplices, plane, p_simplex_indices[1]);
					if ((side0 == 1 && side1 == -1) || (side0 == -1 && side1 == 1)) {
						best_plane = plane;
						best_plane_score = 1.0;
						break;
					}
				}
			}
		}
	}

	LocalVector<int32_t> indices_over;
	LocalVector<int32_t> indices_under;

	// split again, but add to list
	for (const uint32_t index : p_simplex_indices) {
		int side = _bsp_get_simplex_side(p_points, p_simplices, best_plane, index);

		if (side == -2) {
			continue; // simplex sits on the plane, does not make sense to use it
		}
		if (side <= 0) {
			indices_under.push_back(index);
		}

		if (side >= 0) {
			indices_over.push_back(index);
		}
	}

#ifdef DEBUG_BSP
	print_line("node " + itos(node_index) + " found plane: " + best_plane +
			   " score:" + rtos(best_plane_score) + " - over " + itos(indices_over.size()) +
			   " under " + itos(indices_under.size()) + " intersecting " + itos(intersecting));
#endif

	if (best_plane_score < 0.0 || indices_over.size() == p_simplex_indices.size() ||
		indices_under.size() == p_simplex_indices.size()) {
		// Failed to separate the tetrahedrons using planes
		// this means Delaunay broke at some point.
		// Luckily, because we are using tetrahedrons, we can resort to
		// less precise but still working ways to generate the separating plane
		// this will most likely look bad when interpolating, but at least it will not crash.
		// and the artifact will most likely also be very small, so too difficult to notice.

		// find the longest axis

		WARN_PRINT("Inconsistency found in triangulation while building BSP, probe interpolation "
				   "quality may degrade a bit.");

		LocalVector<Vector3> centers;
		AABB bounds_all;
		for (uint32_t i = 0; i < p_simplex_indices.size(); i++) {
			AABB bounds;
			for (uint32_t j = 0; j < 4; j++) {
				Vector3 p = p_points[p_simplices[p_simplex_indices[i]].first[j]];
				if (j == 0) {
					bounds.position = p;
				}
				else {
					bounds.expand_to(p);
				}
			}
			if (i == 0) {
				centers.push_back(bounds.get_center());
			}
			else {
				bounds_all.merge_with(bounds);
			}
		}
		Vector3::Axis longest_axis = Vector3::Axis(bounds_all.get_longest_axis_index());

		// find the simplex that will go under
		uint32_t min_d_idx = 0xFFFFFFFF;
		float min_d_dist = 1e20;

		for (uint32_t i = 0; i < centers.size(); i++) {
			if (centers[i][longest_axis] < min_d_dist) {
				min_d_idx = i;
				min_d_dist = centers[i][longest_axis];
			}
		}
		// rebuild best_plane and over/under arrays
		best_plane = Plane();
		best_plane.normal[longest_axis] = 1.0;
		best_plane.d = min_d_dist;

		indices_under.clear();
		indices_under.push_back(min_d_idx);

		indices_over.clear();

		for (uint32_t i = 0; i < p_simplex_indices.size(); i++) {
			if (i == min_d_idx) {
				continue;
			}
			indices_over.push_back(p_simplex_indices[i]);
		}
	}

	BSPNode node(best_plane, Vector2i(BSP_EMPTY_LEAF, BSP_EMPTY_LEAF));

	if (indices_under.is_empty()) {
		node.second.y = BSP_EMPTY_LEAF;
	}
	else if (indices_under.size() == 1) {
		node.second.y = -(indices_under[0] + 1);
	}
	else {
		node.second.y = _compute_bsp_tree(
			p_points, p_planes, planes_tested, p_simplices, indices_under, bsp_nodes);
	}

	if (indices_over.is_empty()) {
		node.second.x = BSP_EMPTY_LEAF;
	}
	else if (indices_over.size() == 1) {
		node.second.x = -(indices_over[0] + 1);
	}
	else {
		node.second.x = _compute_bsp_tree(
			p_points, p_planes, planes_tested, p_simplices, indices_over, bsp_nodes);
	}

	bsp_nodes[node_index] = node;

	return node_index;
}

void LightmapGI::_plot_triangle_into_octree(
	GenProbesOctree* p_cell, float p_cell_size, const Vector3* p_triangle)
{
	for (int i = 0; i < 8; i++) {
		Vector3i pos = p_cell->offset;
		uint32_t half_size = p_cell->size / 2;
		if (i & 1) {
			pos.x += half_size;
		}
		if (i & 2) {
			pos.y += half_size;
		}
		if (i & 4) {
			pos.z += half_size;
		}

		AABB subcell;
		subcell.position = Vector3(pos) * p_cell_size;
		subcell.size = Vector3(half_size, half_size, half_size) * p_cell_size;

		if (!Geometry3D::triangle_box_overlap(
				subcell.get_center(), subcell.size * 0.5, p_triangle)) {
			continue;
		}

		if (p_cell->children[i] == nullptr) {
			GenProbesOctree* child = memnew(GenProbesOctree);
			child->offset = pos;
			child->size = half_size;
			p_cell->children[i] = child;
		}

		if (half_size > 1) {
			// still levels missing
			_plot_triangle_into_octree(p_cell->children[i], p_cell_size, p_triangle);
		}
	}
}

void LightmapGI::_gen_new_positions_from_octree(const GenProbesOctree* p_cell, float p_cell_size,
	const Vector<Vector3>& probe_positions, LocalVector<Vector3>& new_probe_positions,
	HashMap<Vector3i, bool>& positions_used, const AABB& p_bounds)
{
	for (int i = 0; i < 8; i++) {
		Vector3i pos = p_cell->offset;
		if (i & 1) {
			pos.x += p_cell->size;
		}
		if (i & 2) {
			pos.y += p_cell->size;
		}
		if (i & 4) {
			pos.z += p_cell->size;
		}

		if (p_cell->size == 1 && !positions_used.has(pos)) {
			// new position to insert!
			Vector3 real_pos = p_bounds.position + Vector3(pos) * p_cell_size;
			// see if a user submitted probe is too close
			int ppcount = probe_positions.size();
			const Vector3* pp = probe_positions.ptr();
			bool exists = false;
			for (int j = 0; j < ppcount; j++) {
				if (pp[j].distance_to(real_pos) < (p_cell_size * 0.5f)) {
					exists = true;
					break;
				}
			}

			if (!exists) {
				new_probe_positions.push_back(real_pos);
			}

			positions_used[pos] = true;
		}

		if (p_cell->children[i] != nullptr) {
			_gen_new_positions_from_octree(p_cell->children[i], p_cell_size, probe_positions,
				new_probe_positions, positions_used, p_bounds);
		}
	}
}

void LightmapGI::fti_update_servers_xform()
{
	render_instance.fti_update_servers_xform(this);
}

void LightmapGI::_notification(int p_what)
{
	render_instance.notification(this, p_what);

	switch (p_what) {
	case NOTIFICATION_POST_ENTER_TREE: {
		if (light_data.is_valid()) {
			ERR_FAIL_COND_MSG(light_data->is_using_spherical_harmonics() &&
								  !light_data->_is_using_packed_directional(),
				vformat("%s (%s): The directional lightmap textures are stored in a format that "
						"isn't supported anymore. Please bake lightmaps again to make lightmaps "
						"display from this node again.",
					get_light_data()->get_path(), get_name()));

			if (last_owner && last_owner != get_owner()) {
				light_data->clear_users();
			}

			_assign_lightmaps();
		}
	} break;

	case NOTIFICATION_EXIT_TREE: {
		last_owner = get_owner();

		if (light_data.is_valid()) {
			_clear_lightmaps();
		}
	} break;
	}
}

Ref<LightmapGIData> LightmapGI::get_light_data() const { return light_data; }

void LightmapGI::set_bake_quality(BakeQuality p_quality) { bake_quality = p_quality; }

LightmapGI::BakeQuality LightmapGI::get_bake_quality() const { return bake_quality; }

AABB LightmapGI::get_aabb() const { return AABB(); }

bool LightmapGI::is_using_denoiser() const { return use_denoiser; }

void LightmapGI::set_denoiser_strength(float p_denoiser_strength)
{
	denoiser_strength = p_denoiser_strength;
}

float LightmapGI::get_denoiser_strength() const { return denoiser_strength; }

void LightmapGI::set_denoiser_range(int p_denoiser_range) { denoiser_range = p_denoiser_range; }

int LightmapGI::get_denoiser_range() const { return denoiser_range; }

void LightmapGI::set_directional(bool p_enable) { directional = p_enable; }

bool LightmapGI::is_directional() const { return directional; }

LightmapGIData::ShadowmaskMode LightmapGI::get_shadowmask_mode() const { return shadowmask_mode; }

void LightmapGI::set_use_texture_for_bounces(bool p_enable) { use_texture_for_bounces = p_enable; }

bool LightmapGI::is_using_texture_for_bounces() const { return use_texture_for_bounces; }

void LightmapGI::set_interior(bool p_enable) { interior = p_enable; }

bool LightmapGI::is_interior() const { return interior; }

LightmapGI::EnvironmentMode LightmapGI::get_environment_mode() const { return environment_mode; }

void LightmapGI::set_environment_custom_sky(const Ref<Sky>& p_sky)
{
	environment_custom_sky = p_sky;
}

Ref<Sky> LightmapGI::get_environment_custom_sky() const { return environment_custom_sky; }

void LightmapGI::set_environment_custom_color(const Color& p_color)
{
	environment_custom_color = p_color;
}

Color LightmapGI::get_environment_custom_color() const { return environment_custom_color; }

void LightmapGI::set_environment_custom_energy(float p_energy)
{
	environment_custom_energy = p_energy;
}

float LightmapGI::get_environment_custom_energy() const { return environment_custom_energy; }

void LightmapGI::set_bounces(int p_bounces)
{
	ERR_FAIL_COND(p_bounces < 0 || p_bounces > 16);
	bounces = p_bounces;
}

int LightmapGI::get_bounces() const { return bounces; }

void LightmapGI::set_bounce_indirect_energy(float p_indirect_energy)
{
	ERR_FAIL_COND(p_indirect_energy < 0.0);
	bounce_indirect_energy = p_indirect_energy;
}

float LightmapGI::get_bounce_indirect_energy() const { return bounce_indirect_energy; }

void LightmapGI::set_bias(float p_bias)
{
	ERR_FAIL_COND(p_bias < 0.00001);
	bias = p_bias;
}

float LightmapGI::get_bias() const { return bias; }

void LightmapGI::set_texel_scale(float p_multiplier)
{
	ERR_FAIL_COND(p_multiplier < (0.01 - CMP_EPSILON));
	texel_scale = p_multiplier;
}

float LightmapGI::get_texel_scale() const { return texel_scale; }

void LightmapGI::set_max_texture_size(int p_size)
{
	ERR_FAIL_COND_MSG(p_size < 2048, vformat("The LightmapGI maximum texture size supplied (%d) is "
											 "too small. The minimum allowed value is 2048.",
										 p_size));
	ERR_FAIL_COND_MSG(p_size > 16384, vformat("The LightmapGI maximum texture size supplied (%d) "
											  "is too large. The maximum allowed value is 16384.",
										  p_size));
	max_texture_size = p_size;
}

int LightmapGI::get_max_texture_size() const { return max_texture_size; }

bool LightmapGI::is_supersampling_enabled() const { return supersampling_enabled; }

void LightmapGI::set_supersampling_factor(float p_factor)
{
	ERR_FAIL_COND(p_factor < 1);

	supersampling_factor = p_factor;
}

float LightmapGI::get_supersampling_factor() const { return supersampling_factor; }

void LightmapGI::set_generate_probes(GenerateProbes p_generate_probes)
{
	gen_probes = p_generate_probes;
}

LightmapGI::GenerateProbes LightmapGI::get_generate_probes() const { return gen_probes; }

void LightmapGI::set_camera_attributes(const Ref<CameraAttributes>& p_camera_attributes)
{
	camera_attributes = p_camera_attributes;
}

Ref<CameraAttributes> LightmapGI::get_camera_attributes() const { return camera_attributes; }

PackedStringArray LightmapGI::get_configuration_warnings() const
{
	PackedStringArray warnings = Node3D::get_configuration_warnings();

#ifdef MODULE_LIGHTMAPPER_RD_ENABLED
	if (!DisplayServer::can_create_rendering_device()) {
		warnings.push_back(vformat(
			RTR("Lightmaps can only be baked from a GPU that supports the RenderingDevice "
				"backends.\nYour GPU (%s) does not support RenderingDevice, as it does not support "
				"Vulkan, Direct3D 12, or Metal.\nLightmap baking will not be available on this "
				"device, although rendering existing baked lightmaps will work."),
			Renderer::get_video_adapter_name()));
		return warnings;
	}

	if (shadowmask_mode != LightmapGIData::SHADOWMASK_MODE_NONE && light_data.is_valid() &&
		!light_data->has_shadowmask_textures()) {
		warnings.push_back(RTR("The lightmap has no baked shadowmask textures. Please rebake with "
							   "the Shadowmask Mode set to anything other than None."));
	}

#elif defined(ANDROID_ENABLED) || defined(APPLE_EMBEDDED_ENABLED)
	warnings.push_back(vformat(
		RTR("Lightmaps cannot be baked on %s. Rendering existing baked lightmaps will still work."),
		OS::get_name()));
#else
	warnings.push_back(RTR("Lightmaps cannot be baked, as the `lightmapper_rd` module was disabled "
						   "at compile-time. Rendering existing baked lightmaps will still work."));
#endif

	return warnings;
}

LightmapGI::LightmapGI() {}

void LightmapGI::_clear_lightmaps() {}

void LightmapGI::_assign_lightmaps() {}

#include "servers/display/display_server.hh"

#include "core/version_generated.gen.h"

// ---------------------------------------------------------------------------
// LightmapRaycaster
// ---------------------------------------------------------------------------

#if !defined(MODULE_RAYCAST_ENABLED) || !defined(TOOLS_ENABLED)

Ref<LightmapRaycaster> LightmapRaycaster::create() { return Ref<LightmapRaycaster>(); }

bool LightmapRaycaster::intersect(Ray& p_ray) { return false; }

void LightmapRaycaster::intersect(Vector<Ray>& r_rays) {}

void LightmapRaycaster::add_mesh(const Vector<Vector3>& p_vertices,
	const Vector<Vector3>& p_normals, const Vector<Vector2>& p_uv2s, unsigned int p_id)
{
}

void LightmapRaycaster::set_mesh_alpha_texture(Ref<Image> p_alpha_texture, unsigned int p_id) {}

void LightmapRaycaster::commit() {}

void LightmapRaycaster::set_mesh_filter(const HashSet<int>& p_mesh_ids) {}

void LightmapRaycaster::clear_mesh_filter() {}

LightmapRaycaster::LightmapRaycaster() {}

LightmapRaycaster::~LightmapRaycaster() {}

#endif // !defined(MODULE_RAYCAST_ENABLED) || !defined(TOOLS_ENABLED)

// ---------------------------------------------------------------------------
// Lightmapper
// ---------------------------------------------------------------------------

#ifndef MODULE_LIGHTMAPPER_RD_ENABLED

Ref<Lightmapper> Lightmapper::create() { return Ref<Lightmapper>(); }

Lightmapper::Lightmapper() {}

Lightmapper::~Lightmapper() {}

void Lightmapper::add_mesh(const MeshData& p_mesh) {}

void Lightmapper::add_directional_light(const String& p_name, bool p_static,
	const Vector3& p_direction, const Color& p_color, float p_energy, float p_indirect_energy,
	float p_angular_distance, float p_shadow_blur)
{
}

void Lightmapper::add_omni_light(const String& p_name, bool p_static, const Vector3& p_position,
	const Color& p_color, float p_energy, float p_indirect_energy, float p_range,
	float p_attenuation, float p_size, float p_shadow_blur)
{
}

void Lightmapper::add_spot_light(const String& p_name, bool p_static, const Vector3& p_position,
	const Vector3& p_direction, const Color& p_color, float p_energy, float p_indirect_energy,
	float p_range, float p_attenuation, float p_spot_angle, float p_spot_attenuation, float p_size,
	float p_shadow_blur)
{
}

void Lightmapper::add_area_light(const String& p_name, bool p_static, const Vector3& p_position,
	const Vector3& p_direction, const Color& p_color, float p_energy, float p_indirect_energy,
	float p_range, float p_attenuation, const Vector3& p_area_width, const Vector3& p_area_height,
	float p_size, float p_shadow_blur, const Rect2& p_texture_rect, float p_max_mipmap)
{
}

void Lightmapper::add_area_light_atlas(
	const Vector2i& p_size, int p_mipmap_count, const PackedByteArray& p_atlas_data)
{
}

void Lightmapper::add_probe(const Vector3& p_position) {}

Lightmapper::BakeError Lightmapper::bake(BakeQuality p_quality, bool p_use_denoiser,
	float p_denoiser_strength, int p_denoiser_range, int p_bounces, float p_bounce_indirect_energy,
	float p_bias, int p_max_texture_size, bool p_bake_sh, bool p_bake_shadowmask,
	bool p_texture_for_bounces, GenerateProbes p_generate_probes,
	const Ref<Image>& p_environment_panorama, const Basis& p_environment_transform,
	BakeStepFunc p_step_function, void* p_step_userdata, float p_exposure_normalization,
	float p_supersampling_factor)
{
	return BAKE_ERROR_LIGHTMAP_CANT_PRE_BAKE_MESHES;
}

int Lightmapper::get_bake_texture_count() const { return 0; }

Ref<Image> Lightmapper::get_bake_texture(int p_index) const { return Ref<Image>(); }

int Lightmapper::get_shadowmask_texture_count() const { return 0; }

Ref<Image> Lightmapper::get_shadowmask_texture(int p_index) const { return Ref<Image>(); }

int Lightmapper::get_bake_mesh_count() const { return 0; }

Rect2 Lightmapper::get_bake_mesh_uv_scale(int p_index) const { return Rect2(); }

int Lightmapper::get_bake_mesh_texture_slice(int p_index) const { return 0; }

int Lightmapper::get_bake_probe_count() const { return 0; }

Vector3 Lightmapper::get_bake_probe_point(int p_probe) const { return Vector3(); }

Vector<Color> Lightmapper::get_bake_probe_sh(int p_probe) const { return Vector<Color>(); }

#endif // MODULE_LIGHTMAPPER_RD_ENABLED

#include "servers/display/display_server.hh"

// ---------------------------------------------------------------------------
// ReflectionProbe
// ---------------------------------------------------------------------------

class ReflectionProbe : public Node3D
{
public:
	RenderInstance3D render_instance;

	enum UpdateMode
	{
		UPDATE_ONCE,
		UPDATE_ALWAYS,
	};

	enum AmbientMode
	{
		AMBIENT_DISABLED,
		AMBIENT_ENVIRONMENT,
		AMBIENT_COLOR
	};

private:
	RID probe;
	float intensity = 1.0;
	float blend_distance = 1.0;
	float max_distance = 0.0;
	Vector3 size = Vector3(20, 20, 20);
	Vector3 origin_offset = Vector3(0, 0, 0);
	bool box_projection = false;
	bool enable_shadows = false;
	bool interior = false;
	AmbientMode ambient_mode = AMBIENT_ENVIRONMENT;
	Color ambient_color = Color(0, 0, 0);
	float ambient_color_energy = 1.0;
	float mesh_lod_threshold = 1.0;

	uint32_t cull_mask = (1 << 20) - 1;
	uint32_t reflection_mask = (1 << 20) - 1;
	UpdateMode update_mode = UPDATE_ONCE;

protected:
	void _notification(int p_what);
	VOLTAIRE_NOTIFICATION(ReflectionProbe, Node3D)
	virtual void fti_update_servers_xform() override;

public:
	virtual bool has_render_instance() const override { return true; }
	RID get_instance() const { return render_instance.get_instance(); }
	void set_base(const RID& p_base) { render_instance.set_base(p_base); }
	RID get_base() const { return render_instance.get_base(); }

	void set_intensity(float p_intensity);
	float get_intensity() const;

	float get_blend_distance() const;

	void set_ambient_mode(AmbientMode p_mode);
	AmbientMode get_ambient_mode() const;

	void set_ambient_color(Color p_ambient);
	Color get_ambient_color() const;

	void set_ambient_color_energy(float p_energy);
	float get_ambient_color_energy() const;

	void set_interior_ambient_probe_contribution(float p_contribution);
	float get_interior_ambient_probe_contribution() const;

	void set_max_distance(float p_distance);
	float get_max_distance() const;

	void set_mesh_lod_threshold(float p_pixels);
	float get_mesh_lod_threshold() const;

	Vector3 get_size() const;

	Vector3 get_origin_offset() const;

	void set_as_interior(bool p_enable);
	bool is_set_as_interior() const;

	void set_enable_box_projection(bool p_enable);
	bool is_box_projection_enabled() const;

	void set_enable_shadows(bool p_enable);
	bool are_shadows_enabled() const;

	void set_cull_mask(uint32_t p_layers);
	uint32_t get_cull_mask() const;

	void set_reflection_mask(uint32_t p_layers);
	uint32_t get_reflection_mask() const;

	void set_update_mode(UpdateMode p_mode);
	UpdateMode get_update_mode() const;

	AABB get_aabb() const;

	ReflectionProbe();
	~ReflectionProbe();
};

#include "servers/display/display_server.hh"

void ReflectionProbe::set_intensity(float p_intensity)
{
	intensity = p_intensity;
	Renderer::reflection_probe_set_intensity(probe, p_intensity);
}

float ReflectionProbe::get_intensity() const { return intensity; }

float ReflectionProbe::get_blend_distance() const { return blend_distance; }

ReflectionProbe::AmbientMode ReflectionProbe::get_ambient_mode() const { return ambient_mode; }

void ReflectionProbe::set_ambient_color(Color p_ambient)
{
	ambient_color = p_ambient;
	Renderer::reflection_probe_set_ambient_color(probe, p_ambient);
}

void ReflectionProbe::set_ambient_color_energy(float p_energy)
{
	ambient_color_energy = p_energy;
	Renderer::reflection_probe_set_ambient_energy(probe, p_energy);
}

float ReflectionProbe::get_ambient_color_energy() const { return ambient_color_energy; }

Color ReflectionProbe::get_ambient_color() const { return ambient_color; }

void ReflectionProbe::set_max_distance(float p_distance)
{
	max_distance = CLAMP(p_distance, 0.0, 262'144.0);
	// Reflection rendering breaks if distance exceeds 262,144 units (due to floating-point
	// precision with the near plane being 0.01).
	Renderer::reflection_probe_set_max_distance(probe, max_distance);
}

float ReflectionProbe::get_max_distance() const { return max_distance; }

void ReflectionProbe::set_mesh_lod_threshold(float p_pixels)
{
	mesh_lod_threshold = p_pixels;
	Renderer::reflection_probe_set_mesh_lod_threshold(probe, p_pixels);
}

float ReflectionProbe::get_mesh_lod_threshold() const { return mesh_lod_threshold; }

Vector3 ReflectionProbe::get_size() const { return size; }

Vector3 ReflectionProbe::get_origin_offset() const { return origin_offset; }

void ReflectionProbe::set_enable_box_projection(bool p_enable)
{
	box_projection = p_enable;
	Renderer::reflection_probe_set_enable_box_projection(probe, p_enable);
}

bool ReflectionProbe::is_box_projection_enabled() const { return box_projection; }

void ReflectionProbe::set_as_interior(bool p_enable)
{
	interior = p_enable;
	Renderer::reflection_probe_set_as_interior(probe, interior);
}

bool ReflectionProbe::is_set_as_interior() const { return interior; }

void ReflectionProbe::set_enable_shadows(bool p_enable)
{
	enable_shadows = p_enable;
	Renderer::reflection_probe_set_enable_shadows(probe, p_enable);
}

bool ReflectionProbe::are_shadows_enabled() const { return enable_shadows; }

void ReflectionProbe::set_cull_mask(uint32_t p_layers)
{
	cull_mask = p_layers;
	Renderer::reflection_probe_set_cull_mask(probe, p_layers);
}

uint32_t ReflectionProbe::get_cull_mask() const { return cull_mask; }

void ReflectionProbe::set_reflection_mask(uint32_t p_layers)
{
	reflection_mask = p_layers;
	Renderer::reflection_probe_set_reflection_mask(probe, p_layers);
}

uint32_t ReflectionProbe::get_reflection_mask() const { return reflection_mask; }

void ReflectionProbe::set_update_mode(UpdateMode p_mode)
{
	update_mode = p_mode;
	Renderer::reflection_probe_set_update_mode(
		probe, RSE::ReflectionProbeUpdateMode(p_mode));
}

ReflectionProbe::UpdateMode ReflectionProbe::get_update_mode() const { return update_mode; }

AABB ReflectionProbe::get_aabb() const
{
	AABB aabb;
	aabb.position = -size / 2;
	aabb.size = size;
	return aabb;
}

void ReflectionProbe::_notification(int p_what)
{
	render_instance.notification(this, p_what);
}

void ReflectionProbe::fti_update_servers_xform()
{
	render_instance.fti_update_servers_xform(this);
}

ReflectionProbe::ReflectionProbe()
{
	probe = Renderer::reflection_probe_create();
	set_base(probe);
	set_disable_scale(true);
}

ReflectionProbe::~ReflectionProbe()
{
	ERR_FAIL_NULL(Renderer::data);
	Renderer::free_rid(probe);
}

#include "servers/display/display_server.hh"
#include "servers/display/display_server.hh"
#include "servers/display/display_server.hh"

class CameraAttributes;
class Mesh;

// ---------------------------------------------------------------------------
// VoxelGIData
// ---------------------------------------------------------------------------

class VoxelGIData : public Resource
{
	RID probe;

	Transform3D to_cell_xform;
	AABB bounds;
	Vector3 octree_size;

	float dynamic_range = 2.0;
	float energy = 1.0;
	float bias = 1.5;
	float normal_bias = 0.0;
	float propagation = 0.5;
	bool interior = false;
	bool use_two_bounces = true;

protected:

public:
	void allocate(const Transform3D& p_to_cell_xform, const AABB& p_aabb,
		const Vector3& p_octree_size, const Vector<uint8_t>& p_octree_cells,
		const Vector<uint8_t>& p_data_cells, const Vector<uint8_t>& p_distance_field,
		const Vector<int>& p_level_counts);
	AABB get_bounds() const;
	Vector3 get_octree_size() const;
	Vector<uint8_t> get_octree_cells() const;
	Vector<uint8_t> get_data_cells() const;
	Vector<uint8_t> get_distance_field() const;
	Vector<int> get_level_counts() const;
	Transform3D get_to_cell_xform() const;

	void set_dynamic_range(float p_range);
	float get_dynamic_range() const;

	void set_propagation(float p_propagation);
	float get_propagation() const;

	void set_energy(float p_energy);
	float get_energy() const;

	void set_bias(float p_bias);
	float get_bias() const;

	void set_normal_bias(float p_normal_bias);
	float get_normal_bias() const;

	void set_interior(bool p_enable);
	bool is_interior() const;

	void set_use_two_bounces(bool p_enable);
	bool is_using_two_bounces() const;

	virtual RID get_rid() const override;

	VoxelGIData();
	~VoxelGIData();
};

void VoxelGIData::allocate(const Transform3D& p_to_cell_xform, const AABB& p_aabb,
	const Vector3& p_octree_size, const Vector<uint8_t>& p_octree_cells,
	const Vector<uint8_t>& p_data_cells, const Vector<uint8_t>& p_distance_field,
	const Vector<int>& p_level_counts)
{
	Renderer::voxel_gi_allocate_data(probe, p_to_cell_xform, p_aabb, p_octree_size,
		p_octree_cells, p_data_cells, p_distance_field, p_level_counts);
	bounds = p_aabb;
	to_cell_xform = p_to_cell_xform;
	octree_size = p_octree_size;
}

AABB VoxelGIData::get_bounds() const { return bounds; }

Vector3 VoxelGIData::get_octree_size() const { return octree_size; }

Vector<uint8_t> VoxelGIData::get_octree_cells() const
{
	return Renderer::voxel_gi_get_octree_cells(probe);
}

Vector<uint8_t> VoxelGIData::get_data_cells() const
{
	return Renderer::voxel_gi_get_data_cells(probe);
}

Vector<uint8_t> VoxelGIData::get_distance_field() const
{
	return Renderer::voxel_gi_get_distance_field(probe);
}

Vector<int> VoxelGIData::get_level_counts() const
{
	return Renderer::voxel_gi_get_level_counts(probe);
}

Transform3D VoxelGIData::get_to_cell_xform() const { return to_cell_xform; }

void VoxelGIData::set_dynamic_range(float p_range)
{
	Renderer::voxel_gi_set_dynamic_range(probe, p_range);
	dynamic_range = p_range;
}

float VoxelGIData::get_dynamic_range() const { return dynamic_range; }

void VoxelGIData::set_propagation(float p_propagation)
{
	Renderer::voxel_gi_set_propagation(probe, p_propagation);
	propagation = p_propagation;
}

float VoxelGIData::get_propagation() const { return propagation; }

void VoxelGIData::set_energy(float p_energy)
{
	Renderer::voxel_gi_set_energy(probe, p_energy);
	energy = p_energy;
}

float VoxelGIData::get_energy() const { return energy; }

void VoxelGIData::set_bias(float p_bias)
{
	Renderer::voxel_gi_set_bias(probe, p_bias);
	bias = p_bias;
}

float VoxelGIData::get_bias() const { return bias; }

void VoxelGIData::set_normal_bias(float p_normal_bias)
{
	Renderer::voxel_gi_set_normal_bias(probe, p_normal_bias);
	normal_bias = p_normal_bias;
}

float VoxelGIData::get_normal_bias() const { return normal_bias; }

void VoxelGIData::set_interior(bool p_enable)
{
	Renderer::voxel_gi_set_interior(probe, p_enable);
	interior = p_enable;
}

bool VoxelGIData::is_interior() const { return interior; }

void VoxelGIData::set_use_two_bounces(bool p_enable)
{
	Renderer::voxel_gi_set_use_two_bounces(probe, p_enable);
	use_two_bounces = p_enable;
}

bool VoxelGIData::is_using_two_bounces() const { return use_two_bounces; }

RID VoxelGIData::get_rid() const { return probe; }

VoxelGIData::VoxelGIData() { probe = Renderer::voxel_gi_create(); }

VoxelGIData::~VoxelGIData()
{
	ERR_FAIL_NULL(Renderer::data);
	Renderer::free_rid(probe);
}

// ---------------------------------------------------------------------------
// VoxelGI
// ---------------------------------------------------------------------------

class VoxelGI : public Node3D
{
public:
	RenderInstance3D render_instance;

	enum Subdiv
	{
		SUBDIV_64,
		SUBDIV_128,
		SUBDIV_256,
		SUBDIV_512,
		SUBDIV_MAX

	};

	typedef void (*BakeBeginFunc)();
	typedef bool (*BakeStepFunc)(int, const String&);
	typedef void (*BakeEndFunc)();

private:
	Ref<VoxelGIData> probe_data;

	RID voxel_gi;

	Subdiv subdiv = SUBDIV_128;
	Vector3 size = Vector3(20, 20, 20);
	Ref<CameraAttributes> camera_attributes;

	void _debug_bake();

	float _get_camera_exposure_normalization();

protected:
	void _notification(int p_what);
	VOLTAIRE_NOTIFICATION(VoxelGI, Node3D)
	virtual void fti_update_servers_xform() override;

public:
	virtual bool has_render_instance() const override { return true; }
	RID get_instance() const { return render_instance.get_instance(); }
	void set_base(const RID& p_base) { render_instance.set_base(p_base); }
	RID get_base() const { return render_instance.get_base(); }

	static BakeBeginFunc bake_begin_function;
	static BakeStepFunc bake_step_function;
	static BakeEndFunc bake_end_function;

	Ref<VoxelGIData> get_probe_data() const;

	Subdiv get_subdiv() const;

	Vector3 get_size() const;

	void set_camera_attributes(const Ref<CameraAttributes>& p_camera_attributes);
	Ref<CameraAttributes> get_camera_attributes() const;

	Vector3i get_estimated_cell_size() const;

	void bake(Node* p_from_node = nullptr, bool p_create_visual_debug = false);

	AABB get_aabb() const;

	PackedStringArray get_configuration_warnings() const override;

	VoxelGI();
	~VoxelGI();
};

Ref<VoxelGIData> VoxelGI::get_probe_data() const { return probe_data; }

VoxelGI::Subdiv VoxelGI::get_subdiv() const { return subdiv; }

Vector3 VoxelGI::get_size() const { return size; }

void VoxelGI::set_camera_attributes(const Ref<CameraAttributes>& p_camera_attributes)
{
	camera_attributes = p_camera_attributes;

	if (probe_data.is_valid()) {
		Renderer::voxel_gi_set_baked_exposure_normalization(
			probe_data->get_rid(), _get_camera_exposure_normalization());
	}
}

Ref<CameraAttributes> VoxelGI::get_camera_attributes() const { return camera_attributes; }

VoxelGI::BakeBeginFunc VoxelGI::bake_begin_function = nullptr;
VoxelGI::BakeStepFunc VoxelGI::bake_step_function = nullptr;
VoxelGI::BakeEndFunc VoxelGI::bake_end_function = nullptr;

static int voxelizer_plot_bake_base = 0;
static int voxelizer_plot_bake_total = 0;

static bool voxelizer_plot_bake_step_function(int current, int)
{
	return VoxelGI::bake_step_function(
		(voxelizer_plot_bake_base + current) * 500 / voxelizer_plot_bake_total,
		RTR("Plotting Meshes"));
}

static bool voxelizer_sdf_bake_step_function(int current, int total)
{
	return VoxelGI::bake_step_function(
		500 + current * 500 / total, RTR("Generating Distance Field"));
}

Vector3i VoxelGI::get_estimated_cell_size() const
{
	static const int subdiv_value[SUBDIV_MAX] = {6, 7, 8, 9};
	int cell_subdiv = subdiv_value[subdiv];
	int axis_cell_size[3];
	AABB bounds = AABB(-size / 2, size);
	int longest_axis = bounds.get_longest_axis_index();
	axis_cell_size[longest_axis] = 1 << cell_subdiv;

	for (int i = 0; i < 3; i++) {
		if (i == longest_axis) {
			continue;
		}

		axis_cell_size[i] = axis_cell_size[longest_axis];
		float axis_size = bounds.size[longest_axis];

		// shrink until fit subdiv
		while (axis_size / 2.0 >= bounds.size[i]) {
			axis_size /= 2.0;
			axis_cell_size[i] >>= 1;
		}
	}

	return Vector3i(axis_cell_size[0], axis_cell_size[1], axis_cell_size[2]);
}

void VoxelGI::_debug_bake() { bake(nullptr, true); }

float VoxelGI::_get_camera_exposure_normalization()
{
	float exposure_normalization = 1.0;
	if (camera_attributes.is_valid()) {
		exposure_normalization = camera_attributes->get_exposure_multiplier();
		if (GLOBAL_GET_CACHED(bool, "rendering/lights_and_shadows/use_physical_light_units")) {
			exposure_normalization = camera_attributes->calculate_exposure_normalization();
		}
	}
	return exposure_normalization;
}

AABB VoxelGI::get_aabb() const { return AABB(-size / 2, size); }

PackedStringArray VoxelGI::get_configuration_warnings() const
{
	PackedStringArray warnings = Node3D::get_configuration_warnings();

	if (OS::get_current_rendering_method() == "gl_compatibility") {
		warnings.push_back(RTR("VoxelGI nodes are not supported when using the Compatibility "
							   "renderer yet. Support will be added in a future release."));
	}
	else if (OS::get_current_rendering_method() == "dummy") {
		warnings.push_back(RTR("VoxelGI nodes are not supported when using the Dummy renderer."));
	}
	else if (probe_data.is_null()) {
		warnings.push_back(RTR(
			"No VoxelGI data set, so this node is disabled. Bake static objects to enable GI."));
	}
	return warnings;
}

void VoxelGI::_notification(int p_what)
{
	render_instance.notification(this, p_what);
}

void VoxelGI::fti_update_servers_xform()
{
	render_instance.fti_update_servers_xform(this);
}

VoxelGI::VoxelGI()
{
	voxel_gi = Renderer::voxel_gi_create();
	set_disable_scale(true);
}

VoxelGI::~VoxelGI()
{
	ERR_FAIL_NULL(Renderer::data);
	Renderer::free_rid(voxel_gi);
}

void VoxelGI::bake(Node*, bool) {}
#endif // !defined(_3D_DISABLED)

#if !defined(_3D_DISABLED) && !defined(NAVIGATION_3D_DISABLED)
#include "servers/display/display_server.hh"

#include "servers/display/display_server.hh"
#include "servers/display/display_server.hh"
#include "servers/display/display_server.hh"

// ---------------------------------------------------------------------------
// NavigationAgent3D
// ---------------------------------------------------------------------------

void NavigationAgent3D::_notification(int p_what)
{
	switch (p_what) {
	case NOTIFICATION_POST_ENTER_TREE: {
		// need to use POST_ENTER_TREE cause with normal ENTER_TREE not all required Nodes are
		// ready. cannot use READY as ready does not get called if Node is re-added to SceneTree
		set_agent_parent(get_parent());
		set_physics_process_internal(true);

		if (agent_parent && avoidance_enabled) {
			NavigationServer3D::agent_set_position(
				agent, agent_parent->get_global_transform().origin);
		}

#ifdef DEBUG_ENABLED
		if (NavigationServer3D::get_debug_enabled()) {
			debug_path_dirty = true;
		}
#endif // DEBUG_ENABLED

	} break;

	case NOTIFICATION_PARENTED: {
		if (is_inside_tree() && (get_parent() != agent_parent)) {
			// only react to PARENTED notifications when already inside_tree and parent changed,
			// e.g. users switch nodes around PARENTED notification fires also when Node is added in
			// scripts to a parent this would spam transforms fails and world fails while Node is
			// outside SceneTree when node gets reparented when joining the tree POST_ENTER_TREE
			// takes care of this
			set_agent_parent(get_parent());
			set_physics_process_internal(true);
		}
	} break;

	case NOTIFICATION_UNPARENTED: {
		// if agent has no parent no point in processing it until reparented
		set_agent_parent(nullptr);
		set_physics_process_internal(false);
	} break;

	case NOTIFICATION_EXIT_TREE: {
		set_agent_parent(nullptr);
		set_physics_process_internal(false);

#ifdef DEBUG_ENABLED
		if (debug_path_instance.is_valid()) {
			Renderer::instance_set_visible(debug_path_instance, false);
		}
#endif // DEBUG_ENABLED
	} break;

	case NOTIFICATION_SUSPENDED:
	case NOTIFICATION_PAUSED: {
		if (agent_parent) {
			NavigationServer3D::agent_set_paused(
				get_rid(), !agent_parent->can_process());
		}
	} break;

	case NOTIFICATION_UNSUSPENDED: {
		if (SceneTree::is_paused()) {
			break;
		}
		[[fallthrough]];
	}

	case NOTIFICATION_UNPAUSED: {
		if (agent_parent) {
			NavigationServer3D::agent_set_paused(
				get_rid(), !agent_parent->can_process());
		}
	} break;

	case NOTIFICATION_INTERNAL_PHYSICS_PROCESS: {
		if (agent_parent && avoidance_enabled) {
			NavigationServer3D::agent_set_position(
				agent, agent_parent->get_global_position());
		}
		if (agent_parent && target_position_submitted) {
			if (velocity_submitted) {
				velocity_submitted = false;
				if (avoidance_enabled) {
					if (!use_3d_avoidance) {
						if (keep_y_velocity) {
							stored_y_velocity = velocity.y;
						}
						velocity.y = 0.0;
					}
					NavigationServer3D::agent_set_velocity(agent, velocity);
				}
			}
			if (velocity_forced_submitted) {
				velocity_forced_submitted = false;
				if (avoidance_enabled) {
					NavigationServer3D::agent_set_velocity_forced(
						agent, velocity_forced);
				}
			}
		}
#ifdef DEBUG_ENABLED
		if (debug_path_dirty) {
			_update_debug_path();
		}
#endif // DEBUG_ENABLED
	} break;
	}
}

bool NavigationAgent3D::get_avoidance_enabled() const { return avoidance_enabled; }

void NavigationAgent3D::set_navigation_layers(uint32_t p_navigation_layers)
{
	if (navigation_layers == p_navigation_layers) {
		return;
	}

	navigation_layers = p_navigation_layers;

	if (target_position_submitted) {
		_request_repath();
	}
}

uint32_t NavigationAgent3D::get_navigation_layers() const { return navigation_layers; }

void NavigationAgent3D::set_navigation_layer_value(int p_layer_number, bool p_value)
{
	ERR_FAIL_COND_MSG(
		p_layer_number < 1, "Navigation layer number must be between 1 and 32 inclusive.");
	ERR_FAIL_COND_MSG(
		p_layer_number > 32, "Navigation layer number must be between 1 and 32 inclusive.");
	uint32_t _navigation_layers = get_navigation_layers();
	if (p_value) {
		_navigation_layers |= 1 << (p_layer_number - 1);
	}
	else {
		_navigation_layers &= ~(1 << (p_layer_number - 1));
	}
	set_navigation_layers(_navigation_layers);
}

bool NavigationAgent3D::get_navigation_layer_value(int p_layer_number) const
{
	ERR_FAIL_COND_V_MSG(
		p_layer_number < 1, false, "Navigation layer number must be between 1 and 32 inclusive.");
	ERR_FAIL_COND_V_MSG(
		p_layer_number > 32, false, "Navigation layer number must be between 1 and 32 inclusive.");
	return get_navigation_layers() & (1 << (p_layer_number - 1));
}

void NavigationAgent3D::set_pathfinding_algorithm(
	const NavigationPathQueryParameters3D::PathfindingAlgorithm p_pathfinding_algorithm)
{
	if (pathfinding_algorithm == p_pathfinding_algorithm) {
		return;
	}

	pathfinding_algorithm = p_pathfinding_algorithm;

	navigation_query->set_pathfinding_algorithm(pathfinding_algorithm);
}

void NavigationAgent3D::set_path_postprocessing(
	const NavigationPathQueryParameters3D::PathPostProcessing p_path_postprocessing)
{
	if (path_postprocessing == p_path_postprocessing) {
		return;
	}

	path_postprocessing = p_path_postprocessing;

	navigation_query->set_path_postprocessing(path_postprocessing);
}

void NavigationAgent3D::set_simplify_path(bool p_enabled)
{
	simplify_path = p_enabled;
	navigation_query->set_simplify_path(simplify_path);
}

bool NavigationAgent3D::get_simplify_path() const { return simplify_path; }

void NavigationAgent3D::set_simplify_epsilon(real_t p_epsilon)
{
	simplify_epsilon = MAX(0.0, p_epsilon);
	navigation_query->set_simplify_epsilon(simplify_epsilon);
}

real_t NavigationAgent3D::get_simplify_epsilon() const { return simplify_epsilon; }

void NavigationAgent3D::set_path_return_max_length(float p_length)
{
	path_return_max_length = MAX(0.0, p_length);
	navigation_query->set_path_return_max_length(path_return_max_length);
}

float NavigationAgent3D::get_path_return_max_length() const { return path_return_max_length; }

void NavigationAgent3D::set_path_return_max_radius(float p_radius)
{
	path_return_max_radius = MAX(0.0, p_radius);
	navigation_query->set_path_return_max_radius(path_return_max_radius);
}

float NavigationAgent3D::get_path_return_max_radius() const { return path_return_max_radius; }

void NavigationAgent3D::set_path_search_max_polygons(int p_max_polygons)
{
	path_search_max_polygons = p_max_polygons;
	navigation_query->set_path_search_max_polygons(path_search_max_polygons);
}

int NavigationAgent3D::get_path_search_max_polygons() const { return path_search_max_polygons; }

void NavigationAgent3D::set_path_search_max_distance(float p_distance)
{
	path_search_max_distance = MAX(0.0, p_distance);
	navigation_query->set_path_search_max_distance(path_search_max_distance);
}

float NavigationAgent3D::get_path_search_max_distance() const { return path_search_max_distance; }

float NavigationAgent3D::get_path_length() const { return navigation_result->get_path_length(); }

void NavigationAgent3D::set_path_metadata_flags(
	uint32_t p_path_metadata_flags)
{
	if (path_metadata_flags == p_path_metadata_flags) {
		return;
	}

	path_metadata_flags = p_path_metadata_flags;
}

void NavigationAgent3D::set_navigation_map(RID p_navigation_map)
{
	if (map_override == p_navigation_map) {
		return;
	}

	map_override = p_navigation_map;

	NavigationServer3D::agent_set_map(agent, map_override);
	if (target_position_submitted) {
		_request_repath();
	}
}

RID NavigationAgent3D::get_navigation_map() const
{
	if (map_override.is_valid()) {
		return map_override;
	}
	else if (agent_parent != nullptr) {
		return agent_parent->get_world_3d()->get_navigation_map();
	}
	return RID();
}

void NavigationAgent3D::set_path_desired_distance(real_t p_path_desired_distance)
{
	if (Math::is_equal_approx(path_desired_distance, p_path_desired_distance)) {
		return;
	}

	path_desired_distance = p_path_desired_distance;
}

void NavigationAgent3D::set_target_desired_distance(real_t p_target_desired_distance)
{
	if (Math::is_equal_approx(target_desired_distance, p_target_desired_distance)) {
		return;
	}

	target_desired_distance = p_target_desired_distance;
}

void NavigationAgent3D::set_radius(real_t p_radius)
{
	ERR_FAIL_COND_MSG(p_radius < 0.0, "Radius must be positive.");
	if (Math::is_equal_approx(radius, p_radius)) {
		return;
	}
	radius = p_radius;

	NavigationServer3D::agent_set_radius(agent, radius);
}

void NavigationAgent3D::set_height(real_t p_height)
{
	ERR_FAIL_COND_MSG(p_height < 0.0, "Height must be positive.");
	if (Math::is_equal_approx(height, p_height)) {
		return;
	}
	height = p_height;
	NavigationServer3D::agent_set_height(agent, height);
}

void NavigationAgent3D::set_path_height_offset(real_t p_path_height_offset)
{
	path_height_offset = p_path_height_offset;
}

void NavigationAgent3D::set_keep_y_velocity(bool p_enabled)
{
	keep_y_velocity = p_enabled;
	stored_y_velocity = 0.0;
}

bool NavigationAgent3D::get_keep_y_velocity() const { return keep_y_velocity; }

void NavigationAgent3D::set_neighbor_distance(real_t p_distance)
{
	if (Math::is_equal_approx(neighbor_distance, p_distance)) {
		return;
	}

	neighbor_distance = p_distance;

	NavigationServer3D::agent_set_neighbor_distance(agent, neighbor_distance);
}

void NavigationAgent3D::set_max_neighbors(int p_count)
{
	if (max_neighbors == p_count) {
		return;
	}

	max_neighbors = p_count;

	NavigationServer3D::agent_set_max_neighbors(agent, max_neighbors);
}

void NavigationAgent3D::set_time_horizon_agents(real_t p_time_horizon)
{
	ERR_FAIL_COND_MSG(p_time_horizon < 0.0, "Time horizon must be positive.");
	if (Math::is_equal_approx(time_horizon_agents, p_time_horizon)) {
		return;
	}
	time_horizon_agents = p_time_horizon;
	NavigationServer3D::agent_set_time_horizon_agents(agent, time_horizon_agents);
}

void NavigationAgent3D::set_time_horizon_obstacles(real_t p_time_horizon)
{
	ERR_FAIL_COND_MSG(p_time_horizon < 0.0, "Time horizon must be positive.");
	if (Math::is_equal_approx(time_horizon_obstacles, p_time_horizon)) {
		return;
	}
	time_horizon_obstacles = p_time_horizon;
	NavigationServer3D::agent_set_time_horizon_obstacles(
		agent, time_horizon_obstacles);
}

void NavigationAgent3D::set_max_speed(real_t p_max_speed)
{
	ERR_FAIL_COND_MSG(p_max_speed < 0.0, "Max speed must be positive.");
	if (Math::is_equal_approx(max_speed, p_max_speed)) {
		return;
	}
	max_speed = p_max_speed;

	NavigationServer3D::agent_set_max_speed(agent, max_speed);
}

void NavigationAgent3D::set_path_max_distance(real_t p_path_max_distance)
{
	if (Math::is_equal_approx(path_max_distance, p_path_max_distance)) {
		return;
	}

	path_max_distance = p_path_max_distance;
}

real_t NavigationAgent3D::get_path_max_distance() { return path_max_distance; }

void NavigationAgent3D::set_target_position(Vector3 p_position)
{
	// Intentionally not checking for equality of the parameter, as we want to update the path even
	// if the target position is the same in case the world changed. Revisit later when the
	// navigation server can update the path without requesting a new path.

	target_position = p_position;
	target_position_submitted = true;

	_request_repath();
}

Vector3 NavigationAgent3D::get_target_position() const { return target_position; }

Vector3 NavigationAgent3D::get_next_path_position()
{
	_update_navigation();

	const Vector<Vector3>& navigation_path = navigation_result->get_path();
	if (navigation_path.is_empty()) {
		ERR_FAIL_NULL_V_MSG(agent_parent, Vector3(), "The agent has no parent.");
		return agent_parent->get_global_position();
	}
	else {
		return navigation_path[navigation_path_index] - Vector3(0, path_height_offset, 0);
	}
}

real_t NavigationAgent3D::distance_to_target() const
{
	ERR_FAIL_NULL_V_MSG(agent_parent, 0.0, "The agent has no parent.");
	return agent_parent->get_global_position().distance_to(target_position);
}

bool NavigationAgent3D::is_target_reached() const { return target_reached; }

bool NavigationAgent3D::is_target_reachable()
{
	_update_navigation();
	return _is_target_reachable();
}

bool NavigationAgent3D::_is_target_reachable() const
{
	return target_desired_distance >= _get_final_position().distance_to(target_position);
}

bool NavigationAgent3D::is_navigation_finished()
{
	_update_navigation();
	return navigation_finished;
}

Vector3 NavigationAgent3D::get_final_position()
{
	_update_navigation();
	return _get_final_position();
}

Vector3 NavigationAgent3D::_get_final_position() const
{
	const Vector<Vector3>& navigation_path = navigation_result->get_path();
	if (navigation_path.is_empty()) {
		return Vector3();
	}
	return navigation_path[navigation_path.size() - 1] - Vector3(0, path_height_offset, 0);
}

void NavigationAgent3D::set_velocity_forced(Vector3 p_velocity)
{
	// Intentionally not checking for equality of the parameter.
	// We need to always submit the velocity to the navigation server, even when it is the same, in
	// order to run avoidance every frame. Revisit later when the navigation server can update
	// avoidance without users resubmitting the velocity.

	velocity_forced = p_velocity;
	velocity_forced_submitted = true;
}

void NavigationAgent3D::set_velocity(const Vector3 p_velocity)
{
	velocity = p_velocity;
	velocity_submitted = true;
}

void NavigationAgent3D::_advance_waypoints(const Vector3& p_origin)
{
	if (last_waypoint_reached) {
		return;
	}

	// Advance to the farthest possible waypoint.
	while (_is_within_waypoint_distance(p_origin)) {
		_trigger_waypoint_reached();

		if (_is_last_waypoint()) {
			last_waypoint_reached = true;
			break;
		}

		_move_to_next_waypoint();
	}
}

void NavigationAgent3D::_request_repath()
{
	navigation_result->reset();
	target_reached = false;
	navigation_finished = false;
	last_waypoint_reached = false;
}

bool NavigationAgent3D::_is_last_waypoint() const
{
	return navigation_path_index == navigation_result->get_path().size() - 1;
}

void NavigationAgent3D::_move_to_next_waypoint() { navigation_path_index += 1; }

bool NavigationAgent3D::_is_within_waypoint_distance(const Vector3& p_origin) const
{
	const Vector<Vector3>& navigation_path = navigation_result->get_path();
	Vector3 waypoint = navigation_path[navigation_path_index] - Vector3(0, path_height_offset, 0);
	return p_origin.distance_to(waypoint) < path_desired_distance;
}

bool NavigationAgent3D::_is_within_target_distance(const Vector3& p_origin) const
{
	return p_origin.distance_to(target_position) < target_desired_distance;
}

void NavigationAgent3D::set_avoidance_layers(uint32_t p_layers)
{
	avoidance_layers = p_layers;
	NavigationServer3D::agent_set_avoidance_layers(get_rid(), avoidance_layers);
}

uint32_t NavigationAgent3D::get_avoidance_layers() const { return avoidance_layers; }

void NavigationAgent3D::set_avoidance_mask(uint32_t p_mask)
{
	avoidance_mask = p_mask;
	NavigationServer3D::agent_set_avoidance_mask(get_rid(), avoidance_mask);
}

uint32_t NavigationAgent3D::get_avoidance_mask() const { return avoidance_mask; }

void NavigationAgent3D::set_avoidance_layer_value(int p_layer_number, bool p_value)
{
	ERR_FAIL_COND_MSG(
		p_layer_number < 1, "Avoidance layer number must be between 1 and 32 inclusive.");
	ERR_FAIL_COND_MSG(
		p_layer_number > 32, "Avoidance layer number must be between 1 and 32 inclusive.");
	uint32_t avoidance_layers_new = get_avoidance_layers();
	if (p_value) {
		avoidance_layers_new |= 1 << (p_layer_number - 1);
	}
	else {
		avoidance_layers_new &= ~(1 << (p_layer_number - 1));
	}
	set_avoidance_layers(avoidance_layers_new);
}

bool NavigationAgent3D::get_avoidance_layer_value(int p_layer_number) const
{
	ERR_FAIL_COND_V_MSG(
		p_layer_number < 1, false, "Avoidance layer number must be between 1 and 32 inclusive.");
	ERR_FAIL_COND_V_MSG(
		p_layer_number > 32, false, "Avoidance layer number must be between 1 and 32 inclusive.");
	return get_avoidance_layers() & (1 << (p_layer_number - 1));
}

void NavigationAgent3D::set_avoidance_mask_value(int p_mask_number, bool p_value)
{
	ERR_FAIL_COND_MSG(
		p_mask_number < 1, "Avoidance mask number must be between 1 and 32 inclusive.");
	ERR_FAIL_COND_MSG(
		p_mask_number > 32, "Avoidance mask number must be between 1 and 32 inclusive.");
	uint32_t mask = get_avoidance_mask();
	if (p_value) {
		mask |= 1 << (p_mask_number - 1);
	}
	else {
		mask &= ~(1 << (p_mask_number - 1));
	}
	set_avoidance_mask(mask);
}

bool NavigationAgent3D::get_avoidance_mask_value(int p_mask_number) const
{
	ERR_FAIL_COND_V_MSG(
		p_mask_number < 1, false, "Avoidance mask number must be between 1 and 32 inclusive.");
	ERR_FAIL_COND_V_MSG(
		p_mask_number > 32, false, "Avoidance mask number must be between 1 and 32 inclusive.");
	return get_avoidance_mask() & (1 << (p_mask_number - 1));
}

void NavigationAgent3D::set_avoidance_priority(real_t p_priority)
{
	ERR_FAIL_COND_MSG(
		p_priority < 0.0, "Avoidance priority must be between 0.0 and 1.0 inclusive.");
	ERR_FAIL_COND_MSG(
		p_priority > 1.0, "Avoidance priority must be between 0.0 and 1.0 inclusive.");
	avoidance_priority = p_priority;
	NavigationServer3D::agent_set_avoidance_priority(get_rid(), p_priority);
}

real_t NavigationAgent3D::get_avoidance_priority() const { return avoidance_priority; }

void NavigationAgent3D::set_debug_enabled(bool p_enabled)
{
#ifdef DEBUG_ENABLED
	if (debug_enabled == p_enabled) {
		return;
	}

	debug_enabled = p_enabled;
	debug_path_dirty = true;
#endif // DEBUG_ENABLED
}

bool NavigationAgent3D::get_debug_enabled() const { return debug_enabled; }

void NavigationAgent3D::set_debug_use_custom(bool p_enabled)
{
#ifdef DEBUG_ENABLED
	if (debug_use_custom == p_enabled) {
		return;
	}

	debug_use_custom = p_enabled;
	debug_path_dirty = true;
#endif // DEBUG_ENABLED
}

bool NavigationAgent3D::get_debug_use_custom() const { return debug_use_custom; }

void NavigationAgent3D::set_debug_path_custom_color(Color p_color)
{
#ifdef DEBUG_ENABLED
	if (debug_path_custom_color == p_color) {
		return;
	}

	debug_path_custom_color = p_color;
	debug_path_dirty = true;
#endif // DEBUG_ENABLED
}

Color NavigationAgent3D::get_debug_path_custom_color() const { return debug_path_custom_color; }

void NavigationAgent3D::set_debug_path_custom_point_size(float p_point_size)
{
#ifdef DEBUG_ENABLED
	if (Math::is_equal_approx(debug_path_custom_point_size, p_point_size)) {
		return;
	}

	debug_path_custom_point_size = MAX(0.0, p_point_size);
	debug_path_dirty = true;
#endif // DEBUG_ENABLED
}

float NavigationAgent3D::get_debug_path_custom_point_size() const
{
	return debug_path_custom_point_size;
}

#ifdef DEBUG_ENABLED
void NavigationAgent3D::_navigation_debug_changed() { debug_path_dirty = true; }
#endif // DEBUG_ENABLED

void NavigationAgent3D::_update_navigation() {}

void NavigationAgent3D::set_agent_parent(Node*) {}

#ifdef DEBUG_ENABLED
void NavigationAgent3D::_update_debug_path() {}
#endif // DEBUG_ENABLED

void NavigationAgent3D::_trigger_waypoint_reached() {}

NavigationAgent3D::NavigationAgent3D() {}
NavigationAgent3D::~NavigationAgent3D() {}
PackedStringArray NavigationAgent3D::get_configuration_warnings() const { return PackedStringArray(); }

// ---------------------------------------------------------------------------
// NavigationLink3D
// ---------------------------------------------------------------------------

void NavigationLink3D::_notification(int p_what)
{
	switch (p_what) {
	case NOTIFICATION_ENTER_TREE: {
		_link_enter_navigation_map();
	} break;

	case NOTIFICATION_TRANSFORM_CHANGED: {
		_link_update_transform();
	} break;

	case NOTIFICATION_EXIT_TREE: {
		_link_exit_navigation_map();
	} break;

#ifdef DEBUG_ENABLED
	case NOTIFICATION_VISIBILITY_CHANGED: {
		_update_debug_mesh();
	} break;
#endif // DEBUG_ENABLED
	}
}

NavigationLink3D::~NavigationLink3D()
{
	ERR_FAIL_COND(!NavigationServer3D::is_initialized());
	NavigationServer3D::free_rid(link);
	link = RID();

#ifdef DEBUG_ENABLED
	ERR_FAIL_NULL(Renderer::data);
	if (debug_instance.is_valid()) {
		Renderer::free_rid(debug_instance);
	}
	if (debug_mesh.is_valid()) {
		Renderer::free_rid(debug_mesh->get_rid());
	}
#endif // DEBUG_ENABLED
}

RID NavigationLink3D::get_rid() const { return link; }

void NavigationLink3D::set_navigation_map(RID p_navigation_map)
{
	if (map_override == p_navigation_map) {
		return;
	}

	map_override = p_navigation_map;

	NavigationServer3D::link_set_map(link, map_override);
}

RID NavigationLink3D::get_navigation_map() const
{
	if (map_override.is_valid()) {
		return map_override;
	}
	else if (is_inside_tree()) {
		return get_world_3d()->get_navigation_map();
	}
	return RID();
}

void NavigationLink3D::set_navigation_layers(uint32_t p_navigation_layers)
{
	if (navigation_layers == p_navigation_layers) {
		return;
	}

	navigation_layers = p_navigation_layers;

	NavigationServer3D::link_set_navigation_layers(link, navigation_layers);
}

void NavigationLink3D::set_navigation_layer_value(int p_layer_number, bool p_value)
{
	ERR_FAIL_COND_MSG(
		p_layer_number < 1, "Navigation layer number must be between 1 and 32 inclusive.");
	ERR_FAIL_COND_MSG(
		p_layer_number > 32, "Navigation layer number must be between 1 and 32 inclusive.");

	uint32_t _navigation_layers = get_navigation_layers();

	if (p_value) {
		_navigation_layers |= 1 << (p_layer_number - 1);
	}
	else {
		_navigation_layers &= ~(1 << (p_layer_number - 1));
	}

	set_navigation_layers(_navigation_layers);
}

bool NavigationLink3D::get_navigation_layer_value(int p_layer_number) const
{
	ERR_FAIL_COND_V_MSG(
		p_layer_number < 1, false, "Navigation layer number must be between 1 and 32 inclusive.");
	ERR_FAIL_COND_V_MSG(
		p_layer_number > 32, false, "Navigation layer number must be between 1 and 32 inclusive.");

	return get_navigation_layers() & (1 << (p_layer_number - 1));
}

Vector3 NavigationLink3D::get_global_start_position() const
{
	if (is_inside_tree()) {
		return to_global(start_position);
	}
	else {
		return start_position;
	}
}

Vector3 NavigationLink3D::get_global_end_position() const
{
	if (is_inside_tree()) {
		return to_global(end_position);
	}
	else {
		return end_position;
	}
}

void NavigationLink3D::set_enter_cost(real_t p_enter_cost)
{
	ERR_FAIL_COND_MSG(p_enter_cost < 0.0, "The enter_cost must be positive.");
	if (Math::is_equal_approx(enter_cost, p_enter_cost)) {
		return;
	}

	enter_cost = p_enter_cost;

	NavigationServer3D::link_set_enter_cost(link, enter_cost);
}

void NavigationLink3D::set_travel_cost(real_t p_travel_cost)
{
	ERR_FAIL_COND_MSG(p_travel_cost < 0.0, "The travel_cost must be positive.");
	if (Math::is_equal_approx(travel_cost, p_travel_cost)) {
		return;
	}

	travel_cost = p_travel_cost;

	NavigationServer3D::link_set_travel_cost(link, travel_cost);
}

PackedStringArray NavigationLink3D::get_configuration_warnings() const
{
	PackedStringArray warnings = Node3D::get_configuration_warnings();

	if (start_position.is_equal_approx(end_position)) {
		warnings.push_back(RTR("NavigationLink3D start position should be different than the end "
							   "position to be useful."));
	}

	return warnings;
}

void NavigationLink3D::_link_enter_navigation_map()
{
	if (!is_inside_tree()) {
		return;
	}

	if (map_override.is_valid()) {
		NavigationServer3D::link_set_map(link, map_override);
	}
	else {
		NavigationServer3D::link_set_map(
			link, get_world_3d()->get_navigation_map());
	}

	NavigationServer3D::link_set_start_position(
		link, get_global_transform().xform(start_position));
	NavigationServer3D::link_set_end_position(
		link, get_global_transform().xform(end_position));
	NavigationServer3D::link_set_enabled(link, enabled);

#ifdef DEBUG_ENABLED
	if (NavigationServer3D::get_debug_navigation_enabled()) {
		_update_debug_mesh();
	}
#endif // DEBUG_ENABLED
}

void NavigationLink3D::_link_exit_navigation_map()
{
	NavigationServer3D::link_set_map(link, RID());
#ifdef DEBUG_ENABLED
	if (debug_instance.is_valid()) {
		Renderer::instance_set_visible(debug_instance, false);
	}
#endif // DEBUG_ENABLED
}

void NavigationLink3D::_link_update_transform()
{
	if (!is_inside_tree()) {
		return;
	}

	NavigationServer3D::link_set_start_position(
		link, get_global_transform().xform(start_position));
	NavigationServer3D::link_set_end_position(
		link, get_global_transform().xform(end_position));
#ifdef DEBUG_ENABLED
	if (NavigationServer3D::get_debug_navigation_enabled()) {
		_update_debug_mesh();
	}
#endif // DEBUG_ENABLED
}

#ifdef DEBUG_ENABLED
void NavigationLink3D::_update_debug_mesh() {}
#endif // DEBUG_ENABLED

NavigationLink3D::NavigationLink3D() {}

// ---------------------------------------------------------------------------
// NavigationObstacle3D
// ---------------------------------------------------------------------------

RID NavigationObstacle3D::_navmesh_source_geometry_parser;

void NavigationObstacle3D::_notification(int p_what)
{
	switch (p_what) {
	case NOTIFICATION_POST_ENTER_TREE: {
		if (map_override.is_valid()) {
			_update_map(map_override);
		}
		else if (is_inside_tree()) {
			_update_map(get_world_3d()->get_navigation_map());
		}
		else {
			_update_map(RID());
		}
		// need to trigger map controlled agent assignment somehow for the fake_agent since
		// obstacles use no callback like regular agents
		NavigationServer3D::obstacle_set_avoidance_enabled(
			obstacle, avoidance_enabled);
		_update_transform();
		set_physics_process_internal(true);
#ifdef DEBUG_ENABLED
		_update_debug();
#endif // DEBUG_ENABLED
	} break;

	case NOTIFICATION_EXIT_TREE: {
		set_physics_process_internal(false);
		_update_map(RID());
#ifdef DEBUG_ENABLED
		_clear_debug();
#endif // DEBUG_ENABLED
	} break;

	case NOTIFICATION_SUSPENDED:
	case NOTIFICATION_PAUSED: {
		if (!can_process()) {
			map_before_pause = map_current;
			_update_map(RID());
		}
		else if (can_process() && !(map_before_pause == RID())) {
			_update_map(map_before_pause);
			map_before_pause = RID();
		}
		NavigationServer3D::obstacle_set_paused(obstacle, !can_process());
	} break;

	case NOTIFICATION_UNSUSPENDED: {
		if (SceneTree::is_paused()) {
			break;
		}
		[[fallthrough]];
	}

	case NOTIFICATION_UNPAUSED: {
		if (!can_process()) {
			map_before_pause = map_current;
			_update_map(RID());
		}
		else if (can_process() && !(map_before_pause == RID())) {
			_update_map(map_before_pause);
			map_before_pause = RID();
		}
		NavigationServer3D::obstacle_set_paused(obstacle, !can_process());
	} break;

#ifdef DEBUG_ENABLED
	case NOTIFICATION_VISIBILITY_CHANGED: {
		_update_debug();
	} break;
#endif // DEBUG_ENABLED

	case NOTIFICATION_INTERNAL_PHYSICS_PROCESS: {
		if (is_inside_tree()) {
			_update_transform();

			if (velocity_submitted) {
				velocity_submitted = false;
				// only update if there is a noticeable change, else the rvo agent preferred
				// velocity stays the same
				if (!previous_velocity.is_equal_approx(velocity)) {
					NavigationServer3D::obstacle_set_velocity(obstacle, velocity);
				}
				previous_velocity = velocity;
			}
#ifdef DEBUG_ENABLED
			if (fake_agent_radius_debug_instance_rid.is_valid() && radius > 0.0) {
				// Prevent non-positive scaling.
				const Vector3 safe_scale = get_global_basis().get_scale().abs().maxf(0.001);
				// Agent radius is a scalar value and does not support non-uniform scaling, choose
				// the largest axis.
				const float scaling_max_value = safe_scale[safe_scale.max_axis_index()];
				const Vector3 uniform_max_scale =
					Vector3(scaling_max_value, scaling_max_value, scaling_max_value);
				const Transform3D debug_transform =
					Transform3D(Basis().scaled(uniform_max_scale), get_global_position());

				Renderer::instance_set_transform(
					fake_agent_radius_debug_instance_rid, debug_transform);
			}
			if (static_obstacle_debug_instance_rid.is_valid() && get_vertices().size() > 0) {
				// Prevent non-positive scaling.
				const Vector3 safe_scale = get_global_basis().get_scale().abs().maxf(0.001);
				// Obstacles are projected to the xz-plane, so only rotation around the y-axis can
				// be taken into account.
				const Transform3D debug_transform =
					Transform3D(Basis()
									.scaled(safe_scale)
									.rotated(Vector3(0.0, 1.0, 0.0), get_global_rotation().y),
						get_global_position());

				Renderer::instance_set_transform(
					static_obstacle_debug_instance_rid, debug_transform);
			}
#endif // DEBUG_ENABLED
		}
	} break;
	}
}

void NavigationObstacle3D::set_vertices(const Vector<Vector3>& p_vertices)
{
	vertices = p_vertices;

	Vector<Vector2> vertices_2d;
	vertices_2d.resize(vertices.size());

	const Vector3* vertices_ptr = vertices.ptr();
	Vector2* vertices_2d_ptrw = vertices_2d.ptrw();

	for (int i = 0; i < vertices.size(); i++) {
		vertices_2d_ptrw[i] = Vector2(vertices_ptr[i].x, vertices_ptr[i].z);
	}

	vertices_are_clockwise =
		!Geometry2D::is_polygon_clockwise(vertices_2d); // Geometry2D is inverted.
	vertices_are_valid = !Geometry2D::triangulate_polygon(vertices_2d).is_empty();

	const Basis basis = is_inside_tree() ? get_global_basis() : get_basis();
	const float rotation_y = is_inside_tree() ? get_global_rotation().y : get_rotation().y;
	const Vector3 safe_scale = basis.get_scale().abs().maxf(0.001);
	const Transform3D safe_transform = Transform3D(
		Basis().scaled(safe_scale).rotated(Vector3(0.0, 1.0, 0.0), rotation_y), Vector3());
	NavigationServer3D::obstacle_set_vertices(
		obstacle, safe_transform.xform(vertices));
}

void NavigationObstacle3D::set_navigation_map(RID p_navigation_map)
{
	if (map_override == p_navigation_map) {
		return;
	}
	map_override = p_navigation_map;
	_update_map(map_override);
}

RID NavigationObstacle3D::get_navigation_map() const
{
	if (map_override.is_valid()) {
		return map_override;
	}
	else if (is_inside_tree()) {
		return get_world_3d()->get_navigation_map();
	}
	return RID();
}

void NavigationObstacle3D::set_radius(real_t p_radius)
{
	ERR_FAIL_COND_MSG(p_radius < 0.0, "Radius must be positive.");
	if (Math::is_equal_approx(radius, p_radius)) {
		return;
	}

	radius = p_radius;

	// Prevent non-positive or non-uniform scaling of dynamic obstacle radius.
	const Vector3 safe_scale =
		(is_inside_tree() ? get_global_basis() : get_basis()).get_scale().abs().maxf(0.001);
	NavigationServer3D::obstacle_set_radius(
		obstacle, safe_scale[safe_scale.max_axis_index()] * radius);
}

void NavigationObstacle3D::set_height(real_t p_height)
{
	ERR_FAIL_COND_MSG(p_height < 0.0, "Height must be positive.");
	if (Math::is_equal_approx(height, p_height)) {
		return;
	}

	height = p_height;
	const float scale_factor =
		MAX(Math::abs((is_inside_tree() ? get_global_basis() : get_basis()).get_scale().y), 0.001);
	NavigationServer3D::obstacle_set_height(obstacle, scale_factor * height);
}

void NavigationObstacle3D::set_avoidance_layers(uint32_t p_layers)
{
	avoidance_layers = p_layers;
	NavigationServer3D::obstacle_set_avoidance_layers(obstacle, avoidance_layers);
}

uint32_t NavigationObstacle3D::get_avoidance_layers() const { return avoidance_layers; }

void NavigationObstacle3D::set_avoidance_layer_value(int p_layer_number, bool p_value)
{
	ERR_FAIL_COND_MSG(
		p_layer_number < 1, "Avoidance layer number must be between 1 and 32 inclusive.");
	ERR_FAIL_COND_MSG(
		p_layer_number > 32, "Avoidance layer number must be between 1 and 32 inclusive.");
	uint32_t avoidance_layers_new = get_avoidance_layers();
	if (p_value) {
		avoidance_layers_new |= 1 << (p_layer_number - 1);
	}
	else {
		avoidance_layers_new &= ~(1 << (p_layer_number - 1));
	}
	set_avoidance_layers(avoidance_layers_new);
}

bool NavigationObstacle3D::get_avoidance_layer_value(int p_layer_number) const
{
	ERR_FAIL_COND_V_MSG(
		p_layer_number < 1, false, "Avoidance layer number must be between 1 and 32 inclusive.");
	ERR_FAIL_COND_V_MSG(
		p_layer_number > 32, false, "Avoidance layer number must be between 1 and 32 inclusive.");
	return get_avoidance_layers() & (1 << (p_layer_number - 1));
}

void NavigationObstacle3D::set_avoidance_enabled(bool p_enabled)
{
	if (avoidance_enabled == p_enabled) {
		return;
	}

	avoidance_enabled = p_enabled;
	NavigationServer3D::obstacle_set_avoidance_enabled(
		obstacle, avoidance_enabled);
}

bool NavigationObstacle3D::get_avoidance_enabled() const { return avoidance_enabled; }

void NavigationObstacle3D::set_velocity(const Vector3 p_velocity)
{
	velocity = p_velocity;
	velocity_submitted = true;
}

void NavigationObstacle3D::set_affect_navigation_mesh(bool p_enabled)
{
	affect_navigation_mesh = p_enabled;
}

bool NavigationObstacle3D::get_affect_navigation_mesh() const { return affect_navigation_mesh; }

void NavigationObstacle3D::set_carve_navigation_mesh(bool p_enabled)
{
	carve_navigation_mesh = p_enabled;
}

bool NavigationObstacle3D::get_carve_navigation_mesh() const { return carve_navigation_mesh; }

PackedStringArray NavigationObstacle3D::get_configuration_warnings() const
{
	PackedStringArray warnings = Node3D::get_configuration_warnings();

	if (get_global_rotation().x != 0.0 || get_global_rotation().z != 0.0) {
		warnings.push_back(
			RTR("NavigationObstacle3D only takes global rotation around the y-axis into account. "
				"Rotations around the x-axis or z-axis might lead to unexpected results."));
	}

	const Vector3 global_scale = get_global_basis().get_scale();
	if (global_scale.x < 0.001 || global_scale.y < 0.001 || global_scale.z < 0.001) {
		warnings.push_back(RTR("NavigationObstacle3D does not support negative or zero scaling."));
	}

	if (radius > 0.0 && !get_global_basis().is_conformal()) {
		warnings.push_back(RTR("The agent radius can only be scaled uniformly. The largest scale "
							   "value along the three axes will be used."));
	}

	return warnings;
}

void NavigationObstacle3D::_update_map(RID p_map)
{
	NavigationServer3D::obstacle_set_map(obstacle, p_map);
	map_current = p_map;
}

void NavigationObstacle3D::_update_position(const Vector3 p_position)
{
	NavigationServer3D::obstacle_set_position(obstacle, p_position);
}

void NavigationObstacle3D::_update_transform()
{
	_update_position(get_global_position());

	// Prevent non-positive or non-uniform scaling of dynamic obstacle radius.
	const Vector3 safe_scale = get_global_basis().get_scale().abs().maxf(0.001);
	const float scaling_max_value = safe_scale[safe_scale.max_axis_index()];
	NavigationServer3D::obstacle_set_radius(obstacle, scaling_max_value * radius);

	// Apply modified node transform which only takes y-axis rotation into account to vertices.
	const Transform3D safe_transform = Transform3D(
		Basis().scaled(safe_scale).rotated(Vector3(0.0, 1.0, 0.0), get_global_rotation().y),
		Vector3());
	NavigationServer3D::obstacle_set_vertices(
		obstacle, safe_transform.xform(vertices));
	NavigationServer3D::obstacle_set_height(obstacle, safe_scale.y * height);
}

void NavigationObstacle3D::_update_use_3d_avoidance(bool p_use_3d_avoidance)
{
	NavigationServer3D::obstacle_set_use_3d_avoidance(obstacle, use_3d_avoidance);
	_update_map(map_current);
}

#ifdef DEBUG_ENABLED
void NavigationObstacle3D::_update_debug()
{
	if (is_inside_tree()) {
		Renderer::instance_set_visible(fake_agent_radius_debug_instance_rid, is_visible_in_tree());
		Renderer::instance_set_visible(static_obstacle_debug_instance_rid, is_visible_in_tree());
		Renderer::instance_set_scenario(
			fake_agent_radius_debug_instance_rid, get_world_3d()->get_scenario());
		Renderer::instance_set_scenario(
			static_obstacle_debug_instance_rid, get_world_3d()->get_scenario());
		Renderer::instance_set_transform(
			fake_agent_radius_debug_instance_rid, Transform3D(Basis(), get_global_position()));
		Renderer::instance_set_transform(
			static_obstacle_debug_instance_rid, Transform3D(Basis(), get_global_position()));
		_update_fake_agent_radius_debug();
		_update_static_obstacle_debug();
	}
	else {
		Renderer::mesh_clear(fake_agent_radius_debug_mesh_rid);
		Renderer::mesh_clear(static_obstacle_debug_mesh_rid);
		Renderer::instance_set_scenario(fake_agent_radius_debug_instance_rid, RID());
		Renderer::instance_set_scenario(static_obstacle_debug_instance_rid, RID());
	}
}

#endif // DEBUG_ENABLED

#ifdef DEBUG_ENABLED
void NavigationObstacle3D::_clear_debug()
{
	ERR_FAIL_NULL(Renderer::data);
	Renderer::mesh_clear(fake_agent_radius_debug_mesh_rid);
	Renderer::mesh_clear(static_obstacle_debug_mesh_rid);
	Renderer::instance_set_scenario(fake_agent_radius_debug_instance_rid, RID());
	Renderer::instance_set_scenario(static_obstacle_debug_instance_rid, RID());
}
#endif // DEBUG_ENABLED

#ifdef DEBUG_ENABLED
void NavigationObstacle3D::_update_static_obstacle_debug() {}

void NavigationObstacle3D::_update_fake_agent_radius_debug() {}
#endif // DEBUG_ENABLED

NavigationObstacle3D::NavigationObstacle3D() {}
NavigationObstacle3D::~NavigationObstacle3D() {}

// ---------------------------------------------------------------------------
// NavigationRegion3D
// ---------------------------------------------------------------------------

RID NavigationRegion3D::get_rid() const { return region; }

bool NavigationRegion3D::is_enabled() const { return enabled; }

void NavigationRegion3D::set_use_edge_connections(bool p_enabled)
{
	if (use_edge_connections == p_enabled) {
		return;
	}

	use_edge_connections = p_enabled;

	NavigationServer3D::region_set_use_edge_connections(
		region, use_edge_connections);
}

bool NavigationRegion3D::get_use_edge_connections() const { return use_edge_connections; }

void NavigationRegion3D::set_navigation_layers(uint32_t p_navigation_layers)
{
	if (navigation_layers == p_navigation_layers) {
		return;
	}

	navigation_layers = p_navigation_layers;

	NavigationServer3D::region_set_navigation_layers(region, navigation_layers);
}

uint32_t NavigationRegion3D::get_navigation_layers() const { return navigation_layers; }

void NavigationRegion3D::set_navigation_layer_value(int p_layer_number, bool p_value)
{
	ERR_FAIL_COND_MSG(
		p_layer_number < 1, "Navigation layer number must be between 1 and 32 inclusive.");
	ERR_FAIL_COND_MSG(
		p_layer_number > 32, "Navigation layer number must be between 1 and 32 inclusive.");

	uint32_t _navigation_layers = get_navigation_layers();

	if (p_value) {
		_navigation_layers |= 1 << (p_layer_number - 1);
	}
	else {
		_navigation_layers &= ~(1 << (p_layer_number - 1));
	}

	set_navigation_layers(_navigation_layers);
}

bool NavigationRegion3D::get_navigation_layer_value(int p_layer_number) const
{
	ERR_FAIL_COND_V_MSG(
		p_layer_number < 1, false, "Navigation layer number must be between 1 and 32 inclusive.");
	ERR_FAIL_COND_V_MSG(
		p_layer_number > 32, false, "Navigation layer number must be between 1 and 32 inclusive.");

	return get_navigation_layers() & (1 << (p_layer_number - 1));
}

void NavigationRegion3D::set_enter_cost(real_t p_enter_cost)
{
	ERR_FAIL_COND_MSG(p_enter_cost < 0.0, "The enter_cost must be positive.");
	if (Math::is_equal_approx(enter_cost, p_enter_cost)) {
		return;
	}

	enter_cost = p_enter_cost;

	NavigationServer3D::region_set_enter_cost(region, enter_cost);
}

real_t NavigationRegion3D::get_enter_cost() const { return enter_cost; }

void NavigationRegion3D::set_travel_cost(real_t p_travel_cost)
{
	ERR_FAIL_COND_MSG(p_travel_cost < 0.0, "The travel_cost must be positive.");
	if (Math::is_equal_approx(travel_cost, p_travel_cost)) {
		return;
	}

	travel_cost = p_travel_cost;

	NavigationServer3D::region_set_travel_cost(region, travel_cost);
}

real_t NavigationRegion3D::get_travel_cost() const { return travel_cost; }

RID NavigationRegion3D::get_region_rid() const { return get_rid(); }

void NavigationRegion3D::_notification(int p_what)
{
	switch (p_what) {
	case NOTIFICATION_ENTER_TREE: {
		_region_enter_navigation_map();
	} break;

	case NOTIFICATION_TRANSFORM_CHANGED: {
		_region_update_transform();
	} break;

	case NOTIFICATION_EXIT_TREE: {
		_region_exit_navigation_map();
	} break;
	}
}

Ref<NavigationMesh> NavigationRegion3D::get_navigation_mesh() const { return navigation_mesh; }

void NavigationRegion3D::set_navigation_map(RID p_navigation_map)
{
	if (map_override == p_navigation_map) {
		return;
	}

	map_override = p_navigation_map;

	NavigationServer3D::region_set_map(region, map_override);
}

RID NavigationRegion3D::get_navigation_map() const
{
	if (map_override.is_valid()) {
		return map_override;
	}
	else if (is_inside_tree()) {
		return get_world_3d()->get_navigation_map();
	}
	return RID();
}

PackedStringArray NavigationRegion3D::get_configuration_warnings() const
{
	PackedStringArray warnings = Node3D::get_configuration_warnings();

	if (is_visible_in_tree() && is_inside_tree()) {
		if (navigation_mesh.is_null()) {
			warnings.push_back(
				RTR("A NavigationMesh resource must be set or created for this node to work."));
		}
	}

	return warnings;
}

#ifdef DEBUG_ENABLED
void NavigationRegion3D::_navigation_map_changed(RID p_map)
{
	if (is_inside_tree() && p_map == get_world_3d()->get_navigation_map()) {
		_update_debug_edge_connections_mesh();
	}
}
#endif // DEBUG_ENABLED

#ifdef DEBUG_ENABLED
void NavigationRegion3D::_navigation_debug_changed()
{
	if (is_inside_tree()) {
		_update_debug_mesh();
		_update_debug_edge_connections_mesh();
	}
}
#endif // DEBUG_ENABLED

void NavigationRegion3D::_region_enter_navigation_map()
{
	if (!is_inside_tree()) {
		return;
	}

	if (map_override.is_valid()) {
		NavigationServer3D::region_set_map(region, map_override);
	}
	else {
		NavigationServer3D::region_set_map(
			region, get_world_3d()->get_navigation_map());
	}

	NavigationServer3D::region_set_transform(region, get_global_transform());
	NavigationServer3D::region_set_enabled(region, enabled);

#ifdef DEBUG_ENABLED
	if (NavigationServer3D::get_debug_navigation_enabled()) {
		_update_debug_mesh();
	}
#endif // DEBUG_ENABLED
}

void NavigationRegion3D::_region_exit_navigation_map()
{
	NavigationServer3D::region_set_map(region, RID());
#ifdef DEBUG_ENABLED
	if (debug_instance.is_valid()) {
		Renderer::instance_set_visible(debug_instance, false);
	}
	if (debug_edge_connections_instance.is_valid()) {
		Renderer::instance_set_visible(debug_edge_connections_instance, false);
	}
#endif // DEBUG_ENABLED
}

void NavigationRegion3D::_region_update_transform()
{
	if (!is_inside_tree()) {
		return;
	}

	NavigationServer3D::region_set_transform(region, get_global_transform());
#ifdef DEBUG_ENABLED
	if (debug_instance.is_valid()) {
		Renderer::instance_set_transform(debug_instance, get_global_transform());
	}
#endif // DEBUG_ENABLED
}

void NavigationRegion3D::_update_bounds()
{
	if (navigation_mesh.is_null()) {
		bounds = AABB();
		return;
	}

	const Vector<Vector3>& vertices = navigation_mesh->get_vertices();
	if (vertices.is_empty()) {
		bounds = AABB();
		return;
	}

	const Transform3D gt = is_inside_tree() ? get_global_transform() : get_transform();

	AABB new_bounds;
	new_bounds.position = gt.xform(vertices[0]);

	for (const Vector3& vertex : vertices) {
		new_bounds.expand_to(gt.xform(vertex));
	}
	bounds = new_bounds;
}

#ifdef DEBUG_ENABLED
void NavigationRegion3D::_update_debug_mesh() {}

void NavigationRegion3D::_update_debug_edge_connections_mesh() {}
#endif // DEBUG_ENABLED

NavigationRegion3D::NavigationRegion3D()
{
	set_notify_transform(true);
	if (NavigationServer3D::is_initialized()) {
		region = NavigationServer3D::region_create();
	}
}

NavigationRegion3D::~NavigationRegion3D()
{
	if (NavigationServer3D::is_initialized() && region.is_valid()) {
		NavigationServer3D::free_rid(region);
		region = RID();
	}
#ifdef DEBUG_ENABLED
	if (Renderer::data) {
		if (debug_instance.is_valid()) {
			Renderer::free_rid(debug_instance);
			debug_instance = RID();
		}
		if (debug_edge_connections_instance.is_valid()) {
			Renderer::free_rid(debug_edge_connections_instance);
			debug_edge_connections_instance = RID();
		}
	}
#endif // DEBUG_ENABLED
}

#include "servers/display/display_server.hh"

// ---------------------------------------------------------------------------
// NavigationMeshSourceGeometryData3D
// ---------------------------------------------------------------------------

void NavigationMeshSourceGeometryData3D::set_vertices(const Vector<float>& p_vertices)
{
	RWLockWrite write_lock(geometry_rwlock);
	vertices = p_vertices;
	bounds_dirty = true;
}

const Vector<float>& NavigationMeshSourceGeometryData3D::get_vertices() const
{
	RWLockRead read_lock(geometry_rwlock);
	return vertices;
}

void NavigationMeshSourceGeometryData3D::set_indices(const Vector<int>& p_indices)
{
	ERR_FAIL_COND(vertices.size() < p_indices.size());
	RWLockWrite write_lock(geometry_rwlock);
	indices = p_indices;
	bounds_dirty = true;
}

const Vector<int>& NavigationMeshSourceGeometryData3D::get_indices() const
{
	RWLockRead read_lock(geometry_rwlock);
	return indices;
}

void NavigationMeshSourceGeometryData3D::append_arrays(
	const Vector<float>& p_vertices, const Vector<int>& p_indices)
{
	RWLockWrite write_lock(geometry_rwlock);

	const int64_t number_of_vertices_before_merge = vertices.size();
	const int64_t number_of_indices_before_merge = indices.size();

	vertices.append_array(p_vertices);
	indices.append_array(p_indices);

	for (int64_t i = number_of_indices_before_merge; i < indices.size(); i++) {
		indices.set(i, indices[i] + number_of_vertices_before_merge / 3);
	}
	bounds_dirty = true;
}

bool NavigationMeshSourceGeometryData3D::has_data()
{
	RWLockRead read_lock(geometry_rwlock);
	return vertices.size() && indices.size();
}

void NavigationMeshSourceGeometryData3D::clear()
{
	RWLockWrite write_lock(geometry_rwlock);
	vertices.clear();
	indices.clear();
	_projected_obstructions.clear();
	bounds_dirty = true;
}

void NavigationMeshSourceGeometryData3D::clear_projected_obstructions()
{
	RWLockWrite write_lock(geometry_rwlock);
	_projected_obstructions.clear();
	bounds_dirty = true;
}

void NavigationMeshSourceGeometryData3D::_add_vertex(const Vector3& p_vec3)
{
	vertices.push_back(p_vec3.x);
	vertices.push_back(p_vec3.y);
	vertices.push_back(p_vec3.z);
}

void NavigationMeshSourceGeometryData3D::_add_faces(
	const PackedVector3Array& p_faces, const Transform3D& p_xform)
{
	ERR_FAIL_COND(p_faces.is_empty());
	ERR_FAIL_COND(p_faces.size() % 3 != 0);
	int face_count = p_faces.size() / 3;
	int current_vertex_count = vertices.size() / 3;

	for (int j = 0; j < face_count; j++) {
		_add_vertex(p_xform.xform(p_faces[j * 3 + 0]));
		_add_vertex(p_xform.xform(p_faces[j * 3 + 1]));
		_add_vertex(p_xform.xform(p_faces[j * 3 + 2]));

		indices.push_back(current_vertex_count + (j * 3 + 0));
		indices.push_back(current_vertex_count + (j * 3 + 2));
		indices.push_back(current_vertex_count + (j * 3 + 1));
	}
}

void NavigationMeshSourceGeometryData3D::add_mesh(
	const Ref<Mesh>& p_mesh, const Transform3D& p_xform)
{
	ERR_FAIL_COND(p_mesh.is_null());

#ifdef DEBUG_ENABLED
	if (!Engine::is_editor_hint()) {
		WARN_PRINT_ONCE(
			"Source geometry parsing for navigation mesh baking had to parse Renderer meshes at runtime.\n\
		This poses a significant performance issues as visual meshes store geometry data on the GPU and transferring this data back to the CPU blocks the rendering.\n\
		For runtime (re)baking navigation meshes use and parse collision shapes as source geometry or create geometry data procedurally in scripts.");
	}
#endif

	_add_mesh(p_mesh, root_node_transform * p_xform);
}

void NavigationMeshSourceGeometryData3D::add_faces(
	const PackedVector3Array& p_faces, const Transform3D& p_xform)
{
	ERR_FAIL_COND(p_faces.size() % 3 != 0);
	RWLockWrite write_lock(geometry_rwlock);
	_add_faces(p_faces, root_node_transform * p_xform);
	bounds_dirty = true;
}

void NavigationMeshSourceGeometryData3D::merge(
	const Ref<NavigationMeshSourceGeometryData3D>& p_other_geometry)
{
	ERR_FAIL_COND(p_other_geometry.is_null());

	Vector<float> other_vertices;
	Vector<int> other_indices;
	Vector<ProjectedObstruction> other_projected_obstructions;

	p_other_geometry->get_data(other_vertices, other_indices, other_projected_obstructions);

	RWLockWrite write_lock(geometry_rwlock);
	const int64_t number_of_vertices_before_merge = vertices.size();
	const int64_t number_of_indices_before_merge = indices.size();

	vertices.append_array(other_vertices);
	indices.append_array(other_indices);

	for (int64_t i = number_of_indices_before_merge; i < indices.size(); i++) {
		indices.set(i, indices[i] + number_of_vertices_before_merge / 3);
	}

	_projected_obstructions.append_array(other_projected_obstructions);
	bounds_dirty = true;
}

void NavigationMeshSourceGeometryData3D::add_projected_obstruction(
	const Vector<Vector3>& p_vertices, float p_elevation, float p_height, bool p_carve)
{
	ERR_FAIL_COND(p_vertices.size() < 3);
	ERR_FAIL_COND(p_height < 0.0);

	ProjectedObstruction projected_obstruction;
	projected_obstruction.first.first.resize(p_vertices.size() * 3);
	projected_obstruction.second.first = p_elevation;
	projected_obstruction.second.second = p_height;
	projected_obstruction.first.second = p_carve;

	float* obstruction_vertices_ptrw = projected_obstruction.first.first.ptrw();

	int vertex_index = 0;
	for (const Vector3& vertex : p_vertices) {
		obstruction_vertices_ptrw[vertex_index++] = vertex.x;
		obstruction_vertices_ptrw[vertex_index++] = vertex.y;
		obstruction_vertices_ptrw[vertex_index++] = vertex.z;
	}

	RWLockWrite write_lock(geometry_rwlock);
	_projected_obstructions.push_back(projected_obstruction);
	bounds_dirty = true;
}

Vector<NavigationMeshSourceGeometryData3D::ProjectedObstruction>
NavigationMeshSourceGeometryData3D::_get_projected_obstructions() const
{
	RWLockRead read_lock(geometry_rwlock);
	return _projected_obstructions;
}

void NavigationMeshSourceGeometryData3D::set_data(const Vector<float>& p_vertices,
	const Vector<int>& p_indices, Vector<ProjectedObstruction>& p_projected_obstructions)
{
	RWLockWrite write_lock(geometry_rwlock);
	vertices = p_vertices;
	indices = p_indices;
	_projected_obstructions = p_projected_obstructions;
	bounds_dirty = true;
}

void NavigationMeshSourceGeometryData3D::get_data(Vector<float>& r_vertices, Vector<int>& r_indices,
	Vector<ProjectedObstruction>& r_projected_obstructions)
{
	RWLockRead read_lock(geometry_rwlock);
	r_vertices = vertices;
	r_indices = indices;
	r_projected_obstructions = _projected_obstructions;
}

AABB NavigationMeshSourceGeometryData3D::get_bounds()
{
	geometry_rwlock.read_lock();

	if (bounds_dirty) {
		geometry_rwlock.read_unlock();
		RWLockWrite write_lock(geometry_rwlock);

		bounds_dirty = false;
		bounds = AABB();
		bool first_vertex = true;

		for (int i = 0; i < vertices.size() / 3; i++) {
			const Vector3 vertex =
				Vector3(vertices[i * 3], vertices[i * 3 + 1], vertices[i * 3 + 2]);
			if (first_vertex) {
				first_vertex = false;
				bounds.position = vertex;
			}
			else {
				bounds.expand_to(vertex);
			}
		}
		for (const ProjectedObstruction& projected_obstruction : _projected_obstructions) {
			for (int i = 0; i < projected_obstruction.first.first.size() / 3; i++) {
				const Vector3 vertex = Vector3(projected_obstruction.first.first[i * 3],
					projected_obstruction.first.first[i * 3 + 1],
					projected_obstruction.first.first[i * 3 + 2]);
				if (first_vertex) {
					first_vertex = false;
					bounds.position = vertex;
				}
				else {
					bounds.expand_to(vertex);
				}
			}
		}
	}
	else {
		geometry_rwlock.read_unlock();
	}

	RWLockRead read_lock(geometry_rwlock);
	return bounds;
}

void NavigationMeshSourceGeometryData3D::_add_mesh(Ref<Mesh> const&, Transform3D const&) {}
#endif // !defined(_3D_DISABLED) && !defined(NAVIGATION_3D_DISABLED)
