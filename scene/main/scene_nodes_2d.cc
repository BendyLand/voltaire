/**************************************************************************/
/*  scene_nodes_2d.cc                                                     */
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
#include "core/io/packet_peer_udp.hh"
#include "servers/display/display_server.hh"

#ifdef TOOLS_ENABLED

#endif

// ---------------------------------------------------------------------------
// Node2D
// ---------------------------------------------------------------------------

void Node2D::_set_xform_dirty(bool p_dirty) const
{
	if (is_group_processing()) {
		if (p_dirty) {
			state.xform_dirty.mt.set();
		}
		else {
			state.xform_dirty.mt.clear();
		}
	}
	else {
		state.xform_dirty.st = p_dirty;
	}
}

void Node2D::_update_xform_values() const
{
	state.rotation = state.transform.get_rotation();
	state.skew = state.transform.get_skew();
	state.position = state.transform.columns[2];
	state.scale = state.transform.get_scale();
	_set_xform_dirty(false);
}

void Node2D::reparent(Node* p_parent, bool p_keep_global_transform)
{
	ERR_THREAD_GUARD;
	if (p_keep_global_transform) {
		Transform2D temp = get_global_transform();
		Node::reparent(p_parent);
		set_global_transform(temp);
	}
	else {
		Node::reparent(p_parent);
	}
}

void Node2D::set_position(const Point2& p_pos)
{
	ERR_THREAD_GUARD;
	if (_is_xform_dirty()) {
		_update_xform_values();
	}
	state.position = p_pos;
	_update_transform();
}

void Node2D::set_rotation(real_t p_radians)
{
	ERR_THREAD_GUARD;
	if (_is_xform_dirty()) {
		_update_xform_values();
	}
	state.rotation = p_radians;
	_update_transform();
}

void Node2D::set_rotation_degrees(real_t p_degrees)
{
	ERR_THREAD_GUARD;
	set_rotation(Math::deg_to_rad(p_degrees));
}

void Node2D::set_skew(real_t p_radians)
{
	ERR_THREAD_GUARD;
	if (_is_xform_dirty()) {
		_update_xform_values();
	}
	state.skew = p_radians;
	_update_transform();
}

void Node2D::set_scale(const Size2& p_scale)
{
	ERR_THREAD_GUARD;
	if (_is_xform_dirty()) {
		_update_xform_values();
	}
	state.scale = p_scale;
	// Avoid having 0 scale values, can lead to errors in physics and rendering.
	if (Math::is_zero_approx(state.scale.x)) {
		state.scale.x = CMP_EPSILON;
	}
	if (Math::is_zero_approx(state.scale.y)) {
		state.scale.y = CMP_EPSILON;
	}
	_update_transform();
}

Point2 Node2D::get_position() const
{
	ERR_READ_THREAD_GUARD_V(Point2());
	if (_is_xform_dirty()) {
		_update_xform_values();
	}

	return state.position;
}

real_t Node2D::get_rotation() const
{
	ERR_READ_THREAD_GUARD_V(0);
	if (_is_xform_dirty()) {
		_update_xform_values();
	}

	return state.rotation;
}

real_t Node2D::get_rotation_degrees() const
{
	ERR_READ_THREAD_GUARD_V(0);
	return Math::rad_to_deg(get_rotation());
}

real_t Node2D::get_skew() const
{
	ERR_READ_THREAD_GUARD_V(0);
	if (_is_xform_dirty()) {
		_update_xform_values();
	}

	return state.skew;
}

Size2 Node2D::get_scale() const
{
	ERR_READ_THREAD_GUARD_V(Size2());
	if (_is_xform_dirty()) {
		_update_xform_values();
	}

	return state.scale;
}

Transform2D Node2D::get_transform() const
{
	ERR_READ_THREAD_GUARD_V(Transform2D());
	return state.transform;
}

void Node2D::rotate(real_t p_radians)
{
	ERR_THREAD_GUARD;
	set_rotation(get_rotation() + p_radians);
}

void Node2D::translate(const Vector2& p_amount)
{
	ERR_THREAD_GUARD;
	set_position(get_position() + p_amount);
}

void Node2D::global_translate(const Vector2& p_amount)
{
	ERR_THREAD_GUARD;
	set_global_position(get_global_position() + p_amount);
}

void Node2D::apply_scale(const Size2& p_amount)
{
	ERR_THREAD_GUARD;
	set_scale(get_scale() * p_amount);
}

void Node2D::move_x(real_t p_delta, bool p_scaled)
{
	ERR_THREAD_GUARD;
	Transform2D t = get_transform();
	Vector2 m = t[0];
	if (!p_scaled) {
		m.normalize();
	}
	set_position(t[2] + m * p_delta);
}

void Node2D::move_y(real_t p_delta, bool p_scaled)
{
	ERR_THREAD_GUARD;
	Transform2D t = get_transform();
	Vector2 m = t[1];
	if (!p_scaled) {
		m.normalize();
	}
	set_position(t[2] + m * p_delta);
}

Point2 Node2D::get_global_position() const
{
	ERR_READ_THREAD_GUARD_V(Point2());
	return get_global_transform().get_origin();
}

void Node2D::set_global_position(const Point2& p_pos)
{
	ERR_THREAD_GUARD;
	CanvasItem* parent = get_parent_item();
	if (parent) {
		Transform2D inv = parent->get_global_transform().affine_inverse();
		set_position(inv.xform(p_pos));
	}
	else {
		set_position(p_pos);
	}
}

real_t Node2D::get_global_rotation() const
{
	ERR_READ_THREAD_GUARD_V(0);
	return get_global_transform().get_rotation();
}

real_t Node2D::get_global_rotation_degrees() const
{
	ERR_READ_THREAD_GUARD_V(0);
	return Math::rad_to_deg(get_global_rotation());
}

real_t Node2D::get_global_skew() const
{
	ERR_READ_THREAD_GUARD_V(0);
	return get_global_transform().get_skew();
}

void Node2D::set_global_rotation(const real_t p_radians)
{
	ERR_THREAD_GUARD;
	CanvasItem* parent = get_parent_item();
	if (parent) {
		Transform2D parent_global_transform = parent->get_global_transform();
		Transform2D new_transform = parent_global_transform * get_transform();
		new_transform.set_rotation(p_radians);
		new_transform = parent_global_transform.affine_inverse() * new_transform;
		set_rotation(new_transform.get_rotation());
	}
	else {
		set_rotation(p_radians);
	}
}

void Node2D::set_global_rotation_degrees(const real_t p_degrees)
{
	ERR_THREAD_GUARD;
	set_global_rotation(Math::deg_to_rad(p_degrees));
}

void Node2D::set_global_skew(const real_t p_radians)
{
	ERR_THREAD_GUARD;
	CanvasItem* parent = get_parent_item();
	if (parent) {
		Transform2D parent_global_transform = parent->get_global_transform();
		Transform2D new_transform = parent_global_transform * get_transform();
		new_transform.set_skew(p_radians);
		new_transform = parent_global_transform.affine_inverse() * new_transform;
		set_skew(new_transform.get_skew());
	}
	else {
		set_skew(p_radians);
	}
}

Size2 Node2D::get_global_scale() const
{
	ERR_READ_THREAD_GUARD_V(Size2());
	return get_global_transform().get_scale();
}

void Node2D::set_global_scale(const Size2& p_scale)
{
	ERR_THREAD_GUARD;
	CanvasItem* parent = get_parent_item();
	if (parent) {
		Transform2D parent_global_transform = parent->get_global_transform();
		Transform2D new_transform = parent_global_transform * get_transform();
		new_transform.set_scale(p_scale);
		new_transform = parent_global_transform.affine_inverse() * new_transform;
		set_scale(new_transform.get_scale());
	}
	else {
		set_scale(p_scale);
	}
}

void Node2D::set_global_transform(const Transform2D& p_transform)
{
	ERR_THREAD_GUARD;
	CanvasItem* parent = get_parent_item();
	if (parent) {
		set_transform(parent->get_global_transform().affine_inverse() * p_transform);
	}
	else {
		set_transform(p_transform);
	}
}

void Node2D::look_at(const Vector2& p_pos)
{
	ERR_THREAD_GUARD;
	rotate(get_angle_to(p_pos));
}

real_t Node2D::get_angle_to(const Vector2& p_pos) const
{
	ERR_READ_THREAD_GUARD_V(0);
	return (to_local(p_pos) * get_scale()).angle();
}

Point2 Node2D::to_local(const Point2& p_global) const
{
	ERR_READ_THREAD_GUARD_V(Point2());
	return get_global_transform().affine_inverse().xform(p_global);
}

Point2 Node2D::to_global(const Point2& p_local) const
{
	ERR_READ_THREAD_GUARD_V(Point2());
	return get_global_transform().xform(p_local);
}

void Node2D::_notification(int p_what) { (void)p_what; }

void Node2D::_update_transform()
{
	state.transform = Transform2D(state.rotation, state.scale, state.skew, state.position);
	_set_xform_dirty(false);
	_set_global_invalid(true);
	auto propagate_invalid = [](auto& self, CanvasItem* p_item) -> void {
		Span<Node*> children = p_item->iterate_children<true>();
		for (uint32_t i = 0; i < children.size(); i++) {
			CanvasItem* ci = node_as_canvas_item(children[i]);
			if (ci && !ci->is_set_as_top_level()) {
				ci->_set_global_invalid(true);
				ci->_notify_transform_deferred();
				self(self, ci);
			}
		}
	};
	propagate_invalid(propagate_invalid, this);
	if (!_is_using_identity_transform()) {
		Renderer::canvas_item_set_transform(get_canvas_item(), state.transform);
	}
	if (is_inside_tree()) {
		if (!is_block_transform_notify_enabled()) {
			_notify_transform_deferred();
		}
		notification(NOTIFICATION_LOCAL_TRANSFORM_CHANGED);
	}
}

void Node2D::set_transform(const Transform2D& p_transform)
{
	ERR_THREAD_GUARD;
	state.transform = p_transform;
	_set_xform_dirty(true);
	_set_global_invalid(true);
	auto propagate_invalid = [](auto& self, CanvasItem* p_item) -> void {
		Span<Node*> children = p_item->iterate_children<true>();
		for (uint32_t i = 0; i < children.size(); i++) {
			CanvasItem* ci = node_as_canvas_item(children[i]);
			if (ci && !ci->is_set_as_top_level()) {
				ci->_set_global_invalid(true);
				ci->_notify_transform_deferred();
				self(self, ci);
			}
		}
	};
	propagate_invalid(propagate_invalid, this);
	if (!_is_using_identity_transform()) {
		Renderer::canvas_item_set_transform(get_canvas_item(), state.transform);
	}
	if (is_inside_tree()) {
		if (!is_block_transform_notify_enabled()) {
			_notify_transform_deferred();
		}
		notification(NOTIFICATION_LOCAL_TRANSFORM_CHANGED);
	}
}

#include "servers/display/display_server.hh"
#include "servers/display/display_server.hh"

// ---------------------------------------------------------------------------
// Camera2D
// ---------------------------------------------------------------------------

void Camera2D::_update_process_callback()
{
	if (is_physics_interpolated_and_enabled()) {
		set_process_internal(is_current());
		set_physics_process_internal(is_current());

#ifdef TOOLS_ENABLED
		if (process_callback == CAMERA2D_PROCESS_IDLE) {
			WARN_PRINT_ONCE(
				"Camera2D overridden to physics process mode due to use of physics interpolation.");
		}
#endif
	}
	else if (is_part_of_edited_scene()) {
		set_process_internal(false);
		set_physics_process_internal(false);
	}
	else {
		if (process_callback == CAMERA2D_PROCESS_IDLE) {
			set_process_internal(true);
			set_physics_process_internal(false);
		}
		else {
			set_process_internal(false);
			set_physics_process_internal(true);
		}
	}
}

void Camera2D::set_zoom(const Vector2& p_zoom)
{
	// Setting zoom to zero causes 'affine_invert' issues.
	ERR_FAIL_COND_MSG(Math::is_zero_approx(p_zoom.x) || Math::is_zero_approx(p_zoom.y),
		"Zoom level must be different from 0 (can be negative).");

	zoom = p_zoom;
	zoom_scale = Vector2(1, 1) / zoom;
	Point2 old_smoothed_camera_pos = smoothed_camera_pos;
	_update_scroll();
	smoothed_camera_pos = old_smoothed_camera_pos;
}

Vector2 Camera2D::get_zoom() const { return zoom; }

void Camera2D::_ensure_update_interpolation_data()
{
	// The "curr -> previous" update can either occur
	// on NOTIFICATION_INTERNAL_PHYSICS_PROCESS, OR
	// on NOTIFICATION_TRANSFORM_CHANGED,
	// if NOTIFICATION_TRANSFORM_CHANGED takes place earlier than
	// NOTIFICATION_INTERNAL_PHYSICS_PROCESS on a tick.
	// This is to ensure that the data keeps flowing, but the new data
	// doesn't overwrite before prev has been set.

	// Keep the data flowing.
	uint64_t tick = Engine::get_physics_frames();
	if (_interpolation_data.second.first != tick) {
		_interpolation_data.first.second = _interpolation_data.first.first;
		_interpolation_data.second.first = tick;
	}
}

void Camera2D::set_offset(const Vector2& p_offset)
{
	if (offset == p_offset) {
		return;
	}
	offset = p_offset;
	Point2 old_smoothed_camera_pos = smoothed_camera_pos;
	_update_scroll();
	smoothed_camera_pos = old_smoothed_camera_pos;
}

Vector2 Camera2D::get_offset() const { return offset; }

void Camera2D::set_anchor_mode(AnchorMode p_anchor_mode)
{
	if (anchor_mode == p_anchor_mode) {
		return;
	}
	anchor_mode = p_anchor_mode;
	_update_scroll();
}

Camera2D::AnchorMode Camera2D::get_anchor_mode() const { return anchor_mode; }

void Camera2D::set_ignore_rotation(bool p_ignore)
{
	if (ignore_rotation == p_ignore) {
		return;
	}
	ignore_rotation = p_ignore;
	Point2 old_smoothed_camera_pos = smoothed_camera_pos;

	// Reset back to zero so it matches the camera rotation when ignore_rotation is enabled.
	if (ignore_rotation) {
		camera_angle = 0.0;
	}

	_update_scroll();
	smoothed_camera_pos = old_smoothed_camera_pos;
}

bool Camera2D::is_ignoring_rotation() const { return ignore_rotation; }

void Camera2D::set_limit_enabled(bool p_limit_enabled)
{
	if (limit_enabled == p_limit_enabled) {
		return;
	}
	limit_enabled = p_limit_enabled;
	_update_scroll();
}

bool Camera2D::is_limit_enabled() const { return limit_enabled; }

void Camera2D::set_process_callback(Camera2DProcessCallback p_mode)
{
	if (process_callback == p_mode) {
		return;
	}

	process_callback = p_mode;
	_update_process_callback();
}

void Camera2D::set_enabled(bool p_enabled)
{
	if (enabled == p_enabled) {
		return;
	}
	enabled = p_enabled;

	if (!is_inside_tree()) {
		return;
	}

	if (enabled && !viewport->get_camera_2d()) {
		make_current();
	}
	else if (!enabled && is_current()) {
		clear_current();
	}
}

bool Camera2D::is_enabled() const { return enabled; }

Camera2D::Camera2DProcessCallback Camera2D::get_process_callback() const
{
	return process_callback;
}

void Camera2D::set_limit_rect(const Rect2i& p_limit_rect)
{
	const Point2i limit_rect_end = p_limit_rect.get_end();
	set_limit(SIDE_LEFT, p_limit_rect.position.x);
	set_limit(SIDE_TOP, p_limit_rect.position.y);
	set_limit(SIDE_RIGHT, limit_rect_end.x);
	set_limit(SIDE_BOTTOM, limit_rect_end.y);
}

Rect2i Camera2D::get_limit_rect() const
{
	return Rect2i(limit[SIDE_LEFT], limit[SIDE_TOP], limit[SIDE_RIGHT] - limit[SIDE_LEFT],
		limit[SIDE_BOTTOM] - limit[SIDE_TOP]);
}

void Camera2D::set_limit(Side p_side, int p_limit)
{
	ERR_FAIL_INDEX((int)p_side, 4);
	if (limit[p_side] == p_limit) {
		return;
	}
	limit[p_side] = p_limit;
	Point2 old_smoothed_camera_pos = smoothed_camera_pos;
	_update_scroll();
	smoothed_camera_pos = old_smoothed_camera_pos;
}

int Camera2D::get_limit(Side p_side) const
{
	ERR_FAIL_INDEX_V((int)p_side, 4, 0);
	return limit[p_side];
}

void Camera2D::set_limit_smoothing_enabled(bool p_enabled)
{
	if (limit_smoothing_enabled == p_enabled) {
		return;
	}
	limit_smoothing_enabled = p_enabled;
	_update_scroll();
}

bool Camera2D::is_limit_smoothing_enabled() const { return limit_smoothing_enabled; }

real_t Camera2D::get_drag_margin(Side p_side) const
{
	ERR_FAIL_INDEX_V((int)p_side, 4, 0);
	return drag_margin[p_side];
}

Vector2 Camera2D::get_camera_position() const { return camera_pos; }

void Camera2D::force_update_scroll() { _update_scroll(); }

void Camera2D::reset_smoothing()
{
	_update_scroll();
	smoothed_camera_pos = camera_pos;
}

void Camera2D::set_position_smoothing_speed(real_t p_speed)
{
	if (position_smoothing_speed == p_speed) {
		return;
	}
	position_smoothing_speed = MAX(0, p_speed);
	_update_process_callback();
}

real_t Camera2D::get_position_smoothing_speed() const { return position_smoothing_speed; }

void Camera2D::set_rotation_smoothing_speed(real_t p_speed)
{
	if (rotation_smoothing_speed == p_speed) {
		return;
	}
	rotation_smoothing_speed = MAX(0, p_speed);
	_update_process_callback();
}

real_t Camera2D::get_rotation_smoothing_speed() const { return rotation_smoothing_speed; }

void Camera2D::set_rotation_smoothing_enabled(bool p_enabled)
{
	if (rotation_smoothing_enabled == p_enabled) {
		return;
	}
	rotation_smoothing_enabled = p_enabled;
}

bool Camera2D::is_rotation_smoothing_enabled() const { return rotation_smoothing_enabled; }

Point2 Camera2D::get_camera_screen_center() const { return camera_screen_center; }

real_t Camera2D::get_screen_rotation() const { return camera_angle; }

Size2 Camera2D::_get_camera_screen_size() const
{
	if (is_part_of_edited_scene()) {
		return Size2(GLOBAL_GET_CACHED(real_t, "display/window/size/viewport_width"),
			GLOBAL_GET_CACHED(real_t, "display/window/size/viewport_height"));
	}
	ERR_FAIL_NULL_V(viewport, Size2());
	return viewport->get_visible_rect().size;
}

void Camera2D::set_drag_horizontal_enabled(bool p_enabled) { drag_horizontal_enabled = p_enabled; }

bool Camera2D::is_drag_horizontal_enabled() const { return drag_horizontal_enabled; }

void Camera2D::set_drag_vertical_enabled(bool p_enabled) { drag_vertical_enabled = p_enabled; }

bool Camera2D::is_drag_vertical_enabled() const { return drag_vertical_enabled; }

void Camera2D::set_drag_vertical_offset(real_t p_offset)
{
	if (drag_vertical_offset == p_offset) {
		return;
	}
	drag_vertical_offset = p_offset;
	drag_vertical_offset_changed = true;
	Point2 old_smoothed_camera_pos = smoothed_camera_pos;
	_update_scroll();
	smoothed_camera_pos = old_smoothed_camera_pos;
}

real_t Camera2D::get_drag_vertical_offset() const { return drag_vertical_offset; }

void Camera2D::set_drag_horizontal_offset(real_t p_offset)
{
	if (drag_horizontal_offset == p_offset) {
		return;
	}
	drag_horizontal_offset = p_offset;
	drag_horizontal_offset_changed = true;
	Point2 old_smoothed_camera_pos = smoothed_camera_pos;
	_update_scroll();
	smoothed_camera_pos = old_smoothed_camera_pos;
}

real_t Camera2D::get_drag_horizontal_offset() const { return drag_horizontal_offset; }

void Camera2D::set_position_smoothing_enabled(bool p_enabled)
{
	if (position_smoothing_enabled == p_enabled) {
		return;
	}
	position_smoothing_enabled = p_enabled;
}

bool Camera2D::is_position_smoothing_enabled() const { return position_smoothing_enabled; }

Node* Camera2D::get_custom_viewport() const { return custom_viewport; }

bool Camera2D::is_screen_drawing_enabled() const { return screen_drawing_enabled; }

bool Camera2D::is_limit_drawing_enabled() const { return limit_drawing_enabled; }

bool Camera2D::is_margin_drawing_enabled() const { return margin_drawing_enabled; }

Camera2D::Camera2D()
{
	set_notify_transform(true);
	set_hide_clip_children(true);
}

void Camera2D::_update_scroll() {}

bool Camera2D::is_current() const { return viewport && viewport->get_camera_2d() == this; }

void Camera2D::make_current() {}

void Camera2D::clear_current() {}

Transform2D Camera2D::get_camera_transform() { return Transform2D(); }

#include "servers/display/display_server.hh"
#include "servers/display/display_server.hh"

// ---------------------------------------------------------------------------
// CanvasGroup
// ---------------------------------------------------------------------------

real_t CanvasGroup::get_fit_margin() const { return fit_margin; }

real_t CanvasGroup::get_clear_margin() const { return clear_margin; }

void CanvasGroup::set_use_mipmaps(bool p_use_mipmaps)
{
	use_mipmaps = p_use_mipmaps;
	Renderer::canvas_item_set_canvas_group_mode(get_canvas_item(),
		RSE::CANVAS_GROUP_MODE_TRANSPARENT, clear_margin, true, fit_margin, use_mipmaps);
}

bool CanvasGroup::is_using_mipmaps() const { return use_mipmaps; }

CanvasGroup::CanvasGroup()
{
	set_fit_margin(10.0); // sets things
}

CanvasGroup::~CanvasGroup()
{
	Renderer::canvas_item_set_canvas_group_mode(
		get_canvas_item(), RSE::CANVAS_GROUP_MODE_DISABLED);
}

PackedStringArray CanvasGroup::get_configuration_warnings() const { return PackedStringArray(); }

void CanvasGroup::set_fit_margin(float) {}

#include "servers/display/display_server.hh"

// ---------------------------------------------------------------------------
// CanvasModulate
// ---------------------------------------------------------------------------

class CanvasModulate : public Node2D
{
	Color color = Color(1, 1, 1, 1);

	// CanvasModulate is in canvas-specific modulate group when both in canvas and visible in tree.
	// Exactly one CanvasModulate in each such non-empty group is active.
	bool is_in_canvas = false;
	bool was_visible_in_tree = false; // Relevant only when in canvas.
	bool is_active = false;

	void _on_in_canvas_visibility_changed(bool p_new_visibility);

protected:
	void _notification(int p_what);
	VOLTAIRE_NOTIFICATION(CanvasModulate, Node2D)

public:
	void set_color(const Color& p_color);
	Color get_color() const;

	PackedStringArray get_configuration_warnings() const override;

	CanvasModulate();
	~CanvasModulate();
};

#include "servers/display/display_server.hh"
#include "servers/display/display_server.hh"

void CanvasModulate::_notification(int p_what)
{
	switch (p_what) {
	case NOTIFICATION_ENTER_CANVAS: {
		is_in_canvas = true;
		bool visible_in_tree = is_visible_in_tree();
		if (visible_in_tree) {
			_on_in_canvas_visibility_changed(true);
		}
		was_visible_in_tree = visible_in_tree;
	} break;

	case NOTIFICATION_EXIT_CANVAS: {
		is_in_canvas = false;
		if (was_visible_in_tree) {
			_on_in_canvas_visibility_changed(false);
		}
	} break;

	case NOTIFICATION_VISIBILITY_CHANGED: {
		if (!is_in_canvas) {
			return;
		}

		bool visible_in_tree = is_visible_in_tree();
		if (visible_in_tree == was_visible_in_tree) {
			return;
		}

		_on_in_canvas_visibility_changed(visible_in_tree);

		was_visible_in_tree = visible_in_tree;
	} break;
	}
}

void CanvasModulate::set_color(const Color& p_color)
{
	color = p_color;
	if (is_active) {
		Renderer::canvas_set_modulate(get_canvas(), color);
	}
}

Color CanvasModulate::get_color() const { return color; }

PackedStringArray CanvasModulate::get_configuration_warnings() const
{
	PackedStringArray warnings = Node2D::get_configuration_warnings();

	if (is_in_canvas && is_visible_in_tree()) {
		Vector<Node*> nodes =
			SceneTree::get_nodes_in_group("_canvas_modulate_" + itos(get_canvas().get_id()));

		if (nodes.size() > 1) {
			warnings.push_back(
				RTR("Only one visible CanvasModulate is allowed per canvas.\nWhen there are more "
					"than one, only one of them will be active. Which one is undefined."));
		}
	}

	return warnings;
}

CanvasModulate::CanvasModulate() {}

CanvasModulate::~CanvasModulate() {}

void CanvasModulate::_on_in_canvas_visibility_changed(bool) {}

#include "servers/display/display_server.hh"

// ---------------------------------------------------------------------------
// BackBufferCopy
// ---------------------------------------------------------------------------

class BackBufferCopy : public Node2D
{
public:
	enum CopyMode
	{
		COPY_MODE_DISABLED,
		COPY_MODE_RECT,
		COPY_MODE_VIEWPORT
	};

private:
	Rect2 rect = Rect2(-100, -100, 200, 200);
	CopyMode copy_mode = COPY_MODE_RECT;

	void _update_copy_mode();

public:
#ifdef DEBUG_ENABLED
	Rect2 _edit_get_rect() const override;
	virtual bool _edit_use_rect() const override;
#endif // DEBUG_ENABLED

	void set_rect(const Rect2& p_rect);
	Rect2 get_rect() const;
	Rect2 get_anchorable_rect() const override;

	void set_copy_mode(CopyMode p_mode);
	CopyMode get_copy_mode() const;

	BackBufferCopy();
	~BackBufferCopy();
};

#include "servers/display/display_server.hh"

void BackBufferCopy::_update_copy_mode()
{
	switch (copy_mode) {
	case COPY_MODE_DISABLED: {
		Renderer::canvas_item_set_copy_to_backbuffer(get_canvas_item(), false, Rect2());
	} break;
	case COPY_MODE_RECT: {
		Renderer::canvas_item_set_copy_to_backbuffer(get_canvas_item(), true, rect);
	} break;
	case COPY_MODE_VIEWPORT: {
		Renderer::canvas_item_set_copy_to_backbuffer(get_canvas_item(), true, Rect2());

	} break;
	}
}

#ifdef DEBUG_ENABLED
Rect2 BackBufferCopy::_edit_get_rect() const { return rect; }

bool BackBufferCopy::_edit_use_rect() const { return true; }
#endif // DEBUG_ENABLED

Rect2 BackBufferCopy::get_anchorable_rect() const { return rect; }

void BackBufferCopy::set_rect(const Rect2& p_rect)
{
	rect = p_rect;
	_update_copy_mode();
	item_rect_changed();
}

Rect2 BackBufferCopy::get_rect() const { return rect; }

void BackBufferCopy::set_copy_mode(CopyMode p_mode)
{
	copy_mode = p_mode;
	_update_copy_mode();
}

BackBufferCopy::CopyMode BackBufferCopy::get_copy_mode() const { return copy_mode; }

BackBufferCopy::BackBufferCopy()
{
	_update_copy_mode();
	set_hide_clip_children(true);
}

BackBufferCopy::~BackBufferCopy() {}

#include "servers/display/display_server.hh"

// ---------------------------------------------------------------------------
// Marker2D
// ---------------------------------------------------------------------------

class Marker2D : public Node2D
{
	real_t gizmo_extents = 10.0;

	void _draw_cross();

protected:
	void _notification(int p_what);
	VOLTAIRE_NOTIFICATION(Marker2D, Node2D)

public:
#ifdef DEBUG_ENABLED
	virtual Rect2 _edit_get_rect() const override;
	virtual bool _edit_use_rect() const override;
#endif // DEBUG_ENABLED

	void set_gizmo_extents(real_t p_extents);
	real_t get_gizmo_extents() const;

	Marker2D();
};

void Marker2D::_draw_cross()
{
	const real_t extents = get_gizmo_extents();

	PackedVector2Array points = {
		Point2(+extents, 0),
		Point2(),
		Point2(),
		Point2(-extents, 0),
		Point2(0, +extents),
		Point2(),
		Point2(),
		Point2(0, -extents),
	};

	// Use the axis color which is brighter for the positive axis.
	// Use a darkened axis color for the negative axis.
	// This makes it possible to see in which direction the Marker3D node is rotated
	// (which can be important depending on how it's used).
	// Axis colors are taken from `axis_x_color` and `axis_y_color` (defined in
	// `editor/themes/editor_theme_manager.cpp`).
	const Color color_x = Color(0.96, 0.20, 0.32);
	const Color color_y = Color(0.53, 0.84, 0.01);
	PackedColorArray colors = {
		color_x,
		color_x.darkened(0.5),
		color_y,
		color_y.darkened(0.5),
	};

	draw_multiline_colors(points, colors);
}

#ifdef DEBUG_ENABLED
Rect2 Marker2D::_edit_get_rect() const
{
	real_t extents = get_gizmo_extents();
	return Rect2(Point2(-extents, -extents), Size2(extents * 2, extents * 2));
}

bool Marker2D::_edit_use_rect() const { return false; }
#endif // DEBUG_ENABLED

void Marker2D::_notification(int p_what)
{
	switch (p_what) {
	case NOTIFICATION_DRAW: {
		if (!is_inside_tree()) {
			break;
		}
		if (Engine::is_editor_hint()) {
			_draw_cross();
		}
	} break;
	}
}

real_t Marker2D::get_gizmo_extents() const { return gizmo_extents; }

Marker2D::Marker2D() { set_hide_clip_children(true); }

#include "servers/display/display_server.hh"

// ---------------------------------------------------------------------------
// RemoteTransform2D
// ---------------------------------------------------------------------------

class RemoteTransform2D : public Node2D
{
	NodePath remote_node;

	bool use_global_coordinates = true;
	bool update_remote_position = true;
	bool update_remote_rotation = true;
	bool update_remote_scale = true;

	void _update_remote();
	void _update_cache();

protected:

public:
	NodePath get_remote_node() const;

	void set_use_global_coordinates(const bool p_enable);
	bool get_use_global_coordinates() const;

	void set_update_position(const bool p_update);
	bool get_update_position() const;

	void set_update_rotation(const bool p_update);
	bool get_update_rotation() const;

	void set_update_scale(const bool p_update);
	bool get_update_scale() const;

	void force_update_cache();

	PackedStringArray get_configuration_warnings() const override;

	RemoteTransform2D();
};

NodePath RemoteTransform2D::get_remote_node() const { return remote_node; }

void RemoteTransform2D::set_use_global_coordinates(const bool p_enable)
{
	if (use_global_coordinates == p_enable) {
		return;
	}

	use_global_coordinates = p_enable;
	set_notify_transform(use_global_coordinates);
	set_notify_local_transform(!use_global_coordinates);
	_update_remote();
}

bool RemoteTransform2D::get_use_global_coordinates() const { return use_global_coordinates; }

void RemoteTransform2D::set_update_position(const bool p_update)
{
	if (update_remote_position == p_update) {
		return;
	}
	update_remote_position = p_update;
	_update_remote();
}

bool RemoteTransform2D::get_update_position() const { return update_remote_position; }

void RemoteTransform2D::set_update_rotation(const bool p_update)
{
	if (update_remote_rotation == p_update) {
		return;
	}
	update_remote_rotation = p_update;
	_update_remote();
}

bool RemoteTransform2D::get_update_rotation() const { return update_remote_rotation; }

void RemoteTransform2D::set_update_scale(const bool p_update)
{
	if (update_remote_scale == p_update) {
		return;
	}
	update_remote_scale = p_update;
	_update_remote();
}

bool RemoteTransform2D::get_update_scale() const { return update_remote_scale; }

void RemoteTransform2D::force_update_cache() { _update_cache(); }

PackedStringArray RemoteTransform2D::get_configuration_warnings() const { return PackedStringArray(); }

RemoteTransform2D::RemoteTransform2D()
{
	set_notify_transform(use_global_coordinates);
	set_notify_local_transform(!use_global_coordinates);
	set_hide_clip_children(true);
}

void RemoteTransform2D::_update_remote() {}

void RemoteTransform2D::_update_cache() {}

#include "servers/display/display_server.hh"

#include "servers/display/display_server.hh"

// ---------------------------------------------------------------------------
// VisibleOnScreenNotifier2D
// ---------------------------------------------------------------------------

#ifdef TOOLS_ENABLED
void VisibleOnScreenNotifier2D::_edit_set_rect(const Rect2& p_edit_rect) { set_rect(p_edit_rect); }
#endif // TOOLS_ENABLED

#ifdef DEBUG_ENABLED
Rect2 VisibleOnScreenNotifier2D::_edit_get_rect() const { return rect; }

bool VisibleOnScreenNotifier2D::_edit_use_rect() const { return show_rect; }
#endif // DEBUG_ENABLED

void VisibleOnScreenNotifier2D::set_rect(const Rect2& p_rect)
{
	rect = p_rect;
	queue_redraw();
}

Rect2 VisibleOnScreenNotifier2D::get_rect() const { return rect; }

void VisibleOnScreenNotifier2D::set_show_rect(bool p_show_rect)
{
	show_rect = p_show_rect;
	queue_redraw();
}

bool VisibleOnScreenNotifier2D::is_showing_rect() const { return show_rect; }

bool VisibleOnScreenNotifier2D::is_on_screen() const { return on_screen; }

void VisibleOnScreenNotifier2D::set_enabler_enabled(bool p_enabled)
{
	enabler_enabled = p_enabled;
	if (enabler_enabled && is_inside_tree()) {
		_update_enable_mode(on_screen);
	}
}

void VisibleOnScreenNotifier2D::set_enable_mode(EnableMode p_mode)
{
	enable_mode = p_mode;
	if (enabler_enabled && is_inside_tree()) {
		_update_enable_mode(on_screen);
	}
}

void VisibleOnScreenNotifier2D::set_enable_node_path(const NodePath& p_path)
{
	enable_node_path = p_path;
}

void VisibleOnScreenNotifier2D::_visibility_enter()
{
	on_screen = true;
	if (enabler_enabled) {
		_update_enable_mode(true);
	}
}

void VisibleOnScreenNotifier2D::_visibility_exit()
{
	on_screen = false;
	if (enabler_enabled) {
		_update_enable_mode(false);
	}
}

void VisibleOnScreenNotifier2D::_update_enable_mode(bool p_enable)
{
	if (Engine::is_editor_hint()) {
		return;
	}
	Node* node = get_node_or_null(enable_node_path);
	if (!node) {
		return;
	}
	if (p_enable) {
		switch (enable_mode) {
		case ENABLE_MODE_INHERIT:
			node->set_process_mode(PROCESS_MODE_INHERIT);
			break;
		case ENABLE_MODE_ALWAYS:
			node->set_process_mode(PROCESS_MODE_ALWAYS);
			break;
		case ENABLE_MODE_WHEN_PAUSED:
			node->set_process_mode(PROCESS_MODE_WHEN_PAUSED);
			break;
		}
	}
	else {
		node->set_process_mode(PROCESS_MODE_DISABLED);
	}
}

void VisibleOnScreenNotifier2D::_notification(int p_what)
{
	switch (p_what) {
	case NOTIFICATION_ENTER_TREE:
	case NOTIFICATION_EXIT_TREE: {
		on_screen = false;
	} break;
	}
}

VisibleOnScreenNotifier2D::VisibleOnScreenNotifier2D(bool p_enabler) : enabler_enabled(p_enabler)
{
	rect = Rect2(-10, -10, 20, 20);
	set_hide_clip_children(true);
}

#include "servers/display/display_server.hh"

// ---------------------------------------------------------------------------
// AudioListener2D
// ---------------------------------------------------------------------------

void AudioListener2D::_notification(int p_what)
{
	switch (p_what) {
	case NOTIFICATION_ENTER_TREE: {
		if (!is_part_of_edited_scene() && current) {
			make_current();
		}
	} break;

	case NOTIFICATION_EXIT_TREE: {
		if (!is_part_of_edited_scene()) {
			if (is_current()) {
				clear_current();
				current = true; // Keep it true.
			}
			else {
				current = false;
			}
		}
	} break;
	}
}

void AudioListener2D::make_current()
{
	current = true;
	if (!is_inside_tree()) {
		return;
	}
	get_viewport()->_audio_listener_2d_set(this);
}

void AudioListener2D::clear_current()
{
	current = false;
	if (!is_inside_tree()) {
		return;
	}
	get_viewport()->_audio_listener_2d_remove(this);
}

bool AudioListener2D::is_current() const
{
	if (is_inside_tree() && !is_part_of_edited_scene()) {
		return get_viewport()->get_audio_listener_2d() == this;
	}
	else {
		return current;
	}
}

AudioListener2D::AudioListener2D() { set_hide_clip_children(true); }

// ---------------------------------------------------------------------------
// AudioStreamPlayer2D
// ---------------------------------------------------------------------------

#ifndef DISABLE_DEPRECATED

#include "servers/display/display_server.hh"

bool AudioStreamPlayer2D::_is_autoplay_enabled_bind_compat_86907() { return is_autoplay_enabled(); }

void AudioStreamPlayer2D::_bind_compatibility_methods() {}

#endif // DISABLE_DEPRECATED
#include "servers/display/display_server.hh"
#include "servers/display/display_server.hh"
#include "servers/display/display_server.hh"
#include "servers/display/display_server.hh"

#ifndef PHYSICS_2D_DISABLED
#include "servers/display/display_server.hh"
#endif // PHYSICS_2D_DISABLED

void AudioStreamPlayer2D::_notification(int p_what)
{
	internal->notification(p_what);

	switch (p_what) {
	case NOTIFICATION_ENTER_TREE: {
		AudioServer::add_listener_changed_callback(_listener_changed_cb, this);
	} break;

	case NOTIFICATION_EXIT_TREE: {
		AudioServer::remove_listener_changed_callback(_listener_changed_cb, this);
	} break;

	case NOTIFICATION_INTERNAL_PHYSICS_PROCESS: {
		// Update anything related to position first, if possible of course.
		if (setplay.get() > 0 ||
			(internal->active.is_set() &&
				last_mix_count != AudioServer::get_mix_count()) ||
			force_update_panning) {
			force_update_panning = false;
			_update_panning();
		}

		if (setplayback.is_valid() && setplay.get() >= 0) {
			internal->active.set();
			AudioServer::start_playback_stream(setplayback, _get_actual_bus(),
				volume_vector, setplay.get(), internal->pitch_scale);
			setplayback.unref();
			setplay.set(-1);
		}

		if (!internal->stream_playbacks.is_empty() && internal->active.is_set()) {
			internal->process();
		}
		internal->ensure_playback_limit();
	} break;
	}
}

// Interacts with PhysicsServer2D, so can only be called during _physics_process
void AudioStreamPlayer2D::_update_panning()
{
	if (!internal->active.is_set() || internal->stream.is_null()) {
		return;
	}

	Ref<World2D> world_2d = get_world_2d();
	ERR_FAIL_COND(world_2d.is_null());

	Vector2 global_pos = get_global_position();

	HashSet<Viewport*> viewports(world_2d->get_viewports());

	volume_vector.resize(4);
	volume_vector.write[0] = AudioFrame(0, 0);
	volume_vector.write[1] = AudioFrame(0, 0);
	volume_vector.write[2] = AudioFrame(0, 0);
	volume_vector.write[3] = AudioFrame(0, 0);

	String actual_bus = _get_actual_bus();

	for (Viewport* vp : viewports) {
		if (!vp->is_audio_listener_2d()) {
			continue;
		}
		// compute matrix to convert to screen
		Vector2 screen_size = vp->get_visible_rect().size;
		Vector2 listener_in_global;
		Vector2 relative_to_listener;

		// screen in global is used for attenuation
		AudioListener2D* listener = vp->get_audio_listener_2d();
		Transform2D full_canvas_transform =
			vp->get_global_canvas_transform() * vp->get_canvas_transform();
		if (listener) {
			listener_in_global = listener->get_global_position();
			relative_to_listener =
				(global_pos - listener_in_global).rotated(-listener->get_global_rotation());
			relative_to_listener *=
				full_canvas_transform
					.get_scale(); // Default listener scales with canvas size, do the same here.
		}
		else {
			listener_in_global = full_canvas_transform.affine_inverse().xform(screen_size * 0.5);
			relative_to_listener = full_canvas_transform.xform(global_pos) - screen_size * 0.5;
		}

		float dist =
			global_pos.distance_to(listener_in_global); // Distance to listener, or screen if none.

		if (dist > max_distance) {
			continue; // Can't hear this sound in this viewport.
		}

		float multiplier = Math::pow(1.0f - dist / max_distance, attenuation);
		multiplier *= Math::db_to_linear(internal->volume_db); // Also apply player volume!

		float pan = relative_to_listener.x / screen_size.x;
		// Don't let the panning effect extend (too far) beyond the screen.
		pan = CLAMP(pan, -1, 1);

		// Bake in a constant factor here to allow the project setting defaults for 2d and 3d to be
		// normalized to 1.0.
		pan *= panning_strength * cached_global_panning_strength * 0.5f;

		pan = CLAMP(pan + 0.5, 0.0, 1.0);

		float l = 1.0 - pan;
		float r = pan;

		const AudioFrame& prev_sample = volume_vector[0];
		AudioFrame new_sample = AudioFrame(l, r) * multiplier;

		volume_vector.write[0] =
			AudioFrame(MAX(prev_sample[0], new_sample[0]), MAX(prev_sample[1], new_sample[1]));
	}

	for (const Ref<AudioStreamPlayback>& playback : internal->stream_playbacks) {
		AudioServer::set_playback_bus_exclusive(
			playback, actual_bus, volume_vector);
	}

	for (const Ref<AudioStreamPlayback>& playback : internal->stream_playbacks) {
		AudioServer::set_playback_pitch_scale(playback, internal->pitch_scale);
		if (playback->get_is_sample() && playback->get_sample_playback().is_valid()) {
			Ref<AudioSamplePlayback> sample_playback = playback->get_sample_playback();
			AudioServer::update_sample_playback_pitch_scale(
				sample_playback, internal->pitch_scale);
		}
	}

	last_mix_count = AudioServer::get_mix_count();
}

void AudioStreamPlayer2D::set_stream(Ref<AudioStream> p_stream) { internal->set_stream(p_stream); }

Ref<AudioStream> AudioStreamPlayer2D::get_stream() const { return internal->stream; }

void AudioStreamPlayer2D::set_volume_db(float p_volume)
{
	ERR_FAIL_COND_MSG(Math::is_nan(p_volume), "Volume can't be set to NaN.");
	internal->volume_db = p_volume;
}

float AudioStreamPlayer2D::get_volume_db() const { return internal->volume_db; }

void AudioStreamPlayer2D::set_volume_linear(float p_volume)
{
	set_volume_db(Math::linear_to_db(p_volume));
}

float AudioStreamPlayer2D::get_volume_linear() const { return Math::db_to_linear(get_volume_db()); }

void AudioStreamPlayer2D::set_pitch_scale(float p_pitch_scale)
{
	internal->set_pitch_scale(p_pitch_scale);
}

float AudioStreamPlayer2D::get_pitch_scale() const { return internal->pitch_scale; }

void AudioStreamPlayer2D::play(float p_from_pos)
{
	Ref<AudioStreamPlayback> stream_playback = internal->play_basic();
	if (stream_playback.is_null()) {
		return;
	}
	setplayback = stream_playback;
	setplay.set(p_from_pos);

	// Sample handling.
	if (stream_playback->get_is_sample() && stream_playback->get_sample_playback().is_valid()) {
		Ref<AudioSamplePlayback> sample_playback = stream_playback->get_sample_playback();
		sample_playback->offset = p_from_pos;
		sample_playback->bus = _get_actual_bus();

		AudioServer::start_sample_playback(sample_playback);
	}
}

void AudioStreamPlayer2D::seek(float p_seconds) { internal->seek(p_seconds); }

void AudioStreamPlayer2D::stop()
{
	setplay.set(-1);
	internal->stop_basic();
}

bool AudioStreamPlayer2D::is_playing() const
{
	if (setplay.get() >= 0) {
		return true; // play() has been called this frame, but no playback exists just yet.
	}
	return internal->is_playing();
}

float AudioStreamPlayer2D::get_playback_position()
{
	if (setplay.get() >= 0) {
		return setplay.get(); // play() has been called this frame, but no playback exists just yet.
	}
	return internal->get_playback_position();
}

void AudioStreamPlayer2D::set_bus(const String& p_bus)
{
	internal->bus = p_bus; // This will be pushed to the audio server during the next physics
						   // timestep, which is fast enough.
}

String AudioStreamPlayer2D::get_bus() const { return internal->get_bus(); }

void AudioStreamPlayer2D::set_autoplay(bool p_enable) { internal->autoplay = p_enable; }

bool AudioStreamPlayer2D::is_autoplay_enabled() const { return internal->autoplay; }

void AudioStreamPlayer2D::_set_playing(bool p_enable) { internal->set_playing(p_enable); }

void AudioStreamPlayer2D::set_max_distance(float p_pixels)
{
	ERR_FAIL_COND(p_pixels <= 0.0);
	max_distance = p_pixels;
}

float AudioStreamPlayer2D::get_max_distance() const { return max_distance; }

void AudioStreamPlayer2D::set_attenuation(float p_curve) { attenuation = p_curve; }

float AudioStreamPlayer2D::get_attenuation() const { return attenuation; }

void AudioStreamPlayer2D::set_area_mask(uint32_t p_mask) { area_mask = p_mask; }

uint32_t AudioStreamPlayer2D::get_area_mask() const { return area_mask; }

void AudioStreamPlayer2D::set_stream_paused(bool p_pause) { internal->set_stream_paused(p_pause); }

bool AudioStreamPlayer2D::get_stream_paused() const { return internal->get_stream_paused(); }

bool AudioStreamPlayer2D::has_stream_playback() { return internal->has_stream_playback(); }

Ref<AudioStreamPlayback> AudioStreamPlayer2D::get_stream_playback()
{
	return internal->get_stream_playback();
}

void AudioStreamPlayer2D::set_max_polyphony(int p_max_polyphony)
{
	internal->set_max_polyphony(p_max_polyphony);
}

int AudioStreamPlayer2D::get_max_polyphony() const { return internal->max_polyphony; }

void AudioStreamPlayer2D::set_panning_strength(float p_panning_strength)
{
	ERR_FAIL_COND_MSG(p_panning_strength < 0, "Panning strength must be a positive number.");
	panning_strength = p_panning_strength;
}

float AudioStreamPlayer2D::get_panning_strength() const { return panning_strength; }

AudioServer::PlaybackType AudioStreamPlayer2D::get_playback_type() const
{
	return internal->get_playback_type();
}

void AudioStreamPlayer2D::set_playback_type(AudioServer::PlaybackType p_playback_type)
{
	internal->set_playback_type(p_playback_type);
}

AudioStreamPlayer2D::AudioStreamPlayer2D() { internal = memnew(AudioStreamPlayerInternal); }

AudioStreamPlayer2D::~AudioStreamPlayer2D()
{
	if (internal) {
		memdelete(internal);
		internal = nullptr;
	}
}

String AudioStreamPlayer2D::_get_actual_bus()
{
	return internal ? internal->get_bus() : SceneString(Master);
}

#include "servers/display/display_server.hh"

// ---------------------------------------------------------------------------
// CPUParticles2D
// ---------------------------------------------------------------------------

#ifndef DISABLE_DEPRECATED
#include "servers/display/display_server.hh"
#include "servers/display/display_server.hh"

class RandomNumberGenerator;

class CPUParticles2D : public Node2D
{
public:
	enum DrawOrder
	{
		DRAW_ORDER_INDEX,
		DRAW_ORDER_LIFETIME,
	};

	enum Parameter
	{
		PARAM_INITIAL_LINEAR_VELOCITY,
		PARAM_ANGULAR_VELOCITY,
		PARAM_ORBIT_VELOCITY,
		PARAM_LINEAR_ACCEL,
		PARAM_RADIAL_ACCEL,
		PARAM_TANGENTIAL_ACCEL,
		PARAM_DAMPING,
		PARAM_ANGLE,
		PARAM_SCALE,
		PARAM_HUE_VARIATION,
		PARAM_ANIM_SPEED,
		PARAM_ANIM_OFFSET,
		PARAM_MAX
	};

	enum ParticleFlags
	{
		PARTICLE_FLAG_ALIGN_Y_TO_VELOCITY,
		PARTICLE_FLAG_ROTATE_Y,	 // Unused, but exposed for consistency with 3D.
		PARTICLE_FLAG_DISABLE_Z, // Unused, but exposed for consistency with 3D.
		PARTICLE_FLAG_MAX
	};

	enum EmissionShape
	{
		EMISSION_SHAPE_POINT,
		EMISSION_SHAPE_SPHERE,
		EMISSION_SHAPE_SPHERE_SURFACE,
		EMISSION_SHAPE_RECTANGLE,
		EMISSION_SHAPE_POINTS,
		EMISSION_SHAPE_DIRECTED_POINTS,
		EMISSION_SHAPE_RING,
		EMISSION_SHAPE_MAX,
	};

private:
	bool emitting = false;
	bool active = false;

	using Particle = FlatTuple<Transform2D, Color, FixedArray<real_t, 4>, real_t, Vector2, bool, real_t, real_t, real_t, real_t, Color, double, double, Color, uint32_t>;

	double time = 0.0;
	double frame_remainder = 0.0;
	int cycle = 0;
	bool do_redraw = false;

	RID mesh;
	RID multimesh;

	Vector<Particle> particles;
	Vector<float> particle_data;
	Vector<int> particle_order;

	bool one_shot = false;

	double lifetime = 1.0;
	double pre_process_time = 0.0;
	real_t _request_process_time = 0.0;
	real_t _request_process_time_residual = 0.0;
	real_t explosiveness_ratio = 0.0;
	real_t randomness_ratio = 0.0;
	double lifetime_randomness = 0.0;
	double speed_scale = 1.0;
	bool local_coords = false;
	int fixed_fps = 0;
	bool fractional_delta = true;
	uint32_t seed = 0;
	bool use_fixed_seed = false;

	Transform2D inv_emission_transform;

#ifdef TOOLS_ENABLED
	bool show_gizmos = false;
#endif

	DrawOrder draw_order = DRAW_ORDER_INDEX;

	Ref<Texture2D> texture;

	Vector2 direction = Vector2(1, 0);
	real_t spread = 45.0;

	real_t parameters_min[PARAM_MAX] = {};
	real_t parameters_max[PARAM_MAX] = {};

	Ref<Curve> curve_parameters[PARAM_MAX];
	Color color;
	Ref<Gradient> color_ramp;
	Ref<Gradient> color_initial_ramp;

	bool particle_flags[PARTICLE_FLAG_MAX];

	EmissionShape emission_shape = EMISSION_SHAPE_POINT;
	real_t emission_sphere_radius = 1.0;
	Vector2 emission_rect_extents = Vector2(1, 1);
	Vector<Vector2> emission_points;
	Vector<Vector2> emission_normals;
	Vector<Color> emission_colors;
	real_t emission_ring_inner_radius = 0.8;
	real_t emission_ring_radius = 1.0;

	Ref<Curve> scale_curve_x;
	Ref<Curve> scale_curve_y;
	bool split_scale = false;

	Vector2 gravity = Vector2(0, 980);

	Ref<RandomNumberGenerator> rng;

	void _update_internal();
	void _particles_process(double p_delta);
	void _update_particle_data_buffer();
	void _set_emitting();

	Mutex update_mutex;

	bool interpolated_follow = false;
	Transform2D global_xform_curr;
	Transform2D global_xform_prev;

	void _update_render_thread();

	void _update_mesh_texture();

	void _set_do_redraw(bool p_do_redraw);

	void _texture_changed();

	void _refresh_interpolation_state();

protected:
#ifdef TOOLS_ENABLED
	void _draw_emission_gizmo();
#endif

#ifndef DISABLE_DEPRECATED
	void _restart_bind_compat_92089();
	void _request_particles_process_bind_compat_109142(real_t p_time);
	static void _bind_compatibility_methods();
#endif

public:
	void set_emitting(bool p_emitting);
	void set_amount(int p_amount);
	void set_lifetime(double p_lifetime);
	void set_one_shot(bool p_one_shot);
	void set_pre_process_time(double p_time);
	void set_explosiveness_ratio(real_t p_ratio);
	void set_randomness_ratio(real_t p_ratio);
	void set_lifetime_randomness(double p_random);
	void set_use_local_coordinates(bool p_enable);
	void set_speed_scale(double p_scale);

	bool is_emitting() const;
	int get_amount() const;
	double get_lifetime() const;
	bool get_one_shot() const;
	double get_pre_process_time() const;
	real_t get_explosiveness_ratio() const;
	real_t get_randomness_ratio() const;
	double get_lifetime_randomness() const;
	bool get_use_local_coordinates() const;
	double get_speed_scale() const;

	void set_fixed_fps(int p_count);
	int get_fixed_fps() const;

	void set_fractional_delta(bool p_enable);
	bool get_fractional_delta() const;

	void set_draw_order(DrawOrder p_order);
	DrawOrder get_draw_order() const;

	void set_texture(const Ref<Texture2D>& p_texture);
	Ref<Texture2D> get_texture() const;

	void set_use_fixed_seed(bool p_use_fixed_seed);
	bool get_use_fixed_seed() const;

	void set_seed(uint32_t p_seed);
#ifdef TOOLS_ENABLED
	void set_show_gizmos(bool p_show_gizmos);
#endif
	uint32_t get_seed() const;

	void request_particles_process(
		real_t p_requested_process_time, real_t p_requested_process_time_residual = 0.);

	void set_direction(Vector2 p_direction);
	Vector2 get_direction() const;

	void set_spread(real_t p_spread);
	real_t get_spread() const;

	real_t get_param_min(Parameter p_param) const;

	real_t get_param_max(Parameter p_param) const;

	Ref<Curve> get_param_curve(Parameter p_param) const;

	void set_color(const Color& p_color);
	Color get_color() const;

	void set_color_ramp(const Ref<Gradient>& p_ramp);
	Ref<Gradient> get_color_ramp() const;

	void set_color_initial_ramp(const Ref<Gradient>& p_ramp);
	Ref<Gradient> get_color_initial_ramp() const;

	void set_particle_flag(ParticleFlags p_particle_flag, bool p_enable);
	bool get_particle_flag(ParticleFlags p_particle_flag) const;

	void set_emission_shape(EmissionShape p_shape);
	void set_emission_sphere_radius(real_t p_radius);
	void set_emission_rect_extents(Vector2 p_extents);
	void set_emission_points(const Vector<Vector2>& p_points);
	void set_emission_normals(const Vector<Vector2>& p_normals);
	void set_emission_colors(const Vector<Color>& p_colors);
	void set_emission_ring_inner_radius(real_t p_inner_radius);
	void set_emission_ring_radius(real_t p_ring_radius);
	void set_scale_curve_x(Ref<Curve> p_scale_curve);
	void set_scale_curve_y(Ref<Curve> p_scale_curve);
	void set_split_scale(bool p_split_scale);

	EmissionShape get_emission_shape() const;
	real_t get_emission_sphere_radius() const;
	Vector2 get_emission_rect_extents() const;
	Vector<Vector2> get_emission_points() const;
	Vector<Vector2> get_emission_normals() const;
	Vector<Color> get_emission_colors() const;
	real_t get_emission_ring_inner_radius() const;
	real_t get_emission_ring_radius() const;
	Ref<Curve> get_scale_curve_x() const;
	Ref<Curve> get_scale_curve_y() const;
	bool get_split_scale();

	void set_gravity(const Vector2& p_gravity);
	Vector2 get_gravity() const;

	PackedStringArray get_configuration_warnings() const override;

	void restart(bool p_keep_seed = false);

	void convert_from_particles(Node* p_particles);

	CPUParticles2D() = default;
	~CPUParticles2D();
};

void CPUParticles2D::_restart_bind_compat_92089() { restart(false); }

void CPUParticles2D::_request_particles_process_bind_compat_109142(real_t p_time)
{
	request_particles_process(p_time, 0.);
}

void CPUParticles2D::_bind_compatibility_methods() {}

#endif // DISABLE_DEPRECATED

#include "servers/display/display_server.hh"
#include "servers/display/display_server.hh"

void CPUParticles2D::set_emitting(bool p_emitting)
{
	if (emitting == p_emitting) {
		return;
	}

	if (p_emitting && !use_fixed_seed && one_shot) {
		set_seed(Math::rand());
	}

	emitting = p_emitting;
	if (emitting) {
		_set_emitting();
	}
}

void CPUParticles2D::_set_emitting()
{
	active = true;
	set_process_internal(true);
	// first update before rendering to avoid one frame delay after emitting starts
	if (time == 0) {
		_update_internal();
	}
}

void CPUParticles2D::set_amount(int p_amount)
{
	ERR_FAIL_COND_MSG(p_amount < 1, "Amount of particles must be greater than 0.");

	particles.resize(p_amount);
	{
		Particle* w = particles.ptrw();

		for (int i = 0; i < p_amount; i++) {
			tuple_get<5>(w[i]) = false;
		}
	}

	particle_data.resize((8 + 4 + 4) * p_amount);
	Renderer::multimesh_allocate_data(
		multimesh, p_amount, RSE::MULTIMESH_TRANSFORM_2D, true, true);

	particle_order.resize(p_amount);
}

void CPUParticles2D::set_lifetime(double p_lifetime)
{
	ERR_FAIL_COND_MSG(p_lifetime <= 0, "Particles lifetime must be greater than 0.");
	lifetime = p_lifetime;
}

void CPUParticles2D::set_one_shot(bool p_one_shot) { one_shot = p_one_shot; }

void CPUParticles2D::set_pre_process_time(double p_time) { pre_process_time = p_time; }

void CPUParticles2D::set_explosiveness_ratio(real_t p_ratio) { explosiveness_ratio = p_ratio; }

void CPUParticles2D::set_randomness_ratio(real_t p_ratio) { randomness_ratio = p_ratio; }

void CPUParticles2D::set_lifetime_randomness(double p_random) { lifetime_randomness = p_random; }

void CPUParticles2D::set_speed_scale(double p_scale) { speed_scale = p_scale; }

bool CPUParticles2D::is_emitting() const { return emitting; }

int CPUParticles2D::get_amount() const { return particles.size(); }

double CPUParticles2D::get_lifetime() const { return lifetime; }

bool CPUParticles2D::get_one_shot() const { return one_shot; }

double CPUParticles2D::get_pre_process_time() const { return pre_process_time; }

real_t CPUParticles2D::get_explosiveness_ratio() const { return explosiveness_ratio; }

real_t CPUParticles2D::get_randomness_ratio() const { return randomness_ratio; }

double CPUParticles2D::get_lifetime_randomness() const { return lifetime_randomness; }

bool CPUParticles2D::get_use_local_coordinates() const { return local_coords; }

double CPUParticles2D::get_speed_scale() const { return speed_scale; }

void CPUParticles2D::set_draw_order(DrawOrder p_order) { draw_order = p_order; }

CPUParticles2D::DrawOrder CPUParticles2D::get_draw_order() const { return draw_order; }

void CPUParticles2D::_refresh_interpolation_state()
{
	if (!is_inside_tree()) {
		return;
	}

	// The logic for whether to do an interpolated follow.
	// This is rather complex, but basically:
	// If project setting interpolation is ON and this particle system is in global mode,
	// we will follow the INTERPOLATED position rather than the actual position.
	// This is so that particles aren't generated AHEAD of the interpolated parent.
	bool follow = !local_coords && SceneTree::is_physics_interpolation_enabled();

	if (follow == interpolated_follow) {
		return;
	}

	interpolated_follow = follow;

	set_physics_process_internal(interpolated_follow);
}

Ref<Texture2D> CPUParticles2D::get_texture() const { return texture; }

void CPUParticles2D::set_fixed_fps(int p_count) { fixed_fps = p_count; }

int CPUParticles2D::get_fixed_fps() const { return fixed_fps; }

void CPUParticles2D::set_fractional_delta(bool p_enable) { fractional_delta = p_enable; }

bool CPUParticles2D::get_fractional_delta() const { return fractional_delta; }

void CPUParticles2D::restart(bool p_keep_seed)
{
	time = 0;
	frame_remainder = 0;
	cycle = 0;
	emitting = false;

	{
		int pc = particles.size();
		Particle* w = particles.ptrw();

		for (int i = 0; i < pc; i++) {
			tuple_get<5>(w[i]) = false;
		}
	}
	if (!p_keep_seed && !use_fixed_seed) {
		seed = Math::rand();
	}

	emitting = true;
	_set_emitting();
}

void CPUParticles2D::set_direction(Vector2 p_direction) { direction = p_direction; }

Vector2 CPUParticles2D::get_direction() const { return direction; }

void CPUParticles2D::set_spread(real_t p_spread) { spread = p_spread; }

real_t CPUParticles2D::get_spread() const { return spread; }

real_t CPUParticles2D::get_param_min(Parameter p_param) const
{
	ERR_FAIL_INDEX_V(p_param, PARAM_MAX, 0);

	return parameters_min[p_param];
}

real_t CPUParticles2D::get_param_max(Parameter p_param) const
{
	ERR_FAIL_INDEX_V(p_param, PARAM_MAX, 0);

	return parameters_max[p_param];
}

static void _adjust_curve_range_2d(const Ref<Curve>& p_curve, real_t p_min, real_t p_max)
{
	Ref<Curve> curve = p_curve;
	if (curve.is_null()) {
		return;
	}

	curve->ensure_default_setup(p_min, p_max);
}

Ref<Curve> CPUParticles2D::get_param_curve(Parameter p_param) const
{
	ERR_FAIL_INDEX_V(p_param, PARAM_MAX, Ref<Curve>());

	return curve_parameters[p_param];
}

void CPUParticles2D::set_color(const Color& p_color) { color = p_color; }

Color CPUParticles2D::get_color() const { return color; }

void CPUParticles2D::set_color_ramp(const Ref<Gradient>& p_ramp) { color_ramp = p_ramp; }

Ref<Gradient> CPUParticles2D::get_color_ramp() const { return color_ramp; }

void CPUParticles2D::set_color_initial_ramp(const Ref<Gradient>& p_ramp)
{
	color_initial_ramp = p_ramp;
}

Ref<Gradient> CPUParticles2D::get_color_initial_ramp() const { return color_initial_ramp; }

void CPUParticles2D::set_particle_flag(ParticleFlags p_particle_flag, bool p_enable)
{
	ERR_FAIL_INDEX(p_particle_flag, PARTICLE_FLAG_MAX);
	particle_flags[p_particle_flag] = p_enable;
}

bool CPUParticles2D::get_particle_flag(ParticleFlags p_particle_flag) const
{
	ERR_FAIL_INDEX_V(p_particle_flag, PARTICLE_FLAG_MAX, false);
	return particle_flags[p_particle_flag];
}

void CPUParticles2D::set_emission_points(const Vector<Vector2>& p_points)
{
	emission_points = p_points;
}

void CPUParticles2D::set_emission_normals(const Vector<Vector2>& p_normals)
{
	emission_normals = p_normals;
}

void CPUParticles2D::set_emission_colors(const Vector<Color>& p_colors)
{
	emission_colors = p_colors;
}

void CPUParticles2D::set_emission_ring_inner_radius(real_t p_inner_radius)
{
	emission_ring_inner_radius = p_inner_radius;
}

void CPUParticles2D::set_emission_ring_radius(real_t p_ring_radius)
{
	emission_ring_radius = p_ring_radius;
}

real_t CPUParticles2D::get_emission_sphere_radius() const { return emission_sphere_radius; }

Vector2 CPUParticles2D::get_emission_rect_extents() const { return emission_rect_extents; }

Vector<Vector2> CPUParticles2D::get_emission_points() const { return emission_points; }

Vector<Vector2> CPUParticles2D::get_emission_normals() const { return emission_normals; }

Vector<Color> CPUParticles2D::get_emission_colors() const { return emission_colors; }

real_t CPUParticles2D::get_emission_ring_inner_radius() const { return emission_ring_inner_radius; }

real_t CPUParticles2D::get_emission_ring_radius() const { return emission_ring_radius; }

CPUParticles2D::EmissionShape CPUParticles2D::get_emission_shape() const { return emission_shape; }

void CPUParticles2D::set_gravity(const Vector2& p_gravity) { gravity = p_gravity; }

Vector2 CPUParticles2D::get_gravity() const { return gravity; }

void CPUParticles2D::set_scale_curve_x(Ref<Curve> p_scale_curve) { scale_curve_x = p_scale_curve; }

void CPUParticles2D::set_scale_curve_y(Ref<Curve> p_scale_curve) { scale_curve_y = p_scale_curve; }

Ref<Curve> CPUParticles2D::get_scale_curve_x() const { return scale_curve_x; }

Ref<Curve> CPUParticles2D::get_scale_curve_y() const { return scale_curve_y; }

bool CPUParticles2D::get_split_scale() { return split_scale; }

void CPUParticles2D::set_use_fixed_seed(bool p_use_fixed_seed)
{
	if (p_use_fixed_seed == use_fixed_seed) {
		return;
	}
	use_fixed_seed = p_use_fixed_seed;
}

bool CPUParticles2D::get_use_fixed_seed() const { return use_fixed_seed; }

void CPUParticles2D::set_seed(uint32_t p_seed) { seed = p_seed; }

uint32_t CPUParticles2D::get_seed() const { return seed; }

void CPUParticles2D::request_particles_process(
	real_t p_request_process_time, real_t p_request_process_time_residual)
{
	_request_process_time = p_request_process_time;
	_request_process_time_residual = p_request_process_time_residual;
	_update_internal();
}

static uint32_t idhash(uint32_t x)
{
	x = ((x >> uint32_t(16)) ^ x) * uint32_t(0x45d9f3b);
	x = ((x >> uint32_t(16)) ^ x) * uint32_t(0x45d9f3b);
	x = (x >> uint32_t(16)) ^ x;
	return x;
}

static real_t rand_from_seed(uint32_t& seed)
{
	int k;
	int s = int(seed);
	if (s == 0) {
		s = 305420679;
	}
	k = s / 127773;
	s = 16807 * (s - k * 127773) - 2836 * k;
	if (s < 0) {
		s += 2147483647;
	}
	seed = uint32_t(s);
	return (seed % uint32_t(65536)) / 65535.0;
}

void CPUParticles2D::_update_internal()
{
	if (particles.is_empty() || !is_visible_in_tree()) {
		_set_do_redraw(false);
		return;
	}

	// Change update mode?
	_refresh_interpolation_state();

	double delta = get_process_delta_time();
	if (!active && !emitting) {
		set_process_internal(false);
		_set_do_redraw(false);

		// reset variables
		time = 0;
		frame_remainder = 0;
		cycle = 0;
		return;
	}

	_set_do_redraw(true);
	{
		float todo = time == 0 ? pre_process_time : 0;
		todo = todo > _request_process_time ? todo : _request_process_time;
		todo = todo > _request_process_time_residual ? todo : _request_process_time_residual;

		if (todo > 0.0) {
			real_t frame_time;
			if (fixed_fps > 0) {
				frame_time = 1.0 / fixed_fps;
			}
			else {
				frame_time = 1.0 / 30.0;
			}

			float tmp_scale = speed_scale;
			// We need this otherwise the speed scale of the particle system influences the `todo`.
			speed_scale = 1.0;
			if (time == 0) {
				todo = pre_process_time;
				while (todo > 0.0) {
					_particles_process(frame_time > todo ? todo : frame_time);
					todo -= frame_time;
				}
			}
			if (_request_process_time > 0.0) {
				todo = _request_process_time;
				emitting = true;
				while (todo > 0.0) {
					_particles_process(frame_time > todo ? todo : frame_time);
					todo -= frame_time;
				}
			}
			if (_request_process_time_residual > 0.0) {
				emitting = false;
				todo = _request_process_time_residual;
				while (todo > 0.0) {
					_particles_process(frame_time > todo ? todo : frame_time);
					todo -= frame_time;
				}
			}
			speed_scale = tmp_scale;
		}
		_request_process_time = 0;
		_request_process_time_residual = 0;
	}
	double frame_time;
	if (fixed_fps > 0) {
		frame_time = 1.0 / fixed_fps;
	}
	else {
		frame_time = 1.0 / 30.0;
	}
	if (fixed_fps > 0) {
		double decr = frame_time;

		double ldelta = delta;
		if (ldelta > 0.1) { // avoid recursive stalls if fps goes below 10
			ldelta = 0.1;
		}
		else if (ldelta < 0.0) {
			ldelta = 0.0;
		}
		double todo = frame_remainder + ldelta;

		while (todo >= frame_time) {
			_particles_process(frame_time);
			todo -= decr;
		}
		frame_remainder = todo;

	}
	else {
		_particles_process(delta);
	}

	_update_particle_data_buffer();
}

void CPUParticles2D::_particles_process(double p_delta)
{
	p_delta *= speed_scale;

	int pcount = particles.size();
	Particle* w = particles.ptrw();

	Particle* parray = w;

	double prev_time = time;
	time += p_delta;
	if (time > lifetime) {
		time = Math::fmod(time, lifetime);
		cycle++;
		if (one_shot && cycle > 0) {
			set_emitting(false);
		}
	}

	Transform2D emission_xform;
	Transform2D velocity_xform;
	if (!local_coords) {
		if (!interpolated_follow) {
			emission_xform = get_global_transform();
		}
		else {
			TransformInterpolator::interpolate_transform_2d(global_xform_prev,
				global_xform_curr, emission_xform,
				Engine::get_physics_interpolation_fraction());
		}
		velocity_xform = emission_xform;
		velocity_xform[2] = Vector2();
	}

	double system_phase = time / lifetime;

	bool should_be_active = false;
	for (int i = 0; i < pcount; i++) {
		Particle& p = parray[i];

		if (!emitting && !tuple_get<5>(p)) {
			continue;
		}

		double local_delta = p_delta;

		// The phase is a ratio between 0 (birth) and 1 (end of life) for each particle.
		// While we use time in tests later on, for randomness we use the phase as done in the
		// original shader code, and we later multiply by lifetime to get the time.
		double restart_phase = double(i) / double(pcount);

		if (randomness_ratio > 0.0) {
			uint32_t _seed = cycle;
			if (restart_phase >= system_phase) {
				_seed -= uint32_t(1);
			}
			_seed *= uint32_t(pcount);
			_seed += uint32_t(i);
			double random = double(idhash(_seed) % uint32_t(65536)) / 65536.0;
			restart_phase += randomness_ratio * random * 1.0 / double(pcount);
		}

		restart_phase *= (1.0 - explosiveness_ratio);
		double restart_time = restart_phase * lifetime;
		bool restart = false;

		if (time > prev_time) {
			// restart_time >= prev_time is used so particles emit in the first frame they are
			// processed

			if (restart_time >= prev_time && restart_time < time) {
				restart = true;
				if (fractional_delta) {
					local_delta = time - restart_time;
				}
			}

		}
		else if (local_delta > 0.0) {
			if (restart_time >= prev_time) {
				restart = true;
				if (fractional_delta) {
					local_delta = lifetime - restart_time + time;
				}

			}
			else if (restart_time < time) {
				restart = true;
				if (fractional_delta) {
					local_delta = time - restart_time;
				}
			}
		}

		if (tuple_get<11>(p) * (1.0 - explosiveness_ratio) > tuple_get<12>(p)) {
			restart = true;
		}

		float tv = 0.0;

		if (restart) {
			if (!emitting) {
				tuple_get<5>(p) = false;
				continue;
			}
			tuple_get<5>(p) = true;

			real_t tex_angle = 1.0;
			if (curve_parameters[PARAM_ANGLE].is_valid()) {
				tex_angle = curve_parameters[PARAM_ANGLE]->sample(tv);
			}

			real_t tex_anim_offset = 1.0;
			if (curve_parameters[PARAM_ANGLE].is_valid()) {
				tex_anim_offset = curve_parameters[PARAM_ANGLE]->sample(tv);
			}

			tuple_get<14>(p) = seed + uint32_t(i) + i + cycle;
			rng->set_seed(tuple_get<14>(p));

			tuple_get<6>(p) = rng->randf();
			tuple_get<7>(p) = rng->randf();
			tuple_get<8>(p) = rng->randf();
			tuple_get<9>(p) = rng->randf();

			if (color_initial_ramp.is_valid()) {
				tuple_get<10>(p) = color_initial_ramp->get_color_at_offset(rng->randf());
			}
			else {
				tuple_get<10>(p) = Color(1, 1, 1, 1);
			}

			real_t angle1_rad =
				direction.angle() + Math::deg_to_rad((rng->randf() * 2.0 - 1.0) * spread);
			Vector2 rot = Vector2(Math::cos(angle1_rad), Math::sin(angle1_rad));
			tuple_get<4>(p) = rot * Math::lerp(parameters_min[PARAM_INITIAL_LINEAR_VELOCITY],
								   parameters_max[PARAM_INITIAL_LINEAR_VELOCITY], rng->randf());

			real_t base_angle = tex_angle * Math::lerp(parameters_min[PARAM_ANGLE],
												parameters_max[PARAM_ANGLE], tuple_get<6>(p));
			tuple_get<3>(p) = Math::deg_to_rad(base_angle);

			tuple_get<2>(p)[0] = 0.0; // unused
			tuple_get<2>(p)[1] = 0.0; // phase [0..1]
			tuple_get<2>(p)[2] =
				tex_anim_offset * Math::lerp(parameters_min[PARAM_ANIM_OFFSET],
									  parameters_max[PARAM_ANIM_OFFSET], tuple_get<9>(p));
			tuple_get<2>(p)[3] = (1.0 - rng->randf() * lifetime_randomness);
			tuple_get<0>(p) = Transform2D();
			tuple_get<11>(p) = 0;
			tuple_get<12>(p) = lifetime * tuple_get<2>(p)[3];
			tuple_get<13>(p) = Color(1, 1, 1, 1);

			switch (emission_shape) {
			case EMISSION_SHAPE_POINT: {
				// do none
			} break;
			case EMISSION_SHAPE_SPHERE: {
				real_t t = Math::TAU * rng->randf();
				real_t radius = emission_sphere_radius * rng->randf();
				tuple_get<0>(p)[2] = Vector2(Math::cos(t), Math::sin(t)) * radius;
			} break;
			case EMISSION_SHAPE_SPHERE_SURFACE: {
				real_t s = rng->randf(), t = Math::TAU * rng->randf();
				real_t radius = emission_sphere_radius * Math::sqrt(1.0 - s * s);
				tuple_get<0>(p)[2] = Vector2(Math::cos(t), Math::sin(t)) * radius;
			} break;
			case EMISSION_SHAPE_RECTANGLE: {
				tuple_get<0>(p)[2] = Vector2(rng->randf() * 2.0 - 1.0, rng->randf() * 2.0 - 1.0) *
								 emission_rect_extents;
			} break;
			case EMISSION_SHAPE_POINTS:
			case EMISSION_SHAPE_DIRECTED_POINTS: {
				int pc = emission_points.size();
				if (pc == 0) {
					break;
				}

				int random_idx = Math::rand() % pc;

				tuple_get<0>(p)[2] = emission_points.get(random_idx);

				if (emission_shape == EMISSION_SHAPE_DIRECTED_POINTS &&
					emission_normals.size() == pc) {
					Vector2 normal = emission_normals.get(random_idx);
					Transform2D m2;
					m2.columns[0] = normal;
					m2.columns[1] = normal.orthogonal();
					tuple_get<4>(p) = m2.basis_xform(tuple_get<4>(p));
				}

				if (emission_colors.size() == pc) {
					tuple_get<13>(p) = emission_colors.get(random_idx);
				}
			} break;
			case EMISSION_SHAPE_RING: {
				real_t t = Math::TAU * Math::randf();
				real_t outer_sq = emission_ring_radius * emission_ring_radius;
				real_t inner_sq = emission_ring_inner_radius * emission_ring_inner_radius;
				real_t radius = Math::sqrt(Math::randf() * (outer_sq - inner_sq) + inner_sq);
				tuple_get<0>(p)[2] = Vector2(Math::cos(t), Math::sin(t)) * radius;
			} break;
			case EMISSION_SHAPE_MAX: { // Max value for validity check.
				break;
			}
			}

			if (!local_coords) {
				tuple_get<4>(p) = velocity_xform.xform(tuple_get<4>(p));
				tuple_get<0>(p) = emission_xform * tuple_get<0>(p);
			}

		}
		else if (!tuple_get<5>(p)) {
			continue;
		}
		else if (tuple_get<11>(p) >= tuple_get<12>(p)) {
			tuple_get<5>(p) = false;
			tv = 1.0;
		}
		else {
			uint32_t _seed = tuple_get<14>(p);
			tuple_get<11>(p) += local_delta;
			tuple_get<2>(p)[1] = tuple_get<11>(p) / lifetime;
			tv = tuple_get<11>(p) / tuple_get<12>(p);

			real_t tex_linear_velocity = 1.0;
			if (curve_parameters[PARAM_INITIAL_LINEAR_VELOCITY].is_valid()) {
				tex_linear_velocity = curve_parameters[PARAM_INITIAL_LINEAR_VELOCITY]->sample(tv);
			}

			real_t tex_orbit_velocity = 1.0;
			if (curve_parameters[PARAM_ORBIT_VELOCITY].is_valid()) {
				tex_orbit_velocity = curve_parameters[PARAM_ORBIT_VELOCITY]->sample(tv);
			}

			real_t tex_angular_velocity = 1.0;
			if (curve_parameters[PARAM_ANGULAR_VELOCITY].is_valid()) {
				tex_angular_velocity = curve_parameters[PARAM_ANGULAR_VELOCITY]->sample(tv);
			}

			real_t tex_linear_accel = 1.0;
			if (curve_parameters[PARAM_LINEAR_ACCEL].is_valid()) {
				tex_linear_accel = curve_parameters[PARAM_LINEAR_ACCEL]->sample(tv);
			}

			real_t tex_tangential_accel = 1.0;
			if (curve_parameters[PARAM_TANGENTIAL_ACCEL].is_valid()) {
				tex_tangential_accel = curve_parameters[PARAM_TANGENTIAL_ACCEL]->sample(tv);
			}

			real_t tex_radial_accel = 1.0;
			if (curve_parameters[PARAM_RADIAL_ACCEL].is_valid()) {
				tex_radial_accel = curve_parameters[PARAM_RADIAL_ACCEL]->sample(tv);
			}

			real_t tex_damping = 1.0;
			if (curve_parameters[PARAM_DAMPING].is_valid()) {
				tex_damping = curve_parameters[PARAM_DAMPING]->sample(tv);
			}

			real_t tex_angle = 1.0;
			if (curve_parameters[PARAM_ANGLE].is_valid()) {
				tex_angle = curve_parameters[PARAM_ANGLE]->sample(tv);
			}
			real_t tex_anim_speed = 1.0;
			if (curve_parameters[PARAM_ANIM_SPEED].is_valid()) {
				tex_anim_speed = curve_parameters[PARAM_ANIM_SPEED]->sample(tv);
			}

			real_t tex_anim_offset = 1.0;
			if (curve_parameters[PARAM_ANIM_OFFSET].is_valid()) {
				tex_anim_offset = curve_parameters[PARAM_ANIM_OFFSET]->sample(tv);
			}

			Vector2 force = gravity;
			Vector2 pos = tuple_get<0>(p)[2];

			// apply linear acceleration
			force += tuple_get<4>(p).length() > 0.0f
						 ? tuple_get<4>(p).normalized() * tex_linear_accel *
							   Math::lerp(parameters_min[PARAM_LINEAR_ACCEL],
								   parameters_max[PARAM_LINEAR_ACCEL], rand_from_seed(_seed))
						 : Vector2();
			// apply radial acceleration
			Vector2 org = emission_xform[2];
			Vector2 diff = pos - org;
			force += diff.length() > 0.0f
						 ? diff.normalized() *
							   (tex_radial_accel)*Math::lerp(parameters_min[PARAM_RADIAL_ACCEL],
								   parameters_max[PARAM_RADIAL_ACCEL], rand_from_seed(_seed))
						 : Vector2();
			// apply tangential acceleration;
			Vector2 yx = Vector2(diff.y, diff.x);
			force +=
				yx.length() > 0.0f
					? (yx * Vector2(-1.0f, 1.0f)).normalized() *
						  (tex_tangential_accel * Math::lerp(parameters_min[PARAM_TANGENTIAL_ACCEL],
													  parameters_max[PARAM_TANGENTIAL_ACCEL],
													  rand_from_seed(_seed)))
					: Vector2();
			// apply attractor forces
			tuple_get<4>(p) += force * local_delta;
			// orbit velocity
			real_t orbit_amount = tex_orbit_velocity *
								  Math::lerp(parameters_min[PARAM_ORBIT_VELOCITY],
									  parameters_max[PARAM_ORBIT_VELOCITY], rand_from_seed(_seed));
			if (orbit_amount != 0.0) {
				real_t ang = orbit_amount * local_delta * Math::TAU;
				// Not sure why the ParticleProcessMaterial code uses a clockwise rotation matrix,
				// but we use -ang here to reproduce its behavior.
				Transform2D rot = Transform2D(-ang, Vector2());
				tuple_get<0>(p)[2] -= diff;
				tuple_get<0>(p)[2] += rot.basis_xform(diff);
			}
			if (curve_parameters[PARAM_INITIAL_LINEAR_VELOCITY].is_valid()) {
				tuple_get<4>(p) = tuple_get<4>(p).normalized() * tex_linear_velocity;
			}

			if (parameters_max[PARAM_DAMPING] + tex_damping > 0.0) {
				real_t v = tuple_get<4>(p).length();
				real_t damp =
					tex_damping * Math::lerp(parameters_min[PARAM_DAMPING],
									  parameters_max[PARAM_DAMPING], rand_from_seed(_seed));
				v -= damp * local_delta;
				if (v < 0.0) {
					tuple_get<4>(p) = Vector2();
				}
				else {
					tuple_get<4>(p) = tuple_get<4>(p).normalized() * v;
				}
			}
			real_t base_angle = (tex_angle)*Math::lerp(
				parameters_min[PARAM_ANGLE], parameters_max[PARAM_ANGLE], tuple_get<6>(p));
			base_angle += tuple_get<2>(p)[1] * lifetime * tex_angular_velocity *
						  Math::lerp(parameters_min[PARAM_ANGULAR_VELOCITY],
							  parameters_max[PARAM_ANGULAR_VELOCITY], rand_from_seed(_seed));
			tuple_get<3>(p) = Math::deg_to_rad(base_angle); // angle
			tuple_get<2>(p)[2] =
				tex_anim_offset * Math::lerp(parameters_min[PARAM_ANIM_OFFSET],
									  parameters_max[PARAM_ANIM_OFFSET], tuple_get<9>(p)) +
				tv * tex_anim_speed *
					Math::lerp(parameters_min[PARAM_ANIM_SPEED], parameters_max[PARAM_ANIM_SPEED],
						rand_from_seed(_seed));
		}
		// apply color
		// apply hue rotation

		Vector2 tex_scale = Vector2(1.0, 1.0);
		if (split_scale) {
			if (scale_curve_x.is_valid()) {
				tex_scale.x = scale_curve_x->sample(tv);
			}
			else {
				tex_scale.x = 1.0;
			}
			if (scale_curve_y.is_valid()) {
				tex_scale.y = scale_curve_y->sample(tv);
			}
			else {
				tex_scale.y = 1.0;
			}
		}
		else {
			if (curve_parameters[PARAM_SCALE].is_valid()) {
				real_t tmp_scale = curve_parameters[PARAM_SCALE]->sample(tv);
				tex_scale.x = tmp_scale;
				tex_scale.y = tmp_scale;
			}
		}

		real_t tex_hue_variation = 0.0;
		if (curve_parameters[PARAM_HUE_VARIATION].is_valid()) {
			tex_hue_variation = curve_parameters[PARAM_HUE_VARIATION]->sample(tv);
		}

		real_t hue_rot_angle = (tex_hue_variation)*Math::TAU *
							   Math::lerp(parameters_min[PARAM_HUE_VARIATION],
								   parameters_max[PARAM_HUE_VARIATION], tuple_get<8>(p));
		real_t hue_rot_c = Math::cos(hue_rot_angle);
		real_t hue_rot_s = Math::sin(hue_rot_angle);

		Basis hue_rot_mat;
		{
			Basis mat1(0.299, 0.587, 0.114, 0.299, 0.587, 0.114, 0.299, 0.587, 0.114);
			Basis mat2(0.701, -0.587, -0.114, -0.299, 0.413, -0.114, -0.300, -0.588, 0.886);
			Basis mat3(0.168, 0.330, -0.497, -0.328, 0.035, 0.292, 1.250, -1.050, -0.203);

			for (int j = 0; j < 3; j++) {
				hue_rot_mat[j] = mat1[j] + mat2[j] * hue_rot_c + mat3[j] * hue_rot_s;
			}
		}

		if (color_ramp.is_valid()) {
			tuple_get<1>(p) = color_ramp->get_color_at_offset(tv) * color;
		}
		else {
			tuple_get<1>(p) = color;
		}

		Vector3 color_rgb = hue_rot_mat.xform_inv(Vector3(tuple_get<1>(p).r, tuple_get<1>(p).g, tuple_get<1>(p).b));
		tuple_get<1>(p).r = color_rgb.x;
		tuple_get<1>(p).g = color_rgb.y;
		tuple_get<1>(p).b = color_rgb.z;

		tuple_get<1>(p) *= tuple_get<13>(p) * tuple_get<10>(p);

		if (particle_flags[PARTICLE_FLAG_ALIGN_Y_TO_VELOCITY]) {
			if (tuple_get<4>(p).length() > 0.0f) {
				tuple_get<0>(p).columns[1] = tuple_get<4>(p);
			}

			tuple_get<0>(p).columns[1] = tuple_get<0>(p).columns[1].normalized();
			tuple_get<0>(p).columns[0] = tuple_get<0>(p).columns[1].orthogonal();
		}
		else {
			tuple_get<0>(p).columns[0] = Vector2(Math::cos(tuple_get<3>(p)), -Math::sin(tuple_get<3>(p)));
			tuple_get<0>(p).columns[1] = Vector2(Math::sin(tuple_get<3>(p)), Math::cos(tuple_get<3>(p)));
		}

		// scale by scale
		Vector2 base_scale = tex_scale * Math::lerp(parameters_min[PARAM_SCALE],
											 parameters_max[PARAM_SCALE], tuple_get<7>(p));
		if (base_scale.x < 0.00001) {
			base_scale.x = 0.00001;
		}
		if (base_scale.y < 0.00001) {
			base_scale.y = 0.00001;
		}
		tuple_get<0>(p).columns[0] *= base_scale.x;
		tuple_get<0>(p).columns[1] *= base_scale.y;

		tuple_get<0>(p)[2] += tuple_get<4>(p) * local_delta;

		should_be_active = true;
	}
	if (!Math::is_equal_approx(time, 0.0) && active && !should_be_active) {
		active = false;
	}
}

void CPUParticles2D::_update_particle_data_buffer()
{
	MutexLock lock(update_mutex);

	int pc = particles.size();

	int* ow;
	int* order = nullptr;

	float* w = particle_data.ptrw();
	const Particle* r = particles.ptr();
	float* ptr = w;

	if (draw_order != DRAW_ORDER_INDEX) {
		ow = particle_order.ptrw();
		order = ow;

		for (int i = 0; i < pc; i++) {
			order[i] = i;
		}
		if (draw_order == DRAW_ORDER_LIFETIME) {
			auto life_cmp = [r](int p_a, int p_b) { return tuple_get<11>(r[p_a]) > tuple_get<11>(r[p_b]); };
			SortArray<int, decltype(life_cmp)> sorter{ life_cmp };
			sorter.sort(order, pc);
		}
	}

	for (int i = 0; i < pc; i++) {
		int idx = order ? order[i] : i;

		Transform2D t = tuple_get<0>(r[idx]);

		if (!local_coords) {
			t = inv_emission_transform * t;
		}

		if (tuple_get<5>(r[idx])) {
			ptr[0] = t.columns[0][0];
			ptr[1] = t.columns[1][0];
			ptr[2] = 0;
			ptr[3] = t.columns[2][0];
			ptr[4] = t.columns[0][1];
			ptr[5] = t.columns[1][1];
			ptr[6] = 0;
			ptr[7] = t.columns[2][1];

		}
		else {
			memset(ptr, 0, sizeof(float) * 8);
		}

		Color c = tuple_get<1>(r[idx]);

		ptr[8] = c.r;
		ptr[9] = c.g;
		ptr[10] = c.b;
		ptr[11] = c.a;

		ptr[12] = tuple_get<2>(r[idx])[0];
		ptr[13] = tuple_get<2>(r[idx])[1];
		ptr[14] = tuple_get<2>(r[idx])[2];
		ptr[15] = tuple_get<2>(r[idx])[3];

		ptr += 16;
	}
}

void CPUParticles2D::_update_render_thread()
{
	MutexLock lock(update_mutex);

	Renderer::multimesh_set_buffer(multimesh, particle_data);
}

#ifdef TOOLS_ENABLED
void CPUParticles2D::_draw_emission_gizmo()
{
	Color emission_ring_color = Color(0.8, 0.7, 0.4, 0.4);
	Transform2D gizmo_transform;
	if (!local_coords) {
		gizmo_transform = get_global_transform();
	}

	draw_set_transform_matrix(gizmo_transform);

	switch (emission_shape) {
	case CPUParticles2D::EMISSION_SHAPE_RECTANGLE:
		draw_rect(
			Rect2(-emission_rect_extents, emission_rect_extents * 2.0), emission_ring_color, false);
		break;
	case CPUParticles2D::EMISSION_SHAPE_SPHERE:
	case CPUParticles2D::EMISSION_SHAPE_SPHERE_SURFACE:
		draw_circle(Vector2(), emission_sphere_radius, emission_ring_color, false);
		break;
	default:

		break;
	}
}
#endif

CPUParticles2D::~CPUParticles2D()
{
	ERR_FAIL_NULL(Renderer::data);
	Renderer::free_rid(multimesh);
	Renderer::free_rid(mesh);
}

void CPUParticles2D::_set_do_redraw(bool p_do_redraw) {}

PackedStringArray CPUParticles2D::get_configuration_warnings() const { return PackedStringArray(); }

#include "servers/display/display_server.hh"

// ---------------------------------------------------------------------------
// GPUParticles2D
// ---------------------------------------------------------------------------

class GPUParticles2D : public Node2D
{
public:
	enum DrawOrder
	{
		DRAW_ORDER_INDEX,
		DRAW_ORDER_LIFETIME,
		DRAW_ORDER_REVERSE_LIFETIME,
	};

private:
	RID particles;

	bool emitting = false;
	bool active = false;
	bool signal_canceled = false;
	bool one_shot = false;
	int amount = 0;
	float amount_ratio = 1.0;
	double lifetime = 0.0;
	double pre_process_time = 0.0;
	real_t explosiveness_ratio = 0.0;
	real_t randomness_ratio = 0.0;
	double speed_scale = 0.0;
	Rect2 visibility_rect;
	bool local_coords = false;
	int fixed_fps = 0;
	bool fractional_delta = false;
	bool interpolate = true;
	float interp_to_end_factor = 0;
	Vector3 previous_velocity;
	Vector2 previous_position;
	uint32_t seed = 0;
	bool use_fixed_seed = false;
#ifdef TOOLS_ENABLED
	bool show_gizmos = false;
#endif
	Ref<Material> process_material;

	DrawOrder draw_order = DRAW_ORDER_LIFETIME;

	Ref<Texture2D> texture;

	void _update_particle_emission_transform();

	NodePath sub_emitter;
	real_t collision_base_size = 1.0;

	bool trail_enabled = false;
	double trail_lifetime = 0.3;
	int trail_sections = 8;
	int trail_section_subdivisions = 4;

	double time = 0.0;
	double emission_time = 0.0;
	double active_time = 0.0;

	RID mesh;

	void _attach_sub_emitter();

	void _texture_changed();

protected:
#ifdef TOOLS_ENABLED
	void _draw_emission_gizmo();
#endif
	void _update_collision_size();

#ifndef DISABLE_DEPRECATED
	void _restart_bind_compat_92089();
	void _request_particles_process_bind_compat_109142(real_t p_time);
	static void _bind_compatibility_methods();
#endif

public:
	void set_emitting(bool p_emitting);
	void set_amount(int p_amount);
	void set_lifetime(double p_lifetime);
	void set_one_shot(bool p_enable);
	void set_pre_process_time(double p_time);
	void set_explosiveness_ratio(real_t p_ratio);
	void set_randomness_ratio(real_t p_ratio);
	void set_visibility_rect(const Rect2& p_visibility_rect);
	void set_use_local_coordinates(bool p_enable);
	void set_process_material(const Ref<Material>& p_material);
	void set_speed_scale(double p_scale);
	void set_collision_base_size(real_t p_ratio);
	void set_trail_enabled(bool p_enabled);
	void set_trail_lifetime(double p_seconds);
	void set_trail_sections(int p_sections);
	void set_trail_section_subdivisions(int p_subdivisions);
	void set_interp_to_end(float p_interp);
	void request_particles_process(
		real_t p_requested_process_time, real_t p_requested_process_time_residual);

#ifdef TOOLS_ENABLED
	void set_show_gizmos(bool p_show_gizmos);
#endif

	bool is_emitting() const;
	int get_amount() const;
	double get_lifetime() const;
	bool get_one_shot() const;
	double get_pre_process_time() const;
	real_t get_explosiveness_ratio() const;
	real_t get_randomness_ratio() const;
	Rect2 get_visibility_rect() const;
	bool get_use_local_coordinates() const;
	Ref<Material> get_process_material() const;
	double get_speed_scale() const;

	real_t get_collision_base_size() const;
	bool is_trail_enabled() const;
	double get_trail_lifetime() const;
	int get_trail_sections() const;
	int get_trail_section_subdivisions() const;
	float get_interp_to_end() const;

	void set_fixed_fps(int p_count);
	int get_fixed_fps() const;

	void set_fractional_delta(bool p_enable);
	bool get_fractional_delta() const;

	void set_interpolate(bool p_enable);
	bool get_interpolate() const;

	void set_draw_order(DrawOrder p_order);
	DrawOrder get_draw_order() const;

	void set_texture(const Ref<Texture2D>& p_texture);
	Ref<Texture2D> get_texture() const;

	void set_amount_ratio(float p_ratio);
	float get_amount_ratio() const;

	PackedStringArray get_configuration_warnings() const override;

	NodePath get_sub_emitter() const;

	void set_use_fixed_seed(bool p_use_fixed_seed);
	bool get_use_fixed_seed() const;

	void set_seed(uint32_t p_seed);
	uint32_t get_seed() const;

	enum EmitFlags
	{
		EMIT_FLAG_POSITION = RSE::PARTICLES_EMIT_FLAG_POSITION,
		EMIT_FLAG_ROTATION_SCALE = RSE::PARTICLES_EMIT_FLAG_ROTATION_SCALE,
		EMIT_FLAG_VELOCITY = RSE::PARTICLES_EMIT_FLAG_VELOCITY,
		EMIT_FLAG_COLOR = RSE::PARTICLES_EMIT_FLAG_COLOR,
		EMIT_FLAG_CUSTOM = RSE::PARTICLES_EMIT_FLAG_CUSTOM
	};

	void emit_particle(const Transform2D& p_transform, const Vector2& p_velocity,
		const Color& p_color, const Color& p_custom, uint32_t p_emit_flags);

	void restart(bool p_keep_seed = false);
	Rect2 capture_rect() const;
	void convert_from_particles(Node* p_particles);

	GPUParticles2D();
	~GPUParticles2D();
};

#ifndef DISABLE_DEPRECATED

void GPUParticles2D::_restart_bind_compat_92089() { restart(false); }

void GPUParticles2D::_request_particles_process_bind_compat_109142(real_t p_time)
{
	request_particles_process(p_time, 0.);
}

void GPUParticles2D::_bind_compatibility_methods() {}

#endif // DISABLE_DEPRECATED

#include "servers/display/display_server.hh"

void GPUParticles2D::set_emitting(bool p_emitting)
{
	// Do not return even if `p_emitting == emitting` because `emitting` is just an approximation.

	if (p_emitting && p_emitting != emitting && !use_fixed_seed && one_shot) {
		set_seed(Math::rand());
	}
	if (p_emitting && one_shot) {
		if (!active && !emitting) {
			// Last cycle ended.
			active = true;
			time = 0;
			signal_canceled = false;
			emission_time = lifetime;
			active_time = lifetime * (2 - explosiveness_ratio);
		}
		else {
			signal_canceled = true;
		}
		set_process_internal(true);
	}
	else if (!p_emitting) {
		if (one_shot) {
			set_process_internal(true);
		}
		else {
			set_process_internal(false);
		}
	}

	emitting = p_emitting;
	Renderer::particles_set_emitting(particles, p_emitting);
}

void GPUParticles2D::set_amount(int p_amount)
{
	ERR_FAIL_COND_MSG(p_amount < 1, "Amount of particles cannot be smaller than 1.");
	amount = p_amount;
	Renderer::particles_set_amount(particles, amount);
}

void GPUParticles2D::set_lifetime(double p_lifetime)
{
	ERR_FAIL_COND_MSG(p_lifetime <= 0, "Particles lifetime must be greater than 0.");
	lifetime = p_lifetime;
	Renderer::particles_set_lifetime(particles, lifetime);
}

void GPUParticles2D::set_one_shot(bool p_enable)
{
	one_shot = p_enable;
	Renderer::particles_set_one_shot(particles, one_shot);

	if (is_emitting()) {
		set_process_internal(true);
		if (!one_shot) {
			Renderer::particles_restart(particles);
		}
	}

	if (!one_shot) {
		set_process_internal(false);
	}
}

void GPUParticles2D::set_pre_process_time(double p_time)
{
	pre_process_time = p_time;
	Renderer::particles_set_pre_process_time(particles, pre_process_time);
}

void GPUParticles2D::set_explosiveness_ratio(real_t p_ratio)
{
	explosiveness_ratio = p_ratio;
	Renderer::particles_set_explosiveness_ratio(particles, explosiveness_ratio);
}

void GPUParticles2D::set_randomness_ratio(real_t p_ratio)
{
	randomness_ratio = p_ratio;
	Renderer::particles_set_randomness_ratio(particles, randomness_ratio);
}

void GPUParticles2D::set_use_local_coordinates(bool p_enable)
{
	local_coords = p_enable;
	Renderer::particles_set_use_local_coordinates(particles, local_coords);
	set_notify_transform(!p_enable);
	if (!p_enable && is_inside_tree()) {
		_update_particle_emission_transform();
	}
}

void GPUParticles2D::_update_particle_emission_transform()
{
	Transform2D xf2d = get_global_transform();
	Transform3D xf;
	xf.basis.set_column(0, Vector3(xf2d.columns[0].x, xf2d.columns[0].y, 0));
	xf.basis.set_column(1, Vector3(xf2d.columns[1].x, xf2d.columns[1].y, 0));
	xf.set_origin(Vector3(xf2d.get_origin().x, xf2d.get_origin().y, 0));

	Renderer::particles_set_emission_transform(particles, xf);
}

void GPUParticles2D::set_interp_to_end(float p_interp)
{
	interp_to_end_factor = CLAMP(p_interp, 0.0, 1.0);
	Renderer::particles_set_interp_to_end(particles, interp_to_end_factor);
}

bool GPUParticles2D::is_trail_enabled() const { return trail_enabled; }

double GPUParticles2D::get_trail_lifetime() const { return trail_lifetime; }

void GPUParticles2D::_update_collision_size()
{
	real_t csize = collision_base_size;

	if (texture.is_valid()) {
		csize *=
			(texture->get_width() + texture->get_height()) / 4.0; // half size since its a radius
	}

	Renderer::particles_set_collision_base_size(particles, csize);
}

void GPUParticles2D::set_collision_base_size(real_t p_size)
{
	collision_base_size = p_size;
	_update_collision_size();
}

real_t GPUParticles2D::get_collision_base_size() const { return collision_base_size; }

void GPUParticles2D::set_speed_scale(double p_scale)
{
	speed_scale = p_scale;
	Renderer::particles_set_speed_scale(particles, p_scale);
}

bool GPUParticles2D::is_emitting() const { return emitting; }

int GPUParticles2D::get_amount() const { return amount; }

double GPUParticles2D::get_lifetime() const { return lifetime; }

int GPUParticles2D::get_trail_sections() const { return trail_sections; }

int GPUParticles2D::get_trail_section_subdivisions() const { return trail_section_subdivisions; }

bool GPUParticles2D::get_one_shot() const { return one_shot; }

double GPUParticles2D::get_pre_process_time() const { return pre_process_time; }

real_t GPUParticles2D::get_explosiveness_ratio() const { return explosiveness_ratio; }

real_t GPUParticles2D::get_randomness_ratio() const { return randomness_ratio; }

Rect2 GPUParticles2D::get_visibility_rect() const { return visibility_rect; }

bool GPUParticles2D::get_use_local_coordinates() const { return local_coords; }

Ref<Material> GPUParticles2D::get_process_material() const { return process_material; }

double GPUParticles2D::get_speed_scale() const { return speed_scale; }

void GPUParticles2D::set_draw_order(DrawOrder p_order)
{
	draw_order = p_order;
	Renderer::particles_set_draw_order(particles, RSE::ParticlesDrawOrder(p_order));
}

GPUParticles2D::DrawOrder GPUParticles2D::get_draw_order() const { return draw_order; }

void GPUParticles2D::set_fixed_fps(int p_count)
{
	fixed_fps = p_count;
	Renderer::particles_set_fixed_fps(particles, p_count);
}

int GPUParticles2D::get_fixed_fps() const { return fixed_fps; }

void GPUParticles2D::set_fractional_delta(bool p_enable)
{
	fractional_delta = p_enable;
	Renderer::particles_set_fractional_delta(particles, p_enable);
}

bool GPUParticles2D::get_fractional_delta() const { return fractional_delta; }

void GPUParticles2D::set_interpolate(bool p_enable)
{
	interpolate = p_enable;
	Renderer::particles_set_interpolate(particles, p_enable);
}

bool GPUParticles2D::get_interpolate() const { return interpolate; }

float GPUParticles2D::get_interp_to_end() const { return interp_to_end_factor; }

void GPUParticles2D::set_use_fixed_seed(bool p_use_fixed_seed)
{
	if (p_use_fixed_seed == use_fixed_seed) {
		return;
	}
	use_fixed_seed = p_use_fixed_seed;
}

bool GPUParticles2D::get_use_fixed_seed() const { return use_fixed_seed; }

void GPUParticles2D::set_seed(uint32_t p_seed)
{
	seed = p_seed;
	Renderer::particles_set_seed(particles, p_seed);
}

uint32_t GPUParticles2D::get_seed() const { return seed; }

void GPUParticles2D::request_particles_process(
	real_t p_requested_process_time, real_t p_request_process_time_residual)
{
	Renderer::particles_request_process_time(
		particles, p_requested_process_time, p_request_process_time_residual);
	if (p_requested_process_time > 0.0) {
		emitting = true;
		Renderer::particles_set_emitting(particles, true);
	}
	if (p_request_process_time_residual > 0.0) {
		emitting = false;
	}
}

Rect2 GPUParticles2D::capture_rect() const
{
	AABB aabb = Renderer::particles_get_current_aabb(particles);
	Rect2 r;
	r.position.x = aabb.position.x;
	r.position.y = aabb.position.y;
	r.size.x = aabb.size.x;
	r.size.y = aabb.size.y;
	return r;
}

Ref<Texture2D> GPUParticles2D::get_texture() const { return texture; }

void GPUParticles2D::emit_particle(const Transform2D& p_transform2d, const Vector2& p_velocity2d,
	const Color& p_color, const Color& p_custom, uint32_t p_emit_flags)
{
	Transform3D emit_transform;
	emit_transform.basis.set_column(
		0, Vector3(p_transform2d.columns[0].x, p_transform2d.columns[0].y, 0));
	emit_transform.basis.set_column(
		1, Vector3(p_transform2d.columns[1].x, p_transform2d.columns[1].y, 0));
	emit_transform.set_origin(
		Vector3(p_transform2d.get_origin().x, p_transform2d.get_origin().y, 0));
	Vector3 velocity = Vector3(p_velocity2d.x, p_velocity2d.y, 0);

	Renderer::particles_emit(
		particles, emit_transform, velocity, p_color, p_custom, p_emit_flags);
}

NodePath GPUParticles2D::get_sub_emitter() const { return sub_emitter; }

void GPUParticles2D::set_amount_ratio(float p_ratio)
{
	amount_ratio = p_ratio;
	Renderer::particles_set_amount_ratio(particles, p_ratio);
}

float GPUParticles2D::get_amount_ratio() const { return amount_ratio; }

void GPUParticles2D::restart(bool p_keep_seed)
{
	if (!p_keep_seed && !use_fixed_seed) {
		set_seed(Math::rand());
	}
	Renderer::particles_restart(particles);
	Renderer::particles_set_emitting(particles, true);

	emitting = true;
	active = true;
	signal_canceled = false;
	time = 0;
	emission_time = lifetime;
	active_time = lifetime * (2 - explosiveness_ratio);
	if (one_shot) {
		set_process_internal(true);
	}
}

#ifdef TOOLS_ENABLED
void GPUParticles2D::_draw_emission_gizmo()
{
	Ref<Material> pm = process_material;
	Color emission_ring_color = Color(0.8, 0.7, 0.4, 0.4);
	if (pm.is_null() || !pm->is_particle_process_material()) {
		return;
	}
	draw_set_transform(
		Vector2(pm->get_emission_shape_offset().x, pm->get_emission_shape_offset().y), 0.0,
		Vector2(pm->get_emission_shape_scale().x, pm->get_emission_shape_scale().y));

	switch (pm->get_emission_shape()) {
	case Material::EmissionShape::EMISSION_SHAPE_BOX: {
		Vector2 extents2d =
			Vector2(pm->get_emission_box_extents().x, pm->get_emission_box_extents().y);
		draw_rect(Rect2(-extents2d, extents2d * 2.0), emission_ring_color, false);
		break;
	}
	case Material::EmissionShape::EMISSION_SHAPE_SPHERE:
	case Material::EmissionShape::EMISSION_SHAPE_SPHERE_SURFACE: {
		draw_circle(Vector2(), pm->get_emission_sphere_radius(), emission_ring_color, false);
		break;
	}
	case Material::EmissionShape::EMISSION_SHAPE_RING: {
		Vector3 ring_axis = pm->get_emission_ring_axis();
		if (ring_axis.is_equal_approx(Vector3(0.0, 0.0, 1.0)) || ring_axis.is_zero_approx()) {
			draw_circle(
				Vector2(), pm->get_emission_ring_inner_radius(), emission_ring_color, false);
			draw_circle(Vector2(), pm->get_emission_ring_radius(), emission_ring_color, false);
		}
		else {
			Vector2 a = Vector2(
				pm->get_emission_ring_height() / -2.0, pm->get_emission_ring_radius() / -1.0);
			Vector2 b = Vector2(
				-a.x, MIN(a.y + std::tan((90.0 - pm->get_emission_ring_cone_angle()) * 0.01745329) *
									pm->get_emission_ring_height(),
						  0.0));
			Vector2 c = Vector2(b.x, -b.y);
			Vector2 d = Vector2(a.x, -a.y);
			if (ring_axis.is_equal_approx(Vector3(1.0, 0.0, 0.0))) {
				Vector<Vector2> pos = {a, b, b, c, c, d, d, a};
				draw_multiline(pos, emission_ring_color);
			}
			else if (ring_axis.is_equal_approx(Vector3(0.0, 1.0, 0.0))) {
				a = Vector2(a.y, a.x);
				b = Vector2(b.y, b.x);
				c = Vector2(c.y, c.x);
				d = Vector2(d.y, d.x);
				Vector<Vector2> pos = {a, b, b, c, c, d, d, a};
				draw_multiline(pos, emission_ring_color);
			}
		}
		break;
	}
	default: {
		break;
	}
	}
}
#endif

GPUParticles2D::GPUParticles2D()
{
	particles = Renderer::particles_create();
	Renderer::particles_set_mode(particles, RSE::PARTICLES_MODE_2D);

	mesh = Renderer::mesh_create();
	Renderer::particles_set_draw_passes(particles, 1);
	Renderer::particles_set_draw_pass_mesh(particles, 0, mesh);

	one_shot = false; // Needed so that set_emitting doesn't access uninitialized values
	set_emitting(true);
	set_one_shot(false);
	set_seed(Math::rand());
	set_use_fixed_seed(false);
	set_amount(8);
	set_amount_ratio(1.0);
	set_lifetime(1);
	set_fixed_fps(0);
	set_fractional_delta(true);
	set_interpolate(true);
	set_pre_process_time(0);
	set_explosiveness_ratio(0);
	set_randomness_ratio(0);
	set_visibility_rect(Rect2(Vector2(-100, -100), Vector2(200, 200)));
	set_use_local_coordinates(false);
	set_draw_order(DRAW_ORDER_LIFETIME);
	set_speed_scale(1);
	set_fixed_fps(30);
	set_collision_base_size(collision_base_size);
}

GPUParticles2D::~GPUParticles2D()
{
	ERR_FAIL_NULL(Renderer::data);
	Renderer::free_rid(particles);
	Renderer::free_rid(mesh);
}

PackedStringArray GPUParticles2D::get_configuration_warnings() const { return PackedStringArray(); }

void GPUParticles2D::set_visibility_rect(const Rect2& p_visibility_rect) {}

#include "servers/display/display_server.hh"
#include "servers/display/display_server.hh"
#include "servers/display/display_server.hh"

// ---------------------------------------------------------------------------
// Line2D
// ---------------------------------------------------------------------------

Line2D::Line2D() {}

#ifdef DEBUG_ENABLED
Rect2 Line2D::_edit_get_rect() const
{
	if (_points.is_empty()) {
		return Rect2(0, 0, 0, 0);
	}
	Vector2 min = _points[0];
	Vector2 max = min;
	for (int i = 1; i < _points.size(); i++) {
		min = min.min(_points[i]);
		max = max.max(_points[i]);
	}
	return Rect2(min, max - min).grow(_width);
}

bool Line2D::_edit_use_rect() const { return true; }

bool Line2D::_edit_is_selected_on_click(const Point2& p_point, double p_tolerance) const
{
	const real_t d = _width / 2 + p_tolerance;
	const Vector2* points = _points.ptr();
	for (int i = 0; i < _points.size() - 1; i++) {
		Vector2 p = Geometry2D::get_closest_point_to_segment(p_point, points[i], points[i + 1]);
		if (p_point.distance_to(p) <= d) {
			return true;
		}
	}
	// Closing segment between the first and last point.
	if (_closed && _points.size() > 2) {
		Vector2 p = Geometry2D::get_closest_point_to_segment(
			p_point, points[0], points[_points.size() - 1]);
		if (p_point.distance_to(p) <= d) {
			return true;
		}
	}

	return false;
}
#endif

bool Line2D::is_closed() const { return _closed; }

float Line2D::get_width() const { return _width; }

Ref<Curve> Line2D::get_curve() const { return _curve; }

Vector<Vector2> Line2D::get_points() const { return _points; }

Vector2 Line2D::get_point_position(int i) const
{
	ERR_FAIL_INDEX_V(i, _points.size(), Vector2());
	return _points.get(i);
}

int Line2D::get_point_count() const { return _points.size(); }

Color Line2D::get_default_color() const { return _default_color; }

Ref<Gradient> Line2D::get_gradient() const { return _gradient; }

Ref<Texture2D> Line2D::get_texture() const { return _texture; }

Line2D::LineTextureMode Line2D::get_texture_mode() const { return _texture_mode; }

Line2D::LineJointMode Line2D::get_joint_mode() const { return _joint_mode; }

Line2D::LineCapMode Line2D::get_begin_cap_mode() const { return _begin_cap_mode; }

Line2D::LineCapMode Line2D::get_end_cap_mode() const { return _end_cap_mode; }

void Line2D::_notification(int p_what)
{
	switch (p_what) {
	case NOTIFICATION_DRAW: {
		_draw();
	} break;
	}
}

float Line2D::get_sharp_limit() const { return _sharp_limit; }

int Line2D::get_round_precision() const { return _round_precision; }

bool Line2D::get_antialiased() const { return _antialiased; }

void Line2D::_draw() {}

#include "servers/display/display_server.hh"


#include "servers/display/display_server.hh"
#include "servers/display/display_server.hh"
#include "servers/display/display_server.hh"

// ---------------------------------------------------------------------------
// Path2D
// ---------------------------------------------------------------------------

#ifdef DEBUG_ENABLED
Rect2 Path2D::_edit_get_rect() const
{
	if (curve.is_null() || curve->get_point_count() == 0) {
		return Rect2(0, 0, 0, 0);
	}

	Rect2 aabb = Rect2(curve->get_point_position(0), Vector2(0, 0));

	for (int i = 0; i < curve->get_point_count(); i++) {
		for (int j = 0; j <= 8; j++) {
			real_t frac = j / 8.0;
			Vector2 p = curve->sample(i, frac);
			aabb.expand_to(p);
		}
	}

	return aabb;
}

bool Path2D::_edit_use_rect() const { return curve.is_valid() && curve->get_point_count() != 0; }

bool Path2D::_edit_is_selected_on_click(const Point2& p_point, double p_tolerance) const
{
	if (curve.is_null()) {
		return false;
	}

	for (int i = 0; i < curve->get_point_count(); i++) {
		Vector2 segment_a = curve->get_point_position(i);

		for (int j = 1; j <= 8; j++) {
			real_t frac = j / 8.0;
			const Vector2 segment_b = curve->sample(i, frac);

			Vector2 p = Geometry2D::get_closest_point_to_segment(p_point, segment_a, segment_b);
			if (p.distance_to(p_point) <= p_tolerance) {
				return true;
			}

			segment_a = segment_b;
		}
	}

	return false;
}
#endif

void Path2D::_notification(int p_what)
{
	switch (p_what) {
	case NOTIFICATION_ENTER_TREE: {
#ifdef DEBUG_ENABLED
		_debug_create();
#endif
	} break;

	case NOTIFICATION_EXIT_TREE: {
#ifdef DEBUG_ENABLED
		_debug_free();
#endif
	} break;
	// Draw the curve if path debugging is enabled.
	case NOTIFICATION_DRAW: {
#ifdef DEBUG_ENABLED
		_debug_update();
#endif
	} break;
	}
}

#ifdef DEBUG_ENABLED
void Path2D::_debug_create()
{
	ERR_FAIL_NULL(Renderer::data);

	if (debug_mesh_rid.is_null()) {
		debug_mesh_rid = Renderer::mesh_create();
	}

	if (debug_instance.is_null()) {
		debug_instance = Renderer::instance_create();
	}

	Renderer::instance_set_base(debug_instance, debug_mesh_rid);
	Renderer::instance_geometry_set_cast_shadows_setting(
		debug_instance, RSE::SHADOW_CASTING_SETTING_OFF);
}

void Path2D::_debug_free()
{
	ERR_FAIL_NULL(Renderer::data);

	if (debug_instance.is_valid()) {
		Renderer::free_rid(debug_instance);
		debug_instance = RID();
	}
	if (debug_mesh_rid.is_valid()) {
		Renderer::free_rid(debug_mesh_rid);
		debug_mesh_rid = RID();
	}
}

#endif // DEBUG_ENABLED

Ref<Curve2D> Path2D::get_curve() const { return curve; }

void Path2D::_debug_update() {}

// ---------------------------------------------------------------------------
// PathFollow2D
// ---------------------------------------------------------------------------

void PathFollow2D::_update_transform()
{
	if (!path) {
		return;
	}

	Ref<Curve2D> c = path->get_curve();
	if (c.is_null()) {
		return;
	}

	real_t path_length = c->get_baked_length();
	if (path_length == 0) {
		return;
	}

	if (rotates) {
		Transform2D xform = c->sample_baked_with_rotation(progress, cubic);
		xform.translate_local(h_offset, v_offset);
		set_rotation(xform[0].angle());
		set_position(xform[2]);
	}
	else {
		Vector2 pos = c->sample_baked(progress, cubic);
		pos.x += h_offset;
		pos.y += v_offset;
		set_position(pos);
	}
}

void PathFollow2D::set_cubic_interpolation_enabled(bool p_enabled) { cubic = p_enabled; }

bool PathFollow2D::is_cubic_interpolation_enabled() const { return cubic; }

void PathFollow2D::set_progress(real_t p_progress)
{
	ERR_FAIL_COND(!std::isfinite(p_progress));
	progress = p_progress;
	if (path) {
		if (path->get_curve().is_valid()) {
			real_t path_length = path->get_curve()->get_baked_length();

			if (loop && path_length) {
				progress = Math::fposmod(progress, path_length);
				if (!Math::is_zero_approx(p_progress) && Math::is_zero_approx(progress)) {
					progress = path_length;
				}
			}
			else {
				progress = CLAMP(progress, 0, path_length);
			}
		}

		_update_transform();
	}
}

void PathFollow2D::set_h_offset(real_t p_h_offset)
{
	h_offset = p_h_offset;
	if (path) {
		_update_transform();
	}
}

real_t PathFollow2D::get_h_offset() const { return h_offset; }

void PathFollow2D::set_v_offset(real_t p_v_offset)
{
	v_offset = p_v_offset;
	if (path) {
		_update_transform();
	}
}

real_t PathFollow2D::get_v_offset() const { return v_offset; }

real_t PathFollow2D::get_progress() const { return progress; }

void PathFollow2D::set_progress_ratio(real_t p_ratio)
{
	ERR_FAIL_NULL_MSG(path, "Can only set progress ratio on a PathFollow2D that is the child of a "
							"Path2D which is itself part of the scene tree.");
	ERR_FAIL_COND_MSG(path->get_curve().is_null(),
		"Can't set progress ratio on a PathFollow2D that does not have a Curve.");
	ERR_FAIL_COND_MSG(!path->get_curve()->get_baked_length(),
		"Can't set progress ratio on a PathFollow2D that has a 0 length curve.");
	set_progress(p_ratio * path->get_curve()->get_baked_length());
}

real_t PathFollow2D::get_progress_ratio() const
{
	if (path && path->get_curve().is_valid() && path->get_curve()->get_baked_length()) {
		return get_progress() / path->get_curve()->get_baked_length();
	}
	else {
		return 0;
	}
}

void PathFollow2D::set_rotation_enabled(bool p_enabled)
{
	rotates = p_enabled;
	_update_transform();
}

bool PathFollow2D::is_rotation_enabled() const { return rotates; }

void PathFollow2D::set_loop(bool p_loop) { loop = p_loop; }

bool PathFollow2D::has_loop() const { return loop; }

#include "servers/display/display_server.hh"
#include "servers/display/display_server.hh"

// ---------------------------------------------------------------------------
// Parallax2D
// ---------------------------------------------------------------------------

void Parallax2D::_notification(int p_what)
{
	switch (p_what) {
	case NOTIFICATION_ENTER_TREE: {
		group_name = "__cameras_" + itos(get_viewport_rid().get_id());
		add_to_group(group_name);
		_update_repeat();
		_update_scroll();
	} break;

	case NOTIFICATION_READY: {
		_update_process();
	} break;

	case NOTIFICATION_INTERNAL_PROCESS: {
		Point2 offset = scroll_offset;
		offset += autoscroll * get_process_delta_time();

		if (repeat_size.x) {
			offset.x = Math::fposmod(offset.x, repeat_size.x);
		}

		if (repeat_size.y) {
			offset.y = Math::fposmod(offset.y, repeat_size.y);
		}

		scroll_offset = offset;
		_update_scroll();
	} break;

	case NOTIFICATION_EXIT_TREE: {
		remove_from_group(group_name);
	} break;
	}
}

#ifdef TOOLS_ENABLED
void Parallax2D::_edit_set_position(const Point2& p_position)
{
	// Avoids early return for grid snap compatibility
	scroll_offset = p_position;
	_update_scroll();
}
#endif // TOOLS_ENABLED

void Parallax2D::_camera_moved(
	const Transform2D& p_transform, const Point2& p_screen_offset, const Point2& p_adj_screen_pos)
{
	if (!ignore_camera_scroll) {
		if (get_viewport() && get_viewport()->is_snap_2d_transforms_to_pixel_enabled()) {
			Size2 vps = get_viewport_rect().size;
			Vector2 offset;
			offset.x = ((int)vps.width % 2) ? 0.0 : 0.5;
			offset.y = ((int)vps.height % 2) ? 0.0 : 0.5;
			set_screen_offset((p_adj_screen_pos + offset).floor());
		}
		else {
			set_screen_offset(p_adj_screen_pos);
		}
	}
}

void Parallax2D::_update_process()
{
	set_process_internal(!Engine::is_editor_hint() &&
						 (repeat_size.x || repeat_size.y) && (autoscroll.x || autoscroll.y));
}

void Parallax2D::_update_scroll()
{
	if (!is_inside_tree()) {
		return;
	}

	Point2 scroll_ofs = screen_offset;

	if (!Engine::is_editor_hint()) {
		Size2 vps = get_viewport_rect().size;

		if (limit_begin.x <= limit_end.x - vps.x) {
			scroll_ofs.x = CLAMP(scroll_ofs.x, limit_begin.x, limit_end.x - vps.x);
		}
		if (limit_begin.y <= limit_end.y - vps.y) {
			scroll_ofs.y = CLAMP(scroll_ofs.y, limit_begin.y, limit_end.y - vps.y);
		}
	}

	scroll_ofs *= scroll_scale;

	if (repeat_size.x) {
		real_t mod = Math::fposmod(scroll_ofs.x - scroll_offset.x, repeat_size.x * get_scale().x);
		scroll_ofs.x = screen_offset.x - mod;
	}
	else {
		scroll_ofs.x = screen_offset.x + scroll_offset.x - scroll_ofs.x;
	}

	if (repeat_size.y) {
		real_t mod = Math::fposmod(scroll_ofs.y - scroll_offset.y, repeat_size.y * get_scale().y);
		scroll_ofs.y = screen_offset.y - mod;
	}
	else {
		scroll_ofs.y = screen_offset.y + scroll_offset.y - scroll_ofs.y;
	}

	if (!follow_viewport) {
		scroll_ofs -= screen_offset;
	}

	set_position(scroll_ofs);
}

void Parallax2D::_update_repeat()
{
	if (!is_inside_tree()) {
		return;
	}

	Renderer::canvas_set_item_repeat(
		get_canvas_item(), repeat_size, repeat_times);
	Renderer::canvas_item_set_interpolated(get_canvas_item(), false);
}

void Parallax2D::set_scroll_scale(const Size2& p_scale) { scroll_scale = p_scale; }

Size2 Parallax2D::get_scroll_scale() const { return scroll_scale; }

void Parallax2D::set_repeat_size(const Size2& p_repeat_size)
{
	if (p_repeat_size == repeat_size) {
		return;
	}

	repeat_size = p_repeat_size.maxf(0);

	_update_process();
	_update_repeat();
	_update_scroll();
}

Size2 Parallax2D::get_repeat_size() const { return repeat_size; }

void Parallax2D::set_repeat_times(int p_repeat_times)
{
	if (p_repeat_times == repeat_times) {
		return;
	}

	repeat_times = MAX(p_repeat_times, 1);

	_update_repeat();
}

int Parallax2D::get_repeat_times() const { return repeat_times; }

void Parallax2D::set_scroll_offset(const Point2& p_offset)
{
	if (p_offset == scroll_offset) {
		return;
	}

	scroll_offset = p_offset;

	_update_scroll();
}

Point2 Parallax2D::get_scroll_offset() const { return scroll_offset; }

void Parallax2D::set_autoscroll(const Point2& p_autoscroll)
{
	if (p_autoscroll == autoscroll) {
		return;
	}

	autoscroll = p_autoscroll;

	_update_process();
	_update_scroll();
}

Point2 Parallax2D::get_autoscroll() const { return autoscroll; }

void Parallax2D::set_screen_offset(const Point2& p_offset)
{
	if (p_offset == screen_offset) {
		return;
	}

	screen_offset = p_offset;

	_update_scroll();
}

Point2 Parallax2D::get_screen_offset() const { return screen_offset; }

void Parallax2D::set_limit_begin(const Point2& p_offset) { limit_begin = p_offset; }

Point2 Parallax2D::get_limit_begin() const { return limit_begin; }

void Parallax2D::set_limit_end(const Point2& p_offset) { limit_end = p_offset; }

Point2 Parallax2D::get_limit_end() const { return limit_end; }

void Parallax2D::set_follow_viewport(bool p_follow) { follow_viewport = p_follow; }

bool Parallax2D::get_follow_viewport() { return follow_viewport; }

void Parallax2D::set_ignore_camera_scroll(bool p_ignore) { ignore_camera_scroll = p_ignore; }

bool Parallax2D::is_ignore_camera_scroll() { return ignore_camera_scroll; }

#include "servers/display/display_server.hh"
#include "servers/display/display_server.hh"

// ---------------------------------------------------------------------------
// ParallaxLayer
// ---------------------------------------------------------------------------

void ParallaxLayer::set_motion_scale(const Size2& p_scale)
{
	motion_scale = p_scale;
	CanvasLayer* pb = node_as_canvas_layer(get_parent());
	if (pb && pb->is_parallax_enabled() && is_inside_tree()) {
		Vector2 ofs = pb->get_final_offset();
		real_t scale = pb->get_scroll_scale();
		set_base_offset_and_scale(ofs, scale);
	}
}

Size2 ParallaxLayer::get_motion_scale() const { return motion_scale; }

void ParallaxLayer::set_motion_offset(const Size2& p_offset)
{
	motion_offset = p_offset;
	CanvasLayer* pb = node_as_canvas_layer(get_parent());
	if (pb && pb->is_parallax_enabled() && is_inside_tree()) {
		Vector2 ofs = pb->get_final_offset();
		real_t scale = pb->get_scroll_scale();
		set_base_offset_and_scale(ofs, scale);
	}
}

Size2 ParallaxLayer::get_motion_offset() const { return motion_offset; }

void ParallaxLayer::set_mirroring(const Size2& p_mirroring)
{
	mirroring = p_mirroring.maxf(0);

	_update_mirroring();
}

Size2 ParallaxLayer::get_mirroring() const { return mirroring; }

void ParallaxLayer::_notification(int p_what)
{
	switch (p_what) {
	case NOTIFICATION_ENTER_TREE: {
		orig_offset = get_position();
		orig_scale = get_scale();
		_update_mirroring();
	} break;

	case NOTIFICATION_EXIT_TREE: {
		if (Engine::is_editor_hint()) {
			break;
		}

		set_position(orig_offset);
		set_scale(orig_scale);
	} break;
	}
}

void ParallaxLayer::set_base_offset_and_scale(const Point2& p_offset, real_t p_scale)
{
	if (!is_inside_tree()) {
		return;
	}
	if (Engine::is_editor_hint()) {
		return;
	}

	Point2 new_ofs = p_offset * motion_scale + motion_offset * p_scale + orig_offset * p_scale;

	if (mirroring.x) {
		real_t den = mirroring.x * p_scale;
		new_ofs.x -= den * std::ceil(new_ofs.x / den);
	}

	if (mirroring.y) {
		real_t den = mirroring.y * p_scale;
		new_ofs.y -= den * std::ceil(new_ofs.y / den);
	}

	set_position(new_ofs);
	set_scale(Vector2(1, 1) * p_scale * orig_scale);

	_update_mirroring();
}

PackedStringArray ParallaxLayer::get_configuration_warnings() const
{
	PackedStringArray warnings = Node2D::get_configuration_warnings();

	const CanvasLayer* pb = node_as_canvas_layer(get_parent());
	if (!pb || !pb->is_parallax_enabled()) {
		warnings.push_back(
			RTR("ParallaxLayer node only works when set as child of a parallax CanvasLayer node."));
	}

	return warnings;
}

void ParallaxLayer::_update_mirroring() {}

#include "servers/display/display_server.hh"

// ---------------------------------------------------------------------------
// Light2D
// ---------------------------------------------------------------------------

class Light2D : public Node2D
{
public:
	enum LightType
	{
		LIGHT_POINT,
		LIGHT_DIRECTIONAL,
	};

	enum ShadowFilter
	{
		SHADOW_FILTER_NONE,
		SHADOW_FILTER_PCF5,
		SHADOW_FILTER_PCF13,
		SHADOW_FILTER_MAX
	};

	enum BlendMode
	{
		BLEND_MODE_ADD,
		BLEND_MODE_SUB,
		BLEND_MODE_MIX,
	};

private:
	LightType light_type = LIGHT_POINT;
	RID canvas_light;
	bool enabled = true;
	bool editor_only = false;
	bool shadow = false;
	Color color = Color(1, 1, 1);
	Color shadow_color = Color(0, 0, 0, 0);
	real_t height = 0.0;
	real_t energy = 1.0;
	int z_min = -1024;
	int z_max = 1024;
	int layer_min = 0;
	int layer_max = 0;
	int item_mask = 1;
	int item_shadow_mask = 1;
	real_t shadow_smooth = 0.0;
	ShadowFilter shadow_filter = SHADOW_FILTER_NONE;
	BlendMode blend_mode = BLEND_MODE_ADD;

	// Point light parameters
	real_t _scale = 1.0;
	Ref<Texture2D> texture;
	Vector2 texture_offset;

	// Directional light parameters
	real_t max_distance = 10000.0;

	void _update_light_visibility();

	virtual void owner_changed_notify() override;
	virtual void _physics_interpolated_changed() override;

protected:
	_FORCE_INLINE_ RID _get_light() const { return canvas_light; }

	void _notification(int p_what);
	VOLTAIRE_NOTIFICATION(Light2D, Node2D)

public:
#ifdef TOOLS_ENABLED
	virtual void _edit_set_pivot(const Point2& p_pivot) override;
	virtual Point2 _edit_get_pivot() const override;
	virtual bool _edit_use_pivot() const override;
#endif // TOOLS_ENABLED

#ifdef DEBUG_ENABLED
	virtual Rect2 _edit_get_rect() const override;
	virtual bool _edit_use_rect() const override;
#endif // DEBUG_ENABLED

	virtual Rect2 get_anchorable_rect() const override;

	void set_light_type(LightType p_type);
	LightType get_light_type() const { return light_type; }

	void set_enabled(bool p_enabled);
	bool is_enabled() const;

	void set_editor_only(bool p_editor_only);
	bool is_editor_only() const;

	void set_color(const Color& p_color);
	Color get_color() const;

	void set_height(real_t p_height);
	real_t get_height() const;

	void set_energy(real_t p_energy);
	real_t get_energy() const;

	void set_z_range_min(int p_min_z);
	int get_z_range_min() const;

	void set_z_range_max(int p_max_z);
	int get_z_range_max() const;

	void set_layer_range_min(int p_min_layer);
	int get_layer_range_min() const;

	void set_layer_range_max(int p_max_layer);
	int get_layer_range_max() const;

	void set_item_cull_mask(int p_mask);
	int get_item_cull_mask() const;

	void set_item_shadow_cull_mask(int p_mask);
	int get_item_shadow_cull_mask() const;

	void set_shadow_enabled(bool p_enabled);
	bool is_shadow_enabled() const;

	void set_shadow_filter(ShadowFilter p_filter);
	ShadowFilter get_shadow_filter() const;

	void set_shadow_color(const Color& p_shadow_color);
	Color get_shadow_color() const;

	void set_shadow_smooth(real_t p_amount);
	real_t get_shadow_smooth() const;

	void set_blend_mode(BlendMode p_mode);
	BlendMode get_blend_mode() const;

	// Point parameters
	void set_texture(const Ref<Texture2D>& p_texture);
	Ref<Texture2D> get_texture() const;

	void set_texture_offset(const Vector2& p_offset);
	Vector2 get_texture_offset() const;

	void set_texture_scale(real_t p_scale);
	real_t get_texture_scale() const;

	// Directional parameters
	void set_max_distance(real_t p_distance);
	real_t get_max_distance() const;

	virtual PackedStringArray get_configuration_warnings() const override;

	Light2D(LightType p_type = LIGHT_POINT);
	~Light2D();
};

#include "servers/display/display_server.hh"
#include "servers/display/display_server.hh"

void Light2D::owner_changed_notify()
{
	_update_light_visibility();
}

void Light2D::_update_light_visibility()
{
	if (!is_inside_tree()) {
		return;
	}

	bool editor_ok = true;

#ifdef TOOLS_ENABLED
	if (editor_only) {
		if (!Engine::is_editor_hint()) {
			editor_ok = false;
		}
		else {
			editor_ok = (SceneTree::get_edited_scene_root() &&
						 (this == SceneTree::get_edited_scene_root() ||
							 get_owner() == SceneTree::get_edited_scene_root()));
		}
	}
#else
	if (editor_only) {
		editor_ok = false;
	}
#endif // TOOLS_ENABLED

	Renderer::canvas_light_set_enabled(
		canvas_light, enabled && is_visible_in_tree() && editor_ok);
}

void Light2D::set_light_type(LightType p_type)
{
	light_type = p_type;
	if (!canvas_light.is_valid() || !Renderer::data) {
		return;
	}
	if (light_type == LIGHT_POINT) {
		Renderer::canvas_light_set_mode(canvas_light, RSE::CANVAS_LIGHT_MODE_POINT);
	}
	else {
		Renderer::canvas_light_set_mode(canvas_light, RSE::CANVAS_LIGHT_MODE_DIRECTIONAL);
		Renderer::canvas_light_set_directional_distance(canvas_light, max_distance);
	}
}

void Light2D::set_enabled(bool p_enabled)
{
	enabled = p_enabled;
	_update_light_visibility();
}

bool Light2D::is_enabled() const { return enabled; }

void Light2D::set_editor_only(bool p_editor_only)
{
	editor_only = p_editor_only;
	_update_light_visibility();
}

bool Light2D::is_editor_only() const { return editor_only; }

void Light2D::set_color(const Color& p_color)
{
	color = p_color;
	Renderer::canvas_light_set_color(canvas_light, color);
}

Color Light2D::get_color() const { return color; }

void Light2D::set_height(real_t p_height)
{
	height = p_height;
	Renderer::canvas_light_set_height(canvas_light, height);
}

real_t Light2D::get_height() const { return height; }

void Light2D::set_energy(real_t p_energy)
{
	energy = p_energy;
	Renderer::canvas_light_set_energy(canvas_light, energy);
}

real_t Light2D::get_energy() const { return energy; }

void Light2D::set_z_range_min(int p_min_z)
{
	z_min = p_min_z;
	Renderer::canvas_light_set_z_range(canvas_light, z_min, z_max);
}

int Light2D::get_z_range_min() const { return z_min; }

void Light2D::set_z_range_max(int p_max_z)
{
	z_max = p_max_z;
	Renderer::canvas_light_set_z_range(canvas_light, z_min, z_max);
}

int Light2D::get_z_range_max() const { return z_max; }

void Light2D::set_layer_range_min(int p_min_layer)
{
	layer_min = p_min_layer;
	Renderer::canvas_light_set_layer_range(canvas_light, layer_min, layer_max);
}

int Light2D::get_layer_range_min() const { return layer_min; }

void Light2D::set_layer_range_max(int p_max_layer)
{
	layer_max = p_max_layer;
	Renderer::canvas_light_set_layer_range(canvas_light, layer_min, layer_max);
}

int Light2D::get_layer_range_max() const { return layer_max; }

void Light2D::set_item_cull_mask(int p_mask)
{
	item_mask = p_mask;
	Renderer::canvas_light_set_item_cull_mask(canvas_light, item_mask);
}

int Light2D::get_item_cull_mask() const { return item_mask; }

void Light2D::set_item_shadow_cull_mask(int p_mask)
{
	item_shadow_mask = p_mask;
	Renderer::canvas_light_set_item_shadow_cull_mask(canvas_light, item_shadow_mask);
}

int Light2D::get_item_shadow_cull_mask() const { return item_shadow_mask; }

void Light2D::set_shadow_enabled(bool p_enabled)
{
	shadow = p_enabled;
	Renderer::canvas_light_set_shadow_enabled(canvas_light, shadow);
}

bool Light2D::is_shadow_enabled() const { return shadow; }

void Light2D::set_shadow_filter(ShadowFilter p_filter)
{
	ERR_FAIL_INDEX(p_filter, SHADOW_FILTER_MAX);
	shadow_filter = p_filter;
	Renderer::canvas_light_set_shadow_filter(
		canvas_light, RSE::CanvasLightShadowFilter(p_filter));
}

Light2D::ShadowFilter Light2D::get_shadow_filter() const { return shadow_filter; }

void Light2D::set_shadow_color(const Color& p_shadow_color)
{
	shadow_color = p_shadow_color;
	Renderer::canvas_light_set_shadow_color(canvas_light, shadow_color);
}

Color Light2D::get_shadow_color() const { return shadow_color; }

void Light2D::set_blend_mode(BlendMode p_mode)
{
	blend_mode = p_mode;
	Renderer::canvas_light_set_blend_mode(canvas_light, RSE::CanvasLightBlendMode(p_mode));
}

Light2D::BlendMode Light2D::get_blend_mode() const { return blend_mode; }

void Light2D::_physics_interpolated_changed()
{
	Renderer::canvas_light_set_interpolated(canvas_light, is_physics_interpolated());
}

void Light2D::_notification(int p_what)
{
	switch (p_what) {
	case NOTIFICATION_ENTER_CANVAS: {
		Renderer::canvas_light_attach_to_canvas(canvas_light, get_canvas());
		_update_light_visibility();
	} break;

	case NOTIFICATION_TRANSFORM_CHANGED: {
		Renderer::canvas_light_set_transform(canvas_light, get_global_transform());
	} break;

	case NOTIFICATION_VISIBILITY_CHANGED: {
		_update_light_visibility();
	} break;

	case NOTIFICATION_RESET_PHYSICS_INTERPOLATION: {
		if (is_visible_in_tree() && is_physics_interpolated_and_enabled()) {
			Renderer::canvas_light_set_transform(canvas_light, get_global_transform());
			Renderer::canvas_light_reset_physics_interpolation(canvas_light);
		}
	} break;

	case NOTIFICATION_EXIT_CANVAS: {
		Renderer::canvas_light_attach_to_canvas(canvas_light, RID());
		_update_light_visibility();
	} break;
	}
}

void Light2D::set_shadow_smooth(real_t p_amount)
{
	shadow_smooth = p_amount;
	Renderer::canvas_light_set_shadow_smooth(canvas_light, shadow_smooth);
}

real_t Light2D::get_shadow_smooth() const { return shadow_smooth; }

#ifdef TOOLS_ENABLED
void Light2D::_edit_set_pivot(const Point2& p_pivot)
{
	if (light_type == LIGHT_POINT) {
		set_position(get_transform().xform(p_pivot));
		set_texture_offset(get_texture_offset() - p_pivot);
	}
}

Point2 Light2D::_edit_get_pivot() const { return Vector2(); }

bool Light2D::_edit_use_pivot() const { return light_type == LIGHT_POINT; }
#endif // TOOLS_ENABLED

#ifdef DEBUG_ENABLED
Rect2 Light2D::_edit_get_rect() const
{
	if (light_type != LIGHT_POINT || texture.is_null()) {
		return Rect2();
	}
	Size2 s = texture->get_size() * _scale;
	return Rect2(texture_offset - s / 2.0, s);
}

bool Light2D::_edit_use_rect() const { return light_type == LIGHT_POINT && texture.is_valid(); }
#endif // DEBUG_ENABLED

Rect2 Light2D::get_anchorable_rect() const
{
	if (light_type != LIGHT_POINT || texture.is_null()) {
		return Rect2();
	}
	Size2 s = texture->get_size() * _scale;
	return Rect2(texture_offset - s / 2.0, s);
}

void Light2D::set_texture(const Ref<Texture2D>& p_texture)
{
	texture = p_texture;
	if (canvas_light.is_valid() && Renderer::data) {
		Renderer::canvas_light_set_texture(
			canvas_light, texture.is_valid() ? texture->get_rid() : RID());
	}
	item_rect_changed();
}

Ref<Texture2D> Light2D::get_texture() const { return texture; }

void Light2D::set_texture_offset(const Vector2& p_offset)
{
	texture_offset = p_offset;
	Renderer::canvas_light_set_texture_offset(canvas_light, texture_offset);
	item_rect_changed();
}

Vector2 Light2D::get_texture_offset() const { return texture_offset; }

void Light2D::set_texture_scale(real_t p_scale)
{
	_scale = p_scale;
	if (_scale == 0) {
		_scale = CMP_EPSILON;
	}
	Renderer::canvas_light_set_texture_scale(canvas_light, _scale);
	item_rect_changed();
}

real_t Light2D::get_texture_scale() const { return _scale; }

void Light2D::set_max_distance(real_t p_distance)
{
	max_distance = p_distance;
	if (light_type == LIGHT_DIRECTIONAL) {
		Renderer::canvas_light_set_directional_distance(canvas_light, max_distance);
	}
}

real_t Light2D::get_max_distance() const { return max_distance; }

PackedStringArray Light2D::get_configuration_warnings() const
{
	PackedStringArray warnings = Node2D::get_configuration_warnings();

	if (light_type == LIGHT_POINT && texture.is_null()) {
		warnings.push_back(RTR(
			"A texture with the shape of the light must be supplied to the \"Texture\" property."));
	}

	return warnings;
}

Light2D::Light2D(LightType p_type) : light_type(p_type)
{
	if (Renderer::data) {
		canvas_light = Renderer::canvas_light_create();
		set_light_type(p_type);
	}
	set_notify_transform(true);
	set_hide_clip_children(true);
}

Light2D::~Light2D()
{
	if (canvas_light.is_valid() && Renderer::data) {
		Renderer::free_rid(canvas_light);
	}
}

#include "servers/display/display_server.hh"
#include "servers/display/display_server.hh"
#include "servers/display/display_server.hh"

// ---------------------------------------------------------------------------
// OccluderPolygon2D
// ---------------------------------------------------------------------------

#define LINE_GRAB_WIDTH 8

#ifdef DEBUG_ENABLED
Rect2 OccluderPolygon2D::_edit_get_rect() const
{
	if (rect_cache_dirty) {
		if (closed) {
			const Vector2* r = polygon.ptr();
			item_rect = Rect2();
			for (int i = 0; i < polygon.size(); i++) {
				Vector2 pos = r[i];
				if (i == 0) {
					item_rect.position = pos;
				}
				else {
					item_rect.expand_to(pos);
				}
			}
			rect_cache_dirty = false;
		}
		else {
			if (polygon.is_empty()) {
				item_rect = Rect2();
			}
			else {
				Vector2 d = Vector2(LINE_GRAB_WIDTH, LINE_GRAB_WIDTH);
				item_rect = Rect2(polygon[0] - d, 2 * d);
				for (int i = 1; i < polygon.size(); i++) {
					item_rect.expand_to(polygon[i] - d);
					item_rect.expand_to(polygon[i] + d);
				}
			}
		}
	}

	return item_rect;
}

#endif // DEBUG_ENABLED

void OccluderPolygon2D::set_polygon(const Vector<Vector2>& p_polygon)
{
	polygon = p_polygon;
	rect_cache_dirty = true;
	Renderer::canvas_occluder_polygon_set_shape(occ_polygon, p_polygon, closed);
	emit_changed();
	update_configuration_warning();
}

Vector<Vector2> OccluderPolygon2D::get_polygon() const { return polygon; }

void OccluderPolygon2D::set_closed(bool p_closed)
{
	if (closed == p_closed) {
		return;
	}
	closed = p_closed;
	if (polygon.size()) {
		Renderer::canvas_occluder_polygon_set_shape(occ_polygon, polygon, closed);
	}
	emit_changed();
}

bool OccluderPolygon2D::is_closed() const { return closed; }

void OccluderPolygon2D::set_cull_mode(CullMode p_mode)
{
	cull = p_mode;
	Renderer::canvas_occluder_polygon_set_cull_mode(
		occ_polygon, RSE::CanvasOccluderPolygonCullMode(p_mode));
}

OccluderPolygon2D::CullMode OccluderPolygon2D::get_cull_mode() const { return cull; }

RID OccluderPolygon2D::get_rid() const { return occ_polygon; }

OccluderPolygon2D::OccluderPolygon2D()
{
	occ_polygon = Renderer::canvas_occluder_polygon_create();
}

OccluderPolygon2D::~OccluderPolygon2D()
{
	ERR_FAIL_NULL(Renderer::data);
	Renderer::free_rid(occ_polygon);
}

bool OccluderPolygon2D::_edit_is_selected_on_click(const Vector2& p_point, double p_tolerance) const
{
	return false;
}

// ---------------------------------------------------------------------------
// LightOccluder2D
// ---------------------------------------------------------------------------

void LightOccluder2D::_physics_interpolated_changed()
{
	Renderer::canvas_light_occluder_set_interpolated(
		occluder, is_physics_interpolated());
}

#ifdef DEBUG_ENABLED
Rect2 LightOccluder2D::_edit_get_rect() const
{
	return occluder_polygon.is_valid() ? occluder_polygon->_edit_get_rect() : Rect2();
}

bool LightOccluder2D::_edit_is_selected_on_click(const Point2& p_point, double p_tolerance) const
{
	return occluder_polygon.is_valid()
			   ? occluder_polygon->_edit_is_selected_on_click(p_point, p_tolerance)
			   : false;
}
#endif // DEBUG_ENABLED

Ref<OccluderPolygon2D> LightOccluder2D::get_occluder_polygon() const { return occluder_polygon; }

void LightOccluder2D::set_occluder_light_mask(int p_mask)
{
	mask = p_mask;
	Renderer::canvas_light_occluder_set_light_mask(occluder, p_mask);
}

int LightOccluder2D::get_occluder_light_mask() const { return mask; }

PackedStringArray LightOccluder2D::get_configuration_warnings() const
{
	PackedStringArray warnings = Node2D::get_configuration_warnings();

	if (occluder_polygon.is_null()) {
		warnings.push_back(
			RTR("An occluder polygon must be set (or drawn) for this occluder to take effect."));
	}

	if (occluder_polygon.is_valid() && occluder_polygon->get_polygon().is_empty()) {
		warnings.push_back(
			RTR("The occluder polygon for this occluder is empty. Please draw a polygon."));
	}

	return warnings;
}

void LightOccluder2D::set_as_sdf_collision(bool p_enable)
{
	sdf_collision = p_enable;
	Renderer::canvas_light_occluder_set_as_sdf_collision(occluder, sdf_collision);
}

bool LightOccluder2D::is_set_as_sdf_collision() const { return sdf_collision; }

LightOccluder2D::LightOccluder2D()
{
	occluder = Renderer::canvas_light_occluder_create();

	set_notify_transform(true);
	set_as_sdf_collision(true);
}

LightOccluder2D::~LightOccluder2D()
{
	ERR_FAIL_NULL(Renderer::data);

	Renderer::free_rid(occluder);
}

void LightOccluder2D::set_occluder_polygon(Ref<OccluderPolygon2D> const&) {}

#undef LINE_GRAB_WIDTH

#include "servers/display/display_server.hh"
#include "servers/display/display_server.hh"
#include "servers/display/display_server.hh"

// ---------------------------------------------------------------------------
// Sprite2D
// ---------------------------------------------------------------------------

#ifdef DEBUG_ENABLED
bool Sprite2D::_edit_is_selected_on_click(const Point2& p_point, double p_tolerance) const
{
	return is_pixel_opaque(p_point);
}

Rect2 Sprite2D::_edit_get_rect() const { return get_rect(); }

bool Sprite2D::_edit_use_rect() const { return texture.is_valid(); }
#endif // DEBUG_ENABLED

Rect2 Sprite2D::get_anchorable_rect() const { return get_rect(); }

void Sprite2D::_get_rects(Rect2& r_src_rect, Rect2& r_dst_rect, bool& r_filter_clip_enabled) const
{
	Rect2 base_rect;

	if (region_enabled) {
		r_filter_clip_enabled = region_filter_clip_enabled;
		base_rect = region_rect;
	}
	else {
		r_filter_clip_enabled = false;
		base_rect = Rect2(0, 0, texture->get_width(), texture->get_height());
	}

	Size2 frame_size = base_rect.size / Size2(hframes, vframes);
	Point2 frame_offset = Point2(frame % hframes, frame / hframes);
	frame_offset *= frame_size;

	r_src_rect.size = frame_size;
	r_src_rect.position = base_rect.position + frame_offset;

	Point2 dest_offset = offset;
	if (centered) {
		dest_offset -= frame_size / 2;
	}

	if (get_viewport() && get_viewport()->is_snap_2d_transforms_to_pixel_enabled()) {
		dest_offset = (dest_offset + Point2(0.5, 0.5)).floor();
	}

	r_dst_rect = Rect2(dest_offset, frame_size);

	if (hflip) {
		r_dst_rect.size.x = -r_dst_rect.size.x;
	}
	if (vflip) {
		r_dst_rect.size.y = -r_dst_rect.size.y;
	}
}

Point2 Sprite2D::_get_rect_offset(const Size2i& p_size) const
{
	Point2 ofs = offset;
	if (centered) {
		ofs -= Size2(p_size) / 2;
	}

	if (get_viewport() && get_viewport()->is_snap_2d_transforms_to_pixel_enabled()) {
		ofs = (ofs + Point2(0.5, 0.5)).floor();
	}

	return ofs;
}

Sprite2D::Sprite2D() { node_type_flags |= NODE_FLAG_SPRITE_2D; }

void Sprite2D::_notification(int p_what)
{
	switch (p_what) {
	case NOTIFICATION_ACCESSIBILITY_UPDATE: {
		RID ae = get_accessibility_element();
		ERR_FAIL_COND(ae.is_null());

		Rect2 dst_rect = get_rect();

		AccessibilityServer::update_set_role(
			ae, AccessibilityServerEnums::AccessibilityRole::ROLE_IMAGE);
		AccessibilityServer::update_set_transform(ae, get_transform());
		AccessibilityServer::update_set_bounds(ae, dst_rect);
	} break;

	case NOTIFICATION_DRAW: {
		if (texture.is_null()) {
			return;
		}

		RID ci = get_canvas_item();

		Rect2 src_rect, dst_rect;
		bool filter_clip_enabled;
		_get_rects(src_rect, dst_rect, filter_clip_enabled);

		texture->draw_rect_region(
			ci, dst_rect, src_rect, Color(1, 1, 1), false, filter_clip_enabled);
	} break;
	}
}

Ref<Texture2D> Sprite2D::get_texture() const { return texture; }

bool Sprite2D::is_centered() const { return centered; }

Point2 Sprite2D::get_offset() const { return offset; }

bool Sprite2D::is_flipped_h() const { return hflip; }

bool Sprite2D::is_flipped_v() const { return vflip; }

bool Sprite2D::is_region_enabled() const { return region_enabled; }

void Sprite2D::set_region_rect(const Rect2& p_region_rect)
{
	if (region_rect == p_region_rect) {
		return;
	}

	region_rect = p_region_rect;

	if (region_enabled) {
		item_rect_changed();
	}
}

Rect2 Sprite2D::get_region_rect() const { return region_rect; }

bool Sprite2D::is_region_filter_clip_enabled() const { return region_filter_clip_enabled; }

int Sprite2D::get_frame() const { return frame; }

void Sprite2D::set_frame_coords(const Vector2i& p_coord)
{
	ERR_FAIL_INDEX(p_coord.x, hframes);
	ERR_FAIL_INDEX(p_coord.y, vframes);

	set_frame(p_coord.y * hframes + p_coord.x);
}

Vector2i Sprite2D::get_frame_coords() const { return Vector2i(frame % hframes, frame / hframes); }

int Sprite2D::get_vframes() const { return vframes; }

int Sprite2D::get_hframes() const { return hframes; }

bool Sprite2D::is_pixel_opaque(const Point2& p_point) const
{
	if (texture.is_null()) {
		return false;
	}

	if (texture->get_size().width == 0 || texture->get_size().height == 0) {
		return false;
	}

	Rect2 src_rect, dst_rect;
	bool filter_clip_enabled;
	_get_rects(src_rect, dst_rect, filter_clip_enabled);
	dst_rect.size = dst_rect.size.abs();

	if (!dst_rect.has_point(p_point)) {
		return false;
	}

	Vector2 q = (p_point - dst_rect.position) / dst_rect.size;
	if (hflip) {
		q.x = 1.0f - q.x;
	}
	if (vflip) {
		q.y = 1.0f - q.y;
	}
	q = q * src_rect.size + src_rect.position;
	TextureRepeat repeat_mode = get_texture_repeat_in_tree();
	bool is_repeat = repeat_mode == TEXTURE_REPEAT_ENABLED || repeat_mode == TEXTURE_REPEAT_MIRROR;
	bool is_mirrored_repeat = repeat_mode == TEXTURE_REPEAT_MIRROR;
	if (is_repeat) {
		int mirror_x = 0;
		int mirror_y = 0;
		if (is_mirrored_repeat) {
			mirror_x = (int)(q.x / texture->get_size().width);
			mirror_y = (int)(q.y / texture->get_size().height);
		}
		q.x = Math::fmod(q.x, texture->get_size().width);
		q.y = Math::fmod(q.y, texture->get_size().height);
		if (mirror_x % 2 == 1) {
			q.x = texture->get_size().width - q.x - 1;
		}
		if (mirror_y % 2 == 1) {
			q.y = texture->get_size().height - q.y - 1;
		}
	}
	else {
		q = q.min(texture->get_size() - Vector2(1, 1));
	}

	return texture->is_pixel_opaque((int)q.x, (int)q.y);
}

bool Sprite2D::is_editor_region_rect_draggable() const
{
	return hframes <= 1 && vframes <= 1 && region_enabled;
}

Rect2 Sprite2D::get_rect() const
{
	if (texture.is_null()) {
		return Rect2(0, 0, 1, 1);
	}

	Size2i s;

	if (region_enabled) {
		s = region_rect.size;
	}
	else {
		s = texture->get_size();
	}

	s = s / Point2(hframes, vframes);

	Point2 ofs = _get_rect_offset(s);

	if (s == Size2(0, 0)) {
		s = Size2(1, 1);
	}

	return Rect2(ofs, s);
}

void Sprite2D::set_texture(const Ref<Texture2D>& p_texture)
{
	if (p_texture == texture) {
		return;
	}
	texture = p_texture;
	queue_redraw();
	item_rect_changed();
}

void Sprite2D::set_centered(bool p_center)
{
	if (centered == p_center) {
		return;
	}
	centered = p_center;
	queue_redraw();
	item_rect_changed();
}

void Sprite2D::set_offset(const Point2& p_offset)
{
	if (offset == p_offset) {
		return;
	}
	offset = p_offset;
	queue_redraw();
	item_rect_changed();
}

void Sprite2D::set_flip_h(bool p_flip)
{
	if (hflip == p_flip) {
		return;
	}
	hflip = p_flip;
	queue_redraw();
}

void Sprite2D::set_flip_v(bool p_flip)
{
	if (vflip == p_flip) {
		return;
	}
	vflip = p_flip;
	queue_redraw();
}

void Sprite2D::set_region_enabled(bool p_enabled)
{
	if (region_enabled == p_enabled) {
		return;
	}
	region_enabled = p_enabled;
	queue_redraw();
	item_rect_changed();
}

void Sprite2D::set_region_filter_clip_enabled(bool p_enabled)
{
	if (region_filter_clip_enabled == p_enabled) {
		return;
	}
	region_filter_clip_enabled = p_enabled;
	queue_redraw();
}

void Sprite2D::set_frame(int p_frame)
{
	ERR_FAIL_INDEX(p_frame, vframes * hframes);
	if (frame == p_frame) {
		return;
	}
	frame = p_frame;
	queue_redraw();
	item_rect_changed();
}

void Sprite2D::set_vframes(int p_amount)
{
	ERR_FAIL_COND_MSG(p_amount < 1, "Amount of vframes cannot be smaller than 1.");
	if (vframes == p_amount) {
		return;
	}
	vframes = p_amount;
	if (frame >= vframes * hframes) {
		frame = 0;
	}
	queue_redraw();
	item_rect_changed();
}

void Sprite2D::set_hframes(int p_amount)
{
	ERR_FAIL_COND_MSG(p_amount < 1, "Amount of hframes cannot be smaller than 1.");
	if (hframes == p_amount) {
		return;
	}
	hframes = p_amount;
	if (frame >= vframes * hframes) {
		frame = 0;
	}
	queue_redraw();
	item_rect_changed();
}

#include "servers/display/display_server.hh"

// ---------------------------------------------------------------------------
// AnimatedSprite2D
// ---------------------------------------------------------------------------

class AnimatedSprite2D : public Node2D
{
	Ref<SpriteFrames> frames;
	String autoplay;

	bool playing = false;
	String animation = SceneString(default_);
	int frame = 0;
	float speed_scale = 1.0;
	float custom_speed_scale = 1.0;

	bool centered = true;
	Point2 offset;

	real_t frame_speed_scale = 1.0;
	real_t frame_progress = 0.0;

	bool hflip = false;
	bool vflip = false;

	double _get_frame_duration();
	void _calc_frame_speed_scale();
	void _stop_internal(bool p_reset);

	Rect2 _get_rect() const;

protected:

public:
#ifdef DEBUG_ENABLED
	virtual Rect2 _edit_get_rect() const override;
	virtual bool _edit_use_rect() const override;
#endif // DEBUG_ENABLED

	virtual Rect2 get_anchorable_rect() const override;

	void set_sprite_frames(const Ref<SpriteFrames>& p_frames);
	Ref<SpriteFrames> get_sprite_frames() const;

	void play_backwards(const String& p_name = String());
	void pause();
	void stop();

	bool is_playing() const;

	void set_animation(const String& p_name);
	String get_animation() const;

	void set_autoplay(const String& p_name);
	String get_autoplay() const;

	void set_frame(int p_frame);
	int get_frame() const;

	void set_frame_progress(real_t p_progress);
	real_t get_frame_progress() const;

	void set_speed_scale(float p_speed_scale);
	float get_speed_scale() const;
	float get_playing_speed() const;

	void set_centered(bool p_center);
	bool is_centered() const;

	void set_offset(const Point2& p_offset);
	Point2 get_offset() const;

	void set_flip_h(bool p_flip);
	bool is_flipped_h() const;

	void set_flip_v(bool p_flip);
	bool is_flipped_v() const;

	PackedStringArray get_configuration_warnings() const override;

#ifdef TOOLS_ENABLED
	virtual void get_argument_options(
		const String& p_function, int p_idx, List<String>* r_options) const;
#endif // TOOLS_ENABLED

	AnimatedSprite2D();
};

#include "servers/display/display_server.hh"
#include "servers/display/display_server.hh"

#ifdef DEBUG_ENABLED
Rect2 AnimatedSprite2D::_edit_get_rect() const { return _get_rect(); }

bool AnimatedSprite2D::_edit_use_rect() const
{
	if (frames.is_null() || !frames->has_animation(animation)) {
		return false;
	}
	if (frame < 0 || frame >= frames->get_frame_count(animation)) {
		return false;
	}

	Ref<Texture2D> t;
	if (!animation.is_empty()) {
		t = frames->get_frame_texture(animation, frame);
	}
	return t.is_valid();
}
#endif // DEBUG_ENABLED

Rect2 AnimatedSprite2D::get_anchorable_rect() const { return _get_rect(); }

Rect2 AnimatedSprite2D::_get_rect() const
{
	if (frames.is_null() || !frames->has_animation(animation)) {
		return Rect2();
	}
	if (frame < 0 || frame >= frames->get_frame_count(animation)) {
		return Rect2();
	}

	Ref<Texture2D> t;
	if (!animation.is_empty()) {
		t = frames->get_frame_texture(animation, frame);
	}
	if (t.is_null()) {
		return Rect2();
	}
	Size2 s = t->get_size();

	Point2 ofs = offset;
	if (centered) {
		ofs -= s / 2;
	}

	if (s == Size2(0, 0)) {
		s = Size2(1, 1);
	}

	return Rect2(ofs, s);
}

Ref<SpriteFrames> AnimatedSprite2D::get_sprite_frames() const { return frames; }

int AnimatedSprite2D::get_frame() const { return frame; }

void AnimatedSprite2D::set_frame_progress(real_t p_progress) { frame_progress = p_progress; }

real_t AnimatedSprite2D::get_frame_progress() const { return frame_progress; }

void AnimatedSprite2D::set_speed_scale(float p_speed_scale) { speed_scale = p_speed_scale; }

float AnimatedSprite2D::get_speed_scale() const { return speed_scale; }

float AnimatedSprite2D::get_playing_speed() const
{
	if (!playing) {
		return 0;
	}
	return speed_scale * custom_speed_scale;
}

bool AnimatedSprite2D::is_centered() const { return centered; }

Point2 AnimatedSprite2D::get_offset() const { return offset; }

bool AnimatedSprite2D::is_flipped_h() const { return hflip; }

bool AnimatedSprite2D::is_flipped_v() const { return vflip; }

bool AnimatedSprite2D::is_playing() const { return playing; }

void AnimatedSprite2D::set_autoplay(const String& p_name)
{
	if (is_inside_tree() && !Engine::is_editor_hint()) {
		WARN_PRINT("Setting autoplay after the node has been added to the scene has no effect.");
	}

	autoplay = p_name;
}

String AnimatedSprite2D::get_autoplay() const { return autoplay; }

void AnimatedSprite2D::pause() { _stop_internal(false); }

void AnimatedSprite2D::stop() { _stop_internal(true); }

double AnimatedSprite2D::_get_frame_duration()
{
	if (frames.is_valid() && frames->has_animation(animation)) {
		return frames->get_frame_duration(animation, frame);
	}
	return 1.0;
}

void AnimatedSprite2D::_calc_frame_speed_scale()
{
	frame_speed_scale = 1.0 / _get_frame_duration();
}

String AnimatedSprite2D::get_animation() const { return animation; }

PackedStringArray AnimatedSprite2D::get_configuration_warnings() const
{
	PackedStringArray warnings = Node2D::get_configuration_warnings();
	if (frames.is_null()) {
		warnings.push_back(
			RTR("A SpriteFrames resource must be created or set in the \"Sprite Frames\" property "
				"in order for AnimatedSprite2D to display frames."));
	}
	return warnings;
}

#ifdef TOOLS_ENABLED
void AnimatedSprite2D::get_argument_options(
	const String& p_function, int p_idx, List<String>* r_options) const
{
	const String pf = p_function;
	if (p_idx == 0 && frames.is_valid()) {
		if (pf == "play" || pf == "play_backwards" || pf == "set_animation" ||
			pf == "set_autoplay") {
			List<String> al;
			frames->get_animation_list(&al);
			for (const String& name : al) {
				r_options->push_back(String(name).quote());
			}
		}
	}
	Node2D::get_argument_options(p_function, p_idx, r_options);
}
#endif // TOOLS_ENABLED

AnimatedSprite2D::AnimatedSprite2D() {}

void AnimatedSprite2D::_stop_internal(bool) {}

#include "servers/display/display_server.hh"

// ---------------------------------------------------------------------------
// MeshInstance2D
// ---------------------------------------------------------------------------

class NavigationPolygon;
class NavigationMeshSourceGeometryData2D;

class MeshInstance2D : public Node2D
{
	Ref<Mesh> mesh;

	Ref<Texture2D> texture;

protected:
	void _notification(int p_what);
	VOLTAIRE_NOTIFICATION(MeshInstance2D, Node2D)

public:
#ifdef DEBUG_ENABLED
	virtual Rect2 _edit_get_rect() const override;
	virtual bool _edit_use_rect() const override;
#endif // DEBUG_ENABLED

	void set_mesh(const Ref<Mesh>& p_mesh);
	Ref<Mesh> get_mesh() const;

	void set_texture(const Ref<Texture2D>& p_texture);
	Ref<Texture2D> get_texture() const;

private:
	static RID _navmesh_source_geometry_parser;

public:
#ifndef NAVIGATION_2D_DISABLED
	static void navmesh_parse_init();
	static void navmesh_parse_source_geometry(const Ref<NavigationPolygon>& p_navigation_mesh,
		Ref<NavigationMeshSourceGeometryData2D> p_source_geometry_data, Node* p_node);
#endif // NAVIGATION_2D_DISABLED

	virtual PackedStringArray get_configuration_warnings() const override;
};

#ifndef NAVIGATION_2D_DISABLED
#include <thirdparty/clipper2/include/clipper2/clipper.h>
#include "servers/display/display_server.hh"
#endif // NAVIGATION_2D_DISABLED

RID MeshInstance2D::_navmesh_source_geometry_parser;

void MeshInstance2D::_notification(int p_what)
{
	switch (p_what) {
	case NOTIFICATION_DRAW: {
		if (mesh.is_valid()) {
			draw_mesh(mesh.ptr(), texture);
		}
	} break;
	}
}

Ref<Mesh> MeshInstance2D::get_mesh() const { return mesh; }

Ref<Texture2D> MeshInstance2D::get_texture() const { return texture; }

#ifdef DEBUG_ENABLED
Rect2 MeshInstance2D::_edit_get_rect() const
{
	if (mesh.is_valid()) {
		AABB aabb = mesh->get_aabb();
		return Rect2(aabb.position.x, aabb.position.y, aabb.size.x, aabb.size.y);
	}

	return Node2D::_edit_get_rect();
}

bool MeshInstance2D::_edit_use_rect() const { return mesh.is_valid(); }
#endif // DEBUG_ENABLED

PackedStringArray MeshInstance2D::get_configuration_warnings() const
{
	PackedStringArray warnings = Node2D::get_configuration_warnings();
	if (mesh.is_null()) {
		warnings.push_back(RTR("MeshInstance2D requires a Mesh to render anything. Please add a "
							   "mesh resource for it!"));
	}
	return warnings;
}

#include "servers/display/display_server.hh"

// ---------------------------------------------------------------------------
// MultiMeshInstance2D
// ---------------------------------------------------------------------------

class NavigationPolygon;
class NavigationMeshSourceGeometryData2D;

class MultiMeshInstance2D : public Node2D
{
	Ref<MultiMesh> multimesh;

	Ref<Texture2D> texture;

	void _refresh_interpolated();

protected:
	virtual void _physics_interpolated_changed() override;
	void _notification(int p_what);
	VOLTAIRE_NOTIFICATION(MultiMeshInstance2D, Node2D)

public:
#ifdef DEBUG_ENABLED
	virtual Rect2 _edit_get_rect() const override;
#endif // DEBUG_ENABLED

	void set_multimesh(const Ref<MultiMesh>& p_multimesh);
	Ref<MultiMesh> get_multimesh() const;

	void set_texture(const Ref<Texture2D>& p_texture);
	Ref<Texture2D> get_texture() const;

private:
	static RID _navmesh_source_geometry_parser;

public:
#ifndef NAVIGATION_2D_DISABLED
	static void navmesh_parse_init();
	static void navmesh_parse_source_geometry(const Ref<NavigationPolygon>& p_navigation_mesh,
		Ref<NavigationMeshSourceGeometryData2D> p_source_geometry_data, Node* p_node);
#endif // NAVIGATION_2D_DISABLED

	MultiMeshInstance2D() = default;
	~MultiMeshInstance2D() = default;
};

#ifndef NAVIGATION_2D_DISABLED
#include <thirdparty/clipper2/include/clipper2/clipper.h>
#include "servers/display/display_server.hh"
#endif // NAVIGATION_2D_DISABLED

RID MultiMeshInstance2D::_navmesh_source_geometry_parser;

void MultiMeshInstance2D::_refresh_interpolated()
{
	if (is_inside_tree() && multimesh.is_valid()) {
		bool interpolated = is_physics_interpolated_and_enabled();
		multimesh->set_physics_interpolated(interpolated);
	}
}

void MultiMeshInstance2D::_physics_interpolated_changed()
{
	CanvasItem::_physics_interpolated_changed();
	_refresh_interpolated();
}

void MultiMeshInstance2D::_notification(int p_what)
{
	switch (p_what) {
	case NOTIFICATION_ENTER_TREE: {
		_refresh_interpolated();
		break;
	}
	case NOTIFICATION_DRAW: {
		if (multimesh.is_valid()) {
			draw_multimesh(multimesh.ptr(), texture);
		}
	} break;
	}
}

Ref<MultiMesh> MultiMeshInstance2D::get_multimesh() const { return multimesh; }

Ref<Texture2D> MultiMeshInstance2D::get_texture() const { return texture; }

#ifdef DEBUG_ENABLED
Rect2 MultiMeshInstance2D::_edit_get_rect() const
{
	if (multimesh.is_valid()) {
		AABB aabb = multimesh->get_aabb();
		return Rect2(aabb.position.x, aabb.position.y, aabb.size.x, aabb.size.y);
	}

	return Node2D::_edit_get_rect();
}
#endif // DEBUG_ENABLED

#include "servers/display/display_server.hh"
#include "servers/display/display_server.hh"
#include "servers/display/display_server.hh"

// ---------------------------------------------------------------------------
// Polygon2D
// ---------------------------------------------------------------------------

#ifndef NAVIGATION_2D_DISABLED
#include "servers/display/display_server.hh"

RID Polygon2D::_navmesh_source_geometry_parser;
#endif // NAVIGATION_2D_DISABLED

#ifdef TOOLS_ENABLED

void Polygon2D::_edit_set_pivot(const Point2& p_pivot)
{
	set_position(get_transform().xform(p_pivot));
	set_offset(get_offset() - p_pivot);
}

Point2 Polygon2D::_edit_get_pivot() const { return Vector2(); }

bool Polygon2D::_edit_use_pivot() const { return true; }
#endif // TOOLS_ENABLED

#ifdef DEBUG_ENABLED
Rect2 Polygon2D::_edit_get_rect() const
{
	if (rect_cache_dirty) {
		int l = polygon.size();
		const Vector2* r = polygon.ptr();
		item_rect = Rect2();
		for (int i = 0; i < l; i++) {
			Vector2 pos = r[i] + offset;
			if (i == 0) {
				item_rect.position = pos;
			}
			else {
				item_rect.expand_to(pos);
			}
		}
		rect_cache_dirty = false;
	}

	return item_rect;
}

bool Polygon2D::_edit_use_rect() const { return polygon.size() > 0; }

#endif // DEBUG_ENABLED

Vector<Vector2> Polygon2D::get_polygon() const { return polygon; }

void Polygon2D::set_internal_vertex_count(int p_count) { internal_vertices = p_count; }

int Polygon2D::get_internal_vertex_count() const { return internal_vertices; }

Vector<Vector2> Polygon2D::get_uv() const { return uv; }

Color Polygon2D::get_color() const { return color; }

Vector<Color> Polygon2D::get_vertex_colors() const { return vertex_colors; }

Ref<Texture2D> Polygon2D::get_texture() const { return texture; }

Vector2 Polygon2D::get_texture_offset() const { return tex_ofs; }

real_t Polygon2D::get_texture_rotation() const { return tex_rot; }

Size2 Polygon2D::get_texture_scale() const { return tex_scale; }

bool Polygon2D::get_invert() const { return invert; }

bool Polygon2D::get_antialiased() const { return antialiased; }

real_t Polygon2D::get_invert_border() const { return invert_border; }

Vector2 Polygon2D::get_offset() const { return offset; }

void Polygon2D::add_bone(const NodePath& p_path, const Vector<float>& p_weights)
{
	bone_weights.push_back(Bone(p_path, p_weights));
}

int Polygon2D::get_bone_count() const { return bone_weights.size(); }

NodePath Polygon2D::get_bone_path(int p_index) const
{
	ERR_FAIL_INDEX_V(p_index, bone_weights.size(), NodePath());
	return bone_weights[p_index].first;
}

const Vector<float>& Polygon2D::get_bone_weights(int p_index) const
{
	static const Vector<float> EMPTY;
	ERR_FAIL_INDEX_V(p_index, bone_weights.size(), EMPTY);
	return bone_weights[p_index].second;
}

void Polygon2D::erase_bone(int p_idx)
{
	ERR_FAIL_INDEX(p_idx, bone_weights.size());
	bone_weights.remove_at(p_idx);
}

void Polygon2D::clear_bones() { bone_weights.clear(); }

NodePath Polygon2D::get_skeleton() const { return skeleton; }

Polygon2D::Polygon2D() { mesh = Renderer::mesh_create(); }

Polygon2D::~Polygon2D()
{
	// This will free the internally-allocated mesh instance, if allocated.
	ERR_FAIL_NULL(Renderer::data);
	Renderer::canvas_item_attach_skeleton(get_canvas_item(), RID());
	Renderer::free_rid(mesh);
}

void Polygon2D::set_offset(const Vector2& p_offset) {}

bool Polygon2D::_edit_is_selected_on_click(const Vector2& p_point, double p_tolerance) const
{
	return false;
}

#include "servers/display/display_server.hh"
#include "servers/display/display_server.hh"

#ifdef TOOLS_ENABLED
#include "servers/display/display_server.hh"
#endif // TOOLS_ENABLED

// ---------------------------------------------------------------------------
// Bone2D
// ---------------------------------------------------------------------------

#ifdef TOOLS_ENABLED
bool Bone2D::_editor_get_show_bone_gizmo() const { return _editor_show_bone_gizmo; }
#endif // TOOLS_ENABLED

Transform2D Bone2D::get_rest() const { return rest; }

Transform2D Bone2D::get_skeleton_rest() const
{
	if (parent_bone) {
		return parent_bone->get_skeleton_rest() * rest;
	}
	else {
		return rest;
	}
}

void Bone2D::apply_rest() { set_transform(rest); }

int Bone2D::get_index_in_skeleton() const
{
	ERR_FAIL_NULL_V(skeleton, -1);
	skeleton->_update_bone_setup();
	return skeleton_index;
}

PackedStringArray Bone2D::get_configuration_warnings() const
{
	PackedStringArray warnings = Node2D::get_configuration_warnings();
	if (!skeleton) {
		if (parent_bone) {
			warnings.push_back(RTR("This Bone2D chain should end at a Skeleton2D node."));
		}
		else {
			warnings.push_back(
				RTR("A Bone2D only works with a Skeleton2D or another Bone2D as parent node."));
		}
	}

	if (rest == Transform2D(0, 0, 0, 0, 0, 0)) {
		warnings.push_back(
			RTR("This bone lacks a proper REST pose. Go to the Skeleton2D node and set one."));
	}

	return warnings;
}

bool Bone2D::get_autocalculate_length_and_angle() const { return autocalculate_length_and_angle; }

real_t Bone2D::get_length() const { return length; }

real_t Bone2D::get_bone_angle() const { return bone_angle; }

Bone2D::Bone2D()
{
	node_type_flags |= NODE_FLAG_BONE_2D;
	skeleton = nullptr;
	parent_bone = nullptr;
	skeleton_index = -1;
	length = 16;
	bone_angle = 0;
	autocalculate_length_and_angle = true;
	set_notify_local_transform(true);
	set_hide_clip_children(true);
	// this is a clever hack so the bone knows no rest has been set yet, allowing to show an error.
	for (int i = 0; i < 3; i++) {
		rest[i] = Vector2(0, 0);
	}
	copy_transform_to_cache = true;
}

Bone2D::~Bone2D()
{
#ifdef TOOLS_ENABLED
	if (!editor_gizmo_rid.is_null()) {
		ERR_FAIL_NULL(Renderer::data);
		Renderer::free_rid(editor_gizmo_rid);
	}
#endif // TOOLS_ENABLED
}

// ---------------------------------------------------------------------------
// Skeleton2D
// ---------------------------------------------------------------------------

void Skeleton2D::_update_transform()
{
	if (bone_setup_dirty) {
		_update_bone_setup();
		return; // above will update transform anyway
	}
	if (!transform_dirty) {
		return;
	}

	transform_dirty = false;

	for (uint32_t i = 0; i < bones.size(); i++) {
		ERR_CONTINUE(tuple_get<1>(bones[i]) >= (int)i);
		if (tuple_get<1>(bones[i]) >= 0) {
			tuple_get<2>(bones[i]) =
				tuple_get<2>(bones[tuple_get<1>(bones[i])]) * tuple_get<0>(bones[i])->get_transform();
		}
		else {
			tuple_get<2>(bones[i]) = tuple_get<0>(bones[i])->get_transform();
		}
	}

	for (uint32_t i = 0; i < bones.size(); i++) {
		Transform2D final_xform = tuple_get<2>(bones[i]) * tuple_get<3>(bones[i]);
		Renderer::skeleton_bone_set_transform_2d(skeleton, i, final_xform);
	}
}

int Skeleton2D::get_bone_count() const
{
	ERR_FAIL_COND_V(!is_inside_tree(), 0);

	if (bone_setup_dirty) {
		// TODO: Is this necessary? It doesn't seem to change bones.size()
		const_cast<Skeleton2D*>(this)->_update_bone_setup();
	}

	return bones.size();
}

Bone2D* Skeleton2D::get_bone(int p_idx)
{
	ERR_FAIL_COND_V(!is_inside_tree(), nullptr);
	ERR_FAIL_INDEX_V(p_idx, (int)bones.size(), nullptr);

	return tuple_get<0>(bones[p_idx]);
}

void Skeleton2D::_update_process_mode()
{
	bool process = modification_stack.is_valid() && is_inside_tree();
	if (!process) {
		// We might have another reason to process.
		process = is_physics_interpolated_and_enabled() && is_visible_in_tree();
	}

	set_process_internal(process);
	set_physics_process_internal(process);
}

void Skeleton2D::_ensure_update_interpolation_data()
{
	uint64_t tick = Engine::get_physics_frames();

	if (_interpolation_data.second.first != tick) {
		_interpolation_data.first.second = _interpolation_data.first.first;
		_interpolation_data.second.first = tick;
	}
}

void Skeleton2D::_physics_interpolated_changed() { _update_process_mode(); }

void Skeleton2D::_notification(int p_what)
{
	switch (p_what) {
	case NOTIFICATION_READY: {
		if (bone_setup_dirty) {
			_update_bone_setup();
		}
		if (transform_dirty) {
			_update_transform();
		}
		request_ready();
	} break;

	case NOTIFICATION_ENTER_TREE: {
		_update_process_mode();

		if (is_physics_interpolated_and_enabled()) {
			_interpolation_data.first.first = get_global_transform();
			_interpolation_data.first.second = _interpolation_data.first.first;
		}
	} break;

	case NOTIFICATION_TRANSFORM_CHANGED: {
		if (is_physics_interpolated_and_enabled()) {
			_ensure_update_interpolation_data();
			if (Engine::is_in_physics_frame()) {
				_interpolation_data.first.first = get_global_transform();
			}
		}
		else {
			Renderer::skeleton_set_base_transform_2d(skeleton, get_global_transform());
		}
	} break;

	case NOTIFICATION_RESET_PHYSICS_INTERPOLATION: {
		_interpolation_data.first.first = get_global_transform();
		_interpolation_data.first.second = _interpolation_data.first.first;
	} break;

	case NOTIFICATION_INTERNAL_PROCESS: {
		if (is_physics_interpolated_and_enabled()) {
			Transform2D res;
			TransformInterpolator::interpolate_transform_2d(_interpolation_data.first.second,
				_interpolation_data.first.first, res,
				Engine::get_physics_interpolation_fraction());
			Renderer::skeleton_set_base_transform_2d(skeleton, res);
		}
		if (modification_stack.is_valid()) {
			execute_modifications(get_process_delta_time(),
				SkeletonModificationStack2D::EXECUTION_MODE::execution_mode_process);
		}
	} break;

	case NOTIFICATION_INTERNAL_PHYSICS_PROCESS: {
		if (is_physics_interpolated_and_enabled()) {
			_ensure_update_interpolation_data();
			_interpolation_data.first.first = get_global_transform();
		}
		if (modification_stack.is_valid()) {
			execute_modifications(get_physics_process_delta_time(),
				SkeletonModificationStack2D::EXECUTION_MODE::execution_mode_physics_process);
		}
	} break;

	case NOTIFICATION_POST_ENTER_TREE: {
		set_modification_stack(modification_stack);
	} break;

	case NOTIFICATION_VISIBILITY_CHANGED: {
		_update_process_mode();
	} break;

#ifdef TOOLS_ENABLED
	case NOTIFICATION_DRAW: {
		if (Engine::is_editor_hint()) {
			if (modification_stack.is_valid()) {
				modification_stack->draw_editor_gizmos();
			}
		}
	} break;
#endif // TOOLS_ENABLED
	}
}

RID Skeleton2D::get_skeleton() const { return skeleton; }

void Skeleton2D::set_bone_local_pose_override(
	int p_bone_idx, Transform2D p_override, real_t p_amount, bool p_persistent)
{
	ERR_FAIL_INDEX_MSG(p_bone_idx, (int)bones.size(), "Bone index is out of range!");
	tuple_get<4>(bones[p_bone_idx]) = p_override;
	tuple_get<5>(bones[p_bone_idx]) = p_amount;
	tuple_get<6>(bones[p_bone_idx]) = p_persistent;
}

Transform2D Skeleton2D::get_bone_local_pose_override(int p_bone_idx)
{
	ERR_FAIL_INDEX_V_MSG(
		p_bone_idx, (int)bones.size(), Transform2D(), "Bone index is out of range!");
	return tuple_get<4>(bones[p_bone_idx]);
}

void Skeleton2D::set_modification_stack(Ref<SkeletonModificationStack2D> p_stack)
{
	if (modification_stack.is_valid()) {
		modification_stack->is_setup = false;
		modification_stack->set_skeleton(nullptr);
	}
	modification_stack = p_stack;
	if (modification_stack.is_valid() && is_inside_tree()) {
		modification_stack->set_skeleton(this);
		modification_stack->setup();

#ifdef TOOLS_ENABLED
		modification_stack->set_editor_gizmos_dirty(true);
#endif // TOOLS_ENABLED
	}
	_update_process_mode();
}

Ref<SkeletonModificationStack2D> Skeleton2D::get_modification_stack() const
{
	return modification_stack;
}

Skeleton2D::Skeleton2D()
{
	skeleton = Renderer::skeleton_create();
	set_notify_transform(true);
	set_hide_clip_children(true);
}

Skeleton2D::~Skeleton2D()
{
	ERR_FAIL_NULL(Renderer::data);
	Renderer::free_rid(skeleton);
}

void Skeleton2D::_update_bone_setup() {}

#include "servers/display/display_server.hh"
#include "servers/display/display_server.hh"
#include "servers/display/display_server.hh"
#include "servers/display/display_server.hh"
#include "servers/display/display_server.hh"
#include "servers/display/display_server.hh"

// ---------------------------------------------------------------------------
// CanvasItem
// ---------------------------------------------------------------------------

#define ERR_DRAW_GUARD                                                                             \
	ERR_FAIL_COND_MSG(!drawing,                                                                    \
		"Drawing is only allowed inside this node's `_draw()`, functions connected to "            \
		"its `draw` signal, or when it receives NOTIFICATION_DRAW.")

#ifdef DEBUG_ENABLED
bool CanvasItem::_edit_is_selected_on_click(const Point2& p_point, double p_tolerance) const
{
	if (_edit_use_rect()) {
		return _edit_get_rect().has_point(p_point);
	}
	else {
		return p_point.length() < p_tolerance;
	}
}
#endif // DEBUG_ENABLED

#ifdef TOOLS_ENABLED
Transform2D CanvasItem::_edit_get_transform() const
{
	return Transform2D(_edit_get_rotation(), _edit_get_position() + _edit_get_pivot());
}
#endif // TOOLS_ENABLED

bool CanvasItem::is_visible_in_tree() const
{
	ERR_READ_THREAD_GUARD_V(false);
	const CanvasItemState* cs = _ensure_ci();
	return cs->visible && cs->parent_visible_in_tree;
}

void CanvasItem::_propagate_visibility_changed(bool p_parent_visible_in_tree)
{
	CanvasItemState* cs = _ensure_ci();
	cs->parent_visible_in_tree = p_parent_visible_in_tree;
	if (!cs->visible) {
		return;
	}

	_handle_visibility_change(p_parent_visible_in_tree);
}

void CanvasItem::set_visible(bool p_visible)
{
	CanvasItemState* cs = _ensure_ci();
	if (cs->visible == p_visible) {
		return;
	}
	cs->visible = p_visible;
	if (canvas_item.is_valid()) {
		Renderer::canvas_item_set_visible(canvas_item, cs->visible);
	}
	if (is_inside_tree()) {
		_handle_visibility_change(cs->visible && cs->parent_visible_in_tree);
	}
}

void CanvasItem::show()
{
	ERR_MAIN_THREAD_GUARD;
	set_visible(true);
}

void CanvasItem::hide()
{
	ERR_MAIN_THREAD_GUARD;
	set_visible(false);
}

bool CanvasItem::is_visible() const
{
	ERR_READ_THREAD_GUARD_V(false);
	return _ensure_ci()->visible;
}

CanvasItem* CanvasItem::current_item_drawn = nullptr;

CanvasItem* CanvasItem::get_current_item_drawn() { return current_item_drawn; }

Transform2D CanvasItem::get_global_transform_with_canvas() const
{
	ERR_READ_THREAD_GUARD_V(Transform2D());
	const CanvasItemState* cs = _ensure_ci();
	if (cs->canvas_layer) {
		return cs->canvas_layer->get_final_transform() * get_global_transform();
	}
	else if (is_inside_tree()) {
		return get_viewport()->get_canvas_transform() * get_global_transform();
	}
	else {
		return get_global_transform();
	}
}

Transform2D CanvasItem::get_screen_transform() const
{
	ERR_READ_THREAD_GUARD_V(Transform2D());
	ERR_FAIL_COND_V(!is_inside_tree(), Transform2D());
	return get_viewport()->get_popup_base_transform() * get_global_transform_with_canvas();
}

CanvasItem* CanvasItem::get_parent_item() const
{
	if (_ensure_ci()->top_level) {
		return nullptr;
	}
	return node_as_canvas_item(get_parent());
}

Transform2D CanvasItem::get_global_transform() const
{
	ERR_READ_THREAD_GUARD_V(Transform2D());
	CanvasItemState* cs = _ensure_ci();

	if (_is_global_invalid()) {
		const CanvasItem* pi = get_parent_item();
		Transform2D new_global;
		if (pi) {
			new_global = pi->get_global_transform() * get_transform();
		}
		else {
			new_global = get_transform();
		}

		cs->global_transform = new_global;
		_set_global_invalid(false);
	}

	return cs->global_transform;
}

// Same as get_global_transform() but no reset for `global_invalid`.
Transform2D CanvasItem::get_global_transform_const() const
{
	CanvasItemState* cs = _ensure_ci();
	if (_is_global_invalid()) {
		const CanvasItem* pi = get_parent_item();
		if (pi) {
			cs->global_transform = pi->get_global_transform_const() * get_transform();
		}
		else {
			cs->global_transform = get_transform();
		}
	}

	return cs->global_transform;
}

void CanvasItem::_set_global_invalid(bool p_invalid) const
{
	CanvasItemState* cs = _ensure_ci();
	if (is_group_processing()) {
		if (p_invalid) {
			cs->global_invalid.mt.set();
		}
		else {
			cs->global_invalid.mt.clear();
		}
	}
	else {
		cs->global_invalid.st = p_invalid;
	}
}

void CanvasItem::_top_level_raise_self()
{
	if (!is_inside_tree()) {
		return;
	}

	CanvasItemState* cs = _ensure_ci();
	if (cs->canvas_layer) {
		Renderer::canvas_item_set_draw_index(canvas_item, cs->canvas_layer->get_sort_index());
	}
	else {
		Renderer::canvas_item_set_draw_index(
			canvas_item, get_viewport()->gui_get_canvas_sort_index());
	}
}

bool CanvasItem::_is_oversampling_with_scale() const
{
	const CanvasItemState* cs = _ensure_ci();
	if (cs->oversampling_with_scale == OVERSAMPLING_WITH_SCALE_PARENT_NODE) {
		CanvasItem* ci = get_parent_item();
		if (ci) {
			return ci->_is_oversampling_with_scale();
		}
	}
	return cs->oversampling_with_scale == OVERSAMPLING_WITH_SCALE_ENABLED;
}

CanvasItem::OversamplingWithScale CanvasItem::get_oversampling_with_scale() const
{
	return _ensure_ci()->oversampling_with_scale;
}

void CanvasItem::set_oversampling_with_scale(CanvasItem::OversamplingWithScale p_mode)
{
	CanvasItemState* cs = _ensure_ci();
	if (cs->oversampling_with_scale == p_mode) {
		return;
	}
	cs->oversampling_with_scale = p_mode;
	_update_oversampling(true);
}

void CanvasItem::_window_visibility_changed()
{
	CanvasItemState* cs = _ensure_ci();
	if (cs->window) {
		_propagate_visibility_changed(cs->window->is_visible());
	}
}

void CanvasItem::move_to_front()
{
	ERR_MAIN_THREAD_GUARD;
	if (!get_parent()) {
		return;
	}
	get_parent()->move_child(this, -1);
}

void CanvasItem::set_modulate(const Color& p_modulate)
{
	ERR_THREAD_GUARD;
	CanvasItemState* cs = _ensure_ci();
	if (cs->modulate == p_modulate) {
		return;
	}

	cs->modulate = p_modulate;
	Renderer::canvas_item_set_modulate(canvas_item, cs->modulate);
}

Color CanvasItem::get_modulate() const
{
	ERR_READ_THREAD_GUARD_V(Color());
	return _ensure_ci()->modulate;
}

Color CanvasItem::get_modulate_in_tree() const
{
	ERR_READ_THREAD_GUARD_V(Color());
	Color final_modulate = _ensure_ci()->modulate;
	CanvasItem* parent_item = get_parent_item();
	while (parent_item) {
		final_modulate *= parent_item->get_modulate();
		parent_item = parent_item->get_parent_item();
	}
	return final_modulate;
}

bool CanvasItem::is_set_as_top_level() const { return _ensure_ci()->top_level; }

void CanvasItem::set_self_modulate(const Color& p_self_modulate)
{
	ERR_THREAD_GUARD;
	CanvasItemState* cs = _ensure_ci();
	if (cs->self_modulate == p_self_modulate) {
		return;
	}

	cs->self_modulate = p_self_modulate;
	Renderer::canvas_item_set_self_modulate(canvas_item, cs->self_modulate);
}

Color CanvasItem::get_self_modulate() const
{
	ERR_READ_THREAD_GUARD_V(Color());
	return _ensure_ci()->self_modulate;
}

void CanvasItem::set_light_mask(int p_light_mask)
{
	ERR_THREAD_GUARD;
	CanvasItemState* cs = _ensure_ci();
	if (cs->light_mask == p_light_mask) {
		return;
	}

	cs->light_mask = p_light_mask;
	Renderer::canvas_item_set_light_mask(canvas_item, p_light_mask);
}

int CanvasItem::get_light_mask() const
{
	ERR_READ_THREAD_GUARD_V(0);
	return _ensure_ci()->light_mask;
}

void CanvasItem::set_z_as_relative(bool p_enabled)
{
	ERR_THREAD_GUARD;
	CanvasItemState* cs = _ensure_ci();
	if (cs->z_relative == p_enabled) {
		return;
	}
	cs->z_relative = p_enabled;
	Renderer::canvas_item_set_z_as_relative_to_parent(canvas_item, p_enabled);
}

bool CanvasItem::is_z_relative() const
{
	ERR_READ_THREAD_GUARD_V(false);
	return _ensure_ci()->z_relative;
}

int CanvasItem::get_z_index() const
{
	ERR_READ_THREAD_GUARD_V(0);
	return _ensure_ci()->z_index;
}

int CanvasItem::get_effective_z_index() const
{
	ERR_READ_THREAD_GUARD_V(0);
	int effective_z_index = _ensure_ci()->z_index;
	if (is_z_relative()) {
		CanvasItem* p = get_parent_item();
		if (p) {
			effective_z_index += p->get_effective_z_index();
		}
	}
	return effective_z_index;
}

void CanvasItem::set_y_sort_enabled(bool p_enabled)
{
	ERR_THREAD_GUARD;
	CanvasItemState* cs = _ensure_ci();
	cs->y_sort_enabled = p_enabled;
	Renderer::canvas_item_set_sort_children_by_y(canvas_item, cs->y_sort_enabled);
}

bool CanvasItem::is_y_sort_enabled() const
{
	ERR_READ_THREAD_GUARD_V(false);
	return _ensure_ci()->y_sort_enabled;
}

void CanvasItem::draw_dashed_line(const Point2& p_from, const Point2& p_to, const Color& p_color,
	real_t p_width, real_t p_dash, bool p_aligned, bool p_antialiased)
{
	ERR_THREAD_GUARD;
	ERR_DRAW_GUARD;
	ERR_FAIL_COND(p_dash <= 0.0);

	float length = (p_to - p_from).length();
	Vector2 step = p_dash * (p_to - p_from).normalized();

	if (length < p_dash || step == Vector2()) {
		Renderer::canvas_item_add_line(canvas_item, p_from, p_to, p_color, p_width, p_antialiased);
		return;
	}

	int steps = (p_aligned) ? Math::ceil(length / p_dash) : Math::floor(length / p_dash);
	if (steps % 2 == 0) {
		steps--;
	}

	Point2 off = p_from;
	if (p_aligned) {
		off += (p_to - p_from).normalized() * (length - steps * p_dash) / 2.0;
	}

	Vector<Vector2> points;
	points.resize(steps + 1);
	for (int i = 0; i < steps; i += 2) {
		points.write[i] = (i == 0) ? p_from : off;
		points.write[i + 1] = (p_aligned && i == steps - 1) ? p_to : (off + step);
		off += step * 2;
	}

	Vector<Color> colors = {p_color};

	Renderer::canvas_item_add_multiline(canvas_item, points, colors, p_width, p_antialiased);
}

void CanvasItem::draw_line(const Point2& p_from, const Point2& p_to, const Color& p_color,
	real_t p_width, bool p_antialiased)
{
	ERR_THREAD_GUARD;
	ERR_DRAW_GUARD;

	Renderer::canvas_item_add_line(canvas_item, p_from, p_to, p_color, p_width, p_antialiased);
}

void CanvasItem::draw_polyline(
	const Vector<Point2>& p_points, const Color& p_color, real_t p_width, bool p_antialiased)
{
	ERR_THREAD_GUARD;
	ERR_DRAW_GUARD;

	Vector<Color> colors = {p_color};
	Renderer::canvas_item_add_polyline(canvas_item, p_points, colors, p_width, p_antialiased);
}

void CanvasItem::draw_polyline_colors(const Vector<Point2>& p_points, const Vector<Color>& p_colors,
	real_t p_width, bool p_antialiased)
{
	ERR_THREAD_GUARD;
	ERR_DRAW_GUARD;

	Renderer::canvas_item_add_polyline(canvas_item, p_points, p_colors, p_width, p_antialiased);
}

void CanvasItem::draw_ellipse_arc(const Vector2& p_center, real_t p_major, real_t p_minor,
	real_t p_start_angle, real_t p_end_angle, int p_point_count, const Color& p_color,
	real_t p_width, bool p_antialiased)
{
	ERR_THREAD_GUARD;
	ERR_DRAW_GUARD;

	Vector<Point2> points;
	points.resize(p_point_count);
	Point2* points_ptr = points.ptrw();

	// Clamp angle difference to full circle so arc won't overlap itself.
	const real_t delta_angle = CLAMP(p_end_angle - p_start_angle, -Math::TAU, Math::TAU);
	for (int i = 0; i < p_point_count; i++) {
		real_t theta = (i / (p_point_count - 1.0f)) * delta_angle + p_start_angle;
		points_ptr[i] = p_center + Vector2(p_major * Math::cos(theta), p_minor * Math::sin(theta));
	}

	draw_polyline(points, p_color, p_width, p_antialiased);
}

void CanvasItem::draw_arc(const Vector2& p_center, real_t p_radius, real_t p_start_angle,
	real_t p_end_angle, int p_point_count, const Color& p_color, real_t p_width, bool p_antialiased)
{
	ERR_THREAD_GUARD;
	ERR_DRAW_GUARD;

	draw_ellipse_arc(p_center, p_radius, p_radius, p_start_angle, p_end_angle, p_point_count,
		p_color, p_width, p_antialiased);
}

void CanvasItem::draw_multiline(
	const Vector<Point2>& p_points, const Color& p_color, real_t p_width, bool p_antialiased)
{
	ERR_THREAD_GUARD;
	ERR_DRAW_GUARD;

	Vector<Color> colors = {p_color};
	Renderer::canvas_item_add_multiline(canvas_item, p_points, colors, p_width, p_antialiased);
}

void CanvasItem::draw_multiline_colors(const Vector<Point2>& p_points,
	const Vector<Color>& p_colors, real_t p_width, bool p_antialiased)
{
	ERR_THREAD_GUARD;
	ERR_DRAW_GUARD;

	Renderer::canvas_item_add_multiline(canvas_item, p_points, p_colors, p_width, p_antialiased);
}

void CanvasItem::draw_rect(
	const Rect2& p_rect, const Color& p_color, bool p_filled, real_t p_width, bool p_antialiased)
{
	ERR_THREAD_GUARD;
	ERR_DRAW_GUARD;

	Rect2 rect = p_rect.abs();

	if (p_filled) {
		if (p_width != -1.0) {
			WARN_PRINT(
				"The draw_rect() \"width\" argument has no effect when \"filled\" is \"true\".");
		}

		Renderer::canvas_item_add_rect(canvas_item, rect, p_color, p_antialiased);
	}
	else if (p_width >= rect.size.width || p_width >= rect.size.height) {
		Renderer::canvas_item_add_rect(
			canvas_item, rect.grow(0.5f * p_width), p_color, p_antialiased);
	}
	else {
		Vector<Vector2> points;
		points.resize(5);
		points.write[0] = rect.position;
		points.write[1] = rect.position + Vector2(rect.size.x, 0);
		points.write[2] = rect.position + rect.size;
		points.write[3] = rect.position + Vector2(0, rect.size.y);
		points.write[4] = rect.position;

		Vector<Color> colors = {p_color};

		Renderer::canvas_item_add_polyline(canvas_item, points, colors, p_width, p_antialiased);
	}
}

void CanvasItem::draw_ellipse(const Point2& p_pos, real_t p_major, real_t p_minor,
	const Color& p_color, bool p_filled, real_t p_width, bool p_antialiased)
{
	ERR_THREAD_GUARD;
	ERR_DRAW_GUARD;

	if (p_filled) {
		if (p_width != -1.0) {
			WARN_PRINT("The \"width\" argument has no effect when \"filled\" is \"true\".");
		}

		Renderer::canvas_item_add_ellipse(
			canvas_item, p_pos, p_major, p_minor, p_color, p_antialiased);
	}
	else if (p_width >= 2.0 * MAX(p_major, p_minor)) {
		Renderer::canvas_item_add_ellipse(canvas_item, p_pos, p_major + 0.5 * p_width,
			p_minor + 0.5 * p_width, p_color, p_antialiased);
	}
	else {
		// Tessellation count is hardcoded. Keep in sync with the same variable in
		// `RendererCanvasCull::canvas_item_add_circle()`.
		const int circle_segments = 64;

		Vector<Vector2> points;
		points.resize(circle_segments + 1);

		Vector2* points_ptr = points.ptrw();
		const real_t circle_point_step = Math::TAU / circle_segments;

		for (int i = 0; i < circle_segments; i++) {
			float angle = i * circle_point_step;
			points_ptr[i].x = Math::cos(angle) * p_major;
			points_ptr[i].y = Math::sin(angle) * p_minor;
			points_ptr[i] += p_pos;
		}
		points_ptr[circle_segments] = points_ptr[0];

		Vector<Color> colors = {p_color};

		Renderer::canvas_item_add_polyline(canvas_item, points, colors, p_width, p_antialiased);
	}
}

void CanvasItem::draw_circle(const Point2& p_pos, real_t p_radius, const Color& p_color,
	bool p_filled, real_t p_width, bool p_antialiased)
{
	ERR_THREAD_GUARD;
	ERR_DRAW_GUARD;

	draw_ellipse(p_pos, p_radius, p_radius, p_color, p_filled, p_width, p_antialiased);
}

void CanvasItem::draw_texture(Texture2D* rp_texture, const Point2& p_pos, const Color& p_modulate)
{
	ERR_THREAD_GUARD;
	ERR_DRAW_GUARD;

	rp_texture->draw(canvas_item, p_pos, p_modulate, false);
}

void CanvasItem::draw_texture_rect(Texture2D* rp_texture, const Rect2& p_rect, bool p_tile,
	const Color& p_modulate, bool p_transpose)
{
	ERR_THREAD_GUARD;
	ERR_DRAW_GUARD;

	rp_texture->draw_rect(canvas_item, p_rect, p_tile, p_modulate, p_transpose);
}

void CanvasItem::draw_texture_rect_region(Texture2D* rp_texture, const Rect2& p_rect,
	const Rect2& p_src_rect, const Color& p_modulate, bool p_transpose, bool p_clip_uv)
{
	ERR_THREAD_GUARD;
	ERR_DRAW_GUARD;
	rp_texture->draw_rect_region(
		canvas_item, p_rect, p_src_rect, p_modulate, p_transpose, p_clip_uv);
}

void CanvasItem::draw_msdf_texture_rect_region(Texture2D* rp_texture, const Rect2& p_rect,
	const Rect2& p_src_rect, const Color& p_modulate, double p_outline, double p_pixel_range,
	double p_scale)
{
	ERR_THREAD_GUARD;
	ERR_DRAW_GUARD;
	Renderer::canvas_item_add_msdf_texture_rect_region(canvas_item, p_rect, rp_texture->get_rid(),
		p_src_rect, p_modulate, p_outline, p_pixel_range, p_scale);
}

void CanvasItem::draw_lcd_texture_rect_region(
	Texture2D* rp_texture, const Rect2& p_rect, const Rect2& p_src_rect, const Color& p_modulate)
{
	ERR_THREAD_GUARD;
	ERR_DRAW_GUARD;
	Renderer::canvas_item_add_lcd_texture_rect_region(
		canvas_item, p_rect, rp_texture->get_rid(), p_src_rect, p_modulate);
}

void CanvasItem::draw_style_box(StyleBox* rp_style_box, const Rect2& p_rect)
{
	ERR_THREAD_GUARD;
	ERR_DRAW_GUARD;

	rp_style_box->draw(canvas_item, p_rect);
}

void CanvasItem::draw_primitive(const Vector<Point2>& p_points, const Vector<Color>& p_colors,
	const Vector<Point2>& p_uvs, Ref<Texture2D> p_texture)
{
	ERR_THREAD_GUARD;
	ERR_DRAW_GUARD;

	RID rid = p_texture.is_valid() ? p_texture->get_rid() : RID();
	Renderer::canvas_item_add_primitive(canvas_item, p_points, p_colors, p_uvs, rid);
}

void CanvasItem::draw_set_transform(const Point2& p_offset, real_t p_rot, const Size2& p_scale)
{
	ERR_THREAD_GUARD;
	ERR_DRAW_GUARD;

	Transform2D xform(p_rot, p_scale, 0.0, p_offset);
	Renderer::canvas_item_add_set_transform(canvas_item, xform);
}

void CanvasItem::draw_set_transform_matrix(const Transform2D& p_matrix)
{
	ERR_THREAD_GUARD;
	ERR_DRAW_GUARD;

	Renderer::canvas_item_add_set_transform(canvas_item, p_matrix);
}

void CanvasItem::draw_animation_slice(
	double p_animation_length, double p_slice_begin, double p_slice_end, double p_offset)
{
	ERR_THREAD_GUARD;
	ERR_DRAW_GUARD;

	Renderer::canvas_item_add_animation_slice(
		canvas_item, p_animation_length, p_slice_begin, p_slice_end, p_offset);
}

void CanvasItem::draw_end_animation()
{
	ERR_THREAD_GUARD;
	ERR_DRAW_GUARD;

	Renderer::canvas_item_add_animation_slice(canvas_item, 1, 0, 2, 0);
}

void CanvasItem::draw_polygon(const Vector<Point2>& p_points, const Vector<Color>& p_colors,
	const Vector<Point2>& p_uvs, Ref<Texture2D> p_texture)
{
	ERR_THREAD_GUARD;
	ERR_DRAW_GUARD;

	const Ref<AtlasTexture> atlas = p_texture;
	if (atlas.is_valid() && !atlas->is_animated() && atlas->get_atlas().is_valid()) {
		const Ref<Texture2D>& texture = atlas->get_atlas();
		const Vector2 atlas_size = texture->get_size();

		const Vector2 remap_min = atlas->get_region().position / atlas_size;
		const Vector2 remap_max = atlas->get_region().get_end() / atlas_size;

		PackedVector2Array uvs = p_uvs;
		for (Vector2& p : uvs) {
			p.x = Math::remap(p.x, 0, 1, remap_min.x, remap_max.x);
			p.y = Math::remap(p.y, 0, 1, remap_min.y, remap_max.y);
		}
		Renderer::canvas_item_add_polygon(canvas_item, p_points, p_colors, uvs, texture->get_rid());
	}
	else {
		RID texture_rid = p_texture.is_valid() ? p_texture->get_rid() : RID();
		Renderer::canvas_item_add_polygon(canvas_item, p_points, p_colors, p_uvs, texture_rid);
	}
}

void CanvasItem::draw_colored_polygon(const Vector<Point2>& p_points, const Color& p_color,
	const Vector<Point2>& p_uvs, Ref<Texture2D> p_texture)
{
	draw_polygon(p_points, {p_color}, p_uvs, p_texture);
}

void CanvasItem::draw_mesh(Mesh* rp_mesh, const Ref<Texture2D>& p_texture,
	const Transform2D& p_transform, const Color& p_modulate)
{
	ERR_THREAD_GUARD;
	RID texture_rid = p_texture.is_valid() ? p_texture->get_rid() : RID();

	Renderer::canvas_item_add_mesh(
		canvas_item, rp_mesh->get_rid(), p_transform, p_modulate, texture_rid);
}

void CanvasItem::draw_multimesh(MultiMesh* rp_multimesh, const Ref<Texture2D>& p_texture)
{
	ERR_THREAD_GUARD;
	RID texture_rid = p_texture.is_valid() ? p_texture->get_rid() : RID();
	Renderer::canvas_item_add_multimesh(canvas_item, rp_multimesh->get_rid(), texture_rid);
}

void CanvasItem::draw_string(Font* rp_font, const Point2& p_pos, const String& p_text,
	HorizontalAlignment p_alignment, float p_width, int p_font_size, const Color& p_modulate,
	uint32_t p_jst_flags, TextServer::Direction p_direction, TextServer::Orientation p_orientation,
	float p_oversampling) const
{
	ERR_THREAD_GUARD;
	ERR_DRAW_GUARD;
	rp_font->draw_string(canvas_item, p_pos, p_text, p_alignment, p_width, p_font_size, p_modulate,
		p_jst_flags, p_direction, p_orientation, p_oversampling);
}

void CanvasItem::draw_multiline_string(Font* rp_font, const Point2& p_pos, const String& p_text,
	HorizontalAlignment p_alignment, float p_width, int p_font_size, int p_max_lines,
	const Color& p_modulate, uint32_t p_brk_flags, uint32_t p_jst_flags,
	TextServer::Direction p_direction, TextServer::Orientation p_orientation,
	float p_oversampling) const
{
	ERR_THREAD_GUARD;
	ERR_DRAW_GUARD;
	rp_font->draw_multiline_string(canvas_item, p_pos, p_text, p_alignment, p_width, p_font_size,
		p_max_lines, p_modulate, p_brk_flags, p_jst_flags, p_direction, p_orientation,
		p_oversampling);
}

void CanvasItem::draw_string_outline(Font* rp_font, const Point2& p_pos, const String& p_text,
	HorizontalAlignment p_alignment, float p_width, int p_font_size, int p_size,
	const Color& p_modulate, uint32_t p_jst_flags, TextServer::Direction p_direction,
	TextServer::Orientation p_orientation, float p_oversampling) const
{
	ERR_THREAD_GUARD;
	ERR_DRAW_GUARD;

	rp_font->draw_string_outline(canvas_item, p_pos, p_text, p_alignment, p_width, p_font_size,
		p_size, p_modulate, p_jst_flags, p_direction, p_orientation, p_oversampling);
}

void CanvasItem::draw_multiline_string_outline(Font* rp_font, const Point2& p_pos,
	const String& p_text, HorizontalAlignment p_alignment, float p_width, int p_font_size,
	int p_max_lines, int p_size, const Color& p_modulate, uint32_t p_brk_flags,
	uint32_t p_jst_flags, TextServer::Direction p_direction, TextServer::Orientation p_orientation,
	float p_oversampling) const
{
	ERR_THREAD_GUARD;
	ERR_DRAW_GUARD;
	rp_font->draw_multiline_string_outline(canvas_item, p_pos, p_text, p_alignment, p_width,
		p_font_size, p_max_lines, p_size, p_modulate, p_brk_flags, p_jst_flags, p_direction,
		p_orientation, p_oversampling);
}

void CanvasItem::draw_char(Font* rp_font, const Point2& p_pos, const String& p_char,
	int p_font_size, const Color& p_modulate, float p_oversampling) const
{
	ERR_THREAD_GUARD;
	ERR_DRAW_GUARD;
	ERR_FAIL_COND(p_char.length() != 1);

	rp_font->draw_char(canvas_item, p_pos, p_char[0], p_font_size, p_modulate, p_oversampling);
}

void CanvasItem::draw_char_outline(Font* rp_font, const Point2& p_pos, const String& p_char,
	int p_font_size, int p_size, const Color& p_modulate, float p_oversampling) const
{
	ERR_THREAD_GUARD;
	ERR_DRAW_GUARD;
	ERR_FAIL_COND(p_char.length() != 1);

	rp_font->draw_char_outline(
		canvas_item, p_pos, p_char[0], p_font_size, p_size, p_modulate, p_oversampling);
}

void CanvasItem::_notify_transform_deferred()
{
	CanvasItemState* cs = _ensure_ci();
	if (is_inside_tree() && cs->notify_transform && !cs->xform_change.in_list() && SceneTree::data) {
		SceneTree::data->xform_change_list.add(&cs->xform_change);
	}
}

void CanvasItem::force_update_transform()
{
	ERR_THREAD_GUARD;
	if (!is_inside_tree()) {
		return;
	}
	CanvasItemState* cs = _ensure_ci();
	if (!cs->xform_change.in_list()) {
		return;
	}
	if (SceneTree::data) {
		SceneTree::data->xform_change_list.remove(&cs->xform_change);
	}
	notification(NOTIFICATION_TRANSFORM_CHANGED);
}

void CanvasItem::set_canvas_item_use_identity_transform(bool p_enable)
{
	// Prevent sending item transforms to Renderer when using global coords.
	_set_use_identity_transform(p_enable);

	// Let Renderer know not to concatenate the parent transform during the render.
	Renderer::canvas_item_set_use_identity_transform(get_canvas_item(), p_enable);

	if (is_inside_tree()) {
		if (p_enable) {
			// Make sure item is using identity transform in server.
			Renderer::canvas_item_set_transform(get_canvas_item(), Transform2D());
		}
		else {
			// Make sure item transform is up to date in server if switching identity transform off.
			Renderer::canvas_item_set_transform(get_canvas_item(), get_transform());
		}
	}
}

Rect2 CanvasItem::get_viewport_rect() const
{
	ERR_READ_THREAD_GUARD_V(Rect2());
	ERR_FAIL_COND_V(!is_inside_tree(), Rect2());
	return get_viewport()->get_visible_rect();
}

RID CanvasItem::get_canvas() const
{
	ERR_READ_THREAD_GUARD_V(RID());
	ERR_FAIL_COND_V(!is_inside_tree(), RID());

	const CanvasItemState* cs = _ensure_ci();
	if (cs->canvas_layer) {
		return cs->canvas_layer->get_canvas();
	}
	else {
		return get_viewport()->find_world_2d()->get_canvas();
	}
}

Ref<World2D> CanvasItem::get_world_2d() const
{
	ERR_READ_THREAD_GUARD_V(Ref<World2D>());
	ERR_FAIL_COND_V(!is_inside_tree(), Ref<World2D>());

	CanvasItem* tl = get_top_level();

	if (tl->get_viewport()) {
		return tl->get_viewport()->find_world_2d();
	}
	else {
		return Ref<World2D>();
	}
}

RID CanvasItem::get_viewport_rid() const
{
	ERR_READ_THREAD_GUARD_V(RID());
	ERR_FAIL_COND_V(!is_inside_tree(), RID());
	return get_viewport()->get_viewport_rid();
}

void CanvasItem::set_block_transform_notify(bool p_enable)
{
	ERR_THREAD_GUARD;
	_ensure_ci()->block_transform_notify = p_enable;
}

bool CanvasItem::is_block_transform_notify_enabled() const
{
	ERR_READ_THREAD_GUARD_V(false);
	return _ensure_ci()->block_transform_notify;
}

void CanvasItem::set_draw_behind_parent(bool p_enable)
{
	ERR_THREAD_GUARD;
	CanvasItemState* cs = _ensure_ci();
	if (cs->behind == p_enable) {
		return;
	}
	cs->behind = p_enable;
	Renderer::canvas_item_set_draw_behind_parent(canvas_item, cs->behind);
}

bool CanvasItem::is_draw_behind_parent_enabled() const
{
	ERR_READ_THREAD_GUARD_V(false);
	return _ensure_ci()->behind;
}

void CanvasItem::set_use_parent_material(bool p_use_parent_material)
{
	ERR_THREAD_GUARD;
	_ensure_ci()->use_parent_material = p_use_parent_material;
	Renderer::canvas_item_set_use_parent_material(canvas_item, p_use_parent_material);
}

bool CanvasItem::get_use_parent_material() const
{
	ERR_READ_THREAD_GUARD_V(false);
	return _ensure_ci()->use_parent_material;
}

void CanvasItem::set_material(const Ref<Material>& p_material)
{
	_ensure_ci()->material = p_material;
}

void CanvasItem::_update_self_texture_repeat(RSE::CanvasItemTextureRepeat p_texture_repeat) { (void)p_texture_repeat; }

void CanvasItem::_update_self_texture_filter(RSE::CanvasItemTextureFilter p_texture_filter) { (void)p_texture_filter; }

void CanvasItem::set_z_index(int p_z)
{
	CanvasItemState* cs = _ensure_ci();
	cs->z_index = CLAMP(p_z, RSE::CANVAS_ITEM_Z_MIN, RSE::CANVAS_ITEM_Z_MAX);
	if (canvas_item.is_valid()) {
		Renderer::canvas_item_set_z_index(canvas_item, cs->z_index);
	}
}

Ref<Material> CanvasItem::get_material() const
{
	ERR_READ_THREAD_GUARD_V(Ref<Material>());
	return _ensure_ci()->material;
}

Vector2 CanvasItem::make_canvas_position_local(const Vector2& screen_point) const
{
	ERR_READ_THREAD_GUARD_V(Vector2());
	ERR_FAIL_COND_V(!is_inside_tree(), screen_point);

	Transform2D local_matrix = (get_canvas_transform() * get_global_transform()).affine_inverse();

	return local_matrix.xform(screen_point);
}

InputEvent CanvasItem::make_input_local(const InputEvent& p_event) const
{
	ERR_FAIL_COND_V(!is_inside_tree(), p_event);
	return p_event.xformed_by((get_canvas_transform() * get_global_transform()).affine_inverse());
}

Vector2 CanvasItem::get_global_mouse_position() const
{
	ERR_READ_THREAD_GUARD_V(Vector2());
	ERR_FAIL_NULL_V(get_viewport(), Vector2());
	return get_canvas_transform().affine_inverse().xform(get_viewport()->get_mouse_position());
}

Vector2 CanvasItem::get_local_mouse_position() const
{
	ERR_READ_THREAD_GUARD_V(Vector2());
	ERR_FAIL_NULL_V(get_viewport(), Vector2());

	return get_global_transform().affine_inverse().xform(get_global_mouse_position());
}

Transform2D CanvasItem::get_viewport_transform() const
{
	ERR_READ_THREAD_GUARD_V(Transform2D());
	ERR_FAIL_COND_V(!is_inside_tree(), Transform2D());

	const CanvasItemState* cs = _ensure_ci();
	if (cs->canvas_layer) {
		return get_viewport()->get_final_transform() * cs->canvas_layer->get_final_transform();
	}
	else {
		return get_viewport()->get_final_transform() * get_viewport()->get_canvas_transform();
	}
}

void CanvasItem::set_notify_local_transform(bool p_enable)
{
	ERR_THREAD_GUARD;
	_ensure_ci()->notify_local_transform = p_enable;
}

bool CanvasItem::is_local_transform_notification_enabled() const
{
	ERR_READ_THREAD_GUARD_V(false);
	return _ensure_ci()->notify_local_transform;
}

void CanvasItem::set_notify_transform(bool p_enable)
{
	ERR_THREAD_GUARD;
	CanvasItemState* cs = _ensure_ci();
	if (cs->notify_transform == p_enable) {
		return;
	}

	cs->notify_transform = p_enable;

	if (cs->notify_transform && is_inside_tree()) {
		_ALLOW_DISCARD_ get_global_transform();
	}
}

bool CanvasItem::is_transform_notification_enabled() const
{
	ERR_READ_THREAD_GUARD_V(false);
	return _ensure_ci()->notify_transform;
}

int CanvasItem::get_canvas_layer() const
{
	ERR_READ_THREAD_GUARD_V(0);
	const CanvasItemState* cs = _ensure_ci();
	if (cs->canvas_layer) {
		return cs->canvas_layer->get_layer();
	}
	else {
		return 0;
	}
}

CanvasLayer* CanvasItem::get_canvas_layer_node() const
{
	ERR_READ_THREAD_GUARD_V(nullptr);
	return _ensure_ci()->canvas_layer;
}

void CanvasItem::set_visibility_layer(uint32_t p_visibility_layer)
{
	ERR_THREAD_GUARD;
	_ensure_ci()->visibility_layer = p_visibility_layer;
	Renderer::canvas_item_set_visibility_layer(canvas_item, p_visibility_layer);
}

uint32_t CanvasItem::get_visibility_layer() const
{
	ERR_READ_THREAD_GUARD_V(0);
	return _ensure_ci()->visibility_layer;
}

void CanvasItem::set_visibility_layer_bit(uint32_t p_visibility_layer, bool p_enable)
{
	ERR_THREAD_GUARD;
	ERR_FAIL_UNSIGNED_INDEX(p_visibility_layer, 32);
	uint32_t vl = _ensure_ci()->visibility_layer;
	if (p_enable) {
		set_visibility_layer(vl | (1 << p_visibility_layer));
	}
	else {
		set_visibility_layer(vl & (~(1 << p_visibility_layer)));
	}
}

bool CanvasItem::get_visibility_layer_bit(uint32_t p_visibility_layer) const
{
	ERR_READ_THREAD_GUARD_V(false);
	ERR_FAIL_UNSIGNED_INDEX_V(p_visibility_layer, 32, false);
	return (_ensure_ci()->visibility_layer & (1 << p_visibility_layer));
}

void CanvasItem::_refresh_texture_filter_cache() const
{
	if (!is_inside_tree()) {
		return;
	}

	CanvasItemState* cs = _ensure_ci();
	if (cs->texture_filter == TEXTURE_FILTER_PARENT_NODE) {
		CanvasItem* parent_item = get_parent_item();
		if (parent_item) {
			cs->texture_filter_cache = parent_item->_ensure_ci()->texture_filter_cache;
		}
		else {
			cs->texture_filter_cache = RSE::CANVAS_ITEM_TEXTURE_FILTER_DEFAULT;
		}
	}
	else {
		cs->texture_filter_cache = RSE::CanvasItemTextureFilter(cs->texture_filter);
	}
}

CanvasItem::TextureFilter CanvasItem::get_texture_filter() const
{
	ERR_READ_THREAD_GUARD_V(TEXTURE_FILTER_NEAREST);
	return _ensure_ci()->texture_filter;
}

void CanvasItem::_refresh_texture_repeat_cache() const
{
	if (!is_inside_tree()) {
		return;
	}

	CanvasItemState* cs = _ensure_ci();
	if (cs->texture_repeat == TEXTURE_REPEAT_PARENT_NODE) {
		CanvasItem* parent_item = get_parent_item();
		if (parent_item) {
			cs->texture_repeat_cache = parent_item->_ensure_ci()->texture_repeat_cache;
		}
		else {
			cs->texture_repeat_cache = RSE::CANVAS_ITEM_TEXTURE_REPEAT_DEFAULT;
		}
	}
	else {
		cs->texture_repeat_cache = RSE::CanvasItemTextureRepeat(cs->texture_repeat);
	}
}

void CanvasItem::set_clip_children_mode(ClipChildrenMode p_clip_mode)
{
	ERR_THREAD_GUARD;
	_ensure_ci()->clip_children_mode = p_clip_mode;
}

CanvasItem::ClipChildrenMode CanvasItem::get_clip_children_mode() const
{
	ERR_READ_THREAD_GUARD_V(CLIP_CHILDREN_DISABLED);
	return _ensure_ci()->clip_children_mode;
}

CanvasItem::TextureRepeat CanvasItem::get_texture_repeat() const
{
	ERR_READ_THREAD_GUARD_V(TEXTURE_REPEAT_DISABLED);
	return _ensure_ci()->texture_repeat;
}

CanvasItem::TextureFilter CanvasItem::get_texture_filter_in_tree() const
{
	ERR_READ_THREAD_GUARD_V(TEXTURE_FILTER_NEAREST);
	_refresh_texture_filter_cache();
	return (TextureFilter)_ensure_ci()->texture_filter_cache;
}

CanvasItem::TextureRepeat CanvasItem::get_texture_repeat_in_tree() const
{
	ERR_READ_THREAD_GUARD_V(TEXTURE_REPEAT_DISABLED);
	_refresh_texture_repeat_cache();
	return (TextureRepeat)_ensure_ci()->texture_repeat_cache;
}

void Node::_init_canvas_item()
{
	if (!ci_state) {
		ci_state = memnew(CanvasItemState(this));
	}
	if (!(node_type_flags & NODE_FLAG_CANVAS_ITEM)) {
		node_type_flags |= NODE_FLAG_CANVAS_ITEM;
		if (Renderer::data && canvas_item.is_null()) {
			canvas_item = Renderer::canvas_item_create();
		}
		_set_global_invalid(true);
	}
}

CanvasItemState* Node::_ensure_ci() const
{
	if (unlikely(!ci_state)) {
		const_cast<Node*>(this)->_init_canvas_item();
	}
	return ci_state;
}

void CanvasItem::queue_redraw()
{
	if (!is_inside_tree()) {
		return;
	}
	if (!canvas_item.is_valid()) {
		_init_canvas_item();
		if (!canvas_item.is_valid()) {
			return;
		}
	}
	Renderer::canvas_item_clear(canvas_item);
	if (is_visible_in_tree()) {
		Viewport* vp = get_viewport();
		if (vp) {
			TextServer::set_current_drawn_item_oversampling(vp->get_oversampling());
		}
		Node* prev_drawn = current_item_drawn;
		current_item_drawn = this;
		drawing = true;
		notification(NOTIFICATION_DRAW);
		if (draw_callback) {
			draw_callback(this);
		}
		drawing = false;
		current_item_drawn = prev_drawn;
		if (vp) {
			TextServer::set_current_drawn_item_oversampling(0.0);
		}
	}
}

void CanvasItem::_top_level_changed() {}

void CanvasItem::_top_level_changed_on_parent() {}

void CanvasItem::item_rect_changed(bool p_size_changed) { (void)p_size_changed; }

Transform2D CanvasItem::get_canvas_transform() const { return Transform2D(); }

void CanvasItem::set_texture_filter(CanvasItem::TextureFilter p_filter)
{
	_ensure_ci()->texture_filter = p_filter;
}

void CanvasItem::_handle_visibility_change(bool p_visible)
{
	notification(NOTIFICATION_VISIBILITY_CHANGED);
	if (p_visible) {
		queue_redraw();
	}
	Span<Node*> children = iterate_children<true>();
	for (uint32_t i = 0; i < children.size(); i++) {
		CanvasItem* ci = node_as_canvas_item(children[i]);
		if (ci && !ci->_ensure_ci()->top_level) {
			ci->_propagate_visibility_changed(p_visible);
		}
	}
}

void CanvasItem::_update_oversampling(bool) {}

void CanvasItem::set_texture_repeat(CanvasItem::TextureRepeat p_repeat)
{
	_ensure_ci()->texture_repeat = p_repeat;
}

void CanvasItem::set_as_top_level(bool p_top_level)
{
	CanvasItemState* cs = _ensure_ci();
	if (cs->top_level == p_top_level) {
		return;
	}
	if (!is_inside_tree()) {
		cs->top_level = p_top_level;
		return;
	}
	_exit_canvas();
	cs->top_level = p_top_level;
	_enter_canvas();
}

CanvasItem* CanvasItem::get_top_level() const
{
	CanvasItem* ci = const_cast<CanvasItem*>(this);
	while (!ci->_ensure_ci()->top_level) {
		CanvasItem* parent_ci = node_as_canvas_item(ci->get_parent());
		if (!parent_ci) {
			break;
		}
		ci = parent_ci;
	}
	return ci;
}

void CanvasItem::_enter_canvas()
{
	CanvasItemState* cs = _ensure_ci();
	if (canvas_item.is_null() && Renderer::data) {
		canvas_item = Renderer::canvas_item_create();
	}
	CanvasItem* parent_item = get_parent_item();
	cs->canvas_layer = nullptr;
	if (parent_item) {
		cs->canvas_layer = parent_item->_ensure_ci()->canvas_layer;
		cs->parent_visible_in_tree = parent_item->is_visible_in_tree();
		Renderer::canvas_item_set_parent(canvas_item, parent_item->get_canvas_item());
		Renderer::canvas_item_set_draw_index(canvas_item, get_index());
	} else {
		Node* n = this;
		while (n) {
			cs->canvas_layer = node_as_canvas_layer(n);
			if (cs->canvas_layer || node_as_viewport(n)) {
				break;
			}
			n = n->get_parent();
		}
		cs->parent_visible_in_tree = true;
		RID canvas = get_canvas();
		Renderer::canvas_item_set_parent(canvas_item, canvas);
		_top_level_raise_self();
	}

	_set_global_invalid(true);
	Renderer::canvas_item_set_visible(canvas_item, cs->visible);
	Renderer::canvas_item_set_modulate(canvas_item, cs->modulate);
	Renderer::canvas_item_set_self_modulate(canvas_item, cs->self_modulate);
	Renderer::canvas_item_set_z_index(canvas_item, cs->z_index);
	Renderer::canvas_item_set_z_as_relative_to_parent(canvas_item, cs->z_relative);
	if (!_is_using_identity_transform()) {
		Renderer::canvas_item_set_transform(canvas_item, get_transform());
	}
	notification(NOTIFICATION_ENTER_CANVAS);
	queue_redraw();
	if (cs->notify_transform && !cs->xform_change.in_list()) {
		_notify_transform_deferred();
	}
}

void CanvasItem::_exit_canvas()
{
	CanvasItemState* cs = _ensure_ci();
	notification(NOTIFICATION_EXIT_CANVAS, true);
	Renderer::canvas_item_set_parent(canvas_item, RID());
	cs->canvas_layer = nullptr;
	if (cs->xform_change.in_list() && SceneTree::data) {
		SceneTree::data->xform_change_list.remove(&cs->xform_change);
	}
}

void CanvasItem::_edit_set_scale(const Size2& p_scale) { (void)p_scale; }

Size2 CanvasItem::_edit_get_scale() const { return Size2(1, 1); }

Point2 CanvasItem::_edit_get_position() const { return Point2(); }

void CanvasItem::_edit_set_position(const Point2& p_position) { (void)p_position; }

Transform2D Node::get_transform() const
{
	if (node_type_flags & NODE_FLAG_NODE_2D) {
		return static_cast<const Node2D*>(this)->get_transform();
	}
	if (node_type_flags & NODE_FLAG_CONTROL) {
		return static_cast<const Control*>(this)->get_transform();
	}
	return Transform2D();
}

void Node::_canvas_item_notification(int p_what)
{
	switch (p_what) {
	case NOTIFICATION_ENTER_TREE: {
		_enter_canvas();
	} break;
	case NOTIFICATION_MOVED_IN_PARENT: {
		if (is_inside_tree() && get_parent_item()) {
			Renderer::canvas_item_set_draw_index(canvas_item, get_index());
		}
	} break;
	case NOTIFICATION_EXIT_TREE: {
		_exit_canvas();
	} break;
	}
}

#ifndef DISABLE_DEPRECATED

#include "servers/display/display_server.hh"
#include "servers/display/display_server.hh"

void CanvasItem::_draw_char_bind_compat_104872(const Ref<Font>& p_font, const Point2& p_pos,
	const String& p_char, int p_font_size, const Color& p_modulate) const
{
	draw_char(p_font.ptr(), p_pos, p_char, p_font_size, p_modulate, 0.0);
}

void CanvasItem::_draw_char_outline_bind_compat_104872(const Ref<Font>& p_font, const Point2& p_pos,
	const String& p_char, int p_font_size, int p_size, const Color& p_modulate) const
{
	draw_char_outline(p_font.ptr(), p_pos, p_char, p_font_size, p_size, p_modulate, 0.0);
}

void CanvasItem::_draw_circle_bind_compat_84472(
	const Point2& p_pos, real_t p_radius, const Color& p_color)
{
	draw_circle(p_pos, p_radius, p_color, true, -1.0, false);
}

void CanvasItem::_draw_rect_bind_compat_84523(
	const Rect2& p_rect, const Color& p_color, bool p_filled, real_t p_width)
{
	draw_rect(p_rect, p_color, p_filled, p_width, false);
}

void CanvasItem::_draw_dashed_line_bind_compat_84523(const Point2& p_from, const Point2& p_to,
	const Color& p_color, real_t p_width, real_t p_dash, bool p_aligned)
{
	draw_dashed_line(p_from, p_to, p_color, p_width, p_dash, p_aligned, false);
}

void CanvasItem::_draw_multiline_bind_compat_84523(
	const Vector<Point2>& p_points, const Color& p_color, real_t p_width)
{
	draw_multiline(p_points, p_color, p_width, false);
}

void CanvasItem::_draw_multiline_colors_bind_compat_84523(
	const Vector<Point2>& p_points, const Vector<Color>& p_colors, real_t p_width)
{
	draw_multiline_colors(p_points, p_colors, p_width, false);
}

void CanvasItem::_bind_compatibility_methods() {}

#endif // DISABLE_DEPRECATED

#undef ERR_DRAW_GUARD

#include "servers/display/display_server.hh"
#include "servers/display/display_server.hh"

// ---------------------------------------------------------------------------
// CanvasLayer
// ---------------------------------------------------------------------------

void CanvasLayer::_notification(int p_what)
{
	if (!parallax_enabled) {
		return;
	}

	switch (p_what) {
	case NOTIFICATION_ENTER_TREE: {
		parallax_group_name = "__cameras_" + itos(get_viewport().get_id());
		add_to_group(parallax_group_name);
	} break;

	case NOTIFICATION_EXIT_TREE: {
		remove_from_group(parallax_group_name);
	} break;
	}
}

void CanvasLayer::set_layer(int p_xform)
{
	layer = p_xform;
	if (viewport.is_valid()) {
		Renderer::viewport_set_canvas_stacking(
			viewport, canvas, layer, get_index());
		vp->gui_set_root_order_dirty();
	}
}

int CanvasLayer::get_layer() const { return layer; }

void CanvasLayer::show() { set_visible(true); }

void CanvasLayer::hide() { set_visible(false); }

bool CanvasLayer::is_visible() const { return visible; }

void CanvasLayer::set_transform(const Transform2D& p_xform)
{
	transform = p_xform;
	locrotscale_dirty = true;
	if (viewport.is_valid()) {
		Renderer::viewport_set_canvas_transform(
			viewport, canvas, transform);
	}
}

Transform2D CanvasLayer::get_transform() const { return transform; }

Transform2D CanvasLayer::get_final_transform() const
{
	if (is_following_viewport()) {
		Transform2D follow;
		follow.scale(Vector2(get_follow_viewport_scale(), get_follow_viewport_scale()));
		if (vp) {
			follow = vp->get_canvas_transform() * follow;
		}
		return follow * transform;
	}
	return transform;
}

void CanvasLayer::_update_xform()
{
	transform.set_rotation_and_scale(rot, scale);
	transform.set_origin(ofs);
	if (viewport.is_valid()) {
		Renderer::viewport_set_canvas_transform(
			viewport, canvas, transform);
	}
}

void CanvasLayer::_update_locrotscale() const
{
	ofs = transform.columns[2];
	rot = transform.get_rotation();
	scale = transform.get_scale();
	locrotscale_dirty = false;
}

void CanvasLayer::set_offset(const Vector2& p_offset)
{
	if (locrotscale_dirty) {
		_update_locrotscale();
	}

	ofs = p_offset;
	_update_xform();
}

Vector2 CanvasLayer::get_offset() const
{
	if (locrotscale_dirty) {
		_update_locrotscale();
	}

	return ofs;
}

void CanvasLayer::set_rotation(real_t p_radians)
{
	if (locrotscale_dirty) {
		_update_locrotscale();
	}

	rot = p_radians;
	_update_xform();
}

real_t CanvasLayer::get_rotation() const
{
	if (locrotscale_dirty) {
		_update_locrotscale();
	}

	return rot;
}

void CanvasLayer::set_scale(const Vector2& p_scale)
{
	if (locrotscale_dirty) {
		_update_locrotscale();
	}

	scale = p_scale;
	_update_xform();
}

Vector2 CanvasLayer::get_scale() const
{
	if (locrotscale_dirty) {
		_update_locrotscale();
	}

	return scale;
}

void CanvasLayer::update_draw_order()
{
	if (is_inside_tree()) {
		Renderer::viewport_set_canvas_stacking(
			viewport, canvas, layer, get_index());
	}
}

Size2 CanvasLayer::get_viewport_size() const
{
	if (!is_inside_tree()) {
		return Size2(1, 1);
	}

	ERR_FAIL_NULL_V_MSG(vp, Size2(1, 1), "Viewport is not initialized.");

	Rect2 r = vp->get_visible_rect();
	return r.size;
}

RID CanvasLayer::get_viewport() const { return viewport; }

Node* CanvasLayer::get_custom_viewport() const { return custom_viewport; }

void CanvasLayer::reset_sort_index() { sort_index = 0; }

int CanvasLayer::get_sort_index() { return sort_index++; }

RID CanvasLayer::get_canvas() const { return canvas; }

void CanvasLayer::set_follow_viewport(bool p_enable)
{
	if (follow_viewport == p_enable) {
		return;
	}

	follow_viewport = p_enable;
	_update_follow_viewport();
}

bool CanvasLayer::is_following_viewport() const { return follow_viewport; }

void CanvasLayer::set_follow_viewport_scale(float p_ratio)
{
	follow_viewport_scale = p_ratio;
	_update_follow_viewport();
}

float CanvasLayer::get_follow_viewport_scale() const { return follow_viewport_scale; }

void CanvasLayer::_update_follow_viewport(bool p_force_exit)
{
	if (!is_inside_tree()) {
		return;
	}
	if (p_force_exit || !follow_viewport) {
		Renderer::canvas_set_parent(canvas, RID(), 1.0);
	}
	else {
		Renderer::canvas_set_parent(
			canvas, vp->get_world_2d()->get_canvas(), follow_viewport_scale);
	}
}

void CanvasLayer::set_parallax_enabled(bool p_enabled)
{
	if (parallax_enabled == p_enabled) {
		return;
	}

	if (parallax_enabled && is_inside_tree() && !parallax_group_name.is_empty()) {
		remove_from_group(parallax_group_name);
	}

	parallax_enabled = p_enabled;

	if (parallax_enabled && is_inside_tree()) {
		parallax_group_name = "__cameras_" + itos(get_viewport().get_id());
		add_to_group(parallax_group_name);
		_update_scroll();
	}
}

void CanvasLayer::_camera_moved(const Transform2D& p_transform, const Point2& p_screen_offset,
	const Point2& p_adj_screen_offset)
{
	if (!parallax_enabled) {
		return;
	}

	parallax_screen_offset = p_screen_offset;

	set_scroll_scale(p_transform.get_scale().dot(Vector2(0.5, 0.5)));
	set_scroll_offset(p_transform.get_origin());
}

void CanvasLayer::set_scroll_scale(real_t p_scale) { parallax_scale = p_scale; }

real_t CanvasLayer::get_scroll_scale() const { return parallax_scale; }

void CanvasLayer::set_scroll_offset(const Point2& p_ofs)
{
	parallax_offset = p_ofs;
	_update_scroll();
}

Point2 CanvasLayer::get_scroll_offset() const { return parallax_offset; }

void CanvasLayer::set_scroll_base_offset(const Point2& p_ofs)
{
	parallax_base_offset = p_ofs;
	_update_scroll();
}

Point2 CanvasLayer::get_scroll_base_offset() const { return parallax_base_offset; }

void CanvasLayer::set_scroll_base_scale(const Point2& p_ofs)
{
	parallax_base_scale = p_ofs;
	_update_scroll();
}

Point2 CanvasLayer::get_scroll_base_scale() const { return parallax_base_scale; }

void CanvasLayer::set_limit_begin(const Point2& p_ofs)
{
	parallax_limit_begin = p_ofs;
	_update_scroll();
}

Point2 CanvasLayer::get_limit_begin() const { return parallax_limit_begin; }

void CanvasLayer::set_limit_end(const Point2& p_ofs)
{
	parallax_limit_end = p_ofs;
	_update_scroll();
}

Point2 CanvasLayer::get_limit_end() const { return parallax_limit_end; }

void CanvasLayer::set_ignore_camera_zoom(bool p_ignore) { parallax_ignore_camera_zoom = p_ignore; }

bool CanvasLayer::is_ignore_camera_zoom() const { return parallax_ignore_camera_zoom; }

Vector2 CanvasLayer::get_final_offset() const { return parallax_final_offset; }

void CanvasLayer::_update_scroll()
{
	if (!parallax_enabled || !is_inside_tree()) {
		return;
	}

	Vector2 scroll_ofs = parallax_base_offset + parallax_offset * parallax_base_scale;

	Size2 vps = get_viewport_size();
	scroll_ofs = -scroll_ofs;
	if (parallax_limit_begin.x < parallax_limit_end.x) {
		if (scroll_ofs.x < parallax_limit_begin.x) {
			scroll_ofs.x = parallax_limit_begin.x;
		}
		else if (scroll_ofs.x + vps.x > parallax_limit_end.x) {
			scroll_ofs.x = parallax_limit_end.x - vps.x;
		}
	}

	if (parallax_limit_begin.y < parallax_limit_end.y) {
		if (scroll_ofs.y < parallax_limit_begin.y) {
			scroll_ofs.y = parallax_limit_begin.y;
		}
		else if (scroll_ofs.y + vps.y > parallax_limit_end.y) {
			scroll_ofs.y = parallax_limit_end.y - vps.y;
		}
	}
	scroll_ofs = -scroll_ofs;

	parallax_final_offset = scroll_ofs;

	real_t scroll_scale = parallax_scale;
	for (int i = 0; i < get_child_count(); i++) {
		ParallaxLayer* l = node_as_parallax_layer(get_child(i));
		if (!l) {
			continue;
		}

		if (parallax_ignore_camera_zoom) {
			l->set_base_offset_and_scale(
				(scroll_ofs + parallax_screen_offset * (scroll_scale - 1.0)) / scroll_scale, 1.0);
		}
		else {
			l->set_base_offset_and_scale(scroll_ofs, scroll_scale);
		}
	}
}

CanvasLayer::CanvasLayer(bool p_parallax)
{
	node_type_flags |= NODE_FLAG_CANVAS_LAYER;
	canvas = Renderer::canvas_create();
	if (p_parallax) {
		parallax_enabled = true;
		set_layer(-100);
	}
}

CanvasLayer::~CanvasLayer()
{
	ERR_FAIL_NULL(Renderer::data);
	Renderer::free_rid(canvas);
}

void CanvasLayer::set_visible(bool) {}

void CanvasLayer::set_custom_viewport(Node*) {}

#include "servers/display/display_server.hh"


#include "servers/display/display_server.hh"
#include "servers/display/display_server.hh"

// ---------------------------------------------------------------------------
// AudioStreamPlayer
// ---------------------------------------------------------------------------

void AudioStreamPlayer::set_stream(Ref<AudioStream> p_stream) { internal->set_stream(p_stream); }

Ref<AudioStream> AudioStreamPlayer::get_stream() const { return internal->stream; }

void AudioStreamPlayer::set_volume_db(float p_volume)
{
	ERR_FAIL_COND_MSG(Math::is_nan(p_volume), "Volume can't be set to NaN.");
	internal->volume_db = p_volume;

	Vector<AudioFrame> volume_vector = _get_volume_vector();
	for (Ref<AudioStreamPlayback>& playback : internal->stream_playbacks) {
		AudioServer::set_playback_all_bus_volumes_linear(playback, volume_vector);
	}
}

float AudioStreamPlayer::get_volume_db() const { return internal->volume_db; }

void AudioStreamPlayer::set_volume_linear(float p_volume)
{
	set_volume_db(Math::linear_to_db(p_volume));
}

float AudioStreamPlayer::get_volume_linear() const { return Math::db_to_linear(get_volume_db()); }

void AudioStreamPlayer::set_pitch_scale(float p_pitch_scale)
{
	internal->set_pitch_scale(p_pitch_scale);
}

float AudioStreamPlayer::get_pitch_scale() const { return internal->pitch_scale; }

void AudioStreamPlayer::set_max_polyphony(int p_max_polyphony)
{
	internal->set_max_polyphony(p_max_polyphony);
}

int AudioStreamPlayer::get_max_polyphony() const { return internal->max_polyphony; }

void AudioStreamPlayer::play(float p_from_pos)
{
	Ref<AudioStreamPlayback> stream_playback = internal->play_basic();
	if (stream_playback.is_null()) {
		return;
	}
	AudioServer::start_playback_stream(
		stream_playback, internal->bus, _get_volume_vector(), p_from_pos, internal->pitch_scale);
	internal->ensure_playback_limit();

	// Sample handling.
	if (stream_playback->get_is_sample() && stream_playback->get_sample_playback().is_valid()) {
		Ref<AudioSamplePlayback> sample_playback = stream_playback->get_sample_playback();
		sample_playback->offset = p_from_pos;
		sample_playback->volume_vector = _get_volume_vector();
		sample_playback->bus = get_bus();

		AudioServer::start_sample_playback(sample_playback);
	}
}

void AudioStreamPlayer::seek(float p_seconds) { internal->seek(p_seconds); }

void AudioStreamPlayer::stop() { internal->stop_basic(); }

bool AudioStreamPlayer::is_playing() const { return internal->is_playing(); }

float AudioStreamPlayer::get_playback_position() { return internal->get_playback_position(); }

void AudioStreamPlayer::set_bus(const String& p_bus)
{
	internal->bus = p_bus;
	for (const Ref<AudioStreamPlayback>& playback : internal->stream_playbacks) {
		AudioServer::set_playback_bus_exclusive(
			playback, p_bus, _get_volume_vector());
	}
}

String AudioStreamPlayer::get_bus() const { return internal->get_bus(); }

void AudioStreamPlayer::set_autoplay(bool p_enable) { internal->autoplay = p_enable; }

bool AudioStreamPlayer::is_autoplay_enabled() const { return internal->autoplay; }

void AudioStreamPlayer::set_mix_target(MixTarget p_target) { mix_target = p_target; }

AudioStreamPlayer::MixTarget AudioStreamPlayer::get_mix_target() const { return mix_target; }

void AudioStreamPlayer::_set_playing(bool p_enable) { internal->set_playing(p_enable); }

void AudioStreamPlayer::set_stream_paused(bool p_pause) { internal->set_stream_paused(p_pause); }

bool AudioStreamPlayer::get_stream_paused() const { return internal->get_stream_paused(); }

Vector<AudioFrame> AudioStreamPlayer::_get_volume_vector()
{
	Vector<AudioFrame> volume_vector;
	// We need at most four stereo pairs (for 7.1 systems).
	volume_vector.resize(4);

	// Initialize the volume vector to zero.
	for (AudioFrame& channel_volume_db : volume_vector) {
		channel_volume_db = AudioFrame(0, 0);
	}

	float volume_linear = Math::db_to_linear(internal->volume_db);

	// Set the volume vector up according to the speaker mode and mix target.
	// TODO do we need to scale the volume down when we output to more channels?
	if (AudioServer::get_speaker_mode() == AudioServer::SPEAKER_MODE_STEREO) {
		volume_vector.write[0] = AudioFrame(volume_linear, volume_linear);
	}
	else {
		switch (mix_target) {
		case MIX_TARGET_STEREO: {
			volume_vector.write[0] = AudioFrame(volume_linear, volume_linear);
		} break;
		case MIX_TARGET_SURROUND: {
			// TODO Make sure this is right.
			volume_vector.write[0] = AudioFrame(volume_linear, volume_linear);
			volume_vector.write[1] = AudioFrame(volume_linear, /* LFE= */ 1.0f);
			volume_vector.write[2] = AudioFrame(volume_linear, volume_linear);
			volume_vector.write[3] = AudioFrame(volume_linear, volume_linear);
		} break;
		case MIX_TARGET_CENTER: {
			// TODO Make sure this is right.
			volume_vector.write[1] = AudioFrame(volume_linear, /* LFE= */ 1.0f);
		} break;
		}
	}
	return volume_vector;
}

bool AudioStreamPlayer::has_stream_playback() { return internal->has_stream_playback(); }

Ref<AudioStreamPlayback> AudioStreamPlayer::get_stream_playback()
{
	return internal->get_stream_playback();
}

AudioServer::PlaybackType AudioStreamPlayer::get_playback_type() const
{
	return internal->get_playback_type();
}

void AudioStreamPlayer::set_playback_type(AudioServer::PlaybackType p_playback_type)
{
	internal->set_playback_type(p_playback_type);
}

AudioStreamPlayer::~AudioStreamPlayer() { memdelete(internal); }

// ---------------------------------------------------------------------------
// AudioStreamPlayerInternal
// ---------------------------------------------------------------------------

void AudioStreamPlayerInternal::set_stream(Ref<AudioStream>) {}

void AudioStreamPlayerInternal::set_playing(bool) {}

void AudioStreamPlayerInternal::seek(float) {}

Ref<AudioStreamPlayback> AudioStreamPlayerInternal::play_basic()
{
	Ref<AudioStreamPlayback> asp = memnew(AudioStreamPlayback);
	return asp;
}

void AudioStreamPlayerInternal::process() {}

void AudioStreamPlayerInternal::notification(int) {}

#include "servers/display/display_server.hh"
#include "servers/display/display_server.hh"

void AudioStreamPlayerInternal::_set_process(bool p_enabled)
{
	if (physical) {
		node->set_physics_process_internal(p_enabled);
	}
	else {
		node->set_process_internal(p_enabled);
	}
}

void AudioStreamPlayerInternal::ensure_playback_limit()
{
	while (stream_playbacks.size() > max_polyphony) {
		AudioServer::stop_playback_stream(stream_playbacks[0]);
		stream_playbacks.remove_at(0);
	}
}

void AudioStreamPlayerInternal::set_stream_paused(bool p_pause)
{
	// TODO this does not have perfect recall, fix that maybe? If there are zero playbacks
	// registered with the AudioServer, this bool isn't persisted.
	for (Ref<AudioStreamPlayback>& playback : stream_playbacks) {
		AudioServer::set_playback_paused(playback, p_pause);
		if (_is_sample() && playback->get_sample_playback().is_valid()) {
			AudioServer::set_sample_playback_pause(
				playback->get_sample_playback(), p_pause);
		}
	}
}

bool AudioStreamPlayerInternal::get_stream_paused() const
{
	// There's currently no way to pause some playback streams but not others. Check the first and
	// don't bother looking at the rest.
	if (!stream_playbacks.is_empty()) {
		return AudioServer::is_playback_paused(stream_playbacks[0]);
	}
	return false;
}

void AudioStreamPlayerInternal::stop_basic()
{
	for (Ref<AudioStreamPlayback>& playback : stream_playbacks) {
		AudioServer::stop_playback_stream(playback);
	}
	stream_playbacks.clear();

	active.clear();
	_set_process(false);
}

bool AudioStreamPlayerInternal::is_playing() const
{
	for (const Ref<AudioStreamPlayback>& playback : stream_playbacks) {
		if (AudioServer::is_playback_active(playback)) {
			return true;
		}
	}
	return false;
}

float AudioStreamPlayerInternal::get_playback_position()
{
	// Return the playback position of the most recently started playback stream.
	if (!stream_playbacks.is_empty()) {
		return AudioServer::get_playback_position(
			stream_playbacks[stream_playbacks.size() - 1]);
	}
	return 0;
}

bool AudioStreamPlayerInternal::is_active() const { return active.is_set(); }

void AudioStreamPlayerInternal::set_pitch_scale(float p_pitch_scale)
{
	ERR_FAIL_COND(p_pitch_scale <= 0.0);
	pitch_scale = p_pitch_scale;

	for (Ref<AudioStreamPlayback>& playback : stream_playbacks) {
		AudioServer::set_playback_pitch_scale(playback, pitch_scale);
	}
}

void AudioStreamPlayerInternal::set_max_polyphony(int p_max_polyphony)
{
	if (p_max_polyphony > 0) {
		max_polyphony = p_max_polyphony;
	}
}

bool AudioStreamPlayerInternal::has_stream_playback() { return !stream_playbacks.is_empty(); }

Ref<AudioStreamPlayback> AudioStreamPlayerInternal::get_stream_playback()
{
	ERR_FAIL_COND_V_MSG(stream_playbacks.is_empty(), Ref<AudioStreamPlayback>(),
		"Player is inactive. Call play() before requesting get_stream_playback().");
	return stream_playbacks[stream_playbacks.size() - 1];
}

void AudioStreamPlayerInternal::set_playback_type(AudioServer::PlaybackType p_playback_type)
{
	playback_type = p_playback_type;
}

AudioServer::PlaybackType AudioStreamPlayerInternal::get_playback_type() const
{
	return playback_type;
}

String AudioStreamPlayerInternal::get_bus() const
{
	const String bus_name = bus;
	for (int i = 0; i < AudioServer::get_bus_count(); i++) {
		if (AudioServer::get_bus_name(i) == bus_name) {
			return bus;
		}
	}
	return SceneString(Master);
}

// ---------------------------------------------------------------------------
// AudioServer / AudioDriver
// ---------------------------------------------------------------------------

Error AudioServer::set_input_device_active(bool) { return OK; }

int AudioDriver::_get_configured_mix_rate() { return 0; }

