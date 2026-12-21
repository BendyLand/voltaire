/**************************************************************************/
/*  scene_animation_gui.cc                                                */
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
#include "scene/main/scene_tree.hh"



// ---------------------------------------------------------------------------
// State Machine Declarations
// ---------------------------------------------------------------------------

class AnimationNodeStateMachineTransition : public Resource
{
public:
	enum SwitchMode
	{
		SWITCH_MODE_IMMEDIATE,
		SWITCH_MODE_SYNC,
		SWITCH_MODE_AT_END,
	};

	enum AdvanceMode
	{
		ADVANCE_MODE_DISABLED,
		ADVANCE_MODE_ENABLED,
		ADVANCE_MODE_AUTO,
	};

private:
	SwitchMode switch_mode = SWITCH_MODE_IMMEDIATE;
	AdvanceMode advance_mode = ADVANCE_MODE_ENABLED;
	String advance_condition;
	String advance_condition_name;
	float xfade_time = 0.0;
	Ref<Curve> xfade_curve;
	bool break_loop_at_end = false;
	bool reset = true;
	int priority = 1;
	String advance_expression;

	friend class AnimationNodeStateMachinePlayback;
	Ref<Expression> expression;

protected:

public:
	void set_switch_mode(SwitchMode p_mode);
	SwitchMode get_switch_mode() const;

	void set_advance_mode(AdvanceMode p_mode);
	AdvanceMode get_advance_mode() const;

	void set_advance_condition(const String& p_condition);
	String get_advance_condition() const;

	String get_advance_condition_name() const;

	void set_advance_expression(const String& p_expression);
	String get_advance_expression() const;

	void set_xfade_time(float p_xfade);
	float get_xfade_time() const;

	void set_break_loop_at_end(bool p_enable);
	bool is_loop_broken_at_end() const;

	void set_reset(bool p_reset);
	bool is_reset() const;

	void set_xfade_curve(const Ref<Curve>& p_curve);
	Ref<Curve> get_xfade_curve() const;

	void set_priority(int p_priority);
	int get_priority() const;

	AnimationNodeStateMachineTransition();
};

class AnimationNodeStateMachinePlayback : public Resource
{
	friend class AnimationNode;

	Ref<AnimationNodeStateMachineTransition> default_transition;
	String base_path;

	AnimationNode::NodeTimeInfo current_nti;
	String current = SceneString(Start);
	Ref<Curve> current_curve;

	Ref<AnimationNodeStateMachineTransition> group_start_transition;
	Ref<AnimationNodeStateMachineTransition> group_end_transition;

	AnimationNode::NodeTimeInfo fadeing_from_nti;
	String fading_from;
	float fading_time = 0.0;
	float fading_pos = 0.0;

	Vector<String> path;
	bool playing = false;

	String start_request;
	String travel_request;
	bool reset_request = false;
	bool reset_request_on_teleport = false;
	bool _reset_request_for_fading_from = false;
	bool next_request = false;
	bool stop_request = false;
	bool teleport_request = false;

	bool is_grouped = false;

	void _clear_fading(AnimationNode::ProcessState& p_process_state,
		AnimationNodeStateMachine* p_state_machine, const String& p_state);
	void _signal_state_change(
		AnimationTree* p_animation_tree, const String& p_state, bool p_started);
	void _travel_main(const String& p_state, bool p_reset_on_teleport = true);
	void _start_main(const String& p_state, bool p_reset = true);
	void _next_main();
	void _stop_main();

	bool _make_travel_path(AnimationNode::ProcessState& p_process_state, AnimationTree* p_tree,
		AnimationNodeStateMachine* p_state_machine, bool p_is_allow_transition_to_self,
		Vector<String>& r_path, bool p_test_only);
	String _validate_path(AnimationNodeStateMachine* p_state_machine, const String& p_path);
	bool _travel(AnimationNode::ProcessState& p_process_state, AnimationTree* p_tree,
		AnimationNodeStateMachine* p_state_machine, bool p_is_allow_transition_to_self,
		bool p_test_only);
	void _start(
		AnimationNode::ProcessState& p_process_state, AnimationNodeStateMachine* p_state_machine);

	void _clear_path_children(AnimationNode::ProcessState& p_process_state, AnimationTree* p_tree,
		AnimationNodeStateMachine* p_state_machine, bool p_test_only);
	void _start_children(AnimationTree* p_tree, AnimationNodeStateMachine* p_state_machine,
		const String& p_path, bool p_test_only);

	AnimationNode::NodeTimeInfo process(AnimationNode::ProcessState& p_process_state,
		AnimationNodeInstance& p_instance, AnimationNodeStateMachine* p_state_machine,
		const AnimationMixer::PlaybackInfo p_playback_info, bool p_test_only);
	AnimationNode::NodeTimeInfo _process(AnimationNode::ProcessState& p_process_state,
		AnimationNodeInstance& p_instance, AnimationNodeStateMachine* p_state_machine,
		const AnimationMixer::PlaybackInfo p_playback_info, bool p_test_only);

	bool _transition_to_next_recursive(AnimationNode::ProcessState& p_process_state,
		AnimationNodeInstance& p_instance, AnimationTree* p_tree,
		AnimationNodeStateMachine* p_state_machine, double p_delta, bool p_test_only);

	void _set_current(AnimationNode::ProcessState& p_process_state,
		AnimationNodeStateMachine* p_state_machine, const String& p_state);
	void _set_grouped(bool p_is_grouped);
	void _set_base_path(const String& p_base_path);
	Ref<AnimationNodeStateMachinePlayback> _get_parent_playback(AnimationTree* p_tree) const;
	Ref<AnimationNodeStateMachine> _get_parent_state_machine(AnimationTree* p_tree) const;
	Ref<AnimationNodeStateMachineTransition> _get_group_start_transition() const;
	Ref<AnimationNodeStateMachineTransition> _get_group_end_transition() const;

protected:

public:
	void travel(const String& p_state, bool p_reset_on_teleport = true);
	void start(const String& p_state, bool p_reset = true);
	void next();
	void stop();
	bool is_playing() const;
	bool is_end() const;
	String get_current_node() const;
	String get_fading_from_node() const;
	Vector<String> get_travel_path() const;
	float get_current_play_pos() const;
	float get_current_length() const;

	float get_fading_from_play_pos() const;
	float get_fading_from_length() const;

	float get_fading_time() const;
	float get_fading_pos() const;

	void clear_path();
	void push_path(const String& p_state);

	AnimationNodeStateMachinePlayback();
};

// ---------------------------------------------------------------------------
// AnimationNode
// ---------------------------------------------------------------------------

static const char* k_blend_space_err_no_point = "No blend points exist, so blending cannot take place.";
static const char* k_blend_space_err_no_triangle = "No triangles exist, so blending cannot take place.";
static const char* k_blend_space_err_invalid_point =
	"Cyclic sync modes require that all blend points in BlendSpace use non-nested Animation "
	"nodes with a finite, immutable length.";

LocalVector<String> (*AnimationNode::get_editable_animation_list)() = nullptr;

thread_local AnimationNode::ProcessState* AnimationNode::tls_process_state = nullptr;
thread_local AnimationNodeInstance* AnimationNode::current_instance = nullptr;


void AnimationNode::add_blend_point(const Ref<AnimationNode>& p_node,
	float p_position, int p_at_index, const String& p_name)
{
	add_blend_point(p_node, Vector2(p_position, 0.0f), p_at_index, p_name);
}

void AnimationNode::add_blend_point(const Ref<AnimationNode>& p_node,
	const Vector2& p_position, int p_at_index, const String& p_name)
{
	ERR_FAIL_NULL(space_data);
	ERR_FAIL_COND(space_data->blend_points_used >= MAX_BLEND_POINTS);
	ERR_FAIL_COND(p_node.is_null());
	ERR_FAIL_COND(p_at_index < -1 || p_at_index > space_data->blend_points_used);
#ifndef DISABLE_DEPRECATED
	if (p_name == String()) {
		WARN_PRINT_ED("AnimationNode::add_blend_point: No name provided, using safe "
					  "index as reference. In the future, empty names will be deprecated, so "
					  "explicitly passing a name is recommended.");
		return;
	}
#else
	ERR_FAIL_COND(p_name == String());
#endif

	if (p_at_index == -1 || p_at_index == space_data->blend_points_used) {
		p_at_index = space_data->blend_points_used;
	}
	else {
		for (int i = space_data->blend_points_used; i > p_at_index; i--) {
			space_data->blend_points[i] = space_data->blend_points[i - 1];
		}
		if (kind == KIND_BLEND_SPACE_2D) {
			for (int i = 0; i < space_data->triangles.size(); i++) {
				for (int j = 0; j < 3; j++) {
					if (space_data->triangles[i][j] >= p_at_index) {
						space_data->triangles.write[i][j]++;
					}
				}
			}
		}
	}

	space_data->blend_points[p_at_index].name = p_name;
	space_data->blend_points[p_at_index].node = p_node;
	space_data->blend_points[p_at_index].position = p_position;

	_add_node(space_data->blend_points[p_at_index].node);
	space_data->blend_points_used++;

	space_data->lengths_dirty = true;
	if (kind == KIND_BLEND_SPACE_2D) {
		_queue_auto_triangles();
	}

	_tree_changed();
}

void AnimationNode::set_blend_point_position(int p_point, float p_position)
{
	set_blend_point_position(p_point, Vector2(p_position, 0.0f));
}

void AnimationNode::set_blend_point_position(int p_point, const Vector2& p_position)
{
	ERR_FAIL_NULL(space_data);
	ERR_FAIL_INDEX(p_point, space_data->blend_points_used);
	space_data->blend_points[p_point].position = p_position;
	if (kind == KIND_BLEND_SPACE_2D) {
		_queue_auto_triangles();
	}
}

Vector2 AnimationNode::get_blend_point_position(int p_point) const
{
	ERR_FAIL_NULL_V(space_data, Vector2());
	ERR_FAIL_INDEX_V(p_point, MAX_BLEND_POINTS, Vector2());
	return space_data->blend_points[p_point].position;
}

float AnimationNode::get_blend_point_position_1d(int p_point) const
{
	ERR_FAIL_NULL_V(space_data, 0.0f);
	ERR_FAIL_INDEX_V(p_point, MAX_BLEND_POINTS, 0.0f);
	return space_data->blend_points[p_point].position.x;
}

void AnimationNode::set_blend_point_node(int p_point, const Ref<AnimationNode>& p_node)
{
	ERR_FAIL_NULL(space_data);
	ERR_FAIL_INDEX(p_point, space_data->blend_points_used);
	ERR_FAIL_COND(p_node.is_null());

	if (space_data->blend_points[p_point].node.is_valid()) {
		_remove_node(space_data->blend_points[p_point].node);
	}
	space_data->blend_points[p_point].node = p_node;
	_add_node(space_data->blend_points[p_point].node);

	space_data->lengths_dirty = true;
	_tree_changed();
}

Ref<AnimationNode> AnimationNode::get_blend_point_node(int p_point) const
{
	ERR_FAIL_NULL_V(space_data, Ref<AnimationNode>());
	ERR_FAIL_INDEX_V(p_point, MAX_BLEND_POINTS, Ref<AnimationNode>());
	return space_data->blend_points[p_point].node;
}

void AnimationNode::set_blend_point_name(int p_point, const String& p_name)
{
	ERR_FAIL_NULL(space_data);
	ERR_FAIL_INDEX(p_point, space_data->blend_points_used);
	ERR_FAIL_COND(p_name.is_empty());
	space_data->blend_points[p_point].name = p_name;
}

const String& AnimationNode::get_blend_point_name(int p_point) const
{
	static const String empty = String();
	ERR_FAIL_NULL_V(space_data, empty);
	ERR_FAIL_INDEX_V(p_point, space_data->blend_points_used, empty);
	return space_data->blend_points[p_point].name;
}

int AnimationNode::find_blend_point_by_name(const String& p_name) const
{
	if (!space_data) {
		return -1;
	}
	for (int i = 0; i < space_data->blend_points_used; i++) {
		if (space_data->blend_points[i].name == p_name) {
			return i;
		}
	}
	return -1;
}

void AnimationNode::remove_blend_point(int p_point)
{
	ERR_FAIL_NULL(space_data);
	ERR_FAIL_INDEX(p_point, space_data->blend_points_used);
	if (space_data->blend_points[p_point].node.is_valid()) {
		_remove_node(space_data->blend_points[p_point].node);
	}
	for (int i = p_point; i < space_data->blend_points_used - 1; i++) {
		space_data->blend_points[i] = space_data->blend_points[i + 1];
	}
	space_data->blend_points[space_data->blend_points_used - 1] = BlendSpaceData::BlendPoint();
	space_data->blend_points_used--;

	if (kind == KIND_BLEND_SPACE_2D) {
		for (int i = space_data->triangles.size() - 1; i >= 0; i--) {
			if (space_data->triangles[i][0] == p_point || space_data->triangles[i][1] == p_point ||
				space_data->triangles[i][2] == p_point) {
				space_data->triangles.remove_at(i);
			}
			else {
				for (int j = 0; j < 3; j++) {
					if (space_data->triangles[i][j] > p_point) {
						space_data->triangles.write[i][j]--;
					}
				}
			}
		}
		_queue_auto_triangles();
	}

	space_data->lengths_dirty = true;
	_tree_changed();
}

int AnimationNode::get_blend_point_count() const
{
	return space_data ? space_data->blend_points_used : 0;
}

void AnimationNode::reorder_blend_point(int p_from_index, int p_to_index)
{
	ERR_FAIL_NULL(space_data);
	ERR_FAIL_INDEX(p_from_index, space_data->blend_points_used);
	ERR_FAIL_INDEX(p_to_index, space_data->blend_points_used);
	if (p_from_index == p_to_index) {
		return;
	}
	SWAP(space_data->blend_points[p_from_index], space_data->blend_points[p_to_index]);
	if (kind == KIND_BLEND_SPACE_2D) {
		for (int i = 0; i < space_data->triangles.size(); i++) {
			for (int j = 0; j < 3; j++) {
				if (space_data->triangles[i][j] == p_from_index) {
					space_data->triangles.write[i][j] = p_to_index;
				}
				else if (space_data->triangles[i][j] == p_to_index) {
					space_data->triangles.write[i][j] = p_from_index;
				}
			}
		}
	}
	space_data->lengths_dirty = true;
	_tree_changed();
}

bool AnimationNode::has_triangle(int p_x, int p_y, int p_z) const
{
	ERR_FAIL_NULL_V(space_data, false);
	ERR_FAIL_INDEX_V(p_x, space_data->blend_points_used, false);
	ERR_FAIL_INDEX_V(p_y, space_data->blend_points_used, false);
	ERR_FAIL_INDEX_V(p_z, space_data->blend_points_used, false);

	Vector3i t(p_x, p_y, p_z);
	SortArray<int> sort;
	sort.sort(&t[0], 3);

	for (int i = 0; i < space_data->triangles.size(); i++) {
		if (space_data->triangles[i] == t) {
			return true;
		}
	}
	return false;
}

void AnimationNode::add_triangle(int p_x, int p_y, int p_z, int p_at_index)
{
	ERR_FAIL_NULL(space_data);
	ERR_FAIL_INDEX(p_x, space_data->blend_points_used);
	ERR_FAIL_INDEX(p_y, space_data->blend_points_used);
	ERR_FAIL_INDEX(p_z, space_data->blend_points_used);

	_update_triangles();

	Vector3i t(p_x, p_y, p_z);
	SortArray<int> sort;
	sort.sort(&t[0], 3);

	for (int i = 0; i < space_data->triangles.size(); i++) {
		ERR_FAIL_COND(space_data->triangles[i] == t);
	}

	if (p_at_index == -1 || p_at_index == space_data->triangles.size()) {
		space_data->triangles.push_back(t);
	}
	else {
		space_data->triangles.insert(p_at_index, t);
	}
}

int AnimationNode::get_triangle_point(int p_triangle, int p_point)
{
	ERR_FAIL_NULL_V(space_data, -1);
	_update_triangles();

	ERR_FAIL_INDEX_V(p_point, 3, -1);
	ERR_FAIL_INDEX_V(p_triangle, space_data->triangles.size(), -1);
	return space_data->triangles[p_triangle][p_point];
}

void AnimationNode::remove_triangle(int p_triangle)
{
	ERR_FAIL_NULL(space_data);
	ERR_FAIL_INDEX(p_triangle, space_data->triangles.size());
	space_data->triangles.remove_at(p_triangle);
}

int AnimationNode::get_triangle_count() const
{
	return space_data ? space_data->triangles.size() : 0;
}

void AnimationNode::set_min_space(float p_min)
{
	ERR_FAIL_NULL(space_data);
	space_data->min_space.x = p_min;
	if (space_data->min_space.x >= space_data->max_space.x) {
		space_data->min_space.x = space_data->max_space.x - 1;
	}
}

void AnimationNode::set_min_space(const Vector2& p_min)
{
	ERR_FAIL_NULL(space_data);
	space_data->min_space = p_min;
	if (space_data->min_space.x >= space_data->max_space.x) {
		space_data->min_space.x = space_data->max_space.x - 1;
	}
	if (space_data->min_space.y >= space_data->max_space.y) {
		space_data->min_space.y = space_data->max_space.y - 1;
	}
}

Vector2 AnimationNode::get_min_space() const
{
	return space_data ? space_data->min_space : Vector2(-1, -1);
}

float AnimationNode::get_min_space_1d() const
{
	return space_data ? space_data->min_space.x : -1.0f;
}

void AnimationNode::set_max_space(float p_max)
{
	ERR_FAIL_NULL(space_data);
	space_data->max_space.x = p_max;
	if (space_data->max_space.x <= space_data->min_space.x) {
		space_data->max_space.x = space_data->min_space.x + 1;
	}
}

void AnimationNode::set_max_space(const Vector2& p_max)
{
	ERR_FAIL_NULL(space_data);
	space_data->max_space = p_max;
	if (space_data->max_space.x <= space_data->min_space.x) {
		space_data->max_space.x = space_data->min_space.x + 1;
	}
	if (space_data->max_space.y <= space_data->min_space.y) {
		space_data->max_space.y = space_data->min_space.y + 1;
	}
}

Vector2 AnimationNode::get_max_space() const
{
	return space_data ? space_data->max_space : Vector2(1, 1);
}

float AnimationNode::get_max_space_1d() const
{
	return space_data ? space_data->max_space.x : 1.0f;
}

void AnimationNode::set_snap(float p_snap)
{
	if (space_data) {
		space_data->snap.x = p_snap;
	}
}

void AnimationNode::set_snap(const Vector2& p_snap)
{
	if (space_data) {
		space_data->snap = p_snap;
	}
}

Vector2 AnimationNode::get_snap() const
{
	return space_data ? space_data->snap : Vector2(0.1f, 0.1f);
}

float AnimationNode::get_snap_1d() const
{
	return space_data ? space_data->snap.x : 0.1f;
}

void AnimationNode::set_value_label(const String& p_label)
{
	if (space_data) {
		space_data->value_label = p_label;
	}
}

String AnimationNode::get_value_label() const
{
	return space_data ? space_data->value_label : String("value");
}

void AnimationNode::set_x_label(const String& p_label)
{
	if (space_data) {
		space_data->x_label = p_label;
	}
}

String AnimationNode::get_x_label() const
{
	return space_data ? space_data->x_label : String("x");
}

void AnimationNode::set_y_label(const String& p_label)
{
	if (space_data) {
		space_data->y_label = p_label;
	}
}

String AnimationNode::get_y_label() const
{
	return space_data ? space_data->y_label : String("y");
}

void AnimationNode::_set_triangles(const Vector<int>& p_triangles)
{
	ERR_FAIL_NULL(space_data);
	space_data->triangles.clear();
	if (p_triangles.size() % 3 != 0) {
		return;
	}
	for (int i = 0; i < p_triangles.size(); i += 3) {
		add_triangle(p_triangles[i + 0], p_triangles[i + 1], p_triangles[i + 2]);
	}
}

#ifndef DISABLE_DEPRECATED
void AnimationNode::_retry_set_triangles(const Vector<int>& p_triangles)
{
	ERR_FAIL_NULL(space_data);
	for (int i = 0; i < p_triangles.size(); i += 3) {
		int x = p_triangles[i + 0];
		int y = p_triangles[i + 1];
		int z = p_triangles[i + 2];
		if (x >= space_data->blend_points_used || y >= space_data->blend_points_used ||
			z >= space_data->blend_points_used || has_triangle(x, y, z)) {
			continue;
		}
		add_triangle(x, y, z);
	}
}
#endif // DISABLE_DEPRECATED

Vector<int> AnimationNode::_get_triangles() const
{
	Vector<int> t;
	if (!space_data || (space_data->auto_triangles && space_data->triangles_dirty)) {
		return t;
	}

	t.resize(space_data->triangles.size() * 3);
	for (int i = 0; i < space_data->triangles.size(); i++) {
		t.write[i * 3 + 0] = space_data->triangles[i][0];
		t.write[i * 3 + 1] = space_data->triangles[i][1];
		t.write[i * 3 + 2] = space_data->triangles[i][2];
	}
	return t;
}

Vector2 AnimationNode::get_closest_point(const Vector2& p_point)
{
	if (!space_data) {
		return Vector2();
	}
	_update_triangles();

	if (space_data->triangles.is_empty()) {
		return Vector2();
	}

	Vector2 best_point;
	bool first = true;

	for (int i = 0; i < space_data->triangles.size(); i++) {
		Vector2 points[3];
		for (int j = 0; j < 3; j++) {
			points[j] = get_blend_point_position(get_triangle_point(i, j));
		}

		if (Geometry2D::is_point_in_triangle(p_point, points[0], points[1], points[2])) {
			return p_point;
		}

		for (int j = 0; j < 3; j++) {
			const Vector2 segment_a = points[j];
			const Vector2 segment_b = points[(j + 1) % 3];
			Vector2 closest_point =
				Geometry2D::get_closest_point_to_segment(p_point, segment_a, segment_b);
			if (first || closest_point.distance_to(p_point) < best_point.distance_to(p_point)) {
				best_point = closest_point;
				first = false;
			}
		}
	}

	return best_point;
}

void AnimationNode::_blend_triangle(
	const Vector2& p_pos, const LocalVector<Vector2>& p_points, LocalVector<float>& r_weights)
{
	if (p_pos.is_equal_approx(p_points[0])) {
		r_weights[0] = 1;
		r_weights[1] = 0;
		r_weights[2] = 0;
		return;
	}
	if (p_pos.is_equal_approx(p_points[1])) {
		r_weights[0] = 0;
		r_weights[1] = 1;
		r_weights[2] = 0;
		return;
	}
	if (p_pos.is_equal_approx(p_points[2])) {
		r_weights[0] = 0;
		r_weights[1] = 0;
		r_weights[2] = 1;
		return;
	}

	Vector2 v0 = p_points[1] - p_points[0];
	Vector2 v1 = p_points[2] - p_points[0];
	Vector2 v2 = p_pos - p_points[0];

	float d00 = v0.dot(v0);
	float d01 = v0.dot(v1);
	float d11 = v1.dot(v1);
	float d20 = v2.dot(v0);
	float d21 = v2.dot(v1);
	float denom = (d00 * d11 - d01 * d01);
	if (denom == 0) {
		r_weights[0] = 1;
		r_weights[1] = 0;
		r_weights[2] = 0;
		return;
	}
	float v = (d11 * d20 - d01 * d21) / denom;
	float w = (d00 * d21 - d01 * d20) / denom;
	float u = 1.0f - v - w;

	r_weights[0] = u;
	r_weights[1] = v;
	r_weights[2] = w;
}

void AnimationNode::_check_can_sync()
{
	if (!space_data) {
		return;
	}
	space_data->is_contain_invalid_point = false;
	if (space_data->sync_mode < SYNC_MODE_CYCLIC_MUTABLE) {
		return;
	}
	for (int i = 0; i < space_data->blend_points_used; i++) {
		Ref<AnimationNode> na = space_data->blend_points[i].node;
		if (na.is_null() || na->get_kind() != KIND_BLEND_NODE ||
			na->get_node_type() != NODE_ANIMATION) {
			space_data->is_contain_invalid_point = true;
			break;
		}
	}
}

void AnimationNode::set_auto_triangles(bool p_enable)
{
	if (!space_data || space_data->auto_triangles == p_enable) {
		return;
	}
	space_data->auto_triangles = p_enable;
	_queue_auto_triangles();
}

bool AnimationNode::get_auto_triangles() const
{
	return space_data ? space_data->auto_triangles : true;
}

void AnimationNode::set_blend_mode(BlendMode p_blend_mode)
{
	if (space_data) {
		space_data->blend_mode = p_blend_mode;
	}
}

AnimationNode::BlendMode AnimationNode::get_blend_mode() const
{
	return space_data ? space_data->blend_mode : BLEND_MODE_INTERPOLATED;
}

void AnimationNode::set_sync_mode(SyncMode p_sync_mode)
{
	if (space_data) {
		space_data->sync_mode = p_sync_mode;
		_check_can_sync();
	}
}

AnimationNode::SyncMode AnimationNode::get_sync_mode() const
{
	return space_data ? space_data->sync_mode : SYNC_MODE_NONE;
}

void AnimationNode::set_cyclic_length(double p_length)
{
	if (space_data) {
		space_data->cyclic_length = p_length;
		space_data->inverted_cycle_length = (p_length > CMP_EPSILON) ? (1.0 / p_length) : 0.0;
	}
}

double AnimationNode::get_cyclic_length() const
{
	return space_data ? space_data->cyclic_length : 0.0;
}

void AnimationNode::_update_triangles() {}

void AnimationNode::_queue_auto_triangles() {}

void AnimationNode::set_animation(const String& p_name)
{
	ERR_FAIL_NULL(blend_data);
	blend_data->animation = p_name;
	blend_data->animation_version++;
	if (unlikely(blend_data->animation_version == 0)) {
		blend_data->animation_version = 1;
	}
	emit_changed();
}

String AnimationNode::get_animation() const
{
	return blend_data ? blend_data->animation : String();
}

void AnimationNode::set_play_mode(PlayMode p_play_mode)
{
	if (blend_data) {
		blend_data->play_mode = p_play_mode;
	}
}

AnimationNode::PlayMode AnimationNode::get_play_mode() const
{
	return blend_data ? blend_data->play_mode : PLAY_MODE_FORWARD;
}

void AnimationNode::set_backward(
	AnimationNodeInstance& p_instance, ProcessState& p_process_state, bool p_backward)
{
}

bool AnimationNode::is_backward(
	AnimationNodeInstance& p_instance, ProcessState& p_process_state) const
{
	return false;
}

void AnimationNode::set_advance_on_start(bool p_advance_on_start)
{
	if (blend_data) {
		blend_data->advance_on_start = p_advance_on_start;
	}
}

bool AnimationNode::is_advance_on_start() const
{
	return blend_data ? blend_data->advance_on_start : false;
}

void AnimationNode::set_use_custom_timeline(bool p_use_custom_timeline)
{
	if (blend_data) {
		blend_data->use_custom_timeline = p_use_custom_timeline;
	}
}

bool AnimationNode::is_using_custom_timeline() const
{
	return blend_data ? blend_data->use_custom_timeline : false;
}

void AnimationNode::set_timeline_length(double p_length)
{
	if (blend_data) {
		blend_data->timeline_length = p_length;
	}
}

double AnimationNode::get_timeline_length() const
{
	return blend_data ? blend_data->timeline_length : 1.0;
}

void AnimationNode::set_stretch_time_scale(bool p_stretch_time_scale)
{
	if (blend_data) {
		blend_data->stretch_time_scale = p_stretch_time_scale;
	}
}

bool AnimationNode::is_stretching_time_scale() const
{
	return blend_data ? blend_data->stretch_time_scale : true;
}

void AnimationNode::set_start_offset(double p_offset)
{
	if (blend_data) {
		blend_data->start_offset = p_offset;
	}
}

double AnimationNode::get_start_offset() const
{
	return blend_data ? blend_data->start_offset : 0.0;
}

void AnimationNode::set_loop_mode(Animation::LoopMode p_loop_mode)
{
	if (blend_data) {
		blend_data->loop_mode = p_loop_mode;
	}
}

Animation::LoopMode AnimationNode::get_loop_mode() const
{
	return blend_data ? blend_data->loop_mode : Animation::LOOP_NONE;
}

void AnimationNode::_update_animation_cache(
	AnimationTree* p_tree, AnimationNodeInstance& p_instance) const
{
	if (!blend_data || p_instance.cached_animation_version == blend_data->animation_version) {
		return;
	}

	const Ref<Animation>& anim = p_tree->get_animation_or_null(blend_data->animation);
	if (anim.is_null()) {
		return;
	}

	p_instance.cached_animation = anim;
	p_instance.cached_animation_version = blend_data->animation_version;
}

void AnimationNode::set_fade_in_time(double p_time)
{
	if (blend_data) {
		blend_data->fade_in = p_time;
	}
}

double AnimationNode::get_fade_in_time() const
{
	return blend_data ? blend_data->fade_in : 0.0;
}

void AnimationNode::set_fade_out_time(double p_time)
{
	if (blend_data) {
		blend_data->fade_out = p_time;
	}
}

double AnimationNode::get_fade_out_time() const
{
	return blend_data ? blend_data->fade_out : 0.0;
}

void AnimationNode::set_fade_in_curve(const Ref<Curve>& p_curve)
{
	if (blend_data) {
		blend_data->fade_in_curve = p_curve;
	}
}

Ref<Curve> AnimationNode::get_fade_in_curve() const
{
	return blend_data ? blend_data->fade_in_curve : Ref<Curve>();
}

void AnimationNode::set_fade_out_curve(const Ref<Curve>& p_curve)
{
	if (blend_data) {
		blend_data->fade_out_curve = p_curve;
	}
}

Ref<Curve> AnimationNode::get_fade_out_curve() const
{
	return blend_data ? blend_data->fade_out_curve : Ref<Curve>();
}

void AnimationNode::set_auto_restart_enabled(bool p_enabled)
{
	if (blend_data) {
		blend_data->auto_restart = p_enabled;
	}
}

void AnimationNode::set_auto_restart_delay(double p_time)
{
	if (blend_data) {
		blend_data->auto_restart_delay = p_time;
	}
}

void AnimationNode::set_auto_restart_random_delay(double p_time)
{
	if (blend_data) {
		blend_data->auto_restart_random_delay = p_time;
	}
}

bool AnimationNode::is_auto_restart_enabled() const
{
	return blend_data ? blend_data->auto_restart : false;
}

double AnimationNode::get_auto_restart_delay() const
{
	return blend_data ? blend_data->auto_restart_delay : 1.0;
}

double AnimationNode::get_auto_restart_random_delay() const
{
	return blend_data ? blend_data->auto_restart_random_delay : 0.0;
}

void AnimationNode::set_mix_mode(MixMode p_mix)
{
	if (blend_data) {
		blend_data->mix = p_mix;
	}
}

AnimationNode::MixMode AnimationNode::get_mix_mode() const
{
	return blend_data ? blend_data->mix : MIX_MODE_BLEND;
}

void AnimationNode::set_break_loop_at_end(bool p_enable)
{
	if (blend_data) {
		blend_data->break_loop_at_end = p_enable;
	}
}

bool AnimationNode::is_loop_broken_at_end() const
{
	return blend_data ? blend_data->break_loop_at_end : false;
}

void AnimationNode::set_abort_on_reset(bool p_enable)
{
	if (blend_data) {
		blend_data->abort_on_reset = p_enable;
	}
}

bool AnimationNode::is_aborted_on_reset() const
{
	return blend_data ? blend_data->abort_on_reset : false;
}

void AnimationNode::set_explicit_elapse(bool p_enable)
{
	if (blend_data) {
		blend_data->explicit_elapse = p_enable;
	}
}

bool AnimationNode::is_explicit_elapse() const
{
	return blend_data ? blend_data->explicit_elapse : true;
}

void AnimationNode::set_input_count(int p_inputs)
{
	while (get_input_count() < p_inputs) {
		add_input("state_" + itos(get_input_count()));
	}
	while (get_input_count() > p_inputs) {
		remove_input(get_input_count() - 1);
	}
}

void AnimationNode::set_input_as_auto_advance(int p_input, bool p_enable)
{
	ERR_FAIL_NULL(blend_data);
	ERR_FAIL_INDEX(p_input, (int)blend_data->input_data.size());
	if (p_enable) {
		blend_data->input_data[p_input] |= INPUT_AUTO_ADVANCE;
	}
	else {
		blend_data->input_data[p_input] &= ~INPUT_AUTO_ADVANCE;
	}
}

bool AnimationNode::is_input_set_as_auto_advance(int p_input) const
{
	ERR_FAIL_NULL_V(blend_data, false);
	ERR_FAIL_INDEX_V(p_input, (int)blend_data->input_data.size(), false);
	return (blend_data->input_data[p_input] & INPUT_AUTO_ADVANCE) != 0;
}

void AnimationNode::set_input_break_loop_at_end(int p_input, bool p_enable)
{
	ERR_FAIL_NULL(blend_data);
	ERR_FAIL_INDEX(p_input, (int)blend_data->input_data.size());
	if (p_enable) {
		blend_data->input_data[p_input] |= INPUT_BREAK_LOOP;
	}
	else {
		blend_data->input_data[p_input] &= ~INPUT_BREAK_LOOP;
	}
}

bool AnimationNode::is_input_loop_broken_at_end(int p_input) const
{
	ERR_FAIL_NULL_V(blend_data, false);
	ERR_FAIL_INDEX_V(p_input, (int)blend_data->input_data.size(), false);
	return (blend_data->input_data[p_input] & INPUT_BREAK_LOOP) != 0;
}

void AnimationNode::set_input_reset(int p_input, bool p_enable)
{
	ERR_FAIL_NULL(blend_data);
	ERR_FAIL_INDEX(p_input, (int)blend_data->input_data.size());
	if (p_enable) {
		blend_data->input_data[p_input] |= INPUT_RESET;
	}
	else {
		blend_data->input_data[p_input] &= ~INPUT_RESET;
	}
}

bool AnimationNode::is_input_reset(int p_input) const
{
	ERR_FAIL_NULL_V(blend_data, true);
	ERR_FAIL_INDEX_V(p_input, (int)blend_data->input_data.size(), true);
	return (blend_data->input_data[p_input] & INPUT_RESET) != 0;
}

void AnimationNode::set_xfade_time(double p_fade)
{
	if (blend_data) {
		blend_data->xfade_time = p_fade;
	}
}

double AnimationNode::get_xfade_time() const
{
	return blend_data ? blend_data->xfade_time : 0.0;
}

void AnimationNode::set_xfade_curve(const Ref<Curve>& p_curve)
{
	if (blend_data) {
		blend_data->xfade_curve = p_curve;
	}
}

Ref<Curve> AnimationNode::get_xfade_curve() const
{
	return blend_data ? blend_data->xfade_curve : Ref<Curve>();
}

void AnimationNode::_init_blend_node_inputs()
{
	if (!blend_data) {
		return;
	}
	switch (blend_data->node_type) {
	case NODE_ANIMATION: {
		root_node = true;
	} break;
	case NODE_ONESHOT: {
		add_input("in");
		add_input("shot");
	} break;
	case NODE_ADD: {
		if (blend_data->three_way) {
			add_input("-add");
			add_input("in");
			add_input("+add");
		}
		else {
			add_input("in");
			add_input("add");
		}
	} break;
	case NODE_BLEND: {
		if (blend_data->three_way) {
			add_input("-blend");
			add_input("in");
			add_input("+blend");
		}
		else {
			add_input("in");
			add_input("blend");
		}
	} break;
	case NODE_SUB: {
		add_input("in");
		add_input("sub");
	} break;
	case NODE_TIME_SCALE:
	case NODE_TIME_SEEK: {
		add_input("in");
	} break;
	case NODE_TRANSITION:
		break;
	case NODE_OUTPUT: {
		add_input("output");
	} break;
	}
}

void AnimationNode::_child_node_changed(const String& p_node)
{
	if (tree_data && tree_data->nodes.has(p_node)) {
		tree_data->nodes[p_node].connections.resize(tree_data->nodes[p_node].node->get_input_count());
		emit_changed();
	}
}

const LocalVector<String>* AnimationNode::get_node_connection_array(const String& p_name) const
{
	ERR_FAIL_NULL_V(tree_data, nullptr);
	const BlendTreeData::TreeNodeEntry* node = tree_data->nodes.getptr(p_name);
	ERR_FAIL_NULL_V(node, nullptr);
	return &node->connections;
}

AnimationNode::ConnectionError AnimationNode::can_connect_node(
	const String& p_input_node, int p_input_index, const String& p_output_node) const
{
	ERR_FAIL_NULL_V(tree_data, CONNECTION_ERROR_NO_INPUT);
	if (!tree_data->nodes.has(p_output_node) || p_output_node == SceneString(output)) {
		return CONNECTION_ERROR_NO_OUTPUT;
	}
	if (!tree_data->nodes.has(p_input_node)) {
		return CONNECTION_ERROR_NO_INPUT;
	}
	if (p_input_node == p_output_node) {
		return CONNECTION_ERROR_SAME_NODE;
	}
	if (p_input_index < 0 ||
		p_input_index >= (int)tree_data->nodes[p_input_node].connections.size()) {
		return CONNECTION_ERROR_NO_INPUT_INDEX;
	}
	if (tree_data->nodes[p_input_node].connections[p_input_index] != String()) {
		return CONNECTION_ERROR_CONNECTION_EXISTS;
	}
	for (const KeyValue<String, BlendTreeData::TreeNodeEntry>& E : tree_data->nodes) {
		for (uint32_t i = 0; i < E.value.connections.size(); i++) {
			if (E.value.connections[i] == p_output_node) {
				return CONNECTION_ERROR_CONNECTION_EXISTS;
			}
		}
	}
	return CONNECTION_OK;
}

void AnimationNode::connect_node(
	const String& p_input_node, int p_input_index, const String& p_output_node)
{
	ERR_FAIL_NULL(tree_data);
	ConnectionError err = can_connect_node(p_input_node, p_input_index, p_output_node);
	ERR_FAIL_COND(err != CONNECTION_OK);
	tree_data->nodes[p_input_node].connections[p_input_index] = p_output_node;
	emit_changed();
}

void AnimationNode::disconnect_node(const String& p_node, int p_input_index)
{
	ERR_FAIL_NULL(tree_data);
	ERR_FAIL_COND(!tree_data->nodes.has(p_node));
	ERR_FAIL_INDEX(p_input_index, (int)tree_data->nodes[p_node].connections.size());
	tree_data->nodes[p_node].connections[p_input_index] = String();
	emit_changed();
}

void AnimationNode::_initialize_node_tree()
{
	if (!tree_data) {
		return;
	}
	Ref<AnimationNode> output;
	output.instantiate(NODE_OUTPUT);
	BlendTreeData::TreeNodeEntry n;
	n.node = output;
	n.position = Vector2(300, 150);
	n.connections.resize(1);
	tree_data->nodes[SceneString(output)] = std::move(n);
}

void AnimationNode::add_node(
	const String& p_name, const Ref<AnimationNode>& p_node, const Vector2& p_position)
{
	ERR_FAIL_COND(p_node.is_null());
	ERR_FAIL_COND(String(p_name).contains_char('/'));

	if (kind == KIND_BLEND_TREE && tree_data) {
		ERR_FAIL_COND(tree_data->nodes.has(p_name));
		BlendTreeData::TreeNodeEntry entry;
		entry.node = p_node;
		entry.position = p_position;
		entry.connections.resize(p_node->get_input_count());
		tree_data->nodes[p_name] = std::move(entry);
		_add_node(p_node);
		emit_changed();
		_tree_changed();
	}
	else if (kind == KIND_STATE_MACHINE && sm_data) {
		ERR_FAIL_COND(sm_data->states.has(p_name));
		StateMachineData::StateEntry state_new;
		state_new.node = p_node;
		state_new.position = p_position;
		sm_data->states[p_name] = state_new;
		_add_node(p_node);
		emit_changed();
		_tree_changed();
	}
}

void AnimationNode::replace_node(const String& p_name, Ref<AnimationNode> p_node)
{
	ERR_FAIL_NULL(sm_data);
	ERR_FAIL_COND(!sm_data->states.has(p_name));
	ERR_FAIL_COND(p_node.is_null());
	ERR_FAIL_COND(String(p_name).contains_char('/'));

	if (sm_data->states[p_name].node.is_valid()) {
		_remove_node(sm_data->states[p_name].node);
	}
	sm_data->states[p_name].node = p_node;
	_add_node(p_node);
	emit_changed();
	_tree_changed();
}

void AnimationNode::remove_node(const String& p_name)
{
	if (kind == KIND_BLEND_TREE && tree_data) {
		ERR_FAIL_COND(!tree_data->nodes.has(p_name));
		ERR_FAIL_COND(p_name == SceneString(output));
		if (tree_data->nodes[p_name].node.is_valid()) {
			_remove_node(tree_data->nodes[p_name].node);
		}
		for (KeyValue<String, BlendTreeData::TreeNodeEntry>& E : tree_data->nodes) {
			for (uint32_t i = 0; i < E.value.connections.size(); i++) {
				if (E.value.connections[i] == p_name) {
					E.value.connections[i] = String();
				}
			}
		}
		tree_data->nodes.erase(p_name);
		emit_changed();
		_tree_changed();
	}
	else if (kind == KIND_STATE_MACHINE && sm_data) {
		ERR_FAIL_COND(!sm_data->states.has(p_name));
		ERR_FAIL_COND(p_name == SceneString(Start) || p_name == SceneString(End));
		if (sm_data->states[p_name].node.is_valid()) {
			_remove_node(sm_data->states[p_name].node);
		}
		sm_data->states.erase(p_name);
		emit_changed();
		_tree_changed();
	}
}

void AnimationNode::rename_node(const String& p_name, const String& p_new_name)
{
	ERR_FAIL_COND(String(p_new_name).contains_char('/'));
	if (p_name == p_new_name) {
		return;
	}
	if (kind == KIND_BLEND_TREE && tree_data) {
		ERR_FAIL_COND(!tree_data->nodes.has(p_name));
		ERR_FAIL_COND(tree_data->nodes.has(p_new_name));
		ERR_FAIL_COND(p_name == SceneString(output));
		BlendTreeData::TreeNodeEntry entry = std::move(tree_data->nodes[p_name]);
		tree_data->nodes.erase(p_name);
		tree_data->nodes[p_new_name] = std::move(entry);
		for (KeyValue<String, BlendTreeData::TreeNodeEntry>& E : tree_data->nodes) {
			for (uint32_t i = 0; i < E.value.connections.size(); i++) {
				if (E.value.connections[i] == p_name) {
					E.value.connections[i] = p_new_name;
				}
			}
		}
		emit_changed();
		_tree_changed();
	}
	else if (kind == KIND_STATE_MACHINE && sm_data) {
		ERR_FAIL_COND(!sm_data->states.has(p_name));
		ERR_FAIL_COND(sm_data->states.has(p_new_name));
		ERR_FAIL_COND(p_name == SceneString(Start) || p_name == SceneString(End));
		StateMachineData::StateEntry entry = sm_data->states[p_name];
		sm_data->states.erase(p_name);
		sm_data->states[p_new_name] = entry;
		emit_changed();
		_tree_changed();
	}
}

void AnimationNode::set_state_machine_type(StateMachineType p_state_machine_type)
{
	if (sm_data) {
		sm_data->state_machine_type = p_state_machine_type;
	}
}

AnimationNode::StateMachineType AnimationNode::get_state_machine_type() const
{
	return sm_data ? sm_data->state_machine_type : STATE_MACHINE_TYPE_ROOT;
}

void AnimationNode::set_allow_transition_to_self(bool p_enable)
{
	if (kind == KIND_BLEND_NODE && blend_data) {
		blend_data->allow_transition_to_self = p_enable;
	}
	else if (kind == KIND_STATE_MACHINE && sm_data) {
		sm_data->allow_transition_to_self = p_enable;
	}
}

bool AnimationNode::is_allow_transition_to_self() const
{
	if (kind == KIND_BLEND_NODE && blend_data) {
		return blend_data->allow_transition_to_self;
	}
	if (kind == KIND_STATE_MACHINE && sm_data) {
		return sm_data->allow_transition_to_self;
	}
	return false;
}

void AnimationNode::set_reset_ends(bool p_enable)
{
	if (sm_data) {
		sm_data->reset_ends = p_enable;
	}
}

bool AnimationNode::are_ends_reset() const
{
	return sm_data ? sm_data->reset_ends : false;
}

Ref<AnimationNode> AnimationNode::get_node(const String& p_name) const
{
	if (kind == KIND_BLEND_TREE && tree_data) {
		const BlendTreeData::TreeNodeEntry* node = tree_data->nodes.getptr(p_name);
		ERR_FAIL_NULL_V(node, Ref<AnimationNode>());
		return node->node;
	}
	if (kind == KIND_STATE_MACHINE && sm_data) {
		ERR_FAIL_COND_V_EDMSG(!sm_data->states.has(p_name), Ref<AnimationNode>(),
			String(p_name) + " is not found current state.");
		return sm_data->states[p_name].node;
	}
	return Ref<AnimationNode>();
}

String AnimationNode::get_node_name(const Ref<AnimationNode>& p_node) const
{
	if (sm_data) {
		for (const KeyValue<String, StateMachineData::StateEntry>& E : sm_data->states) {
			if (E.value.node == p_node) {
				return E.key;
			}
		}
	}
	ERR_FAIL_V(String());
}

bool AnimationNode::has_node(const String& p_name) const
{
	if (kind == KIND_BLEND_TREE && tree_data) {
		return tree_data->nodes.has(p_name);
	}
	if (kind == KIND_STATE_MACHINE && sm_data) {
		return sm_data->states.has(p_name);
	}
	return false;
}

LocalVector<String> AnimationNode::get_node_list() const
{
	LocalVector<String> list;
	if (kind == KIND_BLEND_TREE && tree_data) {
		list.reserve(tree_data->nodes.size());
		for (const KeyValue<String, BlendTreeData::TreeNodeEntry>& E : tree_data->nodes) {
			list.push_back(E.key);
		}
		list.sort();
	}
	else if (kind == KIND_STATE_MACHINE && sm_data) {
		list.reserve(sm_data->states.size());
		for (const KeyValue<String, StateMachineData::StateEntry>& E : sm_data->states) {
			list.push_back(E.key);
		}
		list.sort();
	}
	return list;
}

bool AnimationNode::has_transition(const String&, const String&) const { return false; }
bool AnimationNode::has_transition_from(const String&) const { return false; }
bool AnimationNode::has_transition_to(const String&) const { return false; }
int AnimationNode::find_transition(const String&, const String&) const { return -1; }
Vector<int> AnimationNode::find_transition_from(const String&) const { return Vector<int>(); }
Vector<int> AnimationNode::find_transition_to(const String&) const { return Vector<int>(); }
bool AnimationNode::_can_connect(const String& p_name) { return sm_data && sm_data->states.has(p_name); }
bool AnimationNode::_check_advance_condition(const Ref<AnimationNode>,
	const Ref<AnimationNodeStateMachineTransition>) const
{
	return false;
}

Ref<AnimationNodeStateMachineTransition> AnimationNode::get_transition(int p_transition) const
{
	ERR_FAIL_INDEX_V(p_transition, 0, Ref<AnimationNodeStateMachineTransition>());
	return Ref<AnimationNodeStateMachineTransition>();
}
String AnimationNode::get_transition_from(int p_transition) const { ERR_FAIL_INDEX_V(p_transition, 0, String()); return String(); }
String AnimationNode::get_transition_to(int p_transition) const { ERR_FAIL_INDEX_V(p_transition, 0, String()); return String(); }
bool AnimationNode::is_transition_across_group(int p_transition) const { ERR_FAIL_INDEX_V(p_transition, 0, false); return false; }
int AnimationNode::get_transition_count() const { return 0; }
void AnimationNode::remove_transition(const String&, const String&) {}
void AnimationNode::remove_transition_by_index(int) {}

void AnimationNode::set_graph_offset(const Vector2& p_offset)
{
	if (kind == KIND_BLEND_TREE && tree_data) {
		tree_data->graph_offset = p_offset;
	}
	else if (kind == KIND_STATE_MACHINE && sm_data) {
		sm_data->graph_offset = p_offset;
	}
}

Vector2 AnimationNode::get_graph_offset() const
{
	if (kind == KIND_BLEND_TREE && tree_data) {
		return tree_data->graph_offset;
	}
	if (kind == KIND_STATE_MACHINE && sm_data) {
		return sm_data->graph_offset;
	}
	return Vector2();
}

void AnimationNode::reset_state()
{
	if (kind == KIND_STATE_MACHINE && sm_data) {
		sm_data->states.clear();
		sm_data->playback = "playback";
		sm_data->graph_offset = Vector2();

		Ref<AnimationNode> s;
		s.instantiate(KIND_BASE);
		s->set_endpoint_type(ENDPOINT_START);
		StateMachineData::StateEntry start;
		start.node = s;
		start.position = Vector2(200, 100);
		sm_data->states[SceneString(Start)] = start;

		Ref<AnimationNode> e;
		e.instantiate(KIND_BASE);
		e->set_endpoint_type(ENDPOINT_END);
		StateMachineData::StateEntry end;
		end.node = e;
		end.position = Vector2(900, 100);
		sm_data->states[SceneString(End)] = end;

		emit_changed();
		_tree_changed();
	}
}

void AnimationNode::set_node_position(const String& p_name, const Vector2& p_position)
{
	if (kind == KIND_BLEND_TREE && tree_data) {
		ERR_FAIL_COND(!tree_data->nodes.has(p_name));
		tree_data->nodes[p_name].position = p_position;
	}
	else if (kind == KIND_STATE_MACHINE && sm_data) {
		ERR_FAIL_COND(!sm_data->states.has(p_name));
		sm_data->states[p_name].position = p_position;
	}
}

Vector2 AnimationNode::get_node_position(const String& p_name) const
{
	if (kind == KIND_BLEND_TREE && tree_data) {
		ERR_FAIL_COND_V(!tree_data->nodes.has(p_name), Vector2());
		return tree_data->nodes[p_name].position;
	}
	if (kind == KIND_STATE_MACHINE && sm_data) {
		ERR_FAIL_COND_V(!sm_data->states.has(p_name), Vector2());
		return sm_data->states[p_name].position;
	}
	return Vector2();
}

Vector<String> AnimationNode::get_nodes_with_transitions_from(const String&) const { return Vector<String>(); }
Vector<String> AnimationNode::get_nodes_with_transitions_to(const String&) const { return Vector<String>(); }
bool AnimationNode::can_edit_node(String const&) const { return true; }

bool AnimationNode::is_parameter_read_only(const String& p_parameter) const
{
	if (p_parameter == current_length || p_parameter == current_position ||
		p_parameter == current_delta) {
		return true;
	}

	if (kind == KIND_BLEND_NODE && blend_data) {
		if (blend_data->node_type == NODE_ONESHOT) {
			return p_parameter == blend_data->active || p_parameter == blend_data->internal_active;
		}
		if (blend_data->node_type == NODE_TRANSITION) {
			return p_parameter == blend_data->current_state ||
				   p_parameter == blend_data->current_index;
		}
	}
	else if (kind == KIND_STATE_MACHINE && sm_data) {
		return p_parameter == sm_data->playback;
	}

	return false;
}

void AnimationNode::validate_node(const AnimationTree* p_tree, const String& p_path) const
{
	switch (kind) {
	case KIND_BLEND_NODE: {
		if (blend_data && blend_data->node_type == NODE_ANIMATION) {
			const Ref<Animation>& animation_resource =
				p_tree->get_animation_or_null(blend_data->animation);
			if (animation_resource.is_null()) {
				add_validation_error(p_tree, p_path,
					vformat(RTR("Animation '%s' not found."), blend_data->animation));
			}
		}
	} break;
	case KIND_BLEND_TREE: {
		if (!tree_data) {
			break;
		}
		const LocalVector<String>* output_connections =
			get_node_connection_array(SceneString(output));
		if (output_connections && output_connections->size() > 0) {
			const String& node_name = (*output_connections)[0];
			if (!tree_data->nodes.getptr(node_name)) {
				add_validation_error(p_tree, String(p_path) + SceneString(output) + "/",
					RTR("Nothing connected to output."));
			}
		}
		for (const KeyValue<String, BlendTreeData::TreeNodeEntry>& E : tree_data->nodes) {
			if (E.key == SceneString(output)) {
				continue;
			}
			for (uint32_t input = 0; input < E.value.connections.size(); input++) {
				const String& connected_node_name = E.value.connections[input];
				if (!tree_data->nodes.getptr(connected_node_name)) {
					String path = String(p_path) + String(E.key) + "/";
					add_validation_error(p_tree, path, "Nothing connected to", input);
				}
			}
		}
	} break;
	case KIND_BLEND_SPACE_1D:
	case KIND_BLEND_SPACE_2D: {
		if (!space_data) {
			break;
		}
		if (kind == KIND_BLEND_SPACE_1D) {
			if (get_blend_point_count() == 0) {
				add_validation_error(p_tree, p_path, RTR(k_blend_space_err_no_point));
			}
		}
		else {
			const_cast<AnimationNode*>(this)->_update_triangles();
			if (get_triangle_count() == 0) {
				add_validation_error(p_tree, p_path, RTR(k_blend_space_err_no_triangle));
			}
		}
		const_cast<AnimationNode*>(this)->_check_can_sync();
		if (space_data->is_contain_invalid_point) {
			add_validation_error(p_tree, p_path, RTR(k_blend_space_err_invalid_point));
		}
	} break;
	case KIND_BASE:
	case KIND_STATE_MACHINE:
		break;
	}
}

void AnimationNode::blend_animation(ProcessState& p_process_state,
	AnimationNodeInstance& p_instance, const String& p_animation,
	AnimationMixer::PlaybackInfo& p_playback_info)
{
	tuple_get<8>(p_playback_info) = &p_instance.track_weights;
	tuple_get<0>(p_process_state)->make_animation_instance(p_animation, p_playback_info);
}

void AnimationNode::add_validation_error(const AnimationTree* p_tree, const String& p_path,
	const String& p_error, int p_input_index) const
{
	p_tree->_add_validation_error(p_path, p_error, p_input_index);
}

void AnimationNode::make_invalid(
	ProcessState& p_process_state, AnimationNodeInstance& p_instance, const String& p_reason)
{
	tuple_get<4>(p_process_state) = false;

	// TODO:
	// Currently, if the AnimationTree stops due to an error as valid state at runtime, there is no
	// way for the user to be aware of the error. I assume we should output an error when there is a
	// change in tuple_get<4>(p_process_state) between frames. Caching invalid_instance and checking the
	// difference every frame is accurate, but it is somewhat costly and therefore likely not
	// preferred. If we were to implement it, we should add an option in the project settings'
	// animation tab, like `enum PrintErrorMode: {NONE, LOOSE, STRICT}`.
	InvalidInstance& invalid_instance = tuple_get<5>(p_process_state)[p_instance.path];
	invalid_instance.first.push_back(p_reason);
}

AnimationNode::NodeTimeInfo AnimationNode::blend_input(ProcessState& p_process_state,
	AnimationNodeInstance& p_instance, int p_input,
	const AnimationMixer::PlaybackInfo& p_playback_info, FilterAction p_filter, bool p_sync,
	bool p_test_only)
{
	ERR_FAIL_INDEX_V(p_input, (int64_t)inputs.size(), NodeTimeInfo());

	AnimationNodeInstance* node_instance = nullptr;
	if (likely(p_instance.connection_instances.size() > 0)) {
		node_instance = p_instance.connection_instances[p_input];
	}
	if (unlikely(!node_instance)) {
		if (!p_test_only && p_instance.is_blended()) {
			make_invalid(p_process_state, p_instance,
				vformat(RTR("Nothing connected to input %d."), p_input));
		}
		return NodeTimeInfo();
	}

	real_t activity = 0.0;

	NodeTimeInfo nti = _blend_node(p_process_state, p_instance, *node_instance, p_playback_info,
		p_filter, p_sync, p_test_only, &activity);

#ifdef ENABLE_ACTIVITY_TRACKING
	LocalVector<AnimationNodeInstance::Activity>& input_activity = p_instance.input_activity;
	input_activity[p_input].first = tuple_get<6>(p_process_state);
	input_activity[p_input].second = activity;
#endif

	return nti;
}

AnimationNode::NodeTimeInfo AnimationNode::blend_node(ProcessState& p_process_state,
	AnimationNodeInstance& p_instance, AnimationNodeInstance* p_other,
	const AnimationMixer::PlaybackInfo& p_playback_info, FilterAction p_filter, bool p_sync,
	bool p_test_only)
{
	ERR_FAIL_NULL_V(p_other, NodeTimeInfo());
	return _blend_node(p_process_state, p_instance, *p_other, p_playback_info, p_filter, p_sync,
		p_test_only, nullptr);
}

AnimationNode::NodeTimeInfo AnimationNode::_blend_node(ProcessState& p_process_state,
	AnimationNodeInstance& p_instance, AnimationNodeInstance& p_other,
	AnimationMixer::PlaybackInfo p_playback_info, FilterAction p_filter, bool p_sync,
	bool p_test_only, real_t* r_activity)
{
	int blend_count = p_instance.track_weights.size();

	if ((int64_t)p_other.track_weights.size() != blend_count) {
		p_other.track_weights.resize(blend_count);
	}

	real_t* blendw = p_other.track_weights.ptr();
	const real_t* blendr = p_instance.track_weights.ptr();

	bool any_valid = false;

	if (has_filter() && is_filter_enabled() && p_filter != FILTER_IGNORE) {
		_update_filter_cache(p_process_state, p_instance);
		// All to zero by default.
		memset(blendw, 0, sizeof(real_t) * blend_count);

		for (const int idx : p_instance.filtered_track_indices_cache) {
			blendw[idx] = 1.0; // Filtered goes to one.
		}

		switch (p_filter) {
		case FILTER_IGNORE:
			break; // Will not happen anyway.
		case FILTER_PASS: {
			// Values filtered pass, the rest don't.
			for (int i = 0; i < blend_count; i++) {
				if (blendw[i] == 0) { // Not filtered, does not pass.
					continue;
				}

				blendw[i] = blendr[i] * tuple_get<7>(p_playback_info);
				if (!Math::is_zero_approx(blendw[i])) {
					any_valid = true;
				}
			}

		} break;
		case FILTER_STOP: {
			// Values filtered don't pass, the rest are blended.

			for (int i = 0; i < blend_count; i++) {
				if (blendw[i] > 0) { // Filtered, does not pass.
					continue;
				}

				blendw[i] = blendr[i] * tuple_get<7>(p_playback_info);
				if (!Math::is_zero_approx(blendw[i])) {
					any_valid = true;
				}
			}

		} break;
		case FILTER_BLEND: {
			// Filtered values are blended, the rest are passed without blending.

			for (int i = 0; i < blend_count; i++) {
				if (blendw[i] == 1.0) {
					blendw[i] = blendr[i] * tuple_get<7>(p_playback_info); // Filtered, blend.
				}
				else {
					blendw[i] = blendr[i]; // Not filtered, do not blend.
				}

				if (!Math::is_zero_approx(blendw[i])) {
					any_valid = true;
				}
			}

		} break;
		}
	}
	else {
		for (int i = 0; i < blend_count; i++) {
			// Regular blend.
			blendw[i] = blendr[i] * tuple_get<7>(p_playback_info);
			if (!Math::is_zero_approx(blendw[i])) {
				any_valid = true;
			}
		}
	}

	if (r_activity) {
		*r_activity = 0;
#ifdef ENABLE_ACTIVITY_TRACKING
		for (int i = 0; i < blend_count; i++) {
			*r_activity = MAX(*r_activity, Math::abs(blendw[i]));
		}
#endif
	}

	// This process, which depends on p_sync is needed to process sync correctly in the case of
	// that a synced AnimationNode exists under an un-synced AnimationNode.
	if (!tuple_get<4>(p_playback_info) && !p_sync && !any_valid) {
		tuple_get<1>(p_playback_info) = 0.0;
	}
	p_other.blended = any_valid;
	return p_other.resource->_pre_process(p_process_state, p_other, p_playback_info, p_test_only);
}

void AnimationNode::get_child_nodes(LocalVector<ChildNode>* r_child_nodes)
{
	if (!r_child_nodes) {
		return;
	}
	switch (kind) {
	case KIND_BLEND_TREE: {
		if (tree_data) {
			for (const KeyValue<String, BlendTreeData::TreeNodeEntry>& E : tree_data->nodes) {
				r_child_nodes->push_back(ChildNode(E.key, E.value.node));
			}
		}
	} break;
	case KIND_BLEND_SPACE_1D:
	case KIND_BLEND_SPACE_2D: {
		if (space_data) {
			for (int i = 0; i < space_data->blend_points_used; i++) {
				r_child_nodes->push_back(ChildNode(
					space_data->blend_points[i].name, space_data->blend_points[i].node));
			}
		}
	} break;
	case KIND_STATE_MACHINE: {
		if (sm_data) {
			Vector<String> nodes;
			for (const KeyValue<String, StateMachineData::StateEntry>& E : sm_data->states) {
				nodes.push_back(E.key);
			}
			nodes.sort();
			for (int i = 0; i < nodes.size(); i++) {
				r_child_nodes->push_back(ChildNode(nodes[i], sm_data->states[nodes[i]].node));
			}
		}
	} break;
	case KIND_BASE:
	case KIND_BLEND_NODE:
		break;
	}
}

String AnimationNode::get_caption() const
{
	switch (kind) {
	case KIND_BLEND_NODE: {
		if (!blend_data) {
			return "Node";
		}
		switch (blend_data->node_type) {
		case NODE_ANIMATION:
			return "Animation";
		case NODE_ONESHOT:
			return "OneShot";
		case NODE_ADD:
			return blend_data->three_way ? "Add3" : "Add2";
		case NODE_BLEND:
			return blend_data->three_way ? "Blend3" : "Blend2";
		case NODE_SUB:
			return "Sub2";
		case NODE_TIME_SCALE:
			return "TimeScale";
		case NODE_TIME_SEEK:
			return "TimeSeek";
		case NODE_TRANSITION:
			return "Transition";
		case NODE_OUTPUT:
			return "Output";
		}
	} break;
	case KIND_BLEND_TREE:
		return "BlendTree";
	case KIND_BLEND_SPACE_1D:
		return "BlendSpace1D";
	case KIND_BLEND_SPACE_2D:
		return "BlendSpace2D";
	case KIND_STATE_MACHINE:
		return "StateMachine";
	case KIND_BASE:
		break;
	}
	if (endpoint_type == ENDPOINT_START) {
		return "Start";
	}
	if (endpoint_type == ENDPOINT_END) {
		return "End";
	}
	return "Node";
}

void AnimationNode::set_use_sync(bool p_sync)
{
	if ((kind == KIND_BLEND_SPACE_1D || kind == KIND_BLEND_SPACE_2D) && space_data) {
		space_data->sync_mode = p_sync ? SYNC_MODE_INDEPENDENT : SYNC_MODE_NONE;
		return;
	}
	sync = p_sync;
}

bool AnimationNode::is_using_sync() const
{
	if ((kind == KIND_BLEND_SPACE_1D || kind == KIND_BLEND_SPACE_2D) && space_data) {
		return space_data->sync_mode != SYNC_MODE_NONE;
	}
	return sync;
}

bool AnimationNode::add_input(const String& p_name)
{
	ERR_FAIL_COND_V(p_name.contains_char('.') || p_name.contains_char('/'), false);
	inputs.push_back(p_name);
	if (kind == KIND_BLEND_NODE && blend_data && blend_data->node_type == NODE_TRANSITION) {
		blend_data->input_data.push_back(INPUT_RESET);
	}
	emit_changed();
	return true;
}

void AnimationNode::remove_input(int p_index)
{
	ERR_FAIL_INDEX(p_index, (int64_t)inputs.size());
	if (kind == KIND_BLEND_NODE && blend_data && blend_data->node_type == NODE_TRANSITION &&
		p_index < (int)blend_data->input_data.size()) {
		blend_data->input_data.remove_at(p_index);
	}
	inputs.remove_at(p_index);
	emit_changed();
}

bool AnimationNode::set_input_name(int p_input, const String& p_name)
{
	if (kind == KIND_BLEND_NODE && blend_data && blend_data->node_type == NODE_TRANSITION) {
		return false;
	}
	ERR_FAIL_INDEX_V(p_input, (int64_t)inputs.size(), false);
	ERR_FAIL_COND_V(p_name.contains_char('.') || p_name.contains_char('/'), false);
	inputs[p_input] = p_name;
	emit_changed();
	return true;
}

String AnimationNode::get_input_name(int p_input) const
{
	ERR_FAIL_INDEX_V(p_input, (int64_t)inputs.size(), String());
	return inputs[p_input];
}

int AnimationNode::get_input_count() const { return inputs.size(); }

int AnimationNode::find_input(const String& p_name) const
{
	int idx = -1;
	for (int i = 0; i < (int64_t)inputs.size(); i++) {
		if (inputs[i] == p_name) {
			idx = i;
			break;
		}
	}
	return idx;
}

AnimationNode::NodeTimeInfo AnimationNode::_process(ProcessState& p_process_state,
	AnimationNodeInstance& p_instance, const AnimationMixer::PlaybackInfo& p_playback_info,
	bool p_test_only)
{
	switch (kind) {
	case KIND_BLEND_NODE: {
		if (blend_data && blend_data->node_type == NODE_OUTPUT) {
			AnimationMixer::PlaybackInfo pi = p_playback_info;
			tuple_get<7>(pi) = 1.0;
			return blend_input(
				p_process_state, p_instance, 0, pi, FILTER_IGNORE, true, p_test_only);
		}
		return NodeTimeInfo();
	}
	case KIND_BLEND_TREE: {
		ERR_FAIL_NULL_V(tree_data, NodeTimeInfo());
		const Ref<AnimationNode> output = tree_data->nodes[SceneString(output)].node;
		ERR_FAIL_COND_V(output.is_null() || output->get_kind() != KIND_BLEND_NODE ||
							output->get_node_type() != NODE_OUTPUT,
			NodeTimeInfo());

		AnimationMixer::PlaybackInfo pi = p_playback_info;
		tuple_get<7>(pi) = 1.0;

		AnimationNodeInstance& output_instance =
			p_instance.get_child_instance_by_path(SceneString(output));
		return _blend_node(p_process_state, p_instance, output_instance, pi, FILTER_IGNORE, true,
			p_test_only, nullptr);
	}
	case KIND_BLEND_SPACE_1D:
	case KIND_BLEND_SPACE_2D:
	case KIND_STATE_MACHINE:
		return NodeTimeInfo();
	case KIND_BASE:
		break;
	}
	NodeTimeInfo nti;
	tuple_get<2>(nti) = 0.0;
	return nti;
}

void AnimationNode::set_filter_path(const NodePath& p_path, bool p_enable)
{
	if (p_enable) {
		(void)p_path.hash(); // Make sure the cache is valid.
		filter.insert(p_path);
	}
	else {
		filter.erase(p_path);
	}
	_mark_filters_dirty();
}

void AnimationNode::set_filter_enabled(bool p_enable)
{
	filter_enabled = p_enable;
	_mark_filters_dirty();
}

bool AnimationNode::is_filter_enabled() const { return filter_enabled; }

void AnimationNode::_mark_filters_dirty()
{
	filters_version++;
	if (unlikely(filters_version == 0)) {
		filters_version = 1;
	}
}

void AnimationNode::set_deletable(bool p_closable) { closable = p_closable; }

bool AnimationNode::is_deletable() const { return closable; }

bool AnimationNode::is_process_testing() const
{
	ERR_FAIL_NULL_V(tls_process_state, false);
	return tuple_get<3>(*(tls_process_state));
}

bool AnimationNode::is_path_filtered(const NodePath& p_path) const { return filter.has(p_path); }

void AnimationNode::_update_filter_cache(
	const ProcessState& p_process_state, const AnimationNodeInstance& p_instance)
{
	bool filters_dirty = p_instance.filters_version != filters_version;
	if (!tuple_get<2>(p_process_state) && !filters_dirty) {
		return; // Cache is valid.
	}

	p_instance.filtered_track_indices_cache.clear();
	if (p_instance.filtered_track_indices_cache.size() < filter.size()) {
		p_instance.filtered_track_indices_cache.reserve(filter.size());
	}

	for (const NodePath& path : filter) {
		if (const int* p = tuple_get<1>(p_process_state)->getptr(path)) {
			p_instance.filtered_track_indices_cache.push_back(*p);
		}
	}
	p_instance.filters_version = filters_version;
}

Ref<AnimationNode> AnimationNode::find_node_by_path(const String& p_name) const
{
	Vector<String> split = p_name.split("/");
	Ref<AnimationNode> ret = const_cast<AnimationNode*>(this);
	for (int i = 0; i < split.size(); i++) {
		ret = ret->get_child_by_name(split[i]);
		if (ret.is_null()) {
			break;
		}
	}
	return ret;
}

void AnimationNode::blend_animation_ex(const String& p_animation, double p_time, double p_delta,
	bool p_seeked, bool p_is_external_seeking, real_t p_blend, Animation::LoopedFlag p_looped_flag)
{
	ERR_FAIL_NULL(tls_process_state);
	ERR_FAIL_NULL(current_instance);

	AnimationMixer::PlaybackInfo info;
	tuple_get<0>(info) = p_time;
	tuple_get<1>(info) = p_delta;
	tuple_get<4>(info) = p_seeked;
	tuple_get<5>(info) = p_is_external_seeking;
	tuple_get<7>(info) = p_blend;
	tuple_get<6>(info) = p_looped_flag;

	blend_animation(*tls_process_state, *current_instance, p_animation, info);
}

double AnimationNode::blend_node_ex(const String& p_sub_path, const Ref<AnimationNode>& p_node,
	double p_time, bool p_seek, bool p_is_external_seeking, real_t p_blend, FilterAction p_filter,
	bool p_sync, bool p_test_only)
{
	ERR_FAIL_NULL_V(tls_process_state, 0.0);
	ERR_FAIL_NULL_V(current_instance, 0.0);

	AnimationNodeInstance* other_instance =
		current_instance->get_child_instance_by_path_or_null(p_sub_path);
	ERR_FAIL_NULL_V_MSG(other_instance, 0.0,
		vformat("The sub-path '%s' does not exist under the current node instance.",
			String(p_sub_path)));

	AnimationMixer::PlaybackInfo info;
	tuple_get<0>(info) = p_time;
	tuple_get<4>(info) = p_seek;
	tuple_get<5>(info) = p_is_external_seeking;
	tuple_get<7>(info) = p_blend;

	NodeTimeInfo nti = blend_node(
		*tls_process_state, *current_instance, other_instance, info, p_filter, p_sync, p_test_only);
	return tuple_get<0>(nti) - tuple_get<1>(nti);
}

double AnimationNode::blend_input_ex(int p_input, double p_time, bool p_seek,
	bool p_is_external_seeking, real_t p_blend, FilterAction p_filter, bool p_sync,
	bool p_test_only)
{
	ERR_FAIL_NULL_V(tls_process_state, 0.0);
	ERR_FAIL_NULL_V(current_instance, 0.0);

	AnimationMixer::PlaybackInfo info;
	tuple_get<0>(info) = p_time;
	tuple_get<4>(info) = p_seek;
	tuple_get<5>(info) = p_is_external_seeking;
	tuple_get<7>(info) = p_blend;

	NodeTimeInfo nti = blend_input(
		*tls_process_state, *current_instance, p_input, info, p_filter, p_sync, p_test_only);
	return tuple_get<0>(nti) - tuple_get<1>(nti);
}

#ifdef TOOLS_ENABLED

#endif

AnimationNode::AnimationNode(Kind p_kind) : kind(p_kind)
{
	switch (kind) {
	case KIND_BASE:
		break;
	case KIND_BLEND_NODE: {
		blend_data = memnew(BlendNodeData);
		_init_blend_node_inputs();
	} break;
	case KIND_BLEND_TREE: {
		tree_data = memnew(BlendTreeData);
		root_node = true;
		_initialize_node_tree();
	} break;
	case KIND_BLEND_SPACE_1D:
	case KIND_BLEND_SPACE_2D: {
		space_data = memnew(BlendSpaceData);
		root_node = true;
	} break;
	case KIND_STATE_MACHINE: {
		sm_data = memnew(StateMachineData);
		root_node = true;

		Ref<AnimationNode> s;
		s.instantiate(KIND_BASE);
		s->set_endpoint_type(ENDPOINT_START);
		StateMachineData::StateEntry start;
		start.node = s;
		start.position = Vector2(200, 100);
		sm_data->states[SceneString(Start)] = start;

		Ref<AnimationNode> e;
		e.instantiate(KIND_BASE);
		e->set_endpoint_type(ENDPOINT_END);
		StateMachineData::StateEntry end;
		end.node = e;
		end.position = Vector2(900, 100);
		sm_data->states[SceneString(End)] = end;
	} break;
	}
}

AnimationNode::AnimationNode(NodeType p_type, bool p_three_way) : kind(KIND_BLEND_NODE)
{
	blend_data = memnew(BlendNodeData);
	blend_data->node_type = p_type;
	blend_data->three_way = p_three_way;
	_init_blend_node_inputs();
}

AnimationNode::AnimationNode(Dimension p_dimension)
	: kind(p_dimension == DIMENSION_2D ? KIND_BLEND_SPACE_2D : KIND_BLEND_SPACE_1D)
{
	space_data = memnew(BlendSpaceData);
	root_node = true;
}

AnimationNode::~AnimationNode()
{
	if (blend_data) {
		memdelete(blend_data);
		blend_data = nullptr;
	}
	if (tree_data) {
		memdelete(tree_data);
		tree_data = nullptr;
	}
	if (space_data) {
		memdelete(space_data);
		space_data = nullptr;
	}
	if (sm_data) {
		memdelete(sm_data);
		sm_data = nullptr;
	}
}

bool AnimationNode::has_filter() const
{
	if (kind == KIND_BLEND_NODE && blend_data) {
		switch (blend_data->node_type) {
		case NODE_ONESHOT:
		case NODE_ADD:
		case NODE_SUB:
			return true;
		case NODE_BLEND:
			return !blend_data->three_way;
		case NODE_ANIMATION:
		case NODE_TIME_SCALE:
		case NODE_TIME_SEEK:
		case NODE_TRANSITION:
		case NODE_OUTPUT:
			return false;
		}
	}
	return false;
}

Ref<AnimationNode> AnimationNode::get_child_by_name(const String& p_name) const
{
	switch (kind) {
	case KIND_BLEND_TREE:
	case KIND_STATE_MACHINE:
		return get_node(p_name);
	case KIND_BLEND_SPACE_1D:
	case KIND_BLEND_SPACE_2D: {
		int point_index = find_blend_point_by_name(p_name);
		if (point_index != -1) {
			return get_blend_point_node(point_index);
		}
		return Ref<AnimationNode>();
	}
	case KIND_BASE:
	case KIND_BLEND_NODE:
		break;
	}
	return Ref<AnimationNode>();
}

void AnimationNode::_tree_changed()
{
	if (kind == KIND_BLEND_SPACE_1D || kind == KIND_BLEND_SPACE_2D) {
		_check_can_sync();
	}
	else if (kind == KIND_STATE_MACHINE) {
		emit_changed();
	}
}

void AnimationNode::_add_node(const Ref<AnimationNode>& p_node) {}

void AnimationNode::_remove_node(const Ref<AnimationNode>& p_node) {}

AnimationNode::NodeTimeInfo AnimationNode::_pre_process(
	AnimationNode::ProcessState&, AnimationNodeInstance&, AnimationMixer::PlaybackInfo const&, bool)
{
	return AnimationNode::NodeTimeInfo();
}

#ifdef TOOLS_ENABLED
void AnimationNode::get_argument_options(
	const String& p_function, int p_idx, List<String>* r_options) const
{
	if (!r_options) {
		return;
	}
	if (kind == KIND_BLEND_TREE && tree_data) {
		bool add_node_options = false;
		if (p_idx == 0) {
			add_node_options =
				(p_function == "get_node" || p_function == "has_node" ||
					p_function == "rename_node" || p_function == "remove_node" ||
					p_function == "set_node_position" || p_function == "get_node_position" ||
					p_function == "connect_node" || p_function == "disconnect_node");
		}
		else if (p_idx == 2) {
			add_node_options = (p_function == "connect_node" || p_function == "disconnect_node");
		}
		if (add_node_options) {
			for (const KeyValue<String, BlendTreeData::TreeNodeEntry>& E : tree_data->nodes) {
				r_options->push_back(String(E.key).quote());
			}
		}
	}
	else if (kind == KIND_STATE_MACHINE && sm_data) {
		bool add_state_options = false;
		if (p_idx == 0) {
			add_state_options =
				(p_function == "get_node" || p_function == "has_node" ||
					p_function == "rename_node" || p_function == "remove_node" ||
					p_function == "replace_node" || p_function == "set_node_position" ||
					p_function == "get_node_position");
		}
		else if (p_idx <= 1) {
			add_state_options = (p_function == "has_transition" ||
								 p_function == "add_transition" ||
								 p_function == "remove_transition");
		}
		if (add_state_options) {
			for (const KeyValue<String, StateMachineData::StateEntry>& E : sm_data->states) {
				r_options->push_back(String(E.key).quote());
			}
		}
	}
}
#endif

// ---------------------------------------------------------------------------
// AnimationNodeStateMachineTransition
// ---------------------------------------------------------------------------

void AnimationNodeStateMachineTransition::set_switch_mode(SwitchMode p_mode)
{
	switch_mode = p_mode;
}

AnimationNodeStateMachineTransition::SwitchMode
AnimationNodeStateMachineTransition::get_switch_mode() const
{
	return switch_mode;
}

void AnimationNodeStateMachineTransition::set_advance_mode(AdvanceMode p_mode)
{
	advance_mode = p_mode;
}

AnimationNodeStateMachineTransition::AdvanceMode
AnimationNodeStateMachineTransition::get_advance_mode() const
{
	return advance_mode;
}

String AnimationNodeStateMachineTransition::get_advance_condition() const
{
	return advance_condition;
}

String AnimationNodeStateMachineTransition::get_advance_condition_name() const
{
	return advance_condition_name;
}

void AnimationNodeStateMachineTransition::set_advance_expression(const String& p_expression)
{
	advance_expression = p_expression;

	String advance_expression_stripped = advance_expression.strip_edges();
	if (advance_expression_stripped == String()) {
		expression.unref();
		return;
	}

	if (expression.is_null()) {
		expression.instantiate();
	}

	expression->parse(advance_expression_stripped);
}

String AnimationNodeStateMachineTransition::get_advance_expression() const
{
	return advance_expression;
}

void AnimationNodeStateMachineTransition::set_xfade_time(float p_xfade)
{
	ERR_FAIL_COND(p_xfade < 0);
	xfade_time = p_xfade;
	emit_changed();
}

float AnimationNodeStateMachineTransition::get_xfade_time() const { return xfade_time; }

void AnimationNodeStateMachineTransition::set_xfade_curve(const Ref<Curve>& p_curve)
{
	xfade_curve = p_curve;
	emit_changed();
}

Ref<Curve> AnimationNodeStateMachineTransition::get_xfade_curve() const { return xfade_curve; }

void AnimationNodeStateMachineTransition::set_break_loop_at_end(bool p_enable)
{
	break_loop_at_end = p_enable;
	emit_changed();
}

bool AnimationNodeStateMachineTransition::is_loop_broken_at_end() const
{
	return break_loop_at_end;
}

void AnimationNodeStateMachineTransition::set_reset(bool p_reset)
{
	reset = p_reset;
	emit_changed();
}

bool AnimationNodeStateMachineTransition::is_reset() const { return reset; }

void AnimationNodeStateMachineTransition::set_priority(int p_priority)
{
	priority = p_priority;
	emit_changed();
}

int AnimationNodeStateMachineTransition::get_priority() const { return priority; }

AnimationNodeStateMachineTransition::AnimationNodeStateMachineTransition() {}

// ---------------------------------------------------------------------------
// AnimationNodeStateMachinePlayback
// ---------------------------------------------------------------------------

bool _is_grouped_state_machine(const Ref<AnimationNodeStateMachine> p_node)
{
	return p_node.is_valid() && p_node->get_kind() == AnimationNode::KIND_STATE_MACHINE &&
		   p_node->get_state_machine_type() == AnimationNodeStateMachine::STATE_MACHINE_TYPE_GROUPED;
}

void AnimationNodeStateMachinePlayback::_set_current(AnimationNode::ProcessState& p_process_state,
	AnimationNodeStateMachine* p_state_machine, const String& p_state)
{
	current = p_state;
	if (current == String()) {
		group_start_transition = Ref<AnimationNodeStateMachineTransition>();
		group_end_transition = Ref<AnimationNodeStateMachineTransition>();
		return;
	}

	AnimationTree* tree = tuple_get<0>(p_process_state);
	Ref<AnimationNodeStateMachine> anodesm = p_state_machine->find_node_by_path(current);
	if (anodesm.is_null() || anodesm->get_kind() != AnimationNode::KIND_STATE_MACHINE) {
		group_start_transition = Ref<AnimationNodeStateMachineTransition>();
		group_end_transition = Ref<AnimationNodeStateMachineTransition>();
		_signal_state_change(tree, current, true);
		return;
	}

	Vector<int> indices = p_state_machine->find_transition_to(current);
	int group_start_size = indices.size();
	if (group_start_size) {
		group_start_transition = p_state_machine->get_transition(indices[0]);
	}
	else {
		group_start_transition = Ref<AnimationNodeStateMachineTransition>();
	}

	indices = p_state_machine->find_transition_from(current);
	int group_end_size = indices.size();
	if (group_end_size) {
		group_end_transition = p_state_machine->get_transition(indices[0]);
	}
	else {
		group_end_transition = Ref<AnimationNodeStateMachineTransition>();
	}

	// Validation.
	if (anodesm->get_state_machine_type() ==
		AnimationNodeStateMachine::STATE_MACHINE_TYPE_GROUPED) {
		indices = anodesm->find_transition_from(SceneString(Start));
		int anodesm_start_size = indices.size();
		indices = anodesm->find_transition_to(SceneString(End));
		int anodesm_end_size = indices.size();
		if (group_start_size > 1) {
			WARN_PRINT_ED("There are two or more transitions to the Grouped "
						  "AnimationNodeStateMachine in AnimationNodeStateMachine: " +
						  base_path + ", which may result in unintended transitions.");
		}
		if (group_end_size > 1) {
			WARN_PRINT_ED("There are two or more transitions from the Grouped "
						  "AnimationNodeStateMachine in AnimationNodeStateMachine: " +
						  base_path + ", which may result in unintended transitions.");
		}
		if (anodesm_start_size > 1) {
			WARN_PRINT_ED("There are two or more transitions from the Start of Grouped "
						  "AnimationNodeStateMachine in AnimationNodeStateMachine: " +
						  base_path + current + ", which may result in unintended transitions.");
		}
		if (anodesm_end_size > 1) {
			WARN_PRINT_ED("There are two or more transitions to the End of Grouped "
						  "AnimationNodeStateMachine in AnimationNodeStateMachine: " +
						  base_path + current + ", which may result in unintended transitions.");
		}
		if (anodesm_start_size != group_start_size) {
			ERR_PRINT_ED("There is a mismatch in the number of start transitions in and out of the "
						 "Grouped AnimationNodeStateMachine on AnimationNodeStateMachine: " +
						 base_path + current + ".");
		}
		if (anodesm_end_size != group_end_size) {
			ERR_PRINT_ED("There is a mismatch in the number of end transitions in and out of the "
						 "Grouped AnimationNodeStateMachine on AnimationNodeStateMachine: " +
						 base_path + current + ".");
		}
	}
	else {
		_signal_state_change(tree, current, true);
	}
}

void AnimationNodeStateMachinePlayback::_set_grouped(bool p_is_grouped)
{
	is_grouped = p_is_grouped;
}

void AnimationNodeStateMachinePlayback::travel(const String& p_state, bool p_reset_on_teleport)
{
	ERR_FAIL_COND_EDMSG(is_grouped, "Grouped AnimationNodeStateMachinePlayback must be handled by "
									"parent AnimationNodeStateMachinePlayback. You need to "
									"retrieve the parent Root/Nested AnimationNodeStateMachine.");
	ERR_FAIL_COND_EDMSG(String(p_state).contains("/Start") || String(p_state).contains("/End"),
		"Grouped AnimationNodeStateMachinePlayback doesn't allow to play Start/End directly. "
		"Instead, play the prev or next state of group in the parent AnimationNodeStateMachine.");
	_travel_main(p_state, p_reset_on_teleport);
}

void AnimationNodeStateMachinePlayback::start(const String& p_state, bool p_reset)
{
	ERR_FAIL_COND_EDMSG(is_grouped, "Grouped AnimationNodeStateMachinePlayback must be handled by "
									"parent AnimationNodeStateMachinePlayback. You need to "
									"retrieve the parent Root/Nested AnimationNodeStateMachine.");
	ERR_FAIL_COND_EDMSG(String(p_state).contains("/Start") || String(p_state).contains("/End"),
		"Grouped AnimationNodeStateMachinePlayback doesn't allow to play Start/End directly. "
		"Instead, play the prev or next state of group in the parent AnimationNodeStateMachine.");
	_start_main(p_state, p_reset);
}

void AnimationNodeStateMachinePlayback::next()
{
	ERR_FAIL_COND_EDMSG(is_grouped, "Grouped AnimationNodeStateMachinePlayback must be handled by "
									"parent AnimationNodeStateMachinePlayback. You need to "
									"retrieve the parent Root/Nested AnimationNodeStateMachine.");
	_next_main();
}

void AnimationNodeStateMachinePlayback::stop()
{
	ERR_FAIL_COND_EDMSG(is_grouped, "Grouped AnimationNodeStateMachinePlayback must be handled by "
									"parent AnimationNodeStateMachinePlayback. You need to "
									"retrieve the parent Root/Nested AnimationNodeStateMachine.");
	_stop_main();
}

void AnimationNodeStateMachinePlayback::_travel_main(
	const String& p_state, bool p_reset_on_teleport)
{
	travel_request = p_state;
	reset_request_on_teleport = p_reset_on_teleport;
	stop_request = false;
}

void AnimationNodeStateMachinePlayback::_start_main(const String& p_state, bool p_reset)
{
	travel_request = String();
	path.clear();
	reset_request = p_reset;
	start_request = p_state;
	stop_request = false;
}

void AnimationNodeStateMachinePlayback::_next_main() { next_request = true; }

void AnimationNodeStateMachinePlayback::_stop_main() { stop_request = true; }

bool AnimationNodeStateMachinePlayback::is_playing() const { return playing; }

bool AnimationNodeStateMachinePlayback::is_end() const
{
	return current == SceneString(End) && fading_from == String();
}

String AnimationNodeStateMachinePlayback::get_current_node() const { return current; }

String AnimationNodeStateMachinePlayback::get_fading_from_node() const { return fading_from; }

Vector<String> AnimationNodeStateMachinePlayback::get_travel_path() const { return path; }

float AnimationNodeStateMachinePlayback::get_current_play_pos() const
{
	return tuple_get<1>(current_nti);
}

float AnimationNodeStateMachinePlayback::get_current_length() const { return tuple_get<0>(current_nti); }

float AnimationNodeStateMachinePlayback::get_fading_from_play_pos() const
{
	return tuple_get<1>(fadeing_from_nti);
}

float AnimationNodeStateMachinePlayback::get_fading_from_length() const
{
	return tuple_get<0>(fadeing_from_nti);
}

float AnimationNodeStateMachinePlayback::get_fading_time() const { return fading_time; }

float AnimationNodeStateMachinePlayback::get_fading_pos() const { return fading_pos; }

void AnimationNodeStateMachinePlayback::_clear_fading(AnimationNode::ProcessState& p_process_state,
	AnimationNodeStateMachine* p_state_machine, const String& p_state)
{
	if (!p_state.is_empty() && !_is_grouped_state_machine(p_state_machine->get_node(p_state))) {
		_signal_state_change(tuple_get<0>(p_process_state), p_state, false);
	}
	fading_from = String();
	fadeing_from_nti = AnimationNode::NodeTimeInfo();
}

void AnimationNodeStateMachinePlayback::_start(
	AnimationNode::ProcessState& p_process_state, AnimationNodeStateMachine* p_state_machine)
{
	playing = true;
	_set_current(p_process_state, p_state_machine,
		start_request != String() ? start_request : SceneString(Start));
	teleport_request = true;
	stop_request = false;
	start_request = String();
}

bool AnimationNodeStateMachinePlayback::_travel(AnimationNode::ProcessState& p_process_state,
	AnimationTree* p_tree, AnimationNodeStateMachine* p_state_machine,
	bool p_is_allow_transition_to_self, bool p_test_only)
{
	return _make_travel_path(
		p_process_state, p_tree, p_state_machine, p_is_allow_transition_to_self, path, p_test_only);
}

String AnimationNodeStateMachinePlayback::_validate_path(
	AnimationNodeStateMachine* p_state_machine, const String& p_path)
{
	if (p_state_machine->get_state_machine_type() ==
		AnimationNodeStateMachine::STATE_MACHINE_TYPE_GROUPED) {
		return p_path; // Grouped state machine doesn't allow validate-able request.
	}
	String target = p_path;
	Ref<AnimationNodeStateMachine> anodesm = p_state_machine->find_node_by_path(target);
	while (anodesm.is_valid() && anodesm->get_kind() == AnimationNode::KIND_STATE_MACHINE &&
		   anodesm->get_state_machine_type() == AnimationNodeStateMachine::STATE_MACHINE_TYPE_GROUPED) {
		Vector<int> indices = anodesm->find_transition_from(SceneString(Start));
		if (indices.size()) {
			target =
				target + "/" + anodesm->get_transition_to(indices[0]); // Find next state of Start.
		}
		else {
			break; // There is no transition in Start state of grouped state machine.
		}
		anodesm = p_state_machine->find_node_by_path(target);
	}
	return target;
}

AnimationNode::NodeTimeInfo AnimationNodeStateMachinePlayback::process(
	AnimationNode::ProcessState& p_process_state, AnimationNodeInstance& p_instance,
	AnimationNodeStateMachine* p_state_machine, const AnimationMixer::PlaybackInfo p_playback_info,
	bool p_test_only)
{
	AnimationNode::NodeTimeInfo nti =
		_process(p_process_state, p_instance, p_state_machine, p_playback_info, p_test_only);
	start_request = String();
	next_request = false;
	stop_request = false;
	reset_request_on_teleport = false;
	return nti;
}

AnimationNode::NodeTimeInfo AnimationNodeStateMachinePlayback::_process(
	AnimationNode::ProcessState& p_process_state, AnimationNodeInstance& p_instance,
	AnimationNodeStateMachine* p_state_machine, const AnimationMixer::PlaybackInfo p_playback_info,
	bool p_test_only)
{
	AnimationTree* tree = tuple_get<0>(p_process_state);

	double p_time = tuple_get<0>(p_playback_info);
	double p_delta = tuple_get<1>(p_playback_info);
	bool p_seek = tuple_get<4>(p_playback_info);
	bool p_is_external_seeking = tuple_get<5>(p_playback_info);

	// Check seek to 0 (means reset) by parent AnimationNode.
	if (Math::is_zero_approx(p_time) && p_seek && !p_is_external_seeking) {
		if (p_state_machine->get_state_machine_type() !=
				AnimationNodeStateMachine::STATE_MACHINE_TYPE_NESTED ||
			is_end() || !playing) {
			// Restart state machine.
			if (p_state_machine->get_state_machine_type() !=
				AnimationNodeStateMachine::STATE_MACHINE_TYPE_GROUPED) {
				path.clear();
				_clear_path_children(p_process_state, tree, p_state_machine, p_test_only);
			}
			_start(p_process_state, p_state_machine);
			reset_request = true;
		}
		else {
			// Reset current state.
			reset_request = true;
			teleport_request = true;
		}
	}

	if (stop_request) {
		start_request = String();
		travel_request = String();
		path.clear();
		playing = false;
		return AnimationNode::NodeTimeInfo();
	}

	if (!playing && start_request != String() && travel_request != String()) {
		return AnimationNode::NodeTimeInfo();
	}

	// Process start/travel request.
	if (start_request != String() || travel_request != String()) {
		if (p_state_machine->get_state_machine_type() !=
			AnimationNodeStateMachine::STATE_MACHINE_TYPE_GROUPED) {
			_clear_path_children(p_process_state, tree, p_state_machine, p_test_only);
		}
	}

	if (start_request != String()) {
		path.clear();
		String start_target = _validate_path(p_state_machine, start_request);
		Vector<String> start_path = String(start_target).split("/");
		start_request = start_path[0];
		if (start_path.size()) {
			_start_children(tree, p_state_machine, start_target, p_test_only);
		}
		// Teleport to start.
		if (p_state_machine->has_node(start_request)) {
			_start(p_process_state, p_state_machine);
		}
		else {
			String node = start_request;
			ERR_FAIL_V_MSG(AnimationNode::NodeTimeInfo(), "No such node: '" + node + "'");
		}
	}

	if (travel_request != String()) {
		// Fix path.
		String travel_target = _validate_path(p_state_machine, travel_request);
		Vector<String> travel_path = travel_target.split("/");
		travel_request = travel_path[0];
		String temp_travel_request = travel_request; // For the case that can't travel.
		// Process children.
		Vector<String> new_path;
		bool can_travel = _make_travel_path(p_process_state, tree, p_state_machine,
			travel_path.size() <= 1 ? p_state_machine->is_allow_transition_to_self() : false,
			new_path, p_test_only);
		if (travel_path.size()) {
			_start_children(tree, p_state_machine, travel_target, p_test_only);
		}
		// Process to travel.
		if (can_travel) {
			path = new_path;
		}
		else {
			// Can't travel, then teleport.
			if (p_state_machine->has_node(temp_travel_request)) {
				path.clear();
				if (current != temp_travel_request || reset_request_on_teleport) {
					_set_current(p_process_state, p_state_machine, temp_travel_request);
					reset_request = reset_request_on_teleport;
					teleport_request = true;
				}
			}
			else {
				ERR_FAIL_V_MSG(
					AnimationNode::NodeTimeInfo(), "No such node: '" + temp_travel_request + "'");
			}
		}
	}

	AnimationMixer::PlaybackInfo pi = p_playback_info;

	if (teleport_request) {
		teleport_request = false;
		// Clear fading on teleport.
		fading_from = String();
		fadeing_from_nti = AnimationNode::NodeTimeInfo();
		fading_pos = 0;
		// Init current length.
		tuple_get<0>(pi) = 0;
		tuple_get<4>(pi) = true;
		tuple_get<5>(pi) = false;
		tuple_get<7>(pi) = 0;
		AnimationNodeInstance* other_instance =
			p_instance.get_child_instance_by_path_or_null(current);
		current_nti = p_state_machine->blend_node(p_process_state, p_instance, other_instance, pi,
			AnimationNode::FILTER_IGNORE, true, true);
		// Don't process first node if not necessary, instead process next node.
		_transition_to_next_recursive(
			p_process_state, p_instance, tree, p_state_machine, p_delta, p_test_only);
	}

	// Check current node existence.
	if (!p_state_machine->has_node(current)) {
		playing = false; // Current does not exist.
		_set_current(p_process_state, p_state_machine, String());
		return AnimationNode::NodeTimeInfo();
	}

	// Special case for grouped state machine Start/End to make priority with parent blend (means
	// don't treat Start and End states as RESET animations).
	bool is_start_of_group = false;
	bool is_end_of_group = false;
	if (!p_state_machine->are_ends_reset() ||
		p_state_machine->get_state_machine_type() ==
			AnimationNodeStateMachine::STATE_MACHINE_TYPE_GROUPED) {
		is_start_of_group = fading_from == SceneString(Start);
		is_end_of_group = current == SceneString(End);
	}

	// Calc blend amount by cross-fade.
	float fade_blend = 1.0;
	if (fading_time && fading_from != String()) {
		if (!p_state_machine->has_node(fading_from)) {
			fading_from = String();
		}
		else {
			if (!p_seek) {
				fading_pos += Math::abs(p_delta);
			}
			fade_blend = MIN(1.0, fading_pos / fading_time);
		}
	}
	if (current_curve.is_valid()) {
		fade_blend = current_curve->sample(fade_blend);
	}
	fade_blend = Math::is_zero_approx(fade_blend) ? CMP_EPSILON : fade_blend;
	if (is_start_of_group) {
		fade_blend = 1.0;
	}
	else if (is_end_of_group) {
		fade_blend = 0.0;
	}

	// Main process.
	pi = p_playback_info;
	tuple_get<7>(pi) = fade_blend;
	if (reset_request) {
		reset_request = false;
		tuple_get<0>(pi) = 0;
		tuple_get<4>(pi) = true;
	}
	AnimationNodeInstance* other_instance = p_instance.get_child_instance_by_path_or_null(current);
	current_nti = p_state_machine->blend_node(p_process_state, p_instance, other_instance, pi,
		AnimationNode::FILTER_IGNORE, true,
		p_test_only); // Blend values must be more than CMP_EPSILON to process discrete keys in
					  // edge.

	// Cross-fade process.
	if (fading_from != String()) {
		double fade_blend_inv = 1.0 - fade_blend;
		fade_blend_inv = Math::is_zero_approx(fade_blend_inv) ? CMP_EPSILON : fade_blend_inv;
		if (is_start_of_group) {
			fade_blend_inv = 0.0;
		}
		else if (is_end_of_group) {
			fade_blend_inv = 1.0;
		}

		pi = p_playback_info;
		tuple_get<7>(pi) = fade_blend_inv;
		if (_reset_request_for_fading_from) {
			_reset_request_for_fading_from = false;
			tuple_get<0>(pi) = 0;
			tuple_get<4>(pi) = true;
		}
		AnimationNodeInstance* fading_from_instance =
			p_instance.get_child_instance_by_path_or_null(fading_from);
		fadeing_from_nti = p_state_machine->blend_node(p_process_state, p_instance,
			fading_from_instance, pi, AnimationNode::FILTER_IGNORE, true,
			p_test_only); // Blend values must be more than CMP_EPSILON to process discrete keys in
						  // edge.

		if (Animation::is_greater_or_equal_approx(fading_pos, fading_time)) {
			// Finish fading.
			_clear_fading(p_process_state, p_state_machine, fading_from);
		}
	}

	// Find next and see when to transition.
	bool will_end = _transition_to_next_recursive(
						p_process_state, p_instance, tree, p_state_machine, p_delta, p_test_only) ||
					current == SceneString(End);

	// Predict remaining time.
	if (will_end || ((p_state_machine->get_state_machine_type() ==
						 AnimationNodeStateMachine::STATE_MACHINE_TYPE_NESTED) &&
						!p_state_machine->has_transition_from(current))) {
		// There is no next transition.
		if (fading_from != String()) {
			return Animation::is_greater_approx(
					   AnimationNode::_nti_get_remain(current_nti), AnimationNode::_nti_get_remain(fadeing_from_nti))
					   ? current_nti
					   : fadeing_from_nti;
		}
		return current_nti;
	}

	if (!is_end()) {
		tuple_get<5>(current_nti) = true;
	}

	return current_nti;
}

bool AnimationNodeStateMachinePlayback::_transition_to_next_recursive(
	AnimationNode::ProcessState& p_process_state, AnimationNodeInstance& p_instance,
	AnimationTree* p_tree, AnimationNodeStateMachine* p_state_machine, double p_delta,
	bool p_test_only)
{
	_reset_request_for_fading_from = false;

	if (current.is_empty()) {
		return false;
	}
	AnimationMixer::PlaybackInfo pi;
	tuple_get<1>(pi) = p_delta;
	if (reset_request) {
		tuple_get<0>(pi) = 0;
		tuple_get<4>(pi) = true;
		tuple_get<5>(pi) = false;
		tuple_get<7>(pi) = 0;
		AnimationNodeInstance* other_instance =
			p_instance.get_child_instance_by_path_or_null(current);
		p_state_machine->blend_node(p_process_state, p_instance, other_instance, pi,
			AnimationNode::FILTER_IGNORE, true, p_test_only);
	}
	_clear_fading(p_process_state, p_state_machine, current);
	fading_time = 0;
	fading_pos = 0;
	if (path.size()) {
		path.remove_at(0);
	}
	_set_current(p_process_state, p_state_machine, String());
	current_curve = Ref<Curve>();
	_reset_request_for_fading_from = reset_request;
	reset_request = false;
	fadeing_from_nti = current_nti;
	AnimationNodeInstance* other_instance = p_instance.get_child_instance_by_path_or_null(current);
	tuple_get<0>(pi) = 0;
	tuple_get<5>(pi) = false;
	tuple_get<7>(pi) = 0;
	tuple_get<4>(pi) = false;
	current_nti = p_state_machine->blend_node(
		p_process_state, p_instance, other_instance, pi, AnimationNode::FILTER_IGNORE, true, true);
	return false;
}

void AnimationNodeStateMachinePlayback::clear_path() { path.clear(); }

void AnimationNodeStateMachinePlayback::push_path(const String& p_state)
{
	path.push_back(p_state);
}

void AnimationNodeStateMachinePlayback::_set_base_path(const String& p_base_path)
{
	base_path = p_base_path;
}

Ref<AnimationNodeStateMachine> AnimationNodeStateMachinePlayback::_get_parent_state_machine(
	AnimationTree* p_tree) const
{
	if (base_path.is_empty()) {
		return Ref<AnimationNodeStateMachine>();
	}
	Vector<String> split = base_path.split("/");
	ERR_FAIL_COND_V_MSG(split.size() < 3, Ref<AnimationNodeStateMachine>(), "Path is too short.");
	split = split.slice(1, split.size() - 2);
	Ref<AnimationNode> root = p_tree->get_root_animation_node();
	ERR_FAIL_COND_V_MSG(root.is_null(), Ref<AnimationNodeStateMachine>(),
		"There is no root AnimationNode in AnimationTree: " + String(p_tree->get_name()));
	String anodesm_path = String("/").join(split);
	Ref<AnimationNodeStateMachine> anodesm =
		!anodesm_path.size() ? root : root->find_node_by_path(anodesm_path);
	if (anodesm.is_valid() && anodesm->get_kind() != AnimationNode::KIND_STATE_MACHINE) {
		anodesm.unref();
	}
	ERR_FAIL_COND_V_MSG(anodesm.is_null(), Ref<AnimationNodeStateMachine>(),
		"Can't get state machine with path: " + anodesm_path);
	return anodesm;
}

Ref<AnimationNodeStateMachineTransition>
AnimationNodeStateMachinePlayback::_get_group_start_transition() const
{
	ERR_FAIL_COND_V_MSG(group_start_transition.is_null(),
		Ref<AnimationNodeStateMachineTransition>(), "Group start transition is null.");
	return group_start_transition;
}

Ref<AnimationNodeStateMachineTransition>
AnimationNodeStateMachinePlayback::_get_group_end_transition() const
{
	ERR_FAIL_COND_V_MSG(group_end_transition.is_null(), Ref<AnimationNodeStateMachineTransition>(),
		"Group end transition is null.");
	return group_end_transition;
}

AnimationNodeStateMachinePlayback::AnimationNodeStateMachinePlayback()
{
	set_local_to_scene(true); // Only one per instantiated scene.
	default_transition.instantiate();
	default_transition->set_xfade_time(0);
	default_transition->set_reset(true);
	default_transition->set_advance_mode(AnimationNodeStateMachineTransition::ADVANCE_MODE_AUTO);
	default_transition->set_switch_mode(AnimationNodeStateMachineTransition::SWITCH_MODE_IMMEDIATE);
}

void AnimationNodeStateMachinePlayback::_signal_state_change(
	AnimationTree*, String const&, bool)
{
}

void AnimationNodeStateMachinePlayback::_start_children(
	AnimationTree*, AnimationNodeStateMachine*, String const&, bool)
{
}

bool AnimationNodeStateMachinePlayback::_make_travel_path(AnimationNode::ProcessState&,
	AnimationTree*, AnimationNodeStateMachine*, bool, Vector<String>&, bool)
{
	return true;
}

Ref<AnimationNodeStateMachinePlayback> AnimationNodeStateMachinePlayback::_get_parent_playback(
	AnimationTree*) const
{
	Ref<AnimationNodeStateMachinePlayback> ansmp = memnew(AnimationNodeStateMachinePlayback);
	return ansmp;
}

void AnimationNodeStateMachinePlayback::_clear_path_children(
	AnimationNode::ProcessState&, AnimationTree*, AnimationNodeStateMachine*, bool)
{
}


#ifndef _3D_DISABLED
#endif // _3D_DISABLED

// ---------------------------------------------------------------------------
// ---------------------------------------------------------------------------
// AnimationMixer (unified with AnimationPlayer & AnimationTree)
// ---------------------------------------------------------------------------

AnimationPlayerState* AnimationMixer::_ensure_player_state() const
{
	if (!player_state) {
		player_state = memnew(AnimationPlayerState);
	}
	return player_state;
}

AnimationTreeState* AnimationMixer::_ensure_tree_state() const
{
	if (!tree_state) {
		const_cast<AnimationMixer*>(this)->mixer_kind = MIXER_TREE;
		const_cast<AnimationMixer*>(this)->mx.deterministic = true;
		const_cast<AnimationMixer*>(this)->mx.callback_mode_discrete =
			ANIMATION_CALLBACK_MODE_DISCRETE_FORCE_CONTINUOUS;
		tree_state = memnew(AnimationTreeState);
	}
	return tree_state;
}

void AnimationMixer::_animation_added(const String& p_name, const String& p_library)
{
	(void)p_name;
	(void)p_library;
	_animation_set_cache_update();
}

void AnimationMixer::_animation_removed(const String& p_name, const String& p_library)
{
	const String name =
		p_library == String() ? p_name : String(String(p_library) + "/" + String(p_name));

	if (!mx.animation_set.has(name)) {
		return;
	}

	_animation_set_cache_update();
	_remove_animation(name);

	if (mixer_kind == MIXER_PLAYER && player_state) {
		LocalVector<BlendKey> to_erase;
		for (const KeyValue<BlendKey, double>& E : player_state->blend_times) {
			const BlendKey& bk = E.key;
			if (bk.first == name || bk.second == name) {
				to_erase.push_back(bk);
			}
		}
		for (const BlendKey& bk : to_erase) {
			player_state->blend_times.erase(bk);
		}
	}
}

void AnimationMixer::_animation_changed(const String& p_name)
{
	_clear_caches();
	if (mixer_kind == MIXER_PLAYER && player_state) {
		if (player_state->pb_is_enabled && player_state->pb_animation_name == p_name &&
			mx.animation_set.has(p_name)) {
			player_state->pb_animation_length = mx.animation_set[p_name].first->get_length();
		}
	}
}

Error AnimationMixer::add_animation_library(
	const String& p_name, const Ref<AnimationLibrary>& p_animation_library)
{
	ERR_FAIL_COND_V(p_animation_library.is_null(), ERR_INVALID_PARAMETER);
	for (uint32_t i = 0; i < mx.animation_libraries.size(); i++) {
		if (mx.animation_libraries[i].first == p_name) {
			mx.animation_libraries[i].second = p_animation_library;
			_animation_set_cache_update();
			return OK;
		}
	}
	AnimationLibraryData ald;
	ald.first = p_name;
	ald.second = p_animation_library;
	mx.animation_libraries.push_back(ald);
	_animation_set_cache_update();
	return OK;
}

void AnimationMixer::get_animation_library_list(LocalVector<String>* p_libraries) const
{
	for (const AnimationLibraryData& lib : mx.animation_libraries) {
		p_libraries->push_back(lib.first);
	}
}

Ref<AnimationLibrary> AnimationMixer::get_animation_library(const String& p_name) const
{
	for (const AnimationLibraryData& lib : mx.animation_libraries) {
		if (lib.first == p_name) {
			return lib.second;
		}
	}
	ERR_FAIL_V(Ref<AnimationLibrary>());
}

bool AnimationMixer::has_animation_library(const String& p_name) const
{
	for (const AnimationLibraryData& lib : mx.animation_libraries) {
		if (lib.first == p_name) {
			return true;
		}
	}
	return false;
}

const String& AnimationMixer::find_animation_library(const Ref<Animation>& p_animation) const
{
	for (const KeyValue<String, AnimationData>& E : mx.animation_set) {
		if (E.value.first == p_animation) {
			return E.value.second;
		}
	}
	const static String empty = String();
	return empty;
}

LocalVector<String> AnimationMixer::get_sorted_animation_list() const
{
	LocalVector<String> animations;
	get_animation_list(&animations);
	animations.sort();
	return animations;
}

void AnimationMixer::get_animation_list(LocalVector<String>* p_animations) const
{
	p_animations->reserve(p_animations->size() + mx.animation_set.size());
	for (const KeyValue<String, AnimationData>& E : mx.animation_set) {
		p_animations->push_back(E.key);
	}
}

const Ref<Animation>& AnimationMixer::get_animation(const String& p_name) const
{
	const Ref<Animation>& animation = get_animation_or_null(p_name);
	ERR_FAIL_COND_V_MSG(
		animation.is_null(), animation, vformat("Animation not found: \"%s\".", p_name));
	return animation;
}

const Ref<Animation>& AnimationMixer::get_animation_or_null(const String& p_name) const
{
	const AnimationData* ad = mx.animation_set.getptr(p_name);
	if (!ad) {
		const static Ref<Animation> empty = Ref<Animation>();
		return empty;
	}
	return ad->first;
}

bool AnimationMixer::has_animation(const String& p_name) const
{
	return mx.animation_set.has(p_name);
}

String AnimationMixer::find_animation(const Ref<Animation>& p_animation) const
{
	for (const KeyValue<String, AnimationData>& E : mx.animation_set) {
		if (E.value.first == p_animation) {
			return E.key;
		}
	}
	return String();
}

void AnimationMixer::_set_process(bool p_process, bool p_force)
{
	if (mx.processing == p_process && !p_force) {
		return;
	}

	switch (mx.callback_mode_process) {
	case ANIMATION_CALLBACK_MODE_PROCESS_PHYSICS:
#ifdef TOOLS_ENABLED
		set_physics_process_internal(p_process && mx.active && !mx.editing);
#else
		set_physics_process_internal(p_process && mx.active);
#endif // TOOLS_ENABLED
		break;
	case ANIMATION_CALLBACK_MODE_PROCESS_IDLE:
#ifdef TOOLS_ENABLED
		set_process_internal(p_process && mx.active && !mx.editing);
#else
		set_process_internal(p_process && mx.active);
#endif // TOOLS_ENABLED
		break;
	case ANIMATION_CALLBACK_MODE_PROCESS_MANUAL:
		break;
	}

	mx.processing = p_process;
}

void AnimationMixer::set_active(bool p_active)
{
	if (mx.active == p_active) {
		return;
	}

	mx.active = p_active;
	_set_active(mx.active);
	_set_process(mx.processing, true);

	if (!mx.active && is_inside_tree()) {
		_clear_caches();
	}
}

bool AnimationMixer::is_active() const { return mx.active; }

void AnimationMixer::set_root_node(const NodePath& p_path)
{
	mx.root_node = p_path;
	_clear_caches();
}

NodePath AnimationMixer::get_root_node() const { return mx.root_node; }

void AnimationMixer::set_deterministic(bool p_deterministic)
{
	mx.deterministic = p_deterministic;
	_clear_caches();
}

bool AnimationMixer::is_deterministic() const { return mx.deterministic; }

void AnimationMixer::set_callback_mode_process(AnimationCallbackModeProcess p_mode)
{
	if (mx.callback_mode_process == p_mode) {
		return;
	}

	bool was_active = is_active();
	if (was_active) {
		set_active(false);
	}

	mx.callback_mode_process = p_mode;

	if (was_active) {
		set_active(true);
	}
}

AnimationMixer::AnimationCallbackModeProcess AnimationMixer::get_callback_mode_process() const
{
	return mx.callback_mode_process;
}

AnimationMixer::AnimationCallbackModeMethod AnimationMixer::get_callback_mode_method() const
{
	return mx.callback_mode_method;
}

AnimationMixer::AnimationCallbackModeDiscrete AnimationMixer::get_callback_mode_discrete() const
{
	return mx.callback_mode_discrete;
}

void AnimationMixer::set_audio_max_polyphony(int p_audio_max_polyphony)
{
	ERR_FAIL_COND(p_audio_max_polyphony < 0 || p_audio_max_polyphony > 128);
	mx.audio_max_polyphony = p_audio_max_polyphony;
}

int AnimationMixer::get_audio_max_polyphony() const { return mx.audio_max_polyphony; }

#ifdef TOOLS_ENABLED
bool AnimationMixer::is_editing() const { return mx.editing; }

void AnimationMixer::set_dummy(bool p_dummy) { mx.dummy = p_dummy; }

bool AnimationMixer::is_dummy() const { return mx.dummy; }
#endif // TOOLS_ENABLED

void AnimationMixer::_clear_caches(bool p_clear_track_cache) { (void)p_clear_track_cache; }

void AnimationMixer::_create_track_num_to_track_cache_for_animation(
	const Ref<Animation>& p_animation)
{
	if (mx.animation_track_num_to_track_cache.has(p_animation)) {
		return;
	}
	LocalVector<TrackCache*>& track_num_to_track_cache =
		mx.animation_track_num_to_track_cache.insert_new(p_animation, LocalVector<TrackCache*>())
			->value;
	const LocalVector<Animation::Track*>& tracks = p_animation->get_tracks();

	track_num_to_track_cache.resize(tracks.size());
	for (uint32_t i = 0; i < tracks.size(); i++) {
		TrackCache** track_ptr = mx.track_cache.getptr(tracks[i]->get_unique_id());
		if (track_ptr == nullptr) {
			track_num_to_track_cache[i] = nullptr;
		}
		else {
			track_num_to_track_cache[i] = *track_ptr;
		}
	}
}

bool AnimationMixer::_blend_pre_process(
	double p_delta, int p_track_count, const AHashMap<NodePath, int>& p_track_map)
{
	if (mixer_kind == MIXER_PLAYER) {
		return false;
	}
	if (mixer_kind == MIXER_TREE) {
		AnimationTreeState* ts = _ensure_tree_state();
		_update_properties();

		if (ts->root_animation_node.is_null()) {
			ts->process_state = AnimationNode::ProcessState();
			return false;
		}

		if (ts->validation_dirty) {
			_update_connections();
			ts->validation_dirty = false;
		}

		AnimationNodeInstance& instance =
			get_node_instance_by_path(SNAME(Animation::PARAMETERS_BASE_PATH.ascii().get_data()));

		{
			ts->process_pass++;
			if (unlikely(ts->process_pass == 0)) {
				ts->process_pass = 1;
			}

			ts->process_state = AnimationNode::ProcessState();
			tuple_get<0>(ts->process_state) = this;
			tuple_get<4>(ts->process_state) = true;
			tuple_get<5>(ts->process_state).clear();
			tuple_get<6>(ts->process_state) = ts->process_pass;
			tuple_get<1>(ts->process_state) = &p_track_map;
			tuple_get<2>(ts->process_state) = mx.track_map_version != ts->last_track_map_version;
			tuple_get<3>(ts->process_state) = false;

			ts->last_track_map_version = mx.track_map_version;

			instance.track_weights.resize(p_track_count);
			real_t* src_blendsw = instance.track_weights.ptr();
			for (int i = 0; i < p_track_count; i++) {
				src_blendsw[i] = 1.0;
			}
			instance.blended = true;
			instance.path = SNAME(Animation::PARAMETERS_BASE_PATH.ascii().get_data());
		}

		{
			PlaybackInfo pi;
			tuple_get<1>(pi) = p_delta;

			if (ts->started) {
				ts->started = false;
				tuple_get<4>(pi) = true;
			}
			else {
				tuple_get<4>(pi) = false;
			}

			AnimationNode::tls_process_state = &ts->process_state;
			ts->root_animation_node->_pre_process(ts->process_state, instance, pi, false);
			AnimationNode::tls_process_state = nullptr;
		}

		if (!tuple_get<4>(ts->process_state)) {
			return false;
		}
		return true;
	}
	return true;
}

void AnimationMixer::_blend_capture(double p_delta)
{
	if (mixer_kind == MIXER_PLAYER) {
		blend_capture(p_delta * Math::abs(_ensure_player_state()->speed_scale));
	}
	else {
		blend_capture(p_delta);
	}
}

void AnimationMixer::blend_capture(double p_delta) { (void)p_delta; }

void AnimationMixer::_blend_calc_total_weight()
{
	for (const AnimationInstance& ai : mx.animation_instances) {
		const Ref<Animation>& a = ai.first;
		real_t weight = tuple_get<7>(ai.second);
		if (Math::is_zero_approx(weight)) {
			continue;
		}
		Span<real_t> track_weights = tuple_get<8>(ai.second) != nullptr
										 ? *tuple_get<8>(ai.second)
										 : Span<real_t>();

		LocalVector<TrackCache*>* t_cache = mx.animation_track_num_to_track_cache.getptr(a);
		ERR_CONTINUE_EDMSG(!t_cache, "No animation in cache.");
		LocalVector<TrackCache*>& track_num_to_track_cache = *t_cache;

		uint64_t pass_id = ++mx.animation_instance_weight_pass_counter;
		if (unlikely(pass_id == 0)) {
			for (KeyValue<Animation::TrackCacheID, TrackCache*>& kv : mx.track_cache) {
				if (kv.value) {
					kv.value->animation_instance_weight_applied_at = 0;
				}
			}
			mx.animation_instance_weight_pass_counter = 1;
			pass_id = 1;
		}

		const LocalVector<Animation::Track*>& tracks = a->get_tracks();
		Animation::Track* const* tracks_ptr = tracks.ptr();
		int count = tracks.size();
		for (int i = 0; i < count; i++) {
			Animation::Track* animation_track = tracks_ptr[i];
			if (!animation_track->enabled) {
				continue;
			}
			TrackCache* track = track_num_to_track_cache[i];
			if (track == nullptr) {
				continue;
			}
			if (track->animation_instance_weight_applied_at == pass_id) {
				continue;
			}

			int blend_idx = track->blend_idx;
			ERR_CONTINUE(blend_idx < 0 || blend_idx >= mx.track_count);
			real_t blend;
			if (!track_weights.is_empty() && blend_idx < static_cast<int>(track_weights.size())) {
				blend = track_weights[blend_idx] * weight;
			}
			else {
				blend = weight;
			}
			track->total_weight += blend;
			track->animation_instance_weight_applied_at = pass_id;
		}
	}
}

void AnimationMixer::make_animation_instance(
	const String& p_name, const PlaybackInfo& p_playback_info)
{
	const Ref<Animation>& animation = get_animation_or_null(p_name);
	ERR_FAIL_COND(animation.is_null());

	mx.animation_instances.push_back(AnimationInstance(animation, p_playback_info));
}

void AnimationMixer::clear_animation_instances() { mx.animation_instances.clear(); }

void AnimationMixer::advance(double p_time)
{
	if (mixer_kind == MIXER_PLAYER) {
		_check_immediately_after_start();
	}
	_process_animation(p_time);
}

void AnimationMixer::clear_caches() { _clear_caches(); }

NodePath AnimationMixer::get_root_motion_track() const { return mx.root_motion_track; }

void AnimationMixer::set_root_motion_local(bool p_enabled) { mx.root_motion_local = p_enabled; }

bool AnimationMixer::is_root_motion_local() const { return mx.root_motion_local; }

Vector3 AnimationMixer::get_root_motion_position() const { return mx.root_motion_position; }

Quaternion AnimationMixer::get_root_motion_rotation() const { return mx.root_motion_rotation; }

Vector3 AnimationMixer::get_root_motion_scale() const { return mx.root_motion_scale; }

Vector3 AnimationMixer::get_root_motion_position_accumulator() const
{
	return mx.root_motion_position_accumulator;
}

Quaternion AnimationMixer::get_root_motion_rotation_accumulator() const
{
	return mx.root_motion_rotation_accumulator;
}

Vector3 AnimationMixer::get_root_motion_scale_accumulator() const
{
	return mx.root_motion_scale_accumulator;
}

void AnimationMixer::set_reset_on_save_enabled(bool p_enabled) { mx.reset_on_save = p_enabled; }

bool AnimationMixer::is_reset_on_save_enabled() const { return mx.reset_on_save; }

bool AnimationMixer::can_apply_reset() const { return has_animation(SceneString(RESET)); }

void AnimationMixer::_node_removed(Node* p_node)
{
	(void)p_node;
	_clear_caches();
}

void AnimationMixer::_notification(int p_what)
{
	switch (p_what) {
	case NOTIFICATION_ENTER_TREE: {
		if (!mx.processing) {
			set_physics_process_internal(false);
			set_process_internal(false);
		}
		_clear_caches();
		if (mixer_kind == MIXER_TREE) {
			_setup_animation_player();
			if (mx.active) {
				_set_process(true);
			}
		}
	} break;

	case NOTIFICATION_READY: {
		if (mixer_kind == MIXER_PLAYER && player_state) {
			if (!Engine::is_editor_hint() && mx.animation_set.has(player_state->autoplay)) {
				set_active(mx.active);
				play(player_state->autoplay);
				_check_immediately_after_start();
			}
		}
	} break;

	case NOTIFICATION_INTERNAL_PROCESS: {
		if (mx.active && mx.callback_mode_process == ANIMATION_CALLBACK_MODE_PROCESS_IDLE) {
			_process_animation(get_process_delta_time());
		}
	} break;

	case NOTIFICATION_INTERNAL_PHYSICS_PROCESS: {
		if (mx.active && mx.callback_mode_process == ANIMATION_CALLBACK_MODE_PROCESS_PHYSICS) {
			_process_animation(get_physics_process_delta_time());
		}
	} break;

	case NOTIFICATION_EXIT_TREE: {
		_clear_caches();
	} break;
	}
}

#ifdef TOOLS_ENABLED
void AnimationMixer::get_argument_options(
	const String& p_function, int p_idx, List<String>* r_options) const
{
	const String pf = p_function;
	if (mixer_kind == MIXER_PLAYER && p_idx == 0 &&
		(pf == "play" || pf == "play_backwards" || pf == "has_animation" || pf == "queue")) {
		for (const String& name : get_sorted_animation_list()) {
			r_options->push_back(String(name).quote());
		}
	}
	if (p_idx == 0) {
		if (pf == "get_animation" || pf == "has_animation") {
			for (const String& name : get_sorted_animation_list()) {
				r_options->push_back(String(name).quote());
			}
		}
		else if (pf == "get_animation_library" || pf == "has_animation_library" ||
				   pf == "remove_animation_library" || pf == "rename_animation_library") {
			LocalVector<String> al;
			get_animation_library_list(&al);
			for (const String& name : al) {
				r_options->push_back(String(name).quote());
			}
		}
	}
	Node::get_argument_options(p_function, p_idx, r_options);
}
#endif

AnimationMixer::AnimationMixer(MixerKind p_kind) : mixer_kind(p_kind)
{
	node_type_flags |= NODE_FLAG_ANIMATION_MIXER;
	mx.root_node = NodePath("..");
	if (p_kind == MIXER_PLAYER) {
		player_state = memnew(AnimationPlayerState);
	}
	else if (p_kind == MIXER_TREE) {
		mx.deterministic = true;
		mx.callback_mode_discrete = ANIMATION_CALLBACK_MODE_DISCRETE_FORCE_CONTINUOUS;
		tree_state = memnew(AnimationTreeState);
	}
}

AnimationMixer::~AnimationMixer()
{
	memdelete(player_state);
	player_state = nullptr;
	memdelete(tree_state);
	tree_state = nullptr;
}

void AnimationMixer::_animation_set_cache_update()
{
	mx.animation_set.clear();
	for (const AnimationLibraryData& lib : mx.animation_libraries) {
		if (lib.second.is_null()) {
			continue;
		}
		for (const KeyValue<String, Ref<Animation>>& kv : lib.second->animations) {
			if (kv.value.is_null()) {
				continue;
			}
			String full_name = lib.first.is_empty() ? kv.key : (lib.first + "/" + kv.key);
			AnimationData ad;
			ad.first = kv.value;
			ad.second = lib.first;
			mx.animation_set[full_name] = ad;
		}
	}
}

void AnimationMixer::_remove_animation(const String& p_name) { (void)p_name; }

static void _apply_animation_3d_tracks(Node* p_base_root, const Ref<Animation>& p_anim,
	double p_time, bool p_backward, float p_weight)
{
	if (!p_base_root || p_anim.is_null() || p_weight <= 0.0f) {
		return;
	}
	const int tc = p_anim->get_track_count();
	for (int t = 0; t < tc; t++) {
		if (!p_anim->track_is_enabled(t)) {
			continue;
		}
		const NodePath np = p_anim->track_get_path(t);
		String subname;
		if (np.get_subname_count() > 0) {
			subname = np.get_subname(0);
		}
		NodePath node_only(np.get_names(), false);
		Node* target = node_only.is_empty() ? p_base_root : p_base_root->get_node_or_null(node_only);
		if (!target) {
			continue;
		}

		const Animation::TrackType ttype = p_anim->track_get_type(t);
		switch (ttype) {
		case Animation::TYPE_POSITION_3D: {
			Vector3 pos;
			if (p_anim->try_position_track_interpolate(t, p_time, &pos, p_backward) == OK) {
				if (!subname.is_empty()) {
					if (Skeleton3D* sk = node_as_skeleton_3d(target)) {
						int bidx = sk->find_bone(subname);
						if (bidx >= 0) {
							Vector3 cur = sk->get_bone_pose_position(bidx);
							sk->set_bone_pose_position(
								bidx, p_weight >= 0.999f ? pos : cur.lerp(pos, p_weight));
						}
					}
				} else if (Node3D* n3 = node_as_node_3d(target)) {
					Vector3 cur = n3->get_position();
					n3->set_position(p_weight >= 0.999f ? pos : cur.lerp(pos, p_weight));
				}
			}
		} break;
		case Animation::TYPE_ROTATION_3D: {
			Quaternion rot;
			if (p_anim->try_rotation_track_interpolate(t, p_time, &rot, p_backward) == OK) {
				rot.normalize();
				if (!subname.is_empty()) {
					if (Skeleton3D* sk = node_as_skeleton_3d(target)) {
						int bidx = sk->find_bone(subname);
						if (bidx >= 0) {
							Quaternion cur = sk->get_bone_pose_rotation(bidx);
							sk->set_bone_pose_rotation(
								bidx, p_weight >= 0.999f ? rot : cur.slerp(rot, p_weight));
						}
					}
				} else if (Node3D* n3 = node_as_node_3d(target)) {
					Quaternion cur = n3->get_quaternion();
					n3->set_quaternion(p_weight >= 0.999f ? rot : cur.slerp(rot, p_weight));
				}
			}
		} break;
		case Animation::TYPE_SCALE_3D: {
			Vector3 sc;
			if (p_anim->try_scale_track_interpolate(t, p_time, &sc, p_backward) == OK) {
				if (!subname.is_empty()) {
					if (Skeleton3D* sk = node_as_skeleton_3d(target)) {
						int bidx = sk->find_bone(subname);
						if (bidx >= 0) {
							Vector3 cur = sk->get_bone_pose_scale(bidx);
							sk->set_bone_pose_scale(
								bidx, p_weight >= 0.999f ? sc : cur.lerp(sc, p_weight));
						}
					}
				} else if (Node3D* n3 = node_as_node_3d(target)) {
					Vector3 cur = n3->get_scale();
					n3->set_scale(p_weight >= 0.999f ? sc : cur.lerp(sc, p_weight));
				}
			}
		} break;
		case Animation::TYPE_BLEND_SHAPE: {
			float bw = 0.0f;
			if (p_anim->try_blend_shape_track_interpolate(t, p_time, &bw, p_backward) == OK) {
				if (MeshInstance3D* mi = node_as_mesh_instance_3d(target)) {
					int bs_idx = !subname.is_empty() ? mi->find_blend_shape_by_name(subname) : 0;
					if (bs_idx >= 0 && bs_idx < mi->get_blend_shape_count()) {
						float cur = mi->get_blend_shape_value(bs_idx);
						mi->set_blend_shape_value(
							bs_idx, p_weight >= 0.999f ? bw : Math::lerp(cur, bw, p_weight));
					}
				}
			}
		} break;
		default:
			break;
		}
	}
}

void AnimationMixer::_process_animation(double p_delta, bool p_update_only)
{
	(void)p_update_only;
	if (!is_inside_tree() || !mx.active) {
		return;
	}
	Node* base_root = mx.root_node.is_empty() ? static_cast<Node*>(this) : get_node_or_null(mx.root_node);
	if (!base_root) {
		base_root = get_parent() ? get_parent() : static_cast<Node*>(this);
	}

	if (mixer_kind == MIXER_PLAYER) {
		AnimationPlayerState* ps = _ensure_player_state();
		if (!ps->pb_is_enabled || !mx.animation_set.has(ps->pb_animation_name)) {
			_set_process(false);
			return;
		}

		mx.animation_instances.clear();
		bool started = ps->playback_started;
		ps->playback_started = false;
		ps->end_reached = false;
		ps->end_notify = false;
		_blend_playback_data(ps->playing ? p_delta : 0.0, started);

		for (const AnimationInstance& ai : mx.animation_instances) {
			double pos = tuple_get<0>(ai.second);
			double delta = tuple_get<1>(ai.second);
			float weight = (float)tuple_get<7>(ai.second);
			_apply_animation_3d_tracks(base_root, ai.first, pos, std::signbit(delta), weight);
		}
		mx.animation_instances.clear();

		if (ps->end_reached) {
			if (!ps->playback_queue.is_empty()) {
				String next = ps->playback_queue.front()->get();
				ps->playback_queue.pop_front();
				play(next);
			} else if (ps->animation_next_set.has(ps->pb_animation_name)) {
				play(ps->animation_next_set[ps->pb_animation_name]);
			} else {
				ps->playing = false;
				_set_process(false);
			}
		}
	}
}

void AnimationMixer::_animation_renamed(
	const String& p_name, const String& p_to_name, const String& p_library)
{
	(void)p_name;
	(void)p_to_name;
	(void)p_library;
}

void AnimationMixer::_set_active(bool p_active)
{
	if (mixer_kind == MIXER_TREE) {
		_set_process(p_active);
		_ensure_tree_state()->started = p_active;
	}
}

uint32_t AnimationMixer::_get_libraries_property_usage() const { return 0; }

void AnimationMixer::_blend_post_process() {}

void AnimationMixer::_process_playback_data(double p_delta, float p_blend,
	bool p_seeked, bool p_internal_seeked, bool p_started)
{
	AnimationPlayerState* ps = _ensure_player_state();
	double speed = ps->speed_scale * ps->pb_speed_scale;
	bool backwards = std::signbit(speed);
	double delta = p_started ? 0 : p_delta * speed;
	double next_pos = ps->pb_pos + delta;

	double start = ps->pb_get_start_time();
	double end = ps->pb_get_end_time();
	AnimationData* p_from = &mx.animation_set[ps->pb_animation_name];

	Animation::LoopedFlag looped_flag = Animation::LOOPED_FLAG_NONE;

	switch (p_from->first->get_loop_mode()) {
	case Animation::LOOP_NONE: {
		if (Animation::is_less_approx(next_pos, start)) {
			next_pos = start;
		}
		else if (Animation::is_greater_approx(next_pos, end)) {
			next_pos = end;
		}
		delta = next_pos - ps->pb_pos;
	} break;

	case Animation::LOOP_LINEAR: {
		if (Animation::is_less_approx(next_pos, start) &&
			Animation::is_greater_or_equal_approx(ps->pb_pos, start)) {
			looped_flag = Animation::LOOPED_FLAG_START;
		}
		if (Animation::is_greater_approx(next_pos, end) &&
			Animation::is_less_or_equal_approx(ps->pb_pos, end)) {
			looped_flag = Animation::LOOPED_FLAG_END;
		}
		next_pos = Math::fposmod(next_pos - start, end - start) + start;
	} break;

	case Animation::LOOP_PINGPONG: {
		if (Animation::is_less_approx(next_pos, start) &&
			Animation::is_greater_or_equal_approx(ps->pb_pos, start)) {
			ps->pb_speed_scale *= -1.0;
			looped_flag = Animation::LOOPED_FLAG_START;
		}
		if (Animation::is_greater_approx(next_pos, end) &&
			Animation::is_less_or_equal_approx(ps->pb_pos, end)) {
			ps->pb_speed_scale *= -1.0;
			looped_flag = Animation::LOOPED_FLAG_END;
		}
		next_pos = Math::pingpong(next_pos - start, end - start) + start;
	} break;

	default:
		break;
	}

	double prev_pos = ps->pb_pos;

	{
		if (p_from->first->get_loop_mode() == Animation::LOOP_NONE) {
			if (!backwards && Animation::is_less_or_equal_approx(prev_pos, end) &&
				Math::is_equal_approx(next_pos, end)) {
				next_pos = end;
				ps->end_reached = true;
				ps->end_notify = Animation::is_less_approx(prev_pos, end);
				p_blend = 1.0;
			}
			if (backwards && Animation::is_greater_or_equal_approx(prev_pos, start) &&
				Math::is_equal_approx(next_pos, start)) {
				next_pos = start;
				ps->end_reached = true;
				ps->end_notify = Animation::is_greater_approx(prev_pos, start);
				p_blend = 1.0;
			}
		}
	}

	ps->pb_pos = next_pos;

	PlaybackInfo pi;
	if (p_started) {
		tuple_get<0>(pi) = prev_pos;
		tuple_get<1>(pi) = 0;
		tuple_get<2>(pi) = start;
		tuple_get<3>(pi) = end;
		tuple_get<4>(pi) = true;
	}
	else {
		tuple_get<0>(pi) = next_pos;
		tuple_get<1>(pi) = delta;
		tuple_get<2>(pi) = start;
		tuple_get<3>(pi) = end;
		tuple_get<4>(pi) = p_seeked;
	}
	if (Math::is_zero_approx(tuple_get<1>(pi)) && backwards) {
		tuple_get<1>(pi) = -0.0;
	}
	tuple_get<5>(pi) = !p_internal_seeked && !p_started;
	tuple_get<6>(pi) = looped_flag;
	tuple_get<7>(pi) = p_blend;
	make_animation_instance(ps->pb_animation_name, pi);
}

float AnimationMixer::get_current_blend_amount() { return 1.0f; }

void AnimationMixer::_blend_playback_data(double p_delta, bool p_started)
{
	AnimationPlayerState* ps = _ensure_player_state();
	bool seeked = ps->playback_seeked;
	bool internal_seeked = ps->playback_internal_seeked;

	if (!Math::is_zero_approx(p_delta)) {
		ps->playback_seeked = false;
		ps->playback_internal_seeked = false;
	}

	_process_playback_data(p_delta, 1.0f, seeked, internal_seeked, p_started);

	if (ps->end_reached && ps->end_notify) {
		ps->finished_anim = ps->playback_assigned;
	}
}

void AnimationMixer::queue(const String& p_name)
{
	if (!is_playing()) {
		play(p_name);
	}
	else {
		_ensure_player_state()->playback_queue.push_back(p_name);
	}
}

void AnimationMixer::clear_queue() { _ensure_player_state()->playback_queue.clear(); }

void AnimationMixer::play_backwards(const String& p_name, double p_custom_blend)
{
	play(p_name, p_custom_blend, -1, true);
}

void AnimationMixer::play_section_with_markers_backwards(const String& p_name,
	const String& p_start_marker, const String& p_end_marker, double p_custom_blend)
{
	play_section_with_markers(p_name, p_start_marker, p_end_marker, p_custom_blend, -1, true);
}

void AnimationMixer::play_section_backwards(
	const String& p_name, double p_start_time, double p_end_time, double p_custom_blend)
{
	play_section(p_name, p_start_time, p_end_time, p_custom_blend, -1, true);
}

void AnimationMixer::play(
	const String& p_name, double p_custom_blend, float p_custom_scale, bool p_from_end)
{
	AnimationPlayerState* ps = _ensure_player_state();
	if (ps->auto_capture) {
		play_with_capture(p_name, ps->auto_capture_duration, p_custom_blend, p_custom_scale, p_from_end,
			ps->auto_capture_transition_type, ps->auto_capture_ease_type);
	}
	else {
		_play(p_name, p_custom_blend, p_custom_scale, p_from_end);
	}
}

void AnimationMixer::_play(
	const String& p_name, double p_custom_blend, float p_custom_scale, bool p_from_end)
{
	play_section_with_markers(
		p_name, String(), String(), p_custom_blend, p_custom_scale, p_from_end);
}

void AnimationMixer::play_section_with_markers(const String& p_name,
	const String& p_start_marker, const String& p_end_marker, double p_custom_blend,
	float p_custom_scale, bool p_from_end)
{
	AnimationPlayerState* ps = _ensure_player_state();
	String name = p_name;

	if (name == String()) {
		name = ps->playback_assigned;
	}

	AnimationData* ad = mx.animation_set.getptr(name);
	ERR_FAIL_NULL_MSG(ad, vformat("Animation not found: %s.", name));

	const Ref<Animation>& animation = ad->first;

	ERR_FAIL_COND_MSG(p_start_marker == p_end_marker && !p_start_marker.is_empty(),
		vformat("Start marker and end marker cannot be the same marker: %s.", p_start_marker));
	ERR_FAIL_COND_MSG(!p_start_marker.is_empty() && !animation->has_marker(p_start_marker),
		vformat("Marker %s not found in animation: %s.", p_start_marker, name));
	ERR_FAIL_COND_MSG(!p_end_marker.is_empty() && !animation->has_marker(p_end_marker),
		vformat("Marker %s not found in animation: %s.", p_end_marker, name));

	double start_time = !p_start_marker.is_empty() ? animation->get_marker_time(p_start_marker) : -1;
	double end_time = !p_end_marker.is_empty() ? animation->get_marker_time(p_end_marker) : -1;

	ERR_FAIL_COND_MSG(
		!p_start_marker.is_empty() && !p_end_marker.is_empty() && Animation::is_greater_approx(start_time, end_time),
		vformat("End marker %s is placed earlier than start marker %s in animation: %s.",
			p_end_marker, p_start_marker, name));

	if (!p_start_marker.is_empty() && Animation::is_less_approx(start_time, 0)) {
		WARN_PRINT_ED(vformat("Negative time start marker: %s is invalid in the section, so the "
							  "start of the animation: %s is used instead.",
			p_start_marker, ps->pb_animation_name));
	}
	if (!p_end_marker.is_empty() && Animation::is_less_approx(end_time, 0)) {
		WARN_PRINT_ED(vformat("Negative time end marker: %s is invalid in the section, so the end "
							  "of the animation: %s is used instead.",
			p_end_marker, ps->pb_animation_name));
	}

	play_section(name, start_time, end_time, p_custom_blend, p_custom_scale, p_from_end);
}

void AnimationMixer::play_with_capture(const String& p_name, double p_duration,
	double p_custom_blend, float p_custom_scale, bool p_from_end,
	Tween::TransitionType p_trans_type, Tween::EaseType p_ease_type)
{
	_capture(p_name, p_from_end, p_duration, p_trans_type, p_ease_type);
	_play(p_name, p_custom_blend, p_custom_scale, p_from_end);
}

bool AnimationMixer::is_playing() const { return _ensure_player_state()->playing; }

String AnimationMixer::get_current_animation() const
{
	return (is_playing() ? _ensure_player_state()->playback_assigned : String());
}

String AnimationMixer::get_assigned_animation() const { return _ensure_player_state()->playback_assigned; }

void AnimationMixer::pause() { _stop_internal(false, false); }

void AnimationMixer::stop(bool p_keep_state) { _stop_internal(true, p_keep_state); }

void AnimationMixer::set_speed_scale(float p_speed) { _ensure_player_state()->speed_scale = p_speed; }

float AnimationMixer::get_speed_scale() const { return _ensure_player_state()->speed_scale; }

float AnimationMixer::get_playing_speed() const
{
	const AnimationPlayerState* ps = _ensure_player_state();
	if (!ps->playing) {
		return 0;
	}
	return ps->speed_scale * ps->pb_speed_scale;
}

void AnimationMixer::seek_internal(
	double p_time, bool p_update, bool p_update_only, bool p_is_internal_seek)
{
	if (!mx.active) {
		return;
	}

	AnimationPlayerState* ps = _ensure_player_state();
	bool is_backward = Animation::is_less_approx(p_time, ps->pb_pos);

	_check_immediately_after_start();

	ps->pb_pos = p_time;
	if (!ps->pb_is_enabled) {
		if (!ps->playback_assigned.is_empty()) {
			AnimationData* ad = mx.animation_set.getptr(ps->playback_assigned);
			ERR_FAIL_NULL_MSG(ad, vformat("Animation not found: %s.", ps->playback_assigned));
			ps->pb_is_enabled = true;
			ps->pb_animation_name = ps->playback_assigned;
			ps->pb_animation_length = ad->first->get_length();
		}
		if (!ps->pb_is_enabled) {
			return;
		}
	}

	double start = ps->pb_get_start_time();
	double end = ps->pb_get_end_time();

	p_time = CLAMP(p_time, start, end);

	ps->playback_seeked = true;
	ps->playback_internal_seeked = p_is_internal_seek;

	if (p_update) {
		_process_animation(is_backward ? -0.0 : 0.0, p_update_only);
		ps->playback_seeked = false;
	}
}

void AnimationMixer::seek(double p_time, bool p_update, bool p_update_only)
{
	seek_internal(p_time, p_update, p_update_only);
}

void AnimationMixer::_check_immediately_after_start()
{
	if (_ensure_player_state()->playback_started) {
		_process_animation(0);
	}
}

bool AnimationMixer::is_valid() const { return _ensure_player_state()->pb_is_enabled; }

double AnimationMixer::get_current_animation_position() const
{
	const AnimationPlayerState* ps = _ensure_player_state();
	ERR_FAIL_COND_V_MSG(!ps->pb_is_enabled, 0, "AnimationPlayer has no current animation.");
	return ps->pb_pos;
}

double AnimationMixer::get_current_animation_length() const
{
	const AnimationPlayerState* ps = _ensure_player_state();
	ERR_FAIL_COND_V_MSG(!ps->pb_is_enabled, 0, "AnimationPlayer has no current animation.");
	return ps->pb_animation_length;
}

void AnimationMixer::set_section_with_markers(
	const String& p_start_marker, const String& p_end_marker)
{
	AnimationPlayerState* ps = _ensure_player_state();
	ERR_FAIL_COND_MSG(!ps->pb_is_enabled, "AnimationPlayer has no current animation.");
	ERR_FAIL_COND_MSG(p_start_marker == p_end_marker && !p_start_marker.is_empty(),
		vformat("Start marker and end marker cannot be the same marker: %s.", p_start_marker));
	ERR_FAIL_COND_MSG(
		!p_start_marker.is_empty() &&
			!mx.animation_set[ps->pb_animation_name].first->has_marker(p_start_marker),
		vformat("Marker %s not found in animation: %s.", p_start_marker,
			ps->pb_animation_name));
	ERR_FAIL_COND_MSG(
		!p_end_marker.is_empty() &&
			!mx.animation_set[ps->pb_animation_name].first->has_marker(p_end_marker),
		vformat("Marker %s not found in animation: %s.", p_end_marker,
			ps->pb_animation_name));
	double start_time =
		!p_start_marker.is_empty() ? mx.animation_set[ps->pb_animation_name].first->get_marker_time(
							 p_start_marker)
					   : -1;
	double end_time =
		!p_end_marker.is_empty() ? mx.animation_set[ps->pb_animation_name].first->get_marker_time(
						   p_end_marker)
					 : -1;
	if (!p_start_marker.is_empty() && Animation::is_less_approx(start_time, 0)) {
		WARN_PRINT_ONCE_ED(vformat("Marker %s time must be positive in animation: %s.",
			p_start_marker, ps->pb_animation_name));
	}
	if (!p_end_marker.is_empty() && Animation::is_less_approx(end_time, 0)) {
		WARN_PRINT_ONCE_ED(vformat("Marker %s time must be positive in animation: %s.",
			p_end_marker, ps->pb_animation_name));
	}
	set_section(start_time, end_time);
}

void AnimationMixer::set_section(double p_start_time, double p_end_time)
{
	AnimationPlayerState* ps = _ensure_player_state();
	ERR_FAIL_COND_MSG(!ps->pb_is_enabled, "AnimationPlayer has no current animation.");
	ERR_FAIL_COND_MSG(Animation::is_greater_or_equal_approx(p_start_time, 0) &&
						  Animation::is_greater_or_equal_approx(p_end_time, 0) &&
						  Animation::is_greater_or_equal_approx(p_start_time, p_end_time),
		vformat("Start time %f is greater than end time %f.", p_start_time, p_end_time));
	ps->pb_start_time = p_start_time;
	ps->pb_end_time = p_end_time;
	ps->pb_pos = CLAMP(ps->pb_pos, ps->pb_get_start_time(), ps->pb_get_end_time());
}

void AnimationMixer::reset_section()
{
	AnimationPlayerState* ps = _ensure_player_state();
	ps->pb_start_time = -1;
	ps->pb_end_time = -1;
}

double AnimationMixer::get_section_start_time() const
{
	const AnimationPlayerState* ps = _ensure_player_state();
	ERR_FAIL_COND_V_MSG(!ps->pb_is_enabled, ps->pb_start_time,
		"AnimationPlayer has no current animation.");
	return ps->pb_get_start_time();
}

double AnimationMixer::get_section_end_time() const
{
	const AnimationPlayerState* ps = _ensure_player_state();
	ERR_FAIL_COND_V_MSG(!ps->pb_is_enabled, ps->pb_end_time,
		"AnimationPlayer has no current animation.");
	return ps->pb_get_end_time();
}

bool AnimationMixer::has_section() const
{
	const AnimationPlayerState* ps = _ensure_player_state();
	return Animation::is_greater_or_equal_approx(ps->pb_start_time, 0) ||
		   Animation::is_greater_or_equal_approx(ps->pb_end_time, 0);
}

void AnimationMixer::set_autoplay(const String& p_name)
{
	if (is_inside_tree() && !Engine::is_editor_hint()) {
		WARN_PRINT("Setting autoplay after the node has been added to the scene has no effect.");
	}
	_ensure_player_state()->autoplay = p_name;
}

String AnimationMixer::get_autoplay() const { return _ensure_player_state()->autoplay; }

void AnimationMixer::set_movie_quit_on_finish_enabled(bool p_enabled)
{
	_ensure_player_state()->movie_quit_on_finish = p_enabled;
}

bool AnimationMixer::is_movie_quit_on_finish_enabled() const
{
	return _ensure_player_state()->movie_quit_on_finish;
}

void AnimationMixer::set_clear_cache_on_stop_enabled(bool p_enabled)
{
	_ensure_player_state()->clear_cache_on_stop = p_enabled;
}

bool AnimationMixer::is_clear_cache_on_stop_enabled() const
{
	return _ensure_player_state()->clear_cache_on_stop;
}

void AnimationMixer::animation_set_next(const String& p_animation, const String& p_next)
{
	ERR_FAIL_COND_MSG(
		!mx.animation_set.has(p_animation), vformat("Animation not found: %s.", p_animation));
	_ensure_player_state()->animation_next_set[p_animation] = p_next;
}

String AnimationMixer::animation_get_next(const String& p_animation) const
{
	const String* next = _ensure_player_state()->animation_next_set.getptr(p_animation);
	return next ? *next : String();
}

void AnimationMixer::set_default_blend_time(double p_default)
{
	_ensure_player_state()->default_blend_time = p_default;
}

double AnimationMixer::get_default_blend_time() const
{
	return _ensure_player_state()->default_blend_time;
}

void AnimationMixer::set_blend_time(
	const String& p_animation1, const String& p_animation2, double p_time)
{
	ERR_FAIL_COND_MSG(
		!mx.animation_set.has(p_animation1), vformat("Animation not found: %s.", p_animation1));
	ERR_FAIL_COND_MSG(
		!mx.animation_set.has(p_animation2), vformat("Animation not found: %s.", p_animation2));
	ERR_FAIL_COND_MSG(p_time < 0, "Blend time cannot be smaller than 0.");

	AnimationPlayerState* ps = _ensure_player_state();
	BlendKey bk(p_animation1, p_animation2);
	if (Math::is_zero_approx(p_time)) {
		ps->blend_times.erase(bk);
	}
	else {
		ps->blend_times[bk] = p_time;
	}
}

double AnimationMixer::get_blend_time(
	const String& p_animation1, const String& p_animation2) const
{
	BlendKey bk(p_animation1, p_animation2);
	if (const double* blend_time = _ensure_player_state()->blend_times.getptr(bk)) {
		return *blend_time;
	}
	return 0;
}

void AnimationMixer::set_auto_capture(bool p_auto_capture)
{
	_ensure_player_state()->auto_capture = p_auto_capture;
}

bool AnimationMixer::is_auto_capture() const { return _ensure_player_state()->auto_capture; }

void AnimationMixer::set_auto_capture_duration(double p_auto_capture_duration)
{
	_ensure_player_state()->auto_capture_duration = p_auto_capture_duration;
}

double AnimationMixer::get_auto_capture_duration() const
{
	return _ensure_player_state()->auto_capture_duration;
}

void AnimationMixer::set_auto_capture_transition_type(
	Tween::TransitionType p_auto_capture_transition_type)
{
	_ensure_player_state()->auto_capture_transition_type = p_auto_capture_transition_type;
}

Tween::TransitionType AnimationMixer::get_auto_capture_transition_type() const
{
	return _ensure_player_state()->auto_capture_transition_type;
}

void AnimationMixer::set_auto_capture_ease_type(Tween::EaseType p_auto_capture_ease_type)
{
	_ensure_player_state()->auto_capture_ease_type = p_auto_capture_ease_type;
}

Tween::EaseType AnimationMixer::get_auto_capture_ease_type() const
{
	return _ensure_player_state()->auto_capture_ease_type;
}

void AnimationMixer::_rename_animation(const String& p_from_name, const String& p_to_name)
{
	AnimationPlayerState* ps = _ensure_player_state();
	LocalVector<BlendKey> to_erase;
	HashMap<BlendKey, double> to_insert;
	for (const KeyValue<BlendKey, double>& E : ps->blend_times) {
		BlendKey bk = E.key;
		BlendKey new_bk = bk;
		bool erase = false;
		if (bk.first == p_from_name) {
			new_bk.first = p_to_name;
			erase = true;
		}
		if (bk.second == p_from_name) {
			new_bk.second = p_to_name;
			erase = true;
		}
		if (erase) {
			to_erase.push_back(bk);
			to_insert[new_bk] = E.value;
		}
	}

	for (const BlendKey& bk : to_erase) {
		ps->blend_times.erase(bk);
	}

	while (to_insert.size()) {
		ps->blend_times[to_insert.begin()->key] = to_insert.begin()->value;
		to_insert.remove(to_insert.begin());
	}

	if (ps->autoplay == p_from_name) {
		ps->autoplay = p_to_name;
	}
}

void AnimationMixer::_capture(
	String const&, bool, double, Tween::TransitionType, Tween::EaseType)
{
}

void AnimationMixer::_stop_internal(bool p_reset, bool p_keep_state)
{
	AnimationPlayerState* ps = _ensure_player_state();
	ps->playing = false;
	_set_process(false);
	if (p_reset) {
		ps->pb_pos = ps->pb_get_start_time();
		if (!p_keep_state && ps->pb_is_enabled && is_inside_tree()) {
			_process_animation(0.0, true);
		}
		ps->pb_is_enabled = false;
		ps->playback_queue.clear();
	}
}

void AnimationMixer::play_section(const String& p_name, double p_start_time,
	double p_end_time, double p_custom_blend, float p_custom_scale, bool p_from_end)
{
	(void)p_custom_blend;
	AnimationPlayerState* ps = _ensure_player_state();
	String name = p_name.is_empty() ? ps->playback_assigned : p_name;
	ERR_FAIL_COND_MSG(name.is_empty(), "No animation name specified for AnimationPlayer::play.");
	AnimationData* ad = mx.animation_set.getptr(name);
	ERR_FAIL_NULL_MSG(ad, vformat("Animation not found: %s.", name));

	ps->pb_is_enabled = true;
	ps->pb_animation_name = name;
	ps->playback_assigned = name;
	ps->pb_animation_length = ad->first->get_length();
	ps->pb_start_time = p_start_time;
	ps->pb_end_time = p_end_time;
	ps->pb_speed_scale = p_custom_scale;
	ps->pb_pos = p_from_end ? ps->pb_get_end_time() : ps->pb_get_start_time();
	ps->playback_started = true;
	ps->end_reached = false;
	ps->end_notify = false;
	ps->playing = true;
	_set_process(true);
	if (is_inside_tree()) {
		_process_animation(0.0);
	}
}

void AnimationMixer::set_current_animation(const String& p_animation)
{
	if (p_animation.is_empty() || p_animation == "[stop]") {
		stop();
	} else if (!is_playing()) {
		set_assigned_animation(p_animation);
	} else if (_ensure_player_state()->playback_assigned != p_animation) {
		play(p_animation);
	}
}

void AnimationMixer::set_assigned_animation(const String& p_animation)
{
	AnimationPlayerState* ps = _ensure_player_state();
	ERR_FAIL_COND(!mx.animation_set.has(p_animation));
	ps->playback_assigned = p_animation;
	ps->pb_animation_name = p_animation;
	ps->pb_animation_length = mx.animation_set[p_animation].first->get_length();
	ps->pb_is_enabled = true;
	ps->pb_pos = 0.0;
}

void AnimationMixer::set_root_animation_node(const Ref<AnimationNode>& p_animation_node)
{
	AnimationTreeState* ts = _ensure_tree_state();
	ts->root_animation_node = p_animation_node;
	ts->validation_dirty = true;
	ts->properties_dirty = true;
}

Ref<AnimationNode> AnimationMixer::get_root_animation_node() const
{
	return _ensure_tree_state()->root_animation_node;
}

void AnimationMixer::set_advance_expression_base_node(const NodePath& p_path)
{
	_ensure_tree_state()->advance_expression_base_node = p_path;
}

NodePath AnimationMixer::get_advance_expression_base_node() const
{
	return _ensure_tree_state()->advance_expression_base_node;
}

bool AnimationMixer::is_state_invalid() const
{
	return !tuple_get<4>(_ensure_tree_state()->process_state);
}

const AHashMap<String, AnimationNode::InvalidInstance>&
AnimationMixer::get_invalid_instances() const
{
	return tuple_get<5>(_ensure_tree_state()->process_state);
}

PackedStringArray AnimationMixer::get_configuration_warnings() const
{
	PackedStringArray warnings = Node::get_configuration_warnings();
	if (mixer_kind == MIXER_TREE && (!tree_state || tree_state->root_animation_node.is_null())) {
		warnings.push_back(RTR("No root AnimationNode for the graph is set."));
	}
	return warnings;
}

void AnimationMixer::_add_validation_error(
	const String& p_path, const String& p_error, int p_input_index) const
{
	AnimationNode::InvalidInstance& invalid_instance =
		const_cast<AHashMap<String, AnimationNode::InvalidInstance>&>(
			tuple_get<5>(_ensure_tree_state()->process_state))[p_path];

	if (p_input_index == -1) {
		if (invalid_instance.first.find(p_error) == -1) {
			invalid_instance.first.push_back(p_error);
		}
	}
	else {
		for (const AnimationNode::InputError& E : invalid_instance.second) {
			if (E.first == p_input_index) {
				return;
			}
		}
		invalid_instance.second.push_back({p_input_index, p_error});
	}
}

void AnimationMixer::set_animation_player(const NodePath& p_path)
{
	_ensure_tree_state()->animation_player = p_path;
}

NodePath AnimationMixer::get_animation_player() const
{
	return _ensure_tree_state()->animation_player;
}

#ifdef ENABLE_ACTIVITY_TRACKING
real_t AnimationMixer::get_connection_activity(const String& p_path, int p_connection) const
{
	const AnimationNodeInstance* a = get_node_instance_by_path_or_null(p_path);
	if (!a) {
		return 0;
	}

	const LocalVector<AnimationNodeInstance::Activity>& activity = a->input_activity;
	if (p_connection < 0 || p_connection >= (int64_t)activity.size() ||
		activity[p_connection].first != _ensure_tree_state()->process_pass) {
		return 0;
	}

	return activity[p_connection].second;
}
#endif

#ifdef TOOLS_ENABLED
String AnimationMixer::get_editor_error_message() const
{
	if (!is_active()) {
		return TTR("The AnimationTree is inactive.\nActivate it in the inspector to enable "
				   "playback; check node warnings if activation fails.");
	}
	else if (!is_enabled()) {
		return TTR("The AnimationTree node (or one of its ancestors) has its process mode set to "
				   "Disabled.\nChange the process mode in the inspector to allow playback.");
	}
	return "";
}
#endif

void AnimationMixer::_update_properties() const {}

void AnimationMixer::_update_connections() {}

void AnimationMixer::_setup_animation_player() {}

// ---------------------------------------------------------------------------
// RootMotionView
// ---------------------------------------------------------------------------

#ifndef _3D_DISABLED


class RootMotionView : public Node3D {
public:
	RenderInstance3D render_instance;

	Ref<ImmediateMesh> immediate;
	NodePath path;
	real_t cell_size = 1.0;
	real_t radius = 10.0;
	bool use_in_game = false;
	Color color = Color(0.5, 0.5, 1.0);
	bool first = true;
	bool zero_y = true;

	Ref<Material> immediate_material;

	Transform3D accumulated;

protected:
	void _notification(int p_what);
	VOLTAIRE_NOTIFICATION(RootMotionView, Node3D)
	virtual void fti_update_servers_xform() override;

public:
	virtual bool has_render_instance() const override { return true; }
	RID get_instance() const { return render_instance.get_instance(); }
	void set_base(const RID &p_base) { render_instance.set_base(p_base); }
	RID get_base() const { return render_instance.get_base(); }

	void set_animation_mixer(const NodePath &p_path);
	NodePath get_animation_mixer() const;

	void set_color(const Color &p_color);
	Color get_color() const;

	void set_cell_size(float p_size);
	float get_cell_size() const;

	void set_radius(float p_radius);
	float get_radius() const;

	void set_zero_y(bool p_zero_y);
	bool get_zero_y() const;

	AABB get_aabb() const;

	RootMotionView();
	~RootMotionView();
};


void RootMotionView::set_animation_mixer(const NodePath& p_path)
{
	path = p_path;
	first = true;
}

NodePath RootMotionView::get_animation_mixer() const { return path; }

void RootMotionView::set_color(const Color& p_color)
{
	color = p_color;
	first = true;
}

Color RootMotionView::get_color() const { return color; }

void RootMotionView::set_cell_size(float p_size)
{
	cell_size = p_size;
	first = true;
}

float RootMotionView::get_cell_size() const { return cell_size; }

void RootMotionView::set_radius(float p_radius)
{
	radius = p_radius;
	first = true;
}

float RootMotionView::get_radius() const { return radius; }

void RootMotionView::set_zero_y(bool p_zero_y) { zero_y = p_zero_y; }

bool RootMotionView::get_zero_y() const { return zero_y; }

AABB RootMotionView::get_aabb() const
{
	return AABB(Vector3(-radius, 0, -radius), Vector3(radius * 2, 0.001, radius * 2));
}

void RootMotionView::_notification(int p_what)
{
	render_instance.notification(this, p_what);
}

void RootMotionView::fti_update_servers_xform()
{
	render_instance.fti_update_servers_xform(this);
}

RootMotionView::RootMotionView()
{
	if (Engine::is_editor_hint()) {
		set_process_internal(true);
	}
	immediate.instantiate(Mesh::KIND_IMMEDIATE);
	set_base(immediate->get_rid());
}

RootMotionView::~RootMotionView() { set_base(RID()); }

#endif // _3D_DISABLED


// ---------------------------------------------------------------------------
// Tween
// ---------------------------------------------------------------------------

// Derived from Robert Penner's easing equations: http://robertpenner.com/easing/
// Copyright (c) 2001 Robert Penner.

namespace Linear {
inline real_t in(real_t t, real_t b, real_t c, real_t d) {
	return c * t / d + b;
}
}; // namespace Linear

namespace Sine {
inline real_t in(real_t t, real_t b, real_t c, real_t d) {
	return -c * Math::cos(t / d * (Math::PI / 2)) + c + b;
}

inline real_t out(real_t t, real_t b, real_t c, real_t d) {
	return c * Math::sin(t / d * (Math::PI / 2)) + b;
}

inline real_t in_out(real_t t, real_t b, real_t c, real_t d) {
	return -c / 2 * (Math::cos(Math::PI * t / d) - 1) + b;
}

inline real_t out_in(real_t t, real_t b, real_t c, real_t d) {
	if (t < d / 2) {
		return out(t * 2, b, c / 2, d);
	}
	real_t h = c / 2;
	return in(t * 2 - d, b + h, h, d);
}
}; // namespace Sine

namespace Quint {
inline real_t in(real_t t, real_t b, real_t c, real_t d) {
	return c * Math::pow(t / d, 5) + b;
}

inline real_t out(real_t t, real_t b, real_t c, real_t d) {
	return c * (Math::pow(t / d - 1, 5) + 1) + b;
}

inline real_t in_out(real_t t, real_t b, real_t c, real_t d) {
	t = t / d * 2;

	if (t < 1) {
		return c / 2 * Math::pow(t, 5) + b;
	}
	return c / 2 * (Math::pow(t - 2, 5) + 2) + b;
}

inline real_t out_in(real_t t, real_t b, real_t c, real_t d) {
	if (t < d / 2) {
		return out(t * 2, b, c / 2, d);
	}
	real_t h = c / 2;
	return in(t * 2 - d, b + h, h, d);
}
}; // namespace Quint

namespace Quart {
inline real_t in(real_t t, real_t b, real_t c, real_t d) {
	return c * Math::pow(t / d, 4) + b;
}

inline real_t out(real_t t, real_t b, real_t c, real_t d) {
	return -c * (Math::pow(t / d - 1, 4) - 1) + b;
}

inline real_t in_out(real_t t, real_t b, real_t c, real_t d) {
	t = t / d * 2;

	if (t < 1) {
		return c / 2 * Math::pow(t, 4) + b;
	}
	return -c / 2 * (Math::pow(t - 2, 4) - 2) + b;
}

inline real_t out_in(real_t t, real_t b, real_t c, real_t d) {
	if (t < d / 2) {
		return out(t * 2, b, c / 2, d);
	}
	real_t h = c / 2;
	return in(t * 2 - d, b + h, h, d);
}
}; // namespace Quart

namespace Quad {
inline real_t in(real_t t, real_t b, real_t c, real_t d) {
	return c * Math::pow(t / d, 2) + b;
}

inline real_t out(real_t t, real_t b, real_t c, real_t d) {
	t /= d;
	return -c * t * (t - 2) + b;
}

inline real_t in_out(real_t t, real_t b, real_t c, real_t d) {
	t = t / d * 2;

	if (t < 1) {
		return c / 2 * Math::pow(t, 2) + b;
	}
	return -c / 2 * ((t - 1) * (t - 3) - 1) + b;
}

inline real_t out_in(real_t t, real_t b, real_t c, real_t d) {
	if (t < d / 2) {
		return out(t * 2, b, c / 2, d);
	}
	real_t h = c / 2;
	return in(t * 2 - d, b + h, h, d);
}
}; // namespace Quad

namespace Expo {
inline real_t in(real_t t, real_t b, real_t c, real_t d) {
	if (t == 0) {
		return b;
	}
	return c * Math::pow(2, 10 * (t / d - 1)) + b - c * 0.001;
}

inline real_t out(real_t t, real_t b, real_t c, real_t d) {
	if (t == d) {
		return b + c;
	}
	return c * 1.001 * (-Math::pow(2, -10 * t / d) + 1) + b;
}

inline real_t in_out(real_t t, real_t b, real_t c, real_t d) {
	if (t == 0) {
		return b;
	}

	if (t == d) {
		return b + c;
	}

	t = t / d * 2;

	if (t < 1) {
		return c / 2 * Math::pow(2, 10 * (t - 1)) + b - c * 0.0005;
	}
	return c / 2 * 1.0005 * (-Math::pow(2, -10 * (t - 1)) + 2) + b;
}

inline real_t out_in(real_t t, real_t b, real_t c, real_t d) {
	if (t < d / 2) {
		return out(t * 2, b, c / 2, d);
	}
	real_t h = c / 2;
	return in(t * 2 - d, b + h, h, d);
}
}; // namespace Expo

namespace Elastic {
inline real_t in(real_t t, real_t b, real_t c, real_t d) {
	if (t == 0) {
		return b;
	}

	t /= d;
	if (t == 1) {
		return b + c;
	}

	t -= 1;
	float p = d * 0.3f;
	float a = c * Math::pow(2, 10 * t);
	float s = p / 4;

	return -(a * Math::sin((t * d - s) * (2 * Math::PI) / p)) + b;
}

inline real_t out(real_t t, real_t b, real_t c, real_t d) {
	if (t == 0) {
		return b;
	}

	t /= d;
	if (t == 1) {
		return b + c;
	}

	float p = d * 0.3f;
	float s = p / 4;

	return (c * Math::pow(2, -10 * t) * Math::sin((t * d - s) * (2 * Math::PI) / p) + c + b);
}

inline real_t in_out(real_t t, real_t b, real_t c, real_t d) {
	if (t == 0) {
		return b;
	}

	if ((t /= d / 2) == 2) {
		return b + c;
	}

	float p = d * (0.3f * 1.5f);
	float a = c;
	float s = p / 4;

	if (t < 1) {
		t -= 1;
		a *= Math::pow(2, 10 * t);
		return -0.5f * (a * Math::sin((t * d - s) * (2 * Math::PI) / p)) + b;
	}

	t -= 1;
	a *= Math::pow(2, -10 * t);
	return a * Math::sin((t * d - s) * (2 * Math::PI) / p) * 0.5f + c + b;
}

inline real_t out_in(real_t t, real_t b, real_t c, real_t d) {
	if (t < d / 2) {
		return out(t * 2, b, c / 2, d);
	}
	real_t h = c / 2;
	return in(t * 2 - d, b + h, h, d);
}
}; // namespace Elastic

namespace Cubic {
inline real_t in(real_t t, real_t b, real_t c, real_t d) {
	t /= d;
	return c * t * t * t + b;
}

inline real_t out(real_t t, real_t b, real_t c, real_t d) {
	t = t / d - 1;
	return c * (t * t * t + 1) + b;
}

inline real_t in_out(real_t t, real_t b, real_t c, real_t d) {
	t /= d / 2;
	if (t < 1) {
		return c / 2 * t * t * t + b;
	}

	t -= 2;
	return c / 2 * (t * t * t + 2) + b;
}

inline real_t out_in(real_t t, real_t b, real_t c, real_t d) {
	if (t < d / 2) {
		return out(t * 2, b, c / 2, d);
	}
	real_t h = c / 2;
	return in(t * 2 - d, b + h, h, d);
}
}; // namespace Cubic

namespace Circ {
inline real_t in(real_t t, real_t b, real_t c, real_t d) {
	t /= d;
	return -c * (Math::sqrt(1 - t * t) - 1) + b;
}

inline real_t out(real_t t, real_t b, real_t c, real_t d) {
	t = t / d - 1;
	return c * Math::sqrt(1 - t * t) + b;
}

inline real_t in_out(real_t t, real_t b, real_t c, real_t d) {
	t /= d / 2;
	if (t < 1) {
		return -c / 2 * (Math::sqrt(1 - t * t) - 1) + b;
	}

	t -= 2;
	return c / 2 * (Math::sqrt(1 - t * t) + 1) + b;
}

inline real_t out_in(real_t t, real_t b, real_t c, real_t d) {
	if (t < d / 2) {
		return out(t * 2, b, c / 2, d);
	}
	real_t h = c / 2;
	return in(t * 2 - d, b + h, h, d);
}
}; // namespace Circ

namespace Bounce {
inline real_t out(real_t t, real_t b, real_t c, real_t d) {
	t /= d;

	if (t < (1 / 2.75f)) {
		return c * (7.5625f * t * t) + b;
	}

	if (t < (2 / 2.75f)) {
		t -= 1.5f / 2.75f;
		return c * (7.5625f * t * t + 0.75f) + b;
	}

	if (t < (2.5 / 2.75)) {
		t -= 2.25f / 2.75f;
		return c * (7.5625f * t * t + 0.9375f) + b;
	}

	t -= 2.625f / 2.75f;
	return c * (7.5625f * t * t + 0.984375f) + b;
}

inline real_t in(real_t t, real_t b, real_t c, real_t d) {
	return c - out(d - t, 0, c, d) + b;
}

inline real_t in_out(real_t t, real_t b, real_t c, real_t d) {
	if (t < d / 2) {
		return in(t * 2, b, c / 2, d);
	}
	real_t h = c / 2;
	return out(t * 2 - d, b + h, h, d);
}

inline real_t out_in(real_t t, real_t b, real_t c, real_t d) {
	if (t < d / 2) {
		return out(t * 2, b, c / 2, d);
	}
	real_t h = c / 2;
	return in(t * 2 - d, b + h, h, d);
}
}; // namespace Bounce

namespace Back {
inline real_t in(real_t t, real_t b, real_t c, real_t d) {
	float s = 1.70158f;
	t /= d;

	return c * t * t * ((s + 1) * t - s) + b;
}

inline real_t out(real_t t, real_t b, real_t c, real_t d) {
	float s = 1.70158f;
	t = t / d - 1;

	return c * (t * t * ((s + 1) * t + s) + 1) + b;
}

inline real_t in_out(real_t t, real_t b, real_t c, real_t d) {
	float s = 1.70158f * 1.525f;
	t /= d / 2;

	if (t < 1) {
		return c / 2 * (t * t * ((s + 1) * t - s)) + b;
	}

	t -= 2;
	return c / 2 * (t * t * ((s + 1) * t + s) + 2) + b;
}

inline real_t out_in(real_t t, real_t b, real_t c, real_t d) {
	if (t < d / 2) {
		return out(t * 2, b, c / 2, d);
	}
	real_t h = c / 2;
	return in(t * 2 - d, b + h, h, d);
}
}; // namespace Back

namespace Spring {
inline real_t out(real_t t, real_t b, real_t c, real_t d) {
	t /= d;
	real_t s = 1.0 - t;
	t = (Math::sin(t * Math::PI * (0.2 + 2.5 * t * t * t)) * Math::pow(s, (real_t)2.2) + t) * (1.0 + (1.2 * s));
	return c * t + b;
}

inline real_t in(real_t t, real_t b, real_t c, real_t d) {
	return c - out(d - t, 0, c, d) + b;
}

inline real_t in_out(real_t t, real_t b, real_t c, real_t d) {
	if (t < d / 2) {
		return in(t * 2, b, c / 2, d);
	}
	real_t h = c / 2;
	return out(t * 2 - d, b + h, h, d);
}

inline real_t out_in(real_t t, real_t b, real_t c, real_t d) {
	if (t < d / 2) {
		return out(t * 2, b, c / 2, d);
	}
	real_t h = c / 2;
	return in(t * 2 - d, b + h, h, d);
}
}; // namespace Spring


#define CHECK_VALID()                                                                              \
	ERR_FAIL_COND_V_MSG(                                                                           \
		!valid, nullptr, "Tween invalid. Either finished or created outside scene tree.");         \
	ERR_FAIL_COND_V_MSG(                                                                           \
		started, nullptr, "Can't append to a Tween that has started. Use stop() first.");

Tween::interpolater Tween::interpolaters[Tween::TRANS_MAX][Tween::EASE_MAX] = {
	{&Linear::in, &Linear::in, &Linear::in, &Linear::in}, // Linear is the same for each easing.
	{&Sine::in, &Sine::out, &Sine::in_out, &Sine::out_in},
	{&Quint::in, &Quint::out, &Quint::in_out, &Quint::out_in},
	{&Quart::in, &Quart::out, &Quart::in_out, &Quart::out_in},
	{&Quad::in, &Quad::out, &Quad::in_out, &Quad::out_in},
	{&Expo::in, &Expo::out, &Expo::in_out, &Expo::out_in},
	{&Elastic::in, &Elastic::out, &Elastic::in_out, &Elastic::out_in},
	{&Cubic::in, &Cubic::out, &Cubic::in_out, &Cubic::out_in},
	{&Circ::in, &Circ::out, &Circ::in_out, &Circ::out_in},
	{&Bounce::in, &Bounce::out, &Bounce::in_out, &Bounce::out_in},
	{&Back::in, &Back::out, &Back::in_out, &Back::out_in},
	{&Spring::in, &Spring::out, &Spring::in_out, &Spring::out_in},
};

void Tween::_start_tweeners()
{
	if (tweeners.is_empty()) {
		dead = true;
		ERR_FAIL_MSG("Tween without commands, aborting.");
	}

	for (Ref<Tweener>& tweener : tweeners[current_step]) {
		tweener->start();
	}
}

void Tween::_stop_internal(bool p_reset)
{
	running = false;
	if (p_reset) {
		started = false;
		dead = false;
		total_time = 0;
	}
}

Ref<Tweener> Tween::tween_interval(double p_time)
{
	CHECK_VALID();
	Ref<Tweener> tweener;
	tweener.instantiate(Tweener::TWEENER_INTERVAL, p_time);
	append(tweener);
	return tweener;
}

Ref<Tweener> Tween::tween_subtween(Tween* rp_subtween)
{
	CHECK_VALID();
	ERR_FAIL_NULL_V(rp_subtween, nullptr);

	Ref<Tweener> tweener;
	tweener.instantiate(Ref<Tween>(rp_subtween));

	// Remove the tween from its parent tree, if it has one.
	// If the user created this tween without a parent tree attached,
	// then this step isn't necessary.
	if (tweener->subtween->is_in_tree) {
		SceneTree::remove_tween(tweener->subtween);
		tweener->subtween->is_in_tree = false;
	}
	subtweens.push_back(rp_subtween);
	append(tweener);
	return tweener;
}

Ref<Tweener> Tween::tween_callback(void (*p_callback)())
{
	CHECK_VALID();
	Ref<Tweener> tweener;
	tweener.instantiate(Tweener::TWEENER_CALLBACK);
	tweener->callback = p_callback;
	append(tweener);
	return tweener;
}

Ref<Tweener> Tween::tween_property(const Vector<String>& p_property, double p_duration)
{
	CHECK_VALID();
	Ref<Tweener> tweener;
	tweener.instantiate(Tweener::TWEENER_PROPERTY, p_duration);
	tweener->property = p_property;
	append(tweener);
	return tweener;
}

Ref<Tweener> Tween::tween_method(double p_duration)
{
	CHECK_VALID();
	Ref<Tweener> tweener;
	tweener.instantiate(Tweener::TWEENER_METHOD, p_duration);
	append(tweener);
	return tweener;
}

void Tween::append(Ref<Tweener> p_tweener)
{
	p_tweener->set_tween(this);

	if (parallel_enabled) {
		current_step = MAX(current_step, 0);
	}
	else {
		current_step++;
	}
	parallel_enabled = default_parallel;

	tweeners.resize(current_step + 1);
	tweeners[current_step].push_back(p_tweener);
}

void Tween::stop() { _stop_internal(true); }

void Tween::pause() { _stop_internal(false); }

void Tween::play()
{
	ERR_FAIL_COND_MSG(!valid, "Tween invalid. Either finished or created outside scene tree.");
	ERR_FAIL_COND_MSG(dead, "Can't play finished Tween, use stop() first to reset its state.");
	running = true;
}

void Tween::kill()
{
	running = false; // For the sake of is_running().
	valid = false;
	dead = true;

	// Kill all subtweens of this tween.
	for (Ref<Tween>& st : subtweens) {
		st->kill();
	}
}

bool Tween::has_tweeners() const { return !tweeners.is_empty(); }

bool Tween::is_running() { return running; }

bool Tween::is_valid() { return valid; }

void Tween::clear()
{
	valid = false;
	tweeners.clear();
}

Tween* Tween::set_process_mode(TweenProcessMode p_mode)
{
	process_mode = p_mode;
	return this;
}

Tween::TweenProcessMode Tween::get_process_mode() const { return process_mode; }

Tween* Tween::set_pause_mode(TweenPauseMode p_mode)
{
	pause_mode = p_mode;
	return this;
}

Tween::TweenPauseMode Tween::get_pause_mode() const { return pause_mode; }

Tween* Tween::set_ignore_time_scale(bool p_ignore)
{
	ignore_time_scale = p_ignore;
	return this;
}

bool Tween::is_ignoring_time_scale() const { return ignore_time_scale; }

Tween* Tween::set_parallel(bool p_parallel)
{
	default_parallel = p_parallel;
	parallel_enabled = p_parallel;
	return this;
}

Tween* Tween::set_loops(int p_loops)
{
	loops = p_loops;
	return this;
}

int Tween::get_loops_left() const
{
	if (loops <= 0) {
		return -1; // Infinite loop.
	}
	else {
		return loops - loops_done;
	}
}

Tween* Tween::set_speed_scale(float p_speed)
{
	speed_scale = p_speed;
	return this;
}

Tween* Tween::set_trans(TransitionType p_trans)
{
	default_transition = p_trans;
	return this;
}

Tween::TransitionType Tween::get_trans() const { return default_transition; }

Tween* Tween::set_ease(EaseType p_ease)
{
	default_ease = p_ease;
	return this;
}

Tween::EaseType Tween::get_ease() const { return default_ease; }

Tween* Tween::parallel()
{
	parallel_enabled = true;
	return this;
}

Tween* Tween::chain()
{
	parallel_enabled = false;
	return this;
}

bool Tween::custom_step(double p_delta)
{
	ERR_FAIL_COND_V_MSG(in_step, true, "Can't call custom_step() during another Tween step.");

	bool r = running;
	running = true;
	bool ret = step(p_delta);
	running = running && r; // Running might turn false when Tween finished.
	return ret;
}

bool Tween::step(double p_delta) { return true; }

bool Tween::can_process(bool p_tree_paused) const
{
	if (is_bound && pause_mode == TWEEN_PAUSE_BOUND) {
		Node* node = get_bound_node();
		if (node) {
			return node->is_inside_tree() && node->can_process();
		}
	}

	return !p_tree_paused || pause_mode == TWEEN_PAUSE_PROCESS;
}

double Tween::get_total_time() const { return total_time; }

real_t Tween::run_equation(TransitionType p_trans_type, EaseType p_ease_type, real_t p_time,
	real_t p_initial, real_t p_delta, real_t p_duration)
{
	if (p_duration == 0) {
		// Special case to avoid dividing by 0 in equations.
		return p_initial + p_delta;
	}

	interpolater func = interpolaters[p_trans_type][p_ease_type];
	return func(p_time, p_initial, p_delta, p_duration);
}

Tween* Tween::bind_node(const Node* rp_node)
{
	ERR_FAIL_NULL_V(rp_node, this);
	bound_node = const_cast<Node*>(rp_node);
	is_bound = true;
	return this;
}

Node* Tween::get_bound_node() const { return bound_node; }

String Tween::_to_string() { return String(); }

Tween::Tween() { ERR_FAIL_MSG("Tween can't be created directly. Use create_tween() method."); }

Tween::Tween(bool p_in_tree)
{
	is_in_tree = p_in_tree;
	valid = true;
}

Tween::~Tween() = default;

// ---------------------------------------------------------------------------
// Tweener
// ---------------------------------------------------------------------------

Ref<Tweener> Tweener::from(double p_value)
{
	initial_val = p_value;
	do_continue = false;
	return this;
}

Ref<Tweener> Tweener::from_current()
{
	do_continue = false;
	return this;
}

Ref<Tweener> Tweener::as_relative()
{
	relative = true;
	return this;
}

Ref<Tweener> Tweener::set_trans(Tween::TransitionType p_trans)
{
	trans_type = p_trans;
	return this;
}

Ref<Tweener> Tweener::set_ease(Tween::EaseType p_ease)
{
	ease_type = p_ease;
	return this;
}

Ref<Tweener> Tweener::set_custom_interpolator(real_t (*p_interpolator)(real_t))
{
	custom_interpolator = p_interpolator;
	return this;
}

Ref<Tweener> Tweener::set_delay(double p_delay)
{
	delay = p_delay;
	return this;
}

Ref<Tweener> Tweener::set_timeout(double p_timeout)
{
	timeout = p_timeout;
	return this;
}

void Tweener::set_tween(const Ref<Tween>& p_tween)
{
	tween = p_tween.ptr();
	if (type == TWEENER_PROPERTY || type == TWEENER_METHOD) {
		if (trans_type == Tween::TRANS_MAX && p_tween.is_valid()) {
			trans_type = p_tween->get_trans();
		}
		if (ease_type == Tween::EASE_MAX && p_tween.is_valid()) {
			ease_type = p_tween->get_ease();
		}
	}
}

Ref<Tween> Tweener::_get_tween() { return Ref<Tween>(tween); }

void Tweener::_finish() { finished = true; }

void Tweener::start()
{
	elapsed_time = 0;
	finished = false;

	switch (type) {
	case TWEENER_SUBTWEEN: {
		if (subtween.is_null()) {
			_finish();
			return;
		}
		// Reset the subtween.
		subtween->stop();

		// It's possible that a subtween could be killed before it is started;
		// if so, we just want to skip it entirely.
		if (subtween->is_valid()) {
			subtween->play();
		}
		else {
			_finish();
		}
	} break;
	case TWEENER_AWAIT: {
		received = false;
	} break;
	case TWEENER_INTERVAL:
	case TWEENER_CALLBACK:
	case TWEENER_PROPERTY:
	case TWEENER_METHOD:
		break;
	}
}

bool Tweener::step(double& r_delta)
{
	switch (type) {
	case TWEENER_INTERVAL: {
		if (finished) {
			return false;
		}

		elapsed_time += r_delta;

		if (elapsed_time < duration) {
			r_delta = 0;
			return true;
		}
		else {
			r_delta = elapsed_time - duration;
			_finish();
			return false;
		}
	}
	case TWEENER_SUBTWEEN: {
		if (finished) {
			return false;
		}

		elapsed_time += r_delta;

		if (elapsed_time < delay) {
			r_delta = 0;
			return true;
		}

		if (subtween.is_null() || !subtween->step(r_delta)) {
			r_delta = elapsed_time - delay - (subtween.is_valid() ? subtween->get_total_time() : 0.0);
			_finish();
			return false;
		}

		r_delta = 0;
		return true;
	}
	case TWEENER_CALLBACK: {
		if (finished) {
			return false;
		}

		elapsed_time += r_delta;
		if (elapsed_time < delay) {
			r_delta = 0;
			return true;
		}

		if (callback) {
			callback();
		}
		r_delta = elapsed_time - delay;
		_finish();
		return false;
	}
	case TWEENER_PROPERTY:
	case TWEENER_METHOD:
	case TWEENER_AWAIT: {
		return true;
	}
	}
	return false;
}

Tweener::Tweener()
{
	ERR_FAIL_MSG("Tweener can't be created directly. Use the tween_*() methods in Tween.");
}

Tweener::Tweener(Type p_type) : type(p_type) {}

Tweener::Tweener(Type p_type, double p_duration) : type(p_type), duration(p_duration) {}

Tweener::Tweener(const Ref<Tween>& p_subtween) : subtween(p_subtween), type(TWEENER_SUBTWEEN) {}

#include <cfloat>

// ---------------------------------------------------------------------------
// GraphEditMinimap
// ---------------------------------------------------------------------------

constexpr int MINIMAP_OFFSET = 12;
constexpr int MINIMAP_PADDING = 5;
constexpr int MIN_DRAG_DISTANCE_FOR_VALID_CONNECTION = 20;
constexpr int MAX_CONNECTION_LINE_CURVE_TESSELATION_STAGES = 5;
constexpr int GRID_MINOR_STEPS_PER_MAJOR_LINE = 10;
constexpr int GRID_MINOR_STEPS_PER_MAJOR_DOT = 5;
constexpr int GRID_MIN_SNAPPING_DISTANCE = 2;
constexpr int GRID_MAX_SNAPPING_DISTANCE = 100;

Control::CursorShape GraphEditMinimap::get_cursor_shape(const Point2& p_pos) const
{
	if (is_resizing || (p_pos.x < tc_resizer->get_width() &&
						   p_pos.y < tc_resizer->get_height())) {
		return CURSOR_FDIAGSIZE;
	}

	return Control::get_cursor_shape(p_pos);
}

void GraphEditMinimap::update_minimap()
{
	Vector2 graph_offset = _get_graph_offset();
	Vector2 graph_size = _get_graph_size();

	camera_position = ge->get_scroll_offset() - graph_offset;
	camera_size = ge->get_size();

	Vector2 render_size = _get_render_size();
	float target_ratio = render_size.width / render_size.height;
	float graph_ratio = graph_size.width / graph_size.height;

	graph_proportions = graph_size;
	graph_padding = Vector2(0, 0);
	if (graph_ratio > target_ratio) {
		graph_proportions.width = graph_size.width;
		graph_proportions.height = graph_size.width / target_ratio;
		graph_padding.y = Math::abs(graph_size.height - graph_proportions.y) / 2;
	}
	else {
		graph_proportions.width = graph_size.height * target_ratio;
		graph_proportions.height = graph_size.height;
		graph_padding.x = Math::abs(graph_size.width - graph_proportions.x) / 2;
	}

	// This centers minimap inside the minimap rectangle.
	minimap_offset = minimap_padding + _convert_from_graph_position(graph_padding);
}

Rect2 GraphEditMinimap::get_camera_rect()
{
	Vector2 camera_center =
		_convert_from_graph_position(camera_position + camera_size / 2) + minimap_offset;
	Vector2 camera_viewport = _convert_from_graph_position(camera_size);
	Vector2 camera_pos = (camera_center - camera_viewport / 2);
	return Rect2(camera_pos, camera_viewport);
}

Vector2 GraphEditMinimap::_get_render_size()
{
	if (!is_inside_tree()) {
		return Vector2(0, 0);
	}

	return get_size() - 2 * minimap_padding;
}

Vector2 GraphEditMinimap::_get_graph_offset() { return ge->min_scroll_offset; }

Vector2 GraphEditMinimap::_get_graph_size()
{
	Vector2 graph_size = ge->max_scroll_offset - ge->min_scroll_offset;

	if (graph_size.width == 0) {
		graph_size.width = 1;
	}
	if (graph_size.height == 0) {
		graph_size.height = 1;
	}

	return graph_size;
}

Vector2 GraphEditMinimap::_convert_from_graph_position(const Vector2& p_position)
{
	Vector2 map_position = Vector2(0, 0);
	Vector2 render_size = _get_render_size();

	map_position.x = p_position.x * render_size.width / graph_proportions.x;
	map_position.y = p_position.y * render_size.height / graph_proportions.y;

	return map_position;
}

Vector2 GraphEditMinimap::_convert_to_graph_position(const Vector2& p_position)
{
	Vector2 graph_position = Vector2(0, 0);
	Vector2 render_size = _get_render_size();

	graph_position.x = p_position.x * graph_proportions.x / render_size.width;
	graph_position.y = p_position.y * graph_proportions.y / render_size.height;

	return graph_position;
}

void GraphEditMinimap::_adjust_graph_scroll(const Vector2& p_offset)
{
	Vector2 graph_offset = _get_graph_offset();
	ge->set_scroll_offset(p_offset + graph_offset - camera_size / 2);
}

GraphEditMinimap::GraphEditMinimap(GraphEdit* p_edit)
{
	ge = p_edit;

	minimap_padding = Vector2(MINIMAP_PADDING, MINIMAP_PADDING);
	minimap_offset = minimap_padding + _convert_from_graph_position(graph_padding);
}

// ---------------------------------------------------------------------------
// GraphEdit
// ---------------------------------------------------------------------------

Ref<Shader> GraphEdit::default_connections_shader;

void GraphEdit::init_shaders()
{
	default_connections_shader.instantiate();
	default_connections_shader->set_code(R"(
// Connection lines shader.
shader_type canvas_item;
render_mode blend_mix;

uniform vec4 rim_color : source_color;
uniform int from_type;
uniform int to_type;
uniform float line_width;

void fragment(){
	float fake_aa_width = 1.5/line_width;
	float rim_width = 1.5/line_width;

	float dist = abs(UV.y - 0.5);
	float alpha = smoothstep(0.5, 0.5-fake_aa_width, dist);
	vec4 final_color = mix(rim_color, COLOR, smoothstep(0.5-rim_width, 0.5-fake_aa_width-rim_width, dist));
	COLOR = vec4(final_color.rgb, final_color.a*alpha);
}
)");
}

void GraphEdit::finish_shaders() { default_connections_shader.unref(); }

Control::CursorShape GraphEdit::get_cursor_shape(const Point2& p_pos) const
{
	if (moving_selection) {
		return CURSOR_MOVE;
	}

	return Control::get_cursor_shape(p_pos);
}

bool GraphEdit::is_node_connected(
	const String& p_from, int p_from_port, const String& p_to, int p_to_port)
{
	for (const Ref<Connection>& conn : connection_map[p_from]) {
		if (conn->from_node == p_from && conn->from_port == p_from_port && conn->to_node == p_to &&
			conn->to_port == p_to_port) {
			return true;
		}
	}

	return false;
}

const Vector<Ref<GraphEdit::Connection>>& GraphEdit::get_connections() const { return connections; }

int GraphEdit::get_connection_count(const String& p_node, int p_port)
{
	int count = 0;
	for (const Ref<Connection>& conn : connections) {
		if ((conn->from_node == p_node && conn->from_port == p_port) ||
			(conn->to_node == p_node && conn->to_port == p_port)) {
			count += 1;
		}
	}
	return count;
}

Vector2 GraphEdit::get_scroll_offset() const { return scroll_offset; }

void GraphEdit::_graph_element_visibility_changed(GraphNode* p_graph_element)
{
	if (p_graph_element->is_selected() && !p_graph_element->is_visible()) {
		p_graph_element->set_selected(false);
	}
}

void GraphEdit::_update_theme_item_cache()
{
	Control::_update_theme_item_cache();

	tc_base_scale = get_theme_default_base_scale();
}

bool GraphEdit::is_in_input_hotzone(GraphNode* p_graph_node, int p_port_idx,
	const Vector2& p_mouse_pos, const Vector2i& p_port_size)
{
	Vector2 pos =
		p_graph_node->get_input_port_position(p_port_idx) * zoom + p_graph_node->get_position();
	return is_in_port_hotzone(pos / zoom, p_mouse_pos, p_port_size, true);
}

bool GraphEdit::is_in_output_hotzone(GraphNode* p_graph_node, int p_port_idx,
	const Vector2& p_mouse_pos, const Vector2i& p_port_size)
{
	if (p_graph_node->is_resizable()) {
		Ref<Texture2D> resizer = p_graph_node->tc_resizer;
		Rect2 resizer_rect = Rect2(
			p_graph_node->get_position() / zoom + p_graph_node->get_size() - resizer->get_size(),
			resizer->get_size());
		if (resizer_rect.has_point(p_mouse_pos)) {
			return false;
		}
	}
	Vector2 pos =
		p_graph_node->get_output_port_position(p_port_idx) * zoom + p_graph_node->get_position();
	return is_in_port_hotzone(pos / zoom, p_mouse_pos, p_port_size, false);
}

PackedVector2Array GraphEdit::get_connection_line(const Vector2& p_from, const Vector2& p_to) const
{
	float x_diff = (p_to.x - p_from.x);
	float cp_offset = x_diff * lines_curvature;
	if (x_diff < 0) {
		cp_offset *= -1;
	}

	Curve2D curve;
	curve.add_point(p_from);
	curve.set_point_out(0, Vector2(cp_offset, 0));
	curve.add_point(p_to);
	curve.set_point_in(1, Vector2(-cp_offset, 0));

	if (lines_curvature > 0) {
		return curve.tessellate(MAX_CONNECTION_LINE_CURVE_TESSELATION_STAGES, 2.0);
	}
	else {
		return curve.tessellate(1);
	}
}

Ref<GraphEdit::Connection> GraphEdit::get_closest_connection_at_point(
	const Vector2& p_point, float p_max_distance) const
{
	Vector2 transformed_point = p_point + get_scroll_offset();

	Ref<GraphEdit::Connection> closest_connection;
	float closest_distance = p_max_distance;
	for (const Ref<Connection>& conn : connections) {
		if (conn->cache_aabb.distance_to(transformed_point) > p_max_distance) {
			continue;
		}

		Vector<Vector2> points =
			get_connection_line(conn->cache_from_pos * zoom, conn->cache_to_pos * zoom);
		for (int i = 0; i < points.size() - 1; i++) {
			const real_t distance =
				Geometry2D::get_distance_to_segment(transformed_point, points[i], points[i + 1]);
			if (distance <= lines_thickness * 0.5 + p_max_distance && distance < closest_distance) {
				closest_connection = conn;
				closest_distance = distance;
			}
		}
	}

	return closest_connection;
}

List<Ref<GraphEdit::Connection>> GraphEdit::get_connections_intersecting_with_rect(
	const Rect2& p_rect) const
{
	Rect2 transformed_rect = p_rect;
	transformed_rect.position += get_scroll_offset();

	List<Ref<Connection>> intersecting_connections;
	for (const Ref<Connection>& conn : connections) {
		if (!conn->cache_aabb.intersects(transformed_rect)) {
			continue;
		}

		Vector<Vector2> points =
			get_connection_line(conn->cache_from_pos * zoom, conn->cache_to_pos * zoom);
		for (int i = 0; i < points.size() - 1; i++) {
			if (Geometry2D::segment_intersects_rect(points[i], points[i + 1], transformed_rect)) {
				intersecting_connections.push_back(conn);
				break;
			}
		}
	}
	return intersecting_connections;
}

void GraphEdit::_draw_minimap_connection_line(const Vector2& p_from_graph_position,
	const Vector2& p_to_graph_position, const Color& p_from_color, const Color& p_to_color)
{
	Vector<Vector2> points = get_connection_line(p_from_graph_position, p_to_graph_position);
	ERR_FAIL_COND_MSG(points.size() < 2, "\"_get_connection_line()\" returned an invalid line.");
	// Convert to minimap points.
	for (Vector2& point : points) {
		point = minimap->_convert_from_graph_position(point) + minimap->minimap_offset;
	}

	// Setup polyline colors.
	LocalVector<Color> colors;
	colors.reserve(points.size());
	const Vector2& from = points[0];
	const Vector2& to = points[points.size() - 1];
	float length_inv = 1.0 / (from).distance_to(to);
	for (const Vector2& point : points) {
		float normalized_curve_position = from.distance_to(point) * length_inv;
		colors.push_back(p_from_color.lerp(p_to_color, normalized_curve_position));
	}

	minimap->draw_polyline_colors(points, Vector<Color>(colors), 0.5, lines_antialiased);
}

void GraphEdit::_top_layer_draw()
{
	if (!box_selecting) {
		return;
	}

	top_layer->draw_rect(box_selecting_rect, tc_selection_fill);
	top_layer->draw_rect(box_selecting_rect, tc_selection_stroke, false);
}

void GraphEdit::_draw_grid()
{
	Vector2 offset = get_scroll_offset() / zoom;
	Size2 size = get_size() / zoom;

	Point2i from_pos = (offset / float(snapping_distance)).floor();
	Point2i len = (size / float(snapping_distance)).floor() + Vector2(1, 1);

	switch (grid_pattern) {
	case GRID_PATTERN_LINES: {
		for (int i = from_pos.x; i < from_pos.x + len.x; i++) {
			Color color;

			if (Math::abs(i) % GRID_MINOR_STEPS_PER_MAJOR_LINE == 0) {
				color = tc_grid_major;
			}
			else {
				color = tc_grid_minor;
			}

			float base_offset = i * snapping_distance * zoom - offset.x * zoom;
			draw_line(Vector2(base_offset, 0), Vector2(base_offset, get_size().height), color);
		}

		for (int i = from_pos.y; i < from_pos.y + len.y; i++) {
			Color color;

			if (Math::abs(i) % GRID_MINOR_STEPS_PER_MAJOR_LINE == 0) {
				color = tc_grid_major;
			}
			else {
				color = tc_grid_minor;
			}

			float base_offset = i * snapping_distance * zoom - offset.y * zoom;
			draw_line(Vector2(0, base_offset), Vector2(get_size().width, base_offset), color);
		}
	} break;
	case GRID_PATTERN_DOTS: {
		Color transparent_grid_minor = tc_grid_minor;
		transparent_grid_minor.a *= CLAMP(1.0 * (zoom - 0.4), 0, 1);

		// Minor dots.
		if (transparent_grid_minor.a != 0) {
			for (int i = from_pos.x; i < from_pos.x + len.x; i++) {
				for (int j = from_pos.y; j < from_pos.y + len.y; j++) {
					if (Math::abs(i) % GRID_MINOR_STEPS_PER_MAJOR_DOT == 0 &&
						Math::abs(j) % GRID_MINOR_STEPS_PER_MAJOR_DOT == 0) {
						continue;
					}

					float base_offset_x = i * snapping_distance * zoom - offset.x * zoom;
					float base_offset_y = j * snapping_distance * zoom - offset.y * zoom;

					draw_rect(
						Rect2(base_offset_x - 1, base_offset_y - 1, 3, 3), transparent_grid_minor);
				}
			}
		}

		// Major dots.
		if (tc_grid_major.a != 0) {
			for (int i = from_pos.x - from_pos.x % GRID_MINOR_STEPS_PER_MAJOR_DOT;
				 i < from_pos.x + len.x; i += GRID_MINOR_STEPS_PER_MAJOR_DOT) {
				for (int j = from_pos.y - from_pos.y % GRID_MINOR_STEPS_PER_MAJOR_DOT;
					 j < from_pos.y + len.y; j += GRID_MINOR_STEPS_PER_MAJOR_DOT) {
					float base_offset_x = i * snapping_distance * zoom - offset.x * zoom;
					float base_offset_y = j * snapping_distance * zoom - offset.y * zoom;

					draw_rect(
						Rect2(base_offset_x - 1, base_offset_y - 1, 3, 3), tc_grid_major);
				}
			}
		}

	} break;
	}
}

void GraphEdit::_zoom_callback(float p_zoom_factor, Vector2 p_origin, const InputEvent& p_event)
{
	// We need to invalidate all connections since we don't know whether
	// the user is zooming/panning at the same time.
	_invalidate_connection_line_cache();

	set_zoom_custom(zoom * p_zoom_factor, p_origin);
}

void GraphEdit::set_panning_scheme(PanningScheme p_scheme)
{
	panning_scheme = p_scheme;
}

GraphEdit::PanningScheme GraphEdit::get_panning_scheme() const { return panning_scheme; }

void GraphEdit::set_zoom(float p_zoom) { set_zoom_custom(p_zoom, get_size() / 2); }

float GraphEdit::get_zoom() const { return zoom; }

void GraphEdit::set_zoom_step(float p_zoom_step)
{
	p_zoom_step = std::abs(p_zoom_step);
	ERR_FAIL_COND(!std::isfinite(p_zoom_step));
	if (zoom_step == p_zoom_step) {
		return;
	}

	zoom_step = p_zoom_step;
}

float GraphEdit::get_zoom_step() const { return zoom_step; }

void GraphEdit::set_zoom_min(float p_zoom_min)
{
	ERR_FAIL_COND_MSG(
		p_zoom_min > zoom_max, "Cannot set min zoom level greater than max zoom level.");

	if (zoom_min == p_zoom_min) {
		return;
	}

	zoom_min = p_zoom_min;
	set_zoom(zoom);
}

float GraphEdit::get_zoom_min() const { return zoom_min; }

void GraphEdit::set_zoom_max(float p_zoom_max)
{
	ERR_FAIL_COND_MSG(
		p_zoom_max < zoom_min, "Cannot set max zoom level lesser than min zoom level.");

	if (zoom_max == p_zoom_max) {
		return;
	}

	zoom_max = p_zoom_max;
	set_zoom(zoom);
}

float GraphEdit::get_zoom_max() const { return zoom_max; }

void GraphEdit::set_right_disconnects(bool p_enable) { right_disconnects = p_enable; }

bool GraphEdit::is_right_disconnects_enabled() const { return right_disconnects; }

void GraphEdit::add_valid_right_disconnect_type(int p_type)
{
	valid_right_disconnect_types.insert(p_type);
}

void GraphEdit::remove_valid_right_disconnect_type(int p_type)
{
	valid_right_disconnect_types.erase(p_type);
}

void GraphEdit::add_valid_left_disconnect_type(int p_type)
{
	valid_left_disconnect_types.insert(p_type);
}

void GraphEdit::remove_valid_left_disconnect_type(int p_type)
{
	valid_left_disconnect_types.erase(p_type);
}

void GraphEdit::_zoom_minus() { set_zoom(zoom / zoom_step); }

void GraphEdit::_zoom_reset() { set_zoom(1); }

void GraphEdit::_zoom_plus() { set_zoom(zoom * zoom_step); }

void GraphEdit::_update_zoom_label()
{
	int zoom_percent = static_cast<int>(Math::round(zoom * 100));
	String zoom_text = itos(zoom_percent) + "%";
	zoom_label->set_text(zoom_text);
}

void GraphEdit::_invalidate_connection_line_cache()
{
	for (Ref<Connection>& conn : connections) {
		conn->cache_dirty = true;
	}
}

float GraphEdit::_get_shader_line_width() { return lines_thickness * tc_base_scale + 4.0; }

void GraphEdit::add_valid_connection_type(int p_type, int p_with_type)
{
	valid_connection_types.insert(_conn_type_key(p_type, p_with_type));
}

void GraphEdit::remove_valid_connection_type(int p_type, int p_with_type)
{
	valid_connection_types.erase(_conn_type_key(p_type, p_with_type));
}

bool GraphEdit::is_valid_connection_type(int p_type, int p_with_type) const
{
	return valid_connection_types.has(_conn_type_key(p_type, p_with_type));
}

bool GraphEdit::is_snapping_enabled() const { return snapping_enabled; }

int GraphEdit::get_snapping_distance() const { return snapping_distance; }

bool GraphEdit::is_showing_grid() const { return show_grid; }

GraphEdit::GridPattern GraphEdit::get_grid_pattern() const { return grid_pattern; }

void GraphEdit::_snapping_toggled() { snapping_enabled = toggle_snapping_button->is_pressed(); }

Vector2 GraphEdit::get_minimap_size() const { return minimap->get_size(); }

float GraphEdit::get_minimap_opacity() const
{
	Color minimap_modulate = minimap->get_modulate();
	return minimap_modulate.a;
}

bool GraphEdit::is_minimap_enabled() const { return minimap_button->is_pressed(); }

bool GraphEdit::is_showing_menu() const { return show_menu; }

bool GraphEdit::is_showing_zoom_label() const { return show_zoom_label; }

bool GraphEdit::is_showing_zoom_buttons() const { return show_zoom_buttons; }

bool GraphEdit::is_showing_grid_buttons() const { return show_grid_buttons; }

bool GraphEdit::is_showing_minimap_button() const { return show_minimap_button; }

bool GraphEdit::is_showing_arrange_button() const { return show_arrange_button; }

float GraphEdit::get_connection_lines_curvature() const { return lines_curvature; }

float GraphEdit::get_connection_lines_thickness() const { return lines_thickness; }

bool GraphEdit::is_connection_lines_antialiased() const { return lines_antialiased; }

Control* GraphEdit::get_menu_hbox() { return menu_hbox; }

void GraphEdit::set_warped_panning(bool p_warped)
{
	warped_panning = p_warped;

	update_warped_panning();
}

void GraphEdit::update_warped_panning() {}

void GraphEdit::arrange_nodes() {}

bool GraphEdit::is_node_hover_valid(
	const String& p_from, int p_from_port, const String& p_to, int p_to_port)
{
	return true;
}

void GraphEdit::set_zoom_custom(float p_zoom, const Vector2& p_center) {}

bool GraphEdit::is_in_port_hotzone(Vector2 const&, Vector2 const&, Vector2i const&, bool) { return true; }

void GraphEdit::set_scroll_offset(Vector2 const&) {}

bool GraphEdit::_filter_input(Vector2 const&) { return false; }

Error GraphEdit::connect_node(String const&, int, String const&, int, bool) { return OK; }

void GraphEdit::add_child_notify(Node* p_child) {}

void GraphEdit::remove_child_notify(Node* p_child) {}

GraphNode* GraphEdit::get_element_frame(const String& p_attached_graph_element)
{
	if (!linked_parent_map.has(p_attached_graph_element)) {
		return nullptr;
	}
	Node* parent = get_node_or_null(NodePath(linked_parent_map[p_attached_graph_element]));
	GraphNode* frame = node_as_graph_node(parent);
	return (frame && frame->is_frame()) ? frame : nullptr;
}

Vector<String> GraphEdit::get_attached_nodes_of_frame(const String& p_graph_frame) const
{
	Vector<String> attached_nodes;
	if (!frame_attached_nodes.has(p_graph_frame)) {
		return attached_nodes;
	}
	for (const String& elem : frame_attached_nodes[p_graph_frame]) {
		attached_nodes.push_back(elem);
	}
	return attached_nodes;
}


// ---------------------------------------------------------------------------
// GraphNode
// ---------------------------------------------------------------------------

void GraphNode::set_mode(Mode p_mode)
{
	if (mode == p_mode) {
		return;
	}
	mode = p_mode;

	if (mode == MODE_ELEMENT) {
		if (titlebar_hbox) {
			remove_child(titlebar_hbox);
			memdelete(titlebar_hbox);
			titlebar_hbox = nullptr;
			title_label = nullptr;
		}
		set_focus_mode(FOCUS_NONE);
	}
	else {
		if (!titlebar_hbox) {
			titlebar_hbox = Control::create_hbox();
			titlebar_hbox->set_h_size_flags(SIZE_EXPAND_FILL);
			titlebar_hbox->set_use_parent_material(true);
			add_child(titlebar_hbox, false, INTERNAL_MODE_FRONT);

			title_label = memnew(Label);
			title_label->set_h_size_flags(SIZE_EXPAND_FILL);
			titlebar_hbox->add_child(title_label);
		}
		if (title_label) {
			title_label->set_theme_type_variation(
				mode == MODE_FRAME ? "GraphFrameTitleLabel" : "GraphNodeTitleLabel");
			title_label->set_horizontal_alignment(
				mode == MODE_FRAME ? HORIZONTAL_ALIGNMENT_CENTER : HORIZONTAL_ALIGNMENT_LEFT);
			title_label->set_use_parent_material(mode == MODE_FRAME);
			title_label->set_text(title);
		}
		set_focus_mode(mode == MODE_NODE ? FOCUS_ACCESSIBILITY : FOCUS_NONE);
	}
	queue_redraw();
}

#ifdef TOOLS_ENABLED
void GraphNode::_edit_set_position(const Point2& p_position) {}
#endif

void GraphNode::set_position_offset(const Vector2& p_offset)
{
	if (position_offset == p_offset) {
		return;
	}
	position_offset = p_offset;
	queue_redraw();
}

void GraphNode::set_selected(bool p_selected)
{
	if (!is_selectable() && p_selected) {
		return;
	}
	if (selected == p_selected) {
		return;
	}
	selected = p_selected;
	queue_redraw();
}

void GraphNode::set_drag(bool p_drag)
{
	if (p_drag) {
		drag_from = get_position_offset();
	}
}

void GraphNode::set_resizable(bool p_enable)
{
	if (resizable == p_enable) {
		return;
	}
	resizable = p_enable;
	queue_redraw();
}

void GraphNode::set_selectable(bool p_selectable)
{
	if (!p_selectable) {
		set_selected(false);
	}
	selectable = p_selectable;
}

void GraphNode::set_title(const String& p_title)
{
	if (title == p_title) {
		return;
	}
	title = p_title;
	if (title_label) {
		title_label->set_text(title);
	}
	update_minimum_size();
}

Size2 GraphNode::get_titlebar_size() const
{
	if (!titlebar_hbox) {
		return Size2();
	}
	Size2 min_size = titlebar_hbox->get_bound_minimum_size();
	if (tc_titlebar.is_valid()) {
		min_size += tc_titlebar->get_minimum_size();
	}
	return min_size;
}

void GraphNode::set_autoshrink_enabled(bool p_enable)
{
	if (autoshrink_enabled == p_enable) {
		return;
	}
	autoshrink_enabled = p_enable;
	update_minimum_size();
	queue_redraw();
}

void GraphNode::set_autoshrink_margin(const int& p_margin)
{
	if (autoshrink_margin == p_margin) {
		return;
	}
	autoshrink_margin = p_margin;
	update_minimum_size();
	queue_redraw();
}

void GraphNode::set_tint_color_enabled(bool p_enable)
{
	if (tint_color_enabled == p_enable) {
		return;
	}
	tint_color_enabled = p_enable;
	queue_redraw();
}

void GraphNode::set_tint_color(const Color& p_tint_color)
{
	if (tint_color == p_tint_color) {
		return;
	}
	tint_color = p_tint_color;
	queue_redraw();
}

void GraphNode::_notification(int p_what)
{
	switch (p_what) {
	case NOTIFICATION_SORT_CHILDREN: {
		_resort();
	} break;

	case NOTIFICATION_DRAW: {
		if (mode == MODE_FRAME) {
			if (tc_panel.is_null() || tc_titlebar.is_null() || !titlebar_hbox) {
				break;
			}
			// Used for layout calculations.
			Ref<StyleBox> sb_panel = tc_panel;
			Ref<StyleBox> sb_titlebar = tc_titlebar;

			// Used for drawing.
			Ref<StyleBox> sb_to_draw_panel =
				(selected && tc_panel_selected.is_valid()) ? tc_panel_selected
																	: sb_panel;
			Ref<StyleBox> sb_to_draw_titlebar =
				(selected && tc_titlebar_selected.is_valid())
					? tc_titlebar_selected
					: sb_titlebar;

			Rect2 titlebar_rect(
				Point2(), titlebar_hbox->get_bound_minimum_size() + sb_titlebar->get_minimum_size());
			Size2 body_size = get_size();
			titlebar_rect.size.width = body_size.width;
			body_size.y -= titlebar_rect.size.height;
			Rect2 body_rect(Point2(0, titlebar_rect.size.height), body_size);

			// Draw body stylebox.
			draw_style_box(sb_to_draw_panel.ptr(), body_rect);

			// Draw title bar stylebox above.
			draw_style_box(sb_to_draw_titlebar.ptr(), titlebar_rect);

			// Only draw the resize handle if the frame is not auto-resizing.
			if (resizable && !autoshrink_enabled && tc_resizer.is_valid()) {
				Ref<Texture2D> resizer = tc_resizer;
				draw_texture(
					resizer.ptr(), get_size() - resizer->get_size(), tc_resizer_color);
			}
		}
	} break;
	}
}

void GraphNode::draw_port(int p_slot_index, Point2i p_pos, bool p_left, const Color& p_color)
{
	if (mode != MODE_NODE) {
		return;
	}
	Slot slot = slot_table.has(p_slot_index) ? slot_table[p_slot_index] : make_slot();
	Ref<Texture2D> port_icon = p_left ? tuple_get<3>(slot) : tuple_get<7>(slot);

	if (port_icon.is_null()) {
		port_icon = tc_port;
	}
	if (port_icon.is_null()) {
		return;
	}

	Point2 icon_offset = -port_icon->get_size() * 0.5;
	port_icon->draw(get_canvas_item(), p_pos + icon_offset, p_color);
}

void GraphNode::set_slot(int p_slot_index, bool p_enable_left, int p_type_left,
	const Color& p_color_left, bool p_enable_right, int p_type_right, const Color& p_color_right,
	const Ref<Texture2D>& p_custom_left, const Ref<Texture2D>& p_custom_right, bool p_draw_stylebox)
{
	ERR_FAIL_COND_MSG(
		p_slot_index < 0, vformat("Cannot set slot with index (%d) lesser than zero.", p_slot_index));

	if (!p_enable_left && p_type_left == 0 && p_color_left == Color(1, 1, 1, 1) &&
		!p_enable_right && p_type_right == 0 && p_color_right == Color(1, 1, 1, 1) &&
		p_custom_left.is_null() && p_custom_right.is_null()) {
		slot_table.erase(p_slot_index);
		return;
	}

	Slot s = make_slot();
	tuple_get<0>(s) = p_enable_left;
	tuple_get<1>(s) = p_type_left;
	tuple_get<2>(s) = p_color_left;
	tuple_get<3>(s) = p_custom_left;
	tuple_get<4>(s) = p_enable_right;
	tuple_get<5>(s) = p_type_right;
	tuple_get<6>(s) = p_color_right;
	tuple_get<7>(s) = p_custom_right;
	tuple_get<8>(s) = p_draw_stylebox;
	slot_table[p_slot_index] = s;
	port_pos_dirty = true;
	queue_redraw();
}

void GraphNode::clear_slot(int p_slot_index)
{
	slot_table.erase(p_slot_index);
	port_pos_dirty = true;
	queue_redraw();
}

void GraphNode::clear_all_slots()
{
	slot_table.clear();
	port_pos_dirty = true;
	queue_redraw();
}

bool GraphNode::is_slot_enabled_left(int p_slot_index) const
{
	if (!slot_table.has(p_slot_index)) {
		return false;
	}
	return tuple_get<0>(slot_table[p_slot_index]);
}

void GraphNode::set_slot_enabled_left(int p_slot_index, bool p_enable)
{
	ERR_FAIL_COND_MSG(
		p_slot_index < 0, vformat("Cannot set enable_left for the slot (%d).", p_slot_index));
	if (!slot_table.has(p_slot_index)) { slot_table[p_slot_index] = make_slot(); }
	tuple_get<0>(slot_table[p_slot_index]) = p_enable;
	port_pos_dirty = true;
	queue_redraw();
}

void GraphNode::set_slot_type_left(int p_slot_index, int p_type)
{
	ERR_FAIL_COND(!slot_table.has(p_slot_index));
	tuple_get<1>(slot_table[p_slot_index]) = p_type;
	port_pos_dirty = true;
	queue_redraw();
}

int GraphNode::get_slot_type_left(int p_slot_index) const
{
	if (!slot_table.has(p_slot_index)) {
		return 0;
	}
	return tuple_get<1>(slot_table[p_slot_index]);
}

void GraphNode::set_slot_color_left(int p_slot_index, const Color& p_color)
{
	ERR_FAIL_COND(!slot_table.has(p_slot_index));
	tuple_get<2>(slot_table[p_slot_index]) = p_color;
	port_pos_dirty = true;
	queue_redraw();
}

Color GraphNode::get_slot_color_left(int p_slot_index) const
{
	if (!slot_table.has(p_slot_index)) {
		return Color(1, 1, 1, 1);
	}
	return tuple_get<2>(slot_table[p_slot_index]);
}

void GraphNode::set_slot_custom_icon_left(int p_slot_index, const Ref<Texture2D>& p_custom_icon)
{
	ERR_FAIL_COND(!slot_table.has(p_slot_index));
	tuple_get<3>(slot_table[p_slot_index]) = p_custom_icon;
	port_pos_dirty = true;
	queue_redraw();
}

Ref<Texture2D> GraphNode::get_slot_custom_icon_left(int p_slot_index) const
{
	if (!slot_table.has(p_slot_index)) {
		return Ref<Texture2D>();
	}
	return tuple_get<3>(slot_table[p_slot_index]);
}

bool GraphNode::is_slot_enabled_right(int p_slot_index) const
{
	if (!slot_table.has(p_slot_index)) {
		return false;
	}
	return tuple_get<4>(slot_table[p_slot_index]);
}

void GraphNode::set_slot_enabled_right(int p_slot_index, bool p_enable)
{
	ERR_FAIL_COND_MSG(
		p_slot_index < 0, vformat("Cannot set enable_right for the slot (%d).", p_slot_index));
	if (!slot_table.has(p_slot_index)) { slot_table[p_slot_index] = make_slot(); }
	tuple_get<4>(slot_table[p_slot_index]) = p_enable;
	port_pos_dirty = true;
	queue_redraw();
}

void GraphNode::set_slot_type_right(int p_slot_index, int p_type)
{
	ERR_FAIL_COND(!slot_table.has(p_slot_index));
	tuple_get<5>(slot_table[p_slot_index]) = p_type;
	port_pos_dirty = true;
	queue_redraw();
}

int GraphNode::get_slot_type_right(int p_slot_index) const
{
	if (!slot_table.has(p_slot_index)) {
		return 0;
	}
	return tuple_get<5>(slot_table[p_slot_index]);
}

void GraphNode::set_slot_color_right(int p_slot_index, const Color& p_color)
{
	ERR_FAIL_COND(!slot_table.has(p_slot_index));
	tuple_get<6>(slot_table[p_slot_index]) = p_color;
	port_pos_dirty = true;
	queue_redraw();
}

Color GraphNode::get_slot_color_right(int p_slot_index) const
{
	if (!slot_table.has(p_slot_index)) {
		return Color(1, 1, 1, 1);
	}
	return tuple_get<6>(slot_table[p_slot_index]);
}

void GraphNode::set_slot_custom_icon_right(int p_slot_index, const Ref<Texture2D>& p_custom_icon)
{
	ERR_FAIL_COND(!slot_table.has(p_slot_index));
	tuple_get<7>(slot_table[p_slot_index]) = p_custom_icon;
	port_pos_dirty = true;
	queue_redraw();
}

Ref<Texture2D> GraphNode::get_slot_custom_icon_right(int p_slot_index) const
{
	if (!slot_table.has(p_slot_index)) {
		return Ref<Texture2D>();
	}
	return tuple_get<7>(slot_table[p_slot_index]);
}

bool GraphNode::is_slot_draw_stylebox(int p_slot_index) const
{
	if (!slot_table.has(p_slot_index)) {
		return false;
	}
	return tuple_get<8>(slot_table[p_slot_index]);
}

void GraphNode::set_slot_draw_stylebox(int p_slot_index, bool p_enable)
{
	ERR_FAIL_COND(!slot_table.has(p_slot_index));
	tuple_get<8>(slot_table[p_slot_index]) = p_enable;
	queue_redraw();
}

void GraphNode::set_ignore_invalid_connection_type(bool p_ignore)
{
	ignore_invalid_connection_type = p_ignore;
}

bool GraphNode::is_ignoring_valid_connection_type() const { return ignore_invalid_connection_type; }

bool GraphNode::has_point(const Point2& p_point) const
{
	if (mode == MODE_FRAME) {
		if (tc_resizer.is_valid()) {
			Ref<Texture2D> resizer = tc_resizer;
			if (Rect2(get_size() - resizer->get_size(), resizer->get_size()).has_point(p_point)) {
				return true;
			}
		}

		// For grabbing on the titlebar.
		int titlebar_height = get_titlebar_size().height;
		if (Rect2(0, 0, get_size().width, titlebar_height).has_point(p_point)) {
			return true;
		}

		// Allow grabbing on all sides of the frame.
		Rect2 frame_rect = Rect2(0, 0, get_size().width, get_size().height);
		Rect2 no_drag_rect = frame_rect.grow(-drag_margin);

		if (frame_rect.has_point(p_point) && !no_drag_rect.has_point(p_point)) {
			return true;
		}

		return false;
	}

	return Control::has_point(p_point);
}

Size2 GraphNode::get_minimum_size() const { return _get_minimum_size(false); }

Size2 GraphNode::get_desired_size() const { return _get_minimum_size(true); }

int GraphNode::get_input_port_count()
{
	if (mode != MODE_NODE) {
		return 0;
	}
	if (port_pos_dirty) {
		_port_pos_update();
	}

	return 0;
}

int GraphNode::get_output_port_count()
{
	if (mode != MODE_NODE) {
		return 0;
	}
	if (port_pos_dirty) {
		_port_pos_update();
	}
	return 0;
}

Vector2 GraphNode::get_input_port_position(int p_port_idx)
{
	if (mode != MODE_NODE) {
		return Vector2();
	}
	if (port_pos_dirty) {
		_port_pos_update();
	}
	ERR_FAIL_INDEX_V(p_port_idx, 0, Vector2());
	return Vector2();
}

int GraphNode::get_input_port_type(int p_port_idx)
{
	if (mode != MODE_NODE) {
		return 0;
	}
	if (port_pos_dirty) {
		_port_pos_update();
	}
	ERR_FAIL_INDEX_V(p_port_idx, 0, 0);
	return 0;
}

Color GraphNode::get_input_port_color(int p_port_idx)
{
	if (mode != MODE_NODE) {
		return Color();
	}
	if (port_pos_dirty) {
		_port_pos_update();
	}
	ERR_FAIL_INDEX_V(p_port_idx, 0, Color());
	return Color();
}

int GraphNode::get_input_port_slot(int p_port_idx)
{
	if (mode != MODE_NODE) {
		return -1;
	}
	if (port_pos_dirty) {
		_port_pos_update();
	}
	ERR_FAIL_INDEX_V(p_port_idx, 0, -1);
	return -1;
}

Vector2 GraphNode::get_output_port_position(int p_port_idx)
{
	if (mode != MODE_NODE) {
		return Vector2();
	}
	if (port_pos_dirty) {
		_port_pos_update();
	}
	ERR_FAIL_INDEX_V(p_port_idx, 0, Vector2());
	return Vector2();
}

int GraphNode::get_output_port_type(int p_port_idx)
{
	if (mode != MODE_NODE) {
		return 0;
	}
	if (port_pos_dirty) {
		_port_pos_update();
	}
	ERR_FAIL_INDEX_V(p_port_idx, 0, 0);
	return 0;
}

Color GraphNode::get_output_port_color(int p_port_idx)
{
	if (mode != MODE_NODE) {
		return Color();
	}
	if (port_pos_dirty) {
		_port_pos_update();
	}
	ERR_FAIL_INDEX_V(p_port_idx, 0, Color());
	return Color();
}

int GraphNode::get_output_port_slot(int p_port_idx)
{
	if (mode != MODE_NODE) {
		return -1;
	}
	if (port_pos_dirty) {
		_port_pos_update();
	}
	ERR_FAIL_INDEX_V(p_port_idx, 0, -1);
	return -1;
}

Control::CursorShape GraphNode::get_cursor_shape(const Point2& p_pos) const
{
	const bool can_resize = (mode == MODE_FRAME) ? (resizable && !autoshrink_enabled) : resizable;
	if (can_resize && tc_resizer.is_valid()) {
		if (resizing || (p_pos.x > get_size().x - tc_resizer->get_width() &&
							p_pos.y > get_size().y - tc_resizer->get_height())) {
			return CURSOR_FDIAGSIZE;
		}
	}

	return Control::get_cursor_shape(p_pos);
}

Vector<int> GraphNode::get_allowed_size_flags_horizontal() const
{
	Vector<int> flags;
	flags.append(SIZE_FILL);
	flags.append(SIZE_SHRINK_BEGIN);
	flags.append(SIZE_SHRINK_CENTER);
	flags.append(SIZE_SHRINK_END);
	return flags;
}

Vector<int> GraphNode::get_allowed_size_flags_vertical() const
{
	Vector<int> flags;
	flags.append(SIZE_FILL);
	flags.append(SIZE_EXPAND);
	flags.append(SIZE_SHRINK_BEGIN);
	flags.append(SIZE_SHRINK_CENTER);
	flags.append(SIZE_SHRINK_END);
	return flags;
}

void GraphNode::set_slots_focus_mode(Control::FocusMode p_focus_mode)
{
	slots_focus_mode = p_focus_mode;
}

Control::FocusMode GraphNode::get_slots_focus_mode() const { return slots_focus_mode; }

GraphNode::GraphNode(Mode p_mode) : mode(p_mode)
{
	node_type_flags |= NODE_FLAG_GRAPH_NODE;
	if (mode != MODE_ELEMENT) {
		titlebar_hbox = Control::create_hbox();
		titlebar_hbox->set_h_size_flags(SIZE_EXPAND_FILL);
		titlebar_hbox->set_use_parent_material(true);
		add_child(titlebar_hbox, false, INTERNAL_MODE_FRONT);

		title_label = memnew(Label);
		title_label->set_theme_type_variation(
			mode == MODE_FRAME ? "GraphFrameTitleLabel" : "GraphNodeTitleLabel");
		title_label->set_h_size_flags(SIZE_EXPAND_FILL);
		if (mode == MODE_FRAME) {
			title_label->set_horizontal_alignment(HORIZONTAL_ALIGNMENT_CENTER);
			title_label->set_use_parent_material(true);
		}
		titlebar_hbox->add_child(title_label);
	}

	set_mouse_filter(MOUSE_FILTER_STOP);
	if (mode == MODE_NODE) {
		set_focus_mode(FOCUS_ACCESSIBILITY);
	}
}

void GraphNode::_port_pos_update()
{
	port_pos_dirty = false;
}

Size2 GraphNode::_get_minimum_size(bool) const { return Size2(); }

String GraphNode::get_accessibility_container_name(const Node* p_child) const { return String(); }

String GraphNode::_get_accessibility_name() const { return String(); }

void GraphNode::_resort()
{
	if (mode == MODE_FRAME && titlebar_hbox && tc_titlebar.is_valid()) {
		Ref<StyleBox> sb_titlebar = tc_titlebar;
		Size2 titlebar_size = Size2(get_size().width, titlebar_hbox->get_size().height);
		titlebar_size -= sb_titlebar->get_minimum_size();
		Rect2 titlebar_rect = Rect2(sb_titlebar->get_offset(), titlebar_size);
		fit_child_in_rect(titlebar_hbox, titlebar_rect);
	}
}


#ifdef TOOLS_ENABLED
#endif

// ---------------------------------------------------------------------------
// Label
// ---------------------------------------------------------------------------

inline void draw_glyph(
	const Glyph& p_gl, const RID& p_canvas, const Color& p_font_color, const Vector2& p_ofs)
{
	if (p_gl.font_rid != RID()) {
		TS->font_draw_glyph(p_gl.font_rid, p_canvas, p_gl.font_size,
			p_ofs + Vector2(p_gl.x_off, p_gl.y_off), p_gl.index, p_font_color);
	}
	else if (((p_gl.flags & TextServer::GRAPHEME_IS_VIRTUAL) !=
				   TextServer::GRAPHEME_IS_VIRTUAL) &&
			   ((p_gl.flags & TextServer::GRAPHEME_IS_EMBEDDED_OBJECT) !=
				   TextServer::GRAPHEME_IS_EMBEDDED_OBJECT)) {
		TS->draw_hex_code_box(p_canvas, p_gl.font_size, p_ofs + Vector2(p_gl.x_off, p_gl.y_off),
			p_gl.index, p_font_color);
	}
}

inline void draw_glyph_shadow(const Glyph& p_gl, const RID& p_canvas,
	const Color& p_font_shadow_color, const Vector2& p_ofs, const Vector2& shadow_ofs)
{
	if (p_gl.font_rid != RID()) {
		TS->font_draw_glyph(p_gl.font_rid, p_canvas, p_gl.font_size,
			p_ofs + Vector2(p_gl.x_off, p_gl.y_off) + shadow_ofs, p_gl.index, p_font_shadow_color);
	}
}

inline void draw_glyph_shadow_outline(const Glyph& p_gl, const RID& p_canvas,
	const Color& p_font_shadow_color, const Vector2& p_ofs, int p_shadow_outline_size,
	const Vector2& shadow_ofs)
{
	if (p_gl.font_rid != RID()) {
		TS->font_draw_glyph_outline(p_gl.font_rid, p_canvas, p_gl.font_size, p_shadow_outline_size,
			p_ofs + Vector2(p_gl.x_off, p_gl.y_off) + shadow_ofs, p_gl.index, p_font_shadow_color);
	}
}

inline void draw_glyph_outline(const Glyph& p_gl, const RID& p_canvas,
	const Color& p_font_outline_color, const Vector2& p_ofs, int p_outline_size)
{
	if (p_gl.font_rid != RID()) {
		if (p_font_outline_color.a != 0.0 && p_outline_size > 0) {
			TS->font_draw_glyph_outline(p_gl.font_rid, p_canvas, p_gl.font_size, p_outline_size,
				p_ofs + Vector2(p_gl.x_off, p_gl.y_off), p_gl.index, p_font_outline_color);
		}
	}
}

TextServer::AutowrapMode Label::get_autowrap_mode() const { return autowrap_mode; }

uint32_t Label::get_autowrap_trim_flags() const { return autowrap_flags_trim; }

uint32_t Label::get_justification_flags() const { return jst_flags; }

bool Label::is_uppercase() const { return uppercase; }

int Label::get_line_height(int p_line) const
{
	Ref<Font> font = (settings.is_valid() && settings->get_font().is_valid()) ? settings->get_font()
																			  : tc_font;
	int font_size = settings.is_valid() ? settings->get_font_size() : tc_font_size;
	int font_h = font->get_height(font_size);
	if (p_line >= 0 && p_line < total_line_count) {
		RID rid = get_line_rid(p_line);
		double asc = TS->shaped_text_get_ascent(rid);
		double dsc = TS->shaped_text_get_descent(rid);
		if (asc + dsc < font_h) {
			double diff = font_h - (asc + dsc);
			asc += diff / 2;
			dsc += diff - (diff / 2);
		}
		return asc + dsc;
	}
	else if (total_line_count > 0) {
		int h = font_h;
		for (const Paragraph& para : paragraphs) {
			for (const RID& line_rid : para.second.second.second) {
				h = MAX(h, TS->shaped_text_get_size(line_rid).y);
			}
		}
		return h;
	}
	else {
		return font->get_height(font_size);
	}
}

void Label::_update_visible() const
{
	int line_spacing =
		settings.is_valid() ? settings->get_line_spacing() : tc_line_spacing;
	int paragraph_spacing =
		settings.is_valid() ? settings->get_paragraph_spacing() : tc_paragraph_spacing;
	Ref<StyleBox> style = tc_normal_style;
	Ref<Font> font = (settings.is_valid() && settings->get_font().is_valid()) ? settings->get_font()
																			  : tc_font;
	int font_size = settings.is_valid() ? settings->get_font_size() : tc_font_size;
	int font_h = font->get_height(font_size);
	int lines_visible = total_line_count;

	if (max_lines_visible >= 0 && lines_visible > max_lines_visible) {
		lines_visible = max_lines_visible;
	}

	minsize.height = 0;
	int last_line = MIN(total_line_count, lines_visible + lines_skipped);

	int line_index = 0;
	for (const Paragraph& para : paragraphs) {
		if (line_index + para.second.second.second.size() <= lines_skipped) {
			line_index += para.second.second.second.size();
		}
		else {
			int start = (line_index < lines_skipped) ? lines_skipped - line_index : 0;
			int end = (line_index + para.second.second.second.size() < last_line) ? para.second.second.second.size()
																	   : last_line - line_index;
			if (end <= 0) {
				break;
			}
			for (int i = start; i < end; i++) {
				double asc = TS->shaped_text_get_ascent(para.second.second.second[i]);
				double dsc = TS->shaped_text_get_descent(para.second.second.second[i]);
				if (asc + dsc < font_h) {
					double diff = font_h - (asc + dsc);
					asc += diff / 2;
					dsc += diff - (diff / 2);
				}
				minsize.height += asc + dsc + line_spacing;
			}
			minsize.height += paragraph_spacing;
			line_index += para.second.second.second.size();
		}
	}

	if (minsize.height > 0) {
		minsize.height -= (line_spacing + paragraph_spacing);
	}
}

void Label::_ensure_shaped() const
{
	if (dirty || font_dirty || text_dirty) {
		_shape();
	}
	else {
		for (const Paragraph& para : paragraphs) {
			if (para.first.first.first || para.first.first.second) {
				_shape();
				return;
			}
		}
	}
}

RID Label::get_line_rid(int p_line) const
{
	if (p_line < 0 || p_line >= total_line_count) {
		return RID();
	}

	int line_index = 0;
	for (const Paragraph& para : paragraphs) {
		if (line_index + para.second.second.second.size() <= p_line) {
			line_index += para.second.second.second.size();
		}
		else {
			return para.second.second.second[p_line - line_index];
		}
	}

	return RID();
}

Rect2 Label::get_line_rect(int p_line) const
{
	if (p_line < 0 || p_line >= total_line_count) {
		return Rect2();
	}

	int line_index = 0;
	for (int p = 0; p < paragraphs.size(); p++) {
		const Paragraph& para = paragraphs[p];
		if (line_index + para.second.second.second.size() <= p_line) {
			line_index += para.second.second.second.size();
		}
		else {
			return _get_line_rect(p, p_line - line_index);
		}
	}

	return Rect2();
}

Rect2 Label::_get_line_rect(int p_para, int p_line) const
{
	// Returns a rect providing the line's horizontal offset and total size. To determine the
	// vertical offset, use r_offset and r_line_spacing from get_layout_data.
	bool rtl = TS->shaped_text_get_inferred_direction(paragraphs[p_para].second.second.first) ==
			   TextServer::DIRECTION_RTL;
	bool rtl_layout = is_layout_rtl();
	Ref<StyleBox> style = tc_normal_style;
	Ref<Font> font = (settings.is_valid() && settings->get_font().is_valid()) ? settings->get_font()
																			  : tc_font;
	int font_size = settings.is_valid() ? settings->get_font_size() : tc_font_size;
	int font_h = font->get_height(font_size);
	Size2 size = get_size();
	RID rid = paragraphs[p_para].second.second.second[p_line];
	Size2 line_size = TS->shaped_text_get_size(rid);
	double asc = TS->shaped_text_get_ascent(rid);
	double dsc = TS->shaped_text_get_descent(rid);
	if (asc + dsc < font_h) {
		double diff = font_h - (asc + dsc);
		asc += diff / 2;
		dsc += diff - (diff / 2);
	}
	line_size.y = asc + dsc;
	Vector2 offset;
	switch (horizontal_alignment) {
	case HORIZONTAL_ALIGNMENT_FILL:
		if (rtl && autowrap_mode != TextServer::AUTOWRAP_OFF) {
			offset.x = int(size.width - style->get_margin(SIDE_RIGHT) - line_size.width);
		}
		else {
			offset.x = style->get_offset().x;
		}
		break;
	case HORIZONTAL_ALIGNMENT_LEFT: {
		if (rtl_layout) {
			offset.x = int(size.width - style->get_margin(SIDE_RIGHT) - line_size.width);
		}
		else {
			offset.x = style->get_offset().x;
		}
	} break;
	case HORIZONTAL_ALIGNMENT_CENTER: {
		offset.x = int(size.width - line_size.width) / 2;
	} break;
	case HORIZONTAL_ALIGNMENT_RIGHT: {
		if (rtl_layout) {
			offset.x = style->get_offset().x;
		}
		else {
			offset.x = int(size.width - style->get_margin(SIDE_RIGHT) - line_size.width);
		}
	} break;
	}
	return Rect2(offset, line_size);
}

int Label::get_layout_data(Vector2& r_offset, int& r_last_line, int& r_line_spacing) const
{
	// Computes several common parameters involved in laying out and rendering text set to this
	// label. Only vertical margin is considered in r_offset: use get_line_rect to get the
	// horizontal offset for a given line of text.
	Size2 size = get_size();
	Ref<StyleBox> style = tc_normal_style;
	Ref<Font> font = (settings.is_valid() && settings->get_font().is_valid()) ? settings->get_font()
																			  : tc_font;
	int font_size = settings.is_valid() ? settings->get_font_size() : tc_font_size;
	int font_h = font->get_height(font_size);
	int line_spacing =
		settings.is_valid() ? settings->get_line_spacing() : tc_line_spacing;
	int paragraph_spacing =
		settings.is_valid() ? settings->get_paragraph_spacing() : tc_paragraph_spacing;
	float total_h = 0.0;
	int lines_visible = 0;

	// Get number of lines to fit to the height.
	int line_index = 0;
	for (const Paragraph& para : paragraphs) {
		if (line_index + para.second.second.second.size() <= lines_skipped) {
			line_index += para.second.second.second.size();
		}
		else {
			int start = (line_index < lines_skipped) ? lines_skipped - line_index : 0;
			for (int i = start; i < para.second.second.second.size(); i++) {
				double asc = TS->shaped_text_get_ascent(para.second.second.second[i]);
				double dsc = TS->shaped_text_get_descent(para.second.second.second[i]);
				if (asc + dsc < font_h) {
					double diff = font_h - (asc + dsc);
					asc += diff / 2;
					dsc += diff - (diff / 2);
				}
				total_h += asc + dsc + line_spacing;
				if (total_h > Math::ceil(get_size().height - style->get_minimum_size().height +
										 line_spacing)) {
					break;
				}
				lines_visible++;
			}
			total_h += paragraph_spacing;
			line_index += para.second.second.second.size();
		}
	}

	if (max_lines_visible >= 0 && lines_visible > max_lines_visible) {
		lines_visible = max_lines_visible;
	}

	r_last_line = MIN(total_line_count, lines_visible + lines_skipped);

	// Get real total height.
	int total_glyphs = 0;
	total_h = 0;
	line_index = 0;
	for (const Paragraph& para : paragraphs) {
		if (line_index + para.second.second.second.size() <= lines_skipped) {
			line_index += para.second.second.second.size();
		}
		else {
			int start = (line_index < lines_skipped) ? lines_skipped - line_index : 0;
			int end = (line_index + para.second.second.second.size() < r_last_line) ? para.second.second.second.size()
																		 : r_last_line - line_index;
			if (end <= 0) {
				break;
			}
			for (int i = start; i < end; i++) {
				double asc = TS->shaped_text_get_ascent(para.second.second.second[i]);
				double dsc = TS->shaped_text_get_descent(para.second.second.second[i]);
				if (asc + dsc < font_h) {
					double diff = font_h - (asc + dsc);
					asc += diff / 2;
					dsc += diff - (diff / 2);
				}
				total_h += asc + dsc + line_spacing;
				total_glyphs += TS->shaped_text_get_glyph_count(para.second.second.second[i]) +
								TS->shaped_text_get_ellipsis_glyph_count(para.second.second.second[i]);
			}
			total_h += paragraph_spacing;
			line_index += para.second.second.second.size();
		}
	}
	total_h += style->get_margin(SIDE_TOP) + style->get_margin(SIDE_BOTTOM);
	int vbegin = 0, vsep = 0;
	if (lines_visible > 0) {
		switch (vertical_alignment) {
		case VERTICAL_ALIGNMENT_TOP: {
			// Nothing.
		} break;
		case VERTICAL_ALIGNMENT_CENTER: {
			vbegin = (size.y - (total_h - line_spacing - paragraph_spacing)) / 2;
			vsep = 0;
		} break;
		case VERTICAL_ALIGNMENT_BOTTOM: {
			vbegin = size.y - (total_h - line_spacing - paragraph_spacing);
			vsep = 0;
		} break;
		case VERTICAL_ALIGNMENT_FILL: {
			vbegin = 0;
			if (lines_visible > 1) {
				vsep =
					(size.y - (total_h - line_spacing - paragraph_spacing)) / (lines_visible - 1);
			}
			else {
				vsep = 0;
			}
		} break;
		}
	}
	r_offset = {0, style->get_offset().y + vbegin};
	r_line_spacing = line_spacing + vsep;

	return total_glyphs;
}

PackedStringArray Label::get_configuration_warnings() const
{
	PackedStringArray warnings = Control::get_configuration_warnings();

	// FIXME: This is not ideal and the sizing model should be fixed,
	// but for now we have to warn about this impossible to resolve combination.
	// See GH-83546.
	if (is_inside_tree() && SceneTree::get_edited_scene_root() != this) {
		if (autowrap_mode != TextServer::AUTOWRAP_OFF && get_combined_maximum_size().width <= 0 &&
			get_custom_minimum_size().width <= 0) {
			warnings.push_back(RTR("Labels with autowrapping enabled must have a positive custom "
								   "minimum or maximum width configured to work correctly."));
		}
	}

	// Ensure that the font can render all of the required glyphs.
	Ref<Font> font;
	if (settings.is_valid()) {
		font = settings->get_font();
	}
	if (font.is_null()) {
		font = tc_font;
	}

	if (font.is_valid()) {
		_ensure_shaped();

		for (const Paragraph& para : paragraphs) {
			const Glyph* glyph = TS->shaped_text_get_glyphs(para.second.second.first);
			int64_t glyph_count = TS->shaped_text_get_glyph_count(para.second.second.first);
			for (int64_t i = 0; i < glyph_count; i++) {
				if (glyph[i].font_rid == RID() && glyph[i].index != 0) {
					warnings.push_back(RTR("The current font does not support rendering one or "
										   "more characters used in this Label's text."));
					break;
				}
			}
		}
	}

	if (font.is_valid() && font->get_kind() == Font::KIND_FILE && font->is_multichannel_signed_distance_field()) {
		bool has_settings = settings.is_valid();
		int font_size = settings.is_valid() ? settings->get_font_size() : tc_font_size;
		int outline_size =
			has_settings ? settings->get_outline_size() : tc_font_outline_size;
		Vector<LabelSettings::StackedOutlineData> stacked_outline_datas =
			has_settings ? settings->get_stacked_outline_data()
						 : Vector<LabelSettings::StackedOutlineData>();
		Vector<LabelSettings::StackedShadowData> stacked_shadow_datas =
			has_settings ? settings->get_stacked_shadow_data()
						 : Vector<LabelSettings::StackedShadowData>();
		int max_outline_draw_size = outline_size;
		if (stacked_outline_datas.size() != 0) {
			int draw_iterations = stacked_outline_datas.size();
			for (int j = 0; j < draw_iterations; j++) {
				int stacked_outline_size = stacked_outline_datas[j].first;
				if (stacked_outline_size <= 0) {
					continue;
				}
				max_outline_draw_size += stacked_outline_size;
			}
		}
		if (stacked_shadow_datas.size() != 0) {
			int draw_iterations = stacked_shadow_datas.size();
			for (int j = 0; j < draw_iterations; j++) {
				const LabelSettings::StackedShadowData& stacked_shadow_data = stacked_shadow_datas[j];
				if (stacked_shadow_data.second > 0) {
					max_outline_draw_size =
						MAX(max_outline_draw_size, stacked_shadow_data.second);
				}
			}
		}
		float scale = (float)font_size / (float)font->get_msdf_size();
		float ol = (float)max_outline_draw_size / scale / 4.0;
		float pxr = (float)font->get_msdf_pixel_range() / 2.0 - 1.0;
		float r_pxr = (ol + 1.0) * 2.0;

		if (ol > pxr) {
			warnings.push_back(vformat(
				RTR("MSDF font pixel range is too small, some outlines/shadows will not render. "
					"Set MSDF pixel range to be at least %d to render all outlines/shadows."),
				Math::ceil(r_pxr)));
		}
	}

	return warnings;
}

Rect2 Label::get_character_bounds(int p_pos) const
{
	_ensure_shaped();

	int paragraph_spacing =
		settings.is_valid() ? settings->get_paragraph_spacing() : tc_paragraph_spacing;
	Ref<Font> font = (settings.is_valid() && settings->get_font().is_valid()) ? settings->get_font()
																			  : tc_font;
	int font_size = settings.is_valid() ? settings->get_font_size() : tc_font_size;
	int font_h = font->get_height(font_size);

	Vector2 ofs;
	int line_spacing;
	int last_line;
	get_layout_data(ofs, last_line, line_spacing);

	int line_index = 0;
	for (int p = 0; p < paragraphs.size(); p++) {
		const Paragraph& para = paragraphs[p];
		if (line_index + para.second.second.second.size() <= lines_skipped) {
			line_index += para.second.second.second.size();
		}
		else {
			int start = (line_index < lines_skipped) ? lines_skipped - line_index : 0;
			int end = (line_index + para.second.second.second.size() < last_line) ? para.second.second.second.size()
																	   : last_line - line_index;
			if (end <= 0) {
				break;
			}
			for (int i = start; i < end; i++) {
				RID line_rid = para.second.second.second[i];
				Rect2 line_rect = _get_line_rect(p, i);
				ofs.x = line_rect.position.x;

				int v_size = TS->shaped_text_get_glyph_count(line_rid);
				const Glyph* glyphs = TS->shaped_text_get_glyphs(line_rid);

				float gl_off = 0.0f;
				for (int j = 0; j < v_size; j++) {
					if ((glyphs[j].count > 0) &&
						((glyphs[j].index != 0) ||
							((glyphs[j].flags & TextServer::GRAPHEME_IS_SPACE) ==
								TextServer::GRAPHEME_IS_SPACE))) {
						if (p_pos >= glyphs[j].start + para.first.second &&
							p_pos < glyphs[j].end + para.first.second) {
							float advance = 0.f;
							for (int k = 0; k < glyphs[j].count; k++) {
								advance += glyphs[j + k].advance;
							}
							Rect2 rect;
							rect.position = ofs + Vector2(gl_off, 0);
							rect.size = Vector2(advance, line_rect.size.y);
							return rect;
						}
					}
					gl_off += glyphs[j].advance * glyphs[j].repeat;
				}
				double asc = TS->shaped_text_get_ascent(line_rid);
				double dsc = TS->shaped_text_get_descent(line_rid);
				if (asc + dsc < font_h) {
					double diff = font_h - (asc + dsc);
					asc += diff / 2;
					dsc += diff - (diff / 2);
				}
				ofs.y += asc + dsc + line_spacing;
			}
			ofs.y += paragraph_spacing;
			line_index += para.second.second.second.size();
		}
	}
	return Rect2();
}

Size2 Label::get_minimum_size() const
{
	_ensure_shaped();

	Size2 min_size = minsize;

	const Ref<Font>& font = (settings.is_valid() && settings->get_font().is_valid())
								? settings->get_font()
								: tc_font;
	int font_size = settings.is_valid() ? settings->get_font_size() : tc_font_size;

	min_size.height = MAX(min_size.height, font->get_height(font_size));

	Size2 min_style = tc_normal_style->get_minimum_size();
	if (autowrap_mode != TextServer::AUTOWRAP_OFF) {
		if (!clip && overrun_behavior != TextServer::OVERRUN_NO_TRIMMING && max_lines_visible > 0) {
			int line_spacing =
				settings.is_valid() ? settings->get_line_spacing() : tc_line_spacing;
			min_size.height = MIN(
				min_size.height, (font->get_height(font_size) + line_spacing) * max_lines_visible);

		}
		else if (clip || overrun_behavior != TextServer::OVERRUN_NO_TRIMMING) {
			min_size.height = 1;
		}
		return Size2(1, min_size.height) + min_style;
	}
	else {
		if (clip || overrun_behavior != TextServer::OVERRUN_NO_TRIMMING) {
			min_size.width = 1;
		}
		return min_size + min_style;
	}
}

Size2 Label::get_desired_size() const
{
	Size2 combined_max = get_combined_maximum_size();
	if (combined_max.width < 0) {
		return Size2();
	}

	_ensure_shaped();
	Size2 min_style = tc_normal_style->get_minimum_size();
	Size2 content_size = minsize + min_style;
	content_size.width = MIN(content_size.width, int(combined_max.width));

	return content_size;
}

int Label::get_line_count() const
{
	if (!is_inside_tree()) {
		return 1;
	}
	_ensure_shaped();

	return total_line_count;
}

int Label::get_visible_line_count() const
{
	Ref<StyleBox> style = tc_normal_style;
	Ref<Font> font = (settings.is_valid() && settings->get_font().is_valid()) ? settings->get_font()
																			  : tc_font;
	int font_size = settings.is_valid() ? settings->get_font_size() : tc_font_size;
	int font_h = font->get_height(font_size);
	int line_spacing =
		settings.is_valid() ? settings->get_line_spacing() : tc_line_spacing;
	int paragraph_spacing =
		settings.is_valid() ? settings->get_paragraph_spacing() : tc_paragraph_spacing;
	int lines_visible = 0;
	float total_h = 0.0;

	int line_index = 0;
	for (const Paragraph& para : paragraphs) {
		if (line_index + para.second.second.second.size() <= lines_skipped) {
			line_index += para.second.second.second.size();
		}
		else {
			int start = (line_index < lines_skipped) ? lines_skipped - line_index : 0;
			for (int i = start; i < para.second.second.second.size(); i++) {
				double asc = TS->shaped_text_get_ascent(para.second.second.second[i]);
				double dsc = TS->shaped_text_get_descent(para.second.second.second[i]);
				if (asc + dsc < font_h) {
					double diff = font_h - (asc + dsc);
					asc += diff / 2;
					dsc += diff - (diff / 2);
				}
				total_h += asc + dsc + line_spacing;
				if (total_h > Math::ceil(get_size().height - style->get_minimum_size().height +
										 line_spacing)) {
					break;
				}
				lines_visible++;
			}
			total_h += paragraph_spacing;
			line_index += para.second.second.second.size();
		}
	}

	if (max_lines_visible >= 0 && lines_visible > max_lines_visible) {
		lines_visible = max_lines_visible;
	}

	return lines_visible;
}

HorizontalAlignment Label::get_horizontal_alignment() const { return horizontal_alignment; }

VerticalAlignment Label::get_vertical_alignment() const { return vertical_alignment; }

Ref<LabelSettings> Label::get_label_settings() const { return settings; }

TextServer::StructuredTextParser Label::get_structured_text_bidi_override() const
{
	return st_parser;
}

Control::TextDirection Label::get_text_direction() const { return text_direction; }

String Label::get_language() const { return language; }

String Label::get_paragraph_separator() const { return paragraph_separator; }

bool Label::is_clipping_text() const { return clip; }

PackedFloat32Array Label::get_tab_stops() const { return tab_stops; }

void Label::set_text_overrun_behavior(TextServer::OverrunBehavior p_behavior) {}

TextServer::OverrunBehavior Label::get_text_overrun_behavior() const { return overrun_behavior; }

String Label::get_ellipsis_char() const { return el_char; }

String Label::get_text() const { return text; }

void Label::set_text(const String& p_string) { text = p_string; }

int Label::get_visible_characters() const { return visible_chars; }

float Label::get_visible_ratio() const { return visible_ratio; }

TextServer::VisibleCharactersBehavior Label::get_visible_characters_behavior() const
{
	return visible_chars_behavior;
}

int Label::get_lines_skipped() const { return lines_skipped; }

int Label::get_max_lines_visible() const { return max_lines_visible; }

int Label::get_total_character_count() const { return xl_text.length(); }

Label::~Label()
{
	for (Paragraph& para : paragraphs) {
		for (const RID& line_rid : para.second.second.second) {
			TS->free_rid(line_rid);
		}
		para.second.second.second.clear();
		TS->free_rid(para.second.second.first);
	}
	paragraphs.clear();
}

void Label::set_horizontal_alignment(HorizontalAlignment p_alignment) {}

void Label::set_autowrap_mode(TextServer::AutowrapMode) {}

void Label::_shape() const {}

void Label::set_vertical_alignment(VerticalAlignment) {}

// ---------------------------------------------------------------------------
// LineEdit
// ---------------------------------------------------------------------------

void LineEdit::edit(bool p_hide_focus) { _edit(true, p_hide_focus); }

void LineEdit::unedit()
{
	if (!editing) {
		return;
	}

	editing = false;
	_validate_caret_can_draw();

	apply_ime();
	set_caret_column(caret_column); // Update scroll_offset.

	if (DisplayServer::has_feature(DisplayServerEnums::FEATURE_VIRTUAL_KEYBOARD) &&
		virtual_keyboard_enabled) {
		DisplayServer::virtual_keyboard_hide();
	}

	if (deselect_on_focus_loss_enabled && !sel_drag_attempt) {
		deselect();
	}
}

bool LineEdit::is_editing() const { return editing; }

void LineEdit::set_keep_editing_on_text_submit(bool p_enabled)
{
	keep_editing_on_text_submit = p_enabled;
}

bool LineEdit::is_editing_kept_on_text_submit() const { return keep_editing_on_text_submit; }

void LineEdit::_close_ime_window()
{
	DisplayServerEnums::WindowID wid =
		get_window() ? get_window()->get_window_id() : DisplayServerEnums::INVALID_WINDOW_ID;
	if (wid == DisplayServerEnums::INVALID_WINDOW_ID ||
		!DisplayServer::has_feature(DisplayServerEnums::FEATURE_IME)) {
		return;
	}
	DisplayServer::window_set_ime_position(Point2(), wid);
	DisplayServer::window_set_ime_active(false, wid);
}

void LineEdit::_update_ime_window_position()
{
	DisplayServerEnums::WindowID wid =
		get_window() ? get_window()->get_window_id() : DisplayServerEnums::INVALID_WINDOW_ID;
	if (wid == DisplayServerEnums::INVALID_WINDOW_ID ||
		!DisplayServer::has_feature(DisplayServerEnums::FEATURE_IME)) {
		return;
	}
	DisplayServer::window_set_ime_active(true, wid);
	Point2 pos = Point2(get_caret_pixel_pos().x,
					 (get_size().y + tc_font->get_height(tc_font_size)) / 2) +
				 get_global_position();
	if (get_window()->get_embedder()) {
		pos += get_viewport()->get_popup_base_transform().get_origin();
	}
	// Take into account the window's transform.
	pos = get_window()->get_screen_transform().xform(pos);
	// The window will move to the updated position the next time the IME is updated, not
	// immediately.
	DisplayServer::window_set_ime_position(pos, wid);
}

bool LineEdit::has_ime_text() const { return !ime_text.is_empty(); }

void LineEdit::cancel_ime()
{
	if (!has_ime_text()) {
		_close_ime_window();
		return;
	}
	ime_text = String();
	ime_selection = Vector2i();
	alt_start = false;
	alt_start_no_hold = false;
	_close_ime_window();
	_shape();
}

void LineEdit::apply_ime()
{
	if (!has_ime_text()) {
		_close_ime_window();
		return;
	}

	// Force apply the current IME text.
	if (alt_start || alt_start_no_hold) {
		cancel_ime();
		if ((alt_code > 0x31 && alt_code < 0xd800) || (alt_code > 0xdfff && alt_code <= 0x10ffff)) {
			char32_t ucodestr[2] = {(char32_t)alt_code, 0};
			insert_text_at_caret(ucodestr);
		}
	}
	else {
		String insert_ime_text = ime_text;
		cancel_ime();
		insert_text_at_caret(insert_ime_text);
	}
}

void LineEdit::_swap_current_input_direction()
{
	if (input_direction == TEXT_DIRECTION_LTR) {
		input_direction = TEXT_DIRECTION_RTL;
	}
	else {
		input_direction = TEXT_DIRECTION_LTR;
	}
	set_caret_column(get_caret_column());
}

void LineEdit::_move_caret_left(bool p_select, bool p_move_by_word)
{
	if (sel_enabled && !p_select) {
		set_caret_column(sel_begin);
		deselect();
		return;
	}

	shift_selection_check_pre(p_select);

	if (p_move_by_word) {
		int cc = caret_column;

		PackedInt32Array words = TS->shaped_text_get_word_breaks(text_rid);
		if (words.is_empty() || cc <= words[0]) {
			// Move to the start when there are no more words.
			cc = 0;
		}
		else {
			for (int i = words.size() - 2; i >= 0; i = i - 2) {
				if (words[i] < cc) {
					cc = words[i];
					break;
				}
			}
		}

		set_caret_column(cc);
	}
	else {
		if (caret_mid_grapheme_enabled) {
			set_caret_column(get_caret_column() - 1);
		}
		else {
			set_caret_column(TS->shaped_text_prev_character_pos(text_rid, get_caret_column()));
		}
	}

	shift_selection_check_post(p_select);
	_reset_caret_blink_timer();
}

void LineEdit::_move_caret_right(bool p_select, bool p_move_by_word)
{
	if (sel_enabled && !p_select) {
		set_caret_column(sel_end);
		deselect();
		return;
	}

	shift_selection_check_pre(p_select);

	if (p_move_by_word) {
		int cc = caret_column;

		PackedInt32Array words = TS->shaped_text_get_word_breaks(text_rid);
		if (words.is_empty() || cc >= words[words.size() - 1]) {
			// Move to the end when there are no more words.
			cc = text.length();
		}
		else {
			for (int i = 1; i < words.size(); i = i + 2) {
				if (words[i] > cc) {
					cc = words[i];
					break;
				}
			}
		}

		set_caret_column(cc);
	}
	else {
		if (caret_mid_grapheme_enabled) {
			set_caret_column(get_caret_column() + 1);
		}
		else {
			set_caret_column(TS->shaped_text_next_character_pos(text_rid, get_caret_column()));
		}
	}

	shift_selection_check_post(p_select);
	_reset_caret_blink_timer();
}

void LineEdit::_move_caret_start(bool p_select)
{
	shift_selection_check_pre(p_select);
	set_caret_column(0);
	shift_selection_check_post(p_select);
}

void LineEdit::_move_caret_end(bool p_select)
{
	shift_selection_check_pre(p_select);
	set_caret_column(text.length());
	shift_selection_check_post(p_select);
}

void LineEdit::_backspace(bool p_word, bool p_all_to_left)
{
	if (!editable) {
		return;
	}

	if (sel_enabled) {
		selection_delete();
		return;
	}

	if (caret_column == 0) {
		return; // Nothing to do.
	}

	if (p_all_to_left) {
		text = text.substr(caret_column);
		_shape();
		set_caret_column(0);
		_text_changed();
		return;
	}

	if (p_word) {
		int cc = caret_column;

		PackedInt32Array words = TS->shaped_text_get_word_breaks(text_rid);
		if (words.is_empty() || cc <= words[0]) {
			// Delete to the start when there are no more words.
			cc = 0;
		}
		else {
			for (int i = words.size() - 2; i >= 0; i = i - 2) {
				if (words[i] < cc) {
					cc = words[i];
					break;
				}
			}
		}

		delete_text(cc, caret_column);

		set_caret_column(cc);
	}
	else {
		delete_char();
	}
}

void LineEdit::_delete(bool p_word, bool p_all_to_right)
{
	if (!editable) {
		return;
	}

	if (sel_enabled) {
		selection_delete();
		return;
	}

	if (caret_column == text.length()) {
		return; // Nothing to do.
	}

	if (p_all_to_right) {
		text = text.substr(0, caret_column);
		_shape();
		_text_changed();
		return;
	}

	if (p_word) {
		int cc = caret_column;
		PackedInt32Array words = TS->shaped_text_get_word_breaks(text_rid);
		if (words.is_empty() || cc >= words[words.size() - 1]) {
			// Delete to the end when there are no more words.
			cc = text.length();
		}
		else {
			for (int i = 1; i < words.size(); i = i + 2) {
				if (words[i] > cc) {
					cc = words[i];
					break;
				}
			}
		}

		delete_text(caret_column, cc);
		set_caret_column(caret_column);
	}
	else {
		if (caret_mid_grapheme_enabled) {
			set_caret_column(caret_column + 1);
			delete_char();
		}
		else {
			int cc = caret_column;
			set_caret_column(TS->shaped_text_next_character_pos(text_rid, caret_column));
			delete_text(cc, caret_column);
		}
	}
}

Point2 LineEdit::_get_right_icon_size(Ref<Texture2D> p_right_icon) const
{
	Size2 icon_size;

	if (p_right_icon.is_null()) {
		return icon_size;
	}

	switch (icon_expand_mode) {
	default:
	case LineEdit::EXPAND_MODE_ORIGINAL_SIZE:
		icon_size = p_right_icon->get_size();
		break;
	case LineEdit::EXPAND_MODE_FIT_TO_TEXT: {
		real_t height = tc_font->get_height(tc_font_size);
		icon_size = Size2(height, height);
	} break;
	case LineEdit::EXPAND_MODE_FIT_TO_LINE_EDIT: {
		icon_size = p_right_icon->get_size();
		Point2 size = get_size();
		float icon_width = icon_size.width * size.height / icon_size.height;
		float icon_height = size.height;

		if (icon_width > size.width) {
			icon_width = size.width;
			icon_height = icon_size.height * icon_width / icon_size.width;
		}

		icon_size = Size2(icon_width, icon_height) * right_icon_scale;
	} break;
	}

	return icon_size;
}

void LineEdit::unhandled_key_input(const InputEvent& p_event)
{
	// Return to prevent editing if just focused.
	if (!editing) {
		return;
	}

	if (p_event.type == InputEventType::KEY) {
		if (!p_event.is_pressed()) {
			return;
		}
		// Handle Unicode (with modifiers active, process after shortcuts).
		if (has_focus() && editable && (p_event.key.unicode >= 32)) {
			selection_delete();
			char32_t ucodestr[2] = {p_event.key.unicode, 0};
			int prev_len = text.length();
			insert_text_at_caret(ucodestr);
			if (text.length() != prev_len) {
				_text_changed();
			}
			accept_event();
		}
	}
}

HorizontalAlignment LineEdit::get_horizontal_alignment() const { return alignment; }

Control::CursorShape LineEdit::get_cursor_shape(const Point2& p_pos) const
{
	if ((!text.is_empty() && is_editable() && _is_over_clear_button(p_pos)) ||
		(!is_editable() && (!is_selecting_enabled() || text.is_empty()))) {
		return CURSOR_ARROW;
	}
	return Control::get_cursor_shape(p_pos);
}

bool LineEdit::_is_over_clear_button(const Point2& p_pos) const
{
	if (!clear_button_enabled || !has_point(p_pos)) {
		return false;
	}
	Ref<Texture2D> icon = tc_clear_icon;
	return is_layout_rtl() ? p_pos.x < tc_normal->get_margin(SIDE_LEFT) + icon->get_width()
						   : p_pos.x > get_size().width - icon->get_width() -
										   tc_normal->get_margin(SIDE_RIGHT);
}

void LineEdit::_update_theme_item_cache()
{
	Control::_update_theme_item_cache();

	tc_base_scale = get_theme_default_base_scale();
}

void LineEdit::copy_text()
{
	if (sel_enabled && !pass) {
		DisplayServer::clipboard_set(get_selected_text());
	}
}

void LineEdit::cut_text()
{
	if (editable && sel_enabled && !pass) {
		DisplayServer::clipboard_set(get_selected_text());
		selection_delete();
	}
}

bool LineEdit::has_undo() const
{
	if (undo_stack_pos == nullptr) {
		return undo_stack.size() > 1;
	}
	return undo_stack_pos != undo_stack.front();
}

bool LineEdit::has_redo() const
{
	return undo_stack_pos != nullptr && undo_stack_pos != undo_stack.back();
}

void LineEdit::deselect() {}

void LineEdit::undo()
{
	if (!editable) {
		return;
	}

	if (!has_undo()) {
		return;
	}

	if (undo_stack_pos == nullptr) {
		undo_stack_pos = undo_stack.back();
	}

	deselect();

	undo_stack_pos = undo_stack_pos->prev();
	TextOperation op = undo_stack_pos->get();
	text = op.second;
	scroll_offset = op.first.second;

	_shape();
	set_caret_column(op.first.first);

	_emit_text_change();
}

void LineEdit::redo()
{
	if (!editable) {
		return;
	}

	if (!has_redo()) {
		return;
	}

	deselect();

	undo_stack_pos = undo_stack_pos->next();
	TextOperation op = undo_stack_pos->get();
	text = op.second;
	scroll_offset = op.first.second;

	_shape();
	set_caret_column(op.first.first);

	_emit_text_change();
}

void LineEdit::shift_selection_check_pre(bool p_shift)
{
	if (!sel_enabled && p_shift) {
		sel_start_column = caret_column;
	}
	if (!p_shift) {
		deselect();
	}
}

void LineEdit::shift_selection_check_post(bool p_shift)
{
	if (p_shift) {
		selection_fill_at_caret();
	}
}

void LineEdit::set_caret_at_pixel_pos(int p_x)
{
	Ref<StyleBox> style = tc_normal;
	bool rtl = is_layout_rtl();

	int x_ofs = 0;
	float text_width = TS->shaped_text_get_size(text_rid).x;
	switch (alignment) {
	case HORIZONTAL_ALIGNMENT_FILL:
	case HORIZONTAL_ALIGNMENT_LEFT: {
		if (rtl) {
			x_ofs = MAX(style->get_margin(SIDE_LEFT),
				int(get_size().width - style->get_margin(SIDE_RIGHT) - (text_width)));
		}
		else {
			x_ofs = style->get_margin(SIDE_LEFT);
		}
	} break;
	case HORIZONTAL_ALIGNMENT_CENTER: {
		if (!Math::is_zero_approx(scroll_offset)) {
			x_ofs = style->get_margin(SIDE_LEFT);
		}
		else {
			int total_margin = style->get_margin(SIDE_LEFT) + style->get_margin(SIDE_RIGHT);
			int centered = int((get_size().width - total_margin - text_width)) / 2;
			x_ofs = style->get_margin(SIDE_LEFT) + MAX(0, centered);
		}
	} break;
	case HORIZONTAL_ALIGNMENT_RIGHT: {
		if (rtl) {
			x_ofs = style->get_margin(SIDE_LEFT);
		}
		else {
			x_ofs = MAX(style->get_margin(SIDE_LEFT),
				int(get_size().width - style->get_margin(SIDE_RIGHT) - (text_width)));
		}
	} break;
	}

	bool using_placeholder = text.is_empty() && ime_text.is_empty();
	bool display_clear_icon = !using_placeholder && is_editable() && clear_button_enabled;
	if (right_icon.is_valid() || display_clear_icon) {
		Ref<Texture2D> r_icon = display_clear_icon ? tc_clear_icon : right_icon;
		Point2 right_icon_size = _get_right_icon_size(r_icon);
		if (alignment == HORIZONTAL_ALIGNMENT_CENTER) {
			if (Math::is_zero_approx(scroll_offset)) {
				int total_margin = style->get_margin(SIDE_LEFT) + style->get_margin(SIDE_RIGHT);
				int center =
					int(get_size().width - total_margin - text_width - right_icon_size.width) / 2;
				x_ofs = style->get_margin(SIDE_LEFT) + MAX(0, center);
			}
			if (rtl) {
				x_ofs += right_icon_size.width;
			}
		}
		else {
			if (rtl) {
				x_ofs = MAX(style->get_margin(SIDE_LEFT) + right_icon_size.width, x_ofs);
			}
			else {
				x_ofs = MAX(style->get_margin(SIDE_LEFT),
					x_ofs - right_icon_size.width - style->get_margin(SIDE_RIGHT));
			}
		}
	}

	int ofs = std::ceil(TS->shaped_text_hit_test_position(text_rid, p_x - x_ofs - scroll_offset));
	if (ofs == -1) {
		return;
	}
	if (!caret_mid_grapheme_enabled) {
		ofs = TS->shaped_text_closest_character_pos(text_rid, ofs);
	}
	set_caret_column(ofs);
}

Vector2 LineEdit::get_caret_pixel_pos()
{
	Ref<StyleBox> style = tc_normal;
	bool rtl = is_layout_rtl();

	int x_ofs = 0;
	float text_width = TS->shaped_text_get_size(text_rid).x;
	switch (alignment) {
	case HORIZONTAL_ALIGNMENT_FILL:
	case HORIZONTAL_ALIGNMENT_LEFT: {
		if (rtl) {
			x_ofs = MAX(style->get_margin(SIDE_LEFT),
				int(get_size().width - style->get_margin(SIDE_RIGHT) - (text_width)));
		}
		else {
			x_ofs = style->get_margin(SIDE_LEFT);
		}
	} break;
	case HORIZONTAL_ALIGNMENT_CENTER: {
		if (!Math::is_zero_approx(scroll_offset)) {
			x_ofs = style->get_margin(SIDE_LEFT);
		}
		else {
			int total_margin = style->get_margin(SIDE_LEFT) + style->get_margin(SIDE_RIGHT);
			int centered = int((get_size().width - total_margin - text_width)) / 2;
			x_ofs = style->get_margin(SIDE_LEFT) + MAX(0, centered);
		}
	} break;
	case HORIZONTAL_ALIGNMENT_RIGHT: {
		if (rtl) {
			x_ofs = style->get_margin(SIDE_LEFT);
		}
		else {
			x_ofs = MAX(style->get_margin(SIDE_LEFT),
				int(get_size().width - style->get_margin(SIDE_RIGHT) - (text_width)));
		}
	} break;
	}

	bool using_placeholder = text.is_empty() && ime_text.is_empty();
	bool display_clear_icon = !using_placeholder && is_editable() && clear_button_enabled;
	if (right_icon.is_valid() || display_clear_icon) {
		Ref<Texture2D> r_icon = display_clear_icon ? tc_clear_icon : right_icon;
		Point2 right_icon_size = _get_right_icon_size(r_icon);
		if (alignment == HORIZONTAL_ALIGNMENT_CENTER) {
			if (Math::is_zero_approx(scroll_offset)) {
				int total_margin = style->get_margin(SIDE_LEFT) + style->get_margin(SIDE_RIGHT);
				int center =
					int(get_size().width - total_margin - text_width - right_icon_size.width) / 2;
				x_ofs = style->get_margin(SIDE_LEFT) + MAX(0, center);
			}
			if (rtl) {
				x_ofs += right_icon_size.width;
			}
		}
		else {
			if (rtl) {
				x_ofs = MAX(style->get_margin(SIDE_LEFT) + right_icon_size.width, x_ofs);
			}
			else {
				x_ofs = MAX(style->get_margin(SIDE_LEFT),
					x_ofs - right_icon_size.width - style->get_margin(SIDE_RIGHT));
			}
		}
	}

	Vector2 ret;
	CaretInfo caret;
	// Get position of the start of caret.
	if (!ime_text.is_empty() && ime_selection.x != 0) {
		caret = TS->shaped_text_get_carets(text_rid, caret_column + ime_selection.x);
	}
	else {
		caret = TS->shaped_text_get_carets(text_rid, caret_column);
	}

	if ((caret.first.first != Rect2() && (caret.second.first == TextServer::DIRECTION_AUTO ||
										 caret.second.first == (TextServer::Direction)input_direction)) ||
		(caret.first.second == Rect2())) {
		ret.x = x_ofs + caret.first.first.position.x + scroll_offset;
	}
	else {
		ret.x = x_ofs + caret.first.second.position.x + scroll_offset;
	}

	// Get position of the end of caret.
	if (!ime_text.is_empty()) {
		if (ime_selection.y != 0) {
			caret = TS->shaped_text_get_carets(
				text_rid, caret_column + ime_selection.x + ime_selection.y);
		}
		else {
			caret = TS->shaped_text_get_carets(text_rid, caret_column + ime_text.size());
		}
		if ((caret.first.first != Rect2() &&
				(caret.second.first == TextServer::DIRECTION_AUTO ||
					caret.second.first == (TextServer::Direction)input_direction)) ||
			(caret.first.second == Rect2())) {
			ret.y = x_ofs + caret.first.first.position.x + scroll_offset;
		}
		else {
			ret.y = x_ofs + caret.first.second.position.x + scroll_offset;
		}
	}
	else {
		ret.y = ret.x;
	}

	return ret;
}

void LineEdit::set_caret_mid_grapheme_enabled(const bool p_enabled)
{
	caret_mid_grapheme_enabled = p_enabled;
}

bool LineEdit::is_caret_mid_grapheme_enabled() const { return caret_mid_grapheme_enabled; }

bool LineEdit::is_caret_blink_enabled() const { return caret_blink_enabled; }

bool LineEdit::is_caret_force_displayed() const { return caret_force_displayed; }

float LineEdit::get_caret_blink_interval() const { return caret_blink_interval; }

void LineEdit::set_caret_blink_interval(const float p_interval)
{
	ERR_FAIL_COND(p_interval <= 0);
	caret_blink_interval = p_interval;
}

void LineEdit::_validate_caret_can_draw()
{
	if (caret_blink_enabled) {
		draw_caret = true;
		caret_blink_timer = 0.0;
	}
	caret_can_draw = (caret_force_displayed && !is_part_of_edited_scene()) ||
					 (editing && (window_has_focus || (menu && menu->has_focus())) && has_focus());
}

void LineEdit::delete_char()
{
	if (text.is_empty() || caret_column == 0) {
		return;
	}
	int delete_char_offset = 1;
	if (!caret_mid_grapheme_enabled && backspace_deletes_composite_character_enabled) {
		delete_char_offset = caret_column - get_previous_composite_character_column(caret_column);
	}
	text = text.left(caret_column - delete_char_offset) + text.substr(caret_column);
	_shape();

	set_caret_column(get_caret_column() - delete_char_offset);

	_text_changed();
}

void LineEdit::set_text(String p_text) { _set_text(p_text); }

Control::TextDirection LineEdit::get_text_direction() const { return text_direction; }

String LineEdit::get_language() const { return language; }

bool LineEdit::get_draw_control_chars() const { return draw_control_chars; }

TextServer::StructuredTextParser LineEdit::get_structured_text_bidi_override() const
{
	return st_parser;
}

void LineEdit::clear()
{
	bool was_empty = text.is_empty();
	clear_internal();
	_clear_redo();
	if (!was_empty) {
		_emit_text_change();
	}

	// This should reset virtual keyboard state if needed.
	if (editing) {
		show_virtual_keyboard();
	}
}

void LineEdit::show_virtual_keyboard()
{
	_update_ime_window_position();

	if (DisplayServer::has_feature(DisplayServerEnums::FEATURE_VIRTUAL_KEYBOARD) &&
		virtual_keyboard_enabled) {
		if (sel_enabled) {
			DisplayServer::virtual_keyboard_show(text, get_global_rect(),
				DisplayServerEnums::VirtualKeyboardType(virtual_keyboard_type), max_length,
				sel_begin, sel_end);
		}
		else {
			DisplayServer::virtual_keyboard_show(text, get_global_rect(),
				DisplayServerEnums::VirtualKeyboardType(virtual_keyboard_type), max_length,
				caret_column);
		}
	}
}

String LineEdit::get_text() const { return text; }

String LineEdit::get_placeholder() const { return placeholder; }

int LineEdit::get_caret_column() const { return caret_column; }

int LineEdit::get_next_composite_character_column(int p_column) const
{
	ERR_FAIL_INDEX_V(p_column, text.length() + 1, -1);
	if (p_column == text.length()) {
		return p_column;
	}
	else {
		return TS->shaped_text_next_character_pos(text_rid, p_column);
	}
}

int LineEdit::get_previous_composite_character_column(int p_column) const
{
	ERR_FAIL_INDEX_V(p_column, text.length() + 1, -1);
	if (p_column == 0) {
		return 0;
	}
	else {
		return TS->shaped_text_prev_character_pos(text_rid, p_column);
	}
}

void LineEdit::set_scroll_offset(float p_pos)
{
	scroll_offset = p_pos;
	if (scroll_offset < 0.0) {
		scroll_offset = 0.0;
	}
}

float LineEdit::get_scroll_offset() const { return scroll_offset; }

Size2 LineEdit::get_minimum_size() const
{
	Ref<Font> font = tc_font;
	int font_size = tc_font_size;

	Size2 min_size;

	// Minimum size of text.
	// W is wider than M in most fonts, Using M may result in hiding the last digit when using float
	// values in SpinBox, ie. ColorPicker RAW values.
	float em_space_size = font->get_char_size('W', font_size).x;
	min_size.width = tc_minimum_character_width * em_space_size;

	if (expand_to_text_length) {
		// Ensure some space for the caret when placed at the end.
		min_size.width = MAX(min_size.width, full_width + tc_caret_width);
	}

	min_size.height = MAX(TS->shaped_text_get_size(text_rid).y, font->get_height(font_size));

	// Take icons into account.
	int icon_max_width = 0;
	if (right_icon.is_valid()) {
		Point2 right_icon_size = _get_right_icon_size(right_icon);
		min_size.height = MAX(min_size.height, right_icon_size.height);
		icon_max_width = right_icon_size.width;
	}
	if (clear_button_enabled) {
		Point2 right_icon_size = _get_right_icon_size(tc_clear_icon);
		min_size.height = MAX(min_size.height, right_icon_size.height);
		icon_max_width = MAX(icon_max_width, right_icon_size.width);
	}
	min_size.width += icon_max_width;

	Size2 style_min_size =
		tc_normal->get_minimum_size().max(tc_read_only->get_minimum_size());
	return style_min_size + min_size;
}

bool LineEdit::has_selection() const { return sel_enabled; }

String LineEdit::get_selected_text()
{
	if (sel_enabled) {
		return text.substr(sel_begin, sel_end - sel_begin);
	}
	else {
		return String();
	}
}

int LineEdit::get_selection_from_column() const
{
	ERR_FAIL_COND_V(!sel_enabled, -1);
	return sel_begin;
}

int LineEdit::get_selection_to_column() const
{
	ERR_FAIL_COND_V(!sel_enabled, -1);
	return sel_end;
}

void LineEdit::selection_delete()
{
	if (sel_enabled) {
		delete_text(sel_begin, sel_end);
	}

	deselect();
}

void LineEdit::set_max_length(int p_max_length)
{
	ERR_FAIL_COND(p_max_length < 0);
	max_length = p_max_length;
	set_text(text);
}

int LineEdit::get_max_length() const { return max_length; }

void LineEdit::selection_fill_at_caret()
{
	if (!selecting_enabled) {
		return;
	}

	sel_begin = caret_column;
	sel_end = sel_start_column;

	if (sel_end < sel_begin) {
		int aux = sel_end;
		sel_end = sel_begin;
		sel_begin = aux;
	}

	sel_enabled = (sel_begin != sel_end);
	queue_accessibility_update();
}

bool LineEdit::is_editable() const { return editable; }

bool LineEdit::is_secret() const { return pass; }

String LineEdit::get_secret_character() const { return secret_character; }

bool LineEdit::is_text_field() const { return true; }

void LineEdit::set_context_menu_enabled(bool p_enable) { context_menu_enabled = p_enable; }

bool LineEdit::is_context_menu_enabled() { return context_menu_enabled; }

void LineEdit::show_emoji_and_symbol_picker()
{
	_update_ime_window_position();
	DisplayServer::show_emoji_and_symbol_picker();
}

void LineEdit::set_emoji_menu_enabled(bool p_enabled)
{
	if (emoji_menu_enabled != p_enabled) {
		emoji_menu_enabled = p_enabled;
	}
}

bool LineEdit::is_emoji_menu_enabled() const { return emoji_menu_enabled; }

void LineEdit::set_backspace_deletes_composite_character_enabled(bool p_enabled)
{
	backspace_deletes_composite_character_enabled = p_enabled;
}

bool LineEdit::is_backspace_deletes_composite_character_enabled() const
{
	return backspace_deletes_composite_character_enabled;
}

bool LineEdit::is_menu_visible() const { return menu && menu->is_visible(); }

PopupMenu* LineEdit::get_menu() const
{
	if (!menu) {
		const_cast<LineEdit*>(this)->_generate_context_menu();
	}
	return menu;
}

bool LineEdit::is_expand_to_text_length_enabled() const { return expand_to_text_length; }

bool LineEdit::is_clear_button_enabled() const { return clear_button_enabled; }

void LineEdit::set_shortcut_keys_enabled(bool p_enabled) { shortcut_keys_enabled = p_enabled; }

bool LineEdit::is_shortcut_keys_enabled() const { return shortcut_keys_enabled; }

void LineEdit::set_virtual_keyboard_enabled(bool p_enable) { virtual_keyboard_enabled = p_enable; }

bool LineEdit::is_virtual_keyboard_enabled() const { return virtual_keyboard_enabled; }

void LineEdit::set_virtual_keyboard_show_on_focus(bool p_show_on_focus)
{
	virtual_keyboard_show_on_focus = p_show_on_focus;
}

bool LineEdit::get_virtual_keyboard_show_on_focus() const { return virtual_keyboard_show_on_focus; }

void LineEdit::set_virtual_keyboard_type(VirtualKeyboardType p_type)
{
	virtual_keyboard_type = p_type;
}

LineEdit::VirtualKeyboardType LineEdit::get_virtual_keyboard_type() const
{
	return virtual_keyboard_type;
}

void LineEdit::set_middle_mouse_paste_enabled(bool p_enabled)
{
	middle_mouse_paste_enabled = p_enabled;
}

bool LineEdit::is_middle_mouse_paste_enabled() const { return middle_mouse_paste_enabled; }

void LineEdit::set_selecting_enabled(bool p_enabled)
{
	if (selecting_enabled == p_enabled) {
		return;
	}

	selecting_enabled = p_enabled;

	if (!selecting_enabled) {
		deselect();
	}
}

bool LineEdit::is_selecting_enabled() const { return selecting_enabled; }

void LineEdit::set_deselect_on_focus_loss_enabled(const bool p_enabled)
{
	if (deselect_on_focus_loss_enabled == p_enabled) {
		return;
	}

	deselect_on_focus_loss_enabled = p_enabled;
	if (p_enabled && sel_enabled && !has_focus()) {
		deselect();
	}
}

bool LineEdit::is_deselect_on_focus_loss_enabled() const { return deselect_on_focus_loss_enabled; }

void LineEdit::set_drag_and_drop_selection_enabled(const bool p_enabled)
{
	drag_and_drop_selection_enabled = p_enabled;
}

bool LineEdit::is_drag_and_drop_selection_enabled() const
{
	return drag_and_drop_selection_enabled;
}

Ref<Texture2D> LineEdit::get_right_icon() { return right_icon; }

LineEdit::ExpandMode LineEdit::get_icon_expand_mode() const { return icon_expand_mode; }

float LineEdit::get_right_icon_scale() const { return right_icon_scale; }

bool LineEdit::is_flat() const { return flat; }

void LineEdit::set_select_all_on_focus(bool p_enabled) { select_all_on_focus = p_enabled; }

bool LineEdit::is_select_all_on_focus() const { return select_all_on_focus; }

void LineEdit::clear_pending_select_all_on_focus() { pending_select_all_on_focus = false; }

void LineEdit::_text_changed()
{
	_emit_text_change();
	_clear_redo();
}

PackedStringArray LineEdit::get_configuration_warnings() const
{
	PackedStringArray warnings = Control::get_configuration_warnings();
	if (secret_character.length() > 1) {
		warnings.push_back("Secret Character property supports only one character. Extra "
						   "characters will be ignored.");
	}
	return warnings;
}

void LineEdit::_fit_to_width()
{
	if (alignment == HORIZONTAL_ALIGNMENT_FILL) {
		Ref<StyleBox> style = tc_normal;
		int t_width =
			get_size().width - style->get_margin(SIDE_RIGHT) - style->get_margin(SIDE_LEFT);
		bool using_placeholder = text.is_empty() && ime_text.is_empty();
		bool display_clear_icon = !using_placeholder && is_editable() && clear_button_enabled;
		if (right_icon.is_valid() || display_clear_icon) {
			Ref<Texture2D> r_icon = display_clear_icon ? tc_clear_icon : right_icon;
			Point2 right_icon_size = _get_right_icon_size(r_icon);
			t_width -= right_icon_size.width;
		}
		TS->shaped_text_fit_to_width(text_rid, MAX(t_width, full_width));
	}
}

void LineEdit::_clear_redo()
{
	_create_undo_state();
	if (undo_stack_pos == nullptr) {
		return;
	}

	undo_stack_pos = undo_stack_pos->next();
	while (undo_stack_pos) {
		List<TextOperation>::Element* elem = undo_stack_pos;
		undo_stack_pos = undo_stack_pos->next();
		undo_stack.erase(elem);
	}
	_create_undo_state();
}

void LineEdit::_clear_undo_stack()
{
	undo_stack.clear();
	undo_stack_pos = nullptr;
	_create_undo_state();
}

void LineEdit::_create_undo_state()
{
	TextOperation op(Pair<int, float>(caret_column, scroll_offset), text);
	undo_stack.push_back(op);
}

Key LineEdit::_get_menu_action_accelerator(const String& p_action)
{
	const List<InputEvent>* events = InputMap::action_get_events(p_action);
	if (!events) {
		return Key::NONE;
	}

	// Use first event in the list for the accelerator.
	const List<InputEvent>::Element* first_event = events->front();
	if (!first_event) {
		return Key::NONE;
	}

	const InputEvent& event = first_event->get();
	if (event.type != InputEventType::KEY) {
		return Key::NONE;
	}

	// Use physical keycode if non-zero.
	if (event.key.physical_keycode != Key::NONE) {
		return event.get_physical_keycode_with_modifiers();
	}
	else {
		return event.get_keycode_with_modifiers();
	}
}

void LineEdit::_update_context_menu()
{
	if (!menu) {
		_generate_context_menu();
	}

	int idx = -1;

#define MENU_ITEM_ACTION_DISABLED(m_menu, m_id, m_action, m_disabled)                              \
	idx = m_menu->get_item_index(m_id);                                                            \
	if (idx >= 0) {                                                                                \
		m_menu->set_item_accelerator(                                                              \
			idx, shortcut_keys_enabled ? _get_menu_action_accelerator(m_action) : Key::NONE);      \
		m_menu->set_item_disabled(idx, m_disabled);                                                \
	}

#define MENU_ITEM_ACTION(m_menu, m_id, m_action)                                                   \
	idx = m_menu->get_item_index(m_id);                                                            \
                                                                                                   \
	if (idx >= 0) {                                                                                \
		m_menu->set_item_accelerator(                                                              \
			idx, shortcut_keys_enabled ? _get_menu_action_accelerator(m_action) : Key::NONE);      \
	}

#define MENU_ITEM_DISABLED(m_menu, m_id, m_disabled)                                               \
	idx = m_menu->get_item_index(m_id);                                                            \
	if (idx >= 0) {                                                                                \
		m_menu->set_item_disabled(idx, m_disabled);                                                \
	}

#define MENU_ITEM_CHECKED(m_menu, m_id, m_checked)                                                 \
	idx = m_menu->get_item_index(m_id);                                                            \
	if (idx >= 0) {                                                                                \
		m_menu->set_item_checked(idx, m_checked);                                                  \
	}

	if (DisplayServer::has_feature(
			DisplayServerEnums::FEATURE_EMOJI_AND_SYMBOL_PICKER)) {
		MENU_ITEM_DISABLED(menu, MENU_EMOJI_AND_SYMBOL, !editable || !emoji_menu_enabled)
	}

#undef MENU_ITEM_ACTION_DISABLED
#undef MENU_ITEM_ACTION
#undef MENU_ITEM_DISABLED
#undef MENU_ITEM_CHECKED
}

void LineEdit::set_caret_column(int p_column) {}

LineEdit::LineEdit(const String& p_placeholder)
{
	text_rid = TS->create_shaped_text();
	_create_undo_state();
	deselect();
	set_focus_mode(FOCUS_ALL);
	set_default_cursor_shape(CURSOR_IBEAM);
	set_mouse_filter(MOUSE_FILTER_STOP);
	set_process_unhandled_key_input(true);
	set_caret_blink_enabled(false);
	set_placeholder(p_placeholder);
	set_editable(true); // Initialize to opposite first, so we get past the early-out in set_editable.
}

LineEdit::~LineEdit() { TS->free_rid(text_rid); }

void LineEdit::select_all() {}

void LineEdit::_emit_text_change() {}

void LineEdit::select(int p_from, int p_to) {}

void LineEdit::delete_text(int p_from_column, int p_to_column) {}

void LineEdit::_shape() {}

void LineEdit::set_right_icon(Ref<Texture2D> const&) {}

void LineEdit::set_placeholder(String) {}

void LineEdit::insert_text_at_caret(String) {}

void LineEdit::_set_text(String, bool) {}

void LineEdit::set_editable(bool) {}

void LineEdit::set_caret_blink_enabled(bool) {}

void LineEdit::_reset_caret_blink_timer() {}

void LineEdit::_generate_context_menu() {}

void LineEdit::_edit(bool, bool) {}

void LineEdit::set_secret(bool) {}

void LineEdit::set_horizontal_alignment(HorizontalAlignment) {}

void LineEdit::set_clear_button_enabled(bool) {}

void LineEdit::clear_internal() {}

String LineEdit::_get_accessibility_name() const { return String(); }

