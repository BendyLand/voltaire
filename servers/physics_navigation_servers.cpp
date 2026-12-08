/**************************************************************************/
/*  physics_navigation_servers.cpp                                        */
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

#include "core/typedefs.h"
#include "core/version_generated.gen.h"
#include "core/os/memory.h"
#include "core/os/mutex.h"
#include "core/os/condition_variable.h"
#include "core/os/os.h"
#include "core/string/ustring.h"
#include "core/math/vector2.h"
#include "core/templates/rb_set.h"
#include "core/io/file_access.h"
#include "core/io/net_socket.h"
#include "core/io/packet_peer_dtls.h"
#include "core/io/packet_peer_udp.h"
#include "core/io/ip.h"
#include "servers/display/display_server.h"
#include "scene/main/scene_tree.h"

#ifndef PHYSICS_2D_DISABLED

#include "servers/display/display_server.h"

#define FLUSH_QUERY_CHECK(m_object)                                                                \
	ERR_FAIL_COND_MSG(m_object->get_space() && flushing_queries,                                   \
		"Can't change this state while flushing queries. Use call_deferred() or set_deferred() "   \
		"to change monitoring state instead.");

static HashMap<RID, GodotShape2D*> s_godot_shapes_2d;

RID GodotPhysicsServer2D::_shape_create(PS2DE::ShapeType p_shape)
{
	ERR_FAIL_COND_V(p_shape == PS2DE::SHAPE_CUSTOM, RID());

	GodotShape2D* shape = memnew(GodotShape2D(p_shape));

	RID id = shape_owner.make_rid(shape);
	shape->set_self(id);
	s_godot_shapes_2d[id] = shape;

	return id;
}

void physics_2d_sync_shape_params(RID p_shape, int p_type, const Vector2& p_normal,
	real_t p_distance, real_t p_length, bool p_slide_on_slope, const Vector2& p_a,
	const Vector2& p_b, real_t p_radius, real_t p_height, const Size2& p_size,
	const Vector<Vector2>& p_points, const Vector<Vector2>& p_segments)
{
	GodotShape2D** sh_ptr = s_godot_shapes_2d.getptr(p_shape);
	if (!sh_ptr || !(*sh_ptr)) {
		return;
	}
	GodotShape2D* sh = *sh_ptr;
	switch (p_type) {
	case 0: // SHAPE_WORLD_BOUNDARY
		sh->set_world_boundary(p_normal, p_distance);
		break;
	case 1: // SHAPE_SEPARATION_RAY
		sh->set_separation_ray(p_length, p_slide_on_slope);
		break;
	case 2: // SHAPE_SEGMENT
		sh->set_segment(p_a, p_b);
		break;
	case 3: // SHAPE_CIRCLE
		sh->set_circle(p_radius);
		break;
	case 4: // SHAPE_RECTANGLE
		sh->set_rectangle(p_size * 0.5f);
		break;
	case 5: // SHAPE_CAPSULE
		sh->set_capsule(p_height, p_radius);
		break;
	case 6: // SHAPE_CONVEX_POLYGON
		sh->set_convex_polygon(p_points);
		break;
	case 7: // SHAPE_CONCAVE_POLYGON
		sh->set_concave_polygon(p_segments);
		break;
	default:
		break;
	}
}

RID GodotPhysicsServer2D::world_boundary_shape_create()
{
	return _shape_create(PS2DE::SHAPE_WORLD_BOUNDARY);
}

RID GodotPhysicsServer2D::separation_ray_shape_create()
{
	return _shape_create(PS2DE::SHAPE_SEPARATION_RAY);
}

RID GodotPhysicsServer2D::segment_shape_create() { return _shape_create(PS2DE::SHAPE_SEGMENT); }

RID GodotPhysicsServer2D::circle_shape_create() { return _shape_create(PS2DE::SHAPE_CIRCLE); }

RID GodotPhysicsServer2D::rectangle_shape_create() { return _shape_create(PS2DE::SHAPE_RECTANGLE); }

RID GodotPhysicsServer2D::capsule_shape_create() { return _shape_create(PS2DE::SHAPE_CAPSULE); }

RID GodotPhysicsServer2D::convex_polygon_shape_create()
{
	return _shape_create(PS2DE::SHAPE_CONVEX_POLYGON);
}

RID GodotPhysicsServer2D::concave_polygon_shape_create()
{
	return _shape_create(PS2DE::SHAPE_CONCAVE_POLYGON);
}

void GodotPhysicsServer2D::shape_set_custom_solver_bias(RID p_shape, real_t p_bias)
{
	GodotShape2D* shape = shape_owner.get_or_null(p_shape);
	ERR_FAIL_NULL(shape);
	shape->set_custom_bias(p_bias);
}

PS2DE::ShapeType GodotPhysicsServer2D::shape_get_type(RID p_shape) const
{
	const GodotShape2D* shape = shape_owner.get_or_null(p_shape);
	ERR_FAIL_NULL_V(shape, PS2DE::SHAPE_CUSTOM);
	return shape->get_type();
}

real_t GodotPhysicsServer2D::shape_get_custom_solver_bias(RID p_shape) const
{
	const GodotShape2D* shape = shape_owner.get_or_null(p_shape);
	ERR_FAIL_NULL_V(shape, 0);
	return shape->get_custom_bias();
}

void GodotPhysicsServer2D::_shape_col_cbk(
	const Vector2& p_point_A, const Vector2& p_point_B, void* p_userdata)
{
	CollCbkData* cbk = static_cast<CollCbkData*>(p_userdata);

	if (cbk->second.first[0] == 0) {
		return;
	}

	Vector2 rel_dir = (p_point_A - p_point_B);
	real_t rel_length2 = rel_dir.length_squared();
	if (cbk->first.first != Vector2()) {
		if (cbk->first.second < 10e20) {
			if (rel_length2 > cbk->first.second * cbk->first.second ||
				(rel_length2 > CMP_EPSILON &&
					cbk->first.first.dot(rel_dir.normalized()) < CMP_EPSILON)) {
				cbk->second.first[3]++;
				return;
			}
		}
		else {
			if (rel_length2 > 0 && cbk->first.first.dot(rel_dir.normalized()) < CMP_EPSILON) {
				return;
			}
		}
	}

	if (cbk->second.first[1] == cbk->second.first[0]) {
		// find least deep
		real_t min_depth = 1e20;
		int min_depth_idx = 0;
		for (int i = 0; i < cbk->second.first[1]; i++) {
			real_t d = cbk->second.second[i * 2 + 0].distance_squared_to(cbk->second.second[i * 2 + 1]);
			if (d < min_depth) {
				min_depth = d;
				min_depth_idx = i;
			}
		}

		if (rel_length2 < min_depth) {
			return;
		}
		cbk->second.second[min_depth_idx * 2 + 0] = p_point_A;
		cbk->second.second[min_depth_idx * 2 + 1] = p_point_B;
		cbk->second.first[2]++;

	}
	else {
		cbk->second.second[cbk->second.first[1] * 2 + 0] = p_point_A;
		cbk->second.second[cbk->second.first[1] * 2 + 1] = p_point_B;
		cbk->second.first[1]++;
		cbk->second.first[2]++;
	}
}

bool GodotPhysicsServer2D::shape_collide(RID p_shape_A, const Transform2D& p_xform_A,
	const Vector2& p_motion_A, RID p_shape_B, const Transform2D& p_xform_B,
	const Vector2& p_motion_B, Vector2* r_results, int p_result_max, int& r_result_count)
{
	GodotShape2D* shape_A = shape_owner.get_or_null(p_shape_A);
	ERR_FAIL_NULL_V(shape_A, false);
	GodotShape2D* shape_B = shape_owner.get_or_null(p_shape_B);
	ERR_FAIL_NULL_V(shape_B, false);

	if (p_result_max == 0) {
		return GodotCollisionSolver2D::solve(
			shape_A, p_xform_A, p_motion_A, shape_B, p_xform_B, p_motion_B, nullptr, nullptr);
	}

	CollCbkData cbk = {{Vector2(), 0.0}, {{p_result_max, 0, 0, 0}, r_results}};

	bool res = GodotCollisionSolver2D::solve(
		shape_A, p_xform_A, p_motion_A, shape_B, p_xform_B, p_motion_B, _shape_col_cbk, &cbk);
	r_result_count = cbk.second.first[1];
	return res;
}

RID GodotPhysicsServer2D::space_create()
{
	GodotSpace2D* space = memnew(GodotSpace2D);
	RID id = space_owner.make_rid(space);
	space->set_self(id);
	RID area_id = area_create();
	GodotArea2D* area = area_owner.get_or_null(area_id);
	ERR_FAIL_NULL_V(area, RID());
	space->set_default_area(area);
	area->set_space(space);
	area->set_priority(-1);
	area->set_gravity(980.0);
	area->set_gravity_vector(Vector2(0, 1));

	return id;
}

void GodotPhysicsServer2D::space_set_active(RID p_space, bool p_active)
{
	GodotSpace2D* space = space_owner.get_or_null(p_space);
	ERR_FAIL_NULL(space);
	if (p_active) {
		active_spaces.insert(space);
	}
	else {
		active_spaces.erase(space);
	}
}

bool GodotPhysicsServer2D::space_is_active(RID p_space) const
{
	GodotSpace2D* space = space_owner.get_or_null(p_space);
	ERR_FAIL_NULL_V(space, false);

	return active_spaces.has(space);
}

void GodotPhysicsServer2D::space_set_param(
	RID p_space, PS2DE::SpaceParameter p_param, real_t p_value)
{
	GodotSpace2D* space = space_owner.get_or_null(p_space);
	ERR_FAIL_NULL(space);

	space->set_param(p_param, p_value);
}

real_t GodotPhysicsServer2D::space_get_param(RID p_space, PS2DE::SpaceParameter p_param) const
{
	const GodotSpace2D* space = space_owner.get_or_null(p_space);
	ERR_FAIL_NULL_V(space, 0);
	return space->get_param(p_param);
}

void GodotPhysicsServer2D::space_set_debug_contacts(RID p_space, int p_max_contacts)
{
	GodotSpace2D* space = space_owner.get_or_null(p_space);
	ERR_FAIL_NULL(space);
	space->set_debug_contacts(p_max_contacts);
}

Vector<Vector2> GodotPhysicsServer2D::space_get_contacts(RID p_space) const
{
	GodotSpace2D* space = space_owner.get_or_null(p_space);
	ERR_FAIL_NULL_V(space, Vector<Vector2>());
	return space->get_debug_contacts();
}

int GodotPhysicsServer2D::space_get_contact_count(RID p_space) const
{
	GodotSpace2D* space = space_owner.get_or_null(p_space);
	ERR_FAIL_NULL_V(space, 0);
	return space->get_debug_contact_count();
}

PhysicsDirectSpaceState2D* GodotPhysicsServer2D::space_get_direct_state(RID p_space)
{
	GodotSpace2D* space = space_owner.get_or_null(p_space);
	ERR_FAIL_NULL_V(space, nullptr);
	ERR_FAIL_COND_V_MSG((using_threads && !doing_sync) || space->is_locked(), nullptr,
		"Space state is inaccessible right now, wait for iteration or physics process "
		"notification.");

	return space->get_direct_state();
}

RID GodotPhysicsServer2D::area_create()
{
	GodotArea2D* area = memnew(GodotArea2D);
	RID rid = area_owner.make_rid(area);
	area->set_self(rid);
	return rid;
}

void GodotPhysicsServer2D::area_set_space(RID p_area, RID p_space)
{
	GodotArea2D* area = area_owner.get_or_null(p_area);
	ERR_FAIL_NULL(area);

	GodotSpace2D* space = nullptr;
	if (p_space.is_valid()) {
		space = space_owner.get_or_null(p_space);
		ERR_FAIL_NULL(space);
	}

	if (area->get_space() == space) {
		return; // pointless
	}

	area->clear_constraints();
	area->set_space(space);
}

RID GodotPhysicsServer2D::area_get_space(RID p_area) const
{
	GodotArea2D* area = area_owner.get_or_null(p_area);
	ERR_FAIL_NULL_V(area, RID());

	GodotSpace2D* space = area->get_space();
	if (!space) {
		return RID();
	}
	return space->get_self();
}

void GodotPhysicsServer2D::area_add_shape(
	RID p_area, RID p_shape, const Transform2D& p_transform, bool p_disabled)
{
	GodotArea2D* area = area_owner.get_or_null(p_area);
	ERR_FAIL_NULL(area);

	GodotShape2D* shape = shape_owner.get_or_null(p_shape);
	ERR_FAIL_NULL(shape);

	area->add_shape(shape, p_transform, p_disabled);
}

void GodotPhysicsServer2D::area_set_shape(RID p_area, int p_shape_idx, RID p_shape)
{
	GodotArea2D* area = area_owner.get_or_null(p_area);
	ERR_FAIL_NULL(area);

	GodotShape2D* shape = shape_owner.get_or_null(p_shape);
	ERR_FAIL_NULL(shape);
	ERR_FAIL_COND(!shape->is_configured());

	area->set_shape(p_shape_idx, shape);
}

void GodotPhysicsServer2D::area_set_shape_transform(
	RID p_area, int p_shape_idx, const Transform2D& p_transform)
{
	GodotArea2D* area = area_owner.get_or_null(p_area);
	ERR_FAIL_NULL(area);

	area->set_shape_transform(p_shape_idx, p_transform);
}

void GodotPhysicsServer2D::area_set_shape_disabled(RID p_area, int p_shape, bool p_disabled)
{
	GodotArea2D* area = area_owner.get_or_null(p_area);
	ERR_FAIL_NULL(area);
	ERR_FAIL_INDEX(p_shape, area->get_shape_count());
	FLUSH_QUERY_CHECK(area);

	area->set_shape_disabled(p_shape, p_disabled);
}

int GodotPhysicsServer2D::area_get_shape_count(RID p_area) const
{
	GodotArea2D* area = area_owner.get_or_null(p_area);
	ERR_FAIL_NULL_V(area, -1);

	return area->get_shape_count();
}

RID GodotPhysicsServer2D::area_get_shape(RID p_area, int p_shape_idx) const
{
	GodotArea2D* area = area_owner.get_or_null(p_area);
	ERR_FAIL_NULL_V(area, RID());

	GodotShape2D* shape = area->get_shape(p_shape_idx);
	ERR_FAIL_NULL_V(shape, RID());

	return shape->get_self();
}

Transform2D GodotPhysicsServer2D::area_get_shape_transform(RID p_area, int p_shape_idx) const
{
	GodotArea2D* area = area_owner.get_or_null(p_area);
	ERR_FAIL_NULL_V(area, Transform2D());

	return area->get_shape_transform(p_shape_idx);
}

void GodotPhysicsServer2D::area_remove_shape(RID p_area, int p_shape_idx)
{
	GodotArea2D* area = area_owner.get_or_null(p_area);
	ERR_FAIL_NULL(area);

	area->remove_shape(p_shape_idx);
}

void GodotPhysicsServer2D::area_clear_shapes(RID p_area)
{
	GodotArea2D* area = area_owner.get_or_null(p_area);
	ERR_FAIL_NULL(area);

	while (area->get_shape_count()) {
		area->remove_shape(0);
	}
}

void GodotPhysicsServer2D::area_set_transform(RID p_area, const Transform2D& p_transform)
{
	GodotArea2D* area = area_owner.get_or_null(p_area);
	ERR_FAIL_NULL(area);
	area->set_transform(p_transform);
}

Transform2D GodotPhysicsServer2D::area_get_transform(RID p_area) const
{
	GodotArea2D* area = area_owner.get_or_null(p_area);
	ERR_FAIL_NULL_V(area, Transform2D());

	return area->get_transform();
}

void GodotPhysicsServer2D::area_set_pickable(RID p_area, bool p_pickable)
{
	GodotArea2D* area = area_owner.get_or_null(p_area);
	ERR_FAIL_NULL(area);
	area->set_pickable(p_pickable);
}

void GodotPhysicsServer2D::area_set_monitorable(RID p_area, bool p_monitorable)
{
	GodotArea2D* area = area_owner.get_or_null(p_area);
	ERR_FAIL_NULL(area);
	FLUSH_QUERY_CHECK(area);

	area->set_monitorable(p_monitorable);
}

void GodotPhysicsServer2D::area_set_collision_layer(RID p_area, uint32_t p_layer)
{
	GodotArea2D* area = area_owner.get_or_null(p_area);
	ERR_FAIL_NULL(area);

	area->set_collision_layer(p_layer);
}

uint32_t GodotPhysicsServer2D::area_get_collision_layer(RID p_area) const
{
	GodotArea2D* area = area_owner.get_or_null(p_area);
	ERR_FAIL_NULL_V(area, 0);

	return area->get_collision_layer();
}

void GodotPhysicsServer2D::area_set_collision_mask(RID p_area, uint32_t p_mask)
{
	GodotArea2D* area = area_owner.get_or_null(p_area);
	ERR_FAIL_NULL(area);

	area->set_collision_mask(p_mask);
}

uint32_t GodotPhysicsServer2D::area_get_collision_mask(RID p_area) const
{
	GodotArea2D* area = area_owner.get_or_null(p_area);
	ERR_FAIL_NULL_V(area, 0);

	return area->get_collision_mask();
}

/* BODY API */

RID GodotPhysicsServer2D::body_create()
{
	GodotBody2D* body = memnew(GodotBody2D);
	RID rid = body_owner.make_rid(body);
	body->set_self(rid);
	return rid;
}

void GodotPhysicsServer2D::body_set_space(RID p_body, RID p_space)
{
	GodotBody2D* body = body_owner.get_or_null(p_body);
	ERR_FAIL_NULL(body);
	GodotSpace2D* space = nullptr;
	if (p_space.is_valid()) {
		space = space_owner.get_or_null(p_space);
		ERR_FAIL_NULL(space);
	}

	if (body->get_space() == space) {
		return; // pointless
	}

	body->clear_constraint_list();
	body->set_space(space);
}

RID GodotPhysicsServer2D::body_get_space(RID p_body) const
{
	GodotBody2D* body = body_owner.get_or_null(p_body);
	ERR_FAIL_NULL_V(body, RID());

	GodotSpace2D* space = body->get_space();
	if (!space) {
		return RID();
	}
	return space->get_self();
}

void GodotPhysicsServer2D::body_set_mode(RID p_body, PS2DE::BodyMode p_mode)
{
	GodotBody2D* body = body_owner.get_or_null(p_body);
	ERR_FAIL_NULL(body);
	FLUSH_QUERY_CHECK(body);

	body->set_mode(p_mode);
}

PS2DE::BodyMode GodotPhysicsServer2D::body_get_mode(RID p_body) const
{
	GodotBody2D* body = body_owner.get_or_null(p_body);
	ERR_FAIL_NULL_V(body, PS2DE::BODY_MODE_STATIC);

	return body->get_mode();
}

void GodotPhysicsServer2D::body_add_shape(
	RID p_body, RID p_shape, const Transform2D& p_transform, bool p_disabled)
{
	GodotBody2D* body = body_owner.get_or_null(p_body);
	ERR_FAIL_NULL(body);

	GodotShape2D* shape = shape_owner.get_or_null(p_shape);
	ERR_FAIL_NULL(shape);

	body->add_shape(shape, p_transform, p_disabled);
}

void GodotPhysicsServer2D::body_set_shape(RID p_body, int p_shape_idx, RID p_shape)
{
	GodotBody2D* body = body_owner.get_or_null(p_body);
	ERR_FAIL_NULL(body);

	GodotShape2D* shape = shape_owner.get_or_null(p_shape);
	ERR_FAIL_NULL(shape);
	ERR_FAIL_COND(!shape->is_configured());

	body->set_shape(p_shape_idx, shape);
}

void GodotPhysicsServer2D::body_set_shape_transform(
	RID p_body, int p_shape_idx, const Transform2D& p_transform)
{
	GodotBody2D* body = body_owner.get_or_null(p_body);
	ERR_FAIL_NULL(body);

	body->set_shape_transform(p_shape_idx, p_transform);
}

int GodotPhysicsServer2D::body_get_shape_count(RID p_body) const
{
	GodotBody2D* body = body_owner.get_or_null(p_body);
	ERR_FAIL_NULL_V(body, -1);

	return body->get_shape_count();
}

RID GodotPhysicsServer2D::body_get_shape(RID p_body, int p_shape_idx) const
{
	GodotBody2D* body = body_owner.get_or_null(p_body);
	ERR_FAIL_NULL_V(body, RID());

	GodotShape2D* shape = body->get_shape(p_shape_idx);
	ERR_FAIL_NULL_V(shape, RID());

	return shape->get_self();
}

Transform2D GodotPhysicsServer2D::body_get_shape_transform(RID p_body, int p_shape_idx) const
{
	GodotBody2D* body = body_owner.get_or_null(p_body);
	ERR_FAIL_NULL_V(body, Transform2D());

	return body->get_shape_transform(p_shape_idx);
}

void GodotPhysicsServer2D::body_remove_shape(RID p_body, int p_shape_idx)
{
	GodotBody2D* body = body_owner.get_or_null(p_body);
	ERR_FAIL_NULL(body);

	body->remove_shape(p_shape_idx);
}

void GodotPhysicsServer2D::body_clear_shapes(RID p_body)
{
	GodotBody2D* body = body_owner.get_or_null(p_body);
	ERR_FAIL_NULL(body);

	while (body->get_shape_count()) {
		body->remove_shape(0);
	}
}

void GodotPhysicsServer2D::body_set_shape_disabled(RID p_body, int p_shape_idx, bool p_disabled)
{
	GodotBody2D* body = body_owner.get_or_null(p_body);
	ERR_FAIL_NULL(body);
	ERR_FAIL_INDEX(p_shape_idx, body->get_shape_count());
	FLUSH_QUERY_CHECK(body);

	body->set_shape_disabled(p_shape_idx, p_disabled);
}

void GodotPhysicsServer2D::body_set_shape_as_one_way_collision(
	RID p_body, int p_shape_idx, bool p_enable, real_t p_margin, const Vector2& p_direction)
{
	GodotBody2D* body = body_owner.get_or_null(p_body);
	ERR_FAIL_NULL(body);
	ERR_FAIL_INDEX(p_shape_idx, body->get_shape_count());
	FLUSH_QUERY_CHECK(body);

	body->set_shape_as_one_way_collision(p_shape_idx, p_enable, p_margin, p_direction);
}

void GodotPhysicsServer2D::body_set_continuous_collision_detection_mode(
	RID p_body, PS2DE::CCDMode p_mode)
{
	GodotBody2D* body = body_owner.get_or_null(p_body);
	ERR_FAIL_NULL(body);
	body->set_continuous_collision_detection_mode(p_mode);
}

PS2DE::CCDMode GodotPhysicsServer2D::body_get_continuous_collision_detection_mode(RID p_body) const
{
	const GodotBody2D* body = body_owner.get_or_null(p_body);
	ERR_FAIL_NULL_V(body, PS2DE::CCD_MODE_DISABLED);

	return body->get_continuous_collision_detection_mode();
}

void GodotPhysicsServer2D::body_set_collision_layer(RID p_body, uint32_t p_layer)
{
	GodotBody2D* body = body_owner.get_or_null(p_body);
	ERR_FAIL_NULL(body);
	body->set_collision_layer(p_layer);
}

uint32_t GodotPhysicsServer2D::body_get_collision_layer(RID p_body) const
{
	GodotBody2D* body = body_owner.get_or_null(p_body);
	ERR_FAIL_NULL_V(body, 0);

	return body->get_collision_layer();
}

void GodotPhysicsServer2D::body_set_collision_mask(RID p_body, uint32_t p_mask)
{
	GodotBody2D* body = body_owner.get_or_null(p_body);
	ERR_FAIL_NULL(body);
	body->set_collision_mask(p_mask);
}

uint32_t GodotPhysicsServer2D::body_get_collision_mask(RID p_body) const
{
	GodotBody2D* body = body_owner.get_or_null(p_body);
	ERR_FAIL_NULL_V(body, 0);

	return body->get_collision_mask();
}

void GodotPhysicsServer2D::body_set_collision_priority(RID p_body, real_t p_priority)
{
	GodotBody2D* body = body_owner.get_or_null(p_body);
	ERR_FAIL_NULL(body);

	body->set_collision_priority(p_priority);
}

real_t GodotPhysicsServer2D::body_get_collision_priority(RID p_body) const
{
	const GodotBody2D* body = body_owner.get_or_null(p_body);
	ERR_FAIL_NULL_V(body, 0);

	return body->get_collision_priority();
}

void GodotPhysicsServer2D::body_reset_mass_properties(RID p_body)
{
	GodotBody2D* body = body_owner.get_or_null(p_body);
	ERR_FAIL_NULL(body);

	return body->reset_mass_properties();
}

void GodotPhysicsServer2D::body_apply_central_impulse(RID p_body, const Vector2& p_impulse)
{
	GodotBody2D* body = body_owner.get_or_null(p_body);
	ERR_FAIL_NULL(body);

	body->apply_central_impulse(p_impulse);
	body->wakeup();
}

void GodotPhysicsServer2D::body_apply_torque_impulse(RID p_body, real_t p_torque)
{
	GodotBody2D* body = body_owner.get_or_null(p_body);
	ERR_FAIL_NULL(body);

	_update_shapes();

	body->apply_torque_impulse(p_torque);
	body->wakeup();
}

void GodotPhysicsServer2D::body_apply_impulse(
	RID p_body, const Vector2& p_impulse, const Vector2& p_position)
{
	GodotBody2D* body = body_owner.get_or_null(p_body);
	ERR_FAIL_NULL(body);

	_update_shapes();

	body->apply_impulse(p_impulse, p_position);
	body->wakeup();
}

void GodotPhysicsServer2D::body_apply_central_force(RID p_body, const Vector2& p_force)
{
	GodotBody2D* body = body_owner.get_or_null(p_body);
	ERR_FAIL_NULL(body);

	body->apply_central_force(p_force);
	body->wakeup();
}

void GodotPhysicsServer2D::body_apply_force(
	RID p_body, const Vector2& p_force, const Vector2& p_position)
{
	GodotBody2D* body = body_owner.get_or_null(p_body);
	ERR_FAIL_NULL(body);

	body->apply_force(p_force, p_position);
	body->wakeup();
}

void GodotPhysicsServer2D::body_apply_torque(RID p_body, real_t p_torque)
{
	GodotBody2D* body = body_owner.get_or_null(p_body);
	ERR_FAIL_NULL(body);

	body->apply_torque(p_torque);
	body->wakeup();
}

void GodotPhysicsServer2D::body_add_constant_central_force(RID p_body, const Vector2& p_force)
{
	GodotBody2D* body = body_owner.get_or_null(p_body);
	ERR_FAIL_NULL(body);

	body->add_constant_central_force(p_force);
	body->wakeup();
}

void GodotPhysicsServer2D::body_add_constant_force(
	RID p_body, const Vector2& p_force, const Vector2& p_position)
{
	GodotBody2D* body = body_owner.get_or_null(p_body);
	ERR_FAIL_NULL(body);

	body->add_constant_force(p_force, p_position);
	body->wakeup();
}

void GodotPhysicsServer2D::body_add_constant_torque(RID p_body, real_t p_torque)
{
	GodotBody2D* body = body_owner.get_or_null(p_body);
	ERR_FAIL_NULL(body);

	body->add_constant_torque(p_torque);
	body->wakeup();
}

void GodotPhysicsServer2D::body_set_constant_force(RID p_body, const Vector2& p_force)
{
	GodotBody2D* body = body_owner.get_or_null(p_body);
	ERR_FAIL_NULL(body);

	body->set_constant_force(p_force);
	if (!p_force.is_zero_approx()) {
		body->wakeup();
	}
}

Vector2 GodotPhysicsServer2D::body_get_constant_force(RID p_body) const
{
	GodotBody2D* body = body_owner.get_or_null(p_body);
	ERR_FAIL_NULL_V(body, Vector2());
	return body->get_constant_force();
}

void GodotPhysicsServer2D::body_set_constant_torque(RID p_body, real_t p_torque)
{
	GodotBody2D* body = body_owner.get_or_null(p_body);
	ERR_FAIL_NULL(body);

	body->set_constant_torque(p_torque);
	if (!Math::is_zero_approx(p_torque)) {
		body->wakeup();
	}
}

real_t GodotPhysicsServer2D::body_get_constant_torque(RID p_body) const
{
	GodotBody2D* body = body_owner.get_or_null(p_body);
	ERR_FAIL_NULL_V(body, 0);

	return body->get_constant_torque();
}

void GodotPhysicsServer2D::body_set_axis_velocity(RID p_body, const Vector2& p_axis_velocity)
{
	GodotBody2D* body = body_owner.get_or_null(p_body);
	ERR_FAIL_NULL(body);

	_update_shapes();

	Vector2 v = body->get_linear_velocity();
	Vector2 axis = p_axis_velocity.normalized();
	v -= axis * axis.dot(v);
	v += p_axis_velocity;
	body->set_linear_velocity(v);
	body->wakeup();
}

void GodotPhysicsServer2D::body_add_collision_exception(RID p_body, RID p_body_b)
{
	GodotBody2D* body = body_owner.get_or_null(p_body);
	ERR_FAIL_NULL(body);

	body->add_exception(p_body_b);
	body->wakeup();
}

void GodotPhysicsServer2D::body_remove_collision_exception(RID p_body, RID p_body_b)
{
	GodotBody2D* body = body_owner.get_or_null(p_body);
	ERR_FAIL_NULL(body);

	body->remove_exception(p_body_b);
	body->wakeup();
}

void GodotPhysicsServer2D::body_get_collision_exceptions(RID p_body, List<RID>* p_exceptions)
{
	GodotBody2D* body = body_owner.get_or_null(p_body);
	ERR_FAIL_NULL(body);

	for (int i = 0; i < body->get_exceptions().size(); i++) {
		p_exceptions->push_back(body->get_exceptions()[i]);
	}
}

void GodotPhysicsServer2D::body_set_contacts_reported_depth_threshold(
	RID p_body, real_t p_threshold)
{
	GodotBody2D* body = body_owner.get_or_null(p_body);
	ERR_FAIL_NULL(body);
}

real_t GodotPhysicsServer2D::body_get_contacts_reported_depth_threshold(RID p_body) const
{
	GodotBody2D* body = body_owner.get_or_null(p_body);
	ERR_FAIL_NULL_V(body, 0);
	return 0;
}

void GodotPhysicsServer2D::body_set_omit_force_integration(RID p_body, bool p_omit)
{
	GodotBody2D* body = body_owner.get_or_null(p_body);
	ERR_FAIL_NULL(body);

	body->set_omit_force_integration(p_omit);
}

bool GodotPhysicsServer2D::body_is_omitting_force_integration(RID p_body) const
{
	GodotBody2D* body = body_owner.get_or_null(p_body);
	ERR_FAIL_NULL_V(body, false);
	return body->get_omit_force_integration();
}

void GodotPhysicsServer2D::body_set_max_contacts_reported(RID p_body, int p_contacts)
{
	GodotBody2D* body = body_owner.get_or_null(p_body);
	ERR_FAIL_NULL(body);
	body->set_max_contacts_reported(p_contacts);
}

int GodotPhysicsServer2D::body_get_max_contacts_reported(RID p_body) const
{
	GodotBody2D* body = body_owner.get_or_null(p_body);
	ERR_FAIL_NULL_V(body, -1);
	return body->get_max_contacts_reported();
}

bool GodotPhysicsServer2D::body_collide_shape(RID p_body, int p_body_shape, RID p_shape,
	const Transform2D& p_shape_xform, const Vector2& p_motion, Vector2* r_results, int p_result_max,
	int& r_result_count)
{
	GodotBody2D* body = body_owner.get_or_null(p_body);
	ERR_FAIL_NULL_V(body, false);
	ERR_FAIL_INDEX_V(p_body_shape, body->get_shape_count(), false);

	return shape_collide(body->get_shape(p_body_shape)->get_self(),
		body->get_transform() * body->get_shape_transform(p_body_shape), Vector2(), p_shape,
		p_shape_xform, p_motion, r_results, p_result_max, r_result_count);
}

void GodotPhysicsServer2D::body_set_pickable(RID p_body, bool p_pickable)
{
	GodotBody2D* body = body_owner.get_or_null(p_body);
	ERR_FAIL_NULL(body);
	body->set_pickable(p_pickable);
}

bool GodotPhysicsServer2D::body_test_motion(
	RID p_body, const PS2DT::MotionParameters& p_parameters, PS2DT::MotionResult* r_result)
{
	GodotBody2D* body = body_owner.get_or_null(p_body);
	ERR_FAIL_NULL_V(body, false);
	ERR_FAIL_NULL_V(body->get_space(), false);
	ERR_FAIL_COND_V(body->get_space()->is_locked(), false);

	_update_shapes();

	return body->get_space()->test_body_motion(body, p_parameters, r_result);
}

PhysicsDirectBodyState2D* GodotPhysicsServer2D::body_get_direct_state(RID p_body)
{
	ERR_FAIL_COND_V_MSG((using_threads && !doing_sync), nullptr,
		"Body state is inaccessible right now, wait for iteration or physics process "
		"notification.");

	if (!body_owner.owns(p_body)) {
		return nullptr;
	}

	GodotBody2D* body = body_owner.get_or_null(p_body);
	ERR_FAIL_NULL_V(body, nullptr);

	if (!body->get_space()) {
		return nullptr;
	}

	ERR_FAIL_COND_V_MSG(body->get_space()->is_locked(), nullptr,
		"Body state is inaccessible right now, wait for iteration or physics process "
		"notification.");

	return body->get_direct_state();
}

/* JOINT API */

RID GodotPhysicsServer2D::joint_create()
{
	GodotJoint2D* joint = memnew(GodotJoint2D);
	RID joint_rid = joint_owner.make_rid(joint);
	joint->set_self(joint_rid);
	return joint_rid;
}

void GodotPhysicsServer2D::joint_clear(RID p_joint)
{
	GodotJoint2D* joint = joint_owner.get_or_null(p_joint);
	ERR_FAIL_NULL(joint);
	if (joint->get_type() != PS2DE::JOINT_TYPE_MAX) {
		GodotJoint2D* empty_joint = memnew(GodotJoint2D);
		empty_joint->copy_settings_from(joint);

		joint_owner.replace(p_joint, empty_joint);
		memdelete(joint);
	}
}

void GodotPhysicsServer2D::joint_set_param(RID p_joint, PS2DE::JointParam p_param, real_t p_value)
{
	GodotJoint2D* joint = joint_owner.get_or_null(p_joint);
	ERR_FAIL_NULL(joint);

	switch (p_param) {
	case PS2DE::JOINT_PARAM_BIAS:
		joint->set_bias(p_value);
		break;
	case PS2DE::JOINT_PARAM_MAX_BIAS:
		joint->set_max_bias(p_value);
		break;
	case PS2DE::JOINT_PARAM_MAX_FORCE:
		joint->set_max_force(p_value);
		break;
	}
}

real_t GodotPhysicsServer2D::joint_get_param(RID p_joint, PS2DE::JointParam p_param) const
{
	const GodotJoint2D* joint = joint_owner.get_or_null(p_joint);
	ERR_FAIL_NULL_V(joint, -1);

	switch (p_param) {
	case PS2DE::JOINT_PARAM_BIAS:
		return joint->get_bias();
		break;
	case PS2DE::JOINT_PARAM_MAX_BIAS:
		return joint->get_max_bias();
		break;
	case PS2DE::JOINT_PARAM_MAX_FORCE:
		return joint->get_max_force();
		break;
	}

	return 0;
}

void GodotPhysicsServer2D::joint_disable_collisions_between_bodies(
	RID p_joint, const bool p_disable)
{
	GodotJoint2D* joint = joint_owner.get_or_null(p_joint);
	ERR_FAIL_NULL(joint);

	joint->disable_collisions_between_bodies(p_disable);

	if (2 == joint->get_body_count()) {
		GodotBody2D* body_a = *joint->get_body_ptr();
		GodotBody2D* body_b = *(joint->get_body_ptr() + 1);

		if (p_disable) {
			body_add_collision_exception(body_a->get_self(), body_b->get_self());
			body_add_collision_exception(body_b->get_self(), body_a->get_self());
		}
		else {
			body_remove_collision_exception(body_a->get_self(), body_b->get_self());
			body_remove_collision_exception(body_b->get_self(), body_a->get_self());
		}
	}
}

bool GodotPhysicsServer2D::joint_is_disabled_collisions_between_bodies(RID p_joint) const
{
	const GodotJoint2D* joint = joint_owner.get_or_null(p_joint);
	ERR_FAIL_NULL_V(joint, true);

	return joint->is_disabled_collisions_between_bodies();
}

void GodotPhysicsServer2D::joint_make_pin(
	RID p_joint, const Vector2& p_pos, RID p_body_a, RID p_body_b)
{
	GodotBody2D* A = body_owner.get_or_null(p_body_a);
	ERR_FAIL_NULL(A);
	GodotBody2D* B = nullptr;
	if (body_owner.owns(p_body_b)) {
		B = body_owner.get_or_null(p_body_b);
		ERR_FAIL_NULL(B);
	}

	GodotJoint2D* prev_joint = joint_owner.get_or_null(p_joint);
	ERR_FAIL_NULL(prev_joint);

	GodotJoint2D* joint = memnew(GodotJoint2D(p_pos, A, B));

	joint_owner.replace(p_joint, joint);
	joint->copy_settings_from(prev_joint);
	memdelete(prev_joint);
}

void GodotPhysicsServer2D::joint_make_groove(RID p_joint, const Vector2& p_a_groove1,
	const Vector2& p_a_groove2, const Vector2& p_b_anchor, RID p_body_a, RID p_body_b)
{
	GodotBody2D* A = body_owner.get_or_null(p_body_a);
	ERR_FAIL_NULL(A);

	GodotBody2D* B = body_owner.get_or_null(p_body_b);
	ERR_FAIL_NULL(B);

	GodotJoint2D* prev_joint = joint_owner.get_or_null(p_joint);
	ERR_FAIL_NULL(prev_joint);

	GodotJoint2D* joint = memnew(GodotJoint2D(p_a_groove1, p_a_groove2, p_b_anchor, A, B));

	joint_owner.replace(p_joint, joint);
	joint->copy_settings_from(prev_joint);
	memdelete(prev_joint);
}

void GodotPhysicsServer2D::joint_make_damped_spring(
	RID p_joint, const Vector2& p_anchor_a, const Vector2& p_anchor_b, RID p_body_a, RID p_body_b)
{
	GodotBody2D* A = body_owner.get_or_null(p_body_a);
	ERR_FAIL_NULL(A);

	GodotBody2D* B = body_owner.get_or_null(p_body_b);
	ERR_FAIL_NULL(B);

	GodotJoint2D* prev_joint = joint_owner.get_or_null(p_joint);
	ERR_FAIL_NULL(prev_joint);

	GodotJoint2D* joint = memnew(GodotJoint2D(p_anchor_a, p_anchor_b, A, B));

	joint_owner.replace(p_joint, joint);
	joint->copy_settings_from(prev_joint);
	memdelete(prev_joint);
}

void GodotPhysicsServer2D::pin_joint_set_flag(
	RID p_joint, PS2DE::PinJointFlag p_flag, bool p_enabled)
{
	GodotJoint2D* joint = joint_owner.get_or_null(p_joint);
	ERR_FAIL_NULL(joint);
	ERR_FAIL_COND(joint->get_type() != PS2DE::JOINT_TYPE_PIN);

	joint->set_flag(p_flag, p_enabled);
}

bool GodotPhysicsServer2D::pin_joint_get_flag(RID p_joint, PS2DE::PinJointFlag p_flag) const
{
	GodotJoint2D* joint = joint_owner.get_or_null(p_joint);
	ERR_FAIL_NULL_V(joint, false);
	ERR_FAIL_COND_V(joint->get_type() != PS2DE::JOINT_TYPE_PIN, false);

	return joint->get_flag(p_flag);
}

void GodotPhysicsServer2D::pin_joint_set_param(
	RID p_joint, PS2DE::PinJointParam p_param, real_t p_value)
{
	GodotJoint2D* joint = joint_owner.get_or_null(p_joint);
	ERR_FAIL_NULL(joint);
	ERR_FAIL_COND(joint->get_type() != PS2DE::JOINT_TYPE_PIN);

	joint->set_param(p_param, p_value);
}

real_t GodotPhysicsServer2D::pin_joint_get_param(RID p_joint, PS2DE::PinJointParam p_param) const
{
	GodotJoint2D* joint = joint_owner.get_or_null(p_joint);
	ERR_FAIL_NULL_V(joint, 0);
	ERR_FAIL_COND_V(joint->get_type() != PS2DE::JOINT_TYPE_PIN, 0);

	return joint->get_param(p_param);
}

void GodotPhysicsServer2D::damped_spring_joint_set_param(
	RID p_joint, PS2DE::DampedSpringParam p_param, real_t p_value)
{
	GodotJoint2D* joint = joint_owner.get_or_null(p_joint);
	ERR_FAIL_NULL(joint);
	ERR_FAIL_COND(joint->get_type() != PS2DE::JOINT_TYPE_DAMPED_SPRING);

	joint->set_param(p_param, p_value);
}

real_t GodotPhysicsServer2D::damped_spring_joint_get_param(
	RID p_joint, PS2DE::DampedSpringParam p_param) const
{
	GodotJoint2D* joint = joint_owner.get_or_null(p_joint);
	ERR_FAIL_NULL_V(joint, 0);
	ERR_FAIL_COND_V(joint->get_type() != PS2DE::JOINT_TYPE_DAMPED_SPRING, 0);

	return joint->get_param(p_param);
}

PS2DE::JointType GodotPhysicsServer2D::joint_get_type(RID p_joint) const
{
	GodotJoint2D* joint = joint_owner.get_or_null(p_joint);
	ERR_FAIL_NULL_V(joint, PS2DE::JOINT_TYPE_PIN);

	return joint->get_type();
}

void GodotPhysicsServer2D::free_rid(RID p_rid)
{
	_update_shapes(); // just in case

	if (shape_owner.owns(p_rid)) {
		GodotShape2D* shape = shape_owner.get_or_null(p_rid);

		while (shape->get_owners().size()) {
			GodotCollisionObject2D* so = shape->get_owners().begin()->key;
			so->remove_shape(shape);
		}

		s_godot_shapes_2d.erase(p_rid);
		shape_owner.free(p_rid);
		memdelete(shape);
	}
	else if (body_owner.owns(p_rid)) {
		GodotBody2D* body = body_owner.get_or_null(p_rid);

		body_set_space(p_rid, RID());

		while (body->get_shape_count()) {
			body->remove_shape(0);
		}

		body_owner.free(p_rid);
		memdelete(body);

	}
	else if (area_owner.owns(p_rid)) {
		GodotArea2D* area = area_owner.get_or_null(p_rid);

		area->set_space(nullptr);

		while (area->get_shape_count()) {
			area->remove_shape(0);
		}

		area_owner.free(p_rid);
		memdelete(area);
	}
	else if (space_owner.owns(p_rid)) {
		GodotSpace2D* space = space_owner.get_or_null(p_rid);

		while (space->get_objects().size()) {
			GodotCollisionObject2D* co =
				static_cast<GodotCollisionObject2D*>(*space->get_objects().begin());
			co->set_space(nullptr);
		}

		active_spaces.erase(space);
		free_rid(space->get_default_area()->get_self());
		space_owner.free(p_rid);
		memdelete(space);
	}
	else if (joint_owner.owns(p_rid)) {
		GodotJoint2D* joint = joint_owner.get_or_null(p_rid);

		joint_owner.free(p_rid);
		memdelete(joint);

	}
	else {
		ERR_FAIL_MSG("Invalid ID.");
	}
}

void GodotPhysicsServer2D::set_active(bool p_active) { active = p_active; }

void GodotPhysicsServer2D::init()
{
	doing_sync = false;
	if (!stepper) {
		stepper = step2d_alloc();
	}
}

void GodotPhysicsServer2D::step(real_t p_step)
{
	if (!active || !stepper) {
		return;
	}

	_update_shapes();

	island_count = 0;
	active_objects = 0;
	collision_pairs = 0;
	for (GodotSpace2D* E : active_spaces) {
		step2d_step(*stepper, E, p_step);
		island_count += E->get_island_count();
		active_objects += E->get_active_objects();
		collision_pairs += E->get_collision_pairs();
	}
}

void GodotPhysicsServer2D::sync() { doing_sync = true; }

void GodotPhysicsServer2D::end_sync() { doing_sync = false; }

void GodotPhysicsServer2D::finish()
{
	if (stepper) {
		memdelete(stepper);
		stepper = nullptr;
	}
}

void GodotPhysicsServer2D::_update_shapes()
{
	while (pending_shape_update_list.first()) {
		pending_shape_update_list.first()->self()->_shape_changed();
		pending_shape_update_list.remove(pending_shape_update_list.first());
	}
}

int GodotPhysicsServer2D::get_process_info(PS2DE::ProcessInfo p_info)
{
	switch (p_info) {
	case PS2DE::INFO_ACTIVE_OBJECTS: {
		return active_objects;
	} break;
	case PS2DE::INFO_COLLISION_PAIRS: {
		return collision_pairs;
	} break;
	case PS2DE::INFO_ISLAND_COUNT: {
		return island_count;
	} break;
	}

	return 0;
}

GodotPhysicsServer2D::GodotPhysicsServer2D(bool p_using_threads)
{
	using_threads = p_using_threads;
}

void GodotPhysicsServer2D::flush_queries()
{
	if (!active) {
		return;
	}
	flushing_queries = true;
	for (GodotSpace2D* E : active_spaces) {
		E->call_queries();
	}
	flushing_queries = false;
}

#include "servers/display/display_server.h"
#include "servers/display/display_server.h"
#include "servers/display/display_server.h"

void uninitialize_godot_physics_2d_module(ModuleInitializationLevel p_level)
{
	if (p_level != MODULE_INITIALIZATION_LEVEL_SERVERS) {
		return;
	}
}

void initialize_godot_physics_2d_module(ModuleInitializationLevel p_level) {}

#include "servers/display/display_server.h"

#include "servers/display/display_server.h"

// GodotBroadPhase2D

static constexpr uint32_t _BP2D_TREE_STATIC = 0;
static constexpr uint32_t _BP2D_TREE_DYNAMIC = 1;
static constexpr uint32_t _BP2D_TREE_FLAG_STATIC = 1 << _BP2D_TREE_STATIC;
static constexpr uint32_t _BP2D_TREE_FLAG_DYNAMIC = 1 << _BP2D_TREE_DYNAMIC;

static void* _bp2d_pair_callback(void* self, uint32_t p_A, GodotCollisionObject2D* p_object_A, int subindex_A, uint32_t p_B, GodotCollisionObject2D* p_object_B, int subindex_B)
{
	(void)p_A;
	(void)p_B;
	GodotBroadPhase2D* bpo = static_cast<GodotBroadPhase2D*>(self);
	if (!std::get<1>(*bpo)) {
		return nullptr;
	}
	return std::get<1>(*bpo)(p_object_A, subindex_A, p_object_B, subindex_B, std::get<2>(*bpo));
}

static void _bp2d_unpair_callback(void* self, uint32_t p_A, GodotCollisionObject2D* p_object_A, int subindex_A, uint32_t p_B, GodotCollisionObject2D* p_object_B, int subindex_B, void* pairdata)
{
	(void)p_A;
	(void)p_B;
	GodotBroadPhase2D* bpo = static_cast<GodotBroadPhase2D*>(self);
	if (!std::get<3>(*bpo)) {
		return;
	}
	std::get<3>(*bpo)(p_object_A, subindex_A, p_object_B, subindex_B, pairdata, std::get<4>(*bpo));
}

GodotBroadPhase2D* bp2d_alloc()
{
	GodotBroadPhase2D* bp = memnew(GodotBroadPhase2D);
	std::get<0>(*bp).set_pair_callback(_bp2d_pair_callback, bp);
	std::get<0>(*bp).set_unpair_callback(_bp2d_unpair_callback, bp);
	return bp;
}

GodotBroadPhase2D_ID bp2d_create(GodotBroadPhase2D& r_bp, GodotCollisionObject2D* p_object, int p_subindex, const Rect2& p_aabb, bool p_static)
{
	uint32_t tree_id = p_static ? _BP2D_TREE_STATIC : _BP2D_TREE_DYNAMIC;
	uint32_t tree_collision_mask = p_static ? _BP2D_TREE_FLAG_DYNAMIC : (_BP2D_TREE_FLAG_STATIC | _BP2D_TREE_FLAG_DYNAMIC);
	GodotBroadPhase2D_ID oid = std::get<0>(r_bp).create(p_object, true, tree_id, tree_collision_mask, p_aabb, p_subindex);
	return oid + 1;
}

void bp2d_move(GodotBroadPhase2D& r_bp, GodotBroadPhase2D_ID p_id, const Rect2& p_aabb)
{
	ERR_FAIL_COND(!p_id);
	std::get<0>(r_bp).move(p_id - 1, p_aabb);
}

void bp2d_set_static(GodotBroadPhase2D& r_bp, GodotBroadPhase2D_ID p_id, bool p_static)
{
	ERR_FAIL_COND(!p_id);
	uint32_t tree_id = p_static ? _BP2D_TREE_STATIC : _BP2D_TREE_DYNAMIC;
	uint32_t tree_collision_mask = p_static ? _BP2D_TREE_FLAG_DYNAMIC : (_BP2D_TREE_FLAG_STATIC | _BP2D_TREE_FLAG_DYNAMIC);
	std::get<0>(r_bp).set_tree(p_id - 1, tree_id, tree_collision_mask, false);
}

void bp2d_remove(GodotBroadPhase2D& r_bp, GodotBroadPhase2D_ID p_id)
{
	ERR_FAIL_COND(!p_id);
	std::get<0>(r_bp).erase(p_id - 1);
}

GodotCollisionObject2D* bp2d_get_object(GodotBroadPhase2D& r_bp, GodotBroadPhase2D_ID p_id)
{
	ERR_FAIL_COND_V(!p_id, nullptr);
	GodotCollisionObject2D* it = std::get<0>(r_bp).get(p_id - 1);
	ERR_FAIL_NULL_V(it, nullptr);
	return it;
}

bool bp2d_is_static(GodotBroadPhase2D& r_bp, GodotBroadPhase2D_ID p_id)
{
	ERR_FAIL_COND_V(!p_id, false);
	return std::get<0>(r_bp).get_tree_id(p_id - 1) == 0;
}

int bp2d_get_subindex(GodotBroadPhase2D& r_bp, GodotBroadPhase2D_ID p_id)
{
	ERR_FAIL_COND_V(!p_id, 0);
	return std::get<0>(r_bp).get_subindex(p_id - 1);
}

int bp2d_cull_segment(GodotBroadPhase2D& r_bp, const Vector2& p_from, const Vector2& p_to, GodotCollisionObject2D** p_results, int p_max_results, int* p_result_indices)
{
	return std::get<0>(r_bp).cull_segment(p_from, p_to, p_results, p_max_results, nullptr, 0xFFFFFFFF, p_result_indices);
}

int bp2d_cull_aabb(GodotBroadPhase2D& r_bp, const Rect2& p_aabb, GodotCollisionObject2D** p_results, int p_max_results, int* p_result_indices)
{
	return std::get<0>(r_bp).cull_aabb(p_aabb, p_results, p_max_results, nullptr, 0xFFFFFFFF, p_result_indices);
}

void bp2d_set_pair_callback(GodotBroadPhase2D& r_bp, GodotBroadPhase2D_PairCallback p_pair_callback, void* p_userdata)
{
	std::get<1>(r_bp) = p_pair_callback;
	std::get<2>(r_bp) = p_userdata;
}

void bp2d_set_unpair_callback(GodotBroadPhase2D& r_bp, GodotBroadPhase2D_UnpairCallback p_unpair_callback, void* p_userdata)
{
	std::get<3>(r_bp) = p_unpair_callback;
	std::get<4>(r_bp) = p_userdata;
}

void bp2d_update(GodotBroadPhase2D& r_bp)
{
	std::get<0>(r_bp).update();
}

// PhysicsDirectSpaceState2D / GodotSpace2D

#define TEST_MOTION_MARGIN_MIN_VALUE 0.0001
#define TEST_MOTION_MIN_CONTACT_DEPTH_FACTOR 0.05

_FORCE_INLINE_ static bool _can_collide_with(GodotCollisionObject2D* p_object,
	uint32_t p_collision_mask, bool p_collide_with_bodies, bool p_collide_with_areas)
{
	if (!(p_object->get_collision_layer() & p_collision_mask)) {
		return false;
	}

	if (p_object->get_type() == GodotCollisionObject2D::TYPE_AREA && !p_collide_with_areas) {
		return false;
	}

	if (p_object->get_type() == GodotCollisionObject2D::TYPE_BODY && !p_collide_with_bodies) {
		return false;
	}

	return true;
}

PhysicsDirectSpaceState2D::PhysicsDirectSpaceState2D(GodotSpace2D* p_space) : space(p_space) {}

int PhysicsDirectSpaceState2D::intersect_point(
	const PS2DT::PointParameters& p_parameters, PS2DT::ShapeResult* r_results, int p_result_max)
{
	if (p_result_max <= 0) {
		return 0;
	}

	Rect2 aabb;
	aabb.position = std::get<0>(p_parameters) - Vector2(0.00001, 0.00001);
	aabb.size = Vector2(0.00002, 0.00002);

	int amount = bp2d_cull_aabb(*space->broadphase, aabb, space->intersection_query_results,
		GodotSpace2D::INTERSECTION_QUERY_MAX, space->intersection_query_subindex_results);

	int cc = 0;

	for (int i = 0; i < amount; i++) {
		if (!_can_collide_with(space->intersection_query_results[i], std::get<2>(p_parameters),
				std::get<3>(p_parameters), std::get<4>(p_parameters))) {
			continue;
		}

		if (std::get<1>(p_parameters).has(space->intersection_query_results[i]->get_self())) {
			continue;
		}

		const GodotCollisionObject2D* col_obj = space->intersection_query_results[i];

		if (std::get<5>(p_parameters) && !col_obj->is_pickable()) {
			continue;
		}

		int shape_idx = space->intersection_query_subindex_results[i];

		GodotShape2D* shape = col_obj->get_shape(shape_idx);

		Vector2 local_point = (col_obj->get_transform() * col_obj->get_shape_transform(shape_idx))
								  .affine_inverse()
								  .xform(std::get<0>(p_parameters));

		if (!shape->contains_point(local_point)) {
			continue;
		}

		if (cc >= p_result_max) {
			continue;
		}

		r_results[cc] = PS2DT::ShapeResult(col_obj->get_self(), shape_idx);

		cc++;
	}

	return cc;
}

bool PhysicsDirectSpaceState2D::intersect_ray(
	const PS2DT::RayParameters& p_parameters, PS2DT::RayResult& r_result)
{
	ERR_FAIL_COND_V(space->locked, false);

	Vector2 begin, end;
	Vector2 normal;
	begin = std::get<0>(p_parameters);
	end = std::get<1>(p_parameters);
	normal = (end - begin).normalized();

	int amount = bp2d_cull_segment(*space->broadphase, begin, end, space->intersection_query_results,
		GodotSpace2D::INTERSECTION_QUERY_MAX, space->intersection_query_subindex_results);

	bool collided = false;
	Vector2 res_point, res_normal;
	int res_shape = -1;
	const GodotCollisionObject2D* res_obj = nullptr;
	real_t min_d = 1e10;

	for (int i = 0; i < amount; i++) {
		if (!_can_collide_with(space->intersection_query_results[i], std::get<3>(p_parameters),
				std::get<4>(p_parameters), std::get<5>(p_parameters))) {
			continue;
		}

		if (std::get<2>(p_parameters).has(space->intersection_query_results[i]->get_self())) {
			continue;
		}

		const GodotCollisionObject2D* col_obj = space->intersection_query_results[i];

		int shape_idx = space->intersection_query_subindex_results[i];
		Transform2D inv_xform =
			col_obj->get_shape_inv_transform(shape_idx) * col_obj->get_inv_transform();

		Vector2 local_from = inv_xform.xform(begin);
		Vector2 local_to = inv_xform.xform(end);

		const GodotShape2D* shape = col_obj->get_shape(shape_idx);

		Vector2 shape_point, shape_normal;

		if (shape->contains_point(local_from)) {
			if (std::get<6>(p_parameters)) {
				min_d = 0;
				res_point = begin;
				res_normal = Vector2();
				res_shape = shape_idx;
				res_obj = col_obj;
				collided = true;
				break;
			}
			else {
				continue;
			}
		}

		if (shape->intersect_segment(local_from, local_to, shape_point, shape_normal)) {
			Transform2D xform = col_obj->get_transform() * col_obj->get_shape_transform(shape_idx);
			shape_point = xform.xform(shape_point);

			real_t ld = normal.dot(shape_point);

			if (ld < min_d) {
				min_d = ld;
				res_point = shape_point;
				res_normal = inv_xform.basis_xform_inv(shape_normal).normalized();
				res_shape = shape_idx;
				res_obj = col_obj;
				collided = true;
			}
		}
	}

	if (!collided) {
		return false;
	}
	ERR_FAIL_NULL_V(res_obj, false);

	std::get<1>(r_result) = res_normal;
	std::get<0>(r_result) = res_point;
	std::get<2>(r_result) = res_obj->get_self();
	std::get<3>(r_result) = res_shape;

	return true;
}



int GodotSpace2D::_cull_aabb_for_body(GodotBody2D* p_body, const Rect2& p_aabb)
{
	int amount = bp2d_cull_aabb(*broadphase, p_aabb, intersection_query_results, INTERSECTION_QUERY_MAX,
		intersection_query_subindex_results);

	for (int i = 0; i < amount; i++) {
		bool keep = true;

		if (intersection_query_results[i] == p_body) {
			keep = false;
		}
		else if (intersection_query_results[i]->get_type() == GodotCollisionObject2D::TYPE_AREA) {
			keep = false;
		}
		else if (!p_body->collides_with(
					   static_cast<GodotBody2D*>(intersection_query_results[i]))) {
			keep = false;
		}
		else if (static_cast<GodotBody2D*>(intersection_query_results[i])
					   ->has_exception(p_body->get_self()) ||
				   p_body->has_exception(intersection_query_results[i]->get_self())) {
			keep = false;
		}

		if (!keep) {
			if (i < amount - 1) {
				SWAP(intersection_query_results[i], intersection_query_results[amount - 1]);
				SWAP(intersection_query_subindex_results[i],
					intersection_query_subindex_results[amount - 1]);
			}

			amount--;
			i--;
		}
	}

	return amount;
}

void* GodotSpace2D::_broadphase_pair(GodotCollisionObject2D* A, int p_subindex_A,
	GodotCollisionObject2D* B, int p_subindex_B, void* p_self)
{
	GodotCollisionObject2D::Type type_A = A->get_type();
	GodotCollisionObject2D::Type type_B = B->get_type();
	if (type_A > type_B) {
		SWAP(A, B);
		SWAP(p_subindex_A, p_subindex_B);
		SWAP(type_A, type_B);
	}

	GodotSpace2D* self = static_cast<GodotSpace2D*>(p_self);
	self->collision_pairs++;

	if (type_A == GodotCollisionObject2D::TYPE_AREA) {
		GodotArea2D* area = static_cast<GodotArea2D*>(A);
		if (type_B == GodotCollisionObject2D::TYPE_AREA) {
			return memnew(GodotBodyPair2D(static_cast<GodotArea2D*>(B), p_subindex_B, area, p_subindex_A));
		}
		return memnew(GodotBodyPair2D(static_cast<GodotBody2D*>(B), p_subindex_B, area, p_subindex_A));
	}
	return memnew(GodotBodyPair2D(static_cast<GodotBody2D*>(A), p_subindex_A, static_cast<GodotBody2D*>(B), p_subindex_B));
}

void GodotSpace2D::_broadphase_unpair(GodotCollisionObject2D* A, int p_subindex_A,
	GodotCollisionObject2D* B, int p_subindex_B, void* p_data, void* p_self)
{
	if (!p_data) {
		return;
	}

	GodotSpace2D* self = static_cast<GodotSpace2D*>(p_self);
	self->collision_pairs--;
	GodotConstraint2D* c = static_cast<GodotConstraint2D*>(p_data);
	memdelete(c);
}

const SelfList<GodotBody2D>::List& GodotSpace2D::get_active_body_list() const
{
	return active_list;
}

void GodotSpace2D::body_add_to_active_list(SelfList<GodotBody2D>* p_body)
{
	active_list.add(p_body);
}

void GodotSpace2D::body_remove_from_active_list(SelfList<GodotBody2D>* p_body)
{
	active_list.remove(p_body);
}

void GodotSpace2D::body_add_to_mass_properties_update_list(SelfList<GodotBody2D>* p_body)
{
	mass_properties_update_list.add(p_body);
}

void GodotSpace2D::body_remove_from_mass_properties_update_list(SelfList<GodotBody2D>* p_body)
{
	mass_properties_update_list.remove(p_body);
}

GodotBroadPhase2D* GodotSpace2D::get_broadphase() { return broadphase; }

void GodotSpace2D::add_object(GodotCollisionObject2D* p_object)
{
	ERR_FAIL_COND(objects.has(p_object));
	objects.insert(p_object);
}

void GodotSpace2D::remove_object(GodotCollisionObject2D* p_object)
{
	ERR_FAIL_COND(!objects.has(p_object));
	objects.erase(p_object);
}

const HashSet<GodotCollisionObject2D*>& GodotSpace2D::get_objects() const { return objects; }

void GodotSpace2D::body_add_to_state_query_list(SelfList<GodotBody2D>* p_body)
{
	state_query_list.add(p_body);
}

void GodotSpace2D::body_remove_from_state_query_list(SelfList<GodotBody2D>* p_body)
{
	state_query_list.remove(p_body);
}

void GodotSpace2D::area_add_to_monitor_query_list(SelfList<GodotArea2D>* p_area)
{
	monitor_query_list.add(p_area);
}

void GodotSpace2D::area_remove_from_monitor_query_list(SelfList<GodotArea2D>* p_area)
{
	monitor_query_list.remove(p_area);
}

void GodotSpace2D::area_add_to_moved_list(SelfList<GodotArea2D>* p_area)
{
	area_moved_list.add(p_area);
}

void GodotSpace2D::area_remove_from_moved_list(SelfList<GodotArea2D>* p_area)
{
	area_moved_list.remove(p_area);
}

const SelfList<GodotArea2D>::List& GodotSpace2D::get_moved_area_list() const
{
	return area_moved_list;
}

void GodotSpace2D::call_queries()
{
	while (state_query_list.first()) {
		GodotBody2D* b = state_query_list.first()->self();
		state_query_list.remove(state_query_list.first());
		b->call_queries();
	}

	while (monitor_query_list.first()) {
		GodotArea2D* a = monitor_query_list.first()->self();
		monitor_query_list.remove(monitor_query_list.first());
		a->call_queries();
	}
}

void GodotSpace2D::setup()
{
	contact_debug_count = 0;

	while (mass_properties_update_list.first()) {
		mass_properties_update_list.first()->self()->update_mass_properties();
		mass_properties_update_list.remove(mass_properties_update_list.first());
	}
}

void GodotSpace2D::update() { bp2d_update(*broadphase); }

void GodotSpace2D::set_param(PS2DE::SpaceParameter p_param, real_t p_value)
{
	switch (p_param) {
	case PS2DE::SPACE_PARAM_CONTACT_RECYCLE_RADIUS:
		contact_recycle_radius = p_value;
		break;
	case PS2DE::SPACE_PARAM_CONTACT_MAX_SEPARATION:
		contact_max_separation = p_value;
		break;
	case PS2DE::SPACE_PARAM_CONTACT_MAX_ALLOWED_PENETRATION:
		contact_max_allowed_penetration = p_value;
		break;
	case PS2DE::SPACE_PARAM_CONTACT_DEFAULT_BIAS:
		contact_bias = p_value;
		break;
	case PS2DE::SPACE_PARAM_BODY_LINEAR_VELOCITY_SLEEP_THRESHOLD:
		body_linear_velocity_sleep_threshold = p_value;
		break;
	case PS2DE::SPACE_PARAM_BODY_ANGULAR_VELOCITY_SLEEP_THRESHOLD:
		body_angular_velocity_sleep_threshold = p_value;
		break;
	case PS2DE::SPACE_PARAM_BODY_TIME_TO_SLEEP:
		body_time_to_sleep = p_value;
		break;
	case PS2DE::SPACE_PARAM_CONSTRAINT_DEFAULT_BIAS:
		constraint_bias = p_value;
		break;
	case PS2DE::SPACE_PARAM_SOLVER_ITERATIONS:
		solver_iterations = p_value;
		break;
	}
}

real_t GodotSpace2D::get_param(PS2DE::SpaceParameter p_param) const
{
	switch (p_param) {
	case PS2DE::SPACE_PARAM_CONTACT_RECYCLE_RADIUS:
		return contact_recycle_radius;
	case PS2DE::SPACE_PARAM_CONTACT_MAX_SEPARATION:
		return contact_max_separation;
	case PS2DE::SPACE_PARAM_CONTACT_MAX_ALLOWED_PENETRATION:
		return contact_max_allowed_penetration;
	case PS2DE::SPACE_PARAM_CONTACT_DEFAULT_BIAS:
		return contact_bias;
	case PS2DE::SPACE_PARAM_BODY_LINEAR_VELOCITY_SLEEP_THRESHOLD:
		return body_linear_velocity_sleep_threshold;
	case PS2DE::SPACE_PARAM_BODY_ANGULAR_VELOCITY_SLEEP_THRESHOLD:
		return body_angular_velocity_sleep_threshold;
	case PS2DE::SPACE_PARAM_BODY_TIME_TO_SLEEP:
		return body_time_to_sleep;
	case PS2DE::SPACE_PARAM_CONSTRAINT_DEFAULT_BIAS:
		return constraint_bias;
	case PS2DE::SPACE_PARAM_SOLVER_ITERATIONS:
		return solver_iterations;
	}
	return 0;
}

void GodotSpace2D::lock() { locked = true; }

void GodotSpace2D::unlock() { locked = false; }

bool GodotSpace2D::is_locked() const { return locked; }

PhysicsDirectSpaceState2D* GodotSpace2D::get_direct_state() { return direct_access; }

GodotSpace2D::GodotSpace2D()
{
	body_linear_velocity_sleep_threshold = 2.0;
	body_angular_velocity_sleep_threshold = Math::deg_to_rad(8.0);
	body_time_to_sleep = 0.5;
	solver_iterations = 16;
	contact_recycle_radius = 1.0;
	contact_max_separation = 1.5;
	contact_max_allowed_penetration = 0.3;
	contact_bias = 0.8;
	constraint_bias = 0.2;

	broadphase = bp2d_alloc();
	bp2d_set_pair_callback(*broadphase, _broadphase_pair, this);
	bp2d_set_unpair_callback(*broadphase, _broadphase_unpair, this);

	direct_access = memnew(PhysicsDirectSpaceState2D(this));
}

GodotSpace2D::~GodotSpace2D()
{
	memdelete(broadphase);
	memdelete(direct_access);
}

bool GodotSpace2D::test_body_motion(GodotBody2D* p_body,
	const PS2DT::MotionParameters& p_parameters,
	PS2DT::MotionResult* r_result)
{
	return false;
}

int PhysicsDirectSpaceState2D::intersect_shape(
	const PS2DT::ShapeParameters& p_parameters,
	PS2DT::ShapeResult* r_results, int p_result_max)
{
	return 0;
}

bool PhysicsDirectSpaceState2D::cast_motion(
	const PS2DT::ShapeParameters& p_parameters, real_t& p_closest_safe,
	real_t& p_closest_unsafe)
{
	return false;
}

bool PhysicsDirectSpaceState2D::collide_shape(
	const PS2DT::ShapeParameters& p_parameters, Vector2* r_results,
	int p_result_max, int& r_result_count)
{
	r_result_count = 0;
	return false;
}

bool PhysicsDirectSpaceState2D::rest_info(
	const PS2DT::ShapeParameters& p_parameters,
	PS2DT::ShapeRestInfo* r_info)
{
	return false;
}

// GodotStep2D

#define BODY_ISLAND_COUNT_RESERVE 128
#define BODY_ISLAND_SIZE_RESERVE 512
#define ISLAND_COUNT_RESERVE 128
#define ISLAND_SIZE_RESERVE 512
#define CONSTRAINT_COUNT_RESERVE 1024

static void _step2d_populate_island(GodotStep2D& r_s, GodotBody2D* p_body, LocalVector<GodotBody2D*>& p_body_island,
	LocalVector<GodotConstraint2D*>& p_constraint_island)
{
	p_body->set_island_step(std::get<0>(r_s));

	if (p_body->get_mode() > PS2DE::BODY_MODE_KINEMATIC) {
		p_body_island.push_back(p_body);
	}

	for (const Pair<GodotConstraint2D*, int>& E : p_body->get_constraint_list()) {
		GodotConstraint2D* constraint = E.first;
		if (constraint->get_island_step() == std::get<0>(r_s)) {
			continue;
		}
		constraint->set_island_step(std::get<0>(r_s));
		p_constraint_island.push_back(constraint);
		std::get<5>(r_s).push_back(constraint);

		for (int i = 0; i < constraint->get_body_count(); i++) {
			if (i == E.second) {
				continue;
			}
			GodotBody2D* other_body = constraint->get_body_ptr()[i];
			if (other_body->get_island_step() == std::get<0>(r_s)) {
				continue;
			}
			if (other_body->get_mode() == PS2DE::BODY_MODE_STATIC) {
				continue;
			}
			_step2d_populate_island(r_s, other_body, p_body_island, p_constraint_island);
		}
	}
}

static void _step2d_pre_solve_island(const GodotStep2D& r_s, LocalVector<GodotConstraint2D*>& p_constraint_island)
{
	uint32_t constraint_count = p_constraint_island.size();
	uint32_t valid_constraint_count = 0;
	for (uint32_t constraint_index = 0; constraint_index < constraint_count; ++constraint_index) {
		GodotConstraint2D* constraint = p_constraint_island[constraint_index];
		if (p_constraint_island[constraint_index]->pre_solve(std::get<2>(r_s))) {
			p_constraint_island[valid_constraint_count++] = constraint;
		}
	}
	p_constraint_island.resize(valid_constraint_count);
}

static void _step2d_check_suspend(const GodotStep2D& r_s, LocalVector<GodotBody2D*>& p_body_island)
{
	bool can_sleep = true;

	uint32_t body_count = p_body_island.size();
	for (uint32_t body_index = 0; body_index < body_count; ++body_index) {
		GodotBody2D* body = p_body_island[body_index];

		if (!body->sleep_test(std::get<2>(r_s))) {
			can_sleep = false;
		}
	}

	// Put all to sleep or wake up everyone.
	for (uint32_t body_index = 0; body_index < body_count; ++body_index) {
		GodotBody2D* body = p_body_island[body_index];

		bool active = body->is_active();

		if (active == can_sleep) {
			body->set_active(!can_sleep);
		}
	}
}

void step2d_step(GodotStep2D& r_s, GodotSpace2D* p_space, real_t p_delta)
{
	p_space->lock();

	p_space->setup();

	p_space->set_last_step(p_delta);

	std::get<1>(r_s) = p_space->get_solver_iterations();
	std::get<2>(r_s) = p_delta;

	const SelfList<GodotBody2D>::List* body_list = &p_space->get_active_body_list();

	/* INTEGRATE FORCES */

	uint64_t profile_begtime = OS::get_ticks_usec();
	uint64_t profile_endtime = 0;

	int active_count = 0;

	const SelfList<GodotBody2D>* b = body_list->first();
	while (b) {
		b->self()->integrate_forces(p_delta);
		b = b->next();
		active_count++;
	}

	p_space->set_active_objects(active_count);

	p_space->update();

	{
		profile_endtime = OS::get_ticks_usec();
		p_space->set_elapsed_time(
			GodotSpace2D::ELAPSED_TIME_INTEGRATE_FORCES, profile_endtime - profile_begtime);
		profile_begtime = profile_endtime;
	}

	/* GENERATE CONSTRAINT ISLANDS FOR MOVING AREAS */

	uint32_t island_count = 0;

	const SelfList<GodotArea2D>::List& aml = p_space->get_moved_area_list();

	while (aml.first()) {
		for (GodotConstraint2D* E : aml.first()->self()->get_constraints()) {
			GodotConstraint2D* constraint = E;
			if (constraint->get_island_step() == std::get<0>(r_s)) {
				continue;
			}
			constraint->set_island_step(std::get<0>(r_s));

			++island_count;
			if (std::get<4>(r_s).size() < island_count) {
				std::get<4>(r_s).resize(island_count);
			}
			LocalVector<GodotConstraint2D*>& constraint_island =
				std::get<4>(r_s)[island_count - 1];
			constraint_island.clear();

			std::get<5>(r_s).push_back(constraint);
			constraint_island.push_back(constraint);
		}
		p_space->area_remove_from_moved_list(
			(SelfList<GodotArea2D>*)aml.first());
	}

	/* GENERATE CONSTRAINT ISLANDS FOR ACTIVE RIGID BODIES */

	b = body_list->first();

	uint32_t body_island_count = 0;

	while (b) {
		GodotBody2D* body = b->self();

		if (body->get_island_step() != std::get<0>(r_s)) {
			++body_island_count;
			if (std::get<3>(r_s).size() < body_island_count) {
				std::get<3>(r_s).resize(body_island_count);
			}
			LocalVector<GodotBody2D*>& body_island = std::get<3>(r_s)[body_island_count - 1];
			body_island.clear();
			body_island.reserve(BODY_ISLAND_SIZE_RESERVE);

			++island_count;
			if (std::get<4>(r_s).size() < island_count) {
				std::get<4>(r_s).resize(island_count);
			}
			LocalVector<GodotConstraint2D*>& constraint_island =
				std::get<4>(r_s)[island_count - 1];
			constraint_island.clear();
			constraint_island.reserve(ISLAND_SIZE_RESERVE);

			_step2d_populate_island(r_s, body, body_island, constraint_island);

			if (body_island.is_empty()) {
				--body_island_count;
			}

			if (constraint_island.is_empty()) {
				--island_count;
			}
		}
		b = b->next();
	}

	p_space->set_island_count((int)island_count);

	{
		profile_endtime = OS::get_ticks_usec();
		p_space->set_elapsed_time(
			GodotSpace2D::ELAPSED_TIME_GENERATE_ISLANDS, profile_endtime - profile_begtime);
		profile_begtime = profile_endtime;
	}

	/* SETUP CONSTRAINTS / PROCESS COLLISIONS */

	uint32_t total_constraint_count = std::get<5>(r_s).size();
	for (uint32_t c_idx = 0; c_idx < total_constraint_count; ++c_idx) {
		std::get<5>(r_s)[c_idx]->setup(p_delta);
	}

	{
		profile_endtime = OS::get_ticks_usec();
		p_space->set_elapsed_time(
			GodotSpace2D::ELAPSED_TIME_SETUP_CONSTRAINTS, profile_endtime - profile_begtime);
		profile_begtime = profile_endtime;
	}

	/* PRE-SOLVE CONSTRAINT ISLANDS */

	for (uint32_t island_index = 0; island_index < island_count; ++island_index) {
		_step2d_pre_solve_island(r_s, std::get<4>(r_s)[island_index]);
	}

	/* SOLVE CONSTRAINT ISLANDS */

	int iterations = std::get<1>(r_s);
	for (int iter = 0; iter < iterations; ++iter) {
		for (uint32_t island_index = 0; island_index < island_count; ++island_index) {
			LocalVector<GodotConstraint2D*>& ci = std::get<4>(r_s)[island_index];
			for (uint32_t c_idx = 0; c_idx < ci.size(); ++c_idx) {
				ci[c_idx]->solve(p_delta);
			}
		}
	}

	{
		profile_endtime = OS::get_ticks_usec();
		p_space->set_elapsed_time(
			GodotSpace2D::ELAPSED_TIME_SOLVE_CONSTRAINTS, profile_endtime - profile_begtime);
		profile_begtime = profile_endtime;
	}

	/* INTEGRATE VELOCITIES */

	b = body_list->first();
	while (b) {
		const SelfList<GodotBody2D>* n = b->next();
		b->self()->integrate_velocities(p_delta);
		b = n;
	}

	/* SLEEP / WAKE UP ISLANDS */

	for (uint32_t island_index = 0; island_index < body_island_count; ++island_index) {
		_step2d_check_suspend(r_s, std::get<3>(r_s)[island_index]);
	}

	{
		profile_endtime = OS::get_ticks_usec();
		p_space->set_elapsed_time(
			GodotSpace2D::ELAPSED_TIME_INTEGRATE_VELOCITIES, profile_endtime - profile_begtime);
	}

	std::get<5>(r_s).clear();

	p_space->unlock();
	std::get<0>(r_s)++;
}

GodotStep2D* step2d_alloc()
{
	GodotStep2D* s = memnew(GodotStep2D);
	std::get<0>(*s) = 1;
	std::get<3>(*s).reserve(BODY_ISLAND_COUNT_RESERVE);
	std::get<4>(*s).reserve(ISLAND_COUNT_RESERVE);
	std::get<5>(*s).reserve(CONSTRAINT_COUNT_RESERVE);
	return s;
}

#include "servers/display/display_server.h"

// --- GodotCollisionObject2D ---

void GodotCollisionObject2D::add_shape(GodotShape2D *p_shape, const Transform2D &p_transform, bool p_disabled) {
	Shape s;
	std::get<4>(s) = p_shape;
	std::get<0>(s) = p_transform;
	std::get<1>(s) = std::get<0>(s).affine_inverse();
	std::get<2>(s) = 0; //needs update
	std::get<5>(s) = p_disabled;
	std::get<6>(s) = false;
	std::get<7>(s) = 0;
	std::get<8>(s) = Vector2(0, 1);
	shapes.push_back(s);
	p_shape->add_owner(this);

	if (!pending_shape_update_list.in_list()) {
		if (GodotPhysicsServer2D *server = PhysicsServer2D::get_driver()) {
			server->pending_shape_update_list.add(&pending_shape_update_list);
		}
	}
}

void GodotCollisionObject2D::set_shape(int p_index, GodotShape2D *p_shape) {
	ERR_FAIL_INDEX(p_index, shapes.size());
	std::get<4>(shapes[p_index])->remove_owner(this);
	std::get<4>(shapes.write[p_index]) = p_shape;

	p_shape->add_owner(this);

	if (!pending_shape_update_list.in_list()) {
		if (GodotPhysicsServer2D *server = PhysicsServer2D::get_driver()) {
			server->pending_shape_update_list.add(&pending_shape_update_list);
		}
	}
}

void GodotCollisionObject2D::set_shape_transform(int p_index, const Transform2D &p_transform) {
	ERR_FAIL_INDEX(p_index, shapes.size());

	std::get<0>(shapes.write[p_index]) = p_transform;
	std::get<1>(shapes.write[p_index]) = p_transform.affine_inverse();

	if (!pending_shape_update_list.in_list()) {
		if (GodotPhysicsServer2D *server = PhysicsServer2D::get_driver()) {
			server->pending_shape_update_list.add(&pending_shape_update_list);
		}
	}
}

void GodotCollisionObject2D::set_shape_disabled(int p_idx, bool p_disabled) {
	ERR_FAIL_INDEX(p_idx, shapes.size());

	GodotCollisionObject2D::Shape &shape = shapes.write[p_idx];
	if (std::get<5>(shape) == p_disabled) {
		return;
	}

	std::get<5>(shape) = p_disabled;

	if (!space) {
		return;
	}

	if (p_disabled && std::get<2>(shape) != 0) {
		bp2d_remove(*space->get_broadphase(), std::get<2>(shape));
		std::get<2>(shape) = 0;
		if (!pending_shape_update_list.in_list()) {
			if (GodotPhysicsServer2D *server = PhysicsServer2D::get_driver()) {
				server->pending_shape_update_list.add(&pending_shape_update_list);
			}
		}
	} else if (!p_disabled && std::get<2>(shape) == 0) {
		if (!pending_shape_update_list.in_list()) {
			if (GodotPhysicsServer2D *server = PhysicsServer2D::get_driver()) {
				server->pending_shape_update_list.add(&pending_shape_update_list);
			}
		}
	}
}

void GodotCollisionObject2D::remove_shape(GodotShape2D *p_shape) {
	//remove a shape, all the times it appears
	for (int i = 0; i < shapes.size(); i++) {
		if (std::get<4>(shapes[i]) == p_shape) {
			remove_shape(i);
			i--;
		}
	}
}

void GodotCollisionObject2D::remove_shape(int p_index) {
	//remove anything from shape to be erased to end, so subindices don't change
	ERR_FAIL_INDEX(p_index, shapes.size());
	for (int i = p_index; i < shapes.size(); i++) {
		if (std::get<2>(shapes[i]) == 0) {
			continue;
		}
		//should never get here with a null owner
		bp2d_remove(*space->get_broadphase(), std::get<2>(shapes[i]));
		std::get<2>(shapes.write[i]) = 0;
	}
	std::get<4>(shapes[p_index])->remove_owner(this);
	shapes.remove_at(p_index);

	if (!pending_shape_update_list.in_list()) {
		if (GodotPhysicsServer2D *server = PhysicsServer2D::get_driver()) {
			server->pending_shape_update_list.add(&pending_shape_update_list);
		}
	}
}

void GodotCollisionObject2D::_set_static(bool p_static) {
	if (_static == p_static) {
		return;
	}
	_static = p_static;

	if (!space) {
		return;
	}
	for (int i = 0; i < get_shape_count(); i++) {
		const Shape &s = shapes[i];
		if (std::get<2>(s) > 0) {
			bp2d_set_static(*space->get_broadphase(), std::get<2>(s), _static);
		}
	}
}

void GodotCollisionObject2D::_unregister_shapes() {
	for (int i = 0; i < shapes.size(); i++) {
		Shape &s = shapes.write[i];
		if (std::get<2>(s) > 0) {
			bp2d_remove(*space->get_broadphase(), std::get<2>(s));
			std::get<2>(s) = 0;
		}
	}
}

void GodotCollisionObject2D::_update_shapes() {
	if (!space) {
		return;
	}

	for (int i = 0; i < shapes.size(); i++) {
		Shape &s = shapes.write[i];
		if (std::get<5>(s)) {
			continue;
		}

		//not quite correct, should compute the next matrix..
		Rect2 shape_aabb = std::get<4>(s)->get_aabb();
		Transform2D xform = transform * std::get<0>(s);
		shape_aabb = xform.xform(shape_aabb);
		shape_aabb.grow_by((std::get<3>(s).size.x + std::get<3>(s).size.y) * 0.5 * 0.05);
		std::get<3>(s) = shape_aabb;

		if (std::get<2>(s) == 0) {
			std::get<2>(s) = bp2d_create(*space->get_broadphase(), this, i, shape_aabb, _static);
			bp2d_set_static(*space->get_broadphase(), std::get<2>(s), _static);
		}

		bp2d_move(*space->get_broadphase(), std::get<2>(s), shape_aabb);
	}
}

void GodotCollisionObject2D::_update_shapes_with_motion(const Vector2 &p_motion) {
	if (!space) {
		return;
	}

	for (int i = 0; i < shapes.size(); i++) {
		Shape &s = shapes.write[i];
		if (std::get<5>(s)) {
			continue;
		}

		//not quite correct, should compute the next matrix..
		Rect2 shape_aabb = std::get<4>(s)->get_aabb();
		Transform2D xform = transform * std::get<0>(s);
		shape_aabb = xform.xform(shape_aabb);
		shape_aabb = shape_aabb.merge(Rect2(shape_aabb.position + p_motion, shape_aabb.size)); //use motion
		std::get<3>(s) = shape_aabb;

		if (std::get<2>(s) == 0) {
			std::get<2>(s) = bp2d_create(*space->get_broadphase(), this, i, shape_aabb, _static);
			bp2d_set_static(*space->get_broadphase(), std::get<2>(s), _static);
		}

		bp2d_move(*space->get_broadphase(), std::get<2>(s), shape_aabb);
	}
}

void GodotCollisionObject2D::_set_space(GodotSpace2D *p_space) {
	GodotSpace2D *old_space = space;
	space = p_space;

	if (old_space) {
		old_space->remove_object(this);

		for (int i = 0; i < shapes.size(); i++) {
			Shape &s = shapes.write[i];
			if (std::get<2>(s)) {
				bp2d_remove(*old_space->get_broadphase(), std::get<2>(s));
				std::get<2>(s) = 0;
			}
		}
	}

	if (space) {
		space->add_object(this);
		_update_shapes();
	}
}

void GodotCollisionObject2D::_shape_changed() {
	_update_shapes();
	_shapes_changed();
}

GodotCollisionObject2D::GodotCollisionObject2D(Type p_type) :
		pending_shape_update_list(this) {
	type = p_type;
}

// --- GodotArea2D ---

GodotArea2D::BodyKey GodotArea2D::_make_body_key(GodotBody2D* p_body, uint32_t p_body_shape, uint32_t p_area_shape)
{
	return BodyKey(p_body->get_self().get_id(), Pair<uint32_t, uint32_t>(p_body_shape, p_area_shape));
}

GodotArea2D::BodyKey GodotArea2D::_make_body_key(GodotArea2D* p_body, uint32_t p_body_shape, uint32_t p_area_shape)
{
	return BodyKey(p_body->get_self().get_id(), Pair<uint32_t, uint32_t>(p_body_shape, p_area_shape));
}

void GodotArea2D::_shapes_changed()
{
	if (!moved_list.in_list() && get_space()) {
		get_space()->area_add_to_moved_list(&moved_list);
	}
}

void GodotArea2D::set_transform(const Transform2D& p_transform)
{
	if (!moved_list.in_list() && get_space()) {
		get_space()->area_add_to_moved_list(&moved_list);
	}

	_set_transform(p_transform);
	_set_inv_transform(p_transform.affine_inverse());
}

void GodotArea2D::set_space(GodotSpace2D* p_space)
{
	if (get_space()) {
		if (monitor_query_list.in_list()) {
			get_space()->area_remove_from_monitor_query_list(&monitor_query_list);
		}
		if (moved_list.in_list()) {
			get_space()->area_remove_from_moved_list(&moved_list);
		}
	}

	monitored_bodies.clear();
	monitored_areas.clear();

	_set_space(p_space);

	if (!moved_list.in_list() && get_space()) {
		get_space()->area_add_to_moved_list(&moved_list);
	}
}

void GodotArea2D::_set_space_override_mode(
	PS2DE::AreaSpaceOverrideMode& r_mode, PS2DE::AreaSpaceOverrideMode p_new_mode)
{
	bool do_override = p_new_mode != PS2DE::AREA_SPACE_OVERRIDE_DISABLED;
	if (do_override == (r_mode != PS2DE::AREA_SPACE_OVERRIDE_DISABLED)) {
		return;
	}
	_unregister_shapes();
	r_mode = p_new_mode;
	_shape_changed();
}

void GodotArea2D::_queue_monitor_update()
{
	ERR_FAIL_NULL(get_space());

	if (!monitor_query_list.in_list()) {
		get_space()->area_add_to_monitor_query_list(&monitor_query_list);
	}
}

void GodotArea2D::set_monitorable(bool p_monitorable)
{
	if (monitorable == p_monitorable) {
		return;
	}

	monitorable = p_monitorable;
	_set_static(!monitorable);
	_shapes_changed();
}

void GodotArea2D::compute_gravity(const Vector2& p_position, Vector2& r_gravity) const
{
	if (is_gravity_point()) {
		const real_t gr_unit_dist = get_gravity_point_unit_distance();
		Vector2 v = get_transform().xform(get_gravity_vector()) - p_position;
		if (gr_unit_dist > 0) {
			const real_t v_length_sq = v.length_squared();
			if (v_length_sq > 0) {
				const real_t gravity_strength =
					get_gravity() * gr_unit_dist * gr_unit_dist / v_length_sq;
				r_gravity = v.normalized() * gravity_strength;
			}
			else {
				r_gravity = Vector2();
			}
		}
		else {
			r_gravity = v.normalized() * get_gravity();
		}
	}
	else {
		r_gravity = get_gravity_vector() * get_gravity();
	}
}

GodotArea2D::GodotArea2D()
	: GodotCollisionObject2D(TYPE_AREA), monitor_query_list(this), moved_list(this)
{
	_set_static(true); // areas are not active by default
}

GodotArea2D::~GodotArea2D() {}

void GodotArea2D::call_queries() {}

// --- GodotBody2D ---

void GodotBody2D::_mass_properties_changed()
{
	if (get_space() && !mass_properties_update_list.in_list()) {
		get_space()->body_add_to_mass_properties_update_list(&mass_properties_update_list);
	}
}

void GodotBody2D::update_mass_properties()
{
	switch (mode) {
	case PS2DE::BODY_MODE_RIGID: {
		real_t total_area = 0;
		for (int i = 0; i < get_shape_count(); i++) {
			if (is_shape_disabled(i)) {
				continue;
			}
			total_area += get_shape_aabb(i).get_area();
		}

		if (calculate_center_of_mass) {
			center_of_mass_local = Vector2();

			if (total_area != 0.0) {
				for (int i = 0; i < get_shape_count(); i++) {
					if (is_shape_disabled(i)) {
						continue;
					}

					real_t area = get_shape_aabb(i).get_area();

					real_t mass_new = area * mass / total_area;

					// NOTE: we assume that the shape origin is also its center of mass.
					center_of_mass_local += mass_new * get_shape_transform(i).get_origin();
				}

				center_of_mass_local /= mass;
			}
		}

		if (calculate_inertia) {
			inertia = 0;

			for (int i = 0; i < get_shape_count(); i++) {
				if (is_shape_disabled(i)) {
					continue;
				}

				const GodotShape2D* shape = get_shape(i);

				real_t area = get_shape_aabb(i).get_area();
				if (area == 0.0) {
					continue;
				}

				real_t mass_new = area * mass / total_area;

				Transform2D mtx = get_shape_transform(i);
				Vector2 scale = mtx.get_scale();
				Vector2 shape_origin = mtx.get_origin() - center_of_mass_local;
				inertia += shape->get_moment_of_inertia(mass_new, scale) +
						   mass_new * shape_origin.length_squared();
			}
		}

		_inv_inertia = inertia > 0.0 ? (1.0 / inertia) : 0.0;

		if (mass) {
			_inv_mass = 1.0 / mass;
		}
		else {
			_inv_mass = 0;
		}

	} break;
	case PS2DE::BODY_MODE_KINEMATIC:
	case PS2DE::BODY_MODE_STATIC: {
		_inv_inertia = 0;
		_inv_mass = 0;
	} break;
	case PS2DE::BODY_MODE_RIGID_LINEAR: {
		_inv_inertia = 0;
		_inv_mass = 1.0 / mass;

	} break;
	}

	_update_transform_dependent();
}

void GodotBody2D::reset_mass_properties()
{
	calculate_inertia = true;
	calculate_center_of_mass = true;
	_mass_properties_changed();
}

void GodotBody2D::set_active(bool p_active)
{
	if (active == p_active) {
		return;
	}

	active = p_active;

	if (active) {
		if (mode == PS2DE::BODY_MODE_STATIC) {
			// Static bodies can't be active.
			active = false;
		}
		else if (get_space()) {
			get_space()->body_add_to_active_list(&active_list);
		}
	}
	else if (get_space()) {
		get_space()->body_remove_from_active_list(&active_list);
	}
}

void GodotBody2D::set_mode(PS2DE::BodyMode p_mode)
{
	PS2DE::BodyMode prev = mode;
	mode = p_mode;

	switch (p_mode) {
	case PS2DE::BODY_MODE_STATIC:
	case PS2DE::BODY_MODE_KINEMATIC: {
		_set_inv_transform(get_transform().affine_inverse());
		_inv_mass = 0;
		_inv_inertia = 0;
		_set_static(p_mode == PS2DE::BODY_MODE_STATIC);
		set_active(p_mode == PS2DE::BODY_MODE_KINEMATIC && contacts.size());
		linear_velocity = Vector2();
		angular_velocity = 0;
		if (mode == PS2DE::BODY_MODE_KINEMATIC && prev != mode) {
			first_time_kinematic = true;
		}
	} break;
	case PS2DE::BODY_MODE_RIGID: {
		_inv_mass = mass > 0 ? (1.0 / mass) : 0;
		if (!calculate_inertia) {
			_inv_inertia = 1.0 / inertia;
		}
		_mass_properties_changed();
		_set_static(false);
		set_active(true);

	} break;
	case PS2DE::BODY_MODE_RIGID_LINEAR: {
		_inv_mass = mass > 0 ? (1.0 / mass) : 0;
		_inv_inertia = 0;
		angular_velocity = 0;
		_set_static(false);
		set_active(true);
	}
	}
}

PS2DE::BodyMode GodotBody2D::get_mode() const { return mode; }

void GodotBody2D::_shapes_changed()
{
	_mass_properties_changed();
	wakeup();
	wakeup_neighbours();
}

void GodotBody2D::set_space(GodotSpace2D* p_space)
{
	if (get_space()) {
		wakeup_neighbours();

		if (mass_properties_update_list.in_list()) {
			get_space()->body_remove_from_mass_properties_update_list(&mass_properties_update_list);
		}
		if (active_list.in_list()) {
			get_space()->body_remove_from_active_list(&active_list);
		}
		if (direct_state_query_list.in_list()) {
			get_space()->body_remove_from_state_query_list(&direct_state_query_list);
		}
	}

	_set_space(p_space);

	if (get_space()) {
		_mass_properties_changed();

		if (active && !active_list.in_list()) {
			get_space()->body_add_to_active_list(&active_list);
		}
	}
}

void GodotBody2D::_update_transform_dependent()
{
	center_of_mass = get_transform().basis_xform(center_of_mass_local);
}

void GodotBody2D::wakeup_neighbours()
{
	for (const Pair<GodotConstraint2D*, int>& E : constraint_list) {
		const GodotConstraint2D* c = E.first;
		GodotBody2D** n = c->get_body_ptr();
		int bc = c->get_body_count();

		for (int i = 0; i < bc; i++) {
			if (i == E.second) {
				continue;
			}
			GodotBody2D* b = n[i];
			if (b->mode < PS2DE::BODY_MODE_RIGID) {
				continue;
			}

			if (!b->is_active()) {
				b->set_active(true);
			}
		}
	}
}

bool GodotBody2D::sleep_test(real_t p_step)
{
	if (mode == PS2DE::BODY_MODE_STATIC || mode == PS2DE::BODY_MODE_KINEMATIC) {
		return true;
	}
	else if (!can_sleep) {
		return false;
	}

	ERR_FAIL_NULL_V(get_space(), true);

	if (Math::abs(angular_velocity) < get_space()->get_body_angular_velocity_sleep_threshold() &&
		Math::abs(linear_velocity.length_squared()) <
			get_space()->get_body_linear_velocity_sleep_threshold() *
				get_space()->get_body_linear_velocity_sleep_threshold()) {
		still_time += p_step;

		return still_time > get_space()->get_body_time_to_sleep();
	}
	else {
		still_time = 0;
		return false;
	}
}

PhysicsDirectBodyState2D* GodotBody2D::get_direct_state()
{
	if (!direct_state) {
		direct_state = memnew(PhysicsDirectBodyState2D(this));
	}
	return direct_state;
}

GodotBody2D::GodotBody2D()
	: GodotCollisionObject2D(TYPE_BODY), active_list(this), mass_properties_update_list(this),
	  direct_state_query_list(this)
{
	_set_static(false);
}

GodotBody2D::~GodotBody2D() { memdelete(direct_state); }

void GodotBody2D::integrate_forces(real_t p_step)
{
	if (mode == PS2DE::BODY_MODE_STATIC) {
		return;
	}
	ERR_FAIL_NULL(get_space());
	GodotArea2D* def_area = get_space()->get_default_area();
	if (def_area) {
		def_area->compute_gravity(get_transform().get_origin(), gravity);
		gravity *= gravity_scale;
		total_linear_damp = linear_damp + def_area->get_linear_damp();
		total_angular_damp = angular_damp + def_area->get_angular_damp();
	} else {
		gravity = Vector2(0, 980.0f) * gravity_scale;
		total_linear_damp = linear_damp;
		total_angular_damp = angular_damp;
	}

	prev_linear_velocity = linear_velocity;
	prev_angular_velocity = angular_velocity;
	biased_linear_velocity = Vector2();
	biased_angular_velocity = 0.0;

	if (!omit_force_integration && (mode == PS2DE::BODY_MODE_RIGID || mode == PS2DE::BODY_MODE_RIGID_LINEAR)) {
		linear_velocity += (gravity + (applied_force + constant_force) * _inv_mass) * p_step;
		if (mode == PS2DE::BODY_MODE_RIGID) {
			angular_velocity += ((applied_torque + constant_torque) * _inv_inertia) * p_step;
		}
		real_t ldamp = MAX((real_t)0.0, (real_t)1.0 - p_step * total_linear_damp);
		real_t adamp = MAX((real_t)0.0, (real_t)1.0 - p_step * total_angular_damp);
		linear_velocity *= ldamp;
		angular_velocity *= adamp;
	}

	applied_force = Vector2();
	applied_torque = 0.0;
	contact_count = 0;

	_update_shapes_with_motion(linear_velocity * p_step);
}

void GodotBody2D::integrate_velocities(real_t p_step)
{
	if (mode == PS2DE::BODY_MODE_STATIC) {
		return;
	}
	if (mode == PS2DE::BODY_MODE_KINEMATIC) {
		_update_shapes();
		return;
	}
	Vector2 total_lv = linear_velocity + biased_linear_velocity;
	real_t total_av = angular_velocity + biased_angular_velocity;
	real_t new_rot = get_transform().get_rotation() + total_av * p_step;
	Vector2 new_pos = get_transform().get_origin() + total_lv * p_step;
	Transform2D next_xform(new_rot, get_transform().get_scale(), get_transform().get_skew(), new_pos);
	_set_transform(next_xform);
	_set_inv_transform(next_xform.affine_inverse());
	_update_transform_dependent();
}

void GodotBody2D::call_queries() {}

// --- PhysicsDirectBodyState2D ---

PhysicsDirectBodyState2D::PhysicsDirectBodyState2D(GodotBody2D* p_body) : body(p_body) {}

Vector2 PhysicsDirectBodyState2D::get_total_gravity() const { return body->gravity; }

real_t PhysicsDirectBodyState2D::get_total_angular_damp() const
{
	return body->total_angular_damp;
}

real_t PhysicsDirectBodyState2D::get_total_linear_damp() const
{
	return body->total_linear_damp;
}

Vector2 PhysicsDirectBodyState2D::get_center_of_mass() const
{
	return body->get_center_of_mass();
}

Vector2 PhysicsDirectBodyState2D::get_center_of_mass_local() const
{
	return body->get_center_of_mass_local();
}

real_t PhysicsDirectBodyState2D::get_inverse_mass() const { return body->get_inv_mass(); }

real_t PhysicsDirectBodyState2D::get_inverse_inertia() const
{
	return body->get_inv_inertia();
}

void PhysicsDirectBodyState2D::set_linear_velocity(const Vector2& p_velocity)
{
	body->wakeup();
	body->set_linear_velocity(p_velocity);
}

Vector2 PhysicsDirectBodyState2D::get_linear_velocity() const
{
	return body->get_linear_velocity();
}

void PhysicsDirectBodyState2D::set_angular_velocity(real_t p_velocity)
{
	body->wakeup();
	body->set_angular_velocity(p_velocity);
}

real_t PhysicsDirectBodyState2D::get_angular_velocity() const
{
	return body->get_angular_velocity();
}

void PhysicsDirectBodyState2D::set_transform(const Transform2D& p_transform)
{
	body->wakeup();
	body->_set_transform(p_transform);
	body->_set_inv_transform(p_transform.affine_inverse());
	body->_update_transform_dependent();
}

Transform2D PhysicsDirectBodyState2D::get_transform() const { return body->get_transform(); }

Vector2 PhysicsDirectBodyState2D::get_velocity_at_local_position(
	const Vector2& p_position) const
{
	return body->get_velocity_in_local_point(p_position);
}

void PhysicsDirectBodyState2D::apply_central_impulse(const Vector2& p_impulse)
{
	body->wakeup();
	body->apply_central_impulse(p_impulse);
}

void PhysicsDirectBodyState2D::apply_impulse(
	const Vector2& p_impulse, const Vector2& p_position)
{
	body->wakeup();
	body->apply_impulse(p_impulse, p_position);
}

void PhysicsDirectBodyState2D::apply_torque_impulse(real_t p_torque)
{
	body->wakeup();
	body->apply_torque_impulse(p_torque);
}

void PhysicsDirectBodyState2D::apply_central_force(const Vector2& p_force)
{
	body->wakeup();
	body->apply_central_force(p_force);
}

void PhysicsDirectBodyState2D::apply_force(const Vector2& p_force, const Vector2& p_position)
{
	body->wakeup();
	body->apply_force(p_force, p_position);
}

void PhysicsDirectBodyState2D::apply_torque(real_t p_torque)
{
	body->wakeup();
	body->apply_torque(p_torque);
}

void PhysicsDirectBodyState2D::add_constant_central_force(const Vector2& p_force)
{
	body->wakeup();
	body->add_constant_central_force(p_force);
}

void PhysicsDirectBodyState2D::add_constant_force(
	const Vector2& p_force, const Vector2& p_position)
{
	body->wakeup();
	body->add_constant_force(p_force, p_position);
}

void PhysicsDirectBodyState2D::add_constant_torque(real_t p_torque)
{
	body->wakeup();
	body->add_constant_torque(p_torque);
}

void PhysicsDirectBodyState2D::set_constant_force(const Vector2& p_force)
{
	if (!p_force.is_zero_approx()) {
		body->wakeup();
	}
	body->set_constant_force(p_force);
}

Vector2 PhysicsDirectBodyState2D::get_constant_force() const
{
	return body->get_constant_force();
}

void PhysicsDirectBodyState2D::set_constant_torque(real_t p_torque)
{
	if (!Math::is_zero_approx(p_torque)) {
		body->wakeup();
	}
	body->set_constant_torque(p_torque);
}

real_t PhysicsDirectBodyState2D::get_constant_torque() const
{
	return body->get_constant_torque();
}

void PhysicsDirectBodyState2D::set_sleep_state(bool p_enable) { body->set_active(!p_enable); }

bool PhysicsDirectBodyState2D::is_sleeping() const { return !body->is_active(); }

void PhysicsDirectBodyState2D::set_collision_layer(uint32_t p_layer)
{
	body->set_collision_layer(p_layer);
}

uint32_t PhysicsDirectBodyState2D::get_collision_layer() const
{
	return body->get_collision_layer();
}

void PhysicsDirectBodyState2D::set_collision_mask(uint32_t p_mask)
{
	body->set_collision_mask(p_mask);
}

uint32_t PhysicsDirectBodyState2D::get_collision_mask() const
{
	return body->get_collision_mask();
}

int PhysicsDirectBodyState2D::get_contact_count() const { return body->contact_count; }

Vector2 PhysicsDirectBodyState2D::get_contact_local_position(int p_contact_idx) const
{
	ERR_FAIL_INDEX_V(p_contact_idx, body->contact_count, Vector2());
	return std::get<0>(body->contacts[p_contact_idx]);
}

Vector2 PhysicsDirectBodyState2D::get_contact_local_normal(int p_contact_idx) const
{
	ERR_FAIL_INDEX_V(p_contact_idx, body->contact_count, Vector2());
	return std::get<1>(body->contacts[p_contact_idx]);
}

int PhysicsDirectBodyState2D::get_contact_local_shape(int p_contact_idx) const
{
	ERR_FAIL_INDEX_V(p_contact_idx, body->contact_count, -1);
	return std::get<4>(body->contacts[p_contact_idx]);
}

Vector2 PhysicsDirectBodyState2D::get_contact_local_velocity_at_position(
	int p_contact_idx) const
{
	ERR_FAIL_INDEX_V(p_contact_idx, body->contact_count, Vector2());
	return std::get<2>(body->contacts[p_contact_idx]);
}

RID PhysicsDirectBodyState2D::get_contact_collider(int p_contact_idx) const
{
	ERR_FAIL_INDEX_V(p_contact_idx, body->contact_count, RID());
	return std::get<7>(body->contacts[p_contact_idx]);
}

Vector2 PhysicsDirectBodyState2D::get_contact_collider_position(int p_contact_idx) const
{
	ERR_FAIL_INDEX_V(p_contact_idx, body->contact_count, Vector2());
	return std::get<5>(body->contacts[p_contact_idx]);
}

int PhysicsDirectBodyState2D::get_contact_collider_shape(int p_contact_idx) const
{
	ERR_FAIL_INDEX_V(p_contact_idx, body->contact_count, 0);
	return std::get<6>(body->contacts[p_contact_idx]);
}

Vector2 PhysicsDirectBodyState2D::get_contact_collider_velocity_at_position(
	int p_contact_idx) const
{
	ERR_FAIL_INDEX_V(p_contact_idx, body->contact_count, Vector2());
	return std::get<8>(body->contacts[p_contact_idx]);
}

Vector2 PhysicsDirectBodyState2D::get_contact_impulse(int p_contact_idx) const
{
	ERR_FAIL_INDEX_V(p_contact_idx, body->contact_count, Vector2());
	return std::get<9>(body->contacts[p_contact_idx]);
}

PhysicsDirectSpaceState2D* PhysicsDirectBodyState2D::get_space_state()
{
	return body->get_space()->get_direct_state();
}

real_t PhysicsDirectBodyState2D::get_step() const
{
	return body->get_space()->get_last_step();
}

void PhysicsDirectBodyState2D::integrate_forces()
{
	real_t step = get_step();
	Vector2 lv = get_linear_velocity();
	lv += get_total_gravity() * step;

	real_t av = get_angular_velocity();

	real_t damp = 1.0 - step * get_total_linear_damp();

	if (damp < 0) { // reached zero in the given time
		damp = 0;
	}

	lv *= damp;

	damp = 1.0 - step * get_total_angular_damp();

	if (damp < 0) { // reached zero in the given time
		damp = 0;
	}

	av *= damp;

	set_linear_velocity(lv);
	set_angular_velocity(av);
}

#include "servers/display/display_server.h"
#include "servers/display/display_server.h"

void GodotShape2D::configure(const Rect2& p_aabb)
{
	aabb = p_aabb;
	configured = true;
	for (const KeyValue<GodotCollisionObject2D*, int>& E : owners) {
		E.key->_shape_changed();
	}
}

Vector2 GodotShape2D::get_support(const Vector2& p_normal) const
{
	Vector2 res[2];
	int amnt;
	get_supports(p_normal, res, amnt);
	return res[0];
}

void GodotShape2D::add_owner(GodotCollisionObject2D* p_owner)
{
	HashMap<GodotCollisionObject2D*, int>::Iterator E = owners.find(p_owner);
	if (E) {
		E->value++;
	}
	else {
		owners[p_owner] = 1;
	}
}

void GodotShape2D::remove_owner(GodotCollisionObject2D* p_owner)
{
	HashMap<GodotCollisionObject2D*, int>::Iterator E = owners.find(p_owner);
	ERR_FAIL_COND(!E);
	E->value--;
	if (E->value == 0) {
		owners.remove(E);
	}
}

bool GodotShape2D::is_owner(GodotCollisionObject2D* p_owner) const { return owners.has(p_owner); }

const HashMap<GodotCollisionObject2D*, int>& GodotShape2D::get_owners() const { return owners; }

GodotShape2D::~GodotShape2D()
{
	ERR_FAIL_COND(owners.size());
	if (convex_points) {
		memdelete_arr(convex_points);
	}
}

void GodotShape2D::set_world_boundary(const Vector2& p_normal, real_t p_d)
{
	ERR_FAIL_COND(type != PS2DE::SHAPE_WORLD_BOUNDARY);
	wb_normal = p_normal;
	wb_d = p_d;
	configure(Rect2(Vector2(-1e15, -1e15), Vector2(1e15 * 2.0, 1e15 * 2.0)));
}

void GodotShape2D::set_separation_ray(real_t p_length, bool p_slide_on_slope)
{
	ERR_FAIL_COND(type != PS2DE::SHAPE_SEPARATION_RAY);
	ray_length = p_length;
	slide_on_slope = p_slide_on_slope;
	configure(Rect2(0, 0, 0.001, MAX(ray_length, (real_t)0.1)));
}

void GodotShape2D::set_segment(const Vector2& p_a, const Vector2& p_b)
{
	ERR_FAIL_COND(type != PS2DE::SHAPE_SEGMENT);
	seg_a = p_a;
	seg_b = p_b;
	seg_n = (seg_b - seg_a).orthogonal().normalized();

	Rect2 r(seg_a, Size2());
	r.expand_to(seg_b);
	if (r.size.x == 0) {
		r.size.x = 0.001;
	}
	if (r.size.y == 0) {
		r.size.y = 0.001;
	}
	configure(r);
}

void GodotShape2D::set_circle(real_t p_radius)
{
	ERR_FAIL_COND(type != PS2DE::SHAPE_CIRCLE);
	radius = p_radius;
	configure(Rect2(-radius, -radius, radius * 2.0, radius * 2.0));
}

void GodotShape2D::set_rectangle(const Vector2& p_half_extents)
{
	ERR_FAIL_COND(type != PS2DE::SHAPE_RECTANGLE);
	half_extents = p_half_extents;
	configure(Rect2(-half_extents, half_extents * 2.0));
}

void GodotShape2D::set_capsule(real_t p_height, real_t p_radius)
{
	ERR_FAIL_COND(type != PS2DE::SHAPE_CAPSULE);
	height = p_height;
	radius = p_radius;
	if (height < radius * 2.0) {
		height = radius * 2.0;
	}
	configure(Rect2(Point2(-radius, -height * 0.5), Size2(radius * 2.0, height)));
}

void GodotShape2D::set_convex_polygon(const Vector<Vector2>& p_points)
{
	ERR_FAIL_COND(type != PS2DE::SHAPE_CONVEX_POLYGON);
	if (convex_points) {
		memdelete_arr(convex_points);
		convex_points = nullptr;
	}
	convex_point_count = 0;

	int count = p_points.size();
	ERR_FAIL_COND(count < 3);

	Vector<Vector2> hull = Geometry2D::convex_hull(p_points);
	// convex_hull duplicates the first point at the end in counter-clockwise order.
	if (hull.size() > 1 && hull[0] == hull[hull.size() - 1]) {
		hull.resize(hull.size() - 1);
	}
	ERR_FAIL_COND(hull.size() < 3);

	convex_point_count = hull.size();
	convex_points = memnew_arr(ConvexPoint, convex_point_count);

	Rect2 r(hull[0], Size2());
	for (int i = 0; i < convex_point_count; i++) {
		convex_points[i].first = hull[i];
		r.expand_to(hull[i]);
	}
	for (int i = 0; i < convex_point_count; i++) {
		Vector2 next = convex_points[(i + 1) % convex_point_count].first;
		convex_points[i].second = (next - convex_points[i].first).orthogonal().normalized();
	}
	configure(r);
}

void GodotShape2D::set_concave_polygon(const Vector<Vector2>& p_segments)
{
	ERR_FAIL_COND(type != PS2DE::SHAPE_CONCAVE_POLYGON);
	int len = p_segments.size();
	ERR_FAIL_COND(len % 2 != 0);

	concave_segments.clear();
	concave_points.clear();
	concave_bvh.clear();
	concave_bvh_depth = 0;

	if (len == 0) {
		configure(Rect2());
		return;
	}

	const Vector2* arr = p_segments.ptr();
	HashMap<Point2, int> pointmap;
	concave_segments.resize(len / 2);

	Rect2 global_aabb(arr[0], Size2());
	Vector<BVH> bvh_list;
	bvh_list.resize(len / 2);

	for (int i = 0; i < len / 2; i++) {
		Point2 a = arr[i * 2 + 0];
		Point2 b = arr[i * 2 + 1];

		int idx_a;
		HashMap<Point2, int>::Iterator E_a = pointmap.find(a);
		if (E_a) {
			idx_a = E_a->value;
		}
		else {
			idx_a = pointmap.size();
			pointmap[a] = idx_a;
		}

		int idx_b;
		HashMap<Point2, int>::Iterator E_b = pointmap.find(b);
		if (E_b) {
			idx_b = E_b->value;
		}
		else {
			idx_b = pointmap.size();
			pointmap[b] = idx_b;
		}

		concave_segments.write[i] = Vector2i(idx_a, idx_b);

		Rect2 s_aabb(a, Size2());
		s_aabb.expand_to(b);
		global_aabb.expand_to(a);
		global_aabb.expand_to(b);

		bvh_list.write[i].first = s_aabb;
		bvh_list.write[i].second = Vector2i(-1, i);
	}

	concave_points.resize(pointmap.size());
	for (const KeyValue<Point2, int>& E : pointmap) {
		concave_points.write[E.value] = E.key;
	}

	concave_bvh_depth = 1;
	_generate_bvh(bvh_list.ptrw(), bvh_list.size(), 1);
	configure(global_aabb);
}

void GodotShape2D::project_range(
	const Vector2& p_normal, const Transform2D& p_transform, real_t& r_min, real_t& r_max) const
{
	switch (type) {
	case PS2DE::SHAPE_WORLD_BOUNDARY:
		project_range_t<PS2DE::SHAPE_WORLD_BOUNDARY>(p_normal, p_transform, r_min, r_max);
		break;
	case PS2DE::SHAPE_SEPARATION_RAY:
		project_range_t<PS2DE::SHAPE_SEPARATION_RAY>(p_normal, p_transform, r_min, r_max);
		break;
	case PS2DE::SHAPE_SEGMENT:
		project_range_t<PS2DE::SHAPE_SEGMENT>(p_normal, p_transform, r_min, r_max);
		break;
	case PS2DE::SHAPE_CIRCLE:
		project_range_t<PS2DE::SHAPE_CIRCLE>(p_normal, p_transform, r_min, r_max);
		break;
	case PS2DE::SHAPE_RECTANGLE:
		project_range_t<PS2DE::SHAPE_RECTANGLE>(p_normal, p_transform, r_min, r_max);
		break;
	case PS2DE::SHAPE_CAPSULE:
		project_range_t<PS2DE::SHAPE_CAPSULE>(p_normal, p_transform, r_min, r_max);
		break;
	case PS2DE::SHAPE_CONVEX_POLYGON:
		project_range_t<PS2DE::SHAPE_CONVEX_POLYGON>(p_normal, p_transform, r_min, r_max);
		break;
	default:
		r_min = 0;
		r_max = 0;
		ERR_FAIL_MSG("Unsupported call to project_range in GodotShape2D");
	}
}

void GodotShape2D::project_range_cast(const Vector2& p_cast, const Vector2& p_normal,
	const Transform2D& p_transform, real_t& r_min, real_t& r_max) const
{
	switch (type) {
	case PS2DE::SHAPE_WORLD_BOUNDARY:
		project_range_cast_t<PS2DE::SHAPE_WORLD_BOUNDARY>(
			p_cast, p_normal, p_transform, r_min, r_max);
		break;
	case PS2DE::SHAPE_SEPARATION_RAY:
		project_range_cast_t<PS2DE::SHAPE_SEPARATION_RAY>(
			p_cast, p_normal, p_transform, r_min, r_max);
		break;
	case PS2DE::SHAPE_SEGMENT:
		project_range_cast_t<PS2DE::SHAPE_SEGMENT>(p_cast, p_normal, p_transform, r_min, r_max);
		break;
	case PS2DE::SHAPE_CIRCLE:
		project_range_cast_t<PS2DE::SHAPE_CIRCLE>(p_cast, p_normal, p_transform, r_min, r_max);
		break;
	case PS2DE::SHAPE_RECTANGLE:
		project_range_cast_t<PS2DE::SHAPE_RECTANGLE>(p_cast, p_normal, p_transform, r_min, r_max);
		break;
	case PS2DE::SHAPE_CAPSULE:
		project_range_cast_t<PS2DE::SHAPE_CAPSULE>(p_cast, p_normal, p_transform, r_min, r_max);
		break;
	case PS2DE::SHAPE_CONVEX_POLYGON:
		project_range_cast_t<PS2DE::SHAPE_CONVEX_POLYGON>(
			p_cast, p_normal, p_transform, r_min, r_max);
		break;
	default:
		r_min = 0;
		r_max = 0;
		ERR_FAIL_MSG("Unsupported call to project_range_cast in GodotShape2D");
	}
}

void GodotShape2D::get_supports(const Vector2& p_normal, Vector2* r_supports, int& r_amount) const
{
	switch (type) {
	case PS2DE::SHAPE_WORLD_BOUNDARY: {
		r_amount = 0;
	} break;
	case PS2DE::SHAPE_SEPARATION_RAY: {
		r_amount = 1;
		if (p_normal.y > 0) {
			*r_supports = Vector2(0, ray_length);
		}
		else {
			*r_supports = Vector2();
		}
	} break;
	case PS2DE::SHAPE_SEGMENT: {
		if (Math::abs(p_normal.dot(seg_n)) > segment_is_valid_support_threshold) {
			r_supports[0] = seg_a;
			r_supports[1] = seg_b;
			r_amount = 2;
			return;
		}

		real_t dp = p_normal.dot(seg_b - seg_a);
		if (dp > 0) {
			*r_supports = seg_b;
		}
		else {
			*r_supports = seg_a;
		}
		r_amount = 1;
	} break;
	case PS2DE::SHAPE_CIRCLE: {
		r_amount = 1;
		*r_supports = p_normal * radius;
	} break;
	case PS2DE::SHAPE_RECTANGLE: {
		for (int i = 0; i < 2; i++) {
			Vector2 ag;
			ag[i] = 1.0;
			real_t dp = ag.dot(p_normal);
			if (Math::abs(dp) <= segment_is_valid_support_threshold) {
				continue;
			}

			real_t sgn = dp > 0 ? 1.0 : -1.0;

			r_amount = 2;

			r_supports[0][i] = half_extents[i] * sgn;
			r_supports[0][i ^ 1] = half_extents[i ^ 1];

			r_supports[1][i] = half_extents[i] * sgn;
			r_supports[1][i ^ 1] = -half_extents[i ^ 1];

			return;
		}

		r_amount = 1;
		r_supports[0] = Vector2((p_normal.x < 0) ? -half_extents.x : half_extents.x,
			(p_normal.y < 0) ? -half_extents.y : half_extents.y);
	} break;
	case PS2DE::SHAPE_CAPSULE: {
		Vector2 n = p_normal;

		real_t h = height * 0.5 - radius; // half-height of the rectangle part

		if (h > 0 && Math::abs(n.x) > segment_is_valid_support_threshold) {
			// make it flat
			n.y = 0.0;
			n.x = SIGN(n.x) * radius;

			r_amount = 2;
			r_supports[0] = n;
			r_supports[0].y += h;
			r_supports[1] = n;
			r_supports[1].y -= h;
		}
		else {
			n *= radius;
			n.y += (n.y > 0) ? h : -h;
			r_amount = 1;
			*r_supports = n;
		}
	} break;
	case PS2DE::SHAPE_CONVEX_POLYGON: {
		int support_idx = -1;
		real_t d = -1e10;
		r_amount = 0;

		for (int i = 0; i < convex_point_count; i++) {
			// test point
			real_t ld = p_normal.dot(convex_points[i].first);
			if (ld > d) {
				support_idx = i;
				d = ld;
			}

			// test segment
			if (convex_points[i].second.dot(p_normal) > segment_is_valid_support_threshold) {
				r_amount = 2;
				r_supports[0] = convex_points[i].first;
				r_supports[1] = convex_points[(i + 1) % convex_point_count].first;
				return;
			}
		}

		ERR_FAIL_COND_MSG(support_idx == -1, "Convex polygon shape support not found.");

		r_amount = 1;
		r_supports[0] = convex_points[support_idx].first;
	} break;
	case PS2DE::SHAPE_CONCAVE_POLYGON: {
		real_t d = -1e10;
		int idx = -1;
		for (int i = 0; i < concave_points.size(); i++) {
			real_t ld = p_normal.dot(concave_points[i]);
			if (ld > d) {
				d = ld;
				idx = i;
			}
		}

		r_amount = 1;
		ERR_FAIL_COND(idx == -1);
		*r_supports = concave_points[idx];
	} break;
	default: {
		r_amount = 0;
	} break;
	}
}

bool GodotShape2D::contains_point(const Vector2& p_point) const
{
	switch (type) {
	case PS2DE::SHAPE_WORLD_BOUNDARY: {
		return wb_normal.dot(p_point) < wb_d;
	}
	case PS2DE::SHAPE_SEPARATION_RAY:
	case PS2DE::SHAPE_SEGMENT:
	case PS2DE::SHAPE_CONCAVE_POLYGON: {
		return false;
	}
	case PS2DE::SHAPE_CIRCLE: {
		return p_point.length_squared() < radius * radius;
	}
	case PS2DE::SHAPE_RECTANGLE: {
		real_t x = p_point.x;
		real_t y = p_point.y;
		real_t edge_x = half_extents.x;
		real_t edge_y = half_extents.y;
		return (x >= -edge_x) && (x < edge_x) && (y >= -edge_y) && (y < edge_y);
	}
	case PS2DE::SHAPE_CAPSULE: {
		Vector2 p = p_point;
		p.y = Math::abs(p.y);
		p.y -= height * 0.5 - radius;
		if (p.y < 0) {
			p.y = 0;
		}

		return p.length_squared() < radius * radius;
	}
	case PS2DE::SHAPE_CONVEX_POLYGON: {
		bool out = false;
		bool in = false;

		for (int i = 0; i < convex_point_count; i++) {
			real_t d = convex_points[i].second.dot(p_point) -
					   convex_points[i].second.dot(convex_points[i].first);
			if (d > 0) {
				out = true;
			}
			else {
				in = true;
			}
		}

		return in != out;
	}
	default:
		return false;
	}
}

bool GodotShape2D::intersect_segment(
	const Vector2& p_begin, const Vector2& p_end, Vector2& r_point, Vector2& r_normal) const
{
	switch (type) {
	case PS2DE::SHAPE_WORLD_BOUNDARY: {
		Vector2 segment = p_begin - p_end;
		real_t den = wb_normal.dot(segment);

		if (Math::abs(den) <= CMP_EPSILON) {
			return false;
		}

		real_t dist = (wb_normal.dot(p_begin) - wb_d) / den;

		if (dist < -CMP_EPSILON || dist > (1.0 + CMP_EPSILON)) {
			return false;
		}

		r_point = p_begin + segment * -dist;
		r_normal = wb_normal;

		return true;
	}
	case PS2DE::SHAPE_SEPARATION_RAY: {
		return false; // rays can't be intersected
	}
	case PS2DE::SHAPE_SEGMENT: {
		if (!Geometry2D::segment_intersects_segment(p_begin, p_end, seg_a, seg_b, &r_point)) {
			return false;
		}

		if (seg_n.dot(p_begin) > seg_n.dot(seg_a)) {
			r_normal = seg_n;
		}
		else {
			r_normal = -seg_n;
		}

		return true;
	}
	case PS2DE::SHAPE_CIRCLE: {
		Vector2 line_vec = p_end - p_begin;

		real_t a = line_vec.dot(line_vec);
		real_t b = 2 * p_begin.dot(line_vec);
		real_t c = p_begin.dot(p_begin) - radius * radius;

		real_t sqrtterm = b * b - 4 * a * c;

		if (sqrtterm < 0) {
			return false;
		}
		sqrtterm = Math::sqrt(sqrtterm);
		real_t res = (-b - sqrtterm) / (2 * a);

		if (res < 0 || res > 1 + CMP_EPSILON) {
			return false;
		}

		r_point = p_begin + line_vec * res;
		r_normal = r_point.normalized();
		return true;
	}
	case PS2DE::SHAPE_RECTANGLE: {
		return get_aabb().intersects_segment(p_begin, p_end, &r_point, &r_normal);
	}
	case PS2DE::SHAPE_CAPSULE: {
		real_t d = 1e10;
		Vector2 n = (p_end - p_begin).normalized();
		bool collided = false;

		// try spheres
		for (int i = 0; i < 2; i++) {
			Vector2 begin = p_begin;
			Vector2 end = p_end;
			real_t ofs = (i == 0) ? -height * 0.5 + radius : height * 0.5 - radius;
			begin.y += ofs;
			end.y += ofs;

			Vector2 line_vec = end - begin;

			real_t a = line_vec.dot(line_vec);
			real_t b = 2 * begin.dot(line_vec);
			real_t c = begin.dot(begin) - radius * radius;

			real_t sqrtterm = b * b - 4 * a * c;

			if (sqrtterm < 0) {
				continue;
			}

			sqrtterm = Math::sqrt(sqrtterm);
			real_t res = (-b - sqrtterm) / (2 * a);

			if (res < 0 || res > 1 + CMP_EPSILON) {
				continue;
			}

			Vector2 point = begin + line_vec * res;
			Vector2 pointf(point.x, point.y - ofs);
			real_t pd = n.dot(pointf);
			if (pd < d) {
				r_point = pointf;
				r_normal = point.normalized();
				d = pd;
				collided = true;
			}
		}

		Vector2 rpos, rnorm;
		if (Rect2(Point2(-radius, -height * 0.5 + radius), Size2(radius * 2.0, height - radius * 2))
				.intersects_segment(p_begin, p_end, &rpos, &rnorm)) {
			real_t pd = n.dot(rpos);
			if (pd < d) {
				r_point = rpos;
				r_normal = rnorm;
				d = pd;
				collided = true;
			}
		}

		return collided;
	}
	case PS2DE::SHAPE_CONVEX_POLYGON: {
		Vector2 n = (p_end - p_begin).normalized();
		real_t d = 1e10;
		bool inters = false;

		for (int i = 0; i < convex_point_count; i++) {
			Vector2 res;

			if (!Geometry2D::segment_intersects_segment(p_begin, p_end, convex_points[i].first,
					convex_points[(i + 1) % convex_point_count].first, &res)) {
				continue;
			}

			real_t nd = n.dot(res);
			if (nd < d) {
				d = nd;
				r_point = res;
				r_normal = convex_points[i].second;
				inters = true;
			}
		}

		return inters;
	}
	case PS2DE::SHAPE_CONCAVE_POLYGON: {
		if (concave_segments.is_empty() || concave_points.is_empty() || concave_bvh.is_empty()) {
			return false;
		}

		uint32_t* stack = (uint32_t*)alloca(sizeof(int) * concave_bvh_depth);

		enum
		{
			TEST_AABB_BIT = 0,
			VISIT_LEFT_BIT = 1,
			VISIT_RIGHT_BIT = 2,
			VISIT_DONE_BIT = 3,
			VISITED_BIT_SHIFT = 29,
			NODE_IDX_MASK = (1 << VISITED_BIT_SHIFT) - 1,
			VISITED_BIT_MASK = ~NODE_IDX_MASK,
		};

		Vector2 n = (p_end - p_begin).normalized();
		real_t d = 1e10;
		bool inters = false;

		int level = 0;

		const ConcaveSegment* segmentptr = &concave_segments[0];
		const Vector2* pointptr = &concave_points[0];
		const BVH* bvhptr = &concave_bvh[0];

		stack[0] = 0;
		while (true) {
			uint32_t node = stack[level] & NODE_IDX_MASK;
			const BVH& bvh2 = bvhptr[node];
			bool done = false;

			switch (stack[level] >> VISITED_BIT_SHIFT) {
			case TEST_AABB_BIT: {
				bool valid = bvh2.first.intersects_segment(p_begin, p_end);
				if (!valid) {
					stack[level] = (VISIT_DONE_BIT << VISITED_BIT_SHIFT) | node;
				}
				else {
					if (bvh2.second.x < 0) {
						const ConcaveSegment& s = segmentptr[bvh2.second.y];
						Vector2 a = pointptr[s[0]];
						Vector2 b = pointptr[s[1]];

						Vector2 res;

						if (Geometry2D::segment_intersects_segment(p_begin, p_end, a, b, &res)) {
							real_t nd = n.dot(res);
							if (nd < d) {
								d = nd;
								r_point = res;
								r_normal = (b - a).orthogonal().normalized();
								inters = true;
							}
						}

						stack[level] = (VISIT_DONE_BIT << VISITED_BIT_SHIFT) | node;
					}
					else {
						stack[level] = (VISIT_LEFT_BIT << VISITED_BIT_SHIFT) | node;
					}
				}
			}
				continue;
			case VISIT_LEFT_BIT: {
				stack[level] = (VISIT_RIGHT_BIT << VISITED_BIT_SHIFT) | node;
				stack[level + 1] = bvh2.second.x | TEST_AABB_BIT;
				level++;
			}
				continue;
			case VISIT_RIGHT_BIT: {
				stack[level] = (VISIT_DONE_BIT << VISITED_BIT_SHIFT) | node;
				stack[level + 1] = bvh2.second.y | TEST_AABB_BIT;
				level++;
			}
				continue;
			case VISIT_DONE_BIT: {
				if (level == 0) {
					done = true;
					break;
				}
				else {
					level--;
				}
			}
				continue;
			}

			if (done) {
				break;
			}
		}

		if (inters) {
			if (n.dot(r_normal) > 0) {
				r_normal = -r_normal;
			}
		}

		return inters;
	}
	default:
		return false;
	}
}

real_t GodotShape2D::get_moment_of_inertia(real_t p_mass, const Size2& p_scale) const
{
	switch (type) {
	case PS2DE::SHAPE_WORLD_BOUNDARY:
	case PS2DE::SHAPE_SEPARATION_RAY:
	case PS2DE::SHAPE_CONCAVE_POLYGON: {
		return 0;
	}
	case PS2DE::SHAPE_SEGMENT: {
		return p_mass * ((seg_a * p_scale).distance_squared_to(seg_b * p_scale)) / 12;
	}
	case PS2DE::SHAPE_CIRCLE: {
		real_t a = radius * p_scale.x;
		real_t b = radius * p_scale.y;
		return p_mass * (a * a + b * b) / 4;
	}
	case PS2DE::SHAPE_RECTANGLE: {
		Vector2 he2 = half_extents * 2 * p_scale;
		return p_mass * he2.dot(he2) / 12.0;
	}
	case PS2DE::SHAPE_CAPSULE: {
		Vector2 he2 = Vector2(radius * 2, height) * p_scale;
		return p_mass * he2.dot(he2) / 12.0;
	}
	case PS2DE::SHAPE_CONVEX_POLYGON: {
		ERR_FAIL_COND_V_MSG(convex_point_count == 0, 0, "Convex polygon shape has no points.");
		Rect2 aabb_new;
		aabb_new.position = convex_points[0].first * p_scale;
		for (int i = 0; i < convex_point_count; i++) {
			aabb_new.expand_to(convex_points[i].first * p_scale);
		}

		return p_mass * aabb_new.size.dot(aabb_new.size) / 12.0;
	}
	default:
		return 0;
	}
}

int GodotShape2D::_generate_bvh(BVH* p_bvh, int p_len, int p_depth)
{
	if (p_len == 1) {
		concave_bvh_depth = MAX(p_depth, concave_bvh_depth);
		concave_bvh.push_back(*p_bvh);
		return concave_bvh.size() - 1;
	}

	Rect2 global_aabb = p_bvh[0].first;
	for (int i = 1; i < p_len; i++) {
		global_aabb = global_aabb.merge(p_bvh[i].first);
	}

	bool use_x = global_aabb.size.x > global_aabb.size.y;
	auto bvh_cmp = [use_x](const BVH& a, const BVH& b) {
		return use_x ? ((a.first.position.x + a.first.size.x * 0.5) < (b.first.position.x + b.first.size.x * 0.5))
					 : ((a.first.position.y + a.first.size.y * 0.5) < (b.first.position.y + b.first.size.y * 0.5));
	};
	SortArray<BVH, decltype(bvh_cmp)> sort{ bvh_cmp };
	sort.sort(p_bvh, p_len);

	int median = p_len / 2;

	BVH node;
	node.first = global_aabb;
	int node_idx = concave_bvh.size();
	concave_bvh.push_back(node);

	int l = _generate_bvh(p_bvh, median, p_depth + 1);
	int r = _generate_bvh(&p_bvh[median], p_len - median, p_depth + 1);
	concave_bvh.write[node_idx].second = Vector2i(l, r);

	return node_idx;
}

void GodotShape2D::cull(
	const Rect2& p_local_aabb, QueryCallback p_callback, void* p_userdata) const
{
	ERR_FAIL_COND(type != PS2DE::SHAPE_CONCAVE_POLYGON);

	if (concave_segments.is_empty() || concave_points.is_empty() || concave_bvh.is_empty()) {
		return;
	}

	uint32_t* stack = (uint32_t*)alloca(sizeof(int) * concave_bvh_depth);

	enum
	{
		TEST_AABB_BIT = 0,
		VISIT_LEFT_BIT = 1,
		VISIT_RIGHT_BIT = 2,
		VISIT_DONE_BIT = 3,
		VISITED_BIT_SHIFT = 29,
		NODE_IDX_MASK = (1 << VISITED_BIT_SHIFT) - 1,
		VISITED_BIT_MASK = ~NODE_IDX_MASK,
	};

	int level = 0;

	const ConcaveSegment* segmentptr = &concave_segments[0];
	const Vector2* pointptr = &concave_points[0];
	const BVH* bvhptr = &concave_bvh[0];

	stack[0] = 0;
	while (true) {
		uint32_t node = stack[level] & NODE_IDX_MASK;
		const BVH& bvh2 = bvhptr[node];

		switch (stack[level] >> VISITED_BIT_SHIFT) {
		case TEST_AABB_BIT: {
			bool valid = p_local_aabb.intersects(bvh2.first);
			if (!valid) {
				stack[level] = (VISIT_DONE_BIT << VISITED_BIT_SHIFT) | node;
			}
			else {
				if (bvh2.second.x < 0) {
					const ConcaveSegment& s = segmentptr[bvh2.second.y];
					Vector2 a = pointptr[s[0]];
					Vector2 b = pointptr[s[1]];

					GodotShape2D ss(a, b, (b - a).orthogonal().normalized());

					if (p_callback(p_userdata, &ss)) {
						return;
					}
					stack[level] = (VISIT_DONE_BIT << VISITED_BIT_SHIFT) | node;
				}
				else {
					stack[level] = (VISIT_LEFT_BIT << VISITED_BIT_SHIFT) | node;
				}
			}
		}
			continue;
		case VISIT_LEFT_BIT: {
			stack[level] = (VISIT_RIGHT_BIT << VISITED_BIT_SHIFT) | node;
			stack[level + 1] = bvh2.second.x | TEST_AABB_BIT;
			level++;
		}
			continue;
		case VISIT_RIGHT_BIT: {
			stack[level] = (VISIT_DONE_BIT << VISITED_BIT_SHIFT) | node;
			stack[level + 1] = bvh2.second.y | TEST_AABB_BIT;
			level++;
		}
			continue;
		case VISIT_DONE_BIT: {
			if (level == 0) {
				return;
			}
			else {
				level--;
			}
		}
			continue;
		}
	}
}

#include "servers/display/display_server.h"

#include "servers/display/display_server.h"

using _CollectorCallback2D = std::tuple<GodotCollisionSolver2D::CallbackResult, void *, bool, bool, Vector2, Vector2 *>;

_FORCE_INLINE_ static void _collector_call(_CollectorCallback2D *p_cb, const Vector2 &p_point_A, const Vector2 &p_point_B) {
	if (std::get<2>(*p_cb)) {
		std::get<0>(*p_cb)(p_point_B, p_point_A, std::get<1>(*p_cb));
	} else {
		std::get<0>(*p_cb)(p_point_A, p_point_B, std::get<1>(*p_cb));
	}
}

typedef void (*GenerateContactsFunc)(const Vector2 *, int, const Vector2 *, int, _CollectorCallback2D *);

_FORCE_INLINE_ static void _generate_contacts_point_point(const Vector2 *p_points_A, int p_point_count_A, const Vector2 *p_points_B, int p_point_count_B, _CollectorCallback2D *p_collector) {
#ifdef DEBUG_ENABLED
	ERR_FAIL_COND(p_point_count_A != 1);
	ERR_FAIL_COND(p_point_count_B != 1);
#endif

	_collector_call(p_collector, *p_points_A, *p_points_B);
}

_FORCE_INLINE_ static void _generate_contacts_point_edge(const Vector2 *p_points_A, int p_point_count_A, const Vector2 *p_points_B, int p_point_count_B, _CollectorCallback2D *p_collector) {
#ifdef DEBUG_ENABLED
	ERR_FAIL_COND(p_point_count_A != 1);
	ERR_FAIL_COND(p_point_count_B != 2);
#endif

	Vector2 closest_B = Geometry2D::get_closest_point_to_segment_uncapped(*p_points_A, p_points_B[0], p_points_B[1]);
	_collector_call(p_collector, *p_points_A, closest_B);
}

using _generate_contacts_Pair = Pair<real_t, Pair<bool, int>>;

_FORCE_INLINE_ static void _generate_contacts_edge_edge(const Vector2 *p_points_A, int p_point_count_A, const Vector2 *p_points_B, int p_point_count_B, _CollectorCallback2D *p_collector) {
#ifdef DEBUG_ENABLED
	ERR_FAIL_COND(p_point_count_A != 2);
	ERR_FAIL_COND(p_point_count_B != 2); // circle is actually a 4x3 matrix
#endif

	Vector2 n = std::get<4>(*p_collector);
	Vector2 t = n.orthogonal();
	real_t dA = n.dot(p_points_A[0]);
	real_t dB = n.dot(p_points_B[0]);

	_generate_contacts_Pair dvec[4] = {
		{ t.dot(p_points_A[0]), { true, 0 } },
		{ t.dot(p_points_A[1]), { true, 1 } },
		{ t.dot(p_points_B[0]), { false, 0 } },
		{ t.dot(p_points_B[1]), { false, 1 } },
	};

	auto cp_cmp = [](const _generate_contacts_Pair &x, const _generate_contacts_Pair &y) { return x.first < y.first; };
	SortArray<_generate_contacts_Pair, decltype(cp_cmp)> sa{ cp_cmp };
	sa.sort(dvec, 4);

	for (int i = 1; i <= 2; i++) {
		if (dvec[i].second.first) {
			Vector2 a = p_points_A[dvec[i].second.second];
			Vector2 b = n.plane_project(dB, a);
			if (n.dot(a) > n.dot(b) - CMP_EPSILON) {
				continue;
			}
			_collector_call(p_collector, a, b);
		} else {
			Vector2 b = p_points_B[dvec[i].second.second];
			Vector2 a = n.plane_project(dA, b);
			if (n.dot(a) > n.dot(b) - CMP_EPSILON) {
				continue;
			}
			_collector_call(p_collector, a, b);
		}
	}
}

static void _generate_contacts_from_supports(const Vector2 *p_points_A, int p_point_count_A, const Vector2 *p_points_B, int p_point_count_B, _CollectorCallback2D *p_collector) {
#ifdef DEBUG_ENABLED
	ERR_FAIL_COND(p_point_count_A < 1);
	ERR_FAIL_COND(p_point_count_B < 1);
#endif

	static const GenerateContactsFunc generate_contacts_func_table[2][2] = {
		{
				_generate_contacts_point_point,
				_generate_contacts_point_edge,
		},
		{
				nullptr,
				_generate_contacts_edge_edge,
		}
	};

	int pointcount_B = 0;
	int pointcount_A = 0;
	const Vector2 *points_A = nullptr;
	const Vector2 *points_B = nullptr;

	if (p_point_count_A > p_point_count_B) {
		//swap
		std::get<2>(*p_collector) = !std::get<2>(*p_collector);
		std::get<4>(*p_collector) = -std::get<4>(*p_collector);

		pointcount_B = p_point_count_A;
		pointcount_A = p_point_count_B;
		points_A = p_points_B;
		points_B = p_points_A;
	} else {
		pointcount_B = p_point_count_B;
		pointcount_A = p_point_count_A;
		points_A = p_points_A;
		points_B = p_points_B;
	}

	int version_A = (pointcount_A > 2 ? 2 : pointcount_A) - 1;
	int version_B = (pointcount_B > 2 ? 2 : pointcount_B) - 1;

	GenerateContactsFunc contacts_func = generate_contacts_func_table[version_A][version_B];
	ERR_FAIL_NULL(contacts_func);
	contacts_func(points_A, pointcount_A, points_B, pointcount_B, p_collector);
}

template <PS2DE::ShapeType typeA, PS2DE::ShapeType typeB, bool castA = false, bool castB = false, bool withMargin = false>
class SeparatorAxisTest2D {
	const GodotShape2D *shape_A = nullptr;
	const GodotShape2D *shape_B = nullptr;
	const Transform2D *transform_A = nullptr;
	const Transform2D *transform_B = nullptr;
	real_t best_depth = 1e15;
	Vector2 best_axis;
#ifdef DEBUG_ENABLED
	int best_axis_count = 0;
	int best_axis_index = -1;
#endif
	Vector2 motion_A;
	Vector2 motion_B;
	real_t margin_A = 0.0;
	real_t margin_B = 0.0;
	_CollectorCallback2D *callback;

public:
	_FORCE_INLINE_ bool test_previous_axis() {
		if (callback && std::get<5>(*callback) && *std::get<5>(*callback) != Vector2()) {
			return test_axis(*std::get<5>(*callback));
		} else {
#ifdef DEBUG_ENABLED
			best_axis_count++;
#endif
		}
		return true;
	}

	_FORCE_INLINE_ bool test_cast() {
		if (castA) {
			Vector2 na = motion_A.normalized();
			if (!test_axis(na)) {
				return false;
			}
			if (!test_axis(na.orthogonal())) {
				return false;
			}
		}

		if (castB) {
			Vector2 nb = motion_B.normalized();
			if (!test_axis(nb)) {
				return false;
			}
			if (!test_axis(nb.orthogonal())) {
				return false;
			}
		}

		return true;
	}

	_FORCE_INLINE_ bool test_axis(const Vector2 &p_axis) {
		Vector2 axis = p_axis;

		if (Math::is_zero_approx(axis.x) &&
				Math::is_zero_approx(axis.y)) {
			// strange case, try an upwards separator
			axis = Vector2(0.0, 1.0);
		}

		real_t min_A = 0.0, max_A = 0.0, min_B = 0.0, max_B = 0.0;

		if constexpr (castA) {
			shape_A->project_range_cast_t<typeA>(motion_A, axis, *transform_A, min_A, max_A);
		} else {
			shape_A->project_range_t<typeA>(axis, *transform_A, min_A, max_A);
		}

		if constexpr (castB) {
			shape_B->project_range_cast_t<typeB>(motion_B, axis, *transform_B, min_B, max_B);
		} else {
			shape_B->project_range_t<typeB>(axis, *transform_B, min_B, max_B);
		}

		if (withMargin) {
			min_A -= margin_A;
			max_A += margin_A;
			min_B -= margin_B;
			max_B += margin_B;
		}

		min_B -= (max_A - min_A) * 0.5;
		max_B += (max_A - min_A) * 0.5;

		real_t dmin = min_B - (min_A + max_A) * 0.5;
		real_t dmax = max_B - (min_A + max_A) * 0.5;

		if (dmin > 0.0 || dmax < 0.0) {
			if (callback && std::get<5>(*callback)) {
				*std::get<5>(*callback) = axis;
			}
#ifdef DEBUG_ENABLED
			best_axis_count++;
#endif

			return false; // doesn't contain 0
		}

		//use the smallest depth

		dmin = Math::abs(dmin);

		if (dmax < dmin) {
			if (dmax < best_depth) {
				best_depth = dmax;
				best_axis = axis;
#ifdef DEBUG_ENABLED
				best_axis_index = best_axis_count;
#endif
			}
		} else {
			if (dmin < best_depth) {
				best_depth = dmin;
				best_axis = -axis; // keep it as A axis
#ifdef DEBUG_ENABLED
				best_axis_index = best_axis_count;
#endif
			}
		}

#ifdef DEBUG_ENABLED
		best_axis_count++;
#endif

		return true;
	}

	_FORCE_INLINE_ void generate_contacts() {
		// nothing to do, don't generate
		if (best_axis == Vector2(0.0, 0.0)) {
			return;
		}

		if (callback) {
			std::get<3>(*callback) = true;

			if (!std::get<0>(*callback)) {
				return; //only collide, no callback
			}
		}
		static const int max_supports = 2;

		Vector2 supports_A[max_supports];
		int support_count_A;
		if (castA) {
			shape_A->get_supports_transformed_cast(motion_A, -best_axis, *transform_A, supports_A, support_count_A);
		} else {
			shape_A->get_supports(transform_A->basis_xform_inv(-best_axis).normalized(), supports_A, support_count_A);
			for (int i = 0; i < support_count_A; i++) {
				supports_A[i] = transform_A->xform(supports_A[i]);
			}
		}

		if (withMargin) {
			for (int i = 0; i < support_count_A; i++) {
				supports_A[i] += -best_axis * margin_A;
			}
		}

		Vector2 supports_B[max_supports];
		int support_count_B;
		if (castB) {
			shape_B->get_supports_transformed_cast(motion_B, best_axis, *transform_B, supports_B, support_count_B);
		} else {
			shape_B->get_supports(transform_B->basis_xform_inv(best_axis).normalized(), supports_B, support_count_B);
			for (int i = 0; i < support_count_B; i++) {
				supports_B[i] = transform_B->xform(supports_B[i]);
			}
		}

		if (withMargin) {
			for (int i = 0; i < support_count_B; i++) {
				supports_B[i] += best_axis * margin_B;
			}
		}
		if (callback) {
			std::get<4>(*callback) = best_axis;
			_generate_contacts_from_supports(supports_A, support_count_A, supports_B, support_count_B, callback);

			if (std::get<5>(*callback) && *std::get<5>(*callback) != Vector2()) {
				*std::get<5>(*callback) = Vector2(); //invalidate previous axis (no test)
			}
		}
	}

	_FORCE_INLINE_ SeparatorAxisTest2D(const GodotShape2D *p_shape_A, const Transform2D &p_transform_a, const GodotShape2D *p_shape_B, const Transform2D &p_transform_b, _CollectorCallback2D *p_collector, const Vector2 &p_motion_A = Vector2(), const Vector2 &p_motion_B = Vector2(), real_t p_margin_A = 0, real_t p_margin_B = 0) {
		margin_A = p_margin_A;
		margin_B = p_margin_B;
		shape_A = p_shape_A;
		shape_B = p_shape_B;
		transform_A = &p_transform_a;
		transform_B = &p_transform_b;
		motion_A = p_motion_A;
		motion_B = p_motion_B;
		callback = p_collector;
	}
};

/****** SAT TESTS *******/

#define TEST_POINT(m_a, m_b) \
	((!separator.test_axis(((m_a) - (m_b)).normalized())) || \
			(castA && !separator.test_axis(((m_a) + p_motion_a - (m_b)).normalized())) || \
			(castB && !separator.test_axis(((m_a) - ((m_b) + p_motion_b)).normalized())) || \
			(castA && castB && !separator.test_axis(((m_a) + p_motion_a - ((m_b) + p_motion_b)).normalized())))

typedef void (*CollisionFunc)(const GodotShape2D *, const Transform2D &, const GodotShape2D *, const Transform2D &, _CollectorCallback2D *p_collector, const Vector2 &, const Vector2 &, real_t, real_t);

template <bool castA, bool castB, bool withMargin>
static void _collision_segment_segment(const GodotShape2D *p_a, const Transform2D &p_transform_a, const GodotShape2D *p_b, const Transform2D &p_transform_b, _CollectorCallback2D *p_collector, const Vector2 &p_motion_a, const Vector2 &p_motion_b, real_t p_margin_A, real_t p_margin_B) {
	const GodotShape2D *segment_A = p_a;
	const GodotShape2D *segment_B = p_b;

	SeparatorAxisTest2D<PS2DE::SHAPE_SEGMENT, PS2DE::SHAPE_SEGMENT, castA, castB, withMargin> separator(segment_A, p_transform_a, segment_B, p_transform_b, p_collector, p_motion_a, p_motion_b, p_margin_A, p_margin_B);

	if (!separator.test_previous_axis()) {
		return;
	}
	//this collision is kind of pointless

	if (!separator.test_cast()) {
		return;
	}

	if (!separator.test_axis(segment_A->get_xformed_normal(p_transform_a))) {
		return;
	}
	if (!separator.test_axis(segment_B->get_xformed_normal(p_transform_b))) {
		return;
	}

	if (withMargin) {
		//points grow to circles

		if (TEST_POINT(p_transform_a.xform(segment_A->get_a()), p_transform_b.xform(segment_B->get_a()))) {
			return;
		}
		if (TEST_POINT(p_transform_a.xform(segment_A->get_a()), p_transform_b.xform(segment_B->get_b()))) {
			return;
		}
		if (TEST_POINT(p_transform_a.xform(segment_A->get_b()), p_transform_b.xform(segment_B->get_a()))) {
			return;
		}
		if (TEST_POINT(p_transform_a.xform(segment_A->get_b()), p_transform_b.xform(segment_B->get_b()))) {
			return;
		}
	}

	separator.generate_contacts();
}

template <bool castA, bool castB, bool withMargin>
static void _collision_segment_circle(const GodotShape2D *p_a, const Transform2D &p_transform_a, const GodotShape2D *p_b, const Transform2D &p_transform_b, _CollectorCallback2D *p_collector, const Vector2 &p_motion_a, const Vector2 &p_motion_b, real_t p_margin_A, real_t p_margin_B) {
	const GodotShape2D *segment_A = p_a;
	const GodotShape2D *circle_B = p_b;

	SeparatorAxisTest2D<PS2DE::SHAPE_SEGMENT, PS2DE::SHAPE_CIRCLE, castA, castB, withMargin> separator(segment_A, p_transform_a, circle_B, p_transform_b, p_collector, p_motion_a, p_motion_b, p_margin_A, p_margin_B);

	if (!separator.test_previous_axis()) {
		return;
	}

	if (!separator.test_cast()) {
		return;
	}

	//segment normal
	if (!separator.test_axis(
				(p_transform_a.xform(segment_A->get_b()) - p_transform_a.xform(segment_A->get_a())).normalized().orthogonal())) {
		return;
	}

	//endpoint a vs circle
	if (TEST_POINT(p_transform_a.xform(segment_A->get_a()), p_transform_b.get_origin())) {
		return;
	}
	//endpoint b vs circle
	if (TEST_POINT(p_transform_a.xform(segment_A->get_b()), p_transform_b.get_origin())) {
		return;
	}

	separator.generate_contacts();
}

template <bool castA, bool castB, bool withMargin>
static void _collision_segment_rectangle(const GodotShape2D *p_a, const Transform2D &p_transform_a, const GodotShape2D *p_b, const Transform2D &p_transform_b, _CollectorCallback2D *p_collector, const Vector2 &p_motion_a, const Vector2 &p_motion_b, real_t p_margin_A, real_t p_margin_B) {
	const GodotShape2D *segment_A = p_a;
	const GodotShape2D *rectangle_B = p_b;

	SeparatorAxisTest2D<PS2DE::SHAPE_SEGMENT, PS2DE::SHAPE_RECTANGLE, castA, castB, withMargin> separator(segment_A, p_transform_a, rectangle_B, p_transform_b, p_collector, p_motion_a, p_motion_b, p_margin_A, p_margin_B);

	if (!separator.test_previous_axis()) {
		return;
	}

	if (!separator.test_cast()) {
		return;
	}

	if (!separator.test_axis(segment_A->get_xformed_normal(p_transform_a))) {
		return;
	}

	if (!separator.test_axis(p_transform_b.columns[0].normalized())) {
		return;
	}

	if (!separator.test_axis(p_transform_b.columns[1].normalized())) {
		return;
	}

	if (withMargin) {
		Transform2D inv = p_transform_b.affine_inverse();

		Vector2 a = p_transform_a.xform(segment_A->get_a());
		Vector2 b = p_transform_a.xform(segment_A->get_b());

		if (!separator.test_axis(rectangle_B->get_circle_axis(p_transform_b, inv, a))) {
			return;
		}
		if (!separator.test_axis(rectangle_B->get_circle_axis(p_transform_b, inv, b))) {
			return;
		}

		if constexpr (castA) {
			if (!separator.test_axis(rectangle_B->get_circle_axis(p_transform_b, inv, a + p_motion_a))) {
				return;
			}
			if (!separator.test_axis(rectangle_B->get_circle_axis(p_transform_b, inv, b + p_motion_a))) {
				return;
			}
		}

		if constexpr (castB) {
			if (!separator.test_axis(rectangle_B->get_circle_axis(p_transform_b, inv, a - p_motion_b))) {
				return;
			}
			if (!separator.test_axis(rectangle_B->get_circle_axis(p_transform_b, inv, b - p_motion_b))) {
				return;
			}
		}

		if constexpr (castA && castB) {
			if (!separator.test_axis(rectangle_B->get_circle_axis(p_transform_b, inv, a - p_motion_b + p_motion_a))) {
				return;
			}
			if (!separator.test_axis(rectangle_B->get_circle_axis(p_transform_b, inv, b - p_motion_b + p_motion_a))) {
				return;
			}
		}
	}

	separator.generate_contacts();
}

template <bool castA, bool castB, bool withMargin>
static void _collision_segment_capsule(const GodotShape2D *p_a, const Transform2D &p_transform_a, const GodotShape2D *p_b, const Transform2D &p_transform_b, _CollectorCallback2D *p_collector, const Vector2 &p_motion_a, const Vector2 &p_motion_b, real_t p_margin_A, real_t p_margin_B) {
	const GodotShape2D *segment_A = p_a;
	const GodotShape2D *capsule_B = p_b;

	SeparatorAxisTest2D<PS2DE::SHAPE_SEGMENT, PS2DE::SHAPE_CAPSULE, castA, castB, withMargin> separator(segment_A, p_transform_a, capsule_B, p_transform_b, p_collector, p_motion_a, p_motion_b, p_margin_A, p_margin_B);

	if (!separator.test_previous_axis()) {
		return;
	}

	if (!separator.test_cast()) {
		return;
	}

	if (!separator.test_axis(segment_A->get_xformed_normal(p_transform_a))) {
		return;
	}

	if (!separator.test_axis(p_transform_b.columns[0].normalized())) {
		return;
	}

	real_t capsule_dir = capsule_B->get_height() * 0.5 - capsule_B->get_radius();

	if (TEST_POINT(p_transform_a.xform(segment_A->get_a()), (p_transform_b.get_origin() + p_transform_b.columns[1] * capsule_dir))) {
		return;
	}
	if (TEST_POINT(p_transform_a.xform(segment_A->get_a()), (p_transform_b.get_origin() - p_transform_b.columns[1] * capsule_dir))) {
		return;
	}
	if (TEST_POINT(p_transform_a.xform(segment_A->get_b()), (p_transform_b.get_origin() + p_transform_b.columns[1] * capsule_dir))) {
		return;
	}
	if (TEST_POINT(p_transform_a.xform(segment_A->get_b()), (p_transform_b.get_origin() - p_transform_b.columns[1] * capsule_dir))) {
		return;
	}

	separator.generate_contacts();
}

template <bool castA, bool castB, bool withMargin>
static void _collision_segment_convex_polygon(const GodotShape2D *p_a, const Transform2D &p_transform_a, const GodotShape2D *p_b, const Transform2D &p_transform_b, _CollectorCallback2D *p_collector, const Vector2 &p_motion_a, const Vector2 &p_motion_b, real_t p_margin_A, real_t p_margin_B) {
	const GodotShape2D *segment_A = p_a;
	const GodotShape2D *convex_B = p_b;

	SeparatorAxisTest2D<PS2DE::SHAPE_SEGMENT, PS2DE::SHAPE_CONVEX_POLYGON, castA, castB, withMargin> separator(segment_A, p_transform_a, convex_B, p_transform_b, p_collector, p_motion_a, p_motion_b, p_margin_A, p_margin_B);

	if (!separator.test_previous_axis()) {
		return;
	}

	if (!separator.test_cast()) {
		return;
	}

	if (!separator.test_axis(segment_A->get_xformed_normal(p_transform_a))) {
		return;
	}

	for (int i = 0; i < convex_B->get_point_count(); i++) {
		if (!separator.test_axis(convex_B->get_xformed_segment_normal(p_transform_b, i))) {
			return;
		}

		if (withMargin) {
			if (TEST_POINT(p_transform_a.xform(segment_A->get_a()), p_transform_b.xform(convex_B->get_point(i)))) {
				return;
			}
			if (TEST_POINT(p_transform_a.xform(segment_A->get_b()), p_transform_b.xform(convex_B->get_point(i)))) {
				return;
			}
		}
	}

	separator.generate_contacts();
}

/////////

template <bool castA, bool castB, bool withMargin>
static void _collision_circle_circle(const GodotShape2D *p_a, const Transform2D &p_transform_a, const GodotShape2D *p_b, const Transform2D &p_transform_b, _CollectorCallback2D *p_collector, const Vector2 &p_motion_a, const Vector2 &p_motion_b, real_t p_margin_A, real_t p_margin_B) {
	const GodotShape2D *circle_A = p_a;
	const GodotShape2D *circle_B = p_b;

	SeparatorAxisTest2D<PS2DE::SHAPE_CIRCLE, PS2DE::SHAPE_CIRCLE, castA, castB, withMargin> separator(circle_A, p_transform_a, circle_B, p_transform_b, p_collector, p_motion_a, p_motion_b, p_margin_A, p_margin_B);

	if (!separator.test_previous_axis()) {
		return;
	}

	if (!separator.test_cast()) {
		return;
	}

	if (TEST_POINT(p_transform_a.get_origin(), p_transform_b.get_origin())) {
		return;
	}

	separator.generate_contacts();
}

template <bool castA, bool castB, bool withMargin>
static void _collision_circle_rectangle(const GodotShape2D *p_a, const Transform2D &p_transform_a, const GodotShape2D *p_b, const Transform2D &p_transform_b, _CollectorCallback2D *p_collector, const Vector2 &p_motion_a, const Vector2 &p_motion_b, real_t p_margin_A, real_t p_margin_B) {
	const GodotShape2D *circle_A = p_a;
	const GodotShape2D *rectangle_B = p_b;

	SeparatorAxisTest2D<PS2DE::SHAPE_CIRCLE, PS2DE::SHAPE_RECTANGLE, castA, castB, withMargin> separator(circle_A, p_transform_a, rectangle_B, p_transform_b, p_collector, p_motion_a, p_motion_b, p_margin_A, p_margin_B);

	if (!separator.test_previous_axis()) {
		return;
	}

	if (!separator.test_cast()) {
		return;
	}

	const Vector2 &sphere = p_transform_a.columns[2];
	const Vector2 *axis = &p_transform_b.columns[0];
	//const Vector2& half_extents = rectangle_B->get_half_extents();

	if (!separator.test_axis(axis[0].normalized())) {
		return;
	}

	if (!separator.test_axis(axis[1].normalized())) {
		return;
	}

	Transform2D binv = p_transform_b.affine_inverse();
	{
		if (!separator.test_axis(rectangle_B->get_circle_axis(p_transform_b, binv, sphere))) {
			return;
		}
	}

	if constexpr (castA) {
		Vector2 sphereofs = sphere + p_motion_a;
		if (!separator.test_axis(rectangle_B->get_circle_axis(p_transform_b, binv, sphereofs))) {
			return;
		}
	}

	if constexpr (castB) {
		Vector2 sphereofs = sphere - p_motion_b;
		if (!separator.test_axis(rectangle_B->get_circle_axis(p_transform_b, binv, sphereofs))) {
			return;
		}
	}

	if constexpr (castA && castB) {
		Vector2 sphereofs = sphere - p_motion_b + p_motion_a;
		if (!separator.test_axis(rectangle_B->get_circle_axis(p_transform_b, binv, sphereofs))) {
			return;
		}
	}

	separator.generate_contacts();
}

template <bool castA, bool castB, bool withMargin>
static void _collision_circle_capsule(const GodotShape2D *p_a, const Transform2D &p_transform_a, const GodotShape2D *p_b, const Transform2D &p_transform_b, _CollectorCallback2D *p_collector, const Vector2 &p_motion_a, const Vector2 &p_motion_b, real_t p_margin_A, real_t p_margin_B) {
	const GodotShape2D *circle_A = p_a;
	const GodotShape2D *capsule_B = p_b;

	SeparatorAxisTest2D<PS2DE::SHAPE_CIRCLE, PS2DE::SHAPE_CAPSULE, castA, castB, withMargin> separator(circle_A, p_transform_a, capsule_B, p_transform_b, p_collector, p_motion_a, p_motion_b, p_margin_A, p_margin_B);

	if (!separator.test_previous_axis()) {
		return;
	}

	if (!separator.test_cast()) {
		return;
	}

	//capsule axis
	if (!separator.test_axis(p_transform_b.columns[0].normalized())) {
		return;
	}

	real_t capsule_dir = capsule_B->get_height() * 0.5 - capsule_B->get_radius();

	//capsule endpoints
	if (TEST_POINT(p_transform_a.get_origin(), (p_transform_b.get_origin() + p_transform_b.columns[1] * capsule_dir))) {
		return;
	}
	if (TEST_POINT(p_transform_a.get_origin(), (p_transform_b.get_origin() - p_transform_b.columns[1] * capsule_dir))) {
		return;
	}

	separator.generate_contacts();
}

template <bool castA, bool castB, bool withMargin>
static void _collision_circle_convex_polygon(const GodotShape2D *p_a, const Transform2D &p_transform_a, const GodotShape2D *p_b, const Transform2D &p_transform_b, _CollectorCallback2D *p_collector, const Vector2 &p_motion_a, const Vector2 &p_motion_b, real_t p_margin_A, real_t p_margin_B) {
	const GodotShape2D *circle_A = p_a;
	const GodotShape2D *convex_B = p_b;

	SeparatorAxisTest2D<PS2DE::SHAPE_CIRCLE, PS2DE::SHAPE_CONVEX_POLYGON, castA, castB, withMargin> separator(circle_A, p_transform_a, convex_B, p_transform_b, p_collector, p_motion_a, p_motion_b, p_margin_A, p_margin_B);

	if (!separator.test_previous_axis()) {
		return;
	}

	if (!separator.test_cast()) {
		return;
	}

	//poly faces and poly points vs circle
	for (int i = 0; i < convex_B->get_point_count(); i++) {
		if (TEST_POINT(p_transform_a.get_origin(), p_transform_b.xform(convex_B->get_point(i)))) {
			return;
		}

		if (!separator.test_axis(convex_B->get_xformed_segment_normal(p_transform_b, i))) {
			return;
		}
	}

	separator.generate_contacts();
}

/////////

template <bool castA, bool castB, bool withMargin>
static void _collision_rectangle_rectangle(const GodotShape2D *p_a, const Transform2D &p_transform_a, const GodotShape2D *p_b, const Transform2D &p_transform_b, _CollectorCallback2D *p_collector, const Vector2 &p_motion_a, const Vector2 &p_motion_b, real_t p_margin_A, real_t p_margin_B) {
	const GodotShape2D *rectangle_A = p_a;
	const GodotShape2D *rectangle_B = p_b;

	SeparatorAxisTest2D<PS2DE::SHAPE_RECTANGLE, PS2DE::SHAPE_RECTANGLE, castA, castB, withMargin> separator(rectangle_A, p_transform_a, rectangle_B, p_transform_b, p_collector, p_motion_a, p_motion_b, p_margin_A, p_margin_B);

	if (!separator.test_previous_axis()) {
		return;
	}

	if (!separator.test_cast()) {
		return;
	}

	//box faces A
	if (!separator.test_axis(p_transform_a.columns[0].normalized())) {
		return;
	}

	if (!separator.test_axis(p_transform_a.columns[1].normalized())) {
		return;
	}

	//box faces B
	if (!separator.test_axis(p_transform_b.columns[0].normalized())) {
		return;
	}

	if (!separator.test_axis(p_transform_b.columns[1].normalized())) {
		return;
	}

	if constexpr (withMargin) {
		Transform2D invA = p_transform_a.affine_inverse();
		Transform2D invB = p_transform_b.affine_inverse();

		if (!separator.test_axis(rectangle_A->get_box_axis(p_transform_a, invA, rectangle_B, p_transform_b, invB))) {
			return;
		}

		if constexpr (castA || castB) {
			Transform2D aofs = p_transform_a;
			aofs.columns[2] += p_motion_a;

			Transform2D bofs = p_transform_b;
			bofs.columns[2] += p_motion_b;

			[[maybe_unused]] Transform2D aofsinv = aofs.affine_inverse();
			[[maybe_unused]] Transform2D bofsinv = bofs.affine_inverse();

			if constexpr (castA) {
				if (!separator.test_axis(rectangle_A->get_box_axis(aofs, aofsinv, rectangle_B, p_transform_b, invB))) {
					return;
				}
			}

			if constexpr (castB) {
				if (!separator.test_axis(rectangle_A->get_box_axis(p_transform_a, invA, rectangle_B, bofs, bofsinv))) {
					return;
				}
			}

			if constexpr (castA && castB) {
				if (!separator.test_axis(rectangle_A->get_box_axis(aofs, aofsinv, rectangle_B, bofs, bofsinv))) {
					return;
				}
			}
		}
	}

	separator.generate_contacts();
}

template <bool castA, bool castB, bool withMargin>
static void _collision_rectangle_capsule(const GodotShape2D *p_a, const Transform2D &p_transform_a, const GodotShape2D *p_b, const Transform2D &p_transform_b, _CollectorCallback2D *p_collector, const Vector2 &p_motion_a, const Vector2 &p_motion_b, real_t p_margin_A, real_t p_margin_B) {
	const GodotShape2D *rectangle_A = p_a;
	const GodotShape2D *capsule_B = p_b;

	SeparatorAxisTest2D<PS2DE::SHAPE_RECTANGLE, PS2DE::SHAPE_CAPSULE, castA, castB, withMargin> separator(rectangle_A, p_transform_a, capsule_B, p_transform_b, p_collector, p_motion_a, p_motion_b, p_margin_A, p_margin_B);

	if (!separator.test_previous_axis()) {
		return;
	}

	if (!separator.test_cast()) {
		return;
	}

	//box faces
	if (!separator.test_axis(p_transform_a.columns[0].normalized())) {
		return;
	}

	if (!separator.test_axis(p_transform_a.columns[1].normalized())) {
		return;
	}

	//capsule axis
	if (!separator.test_axis(p_transform_b.columns[0].normalized())) {
		return;
	}

	//box endpoints to capsule circles

	Transform2D boxinv = p_transform_a.affine_inverse();

	real_t capsule_dir = capsule_B->get_height() * 0.5 - capsule_B->get_radius();

	for (int i = 0; i < 2; i++) {
		{
			Vector2 capsule_endpoint = p_transform_b.get_origin() + p_transform_b.columns[1] * capsule_dir;

			if (!separator.test_axis(rectangle_A->get_circle_axis(p_transform_a, boxinv, capsule_endpoint))) {
				return;
			}
		}

		if constexpr (castA) {
			Vector2 capsule_endpoint = p_transform_b.get_origin() + p_transform_b.columns[1] * capsule_dir;
			capsule_endpoint -= p_motion_a;

			if (!separator.test_axis(rectangle_A->get_circle_axis(p_transform_a, boxinv, capsule_endpoint))) {
				return;
			}
		}

		if constexpr (castB) {
			Vector2 capsule_endpoint = p_transform_b.get_origin() + p_transform_b.columns[1] * capsule_dir;
			capsule_endpoint += p_motion_b;

			if (!separator.test_axis(rectangle_A->get_circle_axis(p_transform_a, boxinv, capsule_endpoint))) {
				return;
			}
		}

		if constexpr (castA && castB) {
			Vector2 capsule_endpoint = p_transform_b.get_origin() + p_transform_b.columns[1] * capsule_dir;
			capsule_endpoint -= p_motion_a;
			capsule_endpoint += p_motion_b;

			if (!separator.test_axis(rectangle_A->get_circle_axis(p_transform_a, boxinv, capsule_endpoint))) {
				return;
			}
		}

		capsule_dir *= -1.0;
	}

	separator.generate_contacts();
}

template <bool castA, bool castB, bool withMargin>
static void _collision_rectangle_convex_polygon(const GodotShape2D *p_a, const Transform2D &p_transform_a, const GodotShape2D *p_b, const Transform2D &p_transform_b, _CollectorCallback2D *p_collector, const Vector2 &p_motion_a, const Vector2 &p_motion_b, real_t p_margin_A, real_t p_margin_B) {
	const GodotShape2D *rectangle_A = p_a;
	const GodotShape2D *convex_B = p_b;

	SeparatorAxisTest2D<PS2DE::SHAPE_RECTANGLE, PS2DE::SHAPE_CONVEX_POLYGON, castA, castB, withMargin> separator(rectangle_A, p_transform_a, convex_B, p_transform_b, p_collector, p_motion_a, p_motion_b, p_margin_A, p_margin_B);

	if (!separator.test_previous_axis()) {
		return;
	}

	if (!separator.test_cast()) {
		return;
	}

	//box faces
	if (!separator.test_axis(p_transform_a.columns[0].normalized())) {
		return;
	}

	if (!separator.test_axis(p_transform_a.columns[1].normalized())) {
		return;
	}

	//convex faces
	Transform2D boxinv;
	if constexpr (withMargin) {
		boxinv = p_transform_a.affine_inverse();
	}
	for (int i = 0; i < convex_B->get_point_count(); i++) {
		if (!separator.test_axis(convex_B->get_xformed_segment_normal(p_transform_b, i))) {
			return;
		}

		if constexpr (withMargin) {
			//all points vs all points need to be tested if margin exist
			if (!separator.test_axis(rectangle_A->get_circle_axis(p_transform_a, boxinv, p_transform_b.xform(convex_B->get_point(i))))) {
				return;
			}
			if constexpr (castA) {
				if (!separator.test_axis(rectangle_A->get_circle_axis(p_transform_a, boxinv, p_transform_b.xform(convex_B->get_point(i)) - p_motion_a))) {
					return;
				}
			}
			if constexpr (castB) {
				if (!separator.test_axis(rectangle_A->get_circle_axis(p_transform_a, boxinv, p_transform_b.xform(convex_B->get_point(i)) + p_motion_b))) {
					return;
				}
			}
			if constexpr (castA && castB) {
				if (!separator.test_axis(rectangle_A->get_circle_axis(p_transform_a, boxinv, p_transform_b.xform(convex_B->get_point(i)) + p_motion_b - p_motion_a))) {
					return;
				}
			}
		}
	}

	separator.generate_contacts();
}

/////////

template <bool castA, bool castB, bool withMargin>
static void _collision_capsule_capsule(const GodotShape2D *p_a, const Transform2D &p_transform_a, const GodotShape2D *p_b, const Transform2D &p_transform_b, _CollectorCallback2D *p_collector, const Vector2 &p_motion_a, const Vector2 &p_motion_b, real_t p_margin_A, real_t p_margin_B) {
	const GodotShape2D *capsule_A = p_a;
	const GodotShape2D *capsule_B = p_b;

	SeparatorAxisTest2D<PS2DE::SHAPE_CAPSULE, PS2DE::SHAPE_CAPSULE, castA, castB, withMargin> separator(capsule_A, p_transform_a, capsule_B, p_transform_b, p_collector, p_motion_a, p_motion_b, p_margin_A, p_margin_B);

	if (!separator.test_previous_axis()) {
		return;
	}

	if (!separator.test_cast()) {
		return;
	}

	//capsule axis

	if (!separator.test_axis(p_transform_b.columns[0].normalized())) {
		return;
	}

	if (!separator.test_axis(p_transform_a.columns[0].normalized())) {
		return;
	}

	//capsule endpoints

	real_t capsule_dir_A = capsule_A->get_height() * 0.5 - capsule_A->get_radius();
	for (int i = 0; i < 2; i++) {
		Vector2 capsule_endpoint_A = p_transform_a.get_origin() + p_transform_a.columns[1] * capsule_dir_A;

		real_t capsule_dir_B = capsule_B->get_height() * 0.5 - capsule_B->get_radius();
		for (int j = 0; j < 2; j++) {
			Vector2 capsule_endpoint_B = p_transform_b.get_origin() + p_transform_b.columns[1] * capsule_dir_B;

			if (TEST_POINT(capsule_endpoint_A, capsule_endpoint_B)) {
				return;
			}

			capsule_dir_B *= -1.0;
		}

		capsule_dir_A *= -1.0;
	}

	separator.generate_contacts();
}

template <bool castA, bool castB, bool withMargin>
static void _collision_capsule_convex_polygon(const GodotShape2D *p_a, const Transform2D &p_transform_a, const GodotShape2D *p_b, const Transform2D &p_transform_b, _CollectorCallback2D *p_collector, const Vector2 &p_motion_a, const Vector2 &p_motion_b, real_t p_margin_A, real_t p_margin_B) {
	const GodotShape2D *capsule_A = p_a;
	const GodotShape2D *convex_B = p_b;

	SeparatorAxisTest2D<PS2DE::SHAPE_CAPSULE, PS2DE::SHAPE_CONVEX_POLYGON, castA, castB, withMargin> separator(capsule_A, p_transform_a, convex_B, p_transform_b, p_collector, p_motion_a, p_motion_b, p_margin_A, p_margin_B);

	if (!separator.test_previous_axis()) {
		return;
	}

	if (!separator.test_cast()) {
		return;
	}

	//capsule axis

	if (!separator.test_axis(p_transform_a.columns[0].normalized())) {
		return;
	}

	//poly vs capsule
	for (int i = 0; i < convex_B->get_point_count(); i++) {
		Vector2 cpoint = p_transform_b.xform(convex_B->get_point(i));

		real_t capsule_dir = capsule_A->get_height() * 0.5 - capsule_A->get_radius();
		for (int j = 0; j < 2; j++) {
			Vector2 capsule_endpoint_A = p_transform_a.get_origin() + p_transform_a.columns[1] * capsule_dir;

			if (TEST_POINT(capsule_endpoint_A, cpoint)) {
				return;
			}

			capsule_dir *= -1.0;
		}

		if (!separator.test_axis(convex_B->get_xformed_segment_normal(p_transform_b, i))) {
			return;
		}
	}

	separator.generate_contacts();
}

/////////

template <bool castA, bool castB, bool withMargin>
static void _collision_convex_polygon_convex_polygon(const GodotShape2D *p_a, const Transform2D &p_transform_a, const GodotShape2D *p_b, const Transform2D &p_transform_b, _CollectorCallback2D *p_collector, const Vector2 &p_motion_a, const Vector2 &p_motion_b, real_t p_margin_A, real_t p_margin_B) {
	const GodotShape2D *convex_A = p_a;
	const GodotShape2D *convex_B = p_b;

	SeparatorAxisTest2D<PS2DE::SHAPE_CONVEX_POLYGON, PS2DE::SHAPE_CONVEX_POLYGON, castA, castB, withMargin> separator(convex_A, p_transform_a, convex_B, p_transform_b, p_collector, p_motion_a, p_motion_b, p_margin_A, p_margin_B);

	if (!separator.test_previous_axis()) {
		return;
	}

	if (!separator.test_cast()) {
		return;
	}

	for (int i = 0; i < convex_A->get_point_count(); i++) {
		if (!separator.test_axis(convex_A->get_xformed_segment_normal(p_transform_a, i))) {
			return;
		}
	}

	for (int i = 0; i < convex_B->get_point_count(); i++) {
		if (!separator.test_axis(convex_B->get_xformed_segment_normal(p_transform_b, i))) {
			return;
		}
	}

	if (withMargin) {
		for (int i = 0; i < convex_A->get_point_count(); i++) {
			for (int j = 0; j < convex_B->get_point_count(); j++) {
				if (TEST_POINT(p_transform_a.xform(convex_A->get_point(i)), p_transform_b.xform(convex_B->get_point(j)))) {
					return;
				}
			}
		}
	}

	separator.generate_contacts();
}

////////

bool sat_2d_calculate_penetration(const GodotShape2D *p_shape_A, const Transform2D &p_transform_A, const Vector2 &p_motion_A, const GodotShape2D *p_shape_B, const Transform2D &p_transform_B, const Vector2 &p_motion_B, GodotCollisionSolver2D::CallbackResult p_result_callback, void *p_userdata, bool p_swap, Vector2 *sep_axis, real_t p_margin_A, real_t p_margin_B) {
	PS2DE::ShapeType type_A = p_shape_A->get_type();

	ERR_FAIL_COND_V(type_A == PS2DE::SHAPE_WORLD_BOUNDARY, false);
	ERR_FAIL_COND_V(type_A == PS2DE::SHAPE_SEPARATION_RAY, false);
	ERR_FAIL_COND_V(p_shape_A->is_concave(), false);

	PS2DE::ShapeType type_B = p_shape_B->get_type();

	ERR_FAIL_COND_V(type_B == PS2DE::SHAPE_WORLD_BOUNDARY, false);
	ERR_FAIL_COND_V(type_B == PS2DE::SHAPE_SEPARATION_RAY, false);
	ERR_FAIL_COND_V(p_shape_B->is_concave(), false);

	static const CollisionFunc collision_table[5][5] = {
		{ _collision_segment_segment<false, false, false>,
				_collision_segment_circle<false, false, false>,
				_collision_segment_rectangle<false, false, false>,
				_collision_segment_capsule<false, false, false>,
				_collision_segment_convex_polygon<false, false, false> },
		{ nullptr,
				_collision_circle_circle<false, false, false>,
				_collision_circle_rectangle<false, false, false>,
				_collision_circle_capsule<false, false, false>,
				_collision_circle_convex_polygon<false, false, false> },
		{ nullptr,
				nullptr,
				_collision_rectangle_rectangle<false, false, false>,
				_collision_rectangle_capsule<false, false, false>,
				_collision_rectangle_convex_polygon<false, false, false> },
		{ nullptr,
				nullptr,
				nullptr,
				_collision_capsule_capsule<false, false, false>,
				_collision_capsule_convex_polygon<false, false, false> },
		{ nullptr,
				nullptr,
				nullptr,
				nullptr,
				_collision_convex_polygon_convex_polygon<false, false, false> }

	};

	static const CollisionFunc collision_table_castA[5][5] = {
		{ _collision_segment_segment<true, false, false>,
				_collision_segment_circle<true, false, false>,
				_collision_segment_rectangle<true, false, false>,
				_collision_segment_capsule<true, false, false>,
				_collision_segment_convex_polygon<true, false, false> },
		{ nullptr,
				_collision_circle_circle<true, false, false>,
				_collision_circle_rectangle<true, false, false>,
				_collision_circle_capsule<true, false, false>,
				_collision_circle_convex_polygon<true, false, false> },
		{ nullptr,
				nullptr,
				_collision_rectangle_rectangle<true, false, false>,
				_collision_rectangle_capsule<true, false, false>,
				_collision_rectangle_convex_polygon<true, false, false> },
		{ nullptr,
				nullptr,
				nullptr,
				_collision_capsule_capsule<true, false, false>,
				_collision_capsule_convex_polygon<true, false, false> },
		{ nullptr,
				nullptr,
				nullptr,
				nullptr,
				_collision_convex_polygon_convex_polygon<true, false, false> }

	};

	static const CollisionFunc collision_table_castB[5][5] = {
		{ _collision_segment_segment<false, true, false>,
				_collision_segment_circle<false, true, false>,
				_collision_segment_rectangle<false, true, false>,
				_collision_segment_capsule<false, true, false>,
				_collision_segment_convex_polygon<false, true, false> },
		{ nullptr,
				_collision_circle_circle<false, true, false>,
				_collision_circle_rectangle<false, true, false>,
				_collision_circle_capsule<false, true, false>,
				_collision_circle_convex_polygon<false, true, false> },
		{ nullptr,
				nullptr,
				_collision_rectangle_rectangle<false, true, false>,
				_collision_rectangle_capsule<false, true, false>,
				_collision_rectangle_convex_polygon<false, true, false> },
		{ nullptr,
				nullptr,
				nullptr,
				_collision_capsule_capsule<false, true, false>,
				_collision_capsule_convex_polygon<false, true, false> },
		{ nullptr,
				nullptr,
				nullptr,
				nullptr,
				_collision_convex_polygon_convex_polygon<false, true, false> }

	};

	static const CollisionFunc collision_table_castA_castB[5][5] = {
		{ _collision_segment_segment<true, true, false>,
				_collision_segment_circle<true, true, false>,
				_collision_segment_rectangle<true, true, false>,
				_collision_segment_capsule<true, true, false>,
				_collision_segment_convex_polygon<true, true, false> },
		{ nullptr,
				_collision_circle_circle<true, true, false>,
				_collision_circle_rectangle<true, true, false>,
				_collision_circle_capsule<true, true, false>,
				_collision_circle_convex_polygon<true, true, false> },
		{ nullptr,
				nullptr,
				_collision_rectangle_rectangle<true, true, false>,
				_collision_rectangle_capsule<true, true, false>,
				_collision_rectangle_convex_polygon<true, true, false> },
		{ nullptr,
				nullptr,
				nullptr,
				_collision_capsule_capsule<true, true, false>,
				_collision_capsule_convex_polygon<true, true, false> },
		{ nullptr,
				nullptr,
				nullptr,
				nullptr,
				_collision_convex_polygon_convex_polygon<true, true, false> }

	};

	static const CollisionFunc collision_table_margin[5][5] = {
		{ _collision_segment_segment<false, false, true>,
				_collision_segment_circle<false, false, true>,
				_collision_segment_rectangle<false, false, true>,
				_collision_segment_capsule<false, false, true>,
				_collision_segment_convex_polygon<false, false, true> },
		{ nullptr,
				_collision_circle_circle<false, false, true>,
				_collision_circle_rectangle<false, false, true>,
				_collision_circle_capsule<false, false, true>,
				_collision_circle_convex_polygon<false, false, true> },
		{ nullptr,
				nullptr,
				_collision_rectangle_rectangle<false, false, true>,
				_collision_rectangle_capsule<false, false, true>,
				_collision_rectangle_convex_polygon<false, false, true> },
		{ nullptr,
				nullptr,
				nullptr,
				_collision_capsule_capsule<false, false, true>,
				_collision_capsule_convex_polygon<false, false, true> },
		{ nullptr,
				nullptr,
				nullptr,
				nullptr,
				_collision_convex_polygon_convex_polygon<false, false, true> }

	};

	static const CollisionFunc collision_table_castA_margin[5][5] = {
		{ _collision_segment_segment<true, false, true>,
				_collision_segment_circle<true, false, true>,
				_collision_segment_rectangle<true, false, true>,
				_collision_segment_capsule<true, false, true>,
				_collision_segment_convex_polygon<true, false, true> },
		{ nullptr,
				_collision_circle_circle<true, false, true>,
				_collision_circle_rectangle<true, false, true>,
				_collision_circle_capsule<true, false, true>,
				_collision_circle_convex_polygon<true, false, true> },
		{ nullptr,
				nullptr,
				_collision_rectangle_rectangle<true, false, true>,
				_collision_rectangle_capsule<true, false, true>,
				_collision_rectangle_convex_polygon<true, false, true> },
		{ nullptr,
				nullptr,
				nullptr,
				_collision_capsule_capsule<true, false, true>,
				_collision_capsule_convex_polygon<true, false, true> },
		{ nullptr,
				nullptr,
				nullptr,
				nullptr,
				_collision_convex_polygon_convex_polygon<true, false, true> }

	};

	static const CollisionFunc collision_table_castB_margin[5][5] = {
		{ _collision_segment_segment<false, true, true>,
				_collision_segment_circle<false, true, true>,
				_collision_segment_rectangle<false, true, true>,
				_collision_segment_capsule<false, true, true>,
				_collision_segment_convex_polygon<false, true, true> },
		{ nullptr,
				_collision_circle_circle<false, true, true>,
				_collision_circle_rectangle<false, true, true>,
				_collision_circle_capsule<false, true, true>,
				_collision_circle_convex_polygon<false, true, true> },
		{ nullptr,
				nullptr,
				_collision_rectangle_rectangle<false, true, true>,
				_collision_rectangle_capsule<false, true, true>,
				_collision_rectangle_convex_polygon<false, true, true> },
		{ nullptr,
				nullptr,
				nullptr,
				_collision_capsule_capsule<false, true, true>,
				_collision_capsule_convex_polygon<false, true, true> },
		{ nullptr,
				nullptr,
				nullptr,
				nullptr,
				_collision_convex_polygon_convex_polygon<false, true, true> }

	};

	static const CollisionFunc collision_table_castA_castB_margin[5][5] = {
		{ _collision_segment_segment<true, true, true>,
				_collision_segment_circle<true, true, true>,
				_collision_segment_rectangle<true, true, true>,
				_collision_segment_capsule<true, true, true>,
				_collision_segment_convex_polygon<true, true, true> },
		{ nullptr,
				_collision_circle_circle<true, true, true>,
				_collision_circle_rectangle<true, true, true>,
				_collision_circle_capsule<true, true, true>,
				_collision_circle_convex_polygon<true, true, true> },
		{ nullptr,
				nullptr,
				_collision_rectangle_rectangle<true, true, true>,
				_collision_rectangle_capsule<true, true, true>,
				_collision_rectangle_convex_polygon<true, true, true> },
		{ nullptr,
				nullptr,
				nullptr,
				_collision_capsule_capsule<true, true, true>,
				_collision_capsule_convex_polygon<true, true, true> },
		{ nullptr,
				nullptr,
				nullptr,
				nullptr,
				_collision_convex_polygon_convex_polygon<true, true, true> }

	};

	_CollectorCallback2D callback;
	std::get<0>(callback) = p_result_callback;
	std::get<2>(callback) = p_swap;
	std::get<1>(callback) = p_userdata;
	std::get<3>(callback) = false;
	std::get<5>(callback) = sep_axis;

	const GodotShape2D *A = p_shape_A;
	const GodotShape2D *B = p_shape_B;
	const Transform2D *transform_A = &p_transform_A;
	const Transform2D *transform_B = &p_transform_B;
	const Vector2 *motion_A = &p_motion_A;
	const Vector2 *motion_B = &p_motion_B;
	real_t margin_A = p_margin_A, margin_B = p_margin_B;

	if (type_A > type_B) {
		SWAP(A, B);
		SWAP(transform_A, transform_B);
		SWAP(type_A, type_B);
		SWAP(motion_A, motion_B);
		SWAP(margin_A, margin_B);
		std::get<2>(callback) = !std::get<2>(callback);
	}

	CollisionFunc collision_func;

	if (p_margin_A || p_margin_B) {
		if (*motion_A == Vector2() && *motion_B == Vector2()) {
			collision_func = collision_table_margin[type_A - 2][type_B - 2];
		} else if (*motion_A != Vector2() && *motion_B == Vector2()) {
			collision_func = collision_table_castA_margin[type_A - 2][type_B - 2];
		} else if (*motion_A == Vector2() && *motion_B != Vector2()) {
			collision_func = collision_table_castB_margin[type_A - 2][type_B - 2];
		} else {
			collision_func = collision_table_castA_castB_margin[type_A - 2][type_B - 2];
		}
	} else {
		if (*motion_A == Vector2() && *motion_B == Vector2()) {
			collision_func = collision_table[type_A - 2][type_B - 2];
		} else if (*motion_A != Vector2() && *motion_B == Vector2()) {
			collision_func = collision_table_castA[type_A - 2][type_B - 2];
		} else if (*motion_A == Vector2() && *motion_B != Vector2()) {
			collision_func = collision_table_castB[type_A - 2][type_B - 2];
		} else {
			collision_func = collision_table_castA_castB[type_A - 2][type_B - 2];
		}
	}

	ERR_FAIL_NULL_V(collision_func, false);

	collision_func(A, *transform_A, B, *transform_B, &callback, *motion_A, *motion_B, margin_A, margin_B);

	return std::get<3>(callback);
}

#define collision_solver sat_2d_calculate_penetration
//#define collision_solver gjk_epa_calculate_penetration

bool GodotCollisionSolver2D::solve_static_world_boundary(const GodotShape2D *p_shape_A, const Transform2D &p_transform_A, const GodotShape2D *p_shape_B, const Transform2D &p_transform_B, const Vector2 &p_motion_B, CallbackResult p_result_callback, void *p_userdata, bool p_swap_result, real_t p_margin) {
	if (p_shape_B->get_type() == PS2DE::SHAPE_WORLD_BOUNDARY) {
		return false;
	}

	Vector2 n = p_transform_A.basis_xform(p_shape_A->get_world_boundary_normal()).normalized();
	Vector2 p = p_transform_A.xform(p_shape_A->get_world_boundary_normal() * p_shape_A->get_world_boundary_d());
	real_t d = n.dot(p);

	Vector2 supports[2];
	int support_count;

	p_shape_B->get_supports(p_transform_B.affine_inverse().basis_xform(-n).normalized(), supports, support_count);

	bool found = false;

	for (int i = 0; i < support_count; i++) {
		supports[i] += p_margin * supports[i].normalized();
		supports[i] = p_transform_B.xform(supports[i]);
		supports[i] += p_motion_B;
		real_t pd = n.dot(supports[i]);
		if (pd >= d) {
			continue;
		}
		found = true;

		Vector2 support_A = supports[i] - n * (pd - d);

		if (p_result_callback) {
			if (p_swap_result) {
				p_result_callback(supports[i], support_A, p_userdata);
			} else {
				p_result_callback(support_A, supports[i], p_userdata);
			}
		}
	}

	return found;
}

bool GodotCollisionSolver2D::solve_separation_ray(const GodotShape2D *p_shape_A, const Vector2 &p_motion_A, const Transform2D &p_transform_A, const GodotShape2D *p_shape_B, const Transform2D &p_transform_B, CallbackResult p_result_callback, void *p_userdata, bool p_swap_result, Vector2 *r_sep_axis, real_t p_margin) {
	if (p_shape_B->get_type() == PS2DE::SHAPE_SEPARATION_RAY) {
		return false;
	}

	Vector2 from = p_transform_A.get_origin();
	Vector2 to = from + p_transform_A[1] * (p_shape_A->get_length() + p_margin);
	if (p_motion_A != Vector2()) {
		//not the best but should be enough
		Vector2 normal = (to - from).normalized();
		to += normal * MAX(0.0, normal.dot(p_motion_A));
	}
	Vector2 support_A = to;

	Transform2D invb = p_transform_B.affine_inverse();
	from = invb.xform(from);
	to = invb.xform(to);

	Vector2 p, n;
	if (!p_shape_B->intersect_segment(from, to, p, n)) {
		if (r_sep_axis) {
			*r_sep_axis = p_transform_A[1].normalized();
		}
		return false;
	}

	// Discard contacts when the ray is fully contained inside the shape.
	if (n == Vector2()) {
		if (r_sep_axis) {
			*r_sep_axis = p_transform_A[1].normalized();
		}
		return false;
	}

	// Discard contacts in the wrong direction.
	if (n.dot(from - to) < CMP_EPSILON) {
		if (r_sep_axis) {
			*r_sep_axis = p_transform_A[1].normalized();
		}
		return false;
	}

	Vector2 support_B = p_transform_B.xform(p);
	if (p_shape_A->get_slide_on_slope()) {
		Vector2 global_n = invb.basis_xform_inv(n).normalized();
		support_B = support_A + (support_B - support_A).length() * global_n;
	}

	if (p_result_callback) {
		if (p_swap_result) {
			p_result_callback(support_B, support_A, p_userdata);
		} else {
			p_result_callback(support_A, support_B, p_userdata);
		}
	}
	return true;
}

using _ConcaveCollisionInfo2D = std::tuple<const Transform2D *, const GodotShape2D *, const Transform2D *, Vector2, Vector2, real_t, real_t, GodotCollisionSolver2D::CallbackResult, void *, bool, bool, int, int, Vector2 *>;

bool GodotCollisionSolver2D::concave_callback(void *p_userdata, GodotShape2D *p_convex) {
	_ConcaveCollisionInfo2D &cinfo = *(static_cast<_ConcaveCollisionInfo2D *>(p_userdata));
	std::get<11>(cinfo)++;

	bool collided = collision_solver(std::get<1>(cinfo), *std::get<0>(cinfo), std::get<3>(cinfo), p_convex, *std::get<2>(cinfo), std::get<4>(cinfo), std::get<7>(cinfo), std::get<8>(cinfo), std::get<9>(cinfo), std::get<13>(cinfo), std::get<5>(cinfo), std::get<6>(cinfo));
	if (!collided) {
		return false;
	}

	std::get<10>(cinfo) = true;
	std::get<12>(cinfo)++;

	// Stop at first collision if contacts are not needed.
	return !std::get<7>(cinfo);
}

bool GodotCollisionSolver2D::solve_concave(const GodotShape2D *p_shape_A, const Transform2D &p_transform_A, const Vector2 &p_motion_A, const GodotShape2D *p_shape_B, const Transform2D &p_transform_B, const Vector2 &p_motion_B, CallbackResult p_result_callback, void *p_userdata, bool p_swap_result, Vector2 *r_sep_axis, real_t p_margin_A, real_t p_margin_B) {
	_ConcaveCollisionInfo2D cinfo;
	std::get<0>(cinfo) = &p_transform_A;
	std::get<1>(cinfo) = p_shape_A;
	std::get<2>(cinfo) = &p_transform_B;
	std::get<3>(cinfo) = p_motion_A;
	std::get<7>(cinfo) = p_result_callback;
	std::get<8>(cinfo) = p_userdata;
	std::get<9>(cinfo) = p_swap_result;
	std::get<10>(cinfo) = false;
	std::get<12>(cinfo) = 0;
	std::get<13>(cinfo) = r_sep_axis;
	std::get<5>(cinfo) = p_margin_A;
	std::get<6>(cinfo) = p_margin_B;

	std::get<11>(cinfo) = 0;

	Transform2D rel_transform = p_transform_A;
	rel_transform.columns[2] -= p_transform_B.get_origin();

	// Quickly compute a local Rect2.
	Rect2 local_aabb;
	for (int i = 0; i < 2; i++) {
		Vector2 axis(p_transform_B.columns[i]);
		real_t axis_scale = 1.0 / axis.length();
		axis *= axis_scale;

		real_t smin = 0.0, smax = 0.0;
		p_shape_A->project_rangev(axis, rel_transform, smin, smax);
		smin *= axis_scale;
		smax *= axis_scale;

		local_aabb.position[i] = smin;
		local_aabb.size[i] = smax - smin;
	}
	// In case of motion, expand the Rect2 in the motion direction.
	if (p_motion_A != Vector2()) {
		Rect2 moved_aabb = local_aabb;
		moved_aabb.position += p_motion_A;
		local_aabb = local_aabb.merge(moved_aabb);
	}

	p_shape_B->cull(local_aabb, concave_callback, &cinfo);

	return std::get<10>(cinfo);
}

bool GodotCollisionSolver2D::solve(const GodotShape2D *p_shape_A, const Transform2D &p_transform_A, const Vector2 &p_motion_A, const GodotShape2D *p_shape_B, const Transform2D &p_transform_B, const Vector2 &p_motion_B, CallbackResult p_result_callback, void *p_userdata, Vector2 *r_sep_axis, real_t p_margin_A, real_t p_margin_B) {
	PS2DE::ShapeType type_A = p_shape_A->get_type();
	PS2DE::ShapeType type_B = p_shape_B->get_type();
	bool concave_A = p_shape_A->is_concave();
	bool concave_B = p_shape_B->is_concave();
	real_t margin_A = p_margin_A, margin_B = p_margin_B;

	bool swap = false;

	if (type_A > type_B) {
		SWAP(type_A, type_B);
		SWAP(concave_A, concave_B);
		SWAP(margin_A, margin_B);
		swap = true;
	}

	if (type_A == PS2DE::SHAPE_WORLD_BOUNDARY) {
		if (type_B == PS2DE::SHAPE_WORLD_BOUNDARY) {
			WARN_PRINT_ONCE("Collisions between world boundaries are not supported.");
			return false;
		}

		if (swap) {
			return solve_static_world_boundary(p_shape_B, p_transform_B, p_shape_A, p_transform_A, p_motion_A, p_result_callback, p_userdata, true, p_margin_A);
		} else {
			return solve_static_world_boundary(p_shape_A, p_transform_A, p_shape_B, p_transform_B, p_motion_B, p_result_callback, p_userdata, false, p_margin_B);
		}

	} else if (type_A == PS2DE::SHAPE_SEPARATION_RAY) {
		if (type_B == PS2DE::SHAPE_SEPARATION_RAY) {
			WARN_PRINT_ONCE("Collisions between two rays are not supported.");
			return false; //no ray-ray
		}

		if (swap) {
			return solve_separation_ray(p_shape_B, p_motion_B, p_transform_B, p_shape_A, p_transform_A, p_result_callback, p_userdata, true, r_sep_axis, p_margin_B);
		} else {
			return solve_separation_ray(p_shape_A, p_motion_A, p_transform_A, p_shape_B, p_transform_B, p_result_callback, p_userdata, false, r_sep_axis, p_margin_A);
		}

	} else if (concave_B) {
		if (concave_A) {
			WARN_PRINT_ONCE("Collisions between two concave shapes are not supported.");
			return false;
		}

		if (!swap) {
			return solve_concave(p_shape_A, p_transform_A, p_motion_A, p_shape_B, p_transform_B, p_motion_B, p_result_callback, p_userdata, false, r_sep_axis, margin_A, margin_B);
		} else {
			return solve_concave(p_shape_B, p_transform_B, p_motion_B, p_shape_A, p_transform_A, p_motion_A, p_result_callback, p_userdata, true, r_sep_axis, margin_A, margin_B);
		}

	} else {
		return collision_solver(p_shape_A, p_transform_A, p_motion_A, p_shape_B, p_transform_B, p_motion_B, p_result_callback, p_userdata, false, r_sep_axis, margin_A, margin_B);
	}
}

#include "servers/display/display_server.h"

// GodotBodyPair2D

#define ACCUMULATE_IMPULSES

#define MIN_VELOCITY 0.001
#define MAX_BIAS_ROTATION (Math::PI / 8)

void GodotConstraint2D::_add_contact(const Vector2 &p_point_A, const Vector2 &p_point_B, void *p_self) {
	GodotBodyPair2D *self = static_cast<GodotBodyPair2D *>(p_self);

	self->_contact_added_callback(p_point_A, p_point_B);
}

void GodotConstraint2D::_contact_added_callback(const Vector2 &p_point_A, const Vector2 &p_point_B) {
	Vector2 local_A = _arr[0]->get_inv_transform().basis_xform(p_point_A);
	Vector2 local_B = _arr[1]->get_inv_transform().basis_xform(p_point_B - offset_B);

	int new_index = contact_count;

	ERR_FAIL_COND(new_index >= (MAX_CONTACTS + 1));

	Contact contact;
	std::get<2>(contact) = local_A;
	std::get<3>(contact) = local_B;
	std::get<1>(contact) = (p_point_A - p_point_B).normalized();
	std::get<14>(contact) = true;

	// Attempt to determine if the contact will be reused.
	real_t recycle_radius_2 = space->get_contact_recycle_radius() * space->get_contact_recycle_radius();

	for (int i = 0; i < contact_count; i++) {
		Contact &c = contacts[i];
		if (std::get<2>(c).distance_squared_to(local_A) < (recycle_radius_2) &&
				std::get<3>(c).distance_squared_to(local_B) < (recycle_radius_2)) {
			std::get<5>(contact) = std::get<5>(c);
			std::get<6>(contact) = std::get<6>(c);
			std::get<7>(contact) = std::get<7>(c);
			std::get<8>(contact) = std::get<8>(c);
			c = contact;
			return;
		}
	}

	// Figure out if the contact amount must be reduced to fit the new contact.
	if (new_index == MAX_CONTACTS) {
		// Remove the contact with the minimum depth.
		const Transform2D &transform_A = _arr[0]->get_transform();
		const Transform2D &transform_B = _arr[1]->get_transform();

		int least_deep = -1;
		real_t min_depth;

		// Start with depth for new contact.
		{
			Vector2 global_A = transform_A.basis_xform(std::get<2>(contact));
			Vector2 global_B = transform_B.basis_xform(std::get<3>(contact)) + offset_B;

			Vector2 axis = global_A - global_B;
			min_depth = axis.dot(std::get<1>(contact));
		}

		for (int i = 0; i < contact_count; i++) {
			const Contact &c = contacts[i];
			Vector2 global_A = transform_A.basis_xform(std::get<2>(c));
			Vector2 global_B = transform_B.basis_xform(std::get<3>(c)) + offset_B;

			Vector2 axis = global_A - global_B;
			real_t depth = axis.dot(std::get<1>(c));

			if (depth < min_depth) {
				min_depth = depth;
				least_deep = i;
			}
		}

		if (least_deep > -1) {
			// Replace the least deep contact by the new one.
			contacts[least_deep] = contact;
		}

		return;
	}

	contacts[new_index] = contact;
	contact_count++;
}

void GodotConstraint2D::_validate_contacts() {
	// Make sure to erase contacts that are no longer valid.
	real_t max_separation = space->get_contact_max_separation();
	real_t max_separation2 = max_separation * max_separation;

	const Transform2D &transform_A = _arr[0]->get_transform();
	const Transform2D &transform_B = _arr[1]->get_transform();

	for (int i = 0; i < contact_count; i++) {
		Contact &c = contacts[i];

		bool erase = false;
		if (!std::get<14>(c)) {
			// Was left behind in previous frame.
			erase = true;
		} else {
			std::get<14>(c) = false;

			Vector2 global_A = transform_A.basis_xform(std::get<2>(c));
			Vector2 global_B = transform_B.basis_xform(std::get<3>(c)) + offset_B;
			Vector2 axis = global_A - global_B;
			real_t depth = axis.dot(std::get<1>(c));

			if (depth < -max_separation || (global_B + std::get<1>(c) * depth - global_A).length_squared() > max_separation2) {
				erase = true;
			}
		}

		if (erase) {
			// Contact no longer needed, remove.
			if ((i + 1) < contact_count) {
				// Swap with the last one.
				SWAP(contacts[i], contacts[contact_count - 1]);
			}

			i--;
			contact_count--;
		}
	}
}

bool GodotConstraint2D::_test_ccd(real_t p_step, GodotBody2D *p_A, int p_shape_A, const Transform2D &p_xform_A, GodotBody2D *p_B, int p_shape_B, const Transform2D &p_xform_B) {
	Vector2 motion = p_A->get_linear_velocity() * p_step;
	real_t mlen = motion.length();
	if (mlen < CMP_EPSILON) {
		return false;
	}

	Vector2 mnormal = motion / mlen;

	real_t min = 0.0, max = 0.0;
	p_A->get_shape(p_shape_A)->project_rangev(mnormal, p_xform_A, min, max);

	bool fast_object = mlen > (max - min) * 0.3;
	if (!fast_object) {
		return false;
	}

	Transform2D predicted_xform_B = p_xform_B.translated(p_B->get_linear_velocity() * p_step);

	int a;
	Vector2 s[2];
	p_A->get_shape(p_shape_A)->get_supports(p_xform_A.basis_xform_inv(mnormal).normalized(), s, a);
	Vector2 from = p_xform_A.xform(s[0]);
	Vector2 to = from + motion;

	Transform2D from_inv = predicted_xform_B.affine_inverse();

	Vector2 local_from = from_inv.xform(from - motion * 0.1);
	Vector2 local_to = from_inv.xform(to);

	Vector2 rpos, rnorm;
	if (!p_B->get_shape(p_shape_B)->intersect_segment(local_from, local_to, rpos, rnorm)) {
		return false;
	}

	// Check one-way collision based on motion direction.
	if (p_A->get_shape(p_shape_A)->allows_one_way_collision() && p_B->is_shape_set_as_one_way_collision(p_shape_B)) {
		Vector2 direction = predicted_xform_B.basis_xform(p_B->get_shape_one_way_collision_direction(p_shape_B)).normalized();

		if (direction.dot(mnormal) < CMP_EPSILON) {
			collided = false;
			oneway_disabled = true;
			return false;
		}
	}

	// Shorten the linear velocity so it does not hit, but gets close enough,
	// next frame will hit softly or soft enough.
	Vector2 hitpos = predicted_xform_B.xform(rpos);

	real_t newlen = hitpos.distance_to(from) + (max - min) * 0.01;
	p_A->set_linear_velocity(mnormal * (newlen / p_step));

	return true;
}

static real_t combine_bounce(GodotBody2D *A, GodotBody2D *B) {
	return CLAMP(A->get_bounce() + B->get_bounce(), 0, 1);
}

static real_t combine_friction(GodotBody2D *A, GodotBody2D *B) {
	return Math::abs(MIN(A->get_friction(), B->get_friction()));
}

bool GodotConstraint2D::_setup_pair(real_t p_step) {
	if (pair_mode != PAIR_BODY_BODY) {
		return false;
	}
	check_ccd = false;

	if (!_arr[0]->interacts_with(_arr[1]) || _arr[0]->has_exception(_arr[1]->get_self()) || _arr[1]->has_exception(_arr[0]->get_self())) {
		collided = false;
		return false;
	}

	collide_A = (_arr[0]->get_mode() > PS2DE::BODY_MODE_KINEMATIC) && _arr[0]->collides_with(_arr[1]);
	collide_B = (_arr[1]->get_mode() > PS2DE::BODY_MODE_KINEMATIC) && _arr[1]->collides_with(_arr[0]);

	report_contacts_only = false;
	if (!collide_A && !collide_B) {
		if ((_arr[0]->get_max_contacts_reported() > 0) || (_arr[1]->get_max_contacts_reported() > 0)) {
			report_contacts_only = true;
		} else {
			collided = false;
			return false;
		}
	}

	// use local _arr[0] coordinates to avoid numerical issues on collision detection
	offset_B = _arr[1]->get_transform().get_origin() - _arr[0]->get_transform().get_origin();

	_validate_contacts();

	const Vector2 &offset_A = _arr[0]->get_transform().get_origin();
	Transform2D xform_Au = _arr[0]->get_transform().untranslated();
	Transform2D xform_A = xform_Au * _arr[0]->get_shape_transform(shape_A);

	Transform2D xform_Bu = _arr[1]->get_transform();
	xform_Bu.columns[2] -= offset_A;
	Transform2D xform_B = xform_Bu * _arr[1]->get_shape_transform(shape_B);

	GodotShape2D *shape_A_ptr = _arr[0]->get_shape(shape_A);
	GodotShape2D *shape_B_ptr = _arr[1]->get_shape(shape_B);

	Vector2 motion_A, motion_B;

	if (_arr[0]->get_continuous_collision_detection_mode() == PS2DE::CCD_MODE_CAST_SHAPE) {
		motion_A = _arr[0]->get_motion();
	}
	if (_arr[1]->get_continuous_collision_detection_mode() == PS2DE::CCD_MODE_CAST_SHAPE) {
		motion_B = _arr[1]->get_motion();
	}

	bool prev_collided = collided;

	collided = GodotCollisionSolver2D::solve(shape_A_ptr, xform_A, motion_A, shape_B_ptr, xform_B, motion_B, _add_contact, this, &sep_axis);
	if (!collided) {
		oneway_disabled = false;

		if (_arr[0]->get_continuous_collision_detection_mode() == PS2DE::CCD_MODE_CAST_RAY && collide_A) {
			check_ccd = true;
			return true;
		}

		if (_arr[1]->get_continuous_collision_detection_mode() == PS2DE::CCD_MODE_CAST_RAY && collide_B) {
			check_ccd = true;
			return true;
		}

		return false;
	}

	if (oneway_disabled) {
		return false;
	}

	if (!prev_collided) {
		if (shape_B_ptr->allows_one_way_collision() && _arr[0]->is_shape_set_as_one_way_collision(shape_A)) {
			Vector2 direction = xform_A.basis_xform(_arr[0]->get_shape_one_way_collision_direction(shape_A)).normalized();

			bool valid = false;
			for (int i = 0; i < contact_count; i++) {
				Contact &c = contacts[i];
				if (std::get<1>(c).dot(direction) > -CMP_EPSILON) { // Greater (normal inverted).
					continue;
				}
				valid = true;
				break;
			}
			if (!valid) {
				collided = false;
				oneway_disabled = true;
				return false;
			}
		}

		if (shape_A_ptr->allows_one_way_collision() && _arr[1]->is_shape_set_as_one_way_collision(shape_B)) {
			Vector2 direction = xform_B.basis_xform(_arr[1]->get_shape_one_way_collision_direction(shape_B)).normalized();

			bool valid = false;
			for (int i = 0; i < contact_count; i++) {
				Contact &c = contacts[i];
				if (std::get<1>(c).dot(direction) < CMP_EPSILON) { // Less (normal ok).
					continue;
				}
				valid = true;
				break;
			}
			if (!valid) {
				collided = false;
				oneway_disabled = true;
				return false;
			}
		}
	}

	return true;
}

bool GodotConstraint2D::_pre_solve_pair(real_t p_step) {
	if (pair_mode != PAIR_BODY_BODY) {
		return false;
	}
	if (oneway_disabled) {
		return false;
	}

	if (!collided) {
		if (check_ccd) {
			const Vector2 &offset_A = _arr[0]->get_transform().get_origin();
			Transform2D xform_Au = _arr[0]->get_transform().untranslated();
			Transform2D xform_A = xform_Au * _arr[0]->get_shape_transform(shape_A);

			Transform2D xform_Bu = _arr[1]->get_transform();
			xform_Bu.columns[2] -= offset_A;
			Transform2D xform_B = xform_Bu * _arr[1]->get_shape_transform(shape_B);

			if (_arr[0]->get_continuous_collision_detection_mode() == PS2DE::CCD_MODE_CAST_RAY && collide_A) {
				_test_ccd(p_step, _arr[0], shape_A, xform_A, _arr[1], shape_B, xform_B);
			}

			if (_arr[1]->get_continuous_collision_detection_mode() == PS2DE::CCD_MODE_CAST_RAY && collide_B) {
				_test_ccd(p_step, _arr[1], shape_B, xform_B, _arr[0], shape_A, xform_A);
			}
		}

		return false;
	}

	real_t max_penetration = space->get_contact_max_allowed_penetration();
	real_t bias = space->get_contact_bias();

	GodotShape2D *shape_A_ptr = _arr[0]->get_shape(shape_A);
	GodotShape2D *shape_B_ptr = _arr[1]->get_shape(shape_B);

	if (shape_A_ptr->get_custom_bias() || shape_B_ptr->get_custom_bias()) {
		if (shape_A_ptr->get_custom_bias() == 0) {
			bias = shape_B_ptr->get_custom_bias();
		} else if (shape_B_ptr->get_custom_bias() == 0) {
			bias = shape_A_ptr->get_custom_bias();
		} else {
			bias = (shape_B_ptr->get_custom_bias() + shape_A_ptr->get_custom_bias()) * 0.5;
		}
	}

	real_t inv_dt = 1.0 / p_step;

	bool do_process = false;

	const Vector2 &offset_A = _arr[0]->get_transform().get_origin();
	const Transform2D &transform_A = _arr[0]->get_transform();
	const Transform2D &transform_B = _arr[1]->get_transform();

	real_t inv_inertia_A = collide_A ? _arr[0]->get_inv_inertia() : 0.0;
	real_t inv_inertia_B = collide_B ? _arr[1]->get_inv_inertia() : 0.0;

	real_t inv_mass_A = collide_A ? _arr[0]->get_inv_mass() : 0.0;
	real_t inv_mass_B = collide_B ? _arr[1]->get_inv_mass() : 0.0;

	for (int i = 0; i < contact_count; i++) {
		Contact &c = contacts[i];
		std::get<13>(c) = false;

		Vector2 global_A = transform_A.basis_xform(std::get<2>(c));
		Vector2 global_B = transform_B.basis_xform(std::get<3>(c)) + offset_B;

		Vector2 axis = global_A - global_B;
		real_t depth = axis.dot(std::get<1>(c));

		if (depth <= 0.0) {
			continue;
		}

#ifdef DEBUG_ENABLED
		if (space->is_debugging_contacts()) {
			space->add_debug_contact(global_A + offset_A);
			space->add_debug_contact(global_B + offset_A);
		}
#endif

		std::get<15>(c) = global_A - _arr[0]->get_center_of_mass();
		std::get<16>(c) = global_B - _arr[1]->get_center_of_mass() - offset_B;

		// Precompute normal mass, tangent mass, and bias.
		real_t rnA = std::get<15>(c).dot(std::get<1>(c));
		real_t rnB = std::get<16>(c).dot(std::get<1>(c));
		real_t kNormal = inv_mass_A + inv_mass_B;
		kNormal += inv_inertia_A * (std::get<15>(c).dot(std::get<15>(c)) - rnA * rnA) + inv_inertia_B * (std::get<16>(c).dot(std::get<16>(c)) - rnB * rnB);
		std::get<9>(c) = 1.0f / kNormal;

		Vector2 tangent = std::get<1>(c).orthogonal();
		real_t rtA = std::get<15>(c).dot(tangent);
		real_t rtB = std::get<16>(c).dot(tangent);
		real_t kTangent = inv_mass_A + inv_mass_B;
		kTangent += inv_inertia_A * (std::get<15>(c).dot(std::get<15>(c)) - rtA * rtA) + inv_inertia_B * (std::get<16>(c).dot(std::get<16>(c)) - rtB * rtB);
		std::get<10>(c) = 1.0f / kTangent;

		std::get<11>(c) = -bias * inv_dt * MIN(0.0f, -depth + max_penetration);
		std::get<12>(c) = depth;

		Vector2 P = std::get<5>(c) * std::get<1>(c) + std::get<6>(c) * tangent;

		std::get<4>(c) -= P;

		if (report_contacts_only) {
			collided = false;
			continue;
		}

#ifdef ACCUMULATE_IMPULSES
		{
			// Apply normal + friction impulse
			if (collide_A) {
				_arr[0]->apply_impulse(-P, std::get<15>(c) + _arr[0]->get_center_of_mass());
			}
			if (collide_B) {
				_arr[1]->apply_impulse(P, std::get<16>(c) + _arr[1]->get_center_of_mass());
			}
		}
#endif

		std::get<17>(c) = combine_bounce(_arr[0], _arr[1]);
		if (std::get<17>(c)) {
			Vector2 crA(-_arr[0]->get_prev_angular_velocity() * std::get<15>(c).y, _arr[0]->get_prev_angular_velocity() * std::get<15>(c).x);
			Vector2 crB(-_arr[1]->get_prev_angular_velocity() * std::get<16>(c).y, _arr[1]->get_prev_angular_velocity() * std::get<16>(c).x);
			Vector2 dv = _arr[1]->get_prev_linear_velocity() + crB - _arr[0]->get_prev_linear_velocity() - crA;
			std::get<17>(c) = std::get<17>(c) * dv.dot(std::get<1>(c));
		}

		std::get<13>(c) = true;
		do_process = true;
	}

	return do_process;
}

void GodotConstraint2D::_solve_pair(real_t p_step) {
	if (pair_mode != PAIR_BODY_BODY) {
		return;
	}
	if (!collided || oneway_disabled) {
		return;
	}

	const real_t max_bias_av = MAX_BIAS_ROTATION / p_step;

	real_t inv_mass_A = collide_A ? _arr[0]->get_inv_mass() : 0.0;
	real_t inv_mass_B = collide_B ? _arr[1]->get_inv_mass() : 0.0;

	for (int i = 0; i < contact_count; ++i) {
		Contact &c = contacts[i];

		if (!std::get<13>(c)) {
			continue;
		}

		// Relative velocity at contact
		Vector2 crA(-_arr[0]->get_angular_velocity() * std::get<15>(c).y, _arr[0]->get_angular_velocity() * std::get<15>(c).x);
		Vector2 crB(-_arr[1]->get_angular_velocity() * std::get<16>(c).y, _arr[1]->get_angular_velocity() * std::get<16>(c).x);
		Vector2 dv = _arr[1]->get_linear_velocity() + crB - _arr[0]->get_linear_velocity() - crA;

		Vector2 crbA(-_arr[0]->get_biased_angular_velocity() * std::get<15>(c).y, _arr[0]->get_biased_angular_velocity() * std::get<15>(c).x);
		Vector2 crbB(-_arr[1]->get_biased_angular_velocity() * std::get<16>(c).y, _arr[1]->get_biased_angular_velocity() * std::get<16>(c).x);
		Vector2 dbv = _arr[1]->get_biased_linear_velocity() + crbB - _arr[0]->get_biased_linear_velocity() - crbA;

		real_t vn = dv.dot(std::get<1>(c));
		real_t vbn = dbv.dot(std::get<1>(c));

		Vector2 tangent = std::get<1>(c).orthogonal();
		real_t vt = dv.dot(tangent);

		real_t jbn = (std::get<11>(c) - vbn) * std::get<9>(c);
		real_t jbnOld = std::get<7>(c);
		std::get<7>(c) = MAX(jbnOld + jbn, 0.0f);

		Vector2 jb = std::get<1>(c) * (std::get<7>(c) - jbnOld);

		if (collide_A) {
			_arr[0]->apply_bias_impulse(-jb, std::get<15>(c) + _arr[0]->get_center_of_mass(), max_bias_av);
		}
		if (collide_B) {
			_arr[1]->apply_bias_impulse(jb, std::get<16>(c) + _arr[1]->get_center_of_mass(), max_bias_av);
		}

		crbA = Vector2(-_arr[0]->get_biased_angular_velocity() * std::get<15>(c).y, _arr[0]->get_biased_angular_velocity() * std::get<15>(c).x);
		crbB = Vector2(-_arr[1]->get_biased_angular_velocity() * std::get<16>(c).y, _arr[1]->get_biased_angular_velocity() * std::get<16>(c).x);
		dbv = _arr[1]->get_biased_linear_velocity() + crbB - _arr[0]->get_biased_linear_velocity() - crbA;

		vbn = dbv.dot(std::get<1>(c));

		if (Math::abs(-vbn + std::get<11>(c)) > MIN_VELOCITY) {
			real_t jbn_com = (-vbn + std::get<11>(c)) / (inv_mass_A + inv_mass_B);
			real_t jbnOld_com = std::get<8>(c);
			std::get<8>(c) = MAX(jbnOld_com + jbn_com, 0.0f);

			Vector2 jb_com = std::get<1>(c) * (std::get<8>(c) - jbnOld_com);

			if (collide_A) {
				_arr[0]->apply_bias_impulse(-jb_com, _arr[0]->get_center_of_mass(), 0.0f);
			}
			if (collide_B) {
				_arr[1]->apply_bias_impulse(jb_com, _arr[1]->get_center_of_mass(), 0.0f);
			}
		}

		real_t jn = -(std::get<17>(c) + vn) * std::get<9>(c);
		real_t jnOld = std::get<5>(c);
		std::get<5>(c) = MAX(jnOld + jn, 0.0f);

		real_t friction = combine_friction(_arr[0], _arr[1]);

		real_t jtMax = friction * std::get<5>(c);
		real_t jt = -vt * std::get<10>(c);
		real_t jtOld = std::get<6>(c);
		std::get<6>(c) = CLAMP(jtOld + jt, -jtMax, jtMax);

		Vector2 j = std::get<1>(c) * (std::get<5>(c) - jnOld) + tangent * (std::get<6>(c) - jtOld);

		if (collide_A) {
			_arr[0]->apply_impulse(-j, std::get<15>(c) + _arr[0]->get_center_of_mass());
		}
		if (collide_B) {
			_arr[1]->apply_impulse(j, std::get<16>(c) + _arr[1]->get_center_of_mass());
		}
		std::get<4>(c) -= j;
	}
}

GodotConstraint2D::GodotConstraint2D(GodotBody2D *p_A, int p_shape_A, GodotBody2D *p_B, int p_shape_B) :
		_body_ptr(_arr), _body_count(2), is_joint(false) {
	_arr[0] = p_A;
	_arr[1] = p_B;
	shape_A = p_shape_A;
	shape_B = p_shape_B;
	space = _arr[0]->get_space();
	_arr[0]->add_constraint(this, 0);
	_arr[1]->add_constraint(this, 1);
}

GodotConstraint2D::GodotConstraint2D(GodotBody2D *p_body, int p_body_shape, GodotArea2D *p_area, int p_area_shape) :
		_body_ptr(nullptr), _body_count(0), is_joint(false), pair_mode(PAIR_BODY_AREA), area_a(p_area) {
	_arr[0] = p_body;
	_arr[1] = nullptr;
	shape_A = p_body_shape;
	shape_B = p_area_shape;
	p_body->add_constraint(this, 0);
	p_area->add_constraint(this);
	if (p_body->get_mode() == PS2DE::BODY_MODE_KINEMATIC) {
		p_body->set_active(true);
	}
}

GodotConstraint2D::GodotConstraint2D(GodotArea2D *p_area_a, int p_shape_a, GodotArea2D *p_area_b, int p_shape_b) :
		_body_ptr(nullptr), _body_count(0), is_joint(false), pair_mode(PAIR_AREA_AREA), area_a(p_area_a), area_b(p_area_b) {
	_arr[0] = nullptr;
	_arr[1] = nullptr;
	shape_A = p_shape_a;
	shape_B = p_shape_b;
	p_area_a->add_constraint(this);
	p_area_b->add_constraint(this);
}

GodotConstraint2D::~GodotConstraint2D() {
	if (is_joint) {
		for (int i = 0; i < get_body_count(); i++) {
			GodotBody2D *body = get_body_ptr()[i];
			if (body) {
				body->remove_constraint(this, i);
			}
		}
		return;
	}
	if (pair_mode == PAIR_BODY_AREA) {
		if (_arr[0]) {
			_arr[0]->remove_constraint(this, 0);
		}
		if (area_a) {
			area_a->remove_constraint(this);
		}
		return;
	}
	if (pair_mode == PAIR_AREA_AREA) {
		if (area_a) {
			area_a->remove_constraint(this);
		}
		if (area_b) {
			area_b->remove_constraint(this);
		}
		return;
	}
	_arr[0]->remove_constraint(this, 0);
	_arr[1]->remove_constraint(this, 1);
}

// GodotJoint2D (based on Chipmunk joint constraints)

/* Copyright (c) 2007 Scott Lembcke
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to deal
 * in the Software without restriction, including without limitation the rights
 * to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in
 * all copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR _arr[0] PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 * SOFTWARE.
 */

void GodotConstraint2D::copy_settings_from(GodotJoint2D *p_joint) {
	set_self(p_joint->get_self());
	set_max_force(p_joint->get_max_force());
	set_bias(p_joint->get_bias());
	set_max_bias(p_joint->get_max_bias());
	disable_collisions_between_bodies(p_joint->is_disabled_collisions_between_bodies());
}

static inline real_t k_scalar(GodotBody2D *a, GodotBody2D *b, const Vector2 &rA, const Vector2 &rB, const Vector2 &n) {
	real_t value = 0.0;

	{
		value += a->get_inv_mass();
		real_t rcn = (rA - a->get_center_of_mass()).cross(n);
		value += a->get_inv_inertia() * rcn * rcn;
	}

	if (b) {
		value += b->get_inv_mass();
		real_t rcn = (rB - b->get_center_of_mass()).cross(n);
		value += b->get_inv_inertia() * rcn * rcn;
	}

	return value;
}

static inline Vector2 relative_velocity(GodotBody2D *a, GodotBody2D *b, Vector2 rA, Vector2 rB) {
	Vector2 sum = a->get_linear_velocity() - (rA - a->get_center_of_mass()).orthogonal() * a->get_angular_velocity();
	if (b) {
		return (b->get_linear_velocity() - (rB - b->get_center_of_mass()).orthogonal() * b->get_angular_velocity()) - sum;
	} else {
		return -sum;
	}
}

static inline real_t normal_relative_velocity(GodotBody2D *a, GodotBody2D *b, Vector2 rA, Vector2 rB, Vector2 n) {
	return relative_velocity(a, b, rA, rB).dot(n);
}

static inline Vector2 custom_cross(const Vector2 &p_vec, real_t p_other) {
	return Vector2(p_other * p_vec.y, -p_other * p_vec.x);
}

static inline void k_tensor(GodotBody2D *a, GodotBody2D *b, Vector2 r1, Vector2 r2, Vector2 *k1, Vector2 *k2) {
	real_t k11, k12, k21, k22;
	real_t m_sum = a->get_inv_mass() + b->get_inv_mass();

	// start with I*m_sum
	k11 = m_sum;
	k12 = 0.0f;
	k21 = 0.0f;
	k22 = m_sum;

	r1 -= a->get_center_of_mass();
	r2 -= b->get_center_of_mass();

	// add the influence from r1
	real_t a_i_inv = a->get_inv_inertia();
	real_t r1xsq = r1.x * r1.x * a_i_inv;
	real_t r1ysq = r1.y * r1.y * a_i_inv;
	real_t r1nxy = -r1.x * r1.y * a_i_inv;
	k11 += r1ysq;
	k12 += r1nxy;
	k21 += r1nxy;
	k22 += r1xsq;

	// add the influence from r2
	real_t b_i_inv = b->get_inv_inertia();
	real_t r2xsq = r2.x * r2.x * b_i_inv;
	real_t r2ysq = r2.y * r2.y * b_i_inv;
	real_t r2nxy = -r2.x * r2.y * b_i_inv;
	k11 += r2ysq;
	k12 += r2nxy;
	k21 += r2nxy;
	k22 += r2xsq;

	// invert
	real_t determinant = k11 * k22 - k12 * k21;
	ERR_FAIL_COND(determinant == 0.0);

	real_t det_inv = 1.0f / determinant;
	*k1 = Vector2(k22 * det_inv, -k12 * det_inv);
	*k2 = Vector2(-k21 * det_inv, k11 * det_inv);
}

static _FORCE_INLINE_ Vector2 mult_k(const Vector2 &vr, const Vector2 &k1, const Vector2 &k2) {
	return Vector2(vr.dot(k1), vr.dot(k2));
}

bool GodotConstraint2D::_setup_joint(real_t p_step) {
	switch (type) {
		case PS2DE::JOINT_TYPE_PIN:
			return _setup_pin(p_step);
		case PS2DE::JOINT_TYPE_GROOVE:
			return _setup_groove(p_step);
		case PS2DE::JOINT_TYPE_DAMPED_SPRING:
			return _setup_damped_spring(p_step);
		default:
			return false;
	}
}

bool GodotConstraint2D::_pre_solve_joint(real_t p_step) {
	switch (type) {
		case PS2DE::JOINT_TYPE_PIN:
			return _pre_solve_pin(p_step);
		case PS2DE::JOINT_TYPE_GROOVE:
			return _pre_solve_groove(p_step);
		case PS2DE::JOINT_TYPE_DAMPED_SPRING:
			return _pre_solve_damped_spring(p_step);
		default:
			return false;
	}
}

void GodotConstraint2D::_solve_joint(real_t p_step) {
	switch (type) {
		case PS2DE::JOINT_TYPE_PIN:
			_solve_pin(p_step);
			break;
		case PS2DE::JOINT_TYPE_GROOVE:
			_solve_groove(p_step);
			break;
		case PS2DE::JOINT_TYPE_DAMPED_SPRING:
			_solve_damped_spring(p_step);
			break;
		default:
			break;
	}
}

// --- Pin Joint ---

bool GodotConstraint2D::_setup_pin(real_t p_step) {
	dynamic_A = (_arr[0]->get_mode() > PS2DE::BODY_MODE_KINEMATIC);
	dynamic_B = (_arr[1] && _arr[1]->get_mode() > PS2DE::BODY_MODE_KINEMATIC);

	if (!dynamic_A && !dynamic_B) {
		return false;
	}

	GodotSpace2D *space = _arr[0]->get_space();
	ERR_FAIL_NULL_V(space, false);

	rA = _arr[0]->get_transform().basis_xform(anchor_A);
	rB = _arr[1] ? _arr[1]->get_transform().basis_xform(anchor_B) : anchor_B;

	real_t B_inv_mass = _arr[1] ? _arr[1]->get_inv_mass() : 0.0;

	Transform2D K1;
	K1[0].x = _arr[0]->get_inv_mass() + B_inv_mass;
	K1[1].x = 0.0f;
	K1[0].y = 0.0f;
	K1[1].y = _arr[0]->get_inv_mass() + B_inv_mass;

	Vector2 r1 = rA - _arr[0]->get_center_of_mass();

	Transform2D K2;
	K2[0].x = _arr[0]->get_inv_inertia() * r1.y * r1.y;
	K2[1].x = -_arr[0]->get_inv_inertia() * r1.x * r1.y;
	K2[0].y = -_arr[0]->get_inv_inertia() * r1.x * r1.y;
	K2[1].y = _arr[0]->get_inv_inertia() * r1.x * r1.x;

	Transform2D K;
	K[0] = K1[0] + K2[0];
	K[1] = K1[1] + K2[1];

	if (_arr[1]) {
		Vector2 r2 = rB - _arr[1]->get_center_of_mass();

		Transform2D K3;
		K3[0].x = _arr[1]->get_inv_inertia() * r2.y * r2.y;
		K3[1].x = -_arr[1]->get_inv_inertia() * r2.x * r2.y;
		K3[0].y = -_arr[1]->get_inv_inertia() * r2.x * r2.y;
		K3[1].y = _arr[1]->get_inv_inertia() * r2.x * r2.x;

		K[0] += K3[0];
		K[1] += K3[1];
	}

	K[0].x += softness;
	K[1].y += softness;

	M = K.affine_inverse();

	Vector2 gA = rA + _arr[0]->get_transform().get_origin();
	Vector2 gB = _arr[1] ? rB + _arr[1]->get_transform().get_origin() : rB;

	Vector2 delta = gB - gA;

	pin_bias = delta * -(get_bias() == 0 ? space->get_constraint_bias() : get_bias()) * (1.0 / p_step);

	// Compute max impulse.
	jn_max = get_max_force() * p_step;

	return true;
}

bool GodotConstraint2D::_pre_solve_pin(real_t p_step) {
	// Apply accumulated impulse.
	if (dynamic_A) {
		_arr[0]->apply_impulse(-P, rA);
	}
	if (_arr[1] && dynamic_B) {
		_arr[1]->apply_impulse(P, rB);
	}
	real_t i_sum_local = _arr[0]->get_inv_inertia();
	if (_arr[1]) {
		i_sum_local += _arr[1]->get_inv_inertia();
	}
	i_sum = 1.0 / (i_sum_local);
	if (angular_limit_enabled && _arr[1]) {
		Vector2 diff_vector = _arr[1]->get_transform().get_origin() - _arr[0]->get_transform().get_origin();
		diff_vector = diff_vector.rotated(-initial_angle);
		real_t dist = diff_vector.angle();
		real_t pdist = 0.0;
		if (dist > angular_limit_upper) {
			pdist = dist - angular_limit_upper;
		} else if (dist < angular_limit_lower) {
			pdist = dist - angular_limit_lower;
		}
		real_t error_bias = Math::pow(1.0 - 0.15, 60.0);
		// Calculate bias velocity.
		bias_velocity = -CLAMP((-1.0 - Math::pow(error_bias, p_step)) * pdist / p_step, -get_max_bias(), get_max_bias());
		// If the bias velocity is 0, the joint is not at a limit.
		if (bias_velocity >= -CMP_EPSILON && bias_velocity <= CMP_EPSILON) {
			j_acc = 0;
			is_joint_at_limit = false;
		} else {
			is_joint_at_limit = true;
		}
	} else {
		bias_velocity = 0.0;
	}

	return true;
}

void GodotConstraint2D::_solve_pin(real_t p_step) {
	// Compute relative velocity.
	Vector2 vA = _arr[0]->get_linear_velocity() - custom_cross(rA - _arr[0]->get_center_of_mass(), _arr[0]->get_angular_velocity());

	Vector2 rel_vel;
	if (_arr[1]) {
		rel_vel = _arr[1]->get_linear_velocity() - custom_cross(rB - _arr[1]->get_center_of_mass(), _arr[1]->get_angular_velocity()) - vA;
	} else {
		rel_vel = -vA;
	}
	if ((angular_limit_enabled || motor_enabled) && _arr[1]) {
		// Compute relative rotational velocity.
		real_t wr = _arr[1]->get_angular_velocity() - _arr[0]->get_angular_velocity();
		if (motor_enabled) {
			wr -= motor_target_velocity;
		}
		real_t j_max = jn_max;

		// Compute normal impulse.
		real_t j_pin = -(bias_velocity + wr) * i_sum;
		real_t j_old = j_acc;
		// Only enable the limits if we have to.
		if (angular_limit_enabled && is_joint_at_limit) {
			if (bias_velocity < 0.0) {
				j_acc = CLAMP(j_old + j_pin, 0.0, j_max);
			} else {
				j_acc = CLAMP(j_old + j_pin, -j_max, 0.0);
			}
		} else {
			j_acc = CLAMP(j_old + j_pin, -j_max, j_max);
		}
		j_pin = j_acc - j_old;
		_arr[0]->apply_torque_impulse(-j_pin * _arr[0]->get_inv_inertia());
		_arr[1]->apply_torque_impulse(j_pin * _arr[1]->get_inv_inertia());
	}

	Vector2 impulse = M.basis_xform(pin_bias - rel_vel - Vector2(softness, softness) * P);

	if (dynamic_A) {
		_arr[0]->apply_impulse(-impulse, rA);
	}
	if (_arr[1] && dynamic_B) {
		_arr[1]->apply_impulse(impulse, rB);
	}

	P += impulse;
}

void GodotConstraint2D::set_param(PS2DE::PinJointParam p_param, real_t p_value) {
	ERR_FAIL_COND(type != PS2DE::JOINT_TYPE_PIN);
	switch (p_param) {
		case PS2DE::PIN_JOINT_SOFTNESS: {
			softness = p_value;
		} break;
		case PS2DE::PIN_JOINT_LIMIT_UPPER: {
			angular_limit_upper = p_value;
		} break;
		case PS2DE::PIN_JOINT_LIMIT_LOWER: {
			angular_limit_lower = p_value;
		} break;
		case PS2DE::PIN_JOINT_MOTOR_TARGET_VELOCITY: {
			motor_target_velocity = p_value;
		} break;
	}
}

real_t GodotConstraint2D::get_param(PS2DE::PinJointParam p_param) const {
	ERR_FAIL_COND_V(type != PS2DE::JOINT_TYPE_PIN, 0);
	switch (p_param) {
		case PS2DE::PIN_JOINT_SOFTNESS: {
			return softness;
		}
		case PS2DE::PIN_JOINT_LIMIT_UPPER: {
			return angular_limit_upper;
		}
		case PS2DE::PIN_JOINT_LIMIT_LOWER: {
			return angular_limit_lower;
		}
		case PS2DE::PIN_JOINT_MOTOR_TARGET_VELOCITY: {
			return motor_target_velocity;
		}
	}
	ERR_FAIL_V(0);
}

void GodotConstraint2D::set_flag(PS2DE::PinJointFlag p_flag, bool p_enabled) {
	ERR_FAIL_COND(type != PS2DE::JOINT_TYPE_PIN);
	switch (p_flag) {
		case PS2DE::PIN_JOINT_FLAG_ANGULAR_LIMIT_ENABLED: {
			angular_limit_enabled = p_enabled;
		} break;
		case PS2DE::PIN_JOINT_FLAG_MOTOR_ENABLED: {
			motor_enabled = p_enabled;
		} break;
	}
}

bool GodotConstraint2D::get_flag(PS2DE::PinJointFlag p_flag) const {
	ERR_FAIL_COND_V(type != PS2DE::JOINT_TYPE_PIN, false);
	switch (p_flag) {
		case PS2DE::PIN_JOINT_FLAG_ANGULAR_LIMIT_ENABLED: {
			return angular_limit_enabled;
		}
		case PS2DE::PIN_JOINT_FLAG_MOTOR_ENABLED: {
			return motor_enabled;
		}
	}
	ERR_FAIL_V(false);
}

GodotConstraint2D::GodotConstraint2D(const Vector2 &p_pos, GodotBody2D *p_body_a, GodotBody2D *p_body_b) :
		_body_ptr(_arr), _body_count(p_body_b ? 2 : 1), is_joint(true),
		type(PS2DE::JOINT_TYPE_PIN) {
	_arr[0] = p_body_a;
	_arr[1] = p_body_b;
	anchor_A = p_body_a->get_inv_transform().xform(p_pos);
	anchor_B = p_body_b ? p_body_b->get_inv_transform().xform(p_pos) : p_pos;

	p_body_a->add_constraint(this, 0);
	if (p_body_b) {
		p_body_b->add_constraint(this, 1);
		initial_angle = _arr[0]->get_transform().get_origin().angle_to_point(_arr[1]->get_transform().get_origin());
	}
}

// --- Groove Joint ---

bool GodotConstraint2D::_setup_groove(real_t p_step) {
	dynamic_A = (_arr[0]->get_mode() > PS2DE::BODY_MODE_KINEMATIC);
	dynamic_B = (_arr[1]->get_mode() > PS2DE::BODY_MODE_KINEMATIC);

	if (!dynamic_A && !dynamic_B) {
		return false;
	}

	GodotSpace2D *space = _arr[0]->get_space();
	ERR_FAIL_NULL_V(space, false);

	// calculate endpoints in worldspace
	Vector2 ta = _arr[0]->get_transform().xform(A_groove_1);
	Vector2 tb = _arr[0]->get_transform().xform(A_groove_2);

	// calculate axis
	Vector2 axis_n = -(tb - ta).orthogonal().normalized();
	real_t d = ta.dot(axis_n);

	xf_normal = axis_n;
	rB = _arr[1]->get_transform().basis_xform(B_anchor);

	// calculate tangential distance along the axis of rB
	real_t td = (_arr[1]->get_transform().get_origin() + rB).cross(axis_n);
	// calculate clamping factor and rB
	if (td <= ta.cross(axis_n)) {
		clamp = 1.0f;
		rA = ta - _arr[0]->get_transform().get_origin();
	} else if (td >= tb.cross(axis_n)) {
		clamp = -1.0f;
		rA = tb - _arr[0]->get_transform().get_origin();
	} else {
		clamp = 0.0f;
		rA = ((-axis_n.orthogonal() * -td) + axis_n * d) - _arr[0]->get_transform().get_origin();
	}

	// Calculate mass tensor
	k_tensor(_arr[0], _arr[1], rA, rB, &k1, &k2);

	// compute max impulse
	jn_max = get_max_force() * p_step;

	// calculate bias velocity
	Vector2 delta = (_arr[1]->get_transform().get_origin() + rB) - (_arr[0]->get_transform().get_origin() + rA);

	real_t _b = get_bias();
	gbias = (delta * -(_b == 0 ? space->get_constraint_bias() : _b) * (1.0 / p_step)).limit_length(get_max_bias());

	correct = true;
	return true;
}

bool GodotConstraint2D::_pre_solve_groove(real_t p_step) {
	// Apply accumulated impulse.
	if (dynamic_A) {
		_arr[0]->apply_impulse(-jn_acc, rA);
	}
	if (dynamic_B) {
		_arr[1]->apply_impulse(jn_acc, rB);
	}

	return true;
}

void GodotConstraint2D::_solve_groove(real_t p_step) {
	// compute impulse
	Vector2 vr = relative_velocity(_arr[0], _arr[1], rA, rB);

	Vector2 j_groove = mult_k(gbias - vr, k1, k2);
	Vector2 jOld = jn_acc;
	j_groove += jOld;

	jn_acc = (((clamp * j_groove.cross(xf_normal)) > 0) ? j_groove : j_groove.project(xf_normal)).limit_length(jn_max);

	j_groove = jn_acc - jOld;

	if (dynamic_A) {
		_arr[0]->apply_impulse(-j_groove, rA);
	}
	if (dynamic_B) {
		_arr[1]->apply_impulse(j_groove, rB);
	}
}

GodotConstraint2D::GodotConstraint2D(const Vector2 &p_a_groove1, const Vector2 &p_a_groove2, const Vector2 &p_b_anchor, GodotBody2D *p_body_a, GodotBody2D *p_body_b) :
		_body_ptr(_arr), _body_count(2), is_joint(true),
		type(PS2DE::JOINT_TYPE_GROOVE) {
	_arr[0] = p_body_a;
	_arr[1] = p_body_b;

	A_groove_1 = _arr[0]->get_inv_transform().xform(p_a_groove1);
	A_groove_2 = _arr[0]->get_inv_transform().xform(p_a_groove2);
	B_anchor = _arr[1]->get_inv_transform().xform(p_b_anchor);
	A_groove_normal = -(A_groove_2 - A_groove_1).normalized().orthogonal();

	_arr[0]->add_constraint(this, 0);
	_arr[1]->add_constraint(this, 1);
}

// --- Damped Spring Joint ---

bool GodotConstraint2D::_setup_damped_spring(real_t p_step) {
	dynamic_A = (_arr[0]->get_mode() > PS2DE::BODY_MODE_KINEMATIC);
	dynamic_B = (_arr[1]->get_mode() > PS2DE::BODY_MODE_KINEMATIC);

	if (!dynamic_A && !dynamic_B) {
		return false;
	}

	rA = _arr[0]->get_transform().basis_xform(anchor_A);
	rB = _arr[1]->get_transform().basis_xform(anchor_B);

	Vector2 delta = (_arr[1]->get_transform().get_origin() + rB) - (_arr[0]->get_transform().get_origin() + rA);
	real_t dist = delta.length();

	if (dist) {
		n = delta / dist;
	} else {
		n = Vector2();
	}

	real_t k = k_scalar(_arr[0], _arr[1], rA, rB, n);
	n_mass = 1.0f / k;

	target_vrn = 0.0f;
	v_coef = 1.0f - Math::exp(-damping * (p_step)*k);

	// Calculate spring force.
	real_t f_spring = (rest_length - dist) * stiffness;
	j = n * f_spring * (p_step);

	return true;
}

bool GodotConstraint2D::_pre_solve_damped_spring(real_t p_step) {
	// Apply spring force.
	if (dynamic_A) {
		_arr[0]->apply_impulse(-j, rA);
	}
	if (dynamic_B) {
		_arr[1]->apply_impulse(j, rB);
	}

	return true;
}

void GodotConstraint2D::_solve_damped_spring(real_t p_step) {
	// compute relative velocity
	real_t vrn = normal_relative_velocity(_arr[0], _arr[1], rA, rB, n) - target_vrn;

	// compute velocity loss from drag
	real_t v_damp = -vrn * v_coef;
	target_vrn = vrn + v_damp;
	Vector2 j_new = n * v_damp * n_mass;

	if (dynamic_A) {
		_arr[0]->apply_impulse(-j_new, rA);
	}
	if (dynamic_B) {
		_arr[1]->apply_impulse(j_new, rB);
	}
}

void GodotConstraint2D::set_param(PS2DE::DampedSpringParam p_param, real_t p_value) {
	ERR_FAIL_COND(type != PS2DE::JOINT_TYPE_DAMPED_SPRING);
	switch (p_param) {
		case PS2DE::DAMPED_SPRING_REST_LENGTH: {
			rest_length = p_value;
		} break;
		case PS2DE::DAMPED_SPRING_DAMPING: {
			damping = p_value;
		} break;
		case PS2DE::DAMPED_SPRING_STIFFNESS: {
			stiffness = p_value;
		} break;
	}
}

real_t GodotConstraint2D::get_param(PS2DE::DampedSpringParam p_param) const {
	ERR_FAIL_COND_V(type != PS2DE::JOINT_TYPE_DAMPED_SPRING, 0);
	switch (p_param) {
		case PS2DE::DAMPED_SPRING_REST_LENGTH: {
			return rest_length;
		} break;
		case PS2DE::DAMPED_SPRING_DAMPING: {
			return damping;
		} break;
		case PS2DE::DAMPED_SPRING_STIFFNESS: {
			return stiffness;
		} break;
	}

	ERR_FAIL_V(0);
}

GodotConstraint2D::GodotConstraint2D(const Vector2 &p_anchor_a, const Vector2 &p_anchor_b, GodotBody2D *p_body_a, GodotBody2D *p_body_b) :
		_body_ptr(_arr), _body_count(2), is_joint(true),
		type(PS2DE::JOINT_TYPE_DAMPED_SPRING) {
	_arr[0] = p_body_a;
	_arr[1] = p_body_b;
	anchor_A = _arr[0]->get_inv_transform().xform(p_anchor_a);
	anchor_B = _arr[1]->get_inv_transform().xform(p_anchor_b);

	rest_length = p_anchor_a.distance_to(p_anchor_b);

	_arr[0]->add_constraint(this, 0);
	_arr[1]->add_constraint(this, 1);
}
#endif // PHYSICS_2D_DISABLED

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

#include "servers/display/display_server.h"

// 2D physics and navigation.
#ifndef NAVIGATION_2D_DISABLED
#include "servers/display/display_server.h"
#endif // NAVIGATION_2D_DISABLED
#ifndef PHYSICS_2D_DISABLED
#include "servers/display/display_server.h"
#endif // PHYSICS_2D_DISABLED

// 3D physics and navigation.
#ifndef NAVIGATION_3D_DISABLED
#include "servers/display/display_server.h"
#endif // NAVIGATION_3D_DISABLED
#ifndef PHYSICS_3D_DISABLED
#include "servers/display/display_server.h"
#endif // PHYSICS_3D_DISABLED

// XR
#ifndef XR_DISABLED
#include "servers/display/display_server.h"
#endif // XR_DISABLED

static bool has_server_feature_callback(const String& p_feature)
{
	if (Renderer::data) {
		if (Renderer::has_os_feature(p_feature)) {
			return true;
		}
	}

	return false;
}

void unregister_server_types()
{
	ShaderTypes::finalize();
}

void register_server_types()
{
	ShaderTypes::initialize();
}

#include "servers/display/display_server.h"

////////////////////////////////////////////////////////
// CameraServer

void CameraServer::initialize()
{
	ERR_FAIL_COND(data != nullptr);
	data = memnew(Data);
	_initialize_backend();
}

void CameraServer::finalize()
{
	if (!data) {
		return;
	}
	_finalize_backend();
	memdelete(data);
	data = nullptr;
}

void CameraServer::set_monitoring_feeds_state(bool p_monitoring_feeds)
{
	ERR_FAIL_NULL(data);
	data->monitoring_feeds = p_monitoring_feeds;
}

void CameraServer::_default_set_monitoring_feeds(bool p_monitoring_feeds)
{
	set_monitoring_feeds_state(p_monitoring_feeds);
}

int CameraServer::get_free_id()
{
	ERR_FAIL_NULL_V(data, 0);
	MutexLock lock(_thread_safe_);
	bool id_exists = true;
	int newid = 0;

	// find a free id
	while (id_exists) {
		newid++;
		id_exists = false;
		for (int i = 0; i < data->feeds.size() && !id_exists; i++) {
			if (data->feeds[i]->get_id() == newid) {
				id_exists = true;
			}
		}
	}

	return newid;
}

int CameraServer::get_feed_index(int p_id)
{
	ERR_FAIL_NULL_V(data, -1);
	ERR_FAIL_COND_V_MSG(!data->monitoring_feeds, -1,
		"CameraServer is not actively monitoring feeds; call set_monitoring_feeds(true) first.");

	MutexLock lock(_thread_safe_);
	for (int i = 0; i < data->feeds.size(); i++) {
		if (data->feeds[i]->get_id() == p_id) {
			return i;
		}
	}

	return -1;
}

Ref<CameraFeed> CameraServer::get_feed_by_id(int p_id)
{
	ERR_FAIL_NULL_V(data, nullptr);
	ERR_FAIL_COND_V_MSG(!data->monitoring_feeds, nullptr,
		"CameraServer is not actively monitoring feeds; call set_monitoring_feeds(true) first.");

	MutexLock lock(_thread_safe_);
	int index = get_feed_index(p_id);

	if (index == -1) {
		return nullptr;
	}
	else {
		return data->feeds[index];
	}
}

void CameraServer::add_feed(const Ref<CameraFeed>& p_feed)
{
	ERR_FAIL_COND(p_feed.is_null());
	ERR_FAIL_NULL(data);

	MutexLock lock(_thread_safe_);
	data->feeds.push_back(p_feed);
}

void CameraServer::remove_feed(const Ref<CameraFeed>& p_feed)
{
	ERR_FAIL_COND(p_feed.is_null());
	ERR_FAIL_NULL(data);

	MutexLock lock(_thread_safe_);
	for (int i = 0; i < data->feeds.size(); i++) {
		if (data->feeds[i] == p_feed) {
			data->feeds.remove_at(i);
			break;
		}
	}
}

Ref<CameraFeed> CameraServer::get_feed(int p_index)
{
	ERR_FAIL_NULL_V(data, nullptr);
	ERR_FAIL_COND_V_MSG(!data->monitoring_feeds, nullptr,
		"CameraServer is not actively monitoring feeds; call set_monitoring_feeds(true) first.");

	MutexLock lock(_thread_safe_);
	ERR_FAIL_INDEX_V(p_index, data->feeds.size(), nullptr);

	return data->feeds[p_index];
}

int CameraServer::get_feed_count()
{
	ERR_FAIL_NULL_V(data, 0);
	ERR_FAIL_COND_V_MSG(!data->monitoring_feeds, 0,
		"CameraServer is not actively monitoring feeds; call set_monitoring_feeds(true) first.");

	MutexLock lock(_thread_safe_);
	return data->feeds.size();
}

RID CameraServer::feed_texture(int p_id, CameraServer::FeedImage p_texture)
{
	ERR_FAIL_NULL_V(data, RID());
	ERR_FAIL_COND_V_MSG(!data->monitoring_feeds, RID(),
		"CameraServer is not actively monitoring feeds; call set_monitoring_feeds(true) first.");

	MutexLock lock(_thread_safe_);
	int index = get_feed_index(p_id);
	ERR_FAIL_COND_V(index == -1, RID());

	Ref<CameraFeed> feed = get_feed(index);

	return feed->get_texture(p_texture);
}

#include "servers/display/display_server.h"

int CameraFeed::get_id() const { return id; }

bool CameraFeed::is_active() const { return active; }

void CameraFeed::set_active(bool p_is_active)
{
	if (p_is_active == active) {
		// all good
	}
	else if (p_is_active) {
		// attempt to activate this feed
		if (activate_feed()) {
			active = true;
		}
	}
	else {
		// just deactivate it
		deactivate_feed();
		active = false;
	}
}

String CameraFeed::get_name() const { return name; }

void CameraFeed::set_name(String p_name) { name = p_name; }

int CameraFeed::get_base_width() const { return base_width; }

int CameraFeed::get_base_height() const { return base_height; }

CameraFeed::FeedDataType CameraFeed::get_datatype() const { return datatype; }

CameraFeed::FeedPosition CameraFeed::get_position() const { return position; }

void CameraFeed::set_position(CameraFeed::FeedPosition p_position) { position = p_position; }

Transform2D CameraFeed::get_transform() const { return transform; }

void CameraFeed::set_transform(const Transform2D& p_transform) { transform = p_transform; }

RID CameraFeed::get_texture(CameraServer::FeedImage p_which) { return texture[p_which]; }

uint64_t CameraFeed::get_texture_tex_id(CameraServer::FeedImage p_which)
{
	return Renderer::texture_get_native_handle(texture[p_which]);
}

CameraFeed::CameraFeed()
{
	// initialize our feed
	id = CameraServer::get_free_id();
	base_width = 0;
	base_height = 0;
	name = "???";
	active = false;
	datatype = CameraFeed::FEED_RGB;
	position = CameraFeed::FEED_UNSPECIFIED;
	transform = Transform2D(1.0, 0.0, 0.0, -1.0, 0.0, 1.0);
	texture[CameraServer::FEED_Y_IMAGE] =
		Renderer::texture_2d_placeholder_create();
	texture[CameraServer::FEED_CBCR_IMAGE] =
		Renderer::texture_2d_placeholder_create();
}

CameraFeed::CameraFeed(String p_name, FeedPosition p_position)
{
	// initialize our feed
	id = CameraServer::get_free_id();
	base_width = 0;
	base_height = 0;
	name = p_name;
	active = false;
	datatype = CameraFeed::FEED_NOIMAGE;
	position = p_position;
	transform = Transform2D(1.0, 0.0, 0.0, -1.0, 0.0, 1.0);
	texture[CameraServer::FEED_Y_IMAGE] =
		Renderer::texture_2d_placeholder_create();
	texture[CameraServer::FEED_CBCR_IMAGE] =
		Renderer::texture_2d_placeholder_create();
}

CameraFeed::FeedFormat CameraFeed::get_format() const
{
	return (selected_format >= 0 && selected_format < formats.size()) ? formats[selected_format] : FeedFormat{};
}

void CameraFeed::set_rgb_image(Ref<Image> const&) {}

void CameraFeed::set_ycbcr_images(Ref<Image> const&, Ref<Image> const&) {}

#include "servers/display/display_server.h"
#include "servers/display/display_server.h"
#include "servers/display/display_server.h"

MovieWriter* MovieWriter::writers[MovieWriter::MAX_WRITERS];
uint32_t MovieWriter::writer_count = 0;

MovieWriter::MovieWriter(Format p_format) : format(p_format) {}

void MovieWriter::add_writer(MovieWriter* p_writer)
{
	ERR_FAIL_COND(writer_count == MAX_WRITERS);
	writers[writer_count++] = p_writer;
}

MovieWriter* MovieWriter::find_writer_for_file(const String& p_file)
{
	for (int32_t i = writer_count - 1; i >= 0; i--) {
		if (writers[i]->handles_file(p_file)) {
			return writers[i];
		}
	}
	return nullptr;
}

bool MovieWriter::handles_file(const String& p_path) const
{
	switch (format) {
	case FORMAT_PNG_WAV:
		return p_path.has_extension("png");
	case FORMAT_OGV:
		return p_path.has_extension("ogv");
	case FORMAT_MJPEG:
		return p_path.has_extension("avi");
	}
	return false;
}

void MovieWriter::get_supported_extensions(List<String>* r_extensions) const
{
	switch (format) {
	case FORMAT_PNG_WAV:
		r_extensions->push_back("png");
		break;
	case FORMAT_OGV:
		r_extensions->push_back("ogv");
		break;
	case FORMAT_MJPEG:
		r_extensions->push_back("avi");
		break;
	}
}

String MovieWriter::zeros_str(uint32_t p_index)
{
	char zeros[MAX_TRAILING_ZEROS + 1];
	for (uint32_t i = 0; i < MAX_TRAILING_ZEROS; i++) {
		uint32_t idx = MAX_TRAILING_ZEROS - i - 1;
		uint32_t digit = (p_index / uint32_t(Math::pow(double(10), double(idx)))) % 10;
		zeros[i] = '0' + digit;
	}
	zeros[MAX_TRAILING_ZEROS] = 0;
	return zeros;
}

Error MovieWriter::write_begin(
	const Size2i& p_movie_size, uint32_t p_fps, const String& p_base_path)
{
	switch (format) {
	case FORMAT_OGV:
#if defined(MODULE_THEORA_ENABLED) && defined(TOOLS_ENABLED)
		return _write_begin_ogv(p_movie_size, p_fps, p_base_path);
#else
		return ERR_UNAVAILABLE;
#endif
	case FORMAT_MJPEG:
#if defined(MODULE_JPG_ENABLED)
		return _write_begin_mjpeg(p_movie_size, p_fps, p_base_path);
#else
		return ERR_UNAVAILABLE;
#endif
	case FORMAT_PNG_WAV:
		break;
	}

	base_path = p_base_path.get_basename();
	if (base_path.is_relative_path()) {
		base_path = "res://" + base_path;
	}
	{
		uint32_t idx = 0;
		Ref<DirAccess> d = DirAccess::open(base_path.get_base_dir());
		ERR_FAIL_COND_V(d.is_null(), FAILED);
		String file = base_path.get_file();
		while (true) {
			String path = file + zeros_str(idx) + ".png";
			if (d->remove(path) != OK) {
				break;
			}
			idx++;
		}
	}

	f = FileAccess::open(base_path + ".wav", FileAccess::WRITE_READ);
	ERR_FAIL_COND_V(f.is_null(), ERR_CANT_OPEN);
	fps = p_fps;

	f->store_buffer((const uint8_t*)"RIFF", 4);
	int total_size = 4 + 8 + 16 + 8;
	f->store_32(total_size);
	f->store_buffer((const uint8_t*)"WAVE", 4);
	f->store_buffer((const uint8_t*)"fmt ", 4);

	uint32_t channels = 2;
	switch (speaker_mode) {
	case AudioServer::SPEAKER_MODE_STEREO: channels = 2; break;
	case AudioServer::SPEAKER_SURROUND_31: channels = 4; break;
	case AudioServer::SPEAKER_SURROUND_51: channels = 6; break;
	case AudioServer::SPEAKER_SURROUND_71: channels = 8; break;
	}

	f->store_32(16);
	f->store_16(1);
	f->store_16(channels);
	f->store_32(mix_rate);

	int bits_per_sample = 32;
	int blockalign = bits_per_sample / 8 * channels;
	int bytes_per_sec = mix_rate * blockalign;
	audio_block_size = (mix_rate / fps) * blockalign;

	f->store_32(bytes_per_sec);
	f->store_16(blockalign);
	f->store_16(bits_per_sample);
	f->store_buffer((const uint8_t*)"data", 4);
	f->store_32(0);
	wav_data_size_pos = f->get_position();
	return OK;
}

Error MovieWriter::write_frame(const Ref<Image>& p_image, const int32_t* p_audio_data)
{
	switch (format) {
	case FORMAT_OGV:
#if defined(MODULE_THEORA_ENABLED) && defined(TOOLS_ENABLED)
		return _write_frame_ogv(p_image, p_audio_data);
#else
		return ERR_UNAVAILABLE;
#endif
	case FORMAT_MJPEG:
#if defined(MODULE_JPG_ENABLED)
		return _write_frame_mjpeg(p_image, p_audio_data);
#else
		return ERR_UNAVAILABLE;
#endif
	case FORMAT_PNG_WAV:
		break;
	}

	ERR_FAIL_COND_V(f.is_null(), ERR_UNCONFIGURED);
	Vector<uint8_t> png_buffer = p_image->save_png_to_buffer();
	Ref<FileAccess> fi = FileAccess::open(base_path + zeros_str(frame_count) + ".png", FileAccess::WRITE);
	fi->store_buffer(png_buffer.ptr(), png_buffer.size());
	f->store_buffer((const uint8_t*)p_audio_data, audio_block_size);
	frame_count++;
	return OK;
}

void MovieWriter::write_end()
{
	switch (format) {
	case FORMAT_OGV:
#if defined(MODULE_THEORA_ENABLED) && defined(TOOLS_ENABLED)
		_write_end_ogv();
#endif
		return;
	case FORMAT_MJPEG:
#if defined(MODULE_JPG_ENABLED)
		_write_end_mjpeg();
#endif
		return;
	case FORMAT_PNG_WAV:
		break;
	}

	if (f.is_valid()) {
		uint32_t total_size = 4 + 8 + 16 + 8;
		uint32_t datasize = f->get_position() - wav_data_size_pos;
		f->seek(4);
		f->store_32(total_size + datasize);
		f->seek(0x28);
		f->store_32(datasize);
		f.unref();
	}
}

void MovieWriter::add_frame()
{
	const int movie_time_seconds = Engine::get_frames_drawn() / fps;
	const int frame_remainder = Engine::get_frames_drawn() % fps;
	const String movie_time =
		vformat("%s:%s:%s:%s", String::num(movie_time_seconds / 3600, 0).pad_zeros(2),
			String::num((movie_time_seconds % 3600) / 60, 0).pad_zeros(2),
			String::num(movie_time_seconds % 60, 0).pad_zeros(2),
			String::num(frame_remainder, 0).pad_zeros(2));

	Window* main_window = Window::get_from_id(DisplayServerEnums::MAIN_WINDOW_ID);
	if (main_window) {
		main_window->set_title(vformat("MovieWriter: Frame %d (time: %s) - %s",
			Engine::get_frames_drawn(), movie_time, project_name));
	}

	RID main_vp_rid = Renderer::viewport_find_from_screen_attachment(
		DisplayServerEnums::MAIN_WINDOW_ID);
	RID main_vp_texture = Renderer::viewport_get_texture(main_vp_rid);
	Ref<Image> vp_tex = Renderer::texture_2d_get(main_vp_texture);

	if (vp_tex->get_size() != movie_size) {
		// Resize the texture to the output resolution if it differs from the current viewport size.
		// This ensures all frames have the same resolution, as not all video formats and players
		// support resolution changes during playback.

		const float src_aspect = vp_tex->get_size().aspect();
		const float dst_aspect = movie_size.aspect();

		int crop_width = vp_tex->get_size().width;
		int crop_height = vp_tex->get_size().height;
		int crop_x = 0;
		int crop_y = 0;

		// If the aspect ratio differs, crop the image to cover the base resolution's aspect ratio
		// in a way similar to `TextureRect.STRETCH_KEEP_ASPECT_COVERED`.
		if (src_aspect > dst_aspect) {
			// Source is wider, crop horizontally.
			crop_width = int(vp_tex->get_size().height * dst_aspect);
			crop_x = (vp_tex->get_size().width - crop_width) / 2;
			vp_tex->crop_from_point(crop_x, crop_y, crop_width, crop_height);
		}
		else if (src_aspect < dst_aspect) {
			// Source is taller, crop vertically.
			crop_height = int(vp_tex->get_size().width / dst_aspect);
			crop_y = (vp_tex->get_size().height - crop_height) / 2;
			vp_tex->crop_from_point(crop_x, crop_y, crop_width, crop_height);
		}

		vp_tex->resize(movie_size.width, movie_size.height, Image::INTERPOLATE_BILINEAR);
	}

	if (Renderer::viewport_is_using_hdr_2d(main_vp_rid)) {
		vp_tex->convert(Image::FORMAT_RGBA8);
		vp_tex->linear_to_srgb();
	}

	Renderer::viewport_set_measure_render_time(main_vp_rid, true);
	cpu_time +=
		Renderer::viewport_get_measured_render_time_cpu(main_vp_rid);
	cpu_time += Renderer::get_frame_setup_time_cpu();
	gpu_time +=
		Renderer::viewport_get_measured_render_time_gpu(main_vp_rid);

	AudioDriverManager::get_dummy_driver()->mix_audio(mix_rate / fps, audio_mix_buffer.ptr());

	uint64_t encoding_start_usec = Time::get_ticks_usec();
	write_frame(vp_tex, audio_mix_buffer.ptr());
	uint64_t encoding_end_usec = Time::get_ticks_usec();
	encoding_time_usec += encoding_end_usec - encoding_start_usec;
}

void MovieWriter::end() { write_end(); }

#include "servers/display/display_server.h"
#include "servers/display/display_server.h"
#include "servers/display/display_server.h"
#include "servers/display/display_server.h"

#ifdef TOOLS_ENABLED
#define MARK_EDITED this->obj->set_edited(true);
#else
#define MARK_EDITED
#endif

#ifdef DEBUG_ENABLED
void AudioDriver::start_counting_ticks() { prof_ticks.set(OS::get_ticks_usec()); }

void AudioDriver::stop_counting_ticks()
{
	prof_time.add(OS::get_ticks_usec() - prof_ticks.get());
}
#endif // DEBUG_ENABLED

void AudioDriver::audio_server_process(int p_frames, int32_t* p_buffer, bool p_update_mix_time)
{
	if (p_update_mix_time) {
		update_mix_time(p_frames);
	}

	if (AudioServer::is_initialized()) {
		AudioServer::_driver_process(p_frames, p_buffer);
	}
}

void AudioDriver::update_mix_time(int p_frames)
{
	_last_mix_frames = p_frames;
	if (OS::is_initialized()) {
		_last_mix_time = OS::get_ticks_usec();
	}
}

double AudioDriver::get_time_since_last_mix()
{
	lock();
	uint64_t last_mix_time = _last_mix_time;
	unlock();
	return (OS::get_ticks_usec() - last_mix_time) / 1000000.0;
}

double AudioDriver::get_time_to_next_mix()
{
	lock();
	uint64_t last_mix_time = _last_mix_time;
	uint64_t last_mix_frames = _last_mix_frames;
	unlock();
	double total = (OS::get_ticks_usec() - last_mix_time) / 1000000.0;
	double mix_buffer = last_mix_frames / (double)get_mix_rate();
	return mix_buffer - total;
}

void AudioDriver::input_buffer_init(int driver_buffer_frames)
{
	const int input_buffer_channels = 2;
	input_buffer.resize(driver_buffer_frames * input_buffer_channels * 4);
	input_position = 0;
	input_size = 0;
}

void AudioDriver::input_buffer_write(int32_t sample)
{
	if ((int)input_position < input_buffer.size()) {
		input_buffer.write[input_position++] = sample;
		if ((int)input_position >= input_buffer.size()) {
			input_position = 0;
		}
		if ((int)input_size < input_buffer.size()) {
			input_size++;
		}
	}
	else {
		// This protection was added in GH-26505 due to a "possible crash".
		// This cannot have happened unless two non-locked threads entered function simultaneously,
		// which was possible when multiple calls to `AudioDriver::input_start()` did not raise an
		// error condition.
		WARN_PRINT("input_buffer_write: Invalid input_position=" + itos(input_position) +
				   " input_buffer.size()=" + itos(input_buffer.size()));
	}
}

AudioDriver::SpeakerMode AudioDriver::get_speaker_mode_by_total_channels(int p_channels) const
{
	switch (p_channels) {
	case 4:
		return SPEAKER_SURROUND_31;
	case 6:
		return SPEAKER_SURROUND_51;
	case 8:
		return SPEAKER_SURROUND_71;
	}

	// Default to STEREO
	return SPEAKER_MODE_STEREO;
}

int AudioDriver::get_total_channels_by_speaker_mode(AudioDriver::SpeakerMode p_mode) const
{
	switch (p_mode) {
	case SPEAKER_MODE_STEREO:
		return 2;
	case SPEAKER_SURROUND_31:
		return 4;
	case SPEAKER_SURROUND_51:
		return 6;
	case SPEAKER_SURROUND_71:
		return 8;
	}

	ERR_FAIL_V(2);
}

PackedStringArray AudioDriver::get_output_device_list()
{
	PackedStringArray list;

	list.push_back("Default");

	return list;
}

String AudioDriver::get_output_device() { return "Default"; }

PackedStringArray AudioDriver::get_input_device_list()
{
	PackedStringArray list;

	list.push_back("Default");

	return list;
}

AudioDriver AudioDriverManager::dummy_driver;
AudioDriver* AudioDriverManager::drivers[AudioDriverManager::MAX_DRIVERS] = {
	&AudioDriverManager::dummy_driver,
};
int AudioDriverManager::driver_count = 1;
AudioDriver* AudioDriverManager::active_driver = &AudioDriverManager::dummy_driver;

void AudioDriverManager::add_driver(AudioDriver* p_driver)
{
	ERR_FAIL_COND(driver_count >= MAX_DRIVERS);
	drivers[driver_count - 1] = p_driver;

	// Last driver is always our dummy driver
	drivers[driver_count++] = &AudioDriverManager::dummy_driver;
}

int AudioDriverManager::get_driver_count() { return driver_count; }

AudioDriver* AudioDriverManager::get_driver(int p_driver)
{
	ERR_FAIL_INDEX_V(p_driver, driver_count, nullptr);
	return drivers[p_driver];
}

void AudioDriverManager::set_active_driver(AudioDriver* p_driver)
{
	active_driver = p_driver ? p_driver : &dummy_driver;
}

void AudioServer::_driver_process(int p_frames, int32_t* p_buffer)
{
	data->mix_count++;
	int todo = p_frames;

#ifdef DEBUG_ENABLED
	uint64_t prof_ticks = OS::get_ticks_usec();
#endif

	if (data->channel_count != get_channel_count()) {
		// Amount of channels changed due to a output_device change
		// reinitialize the buses channels and buffers
		init_channels_and_buffers();
	}

	ERR_FAIL_COND_MSG(data->buses.is_empty() && todo, "AudioServer bus count is less than 1.");
	while (todo) {
		if (data->to_mix == 0) {
			_mix_step();
		}

		int to_copy = MIN(data->to_mix, todo);

		Bus* master = data->buses[0];

		int from = data->buffer_size - data->to_mix;
		int from_buf = p_frames - todo;

		// master master, send to output
		int cs = std::get<5>(*master).size();

		// Take away 1 from the stride, as we are manually incrementing by 1 for stereo.
		uintptr_t stride_minus_one = (cs * 2) - 1;

		for (int k = 0; k < cs; k++) {
			// The destination start for data will be the same in all cases.
			int32_t* dest = &p_buffer[from_buf * (cs * 2) + (k * 2)];

#ifdef DEBUG_ENABLED
			if (!data->debug_mute && std::get<1>(std::get<5>(*master)[k])) {
#else
			if (std::get<1>(std::get<5>(*master)[k])) {
#endif // DEBUG_ENABLED
				const AudioFrame* buf = std::get<3>(std::get<5>(*master)[k]).ptr();

				for (int j = 0; j < to_copy; j++) {
					float l = CLAMP(buf[from + j].left, -1.0, 1.0);
					int32_t vl = l * ((1 << 20) - 1);
					int32_t vl2 = (vl < 0 ? -1 : 1) * (Math::abs(vl) << 11);
					*dest = vl2;
					dest++;

					float r = CLAMP(buf[from + j].right, -1.0, 1.0);
					int32_t vr = r * ((1 << 20) - 1);
					int32_t vr2 = (vr < 0 ? -1 : 1) * (Math::abs(vr) << 11);
					*dest = vr2;
					dest += stride_minus_one;
				}

			}
			else {
				// Bizarrely, profiling indicates that detecting the common case of cs == 1,
				// k == 0, and using memset is SLOWER than setting them individually.
				// Perhaps it gets optimized to a faster instruction than memset.
				for (int j = 0; j < to_copy; j++) {
					*dest = 0;
					dest++;
					*dest = 0;
					dest += stride_minus_one;
				}
			}
		}

		todo -= to_copy;
		data->to_mix -= to_copy;
	}

#ifdef DEBUG_ENABLED
	data->prof_time.add(OS::get_ticks_usec() - prof_ticks);
#endif
}

void AudioServer::_mix_step()
{
	bool solo_mode = false;

	for (int i = 0; i < data->buses.size(); i++) {
		Bus* bus = data->buses[i];
		std::get<9>(*bus) = i; // might be moved around by editor, so..
		for (int k = 0; k < std::get<5>(*bus).size(); k++) {
			std::get<0>(std::get<5>(*bus).write[k]) = false;
		}

		if (std::get<1>(*bus)) {
			// solo chain
			solo_mode = true;
			std::get<4>(*bus) = true;
			do {
				if (bus != data->buses[0]) {
					// everything has a send save for master bus
					if (!data->bus_map.has(std::get<8>(*bus))) {
						bus = data->buses[0]; // send to master
					}
					else {
						int prev_index_cache = std::get<9>(*bus);
						bus = data->bus_map[std::get<8>(*bus)];
						if (prev_index_cache >= std::get<9>(*bus)) { // invalid, send to master
							bus = data->buses[0];
						}
					}

					std::get<4>(*bus) = true;
				}
				else {
					bus = nullptr;
				}

			} while (bus);
		}
		else {
			std::get<4>(*bus) = false;
		}
	}
	// This is legacy code from 3.x that allows video players and other audio sources that do not
	// implement AudioStreamPlayback to output audio.
	for (CallbackItem* ci : data->mix_callback_list) {
		ci->first(ci->second);
	}

	// Main mixing loop for audio streams.
	// The basic idea here is to copy the samples returned by the AudioStreamPlayback's mix function
	// into the audio buffers,
	//  while always maintaining a lookahead buffer of size LOOKAHEAD_BUFFER_SIZE to allow fade-outs
	//  for sudden stoppages.
	for (AudioStreamPlaybackListNode* playback : data->playback_list) {
		// Paused streams are no-ops. Don't even mix audio from the stream playback.
		if (playback->state.load() == AudioStreamPlaybackListNode::PAUSED) {
			continue;
		}

		if (playback->stream_playback->get_is_sample()) {
			continue;
		}

		// If `fading_out` is true, we're in the process of fading out the stream playback.
		// TODO: Currently this sets the volume of the stream to 0 which creates a linear
		// interpolation between its previous volume and silence.
		//  A more punchy option for fading out could be to just use the lookahead buffer.
		bool fading_out =
			playback->state.load() == AudioStreamPlaybackListNode::FADE_OUT_TO_DELETION ||
			playback->state.load() == AudioStreamPlaybackListNode::FADE_OUT_TO_PAUSE;

		AudioFrame* buf = data->mix_buffer.ptrw();

		// Copy the old contents of the lookahead buffer into the beginning of the mix buffer.
		for (int i = 0; i < LOOKAHEAD_BUFFER_SIZE; i++) {
			buf[i] = playback->lookahead[i];
		}

		// Mix the audio stream.
		unsigned int mixed_frames = playback->stream_playback->mix(
			&buf[LOOKAHEAD_BUFFER_SIZE], playback->pitch_scale.get(), data->buffer_size);

		if (data->tag_used_audio_streams && playback->stream_playback->is_playing()) {
			playback->stream_playback->tag_used_streams();
		}

		// Check to see if the stream has run out of samples.
		if (mixed_frames != data->buffer_size) {
			// We know we have at least the size of our lookahead buffer for fade-out purposes.

			float fadeout_base = 0.94;
			float fadeout_coefficient = 1;
			static_assert(LOOKAHEAD_BUFFER_SIZE == 64,
				"Update fadeout_base and comment here if you change LOOKAHEAD_BUFFER_SIZE.");
			// 0.94 ^ 64 = 0.01906. There might still be a pop but it'll be way better than if we
			// didn't do this.
			for (unsigned int idx = mixed_frames; idx < data->buffer_size; idx++) {
				fadeout_coefficient *= fadeout_base;
				buf[idx] *= fadeout_coefficient;
			}
			AudioStreamPlaybackListNode::PlaybackState new_state;
			new_state = AudioStreamPlaybackListNode::AWAITING_DELETION;
			playback->state.store(new_state);
		}
		else {
			// Move the last little bit of what we just mixed into our lookahead buffer for the next
			// call to _mix_step.
			for (int i = 0; i < LOOKAHEAD_BUFFER_SIZE; i++) {
				playback->lookahead[i] = buf[data->buffer_size + i];
			}
		}

		// Get the bus details for this playback. This contains information about which buses the
		// playback is assigned to and the volume of the playback on each bus.
		AudioStreamPlaybackBusDetails* bus_details_ptr = playback->bus_details.load();
		ERR_FAIL_NULL(bus_details_ptr);
		// Make a copy of the bus details so we can modify it without worrying about other threads.
		AudioStreamPlaybackBusDetails bus_details = *bus_details_ptr;

		// Mix to any active buses.
		for (int idx = 0; idx < MAX_BUSES_PER_PLAYBACK; idx++) {
			if (!bus_details.first[idx]) {
				continue;
			}
			// This is the AudioServer-internal index of the bus we're mixing to in this step of the
			// loop. Not to be confused with `idx` which is an index into
			// `AudioStreamPlaybackBusDetails` member var arrays.
			int bus_idx = thread_find_bus_index(bus_details.second.first[idx]);

			// It's important to know whether or not this bus was active in the previous mix step of
			// this stream. If it was, we need to perform volume interpolation to avoid pops.
			int prev_bus_idx = -1;
			for (int search_idx = 0; search_idx < MAX_BUSES_PER_PLAYBACK; search_idx++) {
				if (!playback->prev_bus_details->first[search_idx]) {
					continue;
				}
				// If the Strings of the buses match, we've found the previous bus index. This
				// indicates that this playback mixed to `prev_bus_details->second.first[prev_bus_index]` in
				// the previous mix step, which gives us a way to look up the playback's previous
				// volume.
				if (playback->prev_bus_details->second.first[search_idx].hash() ==
					bus_details.second.first[idx].hash()) {
					prev_bus_idx = search_idx;
					break;
				}
			}

			// It's now time to mix to the bus. We do this by going through each channel of the bus
			// and mixing to it.
			//  The channels correspond to output channels of the audio device, e.g. stereo or 5.1.
			//  To reduce needless nesting, this is done with a helper method named
			//  `_mix_step_for_channel`.
			for (int channel_idx = 0; channel_idx < data->channel_count; channel_idx++) {
				AudioFrame* channel_buf = thread_get_channel_mix_buffer(bus_idx, channel_idx);
				// TODO: This `fading_out` check could be replaced with with an exponential fadeout
				// of the samples from the lookahead buffer for more punchy results.
				if (fading_out) {
					bus_details.second.second[idx][channel_idx] = AudioFrame(0, 0);
				}
				AudioFrame channel_vol = bus_details.second.second[idx][channel_idx];

				// If this bus was not active in the previous mix step, we want to start playback at
				// the full volume to avoid crushing transients.
				AudioFrame prev_channel_vol = channel_vol;
				// If this bus was active in the previous mix step, we need to interpolate between
				// the previous volume and the current volume to avoid pops. Set
				// `prev_channel_volume` accordingly.
				if (prev_bus_idx != -1) {
					prev_channel_vol =
						playback->prev_bus_details->second.second[prev_bus_idx][channel_idx];
				}
				_mix_step_for_channel(channel_buf, buf, prev_channel_vol, channel_vol,
					playback->attenuation_filter_cutoff_hz.get(), playback->highshelf_gain.get(),
					&playback->filter_process[channel_idx * 2],
					&playback->filter_process[channel_idx * 2 + 1]);
			}
		}

		// Now go through and fade-out any buses that were being played to previously that we missed
		// by going through current data.
		for (int idx = 0; idx < MAX_BUSES_PER_PLAYBACK; idx++) {
			if (!playback->prev_bus_details->first[idx]) {
				continue;
			}
			int bus_idx = thread_find_bus_index(playback->prev_bus_details->second.first[idx]);

			int current_bus_idx = -1;
			for (int search_idx = 0; search_idx < MAX_BUSES_PER_PLAYBACK; search_idx++) {
				if (bus_details.second.first[search_idx] == playback->prev_bus_details->second.first[idx]) {
					current_bus_idx = search_idx;
				}
			}
			if (current_bus_idx != -1) {
				// If we found a corresponding bus in the current bus assignments, we've already
				// mixed to this bus.
				continue;
			}

			for (int channel_idx = 0; channel_idx < data->channel_count; channel_idx++) {
				AudioFrame* channel_buf = thread_get_channel_mix_buffer(bus_idx, channel_idx);
				AudioFrame prev_channel_vol = playback->prev_bus_details->second.second[idx][channel_idx];
				// Fade out to silence. This could be replaced with an exponential fadeout of the
				// samples from the lookahead buffer for more punchy results.
				_mix_step_for_channel(channel_buf, buf, prev_channel_vol, AudioFrame(0, 0),
					playback->attenuation_filter_cutoff_hz.get(), playback->highshelf_gain.get(),
					&playback->filter_process[channel_idx * 2],
					&playback->filter_process[channel_idx * 2 + 1]);
			}
		}

		// Copy the bus details we mixed with to the previous bus details to maintain volume ramps.
		for (int i = 0; i < MAX_BUSES_PER_PLAYBACK; i++) {
			playback->prev_bus_details->first[i] = bus_details.first[i];
		}
		for (int i = 0; i < MAX_BUSES_PER_PLAYBACK; i++) {
			playback->prev_bus_details->second.first[i] = bus_details.second.first[i];
		}
		for (int i = 0; i < MAX_BUSES_PER_PLAYBACK; i++) {
			for (int j = 0; j < MAX_CHANNELS_PER_BUS; j++) {
				playback->prev_bus_details->second.second[i][j] = bus_details.second.second[i][j];
			}
		}

		switch (playback->state.load()) {
		case AudioStreamPlaybackListNode::AWAITING_DELETION:
		case AudioStreamPlaybackListNode::FADE_OUT_TO_DELETION:
			// Remove the playback from the list.
			_delete_stream_playback_list_node(playback);
			break;
		case AudioStreamPlaybackListNode::FADE_OUT_TO_PAUSE: {
			// Pause the stream.
			playback->state.store(AudioStreamPlaybackListNode::PAUSED);
		} break;
		case AudioStreamPlaybackListNode::PLAYING:
		case AudioStreamPlaybackListNode::PAUSED:
			// No-op!
			break;
		}
	}

	// Now that all of the buses have their audio sources mixed into them, we can process the
	// effects and bus sends.
	for (int i = data->buses.size() - 1; i >= 0; i--) {
		Bus* bus = data->buses[i];

		for (int k = 0; k < std::get<5>(*bus).size(); k++) {
			if (std::get<1>(std::get<5>(*bus)[k]) && !std::get<0>(std::get<5>(*bus)[k])) {
				// Buffer was not used, but it's still active, so it must be cleaned.
				AudioFrame* buf = std::get<3>(std::get<5>(*bus).write[k]).ptrw();

				for (uint32_t j = 0; j < data->buffer_size; j++) {
					buf[j] = AudioFrame(0, 0);
				}
			}
		}

		// Process effects.
		if (!std::get<3>(*bus)) {
			for (int j = 0; j < std::get<6>(*bus).size(); j++) {
				if (!std::get<1>(std::get<6>(*bus)[j])) {
					continue;
				}

#ifdef DEBUG_ENABLED
				uint64_t ticks = OS::get_ticks_usec();
#endif

				for (int k = 0; k < std::get<5>(*bus).size(); k++) {
					if (!(std::get<1>(std::get<5>(*bus)[k]) ||
							std::get<4>(std::get<5>(*bus)[k])[j]->process_silence())) {
						continue;
					}
					std::get<4>(std::get<5>(*bus).write[k]).write[j]->process(
						std::get<3>(std::get<5>(*bus)[k]).ptr(), data->temp_buffer.write[k].ptrw(), data->buffer_size);
				}

				// Swap buffers, so internal buffer always has the right data.
				for (int k = 0; k < std::get<5>(*bus).size(); k++) {
					if (!(std::get<1>(std::get<5>(*data->buses[i])[k]) ||
							std::get<4>(std::get<5>(*bus)[k])[j]->process_silence())) {
						continue;
					}
					SWAP(std::get<3>(std::get<5>(*bus).write[k]), data->temp_buffer.write[k]);
				}

#ifdef DEBUG_ENABLED
				std::get<2>(std::get<6>(*bus).write[j]) += OS::get_ticks_usec() - ticks;
#endif
			}
		}

		// Process send.

		Bus* send = nullptr;

		if (i > 0) {
			// Everything has a send except for the master bus.
			if (!data->bus_map.has(std::get<8>(*bus))) {
				send = data->buses[0];
			}
			else {
				send = data->bus_map[std::get<8>(*bus)];
				if (std::get<9>(*send) >= std::get<9>(*bus)) { // Invalid, send to master.
					send = data->buses[0];
				}
			}
		}

		for (int k = 0; k < std::get<5>(*bus).size(); k++) {
			if (!std::get<1>(std::get<5>(*bus)[k])) {
				std::get<2>(std::get<5>(*bus).write[k]) =
					AudioFrame(AUDIO_MIN_PEAK_DB, AUDIO_MIN_PEAK_DB);
				continue;
			}

			AudioFrame* buf = std::get<3>(std::get<5>(*bus).write[k]).ptrw();

			AudioFrame peak = AudioFrame(0, 0);

			float volume = Math::db_to_linear(std::get<7>(*bus));

			if (solo_mode) {
				if (!std::get<4>(*bus)) {
					volume = 0.0;
				}
			}
			else {
				if (std::get<2>(*bus)) {
					volume = 0.0;
				}
			}

			// Apply volume and compute peak.
			for (uint32_t j = 0; j < data->buffer_size; j++) {
				buf[j] *= volume;

				float l = Math::abs(buf[j].left);
				if (l > peak.left) {
					peak.left = l;
				}
				float r = Math::abs(buf[j].right);
				if (r > peak.right) {
					peak.right = r;
				}
			}

			std::get<2>(std::get<5>(*bus).write[k]) =
				AudioFrame(Math::linear_to_db(peak.left + AUDIO_PEAK_OFFSET),
					Math::linear_to_db(peak.right + AUDIO_PEAK_OFFSET));

			if (!std::get<0>(std::get<5>(*bus)[k])) {
				// See if any audio is contained, because channel was not used.

				if (MAX(peak.right, peak.left) > Math::db_to_linear(data->channel_disable_threshold_db)) {
					std::get<5>(std::get<5>(*bus).write[k]) = data->mix_frames;
				}
				else if (data->mix_frames - std::get<5>(std::get<5>(*bus)[k]) >
						   data->channel_disable_frames) {
					std::get<1>(std::get<5>(*bus).write[k]) = false;
					continue; // went inactive, don't mix.
				}
			}

			if (send) {
				// If not master bus, send.
				AudioFrame* target_buf = thread_get_channel_mix_buffer(std::get<9>(*send), k);

				for (uint32_t j = 0; j < data->buffer_size; j++) {
					target_buf[j] += buf[j];
				}
			}
		}
	}

	data->mix_frames += data->buffer_size;
	data->to_mix = data->buffer_size;
}

void AudioServer::_mix_step_for_channel(AudioFrame* p_out_buf, AudioFrame* p_source_buf,
	AudioFrame p_vol_start, AudioFrame p_vol_final, float p_attenuation_filter_cutoff_hz,
	float p_highshelf_gain, AudioFilterSW::Processor* p_processor_l,
	AudioFilterSW::Processor* p_processor_r)
{
	// TODO: In the future it could be nice to replace all of these hardcoded effects with something
	// a bit cleaner and more flexible, but for now this is what we do to support 3D audio players.
	if (p_highshelf_gain != 0) {
		AudioFilterSW filter;
		filter.set_mode(AudioFilterSW::HIGHSHELF);
		filter.set_sampling_rate(AudioServer::get_mix_rate());
		filter.set_cutoff(p_attenuation_filter_cutoff_hz);
		filter.set_resonance(1);
		filter.set_stages(1);
		filter.set_gain(p_highshelf_gain);

		ERR_FAIL_NULL(p_processor_l);
		ERR_FAIL_NULL(p_processor_r);

		bool is_just_started = p_vol_start.left == 0 && p_vol_start.right == 0;
		p_processor_l->set_filter(&filter, /* clear_history= */ is_just_started);
		p_processor_l->update_coeffs(data->buffer_size);
		p_processor_r->set_filter(&filter, /* clear_history= */ is_just_started);
		p_processor_r->update_coeffs(data->buffer_size);

		for (unsigned int frame_idx = 0; frame_idx < data->buffer_size; frame_idx++) {
			// TODO: Make lerp speed buffer-size-invariant if buffer_size ever becomes a project
			// setting to avoid very small buffer sizes causing pops due to too-fast lerps.
			float lerp_param = (float)frame_idx / data->buffer_size;
			AudioFrame vol = p_vol_final * lerp_param + (1 - lerp_param) * p_vol_start;
			AudioFrame mixed = vol * p_source_buf[frame_idx];
			p_processor_l->process_one_interp(mixed.left);
			p_processor_r->process_one_interp(mixed.right);
			p_out_buf[frame_idx] += mixed;
		}

	}
	else {
		for (unsigned int frame_idx = 0; frame_idx < data->buffer_size; frame_idx++) {
			// TODO: Make lerp speed buffer-size-invariant if buffer_size ever becomes a project
			// setting to avoid very small buffer sizes causing pops due to too-fast lerps.
			float lerp_param = (float)frame_idx / data->buffer_size;
			p_out_buf[frame_idx] += (p_vol_final * lerp_param + (1 - lerp_param) * p_vol_start) *
									p_source_buf[frame_idx];
		}
	}
}

AudioServer::AudioStreamPlaybackListNode* AudioServer::_find_playback_list_node(
	Ref<AudioStreamPlayback> p_playback)
{
	for (AudioStreamPlaybackListNode* playback_list_node : data->playback_list) {
		if (playback_list_node->stream_playback == p_playback) {
			return playback_list_node;
		}
	}
	return nullptr;
}

void AudioServer::_delete_stream_playback(Ref<AudioStreamPlayback> p_playback)
{
	ERR_FAIL_COND(p_playback.is_null());
	AudioStreamPlaybackListNode* playback_node = _find_playback_list_node(p_playback);
	if (playback_node) {
		_delete_stream_playback_list_node(playback_node);
	}
}

void AudioServer::_delete_stream_playback_list_node(AudioStreamPlaybackListNode* p_playback_node)
{
	// Remove the playback from the list, registering a destructor to be run on the main thread.
	data->playback_list.erase(p_playback_node, [](AudioStreamPlaybackListNode* p) {
		delete p->prev_bus_details;
		delete p->bus_details.load();
		p->stream_playback.unref();
		delete p;
	});
}

bool AudioServer::thread_has_channel_mix_buffer(int p_bus, int p_buffer)
{
	if (p_bus < 0 || p_bus >= data->buses.size()) {
		return false;
	}
	if (p_buffer < 0 || p_buffer >= std::get<5>(*data->buses[p_bus]).size()) {
		return false;
	}
	return true;
}

AudioFrame* AudioServer::thread_get_channel_mix_buffer(int p_bus, int p_buffer)
{
	ERR_FAIL_INDEX_V(p_bus, data->buses.size(), nullptr);
	ERR_FAIL_INDEX_V(p_buffer, std::get<5>(*data->buses[p_bus]).size(), nullptr);

	AudioFrame* buf_data = std::get<3>(std::get<5>(*data->buses.write[p_bus]).write[p_buffer]).ptrw();

	if (!std::get<0>(std::get<5>(*data->buses[p_bus])[p_buffer])) {
		std::get<0>(std::get<5>(*data->buses.write[p_bus]).write[p_buffer]) = true;
		std::get<1>(std::get<5>(*data->buses.write[p_bus]).write[p_buffer]) = true;
		std::get<5>(std::get<5>(*data->buses.write[p_bus]).write[p_buffer]) = data->mix_frames;
		for (uint32_t i = 0; i < data->buffer_size; i++) {
			buf_data[i] = AudioFrame(0, 0);
		}
	}

	return buf_data;
}

int AudioServer::thread_get_mix_buffer_size() { return data->buffer_size; }

int AudioServer::thread_find_bus_index(const String& p_name)
{
	if (data->bus_map.has(p_name)) {
		return std::get<9>(*data->bus_map[p_name]);
	}
	else {
		return 0;
	}
}

#ifdef DEBUG_ENABLED
void AudioServer::set_debug_mute(bool p_mute) { data->debug_mute = p_mute; }

bool AudioServer::get_debug_mute() { return data->debug_mute; }
#endif // DEBUG_ENABLED

int AudioServer::get_bus_count() { return data->buses.size(); }

String AudioServer::get_bus_name(int p_bus)
{
	ERR_FAIL_INDEX_V(p_bus, data->buses.size(), String());
	return std::get<0>(*data->buses[p_bus]);
}

int AudioServer::get_bus_index(const String& p_bus_name)
{
	for (int i = 0; i < data->buses.size(); ++i) {
		if (std::get<0>(*data->buses[i]) == p_bus_name) {
			return i;
		}
	}
	return -1;
}

float AudioServer::get_bus_volume_db(int p_bus)
{
	ERR_FAIL_INDEX_V(p_bus, data->buses.size(), 0);
	return std::get<7>(*data->buses[p_bus]);
}

void AudioServer::set_bus_volume_linear(int p_bus, float p_volume_linear)
{
	set_bus_volume_db(p_bus, Math::linear_to_db(p_volume_linear));
}

float AudioServer::get_bus_volume_linear(int p_bus)
{
	return Math::db_to_linear(get_bus_volume_db(p_bus));
}

int AudioServer::get_bus_channels(int p_bus)
{
	ERR_FAIL_INDEX_V(p_bus, data->buses.size(), 0);
	return std::get<5>(*data->buses[p_bus]).size();
}

String AudioServer::get_bus_send(int p_bus)
{
	ERR_FAIL_INDEX_V(p_bus, data->buses.size(), String());
	return std::get<8>(*data->buses[p_bus]);
}

bool AudioServer::is_bus_solo(int p_bus)
{
	ERR_FAIL_INDEX_V(p_bus, data->buses.size(), false);

	return std::get<1>(*data->buses[p_bus]);
}

bool AudioServer::is_bus_mute(int p_bus)
{
	ERR_FAIL_INDEX_V(p_bus, data->buses.size(), false);

	return std::get<2>(*data->buses[p_bus]);
}

bool AudioServer::is_bus_bypassing_effects(int p_bus)
{
	ERR_FAIL_INDEX_V(p_bus, data->buses.size(), false);

	return std::get<3>(*data->buses[p_bus]);
}

int AudioServer::get_bus_effect_count(int p_bus)
{
	ERR_FAIL_INDEX_V(p_bus, data->buses.size(), 0);

	return std::get<6>(*data->buses[p_bus]).size();
}

Ref<AudioEffectInstance> AudioServer::get_bus_effect_instance(
	int p_bus, int p_effect, int p_channel)
{
	ERR_FAIL_INDEX_V(p_bus, data->buses.size(), Ref<AudioEffectInstance>());
	ERR_FAIL_INDEX_V(p_effect, std::get<6>(*data->buses[p_bus]).size(), Ref<AudioEffectInstance>());
	ERR_FAIL_INDEX_V(p_channel, std::get<5>(*data->buses[p_bus]).size(), Ref<AudioEffectInstance>());

	return std::get<4>(std::get<5>(*data->buses[p_bus])[p_channel])[p_effect];
}

Ref<AudioEffect> AudioServer::get_bus_effect(int p_bus, int p_effect)
{
	ERR_FAIL_INDEX_V(p_bus, data->buses.size(), Ref<AudioEffect>());
	ERR_FAIL_INDEX_V(p_effect, std::get<6>(*data->buses[p_bus]).size(), Ref<AudioEffect>());

	return std::get<0>(std::get<6>(*data->buses[p_bus])[p_effect]);
}

bool AudioServer::is_bus_effect_enabled(int p_bus, int p_effect)
{
	ERR_FAIL_INDEX_V(p_bus, data->buses.size(), false);
	ERR_FAIL_INDEX_V(p_effect, std::get<6>(*data->buses[p_bus]).size(), false);
	return std::get<1>(std::get<6>(*data->buses[p_bus])[p_effect]);
}

float AudioServer::get_bus_peak_volume_left_db(int p_bus, int p_channel)
{
	ERR_FAIL_INDEX_V(p_bus, data->buses.size(), 0);
	ERR_FAIL_INDEX_V(p_channel, std::get<5>(*data->buses[p_bus]).size(), 0);

	return std::get<2>(std::get<5>(*data->buses[p_bus])[p_channel]).left;
}

float AudioServer::get_bus_peak_volume_right_db(int p_bus, int p_channel)
{
	ERR_FAIL_INDEX_V(p_bus, data->buses.size(), 0);
	ERR_FAIL_INDEX_V(p_channel, std::get<5>(*data->buses[p_bus]).size(), 0);

	return std::get<2>(std::get<5>(*data->buses[p_bus])[p_channel]).right;
}

bool AudioServer::is_bus_channel_active(int p_bus, int p_channel)
{
	ERR_FAIL_INDEX_V(p_bus, data->buses.size(), false);
	ERR_FAIL_INDEX_V(p_channel, std::get<5>(*data->buses[p_bus]).size(), false);

	return std::get<1>(std::get<5>(*data->buses[p_bus])[p_channel]);
}

void AudioServer::set_playback_speed_scale(float p_scale)
{
	ERR_FAIL_COND(p_scale <= 0);

	data->playback_speed_scale = p_scale;
}

float AudioServer::get_playback_speed_scale() { return data->playback_speed_scale; }

void AudioServer::start_playback_stream(Ref<AudioStreamPlayback> p_playback,
	const String& p_bus, Vector<AudioFrame> p_volume_db_vector, float p_start_time,
	float p_pitch_scale)
{
	ERR_FAIL_COND(p_playback.is_null());

	HashMap<String, Vector<AudioFrame>> map;
	map[p_bus] = p_volume_db_vector;

	start_playback_stream(p_playback, map, p_start_time, p_pitch_scale);
}

void AudioServer::start_playback_stream(Ref<AudioStreamPlayback> p_playback,
	const HashMap<String, Vector<AudioFrame>>& p_bus_volumes, float p_start_time,
	float p_pitch_scale, float p_highshelf_gain, float p_attenuation_cutoff_hz)
{
	ERR_FAIL_COND(p_playback.is_null());

	AudioStreamPlaybackListNode* playback_node = new AudioStreamPlaybackListNode();
	playback_node->stream_playback = p_playback;
	playback_node->stream_playback->start(p_start_time);

	AudioStreamPlaybackBusDetails* new_bus_details = new AudioStreamPlaybackBusDetails();
	int idx = 0;
	for (KeyValue<String, Vector<AudioFrame>> pair : p_bus_volumes) {
		if (pair.value.size() < data->channel_count || pair.value.size() != MAX_CHANNELS_PER_BUS) {
			delete playback_node;
			delete new_bus_details;
			ERR_FAIL();
		}

		new_bus_details->first[idx] = true;
		new_bus_details->second.first[idx] = pair.key;
		for (int channel_idx = 0; channel_idx < MAX_CHANNELS_PER_BUS; channel_idx++) {
			new_bus_details->second.second[idx][channel_idx] = pair.value[channel_idx];
		}
		idx++;
	}
	playback_node->bus_details.store(new_bus_details);
	playback_node->prev_bus_details = new AudioStreamPlaybackBusDetails();

	playback_node->pitch_scale.set(p_pitch_scale);
	playback_node->highshelf_gain.set(p_highshelf_gain);
	playback_node->attenuation_filter_cutoff_hz.set(p_attenuation_cutoff_hz);

	memset(playback_node->prev_bus_details->second.second.data(), 0,
		sizeof(playback_node->prev_bus_details->second.second));

	for (AudioFrame& frame : playback_node->lookahead) {
		frame = AudioFrame(0, 0);
	}

	playback_node->state.store(AudioStreamPlaybackListNode::PLAYING);

	data->playback_list.insert(playback_node);
}

void AudioServer::stop_playback_stream(Ref<AudioStreamPlayback> p_playback)
{
	ERR_FAIL_COND(p_playback.is_null());

	// Handle sample playback.
	if (p_playback->get_is_sample()) {
		if (p_playback->get_sample_playback().is_valid()) {
			AudioServer::stop_sample_playback(p_playback->get_sample_playback());
		}
		else {
			_delete_stream_playback(p_playback);
		}
		return;
	}

	if (!p_playback->is_playing()) {
		p_playback->stop();
	}

	AudioStreamPlaybackListNode* playback_node = _find_playback_list_node(p_playback);
	if (!playback_node) {
		return;
	}

	AudioStreamPlaybackListNode::PlaybackState new_state, old_state;
	do {
		old_state = playback_node->state.load();
		if (old_state == AudioStreamPlaybackListNode::AWAITING_DELETION) {
			break; // Don't fade out again.
		}
		new_state = AudioStreamPlaybackListNode::FADE_OUT_TO_DELETION;

	} while (!playback_node->state.compare_exchange_strong(old_state, new_state));
}

void AudioServer::set_playback_bus_exclusive(
	Ref<AudioStreamPlayback> p_playback, const String& p_bus, Vector<AudioFrame> p_volumes)
{
	ERR_FAIL_COND(p_volumes.size() != MAX_CHANNELS_PER_BUS);

	HashMap<String, Vector<AudioFrame>> map;
	map[p_bus] = p_volumes;

	set_playback_bus_volumes_linear(p_playback, map);
}

void AudioServer::set_playback_bus_volumes_linear(Ref<AudioStreamPlayback> p_playback,
	const HashMap<String, Vector<AudioFrame>>& p_bus_volumes)
{
	ERR_FAIL_COND(p_bus_volumes.size() > MAX_BUSES_PER_PLAYBACK);

	// Samples.
	if (p_playback->get_is_sample() && p_playback->get_sample_playback().is_valid()) {
		Ref<AudioSamplePlayback> sample_playback = p_playback->get_sample_playback();
		AudioDriverManager::get_active_driver()->set_sample_playback_bus_volumes_linear(
			sample_playback, p_bus_volumes);
		return;
	}

	AudioStreamPlaybackListNode* playback_node = _find_playback_list_node(p_playback);
	if (!playback_node) {
		return;
	}
	AudioStreamPlaybackBusDetails *old_bus_details,
		*new_bus_details = new AudioStreamPlaybackBusDetails();

	int idx = 0;
	for (KeyValue<String, Vector<AudioFrame>> pair : p_bus_volumes) {
		if (idx >= MAX_BUSES_PER_PLAYBACK) {
			break;
		}
		if (pair.value.size() < data->channel_count || pair.value.size() != MAX_CHANNELS_PER_BUS) {
			delete new_bus_details;
			ERR_FAIL();
		}

		new_bus_details->first[idx] = true;
		new_bus_details->second.first[idx] = pair.key;
		for (int channel_idx = 0; channel_idx < MAX_CHANNELS_PER_BUS; channel_idx++) {
			new_bus_details->second.second[idx][channel_idx] = pair.value[channel_idx];
		}
		idx++;
	}

	do {
		old_bus_details = playback_node->bus_details.load();
	} while (!playback_node->bus_details.compare_exchange_strong(old_bus_details, new_bus_details));

	data->bus_details_graveyard.insert(old_bus_details);
}

void AudioServer::set_playback_all_bus_volumes_linear(
	Ref<AudioStreamPlayback> p_playback, Vector<AudioFrame> p_volumes)
{
	ERR_FAIL_COND(p_playback.is_null());
	ERR_FAIL_COND(p_volumes.size() != MAX_CHANNELS_PER_BUS);

	HashMap<String, Vector<AudioFrame>> map;

	AudioStreamPlaybackListNode* playback_node = _find_playback_list_node(p_playback);
	if (!playback_node) {
		return;
	}
	for (int bus_idx = 0; bus_idx < MAX_BUSES_PER_PLAYBACK; bus_idx++) {
		if (playback_node->bus_details.load()->first[bus_idx]) {
			map[playback_node->bus_details.load()->second.first[bus_idx]] = p_volumes;
		}
	}

	set_playback_bus_volumes_linear(p_playback, map);
}

void AudioServer::set_playback_pitch_scale(Ref<AudioStreamPlayback> p_playback, float p_pitch_scale)
{
	ERR_FAIL_COND(p_playback.is_null());

	// Samples.
	if (p_playback->get_is_sample() && p_playback->get_sample_playback().is_valid()) {
		Ref<AudioSamplePlayback> sample_playback = p_playback->get_sample_playback();
		AudioServer::update_sample_playback_pitch_scale(
			sample_playback, p_pitch_scale);
		return;
	}

	AudioStreamPlaybackListNode* playback_node = _find_playback_list_node(p_playback);
	if (!playback_node) {
		return;
	}

	playback_node->pitch_scale.set(p_pitch_scale);
}

void AudioServer::set_playback_paused(Ref<AudioStreamPlayback> p_playback, bool p_paused)
{
	ERR_FAIL_COND(p_playback.is_null());

	AudioStreamPlaybackListNode* playback_node = _find_playback_list_node(p_playback);
	if (!playback_node) {
		return;
	}

	AudioStreamPlaybackListNode::PlaybackState new_state, old_state;
	do {
		old_state = playback_node->state.load();
		new_state = p_paused ? AudioStreamPlaybackListNode::FADE_OUT_TO_PAUSE
							 : AudioStreamPlaybackListNode::PLAYING;
		if (!p_paused && old_state == AudioStreamPlaybackListNode::PLAYING) {
			return; // No-op.
		}
		if (p_paused && (old_state == AudioStreamPlaybackListNode::PAUSED ||
							old_state == AudioStreamPlaybackListNode::FADE_OUT_TO_PAUSE)) {
			return; // No-op.
		}

	} while (!playback_node->state.compare_exchange_strong(old_state, new_state));
}

void AudioServer::set_playback_highshelf_params(
	Ref<AudioStreamPlayback> p_playback, float p_gain, float p_attenuation_cutoff_hz)
{
	ERR_FAIL_COND(p_playback.is_null());

	AudioStreamPlaybackListNode* playback_node = _find_playback_list_node(p_playback);
	if (!playback_node) {
		return;
	}

	playback_node->attenuation_filter_cutoff_hz.set(p_attenuation_cutoff_hz);
	playback_node->highshelf_gain.set(p_gain);
}

bool AudioServer::is_playback_active(Ref<AudioStreamPlayback> p_playback)
{
	ERR_FAIL_COND_V(p_playback.is_null(), false);

	if (p_playback->get_is_sample()) {
		if (p_playback->get_sample_playback().is_valid()) {
			return data->sample_playback_list.has(p_playback->get_sample_playback());
		}
		else {
			return false;
		}
	}

	AudioStreamPlaybackListNode* playback_node = _find_playback_list_node(p_playback);
	if (!playback_node) {
		return false;
	}

	return playback_node->state.load() == AudioStreamPlaybackListNode::PLAYING;
}

float AudioServer::get_playback_position(Ref<AudioStreamPlayback> p_playback)
{
	ERR_FAIL_COND_V(p_playback.is_null(), 0);

	// Samples.
	if (p_playback->get_is_sample() && p_playback->get_sample_playback().is_valid()) {
		Ref<AudioSamplePlayback> sample_playback = p_playback->get_sample_playback();
		return AudioServer::get_sample_playback_position(sample_playback);
	}

	AudioStreamPlaybackListNode* playback_node = _find_playback_list_node(p_playback);
	if (!playback_node) {
		return 0;
	}

	return playback_node->stream_playback->get_playback_position();
}

bool AudioServer::is_playback_paused(Ref<AudioStreamPlayback> p_playback)
{
	ERR_FAIL_COND_V(p_playback.is_null(), false);

	AudioStreamPlaybackListNode* playback_node = _find_playback_list_node(p_playback);
	if (!playback_node) {
		return false;
	}

	return playback_node->state.load() == AudioStreamPlaybackListNode::PAUSED ||
		   playback_node->state.load() == AudioStreamPlaybackListNode::FADE_OUT_TO_PAUSE;
}

uint64_t AudioServer::get_mix_count() { return data->mix_count; }

uint64_t AudioServer::get_mixed_frames() { return data->mix_frames; }

String AudioServer::get_driver_name() { return AudioDriverManager::get_active_driver()->get_name(); }

void AudioServer::notify_listener_changed()
{
	for (CallbackItem* ci : data->listener_changed_callback_list) {
		ci->first(ci->second);
	}
}

void AudioServer::init_channels_and_buffers()
{
	data->channel_count = get_channel_count();
	data->temp_buffer.resize(data->channel_count);
	data->mix_buffer.resize(data->buffer_size + LOOKAHEAD_BUFFER_SIZE);

	for (int i = 0; i < data->temp_buffer.size(); i++) {
		data->temp_buffer.write[i].resize(data->buffer_size);
	}

	for (int i = 0; i < data->buses.size(); i++) {
		int prev_ch = std::get<5>(*data->buses[i]).size();
		std::get<5>(*data->buses[i]).resize(data->channel_count);
		for (int j = prev_ch; j < data->channel_count; j++) {
			std::get<2>(std::get<5>(*data->buses.write[i]).write[j]) = AudioFrame(AUDIO_MIN_PEAK_DB, AUDIO_MIN_PEAK_DB);
		}
		for (int j = 0; j < data->channel_count; j++) {
			std::get<3>(std::get<5>(*data->buses.write[i]).write[j]).resize(data->buffer_size);
		}
		_update_bus_effects(i);
	}
}

void AudioServer::_cleanup_lists()
{
	data->mix_callback_list.maybe_cleanup();
	data->update_callback_list.maybe_cleanup();
	data->listener_changed_callback_list.maybe_cleanup();
	data->playback_list.maybe_cleanup();
	for (AudioStreamPlaybackBusDetails* bus_details : data->bus_details_graveyard_frame_old) {
		data->bus_details_graveyard_frame_old.erase(
			bus_details, [](AudioStreamPlaybackBusDetails* d) { delete d; });
	}
	for (AudioStreamPlaybackBusDetails* bus_details : data->bus_details_graveyard) {
		data->bus_details_graveyard_frame_old.insert(bus_details);
		data->bus_details_graveyard.erase(bus_details);
	}
	data->bus_details_graveyard.maybe_cleanup();
	data->bus_details_graveyard_frame_old.maybe_cleanup();
}

void AudioServer::finish()
{
	for (int i = 0; i < AudioDriverManager::get_driver_count(); i++) {
		AudioDriverManager::get_driver(i)->finish();
	}

	for (int i = 0; i < data->buses.size(); i++) {
		memdelete(data->buses[i]);
	}

	data->buses.clear();
}

/* MISC config */

void AudioServer::lock() { AudioDriverManager::get_active_driver()->lock(); }

void AudioServer::unlock() { AudioDriverManager::get_active_driver()->unlock(); }

AudioServer::SpeakerMode AudioServer::get_speaker_mode()
{
	return (AudioServer::SpeakerMode)AudioDriverManager::get_active_driver()->get_speaker_mode();
}

float AudioServer::get_mix_rate() { return AudioDriverManager::get_active_driver()->get_mix_rate(); }

float AudioServer::get_input_mix_rate()
{
	return AudioDriverManager::get_active_driver()->get_input_mix_rate();
}

float AudioServer::read_output_peak_db() { return 0; }

double AudioServer::get_output_latency()
{
	return AudioDriverManager::get_active_driver()->get_latency();
}

double AudioServer::get_time_to_next_mix()
{
	return AudioDriverManager::get_active_driver()->get_time_to_next_mix();
}

double AudioServer::get_time_since_last_mix()
{
	return AudioDriverManager::get_active_driver()->get_time_since_last_mix();
}

void AudioServer::add_update_callback(AudioCallback p_callback, void* p_userdata)
{
	CallbackItem* ci = new CallbackItem(p_callback, p_userdata);
	data->update_callback_list.insert(ci);
}

void AudioServer::remove_update_callback(AudioCallback p_callback, void* p_userdata)
{
	for (CallbackItem* ci : data->update_callback_list) {
		if (ci->first == p_callback && ci->second == p_userdata) {
			data->update_callback_list.erase(ci, [](CallbackItem* c) { delete c; });
		}
	}
}

void AudioServer::add_mix_callback(AudioCallback p_callback, void* p_userdata)
{
	CallbackItem* ci = new CallbackItem(p_callback, p_userdata);
	data->mix_callback_list.insert(ci);
}

void AudioServer::remove_mix_callback(AudioCallback p_callback, void* p_userdata)
{
	for (CallbackItem* ci : data->mix_callback_list) {
		if (ci->first == p_callback && ci->second == p_userdata) {
			data->mix_callback_list.erase(ci, [](CallbackItem* c) { delete c; });
		}
	}
}

void AudioServer::add_listener_changed_callback(AudioCallback p_callback, void* p_userdata)
{
	CallbackItem* ci = new CallbackItem(p_callback, p_userdata);
	data->listener_changed_callback_list.insert(ci);
}

void AudioServer::remove_listener_changed_callback(AudioCallback p_callback, void* p_userdata)
{
	for (CallbackItem* ci : data->listener_changed_callback_list) {
		if (ci->first == p_callback && ci->second == p_userdata) {
			data->listener_changed_callback_list.erase(ci, [](CallbackItem* c) { delete c; });
		}
	}
}

PackedStringArray AudioServer::get_output_device_list()
{
	return AudioDriverManager::get_active_driver()->get_output_device_list();
}

String AudioServer::get_output_device()
{
	return AudioDriverManager::get_active_driver()->get_output_device();
}

void AudioServer::set_output_device(const String& p_name)
{
	AudioDriverManager::get_active_driver()->set_output_device(p_name);
}

PackedStringArray AudioServer::get_input_device_list()
{
	return AudioDriverManager::get_active_driver()->get_input_device_list();
}

String AudioServer::get_input_device() { return AudioDriverManager::get_active_driver()->get_input_device(); }

void AudioServer::set_input_device(const String& p_name)
{
	AudioDriverManager::get_active_driver()->set_input_device(p_name);
}

int AudioServer::get_input_frames_available()
{
	AudioDriver* ad = AudioDriverManager::get_active_driver();
	ad->lock();
	int64_t input_position = ad->get_input_position();
	if (input_position < data->input_buffer_ofs) {
		input_position += ad->get_input_buffer().size();
	}
	ad->unlock();
	return (int)((input_position - data->input_buffer_ofs) / 2); // Buffer is stereo.
}

int AudioServer::get_input_buffer_length_frames()
{
	AudioDriver* ad = AudioDriverManager::get_active_driver();
	ad->lock();
	int buffsize = ad->get_input_buffer().size();
	ad->unlock();
	return buffsize / 2;
}

PackedVector2Array AudioServer::get_input_frames(int p_frames)
{
	PackedVector2Array ret;
	AudioDriver* ad = AudioDriverManager::get_active_driver();
	ad->lock();
	int input_position = ad->get_input_position();
	Vector<int32_t> buf = ad->get_input_buffer();
	if (input_position < data->input_buffer_ofs) {
		input_position += buf.size();
	}
	if ((data->input_buffer_ofs + p_frames * 2 <= input_position) && (p_frames >= 0)) {
		ret.resize(p_frames);
		for (int i = 0; i < p_frames; i++) {
			float l = (buf[data->input_buffer_ofs++] >> 16) / 32768.f;
			if (data->input_buffer_ofs >= buf.size()) {
				data->input_buffer_ofs = 0;
			}
			float r = (buf[data->input_buffer_ofs++] >> 16) / 32768.f;
			if (data->input_buffer_ofs >= buf.size()) {
				data->input_buffer_ofs = 0;
			}
			ret.write[i] = Vector2(l, r);
		}
	}
	ad->unlock();
	return ret;
}

void AudioServer::set_enable_tagging_used_audio_streams(bool p_enable)
{
	data->tag_used_audio_streams = p_enable;
}

AudioServer::PlaybackType AudioServer::get_default_playback_type()
{
	int playback_type = GLOBAL_GET_CACHED(int, "audio/general/default_playback_type");
	ERR_FAIL_COND_V_MSG(playback_type < 0 || playback_type >= PlaybackType::PLAYBACK_TYPE_MAX,
		PlaybackType::PLAYBACK_TYPE_STREAM,
		vformat(
			R"(Project settings value (%s) for "audio/general/default_playback_type" is not supported)",
			playback_type));

	switch (playback_type) {
	case 1: {
		return PlaybackType::PLAYBACK_TYPE_SAMPLE;
	} break;

	case 0:
	default: {
		return PlaybackType::PLAYBACK_TYPE_STREAM;
	} break;
	}
}

bool AudioServer::is_stream_registered_as_sample(const Ref<AudioStream>& p_stream)
{
	ERR_FAIL_COND_V_MSG(p_stream.is_null(), false, "Parameter p_stream is null.");
	return AudioDriverManager::get_active_driver()->is_stream_registered_as_sample(p_stream);
}

void AudioServer::register_stream_as_sample(const Ref<AudioStream>& p_stream)
{
	ERR_FAIL_COND_MSG(p_stream.is_null(), "Parameter p_stream is null.");
	ERR_FAIL_COND_MSG(!(p_stream->can_be_sampled()), "Parameter p_stream cannot be sampled.");
	Ref<AudioSample> sample = p_stream->generate_sample();
	register_sample(sample);
}

void AudioServer::unregister_stream_as_sample(const Ref<AudioStream>& p_stream)
{
	ERR_FAIL_COND_MSG(p_stream.is_null(), "Parameter p_stream is null.");
	ERR_FAIL_COND_MSG(!(p_stream->can_be_sampled()), "Parameter p_stream cannot be sampled.");
	Ref<AudioSample> sample = p_stream->generate_sample();
	unregister_sample(sample);
}

void AudioServer::register_sample(const Ref<AudioSample>& p_sample)
{
	ERR_FAIL_COND_MSG(p_sample.is_null(), "Parameter p_sample is null.");
	ERR_FAIL_COND_MSG(p_sample->stream.is_null(), "Parameter p_sample->stream is null.");
	ERR_FAIL_COND_MSG(
		!(p_sample->stream->can_be_sampled()), "Parameter p_stream cannot be sampled.");
	AudioDriverManager::get_active_driver()->register_sample(p_sample);
}

void AudioServer::unregister_sample(const Ref<AudioSample>& p_sample)
{
	ERR_FAIL_COND_MSG(p_sample.is_null(), "Parameter p_sample is null.");
	ERR_FAIL_COND_MSG(p_sample->stream.is_null(), "Parameter p_sample->stream is null.");
	AudioDriverManager::get_active_driver()->unregister_sample(p_sample);
}

void AudioServer::start_sample_playback(const Ref<AudioSamplePlayback>& p_playback)
{
	ERR_FAIL_COND_MSG(p_playback.is_null(), "Parameter p_playback is null.");
	AudioDriverManager::get_active_driver()->start_sample_playback(p_playback);
	data->sample_playback_list.ordered_insert(p_playback);
}

void AudioServer::stop_sample_playback(const Ref<AudioSamplePlayback>& p_playback)
{
	ERR_FAIL_COND_MSG(p_playback.is_null(), "Parameter p_playback is null.");
	if (!data->sample_playback_list.has(p_playback)) {
		return;
	}
	data->sample_playback_list.erase(p_playback);
	AudioDriverManager::get_active_driver()->stop_sample_playback(p_playback);
	p_playback->stream_playback->set_sample_playback(nullptr);
	stop_playback_stream(p_playback->stream_playback);
}

void AudioServer::set_sample_playback_pause(
	const Ref<AudioSamplePlayback>& p_playback, bool p_paused)
{
	ERR_FAIL_COND_MSG(p_playback.is_null(), "Parameter p_playback is null.");
	AudioDriverManager::get_active_driver()->set_sample_playback_pause(p_playback, p_paused);
}

bool AudioServer::is_sample_playback_active(const Ref<AudioSamplePlayback>& p_playback)
{
	ERR_FAIL_COND_V_MSG(p_playback.is_null(), false, "Parameter p_playback is null.");
	return data->sample_playback_list.has(p_playback);
}

double AudioServer::get_sample_playback_position(const Ref<AudioSamplePlayback>& p_playback)
{
	ERR_FAIL_COND_V_MSG(p_playback.is_null(), false, "Parameter p_playback is null.");
	return AudioDriverManager::get_active_driver()->get_sample_playback_position(p_playback);
}

void AudioServer::update_sample_playback_pitch_scale(
	const Ref<AudioSamplePlayback>& p_playback, float p_pitch_scale)
{
	ERR_FAIL_COND_MSG(p_playback.is_null(), "Parameter p_playback is null.");
	return AudioDriverManager::get_active_driver()->update_sample_playback_pitch_scale(
		p_playback, p_pitch_scale);
}

void AudioServer::initialize()
{
	ERR_FAIL_COND(data != nullptr);
	data = memnew(Data);
}

void AudioServer::finalize()
{
	if (!data) {
		return;
	}
	// Cleanup resources while we still have an active AudioServer state,
	// for resources that depend on AudioServer still existing.
	_cleanup_lists();

	memdelete(data);
	data = nullptr;
}

void AudioServer::_update_bus_effects(int) {}

void AudioServer::set_bus_volume_db(int, float) {}

void AudioServer::init() {}

void AudioDriverManager::initialize(int) {}

void AudioServer::update() {}

void AudioServer::load_default_bus_layout() {}

void AudioServer::get_argument_options(
	const String& p_function, int p_idx, List<String>* r_options)
{
}

#ifdef MARK_EDITED
#undef MARK_EDITED
#endif

#include "servers/display/display_server.h"

Error AudioDriver::init() {
	_dummy_active.clear();
	_dummy_exit_thread.clear();
	_dummy_samples_in = nullptr;

	if (_dummy_mix_rate == -1) {
		_dummy_mix_rate = _get_configured_mix_rate();
	}

	_dummy_channels = get_channels();
	_dummy_samples_in = memnew_arr(int32_t, size_t(_dummy_buffer_frames) * _dummy_channels);

	if (_dummy_use_threads) {
		_dummy_thread.start(AudioDriver::_dummy_thread_func, this);
	}

	return OK;
}

void AudioDriver::_dummy_thread_func(void *p_udata) {
	AudioDriver *ad = static_cast<AudioDriver *>(p_udata);

	uint64_t usdelay = (ad->_dummy_buffer_frames / float(ad->_dummy_mix_rate)) * 1000000;

	while (!ad->_dummy_exit_thread.is_set()) {
		if (ad->_dummy_active.is_set()) {
			ad->lock();
			ad->start_counting_ticks();

			ad->audio_server_process(ad->_dummy_buffer_frames, ad->_dummy_samples_in);

			ad->stop_counting_ticks();
			ad->unlock();
		}

		OS::delay_usec(usdelay);
	}
}

void AudioDriver::start() {
	_dummy_active.set();
}

int AudioDriver::get_mix_rate() const {
	return _dummy_mix_rate;
}

AudioDriver::SpeakerMode AudioDriver::get_speaker_mode() const {
	return SpeakerMode(_dummy_speaker_mode);
}

void AudioDriver::lock() {
	_dummy_mutex.lock();
}

void AudioDriver::unlock() {
	_dummy_mutex.unlock();
}

void AudioDriver::set_use_threads(bool p_use_threads) {
	_dummy_use_threads = p_use_threads;
}

void AudioDriver::set_speaker_mode(SpeakerMode p_mode) {
	_dummy_speaker_mode = p_mode;
}

void AudioDriver::set_mix_rate(int p_rate) {
	_dummy_mix_rate = p_rate;
}

uint32_t AudioDriver::get_channels() const {
	static const int channels_for_mode[4] = { 2, 4, 8, 16 };
	return channels_for_mode[_dummy_speaker_mode];
}

void AudioDriver::mix_audio(int p_frames, int32_t *p_buffer) {
	ERR_FAIL_COND(!_dummy_active.is_set()); // If not active, should not mix.
	ERR_FAIL_COND(_dummy_use_threads == true); // If using threads, this will not work well.

	uint32_t todo = p_frames;
	while (todo) {
		uint32_t to_mix = MIN(_dummy_buffer_frames, todo);
		lock();
		audio_server_process(to_mix, _dummy_samples_in);
		unlock();

		uint32_t total_samples = to_mix * _dummy_channels;

		for (uint32_t i = 0; i < total_samples; i++) {
			p_buffer[i] = _dummy_samples_in[i];
		}

		todo -= to_mix;
		p_buffer += total_samples;
	}
}

void AudioDriver::finish() {
	if (_dummy_use_threads) {
		_dummy_exit_thread.set();
		if (_dummy_thread.is_started()) {
			_dummy_thread.wait_to_finish();
		}
	}

	if (_dummy_samples_in) {
		memdelete_arr(_dummy_samples_in);
	}
}

#include "servers/display/display_server.h"

void AudioFilterSW::set_mode(Mode p_mode) {
	mode = p_mode;
}

void AudioFilterSW::set_cutoff(float p_cutoff) {
	cutoff = p_cutoff;
}

void AudioFilterSW::set_resonance(float p_resonance) {
	resonance = p_resonance;
}

void AudioFilterSW::set_gain(float p_gain) {
	gain = p_gain;
}

void AudioFilterSW::set_sampling_rate(float p_srate) {
	sampling_rate = p_srate;
}

void AudioFilterSW::prepare_coefficients(Coeffs *p_coeffs) {
	int sr_limit = (sampling_rate / 2) + 512;

	double final_cutoff = (cutoff > sr_limit) ? sr_limit : cutoff;
	if (final_cutoff < 1) {
		final_cutoff = 1; //don't allow less than this
	}

	double omega = Math::TAU * final_cutoff / sampling_rate;

	double sin_v = Math::sin(omega);
	double cos_v = Math::cos(omega);

	double Q = resonance;
	if (Q <= 0.0) {
		Q = 0.0001;
	}

	if (mode == BANDPASS) {
		Q *= 2.0;
	} else if (mode == PEAK) {
		Q *= 3.0;
	}

	double tmpgain = gain;

	if (tmpgain < 0.001) {
		tmpgain = 0.001;
	}

	if (stages > 1) {
		Q = (Q > 1.0 ? Math::pow(Q, 1.0 / stages) : Q);
		tmpgain = Math::pow(tmpgain, 1.0 / (stages + 1));
	}
	double alpha = sin_v / (2 * Q);

	double a0 = 1.0 + alpha;

	switch (mode) {
		case LOWPASS: {
			(*p_coeffs)[2] = (1.0 - cos_v) / 2.0;
			(*p_coeffs)[3] = 1.0 - cos_v;
			(*p_coeffs)[4] = (1.0 - cos_v) / 2.0;
			(*p_coeffs)[0] = -2.0 * cos_v;
			(*p_coeffs)[1] = 1.0 - alpha;
		} break;

		case HIGHPASS: {
			(*p_coeffs)[2] = (1.0 + cos_v) / 2.0;
			(*p_coeffs)[3] = -(1.0 + cos_v);
			(*p_coeffs)[4] = (1.0 + cos_v) / 2.0;
			(*p_coeffs)[0] = -2.0 * cos_v;
			(*p_coeffs)[1] = 1.0 - alpha;
		} break;

		case BANDPASS: {
			(*p_coeffs)[2] = alpha * std::sqrt(Q + 1);
			(*p_coeffs)[3] = 0.0;
			(*p_coeffs)[4] = -alpha * std::sqrt(Q + 1);
			(*p_coeffs)[0] = -2.0 * cos_v;
			(*p_coeffs)[1] = 1.0 - alpha;
		} break;

		case NOTCH: {
			(*p_coeffs)[2] = 1.0;
			(*p_coeffs)[3] = -2.0 * cos_v;
			(*p_coeffs)[4] = 1.0;
			(*p_coeffs)[0] = -2.0 * cos_v;
			(*p_coeffs)[1] = 1.0 - alpha;
		} break;
		case PEAK: {
			(*p_coeffs)[2] = (1.0 + alpha * tmpgain);
			(*p_coeffs)[3] = (-2.0 * cos_v);
			(*p_coeffs)[4] = (1.0 - alpha * tmpgain);
			(*p_coeffs)[0] = -2 * cos_v;
			(*p_coeffs)[1] = (1 - alpha / tmpgain);
		} break;
		case BANDLIMIT: {
			//this one is extra tricky
			double hicutoff = resonance;
			double centercutoff = (cutoff + resonance) / 2.0;
			double bandwidth = (Math::log(centercutoff) - Math::log(hicutoff)) / Math::log((double)2);
			omega = Math::TAU * centercutoff / sampling_rate;
			alpha = Math::sin(omega) * Math::sinh(Math::log((double)2) / 2 * bandwidth * omega / Math::sin(omega));
			a0 = 1 + alpha;

			(*p_coeffs)[2] = alpha;
			(*p_coeffs)[3] = 0;
			(*p_coeffs)[4] = -alpha;
			(*p_coeffs)[0] = -2 * Math::cos(omega);
			(*p_coeffs)[1] = 1 - alpha;

		} break;
		case LOWSHELF: {
			double tmpq = Math::sqrt(Q);
			if (tmpq <= 0) {
				tmpq = 0.001;
			}
			double beta = Math::sqrt(tmpgain) / tmpq;

			a0 = (tmpgain + 1.0) + (tmpgain - 1.0) * cos_v + beta * sin_v;
			(*p_coeffs)[2] = tmpgain * ((tmpgain + 1.0) - (tmpgain - 1.0) * cos_v + beta * sin_v);
			(*p_coeffs)[3] = 2.0 * tmpgain * ((tmpgain - 1.0) - (tmpgain + 1.0) * cos_v);
			(*p_coeffs)[4] = tmpgain * ((tmpgain + 1.0) - (tmpgain - 1.0) * cos_v - beta * sin_v);
			(*p_coeffs)[0] = -2.0 * ((tmpgain - 1.0) + (tmpgain + 1.0) * cos_v);
			(*p_coeffs)[1] = ((tmpgain + 1.0) + (tmpgain - 1.0) * cos_v - beta * sin_v);

		} break;
		case HIGHSHELF: {
			double tmpq = Math::sqrt(Q);
			if (tmpq <= 0) {
				tmpq = 0.001;
			}
			double beta = Math::sqrt(tmpgain) / tmpq;

			a0 = (tmpgain + 1.0) - (tmpgain - 1.0) * cos_v + beta * sin_v;
			(*p_coeffs)[2] = tmpgain * ((tmpgain + 1.0) + (tmpgain - 1.0) * cos_v + beta * sin_v);
			(*p_coeffs)[3] = -2.0 * tmpgain * ((tmpgain - 1.0) + (tmpgain + 1.0) * cos_v);
			(*p_coeffs)[4] = tmpgain * ((tmpgain + 1.0) + (tmpgain - 1.0) * cos_v - beta * sin_v);
			(*p_coeffs)[0] = 2.0 * ((tmpgain - 1.0) - (tmpgain + 1.0) * cos_v);
			(*p_coeffs)[1] = ((tmpgain + 1.0) - (tmpgain - 1.0) * cos_v - beta * sin_v);

		} break;
	}

	(*p_coeffs)[2] /= a0;
	(*p_coeffs)[3] /= a0;
	(*p_coeffs)[4] /= a0;
	(*p_coeffs)[0] /= 0.0 - a0;
	(*p_coeffs)[1] /= 0.0 - a0;
}

void AudioFilterSW::set_stages(int p_stages) {
	stages = p_stages;
}

/* Fourier transform kernel to obtain response */

float AudioFilterSW::get_response(float p_freq, Coeffs *p_coeffs) {
	float freq = p_freq / sampling_rate * Math::TAU;

	float cx = (*p_coeffs)[2], cy = 0.0;

	cx += std::cos(freq) * (*p_coeffs)[3];
	cy -= std::sin(freq) * (*p_coeffs)[3];
	cx += std::cos(2 * freq) * (*p_coeffs)[4];
	cy -= std::sin(2 * freq) * (*p_coeffs)[4];

	float H = cx * cx + cy * cy;
	cx = 1.0;
	cy = 0.0;

	cx -= std::cos(freq) * (*p_coeffs)[0];
	cy += std::sin(freq) * (*p_coeffs)[0];
	cx -= std::cos(2 * freq) * (*p_coeffs)[1];
	cy += std::sin(2 * freq) * (*p_coeffs)[1];

	H = H / (cx * cx + cy * cy);
	return H;
}

AudioFilterSW::Processor::Processor() {
	set_filter(nullptr);
}

void AudioFilterSW::Processor::set_filter(AudioFilterSW *p_filter, bool p_clear_history) {
	if (p_clear_history) {
		ha1 = ha2 = hb1 = hb2 = 0;
	}
	filter = p_filter;
}

void AudioFilterSW::Processor::update_coeffs(int p_interp_buffer_len) {
	if (!filter) {
		return;
	}

	if (p_interp_buffer_len) { //interpolate
		Coeffs old_coeffs = coeffs;
		filter->prepare_coefficients(&coeffs);
		incr_coeffs[0] = (coeffs[0] - old_coeffs[0]) / p_interp_buffer_len;
		incr_coeffs[1] = (coeffs[1] - old_coeffs[1]) / p_interp_buffer_len;
		incr_coeffs[2] = (coeffs[2] - old_coeffs[2]) / p_interp_buffer_len;
		incr_coeffs[3] = (coeffs[3] - old_coeffs[3]) / p_interp_buffer_len;
		incr_coeffs[4] = (coeffs[4] - old_coeffs[4]) / p_interp_buffer_len;
		coeffs = old_coeffs;
	} else {
		filter->prepare_coefficients(&coeffs);
	}
}

void AudioFilterSW::Processor::process(float *p_samples, int p_amount, int p_stride, bool p_interpolate) {
	if (!filter) {
		return;
	}

	if (p_interpolate) {
		for (int i = 0; i < p_amount; i++) {
			process_one_interp(*p_samples);
			p_samples += p_stride;
		}
	} else {
		for (int i = 0; i < p_amount; i++) {
			process_one(*p_samples);
			p_samples += p_stride;
		}
	}
}

#include "servers/display/display_server.h"

int AudioRBResampler::get_channel_count() const {
	if (!rb) {
		return 0;
	}

	return channels;
}

// Linear interpolation based sample rate conversion (low quality)
// Note that AudioStreamPlaybackResampled::mix has better algorithm,
// but it wasn't obvious to integrate that with VideoStreamPlayer
template <int C>
uint32_t AudioRBResampler::_resample(AudioFrame *p_dest, int p_todo, int32_t p_increment) {
	uint32_t read = offset & MIX_FRAC_MASK;

	for (int i = 0; i < p_todo; i++) {
		offset = (offset + p_increment) & (((1 << (rb_bits + MIX_FRAC_BITS)) - 1));
		read += p_increment;
		uint32_t pos = offset >> MIX_FRAC_BITS;
		float frac = float(offset & MIX_FRAC_MASK) / float(MIX_FRAC_LEN);
		ERR_FAIL_COND_V(pos >= rb_len, 0);
		uint32_t pos_next = (pos + 1) & rb_mask;

		// since this is a template with a known compile time value (C), conditionals go away when compiling.
		if constexpr (C == 1) {
			float v0 = rb[pos];
			float v0n = rb[pos_next];
			v0 += (v0n - v0) * frac;
			p_dest[i] = AudioFrame(v0, v0);
		}

		if constexpr (C == 2) {
			float v0 = rb[(pos << 1) + 0];
			float v1 = rb[(pos << 1) + 1];
			float v0n = rb[(pos_next << 1) + 0];
			float v1n = rb[(pos_next << 1) + 1];

			v0 += (v0n - v0) * frac;
			v1 += (v1n - v1) * frac;
			p_dest[i] = AudioFrame(v0, v1);
		}

		// Downmix to stereo. Apply -3dB to center, and sides, -6dB to rear.

		// four channels - channel order: front left, front right, rear left, rear right
		if constexpr (C == 4) {
			float v0 = rb[(pos << 2) + 0] + rb[(pos << 2) + 2] / 2;
			float v1 = rb[(pos << 2) + 1] + rb[(pos << 2) + 3] / 2;
			float v0n = rb[(pos_next << 2) + 0] + rb[(pos_next << 2) + 2] / 2;
			float v1n = rb[(pos_next << 2) + 1] + rb[(pos_next << 2) + 3] / 2;
			v0 += (v0n - v0) * frac;
			v1 += (v1n - v1) * frac;
			p_dest[i] = AudioFrame(v0, v1);
		}

		// six channels - channel order: front left, center, front right, rear left, rear right, LFE
		if constexpr (C == 6) {
			float v0 = rb[(pos * 6) + 0] + rb[(pos * 6) + 1] / Math::SQRT2 + rb[(pos * 6) + 3] / 2;
			float v1 = rb[(pos * 6) + 2] + rb[(pos * 6) + 1] / Math::SQRT2 + rb[(pos * 6) + 4] / 2;
			float v0n = rb[(pos_next * 6) + 0] + rb[(pos_next * 6) + 1] / Math::SQRT2 + rb[(pos_next * 6) + 3] / 2;
			float v1n = rb[(pos_next * 6) + 2] + rb[(pos_next * 6) + 1] / Math::SQRT2 + rb[(pos_next * 6) + 4] / 2;
			v0 += (v0n - v0) * frac;
			v1 += (v1n - v1) * frac;
			p_dest[i] = AudioFrame(v0, v1);
		}

		// eight channels - channel order: front left, center, front right, side left, side right, rear left, rear
		// right, LFE
		if constexpr (C == 8) {
			float v0 = rb[(pos << 3) + 0] + rb[(pos << 3) + 1] / Math::SQRT2 + rb[(pos << 3) + 3] / Math::SQRT2 + rb[(pos << 3) + 5] / 2;
			float v1 = rb[(pos << 3) + 2] + rb[(pos << 3) + 1] / Math::SQRT2 + rb[(pos << 3) + 4] / Math::SQRT2 + rb[(pos << 3) + 6] / 2;
			float v0n = rb[(pos_next << 3) + 0] + rb[(pos_next << 3) + 1] / Math::SQRT2 + rb[(pos_next << 3) + 3] / Math::SQRT2 + rb[(pos_next << 3) + 5] / 2;
			float v1n = rb[(pos_next << 3) + 2] + rb[(pos_next << 3) + 1] / Math::SQRT2 + rb[(pos_next << 3) + 4] / Math::SQRT2 + rb[(pos_next << 3) + 6] / 2;
			v0 += (v0n - v0) * frac;
			v1 += (v1n - v1) * frac;
			p_dest[i] = AudioFrame(v0, v1);
		}
	}

	return read >> MIX_FRAC_BITS; //rb_read_pos = offset >> MIX_FRAC_BITS;
}

bool AudioRBResampler::mix(AudioFrame *p_dest, int p_frames) {
	if (!rb) {
		return false;
	}

	int32_t increment = (src_mix_rate * MIX_FRAC_LEN * playback_speed) / target_mix_rate;
	int read_space = get_reader_space();
	int target_todo = MIN(get_num_of_ready_frames(), p_frames);

	{
		int src_read = 0;
		switch (channels) {
			case 1:
				src_read = _resample<1>(p_dest, target_todo, increment);
				break;
			case 2:
				src_read = _resample<2>(p_dest, target_todo, increment);
				break;
			case 4:
				src_read = _resample<4>(p_dest, target_todo, increment);
				break;
			case 6:
				src_read = _resample<6>(p_dest, target_todo, increment);
				break;
			case 8:
				src_read = _resample<8>(p_dest, target_todo, increment);
				break;
		}

		if (src_read > read_space) {
			src_read = read_space;
		}

		rb_read_pos.set((rb_read_pos.get() + src_read) & rb_mask);

		// Create fadeout effect for the end of stream (note that it can be because of slow writer)
		if (p_frames - target_todo > 0) {
			for (int i = 0; i < target_todo; i++) {
				p_dest[i] = p_dest[i] * float(target_todo - i) / float(target_todo);
			}
		}

		// Fill zeros (silence) for the rest of frames
		for (int i = target_todo; i < p_frames; i++) {
			p_dest[i] = AudioFrame(0, 0);
		}
	}

	return true;
}

int AudioRBResampler::get_num_of_ready_frames() {
	if (!is_ready()) {
		return 0;
	}
	int32_t increment = (src_mix_rate * MIX_FRAC_LEN) / target_mix_rate;
	int read_space = get_reader_space();
	return (int64_t(read_space) << MIX_FRAC_BITS) / increment;
}

Error AudioRBResampler::setup(int p_channels, int p_src_mix_rate, int p_target_mix_rate, int p_buffer_msec, int p_minbuff_needed) {
	ERR_FAIL_COND_V(p_channels != 1 && p_channels != 2 && p_channels != 4 && p_channels != 6 && p_channels != 8, ERR_INVALID_PARAMETER);

	int desired_rb_bits = Math::nearest_shift((uint32_t)MAX((p_buffer_msec / 1000.0) * p_src_mix_rate, p_minbuff_needed));

	bool recreate = !rb;

	if (rb && (uint32_t(desired_rb_bits) != rb_bits || channels != uint32_t(p_channels))) {
		memdelete_arr(rb);
		memdelete_arr(read_buf);
		recreate = true;
	}

	if (recreate) {
		channels = p_channels;
		rb_bits = desired_rb_bits;
		rb_len = (1 << rb_bits);
		rb_mask = rb_len - 1;
		const size_t array_size = rb_len * (size_t)p_channels;
		rb = memnew_arr(float, array_size);
		read_buf = memnew_arr(float, array_size);
	}

	src_mix_rate = p_src_mix_rate;
	target_mix_rate = p_target_mix_rate;
	offset = 0;
	rb_read_pos.set(0);
	rb_write_pos.set(0);

	//avoid maybe strange noises upon load
	for (unsigned int i = 0; i < (rb_len * channels); i++) {
		rb[i] = 0;
		read_buf[i] = 0;
	}

	return OK;
}

void AudioRBResampler::clear() {
	if (!rb) {
		return;
	}

	//should be stopped at this point but just in case
	memdelete_arr(rb);
	memdelete_arr(read_buf);
	rb = nullptr;
	offset = 0;
	rb_read_pos.set(0);
	rb_write_pos.set(0);
	read_buf = nullptr;
}

void AudioRBResampler::set_playback_speed(double p_playback_speed) {
	playback_speed = p_playback_speed;
}

double AudioRBResampler::get_playback_speed() const {
	return playback_speed;
}

AudioRBResampler::AudioRBResampler() {
	rb = nullptr;
	offset = 0;
	read_buf = nullptr;
	rb_read_pos.set(0);
	rb_write_pos.set(0);

	rb_bits = 0;
	rb_len = 0;
	rb_mask = 0;
	read_buff_len = 0;
	channels = 0;
	src_mix_rate = 0;
	target_mix_rate = 0;
}

AudioRBResampler::~AudioRBResampler() {
	if (rb) {
		memdelete_arr(rb);
		memdelete_arr(read_buf);
	}
}

#include "servers/display/display_server.h"

#include "servers/display/display_server.h"

class EQ {
public:
	enum Preset {
		PRESET_6_BANDS,
		PRESET_8_BANDS,
		PRESET_10_BANDS,
		PRESET_21_BANDS,
		PRESET_31_BANDS
	};

	using BandProcess = std::array<float, 9>;
	static inline void process_band_one(BandProcess &r_proc, float &p_data) {
		r_proc[3] = p_data;
		r_proc[6] = r_proc[0] * (r_proc[3] - r_proc[5]) + r_proc[2] * r_proc[7] - r_proc[1] * r_proc[8];
		p_data = r_proc[6];
		r_proc[5] = r_proc[4];
		r_proc[4] = r_proc[3];
		r_proc[8] = r_proc[7];
		r_proc[7] = r_proc[6];
	}

private:
	using Band = std::array<float, 4>;

	Vector<Band> band;

	float mix_rate;

	void recalculate_band_coefficients();

public:
	void set_mix_rate(float p_mix_rate);

	int get_band_count() const;
	void set_preset_band_mode(Preset p_preset);
	void set_bands(const Vector<float> &p_bands);
	BandProcess get_band_processor(int p_band) const;
	float get_band_frequency(int p_band);

	EQ();
	~EQ();
};


class Reverb {
public:
	enum {
		INPUT_BUFFER_MAX_SIZE = 1024,

	};

private:
	enum {
		MAX_COMBS = 8,
		MAX_ALLPASS = 4,
		MAX_ECHO_MS = 500

	};

	static const float comb_tunings[MAX_COMBS];
	static const float allpass_tunings[MAX_ALLPASS];

	using Comb = std::tuple<int, float *, float, float, float, int, int>;

	using AllPass = Pair<Pair<int, float *>, Pair<int, int>>;

	Comb comb[MAX_COMBS];
	AllPass allpass[MAX_ALLPASS];
	float *input_buffer = nullptr;
	float *echo_buffer = nullptr;
	int echo_buffer_size = 0;
	int echo_buffer_pos = 0;

	float hpf_h1 = 0.0f;
	float hpf_h2 = 0.0f;

	float param_room_size = 0.8f;
	float param_damp = 0.5f;
	float param_wet = 0.0f;
	float param_dry = 1.0f;
	float param_mix_rate = 44100.0f;
	float param_extra_spread_base = 0.0f;
	float param_extra_spread = 1.0f;
	float param_predelay = 150.0f;
	float param_predelay_fb = 0.4f;
	float param_hpf = 0.0f;

	void configure_buffers();
	void update_parameters();
	void clear_buffers();

public:
	void set_room_size(float p_size);
	void set_damp(float p_damp);
	void set_wet(float p_wet);
	void set_dry(float p_dry);
	void set_predelay(float p_predelay); // in ms
	void set_predelay_feedback(float p_predelay_fb); // in ms
	void set_highpass(float p_frq);
	void set_mix_rate(float p_mix_rate);
	void set_extra_spread(float p_spread);
	void set_extra_spread_base(float p_sec);

	void process(float *p_src, float *p_dst, int p_frames);

	Reverb();

	~Reverb();
};

struct AudioEffectConfig
{
	static constexpr int32_t CHORUS_MAX_DELAY_MS = 50;
	static constexpr int32_t CHORUS_MAX_DEPTH_MS = 20;
	static constexpr int32_t CHORUS_MAX_WIDTH_MS = 50;
	static constexpr int32_t CHORUS_MAX_VOICES = 4;
	static constexpr int32_t CYCLES_FRAC = 16;
	static constexpr int32_t CYCLES_MASK = (1 << CYCLES_FRAC) - 1;
	static constexpr int32_t MAX_CHANNELS = 4;
	static constexpr int32_t MS_CUTOFF_MAX = 16000;
	static constexpr int32_t DELAY_MAX_DELAY_MS = 3000;
	static constexpr int32_t DELAY_MAX_TAPS = 2;
	static constexpr int32_t RECORD_IO_BUFFER_SIZE_MS = 1500;

	enum DistortionMode
	{
		DISTORTION_MODE_CLIP,
		DISTORTION_MODE_ATAN,
		DISTORTION_MODE_LOFI,
		DISTORTION_MODE_OVERDRIVE,
		DISTORTION_MODE_WAVESHAPE,
	};

	enum FilterDB
	{
		FILTER_6DB,
		FILTER_12DB,
		FILTER_18DB,
		FILTER_24DB,
	};

	enum FFTSize : unsigned int
	{
		FFT_SIZE_256,
		FFT_SIZE_512,
		FFT_SIZE_1024,
		FFT_SIZE_2048,
		FFT_SIZE_4096,
		FFT_SIZE_MAX
	};

	using ChorusVoice = std::tuple<float, float, float, float, float, float>;
	static ChorusVoice make_chorus_voice()
	{
		return ChorusVoice(12.0f, 1.0f, 0.0f, 0.0f, MS_CUTOFF_MAX, 0.0f);
	}

	// Amplify / StereoEnhance
	float volume_db = 0.0f;

	// Capture
	RingBuffer<AudioFrame> buffer;
	SafeNumeric<uint64_t> discarded_frames;
	SafeNumeric<uint64_t> pushed_frames;
	float buffer_length_seconds = 0.1f;
	bool buffer_initialized = false;

	// Chorus
	ChorusVoice voice[CHORUS_MAX_VOICES] = { make_chorus_voice(), make_chorus_voice(), make_chorus_voice(), make_chorus_voice() };
	int voice_count = 2;
	float chorus_wet = 0.5f;
	float chorus_dry = 1.0f;

	// Compressor
	float comp_threshold = 0.0f;
	float ratio = 4.0f;
	float comp_gain = 0.0f;
	float attack_us = 20.0f;
	float release_ms = 250.0f;
	float mix = 1.0f;
	String sidechain;

	// Delay
	float delay_dry = 1.0f;
	bool tap_1_active = true;
	float tap_1_delay_ms = 250.0f;
	float tap_1_level = -6.0f;
	float tap_1_pan = 0.2f;
	bool tap_2_active = true;
	float tap_2_delay_ms = 500.0f;
	float tap_2_level = -12.0f;
	float tap_2_pan = -0.4f;
	bool feedback_active = false;
	float feedback_delay_ms = 340.0f;
	float feedback_level = -6.0f;
	float feedback_lowpass = 16000.0f;

	// Distortion
	DistortionMode distortion_mode = DISTORTION_MODE_CLIP;
	float distortion_pre_gain = 0.0f;
	float post_gain = 0.0f;
	float keep_hf_hz = 16000.0f;
	float drive = 0.0f;

	// EQ
	EQ eq;
	Vector<float> eq_gain;
	HashMap<String, int> prop_band_map;
	Vector<String> band_names;

	// Filter
	AudioFilterSW::Mode filter_mode = AudioFilterSW::LOWPASS;
	float cutoff = 2000.0f;
	float resonance = 0.5f;
	float filter_gain = 1.0f;
	FilterDB db = FILTER_6DB;

	// HardLimiter
	float hard_limiter_pre_gain = 0.0f;
	float hard_limiter_ceiling = -0.3f;
	float sustain = 0.02f;
	float release = 0.1f;
	float attack = 0.002f;

	// Limiter
	float limiter_threshold = 0.0f;
	float limiter_ceiling = -0.1f;
	float soft_clip = 2.0f;
	float soft_clip_ratio = 10.0f;

	// Panner
	float pan = 0.0f;

	// Phaser
	float range_min = 440.0f;
	float range_max = 1600.0f;
	float rate = 0.5f;
	float feedback = 0.7f;
	float depth = 1.0f;

	// PitchShift
	float pitch_scale = 1.0f;
	int oversampling = 4;
	FFTSize pitch_fft_size = FFT_SIZE_2048;
	float pitch_wet = 0.0f;
	float pitch_dry = 0.0f;
	bool filter = false;

	// Record
	Ref<AudioEffectInstance> current_instance;
	AudioStreamWAV::Format format = AudioStreamWAV::FORMAT_16_BITS;

	// Reverb
	float predelay = 150.0f;
	float predelay_fb = 0.4f;
	float hpf = 0.0f;
	float room_size = 0.8f;
	float damping = 0.5f;
	float spread = 1.0f;
	float reverb_dry = 1.0f;
	float reverb_wet = 0.5f;

	// SpectrumAnalyzer
	float spectrum_buffer_length = 2.0f;
	FFTSize spectrum_fft_size = FFT_SIZE_1024;

	// StereoEnhance
	float pan_pullout = 1.0f;
	float time_pullout = 0.0f;
	float surround = 0.0f;

	void clear_buffer();
	void ensure_thread_stopped();
	void set_eq_preset(EQ::Preset p_preset);

	explicit AudioEffectConfig(AudioEffect::Type p_type);
	~AudioEffectConfig() { ensure_thread_stopped(); }
};

static constexpr long SMB_MAX_FRAME_LENGTH = 8192;
using SMBPitchShift = std::tuple<
	std::array<float, SMB_MAX_FRAME_LENGTH>,
	std::array<float, SMB_MAX_FRAME_LENGTH>,
	std::array<float, 2 * SMB_MAX_FRAME_LENGTH>,
	std::array<float, SMB_MAX_FRAME_LENGTH / 2 + 1>,
	std::array<float, SMB_MAX_FRAME_LENGTH / 2 + 1>,
	std::array<float, 2 * SMB_MAX_FRAME_LENGTH>,
	std::array<float, SMB_MAX_FRAME_LENGTH>,
	std::array<float, SMB_MAX_FRAME_LENGTH>,
	std::array<float, SMB_MAX_FRAME_LENGTH>,
	std::array<float, SMB_MAX_FRAME_LENGTH>,
	long>;
static void smb_fft(float* fftBuffer, long fftFrameSize, long sign);
static void smb_pitch_shift(SMBPitchShift& s, float pitchShift, long numSampsToProcess,
	long fftFrameSize, long osamp, float sampleRate, float* indata, float* outdata, int stride);

struct AudioEffectState
{
	enum { MAX_DELAY_MS = 50 };

	AudioEffect::Type effect_type = AudioEffect::EFFECT_AMPLIFY;
	Ref<AudioEffect> base;

	float mix_volume_db = 0.0f;

	// Chorus
	Vector<AudioFrame> audio_buffer;
	unsigned int buffer_pos = 0;
	unsigned int buffer_mask = 0;
	AudioFrame filter_h[4];
	uint64_t cycles[4] = {};

	// Compressor
	float rundb = 0.0f;
	float averatio = 0.0f;
	float runratio = 0.0f;
	float runmax = 0.0f;
	float maxover = 0.0f;
	float gr_meter = 1.0f;
	int current_channel = -1;

	// Delay & Record shared ring buffer
	Vector<AudioFrame> ring_buffer;
	unsigned int ring_buffer_pos = 0;
	unsigned int ring_buffer_mask = 0;
	Vector<AudioFrame> feedback_buffer;
	unsigned int feedback_buffer_pos = 0;
	AudioFrame h;

	// Distortion
	float distortion_h[2] = {};

	// EQ
	Vector<EQ::BandProcess> bands[2];
	Vector<float> gains;

	// Filter
	AudioFilterSW filter;
	AudioFilterSW::Processor filter_process[2][4];

	// HardLimiter
	int sample_cursor = 0;
	float release_factor = 0.0f;
	float attack_factor = 0.0f;
	float gain = 1.0f;
	float gain_target = 1.0f;
	LocalVector<float> sample_buffer_left;
	LocalVector<float> sample_buffer_right;
	int gain_samples_to_store = 0;
	int gain_bucket_cursor = 0;
	int gain_bucket_size = 0;
	LocalVector<float> gain_buckets;

	// Phaser
	float phase = 0.0f;
	float allpass_a[2][6] = {};
	float allpass_h[2][6] = {};

	_ALWAYS_INLINE_ void _allpass_delay(int p_ch, int p_idx, float p_d)
	{
		allpass_a[p_ch][p_idx] = (1.f - p_d) / (1.f + p_d);
	}
	_ALWAYS_INLINE_ float _allpass_update(int p_ch, int p_idx, float p_s)
	{
		float a = allpass_a[p_ch][p_idx];
		float y = p_s * -a + allpass_h[p_ch][p_idx];
		allpass_h[p_ch][p_idx] = y * a + p_s;
		return y;
	}

	// PitchShift (lazily allocated) & SpectrumAnalyzer shared fft_size
	int fft_size = 0;
	SMBPitchShift* shift_l = nullptr;
	SMBPitchShift* shift_r = nullptr;

	// Record
	bool is_recording = false;
	Thread io_thread;
	Vector<float> recording_data;
	unsigned int ring_buffer_read_pos = 0;

	// Reverb (lazily allocated)
	LocalVector<float> tmp_src;
	LocalVector<float> tmp_dst;
	Reverb* reverb = nullptr;

	// SpectrumAnalyzer
	Vector<Vector<AudioFrame>> fft_history;
	Vector<float> temporal_fft;
	int temporal_fft_pos = 0;
	int fft_count = 0;
	int fft_pos = 0;
	float mix_rate = 0.0f;

	// StereoEnhance
	float* delay_ringbuff = nullptr;
	unsigned int ringbuff_pos = 0;
	unsigned int ringbuff_mask = 0;

	void _process_amplify(const AudioFrame* p_src_frames, AudioFrame* p_dst_frames, int p_frame_count);
	void _process_capture(const AudioFrame* p_src_frames, AudioFrame* p_dst_frames, int p_frame_count);
	void _process_chorus_chunk(const AudioFrame* p_src_frames, AudioFrame* p_dst_frames, int p_frame_count);
	void _process_chorus(const AudioFrame* p_src_frames, AudioFrame* p_dst_frames, int p_frame_count);
	void _process_compressor(const AudioFrame* p_src_frames, AudioFrame* p_dst_frames, int p_frame_count);
	void _process_delay_chunk(const AudioFrame* p_src_frames, AudioFrame* p_dst_frames, int p_frame_count);
	void _process_delay(const AudioFrame* p_src_frames, AudioFrame* p_dst_frames, int p_frame_count);
	void _process_distortion(const AudioFrame* p_src_frames, AudioFrame* p_dst_frames, int p_frame_count);
	void _process_eq(const AudioFrame* p_src_frames, AudioFrame* p_dst_frames, int p_frame_count);
	template <int S>
	void _process_filter(const AudioFrame* p_src_frames, AudioFrame* p_dst_frames, int p_frame_count);
	void _process_filter_main(const AudioFrame* p_src_frames, AudioFrame* p_dst_frames, int p_frame_count);
	void _process_hard_limiter(const AudioFrame* p_src_frames, AudioFrame* p_dst_frames, int p_frame_count);
	void _process_limiter(const AudioFrame* p_src_frames, AudioFrame* p_dst_frames, int p_frame_count);
	void _process_panner(const AudioFrame* p_src_frames, AudioFrame* p_dst_frames, int p_frame_count);
	void _process_phaser(const AudioFrame* p_src_frames, AudioFrame* p_dst_frames, int p_frame_count);
	void _process_pitch_shift(const AudioFrame* p_src_frames, AudioFrame* p_dst_frames, int p_frame_count);
	void _process_record(const AudioFrame* p_src_frames, AudioFrame* p_dst_frames, int p_frame_count);
	void _process_reverb(const AudioFrame* p_src_frames, AudioFrame* p_dst_frames, int p_frame_count);
	void _process_spectrum_analyzer(const AudioFrame* p_src_frames, AudioFrame* p_dst_frames, int p_frame_count);
	void _process_stereo_enhance(const AudioFrame* p_src_frames, AudioFrame* p_dst_frames, int p_frame_count);

	void _io_thread_process();
	void _io_store_buffer();
	static void _thread_callback(void* _instance);
	void _update_buffer();
	static void _update(void* userdata);
	void init();
	void finish();

	void process(const AudioFrame* p_src_frames, AudioFrame* p_dst_frames, int p_frame_count);
	bool process_silence() const
	{
		return effect_type == AudioEffect::EFFECT_CAPTURE || effect_type == AudioEffect::EFFECT_RECORD;
	}

	explicit AudioEffectState(AudioEffect::Type p_type);
	~AudioEffectState();
};

void AudioEffectInstance::process(const AudioFrame* p_src_frames, AudioFrame* p_dst_frames, int p_frame_count)
{
	if (state) {
		state->process(p_src_frames, p_dst_frames, p_frame_count);
	}
}

bool AudioEffectInstance::process_silence() const
{
	return state ? state->process_silence() : false;
}

Ref<AudioEffectInstance> AudioEffectInstance::create(AudioEffectState* p_state)
{
	Ref<AudioEffectInstance> ins;
	ins.instantiate();
	ins->state = p_state;
	return ins;
}

AudioEffectInstance::~AudioEffectInstance()
{
	if (state) {
		memdelete(state);
		state = nullptr;
	}
}

AudioEffectState::AudioEffectState(AudioEffect::Type p_type) : effect_type(p_type)
{
	if (p_type == AudioEffect::EFFECT_FILTER) {
		for (int i = 0; i < 2; i++) {
			for (int j = 0; j < 4; j++) {
				filter_process[i][j].set_filter(&filter);
			}
		}
	} else if (p_type == AudioEffect::EFFECT_PITCH_SHIFT) {
		shift_l = memnew(SMBPitchShift);
		shift_r = memnew(SMBPitchShift);
	} else if (p_type == AudioEffect::EFFECT_REVERB) {
		reverb = memnew_arr(Reverb, 2);
		tmp_src.resize(Reverb::INPUT_BUFFER_MAX_SIZE);
		tmp_dst.resize(Reverb::INPUT_BUFFER_MAX_SIZE);
		reverb[0].set_mix_rate(AudioServer::get_mix_rate());
		reverb[0].set_extra_spread_base(0);
		reverb[1].set_mix_rate(AudioServer::get_mix_rate());
		reverb[1].set_extra_spread_base(0.000521f);
	}
}

AudioEffectState::~AudioEffectState()
{
	if (effect_type == AudioEffect::EFFECT_RECORD) {
		finish();
	}
	if (shift_l) {
		memdelete(shift_l);
	}
	if (shift_r) {
		memdelete(shift_r);
	}
	if (reverb) {
		memdelete_arr(reverb);
	}
	if (delay_ringbuff) {
		memdelete_arr(delay_ringbuff);
	}
}

void AudioEffectState::process(const AudioFrame* p_src_frames, AudioFrame* p_dst_frames, int p_frame_count)
{
	switch (effect_type) {
	case AudioEffect::EFFECT_AMPLIFY: _process_amplify(p_src_frames, p_dst_frames, p_frame_count); break;
	case AudioEffect::EFFECT_CAPTURE: _process_capture(p_src_frames, p_dst_frames, p_frame_count); break;
	case AudioEffect::EFFECT_CHORUS: _process_chorus(p_src_frames, p_dst_frames, p_frame_count); break;
	case AudioEffect::EFFECT_COMPRESSOR: _process_compressor(p_src_frames, p_dst_frames, p_frame_count); break;
	case AudioEffect::EFFECT_DELAY: _process_delay(p_src_frames, p_dst_frames, p_frame_count); break;
	case AudioEffect::EFFECT_DISTORTION: _process_distortion(p_src_frames, p_dst_frames, p_frame_count); break;
	case AudioEffect::EFFECT_EQ: _process_eq(p_src_frames, p_dst_frames, p_frame_count); break;
	case AudioEffect::EFFECT_FILTER: _process_filter_main(p_src_frames, p_dst_frames, p_frame_count); break;
	case AudioEffect::EFFECT_HARD_LIMITER: _process_hard_limiter(p_src_frames, p_dst_frames, p_frame_count); break;
	case AudioEffect::EFFECT_LIMITER: _process_limiter(p_src_frames, p_dst_frames, p_frame_count); break;
	case AudioEffect::EFFECT_PANNER: _process_panner(p_src_frames, p_dst_frames, p_frame_count); break;
	case AudioEffect::EFFECT_PHASER: _process_phaser(p_src_frames, p_dst_frames, p_frame_count); break;
	case AudioEffect::EFFECT_PITCH_SHIFT: _process_pitch_shift(p_src_frames, p_dst_frames, p_frame_count); break;
	case AudioEffect::EFFECT_RECORD: _process_record(p_src_frames, p_dst_frames, p_frame_count); break;
	case AudioEffect::EFFECT_REVERB: _process_reverb(p_src_frames, p_dst_frames, p_frame_count); break;
	case AudioEffect::EFFECT_SPECTRUM_ANALYZER: _process_spectrum_analyzer(p_src_frames, p_dst_frames, p_frame_count); break;
	case AudioEffect::EFFECT_STEREO_ENHANCE: _process_stereo_enhance(p_src_frames, p_dst_frames, p_frame_count); break;
	}
}

void AudioEffect::_init_config(Type p_type)
{
	config = memnew(AudioEffectConfig(p_type));
}

void AudioEffect::_free_config()
{
	if (config) {
		memdelete(config);
		config = nullptr;
	}
}

AudioEffect::AudioEffect(Type p_type) : effect_type(p_type)
{
	_init_config(p_type);
}

AudioEffect::~AudioEffect()
{
	_free_config();
}

void AudioEffect::set_effect_type(Type p_type)
{
	if (effect_type == p_type && config != nullptr) {
		return;
	}
	AudioServer::lock();
	_free_config();
	effect_type = p_type;
	_init_config(p_type);
	AudioServer::unlock();
}

Ref<AudioEffectInstance> AudioEffect::instantiate()
{
	ERR_FAIL_NULL_V(config, Ref<AudioEffectInstance>());
	static const int fft_sizes[AudioEffectConfig::FFT_SIZE_MAX] = { 256, 512, 1024, 2048, 4096 };
	if (effect_type == EFFECT_CAPTURE) {
		if (!config->buffer_initialized) {
			float target_buffer_size = AudioServer::get_mix_rate() * config->buffer_length_seconds;
			ERR_FAIL_COND_V(
				target_buffer_size <= 0 || target_buffer_size >= (1 << 27), Ref<AudioEffectInstance>());
			config->buffer.resize(Math::nearest_shift((uint32_t)target_buffer_size));
			config->buffer_initialized = true;
		}
		config->clear_buffer();
	}
	AudioEffectState* state = memnew(AudioEffectState(effect_type));
	state->base = Ref<AudioEffect>(this);
	switch (effect_type) {
	case EFFECT_AMPLIFY: {
		state->mix_volume_db = config->volume_db;
		break;
	}
	case EFFECT_CAPTURE:
	case EFFECT_COMPRESSOR:
	case EFFECT_DISTORTION:
	case EFFECT_FILTER:
	case EFFECT_LIMITER:
	case EFFECT_PANNER:
	case EFFECT_REVERB:
		break;
	case EFFECT_CHORUS: {
		for (int i = 0; i < 4; i++) {
			state->filter_h[i] = AudioFrame(0, 0);
			state->cycles[i] = 0;
		}
		float ring_buffer_max_size = AudioEffectConfig::CHORUS_MAX_DELAY_MS +
									 AudioEffectConfig::CHORUS_MAX_DEPTH_MS +
									 AudioEffectConfig::CHORUS_MAX_WIDTH_MS;
		ring_buffer_max_size *= 2;
		ring_buffer_max_size /= 1000.0f;
		ring_buffer_max_size *= AudioServer::get_mix_rate();
		int ringbuff_size = ring_buffer_max_size;
		int bits = 0;
		while (ringbuff_size > 0) {
			bits++;
			ringbuff_size /= 2;
		}
		ringbuff_size = 1 << bits;
		state->buffer_mask = ringbuff_size - 1;
		state->buffer_pos = 0;
		state->audio_buffer.resize(ringbuff_size);
		for (int i = 0; i < ringbuff_size; i++) {
			state->audio_buffer.write[i] = AudioFrame(0, 0);
		}
		break;
	}
	case EFFECT_DELAY: {
		float ring_buffer_max_size = AudioEffectConfig::DELAY_MAX_DELAY_MS + 100;
		ring_buffer_max_size /= 1000.0f;
		ring_buffer_max_size *= AudioServer::get_mix_rate();
		int ringbuff_size = ring_buffer_max_size;
		int bits = 0;
		while (ringbuff_size > 0) {
			bits++;
			ringbuff_size /= 2;
		}
		ringbuff_size = 1 << bits;
		state->ring_buffer_mask = ringbuff_size - 1;
		state->ring_buffer_pos = 0;
		state->ring_buffer.resize(ringbuff_size);
		state->feedback_buffer.resize(ringbuff_size);
		state->feedback_buffer_pos = 0;
		state->h = AudioFrame(0, 0);
		break;
	}
	case EFFECT_EQ: {
		state->gains.resize(config->eq.get_band_count());
		for (int i = 0; i < 2; i++) {
			state->bands[i].resize(config->eq.get_band_count());
			for (int j = 0; j < state->bands[i].size(); j++) {
				state->bands[i].write[j] = config->eq.get_band_processor(j);
			}
		}
		break;
	}
	case EFFECT_HARD_LIMITER: {
		float mix_rate = AudioServer::get_mix_rate();
		for (int i = 0; i < (int)Math::ceil(mix_rate * config->attack) + 1; i++) {
			state->sample_buffer_left.push_back(0.0f);
			state->sample_buffer_right.push_back(0.0f);
		}
		state->gain_samples_to_store = (int)Math::ceil(mix_rate * (config->attack + config->sustain) + 1);
		state->gain_bucket_size = (int)(mix_rate * config->attack);
		for (int i = 0; i < state->gain_samples_to_store; i += state->gain_bucket_size) {
			state->gain_buckets.push_back(1.0f);
		}
		break;
	}
	case EFFECT_PHASER: {
		state->phase = 0;
		state->h = AudioFrame(0, 0);
		break;
	}
	case EFFECT_PITCH_SHIFT: {
		state->fft_size = fft_sizes[config->pitch_fft_size];
		break;
	}
	case EFFECT_RECORD: {
		state->base.unref();
		state->is_recording = false;
		float ring_buffer_max_size = AudioEffectConfig::RECORD_IO_BUFFER_SIZE_MS;
		ring_buffer_max_size /= 1000.0f;
		ring_buffer_max_size *= AudioServer::get_mix_rate();
		int ringbuff_size = ring_buffer_max_size;
		int bits = 0;
		while (ringbuff_size > 0) {
			bits++;
			ringbuff_size /= 2;
		}
		ringbuff_size = 1 << bits;
		state->ring_buffer_mask = ringbuff_size - 1;
		state->ring_buffer_pos = 0;
		state->ring_buffer.resize(ringbuff_size);
		state->ring_buffer_read_pos = 0;

		config->ensure_thread_stopped();
		bool is_currently_recording = false;
		if (config->current_instance.is_valid()) {
			if (const AudioEffectState* prev = config->current_instance->state; prev && prev->effect_type == EFFECT_RECORD) {
				is_currently_recording = prev->is_recording;
			}
		}
		if (is_currently_recording) {
			state->init();
		}
		Ref<AudioEffectInstance> ins = AudioEffectInstance::create(state);
		config->current_instance = ins;
		return ins;
	}
	case EFFECT_SPECTRUM_ANALYZER: {
		state->fft_size = fft_sizes[config->spectrum_fft_size];
		state->mix_rate = AudioServer::get_mix_rate();
		state->fft_count = (config->spectrum_buffer_length / (float(state->fft_size) / state->mix_rate)) + 1;
		state->fft_pos = 0;
		state->fft_history.resize(state->fft_count);
		state->temporal_fft.resize(state->fft_size * 8);
		state->temporal_fft_pos = 0;
		for (int i = 0; i < state->fft_count; i++) {
			state->fft_history.write[i].resize(state->fft_size);
			for (int j = 0; j < state->fft_size; j++) {
				state->fft_history.write[i].write[j] = AudioFrame(0, 0);
			}
		}
		break;
	}
	case EFFECT_STEREO_ENHANCE: {
		float ring_buffer_max_size = AudioEffectState::MAX_DELAY_MS + 2;
		ring_buffer_max_size /= 1000.0f;
		ring_buffer_max_size *= AudioServer::get_mix_rate();
		int ringbuff_size = (int)ring_buffer_max_size;
		int bits = 0;
		while (ringbuff_size > 0) {
			bits++;
			ringbuff_size /= 2;
		}
		ringbuff_size = 1 << bits;
		state->ringbuff_mask = ringbuff_size - 1;
		state->ringbuff_pos = 0;
		state->delay_ringbuff = memnew_arr(float, ringbuff_size);
		break;
	}
	}
	return AudioEffectInstance::create(state);
}

#include "servers/display/display_server.h"

constexpr uint64_t POLYPHONIC_ID_MASK = 0xFFFFFFFF;
constexpr uint64_t POLYPHONIC_INDEX_SHIFT = 32;

PackedVector2Array AudioStreamPlayback::_mix_audio_bind(float p_rate_scale, int p_frames)
{
	Vector<AudioFrame> frames = mix_audio(p_rate_scale, p_frames);

	PackedVector2Array res;
	res.resize(frames.size());

	Vector2* res_ptrw = res.ptrw();
	for (int i = 0; i < frames.size(); i++) {
		res_ptrw[i] = Vector2(frames[i].left, frames[i].right);
	}

	return res;
}

Vector<AudioFrame> AudioStreamPlayback::mix_audio(float p_rate_scale, int p_frames)
{
	Vector<AudioFrame> res;
	res.resize(p_frames);

	int frames = mix(res.ptrw(), p_rate_scale, p_frames);
	res.resize(frames);

	return res;
}

void AudioStreamPlayback::start_playback(double p_from_pos) { start(p_from_pos); }

void AudioStreamPlayback::stop_playback() { stop(); }

void AudioStreamPlayback::seek_playback(double p_time) { seek(p_time); }

Ref<AudioSamplePlayback> AudioStreamPlayback::get_sample_playback() const { return nullptr; }

AudioStreamPlayback::AudioStreamPlayback() {}

AudioStreamPlayback::~AudioStreamPlayback()
{
	if (get_sample_playback().is_valid() && likely(AudioServer::is_initialized())) {
		AudioServer::stop_sample_playback(get_sample_playback());
	}
}

void AudioStreamPlayback::begin_resample()
{
	// clear cubic interpolation history
	internal_buffer[0] = AudioFrame(0.0, 0.0);
	internal_buffer[1] = AudioFrame(0.0, 0.0);
	internal_buffer[2] = AudioFrame(0.0, 0.0);
	internal_buffer[3] = AudioFrame(0.0, 0.0);
	// mix buffer
	_mix_internal(internal_buffer + 4, INTERNAL_BUFFER_LEN);
	mix_offset = 0;
}

int AudioStreamPlayback::mix(AudioFrame* p_buffer, float p_rate_scale, int p_frames)
{
	float srate = get_stream_sampling_rate();
	if (srate <= 0.0f) {
		return 0;
	}
	float target_rate = AudioServer::get_mix_rate();
	float playback_speed_scale = AudioServer::get_playback_speed_scale();

	uint64_t mix_increment = uint64_t(
		((srate * p_rate_scale * playback_speed_scale) / double(target_rate)) *
		double(FP_LEN));

	int mixed_frames_total = -1;

	int i;
	for (i = 0; i < p_frames; i++) {
		uint32_t idx = CUBIC_INTERP_HISTORY + uint32_t(mix_offset >> FP_BITS);
		// standard cubic interpolation (great quality/performance ratio)
		// this used to be moved to a LUT for greater performance, but nowadays CPU speed is
		// generally faster than memory.
		float mu = (mix_offset & FP_MASK) / float(FP_LEN);
		AudioFrame y0 = internal_buffer[idx - 3];
		AudioFrame y1 = internal_buffer[idx - 2];
		AudioFrame y2 = internal_buffer[idx - 1];
		AudioFrame y3 = internal_buffer[idx - 0];

		if (idx >= internal_buffer_end && mixed_frames_total == -1) {
			// The internal buffer ends somewhere in this range, and we haven't yet recorded the
			// number of good frames we have.
			mixed_frames_total = i;
		}

		float mu2 = mu * mu;
		float h11 = mu2 * (mu - 1);
		float z = mu2 - h11;
		float h01 = z - h11;
		float h10 = mu - z;

		p_buffer[i] = y1 + (y2 - y1) * h01 + ((y2 - y0) * h10 + (y3 - y1) * h11) * 0.5;

		mix_offset += mix_increment;

		while ((mix_offset >> FP_BITS) >= INTERNAL_BUFFER_LEN) {
			internal_buffer[0] = internal_buffer[INTERNAL_BUFFER_LEN + 0];
			internal_buffer[1] = internal_buffer[INTERNAL_BUFFER_LEN + 1];
			internal_buffer[2] = internal_buffer[INTERNAL_BUFFER_LEN + 2];
			internal_buffer[3] = internal_buffer[INTERNAL_BUFFER_LEN + 3];
			int mixed_frames = _mix_internal(internal_buffer + 4, INTERNAL_BUFFER_LEN);
			if (mixed_frames != INTERNAL_BUFFER_LEN) {
				// internal_buffer[mixed_frames] is the first frame of silence.
				internal_buffer_end = mixed_frames;
			}
			else {
				// The internal buffer does not contain the first frame of silence.
				internal_buffer_end = -1;
			}
			mix_offset -= (INTERNAL_BUFFER_LEN << FP_BITS);
		}
	}
	if (mixed_frames_total == -1 && i == p_frames) {
		mixed_frames_total = p_frames;
	}
	return mixed_frames_total;
}

void AudioStream::tag_used(float p_offset)
{
	if (tagged_frame != AudioServer::get_mixed_frames()) {
		offset_count = 0;
		tagged_frame = AudioServer::get_mixed_frames();
	}
	if (offset_count < MAX_TAGGED_OFFSETS) {
		tagged_offsets[offset_count++] = p_offset;
	}
}

uint64_t AudioStream::get_tagged_frame() const { return tagged_frame; }

uint32_t AudioStream::get_tagged_frame_count() const { return offset_count; }

Ref<AudioSample> AudioStream::generate_sample() const
{
	Ref<AudioSample> as = memnew(AudioSample);
	return as;
}

float AudioStream::get_tagged_frame_offset(int p_index) const
{
	ERR_FAIL_INDEX_V(p_index, MAX_TAGGED_OFFSETS, 0);
	return tagged_offsets[p_index];
}

double AudioStream::get_bpm() const { return 0.0; }

bool AudioStream::has_loop() const { return false; }

int AudioStream::get_bar_beats() const { return 4; }

int AudioStream::get_beat_count() const { return 0; }

double AudioStream::get_length() const { return 0.0; }

Ref<AudioStreamPlayback> AudioStream::instantiate_playback() { return Ref<AudioStreamPlayback>(); }

String AudioStream::get_stream_name() const { return ""; }

bool AudioStream::is_monophonic() const { return false; }

double AudioStreamPlayback::get_playback_position() const { return 0.0; }

bool AudioStreamPlayback::is_playing() const { return false; }

void AudioStreamPlayback::start(double p_from_pos) {}

void AudioStreamPlayback::stop() {}

int AudioStreamPlayback::_mix_internal(AudioFrame* p_buffer, int p_frames) { return 0; }

float AudioStreamPlayback::get_stream_sampling_rate() { return 0.0f; }

float AudioStreamPlayback::get_stream_sampling_rate() const { return 0.0f; }

int AudioStreamPlayback::get_loop_count() const { return 0; }

void AudioStreamPlayback::seek(double p_time) {}

void AudioStreamPlayback::tag_used_streams() {}

///////////////////////////////////////
// AudioStreamGenerator / AudioStreamGeneratorPlayback

void AudioStreamGenerator::set_source_mode(SourceMode p_mode)
{
	ERR_FAIL_UNSIGNED_INDEX(p_mode, 2);
	if (source_mode == p_mode) {
		return;
	}
	AudioServer::lock();
	source_mode = p_mode;
	for (AudioStreamGeneratorPlayback* pb : playbacks) {
		pb->stop();
		if (source_mode == SOURCE_BUFFER && pb->buffer.size() == 0) {
			uint32_t target_buffer_size = _get_target_rate() * buffer_len;
			pb->buffer.resize(Math::nearest_shift(target_buffer_size));
			pb->buffer.clear();
		}
	}
	AudioServer::unlock();
}

AudioStreamGenerator::SourceMode AudioStreamGenerator::get_source_mode() const
{
	return source_mode;
}

void AudioStreamGenerator::set_mix_rate(float p_mix_rate) { mix_rate = p_mix_rate; }

float AudioStreamGenerator::get_mix_rate() const { return mix_rate; }

void AudioStreamGenerator::set_mix_rate_mode(
	AudioStreamGenerator::AudioStreamGeneratorMixRate p_mix_rate_mode)
{
	ERR_FAIL_INDEX(p_mix_rate_mode, AudioStreamGeneratorMixRate::MIX_RATE_MAX);
	mix_rate_mode = p_mix_rate_mode;
}

AudioStreamGenerator::AudioStreamGeneratorMixRate AudioStreamGenerator::get_mix_rate_mode() const
{
	return mix_rate_mode;
}

void AudioStreamGenerator::set_buffer_length(float p_seconds) { buffer_len = p_seconds; }

float AudioStreamGenerator::get_buffer_length() const { return buffer_len; }

float AudioStreamGenerator::_get_target_rate() const
{
	switch (mix_rate_mode) {
	case AudioStreamGeneratorMixRate::MIX_RATE_OUTPUT:
		return AudioServer::get_mix_rate();
	case AudioStreamGeneratorMixRate::MIX_RATE_INPUT:
		return AudioServer::get_input_mix_rate();
	default:
		return mix_rate;
	}
}

Ref<AudioStreamPlayback> AudioStreamGenerator::instantiate_playback()
{
	Ref<AudioStreamGeneratorPlayback> playback;
	playback.instantiate();
	playback->generator = Ref<AudioStreamGenerator>(this);
	playbacks.insert(playback.ptr());
	if (source_mode == SOURCE_BUFFER) {
		uint32_t target_buffer_size = _get_target_rate() * buffer_len;
		playback->buffer.resize(Math::nearest_shift(target_buffer_size));
		playback->buffer.clear();
	}
	return playback;
}

double AudioStreamGenerator::get_length() const { return 0; }

bool AudioStreamGenerator::is_monophonic() const { return true; }

bool AudioStreamGeneratorPlayback::push_frame(const Vector2& p_frame)
{
	if (buffer.space_left() < 1) {
		return false;
	}

	AudioFrame f(p_frame);

	buffer.write(&f, 1);
	return true;
}

bool AudioStreamGeneratorPlayback::can_push_buffer(int p_frames) const
{
	return buffer.space_left() >= p_frames;
}

bool AudioStreamGeneratorPlayback::push_buffer(const PackedVector2Array& p_frames)
{
	int to_write = p_frames.size();
	if (buffer.space_left() < to_write) {
		return false;
	}

	const Vector2* r = p_frames.ptr();
	if constexpr (sizeof(real_t) == 4) {
		// write directly
		buffer.write((const AudioFrame*)r, to_write);
	}
	else {
		// convert from double
		AudioFrame buf[2048];
		int ofs = 0;
		while (to_write) {
			int w = MIN(to_write, 2048);
			for (int i = 0; i < w; i++) {
				buf[i] = AudioFrame(r[i + ofs]);
			}
			buffer.write(buf, w);
			ofs += w;
			to_write -= w;
		}
	}
	return true;
}

int AudioStreamGeneratorPlayback::get_frames_available() const { return buffer.space_left(); }

int AudioStreamGeneratorPlayback::get_skips() const { return skips; }

void AudioStreamGeneratorPlayback::clear_buffer()
{
	ERR_FAIL_COND(active);
	buffer.clear();
	mixed = 0;
}

int AudioStreamGeneratorPlayback::mix(AudioFrame* p_buffer, float p_rate_scale, int p_frames)
{
	return AudioStreamPlaybackResampled::mix(p_buffer, p_rate_scale, p_frames);
}

int AudioStreamGeneratorPlayback::_mix_internal(AudioFrame* p_buffer, int p_frames)
{
	if (!active || generator.is_null()) {
		return 0;
	}

	if (generator->source_mode == AudioStreamGenerator::SOURCE_MICROPHONE) {
		return 0;
	}

	int read_amount = buffer.data_left();
	if (p_frames < read_amount) {
		read_amount = p_frames;
	}

	buffer.read(p_buffer, read_amount);

	if (read_amount < p_frames) {
		// Fill with zeros as fallback in case of buffer underrun.
		for (int i = read_amount; i < p_frames; i++) {
			p_buffer[i] = AudioFrame(0, 0);
		}
		skips++;
	}

	mixed += p_frames / generator->_get_target_rate();
	return p_frames;
}

float AudioStreamGeneratorPlayback::get_stream_sampling_rate()
{
	if (generator.is_null()) {
		return 44100.0f;
	}
	if (generator->source_mode == AudioStreamGenerator::SOURCE_MICROPHONE) {
		return AudioDriverManager::get_active_driver()->get_input_mix_rate();
	}
	return generator->_get_target_rate();
}

void AudioStreamGeneratorPlayback::start(double p_from_pos)
{
	if (generator.is_valid() &&
		generator->source_mode == AudioStreamGenerator::SOURCE_MICROPHONE) {
		if (active) {
			return;
		}
		input_ofs = 0;
		if (AudioServer::set_input_device_active(true) == OK) {
			active = true;
			using_microphone = true;
			begin_resample();
		}
		return;
	}

	if (mixed == 0.0f) {
		begin_resample();
	}
	skips = 0;
	active = true;
	mixed = 0.0f;
}

void AudioStreamGeneratorPlayback::stop()
{
	if (active) {
		if (using_microphone) {
			AudioServer::set_input_device_active(false);
			using_microphone = false;
		}
		active = false;
	}
}

bool AudioStreamGeneratorPlayback::is_playing() const { return active; }

int AudioStreamGeneratorPlayback::get_loop_count() const { return 0; }

double AudioStreamGeneratorPlayback::get_playback_position() const
{
	if (generator.is_valid() &&
		generator->source_mode == AudioStreamGenerator::SOURCE_MICROPHONE) {
		return 0;
	}
	return mixed;
}

void AudioStreamGeneratorPlayback::seek(double p_time)
{
	// No seek possible for generator or microphone input.
}

void AudioStreamGeneratorPlayback::tag_used_streams()
{
	if (generator.is_valid()) {
		generator->tag_used(0);
	}
}

AudioStreamGeneratorPlayback::AudioStreamGeneratorPlayback() {}

AudioStreamGeneratorPlayback::~AudioStreamGeneratorPlayback()
{
	if (generator.is_valid()) {
		generator->playbacks.erase(this);
	}
	stop();
}

///////////////////////////////////////
// AudioStreamPolyphonic / AudioStreamPlaybackPolyphonic

AudioStreamPolyphonic::AudioStreamPolyphonic() {}

void AudioStreamPolyphonic::set_mode(Mode p_mode)
{
	ERR_FAIL_UNSIGNED_INDEX(p_mode, 2);
	mode = p_mode;
}

AudioStreamPolyphonic::Mode AudioStreamPolyphonic::get_mode() const { return mode; }

void AudioStreamPolyphonic::set_polyphony(int p_voices)
{
	ERR_FAIL_COND(p_voices < 0 || p_voices > 128);
	polyphony = p_voices;
}

int AudioStreamPolyphonic::get_polyphony() const { return polyphony; }

void AudioStreamPolyphonic::add_stream(int p_index, Ref<AudioStream> p_stream, float p_weight)
{
	if (p_index < 0) {
		p_index = audio_stream_pool.size();
	}
	ERR_FAIL_COND(p_index > audio_stream_pool.size());
	PoolEntry entry(p_stream, p_weight);
	audio_stream_pool.insert(p_index, entry);
}

void AudioStreamPolyphonic::move_stream(int p_index_from, int p_index_to)
{
	ERR_FAIL_INDEX(p_index_from, audio_stream_pool.size());
	if (p_index_to < 0) {
		p_index_to = audio_stream_pool.size() - 1;
	}
	ERR_FAIL_INDEX(p_index_to, audio_stream_pool.size());
	PoolEntry entry = audio_stream_pool[p_index_from];
	audio_stream_pool.remove_at(p_index_from);
	audio_stream_pool.insert(p_index_to, entry);
}

void AudioStreamPolyphonic::remove_stream(int p_index)
{
	ERR_FAIL_INDEX(p_index, audio_stream_pool.size());
	audio_stream_pool.remove_at(p_index);
}

void AudioStreamPolyphonic::set_stream(int p_index, Ref<AudioStream> p_stream)
{
	ERR_FAIL_INDEX(p_index, audio_stream_pool.size());
	audio_stream_pool.write[p_index].first = p_stream;
}

Ref<AudioStream> AudioStreamPolyphonic::get_stream(int p_index) const
{
	ERR_FAIL_INDEX_V(p_index, audio_stream_pool.size(), nullptr);
	return audio_stream_pool[p_index].first;
}

void AudioStreamPolyphonic::set_stream_probability_weight(int p_index, float p_weight)
{
	ERR_FAIL_INDEX(p_index, audio_stream_pool.size());
	audio_stream_pool.write[p_index].second = p_weight;
}

float AudioStreamPolyphonic::get_stream_probability_weight(int p_index) const
{
	ERR_FAIL_INDEX_V(p_index, audio_stream_pool.size(), 0);
	return audio_stream_pool[p_index].second;
}

void AudioStreamPolyphonic::set_streams_count(int p_count)
{
	int prev = audio_stream_pool.size();
	audio_stream_pool.resize(p_count);
	for (int i = prev; i < p_count; i++) {
		audio_stream_pool.write[i].second = 1.0f;
	}
}

int AudioStreamPolyphonic::get_streams_count() const { return audio_stream_pool.size(); }

void AudioStreamPolyphonic::set_random_pitch(float p_pitch)
{
	if (p_pitch < 1) {
		p_pitch = 1;
	}
	random_pitch_scale = p_pitch;
}

float AudioStreamPolyphonic::get_random_pitch() const { return random_pitch_scale; }

void AudioStreamPolyphonic::set_random_pitch_semitones(float p_semitones)
{
	random_pitch_scale = powf(2, p_semitones * 0.08333333f);
}

float AudioStreamPolyphonic::get_random_pitch_semitones() const
{
	return 12.0f * log2f(MAX(1.0f, random_pitch_scale));
}

void AudioStreamPolyphonic::set_random_volume_offset_db(float p_volume_offset_db)
{
	if (p_volume_offset_db < 0) {
		p_volume_offset_db = 0;
	}
	random_volume_offset_db = p_volume_offset_db;
}

float AudioStreamPolyphonic::get_random_volume_offset_db() const
{
	return random_volume_offset_db;
}

void AudioStreamPolyphonic::set_playback_mode(PlaybackMode p_playback_mode)
{
	playback_mode = p_playback_mode;
}

AudioStreamPolyphonic::PlaybackMode AudioStreamPolyphonic::get_playback_mode() const
{
	return playback_mode;
}

Ref<AudioStreamPlayback> AudioStreamPolyphonic::instance_playback_random()
{
	Ref<AudioStreamPlaybackPolyphonic> playback;
	playback.instantiate();
	playback->mode = MODE_RANDOMIZER;
	playback->parent_stream = Ref<AudioStreamPolyphonic>(this);
	playbacks.insert(playback.ptr());

	double total_weight = 0;
	Vector<PoolEntry> local_pool;
	for (const PoolEntry& entry : audio_stream_pool) {
		if (entry.first.is_valid() && entry.second > 0) {
			local_pool.push_back(entry);
			total_weight += entry.second;
		}
	}
	if (local_pool.is_empty()) {
		return playback;
	}
	double chosen_cumulative_weight = Math::random(0.0, total_weight);
	double cumulative_weight = 0;
	for (PoolEntry& entry : local_pool) {
		cumulative_weight += entry.second;
		if (cumulative_weight > chosen_cumulative_weight) {
			playback->randomizer_playback = entry.first->instantiate_playback();
			last_playback = entry.first;
			break;
		}
	}
	if (playback->randomizer_playback.is_null()) {
		// This indicates a floating point error. Take the last element.
		last_playback = local_pool[local_pool.size() - 1].first;
		playback->randomizer_playback =
			local_pool.write[local_pool.size() - 1].first->instantiate_playback();
	}
	return playback;
}

Ref<AudioStreamPlayback> AudioStreamPolyphonic::instance_playback_no_repeats()
{
	Ref<AudioStreamPlaybackPolyphonic> playback;

	double total_weight = 0;
	Vector<PoolEntry> local_pool;
	for (const PoolEntry& entry : audio_stream_pool) {
		if (entry.first == last_playback) {
			continue;
		}
		if (entry.first.is_valid() && entry.second > 0) {
			local_pool.push_back(entry);
			total_weight += entry.second;
		}
	}
	if (local_pool.is_empty()) {
		// There is only one sound to choose from.
		// Always play a random sound while allowing repeats (which always plays the same sound).
		return instance_playback_random();
	}

	playback.instantiate();
	playback->mode = MODE_RANDOMIZER;
	playback->parent_stream = Ref<AudioStreamPolyphonic>(this);
	playbacks.insert(playback.ptr());

	double chosen_cumulative_weight = Math::random(0.0, total_weight);
	double cumulative_weight = 0;
	for (PoolEntry& entry : local_pool) {
		cumulative_weight += entry.second;
		if (cumulative_weight > chosen_cumulative_weight) {
			last_playback = entry.first;
			playback->randomizer_playback = entry.first->instantiate_playback();
			break;
		}
	}
	if (playback->randomizer_playback.is_null()) {
		// This indicates a floating point error. Take the last element.
		last_playback = local_pool[local_pool.size() - 1].first;
		playback->randomizer_playback =
			local_pool.write[local_pool.size() - 1].first->instantiate_playback();
	}
	return playback;
}

Ref<AudioStreamPlayback> AudioStreamPolyphonic::instance_playback_sequential()
{
	Ref<AudioStreamPlaybackPolyphonic> playback;
	playback.instantiate();
	playback->mode = MODE_RANDOMIZER;
	playback->parent_stream = Ref<AudioStreamPolyphonic>(this);
	playbacks.insert(playback.ptr());

	Vector<Ref<AudioStream>> local_pool;
	for (const PoolEntry& entry : audio_stream_pool) {
		if (entry.first.is_null()) {
			continue;
		}
		if (local_pool.has(entry.first)) {
			WARN_PRINT("Duplicate stream in sequential playback pool");
			continue;
		}
		local_pool.push_back(entry.first);
	}
	if (local_pool.is_empty()) {
		return playback;
	}
	bool found_last_stream = false;
	for (Ref<AudioStream>& entry : local_pool) {
		if (found_last_stream) {
			last_playback = entry;
			playback->randomizer_playback = entry->instantiate_playback();
			break;
		}
		if (entry == last_playback) {
			found_last_stream = true;
		}
	}
	if (playback->randomizer_playback.is_null()) {
		// Wrap around
		last_playback = local_pool[0];
		playback->randomizer_playback = local_pool.write[0]->instantiate_playback();
	}
	return playback;
}

Ref<AudioStreamPlayback> AudioStreamPolyphonic::instantiate_playback()
{
	if (mode == MODE_RANDOMIZER) {
		switch (playback_mode) {
		case PLAYBACK_RANDOM:
			return instance_playback_random();
		case PLAYBACK_RANDOM_NO_REPEATS:
			return instance_playback_no_repeats();
		case PLAYBACK_SEQUENTIAL:
			return instance_playback_sequential();
		default:
			ERR_FAIL_V_MSG(nullptr, "Unhandled playback mode.");
		}
	}

	Ref<AudioStreamPlaybackPolyphonic> playback;
	playback.instantiate();
	playback->mode = MODE_POLYPHONIC;
	playback->parent_stream = Ref<AudioStreamPolyphonic>(this);
	playback->streams.resize(polyphony);
	return playback;
}

double AudioStreamPolyphonic::get_length() const
{
	if (mode == MODE_RANDOMIZER) {
		if (!last_playback.is_valid()) {
			return 0;
		}
		return last_playback->get_length();
	}
	return 0.0;
}

bool AudioStreamPolyphonic::is_monophonic() const
{
	if (mode == MODE_RANDOMIZER) {
		for (const PoolEntry& entry : audio_stream_pool) {
			if (entry.first.is_valid() && entry.first->is_monophonic()) {
				return true;
			}
		}
		return false;
	}
	return true; // Avoids stream players instantiating more than one polyphonic playback.
}

void AudioStreamPlaybackPolyphonic::start(double p_from_pos)
{
	if (mode == AudioStreamPolyphonic::MODE_RANDOMIZER) {
		randomizer_playing = randomizer_playback;
		if (parent_stream.is_valid()) {
			// GH-10238 : Pitch_scale is multiplicative, so picking a random number for it without
			// log conversion will bias it towards higher pitches (0.5 is down one octave, 2.0 is up
			// one octave).
			float range_from = Math::log(1.0f / parent_stream->random_pitch_scale);
			float range_to = Math::log(parent_stream->random_pitch_scale);

			pitch_scale = Math::exp(range_from + Math::randf() * (range_to - range_from));

			float vol_from = -parent_stream->random_volume_offset_db;
			float vol_to = parent_stream->random_volume_offset_db;

			float volume_offset_db = vol_from + Math::randf() * (vol_to - vol_from);
			volume_scale = Math::db_to_linear(volume_offset_db);
		}
		else {
			pitch_scale = 1.0f;
			volume_scale = 1.0f;
		}

		if (randomizer_playing.is_valid()) {
			randomizer_playing->start(p_from_pos);
		}
		return;
	}

	if (active) {
		stop();
	}

	active = true;
}

void AudioStreamPlaybackPolyphonic::stop()
{
	if (mode == AudioStreamPolyphonic::MODE_RANDOMIZER) {
		if (randomizer_playing.is_valid()) {
			randomizer_playing->stop();
		}
		return;
	}

	if (!active) {
		return;
	}

	bool locked = false;
	for (Stream& s : streams) {
		if (s.active.is_set()) {
			// Need locking because something may still be mixing.
			if (!locked) {
				locked = true;
				AudioServer::lock();
			}
		}
		s.active.clear();
		s.finish_request.clear();
		s.stream_playback.unref();
		s.stream.unref();
	}
	if (locked) {
		AudioServer::unlock();
	}

	active = false;
}

bool AudioStreamPlaybackPolyphonic::is_playing() const
{
	if (mode == AudioStreamPolyphonic::MODE_RANDOMIZER) {
		if (randomizer_playing.is_valid()) {
			return randomizer_playing->is_playing();
		}
		return false;
	}
	return active;
}

int AudioStreamPlaybackPolyphonic::get_loop_count() const
{
	if (mode == AudioStreamPolyphonic::MODE_RANDOMIZER) {
		if (randomizer_playing.is_valid()) {
			return randomizer_playing->get_loop_count();
		}
		return 0;
	}
	return 0;
}

double AudioStreamPlaybackPolyphonic::get_playback_position() const
{
	if (mode == AudioStreamPolyphonic::MODE_RANDOMIZER) {
		if (randomizer_playing.is_valid()) {
			return randomizer_playing->get_playback_position();
		}
		return 0;
	}
	return 0;
}

void AudioStreamPlaybackPolyphonic::seek(double p_time)
{
	if (mode == AudioStreamPolyphonic::MODE_RANDOMIZER) {
		if (randomizer_playing.is_valid()) {
			randomizer_playing->seek(p_time);
		}
		return;
	}
	// Ignored in polyphonic mode.
}

void AudioStreamPlaybackPolyphonic::tag_used_streams()
{
	if (mode == AudioStreamPolyphonic::MODE_RANDOMIZER) {
		Ref<AudioStreamPlayback> p = randomizer_playing; // Thread safety
		if (p.is_valid()) {
			p->tag_used_streams();
		}
		if (parent_stream.is_valid()) {
			parent_stream->tag_used(0);
		}
		return;
	}

	for (Stream& s : streams) {
		if (s.active.is_set()) {
			s.stream_playback->tag_used_streams();
		}
	}
}

int AudioStreamPlaybackPolyphonic::mix(AudioFrame* p_buffer, float p_rate_scale, int p_frames)
{
	if (mode == AudioStreamPolyphonic::MODE_RANDOMIZER) {
		if (randomizer_playing.is_valid()) {
			int mixed_samples =
				randomizer_playing->mix(p_buffer, p_rate_scale * pitch_scale, p_frames);
			for (int samp = 0; samp < mixed_samples; samp++) {
				p_buffer[samp] *= volume_scale;
			}
			return mixed_samples;
		}
		else {
			for (int i = 0; i < p_frames; i++) {
				p_buffer[i] = AudioFrame(0, 0);
			}
			return p_frames;
		}
	}

	if (!active) {
		return 0;
	}

	// Pre-clear buffer.
	for (int i = 0; i < p_frames; i++) {
		p_buffer[i] = AudioFrame(0, 0);
	}

	for (Stream& s : streams) {
		if (!s.active.is_set()) {
			continue;
		}

		if (s.stream_playback->get_is_sample()) {
			if (s.finish_request.is_set()) {
				s.active.clear();
				AudioServer::stop_sample_playback(s.stream_playback->get_sample_playback());
			}
			continue;
		}

		float volume_db = s.volume_db; // Copy because it can be overridden at any time.
		float next_volume = Math::db_to_linear(volume_db);
		s.prev_volume_db = volume_db;

		if (s.finish_request.is_set()) {
			if (s.pending_play.is_set()) {
				// Did not get the chance to play, was finalized too soon.
				s.active.clear();
				continue;
			}
			next_volume = 0;
		}

		if (s.pending_play.is_set()) {
			s.stream_playback->start(s.play_offset);
			s.pending_play.clear();
		}
		float prev_volume = Math::db_to_linear(s.prev_volume_db);

		float volume_inc = (next_volume - prev_volume) / float(p_frames);

		int todo = p_frames;
		int offset = 0;
		float volume = prev_volume;

		bool stream_done = false;

		while (todo) {
			int to_mix = MIN(todo, int(INTERNAL_BUFFER_LEN));
			int mixed =
				s.stream_playback->mix(internal_buffer, p_rate_scale * s.pitch_scale, to_mix);

			for (int i = 0; i < to_mix; i++) {
				p_buffer[offset + i] += internal_buffer[i] * volume;
				volume += volume_inc;
			}

			if (mixed < to_mix) {
				// Stream is done.
				s.active.clear();
				stream_done = true;
				break;
			}

			todo -= to_mix;
			offset += to_mix;
		}

		if (stream_done) {
			continue;
		}

		if (s.finish_request.is_set()) {
			s.active.clear();
		}
	}

	return p_frames;
}

AudioStreamPlaybackPolyphonic::ID AudioStreamPlaybackPolyphonic::play_stream(
	const Ref<AudioStream>& p_stream, float p_from_offset, float p_volume_db, float p_pitch_scale,
	AudioServer::PlaybackType p_playback_type, const String& p_bus)
{
	ERR_FAIL_COND_V(p_stream.is_null(), INVALID_ID);

	AudioServer::PlaybackType pb_type =
		p_playback_type == AudioServer::PlaybackType::PLAYBACK_TYPE_DEFAULT
			? AudioServer::get_default_playback_type()
			: p_playback_type;

	for (uint32_t i = 0; i < streams.size(); i++) {
		if (streams[i].active.is_set() && streams[i].stream_playback->get_is_sample()) {
			Ref<AudioSamplePlayback> active_sample_playback =
				streams[i].stream_playback->get_sample_playback();
			if (active_sample_playback.is_null() ||
				!AudioServer::is_sample_playback_active(active_sample_playback)) {
				streams[i].active.clear();
			}
		}

		if (!streams[i].active.is_set()) {
			// Can use this stream, as it's not active.
			streams[i].stream = p_stream;
			streams[i].stream_playback = streams[i].stream->instantiate_playback();
			streams[i].play_offset = p_from_offset;
			streams[i].volume_db = p_volume_db;
			streams[i].prev_volume_db = p_volume_db;
			streams[i].pitch_scale = p_pitch_scale;
			streams[i].id = id_counter++;
			streams[i].finish_request.clear();
			streams[i].pending_play.set();
			streams[i].active.set();

			// Sample playback.
			if (pb_type == AudioServer::PlaybackType::PLAYBACK_TYPE_SAMPLE &&
				p_stream->can_be_sampled()) {
				streams[i].stream_playback->set_is_sample(true);
				if (!AudioServer::is_stream_registered_as_sample(p_stream)) {
					AudioServer::register_stream_as_sample(p_stream);
				}
				float linear_volume = Math::db_to_linear(p_volume_db);
				Ref<AudioSamplePlayback> sp;
				sp.instantiate();
				sp->stream = streams[i].stream;
				sp->offset = p_from_offset;
				sp->volume_vector.resize(4);
				sp->volume_vector.write[0] = AudioFrame(linear_volume, linear_volume);
				sp->volume_vector.write[1] = AudioFrame(linear_volume, /* LFE= */ 1.0f);
				sp->volume_vector.write[2] = AudioFrame(linear_volume, linear_volume);
				sp->volume_vector.write[3] = AudioFrame(linear_volume, linear_volume);
				sp->bus = p_bus;

				if (streams[i].stream_playback->get_sample_playback().is_valid()) {
					AudioServer::stop_playback_stream(streams[i].stream_playback);
				}

				streams[i].stream_playback->set_sample_playback(sp);
				AudioServer::start_sample_playback(sp);
			}

			return (ID(i) << POLYPHONIC_INDEX_SHIFT) | ID(streams[i].id);
		}
	}

	return INVALID_ID;
}

AudioStreamPlaybackPolyphonic::Stream* AudioStreamPlaybackPolyphonic::_find_stream(int64_t p_id)
{
	uint32_t index = static_cast<uint64_t>(p_id) >> POLYPHONIC_INDEX_SHIFT;
	if (index >= streams.size()) {
		return nullptr;
	}
	if (!streams[index].active.is_set()) {
		return nullptr; // Not active, no longer exists.
	}
	int64_t id = static_cast<uint64_t>(p_id) & POLYPHONIC_ID_MASK;
	if (streams[index].id != id) {
		return nullptr;
	}
	return &streams[index];
}

const AudioStreamPlaybackPolyphonic::Stream* AudioStreamPlaybackPolyphonic::_find_stream(
	int64_t p_id) const
{
	uint32_t index = static_cast<uint64_t>(p_id) >> POLYPHONIC_INDEX_SHIFT;
	if (index >= streams.size()) {
		return nullptr;
	}
	if (!streams[index].active.is_set()) {
		return nullptr; // Not active, no longer exists.
	}
	int64_t id = static_cast<uint64_t>(p_id) & POLYPHONIC_ID_MASK;
	if (streams[index].id != id) {
		return nullptr;
	}
	return &streams[index];
}

void AudioStreamPlaybackPolyphonic::set_stream_volume(ID p_stream_id, float p_volume_db)
{
	Stream* s = _find_stream(p_stream_id);
	if (!s) {
		return;
	}
	s->volume_db = p_volume_db;
}

void AudioStreamPlaybackPolyphonic::set_stream_pitch_scale(ID p_stream_id, float p_pitch_scale)
{
	Stream* s = _find_stream(p_stream_id);
	if (!s) {
		return;
	}
	s->pitch_scale = p_pitch_scale;
}

bool AudioStreamPlaybackPolyphonic::is_stream_playing(ID p_stream_id) const
{
	return _find_stream(p_stream_id) != nullptr;
}

void AudioStreamPlaybackPolyphonic::stop_stream(ID p_stream_id)
{
	Stream* s = _find_stream(p_stream_id);
	if (!s) {
		return;
	}
	s->finish_request.set();
}

void AudioStreamPlaybackPolyphonic::set_is_sample(bool p_is_sample) { _is_sample = p_is_sample; }

bool AudioStreamPlaybackPolyphonic::get_is_sample() const { return _is_sample; }

Ref<AudioSamplePlayback> AudioStreamPlaybackPolyphonic::get_sample_playback() const
{
	return sample_playback;
}

void AudioStreamPlaybackPolyphonic::set_sample_playback(const Ref<AudioSamplePlayback>& p_playback)
{
	sample_playback = p_playback;
	if (sample_playback.is_valid()) {
		sample_playback->stream_playback = Ref<AudioStreamPlayback>(this);
	}
}

AudioStreamPlaybackPolyphonic::AudioStreamPlaybackPolyphonic() {}

AudioStreamPlaybackPolyphonic::~AudioStreamPlaybackPolyphonic()
{
	if (mode == AudioStreamPolyphonic::MODE_RANDOMIZER && parent_stream.is_valid()) {
		parent_stream->playbacks.erase(this);
	}
}

#include "servers/display/display_server.h"

#include <cmath>
#include <cstring>

// 1. Amplify

void AudioEffectState::_process_amplify(
	const AudioFrame* p_src_frames, AudioFrame* p_dst_frames, int p_frame_count)
{
	const AudioEffectConfig* cfg = base.is_valid() ? base->get_config() : nullptr;
	ERR_FAIL_NULL(cfg);

	float volume_db = cfg->volume_db;
	float vol = Math::db_to_linear(mix_volume_db);
	float vol_inc = (Math::db_to_linear(volume_db) - vol) / float(p_frame_count);

	for (int i = 0; i < p_frame_count; i++) {
		p_dst_frames[i] = p_src_frames[i] * vol;
		vol += vol_inc;
	}
	mix_volume_db = volume_db;
}

// 2. Capture

void AudioEffectState::_process_capture(
	const AudioFrame* p_src_frames, AudioFrame* p_dst_frames, int p_frame_count)
{
	AudioEffectConfig* cfg = base.is_valid() ? base->get_config() : nullptr;
	ERR_FAIL_NULL(cfg);

	RingBuffer<AudioFrame>& buffer = cfg->buffer;

	for (int i = 0; i < p_frame_count; i++) {
		p_dst_frames[i] = p_src_frames[i];
	}

	if (buffer.space_left() >= p_frame_count) {
		int32_t ret = buffer.write(p_src_frames, p_frame_count);
		ERR_FAIL_COND_MSG(ret != p_frame_count,
			"Failed to add data to effect capture ring buffer despite sufficient space.");
		cfg->pushed_frames.add(p_frame_count);
	}
	else {
		cfg->discarded_frames.add(p_frame_count);
	}
}


// 3. Chorus

void AudioEffectState::_process_chorus(
	const AudioFrame* p_src_frames, AudioFrame* p_dst_frames, int p_frame_count)
{
	int todo = p_frame_count;

	while (todo) {
		int to_mix = MIN(todo, 256);

		_process_chorus_chunk(p_src_frames, p_dst_frames, to_mix);

		p_src_frames += to_mix;
		p_dst_frames += to_mix;

		todo -= to_mix;
	}
}

void AudioEffectState::_process_chorus_chunk(
	const AudioFrame* p_src_frames, AudioFrame* p_dst_frames, int p_frame_count)
{
	const AudioEffectConfig* cfg = base.is_valid() ? base->get_config() : nullptr;
	ERR_FAIL_NULL(cfg);

	for (int i = 0; i < p_frame_count; i++) {
		audio_buffer.write[(buffer_pos + i) & buffer_mask] = p_src_frames[i];
		p_dst_frames[i] = p_src_frames[i] * cfg->chorus_dry;
	}

	float mix_rate = AudioServer::get_mix_rate();

	for (int vc = 0; vc < cfg->voice_count; vc++) {
		const AudioEffectConfig::ChorusVoice& v = cfg->voice[vc];

		double time_to_mix = (float)p_frame_count / mix_rate;
		double cycles_to_mix = time_to_mix * std::get<1>(v);

		unsigned int local_rb_pos = buffer_pos;
		AudioFrame* dst_buff = p_dst_frames;
		AudioFrame* rb_buff = audio_buffer.ptrw();

		double delay_msec = std::get<0>(v);
		unsigned int delay_frames = Math::fast_ftoi((delay_msec / 1000.0) * mix_rate);
		float max_depth_frames = (std::get<2>(v) / 1000.0) * mix_rate;

		uint64_t local_cycles = cycles[vc];
		uint64_t increment = std::rint(
			cycles_to_mix / (double)p_frame_count * (double)(1 << AudioEffectConfig::CYCLES_FRAC));

		if ((((unsigned int)max_depth_frames) + 10) > delay_frames) {
			delay_frames += (int)max_depth_frames - delay_frames;
			delay_frames += 10;
		}

		if (std::get<4>(v) == 0) {
			continue;
		}
		float auxlp = std::exp(-Math::TAU * std::get<4>(v) / mix_rate);
		float c1 = 1.0 - auxlp;
		float c2 = auxlp;
		AudioFrame h = filter_h[vc];
		if (std::get<4>(v) >= AudioEffectConfig::MS_CUTOFF_MAX) {
			c1 = 1.0;
			c2 = 0.0;
		}

		AudioFrame vol_modifier = AudioFrame(cfg->chorus_wet, cfg->chorus_wet) * Math::db_to_linear(std::get<3>(v));
		vol_modifier.left *= CLAMP(1.0 - std::get<5>(v), 0, 1);
		vol_modifier.right *= CLAMP(1.0 + std::get<5>(v), 0, 1);

		for (int i = 0; i < p_frame_count; i++) {
			float phase = (float)(local_cycles & AudioEffectConfig::CYCLES_MASK) /
						  (float)(1 << AudioEffectConfig::CYCLES_FRAC);

			float wave_delay = std::sin(phase * Math::TAU) * max_depth_frames;

			int wave_delay_frames = std::rint(std::floor(wave_delay));
			float wave_delay_frac = wave_delay - (float)wave_delay_frames;

			unsigned int rb_source = local_rb_pos;
			rb_source -= delay_frames;
			rb_source -= wave_delay_frames;

			AudioFrame val = rb_buff[rb_source & buffer_mask];
			AudioFrame val_next = rb_buff[(rb_source - 1) & buffer_mask];

			val += (val_next - val) * wave_delay_frac;

			val = val * c1 + h * c2;
			h = val;

			dst_buff[i] += val * vol_modifier;

			local_cycles += increment;
			local_rb_pos++;
		}

		filter_h[vc] = h;
		cycles[vc] +=
			Math::fast_ftoi(cycles_to_mix * (double)(1 << AudioEffectConfig::CYCLES_FRAC));
	}

	buffer_pos += p_frame_count;
}

// 4. Compressor

void AudioEffectState::_process_compressor(
	const AudioFrame* p_src_frames, AudioFrame* p_dst_frames, int p_frame_count)
{
	const AudioEffectConfig* cfg = base.is_valid() ? base->get_config() : nullptr;
	ERR_FAIL_NULL(cfg);

	float threshold = Math::db_to_linear(cfg->comp_threshold);
	float sample_rate = AudioServer::get_mix_rate();

	float ratatcoef = std::exp(-1 / (0.00001f * sample_rate));
	float ratrelcoef = std::exp(-1 / (0.5f * sample_rate));
	float attime = cfg->attack_us / 1000000.0f;
	float reltime = cfg->release_ms / 1000.0f;
	float atcoef = std::exp(-1 / (attime * sample_rate));
	float relcoef = std::exp(-1 / (reltime * sample_rate));

	float makeup = Math::db_to_linear(cfg->comp_gain);

	float mix = cfg->mix;
	float gr_meter_decay = std::exp(1 / (1 * sample_rate));

	const AudioFrame* src = p_src_frames;

	if (cfg->sidechain != String() && current_channel != -1) {
		int bus = AudioServer::thread_find_bus_index(cfg->sidechain);
		if (bus >= 0) {
			src = AudioServer::thread_get_channel_mix_buffer(bus, current_channel);
		}
	}

	for (int i = 0; i < p_frame_count; i++) {
		AudioFrame s = src[i];
		s.left = Math::abs(s.left);
		s.right = Math::abs(s.right);

		float peak = MAX(s.left, s.right);
		float overdb = 2.08136898f * Math::linear_to_db(peak / threshold);

		if (overdb < 0.0f) {
			overdb = 0.0f;
		}

		if (overdb - rundb > 5) {
			averatio = 4;
		}

		if (overdb > rundb) {
			rundb = overdb + atcoef * (rundb - overdb);
			runratio = averatio + ratatcoef * (runratio - averatio);
		}
		else {
			rundb = overdb + relcoef * (rundb - overdb);
			runratio = averatio + ratrelcoef * (runratio - averatio);
		}

		overdb = rundb;
		averatio = runratio;

		float cratio = cfg->ratio;
		float gr = -overdb * (cratio - 1) / cratio;
		float grv = Math::db_to_linear(gr);

		runmax = maxover + relcoef * (runmax - maxover);
		maxover = runmax;

		if (grv < gr_meter) {
			gr_meter = grv;
		}
		else {
			gr_meter *= gr_meter_decay;
			if (gr_meter > 1) {
				gr_meter = 1;
			}
		}

		p_dst_frames[i] = p_src_frames[i] * grv * makeup * mix + p_src_frames[i] * (1.0f - mix);
	}
}

// 5. Delay

void AudioEffectState::_process_delay(
	const AudioFrame* p_src_frames, AudioFrame* p_dst_frames, int p_frame_count)
{
	int todo = p_frame_count;

	while (todo) {
		int to_mix = MIN(todo, 256);

		_process_delay_chunk(p_src_frames, p_dst_frames, to_mix);

		p_src_frames += to_mix;
		p_dst_frames += to_mix;

		todo -= to_mix;
	}
}

void AudioEffectState::_process_delay_chunk(
	const AudioFrame* p_src_frames, AudioFrame* p_dst_frames, int p_frame_count)
{
	const AudioEffectConfig* cfg = base.is_valid() ? base->get_config() : nullptr;
	ERR_FAIL_NULL(cfg);

	float main_level_f = cfg->delay_dry;
	float mix_rate = AudioServer::get_mix_rate();

	float tap_1_level_f = cfg->tap_1_active ? Math::db_to_linear(cfg->tap_1_level) : 0.0f;
	int tap_1_delay_frames = int((cfg->tap_1_delay_ms / 1000.0f) * mix_rate);

	float tap_2_level_f = cfg->tap_2_active ? Math::db_to_linear(cfg->tap_2_level) : 0.0f;
	int tap_2_delay_frames = int((cfg->tap_2_delay_ms / 1000.0f) * mix_rate);

	float feedback_level_f = cfg->feedback_active ? Math::db_to_linear(cfg->feedback_level) : 0.0f;
	unsigned int feedback_delay_frames = int((cfg->feedback_delay_ms / 1000.0f) * mix_rate);

	AudioFrame tap1_vol = AudioFrame(tap_1_level_f, tap_1_level_f);
	tap1_vol.left *= CLAMP(1.0f - cfg->tap_1_pan, 0.0f, 1.0f);
	tap1_vol.right *= CLAMP(1.0f + cfg->tap_1_pan, 0.0f, 1.0f);

	AudioFrame tap2_vol = AudioFrame(tap_2_level_f, tap_2_level_f);
	tap2_vol.left *= CLAMP(1.0f - cfg->tap_2_pan, 0.0f, 1.0f);
	tap2_vol.right *= CLAMP(1.0f + cfg->tap_2_pan, 0.0f, 1.0f);

	float lpf_c = std::exp(-Math::TAU * cfg->feedback_lowpass / mix_rate);
	float lpf_ic = 1.0f - lpf_c;

	const AudioFrame* src = p_src_frames;
	AudioFrame* dst = p_dst_frames;
	AudioFrame* rb_buf = ring_buffer.ptrw();
	AudioFrame* fb_buf = feedback_buffer.ptrw();

	for (int i = 0; i < p_frame_count; i++) {
		rb_buf[ring_buffer_pos & ring_buffer_mask] = src[i];

		AudioFrame main_val = src[i] * main_level_f;
		AudioFrame tap_1_val =
			rb_buf[(ring_buffer_pos - tap_1_delay_frames) & ring_buffer_mask] * tap1_vol;
		AudioFrame tap_2_val =
			rb_buf[(ring_buffer_pos - tap_2_delay_frames) & ring_buffer_mask] * tap2_vol;

		AudioFrame out = main_val + tap_1_val + tap_2_val;
		out += fb_buf[feedback_buffer_pos];

		AudioFrame fb_in = out * feedback_level_f * lpf_ic + h * lpf_c;
		fb_in.undenormalize();

		h = fb_in;
		fb_buf[feedback_buffer_pos] = fb_in;

		dst[i] = out;

		ring_buffer_pos++;

		if ((++feedback_buffer_pos) >= feedback_delay_frames) {
			feedback_buffer_pos = 0;
		}
	}
}

// 6. Distortion

void AudioEffectState::_process_distortion(
	const AudioFrame* p_src_frames, AudioFrame* p_dst_frames, int p_frame_count)
{
	const AudioEffectConfig* cfg = base.is_valid() ? base->get_config() : nullptr;
	ERR_FAIL_NULL(cfg);

	const float* src = (const float*)p_src_frames;
	float* dst = (float*)p_dst_frames;

	float lpf_c = std::exp(-Math::TAU * cfg->keep_hf_hz / AudioServer::get_mix_rate());
	float lpf_ic = 1.0f - lpf_c;

	float drive_f = cfg->drive;
	float pregain_f = Math::db_to_linear(cfg->distortion_pre_gain);
	float postgain_f = Math::db_to_linear(cfg->post_gain);

	float atan_mult = std::pow(10.0f, drive_f * drive_f * 3.0f) - 1.0f + 0.001f;
	float atan_div = 1.0f / (std::atan(atan_mult) * (1.0f + drive_f * 8.0f));

	float lofi_mult = std::pow(2.0f, 2.0f + (1.0f - drive_f) * 14.0f);

	for (int i = 0; i < p_frame_count * 2; i++) {
		float out = undenormalize(src[i] * lpf_ic + lpf_c * distortion_h[i & 1]);
		distortion_h[i & 1] = out;
		float a = out;
		float ha = src[i] - out;
		a *= pregain_f;

		switch (cfg->distortion_mode) {
		case AudioEffectConfig::DISTORTION_MODE_CLIP: {
			float a_sign = a < 0 ? -1.0f : 1.0f;
			a = std::pow(std::abs(a), 1.0001f - drive_f) * a_sign;
			if (a > 1.0f) {
				a = 1.0f;
			}
			else if (a < -1.0f) {
				a = -1.0f;
			}
		} break;
		case AudioEffectConfig::DISTORTION_MODE_ATAN: {
			a = std::atan(a * atan_mult) * atan_div;
		} break;
		case AudioEffectConfig::DISTORTION_MODE_LOFI: {
			a = std::floor(a * lofi_mult + 0.5f) / lofi_mult;
		} break;
		case AudioEffectConfig::DISTORTION_MODE_OVERDRIVE: {
			const double x = a * 0.686306;
			const double z = 1 + std::exp(std::sqrt(std::abs(x)) * -0.75);
			a = (std::exp(x) - std::exp(-x * z)) / (std::exp(x) + std::exp(-x));
		} break;
		case AudioEffectConfig::DISTORTION_MODE_WAVESHAPE: {
			float x = a;
			float k = 2 * drive_f / (1.00001f - drive_f);
			a = (1.0f + k) * x / (1.0f + k * std::abs(x));
		} break;
		}

		dst[i] = a * postgain_f + ha;
	}
}

// 7. EQ

void AudioEffectState::_process_eq(
	const AudioFrame* p_src_frames, AudioFrame* p_dst_frames, int p_frame_count)
{
	const AudioEffectConfig* cfg = base.is_valid() ? base->get_config() : nullptr;
	ERR_FAIL_NULL(cfg);

	int band_count = bands[0].size();
	EQ::BandProcess* proc_l = bands[0].ptrw();
	EQ::BandProcess* proc_r = bands[1].ptrw();
	float* bgain = gains.ptrw();
	for (int i = 0; i < band_count; i++) {
		bgain[i] = Math::db_to_linear(cfg->eq_gain[i]);
	}

	for (int i = 0; i < p_frame_count; i++) {
		AudioFrame src = p_src_frames[i];
		AudioFrame dst = AudioFrame(0, 0);

		for (int j = 0; j < band_count; j++) {
			float l = src.left;
			float r = src.right;

			EQ::process_band_one(proc_l[j], l);
			EQ::process_band_one(proc_r[j], r);

			dst.left += l * bgain[j];
			dst.right += r * bgain[j];
		}

		p_dst_frames[i] = dst;
	}
}

// 8. Filter

template <int S>
void AudioEffectState::_process_filter(
	const AudioFrame* p_src_frames, AudioFrame* p_dst_frames, int p_frame_count)
{
	for (int i = 0; i < p_frame_count; i++) {
		float f = p_src_frames[i].left;
		filter_process[0][0].process_one(f);
		if constexpr (S > 1) {
			filter_process[0][1].process_one(f);
		}
		if constexpr (S > 2) {
			filter_process[0][2].process_one(f);
		}
		if constexpr (S > 3) {
			filter_process[0][3].process_one(f);
		}
		p_dst_frames[i].left = f;
	}

	for (int i = 0; i < p_frame_count; i++) {
		float f = p_src_frames[i].right;
		filter_process[1][0].process_one(f);
		if constexpr (S > 1) {
			filter_process[1][1].process_one(f);
		}
		if constexpr (S > 2) {
			filter_process[1][2].process_one(f);
		}
		if constexpr (S > 3) {
			filter_process[1][3].process_one(f);
		}
		p_dst_frames[i].right = f;
	}
}

void AudioEffectState::_process_filter_main(
	const AudioFrame* p_src_frames, AudioFrame* p_dst_frames, int p_frame_count)
{
	const AudioEffectConfig* cfg = base.is_valid() ? base->get_config() : nullptr;
	ERR_FAIL_NULL(cfg);

	filter.set_cutoff(cfg->cutoff);
	filter.set_gain(cfg->filter_gain);
	filter.set_resonance(cfg->resonance);
	filter.set_mode(cfg->filter_mode);
	int stages = int(cfg->db) + 1;
	filter.set_stages(stages);
	filter.set_sampling_rate(AudioServer::get_mix_rate());

	for (int i = 0; i < 2; i++) {
		for (int j = 0; j < 4; j++) {
			filter_process[i][j].update_coeffs();
		}
	}

	if (stages == 1) {
		_process_filter<1>(p_src_frames, p_dst_frames, p_frame_count);
	}
	else if (stages == 2) {
		_process_filter<2>(p_src_frames, p_dst_frames, p_frame_count);
	}
	else if (stages == 3) {
		_process_filter<3>(p_src_frames, p_dst_frames, p_frame_count);
	}
	else if (stages == 4) {
		_process_filter<4>(p_src_frames, p_dst_frames, p_frame_count);
	}
}


// 9. HardLimiter

void AudioEffectState::_process_hard_limiter(
	const AudioFrame* p_src_frames, AudioFrame* p_dst_frames, int p_frame_count)
{
	const AudioEffectConfig* cfg = base.is_valid() ? base->get_config() : nullptr;
	ERR_FAIL_NULL(cfg);

	float sample_rate = AudioServer::get_mix_rate();

	float ceiling = Math::db_to_linear(cfg->hard_limiter_ceiling);
	float release = cfg->release;
	float attack = cfg->attack;
	float pre_gain = Math::db_to_linear(cfg->hard_limiter_pre_gain);

	for (int i = 0; i < p_frame_count; i++) {
		float sample_left = p_src_frames[i].left * pre_gain;
		float sample_right = p_src_frames[i].right * pre_gain;

		float largest_sample = MAX(Math::abs(sample_left), Math::abs(sample_right));

		release_factor = MAX(0.0f, release_factor - 1.0f / sample_rate);
		release_factor = MIN(release_factor, release);

		if (release_factor > 0.0f) {
			gain = Math::lerp(gain_target, 1.0f, 1.0f - release_factor / release);
		}

		if (largest_sample * gain > ceiling) {
			gain_target = ceiling / largest_sample;
			release_factor = release;
			attack_factor = attack;
		}

		attack_factor = MAX(0.0f, attack_factor - 1.0f / sample_rate);
		if (attack_factor > 0.0f) {
			gain = Math::lerp(gain_target, gain, 1.0f - attack_factor / attack);
		}

		int bucket_id = gain_bucket_cursor / gain_bucket_size;

		if (gain_bucket_cursor % gain_bucket_size == 0) {
			gain_buckets[bucket_id] = 1.0f;
		}

		gain_buckets[bucket_id] = MIN(gain_buckets[bucket_id], gain);
		gain_bucket_cursor = (gain_bucket_cursor + 1) % gain_samples_to_store;

		for (int j = 0; j < (int)gain_buckets.size(); j++) {
			gain = MIN(gain, gain_buckets[j]);
		}

		float dst_buffer_left = sample_buffer_left[sample_cursor];
		float dst_buffer_right = sample_buffer_right[sample_cursor];

		sample_buffer_left[sample_cursor] = sample_left;
		sample_buffer_right[sample_cursor] = sample_right;

		sample_cursor = (sample_cursor + 1) % sample_buffer_left.size();

		p_dst_frames[i].left = dst_buffer_left * gain;
		p_dst_frames[i].right = dst_buffer_right * gain;
	}
}

// 10. Limiter

void AudioEffectState::_process_limiter(
	const AudioFrame* p_src_frames, AudioFrame* p_dst_frames, int p_frame_count)
{
	const AudioEffectConfig* cfg = base.is_valid() ? base->get_config() : nullptr;
	ERR_FAIL_NULL(cfg);

	float threshdb = cfg->limiter_threshold;
	float ceiling = Math::db_to_linear(cfg->limiter_ceiling);
	float ceildb = cfg->limiter_ceiling;
	float makeup = Math::db_to_linear(ceildb - threshdb);
	float sc = -cfg->soft_clip;
	float scv = Math::db_to_linear(sc);
	float peakdb = ceildb + 25;
	float scmult = Math::abs((ceildb - sc) / (peakdb - sc));

	for (int i = 0; i < p_frame_count; i++) {
		float spl0 = p_src_frames[i].left * makeup;
		float spl1 = p_src_frames[i].right * makeup;
		float sign0 = (spl0 < 0.0f ? -1.0f : 1.0f);
		float sign1 = (spl1 < 0.0f ? -1.0f : 1.0f);
		float abs0 = Math::abs(spl0);
		float abs1 = Math::abs(spl1);
		float overdb0 = Math::linear_to_db(abs0) - ceildb;
		float overdb1 = Math::linear_to_db(abs1) - ceildb;

		if (abs0 > scv) {
			spl0 = sign0 * (scv + Math::db_to_linear(overdb0 * scmult));
		}
		if (abs1 > scv) {
			spl1 = sign1 * (scv + Math::db_to_linear(overdb1 * scmult));
		}

		spl0 = MIN(ceiling, Math::abs(spl0)) * (spl0 < 0.0f ? -1.0f : 1.0f);
		spl1 = MIN(ceiling, Math::abs(spl1)) * (spl1 < 0.0f ? -1.0f : 1.0f);

		p_dst_frames[i].left = spl0;
		p_dst_frames[i].right = spl1;
	}
}

// 11. Panner

void AudioEffectState::_process_panner(
	const AudioFrame* p_src_frames, AudioFrame* p_dst_frames, int p_frame_count)
{
	const AudioEffectConfig* cfg = base.is_valid() ? base->get_config() : nullptr;
	ERR_FAIL_NULL(cfg);

	float lvol = CLAMP(1.0f - cfg->pan, 0.0f, 1.0f);
	float rvol = CLAMP(1.0f + cfg->pan, 0.0f, 1.0f);

	for (int i = 0; i < p_frame_count; i++) {
		p_dst_frames[i].left = p_src_frames[i].left * lvol + p_src_frames[i].right * (1.0f - rvol);
		p_dst_frames[i].right = p_src_frames[i].right * rvol + p_src_frames[i].left * (1.0f - lvol);
	}
}

// 12. Phaser

void AudioEffectState::_process_phaser(
	const AudioFrame* p_src_frames, AudioFrame* p_dst_frames, int p_frame_count)
{
	const AudioEffectConfig* cfg = base.is_valid() ? base->get_config() : nullptr;
	ERR_FAIL_NULL(cfg);

	float sampling_rate = AudioServer::get_mix_rate();

	float dmin = cfg->range_min / (sampling_rate / 2.0f);
	float dmax = cfg->range_max / (sampling_rate / 2.0f);
	float increment = Math::TAU * (cfg->rate / sampling_rate);

	for (int i = 0; i < p_frame_count; i++) {
		phase += increment;

		while (phase >= Math::TAU) {
			phase -= Math::TAU;
		}

		float d = dmin + (dmax - dmin) * ((std::sin(phase) + 1.f) / 2.f);

		for (int j = 0; j < 6; j++) {
			_allpass_delay(0, j, d);
			_allpass_delay(1, j, d);
		}

		float y = p_src_frames[i].left + h.left * cfg->feedback;
		for (int j = 5; j >= 0; j--) {
			y = _allpass_update(0, j, y);
		}
		h.left = y;
		p_dst_frames[i].left = p_src_frames[i].left + y * cfg->depth;

		y = p_src_frames[i].right + h.right * cfg->feedback;
		for (int j = 5; j >= 0; j--) {
			y = _allpass_update(1, j, y);
		}
		h.right = y;
		p_dst_frames[i].right = p_src_frames[i].right + y * cfg->depth;
	}
}

// 13. PitchShift

/* clang-format off */
static void smb_pitch_shift(SMBPitchShift &s, float pitchShift, long numSampsToProcess, long fftFrameSize, long osamp, float sampleRate, float *indata, float *outdata, int stride)
{
	float *gInFIFO = std::get<0>(s).data();
	float *gOutFIFO = std::get<1>(s).data();
	float *gFFTworksp = std::get<2>(s).data();
	float *gLastPhase = std::get<3>(s).data();
	float *gSumPhase = std::get<4>(s).data();
	float *gOutputAccum = std::get<5>(s).data();
	float *gAnaFreq = std::get<6>(s).data();
	float *gAnaMagn = std::get<7>(s).data();
	float *gSynFreq = std::get<8>(s).data();
	float *gSynMagn = std::get<9>(s).data();
	long &gRover = std::get<10>(s);
	double magn, phase, tmp, window, real, imag;
	double freqPerBin, expct;
	long i, k, qpd, index, inFifoLatency, stepSize, fftFrameSize2;

	fftFrameSize2 = fftFrameSize / 2;
	stepSize = fftFrameSize / osamp;
	freqPerBin = sampleRate / (double)fftFrameSize;
	expct = 2. * Math::PI * (double)stepSize / (double)fftFrameSize;
	inFifoLatency = fftFrameSize - stepSize;
	if (gRover == 0) {
		gRover = inFifoLatency;
	}

	for (i = 0; i < numSampsToProcess; i++) {
		gInFIFO[gRover] = indata[i * stride];
		outdata[i * stride] = gOutFIFO[gRover - inFifoLatency];
		gRover++;

		if (gRover >= fftFrameSize) {
			gRover = inFifoLatency;

			for (k = 0; k < fftFrameSize; k++) {
				window = -.5 * std::cos(2. * Math::PI * (double)k / (double)fftFrameSize) + .5;
				gFFTworksp[2 * k] = gInFIFO[k] * window;
				gFFTworksp[2 * k + 1] = 0.;
			}

			smb_fft(gFFTworksp, fftFrameSize, -1);

			for (k = 0; k <= fftFrameSize2; k++) {
				real = gFFTworksp[2 * k];
				imag = gFFTworksp[2 * k + 1];

				magn = 2. * std::sqrt(real * real + imag * imag);
				phase = std::atan2(imag, real);

				tmp = phase - gLastPhase[k];
				gLastPhase[k] = phase;

				tmp -= (double)k * expct;

				qpd = tmp / Math::PI;
				if (qpd >= 0) {
					qpd += qpd & 1;
				}
				else {
					qpd -= qpd & 1;
				}
				tmp -= Math::PI * (double)qpd;

				tmp = osamp * tmp / (2. * Math::PI);
				tmp = (double)k * freqPerBin + tmp * freqPerBin;

				gAnaMagn[k] = magn;
				gAnaFreq[k] = tmp;
			}

			size_t fftBufferSize = static_cast<size_t>(fftFrameSize) * sizeof(float);
			if (unlikely(fftBufferSize > SMB_MAX_FRAME_LENGTH)) {
				ERR_PRINT_ONCE("Invalid FFT frame size for PitchShift. This is a bug, please report.");
				return;
			}
			memset(gSynMagn, 0, fftBufferSize);
			memset(gSynFreq, 0, fftBufferSize);
			for (k = 0; k <= fftFrameSize2; k++) {
				index = k * pitchShift;
				if (index <= fftFrameSize2) {
					gSynMagn[index] += gAnaMagn[k];
					gSynFreq[index] = gAnaFreq[k] * pitchShift;
				}
			}

			for (k = 0; k <= fftFrameSize2; k++) {
				magn = gSynMagn[k];
				tmp = gSynFreq[k];

				tmp -= (double)k * freqPerBin;
				tmp /= freqPerBin;
				tmp = 2. * Math::PI * tmp / osamp;
				tmp += (double)k * expct;

				gSumPhase[k] += tmp;
				phase = gSumPhase[k];

				gFFTworksp[2 * k] = magn * std::cos(phase);
				gFFTworksp[2 * k + 1] = magn * std::sin(phase);
			}

			for (k = fftFrameSize + 2; k < 2 * fftFrameSize; k++) {
				gFFTworksp[k] = 0.;
			}

			smb_fft(gFFTworksp, fftFrameSize, 1);

			for (k = 0; k < fftFrameSize; k++) {
				window = -.5 * std::cos(2. * Math::PI * (double)k / (double)fftFrameSize) + .5;
				gOutputAccum[k] += 2. * window * gFFTworksp[2 * k] / (fftFrameSize2 * osamp);
			}
			for (k = 0; k < stepSize; k++) {
				gOutFIFO[k] = gOutputAccum[k];
			}

			memmove(gOutputAccum, gOutputAccum + stepSize, fftBufferSize);

			for (k = 0; k < inFifoLatency; k++) {
				gInFIFO[k] = gInFIFO[k + stepSize];
			}
		}
	}
}

static void smb_fft(float *fftBuffer, long fftFrameSize, long sign)
{
	float wr, wi, arg, *p1, *p2, temp;
	float tr, ti, ur, ui, *p1r, *p1i, *p2r, *p2i;
	long i, bitm, j, le, le2, k;

	for (i = 2; i < 2 * fftFrameSize - 2; i += 2) {
		for (bitm = 2, j = 0; bitm < 2 * fftFrameSize; bitm <<= 1) {
			if (i & bitm) {
				j++;
			}
			j <<= 1;
		}
		if (i < j) {
			p1 = fftBuffer + i;
			p2 = fftBuffer + j;
			temp = *p1;
			*(p1++) = *p2;
			*(p2++) = temp;
			temp = *p1;
			*p1 = *p2;
			*p2 = temp;
		}
	}
	for (k = 0, le = 2; k < (long)(std::log((double)fftFrameSize) / std::log(2.) + .5); k++) {
		le <<= 1;
		le2 = le >> 1;
		ur = 1.0;
		ui = 0.0;
		arg = Math::PI / (le2 >> 1);
		wr = std::cos(arg);
		wi = sign * std::sin(arg);
		for (j = 0; j < le2; j += 2) {
			p1r = fftBuffer + j;
			p1i = p1r + 1;
			p2r = p1r + le2;
			p2i = p2r + 1;
			for (i = j; i < 2 * fftFrameSize; i += le) {
				tr = *p2r * ur - *p2i * ui;
				ti = *p2r * ui + *p2i * ur;
				*p2r = *p1r - tr;
				*p2i = *p1i - ti;
				*p1r += tr;
				*p1i += ti;
				p1r += le;
				p1i += le;
				p2r += le;
				p2i += le;
			}
			tr = ur * wr - ui * wi;
			ui = ur * wi + ui * wr;
			ur = tr;
		}
	}
}
/* clang-format on */

void AudioEffectState::_process_pitch_shift(
	const AudioFrame* p_src_frames, AudioFrame* p_dst_frames, int p_frame_count)
{
	const AudioEffectConfig* cfg = base.is_valid() ? base->get_config() : nullptr;
	ERR_FAIL_NULL(cfg);

	if (Math::is_equal_approx(cfg->pitch_scale, 1.0f)) {
		for (int i = 0; i < p_frame_count; i++) {
			p_dst_frames[i] = p_src_frames[i];
		}
		return;
	}

	float sample_rate = AudioServer::get_mix_rate();

	float* in_l = (float*)p_src_frames;
	float* in_r = in_l + 1;

	float* out_l = (float*)p_dst_frames;
	float* out_r = out_l + 1;

	smb_pitch_shift(*shift_l, cfg->pitch_scale, p_frame_count, fft_size, cfg->oversampling, sample_rate,
		in_l, out_l, 2);
	smb_pitch_shift(*shift_r, cfg->pitch_scale, p_frame_count, fft_size, cfg->oversampling, sample_rate,
		in_r, out_r, 2);
}

// 14. Record

void AudioEffectState::_process_record(
	const AudioFrame* p_src_frames, AudioFrame* p_dst_frames, int p_frame_count)
{
	if (!is_recording) {
		for (int i = 0; i < p_frame_count; i++) {
			p_dst_frames[i] = p_src_frames[i];
		}
		return;
	}

	const AudioFrame* src = p_src_frames;
	AudioFrame* rb_buf = ring_buffer.ptrw();
	for (int i = 0; i < p_frame_count; i++) {
		p_dst_frames[i] = p_src_frames[i];
		rb_buf[ring_buffer_pos & ring_buffer_mask] = src[i];
		ring_buffer_pos++;
	}
}

void AudioEffectState::_update_buffer()
{
	while (ring_buffer_read_pos < ring_buffer_pos) {
		_io_store_buffer();
	}
}

void AudioEffectState::_update(void* userdata)
{
	AudioEffectState* ins = static_cast<AudioEffectState*>(userdata);
	ins->_update_buffer();
}


void AudioEffectState::_io_thread_process()
{
	while (is_recording) {
		_update_buffer();
		if (is_recording) {
			OS::delay_usec(500);
		}
	}
}

void AudioEffectState::_io_store_buffer()
{
	int to_read = ring_buffer_pos - ring_buffer_read_pos;
	AudioFrame* rb_buf = ring_buffer.ptrw();

	while (to_read) {
		AudioFrame buffered_frame = rb_buf[ring_buffer_read_pos & ring_buffer_mask];
		recording_data.push_back(buffered_frame.left);
		recording_data.push_back(buffered_frame.right);

		ring_buffer_read_pos++;
		to_read--;
	}
}

void AudioEffectState::_thread_callback(void* _instance)
{
	AudioEffectState* aeri = reinterpret_cast<AudioEffectState*>(_instance);
	aeri->_io_thread_process();
}

void AudioEffectState::init()
{
	ring_buffer_pos = 0;
	ring_buffer_read_pos = 0;
	recording_data.clear();
	is_recording = true;
	io_thread.start(_thread_callback, this);
}

void AudioEffectState::finish()
{
	is_recording = false;
	if (io_thread.is_started()) {
		io_thread.wait_to_finish();
	}
}

// 15. Reverb

void AudioEffectState::_process_reverb(
	const AudioFrame* p_src_frames, AudioFrame* p_dst_frames, int p_frame_count)
{
	const AudioEffectConfig* cfg = base.is_valid() ? base->get_config() : nullptr;
	ERR_FAIL_NULL(cfg);
	ERR_FAIL_NULL(reverb);

	for (int i = 0; i < 2; i++) {
		Reverb& r = reverb[i];

		r.set_predelay(cfg->predelay);
		r.set_predelay_feedback(cfg->predelay_fb);
		r.set_highpass(cfg->hpf);
		r.set_room_size(cfg->room_size);
		r.set_damp(cfg->damping);
		r.set_extra_spread(cfg->spread);
		r.set_wet(cfg->reverb_wet);
		r.set_dry(cfg->reverb_dry);
	}

	float* src_buf = tmp_src.ptr();
	float* dst_buf = tmp_dst.ptr();
	int todo = p_frame_count;
	int offset = 0;

	while (todo) {
		int to_mix = MIN(todo, Reverb::INPUT_BUFFER_MAX_SIZE);

		for (int j = 0; j < to_mix; j++) {
			src_buf[j] = p_src_frames[offset + j].left;
		}

		reverb[0].process(src_buf, dst_buf, to_mix);

		for (int j = 0; j < to_mix; j++) {
			p_dst_frames[offset + j].left = dst_buf[j];
			src_buf[j] = p_src_frames[offset + j].right;
		}

		reverb[1].process(src_buf, dst_buf, to_mix);

		for (int j = 0; j < to_mix; j++) {
			p_dst_frames[offset + j].right = dst_buf[j];
		}

		offset += to_mix;
		todo -= to_mix;
	}
}

// 16. SpectrumAnalyzer

static void _spectrum_smb_fft(float* fftBuffer, long fftFrameSize, long sign)
{
	float wr, wi, arg, *p1, *p2, temp;
	float tr, ti, ur, ui, *p1r, *p1i, *p2r, *p2i;
	long i, bitm, j, le, le2, k, logN;
	logN = (long)(Math::log((double)fftFrameSize) / Math::log(2.) + .5);

	for (i = 2; i < 2 * fftFrameSize - 2; i += 2) {
		for (bitm = 2, j = 0; bitm < 2 * fftFrameSize; bitm <<= 1) {
			if (i & bitm) {
				j++;
			}
			j <<= 1;
		}
		if (i < j) {
			p1 = fftBuffer + i;
			p2 = fftBuffer + j;
			temp = *p1;
			*(p1++) = *p2;
			*(p2++) = temp;
			temp = *p1;
			*p1 = *p2;
			*p2 = temp;
		}
	}
	for (k = 0, le = 2; k < logN; k++) {
		le <<= 1;
		le2 = le >> 1;
		ur = 1.0;
		ui = 0.0;
		arg = Math::PI / (le2 >> 1);
		wr = std::cos(arg);
		wi = sign * std::sin(arg);
		for (j = 0; j < le2; j += 2) {
			p1r = fftBuffer + j;
			p1i = p1r + 1;
			p2r = p1r + le2;
			p2i = p2r + 1;
			for (i = j; i < 2 * fftFrameSize; i += le) {
				tr = *p2r * ur - *p2i * ui;
				ti = *p2r * ui + *p2i * ur;
				*p2r = *p1r - tr;
				*p2i = *p1i - ti;
				*p1r += tr;
				*p1i += ti;
				p1r += le;
				p1i += le;
				p2r += le;
				p2i += le;
			}
			tr = ur * wr - ui * wi;
			ui = ur * wi + ui * wr;
			ur = tr;
		}
	}
}

void AudioEffectState::_process_spectrum_analyzer(
	const AudioFrame* p_src_frames, AudioFrame* p_dst_frames, int p_frame_count)
{
	for (int i = 0; i < p_frame_count; i++) {
		p_dst_frames[i] = p_src_frames[i];
	}

	while (p_frame_count) {
		int to_fill = fft_size * 2 - temporal_fft_pos;
		to_fill = MIN(to_fill, p_frame_count);
		const double to_fill_step = Math::TAU / (double)(fft_size * 2);

		float* fftw = temporal_fft.ptrw();
		for (int i = 0; i < to_fill; i++) {
			float window = -0.5 * Math::cos(to_fill_step * (double)temporal_fft_pos) + 0.5;
			fftw[temporal_fft_pos * 2] = window * p_src_frames->left;
			fftw[temporal_fft_pos * 2 + 1] = 0;
			fftw[(temporal_fft_pos + fft_size * 2) * 2] = window * p_src_frames->right;
			fftw[(temporal_fft_pos + fft_size * 2) * 2 + 1] = 0;
			++p_src_frames;
			++temporal_fft_pos;
		}

		p_frame_count -= to_fill;

		if (temporal_fft_pos == fft_size * 2) {
			_spectrum_smb_fft(fftw, fft_size * 2, -1);
			_spectrum_smb_fft(fftw + fft_size * 4, fft_size * 2, -1);
			int next = (fft_pos + 1) % fft_count;

			AudioFrame* hw = (AudioFrame*)fft_history[next].ptr();

			for (int i = 0; i < fft_size; i++) {
				hw[i].left = Vector2(fftw[i * 2], fftw[i * 2 + 1]).length() / float(fft_size);
				hw[i].right =
					Vector2(fftw[fft_size * 4 + i * 2], fftw[fft_size * 4 + i * 2 + 1]).length() /
					float(fft_size);
			}

			fft_pos = next;
			temporal_fft_pos = 0;
		}
	}
}

// 17. StereoEnhance

void AudioEffectState::_process_stereo_enhance(
	const AudioFrame* p_src_frames, AudioFrame* p_dst_frames, int p_frame_count)
{
	const AudioEffectConfig* cfg = base.is_valid() ? base->get_config() : nullptr;
	ERR_FAIL_NULL(cfg);

	float intensity = cfg->pan_pullout;
	bool surround_mode = cfg->surround > 0;
	float surround_amount = cfg->surround;
	unsigned int delay_frames = (cfg->time_pullout / 1000.0f) * AudioServer::get_mix_rate();

	for (int i = 0; i < p_frame_count; i++) {
		float left = p_src_frames[i].left;
		float right = p_src_frames[i].right;

		float center = (left + right) / 2.0f;

		left = center + (left - center) * intensity;
		right = center + (right - center) * intensity;

		if (surround_mode) {
			float val = (left + right) / 2.0f;
			delay_ringbuff[ringbuff_pos & ringbuff_mask] = val;

			float out = delay_ringbuff[(ringbuff_pos - delay_frames) & ringbuff_mask] * surround_amount;
			left += out;
			right += -out;
		}
		else {
			float val = right;
			delay_ringbuff[ringbuff_pos & ringbuff_mask] = val;
			right = delay_ringbuff[(ringbuff_pos - delay_frames) & ringbuff_mask];
		}

		p_dst_frames[i].left = left;
		p_dst_frames[i].right = right;
		ringbuff_pos++;
	}
}


void AudioEffectConfig::clear_buffer()
{
	const int32_t to_read = buffer.data_left();
	buffer.advance_read(to_read);
	pushed_frames.set(0);
	discarded_frames.set(0);
}

void AudioEffectConfig::ensure_thread_stopped()
{
	if (current_instance.is_valid()) {
		if (AudioEffectState* state = current_instance->state; state && state->effect_type == AudioEffect::EFFECT_RECORD) {
			state->finish();
		}
	}
}

void AudioEffectConfig::set_eq_preset(EQ::Preset p_preset)
{
	eq.set_preset_band_mode(p_preset);
	eq_gain.clear();
	eq_gain.resize(eq.get_band_count());
	for (int i = 0; i < eq_gain.size(); i++) {
		eq_gain.write[i] = 0.0f;
	}
	prop_band_map.clear();
	band_names.clear();
	for (int i = 0; i < eq.get_band_count(); i++) {
		String band_name = "band_db/" +itos(eq.get_band_frequency(i)) + "_hz";
		prop_band_map[band_name] = i;
		band_names.push_back(band_name);
	}
}

AudioEffectConfig::AudioEffectConfig(AudioEffect::Type p_type)
{
	if (p_type == AudioEffect::EFFECT_CHORUS) {
		std::get<0>(voice[0]) = 15.0f;
		std::get<0>(voice[1]) = 20.0f;
		std::get<1>(voice[0]) = 0.8f;
		std::get<1>(voice[1]) = 1.2f;
		std::get<2>(voice[0]) = 2.0f;
		std::get<2>(voice[1]) = 3.0f;
		std::get<4>(voice[0]) = 8000.0f;
		std::get<4>(voice[1]) = 8000.0f;
		std::get<5>(voice[0]) = -0.5f;
		std::get<5>(voice[1]) = 0.5f;
	}
	else if (p_type == AudioEffect::EFFECT_EQ) {
		eq.set_mix_rate(AudioServer::get_mix_rate());
		set_eq_preset(EQ::PRESET_6_BANDS);
	}
}

#define POW2(v) ((v) * (v))

/* Helper */
static int solve_quadratic(double a, double b, double c, double *r1, double *r2) {
	//solves quadractic and returns number of roots

	double base = 2 * a;
	if (base == 0.0f) {
		return 0;
	}

	double squared = b * b - 4 * a * c;
	if (squared < 0.0) {
		return 0;
	}

	squared = Math::sqrt(squared);

	*r1 = (-b + squared) / base;
	*r2 = (-b - squared) / base;

	if (*r1 == *r2) {
		return 1;
	} else {
		return 2;
	}
}

void EQ::recalculate_band_coefficients() {
#define BAND_LOG(m_f) (Math::log((m_f)) / Math::log(2.))

	for (int i = 0; i < band.size(); i++) {
		double octave_size;

		double frq = band[i][0];

		if (i == 0) {
			octave_size = BAND_LOG(band[1][0]) - BAND_LOG(frq);
		} else if (i == (band.size() - 1)) {
			octave_size = BAND_LOG(frq) - BAND_LOG(band[i - 1][0]);
		} else {
			double next = BAND_LOG(band[i + 1][0]) - BAND_LOG(frq);
			double prev = BAND_LOG(frq) - BAND_LOG(band[i - 1][0]);
			octave_size = (next + prev) / 2.0;
		}

		double frq_l = Math::round(frq / Math::pow(2.0, octave_size / 2.0));

		double side_gain2 = POW2(Math::SQRT12);
		double th = Math::TAU * frq / mix_rate;
		double th_l = Math::TAU * frq_l / mix_rate;

		double c2a = side_gain2 * POW2(Math::cos(th)) - 2.0 * side_gain2 * Math::cos(th_l) * Math::cos(th) + side_gain2 - POW2(Math::sin(th_l));

		double c2b = 2.0 * side_gain2 * POW2(Math::cos(th_l)) + side_gain2 * POW2(Math::cos(th)) - 2.0 * side_gain2 * Math::cos(th_l) * Math::cos(th) - side_gain2 + POW2(Math::sin(th_l));

		double c2c = 0.25 * side_gain2 * POW2(Math::cos(th)) - 0.5 * side_gain2 * Math::cos(th_l) * Math::cos(th) + 0.25 * side_gain2 - 0.25 * POW2(Math::sin(th_l));

		//printf("band %i, precoefs = %f,%f,%f\n",i,c2a,c2b,c2c);

		// Default initializing to silence compiler warning about potential uninitialized use.
		// Both variables are properly set in _solve_quadratic before use, or we continue if roots == 0.
		double r1 = 0, r2 = 0; //roots
		int roots = solve_quadratic(c2a, c2b, c2c, &r1, &r2);

		ERR_CONTINUE(roots == 0);

		band.write[i][1] = 2.0 * ((0.5 - r1) / 2.0);
		band.write[i][2] = 2.0 * r1;
		band.write[i][3] = 2.0 * (0.5 + r1) * Math::cos(th);
		//printf("band %i, coefs = %f,%f,%f\n",i,(float)bands[i].c1,(float)bands[i].c2,(float)bands[i].c3);
	}
}

void EQ::set_preset_band_mode(Preset p_preset) {
	band.clear();

#define PUSH_BANDS(m_bands) \
	for (int i = 0; i < m_bands; i++) { \
		Band b; \
		b[0] = bands[i]; \
		b[1] = b[2] = b[3] = 0; \
		band.push_back(b); \
	}

	switch (p_preset) {
		case PRESET_6_BANDS: {
			static const double bands[] = { 32, 100, 320, 1e3, 3200, 10e3 };
			PUSH_BANDS(6);

		} break;

		case PRESET_8_BANDS: {
			static const double bands[] = { 32, 72, 192, 512, 1200, 3000, 7500, 16e3 };

			PUSH_BANDS(8);
		} break;

		case PRESET_10_BANDS: {
			static const double bands[] = { 31.25, 62.5, 125, 250, 500, 1e3, 2e3, 4e3, 8e3, 16e3 };

			PUSH_BANDS(10);

		} break;

		case PRESET_21_BANDS: {
			static const double bands[] = { 22, 32, 44, 63, 90, 125, 175, 250, 350, 500, 700, 1e3, 1400, 2e3, 2800, 4e3, 5600, 8e3, 11e3, 16e3, 22e3 };
			PUSH_BANDS(21);

		} break;

		case PRESET_31_BANDS: {
			static const double bands[] = { 20, 25, 31.5, 40, 50, 63, 80, 100, 125, 160, 200, 250, 315, 400, 500, 630, 800, 1e3, 1250, 1600, 2e3, 2500, 3150, 4e3, 5e3, 6300, 8e3, 10e3, 12500, 16e3, 20e3 };
			PUSH_BANDS(31);
		} break;
	};

	recalculate_band_coefficients();
}

int EQ::get_band_count() const {
	return band.size();
}

float EQ::get_band_frequency(int p_band) {
	ERR_FAIL_INDEX_V(p_band, band.size(), 0);
	return band[p_band][0];
}

void EQ::set_bands(const Vector<float> &p_bands) {
	band.resize(p_bands.size());
	for (int i = 0; i < p_bands.size(); i++) {
		band.write[i][0] = p_bands[i];
	}

	recalculate_band_coefficients();
}

void EQ::set_mix_rate(float p_mix_rate) {
	mix_rate = p_mix_rate;
	recalculate_band_coefficients();
}

EQ::BandProcess EQ::get_band_processor(int p_band) const {
	EQ::BandProcess band_proc = {};

	ERR_FAIL_INDEX_V(p_band, band.size(), band_proc);

	band_proc[0] = band[p_band][1];
	band_proc[1] = band[p_band][2];
	band_proc[2] = band[p_band][3];

	return band_proc;
}

EQ::EQ() {
	mix_rate = 44100;
}

EQ::~EQ() {
}

#ifdef POW2
#undef POW2
#endif
#ifdef BAND_LOG
#undef BAND_LOG
#endif
#ifdef PUSH_BANDS
#undef PUSH_BANDS
#endif

#include "servers/display/display_server.h"

const float Reverb::comb_tunings[MAX_COMBS] = {
	//freeverb comb tunings
	0.025306122448979593f,
	0.026938775510204082f,
	0.028956916099773241f,
	0.03074829931972789f,
	0.032244897959183672f,
	0.03380952380952381f,
	0.035306122448979592f,
	0.036666666666666667f
};

const float Reverb::allpass_tunings[MAX_ALLPASS] = {
	//freeverb allpass tunings
	0.0051020408163265302f,
	0.007732426303854875f,
	0.01f,
	0.012607709750566893f
};

void Reverb::process(float *p_src, float *p_dst, int p_frames) {
	if (p_frames > INPUT_BUFFER_MAX_SIZE) {
		p_frames = INPUT_BUFFER_MAX_SIZE;
	}

	int predelay_frames = std::rint((param_predelay / 1000.0) * param_mix_rate);
	if (predelay_frames < 10) {
		predelay_frames = 10;
	}
	if (predelay_frames >= echo_buffer_size) {
		predelay_frames = echo_buffer_size - 1;
	}

	for (int i = 0; i < p_frames; i++) {
		if (echo_buffer_pos >= echo_buffer_size) {
			echo_buffer_pos = 0;
		}

		int read_pos = echo_buffer_pos - predelay_frames;
		while (read_pos < 0) {
			read_pos += echo_buffer_size;
		}

		float in = undenormalize(echo_buffer[read_pos] * param_predelay_fb + p_src[i]);

		echo_buffer[echo_buffer_pos] = in;

		input_buffer[i] = in;

		p_dst[i] = 0; //take the chance and clear this

		echo_buffer_pos++;
	}

	if (param_hpf > 0) {
		float hpaux = std::exp(-Math::TAU * param_hpf * 6000 / param_mix_rate);
		float hp_a1 = (1.0 + hpaux) / 2.0;
		float hp_a2 = -(1.0 + hpaux) / 2.0;
		float hp_b1 = hpaux;

		for (int i = 0; i < p_frames; i++) {
			float in = input_buffer[i];
			input_buffer[i] = in * hp_a1 + hpf_h1 * hp_a2 + hpf_h2 * hp_b1;
			hpf_h2 = input_buffer[i];
			hpf_h1 = in;
		}
	}

	for (int i = 0; i < MAX_COMBS; i++) {
		Comb &c = comb[i];

		int size_limit = std::get<0>(c) - std::rint((float)std::get<6>(c) * (1.0 - param_extra_spread));
		for (int j = 0; j < p_frames; j++) {
			if (std::get<5>(c) >= size_limit) { //reset this now just in case
				std::get<5>(c) = 0;
			}

			float out = undenormalize(std::get<1>(c)[std::get<5>(c)] * std::get<2>(c));
			out = out * (1.0 - std::get<3>(c)) + std::get<4>(c) * std::get<3>(c); //lowpass
			std::get<4>(c) = out;
			std::get<1>(c)[std::get<5>(c)] = input_buffer[j] + out;
			p_dst[j] += out;
			std::get<5>(c)++;
		}
	}

	static const float allpass_feedback = 0.7;
	/* this one works, but the other version is just nicer....
	int ap_size_limit[MAX_ALLPASS];

	for (int i=0;i<MAX_ALLPASS;i++) {
		AllPass &a=allpass[i];
		ap_size_limit[i]=a.size-std::rint((float)a.extra_spread_frames*(1.0-param_extra_spread));
	}

	for (int i=0;i<p_frames;i++) {
		float sample=p_dst[i];
		float aux,in;
		float AllPass*ap;

#define PROCESS_ALLPASS(m_ap) 	\
	ap=&allpass[m_ap];	\
	if (ap->pos>=ap_size_limit[m_ap])	\
		ap->pos=0;	\
	aux=undenormalize(ap->buffer[ap->pos]);	\
	in=sample;	\
	sample=-in+aux;	\
	ap->pos++;

		PROCESS_ALLPASS(0);
		PROCESS_ALLPASS(1);
		PROCESS_ALLPASS(2);
		PROCESS_ALLPASS(3);

		p_dst[i]=sample;
	}
	*/

	for (int i = 0; i < MAX_ALLPASS; i++) {
		AllPass &a = allpass[i];
		int size_limit = a.first.first - std::rint((float)a.second.second * (1.0 - param_extra_spread));

		for (int j = 0; j < p_frames; j++) {
			if (a.second.first >= size_limit) {
				a.second.first = 0;
			}

			float aux = a.first.second[a.second.first];
			a.first.second[a.second.first] = undenormalize(allpass_feedback * aux + p_dst[j]);
			p_dst[j] = aux - allpass_feedback * a.first.second[a.second.first];
			a.second.first++;
		}
	}

	static const float wet_scale = 0.6;

	for (int i = 0; i < p_frames; i++) {
		p_dst[i] = p_dst[i] * param_wet * wet_scale + p_src[i] * param_dry;
	}
}

void Reverb::set_room_size(float p_size) {
	param_room_size = p_size;
	update_parameters();
}

void Reverb::set_damp(float p_damp) {
	param_damp = p_damp;
	update_parameters();
}

void Reverb::set_wet(float p_wet) {
	param_wet = p_wet;
}

void Reverb::set_dry(float p_dry) {
	param_dry = p_dry;
}

void Reverb::set_predelay(float p_predelay) {
	param_predelay = p_predelay;
}

void Reverb::set_predelay_feedback(float p_predelay_fb) {
	param_predelay_fb = p_predelay_fb;
}

void Reverb::set_highpass(float p_frq) {
	if (p_frq > 1) {
		p_frq = 1;
	}
	if (p_frq < 0) {
		p_frq = 0;
	}
	param_hpf = p_frq;
}

void Reverb::set_extra_spread(float p_spread) {
	param_extra_spread = p_spread;
}

void Reverb::set_mix_rate(float p_mix_rate) {
	param_mix_rate = p_mix_rate;
	configure_buffers();
}

void Reverb::set_extra_spread_base(float p_sec) {
	param_extra_spread_base = p_sec;
	configure_buffers();
}

void Reverb::configure_buffers() {
	clear_buffers(); //clear if necessary

	for (int i = 0; i < MAX_COMBS; i++) {
		Comb &c = comb[i];

		std::get<6>(c) = std::rint(param_extra_spread_base * param_mix_rate);

		int len = std::rint(comb_tunings[i] * param_mix_rate) + std::get<6>(c);
		if (len < 5) {
			len = 5; //may this happen?
		}

		std::get<1>(c) = memnew_arr(float, len);
		std::get<5>(c) = 0;
		for (int j = 0; j < len; j++) {
			std::get<1>(c)[j] = 0;
		}
		std::get<0>(c) = len;
	}

	for (int i = 0; i < MAX_ALLPASS; i++) {
		AllPass &a = allpass[i];

		a.second.second = std::rint(param_extra_spread_base * param_mix_rate);

		int len = std::rint(allpass_tunings[i] * param_mix_rate) + a.second.second;
		if (len < 5) {
			len = 5; //may this happen?
		}

		a.first.second = memnew_arr(float, len);
		a.second.first = 0;
		for (int j = 0; j < len; j++) {
			a.first.second[j] = 0;
		}
		a.first.first = len;
	}

	echo_buffer_size = (int)(((float)MAX_ECHO_MS / 1000.0) * param_mix_rate + 1.0);
	echo_buffer = memnew_arr(float, echo_buffer_size);
	for (int i = 0; i < echo_buffer_size; i++) {
		echo_buffer[i] = 0;
	}

	echo_buffer_pos = 0;
}

void Reverb::update_parameters() {
	//more freeverb derived constants
	static const float room_scale = 0.28f;
	static const float room_offset = 0.7f;

	for (int i = 0; i < MAX_COMBS; i++) {
		Comb &c = comb[i];
		std::get<2>(c) = room_offset + param_room_size * room_scale;
		if (std::get<2>(c) < room_offset) {
			std::get<2>(c) = room_offset;
		} else if (std::get<2>(c) > (room_offset + room_scale)) {
			std::get<2>(c) = (room_offset + room_scale);
		}

		float auxdmp = param_damp / 2.0 + 0.5; //only half the range (0.5 .. 1.0 is enough)
		auxdmp *= auxdmp;

		std::get<3>(c) = std::exp(-Math::TAU * auxdmp * 10000 / param_mix_rate); // 0 .. 10khz
	}
}

void Reverb::clear_buffers() {
	if (echo_buffer) {
		memdelete_arr(echo_buffer);
	}

	for (int i = 0; i < MAX_COMBS; i++) {
		if (std::get<1>(comb[i])) {
			memdelete_arr(std::get<1>(comb[i]));
		}

		std::get<1>(comb[i]) = nullptr;
	}

	for (int i = 0; i < MAX_ALLPASS; i++) {
		if (allpass[i].first.second) {
			memdelete_arr(allpass[i].first.second);
		}

		allpass[i].first.second = nullptr;
	}
}

Reverb::Reverb() {
	param_room_size = 0.8;
	param_damp = 0.5;
	param_dry = 1.0;
	param_wet = 0.0;
	param_mix_rate = 44100;
	param_extra_spread_base = 0;
	param_extra_spread = 1.0;
	param_predelay = 150;
	param_predelay_fb = 0.4;
	param_hpf = 0;

	input_buffer = memnew_arr(float, INPUT_BUFFER_MAX_SIZE);

	configure_buffers();
	update_parameters();
}

Reverb::~Reverb() {
	memdelete_arr(input_buffer);
	clear_buffers();
}

#ifdef PROCESS_ALLPASS
#undef PROCESS_ALLPASS
#endif

#include "servers/display/display_server.h"
// Inlined servers/text/text_server.compat.inc
#ifndef DISABLE_DEPRECATED

#include "servers/display/display_server.h"

void TextServer::_font_draw_glyph_bind_compat_104872(const RID& p_font, const RID& p_canvas,
	int64_t p_size, const Vector2& p_pos, int64_t p_index, const Color& p_color) const
{
	font_draw_glyph(p_font, p_canvas, p_size, p_pos, p_index, p_color, 0.0);
}

void TextServer::_font_draw_glyph_outline_bind_compat_104872(const RID& p_font, const RID& p_canvas,
	int64_t p_size, int64_t p_outline_size, const Vector2& p_pos, int64_t p_index,
	const Color& p_color) const
{
	font_draw_glyph_outline(p_font, p_canvas, p_size, p_outline_size, p_pos, p_index, p_color, 0.0);
}

void TextServer::_shaped_text_draw_bind_compat_104872(const RID& p_shaped, const RID& p_canvas,
	const Vector2& p_pos, double p_clip_l, double p_clip_r, const Color& p_color) const
{
	shaped_text_draw(p_shaped, p_canvas, p_pos, p_clip_l, p_clip_r, p_color, 0.0);
}

void TextServer::_shaped_text_draw_outline_bind_compat_104872(const RID& p_shaped,
	const RID& p_canvas, const Vector2& p_pos, double p_clip_l, double p_clip_r,
	int64_t p_outline_size, const Color& p_color) const
{
	shaped_text_draw_outline(
		p_shaped, p_canvas, p_pos, p_clip_l, p_clip_r, p_outline_size, p_color, 0.0);
}

#endif // DISABLE_DEPRECATED

#include "servers/display/display_server.h"

#ifndef DISABLE_DEPRECATED
#endif // DISABLE_DEPRECATED

void TextServerManager::initialize()
{
	if (data) {
		return;
	}
	data = memnew(Data);
}

void TextServerManager::finalize()
{
	if (!data) {
		return;
	}
	if (data->first.is_valid()) {
		data->first.unref();
	}
	while (data->second.size() > 0) {
		data->second.remove_at(0);
	}
	memdelete(data);
	data = nullptr;
}

void TextServerManager::add_interface(const Ref<TextServer>& p_interface)
{
	ERR_FAIL_NULL(data);
	data->second.append(p_interface);
}

void TextServerManager::remove_interface(const Ref<TextServer>& p_interface)
{
	ERR_FAIL_NULL(data);
	data->second.erase(p_interface);
}

int TextServerManager::get_interface_count()
{
	return data ? data->second.size() : 0;
}

Ref<TextServer> TextServerManager::get_interface(int p_index)
{
	ERR_FAIL_NULL_V(data, nullptr);
	ERR_FAIL_INDEX_V(p_index, data->second.size(), nullptr);
	return data->second[p_index];
}

Ref<TextServer> TextServerManager::find_interface(const String& p_name)
{
	ERR_FAIL_NULL_V(data, nullptr);
	int idx = -1;
	for (int i = 0; i < data->second.size(); i++) {
		if (data->second[i]->get_name() == p_name) {
			idx = i;
			break;
		}
	}

	ERR_FAIL_COND_V_MSG(idx == -1, nullptr, "Interface not found.");
	return data->second[idx];
}

bool Glyph::operator==(const Glyph& p_a) const
{
	return (p_a.index == index) && (p_a.font_rid == font_rid) && (p_a.font_size == font_size) &&
		   (p_a.start == start);
}

bool Glyph::operator!=(const Glyph& p_a) const
{
	return (p_a.index != index) || (p_a.font_rid != font_rid) || (p_a.font_size != font_size) ||
		   (p_a.start != start);
}

bool Glyph::operator<(const Glyph& p_a) const
{
	if (p_a.start == start) {
		if (p_a.count == count) {
			if ((p_a.flags & TextServer::GRAPHEME_IS_VIRTUAL) == TextServer::GRAPHEME_IS_VIRTUAL) {
				return true;
			}
			else {
				return false;
			}
		}
		return p_a.count > count;
	}
	return p_a.start < start;
}

bool Glyph::operator>(const Glyph& p_a) const
{
	if (p_a.start == start) {
		if (p_a.count == count) {
			if ((p_a.flags & TextServer::GRAPHEME_IS_VIRTUAL) == TextServer::GRAPHEME_IS_VIRTUAL) {
				return false;
			}
			else {
				return true;
			}
		}
		return p_a.count < count;
	}
	return p_a.start > start;
}

double TextServer::vp_oversampling = 0.0;

_FORCE_INLINE_ int32_t ot_tag_from_string(const char* p_str, int p_len)
{
	char tag[4];
	uint32_t i;

	if (!p_str || !p_len || !*p_str) {
		return OT_TAG(0, 0, 0, 0);
	}

	if (p_len < 0 || p_len > 4) {
		p_len = 4;
	}
	for (i = 0; i < (uint32_t)p_len && p_str[i]; i++) {
		tag[i] = p_str[i];
	}

	for (; i < 4; i++) {
		tag[i] = ' ';
	}

	return OT_TAG(tag[0], tag[1], tag[2], tag[3]);
}

int64_t TextServer::name_to_tag(const String& p_name) const
{
	// No readable name, use tag string.
	return ot_tag_from_string(p_name.replace("custom_", "").ascii().get_data(), -1);
}

_FORCE_INLINE_ void ot_tag_to_string(int32_t p_tag, char* p_buf)
{
	p_buf[0] = (char)(uint8_t)(p_tag >> 24);
	p_buf[1] = (char)(uint8_t)(p_tag >> 16);
	p_buf[2] = (char)(uint8_t)(p_tag >> 8);
	p_buf[3] = (char)(uint8_t)(p_tag >> 0);
}

String TextServer::tag_to_name(int64_t p_tag) const
{
	// No readable name, use tag string.
	char name[5];
	memset(name, 0, 5);
	ot_tag_to_string(p_tag, name);
	return String("custom_") + String(name);
}

Vector2 TextServer::get_hex_code_box_size(int64_t p_size, int64_t p_index) const
{
	int w = ((p_index <= 0xFF) ? 1 : ((p_index <= 0xFFFF) ? 2 : 3));
	int sp = MAX(0, w - 1);
	int sz = MAX(1, Math::round(p_size / 15.f));

	return Vector2(4 + 3 * w + sp + 1, 15) * sz;
}

void TextServer::_draw_hex_code_box_number(const RID& p_canvas, int64_t p_size,
	const Vector2& p_pos, uint8_t p_index, const Color& p_color) const
{
	static uint8_t chars[] = {0x7E, 0x30, 0x6D, 0x79, 0x33, 0x5B, 0x5F, 0x70, 0x7F, 0x7B, 0x77,
		0x1F, 0x4E, 0x3D, 0x4F, 0x47, 0x00};
	uint8_t x = chars[p_index];
	if (x & (1 << 6)) {
		Renderer::canvas_item_add_rect(
			p_canvas, Rect2(p_pos, Size2(3, 1) * p_size), p_color);
	}
	if (x & (1 << 5)) {
		Renderer::canvas_item_add_rect(
			p_canvas, Rect2(p_pos + Point2(2, 0) * p_size, Size2(1, 3) * p_size), p_color);
	}
	if (x & (1 << 4)) {
		Renderer::canvas_item_add_rect(
			p_canvas, Rect2(p_pos + Point2(2, 2) * p_size, Size2(1, 3) * p_size), p_color);
	}
	if (x & (1 << 3)) {
		Renderer::canvas_item_add_rect(
			p_canvas, Rect2(p_pos + Point2(0, 4) * p_size, Size2(3, 1) * p_size), p_color);
	}
	if (x & (1 << 2)) {
		Renderer::canvas_item_add_rect(
			p_canvas, Rect2(p_pos + Point2(0, 2) * p_size, Size2(1, 3) * p_size), p_color);
	}
	if (x & (1 << 1)) {
		Renderer::canvas_item_add_rect(
			p_canvas, Rect2(p_pos, Size2(1, 3) * p_size), p_color);
	}
	if (x & (1 << 0)) {
		Renderer::canvas_item_add_rect(
			p_canvas, Rect2(p_pos + Point2(0, 2) * p_size, Size2(3, 1) * p_size), p_color);
	}
}

void TextServer::draw_hex_code_box(const RID& p_canvas, int64_t p_size, const Vector2& p_pos,
	int64_t p_index, const Color& p_color) const
{
	if (p_index == 0) {
		return;
	}

	int w = ((p_index <= 0xFF) ? 1 : ((p_index <= 0xFFFF) ? 2 : 3));
	int sp = MAX(0, w - 1);
	int sz = MAX(1, Math::round(p_size / 15.f));

	Size2 size = Vector2(4 + 3 * w + sp, 15) * sz;
	Point2 pos = p_pos - Point2i(0, size.y * 0.85);

	// Draw frame.
	Renderer::canvas_item_add_rect(
		p_canvas, Rect2(pos + Point2(0, 0), Size2(sz, size.y)), p_color);
	Renderer::canvas_item_add_rect(
		p_canvas, Rect2(pos + Point2(size.x - sz, 0), Size2(sz, size.y)), p_color);
	Renderer::canvas_item_add_rect(
		p_canvas, Rect2(pos + Point2(0, 0), Size2(size.x, sz)), p_color);
	Renderer::canvas_item_add_rect(
		p_canvas, Rect2(pos + Point2(0, size.y - sz), Size2(size.x, sz)), p_color);

	uint8_t a = p_index & 0x0F;
	uint8_t b = (p_index >> 4) & 0x0F;
	uint8_t c = (p_index >> 8) & 0x0F;
	uint8_t d = (p_index >> 12) & 0x0F;
	uint8_t e = (p_index >> 16) & 0x0F;
	uint8_t f = (p_index >> 20) & 0x0F;

	// Draw hex code.
	if (p_index <= 0xFF) {
		_draw_hex_code_box_number(p_canvas, sz, pos + Point2(2, 2) * sz, b, p_color);
		_draw_hex_code_box_number(p_canvas, sz, pos + Point2(2, 8) * sz, a, p_color);
	}
	else if (p_index <= 0xFFFF) {
		_draw_hex_code_box_number(p_canvas, sz, pos + Point2(2, 2) * sz, d, p_color);
		_draw_hex_code_box_number(p_canvas, sz, pos + Point2(6, 2) * sz, c, p_color);
		_draw_hex_code_box_number(p_canvas, sz, pos + Point2(2, 8) * sz, b, p_color);
		_draw_hex_code_box_number(p_canvas, sz, pos + Point2(6, 8) * sz, a, p_color);
	}
	else {
		_draw_hex_code_box_number(p_canvas, sz, pos + Point2(2, 2) * sz, f, p_color);
		_draw_hex_code_box_number(p_canvas, sz, pos + Point2(6, 2) * sz, e, p_color);
		_draw_hex_code_box_number(p_canvas, sz, pos + Point2(10, 2) * sz, d, p_color);
		_draw_hex_code_box_number(p_canvas, sz, pos + Point2(2, 8) * sz, c, p_color);
		_draw_hex_code_box_number(p_canvas, sz, pos + Point2(6, 8) * sz, b, p_color);
		_draw_hex_code_box_number(p_canvas, sz, pos + Point2(10, 8) * sz, a, p_color);
	}
}

PackedInt32Array TextServer::shaped_text_get_line_breaks_adv(const RID& p_shaped,
	const PackedFloat32Array& p_width, int64_t p_start, bool p_once, uint32_t p_break_flags) const
{
	return PackedInt32Array();
}

PackedInt32Array TextServer::shaped_text_get_line_breaks(
	const RID& p_shaped, double p_width, int64_t p_start, uint32_t p_break_flags) const
{
	return PackedInt32Array();
}

bool TextServer::shaped_text_has_visible_chars(const RID& p_shaped) const
{
	int v_size = shaped_text_get_glyph_count(p_shaped);
	if (v_size == 0) {
		return false;
	}

	const Glyph* glyphs = shaped_text_get_glyphs(p_shaped);
	for (int i = 0; i < v_size; i++) {
		if (glyphs[i].index != 0 &&
			(glyphs[i].flags & GRAPHEME_IS_VIRTUAL) != GRAPHEME_IS_VIRTUAL) {
			return true;
		}
	}
	return false;
}

PackedInt32Array TextServer::shaped_text_get_word_breaks(
	const RID& p_shaped, uint32_t p_grapheme_flags, uint32_t p_skip_grapheme_flags) const
{
	PackedInt32Array words;

	const_cast<TextServer*>(this)->shaped_text_update_justification_ops(p_shaped);
	const Vector2i& range = shaped_text_get_range(p_shaped);

	int word_start = range.x;

	const int l_size = shaped_text_get_glyph_count(p_shaped);
	const Glyph* l_gl = const_cast<TextServer*>(this)->shaped_text_sort_logical(p_shaped);

	for (int i = 0; i < l_size; i++) {
		if (l_gl[i].count > 0) {
			if ((l_gl[i].flags & p_grapheme_flags) != 0 &&
				(l_gl[i].flags & p_skip_grapheme_flags) == 0) {
				int next = (i == 0) ? l_gl[i].start : l_gl[i - 1].end;
				if (word_start < next) {
					words.push_back(word_start);
					words.push_back(next);
				}
				word_start = l_gl[i].end;
			}
		}
	}
	if (l_size > 0) {
		if (word_start != range.y) {
			words.push_back(word_start);
			words.push_back(range.y);
		}
	}

	return words;
}

CaretInfo TextServer::shaped_text_get_carets(const RID& p_shaped, int64_t p_position) const
{
	TextServer::Orientation orientation = shaped_text_get_orientation(p_shaped);
	const Vector2& range = shaped_text_get_range(p_shaped);
	real_t ascent = shaped_text_get_ascent(p_shaped);
	real_t descent = shaped_text_get_descent(p_shaped);
	real_t height = (ascent + descent) / 2;

	real_t off = 0.0f;
	real_t obj_off = -1.0f;
	CaretInfo caret;
	caret.second.first = DIRECTION_AUTO;
	caret.second.second = DIRECTION_AUTO;

	int v_size = shaped_text_get_glyph_count(p_shaped);
	const Glyph* glyphs = shaped_text_get_glyphs(p_shaped);

	for (int i = 0; i < v_size; i++) {
		if (glyphs[i].count > 0) {
			// Skip inline objects.
			if ((glyphs[i].flags & GRAPHEME_IS_EMBEDDED_OBJECT) == GRAPHEME_IS_EMBEDDED_OBJECT &&
				glyphs[i].start == glyphs[i].end) {
				obj_off = glyphs[i].advance;
				continue;
			}
			// Caret before grapheme (top / left).
			if (p_position == glyphs[i].start &&
				((glyphs[i].flags & GRAPHEME_IS_VIRTUAL) != GRAPHEME_IS_VIRTUAL)) {
				real_t advance = 0.f;
				for (int j = 0; j < glyphs[i].count; j++) {
					advance += glyphs[i + j].advance * glyphs[i + j].repeat;
				}
				real_t char_adv = advance / (real_t)(glyphs[i].end - glyphs[i].start);
				Rect2 cr;
				if (orientation == ORIENTATION_HORIZONTAL) {
					if (glyphs[i].start == range.x) {
						cr.size.y = height * 2;
					}
					else {
						cr.size.y = height;
					}
					cr.position.y = -ascent;
					cr.position.x = off;
					if ((glyphs[i].flags & GRAPHEME_IS_RTL) == GRAPHEME_IS_RTL) {
						caret.second.second = DIRECTION_RTL;
						cr.position.x += advance;
						cr.size.x = -char_adv;
					}
					else {
						caret.second.second = DIRECTION_LTR;
						cr.size.x = char_adv;
					}
				}
				else {
					if (glyphs[i].start == range.x) {
						cr.size.x = height * 2;
					}
					else {
						cr.size.x = height;
					}
					cr.position.x = -ascent;
					cr.position.y = off;
					if ((glyphs[i].flags & GRAPHEME_IS_RTL) == GRAPHEME_IS_RTL) {
						caret.second.second = DIRECTION_RTL;
						cr.position.y += advance;
						cr.size.y = -char_adv;
					}
					else {
						caret.second.second = DIRECTION_LTR;
						cr.size.y = char_adv;
					}
				}
				caret.first.second = cr;
			}
			// Caret after grapheme (bottom / right).
			if (p_position == glyphs[i].end &&
				((glyphs[i].flags & GRAPHEME_IS_VIRTUAL) != GRAPHEME_IS_VIRTUAL)) {
				real_t advance = 0.f;
				for (int j = 0; j < glyphs[i].count; j++) {
					advance += glyphs[i + j].advance * glyphs[i + j].repeat;
				}
				real_t char_adv = advance / (real_t)(glyphs[i].end - glyphs[i].start);
				Rect2 cr;
				if (orientation == ORIENTATION_HORIZONTAL) {
					if (glyphs[i].end == range.y) {
						cr.size.y = height * 2;
						cr.position.y = -ascent;
					}
					else {
						cr.size.y = height;
						cr.position.y = -ascent + height;
					}
					cr.position.x = off;
					if ((glyphs[i].flags & GRAPHEME_IS_RTL) != GRAPHEME_IS_RTL) {
						caret.second.first = DIRECTION_LTR;
						cr.position.x += advance;
						cr.size.x = -char_adv;
					}
					else {
						caret.second.first = DIRECTION_RTL;
						cr.size.x = char_adv;
					}
				}
				else {
					cr.size.y = 1.0f;
					if (glyphs[i].end == range.y) {
						cr.size.x = height * 2;
						cr.position.x = -ascent;
					}
					else {
						cr.size.x = height;
						cr.position.x = -ascent + height;
					}
					cr.position.y = off;
					if ((glyphs[i].flags & GRAPHEME_IS_RTL) != GRAPHEME_IS_RTL) {
						caret.second.first = DIRECTION_LTR;
						cr.position.y += advance;
						cr.size.y = -char_adv;
					}
					else {
						caret.second.first = DIRECTION_RTL;
						cr.position.x += advance;
						cr.size.y = char_adv;
					}
				}
				cr.position.x += MAX(0.0, obj_off); // Prevent split caret when on an inline object.
				caret.first.first = cr;
			}
			// Caret inside grapheme (middle).
			if (p_position > glyphs[i].start && p_position < glyphs[i].end &&
				(glyphs[i].flags & GRAPHEME_IS_VIRTUAL) != GRAPHEME_IS_VIRTUAL) {
				real_t advance = 0.f;
				for (int j = 0; j < glyphs[i].count; j++) {
					advance += glyphs[i + j].advance * glyphs[i + j].repeat;
				}
				real_t char_adv = advance / (real_t)(glyphs[i].end - glyphs[i].start);
				Rect2 cr;
				if (orientation == ORIENTATION_HORIZONTAL) {
					cr.size.y = height * 2;
					cr.position.y = -ascent;
					if ((glyphs[i].flags & GRAPHEME_IS_RTL) == GRAPHEME_IS_RTL) {
						cr.position.x = off + char_adv * (glyphs[i].end - p_position);
						cr.size.x = -char_adv;
					}
					else {
						cr.position.x = off + char_adv * (p_position - glyphs[i].start);
						cr.size.x = char_adv;
					}
				}
				else {
					cr.size.x = height * 2;
					cr.position.x = -ascent;
					if ((glyphs[i].flags & GRAPHEME_IS_RTL) == GRAPHEME_IS_RTL) {
						cr.position.y = off + char_adv * (glyphs[i].end - p_position);
						cr.size.y = -char_adv;
					}
					else {
						cr.position.y = off + char_adv * (p_position - glyphs[i].start);
						cr.size.y = char_adv;
					}
				}
				caret.first.second = cr;
				caret.first.first = cr;
			}
		}
		off += glyphs[i].advance * glyphs[i].repeat;
		if (obj_off >= 0.0) {
			off += obj_off;
			obj_off = -1.0;
		}
	}
	return caret;
}

TextServer::Direction TextServer::shaped_text_get_dominant_direction_in_range(
	const RID& p_shaped, int64_t p_start, int64_t p_end) const
{
	if (p_start == p_end) {
		return DIRECTION_AUTO;
	}

	int start = MIN(p_start, p_end);
	int end = MAX(p_start, p_end);

	int rtl = 0;
	int ltr = 0;

	int v_size = shaped_text_get_glyph_count(p_shaped);
	const Glyph* glyphs = shaped_text_get_glyphs(p_shaped);

	for (int i = 0; i < v_size; i++) {
		if ((glyphs[i].end > start) && (glyphs[i].start < end)) {
			if (glyphs[i].count > 0) {
				if ((glyphs[i].flags & GRAPHEME_IS_RTL) == GRAPHEME_IS_RTL) {
					rtl++;
				}
				else {
					ltr++;
				}
			}
		}
	}
	if (ltr == rtl) {
		return DIRECTION_AUTO;
	}
	else if (ltr > rtl) {
		return DIRECTION_LTR;
	}
	else {
		return DIRECTION_RTL;
	}
}

_FORCE_INLINE_ void _push_range(Vector<Vector2>& r_vector, real_t p_start, real_t p_end)
{
	if (!r_vector.is_empty() &&
		Math::is_equal_approx(r_vector[r_vector.size() - 1].y, p_start, (real_t)UNIT_EPSILON)) {
		r_vector.write[r_vector.size() - 1].y = p_end;
	}
	else {
		r_vector.push_back(Vector2(p_start, p_end));
	}
}

Vector<Vector2> TextServer::shaped_text_get_selection(
	const RID& p_shaped, int64_t p_start, int64_t p_end) const
{
	Vector<Vector2> ranges;

	if (p_start == p_end) {
		return ranges;
	}

	int start = MIN(p_start, p_end);
	int end = MAX(p_start, p_end);

	int v_size = shaped_text_get_glyph_count(p_shaped);
	const Glyph* glyphs = shaped_text_get_glyphs(p_shaped);

	real_t off = 0.0f;
	for (int i = 0; i < v_size; i++) {
		for (int k = 0; k < glyphs[i].repeat; k++) {
			if ((glyphs[i].count > 0) &&
				((glyphs[i].index != 0) ||
					((glyphs[i].flags & GRAPHEME_IS_SPACE) == GRAPHEME_IS_SPACE))) {
				if (glyphs[i].start < end && glyphs[i].end > start) {
					// Grapheme fully in selection range.
					if (glyphs[i].start >= start && glyphs[i].end <= end) {
						real_t advance = 0.f;
						for (int j = 0; j < glyphs[i].count; j++) {
							advance += glyphs[i + j].advance;
						}
						_push_range(ranges, off, off + advance);
					}
					// Only start of grapheme is in selection range.
					if (glyphs[i].start >= start && glyphs[i].end > end) {
						real_t advance = 0.f;
						for (int j = 0; j < glyphs[i].count; j++) {
							advance += glyphs[i + j].advance;
						}
						real_t char_adv = advance / (real_t)(glyphs[i].end - glyphs[i].start);
						if ((glyphs[i].flags & GRAPHEME_IS_RTL) == GRAPHEME_IS_RTL) {
							_push_range(
								ranges, off + char_adv * (glyphs[i].end - end), off + advance);
						}
						else {
							_push_range(ranges, off, off + char_adv * (end - glyphs[i].start));
						}
					}
					// Only end of grapheme is in selection range.
					if (glyphs[i].start < start && glyphs[i].end <= end) {
						real_t advance = 0.f;
						for (int j = 0; j < glyphs[i].count; j++) {
							advance += glyphs[i + j].advance;
						}
						real_t char_adv = advance / (real_t)(glyphs[i].end - glyphs[i].start);
						if ((glyphs[i].flags & GRAPHEME_IS_RTL) == GRAPHEME_IS_RTL) {
							_push_range(ranges, off, off + char_adv * (glyphs[i].end - start));
						}
						else {
							_push_range(
								ranges, off + char_adv * (start - glyphs[i].start), off + advance);
						}
					}
					// Selection range is within grapheme.
					if (glyphs[i].start < start && glyphs[i].end > end) {
						real_t advance = 0.f;
						for (int j = 0; j < glyphs[i].count; j++) {
							advance += glyphs[i + j].advance;
						}
						real_t char_adv = advance / (real_t)(glyphs[i].end - glyphs[i].start);
						if ((glyphs[i].flags & GRAPHEME_IS_RTL) == GRAPHEME_IS_RTL) {
							_push_range(ranges, off + char_adv * (glyphs[i].end - end),
								off + char_adv * (glyphs[i].end - start));
						}
						else {
							_push_range(ranges, off + char_adv * (start - glyphs[i].start),
								off + char_adv * (end - glyphs[i].start));
						}
					}
				}
			}
			off += glyphs[i].advance;
		}
	}

	return ranges;
}

int64_t TextServer::shaped_text_hit_test_grapheme(const RID& p_shaped, double p_coords) const
{
	// Exact grapheme hit test, return -1 if missed.
	double off = 0.0f;

	int v_size = shaped_text_get_glyph_count(p_shaped);
	const Glyph* glyphs = shaped_text_get_glyphs(p_shaped);

	for (int i = 0; i < v_size; i++) {
		for (int j = 0; j < glyphs[i].repeat; j++) {
			if (p_coords >= off && p_coords < off + glyphs[i].advance) {
				return i;
			}
			off += glyphs[i].advance;
		}
	}
	return -1;
}

int64_t TextServer::shaped_text_hit_test_position(const RID& p_shaped, double p_coords) const
{
	int v_size = shaped_text_get_glyph_count(p_shaped);
	const Glyph* glyphs = shaped_text_get_glyphs(p_shaped);

	// Cursor placement hit test.

	// Place caret to the left of the leftmost grapheme, or to position 0 if string is empty.
	if (Math::floor(p_coords) <= 0) {
		if (v_size > 0) {
			if ((glyphs[0].flags & GRAPHEME_IS_RTL) == GRAPHEME_IS_RTL) {
				return glyphs[0].end;
			}
			else {
				return glyphs[0].start;
			}
		}
		else {
			return 0;
		}
	}

	// Place caret to the right of the rightmost grapheme, or to position 0 if string is empty.
	if (Math::ceil(p_coords) >= shaped_text_get_width(p_shaped)) {
		if (v_size > 0) {
			if ((glyphs[v_size - 1].flags & GRAPHEME_IS_RTL) == GRAPHEME_IS_RTL) {
				return glyphs[v_size - 1].start;
			}
			else {
				return glyphs[v_size - 1].end;
			}
		}
		else {
			return 0;
		}
	}

	real_t off = 0.0f;
	for (int i = 0; i < v_size; i++) {
		if (glyphs[i].count > 0) {
			real_t advance = 0.f;
			for (int j = 0; j < glyphs[i].count; j++) {
				advance += glyphs[i + j].advance * glyphs[i + j].repeat;
			}
			if (((glyphs[i].flags & GRAPHEME_IS_VIRTUAL) == GRAPHEME_IS_VIRTUAL) &&
				(p_coords >= off && p_coords < off + advance)) {
				if ((glyphs[i].flags & GRAPHEME_IS_RTL) == GRAPHEME_IS_RTL) {
					return glyphs[i].end;
				}
				else {
					return glyphs[i].start;
				}
			}
			// Ligature, handle mid-grapheme hit.
			if (p_coords >= off && p_coords < off + advance &&
				glyphs[i].end > glyphs[i].start + 1) {
				int cnt = glyphs[i].end - glyphs[i].start;
				real_t char_adv = advance / (real_t)(cnt);
				real_t sub_off = off;
				for (int j = 0; j < cnt; j++) {
					// Place caret to the left of clicked sub-grapheme.
					if (p_coords >= sub_off && p_coords < sub_off + char_adv / 2) {
						if ((glyphs[i].flags & GRAPHEME_IS_RTL) == GRAPHEME_IS_RTL) {
							return glyphs[i].end - j;
						}
						else {
							return glyphs[i].start + j;
						}
					}
					// Place caret to the right of clicked sub-grapheme.
					if (p_coords >= sub_off + char_adv / 2 && p_coords < sub_off + char_adv) {
						if ((glyphs[i].flags & GRAPHEME_IS_RTL) == GRAPHEME_IS_RTL) {
							return glyphs[i].start + (cnt - 1) - j;
						}
						else {
							return glyphs[i].end - (cnt - 1) + j;
						}
					}
					sub_off += char_adv;
				}
			}
			// Place caret to the left of clicked grapheme.
			if (p_coords >= off && p_coords < off + advance / 2) {
				if ((glyphs[i].flags & GRAPHEME_IS_RTL) == GRAPHEME_IS_RTL) {
					return glyphs[i].end;
				}
				else {
					return glyphs[i].start;
				}
			}
			// Place caret to the right of clicked grapheme.
			if (p_coords >= off + advance / 2 && p_coords < off + advance) {
				if ((glyphs[i].flags & GRAPHEME_IS_RTL) == GRAPHEME_IS_RTL) {
					return glyphs[i].start;
				}
				else {
					return glyphs[i].end;
				}
			}
		}
		off += glyphs[i].advance * glyphs[i].repeat;
	}

	return -1;
}

Vector2 TextServer::shaped_text_get_grapheme_bounds(const RID& p_shaped, int64_t p_pos) const
{
	int v_size = shaped_text_get_glyph_count(p_shaped);
	const Glyph* glyphs = shaped_text_get_glyphs(p_shaped);

	real_t off = 0.0f;
	for (int i = 0; i < v_size; i++) {
		if ((glyphs[i].count > 0) &&
			((glyphs[i].index != 0) ||
				((glyphs[i].flags & GRAPHEME_IS_SPACE) == GRAPHEME_IS_SPACE))) {
			if (glyphs[i].start <= p_pos && glyphs[i].end >= p_pos) {
				real_t advance = 0.f;
				for (int j = 0; j < glyphs[i].count; j++) {
					advance += glyphs[i + j].advance;
				}
				return Vector2(off, off + advance);
			}
		}
		off += glyphs[i].advance * glyphs[i].repeat;
	}

	return Vector2();
}

int64_t TextServer::shaped_text_next_grapheme_pos(const RID& p_shaped, int64_t p_pos) const
{
	int v_size = shaped_text_get_glyph_count(p_shaped);
	const Glyph* glyphs = shaped_text_get_glyphs(p_shaped);
	for (int i = 0; i < v_size; i++) {
		if (p_pos >= glyphs[i].start && p_pos < glyphs[i].end) {
			return glyphs[i].end;
		}
	}
	return p_pos;
}

int64_t TextServer::shaped_text_prev_grapheme_pos(const RID& p_shaped, int64_t p_pos) const
{
	int v_size = shaped_text_get_glyph_count(p_shaped);
	const Glyph* glyphs = shaped_text_get_glyphs(p_shaped);
	for (int i = 0; i < v_size; i++) {
		if (p_pos > glyphs[i].start && p_pos <= glyphs[i].end) {
			return glyphs[i].start;
		}
	}

	return p_pos;
}

int64_t TextServer::shaped_text_prev_character_pos(const RID& p_shaped, int64_t p_pos) const
{
	const PackedInt32Array& chars = shaped_text_get_character_breaks(p_shaped);
	int64_t prev = shaped_text_get_range(p_shaped).x;
	for (const int32_t& E : chars) {
		if (E >= p_pos) {
			return prev;
		}
		prev = E;
	}
	return prev;
}

int64_t TextServer::shaped_text_next_character_pos(const RID& p_shaped, int64_t p_pos) const
{
	const PackedInt32Array& chars = shaped_text_get_character_breaks(p_shaped);
	int64_t prev = shaped_text_get_range(p_shaped).x;
	for (const int32_t& E : chars) {
		if (E > p_pos) {
			return E;
		}
		prev = E;
	}
	return prev;
}

int64_t TextServer::shaped_text_closest_character_pos(const RID& p_shaped, int64_t p_pos) const
{
	const PackedInt32Array& chars = shaped_text_get_character_breaks(p_shaped);
	int64_t prev = shaped_text_get_range(p_shaped).x;
	for (const int32_t& E : chars) {
		if (E == p_pos) {
			return E;
		}
		else if (E > p_pos) {
			if ((E - p_pos) < (p_pos - prev)) {
				return E;
			}
			else {
				return prev;
			}
		}
		prev = E;
	}
	return prev;
}

PackedInt32Array TextServer::string_get_character_breaks(
	const String& p_string, const String& p_language) const
{
	PackedInt32Array ret;
	if (!p_string.is_empty()) {
		ret.resize(p_string.size() - 1);
		for (int i = 0; i < p_string.size() - 1; i++) {
			ret.write[i] = i + 1;
		}
	}
	return ret;
}

void TextServer::shaped_text_draw(const RID& p_shaped, const RID& p_canvas, const Vector2& p_pos,
	double p_clip_l, double p_clip_r, const Color& p_color, float p_oversampling) const
{
	TextServer::Orientation orientation = shaped_text_get_orientation(p_shaped);
	bool hex_codes =
		shaped_text_get_preserve_control(p_shaped) || shaped_text_get_preserve_invalid(p_shaped);

	bool rtl = shaped_text_get_direction(p_shaped) == DIRECTION_RTL;

	int ellipsis_pos = shaped_text_get_ellipsis_pos(p_shaped);
	int trim_pos = shaped_text_get_trim_pos(p_shaped);

	const Glyph* ellipsis_glyphs = shaped_text_get_ellipsis_glyphs(p_shaped);
	int ellipsis_gl_size = shaped_text_get_ellipsis_glyph_count(p_shaped);

	int v_size = shaped_text_get_glyph_count(p_shaped);
	const Glyph* glyphs = shaped_text_get_glyphs(p_shaped);

	Vector2 ofs;
	// Draw RTL ellipsis string when needed.
	if (rtl && ellipsis_pos >= 0) {
		for (int i = ellipsis_gl_size - 1; i >= 0; i--) {
			for (int j = 0; j < ellipsis_glyphs[i].repeat; j++) {
				font_draw_glyph(ellipsis_glyphs[i].font_rid, p_canvas, ellipsis_glyphs[i].font_size,
					ofs + p_pos + Vector2(ellipsis_glyphs[i].x_off, ellipsis_glyphs[i].y_off),
					ellipsis_glyphs[i].index, p_color, p_oversampling);
				if (orientation == ORIENTATION_HORIZONTAL) {
					ofs.x += ellipsis_glyphs[i].advance;
				}
				else {
					ofs.y += ellipsis_glyphs[i].advance;
				}
			}
		}
	}
	// Draw at the baseline.
	for (int i = 0; i < v_size; i++) {
		if (trim_pos >= 0) {
			if (rtl) {
				if (i < trim_pos) {
					continue;
				}
			}
			else {
				if (i >= trim_pos) {
					break;
				}
			}
		}
		for (int j = 0; j < glyphs[i].repeat; j++) {
			if (p_clip_r > 0) {
				// Clip right / bottom.
				if (orientation == ORIENTATION_HORIZONTAL) {
					if (ofs.x + glyphs[i].advance > p_clip_r) {
						return;
					}
				}
				else {
					if (ofs.y + glyphs[i].advance > p_clip_r) {
						return;
					}
				}
			}
			if (p_clip_l > 0) {
				// Clip left / top.
				if (orientation == ORIENTATION_HORIZONTAL) {
					if (ofs.x < p_clip_l) {
						ofs.x += glyphs[i].advance;
						continue;
					}
				}
				else {
					if (ofs.y < p_clip_l) {
						ofs.y += glyphs[i].advance;
						continue;
					}
				}
			}

			if (glyphs[i].font_rid != RID()) {
				font_draw_glyph(glyphs[i].font_rid, p_canvas, glyphs[i].font_size,
					ofs + p_pos + Vector2(glyphs[i].x_off, glyphs[i].y_off), glyphs[i].index,
					p_color, p_oversampling);
			}
			else if (hex_codes &&
					   ((glyphs[i].flags & GRAPHEME_IS_VIRTUAL) != GRAPHEME_IS_VIRTUAL) &&
					   ((glyphs[i].flags & GRAPHEME_IS_EMBEDDED_OBJECT) !=
						   GRAPHEME_IS_EMBEDDED_OBJECT)) {
				TextServer::draw_hex_code_box(p_canvas, glyphs[i].font_size,
					ofs + p_pos + Vector2(glyphs[i].x_off, glyphs[i].y_off), glyphs[i].index,
					p_color);
			}
			if (orientation == ORIENTATION_HORIZONTAL) {
				ofs.x += glyphs[i].advance;
			}
			else {
				ofs.y += glyphs[i].advance;
			}
		}
	}
	// Draw LTR ellipsis string when needed.
	if (!rtl && ellipsis_pos >= 0) {
		for (int i = 0; i < ellipsis_gl_size; i++) {
			for (int j = 0; j < ellipsis_glyphs[i].repeat; j++) {
				font_draw_glyph(ellipsis_glyphs[i].font_rid, p_canvas, ellipsis_glyphs[i].font_size,
					ofs + p_pos + Vector2(ellipsis_glyphs[i].x_off, ellipsis_glyphs[i].y_off),
					ellipsis_glyphs[i].index, p_color, p_oversampling);
				if (orientation == ORIENTATION_HORIZONTAL) {
					ofs.x += ellipsis_glyphs[i].advance;
				}
				else {
					ofs.y += ellipsis_glyphs[i].advance;
				}
			}
		}
	}
}

void TextServer::shaped_text_draw_outline(const RID& p_shaped, const RID& p_canvas,
	const Vector2& p_pos, double p_clip_l, double p_clip_r, int64_t p_outline_size,
	const Color& p_color, float p_oversampling) const
{
	TextServer::Orientation orientation = shaped_text_get_orientation(p_shaped);

	bool rtl = (shaped_text_get_inferred_direction(p_shaped) == DIRECTION_RTL);

	int ellipsis_pos = shaped_text_get_ellipsis_pos(p_shaped);
	int trim_pos = shaped_text_get_trim_pos(p_shaped);

	const Glyph* ellipsis_glyphs = shaped_text_get_ellipsis_glyphs(p_shaped);
	int ellipsis_gl_size = shaped_text_get_ellipsis_glyph_count(p_shaped);

	int v_size = shaped_text_get_glyph_count(p_shaped);
	const Glyph* glyphs = shaped_text_get_glyphs(p_shaped);

	Vector2 ofs;
	// Draw RTL ellipsis string when needed.
	if (rtl && ellipsis_pos >= 0) {
		for (int i = ellipsis_gl_size - 1; i >= 0; i--) {
			for (int j = 0; j < ellipsis_glyphs[i].repeat; j++) {
				font_draw_glyph_outline(ellipsis_glyphs[i].font_rid, p_canvas,
					ellipsis_glyphs[i].font_size, p_outline_size,
					ofs + p_pos + Vector2(ellipsis_glyphs[i].x_off, ellipsis_glyphs[i].y_off),
					ellipsis_glyphs[i].index, p_color, p_oversampling);
				if (orientation == ORIENTATION_HORIZONTAL) {
					ofs.x += ellipsis_glyphs[i].advance;
				}
				else {
					ofs.y += ellipsis_glyphs[i].advance;
				}
			}
		}
	}
	// Draw at the baseline.
	for (int i = 0; i < v_size; i++) {
		if (trim_pos >= 0) {
			if (rtl) {
				if (i < trim_pos) {
					continue;
				}
			}
			else {
				if (i >= trim_pos) {
					break;
				}
			}
		}
		for (int j = 0; j < glyphs[i].repeat; j++) {
			if (p_clip_r > 0) {
				// Clip right / bottom.
				if (orientation == ORIENTATION_HORIZONTAL) {
					if (ofs.x + glyphs[i].advance > p_clip_r) {
						return;
					}
				}
				else {
					if (ofs.y + glyphs[i].advance > p_clip_r) {
						return;
					}
				}
			}
			if (p_clip_l > 0) {
				// Clip left / top.
				if (orientation == ORIENTATION_HORIZONTAL) {
					if (ofs.x < p_clip_l) {
						ofs.x += glyphs[i].advance;
						continue;
					}
				}
				else {
					if (ofs.y < p_clip_l) {
						ofs.y += glyphs[i].advance;
						continue;
					}
				}
			}
			if (glyphs[i].font_rid != RID()) {
				font_draw_glyph_outline(glyphs[i].font_rid, p_canvas, glyphs[i].font_size,
					p_outline_size, ofs + p_pos + Vector2(glyphs[i].x_off, glyphs[i].y_off),
					glyphs[i].index, p_color, p_oversampling);
			}
			if (orientation == ORIENTATION_HORIZONTAL) {
				ofs.x += glyphs[i].advance;
			}
			else {
				ofs.y += glyphs[i].advance;
			}
		}
	}
	// Draw LTR ellipsis string when needed.
	if (!rtl && ellipsis_pos >= 0) {
		for (int i = 0; i < ellipsis_gl_size; i++) {
			for (int j = 0; j < ellipsis_glyphs[i].repeat; j++) {
				font_draw_glyph_outline(ellipsis_glyphs[i].font_rid, p_canvas,
					ellipsis_glyphs[i].font_size, p_outline_size,
					ofs + p_pos + Vector2(ellipsis_glyphs[i].x_off, ellipsis_glyphs[i].y_off),
					ellipsis_glyphs[i].index, p_color, p_oversampling);
				if (orientation == ORIENTATION_HORIZONTAL) {
					ofs.x += ellipsis_glyphs[i].advance;
				}
				else {
					ofs.y += ellipsis_glyphs[i].advance;
				}
			}
		}
	}
}

void TextServer::_diacritics_map_add(const String& p_from, char32_t p_to)
{
	for (int i = 0; i < p_from.size(); i++) {
		diacritics_map[p_from[i]] = p_to;
	}
}

void TextServer::_init_diacritics_map()
{
	diacritics_map.clear();

	// Latin.
	_diacritics_map_add(U"ÀÁÂÃÄÅĀĂĄǍǞǠǺȀȂȦḀẠẢẤẦẨẪẬẮẰẲẴẶ", U'A');
	_diacritics_map_add(U"àáâãäåāăąǎǟǡǻȁȃȧḁẚạảấầẩẫậắằẳẵặ", U'a');
	_diacritics_map_add(U"ǢǼ", U'Æ');
	_diacritics_map_add(U"ǣǽ", U'æ');
	_diacritics_map_add(U"ḂḄḆ", U'B');
	_diacritics_map_add(U"ḃḅḇ", U'b');
	_diacritics_map_add(U"ÇĆĈĊČḈ", U'C');
	_diacritics_map_add(U"çćĉċčḉ", U'c');
	_diacritics_map_add(U"ĎḊḌḎḐḒ", U'D');
	_diacritics_map_add(U"ďḋḍḏḑḓ", U'd');
	_diacritics_map_add(U"ÈÉÊËĒĔĖĘĚȆȨḔḖḘḚḜẸẺẼẾỀỂỄỆ", U'E');
	_diacritics_map_add(U"èéêëēĕėęěȇȩḕḗḙḛḝẹẻẽếềểễệ", U'e');
	_diacritics_map_add(U"Ḟ", U'F');
	_diacritics_map_add(U"ḟ", U'f');
	_diacritics_map_add(U"ĜĞĠĢǦǴḠ", U'G');
	_diacritics_map_add(U"ĝğġģǧǵḡ", U'g');
	_diacritics_map_add(U"ĤȞḢḤḦḨḪ", U'H');
	_diacritics_map_add(U"ĥȟḣḥḧḩḫẖ", U'h');
	_diacritics_map_add(U"ÌÍÎÏĨĪĬĮİǏȈȊḬḮỈỊ", U'I');
	_diacritics_map_add(U"ìíîïĩīĭįıǐȉȋḭḯỉị", U'i');
	_diacritics_map_add(U"Ĵ", U'J');
	_diacritics_map_add(U"ĵ", U'j');
	_diacritics_map_add(U"ĶǨḰḲḴ", U'K');
	_diacritics_map_add(U"ķĸǩḱḳḵ", U'k');
	_diacritics_map_add(U"ĹĻĽĿḶḸḺḼ", U'L');
	_diacritics_map_add(U"ĺļľŀḷḹḻḽ", U'l');
	_diacritics_map_add(U"ḾṀṂ", U'M');
	_diacritics_map_add(U"ḿṁṃ", U'm');
	_diacritics_map_add(U"ÑŃŅŇǸṄṆṈṊ", U'N');
	_diacritics_map_add(U"ñńņňŉǹṅṇṉṋ", U'n');
	_diacritics_map_add(U"ÒÓÔÕÖŌŎŐƠǑǪǬȌȎȪȬȮȰṌṎṐṒỌỎỐỒỔỖỘỚỜỞỠỢ", U'O');
	_diacritics_map_add(U"òóôõöōŏőơǒǫǭȍȏȫȭȯȱṍṏṑṓọỏốồổỗộớờởỡợ", U'o');
	_diacritics_map_add(U"ṔṖ", U'P');
	_diacritics_map_add(U"ṗṕ", U'p');
	_diacritics_map_add(U"ŔŖŘȐȒṘṚṜṞ", U'R');
	_diacritics_map_add(U"ŕŗřȑȓṙṛṝṟ", U'r');
	_diacritics_map_add(U"ŚŜŞŠȘṠṢṤṦṨ", U'S');
	_diacritics_map_add(U"śŝşšſșṡṣṥṧṩẛẜẝ", U's');
	_diacritics_map_add(U"ŢŤȚṪṬṮṰ", U'T');
	_diacritics_map_add(U"ţťțṫṭṯṱẗ", U't');
	_diacritics_map_add(U"ÙÚÛÜŨŪŬŮŰŲƯǓǕǗǙǛȔȖṲṴṶṸṺỤỦỨỪỬỮỰ", U'U');
	_diacritics_map_add(U"ùúûüũūŭůűųưǔǖǘǚǜȕȗṳṵṷṹṻụủứừửữự", U'u');
	_diacritics_map_add(U"ṼṾ", U'V');
	_diacritics_map_add(U"ṽṿ", U'v');
	_diacritics_map_add(U"ŴẀẂẄẆẈ", U'W');
	_diacritics_map_add(U"ŵẁẃẅẇẉẘ", U'w');
	_diacritics_map_add(U"ẊẌ", U'X');
	_diacritics_map_add(U"ẋẍ", U'x');
	_diacritics_map_add(U"ÝŶẎỲỴỶỸỾ", U'Y');
	_diacritics_map_add(U"ýÿŷẏẙỳỵỷỹỿ", U'y');
	_diacritics_map_add(U"ŹŻŽẐẒẔ", U'Z');
	_diacritics_map_add(U"źżžẑẓẕ", U'z');

	// Greek.
	_diacritics_map_add(U"ΆἈἉἊἋἌἍἎἏᾈᾉᾊᾋᾌᾍᾎᾏᾸᾹᾺΆᾼ", U'Α');
	_diacritics_map_add(U"άἀἁἂἃἄἅἆἇὰάᾀᾁᾂᾃᾄᾅᾆᾇᾰᾱᾲᾳᾴᾶᾷ", U'α');
	_diacritics_map_add(U"ΈἘἙἚἛἜἝῈΈ", U'Ε');
	_diacritics_map_add(U"έἐἑἒἓἔἕὲέ", U'ε');
	_diacritics_map_add(U"ΉἨἩἪἫἬἭἮἯᾘᾙᾚᾛᾜᾝᾞᾟῊΉῌ", U'Η');
	_diacritics_map_add(U"ήἠἡἢἣἤἥἦἧὴήᾐᾑᾒᾓᾔᾕᾖᾗῂῃῄῆῇ", U'η');
	_diacritics_map_add(U"ΊΪἸἹἺἻἼἽἾἿῘῙῚΊ", U'Ι');
	_diacritics_map_add(U"ίΐϊἰἱἲἳἴἵἶἷὶίῐῑῒΐῖῗ", U'ι');
	_diacritics_map_add(U"ΌὈὉὊὋὌὍῸΌ", U'Ο');
	_diacritics_map_add(U"όὀὁὂὃὄὅὸό", U'ο');
	_diacritics_map_add(U"Ῥ", U'Ρ');
	_diacritics_map_add(U"ῤῥ", U'ρ');
	_diacritics_map_add(U"ΎΫϓϔὙὛὝὟῨῩῪΎ", U'Υ');
	_diacritics_map_add(U"ΰϋύὐὑὒὓὔὕὖὗὺύῠῡῢΰῦῧ", U'υ');
	_diacritics_map_add(U"ΏὨὩὪὫὬὭὮὯᾨᾩᾪᾫᾬᾭᾮᾯῺΏῼ", U'Ω');
	_diacritics_map_add(U"ώὠὡὢὣὤὥὦὧὼώᾠᾡᾢᾣᾤᾥᾦᾧῲῳῴῶῷ", U'ω');

	// Cyrillic.
	_diacritics_map_add(U"ӐӒ", U'А');
	_diacritics_map_add(U"ӑӓ", U'а');
	_diacritics_map_add(U"ЀЁӖ", U'Е');
	_diacritics_map_add(U"ѐёӗ", U'е');
	_diacritics_map_add(U"Ӛ", U'Ә');
	_diacritics_map_add(U"ӛ", U'ә');
	_diacritics_map_add(U"Ӝ", U'Ж');
	_diacritics_map_add(U"ӝ", U'ж');
	_diacritics_map_add(U"Ӟ", U'З');
	_diacritics_map_add(U"ӟ", U'з');
	_diacritics_map_add(U"Ѓ", U'Г');
	_diacritics_map_add(U"ѓ", U'г');
	_diacritics_map_add(U"Ї", U'І');
	_diacritics_map_add(U"ї", U'і');
	_diacritics_map_add(U"ЍӢӤЙ", U'И');
	_diacritics_map_add(U"ѝӣӥй", U'и');
	_diacritics_map_add(U"Ќ", U'К');
	_diacritics_map_add(U"ќ", U'к');
	_diacritics_map_add(U"Ӧ", U'О');
	_diacritics_map_add(U"ӧ", U'о');
	_diacritics_map_add(U"Ӫ", U'Ө');
	_diacritics_map_add(U"ӫ", U'ө');
	_diacritics_map_add(U"Ӭ", U'Э');
	_diacritics_map_add(U"ӭ", U'э');
	_diacritics_map_add(U"ЎӮӰӲ", U'У');
	_diacritics_map_add(U"ўӯӱӳ", U'у');
	_diacritics_map_add(U"Ӵ", U'Ч');
	_diacritics_map_add(U"ӵ", U'ч');
	_diacritics_map_add(U"Ӹ", U'Ы');
	_diacritics_map_add(U"ӹ", U'ы');
}

String TextServer::strip_diacritics(const String& p_string) const
{
	String result;
	for (int i = 0; i < p_string.length(); i++) {
		if (p_string[i] < 0x02B0 || p_string[i] > 0x036F) { // Skip combining diacritics.
			if (diacritics_map.has(p_string[i])) {
				result += diacritics_map[p_string[i]];
			}
			else {
				result += p_string[i];
			}
		}
	}
	return result;
}

#ifndef DISABLE_DEPRECATED
String TextServer::format_number(const String& p_string, const String& p_language) const
{
	const String lang =
		p_language.is_empty() ? TranslationServer::get_tool_locale() : p_language;
	return TranslationServer::format_number(p_string, lang);
}

String TextServer::parse_number(const String& p_string, const String& p_language) const
{
	const String lang =
		p_language.is_empty() ? TranslationServer::get_tool_locale() : p_language;
	return TranslationServer::parse_number(p_string, lang);
}

String TextServer::percent_sign(const String& p_language) const
{
	const String lang =
		p_language.is_empty() ? TranslationServer::get_tool_locale() : p_language;
	return TranslationServer::get_percent_sign(lang);
}
#endif // DISABLE_DEPRECATED

bool TextServer::is_valid_identifier(const String& p_string) const
{
	return p_string.is_valid_unicode_identifier();
}

bool TextServer::is_valid_letter(uint64_t p_unicode) const { return is_unicode_letter(p_unicode); }

void TextServerManager::set_primary_interface(const Ref<TextServer>& p_interface)
{
	ERR_FAIL_NULL(data);
	ERR_FAIL_COND(p_interface.is_null());
	data->first = p_interface;
}

// Inlined servers/display/display_server.compat.inc
#ifndef DISABLE_DEPRECATED

#include "servers/display/display_server.h"

RID DisplayServer::_accessibility_create_sub_text_edit_elements_bind_compat_113459(
	const RID& p_parent_rid, const RID& p_shaped_text, float p_min_height, int p_insert_pos)
{
	return accessibility_create_sub_text_edit_elements(
		p_parent_rid, p_shaped_text, p_min_height, p_insert_pos, false);
}

#endif // DISABLE_DEPRECATED

#include "servers/display/display_server.h"
#include "servers/display/display_server.h"

#if defined(RD_ENABLED)
#include "servers/display/display_server.h"
#endif

#if defined(VULKAN_ENABLED)
#define Window VulkanX11Window
#define Font VulkanX11Font
#include "servers/display/display_server.h"
#undef Font
#undef Window
#ifdef CursorShape
#undef CursorShape
#endif
#ifdef None
#undef None
#endif
#ifdef Status
#undef Status
#endif
#ifdef Bool
#undef Bool
#endif
#ifdef True
#undef True
#endif
#ifdef False
#undef False
#endif
#ifdef Always
#undef Always
#endif
#endif
#if defined(D3D12_ENABLED)
#include "servers/display/display_server.h"
#endif
#if defined(METAL_ENABLED)
#include "servers/display/display_server.h"
#endif

bool DisplayServer::window_early_clear_override_enabled = false;
Color DisplayServer::window_early_clear_override_color = Color(0, 0, 0, 0);

const char* DisplayServer::server_create_names[DisplayServer::MAX_SERVERS] = {"headless"};
DisplayServer::CreateFunction DisplayServer::server_create_functions[DisplayServer::MAX_SERVERS] = {
	&DisplayServerHeadless::create_func};
DisplayServer::GetRenderingDriversFunction
	DisplayServer::server_get_drivers_functions[DisplayServer::MAX_SERVERS] = {
		&DisplayServerHeadless::get_rendering_drivers_func};

int DisplayServer::server_create_count = 1;

DisplayServerDriver::DisplayServerDriver()
{
	DisplayServer::_bind_driver(this);
}

DisplayServerDriver::~DisplayServerDriver()
{
	DisplayServer::_unbind_driver(this);
}

bool DisplayServerDriver::tts_is_speaking() const
{
	WARN_PRINT("TTS is not supported by this display server.");
	return false;
}

bool DisplayServerDriver::tts_is_paused() const
{
	WARN_PRINT("TTS is not supported by this display server.");
	return false;
}

void DisplayServerDriver::tts_pause() { WARN_PRINT("TTS is not supported by this display server."); }

void DisplayServerDriver::tts_resume() { WARN_PRINT("TTS is not supported by this display server."); }

void DisplayServerDriver::tts_speak(const String& p_text, const String& p_voice, int p_volume,
	float p_pitch, float p_rate, int64_t p_utterance_id, bool p_interrupt)
{
	WARN_PRINT("TTS is not supported by this display server.");
}

PackedStringArray DisplayServerDriver::tts_get_voices_for_language(const String& p_language) const
{
	return PackedStringArray();
}

void DisplayServerDriver::tts_post_utterance_event(
	DisplayServerEnums::TTSUtteranceEvent p_event, int64_t p_id, int p_pos)
{
}

void DisplayServerDriver::tts_stop() { WARN_PRINT("TTS is not supported by this display server."); }

bool DisplayServerDriver::_get_window_early_clear_override(Color& r_color)
{
	if (DisplayServer::window_early_clear_override_enabled) {
		r_color = DisplayServer::window_early_clear_override_color;
		return true;
	}
	else if (Renderer::data) {
		r_color = Renderer::get_default_clear_color();
		return true;
	}
	else {
		return false;
	}
}

void DisplayServer::set_early_window_clear_color_override(bool p_enabled, Color p_color)
{
	window_early_clear_override_enabled = p_enabled;
	window_early_clear_override_color = p_color;
}

void DisplayServerDriver::mouse_set_mode(DisplayServerEnums::MouseMode p_mode)
{
	WARN_PRINT("Mouse is not supported by this display server.");
}

DisplayServerEnums::MouseMode DisplayServerDriver::mouse_get_mode() const
{
	return DisplayServerEnums::MOUSE_MODE_VISIBLE;
}

void DisplayServerDriver::mouse_set_mode_override(DisplayServerEnums::MouseMode p_mode)
{
	WARN_PRINT("Mouse is not supported by this display server.");
}

DisplayServerEnums::MouseMode DisplayServerDriver::mouse_get_mode_override() const
{
	return DisplayServerEnums::MOUSE_MODE_VISIBLE;
}

void DisplayServerDriver::mouse_set_mode_override_enabled(bool p_override_enabled)
{
	WARN_PRINT("Mouse is not supported by this display server.");
}

bool DisplayServerDriver::mouse_is_mode_override_enabled() const { return false; }

void DisplayServerDriver::warp_mouse(const Point2i& p_position) {}

Point2i DisplayServerDriver::mouse_get_position() const
{
	ERR_FAIL_V_MSG(Point2i(), "Mouse is not supported by this display server.");
}

void DisplayServerDriver::clipboard_set(const String& p_text)
{
	WARN_PRINT("Clipboard is not supported by this display server.");
}

String DisplayServerDriver::clipboard_get() const
{
	ERR_FAIL_V_MSG(String(), "Clipboard is not supported by this display server.");
}

Ref<Image> DisplayServerDriver::clipboard_get_image() const
{
	ERR_FAIL_V_MSG(Ref<Image>(), "Clipboard is not supported by this display server.");
}

bool DisplayServerDriver::clipboard_has() const { return !clipboard_get().is_empty(); }

bool DisplayServerDriver::clipboard_has_image() const { return clipboard_get_image().is_valid(); }

void DisplayServerDriver::clipboard_set_primary(const String& p_text)
{
	WARN_PRINT("Primary clipboard is not supported by this display server.");
}

String DisplayServerDriver::clipboard_get_primary() const
{
	ERR_FAIL_V_MSG(String(), "Primary clipboard is not supported by this display server.");
}

void DisplayServerDriver::screen_set_orientation(
	DisplayServerEnums::ScreenOrientation p_orientation, int p_screen)
{
	WARN_PRINT("Orientation not supported by this display server.");
}

DisplayServerEnums::ScreenOrientation DisplayServerDriver::screen_get_orientation(int p_screen) const
{
	return DisplayServerEnums::SCREEN_LANDSCAPE;
}

float DisplayServerDriver::screen_get_scale(int p_screen) const { return 1.0f; }

bool DisplayServerDriver::is_touchscreen_available() const
{
	return Input::is_initialized() && Input::is_emulating_touch_from_mouse();
}

void DisplayServerDriver::screen_set_keep_on(bool p_enable)
{
	WARN_PRINT("Keeping screen on not supported by this display server.");
}

bool DisplayServerDriver::screen_is_kept_on() const { return false; }

int DisplayServerDriver::get_screen_from_rect(const Rect2& p_rect) const
{
	int nearest_area = 0;
	int pos_screen = DisplayServerEnums::INVALID_SCREEN;
	for (int i = 0; i < get_screen_count(); i++) {
		Rect2i r;
		r.position = screen_get_position(i);
		r.size = screen_get_size(i);
		Rect2 inters = r.intersection(p_rect);
		int area = inters.size.width * inters.size.height;
		if (area > nearest_area) {
			pos_screen = i;
			nearest_area = area;
		}
	}
	return pos_screen;
}

DisplayServerEnums::WindowID DisplayServerDriver::create_sub_window(DisplayServerEnums::WindowMode p_mode,
	DisplayServerEnums::VSyncMode p_vsync_mode, uint32_t p_flags, const Rect2i& p_rect,
	bool p_exclusive, DisplayServerEnums::WindowID p_transient_parent)
{
	ERR_FAIL_V_MSG(
		DisplayServerEnums::INVALID_WINDOW_ID, "Sub-windows not supported by this display server.");
}

void DisplayServerDriver::show_window(DisplayServerEnums::WindowID p_id)
{
	ERR_FAIL_MSG("Sub-windows not supported by this display server.");
}

void DisplayServerDriver::delete_sub_window(DisplayServerEnums::WindowID p_id)
{
	ERR_FAIL_MSG("Sub-windows not supported by this display server.");
}

void DisplayServerDriver::window_set_exclusive(DisplayServerEnums::WindowID p_window, bool p_exclusive)
{
	// Do nothing, if not supported.
}

void DisplayServerDriver::window_set_mouse_passthrough(
	const Vector<Vector2>& p_region, DisplayServerEnums::WindowID p_window)
{
	ERR_FAIL_MSG("Mouse passthrough not supported by this display server.");
}

void DisplayServerDriver::gl_window_make_current(DisplayServerEnums::WindowID p_window_id)
{
	// noop except in gles
}

void DisplayServerDriver::window_set_ime_active(
	const bool p_active, DisplayServerEnums::WindowID p_window)
{
	WARN_PRINT("IME not supported by this display server.");
}

void DisplayServerDriver::window_set_ime_position(
	const Point2i& p_pos, DisplayServerEnums::WindowID p_window)
{
	WARN_PRINT("IME not supported by this display server.");
}

#ifndef DISABLE_DEPRECATED

RID DisplayServerDriver::accessibility_create_element(
	DisplayServerEnums::WindowID p_window, DisplayServerEnums::AccessibilityRole p_role)
{
	if (AccessibilityServer::is_initialized()) {
		return AccessibilityServer::create_element(
			p_window, (AccessibilityServerEnums::AccessibilityRole)p_role);
	}
	else {
		return RID();
	}
}

RID DisplayServerDriver::accessibility_create_sub_element(
	const RID& p_parent_rid, DisplayServerEnums::AccessibilityRole p_role, int p_insert_pos)
{
	if (AccessibilityServer::is_initialized()) {
		return AccessibilityServer::create_sub_element(
			p_parent_rid, (AccessibilityServerEnums::AccessibilityRole)p_role, p_insert_pos);
	}
	else {
		return RID();
	}
}

RID DisplayServerDriver::accessibility_create_sub_text_edit_elements(const RID& p_parent_rid,
	const RID& p_shaped_text, float p_min_height, int p_insert_pos, bool p_is_last_line)
{
	if (AccessibilityServer::is_initialized()) {
		return AccessibilityServer::create_sub_text_edit_elements(
			p_parent_rid, p_shaped_text, p_min_height, p_insert_pos, p_is_last_line);
	}
	else {
		return RID();
	}
}

bool DisplayServerDriver::accessibility_has_element(const RID& p_id) const
{
	if (AccessibilityServer::is_initialized()) {
		return AccessibilityServer::has_element(p_id);
	}
	else {
		return false;
	}
}

void DisplayServerDriver::accessibility_free_element(const RID& p_id)
{
	if (AccessibilityServer::is_initialized()) {
		AccessibilityServer::free_element(p_id);
	}
}

void DisplayServerDriver::accessibility_update_set_focus(const RID& p_id)
{
	if (AccessibilityServer::is_initialized()) {
		AccessibilityServer::update_set_focus(p_id);
	}
}

RID DisplayServerDriver::accessibility_get_window_root(DisplayServerEnums::WindowID p_window_id) const
{
	if (AccessibilityServer::is_initialized()) {
		return AccessibilityServer::get_window_root(p_window_id);
	}
	else {
		return RID();
	}
}

void DisplayServerDriver::accessibility_set_window_rect(
	DisplayServerEnums::WindowID p_window_id, const Rect2& p_rect_out, const Rect2& p_rect_in)
{
	if (AccessibilityServer::is_initialized()) {
		AccessibilityServer::set_window_rect(p_window_id, p_rect_out, p_rect_in);
	}
}

void DisplayServerDriver::accessibility_set_window_focused(
	DisplayServerEnums::WindowID p_window_id, bool p_focused)
{
	if (AccessibilityServer::is_initialized()) {
		AccessibilityServer::set_window_focused(p_window_id, p_focused);
	}
}

void DisplayServerDriver::accessibility_window_activation_completed(
	DisplayServerEnums::WindowID p_window_id)
{
	if (AccessibilityServer::is_initialized()) {
		AccessibilityServer::window_activation_completed(p_window_id);
	}
}

void DisplayServerDriver::accessibility_window_deactivation_completed(
	DisplayServerEnums::WindowID p_window_id)
{
	if (AccessibilityServer::is_initialized()) {
		AccessibilityServer::window_deactivation_completed(p_window_id);
	}
}

void DisplayServerDriver::accessibility_update_set_role(
	const RID& p_id, DisplayServerEnums::AccessibilityRole p_role)
{
	if (AccessibilityServer::is_initialized()) {
		AccessibilityServer::update_set_role(
			p_id, (AccessibilityServerEnums::AccessibilityRole)p_role);
	}
}

void DisplayServerDriver::accessibility_update_set_name(const RID& p_id, const String& p_name)
{
	if (AccessibilityServer::is_initialized()) {
		AccessibilityServer::update_set_name(p_id, p_name);
	}
}

void DisplayServerDriver::accessibility_update_set_description(
	const RID& p_id, const String& p_description)
{
	if (AccessibilityServer::is_initialized()) {
		AccessibilityServer::update_set_description(p_id, p_description);
	}
}

void DisplayServerDriver::accessibility_update_set_extra_info(
	const RID& p_id, const String& p_name_extra_info)
{
	if (AccessibilityServer::is_initialized()) {
		AccessibilityServer::update_set_extra_info(p_id, p_name_extra_info);
	}
}

void DisplayServerDriver::accessibility_update_set_value(const RID& p_id, const String& p_value)
{
	if (AccessibilityServer::is_initialized()) {
		AccessibilityServer::update_set_value(p_id, p_value);
	}
}

void DisplayServerDriver::accessibility_update_set_tooltip(const RID& p_id, const String& p_tooltip)
{
	if (AccessibilityServer::is_initialized()) {
		AccessibilityServer::update_set_tooltip(p_id, p_tooltip);
	}
}

void DisplayServerDriver::accessibility_update_set_bounds(const RID& p_id, const Rect2& p_rect)
{
	if (AccessibilityServer::is_initialized()) {
		AccessibilityServer::update_set_bounds(p_id, p_rect);
	}
}

void DisplayServerDriver::accessibility_update_set_transform(
	const RID& p_id, const Transform2D& p_transform)
{
	if (AccessibilityServer::is_initialized()) {
		AccessibilityServer::update_set_transform(p_id, p_transform);
	}
}

void DisplayServerDriver::accessibility_update_add_child(const RID& p_id, const RID& p_child_id)
{
	if (AccessibilityServer::is_initialized()) {
		AccessibilityServer::update_add_child(p_id, p_child_id);
	}
}

void DisplayServerDriver::accessibility_update_add_related_controls(
	const RID& p_id, const RID& p_related_id)
{
	if (AccessibilityServer::is_initialized()) {
		AccessibilityServer::update_add_related_controls(p_id, p_related_id);
	}
}

void DisplayServerDriver::accessibility_update_add_related_details(
	const RID& p_id, const RID& p_related_id)
{
	if (AccessibilityServer::is_initialized()) {
		AccessibilityServer::update_add_related_details(p_id, p_related_id);
	}
}

void DisplayServerDriver::accessibility_update_add_related_described_by(
	const RID& p_id, const RID& p_related_id)
{
	if (AccessibilityServer::is_initialized()) {
		AccessibilityServer::update_add_related_described_by(p_id, p_related_id);
	}
}

void DisplayServerDriver::accessibility_update_add_related_flow_to(
	const RID& p_id, const RID& p_related_id)
{
	if (AccessibilityServer::is_initialized()) {
		AccessibilityServer::update_add_related_flow_to(p_id, p_related_id);
	}
}

void DisplayServerDriver::accessibility_update_add_related_labeled_by(
	const RID& p_id, const RID& p_related_id)
{
	if (AccessibilityServer::is_initialized()) {
		AccessibilityServer::update_add_related_labeled_by(p_id, p_related_id);
	}
}

void DisplayServerDriver::accessibility_update_add_related_radio_group(
	const RID& p_id, const RID& p_related_id)
{
	if (AccessibilityServer::is_initialized()) {
		AccessibilityServer::update_add_related_radio_group(p_id, p_related_id);
	}
}

void DisplayServerDriver::accessibility_update_set_active_descendant(
	const RID& p_id, const RID& p_other_id)
{
	if (AccessibilityServer::is_initialized()) {
		AccessibilityServer::update_set_active_descendant(p_id, p_other_id);
	}
}

void DisplayServerDriver::accessibility_update_set_next_on_line(const RID& p_id, const RID& p_other_id)
{
	if (AccessibilityServer::is_initialized()) {
		AccessibilityServer::update_set_next_on_line(p_id, p_other_id);
	}
}

void DisplayServerDriver::accessibility_update_set_previous_on_line(
	const RID& p_id, const RID& p_other_id)
{
	if (AccessibilityServer::is_initialized()) {
		AccessibilityServer::update_set_previous_on_line(p_id, p_other_id);
	}
}

void DisplayServerDriver::accessibility_update_set_member_of(const RID& p_id, const RID& p_group_id)
{
	if (AccessibilityServer::is_initialized()) {
		AccessibilityServer::update_set_member_of(p_id, p_group_id);
	}
}

void DisplayServerDriver::accessibility_update_set_in_page_link_target(
	const RID& p_id, const RID& p_other_id)
{
	if (AccessibilityServer::is_initialized()) {
		AccessibilityServer::update_set_in_page_link_target(p_id, p_other_id);
	}
}

void DisplayServerDriver::accessibility_update_set_error_message(const RID& p_id, const RID& p_other_id)
{
	if (AccessibilityServer::is_initialized()) {
		AccessibilityServer::update_set_error_message(p_id, p_other_id);
	}
}

void DisplayServerDriver::accessibility_update_set_live(
	const RID& p_id, DisplayServerEnums::AccessibilityLiveMode p_live)
{
	if (AccessibilityServer::is_initialized()) {
		AccessibilityServer::update_set_live(
			p_id, (AccessibilityServerEnums::AccessibilityLiveMode)p_live);
	}
}

void DisplayServerDriver::accessibility_update_add_custom_action(
	const RID& p_id, int p_action_id, const String& p_action_description)
{
	if (AccessibilityServer::is_initialized()) {
		AccessibilityServer::update_add_custom_action(
			p_id, p_action_id, p_action_description);
	}
}

void DisplayServerDriver::accessibility_update_set_table_row_count(const RID& p_id, int p_count)
{
	if (AccessibilityServer::is_initialized()) {
		AccessibilityServer::update_set_table_row_count(p_id, p_count);
	}
}

void DisplayServerDriver::accessibility_update_set_table_column_count(const RID& p_id, int p_count)
{
	if (AccessibilityServer::is_initialized()) {
		AccessibilityServer::update_set_table_column_count(p_id, p_count);
	}
}

void DisplayServerDriver::accessibility_update_set_table_row_index(const RID& p_id, int p_index)
{
	if (AccessibilityServer::is_initialized()) {
		AccessibilityServer::update_set_table_row_index(p_id, p_index);
	}
}

void DisplayServerDriver::accessibility_update_set_table_column_index(const RID& p_id, int p_index)
{
	if (AccessibilityServer::is_initialized()) {
		AccessibilityServer::update_set_table_column_index(p_id, p_index);
	}
}

void DisplayServerDriver::accessibility_update_set_table_cell_position(
	const RID& p_id, int p_row_index, int p_column_index)
{
	if (AccessibilityServer::is_initialized()) {
		AccessibilityServer::update_set_table_cell_position(
			p_id, p_row_index, p_column_index);
	}
}

void DisplayServerDriver::accessibility_update_set_table_cell_span(
	const RID& p_id, int p_row_span, int p_column_span)
{
	if (AccessibilityServer::is_initialized()) {
		AccessibilityServer::update_set_table_cell_span(
			p_id, p_row_span, p_column_span);
	}
}

void DisplayServerDriver::accessibility_update_set_list_item_count(const RID& p_id, int p_size)
{
	if (AccessibilityServer::is_initialized()) {
		AccessibilityServer::update_set_list_item_count(p_id, p_size);
	}
}

void DisplayServerDriver::accessibility_update_set_list_item_index(const RID& p_id, int p_index)
{
	if (AccessibilityServer::is_initialized()) {
		AccessibilityServer::update_set_list_item_index(p_id, p_index);
	}
}

void DisplayServerDriver::accessibility_update_set_list_item_level(const RID& p_id, int p_level)
{
	if (AccessibilityServer::is_initialized()) {
		AccessibilityServer::update_set_list_item_level(p_id, p_level);
	}
}

void DisplayServerDriver::accessibility_update_set_list_item_selected(const RID& p_id, bool p_selected)
{
	if (AccessibilityServer::is_initialized()) {
		AccessibilityServer::update_set_list_item_selected(p_id, p_selected);
	}
}

void DisplayServerDriver::accessibility_update_set_list_item_expanded(const RID& p_id, bool p_expanded)
{
	if (AccessibilityServer::is_initialized()) {
		AccessibilityServer::update_set_list_item_expanded(p_id, p_expanded);
	}
}

void DisplayServerDriver::accessibility_update_set_popup_type(
	const RID& p_id, DisplayServerEnums::AccessibilityPopupType p_popup)
{
	if (AccessibilityServer::is_initialized()) {
		AccessibilityServer::update_set_popup_type(
			p_id, (AccessibilityServerEnums::AccessibilityPopupType)p_popup);
	}
}

void DisplayServerDriver::accessibility_update_set_checked(const RID& p_id, bool p_checekd)
{
	if (AccessibilityServer::is_initialized()) {
		AccessibilityServer::update_set_checked(p_id, p_checekd);
	}
}

void DisplayServerDriver::accessibility_update_set_num_value(const RID& p_id, double p_position)
{
	if (AccessibilityServer::is_initialized()) {
		AccessibilityServer::update_set_num_value(p_id, p_position);
	}
}

void DisplayServerDriver::accessibility_update_set_num_range(const RID& p_id, double p_min, double p_max)
{
	if (AccessibilityServer::is_initialized()) {
		AccessibilityServer::update_set_num_range(p_id, p_min, p_max);
	}
}

void DisplayServerDriver::accessibility_update_set_num_step(const RID& p_id, double p_step)
{
	if (AccessibilityServer::is_initialized()) {
		AccessibilityServer::update_set_num_step(p_id, p_step);
	}
}

void DisplayServerDriver::accessibility_update_set_num_jump(const RID& p_id, double p_jump)
{
	if (AccessibilityServer::is_initialized()) {
		AccessibilityServer::update_set_num_jump(p_id, p_jump);
	}
}

void DisplayServerDriver::accessibility_update_set_scroll_x(const RID& p_id, double p_position)
{
	if (AccessibilityServer::is_initialized()) {
		AccessibilityServer::update_set_scroll_x(p_id, p_position);
	}
}

void DisplayServerDriver::accessibility_update_set_scroll_x_range(
	const RID& p_id, double p_min, double p_max)
{
	if (AccessibilityServer::is_initialized()) {
		AccessibilityServer::update_set_scroll_x_range(p_id, p_min, p_max);
	}
}

void DisplayServerDriver::accessibility_update_set_scroll_y(const RID& p_id, double p_position)
{
	if (AccessibilityServer::is_initialized()) {
		AccessibilityServer::update_set_scroll_y(p_id, p_position);
	}
}

void DisplayServerDriver::accessibility_update_set_scroll_y_range(
	const RID& p_id, double p_min, double p_max)
{
	if (AccessibilityServer::is_initialized()) {
		AccessibilityServer::update_set_scroll_y_range(p_id, p_min, p_max);
	}
}

void DisplayServerDriver::accessibility_update_set_text_decorations(
	const RID& p_id, bool p_underline, bool p_strikethrough, bool p_overline)
{
	if (AccessibilityServer::is_initialized()) {
		AccessibilityServer::update_set_text_decorations(
			p_id, p_underline, p_strikethrough, p_overline, Color(0, 0, 0, 1));
	}
}

void DisplayServerDriver::accessibility_update_set_text_align(
	const RID& p_id, HorizontalAlignment p_align)
{
	if (AccessibilityServer::is_initialized()) {
		AccessibilityServer::update_set_text_align(p_id, p_align);
	}
}

void DisplayServerDriver::accessibility_update_set_text_selection(const RID& p_id,
	const RID& p_text_start_id, int p_start_char, const RID& p_text_end_id, int p_end_char)
{
	if (AccessibilityServer::is_initialized()) {
		AccessibilityServer::update_set_text_selection(
			p_id, p_text_start_id, p_start_char, p_text_end_id, p_end_char);
	}
}

void DisplayServerDriver::accessibility_update_set_flag(
	const RID& p_id, DisplayServerEnums::AccessibilityFlags p_flag, bool p_value)
{
	if (AccessibilityServer::is_initialized()) {
		AccessibilityServer::update_set_flag(
			p_id, (AccessibilityServerEnums::AccessibilityFlags)p_flag, p_value);
	}
}

void DisplayServerDriver::accessibility_update_set_classname(const RID& p_id, const String& p_classname)
{
	if (AccessibilityServer::is_initialized()) {
		AccessibilityServer::update_set_classname(p_id, p_classname);
	}
}

void DisplayServerDriver::accessibility_update_set_placeholder(
	const RID& p_id, const String& p_placeholder)
{
	if (AccessibilityServer::is_initialized()) {
		AccessibilityServer::update_set_placeholder(p_id, p_placeholder);
	}
}

void DisplayServerDriver::accessibility_update_set_language(const RID& p_id, const String& p_language)
{
	if (AccessibilityServer::is_initialized()) {
		AccessibilityServer::update_set_language(p_id, p_language);
	}
}

void DisplayServerDriver::accessibility_update_set_text_orientation(const RID& p_id, bool p_vertical)
{
	if (AccessibilityServer::is_initialized()) {
		AccessibilityServer::update_set_text_orientation(p_id, p_vertical);
	}
}

void DisplayServerDriver::accessibility_update_set_list_orientation(const RID& p_id, bool p_vertical)
{
	if (AccessibilityServer::is_initialized()) {
		AccessibilityServer::update_set_list_orientation(p_id, p_vertical);
	}
}

void DisplayServerDriver::accessibility_update_set_shortcut(const RID& p_id, const String& p_shortcut)
{
	if (AccessibilityServer::is_initialized()) {
		AccessibilityServer::update_set_shortcut(p_id, p_shortcut);
	}
}

void DisplayServerDriver::accessibility_update_set_url(const RID& p_id, const String& p_url)
{
	if (AccessibilityServer::is_initialized()) {
		AccessibilityServer::update_set_url(p_id, p_url);
	}
}

void DisplayServerDriver::accessibility_update_set_role_description(
	const RID& p_id, const String& p_description)
{
	if (AccessibilityServer::is_initialized()) {
		AccessibilityServer::update_set_role_description(p_id, p_description);
	}
}

void DisplayServerDriver::accessibility_update_set_state_description(
	const RID& p_id, const String& p_description)
{
	if (AccessibilityServer::is_initialized()) {
		AccessibilityServer::update_set_state_description(p_id, p_description);
	}
}

void DisplayServerDriver::accessibility_update_set_color_value(const RID& p_id, const Color& p_color)
{
	if (AccessibilityServer::is_initialized()) {
		AccessibilityServer::update_set_color_value(p_id, p_color);
	}
}

void DisplayServerDriver::accessibility_update_set_background_color(const RID& p_id, const Color& p_color)
{
	if (AccessibilityServer::is_initialized()) {
		AccessibilityServer::update_set_background_color(p_id, p_color);
	}
}

void DisplayServerDriver::accessibility_update_set_foreground_color(const RID& p_id, const Color& p_color)
{
	if (AccessibilityServer::is_initialized()) {
		AccessibilityServer::update_set_foreground_color(p_id, p_color);
	}
}

#endif // DISABLE_DEPRECATED

Point2i DisplayServerDriver::ime_get_selection() const
{
	ERR_FAIL_V_MSG(
		Point2i(), "IME or NOTIFICATION_WM_IME_UPDATE not supported by this display server.");
}

String DisplayServerDriver::ime_get_text() const
{
	ERR_FAIL_V_MSG(
		String(), "IME or NOTIFICATION_WM_IME_UPDATE not supported by this display server.");
}

void DisplayServerDriver::virtual_keyboard_show(const String& p_existing_text, const Rect2& p_screen_rect,
	DisplayServerEnums::VirtualKeyboardType p_type, int p_max_length, int p_cursor_start,
	int p_cursor_end)
{
	WARN_PRINT("Virtual keyboard not supported by this display server.");
}

void DisplayServerDriver::virtual_keyboard_hide()
{
	WARN_PRINT("Virtual keyboard not supported by this display server.");
}

// returns height of the currently shown keyboard (0 if keyboard is hidden)
int DisplayServerDriver::virtual_keyboard_get_height() const
{
	WARN_PRINT("Virtual keyboard not supported by this display server.");
	return 0;
}

bool DisplayServerDriver::has_hardware_keyboard() const { return true; }

void DisplayServerDriver::cursor_set_shape(DisplayServerEnums::CursorShape p_shape)
{
	WARN_PRINT("Cursor shape not supported by this display server.");
}

DisplayServerEnums::CursorShape DisplayServerDriver::cursor_get_shape() const
{
	return DisplayServerEnums::CURSOR_ARROW;
}

void DisplayServerDriver::cursor_set_custom_image(const Ref<Resource>& p_cursor,
	DisplayServerEnums::CursorShape p_shape, const Vector2& p_hotspot)
{
	WARN_PRINT("Custom cursor shape not supported by this display server.");
}

bool DisplayServerDriver::get_swap_cancel_ok() { return false; }

void DisplayServerDriver::enable_for_stealing_focus(ProcessID pid) {}

Error DisplayServerDriver::embed_process(DisplayServerEnums::WindowID p_window, ProcessID p_pid,
	const Rect2i& p_rect, bool p_visible, bool p_grab_focus)
{
	WARN_PRINT("Embedded process not supported by this display server.");
	return ERR_UNAVAILABLE;
}

Error DisplayServerDriver::request_close_embedded_process(ProcessID p_pid)
{
	WARN_PRINT("Embedded process not supported by this display server.");
	return ERR_UNAVAILABLE;
}

Error DisplayServerDriver::remove_embedded_process(ProcessID p_pid)
{
	WARN_PRINT("Embedded process not supported by this display server.");
	return ERR_UNAVAILABLE;
}

ProcessID DisplayServerDriver::get_focused_process_id()
{
	WARN_PRINT("Embedded process not supported by this display server.");
	return 0;
}

void DisplayServerDriver::beep() const {}

int DisplayServerDriver::keyboard_get_layout_count() const { return 0; }

int DisplayServerDriver::keyboard_get_current_layout() const { return -1; }

void DisplayServerDriver::keyboard_set_current_layout(int p_index) {}

String DisplayServerDriver::keyboard_get_layout_language(int p_index) const { return ""; }

String DisplayServerDriver::keyboard_get_layout_name(int p_index) const { return "Not supported"; }

Key DisplayServerDriver::keyboard_get_keycode_from_physical(Key p_keycode) const
{
	ERR_FAIL_V_MSG(p_keycode, "Not supported by this display server.");
}

Key DisplayServerDriver::keyboard_get_label_from_physical(Key p_keycode) const
{
	ERR_FAIL_V_MSG(p_keycode, "Not supported by this display server.");
}

void DisplayServerDriver::show_emoji_and_symbol_picker() const {}

void DisplayServerDriver::force_process_and_drop_events() {}

void DisplayServerDriver::release_rendering_thread()
{
	WARN_PRINT("Rendering thread not supported by this display server.");
}

void DisplayServerDriver::swap_buffers()
{
	WARN_PRINT("Swap buffers not supported by this display server.");
}

void DisplayServerDriver::set_native_icon(const String& p_filename)
{
	WARN_PRINT("Native icon not supported by this display server.");
}

void DisplayServerDriver::set_icon(const Ref<Image>& p_icon)
{
	WARN_PRINT("Icon not supported by this display server.");
}

void DisplayServerDriver::status_indicator_set_icon(
	DisplayServerEnums::IndicatorID p_id, const Ref<Texture2D>& p_icon)
{
	WARN_PRINT("Status indicator not supported by this display server.");
}

void DisplayServerDriver::status_indicator_set_tooltip(
	DisplayServerEnums::IndicatorID p_id, const String& p_tooltip)
{
	WARN_PRINT("Status indicator not supported by this display server.");
}

void DisplayServerDriver::status_indicator_set_menu(
	DisplayServerEnums::IndicatorID p_id, const RID& p_menu_rid)
{
	WARN_PRINT("Status indicator not supported by this display server.");
}

Rect2 DisplayServerDriver::status_indicator_get_rect(DisplayServerEnums::IndicatorID p_id) const
{
	WARN_PRINT("Status indicator not supported by this display server.");
	return Rect2();
}

void DisplayServerDriver::delete_status_indicator(DisplayServerEnums::IndicatorID p_id)
{
	WARN_PRINT("Status indicator not supported by this display server.");
}

int64_t DisplayServerDriver::window_get_native_handle(
	DisplayServerEnums::HandleType p_handle_type, DisplayServerEnums::WindowID p_window) const
{
	WARN_PRINT("Native handle not supported by this display server.");
	return 0;
}

void DisplayServerDriver::window_set_vsync_mode(
	DisplayServerEnums::VSyncMode p_vsync_mode, DisplayServerEnums::WindowID p_window)
{
	WARN_PRINT("Changing the V-Sync mode is not supported by this display server.");
}

DisplayServerEnums::VSyncMode DisplayServerDriver::window_get_vsync_mode(
	DisplayServerEnums::WindowID p_window) const
{
	WARN_PRINT("Changing the V-Sync mode is not supported by this display server.");
	return DisplayServerEnums::VSyncMode::VSYNC_ENABLED;
}

bool DisplayServerDriver::window_is_hdr_output_supported(DisplayServerEnums::WindowID p_window) const
{
	return false;
}

void DisplayServerDriver::window_request_hdr_output(
	const bool p_enable, DisplayServerEnums::WindowID p_window)
{
	if (p_enable) {
		WARN_PRINT("HDR output requested, but it is not supported by this display server.");
	}
}

bool DisplayServerDriver::window_is_hdr_output_requested(DisplayServerEnums::WindowID p_window) const
{
	return false;
}

bool DisplayServerDriver::window_is_hdr_output_enabled(DisplayServerEnums::WindowID p_window) const
{
	return false;
}

void DisplayServerDriver::window_set_hdr_output_reference_luminance(
	const float p_reference_luminance, DisplayServerEnums::WindowID p_window)
{
	WARN_PRINT("Attempting to set reference luminance, but HDR output is not supported by this "
			   "display server.");
}

float DisplayServerDriver::window_get_hdr_output_reference_luminance(
	DisplayServerEnums::WindowID p_window) const
{
	return -1.0f;
}

float DisplayServerDriver::window_get_hdr_output_current_reference_luminance(
	DisplayServerEnums::WindowID p_window) const
{
	return 0.0f;
}

void DisplayServerDriver::window_set_hdr_output_max_luminance(
	const float p_max_luminance, DisplayServerEnums::WindowID p_window)
{
	WARN_PRINT(
		"Attempting to set max luminance, but HDR output is not supported by this display server.");
}

float DisplayServerDriver::window_get_hdr_output_max_luminance(
	DisplayServerEnums::WindowID p_window) const
{
	return -1.0f;
}

float DisplayServerDriver::window_get_hdr_output_current_max_luminance(
	DisplayServerEnums::WindowID p_window) const
{
	return 0.0f;
}

float DisplayServerDriver::window_get_output_max_linear_value(DisplayServerEnums::WindowID p_window) const
{
	return 1.0f;
}

DisplayServerEnums::WindowID DisplayServerDriver::get_focused_window() const
{
	return DisplayServerEnums::MAIN_WINDOW_ID; // Proper value for single windows.
}

void DisplayServerDriver::set_context(DisplayServerEnums::Context p_context) {}

Ref<Image> DisplayServerDriver::_get_cursor_image_from_resource(
	const Ref<Resource>& p_cursor, const Vector2& p_hotspot)
{
	Ref<Image> image;
	ERR_FAIL_COND_V_MSG(p_hotspot.x < 0 || p_hotspot.y < 0, image, "Hotspot outside cursor image.");

	Ref<Texture2D> texture = p_cursor;
	if (texture.is_valid()) {
		image = texture->get_image();
	}
	else {
		image = p_cursor;
	}
	ERR_FAIL_COND_V(image.is_null(), image);

	Size2 image_size = image->get_size();
	ERR_FAIL_COND_V_MSG(p_hotspot.x > image_size.width || p_hotspot.y > image_size.height, image,
		"Hotspot outside cursor image.");
	ERR_FAIL_COND_V_MSG(image_size.width > 256 || image_size.height > 256, image,
		"Cursor image too big. Max supported size is 256x256.");
	return image;
}

uint32_t DisplayServerDriver::mouse_get_button_state() const { return 0; }

void DisplayServer::_bind_driver(DisplayServerDriver* p_driver)
{
	driver = p_driver;
	Input::set_mouse_mode_func = _input_set_mouse_mode;
	Input::get_mouse_mode_func = _input_get_mouse_mode;
	Input::set_mouse_mode_override_func = _input_set_mouse_mode_override;
	Input::get_mouse_mode_override_func = _input_get_mouse_mode_override;
	Input::set_mouse_mode_override_enabled_func = _input_set_mouse_mode_override_enabled;
	Input::is_mouse_mode_override_enabled_func = _input_is_mouse_mode_override_enabled;
	Input::warp_mouse_func = _input_warp;
	Input::get_current_cursor_shape_func = _input_get_current_cursor_shape;
	Input::set_custom_mouse_cursor_func = _input_set_custom_mouse_cursor_func;
}

void DisplayServer::_unbind_driver(DisplayServerDriver* p_driver)
{
	if (driver == p_driver) {
		driver = nullptr;
	}
}

void DisplayServer::register_create_function(
	const char* p_name, CreateFunction p_function, GetRenderingDriversFunction p_get_drivers)
{
	ERR_FAIL_COND(server_create_count == MAX_SERVERS);
	// Headless display server is always last
	server_create_names[server_create_count] = server_create_names[server_create_count - 1];
	server_create_functions[server_create_count] = server_create_functions[server_create_count - 1];
	server_get_drivers_functions[server_create_count] = server_get_drivers_functions[server_create_count - 1];
	server_create_names[server_create_count - 1] = p_name;
	server_create_functions[server_create_count - 1] = p_function;
	server_get_drivers_functions[server_create_count - 1] = p_get_drivers;
	server_create_count++;
}

int DisplayServer::get_create_function_count() { return server_create_count; }

const char* DisplayServer::get_create_function_name(int p_index)
{
	ERR_FAIL_INDEX_V(p_index, server_create_count, nullptr);
	return server_create_names[p_index];
}

Vector<String> DisplayServer::get_create_function_rendering_drivers(int p_index)
{
	ERR_FAIL_INDEX_V(p_index, server_create_count, Vector<String>());
	return server_get_drivers_functions[p_index]();
}

DisplayServerDriver* DisplayServer::create(int p_index, const String& p_rendering_driver,
	DisplayServerEnums::WindowMode p_mode, DisplayServerEnums::VSyncMode p_vsync_mode,
	uint32_t p_flags, const Vector2i* p_position, const Vector2i& p_resolution, int p_screen,
	DisplayServerEnums::Context p_context, int64_t p_parent_window, Error& r_error)
{
	ERR_FAIL_INDEX_V(p_index, server_create_count, nullptr);
	if (driver) {
		memdelete(driver);
		driver = nullptr;
	}
	DisplayServerDriver* drv = server_create_functions[p_index](
		p_rendering_driver, p_mode, p_vsync_mode, p_flags, p_position, p_resolution, p_screen,
		p_context, p_parent_window, r_error);
	if (r_error != OK) {
		if (drv) {
			memdelete(drv);
		}
		return nullptr;
	}
	if (drv) {
		_bind_driver(drv);
	}
	return drv;
}

void DisplayServer::finalize()
{
	if (driver) {
		memdelete(driver);
		driver = nullptr;
	}
}

void DisplayServer::_input_set_mouse_mode(InputClassEnums::MouseMode p_mode)
{
	if (driver) {
		driver->mouse_set_mode(DisplayServerEnums::MouseMode(p_mode));
	}
}

InputClassEnums::MouseMode DisplayServer::_input_get_mouse_mode()
{
	if (driver) {
		return InputClassEnums::MouseMode(driver->mouse_get_mode());
	}
	return InputClassEnums::MouseMode(DisplayServerEnums::MOUSE_MODE_VISIBLE);
}

void DisplayServer::_input_set_mouse_mode_override(InputClassEnums::MouseMode p_mode)
{
	if (driver) {
		driver->mouse_set_mode_override(DisplayServerEnums::MouseMode(p_mode));
	}
}

InputClassEnums::MouseMode DisplayServer::_input_get_mouse_mode_override()
{
	if (driver) {
		return InputClassEnums::MouseMode(driver->mouse_get_mode_override());
	}
	return InputClassEnums::MouseMode(DisplayServerEnums::MOUSE_MODE_VISIBLE);
}

void DisplayServer::_input_set_mouse_mode_override_enabled(bool p_enabled)
{
	if (driver) {
		driver->mouse_set_mode_override_enabled(p_enabled);
	}
}

bool DisplayServer::_input_is_mouse_mode_override_enabled()
{
	return driver ? driver->mouse_is_mode_override_enabled() : false;
}

void DisplayServer::_input_warp(const Vector2& p_to_pos)
{
	if (driver) {
		driver->warp_mouse(p_to_pos);
	}
}

InputClassEnums::CursorShape DisplayServer::_input_get_current_cursor_shape()
{
	if (driver) {
		return (InputClassEnums::CursorShape)driver->cursor_get_shape();
	}
	return (InputClassEnums::CursorShape)DisplayServerEnums::CURSOR_ARROW;
}

void DisplayServer::_input_set_custom_mouse_cursor_func(
	const Ref<Resource>& p_image, InputClassEnums::CursorShape p_shape, const Vector2& p_hotspot)
{
	if (driver) {
		driver->cursor_set_custom_image(
			p_image, (DisplayServerEnums::CursorShape)p_shape, p_hotspot);
	}
}

bool DisplayServer::is_rendering_device_supported()
{
#if defined(RD_ENABLED)
	if (RD::data) {
		return true;
	}

	if (supported_rendering_device == DisplayServerEnums::RenderingDeviceCreationStatus::SUCCESS) {
		return true;
	}
	else if (supported_rendering_device ==
			   DisplayServerEnums::RenderingDeviceCreationStatus::FAILURE) {
		return false;
	}

	Error err;

#if defined(WINDOWS_ENABLED) || defined(LINUXBSD_ENABLED)
	// On some drivers combining OpenGL and RenderingDevice can result in crash, offload the check
	// to the subprocess.
	List<String> arguments;
	arguments.push_back("--test-rd-support");
	if (is_initialized()) {
		arguments.push_back("--display-driver");
		arguments.push_back(get_name().to_lower());
	}

	String pipe;
	int exitcode = 0;
	err = OS::execute(
		OS::get_executable_path(), arguments, &pipe, &exitcode);
	if (err == OK && exitcode == 0) {
		supported_rendering_device = DisplayServerEnums::RenderingDeviceCreationStatus::SUCCESS;
		return true;
	}
	else {
		supported_rendering_device = DisplayServerEnums::RenderingDeviceCreationStatus::FAILURE;
	}
#else // WINDOWS_ENABLED

	RenderingContextDriver* rcd = nullptr;

#if defined(VULKAN_ENABLED)
	rcd = memnew(RenderingContextDriverVulkan);
#endif
#ifdef D3D12_ENABLED
	if (rcd == nullptr) {
		rcd = memnew(RenderingContextDriverD3D12);
	}
#endif
#ifdef METAL_ENABLED
	if (rcd == nullptr) {
		GODOT_CLANG_WARNING_PUSH_AND_IGNORE("-Wunguarded-availability")
		// Eliminate "RenderingContextDriverMetal is only available on iOS 14.0 or newer".
		rcd = memnew(RenderingContextDriverMetal);
		GODOT_CLANG_WARNING_POP
	}
#endif

	if (rcd != nullptr) {
		err = rcd->initialize();
		if (err == OK) {
			err = RenderingDevice::initialize(rcd, rcd->device_get(0));
			RenderingDevice::finalize();
			if (err == OK) {
				// Creating a RenderingDevice is quite slow.
				// Cache the result for future usage, so that it's much faster on subsequent calls.
				supported_rendering_device =
					DisplayServerEnums::RenderingDeviceCreationStatus::SUCCESS;
				memdelete(rcd);
				rcd = nullptr;
				return true;
			}
			else {
				supported_rendering_device =
					DisplayServerEnums::RenderingDeviceCreationStatus::FAILURE;
			}
		}

		memdelete(rcd);
		rcd = nullptr;
	}

#endif // WINDOWS_ENABLED
#endif // RD_ENABLED
	return false;
}

bool DisplayServer::can_create_rendering_device() { return true; }

String DisplayServer::get_name()
{
	ERR_FAIL_COND_V(!is_initialized(), String());
	return driver->get_name();
}

void DisplayServer::set_context(DisplayServerEnums::Context p_context)
{
	ERR_FAIL_COND(!is_initialized());
	driver->set_context(p_context);
}

void DisplayServer::set_native_icon(const String& p_filename)
{
	ERR_FAIL_COND(!is_initialized());
	driver->set_native_icon(p_filename);
}

void DisplayServer::set_icon(const Ref<Image>& p_icon)
{
	ERR_FAIL_COND(!is_initialized());
	driver->set_icon(p_icon);
}

bool DisplayServer::has_feature(DisplayServerEnums::Feature p_feature)
{
	ERR_FAIL_COND_V(!is_initialized(), false);
	return driver->has_feature(p_feature);
}

void DisplayServer::process_events()
{
	ERR_FAIL_COND(!is_initialized());
	driver->process_events();
}

void DisplayServer::force_process_and_drop_events()
{
	ERR_FAIL_COND(!is_initialized());
	driver->force_process_and_drop_events();
}

void DisplayServer::release_rendering_thread()
{
	ERR_FAIL_COND(!is_initialized());
	driver->release_rendering_thread();
}

void DisplayServer::swap_buffers()
{
	ERR_FAIL_COND(!is_initialized());
	driver->swap_buffers();
}

void DisplayServer::beep()
{
	ERR_FAIL_COND(!is_initialized());
	driver->beep();
}

bool DisplayServer::tts_is_speaking()
{
	ERR_FAIL_COND_V(!is_initialized(), false);
	return driver->tts_is_speaking();
}

bool DisplayServer::tts_is_paused()
{
	ERR_FAIL_COND_V(!is_initialized(), false);
	return driver->tts_is_paused();
}

PackedStringArray DisplayServer::tts_get_voices_for_language(const String& p_language)
{
	ERR_FAIL_COND_V(!is_initialized(), PackedStringArray());
	return driver->tts_get_voices_for_language(p_language);
}

void DisplayServer::tts_speak(const String& p_text, const String& p_voice, int p_volume, float p_pitch, float p_rate, int64_t p_utterance_id, bool p_interrupt)
{
	ERR_FAIL_COND(!is_initialized());
	driver->tts_speak(p_text, p_voice, p_volume, p_pitch, p_rate, p_utterance_id, p_interrupt);
}

void DisplayServer::tts_pause()
{
	ERR_FAIL_COND(!is_initialized());
	driver->tts_pause();
}

void DisplayServer::tts_resume()
{
	ERR_FAIL_COND(!is_initialized());
	driver->tts_resume();
}

void DisplayServer::tts_stop()
{
	ERR_FAIL_COND(!is_initialized());
	driver->tts_stop();
}

void DisplayServer::tts_post_utterance_event(DisplayServerEnums::TTSUtteranceEvent p_event, int64_t p_id, int p_pos)
{
	ERR_FAIL_COND(!is_initialized());
	driver->tts_post_utterance_event(p_event, p_id, p_pos);
}

bool DisplayServer::is_dark_mode_supported()
{
	ERR_FAIL_COND_V(!is_initialized(), false);
	return driver->is_dark_mode_supported();
}

bool DisplayServer::is_dark_mode()
{
	ERR_FAIL_COND_V(!is_initialized(), false);
	return driver->is_dark_mode();
}

Color DisplayServer::get_accent_color()
{
	ERR_FAIL_COND_V(!is_initialized(), Color());
	return driver->get_accent_color();
}

Color DisplayServer::get_base_color()
{
	ERR_FAIL_COND_V(!is_initialized(), Color());
	return driver->get_base_color();
}

void DisplayServer::mouse_set_mode(DisplayServerEnums::MouseMode p_mode)
{
	ERR_FAIL_COND(!is_initialized());
	driver->mouse_set_mode(p_mode);
}

DisplayServerEnums::MouseMode DisplayServer::mouse_get_mode()
{
	ERR_FAIL_COND_V(!is_initialized(), DisplayServerEnums::MOUSE_MODE_VISIBLE);
	return driver->mouse_get_mode();
}

void DisplayServer::mouse_set_mode_override(DisplayServerEnums::MouseMode p_mode)
{
	ERR_FAIL_COND(!is_initialized());
	driver->mouse_set_mode_override(p_mode);
}

DisplayServerEnums::MouseMode DisplayServer::mouse_get_mode_override()
{
	ERR_FAIL_COND_V(!is_initialized(), DisplayServerEnums::MOUSE_MODE_VISIBLE);
	return driver->mouse_get_mode_override();
}

void DisplayServer::mouse_set_mode_override_enabled(bool p_override_enabled)
{
	ERR_FAIL_COND(!is_initialized());
	driver->mouse_set_mode_override_enabled(p_override_enabled);
}

bool DisplayServer::mouse_is_mode_override_enabled()
{
	ERR_FAIL_COND_V(!is_initialized(), false);
	return driver->mouse_is_mode_override_enabled();
}

void DisplayServer::warp_mouse(const Point2i& p_position)
{
	ERR_FAIL_COND(!is_initialized());
	driver->warp_mouse(p_position);
}

Point2i DisplayServer::mouse_get_position()
{
	ERR_FAIL_COND_V(!is_initialized(), Point2i());
	return driver->mouse_get_position();
}

uint32_t DisplayServer::mouse_get_button_state()
{
	ERR_FAIL_COND_V(!is_initialized(), 0);
	return driver->mouse_get_button_state();
}

void DisplayServer::cursor_set_shape(DisplayServerEnums::CursorShape p_shape)
{
	ERR_FAIL_COND(!is_initialized());
	driver->cursor_set_shape(p_shape);
}

DisplayServerEnums::CursorShape DisplayServer::cursor_get_shape()
{
	ERR_FAIL_COND_V(!is_initialized(), DisplayServerEnums::CURSOR_ARROW);
	return driver->cursor_get_shape();
}

void DisplayServer::cursor_set_custom_image(const Ref<Resource>& p_cursor, DisplayServerEnums::CursorShape p_shape, const Vector2& p_hotspot)
{
	ERR_FAIL_COND(!is_initialized());
	driver->cursor_set_custom_image(p_cursor, p_shape, p_hotspot);
}

Point2i DisplayServer::ime_get_selection()
{
	ERR_FAIL_COND_V(!is_initialized(), Point2i());
	return driver->ime_get_selection();
}

String DisplayServer::ime_get_text()
{
	ERR_FAIL_COND_V(!is_initialized(), String());
	return driver->ime_get_text();
}

void DisplayServer::virtual_keyboard_show(const String& p_existing_text, const Rect2& p_screen_rect, DisplayServerEnums::VirtualKeyboardType p_type, int p_max_length, int p_cursor_start, int p_cursor_end)
{
	ERR_FAIL_COND(!is_initialized());
	driver->virtual_keyboard_show(p_existing_text, p_screen_rect, p_type, p_max_length, p_cursor_start, p_cursor_end);
}

void DisplayServer::virtual_keyboard_hide()
{
	ERR_FAIL_COND(!is_initialized());
	driver->virtual_keyboard_hide();
}

int DisplayServer::virtual_keyboard_get_height()
{
	ERR_FAIL_COND_V(!is_initialized(), 0);
	return driver->virtual_keyboard_get_height();
}

bool DisplayServer::has_hardware_keyboard()
{
	ERR_FAIL_COND_V(!is_initialized(), false);
	return driver->has_hardware_keyboard();
}

int DisplayServer::keyboard_get_layout_count()
{
	ERR_FAIL_COND_V(!is_initialized(), 0);
	return driver->keyboard_get_layout_count();
}

int DisplayServer::keyboard_get_current_layout()
{
	ERR_FAIL_COND_V(!is_initialized(), -1);
	return driver->keyboard_get_current_layout();
}

void DisplayServer::keyboard_set_current_layout(int p_index)
{
	ERR_FAIL_COND(!is_initialized());
	driver->keyboard_set_current_layout(p_index);
}

String DisplayServer::keyboard_get_layout_language(int p_index)
{
	ERR_FAIL_COND_V(!is_initialized(), String());
	return driver->keyboard_get_layout_language(p_index);
}

String DisplayServer::keyboard_get_layout_name(int p_index)
{
	ERR_FAIL_COND_V(!is_initialized(), String());
	return driver->keyboard_get_layout_name(p_index);
}

Key DisplayServer::keyboard_get_keycode_from_physical(Key p_keycode)
{
	ERR_FAIL_COND_V(!is_initialized(), p_keycode);
	return driver->keyboard_get_keycode_from_physical(p_keycode);
}

Key DisplayServer::keyboard_get_label_from_physical(Key p_keycode)
{
	ERR_FAIL_COND_V(!is_initialized(), p_keycode);
	return driver->keyboard_get_label_from_physical(p_keycode);
}

int DisplayServer::tablet_get_driver_count()
{
	ERR_FAIL_COND_V(!is_initialized(), 0);
	return driver->tablet_get_driver_count();
}

String DisplayServer::tablet_get_driver_name(int p_driver)
{
	ERR_FAIL_COND_V(!is_initialized(), String());
	return driver->tablet_get_driver_name(p_driver);
}

String DisplayServer::tablet_get_current_driver()
{
	ERR_FAIL_COND_V(!is_initialized(), String());
	return driver->tablet_get_current_driver();
}

void DisplayServer::tablet_set_current_driver(const String& p_driver)
{
	ERR_FAIL_COND(!is_initialized());
	driver->tablet_set_current_driver(p_driver);
}

void DisplayServer::clipboard_set(const String& p_text)
{
	ERR_FAIL_COND(!is_initialized());
	driver->clipboard_set(p_text);
}

String DisplayServer::clipboard_get()
{
	ERR_FAIL_COND_V(!is_initialized(), String());
	return driver->clipboard_get();
}

Ref<Image> DisplayServer::clipboard_get_image()
{
	ERR_FAIL_COND_V(!is_initialized(), Ref<Image>());
	return driver->clipboard_get_image();
}

bool DisplayServer::clipboard_has()
{
	ERR_FAIL_COND_V(!is_initialized(), false);
	return driver->clipboard_has();
}

bool DisplayServer::clipboard_has_image()
{
	ERR_FAIL_COND_V(!is_initialized(), false);
	return driver->clipboard_has_image();
}

void DisplayServer::clipboard_set_primary(const String& p_text)
{
	ERR_FAIL_COND(!is_initialized());
	driver->clipboard_set_primary(p_text);
}

String DisplayServer::clipboard_get_primary()
{
	ERR_FAIL_COND_V(!is_initialized(), String());
	return driver->clipboard_get_primary();
}

Rect2i DisplayServer::get_display_safe_area(int p_screen)
{
	ERR_FAIL_COND_V(!is_initialized(), Rect2i());
	return driver->get_display_safe_area(p_screen);
}

int DisplayServer::get_screen_count()
{
	ERR_FAIL_COND_V(!is_initialized(), 0);
	return driver->get_screen_count();
}

int DisplayServer::get_primary_screen()
{
	ERR_FAIL_COND_V(!is_initialized(), 0);
	return driver->get_primary_screen();
}

int DisplayServer::get_keyboard_focus_screen()
{
	ERR_FAIL_COND_V(!is_initialized(), 0);
	return driver->get_keyboard_focus_screen();
}

int DisplayServer::get_screen_from_rect(const Rect2& p_rect)
{
	ERR_FAIL_COND_V(!is_initialized(), 0);
	return driver->get_screen_from_rect(p_rect);
}

Point2i DisplayServer::screen_get_position(int p_screen)
{
	ERR_FAIL_COND_V(!is_initialized(), Point2i());
	return driver->screen_get_position(p_screen);
}

Size2i DisplayServer::screen_get_size(int p_screen)
{
	ERR_FAIL_COND_V(!is_initialized(), Size2i());
	return driver->screen_get_size(p_screen);
}

Rect2i DisplayServer::screen_get_usable_rect(int p_screen)
{
	ERR_FAIL_COND_V(!is_initialized(), Rect2i());
	return driver->screen_get_usable_rect(p_screen);
}

int DisplayServer::screen_get_dpi(int p_screen)
{
	ERR_FAIL_COND_V(!is_initialized(), 0);
	return driver->screen_get_dpi(p_screen);
}

float DisplayServer::screen_get_scale(int p_screen)
{
	ERR_FAIL_COND_V(!is_initialized(), 1.0f);
	return driver->screen_get_scale(p_screen);
}

float DisplayServer::screen_get_max_scale()
{
	ERR_FAIL_COND_V(!is_initialized(), 1.0f);
	return driver->screen_get_max_scale();
}

float DisplayServer::screen_get_refresh_rate(int p_screen)
{
	ERR_FAIL_COND_V(!is_initialized(), SCREEN_REFRESH_RATE_FALLBACK);
	return driver->screen_get_refresh_rate(p_screen);
}

Color DisplayServer::screen_get_pixel(const Point2i& p_position)
{
	ERR_FAIL_COND_V(!is_initialized(), Color());
	return driver->screen_get_pixel(p_position);
}

Ref<Image> DisplayServer::screen_get_image(int p_screen)
{
	ERR_FAIL_COND_V(!is_initialized(), Ref<Image>());
	return driver->screen_get_image(p_screen);
}

Ref<Image> DisplayServer::screen_get_image_rect(const Rect2i& p_rect)
{
	ERR_FAIL_COND_V(!is_initialized(), Ref<Image>());
	return driver->screen_get_image_rect(p_rect);
}

bool DisplayServer::is_touchscreen_available()
{
	ERR_FAIL_COND_V(!is_initialized(), false);
	return driver->is_touchscreen_available();
}

void DisplayServer::screen_set_orientation(DisplayServerEnums::ScreenOrientation p_orientation, int p_screen)
{
	ERR_FAIL_COND(!is_initialized());
	driver->screen_set_orientation(p_orientation, p_screen);
}

DisplayServerEnums::ScreenOrientation DisplayServer::screen_get_orientation(int p_screen)
{
	ERR_FAIL_COND_V(!is_initialized(), DisplayServerEnums::SCREEN_LANDSCAPE);
	return driver->screen_get_orientation(p_screen);
}

void DisplayServer::screen_set_keep_on(bool p_enable)
{
	ERR_FAIL_COND(!is_initialized());
	driver->screen_set_keep_on(p_enable);
}

bool DisplayServer::screen_is_kept_on()
{
	ERR_FAIL_COND_V(!is_initialized(), false);
	return driver->screen_is_kept_on();
}

Vector<DisplayServerEnums::WindowID> DisplayServer::get_window_list()
{
	ERR_FAIL_COND_V(!is_initialized(), Vector<DisplayServerEnums::WindowID>());
	return driver->get_window_list();
}

DisplayServerEnums::WindowID DisplayServer::create_sub_window(DisplayServerEnums::WindowMode p_mode, DisplayServerEnums::VSyncMode p_vsync_mode, uint32_t p_flags, const Rect2i& p_rect, bool p_exclusive, DisplayServerEnums::WindowID p_transient_parent)
{
	ERR_FAIL_COND_V(!is_initialized(), DisplayServerEnums::INVALID_WINDOW_ID);
	return driver->create_sub_window(p_mode, p_vsync_mode, p_flags, p_rect, p_exclusive, p_transient_parent);
}

void DisplayServer::show_window(DisplayServerEnums::WindowID p_id)
{
	ERR_FAIL_COND(!is_initialized());
	driver->show_window(p_id);
}

void DisplayServer::delete_sub_window(DisplayServerEnums::WindowID p_id)
{
	ERR_FAIL_COND(!is_initialized());
	driver->delete_sub_window(p_id);
}

DisplayServerEnums::WindowID DisplayServer::window_get_active_popup()
{
	ERR_FAIL_COND_V(!is_initialized(), DisplayServerEnums::INVALID_WINDOW_ID);
	return driver->window_get_active_popup();
}

void DisplayServer::window_set_popup_safe_rect(DisplayServerEnums::WindowID p_window, const Rect2i& p_rect)
{
	ERR_FAIL_COND(!is_initialized());
	driver->window_set_popup_safe_rect(p_window, p_rect);
}

Rect2i DisplayServer::window_get_popup_safe_rect(DisplayServerEnums::WindowID p_window)
{
	ERR_FAIL_COND_V(!is_initialized(), Rect2i());
	return driver->window_get_popup_safe_rect(p_window);
}

int64_t DisplayServer::window_get_native_handle(DisplayServerEnums::HandleType p_handle_type, DisplayServerEnums::WindowID p_window)
{
	ERR_FAIL_COND_V(!is_initialized(), 0);
	return driver->window_get_native_handle(p_handle_type, p_window);
}

DisplayServerEnums::WindowID DisplayServer::get_window_at_screen_position(const Point2i& p_position)
{
	ERR_FAIL_COND_V(!is_initialized(), DisplayServerEnums::INVALID_WINDOW_ID);
	return driver->get_window_at_screen_position(p_position);
}

void DisplayServer::window_set_title(const String& p_title, DisplayServerEnums::WindowID p_window)
{
	ERR_FAIL_COND(!is_initialized());
	driver->window_set_title(p_title, p_window);
}

Size2i DisplayServer::window_get_title_size(const String& p_title, DisplayServerEnums::WindowID p_window)
{
	ERR_FAIL_COND_V(!is_initialized(), Size2i());
	return driver->window_get_title_size(p_title, p_window);
}

void DisplayServer::window_set_mouse_passthrough(const Vector<Vector2>& p_region, DisplayServerEnums::WindowID p_window)
{
	ERR_FAIL_COND(!is_initialized());
	driver->window_set_mouse_passthrough(p_region, p_window);
}

int DisplayServer::window_get_current_screen(DisplayServerEnums::WindowID p_window)
{
	ERR_FAIL_COND_V(!is_initialized(), 0);
	return driver->window_get_current_screen(p_window);
}

void DisplayServer::window_set_current_screen(int p_screen, DisplayServerEnums::WindowID p_window)
{
	ERR_FAIL_COND(!is_initialized());
	driver->window_set_current_screen(p_screen, p_window);
}

Point2i DisplayServer::window_get_position(DisplayServerEnums::WindowID p_window)
{
	ERR_FAIL_COND_V(!is_initialized(), Point2i());
	return driver->window_get_position(p_window);
}

Point2i DisplayServer::window_get_position_with_decorations(DisplayServerEnums::WindowID p_window)
{
	ERR_FAIL_COND_V(!is_initialized(), Point2i());
	return driver->window_get_position_with_decorations(p_window);
}

void DisplayServer::window_set_position(const Point2i& p_position, DisplayServerEnums::WindowID p_window)
{
	ERR_FAIL_COND(!is_initialized());
	driver->window_set_position(p_position, p_window);
}

void DisplayServer::window_set_transient(DisplayServerEnums::WindowID p_window, DisplayServerEnums::WindowID p_parent)
{
	ERR_FAIL_COND(!is_initialized());
	driver->window_set_transient(p_window, p_parent);
}

void DisplayServer::window_set_exclusive(DisplayServerEnums::WindowID p_window, bool p_exclusive)
{
	ERR_FAIL_COND(!is_initialized());
	driver->window_set_exclusive(p_window, p_exclusive);
}

void DisplayServer::window_set_max_size(const Size2i p_size, DisplayServerEnums::WindowID p_window)
{
	ERR_FAIL_COND(!is_initialized());
	driver->window_set_max_size(p_size, p_window);
}

Size2i DisplayServer::window_get_max_size(DisplayServerEnums::WindowID p_window)
{
	ERR_FAIL_COND_V(!is_initialized(), Size2i());
	return driver->window_get_max_size(p_window);
}

void DisplayServer::window_set_min_size(const Size2i p_size, DisplayServerEnums::WindowID p_window)
{
	ERR_FAIL_COND(!is_initialized());
	driver->window_set_min_size(p_size, p_window);
}

Size2i DisplayServer::window_get_min_size(DisplayServerEnums::WindowID p_window)
{
	ERR_FAIL_COND_V(!is_initialized(), Size2i());
	return driver->window_get_min_size(p_window);
}

void DisplayServer::window_set_size(const Size2i p_size, DisplayServerEnums::WindowID p_window)
{
	ERR_FAIL_COND(!is_initialized());
	driver->window_set_size(p_size, p_window);
}

Size2i DisplayServer::window_get_size(DisplayServerEnums::WindowID p_window)
{
	ERR_FAIL_COND_V(!is_initialized(), Size2i());
	return driver->window_get_size(p_window);
}

Size2i DisplayServer::window_get_size_with_decorations(DisplayServerEnums::WindowID p_window)
{
	ERR_FAIL_COND_V(!is_initialized(), Size2i());
	return driver->window_get_size_with_decorations(p_window);
}

float DisplayServer::window_get_scale(DisplayServerEnums::WindowID p_window)
{
	ERR_FAIL_COND_V(!is_initialized(), 1.0f);
	return driver->window_get_scale(p_window);
}

void DisplayServer::window_set_mode(DisplayServerEnums::WindowMode p_mode, DisplayServerEnums::WindowID p_window)
{
	ERR_FAIL_COND(!is_initialized());
	driver->window_set_mode(p_mode, p_window);
}

DisplayServerEnums::WindowMode DisplayServer::window_get_mode(DisplayServerEnums::WindowID p_window)
{
	ERR_FAIL_COND_V(!is_initialized(), DisplayServerEnums::WINDOW_MODE_WINDOWED);
	return driver->window_get_mode(p_window);
}

void DisplayServer::window_set_vsync_mode(DisplayServerEnums::VSyncMode p_vsync_mode, DisplayServerEnums::WindowID p_window)
{
	ERR_FAIL_COND(!is_initialized());
	driver->window_set_vsync_mode(p_vsync_mode, p_window);
}

DisplayServerEnums::VSyncMode DisplayServer::window_get_vsync_mode(DisplayServerEnums::WindowID p_window)
{
	ERR_FAIL_COND_V(!is_initialized(), DisplayServerEnums::VSyncMode::VSYNC_ENABLED);
	return driver->window_get_vsync_mode(p_window);
}

bool DisplayServer::window_is_hdr_output_supported(DisplayServerEnums::WindowID p_window)
{
	ERR_FAIL_COND_V(!is_initialized(), false);
	return driver->window_is_hdr_output_supported(p_window);
}

void DisplayServer::window_request_hdr_output(const bool p_enable, DisplayServerEnums::WindowID p_window)
{
	ERR_FAIL_COND(!is_initialized());
	driver->window_request_hdr_output(p_enable, p_window);
}

bool DisplayServer::window_is_hdr_output_requested(DisplayServerEnums::WindowID p_window)
{
	ERR_FAIL_COND_V(!is_initialized(), false);
	return driver->window_is_hdr_output_requested(p_window);
}

bool DisplayServer::window_is_hdr_output_enabled(DisplayServerEnums::WindowID p_window)
{
	ERR_FAIL_COND_V(!is_initialized(), false);
	return driver->window_is_hdr_output_enabled(p_window);
}

void DisplayServer::window_set_hdr_output_reference_luminance(const float p_reference_luminance, DisplayServerEnums::WindowID p_window)
{
	ERR_FAIL_COND(!is_initialized());
	driver->window_set_hdr_output_reference_luminance(p_reference_luminance, p_window);
}

float DisplayServer::window_get_hdr_output_reference_luminance(DisplayServerEnums::WindowID p_window)
{
	ERR_FAIL_COND_V(!is_initialized(), -1.0f);
	return driver->window_get_hdr_output_reference_luminance(p_window);
}

float DisplayServer::window_get_hdr_output_current_reference_luminance(DisplayServerEnums::WindowID p_window)
{
	ERR_FAIL_COND_V(!is_initialized(), 0.0f);
	return driver->window_get_hdr_output_current_reference_luminance(p_window);
}

void DisplayServer::window_set_hdr_output_max_luminance(const float p_max_luminance, DisplayServerEnums::WindowID p_window)
{
	ERR_FAIL_COND(!is_initialized());
	driver->window_set_hdr_output_max_luminance(p_max_luminance, p_window);
}

float DisplayServer::window_get_hdr_output_max_luminance(DisplayServerEnums::WindowID p_window)
{
	ERR_FAIL_COND_V(!is_initialized(), -1.0f);
	return driver->window_get_hdr_output_max_luminance(p_window);
}

float DisplayServer::window_get_hdr_output_current_max_luminance(DisplayServerEnums::WindowID p_window)
{
	ERR_FAIL_COND_V(!is_initialized(), 0.0f);
	return driver->window_get_hdr_output_current_max_luminance(p_window);
}

void DisplayServer::window_set_icon(const Ref<Image>& p_icon, DisplayServerEnums::WindowID p_window)
{
	ERR_FAIL_COND(!is_initialized());
	driver->window_set_icon(p_icon, p_window);
}

float DisplayServer::window_get_output_max_linear_value(DisplayServerEnums::WindowID p_window)
{
	ERR_FAIL_COND_V(!is_initialized(), 1.0f);
	return driver->window_get_output_max_linear_value(p_window);
}

bool DisplayServer::window_is_maximize_allowed(DisplayServerEnums::WindowID p_window)
{
	ERR_FAIL_COND_V(!is_initialized(), false);
	return driver->window_is_maximize_allowed(p_window);
}

void DisplayServer::window_set_flag(DisplayServerEnums::WindowFlags p_flag, bool p_enabled, DisplayServerEnums::WindowID p_window)
{
	ERR_FAIL_COND(!is_initialized());
	driver->window_set_flag(p_flag, p_enabled, p_window);
}

bool DisplayServer::window_get_flag(DisplayServerEnums::WindowFlags p_flag, DisplayServerEnums::WindowID p_window)
{
	ERR_FAIL_COND_V(!is_initialized(), false);
	return driver->window_get_flag(p_flag, p_window);
}

void DisplayServer::window_request_attention(DisplayServerEnums::WindowID p_window)
{
	ERR_FAIL_COND(!is_initialized());
	driver->window_request_attention(p_window);
}

void DisplayServer::window_set_taskbar_progress_value(float p_value, DisplayServerEnums::WindowID p_window)
{
	ERR_FAIL_COND(!is_initialized());
	driver->window_set_taskbar_progress_value(p_value, p_window);
}

void DisplayServer::window_set_taskbar_progress_state(DisplayServerEnums::ProgressState p_state, DisplayServerEnums::WindowID p_window)
{
	ERR_FAIL_COND(!is_initialized());
	driver->window_set_taskbar_progress_state(p_state, p_window);
}

void DisplayServer::window_move_to_foreground(DisplayServerEnums::WindowID p_window)
{
	ERR_FAIL_COND(!is_initialized());
	driver->window_move_to_foreground(p_window);
}

bool DisplayServer::window_is_focused(DisplayServerEnums::WindowID p_window)
{
	ERR_FAIL_COND_V(!is_initialized(), false);
	return driver->window_is_focused(p_window);
}

DisplayServerEnums::WindowID DisplayServer::get_focused_window()
{
	ERR_FAIL_COND_V(!is_initialized(), DisplayServerEnums::INVALID_WINDOW_ID);
	return driver->get_focused_window();
}

void DisplayServer::window_set_window_buttons_offset(const Vector2i& p_offset, DisplayServerEnums::WindowID p_window)
{
	ERR_FAIL_COND(!is_initialized());
	driver->window_set_window_buttons_offset(p_offset, p_window);
}

Vector3i DisplayServer::window_get_safe_title_margins(DisplayServerEnums::WindowID p_window)
{
	ERR_FAIL_COND_V(!is_initialized(), Vector3i());
	return driver->window_get_safe_title_margins(p_window);
}

bool DisplayServer::window_can_draw(DisplayServerEnums::WindowID p_window)
{
	ERR_FAIL_COND_V(!is_initialized(), false);
	return driver->window_can_draw(p_window);
}

bool DisplayServer::can_any_window_draw()
{
	ERR_FAIL_COND_V(!is_initialized(), false);
	return driver->can_any_window_draw();
}

void DisplayServer::window_set_ime_active(const bool p_active, DisplayServerEnums::WindowID p_window)
{
	ERR_FAIL_COND(!is_initialized());
	driver->window_set_ime_active(p_active, p_window);
}

void DisplayServer::window_set_ime_position(const Point2i& p_pos, DisplayServerEnums::WindowID p_window)
{
	ERR_FAIL_COND(!is_initialized());
	driver->window_set_ime_position(p_pos, p_window);
}

bool DisplayServer::window_maximize_on_title_dbl_click()
{
	ERR_FAIL_COND_V(!is_initialized(), false);
	return driver->window_maximize_on_title_dbl_click();
}

bool DisplayServer::window_minimize_on_title_dbl_click()
{
	ERR_FAIL_COND_V(!is_initialized(), false);
	return driver->window_minimize_on_title_dbl_click();
}

void DisplayServer::window_start_drag(DisplayServerEnums::WindowID p_window)
{
	ERR_FAIL_COND(!is_initialized());
	driver->window_start_drag(p_window);
}

void DisplayServer::window_set_color(const Color& p_color)
{
	ERR_FAIL_COND(!is_initialized());
	driver->window_set_color(p_color);
}

void DisplayServer::window_start_resize(DisplayServerEnums::WindowResizeEdge p_edge, DisplayServerEnums::WindowID p_window)
{
	ERR_FAIL_COND(!is_initialized());
	driver->window_start_resize(p_edge, p_window);
}

void DisplayServer::gl_window_make_current(DisplayServerEnums::WindowID p_window_id)
{
	ERR_FAIL_COND(!is_initialized());
	driver->gl_window_make_current(p_window_id);
}

bool DisplayServer::is_window_transparency_available()
{
	ERR_FAIL_COND_V(!is_initialized(), false);
	return driver->is_window_transparency_available();
}

void DisplayServer::enable_for_stealing_focus(ProcessID pid)
{
	ERR_FAIL_COND(!is_initialized());
	driver->enable_for_stealing_focus(pid);
}

Error DisplayServer::embed_process(DisplayServerEnums::WindowID p_window, ProcessID p_pid, const Rect2i& p_rect, bool p_visible, bool p_grab_focus)
{
	ERR_FAIL_COND_V(!is_initialized(), ERR_UNAVAILABLE);
	return driver->embed_process(p_window, p_pid, p_rect, p_visible, p_grab_focus);
}

Error DisplayServer::request_close_embedded_process(ProcessID p_pid)
{
	ERR_FAIL_COND_V(!is_initialized(), ERR_UNAVAILABLE);
	return driver->request_close_embedded_process(p_pid);
}

Error DisplayServer::remove_embedded_process(ProcessID p_pid)
{
	ERR_FAIL_COND_V(!is_initialized(), ERR_UNAVAILABLE);
	return driver->remove_embedded_process(p_pid);
}

ProcessID DisplayServer::get_focused_process_id()
{
	ERR_FAIL_COND_V(!is_initialized(), 0);
	return driver->get_focused_process_id();
}

bool DisplayServer::get_swap_cancel_ok()
{
	ERR_FAIL_COND_V(!is_initialized(), false);
	return driver->get_swap_cancel_ok();
}

void DisplayServer::show_emoji_and_symbol_picker()
{
	ERR_FAIL_COND(!is_initialized());
	driver->show_emoji_and_symbol_picker();
}

void DisplayServer::status_indicator_set_icon(DisplayServerEnums::IndicatorID p_id, const Ref<Texture2D>& p_icon)
{
	ERR_FAIL_COND(!is_initialized());
	driver->status_indicator_set_icon(p_id, p_icon);
}

void DisplayServer::status_indicator_set_tooltip(DisplayServerEnums::IndicatorID p_id, const String& p_tooltip)
{
	ERR_FAIL_COND(!is_initialized());
	driver->status_indicator_set_tooltip(p_id, p_tooltip);
}

void DisplayServer::status_indicator_set_menu(DisplayServerEnums::IndicatorID p_id, const RID& p_menu_rid)
{
	ERR_FAIL_COND(!is_initialized());
	driver->status_indicator_set_menu(p_id, p_menu_rid);
}

Rect2 DisplayServer::status_indicator_get_rect(DisplayServerEnums::IndicatorID p_id)
{
	ERR_FAIL_COND_V(!is_initialized(), Rect2());
	return driver->status_indicator_get_rect(p_id);
}

void DisplayServer::delete_status_indicator(DisplayServerEnums::IndicatorID p_id)
{
	ERR_FAIL_COND(!is_initialized());
	driver->delete_status_indicator(p_id);
}

bool DisplayServer::is_in_pip_mode(DisplayServerEnums::WindowID p_window)
{
	ERR_FAIL_COND_V(!is_initialized(), false);
	return driver->is_in_pip_mode(p_window);
}

void DisplayServer::pip_mode_enter(DisplayServerEnums::WindowID p_window)
{
	ERR_FAIL_COND(!is_initialized());
	driver->pip_mode_enter(p_window);
}

void DisplayServer::pip_mode_set_aspect_ratio(int p_numerator, int p_denominator, DisplayServerEnums::WindowID p_window)
{
	ERR_FAIL_COND(!is_initialized());
	driver->pip_mode_set_aspect_ratio(p_numerator, p_denominator, p_window);
}

void DisplayServer::pip_mode_set_auto_enter_on_background(bool p_auto_enter_on_background, DisplayServerEnums::WindowID p_window)
{
	ERR_FAIL_COND(!is_initialized());
	driver->pip_mode_set_auto_enter_on_background(p_auto_enter_on_background, p_window);
}

int DisplayServer::accessibility_should_increase_contrast()
{
	ERR_FAIL_COND_V(!is_initialized(), -1);
	return driver->accessibility_should_increase_contrast();
}

int DisplayServer::accessibility_should_reduce_animation()
{
	ERR_FAIL_COND_V(!is_initialized(), -1);
	return driver->accessibility_should_reduce_animation();
}

int DisplayServer::accessibility_should_reduce_transparency()
{
	ERR_FAIL_COND_V(!is_initialized(), -1);
	return driver->accessibility_should_reduce_transparency();
}

int DisplayServer::accessibility_screen_reader_active()
{
	ERR_FAIL_COND_V(!is_initialized(), -1);
	return driver->accessibility_screen_reader_active();
}

#ifndef DISABLE_DEPRECATED
RID DisplayServer::accessibility_create_element(DisplayServerEnums::WindowID p_window_id, DisplayServerEnums::AccessibilityRole p_role)
{
	ERR_FAIL_COND_V(!is_initialized(), RID());
	return driver->accessibility_create_element(p_window_id, p_role);
}

RID DisplayServer::accessibility_create_sub_element(const RID& p_parent_rid, DisplayServerEnums::AccessibilityRole p_role, int p_insert_pos)
{
	ERR_FAIL_COND_V(!is_initialized(), RID());
	return driver->accessibility_create_sub_element(p_parent_rid, p_role, p_insert_pos);
}

RID DisplayServer::accessibility_create_sub_text_edit_elements(const RID& p_parent_rid, const RID& p_shaped_text, float p_min_height, int p_insert_pos, bool p_is_last_line)
{
	ERR_FAIL_COND_V(!is_initialized(), RID());
	return driver->accessibility_create_sub_text_edit_elements(p_parent_rid, p_shaped_text, p_min_height, p_insert_pos, p_is_last_line);
}

bool DisplayServer::accessibility_has_element(const RID& p_id)
{
	ERR_FAIL_COND_V(!is_initialized(), false);
	return driver->accessibility_has_element(p_id);
}

void DisplayServer::accessibility_free_element(const RID& p_id)
{
	ERR_FAIL_COND(!is_initialized());
	driver->accessibility_free_element(p_id);
}

void DisplayServer::accessibility_update_set_focus(const RID& p_id)
{
	ERR_FAIL_COND(!is_initialized());
	driver->accessibility_update_set_focus(p_id);
}

RID DisplayServer::accessibility_get_window_root(DisplayServerEnums::WindowID p_window_id)
{
	ERR_FAIL_COND_V(!is_initialized(), RID());
	return driver->accessibility_get_window_root(p_window_id);
}

void DisplayServer::accessibility_set_window_rect(DisplayServerEnums::WindowID p_window_id, const Rect2& p_rect_out, const Rect2& p_rect_in)
{
	ERR_FAIL_COND(!is_initialized());
	driver->accessibility_set_window_rect(p_window_id, p_rect_out, p_rect_in);
}

void DisplayServer::accessibility_set_window_focused(DisplayServerEnums::WindowID p_window_id, bool p_focused)
{
	ERR_FAIL_COND(!is_initialized());
	driver->accessibility_set_window_focused(p_window_id, p_focused);
}

void DisplayServer::accessibility_window_activation_completed(DisplayServerEnums::WindowID p_window_id)
{
	ERR_FAIL_COND(!is_initialized());
	driver->accessibility_window_activation_completed(p_window_id);
}

void DisplayServer::accessibility_window_deactivation_completed(DisplayServerEnums::WindowID p_window_id)
{
	ERR_FAIL_COND(!is_initialized());
	driver->accessibility_window_deactivation_completed(p_window_id);
}

void DisplayServer::accessibility_update_set_role(const RID& p_id, DisplayServerEnums::AccessibilityRole p_role)
{
	ERR_FAIL_COND(!is_initialized());
	driver->accessibility_update_set_role(p_id, p_role);
}

void DisplayServer::accessibility_update_set_name(const RID& p_id, const String& p_name)
{
	ERR_FAIL_COND(!is_initialized());
	driver->accessibility_update_set_name(p_id, p_name);
}

void DisplayServer::accessibility_update_set_extra_info(const RID& p_id, const String& p_name_extra_info)
{
	ERR_FAIL_COND(!is_initialized());
	driver->accessibility_update_set_extra_info(p_id, p_name_extra_info);
}

void DisplayServer::accessibility_update_set_description(const RID& p_id, const String& p_description)
{
	ERR_FAIL_COND(!is_initialized());
	driver->accessibility_update_set_description(p_id, p_description);
}

void DisplayServer::accessibility_update_set_value(const RID& p_id, const String& p_value)
{
	ERR_FAIL_COND(!is_initialized());
	driver->accessibility_update_set_value(p_id, p_value);
}

void DisplayServer::accessibility_update_set_tooltip(const RID& p_id, const String& p_tooltip)
{
	ERR_FAIL_COND(!is_initialized());
	driver->accessibility_update_set_tooltip(p_id, p_tooltip);
}

void DisplayServer::accessibility_update_set_bounds(const RID& p_id, const Rect2& p_rect)
{
	ERR_FAIL_COND(!is_initialized());
	driver->accessibility_update_set_bounds(p_id, p_rect);
}

void DisplayServer::accessibility_update_set_transform(const RID& p_id, const Transform2D& p_transform)
{
	ERR_FAIL_COND(!is_initialized());
	driver->accessibility_update_set_transform(p_id, p_transform);
}

void DisplayServer::accessibility_update_add_child(const RID& p_id, const RID& p_child_id)
{
	ERR_FAIL_COND(!is_initialized());
	driver->accessibility_update_add_child(p_id, p_child_id);
}

void DisplayServer::accessibility_update_add_related_controls(const RID& p_id, const RID& p_related_id)
{
	ERR_FAIL_COND(!is_initialized());
	driver->accessibility_update_add_related_controls(p_id, p_related_id);
}

void DisplayServer::accessibility_update_add_related_details(const RID& p_id, const RID& p_related_id)
{
	ERR_FAIL_COND(!is_initialized());
	driver->accessibility_update_add_related_details(p_id, p_related_id);
}

void DisplayServer::accessibility_update_add_related_described_by(const RID& p_id, const RID& p_related_id)
{
	ERR_FAIL_COND(!is_initialized());
	driver->accessibility_update_add_related_described_by(p_id, p_related_id);
}

void DisplayServer::accessibility_update_add_related_flow_to(const RID& p_id, const RID& p_related_id)
{
	ERR_FAIL_COND(!is_initialized());
	driver->accessibility_update_add_related_flow_to(p_id, p_related_id);
}

void DisplayServer::accessibility_update_add_related_labeled_by(const RID& p_id, const RID& p_related_id)
{
	ERR_FAIL_COND(!is_initialized());
	driver->accessibility_update_add_related_labeled_by(p_id, p_related_id);
}

void DisplayServer::accessibility_update_add_related_radio_group(const RID& p_id, const RID& p_related_id)
{
	ERR_FAIL_COND(!is_initialized());
	driver->accessibility_update_add_related_radio_group(p_id, p_related_id);
}

void DisplayServer::accessibility_update_set_active_descendant(const RID& p_id, const RID& p_other_id)
{
	ERR_FAIL_COND(!is_initialized());
	driver->accessibility_update_set_active_descendant(p_id, p_other_id);
}

void DisplayServer::accessibility_update_set_next_on_line(const RID& p_id, const RID& p_other_id)
{
	ERR_FAIL_COND(!is_initialized());
	driver->accessibility_update_set_next_on_line(p_id, p_other_id);
}

void DisplayServer::accessibility_update_set_previous_on_line(const RID& p_id, const RID& p_other_id)
{
	ERR_FAIL_COND(!is_initialized());
	driver->accessibility_update_set_previous_on_line(p_id, p_other_id);
}

void DisplayServer::accessibility_update_set_member_of(const RID& p_id, const RID& p_group_id)
{
	ERR_FAIL_COND(!is_initialized());
	driver->accessibility_update_set_member_of(p_id, p_group_id);
}

void DisplayServer::accessibility_update_set_in_page_link_target(const RID& p_id, const RID& p_other_id)
{
	ERR_FAIL_COND(!is_initialized());
	driver->accessibility_update_set_in_page_link_target(p_id, p_other_id);
}

void DisplayServer::accessibility_update_set_error_message(const RID& p_id, const RID& p_other_id)
{
	ERR_FAIL_COND(!is_initialized());
	driver->accessibility_update_set_error_message(p_id, p_other_id);
}

void DisplayServer::accessibility_update_set_live(const RID& p_id, DisplayServerEnums::AccessibilityLiveMode p_live)
{
	ERR_FAIL_COND(!is_initialized());
	driver->accessibility_update_set_live(p_id, p_live);
}

void DisplayServer::accessibility_update_add_custom_action(const RID& p_id, int p_action_id, const String& p_action_description)
{
	ERR_FAIL_COND(!is_initialized());
	driver->accessibility_update_add_custom_action(p_id, p_action_id, p_action_description);
}

void DisplayServer::accessibility_update_set_table_row_count(const RID& p_id, int p_count)
{
	ERR_FAIL_COND(!is_initialized());
	driver->accessibility_update_set_table_row_count(p_id, p_count);
}

void DisplayServer::accessibility_update_set_table_column_count(const RID& p_id, int p_count)
{
	ERR_FAIL_COND(!is_initialized());
	driver->accessibility_update_set_table_column_count(p_id, p_count);
}

void DisplayServer::accessibility_update_set_table_row_index(const RID& p_id, int p_index)
{
	ERR_FAIL_COND(!is_initialized());
	driver->accessibility_update_set_table_row_index(p_id, p_index);
}

void DisplayServer::accessibility_update_set_table_column_index(const RID& p_id, int p_index)
{
	ERR_FAIL_COND(!is_initialized());
	driver->accessibility_update_set_table_column_index(p_id, p_index);
}

void DisplayServer::accessibility_update_set_table_cell_position(const RID& p_id, int p_row_index, int p_column_index)
{
	ERR_FAIL_COND(!is_initialized());
	driver->accessibility_update_set_table_cell_position(p_id, p_row_index, p_column_index);
}

void DisplayServer::accessibility_update_set_table_cell_span(const RID& p_id, int p_row_span, int p_column_span)
{
	ERR_FAIL_COND(!is_initialized());
	driver->accessibility_update_set_table_cell_span(p_id, p_row_span, p_column_span);
}

void DisplayServer::accessibility_update_set_list_item_count(const RID& p_id, int p_size)
{
	ERR_FAIL_COND(!is_initialized());
	driver->accessibility_update_set_list_item_count(p_id, p_size);
}

void DisplayServer::accessibility_update_set_list_item_index(const RID& p_id, int p_index)
{
	ERR_FAIL_COND(!is_initialized());
	driver->accessibility_update_set_list_item_index(p_id, p_index);
}

void DisplayServer::accessibility_update_set_list_item_level(const RID& p_id, int p_level)
{
	ERR_FAIL_COND(!is_initialized());
	driver->accessibility_update_set_list_item_level(p_id, p_level);
}

void DisplayServer::accessibility_update_set_list_item_selected(const RID& p_id, bool p_selected)
{
	ERR_FAIL_COND(!is_initialized());
	driver->accessibility_update_set_list_item_selected(p_id, p_selected);
}

void DisplayServer::accessibility_update_set_list_item_expanded(const RID& p_id, bool p_expanded)
{
	ERR_FAIL_COND(!is_initialized());
	driver->accessibility_update_set_list_item_expanded(p_id, p_expanded);
}

void DisplayServer::accessibility_update_set_popup_type(const RID& p_id, DisplayServerEnums::AccessibilityPopupType p_popup)
{
	ERR_FAIL_COND(!is_initialized());
	driver->accessibility_update_set_popup_type(p_id, p_popup);
}

void DisplayServer::accessibility_update_set_checked(const RID& p_id, bool p_checekd)
{
	ERR_FAIL_COND(!is_initialized());
	driver->accessibility_update_set_checked(p_id, p_checekd);
}

void DisplayServer::accessibility_update_set_num_value(const RID& p_id, double p_position)
{
	ERR_FAIL_COND(!is_initialized());
	driver->accessibility_update_set_num_value(p_id, p_position);
}

void DisplayServer::accessibility_update_set_num_range(const RID& p_id, double p_min, double p_max)
{
	ERR_FAIL_COND(!is_initialized());
	driver->accessibility_update_set_num_range(p_id, p_min, p_max);
}

void DisplayServer::accessibility_update_set_num_step(const RID& p_id, double p_step)
{
	ERR_FAIL_COND(!is_initialized());
	driver->accessibility_update_set_num_step(p_id, p_step);
}

void DisplayServer::accessibility_update_set_num_jump(const RID& p_id, double p_jump)
{
	ERR_FAIL_COND(!is_initialized());
	driver->accessibility_update_set_num_jump(p_id, p_jump);
}

void DisplayServer::accessibility_update_set_scroll_x(const RID& p_id, double p_position)
{
	ERR_FAIL_COND(!is_initialized());
	driver->accessibility_update_set_scroll_x(p_id, p_position);
}

void DisplayServer::accessibility_update_set_scroll_x_range(const RID& p_id, double p_min, double p_max)
{
	ERR_FAIL_COND(!is_initialized());
	driver->accessibility_update_set_scroll_x_range(p_id, p_min, p_max);
}

void DisplayServer::accessibility_update_set_scroll_y(const RID& p_id, double p_position)
{
	ERR_FAIL_COND(!is_initialized());
	driver->accessibility_update_set_scroll_y(p_id, p_position);
}

void DisplayServer::accessibility_update_set_scroll_y_range(const RID& p_id, double p_min, double p_max)
{
	ERR_FAIL_COND(!is_initialized());
	driver->accessibility_update_set_scroll_y_range(p_id, p_min, p_max);
}

void DisplayServer::accessibility_update_set_text_decorations(const RID& p_id, bool p_underline, bool p_strikethrough, bool p_overline)
{
	ERR_FAIL_COND(!is_initialized());
	driver->accessibility_update_set_text_decorations(p_id, p_underline, p_strikethrough, p_overline);
}

void DisplayServer::accessibility_update_set_text_align(const RID& p_id, HorizontalAlignment p_align)
{
	ERR_FAIL_COND(!is_initialized());
	driver->accessibility_update_set_text_align(p_id, p_align);
}

void DisplayServer::accessibility_update_set_text_selection(const RID& p_id, const RID& p_text_start_id, int p_start_char, const RID& p_text_end_id, int p_end_char)
{
	ERR_FAIL_COND(!is_initialized());
	driver->accessibility_update_set_text_selection(p_id, p_text_start_id, p_start_char, p_text_end_id, p_end_char);
}

void DisplayServer::accessibility_update_set_flag(const RID& p_id, DisplayServerEnums::AccessibilityFlags p_flag, bool p_value)
{
	ERR_FAIL_COND(!is_initialized());
	driver->accessibility_update_set_flag(p_id, p_flag, p_value);
}

void DisplayServer::accessibility_update_set_classname(const RID& p_id, const String& p_classname)
{
	ERR_FAIL_COND(!is_initialized());
	driver->accessibility_update_set_classname(p_id, p_classname);
}

void DisplayServer::accessibility_update_set_placeholder(const RID& p_id, const String& p_placeholder)
{
	ERR_FAIL_COND(!is_initialized());
	driver->accessibility_update_set_placeholder(p_id, p_placeholder);
}

void DisplayServer::accessibility_update_set_language(const RID& p_id, const String& p_language)
{
	ERR_FAIL_COND(!is_initialized());
	driver->accessibility_update_set_language(p_id, p_language);
}

void DisplayServer::accessibility_update_set_text_orientation(const RID& p_id, bool p_vertical)
{
	ERR_FAIL_COND(!is_initialized());
	driver->accessibility_update_set_text_orientation(p_id, p_vertical);
}

void DisplayServer::accessibility_update_set_list_orientation(const RID& p_id, bool p_vertical)
{
	ERR_FAIL_COND(!is_initialized());
	driver->accessibility_update_set_list_orientation(p_id, p_vertical);
}

void DisplayServer::accessibility_update_set_shortcut(const RID& p_id, const String& p_shortcut)
{
	ERR_FAIL_COND(!is_initialized());
	driver->accessibility_update_set_shortcut(p_id, p_shortcut);
}

void DisplayServer::accessibility_update_set_url(const RID& p_id, const String& p_url)
{
	ERR_FAIL_COND(!is_initialized());
	driver->accessibility_update_set_url(p_id, p_url);
}

void DisplayServer::accessibility_update_set_role_description(const RID& p_id, const String& p_description)
{
	ERR_FAIL_COND(!is_initialized());
	driver->accessibility_update_set_role_description(p_id, p_description);
}

void DisplayServer::accessibility_update_set_state_description(const RID& p_id, const String& p_description)
{
	ERR_FAIL_COND(!is_initialized());
	driver->accessibility_update_set_state_description(p_id, p_description);
}

void DisplayServer::accessibility_update_set_color_value(const RID& p_id, const Color& p_color)
{
	ERR_FAIL_COND(!is_initialized());
	driver->accessibility_update_set_color_value(p_id, p_color);
}

void DisplayServer::accessibility_update_set_background_color(const RID& p_id, const Color& p_color)
{
	ERR_FAIL_COND(!is_initialized());
	driver->accessibility_update_set_background_color(p_id, p_color);
}

void DisplayServer::accessibility_update_set_foreground_color(const RID& p_id, const Color& p_color)
{
	ERR_FAIL_COND(!is_initialized());
	driver->accessibility_update_set_foreground_color(p_id, p_color);
}
#endif // DISABLE_DEPRECATED

#include "servers/display/display_server.h"
#include "servers/display/display_server.h"

AccessibilityServerDriver::AccessibilityServerDriver()
{
	AccessibilityServer::_bind_driver(this);
}

AccessibilityServerDriver::~AccessibilityServerDriver()
{
	AccessibilityServer::_unbind_driver(this);
}

void AccessibilityServer::_bind_driver(AccessibilityServerDriver* p_driver)
{
	driver = p_driver;
}

void AccessibilityServer::_unbind_driver(AccessibilityServerDriver* p_driver)
{
	if (driver == p_driver) {
		driver = nullptr;
	}
}

AccessibilityServerDriver* AccessibilityServer::create(int p_index, Error& r_error)
{
	ERR_FAIL_INDEX_V(p_index, server_create_count, nullptr);
	if (driver) {
		memdelete(driver);
		driver = nullptr;
	}
	AccessibilityServerDriver* drv = server_create_functions[p_index].second(r_error);
	if (r_error != OK) {
		if (drv) {
			memdelete(drv);
		}
		return nullptr;
	}
	if (drv) {
		_bind_driver(drv);
	}
	return drv;
}

void AccessibilityServer::finalize()
{
	if (driver) {
		memdelete(driver);
		driver = nullptr;
	}
}

void AccessibilityServer::register_create_function(const char* p_name, CreateFunction p_function)
{
	ERR_FAIL_COND(server_create_count == MAX_SERVERS);
	// Dummy server is always last
	server_create_functions[server_create_count] = server_create_functions[server_create_count - 1];
	server_create_functions[server_create_count - 1].first = p_name;
	server_create_functions[server_create_count - 1].second = p_function;
	server_create_count++;
}

int AccessibilityServer::get_create_function_count() { return server_create_count; }

const char* AccessibilityServer::get_create_function_name(int p_index)
{
	ERR_FAIL_INDEX_V(p_index, server_create_count, nullptr);
	return server_create_functions[p_index].first;
}

bool AccessibilityServer::is_supported()
{
	return is_initialized() ? driver->is_supported() : false;
}

bool AccessibilityServer::window_create(DisplayServerEnums::WindowID p_window_id, void* p_handle)
{
	return is_initialized() ? driver->window_create(p_window_id, p_handle) : true;
}

void AccessibilityServer::window_destroy(DisplayServerEnums::WindowID p_window_id)
{
	if (is_initialized()) {
		driver->window_destroy(p_window_id);
	}
}

RID AccessibilityServer::create_element(
	DisplayServerEnums::WindowID p_window_id, AccessibilityServerEnums::AccessibilityRole p_role)
{
	return is_initialized() ? driver->create_element(p_window_id, p_role) : RID();
}

RID AccessibilityServer::create_sub_element(const RID& p_parent_rid,
	AccessibilityServerEnums::AccessibilityRole p_role, int p_insert_pos)
{
	return is_initialized() ? driver->create_sub_element(p_parent_rid, p_role, p_insert_pos)
							: RID();
}

RID AccessibilityServer::create_sub_text_edit_elements(const RID& p_parent_rid,
	const RID& p_shaped_text, float p_min_height, int p_insert_pos, bool p_is_last_line)
{
	return is_initialized() ? driver->create_sub_text_edit_elements(
								  p_parent_rid, p_shaped_text, p_min_height, p_insert_pos,
								  p_is_last_line)
							: RID();
}

bool AccessibilityServer::has_element(const RID& p_id)
{
	return is_initialized() ? driver->has_element(p_id) : false;
}

void AccessibilityServer::free_element(const RID& p_id)
{
	if (is_initialized()) {
		driver->free_element(p_id);
	}
}

RID AccessibilityServer::get_window_root(DisplayServerEnums::WindowID p_window_id)
{
	return is_initialized() ? driver->get_window_root(p_window_id) : RID();
}

void AccessibilityServer::update_set_focus(const RID& p_id)
{
	if (is_initialized()) {
		driver->update_set_focus(p_id);
	}
}

void AccessibilityServer::set_window_rect(
	DisplayServerEnums::WindowID p_window_id, const Rect2& p_rect_out, const Rect2& p_rect_in)
{
	if (is_initialized()) {
		driver->set_window_rect(p_window_id, p_rect_out, p_rect_in);
	}
}

void AccessibilityServer::set_window_focused(
	DisplayServerEnums::WindowID p_window_id, bool p_focused)
{
	if (is_initialized()) {
		driver->set_window_focused(p_window_id, p_focused);
	}
}

void AccessibilityServer::window_activation_completed(DisplayServerEnums::WindowID p_window_id)
{
	if (is_initialized()) {
		driver->window_activation_completed(p_window_id);
	}
}

void AccessibilityServer::window_deactivation_completed(DisplayServerEnums::WindowID p_window_id)
{
	if (is_initialized()) {
		driver->window_deactivation_completed(p_window_id);
	}
}

void AccessibilityServer::update_set_role(
	const RID& p_id, AccessibilityServerEnums::AccessibilityRole p_role)
{
	if (is_initialized()) {
		driver->update_set_role(p_id, p_role);
	}
}

void AccessibilityServer::update_set_name(const RID& p_id, const String& p_name)
{
	if (is_initialized()) {
		driver->update_set_name(p_id, p_name);
	}
}

void AccessibilityServer::update_set_braille_label(const RID& p_id, const String& p_name)
{
	if (is_initialized()) {
		driver->update_set_braille_label(p_id, p_name);
	}
}

void AccessibilityServer::update_set_braille_role_description(
	const RID& p_id, const String& p_description)
{
	if (is_initialized()) {
		driver->update_set_braille_role_description(p_id, p_description);
	}
}

void AccessibilityServer::update_set_extra_info(
	const RID& p_id, const String& p_name_extra_info)
{
	if (is_initialized()) {
		driver->update_set_extra_info(p_id, p_name_extra_info);
	}
}

void AccessibilityServer::update_set_description(const RID& p_id, const String& p_description)
{
	if (is_initialized()) {
		driver->update_set_description(p_id, p_description);
	}
}

void AccessibilityServer::update_set_value(const RID& p_id, const String& p_value)
{
	if (is_initialized()) {
		driver->update_set_value(p_id, p_value);
	}
}

void AccessibilityServer::update_set_tooltip(const RID& p_id, const String& p_tooltip)
{
	if (is_initialized()) {
		driver->update_set_tooltip(p_id, p_tooltip);
	}
}

void AccessibilityServer::update_set_bounds(const RID& p_id, const Rect2& p_rect)
{
	if (is_initialized()) {
		driver->update_set_bounds(p_id, p_rect);
	}
}

void AccessibilityServer::update_set_transform(const RID& p_id, const Transform2D& p_transform)
{
	if (is_initialized()) {
		driver->update_set_transform(p_id, p_transform);
	}
}

void AccessibilityServer::update_add_child(const RID& p_id, const RID& p_child_id)
{
	if (is_initialized()) {
		driver->update_add_child(p_id, p_child_id);
	}
}

void AccessibilityServer::update_add_related_controls(const RID& p_id, const RID& p_related_id)
{
	if (is_initialized()) {
		driver->update_add_related_controls(p_id, p_related_id);
	}
}

void AccessibilityServer::update_add_related_details(const RID& p_id, const RID& p_related_id)
{
	if (is_initialized()) {
		driver->update_add_related_details(p_id, p_related_id);
	}
}

void AccessibilityServer::update_add_related_described_by(
	const RID& p_id, const RID& p_related_id)
{
	if (is_initialized()) {
		driver->update_add_related_described_by(p_id, p_related_id);
	}
}

void AccessibilityServer::update_add_related_flow_to(const RID& p_id, const RID& p_related_id)
{
	if (is_initialized()) {
		driver->update_add_related_flow_to(p_id, p_related_id);
	}
}

void AccessibilityServer::update_add_related_labeled_by(const RID& p_id, const RID& p_related_id)
{
	if (is_initialized()) {
		driver->update_add_related_labeled_by(p_id, p_related_id);
	}
}

void AccessibilityServer::update_add_related_radio_group(
	const RID& p_id, const RID& p_related_id)
{
	if (is_initialized()) {
		driver->update_add_related_radio_group(p_id, p_related_id);
	}
}

void AccessibilityServer::update_set_active_descendant(const RID& p_id, const RID& p_other_id)
{
	if (is_initialized()) {
		driver->update_set_active_descendant(p_id, p_other_id);
	}
}

void AccessibilityServer::update_set_next_on_line(const RID& p_id, const RID& p_other_id)
{
	if (is_initialized()) {
		driver->update_set_next_on_line(p_id, p_other_id);
	}
}

void AccessibilityServer::update_set_previous_on_line(const RID& p_id, const RID& p_other_id)
{
	if (is_initialized()) {
		driver->update_set_previous_on_line(p_id, p_other_id);
	}
}

void AccessibilityServer::update_set_member_of(const RID& p_id, const RID& p_group_id)
{
	if (is_initialized()) {
		driver->update_set_member_of(p_id, p_group_id);
	}
}

void AccessibilityServer::update_set_in_page_link_target(const RID& p_id, const RID& p_other_id)
{
	if (is_initialized()) {
		driver->update_set_in_page_link_target(p_id, p_other_id);
	}
}

void AccessibilityServer::update_set_error_message(const RID& p_id, const RID& p_other_id)
{
	if (is_initialized()) {
		driver->update_set_error_message(p_id, p_other_id);
	}
}

void AccessibilityServer::update_set_live(
	const RID& p_id, AccessibilityServerEnums::AccessibilityLiveMode p_live)
{
	if (is_initialized()) {
		driver->update_set_live(p_id, p_live);
	}
}

void AccessibilityServer::update_add_custom_action(
	const RID& p_id, int p_action_id, const String& p_action_description)
{
	if (is_initialized()) {
		driver->update_add_custom_action(p_id, p_action_id, p_action_description);
	}
}

void AccessibilityServer::update_set_table_row_count(const RID& p_id, int p_count)
{
	if (is_initialized()) {
		driver->update_set_table_row_count(p_id, p_count);
	}
}

void AccessibilityServer::update_set_table_column_count(const RID& p_id, int p_count)
{
	if (is_initialized()) {
		driver->update_set_table_column_count(p_id, p_count);
	}
}

void AccessibilityServer::update_set_table_row_index(const RID& p_id, int p_index)
{
	if (is_initialized()) {
		driver->update_set_table_row_index(p_id, p_index);
	}
}

void AccessibilityServer::update_set_table_column_index(const RID& p_id, int p_index)
{
	if (is_initialized()) {
		driver->update_set_table_column_index(p_id, p_index);
	}
}

void AccessibilityServer::update_set_table_cell_position(
	const RID& p_id, int p_row_index, int p_column_index)
{
	if (is_initialized()) {
		driver->update_set_table_cell_position(p_id, p_row_index, p_column_index);
	}
}

void AccessibilityServer::update_set_table_cell_span(
	const RID& p_id, int p_row_span, int p_column_span)
{
	if (is_initialized()) {
		driver->update_set_table_cell_span(p_id, p_row_span, p_column_span);
	}
}

void AccessibilityServer::update_set_list_item_count(const RID& p_id, int p_size)
{
	if (is_initialized()) {
		driver->update_set_list_item_count(p_id, p_size);
	}
}

void AccessibilityServer::update_set_list_item_index(const RID& p_id, int p_index)
{
	if (is_initialized()) {
		driver->update_set_list_item_index(p_id, p_index);
	}
}

void AccessibilityServer::update_set_list_item_level(const RID& p_id, int p_level)
{
	if (is_initialized()) {
		driver->update_set_list_item_level(p_id, p_level);
	}
}

void AccessibilityServer::update_set_list_item_selected(const RID& p_id, bool p_selected)
{
	if (is_initialized()) {
		driver->update_set_list_item_selected(p_id, p_selected);
	}
}

void AccessibilityServer::update_set_list_item_expanded(const RID& p_id, bool p_expanded)
{
	if (is_initialized()) {
		driver->update_set_list_item_expanded(p_id, p_expanded);
	}
}

void AccessibilityServer::update_set_popup_type(
	const RID& p_id, AccessibilityServerEnums::AccessibilityPopupType p_popup)
{
	if (is_initialized()) {
		driver->update_set_popup_type(p_id, p_popup);
	}
}

void AccessibilityServer::update_set_checked(const RID& p_id, bool p_checekd)
{
	if (is_initialized()) {
		driver->update_set_checked(p_id, p_checekd);
	}
}

void AccessibilityServer::update_set_num_value(const RID& p_id, double p_position)
{
	if (is_initialized()) {
		driver->update_set_num_value(p_id, p_position);
	}
}

void AccessibilityServer::update_set_num_range(const RID& p_id, double p_min, double p_max)
{
	if (is_initialized()) {
		driver->update_set_num_range(p_id, p_min, p_max);
	}
}

void AccessibilityServer::update_set_num_step(const RID& p_id, double p_step)
{
	if (is_initialized()) {
		driver->update_set_num_step(p_id, p_step);
	}
}

void AccessibilityServer::update_set_num_jump(const RID& p_id, double p_jump)
{
	if (is_initialized()) {
		driver->update_set_num_jump(p_id, p_jump);
	}
}

void AccessibilityServer::update_set_scroll_x(const RID& p_id, double p_position)
{
	if (is_initialized()) {
		driver->update_set_scroll_x(p_id, p_position);
	}
}

void AccessibilityServer::update_set_scroll_x_range(const RID& p_id, double p_min, double p_max)
{
	if (is_initialized()) {
		driver->update_set_scroll_x_range(p_id, p_min, p_max);
	}
}

void AccessibilityServer::update_set_scroll_y(const RID& p_id, double p_position)
{
	if (is_initialized()) {
		driver->update_set_scroll_y(p_id, p_position);
	}
}

void AccessibilityServer::update_set_scroll_y_range(const RID& p_id, double p_min, double p_max)
{
	if (is_initialized()) {
		driver->update_set_scroll_y_range(p_id, p_min, p_max);
	}
}

void AccessibilityServer::update_set_text_decorations(const RID& p_id, bool p_underline,
	bool p_strikethrough, bool p_overline, const Color& p_color)
{
	if (is_initialized()) {
		driver->update_set_text_decorations(
			p_id, p_underline, p_strikethrough, p_overline, p_color);
	}
}

void AccessibilityServer::update_set_text_align(const RID& p_id, HorizontalAlignment p_align)
{
	if (is_initialized()) {
		driver->update_set_text_align(p_id, p_align);
	}
}

void AccessibilityServer::update_set_text_selection(const RID& p_id, const RID& p_text_start_id,
	int p_start_char, const RID& p_text_end_id, int p_end_char)
{
	if (is_initialized()) {
		driver->update_set_text_selection(
			p_id, p_text_start_id, p_start_char, p_text_end_id, p_end_char);
	}
}

void AccessibilityServer::update_set_flag(
	const RID& p_id, AccessibilityServerEnums::AccessibilityFlags p_flag, bool p_value)
{
	if (is_initialized()) {
		driver->update_set_flag(p_id, p_flag, p_value);
	}
}

void AccessibilityServer::update_set_classname(const RID& p_id, const String& p_classname)
{
	if (is_initialized()) {
		driver->update_set_classname(p_id, p_classname);
	}
}

void AccessibilityServer::update_set_placeholder(const RID& p_id, const String& p_placeholder)
{
	if (is_initialized()) {
		driver->update_set_placeholder(p_id, p_placeholder);
	}
}

void AccessibilityServer::update_set_language(const RID& p_id, const String& p_language)
{
	if (is_initialized()) {
		driver->update_set_language(p_id, p_language);
	}
}

void AccessibilityServer::update_set_text_orientation(const RID& p_id, bool p_vertical)
{
	if (is_initialized()) {
		driver->update_set_text_orientation(p_id, p_vertical);
	}
}

void AccessibilityServer::update_set_list_orientation(const RID& p_id, bool p_vertical)
{
	if (is_initialized()) {
		driver->update_set_list_orientation(p_id, p_vertical);
	}
}

void AccessibilityServer::update_set_shortcut(const RID& p_id, const String& p_shortcut)
{
	if (is_initialized()) {
		driver->update_set_shortcut(p_id, p_shortcut);
	}
}

void AccessibilityServer::update_set_url(const RID& p_id, const String& p_url)
{
	if (is_initialized()) {
		driver->update_set_url(p_id, p_url);
	}
}

void AccessibilityServer::update_set_role_description(const RID& p_id, const String& p_description)
{
	if (is_initialized()) {
		driver->update_set_role_description(p_id, p_description);
	}
}

void AccessibilityServer::update_set_state_description(
	const RID& p_id, const String& p_description)
{
	if (is_initialized()) {
		driver->update_set_state_description(p_id, p_description);
	}
}

void AccessibilityServer::update_set_color_value(const RID& p_id, const Color& p_color)
{
	if (is_initialized()) {
		driver->update_set_color_value(p_id, p_color);
	}
}

void AccessibilityServer::update_set_background_color(const RID& p_id, const Color& p_color)
{
	if (is_initialized()) {
		driver->update_set_background_color(p_id, p_color);
	}
}

void AccessibilityServer::update_set_foreground_color(const RID& p_id, const Color& p_color)
{
	if (is_initialized()) {
		driver->update_set_foreground_color(p_id, p_color);
	}
}

#include "servers/display/display_server.h"

#include "servers/display/display_server.h"

DisplayServerDriver* DisplayServerHeadless::create_func(const String& p_rendering_driver,
	DisplayServerEnums::WindowMode p_mode, DisplayServerEnums::VSyncMode p_vsync_mode,
	uint32_t p_flags, const Vector2i* p_position, const Vector2i& p_resolution, int p_screen,
	DisplayServerEnums::Context p_context, int64_t p_parent_window, Error& r_error)
{
	r_error = OK;
	RasterizerDummy::make_current();
	return memnew(DisplayServerHeadless());
}

void DisplayServerHeadless::_dispatch_input_events(const InputEvent& p_event)
{
	if (DisplayServerHeadless* ds = DisplayServer::driver_as<DisplayServerHeadless>()) {
		ds->_dispatch_input_event(p_event);
	}
}

void DisplayServerHeadless::process_events() { Input::flush_buffered_events(); }

DisplayServerHeadless::DisplayServerHeadless()
{
	NativeMenu::initialize();
	Input::set_event_dispatch_function(_dispatch_input_events);
}

DisplayServerHeadless::~DisplayServerHeadless()
{
	NativeMenu::finalize();
}

void DisplayServerHeadless::_dispatch_input_event(const InputEvent&) {}

#include "servers/display/display_server.h"

NativeMenuDriver::NativeMenuDriver() { NativeMenu::_bind_driver(this); }

NativeMenuDriver::~NativeMenuDriver() { NativeMenu::_unbind_driver(this); }

bool NativeMenuDriver::has_feature(Feature p_feature) const
{
	(void)p_feature;
	return false;
}

bool NativeMenuDriver::has_system_menu(SystemMenus p_menu_id) const
{
	(void)p_menu_id;
	return false;
}

RID NativeMenuDriver::get_system_menu(SystemMenus p_menu_id) const
{
	(void)p_menu_id;
	WARN_PRINT("Global menus are not supported on this platform.");
	return RID();
}

String NativeMenuDriver::get_system_menu_name(SystemMenus p_menu_id) const
{
	switch (p_menu_id) {
	case MAIN_MENU_ID:
		return "Main menu";
	case APPLICATION_MENU_ID:
		return "Application menu";
	case WINDOW_MENU_ID:
		return "Window menu";
	case HELP_MENU_ID:
		return "Help menu";
	case DOCK_MENU_ID:
		return "Dock menu";
	default:
		return "Invalid";
	}
}

String NativeMenuDriver::get_system_menu_text(SystemMenus p_menu_id) const
{
	(void)p_menu_id;
	WARN_PRINT("Global menus are not supported on this platform.");
	return String();
}

void NativeMenuDriver::set_system_menu_text(SystemMenus p_menu_id, const String& p_name)
{
	(void)p_menu_id;
	(void)p_name;
	WARN_PRINT("Global menus are not supported on this platform.");
}

RID NativeMenuDriver::create_menu()
{
	WARN_PRINT("Global menus are not supported on this platform.");
	return RID();
}

bool NativeMenuDriver::has_menu(const RID& p_rid) const
{
	(void)p_rid;
	WARN_PRINT("Global menus are not supported on this platform.");
	return false;
}

void NativeMenuDriver::free_menu(const RID& p_rid)
{
	(void)p_rid;
	WARN_PRINT("Global menus are not supported on this platform.");
}

Size2 NativeMenuDriver::get_size(const RID& p_rid) const
{
	(void)p_rid;
	WARN_PRINT("Global menus are not supported on this platform.");
	return Size2();
}

void NativeMenuDriver::popup(const RID& p_rid, const Vector2i& p_position)
{
	(void)p_rid;
	(void)p_position;
	WARN_PRINT("Global menus are not supported on this platform.");
}

void NativeMenuDriver::set_interface_direction(const RID& p_rid, bool p_is_rtl)
{
	(void)p_rid;
	(void)p_is_rtl;
	WARN_PRINT("Global menus are not supported on this platform.");
}

bool NativeMenuDriver::is_opened(const RID& p_rid) const
{
	(void)p_rid;
	WARN_PRINT("Global menus are not supported on this platform.");
	return false;
}

void NativeMenuDriver::set_minimum_width(const RID& p_rid, float p_width)
{
	(void)p_rid;
	(void)p_width;
	WARN_PRINT("Global menus are not supported on this platform.");
}

float NativeMenuDriver::get_minimum_width(const RID& p_rid) const
{
	(void)p_rid;
	WARN_PRINT("Global menus are not supported on this platform.");
	return 0.f;
}

int NativeMenuDriver::add_separator(const RID& p_rid, int p_index)
{
	(void)p_rid;
	(void)p_index;
	WARN_PRINT("Global menus are not supported on this platform.");
	return -1;
}

int NativeMenuDriver::find_item_index_with_text(const RID& p_rid, const String& p_text) const
{
	(void)p_rid;
	(void)p_text;
	WARN_PRINT("Global menus are not supported on this platform.");
	return -1;
}

int NativeMenuDriver::find_item_index_with_submenu(
	const RID& p_rid, const RID& p_submenu_rid) const
{
	if (!has_menu(p_rid) || !has_menu(p_submenu_rid)) {
		return -1;
	}
	int count = get_item_count(p_rid);
	for (int i = 0; i < count; i++) {
		if (p_submenu_rid == get_item_submenu(p_rid, i)) {
			return i;
		}
	}
	return -1;
}

bool NativeMenuDriver::is_item_checked(const RID& p_rid, int p_idx) const
{
	(void)p_rid;
	(void)p_idx;
	WARN_PRINT("Global menus are not supported on this platform.");
	return false;
}

bool NativeMenuDriver::is_item_indeterminate(const RID& p_rid, int p_idx) const
{
	(void)p_rid;
	(void)p_idx;
	WARN_PRINT("Global menus are not supported on this platform.");
	return false;
}

bool NativeMenuDriver::is_item_checkable(const RID& p_rid, int p_idx) const
{
	(void)p_rid;
	(void)p_idx;
	WARN_PRINT("Global menus are not supported on this platform.");
	return false;
}

bool NativeMenuDriver::is_item_radio_checkable(const RID& p_rid, int p_idx) const
{
	(void)p_rid;
	(void)p_idx;
	WARN_PRINT("Global menus are not supported on this platform.");
	return false;
}

String NativeMenuDriver::get_item_text(const RID& p_rid, int p_idx) const
{
	(void)p_rid;
	(void)p_idx;
	WARN_PRINT("Global menus are not supported on this platform.");
	return String();
}

RID NativeMenuDriver::get_item_submenu(const RID& p_rid, int p_idx) const
{
	(void)p_rid;
	(void)p_idx;
	WARN_PRINT("Global menus are not supported on this platform.");
	return RID();
}

Key NativeMenuDriver::get_item_accelerator(const RID& p_rid, int p_idx) const
{
	(void)p_rid;
	(void)p_idx;
	WARN_PRINT("Global menus are not supported on this platform.");
	return Key::NONE;
}

bool NativeMenuDriver::is_item_disabled(const RID& p_rid, int p_idx) const
{
	(void)p_rid;
	(void)p_idx;
	WARN_PRINT("Global menus are not supported on this platform.");
	return false;
}

bool NativeMenuDriver::is_item_hidden(const RID& p_rid, int p_idx) const
{
	(void)p_rid;
	(void)p_idx;
	WARN_PRINT("Global menus are not supported on this platform.");
	return false;
}

String NativeMenuDriver::get_item_tooltip(const RID& p_rid, int p_idx) const
{
	(void)p_rid;
	(void)p_idx;
	WARN_PRINT("Global menus are not supported on this platform.");
	return String();
}

int NativeMenuDriver::get_item_state(const RID& p_rid, int p_idx) const
{
	(void)p_rid;
	(void)p_idx;
	WARN_PRINT("Global menus are not supported on this platform.");
	return -1;
}

int NativeMenuDriver::get_item_max_states(const RID& p_rid, int p_idx) const
{
	(void)p_rid;
	(void)p_idx;
	WARN_PRINT("Global menus are not supported on this platform.");
	return -1;
}

Ref<Texture2D> NativeMenuDriver::get_item_icon(const RID& p_rid, int p_idx) const
{
	(void)p_rid;
	(void)p_idx;
	WARN_PRINT("Global menus are not supported on this platform.");
	return Ref<Texture2D>();
}

int NativeMenuDriver::get_item_indentation_level(const RID& p_rid, int p_idx) const
{
	(void)p_rid;
	(void)p_idx;
	WARN_PRINT("Global menus are not supported on this platform.");
	return 0;
}

void NativeMenuDriver::set_item_checked(const RID& p_rid, int p_idx, bool p_checked)
{
	(void)p_rid;
	(void)p_idx;
	(void)p_checked;
	WARN_PRINT("Global menus are not supported on this platform.");
}

void NativeMenuDriver::set_item_indeterminate(const RID& p_rid, int p_idx, bool p_indeterminate)
{
	(void)p_rid;
	(void)p_idx;
	(void)p_indeterminate;
	WARN_PRINT("Global menus are not supported on this platform.");
}

void NativeMenuDriver::set_item_checkable(const RID& p_rid, int p_idx, bool p_checkable)
{
	(void)p_rid;
	(void)p_idx;
	(void)p_checkable;
	WARN_PRINT("Global menus are not supported on this platform.");
}

void NativeMenuDriver::set_item_radio_checkable(const RID& p_rid, int p_idx, bool p_checkable)
{
	(void)p_rid;
	(void)p_idx;
	(void)p_checkable;
	WARN_PRINT("Global menus are not supported on this platform.");
}

void NativeMenuDriver::set_item_text(const RID& p_rid, int p_idx, const String& p_text)
{
	(void)p_rid;
	(void)p_idx;
	(void)p_text;
	WARN_PRINT("Global menus are not supported on this platform.");
}

void NativeMenuDriver::set_item_submenu(const RID& p_rid, int p_idx, const RID& p_submenu_rid)
{
	(void)p_rid;
	(void)p_idx;
	(void)p_submenu_rid;
	WARN_PRINT("Global menus are not supported on this platform.");
}

void NativeMenuDriver::set_item_accelerator(const RID& p_rid, int p_idx, Key p_keycode)
{
	(void)p_rid;
	(void)p_idx;
	(void)p_keycode;
	WARN_PRINT("Global menus are not supported on this platform.");
}

void NativeMenuDriver::set_item_disabled(const RID& p_rid, int p_idx, bool p_disabled)
{
	(void)p_rid;
	(void)p_idx;
	(void)p_disabled;
	WARN_PRINT("Global menus are not supported on this platform.");
}

void NativeMenuDriver::set_item_hidden(const RID& p_rid, int p_idx, bool p_hidden)
{
	(void)p_rid;
	(void)p_idx;
	(void)p_hidden;
	WARN_PRINT("Global menus are not supported on this platform.");
}

void NativeMenuDriver::set_item_tooltip(const RID& p_rid, int p_idx, const String& p_tooltip)
{
	(void)p_rid;
	(void)p_idx;
	(void)p_tooltip;
	WARN_PRINT("Global menus are not supported on this platform.");
}

void NativeMenuDriver::set_item_state(const RID& p_rid, int p_idx, int p_state)
{
	(void)p_rid;
	(void)p_idx;
	(void)p_state;
	WARN_PRINT("Global menus are not supported on this platform.");
}

void NativeMenuDriver::set_item_max_states(const RID& p_rid, int p_idx, int p_max_states)
{
	(void)p_rid;
	(void)p_idx;
	(void)p_max_states;
	WARN_PRINT("Global menus are not supported on this platform.");
}

void NativeMenuDriver::set_item_icon(const RID& p_rid, int p_idx, const Ref<Texture2D>& p_icon)
{
	(void)p_rid;
	(void)p_idx;
	(void)p_icon;
	WARN_PRINT("Global menus are not supported on this platform.");
}

void NativeMenuDriver::set_item_indentation_level(const RID& p_rid, int p_idx, int p_level)
{
	(void)p_rid;
	(void)p_idx;
	(void)p_level;
	WARN_PRINT("Global menus are not supported on this platform.");
}

int NativeMenuDriver::set_item_index(const RID& p_rid, int p_idx, int p_target_idx)
{
	(void)p_rid;
	(void)p_idx;
	(void)p_target_idx;
	WARN_PRINT("Global menus are not supported on this platform.");
	return -1;
}

int NativeMenuDriver::get_item_count(const RID& p_rid) const
{
	(void)p_rid;
	WARN_PRINT("Global menus are not supported on this platform.");
	return 0;
}

bool NativeMenuDriver::is_system_menu(const RID& p_rid) const
{
	(void)p_rid;
	WARN_PRINT("Global menus are not supported on this platform.");
	return false;
}

void NativeMenuDriver::remove_item(const RID& p_rid, int p_idx)
{
	(void)p_rid;
	(void)p_idx;
	WARN_PRINT("Global menus are not supported on this platform.");
}

void NativeMenuDriver::clear(const RID& p_rid)
{
	(void)p_rid;
	WARN_PRINT("Global menus are not supported on this platform.");
}

/* NativeMenu Static Dispatch */

void NativeMenu::_bind_driver(NativeMenuDriver* p_driver)
{
	driver = p_driver;
}

void NativeMenu::_unbind_driver(NativeMenuDriver* p_driver)
{
	if (driver == p_driver) {
		driver = nullptr;
	}
}

void NativeMenu::initialize()
{
	if (!driver) {
		memnew(NativeMenuDriver);
	}
}

void NativeMenu::finalize()
{
	if (driver) {
		NativeMenuDriver* drv = driver;
		driver = nullptr;
		memdelete(drv);
	}
}

bool NativeMenu::has_feature(Feature p_feature)
{
	return is_initialized() ? driver->has_feature(p_feature) : false;
}

bool NativeMenu::has_system_menu(SystemMenus p_menu_id)
{
	return is_initialized() ? driver->has_system_menu(p_menu_id) : false;
}

RID NativeMenu::get_system_menu(SystemMenus p_menu_id)
{
	return is_initialized() ? driver->get_system_menu(p_menu_id) : RID();
}

String NativeMenu::get_system_menu_name(SystemMenus p_menu_id)
{
	return is_initialized() ? driver->get_system_menu_name(p_menu_id) : String();
}

String NativeMenu::get_system_menu_text(SystemMenus p_menu_id)
{
	return is_initialized() ? driver->get_system_menu_text(p_menu_id) : String();
}

void NativeMenu::set_system_menu_text(SystemMenus p_menu_id, const String& p_name)
{
	if (is_initialized()) {
		driver->set_system_menu_text(p_menu_id, p_name);
	}
}

RID NativeMenu::create_menu() { return is_initialized() ? driver->create_menu() : RID(); }

bool NativeMenu::has_menu(const RID& p_rid)
{
	return is_initialized() ? driver->has_menu(p_rid) : false;
}

void NativeMenu::free_menu(const RID& p_rid)
{
	if (is_initialized()) {
		driver->free_menu(p_rid);
	}
}

Size2 NativeMenu::get_size(const RID& p_rid)
{
	return is_initialized() ? driver->get_size(p_rid) : Size2();
}

void NativeMenu::popup(const RID& p_rid, const Vector2i& p_position)
{
	if (is_initialized()) {
		driver->popup(p_rid, p_position);
	}
}

void NativeMenu::set_interface_direction(const RID& p_rid, bool p_is_rtl)
{
	if (is_initialized()) {
		driver->set_interface_direction(p_rid, p_is_rtl);
	}
}

void NativeMenu::set_minimum_width(const RID& p_rid, float p_width)
{
	if (is_initialized()) {
		driver->set_minimum_width(p_rid, p_width);
	}
}

float NativeMenu::get_minimum_width(const RID& p_rid)
{
	return is_initialized() ? driver->get_minimum_width(p_rid) : 0.f;
}

bool NativeMenu::is_opened(const RID& p_rid)
{
	return is_initialized() ? driver->is_opened(p_rid) : false;
}

int NativeMenu::add_separator(const RID& p_rid, int p_index)
{
	return is_initialized() ? driver->add_separator(p_rid, p_index) : -1;
}

int NativeMenu::find_item_index_with_text(const RID& p_rid, const String& p_text)
{
	return is_initialized() ? driver->find_item_index_with_text(p_rid, p_text) : -1;
}

int NativeMenu::find_item_index_with_submenu(const RID& p_rid, const RID& p_submenu_rid)
{
	return is_initialized() ? driver->find_item_index_with_submenu(p_rid, p_submenu_rid) : -1;
}

bool NativeMenu::is_item_checked(const RID& p_rid, int p_idx)
{
	return is_initialized() ? driver->is_item_checked(p_rid, p_idx) : false;
}

bool NativeMenu::is_item_indeterminate(const RID& p_rid, int p_idx)
{
	return is_initialized() ? driver->is_item_indeterminate(p_rid, p_idx) : false;
}

bool NativeMenu::is_item_checkable(const RID& p_rid, int p_idx)
{
	return is_initialized() ? driver->is_item_checkable(p_rid, p_idx) : false;
}

bool NativeMenu::is_item_radio_checkable(const RID& p_rid, int p_idx)
{
	return is_initialized() ? driver->is_item_radio_checkable(p_rid, p_idx) : false;
}

String NativeMenu::get_item_text(const RID& p_rid, int p_idx)
{
	return is_initialized() ? driver->get_item_text(p_rid, p_idx) : String();
}

RID NativeMenu::get_item_submenu(const RID& p_rid, int p_idx)
{
	return is_initialized() ? driver->get_item_submenu(p_rid, p_idx) : RID();
}

Key NativeMenu::get_item_accelerator(const RID& p_rid, int p_idx)
{
	return is_initialized() ? driver->get_item_accelerator(p_rid, p_idx) : Key::NONE;
}

bool NativeMenu::is_item_disabled(const RID& p_rid, int p_idx)
{
	return is_initialized() ? driver->is_item_disabled(p_rid, p_idx) : false;
}

bool NativeMenu::is_item_hidden(const RID& p_rid, int p_idx)
{
	return is_initialized() ? driver->is_item_hidden(p_rid, p_idx) : false;
}

String NativeMenu::get_item_tooltip(const RID& p_rid, int p_idx)
{
	return is_initialized() ? driver->get_item_tooltip(p_rid, p_idx) : String();
}

int NativeMenu::get_item_state(const RID& p_rid, int p_idx)
{
	return is_initialized() ? driver->get_item_state(p_rid, p_idx) : -1;
}

int NativeMenu::get_item_max_states(const RID& p_rid, int p_idx)
{
	return is_initialized() ? driver->get_item_max_states(p_rid, p_idx) : -1;
}

Ref<Texture2D> NativeMenu::get_item_icon(const RID& p_rid, int p_idx)
{
	return is_initialized() ? driver->get_item_icon(p_rid, p_idx) : Ref<Texture2D>();
}

int NativeMenu::get_item_indentation_level(const RID& p_rid, int p_idx)
{
	return is_initialized() ? driver->get_item_indentation_level(p_rid, p_idx) : 0;
}

void NativeMenu::set_item_checked(const RID& p_rid, int p_idx, bool p_checked)
{
	if (is_initialized()) {
		driver->set_item_checked(p_rid, p_idx, p_checked);
	}
}

void NativeMenu::set_item_indeterminate(const RID& p_rid, int p_idx, bool p_indeterminate)
{
	if (is_initialized()) {
		driver->set_item_indeterminate(p_rid, p_idx, p_indeterminate);
	}
}

void NativeMenu::set_item_checkable(const RID& p_rid, int p_idx, bool p_checkable)
{
	if (is_initialized()) {
		driver->set_item_checkable(p_rid, p_idx, p_checkable);
	}
}

void NativeMenu::set_item_radio_checkable(const RID& p_rid, int p_idx, bool p_checkable)
{
	if (is_initialized()) {
		driver->set_item_radio_checkable(p_rid, p_idx, p_checkable);
	}
}

void NativeMenu::set_item_text(const RID& p_rid, int p_idx, const String& p_text)
{
	if (is_initialized()) {
		driver->set_item_text(p_rid, p_idx, p_text);
	}
}

void NativeMenu::set_item_submenu(const RID& p_rid, int p_idx, const RID& p_submenu_rid)
{
	if (is_initialized()) {
		driver->set_item_submenu(p_rid, p_idx, p_submenu_rid);
	}
}

void NativeMenu::set_item_accelerator(const RID& p_rid, int p_idx, Key p_keycode)
{
	if (is_initialized()) {
		driver->set_item_accelerator(p_rid, p_idx, p_keycode);
	}
}

void NativeMenu::set_item_disabled(const RID& p_rid, int p_idx, bool p_disabled)
{
	if (is_initialized()) {
		driver->set_item_disabled(p_rid, p_idx, p_disabled);
	}
}

void NativeMenu::set_item_hidden(const RID& p_rid, int p_idx, bool p_hidden)
{
	if (is_initialized()) {
		driver->set_item_hidden(p_rid, p_idx, p_hidden);
	}
}

void NativeMenu::set_item_tooltip(const RID& p_rid, int p_idx, const String& p_tooltip)
{
	if (is_initialized()) {
		driver->set_item_tooltip(p_rid, p_idx, p_tooltip);
	}
}

void NativeMenu::set_item_state(const RID& p_rid, int p_idx, int p_state)
{
	if (is_initialized()) {
		driver->set_item_state(p_rid, p_idx, p_state);
	}
}

void NativeMenu::set_item_max_states(const RID& p_rid, int p_idx, int p_max_states)
{
	if (is_initialized()) {
		driver->set_item_max_states(p_rid, p_idx, p_max_states);
	}
}

void NativeMenu::set_item_icon(const RID& p_rid, int p_idx, const Ref<Texture2D>& p_icon)
{
	if (is_initialized()) {
		driver->set_item_icon(p_rid, p_idx, p_icon);
	}
}

void NativeMenu::set_item_indentation_level(const RID& p_rid, int p_idx, int p_level)
{
	if (is_initialized()) {
		driver->set_item_indentation_level(p_rid, p_idx, p_level);
	}
}

int NativeMenu::set_item_index(const RID& p_rid, int p_idx, int p_target_idx)
{
	return is_initialized() ? driver->set_item_index(p_rid, p_idx, p_target_idx) : -1;
}

int NativeMenu::get_item_count(const RID& p_rid)
{
	return is_initialized() ? driver->get_item_count(p_rid) : 0;
}

bool NativeMenu::is_system_menu(const RID& p_rid)
{
	return is_initialized() ? driver->is_system_menu(p_rid) : false;
}

void NativeMenu::remove_item(const RID& p_rid, int p_idx)
{
	if (is_initialized()) {
		driver->remove_item(p_rid, p_idx);
	}
}

void NativeMenu::clear(const RID& p_rid)
{
	if (is_initialized()) {
		driver->clear(p_rid);
	}
}

#include "servers/display/display_server.h"

#include "core/version_generated.gen.h"

#ifdef MODULE_GODOT_PHYSICS_2D_ENABLED
#include "servers/display/display_server.h"
#endif

void PhysicsServer2D::initialize(bool p_using_threads)
{
#ifdef MODULE_GODOT_PHYSICS_2D_ENABLED
	if (is_initialized()) {
		return;
	}
	server = memnew(GodotPhysicsServer2D(p_using_threads));
	server->init();
#endif
}

void PhysicsServer2D::finalize()
{
#ifdef MODULE_GODOT_PHYSICS_2D_ENABLED
	if (server) {
		server->finish();
		memdelete(server);
		server = nullptr;
	}
#endif
}

#ifdef MODULE_GODOT_PHYSICS_2D_ENABLED

RID PhysicsServer2D::world_boundary_shape_create()
{
	ERR_FAIL_COND_V(!is_initialized(), RID());
	return server->world_boundary_shape_create();
}

RID PhysicsServer2D::separation_ray_shape_create()
{
	ERR_FAIL_COND_V(!is_initialized(), RID());
	return server->separation_ray_shape_create();
}

RID PhysicsServer2D::segment_shape_create()
{
	ERR_FAIL_COND_V(!is_initialized(), RID());
	return server->segment_shape_create();
}

RID PhysicsServer2D::circle_shape_create()
{
	ERR_FAIL_COND_V(!is_initialized(), RID());
	return server->circle_shape_create();
}

RID PhysicsServer2D::rectangle_shape_create()
{
	ERR_FAIL_COND_V(!is_initialized(), RID());
	return server->rectangle_shape_create();
}

RID PhysicsServer2D::capsule_shape_create()
{
	ERR_FAIL_COND_V(!is_initialized(), RID());
	return server->capsule_shape_create();
}

RID PhysicsServer2D::convex_polygon_shape_create()
{
	ERR_FAIL_COND_V(!is_initialized(), RID());
	return server->convex_polygon_shape_create();
}

RID PhysicsServer2D::concave_polygon_shape_create()
{
	ERR_FAIL_COND_V(!is_initialized(), RID());
	return server->concave_polygon_shape_create();
}

void PhysicsServer2D::shape_set_custom_solver_bias(RID p_shape, real_t p_bias)
{
	ERR_FAIL_COND(!is_initialized());
	server->shape_set_custom_solver_bias(p_shape, p_bias);
}

PS2DE::ShapeType PhysicsServer2D::shape_get_type(RID p_shape)
{
	ERR_FAIL_COND_V(!is_initialized(), PS2DE::ShapeType());
	return server->shape_get_type(p_shape);
}

real_t PhysicsServer2D::shape_get_custom_solver_bias(RID p_shape)
{
	ERR_FAIL_COND_V(!is_initialized(), 0);
	return server->shape_get_custom_solver_bias(p_shape);
}

bool PhysicsServer2D::shape_collide(RID p_shape_A, const Transform2D& p_xform_A, const Vector2& p_motion_A, RID p_shape_B, const Transform2D& p_xform_B, const Vector2& p_motion_B, Vector2* r_results, int p_result_max, int& r_result_count)
{
	ERR_FAIL_COND_V(!is_initialized(), false);
	return server->shape_collide(p_shape_A, p_xform_A, p_motion_A, p_shape_B, p_xform_B, p_motion_B, r_results, p_result_max, r_result_count);
}

RID PhysicsServer2D::space_create()
{
	ERR_FAIL_COND_V(!is_initialized(), RID());
	return server->space_create();
}

void PhysicsServer2D::space_set_active(RID p_space, bool p_active)
{
	ERR_FAIL_COND(!is_initialized());
	server->space_set_active(p_space, p_active);
}

bool PhysicsServer2D::space_is_active(RID p_space)
{
	ERR_FAIL_COND_V(!is_initialized(), false);
	return server->space_is_active(p_space);
}

void PhysicsServer2D::space_set_param(RID p_space, PS2DE::SpaceParameter p_param, real_t p_value)
{
	ERR_FAIL_COND(!is_initialized());
	server->space_set_param(p_space, p_param, p_value);
}

real_t PhysicsServer2D::space_get_param(RID p_space, PS2DE::SpaceParameter p_param)
{
	ERR_FAIL_COND_V(!is_initialized(), 0);
	return server->space_get_param(p_space, p_param);
}

PhysicsDirectSpaceState2D* PhysicsServer2D::space_get_direct_state(RID p_space)
{
	ERR_FAIL_COND_V(!is_initialized(), nullptr);
	return server->space_get_direct_state(p_space);
}

void PhysicsServer2D::space_set_debug_contacts(RID p_space, int p_max_contacts)
{
	ERR_FAIL_COND(!is_initialized());
	server->space_set_debug_contacts(p_space, p_max_contacts);
}

Vector<Vector2> PhysicsServer2D::space_get_contacts(RID p_space)
{
	ERR_FAIL_COND_V(!is_initialized(), Vector<Vector2>());
	return server->space_get_contacts(p_space);
}

int PhysicsServer2D::space_get_contact_count(RID p_space)
{
	ERR_FAIL_COND_V(!is_initialized(), 0);
	return server->space_get_contact_count(p_space);
}

RID PhysicsServer2D::area_create()
{
	ERR_FAIL_COND_V(!is_initialized(), RID());
	return server->area_create();
}

void PhysicsServer2D::area_set_space(RID p_area, RID p_space)
{
	ERR_FAIL_COND(!is_initialized());
	server->area_set_space(p_area, p_space);
}

RID PhysicsServer2D::area_get_space(RID p_area)
{
	ERR_FAIL_COND_V(!is_initialized(), RID());
	return server->area_get_space(p_area);
}

void PhysicsServer2D::area_add_shape(RID p_area, RID p_shape, const Transform2D& p_transform, bool p_disabled)
{
	ERR_FAIL_COND(!is_initialized());
	server->area_add_shape(p_area, p_shape, p_transform, p_disabled);
}

void PhysicsServer2D::area_set_shape(RID p_area, int p_shape_idx, RID p_shape)
{
	ERR_FAIL_COND(!is_initialized());
	server->area_set_shape(p_area, p_shape_idx, p_shape);
}

void PhysicsServer2D::area_set_shape_transform(RID p_area, int p_shape_idx, const Transform2D& p_transform)
{
	ERR_FAIL_COND(!is_initialized());
	server->area_set_shape_transform(p_area, p_shape_idx, p_transform);
}

int PhysicsServer2D::area_get_shape_count(RID p_area)
{
	ERR_FAIL_COND_V(!is_initialized(), 0);
	return server->area_get_shape_count(p_area);
}

RID PhysicsServer2D::area_get_shape(RID p_area, int p_shape_idx)
{
	ERR_FAIL_COND_V(!is_initialized(), RID());
	return server->area_get_shape(p_area, p_shape_idx);
}

Transform2D PhysicsServer2D::area_get_shape_transform(RID p_area, int p_shape_idx)
{
	ERR_FAIL_COND_V(!is_initialized(), Transform2D());
	return server->area_get_shape_transform(p_area, p_shape_idx);
}

void PhysicsServer2D::area_remove_shape(RID p_area, int p_shape_idx)
{
	ERR_FAIL_COND(!is_initialized());
	server->area_remove_shape(p_area, p_shape_idx);
}

void PhysicsServer2D::area_clear_shapes(RID p_area)
{
	ERR_FAIL_COND(!is_initialized());
	server->area_clear_shapes(p_area);
}

void PhysicsServer2D::area_set_shape_disabled(RID p_area, int p_shape, bool p_disabled)
{
	ERR_FAIL_COND(!is_initialized());
	server->area_set_shape_disabled(p_area, p_shape, p_disabled);
}

void PhysicsServer2D::area_set_transform(RID p_area, const Transform2D& p_transform)
{
	ERR_FAIL_COND(!is_initialized());
	server->area_set_transform(p_area, p_transform);
}

Transform2D PhysicsServer2D::area_get_transform(RID p_area)
{
	ERR_FAIL_COND_V(!is_initialized(), Transform2D());
	return server->area_get_transform(p_area);
}

void PhysicsServer2D::area_set_collision_layer(RID p_area, uint32_t p_layer)
{
	ERR_FAIL_COND(!is_initialized());
	server->area_set_collision_layer(p_area, p_layer);
}

uint32_t PhysicsServer2D::area_get_collision_layer(RID p_area)
{
	ERR_FAIL_COND_V(!is_initialized(), 0);
	return server->area_get_collision_layer(p_area);
}

void PhysicsServer2D::area_set_collision_mask(RID p_area, uint32_t p_mask)
{
	ERR_FAIL_COND(!is_initialized());
	server->area_set_collision_mask(p_area, p_mask);
}

uint32_t PhysicsServer2D::area_get_collision_mask(RID p_area)
{
	ERR_FAIL_COND_V(!is_initialized(), 0);
	return server->area_get_collision_mask(p_area);
}

void PhysicsServer2D::area_set_monitorable(RID p_area, bool p_monitorable)
{
	ERR_FAIL_COND(!is_initialized());
	server->area_set_monitorable(p_area, p_monitorable);
}

void PhysicsServer2D::area_set_pickable(RID p_area, bool p_pickable)
{
	ERR_FAIL_COND(!is_initialized());
	server->area_set_pickable(p_area, p_pickable);
}

RID PhysicsServer2D::body_create()
{
	ERR_FAIL_COND_V(!is_initialized(), RID());
	return server->body_create();
}

void PhysicsServer2D::body_set_space(RID p_body, RID p_space)
{
	ERR_FAIL_COND(!is_initialized());
	server->body_set_space(p_body, p_space);
}

RID PhysicsServer2D::body_get_space(RID p_body)
{
	ERR_FAIL_COND_V(!is_initialized(), RID());
	return server->body_get_space(p_body);
}

void PhysicsServer2D::body_set_mode(RID p_body, PS2DE::BodyMode p_mode)
{
	ERR_FAIL_COND(!is_initialized());
	server->body_set_mode(p_body, p_mode);
}

PS2DE::BodyMode PhysicsServer2D::body_get_mode(RID p_body)
{
	ERR_FAIL_COND_V(!is_initialized(), PS2DE::BodyMode());
	return server->body_get_mode(p_body);
}

void PhysicsServer2D::body_add_shape(RID p_body, RID p_shape, const Transform2D& p_transform, bool p_disabled)
{
	ERR_FAIL_COND(!is_initialized());
	server->body_add_shape(p_body, p_shape, p_transform, p_disabled);
}

void PhysicsServer2D::body_set_shape(RID p_body, int p_shape_idx, RID p_shape)
{
	ERR_FAIL_COND(!is_initialized());
	server->body_set_shape(p_body, p_shape_idx, p_shape);
}

void PhysicsServer2D::body_set_shape_transform(RID p_body, int p_shape_idx, const Transform2D& p_transform)
{
	ERR_FAIL_COND(!is_initialized());
	server->body_set_shape_transform(p_body, p_shape_idx, p_transform);
}

int PhysicsServer2D::body_get_shape_count(RID p_body)
{
	ERR_FAIL_COND_V(!is_initialized(), 0);
	return server->body_get_shape_count(p_body);
}

RID PhysicsServer2D::body_get_shape(RID p_body, int p_shape_idx)
{
	ERR_FAIL_COND_V(!is_initialized(), RID());
	return server->body_get_shape(p_body, p_shape_idx);
}

Transform2D PhysicsServer2D::body_get_shape_transform(RID p_body, int p_shape_idx)
{
	ERR_FAIL_COND_V(!is_initialized(), Transform2D());
	return server->body_get_shape_transform(p_body, p_shape_idx);
}

void PhysicsServer2D::body_set_shape_disabled(RID p_body, int p_shape, bool p_disabled)
{
	ERR_FAIL_COND(!is_initialized());
	server->body_set_shape_disabled(p_body, p_shape, p_disabled);
}

void PhysicsServer2D::body_set_shape_as_one_way_collision(RID p_body, int p_shape, bool p_enabled, real_t p_margin, const Vector2& p_direction)
{
	ERR_FAIL_COND(!is_initialized());
	server->body_set_shape_as_one_way_collision(p_body, p_shape, p_enabled, p_margin, p_direction);
}

void PhysicsServer2D::body_remove_shape(RID p_body, int p_shape_idx)
{
	ERR_FAIL_COND(!is_initialized());
	server->body_remove_shape(p_body, p_shape_idx);
}

void PhysicsServer2D::body_clear_shapes(RID p_body)
{
	ERR_FAIL_COND(!is_initialized());
	server->body_clear_shapes(p_body);
}

void PhysicsServer2D::body_set_continuous_collision_detection_mode(RID p_body, PS2DE::CCDMode p_mode)
{
	ERR_FAIL_COND(!is_initialized());
	server->body_set_continuous_collision_detection_mode(p_body, p_mode);
}

PS2DE::CCDMode PhysicsServer2D::body_get_continuous_collision_detection_mode(RID p_body)
{
	ERR_FAIL_COND_V(!is_initialized(), PS2DE::CCDMode());
	return server->body_get_continuous_collision_detection_mode(p_body);
}

void PhysicsServer2D::body_set_collision_layer(RID p_body, uint32_t p_layer)
{
	ERR_FAIL_COND(!is_initialized());
	server->body_set_collision_layer(p_body, p_layer);
}

uint32_t PhysicsServer2D::body_get_collision_layer(RID p_body)
{
	ERR_FAIL_COND_V(!is_initialized(), 0);
	return server->body_get_collision_layer(p_body);
}

void PhysicsServer2D::body_set_collision_mask(RID p_body, uint32_t p_mask)
{
	ERR_FAIL_COND(!is_initialized());
	server->body_set_collision_mask(p_body, p_mask);
}

uint32_t PhysicsServer2D::body_get_collision_mask(RID p_body)
{
	ERR_FAIL_COND_V(!is_initialized(), 0);
	return server->body_get_collision_mask(p_body);
}

void PhysicsServer2D::body_set_collision_priority(RID p_body, real_t p_priority)
{
	ERR_FAIL_COND(!is_initialized());
	server->body_set_collision_priority(p_body, p_priority);
}

real_t PhysicsServer2D::body_get_collision_priority(RID p_body)
{
	ERR_FAIL_COND_V(!is_initialized(), 0);
	return server->body_get_collision_priority(p_body);
}

void PhysicsServer2D::body_reset_mass_properties(RID p_body)
{
	ERR_FAIL_COND(!is_initialized());
	server->body_reset_mass_properties(p_body);
}

void PhysicsServer2D::body_apply_central_impulse(RID p_body, const Vector2& p_impulse)
{
	ERR_FAIL_COND(!is_initialized());
	server->body_apply_central_impulse(p_body, p_impulse);
}

void PhysicsServer2D::body_apply_torque_impulse(RID p_body, real_t p_torque)
{
	ERR_FAIL_COND(!is_initialized());
	server->body_apply_torque_impulse(p_body, p_torque);
}

void PhysicsServer2D::body_apply_impulse(RID p_body, const Vector2& p_impulse, const Vector2& p_position)
{
	ERR_FAIL_COND(!is_initialized());
	server->body_apply_impulse(p_body, p_impulse, p_position);
}

void PhysicsServer2D::body_apply_central_force(RID p_body, const Vector2& p_force)
{
	ERR_FAIL_COND(!is_initialized());
	server->body_apply_central_force(p_body, p_force);
}

void PhysicsServer2D::body_apply_force(RID p_body, const Vector2& p_force, const Vector2& p_position)
{
	ERR_FAIL_COND(!is_initialized());
	server->body_apply_force(p_body, p_force, p_position);
}

void PhysicsServer2D::body_apply_torque(RID p_body, real_t p_torque)
{
	ERR_FAIL_COND(!is_initialized());
	server->body_apply_torque(p_body, p_torque);
}

void PhysicsServer2D::body_add_constant_central_force(RID p_body, const Vector2& p_force)
{
	ERR_FAIL_COND(!is_initialized());
	server->body_add_constant_central_force(p_body, p_force);
}

void PhysicsServer2D::body_add_constant_force(RID p_body, const Vector2& p_force, const Vector2& p_position)
{
	ERR_FAIL_COND(!is_initialized());
	server->body_add_constant_force(p_body, p_force, p_position);
}

void PhysicsServer2D::body_add_constant_torque(RID p_body, real_t p_torque)
{
	ERR_FAIL_COND(!is_initialized());
	server->body_add_constant_torque(p_body, p_torque);
}

void PhysicsServer2D::body_set_constant_force(RID p_body, const Vector2& p_force)
{
	ERR_FAIL_COND(!is_initialized());
	server->body_set_constant_force(p_body, p_force);
}

Vector2 PhysicsServer2D::body_get_constant_force(RID p_body)
{
	ERR_FAIL_COND_V(!is_initialized(), Vector2());
	return server->body_get_constant_force(p_body);
}

void PhysicsServer2D::body_set_constant_torque(RID p_body, real_t p_torque)
{
	ERR_FAIL_COND(!is_initialized());
	server->body_set_constant_torque(p_body, p_torque);
}

real_t PhysicsServer2D::body_get_constant_torque(RID p_body)
{
	ERR_FAIL_COND_V(!is_initialized(), 0);
	return server->body_get_constant_torque(p_body);
}

void PhysicsServer2D::body_set_axis_velocity(RID p_body, const Vector2& p_axis_velocity)
{
	ERR_FAIL_COND(!is_initialized());
	server->body_set_axis_velocity(p_body, p_axis_velocity);
}

void PhysicsServer2D::body_add_collision_exception(RID p_body, RID p_body_b)
{
	ERR_FAIL_COND(!is_initialized());
	server->body_add_collision_exception(p_body, p_body_b);
}

void PhysicsServer2D::body_remove_collision_exception(RID p_body, RID p_body_b)
{
	ERR_FAIL_COND(!is_initialized());
	server->body_remove_collision_exception(p_body, p_body_b);
}

void PhysicsServer2D::body_get_collision_exceptions(RID p_body, List<RID>* p_exceptions)
{
	ERR_FAIL_COND(!is_initialized());
	server->body_get_collision_exceptions(p_body, p_exceptions);
}

void PhysicsServer2D::body_set_max_contacts_reported(RID p_body, int p_contacts)
{
	ERR_FAIL_COND(!is_initialized());
	server->body_set_max_contacts_reported(p_body, p_contacts);
}

int PhysicsServer2D::body_get_max_contacts_reported(RID p_body)
{
	ERR_FAIL_COND_V(!is_initialized(), 0);
	return server->body_get_max_contacts_reported(p_body);
}

void PhysicsServer2D::body_set_contacts_reported_depth_threshold(RID p_body, real_t p_threshold)
{
	ERR_FAIL_COND(!is_initialized());
	server->body_set_contacts_reported_depth_threshold(p_body, p_threshold);
}

real_t PhysicsServer2D::body_get_contacts_reported_depth_threshold(RID p_body)
{
	ERR_FAIL_COND_V(!is_initialized(), 0);
	return server->body_get_contacts_reported_depth_threshold(p_body);
}

void PhysicsServer2D::body_set_omit_force_integration(RID p_body, bool p_omit)
{
	ERR_FAIL_COND(!is_initialized());
	server->body_set_omit_force_integration(p_body, p_omit);
}

bool PhysicsServer2D::body_is_omitting_force_integration(RID p_body)
{
	ERR_FAIL_COND_V(!is_initialized(), false);
	return server->body_is_omitting_force_integration(p_body);
}

bool PhysicsServer2D::body_collide_shape(RID p_body, int p_body_shape, RID p_shape, const Transform2D& p_shape_xform, const Vector2& p_motion, Vector2* r_results, int p_result_max, int& r_result_count)
{
	ERR_FAIL_COND_V(!is_initialized(), false);
	return server->body_collide_shape(p_body, p_body_shape, p_shape, p_shape_xform, p_motion, r_results, p_result_max, r_result_count);
}

void PhysicsServer2D::body_set_pickable(RID p_body, bool p_pickable)
{
	ERR_FAIL_COND(!is_initialized());
	server->body_set_pickable(p_body, p_pickable);
}

PhysicsDirectBodyState2D* PhysicsServer2D::body_get_direct_state(RID p_body)
{
	ERR_FAIL_COND_V(!is_initialized(), nullptr);
	return server->body_get_direct_state(p_body);
}

bool PhysicsServer2D::body_test_motion(RID p_body, const PS2DT::MotionParameters& p_parameters, PS2DT::MotionResult* r_result)
{
	ERR_FAIL_COND_V(!is_initialized(), false);
	return server->body_test_motion(p_body, p_parameters, r_result);
}

RID PhysicsServer2D::joint_create()
{
	ERR_FAIL_COND_V(!is_initialized(), RID());
	return server->joint_create();
}

void PhysicsServer2D::joint_clear(RID p_joint)
{
	ERR_FAIL_COND(!is_initialized());
	server->joint_clear(p_joint);
}

void PhysicsServer2D::joint_set_param(RID p_joint, PS2DE::JointParam p_param, real_t p_value)
{
	ERR_FAIL_COND(!is_initialized());
	server->joint_set_param(p_joint, p_param, p_value);
}

real_t PhysicsServer2D::joint_get_param(RID p_joint, PS2DE::JointParam p_param)
{
	ERR_FAIL_COND_V(!is_initialized(), 0);
	return server->joint_get_param(p_joint, p_param);
}

void PhysicsServer2D::joint_disable_collisions_between_bodies(RID p_joint, const bool p_disable)
{
	ERR_FAIL_COND(!is_initialized());
	server->joint_disable_collisions_between_bodies(p_joint, p_disable);
}

bool PhysicsServer2D::joint_is_disabled_collisions_between_bodies(RID p_joint)
{
	ERR_FAIL_COND_V(!is_initialized(), false);
	return server->joint_is_disabled_collisions_between_bodies(p_joint);
}

void PhysicsServer2D::joint_make_pin(RID p_joint, const Vector2& p_anchor, RID p_body_a, RID p_body_b)
{
	ERR_FAIL_COND(!is_initialized());
	server->joint_make_pin(p_joint, p_anchor, p_body_a, p_body_b);
}

void PhysicsServer2D::joint_make_groove(RID p_joint, const Vector2& p_a_groove1, const Vector2& p_a_groove2, const Vector2& p_b_anchor, RID p_body_a, RID p_body_b)
{
	ERR_FAIL_COND(!is_initialized());
	server->joint_make_groove(p_joint, p_a_groove1, p_a_groove2, p_b_anchor, p_body_a, p_body_b);
}

void PhysicsServer2D::joint_make_damped_spring(RID p_joint, const Vector2& p_anchor_a, const Vector2& p_anchor_b, RID p_body_a, RID p_body_b)
{
	ERR_FAIL_COND(!is_initialized());
	server->joint_make_damped_spring(p_joint, p_anchor_a, p_anchor_b, p_body_a, p_body_b);
}

void PhysicsServer2D::pin_joint_set_param(RID p_joint, PS2DE::PinJointParam p_param, real_t p_value)
{
	ERR_FAIL_COND(!is_initialized());
	server->pin_joint_set_param(p_joint, p_param, p_value);
}

real_t PhysicsServer2D::pin_joint_get_param(RID p_joint, PS2DE::PinJointParam p_param)
{
	ERR_FAIL_COND_V(!is_initialized(), 0);
	return server->pin_joint_get_param(p_joint, p_param);
}

void PhysicsServer2D::pin_joint_set_flag(RID p_joint, PS2DE::PinJointFlag p_flag, bool p_enabled)
{
	ERR_FAIL_COND(!is_initialized());
	server->pin_joint_set_flag(p_joint, p_flag, p_enabled);
}

bool PhysicsServer2D::pin_joint_get_flag(RID p_joint, PS2DE::PinJointFlag p_flag)
{
	ERR_FAIL_COND_V(!is_initialized(), false);
	return server->pin_joint_get_flag(p_joint, p_flag);
}

void PhysicsServer2D::damped_spring_joint_set_param(RID p_joint, PS2DE::DampedSpringParam p_param, real_t p_value)
{
	ERR_FAIL_COND(!is_initialized());
	server->damped_spring_joint_set_param(p_joint, p_param, p_value);
}

real_t PhysicsServer2D::damped_spring_joint_get_param(RID p_joint, PS2DE::DampedSpringParam p_param)
{
	ERR_FAIL_COND_V(!is_initialized(), 0);
	return server->damped_spring_joint_get_param(p_joint, p_param);
}

PS2DE::JointType PhysicsServer2D::joint_get_type(RID p_joint)
{
	ERR_FAIL_COND_V(!is_initialized(), PS2DE::JointType());
	return server->joint_get_type(p_joint);
}

void PhysicsServer2D::free_rid(RID p_rid)
{
	ERR_FAIL_COND(!is_initialized());
	server->free_rid(p_rid);
}

void PhysicsServer2D::set_active(bool p_active)
{
	ERR_FAIL_COND(!is_initialized());
	server->set_active(p_active);
}

void PhysicsServer2D::init()
{
	ERR_FAIL_COND(!is_initialized());
	server->init();
}

void PhysicsServer2D::step(real_t p_step)
{
	ERR_FAIL_COND(!is_initialized());
	server->step(p_step);
}

void PhysicsServer2D::sync()
{
	ERR_FAIL_COND(!is_initialized());
	server->sync();
}

void PhysicsServer2D::flush_queries()
{
	ERR_FAIL_COND(!is_initialized());
	server->flush_queries();
}

void PhysicsServer2D::end_sync()
{
	ERR_FAIL_COND(!is_initialized());
	server->end_sync();
}

void PhysicsServer2D::finish()
{
	ERR_FAIL_COND(!is_initialized());
	server->finish();
}

bool PhysicsServer2D::is_flushing_queries()
{
	ERR_FAIL_COND_V(!is_initialized(), false);
	return server->is_flushing_queries();
}

int PhysicsServer2D::get_process_info(PS2DE::ProcessInfo p_info)
{
	ERR_FAIL_COND_V(!is_initialized(), 0);
	return server->get_process_info(p_info);
}

#else // !MODULE_GODOT_PHYSICS_2D_ENABLED

RID PhysicsServer2D::world_boundary_shape_create() { return RID(); }
RID PhysicsServer2D::separation_ray_shape_create() { return RID(); }
RID PhysicsServer2D::segment_shape_create() { return RID(); }
RID PhysicsServer2D::circle_shape_create() { return RID(); }
RID PhysicsServer2D::rectangle_shape_create() { return RID(); }
RID PhysicsServer2D::capsule_shape_create() { return RID(); }
RID PhysicsServer2D::convex_polygon_shape_create() { return RID(); }
RID PhysicsServer2D::concave_polygon_shape_create() { return RID(); }
void PhysicsServer2D::shape_set_custom_solver_bias(RID p_shape, real_t p_bias) {}
PS2DE::ShapeType PhysicsServer2D::shape_get_type(RID p_shape) { return PS2DE::SHAPE_CUSTOM; }
real_t PhysicsServer2D::shape_get_custom_solver_bias(RID p_shape) { return 0; }
bool PhysicsServer2D::shape_collide(RID p_shape_A, const Transform2D& p_xform_A, const Vector2& p_motion_A, RID p_shape_B, const Transform2D& p_xform_B, const Vector2& p_motion_B, Vector2* r_results, int p_result_max, int& r_result_count) { r_result_count = 0; return false; }
RID PhysicsServer2D::space_create() { return RID(); }
void PhysicsServer2D::space_set_active(RID p_space, bool p_active) {}
bool PhysicsServer2D::space_is_active(RID p_space) { return false; }
void PhysicsServer2D::space_set_param(RID p_space, PS2DE::SpaceParameter p_param, real_t p_value) {}
real_t PhysicsServer2D::space_get_param(RID p_space, PS2DE::SpaceParameter p_param) { return 0; }
PhysicsDirectSpaceState2D* PhysicsServer2D::space_get_direct_state(RID p_space) { return nullptr; }
void PhysicsServer2D::space_set_debug_contacts(RID p_space, int p_max_contacts) {}
Vector<Vector2> PhysicsServer2D::space_get_contacts(RID p_space) { return Vector<Vector2>(); }
int PhysicsServer2D::space_get_contact_count(RID p_space) { return 0; }
RID PhysicsServer2D::area_create() { return RID(); }
void PhysicsServer2D::area_set_space(RID p_area, RID p_space) {}
RID PhysicsServer2D::area_get_space(RID p_area) { return RID(); }
void PhysicsServer2D::area_add_shape(RID p_area, RID p_shape, const Transform2D& p_transform, bool p_disabled) {}
void PhysicsServer2D::area_set_shape(RID p_area, int p_shape_idx, RID p_shape) {}
void PhysicsServer2D::area_set_shape_transform(RID p_area, int p_shape_idx, const Transform2D& p_transform) {}
int PhysicsServer2D::area_get_shape_count(RID p_area) { return 0; }
RID PhysicsServer2D::area_get_shape(RID p_area, int p_shape_idx) { return RID(); }
Transform2D PhysicsServer2D::area_get_shape_transform(RID p_area, int p_shape_idx) { return Transform2D(); }
void PhysicsServer2D::area_remove_shape(RID p_area, int p_shape_idx) {}
void PhysicsServer2D::area_clear_shapes(RID p_area) {}
void PhysicsServer2D::area_set_shape_disabled(RID p_area, int p_shape, bool p_disabled) {}
void PhysicsServer2D::area_set_transform(RID p_area, const Transform2D& p_transform) {}
Transform2D PhysicsServer2D::area_get_transform(RID p_area) { return Transform2D(); }
void PhysicsServer2D::area_set_collision_layer(RID p_area, uint32_t p_layer) {}
uint32_t PhysicsServer2D::area_get_collision_layer(RID p_area) { return 0; }
void PhysicsServer2D::area_set_collision_mask(RID p_area, uint32_t p_mask) {}
uint32_t PhysicsServer2D::area_get_collision_mask(RID p_area) { return 0; }
void PhysicsServer2D::area_set_monitorable(RID p_area, bool p_monitorable) {}
void PhysicsServer2D::area_set_pickable(RID p_area, bool p_pickable) {}
RID PhysicsServer2D::body_create() { return RID(); }
void PhysicsServer2D::body_set_space(RID p_body, RID p_space) {}
RID PhysicsServer2D::body_get_space(RID p_body) { return RID(); }
void PhysicsServer2D::body_set_mode(RID p_body, PS2DE::BodyMode p_mode) {}
PS2DE::BodyMode PhysicsServer2D::body_get_mode(RID p_body) { return PS2DE::BODY_MODE_STATIC; }
void PhysicsServer2D::body_add_shape(RID p_body, RID p_shape, const Transform2D& p_transform, bool p_disabled) {}
void PhysicsServer2D::body_set_shape(RID p_body, int p_shape_idx, RID p_shape) {}
void PhysicsServer2D::body_set_shape_transform(RID p_body, int p_shape_idx, const Transform2D& p_transform) {}
int PhysicsServer2D::body_get_shape_count(RID p_body) { return 0; }
RID PhysicsServer2D::body_get_shape(RID p_body, int p_shape_idx) { return RID(); }
Transform2D PhysicsServer2D::body_get_shape_transform(RID p_body, int p_shape_idx) { return Transform2D(); }
void PhysicsServer2D::body_set_shape_disabled(RID p_body, int p_shape, bool p_disabled) {}
void PhysicsServer2D::body_set_shape_as_one_way_collision(RID p_body, int p_shape, bool p_enabled, real_t p_margin, const Vector2& p_direction) {}
void PhysicsServer2D::body_remove_shape(RID p_body, int p_shape_idx) {}
void PhysicsServer2D::body_clear_shapes(RID p_body) {}
void PhysicsServer2D::body_set_continuous_collision_detection_mode(RID p_body, PS2DE::CCDMode p_mode) {}
PS2DE::CCDMode PhysicsServer2D::body_get_continuous_collision_detection_mode(RID p_body) { return PS2DE::CCD_MODE_DISABLED; }
void PhysicsServer2D::body_set_collision_layer(RID p_body, uint32_t p_layer) {}
uint32_t PhysicsServer2D::body_get_collision_layer(RID p_body) { return 0; }
void PhysicsServer2D::body_set_collision_mask(RID p_body, uint32_t p_mask) {}
uint32_t PhysicsServer2D::body_get_collision_mask(RID p_body) { return 0; }
void PhysicsServer2D::body_set_collision_priority(RID p_body, real_t p_priority) {}
real_t PhysicsServer2D::body_get_collision_priority(RID p_body) { return 0; }
void PhysicsServer2D::body_reset_mass_properties(RID p_body) {}
void PhysicsServer2D::body_apply_central_impulse(RID p_body, const Vector2& p_impulse) {}
void PhysicsServer2D::body_apply_torque_impulse(RID p_body, real_t p_torque) {}
void PhysicsServer2D::body_apply_impulse(RID p_body, const Vector2& p_impulse, const Vector2& p_position) {}
void PhysicsServer2D::body_apply_central_force(RID p_body, const Vector2& p_force) {}
void PhysicsServer2D::body_apply_force(RID p_body, const Vector2& p_force, const Vector2& p_position) {}
void PhysicsServer2D::body_apply_torque(RID p_body, real_t p_torque) {}
void PhysicsServer2D::body_add_constant_central_force(RID p_body, const Vector2& p_force) {}
void PhysicsServer2D::body_add_constant_force(RID p_body, const Vector2& p_force, const Vector2& p_position) {}
void PhysicsServer2D::body_add_constant_torque(RID p_body, real_t p_torque) {}
void PhysicsServer2D::body_set_constant_force(RID p_body, const Vector2& p_force) {}
Vector2 PhysicsServer2D::body_get_constant_force(RID p_body) { return Vector2(); }
void PhysicsServer2D::body_set_constant_torque(RID p_body, real_t p_torque) {}
real_t PhysicsServer2D::body_get_constant_torque(RID p_body) { return 0; }
void PhysicsServer2D::body_set_axis_velocity(RID p_body, const Vector2& p_axis_velocity) {}
void PhysicsServer2D::body_add_collision_exception(RID p_body, RID p_body_b) {}
void PhysicsServer2D::body_remove_collision_exception(RID p_body, RID p_body_b) {}
void PhysicsServer2D::body_get_collision_exceptions(RID p_body, List<RID>* p_exceptions) {}
void PhysicsServer2D::body_set_max_contacts_reported(RID p_body, int p_contacts) {}
int PhysicsServer2D::body_get_max_contacts_reported(RID p_body) { return 0; }
void PhysicsServer2D::body_set_contacts_reported_depth_threshold(RID p_body, real_t p_threshold) {}
real_t PhysicsServer2D::body_get_contacts_reported_depth_threshold(RID p_body) { return 0; }
void PhysicsServer2D::body_set_omit_force_integration(RID p_body, bool p_omit) {}
bool PhysicsServer2D::body_is_omitting_force_integration(RID p_body) { return false; }
bool PhysicsServer2D::body_collide_shape(RID p_body, int p_body_shape, RID p_shape, const Transform2D& p_shape_xform, const Vector2& p_motion, Vector2* r_results, int p_result_max, int& r_result_count) { r_result_count = 0; return false; }
void PhysicsServer2D::body_set_pickable(RID p_body, bool p_pickable) {}
PhysicsDirectBodyState2D* PhysicsServer2D::body_get_direct_state(RID p_body) { return nullptr; }
bool PhysicsServer2D::body_test_motion(RID p_body, const PS2DT::MotionParameters& p_parameters, PS2DT::MotionResult* r_result) { return false; }
RID PhysicsServer2D::joint_create() { return RID(); }
void PhysicsServer2D::joint_clear(RID p_joint) {}
void PhysicsServer2D::joint_set_param(RID p_joint, PS2DE::JointParam p_param, real_t p_value) {}
real_t PhysicsServer2D::joint_get_param(RID p_joint, PS2DE::JointParam p_param) { return 0; }
void PhysicsServer2D::joint_disable_collisions_between_bodies(RID p_joint, const bool p_disable) {}
bool PhysicsServer2D::joint_is_disabled_collisions_between_bodies(RID p_joint) { return false; }
void PhysicsServer2D::joint_make_pin(RID p_joint, const Vector2& p_anchor, RID p_body_a, RID p_body_b) {}
void PhysicsServer2D::joint_make_groove(RID p_joint, const Vector2& p_a_groove1, const Vector2& p_a_groove2, const Vector2& p_b_anchor, RID p_body_a, RID p_body_b) {}
void PhysicsServer2D::joint_make_damped_spring(RID p_joint, const Vector2& p_anchor_a, const Vector2& p_anchor_b, RID p_body_a, RID p_body_b) {}
void PhysicsServer2D::pin_joint_set_param(RID p_joint, PS2DE::PinJointParam p_param, real_t p_value) {}
real_t PhysicsServer2D::pin_joint_get_param(RID p_joint, PS2DE::PinJointParam p_param) { return 0; }
void PhysicsServer2D::pin_joint_set_flag(RID p_joint, PS2DE::PinJointFlag p_flag, bool p_enabled) {}
bool PhysicsServer2D::pin_joint_get_flag(RID p_joint, PS2DE::PinJointFlag p_flag) { return false; }
void PhysicsServer2D::damped_spring_joint_set_param(RID p_joint, PS2DE::DampedSpringParam p_param, real_t p_value) {}
real_t PhysicsServer2D::damped_spring_joint_get_param(RID p_joint, PS2DE::DampedSpringParam p_param) { return 0; }
PS2DE::JointType PhysicsServer2D::joint_get_type(RID p_joint) { return PS2DE::JOINT_TYPE_PIN; }
void PhysicsServer2D::free_rid(RID p_rid) {}
void PhysicsServer2D::set_active(bool p_active) {}
void PhysicsServer2D::init() {}
void PhysicsServer2D::step(real_t p_step) {}
void PhysicsServer2D::sync() {}
void PhysicsServer2D::flush_queries() {}
void PhysicsServer2D::end_sync() {}
void PhysicsServer2D::finish() {}
bool PhysicsServer2D::is_flushing_queries() { return false; }
int PhysicsServer2D::get_process_info(PS2DE::ProcessInfo p_info) { return 0; }

#endif // MODULE_GODOT_PHYSICS_2D_ENABLED

#include "servers/display/display_server.h"

#include "core/version_generated.gen.h"

#ifndef MODULE_GODOT_PHYSICS_2D_ENABLED

PhysicsDirectBodyState2D::PhysicsDirectBodyState2D(GodotBody2D* p_body) : body(p_body) {}

Vector2 PhysicsDirectBodyState2D::get_total_gravity() const { return Vector2(); }
real_t PhysicsDirectBodyState2D::get_total_linear_damp() const { return 0.0; }
real_t PhysicsDirectBodyState2D::get_total_angular_damp() const { return 0.0; }

Vector2 PhysicsDirectBodyState2D::get_center_of_mass() const { return Vector2(); }
Vector2 PhysicsDirectBodyState2D::get_center_of_mass_local() const { return Vector2(); }
real_t PhysicsDirectBodyState2D::get_inverse_mass() const { return 0.0; }
real_t PhysicsDirectBodyState2D::get_inverse_inertia() const { return 0.0; }

void PhysicsDirectBodyState2D::set_linear_velocity(const Vector2& p_velocity) {}
Vector2 PhysicsDirectBodyState2D::get_linear_velocity() const { return Vector2(); }

void PhysicsDirectBodyState2D::set_angular_velocity(real_t p_velocity) {}
real_t PhysicsDirectBodyState2D::get_angular_velocity() const { return 0.0; }

void PhysicsDirectBodyState2D::set_transform(const Transform2D& p_transform) {}
Transform2D PhysicsDirectBodyState2D::get_transform() const { return Transform2D(); }

Vector2 PhysicsDirectBodyState2D::get_velocity_at_local_position(const Vector2& p_position) const { return Vector2(); }

void PhysicsDirectBodyState2D::apply_central_impulse(const Vector2& p_impulse) {}
void PhysicsDirectBodyState2D::apply_torque_impulse(real_t p_torque) {}
void PhysicsDirectBodyState2D::apply_impulse(const Vector2& p_impulse, const Vector2& p_position) {}

void PhysicsDirectBodyState2D::apply_central_force(const Vector2& p_force) {}
void PhysicsDirectBodyState2D::apply_force(const Vector2& p_force, const Vector2& p_position) {}
void PhysicsDirectBodyState2D::apply_torque(real_t p_torque) {}

void PhysicsDirectBodyState2D::add_constant_central_force(const Vector2& p_force) {}
void PhysicsDirectBodyState2D::add_constant_force(const Vector2& p_force, const Vector2& p_position) {}
void PhysicsDirectBodyState2D::add_constant_torque(real_t p_torque) {}

void PhysicsDirectBodyState2D::set_constant_force(const Vector2& p_force) {}
Vector2 PhysicsDirectBodyState2D::get_constant_force() const { return Vector2(); }

void PhysicsDirectBodyState2D::set_constant_torque(real_t p_torque) {}
real_t PhysicsDirectBodyState2D::get_constant_torque() const { return 0.0; }

void PhysicsDirectBodyState2D::set_sleep_state(bool p_enable) {}
bool PhysicsDirectBodyState2D::is_sleeping() const { return false; }

void PhysicsDirectBodyState2D::set_collision_layer(uint32_t p_layer) {}
uint32_t PhysicsDirectBodyState2D::get_collision_layer() const { return 0; }

void PhysicsDirectBodyState2D::set_collision_mask(uint32_t p_mask) {}
uint32_t PhysicsDirectBodyState2D::get_collision_mask() const { return 0; }

int PhysicsDirectBodyState2D::get_contact_count() const { return 0; }

Vector2 PhysicsDirectBodyState2D::get_contact_local_position(int p_contact_idx) const { return Vector2(); }
Vector2 PhysicsDirectBodyState2D::get_contact_local_normal(int p_contact_idx) const { return Vector2(); }
int PhysicsDirectBodyState2D::get_contact_local_shape(int p_contact_idx) const { return 0; }
Vector2 PhysicsDirectBodyState2D::get_contact_local_velocity_at_position(int p_contact_idx) const { return Vector2(); }

RID PhysicsDirectBodyState2D::get_contact_collider(int p_contact_idx) const { return RID(); }
Vector2 PhysicsDirectBodyState2D::get_contact_collider_position(int p_contact_idx) const { return Vector2(); }
int PhysicsDirectBodyState2D::get_contact_collider_shape(int p_contact_idx) const { return 0; }
Vector2 PhysicsDirectBodyState2D::get_contact_collider_velocity_at_position(int p_contact_idx) const { return Vector2(); }
Vector2 PhysicsDirectBodyState2D::get_contact_impulse(int p_contact_idx) const { return Vector2(); }

real_t PhysicsDirectBodyState2D::get_step() const { return 0.0; }

void PhysicsDirectBodyState2D::integrate_forces() {}

PhysicsDirectSpaceState2D* PhysicsDirectBodyState2D::get_space_state() { return nullptr; }

#endif // !MODULE_GODOT_PHYSICS_2D_ENABLED

#include "servers/display/display_server.h"

#include "core/version_generated.gen.h"

#ifndef MODULE_GODOT_PHYSICS_2D_ENABLED

PhysicsDirectSpaceState2D::PhysicsDirectSpaceState2D(GodotSpace2D* p_space) : space(p_space) {}

bool PhysicsDirectSpaceState2D::intersect_ray(
	const PS2DT::RayParameters& p_parameters, PS2DT::RayResult& r_result)
{
	return false;
}

int PhysicsDirectSpaceState2D::intersect_point(
	const PS2DT::PointParameters& p_parameters,
	PS2DT::ShapeResult* r_results, int p_result_max)
{
	return 0;
}

int PhysicsDirectSpaceState2D::intersect_shape(
	const PS2DT::ShapeParameters& p_parameters,
	PS2DT::ShapeResult* r_results, int p_result_max)
{
	return 0;
}

bool PhysicsDirectSpaceState2D::cast_motion(
	const PS2DT::ShapeParameters& p_parameters, real_t& p_closest_safe,
	real_t& p_closest_unsafe)
{
	return false;
}

bool PhysicsDirectSpaceState2D::collide_shape(
	const PS2DT::ShapeParameters& p_parameters, Vector2* r_results,
	int p_result_max, int& r_result_count)
{
	r_result_count = 0;
	return false;
}

bool PhysicsDirectSpaceState2D::rest_info(
	const PS2DT::ShapeParameters& p_parameters,
	PS2DT::ShapeRestInfo* r_info)
{
	return false;
}

#endif // !MODULE_GODOT_PHYSICS_2D_ENABLED

#include "servers/display/display_server.h"

#include "servers/display/display_server.h"

#include "servers/display/display_server.h"

#include "core/version_generated.gen.h"

#ifdef MODULE_JOLT_PHYSICS_ENABLED
#include "servers/display/display_server.h"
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

#include "servers/display/display_server.h"

#include "servers/display/display_server.h"

void ps3d_rsh_prepare(PhysicsServer3DRenderingServerHandler& r_h, RID p_mesh_rid, int p_surface)
{
	ps3d_rsh_clear(r_h);

	ERR_FAIL_COND(!p_mesh_rid.is_valid());

	std::get<0>(r_h) = p_mesh_rid;
	std::get<1>(r_h) = p_surface;

	RenderingServerTypes::SurfaceData surface_data = Renderer::mesh_get_surface(std::get<0>(r_h), std::get<1>(r_h));

	uint32_t surface_offsets[RSE::ARRAY_MAX];
	uint32_t vertex_stride;
	uint32_t normal_tangent_stride;
	uint32_t attrib_stride;
	uint32_t skin_stride;
	Renderer::mesh_surface_make_offsets_from_format(surface_data.format,
		surface_data.vertex_count, surface_data.index_count, surface_offsets, vertex_stride,
		normal_tangent_stride, attrib_stride, skin_stride);

	std::get<2>(r_h) = surface_data.vertex_data;
	std::get<3>(r_h) = vertex_stride;
	std::get<4>(r_h) = normal_tangent_stride;
	std::get<5>(r_h) = surface_offsets[RSE::ARRAY_VERTEX];
	std::get<6>(r_h) = surface_offsets[RSE::ARRAY_NORMAL];
}

void ps3d_rsh_clear(PhysicsServer3DRenderingServerHandler& r_h)
{
	std::get<2>(r_h).resize(0);
	std::get<3>(r_h) = 0;
	std::get<4>(r_h) = 0;
	std::get<5>(r_h) = 0;
	std::get<6>(r_h) = 0;
	std::get<1>(r_h) = 0;
	std::get<0>(r_h) = RID();
}

void ps3d_rsh_open(PhysicsServer3DRenderingServerHandler& r_h) { std::get<7>(r_h) = std::get<2>(r_h).ptrw(); }

void ps3d_rsh_close(PhysicsServer3DRenderingServerHandler& r_h) { std::get<7>(r_h) = nullptr; }

void ps3d_rsh_commit_changes(PhysicsServer3DRenderingServerHandler& r_h)
{
	Renderer::mesh_surface_update_vertex_region(std::get<0>(r_h), std::get<1>(r_h), 0, std::get<2>(r_h));
}

void ps3d_rsh_set_vertex(PhysicsServer3DRenderingServerHandler& r_h, int p_vertex_id, const Vector3& p_vertex)
{
	ERR_FAIL_NULL(std::get<7>(r_h));
	float* vertex_buffer =
		reinterpret_cast<float*>(std::get<7>(r_h) + p_vertex_id * std::get<3>(r_h) + std::get<5>(r_h));
	*vertex_buffer++ = (float)p_vertex.x;
	*vertex_buffer++ = (float)p_vertex.y;
	*vertex_buffer++ = (float)p_vertex.z;
}

void ps3d_rsh_set_normal(PhysicsServer3DRenderingServerHandler& r_h, int p_vertex_id, const Vector3& p_normal)
{
	ERR_FAIL_NULL(std::get<7>(r_h));
	Vector2 res = p_normal.octahedron_encode();
	uint32_t value = 0;
	value |= (uint16_t)CLAMP(res.x * 65535, 0, 65535);
	value |= (uint16_t)CLAMP(res.y * 65535, 0, 65535) << 16;
	memcpy(&std::get<7>(r_h)[p_vertex_id * std::get<4>(r_h) + std::get<6>(r_h)], &value, sizeof(uint32_t));
}

void ps3d_rsh_set_aabb(PhysicsServer3DRenderingServerHandler& r_h, const AABB& p_aabb)
{
	Renderer::mesh_set_custom_aabb(std::get<0>(r_h), p_aabb);
}

#include "servers/display/display_server.h"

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

#include "servers/display/display_server.h"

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

#include "servers/display/display_server.h"

#if !defined(NAVIGATION_2D_DISABLED)
#include "servers/display/display_server.h"

#include "servers/display/display_server.h" // IWYU pragma: keep. Needed to bind `Node *` arg.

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

#if !defined(NAVIGATION_3D_DISABLED)
#include "servers/display/display_server.h"

#include "servers/display/display_server.h" // IWYU pragma: keep. Needed to bind `Node *` arg.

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
Ref<StandardMaterial3D> NavigationServer3D::get_debug_navigation_geometry_face_material()
{
	if (debug_navigation_geometry_face_material.is_valid()) {
		return debug_navigation_geometry_face_material;
	}

	Ref<StandardMaterial3D> face_material = Ref<StandardMaterial3D>(memnew(StandardMaterial3D));
	face_material->set_shading_mode(StandardMaterial3D::SHADING_MODE_UNSHADED);
	face_material->set_transparency(StandardMaterial3D::TRANSPARENCY_ALPHA);
	face_material->set_cull_mode(StandardMaterial3D::CULL_DISABLED);
	debug_navigation_geometry_face_material = face_material;

	return debug_navigation_geometry_face_material;
}

Ref<StandardMaterial3D> NavigationServer3D::get_debug_navigation_geometry_edge_material()
{
	if (debug_navigation_geometry_edge_material.is_valid()) {
		return debug_navigation_geometry_edge_material;
	}

	Ref<StandardMaterial3D> line_material = Ref<StandardMaterial3D>(memnew(StandardMaterial3D));
	line_material->set_shading_mode(StandardMaterial3D::SHADING_MODE_UNSHADED);
	debug_navigation_geometry_edge_material = line_material;

	return debug_navigation_geometry_edge_material;
}

Ref<StandardMaterial3D> NavigationServer3D::get_debug_navigation_geometry_face_disabled_material()
{
	if (debug_navigation_geometry_face_disabled_material.is_valid()) {
		return debug_navigation_geometry_face_disabled_material;
	}

	Ref<StandardMaterial3D> face_disabled_material =
		Ref<StandardMaterial3D>(memnew(StandardMaterial3D));
	face_disabled_material->set_shading_mode(StandardMaterial3D::SHADING_MODE_UNSHADED);
	face_disabled_material->set_transparency(StandardMaterial3D::TRANSPARENCY_ALPHA);

	debug_navigation_geometry_face_disabled_material = face_disabled_material;

	return debug_navigation_geometry_face_disabled_material;
}

Ref<StandardMaterial3D> NavigationServer3D::get_debug_navigation_geometry_edge_disabled_material()
{
	if (debug_navigation_geometry_edge_disabled_material.is_valid()) {
		return debug_navigation_geometry_edge_disabled_material;
	}

	Ref<StandardMaterial3D> line_disabled_material =
		Ref<StandardMaterial3D>(memnew(StandardMaterial3D));
	line_disabled_material->set_shading_mode(StandardMaterial3D::SHADING_MODE_UNSHADED);

	debug_navigation_geometry_edge_disabled_material = line_disabled_material;

	return debug_navigation_geometry_edge_disabled_material;
}

Ref<StandardMaterial3D> NavigationServer3D::get_debug_navigation_edge_connections_material()
{
	if (debug_navigation_edge_connections_material.is_valid()) {
		return debug_navigation_edge_connections_material;
	}

	Ref<StandardMaterial3D> edge_connections_material =
		Ref<StandardMaterial3D>(memnew(StandardMaterial3D));
	edge_connections_material->set_shading_mode(StandardMaterial3D::SHADING_MODE_UNSHADED);
	edge_connections_material->set_render_priority(StandardMaterial3D::RENDER_PRIORITY_MAX - 2);

	debug_navigation_edge_connections_material = edge_connections_material;

	return debug_navigation_edge_connections_material;
}

Ref<StandardMaterial3D> NavigationServer3D::get_debug_navigation_link_connections_material()
{
	if (debug_navigation_link_connections_material.is_valid()) {
		return debug_navigation_link_connections_material;
	}

	Ref<StandardMaterial3D> material = Ref<StandardMaterial3D>(memnew(StandardMaterial3D));
	material->set_shading_mode(StandardMaterial3D::SHADING_MODE_UNSHADED);
	material->set_render_priority(StandardMaterial3D::RENDER_PRIORITY_MAX - 2);

	debug_navigation_link_connections_material = material;
	return debug_navigation_link_connections_material;
}

Ref<StandardMaterial3D>
NavigationServer3D::get_debug_navigation_link_connections_disabled_material()
{
	if (debug_navigation_link_connections_disabled_material.is_valid()) {
		return debug_navigation_link_connections_disabled_material;
	}

	Ref<StandardMaterial3D> material = Ref<StandardMaterial3D>(memnew(StandardMaterial3D));
	material->set_shading_mode(StandardMaterial3D::SHADING_MODE_UNSHADED);
	material->set_render_priority(StandardMaterial3D::RENDER_PRIORITY_MAX - 2);

	debug_navigation_link_connections_disabled_material = material;
	return debug_navigation_link_connections_disabled_material;
}

Ref<StandardMaterial3D> NavigationServer3D::get_debug_navigation_agent_path_line_material()
{
	if (debug_navigation_agent_path_line_material.is_valid()) {
		return debug_navigation_agent_path_line_material;
	}

	Ref<StandardMaterial3D> material = Ref<StandardMaterial3D>(memnew(StandardMaterial3D));
	material->set_shading_mode(StandardMaterial3D::SHADING_MODE_UNSHADED);

	material->set_render_priority(StandardMaterial3D::RENDER_PRIORITY_MAX - 2);

	debug_navigation_agent_path_line_material = material;
	return debug_navigation_agent_path_line_material;
}

Ref<StandardMaterial3D> NavigationServer3D::get_debug_navigation_agent_path_point_material()
{
	if (debug_navigation_agent_path_point_material.is_valid()) {
		return debug_navigation_agent_path_point_material;
	}

	Ref<StandardMaterial3D> material = Ref<StandardMaterial3D>(memnew(StandardMaterial3D));
	material->set_point_size(debug_navigation_agent_path_point_size);
	material->set_render_priority(StandardMaterial3D::RENDER_PRIORITY_MAX - 2);

	debug_navigation_agent_path_point_material = material;
	return debug_navigation_agent_path_point_material;
}

Ref<StandardMaterial3D> NavigationServer3D::get_debug_navigation_avoidance_agents_radius_material()
{
	if (debug_navigation_avoidance_agents_radius_material.is_valid()) {
		return debug_navigation_avoidance_agents_radius_material;
	}

	Ref<StandardMaterial3D> material = Ref<StandardMaterial3D>(memnew(StandardMaterial3D));
	material->set_transparency(StandardMaterial3D::TRANSPARENCY_ALPHA);
	material->set_cull_mode(StandardMaterial3D::CULL_DISABLED);
	material->set_render_priority(StandardMaterial3D::RENDER_PRIORITY_MIN + 2);

	debug_navigation_avoidance_agents_radius_material = material;
	return debug_navigation_avoidance_agents_radius_material;
}

Ref<StandardMaterial3D>
NavigationServer3D::get_debug_navigation_avoidance_obstacles_radius_material()
{
	if (debug_navigation_avoidance_obstacles_radius_material.is_valid()) {
		return debug_navigation_avoidance_obstacles_radius_material;
	}

	Ref<StandardMaterial3D> material = Ref<StandardMaterial3D>(memnew(StandardMaterial3D));
	material->set_shading_mode(StandardMaterial3D::SHADING_MODE_UNSHADED);
	material->set_transparency(StandardMaterial3D::TRANSPARENCY_ALPHA);
	material->set_cull_mode(StandardMaterial3D::CULL_DISABLED);
	material->set_render_priority(StandardMaterial3D::RENDER_PRIORITY_MIN + 2);

	debug_navigation_avoidance_obstacles_radius_material = material;
	return debug_navigation_avoidance_obstacles_radius_material;
}

Ref<StandardMaterial3D>
NavigationServer3D::get_debug_navigation_avoidance_static_obstacle_pushin_face_material()
{
	if (debug_navigation_avoidance_static_obstacle_pushin_face_material.is_valid()) {
		return debug_navigation_avoidance_static_obstacle_pushin_face_material;
	}

	Ref<StandardMaterial3D> material = Ref<StandardMaterial3D>(memnew(StandardMaterial3D));
	material->set_shading_mode(StandardMaterial3D::SHADING_MODE_UNSHADED);
	material->set_transparency(StandardMaterial3D::TRANSPARENCY_ALPHA);
	material->set_cull_mode(StandardMaterial3D::CULL_DISABLED);
	material->set_render_priority(StandardMaterial3D::RENDER_PRIORITY_MIN + 2);

	debug_navigation_avoidance_static_obstacle_pushin_face_material = material;
	return debug_navigation_avoidance_static_obstacle_pushin_face_material;
}

Ref<StandardMaterial3D>
NavigationServer3D::get_debug_navigation_avoidance_static_obstacle_pushout_face_material()
{
	if (debug_navigation_avoidance_static_obstacle_pushout_face_material.is_valid()) {
		return debug_navigation_avoidance_static_obstacle_pushout_face_material;
	}

	Ref<StandardMaterial3D> material = Ref<StandardMaterial3D>(memnew(StandardMaterial3D));
	material->set_shading_mode(StandardMaterial3D::SHADING_MODE_UNSHADED);
	material->set_transparency(StandardMaterial3D::TRANSPARENCY_ALPHA);
	material->set_cull_mode(StandardMaterial3D::CULL_DISABLED);
	material->set_render_priority(StandardMaterial3D::RENDER_PRIORITY_MIN + 2);

	debug_navigation_avoidance_static_obstacle_pushout_face_material = material;
	return debug_navigation_avoidance_static_obstacle_pushout_face_material;
}

Ref<StandardMaterial3D>
NavigationServer3D::get_debug_navigation_avoidance_static_obstacle_pushin_edge_material()
{
	if (debug_navigation_avoidance_static_obstacle_pushin_edge_material.is_valid()) {
		return debug_navigation_avoidance_static_obstacle_pushin_edge_material;
	}

	Ref<StandardMaterial3D> material = Ref<StandardMaterial3D>(memnew(StandardMaterial3D));
	material->set_shading_mode(StandardMaterial3D::SHADING_MODE_UNSHADED);

	debug_navigation_avoidance_static_obstacle_pushin_edge_material = material;
	return debug_navigation_avoidance_static_obstacle_pushin_edge_material;
}

Ref<StandardMaterial3D>
NavigationServer3D::get_debug_navigation_avoidance_static_obstacle_pushout_edge_material()
{
	if (debug_navigation_avoidance_static_obstacle_pushout_edge_material.is_valid()) {
		return debug_navigation_avoidance_static_obstacle_pushout_edge_material;
	}

	Ref<StandardMaterial3D> material = Ref<StandardMaterial3D>(memnew(StandardMaterial3D));
	material->set_shading_mode(StandardMaterial3D::SHADING_MODE_UNSHADED);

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

#if !defined(XR_DISABLED)
#include "servers/display/display_server.h"
// Inlined servers/xr/xr_server.compat.inc
#ifndef DISABLE_DEPRECATED

#include "servers/display/display_server.h"

void XRServer::_add_tracker_bind_compat_90645(const Ref<XRTracker>& p_tracker)
{
	add_tracker(p_tracker);
}

void XRServer::_remove_tracker_bind_compat_90645(const Ref<XRTracker>& p_tracker)
{
	remove_tracker(p_tracker);
}

Ref<XRTracker> XRServer::_get_tracker_bind_compat_90645(const String& p_name)
{
	return get_tracker(p_name);
}

void XRServer::_bind_compatibility_methods() {}

#endif // DISABLE_DEPRECATED

#include "servers/display/display_server.h"


void XRServer::initialize()
{
	if (data) {
		return;
	}
	data = memnew(Data(make_data()));
}

void XRServer::finalize()
{
	if (!data) {
		return;
	}
	memdelete(data);
	data = nullptr;
}

XRServer::XRMode XRServer::get_xr_mode() { return xr_mode; }

void XRServer::set_xr_mode(XRServer::XRMode p_mode) { xr_mode = p_mode; }

double XRServer::get_world_scale()
{
	ERR_FAIL_NULL_V(data, 1.0);
	if (Renderer::data && Renderer::is_on_render_thread()) {
		// Return the value with which we're currently rendering,
		// if we're on the render thread
		return std::get<2>(*data);
	}
	else {
		// Return our current value
		return std::get<0>(*data);
	}
}

void XRServer::set_world_scale(double p_world_scale)
{
	ERR_FAIL_NULL(data);
	if (p_world_scale < 0.01) {
		p_world_scale = 0.01;
	}
	else if (p_world_scale > 1000.0) {
		p_world_scale = 1000.0;
	}

	std::get<0>(*data) = p_world_scale;
	set_render_world_scale(std::get<0>(*data));
}

void XRServer::_set_render_world_scale(double p_world_scale)
{
	// Must be called from rendering thread!
	ERR_NOT_ON_RENDER_THREAD;

	ERR_FAIL_NULL(data);
	std::get<2>(*data) = p_world_scale;
}

void XRServer::_set_render_world_origin(const Transform3D& p_world_origin)
{
	// Must be called from rendering thread!
	ERR_NOT_ON_RENDER_THREAD;

	ERR_FAIL_NULL(data);
	std::get<3>(*data) = p_world_origin;
}

void XRServer::_set_render_reference_frame(const Transform3D& p_reference_frame)
{
	// Must be called from rendering thread!
	ERR_NOT_ON_RENDER_THREAD;

	ERR_FAIL_NULL(data);
	std::get<4>(*data) = p_reference_frame;
}

Transform3D XRServer::get_reference_frame() { return Transform3D(); }

void XRServer::set_camera_locked_to_origin(bool p_enable)
{
	ERR_FAIL_NULL(data);
	std::get<1>(*data) = p_enable;
}

Ref<XRInterface> XRServer::get_primary_interface()
{
	Ref<XRInterface> xri = memnew(XRInterface);
	return xri;
}

void XRServer::remove_tracker(const Ref<XRTracker>& p_tracker) {}

void XRServer::set_primary_interface(const Ref<XRInterface>& p_primary_interface) {}

void XRServer::add_tracker(const Ref<XRTracker>& p_tracker) {}

Ref<XRTracker> XRServer::get_tracker(const String& p_name)
{
	Ref<XRTracker> xpt = memnew(XRTracker);
	return xpt;
}

void XRServer::set_render_world_scale(double p_scale) {}

void XRServer::remove_interface(const Ref<XRInterface>& p_interface) {}

Transform3D XRServer::get_world_origin() { return Transform3D(); }

void XRServer::set_world_origin(const Transform3D& p_world_origin) {}

void XRServer::_process() {}

void XRServer::clear_reference_frame() {}

void XRServer::add_interface(const Ref<XRInterface>& p_interface) {}

#include "servers/display/display_server.h"

bool XRInterface::is_primary()
{
	ERR_FAIL_COND_V(!XRServer::is_initialized(), false);

	return XRServer::get_primary_interface() == this;
}

void XRInterface::set_primary(bool p_primary)
{
	ERR_FAIL_COND(!XRServer::is_initialized());

	if (p_primary) {
		ERR_FAIL_COND(!is_initialized());

		XRServer::set_primary_interface(this);
	}
	else if (XRServer::get_primary_interface() == this) {
		XRServer::set_primary_interface(nullptr);
	}
}

// query if this interface supports this play area mode
bool XRInterface::supports_play_area_mode(XRInterface::PlayAreaMode p_mode)
{
	return p_mode == XR_PLAY_AREA_UNKNOWN;
}

// get the current play area mode
XRInterface::PlayAreaMode XRInterface::get_play_area_mode() const { return XR_PLAY_AREA_UNKNOWN; }

// change the play area mode, note that this should return false if the mode is not available
bool XRInterface::set_play_area_mode(XRInterface::PlayAreaMode p_mode)
{
	return p_mode == XR_PLAY_AREA_UNKNOWN;
}

// if available, returns an array of vectors denoting the play area the player can move around in
PackedVector3Array XRInterface::get_play_area() const
{
	// Return an empty array by default.
	// Note implementation is responsible for applying our reference frame and world scale to the
	// raw data. `play_area_changed` should be emitted if play area data is available and either the
	// reference frame or world scale changes.
	return PackedVector3Array();
}

/** these will only be implemented on AR interfaces, so we want dummies for VR **/
bool XRInterface::get_anchor_detection_is_enabled() const { return false; }

void XRInterface::set_anchor_detection_is_enabled(bool p_enable) {}

int XRInterface::get_camera_feed_id() { return 0; }

RID XRInterface::get_vrs_texture() { return RID(); }

/** these are optional, so we want dummies **/

RID XRInterface::get_color_texture() { return RID(); }

RID XRInterface::get_depth_texture() { return RID(); }

RID XRInterface::get_velocity_texture() { return RID(); }

RID XRInterface::get_velocity_depth_texture() { return RID(); }

Size2i XRInterface::get_velocity_target_size() { return Size2i(); }

Rect2i XRInterface::get_render_region() { return Rect2i(); }

PackedStringArray XRInterface::get_suggested_tracker_names() const
{
	PackedStringArray arr;

	return arr;
}

PackedStringArray XRInterface::get_suggested_pose_names(const String& p_tracker_name) const
{
	PackedStringArray arr;

	return arr;
}

XRInterface::TrackingStatus XRInterface::get_tracking_status() const { return XR_UNKNOWN_TRACKING; }

void XRInterface::trigger_haptic_pulse(const String& p_action_name,
	const String& p_tracker_name, double p_frequency, double p_amplitude, double p_duration_sec,
	double p_delay_sec)
{
}

String XRInterface::get_name() const { return String(); }

uint32_t XRInterface::get_capabilities() const { return 0; }

bool XRInterface::is_initialized() const { return true; }

bool XRInterface::initialize() { return true; }

void XRInterface::uninitialize() {}

Transform3D XRInterface::get_camera_transform() { return Transform3D(); }

void XRInterface::process() {}

Size2 XRInterface::get_render_target_size() { return Size2(); }

uint32_t XRInterface::get_view_count() { return 0; }

Transform3D XRInterface::get_transform_for_view(uint32_t p_view, const Transform3D& p_cam_transform)
{
	return Transform3D();
}

Projection XRInterface::get_projection_for_view(
	uint32_t p_view, double p_aspect, double p_z_near, double p_z_far)
{
	return Projection();
}

Vector<RenderingServerTypes::BlitToScreen> XRInterface::post_draw_viewport(
	RID p_render_target, const Rect2& p_screen_rect)
{
	return Vector<RenderingServerTypes::BlitToScreen>();
}

// XRVRS

XRVRS::~XRVRS()
{
	if (vrs_texture.is_valid()) {
		ERR_FAIL_NULL(Renderer::data);
		Renderer::free_rid(vrs_texture);
		vrs_texture = RID();
	}
}

float XRVRS::get_vrs_min_radius() const { return vrs_min_radius; }

void XRVRS::set_vrs_min_radius(float p_vrs_min_radius)
{
	if (p_vrs_min_radius < 1.0) {
		WARN_PRINT_ONCE("VRS minimum radius can not be set below 1.0");
		vrs_min_radius = 1.0;
	}
	else if (p_vrs_min_radius > 100.0) {
		WARN_PRINT_ONCE("VRS minimum radius can not be set above 100.0");
		vrs_min_radius = 100.0;
	}
	else {
		vrs_min_radius = p_vrs_min_radius;
		vrs_dirty = true;
	}
}

float XRVRS::get_vrs_strength() const { return vrs_strength; }

void XRVRS::set_vrs_strength(float p_vrs_strength)
{
	if (p_vrs_strength < 0.1) {
		WARN_PRINT_ONCE("VRS strength can not be set below 0.1");
		vrs_strength = 0.1;
	}
	else if (p_vrs_strength > 10.0) {
		WARN_PRINT_ONCE("VRS strength can not be set above 10.0");
		vrs_strength = 10.0;
	}
	else {
		vrs_strength = p_vrs_strength;
		vrs_dirty = true;
	}
}

Rect2i XRVRS::get_vrs_render_region() const { return vrs_render_region; }

void XRVRS::set_vrs_render_region(const Rect2i& p_vrs_render_region)
{
	vrs_render_region = p_vrs_render_region;
	vrs_dirty = true;
}

RID XRVRS::make_vrs_texture(const Size2& p_target_size, const Vector<Vector2>& p_eye_foci)
{
	ERR_FAIL_COND_V(p_eye_foci.is_empty(), RID());

	Size2i texel_size = RD::vrs_get_texel_size();

	// Should return sensible data or graphics API does not support VRS.
	ERR_FAIL_COND_V(texel_size.x < 1 || texel_size.y < 1, RID());

	Size2 vrs_size =
		Size2(0.5 + p_target_size.x / texel_size.x, 0.5 + p_target_size.y / texel_size.y).floor();

	// Make sure we have at least one pixel.
	vrs_size = vrs_size.maxf(1.0);

	float max_radius =
		0.5 * MIN(vrs_size.x, vrs_size.y); // Maximum radius that fits inside of our image
	float min_radius =
		vrs_min_radius * max_radius / 100.0; // Minimum radius as a percentage of our size
	real_t outer_radius = MAX(1.0, (max_radius - min_radius) / vrs_strength);
	Size2 vrs_sizei = vrs_size;

	// Our density map is now unified, with a value of (0.0, 0.0) meaning a 1x1 texel size and
	// (1.0, 1.0) an max texel size. For our standard VRS extension on Vulkan this means a maximum
	// of 8x8. For the density map extension this scales depending on the max texel size.

	if (target_size != vrs_sizei || eye_foci != p_eye_foci || vrs_dirty) {
		// Out with the old.
		if (vrs_texture.is_valid()) {
			Renderer::free_rid(vrs_texture);
			vrs_texture = RID();
		}

		// In with the new.
		Vector<Ref<Image>> images;
		target_size = vrs_sizei;
		eye_foci = p_eye_foci;

		Size2 region_ratio = Size2(1.0, 1.0);
		Point2i region_offset;
		if (vrs_render_region != Rect2i()) {
			region_ratio = (Size2)vrs_render_region.size / p_target_size;
			region_offset = (Point2)vrs_render_region.position / p_target_size * vrs_sizei;
		}

		for (int i = 0; i < eye_foci.size() && i < RendererSceneRender::MAX_RENDER_VIEWS; i++) {
			PackedByteArray data;
			data.resize(vrs_sizei.x * vrs_sizei.y * 2);
			uint8_t* data_ptr = data.ptrw();

			Vector2i view_center;
			view_center.x =
				int(vrs_size.x * (eye_foci[i].x + 1.0) * region_ratio.x * 0.5) + region_offset.x;
			view_center.y =
				int(vrs_size.y * (-eye_foci[i].y + 1.0) * region_ratio.y * 0.5) + region_offset.y;

			int d = 0;
			for (int y = 0; y < vrs_sizei.y; y++) {
				for (int x = 0; x < vrs_sizei.x; x++) {
					Vector2 offset = Vector2(x - view_center.x, y - view_center.y) / region_ratio;
					real_t density = MAX(offset.length() - min_radius, 0.0) / outer_radius;
					data_ptr[d++] = CLAMP(255.0 * density, 0, 255);
					data_ptr[d++] = CLAMP(255.0 * density, 0, 255);
				}
			}
			images.push_back(
				Image::create_from_data(vrs_sizei.x, vrs_sizei.y, false, Image::FORMAT_RG8, data));
		}

		if (images.size() == 1) {
			vrs_texture = Renderer::texture_2d_create(images[0]);
		}
		else {
			vrs_texture = Renderer::texture_2d_layered_create(
				images, RSE::TEXTURE_LAYERED_2D_ARRAY);
		}

		vrs_dirty = false;
	}

	return vrs_texture;
}

#include "servers/display/display_server.h"

// XRPose

void XRPose::set_has_tracking_data(const bool p_has_tracking_data)
{
	has_tracking_data = p_has_tracking_data;
}

bool XRPose::get_has_tracking_data() const { return has_tracking_data; }

void XRPose::set_name(const String& p_name) { name = p_name; }

String XRPose::get_name() const { return name; }

void XRPose::set_transform(const Transform3D p_transform) { transform = p_transform; }

Transform3D XRPose::get_transform() const { return transform; }

Transform3D XRPose::get_adjusted_transform() const
{
	Transform3D adjusted_transform = transform;

	ERR_FAIL_COND_V(!XRServer::is_initialized(), transform);

	// apply world scale
	adjusted_transform.origin *= XRServer::get_world_scale();

	// apply reference frame
	adjusted_transform = XRServer::get_reference_frame() * adjusted_transform;

	return adjusted_transform;
}

void XRPose::set_linear_velocity(const Vector3 p_velocity) { linear_velocity = p_velocity; }

Vector3 XRPose::get_linear_velocity() const { return linear_velocity; }

void XRPose::set_angular_velocity(const Vector3 p_velocity) { angular_velocity = p_velocity; }

Vector3 XRPose::get_angular_velocity() const { return angular_velocity; }

void XRPose::set_tracking_confidence(const XRPose::TrackingConfidence p_tracking_confidence)
{
	tracking_confidence = p_tracking_confidence;
}

XRPose::TrackingConfidence XRPose::get_tracking_confidence() const { return tracking_confidence; }

// XRTracker

XRTracker::BodyData* XRTracker::_ensure_body_data()
{
	if (!body_data) {
		body_data = memnew(BodyData);
	}
	return body_data;
}

XRTracker::HandData* XRTracker::_ensure_hand_data()
{
	if (!hand_data) {
		hand_data = memnew(HandData);
		std::get<0>(*hand_data) = HAND_TRACKING_SOURCE_UNKNOWN;
	}
	return hand_data;
}

void XRTracker::set_tracker_type(XRServer::TrackerType p_type)
{
	type = p_type;
	if (type == XRServer::TRACKER_BODY) {
		_ensure_body_data();
	}
	else if (type == XRServer::TRACKER_HAND) {
		_ensure_hand_data();
		if (tracker_hand == TRACKER_HAND_UNKNOWN) {
			tracker_hand = TRACKER_HAND_LEFT;
		}
	}
}

XRServer::TrackerType XRTracker::get_tracker_type() const { return type; }

void XRTracker::set_tracker_name(const String& p_name)
{
	// Note: this should not be changed after the tracker is registered with the XRServer!
	name = p_name;
}

String XRTracker::get_tracker_name() const { return name; }

void XRTracker::set_tracker_desc(const String& p_desc) { description = p_desc; }

String XRTracker::get_tracker_desc() const { return description; }

void XRTracker::set_tracker_profile(const String& p_profile) { profile = p_profile; }

String XRTracker::get_tracker_profile() const { return profile; }

XRTracker::TrackerHand XRTracker::get_tracker_hand() const { return tracker_hand; }

void XRTracker::set_tracker_hand(const XRTracker::TrackerHand p_hand)
{
	ERR_FAIL_INDEX(p_hand, TRACKER_HAND_MAX);
	if (type == XRServer::TRACKER_BODY) {
		ERR_FAIL_COND_MSG(p_hand != TRACKER_HAND_UNKNOWN, "Body tracker cannot specify hand.");
	}
	else if (type == XRServer::TRACKER_HAND) {
		ERR_FAIL_COND_MSG(p_hand != TRACKER_HAND_LEFT && p_hand != TRACKER_HAND_RIGHT,
			"Hand tracker must specify hand.");
	}
	tracker_hand = p_hand;
}

void XRTracker::set_has_tracking_data(bool p_has_tracking_data)
{
	has_tracking_data = p_has_tracking_data;
}

bool XRTracker::get_has_tracking_data() const { return has_tracking_data; }

bool XRTracker::has_pose(const String& p_action_name) const
{
	return poses.has(p_action_name);
}

Ref<XRPose> XRTracker::get_pose(const String& p_action_name) const
{
	Ref<XRPose> pose;
	if (poses.has(p_action_name)) {
		pose = poses[p_action_name];
	}
	return pose;
}

void XRTracker::invalidate_pose(const String& p_action_name)
{
	if (poses.has(p_action_name)) {
		poses[p_action_name]->set_has_tracking_data(false);
	}
}

void XRTracker::set_pose(const String& p_action_name, const Transform3D& p_transform,
	const Vector3& p_linear_velocity, const Vector3& p_angular_velocity,
	const XRPose::TrackingConfidence p_tracking_confidence)
{
	Ref<XRPose> new_pose;
	if (poses.has(p_action_name)) {
		new_pose = poses[p_action_name];
	}
	else {
		new_pose.instantiate();
		new_pose->set_name(p_action_name);
		poses[p_action_name] = new_pose;
	}

	new_pose->set_has_tracking_data(p_tracking_confidence != XRPose::XR_TRACKING_CONFIDENCE_NONE);
	new_pose->set_transform(p_transform);
	new_pose->set_linear_velocity(p_linear_velocity);
	new_pose->set_angular_velocity(p_angular_velocity);
	new_pose->set_tracking_confidence(p_tracking_confidence);
}

void XRTracker::set_input(const String& p_action_name, bool p_value)
{
	InputValue val;
	val.type = InputValue::INPUT_BOOL;
	val.bool_val = p_value;
	inputs[p_action_name] = val;
}

void XRTracker::set_input(const String& p_action_name, float p_value)
{
	InputValue val;
	val.type = InputValue::INPUT_FLOAT;
	val.float_val = p_value;
	inputs[p_action_name] = val;
}

void XRTracker::set_input(const String& p_action_name, const Vector2& p_value)
{
	InputValue val;
	val.type = InputValue::INPUT_VECTOR2;
	val.vec2_val[0] = p_value.x;
	val.vec2_val[1] = p_value.y;
	inputs[p_action_name] = val;
}

XRTracker::InputValue XRTracker::get_input(const String& p_action_name) const
{
	if (inputs.has(p_action_name)) {
		return inputs[p_action_name];
	}
	return InputValue();
}

bool XRTracker::is_button_pressed(const String& p_action_name) const
{
	const InputValue* val = inputs.getptr(p_action_name);
	if (!val) {
		return false;
	}
	if (val->type == InputValue::INPUT_BOOL) {
		return val->bool_val;
	}
	if (val->type == InputValue::INPUT_FLOAT) {
		return val->float_val > 0.0f;
	}
	return false;
}

float XRTracker::get_input_float(const String& p_action_name) const
{
	const InputValue* val = inputs.getptr(p_action_name);
	if (!val) {
		return 0.0f;
	}
	if (val->type == InputValue::INPUT_FLOAT) {
		return val->float_val;
	}
	if (val->type == InputValue::INPUT_BOOL) {
		return val->bool_val ? 1.0f : 0.0f;
	}
	return 0.0f;
}

Vector2 XRTracker::get_input_vector2(const String& p_action_name) const
{
	const InputValue* val = inputs.getptr(p_action_name);
	if (val && val->type == InputValue::INPUT_VECTOR2) {
		return Vector2(val->vec2_val[0], val->vec2_val[1]);
	}
	return Vector2();
}

void XRTracker::set_body_flags(uint32_t p_body_flags)
{
	_ensure_body_data()->first = p_body_flags;
}

uint32_t XRTracker::get_body_flags() const
{
	return body_data ? body_data->first : 0;
}

void XRTracker::set_joint_flags(Joint p_joint, uint32_t p_flags)
{
	ERR_FAIL_INDEX(p_joint, JOINT_MAX);
	_ensure_body_data()->second.first[p_joint] = p_flags;
}

uint32_t XRTracker::get_joint_flags(Joint p_joint) const
{
	ERR_FAIL_INDEX_V(p_joint, JOINT_MAX, uint32_t());
	return body_data ? body_data->second.first[p_joint] : 0;
}

void XRTracker::set_joint_transform(Joint p_joint, const Transform3D& p_transform)
{
	ERR_FAIL_INDEX(p_joint, JOINT_MAX);
	_ensure_body_data()->second.second[p_joint] = p_transform;
}

Transform3D XRTracker::get_joint_transform(Joint p_joint) const
{
	ERR_FAIL_INDEX_V(p_joint, JOINT_MAX, Transform3D());
	return body_data ? body_data->second.second[p_joint] : Transform3D();
}

void XRTracker::set_hand_tracking_source(HandTrackingSource p_source)
{
	std::get<0>(*(_ensure_hand_data())) = p_source;
}

XRTracker::HandTrackingSource XRTracker::get_hand_tracking_source() const
{
	return hand_data ? std::get<0>(*hand_data) : HAND_TRACKING_SOURCE_UNKNOWN;
}

void XRTracker::set_hand_joint_flags(HandJoint p_joint, uint32_t p_flags)
{
	ERR_FAIL_INDEX(p_joint, HAND_JOINT_MAX);
	std::get<1>(*(_ensure_hand_data()))[p_joint] = p_flags;
}

uint32_t XRTracker::get_hand_joint_flags(HandJoint p_joint) const
{
	ERR_FAIL_INDEX_V(p_joint, HAND_JOINT_MAX, uint32_t());
	return hand_data ? std::get<1>(*hand_data)[p_joint] : 0;
}

void XRTracker::set_hand_joint_transform(HandJoint p_joint, const Transform3D& p_transform)
{
	ERR_FAIL_INDEX(p_joint, HAND_JOINT_MAX);
	std::get<2>(*(_ensure_hand_data()))[p_joint] = p_transform;
}

Transform3D XRTracker::get_hand_joint_transform(HandJoint p_joint) const
{
	ERR_FAIL_INDEX_V(p_joint, HAND_JOINT_MAX, Transform3D());
	return hand_data ? std::get<2>(*hand_data)[p_joint] : Transform3D();
}

void XRTracker::set_hand_joint_radius(HandJoint p_joint, float p_radius)
{
	ERR_FAIL_INDEX(p_joint, HAND_JOINT_MAX);
	std::get<3>(*(_ensure_hand_data()))[p_joint] = p_radius;
}

float XRTracker::get_hand_joint_radius(HandJoint p_joint) const
{
	ERR_FAIL_INDEX_V(p_joint, HAND_JOINT_MAX, 0.0f);
	return hand_data ? std::get<3>(*hand_data)[p_joint] : 0.0f;
}

void XRTracker::set_hand_joint_linear_velocity(HandJoint p_joint, const Vector3& p_velocity)
{
	ERR_FAIL_INDEX(p_joint, HAND_JOINT_MAX);
	std::get<4>(*(_ensure_hand_data()))[p_joint] = p_velocity;
}

Vector3 XRTracker::get_hand_joint_linear_velocity(HandJoint p_joint) const
{
	ERR_FAIL_INDEX_V(p_joint, HAND_JOINT_MAX, Vector3());
	return hand_data ? std::get<4>(*hand_data)[p_joint] : Vector3();
}

void XRTracker::set_hand_joint_angular_velocity(HandJoint p_joint, const Vector3& p_velocity)
{
	ERR_FAIL_INDEX(p_joint, HAND_JOINT_MAX);
	std::get<5>(*(_ensure_hand_data()))[p_joint] = p_velocity;
}

Vector3 XRTracker::get_hand_joint_angular_velocity(HandJoint p_joint) const
{
	ERR_FAIL_INDEX_V(p_joint, HAND_JOINT_MAX, Vector3());
	return hand_data ? std::get<5>(*hand_data)[p_joint] : Vector3();
}

float XRTracker::get_blend_shape(BlendShapeEntry p_blend_shape) const
{
	ERR_FAIL_INDEX_V(p_blend_shape, FT_MAX, 0.0f);
	if (blend_shapes.size() != FT_MAX) {
		return 0.0f;
	}
	return blend_shapes[p_blend_shape];
}

void XRTracker::set_blend_shape(BlendShapeEntry p_blend_shape, float p_value)
{
	ERR_FAIL_INDEX(p_blend_shape, FT_MAX);
	if (blend_shapes.size() != FT_MAX) {
		blend_shapes.resize_initialized(FT_MAX);
	}
	blend_shapes.set(p_blend_shape, p_value);
}

PackedFloat32Array XRTracker::get_blend_shapes() const
{
	if (blend_shapes.size() == FT_MAX) {
		return blend_shapes;
	}
	PackedFloat32Array data;
	data.resize_initialized(FT_MAX);
	return data;
}

void XRTracker::set_blend_shapes(const PackedFloat32Array& p_blend_shapes)
{
	ERR_FAIL_COND(p_blend_shapes.size() != FT_MAX);
	blend_shapes = p_blend_shapes;
}

XRTracker::XRTracker(XRServer::TrackerType p_type)
{
	if (p_type != XRServer::TRACKER_UNKNOWN) {
		set_tracker_type(p_type);
	}
}

XRTracker::~XRTracker()
{
	if (body_data) {
		memdelete(body_data);
		body_data = nullptr;
	}
	if (hand_data) {
		memdelete(hand_data);
		hand_data = nullptr;
	}
}
#endif // !defined(XR_DISABLED)

