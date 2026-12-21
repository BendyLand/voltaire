/**************************************************************************/
/*  physics_2d_joints_raycast.cc                                          */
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
#include "core/io/resource_io.hh"
#include "core/io/net_socket.hh"
#include "core/io/ip.hh"
#include "servers/display/display_server.hh"

#ifndef PHYSICS_2D_DISABLED

// ---------------------------------------------------------------------------
// GodotCollisionSolver2D, GodotConstraint2D & GodotJoint2D
// ---------------------------------------------------------------------------

// SAT contact-collector callback context and separating-axis cache.
struct _CollectorCallback2D {
	GodotCollisionSolver2D::CallbackResult callback = nullptr;
	void *userdata = nullptr;
	bool swap = false;
	bool collided = false;
	Vector2 normal;
	Vector2 *sep_axis = nullptr;
};

_FORCE_INLINE_ static void _collector_call(_CollectorCallback2D *p_cb, const Vector2 &p_point_A, const Vector2 &p_point_B) {
	if (p_cb->swap) {
		p_cb->callback(p_point_B, p_point_A, p_cb->userdata);
	} else {
		p_cb->callback(p_point_A, p_point_B, p_cb->userdata);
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

	Vector2 n = p_collector->normal;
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
		p_collector->swap = !p_collector->swap;
		p_collector->normal = -p_collector->normal;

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
		if (callback && callback->sep_axis && *callback->sep_axis != Vector2()) {
			return test_axis(*callback->sep_axis);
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
			if (callback && callback->sep_axis) {
				*callback->sep_axis = axis;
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
			callback->collided = true;

			if (!callback->callback) {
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
			callback->normal = best_axis;
			_generate_contacts_from_supports(supports_A, support_count_A, supports_B, support_count_B, callback);

			if (callback->sep_axis && *callback->sep_axis != Vector2()) {
				*callback->sep_axis = Vector2(); //invalidate previous axis (no test)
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
	callback.callback = p_result_callback;
	callback.swap = p_swap;
	callback.userdata = p_userdata;
	callback.collided = false;
	callback.sep_axis = sep_axis;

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
		callback.swap = !callback.swap;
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

	return callback.collided;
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

// Broadphase cull callback context for 2D concave polygon collision solving.
struct _ConcaveCollisionInfo2D {
	const Transform2D *transform_A = nullptr;
	const GodotShape2D *shape_A = nullptr;
	const Transform2D *transform_B = nullptr;
	Vector2 motion_A;
	Vector2 motion_B;
	real_t margin_A = 0.0;
	real_t margin_B = 0.0;
	GodotCollisionSolver2D::CallbackResult result_callback = nullptr;
	void *userdata = nullptr;
	bool swap_result = false;
	bool collided = false;
	int aabb_tests = 0;
	int collisions = 0;
	Vector2 *sep_axis = nullptr;
};

bool GodotCollisionSolver2D::concave_callback(void *p_userdata, GodotShape2D *p_convex) {
	_ConcaveCollisionInfo2D &cinfo = *(static_cast<_ConcaveCollisionInfo2D *>(p_userdata));
	cinfo.aabb_tests++;

	bool collided = collision_solver(cinfo.shape_A, *cinfo.transform_A, cinfo.motion_A, p_convex, *cinfo.transform_B, cinfo.motion_B, cinfo.result_callback, cinfo.userdata, cinfo.swap_result, cinfo.sep_axis, cinfo.margin_A, cinfo.margin_B);
	if (!collided) {
		return false;
	}

	cinfo.collided = true;
	cinfo.collisions++;

	// Stop at first collision if contacts are not needed.
	return !cinfo.result_callback;
}

bool GodotCollisionSolver2D::solve_concave(const GodotShape2D *p_shape_A, const Transform2D &p_transform_A, const Vector2 &p_motion_A, const GodotShape2D *p_shape_B, const Transform2D &p_transform_B, const Vector2 &p_motion_B, CallbackResult p_result_callback, void *p_userdata, bool p_swap_result, Vector2 *r_sep_axis, real_t p_margin_A, real_t p_margin_B) {
	_ConcaveCollisionInfo2D cinfo;
	cinfo.transform_A = &p_transform_A;
	cinfo.shape_A = p_shape_A;
	cinfo.transform_B = &p_transform_B;
	cinfo.motion_A = p_motion_A;
	cinfo.result_callback = p_result_callback;
	cinfo.userdata = p_userdata;
	cinfo.swap_result = p_swap_result;
	cinfo.collided = false;
	cinfo.collisions = 0;
	cinfo.sep_axis = r_sep_axis;
	cinfo.margin_A = p_margin_A;
	cinfo.margin_B = p_margin_B;

	cinfo.aabb_tests = 0;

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

	return cinfo.collided;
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
	tuple_get<2>(contact) = local_A;
	tuple_get<3>(contact) = local_B;
	tuple_get<1>(contact) = (p_point_A - p_point_B).normalized();
	tuple_get<14>(contact) = true;

	// Attempt to determine if the contact will be reused.
	real_t recycle_radius_2 = space->get_contact_recycle_radius() * space->get_contact_recycle_radius();

	for (int i = 0; i < contact_count; i++) {
		Contact &c = contacts[i];
		if (tuple_get<2>(c).distance_squared_to(local_A) < (recycle_radius_2) &&
				tuple_get<3>(c).distance_squared_to(local_B) < (recycle_radius_2)) {
			tuple_get<5>(contact) = tuple_get<5>(c);
			tuple_get<6>(contact) = tuple_get<6>(c);
			tuple_get<7>(contact) = tuple_get<7>(c);
			tuple_get<8>(contact) = tuple_get<8>(c);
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
			Vector2 global_A = transform_A.basis_xform(tuple_get<2>(contact));
			Vector2 global_B = transform_B.basis_xform(tuple_get<3>(contact)) + offset_B;

			Vector2 axis = global_A - global_B;
			min_depth = axis.dot(tuple_get<1>(contact));
		}

		for (int i = 0; i < contact_count; i++) {
			const Contact &c = contacts[i];
			Vector2 global_A = transform_A.basis_xform(tuple_get<2>(c));
			Vector2 global_B = transform_B.basis_xform(tuple_get<3>(c)) + offset_B;

			Vector2 axis = global_A - global_B;
			real_t depth = axis.dot(tuple_get<1>(c));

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
		if (!tuple_get<14>(c)) {
			// Was left behind in previous frame.
			erase = true;
		} else {
			tuple_get<14>(c) = false;

			Vector2 global_A = transform_A.basis_xform(tuple_get<2>(c));
			Vector2 global_B = transform_B.basis_xform(tuple_get<3>(c)) + offset_B;
			Vector2 axis = global_A - global_B;
			real_t depth = axis.dot(tuple_get<1>(c));

			if (depth < -max_separation || (global_B + tuple_get<1>(c) * depth - global_A).length_squared() > max_separation2) {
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
				if (tuple_get<1>(c).dot(direction) > -CMP_EPSILON) { // Greater (normal inverted).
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
				if (tuple_get<1>(c).dot(direction) < CMP_EPSILON) { // Less (normal ok).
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
		tuple_get<13>(c) = false;

		Vector2 global_A = transform_A.basis_xform(tuple_get<2>(c));
		Vector2 global_B = transform_B.basis_xform(tuple_get<3>(c)) + offset_B;

		Vector2 axis = global_A - global_B;
		real_t depth = axis.dot(tuple_get<1>(c));

		if (depth <= 0.0) {
			continue;
		}

#ifdef DEBUG_ENABLED
		if (space->is_debugging_contacts()) {
			space->add_debug_contact(global_A + offset_A);
			space->add_debug_contact(global_B + offset_A);
		}
#endif

		tuple_get<15>(c) = global_A - _arr[0]->get_center_of_mass();
		tuple_get<16>(c) = global_B - _arr[1]->get_center_of_mass() - offset_B;

		// Precompute normal mass, tangent mass, and bias.
		real_t rnA = tuple_get<15>(c).dot(tuple_get<1>(c));
		real_t rnB = tuple_get<16>(c).dot(tuple_get<1>(c));
		real_t kNormal = inv_mass_A + inv_mass_B;
		kNormal += inv_inertia_A * (tuple_get<15>(c).dot(tuple_get<15>(c)) - rnA * rnA) + inv_inertia_B * (tuple_get<16>(c).dot(tuple_get<16>(c)) - rnB * rnB);
		tuple_get<9>(c) = 1.0f / kNormal;

		Vector2 tangent = tuple_get<1>(c).orthogonal();
		real_t rtA = tuple_get<15>(c).dot(tangent);
		real_t rtB = tuple_get<16>(c).dot(tangent);
		real_t kTangent = inv_mass_A + inv_mass_B;
		kTangent += inv_inertia_A * (tuple_get<15>(c).dot(tuple_get<15>(c)) - rtA * rtA) + inv_inertia_B * (tuple_get<16>(c).dot(tuple_get<16>(c)) - rtB * rtB);
		tuple_get<10>(c) = 1.0f / kTangent;

		tuple_get<11>(c) = -bias * inv_dt * MIN(0.0f, -depth + max_penetration);
		tuple_get<12>(c) = depth;

		Vector2 P = tuple_get<5>(c) * tuple_get<1>(c) + tuple_get<6>(c) * tangent;

		tuple_get<4>(c) -= P;

		if (report_contacts_only) {
			collided = false;
			continue;
		}

#ifdef ACCUMULATE_IMPULSES
		{
			// Apply normal + friction impulse
			if (collide_A) {
				_arr[0]->apply_impulse(-P, tuple_get<15>(c) + _arr[0]->get_center_of_mass());
			}
			if (collide_B) {
				_arr[1]->apply_impulse(P, tuple_get<16>(c) + _arr[1]->get_center_of_mass());
			}
		}
#endif

		tuple_get<17>(c) = combine_bounce(_arr[0], _arr[1]);
		if (tuple_get<17>(c)) {
			Vector2 crA(-_arr[0]->get_prev_angular_velocity() * tuple_get<15>(c).y, _arr[0]->get_prev_angular_velocity() * tuple_get<15>(c).x);
			Vector2 crB(-_arr[1]->get_prev_angular_velocity() * tuple_get<16>(c).y, _arr[1]->get_prev_angular_velocity() * tuple_get<16>(c).x);
			Vector2 dv = _arr[1]->get_prev_linear_velocity() + crB - _arr[0]->get_prev_linear_velocity() - crA;
			tuple_get<17>(c) = tuple_get<17>(c) * dv.dot(tuple_get<1>(c));
		}

		tuple_get<13>(c) = true;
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

		if (!tuple_get<13>(c)) {
			continue;
		}

		// Relative velocity at contact
		Vector2 crA(-_arr[0]->get_angular_velocity() * tuple_get<15>(c).y, _arr[0]->get_angular_velocity() * tuple_get<15>(c).x);
		Vector2 crB(-_arr[1]->get_angular_velocity() * tuple_get<16>(c).y, _arr[1]->get_angular_velocity() * tuple_get<16>(c).x);
		Vector2 dv = _arr[1]->get_linear_velocity() + crB - _arr[0]->get_linear_velocity() - crA;

		Vector2 crbA(-_arr[0]->get_biased_angular_velocity() * tuple_get<15>(c).y, _arr[0]->get_biased_angular_velocity() * tuple_get<15>(c).x);
		Vector2 crbB(-_arr[1]->get_biased_angular_velocity() * tuple_get<16>(c).y, _arr[1]->get_biased_angular_velocity() * tuple_get<16>(c).x);
		Vector2 dbv = _arr[1]->get_biased_linear_velocity() + crbB - _arr[0]->get_biased_linear_velocity() - crbA;

		real_t vn = dv.dot(tuple_get<1>(c));
		real_t vbn = dbv.dot(tuple_get<1>(c));

		Vector2 tangent = tuple_get<1>(c).orthogonal();
		real_t vt = dv.dot(tangent);

		real_t jbn = (tuple_get<11>(c) - vbn) * tuple_get<9>(c);
		real_t jbnOld = tuple_get<7>(c);
		tuple_get<7>(c) = MAX(jbnOld + jbn, 0.0f);

		Vector2 jb = tuple_get<1>(c) * (tuple_get<7>(c) - jbnOld);

		if (collide_A) {
			_arr[0]->apply_bias_impulse(-jb, tuple_get<15>(c) + _arr[0]->get_center_of_mass(), max_bias_av);
		}
		if (collide_B) {
			_arr[1]->apply_bias_impulse(jb, tuple_get<16>(c) + _arr[1]->get_center_of_mass(), max_bias_av);
		}

		crbA = Vector2(-_arr[0]->get_biased_angular_velocity() * tuple_get<15>(c).y, _arr[0]->get_biased_angular_velocity() * tuple_get<15>(c).x);
		crbB = Vector2(-_arr[1]->get_biased_angular_velocity() * tuple_get<16>(c).y, _arr[1]->get_biased_angular_velocity() * tuple_get<16>(c).x);
		dbv = _arr[1]->get_biased_linear_velocity() + crbB - _arr[0]->get_biased_linear_velocity() - crbA;

		vbn = dbv.dot(tuple_get<1>(c));

		if (Math::abs(-vbn + tuple_get<11>(c)) > MIN_VELOCITY) {
			real_t jbn_com = (-vbn + tuple_get<11>(c)) / (inv_mass_A + inv_mass_B);
			real_t jbnOld_com = tuple_get<8>(c);
			tuple_get<8>(c) = MAX(jbnOld_com + jbn_com, 0.0f);

			Vector2 jb_com = tuple_get<1>(c) * (tuple_get<8>(c) - jbnOld_com);

			if (collide_A) {
				_arr[0]->apply_bias_impulse(-jb_com, _arr[0]->get_center_of_mass(), 0.0f);
			}
			if (collide_B) {
				_arr[1]->apply_bias_impulse(jb_com, _arr[1]->get_center_of_mass(), 0.0f);
			}
		}

		real_t jn = -(tuple_get<17>(c) + vn) * tuple_get<9>(c);
		real_t jnOld = tuple_get<5>(c);
		tuple_get<5>(c) = MAX(jnOld + jn, 0.0f);

		real_t friction = combine_friction(_arr[0], _arr[1]);

		real_t jtMax = friction * tuple_get<5>(c);
		real_t jt = -vt * tuple_get<10>(c);
		real_t jtOld = tuple_get<6>(c);
		tuple_get<6>(c) = CLAMP(jtOld + jt, -jtMax, jtMax);

		Vector2 j = tuple_get<1>(c) * (tuple_get<5>(c) - jnOld) + tangent * (tuple_get<6>(c) - jtOld);

		if (collide_A) {
			_arr[0]->apply_impulse(-j, tuple_get<15>(c) + _arr[0]->get_center_of_mass());
		}
		if (collide_B) {
			_arr[1]->apply_impulse(j, tuple_get<16>(c) + _arr[1]->get_center_of_mass());
		}
		tuple_get<4>(c) -= j;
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

// ---------------------------------------------------------------------------
// GodotJoint2D (Chipmunk-style 2D joint constraints; Copyright (c) 2007 Scott Lembcke)
// ---------------------------------------------------------------------------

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

// ---------------------------------------------------------------------------
// Pin Joint 2D
// ---------------------------------------------------------------------------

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

// ---------------------------------------------------------------------------
// Groove Joint 2D
// ---------------------------------------------------------------------------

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

// ---------------------------------------------------------------------------
// Damped Spring Joint 2D
// ---------------------------------------------------------------------------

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

// ---------------------------------------------------------------------------
// PhysicsServer2D
// ---------------------------------------------------------------------------


#include "core/version_generated.gen.h"

#ifdef MODULE_GODOT_PHYSICS_2D_ENABLED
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

// ---------------------------------------------------------------------------
// RaycastOcclusionCull & VHACD
// ---------------------------------------------------------------------------

#if defined(MODULE_RAYCAST_ENABLED)
#include <embree4/rtcore.h>

#ifdef __SSE2__
#include <pmmintrin.h>
#endif

struct Projection;
using CameraRayTile = RTCRayHit16;

namespace
{
using InstanceID = Pair<RID, RID>;
using Occluder = Pair<Pair<PackedVector3Array, PackedInt32Array>, HashSet<InstanceID>>;
// Embree raycast occluder mesh instance state within a scenario.
struct OccluderInstance
{
	RID occluder;
	LocalVector<uint32_t> indices;
	LocalVector<float> xformed_vertices;
	Transform3D xform;
	bool enabled = true;
	bool removed = false;
};
static OccluderInstance make_occluder_instance()
{
	return OccluderInstance();
}

// Embree raycast occlusion-culling scenario state and dirty instance queues.
struct Scenario
{
	Thread* commit_thread = nullptr;
	bool commit_done = true;
	bool dirty = false;
	RTCScene ebr_scene[2] = {nullptr, nullptr};
	int current_scene_idx = 0;
	HashMap<RID, OccluderInstance> instances;
	HashSet<RID> dirty_instances;
	LocalVector<RID> dirty_instances_array;
	LocalVector<RID> removed_instances;
};
static Scenario make_scenario()
{
	return Scenario();
}
static void scenario_free(Scenario& r_s)
{
	if (r_s.commit_thread) {
		if (r_s.commit_thread->is_started()) {
			r_s.commit_thread->wait_to_finish();
		}
		memdelete(r_s.commit_thread);
		r_s.commit_thread = nullptr;
	}
	for (int i = 0; i < 2; i++) {
		if (r_s.ebr_scene[i]) {
			rtcReleaseScene(r_s.ebr_scene[i]);
			r_s.ebr_scene[i] = nullptr;
		}
	}
}
} // namespace

namespace RaycastOcclusionCull
{
	using HZBuffer = RendererSceneOcclusionCull::HZBuffer;
	// Embree raycast occlusion-culling singleton state.
	struct Data
	{
		RTCDevice ebr_device = nullptr;
		RID_PtrOwner<Occluder> occluder_owner;
		HashMap<RID, Scenario> scenarios;
		HashMap<RID, HZBuffer> buffers;
		RSE::ViewportOcclusionCullingBuildQuality build_quality = RSE::VIEWPORT_OCCLUSION_BUILD_QUALITY_MEDIUM;
		bool jitter_enabled = false;
	};

	inline Data* data = nullptr;

	void initialize();
	void finalize();
	inline bool is_initialized() { return data != nullptr; }

	void _init_embree();
	Vector2 _get_jitter(const Rect2& p_viewport_rect, const Size2i& p_buffer_size);

	bool is_occluder(RID p_rid);
	RID occluder_allocate();
	void occluder_initialize(RID p_occluder);
	void occluder_set_mesh(
		RID p_occluder, const PackedVector3Array& p_vertices, const PackedInt32Array& p_indices);
	void free_occluder(RID p_occluder);

	void add_scenario(RID p_scenario);
	void remove_scenario(RID p_scenario);
	void scenario_set_instance(RID p_scenario, RID p_instance, RID p_occluder,
		const Transform3D& p_xform, bool p_enabled);
	void scenario_remove_instance(RID p_scenario, RID p_instance);

	void add_buffer(RID p_buffer);
	void remove_buffer(RID p_buffer);
	HZBuffer* buffer_get_ptr(RID p_buffer);
	void buffer_set_scenario(RID p_buffer, RID p_scenario);
	void buffer_set_size(RID p_buffer, const Vector2i& p_size);
	void buffer_update(RID p_buffer, const Transform3D& p_cam_transform,
		const Projection& p_cam_projection, bool p_cam_orthogonal);

	RID buffer_get_debug_texture(RID p_buffer);

	void set_build_quality(RSE::ViewportOcclusionCullingBuildQuality p_quality);
} // namespace RaycastOcclusionCull

void RendererSceneOcclusionCull::HZBuffer::clear()
{
	_clear_mips();

	if (camera_rays_unaligned_buffer) {
		memfree(camera_rays_unaligned_buffer);
		camera_rays_unaligned_buffer = nullptr;
		camera_rays = nullptr;
	}
	camera_ray_masks.clear();
	camera_rays_tile_count = 0;
	tile_grid_size = Size2i();
}

void RendererSceneOcclusionCull::HZBuffer::resize(const Size2i& p_size)
{
	if (p_size == Size2i()) {
		clear();
		return;
	}

	if (!sizes.is_empty() && p_size == sizes[0]) {
		return; // Size didn't change
	}

	_resize_mips(p_size);

	tile_grid_size =
		Size2i(Math::ceil(p_size.x / (float)TILE_SIZE), Math::ceil(p_size.y / (float)TILE_SIZE));
	camera_rays_tile_count = tile_grid_size.x * tile_grid_size.y;

	if (camera_rays_unaligned_buffer) {
		memfree(camera_rays_unaligned_buffer);
	}

	const int alignment = 64; // Embree requires ray packets to be 64-aligned
	camera_rays_unaligned_buffer =
		(uint8_t*)memalloc(camera_rays_tile_count * sizeof(CameraRayTile) + alignment);
	camera_rays = (void*)(camera_rays_unaligned_buffer + alignment -
						  (((uint64_t)camera_rays_unaligned_buffer) % alignment));

	camera_ray_masks.resize(camera_rays_tile_count * TILE_RAYS);
	memset(camera_ray_masks.ptr(), ~0, camera_rays_tile_count * TILE_RAYS * sizeof(uint32_t));
}

void RendererSceneOcclusionCull::HZBuffer::_camera_rays_threaded(
	uint32_t p_thread, const CameraRayThreadData* p_data)
{
	uint32_t total_tiles = camera_rays_tile_count;
	uint32_t total_threads = tuple_get<0>(*p_data);
	uint32_t from = p_thread * total_tiles / total_threads;
	uint32_t to = (p_thread + 1 == total_threads) ? total_tiles
												  : ((p_thread + 1) * total_tiles / total_threads);
	_generate_camera_rays(p_data, from, to);
}

void RendererSceneOcclusionCull::HZBuffer::_generate_camera_rays(
	const CameraRayThreadData* p_data, int p_from, int p_to)
{
	const Size2i& buffer_size = sizes[0];
	CameraRayTile* tiles = static_cast<CameraRayTile*>(camera_rays);

	for (int i = p_from; i < p_to; i++) {
		CameraRayTile& tile = tiles[i];
		int tile_x = (i % tile_grid_size.x) * TILE_SIZE;
		int tile_y = (i / tile_grid_size.x) * TILE_SIZE;

		for (int j = 0; j < TILE_RAYS; j++) {
			int x = tile_x + j % TILE_SIZE;
			int y = tile_y + j / TILE_SIZE;

			float u = (float(x) + 0.5f) / buffer_size.x;
			float v = (float(y) + 0.5f) / buffer_size.y;
			Vector3 pixel_pos =
				tuple_get<5>(*p_data) + u * tuple_get<6>(*p_data) + v * tuple_get<7>(*p_data);

			tile.ray.tnear[j] = tuple_get<1>(*p_data);

			Vector3 dir;
			if (tuple_get<8>(*p_data)) {
				dir = tuple_get<3>(*p_data);
				tile.ray.org_x[j] = pixel_pos.x - dir.x * tuple_get<1>(*p_data);
				tile.ray.org_y[j] = pixel_pos.y - dir.y * tuple_get<1>(*p_data);
				tile.ray.org_z[j] = pixel_pos.z - dir.z * tuple_get<1>(*p_data);
			}
			else {
				dir = (pixel_pos - tuple_get<4>(*p_data)).normalized();
				tile.ray.org_x[j] = tuple_get<4>(*p_data).x;
				tile.ray.org_y[j] = tuple_get<4>(*p_data).y;
				tile.ray.org_z[j] = tuple_get<4>(*p_data).z;
				tile.ray.tnear[j] /= dir.dot(tuple_get<3>(*p_data));
			}

			tile.ray.dir_x[j] = dir.x;
			tile.ray.dir_y[j] = dir.y;
			tile.ray.dir_z[j] = dir.z;

			tile.ray.tfar[j] = tuple_get<2>(*p_data);
			tile.ray.time[j] = 0.0f;

			tile.ray.flags[j] = 0;
			tile.ray.mask[j] = ~0U;
			tile.hit.geomID[j] = RTC_INVALID_GEOMETRY_ID;
		}
	}
}

void RendererSceneOcclusionCull::HZBuffer::sort_rays(const Vector3& p_camera_dir, bool p_orthogonal)
{
	ERR_FAIL_COND(is_empty());

	const CameraRayTile* tiles = static_cast<const CameraRayTile*>(camera_rays);
	Size2i buffer_size = sizes[0];
	for (int i = 0; i < tile_grid_size.y; i++) {
		for (int j = 0; j < tile_grid_size.x; j++) {
			for (int tile_i = 0; tile_i < TILE_SIZE; tile_i++) {
				for (int tile_j = 0; tile_j < TILE_SIZE; tile_j++) {
					int x = j * TILE_SIZE + tile_j;
					int y = i * TILE_SIZE + tile_i;
					if (x >= buffer_size.x || y >= buffer_size.y) {
						continue;
					}
					int k = tile_i * TILE_SIZE + tile_j;
					int tile_index = i * tile_grid_size.x + j;

					mips[0][y * buffer_size.x + x] = tiles[tile_index].ray.tfar[k];
				}
			}
		}
	}
}

void RendererSceneOcclusionCull::HZBuffer::update_camera_rays(
	const Transform3D&, const Vector3&, const Vector2&, real_t, bool)
{
}

RendererSceneOcclusionCull::HZBuffer::~HZBuffer()
{
	if (camera_rays_unaligned_buffer) {
		memfree(camera_rays_unaligned_buffer);
	}
}

bool RaycastOcclusionCull::is_occluder(RID p_rid)
{
	ERR_FAIL_NULL_V(data, false);
	return data->occluder_owner.owns(p_rid);
}

RID RaycastOcclusionCull::occluder_allocate()
{
	ERR_FAIL_NULL_V(data, RID());
	return data->occluder_owner.allocate_rid();
}

void RaycastOcclusionCull::occluder_initialize(RID p_occluder)
{
	ERR_FAIL_NULL(data);
	Occluder* occluder = memnew(Occluder);
	data->occluder_owner.initialize_rid(p_occluder, occluder);
}

void RaycastOcclusionCull::occluder_set_mesh(
	RID p_occluder, const PackedVector3Array& p_vertices, const PackedInt32Array& p_indices)
{
	ERR_FAIL_NULL(data);
	Occluder* occluder = data->occluder_owner.get_or_null(p_occluder);
	ERR_FAIL_NULL(occluder);

	occluder->first.first = p_vertices;
	occluder->first.second = p_indices;

	for (const InstanceID& E : occluder->second) {
		RID scenario_rid = E.first;
		RID instance_rid = E.second;
		ERR_CONTINUE(!data->scenarios.has(scenario_rid));
		Scenario& scenario = data->scenarios[scenario_rid];
		ERR_CONTINUE(!scenario.instances.has(instance_rid));

		if (!scenario.dirty_instances.has(instance_rid)) {
			scenario.dirty_instances.insert(instance_rid);
			scenario.dirty_instances_array.push_back(instance_rid);
		}
	}
}

void RaycastOcclusionCull::free_occluder(RID p_occluder)
{
	ERR_FAIL_NULL(data);
	Occluder* occluder = data->occluder_owner.get_or_null(p_occluder);
	ERR_FAIL_NULL(occluder);
	memdelete(occluder);
	data->occluder_owner.free(p_occluder);
}

void RaycastOcclusionCull::add_scenario(RID p_scenario)
{
	ERR_FAIL_NULL(data);
	ERR_FAIL_COND(data->scenarios.has(p_scenario));
	data->scenarios[p_scenario] = make_scenario();
}

void RaycastOcclusionCull::remove_scenario(RID p_scenario)
{
	ERR_FAIL_NULL(data);
	Scenario* scenario = data->scenarios.getptr(p_scenario);
	ERR_FAIL_NULL(scenario);
	scenario_free(*scenario);
	data->scenarios.erase(p_scenario);
}

void RaycastOcclusionCull::scenario_set_instance(
	RID p_scenario, RID p_instance, RID p_occluder, const Transform3D& p_xform, bool p_enabled)
{
	ERR_FAIL_NULL(data);
	ERR_FAIL_COND(!data->scenarios.has(p_scenario));
	Scenario& scenario = data->scenarios[p_scenario];

	if (!scenario.instances.has(p_instance)) {
		scenario.instances[p_instance] = make_occluder_instance();
	}

	OccluderInstance& instance = scenario.instances[p_instance];

	bool changed = false;

	if (instance.removed) {
		instance.removed = false;
		scenario.removed_instances.erase(p_instance);
		changed = true;
	}

	if (instance.occluder != p_occluder) {
		Occluder* old_occluder = data->occluder_owner.get_or_null(instance.occluder);
		if (old_occluder) {
			old_occluder->second.erase(InstanceID(p_scenario, p_instance));
		}

		instance.occluder = p_occluder;

		if (p_occluder.is_valid()) {
			Occluder* occluder = data->occluder_owner.get_or_null(p_occluder);
			ERR_FAIL_NULL(occluder);
			occluder->second.insert(InstanceID(p_scenario, p_instance));
		}
		changed = true;
	}

	if (instance.xform != p_xform) {
		scenario.instances[p_instance].xform = p_xform;
		changed = true;
	}

	if (instance.enabled != p_enabled) {
		instance.enabled = p_enabled;
		scenario.dirty = true;
	}

	if (changed && !scenario.dirty_instances.has(p_instance)) {
		scenario.dirty_instances.insert(p_instance);
		scenario.dirty_instances_array.push_back(p_instance);
		scenario.dirty = true;
	}
}

void RaycastOcclusionCull::scenario_remove_instance(RID p_scenario, RID p_instance)
{
	ERR_FAIL_NULL(data);
	ERR_FAIL_COND(!data->scenarios.has(p_scenario));
	Scenario& scenario = data->scenarios[p_scenario];

	if (scenario.instances.has(p_instance)) {
		OccluderInstance& instance = scenario.instances[p_instance];

		if (!instance.removed) {
			Occluder* occluder = data->occluder_owner.get_or_null(instance.occluder);
			if (occluder) {
				occluder->second.erase(InstanceID(p_scenario, p_instance));
			}

			scenario.removed_instances.push_back(p_instance);
			instance.removed = true;
		}
	}
}

void RaycastOcclusionCull::add_buffer(RID p_buffer)
{
	ERR_FAIL_NULL(data);
	ERR_FAIL_COND(data->buffers.has(p_buffer));
	data->buffers[p_buffer];
}

void RaycastOcclusionCull::remove_buffer(RID p_buffer)
{
	ERR_FAIL_NULL(data);
	ERR_FAIL_COND(!data->buffers.has(p_buffer));
	data->buffers.erase(p_buffer);
}

void RaycastOcclusionCull::buffer_set_scenario(RID p_buffer, RID p_scenario)
{
	ERR_FAIL_NULL(data);
	ERR_FAIL_COND(!data->buffers.has(p_buffer));
	ERR_FAIL_COND(p_scenario.is_valid() && !data->scenarios.has(p_scenario));
	data->buffers[p_buffer].scenario_rid = p_scenario;
}

void RaycastOcclusionCull::buffer_set_size(RID p_buffer, const Vector2i& p_size)
{
	ERR_FAIL_NULL(data);
	ERR_FAIL_COND(!data->buffers.has(p_buffer));
	data->buffers[p_buffer].resize(p_size);
}

Vector2 RaycastOcclusionCull::_get_jitter(const Rect2& p_viewport_rect, const Size2i& p_buffer_size)
{
	if (!data || !data->jitter_enabled) {
		return Vector2();
	}

	if ((p_buffer_size.x <= 0) || (p_buffer_size.y <= 0)) {
		return Vector2();
	}

	int32_t frame = Engine::get_frames_drawn();
	frame %= 9;

	Vector2 jitter;

	switch (frame) {
	default:
		break;
	case 1: {
		jitter = Vector2(-1, -1);
	} break;
	case 2: {
		jitter = Vector2(1, -1);
	} break;
	case 3: {
		jitter = Vector2(-1, 1);
	} break;
	case 4: {
		jitter = Vector2(1, 1);
	} break;
	case 5: {
		jitter = Vector2(-0.5f, -0.5f);
	} break;
	case 6: {
		jitter = Vector2(0.5f, -0.5f);
	} break;
	case 7: {
		jitter = Vector2(-0.5f, 0.5f);
	} break;
	case 8: {
		jitter = Vector2(0.5f, 0.5f);
	} break;
	}
	Vector2 half_extents = p_viewport_rect.get_size() * 0.5;
	jitter *=
		Vector2(half_extents.x / (float)p_buffer_size.x, half_extents.y / (float)p_buffer_size.y);
	jitter *= 0.66f;

	return jitter;
}

static Rect2 _get_viewport_rect(const Projection& p_cam_projection)
{
	Size2 half_extents = p_cam_projection.get_viewport_half_extents();
	Point2 bottom_left =
		-half_extents *
		Vector2(p_cam_projection.columns[3][0] * p_cam_projection.columns[3][3] +
					p_cam_projection.columns[2][0] * p_cam_projection.columns[2][3] + 1,
			p_cam_projection.columns[3][1] * p_cam_projection.columns[3][3] +
				p_cam_projection.columns[2][1] * p_cam_projection.columns[2][3] + 1);
	return Rect2(bottom_left, 2 * half_extents);
}

void RaycastOcclusionCull::buffer_update(RID p_buffer, const Transform3D& p_cam_transform,
	const Projection& p_cam_projection, bool p_cam_orthogonal)
{
	ERR_FAIL_NULL(data);
	if (!data->buffers.has(p_buffer)) {
		return;
	}

	HZBuffer& buffer = data->buffers[p_buffer];

	if (buffer.is_empty() || !data->scenarios.has(buffer.scenario_rid)) {
		return;
	}

	Scenario& scenario = data->scenarios[buffer.scenario_rid];
	(void)scenario;

	Rect2 vp_rect = _get_viewport_rect(p_cam_projection);
	Vector2 bottom_left = vp_rect.position;
	bottom_left += _get_jitter(vp_rect, buffer.get_occlusion_buffer_size());
	Vector3 near_bottom_left =
		Vector3(bottom_left.x, bottom_left.y, -p_cam_projection.get_z_near());

	buffer.update_camera_rays(p_cam_transform, near_bottom_left, vp_rect.get_size(),
		p_cam_projection.get_z_far(), p_cam_orthogonal);

	buffer.sort_rays(-p_cam_transform.basis.get_column(2), p_cam_orthogonal);
	buffer.update_mips();
}

RaycastOcclusionCull::HZBuffer* RaycastOcclusionCull::buffer_get_ptr(RID p_buffer)
{
	ERR_FAIL_NULL_V(data, nullptr);
	if (!data->buffers.has(p_buffer)) {
		return nullptr;
	}
	return &data->buffers[p_buffer];
}

RID RaycastOcclusionCull::buffer_get_debug_texture(RID p_buffer)
{
	ERR_FAIL_NULL_V(data, RID());
	ERR_FAIL_COND_V(!data->buffers.has(p_buffer), RID());
	return data->buffers[p_buffer].get_debug_texture();
}

void RaycastOcclusionCull::set_build_quality(RSE::ViewportOcclusionCullingBuildQuality p_quality)
{
	ERR_FAIL_NULL(data);
	if (data->build_quality == p_quality) {
		return;
	}

	data->build_quality = p_quality;

	for (KeyValue<RID, Scenario>& K : data->scenarios) {
		K.value.dirty = true;
	}
}

void RaycastOcclusionCull::_init_embree()
{
	ERR_FAIL_NULL(data);
#ifdef __SSE2__
	_MM_SET_FLUSH_ZERO_MODE(_MM_FLUSH_ZERO_ON);
	_MM_SET_DENORMALS_ZERO_MODE(_MM_DENORMALS_ZERO_ON);
#endif

	String settings = vformat("threads=%d", MAX(1, OS::get_processor_count() - 2));
	data->ebr_device = rtcNewDevice(settings.utf8().ptr());
}

void RaycastOcclusionCull::initialize()
{
	ERR_FAIL_COND(data != nullptr);
	data = memnew(Data);
	data->ebr_device = nullptr;
	data->build_quality = RSE::VIEWPORT_OCCLUSION_BUILD_QUALITY_MEDIUM;
	data->jitter_enabled = false;
	RendererSceneOcclusionCull::is_occluder = &RaycastOcclusionCull::is_occluder;
	RendererSceneOcclusionCull::occluder_allocate = &RaycastOcclusionCull::occluder_allocate;
	RendererSceneOcclusionCull::occluder_initialize = &RaycastOcclusionCull::occluder_initialize;
	RendererSceneOcclusionCull::free_occluder = &RaycastOcclusionCull::free_occluder;
	RendererSceneOcclusionCull::occluder_set_mesh = &RaycastOcclusionCull::occluder_set_mesh;
	RendererSceneOcclusionCull::add_scenario = &RaycastOcclusionCull::add_scenario;
	RendererSceneOcclusionCull::remove_scenario = &RaycastOcclusionCull::remove_scenario;
	RendererSceneOcclusionCull::scenario_set_instance = &RaycastOcclusionCull::scenario_set_instance;
	RendererSceneOcclusionCull::scenario_remove_instance = &RaycastOcclusionCull::scenario_remove_instance;
	RendererSceneOcclusionCull::add_buffer = &RaycastOcclusionCull::add_buffer;
	RendererSceneOcclusionCull::remove_buffer = &RaycastOcclusionCull::remove_buffer;
	RendererSceneOcclusionCull::buffer_get_ptr = &RaycastOcclusionCull::buffer_get_ptr;
	RendererSceneOcclusionCull::buffer_set_scenario = &RaycastOcclusionCull::buffer_set_scenario;
	RendererSceneOcclusionCull::buffer_set_size = &RaycastOcclusionCull::buffer_set_size;
	RendererSceneOcclusionCull::buffer_update = &RaycastOcclusionCull::buffer_update;
	RendererSceneOcclusionCull::buffer_get_debug_texture = &RaycastOcclusionCull::buffer_get_debug_texture;
	RendererSceneOcclusionCull::set_build_quality = &RaycastOcclusionCull::set_build_quality;
}

void RaycastOcclusionCull::finalize()
{
	if (!data) {
		return;
	}

	RendererSceneOcclusionCull::reset();

	for (KeyValue<RID, Scenario>& K : data->scenarios) {
		scenario_free(K.value);
	}
	data->scenarios.clear();
	data->buffers.clear();

	if (data->ebr_device != nullptr) {
		rtcReleaseDevice(data->ebr_device);
		data->ebr_device = nullptr;
	}

	memdelete(data);
	data = nullptr;
}

#ifdef TOOLS_ENABLED

#ifdef __SSE2__
#endif

static float blerp(float c00, float c10, float c01, float c11, float tx, float ty)
{
	return Math::lerp(Math::lerp(c00, c10, tx), Math::lerp(c01, c11, tx), ty);
}

struct LightmapRaycaster::EmbreeState
{
	using AlphaTextureData = Pair<Vector<uint8_t>, Vector2i>;

	static uint8_t sample_alpha(const AlphaTextureData& p_tex, float u, float v)
	{
		float x = u * p_tex.second.x;
		float y = v * p_tex.second.y;
		int xi = (int)x;
		int yi = (int)y;

		uint8_t texels[4];

		for (int i = 0; i < 4; ++i) {
			int sample_x = CLAMP(xi + i % 2, 0, p_tex.second.x - 1);
			int sample_y = CLAMP(yi + i / 2, 0, p_tex.second.y - 1);
			texels[i] = p_tex.first[sample_y * p_tex.second.x + sample_x];
		}

		return Math::round(blerp(texels[0], texels[1], texels[2], texels[3], x - xi, y - yi));
	}

	RTCDevice embree_device = nullptr;
	RTCScene embree_scene = nullptr;

	HashMap<unsigned int, AlphaTextureData> alpha_textures;
	HashSet<int> filter_meshes;

	static void filter_function(const struct RTCFilterFunctionNArguments* p_args)
	{
		RTCHit* hit = (RTCHit*)p_args->hit;

		unsigned int geomID = hit->geomID;
		float u = hit->u;
		float v = hit->v;

		EmbreeState* scene = (EmbreeState*)p_args->geometryUserPtr;
		RTCGeometry geom = rtcGetGeometry(scene->embree_scene, geomID);

		rtcInterpolate0(
			geom, hit->primID, hit->u, hit->v, RTC_BUFFER_TYPE_VERTEX_ATTRIBUTE, 0, &hit->u, 2);

		if (scene->alpha_textures.has(geomID)) {
			const AlphaTextureData& alpha_texture = scene->alpha_textures[geomID];

			if (sample_alpha(alpha_texture, hit->u, hit->v) < 128) {
				p_args->valid[0] = 0;
				return;
			}
		}

		rtcInterpolate0(
			geom, hit->primID, u, v, RTC_BUFFER_TYPE_VERTEX_ATTRIBUTE, 1, &hit->Ng_x, 3);
	}
};

Ref<LightmapRaycaster> LightmapRaycaster::create()
{
	return Ref<LightmapRaycaster>(memnew(LightmapRaycaster));
}

bool LightmapRaycaster::intersect(Ray& r_ray)
{
	RTCRayQueryContext context;
	rtcInitRayQueryContext(&context);
	RTCIntersectArguments args;
	rtcInitIntersectArguments(&args);
	args.context = &context;
	rtcIntersect1(embree_state->embree_scene, (RTCRayHit*)&r_ray, &args);
	return r_ray.geomID != RTC_INVALID_GEOMETRY_ID;
}

void LightmapRaycaster::intersect(Vector<Ray>& r_rays)
{
	Ray* rays = r_rays.ptrw();
	for (int i = 0; i < r_rays.size(); ++i) {
		intersect(rays[i]);
	}
}

void LightmapRaycaster::set_mesh_alpha_texture(Ref<Image> p_alpha_texture, unsigned int p_id)
{
	if (p_alpha_texture.is_valid() && p_alpha_texture->get_size() != Vector2i()) {
		EmbreeState::AlphaTextureData tex(p_alpha_texture->get_data(), p_alpha_texture->get_size());
		embree_state->alpha_textures.insert(p_id, tex);
	}
}

void LightmapRaycaster::add_mesh(const Vector<Vector3>& p_vertices,
	const Vector<Vector3>& p_normals, const Vector<Vector2>& p_uv2s, unsigned int p_id)
{
	RTCGeometry embree_mesh =
		rtcNewGeometry(embree_state->embree_device, RTC_GEOMETRY_TYPE_TRIANGLE);

	rtcSetGeometryVertexAttributeCount(embree_mesh, 2);

	int vertex_count = p_vertices.size();

	ERR_FAIL_COND(vertex_count % 3 != 0);
	ERR_FAIL_COND(vertex_count != p_uv2s.size());
	ERR_FAIL_COND(!p_normals.is_empty() && vertex_count != p_normals.size());

	Vector3* embree_vertices = (Vector3*)rtcSetNewGeometryBuffer(
		embree_mesh, RTC_BUFFER_TYPE_VERTEX, 0, RTC_FORMAT_FLOAT3, sizeof(Vector3), vertex_count);
	memcpy(embree_vertices, p_vertices.ptr(), sizeof(Vector3) * vertex_count);

	Vector2* embree_light_uvs =
		(Vector2*)rtcSetNewGeometryBuffer(embree_mesh, RTC_BUFFER_TYPE_VERTEX_ATTRIBUTE, 0,
			RTC_FORMAT_FLOAT2, sizeof(Vector2), vertex_count);
	memcpy(embree_light_uvs, p_uv2s.ptr(), sizeof(Vector2) * vertex_count);

	uint32_t* embree_triangles = (uint32_t*)rtcSetNewGeometryBuffer(embree_mesh,
		RTC_BUFFER_TYPE_INDEX, 0, RTC_FORMAT_UINT3, sizeof(uint32_t) * 3, vertex_count / 3);
	for (int i = 0; i < vertex_count; i++) {
		embree_triangles[i] = i;
	}

	if (!p_normals.is_empty()) {
		Vector3* embree_normals =
			(Vector3*)rtcSetNewGeometryBuffer(embree_mesh, RTC_BUFFER_TYPE_VERTEX_ATTRIBUTE, 1,
				RTC_FORMAT_FLOAT3, sizeof(Vector3), vertex_count);
		memcpy(embree_normals, p_normals.ptr(), sizeof(Vector3) * vertex_count);
	}

	rtcCommitGeometry(embree_mesh);
	rtcSetGeometryIntersectFilterFunction(embree_mesh, EmbreeState::filter_function);
	rtcSetGeometryUserData(embree_mesh, embree_state);
	rtcAttachGeometryByID(embree_state->embree_scene, embree_mesh, p_id);
	rtcReleaseGeometry(embree_mesh);
}

void LightmapRaycaster::commit() { rtcCommitScene(embree_state->embree_scene); }

void LightmapRaycaster::set_mesh_filter(const HashSet<int>& p_mesh_ids)
{
	for (const int& E : p_mesh_ids) {
		rtcDisableGeometry(rtcGetGeometry(embree_state->embree_scene, E));
	}
	rtcCommitScene(embree_state->embree_scene);
	embree_state->filter_meshes = p_mesh_ids;
}

void LightmapRaycaster::clear_mesh_filter()
{
	for (const int& E : embree_state->filter_meshes) {
		rtcEnableGeometry(rtcGetGeometry(embree_state->embree_scene, E));
	}
	rtcCommitScene(embree_state->embree_scene);
	embree_state->filter_meshes.clear();
}

static void embree_lm_error_handler(void* p_user_data, RTCError p_code, const char* p_str)
{
	print_error("Embree error: " + String(p_str));
}

LightmapRaycaster::LightmapRaycaster()
{
	embree_state = memnew(EmbreeState);

#ifdef __SSE2__
	_MM_SET_FLUSH_ZERO_MODE(_MM_FLUSH_ZERO_ON);
	_MM_SET_DENORMALS_ZERO_MODE(_MM_DENORMALS_ZERO_ON);
#endif

	embree_state->embree_device = rtcNewDevice(nullptr);
	rtcSetDeviceErrorFunction(embree_state->embree_device, &embree_lm_error_handler, nullptr);
	embree_state->embree_scene = rtcNewScene(embree_state->embree_device);
}

LightmapRaycaster::~LightmapRaycaster()
{
	if (embree_state->embree_scene != nullptr) {
		rtcReleaseScene(embree_state->embree_scene);
	}

	if (embree_state->embree_device != nullptr) {
		rtcReleaseDevice(embree_state->embree_device);
	}

	memdelete(embree_state);
	embree_state = nullptr;
}

#endif // TOOLS_ENABLED

#ifdef TOOLS_ENABLED

#ifdef __SSE2__
#endif

static RTCDevice static_embree_device = nullptr;

using StaticRaycasterEmbreeState = Pair<RTCScene, HashSet<int>>;

Ref<StaticRaycaster> StaticRaycaster::create()
{
	return Ref<StaticRaycaster>(memnew(StaticRaycaster));
}

void StaticRaycaster::free()
{
	if (static_embree_device) {
		rtcReleaseDevice(static_embree_device);
		static_embree_device = nullptr;
	}
}

bool StaticRaycaster::intersect(Ray& r_ray)
{
	RTCRayQueryContext context;
	rtcInitRayQueryContext(&context);
	RTCIntersectArguments args;
	rtcInitIntersectArguments(&args);
	args.context = &context;
	rtcIntersect1(static_cast<StaticRaycasterEmbreeState*>(embree_state)->first, (RTCRayHit*)&r_ray, &args);
	return r_ray.geomID != RTC_INVALID_GEOMETRY_ID;
}

void StaticRaycaster::intersect(Vector<Ray>& r_rays)
{
	Ray* rays = r_rays.ptrw();
	for (int i = 0; i < r_rays.size(); ++i) {
		intersect(rays[i]);
	}
}

void StaticRaycaster::add_mesh(
	const PackedVector3Array& p_vertices, const PackedInt32Array& p_indices, unsigned int p_id)
{
	RTCGeometry embree_mesh = rtcNewGeometry(static_embree_device, RTC_GEOMETRY_TYPE_TRIANGLE);

	int vertex_count = p_vertices.size();

	Vector3* embree_vertices = (Vector3*)rtcSetNewGeometryBuffer(
		embree_mesh, RTC_BUFFER_TYPE_VERTEX, 0, RTC_FORMAT_FLOAT3, sizeof(Vector3), vertex_count);
	memcpy(embree_vertices, p_vertices.ptr(), sizeof(Vector3) * vertex_count);

	if (p_indices.is_empty()) {
		ERR_FAIL_COND(vertex_count % 3 != 0);
		uint32_t* embree_triangles = (uint32_t*)rtcSetNewGeometryBuffer(embree_mesh,
			RTC_BUFFER_TYPE_INDEX, 0, RTC_FORMAT_UINT3, sizeof(uint32_t) * 3, vertex_count / 3);
		for (int i = 0; i < vertex_count; i++) {
			embree_triangles[i] = i;
		}
	}
	else {
		uint32_t* embree_triangles =
			(uint32_t*)rtcSetNewGeometryBuffer(embree_mesh, RTC_BUFFER_TYPE_INDEX, 0,
				RTC_FORMAT_UINT3, sizeof(uint32_t) * 3, p_indices.size() / 3);
		memcpy(embree_triangles, p_indices.ptr(), sizeof(uint32_t) * p_indices.size());
	}

	rtcCommitGeometry(embree_mesh);
	rtcAttachGeometryByID(static_cast<StaticRaycasterEmbreeState*>(embree_state)->first, embree_mesh, p_id);
	rtcReleaseGeometry(embree_mesh);
}

void StaticRaycaster::commit() { rtcCommitScene(static_cast<StaticRaycasterEmbreeState*>(embree_state)->first); }

void StaticRaycaster::set_mesh_filter(const HashSet<int>& p_mesh_ids)
{
	for (const int& E : p_mesh_ids) {
		rtcDisableGeometry(rtcGetGeometry(static_cast<StaticRaycasterEmbreeState*>(embree_state)->first, E));
	}
	rtcCommitScene(static_cast<StaticRaycasterEmbreeState*>(embree_state)->first);
	static_cast<StaticRaycasterEmbreeState*>(embree_state)->second = p_mesh_ids;
}

void StaticRaycaster::clear_mesh_filter()
{
	for (const int& E : static_cast<StaticRaycasterEmbreeState*>(embree_state)->second) {
		rtcEnableGeometry(rtcGetGeometry(static_cast<StaticRaycasterEmbreeState*>(embree_state)->first, E));
	}
	rtcCommitScene(static_cast<StaticRaycasterEmbreeState*>(embree_state)->first);
	static_cast<StaticRaycasterEmbreeState*>(embree_state)->second.clear();
}

static void embree_error_handler(void* p_user_data, RTCError p_code, const char* p_str)
{
	print_error("Embree error: " + String(p_str));
}

StaticRaycaster::StaticRaycaster()
{
	embree_state = memnew(StaticRaycasterEmbreeState(nullptr, HashSet<int>()));

#ifdef __SSE2__
	_MM_SET_FLUSH_ZERO_MODE(_MM_FLUSH_ZERO_ON);
	_MM_SET_DENORMALS_ZERO_MODE(_MM_DENORMALS_ZERO_ON);
#endif

	if (!static_embree_device) {
		static_embree_device = rtcNewDevice(nullptr);
		rtcSetDeviceErrorFunction(static_embree_device, &embree_error_handler, nullptr);
	}

	static_cast<StaticRaycasterEmbreeState*>(embree_state)->first = rtcNewScene(static_embree_device);
}

StaticRaycaster::~StaticRaycaster()
{
	if (static_cast<StaticRaycasterEmbreeState*>(embree_state)->first != nullptr) {
		rtcReleaseScene(static_cast<StaticRaycasterEmbreeState*>(embree_state)->first);
	}
	memdelete(static_cast<StaticRaycasterEmbreeState*>(embree_state));
	embree_state = nullptr;
}

#endif // TOOLS_ENABLED

void initialize_raycast_module(ModuleInitializationLevel p_level)
{
	if (p_level != MODULE_INITIALIZATION_LEVEL_SCENE) {
		return;
	}

	RaycastOcclusionCull::initialize();
}

void uninitialize_raycast_module(ModuleInitializationLevel p_level)
{
	if (p_level != MODULE_INITIALIZATION_LEVEL_SCENE) {
		return;
	}

	RaycastOcclusionCull::finalize();
#ifdef TOOLS_ENABLED
	StaticRaycaster::free();
#endif
}
#endif // defined(MODULE_RAYCAST_ENABLED)

#ifndef PHYSICS_3D_DISABLED
#if defined(MODULE_VHACD_ENABLED)


#include <thirdparty/vhacd/public/VHACD.h>

static Vector<Vector<Vector3>> convex_decompose(const real_t *p_vertices, int p_vertex_count, const uint32_t *p_triangles, int p_triangle_count, const Ref<MeshConvexDecompositionSettings> &p_settings, Vector<Vector<uint32_t>> *r_convex_indices) {
	VHACD::IVHACD::Parameters params;
	params.m_concavity = p_settings->get_max_concavity();
	params.m_alpha = p_settings->get_symmetry_planes_clipping_bias();
	params.m_beta = p_settings->get_revolution_axes_clipping_bias();
	params.m_minVolumePerCH = p_settings->get_min_volume_per_convex_hull();
	params.m_resolution = p_settings->get_resolution();
	params.m_maxNumVerticesPerCH = p_settings->get_max_num_vertices_per_convex_hull();
	params.m_planeDownsampling = p_settings->get_plane_downsampling();
	params.m_convexhullDownsampling = p_settings->get_convex_hull_downsampling();
	params.m_pca = p_settings->get_normalize_mesh();
	params.m_mode = p_settings->get_mode();
	params.m_convexhullApproximation = p_settings->get_convex_hull_approximation();
	params.m_oclAcceleration = true;
	params.m_maxConvexHulls = p_settings->get_max_convex_hulls();
	params.m_projectHullVertices = p_settings->get_project_hull_vertices();

	VHACD::IVHACD *decomposer = VHACD::CreateVHACD();
	decomposer->Compute(p_vertices, p_vertex_count, p_triangles, p_triangle_count, params);

	int hull_count = decomposer->GetNConvexHulls();

	Vector<Vector<Vector3>> ret;
	ret.resize(hull_count);

	if (r_convex_indices) {
		r_convex_indices->resize(hull_count);
	}

	for (int i = 0; i < hull_count; i++) {
		VHACD::IVHACD::ConvexHull hull;
		decomposer->GetConvexHull(i, hull);

		Vector<Vector3> &points = ret.write[i];
		points.resize(hull.m_nPoints);

		Vector3 *w = points.ptrw();
		for (uint32_t j = 0; j < hull.m_nPoints; ++j) {
			for (int k = 0; k < 3; k++) {
				w[j][k] = hull.m_points[j * 3 + k];
			}
		}

		if (r_convex_indices) {
			Vector<uint32_t> &indices = r_convex_indices->write[i];
			indices.resize(hull.m_nTriangles * 3);

			memcpy(indices.ptrw(), hull.m_triangles, hull.m_nTriangles * 3 * sizeof(uint32_t));
		}
	}

	decomposer->Clean();
	decomposer->Release();

	return ret;
}

void initialize_vhacd_module(ModuleInitializationLevel p_level) {
	if (p_level != MODULE_INITIALIZATION_LEVEL_SCENE) {
		return;
	}

	Mesh::convex_decomposition_function = convex_decompose;
}

void uninitialize_vhacd_module(ModuleInitializationLevel p_level) {
	if (p_level != MODULE_INITIALIZATION_LEVEL_SCENE) {
		return;
	}

	Mesh::convex_decomposition_function = nullptr;
}
#endif // defined(MODULE_VHACD_ENABLED)
#endif // PHYSICS_3D_DISABLED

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


