/**************************************************************************/
/*  display_server_wayland.cc                                             */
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
#define VOLTAIRE_BACKEND_DRIVERS 1

#include <cerrno>

#ifdef WAYLAND_ENABLED
#define VOLTAIRE_LINUXBSD_WAYLAND_HEADERS
#include "platform/linuxbsd/linuxbsd_display_drivers.hh"

#ifdef WAYLAND_ENABLED

#define WAYLAND_DISPLAY_SERVER_DEBUG_LOGS_ENABLED
#ifdef WAYLAND_DISPLAY_SERVER_DEBUG_LOGS_ENABLED
#define DEBUG_LOG_WAYLAND(...) print_verbose(__VA_ARGS__)
#else
#define DEBUG_LOG_WAYLAND(...)
#endif

#include "core/os/os.hh"
#include "servers/display/display_server.hh"
#include "platform/linuxbsd/linuxbsd_display_drivers.hh"
#include "main/main_runtime.hh"

#ifdef RD_ENABLED
#ifdef VULKAN_ENABLED

#endif

#include "servers/display/display_server.hh"
#endif

#ifdef GLES3_ENABLED
#include "core/io/file_access.hh"

#include "servers/display/display_server.hh"

#endif

#ifdef DBUS_ENABLED
#include "servers/display/display_server.hh"

#ifdef SOWRAP_ENABLED
#include "servers/display/display_server.hh"
#else
#include <dbus/dbus.h>
#endif
#endif

#ifdef SPEECHD_ENABLED
#include "servers/display/display_server.hh"
#endif

#define WAYLAND_MAX_FRAME_TIME_US (1'000'000)
#define WINDOW_READY_TIMEOUT_MS (10'000)

// ---------------------------------------------------------------------------
// Window Events, Input Dispatch, TTS & System Theme
// ---------------------------------------------------------------------------

String DisplayServerWayland::_get_app_id_from_context(DisplayServerEnums::Context p_context)
{
	String app_id;

	switch (p_context) {
	case DisplayServerEnums::CONTEXT_EDITOR: {
		app_id = "org.godotengine.Editor";
	} break;

	case DisplayServerEnums::CONTEXT_PROJECTMAN: {
		app_id = "org.godotengine.ProjectManager";
	} break;

	case DisplayServerEnums::CONTEXT_ENGINE:
	default: {
		app_id = "org.godotengine.Voltaire";
	}
	}

	return app_id;
}

void DisplayServerWayland::_send_window_event(
	DisplayServerEnums::WindowEvent p_event, DisplayServerEnums::WindowID p_window_id)
{
	ERR_FAIL_COND(!windows.has(p_window_id));
	if (p_window_id == DisplayServerEnums::MAIN_WINDOW_ID &&
		(p_event == DisplayServerEnums::WINDOW_EVENT_CLOSE_REQUEST ||
			p_event == DisplayServerEnums::WINDOW_EVENT_FORCE_CLOSE)) {
		extern bool s_quit_requested;
		s_quit_requested = true;
	}
}

void DisplayServerWayland::dispatch_input_events(const InputEvent& p_event)
{
	if (DisplayServerWayland* ds = DisplayServer::driver_as<DisplayServerWayland>()) {
		ds->_dispatch_input_event(p_event);
	}
}

void DisplayServerWayland::_dispatch_input_event(const InputEvent& p_event)
{
	if (p_event.is_from_window()) {
		DisplayServerEnums::WindowID window_id = p_event.window_id;

		if (!popup_menu_list.is_empty() && p_event.type == InputEventType::KEY) {
			window_id = popup_menu_list.back()->get();
		}

		if (windows.has(window_id) && p_event.is_mouse()) {
			mouse_pos = p_event.get_mouse_position() + windows[window_id].rect.position;
		}
	}
}

void DisplayServerWayland::_delete_window(DisplayServerEnums::WindowID p_window_id)
{
	ERR_FAIL_COND(!windows.has(p_window_id));
	WindowData& wd = windows[p_window_id];

	ERR_FAIL_COND(!windows.has(wd.root_id));
	WindowData& root_wd = windows[wd.root_id];

	if (hovered_window_id == p_window_id) {
		_hover_window(DisplayServerEnums::INVALID_WINDOW_ID);
	}

	while (!root_wd.popup_stack.is_empty() && root_wd.popup_stack.back()->get() != p_window_id) {
		_send_window_event(
			DisplayServerEnums::WINDOW_EVENT_FORCE_CLOSE, root_wd.popup_stack.back()->get());
	}

	if (root_wd.popup_stack.back() && root_wd.popup_stack.back()->get() == p_window_id) {
		root_wd.popup_stack.pop_back();
	}

	if (popup_menu_list.back() && popup_menu_list.back()->get() == p_window_id) {
		popup_menu_list.pop_back();
	}

	AccessibilityServer::window_destroy(p_window_id);

	if (wd.visible) {
#ifdef VULKAN_ENABLED
		if (rendering_context) {
			rendering_context->window_destroy(p_window_id);
		}
#endif

#ifdef GLES3_ENABLED
		if (egl_manager) {
			egl_manager->window_destroy(p_window_id);
		}
#endif
	}

	if (wd.created) {
		wayland_thread.window_destroy(p_window_id);
	}

	windows.erase(p_window_id);

	DEBUG_LOG_WAYLAND(vformat("Destroyed window %d", p_window_id));
}

void DisplayServerWayland::_update_window_rect(
	const Rect2i& p_rect, DisplayServerEnums::WindowID p_window_id)
{
	ERR_FAIL_COND(!windows.has(p_window_id));

	WindowData& wd = windows[p_window_id];

	if (wd.rect == p_rect) {
		return;
	}

	wd.rect = p_rect;

#ifdef RD_ENABLED
	if (wd.visible && rendering_context) {
		rendering_context->window_set_size(p_window_id, wd.rect.size.width, wd.rect.size.height);
	}
#endif

#ifdef GLES3_ENABLED
	if (wd.visible && egl_manager) {
		wl_egl_window_resize(wd.wl_egl_window, wd.rect.size.width, wd.rect.size.height, 0, 0);
	}
#endif
}

void DisplayServerWayland::_hover_window(DisplayServerEnums::WindowID p_window_id)
{
	if (hovered_window_id == p_window_id) {
		return;
	}

	DisplayServerEnums::WindowID old_hover = hovered_window_id;

	if (old_hover != DisplayServerEnums::INVALID_WINDOW_ID) {
		hovered_window_id = DisplayServerEnums::INVALID_WINDOW_ID;

		DEBUG_LOG_WAYLAND(vformat("[DEBUG] Notifying mouse exit to window %d.", old_hover));
		_send_window_event(DisplayServerEnums::WINDOW_EVENT_MOUSE_EXIT, old_hover);
	}

	if (p_window_id != DisplayServerEnums::INVALID_WINDOW_ID && windows.has(p_window_id)) {
		hovered_window_id = p_window_id;

		DEBUG_LOG_WAYLAND(vformat("[DEBUG] Notifying mouse enter to window %d.", p_window_id));
		_send_window_event(DisplayServerEnums::WINDOW_EVENT_MOUSE_ENTER, p_window_id);
	}
}

// Interface methods.

bool DisplayServerWayland::has_feature(DisplayServerEnums::Feature p_feature) const
{
	switch (p_feature) {
#ifndef DISABLE_DEPRECATED
	case DisplayServerEnums::FEATURE_GLOBAL_MENU: {
		return NativeMenu::is_initialized() && NativeMenu::has_feature(NativeMenu::FEATURE_GLOBAL_MENU);
	} break;
#endif
	case DisplayServerEnums::FEATURE_TOUCHSCREEN:
	case DisplayServerEnums::FEATURE_MOUSE:
	case DisplayServerEnums::FEATURE_MOUSE_WARP:
	case DisplayServerEnums::FEATURE_CLIPBOARD:
	case DisplayServerEnums::FEATURE_CURSOR_SHAPE:
	case DisplayServerEnums::FEATURE_CUSTOM_CURSOR_SHAPE:
	case DisplayServerEnums::FEATURE_WINDOW_TRANSPARENCY:
	case DisplayServerEnums::FEATURE_ICON:
	case DisplayServerEnums::FEATURE_HIDPI:
	case DisplayServerEnums::FEATURE_SWAP_BUFFERS:
	case DisplayServerEnums::FEATURE_KEEP_SCREEN_ON:
	case DisplayServerEnums::FEATURE_IME:
	case DisplayServerEnums::FEATURE_WINDOW_DRAG:
	case DisplayServerEnums::FEATURE_CLIPBOARD_PRIMARY:
	case DisplayServerEnums::FEATURE_SUBWINDOWS:
	case DisplayServerEnums::FEATURE_WINDOW_EMBEDDING:
	case DisplayServerEnums::FEATURE_SELF_FITTING_WINDOWS:
	case DisplayServerEnums::FEATURE_HDR_OUTPUT: {
		return true;
	} break;

#ifdef SPEECHD_ENABLED
	case DisplayServerEnums::FEATURE_TEXT_TO_SPEECH: {
		return true;
	} break;
#endif

	case DisplayServerEnums::FEATURE_ACCESSIBILITY_SCREEN_READER: {
		return AccessibilityServer::is_supported();
	} break;

	default: {
		return false;
	}
	}
}

String DisplayServerWayland::get_name() const { return "Wayland"; }

#ifdef SPEECHD_ENABLED

void DisplayServerWayland::initialize_tts() const
{
	TTS_Linux::initialize();
}

bool DisplayServerWayland::tts_is_speaking() const
{
	if (unlikely(!TTS_Linux::is_initialized())) {
		initialize_tts();
	}
	ERR_FAIL_COND_V(!TTS_Linux::is_initialized(), false);
	return TTS_Linux::is_speaking();
}

bool DisplayServerWayland::tts_is_paused() const
{
	if (unlikely(!TTS_Linux::is_initialized())) {
		initialize_tts();
	}
	ERR_FAIL_COND_V(!TTS_Linux::is_initialized(), false);
	return TTS_Linux::is_paused();
}

void DisplayServerWayland::tts_speak(const String& p_text, const String& p_voice, int p_volume,
	float p_pitch, float p_rate, int64_t p_utterance_id, bool p_interrupt)
{
	if (unlikely(!TTS_Linux::is_initialized())) {
		initialize_tts();
	}
	ERR_FAIL_COND(!TTS_Linux::is_initialized());
	TTS_Linux::speak(p_text, p_voice, p_volume, p_pitch, p_rate, p_utterance_id, p_interrupt);
}

void DisplayServerWayland::tts_pause()
{
	if (unlikely(!TTS_Linux::is_initialized())) {
		initialize_tts();
	}
	ERR_FAIL_COND(!TTS_Linux::is_initialized());
	TTS_Linux::pause();
}

void DisplayServerWayland::tts_resume()
{
	if (unlikely(!TTS_Linux::is_initialized())) {
		initialize_tts();
	}
	ERR_FAIL_COND(!TTS_Linux::is_initialized());
	TTS_Linux::resume();
}

void DisplayServerWayland::tts_stop()
{
	if (unlikely(!TTS_Linux::is_initialized())) {
		initialize_tts();
	}
	ERR_FAIL_COND(!TTS_Linux::is_initialized());
	TTS_Linux::stop();
}

#endif

#ifdef DBUS_ENABLED

bool DisplayServerWayland::is_dark_mode_supported() const
{
	return portal_desktop && portal_desktop->is_supported() &&
		   portal_desktop->is_settings_supported();
}

bool DisplayServerWayland::is_dark_mode() const
{
	if (!is_dark_mode_supported()) {
		return false;
	}
	switch (portal_desktop->get_appearance_color_scheme()) {
	case 1:
		return true;
	case 2:
		return false;
	default:
		return false;
	}
}

Color DisplayServerWayland::get_accent_color() const
{
	if (!portal_desktop) {
		return Color();
	}
	return portal_desktop->get_appearance_accent_color();
}

#endif

void DisplayServerWayland::beep() const { wayland_thread.beep(); }

// ---------------------------------------------------------------------------
// Mouse, Clipboard & Primary Selection
// ---------------------------------------------------------------------------

void DisplayServerWayland::_mouse_update_mode()
{
	DisplayServerEnums::MouseMode wanted_mouse_mode =
		mouse_mode_override_enabled ? mouse_mode_override : mouse_mode_base;

	if (wanted_mouse_mode == mouse_mode) {
		return;
	}

	MutexLock mutex_lock(wayland_thread.mutex);

	bool show_cursor = (wanted_mouse_mode == DisplayServerEnums::MOUSE_MODE_VISIBLE ||
						wanted_mouse_mode == DisplayServerEnums::MOUSE_MODE_CONFINED);

	wayland_thread.cursor_set_visible(show_cursor);

	WaylandThread::PointerConstraint constraint = WaylandThread::PointerConstraint::NONE;

	switch (wanted_mouse_mode) {
	case DisplayServerEnums::MOUSE_MODE_CAPTURED: {
		constraint = WaylandThread::PointerConstraint::LOCKED;
	} break;

	case DisplayServerEnums::MOUSE_MODE_CONFINED:
	case DisplayServerEnums::MOUSE_MODE_CONFINED_HIDDEN: {
		constraint = WaylandThread::PointerConstraint::CONFINED;
	} break;

	default: {
	}
	}

	wayland_thread.pointer_set_constraint(constraint);

	mouse_mode = wanted_mouse_mode;
}

void DisplayServerWayland::mouse_set_mode(DisplayServerEnums::MouseMode p_mode)
{
	ERR_FAIL_INDEX(p_mode, DisplayServerEnums::MouseMode::MOUSE_MODE_MAX);
	if (p_mode == mouse_mode_base) {
		return;
	}
	mouse_mode_base = p_mode;
	_mouse_update_mode();
}

DisplayServerEnums::MouseMode DisplayServerWayland::mouse_get_mode() const { return mouse_mode; }

void DisplayServerWayland::mouse_set_mode_override(DisplayServerEnums::MouseMode p_mode)
{
	ERR_FAIL_INDEX(p_mode, DisplayServerEnums::MouseMode::MOUSE_MODE_MAX);
	if (p_mode == mouse_mode_override) {
		return;
	}
	mouse_mode_override = p_mode;
	_mouse_update_mode();
}

DisplayServerEnums::MouseMode DisplayServerWayland::mouse_get_mode_override() const
{
	return mouse_mode_override;
}

void DisplayServerWayland::mouse_set_mode_override_enabled(bool p_override_enabled)
{
	if (p_override_enabled == mouse_mode_override_enabled) {
		return;
	}
	mouse_mode_override_enabled = p_override_enabled;
	_mouse_update_mode();
}

bool DisplayServerWayland::mouse_is_mode_override_enabled() const
{
	return mouse_mode_override_enabled;
}

void DisplayServerWayland::warp_mouse(const Point2i& p_to)
{
	MutexLock mutex_lock(wayland_thread.mutex);
	wayland_thread.pointer_warp(p_to);
}

Point2i DisplayServerWayland::mouse_get_position() const
{
	MutexLock mutex_lock(wayland_thread.mutex);

	return mouse_pos;
}

uint32_t DisplayServerWayland::mouse_get_button_state() const
{
	MutexLock mutex_lock(wayland_thread.mutex);
	return (uint32_t)wayland_thread.pointer_get_button_mask();
}

void DisplayServerWayland::clipboard_set(const String& p_text)
{
	MutexLock mutex_lock(wayland_thread.mutex);

	wayland_thread.selection_set_text(p_text);
}

String DisplayServerWayland::clipboard_get() const
{
	MutexLock mutex_lock(wayland_thread.mutex);

	Vector<uint8_t> data;

	const String text_mimes[] = {
		"text/plain;charset=utf-8",
		"text/plain",
	};

	for (String mime : text_mimes) {
		if (wayland_thread.selection_has_mime(mime)) {
			print_verbose(vformat("Selecting media type \"%s\" from offered types.", mime));
			data = wayland_thread.selection_get_mime(mime);
			break;
		}
	}

	return String::utf8((const char*)data.ptr(), data.size());
}

Ref<Image> DisplayServerWayland::clipboard_get_image() const
{
	MutexLock mutex_lock(wayland_thread.mutex);

	Ref<Image> image;
	image.instantiate();

	Error err = OK;

	if (wayland_thread.selection_has_mime("image/png")) {
		err = image->load_png_from_buffer(wayland_thread.selection_get_mime("image/png"));
	}
	else if (wayland_thread.selection_has_mime("image/jpeg")) {
		err = image->load_jpg_from_buffer(wayland_thread.selection_get_mime("image/jpeg"));
	}
	else if (wayland_thread.selection_has_mime("image/webp")) {
		err = image->load_webp_from_buffer(wayland_thread.selection_get_mime("image/webp"));
	}
	else if (wayland_thread.selection_has_mime("image/svg+xml")) {
		err = image->load_svg_from_buffer(wayland_thread.selection_get_mime("image/svg+xml"));
	}
	else if (wayland_thread.selection_has_mime("image/bmp")) {
		err = image->load_bmp_from_buffer(wayland_thread.selection_get_mime("image/bmp"));
	}
	else if (wayland_thread.selection_has_mime("image/x-tga")) {
		err = image->load_tga_from_buffer(wayland_thread.selection_get_mime("image/x-tga"));
	}
	else if (wayland_thread.selection_has_mime("image/x-targa")) {
		err = image->load_tga_from_buffer(wayland_thread.selection_get_mime("image/x-targa"));
	}
	else if (wayland_thread.selection_has_mime("image/ktx")) {
		err = image->load_ktx_from_buffer(wayland_thread.selection_get_mime("image/ktx"));
	}
	else if (wayland_thread.selection_has_mime("image/x-exr")) {
		err = image->load_exr_from_buffer(wayland_thread.selection_get_mime("image/x-exr"));
	}

	ERR_FAIL_COND_V(err != OK, Ref<Image>());

	return image;
}

bool DisplayServerWayland::clipboard_has_image() const
{
	MutexLock mutex_lock(wayland_thread.mutex);

	return wayland_thread.selection_has_mime("image/png") ||
		   wayland_thread.selection_has_mime("image/jpeg") ||
		   wayland_thread.selection_has_mime("image/webp") ||
		   wayland_thread.selection_has_mime("image/svg+xml") ||
		   wayland_thread.selection_has_mime("image/bmp") ||
		   wayland_thread.selection_has_mime("image/x-tga") ||
		   wayland_thread.selection_has_mime("image/x-targa") ||
		   wayland_thread.selection_has_mime("image/ktx") ||
		   wayland_thread.selection_has_mime("image/x-exr");
}

void DisplayServerWayland::clipboard_set_primary(const String& p_text)
{
	MutexLock mutex_lock(wayland_thread.mutex);

	wayland_thread.primary_set_text(p_text);
}

String DisplayServerWayland::clipboard_get_primary() const
{
	MutexLock mutex_lock(wayland_thread.mutex);

	Vector<uint8_t> data;

	const String text_mimes[] = {
		"text/plain;charset=utf-8",
		"text/plain",
	};

	for (String mime : text_mimes) {
		if (wayland_thread.primary_has_mime(mime)) {
			print_verbose(vformat("Selecting media type \"%s\" from offered types.", mime));
			data = wayland_thread.primary_get_mime(mime);
			break;
		}
	}

	return String::utf8((const char*)data.ptr(), data.size());
}

// ---------------------------------------------------------------------------
// Screen & Monitor Management
// ---------------------------------------------------------------------------

int DisplayServerWayland::get_screen_count() const
{
	MutexLock mutex_lock(wayland_thread.mutex);
	return wayland_thread.get_screen_count();
}

int DisplayServerWayland::get_primary_screen() const { return 0; }

Point2i DisplayServerWayland::screen_get_position(int p_screen) const
{
	MutexLock mutex_lock(wayland_thread.mutex);

	p_screen = _get_screen_index(p_screen);
	int screen_count = get_screen_count();
	ERR_FAIL_INDEX_V(p_screen, screen_count, Point2i());

	return tuple_get<0>(wayland_thread.screen_get_data(p_screen));
}

Size2i DisplayServerWayland::screen_get_size(int p_screen) const
{
	MutexLock mutex_lock(wayland_thread.mutex);

	p_screen = _get_screen_index(p_screen);
	int screen_count = get_screen_count();
	ERR_FAIL_INDEX_V(p_screen, screen_count, Size2i());

	return tuple_get<3>(wayland_thread.screen_get_data(p_screen));
}

Rect2i DisplayServerWayland::screen_get_usable_rect(int p_screen) const
{
	p_screen = _get_screen_index(p_screen);
	int screen_count = get_screen_count();
	ERR_FAIL_INDEX_V(p_screen, screen_count, Rect2i());

	return Rect2i(screen_get_position(p_screen), screen_get_size(p_screen));
}

int DisplayServerWayland::screen_get_dpi(int p_screen) const
{
	MutexLock mutex_lock(wayland_thread.mutex);

	p_screen = _get_screen_index(p_screen);
	int screen_count = get_screen_count();
	ERR_FAIL_INDEX_V(p_screen, screen_count, 96);

	const WaylandThread::ScreenData& data = wayland_thread.screen_get_data(p_screen);

	int width_mm = tuple_get<4>(data).width;
	int height_mm = tuple_get<4>(data).height;

	double xdpi = (width_mm ? tuple_get<3>(data).width / (double)width_mm * 25.4 : 0);
	double ydpi = (height_mm ? tuple_get<3>(data).height / (double)height_mm * 25.4 : 0);

	if (xdpi || ydpi) {
		return (xdpi + ydpi) / (xdpi && ydpi ? 2 : 1);
	}

	return 96;
}

float DisplayServerWayland::screen_get_scale(int p_screen) const
{
	MutexLock mutex_lock(wayland_thread.mutex);

	if (p_screen == DisplayServerEnums::SCREEN_OF_MAIN_WINDOW) {
		struct wl_surface* wl_surface =
			wayland_thread.window_get_wl_surface(DisplayServerEnums::MAIN_WINDOW_ID);
		WaylandThread::WindowState* ws = wayland_thread.wl_surface_get_window_state(wl_surface);

		return wayland_thread.window_state_get_scale_factor(ws);
	}

	p_screen = _get_screen_index(p_screen);
	int screen_count = get_screen_count();
	ERR_FAIL_INDEX_V(p_screen, screen_count, 1.0f);

	return tuple_get<6>(wayland_thread.screen_get_data(p_screen));
}

float DisplayServerWayland::screen_get_refresh_rate(int p_screen) const
{
	MutexLock mutex_lock(wayland_thread.mutex);

	p_screen = _get_screen_index(p_screen);
	int screen_count = get_screen_count();
	ERR_FAIL_INDEX_V(p_screen, screen_count, SCREEN_REFRESH_RATE_FALLBACK);

	return tuple_get<5>(wayland_thread.screen_get_data(p_screen));
}

bool DisplayServerWayland::is_touchscreen_available() const
{
	MutexLock mutex_lock(wayland_thread.mutex);

	return wayland_thread.input_has_touch() ||
		   (Input::is_initialized() && Input::is_emulating_touch_from_mouse());
}

void DisplayServerWayland::screen_set_keep_on(bool p_enable)
{
	MutexLock mutex_lock(wayland_thread.mutex);

	if (screen_is_kept_on() == p_enable) {
		return;
	}

	wayland_thread.window_set_idle_inhibition(DisplayServerEnums::MAIN_WINDOW_ID, p_enable);

#ifdef DBUS_ENABLED
	if (portal_desktop && portal_desktop->is_inhibit_supported()) {
		if (p_enable) {
			DisplayServerEnums::WindowID window_id = DisplayServerEnums::MAIN_WINDOW_ID;
			WaylandThread::WindowState* ws = wayland_thread.wl_surface_get_window_state(
				wayland_thread.window_get_wl_surface(window_id));
			screensaver_inhibited = portal_desktop->inhibit(ws ? ws->exported_handle : String());
		}
		else {
			portal_desktop->uninhibit();
			screensaver_inhibited = false;
		}
	}
#endif
}

bool DisplayServerWayland::screen_is_kept_on() const
{
#ifdef DBUS_ENABLED
	return wayland_thread.window_get_idle_inhibition(DisplayServerEnums::MAIN_WINDOW_ID) ||
		   screensaver_inhibited;
#else
	return wayland_thread.window_get_idle_inhibition(DisplayServerEnums::MAIN_WINDOW_ID);
#endif
}

// ---------------------------------------------------------------------------
// Window Management, IME, VSync & HDR Output
// ---------------------------------------------------------------------------

Vector<DisplayServerEnums::WindowID> DisplayServerWayland::get_window_list() const
{
	MutexLock mutex_lock(wayland_thread.mutex);

	Vector<int> ret;
	for (const KeyValue<DisplayServerEnums::WindowID, WindowData>& E : windows) {
		ret.push_back(E.key);
	}
	return ret;
}

DisplayServerEnums::WindowID DisplayServerWayland::create_sub_window(
	DisplayServerEnums::WindowMode p_mode, DisplayServerEnums::VSyncMode p_vsync_mode,
	uint32_t p_flags, const Rect2i& p_rect, bool p_exclusive,
	DisplayServerEnums::WindowID p_transient_parent)
{
	DisplayServerEnums::WindowID id = ++window_id_counter;
	WindowData& wd = windows[id];

	wd.id = id;
	wd.mode = p_mode;
	wd.flags = p_flags;
	wd.vsync_mode = p_vsync_mode;

	if (!AccessibilityServer::window_create(wd.id, nullptr)) {
		if (OS::is_stdout_verbose()) {
			ERR_PRINT("Can't create an accessibility adapter for window, accessibility support "
					  "disabled!");
		}
	}

	wd.rect = p_rect;
	wd.title = "Voltaire";
	wd.parent_id = p_transient_parent;
	return id;
}

void DisplayServerWayland::show_window(DisplayServerEnums::WindowID p_window_id)
{
	MutexLock mutex_lock(wayland_thread.mutex);

	ERR_FAIL_COND(!windows.has(p_window_id));

	WindowData& wd = windows[p_window_id];

	if (!wd.created) {
		DEBUG_LOG_WAYLAND(vformat("Showing window %d", p_window_id));
		DisplayServerEnums::WindowMode setup_mode = wd.mode;

		DisplayServerEnums::WindowID root_id = wd.id;
		while (root_id != DisplayServerEnums::INVALID_WINDOW_ID &&
			   window_get_flag(DisplayServerEnums::WINDOW_FLAG_POPUP_WM_HINT, root_id)) {
			root_id = windows[root_id].parent_id;
		}
		ERR_FAIL_COND(root_id == DisplayServerEnums::INVALID_WINDOW_ID);

		wd.root_id = root_id;

		if (!window_get_flag(DisplayServerEnums::WINDOW_FLAG_POPUP_WM_HINT, p_window_id)) {
			wd.rect.position = Point2i();

			DEBUG_LOG_WAYLAND(vformat("Creating regular window of size %s", wd.rect.size));
			wayland_thread.window_create(p_window_id, wd.rect.size, wd.parent_id);
			wayland_thread.window_set_min_size(p_window_id, wd.min_size);
			wayland_thread.window_set_max_size(p_window_id, wd.max_size);
			wayland_thread.window_set_app_id(p_window_id, _get_app_id_from_context(context));
			wayland_thread.window_set_borderless(p_window_id,
				window_get_flag(DisplayServerEnums::WINDOW_FLAG_BORDERLESS, p_window_id));
		}
		else {
			DEBUG_LOG_WAYLAND("Making popup window.");

			windows[root_id].popup_stack.push_back(p_window_id);

			if (window_get_flag(DisplayServerEnums::WINDOW_FLAG_POPUP, p_window_id)) {
				popup_menu_list.push_back(p_window_id);
			}

			wayland_thread.window_create_popup(p_window_id, wd.parent_id, wd.rect);
		}

		wd.created = true;

		bool ready = wayland_thread.window_wait_ready(p_window_id, WINDOW_READY_TIMEOUT_MS);
		if (!ready) {
			ERR_PRINT(vformat("Could not create window %d: timeout.", p_window_id));
			_send_window_event(DisplayServerEnums::WINDOW_EVENT_FORCE_CLOSE, p_window_id);
			return;
		}

#ifdef RD_ENABLED
		if (rendering_context) {
			union
			{
#ifdef VULKAN_ENABLED
				RenderingContextDriverVulkan::WindowPlatformData vulkan;
#endif
			} wpd;
#ifdef VULKAN_ENABLED
			if (rendering_driver == "vulkan") {
				wpd.vulkan = {};
				struct wl_surface* wls = wayland_thread.window_get_wl_surface(wd.id);
				ERR_FAIL_NULL(wls);
				wpd.vulkan[1] = (uintptr_t)wls;
				wpd.vulkan[0] = (uintptr_t)wayland_thread.get_wl_display();
			}
#endif
			Error err = rendering_context->window_create(wd.id, &wpd);
			ERR_FAIL_COND_MSG(err != OK, vformat("Can't create a %s window", rendering_driver));

			rendering_context->window_set_size(wd.id, wd.rect.size.width, wd.rect.size.height);
			window_set_vsync_mode(wd.vsync_mode, p_window_id);
		}
#endif

#ifdef GLES3_ENABLED
		if (egl_manager) {
			struct wl_surface* wl_surface = wayland_thread.window_get_wl_surface(wd.id);
			ERR_FAIL_NULL(wl_surface);
			wd.wl_egl_window =
				wl_egl_window_create(wl_surface, wd.rect.size.width, wd.rect.size.height);

			Error err = egl_manager->window_create(p_window_id, wayland_thread.get_wl_display(),
				wd.wl_egl_window, wd.rect.size.width, wd.rect.size.height);
			ERR_FAIL_COND_MSG(err == ERR_CANT_CREATE, "Can't show a GLES3 window.");

			window_set_vsync_mode(wd.vsync_mode, p_window_id);
		}
#endif

		wd.visible = true;
		window_set_mode(setup_mode, wd.id);
		wayland_thread.window_set_title(p_window_id, wd.title);
	}
}

void DisplayServerWayland::delete_sub_window(DisplayServerEnums::WindowID p_window_id)
{
	MutexLock mutex_lock(wayland_thread.mutex);

	ERR_FAIL_COND_MSG(
		p_window_id == DisplayServerEnums::MAIN_WINDOW_ID, "Main window can't be deleted");

	_delete_window(p_window_id);
}

DisplayServerEnums::WindowID DisplayServerWayland::window_get_active_popup() const
{
	MutexLock mutex_lock(wayland_thread.mutex);

	if (!popup_menu_list.is_empty()) {
		return popup_menu_list.back()->get();
	}

	return DisplayServerEnums::INVALID_WINDOW_ID;
}

void DisplayServerWayland::window_set_popup_safe_rect(
	DisplayServerEnums::WindowID p_window, const Rect2i& p_rect)
{
	MutexLock mutex_lock(wayland_thread.mutex);

	ERR_FAIL_COND(!windows.has(p_window));

	windows[p_window].safe_rect = p_rect;
}

Rect2i DisplayServerWayland::window_get_popup_safe_rect(DisplayServerEnums::WindowID p_window) const
{
	MutexLock mutex_lock(wayland_thread.mutex);

	ERR_FAIL_COND_V(!windows.has(p_window), Rect2i());

	return windows[p_window].safe_rect;
}

int64_t DisplayServerWayland::window_get_native_handle(
	DisplayServerEnums::HandleType p_handle_type, DisplayServerEnums::WindowID p_window) const
{
	MutexLock mutex_lock(wayland_thread.mutex);

	switch (p_handle_type) {
	case DisplayServerEnums::DISPLAY_HANDLE: {
		return (int64_t)wayland_thread.get_wl_display();
	} break;

	case DisplayServerEnums::WINDOW_HANDLE: {
		return (int64_t)wayland_thread.window_get_wl_surface(p_window);
	} break;

	case DisplayServerEnums::WINDOW_VIEW: {
		return 0;
	} break;

#ifdef GLES3_ENABLED
	case DisplayServerEnums::OPENGL_CONTEXT: {
		if (egl_manager) {
			return (int64_t)egl_manager->get_context(p_window);
		}
		return 0;
	} break;
	case DisplayServerEnums::EGL_DISPLAY: {
		if (egl_manager) {
			return (int64_t)egl_manager->get_display(p_window);
		}
		return 0;
	}
	case DisplayServerEnums::EGL_CONFIG: {
		if (egl_manager) {
			return (int64_t)egl_manager->get_config(p_window);
		}
		return 0;
	}
#endif

	default: {
		return 0;
	} break;
	}
}

DisplayServerEnums::WindowID DisplayServerWayland::get_window_at_screen_position(
	const Point2i& p_position) const
{
	return DisplayServerEnums::MAIN_WINDOW_ID;
}

void DisplayServerWayland::window_set_title(
	const String& p_title, DisplayServerEnums::WindowID p_window_id)
{
	MutexLock mutex_lock(wayland_thread.mutex);

	ERR_FAIL_COND(!windows.has(p_window_id));

	WindowData& wd = windows[p_window_id];

	wd.title = p_title;

	if (wd.created) {
		wayland_thread.window_set_title(p_window_id, wd.title);
	}
}

void DisplayServerWayland::window_set_mouse_passthrough(
	const Vector<Vector2>& p_region, DisplayServerEnums::WindowID p_window_id)
{
}

int DisplayServerWayland::window_get_current_screen(DisplayServerEnums::WindowID p_window_id) const
{
	ERR_FAIL_COND_V(!windows.has(p_window_id), DisplayServerEnums::INVALID_SCREEN);
	return 0;
}

void DisplayServerWayland::window_set_current_screen(
	int p_screen, DisplayServerEnums::WindowID p_window_id)
{
}

Point2i DisplayServerWayland::window_get_position(DisplayServerEnums::WindowID p_window_id) const
{
	MutexLock mutex_lock(wayland_thread.mutex);

	return windows[p_window_id].rect.position;
}

Point2i DisplayServerWayland::window_get_position_with_decorations(
	DisplayServerEnums::WindowID p_window_id) const
{
	MutexLock mutex_lock(wayland_thread.mutex);

	return windows[p_window_id].rect.position;
}

void DisplayServerWayland::window_set_position(
	const Point2i& p_position, DisplayServerEnums::WindowID p_window_id)
{
}

void DisplayServerWayland::window_set_max_size(
	const Size2i p_size, DisplayServerEnums::WindowID p_window_id)
{
	MutexLock mutex_lock(wayland_thread.mutex);

	DEBUG_LOG_WAYLAND(vformat("window max size set to %s", p_size));

	if (p_size.x < 0 || p_size.y < 0) {
		ERR_FAIL_MSG("Maximum window size can't be negative!");
	}

	ERR_FAIL_COND(!windows.has(p_window_id));
	WindowData& wd = windows[p_window_id];

	if ((p_size != Size2i()) && ((p_size.x < wd.min_size.x) || (p_size.y < wd.min_size.y))) {
		ERR_PRINT("Maximum window size can't be smaller than minimum window size!");
		return;
	}

	wd.max_size = p_size;

	if (wd.created) {
		wayland_thread.window_set_max_size(p_window_id, p_size);
	}
}

Size2i DisplayServerWayland::window_get_max_size(DisplayServerEnums::WindowID p_window_id) const
{
	MutexLock mutex_lock(wayland_thread.mutex);

	ERR_FAIL_COND_V(!windows.has(p_window_id), Size2i());
	return windows[p_window_id].max_size;
}

void DisplayServerWayland::gl_window_make_current(DisplayServerEnums::WindowID p_window_id)
{
#ifdef GLES3_ENABLED
	if (egl_manager) {
		egl_manager->window_make_current(p_window_id);
	}
#endif
}

void DisplayServerWayland::window_set_transient(
	DisplayServerEnums::WindowID p_window_id, DisplayServerEnums::WindowID p_parent)
{
	MutexLock mutex_lock(wayland_thread.mutex);

	ERR_FAIL_COND(!windows.has(p_window_id));
	WindowData& wd = windows[p_window_id];

	ERR_FAIL_COND(wd.parent_id == p_parent);

	if (p_parent != DisplayServerEnums::INVALID_WINDOW_ID) {
		ERR_FAIL_COND(!windows.has(p_parent));
		ERR_FAIL_COND_MSG(wd.parent_id != DisplayServerEnums::INVALID_WINDOW_ID,
			"Window already has a transient parent");
		wd.parent_id = p_parent;

		if (wd.created) {
			wayland_thread.window_set_parent(p_window_id, p_parent);
		}
	}
}

void DisplayServerWayland::window_set_min_size(
	const Size2i p_size, DisplayServerEnums::WindowID p_window_id)
{
	MutexLock mutex_lock(wayland_thread.mutex);

	DEBUG_LOG_WAYLAND(vformat("window minsize set to %s", p_size));

	ERR_FAIL_COND(!windows.has(p_window_id));
	WindowData& wd = windows[p_window_id];

	if (p_size.x < 0 || p_size.y < 0) {
		ERR_FAIL_MSG("Minimum window size can't be negative!");
	}

	if ((p_size != Size2i()) && (wd.max_size != Size2i()) &&
		((p_size.x > wd.max_size.x) || (p_size.y > wd.max_size.y))) {
		ERR_PRINT("Minimum window size can't be larger than maximum window size!");
		return;
	}

	wd.min_size = p_size;

	if (wd.created) {
		wayland_thread.window_set_min_size(p_window_id, p_size);
	}
}

Size2i DisplayServerWayland::window_get_min_size(DisplayServerEnums::WindowID p_window_id) const
{
	MutexLock mutex_lock(wayland_thread.mutex);

	ERR_FAIL_COND_V(!windows.has(p_window_id), Size2i());
	return windows[p_window_id].min_size;
}

void DisplayServerWayland::window_set_size(
	const Size2i p_size, DisplayServerEnums::WindowID p_window_id)
{
	MutexLock mutex_lock(wayland_thread.mutex);

	ERR_FAIL_COND(!windows.has(p_window_id));
	WindowData& wd = windows[p_window_id];

	if (wd.rect.size == p_size) {
		return;
	}

	Size2i new_size = p_size.maxi(1);

	if (wd.created) {
		new_size = wayland_thread.window_set_size(p_window_id, p_size);
	}

	_update_window_rect(Rect2i(wd.rect.position, new_size), p_window_id);
}

Size2i DisplayServerWayland::window_get_size(DisplayServerEnums::WindowID p_window_id) const
{
	MutexLock mutex_lock(wayland_thread.mutex);

	ERR_FAIL_COND_V(!windows.has(p_window_id), Size2i());
	return windows[p_window_id].rect.size;
}

Size2i DisplayServerWayland::window_get_size_with_decorations(
	DisplayServerEnums::WindowID p_window_id) const
{
	MutexLock mutex_lock(wayland_thread.mutex);

	ERR_FAIL_COND_V(!windows.has(p_window_id), Size2i());
	return windows[p_window_id].rect.size;
}

float DisplayServerWayland::window_get_scale(DisplayServerEnums::WindowID p_window_id) const
{
	MutexLock mutex_lock(wayland_thread.mutex);

	const WaylandThread::WindowState* ws = wayland_thread.window_get_state(p_window_id);
	ERR_FAIL_NULL_V(ws, 1);

	return wayland_thread.window_state_get_scale_factor(ws);
}

void DisplayServerWayland::window_set_mode(
	DisplayServerEnums::WindowMode p_mode, DisplayServerEnums::WindowID p_window_id)
{
	MutexLock mutex_lock(wayland_thread.mutex);

	ERR_FAIL_COND(!windows.has(p_window_id));
	WindowData& wd = windows[p_window_id];

	if (!wd.created) {
		return;
	}

	wayland_thread.window_try_set_mode(p_window_id, p_mode);
}

void DisplayServerWayland::window_set_icon(
	const Ref<Image>& p_icon, DisplayServerEnums::WindowID p_window_id)
{
	MutexLock mutex_lock(wayland_thread.mutex);

	ERR_FAIL_COND(!windows.has(p_window_id));
	wayland_thread.set_icon(p_icon, p_window_id);
}

DisplayServerEnums::WindowMode DisplayServerWayland::window_get_mode(
	DisplayServerEnums::WindowID p_window_id) const
{
	MutexLock mutex_lock(wayland_thread.mutex);

	ERR_FAIL_COND_V(!windows.has(p_window_id), DisplayServerEnums::WINDOW_MODE_WINDOWED);
	const WindowData& wd = windows[p_window_id];

	if (!wd.created) {
		return DisplayServerEnums::WINDOW_MODE_WINDOWED;
	}

	return wayland_thread.window_get_mode(p_window_id);
}

bool DisplayServerWayland::window_is_maximize_allowed(
	DisplayServerEnums::WindowID p_window_id) const
{
	MutexLock mutex_lock(wayland_thread.mutex);

	return wayland_thread.window_can_set_mode(
		p_window_id, DisplayServerEnums::WINDOW_MODE_MAXIMIZED);
}

void DisplayServerWayland::window_set_flag(DisplayServerEnums::WindowFlags p_flag, bool p_enabled,
	DisplayServerEnums::WindowID p_window_id)
{
	MutexLock mutex_lock(wayland_thread.mutex);

	ERR_FAIL_COND(!windows.has(p_window_id));
	WindowData& wd = windows[p_window_id];

	DEBUG_LOG_WAYLAND(vformat("Window set flag %d", p_flag));

	switch (p_flag) {
	case DisplayServerEnums::WINDOW_FLAG_BORDERLESS: {
		wayland_thread.window_set_borderless(p_window_id, p_enabled);
	} break;

	case DisplayServerEnums::WINDOW_FLAG_POPUP: {
		ERR_FAIL_COND_MSG(
			p_window_id == DisplayServerEnums::MAIN_WINDOW_ID, "Main window can't be popup.");
		ERR_FAIL_COND_MSG(
			wd.created && (wd.flags & DisplayServerEnums::WINDOW_FLAG_POPUP_BIT) != p_enabled,
			"Popup flag can't changed while window is opened.");
	} break;

	case DisplayServerEnums::WINDOW_FLAG_POPUP_WM_HINT: {
		ERR_FAIL_COND_MSG(p_window_id == DisplayServerEnums::MAIN_WINDOW_ID,
			"Main window can't have popup hint.");
		ERR_FAIL_COND_MSG(
			wd.created &&
				(wd.flags & DisplayServerEnums::WINDOW_FLAG_POPUP_WM_HINT_BIT) != p_enabled,
			"Popup hint can't changed while window is opened.");
	} break;

	case DisplayServerEnums::WINDOW_FLAG_MOUSE_PASSTHROUGH:
	default: {
	}
	}

	if (p_enabled) {
		wd.flags |= 1 << p_flag;
	}
	else {
		wd.flags &= ~(1 << p_flag);
	}
}

bool DisplayServerWayland::window_get_flag(
	DisplayServerEnums::WindowFlags p_flag, DisplayServerEnums::WindowID p_window_id) const
{
	MutexLock mutex_lock(wayland_thread.mutex);

	ERR_FAIL_COND_V(!windows.has(p_window_id), false);
	return windows[p_window_id].flags & (1 << p_flag);
}

void DisplayServerWayland::window_request_attention(DisplayServerEnums::WindowID p_window_id)
{
	MutexLock mutex_lock(wayland_thread.mutex);

	DEBUG_LOG_WAYLAND("Requested attention.");

	wayland_thread.window_request_attention(p_window_id);
}

void DisplayServerWayland::window_move_to_foreground(DisplayServerEnums::WindowID p_window_id)
{
	MutexLock mutex_lock(wayland_thread.mutex);
	wayland_thread.window_request_attention(p_window_id);
}

bool DisplayServerWayland::window_is_focused(DisplayServerEnums::WindowID p_window_id) const
{
	MutexLock mutex_lock(wayland_thread.mutex);

	return wayland_thread.pointer_get_pointed_window_id() == p_window_id;
}

bool DisplayServerWayland::window_can_draw(DisplayServerEnums::WindowID p_window_id) const
{
	MutexLock mutex_lock(wayland_thread.mutex);

	if (!wayland_thread.window_is_ready(p_window_id)) {
		return false;
	}

	uint64_t last_frame_time = wayland_thread.window_get_last_frame_time(p_window_id);
	if (last_frame_time == 0) {
		return true;
	}

	uint64_t time_since_frame = OS::get_ticks_usec() - last_frame_time;

	if (time_since_frame > WAYLAND_MAX_FRAME_TIME_US) {
		return false;
	}

	if (wayland_thread.window_is_suspended(p_window_id)) {
		return false;
	}

	return suspend_state == SuspendState::NONE;
}

bool DisplayServerWayland::can_any_window_draw() const
{
	for (const KeyValue<DisplayServerEnums::WindowID, WindowData>& E : windows) {
		if (window_can_draw(E.key)) {
			return true;
		}
	}
	return false;
}

void DisplayServerWayland::window_set_ime_active(
	const bool p_active, DisplayServerEnums::WindowID p_window_id)
{
	MutexLock mutex_lock(wayland_thread.mutex);

	wayland_thread.window_set_ime_active(p_active, p_window_id);
}

void DisplayServerWayland::window_set_ime_position(
	const Point2i& p_pos, DisplayServerEnums::WindowID p_window_id)
{
	MutexLock mutex_lock(wayland_thread.mutex);

	wayland_thread.window_set_ime_position(p_pos, p_window_id);
}

int DisplayServerWayland::accessibility_should_increase_contrast() const
{
#ifdef DBUS_ENABLED
	if (!portal_desktop) {
		return -1;
	}
	return portal_desktop->get_high_contrast();
#endif
	return -1;
}

int DisplayServerWayland::accessibility_screen_reader_active() const
{
#ifdef DBUS_ENABLED
	if (atspi_monitor && atspi_monitor->is_supported()) {
		return atspi_monitor->is_active();
	}
#endif
	return -1;
}

Point2i DisplayServerWayland::ime_get_selection() const { return ime_selection; }

String DisplayServerWayland::ime_get_text() const { return ime_text; }

void DisplayServerWayland::window_set_vsync_mode(
	DisplayServerEnums::VSyncMode p_vsync_mode, DisplayServerEnums::WindowID p_window_id)
{
	MutexLock mutex_lock(wayland_thread.mutex);

	WindowData& wd = windows[p_window_id];

#ifdef RD_ENABLED
	if (rendering_context) {
		rendering_context->window_set_vsync_mode(p_window_id, p_vsync_mode);

		wd.emulate_vsync = (!wayland_thread.is_fifo_available() &&
							rendering_context->window_get_vsync_mode(p_window_id) ==
								DisplayServerEnums::VSYNC_ENABLED);

		if (wd.emulate_vsync) {
			print_verbose("VSYNC: manually throttling frames using MAILBOX.");
			rendering_context->window_set_vsync_mode(
				p_window_id, DisplayServerEnums::VSYNC_MAILBOX);
		}
	}
#endif

#ifdef GLES3_ENABLED
	if (egl_manager) {
		egl_manager->set_use_vsync(p_vsync_mode != DisplayServerEnums::VSYNC_DISABLED);

		wd.emulate_vsync = egl_manager->is_using_vsync();

		if (wd.emulate_vsync) {
			print_verbose("VSYNC: manually throttling frames with swap delay 0.");
			egl_manager->set_use_vsync(false);
		}
	}
#endif
}

DisplayServerEnums::VSyncMode DisplayServerWayland::window_get_vsync_mode(
	DisplayServerEnums::WindowID p_window_id) const
{
	const WindowData& wd = windows[p_window_id];
	if (wd.emulate_vsync) {
		return DisplayServerEnums::VSYNC_ENABLED;
	}

#ifdef VULKAN_ENABLED
	if (rendering_context) {
		return rendering_context->window_get_vsync_mode(p_window_id);
	}
#endif

#ifdef GLES3_ENABLED
	if (egl_manager) {
		return egl_manager->is_using_vsync() ? DisplayServerEnums::VSYNC_ENABLED
											 : DisplayServerEnums::VSYNC_DISABLED;
	}
#endif

	return DisplayServerEnums::VSYNC_ENABLED;
}

void DisplayServerWayland::window_start_drag(DisplayServerEnums::WindowID p_window)
{
	MutexLock mutex_lock(wayland_thread.mutex);

	wayland_thread.window_start_drag(p_window);
}

void DisplayServerWayland::window_start_resize(
	DisplayServerEnums::WindowResizeEdge p_edge, DisplayServerEnums::WindowID p_window)
{
	MutexLock mutex_lock(wayland_thread.mutex);

	ERR_FAIL_INDEX(int(p_edge), DisplayServerEnums::WINDOW_EDGE_MAX);
	wayland_thread.window_start_resize(p_edge, p_window);
}

void DisplayServerWayland::_window_update_hdr_state(WindowData& p_window)
{
#if defined(RD_ENABLED)
	if (rendering_context) {
		DisplayServerEnums::WindowID window_id = p_window.id;
		bool hdr_preferred = p_window.color_profile.second.second.first >
							 p_window.color_profile.second.second.second;
		bool hdr_desired = wayland_thread.supports_hdr() && hdr_preferred && p_window.hdr_requested;

		if (rendering_context->window_get_hdr_output_enabled(window_id) != hdr_desired) {
			rendering_context->window_set_hdr_output_enabled(window_id, hdr_desired);
			_send_window_event(
				DisplayServerEnums::WINDOW_EVENT_OUTPUT_MAX_LINEAR_VALUE_CHANGED, window_id);
		}

		if (hdr_desired) {
			rendering_context->window_set_hdr_output_max_luminance(
				window_id, p_window.color_profile.second.second.first);
			rendering_context->window_set_hdr_output_reference_luminance(
				window_id, p_window.color_profile.second.second.second);
			rendering_context->window_set_hdr_output_linear_luminance_scale(
				window_id, p_window.color_profile.second.second.first);

			p_window.color_profile.first.first = WP_COLOR_MANAGER_V1_PRIMARIES_SRGB;
			p_window.color_profile.first.second =
				WP_COLOR_MANAGER_V1_TRANSFER_FUNCTION_EXT_LINEAR;
		}
		else {
			p_window.color_profile.first.first = WP_COLOR_MANAGER_V1_PRIMARIES_SRGB;
			p_window.color_profile.first.second =
				WP_COLOR_MANAGER_V1_TRANSFER_FUNCTION_GAMMA22;
		}

		if (p_window.visible) {
			MutexLock mutex_lock(wayland_thread.mutex);
			wayland_thread.window_set_color_profile(window_id, p_window.color_profile);
		}
	}
#endif
}

bool DisplayServerWayland::window_is_hdr_output_supported(
	DisplayServerEnums::WindowID p_window_id) const
{
	return false;
}

void DisplayServerWayland::window_request_hdr_output(
	const bool p_enabled, DisplayServerEnums::WindowID p_window_id)
{
}

bool DisplayServerWayland::window_is_hdr_output_requested(
	DisplayServerEnums::WindowID p_window_id) const
{
	ERR_FAIL_COND_V(!windows.has(p_window_id), false);
	const WindowData& wd = windows[p_window_id];
	return wd.hdr_requested;
}

bool DisplayServerWayland::window_is_hdr_output_enabled(
	DisplayServerEnums::WindowID p_window_id) const
{
	ERR_FAIL_COND_V(!windows.has(p_window_id), false);
#if defined(RD_ENABLED)
	if (rendering_context) {
		return rendering_context->window_get_hdr_output_enabled(p_window_id);
	}
#endif
	return false;
}

void DisplayServerWayland::window_set_hdr_output_reference_luminance(
	const float p_reference_luminance, DisplayServerEnums::WindowID p_window_id)
{
	ERR_FAIL_COND(!windows.has(p_window_id));
	if (p_reference_luminance >= 0.0f) {
		ERR_PRINT_ONCE("Manually setting reference white luminance is not supported on Linux "
					   "devices, as they provide a user-facing brightness setting that directly "
					   "controls reference white luminance.");
	}
}

float DisplayServerWayland::window_get_hdr_output_reference_luminance(
	DisplayServerEnums::WindowID p_window_id) const
{
	return -1.0;
}

float DisplayServerWayland::window_get_hdr_output_current_reference_luminance(
	DisplayServerEnums::WindowID p_window_id) const
{
	ERR_FAIL_COND_V(!windows.has(p_window_id), 0.0);
#if defined(RD_ENABLED)
	if (rendering_context) {
		return rendering_context->window_get_hdr_output_reference_luminance(p_window_id);
	}
#endif
	return 0.0f;
}

void DisplayServerWayland::window_set_hdr_output_max_luminance(
	const float p_max_luminance, DisplayServerEnums::WindowID p_window_id)
{
	ERR_FAIL_COND(!windows.has(p_window_id));
	if (p_max_luminance >= 0.0f) {
		ERR_PRINT_ONCE("Manually setting max luminance is not supported on Linux devices as they "
					   "provide a built-in method of calibrating max luminance without the need "
					   "for additional apps or tools.");
	}
}

float DisplayServerWayland::window_get_hdr_output_max_luminance(
	DisplayServerEnums::WindowID p_window_id) const
{
	return -1.0;
}

float DisplayServerWayland::window_get_hdr_output_current_max_luminance(
	DisplayServerEnums::WindowID p_window_id) const
{
	ERR_FAIL_COND_V(!windows.has(p_window_id), 0.0);
#if defined(RD_ENABLED)
	if (rendering_context) {
		return rendering_context->window_get_hdr_output_max_luminance(p_window_id);
	}
#endif
	return 0.0f;
}

float DisplayServerWayland::window_get_output_max_linear_value(
	DisplayServerEnums::WindowID p_window_id) const
{
	ERR_FAIL_COND_V(!windows.has(p_window_id), 1.0);
#if defined(RD_ENABLED)
	if (rendering_context) {
		return rendering_context->window_get_output_max_linear_value(p_window_id);
	}
#endif

	return 1.0f;
}

// ---------------------------------------------------------------------------
// Cursor, Process Embedding, XKB Keyboard & Event Processing
// ---------------------------------------------------------------------------

void DisplayServerWayland::cursor_set_shape(DisplayServerEnums::CursorShape p_shape)
{
	ERR_FAIL_INDEX(p_shape, DisplayServerEnums::CURSOR_MAX);

	MutexLock mutex_lock(wayland_thread.mutex);

	if (p_shape == cursor_shape) {
		return;
	}

	cursor_shape = p_shape;

	if (mouse_mode != DisplayServerEnums::MOUSE_MODE_VISIBLE &&
		mouse_mode != DisplayServerEnums::MOUSE_MODE_CONFINED) {
		return;
	}

	wayland_thread.cursor_set_shape(p_shape);
}

DisplayServerEnums::CursorShape DisplayServerWayland::cursor_get_shape() const
{
	MutexLock mutex_lock(wayland_thread.mutex);

	return cursor_shape;
}

void DisplayServerWayland::cursor_set_custom_image(const Ref<Resource>& p_cursor,
	DisplayServerEnums::CursorShape p_shape, const Vector2& p_hotspot)
{
	MutexLock mutex_lock(wayland_thread.mutex);

	if (p_cursor.is_valid()) {
		HashMap<DisplayServerEnums::CursorShape, CustomCursor>::Iterator cursor_c =
			custom_cursors.find(p_shape);

		if (cursor_c) {
			if (cursor_c->value.first == p_cursor && cursor_c->value.second == p_hotspot) {
				wayland_thread.cursor_set_shape(p_shape);
				return;
			}

			custom_cursors.erase(p_shape);
			wayland_thread.cursor_shape_clear_custom_image(p_shape);
		}

		Ref<Image> image = _get_cursor_image_from_resource(p_cursor, p_hotspot);
		ERR_FAIL_COND(image.is_null());

		custom_cursors[p_shape] = CustomCursor(p_cursor, p_hotspot);

		wayland_thread.cursor_shape_set_custom_image(p_shape, image, p_hotspot);

		wayland_thread.cursor_set_shape(p_shape);
	}
	else {
		wayland_thread.cursor_shape_clear_custom_image(p_shape);

		if (cursor_shape == p_shape) {
			wayland_thread.cursor_set_shape(p_shape);
		}

		if (custom_cursors.has(p_shape)) {
			custom_cursors.erase(p_shape);
		}
	}
}

bool DisplayServerWayland::get_swap_cancel_ok() { return swap_cancel_ok; }

Error DisplayServerWayland::embed_process(DisplayServerEnums::WindowID p_window, ProcessID p_pid,
	const Rect2i& p_rect, bool p_visible, bool p_grab_focus)
{
	MutexLock mutex_lock(wayland_thread.mutex);

	struct godot_embedding_compositor* ec = wayland_thread.get_embedding_compositor();
	ERR_FAIL_NULL_V_MSG(ec, ERR_BUG, "Missing embedded compositor interface");

	WaylandThread::EmbeddingCompositorState* ecs =
		WaylandThread::godot_embedding_compositor_get_state(ec);
	ERR_FAIL_NULL_V(ecs, ERR_BUG);

	if (!tuple_get<1>(*ecs).has(p_pid)) {
		return ERR_DOES_NOT_EXIST;
	}

	struct godot_embedded_client* embedded_client = tuple_get<1>(*ecs)[p_pid];
	WaylandThread::EmbeddedClientState* client_data =
		(WaylandThread::EmbeddedClientState*)godot_embedded_client_get_user_data(embedded_client);
	ERR_FAIL_NULL_V(client_data, ERR_BUG);

	if (p_grab_focus) {
		godot_embedded_client_focus_window(embedded_client);
	}

	if (p_visible) {
		WaylandThread::WindowState* ws = wayland_thread.window_get_state(p_window);
		ERR_FAIL_NULL_V(ws, ERR_BUG);

		struct xdg_toplevel* toplevel = ws->xdg_toplevel;
#ifdef LIBDECOR_ENABLED
		if (toplevel == nullptr && ws->libdecor_frame) {
			toplevel = libdecor_frame_get_xdg_toplevel(ws->libdecor_frame);
		}
#endif

		ERR_FAIL_NULL_V(toplevel, ERR_CANT_CREATE);

		godot_embedded_client_set_embedded_window_parent(embedded_client, toplevel);

		double window_scale = WaylandThread::window_state_get_scale_factor(ws);

		Rect2i scaled_rect = p_rect;
		scaled_rect.position =
			WaylandThread::scale_vector2i(scaled_rect.position, 1 / window_scale);
		scaled_rect.size = WaylandThread::scale_vector2i(scaled_rect.size, 1 / window_scale);

		print_verbose(vformat(
			"Scaling embedded rect down by %f from %s to %s.", window_scale, p_rect, scaled_rect));

		godot_embedded_client_set_embedded_window_rect(embedded_client, scaled_rect.position.x,
			scaled_rect.position.y, scaled_rect.size.width, scaled_rect.size.height);
	}
	else {
		godot_embedded_client_set_embedded_window_parent(embedded_client, nullptr);
	}

	return OK;
}

Error DisplayServerWayland::request_close_embedded_process(ProcessID p_pid)
{
	MutexLock mutex_lock(wayland_thread.mutex);

	struct godot_embedding_compositor* ec = wayland_thread.get_embedding_compositor();
	ERR_FAIL_NULL_V_MSG(ec, ERR_BUG, "Missing embedded compositor interface");

	WaylandThread::EmbeddingCompositorState* ecs =
		WaylandThread::godot_embedding_compositor_get_state(ec);
	ERR_FAIL_NULL_V(ecs, ERR_BUG);

	if (!tuple_get<1>(*ecs).has(p_pid)) {
		return ERR_DOES_NOT_EXIST;
	}

	struct godot_embedded_client* embedded_client = tuple_get<1>(*ecs)[p_pid];
	WaylandThread::EmbeddedClientState* client_data =
		(WaylandThread::EmbeddedClientState*)godot_embedded_client_get_user_data(embedded_client);
	ERR_FAIL_NULL_V(client_data, ERR_BUG);

	godot_embedded_client_embedded_window_request_close(embedded_client);
	return OK;
}

Error DisplayServerWayland::remove_embedded_process(ProcessID p_pid)
{
	return request_close_embedded_process(p_pid);
}

ProcessID DisplayServerWayland::get_focused_process_id()
{
	MutexLock mutex_lock(wayland_thread.mutex);

	ProcessID embedded_pid = wayland_thread.embedded_compositor_get_focused_pid();

	if (embedded_pid < 0) {
		return OS::get_process_id();
	}

	return embedded_pid;
}

int DisplayServerWayland::keyboard_get_layout_count() const
{
	MutexLock mutex_lock(wayland_thread.mutex);

	return wayland_thread.keyboard_get_layout_count();
}

int DisplayServerWayland::keyboard_get_current_layout() const
{
	MutexLock mutex_lock(wayland_thread.mutex);

	return wayland_thread.keyboard_get_current_layout_index();
}

void DisplayServerWayland::keyboard_set_current_layout(int p_index)
{
	MutexLock mutex_lock(wayland_thread.mutex);

	wayland_thread.keyboard_set_current_layout_index(p_index);
}

String DisplayServerWayland::keyboard_get_layout_language(int p_index) const
{
	MutexLock mutex_lock(wayland_thread.mutex);

	return wayland_thread.keyboard_get_layout_name(p_index);
}

String DisplayServerWayland::keyboard_get_layout_name(int p_index) const
{
	MutexLock mutex_lock(wayland_thread.mutex);

	return wayland_thread.keyboard_get_layout_name(p_index);
}

Key DisplayServerWayland::keyboard_get_keycode_from_physical(Key p_keycode) const
{
	MutexLock mutex_lock(wayland_thread.mutex);

	Key key = wayland_thread.keyboard_get_key_from_physical(p_keycode);

	if (key == Key::NONE) {
		return p_keycode;
	}

	if (key >= Key::A + 32 && key <= Key::Z + 32) {
		key -= 'a' - 'A';
	}

	if (key == Key::BACKTAB) {
		key = Key::TAB;
	}

	return key;
}

Key DisplayServerWayland::keyboard_get_label_from_physical(Key p_keycode) const
{
	MutexLock mutex_lock(wayland_thread.mutex);

	return wayland_thread.keyboard_get_label_from_physical(p_keycode);
}

void DisplayServerWayland::try_suspend()
{
	bool frame = wayland_thread.wait_frame_suspend_ms(WAYLAND_MAX_FRAME_TIME_US / 1000);
	if (!frame) {
		suspend_state = SuspendState::TIMEOUT;
	}
}

void DisplayServerWayland::process_events()
{
	wayland_thread.mutex.lock();

	wayland_thread.main_loop_callback();

	while (wayland_thread.has_message()) {
		Ref<WaylandThread::Message> msg = wayland_thread.pop_message();
		if (msg.is_null()) {
			continue;
		}

		if (msg->type != WaylandThread::Message::TYPE_INPUT_EVENT) {
			ERR_CONTINUE_MSG(msg->id == DisplayServerEnums::INVALID_WINDOW_ID,
				"Invalid window ID received from Wayland thread.");
			if (!windows.has(msg->id)) {
				continue;
			}
		}

		switch (msg->type) {
		case WaylandThread::Message::TYPE_WINDOW_RECT: {
			int scale = msg->buffer_scale;
			WaylandThread::WindowState* ws = wayland_thread.window_get_state(msg->id);
			ERR_CONTINUE(ws == nullptr);
			if (scale == 0) {
				ERR_PRINT("Wayland Thread did not report buffer scale at the time of resize.");
				scale = wayland_thread.window_state_get_preferred_buffer_scale(ws);
			}
			wayland_thread.window_state_set_buffer_scale(ws, scale);
			_update_window_rect(msg->rect, msg->id);
		} break;
		case WaylandThread::Message::TYPE_WINDOW_EVENT: {
			_send_window_event(msg->window_event, msg->id);
			if (msg->window_event == DisplayServerEnums::WINDOW_EVENT_FOCUS_IN) {
				Input::set_application_focused(true);
				AccessibilityServer::set_window_focused(msg->id, true);
			}
			else if (msg->window_event == DisplayServerEnums::WINDOW_EVENT_FOCUS_OUT) {
				AccessibilityServer::set_window_focused(msg->id, false);
				Input::set_application_focused(false);
				Input::release_pressed_events();
			}
		} break;
		case WaylandThread::Message::TYPE_INPUT_EVENT: {
			const InputEvent& ev = msg->event;
			bool process_popups = false;
			Point2 position;
			DisplayServerEnums::WindowID window_id = DisplayServerEnums::INVALID_WINDOW_ID;

			if (ev.type == InputEventType::MOUSE_BUTTON) {
				process_popups = (ev.is_pressed() &&
								  ev.mouse_button.button_mask != last_mouse_monitor_mask);
				position = ev.mouse_button.position;
				window_id = ev.window_id;
				last_mouse_monitor_mask = ev.mouse_button.button_mask;
			}
			else if (ev.type == InputEventType::SCREEN_TOUCH) {
				process_popups = ev.is_pressed() && (ev.is_pressed() != last_touch_monitor_pressed);
				position = ev.touch.first.second;
				window_id = ev.window_id;
				last_touch_monitor_pressed = ev.is_pressed();
			}

			bool handled = false;
			if (!popup_menu_list.is_empty() && process_popups) {
				List<DisplayServerEnums::WindowID>::Element* E = popup_menu_list.back();
				List<DisplayServerEnums::WindowID>::Element* C = nullptr;
				Point2 global_pos = position + window_get_position(window_id);
				while (E) {
					WindowData& wd = windows[E->get()];
					if (wd.rect.has_point(global_pos) || wd.safe_rect.has_point(global_pos)) {
						break;
					}
					C = E;
					E = E->prev();
				}
				if (C) {
					handled = true;
					_send_window_event(DisplayServerEnums::WINDOW_EVENT_CLOSE_REQUEST, C->get());
				}
			}
			if (!handled) {
				Input::parse_input_event(ev);
			}
		} break;
		case WaylandThread::Message::TYPE_DROP_FILES: {
		} break;
		case WaylandThread::Message::TYPE_IME_COMMIT: {
			for (int i = 0; i < msg->text.length(); i++) {
				const char32_t codepoint = msg->text[i];
				InputEvent ke = InputEvent::make_key();
				ke.window_id = msg->id;
				ke.pressed = true;
				ke.key.echo = false;
				ke.key.keycode = Key::NONE;
				ke.key.physical_keycode = Key::NONE;
				ke.key.key_label = Key::NONE;
				ke.key.unicode = codepoint;
				Input::parse_input_event(ke);
			}
			ime_text = String();
			ime_selection = Vector2i();
		} break;
		case WaylandThread::Message::TYPE_IME_UPDATE: {
			if (ime_text != msg->text || ime_selection != msg->selection) {
				ime_text = msg->text;
				ime_selection = msg->selection;
			}
		} break;
		case WaylandThread::Message::TYPE_COLOR_PROFILE: {
			WindowData& wd = windows[msg->id];
			wd.color_profile = msg->color_profile;
			_window_update_hdr_state(wd);
			_send_window_event(
				DisplayServerEnums::WINDOW_EVENT_OUTPUT_MAX_LINEAR_VALUE_CHANGED, wd.id);
		} break;
		default:
			break;
		}
	}

	switch (suspend_state) {
	case SuspendState::NONE: {
		bool emulate_vsync = false;
		for (KeyValue<DisplayServerEnums::WindowID, WindowData>& pair : windows) {
			if (pair.value.emulate_vsync) {
				emulate_vsync = true;
				break;
			}
		}

		if (emulate_vsync) {
			if (OS::is_in_low_processor_usage_mode()) {
				if (!Renderer::has_changed()) {
					wayland_thread.commit_surfaces();
					try_suspend();
				}
			}
			else {
				try_suspend();
			}
		}

		if (wayland_thread.is_suspended()) {
			suspend_state = SuspendState::CAPABILITY;
		}

		if (suspend_state == SuspendState::TIMEOUT) {
			DEBUG_LOG_WAYLAND("Suspending. Reason: timeout.");
		}
		else if (suspend_state == SuspendState::CAPABILITY) {
			DEBUG_LOG_WAYLAND("Suspending. Reason: capability.");
		}
	} break;

	case SuspendState::TIMEOUT: {
		if (wayland_thread.get_reset_frame()) {
			suspend_state = SuspendState::NONE;
			DEBUG_LOG_WAYLAND("Unsuspending from timeout.");
		}

		wayland_thread.commit_surfaces();
	} break;

	case SuspendState::CAPABILITY: {
		if (!wayland_thread.is_suspended()) {
			suspend_state = SuspendState::NONE;
			DEBUG_LOG_WAYLAND("Unsuspending from capability.");
		}
	} break;
	}

	wayland_thread.mutex.unlock();

	Input::flush_buffered_events();
}

// ---------------------------------------------------------------------------
// OpenGL/Vulkan Contexts & Server Lifecycle
// ---------------------------------------------------------------------------

void DisplayServerWayland::release_rendering_thread()
{
#ifdef GLES3_ENABLED
	if (egl_manager) {
		egl_manager->release_current();
	}
#endif
}

void DisplayServerWayland::swap_buffers()
{
#ifdef GLES3_ENABLED
	if (egl_manager) {
		egl_manager->swap_buffers();
	}
#endif
}

void DisplayServerWayland::set_icon(const Ref<Image>& p_icon)
{
	MutexLock mutex_lock(wayland_thread.mutex);

	wayland_thread.set_default_icon(p_icon);
}

void DisplayServerWayland::set_context(DisplayServerEnums::Context p_context)
{
	MutexLock mutex_lock(wayland_thread.mutex);

	DEBUG_LOG_WAYLAND(vformat("Setting context %d.", p_context));

	context = p_context;

	String app_id = _get_app_id_from_context(p_context);
	wayland_thread.window_set_app_id(DisplayServerEnums::MAIN_WINDOW_ID, app_id);
}

bool DisplayServerWayland::is_window_transparency_available() const
{
#if defined(RD_ENABLED)
	if (rendering_device && !rendering_device->is_composite_alpha_supported()) {
		return false;
	}
#endif
	return OS::is_layered_allowed();
}

Vector<String> DisplayServerWayland::get_rendering_drivers_func()
{
	Vector<String> drivers;

#ifdef VULKAN_ENABLED
	drivers.push_back("vulkan");
#endif

#ifdef GLES3_ENABLED
	drivers.push_back("opengl3");
	drivers.push_back("opengl3_es");
#endif
	drivers.push_back("dummy");

	return drivers;
}

DisplayServerDriver* DisplayServerWayland::create_func(const String& p_rendering_driver,
	DisplayServerEnums::WindowMode p_mode, DisplayServerEnums::VSyncMode p_vsync_mode,
	uint32_t p_flags, const Point2i* p_position, const Size2i& p_resolution, int p_screen,
	DisplayServerEnums::Context p_context, int64_t p_parent_window, Error& r_error)
{
	r_error = ERR_UNAVAILABLE;
	return nullptr;
}

DisplayServerWayland::DisplayServerWayland(const String& p_rendering_driver,
	DisplayServerEnums::WindowMode p_mode, DisplayServerEnums::VSyncMode p_vsync_mode,
	uint32_t p_flags, const Vector2i& p_resolution, DisplayServerEnums::Context p_context,
	int64_t p_parent_window, Error& r_error)
{
#if defined(GLES3_ENABLED) || defined(DBUS_ENABLED)
#ifdef SOWRAP_ENABLED
#ifdef DEBUG_ENABLED
	int dylibloader_verbose = 1;
#else
	int dylibloader_verbose = 0;
#endif // DEBUG_ENABLED
#endif // SOWRAP_ENABLED
#endif // defined(GLES3_ENABLED) || defined(DBUS_ENABLED)

	r_error = ERR_UNAVAILABLE;
	context = p_context;

	String current_desk = OS::get_environment("XDG_CURRENT_DESKTOP").to_lower();
	String session_desk = OS::get_environment("XDG_SESSION_DESKTOP").to_lower();
	swap_cancel_ok = (current_desk.contains("kde") || session_desk.contains("kde") ||
					  current_desk.contains("lxqt") || session_desk.contains("lxqt"));

	{
		MutexLock mutex_lock(wayland_thread.mutex);
		Error thread_err = wayland_thread.init();
		if (thread_err != OK) {
			r_error = thread_err;
			ERR_FAIL_MSG("Could not initialize the Wayland thread.");
		}
	}

	Input::set_event_dispatch_function(dispatch_input_events);

	NativeMenu::initialize();

#ifdef SPEECHD_ENABLED
	bool tts_enabled = false;
	if (tts_enabled) {
		initialize_tts();
	}
#endif

	rendering_driver = p_rendering_driver;

	bool driver_found = false;
	String executable_name = OS::get_executable_path().get_file();

	if (rendering_driver == "dummy") {
		RasterizerDummy::make_current();
		driver_found = true;
	}

#ifdef RD_ENABLED
#ifdef VULKAN_ENABLED
	if (rendering_driver == "vulkan") {
		rendering_context = memnew(RenderingContextDriverVulkan(RenderingContextDriverVulkan::SURFACE_WAYLAND));
	}
#endif // VULKAN_ENABLED

	if (rendering_context) {
		if (rendering_context->initialize() != OK) {
			memdelete(rendering_context);
			rendering_context = nullptr;
			r_error = ERR_CANT_CREATE;

			if (p_rendering_driver == "vulkan") {
				OS::alert(
					vformat("Your video card drivers seem not to support the required Vulkan "
							"version.\n\n"
							"Executable: %s",
						executable_name),
					"Unable to initialize Vulkan video driver");
			}

			ERR_FAIL_MSG(vformat("Could not initialize %s", rendering_driver));
		}

		Error err =
			RenderingDevice::initialize(rendering_context, rendering_context->device_get(0));
		if (err != OK) {
			ERR_PRINT("Failed to initialize RenderingDevice.");
			r_error = ERR_UNAVAILABLE;
			return;
		}

		driver_found = true;
	}
#endif // RD_ENABLED

#ifdef GLES3_ENABLED
	if (rendering_driver == "opengl3" || rendering_driver == "opengl3_es") {
#ifdef SOWRAP_ENABLED
		if (initialize_wayland_egl(dylibloader_verbose) != 0) {
			WARN_PRINT("Can't load the Wayland EGL library.");
			return;
		}
#endif // SOWRAP_ENABLED

		if (getenv("DRI_PRIME") == nullptr) {
			int prime_idx = -1;

			if (getenv("PRIMUS_DISPLAY") || getenv("PRIMUS_libGLd") || getenv("PRIMUS_libGLa") ||
				getenv("PRIMUS_libGL") || getenv("PRIMUS_LOAD_GLOBAL") ||
				getenv("BUMBLEBEE_SOCKET") || getenv("__NV_PRIME_RENDER_OFFLOAD")) {
				print_verbose("Optirun/primusrun detected. Skipping GPU detection");
				prime_idx = 0;
			}

			if (prime_idx == -1 && getenv("LD_LIBRARY_PATH") &&
				!getenv("STEAM_RUNTIME_LIBRARY_PATH")) {
				String ld_library_path(getenv("LD_LIBRARY_PATH"));
				Vector<String> libraries = ld_library_path.split(":");

				for (int i = 0; i < libraries.size(); ++i) {
					if (FileAccess::exists(libraries[i] + "/libGL.so.1") ||
						FileAccess::exists(libraries[i] + "/libGL.so")) {
						print_verbose("Custom libGL override detected. Skipping GPU detection");
						prime_idx = 0;
					}
				}
			}

			if (prime_idx == -1) {
				print_verbose("Detecting GPUs, set DRI_PRIME in the environment to override GPU "
							  "detection logic.");
				prime_idx = DetectPrime::detect_egl(EGL_PLATFORM_WAYLAND_KHR);
			}

			if (prime_idx) {
				__print_line(
					vformat("Found discrete GPU, setting DRI_PRIME=%d to use it.", prime_idx));
				__print_line("Note: Set DRI_PRIME=0 in the environment to disable Godot from using "
							 "the discrete GPU.");
				setenv("DRI_PRIME", itos(prime_idx).utf8().ptr(), 1);
			}
		}

		if (rendering_driver == "opengl3") {
			Vector<EGLint> attribs = { EGL_CONTEXT_MAJOR_VERSION, 3, EGL_CONTEXT_MINOR_VERSION, 3, EGL_NONE };
			egl_manager = memnew(EGLManager("EGL_KHR_platform_wayland", EGL_PLATFORM_WAYLAND_KHR, EGL_OPENGL_API, attribs));

			if (egl_manager->initialize(wayland_thread.get_wl_display()) != OK ||
				egl_manager->open_display(wayland_thread.get_wl_display()) != OK) {
				memdelete(egl_manager);
				egl_manager = nullptr;
				r_error = ERR_UNAVAILABLE;

				OS::alert(
					vformat("Your video card drivers seem not to support the required OpenGL "
							"3.3 version.\n\n"
							"Executable: %s",
						executable_name),
					"Unable to initialize OpenGL video driver");

				ERR_FAIL_MSG("Could not initialize OpenGL.");
			}
			else {
				RasterizerGLES3::make_current(true);
				driver_found = true;
			}
		}

		if (rendering_driver == "opengl3_es") {
			Vector<EGLint> attribs = { EGL_CONTEXT_MAJOR_VERSION, 3, EGL_NONE };
			egl_manager = memnew(EGLManager("EGL_KHR_platform_wayland", EGL_PLATFORM_WAYLAND_KHR, EGL_OPENGL_ES_API, attribs));

			if (egl_manager->initialize(wayland_thread.get_wl_display()) != OK ||
				egl_manager->open_display(wayland_thread.get_wl_display()) != OK) {
				memdelete(egl_manager);
				egl_manager = nullptr;
				r_error = ERR_CANT_CREATE;

				OS::alert(
					vformat(
						"Your video card drivers seem not to support the required OpenGL ES 3.0 "
						"version.\n\n"
						"Executable: %s",
						executable_name),
					"Unable to initialize OpenGL ES video driver");

				ERR_FAIL_MSG("Could not initialize OpenGL ES.");
			}

			RasterizerGLES3::make_current(false);
			driver_found = true;
		}
	}
#endif // GLES3_ENABLED

	if (!driver_found) {
		r_error = ERR_UNAVAILABLE;
		ERR_FAIL_MSG("Video driver not found.");
	}

	cursor_set_shape(DisplayServerEnums::CURSOR_BUSY);

	WindowData& wd = windows[DisplayServerEnums::MAIN_WINDOW_ID];

	wd.id = DisplayServerEnums::MAIN_WINDOW_ID;
	wd.mode = p_mode;
	wd.flags = p_flags;
	wd.vsync_mode = p_vsync_mode;
	wd.rect.size = p_resolution;
	wd.title = "Voltaire";

	if (!AccessibilityServer::window_create(wd.id, nullptr)) {
		if (OS::is_stdout_verbose()) {
			ERR_PRINT("Can't create an accessibility adapter for window, accessibility support "
					  "disabled!");
		}
	}

	show_window(DisplayServerEnums::MAIN_WINDOW_ID);

	if (!windows.has(DisplayServerEnums::MAIN_WINDOW_ID) ||
		!windows[DisplayServerEnums::MAIN_WINDOW_ID].visible) {
		ERR_PRINT("Could not map the main window.");
		r_error = ERR_CANT_CREATE;
		return;
	}

#ifdef RD_ENABLED
	if (rendering_context) {
		RenderingDevice::screen_create(DisplayServerEnums::MAIN_WINDOW_ID);
		RendererCompositorRD::make_current();
	}
#endif // RD_ENABLED

#ifdef DBUS_ENABLED
	bool dbus_ok = true;
#ifdef SOWRAP_ENABLED
	if (initialize_dbus(dylibloader_verbose) != 0) {
		print_verbose("Failed to load DBus library!");
		dbus_ok = false;
	}
#endif
	if (dbus_ok) {
		bool ver_ok = false;
		int version_major = 0;
		int version_minor = 0;
		int version_rev = 0;
		dbus_get_version(&version_major, &version_minor, &version_rev);
		ver_ok = (version_major == 1 && version_minor >= 10) || (version_major > 1);
		print_verbose(
			vformat("DBus %d.%d.%d detected.", version_major, version_minor, version_rev));
		if (!ver_ok) {
			print_verbose("Unsupported DBus library version!");
			dbus_ok = false;
		}
	}
	if (dbus_ok) {
		portal_desktop = memnew(FreeDesktopPortalDesktop);
		atspi_monitor = memnew(FreeDesktopAtSPIMonitor);
	}
#endif // DBUS_ENABLED

	screen_set_keep_on(false);

	r_error = OK;
}

DisplayServerWayland::~DisplayServerWayland()
{
	wayland_thread.mutex.lock();

	NativeMenu::finalize();

	List<DisplayServerEnums::WindowID> toplevels;

	for (const KeyValue<DisplayServerEnums::WindowID, WindowData>& pair : windows) {
		DisplayServerEnums::WindowID id = pair.key;

		if (!window_get_flag(DisplayServerEnums::WINDOW_FLAG_POPUP_WM_HINT, id)) {
			toplevels.push_back(id);
		}
		else {
			AccessibilityServer::window_destroy(id);
		}
	}

	for (DisplayServerEnums::WindowID& id : toplevels) {
		_delete_window(id);
	}
	windows.clear();

	wayland_thread.mutex.unlock();
	wayland_thread.destroy();

#ifdef RD_ENABLED
	if (rendering_context) {
		memdelete(rendering_context);
		rendering_context = nullptr;
	}
#endif

#ifdef SPEECHD_ENABLED
	TTS_Linux::finalize();
#endif

#ifdef DBUS_ENABLED
	memdelete(portal_desktop);
	memdelete(atspi_monitor);
#endif
}

void DisplayServerWayland::register_wayland_driver()
{
	DisplayServer::register_create_function("wayland", create_func, get_rendering_drivers_func);
}

void register_wayland_display_server_driver()
{
	DisplayServerWayland::register_wayland_driver();
}

#endif // WAYLAND_ENABLED

#ifdef WAYLAND_DISPLAY_SERVER_DEBUG_LOGS_ENABLED
#undef WAYLAND_DISPLAY_SERVER_DEBUG_LOGS_ENABLED
#endif
#ifdef DEBUG_LOG_WAYLAND
#undef DEBUG_LOG_WAYLAND
#endif
#ifdef WAYLAND_MAX_FRAME_TIME_US
#undef WAYLAND_MAX_FRAME_TIME_US
#endif
#ifdef WINDOW_READY_TIMEOUT_MS
#undef WINDOW_READY_TIMEOUT_MS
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
#ifdef CursorShape
#undef CursorShape
#endif
#ifdef KeyPress
#undef KeyPress
#endif
#ifdef KeyRelease
#undef KeyRelease
#endif
#ifdef FocusIn
#undef FocusIn
#endif
#ifdef FocusOut
#undef FocusOut
#endif
#ifdef Expose
#undef Expose
#endif
#ifdef FontChange
#undef FontChange
#endif
#ifdef Unsorted
#undef Unsorted
#endif
#ifdef Always
#undef Always
#endif
#ifdef Above
#undef Above
#endif
#ifdef Below
#undef Below
#endif

#endif // WAYLAND_ENABLED

// ---------------------------------------------------------------------------
// Wayland Editor Process Embedder Proxy (WaylandEmbedder)
// ---------------------------------------------------------------------------

#ifdef WAYLAND_ENABLED

#ifdef TOOLS_ENABLED

#include <sys/stat.h>

#ifdef __FreeBSD__
#include <dev/evdev/input-event-codes.h>
#else
// Assume Linux.
#include <linux/input-event-codes.h>
#endif

#include "core/os/os.hh"

#include <fcntl.h>
#include <sys/file.h>
#include <unistd.h>

#define WAYLAND_EMBED_ID_MAX 1000

static bool debug_print_enabled = false;

#define DEBUG_LOG_WAYLAND_EMBED(...) \
	if (debug_print_enabled) { \
		fprintf(stderr, "[PROXY] %s\n", vformat(__VA_ARGS__).utf8().ptr()); \
	} else \
		((void)0)

//#define WAYLAND_EMBED_VERBOSE_LOGS_ENABLED
#ifdef WAYLAND_EMBED_VERBOSE_LOGS_ENABLED
#define DEBUG_LOG_WAYLAND_EMBED_VERBOSE(...) \
	if (1) { \
		fprintf(stderr, "[PROXY] %s\n", vformat(__VA_ARGS__).utf8().ptr()); \
		fflush(stdout); \
	} else \
		((void)0)

#else
#define DEBUG_LOG_WAYLAND_EMBED_VERBOSE(...)
#endif

// Wayland messages are structured with 32-bit words.
#define WL_WORD_SIZE (sizeof(uint32_t))

// Event opcodes. Request opcodes are defined in the generated client headers.
// We could generate server headers but they would clash (without modifications)
// and we use just a few constants anyways.

#define WL_DISPLAY_ERROR 0
#define WL_DISPLAY_DELETE_ID 1

#define WL_REGISTRY_GLOBAL 0
#define WL_REGISTRY_GLOBAL_REMOVE 1

#define WL_CALLBACK_DONE 0

#define WL_KEYBOARD_ENTER 1
#define WL_KEYBOARD_LEAVE 2
#define WL_KEYBOARD_KEY 3
#define WL_KEYBOARD_MODIFIERS 4

#define WL_POINTER_ENTER 0
#define WL_POINTER_LEAVE 1
#define WL_POINTER_BUTTON 3

#define WL_TOUCH_DOWN 0
#define WL_TOUCH_UP 1
#define WL_TOUCH_MOTION 2
#define WL_TOUCH_FRAME 3
#define WL_TOUCH_CANCEL 4
#define WL_TOUCH_SHAPE 5
#define WL_TOUCH_ORIENTATION 6

#define WL_SHM_FORMAT 0

#define WL_DRM_DEVICE 0
#define WL_DRM_FORMAT 1
#define WL_DRM_AUTHENTICATED 2
#define WL_DRM_CAPABILITIES 3

#define XDG_POPUP_CONFIGURE 0
#define XDG_SURFACE_CONFIGURE 0

#define XDG_TOPLEVEL_CONFIGURE 0
#define XDG_TOPLEVEL_CLOSE 1

#define ZWP_TABLET_SEAT_V2_TABLET_ADDED 0
#define ZWP_TABLET_SEAT_V2_TOOL_ADDED 1
#define ZWP_TABLET_SEAT_V2_PAD_ADDED 2

#define ZWP_TABLET_V2_REMOVED 4

#define ZWP_TABLET_TOOL_V2_PROXIMITY_IN 6
#define ZWP_TABLET_TOOL_V2_PROXIMITY_OUT 7
#define ZWP_TABLET_TOOL_V2_DOWN 8

#define GODOT_EMBEDDED_CLIENT_DISCONNECTED 0
#define GODOT_EMBEDDED_CLIENT_WINDOW_EMBEDDED 1
#define GODOT_EMBEDDED_CLIENT_WINDOW_FOCUS_IN 2
#define GODOT_EMBEDDED_CLIENT_WINDOW_FOCUS_OUT 3

#define GODOT_EMBEDDING_COMPOSITOR_CLIENT 0

size_t WaylandEmbedder::wl_array_word_offset(uint32_t p_size) {
	uint32_t pad = (WL_WORD_SIZE - (p_size % WL_WORD_SIZE)) % WL_WORD_SIZE;
	return (p_size + pad) / WL_WORD_SIZE;
}

const struct wl_interface *WaylandEmbedder::wl_interface_from_string(const char *name, size_t size) {
	for (size_t i = 0; i < (sizeof interfaces / sizeof *interfaces); ++i) {
		if (strncmp(name, interfaces[i]->name, size) == 0) {
			return interfaces[i];
		}
	}

	return nullptr;
}

int WaylandEmbedder::wl_interface_get_destructor_opcode(const struct wl_interface *p_iface, uint32_t version) {
	ERR_FAIL_NULL_V(p_iface, -1);

	// FIXME: Figure out how to extract the destructor from the XML files. This
	// value is not currently exposed by wayland-scanner.
	for (int i = 0; i < p_iface->method_count; ++i) {
		const struct wl_message &m = p_iface->methods[i];
		uint32_t destructor_version = String::to_int(m.signature);
		if (destructor_version <= version && (strcmp(m.name, "destroy") == 0 || strcmp(m.name, "release") == 0)) {
			return i;
		}
	}

	return -1;
}

WaylandEmbedder::WaylandObject *WaylandEmbedder::get_object(uint32_t p_global_id) {
	if (p_global_id == 0) {
		return nullptr;
	}

	// Server-allocated stuff starts at 0xff000000.
	bool is_server = p_global_id & 0xff000000;
	if (is_server) {
		p_global_id &= ~(0xff000000);
	}

#ifdef DEV_ENABLED
	if (p_global_id >= WAYLAND_EMBED_ID_MAX) {
		// Oh no. Time for debug info!

#ifdef WAYLAND_EMBED_VERBOSE_LOGS_ENABLED
		for (uint32_t id = 1; id < objects.reserved_size(); ++id) {
			WaylandObject &object = objects[id];
			DEBUG_LOG_WAYLAND_EMBED_VERBOSE(vformat(" - g0x%x (#%d): %s version %d, data 0x%x", id, id, tuple_get<0>(object)->name, tuple_get<1>(object), (uintptr_t)tuple_get<4>(object)));
		}
#endif // WAYLAND_EMBED_VERBOSE_LOGS_ENABLED

		CRASH_NOW_MSG(vformat("Tried to access ID bigger than debug cap (%d > %d).", p_global_id, WAYLAND_EMBED_ID_MAX));
	}
#endif // DEV_ENABLED

	if (is_server) {
		if (server_objects.size() <= p_global_id) {
			return nullptr;
		}

		return &server_objects[p_global_id];
	} else {
		if (objects.reserved_size() <= p_global_id) {
			return nullptr;
		}

		return &objects[p_global_id];
	}
}

Error WaylandEmbedder::delete_object(uint32_t p_global_id) {
	WaylandObject *object = get_object(p_global_id);
	ERR_FAIL_NULL_V(object, ERR_DOES_NOT_EXIST);

	if (tuple_get<3>(*object)) {
		ERR_FAIL_V_MSG(FAILED, vformat("Tried to delete shared object g0x%x.", p_global_id));
	}

	DEBUG_LOG_WAYLAND_EMBED_VERBOSE(vformat("Deleting object %s g0x%x", tuple_get<0>(*object) ? tuple_get<0>(*object)->name : "UNKNOWN", p_global_id));

	if (tuple_get<4>(*object)) {
		memdelete(tuple_get<4>(*object));
		tuple_get<4>(*object) = nullptr;
	}

	bool is_server = p_global_id & 0xff000000;
	if (is_server) {
		server_objects[p_global_id & ~(0xff000000)] = WaylandObject();
	} else {
		objects.free(p_global_id);
	}

	registry_globals_names.erase(p_global_id);

	return OK;
}

uint32_t WaylandEmbedder::Client::allocate_server_id() {
	uint32_t new_id = INVALID_ID;

	if (free_server_ids.size() > 0) {
		int new_size = free_server_ids.size() - 1;
		new_id = free_server_ids[new_size] | 0xff000000;
		free_server_ids.resize_uninitialized(new_size);
	} else {
		new_id = allocated_server_ids | 0xff000000;

		++allocated_server_ids;
#ifdef DEV_ENABLED
		CRASH_COND_MSG(allocated_server_ids > WAYLAND_EMBED_ID_MAX, "Max server ID reached. This might indicate a leak.");
#endif // DEV_ENABLED
	}

	DEBUG_LOG_WAYLAND_EMBED_VERBOSE(vformat("Allocated server-side id 0x%x.", new_id));

	return new_id;
}

WaylandEmbedder::WaylandObject *WaylandEmbedder::Client::get_object(uint32_t p_local_id) {
	if (p_local_id == INVALID_ID) {
		return nullptr;
	}

	if (global_instances.has(p_local_id)) {
		return &global_instances[p_local_id];
	}

	if (fake_objects.has(p_local_id)) {
		return &fake_objects[p_local_id];
	}

	if (!global_ids.has(p_local_id)) {
		return nullptr;
	}

	ERR_FAIL_NULL_V(embedder, nullptr);
	return embedder->get_object(get_global_id(p_local_id));
}

Error WaylandEmbedder::Client::bind_global_id(uint32_t p_global_id, uint32_t p_local_id) {
	ERR_FAIL_COND_V(local_ids.has(p_global_id), ERR_ALREADY_EXISTS);
	ERR_FAIL_COND_V(global_ids.has(p_local_id), ERR_ALREADY_EXISTS);

	GlobalIdInfo gid_info;
	gid_info.first = p_global_id;
	DEBUG_LOG_WAYLAND_EMBED_VERBOSE(vformat("Pushing g0x%x in the global id history", p_global_id));
	gid_info.second = global_id_history.push_back(p_global_id);
	global_ids[p_local_id] = gid_info;

	local_ids[p_global_id] = p_local_id;

	return OK;
}

Error WaylandEmbedder::Client::delete_object(uint32_t p_local_id) {
	if (fake_objects.has(p_local_id)) {
#ifdef WAYLAND_EMBED_VERBOSE_LOGS_ENABLED
		WaylandObject *object = &fake_objects[p_local_id];
		DEBUG_LOG_WAYLAND_EMBED_VERBOSE(vformat("Deleting fake object %s l0x%x", tuple_get<0>(*object) ? tuple_get<0>(*object)->name : "UNKNOWN", p_local_id));
#endif

		if (!(p_local_id & 0xff000000)) {
			send_wl_display_delete_id(DISPLAY_ID, p_local_id);
		}

		fake_objects.erase(p_local_id);

		// We can skip everything else below, as fake objects don't have a global id.
		return OK;
	}

	ERR_FAIL_COND_V(!global_ids.has(p_local_id), ERR_DOES_NOT_EXIST);
	GlobalIdInfo gid_info = global_ids[p_local_id];
	uint32_t global_id = gid_info.first;

	DEBUG_LOG_WAYLAND_EMBED_VERBOSE(vformat("Erasing g0x%x from the global id history", global_id));
	global_id_history.erase(gid_info.second);

	if (global_instances.has(p_local_id)) {
#ifdef WAYLAND_EMBED_VERBOSE_LOGS_ENABLED
		WaylandObject *object = &global_instances[p_local_id];
		DEBUG_LOG_WAYLAND_EMBED_VERBOSE(vformat("Deleting global instance %s l0x%x", tuple_get<0>(*object) ? tuple_get<0>(*object)->name : "UNKNOWN", p_local_id));
#endif

		send_wl_display_delete_id(DISPLAY_ID, p_local_id);

		// We don't want to delete the global object tied to this instance, so we'll only get rid of the local stuff.
		global_instances.erase(p_local_id);
		global_ids.erase(p_local_id);

		if (global_id != INVALID_ID) {
			local_ids.erase(global_id);
		}

		// We're done here.
		return OK;
	}

	if (wl_registry_instances.has(p_local_id)) {
		wl_registry_instances.erase(p_local_id);
	}

	WaylandObject *object = embedder->get_object(global_id);
	ERR_FAIL_NULL_V(object, ERR_DOES_NOT_EXIST);

	ERR_FAIL_COND_V_MSG(tuple_get<3>(*object), ERR_INVALID_PARAMETER, vformat("Tried to delete shared object g0x%x.", global_id));

	global_ids.erase(p_local_id);
	local_ids.erase(global_id);

	if (p_local_id & 0xff000000) {
		free_server_ids.push_back(p_local_id & ~(0xff000000));
	}

	uint32_t *global_name = embedder->registry_globals_names.getptr(global_id);
	if (global_name) {
		{
			RegistryGlobalInfo &info = embedder->registry_globals[*global_name];
			ERR_FAIL_COND_V_MSG(tuple_get<4>(info) == 0, ERR_BUG, "Instance counter inconsistency.");
			--tuple_get<4>(info);

			if (tuple_get<3>(info) && tuple_get<4>(info) == 0) {
				embedder->registry_globals.erase(*global_name);
			}
		}

		registry_globals_instances[*global_name].erase(p_local_id);
	}

	return embedder->delete_object(global_id);
}

String WaylandEmbedder::stringify_message_body(ProxyDirection p_direction, const struct wl_interface *p_interface, const struct wl_message *p_message, const uint32_t *body, const size_t body_bytes, bool normalized) {
	ERR_FAIL_NULL_V(p_interface, "[ERROR]");
	ERR_FAIL_NULL_V(p_message, "[ERROR]");

	const struct wl_interface &iface = *p_interface;
	const struct wl_message &msg = *p_message;
	const struct wl_message *message = p_message;

	String out = vformat("%s::%s(", iface.name, msg.name);

	size_t arg_idx = 0;
	size_t buf_idx = 0;
	size_t last_str_buf_idx = -1;
	uint32_t last_str_len = 0;
	for (size_t i = 0; i < strlen(message->signature); ++i) {
		ERR_FAIL_COND_V(buf_idx > (body_bytes / WL_WORD_SIZE), out + "[ERROR]");

		char sym = message->signature[i];
		if (sym >= '0' && sym <= '?') {
			// We don't care about version notices and nullability symbols. We can skip
			// those.
			continue;
		}

		switch (sym) {
			case 'i': {
				out += String::num_int64((int64_t)body[buf_idx]);
			} break;

			case 'u': {
				out += String::num_uint64(body[buf_idx]);
			} break;

			case 'f': {
				out += String::num(wl_fixed_to_double(body[buf_idx]));
			} break;

			case 'a': {
				uint32_t array_len = body[buf_idx];

				out += vformat("array[%s]", array_len);

				// We can't obviously go forward by just one byte. Let's skip to the end of
				// the array.
				buf_idx += wl_array_word_offset(array_len);
			} break;

			case 's': {
				uint32_t string_len = body[buf_idx];

				last_str_buf_idx = buf_idx;
				last_str_len = string_len;

				out += '"';
				out += String::utf8((const char *)(body + buf_idx + 1), string_len);
				out += '"';

				// Same as the array.
				buf_idx += wl_array_word_offset(string_len);
			} break;

			case 'n': {
				const wl_interface *new_interface = message->types[arg_idx];

				String new_interface_name = "[ERROR]";

				if (new_interface) {
					new_interface_name = new_interface->name;
				} else if (last_str_len != 0) {
					// When the protocol definition does not define an interface it reports a
					// string and an unsigned integer representing the interface and the
					// version requested.
					new_interface_name = String::utf8((char *)(body + last_str_buf_idx + 1), last_str_len);
				}

				bool is_local = false;

				// See below.
				if (p_direction == ProxyDirection::COMPOSITOR) {
					// From client. If not normalized (raw), is local, else global.
					is_local = !normalized;
				} else if (p_direction == ProxyDirection::CLIENT) {
					// From compositor. If not normalized (raw), is global, else local.
					is_local = normalized;
				}

				if (is_local) {
					out += vformat("new %s l0x%x", new_interface_name, body[buf_idx]);
				} else {
					out += vformat("new %s g0x%x", new_interface_name, body[buf_idx]);
				}
			} break;

			case 'o': {
				bool is_local = false;

				// This is technically an XNOR operation. I'd rather keep it "explicit" for
				// readability sake.
				//
				// In simple words, we're considering the possibility that a message is
				// "raw" from the client (and thus "untranslated"), or ready to be sent
				// as-is. We *could* only invoke this before sending, but doing it earlier
				// will allow us to catch weird behavior earlier, hopefully.
				if (p_direction == ProxyDirection::COMPOSITOR) {
					// From client. If not normalized (raw), is local, else global.
					is_local = !normalized;
				} else if (p_direction == ProxyDirection::CLIENT) {
					// From compositor. If not normalized (raw), is global, else local.
					is_local = normalized;
				}

				if (is_local) {
					out += vformat("l0x%x", body[buf_idx]);
				} else {
					out += vformat("g0x%x", body[buf_idx]);
				}
			} break;

			case 'h': {
				out += "fd";
			} break;
		}

		if (i != (strlen(message->signature) - 1)) {
			out += ",";
		}

		++arg_idx;
		++buf_idx;
	}

	out += ")";

	return out;
}

// Returns INVALID_ID if the creation fails. In that case, the user can assume
// that the client got kicked out.
uint32_t WaylandEmbedder::Client::new_object(uint32_t p_local_id, const struct wl_interface *p_interface, int p_version, WaylandObjectData *p_data) {
	if (embedder == nullptr) {
		socket_error(socket, p_local_id, WL_DISPLAY_ERROR_IMPLEMENTATION, "No embedder set.");
		ERR_FAIL_V(INVALID_ID);
	}

	if (get_object(p_local_id) != nullptr) {
		socket_error(socket, p_local_id, WL_DISPLAY_ERROR_IMPLEMENTATION, vformat("Tried to create %s l0x%x but it already exists as %s", p_interface->name, p_local_id, tuple_get<0>(*(get_object(p_local_id)))->name));
		ERR_FAIL_V(INVALID_ID);
	}

	uint32_t new_global_id = embedder->new_object(p_interface, p_version, p_data);

	bind_global_id(new_global_id, p_local_id);

	return new_global_id;
}

uint32_t WaylandEmbedder::Client::new_server_object(uint32_t p_global_id, const struct wl_interface *p_interface, int p_version, WaylandObjectData *p_data) {
	if (embedder == nullptr) {
		socket_error(socket, get_local_id(p_global_id), WL_DISPLAY_ERROR_IMPLEMENTATION, "No embedder set.");
		ERR_FAIL_V(INVALID_ID);
	}

	uint32_t new_local_id = allocate_server_id();

	embedder->new_server_object(p_global_id, p_interface, p_version, p_data);

	bind_global_id(p_global_id, new_local_id);

	return new_local_id;
}

WaylandEmbedder::WaylandObject *WaylandEmbedder::Client::new_fake_object(uint32_t p_local_id, const struct wl_interface *p_interface, int p_version, WaylandObjectData *p_data) {
	if (embedder == nullptr) {
		socket_error(socket, p_local_id, WL_DISPLAY_ERROR_IMPLEMENTATION, "No embedder set.");
		ERR_FAIL_V(nullptr);
	}

	if (get_object(p_local_id) != nullptr) {
		socket_error(socket, p_local_id, WL_DISPLAY_ERROR_IMPLEMENTATION, vformat("Object l0x%x already exists", p_local_id));
		ERR_FAIL_V(nullptr);
	}

	WaylandObject &new_object = fake_objects[p_local_id];
	tuple_get<0>(new_object) = p_interface;
	tuple_get<1>(new_object) = p_version;
	tuple_get<4>(new_object) = p_data;

	return &new_object;
}

WaylandEmbedder::WaylandObject *WaylandEmbedder::Client::new_global_instance(uint32_t p_local_id, uint32_t p_global_id, const struct wl_interface *p_interface, int p_version, WaylandObjectData *p_data) {
	if (embedder == nullptr) {
		socket_error(socket, p_local_id, WL_DISPLAY_ERROR_IMPLEMENTATION, "No embedder set.");
		ERR_FAIL_V(nullptr);
	}

	if (get_object(p_local_id) != nullptr) {
		socket_error(socket, p_local_id, WL_DISPLAY_ERROR_IMPLEMENTATION, vformat("Object l0x%x already exists", p_local_id));
		ERR_FAIL_V(nullptr);
	}

	WaylandObject &new_object = global_instances[p_local_id];
	tuple_get<0>(new_object) = p_interface;
	tuple_get<1>(new_object) = p_version;
	tuple_get<4>(new_object) = p_data;

	// FIXME: Track each instance properly. Global instances (the compatibility
	// mechanism) are particular as they're the only case where a global ID might
	// map to multiple local objects. In that case we need to mirror each event
	// which passes a registry object as an argument for each instance.
	GlobalIdInfo gid_info;
	gid_info.first = p_global_id;
	gid_info.second = global_id_history.push_back(p_global_id);
	global_ids[p_local_id] = gid_info;

	// NOTE: Normally, for each client, there's a single local object per global
	// object, but global instances break this expectation. This is technically
	// wrong but should work fine, as we have special logic whenever needed.
	//
	// TODO: it might be nice to enforce that this table is never looked up for
	// global instances or even just log attempts.
	local_ids[p_global_id] = p_local_id;

	return &new_object;
}

Error WaylandEmbedder::Client::handle_wl_drm_bind(uint32_t p_id, WaylandObjectData *p_state) {
	ERR_FAIL_NULL_V(p_state, ERR_INVALID_PARAMETER);

	if (p_state->device.is_empty()) {
		// Not yet initialized.
		return OK;
	}

	send_wl_drm_device(p_id, p_state->device);

	for (uint32_t format : p_state->formats) {
		Error err = send_wl_drm_format(p_id, format);
		ERR_FAIL_COND_V(err != OK, err);
	}

	if (p_state->authenticated) {
		Error err = send_wl_drm_authenticated(p_id);
		ERR_FAIL_COND_V(err != OK, err);
	}

	Error err = send_wl_drm_capabilities(p_id, p_state->capabilities);
	ERR_FAIL_COND_V(err != OK, err);

	return OK;
}

Error WaylandEmbedder::Client::send_wl_display_delete_id(uint32_t wl_display, uint32_t id) {
	return send_wayland_event(socket, wl_display, wl_display_interface, WL_DISPLAY_DELETE_ID, { wl_arg_uint(id) });
}

Error WaylandEmbedder::Client::send_wl_display_error(uint32_t wl_display, uint32_t object_id, uint32_t code, String &message) {
	return send_wayland_event(socket, wl_display, wl_display_interface, WL_DISPLAY_ERROR, { wl_arg_object(object_id), wl_arg_uint(code), wl_arg_string(message) });
}

Error WaylandEmbedder::Client::send_wl_registry_global(uint32_t wl_registry, uint32_t name, const char *interface, uint32_t version) {
	return send_wayland_event(socket, wl_registry, wl_registry_interface, WL_REGISTRY_GLOBAL, { wl_arg_uint(name), wl_arg_string(interface), wl_arg_uint(version) });
}

Error WaylandEmbedder::Client::send_wl_registry_global_remove(uint32_t wl_registry, uint32_t name) {
	return send_wayland_event(socket, wl_registry, wl_registry_interface, WL_REGISTRY_GLOBAL_REMOVE, { wl_arg_uint(name) });
}

Error WaylandEmbedder::Client::send_wl_keyboard_enter(uint32_t wl_keyboard, uint32_t serial, uint32_t surface, struct wl_array *keys) {
	return send_wayland_event(socket, wl_keyboard, wl_keyboard_interface, WL_KEYBOARD_ENTER, { wl_arg_uint(serial), wl_arg_object(surface), wl_arg_array(keys) });
}

Error WaylandEmbedder::Client::send_wl_keyboard_leave(uint32_t wl_keyboard, uint32_t serial, uint32_t surface) {
	return send_wayland_event(socket, wl_keyboard, wl_keyboard_interface, WL_KEYBOARD_LEAVE, { wl_arg_uint(serial), wl_arg_object(surface) });
}

// FIXME: If I format this "properly" (not that this matters as it's gonna be
// autogenerated), clang-format blasts this initializer list into space with a
// ton of indents. Just add a comma on the last element, you'll see.
Error WaylandEmbedder::Client::send_wl_keyboard_modifiers(uint32_t wl_keyboard, uint32_t serial, uint32_t mods_depressed, uint32_t mods_latched, uint32_t mods_locked, uint32_t group) {
	return send_wayland_event(socket, wl_keyboard, wl_keyboard_interface, WL_KEYBOARD_MODIFIERS, { wl_arg_uint(serial), wl_arg_uint(mods_depressed), wl_arg_uint(mods_latched), wl_arg_uint(mods_locked), wl_arg_uint(group) });
}

Error WaylandEmbedder::Client::send_wl_shm_format(uint32_t wl_shm, uint32_t format) {
	return send_wayland_event(socket, wl_shm, wl_shm_interface, WL_SHM_FORMAT, { wl_arg_uint(format) });
}

Error WaylandEmbedder::Client::send_zwp_tablet_seat_v2_tablet_added(uint32_t zwp_tablet_seat_v2, uint32_t id) {
	return send_wayland_event(socket, zwp_tablet_seat_v2, zwp_tablet_seat_v2_interface, ZWP_TABLET_SEAT_V2_TABLET_ADDED, { wl_arg_new_id(id) });
}

Error WaylandEmbedder::Client::send_zwp_tablet_seat_v2_tool_added(uint32_t zwp_tablet_seat_v2, uint32_t id) {
	return send_wayland_event(socket, zwp_tablet_seat_v2, zwp_tablet_seat_v2_interface, ZWP_TABLET_SEAT_V2_TOOL_ADDED, { wl_arg_new_id(id) });
}

Error WaylandEmbedder::Client::send_zwp_tablet_tool_v2_proximity_in(uint32_t zwp_tablet_tool_v2, uint32_t serial, uint32_t tablet, uint32_t surface) {
	return send_wayland_event(socket, zwp_tablet_tool_v2, zwp_tablet_tool_v2_interface, ZWP_TABLET_TOOL_V2_PROXIMITY_IN, { wl_arg_uint(serial), wl_arg_object(tablet), wl_arg_object(surface) });
}

Error WaylandEmbedder::Client::send_xdg_surface_configure(uint32_t xdg_surface, uint32_t serial) {
	return send_wayland_event(socket, xdg_surface, xdg_surface_interface, XDG_SURFACE_CONFIGURE, { wl_arg_uint(serial) });
}

Error WaylandEmbedder::Client::send_xdg_toplevel_configure(uint32_t xdg_toplevel, uint32_t width, uint32_t height, struct wl_array *states) {
	return send_wayland_event(socket, xdg_toplevel, xdg_toplevel_interface, XDG_TOPLEVEL_CONFIGURE, { { wl_arg_uint(width), wl_arg_uint(height), wl_arg_array(states) } });
}

Error WaylandEmbedder::Client::send_xdg_toplevel_close(uint32_t xdg_toplevel) {
	return send_wayland_event(socket, xdg_toplevel, xdg_toplevel_interface, XDG_TOPLEVEL_CLOSE, {});
}

Error WaylandEmbedder::Client::send_xdg_popup_configure(uint32_t xdg_popup, uint32_t x, uint32_t y, uint32_t width, uint32_t height) {
	return send_wayland_event(socket, xdg_popup, xdg_popup_interface, XDG_POPUP_CONFIGURE, { wl_arg_uint(x), wl_arg_uint(y), wl_arg_uint(width), wl_arg_uint(height) });
}

Error WaylandEmbedder::Client::send_wl_drm_device(uint32_t wl_drm, String &device) {
	return send_wayland_event(socket, wl_drm, wl_drm_interface, WL_DRM_DEVICE, { wl_arg_string(device) });
}

Error WaylandEmbedder::Client::send_wl_drm_format(uint32_t wl_drm, uint32_t format) {
	return send_wayland_event(socket, wl_drm, wl_drm_interface, WL_DRM_FORMAT, { wl_arg_uint(format) });
}

Error WaylandEmbedder::Client::send_wl_drm_authenticated(uint32_t wl_drm) {
	return send_wayland_event(socket, wl_drm, wl_drm_interface, WL_DRM_AUTHENTICATED, {});
}

Error WaylandEmbedder::Client::send_wl_drm_capabilities(uint32_t wl_drm, uint32_t capabilities) {
	return send_wayland_event(socket, wl_drm, wl_drm_interface, WL_DRM_CAPABILITIES, { wl_arg_uint(capabilities) });
}

// NOTE: Had to add `p_` prefix to `pid` due to shadowing issues. We'll likely
// have to generate static *functions* that accept a LocalObjectHandle instead
// of doing a Client *method*.
Error WaylandEmbedder::Client::send_godot_embedding_compositor_client(uint32_t godot_embedding_compositor, uint32_t client, uint32_t p_pid) {
	return send_wayland_event(socket, godot_embedding_compositor, godot_embedding_compositor_interface, GODOT_EMBEDDING_COMPOSITOR_CLIENT, { wl_arg_uint(client), wl_arg_uint(p_pid) });
}

Error WaylandEmbedder::Client::send_godot_embedded_client_disconnected(uint32_t godot_embedded_client) {
	return send_wayland_event(socket, godot_embedded_client, godot_embedded_client_interface, GODOT_EMBEDDED_CLIENT_DISCONNECTED, {});
}

Error WaylandEmbedder::Client::send_godot_embedded_client_window_embedded(uint32_t godot_embedded_client) {
	return send_wayland_event(socket, godot_embedded_client, godot_embedded_client_interface, GODOT_EMBEDDED_CLIENT_WINDOW_EMBEDDED, {});
}

Error WaylandEmbedder::Client::send_godot_embedded_client_window_focus_in(uint32_t godot_embedded_client) {
	return send_wayland_event(socket, godot_embedded_client, godot_embedded_client_interface, GODOT_EMBEDDED_CLIENT_WINDOW_FOCUS_IN, {});
}

Error WaylandEmbedder::Client::send_godot_embedded_client_window_focus_out(uint32_t godot_embedded_client) {
	return send_wayland_event(socket, godot_embedded_client, godot_embedded_client_interface, GODOT_EMBEDDED_CLIENT_WINDOW_FOCUS_OUT, {});
}

void WaylandEmbedder::cleanup_socket(int p_socket) {
	DEBUG_LOG_WAYLAND_EMBED_VERBOSE(vformat("Cleaning up socket %d.", p_socket));

	close(p_socket);

	for (size_t i = 0; i < pollfds.size(); ++i) {
		if (pollfds[i].fd == p_socket) {
			pollfds.remove_at_unordered(i);
			break;
		}
	}

	ERR_FAIL_COND(!clients.has(p_socket));

	Client &client = clients[p_socket];

	for (KeyValue<uint32_t, WaylandObject> &pair : client.fake_objects) {
		WaylandObject &object = pair.value;

		if (tuple_get<0>(object) == &xdg_toplevel_interface) {
			WaylandObjectData *data = (WaylandObjectData *)tuple_get<4>(object);
			CRASH_COND(data == nullptr);

			if (data->wl_subsurface_id != INVALID_ID) {
				// `xdg_toplevel`s are mapped to subsurfaces.
				send_wl_subsurface_destroy(data->wl_subsurface_id);
			}

			if (!data->xdg_surface_handle.get()) {
				continue;
			}

			WaylandObjectData *xdg_surf_data = (WaylandObjectData *)tuple_get<4>(*data->xdg_surface_handle.get());
			if (xdg_surf_data == nullptr) {
				continue;
			}

			if (!data->parent_handle.get()) {
				continue;
			}

			WaylandObjectData *parent_data = (WaylandObjectData *)tuple_get<4>(*data->parent_handle.get());
			if (parent_data == nullptr) {
				continue;
			}

			if (!parent_data->xdg_surface_handle.get()) {
				continue;
			}

			WaylandObjectData *parent_xdg_surf_data = (WaylandObjectData *)tuple_get<4>(*parent_data->xdg_surface_handle.get());
			if (parent_xdg_surf_data == nullptr) {
				continue;
			}

			for (uint32_t wl_seat_name : wl_seat_names) {
				WaylandObjectData *global_seat_data = (WaylandObjectData *)tuple_get<6>(registry_globals[wl_seat_name]);
				if (global_seat_data == nullptr) {
					continue;
				}

				if (global_seat_data->focused_surface_id == xdg_surf_data->wl_surface_id) {
					seat_name_leave_surface(wl_seat_name, xdg_surf_data->wl_surface_id);
					seat_name_enter_surface(wl_seat_name, parent_xdg_surf_data->wl_surface_id);
				}
			}
		}
	}

	for (List<uint32_t>::Element *E = client.global_id_history.back(); E;) {
		uint32_t global_id = E->get();
		E = E->prev();

		WaylandObject *object = get_object(global_id);
		if (object == nullptr) {
			DEBUG_LOG_WAYLAND_EMBED_VERBOSE(vformat("Skipping deletability check of object g0x%x as it's null.", global_id));
			continue;
		}

		if (tuple_get<0>(*object) == nullptr) {
			DEBUG_LOG_WAYLAND_EMBED_VERBOSE(vformat("Skipping deletability check of object g0x%x as it's invalid.", global_id));
			continue;
		}

		DEBUG_LOG_WAYLAND_EMBED_VERBOSE(vformat("Checking deletability of %s#g0x%x version %s", tuple_get<0>(*object)->name, global_id, tuple_get<1>(*object)));

		if (tuple_get<3>(*object)) {
			DEBUG_LOG_WAYLAND_EMBED_VERBOSE("Shared, skipping.");
			continue;
		}

		if (tuple_get<0>(*object) == &wl_callback_interface) {
			// Those things self-destruct.
			DEBUG_LOG_WAYLAND_EMBED_VERBOSE("wl_callback self destructs.");
			continue;
		}

		if (tuple_get<2>(*object)) {
			DEBUG_LOG_WAYLAND_EMBED_VERBOSE("Already destroyed, skipping.");
			continue;
		}

		int destructor = wl_interface_get_destructor_opcode(tuple_get<0>(*object), tuple_get<1>(*object));
		if (destructor >= 0) {
			DEBUG_LOG_WAYLAND_EMBED_VERBOSE(vformat("Destroying %s#g0x%x", tuple_get<0>(*object)->name, global_id));

			if (tuple_get<0>(*object) == &wl_surface_interface) {
				for (uint32_t wl_seat_name : wl_seat_names) {
					WaylandObjectData *global_seat_data = (WaylandObjectData *)tuple_get<6>(registry_globals[wl_seat_name]);
					if (global_seat_data) {
						if (global_seat_data->pointed_surface_id == global_id) {
							global_seat_data->pointed_surface_id = INVALID_ID;
						}

						if (global_seat_data->focused_surface_id == global_id) {
							global_seat_data->focused_surface_id = INVALID_ID;
						}
					}
				}
			}

			send_wayland_method(compositor_socket, global_id, *tuple_get<0>(*object), destructor, {});
			tuple_get<2>(*object) = true;

			if (global_id & 0xff000000) {
				delete_object(global_id);
				object = nullptr;
			}
		}

		if (object && !tuple_get<2>(*object)) {
			ERR_PRINT(vformat("Unreferenced object %s g0x%x (leak!)", tuple_get<0>(*object)->name, global_id));
		}
	}

	uint32_t eclient_id = client.embedded_client_id;

	clients.erase(client.socket);

	WaylandObject *eclient = main_client->get_object(eclient_id);

	if (eclient) {
		WaylandObjectData *eclient_data = (WaylandObjectData *)tuple_get<4>(*eclient);
		ERR_FAIL_NULL(eclient_data);

		if (!eclient_data->disconnected) {
			main_client->send_godot_embedded_client_disconnected(eclient_id);
		}

		eclient_data->disconnected = true;
	}
}

void WaylandEmbedder::socket_error(int p_socket, uint32_t p_object_id, uint32_t p_code, const String &p_message) {
	const char *err_name = "unknown";
	switch (p_code) {
		case WL_DISPLAY_ERROR_INVALID_OBJECT: {
			err_name = "invalid_object";
		} break;

		case WL_DISPLAY_ERROR_INVALID_METHOD: {
			err_name = "invalid_method";
		} break;

		case WL_DISPLAY_ERROR_NO_MEMORY: {
			err_name = "no_memory";
		} break;

		case WL_DISPLAY_ERROR_IMPLEMENTATION: {
			err_name = "implementation";
		} break;
	}

	ERR_PRINT(vformat("Socket %d %s error: %s", p_socket, err_name, p_message));

	LocalVector<union wl_argument> args;
	args.push_back(wl_arg_object(p_object_id));
	args.push_back(wl_arg_uint(p_code));
	args.push_back(wl_arg_string(vformat("[Godot Embedder] %s", p_message).utf8().get_data()));

	send_wayland_event(p_socket, DISPLAY_ID, wl_display_interface, WL_DISPLAY_ERROR, args);

	// So, here's the deal: from some extensive research I did, there are
	// absolutely zero safeguards for ensuring that the error message ends to the
	// client. It's absolutely tiny and takes _nothing_ to get there (less than
	// 4µs with a debug build on my machine), but still enough to get truncated in
	// the distance between `send_wayland_event` and `close`.
	//
	// Because of this we're going to give the client some slack: we're going to
	// wait for its socket to close (or whatever) or 1s, whichever happens first.
	//
	// Hopefully it's good enough for <1000 bytes :P
	struct pollfd pollfd = {};
	pollfd.fd = p_socket;

	int ret = poll(&pollfd, 1, 1'000);
	if (ret == 0) {
		ERR_PRINT("Client timeout while disconnecting.");
	}
	if (ret < 0) {
		ERR_PRINT(vformat("Client error while disconnecting: %s", strerror(errno)));
	}

	close(p_socket);
}

void WaylandEmbedder::poll_sockets() {
	if (poll(pollfds.ptr(), pollfds.size(), -1) == -1) {
		CRASH_NOW_MSG(vformat("poll() failed, errno %d.", errno));
	}

	// First handle everything but the listening socket (which is always the first
	// element), so that we can cleanup closed sockets before accidentally reusing
	// them (and breaking everything).
	for (size_t i = 1; i < pollfds.size(); ++i) {
		handle_fd(pollfds[i].fd, pollfds[i].revents);
	}

	handle_fd(pollfds[0].fd, pollfds[0].revents);
}

Error WaylandEmbedder::send_raw_message(int p_socket, std::initializer_list<struct iovec> p_vecs, const LocalVector<int> &p_fds) {
	struct msghdr msg = {};
	msg.msg_iov = (struct iovec *)p_vecs.begin();
	msg.msg_iovlen = p_vecs.size();

	if (!p_fds.is_empty()) {
		size_t data_size = p_fds.size() * sizeof(int);

		msg.msg_control = Memory::alloc_aligned_static(CMSG_SPACE(data_size), CMSG_ALIGN(1));
		msg.msg_controllen = CMSG_SPACE(data_size);

		struct cmsghdr *cmsg = CMSG_FIRSTHDR(&msg);
		cmsg->cmsg_level = SOL_SOCKET;
		cmsg->cmsg_type = SCM_RIGHTS;
		cmsg->cmsg_len = CMSG_LEN(data_size);

		// NOTE: According to the linux man page cmsg(5), we shall not access the
		// pointer returned CMSG_DATA directly, due to alignment concerns. We should
		// copy data from a suitably aligned object instead.
		memcpy(CMSG_DATA(cmsg), p_fds.ptr(), data_size);
	}

#ifdef WAYLAND_EMBED_VERBOSE_LOGS_ENABLED
	printf("[PROXY] Sending: ");

	for (const struct iovec &vec : p_vecs) {
		for (size_t i = 0; i < vec.iov_len; ++i) {
			printf("%.2x", ((const uint8_t *)vec.iov_base)[i]);
		}
	}
	printf("\n");
#endif

	sendmsg(p_socket, &msg, MSG_NOSIGNAL);

	if (msg.msg_control) {
		Memory::free_aligned_static(msg.msg_control);
	}

	return OK;
}

Error WaylandEmbedder::send_raw_wayland_message(int p_socket, uint32_t p_id, uint32_t p_opcode, const uint32_t *p_args, const size_t p_args_words, bool p_log) {
	ERR_FAIL_COND_V(p_socket < 0, ERR_INVALID_PARAMETER);
	ERR_FAIL_COND_V(p_id == INVALID_ID, ERR_INVALID_PARAMETER);

	uint32_t args_size = p_args_words * sizeof *p_args;

	// Header is always 8 bytes long.
	uint32_t total_size = 8 + (args_size);

	uint32_t header[2] = { p_id, (total_size << 16) + p_opcode };

	struct iovec vecs[2] = {
		{ header, 8 },
		// According to the sendmsg manual, these buffers should never be written to,
		// so this cast should be safe.
		{ (void *)p_args, args_size },
	};

	struct msghdr msg = {};
	msg.msg_iov = vecs;
	msg.msg_iovlen = std_size(vecs);

#ifdef WAYLAND_EMBED_VERBOSE_LOGS_ENABLED
	if (p_log) {
		printf("[PROXY] Sending: ");

		for (struct iovec &vec : vecs) {
			for (size_t i = 0; i < vec.iov_len; ++i) {
				printf("%.2x", ((const uint8_t *)vec.iov_base)[i]);
			}
		}
		printf("\n");
	}
#endif

	if (sendmsg(p_socket, &msg, MSG_NOSIGNAL) < 0) {
		return FAILED;
	}

	return OK;
}

Error WaylandEmbedder::send_wayland_message(ProxyDirection p_direction, int p_socket, uint32_t p_id, const struct wl_interface &p_interface, uint32_t p_opcode, const LocalVector<union wl_argument> &p_args) {
	ERR_FAIL_COND_V(p_direction == ProxyDirection::CLIENT && p_opcode >= (uint32_t)p_interface.event_count, ERR_INVALID_PARAMETER);
	ERR_FAIL_COND_V(p_direction == ProxyDirection::COMPOSITOR && p_opcode >= (uint32_t)p_interface.method_count, ERR_INVALID_PARAMETER);

	const struct wl_message &msg = p_direction == ProxyDirection::CLIENT ? p_interface.events[p_opcode] : p_interface.methods[p_opcode];

	LocalVector<uint32_t> arg_buf;

	size_t arg_idx = 0;
	for (size_t sig_idx = 0; sig_idx < strlen(msg.signature); ++sig_idx) {
		char sym = msg.signature[sig_idx];
		if (sym >= '0' && sym <= '?') {
			// We don't care about version notices and nullability symbols. We can skip
			// those.
			continue;
		}

		if (arg_idx >= p_args.size()) {
			String err_msg = vformat("Not enough arguments for r0x%d %s.%s(%s). Only got %d.", p_id, p_interface.name, msg.name, msg.signature, p_args.size());
			ERR_FAIL_COND_V_MSG(arg_idx >= p_args.size(), ERR_INVALID_PARAMETER, err_msg);
		}

		const union wl_argument &arg = p_args[arg_idx];

		switch (sym) {
			case 'i': {
				arg_buf.push_back((uint32_t)arg.i);
			} break;

			case 'u': {
				arg_buf.push_back(arg.u);
			} break;

			case 'f': {
				arg_buf.push_back((uint32_t)arg.f);
			} break;

			case 'o': {
				// We're encoding object arguments as uints because I don't think we can
				// reuse the whole opaque struct thing.
				arg_buf.push_back(arg.u);
			} break;

			case 'n': {
				arg_buf.push_back(arg.n);
			} break;

			case 's': {
				const char *str = p_args[arg_idx].s;
				// Wayland requires the string length to include the null terminator.
				uint32_t str_len = strlen(str) + 1;

				arg_buf.push_back(str_len);

				size_t data_begin_idx = arg_buf.size();

				uint32_t str_words = wl_array_word_offset(str_len);

				arg_buf.resize(arg_buf.size() + str_words);
				strcpy((char *)(arg_buf.ptr() + data_begin_idx), str);
			} break;

			case 'a': {
				const wl_array *arr = p_args[arg_idx].a;

				arg_buf.push_back(arr->size);

				size_t data_begin_idx = arg_buf.size();

				uint32_t words = wl_array_word_offset(arr->size);

				arg_buf.resize(arg_buf.size() + words);
				memcpy(arg_buf.ptr() + data_begin_idx, arr->data, arr->size);
			} break;

				// FDs (h) are encoded out-of-band.
		}

		++arg_idx;
	}

	DEBUG_LOG_WAYLAND_EMBED(vformat("Embedder -> #%s %s", p_socket, stringify_message_body(p_direction, &p_interface, &msg, arg_buf.ptr(), arg_buf.size() * WL_WORD_SIZE, true)));

	send_raw_wayland_message(p_socket, p_id, p_opcode, arg_buf.ptr(), arg_buf.size(), false);

	return OK;
}

uint32_t WaylandEmbedder::new_object(const struct wl_interface *p_interface, int p_version, WaylandObjectData *p_data) {
	uint32_t new_global_id = allocate_global_id();

	DEBUG_LOG_WAYLAND_EMBED_VERBOSE(vformat("New object g0x%x %s", new_global_id, p_interface->name));

	WaylandObject *new_object = get_object(new_global_id);
	tuple_get<0>(*new_object) = p_interface;
	tuple_get<1>(*new_object) = p_version;
	tuple_get<4>(*new_object) = p_data;

	return new_global_id;
}

WaylandEmbedder::WaylandObject *WaylandEmbedder::new_server_object(uint32_t p_global_id, const struct wl_interface *p_interface, int p_version, WaylandObjectData *p_data) {
	// The max ID will never increment more than one at a time, due to the
	// packed nature of IDs. libwayland already does similar assertions so it
	// just makes sense to double-check to avoid messing memory up or
	// allocating a huge buffer for nothing.
	uint32_t stripped_id = p_global_id & ~(0xff000000);

	ERR_FAIL_COND_V_MSG(stripped_id > server_objects.size(), nullptr, "Invalid new server id requested.");
	ERR_FAIL_COND_V_MSG(get_object(p_global_id) && tuple_get<0>(*(get_object(p_global_id))), nullptr, vformat("Tried to create %s g0x%x but it already exists as %s.", p_interface->name, p_global_id, tuple_get<0>(*(get_object(p_global_id)))->name));

	if (stripped_id == server_objects.size()) {
		server_objects.resize(server_objects.size() + 1);
	}

	DEBUG_LOG_WAYLAND_EMBED_VERBOSE(vformat("New server object %s g0x%x", p_interface->name, p_global_id));

	WaylandObject *new_object = get_object(p_global_id);
	tuple_get<0>(*new_object) = p_interface;
	tuple_get<1>(*new_object) = p_version;
	tuple_get<4>(*new_object) = p_data;

	return new_object;
}

void WaylandEmbedder::sync() {
	CRASH_COND_MSG(sync_callback_id, "Sync already in progress.");

	sync_callback_id = allocate_global_id();
	tuple_get<0>(*(get_object(sync_callback_id))) = &wl_callback_interface;
	tuple_get<1>(*(get_object(sync_callback_id))) = 1;
	send_wayland_method(compositor_socket, DISPLAY_ID, wl_display_interface, WL_DISPLAY_SYNC, { wl_arg_object(sync_callback_id) });

	DEBUG_LOG_WAYLAND_EMBED_VERBOSE("Synchronizing");

	while (true) {
		poll_sockets();

		if (!sync_callback_id) {
			// Obj got deleted - sync is done.
			return;
		}
	}
}

// Returns the gid for the newly bound object, or an existing shared object if
// necessary.
uint32_t WaylandEmbedder::wl_registry_bind(uint32_t p_registry_id, uint32_t p_name, int p_version) {
	RegistryGlobalInfo &info = registry_globals[p_name];

	uint32_t id = INVALID_ID;

	if (wl_interface_get_destructor_opcode(tuple_get<0>(info), p_version) < 0) {
		DEBUG_LOG_WAYLAND_EMBED_VERBOSE(vformat("Binding instanced global %s %d", tuple_get<0>(info)->name, p_version));

		// Reusable object.
		if (tuple_get<5>(info).has(p_version) && tuple_get<5>(info)[p_version] != INVALID_ID) {
			DEBUG_LOG_WAYLAND_EMBED_VERBOSE("Already bound.");
			return tuple_get<5>(info)[p_version];
		}

		id = new_object(tuple_get<0>(info), p_version);
		ERR_FAIL_COND_V(id == INVALID_ID, INVALID_ID);

		tuple_get<5>(info)[p_version] = id;
		tuple_get<3>(*(get_object(id))) = true;
	} else {
		DEBUG_LOG_WAYLAND_EMBED_VERBOSE(vformat("Binding global %s as g0x%x version %d", tuple_get<0>(info)->name, id, p_version));
		id = new_object(tuple_get<0>(info), p_version);
	}

	ERR_FAIL_COND_V(id == INVALID_ID, INVALID_ID);

	registry_globals_names[id] = p_name;

	LocalVector<union wl_argument> args;
	args.push_back(wl_arg_uint(tuple_get<2>(info)));
	args.push_back(wl_arg_string(tuple_get<0>(info)->name));
	args.push_back(wl_arg_int(p_version));
	args.push_back(wl_arg_new_id(id));

	Error err = send_wayland_method(compositor_socket, p_registry_id, wl_registry_interface, WL_REGISTRY_BIND, args);
	ERR_FAIL_COND_V_MSG(err != OK, INVALID_ID, "Error while sending bind request.");

	return id;
}

void WaylandEmbedder::seat_name_enter_surface(uint32_t p_seat_name, uint32_t p_wl_surface_id) {
	WaylandObjectData *surf_data = (WaylandObjectData *)tuple_get<4>(*(get_object(p_wl_surface_id)));
	CRASH_COND(surf_data == nullptr);

	Client *client = surf_data->client;
	CRASH_COND(client == nullptr);

	if (!client->local_ids.has(p_wl_surface_id)) {
		DEBUG_LOG_WAYLAND_EMBED_VERBOSE("Called seat_name_enter_surface with an unknown surface");
		return;
	}

	uint32_t local_surface_id = client->get_local_id(p_wl_surface_id);

	DEBUG_LOG_WAYLAND_EMBED_VERBOSE(vformat("KB: Entering surface g0x%x", p_wl_surface_id));

	WaylandObjectData *global_seat_data = (WaylandObjectData *)tuple_get<6>(registry_globals[p_seat_name]);
	ERR_FAIL_NULL(global_seat_data);

	for (uint32_t local_seat_id : client->registry_globals_instances[p_seat_name]) {
		WaylandObjectData *seat_data = (WaylandObjectData *)tuple_get<4>(*(client->get_object(local_seat_id)));
		CRASH_COND(seat_data == nullptr);

		uint32_t local_keyboard_id = client->get_local_id(seat_data->wl_keyboard_id);

		if (local_keyboard_id != INVALID_ID) {
			// TODO: track keys. Not super important at the time of writing, since we
			// don't use that in the engine, although we should.
			// TODO: Accept nullptr for empty array.
			struct wl_array keys;
			wl_array_init(&keys);
			client->send_wl_keyboard_enter(local_keyboard_id, serial_counter++, local_surface_id, &keys);
			wl_array_release(&keys);

			// wl_keyboard::modifiers
			client->send_wl_keyboard_modifiers(local_keyboard_id, serial_counter++, global_seat_data->mods_depressed, global_seat_data->mods_latched, global_seat_data->mods_locked, global_seat_data->group);
		}
	}

	if (client->socket != main_client->socket) {
		main_client->send_godot_embedded_client_window_focus_in(client->embedded_client_id);
	}
}

void WaylandEmbedder::seat_name_leave_surface(uint32_t p_seat_name, uint32_t p_wl_surface_id) {
	WaylandObjectData *surf_data = (WaylandObjectData *)tuple_get<4>(*(get_object(p_wl_surface_id)));
	CRASH_COND(surf_data == nullptr);

	Client *client = surf_data->client;
	CRASH_COND(client == nullptr);

	if (!client->local_ids.has(p_wl_surface_id)) {
		DEBUG_LOG_WAYLAND_EMBED_VERBOSE("Called seat_name_leave_surface with an unknown surface!");
		return;
	}

	uint32_t local_surface_id = client->get_local_id(p_wl_surface_id);

	DEBUG_LOG_WAYLAND_EMBED_VERBOSE(vformat("KB: Leaving surface g0x%x", p_wl_surface_id));

	for (uint32_t local_seat_id : client->registry_globals_instances[p_seat_name]) {
		WaylandObjectData *seat_data = (WaylandObjectData *)tuple_get<4>(*(client->get_object(local_seat_id)));
		CRASH_COND(seat_data == nullptr);

		uint32_t local_keyboard_id = client->get_local_id(seat_data->wl_keyboard_id);

		if (local_keyboard_id != INVALID_ID) {
			client->send_wl_keyboard_leave(local_keyboard_id, serial_counter++, local_surface_id);
		}
	}

	if (client != main_client) {
		main_client->send_godot_embedded_client_window_focus_out(client->embedded_client_id);
	}
}

int WaylandEmbedder::allocate_global_id() {
	uint32_t id = INVALID_ID;
	objects.request(id);
	objects[id] = WaylandObject();

	DEBUG_LOG_WAYLAND_EMBED_VERBOSE(vformat("Allocated new global id g0x%x", id));

#ifdef DEV_ENABLED
	if (id > WAYLAND_EMBED_ID_MAX) {
		// Oh no. Time for debug info!

#ifdef WAYLAND_EMBED_VERBOSE_LOGS_ENABLED
		for (uint32_t i = 1; i < objects.reserved_size(); ++i) {
			WaylandObject &object = objects[id];
			DEBUG_LOG_WAYLAND_EMBED_VERBOSE(vformat(" - g0x%x (#%d): %s version %d, data 0x%x", i, i, tuple_get<0>(object)->name, tuple_get<1>(object), (uintptr_t)tuple_get<4>(object)));
		}
#endif // WAYLAND_EMBED_VERBOSE_LOGS_ENABLED

		CRASH_NOW_MSG("Max ID reached. This might indicate a leak.");
	}
#endif // DEV_ENABLED

	return id;
}

bool WaylandEmbedder::global_surface_is_window(uint32_t p_wl_surface_id) {
	WaylandObject *surface_object = get_object(p_wl_surface_id);
	ERR_FAIL_NULL_V(surface_object, false);
	if (tuple_get<0>(*surface_object) != &wl_surface_interface || tuple_get<4>(*surface_object) == nullptr) {
		return false;
	}

	WaylandObjectData *surface_data = (WaylandObjectData *)tuple_get<4>(*surface_object);
	if (!surface_data->role_object_handle.get()) {
		return false;
	}

	WaylandObject *role_object = surface_data->role_object_handle.get();

	return (role_object && tuple_get<0>(*role_object) == &xdg_toplevel_interface);
}

bool WaylandEmbedder::handle_generic_msg(Client *client, const WaylandObject *p_object, const struct wl_message *message, const msg_info *info, uint32_t *buf, uint32_t instance_id) {
	// We allow client-less events.
	CRASH_COND(client == nullptr && tuple_get<4>(*info) == ProxyDirection::COMPOSITOR);

	ERR_FAIL_NULL_V(p_object, false);

	bool valid = true;

	// Let's strip the header.
	uint32_t *body = buf + 2;

	size_t arg_idx = 0;
	size_t buf_idx = 0;
	size_t last_str_buf_idx = -1;
	uint32_t last_str_len = 0;
	for (size_t i = 0; i < strlen(message->signature); ++i) {
		ERR_FAIL_COND_V(buf_idx > (tuple_get<1>(*info) / sizeof *body), false);

		char sym = message->signature[i];
		if (sym >= '0' && sym <= '?') {
			// We don't care about version notices and nullability symbols. We can skip
			// those.
			continue;
		}

		switch (sym) {
			case 'a': {
				uint32_t array_len = body[buf_idx];

				// We can't obviously go forward by just one byte. Let's skip to the end of
				// the array.
				buf_idx += wl_array_word_offset(array_len);
			} break;

			case 's': {
				uint32_t string_len = body[buf_idx];

				last_str_buf_idx = buf_idx;
				last_str_len = string_len;

				// Same as the array.
				buf_idx += wl_array_word_offset(string_len);
			} break;

			case 'n': {
				uint32_t arg = body[buf_idx];

				const struct wl_interface *new_interface = message->types[arg_idx];
				uint32_t new_version = tuple_get<1>(*p_object);

				if (!new_interface && last_str_len != 0) {
					// When the protocol definition does not define an interface it reports a
					// string and an unsigned integer representing the interface and the
					// version requested.
					new_interface = wl_interface_from_string((char *)(body + last_str_buf_idx + 1), last_str_len);
					new_version = body[arg_idx - 1];
				}

				if (new_interface == nullptr) {
#ifdef WAYLAND_EMBED_VERBOSE_LOGS_ENABLED
					if (last_str_len > 0) {
						DEBUG_LOG_WAYLAND_EMBED_VERBOSE(vformat("Unknown interface %s, marking packet as invalid.", (char *)(body + last_str_buf_idx + 1)));
					} else {
						DEBUG_LOG_WAYLAND_EMBED_VERBOSE("Unknown interface, marking packet as invalid.");
					}
#endif
					valid = false;
					break;
				}

				if (tuple_get<4>(*info) == ProxyDirection::COMPOSITOR) {
					// FIXME: Create objects only if the packet is valid.
					uint32_t new_local_id = arg;
					body[buf_idx] = client->new_object(new_local_id, new_interface, new_version);

					if (body[buf_idx] == INVALID_ID) {
						valid = false;
						break;
					}

				} else if (tuple_get<4>(*info) == ProxyDirection::CLIENT) {
					uint32_t new_global_id = arg;

					if (client) {
						body[buf_idx] = client->new_server_object(new_global_id, new_interface, new_version);
					} else {
						new_server_object(new_global_id, new_interface, new_version);
					}

					if (body[buf_idx] == INVALID_ID) {
						valid = false;
						break;
					}
				}
			} break;

			case 'o': {
				if (!client) {
					break;
				}

				uint32_t obj_id = body[buf_idx];
				if (obj_id == 0) {
					// Object arguments can be nil.
					break;
				}

				if (tuple_get<4>(*info) == ProxyDirection::CLIENT) {
					if (!client->local_ids.has(obj_id)) {
						DEBUG_LOG_WAYLAND_EMBED_VERBOSE(vformat("Object argument g0x%x not found, marking packet as invalid.", obj_id));
						valid = false;
						break;
					}
					body[buf_idx] = instance_id != INVALID_ID ? instance_id : client->get_local_id(obj_id);
				} else if (tuple_get<4>(*info) == ProxyDirection::COMPOSITOR) {
					if (!client->global_ids.has(obj_id)) {
						DEBUG_LOG_WAYLAND_EMBED_VERBOSE(vformat("Object argument l0x%x not found, marking packet as invalid.", obj_id));
						valid = false;
						break;
					}
					body[buf_idx] = client->get_global_id(obj_id);
				}
			} break;
		}

		++arg_idx;
		++buf_idx;
	}

	return valid;
}

WaylandEmbedder::MessageStatus WaylandEmbedder::handle_request(LocalObjectHandle p_object, uint32_t p_opcode, const uint32_t *msg_data, size_t msg_len) {
	ERR_FAIL_COND_V(!p_object.is_valid(), MessageStatus::HANDLED);

	WaylandObject *object = p_object.get();
	Client *client = p_object.get_client();

	ERR_FAIL_NULL_V(object, MessageStatus::HANDLED);

	// NOTE: Global ID may be null.
	uint32_t global_id = p_object.get_global_id();
	uint32_t local_id = p_object.get_local_id();

	ERR_FAIL_NULL_V(tuple_get<0>(*object), MessageStatus::ERROR);
	const struct wl_interface *interface = tuple_get<0>(*object);

	ERR_FAIL_COND_V((int)p_opcode >= interface->method_count, MessageStatus::ERROR);
	const struct wl_message message = interface->methods[p_opcode];

	const uint32_t *body = msg_data + 2;
	size_t body_len = msg_len - (WL_WORD_SIZE * 2);

	DEBUG_LOG_WAYLAND_EMBED(vformat("Client #%d -> %s l0x%x g0x%x", client->socket, stringify_message_body(ProxyDirection::COMPOSITOR, interface, &message, body, body_len), local_id, global_id));

	if (registry_globals_names.has(global_id)) {
		int global_name = registry_globals_names[global_id];
		ERR_FAIL_COND_V(!registry_globals.has(global_name), MessageStatus::ERROR);
		RegistryGlobalInfo &global_info = registry_globals[global_name];

		if (tuple_get<3>(global_info)) {
			DEBUG_LOG_WAYLAND_EMBED_VERBOSE("Skipping request for destroyed global object");
			return MessageStatus::HANDLED;
		}
	}

	if (tuple_get<0>(*object) == &wl_display_interface && p_opcode == WL_DISPLAY_GET_REGISTRY) {
		// The gist of this is that the registry is a global and the compositor can
		// quite simply take for granted that a single client can access any global
		// bound from any  Let's remove all doubts by using a single
		// registry (also for efficiency) and doing fancy remaps.
		uint32_t local_registry_id = body[0];

		// Note that the registry has already been allocated in the initialization
		// routine.

		for (KeyValue<uint32_t, RegistryGlobalInfo> &pair : registry_globals) {
			uint32_t global_name = pair.key;
			RegistryGlobalInfo &global_info = pair.value;

			if (tuple_get<3>(global_info)) {
				continue;
			}

			const struct wl_interface *global_interface = tuple_get<0>(global_info);

			if (client != main_client && embedded_interface_deny_list.has(global_interface)) {
				DEBUG_LOG_WAYLAND_EMBED_VERBOSE(vformat("Skipped global announcement %s for embedded client.", global_interface->name));
				continue;
			}

			client->send_wl_registry_global(local_registry_id, global_name, global_interface->name, tuple_get<1>(global_info));
		}

		client->wl_registry_instances.insert(local_registry_id);
		client->new_global_instance(local_registry_id, REGISTRY_ID, &wl_registry_interface, 1);

		return MessageStatus::HANDLED;
	}

	if (tuple_get<0>(*object) == &wl_registry_interface) {
		if (p_opcode == WL_REGISTRY_BIND) {
			// [Request] wl_registry::bind(usun)
			uint32_t global_name = body[0];
			uint32_t interface_name_len = body[1];
			//const char *interface_name = (const char *)(body + 2);
			uint32_t version = body[2 + wl_array_word_offset(interface_name_len)];
			uint32_t new_local_id_idx = 2 + wl_array_word_offset(interface_name_len) + 1;
			uint32_t new_local_id = body[new_local_id_idx];

			if (!registry_globals.has(global_name)) {
				socket_error(client->socket, local_id, WL_DISPLAY_ERROR_INVALID_METHOD, vformat("Invalid global object #%d", global_name));
				return MessageStatus::HANDLED;
			}

			RegistryGlobalInfo &global_info = registry_globals[global_name];
			ERR_FAIL_NULL_V(tuple_get<0>(global_info), MessageStatus::ERROR);

			version = MIN(tuple_get<1>(global_info), version);

			if (tuple_get<0>(global_info) == &godot_embedding_compositor_interface) {
				if (!client->registry_globals_instances.has(global_name)) {
					client->registry_globals_instances[global_name] = {};
				}

				client->registry_globals_instances[global_name].insert(new_local_id);
				++tuple_get<4>(global_info);
				DEBUG_LOG_WAYLAND_EMBED_VERBOSE("Bound embedded compositor interface.");
				client->new_fake_object(new_local_id, &godot_embedding_compositor_interface, 1);
				return MessageStatus::HANDLED;
			}

			WaylandObject *instance = nullptr;

			client->registry_globals_instances[global_name].insert(new_local_id);
			++tuple_get<4>(global_info);

			if (!client->registry_globals_instances.has(global_name)) {
				client->registry_globals_instances[global_name] = {};
			}

			uint32_t bind_gid = wl_registry_bind(REGISTRY_ID, global_name, version);
			if (bind_gid == INVALID_ID) {
				socket_error(client->socket, local_id, WL_DISPLAY_ERROR_IMPLEMENTATION, "Bind failed.");
				return MessageStatus::HANDLED;
			}

			WaylandObject *bind_obj = get_object(bind_gid);
			if (bind_obj == nullptr) {
				socket_error(client->socket, local_id, WL_DISPLAY_ERROR_IMPLEMENTATION, "Bind failed.");
				return MessageStatus::HANDLED;
			}

			if (!tuple_get<3>(*bind_obj)) {
				client->bind_global_id(bind_gid, new_local_id);
				instance = bind_obj;
			} else {
				instance = client->new_global_instance(new_local_id, tuple_get<5>(global_info)[version], tuple_get<0>(global_info), version);
				DEBUG_LOG_WAYLAND_EMBED_VERBOSE(vformat("Instancing global #%d iface %s ver %d new id l0x%x g0x%x", global_name, tuple_get<0>(global_info)->name, version, new_local_id, tuple_get<5>(global_info)[version]));

				// Some interfaces report their state as soon as they're bound. Since
				// instances are handled by us, we need to track and report the relevant
				// data ourselves.
				if (tuple_get<0>(global_info) == &wl_drm_interface) {
					Error err = client->handle_wl_drm_bind(new_local_id, (WaylandObjectData *)tuple_get<6>(global_info));
					if (err != OK) {
						return MessageStatus::ERROR;
					}
				} else if (tuple_get<0>(global_info) == &wl_shm_interface) {
					WaylandObjectData *global_data = (WaylandObjectData *)tuple_get<6>(global_info);
					ERR_FAIL_NULL_V(global_data, MessageStatus::ERROR);

					for (uint32_t format : global_data->formats) {
						client->send_wl_shm_format(new_local_id, format);
					}
				}
			}

			ERR_FAIL_NULL_V(instance, MessageStatus::UNHANDLED);

			if (tuple_get<0>(global_info) == &wl_seat_interface) {
				WaylandObjectData *new_data = memnew(WaylandObjectData);
				tuple_get<4>(*instance) = new_data;
			}

			return MessageStatus::HANDLED;
		}
	}

	if (tuple_get<0>(*object) == &wl_compositor_interface && p_opcode == WL_COMPOSITOR_CREATE_SURFACE) {
		uint32_t new_local_id = body[0];

		WaylandObjectData *data = memnew(WaylandObjectData);
		data->client = client;

		uint32_t new_global_id = client->new_object(new_local_id, &wl_surface_interface, tuple_get<1>(*object), data);
		ERR_FAIL_COND_V(new_global_id == INVALID_ID, MessageStatus::HANDLED);

		DEBUG_LOG_WAYLAND_EMBED_VERBOSE(vformat("Keeping track of surface l0x%x g0x%x.", new_local_id, new_global_id));

		send_wayland_method(compositor_socket, global_id, wl_compositor_interface, WL_COMPOSITOR_CREATE_SURFACE, { wl_arg_object(new_global_id) });
		return MessageStatus::HANDLED;
	}

	if (tuple_get<0>(*object) == &wl_surface_interface) {
		WaylandObjectData *surface_data = (WaylandObjectData *)tuple_get<4>(*object);
		ERR_FAIL_NULL_V(surface_data, MessageStatus::ERROR);

		if (p_opcode == WL_SURFACE_DESTROY) {
			for (uint32_t wl_seat_name : wl_seat_names) {
				WaylandObjectData *global_seat_data = (WaylandObjectData *)tuple_get<6>(registry_globals[wl_seat_name]);
				ERR_FAIL_NULL_V(global_seat_data, MessageStatus::ERROR);

				if (global_seat_data->pointed_surface_id == global_id) {
					global_seat_data->pointed_surface_id = INVALID_ID;
				}

				if (global_seat_data->focused_surface_id == global_id) {
					global_seat_data->focused_surface_id = INVALID_ID;
				}
			}
		} else if (p_opcode == WL_SURFACE_COMMIT) {
			if (surface_data->role_object_handle.is_valid()) {
				WaylandObject *role_object = surface_data->role_object_handle.get();
				if (role_object && tuple_get<0>(*role_object)) {
					DEBUG_LOG_WAYLAND_EMBED_VERBOSE(vformat("!!!!! Committed surface g0x%x with role object %s id l0x%x", global_id, tuple_get<0>(*role_object)->name, surface_data->role_object_handle.get_local_id()));
				}

				if (role_object && tuple_get<0>(*role_object) == &xdg_toplevel_interface) {
					WaylandObjectData *toplevel_data = (WaylandObjectData *)tuple_get<4>(*role_object);
					ERR_FAIL_NULL_V(toplevel_data, MessageStatus::ERROR);
					// xdg shell spec requires clients to first send data and then commit the
					// surface.

					if (toplevel_data->is_embedded() && !toplevel_data->configured) {
						toplevel_data->configured = true;
						client->send_xdg_surface_configure(toplevel_data->xdg_surface_handle.get_local_id(), serial_counter++);
					}
				}
			}

			send_wayland_method(compositor_socket, global_id, wl_surface_interface, WL_SURFACE_COMMIT, {});
			return MessageStatus::HANDLED;
		}
	}

	if (tuple_get<0>(*object) == &wl_seat_interface) {
		uint32_t global_seat_name = registry_globals_names[global_id];

		RegistryGlobalInfo &seat_global_info = registry_globals[global_seat_name];
		WaylandObjectData *global_data = (WaylandObjectData *)tuple_get<6>(seat_global_info);
		ERR_FAIL_NULL_V(global_data, MessageStatus::ERROR);

		WaylandObjectData *instance_data = (WaylandObjectData *)tuple_get<4>(*object);
		ERR_FAIL_NULL_V(instance_data, MessageStatus::ERROR);

		if (p_opcode == WL_SEAT_GET_POINTER) {
			ERR_FAIL_COND_V(global_id == INVALID_ID, MessageStatus::ERROR);
			// [Request] wl_seat::get_pointer(n);
			uint32_t new_local_id = body[0];

			WaylandObjectData *new_data = memnew(WaylandObjectData);
			new_data->wl_seat_id = global_id;

			uint32_t new_global_id = client->new_object(new_local_id, &wl_pointer_interface, tuple_get<1>(*object), new_data);
			ERR_FAIL_COND_V(new_global_id == INVALID_ID, MessageStatus::HANDLED);

			instance_data->wl_pointer_id = new_global_id;

			send_wayland_method(compositor_socket, global_id, wl_seat_interface, WL_SEAT_GET_POINTER, { wl_arg_new_id(new_global_id) });

			return MessageStatus::HANDLED;
		}

		if (p_opcode == WL_SEAT_GET_KEYBOARD) {
			ERR_FAIL_COND_V(global_id == INVALID_ID, MessageStatus::ERROR);
			// [Request] wl_seat::get_keyboard(n);
			uint32_t new_local_id = body[0];

			WaylandObjectData *new_data = memnew(WaylandObjectData);
			new_data->wl_seat_id = global_id;

			uint32_t new_global_id = client->new_object(new_local_id, &wl_keyboard_interface, tuple_get<1>(*object), new_data);
			ERR_FAIL_COND_V(new_global_id == INVALID_ID, MessageStatus::HANDLED);

			instance_data->wl_keyboard_id = new_global_id;

			send_wayland_method(compositor_socket, global_id, wl_seat_interface, WL_SEAT_GET_KEYBOARD, { wl_arg_new_id(new_global_id) });

			return MessageStatus::HANDLED;
		}

		if (p_opcode == WL_SEAT_GET_TOUCH) {
			ERR_FAIL_COND_V(global_id == INVALID_ID, MessageStatus::ERROR);
			// [Request] wl_seat::get_touch(n);
			uint32_t new_local_id = body[0];

			WaylandObjectData *new_data = memnew(WaylandObjectData);
			new_data->wl_seat_id = global_id;

			uint32_t new_global_id = client->new_object(new_local_id, &wl_touch_interface, tuple_get<1>(*object), new_data);
			ERR_FAIL_COND_V(new_global_id == INVALID_ID, MessageStatus::HANDLED);

			instance_data->wl_touch_id = new_global_id;

			send_wayland_method(compositor_socket, global_id, wl_seat_interface, WL_SEAT_GET_TOUCH, { wl_arg_new_id(new_global_id) });

			return MessageStatus::HANDLED;
		}
	}

	if (tuple_get<0>(*object) == &xdg_wm_base_interface) {
		if (p_opcode == XDG_WM_BASE_CREATE_POSITIONER) {
			uint32_t new_local_id = body[0];
			uint32_t new_global_id = client->new_object(new_local_id, &xdg_positioner_interface, tuple_get<1>(*object), memnew(WaylandObjectData));
			ERR_FAIL_COND_V(new_global_id == INVALID_ID, MessageStatus::HANDLED);

			send_wayland_method(compositor_socket, global_id, xdg_wm_base_interface, XDG_WM_BASE_CREATE_POSITIONER, { wl_arg_new_id(new_global_id) });
			return MessageStatus::HANDLED;
		}

		if (p_opcode == XDG_WM_BASE_GET_XDG_SURFACE) {
			// [Request] xdg_wm_base::get_xdg_surface(no).
			uint32_t new_local_id = body[0];
			uint32_t surface_id = body[1];

			uint32_t global_surface_id = client->get_global_id(surface_id);

			bool fake = (client != main_client);

			WaylandObjectData *data = memnew(WaylandObjectData);
			data->wl_surface_id = global_surface_id;

			if (fake) {
				client->new_fake_object(new_local_id, &xdg_surface_interface, tuple_get<1>(*object), data);
				DEBUG_LOG_WAYLAND_EMBED_VERBOSE(vformat("Created fake xdg_surface l0x%x for surface l0x%x", new_local_id, surface_id));
			} else {
				uint32_t new_global_id = client->new_object(new_local_id, &xdg_surface_interface, tuple_get<1>(*object), data);
				ERR_FAIL_COND_V(new_global_id == INVALID_ID, MessageStatus::HANDLED);

				DEBUG_LOG_WAYLAND_EMBED_VERBOSE(vformat("Created real xdg_surface l0x%x g0x%x for surface l0x%x", new_local_id, new_global_id, surface_id));

				send_wayland_method(compositor_socket, global_id, xdg_wm_base_interface, XDG_WM_BASE_GET_XDG_SURFACE, { wl_arg_new_id(new_global_id), wl_arg_object(global_surface_id) });
			}

			return MessageStatus::HANDLED;
		}
	}

	if (tuple_get<0>(*object) == &xdg_surface_interface) {
		WaylandObjectData *xdg_surf_data = (WaylandObjectData *)tuple_get<4>(*object);
		ERR_FAIL_NULL_V(xdg_surf_data, MessageStatus::ERROR);

		WaylandObjectData *surface_data = (WaylandObjectData *)tuple_get<4>(*(get_object(xdg_surf_data->wl_surface_id)));
		ERR_FAIL_NULL_V(surface_data, MessageStatus::ERROR);

		bool is_embedded = client->fake_objects.has(local_id);

		if (p_opcode == XDG_SURFACE_GET_POPUP) {
			// [Request] xdg_surface::get_popup(no?o).

			uint32_t new_local_id = body[0];
			uint32_t local_parent_id = body[1];
			uint32_t local_positioner_id = body[2];

			surface_data->role_object_handle = LocalObjectHandle(client, new_local_id);

			WaylandObjectData *popup_data = memnew(WaylandObjectData);
			popup_data->parent_handle = LocalObjectHandle(client, local_parent_id);

			if (!is_embedded) {
				uint32_t new_global_id = client->new_object(new_local_id, &xdg_popup_interface, tuple_get<1>(*object), popup_data);
				ERR_FAIL_COND_V(new_global_id == INVALID_ID, MessageStatus::HANDLED);

				uint32_t global_parent_id = client->get_global_id(local_parent_id);
				uint32_t global_positioner_id = client->get_global_id(local_positioner_id);
				send_wayland_method(compositor_socket, global_id, xdg_surface_interface, XDG_SURFACE_GET_POPUP, { wl_arg_new_id(new_global_id), wl_arg_object(global_parent_id), wl_arg_object(global_positioner_id) });

				return MessageStatus::HANDLED;
			}

			{
				// Popups are real, time to actually instantiate an xdg_surface.
				WaylandObject copy = *object;
				client->fake_objects.erase(local_id);

				global_id = client->new_object(local_id, tuple_get<0>(copy), tuple_get<1>(copy), tuple_get<4>(copy));
				ERR_FAIL_COND_V(global_id == INVALID_ID, MessageStatus::HANDLED);
				object = get_object(global_id);

				// xdg_wm_base::get_xdg_surface(no);
				send_wayland_method(compositor_socket, xdg_wm_base_id, xdg_wm_base_interface, XDG_WM_BASE_GET_XDG_SURFACE, { wl_arg_new_id(global_id), wl_arg_object(xdg_surf_data->wl_surface_id) });
			}

			uint32_t new_global_id = client->new_object(new_local_id, &xdg_popup_interface, tuple_get<1>(*object), popup_data);
			ERR_FAIL_COND_V(new_global_id == INVALID_ID, MessageStatus::HANDLED);

			uint32_t global_parent_id = INVALID_ID;
			if (local_parent_id != INVALID_ID) {
				WaylandObjectData *parent_xdg_surf_data = (WaylandObjectData *)tuple_get<4>(*(client->get_object(local_parent_id)));
				ERR_FAIL_NULL_V(parent_xdg_surf_data, MessageStatus::ERROR);

				WaylandObjectData *parent_surface_data = (WaylandObjectData *)tuple_get<4>(*(get_object(parent_xdg_surf_data->wl_surface_id)));
				ERR_FAIL_NULL_V(parent_surface_data, MessageStatus::ERROR);

				WaylandObject *parent_role_obj = parent_surface_data->role_object_handle.get();
				ERR_FAIL_NULL_V(parent_role_obj, MessageStatus::ERROR);

				WaylandObjectData *pos_data = (WaylandObjectData *)tuple_get<4>(*(client->get_object(local_positioner_id)));
				ERR_FAIL_NULL_V(pos_data, MessageStatus::ERROR);

				if (tuple_get<0>(*parent_role_obj) == &xdg_toplevel_interface) {
					WaylandObjectData *parent_toplevel_data = (WaylandObjectData *)tuple_get<4>(*parent_role_obj);
					ERR_FAIL_NULL_V(parent_toplevel_data, MessageStatus::ERROR);

					if (parent_toplevel_data->is_embedded()) {
						// Embedded windows are subsurfaces of a parent window. We need to
						// "redirect" the popup request on the parent window and adjust the
						// positioner properly if needed.

						WaylandObjectData *main_parent_toplevel_data = (WaylandObjectData *)tuple_get<4>(*parent_toplevel_data->parent_handle.get());
						ERR_FAIL_NULL_V(main_parent_toplevel_data, MessageStatus::ERROR);

						global_parent_id = main_parent_toplevel_data->xdg_surface_handle.get_global_id();

						WaylandObjectData *subsurf_data = (WaylandObjectData *)tuple_get<4>(*(get_object(parent_toplevel_data->wl_subsurface_id)));
						ERR_FAIL_NULL_V(subsurf_data, MessageStatus::ERROR);

						Point2i adj_pos = subsurf_data->position + pos_data->anchor_rect.position;

						// xdg_positioner::set_anchor_rect
						send_wayland_method(compositor_socket, client->get_global_id(local_positioner_id), xdg_positioner_interface, XDG_POSITIONER_SET_ANCHOR_RECT, { wl_arg_uint(adj_pos.x), wl_arg_uint(adj_pos.y), wl_arg_uint(pos_data->anchor_rect.size.width), wl_arg_uint(pos_data->anchor_rect.size.height) });
					}
				} else {
					global_parent_id = client->get_global_id(local_parent_id);
				}
			}

			send_wayland_method(compositor_socket, global_id, xdg_surface_interface, XDG_SURFACE_GET_POPUP, { wl_arg_new_id(new_global_id), wl_arg_object(global_parent_id), wl_arg_object(client->get_global_id(local_positioner_id)) });
			return MessageStatus::HANDLED;
		}

		if (p_opcode == XDG_SURFACE_GET_TOPLEVEL) {
			// [Request] xdg_surface::get_toplevel(n).
			uint32_t new_local_id = body[0];

			surface_data->role_object_handle = LocalObjectHandle(client, new_local_id);

			WaylandObjectData *data = memnew(WaylandObjectData);
			data->xdg_surface_handle = LocalObjectHandle(client, local_id);

			if (is_embedded) {
				client->new_fake_object(new_local_id, &xdg_toplevel_interface, tuple_get<1>(*object), data);
				client->embedded_window_id = new_local_id;

				main_client->send_godot_embedded_client_window_embedded(client->embedded_client_id);
			} else {
				uint32_t new_global_id = client->new_object(new_local_id, &xdg_toplevel_interface, tuple_get<1>(*object), data);
				ERR_FAIL_COND_V(new_global_id == INVALID_ID, MessageStatus::HANDLED);

				if (main_toplevel_id == 0) {
					main_toplevel_id = new_global_id;
					DEBUG_LOG_WAYLAND_EMBED_VERBOSE(vformat("main toplevel set to gx0%x.", main_toplevel_id));
				}

				send_wayland_method(compositor_socket, global_id, xdg_surface_interface, XDG_SURFACE_GET_TOPLEVEL, { wl_arg_new_id(new_global_id) });
			}

			return MessageStatus::HANDLED;
		}
	}

	if (tuple_get<0>(*object) == &xdg_positioner_interface) {
		WaylandObjectData *pos_data = (WaylandObjectData *)tuple_get<4>(*object);
		ERR_FAIL_NULL_V(pos_data, MessageStatus::ERROR);

		if (p_opcode == XDG_POSITIONER_SET_ANCHOR_RECT) {
			// Args: int x, int y, int width, int height.
			pos_data->anchor_rect = Rect2i(body[0], body[1], body[2], body[3]);

			send_wayland_method(compositor_socket, global_id, xdg_positioner_interface, XDG_POSITIONER_SET_ANCHOR_RECT, { wl_arg_int(body[0]), wl_arg_int(body[1]), wl_arg_int(body[2]), wl_arg_int(body[3]) });
			return MessageStatus::HANDLED;
		}
	}

	if (tuple_get<0>(*object) == &xdg_toplevel_interface && p_opcode == XDG_TOPLEVEL_DESTROY) {
		if (client->fake_objects.has(local_id)) {
			WaylandObjectData *data = (WaylandObjectData *)tuple_get<4>(*object);
			ERR_FAIL_NULL_V(data, MessageStatus::ERROR);

			WaylandObjectData *xdg_surf_data = nullptr;
			if (data->xdg_surface_handle.is_valid()) {
				xdg_surf_data = (WaylandObjectData *)tuple_get<4>(*data->xdg_surface_handle.get());
				ERR_FAIL_NULL_V(xdg_surf_data, MessageStatus::ERROR);
			}
			ERR_FAIL_NULL_V(xdg_surf_data, MessageStatus::ERROR);

			WaylandObjectData *parent_xdg_surf_data = nullptr;
			{
				WaylandObjectData *parent_data = nullptr;
				if (data->parent_handle.get()) {
					parent_data = (WaylandObjectData *)tuple_get<4>(*data->parent_handle.get());
					ERR_FAIL_NULL_V(parent_data, MessageStatus::ERROR);
				}

				if (parent_data && parent_data->xdg_surface_handle.get()) {
					parent_xdg_surf_data = (WaylandObjectData *)tuple_get<4>(*parent_data->xdg_surface_handle.get());
					ERR_FAIL_NULL_V(parent_xdg_surf_data, MessageStatus::ERROR);
				}
			}

			for (uint32_t wl_seat_name : wl_seat_names) {
				WaylandObjectData *global_seat_data = (WaylandObjectData *)tuple_get<6>(registry_globals[wl_seat_name]);
				ERR_FAIL_NULL_V(global_seat_data, MessageStatus::ERROR);

				if (global_seat_data->focused_surface_id == xdg_surf_data->wl_surface_id) {
					if (xdg_surf_data) {
						seat_name_leave_surface(wl_seat_name, xdg_surf_data->wl_surface_id);
					}

					if (parent_xdg_surf_data) {
						seat_name_enter_surface(wl_seat_name, parent_xdg_surf_data->wl_surface_id);
					}
				}
			}

			// FIXME: ??????
			send_wayland_method(client->socket, local_id, xdg_toplevel_interface, XDG_TOPLEVEL_DESTROY, {});

			if (local_id == client->embedded_window_id) {
				client->embedded_window_id = 0;
			}

			if (data->wl_subsurface_id != INVALID_ID) {
				send_wayland_method(compositor_socket, data->wl_subsurface_id, wl_subsurface_interface, WL_SUBSURFACE_DESTROY, {});
			}

			client->delete_object(local_id);

			return MessageStatus::HANDLED;
		}
	}

	if (interface == &zwp_tablet_manager_v2_interface) {
		if (p_opcode == ZWP_TABLET_MANAGER_V2_GET_TABLET_SEAT) {
			uint32_t new_local_id = body[0];
			LocalObjectHandle seat = LocalObjectHandle(client, body[1]);

			WaylandObjectData *seat_data = memnew(WaylandObjectData);
			seat_data->wl_seat_name = registry_globals_names[seat.get_global_id()];

			uint32_t new_global_id = client->new_object(new_local_id, &zwp_tablet_seat_v2_interface, tuple_get<1>(*object), seat_data);
			ERR_FAIL_COND_V(new_global_id == INVALID_ID, MessageStatus::ERROR);

			send_wayland_method(compositor_socket, global_id, zwp_tablet_manager_v2_interface, ZWP_TABLET_MANAGER_V2_GET_TABLET_SEAT, { wl_arg_new_id(new_global_id), wl_arg_object(seat.get_global_id()) });
			return MessageStatus::HANDLED;
		}
	}

	if (interface == &godot_embedded_client_interface) {
		WaylandObjectData *eclient_data = (WaylandObjectData *)tuple_get<4>(*object);
		ERR_FAIL_NULL_V(eclient_data, MessageStatus::ERROR);

		Client *eclient = eclient_data->client;
		ERR_FAIL_NULL_V(eclient, MessageStatus::ERROR);

		if (p_opcode == GODOT_EMBEDDED_CLIENT_DESTROY) {
			if (!eclient_data->disconnected) {
				close(eclient->socket);
			}

			client->delete_object(local_id);

			return MessageStatus::HANDLED;
		}

		if (eclient_data->disconnected) {
			// Object is inert.
			return MessageStatus::HANDLED;
		}

		ERR_FAIL_COND_V(eclient->embedded_window_id == 0, MessageStatus::ERROR);

		WaylandObjectData *toplevel_data = (WaylandObjectData *)tuple_get<4>(*(eclient->get_object(eclient->embedded_window_id)));
		ERR_FAIL_NULL_V(toplevel_data, MessageStatus::ERROR);

		if (p_opcode == GODOT_EMBEDDED_CLIENT_SET_EMBEDDED_WINDOW_RECT && toplevel_data->wl_subsurface_id != INVALID_ID) {
			uint32_t x = body[0];
			uint32_t y = body[1];
			uint32_t width = body[2];
			uint32_t height = body[3];

			WaylandObjectData *subsurf_data = (WaylandObjectData *)tuple_get<4>(*(get_object(toplevel_data->wl_subsurface_id)));
			ERR_FAIL_NULL_V(subsurf_data, MessageStatus::ERROR);

			toplevel_data->size.width = width;
			toplevel_data->size.height = height;

			subsurf_data->position.x = x;
			subsurf_data->position.y = y;

			send_wayland_method(compositor_socket, toplevel_data->wl_subsurface_id, wl_subsurface_interface, WL_SUBSURFACE_SET_POSITION, { wl_arg_int(x), wl_arg_int(y) });

			// TODO: Accept nullptr for empty array.
			struct wl_array states;
			wl_array_init(&states);
			eclient->send_xdg_toplevel_configure(eclient->embedded_window_id, width, height, &states);
			wl_array_release(&states);

			eclient->send_xdg_surface_configure(toplevel_data->xdg_surface_handle.get_local_id(), configure_serial_counter++);

			return MessageStatus::HANDLED;
		} else if (p_opcode == GODOT_EMBEDDED_CLIENT_SET_EMBEDDED_WINDOW_PARENT) {
			uint32_t main_client_parent_id = body[0];

			if (toplevel_data->parent_handle.get_local_id() == main_client_parent_id) {
				return MessageStatus::HANDLED;
			}

			if (main_client_parent_id == INVALID_ID && toplevel_data->wl_subsurface_id != INVALID_ID) {
				// Window hiding logic.

				send_wayland_method(compositor_socket, toplevel_data->wl_subsurface_id, wl_subsurface_interface, WL_SUBSURFACE_DESTROY, {});

				toplevel_data->parent_handle.invalidate();
				toplevel_data->wl_subsurface_id = INVALID_ID;

				return MessageStatus::HANDLED;
			}

			WaylandObjectData *parent_toplevel_data = (WaylandObjectData *)tuple_get<4>(*(client->get_object(main_client_parent_id)));
			ERR_FAIL_NULL_V(parent_toplevel_data, MessageStatus::ERROR);
			WaylandObjectData *parent_xdg_surf_data = (WaylandObjectData *)tuple_get<4>(*parent_toplevel_data->xdg_surface_handle.get());
			ERR_FAIL_NULL_V(parent_xdg_surf_data, MessageStatus::ERROR);

			WaylandObjectData *xdg_surf_data = (WaylandObjectData *)tuple_get<4>(*toplevel_data->xdg_surface_handle.get());
			ERR_FAIL_NULL_V(xdg_surf_data, MessageStatus::ERROR);

			if (toplevel_data->wl_subsurface_id != INVALID_ID) {
				send_wayland_method(compositor_socket, toplevel_data->wl_subsurface_id, wl_subsurface_interface, WL_SUBSURFACE_DESTROY, {});
			}

			uint32_t new_sub_id = allocate_global_id();
			WaylandObject *new_sub_object = get_object(new_sub_id);
			tuple_get<0>(*new_sub_object) = &wl_subsurface_interface;
			tuple_get<4>(*new_sub_object) = memnew(WaylandObjectData);
			tuple_get<1>(*new_sub_object) = tuple_get<1>(*(get_object(wl_subcompositor_id)));

			toplevel_data->wl_subsurface_id = new_sub_id;
			toplevel_data->parent_handle = LocalObjectHandle(main_client, main_client_parent_id);

			DEBUG_LOG_WAYLAND_EMBED_VERBOSE(vformat("Binding subsurface g0x%x.", new_sub_id));

			send_wayland_method(compositor_socket, wl_subcompositor_id, wl_subcompositor_interface, WL_SUBCOMPOSITOR_GET_SUBSURFACE, { wl_arg_new_id(new_sub_id), wl_arg_object(xdg_surf_data->wl_surface_id), wl_arg_object(parent_xdg_surf_data->wl_surface_id) });

			send_wayland_method(compositor_socket, new_sub_id, wl_subsurface_interface, WL_SUBSURFACE_SET_DESYNC, {});

			return MessageStatus::HANDLED;
		} else if (p_opcode == GODOT_EMBEDDED_CLIENT_FOCUS_WINDOW) {
			WaylandObjectData *xdg_surf_data = (WaylandObjectData *)tuple_get<4>(*toplevel_data->xdg_surface_handle.get());
			ERR_FAIL_NULL_V(xdg_surf_data, MessageStatus::ERROR);

			for (uint32_t wl_seat_name : wl_seat_names) {
				RegistryGlobalInfo &global_seat_info = registry_globals[wl_seat_name];
				WaylandObjectData *global_seat_data = (WaylandObjectData *)tuple_get<6>(global_seat_info);

				if (global_seat_data->focused_surface_id != INVALID_ID) {
					seat_name_leave_surface(wl_seat_name, global_seat_data->focused_surface_id);
				}
				global_seat_data->focused_surface_id = xdg_surf_data->wl_surface_id;

				seat_name_enter_surface(wl_seat_name, xdg_surf_data->wl_surface_id);
			}
		} else if (p_opcode == GODOT_EMBEDDED_CLIENT_EMBEDDED_WINDOW_REQUEST_CLOSE) {
			eclient->send_xdg_toplevel_close(eclient->embedded_window_id);
			return MessageStatus::HANDLED;
		}
	}

	// Server-allocated objects are a bit annoying to handle for us. Right now we
	// use a heuristic. See: https://ppaalanen.blogspot.com/2014/07/wayland-protocol-design-object-lifespan.html
	if (strcmp(message.name, "destroy") == 0 || strcmp(message.name, "release") == 0) {
		if (tuple_get<3>(*object)) {
			// We must not delete shared objects.
			client->delete_object(local_id);
			return MessageStatus::HANDLED;
		}

		if (global_id != INVALID_ID) {
			send_wayland_method(compositor_socket, global_id, *tuple_get<0>(*object), p_opcode, {});
			tuple_get<2>(*object) = true;
		}

		if (local_id & 0xff000000) {
			DEBUG_LOG_WAYLAND_EMBED_VERBOSE(vformat("!!!!!! Deallocating server object l0x%x", local_id));
			client->delete_object(local_id);
		}

		return MessageStatus::HANDLED;
	}

	if (client->fake_objects.has(local_id)) {
		// Object is fake, we're done.
		DEBUG_LOG_WAYLAND_EMBED_VERBOSE("Dropping unhandled request for fake object.");
		return MessageStatus::HANDLED;
	}

	if (global_id == INVALID_ID) {
		DEBUG_LOG_WAYLAND_EMBED_VERBOSE("Dropping request with invalid global object id");
		return MessageStatus::HANDLED;
	}

	return MessageStatus::UNHANDLED;
}

WaylandEmbedder::MessageStatus WaylandEmbedder::handle_event(uint32_t p_global_id, LocalObjectHandle p_local_handle, uint32_t p_opcode, const uint32_t *msg_data, size_t msg_len) {
	WaylandObject *global_object = get_object(p_global_id);
	ERR_FAIL_NULL_V_MSG(global_object, MessageStatus::ERROR, "Compositor messages must always have a global object.");

	const uint32_t *body = msg_data + 2;
	size_t body_len = msg_len - (WL_WORD_SIZE * 2);

	if (debug_print_enabled) {
		ERR_FAIL_NULL_V(tuple_get<0>(*global_object), MessageStatus::ERROR);
		const struct wl_interface *interface = tuple_get<0>(*global_object);

		ERR_FAIL_COND_V((int)p_opcode >= interface->event_count, MessageStatus::ERROR);
		const struct wl_message message = interface->events[p_opcode];

		if (p_local_handle.is_valid()) {
			int socket = p_local_handle.get_client()->socket;
			DEBUG_LOG_WAYLAND_EMBED(vformat("Client #%d <- %s g0x%x", socket, stringify_message_body(ProxyDirection::CLIENT, interface, &message, body, body_len), p_global_id));
		} else {
			DEBUG_LOG_WAYLAND_EMBED(vformat("Client N/A <- %s g0x%x", stringify_message_body(ProxyDirection::CLIENT, interface, &message, body, body_len), p_global_id));
		}
	}

	// FIXME: Make sure that it makes sense to track this protocol. Not only is it
	// old and getting deprecated, but I can't even get this code branch to hit
	// probably because, at the time of writing, we only get the "main" display
	// through the proxy.
	if (tuple_get<0>(*global_object) == &wl_drm_interface) {
		// wl_drm can't ever be destroyed, so we need to track its state as it's going
		// to be instanced at least few times.
		uint32_t global_name = registry_globals_names[p_global_id];
		WaylandObjectData *global_data = (WaylandObjectData *)tuple_get<6>(registry_globals[global_name]);
		ERR_FAIL_NULL_V(global_data, MessageStatus::ERROR);

		if (p_opcode == WL_DRM_DEVICE) {
			// signature: s
			uint32_t name_len = body[0];
			uint8_t *name = (uint8_t *)(body + 1);
			global_data->device = String::utf8((const char *)name, name_len);

			return MessageStatus::UNHANDLED;
		}

		if (p_opcode == WL_DRM_FORMAT) {
			// signature: u
			uint32_t format = body[0];
			global_data->formats.push_back(format);

			return MessageStatus::UNHANDLED;
		}

		if (p_opcode == WL_DRM_AUTHENTICATED) {
			// signature: N/A
			global_data->authenticated = true;

			return MessageStatus::UNHANDLED;
		}

		if (p_opcode == WL_DRM_CAPABILITIES) {
			// signature: u
			uint32_t capabilities = body[0];
			global_data->capabilities = capabilities;
		}

		return MessageStatus::UNHANDLED;
	}

	if (tuple_get<0>(*global_object) == &wl_shm_interface) {
		uint32_t global_name = registry_globals_names[p_global_id];
		WaylandObjectData *global_data = (WaylandObjectData *)tuple_get<6>(registry_globals[global_name]);
		ERR_FAIL_NULL_V(global_data, MessageStatus::ERROR);

		if (p_opcode == WL_SHM_FORMAT) {
			// Signature: u
			uint32_t format = body[0];
			global_data->formats.push_back(format);
		}
	}

	if (!p_local_handle.is_valid()) {
		// Some requests might not have a valid local object handle for various
		// reasons, such as when certain events are directed to this proxy or when the
		// destination client of a message disconnected in the meantime.

		if (tuple_get<0>(*global_object) == &wl_display_interface) {
			if (p_opcode == WL_DISPLAY_DELETE_ID) {
				// [Event] wl_display::delete_id(u)
				uint32_t global_delete_id = body[0];
				DEBUG_LOG_WAYLAND_EMBED_VERBOSE(vformat("Compositor requested deletion of g0x%x (no client)", global_delete_id));

				delete_object(global_delete_id);

				return MessageStatus::HANDLED;
			} else if (p_opcode == WL_DISPLAY_ERROR) {
				// [Event] wl_display::error(ous)
				uint32_t obj_id = body[0];
				uint32_t err_code = body[1];

				CRASH_NOW_MSG(vformat("Error obj g0x%x code %d: %s", obj_id, err_code, (const char *)(body + 3)));
			}
		}

		if (tuple_get<0>(*global_object) == &wl_callback_interface && p_opcode == WL_CALLBACK_DONE) {
			if (sync_callback_id != INVALID_ID && p_global_id == sync_callback_id) {
				sync_callback_id = 0;
				DEBUG_LOG_WAYLAND_EMBED_VERBOSE("Sync response received");
				return MessageStatus::HANDLED;
			}
		}

		if (tuple_get<0>(*global_object) == &wl_registry_interface) {
			if (p_opcode == WL_REGISTRY_GLOBAL) {
				// [Event] wl_registry::global(usu).

				uint32_t global_name = body[0];
				uint32_t interface_name_len = body[1];
				const char *interface_name = (const char *)(body + 2);
				uint32_t global_version = body[2 + wl_array_word_offset(interface_name_len)];

				DEBUG_LOG_WAYLAND_EMBED_VERBOSE("Global c#%d %s %d", global_name, interface_name, global_version);

				const struct wl_interface *global_interface = wl_interface_from_string(interface_name, interface_name_len);
				if (global_interface) {
					RegistryGlobalInfo global_info{};
					tuple_get<0>(global_info) = global_interface;
					tuple_get<1>(global_info) = MIN(global_version, (uint32_t)global_interface->version);
					DEBUG_LOG_WAYLAND_EMBED_VERBOSE("Clamped global %s to version %d.", interface_name, tuple_get<1>(global_info));
					tuple_get<2>(global_info) = global_name;

					int new_global_name = registry_globals_counter++;

					if (tuple_get<0>(global_info) == &wl_shm_interface) {
						DEBUG_LOG_WAYLAND_EMBED_VERBOSE("Allocating global wl_shm data.");
						tuple_get<6>(global_info) = memnew(WaylandObjectData);
					}

					if (tuple_get<0>(global_info) == &wl_seat_interface) {
						DEBUG_LOG_WAYLAND_EMBED_VERBOSE("Allocating global wl_seat data.");
						tuple_get<6>(global_info) = memnew(WaylandObjectData);
						wl_seat_names.push_back(new_global_name);
					}

					if (tuple_get<0>(global_info) == &wl_drm_interface) {
						DEBUG_LOG_WAYLAND_EMBED_VERBOSE("Allocating global wl_drm data.");
						tuple_get<6>(global_info) = memnew(WaylandObjectData);
					}

					registry_globals[new_global_name] = global_info;

					// We need some interfaces directly. It's better to bind a "copy" ourselves
					// than to wait for the client to ask one.
					if (global_interface == &xdg_wm_base_interface && xdg_wm_base_id == 0) {
						xdg_wm_base_id = wl_registry_bind(p_global_id, new_global_name, tuple_get<1>(global_info));
						ERR_FAIL_COND_V(xdg_wm_base_id == INVALID_ID, MessageStatus::ERROR);
					} else if (global_interface == &wl_compositor_interface && wl_compositor_id == 0) {
						wl_compositor_id = wl_registry_bind(p_global_id, new_global_name, tuple_get<1>(global_info));
						ERR_FAIL_COND_V(wl_compositor_id == INVALID_ID, MessageStatus::ERROR);
					} else if (global_interface == &wl_subcompositor_interface && wl_subcompositor_id == 0) {
						wl_subcompositor_id = wl_registry_bind(p_global_id, new_global_name, tuple_get<1>(global_info));
						ERR_FAIL_COND_V(wl_subcompositor_id == INVALID_ID, MessageStatus::ERROR);
					}

					DEBUG_LOG_WAYLAND_EMBED_VERBOSE(vformat("Local registry object name: l#%d", new_global_name));

					if (clients.is_empty()) {
						// Let's not waste time.
						return MessageStatus::HANDLED;
					}

					// Notify all clients.
					LocalVector<wl_argument> args;
					args.push_back(wl_arg_uint(new_global_name));
					args.push_back(wl_arg_string(interface_name));
					args.push_back(wl_arg_uint(tuple_get<1>(global_info)));
					for (KeyValue<int, Client> &pair : clients) {
						Client &client = pair.value;
						for (uint32_t local_registry_id : client.wl_registry_instances) {
							client.send_wl_registry_global(local_registry_id, new_global_name, interface_name, tuple_get<1>(global_info));
						}
					}

					return MessageStatus::HANDLED;
				} else {
					DEBUG_LOG_WAYLAND_EMBED_VERBOSE("Skipping unknown global %s version %d.", interface_name, global_version);

					return MessageStatus::HANDLED;
				}
			} else if (p_opcode == WL_REGISTRY_GLOBAL_REMOVE) {
				uint32_t compositor_name = body[0];
				uint32_t local_name = 0;
				RegistryGlobalInfo *global_info = nullptr;

				// FIXME: Use a map or something.
				for (KeyValue<uint32_t, RegistryGlobalInfo> &pair : registry_globals) {
					uint32_t name = pair.key;
					RegistryGlobalInfo &info = pair.value;

					if (tuple_get<2>(info) == compositor_name) {
						local_name = name;
						global_info = &info;
						break;
					}
				}

				ERR_FAIL_NULL_V(global_info, MessageStatus::ERROR);

				if (tuple_get<4>(*global_info) == 0) {
					memdelete(tuple_get<6>(*global_info));
					registry_globals.erase(local_name);
				} else {
					tuple_get<3>(*global_info) = true;
				}

				// Notify all clients.
				LocalVector<wl_argument> args;
				args.push_back(wl_arg_uint(local_name));
				for (KeyValue<int, Client> &pair : clients) {
					Client &client = pair.value;
					for (uint32_t local_registry_id : client.wl_registry_instances) {
						client.send_wl_registry_global_remove(local_registry_id, local_name);
					}
				}

				return MessageStatus::HANDLED;
			}
		}

		DEBUG_LOG_WAYLAND_EMBED_VERBOSE("No valid local object handle, falling back to generic handler.");
		return MessageStatus::UNHANDLED;
	}

	Client *client = p_local_handle.get_client();

	ERR_FAIL_NULL_V(client, MessageStatus::ERROR);

	WaylandObject *object = p_local_handle.get();
	uint32_t local_id = p_local_handle.get_local_id();

	if (tuple_get<0>(*global_object) == &wl_display_interface) {
		if (p_opcode == WL_DISPLAY_DELETE_ID) {
			// [Event] wl_display::delete_id(u)
			uint32_t global_delete_id = body[0];
			uint32_t local_delete_id = client->get_local_id(global_delete_id);
			DEBUG_LOG_WAYLAND_EMBED_VERBOSE(vformat("Compositor requested delete of g0x%x l0x%x", global_delete_id, local_delete_id));
			if (local_delete_id == INVALID_ID) {
				// No idea what this object is, might be of the other client. This
				// definitely does not make sense to us, so we're done.
				return MessageStatus::INVALID;
			}

			client->delete_object(local_delete_id);

			// DOC: Why not in delete_object?
			client->send_wl_display_delete_id(DISPLAY_ID, local_delete_id);

			return MessageStatus::HANDLED;
		}

		return MessageStatus::UNHANDLED;
	}

	if (tuple_get<0>(*object) == &wl_keyboard_interface) {
		WaylandObjectData *data = (WaylandObjectData *)tuple_get<4>(*object);
		ERR_FAIL_NULL_V(data, MessageStatus::ERROR);

		uint32_t global_seat_name = registry_globals_names[data->wl_seat_id];
		RegistryGlobalInfo &global_seat_info = registry_globals[global_seat_name];
		WaylandObjectData *global_seat_data = (WaylandObjectData *)tuple_get<6>(global_seat_info);
		ERR_FAIL_NULL_V(global_seat_data, MessageStatus::ERROR);

		if (p_opcode == WL_KEYBOARD_ENTER) {
			// [Event] wl_keyboard::enter(uoa)
			uint32_t surface = body[1];

			if (global_seat_data->focused_surface_id != surface) {
				DEBUG_LOG_WAYLAND_EMBED_VERBOSE(vformat("Focused g0x%x", surface));
				global_seat_data->focused_surface_id = surface;
			}
		} else if (p_opcode == WL_KEYBOARD_LEAVE) {
			// [Event] wl_keyboard::leave(uo)
			uint32_t surface = body[1];

			if (global_seat_data->focused_surface_id == surface) {
				global_seat_data->focused_surface_id = INVALID_ID;
			}

			global_seat_data->mods_depressed = 0;
			global_seat_data->mods_latched = 0;
			global_seat_data->mods_locked = 0;
			global_seat_data->group = 0;
		} else if (p_opcode == WL_KEYBOARD_KEY) {
			// NOTE: modifiers event can be sent even without focus, according to the
			// spec, so there's no need to skip it.
			if (global_seat_data->focused_surface_id != INVALID_ID && !client->local_ids.has(global_seat_data->focused_surface_id)) {
				DEBUG_LOG_WAYLAND_EMBED_VERBOSE(vformat("Skipped wl_keyboard event due to unfocused surface 0x%x", global_seat_data->focused_surface_id));
				return MessageStatus::HANDLED;
			}
		} else if (p_opcode == WL_KEYBOARD_MODIFIERS) {
			// uint32_t serial = body[0];
			global_seat_data->mods_depressed = body[1];
			global_seat_data->mods_latched = body[2];
			global_seat_data->mods_locked = body[3];
			global_seat_data->group = body[4];
		}

		return MessageStatus::UNHANDLED;
	}

	if (tuple_get<0>(*object) == &wl_pointer_interface) {
		WaylandObjectData *data = (WaylandObjectData *)tuple_get<4>(*object);
		ERR_FAIL_NULL_V(data, MessageStatus::ERROR);

		uint32_t global_seat_name = registry_globals_names[data->wl_seat_id];
		RegistryGlobalInfo &global_seat_info = registry_globals[global_seat_name];
		WaylandObjectData *global_seat_data = (WaylandObjectData *)tuple_get<6>(global_seat_info);
		ERR_FAIL_NULL_V(global_seat_data, MessageStatus::ERROR);

		WaylandObjectData *seat_data = (WaylandObjectData *)tuple_get<4>(*object);
		ERR_FAIL_NULL_V(seat_data, MessageStatus::ERROR);

		if (p_opcode == WL_POINTER_BUTTON && global_seat_data->pointed_surface_id != INVALID_ID) {
			// [Event] wl_pointer::button(uuuu);
			uint32_t button = body[2];
			uint32_t state = body[3];

			DEBUG_LOG_WAYLAND_EMBED_VERBOSE(vformat("Button %d state %d on surface g0x%x (focused g0x%x)", button, state, global_seat_data->pointed_surface_id, global_seat_data->focused_surface_id));

			bool client_pointed = client->local_ids.has(global_seat_data->pointed_surface_id);

			if (button != BTN_LEFT || state != WL_POINTER_BUTTON_STATE_RELEASED) {
				return client_pointed ? MessageStatus::UNHANDLED : MessageStatus::HANDLED;
			}

			if (global_seat_data->focused_surface_id == global_seat_data->pointed_surface_id) {
				return client_pointed ? MessageStatus::UNHANDLED : MessageStatus::HANDLED;
			}

			if (!global_surface_is_window(global_seat_data->pointed_surface_id)) {
				return client_pointed ? MessageStatus::UNHANDLED : MessageStatus::HANDLED;
			}

			if (global_seat_data->focused_surface_id != INVALID_ID) {
				seat_name_leave_surface(global_seat_name, global_seat_data->focused_surface_id);
			}

			global_seat_data->focused_surface_id = global_seat_data->pointed_surface_id;
			seat_name_enter_surface(global_seat_name, global_seat_data->focused_surface_id);
		} else if (p_opcode == WL_POINTER_ENTER) {
			// [Event] wl_pointer::enter(uoff).
			uint32_t surface = body[1];
			WaylandObjectData *surface_data = (WaylandObjectData *)tuple_get<4>(*(get_object(surface)));
			ERR_FAIL_NULL_V(surface_data, MessageStatus::ERROR);

			if (global_seat_data->pointed_surface_id != surface) {
				DEBUG_LOG_WAYLAND_EMBED_VERBOSE(vformat("Pointer (g0x%x seat g0x%x): pointed surface old g0x%x new g0x%x", p_global_id, data->wl_seat_id, global_seat_data->pointed_surface_id, surface));

				global_seat_data->pointed_surface_id = surface;
			}
		} else if (p_opcode == WL_POINTER_LEAVE) {
			// [Event] wl_pointer::leave(uo).
			uint32_t surface = body[1];
			WaylandObjectData *surface_data = (WaylandObjectData *)tuple_get<4>(*(get_object(surface)));
			ERR_FAIL_NULL_V(surface_data, MessageStatus::ERROR);

			if (global_seat_data->pointed_surface_id == surface) {
				DEBUG_LOG_WAYLAND_EMBED_VERBOSE(vformat("Pointer (g0x%x seat g0x%x): g0x%x -> g0x%x", p_global_id, data->wl_seat_id, global_seat_data->pointed_surface_id, INVALID_ID));
				global_seat_data->pointed_surface_id = INVALID_ID;
			}
		}

		return MessageStatus::UNHANDLED;
	}

	if (tuple_get<0>(*object) == &wl_touch_interface) {
		WaylandObjectData *data = (WaylandObjectData *)tuple_get<4>(*object);
		ERR_FAIL_NULL_V(data, MessageStatus::ERROR);

		uint32_t global_seat_name = registry_globals_names[data->wl_seat_id];
		RegistryGlobalInfo &global_seat_info = registry_globals[global_seat_name];
		WaylandObjectData *global_seat_data = (WaylandObjectData *)tuple_get<6>(global_seat_info);
		ERR_FAIL_NULL_V(global_seat_data, MessageStatus::ERROR);

		WaylandObjectData *seat_data = (WaylandObjectData *)tuple_get<4>(*object);
		ERR_FAIL_NULL_V(seat_data, MessageStatus::ERROR);

		if (p_opcode == WL_TOUCH_DOWN) {
			// uint32_t serial = body[0];
			// uint32_t time = body[1];
			uint32_t surface = body[2];
			// uint32_t id = body[3];
			// uint32_t x = body[4];
			// uint32_t y = body[5];

			++data->touch_point_count;

			if (data->touch_point_count == 1) {
				if (global_seat_data->focused_surface_id == surface) {
					return MessageStatus::UNHANDLED;
				}

				if (!global_surface_is_window(surface)) {
					return MessageStatus::UNHANDLED;
				}

				if (global_seat_data->focused_surface_id != INVALID_ID) {
					seat_name_leave_surface(global_seat_name, global_seat_data->focused_surface_id);
				}

				global_seat_data->focused_surface_id = surface;
				seat_name_enter_surface(global_seat_name, surface);
			}

			return MessageStatus::UNHANDLED;
		}

		if (p_opcode == WL_TOUCH_UP) {
			--data->touch_point_count;

			return MessageStatus::UNHANDLED;
		}

		if (p_opcode == WL_TOUCH_CANCEL) {
			data->touch_point_count = 0;

			return MessageStatus::UNHANDLED;
		}

		return MessageStatus::UNHANDLED;
	}

	if (tuple_get<0>(*object) == &xdg_popup_interface) {
		if (p_opcode == XDG_POPUP_CONFIGURE) {
			// [Event] xdg_popup::configure(iiii);
			int32_t x = body[0];
			int32_t y = body[1];
			int32_t width = body[2];
			int32_t height = body[3];

			WaylandObjectData *data = (WaylandObjectData *)tuple_get<4>(*object);
			ERR_FAIL_NULL_V(data, MessageStatus::ERROR);

			WaylandObjectData *parent_xdg_surf_data = (WaylandObjectData *)tuple_get<4>(*data->parent_handle.get());
			ERR_FAIL_NULL_V(parent_xdg_surf_data, MessageStatus::ERROR);

			WaylandObjectData *parent_surface_data = (WaylandObjectData *)tuple_get<4>(*(get_object(parent_xdg_surf_data->wl_surface_id)));
			ERR_FAIL_NULL_V(parent_surface_data, MessageStatus::ERROR);

			WaylandObject *parent_role_obj = parent_surface_data->role_object_handle.get();
			ERR_FAIL_NULL_V(parent_role_obj, MessageStatus::ERROR);

			if (tuple_get<0>(*parent_role_obj) == &xdg_toplevel_interface) {
				WaylandObjectData *parent_toplevel_data = (WaylandObjectData *)tuple_get<4>(*parent_role_obj);
				ERR_FAIL_NULL_V(parent_toplevel_data, MessageStatus::ERROR);

				if (parent_toplevel_data->is_embedded()) {
					WaylandObjectData *subsurf_data = (WaylandObjectData *)tuple_get<4>(*(get_object(parent_toplevel_data->wl_subsurface_id)));
					ERR_FAIL_NULL_V(subsurf_data, MessageStatus::ERROR);

					// The coordinates passed will be shifted by the embedded window position,
					// so we need to fix them back.
					Point2i fixed_position = Point2i(x, y) - subsurf_data->position;

					DEBUG_LOG_WAYLAND_EMBED_VERBOSE(vformat("Correcting popup configure position to %s", fixed_position));

					client->send_xdg_popup_configure(local_id, fixed_position.x, fixed_position.y, width, height);

					return MessageStatus::HANDLED;
				}
			}
		}
	}

	if (tuple_get<0>(*object) == &zwp_tablet_seat_v2_interface) {
		if (p_opcode == ZWP_TABLET_SEAT_V2_TABLET_ADDED) {
			uint32_t new_id = body[0];

			WaylandObjectData *seat_data = (WaylandObjectData *)tuple_get<4>(*object);
			ERR_FAIL_NULL_V(seat_data, MessageStatus::ERROR);

			seat_data->tablets.insert(new_id);

			WaylandObjectData *tablet_data = memnew(WaylandObjectData);
			ERR_FAIL_NULL_V(tablet_data, MessageStatus::ERROR);

			tablet_data->seat_id = p_global_id;

			uint32_t new_local_id = client->new_server_object(new_id, &zwp_tablet_v2_interface, tuple_get<1>(*object), tablet_data);

			client->send_zwp_tablet_seat_v2_tablet_added(local_id, new_local_id);

			return MessageStatus::HANDLED;
		}

		if (p_opcode == ZWP_TABLET_SEAT_V2_TOOL_ADDED) {
			uint32_t new_id = body[0];

			WaylandObjectData *seat_data = (WaylandObjectData *)tuple_get<4>(*object);
			ERR_FAIL_NULL_V(seat_data, MessageStatus::ERROR);

			WaylandObjectData *tool_data = memnew(WaylandObjectData);
			ERR_FAIL_NULL_V(tool_data, MessageStatus::ERROR);

			tool_data->seat_id = p_global_id;

			uint32_t new_local_id = client->new_server_object(new_id, &zwp_tablet_tool_v2_interface, tuple_get<1>(*object), tool_data);

			client->send_zwp_tablet_seat_v2_tool_added(local_id, new_local_id);

			return MessageStatus::HANDLED;
		}
	}

	if (tuple_get<0>(*object) == &zwp_tablet_v2_interface) {
		if (p_opcode == ZWP_TABLET_V2_REMOVED) {
			WaylandObjectData *tablet_data = (WaylandObjectData *)tuple_get<4>(*object);
			ERR_FAIL_NULL_V(tablet_data, MessageStatus::ERROR);

			WaylandObject *seat_object = get_object(tablet_data->seat_id);
			ERR_FAIL_NULL_V(seat_object, MessageStatus::ERROR);

			WaylandObjectData *seat_data = (WaylandObjectData *)tuple_get<4>(*seat_object);
			ERR_FAIL_NULL_V(seat_data, MessageStatus::ERROR);

			seat_data->tablets.erase(p_global_id);

			return MessageStatus::UNHANDLED;
		}
	}

	if (tuple_get<0>(*object) == &zwp_tablet_tool_v2_interface) {
		WaylandObjectData *tool_data = (WaylandObjectData *)tuple_get<4>(*object);
		ERR_FAIL_NULL_V(tool_data, MessageStatus::ERROR);

		WaylandObject *seat_object = get_object(tool_data->seat_id);
		ERR_FAIL_NULL_V(seat_object, MessageStatus::ERROR);

		WaylandObjectData *seat_data = (WaylandObjectData *)tuple_get<4>(*seat_object);
		ERR_FAIL_NULL_V(seat_data, MessageStatus::ERROR);

		if (p_opcode == ZWP_TABLET_TOOL_V2_PROXIMITY_IN) {
			uint32_t serial = body[0];
			uint32_t tablet = body[1];
			uint32_t surface = body[2];

			uint32_t local_tablet_id = client->get_local_id(tablet);

			if (local_tablet_id == INVALID_ID && seat_data->tablets.begin()) {
				// Client has no idea what this tablet is, likely because the compositor is
				// reporting an object from another tablet seat (a common implementation
				// mistake[1]). We can somewhat workaround by reporting a random tablet
				// instead. This isn't ideal as it might not represent the same thing, but
				// AFAICS there's no reliable way to 100% identify a tablet from its
				// description, and Godot does not do anything fancy in the first place.
				// [1]: https://oftc.catirclogs.org/wayland/2026-07-02#1782988779-1782991085
				tablet = *seat_data->tablets.begin();
			}

			local_tablet_id = client->get_local_id(tablet);
			uint32_t local_surface_id = client->get_local_id(surface);
			if (local_tablet_id == INVALID_ID || local_surface_id == INVALID_ID) {
				// We usually error, but in this case this can actually happen, if the
				// surface or tablet isn't known by the client (e.g. embedded).
				return MessageStatus::HANDLED;
			}

			seat_data->proximal_surface = LocalObjectHandle(client, local_surface_id);

			client->send_zwp_tablet_tool_v2_proximity_in(local_id, serial, local_tablet_id, local_surface_id);

			return MessageStatus::HANDLED;
		}

		if (p_opcode == ZWP_TABLET_TOOL_V2_PROXIMITY_OUT) {
			seat_data->proximal_surface.invalidate();

			return MessageStatus::UNHANDLED;
		}

		if (p_opcode == ZWP_TABLET_TOOL_V2_DOWN) {
			// FIXME: Gracefully handle deleted seats (here and in other seat logic).
			RegistryGlobalInfo &global_seat_info = registry_globals[seat_data->wl_seat_name];
			WaylandObjectData *global_wl_seat_data = (WaylandObjectData *)tuple_get<6>(global_seat_info);
			ERR_FAIL_NULL_V(global_wl_seat_data, MessageStatus::ERROR);

			if (seat_data->proximal_surface.get_global_id() != INVALID_ID) {
				seat_name_leave_surface(seat_data->wl_seat_name, global_wl_seat_data->focused_surface_id);
				seat_name_enter_surface(seat_data->wl_seat_name, seat_data->proximal_surface.get_global_id());

				global_wl_seat_data->focused_surface_id = seat_data->proximal_surface.get_global_id();
			}

			return MessageStatus::UNHANDLED;
		}
	}

	return MessageStatus::UNHANDLED;
}

void WaylandEmbedder::shutdown() {
	thread_done.set();

	{
		// First making a list of all clients so that we can iteratively delete them.
		LocalVector<int> sockets;
		for (KeyValue<int, Client> &pair : clients) {
			sockets.push_back(pair.key);
		}

		for (int socket : sockets) {
			cleanup_socket(socket);
		}
	}

	close(compositor_socket);
	compositor_socket = -1;

	for (KeyValue<uint32_t, RegistryGlobalInfo> &pair : registry_globals) {
		RegistryGlobalInfo &info = pair.value;
		if (tuple_get<6>(info)) {
			memdelete(tuple_get<6>(info));
			tuple_get<6>(info) = nullptr;
		}
	}
}

Error WaylandEmbedder::handle_msg_info(Client *client, const msg_info *info, uint32_t *buf, LocalVector<int> &r_sent_fds) {
	ERR_FAIL_NULL_V(info, ERR_BUG);
	ERR_FAIL_NULL_V_MSG(tuple_get<4>(*info) == ProxyDirection::COMPOSITOR && client, ERR_BUG, "Wait, where did this message come from?");

	WaylandObject *object = nullptr;

	uint32_t global_id = INVALID_ID;
	if (tuple_get<4>(*info) == ProxyDirection::CLIENT) {
		global_id = tuple_get<0>(*info);
	} else if (tuple_get<4>(*info) == ProxyDirection::COMPOSITOR) {
		global_id = client->get_global_id(tuple_get<0>(*info));
	}

	if (global_id != INVALID_ID) {
		object = get_object(global_id);
	} else if (client) {
		object = client->get_object(tuple_get<0>(*info));
	}

	if (object == nullptr) {
		if (tuple_get<4>(*info) == ProxyDirection::COMPOSITOR) {
			uint32_t local_id = tuple_get<0>(*info);
			ERR_PRINT(vformat("Couldn't find requested object l0x%x for client %d, disconnecting.", local_id, client->socket));

			socket_error(client->socket, local_id, WL_DISPLAY_ERROR_INVALID_OBJECT, vformat("Object l0x%x not found.", local_id));
			return OK;
		} else {
			CRASH_NOW_MSG(vformat("No object found for r0x%x", tuple_get<0>(*info)));
		}
	}

	const struct wl_interface *interface = nullptr;
	interface = tuple_get<0>(*object);

	if (interface == nullptr && tuple_get<0>(*info) & 0xff000000) {
		// Regular clients have no confirmation about deleted server objects (why
		// should they?) but since we share connections there's the risk of receiving
		// messages about deleted server objects. The simplest solution is to ignore
		// unknown server-side objects. Not the safest thing, I know, but it should do
		// the job.
		DEBUG_LOG_WAYLAND_EMBED_VERBOSE(vformat("Ignoring unknown server-side object r0x%x", tuple_get<0>(*info)));
		return OK;
	}

	ERR_FAIL_NULL_V_MSG(interface, ERR_BUG, vformat("Object r0x%x has no interface", tuple_get<0>(*info)));

	const struct wl_message *message = nullptr;
	if (tuple_get<4>(*info) == ProxyDirection::CLIENT) {
		ERR_FAIL_COND_V(tuple_get<2>(*info) >= interface->event_count, ERR_BUG);
		message = &interface->events[tuple_get<2>(*info)];
	} else {
		ERR_FAIL_COND_V(tuple_get<2>(*info) >= interface->method_count, ERR_BUG);
		message = &interface->methods[tuple_get<2>(*info)];
	}
	ERR_FAIL_NULL_V(message, ERR_BUG);

	int fds_requested = String(message->signature).count("h");
	if (fds_requested > 0) {
		DEBUG_LOG_WAYLAND_EMBED_VERBOSE(vformat("Requested %d FDs.", fds_requested));

		List<int> &fd_queue = tuple_get<4>(*info) == ProxyDirection::COMPOSITOR ? client->fds : compositor_fds;
		for (int i = 0; i < fds_requested; ++i) {
			ERR_FAIL_COND_V_MSG(fd_queue.is_empty(), ERR_BUG, "Out of FDs.");
			DEBUG_LOG_WAYLAND_EMBED_VERBOSE(vformat("Fetching FD %d.", fd_queue.front()->get()));
			r_sent_fds.push_back(fd_queue.front()->get());
			fd_queue.pop_front();
		}

		DEBUG_LOG_WAYLAND_EMBED_VERBOSE(vformat("Remaining FDs: %d.", fd_queue.size()));
	}

	if (tuple_get<2>(*object)) {
		DEBUG_LOG_WAYLAND_EMBED_VERBOSE("Ignoring message for inert object.");

		// Inert object.
		return OK;
	}

	if (tuple_get<4>(*info) == ProxyDirection::COMPOSITOR) {
		MessageStatus request_status = handle_request(LocalObjectHandle(client, tuple_get<0>(*info)), tuple_get<2>(*info), buf, tuple_get<1>(*info));
		if (request_status == MessageStatus::ERROR) {
			return ERR_BUG;
		}

		if (request_status == MessageStatus::HANDLED) {
			DEBUG_LOG_WAYLAND_EMBED_VERBOSE("Custom handler success.");
			return OK;
		}

		if (global_id != INVALID_ID) {
			buf[0] = global_id;
		}

		DEBUG_LOG_WAYLAND_EMBED_VERBOSE("Falling back to generic handler.");

		if (handle_generic_msg(client, object, message, info, buf)) {
			send_raw_message(compositor_socket, { { buf, tuple_get<1>(*info) } }, r_sent_fds);
		}
	} else {
		uint32_t global_name = 0;

		bool is_global = false;
		if (registry_globals_names.has(global_id)) {
			global_name = registry_globals_names[global_id];
			is_global = true;
		}

		// FIXME: For compatibility, mirror events with instanced registry globals as
		// object arguments. For example, `wl_surface.enter` returns a `wl_output`. If
		// said `wl_output` has been instanced multiple times, we need to resend the
		// same event with each instance as the argument, or the client might miss the
		// event by looking for the "wrong" instance.
		//
		// Note that this missing behavior is exclusively a compatibility mechanism
		// for old compositors which only implement undestroyable globals. We
		// otherwise passthrough every bind request and then the compositor takes care
		// of everything.
		// See: https://lore.freedesktop.org/wayland-devel/20190326121421.06732fd2@eldfell.localdomain/
		if (tuple_get<3>(*object)) {
			bool handled = false;

			for (KeyValue<int, Client> &pair : clients) {
				Client &c = pair.value;
				if (c.socket < 0) {
					continue;
				}

				if (!c.local_ids.has(global_id)) {
					DEBUG_LOG_WAYLAND_EMBED_VERBOSE("!!!!!!!!!!! Instance missing?");
					continue;
				}

				if (is_global) {
					if (!c.registry_globals_instances.has(global_name)) {
						continue;
					}

					DEBUG_LOG_WAYLAND_EMBED_VERBOSE(vformat("Broadcasting to all global instances for client %d (socket %d)", c.pid, c.socket));
					for (uint32_t instance_id : c.registry_globals_instances[global_name]) {
						DEBUG_LOG_WAYLAND_EMBED_VERBOSE(vformat("Global instance l0x%x", instance_id));

						LocalObjectHandle local_obj = LocalObjectHandle(&c, instance_id);
						if (!local_obj.is_valid()) {
							continue;
						}

						MessageStatus event_status = handle_event(global_id, local_obj, tuple_get<2>(*info), buf, tuple_get<1>(*info));

						if (event_status == MessageStatus::ERROR) {
							return ERR_BUG;
						}

						if (event_status == MessageStatus::HANDLED) {
							DEBUG_LOG_WAYLAND_EMBED_VERBOSE("Custom handler success.");
							handled = true;
							continue;
						}

						if (event_status == MessageStatus::INVALID) {
							continue;
						}

						DEBUG_LOG_WAYLAND_EMBED_VERBOSE("Falling back to generic handler.");

						buf[0] = instance_id;

						if (handle_generic_msg(&c, local_obj.get(), message, info, buf, instance_id)) {
							send_raw_message(c.socket, { { buf, tuple_get<1>(*info) } }, r_sent_fds);
						}

						handled = true;
					}
				} else if (interface == &wl_display_interface) {
					// NOTE: The only shared non-global objects are `wl_display` and
					// `wl_registry`, both of which require custom handlers. Additionally, of
					// those only `wl_display` has client-specific handlers, which is what this
					// branch manages.

					LocalObjectHandle local_obj = LocalObjectHandle(&c, c.get_local_id(global_id));
					if (!local_obj.is_valid()) {
						continue;
					}

					DEBUG_LOG_WAYLAND_EMBED_VERBOSE(vformat("Shared non-global l0x%x g0x%x", c.get_local_id(global_id), global_id));

					MessageStatus event_status = handle_event(global_id, local_obj, tuple_get<2>(*info), buf, tuple_get<1>(*info));
					if (event_status == MessageStatus::ERROR) {
						return ERR_BUG;
					}

					if (event_status == MessageStatus::HANDLED) {
						DEBUG_LOG_WAYLAND_EMBED_VERBOSE("Custom handler success.");
						handled = true;
						continue;
					}

					if (event_status == MessageStatus::INVALID) {
						continue;
					}

					DEBUG_LOG_WAYLAND_EMBED_VERBOSE("Falling back to generic handler.");

					if (handle_generic_msg(&c, local_obj.get(), message, info, buf)) {
						send_raw_message(c.socket, { { buf, tuple_get<1>(*info) } }, r_sent_fds);
					}

					handled = true;
				}
			}

			if (!handled) {
				// No client handled this, it's going to be handled as a client-less event.
				// We do this only at the end to avoid handling certain events (e.g.
				// deletion) twice.
				handle_event(global_id, LocalObjectHandle(nullptr, INVALID_ID), tuple_get<2>(*info), buf, tuple_get<1>(*info));
			}
		} else {
			LocalObjectHandle local_obj = LocalObjectHandle(client, client ? client->get_local_id(global_id) : INVALID_ID);

			MessageStatus event_status = handle_event(global_id, local_obj, tuple_get<2>(*info), buf, tuple_get<1>(*info));
			if (event_status == MessageStatus::ERROR) {
				return ERR_BUG;
			}

			if (event_status == MessageStatus::HANDLED || event_status == MessageStatus::INVALID) {
				// We're done.
				return OK;
			}

			// Generic passthrough.

			if (client) {
				uint32_t local_id = client->get_local_id(global_id);
				ERR_FAIL_COND_V(local_id == INVALID_ID, OK);

				DEBUG_LOG_WAYLAND_EMBED_VERBOSE(vformat("%s::%s(%s) g0x%x -> l0x%x", interface->name, message->name, message->signature, global_id, local_id));
				buf[0] = local_id;

				if (handle_generic_msg(client, local_obj.get(), message, info, buf)) {
					send_raw_message(client->socket, { { buf, tuple_get<1>(*info) } }, r_sent_fds);
				}
			} else {
				WARN_PRINT_ONCE(vformat("[Wayland Embedder] Unexpected client-less event from %s#g0x%x. Object has probably leaked.", tuple_get<0>(*object)->name, global_id));
				handle_generic_msg(nullptr, object, message, info, buf);
			}
		}
	}

	return OK;
}

Error WaylandEmbedder::handle_sock(int p_fd) {
	ERR_FAIL_COND_V(p_fd < 0, ERR_INVALID_PARAMETER);

	msg_info info(0, 0, 0, 0, ProxyDirection::CLIENT);

	{
		struct msghdr head_msg = {};
		uint32_t header[2];
		struct iovec vec = { header, sizeof header };

		head_msg.msg_iov = &vec;
		head_msg.msg_iovlen = 1;

		ssize_t head_rec = recvmsg(p_fd, &head_msg, MSG_PEEK);

		if (head_rec == 0) {
			// Client disconnected.
			return ERR_CONNECTION_ERROR;
		}

		if (head_rec == -1) {
			if (errno == ECONNRESET) {
				// No need to print the error, the client forcefully disconnected, that's
				// fine.
				return ERR_CONNECTION_ERROR;
			}

			ERR_FAIL_V_MSG(FAILED, vformat("Can't read message header: %s", strerror(errno)));
		}

		ERR_FAIL_COND_V_MSG(((size_t)head_rec) != vec.iov_len, ERR_CONNECTION_ERROR, vformat("Should've received %d bytes, instead got %d bytes", vec.iov_len, head_rec));

		// Header is two 32-bit words: first is ID, second has size in most significant
		// half and opcode in the other half.
		tuple_get<0>(info) = header[0];
		tuple_get<1>(info) = header[1] >> 16;
		tuple_get<2>(info) = header[1] & 0xFFFF;
		tuple_get<4>(info) = p_fd != compositor_socket ? ProxyDirection::COMPOSITOR : ProxyDirection::CLIENT;
	}

	if (msg_buf.size() < (tuple_get<1>(info) / sizeof(uint32_t))) {
		msg_buf.resize((tuple_get<1>(info) / sizeof(uint32_t)));
	}

	ERR_FAIL_COND_V_MSG(tuple_get<1>(info) % WL_WORD_SIZE != 0, ERR_CONNECTION_ERROR, "Invalid message length.");

	struct msghdr full_msg = {};
	struct iovec vec = { msg_buf.ptr(), tuple_get<1>(info) };
	{
		full_msg.msg_iov = &vec;
		full_msg.msg_iovlen = 1;
		full_msg.msg_control = ancillary_buf.ptr();
		full_msg.msg_controllen = ancillary_buf.size();

		ssize_t full_rec = recvmsg(p_fd, &full_msg, 0);

		if (full_rec == -1) {
			if (errno == ECONNRESET) {
				// No need to print the error, the client forcefully disconnected, that's
				// fine.
				return ERR_CONNECTION_ERROR;
			}

			ERR_FAIL_V_MSG(FAILED, vformat("Can't read message: %s", strerror(errno)));
		}

		ERR_FAIL_COND_V_MSG(((size_t)full_rec) != tuple_get<1>(info), ERR_CONNECTION_ERROR, "Invalid message length.");

		DEBUG_LOG_WAYLAND_EMBED_VERBOSE(" === START PACKET === ");

#ifdef WAYLAND_EMBED_VERBOSE_LOGS_ENABLED
		printf("[PROXY] Received bytes: ");
		for (ssize_t i = 0; i < full_rec; ++i) {
			printf("%.2x", ((const uint8_t *)msg_buf.ptr())[i]);
		}
		printf("\n");
#endif
	}

	if (full_msg.msg_controllen > 0) {
		struct cmsghdr *cmsg = CMSG_FIRSTHDR(&full_msg);
		while (cmsg) {
			// TODO: Check for validity of message fields.
			size_t data_len = cmsg->cmsg_len - sizeof *cmsg;

			if (cmsg->cmsg_type == SCM_RIGHTS) {
				// NOTE: Linux docs say that we can't just cast data to pointer type because
				// of alignment concerns. So we have to memcpy into a new buffer.
				int *cmsg_fds = (int *)malloc(data_len);
				memcpy(cmsg_fds, CMSG_DATA(cmsg), data_len);

				size_t cmsg_fds_count = data_len / sizeof *cmsg_fds;
				for (size_t i = 0; i < cmsg_fds_count; ++i) {
					int fd = cmsg_fds[i];

					if (tuple_get<4>(info) == ProxyDirection::COMPOSITOR) {
						clients[p_fd].fds.push_back(fd);
					} else {
						compositor_fds.push_back(fd);
					}
				}

#ifdef WAYLAND_EMBED_VERBOSE_LOGS_ENABLED
				printf("[PROXY] Received %ld file descriptors: ", cmsg_fds_count);
				for (size_t i = 0; i < cmsg_fds_count; ++i) {
					printf("%d ", cmsg_fds[i]);
				}
				printf("\n");
#endif

				free(cmsg_fds);
			}

			cmsg = CMSG_NXTHDR(&full_msg, cmsg);
		}
	}
	full_msg.msg_control = nullptr;
	full_msg.msg_controllen = 0;

	Client *client = nullptr;
	if (p_fd == compositor_socket) {
		// Let's figure out the recipient of the message.
		for (KeyValue<int, Client> &pair : clients) {
			Client &c = pair.value;

			if (c.local_ids.has(tuple_get<0>(info))) {
				client = &c;
			}
		}
	} else {
		CRASH_COND(!clients.has(p_fd));
		client = &clients[p_fd];
	}

	LocalVector<int> sent_fds;
	Error err = handle_msg_info(client, &info, msg_buf.ptr(), sent_fds);

	for (int fd : sent_fds) {
		DEBUG_LOG_WAYLAND_EMBED_VERBOSE(vformat("Closing fd %d.", fd));
		close(fd);
	}

	DEBUG_LOG_WAYLAND_EMBED_VERBOSE(" === END PACKET === ");

	if (err != OK) {
		return ERR_BUG;
	}

	return OK;
}

void WaylandEmbedder::_thread_loop(void *p_data) {
	Thread::set_name("Wayland Embed");

	ERR_FAIL_NULL(p_data);
	WaylandEmbedder *proxy = (WaylandEmbedder *)p_data;

	DEBUG_LOG_WAYLAND_EMBED_VERBOSE("Proxy thread started");

	while (!proxy->thread_done.is_set()) {
		proxy->poll_sockets();
	}
}

// TODO: Detect missing subcompositor.
Error WaylandEmbedder::init(bool debug) {
	debug_print_enabled = debug;

	ancillary_buf.resize(EMBED_ANCILLARY_BUF_SIZE);

	proxy_socket = socket(AF_UNIX, SOCK_STREAM, 0);

	struct sockaddr_un addr = {};
	addr.sun_family = AF_UNIX;

	String runtime_dir_path = OS::get_environment("XDG_RUNTIME_DIR");
	ERR_FAIL_COND_V_MSG(runtime_dir_path.is_empty(), ERR_DOES_NOT_EXIST, "XDG_RUNTIME_DIR is not set or empty.");

	runtime_dir = DirAccess::create_for_path(runtime_dir_path);
	ERR_FAIL_COND_V(!runtime_dir.is_valid(), ERR_BUG);
	ERR_FAIL_COND_V_MSG(!runtime_dir->is_writable(runtime_dir_path), ERR_FILE_CANT_WRITE, "XDG_RUNTIME_DIR points to an invalid directory.");

	int socket_id = 0;
	while (socket_path.is_empty()) {
		String test_socket_path = runtime_dir_path + "/godot-wayland-" + itos(socket_id);
		String test_socket_lock_path = test_socket_path + ".lock";

		print_verbose(vformat("Trying to get socket %s", test_socket_path));
		print_verbose(vformat("Opening lock %s", test_socket_lock_path));
		int test_lock_fd = open(test_socket_lock_path.utf8().get_data(), O_RDWR | O_CREAT, S_IRUSR | S_IWUSR);

		if (flock(test_lock_fd, LOCK_EX | LOCK_NB) == -1) {
			print_verbose(vformat("Can't lock %s", test_socket_lock_path));
			close(test_lock_fd);
			++socket_id;
			continue;
		} else {
			lock_fd = test_lock_fd;
			socket_path = test_socket_path;
			socket_lock_path = test_socket_lock_path;

			break;
		}
	}

	DirAccess::remove_absolute(socket_path);
	strncpy(addr.sun_path, socket_path.utf8().get_data(), sizeof(addr.sun_path) - 1);

	if (bind(proxy_socket, (struct sockaddr *)&addr, sizeof(addr)) == -1) {
		ERR_FAIL_V_MSG(ERR_CANT_CREATE, "Can't bind embedding socket.");
	}

	if (listen(proxy_socket, 1) == -1) {
		ERR_FAIL_V_MSG(ERR_CANT_OPEN, "Can't listen embedding socket.");
	}

	struct wl_display *display = wl_display_connect(nullptr);
	ERR_FAIL_NULL_V(display, ERR_CANT_OPEN);
	compositor_socket = wl_display_get_fd(display);

	pollfds.push_back({ proxy_socket, POLLIN, 0 });
	pollfds.push_back({ compositor_socket, POLLIN, 0 });

	RegistryGlobalInfo control_global_info{};
	tuple_get<0>(control_global_info) = &godot_embedding_compositor_interface;
	tuple_get<1>(control_global_info) = godot_embedding_compositor_interface.version;

	godot_embedding_compositor_name = registry_globals_counter++;
	registry_globals[godot_embedding_compositor_name] = control_global_info;

	{
		uint32_t invalid_id = INVALID_ID;
		objects.request(invalid_id);

		CRASH_COND(invalid_id != INVALID_ID);
	}

	{
		uint32_t display_id = new_object(&wl_display_interface);
		CRASH_COND(display_id != DISPLAY_ID);

		tuple_get<3>(*(get_object(DISPLAY_ID))) = true;
	}

	{
		uint32_t registry_id = new_object(&wl_registry_interface);
		CRASH_COND(registry_id != REGISTRY_ID);

		tuple_get<3>(*(get_object(REGISTRY_ID))) = true;
	}

	send_wayland_method(compositor_socket, DISPLAY_ID, wl_display_interface, WL_DISPLAY_GET_REGISTRY, { wl_arg_new_id(REGISTRY_ID) });

	sync();

	proxy_thread.start(_thread_loop, this);

	return OK;
}

void WaylandEmbedder::handle_fd(int p_fd, int p_revents) {
	if (p_fd == proxy_socket && p_revents & POLLIN) {
		// Client init.
		int new_fd = accept(proxy_socket, nullptr, nullptr);
		ERR_FAIL_COND_MSG(new_fd == -1, "Failed to accept client.");

		struct ucred cred = {};
		socklen_t cred_size = sizeof cred;
		getsockopt(new_fd, SOL_SOCKET, SO_PEERCRED, &cred, &cred_size);

		Client &client = clients.insert_new(new_fd, {})->value;

		client.embedder = this;
		client.socket = new_fd;
		client.pid = cred.pid;

		client.global_ids[DISPLAY_ID] = Client::GlobalIdInfo(DISPLAY_ID, nullptr);
		client.local_ids[DISPLAY_ID] = DISPLAY_ID;

		pollfds.push_back({ new_fd, POLLIN, 0 });

		if (main_client == nullptr) {
			main_client = &client;
		}

		if (new_fd != main_client->socket && main_client->registry_globals_instances.has(godot_embedding_compositor_name)) {
			uint32_t new_local_id = main_client->allocate_server_id();

			client.embedded_client_id = new_local_id;

			for (uint32_t local_id : main_client->registry_globals_instances[godot_embedding_compositor_name]) {
				WaylandObjectData *eclient_data = memnew(WaylandObjectData);
				eclient_data->client = &client;

				main_client->new_fake_object(new_local_id, &godot_embedded_client_interface, 1, eclient_data);

				main_client->send_godot_embedding_compositor_client(local_id, new_local_id, cred.pid);
			}
		}

		DEBUG_LOG_WAYLAND_EMBED_VERBOSE(vformat("New client %d (pid %d) initialized.", client.socket, cred.pid));
		return;
	}

	if (p_fd == compositor_socket && p_revents & POLLIN) {
		Error err = handle_sock(p_fd);

		if (err == ERR_BUG) {
			ERR_PRINT("Unexpected error while handling socket, shutting down.");
			shutdown();
			return;
		}

		return;
	}

	const Client *client = clients.getptr(p_fd);
	if (client) {
		if (main_client && client == main_client && p_revents & (POLLHUP | POLLERR)) {
			DEBUG_LOG_WAYLAND_EMBED_VERBOSE("Main client disconnected, shutting down.");
			shutdown();
			return;
		}

		if (p_revents & POLLIN) {
			Error err = handle_sock(p_fd);
			if (err == ERR_BUG) {
				ERR_PRINT("Unexpected error while handling socket, shutting down.");
				shutdown();
				return;
			}

			if (err != OK) {
				DEBUG_LOG_WAYLAND_EMBED_VERBOSE("disconnecting");
				cleanup_socket(p_fd);
				return;
			}

			return;
		} else if (p_revents & (POLLHUP | POLLERR | POLLNVAL)) {
			if (p_revents & POLLHUP) {
				DEBUG_LOG_WAYLAND_EMBED_VERBOSE(vformat("Socket %d hangup.", p_fd));
			}
			if (p_revents & POLLERR) {
				DEBUG_LOG_WAYLAND_EMBED_VERBOSE(vformat("Socket %d error.", p_fd));
			}
			if (p_revents & POLLNVAL) {
				DEBUG_LOG_WAYLAND_EMBED_VERBOSE(vformat("Socket %d invalid FD.", p_fd));
			}

			cleanup_socket(p_fd);

			return;
		}
	}
}

WaylandEmbedder::~WaylandEmbedder() {
	shutdown();
	if (proxy_thread.is_started()) {
		proxy_thread.wait_to_finish();
	}
}

#endif // TOOLS_ENABLED

#endif // WAYLAND_ENABLED

#ifdef WAYLAND_EMBED_ID_MAX
#undef WAYLAND_EMBED_ID_MAX
#endif
#ifdef DEBUG_LOG_WAYLAND_EMBED
#undef DEBUG_LOG_WAYLAND_EMBED
#endif
#ifdef DEBUG_LOG_WAYLAND_EMBED_VERBOSE
#undef DEBUG_LOG_WAYLAND_EMBED_VERBOSE
#endif
#ifdef WL_WORD_SIZE
#undef WL_WORD_SIZE
#endif
#ifdef WL_DISPLAY_ERROR
#undef WL_DISPLAY_ERROR
#endif
#ifdef WL_DISPLAY_DELETE_ID
#undef WL_DISPLAY_DELETE_ID
#endif
#ifdef WL_REGISTRY_GLOBAL
#undef WL_REGISTRY_GLOBAL
#endif
#ifdef WL_REGISTRY_GLOBAL_REMOVE
#undef WL_REGISTRY_GLOBAL_REMOVE
#endif
#ifdef WL_CALLBACK_DONE
#undef WL_CALLBACK_DONE
#endif
#ifdef WL_KEYBOARD_ENTER
#undef WL_KEYBOARD_ENTER
#endif
#ifdef WL_KEYBOARD_LEAVE
#undef WL_KEYBOARD_LEAVE
#endif
