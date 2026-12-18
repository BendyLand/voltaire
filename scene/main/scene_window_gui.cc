/**************************************************************************/
/*  scene_window_gui.cc                                                   */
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

// ---------------------------------------------------------------------------
// Window
// ---------------------------------------------------------------------------

int Viewport::root_layout_direction = 0;
Window* Viewport::focused_window = nullptr;

void Viewport::set_root_layout_direction(int p_root_dir) { root_layout_direction = p_root_dir; }

void Viewport::set_title(const String& p_title) {}

String Viewport::get_title() const
{
	ERR_READ_THREAD_GUARD_V(String());
	return _ensure_window_state()->title;
}

String Viewport::get_displayed_title() const
{
	ERR_READ_THREAD_GUARD_V(String());
	return _ensure_window_state()->displayed_title;
}

Viewport::WindowInitialPosition Viewport::get_initial_position() const
{
	ERR_READ_THREAD_GUARD_V(WINDOW_INITIAL_POSITION_ABSOLUTE);
	return _ensure_window_state()->initial_position;
}

void Viewport::set_current_screen(int p_screen)
{
	ERR_MAIN_THREAD_GUARD;

	_ensure_window_state()->current_screen = p_screen;
	if (_ensure_window_state()->window_id == DisplayServerEnums::INVALID_WINDOW_ID) {
		return;
	}
	DisplayServer::window_set_current_screen(p_screen, _ensure_window_state()->window_id);
}

int Viewport::get_current_screen() const
{
	ERR_READ_THREAD_GUARD_V(0);

	if (_ensure_window_state()->window_id != DisplayServerEnums::INVALID_WINDOW_ID) {
		_ensure_window_state()->current_screen = DisplayServer::window_get_current_screen(_ensure_window_state()->window_id);
	}
	return _ensure_window_state()->current_screen;
}

void Viewport::set_position(const Point2i& p_position)
{
	ERR_MAIN_THREAD_GUARD;

	_ensure_window_state()->position = p_position;

	if (_ensure_window_state()->embedder) {
		_ensure_window_state()->embedder->_sub_window_update(this);

	}
	else if (_ensure_window_state()->window_id != DisplayServerEnums::INVALID_WINDOW_ID) {
		DisplayServer::window_set_position(p_position, _ensure_window_state()->window_id);
	}
}

Point2i Viewport::get_position() const
{
	ERR_READ_THREAD_GUARD_V(Point2i());

	return _ensure_window_state()->position;
}

void Viewport::move_to_center()
{
	ERR_MAIN_THREAD_GUARD;
	ERR_FAIL_COND(!is_inside_tree());

	Rect2 parent_rect;

	if (is_embedded()) {
		parent_rect = get_embedder()->get_visible_rect();
	}
	else {
		int parent_screen =
			DisplayServer::window_get_current_screen(get_window_id());
		parent_rect.position = DisplayServer::screen_get_position(parent_screen);
		parent_rect.size = DisplayServer::screen_get_size(parent_screen);
	}

	if (parent_rect != Rect2()) {
		set_position(parent_rect.position + (parent_rect.size - get_size()) / 2);
	}
}

void Viewport::set_size(const Size2i& p_size)
{
	ERR_MAIN_THREAD_GUARD;
	if (vp_kind == VIEWPORT_SUB_VIEWPORT) {
		_internal_set_size(p_size, _get_view_count());
		return;
	}
#if defined(ANDROID_ENABLED)
	if (!get_parent() && is_inside_tree()) {
		// Can't set root window size on Android.
		return;
	}
#endif

	_ensure_window_state()->size = p_size;
	_update_window_size();
	_settings_changed();
}

Size2i Viewport::get_size() const
{
	ERR_READ_THREAD_GUARD_V(Size2i());
	if (vp_kind == VIEWPORT_SUB_VIEWPORT) {
		return _get_size();
	}
	return _ensure_window_state()->size;
}

void Viewport::reset_size()
{
	ERR_MAIN_THREAD_GUARD;
	set_size(Size2i());
}

Point2i Viewport::get_position_with_decorations() const
{
	ERR_READ_THREAD_GUARD_V(Point2i());
	if (_ensure_window_state()->window_id != DisplayServerEnums::INVALID_WINDOW_ID) {
		return DisplayServer::window_get_position_with_decorations(_ensure_window_state()->window_id);
	}
	if (_ensure_window_state()->visible && is_embedded() && !get_flag(Viewport::FLAG_BORDERLESS)) {
		Size2 border_offset;
		if (_ensure_window_state()->tc_embedded_border.is_valid()) {
			border_offset = _ensure_window_state()->tc_embedded_border->get_offset();
		}
		if (_ensure_window_state()->tc_embedded_unfocused_border.is_valid()) {
			border_offset = border_offset.max(_ensure_window_state()->tc_embedded_unfocused_border->get_offset());
		}
		return _ensure_window_state()->position - border_offset;
	}
	return _ensure_window_state()->position;
}

Size2i Viewport::get_size_with_decorations() const
{
	ERR_READ_THREAD_GUARD_V(Size2i());
	if (_ensure_window_state()->window_id != DisplayServerEnums::INVALID_WINDOW_ID) {
		return DisplayServer::window_get_size_with_decorations(_ensure_window_state()->window_id);
	}
	if (_ensure_window_state()->visible && is_embedded() && !get_flag(Viewport::FLAG_BORDERLESS)) {
		Size2 border_size;
		if (_ensure_window_state()->tc_embedded_border.is_valid()) {
			border_size = _ensure_window_state()->tc_embedded_border->get_minimum_size();
		}
		if (_ensure_window_state()->tc_embedded_unfocused_border.is_valid()) {
			border_size =
				border_size.max(_ensure_window_state()->tc_embedded_unfocused_border->get_minimum_size());
		}
		return _ensure_window_state()->size + border_size;
	}
	return _ensure_window_state()->size;
}

Size2i Viewport::_clamp_limit_size(const Size2i& p_limit_size)
{
	// Force window limits to respect size limitations of rendering server.
	Size2i max_window_size = Renderer::get_maximum_viewport_size();
	if (max_window_size != Size2i()) {
		return p_limit_size.clamp(Vector2i(), max_window_size);
	}
	else {
		return p_limit_size.maxi(0);
	}
}

void Viewport::_validate_limit_size()
{
	// When max_size is invalid, max_size_used falls back to respect size limitations of rendering
	// server.
	bool max_size_valid =
		(_ensure_window_state()->max_size.x > 0 || _ensure_window_state()->max_size.y > 0) && _ensure_window_state()->max_size.x >= _ensure_window_state()->min_size.x && _ensure_window_state()->max_size.y >= _ensure_window_state()->min_size.y;
	_ensure_window_state()->max_size_used = max_size_valid ? _ensure_window_state()->max_size : Renderer::get_maximum_viewport_size();
}

void Viewport::set_max_size(const Size2i& p_max_size)
{
	ERR_MAIN_THREAD_GUARD;
#if defined(ANDROID_ENABLED)
	if (!get_parent() && is_inside_tree()) {
		// Can't set root window size on Android.
		return;
	}
#endif
	Size2i max_size_clamped = _clamp_limit_size(p_max_size);
	if (_ensure_window_state()->max_size == max_size_clamped) {
		return;
	}
	_ensure_window_state()->max_size = max_size_clamped;

	_validate_limit_size();
	_update_window_size();
}

Size2i Viewport::get_max_size() const
{
	ERR_READ_THREAD_GUARD_V(Size2i());
	return _ensure_window_state()->max_size;
}

void Viewport::set_min_size(const Size2i& p_min_size)
{
	ERR_MAIN_THREAD_GUARD;
#if defined(ANDROID_ENABLED)
	if (!get_parent() && is_inside_tree()) {
		// Can't set root window size on Android.
		return;
	}
#endif
	Size2i min_size_clamped = _clamp_limit_size(p_min_size);
	if (_ensure_window_state()->min_size == min_size_clamped) {
		return;
	}
	_ensure_window_state()->min_size = min_size_clamped;

	_validate_limit_size();
	_update_window_size();
}

Size2i Viewport::get_min_size() const
{
	ERR_READ_THREAD_GUARD_V(Size2i());
	return _ensure_window_state()->min_size;
}

void Viewport::set_mode(Mode p_mode)
{
	ERR_MAIN_THREAD_GUARD;
	_ensure_window_state()->mode = p_mode;

	if (_ensure_window_state()->embedder) {
		_ensure_window_state()->embedder->_sub_window_update(this);

	}
	else if (_ensure_window_state()->window_id != DisplayServerEnums::INVALID_WINDOW_ID) {
		DisplayServer::window_set_mode(
			DisplayServerEnums::WindowMode(p_mode), _ensure_window_state()->window_id);
	}
}

Viewport::Mode Viewport::get_mode() const
{
	ERR_READ_THREAD_GUARD_V(MODE_WINDOWED);
	if (_ensure_window_state()->window_id != DisplayServerEnums::INVALID_WINDOW_ID) {
		_ensure_window_state()->mode = (Mode)DisplayServer::window_get_mode(_ensure_window_state()->window_id);
	}
	return _ensure_window_state()->mode;
}

void Viewport::set_fullscreen_shortcut_enabled(bool p_enabled)
{
	_ensure_window_state()->fullscreen_shortcut_enabled = p_enabled;
}

bool Viewport::is_fullscreen_shortcut_enabled() const { return _ensure_window_state()->fullscreen_shortcut_enabled; }

void Viewport::set_flag(Flags p_flag, bool p_enabled)
{
	ERR_MAIN_THREAD_GUARD;
	ERR_FAIL_INDEX(p_flag, FLAG_MAX);
	_ensure_window_state()->flags[p_flag] = p_enabled;

	if (p_flag == FLAG_TRANSPARENT) {
		set_transparent_background(p_enabled);
	}

	if (_ensure_window_state()->embedder) {
		_ensure_window_state()->embedder->_sub_window_update(this);
	}
	else if (_ensure_window_state()->window_id != DisplayServerEnums::INVALID_WINDOW_ID) {
		if (!is_in_edited_scene_root()) {
			DisplayServer::window_set_flag(
				DisplayServerEnums::WindowFlags(p_flag), p_enabled, _ensure_window_state()->window_id);
		}
	}
}

bool Viewport::get_flag(Flags p_flag) const
{
	ERR_READ_THREAD_GUARD_V(false);
	ERR_FAIL_INDEX_V(p_flag, FLAG_MAX, false);
	if (_ensure_window_state()->window_id != DisplayServerEnums::INVALID_WINDOW_ID) {
		if (!is_in_edited_scene_root()) {
			_ensure_window_state()->flags[p_flag] = DisplayServer::window_get_flag(
				DisplayServerEnums::WindowFlags(p_flag), _ensure_window_state()->window_id);
		}
	}
	return _ensure_window_state()->flags[p_flag];
}

bool Viewport::is_popup() const
{
	return (get_flag(Viewport::FLAG_POPUP) && get_flag(Viewport::FLAG_NO_FOCUS)) ||
		   get_flag(Viewport::FLAG_MOUSE_PASSTHROUGH);
}

void Viewport::set_hdr_output_requested(bool p_requested)
{
	ERR_MAIN_THREAD_GUARD;

	_ensure_window_state()->hdr_output_requested = p_requested;

	if (_ensure_window_state()->window_id != DisplayServerEnums::INVALID_WINDOW_ID) {
		DisplayServer::window_request_hdr_output(_ensure_window_state()->hdr_output_requested, _ensure_window_state()->window_id);
	}

	_update_viewport_for_hdr_output();
}

bool Viewport::is_hdr_output_requested() const
{
	ERR_READ_THREAD_GUARD_V(false);

	if (_ensure_window_state()->window_id != DisplayServerEnums::INVALID_WINDOW_ID) {
		_ensure_window_state()->hdr_output_requested =
			DisplayServer::window_is_hdr_output_requested(_ensure_window_state()->window_id);
	}

	return _ensure_window_state()->hdr_output_requested;
}

float Viewport::get_output_max_linear_value() const
{
	ERR_READ_THREAD_GUARD_V(1.0f);

	if (_ensure_window_state()->window_id != DisplayServerEnums::INVALID_WINDOW_ID) {
		return DisplayServer::window_get_output_max_linear_value(_ensure_window_state()->window_id);
	}

	return 1.0f;
}

bool Viewport::is_maximize_allowed() const
{
	ERR_READ_THREAD_GUARD_V(false);
	if (_ensure_window_state()->window_id != DisplayServerEnums::INVALID_WINDOW_ID) {
		return DisplayServer::window_is_maximize_allowed(_ensure_window_state()->window_id);
	}
	return true;
}

void Viewport::request_attention()
{
	ERR_MAIN_THREAD_GUARD;
	if (_ensure_window_state()->window_id != DisplayServerEnums::INVALID_WINDOW_ID) {
		DisplayServer::window_request_attention(_ensure_window_state()->window_id);
	}
}

void Viewport::set_taskbar_progress_value(float p_value)
{
	ERR_MAIN_THREAD_GUARD;
	if (_ensure_window_state()->window_id != DisplayServerEnums::INVALID_WINDOW_ID) {
		DisplayServer::window_set_taskbar_progress_value(p_value, _ensure_window_state()->window_id);
	}
}

void Viewport::set_taskbar_progress_state(DisplayServerEnums::ProgressState p_state)
{
	ERR_MAIN_THREAD_GUARD;
	if (_ensure_window_state()->window_id != DisplayServerEnums::INVALID_WINDOW_ID) {
		DisplayServer::window_set_taskbar_progress_state(p_state);
	}
}

#ifndef DISABLE_DEPRECATED
void Viewport::move_to_foreground()
{
	WARN_DEPRECATED_MSG(
		R"*(The "move_to_foreground()" method is deprecated, use "grab_focus()" instead.)*");
	grab_focus();
}
#endif // DISABLE_DEPRECATED

bool Viewport::can_draw() const
{
	ERR_READ_THREAD_GUARD_V(false);
	if (!is_inside_tree()) {
		return false;
	}
	if (_ensure_window_state()->window_id != DisplayServerEnums::INVALID_WINDOW_ID) {
		return DisplayServer::window_can_draw(_ensure_window_state()->window_id);
	}

	return _ensure_window_state()->visible;
}

void Viewport::set_ime_active(bool p_active)
{
	ERR_MAIN_THREAD_GUARD;
	if (_ensure_window_state()->window_id != DisplayServerEnums::INVALID_WINDOW_ID) {
		DisplayServer::window_set_ime_active(p_active, _ensure_window_state()->window_id);
	}
}

void Viewport::set_ime_position(const Point2i& p_pos)
{
	ERR_MAIN_THREAD_GUARD;
	if (_ensure_window_state()->window_id != DisplayServerEnums::INVALID_WINDOW_ID) {
		DisplayServer::window_set_ime_position(p_pos, _ensure_window_state()->window_id);
	}
}

bool Viewport::is_embedded() const
{
	ERR_READ_THREAD_GUARD_V(false);
	return get_embedder() != nullptr;
}

bool Viewport::is_in_edited_scene_root() const
{
	ERR_READ_THREAD_GUARD_V(false);
#ifdef TOOLS_ENABLED
	return is_part_of_edited_scene();
#else
	return false;
#endif
}

void Viewport::_update_from_window()
{
	ERR_FAIL_COND(_ensure_window_state()->window_id == DisplayServerEnums::INVALID_WINDOW_ID);
	_ensure_window_state()->mode = (Mode)DisplayServer::window_get_mode(_ensure_window_state()->window_id);
	for (int i = 0; i < FLAG_MAX; i++) {
		_ensure_window_state()->flags[i] = DisplayServer::window_get_flag(
			DisplayServerEnums::WindowFlags(i), _ensure_window_state()->window_id);
	}
}

void Viewport::_clear_window()
{
	ERR_FAIL_COND(_ensure_window_state()->window_id == DisplayServerEnums::INVALID_WINDOW_ID);

	bool had_focus = has_focus();

	if (DisplayServer::has_feature(
			DisplayServerEnums::FEATURE_SELF_FITTING_WINDOWS)) {
		float win_scale = DisplayServer::window_get_scale(_ensure_window_state()->window_id);

		Size2i adjusted_size = Size2i(_ensure_window_state()->size.width / win_scale, _ensure_window_state()->size.height / win_scale);
		Size2i adjusted_pos = Size2i(_ensure_window_state()->position.x / win_scale, _ensure_window_state()->position.y / win_scale);

		_rect_changed_callback(Rect2i(adjusted_pos, adjusted_size));
	}

	if (_ensure_window_state()->transient_parent && _ensure_window_state()->transient_parent->_ensure_window_state()->window_id != DisplayServerEnums::INVALID_WINDOW_ID) {
		DisplayServer::window_set_transient(
			_ensure_window_state()->window_id, DisplayServerEnums::INVALID_WINDOW_ID);
	}

	for (const Window* E : _ensure_window_state()->transient_children) {
		if (E->_ensure_window_state()->window_id != DisplayServerEnums::INVALID_WINDOW_ID) {
			DisplayServer::window_set_transient(
				E->_ensure_window_state()->window_id, DisplayServerEnums::INVALID_WINDOW_ID);
		}
	}

	_update_from_window();

	DisplayServer::delete_sub_window(_ensure_window_state()->window_id);
	_ensure_window_state()->window_id = DisplayServerEnums::INVALID_WINDOW_ID;

	// If closing window was focused and has a parent, return focus.
	if (had_focus && _ensure_window_state()->transient_parent) {
		_ensure_window_state()->transient_parent->grab_focus();
	}

	_update_viewport_size();
	Renderer::viewport_set_update_mode(
		get_viewport_rid(), RSE::VIEWPORT_UPDATE_DISABLED);

	if (_ensure_window_state()->transient && _ensure_window_state()->transient_to_focused) {
		_clear_transient();
	}
}

void Viewport::_rect_changed_callback(const Rect2i& p_callback)
{
	// we must always accept this as the truth
	if (_ensure_window_state()->size == p_callback.size && _ensure_window_state()->position == p_callback.position) {
		return;
	}

	if (_ensure_window_state()->position != p_callback.position) {
		_ensure_window_state()->position = p_callback.position;
		_propagate_window_notification(this, NOTIFICATION_WM_POSITION_CHANGED);
	}

	if (_ensure_window_state()->size != p_callback.size) {
		_ensure_window_state()->size = p_callback.size;
		_update_viewport_size();
	}
	if (_ensure_window_state()->window_id != DisplayServerEnums::INVALID_WINDOW_ID &&
		!DisplayServer::has_feature(
			DisplayServerEnums::FEATURE_SELF_FITTING_WINDOWS)) {
		Vector2 sz_out =
			DisplayServer::window_get_size_with_decorations(_ensure_window_state()->window_id);
		Vector2 pos_out =
			DisplayServer::window_get_position_with_decorations(_ensure_window_state()->window_id);
		Vector2 sz_in = DisplayServer::window_get_size(_ensure_window_state()->window_id);
		Vector2 pos_in = DisplayServer::window_get_position(_ensure_window_state()->window_id);
		AccessibilityServer::set_window_rect(
			_ensure_window_state()->window_id, Rect2(pos_out, sz_out), Rect2(pos_in, sz_in));
	}
	queue_accessibility_update();
}

void Viewport::update_mouse_cursor_state()
{
	ERR_MAIN_THREAD_GUARD;
	if (vp_kind == VIEWPORT_SUB_VIEWPORT) {
		Window* base_window = get_base_window();
		if (base_window && base_window != this) {
			base_window->update_mouse_cursor_state();
		}
		return;
	}
	// Update states based on mouse cursor position.
	// This includes updated mouse_enter or mouse_exit signals or the current mouse cursor shape.
	// These details are set in Viewport::_gui_input_event. To instantly
	// see the changes in the viewport, we need to trigger a mouse motion event.
	// This function should be called whenever scene tree changes affect the mouse cursor.
	InputEvent mm = InputEvent::make_mouse_motion();
	Vector2 pos = get_mouse_position();
	Transform2D xform = get_global_canvas_transform().affine_inverse();
	mm.mouse_motion.position = pos;
	mm.mouse_motion.global_position = xform.xform(pos);
	mm.device = InputEvent::DEVICE_ID_INTERNAL;
	push_input(mm, true);
}

void Viewport::show()
{
	ERR_MAIN_THREAD_GUARD;
	set_visible(true);
}

void Viewport::hide()
{
	ERR_MAIN_THREAD_GUARD;
	set_visible(false);
}

void Viewport::_accessibility_activate()
{
	_accessibility_notify_enter(this);
	if (!get_embedder()) {
		AccessibilityServer::window_activation_completed(get_window_id());
	}
}

void Viewport::_accessibility_deactivate()
{
	_accessibility_notify_exit(this);
	if (!get_embedder()) {
		AccessibilityServer::window_deactivation_completed(get_window_id());
	}
}

void Viewport::_clear_transient()
{
	if (_ensure_window_state()->transient_parent) {
		if (_ensure_window_state()->transient_parent->_ensure_window_state()->window_id != DisplayServerEnums::INVALID_WINDOW_ID &&
			_ensure_window_state()->window_id != DisplayServerEnums::INVALID_WINDOW_ID) {
			DisplayServer::window_set_transient(
				_ensure_window_state()->window_id, DisplayServerEnums::INVALID_WINDOW_ID);
		}
		_ensure_window_state()->transient_parent->_ensure_window_state()->transient_children.erase(this);
		if (_ensure_window_state()->transient_parent->_ensure_window_state()->exclusive_child == this) {
			_ensure_window_state()->transient_parent->_ensure_window_state()->exclusive_child = nullptr;
		}
		_ensure_window_state()->transient_parent = nullptr;
	}
}

void Viewport::_set_transient_exclusive_child(bool p_clear_invalid)
{
	if (_ensure_window_state()->exclusive && _ensure_window_state()->visible && is_inside_tree()) {
		if (!is_in_edited_scene_root()) {
			// Transient parent has another exclusive child.
			if (_ensure_window_state()->transient_parent->_ensure_window_state()->exclusive_child && _ensure_window_state()->transient_parent->_ensure_window_state()->exclusive_child != this) {
				ERR_PRINT(vformat("Attempting to make child window exclusive, but the parent "
								  "window already has another exclusive child. This window, "
								  "parent window, and current exclusive child window"));
			}
			_ensure_window_state()->transient_parent->_ensure_window_state()->exclusive_child = this;
		}
	}
	else if (p_clear_invalid) {
		if (_ensure_window_state()->transient_parent->_ensure_window_state()->exclusive_child == this) {
			_ensure_window_state()->transient_parent->_ensure_window_state()->exclusive_child = nullptr;
		}
	}
}

void Viewport::set_transient(bool p_transient)
{
	ERR_MAIN_THREAD_GUARD;
	if (_ensure_window_state()->transient == p_transient) {
		return;
	}

	_ensure_window_state()->transient = p_transient;

	if (!is_inside_tree()) {
		return;
	}

	if (_ensure_window_state()->transient) {
		if (!_ensure_window_state()->transient_to_focused) {
			_make_transient();
		}
	}
	else {
		_clear_transient();
	}
}

bool Viewport::is_transient() const { return _ensure_window_state()->transient; }

void Viewport::set_transient_to_focused(bool p_transient_to_focused)
{
	ERR_MAIN_THREAD_GUARD;
	if (_ensure_window_state()->transient_to_focused == p_transient_to_focused) {
		return;
	}

	_ensure_window_state()->transient_to_focused = p_transient_to_focused;
}

bool Viewport::is_transient_to_focused() const
{
	ERR_READ_THREAD_GUARD_V(false);
	return _ensure_window_state()->transient_to_focused;
}

void Viewport::set_exclusive(bool p_exclusive)
{
	ERR_MAIN_THREAD_GUARD;
	if (_ensure_window_state()->exclusive == p_exclusive) {
		return;
	}

	_ensure_window_state()->exclusive = p_exclusive;

	if (!_ensure_window_state()->embedder && _ensure_window_state()->window_id != DisplayServerEnums::INVALID_WINDOW_ID) {
		if (is_in_edited_scene_root()) {
			DisplayServer::window_set_exclusive(_ensure_window_state()->window_id, false);
		}
		else {
			DisplayServer::window_set_exclusive(_ensure_window_state()->window_id, _ensure_window_state()->exclusive);
		}
	}

	if (_ensure_window_state()->transient_parent) {
		_set_transient_exclusive_child(true);
	}
}

bool Viewport::is_exclusive() const
{
	ERR_READ_THREAD_GUARD_V(false);
	return _ensure_window_state()->exclusive;
}

bool Viewport::is_visible() const
{
	ERR_READ_THREAD_GUARD_V(false);
	return _ensure_window_state()->visible;
}

Size2i Viewport::_clamp_window_size(const Size2i& p_size)
{
	Size2i window_size_clamped = p_size;
	Size2 minsize = get_clamped_minimum_size();
	window_size_clamped = window_size_clamped.max(minsize);

	if (_ensure_window_state()->max_size_used != Size2i()) {
		window_size_clamped = window_size_clamped.min(_ensure_window_state()->max_size_used);
	}

	return window_size_clamped;
}

void Viewport::_update_window_size()
{
	Size2i size_limit = get_clamped_minimum_size();
	if (!_ensure_window_state()->embedder && _ensure_window_state()->window_id != DisplayServerEnums::INVALID_WINDOW_ID && _ensure_window_state()->keep_title_visible) {
		Size2i title_size =
			DisplayServer::window_get_title_size(_ensure_window_state()->displayed_title, _ensure_window_state()->window_id);
		size_limit = size_limit.max(title_size);
	}

	_ensure_window_state()->size = _ensure_window_state()->size.max(size_limit);

	bool reset_min_first = false;

	if (_ensure_window_state()->max_size_used != Size2i()) {
		// Force window size to respect size limitations of max_size_used.
		_ensure_window_state()->size = _ensure_window_state()->size.min(_ensure_window_state()->max_size_used);

		if (size_limit.x > _ensure_window_state()->max_size_used.x) {
			size_limit.x = _ensure_window_state()->max_size_used.x;
			reset_min_first = true;
		}
		if (size_limit.y > _ensure_window_state()->max_size_used.y) {
			size_limit.y = _ensure_window_state()->max_size_used.y;
			reset_min_first = true;
		}
	}

	if (_ensure_window_state()->embedder) {
		_ensure_window_state()->size = _ensure_window_state()->size.maxi(1);

		_ensure_window_state()->embedder->_sub_window_update(this);
	}
	else if (_ensure_window_state()->window_id != DisplayServerEnums::INVALID_WINDOW_ID) {
		// When main window embedded in the editor, we can't resize the main window.
		if (_ensure_window_state()->window_id != DisplayServerEnums::MAIN_WINDOW_ID ||
			!Engine::is_embedded_in_editor()) {
			if (reset_min_first && _ensure_window_state()->wrap_controls) {
				// Avoid an error if setting max_size to a value between min_size and the previous
				// size_limit.
				DisplayServer::window_set_min_size(Size2i(), _ensure_window_state()->window_id);
			}

			DisplayServer::window_set_max_size(_ensure_window_state()->max_size_used, _ensure_window_state()->window_id);
			DisplayServer::window_set_min_size(size_limit, _ensure_window_state()->window_id);
			DisplayServer::window_set_size(_ensure_window_state()->size, _ensure_window_state()->window_id);
		}
		else if (Engine::is_embedded_in_editor()) {
			_ensure_window_state()->size = DisplayServer::window_get_size(_ensure_window_state()->window_id); // Reset size.
		}
	}

	_update_viewport_size();
}

void Viewport::set_force_native(bool p_force_native)
{
	if (_ensure_window_state()->force_native == p_force_native) {
		return;
	}
	if (is_visible() && !is_in_edited_scene_root()) {
		ERR_FAIL_MSG("Can't change \"force_native\" while a window is displayed. Consider hiding "
					 "window before changing this value.");
	}
	if (_ensure_window_state()->window_id == DisplayServerEnums::MAIN_WINDOW_ID) {
		return;
	}
	_ensure_window_state()->force_native = p_force_native;
	if (!is_in_edited_scene_root() && is_inside_tree() &&
		SceneTree::get_root()->is_embedding_subwindows()) {
		set_embedding_subwindows(_ensure_window_state()->force_native);
	}
}

bool Viewport::get_force_native() const { return _ensure_window_state()->force_native; }

Viewport* Viewport::get_embedder() const
{
	ERR_READ_THREAD_GUARD_V(nullptr);
	if (_ensure_window_state()->force_native &&
		DisplayServer::has_feature(DisplayServerEnums::FEATURE_SUBWINDOWS) &&
		!is_in_edited_scene_root()) {
		return nullptr;
	}

	Viewport* cur_vp = get_parent_viewport();

	while (cur_vp) {
		if (cur_vp->is_embedding_subwindows()) {
			return cur_vp;
		}

		if (cur_vp->get_parent()) {
			cur_vp = cur_vp->get_parent()->get_viewport();
		}
		else {
			cur_vp = nullptr;
		}
	}
	return nullptr;
}

RID Viewport::get_accessibility_element() const
{
	if (vp_kind == VIEWPORT_SUB_VIEWPORT) {
		return Node::get_accessibility_element();
	}
	if (!_ensure_window_state()->visible || is_part_of_edited_scene()) {
		return RID();
	}
	if (get_embedder() || is_popup()) {
		return Node::get_accessibility_element();
	}
	else if (_ensure_window_state()->window_id != DisplayServerEnums::INVALID_WINDOW_ID) {
		return AccessibilityServer::get_window_root(_ensure_window_state()->window_id);
	}
	else {
		return RID();
	}
}

RID Viewport::get_focused_accessibility_element() const
{
	if (vp_kind == VIEWPORT_SUB_VIEWPORT) {
		return Node::get_focused_accessibility_element();
	}
	if (vp_kind == VIEWPORT_POPUP_MENU) {
		if (_ensure_popup_menu_state()->mouse_over == -1) {
			return get_accessibility_element();
		}
		const Item& item = _ensure_popup_menu_state()->items[_ensure_popup_menu_state()->mouse_over];
		return item.accessibility_item_element;
	}
	if (_ensure_window_state()->window_id == DisplayServerEnums::MAIN_WINDOW_ID) {
		if (get_child_count() > 0) {
			return get_child(0)->get_focused_accessibility_element(); // Try scene tree root node.
		}
	}
	return Node::get_focused_accessibility_element();
}

String Viewport::_get_accessibility_name() const
{
	if (vp_kind == VIEWPORT_POPUP_MENU || vp_kind == VIEWPORT_SUB_VIEWPORT) {
		return String();
	}
	if (_ensure_window_state()->accessibility_name.is_empty()) {
		return _ensure_window_state()->displayed_title;
	}
	else {
		return _ensure_window_state()->accessibility_name;
	}
}

Transform2D Viewport::get_accessibility_transform() const
{
	if (vp_kind == VIEWPORT_SUB_VIEWPORT) {
		return Node::get_accessibility_transform();
	}
	if (is_inside_tree() && get_parent()) {
		Transform2D parent_tr = get_parent()->get_accessibility_transform();
		Transform2D window_tr;
		if (_ensure_window_state()->window_id == DisplayServerEnums::INVALID_WINDOW_ID) {
			window_tr.set_origin(_ensure_window_state()->position);
		}
		else {
			Window* np = get_non_popup_window();
			if (np) {
				window_tr.set_origin(get_position() - np->get_position());
			}
		}
		window_tr.set_scale(Vector2(1.f, 1.f) * get_content_scale_factor());
		return parent_tr.affine_inverse() * window_tr;
	}
	else {
		return Transform2D();
	}
}

void Viewport::set_content_scale_size(const Size2i& p_size)
{
	ERR_MAIN_THREAD_GUARD;
	ERR_FAIL_COND(p_size.x < 0);
	ERR_FAIL_COND(p_size.y < 0);
	_ensure_window_state()->content_scale_size = p_size;
	_update_viewport_size();
}

Size2i Viewport::get_content_scale_size() const
{
	ERR_READ_THREAD_GUARD_V(Size2i());
	return _ensure_window_state()->content_scale_size;
}

void Viewport::set_content_scale_mode(ContentScaleMode p_mode)
{
	ERR_MAIN_THREAD_GUARD;
	_ensure_window_state()->content_scale_mode = p_mode;
	_update_viewport_size();
}

Viewport::ContentScaleMode Viewport::get_content_scale_mode() const
{
	ERR_READ_THREAD_GUARD_V(CONTENT_SCALE_MODE_DISABLED);
	return _ensure_window_state()->content_scale_mode;
}

void Viewport::set_content_scale_aspect(ContentScaleAspect p_aspect)
{
	ERR_MAIN_THREAD_GUARD;

	_ensure_window_state()->content_scale_aspect = p_aspect;
	_update_viewport_size();
}

Viewport::ContentScaleAspect Viewport::get_content_scale_aspect() const
{
	ERR_READ_THREAD_GUARD_V(CONTENT_SCALE_ASPECT_IGNORE);
	return _ensure_window_state()->content_scale_aspect;
}

void Viewport::set_content_scale_stretch(ContentScaleStretch p_stretch)
{
	_ensure_window_state()->content_scale_stretch = p_stretch;
	_update_viewport_size();
}

Viewport::ContentScaleStretch Viewport::get_content_scale_stretch() const
{
	return _ensure_window_state()->content_scale_stretch;
}

void Viewport::set_keep_title_visible(bool p_title_visible)
{
	if (_ensure_window_state()->keep_title_visible == p_title_visible) {
		return;
	}
	_ensure_window_state()->keep_title_visible = p_title_visible;
	if (_ensure_window_state()->window_id != DisplayServerEnums::INVALID_WINDOW_ID) {
		_update_window_size();
	}
}

bool Viewport::get_keep_title_visible() const { return _ensure_window_state()->keep_title_visible; }

void Viewport::set_content_scale_factor(real_t p_factor)
{
	ERR_MAIN_THREAD_GUARD;
	ERR_FAIL_COND(p_factor <= 0);
	_ensure_window_state()->content_scale_factor = p_factor;
	_update_viewport_size();
}

real_t Viewport::get_content_scale_factor() const
{
	ERR_READ_THREAD_GUARD_V(0);
	return _ensure_window_state()->content_scale_factor;
}

void Viewport::set_nonclient_area(const Rect2i& p_rect)
{
	ERR_MAIN_THREAD_GUARD;
	_ensure_window_state()->nonclient_area = p_rect;
}

Rect2i Viewport::get_nonclient_area() const { return _ensure_window_state()->nonclient_area; }

DisplayServerEnums::WindowID Viewport::get_window_id() const
{
	ERR_READ_THREAD_GUARD_V(DisplayServerEnums::INVALID_WINDOW_ID);
	if (vp_kind == VIEWPORT_SUB_VIEWPORT) {
		return DisplayServerEnums::INVALID_WINDOW_ID;
	}
	if (get_embedder()) {
#ifdef TOOLS_ENABLED
		if (is_part_of_edited_scene()) {
			return DisplayServerEnums::MAIN_WINDOW_ID;
		}
#endif
		return vp.parent->get_window_id();
	}
	return _ensure_window_state()->window_id;
}

void Viewport::set_mouse_passthrough_polygon(const Vector<Vector2>& p_region)
{
	ERR_MAIN_THREAD_GUARD;
	_ensure_window_state()->mpath = p_region;
	if (_ensure_window_state()->window_id == DisplayServerEnums::INVALID_WINDOW_ID) {
		return;
	}
	DisplayServer::window_set_mouse_passthrough(_ensure_window_state()->mpath, _ensure_window_state()->window_id);
}

Vector<Vector2> Viewport::get_mouse_passthrough_polygon() const { return _ensure_window_state()->mpath; }

void Viewport::set_wrap_controls(bool p_enable)
{
	ERR_MAIN_THREAD_GUARD;
	_ensure_window_state()->wrap_controls = p_enable;

	if (!is_inside_tree()) {
		return;
	}

	if (_ensure_window_state()->updating_child_controls) {
		_update_child_controls();
	}
	else {
		_update_window_size();
	}
}

void Viewport::child_controls_changed() {}

bool Viewport::is_wrapping_controls() const
{
	ERR_READ_THREAD_GUARD_V(false);
	return _ensure_window_state()->wrap_controls;
}

void Viewport::_update_viewport_for_hdr_output()
{
	// If HDR output is enabled, we need to enable HDR 2D rendering as well.
	// This is required to get the correct dynamic range for the final output.
	// We only need to do this if the viewport is not already set up for HDR 2D rendering.

	if (!is_using_hdr_2d()) {
		Renderer::viewport_set_use_hdr_2d(vp.viewport, _ensure_window_state()->hdr_output_requested);
	}
}

void Viewport::_update_child_controls()
{
	if (!_ensure_window_state()->updating_child_controls) {
		return;
	}

	_update_window_size();

	_ensure_window_state()->updating_child_controls = false;
}

bool Viewport::_can_consume_input_events() const
{
	if (vp_kind == VIEWPORT_SUB_VIEWPORT) {
		return true;
	}
	return _ensure_window_state()->exclusive_child == nullptr;
}

void Viewport::_window_input_text(const String& p_text, bool p_emit_signal)
{
	_push_text_input(p_text, p_emit_signal);
}

Window* Viewport::get_non_popup_window() const
{
	Window* w = const_cast<Window*>(this);
	while (w && w->is_popup()) {
		w = w->get_parent_visible_window();
	}
	return w;
}

void Viewport::popup(const Rect2i& p_screen_rect) {}

void Viewport::popup_on_parent(const Rect2i& p_parent_rect)
{
	ERR_MAIN_THREAD_GUARD;
	ERR_FAIL_COND(!is_inside_tree());
	ERR_FAIL_COND_MSG(
		_ensure_window_state()->window_id == DisplayServerEnums::MAIN_WINDOW_ID, "Can't popup the main window.");

	if (!is_embedded()) {
		Window* window = get_parent_visible_window();

		if (!window) {
			popup(p_parent_rect);
		}
		else {
			popup(Rect2i(window->get_position() + p_parent_rect.position, p_parent_rect.size));
		}
	}
	else {
		popup(p_parent_rect);
	}
}

bool Viewport::_try_parent_dialog(Node* p_from_node)
{
	ERR_FAIL_NULL_V(p_from_node, false);
	ERR_FAIL_COND_V_MSG(is_inside_tree(), false,
		"Attempting to parent and popup a dialog that already has a parent.");

	Window* w = p_from_node->get_last_exclusive_window();
	if (w && w != this) {
		w->add_child(this);
		return true;
	}
	return false;
}

void Viewport::popup_centered(const Size2i& p_minsize) {}

void Viewport::popup_centered_ratio(float p_ratio) {}

void Viewport::popup_centered_clamped(const Size2i& p_size, float p_fallback_ratio) {}

void Viewport::popup_exclusive(Node* p_from_node, const Rect2i& p_screen_rect)
{
	if (_try_parent_dialog(p_from_node)) {
		popup(p_screen_rect);
	}
}

void Viewport::popup_exclusive_on_parent(Node* p_from_node, const Rect2i& p_parent_rect)
{
	if (_try_parent_dialog(p_from_node)) {
		popup_on_parent(p_parent_rect);
	}
}

void Viewport::popup_exclusive_centered_ratio(Node* p_from_node, float p_ratio)
{
	if (_try_parent_dialog(p_from_node)) {
		popup_centered_ratio(p_ratio);
	}
}

void Viewport::popup_exclusive_centered_clamped(
	Node* p_from_node, const Size2i& p_size, float p_fallback_ratio)
{
	if (_try_parent_dialog(p_from_node)) {
		popup_centered_clamped(p_size, p_fallback_ratio);
	}
}

Rect2i Viewport::fit_rect_in_parent(Rect2i p_rect, const Rect2i& p_parent_rect) const
{
	ERR_READ_THREAD_GUARD_V(Rect2i());
	Size2i limit = p_parent_rect.size;
	if (p_rect.position.x + p_rect.size.x > limit.x) {
		p_rect.position.x = limit.x - p_rect.size.x;
	}
	if (p_rect.position.y + p_rect.size.y > limit.y) {
		p_rect.position.y = limit.y - p_rect.size.y;
	}

	if (p_rect.position.x < 0) {
		p_rect.position.x = 0;
	}

	int title_height = get_flag(Viewport::FLAG_BORDERLESS) ? 0 : _ensure_window_state()->tc_title_height;

	if (p_rect.position.y < title_height) {
		p_rect.position.y = title_height;
	}

	return p_rect;
}

Size2 Viewport::get_contents_minimum_size() const
{
	ERR_READ_THREAD_GUARD_V(Size2());
	return _get_contents_minimum_size();
}

Size2 Viewport::get_clamped_minimum_size() const
{
	ERR_READ_THREAD_GUARD_V(Size2());
	if (!_ensure_window_state()->wrap_controls) {
		return _ensure_window_state()->min_size;
	}

	return _ensure_window_state()->min_size.max(get_contents_minimum_size() * get_content_scale_factor());
}

void Viewport::grab_focus()
{
	ERR_MAIN_THREAD_GUARD;
	if (_ensure_window_state()->embedder) {
		_ensure_window_state()->embedder->_sub_window_grab_focus(this);
	}
	else if (_ensure_window_state()->window_id != DisplayServerEnums::INVALID_WINDOW_ID) {
		DisplayServer::window_move_to_foreground(_ensure_window_state()->window_id);
	}
}

bool Viewport::has_focus() const
{
	ERR_READ_THREAD_GUARD_V(false);
	if (_ensure_window_state()->window_id != DisplayServerEnums::INVALID_WINDOW_ID) {
		return DisplayServer::window_is_focused(_ensure_window_state()->window_id);
	}
	return _ensure_window_state()->focused;
}

bool Viewport::has_focus_or_active_popup() const
{
	ERR_READ_THREAD_GUARD_V(false);
	if (_ensure_window_state()->window_id != DisplayServerEnums::INVALID_WINDOW_ID) {
		return DisplayServer::window_is_focused(_ensure_window_state()->window_id) ||
			   (DisplayServer::window_get_active_popup() == _ensure_window_state()->window_id);
	}
	return _ensure_window_state()->focused;
}

void Viewport::start_drag()
{
	ERR_MAIN_THREAD_GUARD;
	if (_ensure_window_state()->window_id != DisplayServerEnums::INVALID_WINDOW_ID) {
		DisplayServer::window_start_drag(_ensure_window_state()->window_id);
	}
	else if (_ensure_window_state()->embedder) {
		_ensure_window_state()->embedder->_window_start_drag(this);
	}
}

void Viewport::start_resize(DisplayServerEnums::WindowResizeEdge p_edge)
{
	ERR_MAIN_THREAD_GUARD;
	if (get_flag(FLAG_RESIZE_DISABLED)) {
		return;
	}
	if (_ensure_window_state()->window_id != DisplayServerEnums::INVALID_WINDOW_ID) {
		DisplayServer::window_start_resize(p_edge, _ensure_window_state()->window_id);
	}
	else if (_ensure_window_state()->embedder) {
		switch (p_edge) {
		case DisplayServerEnums::WINDOW_EDGE_TOP_LEFT: {
			_ensure_window_state()->embedder->_window_start_resize(Viewport::SUB_WINDOW_RESIZE_TOP_LEFT, this);
		} break;
		case DisplayServerEnums::WINDOW_EDGE_TOP: {
			_ensure_window_state()->embedder->_window_start_resize(Viewport::SUB_WINDOW_RESIZE_TOP, this);
		} break;
		case DisplayServerEnums::WINDOW_EDGE_TOP_RIGHT: {
			_ensure_window_state()->embedder->_window_start_resize(Viewport::SUB_WINDOW_RESIZE_TOP_RIGHT, this);
		} break;
		case DisplayServerEnums::WINDOW_EDGE_LEFT: {
			_ensure_window_state()->embedder->_window_start_resize(Viewport::SUB_WINDOW_RESIZE_LEFT, this);
		} break;
		case DisplayServerEnums::WINDOW_EDGE_RIGHT: {
			_ensure_window_state()->embedder->_window_start_resize(Viewport::SUB_WINDOW_RESIZE_RIGHT, this);
		} break;
		case DisplayServerEnums::WINDOW_EDGE_BOTTOM_LEFT: {
			_ensure_window_state()->embedder->_window_start_resize(Viewport::SUB_WINDOW_RESIZE_BOTTOM_LEFT, this);
		} break;
		case DisplayServerEnums::WINDOW_EDGE_BOTTOM: {
			_ensure_window_state()->embedder->_window_start_resize(Viewport::SUB_WINDOW_RESIZE_BOTTOM, this);
		} break;
		case DisplayServerEnums::WINDOW_EDGE_BOTTOM_RIGHT: {
			_ensure_window_state()->embedder->_window_start_resize(Viewport::SUB_WINDOW_RESIZE_BOTTOM_RIGHT, this);
		} break;
		default:
			break;
		}
	}
}

Rect2i Viewport::get_usable_parent_rect() const
{
	ERR_READ_THREAD_GUARD_V(Rect2i());
	ERR_FAIL_COND_V(!is_inside_tree(), Rect2());
	Rect2i parent_rect;
	if (is_embedded()) {
		parent_rect = get_embedder()->get_visible_rect();
	}
	else {
		const Window* w = is_visible() ? this : get_parent_visible_window();
		// find a parent that can contain us
		ERR_FAIL_NULL_V(w, Rect2());

		parent_rect = DisplayServer::screen_get_usable_rect(
			DisplayServer::window_get_current_screen(w->get_window_id()));
	}
	return parent_rect;
}

void Viewport::set_accessibility_description(const String& p_description)
{
	ERR_MAIN_THREAD_GUARD;
	if (_ensure_window_state()->accessibility_description != p_description) {
		_ensure_window_state()->accessibility_description = p_description;
		queue_accessibility_update();
	}
}

void Viewport::accessibility_announcement(const String& p_announcement)
{
	ERR_MAIN_THREAD_GUARD;
	_ensure_window_state()->announcement = p_announcement;
	queue_accessibility_update();
}

void Viewport::add_child_notify(Node* p_child)
{
	(void)p_child;
	if (vp_kind == VIEWPORT_POPUP_MENU || vp_kind == VIEWPORT_SUB_VIEWPORT) {
		return;
	}
	if (is_inside_tree() && _ensure_window_state()->wrap_controls) {
		child_controls_changed();
	}
}

void Viewport::remove_child_notify(Node* p_child)
{
	(void)p_child;
	if (vp_kind == VIEWPORT_POPUP_MENU || vp_kind == VIEWPORT_SUB_VIEWPORT) {
		return;
	}
	if (is_inside_tree() && _ensure_window_state()->wrap_controls) {
		child_controls_changed();
	}
}

// Theming.

void Viewport::set_theme_owner_node(Node* p_node)
{
	ERR_MAIN_THREAD_GUARD;
	_ensure_window_state()->theme_owner->set_owner_node(p_node);
}

Node* Viewport::get_theme_owner_node() const
{
	ERR_READ_THREAD_GUARD_V(nullptr);
	return _ensure_window_state()->theme_owner->get_owner_node();
}

bool Viewport::has_theme_owner_node() const
{
	ERR_READ_THREAD_GUARD_V(false);
	return _ensure_window_state()->theme_owner->has_owner_node();
}

void Viewport::set_theme_context(ThemeContext* p_context, bool p_propagate)
{
	ERR_MAIN_THREAD_GUARD;
	_ensure_window_state()->theme_owner->set_owner_context(p_context, p_propagate);
}

Ref<Theme> Viewport::get_theme() const
{
	ERR_READ_THREAD_GUARD_V(Ref<Theme>());
	return _ensure_window_state()->theme;
}

void Viewport::_theme_changed()
{
	if (is_inside_tree()) {
		_ensure_window_state()->theme_owner->propagate_theme_changed(this, this, true, false);
	}
}

void Viewport::_invalidate_theme_cache()
{
	_ensure_window_state()->theme_icon_cache.clear();
	_ensure_window_state()->theme_style_cache.clear();
	_ensure_window_state()->theme_font_cache.clear();
	_ensure_window_state()->theme_font_size_cache.clear();
	_ensure_window_state()->theme_color_cache.clear();
	_ensure_window_state()->theme_constant_cache.clear();
}

void Viewport::_update_embedded_window()
{
	if (!_ensure_window_state()->updating_embedded_window) {
		return;
	}

	if (_ensure_window_state()->embedder) {
		_ensure_window_state()->embedder->_sub_window_update(this);
	};

	_ensure_window_state()->updating_embedded_window = false;
}

String Viewport::get_theme_type_variation() const
{
	ERR_READ_THREAD_GUARD_V(String());
	return _ensure_window_state()->theme_type_variation;
}

// Theme property lookup.

#ifdef TOOLS_ENABLED
Ref<Texture2D> Viewport::get_editor_theme_icon(const String& p_name) const
{
	return get_theme_icon(p_name, SNAME("EditorIcons"));
}
#endif

void Viewport::add_theme_font_size_override(const String& p_name, int p_font_size)
{
	ERR_MAIN_THREAD_GUARD;
	_ensure_window_state()->theme_font_size_override[p_name] = p_font_size;
	_notify_theme_override_changed();
}

void Viewport::add_theme_color_override(const String& p_name, const Color& p_color)
{
	ERR_MAIN_THREAD_GUARD;
	_ensure_window_state()->theme_color_override[p_name] = p_color;
	_notify_theme_override_changed();
}

void Viewport::add_theme_constant_override(const String& p_name, int p_constant)
{
	ERR_MAIN_THREAD_GUARD;
	_ensure_window_state()->theme_constant_override[p_name] = p_constant;
	_notify_theme_override_changed();
}

void Viewport::remove_theme_font_size_override(const String& p_name)
{
	ERR_MAIN_THREAD_GUARD;
	_ensure_window_state()->theme_font_size_override.erase(p_name);
	_notify_theme_override_changed();
}

void Viewport::remove_theme_color_override(const String& p_name)
{
	ERR_MAIN_THREAD_GUARD;
	_ensure_window_state()->theme_color_override.erase(p_name);
	_notify_theme_override_changed();
}

Ref<StyleBox> Viewport::get_theme_stylebox(const String& p_name, const String& p_theme_type) const
{
	Ref<StyleBox> sb = memnew(StyleBox);
	return sb;
}

void Viewport::remove_theme_constant_override(const String& p_name)
{
	ERR_MAIN_THREAD_GUARD;
	_ensure_window_state()->theme_constant_override.erase(p_name);
	_notify_theme_override_changed();
}

bool Viewport::has_theme_icon_override(const String& p_name) const
{
	ERR_READ_THREAD_GUARD_V(false);
	const Ref<Texture2D>* tex = _ensure_window_state()->theme_icon_override.getptr(p_name);
	return tex != nullptr;
}

bool Viewport::has_theme_stylebox_override(const String& p_name) const
{
	ERR_READ_THREAD_GUARD_V(false);
	const Ref<StyleBox>* style = _ensure_window_state()->theme_style_override.getptr(p_name);
	return style != nullptr;
}

bool Viewport::has_theme_font_override(const String& p_name) const
{
	ERR_READ_THREAD_GUARD_V(false);
	const Ref<Font>* font = _ensure_window_state()->theme_font_override.getptr(p_name);
	return font != nullptr;
}

bool Viewport::has_theme_font_size_override(const String& p_name) const
{
	ERR_READ_THREAD_GUARD_V(false);
	const int* font_size = _ensure_window_state()->theme_font_size_override.getptr(p_name);
	return font_size != nullptr;
}

bool Viewport::has_theme_color_override(const String& p_name) const
{
	ERR_READ_THREAD_GUARD_V(false);
	const Color* color = _ensure_window_state()->theme_color_override.getptr(p_name);
	return color != nullptr;
}

bool Viewport::has_theme_constant_override(const String& p_name) const
{
	ERR_READ_THREAD_GUARD_V(false);
	const int* constant = _ensure_window_state()->theme_constant_override.getptr(p_name);
	return constant != nullptr;
}

// Default theme properties.

float Viewport::get_theme_default_base_scale() const
{
	ERR_READ_THREAD_GUARD_V(0);
	return _ensure_window_state()->theme_owner->get_theme_default_base_scale();
}

Ref<Font> Viewport::get_theme_default_font() const
{
	ERR_READ_THREAD_GUARD_V(Ref<Font>());
	return _ensure_window_state()->theme_owner->get_theme_default_font();
}

int Viewport::get_theme_default_font_size() const
{
	ERR_READ_THREAD_GUARD_V(0);
	return _ensure_window_state()->theme_owner->get_theme_default_font_size();
}

// Bulk actions.

void Viewport::begin_bulk_theme_override()
{
	ERR_MAIN_THREAD_GUARD;
	_ensure_window_state()->bulk_theme_override = true;
}

void Viewport::end_bulk_theme_override()
{
	ERR_MAIN_THREAD_GUARD;
	ERR_FAIL_COND(!_ensure_window_state()->bulk_theme_override);

	_ensure_window_state()->bulk_theme_override = false;
	_notify_theme_override_changed();
}

Rect2i Viewport::get_parent_rect() const
{
	ERR_READ_THREAD_GUARD_V(Rect2i());
	ERR_FAIL_COND_V(!is_inside_tree(), Rect2i());
	if (is_embedded()) {
		Node* n = get_parent();
		ERR_FAIL_NULL_V(n, Rect2i());
		Viewport* p = n->get_viewport();
		ERR_FAIL_NULL_V(p, Rect2i());

		return p->get_visible_rect();
	}
	else {
		int x = get_position().x;
		int closest_dist = 0x7FFFFFFF;
		Rect2i closest_rect;
		for (int i = 0; i < DisplayServer::get_screen_count(); i++) {
			Rect2i s(DisplayServer::screen_get_position(i),
				DisplayServer::screen_get_size(i));
			int d;
			if (x >= s.position.x && x < s.size.x) {
				closest_rect = s;
				break;
			}
			else if (x < s.position.x) {
				d = s.position.x - x;
			}
			else {
				d = x - (s.position.x + s.size.x);
			}

			if (d < closest_dist) {
				closest_dist = d;
				closest_rect = s;
			}
		}
		return closest_rect;
	}
}

void Viewport::set_clamp_to_embedder(bool p_enable)
{
	ERR_MAIN_THREAD_GUARD;
	_ensure_window_state()->clamp_to_embedder = p_enable;
}

bool Viewport::is_clamped_to_embedder() const
{
	ERR_READ_THREAD_GUARD_V(false);
	return _ensure_window_state()->clamp_to_embedder;
}

void Viewport::set_unparent_when_invisible(bool p_unparent) { _ensure_window_state()->unparent_when_invisible = p_unparent; }

void Viewport::set_layout_direction(Viewport::LayoutDirection p_direction)
{
	ERR_MAIN_THREAD_GUARD;
	ERR_FAIL_INDEX(p_direction, LAYOUT_DIRECTION_MAX);

	_ensure_window_state()->layout_dir = p_direction;
	propagate_notification(Control::NOTIFICATION_LAYOUT_DIRECTION_CHANGED);
}

Viewport::LayoutDirection Viewport::get_layout_direction() const
{
	ERR_READ_THREAD_GUARD_V(LAYOUT_DIRECTION_INHERITED);
	return _ensure_window_state()->layout_dir;
}

#ifndef DISABLE_DEPRECATED

void Viewport::set_use_font_oversampling(bool p_oversampling)
{
	Viewport::set_use_oversampling(p_oversampling);
}

bool Viewport::is_using_font_oversampling() const { return Viewport::is_using_oversampling(); }

void Viewport::set_auto_translate(bool p_enable)
{
	ERR_MAIN_THREAD_GUARD;
	set_auto_translate_mode(p_enable ? AUTO_TRANSLATE_MODE_ALWAYS : AUTO_TRANSLATE_MODE_DISABLED);
}

bool Viewport::is_auto_translating() const
{
	ERR_READ_THREAD_GUARD_V(false);
	return can_auto_translate();
}
#endif

Transform2D Viewport::get_screen_transform_internal(bool p_absolute_position) const
{
	ERR_READ_THREAD_GUARD_V(Transform2D());
	if (vp_kind == VIEWPORT_SUB_VIEWPORT) {
		return Transform2D();
	}
	Transform2D embedder_transform;
	if (get_embedder()) {
		embedder_transform.translate_local(get_position());
		embedder_transform =
			get_embedder()->get_screen_transform_internal(p_absolute_position) * embedder_transform;
	}
	else if (p_absolute_position) {
		embedder_transform.translate_local(get_position());
	}
	return embedder_transform * get_final_transform();
}

Transform2D Viewport::get_popup_base_transform_native() const
{
	ERR_READ_THREAD_GUARD_V(Transform2D());
	if (vp_kind == VIEWPORT_SUB_VIEWPORT) {
		return Transform2D();
	}
	if (!DisplayServer::has_feature(DisplayServerEnums::FEATURE_SUBWINDOWS)) {
		return Transform2D();
	}
	Transform2D popup_base_transform;
	popup_base_transform.set_origin(get_position());
	popup_base_transform *= get_final_transform();
	if (get_embedder()) {
		return get_embedder()->get_popup_base_transform_native() * popup_base_transform;
	}
	return popup_base_transform;
}

Transform2D Viewport::get_popup_base_transform() const
{
	ERR_READ_THREAD_GUARD_V(Transform2D());
	if (vp_kind == VIEWPORT_SUB_VIEWPORT || is_embedding_subwindows()) {
		return Transform2D();
	}
	Transform2D popup_base_transform;
	popup_base_transform.set_origin(get_position());
	popup_base_transform *= get_final_transform();
	if (get_embedder()) {
		return get_embedder()->get_popup_base_transform() * popup_base_transform;
	}
	return popup_base_transform;
}

Viewport* Viewport::get_section_root_viewport() const
{
	if (vp_kind == VIEWPORT_SUB_VIEWPORT) {
		return nullptr;
	}
	if (get_embedder()) {
		return get_embedder()->get_section_root_viewport();
	}
	if (is_inside_tree()) {
		// Native window.
		return SceneTree::get_root();
	}
	Window* cur_vp = const_cast<Window*>(this);
	return cur_vp;
}

bool Viewport::is_attached_in_viewport() const
{
	if (vp_kind == VIEWPORT_SUB_VIEWPORT) {
		return false;
	}
	return get_embedder();
}

void Viewport::_mouse_leave_viewport()
{
	if (vp_kind != VIEWPORT_SUB_VIEWPORT && is_embedded()) {
		_ensure_window_state()->mouse_in_window = false;
		_propagate_window_notification(this, NOTIFICATION_WM_MOUSE_EXIT);
	}
}

void Viewport::_update_viewport_size()
{
	Size2i win_size = _ensure_window_state()->size.maxi(1);
	Size2i desired_res = _ensure_window_state()->content_scale_size;

	Size2i viewport_size = win_size;
	Point2i attach_pos;
	Size2i attach_size = win_size;
	Size2 override_size;

	if (_ensure_window_state()->content_scale_mode == CONTENT_SCALE_MODE_DISABLED || desired_res.x <= 0 || desired_res.y <= 0) {
		viewport_size = win_size;
		attach_pos = Point2i();
		attach_size = win_size;
		if (_ensure_window_state()->content_scale_factor != 1.0f && _ensure_window_state()->content_scale_factor > 0.0f) {
			override_size = Size2(win_size) / _ensure_window_state()->content_scale_factor;
		}
	}
	else {
		Size2 desired_f(desired_res);
		Size2 win_f(win_size);
		Size2 virtual_size = desired_f;
		Size2 target_size = win_f;

		if (_ensure_window_state()->content_scale_aspect == CONTENT_SCALE_ASPECT_IGNORE) {
			target_size = win_f;
		}
		else if (_ensure_window_state()->content_scale_aspect == CONTENT_SCALE_ASPECT_EXPAND) {
			real_t scale = MIN(win_f.x / desired_f.x, win_f.y / desired_f.y);
			if (_ensure_window_state()->content_scale_stretch == CONTENT_SCALE_STRETCH_INTEGER && scale >= 1.0f) {
				scale = Math::floor(scale);
			}
			scale = MAX(scale, (real_t)0.001);
			virtual_size = win_f / scale;
			target_size = win_f;
		}
		else {
			real_t desired_aspect = desired_f.x / desired_f.y;
			real_t win_aspect = win_f.x / win_f.y;

			if (_ensure_window_state()->content_scale_aspect == CONTENT_SCALE_ASPECT_KEEP) {
				real_t scale = (win_aspect <= desired_aspect)
					? (win_f.x / desired_f.x)
					: (win_f.y / desired_f.y);
				if (_ensure_window_state()->content_scale_stretch == CONTENT_SCALE_STRETCH_INTEGER && scale >= 1.0f) {
					scale = Math::floor(scale);
				}
				scale = MAX(scale, (real_t)0.001);
				target_size = desired_f * scale;
			}
			else if (_ensure_window_state()->content_scale_aspect == CONTENT_SCALE_ASPECT_KEEP_WIDTH) {
				if (win_aspect < desired_aspect) {
					real_t scale = win_f.x / desired_f.x;
					if (_ensure_window_state()->content_scale_stretch == CONTENT_SCALE_STRETCH_INTEGER && scale >= 1.0f) {
						scale = Math::floor(scale);
					}
					scale = MAX(scale, (real_t)0.001);
					virtual_size = Size2(desired_f.x, win_f.y / scale);
					target_size = win_f;
				}
				else {
					real_t scale = win_f.y / desired_f.y;
					if (_ensure_window_state()->content_scale_stretch == CONTENT_SCALE_STRETCH_INTEGER && scale >= 1.0f) {
						scale = Math::floor(scale);
					}
					scale = MAX(scale, (real_t)0.001);
					target_size = desired_f * scale;
				}
			}
			else if (_ensure_window_state()->content_scale_aspect == CONTENT_SCALE_ASPECT_KEEP_HEIGHT) {
				if (win_aspect > desired_aspect) {
					real_t scale = win_f.y / desired_f.y;
					if (_ensure_window_state()->content_scale_stretch == CONTENT_SCALE_STRETCH_INTEGER && scale >= 1.0f) {
						scale = Math::floor(scale);
					}
					scale = MAX(scale, (real_t)0.001);
					virtual_size = Size2(win_f.x / scale, desired_f.y);
					target_size = win_f;
				}
				else {
					real_t scale = win_f.x / desired_f.x;
					if (_ensure_window_state()->content_scale_stretch == CONTENT_SCALE_STRETCH_INTEGER && scale >= 1.0f) {
						scale = Math::floor(scale);
					}
					scale = MAX(scale, (real_t)0.001);
					target_size = desired_f * scale;
				}
			}
		}

		attach_size = Size2i(
			MAX(1, (int)Math::round(target_size.x)),
			MAX(1, (int)Math::round(target_size.y)));
		attach_size = attach_size.min(win_size);
		attach_pos = (win_size - attach_size) / 2;

		if (_ensure_window_state()->content_scale_factor != 1.0f && _ensure_window_state()->content_scale_factor > 0.0f) {
			virtual_size /= _ensure_window_state()->content_scale_factor;
		}

		if (_ensure_window_state()->content_scale_mode == CONTENT_SCALE_MODE_VIEWPORT) {
			viewport_size = Size2i(
				MAX(1, (int)Math::round(virtual_size.x)),
				MAX(1, (int)Math::round(virtual_size.y)));
			override_size = Size2();
		}
		else {
			viewport_size = attach_size;
			override_size = virtual_size;
		}
	}

	_ensure_window_state()->window_transform = Transform2D();
	if (_ensure_window_state()->content_scale_mode == CONTENT_SCALE_MODE_VIEWPORT && viewport_size.x > 0 && viewport_size.y > 0) {
		_ensure_window_state()->window_transform.scale(Vector2(attach_size) / Vector2(viewport_size));
	}
	_ensure_window_state()->window_transform.set_origin(Vector2(attach_pos));

	_set_size(viewport_size, 1, override_size, true);

	if (_ensure_window_state()->window_id != DisplayServerEnums::INVALID_WINDOW_ID) {
		Renderer::viewport_attach_to_screen(
			get_viewport_rid(), Rect2(Point2(attach_pos), Size2(attach_size)), _ensure_window_state()->window_id);
	}
}

void Viewport::activate_standalone_viewport(const Size2i& p_size)
{
	_ensure_window_state()->window_id = DisplayServerEnums::MAIN_WINDOW_ID;
	_ensure_window_state()->size = p_size.maxi(1);
	Renderer::viewport_set_parent_viewport(get_viewport_rid(), RID());
	Renderer::viewport_set_disable_2d(get_viewport_rid(), false);
	Renderer::viewport_set_active(get_viewport_rid(), false);
	Renderer::viewport_set_active(get_viewport_rid(), true);
	Renderer::viewport_set_update_mode(get_viewport_rid(), RSE::VIEWPORT_UPDATE_ALWAYS);
	DisplayScale::apply_to_game_window(this, false);
	_update_viewport_size();
}

void Viewport::activate_offscreen_preview(const Size2i& p_size, RID p_parent_viewport)
{
	_ensure_window_state()->window_id = DisplayServerEnums::INVALID_WINDOW_ID;
	_ensure_window_state()->size = p_size.maxi(1);
	DisplayScale::apply_to_game_window(this, true);
	_set_size(_ensure_window_state()->size, 1, Size2(), true);
	Renderer::viewport_attach_to_screen(
		get_viewport_rid(), Rect2(), DisplayServerEnums::INVALID_WINDOW_ID);
	Renderer::viewport_set_active(get_viewport_rid(), false);
	Renderer::viewport_set_active(get_viewport_rid(), true);
	Renderer::viewport_set_update_mode(get_viewport_rid(), RSE::VIEWPORT_UPDATE_ALWAYS);
	if (p_parent_viewport.is_valid()) {
		Renderer::viewport_set_parent_viewport(p_parent_viewport, get_viewport_rid());
	}
}

void Viewport::_window_notification(int p_what)
{
	if (p_what == NOTIFICATION_ENTER_TREE) {
		_update_viewport_size();
	}
}

void Viewport::_notification(int p_what)
{
	// Reverse-order EXIT_TREE hooks run subclass first, then base Viewport
	if (p_what == NOTIFICATION_EXIT_TREE) {
		switch (vp_kind) {
		case VIEWPORT_SUB_VIEWPORT: {
			Renderer::viewport_set_active(get_viewport_rid(), false);
		} break;
		case VIEWPORT_POPUP: {
			PopupTracker::deinitialize_visible_parents(_ensure_popup_state()->tracker, this);
		} break;
		case VIEWPORT_POPUP_MENU: {
			PopupTracker::deinitialize_visible_parents(_ensure_popup_menu_state()->tracker, this);
		} break;
		default:
			break;
		}
		Renderer::viewport_set_parent_viewport(vp.viewport, RID());
		vp.parent = nullptr;
		return;
	}

	if (p_what == NOTIFICATION_ENTER_TREE) {
		if (get_parent()) {
			vp.parent = get_parent()->get_viewport();
			Renderer::viewport_set_parent_viewport(vp.viewport, vp.parent ? vp.parent->get_viewport_rid() : RID());
		}
	}

	if (vp_kind == VIEWPORT_SUB_VIEWPORT) {
		if (p_what == NOTIFICATION_ENTER_TREE) {
			Renderer::viewport_set_active(
				get_viewport_rid(), _ensure_sub_vp_state()->update_mode != UPDATE_DISABLED);
		}
		return;
	}

	_window_notification(p_what);

	switch (vp_kind) {
	case VIEWPORT_DIALOG: {
		if (p_what == NOTIFICATION_VISIBILITY_CHANGED && !is_visible()) {
			tuple_get<7>(_ensure_dialog_state()->chrome) = false;
		}
	} break;
	case VIEWPORT_FILE_DIALOG: {
		if (p_what == NOTIFICATION_VISIBILITY_CHANGED && !is_visible()) {
			tuple_get<7>(_ensure_file_dialog_state()->chrome) = false;
		}
	} break;
	case VIEWPORT_POPUP: {
		PopupState* ps = _ensure_popup_state();
		switch (p_what) {
		case NOTIFICATION_VISIBILITY_CHANGED: {
			if (is_visible()) {
				ps->tracker.second.second = HIDE_REASON_NONE;
				PopupTracker::initialize_visible_parents(ps->tracker, this);
			}
			else {
				PopupTracker::deinitialize_visible_parents(ps->tracker, this);
				ps->tracker.second.first = false;
			}
			if (ps->is_panel && ps->panel) {
				if (!is_visible()) {
					ps->panel->set_offsets_preset(
						Control::PRESET_FULL_RECT, Control::PRESET_MODE_MINSIZE, 0);
					_popup_update_child_rects();
					if (ps->pre_popup_rect != Rect2i()) {
						set_position(ps->pre_popup_rect.position);
						set_size(ps->pre_popup_rect.size);
						ps->pre_popup_rect = Rect2i();
					}
				}
				else if (ps->pre_popup_rect == Rect2i()) {
					_update_shadow_offsets();
					_popup_update_child_rects();
				}
			}
		} break;
		case NOTIFICATION_THEME_CHANGED: {
			if (ps->is_panel && ps->panel) {
				ps->panel->add_theme_style_override(SceneString(panel), ps->tc_panel_style.ptr());
				if (is_visible()) {
					_update_shadow_offsets();
				}
				_popup_update_child_rects();
			}
		} break;
		case Control::NOTIFICATION_TRANSLATION_CHANGED:
		case Control::NOTIFICATION_LAYOUT_DIRECTION_CHANGED: {
			if (ps->is_panel && ps->panel && is_visible()) {
				_update_shadow_offsets();
			}
		} break;
		case NOTIFICATION_WM_SIZE_CHANGED: {
			if (ps->is_panel && ps->panel) {
				_popup_update_child_rects();
				if (is_visible()) {
					const Vector2i offsets =
						Vector2i(ps->panel->get_offset(SIDE_LEFT) - ps->panel->get_offset(SIDE_RIGHT),
							ps->panel->get_offset(SIDE_TOP) - ps->panel->get_offset(SIDE_BOTTOM));
					if (ps->pre_popup_rect.size + offsets != get_size()) {
						ps->pre_popup_rect = Rect2i();
					}
				}
			}
		} break;
		}
	} break;
	case VIEWPORT_POPUP_MENU: {
		PopupMenuState* pms = _ensure_popup_menu_state();
		if (p_what == NOTIFICATION_VISIBILITY_CHANGED) {
			if (is_visible()) {
				pms->tracker.second.second = HIDE_REASON_NONE;
				PopupTracker::initialize_visible_parents(pms->tracker, this);
			}
			else {
				PopupTracker::deinitialize_visible_parents(pms->tracker, this);
				pms->tracker.second.first = false;
			}
		}
	} break;
	default:
		break;
	}
}

Color Viewport::get_theme_color(const String& p_name, const String& p_theme_type) const
{
	(void)p_name;
	(void)p_theme_type;
	return Color();
}

Window* Viewport::get_parent_visible_window() const
{
	Viewport* cur_vp = get_parent_viewport();
	while (cur_vp) {
		Window* w = node_as_window(cur_vp);
		if (w && w->is_visible()) {
			return w;
		}
		cur_vp = cur_vp->get_parent_viewport();
	}
	return nullptr;
}

void Viewport::_notify_theme_override_changed() {}

bool Viewport::is_layout_rtl() const { return _ensure_window_state()->layout_dir == LAYOUT_DIRECTION_RTL; }

void Viewport::_window_set_visible(bool p_visible) { _ensure_window_state()->visible = p_visible; }

void Viewport::set_visible(bool p_visible)
{
	if (vp_kind == VIEWPORT_FILE_DIALOG) {
		if (p_visible) {
			_update_option_controls();
		}
#ifdef TOOLS_ENABLED
		if (is_part_of_edited_scene()) {
			_window_set_visible(p_visible);
			return;
		}
#endif
		if (_should_use_native_popup()) {
			if (p_visible) {
				_native_popup();
			}
		}
		else {
			_window_set_visible(p_visible);
		}
		return;
	}
	_window_set_visible(p_visible);
}

Ref<Font> Viewport::get_theme_font(String const&, String const&) const { return Ref<Font>(); }

Window* Viewport::get_from_id(DisplayServerEnums::WindowID p_id)
{
	if (p_id == DisplayServerEnums::MAIN_WINDOW_ID) {
		return SceneTree::get_root();
	}
	return nullptr;
}

void Viewport::_window_input(const InputEvent& p_ev) { push_input(p_ev); }

void Viewport::_propagate_window_notification(Node* p_node, int p_what)
{
	if (p_node) {
		p_node->propagate_notification(p_what);
	}
}

void Viewport::_window_popup_base(Rect2i const&) {}

void Viewport::_popup_base(const Rect2i& p_screen_rect)
{
	if (vp_kind == VIEWPORT_FILE_DIALOG) {
#ifdef TOOLS_ENABLED
		if (is_part_of_edited_scene()) {
			_window_popup_base(p_screen_rect);
			return;
		}
#endif
		if (_should_use_native_popup()) {
			_native_popup();
		}
		else {
			_window_popup_base(p_screen_rect);
		}
		return;
	}
	if (vp_kind == VIEWPORT_POPUP_MENU) {
		PopupMenuState* pms = _ensure_popup_menu_state();
		bool native = pms->global_menu.is_valid();
#ifdef TOOLS_ENABLED
		if (is_part_of_edited_scene()) {
			native = false;
		}
#endif
		if (native) {
			_native_popup(p_screen_rect != Rect2i() ? p_screen_rect : Rect2i(get_position(), Size2i()));
		}
		else {
			if (is_inside_tree()) {
				set_flag(FLAG_POPUP, true);
				set_flag(FLAG_NO_FOCUS, !is_embedded());
			}
			pms->moved = Vector2();
			pms->popup_time_msec = OS::get_ticks_msec();
			_window_popup_base(p_screen_rect);
		}
		return;
	}
	_window_popup_base(p_screen_rect);
}

void Viewport::_pre_popup(const Size2i& p_size) { (void)p_size; }

void Viewport::_post_popup()
{
	switch (vp_kind) {
	case VIEWPORT_DIALOG:
		dlg_chrome_post_popup(_ensure_dialog_state()->chrome);
		break;
	case VIEWPORT_FILE_DIALOG:
		dlg_chrome_post_popup(_ensure_file_dialog_state()->chrome);
		break;
	case VIEWPORT_POPUP:
		PopupTracker::post_popup(_ensure_popup_state()->tracker);
		break;
	case VIEWPORT_POPUP_MENU:
		PopupTracker::post_popup(_ensure_popup_menu_state()->tracker);
		break;
	default:
		break;
	}
}

int Viewport::get_theme_font_size(String const&, String const&) const { return 16; }

void Viewport::_update_theme_item_cache() {}

void Viewport::_settings_changed() {}

void Viewport::_make_transient() {}

Ref<Texture2D> Viewport::get_theme_icon(String const&, String const&) const { return Ref<Texture2D>(); }

void Viewport::_event_callback(DisplayServerEnums::WindowEvent) {}

void Viewport::add_theme_font_override(String const&, Ref<Font> const&) {}

void Viewport::_accessibility_notify_exit(Node*) {}

void Viewport::_accessibility_notify_enter(Node*) {}

PackedStringArray Viewport::get_configuration_warnings() const
{
	ERR_MAIN_THREAD_GUARD_V(PackedStringArray());
	PackedStringArray warnings = Node::get_configuration_warnings();

	if (vp.size.x <= 1 || vp.size.y <= 1) {
		warnings.push_back(RTR("The Viewport size must be greater than or equal to 2 pixels on "
							   "both dimensions to render anything."));
	}

#ifdef TOOLS_ENABLED
	if (vp_kind == VIEWPORT_POPUP || vp_kind == VIEWPORT_POPUP_MENU) {
		bool check_style = (vp_kind == VIEWPORT_POPUP_MENU) || _ensure_popup_state()->is_panel;
		if (check_style && !DisplayServer::is_window_transparency_available() &&
			!GLOBAL_GET_CACHED(bool, "display/window/subwindows/embed_subwindows")) {
			Ref<StyleBox> sb = (vp_kind == VIEWPORT_POPUP_MENU)
				? _ensure_popup_menu_state()->tc_panel_style
				: _ensure_popup_state()->tc_panel_style;
			if (sb.is_valid() && sb->get_style_type() == StyleBox::STYLE_FLAT &&
				(sb->get_shadow_size() > 0 || sb->get_corner_radius(CORNER_TOP_LEFT) > 0 ||
					sb->get_corner_radius(CORNER_TOP_RIGHT) > 0 ||
					sb->get_corner_radius(CORNER_BOTTOM_LEFT) > 0 ||
					sb->get_corner_radius(CORNER_BOTTOM_RIGHT) > 0)) {
				warnings.push_back(RTR(
					"The current theme style has shadows and/or rounded corners for popups, but those "
					"won't display correctly if \"display/window/per_pixel_transparency/allowed\" "
					"isn't enabled in the Project Settings, nor if it isn't supported."));
			}
		}
	}
#endif

	return warnings;
}

bool Viewport::_property_can_revert(const String& p_name) const
{
	if (vp_kind == VIEWPORT_POPUP_MENU) {
		return _ensure_popup_menu_state()->property_helper.property_can_revert(p_name);
	}
	if (vp_kind == VIEWPORT_FILE_DIALOG) {
		return _ensure_file_dialog_state()->property_helper.property_can_revert(p_name);
	}
	return false;
}

Viewport::HideReason Viewport::get_hide_reason() const
{
	if (vp_kind == VIEWPORT_POPUP_MENU) {
		return _ensure_popup_menu_state()->tracker.second.second;
	}
	if (vp_kind == VIEWPORT_POPUP) {
		return _ensure_popup_state()->tracker.second.second;
	}
	return HIDE_REASON_NONE;
}

#include "servers/display/display_server.hh"
#include "servers/display/display_server.hh"
#include "servers/display/display_server.hh"

void fill_default_theme(Ref<Theme> &theme, const Ref<Font> &default_font, const Ref<Font> &bold_font, const Ref<Font> &bold_italics_font, const Ref<Font> &italics_font, Ref<Texture2D> &default_icon, Ref<StyleBox> &default_style, float p_scale);
void make_default_theme(float p_scale, Ref<Font> p_font, TextServer::SubpixelPositioning p_font_subpixel = TextServer::SUBPIXEL_POSITIONING_AUTO, TextServer::Hinting p_font_hinting = TextServer::HINTING_LIGHT, TextServer::FontAntialiasing p_font_antialiased = TextServer::FONT_ANTIALIASING_GRAY, bool p_font_msdf = false, bool p_font_generate_mipmaps = false);

#include "servers/display/display_server.hh"

// ---------------------------------------------------------------------------
// ThemeDB
// ---------------------------------------------------------------------------

void ThemeDB::initialize()
{
	if (!data) {
		data = memnew(Data);
	}
}

void ThemeDB::finalize()
{
	if (!data) {
		return;
	}
	_finalize_theme_contexts();
	data->default_theme.unref();
	data->project_theme.unref();
	data->fallback_font.unref();
	data->fallback_icon.unref();
	data->fallback_stylebox.unref();
	memdelete(data);
	data = nullptr;
}

void ThemeDB::initialize_theme()
{
	if (!data) {
		return;
	}
	if (Renderer::data) {
		make_default_theme(1.0, Ref<Font>());
	}
	_init_default_theme_context();
}

void ThemeDB::initialize_theme_noproject()
{
	if (!data) {
		return;
	}
	if (Renderer::data) {
		make_default_theme(1.0, Ref<Font>());
	}
	_init_default_theme_context();
}

void ThemeDB::finalize_theme()
{
	if (!data) {
		return;
	}
	if (!Renderer::data) {
		WARN_PRINT("Finalizing theme when there is no Renderer is an error; check the order "
				   "of operations.");
	}
	_finalize_theme_contexts();
	data->default_theme.unref();
	data->fallback_font.unref();
	data->fallback_icon.unref();
	data->fallback_stylebox.unref();
}

// Global Theme resources.

void ThemeDB::set_default_theme(const Ref<Theme>& p_default)
{
	if (data) {
		data->default_theme = p_default;
	}
}

Ref<Theme> ThemeDB::get_default_theme() { return data ? data->default_theme : Ref<Theme>(); }

void ThemeDB::set_project_theme(const Ref<Theme>& p_project_default)
{
	if (data) {
		data->project_theme = p_project_default;
	}
}

Ref<Theme> ThemeDB::get_project_theme() { return data ? data->project_theme : Ref<Theme>(); }

void ThemeDB::set_fallback_base_scale(float p_base_scale)
{
	if (data) {
		data->fallback_base_scale = p_base_scale;
	}
}

float ThemeDB::get_fallback_base_scale() { return data ? data->fallback_base_scale : 1.0f; }

void ThemeDB::set_fallback_font(const Ref<Font>& p_font)
{
	if (data) {
		data->fallback_font = p_font;
	}
}

Ref<Font> ThemeDB::get_fallback_font() { return data ? data->fallback_font : Ref<Font>(); }

void ThemeDB::set_fallback_font_size(int p_font_size)
{
	if (data) {
		data->fallback_font_size = p_font_size;
	}
}

int ThemeDB::get_fallback_font_size() { return data ? data->fallback_font_size : 16; }

void ThemeDB::set_fallback_icon(const Ref<Texture2D>& p_icon)
{
	if (data) {
		data->fallback_icon = p_icon;
	}
}

Ref<Texture2D> ThemeDB::get_fallback_icon()
{
	return data ? data->fallback_icon : Ref<Texture2D>();
}

void ThemeDB::set_fallback_stylebox(const Ref<StyleBox>& p_stylebox)
{
	if (data) {
		data->fallback_stylebox = p_stylebox;
	}
}

Ref<StyleBox> ThemeDB::get_fallback_stylebox()
{
	return data ? data->fallback_stylebox : Ref<StyleBox>();
}

void ThemeDB::get_native_type_dependencies(const String& p_base_type, Vector<String>& r_result)
{
	(void)r_result;
	if (p_base_type == String()) {
		return;
	}
}

void ThemeDB::_init_default_theme_context()
{
	if (!data) {
		return;
	}
	if (data->default_theme_context) {
		memdelete(data->default_theme_context);
	}
	data->default_theme_context = memnew(ThemeContext);
	Vector<Ref<Theme>> themes;

#ifdef TOOLS_ENABLED
	if (!Engine::is_editor_hint()) {
		themes.push_back(data->project_theme);
	}
#else
	themes.push_back(data->project_theme);
#endif
	themes.push_back(data->default_theme);
	data->default_theme_context->set_themes(themes);
}

void ThemeDB::_finalize_theme_contexts()
{
	if (!data) {
		return;
	}
	if (data->default_theme_context) {
		memdelete(data->default_theme_context);
		data->default_theme_context = nullptr;
	}
	while (data->theme_contexts.size()) {
		HashMap<Node*, ThemeContext*>::Iterator E = data->theme_contexts.begin();
		memdelete(E->value);
		data->theme_contexts.remove(E);
	}
}

ThemeContext* ThemeDB::create_theme_context(Node* p_node, Vector<Ref<Theme>>& p_themes)
{
	(void)p_node;
	(void)p_themes;
	return nullptr;
}

void ThemeDB::destroy_theme_context(Node* p_node)
{
	if (!data || !data->theme_contexts.has(p_node)) {
		return;
	}
	memdelete(data->theme_contexts[p_node]);
	data->theme_contexts.erase(p_node);
}

ThemeContext* ThemeDB::get_theme_context(Node* p_node)
{
	if (!data || !data->theme_contexts.has(p_node)) {
		return nullptr;
	}
	return data->theme_contexts[p_node];
}

ThemeContext* ThemeDB::get_default_theme_context()
{
	return data ? data->default_theme_context : nullptr;
}

ThemeContext* ThemeDB::get_nearest_theme_context(Node* p_for_node)
{
	if (!data || !p_for_node) {
		return nullptr;
	}
	ERR_FAIL_COND_V(!p_for_node->is_inside_tree(), nullptr);
	Node* parent_node = p_for_node->get_parent();
	while (parent_node) {
		if (data->theme_contexts.has(parent_node)) {
			return data->theme_contexts[parent_node];
		}
		parent_node = parent_node->get_parent();
	}
	return nullptr;
}

// Theme item binding.

void ThemeDB::bind_class_item(Theme::DataType p_data_type, const String& p_class_name,
	const String& p_prop_name, const String& p_item_name, ThemeItemSetter p_setter)
{
	if (!data) {
		return;
	}
	ERR_FAIL_COND_MSG(data->theme_item_binds[p_class_name].has(p_prop_name),
		vformat("Failed to bind theme item '%s' in class '%s': already bound", p_prop_name,
			p_class_name));
	ThemeItemBind bind;
	bind.data_type = p_data_type;
	bind.class_name = p_class_name;
	bind.item_name = p_item_name;
	bind.setter = p_setter;
	data->theme_item_binds[p_class_name][p_prop_name] = bind;
	data->theme_item_binds_list[p_class_name].push_back(bind);
}

void ThemeDB::bind_class_external_item(Theme::DataType p_data_type, const String& p_class_name,
	const String& p_prop_name, const String& p_item_name, const String& p_type_name,
	ThemeItemSetter p_setter)
{
	if (!data) {
		return;
	}
	ERR_FAIL_COND_MSG(data->theme_item_binds[p_class_name].has(p_prop_name),
		vformat("Failed to bind theme item '%s' in class '%s': already bound", p_prop_name,
			p_class_name));
	ThemeItemBind bind;
	bind.data_type = p_data_type;
	bind.class_name = p_class_name;
	bind.item_name = p_item_name;
	bind.type_name = p_type_name;
	bind.external = true;
	bind.setter = p_setter;
	data->theme_item_binds[p_class_name][p_prop_name] = bind;
	data->theme_item_binds_list[p_class_name].push_back(bind);
}

void ThemeDB::update_class_instance_items(Node* p_instance) { (void)p_instance; }

void ThemeDB::get_class_items(const String& p_class_name, List<ThemeItemBind>* r_list,
	bool p_include_inherited, Theme::DataType p_filter_type)
{
	if (!data) {
		return;
	}
	List<String> class_hierarchy;
	String class_name = p_class_name;
	while (class_name != String()) {
		class_hierarchy.push_front(class_name);
	}
	HashSet<String> inherited_props;
	for (const String& theme_type : class_hierarchy) {
		HashMap<String, List<ThemeItemBind>>::Iterator E =
			data->theme_item_binds_list.find(theme_type);
		if (E) {
			for (const ThemeItemBind& F : E->value) {
				if (p_filter_type != Theme::DATA_TYPE_MAX && F.data_type != p_filter_type) {
					continue;
				}
				if (inherited_props.has(F.item_name)) {
					continue;
				}
				if (F.external || F.class_name != p_class_name) {
					inherited_props.insert(F.item_name);
					if (!p_include_inherited) {
						continue;
					}
				}
				r_list->push_back(F);
			}
		}
	}
}

void ThemeDB::_sort_theme_items()
{
	if (!data) {
		return;
	}
	auto sort_by_type = [](const ThemeDB::ThemeItemBind& l, const ThemeDB::ThemeItemBind& r) { return l.data_type < r.data_type; };
	for (KeyValue<String, List<ThemeDB::ThemeItemBind>>& E : data->theme_item_binds_list) {
		E.value.sort_custom<decltype(sort_by_type)>(sort_by_type);
	}
}

// ---------------------------------------------------------------------------
// ThemeContext
// ---------------------------------------------------------------------------

const Vector<Ref<Theme>> ThemeContext::get_themes() const { return themes; }

Ref<Theme> ThemeContext::get_fallback_theme() const
{
	if (themes.is_empty()) {
		return ThemeDB::get_default_theme();
	}
	return themes[themes.size() - 1];
}

void ThemeContext::set_themes(Vector<Ref<Theme>>&) {}

#include "servers/display/display_server.hh"
#include "servers/display/display_server.hh"

// ---------------------------------------------------------------------------
// ThemeOwner
// ---------------------------------------------------------------------------

Node* ThemeOwner::_get_next_owner_node(Node* p_from_node) const
{
	Node n = Node();
	return &n;
}

Ref<Theme> ThemeOwner::_get_owner_node_theme(Node* p_owner_node) const
{
	Ref<Theme> t = memnew(Theme);
	return t;
}

ThemeContext* ThemeOwner::_get_active_owner_context() const
{
	if (owner_context) {
		return owner_context;
	}

	return ThemeDB::get_default_theme_context();
}

bool ThemeOwner::has_theme_item_in_types(
	Theme::DataType p_data_type, const String& p_name, const Vector<String>& p_theme_types)
{
	ERR_FAIL_COND_V_MSG(
		p_theme_types.is_empty(), false, "At least one theme type must be specified.");

	// First, look through each control or window node in the branch, until no valid parent can be
	// found. Only nodes with a theme resource attached are considered.
	Node* current_owner = owner_node;

	while (current_owner) {
		// For each theme resource check the theme types provided and see if p_name exists with any
		// of them.
		for (const String& E : p_theme_types) {
			Ref<Theme> owner_theme = _get_owner_node_theme(current_owner);

			if (owner_theme.is_valid() && owner_theme->has_theme_item(p_data_type, p_name, E)) {
				return true;
			}
		}

		current_owner = _get_next_owner_node(current_owner);
	}

	// Second, check global themes from the appropriate context.
	ThemeContext* global_context = _get_active_owner_context();
	for (const Ref<Theme>& theme : global_context->get_themes()) {
		if (theme.is_valid()) {
			for (const String& E : p_theme_types) {
				if (theme->has_theme_item(p_data_type, p_name, E)) {
					return true;
				}
			}
		}
	}

	// Finally, if no match exists, return false.
	return false;
}

float ThemeOwner::get_theme_default_base_scale()
{
	Node* current_owner = owner_node;

	while (current_owner) {
		Ref<Theme> owner_theme = _get_owner_node_theme(current_owner);

		if (owner_theme.is_valid() && owner_theme->has_default_base_scale()) {
			return owner_theme->get_default_base_scale();
		}

		current_owner = _get_next_owner_node(current_owner);
	}

	ThemeContext* global_context = _get_active_owner_context();
	for (const Ref<Theme>& theme : global_context->get_themes()) {
		if (theme.is_valid()) {
			if (theme->has_default_base_scale()) {
				return theme->get_default_base_scale();
			}
		}
	}

	return ThemeDB::get_fallback_base_scale();
}

Ref<Font> ThemeOwner::get_theme_default_font()
{
	Node* current_owner = owner_node;

	while (current_owner) {
		Ref<Theme> owner_theme = _get_owner_node_theme(current_owner);

		if (owner_theme.is_valid() && owner_theme->has_default_font()) {
			return owner_theme->get_default_font();
		}

		current_owner = _get_next_owner_node(current_owner);
	}

	ThemeContext* global_context = _get_active_owner_context();
	for (const Ref<Theme>& theme : global_context->get_themes()) {
		if (theme.is_valid()) {
			if (theme->has_default_font()) {
				return theme->get_default_font();
			}
		}
	}

	return ThemeDB::get_fallback_font();
}

int ThemeOwner::get_theme_default_font_size()
{
	Node* current_owner = owner_node;

	while (current_owner) {
		Ref<Theme> owner_theme = _get_owner_node_theme(current_owner);

		if (owner_theme.is_valid() && owner_theme->has_default_font_size()) {
			return owner_theme->get_default_font_size();
		}

		current_owner = _get_next_owner_node(current_owner);
	}

	ThemeContext* global_context = _get_active_owner_context();
	for (const Ref<Theme>& theme : global_context->get_themes()) {
		if (theme.is_valid()) {
			if (theme->has_default_font_size()) {
				return theme->get_default_font_size();
			}
		}
	}

	return ThemeDB::get_fallback_font_size();
}

void ThemeOwner::set_owner_node(Node*) {}

void ThemeOwner::set_owner_context(ThemeContext*, bool) {}

void ThemeOwner::propagate_theme_changed(Node*, Node*, bool, bool) {}

#include "servers/display/display_server.hh"
#include "servers/display/display_server.hh"
#include "main/splash.gen.h"
#include "servers/display/display_server.hh"

#ifdef BROTLI_ENABLED
#include "main/splash.gen.h"
#endif

// ---------------------------------------------------------------------------
// Default Theme
// ---------------------------------------------------------------------------

static const int default_font_size = 16;

static float scale = 1.0;

static const int default_margin = 4;
static const int default_corner_radius = 3;

static Ref<StyleBox> make_flat_stylebox(Color p_color, float p_margin_left = default_margin,
	float p_margin_top = default_margin, float p_margin_right = default_margin,
	float p_margin_bottom = default_margin, int p_corner_radius = default_corner_radius,
	bool p_draw_center = true, int p_border_width = 0)
{
	Ref<StyleBox> style(memnew(StyleBox(StyleBox::STYLE_FLAT)));
	style->set_bg_color(p_color);
	style->set_content_margin_individual(Math::round(p_margin_left * scale),
		Math::round(p_margin_top * scale), Math::round(p_margin_right * scale),
		Math::round(p_margin_bottom * scale));

	style->set_corner_radius_all(Math::round(p_corner_radius * scale));
	style->set_anti_aliased(true);
	// Adjust level of detail based on the corners' effective sizes.
	style->set_corner_detail(MIN(Math::ceil(1.5 * p_corner_radius), 6) * scale);

	style->set_draw_center(p_draw_center);
	style->set_border_width_all(Math::round(p_border_width * scale));

	return style;
}

static Ref<StyleBox> sb_expand(
	Ref<StyleBox> p_sbox, float p_left, float p_top, float p_right, float p_bottom)
{
	p_sbox->set_expand_margin(SIDE_LEFT, Math::round(p_left * scale));
	p_sbox->set_expand_margin(SIDE_TOP, Math::round(p_top * scale));
	p_sbox->set_expand_margin(SIDE_RIGHT, Math::round(p_right * scale));
	p_sbox->set_expand_margin(SIDE_BOTTOM, Math::round(p_bottom * scale));
	return p_sbox;
}

static Ref<StyleBox> make_empty_stylebox(float p_margin_left = -1, float p_margin_top = -1,
	float p_margin_right = -1, float p_margin_bottom = -1)
{
	Ref<StyleBox> style(memnew(StyleBox(StyleBox::STYLE_EMPTY)));
	style->set_content_margin_individual(Math::round(p_margin_left * scale),
		Math::round(p_margin_top * scale), Math::round(p_margin_right * scale),
		Math::round(p_margin_bottom * scale));
	return style;
}

void make_default_theme(float p_scale, Ref<Font> p_font,
	TextServer::SubpixelPositioning p_font_subpixel, TextServer::Hinting p_font_hinting,
	TextServer::FontAntialiasing p_font_antialiasing, bool p_font_msdf,
	bool p_font_generate_mipmaps)
{
	Ref<Theme> t;
	t.instantiate();
	Ref<StyleBox> default_style;
	Ref<Texture2D> default_icon;
	Ref<Font> default_font;
	Ref<Font> bold_font;
	Ref<Font> bold_italics_font;
	Ref<Font> italics_font;
	float default_scale = CLAMP(p_scale, 0.5, 8.0);
	if (p_font.is_valid()) {
		// Use the custom font defined in the Project Settings.
		default_font = p_font;
	}
	else {
		// Use the default DynamicFont (separate from the editor font).
		// The default DynamicFont is chosen to have a small file size since it's
		// embedded in both editor and export template binaries.
		Ref<Font> dynamic_font;
		dynamic_font.instantiate(Font::KIND_FILE);
#ifdef BROTLI_ENABLED
		dynamic_font->set_data_ptr(_font_OpenSans_SemiBold, _font_OpenSans_SemiBold_size);
		dynamic_font->set_subpixel_positioning(p_font_subpixel);
		dynamic_font->set_hinting(p_font_hinting);
		dynamic_font->set_antialiasing(p_font_antialiasing);
		dynamic_font->set_multichannel_signed_distance_field(p_font_msdf);
		dynamic_font->set_generate_mipmaps(p_font_generate_mipmaps);
#endif
		default_font = dynamic_font;
	}
	if (default_font.is_valid()) {
		bold_font.instantiate(Font::KIND_VARIATION);
		bold_font->set_base_font(default_font);
		bold_font->set_variation_embolden(1.2);
		bold_italics_font.instantiate(Font::KIND_VARIATION);
		bold_italics_font->set_base_font(default_font);
		bold_italics_font->set_variation_embolden(1.2);
		bold_italics_font->set_variation_transform(Transform2D(1.0, 0.2, 0.0, 1.0, 0.0, 0.0));
		italics_font.instantiate(Font::KIND_VARIATION);
		italics_font->set_base_font(default_font);
		italics_font->set_variation_transform(Transform2D(1.0, 0.2, 0.0, 1.0, 0.0, 0.0));
	}
	fill_default_theme(t, default_font, bold_font, bold_italics_font, italics_font, default_icon,
		default_style, default_scale);
	ThemeDB::set_default_theme(t);
	ThemeDB::set_fallback_base_scale(default_scale);
	ThemeDB::set_fallback_icon(default_icon);
	ThemeDB::set_fallback_stylebox(default_style);
	ThemeDB::set_fallback_font(default_font);
	ThemeDB::set_fallback_font_size(default_font_size * default_scale);
}

void fill_default_theme(Ref<Theme>& r_theme, const Ref<Font>& p_font, const Ref<Font>& p_bold_font,
	const Ref<Font>& p_bold_italics_font, const Ref<Font>& p_italics_font, Ref<Texture2D>& r_icons,
	Ref<StyleBox>& r_style, float p_scale)
{
}

#include "servers/display/display_server.hh"
#include "servers/display/display_server.hh"
#include "servers/display/display_server.hh"
#include "servers/display/display_server.hh"
#include "servers/display/display_server.hh"
#include "servers/display/display_server.hh"
#include "servers/display/display_server.hh"
#include "servers/display/display_server.hh"

#ifdef TOOLS_ENABLED
#endif

// ---------------------------------------------------------------------------
// DialogChrome & Dialog
// ---------------------------------------------------------------------------

void dlg_chrome_init_controls(DialogChrome& r_c, Window* p_owner)
{
	p_owner->set_wrap_controls(true);
	p_owner->set_visible(false);
	p_owner->set_transient(true);
	p_owner->set_exclusive(true);
	p_owner->set_clamp_to_embedder(true);
	p_owner->set_keep_title_visible(true);

	tuple_get<1>(r_c) = memnew(Panel);
	p_owner->add_child(tuple_get<1>(r_c), false, Node::INTERNAL_MODE_FRONT);

	tuple_get<2>(r_c) = memnew(Label);
	tuple_get<2>(r_c)->set_anchors_and_offsets_preset(Control::PRESET_FULL_RECT);
	p_owner->add_child(tuple_get<2>(r_c), false, Node::INTERNAL_MODE_FRONT);

	tuple_get<3>(r_c) = Control::create_hbox();
	p_owner->add_child(tuple_get<3>(r_c), false, Node::INTERNAL_MODE_FRONT);

	tuple_get<4>(r_c) = memnew(Button);
	tuple_get<4>(r_c)->set_text(tuple_get<9>(r_c));
	tuple_get<3>(r_c)->add_child(tuple_get<4>(r_c));

	if (tuple_get<6>(r_c)) {
		tuple_get<5>(r_c) = memnew(Button);
		tuple_get<5>(r_c)->set_text("Cancel");
		tuple_get<3>(r_c)->add_child(tuple_get<5>(r_c));
		if (dlg_chrome_swap_cancel_ok) {
			tuple_get<3>(r_c)->move_child(tuple_get<5>(r_c), 0);
		}
	}
}

bool dlg_chrome_handle_escape_input(const DialogChrome& r_c, const InputEvent& p_event)
{
	return tuple_get<11>(r_c) && p_event.is_action_pressed(SNAME("ui_close_dialog"), false, true);
}

bool dlg_chrome_should_cancel_on_parent_focus(const DialogChrome& r_c, const Window* p_owner)
{
	return tuple_get<7>(r_c) && !p_owner->is_exclusive() && p_owner->get_flag(Window::FLAG_POPUP);
}

void dlg_chrome_update_child_rects(DialogChrome&, Window*) {}

void dlg_chrome_update_ok_text(DialogChrome& r_c, Window* p_owner)
{
	if (!tuple_get<4>(r_c)) {
		return;
	}
	String prev_text = tuple_get<4>(r_c)->get_text();
	String new_text = tuple_get<8>(r_c).is_empty() ? tuple_get<9>(r_c) : tuple_get<8>(r_c);

	if (new_text == prev_text) {
		return;
	}
	tuple_get<4>(r_c)->set_text(new_text);

	p_owner->child_controls_changed();
	if (p_owner->is_visible()) {
		dlg_chrome_update_child_rects(r_c, p_owner);
	}
}

void dlg_chrome_set_default_ok_text(DialogChrome& r_c, Window* p_owner, const String& p_text)
{
	tuple_get<9>(r_c) = p_text;
	dlg_chrome_update_ok_text(r_c, p_owner);
}

void dlg_chrome_set_cancel_button_text(DialogChrome& r_c, const String& p_cancel_button_text)
{
	if (tuple_get<5>(r_c)) {
		tuple_get<5>(r_c)->set_text(p_cancel_button_text);
	}
}

String dlg_chrome_get_cancel_button_text(const DialogChrome& r_c)
{
	return tuple_get<5>(r_c) ? tuple_get<5>(r_c)->get_text() : String();
}

void dlg_chrome_set_text(DialogChrome& r_c, Window* p_owner, const String& p_text)
{
	if (!tuple_get<2>(r_c) || tuple_get<2>(r_c)->get_text() == p_text) {
		return;
	}

	tuple_get<2>(r_c)->set_text(p_text);

	p_owner->child_controls_changed();
	if (p_owner->is_visible()) {
		dlg_chrome_update_child_rects(r_c, p_owner);
	}
}

String dlg_chrome_get_text(const DialogChrome& r_c)
{
	return tuple_get<2>(r_c) ? tuple_get<2>(r_c)->get_text() : String();
}

void dlg_chrome_set_autowrap(DialogChrome& r_c, bool p_autowrap)
{
	if (tuple_get<2>(r_c)) {
		tuple_get<2>(r_c)->set_autowrap_mode(
			p_autowrap ? TextServer::AUTOWRAP_WORD : TextServer::AUTOWRAP_OFF);
	}
}

bool dlg_chrome_has_autowrap(const DialogChrome& r_c)
{
	return tuple_get<2>(r_c) && tuple_get<2>(r_c)->get_autowrap_mode() != TextServer::AUTOWRAP_OFF;
}

void dlg_chrome_set_ok_button_text(DialogChrome& r_c, Window* p_owner, const String& p_ok_button_text)
{
	tuple_get<8>(r_c) = p_ok_button_text;
	dlg_chrome_update_ok_text(r_c, p_owner);
}

void Viewport::_text_submitted(const String& p_text)
{
	(void)p_text;
	if (get_ok_button() && get_ok_button()->is_disabled()) {
		return;
	}
	_ok_pressed();
}

void Viewport::set_swap_cancel_ok(bool p_swap) { dlg_chrome_swap_cancel_ok = p_swap; }

void Viewport::_dialog_cancel_pressed()
{
	hide();
}

void Viewport::_dialog_update_child_rects()
{
	DialogChrome& ch = (vp_kind == VIEWPORT_FILE_DIALOG)
		? _ensure_file_dialog_state()->chrome
		: _ensure_dialog_state()->chrome;
	dlg_chrome_update_child_rects(ch, this);
}

void Viewport::_ok_pressed()
{
	DialogChrome& ch = (vp_kind == VIEWPORT_FILE_DIALOG)
		? _ensure_file_dialog_state()->chrome
		: _ensure_dialog_state()->chrome;
	if (tuple_get<10>(ch)) {
		hide();
	}
}

Label* Viewport::get_label()
{
	DialogChrome& ch = (vp_kind == VIEWPORT_FILE_DIALOG)
		? _ensure_file_dialog_state()->chrome
		: _ensure_dialog_state()->chrome;
	return tuple_get<2>(ch);
}

Button* Viewport::get_ok_button()
{
	DialogChrome& ch = (vp_kind == VIEWPORT_FILE_DIALOG)
		? _ensure_file_dialog_state()->chrome
		: _ensure_dialog_state()->chrome;
	return tuple_get<4>(ch);
}

Button* Viewport::get_cancel_button()
{
	DialogChrome& ch = (vp_kind == VIEWPORT_FILE_DIALOG)
		? _ensure_file_dialog_state()->chrome
		: _ensure_dialog_state()->chrome;
	return tuple_get<5>(ch);
}

void Viewport::set_cancel_button_enabled(bool p_enabled)
{
	DialogChrome& ch = (vp_kind == VIEWPORT_FILE_DIALOG)
		? _ensure_file_dialog_state()->chrome
		: _ensure_dialog_state()->chrome;
	tuple_get<6>(ch) = p_enabled;
}

bool Viewport::is_cancel_button_enabled() const
{
	const DialogChrome& ch = (vp_kind == VIEWPORT_FILE_DIALOG)
		? _ensure_file_dialog_state()->chrome
		: _ensure_dialog_state()->chrome;
	return tuple_get<6>(ch);
}

void Viewport::set_cancel_button_text(String p_cancel_button_text)
{
	DialogChrome& ch = (vp_kind == VIEWPORT_FILE_DIALOG)
		? _ensure_file_dialog_state()->chrome
		: _ensure_dialog_state()->chrome;
	dlg_chrome_set_cancel_button_text(ch, p_cancel_button_text);
}

String Viewport::get_cancel_button_text() const
{
	const DialogChrome& ch = (vp_kind == VIEWPORT_FILE_DIALOG)
		? _ensure_file_dialog_state()->chrome
		: _ensure_dialog_state()->chrome;
	return dlg_chrome_get_cancel_button_text(ch);
}

void Viewport::set_hide_on_ok(bool p_hide)
{
	DialogChrome& ch = (vp_kind == VIEWPORT_FILE_DIALOG)
		? _ensure_file_dialog_state()->chrome
		: _ensure_dialog_state()->chrome;
	tuple_get<10>(ch) = p_hide;
}

bool Viewport::get_hide_on_ok() const
{
	const DialogChrome& ch = (vp_kind == VIEWPORT_FILE_DIALOG)
		? _ensure_file_dialog_state()->chrome
		: _ensure_dialog_state()->chrome;
	return tuple_get<10>(ch);
}

void Viewport::set_close_on_escape(bool p_enable)
{
	DialogChrome& ch = (vp_kind == VIEWPORT_FILE_DIALOG)
		? _ensure_file_dialog_state()->chrome
		: _ensure_dialog_state()->chrome;
	tuple_get<11>(ch) = p_enable;
}

bool Viewport::get_close_on_escape() const
{
	const DialogChrome& ch = (vp_kind == VIEWPORT_FILE_DIALOG)
		? _ensure_file_dialog_state()->chrome
		: _ensure_dialog_state()->chrome;
	return tuple_get<11>(ch);
}

void Viewport::set_text(String p_text)
{
	DialogChrome& ch = (vp_kind == VIEWPORT_FILE_DIALOG)
		? _ensure_file_dialog_state()->chrome
		: _ensure_dialog_state()->chrome;
	dlg_chrome_set_text(ch, this, p_text);
}

String Viewport::get_text() const
{
	const DialogChrome& ch = (vp_kind == VIEWPORT_FILE_DIALOG)
		? _ensure_file_dialog_state()->chrome
		: _ensure_dialog_state()->chrome;
	return dlg_chrome_get_text(ch);
}

void Viewport::set_autowrap(bool p_autowrap)
{
	DialogChrome& ch = (vp_kind == VIEWPORT_FILE_DIALOG)
		? _ensure_file_dialog_state()->chrome
		: _ensure_dialog_state()->chrome;
	dlg_chrome_set_autowrap(ch, p_autowrap);
}

bool Viewport::has_autowrap() const
{
	const DialogChrome& ch = (vp_kind == VIEWPORT_FILE_DIALOG)
		? _ensure_file_dialog_state()->chrome
		: _ensure_dialog_state()->chrome;
	return dlg_chrome_has_autowrap(ch);
}

void Viewport::set_ok_button_text(String p_ok_button_text)
{
	DialogChrome& ch = (vp_kind == VIEWPORT_FILE_DIALOG)
		? _ensure_file_dialog_state()->chrome
		: _ensure_dialog_state()->chrome;
	dlg_chrome_set_ok_button_text(ch, this, p_ok_button_text);
}

String Viewport::get_ok_button_text() const
{
	const DialogChrome& ch = (vp_kind == VIEWPORT_FILE_DIALOG)
		? _ensure_file_dialog_state()->chrome
		: _ensure_dialog_state()->chrome;
	return tuple_get<8>(ch);
}

Control* Viewport::get_vbox() { return _ensure_file_dialog_state()->main_vbox; }

LineEdit* Viewport::get_line_edit() { return _ensure_file_dialog_state()->filename_edit; }

ItemList* Viewport::get_file_item_list() { return _ensure_file_dialog_state()->file_list; }

Color Viewport::_get_folder_color(const String& p_path) const
{
	(void)p_path;
	return _ensure_file_dialog_state()->tc_folder_icon_color;
}

// ---------------------------------------------------------------------------
// FileDialog
// ---------------------------------------------------------------------------

void Viewport::popup_file_dialog()
{
	popup_centered_clamped(Vector2(1050, 700) * get_theme_default_base_scale(), 0.8f);
	_focus_file_text();
}

void Viewport::_focus_file_text()
{
	int lp = _ensure_file_dialog_state()->filename_edit->get_text().rfind_char('.');
	if (lp != -1) {
		_ensure_file_dialog_state()->filename_edit->select(0, lp);
		if (_ensure_file_dialog_state()->filename_edit->is_inside_tree() && !is_part_of_edited_scene()) {
			_ensure_file_dialog_state()->filename_edit->grab_focus();
		}
	}
}

bool Viewport::_can_use_native_popup() const
{
	if (_ensure_file_dialog_state()->access == ACCESS_RESOURCES || _ensure_file_dialog_state()->access == ACCESS_USERDATA || _ensure_file_dialog_state()->options.size() > 0) {
		return DisplayServer::has_feature(
			DisplayServerEnums::FEATURE_NATIVE_DIALOG_FILE_EXTRA);
	}
	return DisplayServer::has_feature(
		DisplayServerEnums::FEATURE_NATIVE_DIALOG_FILE);
}

Vector2i Viewport::_get_list_mode_icon_size() const { return _ensure_file_dialog_state()->tc_file->get_size(); }

void Viewport::_clear_changed_status()
{
	_ensure_file_dialog_state()->favorites_changed = false;
	_ensure_file_dialog_state()->recents_changed = false;
}

bool Viewport::_should_use_native_popup() const
{
	return _can_use_native_popup() && (_ensure_file_dialog_state()->use_native_dialog || OS::is_sandboxed());
}

Vector<String> Viewport::get_selected_files() const
{
	const String current_dir = _ensure_file_dialog_state()->dir_access->get_current_dir();
	Vector<String> list;
	for (int idx : _ensure_file_dialog_state()->file_list->get_selected_items()) {
		list.push_back(current_dir.path_join(_ensure_file_dialog_state()->file_list->get_item_text(idx)));
	}
	return list;
}

void Viewport::_dir_submitted(String p_dir)
{
	String new_dir = OS::expand_path(p_dir);
#ifdef WINDOWS_ENABLED
	if (_ensure_file_dialog_state()->root_prefix.is_empty() &&
		_ensure_file_dialog_state()->drives && _ensure_file_dialog_state()->drives->is_visible() &&
		!new_dir.is_network_share_path() && new_dir.is_absolute_path() &&
		new_dir.find(":/") == -1 && new_dir.find(":\\") == -1) {
		// Non network path without X:/ prefix on Windows, add drive letter.
		Ref<DirAccess> da = _ensure_file_dialog_state()->dir_access;
		int drv = _ensure_file_dialog_state()->selected_drive;
		if (da.is_valid() && drv >= 0 && drv < da->get_drive_count()) {
			new_dir = da->get_drive(drv).path_join(new_dir);
		}
	}
#endif
	if (!_ensure_file_dialog_state()->root_prefix.is_empty()) {
		new_dir = _ensure_file_dialog_state()->root_prefix.path_join(new_dir);
	}
	_change_dir(new_dir);
	if (_ensure_file_dialog_state()->mode != FILE_MODE_SAVE_FILE) {
		_ensure_file_dialog_state()->filename_edit->set_text("");
	}
	_push_history();
}

void Viewport::_file_dialog_cancel_pressed()
{
	_ensure_file_dialog_state()->filename_edit->set_text("");
	hide();
}

void Viewport::_go_up()
{
	_change_dir(get_current_dir().trim_suffix("/").get_base_dir());
	_push_history();
}

int Viewport::_get_selected_file_idx()
{
	const PackedInt32Array selected = _ensure_file_dialog_state()->file_list->get_selected_items();
	return selected.is_empty() ? -1 : selected[0];
}

void Viewport::update_file_name()
{
	int idx = _ensure_file_dialog_state()->filter->get_selected() - 1;
	if ((idx == -1 && _ensure_file_dialog_state()->filter->get_item_count() == 2) ||
		(_ensure_file_dialog_state()->filter->get_item_count() > 2 && idx >= 0 && idx < _ensure_file_dialog_state()->filter->get_item_count() - 2)) {
		if (idx == -1) {
			idx += 1;
		}
		String filter_str = _ensure_file_dialog_state()->filters[idx];
		String file_str = _ensure_file_dialog_state()->filename_edit->get_text();
		String base_name = file_str.get_basename();
		Vector<String> filter_substr = filter_str.split(";");
		if (filter_substr.size() >= 2) {
			file_str = base_name + "." + filter_substr[0].strip_edges().get_extension().to_lower();
		}
		else {
			file_str = base_name + "." + filter_str.strip_edges().get_extension().to_lower();
		}
		_ensure_file_dialog_state()->filename_edit->set_text(file_str);
	}
}

void Viewport::_empty_clicked(const Vector2& p_pos, MouseButton p_button)
{
	if (p_button == MouseButton::RIGHT) {
		_popup_menu(p_pos, -1);
	}
	else if (p_button == MouseButton::LEFT) {
		deselect_all();
	}
}

void Viewport::_item_clicked(int p_item, const Vector2& p_pos, MouseButton p_button)
{
	if (p_button == MouseButton::RIGHT) {
		_popup_menu(p_pos, p_item);
	}
}

void Viewport::_filter_selected(int)
{
	update_file_name();
	update_file_list();
}

void Viewport::_file_list_select_first()
{
	if (_ensure_file_dialog_state()->file_list->get_item_count() > 0) {
		_ensure_file_dialog_state()->file_list->select(0);
		_file_list_selected(0);
	}
}

void Viewport::_delete_confirm()
{
	Error err = OS::move_to_trash(_get_item_path(_get_selected_file_idx()));
	if (err == OK) {
		invalidate();
		_dir_contents_changed();
	}
}

void Viewport::update_filename_filter()
{
	if (_ensure_file_dialog_state()->filename_filter->get_text() == _ensure_file_dialog_state()->file_name_filter) {
		return;
	}
	set_filename_filter(_ensure_file_dialog_state()->filename_filter->get_text());
}

void Viewport::clear_filters()
{
	_ensure_file_dialog_state()->filters.clear();
	update_filters();
	invalidate();
}

void Viewport::add_filter(
	const String& p_filter, const String& p_description, const String& p_mime)
{
	ERR_FAIL_COND_MSG(
		p_filter.begins_with("."), "Filter must be \"filename.extension\", can't start with dot.");
	if (p_description.is_empty() && p_mime.is_empty()) {
		_ensure_file_dialog_state()->filters.push_back(p_filter);
	}
	else if (p_mime.is_empty()) {
		_ensure_file_dialog_state()->filters.push_back(vformat("%s ; %s", p_filter, p_description));
	}
	else {
		_ensure_file_dialog_state()->filters.push_back(vformat("%s ; %s ; %s", p_filter, p_description, p_mime));
	}
	update_filters();
	invalidate();
}

void Viewport::set_filters(const Vector<String>& p_filters)
{
	if (_ensure_file_dialog_state()->filters == p_filters) {
		return;
	}
	_ensure_file_dialog_state()->filters = p_filters;
	update_filters();
	invalidate();
}

Vector<String> Viewport::get_filters() const { return _ensure_file_dialog_state()->filters; }

String Viewport::get_filename_filter() const { return _ensure_file_dialog_state()->file_name_filter; }

String Viewport::get_current_dir() const { return _ensure_file_dialog_state()->full_dir; }

String Viewport::get_current_file() const { return _ensure_file_dialog_state()->filename_edit->get_text(); }

String Viewport::get_current_path() const
{
	return _ensure_file_dialog_state()->full_dir.path_join(_ensure_file_dialog_state()->filename_edit->get_text());
}

void Viewport::set_current_dir(const String& p_dir)
{
	if (p_dir.is_relative_path()) {
		_ensure_file_dialog_state()->dir_access->change_dir(OS::get_resource_dir());
	}
	_change_dir(p_dir);

	_push_history();
}

void Viewport::set_current_file(const String& p_file)
{
	if (_ensure_file_dialog_state()->filename_edit->get_text() == p_file) {
		return;
	}
	_ensure_file_dialog_state()->filename_edit->set_text(p_file);
	update_dir();
	invalidate();
	_focus_file_text();
}

void Viewport::set_current_path(const String& p_path)
{
	if (!p_path.size()) {
		return;
	}

	String path = OS::expand_path(p_path);

	int pos = MAX(path.rfind_char('/'), path.rfind_char('\\'));
	if (pos == -1) {
		set_current_file(path);
	}
	else {
		String path_dir = path.substr(0, pos);
		String path_file = path.substr(pos + 1);
		set_current_dir(path_dir);
		set_current_file(path_file);
	}
}

void Viewport::set_root_subfolder(const String& p_root)
{
	_ensure_file_dialog_state()->root_subfolder = p_root;
	ERR_FAIL_COND_MSG(
		!_ensure_file_dialog_state()->dir_access->dir_exists(p_root), "root_subfolder must be an existing sub-directory.");

	_ensure_file_dialog_state()->local_history.clear();
	_ensure_file_dialog_state()->local_history_pos = -1;

	_ensure_file_dialog_state()->dir_access->change_dir(_ensure_file_dialog_state()->root_subfolder);
	if (_ensure_file_dialog_state()->root_subfolder.is_empty()) {
		_ensure_file_dialog_state()->root_prefix = "";
	}
	else {
		_ensure_file_dialog_state()->root_prefix = _ensure_file_dialog_state()->dir_access->get_current_dir();
	}
	invalidate();
	_update_drives();
	update_dir();
}

String Viewport::get_root_subfolder() const { return _ensure_file_dialog_state()->root_subfolder; }

void Viewport::set_mode_overrides_title(bool p_override) { _ensure_file_dialog_state()->mode_overrides_title = p_override; }

bool Viewport::is_mode_overriding_title() const { return _ensure_file_dialog_state()->mode_overrides_title; }

Viewport::FileMode Viewport::get_file_mode() const { return _ensure_file_dialog_state()->mode; }

void Viewport::set_file_mode(FileMode p_mode) {}

Viewport::DisplayMode Viewport::get_display_mode() const { return _ensure_file_dialog_state()->display_mode; }

void Viewport::set_favorite_list(const PackedStringArray& p_favorites)
{
	ERR_FAIL_COND_MSG(Thread::get_caller_id() != Thread::get_main_id(),
		"Setting favorite list can only be done on the main thread.");

	global_favorites.clear();
	global_favorites.reserve(p_favorites.size());
	for (const String& fav : p_favorites) {
		if (fav.ends_with("/")) {
			global_favorites.push_back(fav);
		}
		else {
			global_favorites.push_back(fav + "/");
		}
	}
}

PackedStringArray Viewport::get_favorite_list()
{
	PackedStringArray ret;
	ERR_FAIL_COND_V_MSG(Thread::get_caller_id() != Thread::get_main_id(), ret,
		"Getting favorite list can only be done on the main thread.");

	ret.resize(global_favorites.size());

	String* fav_write = ret.ptrw();
	int i = 0;
	for (const String& fav : global_favorites) {
		fav_write[i] = fav;
		i++;
	}
	return ret;
}

void Viewport::set_recent_list(const PackedStringArray& p_recents)
{
	ERR_FAIL_COND_MSG(Thread::get_caller_id() != Thread::get_main_id(),
		"Setting recent list can only be done on the main thread.");

	global_recents.clear();
	global_recents.reserve(p_recents.size());
	for (const String& recent : p_recents) {
		if (recent.ends_with("/")) {
			global_recents.push_back(recent);
		}
		else {
			global_recents.push_back(recent + "/");
		}
	}
}

PackedStringArray Viewport::get_recent_list()
{
	PackedStringArray ret;
	ERR_FAIL_COND_V_MSG(Thread::get_caller_id() != Thread::get_main_id(), ret,
		"Getting recent list can only be done on the main thread.");

	ret.resize(global_recents.size());

	String* recent_write = ret.ptrw();
	int i = 0;
	for (const String& recent : global_recents) {
		recent_write[i] = recent;
		i++;
	}
	return ret;
}

bool Viewport::is_customization_flag_enabled(Customization p_flag) const
{
	ERR_FAIL_INDEX_V(p_flag, CUSTOMIZATION_MAX, false);
	return _ensure_file_dialog_state()->customization_flags[p_flag];
}

void Viewport::set_access(Access p_access)
{
	ERR_FAIL_INDEX(p_access, 3);
	if (_ensure_file_dialog_state()->access == p_access) {
		return;
	}
	_ensure_file_dialog_state()->access = p_access;
	_ensure_file_dialog_state()->root_prefix = "";
	_ensure_file_dialog_state()->root_subfolder = "";

	switch (p_access) {
	case ACCESS_FILESYSTEM: {
		_ensure_file_dialog_state()->dir_access = DirAccess::create(DirAccess::ACCESS_FILESYSTEM);
#ifdef ANDROID_ENABLED
		set_current_dir(OS::get_system_dir(OS::SYSTEM_DIR_DESKTOP));
#endif
	} break;
	case ACCESS_RESOURCES: {
		_ensure_file_dialog_state()->dir_access = DirAccess::create(DirAccess::ACCESS_RESOURCES);
	} break;
	case ACCESS_USERDATA: {
		_ensure_file_dialog_state()->dir_access = DirAccess::create(DirAccess::ACCESS_USERDATA);
	} break;
	}
	_update_drives();
	invalidate();
	update_filters();
	update_dir();
	_update_favorite_list();
	_update_recent_list();
}

void Viewport::_invalidate()
{
	if (!_ensure_file_dialog_state()->is_invalidating) {
		return;
	}

	update_file_list();

	if (_ensure_file_dialog_state()->ensure_visible_after_invalidating) {
		_ensure_file_dialog_state()->file_list->ensure_current_is_visible();
		_ensure_file_dialog_state()->ensure_visible_after_invalidating = false;
	}
	_ensure_file_dialog_state()->is_invalidating = false;
}

Viewport::Access Viewport::get_access() const { return _ensure_file_dialog_state()->access; }

void Viewport::_make_dir_confirm()
{
	Error err = _ensure_file_dialog_state()->dir_access->make_dir(_ensure_file_dialog_state()->new_dir_name->get_text().strip_edges());
	if (err == OK) {
		_dir_contents_changed();
		_change_dir(_ensure_file_dialog_state()->new_dir_name->get_text().strip_edges());
		update_filters();
		_push_history();
	}
	_ensure_file_dialog_state()->new_dir_name->set_text("");
}

void Viewport::_change_dir(const String& p_new_dir)
{
	if (_ensure_file_dialog_state()->access == ACCESS_RESOURCES && p_new_dir.begins_with("user://")) {
		ERR_FAIL_MSG("Can't change to userdata folder when using ACCESS_RESOURCES.");
	}
	else if (_ensure_file_dialog_state()->access == ACCESS_USERDATA && p_new_dir.begins_with("res://")) {
		ERR_FAIL_MSG("Can't change to resources folder when using ACCESS_USERDATA.");
	}

	if (_ensure_file_dialog_state()->root_prefix.is_empty()) {
		_ensure_file_dialog_state()->dir_access->change_dir(p_new_dir);
	}
	else {
		String old_dir = _ensure_file_dialog_state()->dir_access->get_current_dir();
		_ensure_file_dialog_state()->dir_access->change_dir(p_new_dir);
		if (!_ensure_file_dialog_state()->dir_access->get_current_dir().begins_with(_ensure_file_dialog_state()->root_prefix)) {
			_ensure_file_dialog_state()->dir_access->change_dir(old_dir);
			return;
		}
	}

	invalidate();
	update_dir();
}

void Viewport::_favorite_pressed()
{
	String directory = get_current_dir();
	if (!directory.ends_with("/")) {
		directory += "/";
	}

	bool found = false;
	for (const String& name : global_favorites) {
		if (!_path_matches_access(name)) {
			continue;
		}

		if (name == directory) {
			found = true;
			break;
		}
	}

	if (found) {
		global_favorites.erase(directory);
	}
	else {
		global_favorites.push_back(directory);
	}
	_ensure_file_dialog_state()->favorites_changed = true;
	_update_favorite_list();
}

void Viewport::_save_to_recent()
{
	String directory = get_current_dir();
	if (!directory.ends_with("/")) {
		directory += "/";
	}

	int count = 0;
	for (uint32_t i = 0; i < global_recents.size(); i++) {
		const String& dir = global_recents[i];
		if (!_path_matches_access(dir)) {
			continue;
		}

		if (dir == directory || count > MAX_RECENTS) {
			global_recents.remove_at(i);
			i--;
		}
		else {
			count++;
		}
	}
	global_recents.insert(0, directory);
	_ensure_file_dialog_state()->recents_changed = true;

	_update_recent_list();
}

bool Viewport::_path_matches_access(const String& p_path) const
{
	bool is_res = p_path.begins_with("res://");
	bool is_user = p_path.begins_with("user://");
	if (_ensure_file_dialog_state()->access == ACCESS_RESOURCES) {
		return is_res;
	}
	else if (_ensure_file_dialog_state()->access == ACCESS_USERDATA) {
		return is_user;
	}
	return !is_res && !is_user;
}

String Viewport::get_option_name(int p_option) const
{
	ERR_FAIL_INDEX_V(p_option, _ensure_file_dialog_state()->options.size(), String());
	return _ensure_file_dialog_state()->options[p_option].first;
}

Vector<String> Viewport::get_option_values(int p_option) const
{
	ERR_FAIL_INDEX_V(p_option, _ensure_file_dialog_state()->options.size(), Vector<String>());
	return _ensure_file_dialog_state()->options[p_option].second.first;
}

int Viewport::get_option_default(int p_option) const
{
	ERR_FAIL_INDEX_V(p_option, _ensure_file_dialog_state()->options.size(), -1);
	return _ensure_file_dialog_state()->options[p_option].second.second;
}

void Viewport::set_option_name(int p_option, const String& p_name)
{
	if (p_option < 0) {
		p_option += get_option_count();
	}
	ERR_FAIL_INDEX(p_option, _ensure_file_dialog_state()->options.size());
	_ensure_file_dialog_state()->options.write[p_option].first = p_name;
	_ensure_file_dialog_state()->options_dirty = true;
	if (is_visible()) {
		_update_option_controls();
	}
}

void Viewport::set_option_values(int p_option, const Vector<String>& p_values)
{
	if (p_option < 0) {
		p_option += get_option_count();
	}
	ERR_FAIL_INDEX(p_option, _ensure_file_dialog_state()->options.size());
	_ensure_file_dialog_state()->options.write[p_option].second.first = p_values;
	if (p_values.is_empty()) {
		_ensure_file_dialog_state()->options.write[p_option].second.second = CLAMP(_ensure_file_dialog_state()->options[p_option].second.second, 0, 1);
	}
	else {
		_ensure_file_dialog_state()->options.write[p_option].second.second =
			CLAMP(_ensure_file_dialog_state()->options[p_option].second.second, 0, _ensure_file_dialog_state()->options[p_option].second.first.size() - 1);
	}
	_ensure_file_dialog_state()->options_dirty = true;
	if (is_visible()) {
		_update_option_controls();
	}
}

void Viewport::set_option_default(int p_option, int p_index)
{
	if (p_option < 0) {
		p_option += get_option_count();
	}
	ERR_FAIL_INDEX(p_option, _ensure_file_dialog_state()->options.size());
	if (_ensure_file_dialog_state()->options[p_option].second.first.is_empty()) {
		_ensure_file_dialog_state()->options.write[p_option].second.second = CLAMP(p_index, 0, 1);
	}
	else {
		_ensure_file_dialog_state()->options.write[p_option].second.second =
			CLAMP(p_index, 0, _ensure_file_dialog_state()->options[p_option].second.first.size() - 1);
	}
	_ensure_file_dialog_state()->options_dirty = true;
	if (is_visible()) {
		_update_option_controls();
	}
}

void Viewport::add_option(const String& p_name, const Vector<String>& p_values, int p_index)
{
	Option opt;
	opt.first = p_name;
	opt.second.first = p_values;
	if (opt.second.first.is_empty()) {
		opt.second.second = CLAMP(p_index, 0, 1);
	}
	else {
		opt.second.second = CLAMP(p_index, 0, opt.second.first.size() - 1);
	}
	_ensure_file_dialog_state()->options.push_back(opt);
	_ensure_file_dialog_state()->options_dirty = true;
	if (is_visible()) {
		_update_option_controls();
	}
}

int Viewport::get_option_count() const { return _ensure_file_dialog_state()->options.size(); }

bool Viewport::get_show_filename_filter() const { return _ensure_file_dialog_state()->show_filename_filter; }

bool Viewport::is_showing_hidden_files() const { return _ensure_file_dialog_state()->show_hidden_files; }

void Viewport::set_default_show_hidden_files(bool p_show) { default_show_hidden_files = p_show; }

void Viewport::set_default_display_mode(DisplayMode p_mode) { default_display_mode = p_mode; }

void Viewport::set_use_native_dialog(bool p_native)
{
	_ensure_file_dialog_state()->use_native_dialog = p_native;

#ifdef TOOLS_ENABLED
	if (is_part_of_edited_scene()) {
		return;
	}
#endif

	// Replace the built-in dialog with the native one if it's currently visible.
	if (is_inside_tree() && is_visible() && _should_use_native_popup()) {
		_window_set_visible(false);
		_native_popup();
	}
}

bool Viewport::get_use_native_dialog() const { return _ensure_file_dialog_state()->use_native_dialog; }

void Viewport::invalidate() {}

void Viewport::_update_option_controls() {}

void Viewport::update_filters() {}

void Viewport::update_dir() {}

void Viewport::_push_history() {}

void Viewport::_native_popup() {}

void Viewport::_update_recent_list() {}

void Viewport::update_file_list() {}

void Viewport::_update_favorite_list() {}

void Viewport::_update_drives(bool) {}

void Viewport::_popup_menu(Vector2 const&, int) {}

void Viewport::set_filename_filter(String const&) {}

String Viewport::_get_item_path(int) const { return String(); }

void Viewport::_file_list_selected(int) {}

void Viewport::deselect_all() {}

void Viewport::_item_menu_id_pressed(int p_id) {}

#ifndef DISABLE_DEPRECATED

void Viewport::_add_filter_bind_compat_111439(const String& p_filter, const String& p_description)
{
	add_filter(p_filter, p_description, "");
}

#endif // DISABLE_DEPRECATED

// ---------------------------------------------------------------------------
// PopupTracker & Popup
// ---------------------------------------------------------------------------

void PopupTracker::configure_window(Window* p_window)
{
	p_window->set_wrap_controls(true);
	p_window->set_visible(false);
	p_window->set_transient(true);
	p_window->set_flag(Window::FLAG_BORDERLESS, true);
	p_window->set_flag(Window::FLAG_RESIZE_DISABLED, true);
	p_window->set_flag(Window::FLAG_MINIMIZE_DISABLED, true);
	p_window->set_flag(Window::FLAG_MAXIMIZE_DISABLED, true);
	p_window->set_flag(Window::FLAG_POPUP, true);
	p_window->set_flag(Window::FLAG_POPUP_WM_HINT, true);
}

void PopupTracker::initialize_visible_parents(State& r_state, Window* p_window)
{
	if (p_window->is_embedded()) {
		r_state.first.clear();

		Window* parent_window = p_window;
		while (parent_window) {
			parent_window = parent_window->get_parent_visible_window();
			if (parent_window) {
				r_state.first.push_back(parent_window);
			}
		}
	}
}

void PopupTracker::deinitialize_visible_parents(State& r_state, Window* p_window)
{
	(void)p_window;
	r_state.first.clear();
}

void PopupTracker::post_popup(State& r_state)
{
	r_state.second.first = true;
}

bool PopupTracker::handle_cancel_input(State& r_state, const Window* p_window, const InputEvent& p_event)
{
	if (p_window->get_flag(Window::FLAG_POPUP) &&
		p_event.is_action_pressed(SNAME("ui_cancel"), false, true)) {
		r_state.second.second = HIDE_REASON_CANCELED;
		return true;
	}
	return false;
}

bool PopupTracker::handle_parent_focused(State& r_state, const Window* p_window)
{
	if (r_state.second.first && p_window->get_flag(Window::FLAG_POPUP)) {
		if (r_state.second.second == HIDE_REASON_NONE) {
			r_state.second.second = HIDE_REASON_UNFOCUSED;
		}
		return true;
	}
	return false;
}

void PopupTracker::close_pressed(State& r_state, Window* p_window)
{
	r_state.second.first = false;
	deinitialize_visible_parents(r_state, p_window);
	p_window->hide();
}

Rect2i PopupTracker::adjust_popup_rect(const Window* p_window)
{
	ERR_FAIL_COND_V(!p_window->is_inside_tree(), Rect2());
	Rect2i parent_rect = p_window->get_usable_parent_rect();

	if (parent_rect == Rect2i()) {
		return Rect2i();
	}

	Rect2i current(p_window->get_position(), p_window->get_size());

	if (!p_window->is_embedded() &&
		DisplayServer::has_feature(DisplayServerEnums::FEATURE_SELF_FITTING_WINDOWS)) {
		// We're fine as is, the Display Server will take care of that for us.
		return current;
	}

	if (current.position.x + current.size.x > parent_rect.position.x + parent_rect.size.x) {
		current.position.x = parent_rect.position.x + parent_rect.size.x - current.size.x;
	}

	if (current.position.x < parent_rect.position.x) {
		current.position.x = parent_rect.position.x;
	}

	if (current.position.y + current.size.y > parent_rect.position.y + parent_rect.size.y) {
		current.position.y = parent_rect.position.y + parent_rect.size.y - current.size.y;
	}

	if (current.position.y < parent_rect.position.y) {
		current.position.y = parent_rect.position.y;
	}

	if (current.size.y > parent_rect.size.y) {
		current.size.y = parent_rect.size.y;
	}

	if (current.size.x > parent_rect.size.x) {
		current.size.x = parent_rect.size.x;
	}

	// Early out if max size not set.
	Size2i popup_max_size = p_window->get_max_size();
	if (popup_max_size <= Size2()) {
		return current;
	}

	if (current.size.x > popup_max_size.x) {
		current.size.x = popup_max_size.x;
	}

	if (current.size.y > popup_max_size.y) {
		current.size.y = popup_max_size.y;
	}

	return current;
}

void Viewport::set_panel_enabled(bool p_enabled)
{
	if (_ensure_popup_state()->is_panel == p_enabled) {
		return;
	}
	_ensure_popup_state()->is_panel = p_enabled;
	if (_ensure_popup_state()->is_panel) {
		if (!_ensure_popup_state()->panel) {
			_ensure_popup_state()->panel = memnew(Panel);
			_ensure_popup_state()->panel->set_anchors_and_offsets_preset(Control::PRESET_FULL_RECT);
			add_child(_ensure_popup_state()->panel, false, INTERNAL_MODE_FRONT);
		}
	}
	else if (_ensure_popup_state()->panel) {
		remove_child(_ensure_popup_state()->panel);
		memdelete(_ensure_popup_state()->panel);
		_ensure_popup_state()->panel = nullptr;
	}
}

void Viewport::_input_from_window(const InputEvent& p_event)
{
	switch (vp_kind) {
	case VIEWPORT_DIALOG: {
		if (dlg_chrome_handle_escape_input(_ensure_dialog_state()->chrome, p_event)) {
			_dialog_cancel_pressed();
		}
	} break;
	case VIEWPORT_FILE_DIALOG: {
		if (dlg_chrome_handle_escape_input(_ensure_file_dialog_state()->chrome, p_event)) {
			_file_dialog_cancel_pressed();
		}
	} break;
	case VIEWPORT_POPUP: {
		PopupState* ps = _ensure_popup_state();
		if (ps->is_panel) {
			if (ps->close_on_accept && p_event.is_action_pressed(SNAME("ui_accept"), false, true)) {
				_close_pressed();
			}
			if (p_event.is_valid()) {
				if (!get_flag(FLAG_POPUP)) {
					return;
				}
				if (ps->panel && p_event.type == InputEventType::MOUSE_BUTTON && p_event.is_pressed() &&
					p_event.mouse_button.button_index == MouseButton::LEFT) {
					Rect2 panel_area = ps->panel->get_global_rect();
					float win_scale = get_content_scale_factor();
					panel_area.position *= win_scale;
					panel_area.size *= win_scale;
					if (!panel_area.has_point(p_event.mouse_button.position)) {
						_close_pressed();
					}
				}
			}
			else {
				WARN_PRINT_ONCE("Popup has received an invalid InputEvent. Consider filtering out "
								"invalid events.");
			}
		}
		if (PopupTracker::handle_cancel_input(ps->tracker, this, p_event)) {
			_close_pressed();
		}
	} break;
	case VIEWPORT_POPUP_MENU: {
		PopupMenuState* pms = _ensure_popup_menu_state();
		if (p_event.is_valid()) {
			_input_from_window_internal(p_event);
		}
		else {
			WARN_PRINT_ONCE(
				"PopupMenu has received an invalid InputEvent. Consider filtering out invalid events.");
		}
		if (PopupTracker::handle_cancel_input(pms->tracker, this, p_event)) {
			_close_pressed();
		}
	} break;
	default:
		break;
	}
}

void Viewport::_parent_focused()
{
	switch (vp_kind) {
	case VIEWPORT_DIALOG: {
		if (dlg_chrome_should_cancel_on_parent_focus(_ensure_dialog_state()->chrome, this)) {
			_dialog_cancel_pressed();
		}
	} break;
	case VIEWPORT_FILE_DIALOG: {
		if (dlg_chrome_should_cancel_on_parent_focus(_ensure_file_dialog_state()->chrome, this)) {
			_file_dialog_cancel_pressed();
		}
	} break;
	case VIEWPORT_POPUP: {
		if (PopupTracker::handle_parent_focused(_ensure_popup_state()->tracker, this)) {
			_close_pressed();
		}
	} break;
	case VIEWPORT_POPUP_MENU: {
		if (PopupTracker::handle_parent_focused(_ensure_popup_menu_state()->tracker, this)) {
			_close_pressed();
		}
	} break;
	default:
		break;
	}
}

Rect2i Viewport::_popup_adjust_rect() const
{
	if (vp_kind == VIEWPORT_POPUP) {
		PopupState* ps = _ensure_popup_state();
		Rect2i current = PopupTracker::adjust_popup_rect(this);
		if (!ps->is_panel || !ps->panel || current == Rect2i()) {
			return current;
		}
		ps->pre_popup_rect = current;
		_update_shadow_offsets();
		_popup_update_child_rects();
		if (is_layout_rtl()) {
			current.position -= Vector2(-ps->panel->get_offset(SIDE_RIGHT), ps->panel->get_offset(SIDE_TOP)) *
								get_content_scale_factor();
		}
		else {
			current.position -= Vector2(ps->panel->get_offset(SIDE_LEFT), ps->panel->get_offset(SIDE_TOP)) *
								get_content_scale_factor();
		}
		current.size += Vector2(ps->panel->get_offset(SIDE_LEFT) - ps->panel->get_offset(SIDE_RIGHT),
							ps->panel->get_offset(SIDE_TOP) - ps->panel->get_offset(SIDE_BOTTOM)) *
						get_content_scale_factor();
		return current;
	}
	if (vp_kind == VIEWPORT_POPUP_MENU) {
		PopupMenuState* pms = _ensure_popup_menu_state();
		Rect2i current = PopupTracker::adjust_popup_rect(this);
		if (current == Rect2i()) {
			return current;
		}
		pms->pre_popup_rect = current;
		_update_shadow_offsets();
		if (is_layout_rtl()) {
			current.position -= Vector2(-pms->panel->get_offset(SIDE_RIGHT), pms->panel->get_offset(SIDE_TOP)) *
								get_content_scale_factor();
		}
		else {
			current.position -= Vector2(pms->panel->get_offset(SIDE_LEFT), pms->panel->get_offset(SIDE_TOP)) *
								get_content_scale_factor();
		}
		current.size += Vector2(pms->panel->get_offset(SIDE_LEFT) - pms->panel->get_offset(SIDE_RIGHT),
							pms->panel->get_offset(SIDE_TOP) - pms->panel->get_offset(SIDE_BOTTOM)) *
						get_content_scale_factor();
		return current;
	}
	return Rect2i();
}

void Viewport::_update_shadow_offsets() const
{
	Panel* pnl = nullptr;
	Ref<StyleBox> sb;
	if (vp_kind == VIEWPORT_POPUP_MENU) {
		PopupMenuState* pms = _ensure_popup_menu_state();
		pnl = pms->panel;
		sb = pms->tc_panel_style;
	}
	else if (vp_kind == VIEWPORT_POPUP) {
		PopupState* ps = _ensure_popup_state();
		pnl = ps->panel;
		sb = ps->tc_panel_style;
	}
	if (!pnl) {
		return;
	}
	if (!DisplayServer::is_window_transparency_available() && !is_embedded()) {
		pnl->set_offsets_preset(Control::PRESET_FULL_RECT, Control::PRESET_MODE_MINSIZE, 0);
		return;
	}
	if (sb.is_null() || sb->get_style_type() != StyleBox::STYLE_FLAT) {
		pnl->set_offsets_preset(Control::PRESET_FULL_RECT, Control::PRESET_MODE_MINSIZE, 0);
		return;
	}
	const int shadow_size = sb->get_shadow_size();
	if (shadow_size == 0) {
		pnl->set_offsets_preset(Control::PRESET_FULL_RECT, Control::PRESET_MODE_MINSIZE, 0);
		return;
	}
	const Point2 shadow_offset = sb->get_shadow_offset();
	if (is_layout_rtl()) {
		pnl->set_offset(SIDE_LEFT, MAX(0, shadow_size + shadow_offset.x));
		pnl->set_offset(SIDE_RIGHT, MIN(0, -shadow_size + shadow_offset.x));
	}
	else {
		pnl->set_offset(SIDE_LEFT, MAX(0, shadow_size - shadow_offset.x));
		pnl->set_offset(SIDE_RIGHT, MIN(0, -shadow_size - shadow_offset.x));
	}
	pnl->set_offset(SIDE_TOP, MAX(0, shadow_size - shadow_offset.y));
	pnl->set_offset(SIDE_BOTTOM, MIN(0, -shadow_size - shadow_offset.y));
}

void Viewport::_popup_update_child_rects() const {}

void Viewport::_close_pressed()
{
	if (vp_kind == VIEWPORT_POPUP_MENU) {
		PopupMenuState* pms = _ensure_popup_menu_state();
		if (pms->this_submenu_index != -1 && pms->active_submenu_index != -1) {
			ERR_FAIL_INDEX_MSG(pms->active_submenu_index, pms->items.size(),
				vformat("Invalid active_submenu_index index %d in _close_pressed.", pms->active_submenu_index));
			pms->items[pms->active_submenu_index].submenu->_close_pressed();
		}
		PopupTracker::close_pressed(pms->tracker, this);
		return;
	}
	if (vp_kind == VIEWPORT_POPUP) {
		PopupTracker::close_pressed(_ensure_popup_state()->tracker, this);
	}
}

// ---------------------------------------------------------------------------
// PopupMenu
// ---------------------------------------------------------------------------

HashMap<NativeMenu::SystemMenus, PopupMenu*> Viewport::system_menus;

bool Viewport::_set_item_accelerator(int p_index, const InputEvent& p_ie)
{
	if (p_ie.type != InputEventType::KEY) {
		return false;
	}
	if (p_ie.key.physical_keycode == Key::NONE && p_ie.key.keycode == Key::NONE &&
		p_ie.key.key_label != Key::NONE) {
		NativeMenu::set_item_accelerator(_ensure_popup_menu_state()->global_menu, p_index, p_ie.get_key_label_with_modifiers());
		return true;
	}
	else if (p_ie.key.keycode != Key::NONE) {
		NativeMenu::set_item_accelerator(_ensure_popup_menu_state()->global_menu, p_index, p_ie.get_keycode_with_modifiers());
		return true;
	}
	else if (p_ie.key.physical_keycode != Key::NONE) {
		NativeMenu::set_item_accelerator(_ensure_popup_menu_state()->global_menu, p_index,
			DisplayServer::keyboard_get_keycode_from_physical(
				p_ie.get_physical_keycode_with_modifiers()));
		return true;
	}
	return false;
}

void Viewport::_set_item_checkable_type(int p_index, int p_checkable_type) {}

int Viewport::_get_item_checkable_type(int p_index) const
{
	ERR_FAIL_INDEX_V(p_index, _ensure_popup_menu_state()->items.size(), Item::CHECKABLE_TYPE_NONE);
	return _ensure_popup_menu_state()->items[p_index].checkable_type;
}

void Viewport::unbind_global_menu()
{
	if (_ensure_popup_menu_state()->global_menu.is_null()) {
		return;
	}

	if (_ensure_popup_menu_state()->global_menu == _ensure_popup_menu_state()->system_menu && system_menus[_ensure_popup_menu_state()->system_menu_id] == this) {
		system_menus.erase(_ensure_popup_menu_state()->system_menu_id);
	}

	for (int i = 0; i < _ensure_popup_menu_state()->items.size(); i++) {
		Item& item = _ensure_popup_menu_state()->items.write[i];
		if (item.submenu) {
			item.submenu->unbind_global_menu();
			item.submenu_bound = false;
		}
	}
	if (_ensure_popup_menu_state()->system_menu != _ensure_popup_menu_state()->global_menu) {
		NativeMenu::free_menu(_ensure_popup_menu_state()->global_menu);
	}
	else {
		NativeMenu::clear(_ensure_popup_menu_state()->global_menu);
	}

	_ensure_popup_menu_state()->system_menu = RID();
	_ensure_popup_menu_state()->global_menu = RID();
}

bool Viewport::is_system_menu() const
{
	return (_ensure_popup_menu_state()->global_menu == _ensure_popup_menu_state()->system_menu) && (_ensure_popup_menu_state()->system_menu_id != NativeMenu::INVALID_MENU_ID);
}

void Viewport::add_icon_item(
	const Ref<Texture2D>& p_icon, const String& p_label, int p_id, Key p_accel)
{
}

void Viewport::add_item(const String& p_label, int p_id, Key p_accel) {}

void Viewport::set_system_menu(NativeMenu::SystemMenus p_system_menu_id)
{
	if (is_inside_tree() && _ensure_popup_menu_state()->system_menu_id != NativeMenu::INVALID_MENU_ID) {
		unbind_global_menu();
	}
	_ensure_popup_menu_state()->system_menu_id = p_system_menu_id;
}

void Viewport::add_shortcut(
	const Ref<Shortcut>& p_shortcut, int p_id, bool p_global, bool p_allow_echo)
{
}

NativeMenu::SystemMenus Viewport::get_system_menu() const { return _ensure_popup_menu_state()->system_menu_id; }

String Viewport::_get_accel_text(const Item& p_item) const
{
	if (p_item.shortcut.is_valid()) {
		return p_item.shortcut->get_as_text();
	}
	else if (p_item.accel != Key::NONE) {
		return keycode_get_string(p_item.accel);
	}
	return String();
}

Size2 Viewport::_get_item_icon_size(int p_idx) const
{
	const Viewport::Item& item = _ensure_popup_menu_state()->items[p_idx];
	Size2 icon_size = item.get_icon_size();

	int max_width = 0;
	if (_ensure_popup_menu_state()->tc_icon_max_width > 0) {
		max_width = _ensure_popup_menu_state()->tc_icon_max_width;
	}
	if (item.icon_max_width > 0 && (max_width == 0 || item.icon_max_width < max_width)) {
		max_width = item.icon_max_width;
	}

	if (max_width > 0 && icon_size.width > max_width) {
		icon_size.height = icon_size.height * max_width / icon_size.width;
		icon_size.width = max_width;
	}

	return icon_size;
}

Size2 Viewport::_get_contents_minimum_size() const
{
	if (vp_kind != VIEWPORT_POPUP_MENU) {
		return Size2();
	}
	Size2 minsize = _ensure_popup_menu_state()->tc_panel_style->get_minimum_size();
	minsize.width += _ensure_popup_menu_state()->scroll_container->get_v_scroll_bar()->get_size().width;
	// Take shadows into account.
	minsize.width += _ensure_popup_menu_state()->panel->get_offset(SIDE_LEFT) - _ensure_popup_menu_state()->panel->get_offset(SIDE_RIGHT);
	minsize.height += _ensure_popup_menu_state()->panel->get_offset(SIDE_TOP) - _ensure_popup_menu_state()->panel->get_offset(SIDE_BOTTOM);

	real_t body_max_w = 0.0; // Indentation, text, and submenu arrow.
	real_t icon_max_w = 0.0;
	real_t accel_max_w = 0.0;
	bool has_check_gutter = false;
	bool gutter_compact = _ensure_popup_menu_state()->tc_gutter_compact;

	for (int i = 0; i < _ensure_popup_menu_state()->items.size(); i++) {
		_shape_item(i);

		icon_max_w = MAX(_get_item_icon_size(i).width, icon_max_w);

		if (_ensure_popup_menu_state()->items[i].checkable_type && !_ensure_popup_menu_state()->items[i].separator) {
			has_check_gutter = true;
			if (_ensure_popup_menu_state()->items[i].icon.is_valid()) {
				gutter_compact = false;
			}
		}

		if (_ensure_popup_menu_state()->items[i].accel != Key::NONE ||
			(_ensure_popup_menu_state()->items[i].shortcut.is_valid() && _ensure_popup_menu_state()->items[i].shortcut->has_valid_event())) {
			real_t accel_w = _ensure_popup_menu_state()->tc_h_separation * 2 + _ensure_popup_menu_state()->items[i].accel_text_buf->get_size().x;
			accel_max_w = MAX(accel_w, accel_max_w);
		}

		real_t body_w = _ensure_popup_menu_state()->items[i].indent * _ensure_popup_menu_state()->tc_indent + _ensure_popup_menu_state()->items[i].text_buf->get_size().x;
		if (_ensure_popup_menu_state()->items[i].submenu) {
			body_w += _ensure_popup_menu_state()->tc_submenu->get_width();
		}
		body_max_w = MAX(body_max_w, body_w);

		minsize.height += _get_item_height(i) + _ensure_popup_menu_state()->tc_v_separation;
	}

	body_max_w =
		_ensure_popup_menu_state()->tc_item_start_padding + body_max_w + accel_max_w + _ensure_popup_menu_state()->tc_item_end_padding;

	const int check_w =
		MAX(_ensure_popup_menu_state()->tc_checked->get_width(), _ensure_popup_menu_state()->tc_radio_checked->get_width());
	if (gutter_compact) {
		body_max_w += MAX(icon_max_w, check_w) + _ensure_popup_menu_state()->tc_h_separation;
	}
	else {
		if (icon_max_w > 0) {
			body_max_w += icon_max_w + _ensure_popup_menu_state()->tc_h_separation;
		}
		if (has_check_gutter) {
			body_max_w += check_w + _ensure_popup_menu_state()->tc_h_separation;
		}
	}

	if (_ensure_popup_menu_state()->search_bar->is_visible()) {
		Size2 sb_min_size = _ensure_popup_menu_state()->search_bar->get_minimum_size();
		minsize.width += MAX(body_max_w, sb_min_size.width);
		minsize.height += sb_min_size.height + _ensure_popup_menu_state()->tc_search_bar_separation;
	}
	else {
		minsize.width += body_max_w;
	}

	if (is_inside_tree()) {
		int height_limit = get_usable_parent_rect().size.height;
		if (minsize.height > height_limit) {
			minsize.height = height_limit;
		}
	}

	minsize.height = Math::ceil(minsize.height); // Ensures enough height at fractional content
												 // scales to prevent the v_scroll_bar from showing.
	return minsize;
}

int Viewport::_get_item_height(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, _ensure_popup_menu_state()->items.size(), 0);

	Size2 icon_size = _get_item_icon_size(p_idx);
	int icon_height = icon_size.height;
	if (_ensure_popup_menu_state()->items[p_idx].checkable_type && !_ensure_popup_menu_state()->items[p_idx].separator) {
		icon_height = MAX(icon_height,
			MAX(_ensure_popup_menu_state()->tc_checked->get_height(), _ensure_popup_menu_state()->tc_radio_checked->get_height()));
	}

	int text_height = _ensure_popup_menu_state()->items[p_idx].text_buf->get_size().height;
	if (text_height == 0 && !_ensure_popup_menu_state()->items[p_idx].separator) {
		text_height = _ensure_popup_menu_state()->tc_font->get_height(_ensure_popup_menu_state()->tc_font_size);
	}

	int separator_height = 0;
	if (_ensure_popup_menu_state()->items[p_idx].separator) {
		separator_height = MAX(_ensure_popup_menu_state()->tc_separator_style->get_minimum_size().height,
			MAX(_ensure_popup_menu_state()->tc_labeled_separator_left->get_minimum_size().height,
				_ensure_popup_menu_state()->tc_labeled_separator_right->get_minimum_size().height));
	}

	return MAX(separator_height, MAX(text_height, icon_height));
}

int Viewport::_get_items_total_height() const
{
	// Get total height of all items by taking max of icon height and font height
	int items_total_height = 0;
	for (int i = 0; i < _ensure_popup_menu_state()->items.size(); i++) {
		if (!_ensure_popup_menu_state()->items[i].visible) {
			continue;
		}
		items_total_height += _get_item_height(i) + _ensure_popup_menu_state()->tc_v_separation;
	}

	return items_total_height;
}

int Viewport::_get_mouse_over(const Point2& p_over) const { return -1; }

void Viewport::_submenu_timeout()
{
	if (_ensure_popup_menu_state()->mouse_over == _ensure_popup_menu_state()->submenu_over) {
		_activate_submenu(_ensure_popup_menu_state()->mouse_over);
	}
}

bool Viewport::_is_mouse_moving_toward_submenu(const Vector2& p_relative, bool p_is_submenu_left,
	const Vector2& p_mouse_position, const Vector<Point2>& p_active_submenu_target_line) const
{
	Vector2 top_target = (p_active_submenu_target_line[0] - p_mouse_position)
							 .rotated(p_is_submenu_left ? -Math::PI * 0.5 : Math::PI * 0.5);
	Vector2 bottom_target = (p_active_submenu_target_line[1] - p_mouse_position)
								.rotated(p_is_submenu_left ? Math::PI * 0.5 : -Math::PI * 0.5);
	// The top_target vector is perpendicular to the vector between the mouse position and the top
	// point of the submenu target line. The dot product is > 0 if the relative vector is +/- 90
	// degrees of the top_vector. The bottom_target vector is perpendicular to the vector between
	// the mouse position and the bottom point of the submenu target line, but pointing in the
	// opposite direction of the top_target vector. Thus, the intersection of top and bottom test
	// semicircles is the area in which the relative vector is deemed to be moving toward the
	// submenu. Without normalization, the comparison is correct by testing only the sign, but would
	// not work against a range of +/- 1.
	return bottom_target.dot(p_relative) > 0 && top_target.dot(p_relative) > 0;
}

void Viewport::_draw_items() {}

void Viewport::_update_search_bar_visibility()
{
	if (_ensure_popup_menu_state()->search_bar) {
		if (_ensure_popup_menu_state()->search_bar_enabled) {
			int item_count = 0;
			for (const Item& item : _ensure_popup_menu_state()->items) {
				if (!item.separator) {
					item_count++;
				}
			}
			_ensure_popup_menu_state()->search_bar->set_visible(item_count >= _ensure_popup_menu_state()->search_bar_min_item_count);
		}
		else {
			_ensure_popup_menu_state()->search_bar->hide();
		}
	}
}

void Viewport::_filter_items(const String& p_query)
{
	for (Viewport::Item& item : _ensure_popup_menu_state()->items) {
		if (item.submenu) {
			item.submenu->_filter_items(p_query);
		}
	}

	for (Viewport::Item& item : _ensure_popup_menu_state()->items) {
		item.visible = true;
	}

	if (p_query.is_empty()) {
		return;
	}

	PackedStringArray search_candidates;
	search_candidates.reserve(_ensure_popup_menu_state()->items.size());

	Vector<int> search_candidate_to_item;
	search_candidate_to_item.reserve(_ensure_popup_menu_state()->items.size());

	for (int i = 0; i < _ensure_popup_menu_state()->items.size(); i++) {
		Item& item = _ensure_popup_menu_state()->items.write[i];
		item.visible = false;

		if (item.submenu) {
			for (const Viewport::Item& submenu_item : item.submenu->_ensure_popup_menu_state()->items) {
				if (submenu_item.visible) {
					item.visible = true;
					break;
				}
			}
		}

		if (!item.separator) {
			search_candidates.append(item.text);
			search_candidate_to_item.append(i);
		}
	}

	FuzzySearch fuzzy;
	fuzzy.set_max_results(search_candidates.size());
	fuzzy.set_max_misses(_ensure_popup_menu_state()->search_bar_fuzzy_search_max_misses);
	fuzzy.set_use_exact_tokens(!_ensure_popup_menu_state()->search_bar_fuzzy_search_enabled);

	for (const Ref<FuzzySearchMatch>& result : fuzzy.search_all(p_query, search_candidates)) {
		Viewport::Item& item = _ensure_popup_menu_state()->items.write[search_candidate_to_item[result->get_original_index()]];
		item.visible = true;
		if (item.submenu) {
			for (Viewport::Item& submenu_item : item.submenu->_ensure_popup_menu_state()->items) {
				submenu_item.visible = true;
			}
		}
	}
}

#define ITEM_SETUP_WITH_ACCEL(p_label, p_id, p_accel)                                              \
	item.text = p_label;                                                                           \
	item.xl_text = atr(p_label);                                                                   \
	item.id = p_id == -1 ? _ensure_popup_menu_state()->items.size() : p_id;                                                    \
	item.accel = p_accel;

#define ITEM_SETUP_WITH_SHORTCUT(p_shortcut, p_id, p_global, p_allow_echo)                         \
	ERR_FAIL_COND_MSG(p_shortcut.is_null(), "Cannot add item with invalid Shortcut.");             \
	_ref_shortcut(p_shortcut);                                                                     \
	item.text = p_shortcut->get_name();                                                            \
	item.xl_text = atr(item.text);                                                                 \
	item.id = p_id == -1 ? _ensure_popup_menu_state()->items.size() : p_id;                                                    \
	item.shortcut = p_shortcut;                                                                    \
	item.shortcut_is_global = p_global;                                                            \
	item.allow_echo = p_allow_echo;

#undef ITEM_SETUP_WITH_ACCEL
#undef ITEM_SETUP_WITH_SHORTCUT

void Viewport::_close_suspended_timeout()
{
	if (_ensure_popup_menu_state()->submenu_over != -1 && is_embedded()) {
		ERR_FAIL_INDEX_MSG(_ensure_popup_menu_state()->submenu_over, _ensure_popup_menu_state()->items.size(),
			vformat("Invalid submenu index %d in _close_suspended_timeout.", _ensure_popup_menu_state()->submenu_over));
		if (_ensure_popup_menu_state()->items[_ensure_popup_menu_state()->submenu_over].submenu->is_visible()) {
			_ensure_popup_menu_state()->items[_ensure_popup_menu_state()->submenu_over].submenu->_close_or_suspend();
		}
	}
	if (_ensure_popup_menu_state()->active_submenu_index != -1 && _ensure_popup_menu_state()->items[_ensure_popup_menu_state()->active_submenu_index].submenu->is_visible()) {
		// Closes the submenu if the mouse is moved off the parent item toward the submenu,
		// but comes to a stop before reaching the submenu and the timeout is reached.
		_ensure_popup_menu_state()->items[_ensure_popup_menu_state()->active_submenu_index].submenu->_close_pressed();
	}
}

void Viewport::set_item_checked(int p_idx, bool p_checked) {}

void Viewport::set_item_disabled(int p_idx, bool p_disabled) {}

String Viewport::get_item_text(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, _ensure_popup_menu_state()->items.size(), "");
	return _ensure_popup_menu_state()->items[p_idx].text;
}

String Viewport::get_item_xl_text(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, _ensure_popup_menu_state()->items.size(), "");
	return _ensure_popup_menu_state()->items[p_idx].xl_text;
}

Control::TextDirection Viewport::get_item_text_direction(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, _ensure_popup_menu_state()->items.size(), Control::TEXT_DIRECTION_INHERITED);
	return _ensure_popup_menu_state()->items[p_idx].text_direction;
}

String Viewport::get_item_language(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, _ensure_popup_menu_state()->items.size(), "");
	return _ensure_popup_menu_state()->items[p_idx].language;
}

Node::AutoTranslateMode Viewport::get_item_auto_translate_mode(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, _ensure_popup_menu_state()->items.size(), AUTO_TRANSLATE_MODE_INHERIT);
	return _ensure_popup_menu_state()->items[p_idx].auto_translate_mode;
}

int Viewport::get_item_idx_from_text(const String& text) const
{
	for (int idx = 0; idx < _ensure_popup_menu_state()->items.size(); idx++) {
		if (_ensure_popup_menu_state()->items[idx].text == text) {
			return idx;
		}
	}

	return -1;
}

Ref<Texture2D> Viewport::get_item_icon(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, _ensure_popup_menu_state()->items.size(), Ref<Texture2D>());
	return _ensure_popup_menu_state()->items[p_idx].icon;
}

int Viewport::get_item_icon_max_width(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, _ensure_popup_menu_state()->items.size(), 0);
	return _ensure_popup_menu_state()->items[p_idx].icon_max_width;
}

Color Viewport::get_item_icon_modulate(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, _ensure_popup_menu_state()->items.size(), Color());
	return _ensure_popup_menu_state()->items[p_idx].icon_modulate;
}

Key Viewport::get_item_accelerator(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, _ensure_popup_menu_state()->items.size(), Key::NONE);
	return _ensure_popup_menu_state()->items[p_idx].accel;
}

bool Viewport::is_item_disabled(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, _ensure_popup_menu_state()->items.size(), false);
	return _ensure_popup_menu_state()->items[p_idx].disabled;
}

bool Viewport::is_item_checked(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, _ensure_popup_menu_state()->items.size(), false);
	return _ensure_popup_menu_state()->items[p_idx].checked;
}

bool Viewport::is_item_indeterminate(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, _ensure_popup_menu_state()->items.size(), false);
	return _ensure_popup_menu_state()->items[p_idx].indeterminate;
}

int Viewport::get_item_id(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, _ensure_popup_menu_state()->items.size(), 0);
	return _ensure_popup_menu_state()->items[p_idx].id;
}

int Viewport::get_item_index(int p_id) const
{
	for (int i = 0; i < _ensure_popup_menu_state()->items.size(); i++) {
		if (_ensure_popup_menu_state()->items[i].id == p_id) {
			return i;
		}
	}

	return -1;
}

String Viewport::get_item_submenu(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, _ensure_popup_menu_state()->items.size(), "");
	return _ensure_popup_menu_state()->items[p_idx].submenu_name;
}

PopupMenu* Viewport::get_item_submenu_node(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, _ensure_popup_menu_state()->items.size(), nullptr);
	return _ensure_popup_menu_state()->items[p_idx].submenu;
}

String Viewport::get_item_tooltip(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, _ensure_popup_menu_state()->items.size(), "");
	return _ensure_popup_menu_state()->items[p_idx].tooltip;
}

Ref<Shortcut> Viewport::get_item_shortcut(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, _ensure_popup_menu_state()->items.size(), Ref<Shortcut>());
	return _ensure_popup_menu_state()->items[p_idx].shortcut;
}

int Viewport::get_item_indent(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, _ensure_popup_menu_state()->items.size(), 0);
	return _ensure_popup_menu_state()->items[p_idx].indent;
}

int Viewport::get_item_max_states(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, _ensure_popup_menu_state()->items.size(), -1);
	return _ensure_popup_menu_state()->items[p_idx].max_states;
}

int Viewport::get_item_state(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, _ensure_popup_menu_state()->items.size(), -1);
	return _ensure_popup_menu_state()->items[p_idx].state;
}

bool Viewport::is_item_separator(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, _ensure_popup_menu_state()->items.size(), false);
	return _ensure_popup_menu_state()->items[p_idx].separator;
}

bool Viewport::is_item_checkable(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, _ensure_popup_menu_state()->items.size(), false);
	return _ensure_popup_menu_state()->items[p_idx].checkable_type;
}

bool Viewport::is_item_radio_checkable(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, _ensure_popup_menu_state()->items.size(), false);
	return _ensure_popup_menu_state()->items[p_idx].checkable_type == Item::CHECKABLE_TYPE_RADIO_BUTTON;
}

bool Viewport::is_item_shortcut_global(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, _ensure_popup_menu_state()->items.size(), false);
	return _ensure_popup_menu_state()->items[p_idx].shortcut_is_global;
}

bool Viewport::is_item_shortcut_disabled(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, _ensure_popup_menu_state()->items.size(), false);
	return _ensure_popup_menu_state()->items[p_idx].shortcut_is_disabled;
}

int Viewport::get_focused_item() const { return _ensure_popup_menu_state()->mouse_over; }

int Viewport::get_item_count() const { return _ensure_popup_menu_state()->items.size(); }

void Viewport::scroll_to_item(int p_idx)
{
	ERR_FAIL_INDEX(p_idx, _ensure_popup_menu_state()->items.size());

	// Calculate the position of the item relative to the visible area.
	int item_y = _ensure_popup_menu_state()->items[p_idx]._ofs_cache;
	int visible_height = _ensure_popup_menu_state()->scroll_container->get_size().height;
	int relative_y = item_y - _ensure_popup_menu_state()->scroll_container->get_v_scroll();

	// If item is not fully visible, adjust scroll.
	if (relative_y < 0) {
		_ensure_popup_menu_state()->scroll_container->set_v_scroll(item_y);
	}
	else if (relative_y + _ensure_popup_menu_state()->items[p_idx]._height_cache > visible_height) {
		_ensure_popup_menu_state()->scroll_container->set_v_scroll(item_y + _ensure_popup_menu_state()->items[p_idx]._height_cache - visible_height);
	}
}

void Viewport::set_prefer_native_menu(bool p_enabled)
{
	if (_ensure_popup_menu_state()->prefer_native != p_enabled) {
		_ensure_popup_menu_state()->prefer_native = p_enabled;
		unbind_global_menu();
	}
}

bool Viewport::is_prefer_native_menu() const { return _ensure_popup_menu_state()->prefer_native; }

bool Viewport::is_native_menu() const
{
#ifdef TOOLS_ENABLED
	if (is_part_of_edited_scene()) {
		return false;
	}
#endif

	return _ensure_popup_menu_state()->global_menu.is_valid();
}

void Viewport::add_separator(const String& p_text, int p_id) {}

bool Viewport::activate_item_by_event(const InputEvent& p_event, bool p_for_global_only)
{
	ERR_FAIL_COND_V(p_event.is_null(), false);
	Key code = Key::NONE;

	if (p_event.type == InputEventType::KEY) {
		code = p_event.key.keycode;
		if (code == Key::NONE) {
			code = (Key)p_event.key.unicode;
		}
		if (p_event.is_ctrl_pressed()) {
			code |= KeyModifierMask::CTRL;
		}
		if (p_event.is_alt_pressed()) {
			code |= KeyModifierMask::ALT;
		}
		if (p_event.is_meta_pressed()) {
			code |= KeyModifierMask::META;
		}
		if (p_event.is_shift_pressed()) {
			code |= KeyModifierMask::SHIFT;
		}
	}

	for (int i = 0; i < _ensure_popup_menu_state()->items.size(); i++) {
		if (is_item_disabled(i) || _ensure_popup_menu_state()->items[i].shortcut_is_disabled ||
			(!_ensure_popup_menu_state()->items[i].allow_echo && p_event.is_echo())) {
			continue;
		}

		if (_ensure_popup_menu_state()->items[i].shortcut.is_valid() && _ensure_popup_menu_state()->items[i].shortcut->matches_event(p_event) &&
			(_ensure_popup_menu_state()->items[i].shortcut_is_global || !p_for_global_only)) {
			return true;
		}

		if (code != Key::NONE && _ensure_popup_menu_state()->items[i].accel == code) {
			return true;
		}

		if (_ensure_popup_menu_state()->items[i].submenu) {
			if (_ensure_popup_menu_state()->items[i].submenu->activate_item_by_event(p_event, p_for_global_only)) {
				return true;
			}
		}
	}
	return false;
}

void Viewport::set_hide_on_item_selection(bool p_enabled) { _ensure_popup_menu_state()->hide_on_item_selection = p_enabled; }

bool Viewport::is_hide_on_item_selection() const { return _ensure_popup_menu_state()->hide_on_item_selection; }

void Viewport::set_hide_on_checkable_item_selection(bool p_enabled)
{
	_ensure_popup_menu_state()->hide_on_checkable_item_selection = p_enabled;
}

bool Viewport::is_hide_on_checkable_item_selection() const
{
	return _ensure_popup_menu_state()->hide_on_checkable_item_selection;
}

void Viewport::set_hide_on_multistate_item_selection(bool p_enabled)
{
	_ensure_popup_menu_state()->hide_on_multistate_item_selection = p_enabled;
}

bool Viewport::is_hide_on_multistate_item_selection() const
{
	return _ensure_popup_menu_state()->hide_on_multistate_item_selection;
}

float Viewport::get_submenu_popup_delay() const { return _ensure_popup_menu_state()->submenu_timer->get_wait_time(); }

void Viewport::set_allow_search(bool p_allow) { _ensure_popup_menu_state()->allow_search = p_allow; }

bool Viewport::get_allow_search() const { return _ensure_popup_menu_state()->allow_search; }

bool Viewport::is_search_bar_enabled() const { return _ensure_popup_menu_state()->search_bar_enabled; }

int Viewport::get_search_bar_min_item_count() const { return _ensure_popup_menu_state()->search_bar_min_item_count; }

void Viewport::set_search_bar_fuzzy_search_enabled(bool p_enabled)
{
	_ensure_popup_menu_state()->search_bar_fuzzy_search_enabled = p_enabled;
}

bool Viewport::is_search_bar_fuzzy_search_enabled() const
{
	return _ensure_popup_menu_state()->search_bar_fuzzy_search_enabled;
}

void Viewport::set_search_bar_fuzzy_search_max_misses(int p_max_misses)
{
	ERR_FAIL_COND(p_max_misses < 0);
	_ensure_popup_menu_state()->search_bar_fuzzy_search_max_misses = p_max_misses;
}

int Viewport::get_search_bar_fuzzy_search_max_misses() const
{
	return _ensure_popup_menu_state()->search_bar_fuzzy_search_max_misses;
}

void Viewport::clear(bool p_free_submenus) {}

void Viewport::add_autohide_area(const Rect2& p_area) { _ensure_popup_menu_state()->autohide_areas.push_back(p_area); }

void Viewport::clear_autohide_areas() { _ensure_popup_menu_state()->autohide_areas.clear(); }

void Viewport::_native_popup(const Rect2i& p_rect)
{
	Point2i popup_pos = p_rect.position;
	if (is_embedded()) {
		popup_pos = get_embedder()->get_screen_transform().xform(
			popup_pos); // Note: for embedded windows "screen transform" is transform relative to
						// embedder not the actual screen.
		DisplayServerEnums::WindowID wid = get_window_id();
		if (wid == DisplayServerEnums::INVALID_WINDOW_ID) {
			wid = DisplayServerEnums::MAIN_WINDOW_ID;
		}
		popup_pos += DisplayServer::window_get_position(wid);
	}
	float win_scale = get_parent_visible_window()->get_content_scale_factor();
	NativeMenu::set_minimum_width(_ensure_popup_menu_state()->global_menu, p_rect.size.x * win_scale);
	NativeMenu::popup(_ensure_popup_menu_state()->global_menu, popup_pos);
}

void Viewport::set_shrink_height(bool p_shrink) { _ensure_popup_menu_state()->shrink_height = p_shrink; }

bool Viewport::get_shrink_height() const { return _ensure_popup_menu_state()->shrink_height; }

void Viewport::set_shrink_width(bool p_shrink) { _ensure_popup_menu_state()->shrink_width = p_shrink; }

bool Viewport::get_shrink_width() const { return _ensure_popup_menu_state()->shrink_width; }

void Viewport::set_item_icon(int p_idx, const Ref<Texture2D>& p_icon) {}

void Viewport::_shape_item(int) const {}

void Viewport::_input_from_window_internal(const InputEvent&) {}

void Viewport::_close_or_suspend() {}

void Viewport::_activate_submenu(int, bool) {}

#ifndef DISABLE_DEPRECATED

void Viewport::_add_shortcut_bind_compat_36493(
	const Ref<Shortcut>& p_shortcut, int p_id, bool p_global)
{
}

void Viewport::_add_icon_shortcut_bind_compat_36493(
	const Ref<Texture2D>& p_icon, const Ref<Shortcut>& p_shortcut, int p_id, bool p_global)
{
}

void Viewport::_clear_bind_compat_79965() {}

void Viewport::_set_system_menu_root_bind_compat_87452(const String& p_special)
{
	if (p_special == "_dock") {
		set_system_menu(NativeMenu::DOCK_MENU_ID);
	}
	else if (p_special == "_apple") {
		set_system_menu(NativeMenu::APPLICATION_MENU_ID);
	}
	else if (p_special == "_window") {
		set_system_menu(NativeMenu::WINDOW_MENU_ID);
	}
	else if (p_special == "_help") {
		set_system_menu(NativeMenu::HELP_MENU_ID);
	}
}

String Viewport::_get_system_menu_root_bind_compat_87452() const
{
	switch (get_system_menu()) {
	case NativeMenu::APPLICATION_MENU_ID:
		return "_apple";
	case NativeMenu::WINDOW_MENU_ID:
		return "_window";
	case NativeMenu::HELP_MENU_ID:
		return "_help";
	case NativeMenu::DOCK_MENU_ID:
		return "_dock";
	default:
		return "";
	}
}

#endif // DISABLE_DEPRECATED

#include "servers/display/display_server.hh"
#include "servers/display/display_server.hh"
#include "servers/display/display_server.hh"
#include "servers/display/display_server.hh"
#include "servers/display/display_server.hh"
#include "servers/display/display_server.hh"
#include <thirdparty/misc/ok_color_shader.h>
#include "servers/display/display_server.hh"
#include "servers/display/display_server.hh"

#ifdef MACOS_ENABLED
#endif

// ---------------------------------------------------------------------------
// ColorPicker & ColorPickerButton
// ---------------------------------------------------------------------------

static inline bool is_color_overbright(const Color& color)
{
	return (color.r > 1.0) || (color.g > 1.0) || (color.b > 1.0);
}

void ColorPicker::_update_theme_item_cache()
{
	Control::_update_theme_item_cache();

	tc_base_scale = get_theme_default_base_scale();
}

void ColorPicker::set_focus_on_picker_shape() {}

void ColorPicker::set_old_color(const Color& p_color) { old_color = p_color; }

void ColorPicker::set_display_old_color(bool p_enabled) { display_old_color = p_enabled; }

bool ColorPicker::is_displaying_old_color() const { return display_old_color; }

bool ColorPicker::is_editing_alpha() const { return edit_alpha; }

bool ColorPicker::is_editing_intensity() const { return edit_intensity; }

void ColorPicker::_slider_drag_started() { currently_dragging = true; }

Slider* ColorPicker::get_slider(int p_idx)
{
	ERR_FAIL_INDEX_V(p_idx, MODE_MAX, nullptr);
	return sliders[p_idx];
}

Vector<float> ColorPicker::get_active_slider_values()
{
	Vector<float> cur_values;
	for (int i = 0; i < current_slider_count; i++) {
		cur_values.push_back(sliders[i]->get_value());
	}
	cur_values.push_back(alpha_slider->get_value());
	return cur_values;
}

void ColorPicker::_copy_normalized_to_hsv_okhsl()
{
	if (!okhsl_cached) {
		ok_hsl_h = color_normalized.get_ok_hsl_h();
		ok_hsl_s = color_normalized.get_ok_hsl_s();
		ok_hsl_l = color_normalized.get_ok_hsl_l();
	}
	if (!hsv_cached) {
		h = color_normalized.get_h();
		s = color_normalized.get_s();
		v = color_normalized.get_v();
	}
	hsv_cached = false;
	okhsl_cached = false;
}

void ColorPicker::_copy_hsv_okhsl_to_normalized()
{
	color_normalized.set_hsv(h, s, v, color_normalized.a);
}

Color ColorPicker::_color_apply_intensity(const Color& col) const
{
	if (intensity == 0.0f) {
		return col;
	}
	Color linear_color = col.srgb_to_linear();
	Color result;
	float multiplier = Math::pow(2, intensity);
	for (int i = 0; i < 3; i++) {
		result[i] = linear_color[i] * multiplier;
	}
	result.a = col.a;
	return result.linear_to_srgb();
}

void ColorPicker::_normalized_apply_intensity_to_color()
{
	color = _color_apply_intensity(color_normalized);
}

void ColorPicker::_copy_color_to_normalized_and_intensity()
{
	Color linear_color = color.srgb_to_linear();
	float multiplier = MAX(1, MAX(MAX(linear_color.r, linear_color.g), linear_color.b));
	for (int i = 0; i < 3; i++) {
		color_normalized[i] = linear_color[i] / multiplier;
	}
	color_normalized.a = linear_color.a;
	color_normalized = color_normalized.linear_to_srgb();
	intensity = Math::log2(multiplier);
}

void ColorPicker::_reset_sliders_theme()
{
	Ref<StyleBox> style_box_flat(memnew(StyleBox(StyleBox::STYLE_FLAT)));
	style_box_flat->set_content_margin(SIDE_TOP, 16 * tc_base_scale);
	style_box_flat->set_bg_color(Color(0.2, 0.23, 0.31).lerp(Color(0, 0, 0, 1), 0.3).clamp());

	for (int i = 0; i < MODE_SLIDER_COUNT; i++) {
		sliders[i]->begin_bulk_theme_override();
		sliders[i]->add_theme_icon_override(SNAME("grabber"), tc_bar_arrow.ptr());
		sliders[i]->add_theme_icon_override(
			SNAME("grabber_highlight"), tc_bar_arrow.ptr());
		sliders[i]->add_theme_constant_override(
			SNAME("grabber_offset"), 8 * tc_base_scale);
		if (!colorize_sliders) {
			sliders[i]->add_theme_style_override(SNAME("slider"), style_box_flat.ptr());
		}
		sliders[i]->end_bulk_theme_override();
	}

	alpha_slider->begin_bulk_theme_override();
	alpha_slider->add_theme_icon_override(SNAME("grabber"), tc_bar_arrow.ptr());
	alpha_slider->add_theme_icon_override(SNAME("grabber_highlight"), tc_bar_arrow.ptr());
	alpha_slider->add_theme_constant_override(SNAME("grabber_offset"), 8 * tc_base_scale);
	if (!colorize_sliders) {
		alpha_slider->add_theme_style_override(SNAME("slider"), style_box_flat.ptr());
	}
	alpha_slider->end_bulk_theme_override();
}

void ColorPicker::_text_copy_pressed()
{
	DisplayServer::clipboard_set(c_text->get_text());
}

Color ColorPicker::get_pick_color() const { return color; }

Color ColorPicker::get_old_color() const { return old_color; }

ColorPicker::PickerShapeType ColorPicker::get_picker_shape() const { return current_shape; }

inline int ColorPicker::_get_preset_size()
{
	int sep = preset_container ? preset_container->layout_h_separation : 0;
	return (int(get_minimum_size().width) - (sep * (PRESET_COLUMN_COUNT - 1))) /
		   PRESET_COLUMN_COUNT;
}

void ColorPicker::_load_palette()
{
	List<String> extensions;
	ResourceLoader::get_recognized_extensions_for_type("ColorPalette", &extensions);

	file_dialog->set_title(ETR("Load Color Palette"));
	file_dialog->clear_filters();
	for (const String& K : extensions) {
		file_dialog->add_filter("*." + K);
	}

	file_dialog->set_file_mode(FileDialog::FILE_MODE_OPEN_FILE);
	file_dialog->set_current_file("");
	file_dialog->popup_centered_ratio();
}

Control* ColorPicker::get_slider_container() { return slider_gc; }

PackedColorArray ColorPicker::get_presets() const
{
	PackedColorArray arr;
	arr.resize(presets.size());
	int i = 0;
	for (List<Color>::ConstIterator itr = presets.begin(); itr != presets.end(); ++itr, ++i) {
		arr.set(i, *itr);
	}
	return arr;
}

PackedColorArray ColorPicker::get_recent_presets() const
{
	PackedColorArray arr;
	arr.resize(recent_presets.size());
	int i = 0;
	for (List<Color>::ConstIterator itr = recent_presets.begin(); itr != recent_presets.end();
		 ++itr, ++i) {
		arr.set(i, *itr);
	}
	return arr;
}

ColorPicker::ColorModeType ColorPicker::get_color_mode() const { return current_mode; }

void ColorPicker::set_colorize_sliders(bool p_colorize_sliders)
{
	if (colorize_sliders == p_colorize_sliders) {
		return;
	}

	colorize_sliders = p_colorize_sliders;

	if (colorize_sliders) {
		Ref<StyleBox> style_box_empty(memnew(StyleBox(StyleBox::STYLE_EMPTY)));

		for (int i = 0; i < MODE_SLIDER_COUNT; i++) {
			sliders[i]->add_theme_style_override("slider", style_box_empty.ptr());
		}

		alpha_slider->add_theme_style_override("slider", style_box_empty.ptr());
	}
	else {
		Ref<StyleBox> style_box_flat(memnew(StyleBox(StyleBox::STYLE_FLAT)));
		style_box_flat->set_content_margin(SIDE_TOP, 16 * tc_base_scale);
		style_box_flat->set_bg_color(Color(0.2, 0.23, 0.31).lerp(Color(0, 0, 0, 1), 0.3).clamp());

		for (int i = 0; i < MODE_SLIDER_COUNT; i++) {
			sliders[i]->add_theme_style_override("slider", style_box_flat.ptr());
		}

		alpha_slider->add_theme_style_override("slider", style_box_flat.ptr());
	}
}

bool ColorPicker::is_colorizing_sliders() const { return colorize_sliders; }

void ColorPicker::set_deferred_mode(bool p_enabled) { deferred_mode_enabled = p_enabled; }

bool ColorPicker::is_deferred_mode() const { return deferred_mode_enabled; }

void ColorPicker::_sample_draw()
{
	Rect2 rect_new;
	Rect2 rect_old;

	if (display_old_color) {
		rect_new = Rect2(Point2(sample->get_size().width * 0.5, 0),
			Size2(sample->get_size().width * 0.5, sample->get_size().height * 0.95));

		rect_old = Rect2(
			Point2(), Size2(sample->get_size().width * 0.5, sample->get_size().height * 0.95));

		if (old_color.a < 1.0) {
			sample->draw_texture_rect(tc_sample_bg.ptr(), rect_old, true);
		}

		sample->draw_rect(rect_old, old_color);

		if (!old_color.is_equal_approx(color)) {
			sample->draw_texture(tc_sample_revert.ptr(),
				rect_old.size * 0.5 - tc_sample_revert->get_size() * 0.5,
				Math::lerp(0.75f, old_color.get_luminance(), old_color.a) < 0.455
					? Color(1, 1, 1)
					: (Color(0.01, 0.01, 0.01)));

			sample->set_focus_mode(FOCUS_ALL);
		}
		else {
			sample->set_focus_mode(FOCUS_NONE);
		}

		if (is_color_overbright(color)) {
			sample->draw_texture(tc_overbright_indicator.ptr(), Point2());
		}
	}
	else {
		rect_new =
			Rect2(Point2(), Size2(sample->get_size().width, sample->get_size().height * 0.95));
	}

	if (color.a < 1.0) {
		sample->draw_texture_rect(tc_sample_bg.ptr(), rect_new, true);
	}

	sample->draw_rect(rect_new, color);

	if (display_old_color && !old_color.is_equal_approx(color) && sample->has_focus(true)) {
		RID ci = sample->get_canvas_item();
		tc_sample_focus->draw(ci, rect_old);
	}

	if (is_color_overbright(color)) {
		sample->draw_texture(
			tc_overbright_indicator.ptr(), Point2(sample->get_size().width * 0.5, 0));
	}
}

void ColorPicker::_slider_draw(int p_which) { (void)p_which; }

void ColorPicker::_alpha_slider_draw()
{
	if (!colorize_sliders) {
		return;
	}
	Vector<Vector2> pos;
	pos.resize(4);
	Vector<Color> col;
	col.resize(4);
	Size2 size = alpha_slider->get_size();
	Color left_color;
	Color right_color;
	const real_t margin = 16 * tc_base_scale;
	alpha_slider->draw_texture_rect(
		tc_sample_bg.ptr(), Rect2(Point2(0, 0), Size2(size.x, margin)), true);

	left_color = color_normalized;
	left_color.a = 0;
	right_color = color_normalized;
	right_color.a = 1;

	col.set(0, left_color);
	col.set(1, right_color);
	col.set(2, right_color);
	col.set(3, left_color);
	pos.set(0, Vector2(0, 0));
	pos.set(1, Vector2(size.x, 0));
	pos.set(2, Vector2(size.x, margin));
	pos.set(3, Vector2(0, margin));

	alpha_slider->draw_polygon(pos, col);
}

void ColorPicker::_line_edit_input(const InputEvent& p_event)
{
	if (p_event.type == InputEventType::MOUSE_BUTTON && !p_event.is_pressed() &&
		p_event.mouse_button.button_index == MouseButton::LEFT) {
		line_edit_mouse_release = true;
	}
}

void ColorPicker::_text_changed(const String&) { text_changed = true; }

void ColorPicker::_block_input_on_popup_show()
{
	if (!SceneTree::get_root()->is_embedding_subwindows()) {
		get_viewport()->set_disable_input(true);
	}
}

void ColorPicker::_enable_input_on_popup_hide()
{
	if (!SceneTree::get_root()->is_embedding_subwindows()) {
		get_viewport()->set_disable_input(false);
	}
}

bool ColorPicker::are_swatches_enabled() const { return can_add_swatches; }

bool ColorPicker::are_presets_visible() const { return presets_visible; }

bool ColorPicker::are_modes_visible() const { return color_modes_visible; }

bool ColorPicker::is_sampler_visible() const { return sampler_visible; }

bool ColorPicker::are_sliders_visible() const { return sliders_visible; }

bool ColorPicker::is_hex_visible() const { return hex_visible; }

void ColorPicker::_req_permission()
{
#ifdef MACOS_ENABLED
	OS::request_permission("macos.permission.RECORD_SCREEN");
#endif
}

ColorPicker::ColorPicker()
{
	layout_type = LAYOUT_BOX;
	layout_orientation = VERTICAL;
}

ColorPicker::~ColorPicker() {}

void ColorPickerButton::_notification(int p_what)
{
	switch (p_what) {
	case NOTIFICATION_ACCESSIBILITY_UPDATE: {
		RID ae = get_accessibility_element();
		ERR_FAIL_COND(ae.is_null());

		AccessibilityServer::update_set_role(
			ae, AccessibilityServerEnums::AccessibilityRole::ROLE_BUTTON);
		AccessibilityServer::update_set_popup_type(
			ae, AccessibilityServerEnums::AccessibilityPopupType::POPUP_DIALOG);
		AccessibilityServer::update_set_color_value(ae, color);
	} break;

	case NOTIFICATION_DRAW: {
		if (tc_normal_style.is_valid()) {
			const Rect2 r = Rect2(tc_normal_style->get_offset(),
				get_size() - tc_normal_style->get_minimum_size());
			if (tc_background_icon.is_valid()) {
				draw_texture_rect(tc_background_icon.ptr(), r, true);
			}
			draw_rect(r, color);

			if ((color.r > 1 || color.g > 1 || color.b > 1) &&
				tc_overbright_indicator.is_valid()) {
				draw_texture(tc_overbright_indicator.ptr(),
					tc_normal_style->get_offset());
			}
		}
	} break;

	case NOTIFICATION_WM_CLOSE_REQUEST: {
		if (popup) {
			popup->hide();
		}
	} break;

	case NOTIFICATION_VISIBILITY_CHANGED: {
		if (popup && !is_visible_in_tree()) {
			popup->hide();
		}
	} break;
	}
}

void ColorPickerButton::_update_picker()
{
	if (!popup) {
		popup = memnew(Viewport(Viewport::VIEWPORT_POPUP, true));
		picker = memnew(ColorPicker);
		popup->add_child(picker);
		add_child(popup, false, INTERNAL_MODE_FRONT);
	}
}

Popup* ColorPickerButton::get_popup()
{
	_update_picker();
	return popup;
}

ColorPicker* ColorPickerButton::get_picker()
{
	_update_picker();
	return picker;
}

Color ColorPickerButton::get_pick_color() const { return color; }

bool ColorPickerButton::is_editing_alpha() const { return edit_alpha; }

bool ColorPickerButton::is_editing_intensity() const { return edit_intensity; }

ColorPickerButton::ColorPickerButton(const String& p_text)
{
	button = memnew(Button(p_text));
	button->set_anchors_and_offsets_preset(PRESET_FULL_RECT);
	add_child(button, false, INTERNAL_MODE_FRONT);
}

// ---------------------------------------------------------------------------
// ColorRect
// ---------------------------------------------------------------------------

Color ColorRect::get_color() const { return color; }

void ColorRect::_notification(int p_what)
{
	switch (p_what) {
	case NOTIFICATION_ACCESSIBILITY_UPDATE: {
		RID ae = get_accessibility_element();
		ERR_FAIL_COND(ae.is_null());

		AccessibilityServer::update_set_color_value(ae, color);
	} break;

	case NOTIFICATION_DRAW: {
		drawing = true;
		printf(">>> ColorRect NOTIFICATION_DRAW running! size = (%f, %f)\n", get_size().x,
			get_size().y);
		draw_rect(Rect2(Point2(), get_size()), color);
		drawing = false;
	} break;
	}
}

void ColorRect::notification(int p_what) { _notification(p_what); }

void ColorRect::queue_redraw()
{
	if (!canvas_item.is_valid()) {
		return;
	}
	Renderer::canvas_item_clear(canvas_item);
	drawing = true;
	_notification(NOTIFICATION_DRAW);
	drawing = false;
}

void ColorRect::set_color(const Color& p_color)
{
	color = p_color;
	queue_redraw(); // Statically calls ColorRect::queue_redraw()
}

// ---------------------------------------------------------------------------
// TextureProgressBar
// ---------------------------------------------------------------------------

void TextureProgressBar::set_under_texture(const Ref<Texture2D>& p_texture)
{
	_set_texture(&under, p_texture);
}

Ref<Texture2D> TextureProgressBar::get_under_texture() const { return under; }

void TextureProgressBar::set_over_texture(const Ref<Texture2D>& p_texture)
{
	_set_texture(&over, p_texture);
}

Ref<Texture2D> TextureProgressBar::get_over_texture() const { return over; }

int TextureProgressBar::get_stretch_margin(Side p_side) const
{
	ERR_FAIL_INDEX_V((int)p_side, 4, 0);
	return stretch_margin[p_side];
}

bool TextureProgressBar::get_nine_patch_stretch() const { return nine_patch_stretch; }

Size2 TextureProgressBar::get_minimum_size() const
{
	if (nine_patch_stretch) {
		return Size2(stretch_margin[SIDE_LEFT] + stretch_margin[SIDE_RIGHT],
			stretch_margin[SIDE_TOP] + stretch_margin[SIDE_BOTTOM]);
	}

	Size2 size = Size2(1, 1);
	if (under.is_valid()) {
		size = size.max(under->get_size());
	}
	if (progress.is_valid()) {
		size = size.max(progress->get_size());
	}
	if (over.is_valid()) {
		size = size.max(over->get_size());
	}
	return size;
}

void TextureProgressBar::set_progress_texture(const Ref<Texture2D>& p_texture)
{
	_set_texture(&progress, p_texture);
}

Ref<Texture2D> TextureProgressBar::get_progress_texture() const { return progress; }

Point2 TextureProgressBar::get_progress_offset() const { return progress_offset; }

Color TextureProgressBar::get_tint_under() const { return tint_under; }

Color TextureProgressBar::get_tint_progress() const { return tint_progress; }

Color TextureProgressBar::get_tint_over() const { return tint_over; }

Point2 TextureProgressBar::unit_val_to_uv(float val)
{
	if (progress.is_null()) {
		return Point2();
	}

	if (val < 0) {
		val += 1;
	}
	if (val > 1) {
		val -= 1;
	}

	Point2 p = get_relative_center();

	// Minimal version of Liang-Barsky clipping algorithm
	float angle = (val * Math::TAU) - Math::PI * 0.5;
	Point2 dir = Vector2(Math::cos(angle), Math::sin(angle));
	float t1 = 1.0;
	float cp = 0.0;
	float cq = 0.0;
	float cr = 0.0;
	float edgeLeft = 0.0;
	float edgeRight = 1.0;
	float edgeBottom = 0.0;
	float edgeTop = 1.0;

	for (int edge = 0; edge < 4; edge++) {
		if (edge == 0) {
			if (dir.x > 0) {
				continue;
			}
			cq = -(edgeLeft - p.x);
			dir.x *= 2.0 * cq;
			cp = -dir.x;
		}
		else if (edge == 1) {
			if (dir.x < 0) {
				continue;
			}
			cq = (edgeRight - p.x);
			dir.x *= 2.0 * cq;
			cp = dir.x;
		}
		else if (edge == 2) {
			if (dir.y > 0) {
				continue;
			}
			cq = -(edgeBottom - p.y);
			dir.y *= 2.0 * cq;
			cp = -dir.y;
		}
		else if (edge == 3) {
			if (dir.y < 0) {
				continue;
			}
			cq = (edgeTop - p.y);
			dir.y *= 2.0 * cq;
			cp = dir.y;
		}
		cr = cq / cp;
		if (cr >= 0 && cr < t1) {
			t1 = cr;
		}
	}
	return (p + t1 * dir);
}

Point2 TextureProgressBar::get_relative_center()
{
	if (progress.is_null()) {
		return Point2();
	}
	Point2 p = progress->get_size() / 2;
	p += rad_center_off;
	p.x /= progress->get_width();
	p.y /= progress->get_height();
	p = p.clampf(0, 1);
	return p;
}

void TextureProgressBar::draw_nine_patch_stretched(
	const Ref<Texture2D>& p_texture, FillMode p_mode, double p_ratio, const Color& p_modulate)
{
	Vector2 texture_size = p_texture->get_size();
	Vector2 topleft = Vector2(stretch_margin[SIDE_LEFT], stretch_margin[SIDE_TOP]);
	Vector2 bottomright = Vector2(stretch_margin[SIDE_RIGHT], stretch_margin[SIDE_BOTTOM]);

	Rect2 src_rect = Rect2(Point2(), texture_size);
	Rect2 dst_rect = Rect2(Point2(), get_size());

	if (p_ratio < 1.0) {
		// Drawing a partially-filled 9-patch is a little tricky -
		// texture is divided by 3 sections toward fill direction,
		// then middle section is stretching while the other two aren't.

		double width_total = 0.0;
		double width_texture = 0.0;
		double first_section_size = 0.0;
		double last_section_size = 0.0;
		switch (p_mode) {
		case FILL_LEFT_TO_RIGHT: {
			width_total = dst_rect.size.x;
			width_texture = texture_size.x;
			first_section_size = topleft.x;
			last_section_size = bottomright.x;
		} break;
		case FILL_RIGHT_TO_LEFT: {
			width_total = dst_rect.size.x;
			width_texture = texture_size.x;
			// In contrast to `FILL_LEFT_TO_RIGHT`, `first_section_size` and `last_section_size`
			// should switch value.
			first_section_size = bottomright.x;
			last_section_size = topleft.x;
		} break;
		case FILL_TOP_TO_BOTTOM: {
			width_total = dst_rect.size.y;
			width_texture = texture_size.y;
			first_section_size = topleft.y;
			last_section_size = bottomright.y;
		} break;
		case FILL_BOTTOM_TO_TOP: {
			width_total = dst_rect.size.y;
			width_texture = texture_size.y;
			// Similar to `FILL_RIGHT_TO_LEFT`.
			first_section_size = bottomright.y;
			last_section_size = topleft.y;
		} break;
		case FILL_BILINEAR_LEFT_AND_RIGHT: {
			width_total = dst_rect.size.x;
			width_texture = texture_size.x;
			first_section_size = topleft.x;
			last_section_size = bottomright.x;
		} break;
		case FILL_BILINEAR_TOP_AND_BOTTOM: {
			width_total = dst_rect.size.y;
			width_texture = texture_size.y;
			first_section_size = topleft.y;
			last_section_size = bottomright.y;
		} break;
		case FILL_CLOCKWISE:
		case FILL_CLOCKWISE_AND_COUNTER_CLOCKWISE:
		case FILL_COUNTER_CLOCKWISE: {
			// Those modes are circular, not relevant for nine patch.
		} break;
		case FILL_MODE_MAX:
			break;
		}

		double width_filled = width_total * p_ratio;
		double middle_section_size =
			MAX(0.0, width_texture - first_section_size - last_section_size);

		// Maximum middle texture size.
		double max_middle_texture_size = middle_section_size;

		// Maximum real middle texture size.
		double max_middle_real_size =
			MAX(0.0, width_total - (first_section_size + last_section_size));

		switch (p_mode) {
		case FILL_BILINEAR_LEFT_AND_RIGHT:
		case FILL_BILINEAR_TOP_AND_BOTTOM: {
			last_section_size = MAX(0.0, last_section_size - (width_total - width_filled) * 0.5);
			first_section_size = MAX(0.0, first_section_size - (width_total - width_filled) * 0.5);

			// When `width_filled` increases, `middle_section_size` only increases when either of
			// `first_section_size` and `last_section_size` is zero. Also, it should always be
			// smaller than or equal to `(width_total - (first_section_size + last_section_size))`.
			double real_middle_size = width_filled - first_section_size - last_section_size;
			middle_section_size *=
				MIN(max_middle_real_size, real_middle_size) / max_middle_real_size;

			width_texture =
				MIN(width_texture, first_section_size + middle_section_size + last_section_size);
		} break;
		case FILL_MODE_MAX:
			break;
		default: {
			middle_section_size *=
				MIN(1.0, (MAX(0.0, width_filled - first_section_size) /
							 MAX(1.0, width_total - first_section_size - last_section_size)));
			last_section_size = MAX(0.0, last_section_size - (width_total - width_filled));
			first_section_size = MIN(first_section_size, width_filled);
			width_texture =
				MIN(width_texture, first_section_size + middle_section_size + last_section_size);
		}
		}

		switch (p_mode) {
		case FILL_LEFT_TO_RIGHT: {
			src_rect.size.x = width_texture;
			dst_rect.size.x = width_filled;
			topleft.x = first_section_size;
			bottomright.x = last_section_size;
		} break;
		case FILL_RIGHT_TO_LEFT: {
			src_rect.position.x += src_rect.size.x - width_texture;
			src_rect.size.x = width_texture;
			dst_rect.position.x += width_total - width_filled;
			dst_rect.size.x = width_filled;
			topleft.x = last_section_size;
			bottomright.x = first_section_size;
		} break;
		case FILL_TOP_TO_BOTTOM: {
			src_rect.size.y = width_texture;
			dst_rect.size.y = width_filled;
			bottomright.y = last_section_size;
			topleft.y = first_section_size;
		} break;
		case FILL_BOTTOM_TO_TOP: {
			src_rect.position.y += src_rect.size.y - width_texture;
			src_rect.size.y = width_texture;
			dst_rect.position.y += width_total - width_filled;
			dst_rect.size.y = width_filled;
			topleft.y = last_section_size;
			bottomright.y = first_section_size;
		} break;
		case FILL_BILINEAR_LEFT_AND_RIGHT: {
			double center_mapped_from_real_width =
				(width_total * 0.5 - topleft.x) / max_middle_real_size * max_middle_texture_size +
				topleft.x;
			double drift_from_unscaled_center = 0;
			if (bottomright.y != topleft.y) { // To avoid division by zero.
				drift_from_unscaled_center =
					(src_rect.size.x * 0.5 - center_mapped_from_real_width) *
					(last_section_size - first_section_size) / (bottomright.x - topleft.x);
			}

			src_rect.position.x +=
				center_mapped_from_real_width + drift_from_unscaled_center - width_texture * 0.5;
			src_rect.size.x = width_texture;
			dst_rect.position.x += (width_total - width_filled) * 0.5;
			dst_rect.size.x = width_filled;
			topleft.x = first_section_size;
			bottomright.x = last_section_size;
		} break;
		case FILL_BILINEAR_TOP_AND_BOTTOM: {
			double center_mapped_from_real_width =
				(width_total * 0.5 - topleft.y) / max_middle_real_size * max_middle_texture_size +
				topleft.y;
			double drift_from_unscaled_center = 0;
			if (bottomright.y != topleft.y) { // To avoid division by zero.
				drift_from_unscaled_center =
					(src_rect.size.y * 0.5 - center_mapped_from_real_width) *
					(last_section_size - first_section_size) / (bottomright.y - topleft.y);
			}

			src_rect.position.y +=
				center_mapped_from_real_width + drift_from_unscaled_center - width_texture * 0.5;
			src_rect.size.y = width_texture;
			dst_rect.position.y += (width_total - width_filled) * 0.5;
			dst_rect.size.y = width_filled;
			topleft.y = first_section_size;
			bottomright.y = last_section_size;
		} break;
		case FILL_CLOCKWISE:
		case FILL_CLOCKWISE_AND_COUNTER_CLOCKWISE:
		case FILL_COUNTER_CLOCKWISE: {
			// Those modes are circular, not relevant for nine patch.
		} break;
		case FILL_MODE_MAX:
			break;
		}
	}

	if (p_texture == progress) {
		dst_rect.position += progress_offset;
	}
	p_texture->get_rect_region(dst_rect, src_rect, dst_rect, src_rect);

	RID ci = get_canvas_item();
	Renderer::canvas_item_add_nine_patch(ci, dst_rect, src_rect,
		p_texture->get_scaled_rid(), topleft, bottomright, RSE::NINE_PATCH_STRETCH,
		RSE::NINE_PATCH_STRETCH, true, p_modulate);
}

void TextureProgressBar::_notification(int p_what)
{
	switch (p_what) {
	case NOTIFICATION_ACCESSIBILITY_UPDATE: {
		RID ae = get_accessibility_element();
		ERR_FAIL_COND(ae.is_null());

		AccessibilityServer::update_set_role(
			ae, AccessibilityServerEnums::AccessibilityRole::ROLE_PROGRESS_INDICATOR);
	} break;

	case NOTIFICATION_DRAW: {
		if (under.is_valid()) {
			if (nine_patch_stretch) {
				draw_nine_patch_stretched(under, mode, 1.0, tint_under);
			}
			else {
				draw_texture(under.ptr(), Point2(), tint_under);
			}
		}

		if (progress.is_valid()) {
			const bool is_radial_mode = (mode == FILL_CLOCKWISE || mode == FILL_COUNTER_CLOCKWISE ||
										 mode == FILL_CLOCKWISE_AND_COUNTER_CLOCKWISE);

			if (nine_patch_stretch && !is_radial_mode) {
				draw_nine_patch_stretched(progress, mode, get_as_ratio(), tint_progress);
			}
			else {
				Size2 s = progress->get_size();
				switch (mode) {
				case FILL_LEFT_TO_RIGHT: {
					Rect2 region = Rect2(progress_offset, Size2(s.x * get_as_ratio(), s.y));
					Rect2 source = Rect2(Point2(), Size2(s.x * get_as_ratio(), s.y));
					draw_texture_rect_region(progress.ptr(), region, source, tint_progress);
				} break;
				case FILL_RIGHT_TO_LEFT: {
					Rect2 region = Rect2(progress_offset + Point2(s.x - s.x * get_as_ratio(), 0),
						Size2(s.x * get_as_ratio(), s.y));
					Rect2 source = Rect2(
						Point2(s.x - s.x * get_as_ratio(), 0), Size2(s.x * get_as_ratio(), s.y));
					draw_texture_rect_region(progress.ptr(), region, source, tint_progress);
				} break;
				case FILL_TOP_TO_BOTTOM: {
					Rect2 region =
						Rect2(progress_offset + Point2(), Size2(s.x, s.y * get_as_ratio()));
					Rect2 source = Rect2(Point2(), Size2(s.x, s.y * get_as_ratio()));
					draw_texture_rect_region(progress.ptr(), region, source, tint_progress);
				} break;
				case FILL_BOTTOM_TO_TOP: {
					Rect2 region = Rect2(progress_offset + Point2(0, s.y - s.y * get_as_ratio()),
						Size2(s.x, s.y * get_as_ratio()));
					Rect2 source = Rect2(
						Point2(0, s.y - s.y * get_as_ratio()), Size2(s.x, s.y * get_as_ratio()));
					draw_texture_rect_region(progress.ptr(), region, source, tint_progress);
				} break;
				case FILL_CLOCKWISE:
				case FILL_COUNTER_CLOCKWISE:
				case FILL_CLOCKWISE_AND_COUNTER_CLOCKWISE: {
					if (nine_patch_stretch) {
						s = get_size();
					}

					float val = get_as_ratio() * rad_max_degrees / 360;
					if (val == 1) {
						Rect2 region = Rect2(progress_offset, s);
						Rect2 source = Rect2(Point2(), progress->get_size());
						draw_texture_rect_region(progress.ptr(), region, source, tint_progress);
					}
					else if (val != 0) {
						LocalVector<float> pts;
						float direction = mode == FILL_COUNTER_CLOCKWISE ? -1 : 1;
						float start;

						if (mode == FILL_CLOCKWISE_AND_COUNTER_CLOCKWISE) {
							start = rad_init_angle / 360 - val / 2;
						}
						else {
							start = rad_init_angle / 360;
						}

						float end = start + direction * val;
						float from = MIN(start, end);
						float to = MAX(start, end);
						pts.push_back(from);
						for (float corner = Math::floor(from * 4 + 0.5) * 0.25 + 0.125; corner < to;
							 corner += 0.25) {
							pts.push_back(corner);
						}
						pts.push_back(to);

						Vector<Point2> uvs;
						Vector<Point2> points;
						for (const float& f : pts) {
							Point2 uv = unit_val_to_uv(f);
							if (uvs.has(uv)) {
								continue;
							}
							points.push_back(progress_offset + Point2(uv.x * s.x, uv.y * s.y));
							uvs.push_back(uv);
						}

						// Filter out an edge case where almost equal `from`, `to` were mapped to
						// the same UV.
						if (points.size() >= 2) {
							Point2 center_point = get_relative_center();
							points.push_back(progress_offset + s * center_point);
							uvs.push_back(center_point);

							Vector<Color> colors;
							colors.push_back(tint_progress);
							draw_polygon(points, colors, uvs, progress);
						}
					}
				} break;
				case FILL_BILINEAR_LEFT_AND_RIGHT: {
					Rect2 region =
						Rect2(progress_offset + Point2(s.x / 2 - s.x * get_as_ratio() / 2, 0),
							Size2(s.x * get_as_ratio(), s.y));
					Rect2 source = Rect2(Point2(s.x / 2 - s.x * get_as_ratio() / 2, 0),
						Size2(s.x * get_as_ratio(), s.y));
					draw_texture_rect_region(progress.ptr(), region, source, tint_progress);
				} break;
				case FILL_BILINEAR_TOP_AND_BOTTOM: {
					Rect2 region =
						Rect2(progress_offset + Point2(0, s.y / 2 - s.y * get_as_ratio() / 2),
							Size2(s.x, s.y * get_as_ratio()));
					Rect2 source = Rect2(Point2(0, s.y / 2 - s.y * get_as_ratio() / 2),
						Size2(s.x, s.y * get_as_ratio()));
					draw_texture_rect_region(progress.ptr(), region, source, tint_progress);
				} break;
				case FILL_MODE_MAX:
					break;
				}
			}
#ifdef TOOLS_ENABLED
			// Draw a reference cross for radial modes.
			if (is_radial_mode && is_part_of_edited_scene()) {
				Point2 p;

				if (nine_patch_stretch) {
					p = get_size();
				}
				else {
					p = progress->get_size();
				}

				p *= get_relative_center();
				p += progress_offset;
				draw_line(p - Point2(8, 0), p + Point2(8, 0), Color(0.9, 0.5, 0.5), 2);
				draw_line(p - Point2(0, 8), p + Point2(0, 8), Color(0.9, 0.5, 0.5), 2);
			}
#endif
		}

		if (over.is_valid()) {
			if (nine_patch_stretch) {
				draw_nine_patch_stretched(over, mode, 1.0, tint_over);
			}
			else {
				draw_texture(over.ptr(), Point2(), tint_over);
			}
		}
	} break;
	}
}

int TextureProgressBar::get_fill_mode() { return mode; }

float TextureProgressBar::get_radial_initial_angle() { return rad_init_angle; }

float TextureProgressBar::get_fill_degrees() { return rad_max_degrees; }

Point2 TextureProgressBar::get_radial_center_offset() { return rad_center_off; }

TextureProgressBar::TextureProgressBar() { set_mouse_filter(MOUSE_FILTER_PASS); }

void TextureProgressBar::_set_texture(Ref<Texture2D>*, Ref<Texture2D> const&) {}

void TextureProgressBar::set_tint_under(Color const&) {}

void TextureProgressBar::set_fill_mode(int) {}

// ---------------------------------------------------------------------------
// Slider
// ---------------------------------------------------------------------------

Size2 Slider::get_minimum_size() const
{
	Size2i ss = tc_slider_style->get_minimum_size();
	Size2i rs = tc_grabber_icon->get_size();

	if (orientation == HORIZONTAL) {
		return Size2i(ss.width, MAX(ss.height, rs.height));
	}
	else {
		return Size2i(MAX(ss.width, rs.width), ss.height);
	}
}

void Slider::_notification(int p_what)
{
	switch (p_what) {
	case NOTIFICATION_INTERNAL_PROCESS: {
		if (Input::is_action_just_released("ui_left") ||
			Input::is_action_just_released("ui_right") || Input::is_action_just_released("ui_up") ||
			Input::is_action_just_released("ui_down")) {
			gamepad_event_delay_ms = DEFAULT_GAMEPAD_EVENT_DELAY_MS;
			set_process_internal(false);
			return;
		}

		gamepad_event_delay_ms -= get_process_delta_time();
		if (gamepad_event_delay_ms <= 0) {
			gamepad_event_delay_ms = GAMEPAD_EVENT_REPEAT_RATE_MS + gamepad_event_delay_ms;
			if (orientation == HORIZONTAL) {
				if (Input::is_action_pressed("ui_left")) {
					if (is_layout_rtl()) {
						set_value(get_value() + (custom_step >= 0 ? custom_step : get_step()));
					}
					else {
						set_value(get_value() - (custom_step >= 0 ? custom_step : get_step()));
					}
				}

				if (Input::is_action_pressed("ui_right")) {
					if (is_layout_rtl()) {
						set_value(get_value() - (custom_step >= 0 ? custom_step : get_step()));
					}
					else {
						set_value(get_value() + (custom_step >= 0 ? custom_step : get_step()));
					}
				}
			}
			else if (orientation == VERTICAL) {
				if (Input::is_action_pressed("ui_down")) {
					set_value(get_value() - (custom_step >= 0 ? custom_step : get_step()));
				}

				if (Input::is_action_pressed("ui_up")) {
					set_value(get_value() + (custom_step >= 0 ? custom_step : get_step()));
				}
			}
		}
	} break;

	case NOTIFICATION_ACCESSIBILITY_UPDATE: {
		RID ae = get_accessibility_element();
		ERR_FAIL_COND(ae.is_null());

		AccessibilityServer::update_set_role(
			ae, AccessibilityServerEnums::AccessibilityRole::ROLE_SLIDER);
	} break;

	case NOTIFICATION_VISIBILITY_CHANGED:
	case NOTIFICATION_EXIT_TREE: {
		mouse_inside = false;
	} break;

	case NOTIFICATION_DRAW: {
		RID ci = get_canvas_item();
		Size2i size = get_size();
		double ratio = Math::is_nan(get_as_ratio()) ? 0 : get_as_ratio();

		Ref<StyleBox> style = tc_slider_style;
		Ref<Texture2D> tick = tc_tick_icon;

		bool highlighted = editable && (mouse_inside || has_focus(true));
		Ref<Texture2D> grabber;
		if (editable) {
			if (highlighted) {
				grabber = tc_grabber_hl_icon;
			}
			else {
				grabber = tc_grabber_icon;
			}
		}
		else {
			grabber = tc_grabber_disabled_icon;
		}

		Ref<StyleBox> grabber_area;
		if (highlighted) {
			grabber_area = tc_grabber_area_hl_style;
		}
		else {
			grabber_area = tc_grabber_area_style;
		}

		if (orientation == VERTICAL) {
			int widget_width = style->get_minimum_size().width;
			double areasize =
				size.height - (tc_center_grabber ? 0 : grabber->get_height());
			int grabber_shift = tc_center_grabber ? grabber->get_height() / 2 : 0;
			style->draw(ci, Rect2i(Point2i(size.width / 2 - widget_width / 2, 0),
								Size2i(widget_width, size.height)));
			grabber_area->draw(ci,
				Rect2i(Point2i((size.width - widget_width) / 2,
						   Math::round(size.height - areasize * ratio - grabber->get_height() / 2 +
									   grabber_shift)),
					Size2i(widget_width, Math::round(areasize * ratio + grabber->get_height() / 2 -
													 grabber_shift))));

			if (ticks > 1) {
				int grabber_offset = (grabber->get_height() / 2 - tick->get_height() / 2);
				for (int i = 0; i < ticks; i++) {
					if (!ticks_on_borders && (i == 0 || i + 1 == ticks)) {
						continue;
					}
					int ofs = (i * areasize / (ticks - 1)) + grabber_offset - grabber_shift;

					if (ticks_position == TICK_POSITION_BOTTOM_RIGHT ||
						ticks_position == TICK_POSITION_BOTH) {
						tick->draw(ci, Point2i(widget_width + (size.width - widget_width) / 2 +
												   tc_tick_offset,
										   ofs));
					}

					if (ticks_position == TICK_POSITION_TOP_LEFT ||
						ticks_position == TICK_POSITION_BOTH) {
						Point2i pos = Point2i((size.width - widget_width) / 2 - tick->get_width() -
												  tc_tick_offset,
							ofs);
						tick->draw_rect(
							ci, Rect2i(pos, Size2i(-tick->get_width(), tick->get_height())));
					}

					if (ticks_position == TICK_POSITION_CENTER) {
						tick->draw(ci,
							Point2i((size.width - tick->get_width()) / 2 + tc_tick_offset,
								ofs));
					}
				}
			}
			grabber->draw(
				ci, Point2i(size.width / 2 - grabber->get_width() / 2 + tc_grabber_offset,
						size.height - ratio * areasize - grabber->get_height() + grabber_shift));
		}
		else {
			int widget_height = style->get_minimum_size().height;
			double areasize =
				size.width - (tc_center_grabber ? 0 : grabber->get_size().width);
			int grabber_shift = tc_center_grabber ? -grabber->get_width() / 2 : 0;
			bool rtl = is_layout_rtl();

			style->draw(ci, Rect2i(Point2i(0, (size.height - widget_height) / 2),
								Size2i(size.width, widget_height)));
			int p = areasize * (rtl ? 1 - ratio : ratio) + grabber->get_width() / 2 + grabber_shift;
			if (rtl) {
				grabber_area->draw(ci, Rect2i(Point2i(p, (size.height - widget_height) / 2),
										   Size2i(size.width - p, widget_height)));
			}
			else {
				grabber_area->draw(ci, Rect2i(Point2i(0, (size.height - widget_height) / 2),
										   Size2i(p, widget_height)));
			}

			if (ticks > 1) {
				int grabber_offset = (grabber->get_width() / 2 - tick->get_width() / 2);
				for (int i = 0; i < ticks; i++) {
					if ((!ticks_on_borders) && ((i == 0) || ((i + 1) == ticks))) {
						continue;
					}
					int ofs = (i * areasize / (ticks - 1)) + grabber_offset + grabber_shift;

					if (ticks_position == TICK_POSITION_BOTTOM_RIGHT ||
						ticks_position == TICK_POSITION_BOTH) {
						tick->draw(
							ci, Point2i(ofs, widget_height + (size.height - widget_height) / 2 +
												 tc_tick_offset));
					}

					if (ticks_position == TICK_POSITION_TOP_LEFT ||
						ticks_position == TICK_POSITION_BOTH) {
						Point2i pos =
							Point2i(ofs, (size.height - widget_height) / 2 - tick->get_height() -
											 tc_tick_offset);
						tick->draw_rect(
							ci, Rect2i(pos, Size2i(tick->get_width(), -tick->get_height())));
					}

					if (ticks_position == TICK_POSITION_CENTER) {
						tick->draw(ci, Point2i(ofs, (size.height - tick->get_height()) / 2 +
														tc_tick_offset));
					}
				}
			}
			grabber->draw(
				ci, Point2i((rtl ? 1 - ratio : ratio) * areasize + grabber_shift,
						size.height / 2 - grabber->get_height() / 2 + tc_grabber_offset));
		}
	} break;
	}
}

void Slider::set_custom_step(double p_custom_step) { custom_step = p_custom_step; }

double Slider::get_custom_step() const { return custom_step; }

int Slider::get_ticks() const { return ticks; }

bool Slider::get_ticks_on_borders() const { return ticks_on_borders; }

Slider::TickPosition Slider::get_ticks_position() const { return ticks_position; }

bool Slider::is_editable() const { return editable; }

void Slider::set_scrollable(bool p_scrollable) { scrollable = p_scrollable; }

bool Slider::is_scrollable() const { return scrollable; }

Slider::Slider(Orientation p_orientation)
{
	orientation = p_orientation;
	if (orientation == HORIZONTAL) {
		set_v_size_flags(0);
	}
	else {
		set_h_size_flags(0);
	}
	set_focus_mode(FOCUS_ALL);
}

// ---------------------------------------------------------------------------
// SpinBox
// ---------------------------------------------------------------------------

Size2 SpinBox::get_minimum_size() const
{
	Size2 ms = line_edit->get_bound_minimum_size();
	ms.width += sizing_cache_buttons_block_width;
	return ms;
}

LineEdit* SpinBox::get_line_edit() { return line_edit; }

void SpinBox::_line_edit_input(const InputEvent& p_event) {}

void SpinBox::_release_mouse_from_drag_mode() {}

void SpinBox::_arrow_clicked(bool p_up)
{
	double arrow_step = get_custom_arrow_step() != 0.0 ? get_custom_arrow_step() : get_step();
	if (custom_arrow_round) {
		// Arrow button is being pressed, snap the value to next `arrow_step`.
		// `arrow_step` should be a multiple of `step`, otherwise it may not be able to
		// increase/decrease the value.
		arrow_step = Math::snapped(arrow_step, get_step());
		double new_value = num_range_calc_value(range, get_value(), arrow_step);
		if ((p_up && new_value <= get_value()) || (!p_up && new_value >= get_value())) {
			new_value = num_range_calc_value(range, get_value() + (p_up ? arrow_step : -arrow_step), arrow_step);
		}
		set_value(new_value);
	}
	else {
		set_value(get_value() + (p_up ? arrow_step : -arrow_step));
	}
}

void SpinBox::_line_edit_editing_toggled(bool p_toggled_on)
{
	if (p_toggled_on) {
		int col = line_edit->get_caret_column();
		_update_text();
		line_edit->set_caret_column(col);

		// LineEdit text might change and it clears any selection. Have to re-select here.
		if (line_edit->is_select_all_on_focus() &&
			!Input::is_mouse_button_pressed(MouseButton::LEFT)) {
			line_edit->select_all();
		}
	}
	else {
		accepted = true;

		if (Input::is_action_pressed("ui_cancel") ||
			line_edit->get_text().is_empty()) {
			_update_text(); // Revert text if editing was canceled.
		}
		else {
			line_edit->set_text(line_edit->get_text().trim_suffix(".").trim_suffix(","));
			_update_text(
				true); // Update text in case value was changed this frame (e.g. on `focus_exited`).
			_text_submitted(line_edit->get_text());
		}
	}
}

inline void SpinBox::_compute_sizes()
{
	int buttons_block_wanted_width =
		tc_buttons_width + tc_field_and_buttons_separation;
	int buttons_block_icon_enforced_width =
		_get_widest_button_icon_width() + tc_field_and_buttons_separation;

#ifndef DISABLE_DEPRECATED
	const bool min_width_from_icons =
		tc_set_min_buttons_width_from_icons || (tc_buttons_width < 0);
#else
	const bool min_width_from_icons = tc_buttons_width < 0;
#endif
	int w = min_width_from_icons != 0
				? MAX(buttons_block_icon_enforced_width, buttons_block_wanted_width)
				: buttons_block_wanted_width;

	if (w != sizing_cache_buttons_block_width) {
		line_edit->set_offset(SIDE_LEFT, 0);
		line_edit->set_offset(SIDE_RIGHT, -w);
		sizing_cache_buttons_block_width = w;
	}

	Size2i size = get_size();

	sizing_cache_buttons_width = w - tc_field_and_buttons_separation;
	sizing_cache_buttons_vertical_separation =
		CLAMP(tc_buttons_vertical_separation, 0, size.height);
	sizing_cache_buttons_left = is_layout_rtl() ? 0 : size.width - sizing_cache_buttons_width;
	sizing_cache_button_up_height = (size.height - sizing_cache_buttons_vertical_separation) / 2;
	sizing_cache_button_down_height =
		size.height - sizing_cache_button_up_height - sizing_cache_buttons_vertical_separation;
	sizing_cache_second_button_top = size.height - sizing_cache_button_down_height;

	sizing_cache_buttons_separator_top = sizing_cache_button_up_height;
	sizing_cache_field_and_buttons_separator_left =
		is_layout_rtl() ? sizing_cache_buttons_width
						: size.width - sizing_cache_buttons_block_width;
	sizing_cache_field_and_buttons_separator_width = tc_field_and_buttons_separation;
}

inline int SpinBox::_get_widest_button_icon_width()
{
	int max = 0;
#ifndef DISABLE_DEPRECATED
	max = MAX(max, tc_updown_icon->get_width());
#endif
	max = MAX(max, tc_up_icon->get_width());
	max = MAX(max, tc_up_hover_icon->get_width());
	max = MAX(max, tc_up_pressed_icon->get_width());
	max = MAX(max, tc_up_disabled_icon->get_width());
	max = MAX(max, tc_down_icon->get_width());
	max = MAX(max, tc_down_hover_icon->get_width());
	max = MAX(max, tc_down_pressed_icon->get_width());
	max = MAX(max, tc_down_disabled_icon->get_width());
	return max;
}

void SpinBox::set_horizontal_alignment(HorizontalAlignment p_alignment)
{
	line_edit->set_horizontal_alignment(p_alignment);
}

HorizontalAlignment SpinBox::get_horizontal_alignment() const
{
	return line_edit->get_horizontal_alignment();
}

void SpinBox::set_suffix(const String& p_suffix)
{
	if (suffix == p_suffix) {
		return;
	}

	suffix = p_suffix;
	_update_text();
}

String SpinBox::get_suffix() const { return suffix; }

void SpinBox::set_prefix(const String& p_prefix)
{
	if (prefix == p_prefix) {
		return;
	}

	prefix = p_prefix;
	_update_text();
}

String SpinBox::get_prefix() const { return prefix; }

bool SpinBox::get_update_on_text_changed() const { return update_on_text_changed; }

void SpinBox::set_select_all_on_focus(bool p_enabled)
{
	line_edit->set_select_all_on_focus(p_enabled);
}

bool SpinBox::is_select_all_on_focus() const { return line_edit->is_select_all_on_focus(); }

bool SpinBox::is_editable() const { return line_edit->is_editable(); }

void SpinBox::apply() { _text_submitted(line_edit->get_text()); }

void SpinBox::set_custom_arrow_step(double p_custom_arrow_step)
{
	custom_arrow_step = p_custom_arrow_step;
}

double SpinBox::get_custom_arrow_step() const { return custom_arrow_step; }

void SpinBox::set_custom_arrow_round(bool p_round) { custom_arrow_round = p_round; }

bool SpinBox::is_custom_arrow_rounding() const { return custom_arrow_round; }

void SpinBox::_value_changed(double p_value)
{
	_update_buttons_state_for_current_value();
}

void SpinBox::_update_text(bool p_only_update_if_value_changed) {}

void SpinBox::_text_submitted(String const&) {}

void SpinBox::set_editable(bool) {}

void SpinBox::_update_buttons_state_for_current_value() {}

// ---------------------------------------------------------------------------
// ScrollBar
// ---------------------------------------------------------------------------

bool ScrollBar::focus_by_default = false;

void ScrollBar::set_can_focus_by_default(bool p_can_focus) { focus_by_default = p_can_focus; }

double ScrollBar::get_grabber_min_size() const
{
	Ref<StyleBox> grabber = tc_grabber_style;
	Size2 gminsize = grabber->get_minimum_size();
	return (orientation == VERTICAL) ? gminsize.height : gminsize.width;
}

double ScrollBar::get_grabber_size() const
{
	float range = get_max() - get_min();
	if (range <= 0) {
		return 0;
	}

	float page = (get_page() > 0) ? get_page() : 0;
	double area_size = get_area_size();
	double grabber_size = page / range * area_size;
	return grabber_size + get_grabber_min_size();
}

double ScrollBar::get_area_size() const
{
	switch (orientation) {
	case VERTICAL: {
		double area = get_size().height;
		area -= tc_scroll_style->get_minimum_size().height;
		area -= tc_increment_icon->get_height();
		area -= tc_decrement_icon->get_height();
		area -= get_grabber_min_size();
		return area;
	} break;
	case HORIZONTAL: {
		double area = get_size().width;
		area -= tc_scroll_style->get_minimum_size().width;
		area -= tc_increment_icon->get_width();
		area -= tc_decrement_icon->get_width();
		area -= get_grabber_min_size();
		return area;
	} break;
	default: {
		return 0.0;
	}
	}
}

double ScrollBar::get_grabber_offset() const { return get_area_size() * get_as_ratio(); }

Size2 ScrollBar::get_minimum_size() const
{
	Ref<Texture2D> incr = tc_increment_icon;
	Ref<Texture2D> decr = tc_decrement_icon;
	Ref<StyleBox> bg = tc_scroll_style;
	Size2 minsize;

	if (orientation == VERTICAL) {
		int padding_left = MAX(tc_padding_left, 0);
		int padding_right = MAX(tc_padding_right, 0);
		minsize.width = MAX(incr->get_size().width, bg->get_minimum_size().width);
		minsize.width += padding_left + padding_right;
		minsize.height += incr->get_size().height;
		minsize.height += decr->get_size().height;
		minsize.height += bg->get_minimum_size().height;
		minsize.height += get_grabber_min_size();
	}

	if (orientation == HORIZONTAL) {
		int padding_top = MAX(tc_padding_top, 0);
		int padding_bottom = MAX(tc_padding_bottom, 0);
		minsize.height = MAX(incr->get_size().height, bg->get_minimum_size().height);
		minsize.height += padding_top + padding_bottom;
		minsize.width += incr->get_size().width;
		minsize.width += decr->get_size().width;
		minsize.width += bg->get_minimum_size().width;
		minsize.width += get_grabber_min_size();
	}

	return minsize;
}

void ScrollBar::scroll(double p_amount) { scroll_to(get_value() + p_amount); }

void ScrollBar::scroll_to(double p_position) {}

void ScrollBar::set_custom_step(float p_custom_step) { custom_step = p_custom_step; }

float ScrollBar::get_custom_step() const { return custom_step; }

void ScrollBar::_drag_node_input(const InputEvent& p_input)
{
	if (!drag_node_enabled) {
		return;
	}

	if (p_input.type == InputEventType::MOUSE_BUTTON) {
		if (p_input.mouse_button.button_index != MouseButton::LEFT) {
			return;
		}

		if (p_input.is_pressed()) {
			drag_node_speed = Vector2();
			drag_node_accum = Vector2();
			last_drag_node_accum = Vector2();
			drag_node_from = Vector2(orientation == HORIZONTAL ? get_value() : 0,
				orientation == VERTICAL ? get_value() : 0);
			drag_node_touching = DisplayServer::is_touchscreen_available();
			drag_node_touching_deaccel = false;
			time_since_motion = 0;

			if (drag_node_touching) {
				set_process_internal(true);
				time_since_motion = 0;
			}
		}
		else if (drag_node_touching) {
			if (drag_node_speed == Vector2()) {
				drag_node_touching_deaccel = false;
				drag_node_touching = false;
				set_process_internal(false);
			}
			else {
				drag_node_touching_deaccel = true;
			}
		}
	}

	if (p_input.type == InputEventType::MOUSE_MOTION) {
		if (drag_node_touching && !drag_node_touching_deaccel) {
			Vector2 motion = p_input.mouse_motion.relative;

			drag_node_accum -= motion;
			Vector2 diff = drag_node_from + drag_node_accum;

			if (orientation == HORIZONTAL) {
				scroll_to(diff.x);
			}

			if (orientation == VERTICAL) {
				scroll_to(diff.y);
			}

			time_since_motion = 0;
		}
	}
}

NodePath ScrollBar::get_drag_node() const { return drag_node_path; }

void ScrollBar::set_drag_node_enabled(bool p_enable) { drag_node_enabled = p_enable; }

void ScrollBar::set_smooth_scroll_enabled(bool p_enable) { smooth_scroll_enabled = p_enable; }

bool ScrollBar::is_smooth_scroll_enabled() const { return smooth_scroll_enabled; }

ScrollBar::ScrollBar(Orientation p_orientation)
{
	orientation = p_orientation;
	if (orientation == HORIZONTAL) {
		set_v_size_flags(0);
	}
	else {
		set_h_size_flags(0);
	}

	if (focus_by_default) {
		set_focus_mode(FOCUS_ALL);
	}
	else {
		set_focus_mode(FOCUS_ACCESSIBILITY);
	}
	set_step(0);
}

ScrollBar::~ScrollBar() {}

#include "servers/display/display_server.hh"
#include "servers/display/display_server.hh"
#include "servers/display/display_server.hh"
#include "servers/display/display_server.hh"
#include "servers/display/display_server.hh"
#include <cfloat>
#include "servers/display/display_server.hh"
#include "servers/display/display_server.hh"
#include "servers/display/display_server.hh"

// ---------------------------------------------------------------------------
// ScrollContainer
// ---------------------------------------------------------------------------

Size2 ScrollContainer::get_minimum_size() const { return _get_minimum_size(false); }

Size2 ScrollContainer::get_desired_size() const { return _get_minimum_size(true); }

Size2 ScrollContainer::get_inner_combined_maximum_size() const
{
	Size2 ms = Control::get_inner_combined_maximum_size();

	if (tc_panel_style.is_valid()) {
		ms -= tc_panel_style->get_minimum_size();
	}

	if (h_scroll && (_is_h_scroll_visible() || horizontal_scroll_mode == SCROLL_MODE_RESERVE)) {
		ms.y -= h_scroll->get_minimum_size().y + tc_scrollbar_v_separation;
	}
	if (v_scroll && (_is_v_scroll_visible() || vertical_scroll_mode == SCROLL_MODE_RESERVE)) {
		ms.x -= v_scroll->get_minimum_size().x + tc_scrollbar_h_separation;
	}

	return ms;
}

bool ScrollContainer::_is_h_scroll_visible() const
{
	// Scrolls may have been moved out for reasons.
	return h_scroll && h_scroll->is_visible() && h_scroll->get_parent() == this;
}

bool ScrollContainer::_is_v_scroll_visible() const
{
	return v_scroll && v_scroll->is_visible() && v_scroll->get_parent() == this;
}

Rect2 ScrollContainer::_get_margins() const
{
	float right_margin = tc_panel_style->get_margin(SIDE_RIGHT);
	float left_margin = tc_panel_style->get_margin(SIDE_LEFT);
	float top_margin = tc_panel_style->get_margin(SIDE_TOP);
	float bottom_margin = tc_panel_style->get_margin(SIDE_BOTTOM);
	if (draw_focus_border) {
		// Only update margins if the focus style's margins don't fit into the panel style's
		// margins.
		float focus_margin = tc_focus_style->get_margin(SIDE_RIGHT);
		if (focus_margin > right_margin) {
			right_margin = focus_margin;
		}
		focus_margin = tc_focus_style->get_margin(SIDE_LEFT);
		if (focus_margin > left_margin) {
			left_margin = focus_margin;
		}
		focus_margin = tc_focus_style->get_margin(SIDE_TOP);
		if (focus_margin > top_margin) {
			top_margin = focus_margin;
		}
		focus_margin = tc_focus_style->get_margin(SIDE_BOTTOM);
		if (focus_margin > bottom_margin) {
			bottom_margin = focus_margin;
		}
	}

	return Rect2(left_margin, top_margin, right_margin, bottom_margin);
}

Rect2 ScrollContainer::_get_local_visible_rect() const
{
	const float side_margin = v_scroll->is_visible() ? v_scroll->get_size().x : 0.0f;
	const float bottom_margin = h_scroll->is_visible() ? h_scroll->get_size().y : 0.0f;

	Point2 origin = Point2(is_layout_rtl() ? side_margin : 0.0f, 0.0f);
	Size2 size = Size2(get_size().x - side_margin, get_size().y - bottom_margin);

	return Rect2(origin, size);
}

void ScrollContainer::_update_scrollbar_position()
{
	if (!_updating_scrollbars) {
		return;
	}

	Rect2 margins = _get_margins();

	Size2 hmin = h_scroll->is_visible() ? h_scroll->get_bound_minimum_size() : Size2();
	Size2 vmin = v_scroll->is_visible() ? v_scroll->get_bound_minimum_size() : Size2();

	int lmar = is_layout_rtl() ? margins.size.x : margins.position.x;
	int rmar = is_layout_rtl() ? margins.position.x : margins.size.x;

	h_scroll->set_anchor_and_offset(SIDE_LEFT, ANCHOR_BEGIN, lmar);
	h_scroll->set_anchor_and_offset(SIDE_RIGHT, ANCHOR_END, -rmar - vmin.width);
	h_scroll->set_anchor_and_offset(SIDE_TOP, ANCHOR_END, -hmin.height - margins.size.y);
	h_scroll->set_anchor_and_offset(SIDE_BOTTOM, ANCHOR_END, -margins.size.y);

	v_scroll->set_anchor_and_offset(SIDE_LEFT, ANCHOR_END, -vmin.width - rmar);
	v_scroll->set_anchor_and_offset(SIDE_RIGHT, ANCHOR_END, -rmar);
	v_scroll->set_anchor_and_offset(SIDE_TOP, ANCHOR_BEGIN, margins.position.y);
	v_scroll->set_anchor_and_offset(SIDE_BOTTOM, ANCHOR_END, -hmin.height - margins.size.y);

	_updating_scrollbars = false;
}

void ScrollContainer::set_h_scroll(int p_pos)
{
	h_scroll->set_value(p_pos);
	_cancel_drag();
}

int ScrollContainer::get_h_scroll() const { return h_scroll->get_value(); }

void ScrollContainer::set_v_scroll(int p_pos)
{
	v_scroll->set_value(p_pos);
	_cancel_drag();
}

int ScrollContainer::get_v_scroll() const { return v_scroll->get_value(); }

void ScrollContainer::set_horizontal_custom_step(float p_custom_step)
{
	h_scroll->set_custom_step(p_custom_step);
}

float ScrollContainer::get_horizontal_custom_step() const { return h_scroll->get_custom_step(); }

void ScrollContainer::set_vertical_custom_step(float p_custom_step)
{
	v_scroll->set_custom_step(p_custom_step);
}

float ScrollContainer::get_vertical_custom_step() const { return v_scroll->get_custom_step(); }

ScrollContainer::ScrollMode ScrollContainer::get_horizontal_scroll_mode() const
{
	return horizontal_scroll_mode;
}

ScrollContainer::ScrollMode ScrollContainer::get_vertical_scroll_mode() const
{
	return vertical_scroll_mode;
}

void ScrollContainer::set_scroll_horizontal_by_default(bool p_enable)
{
	scroll_horizontal_by_default = p_enable;
}

bool ScrollContainer::is_scroll_horizontal_by_default() const
{
	return scroll_horizontal_by_default;
}

int ScrollContainer::get_deadzone() const { return deadzone; }

void ScrollContainer::set_deadzone(int p_deadzone) { deadzone = p_deadzone; }

ScrollContainer::ScrollHintMode ScrollContainer::get_scroll_hint_mode() const
{
	return scroll_hint_mode;
}

void ScrollContainer::set_tile_scroll_hint(bool p_enable)
{
	if (tile_scroll_hint == p_enable) {
		return;
	}

	scroll_hint_top_left->set_stretch_mode(
		p_enable ? TextureRect::STRETCH_TILE : TextureRect::STRETCH_SCALE);
	scroll_hint_bottom_right->set_stretch_mode(
		p_enable ? TextureRect::STRETCH_TILE : TextureRect::STRETCH_SCALE);

	tile_scroll_hint = p_enable;
}

bool ScrollContainer::is_scroll_hint_tiled() { return tile_scroll_hint; }

bool ScrollContainer::is_following_focus() const { return follow_focus; }

void ScrollContainer::set_follow_focus(bool p_follow) { follow_focus = p_follow; }

void ScrollContainer::set_scroll_on_drag_hover(bool p_scroll) { scroll_on_drag_hover = p_scroll; }

ScrollBar* ScrollContainer::get_h_scroll_bar() { return h_scroll; }

ScrollBar* ScrollContainer::get_v_scroll_bar() { return v_scroll; }

PackedStringArray ScrollContainer::get_configuration_warnings() const { return PackedStringArray(); }

void ScrollContainer::set_draw_focus_border(bool p_draw)
{
	if (draw_focus_border == p_draw) {
		return;
	}
	draw_focus_border = p_draw;
	if (is_ready()) {
		_reposition_children();
	}
}

bool ScrollContainer::get_draw_focus_border() { return draw_focus_border; }

bool ScrollContainer::child_has_focus()
{
	const Control* focus_owner = get_viewport() ? get_viewport()->gui_get_focus_owner() : nullptr;
	return focus_owner && focus_owner->has_focus(true) && is_ancestor_of(focus_owner);
}

Size2 ScrollContainer::_get_minimum_size(bool) const { return Size2(); }

void ScrollContainer::_cancel_drag() {}

void ScrollContainer::_reposition_children() {}

void ScrollContainer::ensure_control_visible(Control*) {}

// ---------------------------------------------------------------------------
// SplitContainerDragger & SplitContainer
// ---------------------------------------------------------------------------

String SplitContainerDragger::_get_accessibility_name() const { return RTR("Drag to resize"); }

SplitContainerDragger::SplitContainerDragger() { set_focus_mode(FOCUS_ACCESSIBILITY); }

void SplitContainerDragger::update_touch_dragger() {}

void SplitContainerDragger::stop_dragging() {}

void SplitContainerDragger::set_touch_dragger_enabled(bool) {}

Control::CursorShape SplitContainerDragger::get_cursor_shape(const Vector2& p_pos) const
{
	return Control::CURSOR_ARROW;
}

Ref<Texture2D> SplitContainer::_get_grabber_icon() const
{
	if (vertical) {
		return tc_grabber_icon_v.is_valid() ? tc_grabber_icon_v
													 : tc_grabber_icon;
	}
	else {
		return tc_grabber_icon_h.is_valid() ? tc_grabber_icon_h
													 : tc_grabber_icon;
	}
}

Ref<Texture2D> SplitContainer::_get_touch_dragger_icon() const
{
	if (vertical) {
		return tc_touch_dragger_icon_v.is_valid() ? tc_touch_dragger_icon_v
														   : tc_touch_dragger_icon;
	}
	else {
		return tc_touch_dragger_icon_h.is_valid() ? tc_touch_dragger_icon_h
														   : tc_touch_dragger_icon;
	}
}

int SplitContainer::_get_separation() const
{
	if (dragger_visibility == DRAGGER_HIDDEN_COLLAPSED) {
		return 0;
	}

	if (touch_dragger_enabled) {
		return tc_separation;
	}
	// DRAGGER_VISIBLE or DRAGGER_HIDDEN.
	Ref<Texture2D> g = _get_grabber_icon();
	return MAX(tc_separation, vertical ? g->get_height() : g->get_width());
}

Point2i SplitContainer::_get_valid_range(int p_dragger_index) const
{
	ERR_FAIL_INDEX_V(p_dragger_index, (int)dragger_positions.size(), Point2i());
	const int axis = vertical ? 1 : 0;
	const int sep = _get_separation();

	// Sum the minimum sizes on the left and right sides of the dragger.
	Point2i position_range = Point2i(0, (int)get_size()[axis]);
	position_range.x += sep * p_dragger_index;
	position_range.y -= sep * ((int)dragger_positions.size() - p_dragger_index);

	int max_left = sep * p_dragger_index;
	int max_right = sep * ((int)dragger_positions.size() - p_dragger_index);
	bool has_left_max = true;
	bool has_right_max = true;

	for (int i = 0; i < (int)valid_children.size(); i++) {
		Control* child = valid_children[i];
		ERR_FAIL_NULL_V(child, Point2i());
		int max_size = (int)child->get_combined_maximum_size()[axis];
		if (i <= p_dragger_index) {
			position_range.x += (int)child->get_bound_minimum_size()[axis];
			if (has_left_max) {
				if (max_size >= 0) {
					max_left += max_size;
				}
				else {
					has_left_max = false;
				}
			}
		}
		else if (i > p_dragger_index) {
			position_range.y -= (int)child->get_bound_minimum_size()[axis];
			if (has_right_max) {
				if (max_size >= 0) {
					max_right += max_size;
				}
				else {
					has_right_max = false;
				}
			}
		}
	}

	if (has_left_max) {
		position_range.y = MIN(position_range.y, max_left);
	}
	if (has_right_max) {
		position_range.x = MAX(position_range.x, (int)get_size()[axis] - max_right);
	}

	return position_range;
}

PackedInt32Array SplitContainer::_get_desired_sizes() const
{
	ERR_FAIL_COND_V((int)default_dragger_positions.size() != split_offsets.size() ||
						(int)valid_children.size() - 1 != split_offsets.size(),
		PackedInt32Array());
	PackedInt32Array desired_sizes;
	desired_sizes.resize_uninitialized((int)valid_children.size());

	const int sep = _get_separation();
	const int axis = vertical ? 1 : 0;

	int desired_start_pos = 0;
	for (int i = 0; i < (int)valid_children.size() - 1; i++) {
		const int desired_end_pos = default_dragger_positions[i] + split_offsets[i];
		desired_sizes.write[i] = desired_end_pos - desired_start_pos;
		desired_start_pos = desired_end_pos + sep;
	}
	desired_sizes.write[(int)valid_children.size() - 1] = (int)get_size()[axis] - desired_start_pos;

	return desired_sizes;
}

void SplitContainer::_update_dragger_positions(int p_clamp_index)
{
	if (p_clamp_index != -1) {
		ERR_FAIL_INDEX(p_clamp_index, (int)dragger_positions.size());
	}

	const int sep = _get_separation();
	const int axis = vertical ? 1 : 0;
	const int size = (int)get_size()[axis];

	dragger_positions.resize(default_dragger_positions.size());

	if (split_offsets.size() < (int)default_dragger_positions.size() || split_offsets.is_empty()) {
		split_offsets.resize_initialized(MAX(1, (int)default_dragger_positions.size()));
	}

	if (collapsed) {
		for (int i = 0; i < (int)dragger_positions.size(); i++) {
			dragger_positions[i] = default_dragger_positions[i];
			const Point2i valid_range = _get_valid_range(i);
			dragger_positions[i] = CLAMP(dragger_positions[i], valid_range.x, valid_range.y);
			if (p_clamp_index != -1) {
				split_offsets.write[i] = dragger_positions[i] - default_dragger_positions[i];
			}
			if (!vertical && is_layout_rtl()) {
				dragger_positions[i] = size - dragger_positions[i] - sep;
			}
		}
		return;
	}

	// Use split_offsets to find the desired dragger positions.
	for (int i = 0; i < (int)dragger_positions.size(); i++) {
		// Clamp the desired position to acceptable values.
		const Point2i valid_range = _get_valid_range(i);
		dragger_positions[i] =
			CLAMP(default_dragger_positions[i] + split_offsets[i], valid_range.x, valid_range.y);
	}

	// Prevent overlaps.
	if (p_clamp_index == -1) {
		// Check each dragger with the one to the right of it.
		for (int i = 0; i < (int)dragger_positions.size() - 1; i++) {
			const int check_min_size = (int)valid_children[i + 1]->get_bound_minimum_size()[axis];
			const int push_pos = dragger_positions[i] + sep + check_min_size;
			if (dragger_positions[i + 1] < push_pos) {
				dragger_positions[i + 1] = push_pos;
				const Point2i valid_range = _get_valid_range(i);
				dragger_positions[i] = CLAMP(dragger_positions[i], valid_range.x, valid_range.y);
			}
		}
	}
	else {
		// Prioritize the active dragger.
		const int dragging_position = dragger_positions[p_clamp_index];

		// Propagate constraints to the left.
		for (int i = p_clamp_index - 1; i >= 0; i--) {
			const int right_dragger_position =
				i == p_clamp_index - 1 ? dragging_position : dragger_positions[i + 1];
			const int min_size = (int)valid_children[i + 1]->get_bound_minimum_size()[axis];
			const int max_position = right_dragger_position - sep - min_size;
			if (dragger_positions[i] > max_position) {
				dragger_positions[i] = max_position;
			}

			const int max_size = (int)valid_children[i + 1]->get_combined_maximum_size()[axis];
			if (max_size >= 0) {
				const int min_position = right_dragger_position - sep - max_size;
				if (dragger_positions[i] < min_position) {
					dragger_positions[i] = min_position;
				}
			}
		}

		// Propagate constraints to the right.
		for (int i = p_clamp_index + 1; i < (int)dragger_positions.size(); i++) {
			const int left_dragger_position =
				i == p_clamp_index + 1 ? dragging_position : dragger_positions[i - 1];
			const int min_size = (int)valid_children[i]->get_bound_minimum_size()[axis];
			const int min_position = left_dragger_position + sep + min_size;
			if (dragger_positions[i] < min_position) {
				dragger_positions[i] = min_position;
			}

			const int max_size = (int)valid_children[i]->get_combined_maximum_size()[axis];
			if (max_size >= 0) {
				const int max_position = left_dragger_position + sep + max_size;
				if (dragger_positions[i] > max_position) {
					dragger_positions[i] = max_position;
				}
			}
		}
	}

	// Clamp the split_offset if requested.
	if (p_clamp_index != -1) {
		for (int i = 0; i < (int)dragger_positions.size(); i++) {
			split_offsets.write[i] = dragger_positions[i] - default_dragger_positions[i];
		}
	}

	// Invert if rtl.
	if (!vertical && is_layout_rtl()) {
		for (int i = 0; i < (int)dragger_positions.size(); i++) {
			dragger_positions[i] = size - dragger_positions[i] - sep;
		}
	}
}

void SplitContainer::add_child_notify(Node* p_child) {}

Size2 SplitContainer::_get_minimum_size(bool p_use_desired_sizes) const
{
	const int sep = _get_separation();
	const int axis = vertical ? 1 : 0;
	const int other_axis = vertical ? 0 : 1;

	Size2i minimum;

	if (valid_children.size() >= 2u) {
		minimum[axis] += sep * ((int)valid_children.size() - 1);
	}

	for (const Control* child : valid_children) {
		const Size2 min_size =
			p_use_desired_sizes ? child->get_bound_desired_size() : child->get_bound_minimum_size();
		minimum[axis] += (int)min_size[axis];
		minimum[other_axis] = (int)MAX(minimum[other_axis], min_size[other_axis]);
	}

	return minimum;
}

Size2 SplitContainer::get_minimum_size() const { return _get_minimum_size(false); }

Size2 SplitContainer::get_desired_size() const { return _get_minimum_size(true); }

void SplitContainer::_on_child_visibility_changed(Control* p_control)
{
	if (p_control->is_visible()) {
		_add_valid_child(p_control);
	}
	else {
		_remove_valid_child(p_control);
	}
}

int SplitContainer::get_split_offset(int p_index) const
{
	ERR_FAIL_INDEX_V(p_index, split_offsets.size(), 0);
	return split_offsets[p_index];
}

PackedInt32Array SplitContainer::get_split_offsets() const { return split_offsets; }

SplitContainer::DraggerVisibility SplitContainer::get_dragger_visibility() const
{
	return dragger_visibility;
}

bool SplitContainer::is_collapsed() const { return collapsed; }

bool SplitContainer::is_vertical() const { return vertical; }

void SplitContainer::set_dragging_enabled(bool p_enabled)
{
	if (dragging_enabled == p_enabled) {
		return;
	}
	dragging_enabled = p_enabled;
	if (!dragging_enabled) {
		for (SplitContainerDragger* dragger : dragging_area_controls) {
			dragger->stop_dragging();
		}
	}
	if (touch_dragger_enabled) {
		for (SplitContainerDragger* dragger : dragging_area_controls) {
			dragger->update_touch_dragger();
		}
	}
	if (get_viewport()) {
		get_viewport()->update_mouse_cursor_state();
	}
	_resort();
}

bool SplitContainer::is_dragging_enabled() const { return dragging_enabled; }

Vector<int> SplitContainer::get_allowed_size_flags_horizontal() const
{
	Vector<int> flags;
	flags.append(SIZE_FILL);
	if (!vertical) {
		flags.append(SIZE_EXPAND);
	}
	flags.append(SIZE_SHRINK_BEGIN);
	flags.append(SIZE_SHRINK_CENTER);
	flags.append(SIZE_SHRINK_END);
	return flags;
}

Vector<int> SplitContainer::get_allowed_size_flags_vertical() const
{
	Vector<int> flags;
	flags.append(SIZE_FILL);
	if (vertical) {
		flags.append(SIZE_EXPAND);
	}
	flags.append(SIZE_SHRINK_BEGIN);
	flags.append(SIZE_SHRINK_CENTER);
	flags.append(SIZE_SHRINK_END);
	return flags;
}

int SplitContainer::get_drag_area_margin_begin() const { return drag_area_margin_begin; }

int SplitContainer::get_drag_area_margin_end() const { return drag_area_margin_end; }

int SplitContainer::get_drag_area_offset() const { return drag_area_offset; }

bool SplitContainer::is_show_drag_area_enabled() const { return show_drag_area; }

void SplitContainer::set_touch_dragger_enabled(bool p_enabled)
{
	if (touch_dragger_enabled == p_enabled) {
		return;
	}
	touch_dragger_enabled = p_enabled;
	for (SplitContainerDragger* dragger : dragging_area_controls) {
		dragger->set_touch_dragger_enabled(p_enabled);
	}
}

bool SplitContainer::is_touch_dragger_enabled() const { return touch_dragger_enabled; }

void SplitContainer::set_drag_nested_intersections(bool p_enabled)
{
	if (drag_nested_intersections == p_enabled) {
		return;
	}
	drag_nested_intersections = p_enabled;
	if (!is_inside_tree()) {
		return;
	}
	_update_nested_ancestors(!drag_nested_intersections);
	if (drag_nested_intersections) {
		_update_all_nested_descendents(this);
	}
	else {
		_remove_nested_descendent(nullptr);
	}
}

bool SplitContainer::is_dragging_nested_intersections() const { return drag_nested_intersections; }

SplitContainer::SplitContainer(bool p_vertical)
{
	vertical = p_vertical;
	split_offsets.push_back(0);

	SplitContainerDragger* dragger = memnew(SplitContainerDragger);
	dragging_area_controls.push_back(dragger);
	add_child(dragger, false, Node::INTERNAL_MODE_BACK);
}

void SplitContainer::set_split_offset(int p_offset, int p_index) {}

void SplitContainer::show_grabber_icon(int) {}

void SplitContainer::_update_nested_ancestors(bool) {}

void SplitContainer::_update_all_nested_descendents(Control*, Control*) {}

void SplitContainer::set_drag_area_margin_begin(int) {}

void SplitContainer::_resort() {}

void SplitContainer::_remove_valid_child(Control*) {}

void SplitContainer::_remove_nested_descendent(SplitContainer*) {}

void SplitContainer::clamp_split_offset(int) {}

void SplitContainer::_add_valid_child(Control*) {}

void SplitContainer::remove_child_notify(Node* p_child) {}

void SplitContainer::move_child_notify(Node* p_child) {}

#ifndef DISABLE_DEPRECATED

void SplitContainer::_clamp_split_offset_bind_compat_90411() { clamp_split_offset(0); }

void SplitContainer::_bind_compatibility_methods() {}

#endif // DISABLE_DEPRECATED

// ---------------------------------------------------------------------------
// TabBar
// ---------------------------------------------------------------------------

static inline Color _select_color(const Color& p_override_color, const Color& p_default_color)
{
	return p_override_color.a > 0 ? p_override_color : p_default_color;
}

Size2 TabBar::get_minimum_size() const
{
	Size2 ms;
	Size2 combined_max = get_combined_maximum_size();

	int buttons_size = get_tab_count() > 1 ? tc_decrement_icon->get_width() +
												 tc_increment_icon->get_width()
										   : 0;

	if (tabs.is_empty()) {
		return ms;
	}

	int y_margin = MAX(MAX(MAX(tc_tab_unselected_style->get_minimum_size().height,
							   tc_tab_hovered_style->get_minimum_size().height),
						   tc_tab_selected_style->get_minimum_size().height),
		tc_tab_disabled_style->get_minimum_size().height);
	int max_tab_width = 0;

	for (int i = 0; i < tabs.size(); i++) {
		if (tabs[i].hidden) {
			continue;
		}

		int ofs = ms.width;

		Ref<StyleBox> style;
		if (tabs[i].disabled) {
			style = tc_tab_disabled_style;
		}
		else if (current == i) {
			style = tc_tab_selected_style;
		}
		else if (hover == i) {
			style = tc_tab_hovered_style;
		}
		else {
			style = tc_tab_unselected_style;
		}
		ms.width += style->get_minimum_size().width;

		if (tabs[i].icon.is_valid()) {
			const Size2 icon_size = _get_tab_icon_size(i);
			ms.height = MAX(ms.height, icon_size.height + y_margin);
			ms.width += icon_size.width + tc_h_separation;
		}

		if (!tabs[i].text.is_empty()) {
			ms.width += tabs[i].size_text + tc_h_separation;
		}
		ms.height = MAX(ms.height, tabs[i].text_buf->get_size().y + y_margin);

		bool close_visible = cb_displaypolicy == CLOSE_BUTTON_SHOW_ALWAYS ||
							 (cb_displaypolicy == CLOSE_BUTTON_SHOW_ACTIVE_ONLY && i == current);

		if (tabs[i].right_button.is_valid()) {
			Ref<Texture2D> rb = tabs[i].right_button;

			if (close_visible) {
				ms.width += tc_button_hl_style->get_minimum_size().width + rb->get_width();
			}
			else {
				ms.width += tc_button_hl_style->get_margin(SIDE_LEFT) + rb->get_width() +
							tc_h_separation;
			}

			ms.height = MAX(ms.height, rb->get_height() + y_margin);
		}

		if (close_visible) {
			ms.width += tc_button_hl_style->get_margin(SIDE_LEFT) +
						tc_close_icon->get_width() + tc_h_separation;

			ms.height = MAX(ms.height, tc_close_icon->get_height() + y_margin);
		}

		if (ms.width - ofs > style->get_minimum_size().width) {
			ms.width -= tc_h_separation;
		}

		if (i < tabs.size() - 1) {
			ms.width += tc_tab_separation;
		}

		if (ms.width - ofs > max_tab_width) {
			max_tab_width = ms.width - ofs;
		}
	}

	if (clip_tabs) {
		ms.width = max_tab_width + buttons_size;
		if (combined_max.width >= 0) {
			ms.width = MIN(ms.width, int(combined_max.width));
		}
	}
	else if (combined_max.width >= 0) {
		ms.width = MIN(ms.width, int(combined_max.width));
	}

	return ms;
}

RID TabBar::get_tab_accessibility_element(int p_tab) const
{
	RID ae = get_accessibility_element();
	ERR_FAIL_COND_V(ae.is_null(), RID());

	const Tab& item = tabs[p_tab];
	if (item.accessibility_item_element.is_null()) {
		item.accessibility_item_element = AccessibilityServer::create_sub_element(
			ae, AccessibilityServerEnums::AccessibilityRole::ROLE_TAB);
		item.accessibility_item_dirty = true;
	}
	return item.accessibility_item_element;
}

RID TabBar::get_focused_accessibility_element() const
{
	if (current == -1) {
		return get_accessibility_element();
	}
	else {
		const Tab& item = tabs[current];
		return item.accessibility_item_element;
	}
}

void TabBar::_draw_tab_drop(RID p_canvas_item)
{
	Vector2 size = get_size();
	int x;
	bool rtl = is_layout_rtl();

	int closest_tab = get_closest_tab_idx_to_point(get_local_mouse_position());
	if (closest_tab != -1) {
		Rect2 tab_rect = get_tab_rect(closest_tab);
		x = tab_rect.position.x;

		// Only add the tab_separation if closest tab is not on the edge.
		bool not_leftmost_tab =
			-1 != (rtl ? get_next_available(closest_tab) : get_previous_available(closest_tab));
		bool not_rightmost_tab =
			-1 != (rtl ? get_previous_available(closest_tab) : get_next_available(closest_tab));

		// Calculate midpoint between tabs.
		if (get_local_mouse_position().x > tab_rect.get_center().x) {
			x += tab_rect.size.x;
			if (not_rightmost_tab) {
				x += Math::ceil(0.5f * tc_tab_separation);
			}
		}
		else if (not_leftmost_tab) {
			x -= Math::floor(0.5f * tc_tab_separation);
		}
	}
	else {
		if (rtl ^ (get_local_mouse_position().x < get_tab_rect(0).position.x)) {
			x = get_tab_rect(0).position.x;
			if (rtl) {
				x += get_tab_rect(0).size.width;
			}
		}
		else {
			Rect2 tab_rect = get_tab_rect(get_tab_count() - 1);

			x = tab_rect.position.x;
			if (!rtl) {
				x += tab_rect.size.width;
			}
		}
	}

	tc_drop_mark_icon->draw(p_canvas_item,
		Point2(x - tc_drop_mark_icon->get_width() / 2,
			(size.height - tc_drop_mark_icon->get_height()) / 2),
		tc_drop_mark_color);
}

void TabBar::_draw_tab(Ref<StyleBox>& p_tab_style, const Color& p_font_color,
	const Color& p_icon_color, int p_index, float p_x, bool p_focus)
{
	RID ci = get_canvas_item();
	bool rtl = is_layout_rtl();

	Rect2 sb_rect = Rect2(p_x, 0, tabs[p_index].size_cache, get_size().height);
	if (tab_style_v_flip) {
		draw_set_transform(
			Point2(0.0, p_tab_style->get_draw_rect(sb_rect).size.y), 0.0, Size2(1.0, -1.0));
	}
	p_tab_style->draw(ci, sb_rect);
	if (tab_style_v_flip) {
		draw_set_transform(Point2(), 0.0, Size2(1.0, 1.0));
	}
	if (p_focus) {
		Ref<StyleBox> focus_style = tc_tab_focus_style;
		focus_style->draw(ci, sb_rect);
	}

	p_x += rtl ? tabs[p_index].size_cache - p_tab_style->get_margin(SIDE_LEFT)
			   : p_tab_style->get_margin(SIDE_LEFT);

	Size2i sb_ms = p_tab_style->get_minimum_size();

	// Draw the icon.
	Ref<Texture2D> icon = tabs[p_index].icon;
	if (icon.is_valid()) {
		const Size2 icon_size = _get_tab_icon_size(p_index);
		const Point2 icon_pos = Point2i(rtl ? p_x - icon_size.width : p_x,
			p_tab_style->get_margin(SIDE_TOP) +
				((sb_rect.size.y - sb_ms.y) - icon_size.height) / 2);
		icon->draw_rect(ci, Rect2(icon_pos, icon_size), false, p_icon_color);

		p_x = rtl ? p_x - icon_size.width - tc_h_separation
				  : p_x + icon_size.width + tc_h_separation;
	}

	// Draw the text.
	if (!tabs[p_index].text.is_empty()) {
		Point2i text_pos = Point2i(rtl ? p_x - tabs[p_index].size_text : p_x,
			p_tab_style->get_margin(SIDE_TOP) +
				((sb_rect.size.y - sb_ms.y) - tabs[p_index].text_buf->get_size().y) / 2);

		if (tc_outline_size > 0 && tc_font_outline_color.a > 0) {
			tabs[p_index].text_buf->draw_outline(
				ci, text_pos, tc_outline_size, tc_font_outline_color);
		}
		tabs[p_index].text_buf->draw(ci, text_pos, p_font_color);

		p_x = rtl ? p_x - tabs[p_index].size_text - tc_h_separation
				  : p_x + tabs[p_index].size_text + tc_h_separation;
	}

	// Draw and calculate rect of the right button.
	if (tabs[p_index].right_button.is_valid()) {
		Ref<StyleBox> style = tc_button_hl_style;
		Ref<Texture2D> rb = tabs[p_index].right_button;

		Rect2 rb_rect;
		rb_rect.size = style->get_minimum_size() + rb->get_size();
		rb_rect.position.x = rtl ? p_x - rb_rect.size.width : p_x;
		rb_rect.position.y =
			p_tab_style->get_margin(SIDE_TOP) + ((sb_rect.size.y - sb_ms.y) - (rb_rect.size.y)) / 2;

		tabs.write[p_index].rb_rect = rb_rect;

		if (rb_hover == p_index) {
			if (rb_pressing) {
				tc_button_pressed_style->draw(ci, rb_rect);
			}
			else {
				style->draw(ci, rb_rect);
			}
		}

		rb->draw(ci, Point2i(rb_rect.position.x + style->get_margin(SIDE_LEFT),
						 rb_rect.position.y + style->get_margin(SIDE_TOP)));

		p_x = rtl ? rb_rect.position.x : rb_rect.position.x + rb_rect.size.width;
	}
	else {
		tabs.write[p_index].rb_rect = Rect2();
	}

	// Draw and calculate rect of the close button.
	if (cb_displaypolicy == CLOSE_BUTTON_SHOW_ALWAYS ||
		(cb_displaypolicy == CLOSE_BUTTON_SHOW_ACTIVE_ONLY && p_index == current)) {
		Ref<StyleBox> style = tc_button_hl_style;
		Ref<Texture2D> cb = tc_close_icon;

		Rect2 cb_rect;
		cb_rect.size = style->get_minimum_size() + cb->get_size();
		cb_rect.position.x = rtl ? p_x - cb_rect.size.width : p_x;
		cb_rect.position.y =
			p_tab_style->get_margin(SIDE_TOP) + ((sb_rect.size.y - sb_ms.y) - (cb_rect.size.y)) / 2;

		tabs.write[p_index].cb_rect = cb_rect;

		if (!tabs[p_index].disabled && cb_hover == p_index) {
			if (cb_pressing) {
				tc_button_pressed_style->draw(ci, cb_rect);
			}
			else {
				style->draw(ci, cb_rect);
			}
		}

		cb->draw(ci, Point2i(cb_rect.position.x + style->get_margin(SIDE_LEFT),
						 cb_rect.position.y + style->get_margin(SIDE_TOP)));
	}
	else {
		tabs.write[p_index].cb_rect = Rect2();
	}
}

int TabBar::get_tab_count() const { return tabs.size(); }

int TabBar::get_current_tab() const { return current; }

int TabBar::get_previous_tab() const { return previous; }

int TabBar::get_hovered_tab() const { return hover; }

int TabBar::get_previous_available(int p_idx) const
{
	ERR_FAIL_COND_V(p_idx < -1 || p_idx > get_tab_count(), -1);
	const int idx = p_idx == -1 ? get_current_tab() : p_idx;
	const int offset_end = idx + 1;
	for (int i = 1; i < offset_end; i++) {
		int target_tab = idx - i;
		if (target_tab < 0) {
			target_tab += get_tab_count();
		}
		if (!is_tab_disabled(target_tab) && !is_tab_hidden(target_tab)) {
			return target_tab;
		}
	}
	return -1;
}

int TabBar::get_next_available(int p_idx) const
{
	ERR_FAIL_COND_V(p_idx < -1 || p_idx > get_tab_count(), -1);
	const int idx = p_idx == -1 ? get_current_tab() : p_idx;
	const int offset_end = get_tab_count() - idx;
	for (int i = 1; i < offset_end; i++) {
		int target_tab = (idx + i) % get_tab_count();
		if (!is_tab_disabled(target_tab) && !is_tab_hidden(target_tab)) {
			return target_tab;
		}
	}
	return -1;
}

bool TabBar::select_previous_available()
{
	const int previous_available = get_previous_available();
	if (previous_available != -1) {
		set_current_tab(previous_available);
	}
	return previous_available != -1;
}

bool TabBar::select_next_available()
{
	const int next_available = get_next_available();
	if (next_available != -1) {
		set_current_tab(next_available);
	}
	return next_available != -1;
}

int TabBar::get_tab_offset() const { return offset; }

bool TabBar::get_offset_buttons_visible() const { return buttons_visible; }

String TabBar::get_tab_title(int p_tab) const
{
	ERR_FAIL_INDEX_V(p_tab, tabs.size(), "");
	return tabs[p_tab].text;
}

void TabBar::set_tab_tooltip(int p_tab, const String& p_tooltip)
{
	ERR_FAIL_INDEX(p_tab, tabs.size());
	tabs.write[p_tab].tooltip = p_tooltip;
	queue_accessibility_update();
}

String TabBar::get_tab_tooltip(int p_tab) const
{
	ERR_FAIL_INDEX_V(p_tab, tabs.size(), "");
	return tabs[p_tab].tooltip;
}

Control::TextDirection TabBar::get_tab_text_direction(int p_tab) const
{
	ERR_FAIL_INDEX_V(p_tab, tabs.size(), Control::TEXT_DIRECTION_INHERITED);
	return tabs[p_tab].text_direction;
}

String TabBar::get_tab_language(int p_tab) const
{
	ERR_FAIL_INDEX_V(p_tab, tabs.size(), "");
	return tabs[p_tab].language;
}

Ref<Texture2D> TabBar::get_tab_icon(int p_tab) const
{
	ERR_FAIL_INDEX_V(p_tab, tabs.size(), Ref<Texture2D>());
	return tabs[p_tab].icon;
}

int TabBar::get_tab_icon_max_width(int p_tab) const
{
	ERR_FAIL_INDEX_V(p_tab, tabs.size(), 0);
	return tabs[p_tab].icon_max_width;
}

Color TabBar::get_font_color_override(int p_tab, DrawMode p_draw_mode) const
{
	ERR_FAIL_INDEX_V(p_tab, tabs.size(), Color());
	ERR_FAIL_INDEX_V(p_draw_mode, DrawMode::DRAW_MAX, Color());

	return tabs[p_tab].font_color_overrides[p_draw_mode];
}

bool TabBar::is_tab_disabled(int p_tab) const
{
	ERR_FAIL_INDEX_V(p_tab, tabs.size(), false);
	return tabs[p_tab].disabled;
}

bool TabBar::is_tab_hidden(int p_tab) const
{
	ERR_FAIL_INDEX_V(p_tab, tabs.size(), false);
	return tabs[p_tab].hidden;
}

Ref<Texture2D> TabBar::get_tab_button_icon(int p_tab) const
{
	ERR_FAIL_INDEX_V(p_tab, tabs.size(), Ref<Texture2D>());
	return tabs[p_tab].right_button;
}

void TabBar::_update_cache(bool p_update_hover)
{
	if (tabs.is_empty()) {
		buttons_visible = false;
		return;
	}

	Size2 combined_max = get_combined_maximum_size();
	int combined_max_width = combined_max.width >= 0 ? int(combined_max.width) -
														   tc_increment_icon->get_width() -
														   tc_decrement_icon->get_width()
													 : INT_MAX;
	int effective_max_width =
		max_width > 0 ? MIN(max_width, combined_max_width) : combined_max_width;

	int limit =
		combined_max.width > 0 ? MIN(combined_max.width, get_size().width) : get_size().width;
	int limit_minus_buttons =
		limit - tc_increment_icon->get_width() - tc_decrement_icon->get_width();

	int w = 0;

	max_drawn_tab = tabs.size() - 1;

	for (int i = 0; i < tabs.size(); i++) {
		tabs.write[i].text_buf->set_width(-1);
		tabs.write[i].size_text = Math::ceil(tabs[i].text_buf->get_size().x);
		tabs.write[i].size_cache = get_tab_width(i);
		tabs.write[i].accessibility_item_dirty = true;

		tabs.write[i].truncated = effective_max_width > 0 && effective_max_width < INT_MAX &&
								  tabs[i].size_cache > effective_max_width;
		if (tabs[i].truncated) {
			int size_textless = tabs[i].size_cache - tabs[i].size_text;
			int mw = MAX(size_textless, effective_max_width);

			tabs.write[i].size_text = MAX(mw - size_textless, 1);
			tabs.write[i].text_buf->set_width(tabs[i].size_text);
			tabs.write[i].size_cache = size_textless + tabs[i].size_text;
		}

		if (i < offset || i > max_drawn_tab) {
			tabs.write[i].ofs_cache = 0;
			continue;
		}

		tabs.write[i].ofs_cache = w;

		if (tabs[i].hidden) {
			continue;
		}

		w += tabs[i].size_cache;

		// Check if all tabs would fit inside the area.
		if (clip_tabs && i > offset && (w > limit || (offset > 0 && w > limit_minus_buttons))) {
			tabs.write[i].ofs_cache = 0;

			w -= tabs[i].size_cache;
			w -= tc_tab_separation;

			max_drawn_tab = i - 1;

			while (w > limit_minus_buttons && max_drawn_tab > offset) {
				tabs.write[max_drawn_tab].ofs_cache = 0;

				if (!tabs[max_drawn_tab].hidden) {
					w -= tabs[max_drawn_tab].size_cache;
					w -= tc_tab_separation;
				}

				max_drawn_tab--;
			}
		}
		else if (i < tabs.size() - 1) {
			// Only add the tab separation if this isn't the last tab drawn.
			w += tc_tab_separation;
		}
	}

	missing_right = max_drawn_tab < tabs.size() - 1;
	buttons_visible = offset > 0 || missing_right;

	if (tab_alignment == ALIGNMENT_LEFT) {
		if (p_update_hover) {
			_update_hover();
		}
		return;
	}

	if (tab_alignment == ALIGNMENT_CENTER) {
		w = ((buttons_visible ? limit_minus_buttons : limit) - w) / 2;
	}
	else if (tab_alignment == ALIGNMENT_RIGHT) {
		w = (buttons_visible ? limit_minus_buttons : limit) - w;
	}

	for (int i = offset; i <= max_drawn_tab; i++) {
		if (!tabs[i].hidden) {
			tabs.write[i].ofs_cache = w;

			w += tabs[i].size_cache;
			w += tc_tab_separation;
		}
	}

	if (p_update_hover) {
		_update_hover();
	}
}

Size2 TabBar::get_desired_size() const
{
	if (!clip_tabs || tabs.is_empty()) {
		return Size2();
	}
	Size2 combined_max = get_combined_maximum_size();
	if (combined_max.width < 0) {
		return Size2();
	}

	int buttons_size = tabs.size() > 1 ? tc_decrement_icon->get_width() +
											 tc_increment_icon->get_width()
									   : 0;
	int limit = int(combined_max.width);
	int limit_minus_buttons = limit - buttons_size;

	int w = 0;
	bool overflowed = false;

	// First pass: check if all tabs fit without buttons.
	for (int i = offset; i < tabs.size(); i++) {
		if (tabs[i].hidden) {
			continue;
		}

		int next_w = w + tabs[i].size_cache;
		if (i > offset) {
			next_w += tc_tab_separation;
		}

		if (next_w > limit) {
			overflowed = true;
			break;
		}

		w = next_w;
	}

	// If buttons are needed, recompute against the reduced limit.
	if (offset > 0 || overflowed) {
		w = 0;
		for (int i = offset; i < tabs.size(); i++) {
			if (tabs[i].hidden) {
				continue;
			}

			int next_w = w + tabs[i].size_cache;
			if (i > offset) {
				next_w += tc_tab_separation;
			}

			if (next_w > limit_minus_buttons) {
				break;
			}

			w = next_w;
		}
	}

	int desired = (offset > 0 || overflowed) ? w + buttons_size : w;
	desired = MIN(desired, limit);

	return Size2(desired, 0);
}

void TabBar::_hover_switch_timeout() { set_current_tab(hover); }

int TabBar::get_tab_idx_at_point(const Point2& p_point) const
{
	if (tabs.is_empty()) {
		return -1;
	}

	int hover_now = -1;

	for (int i = offset; i <= max_drawn_tab; i++) {
		if (!tabs[i].hidden) {
			Rect2 rect = get_tab_rect(i);
			if (rect.has_point(p_point)) {
				hover_now = i;
			}
		}
	}

	return hover_now;
}

int TabBar::get_closest_tab_idx_to_point(const Point2& p_point) const
{
	if (tabs.is_empty()) {
		return -1;
	}

	int closest_tab = get_tab_idx_at_point(p_point);
	float closest_distance = FLT_MAX;

	// Search along the x-axis since the TabBar is horizontal.
	if (closest_tab == -1) {
		for (int i = offset; i <= max_drawn_tab; i++) {
			if (!tabs[i].hidden) {
				float center = get_tab_rect(i).get_center().x;
				float distance = Math::abs(center - p_point.x);
				if (distance < closest_distance) {
					closest_distance = distance;
					closest_tab = i;
				}
			}
		}
	}

	return closest_tab;
}

TabBar::AlignmentMode TabBar::get_tab_alignment() const { return tab_alignment; }

bool TabBar::get_clip_tabs() const { return clip_tabs; }

void TabBar::set_tab_style_v_flip(bool p_tab_style_v_flip)
{
	tab_style_v_flip = p_tab_style_v_flip;
}

int TabBar::get_tab_width(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, tabs.size(), 0);

	Ref<StyleBox> style;

	if (tabs[p_idx].disabled) {
		style = tc_tab_disabled_style;
	}
	else if (current == p_idx) {
		style = tc_tab_selected_style;
		// Always pick the widest style between hovered and unselected, to avoid an infinite loop
		// when switching tabs with the mouse.
	}
	else if (tc_tab_hovered_style->get_minimum_size().width >
			   tc_tab_unselected_style->get_minimum_size().width) {
		style = tc_tab_hovered_style;
	}
	else {
		style = tc_tab_unselected_style;
	}
	int x = style->get_minimum_size().width;

	if (tabs[p_idx].icon.is_valid()) {
		const Size2 icon_size = _get_tab_icon_size(p_idx);
		x += icon_size.width + tc_h_separation;
	}

	if (!tabs[p_idx].text.is_empty()) {
		x += tabs[p_idx].size_text + tc_h_separation;
	}

	bool close_visible = cb_displaypolicy == CLOSE_BUTTON_SHOW_ALWAYS ||
						 (cb_displaypolicy == CLOSE_BUTTON_SHOW_ACTIVE_ONLY && p_idx == current);

	if (tabs[p_idx].right_button.is_valid()) {
		Ref<StyleBox> btn_style = tc_button_hl_style;
		Ref<Texture2D> rb = tabs[p_idx].right_button;

		if (close_visible) {
			x += btn_style->get_minimum_size().width + rb->get_width();
		}
		else {
			x += btn_style->get_margin(SIDE_LEFT) + rb->get_width() + tc_h_separation;
		}
	}

	if (close_visible) {
		Ref<StyleBox> btn_style = tc_button_hl_style;
		Ref<Texture2D> cb = tc_close_icon;
		x += btn_style->get_margin(SIDE_LEFT) + cb->get_width() + tc_h_separation;
	}

	if (x > style->get_minimum_size().width) {
		x -= tc_h_separation;
	}

	return x;
}

Size2 TabBar::_get_tab_icon_size(int p_index) const
{
	ERR_FAIL_INDEX_V(p_index, tabs.size(), Size2());
	const TabBar::Tab& tab = tabs[p_index];
	Size2 icon_size = tab.icon->get_size();

	int icon_max_width = 0;
	if (tc_icon_max_width > 0) {
		icon_max_width = tc_icon_max_width;
	}
	if (tab.icon_max_width > 0 && (icon_max_width == 0 || tab.icon_max_width < icon_max_width)) {
		icon_max_width = tab.icon_max_width;
	}

	if (icon_max_width > 0 && icon_size.width > icon_max_width) {
		icon_size.height = icon_size.height * icon_max_width / icon_size.width;
		icon_size.width = icon_max_width;
	}

	return icon_size;
}

bool TabBar::_can_deselect() const
{
	if (deselect_enabled) {
		return true;
	}
	// All tabs must be disabled or hidden.
	for (const Tab& tab : tabs) {
		if (!tab.disabled && !tab.hidden) {
			return false;
		}
	}
	return true;
}

Rect2 TabBar::get_tab_rect(int p_tab) const
{
	ERR_FAIL_INDEX_V(p_tab, tabs.size(), Rect2());

	if (is_layout_rtl()) {
		return Rect2(get_size().width - tabs[p_tab].ofs_cache - tabs[p_tab].size_cache, 0,
			tabs[p_tab].size_cache, get_size().height);
	}
	else {
		return Rect2(tabs[p_tab].ofs_cache, 0, tabs[p_tab].size_cache, get_size().height);
	}
}

void TabBar::set_close_with_middle_mouse(bool p_scroll_close)
{
	close_with_middle_mouse = p_scroll_close;
}

bool TabBar::get_close_with_middle_mouse() const { return close_with_middle_mouse; }

TabBar::CloseButtonDisplayPolicy TabBar::get_tab_close_display_policy() const
{
	return cb_displaypolicy;
}

int TabBar::get_max_tab_width() const { return max_width; }

void TabBar::set_scrolling_enabled(bool p_enabled) { scrolling_enabled = p_enabled; }

bool TabBar::get_scrolling_enabled() const { return scrolling_enabled; }

void TabBar::set_drag_to_rearrange_enabled(bool p_enabled)
{
	drag_to_rearrange_enabled = p_enabled;
}

bool TabBar::get_drag_to_rearrange_enabled() const { return drag_to_rearrange_enabled; }

void TabBar::set_tabs_rearrange_group(int p_group_id) { tabs_rearrange_group = p_group_id; }

int TabBar::get_tabs_rearrange_group() const { return tabs_rearrange_group; }

void TabBar::set_scroll_to_selected(bool p_enabled)
{
	scroll_to_selected = p_enabled;
	if (p_enabled) {
		ensure_tab_visible(current);
	}
}

bool TabBar::get_scroll_to_selected() const { return scroll_to_selected; }

void TabBar::set_switch_on_drag_hover(bool p_enabled) { switch_on_drag_hover = p_enabled; }

bool TabBar::get_switch_on_drag_hover() const { return switch_on_drag_hover; }

void TabBar::set_select_with_rmb(bool p_enabled) { select_with_rmb = p_enabled; }

bool TabBar::get_select_with_rmb() const { return select_with_rmb; }

void TabBar::set_deselect_enabled(bool p_enabled)
{
	if (deselect_enabled == p_enabled) {
		return;
	}
	deselect_enabled = p_enabled;
	if (!deselect_enabled && current == -1 && !tabs.is_empty()) {
		select_next_available();
	}
}

bool TabBar::get_deselect_enabled() const { return deselect_enabled; }

void TabBar::set_current_tab(int p_current) {}

void TabBar::_update_hover() {}

void TabBar::set_tab_button_icon(int, Ref<Texture2D> const&) {}

void TabBar::set_tab_alignment(TabBar::AlignmentMode) {}

void TabBar::set_clip_tabs(bool) {}

void TabBar::ensure_tab_visible(int) {}

// ---------------------------------------------------------------------------
// TabContainer
// ---------------------------------------------------------------------------

int TabContainer::_get_tab_height() const
{
	int height = 0;
	if (tabs_visible && get_tab_count() > 0) {
		height = tab_bar->get_minimum_size().height +
				 tc_tabbar_style->get_margin(SIDE_TOP) +
				 tc_tabbar_style->get_margin(SIDE_BOTTOM);
	}

	return height;
}

void TabContainer::_repaint()
{
	layout_pending_start();
	_repaint_internal();
}

Vector<Control*> TabContainer::_get_tab_controls() const
{
	Vector<Control*> controls;
	ERR_THREAD_GUARD_V(controls);

	for (Node* child : iterate_children()) {
		Control* control = _as_tab_control(child);
		if (control) {
			controls.push_back(control);
		}
	}
	return controls;
}

void TabContainer::_drag_move_tab(int p_from_index, int p_to_index)
{
	move_child(get_tab_control(p_from_index), get_tab_control(p_to_index)->get_index(false));
}

TabBar* TabContainer::get_tab_bar() const { return tab_bar; }

int TabContainer::get_tab_count() const { return tab_bar->get_tab_count(); }

void TabContainer::set_current_tab(int p_current)
{
	if (!is_inside_tree()) {
		setup_current_tab = p_current;
		return;
	}

	tab_bar->set_current_tab(p_current);
}

int TabContainer::get_current_tab() const { return tab_bar->get_current_tab(); }

int TabContainer::get_previous_tab() const { return tab_bar->get_previous_tab(); }

bool TabContainer::select_previous_available() { return tab_bar->select_previous_available(); }

bool TabContainer::select_next_available() { return tab_bar->select_next_available(); }

void TabContainer::set_deselect_enabled(bool p_enabled)
{
	tab_bar->set_deselect_enabled(p_enabled);
}

bool TabContainer::get_deselect_enabled() const { return tab_bar->get_deselect_enabled(); }

Control* TabContainer::get_tab_control(int p_idx) const
{
	if (p_idx < 0) {
		return nullptr;
	}
	ERR_THREAD_GUARD_V(nullptr);

	for (Node* child : iterate_children()) {
		Control* control = _as_tab_control(child);
		if (!control) {
			continue;
		}

		if (p_idx > 0) {
			p_idx--;
		}
		else {
			return control;
		}
	}
	return nullptr;
}

Control* TabContainer::get_current_tab_control() const
{
	return get_tab_control(tab_bar->get_current_tab());
}

int TabContainer::get_tab_idx_at_point(const Point2& p_point) const
{
	return tab_bar->get_tab_idx_at_point(p_point);
}

int TabContainer::get_tab_idx_from_control(Control* p_child) const
{
	ERR_FAIL_NULL_V(p_child, -1);
	ERR_FAIL_COND_V(p_child->get_parent() != this, -1);
	ERR_THREAD_GUARD_V(-1);

	int idx = 0;
	for (Node* child : iterate_children()) {
		Control* control = _as_tab_control(child);
		if (!control) {
			continue;
		}

		if (control == p_child) {
			return idx;
		}
		idx++;
	}
	return -1;
}

void TabContainer::set_tab_alignment(TabBar::AlignmentMode p_alignment)
{
	if (tab_bar->get_tab_alignment() == p_alignment) {
		return;
	}

	tab_bar->set_tab_alignment(p_alignment);
	_update_margins();
}

TabBar::AlignmentMode TabContainer::get_tab_alignment() const
{
	return tab_bar->get_tab_alignment();
}

TabContainer::TabPosition TabContainer::get_tabs_position() const { return tabs_position; }

void TabContainer::set_tab_focus_mode(Control::FocusMode p_focus_mode)
{
	tab_bar->set_focus_mode(p_focus_mode);
}

Control::FocusMode TabContainer::get_tab_focus_mode() const { return tab_bar->get_focus_mode(); }

void TabContainer::set_clip_tabs(bool p_clip_tabs) { tab_bar->set_clip_tabs(p_clip_tabs); }

bool TabContainer::get_clip_tabs() const { return tab_bar->get_clip_tabs(); }

bool TabContainer::are_tabs_visible() const { return tabs_visible; }

#ifndef DISABLE_DEPRECATED
void TabContainer::set_all_tabs_in_front(bool p_in_front)
{
	if (p_in_front) {
		WARN_PRINT_ONCE("Due to internal changes, `all_tabs_in_front` doesn't do anything anymore, "
						"as they're always in front.");
	}
}

bool TabContainer::is_all_tabs_in_front() const { return false; }
#endif

String TabContainer::get_tab_title(int p_tab) const { return tab_bar->get_tab_title(p_tab); }

void TabContainer::set_tab_tooltip(int p_tab, const String& p_tooltip)
{
	tab_bar->set_tab_tooltip(p_tab, p_tooltip);
}

String TabContainer::get_tab_tooltip(int p_tab) const { return tab_bar->get_tab_tooltip(p_tab); }

Ref<Texture2D> TabContainer::get_tab_icon(int p_tab) const { return tab_bar->get_tab_icon(p_tab); }

int TabContainer::get_tab_icon_max_width(int p_tab) const
{
	return tab_bar->get_tab_icon_max_width(p_tab);
}

bool TabContainer::is_tab_disabled(int p_tab) const { return tab_bar->is_tab_disabled(p_tab); }

bool TabContainer::is_tab_hidden(int p_tab) const { return tab_bar->is_tab_hidden(p_tab); }

void TabContainer::set_tab_button_icon(int p_tab, const Ref<Texture2D>& p_icon)
{
	tab_bar->set_tab_button_icon(p_tab, p_icon);

	_update_margins();
	_repaint();
}

Ref<Texture2D> TabContainer::get_tab_button_icon(int p_tab) const
{
	return tab_bar->get_tab_button_icon(p_tab);
}

void TabContainer::remove_child_notify(Node* p_child) {}

void TabContainer::move_child_notify(Node* p_child) {}

void TabContainer::add_child_notify(Node* p_child) {}

Size2 TabContainer::_get_minimum_size(bool p_use_desired_sizes) const
{
	Size2 ms;

	if (tabs_visible) {
		ms = p_use_desired_sizes ? tab_bar->get_bound_desired_size() : tab_bar->get_minimum_size();
		ms.width += tc_tabbar_style->get_margin(SIDE_LEFT) +
					tc_tabbar_style->get_margin(SIDE_RIGHT);
		ms.height += tc_tabbar_style->get_margin(SIDE_TOP) +
					 tc_tabbar_style->get_margin(SIDE_BOTTOM);

		if (get_popup()) {
			ms.width += p_use_desired_sizes ? popup_button->get_bound_desired_size().x
											: popup_button->get_minimum_size().x;
		}

		if (tc_side_margin > 0 && get_tab_alignment() != TabBar::ALIGNMENT_CENTER &&
			(get_tab_alignment() != TabBar::ALIGNMENT_RIGHT || !get_popup())) {
			ms.width += tc_side_margin;
		}
	}

	Vector<Control*> controls = _get_tab_controls();
	Size2 largest_child_min_size;
	for (int i = 0; i < controls.size(); i++) {
		Control* c = controls[i];

		if (!c->is_visible() && !use_hidden_tabs_for_min_size) {
			continue;
		}

		Size2 cms = p_use_desired_sizes ? c->get_bound_desired_size() : c->get_bound_minimum_size();
		largest_child_min_size = largest_child_min_size.max(cms);
	}
	ms.height += largest_child_min_size.height;

	Size2 panel_ms = tc_panel_style->get_minimum_size();

	ms.width = MAX(ms.width, largest_child_min_size.width + panel_ms.width);
	ms.height += panel_ms.height;

	return ms;
}

Size2 TabContainer::get_minimum_size() const { return _get_minimum_size(false); }

Size2 TabContainer::get_desired_size() const { return _get_minimum_size(true); }

Size2 TabContainer::get_inner_combined_maximum_size() const
{
	Size2 ms = Control::get_inner_combined_maximum_size();

	if (tabs_visible && tab_bar) {
		Size2 tab_bar_ms = tab_bar->get_minimum_size();
		ms.height -= tab_bar_ms.height;

		if (tc_tabbar_style.is_valid()) {
			ms.height -= tc_tabbar_style->get_margin(SIDE_TOP) +
						 tc_tabbar_style->get_margin(SIDE_BOTTOM);
		}
	}

	if (tc_panel_style.is_valid()) {
		ms -= tc_panel_style->get_minimum_size();
	}

	return ms;
}

void TabContainer::set_switch_on_drag_hover(bool p_enabled)
{
	tab_bar->set_switch_on_drag_hover(p_enabled);
}

bool TabContainer::get_switch_on_drag_hover() const { return tab_bar->get_switch_on_drag_hover(); }

void TabContainer::set_drag_to_rearrange_enabled(bool p_enabled)
{
	drag_to_rearrange_enabled = p_enabled;
}

bool TabContainer::get_drag_to_rearrange_enabled() const { return drag_to_rearrange_enabled; }

void TabContainer::set_tabs_rearrange_group(int p_group_id)
{
	tab_bar->set_tabs_rearrange_group(p_group_id);
}

int TabContainer::get_tabs_rearrange_group() const { return tab_bar->get_tabs_rearrange_group(); }

bool TabContainer::get_use_hidden_tabs_for_min_size() const { return use_hidden_tabs_for_min_size; }

Vector<int> TabContainer::get_allowed_size_flags_horizontal() const { return Vector<int>(); }

Vector<int> TabContainer::get_allowed_size_flags_vertical() const { return Vector<int>(); }

Popup* TabContainer::get_popup() const
{
	Popup p = Popup();
	return &p;
}

Control* TabContainer::_as_tab_control(Node*) const
{
	Control c = Control();
	return &c;
}

void TabContainer::_update_margins() {}

void TabContainer::_repaint_internal() {}

void TabContainer::set_tab_icon(int, Ref<Texture2D> const&) {}

void TabContainer::set_popup(Node*) {}

// ---------------------------------------------------------------------------
// FoldableContainer & FoldableGroup
// ---------------------------------------------------------------------------

Size2 FoldableContainer::get_inner_combined_maximum_size() const
{
	Size2 ms = Control::get_inner_combined_maximum_size();

	if (tc_panel_style.is_valid()) {
		ms -= tc_panel_style->get_minimum_size();
	}

	return ms;
}

bool FoldableContainer::is_folded() const { return folded; }

Ref<FoldableGroup> FoldableContainer::get_foldable_group() const { return foldable_group; }

String FoldableContainer::get_title() const { return title; }

HorizontalAlignment FoldableContainer::get_title_alignment() const { return title_alignment; }

String FoldableContainer::get_language() const { return language; }

Control::TextDirection FoldableContainer::get_title_text_direction() const
{
	return title_text_direction;
}

TextServer::OverrunBehavior FoldableContainer::get_title_text_overrun_behavior() const
{
	return overrun_behavior;
}

FoldableContainer::TitlePosition FoldableContainer::get_title_position() const
{
	return title_position;
}

void FoldableContainer::add_title_bar_control(Control* p_control)
{
	ERR_FAIL_NULL(p_control);
	if (p_control->get_parent()) {
		p_control->get_parent()->remove_child(p_control);
		ERR_FAIL_COND_MSG(
			p_control->get_parent() != nullptr, "Failed to remove control from parent.");
	}
	add_child(p_control, false, INTERNAL_MODE_FRONT);
	title_controls.push_back(p_control);
}

void FoldableContainer::remove_title_bar_control(Control* p_control)
{
	ERR_FAIL_NULL(p_control);

	int64_t index = title_controls.find(p_control);
	ERR_FAIL_COND_MSG(index == -1, "Can't remove control from title bar.");

	title_controls.remove_at(index);
	remove_child(p_control);
}

bool FoldableContainer::has_point(const Point2& p_point) const
{
	if (folded) {
		return _get_title_rect().has_point(p_point);
	}
	return Control::has_point(p_point);
}

void FoldableContainer::_notification(int p_what)
{
	switch (p_what) {
	case NOTIFICATION_DRAW: {
		RID ci = get_canvas_item();
		Size2 size = get_size();
		int h_separation = _get_h_separation();

		Ref<StyleBox> title_style = _get_title_style();
		Ref<Texture2D> icon = _get_title_icon();

		real_t title_controls_width = _get_title_controls_width();
		if (title_controls_width > 0) {
			title_controls_width += h_separation;
		}

		const Rect2 title_rect = _get_title_rect();
		_draw_flippable_stylebox(title_style, title_rect);

		Size2 title_ms = title_style->get_minimum_size();
		int title_text_width = size.width - title_ms.width;

		int title_style_ofs = (title_position == POSITION_TOP)
								  ? title_style->get_margin(SIDE_TOP)
								  : title_style->get_margin(SIDE_BOTTOM);
		Point2 title_text_pos(title_style->get_margin(SIDE_LEFT), title_style_ofs);
		title_text_pos.y += MAX(
			(title_minimum_size.height - title_ms.height - text_buf->get_size().height) * 0.5, 0);

		title_text_width -= icon->get_width() + h_separation + title_controls_width;
		Point2 icon_pos(
			0, MAX((title_minimum_size.height - title_ms.height - icon->get_height()) * 0.5, 0) +
				   title_style_ofs);

		bool rtl = is_layout_rtl();
		if (rtl) {
			icon_pos.x = size.width - title_style->get_margin(SIDE_RIGHT) - icon->get_width();
			title_text_pos.x += title_controls_width;
		}
		else {
			icon_pos.x = title_style->get_margin(SIDE_LEFT);
			title_text_pos.x += icon->get_width() + h_separation;
		}
		icon->draw(ci, title_rect.position + icon_pos);

		Color font_color =
			folded ? tc_title_collapsed_font_color : tc_title_font_color;
		if (is_hovering) {
			font_color = tc_title_hovered_font_color;
		}
		text_buf->set_width(title_text_width);

		if (title_text_width > 0) {
			if (tc_title_font_outline_size > 0 &&
				tc_title_font_outline_color.a > 0) {
				text_buf->draw_outline(ci, title_rect.position + title_text_pos,
					tc_title_font_outline_size, tc_title_font_outline_color);
			}
			text_buf->draw(ci, title_rect.position + title_text_pos, font_color);
		}

		if (!folded) {
			Rect2 panel_rect(
				Point2(0, (title_position == POSITION_TOP) ? title_minimum_size.height : 0),
				Size2(size.width, size.height - title_minimum_size.height));
			_draw_flippable_stylebox(tc_panel_style, panel_rect);
		}

		if (has_focus(true)) {
			Rect2 focus_rect = folded ? title_rect : Rect2(Point2(), size);
			_draw_flippable_stylebox(tc_focus_style, focus_rect);
		}
	} break;
	}
}

real_t FoldableContainer::_get_title_controls_width() const
{
	real_t width = 0.0;
	int visible_controls = 0;
	for (const Control* control : title_controls) {
		if (control->is_visible()) {
			width += control->get_bound_minimum_size().x;
			visible_controls++;
		}
	}
	if (visible_controls > 1) {
		width += _get_h_separation() * (visible_controls - 1);
	}
	return width;
}

Ref<StyleBox> FoldableContainer::_get_title_style() const
{
	if (is_hovering) {
		return folded ? tc_title_collapsed_hover_style : tc_title_hover_style;
	}
	return folded ? tc_title_collapsed_style : tc_title_style;
}

Ref<Texture2D> FoldableContainer::_get_title_icon() const
{
	if (!folded) {
		return (title_position == POSITION_TOP) ? tc_expanded_arrow
												: tc_expanded_arrow_mirrored;
	}
	else if (is_layout_rtl()) {
		return tc_folded_arrow_mirrored;
	}
	return tc_folded_arrow;
}

Rect2 FoldableContainer::_get_title_rect() const
{
	return Rect2(0,
		(title_position == POSITION_TOP) ? 0 : (get_size().height - title_minimum_size.height),
		get_size().width, title_minimum_size.height);
}

void FoldableContainer::_update_title_min_size() const
{
	Ref<StyleBox> title_style =
		folded ? tc_title_collapsed_style : tc_title_style;
	Ref<Texture2D> icon = _get_title_icon();
	Size2 title_ms = title_style->get_minimum_size();
	int h_separation = _get_h_separation();

	title_minimum_size = title_ms;
	title_minimum_size.width += icon->get_width();

	if (!title.is_empty()) {
		title_minimum_size.width += h_separation;
		Size2 text_size = text_buf->get_size();
		title_minimum_size.height += MAX(text_size.height, icon->get_height());
		if (overrun_behavior == TextServer::OverrunBehavior::OVERRUN_NO_TRIMMING) {
			title_minimum_size.width += text_size.width;
		}
	}
	else {
		title_minimum_size.height += icon->get_height();
	}

	if (!title_controls.is_empty()) {
		real_t controls_height = 0;
		int visible_controls = 0;

		for (const Control* control : title_controls) {
			if (!control->is_visible()) {
				continue;
			}
			Vector2 size = control->get_bound_minimum_size();
			title_minimum_size.width += size.width;
			controls_height = MAX(controls_height, size.height);
			visible_controls++;
		}
		if (visible_controls > 0) {
			title_minimum_size.width += h_separation * visible_controls;
		}
		title_minimum_size.height =
			MAX(title_minimum_size.height, title_ms.height + controls_height);
	}
}

HorizontalAlignment FoldableContainer::_get_actual_alignment() const
{
	if (is_layout_rtl()) {
		if (title_alignment == HORIZONTAL_ALIGNMENT_RIGHT) {
			return HORIZONTAL_ALIGNMENT_LEFT;
		}
		else if (title_alignment == HORIZONTAL_ALIGNMENT_LEFT) {
			return HORIZONTAL_ALIGNMENT_RIGHT;
		}
	}
	return title_alignment;
}

void FoldableContainer::_update_group()
{
	foldable_group->updating_group = true;
	for (FoldableContainer* container : foldable_group->containers) {
		if (container != this) {
			container->set_folded(true);
		}
	}
	foldable_group->updating_group = false;
}

void FoldableContainer::_draw_flippable_stylebox(
	const Ref<StyleBox> p_stylebox, const Rect2& p_rect)
{
	if (title_position == POSITION_BOTTOM) {
		Rect2 rect(-p_rect.position, p_rect.size);
		draw_set_transform(
			Point2(0.0, p_stylebox->get_draw_rect(rect).size.height), 0.0, Size2(1.0, -1.0));
		p_stylebox->draw(get_canvas_item(), rect);
		draw_set_transform_matrix(Transform2D());
	}
	else {
		p_stylebox->draw(get_canvas_item(), p_rect);
	}
}

FoldableContainer::FoldableContainer(const String& p_text)
{
	text_buf.instantiate();
	set_title(p_text);
	set_focus_mode(FOCUS_ALL);
	set_mouse_filter(MOUSE_FILTER_STOP);
}

FoldableContainer::~FoldableContainer()
{
	if (foldable_group.is_valid()) {
		foldable_group->containers.erase(this);
	}
}

Size2 FoldableContainer::get_minimum_size() const { return Size2(); }

Size2 FoldableContainer::get_desired_size() const { return Size2(); }

void FoldableContainer::gui_input(const InputEvent& p_event) {}

String FoldableContainer::get_tooltip(const Vector2& p_pos) const { return String(); }

void FoldableContainer::set_folded(bool) {}

void FoldableContainer::set_title(String const&) {}

FoldableContainer* FoldableGroup::get_expanded_container() const
{
	for (FoldableContainer* container : containers) {
		if (!container->is_folded()) {
			return container;
		}
	}

	return nullptr;
}

void FoldableGroup::set_allow_folding_all(bool p_enabled)
{
	allow_folding_all = p_enabled;
	if (!allow_folding_all && !get_expanded_container() && containers.size() > 0) {
		updating_group = true;
		(*containers.begin())->set_folded(false);
		updating_group = false;
	}
}

bool FoldableGroup::is_allow_folding_all() const { return allow_folding_all; }

void FoldableGroup::get_containers(List<FoldableContainer*>* r_containers) const
{
	for (FoldableContainer* container : containers) {
		r_containers->push_back(container);
	}
}

FoldableGroup::FoldableGroup() { set_local_to_scene(true); }

// ---------------------------------------------------------------------------
// SubViewportContainer
// ---------------------------------------------------------------------------

bool SubViewportContainer::is_stretch_enabled() const { return stretch; }

int SubViewportContainer::get_stretch_shrink() const { return shrink; }

Vector<int> SubViewportContainer::get_allowed_size_flags_horizontal() const
{
	return Vector<int>();
}

Vector<int> SubViewportContainer::get_allowed_size_flags_vertical() const { return Vector<int>(); }

void SubViewportContainer::input(const InputEvent& p_event)
{
	_propagate_nonpositional_event(p_event);
}

void SubViewportContainer::unhandled_input(const InputEvent& p_event)
{
	_propagate_nonpositional_event(p_event);
}

void SubViewportContainer::add_child_notify(Node* p_child) {}

void SubViewportContainer::_propagate_nonpositional_event(const InputEvent& p_event)
{
	ERR_FAIL_COND(p_event.is_null());

	if (Engine::is_editor_hint()) {
		return;
	}

	if (_is_propagated_in_gui_input(p_event)) {
		return;
	}

	_send_event_to_viewports(p_event);
}

void SubViewportContainer::gui_input(const InputEvent& p_event)
{
	ERR_FAIL_COND(p_event.is_null());

	if (Engine::is_editor_hint()) {
		return;
	}

	if (!_is_propagated_in_gui_input(p_event)) {
		return;
	}

	if (stretch && shrink > 1) {
		Transform2D xform;
		xform.scale(Vector2(1, 1) / shrink);
		_send_event_to_viewports(p_event.xformed_by(xform));
	}
	else {
		_send_event_to_viewports(p_event);
	}
}

void SubViewportContainer::set_mouse_target(bool p_enable) { mouse_target = p_enable; }

bool SubViewportContainer::is_mouse_target_enabled() { return mouse_target; }

SubViewportContainer::SubViewportContainer()
{
	set_process_unhandled_input(true);
	set_focus_mode(FOCUS_CLICK);
}

void SubViewportContainer::_send_event_to_viewports(const InputEvent& p_event) {}

void SubViewportContainer::remove_child_notify(Node* p_child) {}

bool SubViewportContainer::_is_propagated_in_gui_input(const InputEvent&) { return false; }

Size2 SubViewportContainer::get_minimum_size() const { return Size2(); }

PackedStringArray SubViewportContainer::get_configuration_warnings() const { return PackedStringArray(); }

// ---------------------------------------------------------------------------
// Panel
// ---------------------------------------------------------------------------

Size2 Panel::get_inner_combined_maximum_size() const
{
	Size2 ms = Control::get_inner_combined_maximum_size();
	if (fit_children && tc_panel_style.is_valid()) {
		ms -= tc_panel_style->get_minimum_size();
	}
	return ms;
}

void Panel::_notification(int p_what)
{
	switch (p_what) {
	case NOTIFICATION_ACCESSIBILITY_UPDATE: {
		RID ae = get_accessibility_element();
		ERR_FAIL_COND(ae.is_null());

		AccessibilityServer::update_set_role(
			ae, AccessibilityServerEnums::AccessibilityRole::ROLE_PANEL);
	} break;

	case NOTIFICATION_DRAW: {
		RID ci = get_canvas_item();
		if (tc_panel_style.is_valid()) {
			tc_panel_style->draw(ci, Rect2(Point2(), get_size()));
		}
	} break;
	}
}

Panel::Panel(bool p_fit_children) : fit_children(p_fit_children)
{
	set_mouse_filter(MOUSE_FILTER_STOP);
}

// ---------------------------------------------------------------------------
// Separator
// ---------------------------------------------------------------------------

Size2 Separator::get_minimum_size() const
{
	Size2 ms(3, 3);
	if (orientation == VERTICAL) {
		ms.x = tc_separation;
	}
	else {
		ms.y = tc_separation;
	}
	return ms;
}

void Separator::_notification(int p_what)
{
	switch (p_what) {
	case NOTIFICATION_DRAW: {
		Size2i size = get_size();
		Size2i ssize = tc_separator_style->get_minimum_size();

		if (orientation == VERTICAL) {
			tc_separator_style->draw(
				get_canvas_item(), Rect2((size.x - ssize.x) / 2, 0, ssize.x, size.y));
		}
		else {
			tc_separator_style->draw(
				get_canvas_item(), Rect2(0, (size.y - ssize.y) / 2, size.x, ssize.y));
		}
	} break;
	}
}

Separator::Separator(Orientation p_orientation) : orientation(p_orientation) {}

Separator::~Separator() {}

