/**************************************************************************/
/*  physics_navigation_servers.cc                                         */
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

#include "servers/display/display_server.hh"

#include "servers/display/display_server.hh"

#include "servers/display/display_server.hh"

#include "core/version_generated.gen.h"

#ifdef MODULE_JOLT_PHYSICS_ENABLED
#include "servers/display/display_server.hh"
#endif

void PhysicsServer3D::initialize(bool p_on_separate_thread)
{
#ifdef MODULE_JOLT_PHYSICS_ENABLED
	if (is_initialized()) {
		return;
	}
	jolt_initialize();
	server = memnew(JoltPhysicsServer3D(p_on_separate_thread));
	server->init();
#endif
}

void PhysicsServer3D::finalize()
{
#ifdef MODULE_JOLT_PHYSICS_ENABLED
	if (server) {
		server->finish();
		memdelete(server);
		server = nullptr;
	}
	jolt_deinitialize();
#endif
}

#ifdef MODULE_JOLT_PHYSICS_ENABLED

void PhysicsServer3D::soft_body_update_rendering_server(RID p_body, PhysicsServer3DRenderingServerHandler* rp_rendering_server_handler)
{
	ERR_FAIL_COND(!is_initialized());
	server->soft_body_update_rendering_server(p_body, rp_rendering_server_handler);
}

RID PhysicsServer3D::shape_create(PS3DE::ShapeType p_shape)
{
	ERR_FAIL_COND_V(!is_initialized(), RID());
	return server->shape_create(p_shape);
}

RID PhysicsServer3D::world_boundary_shape_create()
{
	ERR_FAIL_COND_V(!is_initialized(), RID());
	return server->world_boundary_shape_create();
}

RID PhysicsServer3D::separation_ray_shape_create()
{
	ERR_FAIL_COND_V(!is_initialized(), RID());
	return server->separation_ray_shape_create();
}

RID PhysicsServer3D::sphere_shape_create()
{
	ERR_FAIL_COND_V(!is_initialized(), RID());
	return server->sphere_shape_create();
}

RID PhysicsServer3D::box_shape_create()
{
	ERR_FAIL_COND_V(!is_initialized(), RID());
	return server->box_shape_create();
}

RID PhysicsServer3D::capsule_shape_create()
{
	ERR_FAIL_COND_V(!is_initialized(), RID());
	return server->capsule_shape_create();
}

RID PhysicsServer3D::cylinder_shape_create()
{
	ERR_FAIL_COND_V(!is_initialized(), RID());
	return server->cylinder_shape_create();
}

RID PhysicsServer3D::convex_polygon_shape_create()
{
	ERR_FAIL_COND_V(!is_initialized(), RID());
	return server->convex_polygon_shape_create();
}

RID PhysicsServer3D::concave_polygon_shape_create()
{
	ERR_FAIL_COND_V(!is_initialized(), RID());
	return server->concave_polygon_shape_create();
}

RID PhysicsServer3D::heightmap_shape_create()
{
	ERR_FAIL_COND_V(!is_initialized(), RID());
	return server->heightmap_shape_create();
}

RID PhysicsServer3D::custom_shape_create()
{
	ERR_FAIL_COND_V(!is_initialized(), RID());
	return server->custom_shape_create();
}

void PhysicsServer3D::shape_set_custom_solver_bias(RID p_shape, real_t p_bias)
{
	ERR_FAIL_COND(!is_initialized());
	server->shape_set_custom_solver_bias(p_shape, p_bias);
}

PS3DE::ShapeType PhysicsServer3D::shape_get_type(RID p_shape)
{
	ERR_FAIL_COND_V(!is_initialized(), PS3DE::ShapeType());
	return server->shape_get_type(p_shape);
}

void PhysicsServer3D::shape_set_margin(RID p_shape, real_t p_margin)
{
	ERR_FAIL_COND(!is_initialized());
	server->shape_set_margin(p_shape, p_margin);
}

real_t PhysicsServer3D::shape_get_margin(RID p_shape)
{
	ERR_FAIL_COND_V(!is_initialized(), 0);
	return server->shape_get_margin(p_shape);
}

real_t PhysicsServer3D::shape_get_custom_solver_bias(RID p_shape)
{
	ERR_FAIL_COND_V(!is_initialized(), 0);
	return server->shape_get_custom_solver_bias(p_shape);
}

RID PhysicsServer3D::space_create()
{
	ERR_FAIL_COND_V(!is_initialized(), RID());
	return server->space_create();
}

void PhysicsServer3D::space_set_active(RID p_space, bool p_active)
{
	ERR_FAIL_COND(!is_initialized());
	server->space_set_active(p_space, p_active);
}

bool PhysicsServer3D::space_is_active(RID p_space)
{
	ERR_FAIL_COND_V(!is_initialized(), false);
	return server->space_is_active(p_space);
}

void PhysicsServer3D::space_set_param(RID p_space, PS3DE::SpaceParameter p_param, real_t p_value)
{
	ERR_FAIL_COND(!is_initialized());
	server->space_set_param(p_space, p_param, p_value);
}

real_t PhysicsServer3D::space_get_param(RID p_space, PS3DE::SpaceParameter p_param)
{
	ERR_FAIL_COND_V(!is_initialized(), 0);
	return server->space_get_param(p_space, p_param);
}

PhysicsDirectSpaceState3D* PhysicsServer3D::space_get_direct_state(RID p_space)
{
	ERR_FAIL_COND_V(!is_initialized(), nullptr);
	return server->space_get_direct_state(p_space);
}

void PhysicsServer3D::space_set_debug_contacts(RID p_space, int p_max_contacts)
{
	ERR_FAIL_COND(!is_initialized());
	server->space_set_debug_contacts(p_space, p_max_contacts);
}

Vector<Vector3> PhysicsServer3D::space_get_contacts(RID p_space)
{
	ERR_FAIL_COND_V(!is_initialized(), Vector<Vector3>());
	return server->space_get_contacts(p_space);
}

int PhysicsServer3D::space_get_contact_count(RID p_space)
{
	ERR_FAIL_COND_V(!is_initialized(), 0);
	return server->space_get_contact_count(p_space);
}

RID PhysicsServer3D::area_create()
{
	ERR_FAIL_COND_V(!is_initialized(), RID());
	return server->area_create();
}

void PhysicsServer3D::area_set_space(RID p_area, RID p_space)
{
	ERR_FAIL_COND(!is_initialized());
	server->area_set_space(p_area, p_space);
}

RID PhysicsServer3D::area_get_space(RID p_area)
{
	ERR_FAIL_COND_V(!is_initialized(), RID());
	return server->area_get_space(p_area);
}

void PhysicsServer3D::area_add_shape(RID p_area, RID p_shape, const Transform3D& p_transform, bool p_disabled)
{
	ERR_FAIL_COND(!is_initialized());
	server->area_add_shape(p_area, p_shape, p_transform, p_disabled);
}

void PhysicsServer3D::area_set_shape(RID p_area, int p_shape_idx, RID p_shape)
{
	ERR_FAIL_COND(!is_initialized());
	server->area_set_shape(p_area, p_shape_idx, p_shape);
}

void PhysicsServer3D::area_set_shape_transform(RID p_area, int p_shape_idx, const Transform3D& p_transform)
{
	ERR_FAIL_COND(!is_initialized());
	server->area_set_shape_transform(p_area, p_shape_idx, p_transform);
}

int PhysicsServer3D::area_get_shape_count(RID p_area)
{
	ERR_FAIL_COND_V(!is_initialized(), 0);
	return server->area_get_shape_count(p_area);
}

RID PhysicsServer3D::area_get_shape(RID p_area, int p_shape_idx)
{
	ERR_FAIL_COND_V(!is_initialized(), RID());
	return server->area_get_shape(p_area, p_shape_idx);
}

Transform3D PhysicsServer3D::area_get_shape_transform(RID p_area, int p_shape_idx)
{
	ERR_FAIL_COND_V(!is_initialized(), Transform3D());
	return server->area_get_shape_transform(p_area, p_shape_idx);
}

void PhysicsServer3D::area_remove_shape(RID p_area, int p_shape_idx)
{
	ERR_FAIL_COND(!is_initialized());
	server->area_remove_shape(p_area, p_shape_idx);
}

void PhysicsServer3D::area_clear_shapes(RID p_area)
{
	ERR_FAIL_COND(!is_initialized());
	server->area_clear_shapes(p_area);
}

void PhysicsServer3D::area_set_shape_disabled(RID p_area, int p_shape_idx, bool p_disabled)
{
	ERR_FAIL_COND(!is_initialized());
	server->area_set_shape_disabled(p_area, p_shape_idx, p_disabled);
}

void PhysicsServer3D::area_set_transform(RID p_area, const Transform3D& p_transform)
{
	ERR_FAIL_COND(!is_initialized());
	server->area_set_transform(p_area, p_transform);
}

Transform3D PhysicsServer3D::area_get_transform(RID p_area)
{
	ERR_FAIL_COND_V(!is_initialized(), Transform3D());
	return server->area_get_transform(p_area);
}

void PhysicsServer3D::area_set_collision_layer(RID p_area, uint32_t p_layer)
{
	ERR_FAIL_COND(!is_initialized());
	server->area_set_collision_layer(p_area, p_layer);
}

uint32_t PhysicsServer3D::area_get_collision_layer(RID p_area)
{
	ERR_FAIL_COND_V(!is_initialized(), 0);
	return server->area_get_collision_layer(p_area);
}

void PhysicsServer3D::area_set_collision_mask(RID p_area, uint32_t p_mask)
{
	ERR_FAIL_COND(!is_initialized());
	server->area_set_collision_mask(p_area, p_mask);
}

uint32_t PhysicsServer3D::area_get_collision_mask(RID p_area)
{
	ERR_FAIL_COND_V(!is_initialized(), 0);
	return server->area_get_collision_mask(p_area);
}

void PhysicsServer3D::area_set_monitorable(RID p_area, bool p_monitorable)
{
	ERR_FAIL_COND(!is_initialized());
	server->area_set_monitorable(p_area, p_monitorable);
}

void PhysicsServer3D::area_set_ray_pickable(RID p_area, bool p_enable)
{
	ERR_FAIL_COND(!is_initialized());
	server->area_set_ray_pickable(p_area, p_enable);
}

RID PhysicsServer3D::body_create()
{
	ERR_FAIL_COND_V(!is_initialized(), RID());
	return server->body_create();
}

void PhysicsServer3D::body_set_space(RID p_body, RID p_space)
{
	ERR_FAIL_COND(!is_initialized());
	server->body_set_space(p_body, p_space);
}

RID PhysicsServer3D::body_get_space(RID p_body)
{
	ERR_FAIL_COND_V(!is_initialized(), RID());
	return server->body_get_space(p_body);
}

void PhysicsServer3D::body_set_mode(RID p_body, PS3DE::BodyMode p_mode)
{
	ERR_FAIL_COND(!is_initialized());
	server->body_set_mode(p_body, p_mode);
}

PS3DE::BodyMode PhysicsServer3D::body_get_mode(RID p_body)
{
	ERR_FAIL_COND_V(!is_initialized(), PS3DE::BodyMode());
	return server->body_get_mode(p_body);
}

void PhysicsServer3D::body_add_shape(RID p_body, RID p_shape, const Transform3D& p_transform, bool p_disabled)
{
	ERR_FAIL_COND(!is_initialized());
	server->body_add_shape(p_body, p_shape, p_transform, p_disabled);
}

void PhysicsServer3D::body_set_shape(RID p_body, int p_shape_idx, RID p_shape)
{
	ERR_FAIL_COND(!is_initialized());
	server->body_set_shape(p_body, p_shape_idx, p_shape);
}

void PhysicsServer3D::body_set_shape_transform(RID p_body, int p_shape_idx, const Transform3D& p_transform)
{
	ERR_FAIL_COND(!is_initialized());
	server->body_set_shape_transform(p_body, p_shape_idx, p_transform);
}

int PhysicsServer3D::body_get_shape_count(RID p_body)
{
	ERR_FAIL_COND_V(!is_initialized(), 0);
	return server->body_get_shape_count(p_body);
}

RID PhysicsServer3D::body_get_shape(RID p_body, int p_shape_idx)
{
	ERR_FAIL_COND_V(!is_initialized(), RID());
	return server->body_get_shape(p_body, p_shape_idx);
}

Transform3D PhysicsServer3D::body_get_shape_transform(RID p_body, int p_shape_idx)
{
	ERR_FAIL_COND_V(!is_initialized(), Transform3D());
	return server->body_get_shape_transform(p_body, p_shape_idx);
}

void PhysicsServer3D::body_remove_shape(RID p_body, int p_shape_idx)
{
	ERR_FAIL_COND(!is_initialized());
	server->body_remove_shape(p_body, p_shape_idx);
}

void PhysicsServer3D::body_clear_shapes(RID p_body)
{
	ERR_FAIL_COND(!is_initialized());
	server->body_clear_shapes(p_body);
}

void PhysicsServer3D::body_set_shape_disabled(RID p_body, int p_shape_idx, bool p_disabled)
{
	ERR_FAIL_COND(!is_initialized());
	server->body_set_shape_disabled(p_body, p_shape_idx, p_disabled);
}

void PhysicsServer3D::body_set_enable_continuous_collision_detection(RID p_body, bool p_enable)
{
	ERR_FAIL_COND(!is_initialized());
	server->body_set_enable_continuous_collision_detection(p_body, p_enable);
}

bool PhysicsServer3D::body_is_continuous_collision_detection_enabled(RID p_body)
{
	ERR_FAIL_COND_V(!is_initialized(), false);
	return server->body_is_continuous_collision_detection_enabled(p_body);
}

void PhysicsServer3D::body_set_collision_layer(RID p_body, uint32_t p_layer)
{
	ERR_FAIL_COND(!is_initialized());
	server->body_set_collision_layer(p_body, p_layer);
}

uint32_t PhysicsServer3D::body_get_collision_layer(RID p_body)
{
	ERR_FAIL_COND_V(!is_initialized(), 0);
	return server->body_get_collision_layer(p_body);
}

void PhysicsServer3D::body_set_collision_mask(RID p_body, uint32_t p_mask)
{
	ERR_FAIL_COND(!is_initialized());
	server->body_set_collision_mask(p_body, p_mask);
}

uint32_t PhysicsServer3D::body_get_collision_mask(RID p_body)
{
	ERR_FAIL_COND_V(!is_initialized(), 0);
	return server->body_get_collision_mask(p_body);
}

void PhysicsServer3D::body_set_collision_priority(RID p_body, real_t p_priority)
{
	ERR_FAIL_COND(!is_initialized());
	server->body_set_collision_priority(p_body, p_priority);
}

real_t PhysicsServer3D::body_get_collision_priority(RID p_body)
{
	ERR_FAIL_COND_V(!is_initialized(), 0);
	return server->body_get_collision_priority(p_body);
}

void PhysicsServer3D::body_set_user_flags(RID p_body, uint32_t p_flags)
{
	ERR_FAIL_COND(!is_initialized());
	server->body_set_user_flags(p_body, p_flags);
}

uint32_t PhysicsServer3D::body_get_user_flags(RID p_body)
{
	ERR_FAIL_COND_V(!is_initialized(), 0);
	return server->body_get_user_flags(p_body);
}

void PhysicsServer3D::body_reset_mass_properties(RID p_body)
{
	ERR_FAIL_COND(!is_initialized());
	server->body_reset_mass_properties(p_body);
}

void PhysicsServer3D::body_apply_central_impulse(RID p_body, const Vector3& p_impulse)
{
	ERR_FAIL_COND(!is_initialized());
	server->body_apply_central_impulse(p_body, p_impulse);
}

void PhysicsServer3D::body_apply_impulse(RID p_body, const Vector3& p_impulse, const Vector3& p_position)
{
	ERR_FAIL_COND(!is_initialized());
	server->body_apply_impulse(p_body, p_impulse, p_position);
}

void PhysicsServer3D::body_apply_torque_impulse(RID p_body, const Vector3& p_impulse)
{
	ERR_FAIL_COND(!is_initialized());
	server->body_apply_torque_impulse(p_body, p_impulse);
}

void PhysicsServer3D::body_apply_central_force(RID p_body, const Vector3& p_force)
{
	ERR_FAIL_COND(!is_initialized());
	server->body_apply_central_force(p_body, p_force);
}

void PhysicsServer3D::body_apply_force(RID p_body, const Vector3& p_force, const Vector3& p_position)
{
	ERR_FAIL_COND(!is_initialized());
	server->body_apply_force(p_body, p_force, p_position);
}

void PhysicsServer3D::body_apply_torque(RID p_body, const Vector3& p_torque)
{
	ERR_FAIL_COND(!is_initialized());
	server->body_apply_torque(p_body, p_torque);
}

void PhysicsServer3D::body_add_constant_central_force(RID p_body, const Vector3& p_force)
{
	ERR_FAIL_COND(!is_initialized());
	server->body_add_constant_central_force(p_body, p_force);
}

void PhysicsServer3D::body_add_constant_force(RID p_body, const Vector3& p_force, const Vector3& p_position)
{
	ERR_FAIL_COND(!is_initialized());
	server->body_add_constant_force(p_body, p_force, p_position);
}

void PhysicsServer3D::body_add_constant_torque(RID p_body, const Vector3& p_torque)
{
	ERR_FAIL_COND(!is_initialized());
	server->body_add_constant_torque(p_body, p_torque);
}

void PhysicsServer3D::body_set_constant_force(RID p_body, const Vector3& p_force)
{
	ERR_FAIL_COND(!is_initialized());
	server->body_set_constant_force(p_body, p_force);
}

Vector3 PhysicsServer3D::body_get_constant_force(RID p_body)
{
	ERR_FAIL_COND_V(!is_initialized(), Vector3());
	return server->body_get_constant_force(p_body);
}

void PhysicsServer3D::body_set_constant_torque(RID p_body, const Vector3& p_torque)
{
	ERR_FAIL_COND(!is_initialized());
	server->body_set_constant_torque(p_body, p_torque);
}

Vector3 PhysicsServer3D::body_get_constant_torque(RID p_body)
{
	ERR_FAIL_COND_V(!is_initialized(), Vector3());
	return server->body_get_constant_torque(p_body);
}

void PhysicsServer3D::body_set_axis_velocity(RID p_body, const Vector3& p_axis_velocity)
{
	ERR_FAIL_COND(!is_initialized());
	server->body_set_axis_velocity(p_body, p_axis_velocity);
}

void PhysicsServer3D::body_set_axis_lock(RID p_body, PS3DE::BodyAxis p_axis, bool p_lock)
{
	ERR_FAIL_COND(!is_initialized());
	server->body_set_axis_lock(p_body, p_axis, p_lock);
}

bool PhysicsServer3D::body_is_axis_locked(RID p_body, PS3DE::BodyAxis p_axis)
{
	ERR_FAIL_COND_V(!is_initialized(), false);
	return server->body_is_axis_locked(p_body, p_axis);
}

void PhysicsServer3D::body_add_collision_exception(RID p_body, RID p_body_b)
{
	ERR_FAIL_COND(!is_initialized());
	server->body_add_collision_exception(p_body, p_body_b);
}

void PhysicsServer3D::body_remove_collision_exception(RID p_body, RID p_body_b)
{
	ERR_FAIL_COND(!is_initialized());
	server->body_remove_collision_exception(p_body, p_body_b);
}

void PhysicsServer3D::body_get_collision_exceptions(RID p_body, List<RID>* p_exceptions)
{
	ERR_FAIL_COND(!is_initialized());
	server->body_get_collision_exceptions(p_body, p_exceptions);
}

void PhysicsServer3D::body_set_max_contacts_reported(RID p_body, int p_contacts)
{
	ERR_FAIL_COND(!is_initialized());
	server->body_set_max_contacts_reported(p_body, p_contacts);
}

int PhysicsServer3D::body_get_max_contacts_reported(RID p_body)
{
	ERR_FAIL_COND_V(!is_initialized(), 0);
	return server->body_get_max_contacts_reported(p_body);
}

void PhysicsServer3D::body_set_contacts_reported_depth_threshold(RID p_body, real_t p_threshold)
{
	ERR_FAIL_COND(!is_initialized());
	server->body_set_contacts_reported_depth_threshold(p_body, p_threshold);
}

real_t PhysicsServer3D::body_get_contacts_reported_depth_threshold(RID p_body)
{
	ERR_FAIL_COND_V(!is_initialized(), 0);
	return server->body_get_contacts_reported_depth_threshold(p_body);
}

void PhysicsServer3D::body_set_omit_force_integration(RID p_body, bool p_omit)
{
	ERR_FAIL_COND(!is_initialized());
	server->body_set_omit_force_integration(p_body, p_omit);
}

bool PhysicsServer3D::body_is_omitting_force_integration(RID p_body)
{
	ERR_FAIL_COND_V(!is_initialized(), false);
	return server->body_is_omitting_force_integration(p_body);
}

void PhysicsServer3D::body_set_ray_pickable(RID p_body, bool p_enable)
{
	ERR_FAIL_COND(!is_initialized());
	server->body_set_ray_pickable(p_body, p_enable);
}

PhysicsDirectBodyState3D* PhysicsServer3D::body_get_direct_state(RID p_body)
{
	ERR_FAIL_COND_V(!is_initialized(), nullptr);
	return server->body_get_direct_state(p_body);
}

bool PhysicsServer3D::body_test_motion(RID p_body, const PS3DT::MotionParameters& p_parameters, PS3DT::MotionResult* r_result)
{
	ERR_FAIL_COND_V(!is_initialized(), false);
	return server->body_test_motion(p_body, p_parameters, r_result);
}

RID PhysicsServer3D::soft_body_create()
{
	ERR_FAIL_COND_V(!is_initialized(), RID());
	return server->soft_body_create();
}

void PhysicsServer3D::soft_body_set_space(RID p_body, RID p_space)
{
	ERR_FAIL_COND(!is_initialized());
	server->soft_body_set_space(p_body, p_space);
}

RID PhysicsServer3D::soft_body_get_space(RID p_body)
{
	ERR_FAIL_COND_V(!is_initialized(), RID());
	return server->soft_body_get_space(p_body);
}

void PhysicsServer3D::soft_body_set_mesh(RID p_body, RID p_mesh)
{
	ERR_FAIL_COND(!is_initialized());
	server->soft_body_set_mesh(p_body, p_mesh);
}

AABB PhysicsServer3D::soft_body_get_bounds(RID p_body)
{
	ERR_FAIL_COND_V(!is_initialized(), AABB());
	return server->soft_body_get_bounds(p_body);
}

void PhysicsServer3D::soft_body_set_collision_layer(RID p_body, uint32_t p_layer)
{
	ERR_FAIL_COND(!is_initialized());
	server->soft_body_set_collision_layer(p_body, p_layer);
}

uint32_t PhysicsServer3D::soft_body_get_collision_layer(RID p_body)
{
	ERR_FAIL_COND_V(!is_initialized(), 0);
	return server->soft_body_get_collision_layer(p_body);
}

void PhysicsServer3D::soft_body_set_collision_mask(RID p_body, uint32_t p_mask)
{
	ERR_FAIL_COND(!is_initialized());
	server->soft_body_set_collision_mask(p_body, p_mask);
}

uint32_t PhysicsServer3D::soft_body_get_collision_mask(RID p_body)
{
	ERR_FAIL_COND_V(!is_initialized(), 0);
	return server->soft_body_get_collision_mask(p_body);
}

void PhysicsServer3D::soft_body_add_collision_exception(RID p_body, RID p_body_b)
{
	ERR_FAIL_COND(!is_initialized());
	server->soft_body_add_collision_exception(p_body, p_body_b);
}

void PhysicsServer3D::soft_body_remove_collision_exception(RID p_body, RID p_body_b)
{
	ERR_FAIL_COND(!is_initialized());
	server->soft_body_remove_collision_exception(p_body, p_body_b);
}

void PhysicsServer3D::soft_body_get_collision_exceptions(RID p_body, List<RID>* p_exceptions)
{
	ERR_FAIL_COND(!is_initialized());
	server->soft_body_get_collision_exceptions(p_body, p_exceptions);
}

void PhysicsServer3D::soft_body_set_transform(RID p_body, const Transform3D& p_transform)
{
	ERR_FAIL_COND(!is_initialized());
	server->soft_body_set_transform(p_body, p_transform);
}

void PhysicsServer3D::soft_body_set_ray_pickable(RID p_body, bool p_enable)
{
	ERR_FAIL_COND(!is_initialized());
	server->soft_body_set_ray_pickable(p_body, p_enable);
}

void PhysicsServer3D::soft_body_set_simulation_precision(RID p_body, int p_simulation_precision)
{
	ERR_FAIL_COND(!is_initialized());
	server->soft_body_set_simulation_precision(p_body, p_simulation_precision);
}

int PhysicsServer3D::soft_body_get_simulation_precision(RID p_body)
{
	ERR_FAIL_COND_V(!is_initialized(), 0);
	return server->soft_body_get_simulation_precision(p_body);
}

void PhysicsServer3D::soft_body_set_total_mass(RID p_body, real_t p_total_mass)
{
	ERR_FAIL_COND(!is_initialized());
	server->soft_body_set_total_mass(p_body, p_total_mass);
}

real_t PhysicsServer3D::soft_body_get_total_mass(RID p_body)
{
	ERR_FAIL_COND_V(!is_initialized(), 0);
	return server->soft_body_get_total_mass(p_body);
}

void PhysicsServer3D::soft_body_set_linear_stiffness(RID p_body, real_t p_stiffness)
{
	ERR_FAIL_COND(!is_initialized());
	server->soft_body_set_linear_stiffness(p_body, p_stiffness);
}

real_t PhysicsServer3D::soft_body_get_linear_stiffness(RID p_body)
{
	ERR_FAIL_COND_V(!is_initialized(), 0);
	return server->soft_body_get_linear_stiffness(p_body);
}

void PhysicsServer3D::soft_body_set_shrinking_factor(RID p_body, real_t p_shrinking_factor)
{
	ERR_FAIL_COND(!is_initialized());
	server->soft_body_set_shrinking_factor(p_body, p_shrinking_factor);
}

real_t PhysicsServer3D::soft_body_get_shrinking_factor(RID p_body)
{
	ERR_FAIL_COND_V(!is_initialized(), 0);
	return server->soft_body_get_shrinking_factor(p_body);
}

void PhysicsServer3D::soft_body_set_pressure_coefficient(RID p_body, real_t p_pressure_coefficient)
{
	ERR_FAIL_COND(!is_initialized());
	server->soft_body_set_pressure_coefficient(p_body, p_pressure_coefficient);
}

real_t PhysicsServer3D::soft_body_get_pressure_coefficient(RID p_body)
{
	ERR_FAIL_COND_V(!is_initialized(), 0);
	return server->soft_body_get_pressure_coefficient(p_body);
}

void PhysicsServer3D::soft_body_set_damping_coefficient(RID p_body, real_t p_damping_coefficient)
{
	ERR_FAIL_COND(!is_initialized());
	server->soft_body_set_damping_coefficient(p_body, p_damping_coefficient);
}

real_t PhysicsServer3D::soft_body_get_damping_coefficient(RID p_body)
{
	ERR_FAIL_COND_V(!is_initialized(), 0);
	return server->soft_body_get_damping_coefficient(p_body);
}

void PhysicsServer3D::soft_body_set_drag_coefficient(RID p_body, real_t p_drag_coefficient)
{
	ERR_FAIL_COND(!is_initialized());
	server->soft_body_set_drag_coefficient(p_body, p_drag_coefficient);
}

real_t PhysicsServer3D::soft_body_get_drag_coefficient(RID p_body)
{
	ERR_FAIL_COND_V(!is_initialized(), 0);
	return server->soft_body_get_drag_coefficient(p_body);
}

void PhysicsServer3D::soft_body_move_point(RID p_body, int p_point_index, const Vector3& p_global_position)
{
	ERR_FAIL_COND(!is_initialized());
	server->soft_body_move_point(p_body, p_point_index, p_global_position);
}

Vector3 PhysicsServer3D::soft_body_get_point_global_position(RID p_body, int p_point_index)
{
	ERR_FAIL_COND_V(!is_initialized(), Vector3());
	return server->soft_body_get_point_global_position(p_body, p_point_index);
}

void PhysicsServer3D::soft_body_apply_point_impulse(RID p_body, int p_point_index, const Vector3& p_impulse)
{
	ERR_FAIL_COND(!is_initialized());
	server->soft_body_apply_point_impulse(p_body, p_point_index, p_impulse);
}

void PhysicsServer3D::soft_body_apply_point_force(RID p_body, int p_point_index, const Vector3& p_force)
{
	ERR_FAIL_COND(!is_initialized());
	server->soft_body_apply_point_force(p_body, p_point_index, p_force);
}

void PhysicsServer3D::soft_body_apply_central_impulse(RID p_body, const Vector3& p_impulse)
{
	ERR_FAIL_COND(!is_initialized());
	server->soft_body_apply_central_impulse(p_body, p_impulse);
}

void PhysicsServer3D::soft_body_apply_central_force(RID p_body, const Vector3& p_force)
{
	ERR_FAIL_COND(!is_initialized());
	server->soft_body_apply_central_force(p_body, p_force);
}

void PhysicsServer3D::soft_body_remove_all_pinned_points(RID p_body)
{
	ERR_FAIL_COND(!is_initialized());
	server->soft_body_remove_all_pinned_points(p_body);
}

void PhysicsServer3D::soft_body_pin_point(RID p_body, int p_point_index, bool p_pin)
{
	ERR_FAIL_COND(!is_initialized());
	server->soft_body_pin_point(p_body, p_point_index, p_pin);
}

bool PhysicsServer3D::soft_body_is_point_pinned(RID p_body, int p_point_index)
{
	ERR_FAIL_COND_V(!is_initialized(), false);
	return server->soft_body_is_point_pinned(p_body, p_point_index);
}

RID PhysicsServer3D::joint_create()
{
	ERR_FAIL_COND_V(!is_initialized(), RID());
	return server->joint_create();
}

void PhysicsServer3D::joint_clear(RID p_joint)
{
	ERR_FAIL_COND(!is_initialized());
	server->joint_clear(p_joint);
}

PS3DE::JointType PhysicsServer3D::joint_get_type(RID p_joint)
{
	ERR_FAIL_COND_V(!is_initialized(), PS3DE::JointType());
	return server->joint_get_type(p_joint);
}

void PhysicsServer3D::joint_set_solver_priority(RID p_joint, int p_priority)
{
	ERR_FAIL_COND(!is_initialized());
	server->joint_set_solver_priority(p_joint, p_priority);
}

int PhysicsServer3D::joint_get_solver_priority(RID p_joint)
{
	ERR_FAIL_COND_V(!is_initialized(), 0);
	return server->joint_get_solver_priority(p_joint);
}

void PhysicsServer3D::joint_disable_collisions_between_bodies(RID p_joint, bool p_disable)
{
	ERR_FAIL_COND(!is_initialized());
	server->joint_disable_collisions_between_bodies(p_joint, p_disable);
}

bool PhysicsServer3D::joint_is_disabled_collisions_between_bodies(RID p_joint)
{
	ERR_FAIL_COND_V(!is_initialized(), false);
	return server->joint_is_disabled_collisions_between_bodies(p_joint);
}

void PhysicsServer3D::joint_make_pin(RID p_joint, RID p_body_A, const Vector3& p_local_A, RID p_body_B, const Vector3& p_local_B)
{
	ERR_FAIL_COND(!is_initialized());
	server->joint_make_pin(p_joint, p_body_A, p_local_A, p_body_B, p_local_B);
}

void PhysicsServer3D::pin_joint_set_param(RID p_joint, PS3DE::PinJointParam p_param, real_t p_value)
{
	ERR_FAIL_COND(!is_initialized());
	server->pin_joint_set_param(p_joint, p_param, p_value);
}

real_t PhysicsServer3D::pin_joint_get_param(RID p_joint, PS3DE::PinJointParam p_param)
{
	ERR_FAIL_COND_V(!is_initialized(), 0);
	return server->pin_joint_get_param(p_joint, p_param);
}

void PhysicsServer3D::pin_joint_set_local_a(RID p_joint, const Vector3& p_A)
{
	ERR_FAIL_COND(!is_initialized());
	server->pin_joint_set_local_a(p_joint, p_A);
}

Vector3 PhysicsServer3D::pin_joint_get_local_a(RID p_joint)
{
	ERR_FAIL_COND_V(!is_initialized(), Vector3());
	return server->pin_joint_get_local_a(p_joint);
}

void PhysicsServer3D::pin_joint_set_local_b(RID p_joint, const Vector3& p_B)
{
	ERR_FAIL_COND(!is_initialized());
	server->pin_joint_set_local_b(p_joint, p_B);
}

Vector3 PhysicsServer3D::pin_joint_get_local_b(RID p_joint)
{
	ERR_FAIL_COND_V(!is_initialized(), Vector3());
	return server->pin_joint_get_local_b(p_joint);
}

void PhysicsServer3D::joint_make_hinge(RID p_joint, RID p_body_A, const Transform3D& p_hinge_A, RID p_body_B, const Transform3D& p_hinge_B)
{
	ERR_FAIL_COND(!is_initialized());
	server->joint_make_hinge(p_joint, p_body_A, p_hinge_A, p_body_B, p_hinge_B);
}

void PhysicsServer3D::joint_make_hinge_simple(RID p_joint, RID p_body_A, const Vector3& p_pivot_A, const Vector3& p_axis_A, RID p_body_B, const Vector3& p_pivot_B, const Vector3& p_axis_B)
{
	ERR_FAIL_COND(!is_initialized());
	server->joint_make_hinge_simple(p_joint, p_body_A, p_pivot_A, p_axis_A, p_body_B, p_pivot_B, p_axis_B);
}

void PhysicsServer3D::hinge_joint_set_param(RID p_joint, PS3DE::HingeJointParam p_param, real_t p_value)
{
	ERR_FAIL_COND(!is_initialized());
	server->hinge_joint_set_param(p_joint, p_param, p_value);
}

real_t PhysicsServer3D::hinge_joint_get_param(RID p_joint, PS3DE::HingeJointParam p_param)
{
	ERR_FAIL_COND_V(!is_initialized(), 0);
	return server->hinge_joint_get_param(p_joint, p_param);
}

void PhysicsServer3D::hinge_joint_set_flag(RID p_joint, PS3DE::HingeJointFlag p_flag, bool p_enabled)
{
	ERR_FAIL_COND(!is_initialized());
	server->hinge_joint_set_flag(p_joint, p_flag, p_enabled);
}

bool PhysicsServer3D::hinge_joint_get_flag(RID p_joint, PS3DE::HingeJointFlag p_flag)
{
	ERR_FAIL_COND_V(!is_initialized(), false);
	return server->hinge_joint_get_flag(p_joint, p_flag);
}

void PhysicsServer3D::joint_make_slider(RID p_joint, RID p_body_A, const Transform3D& p_local_frame_A, RID p_body_B, const Transform3D& p_local_frame_B)
{
	ERR_FAIL_COND(!is_initialized());
	server->joint_make_slider(p_joint, p_body_A, p_local_frame_A, p_body_B, p_local_frame_B);
}

void PhysicsServer3D::slider_joint_set_param(RID p_joint, PS3DE::SliderJointParam p_param, real_t p_value)
{
	ERR_FAIL_COND(!is_initialized());
	server->slider_joint_set_param(p_joint, p_param, p_value);
}

real_t PhysicsServer3D::slider_joint_get_param(RID p_joint, PS3DE::SliderJointParam p_param)
{
	ERR_FAIL_COND_V(!is_initialized(), 0);
	return server->slider_joint_get_param(p_joint, p_param);
}

void PhysicsServer3D::joint_make_cone_twist(RID p_joint, RID p_body_A, const Transform3D& p_local_frame_A, RID p_body_B, const Transform3D& p_local_frame_B)
{
	ERR_FAIL_COND(!is_initialized());
	server->joint_make_cone_twist(p_joint, p_body_A, p_local_frame_A, p_body_B, p_local_frame_B);
}

void PhysicsServer3D::cone_twist_joint_set_param(RID p_joint, PS3DE::ConeTwistJointParam p_param, real_t p_value)
{
	ERR_FAIL_COND(!is_initialized());
	server->cone_twist_joint_set_param(p_joint, p_param, p_value);
}

real_t PhysicsServer3D::cone_twist_joint_get_param(RID p_joint, PS3DE::ConeTwistJointParam p_param)
{
	ERR_FAIL_COND_V(!is_initialized(), 0);
	return server->cone_twist_joint_get_param(p_joint, p_param);
}

void PhysicsServer3D::joint_make_generic_6dof(RID p_joint, RID p_body_A, const Transform3D& p_local_frame_A, RID p_body_B, const Transform3D& p_local_frame_B)
{
	ERR_FAIL_COND(!is_initialized());
	server->joint_make_generic_6dof(p_joint, p_body_A, p_local_frame_A, p_body_B, p_local_frame_B);
}

void PhysicsServer3D::generic_6dof_joint_set_param(RID p_joint, Vector3::Axis p_arg1, PS3DE::G6DOFJointAxisParam p_param, real_t p_value)
{
	ERR_FAIL_COND(!is_initialized());
	server->generic_6dof_joint_set_param(p_joint, p_arg1, p_param, p_value);
}

real_t PhysicsServer3D::generic_6dof_joint_get_param(RID p_joint, Vector3::Axis p_arg1, PS3DE::G6DOFJointAxisParam p_param)
{
	ERR_FAIL_COND_V(!is_initialized(), 0);
	return server->generic_6dof_joint_get_param(p_joint, p_arg1, p_param);
}

void PhysicsServer3D::generic_6dof_joint_set_flag(RID p_joint, Vector3::Axis p_arg1, PS3DE::G6DOFJointAxisFlag p_flag, bool p_enable)
{
	ERR_FAIL_COND(!is_initialized());
	server->generic_6dof_joint_set_flag(p_joint, p_arg1, p_flag, p_enable);
}

bool PhysicsServer3D::generic_6dof_joint_get_flag(RID p_joint, Vector3::Axis p_arg1, PS3DE::G6DOFJointAxisFlag p_flag)
{
	ERR_FAIL_COND_V(!is_initialized(), false);
	return server->generic_6dof_joint_get_flag(p_joint, p_arg1, p_flag);
}

void PhysicsServer3D::generic_6dof_joint_set_angular_target_rotation(RID p_joint, const Quaternion& p_target_rotation)
{
	ERR_FAIL_COND(!is_initialized());
	server->generic_6dof_joint_set_angular_target_rotation(p_joint, p_target_rotation);
}

Quaternion PhysicsServer3D::generic_6dof_joint_get_angular_target_rotation(RID p_joint)
{
	ERR_FAIL_COND_V(!is_initialized(), Quaternion());
	return server->generic_6dof_joint_get_angular_target_rotation(p_joint);
}

void PhysicsServer3D::free_rid(RID p_rid)
{
	ERR_FAIL_COND(!is_initialized());
	server->free_rid(p_rid);
}

void PhysicsServer3D::set_active(bool p_active)
{
	ERR_FAIL_COND(!is_initialized());
	server->set_active(p_active);
}

void PhysicsServer3D::init()
{
	ERR_FAIL_COND(!is_initialized());
	server->init();
}

void PhysicsServer3D::step(real_t p_step)
{
	ERR_FAIL_COND(!is_initialized());
	server->step(p_step);
}

void PhysicsServer3D::sync()
{
	ERR_FAIL_COND(!is_initialized());
	server->sync();
}

void PhysicsServer3D::flush_queries()
{
	ERR_FAIL_COND(!is_initialized());
	server->flush_queries();
}

void PhysicsServer3D::end_sync()
{
	ERR_FAIL_COND(!is_initialized());
	server->end_sync();
}

void PhysicsServer3D::finish()
{
	ERR_FAIL_COND(!is_initialized());
	server->finish();
}

bool PhysicsServer3D::is_flushing_queries()
{
	ERR_FAIL_COND_V(!is_initialized(), false);
	return server->is_flushing_queries();
}

int PhysicsServer3D::get_process_info(PS3DE::ProcessInfo p_info)
{
	ERR_FAIL_COND_V(!is_initialized(), 0);
	return server->get_process_info(p_info);
}

#else // !MODULE_JOLT_PHYSICS_ENABLED

void PhysicsServer3D::soft_body_update_rendering_server(RID p_body, PhysicsServer3DRenderingServerHandler* rp_rendering_server_handler) {}
RID PhysicsServer3D::shape_create(PS3DE::ShapeType p_shape) { return RID(); }
RID PhysicsServer3D::world_boundary_shape_create() { return RID(); }
RID PhysicsServer3D::separation_ray_shape_create() { return RID(); }
RID PhysicsServer3D::sphere_shape_create() { return RID(); }
RID PhysicsServer3D::box_shape_create() { return RID(); }
RID PhysicsServer3D::capsule_shape_create() { return RID(); }
RID PhysicsServer3D::cylinder_shape_create() { return RID(); }
RID PhysicsServer3D::convex_polygon_shape_create() { return RID(); }
RID PhysicsServer3D::concave_polygon_shape_create() { return RID(); }
RID PhysicsServer3D::heightmap_shape_create() { return RID(); }
RID PhysicsServer3D::custom_shape_create() { return RID(); }
void PhysicsServer3D::shape_set_custom_solver_bias(RID p_shape, real_t p_bias) {}
PS3DE::ShapeType PhysicsServer3D::shape_get_type(RID p_shape) { return PS3DE::SHAPE_CUSTOM; }
void PhysicsServer3D::shape_set_margin(RID p_shape, real_t p_margin) {}
real_t PhysicsServer3D::shape_get_margin(RID p_shape) { return 0; }
real_t PhysicsServer3D::shape_get_custom_solver_bias(RID p_shape) { return 0; }
RID PhysicsServer3D::space_create() { return RID(); }
void PhysicsServer3D::space_set_active(RID p_space, bool p_active) {}
bool PhysicsServer3D::space_is_active(RID p_space) { return false; }
void PhysicsServer3D::space_set_param(RID p_space, PS3DE::SpaceParameter p_param, real_t p_value) {}
real_t PhysicsServer3D::space_get_param(RID p_space, PS3DE::SpaceParameter p_param) { return 0; }
PhysicsDirectSpaceState3D* PhysicsServer3D::space_get_direct_state(RID p_space) { return nullptr; }
void PhysicsServer3D::space_set_debug_contacts(RID p_space, int p_max_contacts) {}
Vector<Vector3> PhysicsServer3D::space_get_contacts(RID p_space) { return Vector<Vector3>(); }
int PhysicsServer3D::space_get_contact_count(RID p_space) { return 0; }
RID PhysicsServer3D::area_create() { return RID(); }
void PhysicsServer3D::area_set_space(RID p_area, RID p_space) {}
RID PhysicsServer3D::area_get_space(RID p_area) { return RID(); }
void PhysicsServer3D::area_add_shape(RID p_area, RID p_shape, const Transform3D& p_transform, bool p_disabled) {}
void PhysicsServer3D::area_set_shape(RID p_area, int p_shape_idx, RID p_shape) {}
void PhysicsServer3D::area_set_shape_transform(RID p_area, int p_shape_idx, const Transform3D& p_transform) {}
int PhysicsServer3D::area_get_shape_count(RID p_area) { return 0; }
RID PhysicsServer3D::area_get_shape(RID p_area, int p_shape_idx) { return RID(); }
Transform3D PhysicsServer3D::area_get_shape_transform(RID p_area, int p_shape_idx) { return Transform3D(); }
void PhysicsServer3D::area_remove_shape(RID p_area, int p_shape_idx) {}
void PhysicsServer3D::area_clear_shapes(RID p_area) {}
void PhysicsServer3D::area_set_shape_disabled(RID p_area, int p_shape_idx, bool p_disabled) {}
void PhysicsServer3D::area_set_transform(RID p_area, const Transform3D& p_transform) {}
Transform3D PhysicsServer3D::area_get_transform(RID p_area) { return Transform3D(); }
void PhysicsServer3D::area_set_collision_layer(RID p_area, uint32_t p_layer) {}
uint32_t PhysicsServer3D::area_get_collision_layer(RID p_area) { return 0; }
void PhysicsServer3D::area_set_collision_mask(RID p_area, uint32_t p_mask) {}
uint32_t PhysicsServer3D::area_get_collision_mask(RID p_area) { return 0; }
void PhysicsServer3D::area_set_monitorable(RID p_area, bool p_monitorable) {}
void PhysicsServer3D::area_set_ray_pickable(RID p_area, bool p_enable) {}
RID PhysicsServer3D::body_create() { return RID(); }
void PhysicsServer3D::body_set_space(RID p_body, RID p_space) {}
RID PhysicsServer3D::body_get_space(RID p_body) { return RID(); }
void PhysicsServer3D::body_set_mode(RID p_body, PS3DE::BodyMode p_mode) {}
PS3DE::BodyMode PhysicsServer3D::body_get_mode(RID p_body) { return PS3DE::BODY_MODE_STATIC; }
void PhysicsServer3D::body_add_shape(RID p_body, RID p_shape, const Transform3D& p_transform, bool p_disabled) {}
void PhysicsServer3D::body_set_shape(RID p_body, int p_shape_idx, RID p_shape) {}
void PhysicsServer3D::body_set_shape_transform(RID p_body, int p_shape_idx, const Transform3D& p_transform) {}
int PhysicsServer3D::body_get_shape_count(RID p_body) { return 0; }
RID PhysicsServer3D::body_get_shape(RID p_body, int p_shape_idx) { return RID(); }
Transform3D PhysicsServer3D::body_get_shape_transform(RID p_body, int p_shape_idx) { return Transform3D(); }
void PhysicsServer3D::body_remove_shape(RID p_body, int p_shape_idx) {}
void PhysicsServer3D::body_clear_shapes(RID p_body) {}
void PhysicsServer3D::body_set_shape_disabled(RID p_body, int p_shape_idx, bool p_disabled) {}
void PhysicsServer3D::body_set_enable_continuous_collision_detection(RID p_body, bool p_enable) {}
bool PhysicsServer3D::body_is_continuous_collision_detection_enabled(RID p_body) { return false; }
void PhysicsServer3D::body_set_collision_layer(RID p_body, uint32_t p_layer) {}
uint32_t PhysicsServer3D::body_get_collision_layer(RID p_body) { return 0; }
void PhysicsServer3D::body_set_collision_mask(RID p_body, uint32_t p_mask) {}
uint32_t PhysicsServer3D::body_get_collision_mask(RID p_body) { return 0; }
void PhysicsServer3D::body_set_collision_priority(RID p_body, real_t p_priority) {}
real_t PhysicsServer3D::body_get_collision_priority(RID p_body) { return 0; }
void PhysicsServer3D::body_set_user_flags(RID p_body, uint32_t p_flags) {}
uint32_t PhysicsServer3D::body_get_user_flags(RID p_body) { return 0; }
void PhysicsServer3D::body_reset_mass_properties(RID p_body) {}
void PhysicsServer3D::body_apply_central_impulse(RID p_body, const Vector3& p_impulse) {}
void PhysicsServer3D::body_apply_impulse(RID p_body, const Vector3& p_impulse, const Vector3& p_position) {}
void PhysicsServer3D::body_apply_torque_impulse(RID p_body, const Vector3& p_impulse) {}
void PhysicsServer3D::body_apply_central_force(RID p_body, const Vector3& p_force) {}
void PhysicsServer3D::body_apply_force(RID p_body, const Vector3& p_force, const Vector3& p_position) {}
void PhysicsServer3D::body_apply_torque(RID p_body, const Vector3& p_torque) {}
void PhysicsServer3D::body_add_constant_central_force(RID p_body, const Vector3& p_force) {}
void PhysicsServer3D::body_add_constant_force(RID p_body, const Vector3& p_force, const Vector3& p_position) {}
void PhysicsServer3D::body_add_constant_torque(RID p_body, const Vector3& p_torque) {}
void PhysicsServer3D::body_set_constant_force(RID p_body, const Vector3& p_force) {}
Vector3 PhysicsServer3D::body_get_constant_force(RID p_body) { return Vector3(); }
void PhysicsServer3D::body_set_constant_torque(RID p_body, const Vector3& p_torque) {}
Vector3 PhysicsServer3D::body_get_constant_torque(RID p_body) { return Vector3(); }
void PhysicsServer3D::body_set_axis_velocity(RID p_body, const Vector3& p_axis_velocity) {}
void PhysicsServer3D::body_set_axis_lock(RID p_body, PS3DE::BodyAxis p_axis, bool p_lock) {}
bool PhysicsServer3D::body_is_axis_locked(RID p_body, PS3DE::BodyAxis p_axis) { return false; }
void PhysicsServer3D::body_add_collision_exception(RID p_body, RID p_body_b) {}
void PhysicsServer3D::body_remove_collision_exception(RID p_body, RID p_body_b) {}
void PhysicsServer3D::body_get_collision_exceptions(RID p_body, List<RID>* p_exceptions) {}
void PhysicsServer3D::body_set_max_contacts_reported(RID p_body, int p_contacts) {}
int PhysicsServer3D::body_get_max_contacts_reported(RID p_body) { return 0; }
void PhysicsServer3D::body_set_contacts_reported_depth_threshold(RID p_body, real_t p_threshold) {}
real_t PhysicsServer3D::body_get_contacts_reported_depth_threshold(RID p_body) { return 0; }
void PhysicsServer3D::body_set_omit_force_integration(RID p_body, bool p_omit) {}
bool PhysicsServer3D::body_is_omitting_force_integration(RID p_body) { return false; }
void PhysicsServer3D::body_set_ray_pickable(RID p_body, bool p_enable) {}
PhysicsDirectBodyState3D* PhysicsServer3D::body_get_direct_state(RID p_body) { return nullptr; }
bool PhysicsServer3D::body_test_motion(RID p_body, const PS3DT::MotionParameters& p_parameters, PS3DT::MotionResult* r_result) { return false; }
RID PhysicsServer3D::soft_body_create() { return RID(); }
void PhysicsServer3D::soft_body_set_space(RID p_body, RID p_space) {}
RID PhysicsServer3D::soft_body_get_space(RID p_body) { return RID(); }
void PhysicsServer3D::soft_body_set_mesh(RID p_body, RID p_mesh) {}
AABB PhysicsServer3D::soft_body_get_bounds(RID p_body) { return AABB(); }
void PhysicsServer3D::soft_body_set_collision_layer(RID p_body, uint32_t p_layer) {}
uint32_t PhysicsServer3D::soft_body_get_collision_layer(RID p_body) { return 0; }
void PhysicsServer3D::soft_body_set_collision_mask(RID p_body, uint32_t p_mask) {}
uint32_t PhysicsServer3D::soft_body_get_collision_mask(RID p_body) { return 0; }
void PhysicsServer3D::soft_body_add_collision_exception(RID p_body, RID p_body_b) {}
void PhysicsServer3D::soft_body_remove_collision_exception(RID p_body, RID p_body_b) {}
void PhysicsServer3D::soft_body_get_collision_exceptions(RID p_body, List<RID>* p_exceptions) {}
void PhysicsServer3D::soft_body_set_transform(RID p_body, const Transform3D& p_transform) {}
void PhysicsServer3D::soft_body_set_ray_pickable(RID p_body, bool p_enable) {}
void PhysicsServer3D::soft_body_set_simulation_precision(RID p_body, int p_simulation_precision) {}
int PhysicsServer3D::soft_body_get_simulation_precision(RID p_body) { return 0; }
void PhysicsServer3D::soft_body_set_total_mass(RID p_body, real_t p_total_mass) {}
real_t PhysicsServer3D::soft_body_get_total_mass(RID p_body) { return 0; }
void PhysicsServer3D::soft_body_set_linear_stiffness(RID p_body, real_t p_stiffness) {}
real_t PhysicsServer3D::soft_body_get_linear_stiffness(RID p_body) { return 0; }
void PhysicsServer3D::soft_body_set_shrinking_factor(RID p_body, real_t p_shrinking_factor) {}
real_t PhysicsServer3D::soft_body_get_shrinking_factor(RID p_body) { return 0; }
void PhysicsServer3D::soft_body_set_pressure_coefficient(RID p_body, real_t p_pressure_coefficient) {}
real_t PhysicsServer3D::soft_body_get_pressure_coefficient(RID p_body) { return 0; }
void PhysicsServer3D::soft_body_set_damping_coefficient(RID p_body, real_t p_damping_coefficient) {}
real_t PhysicsServer3D::soft_body_get_damping_coefficient(RID p_body) { return 0; }
void PhysicsServer3D::soft_body_set_drag_coefficient(RID p_body, real_t p_drag_coefficient) {}
real_t PhysicsServer3D::soft_body_get_drag_coefficient(RID p_body) { return 0; }
void PhysicsServer3D::soft_body_move_point(RID p_body, int p_point_index, const Vector3& p_global_position) {}
Vector3 PhysicsServer3D::soft_body_get_point_global_position(RID p_body, int p_point_index) { return Vector3(); }
void PhysicsServer3D::soft_body_apply_point_impulse(RID p_body, int p_point_index, const Vector3& p_impulse) {}
void PhysicsServer3D::soft_body_apply_point_force(RID p_body, int p_point_index, const Vector3& p_force) {}
void PhysicsServer3D::soft_body_apply_central_impulse(RID p_body, const Vector3& p_impulse) {}
void PhysicsServer3D::soft_body_apply_central_force(RID p_body, const Vector3& p_force) {}
void PhysicsServer3D::soft_body_remove_all_pinned_points(RID p_body) {}
void PhysicsServer3D::soft_body_pin_point(RID p_body, int p_point_index, bool p_pin) {}
bool PhysicsServer3D::soft_body_is_point_pinned(RID p_body, int p_point_index) { return false; }
RID PhysicsServer3D::joint_create() { return RID(); }
void PhysicsServer3D::joint_clear(RID p_joint) {}
PS3DE::JointType PhysicsServer3D::joint_get_type(RID p_joint) { return PS3DE::JOINT_TYPE_PIN; }
void PhysicsServer3D::joint_set_solver_priority(RID p_joint, int p_priority) {}
int PhysicsServer3D::joint_get_solver_priority(RID p_joint) { return 0; }
void PhysicsServer3D::joint_disable_collisions_between_bodies(RID p_joint, bool p_disable) {}
bool PhysicsServer3D::joint_is_disabled_collisions_between_bodies(RID p_joint) { return false; }
void PhysicsServer3D::joint_make_pin(RID p_joint, RID p_body_A, const Vector3& p_local_A, RID p_body_B, const Vector3& p_local_B) {}
void PhysicsServer3D::pin_joint_set_param(RID p_joint, PS3DE::PinJointParam p_param, real_t p_value) {}
real_t PhysicsServer3D::pin_joint_get_param(RID p_joint, PS3DE::PinJointParam p_param) { return 0; }
void PhysicsServer3D::pin_joint_set_local_a(RID p_joint, const Vector3& p_A) {}
Vector3 PhysicsServer3D::pin_joint_get_local_a(RID p_joint) { return Vector3(); }
void PhysicsServer3D::pin_joint_set_local_b(RID p_joint, const Vector3& p_B) {}
Vector3 PhysicsServer3D::pin_joint_get_local_b(RID p_joint) { return Vector3(); }
void PhysicsServer3D::joint_make_hinge(RID p_joint, RID p_body_A, const Transform3D& p_hinge_A, RID p_body_B, const Transform3D& p_hinge_B) {}
void PhysicsServer3D::joint_make_hinge_simple(RID p_joint, RID p_body_A, const Vector3& p_pivot_A, const Vector3& p_axis_A, RID p_body_B, const Vector3& p_pivot_B, const Vector3& p_axis_B) {}
void PhysicsServer3D::hinge_joint_set_param(RID p_joint, PS3DE::HingeJointParam p_param, real_t p_value) {}
real_t PhysicsServer3D::hinge_joint_get_param(RID p_joint, PS3DE::HingeJointParam p_param) { return 0; }
void PhysicsServer3D::hinge_joint_set_flag(RID p_joint, PS3DE::HingeJointFlag p_flag, bool p_enabled) {}
bool PhysicsServer3D::hinge_joint_get_flag(RID p_joint, PS3DE::HingeJointFlag p_flag) { return false; }
void PhysicsServer3D::joint_make_slider(RID p_joint, RID p_body_A, const Transform3D& p_local_frame_A, RID p_body_B, const Transform3D& p_local_frame_B) {}
void PhysicsServer3D::slider_joint_set_param(RID p_joint, PS3DE::SliderJointParam p_param, real_t p_value) {}
real_t PhysicsServer3D::slider_joint_get_param(RID p_joint, PS3DE::SliderJointParam p_param) { return 0; }
void PhysicsServer3D::joint_make_cone_twist(RID p_joint, RID p_body_A, const Transform3D& p_local_frame_A, RID p_body_B, const Transform3D& p_local_frame_B) {}
void PhysicsServer3D::cone_twist_joint_set_param(RID p_joint, PS3DE::ConeTwistJointParam p_param, real_t p_value) {}
real_t PhysicsServer3D::cone_twist_joint_get_param(RID p_joint, PS3DE::ConeTwistJointParam p_param) { return 0; }
void PhysicsServer3D::joint_make_generic_6dof(RID p_joint, RID p_body_A, const Transform3D& p_local_frame_A, RID p_body_B, const Transform3D& p_local_frame_B) {}
void PhysicsServer3D::generic_6dof_joint_set_param(RID p_joint, Vector3::Axis p_arg1, PS3DE::G6DOFJointAxisParam p_param, real_t p_value) {}
real_t PhysicsServer3D::generic_6dof_joint_get_param(RID p_joint, Vector3::Axis p_arg1, PS3DE::G6DOFJointAxisParam p_param) { return 0; }
void PhysicsServer3D::generic_6dof_joint_set_flag(RID p_joint, Vector3::Axis p_arg1, PS3DE::G6DOFJointAxisFlag p_flag, bool p_enable) {}
bool PhysicsServer3D::generic_6dof_joint_get_flag(RID p_joint, Vector3::Axis p_arg1, PS3DE::G6DOFJointAxisFlag p_flag) { return false; }
void PhysicsServer3D::generic_6dof_joint_set_angular_target_rotation(RID p_joint, const Quaternion& p_target_rotation) {}
Quaternion PhysicsServer3D::generic_6dof_joint_get_angular_target_rotation(RID p_joint) { return Quaternion(); }
void PhysicsServer3D::free_rid(RID p_rid) {}
void PhysicsServer3D::set_active(bool p_active) {}
void PhysicsServer3D::init() {}
void PhysicsServer3D::step(real_t p_step) {}
void PhysicsServer3D::sync() {}
void PhysicsServer3D::flush_queries() {}
void PhysicsServer3D::end_sync() {}
void PhysicsServer3D::finish() {}
bool PhysicsServer3D::is_flushing_queries() { return false; }
int PhysicsServer3D::get_process_info(PS3DE::ProcessInfo p_info) { return 0; }

#endif // MODULE_JOLT_PHYSICS_ENABLED

#include "servers/display/display_server.hh"

#include "servers/display/display_server.hh"

void ps3d_rsh_prepare(PhysicsServer3DRenderingServerHandler& r_h, RID p_mesh_rid, int p_surface)
{
	ps3d_rsh_clear(r_h);

	ERR_FAIL_COND(!p_mesh_rid.is_valid());

	tuple_get<0>(r_h) = p_mesh_rid;
	tuple_get<1>(r_h) = p_surface;

	RenderingServerTypes::SurfaceData surface_data = Renderer::mesh_get_surface(tuple_get<0>(r_h), tuple_get<1>(r_h));

	uint32_t surface_offsets[RSE::ARRAY_MAX];
	uint32_t vertex_stride;
	uint32_t normal_tangent_stride;
	uint32_t attrib_stride;
	uint32_t skin_stride;
	Renderer::mesh_surface_make_offsets_from_format(surface_data.format,
		surface_data.vertex_count, surface_data.index_count, surface_offsets, vertex_stride,
		normal_tangent_stride, attrib_stride, skin_stride);

	tuple_get<2>(r_h) = surface_data.vertex_data;
	tuple_get<3>(r_h) = vertex_stride;
	tuple_get<4>(r_h) = normal_tangent_stride;
	tuple_get<5>(r_h) = surface_offsets[RSE::ARRAY_VERTEX];
	tuple_get<6>(r_h) = surface_offsets[RSE::ARRAY_NORMAL];
}

void ps3d_rsh_clear(PhysicsServer3DRenderingServerHandler& r_h)
{
	tuple_get<2>(r_h).resize(0);
	tuple_get<3>(r_h) = 0;
	tuple_get<4>(r_h) = 0;
	tuple_get<5>(r_h) = 0;
	tuple_get<6>(r_h) = 0;
	tuple_get<1>(r_h) = 0;
	tuple_get<0>(r_h) = RID();
}

void ps3d_rsh_open(PhysicsServer3DRenderingServerHandler& r_h) { tuple_get<7>(r_h) = tuple_get<2>(r_h).ptrw(); }

void ps3d_rsh_close(PhysicsServer3DRenderingServerHandler& r_h) { tuple_get<7>(r_h) = nullptr; }

void ps3d_rsh_commit_changes(PhysicsServer3DRenderingServerHandler& r_h)
{
	Renderer::mesh_surface_update_vertex_region(tuple_get<0>(r_h), tuple_get<1>(r_h), 0, tuple_get<2>(r_h));
}

void ps3d_rsh_set_vertex(PhysicsServer3DRenderingServerHandler& r_h, int p_vertex_id, const Vector3& p_vertex)
{
	ERR_FAIL_NULL(tuple_get<7>(r_h));
	float* vertex_buffer =
		reinterpret_cast<float*>(tuple_get<7>(r_h) + p_vertex_id * tuple_get<3>(r_h) + tuple_get<5>(r_h));
	*vertex_buffer++ = (float)p_vertex.x;
	*vertex_buffer++ = (float)p_vertex.y;
	*vertex_buffer++ = (float)p_vertex.z;
}

void ps3d_rsh_set_normal(PhysicsServer3DRenderingServerHandler& r_h, int p_vertex_id, const Vector3& p_normal)
{
	ERR_FAIL_NULL(tuple_get<7>(r_h));
	Vector2 res = p_normal.octahedron_encode();
	uint32_t value = 0;
	value |= (uint16_t)CLAMP(res.x * 65535, 0, 65535);
	value |= (uint16_t)CLAMP(res.y * 65535, 0, 65535) << 16;
	memcpy(&tuple_get<7>(r_h)[p_vertex_id * tuple_get<4>(r_h) + tuple_get<6>(r_h)], &value, sizeof(uint32_t));
}

void ps3d_rsh_set_aabb(PhysicsServer3DRenderingServerHandler& r_h, const AABB& p_aabb)
{
	Renderer::mesh_set_custom_aabb(tuple_get<0>(r_h), p_aabb);
}

#include "servers/display/display_server.hh"

#include "core/version_generated.gen.h"

#ifndef MODULE_JOLT_PHYSICS_ENABLED

PhysicsDirectBodyState3D::PhysicsDirectBodyState3D(JoltBody3D* p_body) : body(p_body) {}

Vector3 PhysicsDirectBodyState3D::get_total_gravity() const { return Vector3(); }
real_t PhysicsDirectBodyState3D::get_total_angular_damp() const { return 0.0; }
real_t PhysicsDirectBodyState3D::get_total_linear_damp() const { return 0.0; }

Vector3 PhysicsDirectBodyState3D::get_center_of_mass() const { return Vector3(); }
Vector3 PhysicsDirectBodyState3D::get_center_of_mass_local() const { return Vector3(); }
Basis PhysicsDirectBodyState3D::get_principal_inertia_axes() const { return Basis(); }
real_t PhysicsDirectBodyState3D::get_inverse_mass() const { return 0.0; }
Vector3 PhysicsDirectBodyState3D::get_inverse_inertia() const { return Vector3(); }
Basis PhysicsDirectBodyState3D::get_inverse_inertia_tensor() const { return Basis(); }

void PhysicsDirectBodyState3D::set_linear_velocity(const Vector3& p_velocity) {}
Vector3 PhysicsDirectBodyState3D::get_linear_velocity() const { return Vector3(); }

void PhysicsDirectBodyState3D::set_angular_velocity(const Vector3& p_velocity) {}
Vector3 PhysicsDirectBodyState3D::get_angular_velocity() const { return Vector3(); }

void PhysicsDirectBodyState3D::set_transform(const Transform3D& p_transform) {}
Transform3D PhysicsDirectBodyState3D::get_transform() const { return Transform3D(); }

Vector3 PhysicsDirectBodyState3D::get_velocity_at_local_position(const Vector3& p_position) const { return Vector3(); }

void PhysicsDirectBodyState3D::apply_central_impulse(const Vector3& p_impulse) {}
void PhysicsDirectBodyState3D::apply_impulse(const Vector3& p_impulse, const Vector3& p_position) {}
void PhysicsDirectBodyState3D::apply_torque_impulse(const Vector3& p_impulse) {}

void PhysicsDirectBodyState3D::apply_central_force(const Vector3& p_force) {}
void PhysicsDirectBodyState3D::apply_force(const Vector3& p_force, const Vector3& p_position) {}
void PhysicsDirectBodyState3D::apply_torque(const Vector3& p_torque) {}

void PhysicsDirectBodyState3D::add_constant_central_force(const Vector3& p_force) {}
void PhysicsDirectBodyState3D::add_constant_force(const Vector3& p_force, const Vector3& p_position) {}
void PhysicsDirectBodyState3D::add_constant_torque(const Vector3& p_torque) {}

void PhysicsDirectBodyState3D::set_constant_force(const Vector3& p_force) {}
Vector3 PhysicsDirectBodyState3D::get_constant_force() const { return Vector3(); }

void PhysicsDirectBodyState3D::set_constant_torque(const Vector3& p_torque) {}
Vector3 PhysicsDirectBodyState3D::get_constant_torque() const { return Vector3(); }

void PhysicsDirectBodyState3D::set_sleep_state(bool p_sleep) {}
bool PhysicsDirectBodyState3D::is_sleeping() const { return false; }

void PhysicsDirectBodyState3D::set_collision_layer(uint32_t p_layer) {}
uint32_t PhysicsDirectBodyState3D::get_collision_layer() const { return 0; }

void PhysicsDirectBodyState3D::set_collision_mask(uint32_t p_mask) {}
uint32_t PhysicsDirectBodyState3D::get_collision_mask() const { return 0; }

int PhysicsDirectBodyState3D::get_contact_count() const { return 0; }

Vector3 PhysicsDirectBodyState3D::get_contact_local_position(int p_contact_idx) const { return Vector3(); }
Vector3 PhysicsDirectBodyState3D::get_contact_local_normal(int p_contact_idx) const { return Vector3(); }
Vector3 PhysicsDirectBodyState3D::get_contact_impulse(int p_contact_idx) const { return Vector3(); }
int PhysicsDirectBodyState3D::get_contact_local_shape(int p_contact_idx) const { return 0; }
Vector3 PhysicsDirectBodyState3D::get_contact_local_velocity_at_position(int p_contact_idx) const { return Vector3(); }

RID PhysicsDirectBodyState3D::get_contact_collider(int p_contact_idx) const { return RID(); }
Vector3 PhysicsDirectBodyState3D::get_contact_collider_position(int p_contact_idx) const { return Vector3(); }
int PhysicsDirectBodyState3D::get_contact_collider_shape(int p_contact_idx) const { return 0; }
Vector3 PhysicsDirectBodyState3D::get_contact_collider_velocity_at_position(int p_contact_idx) const { return Vector3(); }

real_t PhysicsDirectBodyState3D::get_step() const { return 0.0; }

void PhysicsDirectBodyState3D::integrate_forces() {}

PhysicsDirectSpaceState3D* PhysicsDirectBodyState3D::get_space_state() { return nullptr; }

#endif // !MODULE_JOLT_PHYSICS_ENABLED

#include "servers/display/display_server.hh"

#include "core/version_generated.gen.h"

#ifndef MODULE_JOLT_PHYSICS_ENABLED

PhysicsDirectSpaceState3D::PhysicsDirectSpaceState3D(JoltSpace3D* p_space) : space(p_space) {}

bool PhysicsDirectSpaceState3D::intersect_ray(
	const PS3DT::RayParameters& p_parameters, PS3DT::RayResult& r_result)
{
	return false;
}

int PhysicsDirectSpaceState3D::intersect_point(
	const PS3DT::PointParameters& p_point_params,
	PS3DT::ShapeResult* r_results, int p_result_max)
{
	return 0;
}

int PhysicsDirectSpaceState3D::intersect_shape(
	const PS3DT::ShapeParameters& p_shape_params,
	PS3DT::ShapeResult* r_results, int p_result_max)
{
	return 0;
}

bool PhysicsDirectSpaceState3D::cast_motion(
	const PS3DT::ShapeParameters& p_shape_params, real_t& r_closest_safe,
	real_t& r_closest_unsafe, PS3DT::ShapeRestInfo* r_info)
{
	return false;
}

bool PhysicsDirectSpaceState3D::collide_shape(
	const PS3DT::ShapeParameters& p_shape_params, Vector3* r_results,
	int p_result_max, int& r_result_count)
{
	r_result_count = 0;
	return false;
}

bool PhysicsDirectSpaceState3D::rest_info(
	const PS3DT::ShapeParameters& p_shape_params,
	PS3DT::ShapeRestInfo* r_info)
{
	return false;
}

Vector3 PhysicsDirectSpaceState3D::get_closest_point_to_object_volume(
	RID p_object, Vector3 p_point) const
{
	return Vector3();
}

bool PhysicsDirectSpaceState3D::body_test_motion(const JoltBody3D& p_body,
	const PS3DT::MotionParameters& p_parameters, PS3DT::MotionResult* r_result) const
{
	return false;
}

#endif // !MODULE_JOLT_PHYSICS_ENABLED

// ---------------------------------------------------------------------------
// JoltPhysicsServer3D Joints & JoltJoint3D
// ---------------------------------------------------------------------------

#ifndef PHYSICS_3D_DISABLED
#if defined(MODULE_JOLT_PHYSICS_ENABLED)
#include <Jolt/Jolt.h>

#include <Jolt/Physics/Body/Body.h>
#include <Jolt/Physics/Constraints/Constraint.h>
#include <Jolt/Physics/Constraints/SixDOFConstraint.h>

class JoltBody3D;
class JoltSpace3D;


void _jolt_body_wake_up(JoltBody3D *p_body);
String _jolt_body_to_string(const JoltBody3D *p_body);
void _jolt_body_add_joint(JoltBody3D *p_body, JoltJoint3D *p_joint);
void _jolt_body_remove_joint(JoltBody3D *p_body, JoltJoint3D *p_joint);
JoltSpace3D *_jolt_body_get_space(const JoltBody3D *p_body);
RID _jolt_body_get_rid(const JoltBody3D *p_body);
JPH::Body *_jolt_body_get_jolt_body(const JoltBody3D *p_body);
float _jolt_space_get_last_step(const JoltSpace3D *p_space);
void _jolt_space_add_joint(JoltSpace3D *p_space, JoltJoint3D *p_joint);
void _jolt_space_remove_joint(JoltSpace3D *p_space, JoltJoint3D *p_joint);

class JoltJoint3D final {
	typedef JPH::SixDOFConstraintSettings::EAxis JoltAxis;

	enum {
		AXIS_LINEAR_X = JoltAxis::TranslationX,
		AXIS_LINEAR_Y = JoltAxis::TranslationY,
		AXIS_LINEAR_Z = JoltAxis::TranslationZ,
		AXIS_ANGULAR_X = JoltAxis::RotationX,
		AXIS_ANGULAR_Y = JoltAxis::RotationY,
		AXIS_ANGULAR_Z = JoltAxis::RotationZ,
		AXIS_COUNT = JoltAxis::Num,
		AXES_LINEAR = AXIS_LINEAR_X,
		AXES_ANGULAR = AXIS_ANGULAR_X,
	};

	double limit_lower[AXIS_COUNT] = {};
	double limit_upper[AXIS_COUNT] = {};
	double limit_spring_frequency[AXIS_COUNT] = {};
	double limit_spring_damping[AXIS_COUNT] = {};
	double motor_speed[AXIS_COUNT] = {};
	double motor_limit[AXIS_COUNT] = { FLT_MAX, FLT_MAX, FLT_MAX, FLT_MAX, FLT_MAX, FLT_MAX };
	double spring_stiffness[AXIS_COUNT] = {};
	double spring_frequency[AXIS_COUNT] = {};
	double spring_damping[AXIS_COUNT] = {};
	double spring_equilibrium[AXIS_COUNT] = {};
	double drive_limit[AXIS_COUNT] = { FLT_MAX, FLT_MAX, FLT_MAX, FLT_MAX, FLT_MAX, FLT_MAX };
	bool drive_limit_set[AXIS_COUNT] = {};
	Quaternion angular_target_rotation;
	bool has_angular_target_rotation = false;
	bool limit_enabled[AXIS_COUNT] = {};
	bool limit_spring_enabled[AXIS_COUNT] = {};
	bool motor_enabled[AXIS_COUNT] = {};
	bool spring_enabled[AXIS_COUNT] = {};
	bool spring_use_frequency[AXIS_COUNT] = {};

	PS3DE::JointType joint_type = PS3DE::JOINT_TYPE_MAX;

	bool enabled = true;
	bool collision_disabled = false;

	int velocity_iterations = 0;
	int position_iterations = 0;
	int solver_priority = 1;

	JPH::Ref<JPH::Constraint> jolt_ref;

	JoltBody3D *body_a = nullptr;
	JoltBody3D *body_b = nullptr;

	RID rid;

	Transform3D local_ref_a;
	Transform3D local_ref_b;

	void _reconfigure(PS3DE::JointType p_type, JoltBody3D *p_body_a, JoltBody3D *p_body_b, const Transform3D &p_local_ref_a, const Transform3D &p_local_ref_b);

	void _shift_reference_frames(const Vector3 &p_linear_shift, const Vector3 &p_angular_shift, Transform3D &r_shifted_ref_a, Transform3D &r_shifted_ref_b);

	void _wake_up_bodies();

	void _update_enabled();
	void _update_iterations();
	void _update_priority();
	void _update_joint();

	void _enabled_changed();
	void _iterations_changed();

	String _bodies_to_string() const;

	static JPH::Constraint *_build_fixed(JPH::Body *p_jolt_body_a, JPH::Body *p_jolt_body_b, const Transform3D &p_shifted_ref_a, const Transform3D &p_shifted_ref_b);

	// Pin helpers
	static JPH::Constraint *_build_pin(JPH::Body *p_jolt_body_a, JPH::Body *p_jolt_body_b, const Transform3D &p_shifted_ref_a, const Transform3D &p_shifted_ref_b);
	void _pin_points_changed();
	void _rebuild_pin();

	// Hinge helpers
	JPH::Constraint *_build_hinge(JPH::Body *p_jolt_body_a, JPH::Body *p_jolt_body_b, const Transform3D &p_shifted_ref_a, const Transform3D &p_shifted_ref_b, float p_limit) const;
	bool _is_hinge_sprung() const { return limit_spring_enabled[0] && limit_spring_frequency[0] > 0.0; }
	bool _is_hinge_fixed() const { return limit_enabled[0] && limit_lower[0] == limit_upper[0] && !_is_hinge_sprung(); }
	void _update_hinge_motor_state();
	void _update_hinge_motor_velocity();
	void _update_hinge_motor_limit();
	void _hinge_limits_changed();
	void _hinge_limit_spring_changed();
	void _hinge_motor_state_changed();
	void _hinge_motor_speed_changed();
	void _hinge_motor_limit_changed();
	void _rebuild_hinge();

	// Slider helpers
	JPH::Constraint *_build_slider(JPH::Body *p_jolt_body_a, JPH::Body *p_jolt_body_b, const Transform3D &p_shifted_ref_a, const Transform3D &p_shifted_ref_b, float p_limit) const;
	bool _is_slider_sprung() const { return limit_spring_enabled[0] && limit_spring_frequency[0] > 0.0; }
	bool _is_slider_fixed() const { return limit_enabled[0] && limit_lower[0] == limit_upper[0] && !_is_slider_sprung(); }
	void _update_slider_motor_state();
	void _update_slider_motor_velocity();
	void _update_slider_motor_limit();
	void _slider_limits_changed();
	void _slider_limit_spring_changed();
	void _slider_motor_state_changed();
	void _slider_motor_speed_changed();
	void _slider_motor_limit_changed();
	void _rebuild_slider();

	// Cone twist helpers
	JPH::Constraint *_build_swing_twist(JPH::Body *p_jolt_body_a, JPH::Body *p_jolt_body_b, const Transform3D &p_shifted_ref_a, const Transform3D &p_shifted_ref_b, float p_swing_limit_span, float p_twist_limit_span) const;
	void _update_swing_motor_state();
	void _update_twist_motor_state();
	void _update_cone_twist_motor_velocity();
	void _update_swing_motor_limit();
	void _update_twist_motor_limit();
	void _cone_twist_limits_changed();
	void _swing_motor_state_changed();
	void _twist_motor_state_changed();
	void _cone_twist_motor_velocity_changed();
	void _swing_motor_limit_changed();
	void _twist_motor_limit_changed();
	void _rebuild_cone_twist();

	// Generic 6DOF helpers
	JPH::Constraint *_build_6dof(JPH::Body *p_jolt_body_a, JPH::Body *p_jolt_body_b, const Transform3D &p_shifted_ref_a, const Transform3D &p_shifted_ref_b) const;
	void _update_6dof_limit_spring_parameters(int p_axis);
	void _update_6dof_motor_state(int p_axis);
	void _update_6dof_motor_velocity(int p_axis);
	void _update_6dof_motor_limit(int p_axis);
	void _update_6dof_spring_parameters(int p_axis);
	void _update_6dof_spring_equilibrium(int p_axis);
	void _update_6dof_angular_target_rotation();
	void _6dof_limits_changed();
	void _6dof_limit_spring_parameters_changed(int p_axis);
	void _6dof_motor_state_changed(int p_axis);
	void _6dof_motor_speed_changed(int p_axis);
	void _6dof_motor_limit_changed(int p_axis);
	void _6dof_spring_state_changed(int p_axis);
	void _6dof_spring_parameters_changed(int p_axis);
	void _6dof_spring_equilibrium_changed(int p_axis);
	void _6dof_drive_limit_changed(int p_axis);
	void _rebuild_6dof();

public:
	JoltJoint3D() = default;
	explicit JoltJoint3D(PS3DE::JointType p_type) :
			joint_type(p_type) {}
	~JoltJoint3D();

	PS3DE::JointType get_type() const { return joint_type; }

	RID get_rid() const { return rid; }
	void set_rid(const RID &p_rid) { rid = p_rid; }

	JoltSpace3D *get_space() const;

	JPH::Constraint *get_jolt_ref() const { return jolt_ref; }

	bool is_enabled() const { return enabled; }
	void set_enabled(bool p_enabled);

	int get_solver_priority() const { return solver_priority; }
	void set_solver_priority(int p_priority);

	int get_solver_velocity_iterations() const { return velocity_iterations; }
	void set_solver_velocity_iterations(int p_iterations);

	int get_solver_position_iterations() const { return position_iterations; }
	void set_solver_position_iterations(int p_iterations);

	bool is_collision_disabled() const { return collision_disabled; }
	void set_collision_disabled(bool p_disabled);

	void clear();
	void make_pin(JoltBody3D *p_body_a, JoltBody3D *p_body_b, const Vector3 &p_local_a, const Vector3 &p_local_b);
	void make_hinge(JoltBody3D *p_body_a, JoltBody3D *p_body_b, const Transform3D &p_local_ref_a, const Transform3D &p_local_ref_b);
	void make_slider(JoltBody3D *p_body_a, JoltBody3D *p_body_b, const Transform3D &p_local_ref_a, const Transform3D &p_local_ref_b);
	void make_cone_twist(JoltBody3D *p_body_a, JoltBody3D *p_body_b, const Transform3D &p_local_ref_a, const Transform3D &p_local_ref_b);
	void make_generic_6dof(JoltBody3D *p_body_a, JoltBody3D *p_body_b, const Transform3D &p_local_ref_a, const Transform3D &p_local_ref_b);

	void destroy();
	void rebuild();

	float get_applied_force() const;
	float get_applied_torque() const;

	// Pin joint API
	Vector3 get_pin_local_a() const { return local_ref_a.origin; }
	void set_pin_local_a(const Vector3 &p_local_a);
	Vector3 get_pin_local_b() const { return local_ref_b.origin; }
	void set_pin_local_b(const Vector3 &p_local_b);
	double get_pin_param(PS3DE::PinJointParam p_param) const;
	void set_pin_param(PS3DE::PinJointParam p_param, double p_value);

	// Hinge joint API
	double get_hinge_param(PS3DE::HingeJointParam p_param) const;
	void set_hinge_param(PS3DE::HingeJointParam p_param, double p_value);
	double get_hinge_jolt_param(JoltPhysicsServer3D::HingeJointParamJolt p_param) const;
	void set_hinge_jolt_param(JoltPhysicsServer3D::HingeJointParamJolt p_param, double p_value);
	bool get_hinge_flag(PS3DE::HingeJointFlag p_flag) const;
	void set_hinge_flag(PS3DE::HingeJointFlag p_flag, bool p_enabled);
	bool get_hinge_jolt_flag(JoltPhysicsServer3D::HingeJointFlagJolt p_flag) const;
	void set_hinge_jolt_flag(JoltPhysicsServer3D::HingeJointFlagJolt p_flag, bool p_enabled);

	// Slider joint API
	double get_slider_param(PS3DE::SliderJointParam p_param) const;
	void set_slider_param(PS3DE::SliderJointParam p_param, double p_value);
	double get_slider_jolt_param(JoltPhysicsServer3D::SliderJointParamJolt p_param) const;
	void set_slider_jolt_param(JoltPhysicsServer3D::SliderJointParamJolt p_param, double p_value);
	bool get_slider_jolt_flag(JoltPhysicsServer3D::SliderJointFlagJolt p_flag) const;
	void set_slider_jolt_flag(JoltPhysicsServer3D::SliderJointFlagJolt p_flag, bool p_enabled);

	// Cone twist joint API
	double get_cone_twist_param(PS3DE::ConeTwistJointParam p_param) const;
	void set_cone_twist_param(PS3DE::ConeTwistJointParam p_param, double p_value);
	double get_cone_twist_jolt_param(JoltPhysicsServer3D::ConeTwistJointParamJolt p_param) const;
	void set_cone_twist_jolt_param(JoltPhysicsServer3D::ConeTwistJointParamJolt p_param, double p_value);
	bool get_cone_twist_jolt_flag(JoltPhysicsServer3D::ConeTwistJointFlagJolt p_flag) const;
	void set_cone_twist_jolt_flag(JoltPhysicsServer3D::ConeTwistJointFlagJolt p_flag, bool p_enabled);

	// Generic 6DOF joint API
	double get_6dof_param(Vector3::Axis p_axis, PS3DE::G6DOFJointAxisParam p_param) const;
	void set_6dof_param(Vector3::Axis p_axis, PS3DE::G6DOFJointAxisParam p_param, double p_value);
	bool get_6dof_flag(Vector3::Axis p_axis, PS3DE::G6DOFJointAxisFlag p_flag) const;
	void set_6dof_flag(Vector3::Axis p_axis, PS3DE::G6DOFJointAxisFlag p_flag, bool p_enabled);
	void set_6dof_angular_target_rotation(const Quaternion &p_target_rotation);
	Quaternion get_6dof_angular_target_rotation() const;
	double get_6dof_jolt_param(Vector3::Axis p_axis, JoltPhysicsServer3D::G6DOFJointAxisParamJolt p_param) const;
	void set_6dof_jolt_param(Vector3::Axis p_axis, JoltPhysicsServer3D::G6DOFJointAxisParamJolt p_param, double p_value);
	bool get_6dof_jolt_flag(Vector3::Axis p_axis, JoltPhysicsServer3D::G6DOFJointAxisFlagJolt p_flag) const;
	void set_6dof_jolt_flag(Vector3::Axis p_axis, JoltPhysicsServer3D::G6DOFJointAxisFlagJolt p_flag, bool p_enabled);
};


void _jolt_joint_rebuild(JoltJoint3D *p_joint) { p_joint->rebuild(); }
void _jolt_joint_destroy(JoltJoint3D *p_joint) { p_joint->destroy(); }
JPH::Constraint *_jolt_joint_get_jolt_ref(const JoltJoint3D *p_joint) { return p_joint->get_jolt_ref(); }

RID JoltPhysicsServer3D::joint_create()
{
	JoltJoint3D* joint = memnew(JoltJoint3D);
	RID rid = joint_owner.make_rid(joint);
	joint->set_rid(rid);
	return rid;
}

void JoltPhysicsServer3D::joint_clear(RID p_joint)
{
	JoltJoint3D* joint = joint_owner.get_or_null(p_joint);
	ERR_FAIL_NULL(joint);

	if (joint->get_type() != PS3DE::JOINT_TYPE_MAX) {
		joint->clear();
	}
}

void JoltPhysicsServer3D::joint_make_pin(
	RID p_joint, RID p_body_a, const Vector3& p_local_a, RID p_body_b, const Vector3& p_local_b)
{
	JoltJoint3D* joint = joint_owner.get_or_null(p_joint);
	ERR_FAIL_NULL(joint);

	JoltBody3D* body_a = body_owner.get_or_null(p_body_a);
	ERR_FAIL_NULL(body_a);

	JoltBody3D* body_b = body_owner.get_or_null(p_body_b);
	ERR_FAIL_COND(body_a == body_b);

	joint->make_pin(body_a, body_b, p_local_a, p_local_b);
}

void JoltPhysicsServer3D::pin_joint_set_param(
	RID p_joint, PS3DE::PinJointParam p_param, real_t p_value)
{
	JoltJoint3D* joint = joint_owner.get_or_null(p_joint);
	ERR_FAIL_NULL(joint);

	ERR_FAIL_COND(joint->get_type() != PS3DE::JOINT_TYPE_PIN);

	joint->set_pin_param(p_param, (double)p_value);
}

real_t JoltPhysicsServer3D::pin_joint_get_param(RID p_joint, PS3DE::PinJointParam p_param) const
{
	const JoltJoint3D* joint = joint_owner.get_or_null(p_joint);
	ERR_FAIL_NULL_V(joint, 0.0);

	ERR_FAIL_COND_V(joint->get_type() != PS3DE::JOINT_TYPE_PIN, 0.0);

	return (real_t)joint->get_pin_param(p_param);
}

void JoltPhysicsServer3D::pin_joint_set_local_a(RID p_joint, const Vector3& p_local_a)
{
	JoltJoint3D* joint = joint_owner.get_or_null(p_joint);
	ERR_FAIL_NULL(joint);

	ERR_FAIL_COND(joint->get_type() != PS3DE::JOINT_TYPE_PIN);

	joint->set_pin_local_a(p_local_a);
}

Vector3 JoltPhysicsServer3D::pin_joint_get_local_a(RID p_joint) const
{
	const JoltJoint3D* joint = joint_owner.get_or_null(p_joint);
	ERR_FAIL_NULL_V(joint, Vector3());

	ERR_FAIL_COND_V(joint->get_type() != PS3DE::JOINT_TYPE_PIN, Vector3());

	return joint->get_pin_local_a();
}

void JoltPhysicsServer3D::pin_joint_set_local_b(RID p_joint, const Vector3& p_local_b)
{
	JoltJoint3D* joint = joint_owner.get_or_null(p_joint);
	ERR_FAIL_NULL(joint);

	ERR_FAIL_COND(joint->get_type() != PS3DE::JOINT_TYPE_PIN);

	joint->set_pin_local_b(p_local_b);
}

Vector3 JoltPhysicsServer3D::pin_joint_get_local_b(RID p_joint) const
{
	const JoltJoint3D* joint = joint_owner.get_or_null(p_joint);
	ERR_FAIL_NULL_V(joint, Vector3());

	ERR_FAIL_COND_V(joint->get_type() != PS3DE::JOINT_TYPE_PIN, Vector3());

	return joint->get_pin_local_b();
}

void JoltPhysicsServer3D::joint_make_hinge(RID p_joint, RID p_body_a, const Transform3D& p_hinge_a,
	RID p_body_b, const Transform3D& p_hinge_b)
{
	JoltJoint3D* joint = joint_owner.get_or_null(p_joint);
	ERR_FAIL_NULL(joint);

	JoltBody3D* body_a = body_owner.get_or_null(p_body_a);
	ERR_FAIL_NULL(body_a);

	JoltBody3D* body_b = body_owner.get_or_null(p_body_b);
	ERR_FAIL_COND(body_a == body_b);

	joint->make_hinge(body_a, body_b, p_hinge_a, p_hinge_b);
}

void JoltPhysicsServer3D::joint_make_hinge_simple(RID p_joint, RID p_body_a,
	const Vector3& p_pivot_a, const Vector3& p_axis_a, RID p_body_b, const Vector3& p_pivot_b,
	const Vector3& p_axis_b)
{
	ERR_FAIL_MSG("Simple hinge joints are not supported when using Jolt Physics.");
}

void JoltPhysicsServer3D::hinge_joint_set_param(
	RID p_joint, PS3DE::HingeJointParam p_param, real_t p_value)
{
	JoltJoint3D* joint = joint_owner.get_or_null(p_joint);
	ERR_FAIL_NULL(joint);

	ERR_FAIL_COND(joint->get_type() != PS3DE::JOINT_TYPE_HINGE);

	return joint->set_hinge_param(p_param, (double)p_value);
}

real_t JoltPhysicsServer3D::hinge_joint_get_param(RID p_joint, PS3DE::HingeJointParam p_param) const
{
	const JoltJoint3D* joint = joint_owner.get_or_null(p_joint);
	ERR_FAIL_NULL_V(joint, 0.0);

	ERR_FAIL_COND_V(joint->get_type() != PS3DE::JOINT_TYPE_HINGE, 0.0);

	return (real_t)joint->get_hinge_param(p_param);
}

void JoltPhysicsServer3D::hinge_joint_set_flag(
	RID p_joint, PS3DE::HingeJointFlag p_flag, bool p_enabled)
{
	JoltJoint3D* joint = joint_owner.get_or_null(p_joint);
	ERR_FAIL_NULL(joint);

	ERR_FAIL_COND(joint->get_type() != PS3DE::JOINT_TYPE_HINGE);

	return joint->set_hinge_flag(p_flag, p_enabled);
}

bool JoltPhysicsServer3D::hinge_joint_get_flag(RID p_joint, PS3DE::HingeJointFlag p_flag) const
{
	const JoltJoint3D* joint = joint_owner.get_or_null(p_joint);
	ERR_FAIL_NULL_V(joint, false);

	ERR_FAIL_COND_V(joint->get_type() != PS3DE::JOINT_TYPE_HINGE, false);

	return joint->get_hinge_flag(p_flag);
}

void JoltPhysicsServer3D::joint_make_slider(RID p_joint, RID p_body_a,
	const Transform3D& p_local_ref_a, RID p_body_b, const Transform3D& p_local_ref_b)
{
	JoltJoint3D* joint = joint_owner.get_or_null(p_joint);
	ERR_FAIL_NULL(joint);

	JoltBody3D* body_a = body_owner.get_or_null(p_body_a);
	ERR_FAIL_NULL(body_a);

	JoltBody3D* body_b = body_owner.get_or_null(p_body_b);
	ERR_FAIL_COND(body_a == body_b);

	joint->make_slider(body_a, body_b, p_local_ref_a, p_local_ref_b);
}

void JoltPhysicsServer3D::slider_joint_set_param(
	RID p_joint, PS3DE::SliderJointParam p_param, real_t p_value)
{
	JoltJoint3D* joint = joint_owner.get_or_null(p_joint);
	ERR_FAIL_NULL(joint);

	ERR_FAIL_COND(joint->get_type() != PS3DE::JOINT_TYPE_SLIDER);

	return joint->set_slider_param(p_param, (double)p_value);
}

real_t JoltPhysicsServer3D::slider_joint_get_param(
	RID p_joint, PS3DE::SliderJointParam p_param) const
{
	const JoltJoint3D* joint = joint_owner.get_or_null(p_joint);
	ERR_FAIL_NULL_V(joint, 0.0);

	ERR_FAIL_COND_V(joint->get_type() != PS3DE::JOINT_TYPE_SLIDER, 0.0);

	return (real_t)joint->get_slider_param(p_param);
}

void JoltPhysicsServer3D::joint_make_cone_twist(RID p_joint, RID p_body_a,
	const Transform3D& p_local_ref_a, RID p_body_b, const Transform3D& p_local_ref_b)
{
	JoltJoint3D* joint = joint_owner.get_or_null(p_joint);
	ERR_FAIL_NULL(joint);

	JoltBody3D* body_a = body_owner.get_or_null(p_body_a);
	ERR_FAIL_NULL(body_a);

	JoltBody3D* body_b = body_owner.get_or_null(p_body_b);
	ERR_FAIL_COND(body_a == body_b);

	joint->make_cone_twist(body_a, body_b, p_local_ref_a, p_local_ref_b);
}

void JoltPhysicsServer3D::cone_twist_joint_set_param(
	RID p_joint, PS3DE::ConeTwistJointParam p_param, real_t p_value)
{
	JoltJoint3D* joint = joint_owner.get_or_null(p_joint);
	ERR_FAIL_NULL(joint);

	ERR_FAIL_COND(joint->get_type() != PS3DE::JOINT_TYPE_CONE_TWIST);

	return joint->set_cone_twist_param(p_param, (double)p_value);
}

real_t JoltPhysicsServer3D::cone_twist_joint_get_param(
	RID p_joint, PS3DE::ConeTwistJointParam p_param) const
{
	const JoltJoint3D* joint = joint_owner.get_or_null(p_joint);
	ERR_FAIL_NULL_V(joint, 0.0);

	ERR_FAIL_COND_V(joint->get_type() != PS3DE::JOINT_TYPE_CONE_TWIST, 0.0);

	return (real_t)joint->get_cone_twist_param(p_param);
}

void JoltPhysicsServer3D::joint_make_generic_6dof(RID p_joint, RID p_body_a,
	const Transform3D& p_local_ref_a, RID p_body_b, const Transform3D& p_local_ref_b)
{
	JoltJoint3D* joint = joint_owner.get_or_null(p_joint);
	ERR_FAIL_NULL(joint);

	JoltBody3D* body_a = body_owner.get_or_null(p_body_a);
	ERR_FAIL_NULL(body_a);

	JoltBody3D* body_b = body_owner.get_or_null(p_body_b);
	ERR_FAIL_COND(body_a == body_b);

	joint->make_generic_6dof(body_a, body_b, p_local_ref_a, p_local_ref_b);
}

void JoltPhysicsServer3D::generic_6dof_joint_set_param(
	RID p_joint, Vector3::Axis p_axis, PS3DE::G6DOFJointAxisParam p_param, real_t p_value)
{
	JoltJoint3D* joint = joint_owner.get_or_null(p_joint);
	ERR_FAIL_NULL(joint);

	ERR_FAIL_COND(joint->get_type() != PS3DE::JOINT_TYPE_6DOF);

	return joint->set_6dof_param(p_axis, p_param, (double)p_value);
}

real_t JoltPhysicsServer3D::generic_6dof_joint_get_param(
	RID p_joint, Vector3::Axis p_axis, PS3DE::G6DOFJointAxisParam p_param) const
{
	const JoltJoint3D* joint = joint_owner.get_or_null(p_joint);
	ERR_FAIL_NULL_V(joint, 0.0);

	ERR_FAIL_COND_V(joint->get_type() != PS3DE::JOINT_TYPE_6DOF, 0.0);

	return (real_t)joint->get_6dof_param(p_axis, p_param);
}

void JoltPhysicsServer3D::generic_6dof_joint_set_flag(
	RID p_joint, Vector3::Axis p_axis, PS3DE::G6DOFJointAxisFlag p_flag, bool p_enable)
{
	JoltJoint3D* joint = joint_owner.get_or_null(p_joint);
	ERR_FAIL_NULL(joint);

	ERR_FAIL_COND(joint->get_type() != PS3DE::JOINT_TYPE_6DOF);

	return joint->set_6dof_flag(p_axis, p_flag, p_enable);
}

bool JoltPhysicsServer3D::generic_6dof_joint_get_flag(
	RID p_joint, Vector3::Axis p_axis, PS3DE::G6DOFJointAxisFlag p_flag) const
{
	const JoltJoint3D* joint = joint_owner.get_or_null(p_joint);
	ERR_FAIL_NULL_V(joint, false);

	ERR_FAIL_COND_V(joint->get_type() != PS3DE::JOINT_TYPE_6DOF, false);

	return joint->get_6dof_flag(p_axis, p_flag);
}

void JoltPhysicsServer3D::generic_6dof_joint_set_angular_target_rotation(
	RID p_joint, const Quaternion& p_target_rotation)
{
	JoltJoint3D* joint = joint_owner.get_or_null(p_joint);
	ERR_FAIL_NULL(joint);

	ERR_FAIL_COND(joint->get_type() != PS3DE::JOINT_TYPE_6DOF);

	joint->set_6dof_angular_target_rotation(p_target_rotation);
}

Quaternion JoltPhysicsServer3D::generic_6dof_joint_get_angular_target_rotation(RID p_joint) const
{
	const JoltJoint3D* joint = joint_owner.get_or_null(p_joint);
	ERR_FAIL_NULL_V(joint, Quaternion());

	ERR_FAIL_COND_V(joint->get_type() != PS3DE::JOINT_TYPE_6DOF, Quaternion());

	return joint->get_6dof_angular_target_rotation();
}

PS3DE::JointType JoltPhysicsServer3D::joint_get_type(RID p_joint) const
{
	const JoltJoint3D* joint = joint_owner.get_or_null(p_joint);
	ERR_FAIL_NULL_V(joint, PS3DE::JOINT_TYPE_PIN);

	return joint->get_type();
}

void JoltPhysicsServer3D::joint_set_solver_priority(RID p_joint, int p_priority)
{
	JoltJoint3D* joint = joint_owner.get_or_null(p_joint);
	ERR_FAIL_NULL(joint);

	joint->set_solver_priority(p_priority);
}

int JoltPhysicsServer3D::joint_get_solver_priority(RID p_joint) const
{
	const JoltJoint3D* joint = joint_owner.get_or_null(p_joint);
	ERR_FAIL_NULL_V(joint, 0);

	return joint->get_solver_priority();
}

void JoltPhysicsServer3D::joint_disable_collisions_between_bodies(RID p_joint, bool p_disable)
{
	JoltJoint3D* joint = joint_owner.get_or_null(p_joint);
	ERR_FAIL_NULL(joint);

	joint->set_collision_disabled(p_disable);
}

bool JoltPhysicsServer3D::joint_is_disabled_collisions_between_bodies(RID p_joint) const
{
	const JoltJoint3D* joint = joint_owner.get_or_null(p_joint);
	ERR_FAIL_NULL_V(joint, false);

	return joint->is_collision_disabled();
}
void JoltPhysicsServer3D::free_joint(JoltJoint3D* p_joint)
{
	ERR_FAIL_NULL(p_joint);

	joint_owner.free(p_joint->get_rid());
	memdelete(p_joint);
}

bool JoltPhysicsServer3D::joint_get_enabled(RID p_joint) const
{
	JoltJoint3D* joint = joint_owner.get_or_null(p_joint);
	ERR_FAIL_NULL_V(joint, false);

	return joint->is_enabled();
}

void JoltPhysicsServer3D::joint_set_enabled(RID p_joint, bool p_enabled)
{
	JoltJoint3D* joint = joint_owner.get_or_null(p_joint);
	ERR_FAIL_NULL(joint);

	joint->set_enabled(p_enabled);
}

int JoltPhysicsServer3D::joint_get_solver_velocity_iterations(RID p_joint)
{
	JoltJoint3D* joint = joint_owner.get_or_null(p_joint);
	ERR_FAIL_NULL_V(joint, 0);

	return joint->get_solver_velocity_iterations();
}

void JoltPhysicsServer3D::joint_set_solver_velocity_iterations(RID p_joint, int p_value)
{
	JoltJoint3D* joint = joint_owner.get_or_null(p_joint);
	ERR_FAIL_NULL(joint);

	return joint->set_solver_velocity_iterations(p_value);
}

int JoltPhysicsServer3D::joint_get_solver_position_iterations(RID p_joint)
{
	JoltJoint3D* joint = joint_owner.get_or_null(p_joint);
	ERR_FAIL_NULL_V(joint, 0);

	return joint->get_solver_position_iterations();
}

void JoltPhysicsServer3D::joint_set_solver_position_iterations(RID p_joint, int p_value)
{
	JoltJoint3D* joint = joint_owner.get_or_null(p_joint);
	ERR_FAIL_NULL(joint);

	return joint->set_solver_position_iterations(p_value);
}

float JoltPhysicsServer3D::pin_joint_get_applied_force(RID p_joint)
{
	JoltJoint3D* joint = joint_owner.get_or_null(p_joint);
	ERR_FAIL_NULL_V(joint, 0.0f);

	ERR_FAIL_COND_V(joint->get_type() != PS3DE::JOINT_TYPE_PIN, 0.0f);

	return joint->get_applied_force();
}

double JoltPhysicsServer3D::hinge_joint_get_jolt_param(
	RID p_joint, HingeJointParamJolt p_param) const
{
	JoltJoint3D* joint = joint_owner.get_or_null(p_joint);
	ERR_FAIL_NULL_V(joint, 0.0);

	ERR_FAIL_COND_V(joint->get_type() != PS3DE::JOINT_TYPE_HINGE, 0.0);

	return joint->get_hinge_jolt_param(p_param);
}

void JoltPhysicsServer3D::hinge_joint_set_jolt_param(
	RID p_joint, HingeJointParamJolt p_param, double p_value)
{
	JoltJoint3D* joint = joint_owner.get_or_null(p_joint);
	ERR_FAIL_NULL(joint);

	ERR_FAIL_COND(joint->get_type() != PS3DE::JOINT_TYPE_HINGE);

	return joint->set_hinge_jolt_param(p_param, p_value);
}

bool JoltPhysicsServer3D::hinge_joint_get_jolt_flag(RID p_joint, HingeJointFlagJolt p_flag) const
{
	const JoltJoint3D* joint = joint_owner.get_or_null(p_joint);
	ERR_FAIL_NULL_V(joint, false);

	ERR_FAIL_COND_V(joint->get_type() != PS3DE::JOINT_TYPE_HINGE, false);

	return joint->get_hinge_jolt_flag(p_flag);
}

void JoltPhysicsServer3D::hinge_joint_set_jolt_flag(
	RID p_joint, HingeJointFlagJolt p_flag, bool p_enabled)
{
	JoltJoint3D* joint = joint_owner.get_or_null(p_joint);
	ERR_FAIL_NULL(joint);

	ERR_FAIL_COND(joint->get_type() != PS3DE::JOINT_TYPE_HINGE);

	return joint->set_hinge_jolt_flag(p_flag, p_enabled);
}

float JoltPhysicsServer3D::hinge_joint_get_applied_force(RID p_joint)
{
	JoltJoint3D* joint = joint_owner.get_or_null(p_joint);
	ERR_FAIL_NULL_V(joint, 0.0f);

	ERR_FAIL_COND_V(joint->get_type() != PS3DE::JOINT_TYPE_HINGE, 0.0f);

	return joint->get_applied_force();
}

float JoltPhysicsServer3D::hinge_joint_get_applied_torque(RID p_joint)
{
	JoltJoint3D* joint = joint_owner.get_or_null(p_joint);
	ERR_FAIL_NULL_V(joint, 0.0f);

	ERR_FAIL_COND_V(joint->get_type() != PS3DE::JOINT_TYPE_HINGE, 0.0f);

	return joint->get_applied_torque();
}

double JoltPhysicsServer3D::slider_joint_get_jolt_param(
	RID p_joint, SliderJointParamJolt p_param) const
{
	JoltJoint3D* joint = joint_owner.get_or_null(p_joint);
	ERR_FAIL_NULL_V(joint, 0.0);

	ERR_FAIL_COND_V(joint->get_type() != PS3DE::JOINT_TYPE_SLIDER, 0.0);

	return joint->get_slider_jolt_param(p_param);
}

void JoltPhysicsServer3D::slider_joint_set_jolt_param(
	RID p_joint, SliderJointParamJolt p_param, double p_value)
{
	JoltJoint3D* joint = joint_owner.get_or_null(p_joint);
	ERR_FAIL_NULL(joint);

	ERR_FAIL_COND(joint->get_type() != PS3DE::JOINT_TYPE_SLIDER);

	return joint->set_slider_jolt_param(p_param, p_value);
}

bool JoltPhysicsServer3D::slider_joint_get_jolt_flag(RID p_joint, SliderJointFlagJolt p_flag) const
{
	const JoltJoint3D* joint = joint_owner.get_or_null(p_joint);
	ERR_FAIL_NULL_V(joint, false);

	ERR_FAIL_COND_V(joint->get_type() != PS3DE::JOINT_TYPE_SLIDER, false);

	return joint->get_slider_jolt_flag(p_flag);
}

void JoltPhysicsServer3D::slider_joint_set_jolt_flag(
	RID p_joint, SliderJointFlagJolt p_flag, bool p_enabled)
{
	JoltJoint3D* joint = joint_owner.get_or_null(p_joint);
	ERR_FAIL_NULL(joint);

	ERR_FAIL_COND(joint->get_type() != PS3DE::JOINT_TYPE_SLIDER);

	return joint->set_slider_jolt_flag(p_flag, p_enabled);
}

float JoltPhysicsServer3D::slider_joint_get_applied_force(RID p_joint)
{
	JoltJoint3D* joint = joint_owner.get_or_null(p_joint);
	ERR_FAIL_NULL_V(joint, 0.0f);

	ERR_FAIL_COND_V(joint->get_type() != PS3DE::JOINT_TYPE_SLIDER, 0.0f);

	return joint->get_applied_force();
}

float JoltPhysicsServer3D::slider_joint_get_applied_torque(RID p_joint)
{
	JoltJoint3D* joint = joint_owner.get_or_null(p_joint);
	ERR_FAIL_NULL_V(joint, 0.0f);

	ERR_FAIL_COND_V(joint->get_type() != PS3DE::JOINT_TYPE_SLIDER, 0.0f);

	return joint->get_applied_torque();
}

double JoltPhysicsServer3D::cone_twist_joint_get_jolt_param(
	RID p_joint, ConeTwistJointParamJolt p_param) const
{
	JoltJoint3D* joint = joint_owner.get_or_null(p_joint);
	ERR_FAIL_NULL_V(joint, 0.0);

	ERR_FAIL_COND_V(joint->get_type() != PS3DE::JOINT_TYPE_CONE_TWIST, 0.0);

	return joint->get_cone_twist_jolt_param(p_param);
}

void JoltPhysicsServer3D::cone_twist_joint_set_jolt_param(
	RID p_joint, ConeTwistJointParamJolt p_param, double p_value)
{
	JoltJoint3D* joint = joint_owner.get_or_null(p_joint);
	ERR_FAIL_NULL(joint);

	ERR_FAIL_COND(joint->get_type() != PS3DE::JOINT_TYPE_CONE_TWIST);

	return joint->set_cone_twist_jolt_param(p_param, p_value);
}

bool JoltPhysicsServer3D::cone_twist_joint_get_jolt_flag(
	RID p_joint, ConeTwistJointFlagJolt p_flag) const
{
	const JoltJoint3D* joint = joint_owner.get_or_null(p_joint);
	ERR_FAIL_NULL_V(joint, false);

	ERR_FAIL_COND_V(joint->get_type() != PS3DE::JOINT_TYPE_CONE_TWIST, false);

	return joint->get_cone_twist_jolt_flag(p_flag);
}

void JoltPhysicsServer3D::cone_twist_joint_set_jolt_flag(
	RID p_joint, ConeTwistJointFlagJolt p_flag, bool p_enabled)
{
	JoltJoint3D* joint = joint_owner.get_or_null(p_joint);
	ERR_FAIL_NULL(joint);

	ERR_FAIL_COND(joint->get_type() != PS3DE::JOINT_TYPE_CONE_TWIST);

	return joint->set_cone_twist_jolt_flag(p_flag, p_enabled);
}

float JoltPhysicsServer3D::cone_twist_joint_get_applied_force(RID p_joint)
{
	JoltJoint3D* joint = joint_owner.get_or_null(p_joint);
	ERR_FAIL_NULL_V(joint, 0.0f);

	ERR_FAIL_COND_V(joint->get_type() != PS3DE::JOINT_TYPE_CONE_TWIST, 0.0f);

	return joint->get_applied_force();
}

float JoltPhysicsServer3D::cone_twist_joint_get_applied_torque(RID p_joint)
{
	JoltJoint3D* joint = joint_owner.get_or_null(p_joint);
	ERR_FAIL_NULL_V(joint, 0.0f);

	ERR_FAIL_COND_V(joint->get_type() != PS3DE::JOINT_TYPE_CONE_TWIST, 0.0f);

	return joint->get_applied_torque();
}

double JoltPhysicsServer3D::generic_6dof_joint_get_jolt_param(
	RID p_joint, Vector3::Axis p_axis, G6DOFJointAxisParamJolt p_param) const
{
	JoltJoint3D* joint = joint_owner.get_or_null(p_joint);
	ERR_FAIL_NULL_V(joint, 0.0);

	ERR_FAIL_COND_V(joint->get_type() != PS3DE::JOINT_TYPE_6DOF, 0.0);

	return joint->get_6dof_jolt_param(p_axis, p_param);
}

void JoltPhysicsServer3D::generic_6dof_joint_set_jolt_param(
	RID p_joint, Vector3::Axis p_axis, G6DOFJointAxisParamJolt p_param, double p_value)
{
	JoltJoint3D* joint = joint_owner.get_or_null(p_joint);
	ERR_FAIL_NULL(joint);

	ERR_FAIL_COND(joint->get_type() != PS3DE::JOINT_TYPE_6DOF);

	return joint->set_6dof_jolt_param(p_axis, p_param, p_value);
}

bool JoltPhysicsServer3D::generic_6dof_joint_get_jolt_flag(
	RID p_joint, Vector3::Axis p_axis, G6DOFJointAxisFlagJolt p_flag) const
{
	const JoltJoint3D* joint = joint_owner.get_or_null(p_joint);
	ERR_FAIL_NULL_V(joint, false);

	ERR_FAIL_COND_V(joint->get_type() != PS3DE::JOINT_TYPE_6DOF, false);

	return joint->get_6dof_jolt_flag(p_axis, p_flag);
}

void JoltPhysicsServer3D::generic_6dof_joint_set_jolt_flag(
	RID p_joint, Vector3::Axis p_axis, G6DOFJointAxisFlagJolt p_flag, bool p_enabled)
{
	JoltJoint3D* joint = joint_owner.get_or_null(p_joint);
	ERR_FAIL_NULL(joint);

	ERR_FAIL_COND(joint->get_type() != PS3DE::JOINT_TYPE_6DOF);

	return joint->set_6dof_jolt_flag(p_axis, p_flag, p_enabled);
}

float JoltPhysicsServer3D::generic_6dof_joint_get_applied_force(RID p_joint)
{
	JoltJoint3D* joint = joint_owner.get_or_null(p_joint);
	ERR_FAIL_NULL_V(joint, 0.0f);

	ERR_FAIL_COND_V(joint->get_type() != PS3DE::JOINT_TYPE_6DOF, 0.0f);

	return joint->get_applied_force();
}

float JoltPhysicsServer3D::generic_6dof_joint_get_applied_torque(RID p_joint)
{
	JoltJoint3D* joint = joint_owner.get_or_null(p_joint);
	ERR_FAIL_NULL_V(joint, 0.0f);

	ERR_FAIL_COND_V(joint->get_type() != PS3DE::JOINT_TYPE_6DOF, 0.0f);

	return joint->get_applied_torque();
}

#include "servers/display/display_server.hh"

#include <Jolt/Physics/Constraints/FixedConstraint.h>
#include <Jolt/Physics/Constraints/HingeConstraint.h>
#include <Jolt/Physics/Constraints/PointConstraint.h>
#include <Jolt/Physics/Constraints/SixDOFConstraint.h>
#include <Jolt/Physics/Constraints/SliderConstraint.h>
#include <Jolt/Physics/Constraints/SwingTwistConstraint.h>

namespace {

constexpr double PIN_DEFAULT_BIAS = 0.3;
constexpr double PIN_DEFAULT_DAMPING = 1.0;
constexpr double PIN_DEFAULT_IMPULSE_CLAMP = 0.0;

constexpr double HINGE_DEFAULT_BIAS = 0.3;
constexpr double HINGE_DEFAULT_LIMIT_BIAS = 0.3;
constexpr double HINGE_DEFAULT_SOFTNESS = 0.9;
constexpr double HINGE_DEFAULT_RELAXATION = 1.0;

constexpr double SLIDER_DEFAULT_LINEAR_LIMIT_SOFTNESS = 1.0;
constexpr double SLIDER_DEFAULT_LINEAR_LIMIT_RESTITUTION = 0.7;
constexpr double SLIDER_DEFAULT_LINEAR_LIMIT_DAMPING = 1.0;
constexpr double SLIDER_DEFAULT_LINEAR_MOTION_SOFTNESS = 1.0;
constexpr double SLIDER_DEFAULT_LINEAR_MOTION_RESTITUTION = 0.7;
constexpr double SLIDER_DEFAULT_LINEAR_MOTION_DAMPING = 0.0;
constexpr double SLIDER_DEFAULT_LINEAR_ORTHO_SOFTNESS = 1.0;
constexpr double SLIDER_DEFAULT_LINEAR_ORTHO_RESTITUTION = 0.7;
constexpr double SLIDER_DEFAULT_LINEAR_ORTHO_DAMPING = 1.0;
constexpr double SLIDER_DEFAULT_ANGULAR_LIMIT_UPPER = 0.0;
constexpr double SLIDER_DEFAULT_ANGULAR_LIMIT_LOWER = 0.0;
constexpr double SLIDER_DEFAULT_ANGULAR_LIMIT_SOFTNESS = 1.0;
constexpr double SLIDER_DEFAULT_ANGULAR_LIMIT_RESTITUTION = 0.7;
constexpr double SLIDER_DEFAULT_ANGULAR_LIMIT_DAMPING = 0.0;
constexpr double SLIDER_DEFAULT_ANGULAR_MOTION_SOFTNESS = 1.0;
constexpr double SLIDER_DEFAULT_ANGULAR_MOTION_RESTITUTION = 0.7;
constexpr double SLIDER_DEFAULT_ANGULAR_MOTION_DAMPING = 1.0;
constexpr double SLIDER_DEFAULT_ANGULAR_ORTHO_SOFTNESS = 1.0;
constexpr double SLIDER_DEFAULT_ANGULAR_ORTHO_RESTITUTION = 0.7;
constexpr double SLIDER_DEFAULT_ANGULAR_ORTHO_DAMPING = 1.0;

constexpr double CONE_TWIST_DEFAULT_BIAS = 0.3;
constexpr double CONE_TWIST_DEFAULT_SOFTNESS = 0.8;
constexpr double CONE_TWIST_DEFAULT_RELAXATION = 1.0;

constexpr double G6DOF_DEFAULT_LINEAR_LIMIT_SOFTNESS = 0.7;
constexpr double G6DOF_DEFAULT_LINEAR_RESTITUTION = 0.5;
constexpr double G6DOF_DEFAULT_LINEAR_DAMPING = 1.0;
constexpr double G6DOF_DEFAULT_ANGULAR_LIMIT_SOFTNESS = 0.5;
constexpr double G6DOF_DEFAULT_ANGULAR_DAMPING = 1.0;
constexpr double G6DOF_DEFAULT_ANGULAR_RESTITUTION = 0.0;
constexpr double G6DOF_DEFAULT_ANGULAR_FORCE_LIMIT = 0.0;
constexpr double G6DOF_DEFAULT_ANGULAR_ERP = 0.5;

double estimate_physics_step() {
	const double step = 1.0 / Engine::get_user_physics_ticks_per_second();
	const double step_scaled = step * Engine::get_effective_time_scale();

	return step_scaled;
}

} // namespace

// ---------------------------------------------------------------------------
// JoltJoint3D Common Methods
// ---------------------------------------------------------------------------

void JoltJoint3D::_wake_up_bodies() {
	if (body_a != nullptr) {
		_jolt_body_wake_up(body_a);
	}

	if (body_b != nullptr) {
		_jolt_body_wake_up(body_b);
	}
}

void JoltJoint3D::_update_enabled() {
	if (jolt_ref != nullptr) {
		jolt_ref->SetEnabled(enabled);
	}
}

void JoltJoint3D::_update_iterations() {
	if (jolt_ref != nullptr) {
		jolt_ref->SetNumVelocityStepsOverride((JPH::uint)velocity_iterations);
		jolt_ref->SetNumPositionStepsOverride((JPH::uint)position_iterations);
	}
}

void JoltJoint3D::_update_priority() {
	if (jolt_ref != nullptr) {
		jolt_ref->SetConstraintPriority((JPH::uint)solver_priority);
	}
}

void JoltJoint3D::_update_joint() {
	_update_enabled();
	_update_iterations();
	_update_priority();
}

void JoltJoint3D::_enabled_changed() {
	_update_enabled();
	_wake_up_bodies();
}

void JoltJoint3D::_iterations_changed() {
	_update_iterations();
	_wake_up_bodies();
}

String JoltJoint3D::_bodies_to_string() const {
	return vformat("'%s' and '%s'", body_a != nullptr ? _jolt_body_to_string(body_a) : "<unknown>",
			body_b != nullptr ? _jolt_body_to_string(body_b) : "<World>");
}

void JoltJoint3D::_reconfigure(PS3DE::JointType p_type, JoltBody3D *p_body_a, JoltBody3D *p_body_b, const Transform3D &p_local_ref_a, const Transform3D &p_local_ref_b) {
	destroy();

	if (body_a != nullptr) {
		_jolt_body_remove_joint(body_a, this);
	}

	if (body_b != nullptr) {
		_jolt_body_remove_joint(body_b, this);
	}

	joint_type = p_type;
	velocity_iterations = 0;
	position_iterations = 0;
	solver_priority = 1;
	body_a = p_body_a;
	body_b = p_body_b;
	local_ref_a = p_local_ref_a;
	local_ref_b = p_local_ref_b;

	for (int i = 0; i < AXIS_COUNT; i++) {
		limit_lower[i] = 0.0;
		limit_upper[i] = 0.0;
		limit_spring_frequency[i] = 0.0;
		limit_spring_damping[i] = 0.0;
		motor_speed[i] = 0.0;
		motor_limit[i] = FLT_MAX;
		spring_stiffness[i] = 0.0;
		spring_frequency[i] = 0.0;
		spring_damping[i] = 0.0;
		spring_equilibrium[i] = 0.0;
		drive_limit[i] = FLT_MAX;
		drive_limit_set[i] = false;
		limit_enabled[i] = false;
		limit_spring_enabled[i] = false;
		motor_enabled[i] = false;
		spring_enabled[i] = false;
		spring_use_frequency[i] = false;
	}
	angular_target_rotation = Quaternion();
	has_angular_target_rotation = false;
	if (joint_type == PS3DE::JOINT_TYPE_SLIDER) {
		limit_enabled[0] = true;
	} else if (joint_type == PS3DE::JOINT_TYPE_CONE_TWIST) {
		limit_enabled[0] = true;
		limit_enabled[1] = true;
	}

	if (body_a != nullptr) {
		_jolt_body_add_joint(body_a, this);
	}

	if (body_b != nullptr) {
		_jolt_body_add_joint(body_b, this);
	}

	rebuild();
}

JoltJoint3D::~JoltJoint3D() {
	if (body_a != nullptr) {
		_jolt_body_remove_joint(body_a, this);
	}

	if (body_b != nullptr) {
		_jolt_body_remove_joint(body_b, this);
	}

	destroy();
}

JoltSpace3D *JoltJoint3D::get_space() const {
	if (body_a != nullptr && body_b != nullptr) {
		JoltSpace3D *space_a = _jolt_body_get_space(body_a);
		JoltSpace3D *space_b = _jolt_body_get_space(body_b);

		if (space_a == nullptr || space_b == nullptr) {
			return nullptr;
		}

		ERR_FAIL_COND_V_MSG(space_a != space_b, nullptr,
				vformat("Joint was found to connect bodies in different physics spaces. This joint "
						"will effectively be disabled. This joint connects %s.",
						_bodies_to_string()));

		return space_a;
	} else if (body_a != nullptr) {
		return _jolt_body_get_space(body_a);
	} else if (body_b != nullptr) {
		return _jolt_body_get_space(body_b);
	}

	return nullptr;
}

void JoltJoint3D::set_enabled(bool p_enabled) {
	if (enabled == p_enabled) {
		return;
	}

	enabled = p_enabled;

	_enabled_changed();
}

void JoltJoint3D::set_solver_priority(int p_priority) {
	p_priority = MAX(0, p_priority);

	if (solver_priority == p_priority) {
		return;
	}

	solver_priority = p_priority;

	_update_priority();
}

void JoltJoint3D::set_solver_velocity_iterations(int p_iterations) {
	if (velocity_iterations == p_iterations) {
		return;
	}

	velocity_iterations = p_iterations;

	_iterations_changed();
}

void JoltJoint3D::set_solver_position_iterations(int p_iterations) {
	if (position_iterations == p_iterations) {
		return;
	}

	position_iterations = p_iterations;

	_iterations_changed();
}

void JoltJoint3D::set_collision_disabled(bool p_disabled) {
	collision_disabled = p_disabled;

	if (body_a == nullptr || body_b == nullptr) {
		return;
	}

	JoltPhysicsServer3D *physics_server = PhysicsServer3D::get_driver();
	ERR_FAIL_NULL(physics_server);

	if (collision_disabled) {
		physics_server->body_add_collision_exception(_jolt_body_get_rid(body_a), _jolt_body_get_rid(body_b));
		physics_server->body_add_collision_exception(_jolt_body_get_rid(body_b), _jolt_body_get_rid(body_a));
	} else {
		physics_server->body_remove_collision_exception(_jolt_body_get_rid(body_a), _jolt_body_get_rid(body_b));
		physics_server->body_remove_collision_exception(_jolt_body_get_rid(body_b), _jolt_body_get_rid(body_a));
	}
}

void JoltJoint3D::clear() {
	destroy();

	if (body_a != nullptr) {
		_jolt_body_remove_joint(body_a, this);
		body_a = nullptr;
	}

	if (body_b != nullptr) {
		_jolt_body_remove_joint(body_b, this);
		body_b = nullptr;
	}

	joint_type = PS3DE::JOINT_TYPE_MAX;
	enabled = true;
	collision_disabled = false;
	velocity_iterations = 0;
	position_iterations = 0;
	solver_priority = 1;
	local_ref_a = Transform3D();
	local_ref_b = Transform3D();

	for (int i = 0; i < AXIS_COUNT; i++) {
		limit_lower[i] = 0.0;
		limit_upper[i] = 0.0;
		limit_spring_frequency[i] = 0.0;
		limit_spring_damping[i] = 0.0;
		motor_speed[i] = 0.0;
		motor_limit[i] = FLT_MAX;
		spring_stiffness[i] = 0.0;
		spring_frequency[i] = 0.0;
		spring_damping[i] = 0.0;
		spring_equilibrium[i] = 0.0;
		drive_limit[i] = FLT_MAX;
		drive_limit_set[i] = false;
		limit_enabled[i] = false;
		limit_spring_enabled[i] = false;
		motor_enabled[i] = false;
		spring_enabled[i] = false;
		spring_use_frequency[i] = false;
	}
	angular_target_rotation = Quaternion();
	has_angular_target_rotation = false;
	if (joint_type == PS3DE::JOINT_TYPE_SLIDER) {
		limit_enabled[0] = true;
	} else if (joint_type == PS3DE::JOINT_TYPE_CONE_TWIST) {
		limit_enabled[0] = true;
		limit_enabled[1] = true;
	}
}

void JoltJoint3D::make_pin(JoltBody3D *p_body_a, JoltBody3D *p_body_b, const Vector3 &p_local_a, const Vector3 &p_local_b) {
	_reconfigure(PS3DE::JOINT_TYPE_PIN, p_body_a, p_body_b, Transform3D({}, p_local_a), Transform3D({}, p_local_b));
}

void JoltJoint3D::make_hinge(JoltBody3D *p_body_a, JoltBody3D *p_body_b, const Transform3D &p_local_ref_a, const Transform3D &p_local_ref_b) {
	_reconfigure(PS3DE::JOINT_TYPE_HINGE, p_body_a, p_body_b, p_local_ref_a, p_local_ref_b);
}

void JoltJoint3D::make_slider(JoltBody3D *p_body_a, JoltBody3D *p_body_b, const Transform3D &p_local_ref_a, const Transform3D &p_local_ref_b) {
	_reconfigure(PS3DE::JOINT_TYPE_SLIDER, p_body_a, p_body_b, p_local_ref_a, p_local_ref_b);
}

void JoltJoint3D::make_cone_twist(JoltBody3D *p_body_a, JoltBody3D *p_body_b, const Transform3D &p_local_ref_a, const Transform3D &p_local_ref_b) {
	_reconfigure(PS3DE::JOINT_TYPE_CONE_TWIST, p_body_a, p_body_b, p_local_ref_a, p_local_ref_b);
}

void JoltJoint3D::make_generic_6dof(JoltBody3D *p_body_a, JoltBody3D *p_body_b, const Transform3D &p_local_ref_a, const Transform3D &p_local_ref_b) {
	_reconfigure(PS3DE::JOINT_TYPE_6DOF, p_body_a, p_body_b, p_local_ref_a, p_local_ref_b);
}

void JoltJoint3D::destroy() {
	if (jolt_ref == nullptr) {
		return;
	}

	JoltSpace3D *space = get_space();

	if (space != nullptr) {
		_jolt_space_remove_joint(space, this);
	}

	jolt_ref = nullptr;
}

void JoltJoint3D::rebuild() {
	switch (joint_type) {
		case PS3DE::JOINT_TYPE_PIN:
			_rebuild_pin();
			break;
		case PS3DE::JOINT_TYPE_HINGE:
			_rebuild_hinge();
			break;
		case PS3DE::JOINT_TYPE_SLIDER:
			_rebuild_slider();
			break;
		case PS3DE::JOINT_TYPE_CONE_TWIST:
			_rebuild_cone_twist();
			break;
		case PS3DE::JOINT_TYPE_6DOF:
			_rebuild_6dof();
			break;
		default:
			break;
	}
}

void JoltJoint3D::_shift_reference_frames(const Vector3 &p_linear_shift, const Vector3 &p_angular_shift, Transform3D &r_shifted_ref_a, Transform3D &r_shifted_ref_b) {
}

JPH::Constraint *JoltJoint3D::_build_fixed(JPH::Body *p_jolt_body_a, JPH::Body *p_jolt_body_b, const Transform3D &p_shifted_ref_a, const Transform3D &p_shifted_ref_b) {
	JPH::FixedConstraintSettings constraint_settings;

	constraint_settings.mSpace = JPH::EConstraintSpace::LocalToBodyCOM;
	constraint_settings.mAutoDetectPoint = false;
	constraint_settings.mPoint1 = to_jolt_r(p_shifted_ref_a.origin);
	constraint_settings.mAxisX1 = to_jolt(p_shifted_ref_a.basis.get_column(Vector3::AXIS_X));
	constraint_settings.mAxisY1 = to_jolt(p_shifted_ref_a.basis.get_column(Vector3::AXIS_Y));
	constraint_settings.mPoint2 = to_jolt_r(p_shifted_ref_b.origin);
	constraint_settings.mAxisX2 = to_jolt(p_shifted_ref_b.basis.get_column(Vector3::AXIS_X));
	constraint_settings.mAxisY2 = to_jolt(p_shifted_ref_b.basis.get_column(Vector3::AXIS_Y));

	if (p_jolt_body_a == nullptr) {
		return constraint_settings.Create(JPH::Body::sFixedToWorld, *p_jolt_body_b);
	} else if (p_jolt_body_b == nullptr) {
		return constraint_settings.Create(*p_jolt_body_a, JPH::Body::sFixedToWorld);
	} else {
		return constraint_settings.Create(*p_jolt_body_a, *p_jolt_body_b);
	}
}

float JoltJoint3D::get_applied_force() const {
	ERR_FAIL_NULL_V(jolt_ref, 0.0f);

	JoltSpace3D *space = get_space();
	ERR_FAIL_NULL_V(space, 0.0f);

	const float last_step = _jolt_space_get_last_step(space);
	if (unlikely(last_step == 0.0f)) {
		return 0.0f;
	}

	switch (joint_type) {
		case PS3DE::JOINT_TYPE_PIN: {
			JPH::PointConstraint *constraint = static_cast<JPH::PointConstraint *>(jolt_ref.GetPtr());
			return constraint->GetTotalLambdaPosition().Length() / last_step;
		}
		case PS3DE::JOINT_TYPE_HINGE: {
			if (_is_hinge_fixed()) {
				JPH::FixedConstraint *constraint = static_cast<JPH::FixedConstraint *>(jolt_ref.GetPtr());
				return constraint->GetTotalLambdaPosition().Length() / last_step;
			} else {
				JPH::HingeConstraint *constraint = static_cast<JPH::HingeConstraint *>(jolt_ref.GetPtr());
				const JPH::Vec3 total_lambda = JPH::Vec3(
						constraint->GetTotalLambdaRotation()[0],
						constraint->GetTotalLambdaRotation()[1],
						constraint->GetTotalLambdaRotationLimits() + constraint->GetTotalLambdaMotor());
				return total_lambda.Length() / last_step;
			}
		}
		case PS3DE::JOINT_TYPE_SLIDER: {
			if (_is_slider_fixed()) {
				JPH::FixedConstraint *constraint = static_cast<JPH::FixedConstraint *>(jolt_ref.GetPtr());
				return constraint->GetTotalLambdaPosition().Length() / last_step;
			} else {
				JPH::SliderConstraint *constraint = static_cast<JPH::SliderConstraint *>(jolt_ref.GetPtr());
				const JPH::Vec3 total_lambda = JPH::Vec3(
						constraint->GetTotalLambdaPosition()[0],
						constraint->GetTotalLambdaPosition()[1],
						constraint->GetTotalLambdaPositionLimits() + constraint->GetTotalLambdaMotor());
				return total_lambda.Length() / last_step;
			}
		}
		case PS3DE::JOINT_TYPE_CONE_TWIST: {
			JPH::SwingTwistConstraint *constraint = static_cast<JPH::SwingTwistConstraint *>(jolt_ref.GetPtr());
			return constraint->GetTotalLambdaPosition().Length() / last_step;
		}
		case PS3DE::JOINT_TYPE_6DOF: {
			JPH::SixDOFConstraint *constraint = static_cast<JPH::SixDOFConstraint *>(jolt_ref.GetPtr());
			const JPH::Vec3 total_lambda = constraint->GetTotalLambdaPosition() + constraint->GetTotalLambdaMotorTranslation();
			return total_lambda.Length() / last_step;
		}
		default:
			return 0.0f;
	}
}

float JoltJoint3D::get_applied_torque() const {
	ERR_FAIL_NULL_V(jolt_ref, 0.0f);

	JoltSpace3D *space = get_space();
	ERR_FAIL_NULL_V(space, 0.0f);

	const float last_step = _jolt_space_get_last_step(space);
	if (unlikely(last_step == 0.0f)) {
		return 0.0f;
	}

	switch (joint_type) {
		case PS3DE::JOINT_TYPE_HINGE: {
			if (_is_hinge_fixed()) {
				JPH::FixedConstraint *constraint = static_cast<JPH::FixedConstraint *>(jolt_ref.GetPtr());
				return constraint->GetTotalLambdaRotation().Length() / last_step;
			} else {
				JPH::HingeConstraint *constraint = static_cast<JPH::HingeConstraint *>(jolt_ref.GetPtr());
				return constraint->GetTotalLambdaRotation().Length() / last_step;
			}
		}
		case PS3DE::JOINT_TYPE_SLIDER: {
			if (_is_slider_fixed()) {
				JPH::FixedConstraint *constraint = static_cast<JPH::FixedConstraint *>(jolt_ref.GetPtr());
				return constraint->GetTotalLambdaRotation().Length() / last_step;
			} else {
				JPH::SliderConstraint *constraint = static_cast<JPH::SliderConstraint *>(jolt_ref.GetPtr());
				return constraint->GetTotalLambdaRotation().Length() / last_step;
			}
		}
		case PS3DE::JOINT_TYPE_CONE_TWIST: {
			JPH::SwingTwistConstraint *constraint = static_cast<JPH::SwingTwistConstraint *>(jolt_ref.GetPtr());
			const JPH::Vec3 swing_twist_lambda = JPH::Vec3(
					constraint->GetTotalLambdaTwist(),
					constraint->GetTotalLambdaSwingY(),
					constraint->GetTotalLambdaSwingZ());
			const float total_lambda = swing_twist_lambda.Length() + constraint->GetTotalLambdaMotor().Length();
			return total_lambda / last_step;
		}
		case PS3DE::JOINT_TYPE_6DOF: {
			JPH::SixDOFConstraint *constraint = static_cast<JPH::SixDOFConstraint *>(jolt_ref.GetPtr());
			const JPH::Vec3 total_lambda = constraint->GetTotalLambdaRotation() + constraint->GetTotalLambdaMotorRotation();
			return total_lambda.Length() / last_step;
		}
		default:
			return 0.0f;
	}
}

// ---------------------------------------------------------------------------
// JoltJoint3D Pin Joint
// ---------------------------------------------------------------------------

JPH::Constraint *JoltJoint3D::_build_pin(JPH::Body *p_jolt_body_a, JPH::Body *p_jolt_body_b, const Transform3D &p_shifted_ref_a, const Transform3D &p_shifted_ref_b) {
	JPH::PointConstraintSettings constraint_settings;
	constraint_settings.mSpace = JPH::EConstraintSpace::LocalToBodyCOM;
	constraint_settings.mPoint1 = to_jolt_r(p_shifted_ref_a.origin);
	constraint_settings.mPoint2 = to_jolt_r(p_shifted_ref_b.origin);

	if (p_jolt_body_a == nullptr) {
		return constraint_settings.Create(JPH::Body::sFixedToWorld, *p_jolt_body_b);
	} else if (p_jolt_body_b == nullptr) {
		return constraint_settings.Create(*p_jolt_body_a, JPH::Body::sFixedToWorld);
	} else {
		return constraint_settings.Create(*p_jolt_body_a, *p_jolt_body_b);
	}
}

void JoltJoint3D::_pin_points_changed() {
	rebuild();
	_wake_up_bodies();
}

void JoltJoint3D::set_pin_local_a(const Vector3 &p_local_a) {
	local_ref_a = Transform3D({}, p_local_a);
	_pin_points_changed();
}

void JoltJoint3D::set_pin_local_b(const Vector3 &p_local_b) {
	local_ref_b = Transform3D({}, p_local_b);
	_pin_points_changed();
}

double JoltJoint3D::get_pin_param(PS3DE::PinJointParam p_param) const {
	switch (p_param) {
		case PS3DE::PIN_JOINT_BIAS: {
			return PIN_DEFAULT_BIAS;
		}
		case PS3DE::PIN_JOINT_DAMPING: {
			return PIN_DEFAULT_DAMPING;
		}
		case PS3DE::PIN_JOINT_IMPULSE_CLAMP: {
			return PIN_DEFAULT_IMPULSE_CLAMP;
		}
		default: {
			ERR_FAIL_V_MSG(0.0, vformat("Unhandled pin joint parameter: '%d'. This should not happen. Please report this.", p_param));
		}
	}
}

void JoltJoint3D::set_pin_param(PS3DE::PinJointParam p_param, double p_value) {
	switch (p_param) {
		case PS3DE::PIN_JOINT_BIAS: {
			if (!Math::is_equal_approx(p_value, PIN_DEFAULT_BIAS)) {
				WARN_PRINT(vformat("Pin joint bias is not supported when using Jolt Physics. Any such value will be ignored. This joint connects %s.", _bodies_to_string()));
			}
		} break;
		case PS3DE::PIN_JOINT_DAMPING: {
			if (!Math::is_equal_approx(p_value, PIN_DEFAULT_DAMPING)) {
				WARN_PRINT(vformat("Pin joint damping is not supported when using Jolt Physics. Any such value will be ignored. This joint connects %s.", _bodies_to_string()));
			}
		} break;
		case PS3DE::PIN_JOINT_IMPULSE_CLAMP: {
			if (!Math::is_equal_approx(p_value, PIN_DEFAULT_IMPULSE_CLAMP)) {
				WARN_PRINT(vformat("Pin joint impulse clamp is not supported when using Jolt Physics. Any such value will be ignored. This joint connects %s.", _bodies_to_string()));
			}
		} break;
		default: {
			ERR_FAIL_MSG(vformat("Unhandled pin joint parameter: '%d'. This should not happen. Please report this.", p_param));
		} break;
	}
}

void JoltJoint3D::_rebuild_pin() {
	destroy();

	JoltSpace3D *space = get_space();
	if (space == nullptr) {
		return;
	}

	JPH::Body *jolt_body_a = body_a != nullptr ? _jolt_body_get_jolt_body(body_a) : nullptr;
	JPH::Body *jolt_body_b = body_b != nullptr ? _jolt_body_get_jolt_body(body_b) : nullptr;
	ERR_FAIL_COND(jolt_body_a == nullptr && jolt_body_b == nullptr);

	Transform3D shifted_ref_a;
	Transform3D shifted_ref_b;

	_shift_reference_frames(Vector3(), Vector3(), shifted_ref_a, shifted_ref_b);

	jolt_ref = _build_pin(jolt_body_a, jolt_body_b, shifted_ref_a, shifted_ref_b);

	_jolt_space_add_joint(space, this);

	_update_joint();
}

// ---------------------------------------------------------------------------
// JoltJoint3D Hinge Joint
// ---------------------------------------------------------------------------

JPH::Constraint *JoltJoint3D::_build_hinge(JPH::Body *p_jolt_body_a, JPH::Body *p_jolt_body_b, const Transform3D &p_shifted_ref_a, const Transform3D &p_shifted_ref_b, float p_limit) const {
	JPH::HingeConstraintSettings constraint_settings;

	constraint_settings.mSpace = JPH::EConstraintSpace::LocalToBodyCOM;
	constraint_settings.mPoint1 = to_jolt_r(p_shifted_ref_a.origin);
	constraint_settings.mHingeAxis1 = to_jolt(p_shifted_ref_a.basis.get_column(Vector3::AXIS_Z));
	constraint_settings.mNormalAxis1 = to_jolt(p_shifted_ref_a.basis.get_column(Vector3::AXIS_X));
	constraint_settings.mPoint2 = to_jolt_r(p_shifted_ref_b.origin);
	constraint_settings.mHingeAxis2 = to_jolt(p_shifted_ref_b.basis.get_column(Vector3::AXIS_Z));
	constraint_settings.mNormalAxis2 = to_jolt(p_shifted_ref_b.basis.get_column(Vector3::AXIS_X));
	constraint_settings.mLimitsMin = -p_limit;
	constraint_settings.mLimitsMax = p_limit;

	if (limit_spring_enabled[0]) {
		constraint_settings.mLimitsSpringSettings.mFrequency = (float)limit_spring_frequency[0];
		constraint_settings.mLimitsSpringSettings.mDamping = (float)limit_spring_damping[0];
	}

	if (p_jolt_body_a == nullptr) {
		return constraint_settings.Create(JPH::Body::sFixedToWorld, *p_jolt_body_b);
	} else if (p_jolt_body_b == nullptr) {
		return constraint_settings.Create(*p_jolt_body_a, JPH::Body::sFixedToWorld);
	} else {
		return constraint_settings.Create(*p_jolt_body_a, *p_jolt_body_b);
	}
}

void JoltJoint3D::_update_hinge_motor_state() {
	if (unlikely(_is_hinge_fixed())) {
		return;
	}

	if (JPH::HingeConstraint *constraint = static_cast<JPH::HingeConstraint *>(jolt_ref.GetPtr())) {
		constraint->SetMotorState(motor_enabled[0] ? JPH::EMotorState::Velocity : JPH::EMotorState::Off);
	}
}

void JoltJoint3D::_update_hinge_motor_velocity() {
	if (unlikely(_is_hinge_fixed())) {
		return;
	}

	if (JPH::HingeConstraint *constraint = static_cast<JPH::HingeConstraint *>(jolt_ref.GetPtr())) {
		// We flip the direction since Jolt is CCW but Godot is CW.
		constraint->SetTargetAngularVelocity((float)-motor_speed[0]);
	}
}

void JoltJoint3D::_update_hinge_motor_limit() {
	if (unlikely(_is_hinge_fixed())) {
		return;
	}

	if (JPH::HingeConstraint *constraint = static_cast<JPH::HingeConstraint *>(jolt_ref.GetPtr())) {
		JPH::MotorSettings &motor_settings = constraint->GetMotorSettings();
		motor_settings.mMinTorqueLimit = (float)-motor_limit[0];
		motor_settings.mMaxTorqueLimit = (float)motor_limit[0];
	}
}

void JoltJoint3D::_hinge_limits_changed() {
	rebuild();
	_wake_up_bodies();
}

void JoltJoint3D::_hinge_limit_spring_changed() {
	rebuild();
	_wake_up_bodies();
}

void JoltJoint3D::_hinge_motor_state_changed() {
	_update_hinge_motor_state();
	_wake_up_bodies();
}

void JoltJoint3D::_hinge_motor_speed_changed() {
	_update_hinge_motor_velocity();
	_wake_up_bodies();
}

void JoltJoint3D::_hinge_motor_limit_changed() {
	_update_hinge_motor_limit();
	_wake_up_bodies();
}

double JoltJoint3D::get_hinge_param(PS3DE::HingeJointParam p_param) const {
	switch (p_param) {
		case PS3DE::HINGE_JOINT_BIAS: {
			return HINGE_DEFAULT_BIAS;
		}
		case PS3DE::HINGE_JOINT_LIMIT_UPPER: {
			return limit_upper[0];
		}
		case PS3DE::HINGE_JOINT_LIMIT_LOWER: {
			return limit_lower[0];
		}
		case PS3DE::HINGE_JOINT_LIMIT_BIAS: {
			return HINGE_DEFAULT_LIMIT_BIAS;
		}
		case PS3DE::HINGE_JOINT_LIMIT_SOFTNESS: {
			return HINGE_DEFAULT_SOFTNESS;
		}
		case PS3DE::HINGE_JOINT_LIMIT_RELAXATION: {
			return HINGE_DEFAULT_RELAXATION;
		}
		case PS3DE::HINGE_JOINT_MOTOR_TARGET_VELOCITY: {
			return motor_speed[0];
		}
		case PS3DE::HINGE_JOINT_MOTOR_MAX_IMPULSE: {
			return motor_limit[0] * estimate_physics_step();
		}
		default: {
			ERR_FAIL_V_MSG(0.0, vformat("Unhandled parameter: '%d'. This should not happen. Please report this.", p_param));
		}
	}
}

void JoltJoint3D::set_hinge_param(PS3DE::HingeJointParam p_param, double p_value) {
	switch (p_param) {
		case PS3DE::HINGE_JOINT_BIAS: {
			if (!Math::is_equal_approx(p_value, HINGE_DEFAULT_BIAS)) {
				WARN_PRINT(vformat("Hinge joint bias is not supported when using Jolt Physics. Any such value will be ignored. This joint connects %s.", _bodies_to_string()));
			}
		} break;
		case PS3DE::HINGE_JOINT_LIMIT_UPPER: {
			limit_upper[0] = p_value;
			_hinge_limits_changed();
		} break;
		case PS3DE::HINGE_JOINT_LIMIT_LOWER: {
			limit_lower[0] = p_value;
			_hinge_limits_changed();
		} break;
		case PS3DE::HINGE_JOINT_LIMIT_BIAS: {
			if (!Math::is_equal_approx(p_value, HINGE_DEFAULT_LIMIT_BIAS)) {
				WARN_PRINT(vformat("Hinge joint bias limit is not supported when using Jolt Physics. Any such value will be ignored. This joint connects %s.", _bodies_to_string()));
			}
		} break;
		case PS3DE::HINGE_JOINT_LIMIT_SOFTNESS: {
			if (!Math::is_equal_approx(p_value, HINGE_DEFAULT_SOFTNESS)) {
				WARN_PRINT(vformat("Hinge joint softness is not supported when using Jolt Physics. Any such value will be ignored. This joint connects %s.", _bodies_to_string()));
			}
		} break;
		case PS3DE::HINGE_JOINT_LIMIT_RELAXATION: {
			if (!Math::is_equal_approx(p_value, HINGE_DEFAULT_RELAXATION)) {
				WARN_PRINT(vformat("Hinge joint relaxation is not supported when using Jolt Physics. Any such value will be ignored. This joint connects %s.", _bodies_to_string()));
			}
		} break;
		case PS3DE::HINGE_JOINT_MOTOR_TARGET_VELOCITY: {
			motor_speed[0] = p_value;
			_hinge_motor_speed_changed();
		} break;
		case PS3DE::HINGE_JOINT_MOTOR_MAX_IMPULSE: {
			motor_limit[0] = p_value / estimate_physics_step();
			_hinge_motor_limit_changed();
		} break;
		default: {
			ERR_FAIL_MSG(vformat("Unhandled parameter: '%d'. This should not happen. Please report this.", p_param));
		} break;
	}
}

double JoltJoint3D::get_hinge_jolt_param(JoltPhysicsServer3D::HingeJointParamJolt p_param) const {
	switch (p_param) {
		case JoltPhysicsServer3D::HINGE_JOINT_LIMIT_SPRING_FREQUENCY: {
			return limit_spring_frequency[0];
		}
		case JoltPhysicsServer3D::HINGE_JOINT_LIMIT_SPRING_DAMPING: {
			return limit_spring_damping[0];
		}
		case JoltPhysicsServer3D::HINGE_JOINT_MOTOR_MAX_TORQUE: {
			return motor_limit[0];
		}
		default: {
			ERR_FAIL_V_MSG(0.0, vformat("Unhandled parameter: '%d'. This should not happen. Please report this.", p_param));
		}
	}
}

void JoltJoint3D::set_hinge_jolt_param(JoltPhysicsServer3D::HingeJointParamJolt p_param, double p_value) {
	switch (p_param) {
		case JoltPhysicsServer3D::HINGE_JOINT_LIMIT_SPRING_FREQUENCY: {
			limit_spring_frequency[0] = p_value;
			_hinge_limit_spring_changed();
		} break;
		case JoltPhysicsServer3D::HINGE_JOINT_LIMIT_SPRING_DAMPING: {
			limit_spring_damping[0] = p_value;
			_hinge_limit_spring_changed();
		} break;
		case JoltPhysicsServer3D::HINGE_JOINT_MOTOR_MAX_TORQUE: {
			motor_limit[0] = p_value;
			_hinge_motor_limit_changed();
		} break;
		default: {
			ERR_FAIL_MSG(vformat("Unhandled parameter: '%d'. This should not happen. Please report this.", p_param));
		} break;
	}
}

bool JoltJoint3D::get_hinge_flag(PS3DE::HingeJointFlag p_flag) const {
	switch (p_flag) {
		case PS3DE::HINGE_JOINT_FLAG_USE_LIMIT: {
			return limit_enabled[0];
		}
		case PS3DE::HINGE_JOINT_FLAG_ENABLE_MOTOR: {
			return motor_enabled[0];
		}
		default: {
			ERR_FAIL_V_MSG(false, vformat("Unhandled flag: '%d'. This should not happen. Please report this.", p_flag));
		}
	}
}

void JoltJoint3D::set_hinge_flag(PS3DE::HingeJointFlag p_flag, bool p_enabled) {
	switch (p_flag) {
		case PS3DE::HINGE_JOINT_FLAG_USE_LIMIT: {
			limit_enabled[0] = p_enabled;
			_hinge_limits_changed();
		} break;
		case PS3DE::HINGE_JOINT_FLAG_ENABLE_MOTOR: {
			motor_enabled[0] = p_enabled;
			_hinge_motor_state_changed();
		} break;
		default: {
			ERR_FAIL_MSG(vformat("Unhandled flag: '%d'. This should not happen. Please report this.", p_flag));
		} break;
	}
}

bool JoltJoint3D::get_hinge_jolt_flag(JoltPhysicsServer3D::HingeJointFlagJolt p_flag) const {
	switch (p_flag) {
		case JoltPhysicsServer3D::HINGE_JOINT_FLAG_USE_LIMIT_SPRING: {
			return limit_spring_enabled[0];
		}
		default: {
			ERR_FAIL_V_MSG(false, vformat("Unhandled flag: '%d'. This should not happen. Please report this.", p_flag));
		}
	}
}

void JoltJoint3D::set_hinge_jolt_flag(JoltPhysicsServer3D::HingeJointFlagJolt p_flag, bool p_enabled) {
	switch (p_flag) {
		case JoltPhysicsServer3D::HINGE_JOINT_FLAG_USE_LIMIT_SPRING: {
			limit_spring_enabled[0] = p_enabled;
			_hinge_limit_spring_changed();
		} break;
		default: {
			ERR_FAIL_MSG(vformat("Unhandled flag: '%d'. This should not happen. Please report this.", p_flag));
		} break;
	}
}

void JoltJoint3D::_rebuild_hinge() {
	destroy();

	JoltSpace3D *space = get_space();
	if (space == nullptr) {
		return;
	}

	JPH::Body *jolt_body_a = body_a != nullptr ? _jolt_body_get_jolt_body(body_a) : nullptr;
	JPH::Body *jolt_body_b = body_b != nullptr ? _jolt_body_get_jolt_body(body_b) : nullptr;
	ERR_FAIL_COND(jolt_body_a == nullptr && jolt_body_b == nullptr);

	float ref_shift = 0.0f;
	float limit = JPH::JPH_PI;

	if (limit_enabled[0] && limit_lower[0] <= limit_upper[0]) {
		const double limit_midpoint = (limit_lower[0] + limit_upper[0]) / 2.0f;

		ref_shift = float(-limit_midpoint);
		limit = float(limit_upper[0] - limit_midpoint);
	}

	Transform3D shifted_ref_a;
	Transform3D shifted_ref_b;

	_shift_reference_frames(Vector3(), Vector3(0.0f, 0.0f, ref_shift), shifted_ref_a, shifted_ref_b);

	if (_is_hinge_fixed()) {
		jolt_ref = _build_fixed(jolt_body_a, jolt_body_b, shifted_ref_a, shifted_ref_b);
	} else {
		jolt_ref = _build_hinge(jolt_body_a, jolt_body_b, shifted_ref_a, shifted_ref_b, limit);
	}

	_jolt_space_add_joint(space, this);

	_update_joint();

	_update_hinge_motor_state();
	_update_hinge_motor_velocity();
	_update_hinge_motor_limit();
}

// ---------------------------------------------------------------------------
// JoltJoint3D Slider Joint
// ---------------------------------------------------------------------------

JPH::Constraint *JoltJoint3D::_build_slider(JPH::Body *p_jolt_body_a, JPH::Body *p_jolt_body_b, const Transform3D &p_shifted_ref_a, const Transform3D &p_shifted_ref_b, float p_limit) const {
	JPH::SliderConstraintSettings constraint_settings;

	constraint_settings.mSpace = JPH::EConstraintSpace::LocalToBodyCOM;
	constraint_settings.mAutoDetectPoint = false;
	constraint_settings.mPoint1 = to_jolt_r(p_shifted_ref_a.origin);
	constraint_settings.mSliderAxis1 = to_jolt(p_shifted_ref_a.basis.get_column(Vector3::AXIS_X));
	constraint_settings.mNormalAxis1 = to_jolt(p_shifted_ref_a.basis.get_column(Vector3::AXIS_Z));
	constraint_settings.mPoint2 = to_jolt_r(p_shifted_ref_b.origin);
	constraint_settings.mSliderAxis2 = to_jolt(p_shifted_ref_b.basis.get_column(Vector3::AXIS_X));
	constraint_settings.mNormalAxis2 = to_jolt(p_shifted_ref_b.basis.get_column(Vector3::AXIS_Z));
	constraint_settings.mLimitsMin = -p_limit;
	constraint_settings.mLimitsMax = p_limit;

	if (limit_spring_enabled[0]) {
		constraint_settings.mLimitsSpringSettings.mFrequency = (float)limit_spring_frequency[0];
		constraint_settings.mLimitsSpringSettings.mDamping = (float)limit_spring_damping[0];
	}

	if (p_jolt_body_a == nullptr) {
		return constraint_settings.Create(JPH::Body::sFixedToWorld, *p_jolt_body_b);
	} else if (p_jolt_body_b == nullptr) {
		return constraint_settings.Create(*p_jolt_body_a, JPH::Body::sFixedToWorld);
	} else {
		return constraint_settings.Create(*p_jolt_body_a, *p_jolt_body_b);
	}
}

void JoltJoint3D::_update_slider_motor_state() {
	if (unlikely(_is_slider_fixed())) {
		return;
	}

	if (JPH::SliderConstraint *constraint = static_cast<JPH::SliderConstraint *>(jolt_ref.GetPtr())) {
		constraint->SetMotorState(motor_enabled[0] ? JPH::EMotorState::Velocity : JPH::EMotorState::Off);
	}
}

void JoltJoint3D::_update_slider_motor_velocity() {
	if (unlikely(_is_slider_fixed())) {
		return;
	}

	if (JPH::SliderConstraint *constraint = static_cast<JPH::SliderConstraint *>(jolt_ref.GetPtr())) {
		constraint->SetTargetVelocity((float)motor_speed[0]);
	}
}

void JoltJoint3D::_update_slider_motor_limit() {
	if (unlikely(_is_slider_fixed())) {
		return;
	}

	if (JPH::SliderConstraint *constraint = static_cast<JPH::SliderConstraint *>(jolt_ref.GetPtr())) {
		JPH::MotorSettings &motor_settings = constraint->GetMotorSettings();
		motor_settings.mMinForceLimit = (float)-motor_limit[0];
		motor_settings.mMaxForceLimit = (float)motor_limit[0];
	}
}

void JoltJoint3D::_slider_limits_changed() {
	rebuild();
	_wake_up_bodies();
}

void JoltJoint3D::_slider_limit_spring_changed() {
	rebuild();
	_wake_up_bodies();
}

void JoltJoint3D::_slider_motor_state_changed() {
	_update_slider_motor_state();
	_wake_up_bodies();
}

void JoltJoint3D::_slider_motor_speed_changed() {
	_update_slider_motor_velocity();
	_wake_up_bodies();
}

void JoltJoint3D::_slider_motor_limit_changed() {
	_update_slider_motor_limit();
	_wake_up_bodies();
}

double JoltJoint3D::get_slider_param(PS3DE::SliderJointParam p_param) const {
	switch (p_param) {
		case PS3DE::SLIDER_JOINT_LINEAR_LIMIT_UPPER: {
			return limit_upper[0];
		}
		case PS3DE::SLIDER_JOINT_LINEAR_LIMIT_LOWER: {
			return limit_lower[0];
		}
		case PS3DE::SLIDER_JOINT_LINEAR_LIMIT_SOFTNESS: {
			return SLIDER_DEFAULT_LINEAR_LIMIT_SOFTNESS;
		}
		case PS3DE::SLIDER_JOINT_LINEAR_LIMIT_RESTITUTION: {
			return SLIDER_DEFAULT_LINEAR_LIMIT_RESTITUTION;
		}
		case PS3DE::SLIDER_JOINT_LINEAR_LIMIT_DAMPING: {
			return SLIDER_DEFAULT_LINEAR_LIMIT_DAMPING;
		}
		case PS3DE::SLIDER_JOINT_LINEAR_MOTION_SOFTNESS: {
			return SLIDER_DEFAULT_LINEAR_MOTION_SOFTNESS;
		}
		case PS3DE::SLIDER_JOINT_LINEAR_MOTION_RESTITUTION: {
			return SLIDER_DEFAULT_LINEAR_MOTION_RESTITUTION;
		}
		case PS3DE::SLIDER_JOINT_LINEAR_MOTION_DAMPING: {
			return SLIDER_DEFAULT_LINEAR_MOTION_DAMPING;
		}
		case PS3DE::SLIDER_JOINT_LINEAR_ORTHOGONAL_SOFTNESS: {
			return SLIDER_DEFAULT_LINEAR_ORTHO_SOFTNESS;
		}
		case PS3DE::SLIDER_JOINT_LINEAR_ORTHOGONAL_RESTITUTION: {
			return SLIDER_DEFAULT_LINEAR_ORTHO_RESTITUTION;
		}
		case PS3DE::SLIDER_JOINT_LINEAR_ORTHOGONAL_DAMPING: {
			return SLIDER_DEFAULT_LINEAR_ORTHO_DAMPING;
		}
		case PS3DE::SLIDER_JOINT_ANGULAR_LIMIT_UPPER: {
			return SLIDER_DEFAULT_ANGULAR_LIMIT_UPPER;
		}
		case PS3DE::SLIDER_JOINT_ANGULAR_LIMIT_LOWER: {
			return SLIDER_DEFAULT_ANGULAR_LIMIT_LOWER;
		}
		case PS3DE::SLIDER_JOINT_ANGULAR_LIMIT_SOFTNESS: {
			return SLIDER_DEFAULT_ANGULAR_LIMIT_SOFTNESS;
		}
		case PS3DE::SLIDER_JOINT_ANGULAR_LIMIT_RESTITUTION: {
			return SLIDER_DEFAULT_ANGULAR_LIMIT_RESTITUTION;
		}
		case PS3DE::SLIDER_JOINT_ANGULAR_LIMIT_DAMPING: {
			return SLIDER_DEFAULT_ANGULAR_LIMIT_DAMPING;
		}
		case PS3DE::SLIDER_JOINT_ANGULAR_MOTION_SOFTNESS: {
			return SLIDER_DEFAULT_ANGULAR_MOTION_SOFTNESS;
		}
		case PS3DE::SLIDER_JOINT_ANGULAR_MOTION_RESTITUTION: {
			return SLIDER_DEFAULT_ANGULAR_MOTION_RESTITUTION;
		}
		case PS3DE::SLIDER_JOINT_ANGULAR_MOTION_DAMPING: {
			return SLIDER_DEFAULT_ANGULAR_MOTION_DAMPING;
		}
		case PS3DE::SLIDER_JOINT_ANGULAR_ORTHOGONAL_SOFTNESS: {
			return SLIDER_DEFAULT_ANGULAR_ORTHO_SOFTNESS;
		}
		case PS3DE::SLIDER_JOINT_ANGULAR_ORTHOGONAL_RESTITUTION: {
			return SLIDER_DEFAULT_ANGULAR_ORTHO_RESTITUTION;
		}
		case PS3DE::SLIDER_JOINT_ANGULAR_ORTHOGONAL_DAMPING: {
			return SLIDER_DEFAULT_ANGULAR_ORTHO_DAMPING;
		}
		default: {
			ERR_FAIL_V_MSG(0.0, vformat("Unhandled slider joint parameter: '%d'. This should not happen. Please report this.", p_param));
		}
	}
}

void JoltJoint3D::set_slider_param(PS3DE::SliderJointParam p_param, double p_value) {
	switch (p_param) {
		case PS3DE::SLIDER_JOINT_LINEAR_LIMIT_UPPER: {
			limit_upper[0] = p_value;
			_slider_limits_changed();
		} break;
		case PS3DE::SLIDER_JOINT_LINEAR_LIMIT_LOWER: {
			limit_lower[0] = p_value;
			_slider_limits_changed();
		} break;
		case PS3DE::SLIDER_JOINT_LINEAR_LIMIT_SOFTNESS: {
			if (!Math::is_equal_approx(p_value, SLIDER_DEFAULT_LINEAR_LIMIT_SOFTNESS)) {
				WARN_PRINT(vformat("Slider joint linear limit softness is not supported when using Jolt Physics. Any such value will be ignored. This joint connects %s.", _bodies_to_string()));
			}
		} break;
		case PS3DE::SLIDER_JOINT_LINEAR_LIMIT_RESTITUTION: {
			if (!Math::is_equal_approx(p_value, SLIDER_DEFAULT_LINEAR_LIMIT_RESTITUTION)) {
				WARN_PRINT(vformat("Slider joint linear limit restitution is not supported when using Jolt Physics. Any such value will be ignored. This joint connects %s.", _bodies_to_string()));
			}
		} break;
		case PS3DE::SLIDER_JOINT_LINEAR_LIMIT_DAMPING: {
			if (!Math::is_equal_approx(p_value, SLIDER_DEFAULT_LINEAR_LIMIT_DAMPING)) {
				WARN_PRINT(vformat("Slider joint linear limit damping is not supported when using Jolt Physics. Any such value will be ignored. This joint connects %s.", _bodies_to_string()));
			}
		} break;
		case PS3DE::SLIDER_JOINT_LINEAR_MOTION_SOFTNESS: {
			if (!Math::is_equal_approx(p_value, SLIDER_DEFAULT_LINEAR_MOTION_SOFTNESS)) {
				WARN_PRINT(vformat("Slider joint linear motion softness is not supported when using Jolt Physics. Any such value will be ignored. This joint connects %s.", _bodies_to_string()));
			}
		} break;
		case PS3DE::SLIDER_JOINT_LINEAR_MOTION_RESTITUTION: {
			if (!Math::is_equal_approx(p_value, SLIDER_DEFAULT_LINEAR_MOTION_RESTITUTION)) {
				WARN_PRINT(vformat("Slider joint linear motion restitution is not supported when using Jolt Physics. Any such value will be ignored. This joint connects %s.", _bodies_to_string()));
			}
		} break;
		case PS3DE::SLIDER_JOINT_LINEAR_MOTION_DAMPING: {
			if (!Math::is_equal_approx(p_value, SLIDER_DEFAULT_LINEAR_MOTION_DAMPING)) {
				WARN_PRINT(vformat("Slider joint linear motion damping is not supported when using Jolt Physics. Any such value will be ignored. This joint connects %s.", _bodies_to_string()));
			}
		} break;
		case PS3DE::SLIDER_JOINT_LINEAR_ORTHOGONAL_SOFTNESS: {
			if (!Math::is_equal_approx(p_value, SLIDER_DEFAULT_LINEAR_ORTHO_SOFTNESS)) {
				WARN_PRINT(vformat("Slider joint linear ortho softness is not supported when using Jolt Physics. Any such value will be ignored. This joint connects %s.", _bodies_to_string()));
			}
		} break;
		case PS3DE::SLIDER_JOINT_LINEAR_ORTHOGONAL_RESTITUTION: {
			if (!Math::is_equal_approx(p_value, SLIDER_DEFAULT_LINEAR_ORTHO_RESTITUTION)) {
				WARN_PRINT(vformat("Slider joint linear ortho restitution is not supported when using Jolt Physics. Any such value will be ignored. This joint connects %s.", _bodies_to_string()));
			}
		} break;
		case PS3DE::SLIDER_JOINT_LINEAR_ORTHOGONAL_DAMPING: {
			if (!Math::is_equal_approx(p_value, SLIDER_DEFAULT_LINEAR_ORTHO_DAMPING)) {
				WARN_PRINT(vformat("Slider joint linear ortho damping is not supported when using Jolt Physics. Any such value will be ignored. This joint connects %s.", _bodies_to_string()));
			}
		} break;
		case PS3DE::SLIDER_JOINT_ANGULAR_LIMIT_UPPER: {
			if (!Math::is_equal_approx(p_value, SLIDER_DEFAULT_ANGULAR_LIMIT_UPPER)) {
				WARN_PRINT(vformat("Slider joint angular limits are not supported when using Jolt Physics. Any such value will be ignored. Try using Generic6DOFJoint3D instead. This joint connects %s.", _bodies_to_string()));
			}
		} break;
		case PS3DE::SLIDER_JOINT_ANGULAR_LIMIT_LOWER: {
			if (!Math::is_equal_approx(p_value, SLIDER_DEFAULT_ANGULAR_LIMIT_LOWER)) {
				WARN_PRINT(vformat("Slider joint angular limits are not supported when using Jolt Physics. Any such value will be ignored. Try using Generic6DOFJoint3D instead. This joint connects %s.", _bodies_to_string()));
			}
		} break;
		case PS3DE::SLIDER_JOINT_ANGULAR_LIMIT_SOFTNESS: {
			if (!Math::is_equal_approx(p_value, SLIDER_DEFAULT_ANGULAR_LIMIT_SOFTNESS)) {
				WARN_PRINT(vformat("Slider joint angular limit softness is not supported when using Jolt Physics. Any such value will be ignored. This joint connects %s.", _bodies_to_string()));
			}
		} break;
		case PS3DE::SLIDER_JOINT_ANGULAR_LIMIT_RESTITUTION: {
			if (!Math::is_equal_approx(p_value, SLIDER_DEFAULT_ANGULAR_LIMIT_RESTITUTION)) {
				WARN_PRINT(vformat("Slider joint angular limit restitution is not supported when using Jolt Physics. Any such value will be ignored. This joint connects %s.", _bodies_to_string()));
			}
		} break;
		case PS3DE::SLIDER_JOINT_ANGULAR_LIMIT_DAMPING: {
			if (!Math::is_equal_approx(p_value, SLIDER_DEFAULT_ANGULAR_LIMIT_DAMPING)) {
				WARN_PRINT(vformat("Slider joint angular limit damping is not supported when using Jolt Physics. Any such value will be ignored. This joint connects %s.", _bodies_to_string()));
			}
		} break;
		case PS3DE::SLIDER_JOINT_ANGULAR_MOTION_SOFTNESS: {
			if (!Math::is_equal_approx(p_value, SLIDER_DEFAULT_ANGULAR_MOTION_SOFTNESS)) {
				WARN_PRINT(vformat("Slider joint angular motion softness is not supported when using Jolt Physics. Any such value will be ignored. This joint connects %s.", _bodies_to_string()));
			}
		} break;
		case PS3DE::SLIDER_JOINT_ANGULAR_MOTION_RESTITUTION: {
			if (!Math::is_equal_approx(p_value, SLIDER_DEFAULT_ANGULAR_MOTION_RESTITUTION)) {
				WARN_PRINT(vformat("Slider joint angular motion restitution is not supported when using Jolt Physics. Any such value will be ignored. This joint connects %s.", _bodies_to_string()));
			}
		} break;
		case PS3DE::SLIDER_JOINT_ANGULAR_MOTION_DAMPING: {
			if (!Math::is_equal_approx(p_value, SLIDER_DEFAULT_ANGULAR_MOTION_DAMPING)) {
				WARN_PRINT(vformat("Slider joint angular motion damping is not supported when using Jolt Physics. Any such value will be ignored. This joint connects %s.", _bodies_to_string()));
			}
		} break;
		case PS3DE::SLIDER_JOINT_ANGULAR_ORTHOGONAL_SOFTNESS: {
			if (!Math::is_equal_approx(p_value, SLIDER_DEFAULT_ANGULAR_ORTHO_SOFTNESS)) {
				WARN_PRINT(vformat("Slider joint angular ortho softness is not supported when using Jolt Physics. Any such value will be ignored. This joint connects %s.", _bodies_to_string()));
			}
		} break;
		case PS3DE::SLIDER_JOINT_ANGULAR_ORTHOGONAL_RESTITUTION: {
			if (!Math::is_equal_approx(p_value, SLIDER_DEFAULT_ANGULAR_ORTHO_RESTITUTION)) {
				WARN_PRINT(vformat("Slider joint angular ortho restitution is not supported when using Jolt Physics. Any such value will be ignored. This joint connects %s.", _bodies_to_string()));
			}
		} break;
		case PS3DE::SLIDER_JOINT_ANGULAR_ORTHOGONAL_DAMPING: {
			if (!Math::is_equal_approx(p_value, SLIDER_DEFAULT_ANGULAR_ORTHO_DAMPING)) {
				WARN_PRINT(vformat("Slider joint angular ortho damping is not supported when using Jolt Physics. Any such value will be ignored. This joint connects %s.", _bodies_to_string()));
			}
		} break;
		default: {
			ERR_FAIL_MSG(vformat("Unhandled slider joint parameter: '%d'. This should not happen. Please report this.", p_param));
		} break;
	}
}

double JoltJoint3D::get_slider_jolt_param(JoltPhysicsServer3D::SliderJointParamJolt p_param) const {
	switch (p_param) {
		case JoltPhysicsServer3D::SLIDER_JOINT_LIMIT_SPRING_FREQUENCY: {
			return limit_spring_frequency[0];
		}
		case JoltPhysicsServer3D::SLIDER_JOINT_LIMIT_SPRING_DAMPING: {
			return limit_spring_damping[0];
		}
		case JoltPhysicsServer3D::SLIDER_JOINT_MOTOR_TARGET_VELOCITY: {
			return motor_speed[0];
		}
		case JoltPhysicsServer3D::SLIDER_JOINT_MOTOR_MAX_FORCE: {
			return motor_limit[0];
		}
		default: {
			ERR_FAIL_V_MSG(0.0, vformat("Unhandled parameter: '%d'. This should not happen. Please report this.", p_param));
		}
	}
}

void JoltJoint3D::set_slider_jolt_param(JoltPhysicsServer3D::SliderJointParamJolt p_param, double p_value) {
	switch (p_param) {
		case JoltPhysicsServer3D::SLIDER_JOINT_LIMIT_SPRING_FREQUENCY: {
			limit_spring_frequency[0] = p_value;
			_slider_limit_spring_changed();
		} break;
		case JoltPhysicsServer3D::SLIDER_JOINT_LIMIT_SPRING_DAMPING: {
			limit_spring_damping[0] = p_value;
			_slider_limit_spring_changed();
		} break;
		case JoltPhysicsServer3D::SLIDER_JOINT_MOTOR_TARGET_VELOCITY: {
			motor_speed[0] = p_value;
			_slider_motor_speed_changed();
		} break;
		case JoltPhysicsServer3D::SLIDER_JOINT_MOTOR_MAX_FORCE: {
			motor_limit[0] = p_value;
			_slider_motor_limit_changed();
		} break;
		default: {
			ERR_FAIL_MSG(vformat("Unhandled parameter: '%d'. This should not happen. Please report this.", p_param));
		} break;
	}
}

bool JoltJoint3D::get_slider_jolt_flag(JoltPhysicsServer3D::SliderJointFlagJolt p_flag) const {
	switch (p_flag) {
		case JoltPhysicsServer3D::SLIDER_JOINT_FLAG_USE_LIMIT: {
			return limit_enabled[0];
		}
		case JoltPhysicsServer3D::SLIDER_JOINT_FLAG_USE_LIMIT_SPRING: {
			return limit_spring_enabled[0];
		}
		case JoltPhysicsServer3D::SLIDER_JOINT_FLAG_ENABLE_MOTOR: {
			return motor_enabled[0];
		}
		default: {
			ERR_FAIL_V_MSG(false, vformat("Unhandled flag: '%d'. This should not happen. Please report this.", p_flag));
		}
	}
}

void JoltJoint3D::set_slider_jolt_flag(JoltPhysicsServer3D::SliderJointFlagJolt p_flag, bool p_enabled) {
	switch (p_flag) {
		case JoltPhysicsServer3D::SLIDER_JOINT_FLAG_USE_LIMIT: {
			limit_enabled[0] = p_enabled;
			_slider_limits_changed();
		} break;
		case JoltPhysicsServer3D::SLIDER_JOINT_FLAG_USE_LIMIT_SPRING: {
			limit_spring_enabled[0] = p_enabled;
			_slider_limit_spring_changed();
		} break;
		case JoltPhysicsServer3D::SLIDER_JOINT_FLAG_ENABLE_MOTOR: {
			motor_enabled[0] = p_enabled;
			_slider_motor_state_changed();
		} break;
		default: {
			ERR_FAIL_MSG(vformat("Unhandled flag: '%d'. This should not happen. Please report this.", p_flag));
		} break;
	}
}

void JoltJoint3D::_rebuild_slider() {
	destroy();

	JoltSpace3D *space = get_space();
	if (space == nullptr) {
		return;
	}

	JPH::Body *jolt_body_a = body_a != nullptr ? _jolt_body_get_jolt_body(body_a) : nullptr;
	JPH::Body *jolt_body_b = body_b != nullptr ? _jolt_body_get_jolt_body(body_b) : nullptr;
	ERR_FAIL_COND(jolt_body_a == nullptr && jolt_body_b == nullptr);

	float ref_shift = 0.0f;
	float limit = FLT_MAX;

	if (limit_enabled[0] && limit_lower[0] <= limit_upper[0]) {
		const double limit_midpoint = (limit_lower[0] + limit_upper[0]) / 2.0f;

		ref_shift = float(-limit_midpoint);
		limit = float(limit_upper[0] - limit_midpoint);
	}

	Transform3D shifted_ref_a;
	Transform3D shifted_ref_b;

	_shift_reference_frames(Vector3(ref_shift, 0.0f, 0.0f), Vector3(), shifted_ref_a, shifted_ref_b);

	if (_is_slider_fixed()) {
		jolt_ref = _build_fixed(jolt_body_a, jolt_body_b, shifted_ref_a, shifted_ref_b);
	} else {
		jolt_ref = _build_slider(jolt_body_a, jolt_body_b, shifted_ref_a, shifted_ref_b, limit);
	}

	_jolt_space_add_joint(space, this);

	_update_joint();

	_update_slider_motor_state();
	_update_slider_motor_velocity();
	_update_slider_motor_limit();
}

// ---------------------------------------------------------------------------
// JoltJoint3D Cone Twist Joint
// ---------------------------------------------------------------------------

JPH::Constraint *JoltJoint3D::_build_swing_twist(JPH::Body *p_jolt_body_a, JPH::Body *p_jolt_body_b, const Transform3D &p_shifted_ref_a, const Transform3D &p_shifted_ref_b, float p_swing_limit_span, float p_twist_limit_span) const {
	JPH::SwingTwistConstraintSettings constraint_settings;

	const bool twist_span_valid = p_twist_limit_span >= 0 && p_twist_limit_span <= JPH::JPH_PI;
	const bool swing_span_valid = p_swing_limit_span >= 0 && p_swing_limit_span <= JPH::JPH_PI;

	if (limit_enabled[1] && twist_span_valid) {
		constraint_settings.mTwistMinAngle = -p_twist_limit_span;
		constraint_settings.mTwistMaxAngle = p_twist_limit_span;
	} else {
		constraint_settings.mTwistMinAngle = -JPH::JPH_PI;
		constraint_settings.mTwistMaxAngle = JPH::JPH_PI;
	}

	if (limit_enabled[0] && swing_span_valid) {
		constraint_settings.mNormalHalfConeAngle = p_swing_limit_span;
		constraint_settings.mPlaneHalfConeAngle = p_swing_limit_span;
	} else {
		constraint_settings.mNormalHalfConeAngle = JPH::JPH_PI;
		constraint_settings.mPlaneHalfConeAngle = JPH::JPH_PI;

		if (!swing_span_valid) {
			constraint_settings.mTwistMinAngle = -JPH::JPH_PI;
			constraint_settings.mTwistMaxAngle = JPH::JPH_PI;
		}
	}

	constraint_settings.mSpace = JPH::EConstraintSpace::LocalToBodyCOM;
	constraint_settings.mPosition1 = to_jolt_r(p_shifted_ref_a.origin);
	constraint_settings.mTwistAxis1 = to_jolt(p_shifted_ref_a.basis.get_column(Vector3::AXIS_X));
	constraint_settings.mPlaneAxis1 = to_jolt(p_shifted_ref_a.basis.get_column(Vector3::AXIS_Z));
	constraint_settings.mPosition2 = to_jolt_r(p_shifted_ref_b.origin);
	constraint_settings.mTwistAxis2 = to_jolt(p_shifted_ref_b.basis.get_column(Vector3::AXIS_X));
	constraint_settings.mPlaneAxis2 = to_jolt(p_shifted_ref_b.basis.get_column(Vector3::AXIS_Z));

	if (p_jolt_body_a == nullptr) {
		return constraint_settings.Create(JPH::Body::sFixedToWorld, *p_jolt_body_b);
	} else if (p_jolt_body_b == nullptr) {
		return constraint_settings.Create(*p_jolt_body_a, JPH::Body::sFixedToWorld);
	} else {
		return constraint_settings.Create(*p_jolt_body_a, *p_jolt_body_b);
	}
}

void JoltJoint3D::_update_swing_motor_state() {
	if (JPH::SwingTwistConstraint *constraint = static_cast<JPH::SwingTwistConstraint *>(jolt_ref.GetPtr())) {
		constraint->SetSwingMotorState(motor_enabled[0] ? JPH::EMotorState::Velocity : JPH::EMotorState::Off);
	}
}

void JoltJoint3D::_update_twist_motor_state() {
	if (JPH::SwingTwistConstraint *constraint = static_cast<JPH::SwingTwistConstraint *>(jolt_ref.GetPtr())) {
		constraint->SetTwistMotorState(motor_enabled[1] ? JPH::EMotorState::Velocity : JPH::EMotorState::Off);
	}
}

void JoltJoint3D::_update_cone_twist_motor_velocity() {
	if (JPH::SwingTwistConstraint *constraint = static_cast<JPH::SwingTwistConstraint *>(jolt_ref.GetPtr())) {
		// We flip the direction since Jolt is CCW but Godot is CW.
		constraint->SetTargetAngularVelocityCS({ (float)-motor_speed[2],
				(float)-motor_speed[0],
				(float)-motor_speed[1] });
	}
}

void JoltJoint3D::_update_swing_motor_limit() {
	if (JPH::SwingTwistConstraint *constraint = static_cast<JPH::SwingTwistConstraint *>(jolt_ref.GetPtr())) {
		JPH::MotorSettings &motor_settings = constraint->GetSwingMotorSettings();
		motor_settings.mMinTorqueLimit = (float)-motor_limit[0];
		motor_settings.mMaxTorqueLimit = (float)motor_limit[0];
	}
}

void JoltJoint3D::_update_twist_motor_limit() {
	if (JPH::SwingTwistConstraint *constraint = static_cast<JPH::SwingTwistConstraint *>(jolt_ref.GetPtr())) {
		JPH::MotorSettings &motor_settings = constraint->GetTwistMotorSettings();
		motor_settings.mMinTorqueLimit = (float)-motor_limit[1];
		motor_settings.mMaxTorqueLimit = (float)motor_limit[1];
	}
}

void JoltJoint3D::_cone_twist_limits_changed() {
	rebuild();
	_wake_up_bodies();
}

void JoltJoint3D::_swing_motor_state_changed() {
	_update_swing_motor_state();
	_wake_up_bodies();
}

void JoltJoint3D::_twist_motor_state_changed() {
	_update_twist_motor_state();
	_wake_up_bodies();
}

void JoltJoint3D::_cone_twist_motor_velocity_changed() {
	_update_cone_twist_motor_velocity();
	_wake_up_bodies();
}

void JoltJoint3D::_swing_motor_limit_changed() {
	_update_swing_motor_limit();
	_wake_up_bodies();
}

void JoltJoint3D::_twist_motor_limit_changed() {
	_update_twist_motor_limit();
	_wake_up_bodies();
}

double JoltJoint3D::get_cone_twist_param(PS3DE::ConeTwistJointParam p_param) const {
	switch (p_param) {
		case PS3DE::CONE_TWIST_JOINT_SWING_SPAN: {
			return limit_upper[0];
		}
		case PS3DE::CONE_TWIST_JOINT_TWIST_SPAN: {
			return limit_upper[1];
		}
		case PS3DE::CONE_TWIST_JOINT_BIAS: {
			return CONE_TWIST_DEFAULT_BIAS;
		}
		case PS3DE::CONE_TWIST_JOINT_SOFTNESS: {
			return CONE_TWIST_DEFAULT_SOFTNESS;
		}
		case PS3DE::CONE_TWIST_JOINT_RELAXATION: {
			return CONE_TWIST_DEFAULT_RELAXATION;
		}
		default: {
			ERR_FAIL_V_MSG(0.0, vformat("Unhandled cone twist joint parameter: '%d'. This should not happen. Please report this.", p_param));
		}
	}
}

void JoltJoint3D::set_cone_twist_param(PS3DE::ConeTwistJointParam p_param, double p_value) {
	switch (p_param) {
		case PS3DE::CONE_TWIST_JOINT_SWING_SPAN: {
			limit_upper[0] = p_value;
			_cone_twist_limits_changed();
		} break;
		case PS3DE::CONE_TWIST_JOINT_TWIST_SPAN: {
			limit_upper[1] = p_value;
			_cone_twist_limits_changed();
		} break;
		case PS3DE::CONE_TWIST_JOINT_BIAS: {
			if (!Math::is_equal_approx(p_value, CONE_TWIST_DEFAULT_BIAS)) {
				WARN_PRINT(vformat("Cone twist joint bias is not supported when using Jolt Physics. Any such value will be ignored. This joint connects %s.", _bodies_to_string()));
			}
		} break;
		case PS3DE::CONE_TWIST_JOINT_SOFTNESS: {
			if (!Math::is_equal_approx(p_value, CONE_TWIST_DEFAULT_SOFTNESS)) {
				WARN_PRINT(vformat("Cone twist joint softness is not supported when using Jolt Physics. Any such value will be ignored. This joint connects %s.", _bodies_to_string()));
			}
		} break;
		case PS3DE::CONE_TWIST_JOINT_RELAXATION: {
			if (!Math::is_equal_approx(p_value, CONE_TWIST_DEFAULT_RELAXATION)) {
				WARN_PRINT(vformat("Cone twist joint relaxation is not supported when using Jolt Physics. Any such value will be ignored. This joint connects %s.", _bodies_to_string()));
			}
		} break;
		default: {
			ERR_FAIL_MSG(vformat("Unhandled cone twist joint parameter: '%d'. This should not happen. Please report this.", p_param));
		} break;
	}
}

double JoltJoint3D::get_cone_twist_jolt_param(JoltPhysicsServer3D::ConeTwistJointParamJolt p_param) const {
	switch (p_param) {
		case JoltPhysicsServer3D::CONE_TWIST_JOINT_SWING_MOTOR_TARGET_VELOCITY_Y: {
			return motor_speed[0];
		}
		case JoltPhysicsServer3D::CONE_TWIST_JOINT_SWING_MOTOR_TARGET_VELOCITY_Z: {
			return motor_speed[1];
		}
		case JoltPhysicsServer3D::CONE_TWIST_JOINT_TWIST_MOTOR_TARGET_VELOCITY: {
			return motor_speed[2];
		}
		case JoltPhysicsServer3D::CONE_TWIST_JOINT_SWING_MOTOR_MAX_TORQUE: {
			return motor_limit[0];
		}
		case JoltPhysicsServer3D::CONE_TWIST_JOINT_TWIST_MOTOR_MAX_TORQUE: {
			return motor_limit[1];
		}
		default: {
			ERR_FAIL_V_MSG(0.0, vformat("Unhandled parameter: '%d'. This should not happen. Please report this.", p_param));
		}
	}
}

void JoltJoint3D::set_cone_twist_jolt_param(JoltPhysicsServer3D::ConeTwistJointParamJolt p_param, double p_value) {
	switch (p_param) {
		case JoltPhysicsServer3D::CONE_TWIST_JOINT_SWING_MOTOR_TARGET_VELOCITY_Y: {
			motor_speed[0] = p_value;
			_cone_twist_motor_velocity_changed();
		} break;
		case JoltPhysicsServer3D::CONE_TWIST_JOINT_SWING_MOTOR_TARGET_VELOCITY_Z: {
			motor_speed[1] = p_value;
			_cone_twist_motor_velocity_changed();
		} break;
		case JoltPhysicsServer3D::CONE_TWIST_JOINT_TWIST_MOTOR_TARGET_VELOCITY: {
			motor_speed[2] = p_value;
			_cone_twist_motor_velocity_changed();
		} break;
		case JoltPhysicsServer3D::CONE_TWIST_JOINT_SWING_MOTOR_MAX_TORQUE: {
			motor_limit[0] = p_value;
			_swing_motor_limit_changed();
		} break;
		case JoltPhysicsServer3D::CONE_TWIST_JOINT_TWIST_MOTOR_MAX_TORQUE: {
			motor_limit[1] = p_value;
			_twist_motor_limit_changed();
		} break;
		default: {
			ERR_FAIL_MSG(vformat("Unhandled parameter: '%d'. This should not happen. Please report this.", p_param));
		} break;
	}
}

bool JoltJoint3D::get_cone_twist_jolt_flag(JoltPhysicsServer3D::ConeTwistJointFlagJolt p_flag) const {
	switch (p_flag) {
		case JoltPhysicsServer3D::CONE_TWIST_JOINT_FLAG_USE_SWING_LIMIT: {
			return limit_enabled[0];
		}
		case JoltPhysicsServer3D::CONE_TWIST_JOINT_FLAG_USE_TWIST_LIMIT: {
			return limit_enabled[1];
		}
		case JoltPhysicsServer3D::CONE_TWIST_JOINT_FLAG_ENABLE_SWING_MOTOR: {
			return motor_enabled[0];
		}
		case JoltPhysicsServer3D::CONE_TWIST_JOINT_FLAG_ENABLE_TWIST_MOTOR: {
			return motor_enabled[1];
		}
		default: {
			ERR_FAIL_V_MSG(false, vformat("Unhandled flag: '%d'. This should not happen. Please report this.", p_flag));
		}
	}
}

void JoltJoint3D::set_cone_twist_jolt_flag(JoltPhysicsServer3D::ConeTwistJointFlagJolt p_flag, bool p_enabled) {
	switch (p_flag) {
		case JoltPhysicsServer3D::CONE_TWIST_JOINT_FLAG_USE_SWING_LIMIT: {
			limit_enabled[0] = p_enabled;
			_cone_twist_limits_changed();
		} break;
		case JoltPhysicsServer3D::CONE_TWIST_JOINT_FLAG_USE_TWIST_LIMIT: {
			limit_enabled[1] = p_enabled;
			_cone_twist_limits_changed();
		} break;
		case JoltPhysicsServer3D::CONE_TWIST_JOINT_FLAG_ENABLE_SWING_MOTOR: {
			motor_enabled[0] = p_enabled;
			_swing_motor_state_changed();
		} break;
		case JoltPhysicsServer3D::CONE_TWIST_JOINT_FLAG_ENABLE_TWIST_MOTOR: {
			motor_enabled[1] = p_enabled;
			_twist_motor_state_changed();
		} break;
		default: {
			ERR_FAIL_MSG(vformat("Unhandled flag: '%d'. This should not happen. Please report this.", p_flag));
		} break;
	}
}

void JoltJoint3D::_rebuild_cone_twist() {
	destroy();

	JoltSpace3D *space = get_space();
	if (space == nullptr) {
		return;
	}

	JPH::Body *jolt_body_a = body_a != nullptr ? _jolt_body_get_jolt_body(body_a) : nullptr;
	JPH::Body *jolt_body_b = body_b != nullptr ? _jolt_body_get_jolt_body(body_b) : nullptr;
	ERR_FAIL_COND(jolt_body_a == nullptr && jolt_body_b == nullptr);

	Transform3D shifted_ref_a;
	Transform3D shifted_ref_b;

	_shift_reference_frames(Vector3(), Vector3(), shifted_ref_a, shifted_ref_b);

	jolt_ref = _build_swing_twist(jolt_body_a, jolt_body_b, shifted_ref_a, shifted_ref_b, (float)limit_upper[0], (float)limit_upper[1]);

	_jolt_space_add_joint(space, this);

	_update_joint();

	_update_swing_motor_state();
	_update_twist_motor_state();
	_update_cone_twist_motor_velocity();
	_update_swing_motor_limit();
	_update_twist_motor_limit();
}

// ---------------------------------------------------------------------------
// JoltJoint3D Generic 6DOF Joint
// ---------------------------------------------------------------------------

JPH::Constraint *JoltJoint3D::_build_6dof(JPH::Body *p_jolt_body_a, JPH::Body *p_jolt_body_b, const Transform3D &p_shifted_ref_a, const Transform3D &p_shifted_ref_b) const {
	JPH::SixDOFConstraintSettings constraint_settings;

	for (int axis = 0; axis < AXIS_COUNT; ++axis) {
		double lower = limit_lower[axis];
		double upper = limit_upper[axis];

		if (axis >= AXIS_ANGULAR_X && axis <= AXIS_ANGULAR_Z) {
			const double temp = lower;
			lower = -upper;
			upper = -temp;
		}

		if (!limit_enabled[axis] || lower > upper) {
			constraint_settings.MakeFreeAxis((JoltAxis)axis);
		} else {
			constraint_settings.SetLimitedAxis((JoltAxis)axis, (float)lower, (float)upper);
		}
	}

	constraint_settings.mSpace = JPH::EConstraintSpace::LocalToBodyCOM;
	constraint_settings.mPosition1 = to_jolt_r(p_shifted_ref_a.origin);
	constraint_settings.mAxisX1 = to_jolt(p_shifted_ref_a.basis.get_column(Vector3::AXIS_X));
	constraint_settings.mAxisY1 = to_jolt(p_shifted_ref_a.basis.get_column(Vector3::AXIS_Y));
	constraint_settings.mPosition2 = to_jolt_r(p_shifted_ref_b.origin);
	constraint_settings.mAxisX2 = to_jolt(p_shifted_ref_b.basis.get_column(Vector3::AXIS_X));
	constraint_settings.mAxisY2 = to_jolt(p_shifted_ref_b.basis.get_column(Vector3::AXIS_Y));
	constraint_settings.mSwingType = JPH::ESwingType::Pyramid;

	if (p_jolt_body_a == nullptr) {
		return constraint_settings.Create(JPH::Body::sFixedToWorld, *p_jolt_body_b);
	} else if (p_jolt_body_b == nullptr) {
		return constraint_settings.Create(*p_jolt_body_a, JPH::Body::sFixedToWorld);
	} else {
		return constraint_settings.Create(*p_jolt_body_a, *p_jolt_body_b);
	}
}

void JoltJoint3D::_update_6dof_limit_spring_parameters(int p_axis) {
	JPH::SixDOFConstraint *constraint = static_cast<JPH::SixDOFConstraint *>(jolt_ref.GetPtr());
	if (unlikely(constraint == nullptr)) {
		return;
	}

	JPH::SpringSettings settings = constraint->GetLimitsSpringSettings((JoltAxis)p_axis);

	settings.mMode = JPH::ESpringMode::FrequencyAndDamping;

	if (limit_spring_enabled[p_axis]) {
		settings.mFrequency = (float)limit_spring_frequency[p_axis];
		settings.mDamping = (float)limit_spring_damping[p_axis];
	} else {
		settings.mFrequency = 0.0f;
		settings.mDamping = 0.0f;
	}

	constraint->SetLimitsSpringSettings((JoltAxis)p_axis, settings);
}

void JoltJoint3D::_update_6dof_motor_state(int p_axis) {
	if (JPH::SixDOFConstraint *constraint = static_cast<JPH::SixDOFConstraint *>(jolt_ref.GetPtr())) {
		if (motor_enabled[p_axis]) {
			constraint->SetMotorState((JoltAxis)p_axis, JPH::EMotorState::Velocity);
		} else if (spring_enabled[p_axis]) {
			constraint->SetMotorState((JoltAxis)p_axis, JPH::EMotorState::Position);
		} else {
			constraint->SetMotorState((JoltAxis)p_axis, JPH::EMotorState::Off);
		}
	}
}

void JoltJoint3D::_update_6dof_motor_velocity(int p_axis) {
	JPH::SixDOFConstraint *constraint = static_cast<JPH::SixDOFConstraint *>(jolt_ref.GetPtr());
	if (unlikely(constraint == nullptr)) {
		return;
	}

	if (p_axis >= AXIS_LINEAR_X && p_axis <= AXIS_LINEAR_Z) {
		constraint->SetTargetVelocityCS(JPH::Vec3(
				(float)motor_speed[AXIS_LINEAR_X],
				(float)motor_speed[AXIS_LINEAR_Y],
				(float)motor_speed[AXIS_LINEAR_Z]));
	} else {
		// We flip the direction since Jolt is CCW but Godot is CW.
		constraint->SetTargetAngularVelocityCS(JPH::Vec3(
				(float)-motor_speed[AXIS_ANGULAR_X],
				(float)-motor_speed[AXIS_ANGULAR_Y],
				(float)-motor_speed[AXIS_ANGULAR_Z]));
	}
}

void JoltJoint3D::_update_6dof_motor_limit(int p_axis) {
	JPH::SixDOFConstraint *constraint = static_cast<JPH::SixDOFConstraint *>(jolt_ref.GetPtr());
	if (unlikely(constraint == nullptr)) {
		return;
	}

	JPH::MotorSettings &motor_settings = constraint->GetMotorSettings((JoltAxis)p_axis);

	float limit = FLT_MAX;

	if (drive_limit_set[p_axis]) {
		limit = (float)drive_limit[p_axis];
	} else if (motor_enabled[p_axis]) {
		limit = (float)motor_limit[p_axis];
	}

	if (p_axis >= AXIS_LINEAR_X && p_axis <= AXIS_LINEAR_Z) {
		motor_settings.SetForceLimit(limit);
	} else {
		motor_settings.SetTorqueLimit(limit);
	}
}

void JoltJoint3D::_update_6dof_spring_parameters(int p_axis) {
	JPH::SixDOFConstraint *constraint = static_cast<JPH::SixDOFConstraint *>(jolt_ref.GetPtr());
	if (unlikely(constraint == nullptr)) {
		return;
	}

	JPH::MotorSettings &motor_settings = constraint->GetMotorSettings((JoltAxis)p_axis);

	if (spring_use_frequency[p_axis]) {
		motor_settings.mSpringSettings.mMode = JPH::ESpringMode::FrequencyAndDamping;
		motor_settings.mSpringSettings.mFrequency = (float)spring_frequency[p_axis];
	} else {
		motor_settings.mSpringSettings.mMode = JPH::ESpringMode::StiffnessAndDamping;
		motor_settings.mSpringSettings.mStiffness = (float)spring_stiffness[p_axis];
	}

	motor_settings.mSpringSettings.mDamping = (float)spring_damping[p_axis];
}

void JoltJoint3D::_update_6dof_spring_equilibrium(int p_axis) {
	JPH::SixDOFConstraint *constraint = static_cast<JPH::SixDOFConstraint *>(jolt_ref.GetPtr());
	if (unlikely(constraint == nullptr)) {
		return;
	}

	if (p_axis >= AXIS_LINEAR_X && p_axis <= AXIS_LINEAR_Z) {
		const Vector3 target_position = Vector3(
				(float)spring_equilibrium[AXIS_LINEAR_X],
				(float)spring_equilibrium[AXIS_LINEAR_Y],
				(float)spring_equilibrium[AXIS_LINEAR_Z]);

		constraint->SetTargetPositionCS(to_jolt(target_position));
	} else {
		// We flip the direction since Jolt is CCW but Godot is CW.
		const Basis target_orientation = Basis::from_euler(
				Vector3((float)-spring_equilibrium[AXIS_ANGULAR_X],
						(float)-spring_equilibrium[AXIS_ANGULAR_Y],
						(float)-spring_equilibrium[AXIS_ANGULAR_Z]),
				EulerOrder::ZYX);

		constraint->SetTargetOrientationCS(to_jolt(target_orientation));
	}
}

void JoltJoint3D::_update_6dof_angular_target_rotation() {
	if (!has_angular_target_rotation) {
		return;
	}

	JPH::SixDOFConstraint *constraint = static_cast<JPH::SixDOFConstraint *>(jolt_ref.GetPtr());
	if (unlikely(constraint == nullptr)) {
		return;
	}

	const JPH::Quat target_orientation = to_jolt(angular_target_rotation);
	constraint->SetTargetOrientationBS(target_orientation);
}

void JoltJoint3D::_6dof_limits_changed() {
	rebuild();
	_wake_up_bodies();
}

void JoltJoint3D::_6dof_limit_spring_parameters_changed(int p_axis) {
	_update_6dof_limit_spring_parameters(p_axis);
	_wake_up_bodies();
}

void JoltJoint3D::_6dof_motor_state_changed(int p_axis) {
	_update_6dof_motor_state(p_axis);
	_update_6dof_motor_limit(p_axis);
	_wake_up_bodies();
}

void JoltJoint3D::_6dof_motor_speed_changed(int p_axis) {
	_update_6dof_motor_velocity(p_axis);
	_wake_up_bodies();
}

void JoltJoint3D::_6dof_motor_limit_changed(int p_axis) {
	_update_6dof_motor_limit(p_axis);
	_wake_up_bodies();
}

void JoltJoint3D::_6dof_spring_state_changed(int p_axis) {
	_update_6dof_motor_state(p_axis);
	_wake_up_bodies();
}

void JoltJoint3D::_6dof_spring_parameters_changed(int p_axis) {
	_update_6dof_spring_parameters(p_axis);
	_wake_up_bodies();
}

void JoltJoint3D::_6dof_spring_equilibrium_changed(int p_axis) {
	_update_6dof_spring_equilibrium(p_axis);
	_wake_up_bodies();
}

void JoltJoint3D::_6dof_drive_limit_changed(int p_axis) {
	_update_6dof_motor_limit(p_axis);
	_wake_up_bodies();
}

double JoltJoint3D::get_6dof_param(Vector3::Axis p_axis, PS3DE::G6DOFJointAxisParam p_param) const {
	const int axis_lin = AXES_LINEAR + (int)p_axis;
	const int axis_ang = AXES_ANGULAR + (int)p_axis;

	switch ((int)p_param) {
		case PS3DE::G6DOF_JOINT_LINEAR_LOWER_LIMIT: {
			return limit_lower[axis_lin];
		}
		case PS3DE::G6DOF_JOINT_LINEAR_UPPER_LIMIT: {
			return limit_upper[axis_lin];
		}
		case PS3DE::G6DOF_JOINT_LINEAR_LIMIT_SOFTNESS: {
			return G6DOF_DEFAULT_LINEAR_LIMIT_SOFTNESS;
		}
		case PS3DE::G6DOF_JOINT_LINEAR_RESTITUTION: {
			return G6DOF_DEFAULT_LINEAR_RESTITUTION;
		}
		case PS3DE::G6DOF_JOINT_LINEAR_DAMPING: {
			return G6DOF_DEFAULT_LINEAR_DAMPING;
		}
		case PS3DE::G6DOF_JOINT_LINEAR_MOTOR_TARGET_VELOCITY: {
			return motor_speed[axis_lin];
		}
		case PS3DE::G6DOF_JOINT_LINEAR_MOTOR_FORCE_LIMIT: {
			return motor_limit[axis_lin];
		}
		case PS3DE::G6DOF_JOINT_LINEAR_SPRING_STIFFNESS: {
			return spring_stiffness[axis_lin];
		}
		case PS3DE::G6DOF_JOINT_LINEAR_SPRING_DAMPING: {
			return spring_damping[axis_lin];
		}
		case PS3DE::G6DOF_JOINT_LINEAR_SPRING_EQUILIBRIUM_POINT: {
			return spring_equilibrium[axis_lin];
		}
		case PS3DE::G6DOF_JOINT_LINEAR_DRIVE_FORCE_LIMIT: {
			return drive_limit[axis_lin];
		}
		case PS3DE::G6DOF_JOINT_ANGULAR_LOWER_LIMIT: {
			return limit_lower[axis_ang];
		}
		case PS3DE::G6DOF_JOINT_ANGULAR_UPPER_LIMIT: {
			return limit_upper[axis_ang];
		}
		case PS3DE::G6DOF_JOINT_ANGULAR_LIMIT_SOFTNESS: {
			return G6DOF_DEFAULT_ANGULAR_LIMIT_SOFTNESS;
		}
		case PS3DE::G6DOF_JOINT_ANGULAR_DAMPING: {
			return G6DOF_DEFAULT_ANGULAR_DAMPING;
		}
		case PS3DE::G6DOF_JOINT_ANGULAR_RESTITUTION: {
			return G6DOF_DEFAULT_ANGULAR_RESTITUTION;
		}
		case PS3DE::G6DOF_JOINT_ANGULAR_FORCE_LIMIT: {
			return G6DOF_DEFAULT_ANGULAR_FORCE_LIMIT;
		}
		case PS3DE::G6DOF_JOINT_ANGULAR_ERP: {
			return G6DOF_DEFAULT_ANGULAR_ERP;
		}
		case PS3DE::G6DOF_JOINT_ANGULAR_MOTOR_TARGET_VELOCITY: {
			return motor_speed[axis_ang];
		}
		case PS3DE::G6DOF_JOINT_ANGULAR_MOTOR_FORCE_LIMIT: {
			return motor_limit[axis_ang];
		}
		case PS3DE::G6DOF_JOINT_ANGULAR_SPRING_STIFFNESS: {
			return spring_stiffness[axis_ang];
		}
		case PS3DE::G6DOF_JOINT_ANGULAR_SPRING_DAMPING: {
			return spring_damping[axis_ang];
		}
		case PS3DE::G6DOF_JOINT_ANGULAR_SPRING_EQUILIBRIUM_POINT: {
			return spring_equilibrium[axis_ang];
		}
		case PS3DE::G6DOF_JOINT_ANGULAR_DRIVE_TORQUE_LIMIT: {
			return drive_limit[axis_ang];
		}
		default: {
			ERR_FAIL_V_MSG(0.0, vformat("Unhandled parameter: '%d'. This should not happen. Please report this.", p_param));
		}
	}
}

void JoltJoint3D::set_6dof_param(Vector3::Axis p_axis, PS3DE::G6DOFJointAxisParam p_param, double p_value) {
	const int axis_lin = AXES_LINEAR + (int)p_axis;
	const int axis_ang = AXES_ANGULAR + (int)p_axis;

	switch ((int)p_param) {
		case PS3DE::G6DOF_JOINT_LINEAR_LOWER_LIMIT: {
			limit_lower[axis_lin] = p_value;
			_6dof_limits_changed();
		} break;
		case PS3DE::G6DOF_JOINT_LINEAR_UPPER_LIMIT: {
			limit_upper[axis_lin] = p_value;
			_6dof_limits_changed();
		} break;
		case PS3DE::G6DOF_JOINT_LINEAR_LIMIT_SOFTNESS: {
			if (!Math::is_equal_approx(p_value, G6DOF_DEFAULT_LINEAR_LIMIT_SOFTNESS)) {
				WARN_PRINT(vformat("6DOF joint linear limit softness is not supported when using Jolt Physics. Any such value will be ignored. This joint connects %s.", _bodies_to_string()));
			}
		} break;
		case PS3DE::G6DOF_JOINT_LINEAR_RESTITUTION: {
			if (!Math::is_equal_approx(p_value, G6DOF_DEFAULT_LINEAR_RESTITUTION)) {
				WARN_PRINT(vformat("6DOF joint linear restitution is not supported when using Jolt Physics. Any such value will be ignored. This joint connects %s.", _bodies_to_string()));
			}
		} break;
		case PS3DE::G6DOF_JOINT_LINEAR_DAMPING: {
			if (!Math::is_equal_approx(p_value, G6DOF_DEFAULT_LINEAR_DAMPING)) {
				WARN_PRINT(vformat("6DOF joint linear damping is not supported when using Jolt Physics. Any such value will be ignored. This joint connects %s.", _bodies_to_string()));
			}
		} break;
		case PS3DE::G6DOF_JOINT_LINEAR_MOTOR_TARGET_VELOCITY: {
			motor_speed[axis_lin] = p_value;
			_6dof_motor_speed_changed(axis_lin);
		} break;
		case PS3DE::G6DOF_JOINT_LINEAR_MOTOR_FORCE_LIMIT: {
			motor_limit[axis_lin] = p_value;
			_6dof_motor_limit_changed(axis_lin);
		} break;
		case PS3DE::G6DOF_JOINT_LINEAR_SPRING_STIFFNESS: {
			spring_stiffness[axis_lin] = p_value;
			_6dof_spring_parameters_changed(axis_lin);
		} break;
		case PS3DE::G6DOF_JOINT_LINEAR_SPRING_DAMPING: {
			spring_damping[axis_lin] = p_value;
			_6dof_spring_parameters_changed(axis_lin);
		} break;
		case PS3DE::G6DOF_JOINT_LINEAR_SPRING_EQUILIBRIUM_POINT: {
			spring_equilibrium[axis_lin] = p_value;
			_6dof_spring_equilibrium_changed(axis_lin);
		} break;
		case PS3DE::G6DOF_JOINT_LINEAR_DRIVE_FORCE_LIMIT: {
			drive_limit[axis_lin] = p_value;
			drive_limit_set[axis_lin] = true;
			_6dof_drive_limit_changed(axis_lin);
		} break;
		case PS3DE::G6DOF_JOINT_ANGULAR_LOWER_LIMIT: {
			limit_lower[axis_ang] = p_value;
			_6dof_limits_changed();
		} break;
		case PS3DE::G6DOF_JOINT_ANGULAR_UPPER_LIMIT: {
			limit_upper[axis_ang] = p_value;
			_6dof_limits_changed();
		} break;
		case PS3DE::G6DOF_JOINT_ANGULAR_LIMIT_SOFTNESS: {
			if (!Math::is_equal_approx(p_value, G6DOF_DEFAULT_ANGULAR_LIMIT_SOFTNESS)) {
				WARN_PRINT(vformat("6DOF joint angular limit softness is not supported when using Jolt Physics. Any such value will be ignored. This joint connects %s.", _bodies_to_string()));
			}
		} break;
		case PS3DE::G6DOF_JOINT_ANGULAR_DAMPING: {
			if (!Math::is_equal_approx(p_value, G6DOF_DEFAULT_ANGULAR_DAMPING)) {
				WARN_PRINT(vformat("6DOF joint angular damping is not supported when using Jolt Physics. Any such value will be ignored. This joint connects %s.", _bodies_to_string()));
			}
		} break;
		case PS3DE::G6DOF_JOINT_ANGULAR_RESTITUTION: {
			if (!Math::is_equal_approx(p_value, G6DOF_DEFAULT_ANGULAR_RESTITUTION)) {
				WARN_PRINT(vformat("6DOF joint angular restitution is not supported when using Jolt Physics. Any such value will be ignored. This joint connects %s.", _bodies_to_string()));
			}
		} break;
		case PS3DE::G6DOF_JOINT_ANGULAR_FORCE_LIMIT: {
			if (!Math::is_equal_approx(p_value, G6DOF_DEFAULT_ANGULAR_FORCE_LIMIT)) {
				WARN_PRINT(vformat("6DOF joint angular force limit is not supported when using Jolt Physics. Any such value will be ignored. This joint connects %s.", _bodies_to_string()));
			}
		} break;
		case PS3DE::G6DOF_JOINT_ANGULAR_ERP: {
			if (!Math::is_equal_approx(p_value, G6DOF_DEFAULT_ANGULAR_ERP)) {
				WARN_PRINT(vformat("6DOF joint angular ERP is not supported when using Jolt Physics. Any such value will be ignored. This joint connects %s.", _bodies_to_string()));
			}
		} break;
		case PS3DE::G6DOF_JOINT_ANGULAR_MOTOR_TARGET_VELOCITY: {
			motor_speed[axis_ang] = p_value;
			_6dof_motor_speed_changed(axis_ang);
		} break;
		case PS3DE::G6DOF_JOINT_ANGULAR_MOTOR_FORCE_LIMIT: {
			motor_limit[axis_ang] = p_value;
			_6dof_motor_limit_changed(axis_ang);
		} break;
		case PS3DE::G6DOF_JOINT_ANGULAR_SPRING_STIFFNESS: {
			spring_stiffness[axis_ang] = p_value;
			_6dof_spring_parameters_changed(axis_ang);
		} break;
		case PS3DE::G6DOF_JOINT_ANGULAR_SPRING_DAMPING: {
			spring_damping[axis_ang] = p_value;
			_6dof_spring_parameters_changed(axis_ang);
		} break;
		case PS3DE::G6DOF_JOINT_ANGULAR_SPRING_EQUILIBRIUM_POINT: {
			spring_equilibrium[axis_ang] = p_value;
			has_angular_target_rotation = false;
			_6dof_spring_equilibrium_changed(axis_ang);
		} break;
		case PS3DE::G6DOF_JOINT_ANGULAR_DRIVE_TORQUE_LIMIT: {
			drive_limit[axis_ang] = p_value;
			drive_limit_set[axis_ang] = true;
			_6dof_drive_limit_changed(axis_ang);
		} break;
		default: {
			ERR_FAIL_MSG(vformat("Unhandled parameter: '%d'. This should not happen. Please report this.", p_param));
		} break;
	}
}

bool JoltJoint3D::get_6dof_flag(Vector3::Axis p_axis, PS3DE::G6DOFJointAxisFlag p_flag) const {
	const int axis_lin = AXES_LINEAR + (int)p_axis;
	const int axis_ang = AXES_ANGULAR + (int)p_axis;

	switch ((int)p_flag) {
		case PS3DE::G6DOF_JOINT_FLAG_ENABLE_LINEAR_LIMIT: {
			return limit_enabled[axis_lin];
		}
		case PS3DE::G6DOF_JOINT_FLAG_ENABLE_ANGULAR_LIMIT: {
			return limit_enabled[axis_ang];
		}
		case PS3DE::G6DOF_JOINT_FLAG_ENABLE_ANGULAR_SPRING: {
			return spring_enabled[axis_ang];
		}
		case PS3DE::G6DOF_JOINT_FLAG_ENABLE_LINEAR_SPRING: {
			return spring_enabled[axis_lin];
		}
		case PS3DE::G6DOF_JOINT_FLAG_ENABLE_ANGULAR_MOTOR: {
			return motor_enabled[axis_ang];
		}
		case PS3DE::G6DOF_JOINT_FLAG_ENABLE_LINEAR_MOTOR: {
			return motor_enabled[axis_lin];
		}
		default: {
			ERR_FAIL_V_MSG(false, vformat("Unhandled flag: '%d'. This should not happen. Please report this.", p_flag));
		}
	}
}

void JoltJoint3D::set_6dof_flag(Vector3::Axis p_axis, PS3DE::G6DOFJointAxisFlag p_flag, bool p_enabled) {
	const int axis_lin = AXES_LINEAR + (int)p_axis;
	const int axis_ang = AXES_ANGULAR + (int)p_axis;

	switch ((int)p_flag) {
		case PS3DE::G6DOF_JOINT_FLAG_ENABLE_LINEAR_LIMIT: {
			limit_enabled[axis_lin] = p_enabled;
			_6dof_limits_changed();
		} break;
		case PS3DE::G6DOF_JOINT_FLAG_ENABLE_ANGULAR_LIMIT: {
			limit_enabled[axis_ang] = p_enabled;
			_6dof_limits_changed();
		} break;
		case PS3DE::G6DOF_JOINT_FLAG_ENABLE_ANGULAR_SPRING: {
			spring_enabled[axis_ang] = p_enabled;
			_6dof_spring_state_changed(axis_ang);
		} break;
		case PS3DE::G6DOF_JOINT_FLAG_ENABLE_LINEAR_SPRING: {
			spring_enabled[axis_lin] = p_enabled;
			_6dof_spring_state_changed(axis_lin);
		} break;
		case PS3DE::G6DOF_JOINT_FLAG_ENABLE_ANGULAR_MOTOR: {
			motor_enabled[axis_ang] = p_enabled;
			_6dof_motor_state_changed(axis_ang);
		} break;
		case PS3DE::G6DOF_JOINT_FLAG_ENABLE_LINEAR_MOTOR: {
			motor_enabled[axis_lin] = p_enabled;
			_6dof_motor_state_changed(axis_lin);
		} break;
		default: {
			ERR_FAIL_MSG(vformat("Unhandled flag: '%d'. This should not happen. Please report this.", p_flag));
		} break;
	}
}

void JoltJoint3D::set_6dof_angular_target_rotation(const Quaternion &p_target_rotation) {
	ERR_FAIL_COND_MSG(!p_target_rotation.is_finite() || p_target_rotation.length_squared() <= CMP_EPSILON, "Angular target rotation must be a finite, non-zero quaternion.");

	angular_target_rotation = p_target_rotation.normalized();
	has_angular_target_rotation = true;
	_update_6dof_angular_target_rotation();
	_wake_up_bodies();
}

Quaternion JoltJoint3D::get_6dof_angular_target_rotation() const {
	if (has_angular_target_rotation) {
		return angular_target_rotation;
	}

	const JPH::SixDOFConstraint *constraint = static_cast<const JPH::SixDOFConstraint *>(jolt_ref.GetPtr());
	if (unlikely(constraint == nullptr)) {
		return Quaternion();
	}

	const Basis target_orientation_cs = Basis::from_euler(
			Vector3(static_cast<real_t>(-spring_equilibrium[AXIS_ANGULAR_X]),
					static_cast<real_t>(-spring_equilibrium[AXIS_ANGULAR_Y]),
					static_cast<real_t>(-spring_equilibrium[AXIS_ANGULAR_Z])),
			EulerOrder::ZYX);
	const Basis constraint_to_body_1 = to_godot(constraint->GetConstraintToBody1Matrix()).basis;
	const Basis constraint_to_body_2 = to_godot(constraint->GetConstraintToBody2Matrix()).basis;

	return (constraint_to_body_1 * target_orientation_cs * constraint_to_body_2.inverse()).get_quaternion();
}

double JoltJoint3D::get_6dof_jolt_param(Vector3::Axis p_axis, JoltPhysicsServer3D::G6DOFJointAxisParamJolt p_param) const {
	const int axis_lin = AXES_LINEAR + (int)p_axis;
	const int axis_ang = AXES_ANGULAR + (int)p_axis;

	switch ((int)p_param) {
		case JoltPhysicsServer3D::G6DOF_JOINT_LINEAR_SPRING_FREQUENCY: {
			return spring_frequency[axis_lin];
		}
		case JoltPhysicsServer3D::G6DOF_JOINT_LINEAR_LIMIT_SPRING_FREQUENCY: {
			return limit_spring_frequency[axis_lin];
		}
		case JoltPhysicsServer3D::G6DOF_JOINT_LINEAR_LIMIT_SPRING_DAMPING: {
			return limit_spring_damping[axis_lin];
		}
		case JoltPhysicsServer3D::G6DOF_JOINT_ANGULAR_SPRING_FREQUENCY: {
			return spring_frequency[axis_ang];
		}
		default: {
			ERR_FAIL_V_MSG(0.0, vformat("Unhandled parameter: '%d'. This should not happen. Please report this.", p_param));
		}
	}
}

void JoltJoint3D::set_6dof_jolt_param(Vector3::Axis p_axis, JoltPhysicsServer3D::G6DOFJointAxisParamJolt p_param, double p_value) {
	const int axis_lin = AXES_LINEAR + (int)p_axis;
	const int axis_ang = AXES_ANGULAR + (int)p_axis;

	switch ((int)p_param) {
		case JoltPhysicsServer3D::G6DOF_JOINT_LINEAR_SPRING_FREQUENCY: {
			spring_frequency[axis_lin] = p_value;
			_6dof_spring_parameters_changed(axis_lin);
		} break;
		case JoltPhysicsServer3D::G6DOF_JOINT_LINEAR_LIMIT_SPRING_FREQUENCY: {
			limit_spring_frequency[axis_lin] = p_value;
			_6dof_limit_spring_parameters_changed(axis_lin);
		} break;
		case JoltPhysicsServer3D::G6DOF_JOINT_LINEAR_LIMIT_SPRING_DAMPING: {
			limit_spring_damping[axis_lin] = p_value;
			_6dof_limit_spring_parameters_changed(axis_lin);
		} break;
		case JoltPhysicsServer3D::G6DOF_JOINT_ANGULAR_SPRING_FREQUENCY: {
			spring_frequency[axis_ang] = p_value;
			_6dof_spring_parameters_changed(axis_ang);
		} break;
		default: {
			ERR_FAIL_MSG(vformat("Unhandled parameter: '%d'. This should not happen. Please report this.", p_param));
		} break;
	}
}

bool JoltJoint3D::get_6dof_jolt_flag(Vector3::Axis p_axis, JoltPhysicsServer3D::G6DOFJointAxisFlagJolt p_flag) const {
	const int axis_lin = AXES_LINEAR + (int)p_axis;
	const int axis_ang = AXES_ANGULAR + (int)p_axis;

	switch ((int)p_flag) {
		case JoltPhysicsServer3D::G6DOF_JOINT_FLAG_ENABLE_LINEAR_LIMIT_SPRING: {
			return limit_spring_enabled[axis_lin];
		}
		case JoltPhysicsServer3D::G6DOF_JOINT_FLAG_ENABLE_LINEAR_SPRING_FREQUENCY: {
			return spring_use_frequency[axis_lin];
		}
		case JoltPhysicsServer3D::G6DOF_JOINT_FLAG_ENABLE_ANGULAR_SPRING_FREQUENCY: {
			return spring_use_frequency[axis_ang];
		}
		default: {
			ERR_FAIL_V_MSG(false, vformat("Unhandled flag: '%d'. This should not happen. Please report this.", p_flag));
		}
	}
}

void JoltJoint3D::set_6dof_jolt_flag(Vector3::Axis p_axis, JoltPhysicsServer3D::G6DOFJointAxisFlagJolt p_flag, bool p_enabled) {
	const int axis_lin = AXES_LINEAR + (int)p_axis;
	const int axis_ang = AXES_ANGULAR + (int)p_axis;

	switch ((int)p_flag) {
		case JoltPhysicsServer3D::G6DOF_JOINT_FLAG_ENABLE_LINEAR_LIMIT_SPRING: {
			limit_spring_enabled[axis_lin] = p_enabled;
			_6dof_limit_spring_parameters_changed(axis_lin);
		} break;
		case JoltPhysicsServer3D::G6DOF_JOINT_FLAG_ENABLE_LINEAR_SPRING_FREQUENCY: {
			spring_use_frequency[axis_lin] = p_enabled;
			_6dof_spring_parameters_changed(axis_lin);
		} break;
		case JoltPhysicsServer3D::G6DOF_JOINT_FLAG_ENABLE_ANGULAR_SPRING_FREQUENCY: {
			spring_use_frequency[axis_ang] = p_enabled;
			_6dof_spring_parameters_changed(axis_ang);
		} break;
		default: {
			ERR_FAIL_MSG(vformat("Unhandled flag: '%d'. This should not happen. Please report this.", p_flag));
		} break;
	}
}

void JoltJoint3D::_rebuild_6dof() {
	destroy();

	JoltSpace3D *space = get_space();
	if (space == nullptr) {
		return;
	}

	JPH::Body *jolt_body_a = body_a != nullptr ? _jolt_body_get_jolt_body(body_a) : nullptr;
	JPH::Body *jolt_body_b = body_b != nullptr ? _jolt_body_get_jolt_body(body_b) : nullptr;
	ERR_FAIL_COND(jolt_body_a == nullptr && jolt_body_b == nullptr);

	Transform3D shifted_ref_a;
	Transform3D shifted_ref_b;

	_shift_reference_frames(Vector3(), Vector3(), shifted_ref_a, shifted_ref_b);

	jolt_ref = _build_6dof(jolt_body_a, jolt_body_b, shifted_ref_a, shifted_ref_b);

	_jolt_space_add_joint(space, this);

	_update_joint();

	_update_6dof_limit_spring_parameters(AXIS_LINEAR_X);
	_update_6dof_limit_spring_parameters(AXIS_LINEAR_Y);
	_update_6dof_limit_spring_parameters(AXIS_LINEAR_Z);

	for (int axis = 0; axis < AXIS_COUNT; ++axis) {
		_update_6dof_motor_state(axis);
		_update_6dof_motor_velocity(axis);
		_update_6dof_motor_limit(axis);
		_update_6dof_spring_parameters(axis);
		_update_6dof_spring_equilibrium(axis);
	}

	_update_6dof_angular_target_rotation();
}

#endif // defined(MODULE_JOLT_PHYSICS_ENABLED)
#endif // PHYSICS_3D_DISABLED

// ---------------------------------------------------------------------------
// NavigationServer3D & NavMeshGenerator3D
// ---------------------------------------------------------------------------

#ifndef NAVIGATION_3D_DISABLED
namespace NavMeshGenerator3D
{
	inline bool _initialized = false;

	extern Mutex baking_navmesh_mutex;
	extern Mutex generator_task_mutex;

	extern bool use_threads;
	extern bool baking_use_multiple_threads;
	extern bool baking_use_high_priority_threads;

	enum NavMeshBakeState
	{
		BAKE_STATE_NONE,
		BAKE_STATE_CONFIGURATION,
		BAKE_STATE_CALC_GRID_SIZE,
		BAKE_STATE_CREATE_HEIGHTFIELD,
		BAKE_STATE_MARK_WALKABLE_TRIANGLES,
		BAKE_STATE_CONSTRUCT_COMPACT_HEIGHTFIELD,
		BAKE_STATE_ERODE_WALKABLE_AREA,
		BAKE_STATE_SAMPLE_PARTITIONING,
		BAKE_STATE_CREATING_CONTOURS,
		BAKE_STATE_CREATING_POLYMESH,
		BAKE_STATE_CONVERTING_NATIVE_NAVMESH,
		BAKE_STATE_BAKE_CLEANUP,
		BAKE_STATE_BAKE_FINISHED,
		BAKE_STATE_MAX,
	};

	void initialize();
	void finalize();
	_FORCE_INLINE_ bool is_initialized() { return _initialized; }

	void sync();
	void cleanup();
	void finish();

	bool is_baking(Ref<NavigationMesh> p_navigation_mesh);
	String get_baking_state_msg(Ref<NavigationMesh> p_navigation_mesh);
} // namespace NavMeshGenerator3D

#ifndef DISABLE_DEPRECATED
namespace NavigationMeshGenerator
{
	inline bool _initialized = false;

	void initialize();
	void finalize();
	_FORCE_INLINE_ bool is_initialized() { return _initialized; }

	void bake(const Ref<NavigationMesh>& p_navigation_mesh, Node* p_root_node);
	void clear(Ref<NavigationMesh> p_navigation_mesh);
} // namespace NavigationMeshGenerator
#endif // DISABLE_DEPRECATED

#include "thirdparty/recastnavigation/Recast/Include/Recast.h"

Mutex NavMeshGenerator3D::baking_navmesh_mutex;
Mutex NavMeshGenerator3D::generator_task_mutex;
bool NavMeshGenerator3D::use_threads = true;
bool NavMeshGenerator3D::baking_use_multiple_threads = true;
bool NavMeshGenerator3D::baking_use_high_priority_threads = true;
void NavMeshGenerator3D::initialize()
{
	_initialized = true;
}

void NavMeshGenerator3D::finalize()
{
	if (!_initialized) {
		return;
	}
	cleanup();
	_initialized = false;
}

void NavMeshGenerator3D::finish() { cleanup(); }

bool NavMeshGenerator3D::is_baking(Ref<NavigationMesh> p_navigation_mesh)
{
	return false;
}

String NavMeshGenerator3D::get_baking_state_msg(Ref<NavigationMesh> p_navigation_mesh)
{
	return String();
}

void NavMeshGenerator3D::sync() {}

void NavMeshGenerator3D::cleanup() {}

#ifndef DISABLE_DEPRECATED
void NavigationMeshGenerator::initialize()
{
	_initialized = true;
}

void NavigationMeshGenerator::finalize()
{
	_initialized = false;
}

void NavigationMeshGenerator::bake(const Ref<NavigationMesh>& p_navigation_mesh, Node* p_root_node)
{
	WARN_PRINT_ONCE(
		"NavigationMeshGenerator::bake() is deprecated due to core threading changes. To upgrade "
		"existing code, first create a NavigationMeshSourceGeometryData3D resource. Use this "
		"resource with method parse_source_geometry_data() to parse the SceneTree for nodes that "
		"should contribute to the navigation mesh baking. The SceneTree parsing needs to happen on "
		"the main thread. After the parsing is finished use the resource with method "
		"bake_from_source_geometry_data() to bake a navigation mesh..");
}

void NavigationMeshGenerator::clear(Ref<NavigationMesh> p_navigation_mesh)
{
	if (p_navigation_mesh.is_valid()) {
		p_navigation_mesh->clear_polygons();
		p_navigation_mesh->set_vertices(Vector<Vector3>());
	}
}
#endif // DISABLE_DEPRECATED

void uninitialize_navigation_3d_module(ModuleInitializationLevel p_level)
{
	if (p_level != MODULE_INITIALIZATION_LEVEL_SERVERS) {
		return;
	}

#ifndef DISABLE_DEPRECATED
	NavigationMeshGenerator::finalize();
#endif // DISABLE_DEPRECATED
	NavMeshGenerator3D::finalize();
}

void initialize_navigation_3d_module(ModuleInitializationLevel p_level)
{
	if (p_level == MODULE_INITIALIZATION_LEVEL_SERVERS) {
		NavMeshGenerator3D::initialize();
#ifndef DISABLE_DEPRECATED
		NavigationMeshGenerator::initialize();
#endif // DISABLE_DEPRECATED
	}
}
#endif // NAVIGATION_3D_DISABLED

#if !defined(NAVIGATION_3D_DISABLED)
#include "servers/display/display_server.hh"

#include "servers/display/display_server.hh" // IWYU pragma: keep. Needed to bind `Node *` arg.

////////////////////////////////////////////////////////////////////////////
// NavigationPathQueryParameters3D

void NavigationPathQueryParameters3D::set_pathfinding_algorithm(
	const NavigationPathQueryParameters3D::PathfindingAlgorithm p_pathfinding_algorithm)
{
	pathfinding_algorithm = p_pathfinding_algorithm;
}

NavigationPathQueryParameters3D::PathfindingAlgorithm
NavigationPathQueryParameters3D::get_pathfinding_algorithm() const
{
	return pathfinding_algorithm;
}

void NavigationPathQueryParameters3D::set_path_postprocessing(
	const NavigationPathQueryParameters3D::PathPostProcessing p_path_postprocessing)
{
	path_postprocessing = p_path_postprocessing;
}

NavigationPathQueryParameters3D::PathPostProcessing
NavigationPathQueryParameters3D::get_path_postprocessing() const
{
	return path_postprocessing;
}

void NavigationPathQueryParameters3D::set_map(RID p_map) { map = p_map; }

RID NavigationPathQueryParameters3D::get_map() const { return map; }

void NavigationPathQueryParameters3D::set_start_position(Vector3 p_start_position)
{
	start_position = p_start_position;
}

Vector3 NavigationPathQueryParameters3D::get_start_position() const { return start_position; }

void NavigationPathQueryParameters3D::set_target_position(Vector3 p_target_position)
{
	target_position = p_target_position;
}

Vector3 NavigationPathQueryParameters3D::get_target_position() const { return target_position; }

void NavigationPathQueryParameters3D::set_navigation_layers(uint32_t p_navigation_layers)
{
	navigation_layers = p_navigation_layers;
}

uint32_t NavigationPathQueryParameters3D::get_navigation_layers() const
{
	return navigation_layers;
}

void NavigationPathQueryParameters3D::set_metadata_flags(uint32_t p_flags)
{
	metadata_flags = (int64_t)p_flags;
}

uint32_t NavigationPathQueryParameters3D::get_metadata_flags() const
{
	return (int64_t)metadata_flags;
}

void NavigationPathQueryParameters3D::set_simplify_path(bool p_enabled)
{
	simplify_path = p_enabled;
}

bool NavigationPathQueryParameters3D::get_simplify_path() const { return simplify_path; }

void NavigationPathQueryParameters3D::set_simplify_epsilon(real_t p_epsilon)
{
	simplify_epsilon = MAX(0.0, p_epsilon);
}

real_t NavigationPathQueryParameters3D::get_simplify_epsilon() const { return simplify_epsilon; }

void NavigationPathQueryParameters3D::set_path_return_max_length(float p_length)
{
	path_return_max_length = MAX(0.0, p_length);
}

float NavigationPathQueryParameters3D::get_path_return_max_length() const
{
	return path_return_max_length;
}

void NavigationPathQueryParameters3D::set_path_return_max_radius(float p_radius)
{
	path_return_max_radius = MAX(0.0, p_radius);
}

float NavigationPathQueryParameters3D::get_path_return_max_radius() const
{
	return path_return_max_radius;
}

void NavigationPathQueryParameters3D::set_path_search_max_polygons(int p_max_polygons)
{
	path_search_max_polygons = p_max_polygons;
}

int NavigationPathQueryParameters3D::get_path_search_max_polygons() const
{
	return path_search_max_polygons;
}

void NavigationPathQueryParameters3D::set_path_search_max_distance(float p_distance)
{
	path_search_max_distance = MAX(0.0, p_distance);
}

float NavigationPathQueryParameters3D::get_path_search_max_distance() const
{
	return path_search_max_distance;
}

////////////////////////////////////////////////////////////////////////////
// NavigationPathQueryResult3D

void NavigationPathQueryResult3D::set_path(const Vector<Vector3>& p_path) { path = p_path; }

const Vector<Vector3>& NavigationPathQueryResult3D::get_path() const { return path; }

void NavigationPathQueryResult3D::set_path_types(const Vector<int32_t>& p_path_types)
{
	path_types = p_path_types;
}

const Vector<int32_t>& NavigationPathQueryResult3D::get_path_types() const { return path_types; }

void NavigationPathQueryResult3D::set_path_owner_ids(const Vector<int64_t>& p_path_owner_ids)
{
	path_owner_ids = p_path_owner_ids;
}

const Vector<int64_t>& NavigationPathQueryResult3D::get_path_owner_ids() const
{
	return path_owner_ids;
}

void NavigationPathQueryResult3D::set_path_length(float p_length) { path_length = p_length; }

float NavigationPathQueryResult3D::get_path_length() const { return path_length; }

void NavigationPathQueryResult3D::reset() {}

////////////////////////////////////////////////////////////////////////////
// NavigationServer3D

bool NavigationServer3D::get_debug_enabled() { return debug_enabled; }

#ifdef DEBUG_ENABLED
Ref<Material> NavigationServer3D::get_debug_navigation_geometry_face_material()
{
	if (debug_navigation_geometry_face_material.is_valid()) {
		return debug_navigation_geometry_face_material;
	}

	Ref<Material> face_material = Ref<Material>(memnew(Material(Material::KIND_STANDARD_3D)));
	face_material->set_shading_mode(Material::SHADING_MODE_UNSHADED);
	face_material->set_transparency(Material::TRANSPARENCY_ALPHA);
	face_material->set_cull_mode(Material::CULL_DISABLED);
	debug_navigation_geometry_face_material = face_material;

	return debug_navigation_geometry_face_material;
}

Ref<Material> NavigationServer3D::get_debug_navigation_geometry_edge_material()
{
	if (debug_navigation_geometry_edge_material.is_valid()) {
		return debug_navigation_geometry_edge_material;
	}

	Ref<Material> line_material = Ref<Material>(memnew(Material(Material::KIND_STANDARD_3D)));
	line_material->set_shading_mode(Material::SHADING_MODE_UNSHADED);
	debug_navigation_geometry_edge_material = line_material;

	return debug_navigation_geometry_edge_material;
}

Ref<Material> NavigationServer3D::get_debug_navigation_geometry_face_disabled_material()
{
	if (debug_navigation_geometry_face_disabled_material.is_valid()) {
		return debug_navigation_geometry_face_disabled_material;
	}

	Ref<Material> face_disabled_material =
		Ref<Material>(memnew(Material(Material::KIND_STANDARD_3D)));
	face_disabled_material->set_shading_mode(Material::SHADING_MODE_UNSHADED);
	face_disabled_material->set_transparency(Material::TRANSPARENCY_ALPHA);

	debug_navigation_geometry_face_disabled_material = face_disabled_material;

	return debug_navigation_geometry_face_disabled_material;
}

Ref<Material> NavigationServer3D::get_debug_navigation_geometry_edge_disabled_material()
{
	if (debug_navigation_geometry_edge_disabled_material.is_valid()) {
		return debug_navigation_geometry_edge_disabled_material;
	}

	Ref<Material> line_disabled_material =
		Ref<Material>(memnew(Material(Material::KIND_STANDARD_3D)));
	line_disabled_material->set_shading_mode(Material::SHADING_MODE_UNSHADED);

	debug_navigation_geometry_edge_disabled_material = line_disabled_material;

	return debug_navigation_geometry_edge_disabled_material;
}

Ref<Material> NavigationServer3D::get_debug_navigation_edge_connections_material()
{
	if (debug_navigation_edge_connections_material.is_valid()) {
		return debug_navigation_edge_connections_material;
	}

	Ref<Material> edge_connections_material =
		Ref<Material>(memnew(Material(Material::KIND_STANDARD_3D)));
	edge_connections_material->set_shading_mode(Material::SHADING_MODE_UNSHADED);
	edge_connections_material->set_render_priority(Material::RENDER_PRIORITY_MAX - 2);

	debug_navigation_edge_connections_material = edge_connections_material;

	return debug_navigation_edge_connections_material;
}

Ref<Material> NavigationServer3D::get_debug_navigation_link_connections_material()
{
	if (debug_navigation_link_connections_material.is_valid()) {
		return debug_navigation_link_connections_material;
	}

	Ref<Material> material = Ref<Material>(memnew(Material(Material::KIND_STANDARD_3D)));
	material->set_shading_mode(Material::SHADING_MODE_UNSHADED);
	material->set_render_priority(Material::RENDER_PRIORITY_MAX - 2);

	debug_navigation_link_connections_material = material;
	return debug_navigation_link_connections_material;
}

Ref<Material> NavigationServer3D::get_debug_navigation_link_connections_disabled_material()
{
	if (debug_navigation_link_connections_disabled_material.is_valid()) {
		return debug_navigation_link_connections_disabled_material;
	}

	Ref<Material> material = Ref<Material>(memnew(Material(Material::KIND_STANDARD_3D)));
	material->set_shading_mode(Material::SHADING_MODE_UNSHADED);
	material->set_render_priority(Material::RENDER_PRIORITY_MAX - 2);

	debug_navigation_link_connections_disabled_material = material;
	return debug_navigation_link_connections_disabled_material;
}

Ref<Material> NavigationServer3D::get_debug_navigation_agent_path_line_material()
{
	if (debug_navigation_agent_path_line_material.is_valid()) {
		return debug_navigation_agent_path_line_material;
	}

	Ref<Material> material = Ref<Material>(memnew(Material(Material::KIND_STANDARD_3D)));
	material->set_shading_mode(Material::SHADING_MODE_UNSHADED);

	material->set_render_priority(Material::RENDER_PRIORITY_MAX - 2);

	debug_navigation_agent_path_line_material = material;
	return debug_navigation_agent_path_line_material;
}

Ref<Material> NavigationServer3D::get_debug_navigation_agent_path_point_material()
{
	if (debug_navigation_agent_path_point_material.is_valid()) {
		return debug_navigation_agent_path_point_material;
	}

	Ref<Material> material = Ref<Material>(memnew(Material(Material::KIND_STANDARD_3D)));
	material->set_point_size(debug_navigation_agent_path_point_size);
	material->set_render_priority(Material::RENDER_PRIORITY_MAX - 2);

	debug_navigation_agent_path_point_material = material;
	return debug_navigation_agent_path_point_material;
}

Ref<Material> NavigationServer3D::get_debug_navigation_avoidance_agents_radius_material()
{
	if (debug_navigation_avoidance_agents_radius_material.is_valid()) {
		return debug_navigation_avoidance_agents_radius_material;
	}

	Ref<Material> material = Ref<Material>(memnew(Material(Material::KIND_STANDARD_3D)));
	material->set_transparency(Material::TRANSPARENCY_ALPHA);
	material->set_cull_mode(Material::CULL_DISABLED);
	material->set_render_priority(Material::RENDER_PRIORITY_MIN + 2);

	debug_navigation_avoidance_agents_radius_material = material;
	return debug_navigation_avoidance_agents_radius_material;
}

Ref<Material> NavigationServer3D::get_debug_navigation_avoidance_obstacles_radius_material()
{
	if (debug_navigation_avoidance_obstacles_radius_material.is_valid()) {
		return debug_navigation_avoidance_obstacles_radius_material;
	}

	Ref<Material> material = Ref<Material>(memnew(Material(Material::KIND_STANDARD_3D)));
	material->set_shading_mode(Material::SHADING_MODE_UNSHADED);
	material->set_transparency(Material::TRANSPARENCY_ALPHA);
	material->set_cull_mode(Material::CULL_DISABLED);
	material->set_render_priority(Material::RENDER_PRIORITY_MIN + 2);

	debug_navigation_avoidance_obstacles_radius_material = material;
	return debug_navigation_avoidance_obstacles_radius_material;
}

Ref<Material>
NavigationServer3D::get_debug_navigation_avoidance_static_obstacle_pushin_face_material()
{
	if (debug_navigation_avoidance_static_obstacle_pushin_face_material.is_valid()) {
		return debug_navigation_avoidance_static_obstacle_pushin_face_material;
	}

	Ref<Material> material = Ref<Material>(memnew(Material(Material::KIND_STANDARD_3D)));
	material->set_shading_mode(Material::SHADING_MODE_UNSHADED);
	material->set_transparency(Material::TRANSPARENCY_ALPHA);
	material->set_cull_mode(Material::CULL_DISABLED);
	material->set_render_priority(Material::RENDER_PRIORITY_MIN + 2);

	debug_navigation_avoidance_static_obstacle_pushin_face_material = material;
	return debug_navigation_avoidance_static_obstacle_pushin_face_material;
}

Ref<Material>
NavigationServer3D::get_debug_navigation_avoidance_static_obstacle_pushout_face_material()
{
	if (debug_navigation_avoidance_static_obstacle_pushout_face_material.is_valid()) {
		return debug_navigation_avoidance_static_obstacle_pushout_face_material;
	}

	Ref<Material> material = Ref<Material>(memnew(Material(Material::KIND_STANDARD_3D)));
	material->set_shading_mode(Material::SHADING_MODE_UNSHADED);
	material->set_transparency(Material::TRANSPARENCY_ALPHA);
	material->set_cull_mode(Material::CULL_DISABLED);
	material->set_render_priority(Material::RENDER_PRIORITY_MIN + 2);

	debug_navigation_avoidance_static_obstacle_pushout_face_material = material;
	return debug_navigation_avoidance_static_obstacle_pushout_face_material;
}

Ref<Material>
NavigationServer3D::get_debug_navigation_avoidance_static_obstacle_pushin_edge_material()
{
	if (debug_navigation_avoidance_static_obstacle_pushin_edge_material.is_valid()) {
		return debug_navigation_avoidance_static_obstacle_pushin_edge_material;
	}

	Ref<Material> material = Ref<Material>(memnew(Material(Material::KIND_STANDARD_3D)));
	material->set_shading_mode(Material::SHADING_MODE_UNSHADED);

	debug_navigation_avoidance_static_obstacle_pushin_edge_material = material;
	return debug_navigation_avoidance_static_obstacle_pushin_edge_material;
}

Ref<Material>
NavigationServer3D::get_debug_navigation_avoidance_static_obstacle_pushout_edge_material()
{
	if (debug_navigation_avoidance_static_obstacle_pushout_edge_material.is_valid()) {
		return debug_navigation_avoidance_static_obstacle_pushout_edge_material;
	}

	Ref<Material> material = Ref<Material>(memnew(Material(Material::KIND_STANDARD_3D)));
	material->set_shading_mode(Material::SHADING_MODE_UNSHADED);

	debug_navigation_avoidance_static_obstacle_pushout_edge_material = material;
	return debug_navigation_avoidance_static_obstacle_pushout_edge_material;
}

void NavigationServer3D::set_debug_navigation_edge_connection_color(const Color& p_color)
{
	debug_navigation_edge_connection_color = p_color;
}

Color NavigationServer3D::get_debug_navigation_edge_connection_color()
{
	return debug_navigation_edge_connection_color;
}

void NavigationServer3D::set_debug_navigation_geometry_edge_color(const Color& p_color)
{
	debug_navigation_geometry_edge_color = p_color;
}

Color NavigationServer3D::get_debug_navigation_geometry_edge_color()
{
	return debug_navigation_geometry_edge_color;
}

void NavigationServer3D::set_debug_navigation_geometry_face_color(const Color& p_color)
{
	debug_navigation_geometry_face_color = p_color;
}

Color NavigationServer3D::get_debug_navigation_geometry_face_color()
{
	return debug_navigation_geometry_face_color;
}

void NavigationServer3D::set_debug_navigation_geometry_edge_disabled_color(const Color& p_color)
{
	debug_navigation_geometry_edge_disabled_color = p_color;
}

Color NavigationServer3D::get_debug_navigation_geometry_edge_disabled_color()
{
	return debug_navigation_geometry_edge_disabled_color;
}

void NavigationServer3D::set_debug_navigation_geometry_face_disabled_color(const Color& p_color)
{
	debug_navigation_geometry_face_disabled_color = p_color;
}

Color NavigationServer3D::get_debug_navigation_geometry_face_disabled_color()
{
	return debug_navigation_geometry_face_disabled_color;
}

void NavigationServer3D::set_debug_navigation_link_connection_color(const Color& p_color)
{
	debug_navigation_link_connection_color = p_color;
}

Color NavigationServer3D::get_debug_navigation_link_connection_color()
{
	return debug_navigation_link_connection_color;
}

void NavigationServer3D::set_debug_navigation_link_connection_disabled_color(const Color& p_color)
{
	debug_navigation_link_connection_disabled_color = p_color;
}

Color NavigationServer3D::get_debug_navigation_link_connection_disabled_color()
{
	return debug_navigation_link_connection_disabled_color;
}

void NavigationServer3D::set_debug_navigation_agent_path_point_size(real_t p_point_size)
{
	debug_navigation_agent_path_point_size = MAX(0.1, p_point_size);
	if (debug_navigation_agent_path_point_material.is_valid()) {
		debug_navigation_agent_path_point_material->set_point_size(
			debug_navigation_agent_path_point_size);
	}
}

real_t NavigationServer3D::get_debug_navigation_agent_path_point_size()
{
	return debug_navigation_agent_path_point_size;
}

void NavigationServer3D::set_debug_navigation_agent_path_color(const Color& p_color)
{
	debug_navigation_agent_path_color = p_color;
}

Color NavigationServer3D::get_debug_navigation_agent_path_color()
{
	return debug_navigation_agent_path_color;
}

bool NavigationServer3D::get_debug_navigation_enable_edge_connections()
{
	return debug_navigation_enable_edge_connections;
}

void NavigationServer3D::set_debug_navigation_enable_edge_connections_xray(const bool p_value)
{
	debug_navigation_enable_edge_connections_xray = p_value;
}

bool NavigationServer3D::get_debug_navigation_enable_edge_connections_xray()
{
	return debug_navigation_enable_edge_connections_xray;
}

bool NavigationServer3D::get_debug_navigation_enable_edge_lines()
{
	return debug_navigation_enable_edge_lines;
}

void NavigationServer3D::set_debug_navigation_enable_edge_lines_xray(const bool p_value)
{
	debug_navigation_enable_edge_lines_xray = p_value;
}

bool NavigationServer3D::get_debug_navigation_enable_edge_lines_xray()
{
	return debug_navigation_enable_edge_lines_xray;
}

bool NavigationServer3D::get_debug_navigation_enable_geometry_face_random_color()
{
	return debug_navigation_enable_geometry_face_random_color;
}

bool NavigationServer3D::get_debug_navigation_enable_link_connections()
{
	return debug_navigation_enable_link_connections;
}

void NavigationServer3D::set_debug_navigation_enable_link_connections_xray(const bool p_value)
{
	debug_navigation_enable_link_connections_xray = p_value;
}

bool NavigationServer3D::get_debug_navigation_enable_link_connections_xray()
{
	return debug_navigation_enable_link_connections_xray;
}

bool NavigationServer3D::get_debug_navigation_avoidance_enable_agents_radius()
{
	return debug_navigation_avoidance_enable_agents_radius;
}

bool NavigationServer3D::get_debug_navigation_avoidance_enable_obstacles_radius()
{
	return debug_navigation_avoidance_enable_obstacles_radius;
}

bool NavigationServer3D::get_debug_navigation_avoidance_enable_obstacles_static()
{
	return debug_navigation_avoidance_enable_obstacles_static;
}

void NavigationServer3D::set_debug_navigation_avoidance_agents_radius_color(const Color& p_color)
{
	debug_navigation_avoidance_agents_radius_color = p_color;
}

Color NavigationServer3D::get_debug_navigation_avoidance_agents_radius_color()
{
	return debug_navigation_avoidance_agents_radius_color;
}

void NavigationServer3D::set_debug_navigation_avoidance_obstacles_radius_color(const Color& p_color)
{
	debug_navigation_avoidance_obstacles_radius_color = p_color;
}

Color NavigationServer3D::get_debug_navigation_avoidance_obstacles_radius_color()
{
	return debug_navigation_avoidance_obstacles_radius_color;
}

void NavigationServer3D::set_debug_navigation_avoidance_static_obstacle_pushin_face_color(
	const Color& p_color)
{
	debug_navigation_avoidance_static_obstacle_pushin_face_color = p_color;
}

Color NavigationServer3D::get_debug_navigation_avoidance_static_obstacle_pushin_face_color()
{
	return debug_navigation_avoidance_static_obstacle_pushin_face_color;
}

void NavigationServer3D::set_debug_navigation_avoidance_static_obstacle_pushout_face_color(
	const Color& p_color)
{
	debug_navigation_avoidance_static_obstacle_pushout_face_color = p_color;
}

Color NavigationServer3D::get_debug_navigation_avoidance_static_obstacle_pushout_face_color()
{
	return debug_navigation_avoidance_static_obstacle_pushout_face_color;
}

void NavigationServer3D::set_debug_navigation_avoidance_static_obstacle_pushin_edge_color(
	const Color& p_color)
{
	debug_navigation_avoidance_static_obstacle_pushin_edge_color = p_color;
}

Color NavigationServer3D::get_debug_navigation_avoidance_static_obstacle_pushin_edge_color()
{
	return debug_navigation_avoidance_static_obstacle_pushin_edge_color;
}

void NavigationServer3D::set_debug_navigation_avoidance_static_obstacle_pushout_edge_color(
	const Color& p_color)
{
	debug_navigation_avoidance_static_obstacle_pushout_edge_color = p_color;
}

Color NavigationServer3D::get_debug_navigation_avoidance_static_obstacle_pushout_edge_color()
{
	return debug_navigation_avoidance_static_obstacle_pushout_edge_color;
}

bool NavigationServer3D::get_debug_navigation_enable_agent_paths()
{
	return debug_navigation_enable_agent_paths;
}

void NavigationServer3D::set_debug_navigation_enable_agent_paths_xray(const bool p_value)
{
	debug_navigation_enable_agent_paths_xray = p_value;
}

bool NavigationServer3D::get_debug_navigation_enable_agent_paths_xray()
{
	return debug_navigation_enable_agent_paths_xray;
}

bool NavigationServer3D::get_debug_navigation_enabled() { return debug_navigation_enabled; }

bool NavigationServer3D::get_debug_avoidance_enabled() { return debug_avoidance_enabled; }

#endif // DEBUG_ENABLED


void NavigationServer3D::initialize()
{
	_initialized = true;
}

void NavigationServer3D::finalize()
{
	if (!_initialized) {
		return;
	}
#ifdef DEBUG_ENABLED
	debug_navigation_geometry_edge_material.unref();
	debug_navigation_geometry_face_material.unref();
	debug_navigation_geometry_edge_disabled_material.unref();
	debug_navigation_geometry_face_disabled_material.unref();
	debug_navigation_edge_connections_material.unref();
	debug_navigation_link_connections_material.unref();
	debug_navigation_link_connections_disabled_material.unref();
	debug_navigation_avoidance_agents_radius_material.unref();
	debug_navigation_avoidance_obstacles_radius_material.unref();
	debug_navigation_avoidance_static_obstacle_pushin_face_material.unref();
	debug_navigation_avoidance_static_obstacle_pushout_face_material.unref();
	debug_navigation_avoidance_static_obstacle_pushin_edge_material.unref();
	debug_navigation_avoidance_static_obstacle_pushout_edge_material.unref();
	debug_navigation_agent_path_line_material.unref();
	debug_navigation_agent_path_point_material.unref();
#endif // DEBUG_ENABLED
	_initialized = false;
}

void NavigationServer3D::set_active(bool p_active) {}

void NavigationServer3D::sync() {}

void NavigationServer3D::process(double p_delta_time) {}

void NavigationServer3D::physics_process(double p_delta_time) {}

void NavigationServer3D::free_rid(RID p_rid) {}

int NavigationServer3D::get_process_info(ProcessInfo p_info) { return 0; }

RID NavigationServer3D::map_create() { return RID(); }

RID NavigationServer3D::region_create() { return RID(); }

void NavigationServer3D::region_set_map(RID p_region, RID p_map) {}

void NavigationServer3D::region_set_transform(RID p_region, Transform3D p_transform) {}

void NavigationServer3D::region_set_enabled(RID p_region, bool p_enabled) {}

void NavigationServer3D::region_set_use_edge_connections(RID p_region, bool p_enabled) {}

void NavigationServer3D::region_set_navigation_layers(RID p_region, uint32_t p_navigation_layers) {}

void NavigationServer3D::region_set_enter_cost(RID p_region, real_t p_enter_cost) {}

void NavigationServer3D::region_set_travel_cost(RID p_region, real_t p_travel_cost) {}

RID NavigationServer3D::link_create() { return RID(); }

void NavigationServer3D::link_set_map(RID p_link, RID p_map) {}

void NavigationServer3D::link_set_start_position(RID p_link, Vector3 p_position) {}

void NavigationServer3D::link_set_end_position(RID p_link, Vector3 p_position) {}

void NavigationServer3D::link_set_enabled(RID p_link, bool p_enabled) {}

void NavigationServer3D::link_set_navigation_layers(RID p_link, uint32_t p_navigation_layers) {}

void NavigationServer3D::link_set_enter_cost(RID p_link, real_t p_enter_cost) {}

void NavigationServer3D::link_set_travel_cost(RID p_link, real_t p_travel_cost) {}

RID NavigationServer3D::obstacle_create() { return RID(); }

void NavigationServer3D::obstacle_set_map(RID p_obstacle, RID p_map) {}

void NavigationServer3D::obstacle_set_use_3d_avoidance(RID p_obstacle, bool p_enabled) {}

void NavigationServer3D::obstacle_set_position(RID p_obstacle, Vector3 p_position) {}

void NavigationServer3D::obstacle_set_radius(RID p_obstacle, real_t p_radius) {}

void NavigationServer3D::obstacle_set_vertices(RID p_obstacle, const Vector<Vector3>& p_vertices) {}

void NavigationServer3D::obstacle_set_height(RID p_obstacle, real_t p_height) {}

void NavigationServer3D::obstacle_set_avoidance_enabled(RID p_obstacle, bool p_enabled) {}

void NavigationServer3D::obstacle_set_velocity(RID p_obstacle, Vector3 p_velocity) {}

void NavigationServer3D::obstacle_set_avoidance_layers(RID p_obstacle, uint32_t p_layers) {}

void NavigationServer3D::obstacle_set_paused(RID p_obstacle, bool p_paused) {}

RID NavigationServer3D::agent_create() { return RID(); }

void NavigationServer3D::agent_set_map(RID p_agent, RID p_map) {}

void NavigationServer3D::agent_set_position(RID p_agent, Vector3 p_position) {}

void NavigationServer3D::agent_set_velocity(RID p_agent, Vector3 p_velocity) {}

void NavigationServer3D::agent_set_velocity_forced(RID p_agent, Vector3 p_velocity) {}

void NavigationServer3D::agent_set_radius(RID p_agent, real_t p_radius) {}

void NavigationServer3D::agent_set_height(RID p_agent, real_t p_height) {}

void NavigationServer3D::agent_set_neighbor_distance(RID p_agent, real_t p_distance) {}

void NavigationServer3D::agent_set_max_neighbors(RID p_agent, int p_count) {}

void NavigationServer3D::agent_set_time_horizon_agents(RID p_agent, real_t p_time_horizon) {}

void NavigationServer3D::agent_set_time_horizon_obstacles(RID p_agent, real_t p_time_horizon) {}

void NavigationServer3D::agent_set_max_speed(RID p_agent, real_t p_max_speed) {}

void NavigationServer3D::agent_set_avoidance_layers(RID p_agent, uint32_t p_layers) {}

void NavigationServer3D::agent_set_avoidance_mask(RID p_agent, uint32_t p_mask) {}

void NavigationServer3D::agent_set_avoidance_priority(RID p_agent, real_t p_priority) {}

void NavigationServer3D::agent_set_paused(RID p_agent, bool p_paused) {}
#endif // !defined(NAVIGATION_3D_DISABLED)

// ---------------------------------------------------------------------------
// NavigationServer2D & NavMeshGenerator2D
// ---------------------------------------------------------------------------

#if !defined(NAVIGATION_2D_DISABLED)
#include "servers/display/display_server.hh"

#include "servers/display/display_server.hh" // IWYU pragma: keep. Needed to bind `Node *` arg.

////////////////////////////////////////////////////////////////////////////
// NavigationPathQueryParameters2D

void NavigationPathQueryParameters2D::set_pathfinding_algorithm(
	const NavigationPathQueryParameters2D::PathfindingAlgorithm p_pathfinding_algorithm)
{
	pathfinding_algorithm = p_pathfinding_algorithm;
}

NavigationPathQueryParameters2D::PathfindingAlgorithm
NavigationPathQueryParameters2D::get_pathfinding_algorithm() const
{
	return pathfinding_algorithm;
}

void NavigationPathQueryParameters2D::set_path_postprocessing(
	const NavigationPathQueryParameters2D::PathPostProcessing p_path_postprocessing)
{
	path_postprocessing = p_path_postprocessing;
}

NavigationPathQueryParameters2D::PathPostProcessing
NavigationPathQueryParameters2D::get_path_postprocessing() const
{
	return path_postprocessing;
}

void NavigationPathQueryParameters2D::set_map(RID p_map) { map = p_map; }

RID NavigationPathQueryParameters2D::get_map() const { return map; }

void NavigationPathQueryParameters2D::set_start_position(Vector2 p_start_position)
{
	start_position = p_start_position;
}

Vector2 NavigationPathQueryParameters2D::get_start_position() const { return start_position; }

void NavigationPathQueryParameters2D::set_target_position(Vector2 p_target_position)
{
	target_position = p_target_position;
}

Vector2 NavigationPathQueryParameters2D::get_target_position() const { return target_position; }

void NavigationPathQueryParameters2D::set_navigation_layers(uint32_t p_navigation_layers)
{
	navigation_layers = p_navigation_layers;
}

uint32_t NavigationPathQueryParameters2D::get_navigation_layers() const
{
	return navigation_layers;
}

void NavigationPathQueryParameters2D::set_metadata_flags(uint32_t p_flags)
{
	metadata_flags = (int64_t)p_flags;
}

uint32_t NavigationPathQueryParameters2D::get_metadata_flags() const
{
	return (int64_t)metadata_flags;
}

void NavigationPathQueryParameters2D::set_simplify_path(bool p_enabled)
{
	simplify_path = p_enabled;
}

bool NavigationPathQueryParameters2D::get_simplify_path() const { return simplify_path; }

void NavigationPathQueryParameters2D::set_simplify_epsilon(real_t p_epsilon)
{
	simplify_epsilon = MAX(0.0, p_epsilon);
}

real_t NavigationPathQueryParameters2D::get_simplify_epsilon() const { return simplify_epsilon; }

void NavigationPathQueryParameters2D::set_path_return_max_length(float p_length)
{
	path_return_max_length = MAX(0.0, p_length);
}

float NavigationPathQueryParameters2D::get_path_return_max_length() const
{
	return path_return_max_length;
}

void NavigationPathQueryParameters2D::set_path_return_max_radius(float p_radius)
{
	path_return_max_radius = MAX(0.0, p_radius);
}

float NavigationPathQueryParameters2D::get_path_return_max_radius() const
{
	return path_return_max_radius;
}

void NavigationPathQueryParameters2D::set_path_search_max_polygons(int p_max_polygons)
{
	path_search_max_polygons = p_max_polygons;
}

int NavigationPathQueryParameters2D::get_path_search_max_polygons() const
{
	return path_search_max_polygons;
}

void NavigationPathQueryParameters2D::set_path_search_max_distance(float p_distance)
{
	path_search_max_distance = MAX(0.0, p_distance);
}

float NavigationPathQueryParameters2D::get_path_search_max_distance() const
{
	return path_search_max_distance;
}

////////////////////////////////////////////////////////////////////////////
// NavigationPathQueryResult2D

void NavigationPathQueryResult2D::set_path(const Vector<Vector2>& p_path) { path = p_path; }

const Vector<Vector2>& NavigationPathQueryResult2D::get_path() const { return path; }

void NavigationPathQueryResult2D::set_path_types(const Vector<int32_t>& p_path_types)
{
	path_types = p_path_types;
}

const Vector<int32_t>& NavigationPathQueryResult2D::get_path_types() const { return path_types; }

void NavigationPathQueryResult2D::set_path_owner_ids(const Vector<int64_t>& p_path_owner_ids)
{
	path_owner_ids = p_path_owner_ids;
}

const Vector<int64_t>& NavigationPathQueryResult2D::get_path_owner_ids() const
{
	return path_owner_ids;
}

void NavigationPathQueryResult2D::set_path_length(float p_length) { path_length = p_length; }

float NavigationPathQueryResult2D::get_path_length() const { return path_length; }

void NavigationPathQueryResult2D::reset() {}

////////////////////////////////////////////////////////////////////////////
// NavigationServer2D

bool NavigationServer2D::get_debug_enabled() { return debug_enabled; }

#ifdef DEBUG_ENABLED

bool NavigationServer2D::get_debug_navigation_enabled() { return debug_navigation_enabled; }

bool NavigationServer2D::get_debug_avoidance_enabled() { return debug_avoidance_enabled; }

void NavigationServer2D::set_debug_navigation_link_connection_color(const Color& p_color)
{
	debug_navigation_link_connection_color = p_color;
}

Color NavigationServer2D::get_debug_navigation_link_connection_color()
{
	return debug_navigation_link_connection_color;
}

void NavigationServer2D::set_debug_navigation_link_connection_disabled_color(const Color& p_color)
{
	debug_navigation_link_connection_disabled_color = p_color;
}

Color NavigationServer2D::get_debug_navigation_link_connection_disabled_color()
{
	return debug_navigation_link_connection_disabled_color;
}

void NavigationServer2D::set_debug_navigation_enable_edge_lines(const bool p_value)
{
	debug_navigation_enable_edge_lines = p_value;
}

bool NavigationServer2D::get_debug_navigation_enable_edge_lines()
{
	return debug_navigation_enable_edge_lines;
}

void NavigationServer2D::set_debug_navigation_agent_path_color(const Color& p_color)
{
	debug_navigation_agent_path_color = p_color;
}

Color NavigationServer2D::get_debug_navigation_agent_path_color()
{
	return debug_navigation_agent_path_color;
}

void NavigationServer2D::set_debug_navigation_enable_agent_paths(const bool p_value)
{
	debug_navigation_enable_agent_paths = p_value;
}

bool NavigationServer2D::get_debug_navigation_enable_agent_paths()
{
	return debug_navigation_enable_agent_paths;
}

void NavigationServer2D::set_debug_navigation_agent_path_point_size(real_t p_point_size)
{
	debug_navigation_agent_path_point_size = p_point_size;
}

real_t NavigationServer2D::get_debug_navigation_agent_path_point_size()
{
	return debug_navigation_agent_path_point_size;
}

void NavigationServer2D::set_debug_navigation_avoidance_enable_agents_radius(const bool p_value)
{
	debug_navigation_avoidance_enable_agents_radius = p_value;
}

bool NavigationServer2D::get_debug_navigation_avoidance_enable_agents_radius()
{
	return debug_navigation_avoidance_enable_agents_radius;
}

void NavigationServer2D::set_debug_navigation_avoidance_enable_obstacles_radius(const bool p_value)
{
	debug_navigation_avoidance_enable_obstacles_radius = p_value;
}

bool NavigationServer2D::get_debug_navigation_avoidance_enable_obstacles_radius()
{
	return debug_navigation_avoidance_enable_obstacles_radius;
}

void NavigationServer2D::set_debug_navigation_avoidance_agents_radius_color(const Color& p_color)
{
	debug_navigation_avoidance_agents_radius_color = p_color;
}

Color NavigationServer2D::get_debug_navigation_avoidance_agents_radius_color()
{
	return debug_navigation_avoidance_agents_radius_color;
}

void NavigationServer2D::set_debug_navigation_avoidance_obstacles_radius_color(const Color& p_color)
{
	debug_navigation_avoidance_obstacles_radius_color = p_color;
}

Color NavigationServer2D::get_debug_navigation_avoidance_obstacles_radius_color()
{
	return debug_navigation_avoidance_obstacles_radius_color;
}

void NavigationServer2D::set_debug_navigation_avoidance_static_obstacle_pushin_face_color(
	const Color& p_color)
{
	debug_navigation_avoidance_static_obstacle_pushin_face_color = p_color;
}

Color NavigationServer2D::get_debug_navigation_avoidance_static_obstacle_pushin_face_color()
{
	return debug_navigation_avoidance_static_obstacle_pushin_face_color;
}

void NavigationServer2D::set_debug_navigation_avoidance_static_obstacle_pushout_face_color(
	const Color& p_color)
{
	debug_navigation_avoidance_static_obstacle_pushout_face_color = p_color;
}

Color NavigationServer2D::get_debug_navigation_avoidance_static_obstacle_pushout_face_color()
{
	return debug_navigation_avoidance_static_obstacle_pushout_face_color;
}

void NavigationServer2D::set_debug_navigation_avoidance_static_obstacle_pushin_edge_color(
	const Color& p_color)
{
	debug_navigation_avoidance_static_obstacle_pushin_edge_color = p_color;
}

Color NavigationServer2D::get_debug_navigation_avoidance_static_obstacle_pushin_edge_color()
{
	return debug_navigation_avoidance_static_obstacle_pushin_edge_color;
}

void NavigationServer2D::set_debug_navigation_avoidance_static_obstacle_pushout_edge_color(
	const Color& p_color)
{
	debug_navigation_avoidance_static_obstacle_pushout_edge_color = p_color;
}

Color NavigationServer2D::get_debug_navigation_avoidance_static_obstacle_pushout_edge_color()
{
	return debug_navigation_avoidance_static_obstacle_pushout_edge_color;
}

void NavigationServer2D::set_debug_navigation_avoidance_enable_obstacles_static(const bool p_value)
{
	debug_navigation_avoidance_enable_obstacles_static = p_value;
}

bool NavigationServer2D::get_debug_navigation_avoidance_enable_obstacles_static()
{
	return debug_navigation_avoidance_enable_obstacles_static;
}

void NavigationServer2D::set_debug_navigation_geometry_face_color(const Color& p_color)
{
	if (!_initialized) {
		return;
	}
	debug_navigation_geometry_face_color = p_color;
}

Color NavigationServer2D::get_debug_navigation_geometry_face_color()
{
	if (!_initialized) {
		return Color(0.0, 1.0, 1.0, 0.4);
	}
	return debug_navigation_geometry_face_color;
}

void NavigationServer2D::set_debug_navigation_geometry_edge_color(const Color& p_color)
{
	if (!_initialized) {
		return;
	}
	debug_navigation_geometry_edge_color = p_color;
}

Color NavigationServer2D::get_debug_navigation_geometry_edge_color()
{
	if (!_initialized) {
		return Color(0.0, 1.0, 1.0, 0.8);
	}
	return debug_navigation_geometry_edge_color;
}

void NavigationServer2D::set_debug_navigation_geometry_face_disabled_color(const Color& p_color)
{
	if (!_initialized) {
		return;
	}
	debug_navigation_geometry_face_disabled_color = p_color;
}

Color NavigationServer2D::get_debug_navigation_geometry_face_disabled_color()
{
	if (!_initialized) {
		return Color(1.0, 0.0, 0.0, 0.4);
	}
	return debug_navigation_geometry_face_disabled_color;
}

void NavigationServer2D::set_debug_navigation_geometry_edge_disabled_color(const Color& p_color)
{
	if (!_initialized) {
		return;
	}
	debug_navigation_geometry_edge_disabled_color = p_color;
}

Color NavigationServer2D::get_debug_navigation_geometry_edge_disabled_color()
{
	if (!_initialized) {
		return Color(1.0, 0.0, 0.0, 0.8);
	}
	return debug_navigation_geometry_edge_disabled_color;
}

void NavigationServer2D::set_debug_navigation_edge_connection_color(const Color& p_color)
{
	if (!_initialized) {
		return;
	}
	debug_navigation_edge_connection_color = p_color;
}

Color NavigationServer2D::get_debug_navigation_edge_connection_color()
{
	if (!_initialized) {
		return Color(1.0, 0.0, 1.0, 0.4);
	}
	return debug_navigation_edge_connection_color;
}

void NavigationServer2D::set_debug_navigation_enable_edge_connections(bool p_enable)
{
	if (!_initialized) {
		return;
	}
	debug_navigation_enable_edge_connections = p_enable;
}

bool NavigationServer2D::get_debug_navigation_enable_edge_connections()
{
	if (!_initialized) {
		return false;
	}
	return debug_navigation_enable_edge_connections;
}

void NavigationServer2D::set_debug_navigation_enable_geometry_face_random_color(bool p_enable)
{
	if (!_initialized) {
		return;
	}
	debug_navigation_enable_geometry_face_random_color = p_enable;
}

bool NavigationServer2D::get_debug_navigation_enable_geometry_face_random_color()
{
	if (!_initialized) {
		return false;
	}
	return debug_navigation_enable_geometry_face_random_color;
}

void NavigationServer2D::set_debug_navigation_enable_agent_radius(bool p_enable)
{
	if (!_initialized) {
		return;
	}
	debug_navigation_enable_agent_radius = p_enable;
}

bool NavigationServer2D::get_debug_navigation_enable_agent_radius()
{
	if (!_initialized) {
		return false;
	}
	return debug_navigation_enable_agent_radius;
}

void NavigationServer2D::set_debug_navigation_enable_obstacles(bool p_enable)
{
	if (!_initialized) {
		return;
	}
	debug_navigation_enable_obstacles = p_enable;
}

bool NavigationServer2D::get_debug_navigation_enable_obstacles()
{
	if (!_initialized) {
		return false;
	}
	return debug_navigation_enable_obstacles;
}

void NavigationServer2D::set_debug_navigation_enable_link_connections(bool p_enable)
{
	if (!_initialized) {
		return;
	}
	debug_navigation_enable_link_connections = p_enable;
}

bool NavigationServer2D::get_debug_navigation_enable_link_connections()
{
	if (!_initialized) {
		return false;
	}
	return debug_navigation_enable_link_connections;
}
#endif // DEBUG_ENABLED


void NavigationServer2D::initialize()
{
	_initialized = true;
}

void NavigationServer2D::finalize()
{
	_initialized = false;
}

void NavigationServer2D::process(double p_delta_time) {}

void NavigationServer2D::free_rid(RID p_rid) {}

int NavigationServer2D::get_process_info(ProcessInfo p_info) { return 0; }

RID NavigationServer2D::map_create() { return RID(); }

void NavigationServer2D::map_set_active(RID p_map, bool p_active) {}

void NavigationServer2D::map_set_cell_size(RID p_map, real_t p_cell_size) {}

real_t NavigationServer2D::map_get_link_connection_radius(RID p_map) { return 0.0; }

bool NavigationServer2D::map_get_use_edge_connections(RID p_map) { return false; }

real_t NavigationServer2D::map_get_edge_connection_margin(RID p_map) { return 0.0; }

void NavigationServer2D::region_set_map(RID p_region, RID p_map) {}

void NavigationServer2D::region_set_transform(RID p_region, Transform2D p_transform) {}

void NavigationServer2D::region_set_use_edge_connections(RID p_region, bool p_enabled) {}

void NavigationServer2D::region_set_navigation_layers(RID p_region, uint32_t p_navigation_layers) {}

void NavigationServer2D::region_set_enter_cost(RID p_region, real_t p_enter_cost) {}

void NavigationServer2D::region_set_travel_cost(RID p_region, real_t p_travel_cost) {}

int NavigationServer2D::region_get_connections_count(RID p_region) { return 0; }

Vector2 NavigationServer2D::region_get_connection_pathway_start(RID p_region, int p_connection_id)
{
	return Vector2();
}

Vector2 NavigationServer2D::region_get_connection_pathway_end(RID p_region, int p_connection_id)
{
	return Vector2();
}

RID NavigationServer2D::link_create() { return RID(); }

void NavigationServer2D::link_set_map(RID p_link, RID p_map) {}

void NavigationServer2D::link_set_enabled(RID p_link, bool p_enabled) {}

void NavigationServer2D::link_set_bidirectional(RID p_link, bool p_bidirectional) {}

void NavigationServer2D::link_set_navigation_layers(RID p_link, uint32_t p_navigation_layers) {}

void NavigationServer2D::link_set_enter_cost(RID p_link, real_t p_enter_cost) {}

void NavigationServer2D::link_set_travel_cost(RID p_link, real_t p_travel_cost) {}

RID NavigationServer2D::obstacle_create() { return RID(); }

void NavigationServer2D::obstacle_set_map(RID p_obstacle, RID p_map) {}

void NavigationServer2D::obstacle_set_radius(RID p_obstacle, real_t p_radius) {}

void NavigationServer2D::obstacle_set_velocity(RID p_obstacle, Vector2 p_velocity) {}

void NavigationServer2D::obstacle_set_vertices(RID p_obstacle, const Vector<Vector2>& p_vertices) {}

void NavigationServer2D::obstacle_set_avoidance_layers(RID p_obstacle, uint32_t p_layers) {}

void NavigationServer2D::obstacle_set_avoidance_enabled(RID p_obstacle, bool p_enabled) {}

void NavigationServer2D::obstacle_set_paused(RID p_obstacle, bool p_paused) {}

void NavigationServer2D::agent_set_map(RID p_agent, RID p_map) {}

void NavigationServer2D::agent_set_position(RID p_agent, Vector2 p_position) {}

void NavigationServer2D::agent_set_velocity(RID p_agent, Vector2 p_velocity) {}

void NavigationServer2D::agent_set_velocity_forced(RID p_agent, Vector2 p_velocity) {}

void NavigationServer2D::agent_set_radius(RID p_agent, real_t p_radius) {}

void NavigationServer2D::agent_set_neighbor_distance(RID p_agent, real_t p_distance) {}

void NavigationServer2D::agent_set_max_neighbors(RID p_agent, int p_count) {}

void NavigationServer2D::agent_set_time_horizon_agents(RID p_agent, real_t p_time_horizon) {}

void NavigationServer2D::agent_set_time_horizon_obstacles(RID p_agent, real_t p_time_horizon) {}

void NavigationServer2D::agent_set_max_speed(RID p_agent, real_t p_max_speed) {}

void NavigationServer2D::agent_set_avoidance_layers(RID p_agent, uint32_t p_layers) {}

void NavigationServer2D::agent_set_avoidance_mask(RID p_agent, uint32_t p_mask) {}

void NavigationServer2D::agent_set_avoidance_priority(RID p_agent, real_t p_priority) {}

void NavigationServer2D::agent_set_paused(RID p_agent, bool p_paused) {}
#endif // !defined(NAVIGATION_2D_DISABLED)

#ifndef NAVIGATION_2D_DISABLED

#include "servers/display/display_server.hh"
#include "servers/display/display_server.hh"

#include "servers/display/display_server.hh"
#include "servers/display/display_server.hh"
#include "thirdparty/rvo2/rvo2_2d/Obstacle2d.h"

#ifdef CLIPPER2_ENABLED
#include <thirdparty/clipper2/include/clipper2/clipper.h>
#include <thirdparty/misc/polypartition.h>
#include "servers/display/display_server.hh"

Mutex NavMeshGenerator2D::baking_navmesh_mutex;
Mutex NavMeshGenerator2D::generator_task_mutex;
bool NavMeshGenerator2D::use_threads = true;
bool NavMeshGenerator2D::baking_use_multiple_threads = true;
bool NavMeshGenerator2D::baking_use_high_priority_threads = true;
HashSet<Ref<NavigationPolygon>> NavMeshGenerator2D::baking_navmeshes;

void NavMeshGenerator2D::initialize()
{
	_initialized = true;
}

void NavMeshGenerator2D::finalize()
{
	if (!_initialized) {
		return;
	}
	cleanup();
	_initialized = false;
}

void NavMeshGenerator2D::finish() { cleanup(); }

bool NavMeshGenerator2D::is_baking(Ref<NavigationPolygon> p_navigation_polygon)
{
	MutexLock baking_navmesh_lock(baking_navmesh_mutex);
	return baking_navmeshes.has(p_navigation_polygon);
}

void NavMeshGenerator2D::generator_thread_bake(void* p_arg)
{
	NavMeshGeneratorTask2D* generator_task = static_cast<NavMeshGeneratorTask2D*>(p_arg);

	generator_bake_from_source_geometry_data(
		generator_task->first.first, generator_task->first.second);

	generator_task->second = TaskStatus::BAKING_FINISHED;
}



static void generator_recursive_process_polytree_items(
	List<TPPLPoly>& p_tppl_in_polygon, const Clipper2Lib::PolyPathD* p_polypath_item)
{
	using namespace Clipper2Lib;

	TPPLPoly tp;
	int size = p_polypath_item->Polygon().size();
	tp.Init(size);

	int j = 0;
	for (const PointD& polypath_point : p_polypath_item->Polygon()) {
		tp[j] =
			Vector2(static_cast<real_t>(polypath_point.x), static_cast<real_t>(polypath_point.y));
		++j;
	}

	if (p_polypath_item->IsHole()) {
		tp.SetOrientation(TPPL_ORIENTATION_CW);
		tp.SetHole(true);
	}
	else {
		tp.SetOrientation(TPPL_ORIENTATION_CCW);
	}
	p_tppl_in_polygon.push_back(tp);

	for (size_t i = 0; i < p_polypath_item->Count(); i++) {
		const PolyPathD* polypath_item = p_polypath_item->Child(i);
		generator_recursive_process_polytree_items(p_tppl_in_polygon, polypath_item);
	}
}

void NavMeshGenerator2D::generator_bake_from_source_geometry_data(
	Ref<NavigationPolygon> p_navigation_mesh,
	Ref<NavigationMeshSourceGeometryData2D> p_source_geometry_data)
{
	if (p_navigation_mesh.is_null() || p_source_geometry_data.is_null()) {
		return;
	}

	using namespace Clipper2Lib;
	PathsD traversable_polygon_paths;
	PathsD obstruction_polygon_paths;
	bool empty_projected_obstructions = true;
	{
		RWLockRead read_lock(p_source_geometry_data->geometry_rwlock);

		const Vector<Vector<Vector2>>& traversable_outlines =
			p_source_geometry_data->traversable_outlines;
		int outline_count = p_navigation_mesh->get_outline_count();

		if (outline_count == 0 &&
			(!p_source_geometry_data->has_data() || (traversable_outlines.is_empty()))) {
			return;
		}

		const Vector<Vector<Vector2>>& obstruction_outlines =
			p_source_geometry_data->obstruction_outlines;
		const Vector<NavigationMeshSourceGeometryData2D::ProjectedObstruction>&
			projected_obstructions = p_source_geometry_data->_projected_obstructions;

		traversable_polygon_paths.reserve(outline_count + traversable_outlines.size());
		obstruction_polygon_paths.reserve(obstruction_outlines.size());

		for (int i = 0; i < outline_count; i++) {
			const Vector<Vector2>& traversable_outline = p_navigation_mesh->get_outline(i);
			PathD subject_path;
			subject_path.reserve(traversable_outline.size());
			for (const Vector2& traversable_point : traversable_outline) {
				subject_path.emplace_back(traversable_point.x, traversable_point.y);
			}
			traversable_polygon_paths.push_back(std::move(subject_path));
		}

		for (const Vector<Vector2>& traversable_outline : traversable_outlines) {
			PathD subject_path;
			subject_path.reserve(traversable_outline.size());
			for (const Vector2& traversable_point : traversable_outline) {
				subject_path.emplace_back(traversable_point.x, traversable_point.y);
			}
			traversable_polygon_paths.push_back(std::move(subject_path));
		}

		empty_projected_obstructions = projected_obstructions.is_empty();
		if (!empty_projected_obstructions) {
			for (const NavigationMeshSourceGeometryData2D::ProjectedObstruction&
					 projected_obstruction : projected_obstructions) {
				if (projected_obstruction.first.second) {
					continue;
				}
				if (projected_obstruction.first.first.is_empty() ||
					projected_obstruction.first.first.size() % 2 != 0) {
					continue;
				}

				PathD clip_path;
				clip_path.reserve(projected_obstruction.first.first.size() / 2);
				for (int i = 0; i < projected_obstruction.first.first.size() / 2; i++) {
					clip_path.emplace_back(projected_obstruction.first.first[i * 2],
						projected_obstruction.first.first[i * 2 + 1]);
				}
				if (!IsPositive(clip_path)) {
					for (size_t l = 0, r = clip_path.size(); l + 1 < r; ++l, --r) { SWAP(clip_path[l], clip_path[r - 1]); }
				}
				obstruction_polygon_paths.push_back(std::move(clip_path));
			}
		}

		for (const Vector<Vector2>& obstruction_outline : obstruction_outlines) {
			PathD clip_path;
			clip_path.reserve(obstruction_outline.size());
			for (const Vector2& obstruction_point : obstruction_outline) {
				clip_path.emplace_back(obstruction_point.x, obstruction_point.y);
			}
			obstruction_polygon_paths.push_back(std::move(clip_path));
		}
	}

	Rect2 baking_rect = p_navigation_mesh->get_baking_rect();
	if (baking_rect.has_area()) {
		Vector2 baking_rect_offset = p_navigation_mesh->get_baking_rect_offset();

		const int rect_begin_x = baking_rect.position[0] + baking_rect_offset.x;
		const int rect_begin_y = baking_rect.position[1] + baking_rect_offset.y;
		const int rect_end_x = baking_rect.position[0] + baking_rect.size[0] + baking_rect_offset.x;
		const int rect_end_y = baking_rect.position[1] + baking_rect.size[1] + baking_rect_offset.y;

		RectD clipper_rect = RectD(rect_begin_x, rect_begin_y, rect_end_x, rect_end_y);

		traversable_polygon_paths = RectClip(clipper_rect, traversable_polygon_paths);
		obstruction_polygon_paths = RectClip(clipper_rect, obstruction_polygon_paths);
	}

	// first merge all traversable polygons according to user specified fill rule
	PathsD dummy_clip_path;
	traversable_polygon_paths =
		Union(traversable_polygon_paths, dummy_clip_path, FillRule::NonZero);
	// merge all obstruction polygons, don't allow holes for what is considered "solid" 2D geometry
	obstruction_polygon_paths =
		Union(obstruction_polygon_paths, dummy_clip_path, FillRule::NonZero);

	PathsD path_solution =
		Difference(traversable_polygon_paths, obstruction_polygon_paths, FillRule::NonZero);

	real_t agent_radius_offset = p_navigation_mesh->get_agent_radius();
	if (agent_radius_offset > 0.0) {
		path_solution =
			InflatePaths(path_solution, -agent_radius_offset, JoinType::Miter, EndType::Polygon);
	}

	// Apply obstructions that are not affected by agent radius, the ones with carve enabled.
	if (!empty_projected_obstructions) {
		RWLockRead read_lock(p_source_geometry_data->geometry_rwlock);
		const Vector<NavigationMeshSourceGeometryData2D::ProjectedObstruction>&
			projected_obstructions = p_source_geometry_data->_projected_obstructions;
		obstruction_polygon_paths.resize(0);
		for (const NavigationMeshSourceGeometryData2D::ProjectedObstruction& projected_obstruction :
			projected_obstructions) {
			if (!projected_obstruction.first.second) {
				continue;
			}
			if (projected_obstruction.first.first.is_empty() ||
				projected_obstruction.first.first.size() % 2 != 0) {
				continue;
			}

			PathD clip_path;
			clip_path.reserve(projected_obstruction.first.first.size() / 2);
			for (int i = 0; i < projected_obstruction.first.first.size() / 2; i++) {
				clip_path.emplace_back(projected_obstruction.first.first[i * 2],
					projected_obstruction.first.first[i * 2 + 1]);
			}
			if (!IsPositive(clip_path)) {
				for (size_t l = 0, r = clip_path.size(); l + 1 < r; ++l, --r) { SWAP(clip_path[l], clip_path[r - 1]); }
			}
			obstruction_polygon_paths.push_back(std::move(clip_path));
		}
		if (obstruction_polygon_paths.size() > 0) {
			path_solution = Difference(path_solution, obstruction_polygon_paths, FillRule::NonZero);
		}
	}

	// path_solution = RamerDouglasPeucker(path_solution, 0.025); //

	real_t border_size = p_navigation_mesh->get_border_size();
	if (baking_rect.has_area() && border_size > 0.0) {
		Vector2 baking_rect_offset = p_navigation_mesh->get_baking_rect_offset();

		const double rect_begin_x = baking_rect.position[0] + baking_rect_offset.x + border_size;
		const double rect_begin_y = baking_rect.position[1] + baking_rect_offset.y + border_size;
		const double rect_end_x =
			baking_rect.position[0] + baking_rect.size[0] + baking_rect_offset.x - border_size;
		const double rect_end_y =
			baking_rect.position[1] + baking_rect.size[1] + baking_rect_offset.y - border_size;

		RectD clipper_rect = RectD(rect_begin_x, rect_begin_y, rect_end_x, rect_end_y);

		path_solution = RectClip(clipper_rect, path_solution);
	}

	if (path_solution.size() == 0) {
		p_navigation_mesh->clear();
		return;
	}

	ClipType clipper_cliptype = ClipType::Union;

	List<TPPLPoly> tppl_in_polygon, tppl_out_polygon;

	PolyTreeD polytree;
	ClipperD clipper_D;

	clipper_D.AddSubject(path_solution);
	clipper_D.Execute(clipper_cliptype, FillRule::NonZero, polytree);

	for (size_t i = 0; i < polytree.Count(); i++) {
		const PolyPathD* polypath_item = polytree[i];
		generator_recursive_process_polytree_items(tppl_in_polygon, polypath_item);
	}

	TPPLPartition tpart;

	NavigationPolygon::SamplePartitionType sample_partition_type =
		p_navigation_mesh->get_sample_partition_type();

	switch (sample_partition_type) {
	case NavigationPolygon::SamplePartitionType::SAMPLE_PARTITION_CONVEX_PARTITION:
		if (tpart.ConvexPartition_HM(&tppl_in_polygon, &tppl_out_polygon) == 0) {
			ERR_PRINT("NavigationPolygon polygon convex partition failed. Unable to create a valid "
					  "navigation mesh polygon layout from provided source geometry.");
			p_navigation_mesh->set_vertices(Vector<Vector2>());
			p_navigation_mesh->clear_polygons();
			return;
		}
		break;
	case NavigationPolygon::SamplePartitionType::SAMPLE_PARTITION_TRIANGULATE:
		if (tpart.Triangulate_EC(&tppl_in_polygon, &tppl_out_polygon) == 0) {
			ERR_PRINT("NavigationPolygon polygon triangulation failed. Unable to create a valid "
					  "navigation mesh polygon layout from provided source geometry.");
			p_navigation_mesh->set_vertices(Vector<Vector2>());
			p_navigation_mesh->clear_polygons();
			return;
		}
		break;
	default: {
		ERR_PRINT("NavigationPolygon polygon partitioning failed. Unrecognized partition type.");
		p_navigation_mesh->set_vertices(Vector<Vector2>());
		p_navigation_mesh->clear_polygons();
		return;
	}
	}

	Vector<Vector2> new_vertices;
	Vector<Vector<int>> new_polygons;

	HashMap<Vector2, int> points;
	for (const TPPLPoly& tp : tppl_out_polygon) {
		Vector<int> new_polygon;

		for (int64_t i = 0; i < tp.GetNumPoints(); i++) {
			HashMap<Vector2, int>::Iterator E = points.find(tp[i]);
			if (!E) {
				E = points.insert(tp[i], new_vertices.size());
				new_vertices.push_back(tp[i]);
			}
			new_polygon.push_back(E->value);
		}

		new_polygons.push_back(new_polygon);
	}

	p_navigation_mesh->set_data(new_vertices, new_polygons);
}

void NavMeshGenerator2D::sync() {}

void NavMeshGenerator2D::cleanup() {}

#endif // CLIPPER2_ENABLED

#ifdef CLIPPER2_ENABLED
#endif

void initialize_navigation_2d_module(ModuleInitializationLevel p_level)
{
#ifdef CLIPPER2_ENABLED
	if (p_level == MODULE_INITIALIZATION_LEVEL_SERVERS) {
		NavMeshGenerator2D::initialize();
	}
#endif
}

void uninitialize_navigation_2d_module(ModuleInitializationLevel p_level)
{
	if (p_level != MODULE_INITIALIZATION_LEVEL_SERVERS) {
		return;
	}

#ifdef CLIPPER2_ENABLED
	NavMeshGenerator2D::finalize();
#endif
}
#endif // NAVIGATION_2D_DISABLED

// ---------------------------------------------------------------------------
// 3D Scene Modules (GLTF, FBX, CSG, GridMap, MeshOptimizer)
// ---------------------------------------------------------------------------

#ifndef _3D_DISABLED
#include "core/version_generated.gen.h"

#if defined(MODULE_GLTF_ENABLED)
void uninitialize_gltf_module(ModuleInitializationLevel p_level) {}
void initialize_gltf_module(ModuleInitializationLevel p_level) {}
#endif // defined(MODULE_GLTF_ENABLED)

#if defined(MODULE_FBX_ENABLED)
void uninitialize_fbx_module(ModuleInitializationLevel p_level) {}

void initialize_fbx_module(ModuleInitializationLevel p_level)
{
#ifdef TOOLS_ENABLED
	if (p_level == MODULE_INITIALIZATION_LEVEL_EDITOR) {
		Ref<EditorSceneFormatImporter> import_fbx;
		import_fbx.instantiate(true);
		ResourceImporterScene::add_scene_importer(import_fbx);
	}
#endif // TOOLS_ENABLED
}
#endif // defined(MODULE_FBX_ENABLED)

#include "core/version_generated.gen.h"

#if defined(MODULE_CSG_ENABLED)
#include "servers/display/display_server.hh"
#include "servers/display/display_server.hh"

#ifndef PHYSICS_3D_DISABLED
#include "servers/display/display_server.hh" // Only used for debug collision shapes.
#endif											// PHYSICS_3D_DISABLED

#ifdef DEV_ENABLED
#endif // DEV_ENABLED

#ifndef NAVIGATION_3D_DISABLED
#include "servers/display/display_server.hh"
#endif // NAVIGATION_3D_DISABLED

#include <cfloat> // FLT_EPSILON
#include <manifold/manifold.h>

#ifndef NAVIGATION_3D_DISABLED
RID CSGShape3D::_navmesh_source_geometry_parser;

#endif // NAVIGATION_3D_DISABLED

#ifndef PHYSICS_3D_DISABLED

bool CSGShape3D::is_using_collision() const { return use_collision; }

void CSGShape3D::set_collision_layer(uint32_t p_layer)
{
	collision_layer = p_layer;
	if (root_collision_body.is_valid()) {
		PhysicsServer3D::body_set_collision_layer(root_collision_body, p_layer);
	}
}

uint32_t CSGShape3D::get_collision_layer() const { return collision_layer; }

void CSGShape3D::set_collision_mask(uint32_t p_mask)
{
	collision_mask = p_mask;
	if (root_collision_body.is_valid()) {
		PhysicsServer3D::body_set_collision_mask(root_collision_body, p_mask);
	}
}

uint32_t CSGShape3D::get_collision_mask() const { return collision_mask; }

void CSGShape3D::set_collision_layer_value(int p_layer_number, bool p_value)
{
	ERR_FAIL_COND_MSG(
		p_layer_number < 1, "Collision layer number must be between 1 and 32 inclusive.");
	ERR_FAIL_COND_MSG(
		p_layer_number > 32, "Collision layer number must be between 1 and 32 inclusive.");
	uint32_t layer = get_collision_layer();
	if (p_value) {
		layer |= 1 << (p_layer_number - 1);
	}
	else {
		layer &= ~(1 << (p_layer_number - 1));
	}
	set_collision_layer(layer);
}

bool CSGShape3D::get_collision_layer_value(int p_layer_number) const
{
	ERR_FAIL_COND_V_MSG(
		p_layer_number < 1, false, "Collision layer number must be between 1 and 32 inclusive.");
	ERR_FAIL_COND_V_MSG(
		p_layer_number > 32, false, "Collision layer number must be between 1 and 32 inclusive.");
	return get_collision_layer() & (1 << (p_layer_number - 1));
}

void CSGShape3D::set_collision_mask_value(int p_layer_number, bool p_value)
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

bool CSGShape3D::get_collision_mask_value(int p_layer_number) const
{
	ERR_FAIL_COND_V_MSG(
		p_layer_number < 1, false, "Collision layer number must be between 1 and 32 inclusive.");
	ERR_FAIL_COND_V_MSG(
		p_layer_number > 32, false, "Collision layer number must be between 1 and 32 inclusive.");
	return get_collision_mask() & (1 << (p_layer_number - 1));
}

RID CSGShape3D::_get_root_collision_instance() const
{
	if (root_collision_body.is_valid()) {
		return root_collision_body;
	}
	else if (parent_shape) {
		return parent_shape->_get_root_collision_instance();
	}

	return RID();
}

void CSGShape3D::set_collision_priority(real_t p_priority)
{
	collision_priority = p_priority;
	if (root_collision_body.is_valid()) {
		PhysicsServer3D::body_set_collision_priority(
			root_collision_body, p_priority);
	}
}

real_t CSGShape3D::get_collision_priority() const { return collision_priority; }
#endif // PHYSICS_3D_DISABLED

bool CSGShape3D::is_autosmooth() const { return autosmooth; }

void CSGShape3D::set_smoothing_angle(const float p_angle)
{
	smoothing_angle = p_angle;
	_make_dirty();
}

float CSGShape3D::get_smoothing_angle() const { return smoothing_angle; }

bool CSGShape3D::is_root_shape() const { return !parent_shape; }

#ifndef DISABLE_DEPRECATED
void CSGShape3D::set_snap(float p_snap)
{
	if (snap == p_snap) {
		return;
	}

	snap = p_snap;
	_make_dirty();
}

float CSGShape3D::get_snap() const { return snap; }
#endif // DISABLE_DEPRECATED

enum ManifoldProperty
{
	MANIFOLD_PROPERTY_POSITION_X = 0,
	MANIFOLD_PROPERTY_POSITION_Y,
	MANIFOLD_PROPERTY_POSITION_Z,
	MANIFOLD_PROPERTY_INVERT,
	MANIFOLD_PROPERTY_SMOOTH_GROUP,
	MANIFOLD_PROPERTY_UV_X_0,
	MANIFOLD_PROPERTY_UV_Y_0,
	MANIFOLD_PROPERTY_MAX
};

static void _unpack_manifold(const manifold::Manifold& p_manifold,
	const HashMap<int32_t, Ref<Material>>& p_mesh_materials, CSGBrush* r_mesh_merge)
{
	manifold::MeshGL64 mesh = p_manifold.GetMeshGL64();

	constexpr int32_t order[3] = {0, 2, 1};

	for (size_t run_i = 0; run_i < mesh.runIndex.size() - 1; run_i++) {
		uint32_t original_id = -1;
		if (run_i < mesh.runOriginalID.size()) {
			original_id = mesh.runOriginalID[run_i];
		}

		Ref<Material> material;
		if (p_mesh_materials.has(original_id)) {
			material = p_mesh_materials[original_id];
		}
		// Find or reserve a material ID in the brush.
		int32_t material_id = r_mesh_merge->second.find(material);
		if (material_id == -1) {
			material_id = r_mesh_merge->second.size();
			r_mesh_merge->second.push_back(material);
		}

		size_t begin = mesh.runIndex[run_i];
		size_t end = mesh.runIndex[run_i + 1];
		for (size_t vert_i = begin; vert_i < end; vert_i += 3) {
			CSGBrushFace face;
			tuple_get<5>(face) = material_id;
			int32_t first_property_index = mesh.triVerts[vert_i + order[0]];
			tuple_get<3>(face) = mesh.vertProperties[first_property_index * mesh.numProp +
											  MANIFOLD_PROPERTY_SMOOTH_GROUP] > 0.5f;
			tuple_get<4>(face) = mesh.vertProperties[first_property_index * mesh.numProp +
											  MANIFOLD_PROPERTY_INVERT] > 0.5f;

			for (int32_t tri_order_i = 0; tri_order_i < 3; tri_order_i++) {
				int32_t property_i = mesh.triVerts[vert_i + order[tri_order_i]];
				ERR_FAIL_COND_MSG(property_i * mesh.numProp >= mesh.vertProperties.size(),
					"Invalid index into vertex properties");
				tuple_get<0>(face)[tri_order_i] = Vector3(
					mesh.vertProperties[property_i * mesh.numProp + MANIFOLD_PROPERTY_POSITION_X],
					mesh.vertProperties[property_i * mesh.numProp + MANIFOLD_PROPERTY_POSITION_Y],
					mesh.vertProperties[property_i * mesh.numProp + MANIFOLD_PROPERTY_POSITION_Z]);
				tuple_get<1>(face)[tri_order_i] = Vector2(
					mesh.vertProperties[property_i * mesh.numProp + MANIFOLD_PROPERTY_UV_X_0],
					mesh.vertProperties[property_i * mesh.numProp + MANIFOLD_PROPERTY_UV_Y_0]);
			}
			r_mesh_merge->first.push_back(face);
		}
	}

	csg_brush_regen_face_aabbs(*r_mesh_merge);
}

#ifdef DEV_ENABLED
static String _export_meshgl_as_json(const manifold::MeshGL64& p_mesh)
{
	Dictionary mesh_dict;
	mesh_dict["numProp"] = p_mesh.numProp;

	Array vert_properties;
	for (const double& val : p_mesh.vertProperties) {
		vert_properties.append(val);
	}
	mesh_dict["vertProperties"] = vert_properties;

	Array tri_verts;
	for (const uint64_t& val : p_mesh.triVerts) {
		tri_verts.append(val);
	}
	mesh_dict["triVerts"] = tri_verts;

	Array merge_from_vert;
	for (const uint64_t& val : p_mesh.mergeFromVert) {
		merge_from_vert.append(val);
	}
	mesh_dict["mergeFromVert"] = merge_from_vert;

	Array merge_to_vert;
	for (const uint64_t& val : p_mesh.mergeToVert) {
		merge_to_vert.append(val);
	}
	mesh_dict["mergeToVert"] = merge_to_vert;

	Array run_index;
	for (const uint64_t& val : p_mesh.runIndex) {
		run_index.append(val);
	}
	mesh_dict["runIndex"] = run_index;

	Array run_original_id;
	for (const uint32_t& val : p_mesh.runOriginalID) {
		run_original_id.append(val);
	}
	mesh_dict["runOriginalID"] = run_original_id;

	Array run_transform;
	for (const double& val : p_mesh.runTransform) {
		run_transform.append(val);
	}
	mesh_dict["runTransform"] = run_transform;

	Array face_id;
	for (const uint64_t& val : p_mesh.faceID) {
		face_id.append(val);
	}
	mesh_dict["faceID"] = face_id;

	Array halfedge_tangent;
	for (const double& val : p_mesh.halfedgeTangent) {
		halfedge_tangent.append(val);
	}
	mesh_dict["halfedgeTangent"] = halfedge_tangent;

	mesh_dict["tolerance"] = p_mesh.tolerance;

	String json_string = JSON::stringify(mesh_dict);
	return json_string;
}
#endif // DEV_ENABLED

static void _pack_manifold(const CSGBrush* const p_mesh_merge, manifold::Manifold& r_manifold,
	HashMap<int32_t, Ref<Material>>& p_mesh_materials, CSGShape3D* p_csg_shape)
{
	ERR_FAIL_NULL_MSG(p_mesh_merge, "p_mesh_merge is null");
	ERR_FAIL_NULL_MSG(p_csg_shape, "p_shape is null");
	HashMap<uint32_t, Vector<CSGBrushFace>> faces_by_material;
	for (int face_i = 0; face_i < p_mesh_merge->first.size(); face_i++) {
		const CSGBrushFace& face = p_mesh_merge->first[face_i];
		faces_by_material[tuple_get<5>(face)].push_back(face);
	}

	manifold::MeshGL64 mesh;
	mesh.numProp = MANIFOLD_PROPERTY_MAX;
	mesh.runOriginalID.reserve(faces_by_material.size());
	mesh.runIndex.reserve(faces_by_material.size() + 1);
	mesh.vertProperties.reserve(p_mesh_merge->first.size() * 3 * MANIFOLD_PROPERTY_MAX);

	// Make a run of triangles for each material.
	for (const KeyValue<uint32_t, Vector<CSGBrushFace>>& E : faces_by_material) {
		const uint32_t material_id = E.key;
		const Vector<CSGBrushFace>& faces = E.value;
		mesh.runIndex.push_back(mesh.triVerts.size());

		// Associate the material with an ID.
		uint32_t reserved_id = r_manifold.ReserveIDs(1);
		mesh.runOriginalID.push_back(reserved_id);
		Ref<Material> material;
		if (material_id < p_mesh_merge->second.size()) {
			material = p_mesh_merge->second[material_id];
		}

		p_mesh_materials.insert(reserved_id, material);
		for (const CSGBrushFace& face : faces) {
			for (int32_t tri_order_i = 0; tri_order_i < 3; tri_order_i++) {
				constexpr int32_t order[3] = {0, 2, 1};
				int i = order[tri_order_i];

				mesh.triVerts.push_back(mesh.vertProperties.size() / MANIFOLD_PROPERTY_MAX);

				size_t begin = mesh.vertProperties.size();
				mesh.vertProperties.resize(mesh.vertProperties.size() + MANIFOLD_PROPERTY_MAX);
				// Add the vertex properties.
				// Use CSGBrush constants rather than push_back for clarity.
				double* vert = &mesh.vertProperties[begin];
				vert[MANIFOLD_PROPERTY_POSITION_X] = tuple_get<0>(face)[i].x;
				vert[MANIFOLD_PROPERTY_POSITION_Y] = tuple_get<0>(face)[i].y;
				vert[MANIFOLD_PROPERTY_POSITION_Z] = tuple_get<0>(face)[i].z;
				vert[MANIFOLD_PROPERTY_UV_X_0] = tuple_get<1>(face)[i].x;
				vert[MANIFOLD_PROPERTY_UV_Y_0] = tuple_get<1>(face)[i].y;
				vert[MANIFOLD_PROPERTY_SMOOTH_GROUP] = tuple_get<3>(face) ? 1.0f : 0.0f;
				vert[MANIFOLD_PROPERTY_INVERT] = tuple_get<4>(face) ? 1.0f : 0.0f;
			}
		}
	}
	// runIndex needs an explicit end value.
	mesh.runIndex.push_back(mesh.triVerts.size());
	mesh.tolerance = 2 * FLT_EPSILON;
	ERR_FAIL_COND_MSG(
		mesh.vertProperties.size() % mesh.numProp != 0, "Invalid vertex properties size.");
	mesh.Merge();
#ifdef DEV_ENABLED
	print_verbose(_export_meshgl_as_json(mesh));
#endif // DEV_ENABLED
	r_manifold = manifold::Manifold(mesh);
}


static void _generate_tangents_unindexed(float* p_tangents, size_t p_count,
	const Vector3* p_positions, const Vector3* p_normals, const Vector2* p_uvs)
{
	ERR_FAIL_COND_MSG(
		!SurfaceTool::generate_tangents_func, "Meshoptimizer library is not initialized.");
	ERR_FAIL_COND(p_count % 3 != 0);

	if (p_count == 0) {
		return;
	}


	// We can't operate on input arrays directly because in double-precision builds, vectors use
	// double components So we convert the inputs to single precision floats before generating
	// tangents.
	using TangentVertex = SurfaceTool::TangentVertex;
	LocalVector<TangentVertex> tangent_vertices;
	tangent_vertices.resize(p_count);

	for (size_t i = 0; i < p_count; i++) {
		TangentVertex& tangent_vertex = tangent_vertices[i];

		tangent_vertex.position[0] = p_positions[i].x;
		tangent_vertex.position[1] = p_positions[i].y;
		tangent_vertex.position[2] = p_positions[i].z;
		tangent_vertex.normal[0] = p_normals[i].x;
		tangent_vertex.normal[1] = p_normals[i].y;
		tangent_vertex.normal[2] = p_normals[i].z;
		tangent_vertex.uv[0] = p_uvs[i].x;
		tangent_vertex.uv[1] = p_uvs[i].y;
	}

	SurfaceTool::generate_tangents_func(p_tangents, nullptr, p_count,
		tangent_vertices.ptr()->position, p_count, sizeof(TangentVertex),
		tangent_vertices.ptr()->normal, sizeof(TangentVertex), tangent_vertices.ptr()->uv,
		sizeof(TangentVertex), 0);
}

Ref<ArrayMesh> CSGShape3D::bake_static_mesh()
{
	Ref<ArrayMesh> baked_mesh;
	if (is_root_shape() && root_mesh.is_valid()) {
		baked_mesh = root_mesh;
	}
	return baked_mesh;
}

#ifndef PHYSICS_3D_DISABLED
Vector<Vector3> CSGShape3D::_get_brush_collision_faces()
{
	Vector<Vector3> collision_faces;
	CSGBrush* n = _get_brush();
	ERR_FAIL_NULL_V_MSG(n, collision_faces, "Cannot get CSGBrush.");
	collision_faces.resize(n->first.size() * 3);
	Vector3* collision_faces_ptrw = collision_faces.ptrw();

	for (int i = 0; i < n->first.size(); i++) {
		int order[3] = {0, 1, 2};

		if (tuple_get<4>(n->first[i])) {
			SWAP(order[1], order[2]);
		}

		collision_faces_ptrw[i * 3 + 0] = tuple_get<0>(n->first[i])[order[0]];
		collision_faces_ptrw[i * 3 + 1] = tuple_get<0>(n->first[i])[order[1]];
		collision_faces_ptrw[i * 3 + 2] = tuple_get<0>(n->first[i])[order[2]];
	}

	return collision_faces;
}

void CSGShape3D::_update_collision_faces()
{
	if (use_collision && is_root_shape() && root_collision_shape.is_valid()) {
		root_collision_shape->set_faces(_get_brush_collision_faces());

		if (_is_debug_collision_shape_visible()) {
			_update_debug_collision_shape();
		}
	}
}

Ref<Shape3D> CSGShape3D::bake_collision_shape()
{
	Ref<Shape3D> baked_collision_shape;
	if (is_root_shape() && root_collision_shape.is_valid()) {
		baked_collision_shape = memnew(Shape3D(Shape3D::SHAPE_CONCAVE_POLYGON));
		baked_collision_shape->set_faces(root_collision_shape->get_faces());
	}
	else if (is_root_shape()) {
		baked_collision_shape = memnew(Shape3D(Shape3D::SHAPE_CONCAVE_POLYGON));
		baked_collision_shape->set_faces(_get_brush_collision_faces());
	}
	return baked_collision_shape;
}

bool CSGShape3D::_is_debug_collision_shape_visible()
{
	return !Engine::is_editor_hint() && is_inside_tree() &&
		   SceneTree::is_debugging_collisions_hint();
}

void CSGShape3D::_update_debug_collision_shape()
{
	if (!use_collision || !is_root_shape() || root_collision_shape.is_null() ||
		!_is_debug_collision_shape_visible()) {
		return;
	}

	ERR_FAIL_NULL(Renderer::data);

	if (root_collision_debug_instance.is_null()) {
		root_collision_debug_instance = Renderer::instance_create();
	}

	Ref<Mesh> debug_mesh = root_collision_shape->get_debug_mesh();
	Renderer::instance_set_scenario(
		root_collision_debug_instance, get_world_3d()->get_scenario());
	Renderer::instance_set_base(root_collision_debug_instance, debug_mesh->get_rid());
	Renderer::instance_set_transform(
		root_collision_debug_instance, get_global_transform());
}

void CSGShape3D::_clear_debug_collision_shape()
{
	if (root_collision_debug_instance.is_valid()) {
		Renderer::free_rid(root_collision_debug_instance);
		root_collision_debug_instance = RID();
	}
}

void CSGShape3D::_on_transform_changed()
{
	if (root_collision_debug_instance.is_valid() &&
		!debug_shape_old_transform.is_equal_approx(get_global_transform())) {
		debug_shape_old_transform = get_global_transform();
		Renderer::instance_set_transform(
			root_collision_debug_instance, debug_shape_old_transform);
	}
}
#endif // PHYSICS_3D_DISABLED

AABB CSGShape3D::get_aabb() const { return node_aabb; }

Vector<Vector3> CSGShape3D::get_brush_faces()
{
	ERR_FAIL_COND_V(!is_inside_tree(), Vector<Vector3>());
	CSGBrush* b = _get_brush();
	if (!b) {
		return Vector<Vector3>();
	}

	Vector<Vector3> faces;
	int fc = b->first.size();
	faces.resize(fc * 3);
	{
		Vector3* w = faces.ptrw();
		for (int i = 0; i < fc; i++) {
			w[i * 3 + 0] = tuple_get<0>(b->first[i])[0];
			w[i * 3 + 1] = tuple_get<0>(b->first[i])[1];
			w[i * 3 + 2] = tuple_get<0>(b->first[i])[2];
		}
	}

	return faces;
}

void CSGShape3D::set_shape_type(ShapeType p_type)
{
	if (shape_type == p_type) {
		return;
	}
	shape_type = p_type;
	_make_dirty();
}

void CSGShape3D::set_operation(Operation p_operation)
{
	if (operation == p_operation) {
		return;
	}
	operation = p_operation;
	_make_dirty();
}

CSGShape3D::Operation CSGShape3D::get_operation() const { return operation; }

void CSGShape3D::set_calculate_tangents(bool p_calculate_tangents)
{
	calculate_tangents = p_calculate_tangents;
	_make_dirty();
}

bool CSGShape3D::is_calculating_tangents() const { return calculate_tangents; }

PackedStringArray CSGShape3D::get_configuration_warnings() const
{
	PackedStringArray warnings = Node::get_configuration_warnings();
	const CSGShape3D* current_shape = this;
	while (current_shape) {
		if (!current_shape->brush || current_shape->brush->first.is_empty()) {
			warnings.push_back(RTR(
				"The CSGShape3D has an empty shape.\nCSGShape3D empty shapes typically occur "
				"because the mesh is not manifold.\nA manifold mesh forms a solid object without "
				"gaps, holes, or loose edges.\nEach edge must be a member of exactly two faces."));
			break;
		}
		current_shape = current_shape->parent_shape;
	}
	return warnings;
}

Ref<TriangleMesh> CSGShape3D::generate_triangle_mesh() const
{
	if (root_mesh.is_valid()) {
		return root_mesh->generate_triangle_mesh();
	}
	return Ref<TriangleMesh>();
}

void CSGShape3D::_notification(int p_what)
{
	render_instance.notification(this, p_what);
}

void CSGShape3D::fti_update_servers_xform()
{
	render_instance.fti_update_servers_xform(this);
}

CSGShape3D::CSGShape3D(ShapeType p_type) : shape_type(p_type)
{
	set_notify_local_transform(true);
	if (shape_type == SHAPE_POLYGON) {
		smooth_faces = false;
	}
	polygon.push_back(Vector2(0, 0));
	polygon.push_back(Vector2(0, 1));
	polygon.push_back(Vector2(1, 1));
	polygon.push_back(Vector2(1, 0));
}

CSGShape3D::~CSGShape3D()
{
	if (brush) {
		memdelete(brush);
		brush = nullptr;
	}
}

CSGBrush* CSGShape3D::_build_brush()
{
	switch (shape_type) {
	case SHAPE_COMBINER:
		return memnew(CSGBrush);
	case SHAPE_BOX:
		return _build_box_brush();
	case SHAPE_SPHERE:
		return _build_sphere_brush();
	case SHAPE_CYLINDER:
		return _build_cylinder_brush();
	case SHAPE_TORUS:
		return _build_torus_brush();
	case SHAPE_MESH:
		return _build_mesh_brush();
	case SHAPE_POLYGON:
		return _build_polygon_brush();
	}
	return memnew(CSGBrush);
}

CSGBrush* CSGShape3D::_create_brush_from_arrays(const Vector<Vector3>& p_vertices,
	const Vector<Vector2>& p_uv, const Vector<bool>& p_smooth,
	const Vector<Ref<Material>>& p_materials)
{
	CSGBrush* new_brush = memnew(CSGBrush);

	Vector<bool> invert;
	invert.resize(p_vertices.size() / 3);
	{
		int ic = invert.size();
		bool* w = invert.ptrw();
		for (int i = 0; i < ic; i++) {
			w[i] = flip_faces;
		}
	}
	csg_brush_build_from_faces(*new_brush, p_vertices, p_uv, p_smooth, p_materials, invert);

	return new_brush;
}

void CSGShape3D::set_flip_faces(bool p_invert)
{
	if (flip_faces == p_invert) {
		return;
	}
	flip_faces = p_invert;
	_make_dirty();
}

bool CSGShape3D::get_flip_faces() const { return flip_faces; }

void CSGShape3D::set_smooth_faces(bool p_smooth_faces)
{
	if (smooth_faces == p_smooth_faces) {
		return;
	}
	smooth_faces = p_smooth_faces;
	_make_dirty();
}

bool CSGShape3D::get_smooth_faces() const { return smooth_faces; }

void CSGShape3D::set_material(const Ref<Material>& p_material)
{
	if (material == p_material) {
		return;
	}
	material = p_material;
	_make_dirty();
}

Ref<Material> CSGShape3D::get_material() const { return material; }

void CSGShape3D::set_mesh(const Ref<Mesh>& p_mesh)
{
	if (mesh == p_mesh) {
		return;
	}
	mesh = p_mesh;
	_make_dirty();
}

CSGBrush* CSGShape3D::_build_mesh_brush()
{
	if (mesh.is_null()) {
		return memnew(CSGBrush);
	}
	Vector<Face3> faces = mesh->get_faces();
	int face_count = faces.size();
	if (face_count == 0) {
		return memnew(CSGBrush);
	}
	Vector<Vector3> vertices;
	vertices.resize(face_count * 3);
	for (int i = 0; i < face_count; i++) {
		vertices.write[i * 3 + 0] = faces[i].vertex[0];
		vertices.write[i * 3 + 1] = faces[i].vertex[1];
		vertices.write[i * 3 + 2] = faces[i].vertex[2];
	}
	Vector<Vector2> uvs;
	uvs.resize(vertices.size());
	Vector<bool> smooth;
	smooth.resize(face_count);
	Vector<Ref<Material>> materials;
	materials.resize(face_count);
	for (int i = 0; i < face_count; i++) {
		smooth.write[i] = false;
		materials.write[i] = material;
	}
	return _create_brush_from_arrays(vertices, uvs, smooth, materials);
}

CSGBrush* CSGShape3D::_build_sphere_brush()
{
	// set our bounding box

	CSGBrush* new_brush = memnew(CSGBrush);

	int face_count = rings * radial_segments * 2 - radial_segments * 2;

	bool invert_val = get_flip_faces();
	Ref<Material> base_material = get_material();

	Vector<Vector3> faces;
	Vector<Vector2> uvs;
	Vector<bool> smooth;
	Vector<Ref<Material>> materials;
	Vector<bool> invert;

	faces.resize(face_count * 3);
	uvs.resize(face_count * 3);

	smooth.resize(face_count);
	materials.resize(face_count);
	invert.resize(face_count);

	{
		Vector3* facesw = faces.ptrw();
		Vector2* uvsw = uvs.ptrw();
		bool* smoothw = smooth.ptrw();
		Ref<Material>* materialsw = materials.ptrw();
		bool* invertw = invert.ptrw();

		// We want to follow an order that's convenient for UVs.
		// For latitude step we start at the top and move down like in an image.
		const double latitude_step = -Math::PI / rings;
		const double longitude_step = Math::TAU / radial_segments;
		int face = 0;
		for (int i = 0; i < rings; i++) {
			double cos0 = 0;
			double sin0 = 1;
			if (i > 0) {
				double latitude0 = latitude_step * i + Math::TAU / 4;
				cos0 = Math::cos(latitude0);
				sin0 = Math::sin(latitude0);
			}
			double v0 = double(i) / rings;

			double cos1 = 0;
			double sin1 = -1;
			if (i < rings - 1) {
				double latitude1 = latitude_step * (i + 1) + Math::TAU / 4;
				cos1 = Math::cos(latitude1);
				sin1 = Math::sin(latitude1);
			}
			double v1 = double(i + 1) / rings;

			for (int j = 0; j < radial_segments; j++) {
				double longitude0 = longitude_step * j;
				// We give sin to X and cos to Z on purpose.
				// This allows UVs to be CCW on +X so it maps to images well.
				double x0 = Math::sin(longitude0);
				double z0 = Math::cos(longitude0);
				double u0 = double(j) / radial_segments;

				double longitude1 = longitude_step * (j + 1);
				if (j == radial_segments - 1) {
					longitude1 = 0;
				}

				double x1 = Math::sin(longitude1);
				double z1 = Math::cos(longitude1);
				double u1 = double(j + 1) / radial_segments;

				Vector3 v[4] = {
					Vector3(x0 * cos0, sin0, z0 * cos0) * radius,
					Vector3(x1 * cos0, sin0, z1 * cos0) * radius,
					Vector3(x1 * cos1, sin1, z1 * cos1) * radius,
					Vector3(x0 * cos1, sin1, z0 * cos1) * radius,
				};

				Vector2 u[4] = {
					Vector2(u0, v0),
					Vector2(u1, v0),
					Vector2(u1, v1),
					Vector2(u0, v1),
				};

				// Draw the first face, but skip this at the north pole (i == 0).
				if (i > 0) {
					facesw[face * 3 + 0] = v[0];
					facesw[face * 3 + 1] = v[1];
					facesw[face * 3 + 2] = v[2];

					uvsw[face * 3 + 0] = u[0];
					uvsw[face * 3 + 1] = u[1];
					uvsw[face * 3 + 2] = u[2];

					smoothw[face] = smooth_faces;
					invertw[face] = invert_val;
					materialsw[face] = base_material;

					face++;
				}

				// Draw the second face, but skip this at the south pole (i == rings - 1).
				if (i < rings - 1) {
					facesw[face * 3 + 0] = v[2];
					facesw[face * 3 + 1] = v[3];
					facesw[face * 3 + 2] = v[0];

					uvsw[face * 3 + 0] = u[2];
					uvsw[face * 3 + 1] = u[3];
					uvsw[face * 3 + 2] = u[0];

					smoothw[face] = smooth_faces;
					invertw[face] = invert_val;
					materialsw[face] = base_material;

					face++;
				}
			}
		}

		if (face != face_count) {
			ERR_PRINT("Face mismatch bug! fix code");
		}
	}

	csg_brush_build_from_faces(*new_brush, faces, uvs, smooth, materials, invert);

	return new_brush;
}

CSGBrush* CSGShape3D::_build_box_brush()
{
	// set our bounding box

	CSGBrush* new_brush = memnew(CSGBrush);

	int face_count = 12; // it's a cube..

	bool invert_val = get_flip_faces();
	Ref<Material> base_material = get_material();

	Vector<Vector3> faces;
	Vector<Vector2> uvs;
	Vector<bool> smooth;
	Vector<Ref<Material>> materials;
	Vector<bool> invert;

	faces.resize(face_count * 3);
	uvs.resize(face_count * 3);

	smooth.resize(face_count);
	materials.resize(face_count);
	invert.resize(face_count);

	{
		Vector3* facesw = faces.ptrw();
		Vector2* uvsw = uvs.ptrw();
		bool* smoothw = smooth.ptrw();
		Ref<Material>* materialsw = materials.ptrw();
		bool* invertw = invert.ptrw();

		int face = 0;

		Vector3 vertex_mul = size / 2;

		{
			for (int i = 0; i < 6; i++) {
				Vector3 face_points[4];
				float uv_points[8] = {0, 0, 0, 1, 1, 1, 1, 0};

				for (int j = 0; j < 4; j++) {
					float v[3];
					v[0] = 1.0;
					v[1] = 1 - 2 * ((j >> 1) & 1);
					v[2] = v[1] * (1 - 2 * (j & 1));

					for (int k = 0; k < 3; k++) {
						if (i < 3) {
							face_points[j][(i + k) % 3] = v[k];
						}
						else {
							face_points[3 - j][(i + k) % 3] = -v[k];
						}
					}
				}

				Vector2 u[4];
				for (int j = 0; j < 4; j++) {
					u[j] = Vector2(uv_points[j * 2 + 0], uv_points[j * 2 + 1]);
				}

				// face 1
				facesw[face * 3 + 0] = face_points[0] * vertex_mul;
				facesw[face * 3 + 1] = face_points[1] * vertex_mul;
				facesw[face * 3 + 2] = face_points[2] * vertex_mul;

				uvsw[face * 3 + 0] = u[0];
				uvsw[face * 3 + 1] = u[1];
				uvsw[face * 3 + 2] = u[2];

				smoothw[face] = false;
				invertw[face] = invert_val;
				materialsw[face] = base_material;

				face++;
				// face 2
				facesw[face * 3 + 0] = face_points[2] * vertex_mul;
				facesw[face * 3 + 1] = face_points[3] * vertex_mul;
				facesw[face * 3 + 2] = face_points[0] * vertex_mul;

				uvsw[face * 3 + 0] = u[2];
				uvsw[face * 3 + 1] = u[3];
				uvsw[face * 3 + 2] = u[0];

				smoothw[face] = false;
				invertw[face] = invert_val;
				materialsw[face] = base_material;

				face++;
			}
		}

		if (face != face_count) {
			ERR_PRINT("Face mismatch bug! fix code");
		}
	}

	csg_brush_build_from_faces(*new_brush, faces, uvs, smooth, materials, invert);

	return new_brush;
}

CSGBrush* CSGShape3D::_build_cylinder_brush()
{
	// set our bounding box

	CSGBrush* new_brush = memnew(CSGBrush);

	int face_count = sides * (cone ? 1 : 2) + sides + (cone ? 0 : sides);

	bool invert_val = get_flip_faces();
	Ref<Material> base_material = get_material();

	Vector<Vector3> faces;
	Vector<Vector2> uvs;
	Vector<bool> smooth;
	Vector<Ref<Material>> materials;
	Vector<bool> invert;

	faces.resize(face_count * 3);
	uvs.resize(face_count * 3);

	smooth.resize(face_count);
	materials.resize(face_count);
	invert.resize(face_count);

	{
		Vector3* facesw = faces.ptrw();
		Vector2* uvsw = uvs.ptrw();
		bool* smoothw = smooth.ptrw();
		Ref<Material>* materialsw = materials.ptrw();
		bool* invertw = invert.ptrw();

		int face = 0;

		Vector3 vertex_mul(radius, height * 0.5, radius);

		{
			for (int i = 0; i < sides; i++) {
				float inc = float(i) / sides;
				float inc_n = float((i + 1)) / sides;
				if (i == sides - 1) {
					inc_n = 0;
				}

				float ang = inc * Math::TAU;
				float ang_n = inc_n * Math::TAU;

				Vector3 face_base(Math::cos(ang), 0, Math::sin(ang));
				Vector3 face_base_n(Math::cos(ang_n), 0, Math::sin(ang_n));

				Vector3 face_points[4] = {
					face_base + Vector3(0, -1, 0),
					face_base_n + Vector3(0, -1, 0),
					face_base_n * (cone ? 0.0 : 1.0) + Vector3(0, 1, 0),
					face_base * (cone ? 0.0 : 1.0) + Vector3(0, 1, 0),
				};

				Vector2 u[4] = {
					Vector2(inc, 0),
					Vector2(inc_n, 0),
					Vector2(inc_n, 1),
					Vector2(inc, 1),
				};

				// side face 1
				facesw[face * 3 + 0] = face_points[0] * vertex_mul;
				facesw[face * 3 + 1] = face_points[1] * vertex_mul;
				facesw[face * 3 + 2] = face_points[2] * vertex_mul;

				uvsw[face * 3 + 0] = u[0];
				uvsw[face * 3 + 1] = u[1];
				uvsw[face * 3 + 2] = u[2];

				smoothw[face] = smooth_faces;
				invertw[face] = invert_val;
				materialsw[face] = base_material;

				face++;

				if (!cone) {
					// side face 2
					facesw[face * 3 + 0] = face_points[2] * vertex_mul;
					facesw[face * 3 + 1] = face_points[3] * vertex_mul;
					facesw[face * 3 + 2] = face_points[0] * vertex_mul;

					uvsw[face * 3 + 0] = u[2];
					uvsw[face * 3 + 1] = u[3];
					uvsw[face * 3 + 2] = u[0];

					smoothw[face] = smooth_faces;
					invertw[face] = invert_val;
					materialsw[face] = base_material;
					face++;
				}

				// bottom face 1
				facesw[face * 3 + 0] = face_points[1] * vertex_mul;
				facesw[face * 3 + 1] = face_points[0] * vertex_mul;
				facesw[face * 3 + 2] = Vector3(0, -1, 0) * vertex_mul;

				uvsw[face * 3 + 0] =
					Vector2(face_points[1].x, face_points[1].y) * 0.5 + Vector2(0.5, 0.5);
				uvsw[face * 3 + 1] =
					Vector2(face_points[0].x, face_points[0].y) * 0.5 + Vector2(0.5, 0.5);
				uvsw[face * 3 + 2] = Vector2(0.5, 0.5);

				smoothw[face] = false;
				invertw[face] = invert_val;
				materialsw[face] = base_material;
				face++;

				if (!cone) {
					// top face 1
					facesw[face * 3 + 0] = face_points[3] * vertex_mul;
					facesw[face * 3 + 1] = face_points[2] * vertex_mul;
					facesw[face * 3 + 2] = Vector3(0, 1, 0) * vertex_mul;

					uvsw[face * 3 + 0] =
						Vector2(face_points[1].x, face_points[1].y) * 0.5 + Vector2(0.5, 0.5);
					uvsw[face * 3 + 1] =
						Vector2(face_points[0].x, face_points[0].y) * 0.5 + Vector2(0.5, 0.5);
					uvsw[face * 3 + 2] = Vector2(0.5, 0.5);

					smoothw[face] = false;
					invertw[face] = invert_val;
					materialsw[face] = base_material;
					face++;
				}
			}
		}

		if (face != face_count) {
			ERR_PRINT("Face mismatch bug! fix code");
		}
	}

	csg_brush_build_from_faces(*new_brush, faces, uvs, smooth, materials, invert);

	return new_brush;
}

CSGBrush* CSGShape3D::_build_torus_brush()
{
	// set our bounding box
	float min_radius = inner_radius;
	float max_radius = outer_radius;

	if (min_radius == max_radius) {
		return memnew(CSGBrush); // sorry, can't
	}

	if (min_radius > max_radius) {
		SWAP(min_radius, max_radius);
	}

	float radius = (max_radius - min_radius) * 0.5;

	CSGBrush* new_brush = memnew(CSGBrush);

	int face_count = ring_sides * sides * 2;

	bool invert_val = get_flip_faces();
	Ref<Material> base_material = get_material();

	Vector<Vector3> faces;
	Vector<Vector2> uvs;
	Vector<bool> smooth;
	Vector<Ref<Material>> materials;
	Vector<bool> invert;

	faces.resize(face_count * 3);
	uvs.resize(face_count * 3);

	smooth.resize(face_count);
	materials.resize(face_count);
	invert.resize(face_count);

	{
		Vector3* facesw = faces.ptrw();
		Vector2* uvsw = uvs.ptrw();
		bool* smoothw = smooth.ptrw();
		Ref<Material>* materialsw = materials.ptrw();
		bool* invertw = invert.ptrw();

		int face = 0;

		{
			for (int i = 0; i < sides; i++) {
				float inci = float(i) / sides;
				float inci_n = float((i + 1)) / sides;
				if (i == sides - 1) {
					inci_n = 0;
				}

				float angi = inci * Math::TAU;
				float angi_n = inci_n * Math::TAU;

				Vector3 normali = Vector3(Math::cos(angi), 0, Math::sin(angi));
				Vector3 normali_n = Vector3(Math::cos(angi_n), 0, Math::sin(angi_n));

				for (int j = 0; j < ring_sides; j++) {
					float incj = float(j) / ring_sides;
					float incj_n = float((j + 1)) / ring_sides;
					if (j == ring_sides - 1) {
						incj_n = 0;
					}

					float angj = incj * Math::TAU;
					float angj_n = incj_n * Math::TAU;

					Vector2 normalj = Vector2(Math::cos(angj), Math::sin(angj)) * radius +
									  Vector2(min_radius + radius, 0);
					Vector2 normalj_n = Vector2(Math::cos(angj_n), Math::sin(angj_n)) * radius +
										Vector2(min_radius + radius, 0);

					Vector3 face_points[4] = {
						Vector3(normali.x * normalj.x, normalj.y, normali.z * normalj.x),
						Vector3(normali.x * normalj_n.x, normalj_n.y, normali.z * normalj_n.x),
						Vector3(normali_n.x * normalj_n.x, normalj_n.y, normali_n.z * normalj_n.x),
						Vector3(normali_n.x * normalj.x, normalj.y, normali_n.z * normalj.x)};

					Vector2 u[4] = {
						Vector2(inci, incj),
						Vector2(inci, incj_n),
						Vector2(inci_n, incj_n),
						Vector2(inci_n, incj),
					};

					// face 1
					facesw[face * 3 + 0] = face_points[0];
					facesw[face * 3 + 1] = face_points[2];
					facesw[face * 3 + 2] = face_points[1];

					uvsw[face * 3 + 0] = u[0];
					uvsw[face * 3 + 1] = u[2];
					uvsw[face * 3 + 2] = u[1];

					smoothw[face] = smooth_faces;
					invertw[face] = invert_val;
					materialsw[face] = base_material;

					face++;

					// face 2
					facesw[face * 3 + 0] = face_points[3];
					facesw[face * 3 + 1] = face_points[2];
					facesw[face * 3 + 2] = face_points[0];

					uvsw[face * 3 + 0] = u[3];
					uvsw[face * 3 + 1] = u[2];
					uvsw[face * 3 + 2] = u[0];

					smoothw[face] = smooth_faces;
					invertw[face] = invert_val;
					materialsw[face] = base_material;
					face++;
				}
			}
		}

		if (face != face_count) {
			ERR_PRINT("Face mismatch bug! fix code");
		}
	}

	csg_brush_build_from_faces(*new_brush, faces, uvs, smooth, materials, invert);

	return new_brush;
}

void CSGShape3D::set_size(const Vector3& p_size)
{
	size = p_size;
	_make_dirty();
}

void CSGShape3D::set_radius(float p_radius)
{
	radius = p_radius;
	_make_dirty();
}

void CSGShape3D::set_height(float p_height)
{
	height = p_height;
	_make_dirty();
}

void CSGShape3D::set_inner_radius(float p_radius)
{
	inner_radius = p_radius;
	_make_dirty();
}

void CSGShape3D::set_outer_radius(float p_radius)
{
	outer_radius = p_radius;
	_make_dirty();
}

void CSGShape3D::set_radial_segments(int p_segments)
{
	radial_segments = MAX(4, p_segments);
	_make_dirty();
}

void CSGShape3D::set_rings(int p_rings)
{
	rings = MAX(1, p_rings);
	_make_dirty();
}

void CSGShape3D::set_sides(int p_sides)
{
	sides = MAX(3, p_sides);
	_make_dirty();
}

void CSGShape3D::set_ring_sides(int p_ring_sides)
{
	ring_sides = MAX(3, p_ring_sides);
	_make_dirty();
}

void CSGShape3D::set_cone(bool p_cone)
{
	cone = p_cone;
	_make_dirty();
}

void CSGShape3D::set_polygon(const Vector<Vector2>& p_polygon)
{
	polygon = p_polygon;
	_make_dirty();
}

void CSGShape3D::set_polygon_mode(PolygonMode p_mode)
{
	polygon_mode = p_mode;
	_make_dirty();
}

void CSGShape3D::set_depth(float p_depth)
{
	depth = p_depth;
	_make_dirty();
}

void CSGShape3D::set_spin_degrees(float p_degrees)
{
	spin_degrees = p_degrees;
	_make_dirty();
}

void CSGShape3D::set_spin_sides(int p_sides)
{
	spin_sides = p_sides;
	_make_dirty();
}

void CSGShape3D::set_path_node(const NodePath& p_path)
{
	path_node = p_path;
	_make_dirty();
}

void CSGShape3D::set_path_interval_type(PathIntervalType p_type)
{
	path_interval_type = p_type;
	_make_dirty();
}

void CSGShape3D::set_path_interval(float p_interval)
{
	path_interval = p_interval;
	_make_dirty();
}

void CSGShape3D::set_path_simplify_angle(float p_angle)
{
	path_simplify_angle = p_angle;
	_make_dirty();
}

void CSGShape3D::set_path_rotation(PathRotation p_rotation)
{
	path_rotation = p_rotation;
	_make_dirty();
}

void CSGShape3D::set_path_rotation_accurate(bool p_accurate)
{
	path_rotation_accurate = p_accurate;
	_make_dirty();
}

void CSGShape3D::set_path_local(bool p_local)
{
	path_local = p_local;
	_make_dirty();
}

void CSGShape3D::set_path_continuous_u(bool p_enable)
{
	path_continuous_u = p_enable;
	_make_dirty();
}

void CSGShape3D::set_path_u_distance(real_t p_distance)
{
	path_u_distance = p_distance;
	_make_dirty();
}

void CSGShape3D::set_path_joined(bool p_joined)
{
	path_joined = p_joined;
	_make_dirty();
}

void CSGShape3D::_path_exited() { path = nullptr; }

bool CSGShape3D::_is_editable_3d_polygon() const { return shape_type == SHAPE_POLYGON; }

bool CSGShape3D::_has_editable_3d_polygon_no_depth() const { return shape_type == SHAPE_POLYGON; }

void CSGShape3D::_make_dirty(bool p_parent_removing)
{
	(void)p_parent_removing;
	if (brush) {
		memdelete(brush);
		brush = nullptr;
	}
	dirty = true;
}

CSGBrush* CSGShape3D::_get_brush()
{
	if (!brush) {
		brush = _build_brush();
	}
	return brush;
}

void CSGShape3D::navmesh_parse_init() {}

CSGBrush* CSGShape3D::_build_polygon_brush()
{
	return memnew(CSGBrush);
}

// CSGBrush

void csg_brush_build_from_faces(CSGBrush &r_b, const Vector<Vector3> &p_vertices, const Vector<Vector2> &p_uvs, const Vector<bool> &p_smooth, const Vector<Ref<Material>> &p_materials, const Vector<bool> &p_flip_faces) {
	r_b.first.clear();

	int vc = p_vertices.size();

	ERR_FAIL_COND((vc % 3) != 0);

	const Vector3 *rv = p_vertices.ptr();
	int uvc = p_uvs.size();
	const Vector2 *ruv = p_uvs.ptr();
	int sc = p_smooth.size();
	const bool *rs = p_smooth.ptr();
	int mc = p_materials.size();
	const Ref<Material> *rm = p_materials.ptr();
	int ic = p_flip_faces.size();
	const bool *ri = p_flip_faces.ptr();

	HashMap<Ref<Material>, int> material_map;

	r_b.first.resize(p_vertices.size() / 3);

	for (int i = 0; i < r_b.first.size(); i++) {
		CSGBrushFace &f = r_b.first.write[i];
		tuple_get<0>(f)[0] = rv[i * 3 + 0];
		tuple_get<0>(f)[1] = rv[i * 3 + 1];
		tuple_get<0>(f)[2] = rv[i * 3 + 2];

		if (uvc == vc) {
			tuple_get<1>(f)[0] = ruv[i * 3 + 0];
			tuple_get<1>(f)[1] = ruv[i * 3 + 1];
			tuple_get<1>(f)[2] = ruv[i * 3 + 2];
		}

		if (sc == vc / 3) {
			tuple_get<3>(f) = rs[i];
		} else {
			tuple_get<3>(f) = false;
		}

		if (ic == vc / 3) {
			tuple_get<4>(f) = ri[i];
		} else {
			tuple_get<4>(f) = false;
		}

		if (mc == vc / 3) {
			Ref<Material> mat = rm[i];
			if (mat.is_valid()) {
				HashMap<Ref<Material>, int>::ConstIterator E = material_map.find(mat);

				if (E) {
					tuple_get<5>(f) = E->value;
				} else {
					tuple_get<5>(f) = material_map.size();
					material_map[mat] = tuple_get<5>(f);
				}

			} else {
				tuple_get<5>(f) = -1;
			}
		}
	}

	r_b.second.resize(material_map.size());
	for (const KeyValue<Ref<Material>, int> &E : material_map) {
		r_b.second.write[E.value] = E.key;
	}

	csg_brush_regen_face_aabbs(r_b);
}

void csg_brush_copy_from(CSGBrush &r_b, const CSGBrush &p_brush, const Transform3D &p_xform) {
	r_b.first = p_brush.first;
	r_b.second = p_brush.second;

	for (int i = 0; i < r_b.first.size(); i++) {
		for (int j = 0; j < 3; j++) {
			tuple_get<0>(r_b.first.write[i])[j] = p_xform.xform(tuple_get<0>(p_brush.first[i])[j]);
		}
	}

	csg_brush_regen_face_aabbs(r_b);
}

void initialize_csg_module(ModuleInitializationLevel p_level)
{
	if (p_level == MODULE_INITIALIZATION_LEVEL_SCENE) {
#ifndef NAVIGATION_3D_DISABLED
		CSGShape3D::navmesh_parse_init();
#endif // NAVIGATION_3D_DISABLED
	}
}

void uninitialize_csg_module(ModuleInitializationLevel p_level)
{
	if (p_level != MODULE_INITIALIZATION_LEVEL_SCENE) {
		return;
	}
}
#endif // defined(MODULE_CSG_ENABLED)

#if defined(MODULE_GRIDMAP_ENABLED)
#include "servers/display/display_server.hh"
#include "servers/display/display_server.hh"
#include "servers/display/display_server.hh"

#ifndef PHYSICS_3D_DISABLED
#include "servers/display/display_server.hh"
#include "servers/display/display_server.hh"
#include "servers/display/display_server.hh"
#endif // PHYSICS_3D_DISABLED

#ifndef NAVIGATION_3D_DISABLED
#include "servers/display/display_server.hh"

RID GridMap::_navmesh_source_geometry_parser;
#endif // NAVIGATION_3D_DISABLED

#ifndef PHYSICS_3D_DISABLED
void GridMap::set_collision_layer(uint32_t p_layer)
{
	collision_layer = p_layer;
	_update_physics_bodies_collision_properties();
}

uint32_t GridMap::get_collision_layer() const { return collision_layer; }

void GridMap::set_collision_mask(uint32_t p_mask)
{
	collision_mask = p_mask;
	_update_physics_bodies_collision_properties();
}

uint32_t GridMap::get_collision_mask() const { return collision_mask; }

void GridMap::set_collision_layer_value(int p_layer_number, bool p_value)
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

bool GridMap::get_collision_layer_value(int p_layer_number) const
{
	ERR_FAIL_COND_V_MSG(
		p_layer_number < 1, false, "Collision layer number must be between 1 and 32 inclusive.");
	ERR_FAIL_COND_V_MSG(
		p_layer_number > 32, false, "Collision layer number must be between 1 and 32 inclusive.");
	return get_collision_layer() & (1 << (p_layer_number - 1));
}

void GridMap::set_collision_mask_value(int p_layer_number, bool p_value)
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

void GridMap::set_collision_priority(real_t p_priority)
{
	collision_priority = p_priority;
	_update_physics_bodies_collision_properties();
}

real_t GridMap::get_collision_priority() const { return collision_priority; }

void GridMap::set_collision_visibility_mode(DebugVisibilityMode p_visibility_mode)
{
	if (collision_visibility_mode == p_visibility_mode) {
		return;
	}
	collision_visibility_mode = p_visibility_mode;
	_recreate_octant_data();
}

GridMap::DebugVisibilityMode GridMap::get_collision_visibility_mode() const
{
	return collision_visibility_mode;
}

void GridMap::set_physics_material(Ref<PhysicsMaterial> p_material)
{
	physics_material = p_material;
	_update_physics_bodies_characteristics();
}

Ref<PhysicsMaterial> GridMap::get_physics_material() const { return physics_material; }

bool GridMap::get_collision_mask_value(int p_layer_number) const
{
	ERR_FAIL_COND_V_MSG(
		p_layer_number < 1, false, "Collision layer number must be between 1 and 32 inclusive.");
	ERR_FAIL_COND_V_MSG(
		p_layer_number > 32, false, "Collision layer number must be between 1 and 32 inclusive.");
	return get_collision_mask() & (1 << (p_layer_number - 1));
}

RID GridMap::get_physics_body_from_octant_coord(const Vector3i& p_octant_coords) const
{
	OctantKey octantkey;
	octantkey.coords[0] = p_octant_coords.x;
	octantkey.coords[1] = p_octant_coords.y;
	octantkey.coords[2] = p_octant_coords.z;

	const HashMap<OctantKey, Octant*, OctantKey>::ConstIterator octant_kv =
		octant_map.find(octantkey);

	if (!octant_kv) {
		return RID();
	}

	Octant* g = octant_kv->value;
	RID body_rid = tuple_get<6>(*g);

	return body_rid;
}
#endif // PHYSICS_3D_DISABLED

void GridMap::set_bake_navigation(bool p_bake_navigation)
{
	bake_navigation = p_bake_navigation;
	_recreate_octant_data();
}

bool GridMap::is_baking_navigation() { return bake_navigation; }

#ifndef NAVIGATION_3D_DISABLED
void GridMap::set_navigation_map(RID p_navigation_map)
{
	map_override = p_navigation_map;
}

RID GridMap::get_navigation_map() const
{
	if (map_override.is_valid()) {
		return map_override;
	}
	else if (is_inside_tree()) {
		return get_world_3d()->get_navigation_map();
	}
	return RID();
}
#endif // NAVIGATION_3D_DISABLED

Ref<MeshLibrary> GridMap::get_mesh_library() const { return mesh_library; }

Vector3 GridMap::get_cell_size() const { return cell_size; }

void GridMap::set_octant_size(int p_size)
{
	ERR_FAIL_COND(p_size == 0);
	octant_size = p_size;
	_recreate_octant_data();
}

int GridMap::get_octant_size() const { return octant_size; }

void GridMap::set_center_x(bool p_enable)
{
	center_x = p_enable;
	_recreate_octant_data();
}

bool GridMap::get_center_x() const { return center_x; }

void GridMap::set_center_y(bool p_enable)
{
	center_y = p_enable;
	_recreate_octant_data();
}

bool GridMap::get_center_y() const { return center_y; }

void GridMap::set_center_z(bool p_enable)
{
	center_z = p_enable;
	_recreate_octant_data();
}

bool GridMap::get_center_z() const { return center_z; }

void GridMap::set_debug_octant_color(const Color& p_color)
{
#ifdef DEBUG_ENABLED
	if (debug_octant_color == p_color) {
		return;
	}

	debug_octant_color = p_color;
#endif
}

Color GridMap::get_debug_octant_color() const { return debug_octant_color; }

#ifdef DEBUG_ENABLED

void GridMap::_debug_clear_octants()
{
	for (const KeyValue<OctantKey, Octant*>& ele : octant_map) {
		OctantKey octant_key = ele.key;
		HashMap<OctantKey, OctantDebug*, OctantKey>::Iterator E = debug_octant_map.find(octant_key);
		if (E) {
			OctantDebug& octant_debug = *E->value;

			if (octant_debug.first.is_valid()) {
				Renderer::free_rid(octant_debug.first);
				octant_debug.first = RID();
			}
			if (octant_debug.second.is_valid()) {
				Renderer::free_rid(octant_debug.second);
				octant_debug.second = RID();
			}

			memdelete(&octant_debug);
		}
	}

	debug_octant_map.clear();
}

#endif // DEBUG_ENABLED

int GridMap::get_cell_item(const Vector3i& p_position) const
{
	ERR_FAIL_INDEX_V(Math::abs(p_position.x), 1 << 20, INVALID_CELL_ITEM);
	ERR_FAIL_INDEX_V(Math::abs(p_position.y), 1 << 20, INVALID_CELL_ITEM);
	ERR_FAIL_INDEX_V(Math::abs(p_position.z), 1 << 20, INVALID_CELL_ITEM);

	IndexKey key;
	key.coords[0] = p_position.x;
	key.coords[1] = p_position.y;
	key.coords[2] = p_position.z;

	if (!cell_map.has(key)) {
		return INVALID_CELL_ITEM;
	}
	return int(cell_map[key] & 0xFFFFu);
}

int GridMap::get_cell_item_orientation(const Vector3i& p_position) const
{
	ERR_FAIL_INDEX_V(Math::abs(p_position.x), 1 << 20, -1);
	ERR_FAIL_INDEX_V(Math::abs(p_position.y), 1 << 20, -1);
	ERR_FAIL_INDEX_V(Math::abs(p_position.z), 1 << 20, -1);

	IndexKey key;
	key.coords[0] = p_position.x;
	key.coords[1] = p_position.y;
	key.coords[2] = p_position.z;

	if (!cell_map.has(key)) {
		return -1;
	}
	return int((cell_map[key] >> 16) & 0x1Fu);
}

static const Basis _ortho_bases[24] = {Basis(1, 0, 0, 0, 1, 0, 0, 0, 1),
	Basis(0, -1, 0, 1, 0, 0, 0, 0, 1), Basis(-1, 0, 0, 0, -1, 0, 0, 0, 1),
	Basis(0, 1, 0, -1, 0, 0, 0, 0, 1), Basis(1, 0, 0, 0, 0, -1, 0, 1, 0),
	Basis(0, 0, 1, 1, 0, 0, 0, 1, 0), Basis(-1, 0, 0, 0, 0, 1, 0, 1, 0),
	Basis(0, 0, -1, -1, 0, 0, 0, 1, 0), Basis(1, 0, 0, 0, -1, 0, 0, 0, -1),
	Basis(0, 1, 0, 1, 0, 0, 0, 0, -1), Basis(-1, 0, 0, 0, 1, 0, 0, 0, -1),
	Basis(0, -1, 0, -1, 0, 0, 0, 0, -1), Basis(1, 0, 0, 0, 0, 1, 0, -1, 0),
	Basis(0, 0, -1, 1, 0, 0, 0, -1, 0), Basis(-1, 0, 0, 0, 0, -1, 0, -1, 0),
	Basis(0, 0, 1, -1, 0, 0, 0, -1, 0), Basis(0, 0, 1, 0, 1, 0, -1, 0, 0),
	Basis(0, -1, 0, 0, 0, 1, -1, 0, 0), Basis(0, 0, -1, 0, -1, 0, -1, 0, 0),
	Basis(0, 1, 0, 0, 0, -1, -1, 0, 0), Basis(0, 0, 1, 0, -1, 0, 1, 0, 0),
	Basis(0, 1, 0, 0, 0, 1, 1, 0, 0), Basis(0, 0, -1, 0, 1, 0, 1, 0, 0),
	Basis(0, -1, 0, 0, 0, -1, 1, 0, 0)};

Basis GridMap::get_cell_item_basis(const Vector3i& p_position) const
{
	int orientation = get_cell_item_orientation(p_position);

	if (orientation == -1) {
		return Basis();
	}

	return get_basis_with_orthogonal_index(orientation);
}

Basis GridMap::get_basis_with_orthogonal_index(int p_index) const
{
	ERR_FAIL_INDEX_V(p_index, 24, Basis());

	return _ortho_bases[p_index];
}

int GridMap::get_orthogonal_index_from_basis(const Basis& p_basis) const
{
	Basis orth = p_basis;
	for (int i = 0; i < 3; i++) {
		for (int j = 0; j < 3; j++) {
			real_t v = orth[i][j];
			if (v > 0.5) {
				v = 1.0;
			}
			else if (v < -0.5) {
				v = -1.0;
			}
			else {
				v = 0;
			}

			orth[i][j] = v;
		}
	}

	for (int i = 0; i < 24; i++) {
		if (_ortho_bases[i] == orth) {
			return i;
		}
	}

	return 0;
}

GridMap::OctantKey GridMap::get_octant_key_from_index_key(const IndexKey& p_index_key) const
{
	const int x = p_index_key.coords[0] > 0 ? p_index_key.coords[0] / octant_size
									: (p_index_key.coords[0] - (octant_size - 1)) / octant_size;
	const int y = p_index_key.coords[1] > 0 ? p_index_key.coords[1] / octant_size
									: (p_index_key.coords[1] - (octant_size - 1)) / octant_size;
	const int z = p_index_key.coords[2] > 0 ? p_index_key.coords[2] / octant_size
									: (p_index_key.coords[2] - (octant_size - 1)) / octant_size;

	OctantKey ok;
	ok.key = 0;
	ok.coords[0] = x;
	ok.coords[1] = y;
	ok.coords[2] = z;
	return ok;
}

GridMap::OctantKey GridMap::get_octant_key_from_cell_coords(const Vector3i& p_cell_coords) const
{
	const int x = p_cell_coords.x > 0 ? p_cell_coords.x / octant_size
									  : (p_cell_coords.x - (octant_size - 1)) / octant_size;
	const int y = p_cell_coords.y > 0 ? p_cell_coords.y / octant_size
									  : (p_cell_coords.y - (octant_size - 1)) / octant_size;
	const int z = p_cell_coords.z > 0 ? p_cell_coords.z / octant_size
									  : (p_cell_coords.z - (octant_size - 1)) / octant_size;

	OctantKey ok;
	ok.key = 0;
	ok.coords[0] = x;
	ok.coords[1] = y;
	ok.coords[2] = z;
	return ok;
}

Vector3i GridMap::local_to_map(const Vector3& p_world_position) const
{
	Vector3 map_position = (p_world_position / cell_size).floor();
	return Vector3i(map_position);
}

Vector3 GridMap::map_to_local(const Vector3i& p_map_position) const
{
	Vector3 offset = _get_offset();
	Vector3 local_position(p_map_position.x * cell_size.x + offset.x,
		p_map_position.y * cell_size.y + offset.y, p_map_position.z * cell_size.z + offset.z);
	return local_position;
}

#ifndef PHYSICS_3D_DISABLED
void GridMap::_update_physics_bodies_collision_properties()
{
	for (const KeyValue<OctantKey, Octant*>& E : octant_map) {
		PhysicsServer3D::body_set_collision_layer(
			tuple_get<6>(*E.value), collision_layer);
		PhysicsServer3D::body_set_collision_mask(
			tuple_get<6>(*E.value), collision_mask);
		PhysicsServer3D::body_set_collision_priority(
			tuple_get<6>(*E.value), collision_priority);
	}
}

#endif // PHYSICS_3D_DISABLED

void GridMap::_octant_clean_up(const OctantKey& p_key)
{
	ERR_FAIL_NULL(Renderer::data);
#ifndef PHYSICS_3D_DISABLED
	ERR_FAIL_COND(!PhysicsServer3D::is_initialized());
#endif // PHYSICS_3D_DISABLED
#ifndef NAVIGATION_3D_DISABLED
	ERR_FAIL_COND(!NavigationServer3D::is_initialized());
#endif // NAVIGATION_3D_DISABLED

	ERR_FAIL_COND(!octant_map.has(p_key));
	Octant& g = *octant_map[p_key];

#ifndef PHYSICS_3D_DISABLED
	if (tuple_get<1>(g).is_valid()) {
		Renderer::free_rid(tuple_get<1>(g));
	}
	if (tuple_get<2>(g).is_valid()) {
		Renderer::free_rid(tuple_get<2>(g));
	}

	PhysicsServer3D::free_rid(tuple_get<6>(g));
#endif // PHYSICS_3D_DISABLED

#ifdef DEBUG_ENABLED
	if (bake_navigation) {
		if (tuple_get<3>(g).is_valid()) {
			Renderer::free_rid(
				tuple_get<3>(g));
			tuple_get<3>(g) = RID();
		}
		if (tuple_get<4>(g).is_valid()) {
			tuple_get<4>(g).unref();
		}
	}

	_debug_clear_octants();
#endif // DEBUG_ENABLED


}

void GridMap::_notification(int p_what)
{
	switch (p_what) {
	case NOTIFICATION_ENTER_WORLD: {
		last_transform = get_global_transform();

		for (const KeyValue<OctantKey, Octant*>& E : octant_map) {
			_octant_enter_world(E.key);
		}

		for (int i = 0; i < baked_meshes.size(); i++) {
			Renderer::instance_set_scenario(
				baked_meshes[i], get_world_3d()->get_scenario());
			Renderer::instance_set_transform(
				baked_meshes[i], get_global_transform());
		}
	} break;

	case NOTIFICATION_ENTER_TREE: {
#ifdef DEBUG_ENABLED
		_debug_update();

#ifndef NAVIGATION_3D_DISABLED
		if (bake_navigation &&
			NavigationServer3D::get_debug_navigation_enabled()) {
			_update_navigation_debug_edge_connections();
		}
#endif // NAVIGATION_3D_DISABLED

#endif // DEBUG_ENABLED

		_update_visibility();
	} break;

#ifdef DEBUG_ENABLED
	case NOTIFICATION_EXIT_TREE: {
		_debug_clear_octants();
	} break;
#endif

	case NOTIFICATION_TRANSFORM_CHANGED: {
		Transform3D new_xform = get_global_transform();
		if (new_xform == last_transform) {
			break;
		}

		for (const KeyValue<OctantKey, Octant*>& E : octant_map) {
			_octant_transform(E.key);
		}

		last_transform = new_xform;

		for (int i = 0; i < baked_meshes.size(); i++) {
			Renderer::instance_set_transform(
				baked_meshes[i], get_global_transform());
		}

#ifdef DEBUG_ENABLED
		for (const KeyValue<OctantKey, OctantDebug*>& E : debug_octant_map) {
			OctantKey octant_key = E.key;
			OctantDebug& octant_debug = *E.value;
			if (octant_debug.second.is_valid()) {
				const Transform3D octant_transform =
					new_xform *
					(Transform3D(Basis(), Vector3(octant_key.coords[0], octant_key.coords[1], octant_key.coords[2]) *
											  octant_size * cell_size));
				Renderer::instance_set_transform(
					octant_debug.second, octant_transform);
			}
		}
#endif
	} break;

	case NOTIFICATION_EXIT_WORLD: {
		for (const KeyValue<OctantKey, Octant*>& E : octant_map) {
			_octant_exit_world(E.key);
		}

		for (int i = 0; i < baked_meshes.size(); i++) {
			Renderer::instance_set_scenario(baked_meshes[i], RID());
		}
	} break;

	case NOTIFICATION_VISIBILITY_CHANGED: {
		_update_visibility();
	} break;
	}
}

void GridMap::_update_visibility()
{
	if (!is_inside_tree()) {
		return;
	}



	for (int i = 0; i < baked_meshes.size(); i++) {
		Renderer::instance_set_visible(baked_meshes[i], is_visible_in_tree());
	}

#ifdef DEBUG_ENABLED
	for (const KeyValue<OctantKey, OctantDebug*>& E : debug_octant_map) {
		OctantDebug& octant_debug = *E.value;
		if (octant_debug.second.is_valid()) {
			Renderer::instance_set_visible(
				octant_debug.second, is_visible_in_tree());
		}
	}
#endif
}

void GridMap::_recreate_octant_data()
{
	recreating_octants = true;

	HashMap<IndexKey, Cell, IndexKey> cell_copy(cell_map);
	_clear_internal();
	for (const KeyValue<IndexKey, Cell>& E : cell_copy) {
		set_cell_item(Vector3i(E.key), int(E.value & 0xFFFFu), int((E.value >> 16) & 0x1Fu));
	}

	recreating_octants = false;
#ifdef DEBUG_ENABLED
	_debug_update();
#endif
}

void GridMap::_clear_internal()
{
	for (const KeyValue<OctantKey, Octant*>& E : octant_map) {
		if (is_inside_world()) {
			_octant_exit_world(E.key);
		}

		_octant_clean_up(E.key);
		memdelete(E.value);
	}

	octant_map.clear();
	cell_map.clear();
#ifdef DEBUG_ENABLED
	_debug_clear_octants();
	_debug_update();
#endif
}

void GridMap::clear()
{
	_clear_internal();
	clear_baked_meshes();
}

#ifndef DISABLE_DEPRECATED
void GridMap::resource_changed(const Ref<Resource>& p_res) {}
#endif

void GridMap::_update_octants_callback()
{
	if (!awaiting_update) {
		return;
	}

	LocalVector<OctantKey> to_delete;
	to_delete.reserve(octant_map.size());
	for (const KeyValue<OctantKey, Octant*>& E : octant_map) {
		if (_octant_update(E.key)) {
			to_delete.push_back(E.key);
		}
	}

	while (!to_delete.is_empty()) {
		const OctantKey& octantkey = to_delete[0];
		memdelete(octant_map[octantkey]);
		octant_map.erase(octantkey);
		to_delete.remove_at_unordered(0);
	}

	_update_visibility();
	awaiting_update = false;

#ifdef DEBUG_ENABLED
	_debug_update_octants();
#endif
}

void GridMap::set_cell_scale(float p_scale)
{
	cell_scale = p_scale;
	_recreate_octant_data();
}

float GridMap::get_cell_scale() const { return cell_scale; }

Vector3i GridMap::get_octant_coords_from_cell_coords(const Vector3i& p_cell_coords) const
{
	return Vector3i(p_cell_coords.x > 0 ? p_cell_coords.x / octant_size
										: (p_cell_coords.x - (octant_size - 1)) / octant_size,
		p_cell_coords.y > 0 ? p_cell_coords.y / octant_size
							: (p_cell_coords.y - (octant_size - 1)) / octant_size,
		p_cell_coords.z > 0 ? p_cell_coords.z / octant_size
							: (p_cell_coords.z - (octant_size - 1)) / octant_size);
}

LocalVector<GridMap::IndexKey> GridMap::get_index_keys_in_bounds(
	const AABB& p_bounds, bool p_used_only) const
{
	LocalVector<IndexKey> index_keys;
	if (!p_bounds.has_volume()) {
		return index_keys;
	}

	Vector3i cell_coords_start = (p_bounds.position / cell_size).floor();
	// -CMP_EPSILON because we don't want the octants that are just starting at the edge of the
	// bounds.
	Vector3i cell_coords_end =
		((p_bounds.get_end() - Vector3(CMP_EPSILON, CMP_EPSILON, CMP_EPSILON)) / cell_size).floor();

	for (int z = cell_coords_start.z; z < cell_coords_end.z + 1; z++) {
		for (int y = cell_coords_start.y; y < cell_coords_end.y + 1; y++) {
			for (int x = cell_coords_start.x; x < cell_coords_end.x + 1; x++) {
				IndexKey index_key;
				index_key.coords[0] = x;
				index_key.coords[1] = y;
				index_key.coords[2] = z;

				if (p_used_only) {
					const HashMap<IndexKey, Cell, IndexKey>::ConstIterator index_key_kv =
						cell_map.find(index_key);

					if (index_key_kv) {
						index_keys.push_back(index_key);
					}
				}
				else {
					index_keys.push_back(index_key);
				}
			}
		}
	}

	return index_keys;
}

LocalVector<GridMap::OctantKey> GridMap::get_octant_keys_in_bounds(
	const AABB& p_bounds, bool p_used_only) const
{
	LocalVector<OctantKey> octant_keys;
	if (!p_bounds.has_volume()) {
		return octant_keys;
	}

	Vector3i cell_coords_start = (p_bounds.position / cell_size).floor();
	// -CMP_EPSILON because we don't want the octants that are just starting at the edge of the
	// bounds.
	Vector3i cell_coords_end =
		((p_bounds.get_end() - Vector3(CMP_EPSILON, CMP_EPSILON, CMP_EPSILON)) / cell_size).floor();

	OctantKey octant_coords_start = get_octant_key_from_cell_coords(cell_coords_start);
	OctantKey octant_coords_end = get_octant_key_from_cell_coords(cell_coords_end);

	for (int z = octant_coords_start.coords[2]; z < octant_coords_end.coords[2] + 1; z++) {
		for (int y = octant_coords_start.coords[1]; y < octant_coords_end.coords[1] + 1; y++) {
			for (int x = octant_coords_start.coords[0]; x < octant_coords_end.coords[0] + 1; x++) {
				OctantKey octant_key;
				octant_key.coords[0] = x;
				octant_key.coords[1] = y;
				octant_key.coords[2] = z;

				if (p_used_only) {
					const HashMap<OctantKey, Octant*, OctantKey>::ConstIterator octant_kv =
						octant_map.find(octant_key);

					if (octant_kv) {
						Vector3i octant_coord(x, y, z);
						octant_keys.push_back(octant_key);
					}
				}
				else {
					octant_keys.push_back(octant_key);
				}
			}
		}
	}

	return octant_keys;
}

Vector3 GridMap::_get_offset() const
{
	return Vector3(cell_size.x * 0.5 * int(center_x), cell_size.y * 0.5 * int(center_y),
		cell_size.z * 0.5 * int(center_z));
}

void GridMap::clear_baked_meshes()
{
	ERR_FAIL_NULL(Renderer::data);
	for (int i = 0; i < baked_meshes.size(); i++) {
		Renderer::free_rid(baked_meshes[i]);
	}
	baked_meshes.clear();

	_recreate_octant_data();
}

RID GridMap::get_bake_mesh_instance(int p_idx)
{
	ERR_FAIL_INDEX_V(p_idx, baked_meshes.size(), RID());
	return baked_meshes[p_idx];
}

void GridMap::set_debug_show_octants(bool p_enable)
{
#ifdef DEBUG_ENABLED
	if (debug_show_octants == p_enable) {
		return;
	}

	debug_show_octants = p_enable;
	_debug_update();
#endif
}

bool GridMap::get_debug_show_octants() const { return debug_show_octants; }

#if defined(DEBUG_ENABLED) && !defined(NAVIGATION_3D_DISABLED)
void GridMap::_update_navigation_debug_edge_connections()
{
	if (bake_navigation) {
		for (const KeyValue<OctantKey, Octant*>& E : octant_map) {
			_update_octant_navigation_debug_edge_connections_mesh(E.key);
		}
	}
}

void GridMap::_navigation_map_changed(RID p_map)
{
	if (bake_navigation && is_inside_tree() && p_map == get_world_3d()->get_navigation_map()) {
		_update_navigation_debug_edge_connections();
	}
}
#endif // defined(DEBUG_ENABLED) && !defined(NAVIGATION_3D_DISABLED)

void GridMap::_debug_update() {}

void GridMap::_update_octant_navigation_debug_edge_connections_mesh(GridMap::OctantKey const&) {}

void GridMap::set_cell_item(Vector3i const&, int, int) {}

void GridMap::_octant_exit_world(GridMap::OctantKey const&) {}

void GridMap::_update_physics_bodies_characteristics() {}

bool GridMap::_octant_update(GridMap::OctantKey const&) { return true; }

void GridMap::_octant_transform(GridMap::OctantKey const&) {}

void GridMap::_octant_enter_world(GridMap::OctantKey const&) {}

void GridMap::navmesh_parse_init() {}

void GridMap::_debug_update_octants() {}

#ifndef _3D_DISABLED

void initialize_gridmap_module(ModuleInitializationLevel p_level)
{
	if (p_level == MODULE_INITIALIZATION_LEVEL_SCENE) {
#ifndef NAVIGATION_3D_DISABLED
		GridMap::navmesh_parse_init();
#endif // NAVIGATION_3D_DISABLED
	}
}

void uninitialize_gridmap_module(ModuleInitializationLevel p_level)
{
	if (p_level != MODULE_INITIALIZATION_LEVEL_SCENE) {
		return;
	}
}

#endif // _3D_DISABLED
#endif // defined(MODULE_GRIDMAP_ENABLED)

#if defined(MODULE_MESHOPTIMIZER_ENABLED)
#include "servers/display/display_server.hh"

#include "servers/display/display_server.hh"

#include <thirdparty/meshoptimizer/meshoptimizer.h>

void initialize_meshoptimizer_module(ModuleInitializationLevel p_level) {
	if (p_level != MODULE_INITIALIZATION_LEVEL_SCENE) {
		return;
	}

	SurfaceTool::optimize_vertex_cache_func = meshopt_optimizeVertexCache;
	SurfaceTool::optimize_vertex_fetch_remap_func = meshopt_optimizeVertexFetchRemap;
	SurfaceTool::simplify_func = meshopt_simplify;
	SurfaceTool::simplify_with_attrib_func = meshopt_simplifyWithAttributes;
	SurfaceTool::simplify_scale_func = meshopt_simplifyScale;
	SurfaceTool::generate_remap_func = meshopt_generateVertexRemap;
	SurfaceTool::remap_vertex_func = meshopt_remapVertexBuffer;
	SurfaceTool::remap_index_func = meshopt_remapIndexBuffer;
	SurfaceTool::generate_tangents_func = meshopt_generateTangents;
}

void uninitialize_meshoptimizer_module(ModuleInitializationLevel p_level) {
	if (p_level != MODULE_INITIALIZATION_LEVEL_SCENE) {
		return;
	}

	SurfaceTool::optimize_vertex_cache_func = nullptr;
	SurfaceTool::optimize_vertex_fetch_remap_func = nullptr;
	SurfaceTool::simplify_func = nullptr;
	SurfaceTool::simplify_scale_func = nullptr;
	SurfaceTool::generate_remap_func = nullptr;
	SurfaceTool::remap_vertex_func = nullptr;
	SurfaceTool::remap_index_func = nullptr;
	SurfaceTool::generate_tangents_func = nullptr;
}
#endif // defined(MODULE_MESHOPTIMIZER_ENABLED)

#endif // _3D_DISABLED

