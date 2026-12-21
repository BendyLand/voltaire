/**************************************************************************/
/*  register_server_types.cc                                              */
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
#include <cfloat>
#include <climits>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "core/version_generated.gen.h"
#include "core/os/os.hh"
#include "core/os/memory.hh"
#include "core/os/mutex.hh"
#include "core/io/file_access.hh"
#include "core/io/resource_io.hh"
#include "core/io/net_socket.hh"
#include "core/io/ip.hh"

#if defined(MODULE_ENET_ENABLED)
#include <enet/enet.h>

// Module registration

static bool enet_ok = false;

void initialize_enet_module(ModuleInitializationLevel p_level)
{
	if (p_level != MODULE_INITIALIZATION_LEVEL_SCENE) {
		return;
	}

	if (enet_initialize() != 0) {
		ERR_PRINT("ENet initialization failure");
	}
	else {
		enet_ok = true;
	}
}

void uninitialize_enet_module(ModuleInitializationLevel p_level)
{
	if (p_level != MODULE_INITIALIZATION_LEVEL_SCENE) {
		return;
	}

	if (enet_ok) {
		enet_deinitialize();
	}
}
#endif // defined(MODULE_ENET_ENABLED)


// ---------------------------------------------------------------------------
// Network Modules & Server Type Registration
// ---------------------------------------------------------------------------

#if defined(MODULE_UPNP_ENABLED)

// Module registration

void initialize_upnp_module(ModuleInitializationLevel p_level)
{
	if (p_level != MODULE_INITIALIZATION_LEVEL_SCENE) {
		return;
	}
}

void uninitialize_upnp_module(ModuleInitializationLevel p_level)
{
	if (p_level != MODULE_INITIALIZATION_LEVEL_SCENE) {
		return;
	}
}
#endif // defined(MODULE_UPNP_ENABLED)

#if defined(MODULE_WEBRTC_ENABLED)

// Module registration

void uninitialize_webrtc_module(ModuleInitializationLevel p_level)
{
	if (p_level != MODULE_INITIALIZATION_LEVEL_SCENE) {
		return;
	}
}

void initialize_webrtc_module(ModuleInitializationLevel p_level) {}
#endif // defined(MODULE_WEBRTC_ENABLED)

#if defined(MODULE_WEBSOCKET_ENABLED)

// Module registration

void uninitialize_websocket_module(ModuleInitializationLevel p_level)
{
	if (p_level != MODULE_INITIALIZATION_LEVEL_CORE) {
		return;
	}
}

void initialize_websocket_module(ModuleInitializationLevel p_level) {}
#endif // defined(MODULE_WEBSOCKET_ENABLED)

#include <cstdarg>
#include "core/typedefs.hh"
#include "core/os/condition_variable.hh"
#include "core/string/ustring.hh"
#include "core/math/vector2.hh"
#include "core/templates/rb_set.hh"
#include "servers/display/display_server.hh"

// 2D physics and navigation.
#ifndef NAVIGATION_2D_DISABLED
#endif // NAVIGATION_2D_DISABLED
#ifndef PHYSICS_2D_DISABLED
#endif // PHYSICS_2D_DISABLED

// 3D physics and navigation.
#ifndef NAVIGATION_3D_DISABLED
#endif // NAVIGATION_3D_DISABLED
#ifndef PHYSICS_3D_DISABLED
#endif // PHYSICS_3D_DISABLED

// XR
#ifndef XR_DISABLED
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

#if defined(MODULE_BMP_ENABLED)
void initialize_bmp_module(ModuleInitializationLevel p_level);
void uninitialize_bmp_module(ModuleInitializationLevel p_level);
#endif
#if defined(MODULE_DDS_ENABLED)
void initialize_dds_module(ModuleInitializationLevel p_level);
void uninitialize_dds_module(ModuleInitializationLevel p_level);
#endif
#if defined(MODULE_HDR_ENABLED)
void initialize_hdr_module(ModuleInitializationLevel p_level);
void uninitialize_hdr_module(ModuleInitializationLevel p_level);
#endif
#if defined(MODULE_JPG_ENABLED)
void initialize_jpg_module(ModuleInitializationLevel p_level);
void uninitialize_jpg_module(ModuleInitializationLevel p_level);
#endif
#if defined(MODULE_KTX_ENABLED)
void initialize_ktx_module(ModuleInitializationLevel p_level);
void uninitialize_ktx_module(ModuleInitializationLevel p_level);
#endif
#if defined(MODULE_TGA_ENABLED)
void initialize_tga_module(ModuleInitializationLevel p_level);
void uninitialize_tga_module(ModuleInitializationLevel p_level);
#endif
#if defined(MODULE_TINYEXR_ENABLED)
void initialize_tinyexr_module(ModuleInitializationLevel p_level);
void uninitialize_tinyexr_module(ModuleInitializationLevel p_level);
#endif
#if defined(MODULE_WEBP_ENABLED)
void initialize_webp_module(ModuleInitializationLevel p_level);
void uninitialize_webp_module(ModuleInitializationLevel p_level);
#endif
#if defined(MODULE_SVG_ENABLED)
void initialize_svg_module(ModuleInitializationLevel p_level);
void uninitialize_svg_module(ModuleInitializationLevel p_level);
#endif
#if defined(MODULE_VHACD_ENABLED) && !defined(PHYSICS_3D_DISABLED)
void initialize_vhacd_module(ModuleInitializationLevel p_level);
void uninitialize_vhacd_module(ModuleInitializationLevel p_level);
#endif

void unregister_server_types()
{
#if defined(MODULE_VHACD_ENABLED) && !defined(PHYSICS_3D_DISABLED)
	uninitialize_vhacd_module(MODULE_INITIALIZATION_LEVEL_SCENE);
#endif
#if defined(MODULE_SVG_ENABLED)
	uninitialize_svg_module(MODULE_INITIALIZATION_LEVEL_SCENE);
#endif
#if defined(MODULE_WEBP_ENABLED)
	uninitialize_webp_module(MODULE_INITIALIZATION_LEVEL_SCENE);
#endif
#if defined(MODULE_TINYEXR_ENABLED)
	uninitialize_tinyexr_module(MODULE_INITIALIZATION_LEVEL_SCENE);
#endif
#if defined(MODULE_TGA_ENABLED)
	uninitialize_tga_module(MODULE_INITIALIZATION_LEVEL_SCENE);
#endif
#if defined(MODULE_KTX_ENABLED)
	uninitialize_ktx_module(MODULE_INITIALIZATION_LEVEL_SCENE);
#endif
#if defined(MODULE_JPG_ENABLED)
	uninitialize_jpg_module(MODULE_INITIALIZATION_LEVEL_SCENE);
#endif
#if defined(MODULE_HDR_ENABLED)
	uninitialize_hdr_module(MODULE_INITIALIZATION_LEVEL_SCENE);
#endif
#if defined(MODULE_DDS_ENABLED)
	uninitialize_dds_module(MODULE_INITIALIZATION_LEVEL_SCENE);
#endif
#if defined(MODULE_BMP_ENABLED)
	uninitialize_bmp_module(MODULE_INITIALIZATION_LEVEL_SCENE);
#endif
	ShaderTypes::finalize();
}

void register_server_types()
{
	ShaderTypes::initialize();
#if defined(MODULE_BMP_ENABLED)
	initialize_bmp_module(MODULE_INITIALIZATION_LEVEL_SCENE);
#endif
#if defined(MODULE_DDS_ENABLED)
	initialize_dds_module(MODULE_INITIALIZATION_LEVEL_SCENE);
#endif
#if defined(MODULE_HDR_ENABLED)
	initialize_hdr_module(MODULE_INITIALIZATION_LEVEL_SCENE);
#endif
#if defined(MODULE_JPG_ENABLED)
	initialize_jpg_module(MODULE_INITIALIZATION_LEVEL_SCENE);
#endif
#if defined(MODULE_KTX_ENABLED)
	initialize_ktx_module(MODULE_INITIALIZATION_LEVEL_SCENE);
#endif
#if defined(MODULE_TGA_ENABLED)
	initialize_tga_module(MODULE_INITIALIZATION_LEVEL_SCENE);
#endif
#if defined(MODULE_TINYEXR_ENABLED)
	initialize_tinyexr_module(MODULE_INITIALIZATION_LEVEL_SCENE);
#endif
#if defined(MODULE_WEBP_ENABLED)
	initialize_webp_module(MODULE_INITIALIZATION_LEVEL_SCENE);
#endif
#if defined(MODULE_SVG_ENABLED)
	initialize_svg_module(MODULE_INITIALIZATION_LEVEL_SCENE);
#endif
#if defined(MODULE_VHACD_ENABLED) && !defined(PHYSICS_3D_DISABLED)
	initialize_vhacd_module(MODULE_INITIALIZATION_LEVEL_SCENE);
#endif
}


#if defined(RD_ENABLED)
#endif

#if defined(VULKAN_ENABLED)
#define Window VulkanX11Window
#define Font VulkanX11Font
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
#endif
#if defined(METAL_ENABLED)
#endif

// ---------------------------------------------------------------------------
// DisplayServerDriver
// ---------------------------------------------------------------------------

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

// ---------------------------------------------------------------------------
// DisplayServer
// ---------------------------------------------------------------------------

void DisplayServer::set_early_window_clear_color_override(bool p_enabled, Color p_color)
{
	window_early_clear_override_enabled = p_enabled;
	window_early_clear_override_color = p_color;
}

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

	RenderingContextDriver* rcd = DisplayServer::create_default_rendering_context
		? DisplayServer::create_default_rendering_context()
		: nullptr;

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

// ---------------------------------------------------------------------------
// AccessibilityServer, Headless Display & NativeMenu
// ---------------------------------------------------------------------------

bool AccessibilityServer::create(int p_index, Error& r_error)
{
	ERR_FAIL_INDEX_V(p_index, server_create_count, false);
	finalize();
	AccessibilityKitState* st = server_create_functions[p_index].second(r_error);
	if (r_error != OK) {
		if (st && destroy_func) {
			destroy_func(st);
		}
		return false;
	}
	kit_state = st;
	active = true;
	return true;
}

void AccessibilityServer::finalize()
{
	if (kit_state && destroy_func) {
		destroy_func(kit_state);
	}
	kit_state = nullptr;
	active = false;
}

void AccessibilityServer::register_create_function(
	const char* p_name, CreateFunction p_function, DestroyFunction p_destroy)
{
	ERR_FAIL_COND(server_create_count == MAX_SERVERS);
	// Dummy server is always last.
	server_create_functions[server_create_count] = server_create_functions[server_create_count - 1];
	server_create_functions[server_create_count - 1].first = p_name;
	server_create_functions[server_create_count - 1].second = p_function;
	if (p_destroy) {
		destroy_func = p_destroy;
	}
	server_create_count++;
}

int AccessibilityServer::get_create_function_count() { return server_create_count; }

const char* AccessibilityServer::get_create_function_name(int p_index)
{
	ERR_FAIL_INDEX_V(p_index, server_create_count, nullptr);
	return server_create_functions[p_index].first;
}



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


/* NativeMenu C-Style Ops Dispatch */

void NativeMenu::bind_driver(const NativeMenuOps* p_ops, void* p_userdata)
{
	ops = p_ops;
	userdata = p_userdata;
	initialized = true;
}

void NativeMenu::unbind_driver(void* p_userdata)
{
	if (userdata == p_userdata) {
		ops = nullptr;
		userdata = nullptr;
	}
}

void NativeMenu::initialize()
{
	initialized = true;
}

void NativeMenu::finalize()
{
	const NativeMenuOps* old_ops = ops;
	void* old_ud = userdata;
	ops = nullptr;
	userdata = nullptr;
	initialized = false;
	if (old_ops && old_ops->destroy && old_ud) {
		old_ops->destroy(old_ud);
	}
}

bool NativeMenu::has_feature(Feature p_feature)
{
	return (ops && ops->has_feature) ? ops->has_feature(userdata, p_feature) : false;
}

bool NativeMenu::has_system_menu(SystemMenus p_menu_id)
{
	return (ops && ops->has_system_menu) ? ops->has_system_menu(userdata, p_menu_id) : false;
}

RID NativeMenu::get_system_menu(SystemMenus p_menu_id)
{
	return (ops && ops->get_system_menu) ? ops->get_system_menu(userdata, p_menu_id) : RID();
}

RID NativeMenu::create_menu()
{
	if (ops && ops->create_menu) {
		return ops->create_menu(userdata);
	}
	WARN_PRINT("Global menus are not supported on this platform.");
	return RID();
}

bool NativeMenu::has_menu(const RID& p_rid)
{
	return (ops && ops->has_menu) ? ops->has_menu(userdata, p_rid) : false;
}

void NativeMenu::free_menu(const RID& p_rid)
{
	if (ops && ops->free_menu) {
		ops->free_menu(userdata, p_rid);
	}
}

void NativeMenu::popup(const RID& p_rid, const Vector2i& p_position)
{
	if (ops && ops->popup) {
		ops->popup(userdata, p_rid, p_position);
	}
}

void NativeMenu::set_minimum_width(const RID& p_rid, float p_width)
{
	if (ops && ops->set_minimum_width) {
		ops->set_minimum_width(userdata, p_rid, p_width);
	}
}

int NativeMenu::find_item_index_with_submenu(const RID& p_rid, const RID& p_submenu_rid)
{
	return (ops && ops->find_item_index_with_submenu)
		? ops->find_item_index_with_submenu(userdata, p_rid, p_submenu_rid)
		: -1;
}

void NativeMenu::set_item_accelerator(const RID& p_rid, int p_idx, Key p_keycode)
{
	if (ops && ops->set_item_accelerator) {
		ops->set_item_accelerator(userdata, p_rid, p_idx, p_keycode);
	}
}

void NativeMenu::set_item_disabled(const RID& p_rid, int p_idx, bool p_disabled)
{
	if (ops && ops->set_item_disabled) {
		ops->set_item_disabled(userdata, p_rid, p_idx, p_disabled);
	}
}

void NativeMenu::remove_item(const RID& p_rid, int p_idx)
{
	if (ops && ops->remove_item) {
		ops->remove_item(userdata, p_rid, p_idx);
	}
}

void NativeMenu::clear(const RID& p_rid)
{
	if (ops && ops->clear) {
		ops->clear(userdata, p_rid);
	}
}

// ---------------------------------------------------------------------------
// GLSLang & SVG Modules
// ---------------------------------------------------------------------------

#if defined(MODULE_GLSLANG_ENABLED)

#ifdef D3D12_ENABLED
#endif

VLTR_GCC_WARNING_PUSH_AND_IGNORE("-Wshadow")

#include <glslang/Public/ResourceLimits.h>
#include <glslang/Public/ShaderLang.h>
#include <glslang/SPIRV/GlslangToSpv.h>

VLTR_GCC_WARNING_POP

Vector<uint8_t> compile_glslang_shader(RenderingDeviceCommons::ShaderStage p_stage,
	const String& p_source_code, RenderingDeviceCommons::ShaderLanguageVersion p_language_version,
	RenderingDeviceCommons::ShaderSpirvVersion p_spirv_version, String* r_error)
{
	Vector<uint8_t> ret;
	EShLanguage stages[RenderingDeviceCommons::SHADER_STAGE_MAX] = {
		EShLangVertex,
		EShLangFragment,
		EShLangTessControl,
		EShLangTessEvaluation,
		EShLangCompute,
		EShLangRayGen,
		EShLangAnyHit,
		EShLangClosestHit,
		EShLangMiss,
		EShLangIntersect,
	};

	int ClientInputSemanticsVersion = 100; // maps to, say, #define VULKAN 100

	// The enum values can be converted directly.
	glslang::EShTargetClientVersion ClientVersion =
		(glslang::EShTargetClientVersion)p_language_version;
	glslang::EShTargetLanguageVersion TargetVersion =
		(glslang::EShTargetLanguageVersion)p_spirv_version;

	glslang::TShader shader(stages[p_stage]);
	CharString cs = p_source_code.utf8();
	const char* cs_strings = cs.get_data();
	CharString preamble;

	shader.setStrings(&cs_strings, 1);
	shader.setEnvInput(glslang::EShSourceGlsl, stages[p_stage], glslang::EShClientVulkan,
		ClientInputSemanticsVersion);
	shader.setEnvClient(glslang::EShClientVulkan, ClientVersion);
	shader.setEnvTarget(glslang::EShTargetSpv, TargetVersion);

	if (preamble.length() > 0) {
		shader.setPreamble(preamble.get_data());
	}

	bool generate_spirv_debug_info = Engine::is_generate_spirv_debug_info_enabled();
#ifdef D3D12_ENABLED
	if (OS::get_current_rendering_driver_name() == "d3d12") {
		// SPIRV to DXIL conversion does not support debug info.
		generate_spirv_debug_info = false;
	}
#endif

	EShMessages messages = (EShMessages)(EShMsgSpvRules | EShMsgVulkanRules);
	if (generate_spirv_debug_info) {
		messages = (EShMessages)(messages | EShMsgDebugInfo);
	}
	const int DefaultVersion = 100;

	// parse
	if (!shader.parse(GetDefaultResources(), DefaultVersion, false, messages)) {
		if (r_error) {
			(*r_error) = "Failed parse:\n";
			(*r_error) += shader.getInfoLog();
			(*r_error) += "\n";
			(*r_error) += shader.getInfoDebugLog();
		}
		return ret;
	}

	// link
	glslang::TProgram program;
	program.addShader(&shader);

	if (!program.link(messages)) {
		if (r_error) {
			(*r_error) = "Failed link:\n";
			(*r_error) += program.getInfoLog();
			(*r_error) += "\n";
			(*r_error) += program.getInfoDebugLog();
		}

		return ret;
	}

	std::vector<uint32_t> SpirV;
	spv::SpvBuildLogger logger;
	glslang::SpvOptions spvOptions;

	if (generate_spirv_debug_info) {
		spvOptions.generateDebugInfo = true;
		spvOptions.emitNonSemanticShaderDebugInfo = true;
		spvOptions.emitNonSemanticShaderDebugSource = true;
	}

	glslang::GlslangToSpv(*program.getIntermediate(stages[p_stage]), SpirV, &logger, &spvOptions);

	ret.resize(SpirV.size() * sizeof(uint32_t));
	{
		uint8_t* w = ret.ptrw();
		memcpy(w, &SpirV[0], SpirV.size() * sizeof(uint32_t));
	}

	return ret;
}

void initialize_glslang_module(ModuleInitializationLevel p_level)
{
	if (p_level != MODULE_INITIALIZATION_LEVEL_CORE) {
		return;
	}

	// Initialize in case it's not initialized. This is done once per thread
	// and it's safe to call multiple times.
	glslang::InitializeProcess();
}

void uninitialize_glslang_module(ModuleInitializationLevel p_level)
{
	if (p_level != MODULE_INITIALIZATION_LEVEL_CORE) {
		return;
	}

	glslang::FinalizeProcess();
}
#endif // defined(MODULE_GLSLANG_ENABLED)

#include "core/version_generated.gen.h"

#if defined(MODULE_SVG_ENABLED)

#include <thorvg.h>

HashMap<Color, Color> ImageLoader::svg_forced_color_map = HashMap<Color, Color>();

void ImageLoader::set_forced_color_map(const HashMap<Color, Color> &p_color_map) {
	svg_forced_color_map = p_color_map;
}

void ImageLoader::_svg_replace_color_property(const HashMap<Color, Color> &p_color_map, const String &p_prefix, String &r_string) {
	// Replace colors in the SVG based on what is passed in `p_color_map`.
	// Used to change the colors of editor icons based on the used theme.
	// The strings being replaced are typically of the form:
	//   fill="#5abbef"
	// But can also be 3-letter codes, include alpha, be "none" or a named color
	// string ("blue"). So we convert to Godot Color to compare with `p_color_map`.

	const int prefix_len = p_prefix.length();
	int pos = r_string.find(p_prefix);
	while (pos != -1) {
		pos += prefix_len; // Skip prefix.
		int end_pos = r_string.find_char('"', pos);
		ERR_FAIL_COND_MSG(end_pos == -1, vformat("Malformed SVG string after property \"%s\".", p_prefix));
		const String color_code = r_string.substr(pos, end_pos - pos);
		if (color_code != "none" && !color_code.begins_with("url(")) {
			const Color color = Color(color_code); // Handles both HTML codes and named colors.
			if (p_color_map.has(color)) {
				r_string = r_string.left(pos) + "#" + p_color_map[color].to_html(false) + r_string.substr(end_pos);
			}
		}
		// Search for other occurrences.
		pos = r_string.find(p_prefix, pos);
	}
}

Ref<Image> ImageLoader::load_mem_svg(const uint8_t *p_svg, int p_size, float p_scale) {
	Ref<Image> img;
	img.instantiate();

	Error err = create_image_from_utf8_buffer(img, p_svg, p_size, p_scale, false);
	ERR_FAIL_COND_V_MSG(err != OK, Ref<Image>(), vformat("ImageLoader: Failed to create SVG from buffer, error code %d.", err));

	return img;
}

Error ImageLoader::create_image_from_utf8_buffer(Ref<Image> p_image, const uint8_t *p_buffer, int p_buffer_size, float p_scale, bool p_upsample) {
	ERR_FAIL_COND_V_MSG(Math::is_zero_approx(p_scale), ERR_INVALID_PARAMETER, "ImageLoader: Can't load SVG with a scale of 0.");

	tvg::Picture *picture = tvg::Picture::gen();

	tvg::Result result = picture->load((const char *)p_buffer, p_buffer_size, "svg", nullptr, true);
	if (result != tvg::Result::Success) {
		tvg::Paint::rel(picture);
		return ERR_INVALID_DATA;
	}
	float fw, fh;
	picture->size(&fw, &fh);

	uint32_t width = MAX(1, std::round(fw * p_scale));
	uint32_t height = MAX(1, std::round(fh * p_scale));

	const uint32_t max_dimension = 16384;
	if (width > max_dimension || height > max_dimension) {
		WARN_PRINT(vformat(
				String::utf8("ImageLoader: Target canvas dimensions %d×%d (with scale %.2f) exceed the max supported dimensions %d×%d. The target canvas will be scaled down."),
				width, height, p_scale, max_dimension, max_dimension));
		width = MIN(width, max_dimension);
		height = MIN(height, max_dimension);
	}

	picture->size(width, height);

	uint32_t threads = OS::get_processor_count();
	tvg::Initializer::init(threads);
	tvg::SwCanvas *sw_canvas = tvg::SwCanvas::gen();
	Vector<uint8_t> buffer;
	buffer.resize(sizeof(uint32_t) * width * height);

	tvg::Result res = sw_canvas->target((uint32_t *)buffer.ptrw(), width, width, height, tvg::ColorSpace::ABGR8888S);
	if (res != tvg::Result::Success) {
		tvg::Paint::rel(picture);
		delete sw_canvas;
		ERR_FAIL_V_MSG(FAILED, vformat("ImageLoader: Couldn't set target on ThorVG canvas, error code %d.", res));
	}

	res = sw_canvas->add(picture);
	if (res != tvg::Result::Success) {
		delete sw_canvas;
		ERR_FAIL_V_MSG(FAILED, vformat("ImageLoader: Couldn't insert ThorVG picture on canvas, error code %d.", res));
	}

	res = sw_canvas->draw(true);
	if (res != tvg::Result::Success) {
		delete sw_canvas;
		ERR_FAIL_V_MSG(FAILED, vformat("ImageLoader: Couldn't draw ThorVG pictures on canvas, error code %d.", res));
	}

	res = sw_canvas->sync();
	if (res != tvg::Result::Success) {
		delete sw_canvas;
		ERR_FAIL_V_MSG(FAILED, vformat("ImageLoader: Couldn't sync ThorVG canvas, error code %d.", res));
	}

	p_image->set_data(width, height, false, Image::FORMAT_RGBA8, buffer);
	delete sw_canvas;

	return OK;
}

Error ImageLoader::create_image_from_utf8_buffer(Ref<Image> p_image, const PackedByteArray &p_buffer, float p_scale, bool p_upsample) {
	return create_image_from_utf8_buffer(p_image, p_buffer.ptr(), p_buffer.size(), p_scale, p_upsample);
}

Error ImageLoader::create_image_from_string(Ref<Image> p_image, String p_string, float p_scale, bool p_upsample, const HashMap<Color, Color> &p_color_map) {
	if (p_color_map.size()) {
		_svg_replace_color_property(p_color_map, "stop-color=\"", p_string);
		_svg_replace_color_property(p_color_map, "fill=\"", p_string);
		_svg_replace_color_property(p_color_map, "stroke=\"", p_string);
	}

	PackedByteArray bytes = p_string.to_utf8_buffer();

	return create_image_from_utf8_buffer(p_image, bytes, p_scale, p_upsample);
}

static Error _svg_load_image(Ref<Image> p_image, Ref<FileAccess> p_fileaccess, uint32_t p_flags, float p_scale) {
	const uint64_t len = p_fileaccess->get_length() - p_fileaccess->get_position();
	Vector<uint8_t> buffer;
	buffer.resize(len);
	p_fileaccess->get_buffer(buffer.ptrw(), buffer.size());

	String svg;
	Error err = svg.append_utf8((const char *)buffer.ptr(), buffer.size());
	if (err != OK) {
		return err;
	}

	if (p_flags & ImageFormatLoader::FLAG_CONVERT_COLORS) {
		err = ImageLoader::create_image_from_string(p_image, svg, p_scale, false, ImageLoader::svg_forced_color_map);
	} else {
		err = ImageLoader::create_image_from_string(p_image, svg, p_scale, false, HashMap<Color, Color>());
	}

	if (err != OK) {
		return err;
	} else if (p_image->is_empty()) {
		return ERR_INVALID_DATA;
	}

	if (p_flags & ImageFormatLoader::FLAG_FORCE_LINEAR) {
		p_image->srgb_to_linear();
	}
	return OK;
}

#ifdef THREADS_ENABLED
#define TVG_THREADS 1
#else
#define TVG_THREADS 0
#endif

static const char *const _svg_exts[] = { "svg", nullptr };
static Ref<ImageFormatLoader> image_loader_svg;

void initialize_svg_module(ModuleInitializationLevel p_level) {
	if (p_level != MODULE_INITIALIZATION_LEVEL_SCENE) {
		return;
	}

	if (tvg::Initializer::init(TVG_THREADS) != tvg::Result::Success) {
		return;
	}

	Image::_svg_scalable_mem_loader_func = ImageLoader::load_mem_svg;
	image_loader_svg = Ref<ImageFormatLoader>(memnew(ImageFormatLoader(_svg_load_image, _svg_exts)));
	ImageLoader::add_image_format_loader(image_loader_svg);
}

void uninitialize_svg_module(ModuleInitializationLevel p_level) {
	if (p_level != MODULE_INITIALIZATION_LEVEL_SCENE) {
		return;
	}

	if (image_loader_svg.is_null()) {
		// It failed to initialize so it was not added.
		return;
	}

	ImageLoader::remove_image_format_loader(image_loader_svg);
	image_loader_svg.unref();
	tvg::Initializer::term();
}
#endif // defined(MODULE_SVG_ENABLED)

// ---------------------------------------------------------------------------
// CameraServer & CameraFeed
// ---------------------------------------------------------------------------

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

#if defined(MODULE_CAMERA_ENABLED)

#if defined(LINUXBSD_ENABLED)

class CameraFeed;

using StreamingBuffer = Pair<void*, size_t>;

#include <linux/videodev2.h>

struct CameraFeed::PlatformData
{
	CameraFeed* owner = nullptr;
	SafeFlag exit_flag;
	Thread* thread = nullptr;
	String device_name;
	int file_descriptor = -1;
	StreamingBuffer* buffers = nullptr;
	unsigned int buffer_count = 0;

	static void update_buffer_thread_func(void* p_func);

	void _update_buffer();
	void _query_device(const String& p_device_name);
	void _add_format(v4l2_fmtdesc description, v4l2_frmsize_discrete size, int frame_numerator,
		int frame_denominator);
	bool _request_buffers();
	bool _start_capturing();
	void _read_frame();
	void _stop_capturing();
	void _unmap_buffers(unsigned int p_count);
	void _start_thread();
	bool activate();
	void deactivate() {}
};
namespace CameraLinux
{
void camera_thread_func(void* p_userdata);
void _update_devices();
bool _has_device(const String& p_device_name);
void _add_device(const String& p_device_name);
int _open_device(const String& p_device_name);
bool _is_active(const String& p_device_name);
bool _is_video_capture_device(int p_file_descriptor);
bool _can_query_format(int p_file_descriptor, int p_type);
void initialize();
void finalize();
void set_monitoring_feeds(bool p_monitoring_feeds);
} // namespace CameraLinux
#endif
#if defined(WINDOWS_ENABLED)

namespace CameraWindows
{
void add_active_cameras();
void initialize();
inline void finalize() {}
inline void set_monitoring_feeds(bool p_monitoring_feeds)
{
	CameraServer::set_monitoring_feeds_state(p_monitoring_feeds);
}
} // namespace CameraWindows
#endif
#if defined(MACOS_ENABLED)
#endif
#if defined(ANDROID_ENABLED)

#include <camera/NdkCameraDevice.h>
#include <camera/NdkCameraError.h>
#include <camera/NdkCameraManager.h>
#include <camera/NdkCameraMetadataTags.h>
#include <media/NdkImageReader.h>

using CameraRotationParams = Pair<int, int>;

struct CameraFeed::PlatformData {
	CameraFeed *owner = nullptr;
	String camera_id;
	int32_t orientation = 0;
	Ref<Image> image_y;
	Ref<Image> image_uv;
	Vector<uint8_t> data_y;
	Vector<uint8_t> data_uv;
	Vector<uint8_t> scratch_y;
	Vector<uint8_t> scratch_uv;

	ACameraManager *manager = nullptr;
	ACameraMetadata *metadata = nullptr;
	ACameraDevice *device = nullptr;
	AImageReader *reader = nullptr;
	ACameraCaptureSession *session = nullptr;
	ACaptureRequest *request = nullptr;
	ACaptureSessionOutput *session_output = nullptr;
	ACaptureSessionOutputContainer *session_output_container = nullptr;
	ACameraOutputTarget *camera_output_target = nullptr;
	Mutex callback_mutex;
	Semaphore session_closed_semaphore;
	SafeFlag is_deactivating;
	SafeFlag session_close_pending;
	SafeFlag device_error_occurred;
	bool was_active_before_pause = false;

	ACameraDevice_stateCallbacks device_callbacks = {};
	AImageReader_ImageListener image_listener = {};
	ACameraCaptureSession_stateCallbacks session_callbacks = {};

	void _add_formats();
	void _set_rotation();
	void refresh_camera_metadata();
	bool activate();
	void deactivate();
	void handle_pause();
	void handle_resume();
	void handle_rotation_change();
	~PlatformData();

	static bool calculate_rotation(const CameraRotationParams &p_params, int *r_rotation);
	static int normalize_angle(int p_angle);
	static int get_display_rotation();
	static int get_app_orientation();
	static void compact_stride_inplace(uint8_t *data, size_t width, int height, size_t stride);

	static void onError(void *context, ACameraDevice *p_device, int error);
	static void onDisconnected(void *context, ACameraDevice *p_device);
	static void onImage(void *context, AImageReader *p_reader);
	static void onSessionReady(void *context, ACameraCaptureSession *session);
	static void onSessionActive(void *context, ACameraCaptureSession *session);
	static void onSessionClosed(void *context, ACameraCaptureSession *session);
};

namespace CameraAndroid
{
void update_feeds();
void remove_all_feeds();
void initialize();
void finalize();
void set_monitoring_feeds(bool p_monitoring_feeds);
void handle_application_pause();
void handle_application_resume();
void handle_display_rotation_change(int p_orientation);
} // namespace CameraAndroid
#endif

void initialize_camera_module(ModuleInitializationLevel p_level) {
	if (p_level != MODULE_INITIALIZATION_LEVEL_SCENE) {
		return;
	}

#if defined(LINUXBSD_ENABLED)
	CameraServer::bind(&CameraLinux::initialize, &CameraLinux::finalize, &CameraLinux::set_monitoring_feeds);
#endif
#if defined(WINDOWS_ENABLED)
	CameraServer::bind(&CameraWindows::initialize, &CameraWindows::finalize, &CameraWindows::set_monitoring_feeds);
#endif
#if defined(MACOS_ENABLED)
	CameraServer::bind(&CameraApple::initialize, &CameraApple::finalize, &CameraApple::set_monitoring_feeds, &CameraApple::handle_application_pause, &CameraApple::handle_application_resume, &CameraApple::handle_display_rotation_change);
#endif
#if defined(ANDROID_ENABLED)
	CameraServer::bind(&CameraAndroid::initialize, &CameraAndroid::finalize, &CameraAndroid::set_monitoring_feeds, &CameraAndroid::handle_application_pause, &CameraAndroid::handle_application_resume, &CameraAndroid::handle_display_rotation_change);
#endif
}

void uninitialize_camera_module(ModuleInitializationLevel p_level) {
	if (p_level != MODULE_INITIALIZATION_LEVEL_SCENE) {
		return;
	}
}

#if defined(LINUXBSD_ENABLED)
#include <dirent.h>
#include <fcntl.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <unistd.h>

void CameraLinux::camera_thread_func(void* p_userdata)
{
	(void)p_userdata;
	_update_devices();
}

void CameraLinux::_update_devices()
{
	ERR_FAIL_NULL(CameraServer::data);
	ERR_FAIL_NULL(CameraServer::data);

	while (!CameraServer::data->exit_flag.is_set()) {
		{
			MutexLock lock(CameraServer::data->camera_mutex);

			for (int i = CameraServer::data->feeds.size() - 1; i >= 0; i--) {
				Ref<CameraFeed> feed = CameraServer::data->feeds[i];
				if (feed.is_null()) {
					continue;
				}
				String device_name = feed->get_device_name();
				if (!_is_active(device_name)) {
					CameraServer::remove_feed(feed);
				}
			}

			struct dirent** devices;
			int count = scandir("/dev", &devices, nullptr, alphasort);

			if (count != -1) {
				for (int i = 0; i < count; i++) {
					struct dirent* device = devices[i];
					if (strncmp(device->d_name, "video", 5) == 0) {
						String device_name = String("/dev/") + String(device->d_name);
						if (!_has_device(device_name)) {
							_add_device(device_name);
						}
					}
					free(device);
				}
			}

			free(devices);
		}
		usleep(1000000);
	}
}

bool CameraLinux::_has_device(const String& p_device_name)
{
	ERR_FAIL_NULL_V(CameraServer::data, false);

	for (int i = 0; i < CameraServer::data->feeds.size(); i++) {
		Ref<CameraFeed> feed = CameraServer::data->feeds[i];
		if (feed.is_null()) {
			continue;
		}
		if (feed->get_device_name() == p_device_name) {
			return true;
		}
	}
	return false;
}

void CameraLinux::_add_device(const String& p_device_name)
{
	int file_descriptor = _open_device(p_device_name);

	if (file_descriptor != -1) {
		if (_is_video_capture_device(file_descriptor)) {
			Ref<CameraFeed> feed;
			feed.instantiate();
			feed->init_linux(p_device_name);
			CameraServer::add_feed(feed);
		}
	}

	close(file_descriptor);
}

int CameraLinux::_open_device(const String& p_device_name)
{
	struct stat s;

	if (stat(p_device_name.ascii().get_data(), &s) == -1) {
		return -1;
	}

	if (!S_ISCHR(s.st_mode)) {
		return -1;
	}

	return open(p_device_name.ascii().get_data(), O_RDWR | O_NONBLOCK, 0);
}

// TODO any cheaper/cleaner way to check if file descriptor is invalid?
bool CameraLinux::_is_active(const String& p_device_name)
{
	struct v4l2_capability capability;
	bool result = false;
	int file_descriptor = _open_device(p_device_name);
	if (file_descriptor != -1 && ioctl(file_descriptor, VIDIOC_QUERYCAP, &capability) != -1) {
		result = true;
	}
	close(file_descriptor);
	return result;
}

bool CameraLinux::_is_video_capture_device(int p_file_descriptor)
{
	struct v4l2_capability capability;

	if (ioctl(p_file_descriptor, VIDIOC_QUERYCAP, &capability) == -1) {
		return false;
	}

	if (!(capability.capabilities & V4L2_CAP_VIDEO_CAPTURE)) {
		return false;
	}

	if (!(capability.capabilities & V4L2_CAP_STREAMING)) {
		return false;
	}

	return _can_query_format(p_file_descriptor, V4L2_BUF_TYPE_VIDEO_CAPTURE);
}

bool CameraLinux::_can_query_format(int p_file_descriptor, int p_type)
{
	struct v4l2_format format;
	memset(&format, 0, sizeof(format));
	format.type = p_type;

	return ioctl(p_file_descriptor, VIDIOC_G_FMT, &format) != -1;
}

void CameraLinux::initialize() {}

void CameraLinux::finalize()
{
	if (!CameraServer::data) {
		return;
	}
	CameraServer::data->exit_flag.set();
	if (CameraServer::data->camera_thread.is_started()) {
		CameraServer::data->camera_thread.wait_to_finish();
	}
}

void CameraLinux::set_monitoring_feeds(bool p_monitoring_feeds)
{
	ERR_FAIL_NULL(CameraServer::data);
	if (p_monitoring_feeds == CameraServer::is_monitoring_feeds()) {
		return;
	}

	CameraServer::set_monitoring_feeds_state(p_monitoring_feeds);
	if (p_monitoring_feeds) {
		CameraServer::data->exit_flag.clear();
		CameraServer::data->camera_thread.start(CameraLinux::camera_thread_func, nullptr);
	}
	else {
		CameraServer::data->exit_flag.set();
		if (CameraServer::data->camera_thread.is_started()) {
			CameraServer::data->camera_thread.wait_to_finish();
		}
	}
}

#include <sys/mman.h>

void CameraFeed::PlatformData::update_buffer_thread_func(void* p_func)
{
	if (p_func) {
		CameraFeed::PlatformData* camera_feed_linux = (CameraFeed::PlatformData*)p_func;
		camera_feed_linux->_update_buffer();
	}
}

void CameraFeed::PlatformData::_update_buffer()
{
	while (!exit_flag.is_set()) {
		_read_frame();
		usleep(10000);
	}
}

void CameraFeed::PlatformData::_query_device(const String& p_device_name)
{
	file_descriptor = open(p_device_name.ascii().get_data(), O_RDWR | O_NONBLOCK, 0);
	ERR_FAIL_COND_MSG(file_descriptor == -1,
		vformat("Cannot open file descriptor for %s. Error: %d.", p_device_name, errno));

	struct v4l2_capability capability;
	if (ioctl(file_descriptor, VIDIOC_QUERYCAP, &capability) == -1) {
		ERR_FAIL_MSG(vformat("Cannot query device. Error: %d.", errno));
	}
	owner->name = String((char*)capability.card);

	for (int index = 0;; index++) {
		struct v4l2_fmtdesc fmtdesc;
		memset(&fmtdesc, 0, sizeof(fmtdesc));
		fmtdesc.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
		fmtdesc.index = index;

		if (ioctl(file_descriptor, VIDIOC_ENUM_FMT, &fmtdesc) == -1) {
			break;
		}

		for (int res_index = 0;; res_index++) {
			struct v4l2_frmsizeenum frmsizeenum;
			memset(&frmsizeenum, 0, sizeof(frmsizeenum));
			frmsizeenum.pixel_format = fmtdesc.pixelformat;
			frmsizeenum.index = res_index;

			if (ioctl(file_descriptor, VIDIOC_ENUM_FRAMESIZES, &frmsizeenum) == -1) {
				break;
			}

			for (int framerate_index = 0;; framerate_index++) {
				struct v4l2_frmivalenum frmivalenum;
				memset(&frmivalenum, 0, sizeof(frmivalenum));
				frmivalenum.pixel_format = fmtdesc.pixelformat;
				frmivalenum.width = frmsizeenum.discrete.width;
				frmivalenum.height = frmsizeenum.discrete.height;
				frmivalenum.index = framerate_index;

				if (ioctl(file_descriptor, VIDIOC_ENUM_FRAMEINTERVALS, &frmivalenum) == -1) {
					if (framerate_index == 0) {
						_add_format(fmtdesc, frmsizeenum.discrete, -1, 1);
					}
					break;
				}

				_add_format(fmtdesc, frmsizeenum.discrete, frmivalenum.discrete.numerator,
					frmivalenum.discrete.denominator);
			}
		}
	}

	close(file_descriptor);
}

void CameraFeed::PlatformData::_add_format(v4l2_fmtdesc p_description, v4l2_frmsize_discrete p_size,
	int p_frame_numerator, int p_frame_denominator)
{
	FeedFormat feed_format;
	tuple_get<0>(feed_format) = p_size.width;
	tuple_get<1>(feed_format) = p_size.height;
	tuple_get<2>(feed_format) = String((char*)p_description.description);
	tuple_get<3>(feed_format) = p_frame_numerator;
	tuple_get<4>(feed_format) = p_frame_denominator;
	tuple_get<5>(feed_format) = p_description.pixelformat;
	print_verbose(vformat("%s %dx%d@%d/%dfps", (char*)p_description.description, p_size.width,
		p_size.height, p_frame_denominator, p_frame_numerator));
	owner->formats.push_back(feed_format);
}

bool CameraFeed::PlatformData::_request_buffers()
{
	struct v4l2_requestbuffers requestbuffers;

	memset(&requestbuffers, 0, sizeof(requestbuffers));
	requestbuffers.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
	requestbuffers.memory = V4L2_MEMORY_MMAP;
	requestbuffers.count = 4;

	if (ioctl(file_descriptor, VIDIOC_REQBUFS, &requestbuffers) == -1) {
		ERR_FAIL_V_MSG(false, vformat("ioctl(VIDIOC_REQBUFS) error: %d.", errno));
	}

	ERR_FAIL_COND_V_MSG(requestbuffers.count < 2, false, "Not enough buffers granted.");

	buffer_count = requestbuffers.count;
	buffers = new StreamingBuffer[buffer_count];

	for (unsigned int i = 0; i < buffer_count; i++) {
		struct v4l2_buffer buffer;

		memset(&buffer, 0, sizeof(buffer));
		buffer.type = requestbuffers.type;
		buffer.memory = V4L2_MEMORY_MMAP;
		buffer.index = i;

		if (ioctl(file_descriptor, VIDIOC_QUERYBUF, &buffer) == -1) {
			delete[] buffers;
			ERR_FAIL_V_MSG(false, vformat("ioctl(VIDIOC_QUERYBUF) error: %d.", errno));
		}

		buffers[i].second = buffer.length;
		buffers[i].first = mmap(nullptr, buffer.length, PROT_READ | PROT_WRITE, MAP_SHARED,
			file_descriptor, buffer.m.offset);

		if (buffers[i].first == MAP_FAILED) {
			_unmap_buffers(i);
			delete[] buffers;
			ERR_FAIL_V_MSG(false, "Mapping buffers failed.");
		}
	}

	return true;
}

bool CameraFeed::PlatformData::_start_capturing()
{
	for (unsigned int i = 0; i < buffer_count; i++) {
		struct v4l2_buffer buffer;

		memset(&buffer, 0, sizeof(buffer));
		buffer.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
		buffer.memory = V4L2_MEMORY_MMAP;
		buffer.index = i;

		if (ioctl(file_descriptor, VIDIOC_QBUF, &buffer) == -1) {
			ERR_FAIL_V_MSG(false, vformat("ioctl(VIDIOC_QBUF) error: %d.", errno));
		}
	}

	enum v4l2_buf_type type;
	type = V4L2_BUF_TYPE_VIDEO_CAPTURE;

	if (ioctl(file_descriptor, VIDIOC_STREAMON, &type) == -1) {
		ERR_FAIL_V_MSG(false, vformat("ioctl(VIDIOC_STREAMON) error: %d.", errno));
	}

	return true;
}

void CameraFeed::PlatformData::_read_frame()
{
	struct v4l2_buffer buffer;
	memset(&buffer, 0, sizeof(buffer));
	buffer.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
	buffer.memory = V4L2_MEMORY_MMAP;

	if (ioctl(file_descriptor, VIDIOC_DQBUF, &buffer) == -1) {
		if (errno != EAGAIN) {
			print_error(vformat("ioctl(VIDIOC_DQBUF) error: %d.", errno));
			exit_flag.set();
		}
		return;
	}


	if (ioctl(file_descriptor, VIDIOC_QBUF, &buffer) == -1) {
		print_error(vformat("ioctl(VIDIOC_QBUF) error: %d.", errno));
	}
}

void CameraFeed::PlatformData::_stop_capturing()
{
	enum v4l2_buf_type type;
	type = V4L2_BUF_TYPE_VIDEO_CAPTURE;

	if (ioctl(file_descriptor, VIDIOC_STREAMOFF, &type) == -1) {
		print_error(vformat("ioctl(VIDIOC_STREAMOFF) error: %d.", errno));
	}
}

void CameraFeed::PlatformData::_unmap_buffers(unsigned int p_count)
{
	for (unsigned int i = 0; i < p_count; i++) {
		munmap(buffers[i].first, buffers[i].second);
	}
}

void CameraFeed::PlatformData::_start_thread()
{
	exit_flag.clear();
	thread = memnew(Thread);
	thread->start(CameraFeed::PlatformData::update_buffer_thread_func, this);
}

bool CameraFeed::PlatformData::activate()
{
	ERR_FAIL_COND_V_MSG(
		owner->selected_format == -1, false, "CameraFeed format needs to be set before activating.");
	file_descriptor = open(device_name.ascii().get_data(), O_RDWR | O_NONBLOCK, 0);
	if (_request_buffers() && _start_capturing()) {
		_start_thread();
		return true;
	}
	ERR_FAIL_V_MSG(false, "Could not activate feed.");
}

void CameraFeed::init_linux(const String& p_device_name)
{
	impl = memnew(PlatformData);
	impl->owner = this;
	impl->device_name = p_device_name;
	impl->_query_device(p_device_name);
}
#endif // defined(LINUXBSD_ENABLED)

#if defined(WINDOWS_ENABLED)


///@TODO sorry guys, I got about 80% through implementing this using DirectShow only
// to find out Microsoft deprecated half the API and its replacement is as confusing
// as they could make it. Joey suggested looking into libuvc which offers a more direct
// route to webcams over USB and this is very promising but it wouldn't compile on
// windows for me...I've gutted the classes I implemented DirectShow in just to have
// a skeleton for someone to work on, mail me for more details or if you want a copy....

//////////////////////////////////////////////////////////////////////////
// CameraFeedWindows - Subclass for our camera feed on windows

/// @TODO need to implement this


//////////////////////////////////////////////////////////////////////////
// CameraWindows - Subclass for our camera server on windows

void CameraWindows::add_active_cameras() {
	///@TODO scan through any active cameras and create CameraFeedWindows objects for them
}

void CameraWindows::initialize() {
	// Find cameras active right now
	add_active_cameras();

	// need to add something that will react to devices being connected/removed...
}
#endif // defined(WINDOWS_ENABLED)

#if defined(ANDROID_ENABLED)


// Scope guard to ensure AImage instances are always deleted.
class ScopedAImage {
	AImage *image = nullptr;

public:
	ScopedAImage() = default;
	~ScopedAImage() {
		reset();
	}

	ScopedAImage(const ScopedAImage &) = delete;
	ScopedAImage &operator=(const ScopedAImage &) = delete;

	AImage **out() {
		return &image;
	}

	AImage *get() const {
		return image;
	}

	void reset(AImage *p_image = nullptr) {
		if (image != nullptr) {
			AImage_delete(image);
		}
		image = p_image;
	}
};

//////////////////////////////////////////////////////////////////////////
// Helper functions
//
// The following code enables you to view the contents of a media type while
// debugging.

#ifndef IF_EQUAL_RETURN
#define MAKE_FORMAT_CONST(suffix) AIMAGE_FORMAT_##suffix
#define IF_EQUAL_RETURN(param, val) \
	if (MAKE_FORMAT_CONST(val) == param) \
	return #val
#endif

String GetFormatName(const int32_t &format) {
	IF_EQUAL_RETURN(format, YUV_420_888);
	IF_EQUAL_RETURN(format, RGB_888);
	IF_EQUAL_RETURN(format, RGBA_8888);

	return "Unsupported";
}

//////////////////////////////////////////////////////////////////////////

CameraFeed::PlatformData::~PlatformData() {
	if (owner && owner->is_active()) {
		deactivate();
	}
	if (metadata != nullptr) {
		ACameraMetadata_free(metadata);
		metadata = nullptr;
	}
}

void CameraFeed::PlatformData::refresh_camera_metadata() {
	ERR_FAIL_NULL_MSG(manager, vformat("Camera %s: Cannot refresh metadata, manager is null.", camera_id));

	if (metadata != nullptr) {
		ACameraMetadata_free(metadata);
		metadata = nullptr;
	}

	camera_status_t status = ACameraManager_getCameraCharacteristics(manager, camera_id.utf8().get_data(), &metadata);
	if (status != ACAMERA_OK || metadata == nullptr) {
		ERR_FAIL_MSG(vformat("Camera %s: Failed to refresh metadata (status: %d).", camera_id, status));
	}

	ACameraMetadata_const_entry orientation_entry;
	status = ACameraMetadata_getConstEntry(metadata, ACAMERA_SENSOR_ORIENTATION, &orientation_entry);
	if (status == ACAMERA_OK) {
		orientation = orientation_entry.data.i32[0];
		print_verbose(vformat("Camera %s: Orientation updated to %d.", camera_id, orientation));
	} else {
		ERR_PRINT(vformat("Camera %s: Failed to get sensor orientation after refresh (status: %d).", camera_id, status));
	}

	owner->formats.clear();
	_add_formats();

	print_verbose(vformat("Camera %s: Metadata refreshed successfully.", camera_id));
}

void CameraFeed::PlatformData::_set_rotation() {
	if (!metadata) {
		print_verbose(vformat("Camera %s: Metadata is null in _set_rotation, attempting refresh.", camera_id));
		refresh_camera_metadata();
	}

	float image_rotation = 0.0f;
	int calculated_rotation = 0;
	bool has_rotation = false;

	if (metadata) {
		CameraRotationParams params = {orientation, get_app_orientation()};

		has_rotation = calculate_rotation(params, &calculated_rotation);
	} else {
		ERR_PRINT(vformat("Camera %s: Cannot update rotation, metadata unavailable after refresh, using fallback.", camera_id));
	}

	if (has_rotation) {
		image_rotation = static_cast<float>(calculated_rotation);
	} else {
		int display_rotation = DisplayServer::is_initialized() ? DisplayServer::get_driver()->get_display_rotation() : 0;
		switch (display_rotation) {
			case 90:
				display_rotation = 270;
				break;
			case 270:
				display_rotation = 90;
				break;
			default:
				break;
		}

		int sign = owner->position == CameraFeed::FEED_FRONT ? 1 : -1;
		image_rotation = (orientation - display_rotation * sign + 360) % 360;
	}

	owner->transform = Transform2D();
	owner->transform = owner->transform.rotated(Math::deg_to_rad(image_rotation));
}

void CameraFeed::PlatformData::_add_formats() {
	// Get supported owner->formats
	ACameraMetadata_const_entry owner->formats;
	camera_status_t status = ACameraMetadata_getConstEntry(metadata, ACAMERA_SCALER_AVAILABLE_STREAM_CONFIGURATIONS, &owner->formats);

	if (status == ACAMERA_OK) {
		for (uint32_t f = 0; f < owner->formats.count; f += 4) {
			// Only support output streams
			int32_t input = owner->formats.data.i32[f + 3];
			if (input) {
				continue;
			}

			// Get format and resolution
			int32_t format = owner->formats.data.i32[f + 0];
			if (format == AIMAGE_FORMAT_YUV_420_888 ||
					format == AIMAGE_FORMAT_RGBA_8888 ||
					format == AIMAGE_FORMAT_RGB_888) {
				CameraFeed::FeedFormat feed_format;
				tuple_get<0>(feed_format) = owner->formats.data.i32[f + 1];
				tuple_get<1>(feed_format) = owner->formats.data.i32[f + 2];
				tuple_get<2>(feed_format) = GetFormatName(format);
				tuple_get<5>(feed_format) = format;
				this->formats.append(feed_format);
			}
		}
	}
}

bool CameraFeed::PlatformData::activate() {
	ERR_FAIL_COND_V_MSG(owner->formats.is_empty(), false, "No camera owner->formats available.");
	ERR_FAIL_INDEX_V_MSG(owner->selected_format, owner->formats.size(), false,
			vformat("CameraFeed format needs to be set before activating. Selected format index: %d (owner->formats size: %d)", owner->selected_format, owner->formats.size()));
	if (owner->is_active()) {
		owner->deactivate_feed();
	};

	// Clear deactivation and error flags before starting activation.
	is_deactivating.clear();
	device_error_occurred.clear();

	// Request permission
	if (!OS::request_permission("CAMERA")) {
		return false;
	}

	// Open device
	device_callbacks = {
		.context = this,
		.onDisconnected = onDisconnected,
		.onError = onError,
	};
	camera_status_t c_status = ACameraManager_openCamera(manager, camera_id.utf8().get_data(), &device_callbacks, &device);
	if (c_status != ACAMERA_OK) {
		print_error(vformat("Camera %s: Failed to open camera (status: %d)", camera_id, c_status));
		owner->deactivate_feed();
		return false;
	}

	// Create image reader
	const FeedFormat &feed_format = owner->formats[owner->selected_format];
	media_status_t m_status = AImageReader_new(tuple_get<0>(feed_format), tuple_get<1>(feed_format), tuple_get<5>(feed_format), 1, &reader);
	if (m_status != AMEDIA_OK) {
		print_error(vformat("Camera %s: Failed to create image reader (status: %d)", camera_id, m_status));
		owner->deactivate_feed();
		return false;
	}

	// Get image listener
	image_listener = {
		.context = this,
		.onImageAvailable = onImage,
	};
	m_status = AImageReader_setImageListener(reader, &image_listener);
	if (m_status != AMEDIA_OK) {
		print_error(vformat("Camera %s: Failed to set image listener (status: %d)", camera_id, m_status));
		owner->deactivate_feed();
		return false;
	}

	// Get image surface
	ANativeWindow *surface;
	m_status = AImageReader_getWindow(reader, &surface);
	if (m_status != AMEDIA_OK) {
		print_error(vformat("Camera %s: Failed to get image surface (status: %d)", camera_id, m_status));
		owner->deactivate_feed();
		return false;
	}

	// Prepare session outputs
	c_status = ACaptureSessionOutput_create(surface, &session_output);
	if (c_status != ACAMERA_OK) {
		print_error(vformat("Camera %s: Failed to create session output (status: %d)", camera_id, c_status));
		owner->deactivate_feed();
		return false;
	}

	c_status = ACaptureSessionOutputContainer_create(&session_output_container);
	if (c_status != ACAMERA_OK) {
		print_error(vformat("Camera %s: Failed to create session output container (status: %d)", camera_id, c_status));
		owner->deactivate_feed();
		return false;
	}

	c_status = ACaptureSessionOutputContainer_add(session_output_container, session_output);
	if (c_status != ACAMERA_OK) {
		print_error(vformat("Camera %s: Failed to add session output to container (status: %d)", camera_id, c_status));
		owner->deactivate_feed();
		return false;
	}

	// Create capture session
	session_callbacks = {
		.context = this,
		.onClosed = onSessionClosed,
		.onReady = onSessionReady,
		.onActive = onSessionActive
	};
	c_status = ACameraDevice_createCaptureSession(device, session_output_container, &session_callbacks, &session);
	if (c_status != ACAMERA_OK) {
		print_error(vformat("Camera %s: Failed to create capture session (status: %d)", camera_id, c_status));
		owner->deactivate_feed();
		return false;
	}

	// Create capture request
	c_status = ACameraDevice_createCaptureRequest(device, TEMPLATE_PREVIEW, &request);
	if (c_status != ACAMERA_OK) {
		print_error(vformat("Camera %s: Failed to create capture request (status: %d)", camera_id, c_status));
		owner->deactivate_feed();
		return false;
	}

	// Set capture target
	c_status = ACameraOutputTarget_create(surface, &camera_output_target);
	if (c_status != ACAMERA_OK) {
		print_error(vformat("Camera %s: Failed to create camera output target (status: %d)", camera_id, c_status));
		owner->deactivate_feed();
		return false;
	}

	c_status = ACaptureRequest_addTarget(request, camera_output_target);
	if (c_status != ACAMERA_OK) {
		print_error(vformat("Camera %s: Failed to add target to capture request (status: %d)", camera_id, c_status));
		owner->deactivate_feed();
		return false;
	}

	// Start capture
	c_status = ACameraCaptureSession_setRepeatingRequest(session, nullptr, 1, &request, nullptr);
	if (c_status != ACAMERA_OK) {
		print_error(vformat("Camera %s: Failed to start repeating request (status: %d)", camera_id, c_status));
		owner->deactivate_feed();
		return false;
	}

	return true;
}

void CameraFeed::PlatformData::handle_pause() {
	if (owner->is_active()) {
		was_active_before_pause = true;
		print_verbose(vformat("Camera %s: Pausing (was owner->active).", camera_id));
		owner->deactivate_feed();
	} else {
		was_active_before_pause = false;
	}
}

void CameraFeed::PlatformData::handle_resume() {
	if (was_active_before_pause) {
		print_verbose(vformat("Camera %s: Resuming.", camera_id));
		owner->activate_feed();
		was_active_before_pause = false;
	}
}

void CameraFeed::PlatformData::handle_rotation_change() {
	if (!owner->is_active()) {
		return;
	}

	print_verbose(vformat("Camera %s: Handling rotation change.", camera_id));
	refresh_camera_metadata();
	_set_rotation();
}

// In-place stride compaction (handles row padding).
void CameraFeed::PlatformData::compact_stride_inplace(uint8_t *data, size_t width, int height, size_t stride) {
	if (stride <= width) {
		return;
	}

	uint8_t *src_row = data + stride;
	uint8_t *dst_row = data + width;

	for (int y = 1; y < height; y++) {
		memmove(dst_row, src_row, width);
		src_row += stride;
		dst_row += width;
	}
}

void CameraFeed::PlatformData::onImage(void *context, AImageReader *p_reader) {
	CameraFeed::PlatformData *feed = static_cast<CameraFeed::PlatformData *>(context);

	// Check deactivation flag before acquiring mutex to avoid using resources
	// that may be deleted during owner->deactivate_feed(). This is a racy check but
	// safe because we only transition is_deactivating from false->true during
	// deactivation, and back to false only at the start of activation.
	if (feed->is_deactivating.is_set()) {
		// Don't try to acquire images - the reader may be deleted.
		// Android will clean up pending images when the reader is deleted.
		return;
	}

	MutexLock lock(feed->callback_mutex);

	// Re-check after acquiring mutex in case deactivation started while waiting.
	if (feed->is_deactivating.is_set()) {
		return;
	}

	// If feed is not owner->active, we must still acquire and discard the image to
	// free the buffer slot. Otherwise, with maxImages=1, the buffer stays full
	// and no new frames will arrive (onImage won't be called again).
	// This can happen when a frame arrives between owner->activate_feed() returning
	// and owner->active=true being set in the base class.
	if (!feed->owner->is_active()) {
		AImage *pending_image = nullptr;
		if (AImageReader_acquireNextImage(p_reader, &pending_image) == AMEDIA_OK && pending_image != nullptr) {
			AImage_delete(pending_image);
		}
		return;
	}

	Vector<uint8_t> data_y;
	Vector<uint8_t> data_uv;

	// Get image
	ScopedAImage image_guard;
	media_status_t status = AImageReader_acquireNextImage(p_reader, image_guard.out());
	ERR_FAIL_COND(status != AMEDIA_OK);
	AImage *image = image_guard.get();

	// Get image data
	uint8_t *data = nullptr;
	int len = 0;
	int32_t pixel_stride, row_stride;
	FeedFormat format = feed->get_format();
	int width = tuple_get<0>(format);
	int height = tuple_get<1>(format);

	switch (tuple_get<5>(format)) {
		case AIMAGE_FORMAT_YUV_420_888: {
			int32_t y_row_stride;
			AImage_getPlaneRowStride(image, 0, &y_row_stride);
			AImage_getPlaneData(image, 0, &data, &len);

			if (len <= 0) {
				return;
			}

			int64_t y_size = Image::get_image_data_size(width, height, Image::FORMAT_R8, false);

			if (y_row_stride == width && len == y_size) {
				data_y.resize(y_size);
				memcpy(data_y.ptrw(), data, y_size);
			} else {
				// Validate buffer size before compaction to prevent out-of-bounds read.
				int64_t required_y_len = (int64_t)y_row_stride * (height - 1) + width;
				if (len < required_y_len) {
					return;
				}
				if (feed->scratch_y.size() < len) {
					feed->scratch_y.resize(len);
				}
				memcpy(feed->scratch_y.ptrw(), data, len);
				CameraFeed::PlatformData::compact_stride_inplace(feed->scratch_y.ptrw(), width, height, y_row_stride);
				data_y.resize(y_size);
				memcpy(data_y.ptrw(), feed->scratch_y.ptr(), y_size);
			}

			AImage_getPlanePixelStride(image, 1, &pixel_stride);
			AImage_getPlaneRowStride(image, 1, &row_stride);
			AImage_getPlaneData(image, 1, &data, &len);

			if (len <= 0) {
				return;
			}

			int64_t uv_size = Image::get_image_data_size(width / 2, height / 2, Image::FORMAT_RG8, false);

			int uv_width = width / 2;
			int uv_height = height / 2;

			uint8_t *data_v = nullptr;
			int32_t v_pixel_stride = 0;
			int32_t v_row_stride = 0;
			int len_v = 0;

			if (pixel_stride != 2) {
				AImage_getPlanePixelStride(image, 2, &v_pixel_stride);
				AImage_getPlaneRowStride(image, 2, &v_row_stride);
				AImage_getPlaneData(image, 2, &data_v, &len_v);
				if (len_v <= 0) {
					return;
				}
			}

			if (pixel_stride == 2 && row_stride == uv_width * 2 && len == uv_size) {
				data_uv.resize(uv_size);
				memcpy(data_uv.ptrw(), data, uv_size);
			} else if (pixel_stride == 2) {
				// Allow 1-2 byte tolerance for UV buffer (some devices omit final bytes).
				int64_t required_uv_len = (int64_t)row_stride * (uv_height - 1) + uv_width * 2;
				const int64_t UV_TOLERANCE = 2;
				if (len < required_uv_len - UV_TOLERANCE) {
					return;
				}

				if (feed->scratch_uv.size() < required_uv_len) {
					feed->scratch_uv.resize(required_uv_len);
				}
				if (len < required_uv_len) {
					memset(feed->scratch_uv.ptrw() + len, 128, required_uv_len - len);
				}
				memcpy(feed->scratch_uv.ptrw(), data, len);
				if (row_stride != uv_width * 2) {
					CameraFeed::PlatformData::compact_stride_inplace(feed->scratch_uv.ptrw(), uv_width * 2, uv_height, row_stride);
				}
				data_uv.resize(uv_size);
				memcpy(data_uv.ptrw(), feed->scratch_uv.ptr(), uv_size);
			} else {
				if (data_v && len_v > 0) {
					data_uv.resize(uv_size);
					uint8_t *dst = data_uv.ptrw();
					uint8_t *src_u = data;
					uint8_t *src_v = data_v;
					for (int row = 0; row < uv_height; row++) {
						for (int col = 0; col < uv_width; col++) {
							dst[col * 2] = src_u[col * pixel_stride];
							dst[col * 2 + 1] = src_v[col * v_pixel_stride];
						}
						dst += uv_width * 2;
						src_u += row_stride;
						src_v += v_row_stride;
					}
				} else {
					data_uv.resize(uv_size);
					memset(data_uv.ptrw(), 128, uv_size);
				}
			}

			// Defer to main thread to avoid race conditions with Renderer.
			feed->image_y.instantiate();
			feed->image_y->initialize_data(width, height, false, Image::FORMAT_R8, data_y);

			feed->image_uv.instantiate();
			feed->image_uv->initialize_data(width / 2, height / 2, false, Image::FORMAT_RG8, data_uv);

			feed->call_deferred("set_ycbcr_images", feed->image_y, feed->image_uv);
			break;
		}
		case AIMAGE_FORMAT_RGBA_8888: {
			AImage_getPlaneData(image, 0, &data, &len);
			if (len <= 0) {
				return;
			}
			int64_t size = Image::get_image_data_size(width, height, Image::FORMAT_RGBA8, false);
			data_y.resize(len > size ? len : size);
			memcpy(data_y.ptrw(), data, len);

			feed->image_y.instantiate();
			feed->image_y->initialize_data(width, height, false, Image::FORMAT_RGBA8, data_y);

			feed->call_deferred("set_rgb_image", feed->image_y);
			break;
		}
		case AIMAGE_FORMAT_RGB_888: {
			AImage_getPlaneData(image, 0, &data, &len);
			if (len <= 0) {
				return;
			}
			int64_t size = Image::get_image_data_size(width, height, Image::FORMAT_RGB8, false);
			data_y.resize(len > size ? len : size);
			memcpy(data_y.ptrw(), data, len);

			feed->image_y.instantiate();
			feed->image_y->initialize_data(width, height, false, Image::FORMAT_RGB8, data_y);

			feed->call_deferred("set_rgb_image", feed->image_y);
			break;
		}
		default:
			return;
	}

	if (!feed->formats.is_empty()) {
		if (feed->metadata != nullptr) {
			feed->_set_rotation();
		} else {
			print_verbose(vformat("Camera %s: Metadata invalidated in onImage, attempting refresh.", feed->camera_id));
			feed->refresh_camera_metadata();
			if (feed->metadata != nullptr && !feed->formats.is_empty()) {
				feed->_set_rotation();
			}
		}
	}

	// Release image happens automatically via ScopedAImage.
}

void CameraFeed::PlatformData::onSessionReady(void *context, ACameraCaptureSession *session) {
	print_verbose("Capture session ready");
}

void CameraFeed::PlatformData::onSessionActive(void *context, ACameraCaptureSession *session) {
	print_verbose("Capture session owner->active");
}

void CameraFeed::PlatformData::onSessionClosed(void *context, ACameraCaptureSession *p_session) {
	CameraFeed::PlatformData *feed = static_cast<CameraFeed::PlatformData *>(context);
	// Only post if owner->deactivate_feed() is waiting for us. This prevents
	// spurious posts from error-triggered session closes that could
	// desynchronize the semaphore count.
	if (feed->session_close_pending.is_set()) {
		feed->session_closed_semaphore.post();
	}
}

void CameraFeed::PlatformData::deactivate() {
	// Signal that deactivation is in progress. This prevents onImage callbacks
	// from using resources that may be deleted during cleanup.
	is_deactivating.set();

	// First, remove image listener to prevent new callbacks.
	if (reader != nullptr) {
		AImageReader_setImageListener(reader, nullptr);
	}

	// Stop and close capture session.
	// Must wait for session to fully close before closing device.
	if (session != nullptr) {
		ACameraCaptureSession_stopRepeating(session);

		// If an error occurred, the session may have already been closed by
		// Android. In that case, ACameraCaptureSession_close() may not trigger
		// onSessionClosed, so we skip waiting to avoid a deadlock.
		bool skip_wait = device_error_occurred.is_set();

		if (!skip_wait) {
			// Set flag before closing to indicate we're waiting for the callback.
			// This ensures we only wait for the post from THIS close operation.
			session_close_pending.set();
		}

		ACameraCaptureSession_close(session);

		if (!skip_wait) {
			// Wait for onSessionClosed callback to ensure session is fully closed
			// before proceeding to close the device.
			session_closed_semaphore.wait();
			session_close_pending.clear();
		}

		session = nullptr;
	}

	// Now safe to acquire lock and clean up resources.
	// No new callbacks will be triggered after this point.
	MutexLock lock(callback_mutex);

	if (device != nullptr) {
		ACameraDevice_close(device);
		device = nullptr;
	}

	if (reader != nullptr) {
		AImageReader_delete(reader);
		reader = nullptr;
	}

	if (request != nullptr) {
		ACaptureRequest_free(request);
		request = nullptr;
	}

	if (camera_output_target != nullptr) {
		ACameraOutputTarget_free(camera_output_target);
		camera_output_target = nullptr;
	}

	if (session_output_container != nullptr) {
		ACaptureSessionOutputContainer_free(session_output_container);
		session_output_container = nullptr;
	}

	if (session_output != nullptr) {
		ACaptureSessionOutput_free(session_output);
		session_output = nullptr;
	}
}

void CameraFeed::PlatformData::onError(void *context, ACameraDevice *p_device, int error) {
	CameraFeed::PlatformData *feed = static_cast<CameraFeed::PlatformData *>(context);
	print_error(vformat("Camera %s error: %d", feed->camera_id, error));
	// Mark that an error occurred. This signals to owner->deactivate_feed() that
	// the session may have been closed by Android, so we shouldn't wait
	// for onSessionClosed.
	feed->device_error_occurred.set();
	onDisconnected(context, p_device);
}

void CameraFeed::PlatformData::onDisconnected(void *context, ACameraDevice *p_device) {
	CameraFeed::PlatformData *feed = static_cast<CameraFeed::PlatformData *>(context);
	// Defer to main thread to avoid reentrancy issues when called from
	// ACameraDevice_close() during owner->deactivate_feed().
	feed->call_deferred("set_active", false);
}

bool CameraFeed::PlatformData::calculate_rotation(const CameraRotationParams &p_params, int *r_rotation) {
	if (p_params.first < 0 || p_params.first > 270 || p_params.first % 90 != 0) {
		return false;
	}

	int rotation_angle = p_params.first - p_params.second;
	if (r_rotation) {
		*r_rotation = normalize_angle(rotation_angle);
	}
	return true;
}

int CameraFeed::PlatformData::normalize_angle(int p_angle) {
	while (p_angle < 0) {
		p_angle += 360;
	}
	return p_angle % 360;
}

int CameraFeed::PlatformData::get_display_rotation() {
	return DisplayServer::is_initialized() ? DisplayServer::get_driver()->get_display_rotation() : 0;
}

int CameraFeed::PlatformData::get_app_orientation() {
	if (!DisplayServer::is_initialized()) {
		return 0;
	}
	int orientation = (int)DisplayServer::screen_get_orientation();
	switch (orientation) {
		case 0: // SCREEN_LANDSCAPE
			return 90;
		case 1: // SCREEN_PORTRAIT
			return 0;
		case 2: // SCREEN_REVERSE_LANDSCAPE
			return 270;
		case 3: // SCREEN_REVERSE_PORTRAIT
			return 180;
		case 4: // SCREEN_SENSOR_LANDSCAPE
		case 5: // SCREEN_SENSOR_PORTRAIT
		case 6: // SCREEN_SENSOR
		default:
			return get_display_rotation();
	}
}

void CameraFeed::init_android(void *p_manager, void *p_metadata, const char *p_id, FeedPosition p_position, int32_t p_orientation) {
	name = p_id;
	position = p_position;
	impl = memnew(PlatformData);
	impl->owner = this;
	impl->manager = static_cast<ACameraManager *>(p_manager);
	impl->metadata = static_cast<ACameraMetadata *>(p_metadata);
	impl->camera_id = p_id;
	impl->orientation = p_orientation;
	impl->_set_rotation();
	impl->_add_formats();
	impl->device_callbacks.context = impl;
	impl->device_callbacks.onDisconnected = PlatformData::onDisconnected;
	impl->device_callbacks.onError = PlatformData::onError;
	impl->image_listener.context = impl;
	impl->image_listener.onImageAvailable = PlatformData::onImage;
	impl->session_callbacks.context = impl;
	impl->session_callbacks.onReady = PlatformData::onSessionReady;
	impl->session_callbacks.onActive = PlatformData::onSessionActive;
	impl->session_callbacks.onClosed = PlatformData::onSessionClosed;
}

void CameraFeed::handle_pause() {
	if (impl) {
		impl->handle_pause();
	}
}

void CameraFeed::handle_resume() {
	if (impl) {
		impl->handle_resume();
	}
}

void CameraFeed::handle_rotation_change() {
	if (impl) {
		impl->handle_rotation_change();
	}
}

void CameraAndroid::initialize() {}

void CameraAndroid::finalize() {
	if (!CameraServer::data) {
		return;
	}
	remove_all_feeds();
}

void CameraAndroid::update_feeds() {
	ERR_FAIL_NULL(CameraServer::data);

	ACameraIdList *cameraIds = nullptr;
	camera_status_t c_status = ACameraManager_getCameraIdList(static_cast<ACameraManager *>(CameraServer::data->camera_manager), &cameraIds);
	ERR_FAIL_COND(c_status != ACAMERA_OK);

	// Deactivate all feeds before removing to ensure proper cleanup.
	for (int i = 0; i < CameraServer::data->feeds.size(); i++) {
		Ref<CameraFeed> feed = CameraServer::data->feeds[i];
		if (feed.is_valid() && feed->is_active()) {
			feed->deactivate_feed();
		}
	}

	// remove existing devices
	for (int i = CameraServer::data->feeds.size() - 1; i >= 0; i--) {
		CameraServer::remove_feed(CameraServer::data->feeds[i]);
	}

	for (int c = 0; c < cameraIds->numCameras; ++c) {
		const char *id = cameraIds->cameraIds[c];
		ACameraMetadata *metadata = nullptr;
		ACameraManager_getCameraCharacteristics(static_cast<ACameraManager *>(CameraServer::data->camera_manager), id, &metadata);
		if (!metadata) {
			continue;
		}

		// Get sensor orientation
		ACameraMetadata_const_entry orientation;
		c_status = ACameraMetadata_getConstEntry(metadata, ACAMERA_SENSOR_ORIENTATION, &orientation);
		int32_t cameraOrientation;
		if (c_status == ACAMERA_OK) {
			cameraOrientation = orientation.data.i32[0];
		} else {
			cameraOrientation = 0;
			print_error(vformat("Unable to get sensor orientation: %s", id));
		}

		// Get position
		ACameraMetadata_const_entry lensInfo;
		CameraFeed::FeedPosition position = CameraFeed::FEED_UNSPECIFIED;
		camera_status_t status;
		status = ACameraMetadata_getConstEntry(metadata, ACAMERA_LENS_FACING, &lensInfo);
		if (status != ACAMERA_OK) {
			ACameraMetadata_free(metadata);
			continue;
		}
		uint8_t lens_facing = static_cast<acamera_metadata_enum_android_lens_facing_t>(lensInfo.data.u8[0]);
		if (lens_facing == ACAMERA_LENS_FACING_FRONT) {
			position = CameraFeed::FEED_FRONT;
		} else if (lens_facing == ACAMERA_LENS_FACING_BACK) {
			position = CameraFeed::FEED_BACK;
		} else {
			ACameraMetadata_free(metadata);
			continue;
		}

		Ref<CameraFeed> feed;
		feed.instantiate();
		feed->init_android(static_cast<ACameraManager *>(CameraServer::data->camera_manager), metadata, id, position, cameraOrientation);
		CameraServer::add_feed(feed);
	}

	ACameraManager_deleteCameraIdList(cameraIds);
}

void CameraAndroid::remove_all_feeds() {
	ERR_FAIL_NULL(CameraServer::data);

	// Deactivate all feeds before removing to ensure proper cleanup.
	// This prevents "Device is closed but session is not notified" warnings
	// that can occur if feeds are destroyed while still active.
	for (int i = 0; i < CameraServer::data->feeds.size(); i++) {
		Ref<CameraFeed> feed = CameraServer::data->feeds[i];
		if (feed.is_valid() && feed->is_active()) {
			feed->deactivate_feed();
		}
	}

	// remove existing devices
	for (int i = CameraServer::data->feeds.size() - 1; i >= 0; i--) {
		CameraServer::remove_feed(CameraServer::data->feeds[i]);
	}

	if (static_cast<ACameraManager *>(CameraServer::data->camera_manager) != nullptr) {
		ACameraManager_delete(static_cast<ACameraManager *>(CameraServer::data->camera_manager));
		CameraServer::static_cast<ACameraManager *>(CameraServer::data->camera_manager) = nullptr;
	}
}

void CameraAndroid::set_monitoring_feeds(bool p_monitoring_feeds) {
	if (p_monitoring_feeds == CameraServer::is_monitoring_feeds()) {
		return;
	}

	CameraServer::set_monitoring_feeds_state(p_monitoring_feeds);
	if (p_monitoring_feeds) {
		if (static_cast<ACameraManager *>(CameraServer::data->camera_manager) == nullptr) {
			CameraServer::static_cast<ACameraManager *>(CameraServer::data->camera_manager) = ACameraManager_create();
		}

		// Update feeds
		update_feeds();
	} else {
		remove_all_feeds();
	}
}

void CameraAndroid::handle_application_pause() {
	ERR_FAIL_NULL(CameraServer::data);
	for (int i = 0; i < CameraServer::data->feeds.size(); i++) {
		Ref<CameraFeed> feed = CameraServer::data->feeds[i];
		if (feed.is_valid()) {
			feed->handle_pause();
		}
	}
}

void CameraAndroid::handle_application_resume() {
	ERR_FAIL_NULL(CameraServer::data);
	for (int i = 0; i < CameraServer::data->feeds.size(); i++) {
		Ref<CameraFeed> feed = CameraServer::data->feeds[i];
		if (feed.is_valid()) {
			feed->handle_resume();
		}
	}
}

void CameraAndroid::handle_display_rotation_change(int) {
	ERR_FAIL_NULL(CameraServer::data);
	for (int i = 0; i < CameraServer::data->feeds.size(); i++) {
		Ref<CameraFeed> feed = CameraServer::data->feeds[i];
		if (feed.is_valid()) {
			feed->handle_rotation_change();
		}
	}
}
#endif // defined(ANDROID_ENABLED)
#endif // defined(MODULE_CAMERA_ENABLED)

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

CameraFeed::~CameraFeed()
{
	if (backend_hooks.destroy) {
		if (is_active()) {
			deactivate_feed();
		}
		backend_hooks.destroy(this);
	}
#if defined(MODULE_CAMERA_ENABLED) && (defined(LINUXBSD_ENABLED) || defined(ANDROID_ENABLED))
	if (impl) {
		if (is_active()) {
			deactivate_feed();
		}
		memdelete(impl);
		impl = nullptr;
	}
#endif
	// Free our textures
	ERR_FAIL_NULL(Renderer::data);
	Renderer::free_rid(texture[CameraServer::FEED_Y_IMAGE]);
	Renderer::free_rid(texture[CameraServer::FEED_CBCR_IMAGE]);
}

String CameraFeed::get_device_name() const
{
#if defined(MODULE_CAMERA_ENABLED) && defined(LINUXBSD_ENABLED)
	if (impl) {
		return impl->device_name;
	}
#endif
	return name;
}

bool CameraFeed::activate_feed()
{
	if (backend_hooks.activate) {
		return backend_hooks.activate(this);
	}
#if defined(MODULE_CAMERA_ENABLED) && (defined(LINUXBSD_ENABLED) || defined(ANDROID_ENABLED))
	if (impl) {
		return impl->activate();
	}
#endif
	return false;
}

void CameraFeed::deactivate_feed()
{
	if (backend_hooks.deactivate) {
		backend_hooks.deactivate(this);
		return;
	}
#if defined(MODULE_CAMERA_ENABLED) && (defined(LINUXBSD_ENABLED) || defined(ANDROID_ENABLED))
	if (impl) {
		impl->deactivate();
	}
#endif
}


#ifdef ACCESSKIT_ENABLED

#include <accesskit.h>

/* AccessKit accessibility server state. */
struct AccessibilityServer::AccessibilityKitState
{
	static AccessibilityKitState* create_func(Error& r_error);
	static void destroy_func(AccessibilityKitState* p_state);

	/* AccessKit accessibility tree node record owned by rid_owner. */
	struct AccessibilityElement
	{
		DisplayServerEnums::WindowID window_id = DisplayServerEnums::INVALID_WINDOW_ID;
		RID parent;
		LocalVector<RID> children;
		Vector3i run;
		String name;
		String extra_info;
		int64_t meta = 0;
		accesskit_role role = ACCESSKIT_ROLE_UNKNOWN;
		accesskit_node* node = nullptr;
	};

	mutable RID_PtrOwner<AccessibilityElement> rid_owner{65536, 1048576};

#ifdef WINDOWS_ENABLED
	using WindowAdapterPtr = accesskit_windows_subclassing_adapter*;
#elif defined(MACOS_ENABLED)
	using WindowAdapterPtr = accesskit_macos_subclassing_adapter*;
#elif defined(LINUXBSD_ENABLED)
	using WindowAdapterPtr = accesskit_unix_adapter*;
#else
	using WindowAdapterPtr = void*;
#endif
	/* Per-window AccessKit platform adapter, root element RID, focus/activation flags, and dirty element set. */
	struct WindowData
	{
		WindowAdapterPtr adapter = nullptr;
		RID root_id;
		bool focused = false;
		HashSet<RID> dirty_set;
		bool activated = false;
	};

	RID focus;
	HashMap<DisplayServerEnums::WindowID, WindowData> windows;
	HashMap<AccessibilityServerEnums::AccessibilityRole, accesskit_role> role_map;
	HashMap<AccessibilityServerEnums::AccessibilityAction, accesskit_action> action_map;
	bool in_accessibility_update = false;

	_FORCE_INLINE_ accesskit_role _accessibility_role(
		AccessibilityServerEnums::AccessibilityRole p_role) const;
	_FORCE_INLINE_ accesskit_action _accessibility_action(
		AccessibilityServerEnums::AccessibilityAction p_action) const;

	void _free_recursive(WindowData* p_wd, const RID& p_id);
	_FORCE_INLINE_ void _ensure_node(const RID& p_id, AccessibilityElement* p_ae);

	static void _accessibility_action_callback(
		struct accesskit_action_request* p_request, void* p_user_data);
	static accesskit_tree_update* _accessibility_initial_tree_update_callback(void* p_user_data);
	static void _accessibility_deactivation_callback(void* p_user_data);
	static accesskit_tree_update* _accessibility_build_tree_update(void* p_user_data);

	bool is_supported() const { return true; }

	bool window_create(DisplayServerEnums::WindowID p_window_id, void* p_handle);
	void window_destroy(DisplayServerEnums::WindowID p_window_id);

	RID create_element(DisplayServerEnums::WindowID p_window_id,
		AccessibilityServerEnums::AccessibilityRole p_role);
	RID create_sub_element(const RID& p_parent_rid,
		AccessibilityServerEnums::AccessibilityRole p_role, int p_insert_pos = -1);
	RID create_sub_text_edit_elements(const RID& p_parent_rid, const RID& p_shaped_text,
		float p_min_height, int p_insert_pos = -1, bool p_is_last_line = false);
	bool has_element(const RID& p_id) const;
	void free_element(const RID& p_id);

	void update_set_focus(const RID& p_id);
	RID get_window_root(DisplayServerEnums::WindowID p_window_id) const;

	void set_window_rect(DisplayServerEnums::WindowID p_window_id, const Rect2& p_rect_out,
		const Rect2& p_rect_in);
	void set_window_focused(DisplayServerEnums::WindowID p_window_id, bool p_focused);
	void window_activation_completed(DisplayServerEnums::WindowID p_window_id);
	void window_deactivation_completed(DisplayServerEnums::WindowID p_window_id);

	void update_set_role(
		const RID& p_id, AccessibilityServerEnums::AccessibilityRole p_role);
	void update_set_name(const RID& p_id, const String& p_name);
	void update_set_braille_label(const RID& p_id, const String& p_name);
	void update_set_braille_role_description(const RID& p_id, const String& p_description);
	void update_set_extra_info(const RID& p_id, const String& p_name_extra_info);
	void update_set_description(const RID& p_id, const String& p_description);
	void update_set_value(const RID& p_id, const String& p_value);
	void update_set_tooltip(const RID& p_id, const String& p_tooltip);
	void update_set_bounds(const RID& p_id, const Rect2& p_rect);
	void update_set_transform(const RID& p_id, const Transform2D& p_transform);
	void update_add_child(const RID& p_id, const RID& p_child_id);
	void update_add_related_controls(const RID& p_id, const RID& p_related_id);
	void update_add_related_details(const RID& p_id, const RID& p_related_id);
	void update_add_related_described_by(const RID& p_id, const RID& p_related_id);
	void update_add_related_flow_to(const RID& p_id, const RID& p_related_id);
	void update_add_related_labeled_by(const RID& p_id, const RID& p_related_id);
	void update_add_related_radio_group(const RID& p_id, const RID& p_related_id);
	void update_set_active_descendant(const RID& p_id, const RID& p_other_id);
	void update_set_next_on_line(const RID& p_id, const RID& p_other_id);
	void update_set_previous_on_line(const RID& p_id, const RID& p_other_id);
	void update_set_member_of(const RID& p_id, const RID& p_group_id);
	void update_set_in_page_link_target(const RID& p_id, const RID& p_other_id);
	void update_set_error_message(const RID& p_id, const RID& p_other_id);
	void update_set_live(
		const RID& p_id, AccessibilityServerEnums::AccessibilityLiveMode p_live);
	void update_add_custom_action(
		const RID& p_id, int p_action_id, const String& p_action_description);
	void update_set_table_row_count(const RID& p_id, int p_count);
	void update_set_table_column_count(const RID& p_id, int p_count);
	void update_set_table_row_index(const RID& p_id, int p_index);
	void update_set_table_column_index(const RID& p_id, int p_index);
	void update_set_table_cell_position(
		const RID& p_id, int p_row_index, int p_column_index);
	void update_set_table_cell_span(const RID& p_id, int p_row_span, int p_column_span);
	void update_set_list_item_count(const RID& p_id, int p_size);
	void update_set_list_item_index(const RID& p_id, int p_index);
	void update_set_list_item_level(const RID& p_id, int p_level);
	void update_set_list_item_selected(const RID& p_id, bool p_selected);
	void update_set_list_item_expanded(const RID& p_id, bool p_expanded);
	void update_set_popup_type(
		const RID& p_id, AccessibilityServerEnums::AccessibilityPopupType p_popup);
	void update_set_checked(const RID& p_id, bool p_checekd);
	void update_set_num_value(const RID& p_id, double p_position);
	void update_set_num_range(const RID& p_id, double p_min, double p_max);
	void update_set_num_step(const RID& p_id, double p_step);
	void update_set_num_jump(const RID& p_id, double p_jump);
	void update_set_scroll_x(const RID& p_id, double p_position);
	void update_set_scroll_x_range(const RID& p_id, double p_min, double p_max);
	void update_set_scroll_y(const RID& p_id, double p_position);
	void update_set_scroll_y_range(const RID& p_id, double p_min, double p_max);
	void update_set_text_decorations(const RID& p_id, bool p_underline, bool p_strikethrough,
		bool p_overline, const Color& p_color);
	void update_set_text_align(const RID& p_id, HorizontalAlignment p_align);
	void update_set_text_selection(const RID& p_id, const RID& p_text_start_id, int p_start_char,
		const RID& p_text_end_id, int p_end_char);
	void update_set_flag(const RID& p_id, AccessibilityServerEnums::AccessibilityFlags p_flag,
		bool p_value);
	void update_set_classname(const RID& p_id, const String& p_classname);
	void update_set_placeholder(const RID& p_id, const String& p_placeholder);
	void update_set_language(const RID& p_id, const String& p_language);
	void update_set_text_orientation(const RID& p_id, bool p_vertical);
	void update_set_list_orientation(const RID& p_id, bool p_vertical);
	void update_set_shortcut(const RID& p_id, const String& p_shortcut);
	void update_set_url(const RID& p_id, const String& p_url);
	void update_set_role_description(const RID& p_id, const String& p_description);
	void update_set_state_description(const RID& p_id, const String& p_description);
	void update_set_color_value(const RID& p_id, const Color& p_color);
	void update_set_background_color(const RID& p_id, const Color& p_color);
	void update_set_foreground_color(const RID& p_id, const Color& p_color);

	static void register_create_func();

	AccessibilityKitState();
	~AccessibilityKitState();
};

#endif // ACCESSKIT_ENABLED


// ---------------------------------------------------------------------------
// AccessKit Accessibility Driver (AccessibilityServer)
// ---------------------------------------------------------------------------

#ifdef ACCESSKIT_ENABLED


_FORCE_INLINE_ accesskit_role AccessibilityServer::AccessibilityKitState::_accessibility_role(
	AccessibilityServerEnums::AccessibilityRole p_role) const
{
	if (role_map.has(p_role)) {
		return role_map[p_role];
	}
	return ACCESSKIT_ROLE_UNKNOWN;
}

_FORCE_INLINE_ accesskit_action AccessibilityServer::AccessibilityKitState::_accessibility_action(
	AccessibilityServerEnums::AccessibilityAction p_action) const
{
	if (action_map.has(p_action)) {
		return action_map[p_action];
	}
	return ACCESSKIT_ACTION_CLICK;
}

bool AccessibilityServer::AccessibilityKitState::window_create(
	DisplayServerEnums::WindowID p_window_id, void* p_handle)
{
	ERR_FAIL_COND_V(windows.has(p_window_id), false);

	WindowData& wd = windows[p_window_id];

	AccessibilityElement* ae = memnew(AccessibilityElement);
	ae->role = ACCESSKIT_ROLE_WINDOW;
	ae->window_id = p_window_id;
	wd.root_id = rid_owner.make_rid(ae);

#ifdef WINDOWS_ENABLED
	wd.adapter = accesskit_windows_subclassing_adapter_new(static_cast<HWND>(p_handle),
		&_accessibility_initial_tree_update_callback, (void*)(size_t)p_window_id,
		&_accessibility_action_callback, (void*)(size_t)p_window_id);
#endif
#ifdef MACOS_ENABLED
	wd.adapter = accesskit_macos_subclassing_adapter_for_window(p_handle,
		&_accessibility_initial_tree_update_callback, (void*)(size_t)p_window_id,
		&_accessibility_action_callback, (void*)(size_t)p_window_id);
#endif
#ifdef LINUXBSD_ENABLED
	wd.adapter = accesskit_unix_adapter_new(&_accessibility_initial_tree_update_callback,
		(void*)(size_t)p_window_id, &_accessibility_action_callback, (void*)(size_t)p_window_id,
		&_accessibility_deactivation_callback, (void*)(size_t)p_window_id);
#endif
	print_verbose(vformat("Accessibility: window %d adapter created.", p_window_id));

	if (wd.adapter == nullptr) {
		memdelete(ae);
		rid_owner.free(wd.root_id);
		windows.erase(p_window_id);

		return false;
	}
	else {
		return true;
	}
}

void AccessibilityServer::AccessibilityKitState::window_destroy(DisplayServerEnums::WindowID p_window_id)
{
	WindowData* wd = windows.getptr(p_window_id);
	if (!wd) {
		return;
	}

	print_verbose(vformat("Accessibility: window %d adapter destroyed.", p_window_id));

#ifdef WINDOWS_ENABLED
	accesskit_windows_subclassing_adapter_free(wd->adapter);
#endif
#ifdef MACOS_ENABLED
	accesskit_macos_subclassing_adapter_free(wd->adapter);
#endif
#ifdef LINUXBSD_ENABLED
	accesskit_unix_adapter_free(wd->adapter);
#endif
	free_element(wd->root_id);

	windows.erase(p_window_id);
}

void AccessibilityServer::AccessibilityKitState::_accessibility_deactivation_callback(void* p_user_data)
{
	AccessibilityServer::AccessibilityKitState* self =
		AccessibilityServer::get_kit_state();
	ERR_FAIL_NULL(self);

	DisplayServerEnums::WindowID window_id = (DisplayServerEnums::WindowID)(size_t)p_user_data;
	WindowData* wd = self->windows.getptr(window_id);
	ERR_FAIL_NULL(wd);

	print_verbose(vformat("Accessibility: window %d adapter deactivated.", window_id));

	if (self->focus.is_valid()) {
		AccessibilityElement* ae = self->rid_owner.get_or_null(self->focus);
		if (ae && ae->window_id == window_id) {
			self->focus = RID();
		}
	}

	wd->activated = false;
	wd->dirty_set.clear();
}

void AccessibilityServer::AccessibilityKitState::_accessibility_action_callback(
	struct accesskit_action_request* p_request, void* p_user_data)
{
	AccessibilityServer::AccessibilityKitState* self =
		AccessibilityServer::get_kit_state();
	ERR_FAIL_NULL(self);

	DisplayServerEnums::WindowID window_id = (DisplayServerEnums::WindowID)(size_t)p_user_data;
	ERR_FAIL_COND(!self->windows.has(window_id));

	RID rid = RID::from_uint64(p_request->target_node);
	AccessibilityElement* ae = self->rid_owner.get_or_null(rid);
	ERR_FAIL_NULL(ae);
}

accesskit_tree_update* AccessibilityServer::AccessibilityKitState::_accessibility_initial_tree_update_callback(
	void* p_user_data)
{
	AccessibilityServer::AccessibilityKitState* self =
		AccessibilityServer::get_kit_state();
	ERR_FAIL_NULL_V(self, nullptr);

	DisplayServerEnums::WindowID window_id = (DisplayServerEnums::WindowID)(size_t)p_user_data;
	WindowData* wd = self->windows.getptr(window_id);
	ERR_FAIL_NULL_V(wd, nullptr);

	accesskit_node* win_node = accesskit_node_new(ACCESSKIT_ROLE_WINDOW);
	accesskit_node_set_label(win_node, "Godot Engine");
	accesskit_node_set_busy(win_node);

	accesskit_node_id win_id = (accesskit_node_id)wd->root_id.get_id();

	accesskit_tree_update* tree_update = accesskit_tree_update_with_capacity_and_focus(1, win_id);

	accesskit_tree_update_set_tree(tree_update, accesskit_tree_new(win_id));
	accesskit_tree_update_push_node(tree_update, win_id, win_node);

	print_verbose(vformat("Accessibility: window %d adapter activated.", window_id));

	wd->activated = true;

	return tree_update;
}

void AccessibilityServer::AccessibilityKitState::window_activation_completed(
	DisplayServerEnums::WindowID p_window_id)
{
	WindowData* wd = windows.getptr(p_window_id);
	if (!wd) {
		return;
	}

	print_verbose(
		vformat("Accessibility: window %d adapter initial update completed.", p_window_id));

	wd->focused = true;
}

void AccessibilityServer::AccessibilityKitState::window_deactivation_completed(
	DisplayServerEnums::WindowID p_window_id)
{
	WindowData* wd = windows.getptr(p_window_id);
	if (!wd) {
		return;
	}

	print_verbose(vformat("Accessibility: window %d adapter deactivation completed.", p_window_id));

#ifdef DEV_ENABLED
	LocalVector<RID> to_delete;
	for (const RID& rid : rid_owner.get_owned_list()) {
		AccessibilityElement* ae = rid_owner.get_or_null(rid);
		if (rid != wd->root_id && ae && ae->window_id == p_window_id) {
			ERR_PRINT(vformat("Accessibility/BUG: Accessibility element %d was not deleted on "
							  "window %d adapter deactivation.",
				rid.get_id(), p_window_id));
			to_delete.push_back(rid);
		}
	}
	for (const RID& rid : to_delete) {
		_free_recursive(wd, rid);
	}
#endif
	wd->focused = false;
}

RID AccessibilityServer::AccessibilityKitState::create_element(
	DisplayServerEnums::WindowID p_window_id, AccessibilityServerEnums::AccessibilityRole p_role)
{
	AccessibilityElement* ae = memnew(AccessibilityElement);
	ae->role = _accessibility_role(p_role);
	ae->window_id = p_window_id;
	RID rid = rid_owner.make_rid(ae);

	return rid;
}

RID AccessibilityServer::AccessibilityKitState::create_sub_element(
	const RID& p_parent_rid, AccessibilityServerEnums::AccessibilityRole p_role, int p_insert_pos)
{
	AccessibilityElement* parent_ae = rid_owner.get_or_null(p_parent_rid);
	ERR_FAIL_NULL_V(parent_ae, RID());

	WindowData* wd = windows.getptr(parent_ae->window_id);
	ERR_FAIL_NULL_V(wd, RID());

	AccessibilityElement* ae = memnew(AccessibilityElement);
	ae->role = _accessibility_role(p_role);
	ae->window_id = parent_ae->window_id;
	ae->parent = p_parent_rid;
	ae->node = accesskit_node_new(ae->role);
	RID rid = rid_owner.make_rid(ae);
	if (p_insert_pos == -1) {
		parent_ae->children.push_back(rid);
	}
	else {
		parent_ae->children.insert(p_insert_pos, rid);
	}
	wd->dirty_set.insert(rid);

	return rid;
}

RID AccessibilityServer::AccessibilityKitState::create_sub_text_edit_elements(const RID& p_parent_rid,
	const RID& p_shaped_text, float p_min_height, int p_insert_pos, bool p_is_last_line)
{
	AccessibilityElement* parent_ae = rid_owner.get_or_null(p_parent_rid);
	ERR_FAIL_NULL_V(parent_ae, RID());

	WindowData* wd = windows.getptr(parent_ae->window_id);
	ERR_FAIL_NULL_V(wd, RID());

	AccessibilityElement* root_ae = memnew(AccessibilityElement);
	root_ae->role = ACCESSKIT_ROLE_GENERIC_CONTAINER;
	root_ae->window_id = parent_ae->window_id;
	root_ae->parent = p_parent_rid;
	root_ae->node = accesskit_node_new(root_ae->role);
	RID root_rid = rid_owner.make_rid(root_ae);
	if (p_insert_pos == -1) {
		parent_ae->children.push_back(root_rid);
	}
	else {
		parent_ae->children.insert(p_insert_pos, root_rid);
	}
	wd->dirty_set.insert(root_rid);

	float text_width = 0;
	float text_height = p_min_height;
	Vector<int32_t> words;
	int64_t run_count = 0; // Note: runs in visual order.
	const Glyph* gl = nullptr;
	float run_off_x = 0.0;
	Vector2i full_range;

	if (p_shaped_text.is_valid()) {
		text_width = TS->shaped_text_get_size(p_shaped_text).x;
		text_height = MAX(text_height, TS->shaped_text_get_size(p_shaped_text).y);
		words = TS->shaped_text_get_word_breaks(p_shaped_text);
		run_count = TS->shaped_get_run_count(p_shaped_text);
		gl = TS->shaped_text_get_glyphs(p_shaped_text);
		full_range = TS->shaped_text_get_range(p_shaped_text);
	}

	accesskit_rect root_rect;
	root_rect.x0 = 0;
	root_rect.y0 = 0;
	root_rect.x1 = text_width;
	root_rect.y1 = MAX(p_min_height, text_height);
	accesskit_node_set_bounds(root_ae->node, root_rect);

	// Create text element for each run.
	Vector<AccessibilityElement*> text_elements;
	for (int64_t i = 0; i < run_count; i++) {
		const Vector2i range = TS->shaped_get_run_range(p_shaped_text, i);
		const Vector2i gl_range = TS->shaped_get_run_glyph_range(p_shaped_text, i);
		String run_t = TS->shaped_get_run_text(p_shaped_text, i);
		TextServer::Direction dir = TS->shaped_get_run_direction(p_shaped_text, i);

		if (run_t.is_empty()) {
			continue;
		}

		// Split long runs in to < 254 char subruns due to AccessKit limitation.
		Vector<Vector2i> subrun_ranges;
		Vector<Vector<uint8_t>> subrun_word_starts;
		{
			Vector2i cur_range = range;
			bool slice = false;
			do {
				// Word starts.
				Vector<uint8_t> word_starts;
				word_starts.push_back(0);

				slice = false;
				for (int j = 0; j < words.size(); j += 2) {
					if (words[j] <= cur_range.x) {
						continue;
					}
					if (words[j] >= cur_range.y) {
						break;
					}
					int32_t wstart = words[j] - cur_range.x;
					int32_t wend = words[j + 1] - cur_range.x;
					if (wend >= 254) {
						cur_range.y = words[j];
						slice = true;
						break;
					}
					word_starts.push_back(wstart);
				}
				subrun_ranges.push_back(cur_range);
				subrun_word_starts.push_back(word_starts);

				if (slice) {
					cur_range.x = cur_range.y;
					cur_range.y = range.y;
				}
			} while (slice);
		}

		// Process subruns.
		int start, end, delta;
		if (dir == TextServer::DIRECTION_LTR) {
			start = 0;
			end = subrun_ranges.size();
			delta = +1;
		}
		else {
			start = subrun_ranges.size() - 1;
			end = -1;
			delta = -1;
		}
		for (int rr = start; rr != end; rr += delta) {
			// Word starts.
			const Vector<uint8_t>& word_starts = subrun_word_starts[rr];
			const Vector2i& cur_range = subrun_ranges[rr];

			AccessibilityElement* ae = memnew(AccessibilityElement);
			ae->role = ACCESSKIT_ROLE_TEXT_RUN;
			ae->window_id = parent_ae->window_id;
			ae->parent = root_rid;
			ae->run = Vector3i(cur_range.x, cur_range.y, i);
			ae->node = accesskit_node_new(ae->role);

			text_elements.push_back(ae);

			String sub_t = run_t.substr(cur_range.x - range.x, cur_range.y - cur_range.x);
			if (sub_t.is_empty()) {
				continue;
			}

			// UTF-8 text and char lengths.
			Vector<uint8_t> char_lengths;
			CharString text = sub_t.utf8(&char_lengths);

			accesskit_node_set_value(ae->node, text.ptr());
			accesskit_node_set_character_lengths(ae->node, char_lengths.size(), char_lengths.ptr());

			accesskit_node_set_word_starts(ae->node, word_starts.size(), word_starts.ptr());

			// Char widths and positions.
			Vector<float> char_positions;
			Vector<float> char_widths;

			char_positions.resize_initialized(sub_t.length());
			float* positions_ptr = char_positions.ptrw();

			char_widths.resize_initialized(sub_t.length());
			float* widths_ptr = char_widths.ptrw();

			float size_x = 0.0;
			for (int j = gl_range.x; j <= gl_range.y; j += gl[j].count) {
				if (gl[j].start >= ae->run.y || gl[j].start < ae->run.x) {
					continue;
				}

				float advance = 0.0; // Graphame advance.
				for (int k = 0; k < gl[j].count; k++) {
					advance += gl[j + k].advance;
				}
				int chars = gl[j].end - gl[j].start;
				float adv_per_char = advance / (float)chars;

				for (int k = 0; k < chars; k++) {
					int index = gl[j].start + k - ae->run.x;
					ERR_CONTINUE(index < 0 || index >= sub_t.length());
					positions_ptr[index] = size_x + adv_per_char * k;
					widths_ptr[index] = adv_per_char;
				}
				size_x += advance * gl[j].repeat;
			}
			positions_ptr[sub_t.length() - 1] = size_x;
			widths_ptr[sub_t.length() - 1] = 1.0;

			accesskit_node_set_character_positions(
				ae->node, char_positions.size(), char_positions.ptr());
			accesskit_node_set_character_widths(ae->node, char_widths.size(), char_widths.ptr());

			RID font_rid = TS->shaped_get_run_font_rid(p_shaped_text, i);
			if (font_rid != RID()) {
				CharString font_name = TS->font_get_name(font_rid).utf8();
				if (font_name.length() > 0) {
					accesskit_node_set_font_family(ae->node, font_name.ptr());
				}
				if ((TS->font_get_style(font_rid) & (TextServer::FONT_ITALIC)) != 0) {
					accesskit_node_set_italic(ae->node);
				}
				accesskit_node_set_font_weight(ae->node, TS->font_get_weight(font_rid));
			}
			accesskit_node_set_font_size(ae->node, TS->shaped_get_run_font_size(p_shaped_text, i));
			CharString language = TS->shaped_get_run_language(p_shaped_text, i).utf8();
			if (language.length() > 0) {
				accesskit_node_set_language(ae->node, language.ptr());
			}
			accesskit_node_set_text_direction(ae->node, ACCESSKIT_TEXT_DIRECTION_LEFT_TO_RIGHT);

			accesskit_rect rect;
			rect.x0 = run_off_x;
			rect.y0 = 0;
			rect.x1 = run_off_x + size_x;
			rect.y1 = text_height;
			accesskit_node_set_bounds(ae->node, rect);
			accesskit_node_add_action(ae->node, ACCESSKIT_ACTION_SCROLL_INTO_VIEW);

			run_off_x += size_x;
		}
	}
	if (!p_is_last_line || text_elements.is_empty()) {
		// Add "\n" at the end.
		AccessibilityElement* ae = memnew(AccessibilityElement);
		ae->role = ACCESSKIT_ROLE_TEXT_RUN;
		ae->window_id = parent_ae->window_id;
		ae->parent = root_rid;
		ae->run = Vector3i(full_range.y, full_range.y, run_count);
		ae->node = accesskit_node_new(ae->role);

		text_elements.push_back(ae);

		if (!p_is_last_line) {
			accesskit_node_set_value(ae->node, "\n");

			Vector<uint8_t> char_lengths;
			Vector<float> char_positions;
			Vector<float> char_widths;
			char_lengths.push_back(1);
			char_positions.push_back(0.0);
			char_widths.push_back(1.0);

			accesskit_node_set_character_lengths(ae->node, char_lengths.size(), char_lengths.ptr());
			accesskit_node_set_character_positions(
				ae->node, char_positions.size(), char_positions.ptr());
			accesskit_node_set_character_widths(ae->node, char_widths.size(), char_widths.ptr());
		}
		else {
			accesskit_node_set_value(ae->node, "");
		}
		accesskit_node_set_text_direction(ae->node, ACCESSKIT_TEXT_DIRECTION_LEFT_TO_RIGHT);

		accesskit_rect rect;
		rect.x0 = run_off_x;
		rect.y0 = 0;
		rect.x1 = run_off_x + 1;
		rect.y1 = text_height;
		accesskit_node_set_bounds(ae->node, rect);
	}

	// Sort runs in logical order.
	auto run_cmp = [](const AccessibilityElement* l, const AccessibilityElement* r) { return l->run.x < r->run.x; };
	text_elements.sort_custom<decltype(run_cmp)>(run_cmp);
	for (int i = 0; i < text_elements.size(); i++) {
		RID rid = rid_owner.make_rid(text_elements[i]);
		root_ae->children.push_back(rid);
		wd->dirty_set.insert(rid);

		// Link adjacent TextRuns on the same line.
		if (i > 0) {
			RID prev_rid = root_ae->children[i - 1];
			AccessibilityElement* prev_ae = rid_owner.get_or_null(prev_rid);
			accesskit_node_set_previous_on_line(
				text_elements[i]->node, (accesskit_node_id)prev_rid.get_id());
			accesskit_node_set_next_on_line(prev_ae->node, (accesskit_node_id)rid.get_id());
		}
	}

	return root_rid;
}

bool AccessibilityServer::AccessibilityKitState::has_element(const RID& p_id) const
{
	return rid_owner.owns(p_id);
}

void AccessibilityServer::AccessibilityKitState::_free_recursive(WindowData* p_wd, const RID& p_id)
{
	if (p_wd && p_wd->dirty_set.has(p_id)) {
		p_wd->dirty_set.erase(p_id);
	}
	AccessibilityElement* ae = rid_owner.get_or_null(p_id);
	for (const RID& rid : ae->children) {
		_free_recursive(p_wd, rid);
	}
	if (ae->node) {
		accesskit_node_free(ae->node);
	}
	memdelete(ae);
	rid_owner.free(p_id);
}

void AccessibilityServer::AccessibilityKitState::free_element(const RID& p_id)
{
	ERR_FAIL_COND_MSG(in_accessibility_update,
		"Element can't be removed inside NOTIFICATION_ACCESSIBILITY_UPDATE notification.");

	AccessibilityElement* ae = rid_owner.get_or_null(p_id);
	if (ae) {
		WindowData* wd = windows.getptr(ae->window_id);
		AccessibilityElement* parent_ae = rid_owner.get_or_null(ae->parent);
		if (parent_ae) {
			parent_ae->children.erase(p_id);
		}
		_free_recursive(wd, p_id);
	}
}

void AccessibilityServer::AccessibilityKitState::update_set_focus(const RID& p_id)
{
	ERR_FAIL_COND_MSG(!in_accessibility_update, "Accessibility updates are only allowed inside the "
												"NOTIFICATION_ACCESSIBILITY_UPDATE notification.");

	if (p_id.is_valid() && rid_owner.owns(p_id)) {
		focus = p_id;
	}
	else {
		focus = RID();
	}
}

RID AccessibilityServer::AccessibilityKitState::get_window_root(DisplayServerEnums::WindowID p_window_id) const
{
	const WindowData* wd = windows.getptr(p_window_id);
	ERR_FAIL_NULL_V(wd, RID());

	return wd->root_id;
}

accesskit_tree_update* AccessibilityServer::AccessibilityKitState::_accessibility_build_tree_update(
	void* p_user_data)
{
	AccessibilityServer::AccessibilityKitState* self =
		AccessibilityServer::get_kit_state();
	ERR_FAIL_NULL_V(self, nullptr);

	DisplayServerEnums::WindowID window_id = (DisplayServerEnums::WindowID)(size_t)p_user_data;

	ERR_FAIL_COND_V(!self->windows.has(window_id), nullptr);
	WindowData& wd = self->windows[window_id];

	self->in_accessibility_update = false;

	AccessibilityElement* focus_ae = self->rid_owner.get_or_null(self->focus);
	uint32_t update_size = wd.dirty_set.size();

	accesskit_node_id ac_focus = (accesskit_node_id)wd.root_id.get_id();
	if (focus_ae && focus_ae->window_id == window_id) {
		ac_focus = (accesskit_node_id)self->focus.get_id();
	}
	accesskit_tree_update* tree_update =
		(update_size > 0) ? accesskit_tree_update_with_capacity_and_focus(update_size, ac_focus)
						  : accesskit_tree_update_with_focus(ac_focus);
	for (const RID& rid : wd.dirty_set) {
		AccessibilityElement* ae = self->rid_owner.get_or_null(rid);
		if (ae && ae->node) {
			for (const RID& child_rid : ae->children) {
				accesskit_node_push_child(ae->node, (accesskit_node_id)child_rid.get_id());
			}
			accesskit_tree_update_push_node(tree_update, (accesskit_node_id)rid.get_id(), ae->node);
			ae->node = nullptr;
		}
	}
	wd.dirty_set.clear();

	return tree_update;
}

_FORCE_INLINE_ void AccessibilityServer::AccessibilityKitState::_ensure_node(
	const RID& p_id, AccessibilityElement* p_ae)
{
	if (unlikely(!p_ae->node)) {
		WindowData* wd = windows.getptr(p_ae->window_id);
		ERR_FAIL_NULL(wd);

		wd->dirty_set.insert(p_id);
		p_ae->node = accesskit_node_new(p_ae->role);

		// Re-apply stored name if any, so nodes recreated by _ensure_node
		// retain their label even if the caller doesn't re-set all properties.
		String full_name = (p_ae->name + " " + p_ae->extra_info).strip_edges();
		if (!full_name.is_empty()) {
			accesskit_node_set_label(p_ae->node, full_name.utf8().ptr());
		}
	}
}

void AccessibilityServer::AccessibilityKitState::set_window_rect(
	DisplayServerEnums::WindowID p_window_id, const Rect2& p_rect_out, const Rect2& p_rect_in)
{
#ifdef LINUXBSD_ENABLED
	const WindowData* wd = windows.getptr(p_window_id);
	ERR_FAIL_NULL(wd);

	accesskit_rect outer_bounds = {p_rect_out.position.x, p_rect_out.position.y,
		p_rect_out.position.x + p_rect_out.size.width,
		p_rect_out.position.y + p_rect_out.size.height};
	accesskit_rect inner_bounds = {p_rect_in.position.x, p_rect_in.position.y,
		p_rect_in.position.x + p_rect_in.size.width, p_rect_in.position.y + p_rect_in.size.height};
	accesskit_unix_adapter_set_root_window_bounds(wd->adapter, outer_bounds, inner_bounds);
#endif
}

void AccessibilityServer::AccessibilityKitState::set_window_focused(
	DisplayServerEnums::WindowID p_window_id, bool p_focused)
{
	const WindowData* wd = windows.getptr(p_window_id);
	ERR_FAIL_NULL(wd);

#ifdef LINUXBSD_ENABLED
	accesskit_unix_adapter_update_window_focus_state(wd->adapter, p_focused);
#endif
#ifdef MACOS_ENABLED
	accesskit_macos_queued_events* events =
		accesskit_macos_subclassing_adapter_update_view_focus_state(wd->adapter, p_focused);
	if (events != nullptr) {
		accesskit_macos_queued_events_raise(events);
	}
#endif
	// Note: On Windows, the subclassing adapter takes care of this.
}

void AccessibilityServer::AccessibilityKitState::update_set_role(
	const RID& p_id, AccessibilityServerEnums::AccessibilityRole p_role)
{
	ERR_FAIL_COND_MSG(!in_accessibility_update, "Accessibility updates are only allowed inside the "
												"NOTIFICATION_ACCESSIBILITY_UPDATE notification.");

	AccessibilityElement* ae = rid_owner.get_or_null(p_id);
	ERR_FAIL_NULL(ae);
	if (ae->role == _accessibility_role(p_role)) {
		return;
	}
	ae->role = _accessibility_role(p_role);
	_ensure_node(p_id, ae);

	accesskit_node_set_role(ae->node, ae->role);
}

void AccessibilityServer::AccessibilityKitState::update_set_name(const RID& p_id, const String& p_name)
{
	ERR_FAIL_COND_MSG(!in_accessibility_update, "Accessibility updates are only allowed inside the "
												"NOTIFICATION_ACCESSIBILITY_UPDATE notification.");

	AccessibilityElement* ae = rid_owner.get_or_null(p_id);
	ERR_FAIL_NULL(ae);
	_ensure_node(p_id, ae);

	ae->name = p_name;
	String full_name = (ae->name + " " + ae->extra_info).strip_edges();
	if (!full_name.is_empty()) {
		accesskit_node_set_label(ae->node, full_name.utf8().ptr());
	}
	else {
		accesskit_node_clear_label(ae->node);
	}
}

void AccessibilityServer::AccessibilityKitState::update_set_braille_label(const RID& p_id, const String& p_name)
{
	ERR_FAIL_COND_MSG(!in_accessibility_update, "Accessibility updates are only allowed inside the "
												"NOTIFICATION_ACCESSIBILITY_UPDATE notification.");

	AccessibilityElement* ae = rid_owner.get_or_null(p_id);
	ERR_FAIL_NULL(ae);
	_ensure_node(p_id, ae);

	if (!p_name.is_empty()) {
		accesskit_node_set_braille_label(ae->node, p_name.utf8().ptr());
	}
	else {
		accesskit_node_clear_braille_label(ae->node);
	}
}

void AccessibilityServer::AccessibilityKitState::update_set_braille_role_description(
	const RID& p_id, const String& p_description)
{
	ERR_FAIL_COND_MSG(!in_accessibility_update, "Accessibility updates are only allowed inside the "
												"NOTIFICATION_ACCESSIBILITY_UPDATE notification.");

	AccessibilityElement* ae = rid_owner.get_or_null(p_id);
	ERR_FAIL_NULL(ae);
	_ensure_node(p_id, ae);

	if (!p_description.is_empty()) {
		accesskit_node_set_braille_role_description(ae->node, p_description.utf8().ptr());
	}
	else {
		accesskit_node_clear_braille_role_description(ae->node);
	}
}

void AccessibilityServer::AccessibilityKitState::update_set_extra_info(
	const RID& p_id, const String& p_name_extra_info)
{
	ERR_FAIL_COND_MSG(!in_accessibility_update, "Accessibility updates are only allowed inside the "
												"NOTIFICATION_ACCESSIBILITY_UPDATE notification.");

	AccessibilityElement* ae = rid_owner.get_or_null(p_id);
	ERR_FAIL_NULL(ae);
	_ensure_node(p_id, ae);

	ae->extra_info = p_name_extra_info;
	String full_name = (ae->name + " " + ae->extra_info).strip_edges();
	if (!full_name.is_empty()) {
		accesskit_node_set_label(ae->node, full_name.utf8().ptr());
	}
	else {
		accesskit_node_clear_label(ae->node);
	}
}

void AccessibilityServer::AccessibilityKitState::update_set_description(
	const RID& p_id, const String& p_description)
{
	ERR_FAIL_COND_MSG(!in_accessibility_update, "Accessibility updates are only allowed inside the "
												"NOTIFICATION_ACCESSIBILITY_UPDATE notification.");

	AccessibilityElement* ae = rid_owner.get_or_null(p_id);
	ERR_FAIL_NULL(ae);
	_ensure_node(p_id, ae);

	if (!p_description.is_empty()) {
		accesskit_node_set_description(ae->node, p_description.utf8().ptr());
	}
	else {
		accesskit_node_clear_description(ae->node);
	}
}

void AccessibilityServer::AccessibilityKitState::update_set_value(const RID& p_id, const String& p_value)
{
	ERR_FAIL_COND_MSG(!in_accessibility_update, "Accessibility updates are only allowed inside the "
												"NOTIFICATION_ACCESSIBILITY_UPDATE notification.");

	AccessibilityElement* ae = rid_owner.get_or_null(p_id);
	ERR_FAIL_NULL(ae);
	_ensure_node(p_id, ae);

	if (!p_value.is_empty()) {
		Vector<uint8_t> ch_length;
		accesskit_node_set_value(ae->node, p_value.utf8(&ch_length).ptr());
		accesskit_node_set_character_lengths(ae->node, ch_length.size(), ch_length.ptr());
	}
	else {
		accesskit_node_clear_value(ae->node);
		accesskit_node_clear_character_lengths(ae->node);
	}
}

void AccessibilityServer::AccessibilityKitState::update_set_tooltip(const RID& p_id, const String& p_tooltip)
{
	ERR_FAIL_COND_MSG(!in_accessibility_update, "Accessibility updates are only allowed inside the "
												"NOTIFICATION_ACCESSIBILITY_UPDATE notification.");

	AccessibilityElement* ae = rid_owner.get_or_null(p_id);
	ERR_FAIL_NULL(ae);
	_ensure_node(p_id, ae);

	if (!p_tooltip.is_empty()) {
		accesskit_node_set_tooltip(ae->node, p_tooltip.utf8().ptr());
	}
	else {
		accesskit_node_clear_tooltip(ae->node);
	}
}

void AccessibilityServer::AccessibilityKitState::update_set_bounds(const RID& p_id, const Rect2& p_rect)
{
	ERR_FAIL_COND_MSG(!in_accessibility_update, "Accessibility updates are only allowed inside the "
												"NOTIFICATION_ACCESSIBILITY_UPDATE notification.");

	AccessibilityElement* ae = rid_owner.get_or_null(p_id);
	ERR_FAIL_NULL(ae);
	_ensure_node(p_id, ae);

	accesskit_rect rect;
	rect.x0 = p_rect.position.x;
	rect.y0 = p_rect.position.y;
	rect.x1 = p_rect.position.x + p_rect.size.x;
	rect.y1 = p_rect.position.y + p_rect.size.y;
	accesskit_node_set_bounds(ae->node, rect);
}

void AccessibilityServer::AccessibilityKitState::update_set_transform(
	const RID& p_id, const Transform2D& p_transform)
{
	ERR_FAIL_COND_MSG(!in_accessibility_update, "Accessibility updates are only allowed inside the "
												"NOTIFICATION_ACCESSIBILITY_UPDATE notification.");

	AccessibilityElement* ae = rid_owner.get_or_null(p_id);
	ERR_FAIL_NULL(ae);
	_ensure_node(p_id, ae);

	accesskit_affine transform = {p_transform.columns[0][0], p_transform.columns[0][1],
		p_transform.columns[1][0], p_transform.columns[1][1], p_transform.columns[2][0],
		p_transform.columns[2][1]};
	accesskit_node_set_transform(ae->node, transform);
}

void AccessibilityServer::AccessibilityKitState::update_add_child(const RID& p_id, const RID& p_child_id)
{
	ERR_FAIL_COND_MSG(!in_accessibility_update, "Accessibility updates are only allowed inside the "
												"NOTIFICATION_ACCESSIBILITY_UPDATE notification.");

	AccessibilityElement* ae = rid_owner.get_or_null(p_id);
	ERR_FAIL_NULL(ae);
	AccessibilityElement* other_ae = rid_owner.get_or_null(p_child_id);
	ERR_FAIL_NULL(other_ae);
	ERR_FAIL_COND(other_ae->window_id != ae->window_id);
	_ensure_node(p_id, ae);

	accesskit_node_push_child(ae->node, (accesskit_node_id)p_child_id.get_id());
}

void AccessibilityServer::AccessibilityKitState::update_add_related_controls(
	const RID& p_id, const RID& p_related_id)
{
	ERR_FAIL_COND_MSG(!in_accessibility_update, "Accessibility updates are only allowed inside the "
												"NOTIFICATION_ACCESSIBILITY_UPDATE notification.");

	AccessibilityElement* ae = rid_owner.get_or_null(p_id);
	ERR_FAIL_NULL(ae);
	AccessibilityElement* other_ae = rid_owner.get_or_null(p_related_id);
	ERR_FAIL_NULL(other_ae);
	ERR_FAIL_COND(other_ae->window_id != ae->window_id);
	_ensure_node(p_id, ae);

	accesskit_node_push_controlled(ae->node, (accesskit_node_id)p_related_id.get_id());
}

void AccessibilityServer::AccessibilityKitState::update_add_related_details(
	const RID& p_id, const RID& p_related_id)
{
	ERR_FAIL_COND_MSG(!in_accessibility_update, "Accessibility updates are only allowed inside the "
												"NOTIFICATION_ACCESSIBILITY_UPDATE notification.");

	AccessibilityElement* ae = rid_owner.get_or_null(p_id);
	ERR_FAIL_NULL(ae);
	AccessibilityElement* other_ae = rid_owner.get_or_null(p_related_id);
	ERR_FAIL_NULL(other_ae);
	ERR_FAIL_COND(other_ae->window_id != ae->window_id);
	_ensure_node(p_id, ae);

	accesskit_node_push_detail(ae->node, (accesskit_node_id)p_related_id.get_id());
}

void AccessibilityServer::AccessibilityKitState::update_add_related_described_by(
	const RID& p_id, const RID& p_related_id)
{
	ERR_FAIL_COND_MSG(!in_accessibility_update, "Accessibility updates are only allowed inside the "
												"NOTIFICATION_ACCESSIBILITY_UPDATE notification.");

	AccessibilityElement* ae = rid_owner.get_or_null(p_id);
	ERR_FAIL_NULL(ae);
	AccessibilityElement* other_ae = rid_owner.get_or_null(p_related_id);
	ERR_FAIL_NULL(other_ae);
	ERR_FAIL_COND(other_ae->window_id != ae->window_id);
	_ensure_node(p_id, ae);

	accesskit_node_push_described_by(ae->node, (accesskit_node_id)p_related_id.get_id());
}

void AccessibilityServer::AccessibilityKitState::update_add_related_flow_to(
	const RID& p_id, const RID& p_related_id)
{
	ERR_FAIL_COND_MSG(!in_accessibility_update, "Accessibility updates are only allowed inside the "
												"NOTIFICATION_ACCESSIBILITY_UPDATE notification.");

	AccessibilityElement* ae = rid_owner.get_or_null(p_id);
	ERR_FAIL_NULL(ae);
	AccessibilityElement* other_ae = rid_owner.get_or_null(p_related_id);
	ERR_FAIL_NULL(other_ae);
	ERR_FAIL_COND(other_ae->window_id != ae->window_id);
	_ensure_node(p_id, ae);

	accesskit_node_push_flow_to(ae->node, (accesskit_node_id)p_related_id.get_id());
}

void AccessibilityServer::AccessibilityKitState::update_add_related_labeled_by(
	const RID& p_id, const RID& p_related_id)
{
	ERR_FAIL_COND_MSG(!in_accessibility_update, "Accessibility updates are only allowed inside the "
												"NOTIFICATION_ACCESSIBILITY_UPDATE notification.");

	AccessibilityElement* ae = rid_owner.get_or_null(p_id);
	ERR_FAIL_NULL(ae);
	AccessibilityElement* other_ae = rid_owner.get_or_null(p_related_id);
	ERR_FAIL_NULL(other_ae);
	ERR_FAIL_COND(other_ae->window_id != ae->window_id);
	_ensure_node(p_id, ae);

	accesskit_node_push_labelled_by(ae->node, (accesskit_node_id)p_related_id.get_id());
}

void AccessibilityServer::AccessibilityKitState::update_add_related_radio_group(
	const RID& p_id, const RID& p_related_id)
{
	ERR_FAIL_COND_MSG(!in_accessibility_update, "Accessibility updates are only allowed inside the "
												"NOTIFICATION_ACCESSIBILITY_UPDATE notification.");

	AccessibilityElement* ae = rid_owner.get_or_null(p_id);
	ERR_FAIL_NULL(ae);
	AccessibilityElement* other_ae = rid_owner.get_or_null(p_related_id);
	ERR_FAIL_NULL(other_ae);
	ERR_FAIL_COND(other_ae->window_id != ae->window_id);
	_ensure_node(p_id, ae);

	accesskit_node_push_to_radio_group(ae->node, (accesskit_node_id)p_related_id.get_id());
}

void AccessibilityServer::AccessibilityKitState::update_set_active_descendant(
	const RID& p_id, const RID& p_other_id)
{
	ERR_FAIL_COND_MSG(!in_accessibility_update, "Accessibility updates are only allowed inside the "
												"NOTIFICATION_ACCESSIBILITY_UPDATE notification.");

	AccessibilityElement* ae = rid_owner.get_or_null(p_id);
	ERR_FAIL_NULL(ae);
	AccessibilityElement* other_ae = rid_owner.get_or_null(p_other_id);
	ERR_FAIL_NULL(other_ae);
	ERR_FAIL_COND(other_ae->window_id != ae->window_id);
	_ensure_node(p_id, ae);

	accesskit_node_set_active_descendant(ae->node, (accesskit_node_id)p_other_id.get_id());
}

void AccessibilityServer::AccessibilityKitState::update_set_next_on_line(const RID& p_id, const RID& p_other_id)
{
	ERR_FAIL_COND_MSG(!in_accessibility_update, "Accessibility updates are only allowed inside the "
												"NOTIFICATION_ACCESSIBILITY_UPDATE notification.");

	AccessibilityElement* ae = rid_owner.get_or_null(p_id);
	ERR_FAIL_NULL(ae);
	AccessibilityElement* other_ae = rid_owner.get_or_null(p_other_id);
	ERR_FAIL_NULL(other_ae);
	ERR_FAIL_COND(other_ae->window_id != ae->window_id);
	_ensure_node(p_id, ae);

	accesskit_node_set_next_on_line(ae->node, (accesskit_node_id)p_other_id.get_id());
}

void AccessibilityServer::AccessibilityKitState::update_set_previous_on_line(
	const RID& p_id, const RID& p_other_id)
{
	ERR_FAIL_COND_MSG(!in_accessibility_update, "Accessibility updates are only allowed inside the "
												"NOTIFICATION_ACCESSIBILITY_UPDATE notification.");

	AccessibilityElement* ae = rid_owner.get_or_null(p_id);
	ERR_FAIL_NULL(ae);
	AccessibilityElement* other_ae = rid_owner.get_or_null(p_other_id);
	ERR_FAIL_NULL(other_ae);
	ERR_FAIL_COND(other_ae->window_id != ae->window_id);
	_ensure_node(p_id, ae);

	accesskit_node_set_previous_on_line(ae->node, (accesskit_node_id)p_other_id.get_id());
}

void AccessibilityServer::AccessibilityKitState::update_set_member_of(const RID& p_id, const RID& p_group_id)
{
	ERR_FAIL_COND_MSG(!in_accessibility_update, "Accessibility updates are only allowed inside the "
												"NOTIFICATION_ACCESSIBILITY_UPDATE notification.");

	AccessibilityElement* ae = rid_owner.get_or_null(p_id);
	ERR_FAIL_NULL(ae);
	AccessibilityElement* other_ae = rid_owner.get_or_null(p_group_id);
	ERR_FAIL_NULL(other_ae);
	ERR_FAIL_COND(other_ae->window_id != ae->window_id);
	_ensure_node(p_id, ae);

	accesskit_node_set_member_of(ae->node, (accesskit_node_id)p_group_id.get_id());
}

void AccessibilityServer::AccessibilityKitState::update_set_in_page_link_target(
	const RID& p_id, const RID& p_other_id)
{
	ERR_FAIL_COND_MSG(!in_accessibility_update, "Accessibility updates are only allowed inside the "
												"NOTIFICATION_ACCESSIBILITY_UPDATE notification.");

	AccessibilityElement* ae = rid_owner.get_or_null(p_id);
	ERR_FAIL_NULL(ae);
	AccessibilityElement* other_ae = rid_owner.get_or_null(p_other_id);
	ERR_FAIL_NULL(other_ae);
	ERR_FAIL_COND(other_ae->window_id != ae->window_id);
	_ensure_node(p_id, ae);

	accesskit_node_set_in_page_link_target(ae->node, (accesskit_node_id)p_other_id.get_id());
}

void AccessibilityServer::AccessibilityKitState::update_set_error_message(const RID& p_id, const RID& p_other_id)
{
	ERR_FAIL_COND_MSG(!in_accessibility_update, "Accessibility updates are only allowed inside the "
												"NOTIFICATION_ACCESSIBILITY_UPDATE notification.");

	AccessibilityElement* ae = rid_owner.get_or_null(p_id);
	ERR_FAIL_NULL(ae);
	AccessibilityElement* other_ae = rid_owner.get_or_null(p_other_id);
	ERR_FAIL_NULL(other_ae);
	ERR_FAIL_COND(other_ae->window_id != ae->window_id);
	_ensure_node(p_id, ae);

	accesskit_node_set_error_message(ae->node, (accesskit_node_id)p_other_id.get_id());
}

void AccessibilityServer::AccessibilityKitState::update_set_live(
	const RID& p_id, AccessibilityServerEnums::AccessibilityLiveMode p_live)
{
	ERR_FAIL_COND_MSG(!in_accessibility_update, "Accessibility updates are only allowed inside the "
												"NOTIFICATION_ACCESSIBILITY_UPDATE notification.");

	AccessibilityElement* ae = rid_owner.get_or_null(p_id);
	ERR_FAIL_NULL(ae);
	_ensure_node(p_id, ae);

	switch (p_live) {
	case AccessibilityServerEnums::AccessibilityLiveMode::LIVE_OFF: {
		accesskit_node_set_live(ae->node, ACCESSKIT_LIVE_OFF);
	} break;
	case AccessibilityServerEnums::AccessibilityLiveMode::LIVE_POLITE: {
		accesskit_node_set_live(ae->node, ACCESSKIT_LIVE_POLITE);
	} break;
	case AccessibilityServerEnums::AccessibilityLiveMode::LIVE_ASSERTIVE: {
		accesskit_node_set_live(ae->node, ACCESSKIT_LIVE_ASSERTIVE);
	} break;
	}
}

void AccessibilityServer::AccessibilityKitState::update_add_custom_action(
	const RID& p_id, int p_action_id, const String& p_action_description)
{
	ERR_FAIL_COND_MSG(!in_accessibility_update, "Accessibility updates are only allowed inside the "
												"NOTIFICATION_ACCESSIBILITY_UPDATE notification.");

	AccessibilityElement* ae = rid_owner.get_or_null(p_id);
	ERR_FAIL_NULL(ae);
	_ensure_node(p_id, ae);

	if (!p_action_description.is_empty()) {
		accesskit_custom_action* ca = accesskit_custom_action_new(p_action_id);
		accesskit_custom_action_set_description(ca, p_action_description.utf8().ptr());
		accesskit_node_push_custom_action(ae->node, ca);
	}
	else {
		String cs_name = vformat("Custom Action %d", p_action_id);
		accesskit_custom_action* ca = accesskit_custom_action_new(p_action_id);
		accesskit_custom_action_set_description(ca, cs_name.utf8().ptr());
		accesskit_node_push_custom_action(ae->node, ca);
	}
}

void AccessibilityServer::AccessibilityKitState::update_set_table_row_count(const RID& p_id, int p_count)
{
	ERR_FAIL_COND_MSG(!in_accessibility_update, "Accessibility updates are only allowed inside the "
												"NOTIFICATION_ACCESSIBILITY_UPDATE notification.");

	AccessibilityElement* ae = rid_owner.get_or_null(p_id);
	ERR_FAIL_NULL(ae);
	_ensure_node(p_id, ae);

	accesskit_node_set_row_count(ae->node, p_count);
}

void AccessibilityServer::AccessibilityKitState::update_set_table_column_count(const RID& p_id, int p_count)
{
	ERR_FAIL_COND_MSG(!in_accessibility_update, "Accessibility updates are only allowed inside the "
												"NOTIFICATION_ACCESSIBILITY_UPDATE notification.");

	AccessibilityElement* ae = rid_owner.get_or_null(p_id);
	ERR_FAIL_NULL(ae);
	_ensure_node(p_id, ae);

	accesskit_node_set_column_count(ae->node, p_count);
}

void AccessibilityServer::AccessibilityKitState::update_set_table_row_index(const RID& p_id, int p_index)
{
	ERR_FAIL_COND_MSG(!in_accessibility_update, "Accessibility updates are only allowed inside the "
												"NOTIFICATION_ACCESSIBILITY_UPDATE notification.");

	AccessibilityElement* ae = rid_owner.get_or_null(p_id);
	ERR_FAIL_NULL(ae);
	_ensure_node(p_id, ae);

	accesskit_node_set_row_index(ae->node, p_index);
}

void AccessibilityServer::AccessibilityKitState::update_set_table_column_index(const RID& p_id, int p_index)
{
	ERR_FAIL_COND_MSG(!in_accessibility_update, "Accessibility updates are only allowed inside the "
												"NOTIFICATION_ACCESSIBILITY_UPDATE notification.");

	AccessibilityElement* ae = rid_owner.get_or_null(p_id);
	ERR_FAIL_NULL(ae);
	_ensure_node(p_id, ae);

	accesskit_node_set_column_index(ae->node, p_index);
}

void AccessibilityServer::AccessibilityKitState::update_set_table_cell_position(
	const RID& p_id, int p_row_index, int p_column_index)
{
	ERR_FAIL_COND_MSG(!in_accessibility_update, "Accessibility updates are only allowed inside the "
												"NOTIFICATION_ACCESSIBILITY_UPDATE notification.");

	AccessibilityElement* ae = rid_owner.get_or_null(p_id);
	ERR_FAIL_NULL(ae);
	_ensure_node(p_id, ae);

	accesskit_node_set_row_index(ae->node, p_row_index);
	accesskit_node_set_column_index(ae->node, p_column_index);
}

void AccessibilityServer::AccessibilityKitState::update_set_table_cell_span(
	const RID& p_id, int p_row_span, int p_column_span)
{
	ERR_FAIL_COND_MSG(!in_accessibility_update, "Accessibility updates are only allowed inside the "
												"NOTIFICATION_ACCESSIBILITY_UPDATE notification.");

	AccessibilityElement* ae = rid_owner.get_or_null(p_id);
	ERR_FAIL_NULL(ae);
	_ensure_node(p_id, ae);

	accesskit_node_set_row_span(ae->node, p_row_span);
	accesskit_node_set_column_span(ae->node, p_column_span);
}

void AccessibilityServer::AccessibilityKitState::update_set_list_item_count(const RID& p_id, int p_size)
{
	ERR_FAIL_COND_MSG(!in_accessibility_update, "Accessibility updates are only allowed inside the "
												"NOTIFICATION_ACCESSIBILITY_UPDATE notification.");

	AccessibilityElement* ae = rid_owner.get_or_null(p_id);
	ERR_FAIL_NULL(ae);
	_ensure_node(p_id, ae);

	accesskit_node_set_size_of_set(ae->node, p_size);
}

void AccessibilityServer::AccessibilityKitState::update_set_list_item_index(const RID& p_id, int p_index)
{
	ERR_FAIL_COND_MSG(!in_accessibility_update, "Accessibility updates are only allowed inside the "
												"NOTIFICATION_ACCESSIBILITY_UPDATE notification.");

	AccessibilityElement* ae = rid_owner.get_or_null(p_id);
	ERR_FAIL_NULL(ae);
	_ensure_node(p_id, ae);

	accesskit_node_set_position_in_set(ae->node, p_index);
}

void AccessibilityServer::AccessibilityKitState::update_set_list_item_level(const RID& p_id, int p_level)
{
	ERR_FAIL_COND_MSG(!in_accessibility_update, "Accessibility updates are only allowed inside the "
												"NOTIFICATION_ACCESSIBILITY_UPDATE notification.");

	AccessibilityElement* ae = rid_owner.get_or_null(p_id);
	ERR_FAIL_NULL(ae);
	_ensure_node(p_id, ae);

	accesskit_node_set_level(ae->node, p_level);
}

void AccessibilityServer::AccessibilityKitState::update_set_list_item_selected(const RID& p_id, bool p_selected)
{
	ERR_FAIL_COND_MSG(!in_accessibility_update, "Accessibility updates are only allowed inside the "
												"NOTIFICATION_ACCESSIBILITY_UPDATE notification.");

	AccessibilityElement* ae = rid_owner.get_or_null(p_id);
	ERR_FAIL_NULL(ae);
	_ensure_node(p_id, ae);

	accesskit_node_set_selected(ae->node, p_selected);
}

void AccessibilityServer::AccessibilityKitState::update_set_list_item_expanded(const RID& p_id, bool p_expanded)
{
	ERR_FAIL_COND_MSG(!in_accessibility_update, "Accessibility updates are only allowed inside the "
												"NOTIFICATION_ACCESSIBILITY_UPDATE notification.");

	AccessibilityElement* ae = rid_owner.get_or_null(p_id);
	ERR_FAIL_NULL(ae);
	_ensure_node(p_id, ae);

	accesskit_node_set_expanded(ae->node, p_expanded);
}

void AccessibilityServer::AccessibilityKitState::update_set_popup_type(
	const RID& p_id, AccessibilityServerEnums::AccessibilityPopupType p_popup)
{
	ERR_FAIL_COND_MSG(!in_accessibility_update, "Accessibility updates are only allowed inside the "
												"NOTIFICATION_ACCESSIBILITY_UPDATE notification.");

	AccessibilityElement* ae = rid_owner.get_or_null(p_id);
	ERR_FAIL_NULL(ae);
	_ensure_node(p_id, ae);

	switch (p_popup) {
	case AccessibilityServerEnums::AccessibilityPopupType::POPUP_MENU: {
		accesskit_node_set_has_popup(ae->node, ACCESSKIT_HAS_POPUP_MENU);
	} break;
	case AccessibilityServerEnums::AccessibilityPopupType::POPUP_LIST: {
		accesskit_node_set_has_popup(ae->node, ACCESSKIT_HAS_POPUP_LISTBOX);
	} break;
	case AccessibilityServerEnums::AccessibilityPopupType::POPUP_TREE: {
		accesskit_node_set_has_popup(ae->node, ACCESSKIT_HAS_POPUP_TREE);
	} break;
	case AccessibilityServerEnums::AccessibilityPopupType::POPUP_DIALOG: {
		accesskit_node_set_has_popup(ae->node, ACCESSKIT_HAS_POPUP_DIALOG);
	} break;
	}
}

void AccessibilityServer::AccessibilityKitState::update_set_checked(const RID& p_id, bool p_checekd)
{
	ERR_FAIL_COND_MSG(!in_accessibility_update, "Accessibility updates are only allowed inside the "
												"NOTIFICATION_ACCESSIBILITY_UPDATE notification.");

	AccessibilityElement* ae = rid_owner.get_or_null(p_id);
	ERR_FAIL_NULL(ae);
	_ensure_node(p_id, ae);

	if (p_checekd) {
		accesskit_node_set_toggled(ae->node, ACCESSKIT_TOGGLED_TRUE);
	}
	else {
		accesskit_node_set_toggled(ae->node, ACCESSKIT_TOGGLED_FALSE);
	}
}

void AccessibilityServer::AccessibilityKitState::update_set_num_value(const RID& p_id, double p_position)
{
	ERR_FAIL_COND_MSG(!in_accessibility_update, "Accessibility updates are only allowed inside the "
												"NOTIFICATION_ACCESSIBILITY_UPDATE notification.");

	AccessibilityElement* ae = rid_owner.get_or_null(p_id);
	ERR_FAIL_NULL(ae);
	_ensure_node(p_id, ae);

	accesskit_node_set_numeric_value(ae->node, p_position);
}

void AccessibilityServer::AccessibilityKitState::update_set_num_range(const RID& p_id, double p_min, double p_max)
{
	ERR_FAIL_COND_MSG(!in_accessibility_update, "Accessibility updates are only allowed inside the "
												"NOTIFICATION_ACCESSIBILITY_UPDATE notification.");

	AccessibilityElement* ae = rid_owner.get_or_null(p_id);
	ERR_FAIL_NULL(ae);
	_ensure_node(p_id, ae);

	accesskit_node_set_min_numeric_value(ae->node, p_min);
	accesskit_node_set_max_numeric_value(ae->node, p_max);
}

void AccessibilityServer::AccessibilityKitState::update_set_num_step(const RID& p_id, double p_step)
{
	ERR_FAIL_COND_MSG(!in_accessibility_update, "Accessibility updates are only allowed inside the "
												"NOTIFICATION_ACCESSIBILITY_UPDATE notification.");

	AccessibilityElement* ae = rid_owner.get_or_null(p_id);
	ERR_FAIL_NULL(ae);
	_ensure_node(p_id, ae);

	accesskit_node_set_numeric_value_step(ae->node, p_step);
}

void AccessibilityServer::AccessibilityKitState::update_set_num_jump(const RID& p_id, double p_jump)
{
	ERR_FAIL_COND_MSG(!in_accessibility_update, "Accessibility updates are only allowed inside the "
												"NOTIFICATION_ACCESSIBILITY_UPDATE notification.");

	AccessibilityElement* ae = rid_owner.get_or_null(p_id);
	ERR_FAIL_NULL(ae);
	_ensure_node(p_id, ae);

	accesskit_node_set_numeric_value_jump(ae->node, p_jump);
}

void AccessibilityServer::AccessibilityKitState::update_set_scroll_x(const RID& p_id, double p_position)
{
	ERR_FAIL_COND_MSG(!in_accessibility_update, "Accessibility updates are only allowed inside the "
												"NOTIFICATION_ACCESSIBILITY_UPDATE notification.");

	AccessibilityElement* ae = rid_owner.get_or_null(p_id);
	ERR_FAIL_NULL(ae);
	_ensure_node(p_id, ae);

	accesskit_node_set_scroll_x(ae->node, p_position);
}

void AccessibilityServer::AccessibilityKitState::update_set_scroll_x_range(
	const RID& p_id, double p_min, double p_max)
{
	ERR_FAIL_COND_MSG(!in_accessibility_update, "Accessibility updates are only allowed inside the "
												"NOTIFICATION_ACCESSIBILITY_UPDATE notification.");

	AccessibilityElement* ae = rid_owner.get_or_null(p_id);
	ERR_FAIL_NULL(ae);
	_ensure_node(p_id, ae);

	accesskit_node_set_scroll_x_min(ae->node, p_min);
	accesskit_node_set_scroll_x_max(ae->node, p_max);
}

void AccessibilityServer::AccessibilityKitState::update_set_scroll_y(const RID& p_id, double p_position)
{
	ERR_FAIL_COND_MSG(!in_accessibility_update, "Accessibility updates are only allowed inside the "
												"NOTIFICATION_ACCESSIBILITY_UPDATE notification.");

	AccessibilityElement* ae = rid_owner.get_or_null(p_id);
	ERR_FAIL_NULL(ae);
	_ensure_node(p_id, ae);

	accesskit_node_set_scroll_y(ae->node, p_position);
}

void AccessibilityServer::AccessibilityKitState::update_set_scroll_y_range(
	const RID& p_id, double p_min, double p_max)
{
	ERR_FAIL_COND_MSG(!in_accessibility_update, "Accessibility updates are only allowed inside the "
												"NOTIFICATION_ACCESSIBILITY_UPDATE notification.");

	AccessibilityElement* ae = rid_owner.get_or_null(p_id);
	ERR_FAIL_NULL(ae);
	_ensure_node(p_id, ae);

	accesskit_node_set_scroll_y_min(ae->node, p_min);
	accesskit_node_set_scroll_y_max(ae->node, p_max);
}

void AccessibilityServer::AccessibilityKitState::update_set_text_decorations(
	const RID& p_id, bool p_underline, bool p_strikethrough, bool p_overline, const Color& p_color)
{
	ERR_FAIL_COND_MSG(!in_accessibility_update, "Accessibility updates are only allowed inside the "
												"NOTIFICATION_ACCESSIBILITY_UPDATE notification.");

	AccessibilityElement* ae = rid_owner.get_or_null(p_id);
	ERR_FAIL_NULL(ae);
	_ensure_node(p_id, ae);

	accesskit_color color;
	color.red = p_color.get_r8();
	color.blue = p_color.get_b8();
	color.green = p_color.get_g8();
	color.alpha = p_color.get_a8();

	if (p_underline) {
		accesskit_node_set_underline(ae->node, {ACCESSKIT_TEXT_DECORATION_STYLE_SOLID, color});
	}
	else {
		accesskit_node_clear_underline(ae->node);
	}
	if (p_overline) {
		accesskit_node_set_overline(ae->node, {ACCESSKIT_TEXT_DECORATION_STYLE_SOLID, color});
	}
	else {
		accesskit_node_clear_overline(ae->node);
	}
	if (p_strikethrough) {
		accesskit_node_set_strikethrough(ae->node, {ACCESSKIT_TEXT_DECORATION_STYLE_SOLID, color});
	}
	else {
		accesskit_node_clear_strikethrough(ae->node);
	}
}

void AccessibilityServer::AccessibilityKitState::update_set_text_align(
	const RID& p_id, HorizontalAlignment p_align)
{
	ERR_FAIL_COND_MSG(!in_accessibility_update, "Accessibility updates are only allowed inside the "
												"NOTIFICATION_ACCESSIBILITY_UPDATE notification.");

	AccessibilityElement* ae = rid_owner.get_or_null(p_id);
	ERR_FAIL_NULL(ae);
	_ensure_node(p_id, ae);

	switch (p_align) {
	case HORIZONTAL_ALIGNMENT_LEFT: {
		accesskit_node_set_text_align(ae->node, ACCESSKIT_TEXT_ALIGN_LEFT);
	} break;
	case HORIZONTAL_ALIGNMENT_CENTER: {
		accesskit_node_set_text_align(ae->node, ACCESSKIT_TEXT_ALIGN_RIGHT);
	} break;
	case HORIZONTAL_ALIGNMENT_RIGHT: {
		accesskit_node_set_text_align(ae->node, ACCESSKIT_TEXT_ALIGN_CENTER);
	} break;
	case HORIZONTAL_ALIGNMENT_FILL: {
		accesskit_node_set_text_align(ae->node, ACCESSKIT_TEXT_ALIGN_JUSTIFY);
	} break;
	}
}

void AccessibilityServer::AccessibilityKitState::update_set_text_selection(const RID& p_id,
	const RID& p_text_start_id, int p_start_char, const RID& p_text_end_id, int p_end_char)
{
	ERR_FAIL_COND_MSG(!in_accessibility_update, "Accessibility updates are only allowed inside the "
												"NOTIFICATION_ACCESSIBILITY_UPDATE notification.");

	AccessibilityElement* ae = rid_owner.get_or_null(p_id);
	ERR_FAIL_NULL(ae);
	AccessibilityElement* start_ae = rid_owner.get_or_null(p_text_start_id);
	ERR_FAIL_NULL(start_ae);
	ERR_FAIL_COND(start_ae->window_id != ae->window_id);
	AccessibilityElement* end_ae = rid_owner.get_or_null(p_text_end_id);
	ERR_FAIL_NULL(end_ae);
	ERR_FAIL_COND(end_ae->window_id != ae->window_id);

	int start_pos = p_start_char;
	int end_pos = p_end_char;
	RID start_rid;
	RID end_rid;
	for (const RID& rid : start_ae->children) {
		const AccessibilityElement* child_ae = rid_owner.get_or_null(rid);
		if (child_ae && child_ae->role == ACCESSKIT_ROLE_TEXT_RUN) {
			if (p_start_char >= child_ae->run.x && p_start_char <= child_ae->run.y) {
				start_rid = rid;
				start_pos = p_start_char - child_ae->run.x;
				break;
			}
		}
	}
	for (const RID& rid : end_ae->children) {
		const AccessibilityElement* child_ae = rid_owner.get_or_null(rid);
		if (child_ae && child_ae->role == ACCESSKIT_ROLE_TEXT_RUN) {
			if (p_end_char >= child_ae->run.x && p_end_char <= child_ae->run.y) {
				end_rid = rid;
				end_pos = p_end_char - child_ae->run.x;
				break;
			}
		}
	}
	ERR_FAIL_COND(start_rid.is_null() && end_rid.is_null());
	_ensure_node(p_id, ae);

	accesskit_text_selection sel;
	sel.anchor.node = (accesskit_node_id)start_rid.get_id();
	sel.anchor.character_index = start_pos;
	sel.focus.node = (accesskit_node_id)end_rid.get_id();
	sel.focus.character_index = end_pos;
	accesskit_node_set_text_selection(ae->node, sel);
}

void AccessibilityServer::AccessibilityKitState::update_set_flag(
	const RID& p_id, AccessibilityServerEnums::AccessibilityFlags p_flag, bool p_value)
{
	ERR_FAIL_COND_MSG(!in_accessibility_update, "Accessibility updates are only allowed inside the "
												"NOTIFICATION_ACCESSIBILITY_UPDATE notification.");

	AccessibilityElement* ae = rid_owner.get_or_null(p_id);
	ERR_FAIL_NULL(ae);
	_ensure_node(p_id, ae);

	if (p_value) {
		ae->meta |= (1ULL << (uint64_t)p_flag);
	}
	else {
		ae->meta &= ~(1ULL << (uint64_t)p_flag);
	}
	switch (p_flag) {
	case AccessibilityServerEnums::AccessibilityFlags::FLAG_HIDDEN: {
		if (p_value) {
			accesskit_node_set_hidden(ae->node);
		}
		else {
			accesskit_node_clear_hidden(ae->node);
		}
	} break;
	case AccessibilityServerEnums::AccessibilityFlags::FLAG_MULTISELECTABLE: {
		if (p_value) {
			accesskit_node_set_multiselectable(ae->node);
		}
		else {
			accesskit_node_clear_multiselectable(ae->node);
		}
	} break;
	case AccessibilityServerEnums::AccessibilityFlags::FLAG_REQUIRED: {
		if (p_value) {
			accesskit_node_set_required(ae->node);
		}
		else {
			accesskit_node_clear_required(ae->node);
		}
	} break;
	case AccessibilityServerEnums::AccessibilityFlags::FLAG_VISITED: {
		if (p_value) {
			accesskit_node_set_visited(ae->node);
		}
		else {
			accesskit_node_clear_visited(ae->node);
		}
	} break;
	case AccessibilityServerEnums::AccessibilityFlags::FLAG_BUSY: {
		if (p_value) {
			accesskit_node_set_busy(ae->node);
		}
		else {
			accesskit_node_clear_busy(ae->node);
		}
	} break;
	case AccessibilityServerEnums::AccessibilityFlags::FLAG_MODAL: {
		if (p_value) {
			accesskit_node_set_modal(ae->node);
		}
		else {
			accesskit_node_clear_modal(ae->node);
		}
	} break;
	case AccessibilityServerEnums::AccessibilityFlags::FLAG_TOUCH_PASSTHROUGH: {
		if (p_value) {
			accesskit_node_set_touch_transparent(ae->node);
		}
		else {
			accesskit_node_clear_touch_transparent(ae->node);
		}
	} break;
	case AccessibilityServerEnums::AccessibilityFlags::FLAG_READONLY: {
		if (p_value) {
			accesskit_node_set_read_only(ae->node);
		}
		else {
			accesskit_node_clear_read_only(ae->node);
		}
	} break;
	case AccessibilityServerEnums::AccessibilityFlags::FLAG_DISABLED: {
		if (p_value) {
			accesskit_node_set_disabled(ae->node);
		}
		else {
			accesskit_node_clear_disabled(ae->node);
		}
	} break;
	case AccessibilityServerEnums::AccessibilityFlags::FLAG_CLIPS_CHILDREN: {
		if (p_value) {
			accesskit_node_set_clips_children(ae->node);
		}
		else {
			accesskit_node_clear_clips_children(ae->node);
		}
	} break;
	}
}

void AccessibilityServer::AccessibilityKitState::update_set_classname(const RID& p_id, const String& p_classname)
{
	ERR_FAIL_COND_MSG(!in_accessibility_update, "Accessibility updates are only allowed inside the "
												"NOTIFICATION_ACCESSIBILITY_UPDATE notification.");

	AccessibilityElement* ae = rid_owner.get_or_null(p_id);
	ERR_FAIL_NULL(ae);
	_ensure_node(p_id, ae);

	if (!p_classname.is_empty()) {
		accesskit_node_set_class_name(ae->node, p_classname.utf8().ptr());
	}
	else {
		accesskit_node_clear_class_name(ae->node);
	}
}

void AccessibilityServer::AccessibilityKitState::update_set_placeholder(
	const RID& p_id, const String& p_placeholder)
{
	ERR_FAIL_COND_MSG(!in_accessibility_update, "Accessibility updates are only allowed inside the "
												"NOTIFICATION_ACCESSIBILITY_UPDATE notification.");

	AccessibilityElement* ae = rid_owner.get_or_null(p_id);
	ERR_FAIL_NULL(ae);
	_ensure_node(p_id, ae);

	if (!p_placeholder.is_empty()) {
		accesskit_node_set_placeholder(ae->node, p_placeholder.utf8().ptr());
	}
	else {
		accesskit_node_clear_placeholder(ae->node);
	}
}

void AccessibilityServer::AccessibilityKitState::update_set_language(const RID& p_id, const String& p_language)
{
	ERR_FAIL_COND_MSG(!in_accessibility_update, "Accessibility updates are only allowed inside the "
												"NOTIFICATION_ACCESSIBILITY_UPDATE notification.");

	AccessibilityElement* ae = rid_owner.get_or_null(p_id);
	ERR_FAIL_NULL(ae);
	_ensure_node(p_id, ae);

	accesskit_node_set_language(ae->node, p_language.utf8().ptr());
}

void AccessibilityServer::AccessibilityKitState::update_set_text_orientation(const RID& p_id, bool p_vertical)
{
	ERR_FAIL_COND_MSG(!in_accessibility_update, "Accessibility updates are only allowed inside the "
												"NOTIFICATION_ACCESSIBILITY_UPDATE notification.");

	AccessibilityElement* ae = rid_owner.get_or_null(p_id);
	ERR_FAIL_NULL(ae);
	_ensure_node(p_id, ae);

	if (p_vertical) {
		accesskit_node_set_text_direction(ae->node, ACCESSKIT_TEXT_DIRECTION_TOP_TO_BOTTOM);
	}
	else {
		accesskit_node_set_text_direction(ae->node, ACCESSKIT_TEXT_DIRECTION_LEFT_TO_RIGHT);
	}
}

void AccessibilityServer::AccessibilityKitState::update_set_list_orientation(const RID& p_id, bool p_vertical)
{
	ERR_FAIL_COND_MSG(!in_accessibility_update, "Accessibility updates are only allowed inside the "
												"NOTIFICATION_ACCESSIBILITY_UPDATE notification.");

	AccessibilityElement* ae = rid_owner.get_or_null(p_id);
	ERR_FAIL_NULL(ae);
	_ensure_node(p_id, ae);

	if (p_vertical) {
		accesskit_node_set_orientation(ae->node, ACCESSKIT_ORIENTATION_VERTICAL);
	}
	else {
		accesskit_node_set_orientation(ae->node, ACCESSKIT_ORIENTATION_HORIZONTAL);
	}
}

void AccessibilityServer::AccessibilityKitState::update_set_shortcut(const RID& p_id, const String& p_shortcut)
{
	ERR_FAIL_COND_MSG(!in_accessibility_update, "Accessibility updates are only allowed inside the "
												"NOTIFICATION_ACCESSIBILITY_UPDATE notification.");

	AccessibilityElement* ae = rid_owner.get_or_null(p_id);
	ERR_FAIL_NULL(ae);
	_ensure_node(p_id, ae);

	if (!p_shortcut.is_empty()) {
		accesskit_node_set_keyboard_shortcut(ae->node, p_shortcut.utf8().ptr());
	}
	else {
		accesskit_node_clear_keyboard_shortcut(ae->node);
	}
}

void AccessibilityServer::AccessibilityKitState::update_set_url(const RID& p_id, const String& p_url)
{
	ERR_FAIL_COND_MSG(!in_accessibility_update, "Accessibility updates are only allowed inside the "
												"NOTIFICATION_ACCESSIBILITY_UPDATE notification.");

	AccessibilityElement* ae = rid_owner.get_or_null(p_id);
	ERR_FAIL_NULL(ae);
	_ensure_node(p_id, ae);

	if (!p_url.is_empty()) {
		accesskit_node_set_url(ae->node, p_url.utf8().ptr());
	}
	else {
		accesskit_node_clear_url(ae->node);
	}
}

void AccessibilityServer::AccessibilityKitState::update_set_role_description(
	const RID& p_id, const String& p_description)
{
	ERR_FAIL_COND_MSG(!in_accessibility_update, "Accessibility updates are only allowed inside the "
												"NOTIFICATION_ACCESSIBILITY_UPDATE notification.");

	AccessibilityElement* ae = rid_owner.get_or_null(p_id);
	ERR_FAIL_NULL(ae);
	_ensure_node(p_id, ae);

	if (!p_description.is_empty()) {
		accesskit_node_set_role_description(ae->node, p_description.utf8().ptr());
	}
	else {
		accesskit_node_clear_role_description(ae->node);
	}
}

void AccessibilityServer::AccessibilityKitState::update_set_state_description(
	const RID& p_id, const String& p_description)
{
	ERR_FAIL_COND_MSG(!in_accessibility_update, "Accessibility updates are only allowed inside the "
												"NOTIFICATION_ACCESSIBILITY_UPDATE notification.");

	AccessibilityElement* ae = rid_owner.get_or_null(p_id);
	ERR_FAIL_NULL(ae);
	_ensure_node(p_id, ae);

	if (!p_description.is_empty()) {
		accesskit_node_set_state_description(ae->node, p_description.utf8().ptr());
	}
	else {
		accesskit_node_clear_state_description(ae->node);
	}
}

void AccessibilityServer::AccessibilityKitState::update_set_color_value(const RID& p_id, const Color& p_color)
{
	ERR_FAIL_COND_MSG(!in_accessibility_update, "Accessibility updates are only allowed inside the "
												"NOTIFICATION_ACCESSIBILITY_UPDATE notification.");

	AccessibilityElement* ae = rid_owner.get_or_null(p_id);
	ERR_FAIL_NULL(ae);
	_ensure_node(p_id, ae);

	accesskit_color color;
	color.red = p_color.get_r8();
	color.blue = p_color.get_b8();
	color.green = p_color.get_g8();
	color.alpha = p_color.get_a8();

	accesskit_node_set_color_value(ae->node, color);
}

void AccessibilityServer::AccessibilityKitState::update_set_background_color(
	const RID& p_id, const Color& p_color)
{
	ERR_FAIL_COND_MSG(!in_accessibility_update, "Accessibility updates are only allowed inside the "
												"NOTIFICATION_ACCESSIBILITY_UPDATE notification.");

	AccessibilityElement* ae = rid_owner.get_or_null(p_id);
	ERR_FAIL_NULL(ae);
	_ensure_node(p_id, ae);

	accesskit_color color;
	color.red = p_color.get_r8();
	color.blue = p_color.get_b8();
	color.green = p_color.get_g8();
	color.alpha = p_color.get_a8();

	accesskit_node_set_background_color(ae->node, color);
}

void AccessibilityServer::AccessibilityKitState::update_set_foreground_color(
	const RID& p_id, const Color& p_color)
{
	ERR_FAIL_COND_MSG(!in_accessibility_update, "Accessibility updates are only allowed inside the "
												"NOTIFICATION_ACCESSIBILITY_UPDATE notification.");

	AccessibilityElement* ae = rid_owner.get_or_null(p_id);
	ERR_FAIL_NULL(ae);
	_ensure_node(p_id, ae);

	accesskit_color color;
	color.red = p_color.get_r8();
	color.blue = p_color.get_b8();
	color.green = p_color.get_g8();
	color.alpha = p_color.get_a8();

	accesskit_node_set_foreground_color(ae->node, color);
}

AccessibilityServer::AccessibilityKitState* AccessibilityServer::AccessibilityKitState::create_func(Error& r_error)
{
	print_verbose("Accessibility: AccessKit driver loaded.");
	r_error = OK;
	return memnew(AccessibilityKitState);
}

void AccessibilityServer::AccessibilityKitState::destroy_func(AccessibilityKitState* p_state)
{
	if (p_state) {
		memdelete(p_state);
	}
}

AccessibilityServer::AccessibilityKitState::AccessibilityKitState()
{
	role_map[AccessibilityServerEnums::AccessibilityRole::ROLE_UNKNOWN] = ACCESSKIT_ROLE_UNKNOWN;
	role_map[AccessibilityServerEnums::AccessibilityRole::ROLE_DEFAULT_BUTTON] =
		ACCESSKIT_ROLE_DEFAULT_BUTTON;
	role_map[AccessibilityServerEnums::AccessibilityRole::ROLE_AUDIO] = ACCESSKIT_ROLE_AUDIO;
	role_map[AccessibilityServerEnums::AccessibilityRole::ROLE_VIDEO] = ACCESSKIT_ROLE_VIDEO;
	role_map[AccessibilityServerEnums::AccessibilityRole::ROLE_STATIC_TEXT] = ACCESSKIT_ROLE_LABEL;
	role_map[AccessibilityServerEnums::AccessibilityRole::ROLE_CONTAINER] =
		ACCESSKIT_ROLE_GENERIC_CONTAINER;
	role_map[AccessibilityServerEnums::AccessibilityRole::ROLE_PANEL] = ACCESSKIT_ROLE_PANE;
	role_map[AccessibilityServerEnums::AccessibilityRole::ROLE_BUTTON] = ACCESSKIT_ROLE_BUTTON;
	role_map[AccessibilityServerEnums::AccessibilityRole::ROLE_LINK] = ACCESSKIT_ROLE_LINK;
	role_map[AccessibilityServerEnums::AccessibilityRole::ROLE_CHECK_BOX] =
		ACCESSKIT_ROLE_CHECK_BOX;
	role_map[AccessibilityServerEnums::AccessibilityRole::ROLE_RADIO_BUTTON] =
		ACCESSKIT_ROLE_RADIO_BUTTON;
	role_map[AccessibilityServerEnums::AccessibilityRole::ROLE_CHECK_BUTTON] =
		ACCESSKIT_ROLE_SWITCH;
	role_map[AccessibilityServerEnums::AccessibilityRole::ROLE_SCROLL_BAR] =
		ACCESSKIT_ROLE_SCROLL_BAR;
	role_map[AccessibilityServerEnums::AccessibilityRole::ROLE_SCROLL_VIEW] =
		ACCESSKIT_ROLE_SCROLL_VIEW;
	role_map[AccessibilityServerEnums::AccessibilityRole::ROLE_SPLITTER] = ACCESSKIT_ROLE_SPLITTER;
	role_map[AccessibilityServerEnums::AccessibilityRole::ROLE_SLIDER] = ACCESSKIT_ROLE_SLIDER;
	role_map[AccessibilityServerEnums::AccessibilityRole::ROLE_SPIN_BUTTON] =
		ACCESSKIT_ROLE_SPIN_BUTTON;
	role_map[AccessibilityServerEnums::AccessibilityRole::ROLE_PROGRESS_INDICATOR] =
		ACCESSKIT_ROLE_PROGRESS_INDICATOR;
	role_map[AccessibilityServerEnums::AccessibilityRole::ROLE_TEXT_FIELD] =
		ACCESSKIT_ROLE_TEXT_INPUT;
	role_map[AccessibilityServerEnums::AccessibilityRole::ROLE_MULTILINE_TEXT_FIELD] =
		ACCESSKIT_ROLE_MULTILINE_TEXT_INPUT;
	role_map[AccessibilityServerEnums::AccessibilityRole::ROLE_COLOR_PICKER] =
		ACCESSKIT_ROLE_COLOR_WELL;
	role_map[AccessibilityServerEnums::AccessibilityRole::ROLE_TABLE] = ACCESSKIT_ROLE_TABLE;
	role_map[AccessibilityServerEnums::AccessibilityRole::ROLE_CELL] = ACCESSKIT_ROLE_CELL;
	role_map[AccessibilityServerEnums::AccessibilityRole::ROLE_ROW] = ACCESSKIT_ROLE_ROW;
	role_map[AccessibilityServerEnums::AccessibilityRole::ROLE_ROW_GROUP] =
		ACCESSKIT_ROLE_ROW_GROUP;
	role_map[AccessibilityServerEnums::AccessibilityRole::ROLE_ROW_HEADER] =
		ACCESSKIT_ROLE_ROW_HEADER;
	role_map[AccessibilityServerEnums::AccessibilityRole::ROLE_COLUMN_HEADER] =
		ACCESSKIT_ROLE_COLUMN_HEADER;
	role_map[AccessibilityServerEnums::AccessibilityRole::ROLE_TREE] = ACCESSKIT_ROLE_TREE;
	role_map[AccessibilityServerEnums::AccessibilityRole::ROLE_TREE_ITEM] =
		ACCESSKIT_ROLE_TREE_ITEM;
	role_map[AccessibilityServerEnums::AccessibilityRole::ROLE_LIST] = ACCESSKIT_ROLE_LIST;
	role_map[AccessibilityServerEnums::AccessibilityRole::ROLE_LIST_ITEM] =
		ACCESSKIT_ROLE_LIST_ITEM;
	role_map[AccessibilityServerEnums::AccessibilityRole::ROLE_LIST_BOX] = ACCESSKIT_ROLE_LIST_BOX;
	role_map[AccessibilityServerEnums::AccessibilityRole::ROLE_LIST_BOX_OPTION] =
		ACCESSKIT_ROLE_LIST_BOX_OPTION;
	role_map[AccessibilityServerEnums::AccessibilityRole::ROLE_TAB_BAR] = ACCESSKIT_ROLE_TAB_LIST;
	role_map[AccessibilityServerEnums::AccessibilityRole::ROLE_TAB] = ACCESSKIT_ROLE_TAB;
	role_map[AccessibilityServerEnums::AccessibilityRole::ROLE_TAB_PANEL] =
		ACCESSKIT_ROLE_TAB_PANEL;
	role_map[AccessibilityServerEnums::AccessibilityRole::ROLE_MENU_BAR] = ACCESSKIT_ROLE_MENU_BAR;
	role_map[AccessibilityServerEnums::AccessibilityRole::ROLE_MENU] = ACCESSKIT_ROLE_MENU;
	role_map[AccessibilityServerEnums::AccessibilityRole::ROLE_MENU_ITEM] =
		ACCESSKIT_ROLE_MENU_ITEM;
	role_map[AccessibilityServerEnums::AccessibilityRole::ROLE_MENU_ITEM_CHECK_BOX] =
		ACCESSKIT_ROLE_MENU_ITEM_CHECK_BOX;
	role_map[AccessibilityServerEnums::AccessibilityRole::ROLE_MENU_ITEM_RADIO] =
		ACCESSKIT_ROLE_MENU_ITEM_RADIO;
	role_map[AccessibilityServerEnums::AccessibilityRole::ROLE_IMAGE] = ACCESSKIT_ROLE_IMAGE;
	role_map[AccessibilityServerEnums::AccessibilityRole::ROLE_WINDOW] = ACCESSKIT_ROLE_WINDOW;
	role_map[AccessibilityServerEnums::AccessibilityRole::ROLE_TITLE_BAR] =
		ACCESSKIT_ROLE_TITLE_BAR;
	role_map[AccessibilityServerEnums::AccessibilityRole::ROLE_DIALOG] = ACCESSKIT_ROLE_DIALOG;
	role_map[AccessibilityServerEnums::AccessibilityRole::ROLE_TOOLTIP] = ACCESSKIT_ROLE_TOOLTIP;
	role_map[AccessibilityServerEnums::AccessibilityRole::ROLE_REGION] = ACCESSKIT_ROLE_REGION;
	role_map[AccessibilityServerEnums::AccessibilityRole::ROLE_TEXT_RUN] = ACCESSKIT_ROLE_TEXT_RUN;

	action_map[AccessibilityServerEnums::AccessibilityAction::ACTION_CLICK] =
		ACCESSKIT_ACTION_CLICK;
	action_map[AccessibilityServerEnums::AccessibilityAction::ACTION_FOCUS] =
		ACCESSKIT_ACTION_FOCUS;
	action_map[AccessibilityServerEnums::AccessibilityAction::ACTION_BLUR] = ACCESSKIT_ACTION_BLUR;
	action_map[AccessibilityServerEnums::AccessibilityAction::ACTION_COLLAPSE] =
		ACCESSKIT_ACTION_COLLAPSE;
	action_map[AccessibilityServerEnums::AccessibilityAction::ACTION_EXPAND] =
		ACCESSKIT_ACTION_EXPAND;
	action_map[AccessibilityServerEnums::AccessibilityAction::ACTION_DECREMENT] =
		ACCESSKIT_ACTION_DECREMENT;
	action_map[AccessibilityServerEnums::AccessibilityAction::ACTION_INCREMENT] =
		ACCESSKIT_ACTION_INCREMENT;
	action_map[AccessibilityServerEnums::AccessibilityAction::ACTION_HIDE_TOOLTIP] =
		ACCESSKIT_ACTION_HIDE_TOOLTIP;
	action_map[AccessibilityServerEnums::AccessibilityAction::ACTION_SHOW_TOOLTIP] =
		ACCESSKIT_ACTION_SHOW_TOOLTIP;
	action_map[AccessibilityServerEnums::AccessibilityAction::ACTION_SET_TEXT_SELECTION] =
		ACCESSKIT_ACTION_SET_TEXT_SELECTION;
	action_map[AccessibilityServerEnums::AccessibilityAction::ACTION_REPLACE_SELECTED_TEXT] =
		ACCESSKIT_ACTION_REPLACE_SELECTED_TEXT;
	action_map[AccessibilityServerEnums::AccessibilityAction::ACTION_SCROLL_BACKWARD] =
		ACCESSKIT_ACTION_SCROLL_UP;
	action_map[AccessibilityServerEnums::AccessibilityAction::ACTION_SCROLL_DOWN] =
		ACCESSKIT_ACTION_SCROLL_DOWN;
	action_map[AccessibilityServerEnums::AccessibilityAction::ACTION_SCROLL_FORWARD] =
		ACCESSKIT_ACTION_SCROLL_DOWN;
	action_map[AccessibilityServerEnums::AccessibilityAction::ACTION_SCROLL_LEFT] =
		ACCESSKIT_ACTION_SCROLL_LEFT;
	action_map[AccessibilityServerEnums::AccessibilityAction::ACTION_SCROLL_RIGHT] =
		ACCESSKIT_ACTION_SCROLL_RIGHT;
	action_map[AccessibilityServerEnums::AccessibilityAction::ACTION_SCROLL_UP] =
		ACCESSKIT_ACTION_SCROLL_UP;
	action_map[AccessibilityServerEnums::AccessibilityAction::ACTION_SCROLL_INTO_VIEW] =
		ACCESSKIT_ACTION_SCROLL_INTO_VIEW;
	action_map[AccessibilityServerEnums::AccessibilityAction::ACTION_SCROLL_TO_POINT] =
		ACCESSKIT_ACTION_SCROLL_TO_POINT;
	action_map[AccessibilityServerEnums::AccessibilityAction::ACTION_SET_SCROLL_OFFSET] =
		ACCESSKIT_ACTION_SET_SCROLL_OFFSET;
	action_map[AccessibilityServerEnums::AccessibilityAction::ACTION_SET_VALUE] =
		ACCESSKIT_ACTION_SET_VALUE;
	action_map[AccessibilityServerEnums::AccessibilityAction::ACTION_SHOW_CONTEXT_MENU] =
		ACCESSKIT_ACTION_SHOW_CONTEXT_MENU;
	action_map[AccessibilityServerEnums::AccessibilityAction::ACTION_CUSTOM] =
		ACCESSKIT_ACTION_CUSTOM_ACTION;
}

AccessibilityServer::AccessibilityKitState::~AccessibilityKitState() {}

void AccessibilityServer::AccessibilityKitState::register_create_func()
{
	AccessibilityServer::register_create_function("accesskit", create_func, destroy_func);
}

#endif // ACCESSKIT_ENABLED

#ifdef ACCESSKIT_ENABLED
#define VLTR_AK_CALL(m_call) do { if (kit_state) { kit_state->m_call; } } while (0)
#define VLTR_AK_RET(m_call, m_def) (kit_state ? kit_state->m_call : (m_def))
#else
#define VLTR_AK_CALL(m_call) do {} while (0)
#define VLTR_AK_RET(m_call, m_def) (m_def)
#endif

bool AccessibilityServer::is_supported() { return VLTR_AK_RET(is_supported(), false); }
bool AccessibilityServer::window_create(DisplayServerEnums::WindowID p_window_id, void* p_handle) { return VLTR_AK_RET(window_create(p_window_id, p_handle), true); }
void AccessibilityServer::window_destroy(DisplayServerEnums::WindowID p_window_id) { VLTR_AK_CALL(window_destroy(p_window_id)); }
RID AccessibilityServer::create_element(DisplayServerEnums::WindowID p_window_id, AccessibilityServerEnums::AccessibilityRole p_role) { return VLTR_AK_RET(create_element(p_window_id, p_role), RID()); }
RID AccessibilityServer::create_sub_element(const RID& p_parent_rid, AccessibilityServerEnums::AccessibilityRole p_role, int p_insert_pos) { return VLTR_AK_RET(create_sub_element(p_parent_rid, p_role, p_insert_pos), RID()); }
RID AccessibilityServer::create_sub_text_edit_elements(const RID& p_parent_rid, const RID& p_shaped_text, float p_min_height, int p_insert_pos, bool p_is_last_line) { return VLTR_AK_RET(create_sub_text_edit_elements(p_parent_rid, p_shaped_text, p_min_height, p_insert_pos, p_is_last_line), RID()); }
bool AccessibilityServer::has_element(const RID& p_id) { return VLTR_AK_RET(has_element(p_id), false); }
void AccessibilityServer::free_element(const RID& p_id) { VLTR_AK_CALL(free_element(p_id)); }
RID AccessibilityServer::get_window_root(DisplayServerEnums::WindowID p_window_id) { return VLTR_AK_RET(get_window_root(p_window_id), RID()); }
void AccessibilityServer::update_set_focus(const RID& p_id) { VLTR_AK_CALL(update_set_focus(p_id)); }
void AccessibilityServer::set_window_rect(DisplayServerEnums::WindowID p_window_id, const Rect2& p_rect_out, const Rect2& p_rect_in) { VLTR_AK_CALL(set_window_rect(p_window_id, p_rect_out, p_rect_in)); }
void AccessibilityServer::set_window_focused(DisplayServerEnums::WindowID p_window_id, bool p_focused) { VLTR_AK_CALL(set_window_focused(p_window_id, p_focused)); }
void AccessibilityServer::window_activation_completed(DisplayServerEnums::WindowID p_window_id) { VLTR_AK_CALL(window_activation_completed(p_window_id)); }
void AccessibilityServer::window_deactivation_completed(DisplayServerEnums::WindowID p_window_id) { VLTR_AK_CALL(window_deactivation_completed(p_window_id)); }
void AccessibilityServer::update_set_role(const RID& p_id, AccessibilityServerEnums::AccessibilityRole p_role) { VLTR_AK_CALL(update_set_role(p_id, p_role)); }
void AccessibilityServer::update_set_name(const RID& p_id, const String& p_name) { VLTR_AK_CALL(update_set_name(p_id, p_name)); }
void AccessibilityServer::update_set_braille_label(const RID& p_id, const String& p_name) { VLTR_AK_CALL(update_set_braille_label(p_id, p_name)); }
void AccessibilityServer::update_set_braille_role_description(const RID& p_id, const String& p_description) { VLTR_AK_CALL(update_set_braille_role_description(p_id, p_description)); }
void AccessibilityServer::update_set_extra_info(const RID& p_id, const String& p_name_extra_info) { VLTR_AK_CALL(update_set_extra_info(p_id, p_name_extra_info)); }
void AccessibilityServer::update_set_description(const RID& p_id, const String& p_description) { VLTR_AK_CALL(update_set_description(p_id, p_description)); }
void AccessibilityServer::update_set_value(const RID& p_id, const String& p_value) { VLTR_AK_CALL(update_set_value(p_id, p_value)); }
void AccessibilityServer::update_set_tooltip(const RID& p_id, const String& p_tooltip) { VLTR_AK_CALL(update_set_tooltip(p_id, p_tooltip)); }
void AccessibilityServer::update_set_bounds(const RID& p_id, const Rect2& p_rect) { VLTR_AK_CALL(update_set_bounds(p_id, p_rect)); }
void AccessibilityServer::update_set_transform(const RID& p_id, const Transform2D& p_transform) { VLTR_AK_CALL(update_set_transform(p_id, p_transform)); }
void AccessibilityServer::update_add_child(const RID& p_id, const RID& p_child_id) { VLTR_AK_CALL(update_add_child(p_id, p_child_id)); }
void AccessibilityServer::update_add_related_controls(const RID& p_id, const RID& p_related_id) { VLTR_AK_CALL(update_add_related_controls(p_id, p_related_id)); }
void AccessibilityServer::update_add_related_details(const RID& p_id, const RID& p_related_id) { VLTR_AK_CALL(update_add_related_details(p_id, p_related_id)); }
void AccessibilityServer::update_add_related_described_by(const RID& p_id, const RID& p_related_id) { VLTR_AK_CALL(update_add_related_described_by(p_id, p_related_id)); }
void AccessibilityServer::update_add_related_flow_to(const RID& p_id, const RID& p_related_id) { VLTR_AK_CALL(update_add_related_flow_to(p_id, p_related_id)); }
void AccessibilityServer::update_add_related_labeled_by(const RID& p_id, const RID& p_related_id) { VLTR_AK_CALL(update_add_related_labeled_by(p_id, p_related_id)); }
void AccessibilityServer::update_add_related_radio_group(const RID& p_id, const RID& p_related_id) { VLTR_AK_CALL(update_add_related_radio_group(p_id, p_related_id)); }
void AccessibilityServer::update_set_active_descendant(const RID& p_id, const RID& p_other_id) { VLTR_AK_CALL(update_set_active_descendant(p_id, p_other_id)); }
void AccessibilityServer::update_set_next_on_line(const RID& p_id, const RID& p_other_id) { VLTR_AK_CALL(update_set_next_on_line(p_id, p_other_id)); }
void AccessibilityServer::update_set_previous_on_line(const RID& p_id, const RID& p_other_id) { VLTR_AK_CALL(update_set_previous_on_line(p_id, p_other_id)); }
void AccessibilityServer::update_set_member_of(const RID& p_id, const RID& p_group_id) { VLTR_AK_CALL(update_set_member_of(p_id, p_group_id)); }
void AccessibilityServer::update_set_in_page_link_target(const RID& p_id, const RID& p_other_id) { VLTR_AK_CALL(update_set_in_page_link_target(p_id, p_other_id)); }
void AccessibilityServer::update_set_error_message(const RID& p_id, const RID& p_other_id) { VLTR_AK_CALL(update_set_error_message(p_id, p_other_id)); }
void AccessibilityServer::update_set_live(const RID& p_id, AccessibilityServerEnums::AccessibilityLiveMode p_live) { VLTR_AK_CALL(update_set_live(p_id, p_live)); }
void AccessibilityServer::update_add_custom_action(const RID& p_id, int p_action_id, const String& p_action_description) { VLTR_AK_CALL(update_add_custom_action(p_id, p_action_id, p_action_description)); }
void AccessibilityServer::update_set_table_row_count(const RID& p_id, int p_count) { VLTR_AK_CALL(update_set_table_row_count(p_id, p_count)); }
void AccessibilityServer::update_set_table_column_count(const RID& p_id, int p_count) { VLTR_AK_CALL(update_set_table_column_count(p_id, p_count)); }
void AccessibilityServer::update_set_table_row_index(const RID& p_id, int p_index) { VLTR_AK_CALL(update_set_table_row_index(p_id, p_index)); }
void AccessibilityServer::update_set_table_column_index(const RID& p_id, int p_index) { VLTR_AK_CALL(update_set_table_column_index(p_id, p_index)); }
void AccessibilityServer::update_set_table_cell_position(const RID& p_id, int p_row_index, int p_column_index) { VLTR_AK_CALL(update_set_table_cell_position(p_id, p_row_index, p_column_index)); }
void AccessibilityServer::update_set_table_cell_span(const RID& p_id, int p_row_span, int p_column_span) { VLTR_AK_CALL(update_set_table_cell_span(p_id, p_row_span, p_column_span)); }
void AccessibilityServer::update_set_list_item_count(const RID& p_id, int p_size) { VLTR_AK_CALL(update_set_list_item_count(p_id, p_size)); }
void AccessibilityServer::update_set_list_item_index(const RID& p_id, int p_index) { VLTR_AK_CALL(update_set_list_item_index(p_id, p_index)); }
void AccessibilityServer::update_set_list_item_level(const RID& p_id, int p_level) { VLTR_AK_CALL(update_set_list_item_level(p_id, p_level)); }
void AccessibilityServer::update_set_list_item_selected(const RID& p_id, bool p_selected) { VLTR_AK_CALL(update_set_list_item_selected(p_id, p_selected)); }
void AccessibilityServer::update_set_list_item_expanded(const RID& p_id, bool p_expanded) { VLTR_AK_CALL(update_set_list_item_expanded(p_id, p_expanded)); }
void AccessibilityServer::update_set_popup_type(const RID& p_id, AccessibilityServerEnums::AccessibilityPopupType p_popup) { VLTR_AK_CALL(update_set_popup_type(p_id, p_popup)); }
void AccessibilityServer::update_set_checked(const RID& p_id, bool p_checekd) { VLTR_AK_CALL(update_set_checked(p_id, p_checekd)); }
void AccessibilityServer::update_set_num_value(const RID& p_id, double p_position) { VLTR_AK_CALL(update_set_num_value(p_id, p_position)); }
void AccessibilityServer::update_set_num_range(const RID& p_id, double p_min, double p_max) { VLTR_AK_CALL(update_set_num_range(p_id, p_min, p_max)); }
void AccessibilityServer::update_set_num_step(const RID& p_id, double p_step) { VLTR_AK_CALL(update_set_num_step(p_id, p_step)); }
void AccessibilityServer::update_set_num_jump(const RID& p_id, double p_jump) { VLTR_AK_CALL(update_set_num_jump(p_id, p_jump)); }
void AccessibilityServer::update_set_scroll_x(const RID& p_id, double p_position) { VLTR_AK_CALL(update_set_scroll_x(p_id, p_position)); }
void AccessibilityServer::update_set_scroll_x_range(const RID& p_id, double p_min, double p_max) { VLTR_AK_CALL(update_set_scroll_x_range(p_id, p_min, p_max)); }
void AccessibilityServer::update_set_scroll_y(const RID& p_id, double p_position) { VLTR_AK_CALL(update_set_scroll_y(p_id, p_position)); }
void AccessibilityServer::update_set_scroll_y_range(const RID& p_id, double p_min, double p_max) { VLTR_AK_CALL(update_set_scroll_y_range(p_id, p_min, p_max)); }
void AccessibilityServer::update_set_text_decorations(const RID& p_id, bool p_underline, bool p_strikethrough, bool p_overline, const Color& p_color) { VLTR_AK_CALL(update_set_text_decorations(p_id, p_underline, p_strikethrough, p_overline, p_color)); }
void AccessibilityServer::update_set_text_align(const RID& p_id, HorizontalAlignment p_align) { VLTR_AK_CALL(update_set_text_align(p_id, p_align)); }
void AccessibilityServer::update_set_text_selection(const RID& p_id, const RID& p_text_start_id, int p_start_char, const RID& p_text_end_id, int p_end_char) { VLTR_AK_CALL(update_set_text_selection(p_id, p_text_start_id, p_start_char, p_text_end_id, p_end_char)); }
void AccessibilityServer::update_set_flag(const RID& p_id, AccessibilityServerEnums::AccessibilityFlags p_flag, bool p_value) { VLTR_AK_CALL(update_set_flag(p_id, p_flag, p_value)); }
void AccessibilityServer::update_set_classname(const RID& p_id, const String& p_classname) { VLTR_AK_CALL(update_set_classname(p_id, p_classname)); }
void AccessibilityServer::update_set_placeholder(const RID& p_id, const String& p_placeholder) { VLTR_AK_CALL(update_set_placeholder(p_id, p_placeholder)); }
void AccessibilityServer::update_set_language(const RID& p_id, const String& p_language) { VLTR_AK_CALL(update_set_language(p_id, p_language)); }
void AccessibilityServer::update_set_text_orientation(const RID& p_id, bool p_vertical) { VLTR_AK_CALL(update_set_text_orientation(p_id, p_vertical)); }
void AccessibilityServer::update_set_list_orientation(const RID& p_id, bool p_vertical) { VLTR_AK_CALL(update_set_list_orientation(p_id, p_vertical)); }
void AccessibilityServer::update_set_shortcut(const RID& p_id, const String& p_shortcut) { VLTR_AK_CALL(update_set_shortcut(p_id, p_shortcut)); }
void AccessibilityServer::update_set_url(const RID& p_id, const String& p_url) { VLTR_AK_CALL(update_set_url(p_id, p_url)); }
void AccessibilityServer::update_set_role_description(const RID& p_id, const String& p_description) { VLTR_AK_CALL(update_set_role_description(p_id, p_description)); }
void AccessibilityServer::update_set_state_description(const RID& p_id, const String& p_description) { VLTR_AK_CALL(update_set_state_description(p_id, p_description)); }
void AccessibilityServer::update_set_color_value(const RID& p_id, const Color& p_color) { VLTR_AK_CALL(update_set_color_value(p_id, p_color)); }
void AccessibilityServer::update_set_background_color(const RID& p_id, const Color& p_color) { VLTR_AK_CALL(update_set_background_color(p_id, p_color)); }
void AccessibilityServer::update_set_foreground_color(const RID& p_id, const Color& p_color) { VLTR_AK_CALL(update_set_foreground_color(p_id, p_color)); }

#undef VLTR_AK_CALL
#undef VLTR_AK_RET



#ifdef ACCESSKIT_ENABLED
namespace {
struct _AccessKitAutoReg {
	_AccessKitAutoReg() { AccessibilityServer::AccessibilityKitState::register_create_func(); }
} _s_accesskit_auto_reg;
} // namespace
#endif


Error DisplayServer::init_rendering_device()
{
#if defined(RD_ENABLED)
	if (RenderingDevice::is_initialized()) {
		return OK;
	}
	RenderingContextDriver* rcd = DisplayServer::create_default_rendering_context
		? DisplayServer::create_default_rendering_context()
		: nullptr;
	if (rcd == nullptr) {
		return ERR_UNAVAILABLE;
	}
	Error err = rcd->initialize();
	if (err != OK) {
		memdelete(rcd);
		return err;
	}
	RenderingContextDriver::Device device = rcd->device_get(0);
	if (!RenderingDevice::is_initialized()) {
		err = RenderingDevice::initialize(rcd, device);
		if (err != OK) {
			memdelete(rcd);
			return err;
		}
	}
	return OK;
#else
	return ERR_UNAVAILABLE;
#endif
}
