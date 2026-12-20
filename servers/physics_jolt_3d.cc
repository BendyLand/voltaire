/**************************************************************************/
/*  physics_jolt_3d.cc                                                    */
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

#include "servers/physics_jolt_3d.hh"

#ifndef PHYSICS_3D_DISABLED
#if defined(MODULE_JOLT_PHYSICS_ENABLED)

void _jolt_body_wake_up(JoltBody3D *p_body) { p_body->wake_up(); }
String _jolt_body_to_string(const JoltBody3D *p_body) { return p_body->to_string(); }
void _jolt_body_add_joint(JoltBody3D *p_body, JoltJoint3D *p_joint) { p_body->add_joint(p_joint); }
void _jolt_body_remove_joint(JoltBody3D *p_body, JoltJoint3D *p_joint) { p_body->remove_joint(p_joint); }
JoltSpace3D *_jolt_body_get_space(const JoltBody3D *p_body) { return p_body->get_space(); }
RID _jolt_body_get_rid(const JoltBody3D *p_body) { return p_body->get_rid(); }
JPH::Body *_jolt_body_get_jolt_body(const JoltBody3D *p_body) { return p_body->get_jolt_body(); }
float _jolt_space_get_last_step(const JoltSpace3D *p_space) { return p_space->get_last_step(); }
void _jolt_space_add_joint(JoltSpace3D *p_space, JoltJoint3D *p_joint) { p_space->add_joint(p_joint); }
void _jolt_space_remove_joint(JoltSpace3D *p_space, JoltJoint3D *p_joint) { p_space->remove_joint(p_joint); }
#include "servers/display/display_server.hh"

// ---------------------------------------------------------------------------
// JoltPhysicsServer3D
// ---------------------------------------------------------------------------

JoltPhysicsServer3D::JoltPhysicsServer3D(bool p_on_separate_thread)
	: on_separate_thread(p_on_separate_thread)
{
}

JoltPhysicsServer3D::~JoltPhysicsServer3D() = default;

RID JoltPhysicsServer3D::shape_create(PS3DE::ShapeType p_shape)
{
	switch (p_shape) {
	case PS3DE::SHAPE_WORLD_BOUNDARY:
		return world_boundary_shape_create();
	case PS3DE::SHAPE_SEPARATION_RAY:
		return separation_ray_shape_create();
	case PS3DE::SHAPE_SPHERE:
		return sphere_shape_create();
	case PS3DE::SHAPE_BOX:
		return box_shape_create();
	case PS3DE::SHAPE_CAPSULE:
		return capsule_shape_create();
	case PS3DE::SHAPE_CYLINDER:
		return cylinder_shape_create();
	case PS3DE::SHAPE_CONVEX_POLYGON:
		return convex_polygon_shape_create();
	case PS3DE::SHAPE_CONCAVE_POLYGON:
		return concave_polygon_shape_create();
	case PS3DE::SHAPE_HEIGHTMAP:
		return heightmap_shape_create();
	case PS3DE::SHAPE_CUSTOM:
		return custom_shape_create();
	default:
		return RID();
	}
}

static HashMap<RID, JoltShape3D*> s_jolt_shapes_3d;

RID JoltPhysicsServer3D::world_boundary_shape_create()
{
	JoltShape3D* shape = memnew(JoltShape3D(PS3DE::SHAPE_WORLD_BOUNDARY));
	RID rid = shape_owner.make_rid(shape);
	shape->set_rid(rid);
	s_jolt_shapes_3d[rid] = shape;
	return rid;
}

RID JoltPhysicsServer3D::separation_ray_shape_create()
{
	JoltShape3D* shape = memnew(JoltShape3D(PS3DE::SHAPE_SEPARATION_RAY));
	RID rid = shape_owner.make_rid(shape);
	shape->set_rid(rid);
	s_jolt_shapes_3d[rid] = shape;
	return rid;
}

RID JoltPhysicsServer3D::sphere_shape_create()
{
	JoltShape3D* shape = memnew(JoltShape3D(PS3DE::SHAPE_SPHERE));
	RID rid = shape_owner.make_rid(shape);
	shape->set_rid(rid);
	s_jolt_shapes_3d[rid] = shape;
	return rid;
}

RID JoltPhysicsServer3D::box_shape_create()
{
	JoltShape3D* shape = memnew(JoltShape3D(PS3DE::SHAPE_BOX));
	RID rid = shape_owner.make_rid(shape);
	shape->set_rid(rid);
	s_jolt_shapes_3d[rid] = shape;
	return rid;
}

RID JoltPhysicsServer3D::capsule_shape_create()
{
	JoltShape3D* shape = memnew(JoltShape3D(PS3DE::SHAPE_CAPSULE));
	RID rid = shape_owner.make_rid(shape);
	shape->set_rid(rid);
	s_jolt_shapes_3d[rid] = shape;
	return rid;
}

RID JoltPhysicsServer3D::cylinder_shape_create()
{
	JoltShape3D* shape = memnew(JoltShape3D(PS3DE::SHAPE_CYLINDER));
	RID rid = shape_owner.make_rid(shape);
	shape->set_rid(rid);
	s_jolt_shapes_3d[rid] = shape;
	return rid;
}

RID JoltPhysicsServer3D::convex_polygon_shape_create()
{
	JoltShape3D* shape = memnew(JoltShape3D(PS3DE::SHAPE_CONVEX_POLYGON));
	RID rid = shape_owner.make_rid(shape);
	shape->set_rid(rid);
	s_jolt_shapes_3d[rid] = shape;
	return rid;
}

RID JoltPhysicsServer3D::concave_polygon_shape_create()
{
	JoltShape3D* shape = memnew(JoltShape3D(PS3DE::SHAPE_CONCAVE_POLYGON));
	RID rid = shape_owner.make_rid(shape);
	shape->set_rid(rid);
	s_jolt_shapes_3d[rid] = shape;
	return rid;
}

RID JoltPhysicsServer3D::heightmap_shape_create()
{
	JoltShape3D* shape = memnew(JoltShape3D(PS3DE::SHAPE_HEIGHTMAP));
	RID rid = shape_owner.make_rid(shape);
	shape->set_rid(rid);
	s_jolt_shapes_3d[rid] = shape;
	return rid;
}

RID JoltPhysicsServer3D::custom_shape_create()
{
	ERR_FAIL_V_MSG(RID(), "Custom shapes are not supported.");
}

void JoltPhysicsServer3D::shape_set_custom_solver_bias(RID p_shape, real_t p_bias)
{
	JoltShape3D* shape = shape_owner.get_or_null(p_shape);
	ERR_FAIL_NULL(shape);

	shape->set_solver_bias((float)p_bias);
}

PS3DE::ShapeType JoltPhysicsServer3D::shape_get_type(RID p_shape) const
{
	const JoltShape3D* shape = shape_owner.get_or_null(p_shape);
	ERR_FAIL_NULL_V(shape, PS3DE::SHAPE_CUSTOM);

	return shape->get_type();
}

void JoltPhysicsServer3D::shape_set_margin(RID p_shape, real_t p_margin)
{
	JoltShape3D* shape = shape_owner.get_or_null(p_shape);
	ERR_FAIL_NULL(shape);

	shape->set_margin((float)p_margin);
}

real_t JoltPhysicsServer3D::shape_get_margin(RID p_shape) const
{
	const JoltShape3D* shape = shape_owner.get_or_null(p_shape);
	ERR_FAIL_NULL_V(shape, 0.0);

	return (real_t)shape->get_margin();
}

real_t JoltPhysicsServer3D::shape_get_custom_solver_bias(RID p_shape) const
{
	const JoltShape3D* shape = shape_owner.get_or_null(p_shape);
	ERR_FAIL_NULL_V(shape, 0.0);

	return (real_t)shape->get_solver_bias();
}

RID JoltPhysicsServer3D::space_create()
{
	JoltSpace3D* space = memnew(JoltSpace3D(job_system, temp_allocator));
	RID rid = space_owner.make_rid(space);
	space->set_rid(rid);

	const RID default_area_rid = area_create();
	JoltArea3D* default_area = area_owner.get_or_null(default_area_rid);
	ERR_FAIL_NULL_V(default_area, RID());
	space->set_default_area(default_area);
	default_area->set_space(space);

	return rid;
}

void JoltPhysicsServer3D::space_set_active(RID p_space, bool p_active)
{
	JoltSpace3D* space = space_owner.get_or_null(p_space);
	ERR_FAIL_NULL(space);

	if (p_active) {
		space->set_active(true);
		active_spaces.insert(space);
	}
	else {
		space->set_active(false);
		active_spaces.erase(space);
	}
}

bool JoltPhysicsServer3D::space_is_active(RID p_space) const
{
	JoltSpace3D* space = space_owner.get_or_null(p_space);
	ERR_FAIL_NULL_V(space, false);

	return active_spaces.has(space);
}

void JoltPhysicsServer3D::space_set_param(
	RID p_space, PS3DE::SpaceParameter p_param, real_t p_value)
{
	JoltSpace3D* space = space_owner.get_or_null(p_space);
	ERR_FAIL_NULL(space);

	space->set_param(p_param, (double)p_value);
}

real_t JoltPhysicsServer3D::space_get_param(RID p_space, PS3DE::SpaceParameter p_param) const
{
	const JoltSpace3D* space = space_owner.get_or_null(p_space);
	ERR_FAIL_NULL_V(space, 0.0);

	return (real_t)space->get_param(p_param);
}

PhysicsDirectSpaceState3D* JoltPhysicsServer3D::space_get_direct_state(RID p_space)
{
	JoltSpace3D* space = space_owner.get_or_null(p_space);
	ERR_FAIL_NULL_V(space, nullptr);
	ERR_FAIL_COND_V_MSG((on_separate_thread && !doing_sync) || space->is_stepping(), nullptr,
		"Space state is inaccessible right now, wait for iteration or physics process "
		"notification.");

	return space->get_direct_state();
}

void JoltPhysicsServer3D::space_set_debug_contacts(RID p_space, int p_max_contacts)
{
#ifdef DEBUG_ENABLED
	JoltSpace3D* space = space_owner.get_or_null(p_space);
	ERR_FAIL_NULL(space);

	space->set_max_debug_contacts(p_max_contacts);
#endif
}

PackedVector3Array JoltPhysicsServer3D::space_get_contacts(RID p_space) const
{
#ifdef DEBUG_ENABLED
	JoltSpace3D* space = space_owner.get_or_null(p_space);
	ERR_FAIL_NULL_V(space, PackedVector3Array());

	return space->get_debug_contacts();
#else
	return PackedVector3Array();
#endif
}

int JoltPhysicsServer3D::space_get_contact_count(RID p_space) const
{
#ifdef DEBUG_ENABLED
	JoltSpace3D* space = space_owner.get_or_null(p_space);
	ERR_FAIL_NULL_V(space, 0);

	return space->get_debug_contact_count();
#else
	return 0;
#endif
}

RID JoltPhysicsServer3D::area_create()
{
	JoltArea3D* area = memnew(JoltArea3D);
	RID rid = area_owner.make_rid(area);
	area->set_rid(rid);
	return rid;
}

void JoltPhysicsServer3D::area_set_space(RID p_area, RID p_space)
{
	JoltArea3D* area = area_owner.get_or_null(p_area);
	ERR_FAIL_NULL(area);

	JoltSpace3D* space = nullptr;

	if (p_space.is_valid()) {
		space = space_owner.get_or_null(p_space);
		ERR_FAIL_NULL(space);
	}

	area->set_space(space);
}

void JoltPhysicsServer3D::soft_body_apply_point_impulse(
	RID p_body, int p_point_index, const Vector3& p_impulse)
{
	JoltSoftBody3D* body = soft_body_owner.get_or_null(p_body);
	ERR_FAIL_NULL(body);

	body->apply_vertex_impulse(p_point_index, p_impulse);
}

void JoltPhysicsServer3D::soft_body_apply_point_force(
	RID p_body, int p_point_index, const Vector3& p_force)
{
	JoltSoftBody3D* body = soft_body_owner.get_or_null(p_body);
	ERR_FAIL_NULL(body);

	body->apply_vertex_force(p_point_index, p_force);
}

void JoltPhysicsServer3D::soft_body_apply_central_impulse(RID p_body, const Vector3& p_impulse)
{
	JoltSoftBody3D* body = soft_body_owner.get_or_null(p_body);
	ERR_FAIL_NULL(body);

	body->apply_central_impulse(p_impulse);
}

void JoltPhysicsServer3D::soft_body_apply_central_force(RID p_body, const Vector3& p_force)
{
	JoltSoftBody3D* body = soft_body_owner.get_or_null(p_body);
	ERR_FAIL_NULL(body);

	body->apply_central_force(p_force);
}

RID JoltPhysicsServer3D::area_get_space(RID p_area) const
{
	const JoltArea3D* area = area_owner.get_or_null(p_area);
	ERR_FAIL_NULL_V(area, RID());

	const JoltSpace3D* space = area->get_space();

	if (space == nullptr) {
		return RID();
	}

	return space->get_rid();
}

void JoltPhysicsServer3D::area_add_shape(
	RID p_area, RID p_shape, const Transform3D& p_transform, bool p_disabled)
{
	JoltArea3D* area = area_owner.get_or_null(p_area);
	ERR_FAIL_NULL(area);

	JoltShape3D* shape = shape_owner.get_or_null(p_shape);
	ERR_FAIL_NULL(shape);

	area->add_shape(shape, p_transform, p_disabled);
}

void JoltPhysicsServer3D::area_set_shape(RID p_area, int p_shape_idx, RID p_shape)
{
	JoltArea3D* area = area_owner.get_or_null(p_area);
	ERR_FAIL_NULL(area);

	JoltShape3D* shape = shape_owner.get_or_null(p_shape);
	ERR_FAIL_NULL(shape);

	area->set_shape(p_shape_idx, shape);
}

RID JoltPhysicsServer3D::area_get_shape(RID p_area, int p_shape_idx) const
{
	const JoltArea3D* area = area_owner.get_or_null(p_area);
	ERR_FAIL_NULL_V(area, RID());

	const JoltShape3D* shape = area->get_shape(p_shape_idx);
	ERR_FAIL_NULL_V(shape, RID());

	return shape->get_rid();
}

void JoltPhysicsServer3D::area_set_shape_transform(
	RID p_area, int p_shape_idx, const Transform3D& p_transform)
{
	JoltArea3D* area = area_owner.get_or_null(p_area);
	ERR_FAIL_NULL(area);

	area->set_shape_transform(p_shape_idx, p_transform);
}

Transform3D JoltPhysicsServer3D::area_get_shape_transform(RID p_area, int p_shape_idx) const
{
	const JoltArea3D* area = area_owner.get_or_null(p_area);
	ERR_FAIL_NULL_V(area, Transform3D());

	return area->get_shape_transform_scaled(p_shape_idx);
}

void JoltPhysicsServer3D::area_remove_shape(RID p_area, int p_shape_idx)
{
	JoltArea3D* area = area_owner.get_or_null(p_area);
	ERR_FAIL_NULL(area);

	area->remove_shape(p_shape_idx);
}

void JoltPhysicsServer3D::area_clear_shapes(RID p_area)
{
	JoltArea3D* area = area_owner.get_or_null(p_area);
	ERR_FAIL_NULL(area);

	area->clear_shapes();
}

void JoltPhysicsServer3D::area_set_shape_disabled(RID p_area, int p_shape_idx, bool p_disabled)
{
	JoltArea3D* area = area_owner.get_or_null(p_area);
	ERR_FAIL_NULL(area);

	area->set_shape_disabled(p_shape_idx, p_disabled);
}

void JoltPhysicsServer3D::area_set_transform(RID p_area, const Transform3D& p_transform)
{
	JoltArea3D* area = area_owner.get_or_null(p_area);
	ERR_FAIL_NULL(area);

	return area->set_transform(p_transform);
}

Transform3D JoltPhysicsServer3D::area_get_transform(RID p_area) const
{
	const JoltArea3D* area = area_owner.get_or_null(p_area);
	ERR_FAIL_NULL_V(area, Transform3D());

	return area->get_transform_scaled();
}

void JoltPhysicsServer3D::area_set_collision_mask(RID p_area, uint32_t p_mask)
{
	JoltArea3D* area = area_owner.get_or_null(p_area);
	ERR_FAIL_NULL(area);

	area->set_collision_mask(p_mask);
}

uint32_t JoltPhysicsServer3D::area_get_collision_mask(RID p_area) const
{
	const JoltArea3D* area = area_owner.get_or_null(p_area);
	ERR_FAIL_NULL_V(area, 0);

	return area->get_collision_mask();
}

void JoltPhysicsServer3D::area_set_collision_layer(RID p_area, uint32_t p_layer)
{
	JoltArea3D* area = area_owner.get_or_null(p_area);
	ERR_FAIL_NULL(area);

	area->set_collision_layer(p_layer);
}

uint32_t JoltPhysicsServer3D::area_get_collision_layer(RID p_area) const
{
	const JoltArea3D* area = area_owner.get_or_null(p_area);
	ERR_FAIL_NULL_V(area, 0);

	return area->get_collision_layer();
}

void JoltPhysicsServer3D::area_set_monitorable(RID p_area, bool p_monitorable)
{
	JoltArea3D* area = area_owner.get_or_null(p_area);
	ERR_FAIL_NULL(area);

	area->set_monitorable(p_monitorable);
}

void JoltPhysicsServer3D::area_set_ray_pickable(RID p_area, bool p_enable)
{
	JoltArea3D* area = area_owner.get_or_null(p_area);
	ERR_FAIL_NULL(area);

	area->set_pickable(p_enable);
}

RID JoltPhysicsServer3D::body_create()
{
	JoltBody3D* body = memnew(JoltBody3D);
	RID rid = body_owner.make_rid(body);
	body->set_rid(rid);
	return rid;
}

void JoltPhysicsServer3D::body_set_space(RID p_body, RID p_space)
{
	JoltBody3D* body = body_owner.get_or_null(p_body);
	ERR_FAIL_NULL(body);

	JoltSpace3D* space = nullptr;

	if (p_space.is_valid()) {
		space = space_owner.get_or_null(p_space);
		ERR_FAIL_NULL(space);
	}

	body->set_space(space);
}

RID JoltPhysicsServer3D::body_get_space(RID p_body) const
{
	const JoltBody3D* body = body_owner.get_or_null(p_body);
	ERR_FAIL_NULL_V(body, RID());

	const JoltSpace3D* space = body->get_space();

	if (space == nullptr) {
		return RID();
	}

	return space->get_rid();
}

void JoltPhysicsServer3D::body_set_mode(RID p_body, PS3DE::BodyMode p_mode)
{
	JoltBody3D* body = body_owner.get_or_null(p_body);
	ERR_FAIL_NULL(body);

	body->set_mode(p_mode);
}

PS3DE::BodyMode JoltPhysicsServer3D::body_get_mode(RID p_body) const
{
	const JoltBody3D* body = body_owner.get_or_null(p_body);
	ERR_FAIL_NULL_V(body, PS3DE::BODY_MODE_STATIC);

	return body->get_mode();
}

void JoltPhysicsServer3D::body_set_transform(RID p_body, const Transform3D& p_transform)
{
	JoltBody3D* body = body_owner.get_or_null(p_body);
	ERR_FAIL_NULL(body);

	body->set_transform(p_transform, true);
}

void JoltPhysicsServer3D::body_add_shape(
	RID p_body, RID p_shape, const Transform3D& p_transform, bool p_disabled)
{
	JoltBody3D* body = body_owner.get_or_null(p_body);
	ERR_FAIL_NULL(body);

	JoltShape3D* shape = shape_owner.get_or_null(p_shape);
	ERR_FAIL_NULL(shape);

	body->add_shape(shape, p_transform, p_disabled);
}

void JoltPhysicsServer3D::body_set_shape(RID p_body, int p_shape_idx, RID p_shape)
{
	JoltBody3D* body = body_owner.get_or_null(p_body);
	ERR_FAIL_NULL(body);

	JoltShape3D* shape = shape_owner.get_or_null(p_shape);
	ERR_FAIL_NULL(shape);

	body->set_shape(p_shape_idx, shape);
}

RID JoltPhysicsServer3D::body_get_shape(RID p_body, int p_shape_idx) const
{
	const JoltBody3D* body = body_owner.get_or_null(p_body);
	ERR_FAIL_NULL_V(body, RID());

	const JoltShape3D* shape = body->get_shape(p_shape_idx);
	ERR_FAIL_NULL_V(shape, RID());

	return shape->get_rid();
}

void JoltPhysicsServer3D::body_set_shape_transform(
	RID p_body, int p_shape_idx, const Transform3D& p_transform)
{
	JoltBody3D* body = body_owner.get_or_null(p_body);
	ERR_FAIL_NULL(body);

	body->set_shape_transform(p_shape_idx, p_transform);
}

Transform3D JoltPhysicsServer3D::body_get_shape_transform(RID p_body, int p_shape_idx) const
{
	const JoltBody3D* body = body_owner.get_or_null(p_body);
	ERR_FAIL_NULL_V(body, Transform3D());

	return body->get_shape_transform_scaled(p_shape_idx);
}

void JoltPhysicsServer3D::body_remove_shape(RID p_body, int p_shape_idx)
{
	JoltBody3D* body = body_owner.get_or_null(p_body);
	ERR_FAIL_NULL(body);

	body->remove_shape(p_shape_idx);
}

void JoltPhysicsServer3D::body_clear_shapes(RID p_body)
{
	JoltBody3D* body = body_owner.get_or_null(p_body);
	ERR_FAIL_NULL(body);

	body->clear_shapes();
}

void JoltPhysicsServer3D::body_set_shape_disabled(RID p_body, int p_shape_idx, bool p_disabled)
{
	JoltBody3D* body = body_owner.get_or_null(p_body);
	ERR_FAIL_NULL(body);

	body->set_shape_disabled(p_shape_idx, p_disabled);
}

void JoltPhysicsServer3D::body_set_enable_continuous_collision_detection(RID p_body, bool p_enable)
{
	JoltBody3D* body = body_owner.get_or_null(p_body);
	ERR_FAIL_NULL(body);

	body->set_ccd_enabled(p_enable);
}

bool JoltPhysicsServer3D::body_is_continuous_collision_detection_enabled(RID p_body) const
{
	const JoltBody3D* body = body_owner.get_or_null(p_body);
	ERR_FAIL_NULL_V(body, false);

	return body->is_ccd_enabled();
}

void JoltPhysicsServer3D::body_set_collision_layer(RID p_body, uint32_t p_layer)
{
	JoltBody3D* body = body_owner.get_or_null(p_body);
	ERR_FAIL_NULL(body);

	body->set_collision_layer(p_layer);
}

uint32_t JoltPhysicsServer3D::body_get_collision_layer(RID p_body) const
{
	const JoltBody3D* body = body_owner.get_or_null(p_body);
	ERR_FAIL_NULL_V(body, 0);

	return body->get_collision_layer();
}

void JoltPhysicsServer3D::body_set_collision_mask(RID p_body, uint32_t p_mask)
{
	JoltBody3D* body = body_owner.get_or_null(p_body);
	ERR_FAIL_NULL(body);

	body->set_collision_mask(p_mask);
}

uint32_t JoltPhysicsServer3D::body_get_collision_mask(RID p_body) const
{
	const JoltBody3D* body = body_owner.get_or_null(p_body);
	ERR_FAIL_NULL_V(body, 0);

	return body->get_collision_mask();
}

void JoltPhysicsServer3D::body_set_collision_priority(RID p_body, real_t p_priority)
{
	JoltBody3D* body = body_owner.get_or_null(p_body);
	ERR_FAIL_NULL(body);

	body->set_collision_priority((float)p_priority);
}

real_t JoltPhysicsServer3D::body_get_collision_priority(RID p_body) const
{
	const JoltBody3D* body = body_owner.get_or_null(p_body);
	ERR_FAIL_NULL_V(body, 0.0);

	return (real_t)body->get_collision_priority();
}

void JoltPhysicsServer3D::body_set_user_flags(RID p_body, uint32_t p_flags)
{
	WARN_PRINT("Body user flags are not supported. Any such value will be ignored.");
}

uint32_t JoltPhysicsServer3D::body_get_user_flags(RID p_body) const { return 0; }

void JoltPhysicsServer3D::body_reset_mass_properties(RID p_body)
{
	JoltBody3D* body = body_owner.get_or_null(p_body);
	ERR_FAIL_NULL(body);

	body->reset_mass_properties();
}

void JoltPhysicsServer3D::body_apply_central_impulse(RID p_body, const Vector3& p_impulse)
{
	JoltBody3D* body = body_owner.get_or_null(p_body);
	ERR_FAIL_NULL(body);

	return body->apply_central_impulse(p_impulse);
}

void JoltPhysicsServer3D::body_apply_impulse(
	RID p_body, const Vector3& p_impulse, const Vector3& p_position)
{
	JoltBody3D* body = body_owner.get_or_null(p_body);
	ERR_FAIL_NULL(body);

	return body->apply_impulse(p_impulse, p_position);
}

void JoltPhysicsServer3D::body_apply_torque_impulse(RID p_body, const Vector3& p_impulse)
{
	JoltBody3D* body = body_owner.get_or_null(p_body);
	ERR_FAIL_NULL(body);

	return body->apply_torque_impulse(p_impulse);
}

void JoltPhysicsServer3D::body_apply_central_force(RID p_body, const Vector3& p_force)
{
	JoltBody3D* body = body_owner.get_or_null(p_body);
	ERR_FAIL_NULL(body);

	return body->apply_central_force(p_force);
}

void JoltPhysicsServer3D::body_apply_force(
	RID p_body, const Vector3& p_force, const Vector3& p_position)
{
	JoltBody3D* body = body_owner.get_or_null(p_body);
	ERR_FAIL_NULL(body);

	return body->apply_force(p_force, p_position);
}

void JoltPhysicsServer3D::body_apply_torque(RID p_body, const Vector3& p_torque)
{
	JoltBody3D* body = body_owner.get_or_null(p_body);
	ERR_FAIL_NULL(body);

	return body->apply_torque(p_torque);
}

void JoltPhysicsServer3D::body_add_constant_central_force(RID p_body, const Vector3& p_force)
{
	JoltBody3D* body = body_owner.get_or_null(p_body);
	ERR_FAIL_NULL(body);

	body->add_constant_central_force(p_force);
}

void JoltPhysicsServer3D::body_add_constant_force(
	RID p_body, const Vector3& p_force, const Vector3& p_position)
{
	JoltBody3D* body = body_owner.get_or_null(p_body);
	ERR_FAIL_NULL(body);

	body->add_constant_force(p_force, p_position);
}

void JoltPhysicsServer3D::body_add_constant_torque(RID p_body, const Vector3& p_torque)
{
	JoltBody3D* body = body_owner.get_or_null(p_body);
	ERR_FAIL_NULL(body);

	body->add_constant_torque(p_torque);
}

void JoltPhysicsServer3D::body_set_constant_force(RID p_body, const Vector3& p_force)
{
	JoltBody3D* body = body_owner.get_or_null(p_body);
	ERR_FAIL_NULL(body);

	body->set_constant_force(p_force);
}

Vector3 JoltPhysicsServer3D::body_get_constant_force(RID p_body) const
{
	const JoltBody3D* body = body_owner.get_or_null(p_body);
	ERR_FAIL_NULL_V(body, Vector3());

	return body->get_constant_force();
}

void JoltPhysicsServer3D::body_set_constant_torque(RID p_body, const Vector3& p_torque)
{
	JoltBody3D* body = body_owner.get_or_null(p_body);
	ERR_FAIL_NULL(body);

	body->set_constant_torque(p_torque);
}

Vector3 JoltPhysicsServer3D::body_get_constant_torque(RID p_body) const
{
	const JoltBody3D* body = body_owner.get_or_null(p_body);
	ERR_FAIL_NULL_V(body, Vector3());

	return body->get_constant_torque();
}

void JoltPhysicsServer3D::body_set_axis_velocity(RID p_body, const Vector3& p_axis_velocity)
{
	JoltBody3D* body = body_owner.get_or_null(p_body);
	ERR_FAIL_NULL(body);

	body->set_axis_velocity(p_axis_velocity);
}

void JoltPhysicsServer3D::body_set_axis_lock(RID p_body, PS3DE::BodyAxis p_axis, bool p_lock)
{
	JoltBody3D* body = body_owner.get_or_null(p_body);
	ERR_FAIL_NULL(body);

	body->set_axis_lock(p_axis, p_lock);
}

bool JoltPhysicsServer3D::body_is_axis_locked(RID p_body, PS3DE::BodyAxis p_axis) const
{
	const JoltBody3D* body = body_owner.get_or_null(p_body);
	ERR_FAIL_NULL_V(body, false);

	return body->is_axis_locked(p_axis);
}

void JoltPhysicsServer3D::body_add_collision_exception(RID p_body, RID p_excepted_body)
{
	JoltBody3D* body = body_owner.get_or_null(p_body);
	ERR_FAIL_NULL(body);

	body->add_collision_exception(p_excepted_body);
}

void JoltPhysicsServer3D::body_remove_collision_exception(RID p_body, RID p_excepted_body)
{
	JoltBody3D* body = body_owner.get_or_null(p_body);
	ERR_FAIL_NULL(body);

	body->remove_collision_exception(p_excepted_body);
}

void JoltPhysicsServer3D::body_get_collision_exceptions(RID p_body, List<RID>* p_exceptions)
{
	const JoltBody3D* body = body_owner.get_or_null(p_body);
	ERR_FAIL_NULL(body);

	for (const RID& exception : body->get_collision_exceptions()) {
		p_exceptions->push_back(exception);
	}
}

void JoltPhysicsServer3D::body_set_max_contacts_reported(RID p_body, int p_amount)
{
	JoltBody3D* body = body_owner.get_or_null(p_body);
	ERR_FAIL_NULL(body);

	return body->set_max_contacts_reported(p_amount);
}

int JoltPhysicsServer3D::body_get_max_contacts_reported(RID p_body) const
{
	const JoltBody3D* body = body_owner.get_or_null(p_body);
	ERR_FAIL_NULL_V(body, 0);

	return body->get_max_contacts_reported();
}

void JoltPhysicsServer3D::body_set_contacts_reported_depth_threshold(RID p_body, real_t p_threshold)
{
	WARN_PRINT(
		"Per-body contact depth threshold is not supported. Any such value will be ignored.");
}

real_t JoltPhysicsServer3D::body_get_contacts_reported_depth_threshold(RID p_body) const
{
	return 0.0;
}

void JoltPhysicsServer3D::body_set_omit_force_integration(RID p_body, bool p_enable)
{
	JoltBody3D* body = body_owner.get_or_null(p_body);
	ERR_FAIL_NULL(body);

	body->set_custom_integrator(p_enable);
}

bool JoltPhysicsServer3D::body_is_omitting_force_integration(RID p_body) const
{
	JoltBody3D* body = body_owner.get_or_null(p_body);
	ERR_FAIL_NULL_V(body, false);

	return body->has_custom_integrator();
}

void JoltPhysicsServer3D::body_set_ray_pickable(RID p_body, bool p_enable)
{
	JoltBody3D* body = body_owner.get_or_null(p_body);
	ERR_FAIL_NULL(body);

	body->set_pickable(p_enable);
}

bool JoltPhysicsServer3D::body_test_motion(
	RID p_body, const PS3DT::MotionParameters& p_parameters, PS3DT::MotionResult* r_result)
{
	JoltBody3D* body = body_owner.get_or_null(p_body);
	ERR_FAIL_NULL_V(body, false);

	JoltSpace3D* space = body->get_space();
	ERR_FAIL_NULL_V(space, false);

	return space->get_direct_state()->body_test_motion(*body, p_parameters, r_result);
}

PhysicsDirectBodyState3D* JoltPhysicsServer3D::body_get_direct_state(RID p_body)
{
	ERR_FAIL_COND_V_MSG((on_separate_thread && !doing_sync), nullptr,
		"Body state is inaccessible right now, wait for iteration or physics process "
		"notification.");

	JoltBody3D* body = body_owner.get_or_null(p_body);
	if (unlikely(body == nullptr || body->get_space() == nullptr)) {
		return nullptr;
	}

	ERR_FAIL_COND_V_MSG(body->get_space()->is_stepping(), nullptr,
		"Body state is inaccessible right now, wait for iteration or physics process "
		"notification.");

	return body->get_direct_state();
}

RID JoltPhysicsServer3D::soft_body_create()
{
	JoltSoftBody3D* body = memnew(JoltSoftBody3D);
	RID rid = soft_body_owner.make_rid(body);
	body->set_rid(rid);
	return rid;
}

void JoltPhysicsServer3D::soft_body_update_rendering_server(
	RID p_body, PhysicsServer3DRenderingServerHandler* rp_rendering_server_handler)
{
	JoltSoftBody3D* body = soft_body_owner.get_or_null(p_body);
	ERR_FAIL_NULL(body);
	return body->update_rendering_server(rp_rendering_server_handler);
}

void JoltPhysicsServer3D::soft_body_set_space(RID p_body, RID p_space)
{
	JoltSoftBody3D* body = soft_body_owner.get_or_null(p_body);
	ERR_FAIL_NULL(body);

	JoltSpace3D* space = nullptr;

	if (p_space.is_valid()) {
		space = space_owner.get_or_null(p_space);
		ERR_FAIL_NULL(space);
	}

	body->set_space(space);
}

RID JoltPhysicsServer3D::soft_body_get_space(RID p_body) const
{
	const JoltSoftBody3D* body = soft_body_owner.get_or_null(p_body);
	ERR_FAIL_NULL_V(body, RID());

	const JoltSpace3D* space = body->get_space();

	if (space == nullptr) {
		return RID();
	}

	return space->get_rid();
}

void JoltPhysicsServer3D::soft_body_set_mesh(RID p_body, RID p_mesh)
{
	JoltSoftBody3D* body = soft_body_owner.get_or_null(p_body);
	ERR_FAIL_NULL(body);

	body->set_mesh(p_mesh);
}

AABB JoltPhysicsServer3D::soft_body_get_bounds(RID p_body) const
{
	const JoltSoftBody3D* body = soft_body_owner.get_or_null(p_body);
	ERR_FAIL_NULL_V(body, AABB());

	return body->get_bounds();
}

void JoltPhysicsServer3D::soft_body_set_collision_layer(RID p_body, uint32_t p_layer)
{
	JoltSoftBody3D* body = soft_body_owner.get_or_null(p_body);
	ERR_FAIL_NULL(body);

	body->set_collision_layer(p_layer);
}

uint32_t JoltPhysicsServer3D::soft_body_get_collision_layer(RID p_body) const
{
	const JoltSoftBody3D* body = soft_body_owner.get_or_null(p_body);
	ERR_FAIL_NULL_V(body, 0);

	return body->get_collision_layer();
}

void JoltPhysicsServer3D::soft_body_set_collision_mask(RID p_body, uint32_t p_mask)
{
	JoltSoftBody3D* body = soft_body_owner.get_or_null(p_body);
	ERR_FAIL_NULL(body);

	body->set_collision_mask(p_mask);
}

uint32_t JoltPhysicsServer3D::soft_body_get_collision_mask(RID p_body) const
{
	const JoltSoftBody3D* body = soft_body_owner.get_or_null(p_body);
	ERR_FAIL_NULL_V(body, 0);

	return body->get_collision_mask();
}

void JoltPhysicsServer3D::soft_body_add_collision_exception(RID p_body, RID p_excepted_body)
{
	JoltSoftBody3D* body = soft_body_owner.get_or_null(p_body);
	ERR_FAIL_NULL(body);

	body->add_collision_exception(p_excepted_body);
}

void JoltPhysicsServer3D::soft_body_remove_collision_exception(RID p_body, RID p_excepted_body)
{
	JoltSoftBody3D* body = soft_body_owner.get_or_null(p_body);
	ERR_FAIL_NULL(body);

	body->remove_collision_exception(p_excepted_body);
}

void JoltPhysicsServer3D::soft_body_set_transform(RID p_body, const Transform3D& p_transform)
{
	JoltSoftBody3D* body = soft_body_owner.get_or_null(p_body);
	ERR_FAIL_NULL(body);

	return body->set_transform(p_transform);
}

void JoltPhysicsServer3D::soft_body_set_ray_pickable(RID p_body, bool p_enable)
{
	JoltSoftBody3D* body = soft_body_owner.get_or_null(p_body);
	ERR_FAIL_NULL(body);

	return body->set_pickable(p_enable);
}

void JoltPhysicsServer3D::soft_body_set_simulation_precision(RID p_body, int p_precision)
{
	JoltSoftBody3D* body = soft_body_owner.get_or_null(p_body);
	ERR_FAIL_NULL(body);

	return body->set_simulation_precision(p_precision);
}

int JoltPhysicsServer3D::soft_body_get_simulation_precision(RID p_body) const
{
	JoltSoftBody3D* body = soft_body_owner.get_or_null(p_body);
	ERR_FAIL_NULL_V(body, 0);

	return body->get_simulation_precision();
}

void JoltPhysicsServer3D::soft_body_set_total_mass(RID p_body, real_t p_total_mass)
{
	JoltSoftBody3D* body = soft_body_owner.get_or_null(p_body);
	ERR_FAIL_NULL(body);

	return body->set_mass((float)p_total_mass);
}

real_t JoltPhysicsServer3D::soft_body_get_total_mass(RID p_body) const
{
	JoltSoftBody3D* body = soft_body_owner.get_or_null(p_body);
	ERR_FAIL_NULL_V(body, 0.0);

	return (real_t)body->get_mass();
}

void JoltPhysicsServer3D::soft_body_set_linear_stiffness(RID p_body, real_t p_coefficient)
{
	JoltSoftBody3D* body = soft_body_owner.get_or_null(p_body);
	ERR_FAIL_NULL(body);

	return body->set_stiffness_coefficient((float)p_coefficient);
}

real_t JoltPhysicsServer3D::soft_body_get_linear_stiffness(RID p_body) const
{
	JoltSoftBody3D* body = soft_body_owner.get_or_null(p_body);
	ERR_FAIL_NULL_V(body, 0.0);

	return (real_t)body->get_stiffness_coefficient();
}

void JoltPhysicsServer3D::soft_body_set_shrinking_factor(RID p_body, real_t p_shrinking_factor)
{
	JoltSoftBody3D* body = soft_body_owner.get_or_null(p_body);
	ERR_FAIL_NULL(body);

	return body->set_shrinking_factor((float)p_shrinking_factor);
}

real_t JoltPhysicsServer3D::soft_body_get_shrinking_factor(RID p_body) const
{
	JoltSoftBody3D* body = soft_body_owner.get_or_null(p_body);
	ERR_FAIL_NULL_V(body, 0.0);

	return (real_t)body->get_shrinking_factor();
}

void JoltPhysicsServer3D::soft_body_set_pressure_coefficient(RID p_body, real_t p_coefficient)
{
	JoltSoftBody3D* body = soft_body_owner.get_or_null(p_body);
	ERR_FAIL_NULL(body);

	return body->set_pressure((float)p_coefficient);
}

real_t JoltPhysicsServer3D::soft_body_get_pressure_coefficient(RID p_body) const
{
	JoltSoftBody3D* body = soft_body_owner.get_or_null(p_body);
	ERR_FAIL_NULL_V(body, 0.0);

	return (real_t)body->get_pressure();
}

void JoltPhysicsServer3D::soft_body_set_damping_coefficient(RID p_body, real_t p_coefficient)
{
	JoltSoftBody3D* body = soft_body_owner.get_or_null(p_body);
	ERR_FAIL_NULL(body);

	return body->set_linear_damping((float)p_coefficient);
}

real_t JoltPhysicsServer3D::soft_body_get_damping_coefficient(RID p_body) const
{
	JoltSoftBody3D* body = soft_body_owner.get_or_null(p_body);
	ERR_FAIL_NULL_V(body, 0.0);

	return (real_t)body->get_linear_damping();
}

void JoltPhysicsServer3D::soft_body_set_drag_coefficient(RID p_body, real_t p_coefficient)
{
	JoltSoftBody3D* body = soft_body_owner.get_or_null(p_body);
	ERR_FAIL_NULL(body);

	return body->set_drag((float)p_coefficient);
}

real_t JoltPhysicsServer3D::soft_body_get_drag_coefficient(RID p_body) const
{
	JoltSoftBody3D* body = soft_body_owner.get_or_null(p_body);
	ERR_FAIL_NULL_V(body, 0.0);

	return (real_t)body->get_drag();
}

void JoltPhysicsServer3D::soft_body_move_point(
	RID p_body, int p_point_index, const Vector3& p_global_position)
{
	JoltSoftBody3D* body = soft_body_owner.get_or_null(p_body);
	ERR_FAIL_NULL(body);

	body->set_vertex_position(p_point_index, p_global_position);
}

Vector3 JoltPhysicsServer3D::soft_body_get_point_global_position(
	RID p_body, int p_point_index) const
{
	JoltSoftBody3D* body = soft_body_owner.get_or_null(p_body);
	ERR_FAIL_NULL_V(body, Vector3());

	return body->get_vertex_position(p_point_index);
}

void JoltPhysicsServer3D::soft_body_remove_all_pinned_points(RID p_body)
{
	JoltSoftBody3D* body = soft_body_owner.get_or_null(p_body);
	ERR_FAIL_NULL(body);

	body->unpin_all_vertices();
}

void JoltPhysicsServer3D::soft_body_pin_point(RID p_body, int p_point_index, bool p_pin)
{
	JoltSoftBody3D* body = soft_body_owner.get_or_null(p_body);
	ERR_FAIL_NULL(body);

	if (p_pin) {
		body->pin_vertex(p_point_index);
	}
	else {
		body->unpin_vertex(p_point_index);
	}
}

bool JoltPhysicsServer3D::soft_body_is_point_pinned(RID p_body, int p_point_index) const
{
	JoltSoftBody3D* body = soft_body_owner.get_or_null(p_body);
	ERR_FAIL_NULL_V(body, false);

	return body->is_vertex_pinned(p_point_index);
}


void JoltPhysicsServer3D::free_rid(RID p_rid)
{
	if (JoltShape3D* shape = shape_owner.get_or_null(p_rid)) {
		free_shape(shape);
	}
	else if (JoltBody3D* body = body_owner.get_or_null(p_rid)) {
		free_body(body);
	}
	else if (JoltJoint3D* joint = joint_owner.get_or_null(p_rid)) {
		free_joint(joint);
	}
	else if (JoltArea3D* area = area_owner.get_or_null(p_rid)) {
		free_area(area);
	}
	else if (JoltSoftBody3D* soft_body = soft_body_owner.get_or_null(p_rid)) {
		free_soft_body(soft_body);
	}
	else if (JoltSpace3D* space = space_owner.get_or_null(p_rid)) {
		free_space(space);
	}
	else {
		ERR_FAIL_MSG("Failed to free RID: The specified RID has no owner.");
	}
}

void JoltPhysicsServer3D::set_active(bool p_active) { active = p_active; }

void JoltPhysicsServer3D::init()
{
	job_system = new JoltJobSystem();
	temp_allocator = new JoltTempAllocator();
}

void JoltPhysicsServer3D::finish()
{
	if (temp_allocator != nullptr) {
		delete temp_allocator;
		temp_allocator = nullptr;
	}

	if (job_system != nullptr) {
		delete job_system;
		job_system = nullptr;
	}
}

void JoltPhysicsServer3D::step(real_t p_step)
{
	if (!active) {
		return;
	}

	for (JoltSpace3D* active_space : active_spaces) {
		job_system->pre_step();

		active_space->step((float)p_step);

		job_system->post_step();
	}
}

void JoltPhysicsServer3D::sync() { doing_sync = true; }

void JoltPhysicsServer3D::end_sync() { doing_sync = false; }

void JoltPhysicsServer3D::flush_queries()
{
	if (!active) {
		return;
	}

	flushing_queries = true;

	for (JoltSpace3D* space : active_spaces) {
		space->call_queries();
	}

	flushing_queries = false;

#ifdef DEBUG_ENABLED
	job_system->flush_timings();
#endif
}

bool JoltPhysicsServer3D::is_flushing_queries() const { return flushing_queries; }

int JoltPhysicsServer3D::get_process_info(PS3DE::ProcessInfo p_process_info) { return 0; }

void JoltPhysicsServer3D::free_space(JoltSpace3D* p_space)
{
	ERR_FAIL_NULL(p_space);

	free_area(p_space->get_default_area());
	space_set_active(p_space->get_rid(), false);
	space_owner.free(p_space->get_rid());
	memdelete(p_space);
}

void JoltPhysicsServer3D::free_area(JoltArea3D* p_area)
{
	ERR_FAIL_NULL(p_area);

	p_area->set_space(nullptr);
	area_owner.free(p_area->get_rid());
	memdelete(p_area);
}

void JoltPhysicsServer3D::free_body(JoltBody3D* p_body)
{
	ERR_FAIL_NULL(p_body);

	p_body->set_space(nullptr);
	body_owner.free(p_body->get_rid());
	memdelete(p_body);
}

void JoltPhysicsServer3D::free_soft_body(JoltSoftBody3D* p_body)
{
	ERR_FAIL_NULL(p_body);

	p_body->set_space(nullptr);
	soft_body_owner.free(p_body->get_rid());
	memdelete(p_body);
}

void JoltPhysicsServer3D::free_shape(JoltShape3D* p_shape)
{
	ERR_FAIL_NULL(p_shape);

	s_jolt_shapes_3d.erase(p_shape->get_rid());
	p_shape->remove_self();
	shape_owner.free(p_shape->get_rid());
	memdelete(p_shape);
}

#ifdef DEBUG_ENABLED

void JoltPhysicsServer3D::dump_debug_snapshots(const String& p_dir)
{
	for (JoltSpace3D* space : active_spaces) {
		space->dump_debug_snapshot(p_dir);
	}
}

void JoltPhysicsServer3D::space_dump_debug_snapshot(RID p_space, const String& p_dir)
{
	JoltSpace3D* space = space_owner.get_or_null(p_space);
	ERR_FAIL_NULL(space);

	space->dump_debug_snapshot(p_dir);
}

#endif

int JoltPhysicsServer3D::area_get_shape_count(RID p_area) const
{
	const JoltArea3D* area = area_owner.get_or_null(p_area);
	ERR_FAIL_NULL_V(area, 0);
	return area->get_shape_count();
}

int JoltPhysicsServer3D::body_get_shape_count(RID p_body) const
{
	const JoltBody3D* body = body_owner.get_or_null(p_body);
	ERR_FAIL_NULL_V(body, 0);
	return body->get_shape_count();
}

void JoltPhysicsServer3D::soft_body_get_collision_exceptions(RID p_body, List<RID>* p_exceptions) {}

#include "servers/display/display_server.hh"

#include "servers/display/display_server.hh"

void uninitialize_jolt_physics_module(ModuleInitializationLevel p_level)
{
	if (p_level != MODULE_INITIALIZATION_LEVEL_SERVERS) {
		return;
	}

	if (PhysicsServer3D::is_initialized()) {
		PhysicsServer3D::finalize();
	}
	jolt_deinitialize();
}

void initialize_jolt_physics_module(ModuleInitializationLevel p_level) {}

#include "servers/display/display_server.hh"

#include <Jolt/Jolt.h>

#include <Jolt/Core/Factory.h>
#include <Jolt/RegisterTypes.h>

#include <cstdarg>

// ---------------------------------------------------------------------------
// JoltMath, JoltGroupFilter & JoltObject3D
// ---------------------------------------------------------------------------

void JoltMath::decompose(Basis &p_basis, Vector3 &r_scale) {
	Vector3 x = p_basis.get_column(Vector3::AXIS_X);
	Vector3 y = p_basis.get_column(Vector3::AXIS_Y);
	Vector3 z = p_basis.get_column(Vector3::AXIS_Z);

	const real_t x_dot_x = x.dot(x);
	y -= x * (y.dot(x) / x_dot_x);
	z -= x * (z.dot(x) / x_dot_x);
	const real_t y_dot_y = y.dot(y);
	z -= y * (z.dot(y) / y_dot_y);
	const real_t z_dot_z = z.dot(z);

	const real_t det = x.cross(y).dot(z);

	r_scale = SIGN(det) * Vector3(Math::sqrt(x_dot_x), Math::sqrt(y_dot_y), Math::sqrt(z_dot_z));

	p_basis.set_column(Vector3::AXIS_X, x / r_scale.x);
	p_basis.set_column(Vector3::AXIS_Y, y / r_scale.y);
	p_basis.set_column(Vector3::AXIS_Z, z / r_scale.z);
}

void *jolt_alloc(size_t p_size) {
	return Memory::alloc_static(p_size);
}

void *jolt_realloc(void *p_mem, size_t p_old_size, size_t p_new_size) {
	return Memory::realloc_static(p_mem, p_new_size);
}

void jolt_free(void *p_mem) {
	if (unlikely(p_mem == nullptr)) {
		return;
	}
	Memory::free_static(p_mem);
}

void *jolt_aligned_alloc(size_t p_size, size_t p_alignment) {
	return Memory::alloc_aligned_static(p_size, p_alignment);
}

void jolt_aligned_free(void *p_mem) {
	if (unlikely(p_mem == nullptr)) {
		return;
	}
	Memory::free_aligned_static(p_mem);
}

#ifdef JPH_ENABLE_ASSERTS

void jolt_trace(const char *p_format, ...) {
	va_list args;
	va_start(args, p_format);
	char buffer[1024] = { '\0' };
	vsnprintf(buffer, sizeof(buffer), p_format, args);
	va_end(args);
	print_verbose(buffer);
}

bool jolt_assert(const char *p_expr, const char *p_msg, const char *p_file, uint32_t p_line) {
	ERR_PRINT(vformat("Jolt Physics assertion '%s' failed with message '%s' at '%s:%d'", p_expr, p_msg != nullptr ? p_msg : "", p_file, p_line));
	return false;
}

#endif

static bool jolt_initialized = false;

bool jolt_is_initialized() {
	return jolt_initialized;
}

void jolt_initialize() {
	if (jolt_initialized) {
		return;
	}

	JPH::Allocate = &jolt_alloc;
	JPH::Reallocate = &jolt_realloc;
	JPH::Free = &jolt_free;
	JPH::AlignedAllocate = &jolt_aligned_alloc;
	JPH::AlignedFree = &jolt_aligned_free;

#ifdef JPH_ENABLE_ASSERTS
	JPH::Trace = &jolt_trace;
	JPH::AssertFailed = &jolt_assert;
#endif

	JPH::Factory::sInstance = new JPH::Factory();

	JPH::RegisterTypes();

	JoltCustomConvexShape::register_type();
	JoltCustomDecoratedShape::register_types();

	JoltGroupFilter::instance = new JoltGroupFilter();
	JoltGroupFilter::instance->SetEmbedded();

	jolt_initialized = true;
}

void jolt_deinitialize() {
	if (!jolt_initialized) {
		return;
	}

	if (JoltGroupFilter::instance != nullptr) {
		delete JoltGroupFilter::instance;
		JoltGroupFilter::instance = nullptr;
	}

	JPH::UnregisterTypes();

	if (JPH::Factory::sInstance != nullptr) {
		delete JPH::Factory::sInstance;
		JPH::Factory::sInstance = nullptr;
	}

	jolt_initialized = false;
}

#include "servers/display/display_server.hh"

#include "servers/display/display_server.hh"
#include "servers/display/display_server.hh"

// must stay last
#include <Jolt/Jolt.h>
#include <Jolt/Physics/Collision/Shape/EmptyShape.h>
#include <Jolt/Physics/Collision/Shape/MutableCompoundShape.h>
#include <Jolt/Physics/Collision/Shape/StaticCompoundShape.h>
#include <Jolt/Physics/SoftBody/SoftBodyMotionProperties.h>

// JoltGroupFilter

bool JoltGroupFilter::CanCollide(const JPH::CollisionGroup &p_group1, const JPH::CollisionGroup &p_group2) const {
	const JoltObject3D *object1 = decode_object(p_group1.GetGroupID(), p_group1.GetSubGroupID());
	const JoltObject3D *object2 = decode_object(p_group2.GetGroupID(), p_group2.GetSubGroupID());
	return object1->can_interact_with(*object2);
}

void JoltGroupFilter::encode_object(const JoltObject3D *p_object, JPH::CollisionGroup::GroupID &r_group_id, JPH::CollisionGroup::SubGroupID &r_sub_group_id) {
	const uint64_t address = reinterpret_cast<uint64_t>(p_object);
	r_group_id = JPH::CollisionGroup::GroupID(address >> 32U);
	r_sub_group_id = JPH::CollisionGroup::SubGroupID(address & 0xFFFFFFFFULL);
}

const JoltObject3D *JoltGroupFilter::decode_object(JPH::CollisionGroup::GroupID p_group_id, JPH::CollisionGroup::SubGroupID p_sub_group_id) {
	const uint64_t upper_bits = (uint64_t)p_group_id << 32U;
	const uint64_t lower_bits = (uint64_t)p_sub_group_id;
	const uint64_t address = uint64_t(upper_bits | lower_bits);
	return reinterpret_cast<const JoltObject3D *>(address);
}

static_assert(sizeof(JoltObject3D *) <= 8, "Pointer size greater than expected.");
static_assert(sizeof(JPH::CollisionGroup::GroupID) == 4, "Size of Jolt's collision group ID has changed.");
static_assert(sizeof(JPH::CollisionGroup::SubGroupID) == 4, "Size of Jolt's collision sub-group ID has changed.");

// JoltObject3D

void JoltObject3D::_remove_from_space() {
	if (!in_space()) {
		return;
	}

	space->remove_object(jolt_body->GetID());
	jolt_body = nullptr;
}

void JoltObject3D::_reset_space() {
	ERR_FAIL_NULL(space);

	_space_changing();
	_remove_from_space();
	_add_to_space();
	_space_changed();
}

void JoltObject3D::_update_object_layer() {
	if (!in_space()) {
		return;
	}

	space->get_body_iface().SetObjectLayer(jolt_body->GetID(), _get_object_layer());
}

void JoltObject3D::_collision_layer_changed() {
	_update_object_layer();
}

void JoltObject3D::_collision_mask_changed() {
	_update_object_layer();
}

bool JoltObject3D::_is_big() const {
	return get_aabb().get_longest_axis_size() >= 1000.0f;
}

void JoltObject3D::_enqueue_shapes_changed() {
	if (space != nullptr) {
		space->enqueue_shapes_changed(&shapes_changed_element);
	}
}

void JoltObject3D::_dequeue_shapes_changed() {
	if (space != nullptr) {
		space->dequeue_shapes_changed(&shapes_changed_element);
	}
}

void JoltObject3D::_enqueue_needs_optimization() {
	if (space != nullptr) {
		space->enqueue_needs_optimization(&needs_optimization_element);
	}
}

void JoltObject3D::_dequeue_needs_optimization() {
	if (space != nullptr) {
		space->dequeue_needs_optimization(&needs_optimization_element);
	}
}

void JoltObject3D::_shapes_changed() {
	commit_shapes(false);
}

JPH::BroadPhaseLayer JoltObject3D::_get_broad_phase_layer() const {
	switch (object_type) {
		case OBJECT_TYPE_BODY: return as_body()->_get_broad_phase_layer();
		case OBJECT_TYPE_AREA: return as_area()->_get_broad_phase_layer();
		case OBJECT_TYPE_SOFT_BODY: return as_soft_body()->_get_broad_phase_layer();
		default: ERR_FAIL_V(JoltBroadPhaseLayer::BODY_STATIC);
	}
}

JPH::ObjectLayer JoltObject3D::_get_object_layer() const {
	switch (object_type) {
		case OBJECT_TYPE_BODY: return as_body()->_get_object_layer();
		case OBJECT_TYPE_AREA: return as_area()->_get_object_layer();
		case OBJECT_TYPE_SOFT_BODY: return as_soft_body()->_get_object_layer();
		default: ERR_FAIL_V(0);
	}
}

JPH::EMotionType JoltObject3D::_get_motion_type() const {
	switch (object_type) {
		case OBJECT_TYPE_BODY: return as_body()->_get_motion_type();
		case OBJECT_TYPE_AREA: return as_area()->_get_motion_type();
		default: return JPH::EMotionType::Dynamic;
	}
}

void JoltObject3D::_add_to_space() {
	switch (object_type) {
		case OBJECT_TYPE_BODY: as_body()->_add_to_space(); break;
		case OBJECT_TYPE_AREA: as_area()->_add_to_space(); break;
		case OBJECT_TYPE_SOFT_BODY: as_soft_body()->_add_to_space(); break;
		default: break;
	}
}

void JoltObject3D::_base_shapes_committed() {
	_update_object_layer();
}

void JoltObject3D::_shapes_committed() {
	if (object_type == OBJECT_TYPE_BODY) {
		as_body()->_shapes_committed();
	} else {
		_base_shapes_committed();
	}
}

void JoltObject3D::_base_space_changing() {
	if (is_shaped()) {
		_dequeue_shapes_changed();
		_dequeue_needs_optimization();

		previous_jolt_shape = nullptr;

		if (in_space()) {
			jolt_settings = new JPH::BodyCreationSettings(jolt_body->GetBodyCreationSettings());
		}
	}
}

void JoltObject3D::_space_changing() {
	switch (object_type) {
		case OBJECT_TYPE_BODY: as_body()->_space_changing(); break;
		case OBJECT_TYPE_AREA: as_area()->_space_changing(); break;
		case OBJECT_TYPE_SOFT_BODY: as_soft_body()->_space_changing(); break;
		default: _base_space_changing(); break;
	}
}

void JoltObject3D::_space_changed() {
	switch (object_type) {
		case OBJECT_TYPE_BODY: as_body()->_space_changed(); break;
		case OBJECT_TYPE_AREA: as_area()->_space_changed(); break;
		case OBJECT_TYPE_SOFT_BODY: as_soft_body()->_space_changed(); break;
		default: break;
	}
}

Vector3 JoltObject3D::get_velocity_at_position(const Vector3 &p_position) const {
	switch (object_type) {
		case OBJECT_TYPE_BODY: return as_body()->get_velocity_at_position(p_position);
		case OBJECT_TYPE_AREA: return as_area()->get_velocity_at_position(p_position);
		case OBJECT_TYPE_SOFT_BODY: return as_soft_body()->get_velocity_at_position(p_position);
		default: return Vector3();
	}
}

bool JoltObject3D::can_interact_with(const JoltBody3D &p_other) const {
	switch (object_type) {
		case OBJECT_TYPE_BODY: return as_body()->can_interact_with(p_other);
		case OBJECT_TYPE_AREA: return as_area()->can_interact_with(p_other);
		case OBJECT_TYPE_SOFT_BODY: return as_soft_body()->can_interact_with(p_other);
		default: return false;
	}
}

bool JoltObject3D::can_interact_with(const JoltSoftBody3D &p_other) const {
	switch (object_type) {
		case OBJECT_TYPE_BODY: return as_body()->can_interact_with(p_other);
		case OBJECT_TYPE_AREA: return as_area()->can_interact_with(p_other);
		case OBJECT_TYPE_SOFT_BODY: return as_soft_body()->can_interact_with(p_other);
		default: return false;
	}
}

bool JoltObject3D::can_interact_with(const JoltArea3D &p_other) const {
	switch (object_type) {
		case OBJECT_TYPE_BODY: return as_body()->can_interact_with(p_other);
		case OBJECT_TYPE_AREA: return as_area()->can_interact_with(p_other);
		case OBJECT_TYPE_SOFT_BODY: return as_soft_body()->can_interact_with(p_other);
		default: return false;
	}
}

bool JoltObject3D::reports_contacts() const {
	return object_type == OBJECT_TYPE_BODY ? as_body()->reports_contacts() : false;
}

void JoltObject3D::pre_step(float p_step) {
	if (object_type == OBJECT_TYPE_BODY) {
		as_body()->pre_step(p_step);
	} else if (object_type == OBJECT_TYPE_SOFT_BODY) {
		as_soft_body()->pre_step(p_step);
	}
}

bool JoltObject3D::has_custom_center_of_mass() const {
	return object_type == OBJECT_TYPE_BODY ? as_body()->has_custom_center_of_mass() : false;
}

Vector3 JoltObject3D::get_center_of_mass_custom() const {
	return object_type == OBJECT_TYPE_BODY ? as_body()->get_center_of_mass_custom() : Vector3();
}

JoltObject3D::JoltObject3D(ObjectType p_object_type) :
		object_type(p_object_type),
		shapes_changed_element(this),
		needs_optimization_element(this) {
	if (is_shaped()) {
		jolt_settings = new JPH::BodyCreationSettings();
		jolt_settings->mAllowSleeping = true;
		jolt_settings->mFriction = 1.0f;
		jolt_settings->mRestitution = 0.0f;
		jolt_settings->mLinearDamping = 0.0f;
		jolt_settings->mAngularDamping = 0.0f;
	}
}

JoltObject3D::~JoltObject3D() {
	for (uint32_t i = 0; i < shapes.size(); i++) {
		if (shapes[i].shape) {
			shapes[i].shape->remove_owner(this);
		}
	}
	shapes.clear();
	if (jolt_settings != nullptr) {
		delete jolt_settings;
		jolt_settings = nullptr;
	}
}

void JoltObject3D::set_space(JoltSpace3D *p_space) {
	if (space == p_space) {
		return;
	}

	_space_changing();

	if (space != nullptr) {
		_remove_from_space();
	}

	space = p_space;

	if (space != nullptr) {
		_add_to_space();
	}

	_space_changed();
}

void JoltObject3D::set_collision_layer(uint32_t p_layer) {
	if (p_layer == collision_layer) {
		return;
	}

	collision_layer = p_layer;

	_collision_layer_changed();
}

void JoltObject3D::set_collision_mask(uint32_t p_mask) {
	if (p_mask == collision_mask) {
		return;
	}

	collision_mask = p_mask;

	_collision_mask_changed();
}

bool JoltObject3D::can_collide_with(const JoltObject3D &p_other) const {
	return (collision_mask & p_other.get_collision_layer()) != 0;
}

String JoltObject3D::to_string() const {
	return String();
}

bool JoltObject3D::can_interact_with(const JoltObject3D &p_other) const {
	if (const JoltBody3D *other_body = p_other.as_body()) {
		return can_interact_with(*other_body);
	} else if (const JoltArea3D *other_area = p_other.as_area()) {
		return can_interact_with(*other_area);
	} else if (const JoltSoftBody3D *other_soft_body = p_other.as_soft_body()) {
		return can_interact_with(*other_soft_body);
	} else {
		ERR_FAIL_V_MSG(false, vformat("Unhandled object type: '%d'. This should not happen. Please report this.", p_other.get_type()));
	}
}

Transform3D JoltObject3D::get_transform_unscaled() const {
	if (!in_space()) {
		return Transform3D(to_godot(jolt_settings->mRotation), to_godot(jolt_settings->mPosition));
	} else {
		return Transform3D(to_godot(jolt_body->GetRotation()), to_godot(jolt_body->GetPosition()));
	}
}

Transform3D JoltObject3D::get_transform_scaled() const {
	return get_transform_unscaled().scaled_local(scale);
}

Basis JoltObject3D::get_basis() const {
	if (!in_space()) {
		return to_godot(jolt_settings->mRotation);
	} else {
		return to_godot(jolt_body->GetRotation());
	}
}

Vector3 JoltObject3D::get_position() const {
	if (!in_space()) {
		return to_godot(jolt_settings->mPosition);
	} else {
		return to_godot(jolt_body->GetPosition());
	}
}

Vector3 JoltObject3D::get_center_of_mass() const {
	ERR_FAIL_COND_V_MSG(!in_space(), Vector3(),
			vformat("Failed to retrieve center-of-mass of '%s'. Doing so without a physics space is "
					"not supported when using Jolt Physics. If this relates to a node, try adding the "
					"node to a scene tree first.",
					to_string()));
	return to_godot(jolt_body->GetCenterOfMassPosition());
}

Vector3 JoltObject3D::get_center_of_mass_relative() const {
	return get_center_of_mass() - get_position();
}

Vector3 JoltObject3D::get_center_of_mass_local() const {
	ERR_FAIL_NULL_V_MSG(space, Vector3(),
			vformat("Failed to retrieve local center-of-mass of '%s'. Doing so without a physics space "
					"is not supported when using Jolt Physics. If this relates to a node, try adding "
					"the node to a scene tree first.",
					to_string()));

	return get_transform_scaled().xform_inv(get_center_of_mass());
}

Vector3 JoltObject3D::get_linear_velocity() const {
	if (!in_space()) {
		return to_godot(jolt_settings->mLinearVelocity);
	} else {
		return to_godot(jolt_body->GetLinearVelocity());
	}
}

Vector3 JoltObject3D::get_angular_velocity() const {
	if (!in_space()) {
		return to_godot(jolt_settings->mAngularVelocity);
	} else {
		return to_godot(jolt_body->GetAngularVelocity());
	}
}

JPH::ShapeRefC JoltObject3D::build_shapes(bool p_optimize_compound) {
	JPH::ShapeRefC new_shape = _try_build_shape(p_optimize_compound);

	if (new_shape == nullptr) {
		if (has_custom_center_of_mass()) {
			new_shape = new JPH::EmptyShape(to_jolt(get_center_of_mass_custom()));
		} else {
			new_shape = new JPH::EmptyShape();
		}
	}

	return new_shape;
}

void JoltObject3D::commit_shapes(bool p_optimize_compound) {
	if (!in_space()) {
		_shapes_committed();
		return;
	}

	JPH::ShapeRefC new_shape = build_shapes(p_optimize_compound);
	if (new_shape == jolt_shape) {
		return;
	}

	if (previous_jolt_shape == nullptr) {
		previous_jolt_shape = jolt_shape;
	}

	jolt_shape = new_shape;

	space->get_body_iface().SetShape(jolt_body->GetID(), jolt_shape, false, JPH::EActivation::DontActivate);

	_enqueue_shapes_changed();

	if (!p_optimize_compound && jolt_shape->GetType() == JPH::EShapeType::Compound) {
		_enqueue_needs_optimization();
	} else {
		_dequeue_needs_optimization();
	}

	_shapes_committed();
}

void JoltObject3D::clear_previous_shape() {
	previous_jolt_shape = nullptr;
}

int JoltObject3D::find_shape_index(const JPH::SubShapeID &p_sub_shape_id) const {
	ERR_FAIL_NULL_V(jolt_shape, -1);
	return find_shape_index((uint32_t)jolt_shape->GetSubShapeUserData(p_sub_shape_id));
}

void JoltObject3D::set_shape_transform(int p_index, Transform3D p_transform) {
	ERR_FAIL_INDEX(p_index, (int)shapes.size());
	Vector3 new_scale;
	JoltMath::decompose(p_transform, new_scale);
	shapes[p_index].transform = p_transform;
	shapes[p_index].scale = new_scale;
	_shapes_changed();
}

void JoltObject3D::set_shape(int p_index, JoltShape3D *p_shape) {
	ERR_FAIL_INDEX(p_index, (int)shapes.size());
	ERR_FAIL_NULL(p_shape);
	JoltShape3D *prev = shapes[p_index].shape;
	if (prev == p_shape) {
		return;
	}
	if (prev) {
		prev->remove_owner(this);
	}
	p_shape->add_owner(this);
	shapes[p_index].shape = p_shape;
	_shapes_changed();
}

void JoltObject3D::set_shape_disabled(int p_index, bool p_disabled) {
	ERR_FAIL_INDEX(p_index, (int)shapes.size());
	if (shapes[p_index].disabled == p_disabled) {
		return;
	}
	shapes[p_index].disabled = p_disabled;
	_shapes_changed();
}

void JoltObject3D::remove_shape(int p_index) {
	ERR_FAIL_INDEX(p_index, (int)shapes.size());
	if (shapes[p_index].shape) {
		shapes[p_index].shape->remove_owner(this);
	}
	shapes.remove_at(p_index);
	_shapes_changed();
}

Transform3D JoltObject3D::get_shape_transform_unscaled(int p_index) const {
	ERR_FAIL_INDEX_V(p_index, (int)shapes.size(), Transform3D());
	return shapes[p_index].transform;
}

Transform3D JoltObject3D::get_shape_transform_scaled(int p_index) const {
	ERR_FAIL_INDEX_V(p_index, (int)shapes.size(), Transform3D());
	Transform3D xform = shapes[p_index].transform;
	xform.origin *= scale;
	return xform;
}

Vector3 JoltObject3D::get_shape_scale(int p_index) const {
	ERR_FAIL_INDEX_V(p_index, (int)shapes.size(), Vector3(1, 1, 1));
	return shapes[p_index].scale;
}

bool JoltObject3D::is_shape_disabled(int p_index) const {
	ERR_FAIL_INDEX_V(p_index, (int)shapes.size(), true);
	return shapes[p_index].disabled;
}

JoltShape3D *JoltObject3D::get_shape(int p_index) const {
	ERR_FAIL_INDEX_V(p_index, (int)shapes.size(), nullptr);
	return shapes[p_index].shape;
}

void JoltObject3D::clear_shapes() {
	if (shapes.is_empty()) {
		return;
	}
	for (uint32_t i = 0; i < shapes.size(); i++) {
		if (shapes[i].shape) {
			shapes[i].shape->remove_owner(this);
		}
	}
	shapes.clear();
	_shapes_changed();
}

void JoltObject3D::add_shape(JoltShape3D *p_shape, Transform3D p_transform, bool p_disabled) {
	ERR_FAIL_NULL(p_shape);
	Vector3 shape_scale;
	JoltMath::decompose(p_transform, shape_scale);
	p_shape->add_owner(this);
	ShapeInstance shape_inst;
	shape_inst.shape = p_shape;
	shape_inst.transform = p_transform;
	shape_inst.scale = shape_scale;
	shape_inst.disabled = p_disabled;
	shapes.push_back(shape_inst);
	_shapes_changed();
}

JPH::ShapeRefC JoltObject3D::_try_build_shape(bool p_optimize_compound) {
	LocalVector<uint32_t> active_indices;
	for (uint32_t i = 0; i < shapes.size(); i++) {
		if (!shapes[i].disabled && shapes[i].shape != nullptr) {
			active_indices.push_back(i);
		}
	}
	if (active_indices.is_empty()) {
		return JPH::ShapeRefC();
	}
	auto build_subshape = [&](uint32_t idx, Transform3D &r_xform) -> JPH::ShapeRefC {
		JoltShape3D *sh = shapes[idx].shape;
		JPH::ShapeRefC built = sh->try_build();
		if (built == nullptr) {
			return JPH::ShapeRefC();
		}
		Vector3 total_scale = scale * shapes[idx].scale;
		if (!total_scale.is_equal_approx(Vector3(1, 1, 1))) {
			built = JoltShape3D::with_scale(built, JoltShape3D::make_scale_valid(built, total_scale));
		}
		built = JoltShape3D::with_user_data(built, idx);
		r_xform = shapes[idx].transform;
		r_xform.origin *= scale;
		return built;
	};
	if (active_indices.size() == 1) {
		Transform3D xform;
		JPH::ShapeRefC built = build_subshape(active_indices[0], xform);
		if (built != nullptr && xform != Transform3D()) {
			built = JoltShape3D::with_basis_origin(built, xform.basis, xform.origin);
		}
		return built;
	}
	if (p_optimize_compound) {
		JPH::StaticCompoundShapeSettings compound_settings;
		int added = 0;
		for (uint32_t k = 0; k < active_indices.size(); k++) {
			Transform3D xform;
			JPH::ShapeRefC built = build_subshape(active_indices[k], xform);
			if (built != nullptr) {
				compound_settings.AddShape(to_jolt(xform.origin), to_jolt(xform.basis), built);
				added++;
			}
		}
		if (added == 0) {
			return JPH::ShapeRefC();
		}
		JPH::ShapeSettings::ShapeResult res = compound_settings.Create();
		return res.IsValid() ? res.Get() : JPH::ShapeRefC();
	} else {
		JPH::MutableCompoundShapeSettings compound_settings;
		int added = 0;
		for (uint32_t k = 0; k < active_indices.size(); k++) {
			Transform3D xform;
			JPH::ShapeRefC built = build_subshape(active_indices[k], xform);
			if (built != nullptr) {
				compound_settings.AddShape(to_jolt(xform.origin), to_jolt(xform.basis), built);
				added++;
			}
		}
		if (added == 0) {
			return JPH::ShapeRefC();
		}
		JPH::ShapeSettings::ShapeResult res = compound_settings.Create();
		return res.IsValid() ? res.Get() : JPH::ShapeRefC();
	}
}

void JoltObject3D::remove_shape(const JoltShape3D *p_shape) {
	for (int i = (int)shapes.size() - 1; i >= 0; i--) {
		if (shapes[i].shape == p_shape) {
			shapes[i].shape->remove_owner(this);
			shapes.remove_at(i);
		}
	}
	_shapes_changed();
}

AABB JoltObject3D::get_aabb() const {
	if (jolt_shape == nullptr) {
		return AABB();
	}
	const JPH::AABox box = jolt_shape->GetWorldSpaceBounds(
		JPH::RMat44::sRotationTranslation(to_jolt(get_basis()), to_jolt_r(get_position())),
		JPH::Vec3::sReplicate(1.0f));
	return AABB(to_godot(box.mMin), to_godot(box.mMax - box.mMin));
}

int JoltObject3D::find_shape_index(unsigned int p_shape_instance_id) const {
	return p_shape_instance_id < shapes.size() ? (int)p_shape_instance_id : -1;
}

// JoltArea3D

// ---------------------------------------------------------------------------
// JoltArea3D, JoltBody3D, JoltSoftBody3D & PhysicsDirectBodyState3D
// ---------------------------------------------------------------------------

JPH::BroadPhaseLayer JoltArea3D::_get_broad_phase_layer() const {
	return monitorable ? JoltBroadPhaseLayer::AREA_DETECTABLE : JoltBroadPhaseLayer::AREA_UNDETECTABLE;
}

JPH::ObjectLayer JoltArea3D::_get_object_layer() const {
	ERR_FAIL_NULL_V(space, 0);

	if (jolt_shape == nullptr || jolt_shape->GetType() == JPH::EShapeType::Empty) {
		return space->map_to_object_layer(_get_broad_phase_layer(), 0, 0);
	}

	return space->map_to_object_layer(_get_broad_phase_layer(), collision_layer, collision_mask);
}

void JoltArea3D::_enqueue_call_queries() {
	if (space != nullptr) {
		space->enqueue_call_queries(&call_queries_element);
	}
}

void JoltArea3D::_dequeue_call_queries() {
	if (space != nullptr) {
		space->dequeue_call_queries(&call_queries_element);
	}
}

void JoltArea3D::_notify_body_entered(const JPH::BodyID &p_body_id) {
	if (JoltBody3D *body = space->try_get_body(p_body_id)) {
		body->add_area(this);
	} else if (JoltSoftBody3D *soft_body = space->try_get_soft_body(p_body_id)) {
		soft_body->add_area(this);
	}
}

void JoltArea3D::_notify_body_exited(const JPH::BodyID &p_body_id) {
	if (JoltBody3D *body = space->try_get_body(p_body_id)) {
		body->remove_area(this);
	} else if (JoltSoftBody3D *soft_body = space->try_get_soft_body(p_body_id)) {
		soft_body->remove_area(this);
	}
}

void JoltArea3D::_update_group_filter() {
	if (!in_space()) {
		return;
	}

	jolt_body->GetCollisionGroup().SetGroupFilter(JoltGroupFilter::instance);
}

void JoltArea3D::_space_changing() {
	_base_space_changing();

	_remove_all_overlaps();
	_dequeue_call_queries();
}

void JoltArea3D::_space_changed() {
	_base_space_changed();

	_update_group_filter();
}

void JoltArea3D::_events_changed() { _enqueue_call_queries(); }
void JoltArea3D::_body_monitoring_changed() { _update_sleeping(); }
void JoltArea3D::_area_monitoring_changed() { _update_sleeping(); }
void JoltArea3D::_monitorable_changed() { _update_object_layer(); }

JoltArea3D::JoltArea3D() :
		JoltObject3D(OBJECT_TYPE_AREA),
		call_queries_element(this) {}

void JoltArea3D::set_transform(Transform3D p_transform) {
	JOLT_ENSURE_SCALE_NOT_ZERO(p_transform, vformat("An invalid transform was passed to area '%s'.", to_string()));

	Vector3 new_scale;
	JoltMath::decompose(p_transform, new_scale);

	if (!scale.is_equal_approx(new_scale)) {
		scale = new_scale;
		_shapes_changed();
	}

	if (!in_space()) {
		jolt_settings->mPosition = to_jolt_r(p_transform.origin);
		jolt_settings->mRotation = to_jolt(p_transform.basis);
	} else {
		space->get_body_iface().SetPositionAndRotation(jolt_body->GetID(), to_jolt_r(p_transform.origin), to_jolt(p_transform.basis), JPH::EActivation::DontActivate);
	}
}

void JoltArea3D::set_monitorable(bool p_monitorable) {
	if (p_monitorable == monitorable) {
		return;
	}

	monitorable = p_monitorable;

	_monitorable_changed();
}

bool JoltArea3D::can_interact_with(const JoltBody3D &p_other) const { return can_monitor(p_other); }
bool JoltArea3D::can_interact_with(const JoltSoftBody3D &p_other) const { return can_monitor(p_other); }
bool JoltArea3D::can_interact_with(const JoltArea3D &p_other) const { return can_monitor(p_other) || p_other.can_monitor(*this); }

void JoltArea3D::set_priority(float p_priority) {
	if (p_priority == priority) {
		return;
	}
	priority = p_priority;
	_notify_bodies_updated(true);
}

void JoltArea3D::set_gravity(float p_gravity) {
	if (p_gravity == gravity) {
		return;
	}
	gravity = p_gravity;
	_notify_bodies_updated();
}

void JoltArea3D::set_point_gravity(bool p_enabled) {
	if (p_enabled == point_gravity) {
		return;
	}
	point_gravity = p_enabled;
	_notify_bodies_updated();
}

void JoltArea3D::set_point_gravity_distance(float p_distance) {
	if (p_distance == point_gravity_distance) {
		return;
	}
	point_gravity_distance = p_distance;
	_notify_bodies_updated();
}

void JoltArea3D::set_linear_damp(float p_damp) {
	if (p_damp == linear_damp) {
		return;
	}
	linear_damp = p_damp;
	_notify_bodies_updated();
}

void JoltArea3D::set_angular_damp(float p_damp) {
	if (p_damp == angular_damp) {
		return;
	}
	angular_damp = p_damp;
	_notify_bodies_updated();
}

void JoltArea3D::set_gravity_mode(OverrideMode p_mode) {
	if (p_mode == gravity_mode) {
		return;
	}
	gravity_mode = p_mode;
	_notify_bodies_updated();
}

void JoltArea3D::set_linear_damp_mode(OverrideMode p_mode) {
	if (p_mode == linear_damp_mode) {
		return;
	}
	linear_damp_mode = p_mode;
	_notify_bodies_updated();
}

void JoltArea3D::set_angular_damp_mode(OverrideMode p_mode) {
	if (p_mode == angular_damp_mode) {
		return;
	}
	angular_damp_mode = p_mode;
	_notify_bodies_updated();
}

void JoltArea3D::set_gravity_vector(const Vector3 &p_vector) {
	if (p_vector == gravity_vector) {
		return;
	}
	gravity_vector = p_vector;
	_notify_bodies_updated();
}

Vector3 JoltArea3D::compute_gravity(const Vector3 &p_position) const {
	if (!point_gravity) {
		return gravity_vector * gravity;
	}

	const Vector3 point = get_transform_scaled().xform(gravity_vector);
	const Vector3 to_point = point - p_position;
	const real_t to_point_dist_sq = MAX(to_point.length_squared(), (real_t)CMP_EPSILON);
	const Vector3 to_point_dir = to_point / Math::sqrt(to_point_dist_sq);

	if (point_gravity_distance == 0.0f) {
		return to_point_dir * gravity;
	}

	const float gravity_dist_sq = point_gravity_distance * point_gravity_distance;

	return to_point_dir * (gravity * gravity_dist_sq / to_point_dist_sq);
}

bool JoltArea3D::shape_exited(const JPH::BodyID &p_body_id, const JPH::SubShapeID &p_other_shape_id, const JPH::SubShapeID &p_self_shape_id) {
	return body_shape_exited(p_body_id, p_other_shape_id, p_self_shape_id) || area_shape_exited(p_body_id, p_other_shape_id, p_self_shape_id);
}

void JoltArea3D::_notify_bodies_updated(bool p_priority_changed) {}
bool JoltArea3D::can_monitor(const JoltArea3D &) const { return true; }
bool JoltArea3D::body_shape_exited(const JPH::BodyID &, const JPH::SubShapeID &, const JPH::SubShapeID &) { return true; }
void JoltArea3D::_update_sleeping() {}
bool JoltArea3D::can_monitor(const JoltSoftBody3D &) const { return true; }
bool JoltArea3D::can_monitor(const JoltBody3D &) const { return true; }
void JoltArea3D::body_shape_entered(const JPH::BodyID &, const JPH::SubShapeID &, const JPH::SubShapeID &) {}
bool JoltArea3D::area_shape_exited(const JPH::BodyID &, const JPH::SubShapeID &, const JPH::SubShapeID &) { return true; }
void JoltArea3D::_remove_all_overlaps() {}
void JoltArea3D::call_queries() {}
void JoltArea3D::area_shape_entered(const JPH::BodyID &, const JPH::SubShapeID &, const JPH::SubShapeID &) {}
void JoltArea3D::_add_to_space() {}

// JoltBody3D

JPH::BroadPhaseLayer JoltBody3D::_get_broad_phase_layer() const {
	switch (mode) {
		case PS3DE::BODY_MODE_STATIC: {
			return _is_big() ? JoltBroadPhaseLayer::BODY_STATIC_BIG : JoltBroadPhaseLayer::BODY_STATIC;
		}
		case PS3DE::BODY_MODE_KINEMATIC:
		case PS3DE::BODY_MODE_RIGID:
		case PS3DE::BODY_MODE_RIGID_LINEAR: {
			return JoltBroadPhaseLayer::BODY_DYNAMIC;
		}
		default: {
			ERR_FAIL_V_MSG(JoltBroadPhaseLayer::BODY_STATIC, vformat("Unhandled body mode: '%d'. This should not happen. Please report this.", mode));
		}
	}
}

JPH::ObjectLayer JoltBody3D::_get_object_layer() const {
	ERR_FAIL_NULL_V(space, 0);

	if (jolt_shape == nullptr || jolt_shape->GetType() == JPH::EShapeType::Empty) {
		return space->map_to_object_layer(_get_broad_phase_layer(), 0, 0);
	}

	return space->map_to_object_layer(_get_broad_phase_layer(), collision_layer, collision_mask);
}

JPH::EMotionType JoltBody3D::_get_motion_type() const {
	switch (mode) {
		case PS3DE::BODY_MODE_STATIC: {
			return JPH::EMotionType::Static;
		}
		case PS3DE::BODY_MODE_KINEMATIC: {
			return JPH::EMotionType::Kinematic;
		}
		case PS3DE::BODY_MODE_RIGID:
		case PS3DE::BODY_MODE_RIGID_LINEAR: {
			return JPH::EMotionType::Dynamic;
		}
		default: {
			ERR_FAIL_V_MSG(JPH::EMotionType::Static, vformat("Unhandled body mode: '%d'. This should not happen. Please report this.", mode));
		}
	}
}

void JoltBody3D::_add_to_space() {
	jolt_shape = build_shapes(true);

	JPH::CollisionGroup::GroupID group_id = 0;
	JPH::CollisionGroup::SubGroupID sub_group_id = 0;
	JoltGroupFilter::encode_object(this, group_id, sub_group_id);

	jolt_settings->mUserData = reinterpret_cast<JPH::uint64>(this);
	jolt_settings->mObjectLayer = _get_object_layer();
	jolt_settings->mCollisionGroup = JPH::CollisionGroup(nullptr, group_id, sub_group_id);
	jolt_settings->mMotionType = _get_motion_type();
	jolt_settings->mAllowedDOFs = _calculate_allowed_dofs();
	jolt_settings->mAllowDynamicOrKinematic = true;
	jolt_settings->mCollideKinematicVsNonDynamic = reports_all_kinematic_contacts();
	jolt_settings->mUseManifoldReduction = !reports_contacts();
	jolt_settings->mAllowSleeping = is_sleep_actually_allowed();
	jolt_settings->mLinearDamping = 0.0f;
	jolt_settings->mAngularDamping = 0.0f;
	jolt_settings->mOverrideMassProperties = JPH::EOverrideMassProperties::MassAndInertiaProvided;
	jolt_settings->mMassPropertiesOverride = _calculate_mass_properties();

	jolt_settings->SetShape(jolt_shape);

	JPH::Body *new_jolt_body = space->add_object(*this, *jolt_settings, sleep_initially);
	if (new_jolt_body == nullptr) {
		return;
	}

	jolt_body = new_jolt_body;

	delete jolt_settings;
	jolt_settings = nullptr;
}

void JoltBody3D::_enqueue_call_queries() {
	if (space != nullptr) {
		space->enqueue_call_queries(&call_queries_element);
	}
}

void JoltBody3D::_dequeue_call_queries() {
	if (space != nullptr) {
		space->dequeue_call_queries(&call_queries_element);
	}
}

void JoltBody3D::_integrate_forces(float p_step) {
	if (custom_integrator) {
		return;
	}

	JPH::MotionProperties &motion_properties = *jolt_body->GetMotionPropertiesUnchecked();

	JPH::Vec3 linear_velocity = motion_properties.GetLinearVelocity();
	linear_velocity *= MAX(1.0f - total_linear_damp * p_step, 0.0f);
	motion_properties.SetLinearVelocity(linear_velocity);

	JPH::Vec3 angular_velocity = motion_properties.GetAngularVelocity();
	angular_velocity *= MAX(1.0f - total_angular_damp * p_step, 0.0f);
	motion_properties.SetAngularVelocity(angular_velocity);

	jolt_body->AddForce(to_jolt(total_gravity / motion_properties.GetInverseMass() + constant_force));
	jolt_body->AddTorque(to_jolt(constant_torque));
}

void JoltBody3D::_move_kinematic(float p_step) {
	jolt_body->SetLinearVelocity(JPH::Vec3::sZero());
	jolt_body->SetAngularVelocity(JPH::Vec3::sZero());

	const JPH::RVec3 current_position = jolt_body->GetPosition();
	const JPH::Quat current_rotation = jolt_body->GetRotation();

	const JPH::RVec3 new_position = to_jolt_r(kinematic_transform.origin);
	const JPH::Quat new_rotation = to_jolt(kinematic_transform.basis);

	if (new_position == current_position && new_rotation == current_rotation) {
		return;
	}

	jolt_body->MoveKinematic(new_position, new_rotation, p_step);
}

JPH::EAllowedDOFs JoltBody3D::_calculate_allowed_dofs() const {
	if (is_static()) {
		return JPH::EAllowedDOFs::All;
	}

	JPH::EAllowedDOFs allowed_dofs = JPH::EAllowedDOFs::All;

	if (is_axis_locked(PS3DE::BODY_AXIS_LINEAR_X)) {
		allowed_dofs &= ~JPH::EAllowedDOFs::TranslationX;
	}

	if (is_axis_locked(PS3DE::BODY_AXIS_LINEAR_Y)) {
		allowed_dofs &= ~JPH::EAllowedDOFs::TranslationY;
	}

	if (is_axis_locked(PS3DE::BODY_AXIS_LINEAR_Z)) {
		allowed_dofs &= ~JPH::EAllowedDOFs::TranslationZ;
	}

	if (is_axis_locked(PS3DE::BODY_AXIS_ANGULAR_X) || is_rigid_linear()) {
		allowed_dofs &= ~JPH::EAllowedDOFs::RotationX;
	}

	if (is_axis_locked(PS3DE::BODY_AXIS_ANGULAR_Y) || is_rigid_linear()) {
		allowed_dofs &= ~JPH::EAllowedDOFs::RotationY;
	}

	if (is_axis_locked(PS3DE::BODY_AXIS_ANGULAR_Z) || is_rigid_linear()) {
		allowed_dofs &= ~JPH::EAllowedDOFs::RotationZ;
	}

	ERR_FAIL_COND_V_MSG(allowed_dofs == JPH::EAllowedDOFs::None, JPH::EAllowedDOFs::All,
			vformat("Invalid axis locks for '%s'. Locking all axes is not supported when using Jolt "
					"Physics. All axes will be unlocked. Considering freezing the body instead.",
					to_string()));

	return allowed_dofs;
}

JPH::MassProperties JoltBody3D::_calculate_mass_properties(const JPH::Shape &p_shape) const {
	const bool calculate_mass = mass <= 0;
	const bool calculate_inertia = inertia.x <= 0 || inertia.y <= 0 || inertia.z <= 0;

	JPH::MassProperties mass_properties = p_shape.GetMassProperties();

	if (calculate_mass && calculate_inertia) {
		// Use the mass properties calculated by the shape
	} else if (calculate_inertia) {
		mass_properties.ScaleToMass(mass);
	} else {
		mass_properties.mMass = mass;
	}

	if (inertia.x > 0) {
		mass_properties.mInertia(0, 0) = (float)inertia.x;
		mass_properties.mInertia(0, 1) = 0;
		mass_properties.mInertia(0, 2) = 0;
		mass_properties.mInertia(1, 0) = 0;
		mass_properties.mInertia(2, 0) = 0;
	}

	if (inertia.y > 0) {
		mass_properties.mInertia(1, 1) = (float)inertia.y;
		mass_properties.mInertia(1, 0) = 0;
		mass_properties.mInertia(1, 2) = 0;
		mass_properties.mInertia(0, 1) = 0;
		mass_properties.mInertia(2, 1) = 0;
	}

	if (inertia.z > 0) {
		mass_properties.mInertia(2, 2) = (float)inertia.z;
		mass_properties.mInertia(2, 0) = 0;
		mass_properties.mInertia(2, 1) = 0;
		mass_properties.mInertia(0, 2) = 0;
		mass_properties.mInertia(1, 2) = 0;
	}

	mass_properties.mInertia(3, 3) = 1.0f;

	return mass_properties;
}

JPH::MassProperties JoltBody3D::_calculate_mass_properties() const {
	return _calculate_mass_properties(*jolt_shape);
}

void JoltBody3D::_update_mass_properties() {
	if (in_space()) {
		jolt_body->GetMotionPropertiesUnchecked()->SetMassProperties(_calculate_allowed_dofs(), _calculate_mass_properties());
	}
}

bool JoltBody3D::_needs_update_environmental_properties() const {
	if (unlikely(!in_space())) {
		return false;
	}

	return has_point_gravity || space->get_default_area_changed_count() != default_area_changed_count;
}

void JoltBody3D::_update_environmental_properties() {
	if (unlikely(!in_space())) {
		return;
	}

	total_gravity = Vector3();
	total_linear_damp = 0.0f;
	total_angular_damp = 0.0f;

	const Vector3 position = to_godot(jolt_body->GetPosition());

	bool gravity_done = false;
	bool linear_damp_done = linear_damp_mode == PS3DE::BODY_DAMP_MODE_REPLACE;
	bool angular_damp_done = angular_damp_mode == PS3DE::BODY_DAMP_MODE_REPLACE;

	for (const JoltArea3D *area : areas) {
		if (!gravity_done) {
			gravity_done = JoltArea3D::apply_override(total_gravity, area->get_gravity_mode(), [&]() { return area->compute_gravity(position); });
		}

		if (!linear_damp_done) {
			linear_damp_done = JoltArea3D::apply_override(total_linear_damp, area->get_linear_damp_mode(), [&]() { return area->get_linear_damp(); });
		}

		if (!angular_damp_done) {
			angular_damp_done = JoltArea3D::apply_override(total_angular_damp, area->get_angular_damp_mode(), [&]() { return area->get_angular_damp(); });
		}

		if (gravity_done && linear_damp_done && angular_damp_done) {
			break;
		}
	}

	if (!gravity_done) {
		total_gravity += space->get_default_area()->compute_gravity(position);
	}

	if (!linear_damp_done) {
		total_linear_damp += space->get_default_area()->get_linear_damp();
	}

	if (!angular_damp_done) {
		total_angular_damp += space->get_default_area()->get_angular_damp();
	}

	total_gravity *= jolt_body->GetMotionPropertiesUnchecked()->GetGravityFactor();

	switch (linear_damp_mode) {
		case PS3DE::BODY_DAMP_MODE_COMBINE: {
			total_linear_damp += linear_damp;
		} break;
		case PS3DE::BODY_DAMP_MODE_REPLACE: {
			total_linear_damp = linear_damp;
		} break;
	}

	switch (angular_damp_mode) {
		case PS3DE::BODY_DAMP_MODE_COMBINE: {
			total_angular_damp += angular_damp;
		} break;
		case PS3DE::BODY_DAMP_MODE_REPLACE: {
			total_angular_damp = angular_damp;
		} break;
	}

	default_area_changed_count = space->get_default_area_changed_count();
}

void JoltBody3D::_update_kinematic_transform() {
	if (is_kinematic()) {
		kinematic_transform = get_transform_unscaled();
	}
}

void JoltBody3D::_update_joint_constraints() {
	for (JoltJoint3D *joint : joints) {
		_jolt_joint_rebuild(joint);
	}
}

void JoltBody3D::_update_possible_kinematic_contacts() {
	const bool value = reports_all_kinematic_contacts();

	if (!in_space()) {
		jolt_settings->mCollideKinematicVsNonDynamic = value;
	} else {
		jolt_body->SetCollideKinematicVsNonDynamic(value);
	}
}

void JoltBody3D::_update_sleep_allowed() {
	const bool value = is_sleep_actually_allowed();

	if (!in_space()) {
		jolt_settings->mAllowSleeping = value;
	} else {
		jolt_body->SetAllowSleeping(value);
	}
}

void JoltBody3D::_destroy_joint_constraints() {
	for (JoltJoint3D *joint : joints) {
		_jolt_joint_destroy(joint);
	}
}

void JoltBody3D::_clear_areas() {
	if (!in_space()) {
		return;
	}

	areas.clear();
	_areas_changed();
}

void JoltBody3D::_update_group_filter() {
	JPH::GroupFilter *group_filter = !exceptions.is_empty() ? JoltGroupFilter::instance : nullptr;

	if (!in_space()) {
		jolt_settings->mCollisionGroup.SetGroupFilter(group_filter);
	} else {
		jolt_body->GetCollisionGroup().SetGroupFilter(group_filter);
	}
}

void JoltBody3D::_mode_changed() {
	_update_object_layer();
	_update_kinematic_transform();
	_update_mass_properties();
	_update_sleep_allowed();
	wake_up();
}

void JoltBody3D::_shapes_committed() {
	_base_shapes_committed();

	_update_mass_properties();
	_update_joint_constraints();
	wake_up();
}

void JoltBody3D::_space_changing() {
	_base_space_changing();

	sleep_initially = is_sleeping();

	_destroy_joint_constraints();
	_clear_areas();
	_dequeue_call_queries();
}

void JoltBody3D::_space_changed() {
	_base_space_changed();

	_update_kinematic_transform();
	_update_group_filter();
	_update_joint_constraints();
	_update_sleep_allowed();
	_update_environmental_properties();
}

void JoltBody3D::_areas_changed() {
	has_point_gravity = false;
	for (JoltArea3D *area : areas) {
		if (area->is_point_gravity()) {
			has_point_gravity = true;
			break;
		}
	}

	Vector3 previous_total_gravity = total_gravity;
	_update_environmental_properties();

	if (!total_gravity.is_equal_approx(previous_total_gravity)) {
		wake_up();
	}
}

void JoltBody3D::_joints_changed() { wake_up(); }
void JoltBody3D::_transform_changed() { wake_up(); }
void JoltBody3D::_motion_changed() { wake_up(); }
void JoltBody3D::_exceptions_changed() { _update_group_filter(); }

void JoltBody3D::_axis_lock_changed() {
	_update_mass_properties();
	wake_up();
}

void JoltBody3D::_contact_reporting_changed() {
	_update_possible_kinematic_contacts();
	_update_sleep_allowed();
	wake_up();
}

void JoltBody3D::_sleep_allowed_changed() {
	_update_sleep_allowed();
	wake_up();
}

JoltBody3D::JoltBody3D() :
		JoltObject3D(OBJECT_TYPE_BODY),
		call_queries_element(this) {}

JoltBody3D::~JoltBody3D() {
	if (direct_state != nullptr) {
		memdelete(direct_state);
		direct_state = nullptr;
	}
}

void JoltBody3D::set_transform(Transform3D p_transform, bool p_teleport) {
	JOLT_ENSURE_SCALE_NOT_ZERO(p_transform, vformat("An invalid transform was passed to physics body '%s'.", to_string()));

	Vector3 new_scale;
	JoltMath::decompose(p_transform, new_scale);

	if (!scale.is_equal_approx(new_scale)) {
		scale = new_scale;
		_shapes_changed();
	}

	if (!in_space()) {
		jolt_settings->mPosition = to_jolt_r(p_transform.origin);
		jolt_settings->mRotation = to_jolt(p_transform.basis);
		if (is_kinematic()) {
			kinematic_transform = p_transform;
		}
	} else if (is_kinematic() && !p_teleport) {
		kinematic_transform = p_transform;
	} else {
		if (is_kinematic()) {
			kinematic_transform = p_transform;
		}
		space->get_body_iface().SetPositionAndRotation(jolt_body->GetID(), to_jolt_r(p_transform.origin), to_jolt(p_transform.basis), JPH::EActivation::DontActivate);
	}

	_transform_changed();
}

void JoltBody3D::set_custom_integrator(bool p_enabled) {
	if (custom_integrator == p_enabled) {
		return;
	}

	custom_integrator = p_enabled;

	if (in_space()) {
		jolt_body->ResetForce();
		jolt_body->ResetTorque();
	}

	_motion_changed();
}

bool JoltBody3D::is_sleeping() const {
	if (!in_space()) {
		return sleep_initially;
	} else {
		return !jolt_body->IsActive();
	}
}

bool JoltBody3D::is_sleep_actually_allowed() const {
	return sleep_allowed && !(is_kinematic() && reports_contacts());
}

void JoltBody3D::set_is_sleeping(bool p_enabled) {
	if (!in_space()) {
		sleep_initially = p_enabled;
	} else {
		space->set_is_object_sleeping(jolt_body->GetID(), p_enabled);
	}
}

void JoltBody3D::set_is_sleep_allowed(bool p_enabled) {
	if (sleep_allowed == p_enabled) {
		return;
	}

	sleep_allowed = p_enabled;

	_sleep_allowed_changed();
}

Basis JoltBody3D::get_principal_inertia_axes() const {
	ERR_FAIL_COND_V_MSG(!in_space(), Basis(),
			vformat("Failed to retrieve principal inertia axes of '%s'. Doing so without a physics "
					"space is not supported when using Jolt Physics. If this relates to a node, try "
					"adding the node to a scene tree first.",
					to_string()));

	if (unlikely(is_static() || is_kinematic())) {
		return Basis();
	}

	return to_godot(jolt_body->GetRotation() * jolt_body->GetMotionPropertiesUnchecked()->GetInertiaRotation());
}

Vector3 JoltBody3D::get_inverse_inertia() const {
	ERR_FAIL_COND_V_MSG(!in_space(), Vector3(),
			vformat("Failed to retrieve inverse inertia of '%s'. Doing so without a physics space is "
					"not supported when using Jolt Physics. If this relates to a node, try adding the "
					"node to a scene tree first.",
					to_string()));

	if (unlikely(is_static() || is_kinematic())) {
		return Vector3();
	}

	return to_godot(jolt_body->GetMotionPropertiesUnchecked()->GetLocalSpaceInverseInertia().GetDiagonal3());
}

Basis JoltBody3D::get_inverse_inertia_tensor() const {
	ERR_FAIL_COND_V_MSG(!in_space(), Basis(),
			vformat("Failed to retrieve inverse inertia tensor of '%s'. Doing so without a physics "
					"space is not supported when using Jolt Physics. If this relates to a node, try "
					"adding the node to a scene tree first.",
					to_string()));

	if (unlikely(is_static() || is_kinematic())) {
		return Basis();
	}

	return to_godot(jolt_body->GetInverseInertia()).basis;
}

void JoltBody3D::set_linear_velocity(const Vector3 &p_velocity) {
	if (is_static() || is_kinematic()) {
		linear_surface_velocity = p_velocity;
	} else {
		if (!in_space()) {
			jolt_settings->mLinearVelocity = to_jolt(p_velocity);
		} else {
			jolt_body->GetMotionPropertiesUnchecked()->SetLinearVelocityClamped(to_jolt(p_velocity));
		}
	}

	_motion_changed();
}

void JoltBody3D::set_angular_velocity(const Vector3 &p_velocity) {
	if (is_static() || is_kinematic()) {
		angular_surface_velocity = p_velocity;
	} else {
		if (!in_space()) {
			jolt_settings->mAngularVelocity = to_jolt(p_velocity);
		} else {
			jolt_body->GetMotionPropertiesUnchecked()->SetAngularVelocityClamped(to_jolt(p_velocity));
		}
	}

	_motion_changed();
}

void JoltBody3D::set_axis_velocity(const Vector3 &p_axis_velocity) {
	const Vector3 axis = p_axis_velocity.normalized();

	if (!in_space()) {
		Vector3 linear_velocity = to_godot(jolt_settings->mLinearVelocity);
		linear_velocity -= axis * axis.dot(linear_velocity);
		linear_velocity += p_axis_velocity;
		jolt_settings->mLinearVelocity = to_jolt(linear_velocity);
	} else {
		Vector3 linear_velocity = get_linear_velocity();
		linear_velocity -= axis * axis.dot(linear_velocity);
		linear_velocity += p_axis_velocity;
		set_linear_velocity(linear_velocity);
	}

	_motion_changed();
}

Vector3 JoltBody3D::get_velocity_at_position(const Vector3 &p_position) const {
	if (unlikely(!in_space())) {
		return Vector3();
	}

	const JPH::MotionProperties &motion_properties = *jolt_body->GetMotionPropertiesUnchecked();
	const Vector3 total_linear_velocity = to_godot(motion_properties.GetLinearVelocity()) + linear_surface_velocity;
	const Vector3 total_angular_velocity = to_godot(motion_properties.GetAngularVelocity()) + angular_surface_velocity;
	const Vector3 com_to_pos = p_position - to_godot(jolt_body->GetCenterOfMassPosition());

	return total_linear_velocity + total_angular_velocity.cross(com_to_pos);
}

void JoltBody3D::set_center_of_mass_custom(const Vector3 &p_center_of_mass) {
	if (custom_center_of_mass && p_center_of_mass == center_of_mass_custom) {
		return;
	}

	custom_center_of_mass = true;
	center_of_mass_custom = p_center_of_mass;

	_shapes_changed();
}

void JoltBody3D::set_max_contacts_reported(int p_count) {
	ERR_FAIL_INDEX(p_count, PS3DC::MAX_CONTACTS_REPORTED_3D_MAX);

	if (unlikely((int)contacts.size() == p_count)) {
		return;
	}

	contacts.resize(p_count);
	contact_count = MIN(contact_count, p_count);

	const bool use_manifold_reduction = !reports_contacts();

	if (!in_space()) {
		jolt_settings->mUseManifoldReduction = use_manifold_reduction;
	} else {
		space->get_body_iface().SetUseManifoldReduction(jolt_body->GetID(), use_manifold_reduction);
	}

	_contact_reporting_changed();
}

void JoltBody3D::reset_mass_properties() {
	if (custom_center_of_mass) {
		custom_center_of_mass = false;
		center_of_mass_custom.zero();

		_shapes_changed();
	}

	inertia.zero();

	_update_mass_properties();
}

void JoltBody3D::apply_force(const Vector3 &p_force, const Vector3 &p_position) {
	ERR_FAIL_COND_MSG(!in_space(),
			vformat("Failed to apply force to '%s'. Doing so without a physics space is "
					"not supported when using Jolt Physics. If this relates to a node, "
					"try adding the node to a scene tree first.",
					to_string()));

	if (unlikely(!is_rigid()) || custom_integrator || p_force == Vector3()) {
		return;
	}

	jolt_body->AddForce(to_jolt(p_force), jolt_body->GetPosition() + to_jolt(p_position));

	_motion_changed();
}

void JoltBody3D::apply_central_force(const Vector3 &p_force) {
	ERR_FAIL_COND_MSG(!in_space(),
			vformat("Failed to apply central force to '%s'. Doing so without a physics "
					"space is not supported when using Jolt Physics. If this relates to a "
					"node, try adding the node to a scene tree first.",
					to_string()));

	if (unlikely(!is_rigid()) || custom_integrator || p_force == Vector3()) {
		return;
	}

	jolt_body->AddForce(to_jolt(p_force));

	_motion_changed();
}

void JoltBody3D::apply_impulse(const Vector3 &p_impulse, const Vector3 &p_position) {
	ERR_FAIL_COND_MSG(!in_space(),
			vformat("Failed to apply impulse to '%s'. Doing so without a physics space is "
					"not supported when using Jolt Physics. If this relates to a node, "
					"try adding the node to a scene tree first.",
					to_string()));

	if (unlikely(!is_rigid()) || p_impulse == Vector3()) {
		return;
	}

	jolt_body->AddImpulse(to_jolt(p_impulse), jolt_body->GetPosition() + to_jolt(p_position));

	_motion_changed();
}

void JoltBody3D::apply_central_impulse(const Vector3 &p_impulse) {
	ERR_FAIL_COND_MSG(!in_space(),
			vformat("Failed to apply central impulse to '%s'. Doing so without a physics "
					"space is not supported when using Jolt Physics. If this relates to a "
					"node, try adding the node to a scene tree first.",
					to_string()));

	if (unlikely(!is_rigid()) || p_impulse == Vector3()) {
		return;
	}

	jolt_body->AddImpulse(to_jolt(p_impulse));

	_motion_changed();
}

void JoltBody3D::apply_torque(const Vector3 &p_torque) {
	ERR_FAIL_COND_MSG(!in_space(),
			vformat("Failed to apply torque to '%s'. Doing so without a physics space is "
					"not supported when using Jolt Physics. If this relates to a node, "
					"try adding the node to a scene tree first.",
					to_string()));

	if (unlikely(!is_rigid()) || custom_integrator || p_torque == Vector3()) {
		return;
	}

	jolt_body->AddTorque(to_jolt(p_torque));

	_motion_changed();
}

void JoltBody3D::apply_torque_impulse(const Vector3 &p_impulse) {
	ERR_FAIL_COND_MSG(!in_space(),
			vformat("Failed to apply torque impulse to '%s'. Doing so without a physics "
					"space is not supported when using Jolt Physics. If this relates to a "
					"node, try adding the node to a scene tree first.",
					to_string()));

	if (unlikely(!is_rigid()) || p_impulse == Vector3()) {
		return;
	}

	jolt_body->AddAngularImpulse(to_jolt(p_impulse));

	_motion_changed();
}

void JoltBody3D::add_constant_central_force(const Vector3 &p_force) {
	if (p_force == Vector3()) {
		return;
	}

	constant_force += p_force;

	_motion_changed();
}

void JoltBody3D::add_constant_force(const Vector3 &p_force, const Vector3 &p_position) {
	if (p_force == Vector3()) {
		return;
	}

	constant_force += p_force;
	constant_torque += (p_position - get_center_of_mass_relative()).cross(p_force);

	_motion_changed();
}

void JoltBody3D::add_constant_torque(const Vector3 &p_torque) {
	if (p_torque == Vector3()) {
		return;
	}

	constant_torque += p_torque;

	_motion_changed();
}

Vector3 JoltBody3D::get_constant_force() const { return constant_force; }

void JoltBody3D::set_constant_force(const Vector3 &p_force) {
	if (constant_force == p_force) {
		return;
	}

	constant_force = p_force;

	_motion_changed();
}

Vector3 JoltBody3D::get_constant_torque() const { return constant_torque; }

void JoltBody3D::set_constant_torque(const Vector3 &p_torque) {
	if (constant_torque == p_torque) {
		return;
	}

	constant_torque = p_torque;

	_motion_changed();
}

void JoltBody3D::add_collision_exception(const RID &p_excepted_body) {
	exceptions.push_back(p_excepted_body);

	_exceptions_changed();
}

void JoltBody3D::remove_collision_exception(const RID &p_excepted_body) {
	exceptions.erase(p_excepted_body);

	_exceptions_changed();
}

bool JoltBody3D::has_collision_exception(const RID &p_excepted_body) const {
	return exceptions.find(p_excepted_body) >= 0;
}

void JoltBody3D::add_area(JoltArea3D *p_area) {
	int i = 0;
	for (; i < (int)areas.size(); i++) {
		if (p_area->get_priority() > areas[i]->get_priority()) {
			break;
		}
	}

	areas.insert(i, p_area);

	_areas_changed();
}

void JoltBody3D::remove_area(JoltArea3D *p_area) {
	areas.erase(p_area);

	_areas_changed();
}

void JoltBody3D::update_area(JoltArea3D *p_area, bool p_priority_changed) {
	if (p_priority_changed) {
		areas.erase(p_area);
		add_area(p_area);
	} else {
		_areas_changed();
	}
}

void JoltBody3D::add_joint(JoltJoint3D *p_joint) {
	joints.push_back(p_joint);

	_joints_changed();
}

void JoltBody3D::remove_joint(JoltJoint3D *p_joint) {
	joints.erase(p_joint);

	_joints_changed();
}

PhysicsDirectBodyState3D *JoltBody3D::get_direct_state() {
	if (direct_state == nullptr) {
		direct_state = memnew(PhysicsDirectBodyState3D(this));
	}

	return direct_state;
}

void JoltBody3D::set_mode(PS3DE::BodyMode p_mode) {
	if (p_mode == mode) {
		return;
	}

	mode = p_mode;

	if (!in_space()) {
		_mode_changed();
		return;
	}

	const JPH::EMotionType motion_type = _get_motion_type();

	if (motion_type == JPH::EMotionType::Static) {
		put_to_sleep();
	}

	jolt_body->SetMotionType(motion_type);

	if (motion_type != JPH::EMotionType::Static) {
		wake_up();
	}

	if (motion_type == JPH::EMotionType::Kinematic) {
		jolt_body->SetLinearVelocity(JPH::Vec3::sZero());
		jolt_body->SetAngularVelocity(JPH::Vec3::sZero());
	}

	linear_surface_velocity = Vector3();
	angular_surface_velocity = Vector3();

	_mode_changed();
}

bool JoltBody3D::is_ccd_enabled() const {
	if (!in_space()) {
		return jolt_settings->mMotionQuality == JPH::EMotionQuality::LinearCast;
	} else {
		return !is_static() && jolt_body->GetMotionProperties()->GetMotionQuality() == JPH::EMotionQuality::LinearCast;
	}
}

void JoltBody3D::set_ccd_enabled(bool p_enabled) {
	const JPH::EMotionQuality motion_quality = p_enabled ? JPH::EMotionQuality::LinearCast : JPH::EMotionQuality::Discrete;

	if (!in_space()) {
		jolt_settings->mMotionQuality = motion_quality;
	} else {
		space->get_body_iface().SetMotionQuality(jolt_body->GetID(), motion_quality);
	}
}

void JoltBody3D::set_mass(float p_mass) {
	if (p_mass != mass) {
		mass = p_mass;
		_update_mass_properties();
	}
}

void JoltBody3D::set_inertia(const Vector3 &p_inertia) {
	if (p_inertia != inertia) {
		inertia = p_inertia;
		_update_mass_properties();
	}
}

float JoltBody3D::get_bounce() const {
	if (!in_space()) {
		return jolt_settings->mRestitution;
	} else {
		return jolt_body->GetRestitution();
	}
}

void JoltBody3D::set_bounce(float p_bounce) {
	if (!in_space()) {
		jolt_settings->mRestitution = p_bounce;
	} else {
		jolt_body->SetRestitution(p_bounce);
	}
}

float JoltBody3D::get_friction() const {
	if (!in_space()) {
		return jolt_settings->mFriction;
	} else {
		return jolt_body->GetFriction();
	}
}

void JoltBody3D::set_friction(float p_friction) {
	if (!in_space()) {
		jolt_settings->mFriction = p_friction;
	} else {
		jolt_body->SetFriction(p_friction);
	}
}

float JoltBody3D::get_gravity_scale() const {
	if (!in_space()) {
		return jolt_settings->mGravityFactor;
	} else {
		return jolt_body->GetMotionPropertiesUnchecked()->GetGravityFactor();
	}
}

void JoltBody3D::set_gravity_scale(float p_scale) {
	if (!in_space()) {
		jolt_settings->mGravityFactor = p_scale;
	} else {
		jolt_body->GetMotionPropertiesUnchecked()->SetGravityFactor(p_scale);
		_update_environmental_properties();
	}
}

void JoltBody3D::set_linear_damp(float p_damp) {
	p_damp = MAX(0.0f, p_damp);

	if (p_damp == linear_damp) {
		return;
	}

	linear_damp = p_damp;

	_update_environmental_properties();
}

void JoltBody3D::set_angular_damp(float p_damp) {
	p_damp = MAX(0.0f, p_damp);

	if (p_damp == angular_damp) {
		return;
	}

	angular_damp = p_damp;

	_update_environmental_properties();
}

void JoltBody3D::set_linear_damp_mode(DampMode p_mode) {
	if (p_mode == linear_damp_mode) {
		return;
	}

	linear_damp_mode = p_mode;

	_update_environmental_properties();
}

void JoltBody3D::set_angular_damp_mode(DampMode p_mode) {
	if (p_mode == angular_damp_mode) {
		return;
	}

	angular_damp_mode = p_mode;

	_update_environmental_properties();
}

bool JoltBody3D::is_axis_locked(PS3DE::BodyAxis p_axis) const {
	return (locked_axes & (uint32_t)p_axis) != 0;
}

void JoltBody3D::set_axis_lock(PS3DE::BodyAxis p_axis, bool p_enabled) {
	const uint32_t previous_locked_axes = locked_axes;

	if (p_enabled) {
		locked_axes |= (uint32_t)p_axis;
	} else {
		locked_axes &= ~(uint32_t)p_axis;
	}

	if (previous_locked_axes != locked_axes) {
		_axis_lock_changed();
	}
}

bool JoltBody3D::can_interact_with(const JoltBody3D &p_other) const {
	return (can_collide_with(p_other) || p_other.can_collide_with(*this)) &&
			!has_collision_exception(p_other.get_rid()) && !p_other.has_collision_exception(rid);
}

bool JoltBody3D::can_interact_with(const JoltSoftBody3D &p_other) const {
	return p_other.can_interact_with(*this);
}

bool JoltBody3D::can_interact_with(const JoltArea3D &p_other) const {
	return p_other.can_interact_with(*this);
}

bool JoltBody3D::reports_all_kinematic_contacts() const { return false; }

void JoltBody3D::add_contact(const JoltBody3D *, float, int, int, const Vector3 &, const Vector3 &, const Vector3 &, const Vector3 &, const Vector3 &, const Vector3 &) {}

void JoltBody3D::_on_wake_up() {}
void JoltBody3D::call_queries() {}
void JoltBody3D::pre_step(float p_step) {
	if (_needs_update_environmental_properties()) {
		_update_environmental_properties();
	}
	if (is_rigid()) {
		_integrate_forces(p_step);
	} else if (is_kinematic()) {
		_move_kinematic(p_step);
	}
	contacts.clear();
	contact_count = 0;
}

// JoltSoftBody3D

namespace {

template <typename TJoltVertex>
void pin_vertices(const JoltSoftBody3D &p_body, const HashSet<int> &p_pinned_vertices, const LocalVector<int> &p_mesh_to_physics, JPH::Array<TJoltVertex> &r_physics_vertices) {
	const int mesh_vertex_count = p_mesh_to_physics.size();
	const int physics_vertex_count = (int)r_physics_vertices.size();

	for (int mesh_index : p_pinned_vertices) {
		ERR_CONTINUE_MSG(mesh_index < 0 || mesh_index >= mesh_vertex_count,
				vformat("Index %d of pinned vertex in soft body '%s' is out of bounds. There are only "
						"%d vertices in the current mesh.",
						mesh_index, p_body.to_string(), mesh_vertex_count));

		const int physics_index = p_mesh_to_physics[mesh_index];
		ERR_CONTINUE_MSG(physics_index < 0 || physics_index >= physics_vertex_count,
				vformat("Index %d of pinned vertex in soft body '%s' is out of bounds. There are only "
						"%d vertices in the current mesh. This should not happen. Please report this.",
						physics_index, p_body.to_string(), physics_vertex_count));

		r_physics_vertices[physics_index].mInvMass = 0.0f;
	}
}

} // namespace

JPH::BroadPhaseLayer JoltSoftBody3D::_get_broad_phase_layer() const {
	return JoltBroadPhaseLayer::BODY_DYNAMIC;
}

JPH::ObjectLayer JoltSoftBody3D::_get_object_layer() const {
	ERR_FAIL_NULL_V(space, 0);

	return space->map_to_object_layer(_get_broad_phase_layer(), collision_layer, collision_mask);
}

void JoltSoftBody3D::_space_changed() {
	_base_space_changed();

	_update_mass();
	_update_pressure();
	_update_damping();
	_update_simulation_precision();
	_update_group_filter();
}

void JoltSoftBody3D::_update_pressure() {
	if (!in_space()) {
		jolt_soft_settings->mPressure = pressure;
		return;
	}

	JPH::SoftBodyMotionProperties &motion_properties = static_cast<JPH::SoftBodyMotionProperties &>(*jolt_body->GetMotionPropertiesUnchecked());
	motion_properties.SetPressure(pressure);
}

void JoltSoftBody3D::_update_simulation_precision() {
	if (!in_space()) {
		jolt_soft_settings->mNumIterations = (JPH::uint32)simulation_precision;
		return;
	}

	JPH::SoftBodyMotionProperties &motion_properties = static_cast<JPH::SoftBodyMotionProperties &>(*jolt_body->GetMotionPropertiesUnchecked());
	motion_properties.SetNumIterations((JPH::uint32)simulation_precision);
}

void JoltSoftBody3D::_try_rebuild() {
	if (space != nullptr) {
		_reset_space();
	}
}

void JoltSoftBody3D::_mesh_changed() { _try_rebuild(); }
void JoltSoftBody3D::_simulation_precision_changed() { wake_up(); }

void JoltSoftBody3D::_mass_changed() {
	_update_mass();
	wake_up();
}

void JoltSoftBody3D::_pressure_changed() {
	_update_pressure();
	wake_up();
}

void JoltSoftBody3D::_damping_changed() {
	_update_damping();
	wake_up();
}

void JoltSoftBody3D::_pins_changed() {
	_update_mass();
	wake_up();
}

void JoltSoftBody3D::_vertices_changed() { wake_up(); }
void JoltSoftBody3D::_exceptions_changed() { _update_group_filter(); }
void JoltSoftBody3D::_motion_changed() { wake_up(); }
void JoltSoftBody3D::_transform_changed() { wake_up(); }
void JoltSoftBody3D::_areas_changed() { wake_up(); }

JoltSoftBody3D::JoltSoftBody3D() :
		JoltObject3D(OBJECT_TYPE_SOFT_BODY) {
	jolt_soft_settings->mRestitution = 0.0f;
	jolt_soft_settings->mFriction = 1.0f;
	jolt_soft_settings->mUpdatePosition = true;
	jolt_soft_settings->mMakeRotationIdentity = false;
}

JoltSoftBody3D::~JoltSoftBody3D() {
	if (jolt_soft_settings != nullptr) {
		delete jolt_soft_settings;
		jolt_soft_settings = nullptr;
	}
}

bool JoltSoftBody3D::can_interact_with(const JoltSoftBody3D &p_other) const {
	return (can_collide_with(p_other) || p_other.can_collide_with(*this)) &&
			!has_collision_exception(p_other.get_rid()) && !p_other.has_collision_exception(rid);
}

bool JoltSoftBody3D::can_interact_with(const JoltArea3D &p_other) const {
	return p_other.can_interact_with(*this);
}

Vector3 JoltSoftBody3D::get_velocity_at_position(const Vector3 &p_position) const {
	return Vector3();
}

void JoltSoftBody3D::pre_step(float p_step) { _apply_environmental_forces(p_step); }

void JoltSoftBody3D::set_mesh(const RID &p_mesh) {
	if (unlikely(mesh == p_mesh)) {
		return;
	}

	mesh = p_mesh;
	_mesh_changed();
}

bool JoltSoftBody3D::is_sleeping() const {
	if (!in_space()) {
		return false;
	} else {
		return !jolt_body->IsActive();
	}
}

void JoltSoftBody3D::apply_vertex_force(int p_index, const Vector3 &p_force) {
	ERR_FAIL_COND_MSG(!in_space(),
			vformat("Failed to apply force to '%s'. Doing so without a physics space is "
					"not supported when using Jolt Physics. If this relates to a node, "
					"try adding the node to a scene tree first.",
					to_string()));

	apply_vertex_impulse(p_index, p_force * space->get_last_step());
}

void JoltSoftBody3D::apply_central_impulse(const Vector3 &p_impulse) {
	ERR_FAIL_COND_MSG(!in_space(),
			vformat("Failed to apply central impulse to '%s'. Doing so without a physics "
					"space is not supported when using Jolt Physics. If this relates to a "
					"node, try adding the node to a scene tree first.",
					to_string()));

	JPH::SoftBodyMotionProperties &motion_properties = static_cast<JPH::SoftBodyMotionProperties &>(*jolt_body->GetMotionPropertiesUnchecked());
	JPH::Array<JPH::SoftBodyVertex> &physics_vertices = motion_properties.GetVertices();

	const JPH::Vec3 impulse = to_jolt(p_impulse) / physics_vertices.size();

	for (JPH::SoftBodyVertex &physics_vertex : physics_vertices) {
		if (physics_vertex.mInvMass > 0.0f) {
			physics_vertex.mVelocity += impulse * physics_vertex.mInvMass;
		}
	}

	_motion_changed();
}

void JoltSoftBody3D::apply_central_force(const Vector3 &p_force) {
	ERR_FAIL_COND_MSG(!in_space(),
			vformat("Failed to apply central force to '%s'. Doing so without a physics "
					"space is not supported when using Jolt Physics. If this relates to a "
					"node, try adding the node to a scene tree first.",
					to_string()));

	jolt_body->AddForce(to_jolt(p_force));

	_motion_changed();
}

void JoltSoftBody3D::set_is_sleeping(bool p_enabled) {
	if (!in_space()) {
		return;
	}

	space->set_is_object_sleeping(jolt_body->GetID(), p_enabled);
}

bool JoltSoftBody3D::is_sleep_allowed() const {
	if (!in_space()) {
		return jolt_soft_settings->mAllowSleeping;
	} else {
		return jolt_body->GetAllowSleeping();
	}
}

void JoltSoftBody3D::set_is_sleep_allowed(bool p_enabled) {
	if (!in_space()) {
		jolt_soft_settings->mAllowSleeping = p_enabled;
	} else {
		jolt_body->SetAllowSleeping(p_enabled);
	}
}

void JoltSoftBody3D::set_simulation_precision(int p_precision) {
	if (unlikely(simulation_precision == p_precision)) {
		return;
	}

	simulation_precision = MAX(p_precision, 0);

	_simulation_precision_changed();
}

void JoltSoftBody3D::set_mass(float p_mass) {
	ERR_FAIL_COND(p_mass <= 0.0);

	if (unlikely(mass == p_mass)) {
		return;
	}

	mass = p_mass;

	_mass_changed();
}

float JoltSoftBody3D::get_stiffness_coefficient() const { return stiffness_coefficient; }

void JoltSoftBody3D::set_stiffness_coefficient(float p_coefficient) {
	stiffness_coefficient = CLAMP(p_coefficient, 0.0f, 1.0f);
}

float JoltSoftBody3D::get_shrinking_factor() const { return shrinking_factor; }

void JoltSoftBody3D::set_shrinking_factor(float p_shrinking_factor) {
	shrinking_factor = p_shrinking_factor;
}

void JoltSoftBody3D::set_pressure(float p_pressure) {
	if (unlikely(pressure == p_pressure)) {
		return;
	}

	pressure = MAX(p_pressure, 0.0f);

	_pressure_changed();
}

void JoltSoftBody3D::set_linear_damping(float p_damping) {
	if (unlikely(linear_damping == p_damping)) {
		return;
	}

	linear_damping = MAX(p_damping, 0.0f);

	_damping_changed();
}

float JoltSoftBody3D::get_drag() const { return 0.0f; }
void JoltSoftBody3D::set_drag(float p_drag) {}

Transform3D JoltSoftBody3D::get_transform() const {
	return Transform3D();
}

void JoltSoftBody3D::set_transform(const Transform3D &p_transform) {
	ERR_FAIL_COND_MSG(!in_space(),
			vformat("Failed to set transform for '%s'. Doing so without a physics space "
					"is not supported when using Jolt Physics. If this relates to a node, "
					"try adding the node to a scene tree first.",
					to_string()));

	const JPH::Mat44 relative_transform = to_jolt(p_transform.orthonormalized());

	JPH::BodyInterface &body_iface = space->get_body_iface();
	body_iface.SetPosition(jolt_body->GetID(), jolt_body->GetPosition() + relative_transform.GetTranslation(), JPH::EActivation::DontActivate);

	JPH::SoftBodyMotionProperties &motion_properties = static_cast<JPH::SoftBodyMotionProperties &>(*jolt_body->GetMotionPropertiesUnchecked());
	JPH::Array<JPH::SoftBodyVertex> &physics_vertices = motion_properties.GetVertices();

	for (JPH::SoftBodyVertex &vertex : physics_vertices) {
		vertex.mPosition = vertex.mPreviousPosition = relative_transform.Multiply3x3(vertex.mPosition);
		vertex.mVelocity = JPH::Vec3::sZero();
	}

	_transform_changed();
}

AABB JoltSoftBody3D::get_bounds() const {
	ERR_FAIL_COND_V_MSG(!in_space(), AABB(),
			vformat("Failed to retrieve world bounds of '%s'. Doing so without a physics space is not "
					"supported when using Jolt Physics. If this relates to a node, try adding the node "
					"to a scene tree first.",
					to_string()));
	return to_godot(jolt_body->GetWorldSpaceBounds());
}

void JoltSoftBody3D::_update_mass() {}
void JoltSoftBody3D::_update_damping() {}
void JoltSoftBody3D::_update_group_filter() {}
bool JoltSoftBody3D::has_collision_exception(const RID &) const { return false; }
void JoltSoftBody3D::apply_vertex_impulse(int, const Vector3 &) {}
void JoltSoftBody3D::update_rendering_server(PhysicsServer3DRenderingServerHandler *) {}
void JoltSoftBody3D::unpin_vertex(int) {}
void JoltSoftBody3D::unpin_all_vertices() {}
void JoltSoftBody3D::set_vertex_position(int, const Vector3 &) {}
void JoltSoftBody3D::remove_collision_exception(const RID &) {}
void JoltSoftBody3D::remove_area(JoltArea3D *) {}
void JoltSoftBody3D::pin_vertex(int) {}
bool JoltSoftBody3D::is_vertex_pinned(int) const { return false; }
Vector3 JoltSoftBody3D::get_vertex_position(int) { return Vector3(); }
bool JoltSoftBody3D::can_interact_with(const JoltBody3D &) const { return false; }
void JoltSoftBody3D::_apply_environmental_forces(float) {}
void JoltSoftBody3D::add_collision_exception(const RID &) {}
void JoltSoftBody3D::add_area(JoltArea3D *) {}
void JoltSoftBody3D::_add_to_space() {}
void JoltSoftBody3D::_space_changing() {}

// PhysicsDirectBodyState3D

PhysicsDirectBodyState3D::PhysicsDirectBodyState3D(JoltBody3D *p_body) :
		body(p_body) {}

Vector3 PhysicsDirectBodyState3D::get_total_gravity() const {
	ERR_FAIL_NULL_V(body, Vector3());
	return body->get_total_gravity();
}

real_t PhysicsDirectBodyState3D::get_total_angular_damp() const {
	ERR_FAIL_NULL_V(body, 0.0);
	return (real_t)body->get_total_angular_damp();
}

real_t PhysicsDirectBodyState3D::get_total_linear_damp() const {
	ERR_FAIL_NULL_V(body, 0.0);
	return (real_t)body->get_total_linear_damp();
}

Vector3 PhysicsDirectBodyState3D::get_center_of_mass() const {
	ERR_FAIL_NULL_V(body, Vector3());
	return body->get_center_of_mass_relative();
}

Vector3 PhysicsDirectBodyState3D::get_center_of_mass_local() const {
	ERR_FAIL_NULL_V(body, Vector3());
	return body->get_center_of_mass_local();
}

Basis PhysicsDirectBodyState3D::get_principal_inertia_axes() const {
	ERR_FAIL_NULL_V(body, Basis());
	return body->get_principal_inertia_axes();
}

real_t PhysicsDirectBodyState3D::get_inverse_mass() const {
	ERR_FAIL_NULL_V(body, 0.0);
	return 1.0 / body->get_mass();
}

Vector3 PhysicsDirectBodyState3D::get_inverse_inertia() const {
	ERR_FAIL_NULL_V(body, Vector3());
	return body->get_inverse_inertia();
}

Basis PhysicsDirectBodyState3D::get_inverse_inertia_tensor() const {
	ERR_FAIL_NULL_V(body, Basis());
	return body->get_inverse_inertia_tensor();
}

Vector3 PhysicsDirectBodyState3D::get_linear_velocity() const {
	ERR_FAIL_NULL_V(body, Vector3());
	return body->get_linear_velocity();
}

void PhysicsDirectBodyState3D::set_linear_velocity(const Vector3 &p_velocity) {
	ERR_FAIL_NULL(body);
	body->set_linear_velocity(p_velocity);
}

Vector3 PhysicsDirectBodyState3D::get_angular_velocity() const {
	ERR_FAIL_NULL_V(body, Vector3());
	return body->get_angular_velocity();
}

void PhysicsDirectBodyState3D::set_angular_velocity(const Vector3 &p_velocity) {
	ERR_FAIL_NULL(body);
	body->set_angular_velocity(p_velocity);
}

void PhysicsDirectBodyState3D::set_transform(const Transform3D &p_transform) {
	ERR_FAIL_NULL(body);
	body->set_transform(p_transform);
}

Transform3D PhysicsDirectBodyState3D::get_transform() const {
	ERR_FAIL_NULL_V(body, Transform3D());
	return body->get_transform_scaled();
}

Vector3 PhysicsDirectBodyState3D::get_velocity_at_local_position(const Vector3 &p_local_position) const {
	ERR_FAIL_NULL_V(body, Vector3());
	return body->get_velocity_at_position(body->get_position() + p_local_position);
}

void PhysicsDirectBodyState3D::apply_central_impulse(const Vector3 &p_impulse) {
	ERR_FAIL_NULL(body);
	body->apply_central_impulse(p_impulse);
}

void PhysicsDirectBodyState3D::apply_impulse(const Vector3 &p_impulse, const Vector3 &p_position) {
	ERR_FAIL_NULL(body);
	body->apply_impulse(p_impulse, p_position);
}

void PhysicsDirectBodyState3D::apply_torque_impulse(const Vector3 &p_impulse) {
	ERR_FAIL_NULL(body);
	body->apply_torque_impulse(p_impulse);
}

void PhysicsDirectBodyState3D::apply_central_force(const Vector3 &p_force) {
	ERR_FAIL_NULL(body);
	body->apply_central_force(p_force);
}

void PhysicsDirectBodyState3D::apply_force(const Vector3 &p_force, const Vector3 &p_position) {
	ERR_FAIL_NULL(body);
	body->apply_force(p_force, p_position);
}

void PhysicsDirectBodyState3D::apply_torque(const Vector3 &p_torque) {
	ERR_FAIL_NULL(body);
	body->apply_torque(p_torque);
}

void PhysicsDirectBodyState3D::add_constant_central_force(const Vector3 &p_force) {
	ERR_FAIL_NULL(body);
	body->add_constant_central_force(p_force);
}

void PhysicsDirectBodyState3D::add_constant_force(const Vector3 &p_force, const Vector3 &p_position) {
	ERR_FAIL_NULL(body);
	body->add_constant_force(p_force, p_position);
}

void PhysicsDirectBodyState3D::add_constant_torque(const Vector3 &p_torque) {
	ERR_FAIL_NULL(body);
	body->add_constant_torque(p_torque);
}

Vector3 PhysicsDirectBodyState3D::get_constant_force() const {
	ERR_FAIL_NULL_V(body, Vector3());
	return body->get_constant_force();
}

void PhysicsDirectBodyState3D::set_constant_force(const Vector3 &p_force) {
	ERR_FAIL_NULL(body);
	body->set_constant_force(p_force);
}

Vector3 PhysicsDirectBodyState3D::get_constant_torque() const {
	ERR_FAIL_NULL_V(body, Vector3());
	return body->get_constant_torque();
}

void PhysicsDirectBodyState3D::set_constant_torque(const Vector3 &p_torque) {
	ERR_FAIL_NULL(body);
	body->set_constant_torque(p_torque);
}

bool PhysicsDirectBodyState3D::is_sleeping() const {
	ERR_FAIL_NULL_V(body, false);
	return body->is_sleeping();
}

void PhysicsDirectBodyState3D::set_sleep_state(bool p_enabled) {
	ERR_FAIL_NULL(body);
	body->set_is_sleeping(p_enabled);
}

void PhysicsDirectBodyState3D::set_collision_layer(uint32_t p_layer) {
	ERR_FAIL_NULL(body);
	body->set_collision_layer(p_layer);
}

uint32_t PhysicsDirectBodyState3D::get_collision_layer() const {
	ERR_FAIL_NULL_V(body, 0);
	return body->get_collision_layer();
}

void PhysicsDirectBodyState3D::set_collision_mask(uint32_t p_mask) {
	ERR_FAIL_NULL(body);
	body->set_collision_mask(p_mask);
}

uint32_t PhysicsDirectBodyState3D::get_collision_mask() const {
	ERR_FAIL_NULL_V(body, 0);
	return body->get_collision_mask();
}

int PhysicsDirectBodyState3D::get_contact_count() const {
	ERR_FAIL_NULL_V(body, 0);
	return body->get_contact_count();
}

Vector3 PhysicsDirectBodyState3D::get_contact_local_position(int p_contact_idx) const {
	ERR_FAIL_NULL_V(body, Vector3());
	ERR_FAIL_INDEX_V(p_contact_idx, (int)body->get_contact_count(), Vector3());
	return body->get_contact(p_contact_idx).position;
}

Vector3 PhysicsDirectBodyState3D::get_contact_local_normal(int p_contact_idx) const {
	ERR_FAIL_NULL_V(body, Vector3());
	ERR_FAIL_INDEX_V(p_contact_idx, (int)body->get_contact_count(), Vector3());
	return body->get_contact(p_contact_idx).normal;
}

Vector3 PhysicsDirectBodyState3D::get_contact_impulse(int p_contact_idx) const {
	ERR_FAIL_NULL_V(body, Vector3());
	ERR_FAIL_INDEX_V(p_contact_idx, (int)body->get_contact_count(), Vector3());
	return body->get_contact(p_contact_idx).impulse;
}

int PhysicsDirectBodyState3D::get_contact_local_shape(int p_contact_idx) const {
	ERR_FAIL_NULL_V(body, 0);
	ERR_FAIL_INDEX_V(p_contact_idx, (int)body->get_contact_count(), 0);
	return body->get_contact(p_contact_idx).shape_index;
}

Vector3 PhysicsDirectBodyState3D::get_contact_local_velocity_at_position(int p_contact_idx) const {
	ERR_FAIL_NULL_V(body, Vector3());
	ERR_FAIL_INDEX_V(p_contact_idx, (int)body->get_contact_count(), Vector3());
	return body->get_contact(p_contact_idx).velocity;
}

RID PhysicsDirectBodyState3D::get_contact_collider(int p_contact_idx) const {
	ERR_FAIL_NULL_V(body, RID());
	ERR_FAIL_INDEX_V(p_contact_idx, (int)body->get_contact_count(), RID());
	return body->get_contact(p_contact_idx).collider_rid;
}

Vector3 PhysicsDirectBodyState3D::get_contact_collider_position(int p_contact_idx) const {
	ERR_FAIL_NULL_V(body, Vector3());
	ERR_FAIL_INDEX_V(p_contact_idx, (int)body->get_contact_count(), Vector3());
	return body->get_contact(p_contact_idx).collider_position;
}

int PhysicsDirectBodyState3D::get_contact_collider_shape(int p_contact_idx) const {
	ERR_FAIL_NULL_V(body, 0);
	ERR_FAIL_INDEX_V(p_contact_idx, (int)body->get_contact_count(), 0);
	return body->get_contact(p_contact_idx).collider_shape_index;
}

Vector3 PhysicsDirectBodyState3D::get_contact_collider_velocity_at_position(int p_contact_idx) const {
	ERR_FAIL_NULL_V(body, Vector3());
	ERR_FAIL_INDEX_V(p_contact_idx, (int)body->get_contact_count(), Vector3());
	return body->get_contact(p_contact_idx).collider_velocity;
}

real_t PhysicsDirectBodyState3D::get_step() const {
	ERR_FAIL_NULL_V(body, 0.0);
	ERR_FAIL_NULL_V(body->get_space(), 0.0);
	return (real_t)body->get_space()->get_last_step();
}

void PhysicsDirectBodyState3D::integrate_forces() {
	ERR_FAIL_NULL(body);
	const float step = (float)get_step();

	Vector3 linear_velocity = get_linear_velocity();
	Vector3 angular_velocity = get_angular_velocity();

	linear_velocity *= MAX(1.0f - (float)get_total_linear_damp() * step, 0.0f);
	angular_velocity *= MAX(1.0f - (float)get_total_angular_damp() * step, 0.0f);

	linear_velocity += get_total_gravity() * step;

	set_linear_velocity(linear_velocity);
	set_angular_velocity(angular_velocity);
}

PhysicsDirectSpaceState3D *PhysicsDirectBodyState3D::get_space_state() {
	ERR_FAIL_NULL_V(body, nullptr);
	ERR_FAIL_NULL_V(body->get_space(), nullptr);
	return body->get_space()->get_direct_state();
}
#endif // defined(MODULE_JOLT_PHYSICS_ENABLED)
void physics_3d_sync_shape_params(RID p_shape, int p_type, const Plane& p_plane, float p_length,
	bool p_slide_on_slope, float p_radius, float p_height, const Vector3& p_size,
	const Vector<Vector3>& p_points, const Vector<Vector3>& p_faces, bool p_backface_collision,
	const Vector<real_t>& p_map_data, int p_map_width, int p_map_depth)
{
	JoltShape3D** sh_ptr = s_jolt_shapes_3d.getptr(p_shape);
	if (!sh_ptr || !(*sh_ptr)) {
		return;
	}
	JoltShape3D* sh = *sh_ptr;
	switch (p_type) {
	case 0: // SHAPE_WORLD_BOUNDARY
		sh->set_plane(p_plane);
		break;
	case 1: // SHAPE_SEPARATION_RAY
		sh->set_ray_length(p_length);
		sh->set_slide_on_slope(p_slide_on_slope);
		break;
	case 2: // SHAPE_SPHERE
		sh->set_radius(p_radius);
		break;
	case 3: // SHAPE_BOX
		sh->set_half_extents(p_size * 0.5f);
		break;
	case 4: // SHAPE_CAPSULE
	case 5: // SHAPE_CYLINDER
		sh->set_radius(p_radius);
		sh->set_height(p_height);
		break;
	case 6: // SHAPE_CONVEX_POLYGON
		sh->set_vertices(p_points);
		break;
	case 7: // SHAPE_CONCAVE_POLYGON
		sh->set_vertices(p_faces);
		sh->set_back_face_collision(p_backface_collision);
		break;
	case 8: // SHAPE_HEIGHTMAP
		sh->set_heightmap(p_map_data, p_map_width, p_map_depth);
		break;
	default:
		break;
	}
}

#endif // PHYSICS_3D_DISABLED

