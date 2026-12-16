/**************************************************************************/
/*  scene_gui_controls.cc                                                 */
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
#include "servers/display/display_server.hh"

// ---------------------------------------------------------------------------
// Control
// ---------------------------------------------------------------------------

#define MAX_NEIGHBOR_SEARCH_COUNT 512

#ifdef TOOLS_ENABLED
void Control::_edit_set_position(const Point2& p_position)
{
	ERR_FAIL_COND_MSG(
		!Engine::is_editor_hint(), "This function can only be used from editor plugins.");
	set_position(p_position, false);
}

Point2 Control::_edit_get_position() const { return get_position(); }

void Control::_edit_set_scale(const Size2& p_scale) { set_scale(p_scale); }

Size2 Control::_edit_get_scale() const { return data.scale; }

void Control::_edit_set_rect(const Rect2& p_edit_rect)
{
	ERR_FAIL_COND_MSG(
		!Engine::is_editor_hint(), "This function can only be used from editor plugins.");
	Vector2 rect_new_pos_in_parent_space = get_transform().xform(p_edit_rect.position);
	set_size(p_edit_rect.size, false);
	set_position(rect_new_pos_in_parent_space - _get_internal_transform().get_origin(), false);
}

void Control::_edit_set_rotation(real_t p_rotation) { set_rotation(p_rotation); }

real_t Control::_edit_get_rotation() const { return get_rotation(); }

bool Control::_edit_use_rotation() const { return true; }

void Control::_edit_set_pivot(const Point2& p_pivot)
{
	Vector2 delta_pivot = p_pivot - get_pivot_offset();
	Vector2 move = Vector2(
		(std::cos(data.rotation) - 1.0) * delta_pivot.x - std::sin(data.rotation) * delta_pivot.y,
		std::sin(data.rotation) * delta_pivot.x + (std::cos(data.rotation) - 1.0) * delta_pivot.y);
	set_position(get_position() + move);
	set_pivot_offset(p_pivot);
	set_pivot_offset_ratio(Vector2());
}

Point2 Control::_edit_get_pivot() const { return get_combined_pivot_offset(); }

bool Control::_edit_use_pivot() const { return true; }

Size2 Control::_edit_get_minimum_size() const { return get_combined_minimum_size(); }
#endif // TOOLS_ENABLED

#ifdef DEBUG_ENABLED
Rect2 Control::_edit_get_rect() const { return Rect2(Point2(), get_size()); }

bool Control::_edit_use_rect() const { return true; }
#endif // DEBUG_ENABLED

void Control::reparent(Node* p_parent, bool p_keep_global_transform)
{
	ERR_MAIN_THREAD_GUARD;
	if (p_keep_global_transform) {
		Transform2D temp = get_global_transform();
		Node::reparent(p_parent);
		set_global_position(temp.get_origin());
	}
	else {
		Node::reparent(p_parent);
	}
}

int Control::root_layout_direction = 0;

void Control::set_root_layout_direction(int p_root_dir) { root_layout_direction = p_root_dir; }

PackedStringArray Control::get_configuration_warnings() const
{
	ERR_READ_THREAD_GUARD_V(PackedStringArray());
	PackedStringArray warnings = CanvasItem::get_configuration_warnings();

	if (data.mouse_filter == MOUSE_FILTER_IGNORE && !data.tooltip.is_empty()) {
		warnings.push_back(
			RTR("The Hint Tooltip won't be displayed as the control's Mouse Filter is set to "
				"\"Ignore\". To solve this, set the Mouse Filter to \"Stop\" or \"Pass\"."));
	}

	return warnings;
}

String Control::_get_accessibility_name() const
{
	if (get_parent_control()) {
		String container_info = get_parent_control()->get_accessibility_container_name(this);
		return container_info.is_empty() ? get_accessibility_name()
										 : get_accessibility_name() + " " + container_info;
	}
	else {
		return get_accessibility_name();
	}
}

bool Control::is_text_field() const
{
	ERR_READ_THREAD_GUARD_V(false);
	return false;
}

String Control::properties_managed_by_container[] = {"offset_left", "offset_top", "offset_right",
	"offset_bottom", "anchor_left", "anchor_top", "anchor_right", "anchor_bottom", "position",
	"rotation", "scale", "size"};

bool Control::_property_can_revert(const String& p_name) const
{
	if (p_name == "layout_mode" || p_name == "anchors_preset") {
		return true;
	}

	return false;
}

Control* Control::get_parent_control() const
{
	ERR_READ_THREAD_GUARD_V(nullptr);
	return data.parent_control;
}

Window* Control::get_parent_window() const
{
	ERR_READ_THREAD_GUARD_V(nullptr);
	return data.parent_window;
}

Rect2 Control::get_parent_anchorable_rect() const
{
	ERR_READ_THREAD_GUARD_V(Rect2());
	if (!is_inside_tree()) {
		return Rect2();
	}

	Rect2 parent_rect;
	if (data.parent_canvas_item) {
		parent_rect = data.parent_canvas_item->get_anchorable_rect();
	}
	else {
#ifdef TOOLS_ENABLED
		Node* edited_scene_root = SceneTree::get_edited_scene_root();
		Node* scene_root_parent = edited_scene_root ? edited_scene_root->get_parent() : nullptr;
		if (scene_root_parent && get_viewport() == scene_root_parent->get_viewport()) {
			parent_rect.size =
				Size2(GLOBAL_GET_CACHED(real_t, "display/window/size/viewport_width"),
					GLOBAL_GET_CACHED(real_t, "display/window/size/viewport_height"));
		}
		else {
			Viewport* vp = get_viewport();
			if (!vp && SceneTree::is_initialized()) {
				vp = SceneTree::get_root();
			}

			if (vp) {
				parent_rect = vp->get_visible_rect();
			}
			else {
				return Rect2();
			}
		}
#else
		parent_rect = get_viewport()->get_visible_rect();
#endif // TOOLS_ENABLED
	}
	return parent_rect;
}

Size2 Control::get_parent_area_size() const
{
	ERR_READ_THREAD_GUARD_V(Size2());
	return get_parent_anchorable_rect().size;
}

Transform2D Control::_get_internal_transform() const
{
	// T(pivot_offset) * R(rotation) * S(scale) * T(-pivot_offset)
	Transform2D xform(data.rotation, data.scale, 0.0f, get_combined_pivot_offset());
	xform.translate_local(-get_combined_pivot_offset());

	return xform;
}

void Control::_update_canvas_item_transform()
{
	Transform2D xform = _get_internal_transform();
	xform[2] += get_position();

	// We use a little workaround to avoid flickering when moving the pivot with _edit_set_pivot()
	if (is_inside_tree() && Math::abs(Math::sin(data.rotation * 4.0f)) < 0.00001f &&
		get_viewport()->is_snap_controls_to_pixels_enabled()) {
		xform[2] = (xform[2] + Vector2(0.5, 0.5)).floor();
	}

	Renderer::canvas_item_set_transform(get_canvas_item(), xform);
}

Transform2D Control::get_transform() const
{
	ERR_READ_THREAD_GUARD_V(Transform2D());
	Transform2D xform = _get_internal_transform();
	xform[2] += get_position();
	return xform;
}

void Control::_top_level_changed_on_parent()
{
	// Update root control status.
	_notification(NOTIFICATION_EXIT_CANVAS);
	_notification(NOTIFICATION_ENTER_CANVAS);
}

void Control::_set_anchor(Side p_side, real_t p_anchor) { set_anchor(p_side, p_anchor); }

void Control::set_anchor(
	Side p_side, real_t p_anchor, bool p_keep_offset, bool p_push_opposite_anchor)
{
}

real_t Control::get_anchor(Side p_side) const
{
	ERR_READ_THREAD_GUARD_V(0);
	ERR_FAIL_INDEX_V(int(p_side), 4, 0.0);

	return data.anchor[p_side];
}

void Control::set_offset(Side p_side, real_t p_value)
{
	ERR_MAIN_THREAD_GUARD;
	ERR_FAIL_INDEX((int)p_side, 4);
	if (data.offset[p_side] == p_value) {
		return;
	}

	data.offset[p_side] = p_value;
	_size_changed();
}

real_t Control::get_offset(Side p_side) const
{
	ERR_READ_THREAD_GUARD_V(0);
	ERR_FAIL_INDEX_V((int)p_side, 4, 0);

	return data.offset[p_side];
}

void Control::set_anchor_and_offset(
	Side p_side, real_t p_anchor, real_t p_pos, bool p_push_opposite_anchor)
{
	ERR_MAIN_THREAD_GUARD;
	set_anchor(p_side, p_anchor, false, p_push_opposite_anchor);
	set_offset(p_side, p_pos);
}

void Control::set_begin(const Point2& p_point)
{
	ERR_MAIN_THREAD_GUARD;
	ERR_FAIL_COND(!std::isfinite(p_point.x) || !std::isfinite(p_point.y));
	if (data.offset[0] == p_point.x && data.offset[1] == p_point.y) {
		return;
	}

	data.offset[0] = p_point.x;
	data.offset[1] = p_point.y;
	_size_changed();
}

Point2 Control::get_begin() const
{
	ERR_READ_THREAD_GUARD_V(Vector2());
	return Point2(data.offset[0], data.offset[1]);
}

void Control::set_end(const Point2& p_point)
{
	ERR_MAIN_THREAD_GUARD;
	if (data.offset[2] == p_point.x && data.offset[3] == p_point.y) {
		return;
	}

	data.offset[2] = p_point.x;
	data.offset[3] = p_point.y;
	_size_changed();
}

Point2 Control::get_end() const
{
	ERR_READ_THREAD_GUARD_V(Point2());
	return Point2(data.offset[2], data.offset[3]);
}

void Control::set_h_grow_direction(GrowDirection p_direction)
{
	ERR_MAIN_THREAD_GUARD;
	if (data.h_grow == p_direction) {
		return;
	}

	ERR_FAIL_INDEX((int)p_direction, 3);

	data.h_grow = p_direction;
	_size_changed();
}

Control::GrowDirection Control::get_h_grow_direction() const
{
	ERR_READ_THREAD_GUARD_V(GROW_DIRECTION_BEGIN);
	return data.h_grow;
}

void Control::set_v_grow_direction(GrowDirection p_direction)
{
	ERR_MAIN_THREAD_GUARD;
	if (data.v_grow == p_direction) {
		return;
	}

	ERR_FAIL_INDEX((int)p_direction, 3);

	data.v_grow = p_direction;
	_size_changed();
}

Control::GrowDirection Control::get_v_grow_direction() const
{
	ERR_READ_THREAD_GUARD_V(GROW_DIRECTION_BEGIN);
	return data.v_grow;
}

void Control::_compute_layout_rect(Rect2 p_rect, bool p_keep_offsets)
{
	Size2 parent_rect_size = get_parent_anchorable_rect().size;
	if (p_keep_offsets) {
		// If computing anchors, we need to ensure the parent rect size is valid to avoid division
		// by zero.
		ERR_FAIL_COND(parent_rect_size.x == 0.0f);
		ERR_FAIL_COND(parent_rect_size.y == 0.0f);
	}

	real_t x = p_rect.position.x;
	real_t y = p_rect.position.y;

	if (_get_layout_mode() != LayoutMode::LAYOUT_MODE_CONTAINER) {
		float left_grow_factor = (data.h_grow == GROW_DIRECTION_BEGIN) ? 1.0f
								 : (data.h_grow == GROW_DIRECTION_END) ? 0.0f
																	   : 0.5f;
		float top_grow_factor = (data.v_grow == GROW_DIRECTION_BEGIN) ? 1.0f
								: (data.v_grow == GROW_DIRECTION_END) ? 0.0f
																	  : 0.5f;

		Size2 size_diff = p_rect.size - data.size_cache;

		x -= size_diff.x * (is_layout_rtl() ? (1.0f - left_grow_factor) : left_grow_factor);
		y -= size_diff.y * top_grow_factor;
	}

	if (is_layout_rtl()) {
		x = parent_rect_size.x - x - p_rect.size.x;
	}

	if (p_keep_offsets) {
		data.anchor[0] = (x - data.offset[0]) / parent_rect_size.x;
		data.anchor[1] = (y - data.offset[1]) / parent_rect_size.y;
		data.anchor[2] = (x + p_rect.size.x - data.offset[2]) / parent_rect_size.x;
		data.anchor[3] = (y + p_rect.size.y - data.offset[3]) / parent_rect_size.y;
	}
	else {
		data.offset[0] = x - (data.anchor[0] * parent_rect_size.x);
		data.offset[1] = y - (data.anchor[1] * parent_rect_size.y);
		data.offset[2] = x + p_rect.size.x - (data.anchor[2] * parent_rect_size.x);
		data.offset[3] = y + p_rect.size.y - (data.anchor[3] * parent_rect_size.y);
	}
}

int Control::_get_anchors_layout_preset() const
{
	// If this is a layout mode that doesn't rely on anchors, avoid excessive checks.
	if (data.stored_layout_mode != LayoutMode::LAYOUT_MODE_UNCONTROLLED &&
		data.stored_layout_mode != LayoutMode::LAYOUT_MODE_ANCHORS) {
		return LayoutPreset::PRESET_TOP_LEFT;
	}

	// If the custom preset was selected by user, use it.
	if (data.stored_use_custom_anchors) {
		return -1;
	}

	// Check anchors to determine if the current state matches a preset, or not.

	float left = get_anchor(SIDE_LEFT);
	float right = get_anchor(SIDE_RIGHT);
	float top = get_anchor(SIDE_TOP);
	float bottom = get_anchor(SIDE_BOTTOM);

	if (left == (float)ANCHOR_BEGIN && right == (float)ANCHOR_BEGIN && top == (float)ANCHOR_BEGIN &&
		bottom == (float)ANCHOR_BEGIN) {
		return (int)LayoutPreset::PRESET_TOP_LEFT;
	}
	if (left == (float)ANCHOR_END && right == (float)ANCHOR_END && top == (float)ANCHOR_BEGIN &&
		bottom == (float)ANCHOR_BEGIN) {
		return (int)LayoutPreset::PRESET_TOP_RIGHT;
	}
	if (left == (float)ANCHOR_BEGIN && right == (float)ANCHOR_BEGIN && top == (float)ANCHOR_END &&
		bottom == (float)ANCHOR_END) {
		return (int)LayoutPreset::PRESET_BOTTOM_LEFT;
	}
	if (left == (float)ANCHOR_END && right == (float)ANCHOR_END && top == (float)ANCHOR_END &&
		bottom == (float)ANCHOR_END) {
		return (int)LayoutPreset::PRESET_BOTTOM_RIGHT;
	}

	if (left == (float)ANCHOR_BEGIN && right == (float)ANCHOR_BEGIN && top == 0.5 &&
		bottom == 0.5) {
		return (int)LayoutPreset::PRESET_CENTER_LEFT;
	}
	if (left == (float)ANCHOR_END && right == (float)ANCHOR_END && top == 0.5 && bottom == 0.5) {
		return (int)LayoutPreset::PRESET_CENTER_RIGHT;
	}
	if (left == 0.5 && right == 0.5 && top == (float)ANCHOR_BEGIN &&
		bottom == (float)ANCHOR_BEGIN) {
		return (int)LayoutPreset::PRESET_CENTER_TOP;
	}
	if (left == 0.5 && right == 0.5 && top == (float)ANCHOR_END && bottom == (float)ANCHOR_END) {
		return (int)LayoutPreset::PRESET_CENTER_BOTTOM;
	}
	if (left == 0.5 && right == 0.5 && top == 0.5 && bottom == 0.5) {
		return (int)LayoutPreset::PRESET_CENTER;
	}

	if (left == (float)ANCHOR_BEGIN && right == (float)ANCHOR_BEGIN && top == (float)ANCHOR_BEGIN &&
		bottom == (float)ANCHOR_END) {
		return (int)LayoutPreset::PRESET_LEFT_WIDE;
	}
	if (left == (float)ANCHOR_END && right == (float)ANCHOR_END && top == (float)ANCHOR_BEGIN &&
		bottom == (float)ANCHOR_END) {
		return (int)LayoutPreset::PRESET_RIGHT_WIDE;
	}
	if (left == (float)ANCHOR_BEGIN && right == (float)ANCHOR_END && top == (float)ANCHOR_BEGIN &&
		bottom == (float)ANCHOR_BEGIN) {
		return (int)LayoutPreset::PRESET_TOP_WIDE;
	}
	if (left == (float)ANCHOR_BEGIN && right == (float)ANCHOR_END && top == (float)ANCHOR_END &&
		bottom == (float)ANCHOR_END) {
		return (int)LayoutPreset::PRESET_BOTTOM_WIDE;
	}

	if (left == 0.5 && right == 0.5 && top == (float)ANCHOR_BEGIN && bottom == (float)ANCHOR_END) {
		return (int)LayoutPreset::PRESET_VCENTER_WIDE;
	}
	if (left == (float)ANCHOR_BEGIN && right == (float)ANCHOR_END && top == 0.5 && bottom == 0.5) {
		return (int)LayoutPreset::PRESET_HCENTER_WIDE;
	}

	if (left == (float)ANCHOR_BEGIN && right == (float)ANCHOR_END && top == (float)ANCHOR_BEGIN &&
		bottom == (float)ANCHOR_END) {
		return (int)LayoutPreset::PRESET_FULL_RECT;
	}

	// Does not match any preset, return "Custom".
	return -1;
}

void Control::set_anchors_preset(LayoutPreset p_preset, bool p_keep_offsets)
{
	ERR_MAIN_THREAD_GUARD;
	ERR_FAIL_INDEX((int)p_preset, 16);

	// Left
	switch (p_preset) {
	case PRESET_TOP_LEFT:
	case PRESET_BOTTOM_LEFT:
	case PRESET_CENTER_LEFT:
	case PRESET_TOP_WIDE:
	case PRESET_BOTTOM_WIDE:
	case PRESET_LEFT_WIDE:
	case PRESET_HCENTER_WIDE:
	case PRESET_FULL_RECT:
		set_anchor(SIDE_LEFT, ANCHOR_BEGIN, p_keep_offsets);
		break;

	case PRESET_CENTER_TOP:
	case PRESET_CENTER_BOTTOM:
	case PRESET_CENTER:
	case PRESET_VCENTER_WIDE:
		set_anchor(SIDE_LEFT, 0.5, p_keep_offsets);
		break;

	case PRESET_TOP_RIGHT:
	case PRESET_BOTTOM_RIGHT:
	case PRESET_CENTER_RIGHT:
	case PRESET_RIGHT_WIDE:
		set_anchor(SIDE_LEFT, ANCHOR_END, p_keep_offsets);
		break;
	}

	// Top
	switch (p_preset) {
	case PRESET_TOP_LEFT:
	case PRESET_TOP_RIGHT:
	case PRESET_CENTER_TOP:
	case PRESET_LEFT_WIDE:
	case PRESET_RIGHT_WIDE:
	case PRESET_TOP_WIDE:
	case PRESET_VCENTER_WIDE:
	case PRESET_FULL_RECT:
		set_anchor(SIDE_TOP, ANCHOR_BEGIN, p_keep_offsets);
		break;

	case PRESET_CENTER_LEFT:
	case PRESET_CENTER_RIGHT:
	case PRESET_CENTER:
	case PRESET_HCENTER_WIDE:
		set_anchor(SIDE_TOP, 0.5, p_keep_offsets);
		break;

	case PRESET_BOTTOM_LEFT:
	case PRESET_BOTTOM_RIGHT:
	case PRESET_CENTER_BOTTOM:
	case PRESET_BOTTOM_WIDE:
		set_anchor(SIDE_TOP, ANCHOR_END, p_keep_offsets);
		break;
	}

	// Right
	switch (p_preset) {
	case PRESET_TOP_LEFT:
	case PRESET_BOTTOM_LEFT:
	case PRESET_CENTER_LEFT:
	case PRESET_LEFT_WIDE:
		set_anchor(SIDE_RIGHT, ANCHOR_BEGIN, p_keep_offsets);
		break;

	case PRESET_CENTER_TOP:
	case PRESET_CENTER_BOTTOM:
	case PRESET_CENTER:
	case PRESET_VCENTER_WIDE:
		set_anchor(SIDE_RIGHT, 0.5, p_keep_offsets);
		break;

	case PRESET_TOP_RIGHT:
	case PRESET_BOTTOM_RIGHT:
	case PRESET_CENTER_RIGHT:
	case PRESET_TOP_WIDE:
	case PRESET_RIGHT_WIDE:
	case PRESET_BOTTOM_WIDE:
	case PRESET_HCENTER_WIDE:
	case PRESET_FULL_RECT:
		set_anchor(SIDE_RIGHT, ANCHOR_END, p_keep_offsets);
		break;
	}

	// Bottom
	switch (p_preset) {
	case PRESET_TOP_LEFT:
	case PRESET_TOP_RIGHT:
	case PRESET_CENTER_TOP:
	case PRESET_TOP_WIDE:
		set_anchor(SIDE_BOTTOM, ANCHOR_BEGIN, p_keep_offsets);
		break;

	case PRESET_CENTER_LEFT:
	case PRESET_CENTER_RIGHT:
	case PRESET_CENTER:
	case PRESET_HCENTER_WIDE:
		set_anchor(SIDE_BOTTOM, 0.5, p_keep_offsets);
		break;

	case PRESET_BOTTOM_LEFT:
	case PRESET_BOTTOM_RIGHT:
	case PRESET_CENTER_BOTTOM:
	case PRESET_LEFT_WIDE:
	case PRESET_RIGHT_WIDE:
	case PRESET_BOTTOM_WIDE:
	case PRESET_VCENTER_WIDE:
	case PRESET_FULL_RECT:
		set_anchor(SIDE_BOTTOM, ANCHOR_END, p_keep_offsets);
		break;
	}
}

void Control::set_offsets_preset(
	LayoutPreset p_preset, LayoutPresetMode p_resize_mode, int p_margin)
{
	ERR_MAIN_THREAD_GUARD;
	ERR_FAIL_INDEX((int)p_preset, 16);
	ERR_FAIL_INDEX((int)p_resize_mode, 4);

	// Calculate the size if the node is not resized
	Size2 min_size = get_minimum_size();
	Size2 new_size = get_size();
	if (p_resize_mode == PRESET_MODE_MINSIZE || p_resize_mode == PRESET_MODE_KEEP_HEIGHT) {
		new_size.x = min_size.x;
	}
	if (p_resize_mode == PRESET_MODE_MINSIZE || p_resize_mode == PRESET_MODE_KEEP_WIDTH) {
		new_size.y = min_size.y;
	}

	Rect2 parent_rect = get_parent_anchorable_rect();

	real_t x = parent_rect.size.x;
	if (is_layout_rtl()) {
		x = parent_rect.size.x - x - new_size.x;
	}
	// Left
	switch (p_preset) {
	case PRESET_TOP_LEFT:
	case PRESET_BOTTOM_LEFT:
	case PRESET_CENTER_LEFT:
	case PRESET_TOP_WIDE:
	case PRESET_BOTTOM_WIDE:
	case PRESET_LEFT_WIDE:
	case PRESET_HCENTER_WIDE:
	case PRESET_FULL_RECT:
		data.offset[0] = x * (0.0 - data.anchor[0]) + p_margin + parent_rect.position.x;
		break;

	case PRESET_CENTER_TOP:
	case PRESET_CENTER_BOTTOM:
	case PRESET_CENTER:
	case PRESET_VCENTER_WIDE:
		data.offset[0] = x * (0.5 - data.anchor[0]) - new_size.x / 2 + parent_rect.position.x;
		break;

	case PRESET_TOP_RIGHT:
	case PRESET_BOTTOM_RIGHT:
	case PRESET_CENTER_RIGHT:
	case PRESET_RIGHT_WIDE:
		data.offset[0] =
			x * (1.0 - data.anchor[0]) - new_size.x - p_margin + parent_rect.position.x;
		break;
	}

	// Top
	switch (p_preset) {
	case PRESET_TOP_LEFT:
	case PRESET_TOP_RIGHT:
	case PRESET_CENTER_TOP:
	case PRESET_LEFT_WIDE:
	case PRESET_RIGHT_WIDE:
	case PRESET_TOP_WIDE:
	case PRESET_VCENTER_WIDE:
	case PRESET_FULL_RECT:
		data.offset[1] =
			parent_rect.size.y * (0.0 - data.anchor[1]) + p_margin + parent_rect.position.y;
		break;

	case PRESET_CENTER_LEFT:
	case PRESET_CENTER_RIGHT:
	case PRESET_CENTER:
	case PRESET_HCENTER_WIDE:
		data.offset[1] =
			parent_rect.size.y * (0.5 - data.anchor[1]) - new_size.y / 2 + parent_rect.position.y;
		break;

	case PRESET_BOTTOM_LEFT:
	case PRESET_BOTTOM_RIGHT:
	case PRESET_CENTER_BOTTOM:
	case PRESET_BOTTOM_WIDE:
		data.offset[1] = parent_rect.size.y * (1.0 - data.anchor[1]) - new_size.y - p_margin +
						 parent_rect.position.y;
		break;
	}

	// Right
	switch (p_preset) {
	case PRESET_TOP_LEFT:
	case PRESET_BOTTOM_LEFT:
	case PRESET_CENTER_LEFT:
	case PRESET_LEFT_WIDE:
		data.offset[2] =
			x * (0.0 - data.anchor[2]) + new_size.x + p_margin + parent_rect.position.x;
		break;

	case PRESET_CENTER_TOP:
	case PRESET_CENTER_BOTTOM:
	case PRESET_CENTER:
	case PRESET_VCENTER_WIDE:
		data.offset[2] = x * (0.5 - data.anchor[2]) + new_size.x / 2 + parent_rect.position.x;
		break;

	case PRESET_TOP_RIGHT:
	case PRESET_BOTTOM_RIGHT:
	case PRESET_CENTER_RIGHT:
	case PRESET_TOP_WIDE:
	case PRESET_RIGHT_WIDE:
	case PRESET_BOTTOM_WIDE:
	case PRESET_HCENTER_WIDE:
	case PRESET_FULL_RECT:
		data.offset[2] = x * (1.0 - data.anchor[2]) - p_margin + parent_rect.position.x;
		break;
	}

	// Bottom
	switch (p_preset) {
	case PRESET_TOP_LEFT:
	case PRESET_TOP_RIGHT:
	case PRESET_CENTER_TOP:
	case PRESET_TOP_WIDE:
		data.offset[3] = parent_rect.size.y * (0.0 - data.anchor[3]) + new_size.y + p_margin +
						 parent_rect.position.y;
		break;

	case PRESET_CENTER_LEFT:
	case PRESET_CENTER_RIGHT:
	case PRESET_CENTER:
	case PRESET_HCENTER_WIDE:
		data.offset[3] =
			parent_rect.size.y * (0.5 - data.anchor[3]) + new_size.y / 2 + parent_rect.position.y;
		break;

	case PRESET_BOTTOM_LEFT:
	case PRESET_BOTTOM_RIGHT:
	case PRESET_CENTER_BOTTOM:
	case PRESET_LEFT_WIDE:
	case PRESET_RIGHT_WIDE:
	case PRESET_BOTTOM_WIDE:
	case PRESET_VCENTER_WIDE:
	case PRESET_FULL_RECT:
		data.offset[3] =
			parent_rect.size.y * (1.0 - data.anchor[3]) - p_margin + parent_rect.position.y;
		break;
	}

	_size_changed();
}

void Control::set_anchors_and_offsets_preset(
	LayoutPreset p_preset, LayoutPresetMode p_resize_mode, int p_margin)
{
	ERR_MAIN_THREAD_GUARD;
	set_anchors_preset(p_preset);
	set_offsets_preset(p_preset, p_resize_mode, p_margin);
}

void Control::set_grow_direction_preset(LayoutPreset p_preset)
{
	ERR_MAIN_THREAD_GUARD;
	// Select correct horizontal grow direction.
	switch (p_preset) {
	case PRESET_TOP_LEFT:
	case PRESET_BOTTOM_LEFT:
	case PRESET_CENTER_LEFT:
	case PRESET_LEFT_WIDE:
		set_h_grow_direction(GrowDirection::GROW_DIRECTION_END);
		break;
	case PRESET_TOP_RIGHT:
	case PRESET_BOTTOM_RIGHT:
	case PRESET_CENTER_RIGHT:
	case PRESET_RIGHT_WIDE:
		set_h_grow_direction(GrowDirection::GROW_DIRECTION_BEGIN);
		break;
	case PRESET_CENTER_TOP:
	case PRESET_CENTER_BOTTOM:
	case PRESET_CENTER:
	case PRESET_TOP_WIDE:
	case PRESET_BOTTOM_WIDE:
	case PRESET_VCENTER_WIDE:
	case PRESET_HCENTER_WIDE:
	case PRESET_FULL_RECT:
		set_h_grow_direction(GrowDirection::GROW_DIRECTION_BOTH);
		break;
	}

	// Select correct vertical grow direction.
	switch (p_preset) {
	case PRESET_TOP_LEFT:
	case PRESET_TOP_RIGHT:
	case PRESET_CENTER_TOP:
	case PRESET_TOP_WIDE:
		set_v_grow_direction(GrowDirection::GROW_DIRECTION_END);
		break;

	case PRESET_BOTTOM_LEFT:
	case PRESET_BOTTOM_RIGHT:
	case PRESET_CENTER_BOTTOM:
	case PRESET_BOTTOM_WIDE:
		set_v_grow_direction(GrowDirection::GROW_DIRECTION_BEGIN);
		break;

	case PRESET_CENTER_LEFT:
	case PRESET_CENTER_RIGHT:
	case PRESET_CENTER:
	case PRESET_LEFT_WIDE:
	case PRESET_RIGHT_WIDE:
	case PRESET_VCENTER_WIDE:
	case PRESET_HCENTER_WIDE:
	case PRESET_FULL_RECT:
		set_v_grow_direction(GrowDirection::GROW_DIRECTION_BOTH);
		break;
	}
}

void Control::_set_position(const Point2& p_point) { set_position(p_point); }

void Control::set_position(const Point2& p_point, bool p_keep_offsets)
{
	ERR_MAIN_THREAD_GUARD;

#ifdef TOOLS_ENABLED
	// Can't compute anchors, set position directly and return immediately.
	if (saving && !is_inside_tree()) {
		data.pos_cache = p_point;
		return;
	}
#endif // TOOLS_ENABLED

	_compute_layout_rect(Rect2(p_point, data.size_cache), p_keep_offsets);
	_size_changed();
}

Size2 Control::get_position() const
{
	ERR_READ_THREAD_GUARD_V(Size2());
	return data.pos_cache;
}

void Control::_set_global_position(const Point2& p_point) { set_global_position(p_point); }

void Control::set_global_position(const Point2& p_point, bool p_keep_offsets)
{
	ERR_MAIN_THREAD_GUARD;
	// (parent_global_transform * T(new_position) * internal_transform).origin ==
	// new_global_position (T(new_position) * internal_transform).origin ==
	// new_position_in_parent_space new_position == new_position_in_parent_space -
	// internal_transform.origin
	Point2 position_in_parent_space =
		data.parent_canvas_item
			? data.parent_canvas_item->get_global_transform().affine_inverse().xform(p_point)
			: p_point;
	set_position(position_in_parent_space - _get_internal_transform().get_origin(), p_keep_offsets);
}

Point2 Control::get_global_position() const
{
	ERR_READ_THREAD_GUARD_V(Point2());
	return get_global_transform().get_origin();
}

Point2 Control::get_screen_position() const
{
	ERR_READ_THREAD_GUARD_V(Point2());
	ERR_FAIL_COND_V(!is_inside_tree(), Point2());
	return get_screen_transform().get_origin();
}

void Control::_set_size(const Size2& p_size)
{
#ifdef DEBUG_ENABLED
	if (data.size_warning && (data.anchor[SIDE_LEFT] != data.anchor[SIDE_RIGHT] ||
								 data.anchor[SIDE_TOP] != data.anchor[SIDE_BOTTOM])) {
		WARN_PRINT(
			"Nodes with non-equal opposite anchors will have their size overridden after _ready(). "
			"\nIf you want to set size, change the anchors or consider using set_deferred().");
	}
#endif // DEBUG_ENABLED
	set_size(p_size);
}

void Control::set_size(const Size2& p_size, bool p_keep_offsets)
{
	ERR_MAIN_THREAD_GUARD;
	ERR_FAIL_COND(!std::isfinite(p_size.x) || !std::isfinite(p_size.y));
	Size2 new_size = p_size;
	Size2 min = get_combined_minimum_size();
	if (new_size.x < min.x) {
		new_size.x = min.x;
	}
	if (new_size.y < min.y) {
		new_size.y = min.y;
	}

	Size2 max = get_combined_maximum_size();
	if (max.x >= 0 && new_size.x > max.x) {
		new_size.x = max.x;
	}
	if (max.y >= 0 && new_size.y > max.y) {
		new_size.y = max.y;
	}

#ifdef TOOLS_ENABLED
	// Can't compute anchors, set size directly and return immediately.
	if (saving && !is_inside_tree()) {
		data.size_cache = new_size;
		return;
	}
#endif // TOOLS_ENABLED

	data.size_cache = new_size;
	data.expanded_by_desired_size = false;

	_compute_layout_rect(Rect2(data.pos_cache, new_size), p_keep_offsets);
	_size_changed();
}

Size2 Control::get_size() const
{
	ERR_READ_THREAD_GUARD_V(Size2());
	return data.size_cache;
}

void Control::reset_size()
{
	ERR_MAIN_THREAD_GUARD;
	set_size(Size2());
}

void Control::set_rect(const Rect2& p_rect)
{
	ERR_MAIN_THREAD_GUARD;
	for (int i = 0; i < 4; i++) {
		data.anchor[i] = ANCHOR_BEGIN;
	}

	_compute_layout_rect(p_rect);
	if (is_inside_tree()) {
		_size_changed();
	}
}

Rect2 Control::get_rect() const
{
	ERR_READ_THREAD_GUARD_V(Rect2());
	Transform2D xform = get_transform();
	return Rect2(xform.get_origin(), xform.get_scale() * get_size());
}

Rect2 Control::get_global_rect() const
{
	ERR_READ_THREAD_GUARD_V(Rect2());
	Transform2D xform = get_global_transform();
	return Rect2(xform.get_origin(), xform.get_scale() * get_size());
}

Rect2 Control::get_screen_rect() const
{
	ERR_READ_THREAD_GUARD_V(Rect2());
	ERR_FAIL_COND_V(!is_inside_tree(), Rect2());

	Transform2D xform = get_screen_transform();
	return Rect2(xform.get_origin(), xform.get_scale() * get_size());
}

Rect2 Control::get_anchorable_rect() const
{
	ERR_READ_THREAD_GUARD_V(Rect2());
	return Rect2(Point2(), get_size());
}

Vector2 Control::get_scale() const
{
	ERR_READ_THREAD_GUARD_V(Vector2());
	return data.scale;
}

void Control::set_rotation_degrees(real_t p_degrees)
{
	ERR_MAIN_THREAD_GUARD;
	set_rotation(Math::deg_to_rad(p_degrees));
}

real_t Control::get_rotation() const
{
	ERR_READ_THREAD_GUARD_V(0);
	return data.rotation;
}

real_t Control::get_rotation_degrees() const
{
	ERR_READ_THREAD_GUARD_V(0);
	return Math::rad_to_deg(get_rotation());
}

Vector2 Control::get_pivot_offset_ratio() const
{
	ERR_READ_THREAD_GUARD_V(Vector2());
	return data.pivot_offset_ratio;
}

Vector2 Control::get_pivot_offset() const
{
	ERR_READ_THREAD_GUARD_V(Vector2());
	return data.pivot_offset;
}

Vector2 Control::get_combined_pivot_offset() const
{
	ERR_READ_THREAD_GUARD_V(Vector2());
	return data.pivot_offset + data.pivot_offset_ratio * get_size();
}

void Control::set_propagate_maximum_size(bool p_propagate)
{
	ERR_MAIN_THREAD_GUARD;
	if (data.propagate_maximum_size == p_propagate) {
		return;
	}
	data.propagate_maximum_size = p_propagate;
	update_maximum_size();
}

bool Control::is_propagating_maximum_size()
{
	ERR_READ_THREAD_GUARD_V(false);
	return data.propagate_maximum_size;
}

void Control::set_block_maximum_size_adjust(bool p_block)
{
	ERR_MAIN_THREAD_GUARD;
	data.block_maximum_size_adjust = p_block;
}

Size2 Control::get_custom_maximum_size() const
{
	ERR_READ_THREAD_GUARD_V(Size2());
	return data.custom_maximum_size;
}

Size2 Control::get_maximum_size() const
{
	ERR_READ_THREAD_GUARD_V(Size2());
	Vector2 ms = Vector2(-1, -1);
	return ms;
}

void Control::_update_maximum_size_cache() const
{
	Size2 maxsize = get_maximum_size();
	if (data.custom_maximum_size.x >= 0) {
		if (maxsize.x >= 0) {
			maxsize.x = MIN(maxsize.x, data.custom_maximum_size.x);
		}
		else {
			maxsize.x = data.custom_maximum_size.x;
		}
	}
	if (data.custom_maximum_size.y >= 0) {
		if (maxsize.y >= 0) {
			maxsize.y = MIN(maxsize.y, data.custom_maximum_size.y);
		}
		else {
			maxsize.y = data.custom_maximum_size.y;
		}
	}

	if (data.parent_maximum_size_cache.x >= 0) {
		if (maxsize.x >= 0) {
			maxsize.x = MIN(maxsize.x, data.parent_maximum_size_cache.x);
		}
		else {
			maxsize.x = data.parent_maximum_size_cache.x;
		}
	}
	if (data.parent_maximum_size_cache.y >= 0) {
		if (maxsize.y >= 0) {
			maxsize.y = MIN(maxsize.y, data.parent_maximum_size_cache.y);
		}
		else {
			maxsize.y = data.parent_maximum_size_cache.y;
		}
	}

	data.maximum_size_cache = maxsize;
	data.maximum_size_valid = true;
}

Size2 Control::get_combined_maximum_size() const
{
	ERR_READ_THREAD_GUARD_V(Size2());
	if (!data.maximum_size_valid) {
		_update_maximum_size_cache();
	}
	return data.maximum_size_cache;
}

Size2 Control::get_inner_combined_maximum_size() const { return get_combined_maximum_size(); }

void Control::set_parent_maximum_size_cache(const Size2& p_parent_max)
{
	const Size2 normalized = p_parent_max.maxf(-1.0f);
	if (data.parent_maximum_size_cache == normalized) {
		return;
	}
	data.parent_maximum_size_cache = normalized;
	update_maximum_size();
}

void Control::set_block_minimum_size_adjust(bool p_block)
{
	ERR_MAIN_THREAD_GUARD;
	data.block_minimum_size_adjust = p_block;
}

Size2 Control::get_minimum_size() const
{
	ERR_READ_THREAD_GUARD_V(Size2());
	Vector2 ms;
	return ms;
}

void Control::set_custom_minimum_size(const Size2& p_custom) {}

Size2 Control::get_custom_minimum_size() const
{
	ERR_READ_THREAD_GUARD_V(Size2());
	return data.custom_minimum_size;
}

void Control::_update_desired_size_cache() const
{
	Size2 desired_size = get_desired_size();

	data.desired_size_cache = desired_size;
	data.desired_size_valid = true;
}

Size2 Control::get_bound_desired_size() const
{
	ERR_READ_THREAD_GUARD_V(Size2());
	if (!data.desired_size_valid) {
		_update_desired_size_cache();
	}
	Size2 desired_size = data.desired_size_cache;
	desired_size = desired_size.max(get_combined_minimum_size());
	Size2 max_size = get_combined_maximum_size();
	if (max_size.x >= 0) {
		desired_size.x = MIN(desired_size.x, max_size.x);
	}
	if (max_size.y >= 0) {
		desired_size.y = MIN(desired_size.y, max_size.y);
	}
	return desired_size;
}

Size2 Control::get_desired_size() const { return Size2(); }

void Control::grow_to_desired_size()
{
	ERR_MAIN_THREAD_GUARD;
	if (!is_inside_tree()) {
		return;
	}

	Size2 desired_size = get_bound_desired_size();
	if (desired_size <= get_combined_minimum_size()) {
		return;
	}

	if (data.expanded_by_desired_size) {
		set_size(desired_size);
		data.expanded_by_desired_size = true;
	}
	else if (desired_size.x > get_size().x || desired_size.y > get_size().y) {
		set_size(desired_size);
		data.expanded_by_desired_size = true;
	}
}

bool Control::is_expanded_by_desired_size() const
{
	ERR_READ_THREAD_GUARD_V(false);
	return data.expanded_by_desired_size;
}

bool Control::is_layout_pending() const
{
	ERR_MAIN_THREAD_GUARD_V(false);
	return data.layout_pending;
}

bool Control::is_layout_pending_in_tree() const
{
	ERR_MAIN_THREAD_GUARD_V(false);
	const Control* current_node = this;
	while (current_node != nullptr) {
		if (current_node->is_layout_pending()) {
			return true;
		}
		current_node = current_node->get_parent_control();
	}
	return false;
}

void Control::layout_pending_start()
{
	ERR_MAIN_THREAD_GUARD;
	data.layout_pending = true;
}

Control* Control::get_layout_pending_control_in_tree() const
{
	Control* current_node = const_cast<Control*>(this);
	while (current_node != nullptr) {
		if (current_node->is_layout_pending()) {
			return current_node;
		}
		current_node = current_node->get_parent_control();
	}
	return nullptr;
}

void Control::_update_minimum_size_cache() const
{
	Size2 minsize = get_minimum_size();
	minsize = minsize.max(data.custom_minimum_size);

	data.minimum_size_cache = minsize;
	data.minimum_size_valid = true;

	// Keep the desired size cache in sync so it will update if needed when the minimum size
	// changes. This is needed for get_bound_desired_size to work correctly.
	data.desired_size_valid = false;
}

Size2 Control::get_combined_minimum_size() const
{
	ERR_READ_THREAD_GUARD_V(Size2());
	if (!data.minimum_size_valid) {
		_update_minimum_size_cache();
	}
	return data.minimum_size_cache;
}

Size2 Control::get_bound_minimum_size() const
{
	ERR_READ_THREAD_GUARD_V(Size2());
	Size2 min_size = get_combined_minimum_size();
	Size2 max_size = get_combined_maximum_size();

	if (max_size.x >= 0 && min_size.x > max_size.x) {
		min_size.x = max_size.x;
	}
	if (max_size.y >= 0 && min_size.y > max_size.y) {
		min_size.y = max_size.y;
	}

	return min_size;
}

void Control::_clear_size_warning() { data.size_warning = false; }

void Control::set_h_size_flags(uint32_t p_flags) {}

uint32_t Control::get_h_size_flags() const
{
	ERR_READ_THREAD_GUARD_V(SIZE_EXPAND_FILL);
	return data.h_size_flags;
}

void Control::set_v_size_flags(uint32_t p_flags) {}

uint32_t Control::get_v_size_flags() const
{
	ERR_READ_THREAD_GUARD_V(SIZE_EXPAND_FILL);
	return data.v_size_flags;
}

real_t Control::get_stretch_ratio() const
{
	ERR_READ_THREAD_GUARD_V(0);
	return data.expand;
}

bool Control::is_offset_transform_enabled() const { return false; }

Vector2 Control::get_offset_transform_position() const { return Vector2(); }

Vector2 Control::get_offset_transform_position_ratio() const { return Vector2(); }

Vector2 Control::get_offset_transform_scale() const { return Vector2(1, 1); }

real_t Control::get_offset_transform_rotation() const { return 0.0; }

Vector2 Control::get_offset_transform_pivot() const { return Vector2(); }

Vector2 Control::get_offset_transform_pivot_ratio() const { return Vector2(0.5, 0.5); }

bool Control::is_offset_transform_visual_only() const { return true; }

Transform2D Control::get_offset_transform() const { return Transform2D(); }

void Control::accept_event()
{
	ERR_MAIN_THREAD_GUARD;
	if (is_inside_tree()) {
		get_viewport()->_gui_accept_event();
	}
}

bool Control::has_point(const Point2& p_point) const
{
	ERR_READ_THREAD_GUARD_V(false);
	return Rect2(Point2(), get_size()).has_point(p_point);
}

void Control::set_mouse_filter(MouseFilter p_filter) {}

Control::MouseFilter Control::get_mouse_filter() const
{
	ERR_READ_THREAD_GUARD_V(MOUSE_FILTER_IGNORE);
	return data.mouse_filter;
}

Control::MouseFilter Control::get_mouse_filter_with_override() const
{
	ERR_READ_THREAD_GUARD_V(MOUSE_FILTER_IGNORE);
	if (!_is_mouse_filter_enabled()) {
		return MOUSE_FILTER_IGNORE;
	}
	return data.mouse_filter;
}

void Control::set_mouse_behavior_recursive(MouseBehaviorRecursive p_mouse_behavior_recursive)
{
	ERR_MAIN_THREAD_GUARD;
	ERR_FAIL_INDEX(p_mouse_behavior_recursive, 3);
	if (data.mouse_behavior_recursive == p_mouse_behavior_recursive) {
		return;
	}
	data.mouse_behavior_recursive = p_mouse_behavior_recursive;
	_update_mouse_behavior_recursive();
}

Control::MouseBehaviorRecursive Control::get_mouse_behavior_recursive() const
{
	ERR_READ_THREAD_GUARD_V(MOUSE_BEHAVIOR_INHERITED);
	return data.mouse_behavior_recursive;
}

bool Control::_is_mouse_filter_enabled() const
{
	ERR_READ_THREAD_GUARD_V(false);
	if (data.mouse_behavior_recursive == MOUSE_BEHAVIOR_INHERITED) {
		if (data.parent_control) {
			return data.parent_mouse_behavior_recursive_enabled;
		}
		return true;
	}
	return data.mouse_behavior_recursive == MOUSE_BEHAVIOR_ENABLED;
}

void Control::_update_mouse_behavior_recursive()
{
	if (data.mouse_behavior_recursive == MOUSE_BEHAVIOR_INHERITED) {
		if (data.parent_control) {
			_propagate_mouse_behavior_recursive_recursively(
				data.parent_control->_is_mouse_filter_enabled(), false);
		}
		else {
			_propagate_mouse_behavior_recursive_recursively(true, false);
		}
	}
	else {
		_propagate_mouse_behavior_recursive_recursively(
			data.mouse_behavior_recursive == MOUSE_BEHAVIOR_ENABLED, false);
	}
	if (get_viewport()) {
		get_viewport()->_gui_update_mouse_over();
	}
}

void Control::set_force_pass_scroll_events(bool p_force_pass_scroll_events)
{
	ERR_MAIN_THREAD_GUARD;
	data.force_pass_scroll_events = p_force_pass_scroll_events;
}

bool Control::is_force_pass_scroll_events() const
{
	ERR_READ_THREAD_GUARD_V(false);
	return data.force_pass_scroll_events;
}

void Control::warp_mouse(const Point2& p_position)
{
	ERR_MAIN_THREAD_GUARD;
	ERR_FAIL_COND(!is_inside_tree());
	get_viewport()->warp_mouse(get_global_transform_with_canvas().xform(p_position));
}

void Control::accessibility_drop()
{
	ERR_MAIN_THREAD_GUARD;
	ERR_FAIL_COND(!is_inside_tree());
	ERR_FAIL_COND(!get_viewport()->gui_is_dragging());

	get_viewport()->gui_perform_drop_at(Vector2(Math::INF, Math::INF), this);

	queue_accessibility_update();
}

String Control::get_accessibility_container_name(const Node* p_node) const
{
	String ret;
	if (data.parent_control) {
		ret = data.parent_control->get_accessibility_container_name(this);
	}
	return ret;
}

void Control::set_accessibility_description(const String& p_description)
{
	ERR_THREAD_GUARD
	if (data.accessibility_description != p_description) {
		data.accessibility_description = p_description;
		queue_accessibility_update();
	}
}

void Control::set_accessibility_live(AccessibilityServerEnums::AccessibilityLiveMode p_mode)
{
	ERR_THREAD_GUARD
	if (data.accessibility_live != p_mode) {
		data.accessibility_live = p_mode;
		queue_accessibility_update();
	}
}

AccessibilityServerEnums::AccessibilityLiveMode Control::get_accessibility_live() const
{
	return data.accessibility_live;
}

void Control::set_drag_preview(Control* p_control)
{
	ERR_MAIN_THREAD_GUARD;
	ERR_FAIL_COND(!is_inside_tree());
	ERR_FAIL_COND(!get_viewport()->gui_is_dragging());
	get_viewport()->_gui_set_drag_preview(this, p_control);
}

bool Control::is_drag_successful() const
{
	ERR_READ_THREAD_GUARD_V(false);
	return is_inside_tree() && get_viewport()->gui_is_drag_successful();
}

void Control::set_focus_mode(FocusMode p_focus_mode)
{
	ERR_MAIN_THREAD_GUARD;
	ERR_FAIL_INDEX((int)p_focus_mode, 4);

	if (is_inside_tree() && p_focus_mode == FOCUS_NONE && data.focus_mode != FOCUS_NONE &&
		has_focus()) {
		release_focus();
	}

	if (data.focus_mode == p_focus_mode) {
		return;
	}
	data.focus_mode = p_focus_mode;
	queue_accessibility_update();
}

Control::FocusMode Control::get_focus_mode() const
{
	ERR_READ_THREAD_GUARD_V(FOCUS_NONE);
	return data.focus_mode;
}

Control::FocusMode Control::get_focus_mode_with_override() const
{
	ERR_READ_THREAD_GUARD_V(FOCUS_NONE);
	if (!_is_focus_mode_enabled()) {
		return FOCUS_NONE;
	}
	return data.focus_mode;
}

void Control::set_focus_behavior_recursive(FocusBehaviorRecursive p_focus_behavior_recursive)
{
	ERR_MAIN_THREAD_GUARD;
	ERR_FAIL_INDEX((int)p_focus_behavior_recursive, 3);
	if (data.focus_behavior_recursive == p_focus_behavior_recursive) {
		return;
	}
	data.focus_behavior_recursive = p_focus_behavior_recursive;
	_update_focus_behavior_recursive();
	queue_accessibility_update();
}

Control::FocusBehaviorRecursive Control::get_focus_behavior_recursive() const
{
	ERR_READ_THREAD_GUARD_V(FOCUS_BEHAVIOR_INHERITED);
	return data.focus_behavior_recursive;
}

void Control::add_child_notify(Node* p_child) {}

void Control::remove_child_notify(Node* p_child) {}

bool Control::_is_focusable() const
{
	bool ac_enabled = is_inside_tree() && SceneTree::is_accessibility_enabled();
	return (is_visible_in_tree() &&
			((get_focus_mode_with_override() == FOCUS_ALL) ||
				(get_focus_mode_with_override() == FOCUS_CLICK) ||
				(ac_enabled && get_focus_mode_with_override() == FOCUS_ACCESSIBILITY)));
}

bool Control::_is_focus_mode_enabled() const
{
	if (data.focus_behavior_recursive == FOCUS_BEHAVIOR_INHERITED) {
		if (data.parent_control) {
			return data.parent_focus_behavior_recursive_enabled;
		}
		return true;
	}
	return data.focus_behavior_recursive == FOCUS_BEHAVIOR_ENABLED;
}

void Control::_update_focus_behavior_recursive()
{
	if (data.focus_behavior_recursive == FOCUS_BEHAVIOR_INHERITED) {
		Control* parent = get_parent_control();
		if (parent) {
			_propagate_focus_behavior_recursive_recursively(
				parent->_is_focus_mode_enabled(), false);
		}
		else {
			_propagate_focus_behavior_recursive_recursively(true, false);
		}
	}
	else {
		_propagate_focus_behavior_recursive_recursively(
			data.focus_behavior_recursive == FOCUS_BEHAVIOR_ENABLED, false);
	}
}

bool Control::has_focus(bool p_ignore_hidden_focus) const
{
	ERR_READ_THREAD_GUARD_V(false);
	return is_inside_tree() && get_viewport()->_gui_control_has_focus(this, p_ignore_hidden_focus);
}

void Control::grab_focus(bool p_hide_focus)
{
	ERR_MAIN_THREAD_GUARD;
	ERR_FAIL_COND(!is_inside_tree());

	if (get_focus_mode_with_override() == FOCUS_ACCESSIBILITY) {
		if (!SceneTree::is_accessibility_enabled()) {
			WARN_PRINT(
				"This control can grab focus only when screen reader is active. Use "
				"set_focus_mode() and set_focus_behavior_recursive() to allow a control to get "
				"focus. Use get_tree().is_accessibility_enabled() to check screen-reader state.");
			return;
		}
	}

	if (get_focus_mode_with_override() == FOCUS_NONE) {
		WARN_PRINT("This control can't grab focus. Use set_focus_mode() and "
				   "set_focus_behavior_recursive() to allow a control to get focus.");
		return;
	}

	get_viewport()->_gui_control_grab_focus(this, p_hide_focus);
}

void Control::grab_click_focus()
{
	ERR_MAIN_THREAD_GUARD;
	ERR_FAIL_COND(!is_inside_tree());

	get_viewport()->_gui_grab_click_focus(this);
}

void Control::release_focus()
{
	ERR_MAIN_THREAD_GUARD;
	ERR_FAIL_COND(!is_inside_tree());

	if (!has_focus()) {
		return;
	}

	get_viewport()->gui_release_focus();
}

void Control::set_focus_neighbor(Side p_side, const NodePath& p_neighbor)
{
	ERR_MAIN_THREAD_GUARD;
	ERR_FAIL_INDEX((int)p_side, 4);
	data.focus_neighbor[p_side] = p_neighbor;
}

NodePath Control::get_focus_neighbor(Side p_side) const
{
	ERR_READ_THREAD_GUARD_V(NodePath());
	ERR_FAIL_INDEX_V((int)p_side, 4, NodePath());
	return data.focus_neighbor[p_side];
}

void Control::set_focus_next(const NodePath& p_next)
{
	ERR_MAIN_THREAD_GUARD;
	data.focus_next = p_next;
}

NodePath Control::get_focus_next() const
{
	ERR_READ_THREAD_GUARD_V(NodePath());
	return data.focus_next;
}

void Control::set_focus_previous(const NodePath& p_prev)
{
	ERR_MAIN_THREAD_GUARD;
	data.focus_prev = p_prev;
}

NodePath Control::get_focus_previous() const
{
	ERR_READ_THREAD_GUARD_V(NodePath());
	return data.focus_prev;
}

Control* Control::find_valid_focus_neighbor(Side p_side) const
{
	return const_cast<Control*>(this)->_get_focus_neighbor(p_side);
}

void Control::set_default_cursor_shape(CursorShape p_shape)
{
	ERR_MAIN_THREAD_GUARD;
	ERR_FAIL_INDEX(int(p_shape), DisplayServerEnums::CURSOR_MAX);

	if (data.default_cursor == p_shape) {
		return;
	}
	data.default_cursor = p_shape;

	if (!is_inside_tree()) {
		return;
	}
	if (!get_global_rect().has_point(get_global_mouse_position())) {
		return;
	}

	// Display the new cursor shape instantly.
	get_viewport()->update_mouse_cursor_state();
}

Control::CursorShape Control::get_default_cursor_shape() const
{
	ERR_READ_THREAD_GUARD_V(CURSOR_ARROW);
	return data.default_cursor;
}

Control::CursorShape Control::get_cursor_shape(const Point2& p_pos) const
{
	ERR_READ_THREAD_GUARD_V(CURSOR_ARROW);
	return data.default_cursor;
}

bool Control::is_visibility_clip_disabled() const
{
	ERR_READ_THREAD_GUARD_V(false);
	return data.disable_visibility_clip;
}

bool Control::is_clipping_contents()
{
	ERR_READ_THREAD_GUARD_V(false);
	return data.clip_contents;
}

void Control::_theme_changed()
{
	if (is_inside_tree()) {
		data.theme_owner->propagate_theme_changed(this, this, true, false);
	}
}

void Control::_invalidate_theme_cache()
{
	data.theme_icon_cache.clear();
	data.theme_style_cache.clear();
	data.theme_font_cache.clear();
	data.theme_font_size_cache.clear();
	data.theme_color_cache.clear();
	data.theme_constant_cache.clear();
}

void Control::_update_theme_item_cache()
{
	ThemeDB::update_class_instance_items(this);
}

void Control::set_theme_owner_node(Node* p_node)
{
	ERR_MAIN_THREAD_GUARD;
	data.theme_owner->set_owner_node(p_node);
}

Node* Control::get_theme_owner_node() const
{
	ERR_READ_THREAD_GUARD_V(nullptr);
	return data.theme_owner->get_owner_node();
}

bool Control::has_theme_owner_node() const
{
	ERR_READ_THREAD_GUARD_V(false);
	return data.theme_owner->has_owner_node();
}

void Control::set_theme_context(ThemeContext* p_context, bool p_propagate)
{
	ERR_MAIN_THREAD_GUARD;
	data.theme_owner->set_owner_context(p_context, p_propagate);
}

Ref<Theme> Control::get_theme() const
{
	ERR_READ_THREAD_GUARD_V(Ref<Theme>());
	return data.theme;
}

void Control::set_theme_type_variation(const String& p_theme_type) {}

String Control::get_theme_type_variation() const
{
	ERR_READ_THREAD_GUARD_V(String());
	return data.theme_type_variation;
}

#ifdef TOOLS_ENABLED
Ref<Texture2D> Control::get_editor_theme_icon(const String& p_name) const
{
	return get_theme_icon(p_name, SNAME("EditorIcons"));
}
#endif // TOOLS_ENABLED

void Control::add_theme_style_override(const String& p_name, StyleBox* rp_style) {}

void Control::add_theme_font_override(const String& p_name, Font* rp_font) {}

void Control::add_theme_font_size_override(const String& p_name, int p_font_size)
{
	ERR_MAIN_THREAD_GUARD;
	data.theme_font_size_override[p_name] = p_font_size;
	_notify_theme_override_changed();
}

void Control::add_theme_color_override(const String& p_name, const Color& p_color)
{
	ERR_MAIN_THREAD_GUARD;
	data.theme_color_override[p_name] = p_color;
	_notify_theme_override_changed();
}

Color Control::get_theme_color(const String& p_name, const String& p_theme_type) const
{
	return Color();
}

void Control::add_theme_constant_override(const String& p_name, int p_constant)
{
	ERR_MAIN_THREAD_GUARD;
	data.theme_constant_override[p_name] = p_constant;
	_notify_theme_override_changed();
}

void Control::remove_theme_font_size_override(const String& p_name)
{
	ERR_MAIN_THREAD_GUARD;
	data.theme_font_size_override.erase(p_name);
	_notify_theme_override_changed();
}

int Control::get_theme_font_size(const String& p_name, const String& p_theme_type) const
{
	return 0;
}

Ref<StyleBox> Control::get_theme_stylebox(
	const String& p_name, const String& p_theme_type) const
{
	Ref<StyleBox> sb = memnew(StyleBox);
	return sb;
}

Ref<Font> Control::get_theme_font(const String& p_name, const String& p_theme_type) const
{
	Ref<Font> font = memnew(Font);
	return font;
}

void Control::remove_theme_color_override(const String& p_name)
{
	ERR_MAIN_THREAD_GUARD;
	data.theme_color_override.erase(p_name);
	_notify_theme_override_changed();
}

int Control::get_theme_constant(const String& p_name, const String& p_theme_type) const
{
	return 0;
}

void Control::remove_theme_constant_override(const String& p_name)
{
	ERR_MAIN_THREAD_GUARD;
	data.theme_constant_override.erase(p_name);
	_notify_theme_override_changed();
}

bool Control::has_theme_icon_override(const String& p_name) const
{
	ERR_READ_THREAD_GUARD_V(false);
	const Ref<Texture2D>* tex = data.theme_icon_override.getptr(p_name);
	return tex != nullptr;
}

bool Control::has_theme_stylebox_override(const String& p_name) const
{
	ERR_READ_THREAD_GUARD_V(false);
	const Ref<StyleBox>* style = data.theme_style_override.getptr(p_name);
	return style != nullptr;
}

bool Control::has_theme_font_override(const String& p_name) const
{
	ERR_READ_THREAD_GUARD_V(false);
	const Ref<Font>* font = data.theme_font_override.getptr(p_name);
	return font != nullptr;
}

bool Control::has_theme_font_size_override(const String& p_name) const
{
	ERR_READ_THREAD_GUARD_V(false);
	const int* font_size = data.theme_font_size_override.getptr(p_name);
	return font_size != nullptr;
}

bool Control::has_theme_color_override(const String& p_name) const
{
	ERR_READ_THREAD_GUARD_V(false);
	const Color* color = data.theme_color_override.getptr(p_name);
	return color != nullptr;
}

bool Control::has_theme_constant_override(const String& p_name) const
{
	ERR_READ_THREAD_GUARD_V(false);
	const int* constant = data.theme_constant_override.getptr(p_name);
	return constant != nullptr;
}

bool Control::has_theme_stylebox(const String& p_name, const String& p_theme_type) const
{
	return true;
}

float Control::get_theme_default_base_scale() const
{
	ERR_READ_THREAD_GUARD_V(0);
	return data.theme_owner->get_theme_default_base_scale();
}

Ref<Font> Control::get_theme_default_font() const
{
	ERR_READ_THREAD_GUARD_V(Ref<Font>());
	return data.theme_owner->get_theme_default_font();
}

int Control::get_theme_default_font_size() const
{
	ERR_READ_THREAD_GUARD_V(0);
	return data.theme_owner->get_theme_default_font_size();
}

void Control::begin_bulk_theme_override()
{
	ERR_MAIN_THREAD_GUARD;
	data.bulk_theme_override = true;
}

void Control::end_bulk_theme_override()
{
	ERR_MAIN_THREAD_GUARD;
	ERR_FAIL_COND(!data.bulk_theme_override);

	data.bulk_theme_override = false;
	_notify_theme_override_changed();
}

void Control::set_layout_direction(Control::LayoutDirection p_direction)
{
	ERR_MAIN_THREAD_GUARD;
	if (data.layout_dir == p_direction) {
		return;
	}
	ERR_FAIL_INDEX(p_direction, LAYOUT_DIRECTION_MAX);

	data.layout_dir = p_direction;

	propagate_notification(NOTIFICATION_LAYOUT_DIRECTION_CHANGED);
}

bool Control::is_layout_rtl() const { return false; }

void Control::get_argument_options(
	const String& p_function, int p_idx, List<String>* r_options) const
{
}

Control* Control::make_custom_tooltip(const String& p_text) const
{
	Control* c = memnew(Control);
	return c;
}

Control::LayoutDirection Control::get_layout_direction() const
{
	ERR_READ_THREAD_GUARD_V(LAYOUT_DIRECTION_INHERITED);
	return data.layout_dir;
}

bool Control::is_localizing_numeral_system() const
{
	ERR_READ_THREAD_GUARD_V(false);
	return data.localize_numeral_system;
}

#ifndef DISABLE_DEPRECATED
void Control::set_auto_translate(bool p_enable)
{
	ERR_MAIN_THREAD_GUARD;
	set_auto_translate_mode(p_enable ? AUTO_TRANSLATE_MODE_ALWAYS : AUTO_TRANSLATE_MODE_DISABLED);
}

bool Control::is_auto_translating() const
{
	ERR_READ_THREAD_GUARD_V(false);
	return can_auto_translate();
}
#endif // DISABLE_DEPRECATED

void Control::set_tooltip_auto_translate_mode(AutoTranslateMode p_mode)
{
	ERR_MAIN_THREAD_GUARD;
	data.tooltip_auto_translate_mode = p_mode;
}

Node::AutoTranslateMode Control::get_tooltip_auto_translate_mode() const
{
	ERR_READ_THREAD_GUARD_V(AUTO_TRANSLATE_MODE_INHERIT);
	return data.tooltip_auto_translate_mode;
}

Node::AutoTranslateMode Control::get_tooltip_auto_translate_mode_at(const Vector2& p_at) const
{
	ERR_READ_THREAD_GUARD_V(AUTO_TRANSLATE_MODE_INHERIT);
	return get_tooltip_auto_translate_mode();
}

String Control::get_tooltip_text() const
{
	ERR_READ_THREAD_GUARD_V(String());
	return data.tooltip;
}

void Control::set_translation_context(const String& p_context)
{
	ERR_MAIN_THREAD_GUARD;
	data.translation_context = p_context;
}

String Control::get_translation_context() const
{
	ERR_READ_THREAD_GUARD_V(String());
	return data.translation_context;
}

String Control::_get_translation_context_with_override(const String& p_context) const
{
	if (p_context.is_empty()) {
		return data.translation_context;
	}
	return p_context;
}

String Control::accessibility_get_contextual_info() const
{
	ERR_READ_THREAD_GUARD_V(String());
	String ret;
	return ret;
}

void Control::_size_changed() {}

void Control::_notify_theme_override_changed() {}

Ref<Texture2D> Control::get_theme_icon(
	const String& p_name, const String& p_theme_type) const
{
	Ref<Texture2D> t = memnew(Texture2D);
	return t;
}

void Control::set_stretch_ratio(real_t p_ratio) {}

bool Control::has_theme_icon(String const&, String const&) const {}

void Control::add_theme_icon_override(String const&, Texture2D*) {}

void Control::set_shortcut_context(Node const*) {}

void Control::_propagate_mouse_behavior_recursive_recursively(bool, bool) {}

void Control::_propagate_focus_behavior_recursive_recursively(bool, bool) {}

String Control::get_accessibility_name() const { return String(); }

void Control::update_maximum_size() {}

void Control::set_rotation(float) {}

void Control::set_clip_contents(bool) {}

void Control::remove_theme_style_override(String const&) {}

void Control::_notification(int) {}

void Control::set_theme(Ref<Theme> const&) {}

void Control::set_scale(Vector2 const&) {}

void Control::set_pivot_offset(Vector2 const&) {}

void Control::set_pivot_offset_ratio(Vector2 const&) {}

void Control::set_offset_transform_visual_only(bool) {}

void Control::set_offset_transform_scale(Vector2 const&) {}

void Control::set_offset_transform_pivot_ratio(Vector2 const&) {}

void Control::set_offset_transform_enabled(bool) {}

bool Control::has_theme_color(String const&, String const&) const { return false; }

PackedStringArray Control::get_accessibility_configuration_warnings() const
{
	return PackedStringArray();
}

Control::LayoutMode Control::_get_layout_mode() const
{
	if (data.stored_layout_mode != LAYOUT_MODE_UNCONTROLLED) {
		return data.stored_layout_mode;
	}
	if (!is_inside_tree()) {
		return LAYOUT_MODE_POSITION;
	}
	if (data.anchor[SIDE_LEFT] != 0.0 || data.anchor[SIDE_TOP] != 0.0 ||
		data.anchor[SIDE_RIGHT] != 0.0 || data.anchor[SIDE_BOTTOM] != 0.0) {
		return LAYOUT_MODE_ANCHORS;
	}
	return LAYOUT_MODE_POSITION;
}

Control* Control::_get_focus_neighbor(Side, int) { return nullptr; }

void Control::update_minimum_size()
{
	data.minimum_size_valid = false;
}

void Control::set_layout_type(LayoutType p_type)
{
	if (layout_type == p_type) {
		return;
	}
	layout_type = p_type;
	if (p_type != LAYOUT_NONE) {
		set_mouse_filter(MOUSE_FILTER_PASS);
	}
	queue_sort();
	update_minimum_size();
}

void Control::queue_sort()
{
	if (!is_inside_tree() || layout_pending_sort) {
		return;
	}
	layout_pending_sort = true;
}

void Control::fit_child_in_rect(Control* p_child, const Rect2& p_rect)
{
	ERR_FAIL_NULL(p_child);
	ERR_FAIL_COND(p_child->get_parent() != this);
	p_child->set_rect(p_rect);
}

Control* Control::as_sortable_control(
	Node* p_node, SortableVisibilityMode p_visibility_mode) const
{
	Control* c = node_as_control(p_node);
	if (!c || c->is_set_as_top_level()) {
		return nullptr;
	}
	if (p_visibility_mode == SORTABLE_VISIBILITY_VISIBLE && !c->is_visible()) {
		return nullptr;
	}
	if (p_visibility_mode == SORTABLE_VISIBILITY_VISIBLE_IN_TREE &&
		!c->is_visible_in_tree()) {
		return nullptr;
	}
	return c;
}

Control* Control::add_spacer(bool p_begin)
{
	Control* c = memnew(Control);
	c->set_mouse_filter(MOUSE_FILTER_PASS);
	if (layout_orientation == VERTICAL) {
		c->set_v_size_flags(SIZE_EXPAND_FILL);
	}
	else {
		c->set_h_size_flags(SIZE_EXPAND_FILL);
	}
	add_child(c);
	if (p_begin) {
		move_child(c, 0);
	}
	return c;
}

Control* Control::create_box(Orientation p_orientation, AlignmentMode p_alignment)
{
	Control* c = memnew(Control);
	c->layout_type = LAYOUT_BOX;
	c->layout_orientation = p_orientation;
	c->layout_alignment = p_alignment;
	c->set_mouse_filter(MOUSE_FILTER_PASS);
	return c;
}

Control* Control::create_grid(int p_columns)
{
	Control* c = memnew(Control);
	c->layout_type = LAYOUT_GRID;
	c->layout_columns = MAX(1, p_columns);
	c->set_mouse_filter(MOUSE_FILTER_PASS);
	return c;
}

Control* Control::create_flow(Orientation p_orientation)
{
	Control* c = memnew(Control);
	c->layout_type = LAYOUT_FLOW;
	c->layout_orientation = p_orientation;
	c->set_mouse_filter(MOUSE_FILTER_PASS);
	return c;
}

Control* Control::create_margin(int p_left, int p_top, int p_right, int p_bottom)
{
	Control* c = memnew(Control);
	c->layout_type = LAYOUT_MARGIN;
	c->layout_margins[SIDE_LEFT] = p_left;
	c->layout_margins[SIDE_TOP] = p_top;
	c->layout_margins[SIDE_RIGHT] = p_right;
	c->layout_margins[SIDE_BOTTOM] = p_bottom;
	c->set_mouse_filter(MOUSE_FILTER_PASS);
	return c;
}

Vector<int> Control::get_allowed_size_flags_horizontal() const
{
	return {SIZE_FILL, SIZE_EXPAND, SIZE_SHRINK_BEGIN, SIZE_SHRINK_CENTER, SIZE_SHRINK_END};
}

Vector<int> Control::get_allowed_size_flags_vertical() const
{
	return {SIZE_FILL, SIZE_EXPAND, SIZE_SHRINK_BEGIN, SIZE_SHRINK_CENTER, SIZE_SHRINK_END};
}

#ifndef DISABLE_DEPRECATED

bool Control::_has_focus_bind_compat_110250() const { return has_focus(false); }

void Control::_grab_focus_bind_compat_110250() { return grab_focus(false); }

void Control::_bind_compatibility_methods() {}

#endif // DISABLE_DEPRECATED

#include "servers/display/display_server.hh"
#include "servers/display/display_server.hh"
#include "servers/display/display_server.hh"
#include "servers/display/display_server.hh"
#include "servers/display/display_server.hh"

// ---------------------------------------------------------------------------
// Button
// ---------------------------------------------------------------------------

Button::DrawMode Button::get_draw_mode() const
{
	if (disabled) {
		return DRAW_DISABLED;
	}

	if (in_shortcut_feedback) {
		return DRAW_HOVER_PRESSED;
	}

	if (!press_attempt && hovering) {
		if (button_pressed) {
			return DRAW_HOVER_PRESSED;
		}
		return DRAW_HOVER;
	}
	else {
		bool pressing;
		if (press_attempt) {
			pressing = (pressing_inside || keep_pressed_outside);
			if (button_pressed) {
				pressing = !pressing;
			}
		}
		else {
			pressing = button_pressed;
		}

		return pressing ? DRAW_PRESSED : DRAW_NORMAL;
	}
}

void Button::set_style(Style p_style)
{
	if (style == p_style) {
		return;
	}
	style = p_style;
	if (style == STYLE_CHECK_BOX || style == STYLE_CHECK_BUTTON) {
		set_toggle_mode(true);
	}
	else if (style == STYLE_LINK) {
		if (link_text_buf.is_null()) {
			link_text_buf.instantiate();
		}
		set_focus_mode(FOCUS_ACCESSIBILITY);
		set_default_cursor_shape(CURSOR_POINTING_HAND);
	}
	update_minimum_size();
	queue_redraw();
	queue_accessibility_update();
}

void Button::set_pressed(bool p_pressed)
{
	if (!toggle_mode) {
		return;
	}
	if (button_pressed == p_pressed) {
		return;
	}
	button_pressed = p_pressed;
	queue_redraw();
	queue_accessibility_update();
}

void Button::set_pressed_no_signal(bool p_pressed)
{
	if (button_pressed == p_pressed) {
		return;
	}
	button_pressed = p_pressed;
	queue_redraw();
}

void Button::set_toggle_mode(bool p_on)
{
	if (!p_on) {
		set_pressed(false);
	}
	toggle_mode = p_on;
	queue_accessibility_update();
	update_configuration_warnings();
}

void Button::set_disabled(bool p_disabled)
{
	if (disabled == p_disabled) {
		return;
	}
	disabled = p_disabled;
	if (p_disabled) {
		if (!toggle_mode) {
			button_pressed = false;
		}
		press_attempt = false;
		pressing_inside = false;
	}
	queue_redraw();
	queue_accessibility_update();
}

void Button::set_shortcut_in_tooltip(bool p_on)
{
	if (shortcut_in_tooltip != p_on) {
		shortcut_in_tooltip = p_on;
		queue_accessibility_update();
	}
}

void Button::set_shortcut(const Ref<Shortcut>& p_shortcut)
{
	if (shortcut != p_shortcut) {
		shortcut = p_shortcut;
		set_process_shortcut_input(shortcut.is_valid());
		queue_accessibility_update();
	}
}

void Button::set_button_group(const Ref<ButtonGroup>& p_group)
{
	if (button_group.is_valid()) {
		button_group->buttons.erase(this);
	}
	button_group = p_group;
	if (button_group.is_valid()) {
		button_group->buttons.insert(this);
	}
	queue_redraw();
	update_configuration_warnings();
}

void Button::pressed()
{
	if (style == STYLE_LINK && !uri.is_empty()) {
		OS::shell_open(uri);
	}
}

void Button::toggled(bool p_pressed) {}

void Button::set_uri(const String& p_uri)
{
	if (uri != p_uri) {
		uri = p_uri;
		queue_accessibility_update();
	}
}

void Button::set_swatch_color(const Color& p_color)
{
	swatch_color = p_color;
	queue_redraw();
	queue_accessibility_update();
}

bool Button::has_point(const Point2& p_point) const
{
	if (style == STYLE_TEXTURE && tex_click_mask.is_valid()) {
		Point2 point = p_point;
		Rect2 rect;
		Size2 mask_size = tex_click_mask->get_size();

		if (!tex_position_rect.has_area()) {
			rect.size = mask_size;
		}
		else if (tex_tile) {
			rect.size = mask_size;
			if (tex_position_rect.has_point(point)) {
				int cols = (int)Math::ceil(tex_position_rect.size.x / mask_size.x);
				int rows = (int)Math::ceil(tex_position_rect.size.y / mask_size.y);
				int col = (int)(point.x / mask_size.x) % cols;
				int row = (int)(point.y / mask_size.y) % rows;
				point.x -= mask_size.x * col;
				point.y -= mask_size.y * row;
			}
		}
		else {
			Point2 ofs = tex_position_rect.position;
			Size2 scale = mask_size / tex_position_rect.size;

			if (tex_stretch_mode == STRETCH_KEEP_ASPECT_COVERED) {
				float min = MIN(scale.x, scale.y);
				scale.x = min;
				scale.y = min;
				ofs -= tex_texture_region.position / min;
			}

			point -= ofs;
			point *= scale;

			rect.position = tex_texture_region.position.maxf(0);
			rect.size = mask_size.min(tex_texture_region.size);
		}

		if (!rect.has_point(point)) {
			return false;
		}

		Point2i p = point;
		return tex_click_mask->get_bitv(p);
	}

	ERR_READ_THREAD_GUARD_V(false);
	Rect2 rect = Rect2(Point2(), get_size()).grow(click_margin);
	return rect.has_area() && rect.has_point(p_point);
}

Control::CursorShape Button::get_cursor_shape(const Point2& p_pos) const
{
	if (style == STYLE_LINK) {
		return is_disabled() ? CURSOR_ARROW : get_default_cursor_shape();
	}
	return Control::get_cursor_shape(p_pos);
}

PackedStringArray Button::get_configuration_warnings() const
{
	PackedStringArray warnings = Control::get_configuration_warnings();

	if (button_group.is_valid() && !toggle_mode) {
		warnings.push_back(RTR("ButtonGroup is intended to be used only with buttons that have "
							   "toggle_mode set to true."));
	}

	return warnings;
}

Size2 Button::_get_check_icon_size() const
{
	Size2 tex_size;
	if (style == STYLE_CHECK_BOX) {
		const Ref<Texture2D> candidates[] = {tc_checked, tc_unchecked,
			tc_radio_checked, tc_radio_unchecked, tc_checked_disabled,
			tc_unchecked_disabled, tc_radio_checked_disabled,
			tc_radio_unchecked_disabled};
		for (const Ref<Texture2D>& tex : candidates) {
			if (tex.is_valid()) {
				tex_size = tex_size.max(tex->get_size());
			}
		}
	}
	else if (style == STYLE_CHECK_BUTTON) {
		Ref<Texture2D> on_tex = is_layout_rtl()
									? (is_disabled() ? tc_checked_disabled_mirrored
													 : tc_checked_mirrored)
									: (is_disabled() ? tc_checked_disabled
													 : tc_checked);
		Ref<Texture2D> off_tex = is_layout_rtl()
									 ? (is_disabled() ? tc_unchecked_disabled_mirrored
													  : tc_unchecked_mirrored)
									 : (is_disabled() ? tc_unchecked_disabled
													  : tc_unchecked);
		if (on_tex.is_valid()) {
			tex_size = on_tex->get_size();
		}
		if (off_tex.is_valid()) {
			tex_size = tex_size.max(off_tex->get_size());
		}
	}
	return _fit_icon_size(tex_size);
}

Size2 Button::get_minimum_size() const
{
	if (style == STYLE_LINK) {
		Size2 minsize = link_text_buf.is_valid() ? link_text_buf->get_size() : Size2();
		if (overrun_behavior != TextServer::OVERRUN_NO_TRIMMING) {
			minsize.width = 0;
		}
		return minsize;
	}

	if (style == STYLE_TEXTURE) {
		Size2 rscale = Control::get_minimum_size();
		if (!tex_ignore_texture_size) {
			if (tex_normal.is_valid()) {
				rscale = tex_normal->get_size();
			}
			else if (tex_pressed.is_valid()) {
				rscale = tex_pressed->get_size();
			}
			else if (tex_hover.is_valid()) {
				rscale = tex_hover->get_size();
			}
			else if (tex_click_mask.is_valid()) {
				rscale = tex_click_mask->get_size();
			}
			else {
				rscale = Size2();
			}
		}
		return rscale.abs();
	}

	if (style == STYLE_COLOR_SWATCH) {
		return Control::get_minimum_size();
	}

	Ref<Texture2D> _icon = icon;
	if (_icon.is_null() && has_theme_icon(SNAME("icon"))) {
		_icon = tc_icon;
	}

	Size2 minsize = get_minimum_size_for_text_and_icon("", _icon);

	if (style == STYLE_CHECK_BOX || style == STYLE_CHECK_BUTTON) {
		const Size2 tex_size = _get_check_icon_size();
		if (tex_size.width > 0 || tex_size.height > 0) {
			const Size2 padding = _get_largest_stylebox_size();
			Size2 content_size = minsize - padding;
			if (content_size.width > 0 && tex_size.width > 0) {
				content_size.width += MAX(0, tc_h_separation);
			}
			content_size.width += tex_size.width;
			content_size.height = MAX(content_size.height, tex_size.height);
			minsize = content_size + padding;
		}
	}

	return minsize;
}

void Button::_notification(int p_what)
{
	switch (p_what) {
	case NOTIFICATION_ACCESSIBILITY_UPDATE: {
		RID ae = get_accessibility_element();
		ERR_FAIL_COND(ae.is_null());

		if (style == STYLE_CHECK_BOX) {
			AccessibilityServer::update_set_role(ae,
				is_radio() ? AccessibilityServerEnums::AccessibilityRole::ROLE_RADIO_BUTTON
						   : AccessibilityServerEnums::AccessibilityRole::ROLE_CHECK_BOX);
		}
		else if (style == STYLE_CHECK_BUTTON) {
			AccessibilityServer::update_set_role(
				ae, AccessibilityServerEnums::AccessibilityRole::ROLE_CHECK_BUTTON);
		}
		else {
			AccessibilityServer::update_set_role(
				ae, AccessibilityServerEnums::AccessibilityRole::ROLE_BUTTON);
			if (style == STYLE_COLOR_SWATCH) {
				AccessibilityServer::update_set_color_value(ae, swatch_color);
			}
		}
	} break;

	case NOTIFICATION_THEME_CHANGED:
	case NOTIFICATION_LAYOUT_DIRECTION_CHANGED:
	case NOTIFICATION_TRANSLATION_CHANGED: {
		if (style == STYLE_CHECK_BOX) {
			const float w = _get_check_icon_size().width;
			_set_internal_margin(SIDE_LEFT, is_layout_rtl() ? 0.f : w);
			_set_internal_margin(SIDE_RIGHT, is_layout_rtl() ? w : 0.f);
		}
		else if (style == STYLE_CHECK_BUTTON) {
			const float w = _get_check_icon_size().width;
			_set_internal_margin(SIDE_LEFT, is_layout_rtl() ? w : 0.f);
			_set_internal_margin(SIDE_RIGHT, is_layout_rtl() ? 0.f : w);
		}
	} break;

	case NOTIFICATION_DRAW: {
		if (style == STYLE_TEXTURE) {
			DrawMode draw_mode = get_draw_mode();
			Ref<Texture2D> texdraw;

			switch (draw_mode) {
			case DRAW_NORMAL:
				texdraw = tex_normal;
				break;
			case DRAW_HOVER_PRESSED:
			case DRAW_PRESSED:
				texdraw = tex_pressed.is_valid()
							  ? tex_pressed
							  : (tex_hover.is_valid() ? tex_hover : tex_normal);
				break;
			case DRAW_HOVER:
				texdraw = tex_hover.is_valid()
							  ? tex_hover
							  : ((tex_pressed.is_valid() && is_pressed()) ? tex_pressed
																			   : tex_normal);
				break;
			case DRAW_DISABLED:
				texdraw = tex_disabled.is_valid() ? tex_disabled : tex_normal;
				break;
			}

			Point2 ofs;
			Size2 size;
			bool draw_focus = (has_focus(true) && tex_focused.is_valid());
			bool draw_focus_only = draw_focus && texdraw.is_null();
			if (draw_focus_only) {
				texdraw = tex_focused;
			}

			if (texdraw.is_valid() || tex_click_mask.is_valid()) {
				const Size2 texdraw_size = texdraw.is_valid()
											   ? texdraw->get_size()
											   : Size2(tex_click_mask->get_size());
				size = texdraw_size;
				tex_texture_region = Rect2(Point2(), texdraw_size);
				tex_tile = false;

				switch (tex_stretch_mode) {
				case STRETCH_KEEP:
					break;
				case STRETCH_SCALE:
					size = get_size();
					break;
				case STRETCH_TILE:
					size = get_size();
					tex_tile = true;
					break;
				case STRETCH_KEEP_CENTERED:
					ofs = (get_size() - texdraw_size) / 2;
					break;
				case STRETCH_KEEP_ASPECT_CENTERED:
				case STRETCH_KEEP_ASPECT: {
					Size2 _size = get_size();
					float tex_width = texdraw_size.width * _size.height / texdraw_size.height;
					float tex_height = _size.height;
					if (tex_width > _size.width) {
						tex_width = _size.width;
						tex_height = texdraw_size.height * tex_width / texdraw_size.width;
					}
					if (tex_stretch_mode == STRETCH_KEEP_ASPECT_CENTERED) {
						ofs.x = (_size.width - tex_width) / 2;
						ofs.y = (_size.height - tex_height) / 2;
					}
					size.width = tex_width;
					size.height = tex_height;
				} break;
				case STRETCH_KEEP_ASPECT_COVERED: {
					size = get_size();
					Size2 scale_size = size / texdraw_size;
					float scale = MAX(scale_size.width, scale_size.height);
					Size2 scaled_tex_size = texdraw_size * scale;
					Point2 ofs2 = ((scaled_tex_size - size) / scale).abs() / 2.0f;
					tex_texture_region = Rect2(ofs2, size / scale);
				} break;
				}

				tex_position_rect = Rect2(ofs, size);
				size.width *= tex_hflip ? -1.0f : 1.0f;
				size.height *= tex_vflip ? -1.0f : 1.0f;

				if (!draw_focus_only && texdraw.is_valid()) {
					if (tex_tile) {
						draw_texture_rect(texdraw.ptr(), Rect2(ofs, size), true);
					}
					else {
						draw_texture_rect_region(
							texdraw.ptr(), Rect2(ofs, size), tex_texture_region);
					}
				}
			}
			else {
				tex_position_rect = Rect2();
			}

			if (draw_focus) {
				draw_texture_rect(tex_focused.ptr(), Rect2(ofs, size), false);
			}
		}
		else if (style == STYLE_COLOR_SWATCH) {
			draw_rect(Rect2(Point2(), get_size()), swatch_color);
		}
	} break;
	}
}

void Button::_set_internal_margin(Side p_side, float p_value)
{
	_internal_margin[p_side] = p_value;
}

String Button::_get_translated_text(const String& p_text) const { return String(); }

void Button::_queue_update_size_cache() {}

void Button::_update_theme_item_cache()
{
	Control::_update_theme_item_cache();

	tc_max_style_size = Vector2();
	tc_style_margin_left = 0;
	tc_style_margin_right = 0;
	tc_style_margin_top = 0;
	tc_style_margin_bottom = 0;

	const bool rtl = is_layout_rtl();
	if (rtl && has_theme_stylebox(SNAME("normal_mirrored"))) {
		_update_style_margins(tc_normal_mirrored);
	}
	else if (tc_normal.is_valid()) {
		_update_style_margins(tc_normal);
	}
	if (has_theme_stylebox("hover_pressed")) {
		if (rtl && has_theme_stylebox(SNAME("hover_pressed_mirrored"))) {
			_update_style_margins(tc_hover_pressed_mirrored);
		}
		else if (tc_hover_pressed.is_valid()) {
			_update_style_margins(tc_hover_pressed);
		}
	}
	if (rtl && has_theme_stylebox(SNAME("pressed_mirrored"))) {
		_update_style_margins(tc_pressed_mirrored);
	}
	else if (tc_pressed.is_valid()) {
		_update_style_margins(tc_pressed);
	}
	if (rtl && has_theme_stylebox(SNAME("hover_mirrored"))) {
		_update_style_margins(tc_hover_mirrored);
	}
	else if (tc_hover.is_valid()) {
		_update_style_margins(tc_hover);
	}
	if (rtl && has_theme_stylebox(SNAME("disabled_mirrored"))) {
		_update_style_margins(tc_disabled_mirrored);
	}
	else if (tc_disabled.is_valid()) {
		_update_style_margins(tc_disabled);
	}
	tc_max_style_size = tc_max_style_size.max(
		Vector2(tc_style_margin_left + tc_style_margin_right,
			tc_style_margin_top + tc_style_margin_bottom));
}

Size2 Button::_get_largest_stylebox_size() const { return tc_max_style_size; }

Ref<StyleBox> Button::_get_current_stylebox() const
{
	Ref<StyleBox> stylebox = tc_normal;
	const bool rtl = is_layout_rtl();

	switch (get_draw_mode()) {
	case DRAW_NORMAL: {
		stylebox = (rtl && has_theme_stylebox(SNAME("normal_mirrored")))
					   ? tc_normal_mirrored
					   : tc_normal;
	} break;

	case DRAW_HOVER_PRESSED: {
		if (has_theme_stylebox("hover_pressed")) {
			stylebox = (rtl && has_theme_stylebox(SNAME("hover_pressed_mirrored")))
						   ? tc_hover_pressed_mirrored
						   : tc_hover_pressed;
			break;
		}
	}
		[[fallthrough]];
	case DRAW_PRESSED: {
		stylebox = (rtl && has_theme_stylebox(SNAME("pressed_mirrored")))
					   ? tc_pressed_mirrored
					   : tc_pressed;
	} break;

	case DRAW_HOVER: {
		stylebox = (rtl && has_theme_stylebox(SNAME("hover_mirrored")))
					   ? tc_hover_mirrored
					   : tc_hover;
	} break;

	case DRAW_DISABLED: {
		stylebox = (rtl && has_theme_stylebox(SNAME("disabled_mirrored")))
					   ? tc_disabled_mirrored
					   : tc_disabled;
	} break;
	}

	return stylebox;
}

String Button::_get_accessibility_name() const
{
	const String& ac_name = Control::_get_accessibility_name();
	if (!xl_text.is_empty() && ac_name.is_empty()) {
		return xl_text;
	}
	else if (!xl_text.is_empty() && !ac_name.is_empty() && ac_name != xl_text) {
		return ac_name + ": " + xl_text;
	}
	else if (xl_text.is_empty() && ac_name.is_empty() && !get_tooltip_text().is_empty()) {
		return get_tooltip_text();
	}
	else {
		return ac_name;
	}
}

Size2 Button::_fit_icon_size(const Size2& p_size) const
{
	int max_width = tc_icon_max_width;
	Size2 icon_size = p_size;

	if (max_width > 0 && icon_size.width > max_width) {
		icon_size.height = icon_size.height * max_width / icon_size.width;
		icon_size.width = max_width;
	}

	return icon_size;
}

Size2 Button::get_minimum_size_for_text_and_icon(const String& p_text, Ref<Texture2D> p_icon) const
{
	Ref<TextParagraph> paragraph;
	if (p_text.is_empty()) {
		paragraph = text_buf;
	}
	else {
		paragraph.instantiate();
		_shape(paragraph, p_text);
	}

	Size2 minsize = paragraph.is_valid() ? paragraph->get_size() : Size2();
	if (clip_text || overrun_behavior != TextServer::OVERRUN_NO_TRIMMING ||
		autowrap_mode != TextServer::AUTOWRAP_OFF) {
		minsize.width = 0;
	}

	if (!expand_icon && p_icon.is_valid()) {
		Size2 icon_size = _fit_icon_size(p_icon->get_size());
		if (vertical_icon_alignment == VERTICAL_ALIGNMENT_CENTER) {
			minsize.height = MAX(minsize.height, icon_size.height);
		}
		else {
			minsize.height += icon_size.height;
		}

		if (horizontal_icon_alignment != HORIZONTAL_ALIGNMENT_CENTER) {
			minsize.width += icon_size.width;
			if (!xl_text.is_empty() || !p_text.is_empty()) {
				minsize.width += MAX(0, tc_h_separation);
			}
		}
		else {
			minsize.width = MAX(minsize.width, icon_size.width);
		}
	}

	if ((!xl_text.is_empty() || !p_text.is_empty()) && tc_font.is_valid()) {
		float font_height = tc_font->get_height(tc_font_size);
		if (vertical_icon_alignment == VERTICAL_ALIGNMENT_CENTER) {
			minsize.height = MAX(font_height, minsize.height);
		}
		else {
			minsize.height += font_height;
		}
	}

	Ref<StyleBox> sb = _get_current_stylebox();
	Size2 sb_size = tc_align_to_largest_stylebox
						? _get_largest_stylebox_size()
						: (sb.is_valid() ? sb->get_minimum_size() : Size2());
	return sb_size + minsize;
}

TextServer::OverrunBehavior Button::get_text_overrun_behavior() const { return overrun_behavior; }

String Button::get_text() const { return text; }

void Button::set_text(const String& p_text)
{
	if (text == p_text) {
		return;
	}
	text = p_text;
	xl_text = p_text;
	update_minimum_size();
	queue_redraw();
}

TextServer::AutowrapMode Button::get_autowrap_mode() const { return autowrap_mode; }
void Button::set_autowrap_mode(TextServer::AutowrapMode p_mode) { autowrap_mode = p_mode; }
void Button::set_autowrap_trim_flags(uint32_t p_flags) { autowrap_flags_trim = p_flags; }
uint32_t Button::get_autowrap_trim_flags() const { return autowrap_flags_trim; }
void Button::set_text_overrun_behavior(TextServer::OverrunBehavior p_behavior)
{
	overrun_behavior = p_behavior;
}
void Button::set_text_direction(TextDirection p_text_direction)
{
	text_direction = p_text_direction;
}
Control::TextDirection Button::get_text_direction() const { return text_direction; }
void Button::set_language(const String& p_language) { language = p_language; }
String Button::get_language() const { return language; }

void Button::_update_style_margins(const Ref<StyleBox>& p_stylebox)
{
	if (p_stylebox.is_null()) {
		return;
	}
	tc_max_style_size = tc_max_style_size.max(p_stylebox->get_minimum_size());
	tc_style_margin_left =
		MAX(tc_style_margin_left, p_stylebox->get_margin(SIDE_LEFT));
	tc_style_margin_right =
		MAX(tc_style_margin_right, p_stylebox->get_margin(SIDE_RIGHT));
	tc_style_margin_top =
		MAX(tc_style_margin_top, p_stylebox->get_margin(SIDE_TOP));
	tc_style_margin_bottom =
		MAX(tc_style_margin_bottom, p_stylebox->get_margin(SIDE_BOTTOM));
}

Ref<Texture2D> Button::get_button_icon() const { return icon; }
void Button::set_expand_icon(bool p_enabled) { expand_icon = p_enabled; }
bool Button::is_expand_icon() const { return expand_icon; }
void Button::set_flat(bool p_enabled) { flat = p_enabled; }
bool Button::is_flat() const { return flat; }
void Button::set_clip_text(bool p_enabled) { clip_text = p_enabled; }
bool Button::get_clip_text() const { return clip_text; }
void Button::set_text_alignment(HorizontalAlignment p_alignment) { alignment = p_alignment; }
HorizontalAlignment Button::get_text_alignment() const { return alignment; }
void Button::set_icon_alignment(HorizontalAlignment p_alignment)
{
	horizontal_icon_alignment = p_alignment;
}
void Button::set_vertical_icon_alignment(VerticalAlignment p_alignment)
{
	vertical_icon_alignment = p_alignment;
}
HorizontalAlignment Button::get_icon_alignment() const { return horizontal_icon_alignment; }
VerticalAlignment Button::get_vertical_icon_alignment() const { return vertical_icon_alignment; }

void Button::_shape(Ref<TextParagraph>, String) const {}

Button::Button(const String& p_text, Style p_style)
{
	set_focus_mode(FOCUS_ALL);
	text_buf.instantiate();
	text_buf->set_break_flags(TextServer::BREAK_MANDATORY | autowrap_flags_trim);
	set_mouse_filter(MOUSE_FILTER_STOP);
	set_style(p_style);
	set_text(p_text);
}

Button::~Button()
{
	if (button_group.is_valid()) {
		button_group->buttons.erase(this);
	}
}

// ---------------------------------------------------------------------------
// ButtonGroup
// ---------------------------------------------------------------------------

void ButtonGroup::get_buttons(List<Button*>* r_buttons)
{
	for (Button* E : buttons) {
		r_buttons->push_back(E);
	}
}

Button* ButtonGroup::get_pressed_button()
{
	for (Button* E : buttons) {
		if (E->is_pressed()) {
			return E;
		}
	}
	return nullptr;
}

ButtonGroup::ButtonGroup() { set_local_to_scene(true); }

// ---------------------------------------------------------------------------
// MenuButton
// ---------------------------------------------------------------------------

void MenuButton::pressed()
{
	if (popup && popup->is_visible()) {
		popup->hide();
		return;
	}

	show_popup();
}

PopupMenu* MenuButton::get_popup() const { return popup; }

void MenuButton::set_switch_on_hover(bool p_enabled) { switch_on_hover = p_enabled; }

bool MenuButton::is_switch_on_hover() { return switch_on_hover; }

int MenuButton::get_item_count() const { return popup ? popup->get_item_count() : 0; }

void MenuButton::set_disable_shortcuts(bool p_disabled) { disable_shortcuts = p_disabled; }

#ifdef TOOLS_ENABLED
PackedStringArray MenuButton::get_configuration_warnings() const
{
	PackedStringArray warnings = Control::get_configuration_warnings();
	if (popup) {
		warnings.append_array(popup->get_configuration_warnings());
	}
	return warnings;
}
#endif

MenuButton::MenuButton(const String& p_text)
{
	button = memnew(Button(p_text));
	button->set_flat(true);
	button->set_anchors_and_offsets_preset(PRESET_FULL_RECT);
	add_child(button, false, INTERNAL_MODE_FRONT);

	popup = memnew(Viewport(Viewport::VIEWPORT_POPUP_MENU));
	popup->hide();
	add_child(popup, false, INTERNAL_MODE_FRONT);
}

MenuButton::~MenuButton() {}

void MenuButton::show_popup() {}

// ---------------------------------------------------------------------------
// OptionButton
// ---------------------------------------------------------------------------

static const int NONE_SELECTED = -1;

Size2 OptionButton::get_minimum_size() const
{
	Size2 minsize = fit_to_longest_item
						? _cached_size
						: (button ? button->get_minimum_size() : Size2());

	if (has_theme_icon(SNAME("arrow")) && tc_arrow_icon.is_valid()) {
		const Size2 padding = tc_normal.is_valid()
								  ? tc_normal->get_minimum_size()
								  : Size2();
		const Size2 arrow_size = tc_arrow_icon->get_size();

		Size2 content_size = minsize - padding;
		content_size.width += arrow_size.width + MAX(0, tc_h_separation);
		content_size.height = MAX(content_size.height, arrow_size.height);

		minsize = content_size + padding;
	}

	if (fit_to_longest_item && popup) {
		minsize.width = MAX(minsize.width, popup->get_contents_minimum_size().width);
	}

	return minsize;
}

void OptionButton::_selected(int p_which) { _select(p_which, true); }

void OptionButton::pressed()
{
	if (popup && popup->is_visible()) {
		popup->hide();
		return;
	}

	show_popup();
}

void OptionButton::add_icon_item(const Ref<Texture2D>& p_icon, const String& p_label, int p_id)
{
	bool first_selectable = !has_selectable_items();
	if (first_selectable) {
		select(get_item_count() - 1);
	}
	_queue_update_size_cache();
}

void OptionButton::add_item(const String& p_label, int p_id)
{
	bool first_selectable = !has_selectable_items();
	if (first_selectable) {
		select(get_item_count() - 1);
	}
	_queue_update_size_cache();
}

void OptionButton::set_item_text(int p_idx, const String& p_text)
{
	if (current == p_idx) {
		set_text(p_text);
	}
	_queue_update_size_cache();
}

void OptionButton::set_item_id(int p_idx, int p_id) {}

void OptionButton::set_item_tooltip(int p_idx, const String& p_tooltip) {}

void OptionButton::set_item_auto_translate_mode(int p_idx, AutoTranslateMode p_mode)
{
	if (!popup) {
		return;
	}
	if (p_idx < 0) {
		p_idx += get_item_count();
	}
	if (popup->get_item_auto_translate_mode(p_idx) == p_mode) {
		return;
	}
	if (current == p_idx) {
		set_text(popup->get_item_text(p_idx));
	}
	_queue_update_size_cache();
}

String OptionButton::get_item_text(int p_idx) const
{
	return popup ? popup->get_item_text(p_idx) : String();
}

Ref<Texture2D> OptionButton::get_item_icon(int p_idx) const
{
	return popup ? popup->get_item_icon(p_idx) : Ref<Texture2D>();
}

int OptionButton::get_item_id(int p_idx) const
{
	if (p_idx == NONE_SELECTED || !popup) {
		return NONE_SELECTED;
	}

	return popup->get_item_id(p_idx);
}

int OptionButton::get_item_index(int p_id) const
{
	return popup ? popup->get_item_index(p_id) : -1;
}

String OptionButton::get_item_tooltip(int p_idx) const
{
	return popup ? popup->get_item_tooltip(p_idx) : String();
}

Node::AutoTranslateMode OptionButton::get_item_auto_translate_mode(int p_idx) const
{
	return popup ? popup->get_item_auto_translate_mode(p_idx) : AUTO_TRANSLATE_MODE_INHERIT;
}

bool OptionButton::is_item_disabled(int p_idx) const
{
	return popup ? popup->is_item_disabled(p_idx) : false;
}

bool OptionButton::is_item_separator(int p_idx) const
{
	return popup ? popup->is_item_separator(p_idx) : false;
}

bool OptionButton::has_selectable_items() const
{
	for (int i = 0; i < get_item_count(); i++) {
		if (!is_item_disabled(i) && !is_item_separator(i)) {
			return true;
		}
	}
	return false;
}

int OptionButton::get_selectable_item(bool p_from_last) const
{
	if (!p_from_last) {
		for (int i = 0; i < get_item_count(); i++) {
			if (!is_item_disabled(i) && !is_item_separator(i)) {
				return i;
			}
		}
	}
	else {
		for (int i = get_item_count() - 1; i >= 0; i--) {
			if (!is_item_disabled(i) && !is_item_separator(i)) {
				return i;
			}
		}
	}
	return -1;
}

int OptionButton::get_item_count() const { return popup ? popup->get_item_count() : 0; }

void OptionButton::set_fit_to_longest_item(bool p_fit)
{
	if (p_fit == fit_to_longest_item) {
		return;
	}
	fit_to_longest_item = p_fit;

	_refresh_size_cache();
}

bool OptionButton::is_fit_to_longest_item() const { return fit_to_longest_item; }

void OptionButton::set_allow_reselect(bool p_allow) { allow_reselect = p_allow; }

bool OptionButton::get_allow_reselect() const { return allow_reselect; }

bool OptionButton::is_search_bar_enabled() const
{
	return popup ? popup->is_search_bar_enabled() : false;
}

int OptionButton::get_search_bar_min_item_count() const
{
	return popup ? popup->get_search_bar_min_item_count() : 0;
}

void OptionButton::set_search_bar_fuzzy_search_enabled(bool p_enabled)
{
	if (popup) {
		popup->set_search_bar_fuzzy_search_enabled(p_enabled);
	}
}

bool OptionButton::is_search_bar_fuzzy_search_enabled() const
{
	return popup ? popup->is_search_bar_fuzzy_search_enabled() : false;
}

void OptionButton::set_search_bar_fuzzy_search_max_misses(int p_max_misses)
{
	if (popup) {
		popup->set_search_bar_fuzzy_search_max_misses(p_max_misses);
	}
}

int OptionButton::get_search_bar_fuzzy_search_max_misses() const
{
	return popup ? popup->get_search_bar_fuzzy_search_max_misses() : 0;
}

void OptionButton::add_separator(const String& p_text) {}

void OptionButton::_select_int(int p_which)
{
	if (p_which < NONE_SELECTED || !popup) {
		return;
	}
	if (p_which >= popup->get_item_count()) {
		if (!initialized) {
			queued_current = p_which;
		}
		return;
	}
	_select(p_which, false);
}

void OptionButton::select(int p_idx) { _select(p_idx, false); }

int OptionButton::get_selected() const { return current; }

int OptionButton::get_selected_id() const { return get_item_id(current); }

void OptionButton::remove_item(int p_idx)
{
	if (current == p_idx) {
		_select(NONE_SELECTED);
	}
	_queue_update_size_cache();
}

PopupMenu* OptionButton::get_popup() const { return popup; }

void OptionButton::show_popup()
{
	if (!get_viewport() || !popup) {
		return;
	}

	if (current != NONE_SELECTED && !popup->is_item_disabled(current)) {
		popup->scroll_to_item(current);
	}
	else {
		for (int i = 0; i < popup->get_item_count(); i++) {
			if (!popup->is_item_disabled(i)) {
				popup->scroll_to_item(i);
				break;
			}
		}
	}

	Rect2 rect = get_screen_rect();
	rect.position.y += rect.size.height;
	if (get_viewport()->is_embedding_subwindows() && popup->get_force_native()) {
		Transform2D xform = get_viewport()->get_popup_base_transform_native();
		rect = xform.xform(rect);
	}
	rect.size.height = 0;
	popup->set_min_size(Size2(0, 0));
	popup->popup(rect);
}

void OptionButton::set_disable_shortcuts(bool p_disabled) { disable_shortcuts = p_disabled; }

#ifdef TOOLS_ENABLED
PackedStringArray OptionButton::get_configuration_warnings() const
{
	PackedStringArray warnings = Control::get_configuration_warnings();
	if (popup) {
		warnings.append_array(popup->get_configuration_warnings());
	}
	return warnings;
}
#endif

OptionButton::OptionButton(const String& p_text)
{
	button = memnew(Button(p_text));
	button->set_anchors_and_offsets_preset(PRESET_FULL_RECT);
	add_child(button, false, INTERNAL_MODE_FRONT);

	popup = memnew(Viewport(Viewport::VIEWPORT_POPUP_MENU));
	popup->hide();
	add_child(popup, false, INTERNAL_MODE_FRONT);
}

OptionButton::~OptionButton() {}

void OptionButton::_select(int p_which, bool p_emit) {}

void OptionButton::set_item_icon(int p_idx, const Ref<Texture2D>& p_icon) {}

void OptionButton::clear() {}

void OptionButton::_refresh_size_cache() {}

void OptionButton::_queue_update_size_cache() {}

String OptionButton::_get_translated_text(const String& p_text) const { return p_text; }

// ---------------------------------------------------------------------------
// MenuBar
// ---------------------------------------------------------------------------

bool MenuBar::is_native_menu() const
{
#ifdef TOOLS_ENABLED
	if (is_part_of_edited_scene()) {
		return false;
	}
#endif

	return (
		NativeMenu::has_feature(NativeMenu::FEATURE_GLOBAL_MENU) && prefer_native);
}

void MenuBar::unbind_global_menu()
{
	if (global_menu_tag.is_empty()) {
		return;
	}

	RID main_menu = NativeMenu::get_system_menu(NativeMenu::MAIN_MENU_ID);

	Vector<PopupMenu*> popups = _get_popups();
	for (int i = menu_cache.size() - 1; i >= 0; i--) {
		if (!popups[i]->is_system_menu()) {
			if (tuple_get<5>(menu_cache[i]).is_valid()) {
				int item_idx =
					NativeMenu::find_item_index_with_submenu(main_menu, tuple_get<5>(menu_cache[i]));
				if (item_idx >= 0) {
					NativeMenu::remove_item(main_menu, item_idx);
				}
			}
			popups[i]->unbind_global_menu();
			tuple_get<5>(menu_cache.write[i]) = RID();
		}
		tuple_get<6>(menu_cache.write[i]) = NativeMenu::INVALID_MENU_ID;
	}

	global_menu_tag = String();
}

int MenuBar::_get_index_at_point(const Point2& p_point) const
{
	Ref<StyleBox> style = tc_normal;
	int offset = 0;
	Point2 point = p_point;
	if (is_layout_rtl()) {
		point.x = get_size().x - point.x;
	}

	for (int i = 0; i < menu_cache.size(); i++) {
		if (tuple_get<3>(menu_cache[i])) {
			continue;
		}
		Size2 size = tuple_get<2>(menu_cache[i])->get_size() + style->get_minimum_size();
		if (point.x > offset && point.x < offset + size.x) {
			if (point.y > 0 && point.y < size.y) {
				return i;
			}
		}
		offset += size.x + tc_h_separation;
	}
	return -1;
}

Rect2 MenuBar::_get_menu_item_rect(int p_index) const
{
	ERR_FAIL_INDEX_V(p_index, menu_cache.size(), Rect2());

	Ref<StyleBox> style = tc_normal;

	int offset = 0;
	for (int i = 0; i < p_index; i++) {
		if (tuple_get<3>(menu_cache[i])) {
			continue;
		}
		Size2 size = tuple_get<2>(menu_cache[i])->get_size() + style->get_minimum_size();
		offset += size.x + tc_h_separation;
	}

	Size2 size = tuple_get<2>(menu_cache[p_index])->get_size() + style->get_minimum_size();
	if (is_layout_rtl()) {
		return Rect2(Point2(get_size().x - offset - size.x, 0), size);
	}
	else {
		return Rect2(Point2(offset, 0), size);
	}
}

void MenuBar::_draw_menu_item(int p_index)
{
	ERR_FAIL_INDEX(p_index, menu_cache.size());

	RID ci = get_canvas_item();
	bool hovered = (focused_menu == p_index);
	bool pressed = (active_menu == p_index);
	bool rtl = is_layout_rtl();

	if (tuple_get<3>(menu_cache[p_index])) {
		return;
	}

	Color color;
	Ref<StyleBox> style;
	Rect2 item_rect = _get_menu_item_rect(p_index);

	if (tuple_get<4>(menu_cache[p_index])) {
		if (rtl && has_theme_stylebox(SNAME("disabled_mirrored"))) {
			style = tc_disabled_mirrored;
		}
		else {
			style = tc_disabled;
		}
		if (!flat) {
			style->draw(ci, item_rect);
		}
		color = tc_font_disabled_color;
	}
	else if (hovered && pressed && has_theme_stylebox("hover_pressed")) {
		if (rtl && has_theme_stylebox(SNAME("hover_pressed_mirrored"))) {
			style = tc_hover_pressed_mirrored;
		}
		else {
			style = tc_hover_pressed;
		}
		if (!flat) {
			style->draw(ci, item_rect);
		}
		if (has_theme_color(SNAME("font_hover_pressed_color"))) {
			color = tc_font_hover_pressed_color;
		}
	}
	else if (pressed) {
		if (rtl && has_theme_stylebox(SNAME("pressed_mirrored"))) {
			style = tc_pressed_mirrored;
		}
		else {
			style = tc_pressed;
		}
		if (!flat) {
			style->draw(ci, item_rect);
		}
		if (has_theme_color(SNAME("font_pressed_color"))) {
			color = tc_font_pressed_color;
		}
		else {
			color = tc_font_color;
		}
	}
	else if (hovered) {
		if (rtl && has_theme_stylebox(SNAME("hover_mirrored"))) {
			style = tc_hover_mirrored;
		}
		else {
			style = tc_hover;
		}
		if (!flat) {
			style->draw(ci, item_rect);
		}
		color = tc_font_hover_color;
	}
	else {
		if (rtl && has_theme_stylebox(SNAME("normal_mirrored"))) {
			style = tc_normal_mirrored;
		}
		else {
			style = tc_normal;
		}
		if (!flat) {
			style->draw(ci, item_rect);
		}
		// Focus colors only take precedence over normal state.
		if (has_focus(true)) {
			color = tc_font_focus_color;
		}
		else {
			color = tc_font_color;
		}
	}

	Point2 text_ofs =
		item_rect.position + Point2(style->get_margin(SIDE_LEFT), style->get_margin(SIDE_TOP));

	Color font_outline_color = tc_font_outline_color;
	int outline_size = tc_outline_size;
	if (outline_size > 0 && font_outline_color.a > 0) {
		tuple_get<2>(menu_cache[p_index])->draw_outline(ci, text_ofs, outline_size, font_outline_color);
	}
	tuple_get<2>(menu_cache[p_index])->draw(ci, text_ofs, color);
}

int MenuBar::get_menu_idx_from_control(PopupMenu* p_child) const
{
	ERR_FAIL_NULL_V(p_child, -1);
	ERR_FAIL_COND_V(p_child->get_parent() != this, -1);

	Vector<PopupMenu*> popups = _get_popups();
	for (int i = 0; i < popups.size(); i++) {
		if (popups[i] == p_child) {
			return i;
		}
	}

	return -1;
}

void MenuBar::set_switch_on_hover(bool p_enabled) { switch_on_hover = p_enabled; }

bool MenuBar::is_switch_on_hover() { return switch_on_hover; }

void MenuBar::set_disable_shortcuts(bool p_disabled) { disable_shortcuts = p_disabled; }

Control::TextDirection MenuBar::get_text_direction() const { return text_direction; }

String MenuBar::get_language() const { return language; }

bool MenuBar::is_flat() const { return flat; }

void MenuBar::set_start_index(int p_index)
{
	if (start_index != p_index) {
		start_index = p_index;
		if (!global_menu_tag.is_empty()) {
			unbind_global_menu();
			bind_global_menu();
		}
	}
}

int MenuBar::get_start_index() const { return start_index; }

void MenuBar::set_prefer_global_menu(bool p_enabled)
{
	if (prefer_native != p_enabled) {
		prefer_native = p_enabled;
		if (prefer_native) {
			bind_global_menu
();
		}
		else {
			unbind_global_menu();
		}
	}
}

bool MenuBar::is_prefer_global_menu() const { return prefer_native; }

Size2 MenuBar::get_minimum_size() const
{
	if (is_native_menu()) {
		return Size2();
	}

	Ref<StyleBox> style = tc_normal;

	Vector2 size;
	for (int i = 0; i < menu_cache.size(); i++) {
		if (tuple_get<3>(menu_cache[i])) {
			continue;
		}
		Size2 sz = tuple_get<2>(menu_cache[i])->get_size() + style->get_minimum_size();
		size.y = MAX(size.y, sz.y);
		size.x += sz.x;
	}
	if (menu_cache.size() > 1) {
		size.x += tc_h_separation * (menu_cache.size() - 1);
	}
	return size;
}

int MenuBar::get_menu_count() const { return menu_cache.size(); }

String MenuBar::get_menu_title(int p_menu) const
{
	ERR_FAIL_INDEX_V(p_menu, menu_cache.size(), String());
	return tuple_get<0>(menu_cache[p_menu]);
}

String MenuBar::get_menu_tooltip(int p_menu) const
{
	ERR_FAIL_INDEX_V(p_menu, menu_cache.size(), String());
	return tuple_get<1>(menu_cache[p_menu]);
}

void MenuBar::set_menu_disabled(int p_menu, bool p_disabled)
{
	ERR_FAIL_INDEX(p_menu, menu_cache.size());
	tuple_get<4>(menu_cache.write[p_menu]) = p_disabled;
	if (!global_menu_tag.is_empty() && tuple_get<5>(menu_cache[p_menu]).is_valid()) {
		RID main_menu = NativeMenu::get_system_menu(NativeMenu::MAIN_MENU_ID);
		int item_idx =
			NativeMenu::find_item_index_with_submenu(main_menu, tuple_get<5>(menu_cache[p_menu]));
		if (item_idx >= 0) {
			NativeMenu::set_item_disabled(main_menu, item_idx, p_disabled);
		}
	}
}

bool MenuBar::is_menu_disabled(int p_menu) const
{
	ERR_FAIL_INDEX_V(p_menu, menu_cache.size(), false);
	return tuple_get<4>(menu_cache[p_menu]);
}

bool MenuBar::is_menu_hidden(int p_menu) const
{
	ERR_FAIL_INDEX_V(p_menu, menu_cache.size(), false);
	return tuple_get<3>(menu_cache[p_menu]);
}

PopupMenu* MenuBar::get_menu_popup(int p_idx) const
{
	Vector<PopupMenu*> controls = _get_popups();
	if (p_idx >= 0 && p_idx < controls.size()) {
		return controls[p_idx];
	}
	else {
		return nullptr;
	}
}

String MenuBar::get_tooltip(const Point2& p_pos) const
{
	int index = _get_index_at_point(p_pos);
	if (index >= 0 && index < menu_cache.size()) {
		return tuple_get<1>(menu_cache[index]);
	}
	else {
		return String();
	}
}

MenuBar::MenuBar()
{
	set_focus_mode(FOCUS_ACCESSIBILITY);
	set_process_shortcut_input(true);
}

Vector<PopupMenu*> MenuBar::_get_popups() const {}

void MenuBar::bind_global_menu() {}

void MenuBar::add_child_notify(Node* p_child) {}

void MenuBar::remove_child_notify(Node* p_child) {}

void MenuBar::move_child_notify(Node* p_child) {}

// ---------------------------------------------------------------------------
// ItemList
// ---------------------------------------------------------------------------

static Rect2 _adjust_to_max_size(Size2 p_size, Size2 p_max_size)
{
	Size2 size = p_max_size;
	int tex_width = p_size.width * size.height / p_size.height;
	int tex_height = size.height;

	if (tex_width > size.width) {
		tex_width = size.width;
		tex_height = p_size.height * tex_width / p_size.width;
	}

	int ofs_x = (size.width - tex_width) / 2;
	int ofs_y = (size.height - tex_height) / 2;

	return Rect2(ofs_x, ofs_y, tex_width, tex_height);
}

String ItemList::get_item_text(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, items.size(), String());
	return items[p_idx].text;
}

Control::TextDirection ItemList::get_item_text_direction(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, items.size(), TEXT_DIRECTION_INHERITED);
	return items[p_idx].text_direction;
}

String ItemList::get_item_language(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, items.size(), "");
	return items[p_idx].language;
}

Node::AutoTranslateMode ItemList::get_item_auto_translate_mode(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, items.size(), AUTO_TRANSLATE_MODE_INHERIT);
	return items[p_idx].auto_translate_mode;
}

void ItemList::set_item_tooltip_enabled(int p_idx, const bool p_enabled)
{
	if (p_idx < 0) {
		p_idx += get_item_count();
	}
	ERR_FAIL_INDEX(p_idx, items.size());
	if (items[p_idx].tooltip_enabled != p_enabled) {
		items.write[p_idx].tooltip_enabled = p_enabled;
		items.write[p_idx].accessibility_item_dirty = true;
		queue_accessibility_update();
	}
}

bool ItemList::is_item_tooltip_enabled(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, items.size(), false);
	return items[p_idx].tooltip_enabled;
}

String ItemList::get_item_tooltip(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, items.size(), String());
	return items[p_idx].tooltip;
}

Ref<Texture2D> ItemList::get_item_icon(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, items.size(), Ref<Texture2D>());

	return items[p_idx].icon;
}

bool ItemList::is_item_icon_transposed(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, items.size(), false);

	return items[p_idx].icon_transposed;
}

Rect2 ItemList::get_item_icon_region(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, items.size(), Rect2());

	return items[p_idx].icon_region;
}

Color ItemList::get_item_icon_modulate(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, items.size(), Color());

	return items[p_idx].icon_modulate;
}

Color ItemList::get_item_custom_bg_color(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, items.size(), Color());

	return items[p_idx].custom_bg;
}

Color ItemList::get_item_custom_fg_color(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, items.size(), Color());

	return items[p_idx].custom_fg;
}

Rect2 ItemList::get_item_rect(int p_idx, bool p_expand) const
{
	ERR_FAIL_INDEX_V(p_idx, items.size(), Rect2());

	Rect2 ret = items[p_idx].rect_cache;
	if (p_expand && p_idx % current_columns == current_columns - 1) {
		int width = get_size().width - tc_panel_style->get_minimum_size().width;
		if (scroll_bar_v->is_visible()) {
			width -=
				scroll_bar_v->get_bound_minimum_size().width + tc_scroll_bar_h_separation;
		}
		ret.size.width = width - ret.position.x;
	}
	ret.position += tc_panel_style->get_offset();
	return ret;
}

void ItemList::set_item_selectable(int p_idx, bool p_selectable)
{
	if (p_idx < 0) {
		p_idx += get_item_count();
	}
	ERR_FAIL_INDEX(p_idx, items.size());

	items.write[p_idx].selectable = p_selectable;
	items.write[p_idx].accessibility_item_dirty = true;
	queue_accessibility_update();
}

bool ItemList::is_item_selectable(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, items.size(), false);
	return items[p_idx].selectable;
}

bool ItemList::is_item_disabled(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, items.size(), false);
	return items[p_idx].disabled;
}

bool ItemList::is_selected(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, items.size(), false);

	return items[p_idx].selected;
}

int ItemList::get_current() const { return current; }

int ItemList::get_item_count() const { return items.size(); }

int ItemList::get_fixed_column_width() const { return fixed_column_width; }

bool ItemList::is_same_column_width() const { return same_column_width; }

int ItemList::get_max_text_lines() const { return max_text_lines; }

int ItemList::get_max_columns() const { return max_columns; }

ItemList::SelectMode ItemList::get_select_mode() const { return select_mode; }

ItemList::IconMode ItemList::get_icon_mode() const { return icon_mode; }

Size2i ItemList::get_fixed_icon_size() const { return fixed_icon_size; }

Size2 ItemList::Item::get_icon_size() const
{
	if (icon.is_null()) {
		return Size2();
	}

	Size2 size_result = Size2(icon_region.size).abs();
	if (icon_region.size.x == 0 || icon_region.size.y == 0) {
		size_result = icon->get_size();
	}

	if (icon_transposed) {
		Size2 size_tmp = size_result;
		size_result.x = size_tmp.y;
		size_result.y = size_tmp.x;
	}

	return size_result;
}

void ItemList::center_on_current(bool p_center_verically, bool p_center_horizontally)
{
	if (current < 0 || current >= items.size()) {
		return;
	}

	ERR_FAIL_COND_MSG(!p_center_verically && !p_center_horizontally,
		"At least one of the parameters must be true.");

	Rect2 r = items[current].rect_cache;

	if (p_center_verically) {
		int from_v = scroll_bar_v->get_value();
		int to_v = from_v + scroll_bar_v->get_page();
		int item_center_y = r.position.y + r.size.y / 2;
		int viewport_center_y = (from_v + to_v) / 2;

		int offset_y = item_center_y - viewport_center_y;
		scroll_bar_v->set_value(scroll_bar_v->get_value() + offset_y);
	}

	if (p_center_horizontally) {
		int from_h = scroll_bar_h->get_value();
		int to_h = from_h + scroll_bar_h->get_page();
		int item_center_x = r.position.x + r.size.x / 2;
		int viewport_center_x = (from_h + to_h) / 2;

		int offset_x = item_center_x - viewport_center_x;
		scroll_bar_h->set_value(scroll_bar_h->get_value() + offset_x);
	}
}

RID ItemList::get_focused_accessibility_element() const
{
	if (current == -1) {
		return get_accessibility_element();
	}
	else {
		const Item& item = items[current];
		return item.accessibility_item_element;
	}
}

int ItemList::get_item_at_position(const Point2& p_pos, bool p_exact) const
{
	Vector2 pos = p_pos;
	pos -= tc_panel_style->get_offset();
	pos.y += scroll_bar_v->get_value();
	pos.x += scroll_bar_h->get_value();

	if (is_layout_rtl()) {
		pos.x = get_size().width - pos.x - scroll_bar_h->get_value() -
				tc_panel_style->get_margin(SIDE_LEFT) -
				tc_panel_style->get_margin(SIDE_RIGHT);
	}

	int closest = -1;
	int closest_dist = 0x7FFFFFFF;

	for (int i = 0; i < items.size(); i++) {
		Rect2 rc = items[i].rect_cache;

		if (i % current_columns ==
			current_columns -
				1) { // Make sure you can still select the last item when clicking past the column.
			if (is_layout_rtl()) {
				rc.size.width = get_size().width - scroll_bar_h->get_value() + rc.position.x;
			}
			else {
				rc.size.width = get_size().width + scroll_bar_h->get_value() - rc.position.x;
			}
		}

		if (rc.size.x < 0) {
			continue; // Skip negative item sizes, because they are off screen.
		}

		if (rc.has_point(pos)) {
			closest = i;

			break;
		}

		float dist = rc.distance_to(pos);
		if (!p_exact && dist < closest_dist) {
			closest = i;
			closest_dist = dist;
		}
	}

	return closest;
}

bool ItemList::is_pos_at_end_of_items(const Point2& p_pos) const
{
	if (items.is_empty()) {
		return true;
	}

	Vector2 pos = p_pos;
	pos -= tc_panel_style->get_offset();
	pos.y += scroll_bar_v->get_value();

	if (is_layout_rtl()) {
		pos.x = get_size().width - pos.x;
	}

	Rect2 endrect = items[items.size() - 1].rect_cache;
	return (pos.y > endrect.position.y + endrect.size.y);
}

Node::AutoTranslateMode ItemList::get_tooltip_auto_translate_mode_at(const Point2& p_at) const
{
	int closest = get_item_at_position(p_at, true);
	if (closest != -1) {
		return items[closest].auto_translate_mode;
	}
	return Control::get_tooltip_auto_translate_mode_at(p_at);
}

void ItemList::set_allow_rmb_select(bool p_allow) { allow_rmb_select = p_allow; }

bool ItemList::get_allow_rmb_select() const { return allow_rmb_select; }

void ItemList::set_allow_reselect(bool p_allow) { allow_reselect = p_allow; }

bool ItemList::get_allow_reselect() const { return allow_reselect; }

void ItemList::set_allow_search(bool p_allow) { allow_search = p_allow; }

bool ItemList::get_allow_search() const { return allow_search; }

real_t ItemList::get_icon_scale() const { return icon_scale; }

Vector<int> ItemList::get_selected_items()
{
	Vector<int> selected;
	for (int i = 0; i < items.size(); i++) {
		if (items[i].selected) {
			selected.push_back(i);
			if (select_mode == SELECT_SINGLE) {
				break;
			}
		}
	}
	return selected;
}

bool ItemList::is_anything_selected()
{
	for (int i = 0; i < items.size(); i++) {
		if (items[i].selected) {
			return true;
		}
	}

	return false;
}

Size2 ItemList::get_minimum_size() const
{
	Size2 min_size;
	if (auto_width) {
		min_size.x = auto_width_value;
	}

	if (auto_height) {
		min_size.y = auto_height_value;
	}
	return min_size;
}

void ItemList::set_autoscroll_to_bottom(const bool p_enable) { do_autoscroll_to_bottom = p_enable; }

bool ItemList::has_auto_width() const { return auto_width; }

bool ItemList::has_auto_height() const { return auto_height; }

TextServer::OverrunBehavior ItemList::get_text_overrun_behavior() const
{
	return text_overrun_behavior;
}

bool ItemList::has_wraparound_items() const { return wraparound_items; }

ItemList::ScrollHintMode ItemList::get_scroll_hint_mode() const { return scroll_hint_mode; }

bool ItemList::is_scroll_hint_tiled() { return tile_scroll_hint; }

ItemList::~ItemList() {}

void ItemList::set_item_icon(int p_idx, const Ref<Texture2D>& p_icon) {}

void ItemList::deselect_all() {}

void ItemList::set_scroll_hint_mode(ItemList::ScrollHintMode) {}

void ItemList::set_fixed_column_width(int) {}

void ItemList::set_fixed_icon_size(Vector2i const&) {}

void ItemList::select(int, bool) {}

void ItemList::set_current(int) {}

void ItemList::ensure_current_is_visible() {}

void ItemList::clear() {}

int ItemList::add_item(String const&, Ref<Texture2D> const&, bool) {}

void ItemList::set_icon_scale(float) {}

ItemList::ItemList() {}

// ---------------------------------------------------------------------------
// TextureRect
// ---------------------------------------------------------------------------

Size2 TextureRect::get_minimum_size() const
{
	if (texture.is_valid()) {
		switch (expand_mode) {
		case EXPAND_KEEP_SIZE: {
			return texture->get_size();
		} break;
		case EXPAND_IGNORE_SIZE: {
			return Size2();
		} break;
		case EXPAND_FIT_WIDTH: {
			return Size2(get_size().y, 0);
		} break;
		case EXPAND_FIT_WIDTH_PROPORTIONAL: {
			real_t ratio = real_t(texture->get_width()) / texture->get_height();
			return Size2(get_size().y * ratio, 0);
		} break;
		case EXPAND_FIT_HEIGHT: {
			return Size2(0, get_size().x);
		} break;
		case EXPAND_FIT_HEIGHT_PROPORTIONAL: {
			real_t ratio = real_t(texture->get_height()) / texture->get_width();
			return Size2(0, get_size().x * ratio);
		} break;
		}
	}
	return Size2();
}

PackedStringArray TextureRect::get_configuration_warnings() const
{
	PackedStringArray warnings = Control::get_configuration_warnings();

	if (stretch_mode == STRETCH_TILE) {
		Ref<AtlasTexture> at = texture;
		while (at.is_valid() && !at->is_animated()) {
			if (at->get_margin() != Rect2()) {
				warnings.push_back(vformat(RTR("STRETCH_TILE mode is not supported for an "
											   "AtlasTexture with non-zero margin.")));
				break;
			}
			at = at->get_atlas();
		}
	}

	return warnings;
}

Ref<Texture2D> TextureRect::get_texture() const { return texture; }

TextureRect::ExpandMode TextureRect::get_expand_mode() const { return expand_mode; }

void TextureRect::set_expand_mode(ExpandMode p_mode) {}

TextureRect::StretchMode TextureRect::get_stretch_mode() const { return stretch_mode; }

bool TextureRect::is_flipped_h() const { return hflip; }

bool TextureRect::is_flipped_v() const { return vflip; }

TextureRect::TextureRect() { set_mouse_filter(MOUSE_FILTER_PASS); }

TextureRect::~TextureRect() {}

void TextureRect::set_texture(const Ref<Texture2D>& p_tex) {}

void TextureRect::set_stretch_mode(StretchMode p_mode) {}

// ---------------------------------------------------------------------------
// NinePatchRect
// ---------------------------------------------------------------------------

void NinePatchRect::_notification(int p_what)
{
	switch (p_what) {
	case NOTIFICATION_DRAW: {
		if (texture.is_null()) {
			return;
		}

		Rect2 rect = Rect2(Point2(), get_size());
		Rect2 src_rect = region_rect;

		texture->get_rect_region(rect, src_rect, rect, src_rect);

		RID ci = get_canvas_item();
		Renderer::canvas_item_add_nine_patch(ci, rect, src_rect,
			texture->get_scaled_rid(), Vector2(margin[SIDE_LEFT], margin[SIDE_TOP]),
			Vector2(margin[SIDE_RIGHT], margin[SIDE_BOTTOM]), RSE::NinePatchAxisMode(axis_h),
			RSE::NinePatchAxisMode(axis_v), draw_center);
	} break;
	}
}

Size2 NinePatchRect::get_minimum_size() const
{
	return Size2(margin[SIDE_LEFT] + margin[SIDE_RIGHT], margin[SIDE_TOP] + margin[SIDE_BOTTOM]);
}

Ref<Texture2D> NinePatchRect::get_texture() const { return texture; }

int NinePatchRect::get_patch_margin(Side p_side) const
{
	ERR_FAIL_INDEX_V((int)p_side, 4, 0);
	return margin[p_side];
}

void NinePatchRect::set_region_rect(const Rect2& p_region_rect)
{
	if (region_rect == p_region_rect) {
		return;
	}

	region_rect = p_region_rect;

	item_rect_changed();
}

Rect2 NinePatchRect::get_region_rect() const { return region_rect; }

bool NinePatchRect::is_draw_center_enabled() const { return draw_center; }

NinePatchRect::AxisStretchMode NinePatchRect::get_h_axis_stretch_mode() const { return axis_h; }

NinePatchRect::AxisStretchMode NinePatchRect::get_v_axis_stretch_mode() const { return axis_v; }

NinePatchRect::NinePatchRect() { set_mouse_filter(MOUSE_FILTER_IGNORE); }

NinePatchRect::~NinePatchRect() {}

// ---------------------------------------------------------------------------
// ReferenceRect
// ---------------------------------------------------------------------------

void ReferenceRect::_notification(int p_what)
{
	switch (p_what) {
	case NOTIFICATION_DRAW: {
		if (!is_inside_tree()) {
			return;
		}
		if (Engine::is_editor_hint() || !editor_only) {
			draw_rect(Rect2(Point2(), get_size()), border_color, false, border_width);
		}
	} break;
	}
}

Color ReferenceRect::get_border_color() const { return border_color; }

float ReferenceRect::get_border_width() const { return border_width; }

bool ReferenceRect::get_editor_only() const { return editor_only; }

#include <cmath>
#include <thirdparty/misc/r128.h>
#include "servers/display/display_server.hh"
#include "servers/display/display_server.hh"
#include "servers/display/display_server.hh"
#include "servers/display/display_server.hh"
#include "servers/display/display_server.hh"
#include "servers/display/display_server.hh"
#include "servers/display/display_server.hh"

// ---------------------------------------------------------------------------
// NumericRange
// ---------------------------------------------------------------------------

double num_range_snapped_r128(double p_value, double p_step)
{
	if (p_step == 0.0) {
		return p_value;
	}
	if (p_value > (1e18 * p_step) || p_value < -(1e18 * p_step)) {
		return Math::snapped(p_value, p_step);
	}
	const int decimals = MIN(18, 14 - Math::floor(std::log10(MAX(Math::abs(p_value), p_step))));
	const double scale = Math::pow(10.0, decimals);
	p_value *= scale;
	p_step *= scale;
	String step_str = String::num(p_step);
	String value_str = String::num(p_value);
	R128 step_r128;
	R128 value_r128;
	const R128 half_r128 = R128(0.5);
	r128FromString(&step_r128, step_str.ascii().get_data(), nullptr);
	r128FromString(&value_r128, value_str.ascii().get_data(), nullptr);
	r128Div(&value_r128, &value_r128, &step_r128);
	r128Add(&value_r128, &value_r128, &half_r128);
	r128Floor(&value_r128, &value_r128);
	r128Mul(&value_r128, &value_r128, &step_r128);
	if (scale != 1.0) {
		const R128 scale_r128 = R128(scale);
		r128Div(&value_r128, &value_r128, &scale_r128);
	}
	return (double)value_r128;
}

double num_range_calc_value(const NumericRange& r_r, double p_val, double p_step)
{
	if (Math::is_nan(p_val)) {
		return p_val;
	}

	if (p_step > 0) {
		if (Math::abs(tuple_get<1>(r_r)) > p_step * 1e14) {
			p_val = num_range_snapped_r128(p_val, p_step);
		}
		else {
			p_val = num_range_snapped_r128(p_val - tuple_get<1>(r_r), p_step) + tuple_get<1>(r_r);
		}
	}

	if (tuple_get<8>(r_r)) {
		p_val = Math::round(p_val);
	}

	if (!tuple_get<6>(r_r) && p_val > tuple_get<2>(r_r) - tuple_get<4>(r_r)) {
		p_val = tuple_get<2>(r_r) - tuple_get<4>(r_r);
	}

	if (!tuple_get<7>(r_r) && p_val < tuple_get<1>(r_r)) {
		p_val = tuple_get<1>(r_r);
	}
	return p_val;
}

bool num_range_set_value(NumericRange& r_r, double p_val)
{
	double prev_val = tuple_get<0>(r_r);
	tuple_get<0>(r_r) = num_range_calc_value(r_r, p_val, tuple_get<3>(r_r));
	return tuple_get<0>(r_r) != prev_val && !(Math::is_nan(tuple_get<0>(r_r)) && Math::is_nan(prev_val));
}

bool num_range_set_min(NumericRange& r_r, double p_min)
{
	if (tuple_get<1>(r_r) == p_min) {
		return false;
	}
	tuple_get<1>(r_r) = p_min;
	tuple_get<2>(r_r) = MAX(tuple_get<2>(r_r), tuple_get<1>(r_r));
	tuple_get<4>(r_r) = CLAMP(tuple_get<4>(r_r), 0.0, tuple_get<2>(r_r) - tuple_get<1>(r_r));
	tuple_get<0>(r_r) = num_range_calc_value(r_r, tuple_get<0>(r_r), tuple_get<3>(r_r));
	return true;
}

bool num_range_set_max(NumericRange& r_r, double p_max)
{
	double max_validated = MAX(p_max, tuple_get<1>(r_r));
	if (tuple_get<2>(r_r) == max_validated) {
		return false;
	}
	tuple_get<2>(r_r) = max_validated;
	tuple_get<4>(r_r) = CLAMP(tuple_get<4>(r_r), 0.0, tuple_get<2>(r_r) - tuple_get<1>(r_r));
	tuple_get<0>(r_r) = num_range_calc_value(r_r, tuple_get<0>(r_r), tuple_get<3>(r_r));
	return true;
}

bool num_range_set_step(NumericRange& r_r, double p_step)
{
	if (tuple_get<3>(r_r) == p_step) {
		return false;
	}
	tuple_get<3>(r_r) = p_step;
	return true;
}

bool num_range_set_page(NumericRange& r_r, double p_page)
{
	double page_validated = CLAMP(p_page, 0.0, tuple_get<2>(r_r) - tuple_get<1>(r_r));
	if (tuple_get<4>(r_r) == page_validated) {
		return false;
	}
	tuple_get<4>(r_r) = page_validated;
	tuple_get<0>(r_r) = num_range_calc_value(r_r, tuple_get<0>(r_r), tuple_get<3>(r_r));
	return true;
}

bool num_range_set_as_ratio(NumericRange& r_r, double p_ratio)
{
	double v;
	if (tuple_get<5>(r_r) && tuple_get<1>(r_r) >= 0) {
		double exp_min = tuple_get<1>(r_r) == 0 ? 0.0 : Math::log(tuple_get<1>(r_r)) / Math::log(2.0);
		double exp_max = Math::log(tuple_get<2>(r_r)) / Math::log(2.0);
		v = Math::pow(2.0, exp_min + (exp_max - exp_min) * p_ratio);
	}
	else {
		double percent = (tuple_get<2>(r_r) - tuple_get<1>(r_r)) * p_ratio;
		if (tuple_get<3>(r_r) > 0) {
			double steps = std::round(percent / tuple_get<3>(r_r));
			v = steps * tuple_get<3>(r_r) + tuple_get<1>(r_r);
		}
		else {
			v = percent + tuple_get<1>(r_r);
		}
	}
	v = CLAMP(v, tuple_get<1>(r_r), tuple_get<2>(r_r));
	return num_range_set_value(r_r, v);
}

double num_range_get_as_ratio(const NumericRange& r_r)
{
	if (Math::is_equal_approx(tuple_get<2>(r_r), tuple_get<1>(r_r))) {
		return 1.0;
	}

	if (tuple_get<5>(r_r) && tuple_get<1>(r_r) >= 0) {
		double exp_min = tuple_get<1>(r_r) == 0 ? 0.0 : Math::log(tuple_get<1>(r_r)) / Math::log(2.0);
		double exp_max = Math::log(tuple_get<2>(r_r)) / Math::log(2.0);
		double clamped = CLAMP(tuple_get<0>(r_r), tuple_get<1>(r_r), tuple_get<2>(r_r));
		double v = Math::log(clamped) / Math::log(2.0);
		return CLAMP((v - exp_min) / (exp_max - exp_min), 0.0, 1.0);
	}
	else {
		double clamped = CLAMP(tuple_get<0>(r_r), tuple_get<1>(r_r), tuple_get<2>(r_r));
		return CLAMP((clamped - tuple_get<1>(r_r)) / (tuple_get<2>(r_r) - tuple_get<1>(r_r)), 0.0, 1.0);
	}
}

void num_range_append_configuration_warnings(const NumericRange& r_r, PackedStringArray& r_warnings)
{
	if (tuple_get<5>(r_r) && tuple_get<1>(r_r) < 0) {
		r_warnings.push_back(
			RTR("If \"Exp Edit\" is enabled, \"Min Value\" must be greater or equal to 0."));
	}
}

// ---------------------------------------------------------------------------
// ProgressBar
// ---------------------------------------------------------------------------

class ProgressBar : public Control
{
	bool show_percentage = true;
	bool indeterminate = false;
	bool editor_preview_indeterminate = false;

		Ref<StyleBox> tc_background_style;
		Ref<StyleBox> tc_fill_style;

		Ref<Font> tc_font;
		int tc_font_size = 0;
		Color tc_font_color;
		int tc_font_outline_size = 0;
		Color tc_font_outline_color;

protected:

	double indeterminate_min_speed = 200.0;

public:
	enum FillMode
	{
		FILL_BEGIN_TO_END,
		FILL_END_TO_BEGIN,
		FILL_TOP_TO_BOTTOM,
		FILL_BOTTOM_TO_TOP,
		FILL_MODE_MAX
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

	void set_show_percentage(bool p_visible);
	bool is_percentage_shown() const;

	void set_indeterminate(bool p_indeterminate);
	bool is_indeterminate() const;

	void set_editor_preview_indeterminate(bool p_indeterminate_preview);
	bool is_editor_preview_indeterminate_enabled() const;

	Size2 get_minimum_size() const override;
	PackedStringArray get_configuration_warnings() const override
	{
		PackedStringArray warnings = Control::get_configuration_warnings();
		num_range_append_configuration_warnings(range, warnings);
		return warnings;
	}

	ProgressBar();

private:
	float _indeterminate_fill_progress = 0;

	FillMode mode = FILL_BEGIN_TO_END;
};

Size2 ProgressBar::get_minimum_size() const
{
	Size2 minimum_size = tc_background_style->get_minimum_size();
	minimum_size = minimum_size.max(tc_fill_style->get_minimum_size());
	if (show_percentage) {
		String txt = "100%";
		TextLine tl = TextLine(txt, tc_font, tc_font_size);
		minimum_size.height = MAX(minimum_size.height,
			tc_background_style->get_minimum_size().height + tl.get_size().y);
	}
	else { // this is needed, else the progressbar will collapse
		minimum_size = minimum_size.maxf(1);
	}
	return minimum_size;
}

int ProgressBar::get_fill_mode() { return mode; }

bool ProgressBar::is_percentage_shown() const { return show_percentage; }

bool ProgressBar::is_indeterminate() const { return indeterminate; }

bool ProgressBar::is_editor_preview_indeterminate_enabled() const
{
	return editor_preview_indeterminate;
}

ProgressBar::ProgressBar()
{
	set_v_size_flags(0);
	set_step(0.01);
}

// ---------------------------------------------------------------------------
// VideoStreamPlayer
// ---------------------------------------------------------------------------

class VideoStreamPlayer : public Control
{
	Ref<VideoStreamPlayback> playback;
	Ref<VideoStream> stream;

	int sp_get_channel_count() const;
	bool mix(AudioFrame* p_buffer, int p_frames);

	Ref<Texture2D> texture;
	Size2 texture_size;
	void texture_changed(const Ref<Texture2D>& p_texture);

	AudioRBResampler resampler;
	Vector<AudioFrame> mix_buffer;
	int wait_resampler = 0;
	int wait_resampler_limit = 2;

	bool paused = false;
	bool paused_from_tree = false;
	bool autoplay = false;
	float volume = 1.0;
	float speed_scale = 1.0;
	bool expand = false;
	bool loop = false;
	bool first_frame = false;
	int buffering_ms = 500;
	int audio_track = 0;
	int bus_index = 0;

	String bus;

	void _mix_audio();
	static int _audio_mix_callback(void* p_udata, const float* p_data, int p_frames);
	static void _mix_audios(void* p_self);

protected:
	void _notification(int p_notification);
	VOLTAIRE_NOTIFICATION(VideoStreamPlayer, Control)

public:
	Size2 get_minimum_size() const override;
	void set_expand(bool p_expand);
	bool has_expand() const;

	Ref<Texture2D> get_video_texture() const;

	void set_stream(const Ref<VideoStream>& p_stream);
	Ref<VideoStream> get_stream() const;

	void play();
	void stop();
	bool is_playing() const;

	void set_loop(bool p_loop);
	bool has_loop() const;

	void set_paused(bool p_paused);
	bool is_paused() const;

	void set_volume(float p_vol);
	float get_volume() const;

	void set_volume_db(float p_db);
	float get_volume_db() const;

	void set_speed_scale(float p_speed_scale);
	float get_speed_scale() const;

	String get_stream_name() const;
	double get_stream_length() const;
	double get_stream_position() const;
	void set_stream_position(double p_position);

	void set_autoplay(bool p_enable);
	bool has_autoplay() const;

	void set_audio_track(int p_track);
	int get_audio_track() const;

	void set_buffering_msec(int p_msec);
	int get_buffering_msec() const;

	void set_bus(const String& p_bus);
	String get_bus() const;

	~VideoStreamPlayer();
};

int VideoStreamPlayer::sp_get_channel_count() const
{
	if (playback.is_null()) {
		return 0;
	}

	return playback->get_channels();
}

bool VideoStreamPlayer::mix(AudioFrame* p_buffer, int p_frames)
{
	// Check the amount resampler can really handle.
	// If it cannot, wait "wait_resampler_phase_limit" times.
	// This mechanism contributes to smoother pause/unpause operation.
	if (p_frames <= resampler.get_num_of_ready_frames() || wait_resampler_limit <= wait_resampler) {
		wait_resampler = 0;
		return resampler.mix(p_buffer, p_frames);
	}
	wait_resampler++;
	return false;
}

// Called from main thread (e.g. VideoStreamPlayback::update).
int VideoStreamPlayer::_audio_mix_callback(void* p_udata, const float* p_data, int p_frames)
{
	ERR_FAIL_NULL_V(p_udata, 0);
	ERR_FAIL_NULL_V(p_data, 0);

	VideoStreamPlayer* vp = static_cast<VideoStreamPlayer*>(p_udata);

	int todo = MIN(vp->resampler.get_writer_space(), p_frames);

	float* wb = vp->resampler.get_write_buffer();
	int c = vp->resampler.get_channel_count();

	for (int i = 0; i < todo * c; i++) {
		wb[i] = p_data[i];
	}
	vp->resampler.write(todo);

	return todo;
}

void VideoStreamPlayer::_mix_audios(void* p_self)
{
	ERR_FAIL_NULL(p_self);
	static_cast<VideoStreamPlayer*>(p_self)->_mix_audio();
}

// Called from audio thread
void VideoStreamPlayer::_mix_audio()
{
	if (stream.is_null()) {
		return;
	}
	if (playback.is_null() || !playback->is_playing() || playback->is_paused()) {
		return;
	}

	AudioFrame* buffer = mix_buffer.ptrw();
	int buffer_size = mix_buffer.size();

	// Resample
	if (!mix(buffer, buffer_size)) {
		return;
	}

	AudioFrame vol = AudioFrame(volume, volume);

	int cc = AudioServer::get_channel_count();

	if (cc == 1) {
		AudioFrame* target =
			AudioServer::thread_get_channel_mix_buffer(bus_index, 0);
		ERR_FAIL_NULL(target);

		for (int j = 0; j < buffer_size; j++) {
			target[j] += buffer[j] * vol;
		}

	}
	else {
		AudioFrame* targets[4];

		for (int k = 0; k < cc; k++) {
			targets[k] = AudioServer::thread_get_channel_mix_buffer(bus_index, k);
			ERR_FAIL_NULL(targets[k]);
		}

		for (int j = 0; j < buffer_size; j++) {
			AudioFrame frame = buffer[j] * vol;
			for (int k = 0; k < cc; k++) {
				targets[k][j] += frame;
			}
		}
	}
}

Size2 VideoStreamPlayer::get_minimum_size() const
{
	if (!expand && texture.is_valid()) {
		return texture_size;
	}
	else {
		return Size2();
	}
}

bool VideoStreamPlayer::has_expand() const { return expand; }

void VideoStreamPlayer::set_loop(bool p_loop) { loop = p_loop; }

bool VideoStreamPlayer::has_loop() const { return loop; }

Ref<VideoStream> VideoStreamPlayer::get_stream() const { return stream; }

void VideoStreamPlayer::play()
{
	ERR_FAIL_COND(!is_inside_tree());
	if (playback.is_null()) {
		return;
	}
	playback->play();
	set_process_internal(true);
	first_frame = true;

	if (!can_process()) {
		_notification(NOTIFICATION_PAUSED);
	}
}

void VideoStreamPlayer::stop()
{
	if (!is_inside_tree()) {
		return;
	}
	if (playback.is_null()) {
		return;
	}

	playback->stop();
	resampler.flush();
	set_process_internal(false);
}

bool VideoStreamPlayer::is_playing() const
{
	if (playback.is_null()) {
		return false;
	}

	return playback->is_playing();
}

void VideoStreamPlayer::set_paused(bool p_paused)
{
	if (paused == p_paused) {
		return;
	}

	paused = p_paused;
	if (!p_paused && !can_process()) {
		paused_from_tree = true;
		return;
	}
	else if (p_paused && paused_from_tree) {
		paused_from_tree = false;
		return;
	}

	if (playback.is_valid()) {
		playback->set_paused(p_paused);
		set_process_internal(!p_paused);
	}
}

bool VideoStreamPlayer::is_paused() const { return paused; }

void VideoStreamPlayer::set_buffering_msec(int p_msec) { buffering_ms = p_msec; }

int VideoStreamPlayer::get_buffering_msec() const { return buffering_ms; }

void VideoStreamPlayer::set_audio_track(int p_track)
{
	audio_track = p_track;
	if (stream.is_valid()) {
		stream->set_audio_track(audio_track);
	}
	if (playback.is_valid()) {
		playback->set_audio_track(audio_track);
	}
}

int VideoStreamPlayer::get_audio_track() const { return audio_track; }

void VideoStreamPlayer::set_volume(float p_vol) { volume = p_vol; }

float VideoStreamPlayer::get_volume() const { return volume; }

void VideoStreamPlayer::set_volume_db(float p_db)
{
	if (p_db < -79) {
		set_volume(0);
	}
	else {
		set_volume(Math::db_to_linear(p_db));
	}
}

float VideoStreamPlayer::get_volume_db() const
{
	if (volume == 0) {
		return -80;
	}
	else {
		return Math::linear_to_db(volume);
	}
}

void VideoStreamPlayer::set_speed_scale(float p_speed_scale)
{
	ERR_FAIL_COND(p_speed_scale < 0.0);
	speed_scale = p_speed_scale;
}

float VideoStreamPlayer::get_speed_scale() const { return speed_scale; }

String VideoStreamPlayer::get_stream_name() const
{
	if (stream.is_null()) {
		return "<No Stream>";
	}
	return stream->get_name();
}

double VideoStreamPlayer::get_stream_length() const
{
	if (playback.is_null()) {
		return 0;
	}
	return playback->get_length();
}

double VideoStreamPlayer::get_stream_position() const
{
	if (playback.is_null()) {
		return 0;
	}
	return playback->get_playback_position();
}

void VideoStreamPlayer::set_stream_position(double p_position)
{
	if (playback.is_valid()) {
		resampler.flush();
		playback->seek(p_position);
		first_frame = true;
	}
}

Ref<Texture2D> VideoStreamPlayer::get_video_texture() const
{
	if (playback.is_valid()) {
		return playback->get_texture();
	}

	return Ref<Texture2D>();
}

void VideoStreamPlayer::set_autoplay(bool p_enable) { autoplay = p_enable; }

bool VideoStreamPlayer::has_autoplay() const { return autoplay; }

void VideoStreamPlayer::set_bus(const String& p_bus)
{
	// If audio is active, must lock this.
	AudioServer::lock();
	bus = p_bus;
	AudioServer::unlock();
}

String VideoStreamPlayer::get_bus() const
{
	for (int i = 0; i < AudioServer::get_bus_count(); i++) {
		if (AudioServer::get_bus_name(i) == bus) {
			return bus;
		}
	}
	return SceneString(Master);
}

VideoStreamPlayer::~VideoStreamPlayer()
{
	// Not necessary here, but make in consistent with other "stream_player" classes.
	resampler.clear();
}

void VideoStreamPlayer::_notification(int) {}

// ---------------------------------------------------------------------------
// VirtualJoystick
// ---------------------------------------------------------------------------

class VirtualJoystick : public Control
{
public:
	enum JoystickMode
	{
		JOYSTICK_FIXED,
		JOYSTICK_DYNAMIC,
		JOYSTICK_FOLLOWING,
	};

	enum VisibilityMode
	{
		VISIBILITY_ALWAYS,
		VISIBILITY_WHEN_TOUCHED,
	};

private:
	JoystickMode joystick_mode = JOYSTICK_FIXED;
	float joystick_size = 100.0f;
	float tip_size = 50.0f;
	float deadzone_ratio = 0.0f;
	float clampzone_ratio = 1.0f;
	Vector2 initial_offset_ratio = Vector2(0.5, 0.5);
	String action_left = "ui_left";
	String action_right = "ui_right";
	String action_up = "ui_up";
	String action_down = "ui_down";
	VisibilityMode visibility = VISIBILITY_ALWAYS;

		Ref<StyleBox> tc_normal_joystick;
		Ref<StyleBox> tc_normal_tip;
		Ref<StyleBox> tc_pressed_joystick;
		Ref<StyleBox> tc_pressed_tip;

	bool is_pressed = false;
	bool has_input = false;
	bool has_moved = false;
	Vector2 raw_input_vector;
	Vector2 input_vector;
	bool is_flick_canceled = false;
	int touch_index = -1;

	Vector2 joystick_pos;
	Vector2 tip_pos;

	void _update_joystick(const Vector2& p_pos);
	void _handle_input_actions();
	void _reset();

protected:
	virtual void gui_input(const InputEvent& p_event);
	void _notification(int p_what);
	VOLTAIRE_NOTIFICATION(VirtualJoystick, Control)

public:
	Vector2 get_joystick_position() const;

	void set_joystick_mode(JoystickMode p_mode);
	JoystickMode get_joystick_mode() const;

	void set_joystick_size(float p_size);
	float get_joystick_size() const;

	void set_tip_size(float p_size);
	float get_tip_size() const;

	void set_deadzone_ratio(float p_ratio);
	float get_deadzone_ratio() const;

	void set_clampzone_ratio(float p_ratio);
	float get_clampzone_ratio() const;

	void set_initial_offset_ratio(const Vector2& p_ratio);
	Vector2 get_initial_offset_ratio() const;

	void set_action_left(const String& p_action);
	String get_action_left() const;
	void set_action_right(const String& p_action);
	String get_action_right() const;
	void set_action_up(const String& p_action);
	String get_action_up() const;
	void set_action_down(const String& p_action);
	String get_action_down() const;

	void set_visibility_mode(VisibilityMode p_mode);
	VisibilityMode get_visibility_mode() const;
};

void VirtualJoystick::_notification(int p_what)
{
	switch (p_what) {
	case NOTIFICATION_DRAW: {
		if (!Engine::is_editor_hint() && visibility == VISIBILITY_WHEN_TOUCHED &&
			!is_pressed) {
			return;
		}

		Rect2 rect_joystick = Rect2(joystick_pos - Vector2(0.5, 0.5) * joystick_size,
			Vector2(joystick_size, joystick_size));
		draw_style_box(
			is_pressed ? tc_pressed_joystick.ptr() : tc_normal_joystick.ptr(),
			rect_joystick);

		Rect2 rect_tip = Rect2(tip_pos - Vector2(0.5, 0.5) * tip_size, Vector2(tip_size, tip_size));
		draw_style_box(
			is_pressed ? tc_pressed_tip.ptr() : tc_normal_tip.ptr(), rect_tip);
	} break;

	case NOTIFICATION_ENTER_TREE: {
		joystick_pos = get_size() * initial_offset_ratio;
		tip_pos = joystick_pos;
	} break;

	case NOTIFICATION_RESIZED: {
		_reset();
	} break;
	}
}

void VirtualJoystick::_reset() {}

void VirtualJoystick::_handle_input_actions()
{
	if (input_vector.x >= 0.0f && Input::is_action_pressed(action_left)) {
		Input::action_release(action_left);
	}
	if (input_vector.x <= 0.0f && Input::is_action_pressed(action_right)) {
		Input::action_release(action_right);
	}
	if (input_vector.y >= 0.0f && Input::is_action_pressed(action_up)) {
		Input::action_release(action_up);
	}
	if (input_vector.y <= 0.0f && Input::is_action_pressed(action_down)) {
		Input::action_release(action_down);
	}

	if (input_vector.x < 0.0f) {
		Input::action_press(action_left, -input_vector.x);
	}
	else if (input_vector.x > 0.0f) {
		Input::action_press(action_right, input_vector.x);
	}
	if (input_vector.y < 0.0f) {
		Input::action_press(action_up, -input_vector.y);
	}
	else if (input_vector.y > 0.0f) {
		Input::action_press(action_down, input_vector.y);
	}
}

Vector2 VirtualJoystick::get_joystick_position() const { return joystick_pos; }

void VirtualJoystick::set_joystick_size(float p_size)
{
	if (joystick_size == p_size) {
		return;
	}
	joystick_size = p_size;
	_reset();
}

float VirtualJoystick::get_joystick_size() const { return joystick_size; }

void VirtualJoystick::set_tip_size(float p_size)
{
	if (tip_size == p_size) {
		return;
	}
	tip_size = p_size;
	_reset();
}

float VirtualJoystick::get_tip_size() const { return tip_size; }

float VirtualJoystick::get_deadzone_ratio() const { return deadzone_ratio; }

float VirtualJoystick::get_clampzone_ratio() const { return clampzone_ratio; }

void VirtualJoystick::set_initial_offset_ratio(const Vector2& p_ratio)
{
	if (initial_offset_ratio == p_ratio) {
		return;
	}
	initial_offset_ratio = p_ratio;
	_reset();
}

Vector2 VirtualJoystick::get_initial_offset_ratio() const { return initial_offset_ratio; }

void VirtualJoystick::set_joystick_mode(JoystickMode p_mode) { joystick_mode = p_mode; }

VirtualJoystick::JoystickMode VirtualJoystick::get_joystick_mode() const { return joystick_mode; }

void VirtualJoystick::set_action_left(const String& p_action) { action_left = p_action; }

String VirtualJoystick::get_action_left() const { return action_left; }

void VirtualJoystick::set_action_right(const String& p_action) { action_right = p_action; }

String VirtualJoystick::get_action_right() const { return action_right; }

void VirtualJoystick::set_action_up(const String& p_action) { action_up = p_action; }

String VirtualJoystick::get_action_up() const { return action_up; }

void VirtualJoystick::set_action_down(const String& p_action) { action_down = p_action; }

String VirtualJoystick::get_action_down() const { return action_down; }

void VirtualJoystick::set_visibility_mode(VisibilityMode p_mode) { visibility = p_mode; }

VirtualJoystick::VisibilityMode VirtualJoystick::get_visibility_mode() const { return visibility; }

#include <climits>
#include "servers/display/display_server.hh"
#include "servers/display/display_server.hh"
#include "servers/display/display_server.hh"
#include "servers/display/display_server.hh"
#include "servers/display/display_server.hh"
#include "servers/display/display_server.hh"
#include "servers/display/display_server.hh"
#include "servers/display/display_server.hh"

// ---------------------------------------------------------------------------
// TreeItem
// ---------------------------------------------------------------------------

Size2 TreeItem::Cell::get_icon_size() const
{
	if (icon.is_null()) {
		return Size2();
	}
	if (icon_region == Rect2i()) {
		return icon->get_size();
	}
	else {
		return icon_region.size;
	}
}

void TreeItem::Cell::draw_icon(const RID& p_where, const Point2& p_pos, const Size2& p_size,
	const Rect2i& p_region, const Color& p_color) const
{
	if (icon.is_null()) {
		return;
	}

	Size2i dsize = (p_size == Size2()) ? icon->get_size() : p_size;

	if (p_region == Rect2i()) {
		icon->draw_rect_region(
			p_where, Rect2(p_pos, dsize), Rect2(Point2(), icon->get_size()), p_color);
		if (icon_overlay.is_valid()) {
			Vector2 offset = icon->get_size() - icon_overlay->get_size();
			icon_overlay->draw_rect_region(p_where, Rect2(p_pos + offset, dsize),
				Rect2(Point2(), icon_overlay->get_size()), p_color);
		}
	}
	else {
		icon->draw_rect_region(p_where, Rect2(p_pos, dsize), p_region, p_color);
		if (icon_overlay.is_valid()) {
			icon_overlay->draw_rect_region(p_where, Rect2(p_pos, dsize), p_region, p_color);
		}
	}
}

void TreeItem::_changed_notify(int p_cell)
{
	if (tree) {
		tree->item_changed(p_cell, this);
	}
}

void TreeItem::_changed_notify()
{
	if (tree) {
		tree->item_changed(-1, this);
	}
}

void TreeItem::_cell_selected(int p_cell, bool p_set_as_cursor)
{
	if (tree) {
		tree->item_selected(p_cell, this, p_set_as_cursor);
	}
}

void TreeItem::_cell_deselected(int p_cell)
{
	if (tree) {
		tree->item_deselected(p_cell, this);
	}
}

void TreeItem::set_cell_mode(int p_column, TreeCellMode p_mode)
{
	ERR_FAIL_INDEX(p_column, cells.size());

	if (cells[p_column].mode == p_mode) {
		return;
	}

	Cell& c = cells.write[p_column];
	c.mode = p_mode;
	c.min = 0;
	c.max = 100;
	c.step = 1;
	c.val = 0;
	c.checked = false;
	c.icon = Ref<Texture2D>();
	c.text = "";
	c.dirty = true;
	c.icon_max_w = 0;
	c.cached_minimum_size_dirty = true;

	_changed_notify(p_column);
}

TreeItem::TreeCellMode TreeItem::get_cell_mode(int p_column) const
{
	ERR_FAIL_INDEX_V(p_column, cells.size(), TreeItem::CELL_MODE_STRING);
	return cells[p_column].mode;
}

void TreeItem::set_auto_translate_mode(int p_column, Node::AutoTranslateMode p_mode)
{
	ERR_FAIL_INDEX(p_column, cells.size());

	if (cells[p_column].auto_translate_mode == p_mode) {
		return;
	}

	cells.write[p_column].auto_translate_mode = p_mode;
	cells.write[p_column].dirty = true;
	cells.write[p_column].cached_minimum_size_dirty = true;

	_changed_notify(p_column);
}

Node::AutoTranslateMode TreeItem::get_auto_translate_mode(int p_column) const
{
	ERR_FAIL_INDEX_V(p_column, cells.size(), Node::AUTO_TRANSLATE_MODE_INHERIT);
	return cells[p_column].auto_translate_mode;
}

void TreeItem::set_edit_multiline(int p_column, bool p_multiline)
{
	ERR_FAIL_INDEX(p_column, cells.size());
	cells.write[p_column].edit_multiline = p_multiline;
	_changed_notify(p_column);
}

bool TreeItem::is_edit_multiline(int p_column) const
{
	ERR_FAIL_INDEX_V(p_column, cells.size(), false);
	return cells[p_column].edit_multiline;
}

void TreeItem::set_checked(int p_column, bool p_checked)
{
	ERR_FAIL_INDEX(p_column, cells.size());

	if (cells[p_column].checked == p_checked) {
		return;
	}

	cells.write[p_column].checked = p_checked;
	cells.write[p_column].indeterminate = false;
	cells.write[p_column].cached_minimum_size_dirty = true;

	_changed_notify(p_column);
}

void TreeItem::set_indeterminate(int p_column, bool p_indeterminate)
{
	ERR_FAIL_INDEX(p_column, cells.size());

	// Prevent uncheck if indeterminate set to false twice.
	if (p_indeterminate == cells[p_column].indeterminate) {
		return;
	}

	cells.write[p_column].indeterminate = p_indeterminate;
	cells.write[p_column].checked = false;
	cells.write[p_column].cached_minimum_size_dirty = true;

	_changed_notify(p_column);
}

bool TreeItem::is_checked(int p_column) const
{
	ERR_FAIL_INDEX_V(p_column, cells.size(), false);
	return cells[p_column].checked;
}

bool TreeItem::is_indeterminate(int p_column) const
{
	ERR_FAIL_INDEX_V(p_column, cells.size(), false);
	return cells[p_column].indeterminate;
}

String TreeItem::get_text(int p_column) const
{
	ERR_FAIL_INDEX_V(p_column, cells.size(), "");
	return cells[p_column].text;
}

String TreeItem::get_description(int p_column) const
{
	ERR_FAIL_INDEX_V(p_column, cells.size(), "");
	return cells[p_column].description;
}

void TreeItem::set_text_direction(int p_column, Control::TextDirection p_text_direction)
{
	ERR_FAIL_INDEX(p_column, cells.size());
	ERR_FAIL_COND((int)p_text_direction < -1 || (int)p_text_direction > 3);

	if (cells[p_column].text_direction == p_text_direction) {
		return;
	}

	cells.write[p_column].text_direction = p_text_direction;
	cells.write[p_column].dirty = true;
	_changed_notify(p_column);
	cells.write[p_column].cached_minimum_size_dirty = true;
}

Control::TextDirection TreeItem::get_text_direction(int p_column) const
{
	ERR_FAIL_INDEX_V(p_column, cells.size(), Control::TEXT_DIRECTION_INHERITED);
	return cells[p_column].text_direction;
}

void TreeItem::set_autowrap_mode(int p_column, TextServer::AutowrapMode p_mode)
{
	ERR_FAIL_INDEX(p_column, cells.size());
	ERR_FAIL_COND(p_mode < TextServer::AUTOWRAP_OFF || p_mode > TextServer::AUTOWRAP_WORD_SMART);

	if (cells[p_column].autowrap_mode == p_mode) {
		return;
	}

	cells.write[p_column].autowrap_mode = p_mode;
	cells.write[p_column].dirty = true;
	_changed_notify(p_column);
	cells.write[p_column].cached_minimum_size_dirty = true;
}

TextServer::AutowrapMode TreeItem::get_autowrap_mode(int p_column) const
{
	ERR_FAIL_INDEX_V(p_column, cells.size(), TextServer::AUTOWRAP_OFF);
	return cells[p_column].autowrap_mode;
}

void TreeItem::set_autowrap_trim_flags(int p_column, uint32_t p_flags)
{
	ERR_FAIL_INDEX(p_column, cells.size());

	// Only trim-related flags are valid for this property.
	uint32_t masked_flags = p_flags & TextServer::BREAK_TRIM_MASK;
	if (cells[p_column].autowrap_trim_flags == masked_flags) {
		return;
	}

	cells.write[p_column].autowrap_trim_flags = masked_flags;
	cells.write[p_column].dirty = true;
	_changed_notify(p_column);
	cells.write[p_column].cached_minimum_size_dirty = true;
}

uint32_t TreeItem::get_autowrap_trim_flags(int p_column) const
{
	ERR_FAIL_INDEX_V(p_column, cells.size(),
		TextServer::BREAK_TRIM_START_EDGE_SPACES | TextServer::BREAK_TRIM_END_EDGE_SPACES);
	return cells[p_column].autowrap_trim_flags;
}

void TreeItem::set_text_overrun_behavior(int p_column, TextServer::OverrunBehavior p_behavior)
{
	ERR_FAIL_INDEX(p_column, cells.size());

	if (cells[p_column].text_buf->get_text_overrun_behavior() == p_behavior) {
		return;
	}

	cells.write[p_column].text_buf->set_text_overrun_behavior(p_behavior);
	cells.write[p_column].dirty = true;
	cells.write[p_column].cached_minimum_size_dirty = true;
	_changed_notify(p_column);
}

TextServer::OverrunBehavior TreeItem::get_text_overrun_behavior(int p_column) const
{
	ERR_FAIL_INDEX_V(p_column, cells.size(), TextServer::OVERRUN_TRIM_ELLIPSIS);
	return cells[p_column].text_buf->get_text_overrun_behavior();
}

void TreeItem::set_structured_text_bidi_override(
	int p_column, TextServer::StructuredTextParser p_parser)
{
	ERR_FAIL_INDEX(p_column, cells.size());

	if (cells[p_column].st_parser != p_parser) {
		cells.write[p_column].st_parser = p_parser;
		cells.write[p_column].dirty = true;
		cells.write[p_column].cached_minimum_size_dirty = true;

		_changed_notify(p_column);
	}
}

TextServer::StructuredTextParser TreeItem::get_structured_text_bidi_override(int p_column) const
{
	ERR_FAIL_INDEX_V(p_column, cells.size(), TextServer::STRUCTURED_TEXT_DEFAULT);
	return cells[p_column].st_parser;
}

void TreeItem::set_language(int p_column, const String& p_language)
{
	ERR_FAIL_INDEX(p_column, cells.size());

	if (cells[p_column].language != p_language) {
		cells.write[p_column].language = p_language;
		cells.write[p_column].dirty = true;
		cells.write[p_column].cached_minimum_size_dirty = true;

		_changed_notify(p_column);
	}
}

String TreeItem::get_language(int p_column) const
{
	ERR_FAIL_INDEX_V(p_column, cells.size(), "");
	return cells[p_column].language;
}

void TreeItem::set_suffix(int p_column, String p_suffix)
{
	ERR_FAIL_INDEX(p_column, cells.size());

	if (cells[p_column].suffix == p_suffix) {
		return;
	}

	cells.write[p_column].suffix = p_suffix;
	cells.write[p_column].cached_minimum_size_dirty = true;

	_changed_notify(p_column);
}

String TreeItem::get_suffix(int p_column) const
{
	ERR_FAIL_INDEX_V(p_column, cells.size(), "");
	return cells[p_column].suffix;
}

void TreeItem::set_icon(int p_column, const Ref<Texture2D>& p_icon)
{
	ERR_FAIL_INDEX(p_column, cells.size());

	if (cells[p_column].icon == p_icon) {
		return;
	}

	cells.write[p_column].icon = p_icon;
	cells.write[p_column].cached_minimum_size_dirty = true;

	_changed_notify(p_column);
}

Ref<Texture2D> TreeItem::get_icon(int p_column) const
{
	ERR_FAIL_INDEX_V(p_column, cells.size(), Ref<Texture2D>());
	return cells[p_column].icon;
}

void TreeItem::set_icon_overlay(int p_column, const Ref<Texture2D>& p_icon_overlay)
{
	ERR_FAIL_INDEX(p_column, cells.size());

	if (cells[p_column].icon_overlay == p_icon_overlay) {
		return;
	}

	cells.write[p_column].icon_overlay = p_icon_overlay;
	cells.write[p_column].cached_minimum_size_dirty = true;

	_changed_notify(p_column);
}

Ref<Texture2D> TreeItem::get_icon_overlay(int p_column) const
{
	ERR_FAIL_INDEX_V(p_column, cells.size(), Ref<Texture2D>());
	return cells[p_column].icon_overlay;
}

void TreeItem::set_icon_region(int p_column, const Rect2& p_icon_region)
{
	ERR_FAIL_INDEX(p_column, cells.size());

	if (cells[p_column].icon_region == p_icon_region) {
		return;
	}

	cells.write[p_column].icon_region = p_icon_region;
	cells.write[p_column].cached_minimum_size_dirty = true;

	_changed_notify(p_column);
}

Rect2 TreeItem::get_icon_region(int p_column) const
{
	ERR_FAIL_INDEX_V(p_column, cells.size(), Rect2());
	return cells[p_column].icon_region;
}

void TreeItem::set_icon_modulate(int p_column, const Color& p_modulate)
{
	ERR_FAIL_INDEX(p_column, cells.size());

	if (cells[p_column].icon_color == p_modulate) {
		return;
	}

	cells.write[p_column].icon_color = p_modulate;
	_changed_notify(p_column);
}

Color TreeItem::get_icon_modulate(int p_column) const
{
	ERR_FAIL_INDEX_V(p_column, cells.size(), Color());
	return cells[p_column].icon_color;
}

void TreeItem::set_icon_max_width(int p_column, int p_max)
{
	ERR_FAIL_INDEX(p_column, cells.size());

	if (cells[p_column].icon_max_w == p_max) {
		return;
	}

	cells.write[p_column].icon_max_w = p_max;
	cells.write[p_column].cached_minimum_size_dirty = true;

	_changed_notify(p_column);
}

int TreeItem::get_icon_max_width(int p_column) const
{
	ERR_FAIL_INDEX_V(p_column, cells.size(), 0);
	return cells[p_column].icon_max_w;
}

void TreeItem::set_range(int p_column, double p_value)
{
	ERR_FAIL_INDEX(p_column, cells.size());
	if (cells[p_column].step > 0) {
		p_value = Math::snapped(p_value, cells[p_column].step);
	}
	if (p_value < cells[p_column].min) {
		p_value = cells[p_column].min;
	}
	if (p_value > cells[p_column].max) {
		p_value = cells[p_column].max;
	}

	if (cells[p_column].val == p_value) {
		return;
	}

	cells.write[p_column].val = p_value;
	cells.write[p_column].dirty = true;
	_changed_notify(p_column);
}

double TreeItem::get_range(int p_column) const
{
	ERR_FAIL_INDEX_V(p_column, cells.size(), 0);
	return cells[p_column].val;
}

bool TreeItem::is_range_exponential(int p_column) const
{
	ERR_FAIL_INDEX_V(p_column, cells.size(), false);
	return cells[p_column].expr;
}

void TreeItem::set_range_config(int p_column, double p_min, double p_max, double p_step, bool p_exp)
{
	ERR_FAIL_INDEX(p_column, cells.size());

	if (cells[p_column].min == p_min && cells[p_column].max == p_max &&
		cells[p_column].step == p_step && cells[p_column].expr == p_exp) {
		return;
	}

	cells.write[p_column].min = p_min;
	cells.write[p_column].max = p_max;
	cells.write[p_column].step = p_step;
	cells.write[p_column].expr = p_exp;
	_changed_notify(p_column);
}

void TreeItem::get_range_config(int p_column, double& r_min, double& r_max, double& r_step) const
{
	ERR_FAIL_INDEX(p_column, cells.size());
	r_min = cells[p_column].min;
	r_max = cells[p_column].max;
	r_step = cells[p_column].step;
}

void TreeItem::set_collapsed(bool p_collapsed) {}

bool TreeItem::is_collapsed() { return collapsed; }

void TreeItem::set_collapsed_recursive(bool p_collapsed)
{
	if (!tree) {
		return;
	}

	set_collapsed(p_collapsed);

	TreeItem* child = get_first_child();
	while (child) {
		child->set_collapsed_recursive(p_collapsed);
		child = child->get_next();
	}
}

bool TreeItem::_is_any_collapsed(bool p_only_visible)
{
	TreeItem* child = get_first_child();

	// Check on children directly first (avoid recursing if possible).
	while (child) {
		if (child->get_first_child() && child->is_collapsed() &&
			(!p_only_visible || (child->is_visible() && child->get_visible_child_count()))) {
			return true;
		}
		child = child->get_next();
	}

	child = get_first_child();

	// Otherwise recurse on children.
	while (child) {
		if (child->get_first_child() &&
			(!p_only_visible || (child->is_visible() && child->get_visible_child_count())) &&
			child->_is_any_collapsed(p_only_visible)) {
			return true;
		}
		child = child->get_next();
	}

	return false;
}

bool TreeItem::is_any_collapsed(bool p_only_visible)
{
	if (p_only_visible && !is_visible_in_tree()) {
		return false;
	}

	// Collapsed if this is collapsed and it has children (only considers visible if only visible is
	// set).
	if (is_collapsed() && get_first_child() && (!p_only_visible || get_visible_child_count())) {
		return true;
	}

	return _is_any_collapsed(p_only_visible);
}

void TreeItem::set_visible(bool p_visible) {}

bool TreeItem::is_visible() { return visible; }

bool TreeItem::is_visible_in_tree() const { return visible && parent_visible_in_tree; }

void TreeItem::_handle_visibility_changed(bool p_visible)
{
	TreeItem* child = get_first_child();
	while (child) {
		child->_propagate_visibility_changed(p_visible);
		child = child->get_next();
	}
}

void TreeItem::_propagate_visibility_changed(bool p_parent_visible_in_tree)
{
	parent_visible_in_tree = p_parent_visible_in_tree;
	_handle_visibility_changed(p_parent_visible_in_tree);
}

void TreeItem::uncollapse_tree()
{
	TreeItem* t = this;
	while (t) {
		t->set_collapsed(false);
		t = t->parent;
	}
}

void TreeItem::set_custom_minimum_height(int p_height)
{
	if (custom_min_height == p_height) {
		return;
	}

	custom_min_height = p_height;

	for (Cell& c : cells) {
		c.cached_minimum_size_dirty = true;
	}

	_changed_notify();
}

int TreeItem::get_custom_minimum_height() const { return custom_min_height; }

void TreeItem::set_custom_stylebox(int p_column, const Ref<StyleBox>& p_stylebox)
{
	ERR_FAIL_INDEX(p_column, cells.size());
	cells.write[p_column].custom_stylebox = p_stylebox;
	_changed_notify(p_column);
}

Ref<StyleBox> TreeItem::get_custom_stylebox(int p_column) const
{
	ERR_FAIL_INDEX_V(p_column, cells.size(), Ref<StyleBox>());
	return cells[p_column].custom_stylebox;
}

void TreeItem::add_child(TreeItem* p_item)
{
	ERR_FAIL_NULL(p_item);
	ERR_FAIL_COND(p_item->tree);
	ERR_FAIL_COND(p_item->parent);

	p_item->_change_tree(tree);
	p_item->parent = this;
	p_item->parent_visible_in_tree = is_visible_in_tree();
	p_item->_handle_visibility_changed(p_item->parent_visible_in_tree);

	if (last_child) {
		last_child->next = p_item;
		p_item->prev = last_child;
	}
	else {
		first_child = p_item;
	}
	last_child = p_item;

	if (!children_cache.is_empty()) {
		children_cache.push_back(p_item);
	}

	validate_cache();
}

void TreeItem::remove_child(TreeItem* p_item)
{
	ERR_FAIL_NULL(p_item);
	ERR_FAIL_COND(p_item->parent != this);

	p_item->_unlink_from_tree();
	p_item->_change_tree(nullptr);
	p_item->prev = nullptr;
	p_item->next = nullptr;
	p_item->parent = nullptr;

	validate_cache();
}

Tree* TreeItem::get_tree() const { return tree; }

TreeItem* TreeItem::get_next() const { return next; }

TreeItem* TreeItem::get_prev()
{
	if (prev) {
		return prev;
	}

	if (!parent || parent->first_child == this) {
		return nullptr;
	}
	// This is an edge case.
	TreeItem* l_prev = parent->first_child;
	while (l_prev && l_prev->next != this) {
		l_prev = l_prev->next;
	}

	prev = l_prev;

	return prev;
}

TreeItem* TreeItem::get_parent() const { return parent; }

TreeItem* TreeItem::get_first_child() const { return first_child; }

TreeItem* TreeItem::get_last_child() const { return last_child; }

TreeItem* TreeItem::_get_prev_in_tree(bool p_wrap, bool p_include_invisible)
{
	TreeItem* current = this;

	TreeItem* prev_item = current->get_prev();

	if (!prev_item) {
		current = current->parent;
		if (!current || (current == tree->root && tree->hide_root)) {
			if (!p_wrap) {
				return nullptr;
			}
			// Wrap around to the last visible item.
			current = this;
			TreeItem* temp = get_next_visible();
			while (temp) {
				current = temp;
				temp = temp->get_next_visible();
			}
		}
	}
	else {
		current = prev_item;
		while ((!current->collapsed || p_include_invisible) && current->last_child) {
			current = current->last_child;
		}
	}

	return current;
}

TreeItem* TreeItem::get_prev_visible(bool p_wrap)
{
	TreeItem* loop = this;
	TreeItem* prev_item = _get_prev_in_tree(p_wrap);
	while (prev_item && !prev_item->is_visible_in_tree()) {
		prev_item = prev_item->_get_prev_in_tree(p_wrap);
		if (prev_item == loop) {
			// Check that we haven't looped all the way around to the start.
			prev_item = nullptr;
			break;
		}
	}
	return prev_item;
}

TreeItem* TreeItem::_get_next_in_tree(bool p_wrap, bool p_include_invisible)
{
	TreeItem* current = this;

	if ((!current->collapsed || p_include_invisible) && current->first_child) {
		current = current->first_child;

	}
	else if (current->next) {
		current = current->next;
	}
	else {
		while (current && !current->next) {
			current = current->parent;
		}

		if (!current) {
			if (p_wrap) {
				return tree->root;
			}
			else {
				return nullptr;
			}
		}
		else {
			current = current->next;
		}
	}

	return current;
}

TreeItem* TreeItem::get_next_visible(bool p_wrap)
{
	TreeItem* loop = this;
	TreeItem* next_item = _get_next_in_tree(p_wrap);
	while (next_item && !next_item->is_visible_in_tree()) {
		next_item = next_item->_get_next_in_tree(p_wrap);
		if (next_item == loop) {
			// Check that we haven't looped all the way around to the start.
			next_item = nullptr;
			break;
		}
	}
	return next_item;
}

TreeItem* TreeItem::get_prev_in_tree(bool p_wrap)
{
	TreeItem* prev_item = _get_prev_in_tree(p_wrap, true);
	return prev_item;
}

TreeItem* TreeItem::get_next_in_tree(bool p_wrap)
{
	TreeItem* next_item = _get_next_in_tree(p_wrap, true);
	return next_item;
}

TreeItem* TreeItem::get_child(int p_index)
{
	_create_children_cache();

	if (p_index < 0) {
		p_index += children_cache.size();
	}
	ERR_FAIL_INDEX_V(p_index, (int)children_cache.size(), nullptr);

	return children_cache[p_index];
}

int TreeItem::get_visible_child_count()
{
	_create_children_cache();
	int visible_count = 0;
	for (uint32_t i = 0; i < children_cache.size(); i++) {
		if (children_cache[i]->is_visible()) {
			visible_count += 1;
		}
	}
	return visible_count;
}

int TreeItem::get_child_count()
{
	_create_children_cache();
	return children_cache.size();
}

Vector<TreeItem*> TreeItem::get_children()
{
	// Don't need to explicitly create children cache, because get_child_count creates it.
	int size = get_child_count();
	Vector<TreeItem*> vec;
	vec.resize(size);
	for (int i = 0; i < size; i++) {
		vec.write[i] = children_cache[i];
	}
	return vec;
}

void TreeItem::clear_children()
{
	TreeItem* c = first_child;
	while (c) {
		TreeItem* aux = c;
		c = c->get_next();
		aux->parent = nullptr; // So it won't try to recursively auto-remove from me in here.
		memdelete(aux);
	}

	first_child = nullptr;
	last_child = nullptr;
	children_cache.clear();
}

int TreeItem::get_index()
{
	int idx = 0;
	TreeItem* c = this;

	while (c) {
		c = c->get_prev();
		idx++;
	}
	return idx - 1;
}

#ifdef DEV_ENABLED
void TreeItem::validate_cache() const
{
	if (!parent || parent->children_cache.is_empty()) {
		return;
	}
	TreeItem* scan = parent->first_child;
	uint32_t index = 0;
	while (scan) {
		DEV_ASSERT(parent->children_cache[index] == scan);
		++index;
		scan = scan->get_next();
	}
	DEV_ASSERT(index == parent->children_cache.size());
}
#endif

void TreeItem::set_selectable(int p_column, bool p_selectable)
{
	ERR_FAIL_INDEX(p_column, cells.size());
	cells.write[p_column].selectable = p_selectable;
}

bool TreeItem::is_selectable(int p_column) const
{
	ERR_FAIL_INDEX_V(p_column, cells.size(), false);
	return cells[p_column].selectable;
}

bool TreeItem::is_selected(int p_column)
{
	ERR_FAIL_INDEX_V(p_column, cells.size(), false);
	return cells[p_column].selectable && cells[p_column].selected;
}

bool TreeItem::is_any_column_selected() const
{
	for (const Cell& cell : cells) {
		if (cell.selectable && cell.selected) {
			return true;
		}
	}
	return false;
}

void TreeItem::select(int p_column, bool p_set_as_cursor)
{
	ERR_FAIL_INDEX(p_column, cells.size());
	_cell_selected(p_column, p_set_as_cursor);
}

void TreeItem::deselect(int p_column)
{
	ERR_FAIL_INDEX(p_column, cells.size());
	_cell_deselected(p_column);
}

void TreeItem::clear_buttons()
{
	int i = 0;
	for (Cell& cell : cells) {
		if (!cell.buttons.is_empty()) {
			for (Cell::Button& btn : cell.buttons) {
				if (tuple_get<0>(btn).is_valid()) {
					AccessibilityServer::free_element(
						tuple_get<0>(btn));
				}
			}
			cell.buttons.clear();
			cell.cached_minimum_size_dirty = true;
			_changed_notify(i);
		}
		++i;
	}
}

int TreeItem::get_button_count(int p_column) const
{
	ERR_FAIL_INDEX_V(p_column, cells.size(), -1);
	return cells[p_column].buttons.size();
}

Ref<Texture2D> TreeItem::get_button(int p_column, int p_index) const
{
	ERR_FAIL_INDEX_V(p_column, cells.size(), Ref<Texture2D>());
	ERR_FAIL_INDEX_V(p_index, cells[p_column].buttons.size(), Ref<Texture2D>());
	return tuple_get<3>(cells[p_column].buttons[p_index]);
}

String TreeItem::get_button_tooltip_text(int p_column, int p_index) const
{
	ERR_FAIL_INDEX_V(p_column, cells.size(), String());
	ERR_FAIL_INDEX_V(p_index, cells[p_column].buttons.size(), String());
	return tuple_get<5>(cells[p_column].buttons[p_index]);
}

int TreeItem::get_button_id(int p_column, int p_index) const
{
	ERR_FAIL_INDEX_V(p_column, cells.size(), -1);
	ERR_FAIL_INDEX_V(p_index, cells[p_column].buttons.size(), -1);
	return tuple_get<1>(cells[p_column].buttons[p_index]);
}

int TreeItem::get_button_by_id(int p_column, int p_id) const
{
	ERR_FAIL_INDEX_V(p_column, cells.size(), -1);
	for (int i = 0; i < cells[p_column].buttons.size(); i++) {
		if (tuple_get<1>(cells[p_column].buttons[i]) == p_id) {
			return i;
		}
	}

	return -1;
}

Color TreeItem::get_button_color(int p_column, int p_index) const
{
	ERR_FAIL_INDEX_V(p_column, cells.size(), Color());
	ERR_FAIL_INDEX_V(p_index, cells[p_column].buttons.size(), Color());
	return tuple_get<4>(cells[p_column].buttons[p_index]);
}

void TreeItem::set_button_tooltip_text(int p_column, int p_index, const String& p_tooltip)
{
	ERR_FAIL_INDEX(p_column, cells.size());
	if (p_index < 0) {
		p_index += cells[p_column].buttons.size();
	}

	ERR_FAIL_INDEX(p_index, cells[p_column].buttons.size());
	tuple_get<5>(cells.write[p_column].buttons.write[p_index]) = p_tooltip;

	_changed_notify(p_column);
}

void TreeItem::set_button(int p_column, int p_index, const Ref<Texture2D>& p_button)
{
	ERR_FAIL_COND(p_button.is_null());
	ERR_FAIL_INDEX(p_column, cells.size());
	if (p_index < 0) {
		p_index += cells[p_column].buttons.size();
	}
	ERR_FAIL_INDEX(p_index, cells[p_column].buttons.size());

	if (tuple_get<3>(cells[p_column].buttons[p_index]) == p_button) {
		return;
	}

	tuple_get<3>(cells.write[p_column].buttons.write[p_index]) = p_button;
	cells.write[p_column].cached_minimum_size_dirty = true;

	_changed_notify(p_column);
}

void TreeItem::set_button_color(int p_column, int p_index, const Color& p_color)
{
	ERR_FAIL_INDEX(p_column, cells.size());
	if (p_index < 0) {
		p_index += cells[p_column].buttons.size();
	}
	ERR_FAIL_INDEX(p_index, cells[p_column].buttons.size());

	if (tuple_get<4>(cells[p_column].buttons[p_index]) == p_color) {
		return;
	}

	tuple_get<4>(cells.write[p_column].buttons.write[p_index]) = p_color;
	_changed_notify(p_column);
}

void TreeItem::set_button_disabled(int p_column, int p_index, bool p_disabled)
{
	ERR_FAIL_INDEX(p_column, cells.size());
	if (p_index < 0) {
		p_index += cells[p_column].buttons.size();
	}
	ERR_FAIL_INDEX(p_index, cells[p_column].buttons.size());

	if (tuple_get<2>(cells[p_column].buttons[p_index]) == p_disabled) {
		return;
	}

	tuple_get<2>(cells.write[p_column].buttons.write[p_index]) = p_disabled;
	cells.write[p_column].cached_minimum_size_dirty = true;

	_changed_notify(p_column);
}

bool TreeItem::is_button_disabled(int p_column, int p_index) const
{
	ERR_FAIL_INDEX_V(p_column, cells.size(), false);
	ERR_FAIL_INDEX_V(p_index, cells[p_column].buttons.size(), false);

	return tuple_get<2>(cells[p_column].buttons[p_index]);
}

void TreeItem::set_editable(int p_column, bool p_editable)
{
	ERR_FAIL_INDEX(p_column, cells.size());

	if (cells[p_column].editable == p_editable) {
		return;
	}

	cells.write[p_column].editable = p_editable;
	cells.write[p_column].cached_minimum_size_dirty = true;

	_changed_notify(p_column);
}

bool TreeItem::is_editable(int p_column)
{
	ERR_FAIL_INDEX_V(p_column, cells.size(), false);
	return cells[p_column].editable;
}

void TreeItem::set_custom_color(int p_column, const Color& p_color)
{
	ERR_FAIL_INDEX(p_column, cells.size());

	if (cells[p_column].custom_color && cells[p_column].color == p_color) {
		return;
	}

	cells.write[p_column].custom_color = true;
	cells.write[p_column].color = p_color;
	_changed_notify(p_column);
}

Color TreeItem::get_custom_color(int p_column) const
{
	ERR_FAIL_INDEX_V(p_column, cells.size(), Color());
	if (!cells[p_column].custom_color) {
		return Color();
	}
	return cells[p_column].color;
}

void TreeItem::clear_custom_color(int p_column)
{
	ERR_FAIL_INDEX(p_column, cells.size());
	cells.write[p_column].custom_color = false;
	cells.write[p_column].color = Color();
	_changed_notify(p_column);
}

void TreeItem::set_custom_font(int p_column, const Ref<Font>& p_font)
{
	ERR_FAIL_INDEX(p_column, cells.size());

	if (cells[p_column].custom_font == p_font) {
		return;
	}

	cells.write[p_column].custom_font = p_font;
	cells.write[p_column].cached_minimum_size_dirty = true;

	_changed_notify(p_column);
}

Ref<Font> TreeItem::get_custom_font(int p_column) const
{
	ERR_FAIL_INDEX_V(p_column, cells.size(), Ref<Font>());
	return cells[p_column].custom_font;
}

void TreeItem::set_custom_font_size(int p_column, int p_font_size)
{
	ERR_FAIL_INDEX(p_column, cells.size());

	if (cells[p_column].custom_font_size == p_font_size) {
		return;
	}

	cells.write[p_column].custom_font_size = p_font_size;
	cells.write[p_column].cached_minimum_size_dirty = true;

	_changed_notify(p_column);
}

int TreeItem::get_custom_font_size(int p_column) const
{
	ERR_FAIL_INDEX_V(p_column, cells.size(), -1);
	return cells[p_column].custom_font_size;
}

void TreeItem::set_tooltip_text(int p_column, const String& p_tooltip)
{
	ERR_FAIL_INDEX(p_column, cells.size());
	cells.write[p_column].tooltip = p_tooltip;
}

String TreeItem::get_tooltip_text(int p_column) const
{
	ERR_FAIL_INDEX_V(p_column, cells.size(), "");
	return cells[p_column].tooltip;
}

void TreeItem::set_custom_bg_color(int p_column, const Color& p_color, bool p_bg_outline)
{
	ERR_FAIL_INDEX(p_column, cells.size());

	if (cells[p_column].custom_bg_color && cells[p_column].custom_bg_outline == p_bg_outline &&
		cells[p_column].bg_color == p_color) {
		return;
	}

	cells.write[p_column].custom_bg_color = true;
	cells.write[p_column].custom_bg_outline = p_bg_outline;
	cells.write[p_column].bg_color = p_color;
	_changed_notify(p_column);
}

void TreeItem::clear_custom_bg_color(int p_column)
{
	ERR_FAIL_INDEX(p_column, cells.size());
	cells.write[p_column].custom_bg_color = false;
	cells.write[p_column].bg_color = Color();
	_changed_notify(p_column);
}

Color TreeItem::get_custom_bg_color(int p_column) const
{
	ERR_FAIL_INDEX_V(p_column, cells.size(), Color());
	if (!cells[p_column].custom_bg_color) {
		return Color();
	}
	return cells[p_column].bg_color;
}

void TreeItem::set_custom_as_button(int p_column, bool p_button)
{
	ERR_FAIL_INDEX(p_column, cells.size());

	if (cells[p_column].custom_button == p_button) {
		return;
	}

	cells.write[p_column].custom_button = p_button;
	cells.write[p_column].cached_minimum_size_dirty = true;

	_changed_notify(p_column);
}

bool TreeItem::is_custom_set_as_button(int p_column) const
{
	ERR_FAIL_INDEX_V(p_column, cells.size(), false);
	return cells[p_column].custom_button;
}

void TreeItem::set_text_alignment(int p_column, HorizontalAlignment p_alignment)
{
	ERR_FAIL_INDEX(p_column, cells.size());

	if (cells[p_column].text_alignment == p_alignment) {
		return;
	}

	cells.write[p_column].text_alignment = p_alignment;
	cells.write[p_column].cached_minimum_size_dirty = true;

	_changed_notify(p_column);
}

HorizontalAlignment TreeItem::get_text_alignment(int p_column) const
{
	ERR_FAIL_INDEX_V(p_column, cells.size(), HORIZONTAL_ALIGNMENT_LEFT);
	return cells[p_column].text_alignment;
}

void TreeItem::set_expand_right(int p_column, bool p_enable)
{
	ERR_FAIL_INDEX(p_column, cells.size());

	if (cells[p_column].expand_right == p_enable) {
		return;
	}

	cells.write[p_column].expand_right = p_enable;
	cells.write[p_column].cached_minimum_size_dirty = true;

	_changed_notify(p_column);
}

bool TreeItem::get_expand_right(int p_column) const
{
	ERR_FAIL_INDEX_V(p_column, cells.size(), false);
	return cells[p_column].expand_right;
}

void TreeItem::set_disable_folding(bool p_disable)
{
	if (disable_folding == p_disable) {
		return;
	}

	disable_folding = p_disable;

	for (Cell& c : cells) {
		c.cached_minimum_size_dirty = true;
	}

	_changed_notify(0);
}

bool TreeItem::is_folding_disabled() const { return disable_folding; }

void TreeItem::set_accept_children(bool p_allowed) { accepts_children = p_allowed; }

bool TreeItem::is_accepting_children() const { return accepts_children; }

Size2 TreeItem::get_minimum_size(int p_column)
{
	ERR_FAIL_INDEX_V(p_column, cells.size(), Size2());
	Tree* parent_tree = get_tree();
	ERR_FAIL_NULL_V(parent_tree, Size2());

	const TreeItem::Cell& cell = cells[p_column];

	if (cell.cached_minimum_size_dirty || cell.text_buf->is_dirty() || cell.dirty) {
		Size2 size = Size2(parent_tree->tc_inner_item_margin_left +
							   parent_tree->tc_inner_item_margin_right,
			parent_tree->tc_inner_item_margin_top +
				parent_tree->tc_inner_item_margin_bottom);
		int content_height = size.height;

		// Text.
		if (!cell.text.is_empty()) {
			if (cell.dirty) {
				parent_tree->update_item_cell(this, p_column);
			}
			Size2 text_size = cell.text_buf->get_size();
			if (get_text_overrun_behavior(p_column) == TextServer::OVERRUN_NO_TRIMMING) {
				size.width += text_size.width;
			}
			content_height = MAX(content_height, text_size.height);
		}

		// Icon.
		if (cell.mode == CELL_MODE_CHECK) {
			Size2i check_size = parent_tree->tc_checked->get_size();
			size.width += check_size.width + parent_tree->tc_h_separation;
			content_height = MAX(content_height, check_size.height);
		}
		else if (cell.mode == CELL_MODE_RANGE) {
			Ref<Texture2D> icon = cell.text.is_empty() ? parent_tree->tc_updown
													   : parent_tree->tc_select_arrow;
			Size2i icon_size = icon->get_size();
			size.width += icon_size.width + parent_tree->tc_h_separation;
			content_height = MAX(content_height, icon_size.height);
		}
		if (cell.icon.is_valid()) {
			Size2i icon_size = parent_tree->_get_cell_icon_size(cell);
			size.width += icon_size.width + parent_tree->tc_icon_h_separation;
			content_height = MAX(content_height, icon_size.height);
		}

		// Buttons.
		for (int i = 0; i < cell.buttons.size(); i++) {
			Ref<Texture2D> texture = tuple_get<3>(cell.buttons[i]);
			if (texture.is_valid()) {
				Size2 button_size = texture->get_size();
				button_size.width +=
					parent_tree->tc_button_pressed->get_minimum_size().width;
				size.width += button_size.width + parent_tree->tc_button_margin;
				content_height = MAX(content_height, button_size.height);
			}
		}

		size.height += content_height;
		cells.write[p_column].cached_minimum_size = size;
		cells.write[p_column].cached_minimum_size_dirty = false;
	}

	return cell.cached_minimum_size;
}

TreeItem::TreeItem(Tree* p_tree) { tree = p_tree; }

TreeItem::~TreeItem()
{
	_unlink_from_tree();
	_change_tree(nullptr);

	validate_cache();
	prev = nullptr;
	clear_children();
}

void TreeItem::propagate_check(int p_column, bool p_emit_signal) {}

void TreeItem::_change_tree(Tree*) {}

void TreeItem::set_as_cursor(int) {}

void TreeItem::move_before(TreeItem*) {}

void TreeItem::move_after(TreeItem*) {}

TreeItem* TreeItem::create_child(int) {}

#ifndef DISABLE_DEPRECATED

void TreeItem::_select_bind_compat_119367(int p_column) { select(p_column, true); }

void TreeItem::_bind_compatibility_methods() {}

#endif // DISABLE_DEPRECATED

// ---------------------------------------------------------------------------
// Tree
// ---------------------------------------------------------------------------

void Tree::_update_theme_item_cache()
{
	Control::_update_theme_item_cache();

	tc_base_scale = get_theme_default_base_scale();
}

Size2 Tree::_get_cell_icon_size(const TreeItem::Cell& p_cell) const
{
	Size2i icon_size = p_cell.get_icon_size();

	int max_width = 0;
	if (tc_icon_max_width > 0) {
		max_width = tc_icon_max_width;
	}
	if (p_cell.icon_max_w > 0 && (max_width == 0 || p_cell.icon_max_w < max_width)) {
		max_width = p_cell.icon_max_w;
	}

	if (max_width > 0 && icon_size.width > max_width) {
		icon_size.height = icon_size.height * max_width / icon_size.width;
		icon_size.width = max_width;
	}

	return icon_size;
}

int Tree::compute_item_height(TreeItem* p_item) const
{
	if ((p_item == root && hide_root) || !p_item->is_visible_in_tree()) {
		return 0;
	}

	ERR_FAIL_COND_V(tc_font.is_null(), 0);
	int height = 0;

	for (int i = 0; i < columns.size(); i++) {
		height = MAX(height, p_item->get_minimum_size(i).y);
	}
	int font_height = cache_font_height != -1 ? cache_font_height
											  : tc_font->get_height(tc_font_size);
	int item_min_height = MAX(font_height, p_item->get_custom_minimum_height());
	if (height < item_min_height) {
		height = item_min_height;
	}

	height += tc_v_separation;

	return height;
}

int Tree::get_item_height(TreeItem* p_item) const
{
	if (!p_item->is_visible_in_tree()) {
		return 0;
	}
	int height = compute_item_height(p_item);
	height += tc_v_separation;

	if (!p_item->collapsed) { // If not collapsed, check the children.

		TreeItem* c = p_item->first_child;

		while (c) {
			height += get_item_height(c);

			c = c->next;
		}
	}

	return height;
}

Point2i Tree::convert_rtl_position(const Point2i& p_pos, int p_width) const
{
	if (cache_rtl) {
		return Point2i(get_size().width - p_pos.x - p_width, p_pos.y);
	}
	return p_pos;
}

Point2 Tree::convert_rtl_position(const Point2& p_pos, int p_width) const
{
	if (cache_rtl) {
		return Point2(get_size().width - p_pos.x - p_width, p_pos.y);
	}
	return p_pos;
}

Rect2i Tree::convert_rtl_rect(const Rect2i& p_rect) const
{
	if (cache_rtl) {
		return Rect2i(
			Point2i(get_size().width - p_rect.position.x - p_rect.size.x, p_rect.position.y),
			p_rect.size);
	}
	return p_rect;
}

void Tree::draw_item_rect(const TreeItem::Cell& p_cell, const Rect2i& p_rect, const Color& p_color,
	const Color& p_icon_color, int p_ol_size, const Color& p_ol_color, const RID& p_ci) const
{
	ERR_FAIL_COND(tc_font.is_null());

	Rect2i rect = p_rect;
	Size2 ts = p_cell.text_buf->get_size();
	bool rtl = is_layout_rtl();

	Size2i icon_size;
	if (p_cell.icon.is_valid()) {
		icon_size = _get_cell_icon_size(p_cell);
	}

	int displayed_width = 0;
	if (p_cell.icon.is_valid()) {
		displayed_width =
			MIN(displayed_width + icon_size.width + tc_icon_h_separation, rect.size.width);
	}
	if (displayed_width + ts.width > rect.size.width) {
		ts.width = rect.size.width - displayed_width;
	}
	displayed_width += ts.width;

	int empty_width = rect.size.width - displayed_width;

	switch (p_cell.text_alignment) {
	case HORIZONTAL_ALIGNMENT_FILL:
	case HORIZONTAL_ALIGNMENT_LEFT: {
		if (rtl) {
			rect.position.x += empty_width;
		}
	} break;
	case HORIZONTAL_ALIGNMENT_CENTER:
		rect.position.x += empty_width / 2;
		break;
	case HORIZONTAL_ALIGNMENT_RIGHT:
		if (!rtl) {
			rect.position.x += empty_width;
		}
		break;
	}

	RID ci = p_ci;

	if (rtl) {
		if (ts.width > 0) {
			Point2 draw_pos = rect.position;
			draw_pos.y += Math::floor((rect.size.y - p_cell.text_buf->get_size().y) * 0.5);
			if (p_ol_size > 0 && p_ol_color.a > 0) {
				p_cell.text_buf->draw_outline(ci, draw_pos, p_ol_size, p_ol_color);
			}
			p_cell.text_buf->draw(ci, draw_pos, p_color);
		}
		rect.position.x += ts.width + tc_icon_h_separation;
	}

	if (p_cell.icon.is_valid()) {
		Point2 icon_pos =
			rect.position + Size2i(0, Math::floor((real_t)(rect.size.y - icon_size.y) / 2));
		Rect2i icon_region = (p_cell.icon_region == Rect2i())
								 ? Rect2i(Point2(), p_cell.icon->get_size())
								 : p_cell.icon_region;
		if (icon_size.width > rect.size.width) {
			icon_region.size.width = icon_region.size.width * rect.size.width / icon_size.width;
			icon_size.width = rect.size.width;
		}
		p_cell.draw_icon(ci, icon_pos, icon_size, icon_region, p_icon_color);
		rect.position.x += icon_size.x + tc_icon_h_separation;
	}

	if (!rtl && ts.width > 0) {
		Point2 draw_pos = rect.position;
		draw_pos.y += Math::floor((rect.size.y - p_cell.text_buf->get_size().y) * 0.5);
		if (p_ol_size > 0 && p_ol_color.a > 0) {
			p_cell.text_buf->draw_outline(ci, draw_pos, p_ol_size, p_ol_color);
		}
		p_cell.text_buf->draw(ci, draw_pos, p_color);
	}
}

void Tree::update_item_cache(TreeItem* p_item) const
{
	for (int i = 0; i < p_item->cells.size(); i++) {
		update_item_cell(p_item, i);
	}

	TreeItem* c = p_item->first_child;
	while (c) {
		update_item_cache(c);
		c = c->next;
	}
}

int Tree::_count_selected_items(TreeItem* p_from) const
{
	int count = 0;
	for (int i = 0; i < columns.size(); i++) {
		if (p_from->is_selected(i)) {
			count++;
		}
	}

	for (TreeItem* c = p_from->get_first_child(); c; c = c->get_next()) {
		count += _count_selected_items(c);
	}

	return count;
}

bool Tree::_is_branch_selected(TreeItem* p_from) const
{
	if (p_from->is_any_column_selected()) {
		return true;
	}

	TreeItem* child_item = p_from->get_first_child();
	while (child_item) {
		if (_is_branch_selected(child_item)) {
			return true;
		}
		child_item = child_item->get_next();
	}

	return false;
}

bool Tree::_is_sibling_branch_selected(TreeItem* p_from) const
{
	TreeItem* sibling_item = p_from->get_next();
	while (sibling_item) {
		if (_is_branch_selected(sibling_item)) {
			return true;
		}
		sibling_item = sibling_item->get_next();
	}

	return false;
}

Rect2 Tree::search_item_rect(TreeItem* p_from, TreeItem* p_item) { return Rect2(); }

void Tree::_text_editor_popup_modal_close()
{
	if (popup_edit_committed) {
		return; // Already processed by `LineEdit` / `TextEdit` commit.
	}

	if (popup_editor->get_hide_reason() == Popup::HIDE_REASON_CANCELED) {
		return; // ESC pressed, app focus lost, or forced close from code.
	}

	if (value_editor && value_editor->has_point(value_editor->get_local_mouse_position())) {
		return;
	}

	if (!popup_edited_item) {
		return;
	}

	if (popup_edited_item->is_edit_multiline(popup_edited_item_col) &&
		popup_edited_item->get_cell_mode(popup_edited_item_col) == TreeItem::CELL_MODE_STRING) {
		_apply_multiline_edit();
	}
	else {
		_line_editor_submit(line_editor->get_text());
	}
}

void Tree::_text_editor_gui_input(const InputEvent& p_event)
{
	if (popup_edit_committed) {
		return; // Already processed by `_text_editor_popup_modal_close`.
	}

	if (popup_editor->get_hide_reason() == Popup::HIDE_REASON_CANCELED) {
		return; // ESC pressed, app focus lost, or forced close from code.
	}

	if (p_event.is_action_pressed("ui_text_newline_blank", true)) {
		accept_event();
	}
	else if (p_event.is_action_pressed("ui_text_newline")) {
		bool hide_focus = !text_editor->has_focus(true);
		popup_edit_committed = true; // End edit popup processing.
		popup_editor->hide();
		_apply_multiline_edit(hide_focus);
		accept_event();
	}
}

void Tree::_update_popup_menu(const TreeItem::Cell& p_cell)
{
	if (popup_menu == nullptr) {
		popup_menu = memnew(Viewport(Viewport::VIEWPORT_POPUP_MENU));
		popup_menu->set_shrink_width(false);
		popup_menu->hide();
		add_child(popup_menu, false, INTERNAL_MODE_FRONT);
	}
}

bool Tree::_scroll(bool p_horizontal, float p_pages)
{
	ScrollBar* scroll = p_horizontal ? (ScrollBar*)h_scroll : (ScrollBar*)v_scroll;

	double prev_value = scroll->get_value();
	scroll->set_value(scroll->get_value() + scroll->get_page() * p_pages);

	bool scroll_happened = scroll->get_value() != prev_value;
	if (scroll_happened) {
		_determine_hovered_item();
	}
	return scroll_happened;
}

Rect2 Tree::_get_scrollbar_layout_rect() const
{
	const Size2 control_size = get_size();
	const Ref<StyleBox> background = tc_panel_style;

	// This is the background stylebox's content rect.
	const real_t width =
		control_size.x - background->get_margin(SIDE_LEFT) - background->get_margin(SIDE_RIGHT);
	const real_t height =
		control_size.y - background->get_margin(SIDE_TOP) - background->get_margin(SIDE_BOTTOM);
	const Rect2 content_rect = Rect2(background->get_offset(), Size2(width, height));

	// Use the stylebox's margins by default. Can be overridden by `scrollbar_margin_*`.
	const real_t top = tc_scrollbar_margin_top < 0 ? content_rect.get_position().y
															: tc_scrollbar_margin_top;
	const real_t right = tc_scrollbar_margin_right < 0
							 ? content_rect.get_end().x
							 : (control_size.x - tc_scrollbar_margin_right);
	const real_t bottom = tc_scrollbar_margin_bottom < 0
							  ? content_rect.get_end().y
							  : (control_size.y - tc_scrollbar_margin_bottom);
	const real_t left = tc_scrollbar_margin_left < 0 ? content_rect.get_position().x
															  : tc_scrollbar_margin_left;

	return Rect2(left, top, right - left, bottom - top);
}

Rect2 Tree::_get_content_rect() const
{
	const Size2 control_size = get_size();
	const Ref<StyleBox> background = tc_panel_style;

	// This is the background stylebox's content rect.
	const real_t width =
		control_size.x - background->get_margin(SIDE_LEFT) - background->get_margin(SIDE_RIGHT);
	const real_t height =
		control_size.y - background->get_margin(SIDE_TOP) - background->get_margin(SIDE_BOTTOM);
	const Rect2 content_rect = Rect2(background->get_offset(), Size2(width, height));

	// Scrollbars won't affect Tree's content rect if they're not visible or placed inside the
	// stylebox margin area.
	const real_t v_size =
		v_scroll->is_visible()
			? (v_scroll->get_bound_minimum_size().x + tc_scrollbar_h_separation)
			: 0;
	const real_t h_size =
		h_scroll->is_visible()
			? (h_scroll->get_bound_minimum_size().y + tc_scrollbar_v_separation)
			: 0;
	const Point2 scroll_begin = _get_scrollbar_layout_rect().get_end() - Vector2(v_size, h_size);
	const Size2 offset = (content_rect.get_end() - scroll_begin).maxf(0);

	return content_rect.grow_individual(0, 0, -offset.x, -offset.y);
}

void Tree::_incr_search_as_needed(const InputEvent& p_event_key)
{
	if (p_event_key.type == InputEventType::KEY && !get_viewport()->is_input_handled()) {
		_do_incr_search(String::chr(p_event_key.key.unicode));
	}
}

void Tree::_on_dropping_unfold_timer_timeout()
{
	if (enable_drag_unfolding && drop_mode_over &&
		(drop_mode_section == 0 || drop_mode_section == 2)) {
		drop_mode_over->set_collapsed(false);
	}
}

void Tree::_reset_drop_mode_over()
{
	drop_mode_over = nullptr;
	if (!dropping_unfold_timer->is_stopped()) {
		dropping_unfold_timer->stop();
	}
}

void Tree::_queue_update_hovered_item()
{
	if (hovered_update_queued) {
		return;
	}
	hovered_update_queued = true;
}

Rect2 Tree::_get_item_focus_rect(const TreeItem* p_item) const
{
	Rect2 rect;
	if (select_mode == SELECT_ROW) {
		rect = p_item->cells[selected_col].focus_rect;
	}
	else {
		rect = p_item->focus_rect;
	}
	return rect;
}

bool Tree::is_editing() { return popup_editor->is_visible(); }

void Tree::set_editor_selection(
	int p_from_line, int p_to_line, int p_from_column, int p_to_column, int p_caret)
{
	if (p_from_column == -1 || p_to_column == -1) {
		line_editor->select(p_from_line, p_to_line);
	}
	else {
		text_editor->select(p_from_line, p_from_column, p_to_line, p_to_column, p_caret);
	}
}

Size2 Tree::get_internal_min_size() const
{
	Size2i size;
	if (root) {
		size.height += get_item_height(root);
	}
	for (int i = 0; i < columns.size(); i++) {
		size.width += get_column_minimum_width(i);
	}

	return size;
}

int Tree::_get_title_button_height() const
{
	ERR_FAIL_COND_V(tc_tb_font.is_null() || tc_title_button.is_null(), 0);
	int h = 0;
	if (show_column_titles) {
		for (int i = 0; i < columns.size(); i++) {
			h = MAX(h, tuple_get<9>(columns[i])->get_size().y +
						   tc_title_button->get_minimum_size().height);
		}
	}
	return h;
}

void Tree::_check_item_accessibility(
	TreeItem* p_item, PackedStringArray& r_warnings, int& r_row) const
{
	for (int i = 0; i < p_item->cells.size(); i++) {
		const TreeItem::Cell& cell = p_item->cells[i];
		if (cell.description.strip_edges().is_empty() && cell.text.strip_edges().is_empty()) {
			r_warnings.push_back(vformat(
				RTR("Cell %d x %d: either text or alternative text must not be empty."), r_row, i));
		}
		for (int j = 0; j < cell.buttons.size(); j++) {
			if (tuple_get<6>(cell.buttons[j]).strip_edges().is_empty()) {
				r_warnings.push_back(vformat(
					RTR("Button %d in %d x %d: alternative text must not be empty."), j, r_row, i));
			}
		}
	}
	r_row++;

	// Children.
	if (!p_item->collapsed) {
		TreeItem* c = p_item->first_child;
		while (c) {
			_check_item_accessibility(c, r_warnings, r_row);
			c = c->next;
		}
	}
}

PackedStringArray Tree::get_accessibility_configuration_warnings() const
{
	PackedStringArray warnings = Control::get_accessibility_configuration_warnings();

	if (root) {
		int row = 1;
		_check_item_accessibility(root, warnings, row);
	}

	return warnings;
}

RID Tree::get_focused_accessibility_element() const
{
	if (selected_item) {
		if (selected_col >= 0) {
			if (selected_button >= 0) {
				return tuple_get<0>(selected_item->cells[selected_col]
					.buttons[selected_button]);
			}
			else {
				return selected_item->cells[selected_col].accessibility_cell_element;
			}
		}
		else {
			return selected_item->accessibility_row_element;
		}
	}
	else {
		return get_accessibility_element();
	}
}

void Tree::_accessibility_clean_info(TreeItem* p_item)
{
	p_item->accessibility_row_element = RID();
	for (TreeItem::Cell& cell : p_item->cells) {
		cell.accessibility_cell_element = RID();
		for (TreeItem::Cell::Button& btn : cell.buttons) {
			tuple_get<0>(btn) = RID();
		}
	}

	// Children.
	TreeItem* c = p_item->first_child;
	while (c) {
		_accessibility_clean_info(c);
		c = c->next;
	}
}

void Tree::_accessibility_update_item(Point2& r_ofs, TreeItem* p_item, int& r_row, int p_level)
{
	// Row.
	if ((p_item != root || !hide_root) && p_item->is_visible()) {
		if (p_item->accessibility_row_element.is_null()) {
			p_item->accessibility_row_element =
				AccessibilityServer::create_sub_element(
					accessibility_scroll_element,
					AccessibilityServerEnums::AccessibilityRole::ROLE_TREE_ITEM);
			p_item->accessibility_row_dirty = true;
		}

		AccessibilityServer::update_set_table_row_index(
			p_item->accessibility_row_element, r_row);
		AccessibilityServer::update_set_list_item_level(
			p_item->accessibility_row_element, p_level);
		AccessibilityServer::update_set_list_item_expanded(
			p_item->accessibility_row_element, !p_item->collapsed);
		AccessibilityServer::update_set_flag(p_item->accessibility_row_element,
			AccessibilityServerEnums::AccessibilityFlags::FLAG_HIDDEN,
			!(p_item->visible && !p_item->parent_visible_in_tree));

		AccessibilityServer::update_set_list_item_selected(
			p_item->accessibility_row_element, selected_item == p_item);
		if (p_item == root && is_root_hidden()) {
			AccessibilityServer::update_set_flag(p_item->accessibility_row_element,
				AccessibilityServerEnums::AccessibilityFlags::FLAG_HIDDEN, true);
		}
		Transform2D row_xform;
		row_xform.set_origin(r_ofs);
		AccessibilityServer::update_set_transform(
			p_item->accessibility_row_element, row_xform);

		Size2 item_size = Size2(get_size().width, compute_item_height(p_item));
		AccessibilityServer::update_set_bounds(
			p_item->accessibility_row_element, Rect2(Vector2(), item_size));

		if (p_item->accessibility_row_dirty) {
			// Cells.
			int col_offset = 0;
			for (int i = 0; i < p_item->cells.size(); i++) {
				TreeItem::Cell& cell = p_item->cells.write[i];

				if (cell.accessibility_cell_element.is_null()) {
					cell.accessibility_cell_element =
						AccessibilityServer::create_sub_element(
							p_item->accessibility_row_element,
							AccessibilityServerEnums::AccessibilityRole::ROLE_CELL);
				}

				float cw = get_column_width(i);

				AccessibilityServer::update_set_table_cell_position(
					cell.accessibility_cell_element, r_row, i);
				AccessibilityServer::update_set_list_item_selected(
					cell.accessibility_cell_element, cell.selected);
				if (cell.description.is_empty()) {
					AccessibilityServer::update_set_name(
						cell.accessibility_cell_element, cell.xl_text);
				}
				else {
					AccessibilityServer::update_set_name(
						cell.accessibility_cell_element, cell.description);
				}

				AccessibilityServer::update_set_text_align(
					cell.accessibility_cell_element, cell.text_alignment);
				AccessibilityServer::update_set_flag(
					cell.accessibility_cell_element,
					AccessibilityServerEnums::AccessibilityFlags::FLAG_HIDDEN,
					!(p_item->visible && !p_item->parent_visible_in_tree));
				AccessibilityServer::update_set_flag(
					cell.accessibility_cell_element,
					AccessibilityServerEnums::AccessibilityFlags::FLAG_READONLY, !cell.editable);
				AccessibilityServer::update_set_tooltip(
					cell.accessibility_cell_element, cell.tooltip);
				switch (cell.mode) {
				case TreeItem::CELL_MODE_STRING: {
					AccessibilityServer::update_set_value(
						cell.accessibility_cell_element, cell.xl_text);
				} break;
				case TreeItem::CELL_MODE_CHECK: {
					AccessibilityServer::update_set_checked(
						cell.accessibility_cell_element, cell.checked);
				} break;
				case TreeItem::CELL_MODE_RANGE: {
					AccessibilityServer::update_set_num_value(
						cell.accessibility_cell_element, cell.val);
					AccessibilityServer::update_set_num_range(
						cell.accessibility_cell_element, cell.min, cell.max);
					if (cell.step > 0) {
						AccessibilityServer::update_set_num_step(
							cell.accessibility_cell_element, cell.step);
					}
					else {
						AccessibilityServer::update_set_num_step(
							cell.accessibility_cell_element, 1);
					}
				} break;
				case TreeItem::CELL_MODE_ICON: {
					// NOP
				} break;
				case TreeItem::CELL_MODE_CUSTOM: {
				} break;
				}
				AccessibilityServer::update_set_background_color(
					cell.accessibility_cell_element, cell.color);
				AccessibilityServer::update_set_foreground_color(
					cell.accessibility_cell_element, cell.bg_color);

				AccessibilityServer::update_set_bounds(
					cell.accessibility_cell_element,
					Rect2(Point2(col_offset, 0), Size2(cw, item_size.y)));

				Vector2 ofst = Vector2(col_offset + cw, 0);
				for (int j = cell.buttons.size() - 1; j >= 0; j--) {
					if (tuple_get<0>(cell.buttons[j]).is_null()) {
						tuple_get<0>(cell.buttons.write[j]) =
							AccessibilityServer::create_sub_element(
								cell.accessibility_cell_element,
								AccessibilityServerEnums::AccessibilityRole::ROLE_BUTTON);
					}

					AccessibilityServer::update_set_flag(
						tuple_get<0>(cell.buttons[j]),
						AccessibilityServerEnums::AccessibilityFlags::FLAG_DISABLED,
						tuple_get<2>(cell.buttons[j]));
					AccessibilityServer::update_set_tooltip(
						tuple_get<0>(cell.buttons[j]), tuple_get<5>(cell.buttons[j]));
					if (tuple_get<6>(cell.buttons[j]).is_empty()) {
						AccessibilityServer::update_set_name(
							tuple_get<0>(cell.buttons[j]), tuple_get<5>(cell.buttons[j]));
					}
					else {
						AccessibilityServer::update_set_name(
							tuple_get<0>(cell.buttons[j]),
							tuple_get<6>(cell.buttons[j]));
					}

					Ref<Texture2D> b = tuple_get<3>(cell.buttons[j]);
					Size2 b_size = b->get_size() + tc_button_pressed->get_minimum_size();
					ofst.x -= b_size.x;

					AccessibilityServer::update_set_bounds(
						tuple_get<0>(cell.buttons[j]), Rect2(ofst, b_size));
				}
				col_offset += cw;
			}
		}

		r_ofs.y += item_size.y;
		r_ofs.y += tc_v_separation;

		p_item->accessibility_row_dirty = false;
		r_row++;
	}

	// Children.
	if (!p_item->collapsed) {
		TreeItem* c = p_item->first_child;
		while (c) {
			_accessibility_update_item(r_ofs, c, r_row, p_level + 1);
			c = c->next;
		}
	}
}

void Tree::set_self_modulate(const Color& p_self_modulate)
{
	if (get_self_modulate() == p_self_modulate) {
		return;
	}

	CanvasItem::set_self_modulate(p_self_modulate);
	Renderer::canvas_item_set_self_modulate(header_ci, p_self_modulate);
	Renderer::canvas_item_set_self_modulate(last_sticky_ci, p_self_modulate);
	Renderer::canvas_item_set_self_modulate(content_ci, p_self_modulate);
	Renderer::canvas_item_set_self_modulate(custom_ci, p_self_modulate);
	Renderer::canvas_item_set_self_modulate(stylebox_ci, p_self_modulate);
}

void Tree::_update_all()
{
	cache_font_height = tc_font->get_height(tc_font_size);
	for (int i = 0; i < columns.size(); i++) {
		update_column(i);
	}
	if (root) {
		update_item_cache(root);
	}
}

Size2 Tree::get_minimum_size() const
{
	Vector2 min_size = Vector2(0, _get_title_button_height());

	if (tc_panel_style.is_valid()) {
		min_size += tc_panel_style->get_minimum_size();
	}

	Vector2 content_min_size = get_internal_min_size();
	if (h_scroll_enabled) {
		content_min_size.x = 0;
		min_size.y += h_scroll->get_bound_minimum_size().height;
	}
	if (v_scroll_enabled) {
		min_size.x += v_scroll->get_bound_minimum_size().width;
		content_min_size.y = 0;
	}

	return min_size + content_min_size;
}

TreeItem* Tree::create_item(TreeItem* p_parent, int p_index)
{
	ERR_FAIL_COND_V_MSG(
		blocked > 0, nullptr, "The tree cannot create items during mouse selection events.");

	TreeItem* ti = nullptr;

	if (p_parent) {
		ERR_FAIL_COND_V_MSG(
			p_parent->tree != this, nullptr, "A different tree owns the given parent");
		ti = p_parent->create_child(p_index);
	}
	else {
		if (!root) {
			// No root exists, make the given item the new root.
			ti = memnew(TreeItem(this));
			ERR_FAIL_NULL_V(ti, nullptr);
			ti->cells.resize(columns.size());
			ti->is_root = true;
			root = ti;
		}
		else {
			// Root exists, append or insert to root.
			ti = create_item(root, p_index);
		}
	}
	_queue_update_hovered_item();
	queue_accessibility_update();
	return ti;
}

TreeItem* Tree::get_root() const { return root; }

TreeItem* Tree::get_last_item() const
{
	TreeItem* last = root;
	while (last && last->last_child && !last->collapsed) {
		last = last->last_child;
	}

	return last;
}

void Tree::set_select_mode(SelectMode p_mode) { select_mode = p_mode; }

Tree::SelectMode Tree::get_select_mode() const { return select_mode; }

bool Tree::is_anything_selected() { return (selected_item != nullptr); }

bool Tree::is_root_hidden() const { return hide_root; }

bool Tree::is_column_expanding(int p_column) const
{
	ERR_FAIL_INDEX_V(p_column, columns.size(), false);

	return tuple_get<3>(columns[p_column]);
}

int Tree::get_column_expand_ratio(int p_column) const
{
	ERR_FAIL_INDEX_V(p_column, columns.size(), 1);

	return tuple_get<2>(columns[p_column]);
}

bool Tree::is_column_clipping_content(int p_column) const
{
	ERR_FAIL_INDEX_V(p_column, columns.size(), false);

	return tuple_get<4>(columns[p_column]);
}

TreeItem* Tree::get_selected() const { return selected_item; }

void Tree::set_selected(TreeItem* p_item, int p_column)
{
	ERR_FAIL_INDEX(p_column, columns.size());
	ERR_FAIL_NULL(p_item);
	ERR_FAIL_COND_MSG(p_item->get_tree() != this,
		"The provided TreeItem does not belong to this Tree. Ensure that the TreeItem is a part of "
		"the Tree before setting it as selected.");

	select_single_item(p_item, get_root(), p_column);
}

int Tree::get_selected_column() const { return selected_col; }

TreeItem* Tree::get_edited() const { return edited_item; }

int Tree::get_edited_column() const { return edited_col; }

TreeItem* Tree::get_next_selected(TreeItem* p_item)
{
	if (!root) {
		return nullptr;
	}

	while (true) {
		if (!p_item) {
			p_item = root;
		}
		else {
			if (p_item->first_child) {
				p_item = p_item->first_child;

			}
			else if (p_item->next) {
				p_item = p_item->next;
			}
			else {
				while (!p_item->next) {
					p_item = p_item->parent;
					if (p_item == nullptr) {
						return nullptr;
					}
				}

				p_item = p_item->next;
			}
		}

		for (int i = 0; i < columns.size(); i++) {
			if (p_item->cells[i].selected) {
				return p_item;
			}
		}
	}

	return nullptr;
}

int Tree::get_column_minimum_width(int p_column) const
{
	ERR_FAIL_INDEX_V(p_column, columns.size(), -1);

	if (tuple_get<13>(columns[p_column])) {
		// Use the custom minimum width.
		int min_width = tuple_get<1>(columns[p_column]);

		// Check if the visible title of the column is wider.
		if (show_column_titles) {
			const float padding = tc_title_button->get_margin(SIDE_LEFT) +
								  tc_title_button->get_margin(SIDE_RIGHT);
			min_width = MAX(tc_font
									->get_string_size(tuple_get<7>(columns[p_column]),
										HORIZONTAL_ALIGNMENT_LEFT, -1, tc_font_size)
									.width +
								padding,
				min_width);
		}

		if (root && !tuple_get<4>(columns[p_column])) {
			int depth = 1;

			TreeItem* last = nullptr;
			TreeItem* first = hide_root ? root->get_next_visible() : root;
			for (TreeItem* item = first; item; last = item, item = item->get_next_visible()) {
				// Get column indentation.
				int indent;
				if (p_column == 0) {
					if (last) {
						if (item->parent == last) {
							depth += 1;
						}
						else if (item->parent != last->parent) {
							depth = hide_root ? 0 : 1;
							for (TreeItem* iter = item->parent; iter; iter = iter->parent) {
								depth += 1;
							}
						}
					}
					indent = tc_item_margin * depth;
				}
				else {
					indent = tc_h_separation;
				}

				// Get the item minimum size.
				Size2 item_size = item->get_minimum_size(p_column);
				item_size.width += indent;

				// Check if the item is wider.
				min_width = MAX(min_width, item_size.width);
			}
		}

		tuple_get<12>(const_cast<Vector<ColumnInfo>&>(columns).write[p_column]) = min_width;
		tuple_get<13>(const_cast<Vector<ColumnInfo>&>(columns).write[p_column]) = false;
	}

	return tuple_get<12>(columns[p_column]);
}

int Tree::get_column_width(int p_column) const
{
	ERR_FAIL_INDEX_V(p_column, columns.size(), -1);

	int column_width = get_column_minimum_width(p_column);

	if (tuple_get<3>(columns[p_column])) {
		int expand_area = _get_content_rect().size.width;
		int expanding_total = 0;

		for (int i = 0; i < columns.size(); i++) {
			expand_area -= get_column_minimum_width(i);
			if (tuple_get<3>(columns[i])) {
				expanding_total += tuple_get<2>(columns[i]);
			}
		}

		if (expand_area >= expanding_total && expanding_total > 0) {
			column_width += expand_area * tuple_get<2>(columns[p_column]) / expanding_total;
		}
	}

	return column_width;
}

void Tree::propagate_set_columns(TreeItem* p_item)
{
	p_item->cells.resize(columns.size());
	p_item->accessibility_row_dirty = true;
	for (TreeItem::Cell& cell : p_item->cells) {
		if (cell.accessibility_cell_element.is_valid()) {
			AccessibilityServer::free_element(cell.accessibility_cell_element);
			cell.accessibility_cell_element = RID();
		}
		for (TreeItem::Cell::Button& btn : cell.buttons) {
			if (tuple_get<0>(btn).is_valid()) {
				AccessibilityServer::free_element(
					tuple_get<0>(btn));
				tuple_get<0>(btn) = RID();
			}
		}
	}

	TreeItem* c = p_item->get_first_child();
	while (c) {
		propagate_set_columns(c);
		c = c->next;
	}
}

int Tree::get_columns() const { return columns.size(); }

Rect2 Tree::get_custom_popup_rect() const { return custom_popup_rect; }

int Tree::get_item_offset(TreeItem* p_item) const
{
	TreeItem* it = root;
	int ofs = _get_title_button_height();
	if (!it) {
		return 0;
	}

	while (true) {
		if (it == p_item) {
			return ofs;
		}

		if ((it != root || !hide_root) && it->is_visible_in_tree()) {
			ofs += compute_item_height(it);
			ofs += tc_v_separation;
		}

		if (it->first_child && !it->collapsed) {
			it = it->first_child;

		}
		else if (it->next) {
			it = it->next;
		}
		else {
			while (!it->next) {
				it = it->parent;
				if (it == nullptr) {
					return 0;
				}
			}

			it = it->next;
		}
	}

	return -1; // Not found.
}

void Tree::ensure_cursor_is_visible()
{
	if (!is_inside_tree()) {
		return;
	}
	if (!selected_item || (selected_col == -1)) {
		return; // Nothing under cursor.
	}

	// Note: Code below similar to `Tree::scroll_to_item()`, in case of bug fix both.
	const Size2 area_size = _get_content_rect().size;

	double delta_v = 0;
	int y_offset = get_item_offset(selected_item);
	if (y_offset != -1) {
		const int tbh = _get_title_button_height();
		y_offset -= tbh;

		bool selected_is_sticky = false;
		for (TreeItem* item : sticky_list) {
			if (selected_item == item) {
				y_offset -= item->sticky_offset.y;
				selected_is_sticky = true;
				break;
			}
		}

		if (!selected_is_sticky) {
			y_offset -= sticky_stack_end;
		}

		const int cell_h = compute_item_height(selected_item) + tc_v_separation;
		int screen_h = area_size.height - tbh - sticky_stack_end;

		if (cell_h > screen_h) { // Screen size is too small, maybe it was not resized yet.
			delta_v = y_offset - v_scroll->get_value();
			v_scroll->set_value(y_offset);
		}
		else if (y_offset + cell_h > v_scroll->get_value() + screen_h) {
			delta_v = y_offset - screen_h + cell_h - v_scroll->get_value();
			scroll_pending++;
		}
		else if (y_offset < v_scroll->get_value()) {
			delta_v = y_offset - v_scroll->get_value();
			v_scroll->set_value(y_offset);
		}
	}

	double delta_h = 0;
	if (select_mode != SELECT_ROW) { // Cursor always at column 0 in this mode.
		int x_offset = 0;
		for (int i = 0; i < selected_col; i++) {
			x_offset += get_column_width(i);
		}

		const int cell_w = get_column_width(selected_col);
		const int screen_w = area_size.width;

		if (cell_w > screen_w) {
			delta_h = x_offset - h_scroll->get_value();
			scroll_pending++;
			h_scroll->set_value(x_offset);
		}
		else if (x_offset + cell_w > h_scroll->get_value() + screen_w) {
			delta_h = x_offset - screen_w + cell_w - h_scroll->get_value();
			scroll_pending++;
		}
		else if (x_offset < h_scroll->get_value()) {
			delta_h = x_offset - h_scroll->get_value();
			h_scroll->set_value(x_offset);
		}
	}

	// Move focus_rect.
	if (select_mode == SELECT_ROW) {
		Rect2 r = selected_item->cells[selected_col].focus_rect;
		r.position -= Vector2(delta_h, delta_v);
		selected_item->cells.write[selected_col].focus_rect = r;
	}
	else {
		Rect2 r = selected_item->focus_rect;
		r.position -= Vector2(delta_h, delta_v);
		selected_item->focus_rect = r;
	}

	queue_accessibility_update();
}

int Tree::get_pressed_button() const { return pressed_button; }

Rect2 Tree::get_item_rect(TreeItem* p_item, int p_column, int p_button) const
{
	ERR_FAIL_NULL_V(p_item, Rect2());
	ERR_FAIL_COND_V(p_item->tree != this, Rect2());
	if (p_column != -1) {
		ERR_FAIL_INDEX_V(p_column, columns.size(), Rect2());
	}
	if (p_button != -1) {
		ERR_FAIL_COND_V(p_column == -1, Rect2()); // Pass a column if you want to pass a button.
		ERR_FAIL_INDEX_V(p_button, p_item->cells[p_column].buttons.size(), Rect2());
	}

	int ofs = get_item_offset(p_item);
	int height = compute_item_height(p_item) + tc_v_separation;
	Rect2 r;
	r.position.y = ofs - tc_offset.y + tc_panel_style->get_offset().y;
	r.size.height = height;
	bool rtl = is_layout_rtl();
	const Rect2 content_rect = _get_content_rect();

	if (p_column == -1) {
		r.position.x = 0;
		r.size.x = get_size().width;
	}
	else {
		int accum = 0;
		for (int i = 0; i < p_column; i++) {
			accum += get_column_width(i);
		}
		r.position.x =
			(rtl) ? get_size().x - (accum - tc_offset.x) - get_column_width(p_column) -
						tc_panel_style->get_margin(SIDE_LEFT)
				  : accum - tc_offset.x + tc_panel_style->get_margin(SIDE_LEFT);
		r.size.x = get_column_width(p_column);
		if (p_button != -1) {
			// RTL direction support for button rect is different due to buttons not
			// having same behavior as they do in LTR when tree is scrolled.
			const TreeItem::Cell& c = p_item->cells[p_column];
			Vector2 ofst =
				Vector2(r.position.x + r.size.x + tc_button_margin, r.position.y);

			// Compute total width of buttons block including spacings.
			int buttons_width = 0;
			for (int j = c.buttons.size() - 1; j >= 0; j--) {
				Ref<Texture2D> b = tuple_get<3>(c.buttons[j]);
				Size2 size = b->get_size() + tc_button_pressed->get_minimum_size();
				buttons_width += size.width + tc_button_margin;
			}
			for (int j = c.buttons.size() - 1; j >= 0; j--) {
				Ref<Texture2D> b = tuple_get<3>(c.buttons[j]);
				Size2 size = b->get_size() + tc_button_pressed->get_minimum_size();
				ofst.x -= size.x + tc_button_margin;

				if (rtl) {
					if (j == p_button) {
						return Rect2(r.position, Size2(size.x, r.size.y));
					}
					r.position.x += size.x + tc_button_margin;
					continue;
				}

				if (j == p_button) {
					float content_rect_end_x = content_rect.position.x + content_rect.size.width;
					if (r.position.x + r.size.x < content_rect_end_x) {
						return Rect2(ofst, Size2(size.x, r.size.y));
					}
					// Button block can be outside of `content_rect`.
					if (content_rect_end_x - (r.position.x + tc_h_separation) <
						buttons_width) {
						return Rect2(
							r.position +
								Point2(tc_h_separation +
										   (buttons_width - ((r.position.x + r.size.x) - ofst.x)),
									0),
							Size2(size.x, r.size.y));
					}

					return Rect2(ofst - Vector2((r.position.x + r.size.x) - content_rect_end_x, 0),
						Size2(size.x, r.size.y));
				}
			}
		}
	}

	return r;
}

bool Tree::are_column_titles_visible() const { return show_column_titles; }

String Tree::get_column_title(int p_column) const
{
	ERR_FAIL_INDEX_V(p_column, columns.size(), "");
	return tuple_get<6>(columns[p_column]);
}

void Tree::set_column_title_tooltip_text(int p_column, const String& p_tooltip)
{
	ERR_FAIL_INDEX(p_column, columns.size());
	tuple_get<5>(columns.write[p_column]) = p_tooltip;
}

String Tree::get_column_title_tooltip_text(int p_column) const
{
	ERR_FAIL_INDEX_V(p_column, columns.size(), "");
	return tuple_get<5>(columns[p_column]);
}

HorizontalAlignment Tree::get_column_title_alignment(int p_column) const
{
	ERR_FAIL_INDEX_V(p_column, columns.size(), HorizontalAlignment::HORIZONTAL_ALIGNMENT_CENTER);
	return tuple_get<8>(columns[p_column]);
}

Control::TextDirection Tree::get_column_title_direction(int p_column) const
{
	ERR_FAIL_INDEX_V(p_column, columns.size(), TEXT_DIRECTION_INHERITED);
	return tuple_get<11>(columns[p_column]);
}

String Tree::get_column_title_language(int p_column) const
{
	ERR_FAIL_INDEX_V(p_column, columns.size(), "");
	return tuple_get<10>(columns[p_column]);
}

Point2 Tree::get_scroll() const
{
	Point2 ofs;
	if (h_scroll->is_visible_in_tree()) {
		ofs.x = h_scroll->get_value();
	}
	if (v_scroll->is_visible_in_tree()) {
		ofs.y = v_scroll->get_value();
	}
	return ofs;
}

bool Tree::is_h_scroll_enabled() const { return h_scroll_enabled; }

bool Tree::is_v_scroll_enabled() const { return v_scroll_enabled; }

Tree::ScrollHintMode Tree::get_scroll_hint_mode() const { return scroll_hint_mode; }

bool Tree::is_scroll_hint_tiled() { return tile_scroll_hint; }

TreeItem* Tree::_search_item_text(
	TreeItem* p_at, const String& p_find, int* r_col, bool p_selectable, bool p_backwards)
{
	TreeItem* from = p_at;
	TreeItem* loop = nullptr; // Safe-guard against infinite loop.

	while (p_at) {
		for (int i = 0; i < columns.size(); i++) {
			if (p_at->get_text(i).findn(p_find) == 0 && (!p_selectable || p_at->is_selectable(i))) {
				if (r_col) {
					*r_col = i;
				}
				return p_at;
			}
		}

		if (p_backwards) {
			p_at = p_at->get_prev_visible(true);
		}
		else {
			p_at = p_at->get_next_visible(true);
		}

		if ((p_at) == from) {
			break;
		}

		if (!loop) {
			loop = p_at;
		}
		else if (loop == p_at) {
			break;
		}
	}

	return nullptr;
}

TreeItem* Tree::search_item_text(const String& p_find, int* r_col, bool p_selectable)
{
	TreeItem* from = get_selected();

	if (!from) {
		from = root;
	}
	if (!from) {
		return nullptr;
	}

	return _search_item_text(from->get_next_visible(true), p_find, r_col, p_selectable);
}

TreeItem* Tree::get_item_with_text(const String& p_find) const
{
	for (TreeItem* current = root; current; current = current->get_next_visible()) {
		for (int i = 0; i < columns.size(); i++) {
			if (current->get_text(i) == p_find) {
				return current;
			}
		}
	}
	return nullptr;
}

void Tree::_do_incr_search(const String& p_add)
{
	uint64_t time = OS::get_ticks_usec() / 1000; // Convert to msec.
	uint64_t diff = time - last_keypress;
	if (diff >
		uint64_t(GLOBAL_GET_CACHED(uint64_t, "gui/timers/incremental_search_max_interval_msec"))) {
		incr_search = p_add;
	}
	else if (incr_search != p_add) {
		incr_search += p_add;
	}

	last_keypress = time;
	int col;
	TreeItem* item = search_item_text(incr_search, &col, true);
	if (!item) {
		return;
	}

	if (select_mode == SELECT_MULTI) {
		item->set_as_cursor(col);
	}
	else {
		item->select(col);
	}
	ensure_cursor_is_visible();
}

TreeItem* Tree::_find_item_at_pos(TreeItem* p_item, const Point2& p_pos, int& r_column,
	int& r_height, int& r_section, bool p_sticky_check) const
{
	r_column = -1;
	r_height = 0;
	r_section = COLUMN_NOT_FOUND;

	if (!root) {
		return nullptr;
	}

	if (p_sticky_check) {
		Point2 relative_pos = p_pos - tc_offset;
		for (TreeItem* item : sticky_list) {
			if (item && relative_pos.y >= item->sticky_offset.y &&
				relative_pos.y < item->sticky_offset.y + item->cached_label_height) {
				item = _find_item_at_pos(item, relative_pos - Point2(0, item->cached_start),
					r_column, r_height, r_section, false);
				return item;
			}
		}
	}

	Point2 pos = p_pos;

	// Calculate target parent based on horizontal mouse position.
	int indent_width = tc_item_margin;
	int target_depth =
		MAX(0, (p_pos.x / indent_width) + 1); // +1 to overlap with relationship lines.
	int current_item_depth = 0;
	for (TreeItem* depth_parent = p_item->get_parent(); depth_parent;
		 depth_parent = depth_parent->get_parent()) {
		if (depth_parent == root && hide_root) {
			break;
		}
		current_item_depth++;
	}

	if (drop_mode_flags && drop_mode_flags != DROP_MODE_ON_ITEM) {
		// Clamp maximum depth to current item's depth.
		target_depth = MIN(target_depth, current_item_depth);
	}
	else if (drop_mode_flags == DROP_MODE_ON_ITEM) {
		// Ignore indent space and always target items directly.
		target_depth = current_item_depth;
	}

	bool is_at_target_depth = (drop_mode_flags && current_item_depth == target_depth);

	if ((root != p_item || !hide_root) && p_item->is_visible_in_tree()) {
		r_height = compute_item_height(p_item) + tc_v_separation;

		bool within_vertical_bounds = (pos.y < r_height);

		if (within_vertical_bounds) {
			bool skip_item = false;
			if (drop_mode_flags && current_item_depth != target_depth) {
				// Skip items not at target depth.
				skip_item = true;
			}

			if (!skip_item) {
				int item_content_start_x = current_item_depth * tc_item_margin;
				if (!p_item->first_child) {
					item_content_start_x +=
						((p_item->disable_folding || hide_folding) ? tc_h_separation
																   : tc_item_margin);
				}
				bool over_content_area = (p_pos.x >= item_content_start_x);

				bool item_allows_drop = p_item->is_accepting_children();
				bool parent_allows_drop =
					p_item->get_parent() && p_item->get_parent()->is_accepting_children();

				if (drop_mode_flags == DROP_MODE_ON_ITEM) {
					// When only on item drops are allowed.
					r_section = item_allows_drop ? 0 : COLUMN_NOT_FOUND;
				}
				else if (drop_mode_flags == DROP_MODE_INBETWEEN) {
					// When only sibling drops are allowed.
					if (parent_allows_drop) {					   // Parent must accept children.
						r_section = pos.y < r_height / 2 ? -1 : 1; // Above or below.
					}
					else {
						r_section = COLUMN_NOT_FOUND;
					}
				}
				else if (drop_mode_flags) {
					// When either are allowed, section is determined by cursor position.
					if (!over_content_area) {
						// In indent space.
						if (pos.y < r_height / 2 && current_item_depth > 0) {
							r_section =
								parent_allows_drop ? -1 : COLUMN_NOT_FOUND; // Sibling above.
						}
						else {
							r_section = parent_allows_drop ? 1 : COLUMN_NOT_FOUND; // Sibling below.
						}
					}
					else if (pos.y < r_height / 4) {
						// Near top edge.
						bool item_can_have_siblings =
							(p_item != root) &&
							(current_item_depth > 0 || hide_root); // Disqualify root.
						if (item_can_have_siblings) {
							r_section =
								parent_allows_drop ? -1 : COLUMN_NOT_FOUND; // Sibling above.
						}
						else {
							r_section =
								item_allows_drop
									? 0
									: COLUMN_NOT_FOUND; // On root, or as last child of root.
						}
					}
					else if (pos.y >= r_height * 3 / 4) {
						// Near bottom edge.
						if (p_item->first_child && item_allows_drop) {
							r_section = 2; // As first child.
						}
						else {
							r_section = parent_allows_drop ? 1 : COLUMN_NOT_FOUND; // Sibling below.
						}
					}
					else {
						// Middle zone.
						if (item_allows_drop) {
							r_section = 0; // On item, or as last child.
						}
						else if (parent_allows_drop) {
							r_section = pos.y < r_height / 2 ? -1 : 1; // Above or below as sibling.
						}
						else {
							r_section = COLUMN_NOT_FOUND;
						}
					}
				}
				else {
					r_section = 0;
				}

				for (int i = 0; i < columns.size(); i++) {
					int col_width = get_column_width(i);

					if (p_item->cells[i].expand_right) {
						int plus = 1;
						while (i + plus < columns.size() && !p_item->cells[i + plus].editable &&
							   p_item->cells[i + plus].mode == TreeItem::CELL_MODE_STRING &&
							   p_item->cells[i + plus].text.is_empty() &&
							   p_item->cells[i + plus].icon.is_null() &&
							   p_item->cells[i + plus].buttons.is_empty()) {
							col_width += tc_h_separation;
							col_width += get_column_width(i + plus);
							plus++;
						}
					}

					if (pos.x < col_width) {
						r_column = i;
						return p_item;
					}
					pos.x -= col_width;
				}
				return nullptr;
			}
		}
		else {
			pos.y -= r_height;
		}
	}
	else {
		r_height = 0;
	}

	if (p_item->is_collapsed() || !p_item->is_visible_in_tree()) {
		return nullptr; // Do not try children, it's collapsed.
	}

	TreeItem* n = p_item->get_first_child();
	while (n) {
		int ch;
		TreeItem* r = _find_item_at_pos(n, pos, r_column, ch, r_section, false);
		pos.y -= ch;
		r_height += ch;
		if (r) {
			return r;
		}
		n = n->get_next();
	}

	// Fallback: if in drop mode, at target depth, and mouse is below all nodes (pos.y is now
	// negative after subtracting all children).
	if (drop_mode_flags && is_at_target_depth && (root != p_item || !hide_root) &&
		p_item->is_visible_in_tree() && pos.y < 0) {
		// Dropping below the last item at specified depth level.
		if (!p_item->get_parent() || !p_item->get_parent()->is_accepting_children()) {
			return nullptr;
		}
		r_section = 1;

		Point2 col_pos = p_pos;
		for (int i = 0; i < columns.size(); i++) {
			int col_width = get_column_width(i);

			if (p_item->cells[i].expand_right) {
				int plus = 1;
				while (i + plus < columns.size() && !p_item->cells[i + plus].editable &&
					   p_item->cells[i + plus].mode == TreeItem::CELL_MODE_STRING &&
					   p_item->cells[i + plus].text.is_empty() &&
					   p_item->cells[i + plus].icon.is_null() &&
					   p_item->cells[i + plus].buttons.is_empty()) {
					col_width += tc_h_separation;
					col_width += get_column_width(i + plus);
					plus++;
				}
			}

			if (col_pos.x < col_width) {
				r_column = i;
				return p_item;
			}
			col_pos.x -= col_width;
		}
	}

	return nullptr;
}

void Tree::_find_button_at_pos(
	const Point2& p_pos, TreeItem*& r_item, int& r_column, int& r_index, int& r_section) const
{
	// When on a button, `r_index` is valid.
	// When on an item, both `r_item` and `r_column` are valid.
	// Otherwise, all output arguments are invalid.
	r_item = nullptr;
	r_column = -1;
	r_index = -1;
	r_section = -1;

	if (!root) {
		return;
	}

	Point2 pos = p_pos;
	if (cache_rtl) {
		pos.x = get_size().width - pos.x - 1;
	}
	Point2 margin_offset = tc_panel_style->get_offset();
	pos -= margin_offset;
	pos.y -= _get_title_button_height();
	if (pos.y + margin_offset.y < 0) {
		return;
	}
	pos += tc_offset; // Scrolling.

	int x_limit = _get_content_rect().size.x + tc_offset.width;

	if (pos.x > x_limit) {
		// Inside the scroll area.
		return;
	}

	int col, h, section;
	TreeItem* it = _find_item_at_pos(root, pos, col, h, section);
	if (!it) {
		return;
	}

	r_item = it;
	r_column = col;
	r_section = section;

	const TreeItem::Cell& c = it->cells[col];
	if (c.buttons.is_empty()) {
		return;
	}

	// Search the button index.
	r_index = _find_column_and_button_at_pos(pos.x, it, 0, x_limit);
}

int Tree::_find_column_and_button_at_pos(
	int p_x, const TreeItem* p_item, int p_x_ofs, int p_x_limit) const
{
	int x = p_x;

	int col = -1;
	int col_ofs = 0;
	int col_width = 0;

	int limit_w = p_x_limit;

	int button_index = -1;

	for (int i = 0; i < columns.size(); i++) {
		col_width = get_column_width(i);

		if (p_item->cells[i].expand_right) {
			int plus = 1;
			while (i + plus < columns.size() && !p_item->cells[i + plus].editable &&
				   p_item->cells[i + plus].mode == TreeItem::CELL_MODE_STRING &&
				   p_item->cells[i + plus].text.is_empty() &&
				   p_item->cells[i + plus].icon.is_null()) {
				col_width += tc_h_separation;
				col_width += get_column_width(i + plus);
				plus++;
			}
		}

		if (x < col_width) {
			col = i;
			break;
		}

		col_ofs += col_width;
		x -= col_width;
		limit_w -= col_width;
	}

	if (col >= 0) {
		if (col == 0) {
			int margin = p_x_ofs + tc_item_margin;
			col_width -= margin;
			limit_w -= margin;
			col_ofs += margin;
			x -= margin;
		}
		else {
			col_width -= tc_h_separation;
			limit_w -= tc_h_separation;
			x -= tc_h_separation;
		}

		if (!cache_rtl && !p_item->cells[col].buttons.is_empty()) {
			int button_w = 0;
			for (int j = p_item->cells[col].buttons.size() - 1; j >= 0; j--) {
				const Ref<Texture2D>& b = tuple_get<3>(p_item->cells[col].buttons[j]);
				button_w += b->get_size().width +
							tc_button_pressed->get_minimum_size().width +
							tc_button_margin;
			}

			col_width = MAX(button_w, MIN(limit_w, col_width));
		}

		// Cell button detection code.
		// The first half of the button margin will be applied to the left button,
		// and the other half to the right button.
		const int offset_button_width = tc_button_margin / 2;
		const TreeItem::Cell& c = p_item->cells[col];
		for (int j = c.buttons.size() - 1; j >= 0; j--) {
			const Ref<Texture2D>& b = tuple_get<3>(c.buttons[j]);
			int w = b->get_size().width + tc_button_pressed->get_minimum_size().width;

			if (x >= col_width - w - offset_button_width - 1) {
				button_index = j;
				break;
			}

			col_width -= w + tc_button_margin;
		}
	}

	return button_index;
}

int Tree::get_column_at_position(const Point2& p_pos) const
{
	if (!root || !Rect2(Vector2(), get_size()).has_point(p_pos)) {
		return -1;
	}

	Point2 pos = p_pos;
	if (is_layout_rtl()) {
		pos.x = get_size().width - pos.x - 1;
	}
	Point2 margin_offset = tc_panel_style->get_offset();
	pos -= margin_offset;
	pos.y -= _get_title_button_height();
	if (pos.y + margin_offset.y < 0) {
		return -1;
	}

	if (h_scroll->is_visible_in_tree()) {
		pos.x += h_scroll->get_value();
	}
	if (v_scroll->is_visible_in_tree()) {
		pos.y += v_scroll->get_value();
	}

	int col, h, section;
	TreeItem* it = _find_item_at_pos(root, pos, col, h, section);

	if (it) {
		return col;
	}
	return -1;
}

int Tree::get_drop_section_at_position(const Point2& p_pos) const
{
	if (!root || !Rect2(Vector2(), get_size()).has_point(p_pos) || !drop_mode_flags) {
		return COLUMN_NOT_FOUND;
	}

	Point2 pos = p_pos;
	if (is_layout_rtl()) {
		pos.x = get_size().width - pos.x - 1;
	}
	Point2 margin_offset = tc_panel_style->get_offset();
	pos -= margin_offset;
	pos.y -= _get_title_button_height();
	if (pos.y + margin_offset.y < 0) {
		return COLUMN_NOT_FOUND;
	}

	if (h_scroll->is_visible_in_tree()) {
		pos.x += h_scroll->get_value();
	}
	if (v_scroll->is_visible_in_tree()) {
		pos.y += v_scroll->get_value();
	}

	int col, h, section;
	TreeItem* it = _find_item_at_pos(root, pos, col, h, section);

	if (it) {
		if (dragging_within_self) {
			TreeItem* check = it->get_parent();
			while (check) {
				if (check->is_any_column_selected()) {
					return COLUMN_NOT_FOUND;
				}
				check = check->get_parent();
			}
		}
		return section;
	}
	return COLUMN_NOT_FOUND;
}

TreeItem* Tree::get_item_at_position(const Point2& p_pos) const
{
	if (!root || !Rect2(Vector2(), get_size()).has_point(p_pos)) {
		return nullptr;
	}

	Point2 pos = p_pos;
	if (is_layout_rtl()) {
		pos.x = get_size().width - pos.x - 1;
	}
	Point2 margin_offset = tc_panel_style->get_offset();
	pos -= margin_offset;
	pos.y -= _get_title_button_height();
	if (pos.y + margin_offset.y < 0) {
		return nullptr;
	}

	if (h_scroll->is_visible_in_tree()) {
		pos.x += h_scroll->get_value();
	}
	if (v_scroll->is_visible_in_tree()) {
		pos.y += v_scroll->get_value();
	}

	int col, h, section;
	TreeItem* it = _find_item_at_pos(root, pos, col, h, section);

	if (it) {
		return it;
	}
	return nullptr;
}

int Tree::get_button_id_at_position(const Point2& p_pos) const
{
	if (!root) {
		return -1;
	}

	if (p_pos == Vector2(Math::INF, Math::INF)) {
		if (selected_item && selected_button >= 0) {
			return tuple_get<1>(selected_item->cells[selected_col].buttons[selected_button]);
		}
	}
	else {
		if (!Rect2(Vector2(), get_size()).has_point(p_pos)) {
			return -1;
		}

		TreeItem* it;
		int col, index, section;
		_find_button_at_pos(p_pos, it, col, index, section);

		if (index == -1) {
			return -1;
		}
		return tuple_get<1>(it->cells[col].buttons[index]);
	}
	return -1;
}

Node::AutoTranslateMode Tree::get_tooltip_auto_translate_mode_at(const Point2& p_at) const
{
	Point2 pos = p_at - tc_panel_style->get_offset();
	pos.y -= _get_title_button_height();

	// `pos.y` less than 0 indicates we're in the header.
	if (pos.y < 0) {
		// Columns don't have auto-translate mode, so return the default.
		return Control::get_tooltip_auto_translate_mode_at(p_at);
	}

	TreeItem* it;
	int col, index, section;
	_find_button_at_pos(p_at, it, col, index, section);

	if (it) {
		return it->get_auto_translate_mode(col);
	}
	return Control::get_tooltip_auto_translate_mode_at(p_at);
}

void Tree::set_cursor_can_exit_tree(bool p_enable) { cursor_can_exit_tree = p_enable; }

bool Tree::is_folding_hidden() const { return hide_folding; }

void Tree::set_enable_recursive_folding(bool p_enable) { enable_recursive_folding = p_enable; }

bool Tree::is_recursive_folding_enabled() const { return enable_recursive_folding; }

void Tree::set_enable_drag_unfolding(bool p_enable)
{
	if (enable_drag_unfolding == p_enable) {
		return;
	}

	enable_drag_unfolding = p_enable;
	if (!enable_drag_unfolding && !dropping_unfold_timer->is_stopped()) {
		dropping_unfold_timer->stop();
	}
}

bool Tree::is_drag_unfolding_enabled() const { return enable_drag_unfolding; }

int Tree::get_drop_mode_flags() const { return drop_mode_flags; }

void Tree::set_edit_checkbox_cell_only_when_checkbox_is_pressed(bool p_enable)
{
	force_edit_checkbox_only_on_checkbox = p_enable;
}

bool Tree::get_edit_checkbox_cell_only_when_checkbox_is_pressed() const
{
	return force_edit_checkbox_only_on_checkbox;
}

void Tree::set_allow_rmb_select(bool p_allow) { allow_rmb_select = p_allow; }

bool Tree::get_allow_rmb_select() const { return allow_rmb_select; }

void Tree::set_allow_reselect(bool p_allow) { allow_reselect = p_allow; }

bool Tree::get_allow_reselect() const { return allow_reselect; }

void Tree::set_allow_search(bool p_allow) { allow_search = p_allow; }

bool Tree::get_allow_search() const { return allow_search; }

void Tree::set_auto_tooltip(bool p_enable) { enable_auto_tooltip = p_enable; }

bool Tree::is_auto_tooltip_enabled() const { return enable_auto_tooltip; }

void Tree::item_changed(int p_column, TreeItem* p_item) {}

Tree::~Tree()
{
	memdelete(root);
	Renderer::free_rid(drop_indicator_ci);
	Renderer::free_rid(content_ci);
	Renderer::free_rid(custom_ci);
	Renderer::free_rid(header_ci);
	Renderer::free_rid(stylebox_ci);
	Renderer::free_rid(last_sticky_ci);
}

void Tree::set_scroll_hint_mode(ScrollHintMode p_mode) {}

void Tree::update_item_cell(TreeItem* p_item, int p_col) const {}

void Tree::clear() {}

void Tree::set_column_title(int, String const&) {}

void Tree::item_selected(int, TreeItem*, bool) {}

void Tree::deselect_all() {}

void Tree::item_deselected(int, TreeItem*) {}

void Tree::_apply_multiline_edit(bool) {}

void Tree::update_column(int) {}

void Tree::set_hide_root(bool) {}

void Tree::set_hide_folding(bool) {}

void Tree::set_column_titles_visible(bool) {}

void Tree::set_columns(int) {}

void Tree::select_single_item(TreeItem*, TreeItem*, int, TreeItem*, bool*, bool) {}

void Tree::_line_editor_submit(String) {}

void Tree::_determine_hovered_item() {}
