/**************************************************************************/
/*  register_driver_types.cc                                              */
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

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "core/version_generated.gen.h"
#include "core/os/os.hh"
#include "core/os/memory.hh"
#include "core/os/mutex.hh"
#include "core/io/file_access.hh"
#include "core/io/net_socket.hh"
#include "core/io/packet_peer_dtls.hh"
#include "core/io/packet_peer_udp.hh"
#include "core/io/ip.hh"

#include "servers/display/display_server.hh"
#include "drivers/gles3/gles3_rasterizer.hh"
#include "drivers/d3d12/rendering_d3d12.hh"
#include "drivers/metal/rendering_metal.hh"
#include "drivers/vulkan/rendering_context_vulkan.hh"
#include "drivers/unix_and_audio_drivers.hh"

static Error _png_load_image(Ref<Image> p_image, Ref<FileAccess> f, uint32_t p_flags, float p_scale);
static Ref<Image> _png_load_mem(const uint8_t *p_png, int p_size);
static Ref<Image> _png_unpack_mem(const uint8_t *p_png, int p_size);
static Ref<Image> _png_lossless_unpack(const Vector<uint8_t> &p_data);
static Vector<uint8_t> _png_lossless_pack(const Ref<Image> &p_image);
static const char *const _png_exts[] = { "png", nullptr };

static Error _png_save_resource(const Ref<Resource>& p_resource, const String& p_path, uint32_t p_flags);
static Error _png_save_image(const String& p_path, const Ref<Image>& p_img);
static Vector<uint8_t> _png_save_image_to_buffer(const Ref<Image>& p_img);

#ifdef ACCESSKIT_ENABLED

#include <accesskit.h>
#include "servers/display/display_server.hh"
#include "drivers/gles3/gles3_rasterizer.hh"
#include "drivers/d3d12/rendering_d3d12.hh"
#include "drivers/metal/rendering_metal.hh"
#include "drivers/vulkan/rendering_context_vulkan.hh"
#include "drivers/unix_and_audio_drivers.hh"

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
// Driver Type Registration
// ---------------------------------------------------------------------------

static Ref<ImageFormatLoader> image_loader_png;
static Ref<ResourceFormatSaver> resource_saver_png;

static RenderingContextDriver* _create_default_rendering_context() {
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
		rcd = memnew(RenderingContextDriverMetal);
		GODOT_CLANG_WARNING_POP
	}
#endif
	return rcd;
}

#if defined(D3D12_ENABLED)
static Ref<RenderingShaderContainer> _create_d3d12_shader_container(void* p_lib_d3d12) {
	return memnew(RenderingShaderContainerD3D12(p_lib_d3d12));
}
#endif

#if defined(METAL_ENABLED)
static Ref<RenderingShaderContainer> _create_metal_shader_container(bool p_export_mode, const void* p_device_profile) {
	GODOT_CLANG_WARNING_PUSH_AND_IGNORE("-Wunguarded-availability")
	Ref<RenderingShaderContainerMetal> result;
	result.instantiate();
	result->set_export_mode(p_export_mode);
	result->set_device_profile(static_cast<const MetalDeviceProfile*>(p_device_profile));
	return result;
	GODOT_CLANG_WARNING_POP
}
#endif

void register_core_driver_types() {
#ifdef ACCESSKIT_ENABLED
	AccessibilityServer::AccessibilityKitState::register_create_func();
#endif

#if defined(GLES3_ENABLED)
	RendererCompositor::make_gles3_current = &RasterizerGLES3::make_current;
#endif
	DisplayServer::create_default_rendering_context = &_create_default_rendering_context;
#if defined(D3D12_ENABLED)
	RenderingShaderContainerFormat::create_d3d12_container = &_create_d3d12_shader_container;
#endif
#if defined(METAL_ENABLED)
	RenderingShaderContainerFormat::create_metal_container = &_create_metal_shader_container;
#endif

	Image::_png_mem_loader_func = _png_load_mem;
	Image::_png_mem_unpacker_func = _png_unpack_mem;
	Image::png_unpacker = _png_lossless_unpack;
	Image::png_packer = _png_lossless_pack;
	image_loader_png = Ref<ImageFormatLoader>(memnew(ImageFormatLoader(_png_load_image, _png_exts)));
	ImageLoader::add_image_format_loader(image_loader_png);

	Image::save_png_func = &_png_save_image;
	Image::save_png_buffer_func = &_png_save_image_to_buffer;
	resource_saver_png = Ref<ResourceFormatSaver>(memnew(ResourceFormatSaver(_png_save_resource)));
	ResourceSaver::add_resource_format_saver(resource_saver_png);
}

void unregister_core_driver_types() {
	ImageLoader::remove_image_format_loader(image_loader_png);
	image_loader_png.unref();

	ResourceSaver::remove_resource_format_saver(resource_saver_png);
	resource_saver_png.unref();
}

void register_driver_types() {
}

void unregister_driver_types() {
}

// ---------------------------------------------------------------------------
// AccessKit Accessibility Driver (AccessibilityServer)
// ---------------------------------------------------------------------------

#ifdef ACCESSKIT_ENABLED

#include "servers/display/display_server.hh"
#include "drivers/gles3/gles3_rasterizer.hh"
#include "drivers/d3d12/rendering_d3d12.hh"
#include "drivers/metal/rendering_metal.hh"
#include "drivers/vulkan/rendering_context_vulkan.hh"
#include "drivers/unix_and_audio_drivers.hh"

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

// ---------------------------------------------------------------------------
// EGL Context Manager (EGLManager)
// ---------------------------------------------------------------------------

#ifdef EGL_ENABLED

#ifdef WINDOWS_ENABLED
#include "servers/display/display_server.hh"
#include "drivers/gles3/gles3_rasterizer.hh"
#include "drivers/d3d12/rendering_d3d12.hh"
#include "drivers/metal/rendering_metal.hh"
#include "drivers/vulkan/rendering_context_vulkan.hh"
#include "drivers/unix_and_audio_drivers.hh"
#endif

#if defined(EGL_STATIC)

#define GLAD_EGL_VERSION_1_5 true

#ifdef EGL_EXT_platform_base
#define GLAD_EGL_EXT_platform_base 1
#endif

#define KHRONOS_STATIC 1
extern "C" EGLAPI void EGLAPIENTRY eglSetBlobCacheFuncsANDROID(EGLDisplay dpy, EGLSetBlobFuncANDROID set, EGLGetBlobFuncANDROID get);
extern "C" EGLAPI EGLDisplay EGLAPIENTRY eglGetPlatformDisplayEXT(EGLenum platform, void *native_display, const EGLint *attrib_list);
#undef KHRONOS_STATIC

#endif // defined(EGL_STATIC)

#ifndef EGL_EXT_platform_base
#define GLAD_EGL_EXT_platform_base 0
#endif

#ifdef WINDOWS_ENABLED
// Unofficial ANGLE extension: EGL_ANGLE_surface_orientation
#ifndef EGL_OPTIMAL_SURFACE_ORIENTATION_ANGLE
#define EGL_OPTIMAL_SURFACE_ORIENTATION_ANGLE 0x33A7
#define EGL_SURFACE_ORIENTATION_ANGLE 0x33A8
#define EGL_SURFACE_ORIENTATION_INVERT_X_ANGLE 0x0001
#define EGL_SURFACE_ORIENTATION_INVERT_Y_ANGLE 0x0002
#endif
#endif

// Creates and caches a GLDisplay. Returns -1 on error.
int EGLManager::_get_gldisplay_id(void *p_display) {
	// Look for a cached GLDisplay.
	for (unsigned int i = 0; i < displays.size(); i++) {
		if (displays[i].display == p_display) {
			return i;
		}
	}

	// We didn't find any, so we'll have to create one, along with its own
	// EGLDisplay and EGLContext.
	GLDisplay new_gldisplay;
	new_gldisplay.display = p_display;

	if (GLAD_EGL_VERSION_1_5) {
		new_gldisplay.egl_display = eglGetPlatformDisplay(platform_extension_enum, new_gldisplay.display, (platform_display_attributes.size() > 0) ? platform_display_attributes.ptr() : nullptr);
	} else if (GLAD_EGL_EXT_platform_base) {
#ifdef EGL_EXT_platform_base
		Vector<EGLint> attribs;
		for (const EGLAttrib &attrib : platform_display_attributes) {
			attribs.push_back((EGLint)attrib);
		}

		new_gldisplay.egl_display = eglGetPlatformDisplayEXT(platform_extension_enum, new_gldisplay.display, (attribs.size() > 0) ? attribs.ptr() : nullptr);
#endif // EGL_EXT_platform_base
	} else {
		NativeDisplayType *native_display_type = (NativeDisplayType *)new_gldisplay.display;
		new_gldisplay.egl_display = eglGetDisplay(*native_display_type);
	}

	ERR_FAIL_COND_V(eglGetError() != EGL_SUCCESS, -1);

	ERR_FAIL_COND_V_MSG(new_gldisplay.egl_display == EGL_NO_DISPLAY, -1, "Can't create an EGL display.");

	if (!eglInitialize(new_gldisplay.egl_display, nullptr, nullptr)) {
		ERR_FAIL_V_MSG(-1, "Can't initialize an EGL display.");
	}

	if (!eglBindAPI(platform_api_enum)) {
		ERR_FAIL_V_MSG(-1, "OpenGL not supported.");
	}

	Error err = _gldisplay_create_context(new_gldisplay);

	if (err != OK) {
		eglTerminate(new_gldisplay.egl_display);
		ERR_FAIL_V(-1);
	}

#ifdef EGL_ANDROID_blob_cache
#if defined(EGL_STATIC)
	bool has_blob_cache = true;
#else
	bool has_blob_cache = (eglSetBlobCacheFuncsANDROID != nullptr);
#endif
	if (has_blob_cache && !shader_cache_dir.is_empty()) {
		eglSetBlobCacheFuncsANDROID(new_gldisplay.egl_display, &EGLManager::_set_cache, &EGLManager::_get_cache);
	}
#endif

#ifdef WINDOWS_ENABLED
	String client_extensions_string = eglQueryString(new_gldisplay.egl_display, EGL_EXTENSIONS);
	if (eglGetError() == EGL_SUCCESS) {
		Vector<String> egl_extensions = client_extensions_string.split(" ");

		if (egl_extensions.has("EGL_ANGLE_surface_orientation")) {
			new_gldisplay.has_EGL_ANGLE_surface_orientation = true;
			print_verbose("EGL: EGL_ANGLE_surface_orientation is supported.");
		}
	}
#endif

	displays.push_back(new_gldisplay);

	// Return the new GLDisplay's ID.
	return displays.size() - 1;
}

#ifdef EGL_ANDROID_blob_cache
String EGLManager::shader_cache_dir;

void EGLManager::_set_cache(const void *p_key, EGLsizeiANDROID p_key_size, const void *p_value, EGLsizeiANDROID p_value_size) {
	String name = CryptoCore::b64_encode_str((const uint8_t *)p_key, p_key_size).replace_char('/', '_');
	String path = shader_cache_dir.path_join(name) + ".cache";

	Error err = OK;
	Ref<FileAccess> file = FileAccess::open(path, FileAccess::WRITE, &err);
	if (err != OK) {
		return;
	}
	file->store_buffer((const uint8_t *)p_value, p_value_size);
}

EGLsizeiANDROID EGLManager::_get_cache(const void *p_key, EGLsizeiANDROID p_key_size, void *p_value, EGLsizeiANDROID p_value_size) {
	String name = CryptoCore::b64_encode_str((const uint8_t *)p_key, p_key_size).replace_char('/', '_');
	String path = shader_cache_dir.path_join(name) + ".cache";

	Error err = OK;
	Ref<FileAccess> file = FileAccess::open(path, FileAccess::READ, &err);
	if (err != OK) {
		return 0;
	}
	EGLsizeiANDROID len = file->get_length();
	if (len <= p_value_size) {
		file->get_buffer((uint8_t *)p_value, len);
	}
	return len;
}
#endif

Error EGLManager::_gldisplay_create_context(GLDisplay &p_gldisplay) {
	EGLint attribs[] = {
		EGL_RED_SIZE,
		1,
		EGL_BLUE_SIZE,
		1,
		EGL_GREEN_SIZE,
		1,
		EGL_DEPTH_SIZE,
		24,
		EGL_NONE,
	};

	EGLint attribs_layered[] = {
		EGL_RED_SIZE,
		8,
		EGL_GREEN_SIZE,
		8,
		EGL_GREEN_SIZE,
		8,
		EGL_ALPHA_SIZE,
		8,
		EGL_DEPTH_SIZE,
		24,
		EGL_NONE,
	};

	EGLint config_count = 0;

	if (OS::is_layered_allowed()) {
		eglChooseConfig(p_gldisplay.egl_display, attribs_layered, &p_gldisplay.egl_config, 1, &config_count);
	} else {
		eglChooseConfig(p_gldisplay.egl_display, attribs, &p_gldisplay.egl_config, 1, &config_count);
	}

	ERR_FAIL_COND_V(eglGetError() != EGL_SUCCESS, ERR_BUG);
	ERR_FAIL_COND_V(config_count == 0, ERR_UNCONFIGURED);

	p_gldisplay.egl_context = eglCreateContext(p_gldisplay.egl_display, p_gldisplay.egl_config, EGL_NO_CONTEXT, (platform_context_attribs.size() > 0) ? platform_context_attribs.ptr() : nullptr);
	ERR_FAIL_COND_V_MSG(p_gldisplay.egl_context == EGL_NO_CONTEXT, ERR_CANT_CREATE, vformat("Can't create an EGL context. Error code: %d", eglGetError()));

	return OK;
}

Error EGLManager::open_display(void *p_display) {
	int gldisplay_id = _get_gldisplay_id(p_display);
	if (gldisplay_id < 0) {
		return ERR_CANT_CREATE;
	} else {
		return OK;
	}
}

int EGLManager::display_get_native_visual_id(void *p_display) {
	int gldisplay_id = _get_gldisplay_id(p_display);
	ERR_FAIL_COND_V(gldisplay_id < 0, ERR_CANT_CREATE);

	GLDisplay gldisplay = displays[gldisplay_id];

	EGLint native_visual_id = -1;

	if (!eglGetConfigAttrib(gldisplay.egl_display, gldisplay.egl_config, EGL_NATIVE_VISUAL_ID, &native_visual_id)) {
		ERR_FAIL_V(-1);
	}

	return native_visual_id;
}

Error EGLManager::window_create(DisplayServerEnums::WindowID p_window_id, void *p_display, void *p_native_window, int p_width, int p_height) {
	int gldisplay_id = _get_gldisplay_id(p_display);
	ERR_FAIL_COND_V(gldisplay_id < 0, ERR_CANT_CREATE);

	GLDisplay &gldisplay = displays[gldisplay_id];

	// In order to ensure a fast lookup, make sure we got enough elements in the
	// windows local vector to use the window id as an index.
	if (p_window_id >= (int)windows.size()) {
		windows.resize(p_window_id + 1);
	}

	GLWindow &glwindow = windows[p_window_id];
	glwindow.gldisplay_id = gldisplay_id;

	Vector<EGLAttrib> egl_attribs;

#ifdef WINDOWS_ENABLED
	if (gldisplay.has_EGL_ANGLE_surface_orientation) {
		EGLint optimal_orientation;
		if (eglGetConfigAttrib(gldisplay.egl_display, gldisplay.egl_config, EGL_OPTIMAL_SURFACE_ORIENTATION_ANGLE, &optimal_orientation)) {
			// We only need to support inverting Y for optimizing ANGLE on D3D11.
			if (optimal_orientation & EGL_SURFACE_ORIENTATION_INVERT_Y_ANGLE && !(optimal_orientation & EGL_SURFACE_ORIENTATION_INVERT_X_ANGLE)) {
				egl_attribs.push_back(EGL_SURFACE_ORIENTATION_ANGLE);
				egl_attribs.push_back(EGL_SURFACE_ORIENTATION_INVERT_Y_ANGLE);
			}
		} else {
			ERR_PRINT(vformat("Failed to get EGL_OPTIMAL_SURFACE_ORIENTATION_ANGLE, error: 0x%08X", eglGetError()));
		}
	}

	if (!egl_attribs.is_empty()) {
		egl_attribs.push_back(EGL_NONE);
	}
#endif

	if (GLAD_EGL_VERSION_1_5) {
		glwindow.egl_surface = eglCreatePlatformWindowSurface(gldisplay.egl_display, gldisplay.egl_config, p_native_window, egl_attribs.ptr());
	} else {
		EGLNativeWindowType *native_window_type = (EGLNativeWindowType *)p_native_window;
		glwindow.egl_surface = eglCreateWindowSurface(gldisplay.egl_display, gldisplay.egl_config, *native_window_type, nullptr);
	}

	if (glwindow.egl_surface == EGL_NO_SURFACE) {
		return ERR_CANT_CREATE;
	}

	glwindow.initialized = true;

#ifdef WINDOWS_ENABLED
	if (gldisplay.has_EGL_ANGLE_surface_orientation) {
		EGLint orientation;
		if (eglQuerySurface(gldisplay.egl_display, glwindow.egl_surface, EGL_SURFACE_ORIENTATION_ANGLE, &orientation)) {
			if (orientation & EGL_SURFACE_ORIENTATION_INVERT_Y_ANGLE && !(orientation & EGL_SURFACE_ORIENTATION_INVERT_X_ANGLE)) {
				glwindow.flipped_y = true;
				print_verbose("EGL: Using optimal surface orientation: Invert Y");
			}
		} else {
			ERR_PRINT(vformat("Failed to get EGL_SURFACE_ORIENTATION_ANGLE, error: 0x%08X", eglGetError()));
		}
	}
#endif

	window_make_current(p_window_id);

	return OK;
}

void EGLManager::window_destroy(DisplayServerEnums::WindowID p_window_id) {
	ERR_FAIL_INDEX(p_window_id, (int)windows.size());

	GLWindow &glwindow = windows[p_window_id];

	if (!glwindow.initialized) {
		return;
	}

	glwindow.initialized = false;

	ERR_FAIL_INDEX(glwindow.gldisplay_id, (int)displays.size());
	GLDisplay &gldisplay = displays[glwindow.gldisplay_id];

	if (glwindow.egl_surface != EGL_NO_SURFACE) {
		eglDestroySurface(gldisplay.egl_display, glwindow.egl_surface);
		glwindow.egl_surface = nullptr;
	}
}

void EGLManager::release_current() {
	if (!current_window) {
		return;
	}

	GLDisplay &current_display = displays[current_window->gldisplay_id];

	eglMakeCurrent(current_display.egl_display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
}

void EGLManager::swap_buffers() {
	if (!current_window) {
		return;
	}

	if (!current_window->initialized) {
		WARN_PRINT("Current OpenGL window is uninitialized!");
		return;
	}

	GLDisplay &current_display = displays[current_window->gldisplay_id];

	eglSwapBuffers(current_display.egl_display, current_window->egl_surface);
}

void EGLManager::window_make_current(DisplayServerEnums::WindowID p_window_id) {
	if (p_window_id == DisplayServerEnums::INVALID_WINDOW_ID) {
		return;
	}

	GLWindow &glwindow = windows[p_window_id];

	if (&glwindow == current_window || !glwindow.initialized) {
		return;
	}

	current_window = &glwindow;

	GLDisplay &current_display = displays[current_window->gldisplay_id];

	eglMakeCurrent(current_display.egl_display, current_window->egl_surface, current_window->egl_surface, current_display.egl_context);

#ifdef WINDOWS_ENABLED
	RasterizerGLES3::set_screen_flipped_y(glwindow.flipped_y);
#endif
}

void EGLManager::set_use_vsync(bool p_use) {
	// We need an active window to get a display to set the vsync.
	if (!current_window) {
		return;
	}

	GLDisplay &disp = displays[current_window->gldisplay_id];

	int swap_interval = p_use ? 1 : 0;

	if (!eglSwapInterval(disp.egl_display, swap_interval)) {
		WARN_PRINT("Could not set V-Sync mode.");
	}

	use_vsync = p_use;
}

bool EGLManager::is_using_vsync() const {
	return use_vsync;
}

EGLContext EGLManager::get_context(DisplayServerEnums::WindowID p_window_id) {
	GLWindow &glwindow = windows[p_window_id];

	if (!glwindow.initialized) {
		return EGL_NO_CONTEXT;
	}

	GLDisplay &display = displays[glwindow.gldisplay_id];

	return display.egl_context;
}

EGLDisplay EGLManager::get_display(DisplayServerEnums::WindowID p_window_id) {
	GLWindow &glwindow = windows[p_window_id];

	if (!glwindow.initialized) {
		return EGL_NO_CONTEXT;
	}

	GLDisplay &display = displays[glwindow.gldisplay_id];

	return display.egl_display;
}

EGLConfig EGLManager::get_config(DisplayServerEnums::WindowID p_window_id) {
	GLWindow &glwindow = windows[p_window_id];

	if (!glwindow.initialized) {
		return nullptr;
	}

	GLDisplay &display = displays[glwindow.gldisplay_id];

	return display.egl_config;
}

Error EGLManager::initialize(void *p_native_display) {
#if defined(GLAD_ENABLED) && !defined(EGL_STATIC)
	// Loading EGL with a new display gets us just the bare minimum API. We'll then
	// have to temporarily get a proper display and reload EGL once again to
	// initialize everything else.
	if (!gladLoaderLoadEGL(EGL_NO_DISPLAY)) {
		ERR_FAIL_V_MSG(ERR_UNAVAILABLE, "Can't load EGL dynamic library.");
	}

	EGLDisplay tmp_display = EGL_NO_DISPLAY;

	if (GLAD_EGL_EXT_platform_base) {
#ifdef EGL_EXT_platform_base
		// eglGetPlatformDisplayEXT wants its attributes as EGLint.
		Vector<EGLint> attribs;
		for (const EGLAttrib &attrib : platform_display_attributes) {
			attribs.push_back((EGLint)attrib);
		}
		tmp_display = eglGetPlatformDisplayEXT(platform_extension_enum, p_native_display, attribs.ptr());
#endif // EGL_EXT_platform_base
	} else {
		WARN_PRINT("EGL: EGL_EXT_platform_base not found during init, using default platform.");
		EGLNativeDisplayType *native_display_type = (EGLNativeDisplayType *)p_native_display;
		tmp_display = eglGetDisplay(*native_display_type);
	}

	if (tmp_display == EGL_NO_DISPLAY) {
		eglTerminate(tmp_display);
		ERR_FAIL_V_MSG(ERR_UNAVAILABLE, "Can't get a valid initial EGL display.");
	}

	eglInitialize(tmp_display, nullptr, nullptr);

	int version = gladLoaderLoadEGL(tmp_display);
	if (!version) {
		eglTerminate(tmp_display);
		ERR_FAIL_V_MSG(ERR_UNAVAILABLE, "Can't load EGL dynamic library.");
	}

	int major = GLAD_VERSION_MAJOR(version);
	int minor = GLAD_VERSION_MINOR(version);

	print_verbose(vformat("Loaded EGL %d.%d", major, minor));

	ERR_FAIL_COND_V_MSG(!GLAD_EGL_VERSION_1_4, ERR_UNAVAILABLE, vformat("EGL version is too old! %d.%d < 1.4", major, minor));

	eglTerminate(tmp_display);
#endif

#ifdef EGL_ANDROID_blob_cache
	shader_cache_dir = Engine::get_shader_cache_path();
	if (shader_cache_dir.is_empty()) {
		shader_cache_dir = "user://";
	}
	Error err = OK;
	Ref<DirAccess> da = DirAccess::open(shader_cache_dir);
	if (da.is_null()) {
		ERR_PRINT("EGL: Can't create shader cache folder, no shader caching will happen: " + shader_cache_dir);
		shader_cache_dir = String();
	} else {
		err = da->change_dir(String("shader_cache").path_join("EGL"));
		if (err != OK) {
			err = da->make_dir_recursive(String("shader_cache").path_join("EGL"));
		}
		if (err != OK) {
			ERR_PRINT("EGL: Can't create shader cache folder, no shader caching will happen: " + shader_cache_dir);
			shader_cache_dir = String();
		} else {
			shader_cache_dir = shader_cache_dir.path_join(String("shader_cache").path_join("EGL"));
		}
	}
#endif

	String client_extensions_string = eglQueryString(EGL_NO_DISPLAY, EGL_EXTENSIONS);

	// If the above method fails, we don't support client extensions, so there's nothing to check.
	if (eglGetError() == EGL_SUCCESS) {
		const char *platform = platform_extension_name;
		if (!client_extensions_string.split(" ").has(platform)) {
			ERR_FAIL_V_MSG(ERR_UNAVAILABLE, vformat("EGL platform extension \"%s\" not found.", platform));
		}
	}

	return OK;
}

void EGLManager::window_resize(DisplayServerEnums::WindowID p_window_id, int p_width, int p_height) {
#if defined(WINDOWS_ENABLED) && defined(ANGLE_ENABLED)
	window_make_current(p_window_id);
	eglWaitNative(EGL_CORE_NATIVE_ENGINE);
#endif
}

EGLManager::EGLManager(const char *p_ext_name, EGLenum p_ext_enum, EGLenum p_api_enum, const Vector<EGLint> &p_attribs, const Vector<EGLAttrib> &p_display_attribs) :
		platform_extension_name(p_ext_name),
		platform_extension_enum(p_ext_enum),
		platform_api_enum(p_api_enum),
		platform_context_attribs(p_attribs),
		platform_display_attributes(p_display_attribs) {
}

EGLManager::~EGLManager() {
	for (unsigned int i = 0; i < displays.size(); i++) {
		eglTerminate(displays[i].egl_display);
	}
}

#endif // EGL_ENABLED

// ---------------------------------------------------------------------------
// PulseAudio Driver (AudioDriverPulseAudio)
// ---------------------------------------------------------------------------

#ifdef PULSEAUDIO_ENABLED

#ifdef ALSAMIDI_ENABLED
#ifdef SOWRAP_ENABLED
extern "C" {
extern int initialize_asound(int verbose);
}
#else
#include <alsa/asoundlib.h>
#endif
#endif

void AudioDriverPulseAudio::pa_state_cb(pa_context* c, void* userdata)
{
	AudioDriverPulseAudio* ad = static_cast<AudioDriverPulseAudio*>(userdata);

	switch (pa_context_get_state(c)) {
	case PA_CONTEXT_TERMINATED:
		print_verbose("PulseAudio: context terminated");
		ad->pa_ready = -1;
		break;
	case PA_CONTEXT_FAILED:
		print_verbose("PulseAudio: context failed");
		ad->pa_ready = -1;
		break;
	case PA_CONTEXT_READY:
		print_verbose("PulseAudio: context ready");
		ad->pa_ready = 1;
		break;
	default:
		print_verbose("PulseAudio: context other");
		// TODO: Check if we want to handle some of the other
		// PA context states like PA_CONTEXT_UNCONNECTED.
		break;
	}
}

void AudioDriverPulseAudio::pa_sink_info_cb(
	pa_context* c, const pa_sink_info* l, int eol, void* userdata)
{
	AudioDriverPulseAudio* ad = static_cast<AudioDriverPulseAudio*>(userdata);

	// If eol is set to a positive number, you're at the end of the list
	if (eol > 0) {
		return;
	}

	// If eol is set to a negative number there's an error.
	if (eol < 0) {
		ERR_PRINT("PulseAudio: sink info error: " + String(pa_strerror(pa_context_errno(c))));
		ad->pa_status--;
		return;
	}

	ad->pa_map = l->channel_map;
	ad->pa_status++;
}

void AudioDriverPulseAudio::pa_source_info_cb(
	pa_context* c, const pa_source_info* l, int eol, void* userdata)
{
	AudioDriverPulseAudio* ad = static_cast<AudioDriverPulseAudio*>(userdata);

	// If eol is set to a positive number, you're at the end of the list
	if (eol > 0) {
		return;
	}

	// If eol is set to a negative number there's an error.
	if (eol < 0) {
		ERR_PRINT("PulseAudio: sink info error: " + String(pa_strerror(pa_context_errno(c))));
		ad->pa_status--;
		return;
	}

	ad->pa_rec_map = l->channel_map;
	ad->pa_status++;
}

void AudioDriverPulseAudio::pa_server_info_cb(
	pa_context* c, const pa_server_info* i, void* userdata)
{
	ERR_FAIL_NULL_MSG(i, "PulseAudio server info is null.");
	AudioDriverPulseAudio* ad = static_cast<AudioDriverPulseAudio*>(userdata);

	ad->default_input_device = i->default_source_name;
	ad->default_output_device = i->default_sink_name;
	ad->pa_status++;
}

Error AudioDriverPulseAudio::detect_channels(bool input)
{
	pa_channel_map_init_stereo(input ? &pa_rec_map : &pa_map);

	String device = input ? input_device_name : output_device_name;
	if (device == "Default") {
		// Get the default output device name
		pa_status = 0;
		pa_operation* pa_op = pa_context_get_server_info(
			pa_ctx, &AudioDriverPulseAudio::pa_server_info_cb, (void*)this);
		if (pa_op) {
			while (pa_status == 0) {
				int ret = pa_mainloop_iterate(pa_ml, 1, nullptr);
				if (ret < 0) {
					ERR_PRINT("pa_mainloop_iterate error");
				}
			}

			pa_operation_unref(pa_op);
		}
		else {
			ERR_PRINT("pa_context_get_server_info error: " +
					  String(pa_strerror(pa_context_errno(pa_ctx))));
			return FAILED;
		}
	}

	if (device == "Default") {
		device = input ? default_input_device : default_output_device;
	}
	print_verbose("PulseAudio: Detecting channels for device: " + device);

	CharString device_utf8 = device.utf8();

	// Now using the device name get the amount of channels
	pa_status = 0;
	pa_operation* pa_op;
	if (input) {
		pa_op = pa_context_get_source_info_by_name(
			pa_ctx, device_utf8.get_data(), &AudioDriverPulseAudio::pa_source_info_cb, (void*)this);
	}
	else {
		pa_op = pa_context_get_sink_info_by_name(
			pa_ctx, device_utf8.get_data(), &AudioDriverPulseAudio::pa_sink_info_cb, (void*)this);
	}

	if (pa_op) {
		while (pa_status == 0) {
			int ret = pa_mainloop_iterate(pa_ml, 1, nullptr);
			if (ret < 0) {
				ERR_PRINT("pa_mainloop_iterate error");
			}
		}

		pa_operation_unref(pa_op);

		if (pa_status == -1) {
			return FAILED;
		}
	}
	else {
		if (input) {
			ERR_PRINT("pa_context_get_source_info_by_name error");
		}
		else {
			ERR_PRINT("pa_context_get_sink_info_by_name error");
		}
	}

	return OK;
}

Error AudioDriverPulseAudio::init_output_device()
{
	// If there is a specified output device, check that it is really present
	if (output_device_name != "Default") {
		PackedStringArray list = get_output_device_list();
		if (!list.has(output_device_name)) {
			output_device_name = "Default";
			new_output_device = "Default";
		}
	}

	// Detect the amount of channels PulseAudio is using
	// Note: If using an even amount of channels (2, 4, etc) channels and pa_map.channels will be
	// equal, if not then pa_map.channels will have the real amount of channels PulseAudio is using
	// and channels will have the amount of channels Godot is using (in this case it's
	// pa_map.channels + 1)
	Error err = detect_channels();
	if (err != OK) {
		// This most likely means there are no sinks.
		ERR_PRINT("PulseAudio: init_output_device failed to detect number of output channels");
		return err;
	}

	switch (pa_map.channels) {
	case 1: // Mono
	case 3: // Surround 2.1
	case 5: // Surround 5.0
	case 7: // Surround 7.0
		channels = pa_map.channels + 1;
		break;

	case 2: // Stereo
	case 4: // Surround 4.0
	case 6: // Surround 5.1
	case 8: // Surround 7.1
		channels = pa_map.channels;
		break;

	default:
		WARN_PRINT("PulseAudio: Unsupported number of output channels: " + itos(pa_map.channels));
		pa_channel_map_init_stereo(&pa_map);
		channels = 2;
		break;
	}

	int tmp_latency = Engine::get_audio_output_latency();
	buffer_frames = Math::closest_power_of_2(tmp_latency * mix_rate / 1000);
	pa_buffer_size = buffer_frames * pa_map.channels;

	print_verbose("PulseAudio: detected " + itos(pa_map.channels) + " output channels");
	print_verbose("PulseAudio: audio buffer frames: " + itos(buffer_frames) +
				  " calculated output latency: " + itos(buffer_frames * 1000 / mix_rate) + "ms");

	pa_sample_spec spec;
	spec.format = PA_SAMPLE_S16LE;
	spec.channels = pa_map.channels;
	spec.rate = mix_rate;
	pa_map.map[0] = PA_CHANNEL_POSITION_FRONT_LEFT;
	pa_map.map[1] = PA_CHANNEL_POSITION_FRONT_RIGHT;
	pa_map.map[2] = PA_CHANNEL_POSITION_FRONT_CENTER;
	pa_map.map[3] = PA_CHANNEL_POSITION_LFE;
	pa_map.map[4] = PA_CHANNEL_POSITION_REAR_LEFT;
	pa_map.map[5] = PA_CHANNEL_POSITION_REAR_RIGHT;
	pa_map.map[6] = PA_CHANNEL_POSITION_SIDE_LEFT;
	pa_map.map[7] = PA_CHANNEL_POSITION_SIDE_RIGHT;

	pa_str = pa_stream_new(pa_ctx, "Sound", &spec, &pa_map);
	if (pa_str == nullptr) {
		ERR_PRINT(
			"PulseAudio: pa_stream_new error: " + String(pa_strerror(pa_context_errno(pa_ctx))));
		ERR_FAIL_V(ERR_CANT_OPEN);
	}

	pa_buffer_attr attr;
	// set to appropriate buffer length (in bytes) from global settings
	// Note: PulseAudio defaults to 4 fragments, which means that the actual
	// latency is tlength / fragments. It seems that the PulseAudio has no way
	// to get the fragments number so we're hardcoding this to the default of 4
	const int fragments = 4;
	attr.tlength = pa_buffer_size * sizeof(int16_t) * fragments;
	// set them to be automatically chosen
	attr.prebuf = (uint32_t)-1;
	attr.maxlength = (uint32_t)-1;
	attr.minreq = (uint32_t)-1;

	CharString output_device_name_nondefault =
		output_device_name == "Default" ? CharString() : output_device_name.utf8();
	const char* dev = output_device_name_nondefault.ptr(); // nullptr on CharString()

	pa_stream_flags flags = pa_stream_flags(
		PA_STREAM_INTERPOLATE_TIMING | PA_STREAM_ADJUST_LATENCY | PA_STREAM_AUTO_TIMING_UPDATE);
	int error_code = pa_stream_connect_playback(pa_str, dev, &attr, flags, nullptr, nullptr);
	ERR_FAIL_COND_V(error_code < 0, ERR_CANT_OPEN);

	samples_in.resize(buffer_frames * channels);
	samples_out.resize(pa_buffer_size);

	// Reset audio input to keep synchronization.
	input_position = 0;
	input_size = 0;

	return OK;
}

Error AudioDriverPulseAudio::init()
{
#ifdef SOWRAP_ENABLED
#ifdef DEBUG_ENABLED
	int dylibloader_verbose = 1;
#else
	int dylibloader_verbose = 0;
#endif
#ifdef ALSAMIDI_ENABLED
	// If using PulseAudio with ALSA MIDI, we need to initialize ALSA as well
	initialize_asound(dylibloader_verbose);
#endif
	if (initialize_pulse(dylibloader_verbose)) {
		return ERR_CANT_OPEN;
	}
#endif
	bool ver_ok = false;
	String version = String::utf8(pa_get_library_version());
	Vector<String> ver_parts = version.split(".");
	if (ver_parts.size() >= 2) {
		ver_ok = (ver_parts[0].to_int() >= 8); // 8.0.0
	}
	print_verbose(vformat("PulseAudio %s detected.", version));
	if (!ver_ok) {
		print_verbose("Unsupported PulseAudio library version!");
		return ERR_CANT_OPEN;
	}

	active.clear();
	exit_thread.clear();

	mix_rate = _get_configured_mix_rate();

	pa_ml = pa_mainloop_new();
	ERR_FAIL_NULL_V(pa_ml, ERR_CANT_OPEN);

	String context_name;
	if (Engine::is_editor_hint()) {
		context_name = VLTR_VERSION_NAME " Editor";
	}
	else {
		if (context_name.is_empty()) {
			context_name = VLTR_VERSION_NAME " Project";
		}
	}

	pa_ctx = pa_context_new(pa_mainloop_get_api(pa_ml), context_name.utf8().ptr());
	ERR_FAIL_NULL_V(pa_ctx, ERR_CANT_OPEN);

	pa_ready = 0;
	pa_context_set_state_callback(pa_ctx, pa_state_cb, (void*)this);

	int ret = pa_context_connect(pa_ctx, nullptr, PA_CONTEXT_NOFLAGS, nullptr);
	if (ret < 0) {
		if (pa_ctx) {
			pa_context_unref(pa_ctx);
			pa_ctx = nullptr;
		}

		if (pa_ml) {
			pa_mainloop_free(pa_ml);
			pa_ml = nullptr;
		}

		return ERR_CANT_OPEN;
	}

	while (pa_ready == 0) {
		ret = pa_mainloop_iterate(pa_ml, 1, nullptr);
		if (ret < 0) {
			ERR_PRINT("pa_mainloop_iterate error");
		}
	}

	if (pa_ready < 0) {
		if (pa_ctx) {
			pa_context_disconnect(pa_ctx);
			pa_context_unref(pa_ctx);
			pa_ctx = nullptr;
		}

		if (pa_ml) {
			pa_mainloop_free(pa_ml);
			pa_ml = nullptr;
		}

		return ERR_CANT_OPEN;
	}

	init_output_device();
	thread.start(AudioDriverPulseAudio::thread_func, this);

	return OK;
}

float AudioDriverPulseAudio::get_latency()
{
	lock();

	if (pa_str == nullptr) {
		unlock();
		return 0;
	}

	pa_usec_t pa_lat = 0;
	if (pa_stream_get_state(pa_str) == PA_STREAM_READY) {
		int negative = 0;

		if (pa_stream_get_latency(pa_str, &pa_lat, &negative) >= 0) {
			if (negative) {
				pa_lat = 0;
			}
		}
	}

	if (pa_lat > 0) {
		latency = double(pa_lat) / 1000000.0;
	}

	unlock();
	return latency;
}

void AudioDriverPulseAudio::thread_func(void* p_udata)
{
	AudioDriverPulseAudio* ad = static_cast<AudioDriverPulseAudio*>(p_udata);
	unsigned int write_ofs = 0;
	size_t avail_bytes = 0;
	uint64_t default_device_msec = OS::get_ticks_msec();
	int last_reported_errno = PA_OK;

	while (!ad->exit_thread.is_set()) {
		size_t read_bytes = 0;
		size_t written_bytes = 0;

		if (avail_bytes == 0) {
			ad->lock();
			ad->start_counting_ticks();

			if (!ad->active.is_set()) {
				ad->samples_out.fill(0);
			}
			else {
				ad->audio_server_process(ad->buffer_frames, ad->samples_in.ptrw());

				int16_t* out_ptr = ad->samples_out.ptrw();

				if (ad->channels == ad->pa_map.channels) {
					for (unsigned int i = 0; i < ad->pa_buffer_size; i++) {
						out_ptr[i] = ad->samples_in[i] >> 16;
					}
				}
				else {
					// Uneven amount of channels
					unsigned int in_idx = 0;
					unsigned int out_idx = 0;

					for (unsigned int i = 0; i < ad->buffer_frames; i++) {
						for (int j = 0; j < ad->pa_map.channels - 1; j++) {
							out_ptr[out_idx++] = ad->samples_in[in_idx++] >> 16;
						}
						uint32_t l = ad->samples_in[in_idx++] >> 16;
						uint32_t r = ad->samples_in[in_idx++] >> 16;
						out_ptr[out_idx++] = (l + r) / 2;
					}
				}
			}

			avail_bytes = ad->pa_buffer_size * sizeof(int16_t);
			write_ofs = 0;
			ad->stop_counting_ticks();
			ad->unlock();
		}

		ad->lock();
		ad->start_counting_ticks();

		int ret;
		do {
			ret = pa_mainloop_iterate(ad->pa_ml, 0, nullptr);
		} while (ret > 0);

		if (avail_bytes > 0 && pa_stream_get_state(ad->pa_str) == PA_STREAM_READY) {
			size_t bytes = pa_stream_writable_size(ad->pa_str);
			if (bytes > 0) {
				size_t bytes_to_write = MIN(bytes, avail_bytes);
				const void* ptr = ad->samples_out.ptr();
				ret = pa_stream_write(ad->pa_str, (char*)ptr + write_ofs, bytes_to_write, nullptr,
					0LL, PA_SEEK_RELATIVE);
				if (ret != 0) {
					ERR_PRINT("PulseAudio: pa_stream_write error: " + String(pa_strerror(ret)));
				}
				else {
					avail_bytes -= bytes_to_write;
					write_ofs += bytes_to_write;
					written_bytes += bytes_to_write;
				}
			}
		}

		// User selected a new output device, finish the current one so we'll init the new output
		// device
		if (ad->output_device_name != ad->new_output_device) {
			ad->output_device_name = ad->new_output_device;
			ad->finish_output_device();

			Error err = ad->init_output_device();
			if (err != OK) {
				ERR_PRINT("PulseAudio: init_output_device error");
				ad->output_device_name = "Default";
				ad->new_output_device = "Default";

				err = ad->init_output_device();
				if (err != OK) {
					ad->active.clear();
					ad->exit_thread.set();
					break;
				}
			}

			avail_bytes = 0;
			write_ofs = 0;
		}

		// If we're using the default output device, check that the current output device is still
		// the default
		if (ad->output_device_name == "Default") {
			uint64_t msec = OS::get_ticks_msec();
			if (msec > (default_device_msec + 1000)) {
				String old_default_device = ad->default_output_device;

				default_device_msec = msec;

				ad->pa_status = 0;
				pa_operation* pa_op = pa_context_get_server_info(
					ad->pa_ctx, &AudioDriverPulseAudio::pa_server_info_cb, (void*)ad);
				if (pa_op) {
					while (ad->pa_status == 0) {
						ret = pa_mainloop_iterate(ad->pa_ml, 1, nullptr);
						if (ret < 0) {
							ERR_PRINT("pa_mainloop_iterate error");
						}
					}

					pa_operation_unref(pa_op);
				}
				else {
					int pa_errno = pa_context_errno(ad->pa_ctx);
					if (pa_errno != last_reported_errno) {
						last_reported_errno = pa_errno;
						ERR_PRINT(
							"pa_context_get_server_info error: " + String(pa_strerror(pa_errno)));
					}
				}

				if (old_default_device != ad->default_output_device) {
					ad->finish_output_device();

					Error err = ad->init_output_device();
					if (err != OK) {
						ERR_PRINT("PulseAudio: init_output_device error");
						ad->active.clear();
						ad->exit_thread.set();
						break;
					}

					avail_bytes = 0;
					write_ofs = 0;
				}
			}
		}

		if (ad->pa_rec_str && pa_stream_get_state(ad->pa_rec_str) == PA_STREAM_READY) {
			size_t bytes = pa_stream_readable_size(ad->pa_rec_str);
			if (bytes > 0) {
				const void* ptr = nullptr;
				size_t maxbytes = ad->input_buffer.size() * sizeof(int16_t);

				bytes = MIN(bytes, maxbytes);
				ret = pa_stream_peek(ad->pa_rec_str, &ptr, &bytes);
				if (ret != 0) {
					ERR_PRINT("pa_stream_peek error");
				}
				else {
					int16_t* srcptr = (int16_t*)ptr;
					for (size_t i = bytes >> 1; i > 0; i--) {
						int32_t sample = int32_t(*srcptr++) << 16;
						ad->input_buffer_write(sample);

						if (ad->pa_rec_map.channels == 1) {
							// In case input device is single channel convert it to Stereo
							ad->input_buffer_write(sample);
						}
					}

					read_bytes += bytes;
					ret = pa_stream_drop(ad->pa_rec_str);
					if (ret != 0) {
						ERR_PRINT("pa_stream_drop error");
					}
				}
			}

			// User selected a new input device, finish the current one so we'll init the new input
			// device (If `AudioServer.set_input_device()` did not set the value when the microphone
			// was running,
			//  this section with its problematic error handling could be deleted.)
			if (ad->input_device_name != ad->new_input_device) {
				ad->input_device_name = ad->new_input_device;
				ad->finish_input_device();

				Error err = ad->init_input_device();
				if (err != OK) {
					ERR_PRINT("PulseAudio: init_input_device error");
					ad->input_device_name = "Default";
					ad->new_input_device = "Default";

					err = ad->init_input_device();
					if (err != OK) {
						ad->active.clear();
						ad->exit_thread.set();
						break;
					}
				}
			}
		}

		ad->stop_counting_ticks();
		ad->unlock();

		// Let the thread rest a while if we haven't read or write anything
		if (written_bytes == 0 && read_bytes == 0) {
			OS::delay_usec(1000);
		}
	}
}

void AudioDriverPulseAudio::start() { active.set(); }

int AudioDriverPulseAudio::get_mix_rate() const { return mix_rate; }

AudioDriver::SpeakerMode AudioDriverPulseAudio::get_speaker_mode() const
{
	return get_speaker_mode_by_total_channels(channels);
}

void AudioDriverPulseAudio::pa_sinklist_cb(
	pa_context* c, const pa_sink_info* l, int eol, void* userdata)
{
	AudioDriverPulseAudio* ad = static_cast<AudioDriverPulseAudio*>(userdata);

	// If eol is set to a positive number, you're at the end of the list
	if (eol > 0) {
		return;
	}

	ad->pa_devices.push_back(l->name);
	ad->pa_status++;
}

PackedStringArray AudioDriverPulseAudio::get_output_device_list()
{
	pa_devices.clear();
	pa_devices.push_back("Default");

	if (pa_ctx == nullptr) {
		return pa_devices;
	}

	lock();

	// Get the output device list
	pa_status = 0;
	pa_operation* pa_op = pa_context_get_sink_info_list(pa_ctx, pa_sinklist_cb, (void*)this);
	if (pa_op) {
		while (pa_status == 0) {
			int ret = pa_mainloop_iterate(pa_ml, 1, nullptr);
			if (ret < 0) {
				ERR_PRINT("pa_mainloop_iterate error");
			}
		}

		pa_operation_unref(pa_op);
	}
	else {
		ERR_PRINT("pa_context_get_server_info error");
	}

	unlock();

	return pa_devices;
}

String AudioDriverPulseAudio::get_output_device() { return output_device_name; }

void AudioDriverPulseAudio::set_output_device(const String& p_name)
{
	lock();
	new_output_device = p_name;
	unlock();
}

void AudioDriverPulseAudio::lock() { mutex.lock(); }

void AudioDriverPulseAudio::unlock() { mutex.unlock(); }

void AudioDriverPulseAudio::finish_output_device()
{
	if (pa_str) {
		pa_stream_disconnect(pa_str);
		pa_stream_unref(pa_str);
		pa_str = nullptr;
	}
}

void AudioDriverPulseAudio::finish()
{
	if (!thread.is_started()) {
		return;
	}

	exit_thread.set();
	if (thread.is_started()) {
		thread.wait_to_finish();
	}

	finish_output_device();

	if (pa_ctx) {
		pa_context_disconnect(pa_ctx);
		pa_context_unref(pa_ctx);
		pa_ctx = nullptr;
	}

	if (pa_ml) {
		pa_mainloop_free(pa_ml);
		pa_ml = nullptr;
	}
}

Error AudioDriverPulseAudio::init_input_device()
{
	if (pa_rec_str) {
		return ERR_ALREADY_IN_USE;
	}

	// If there is a specified input device, check that it is really present
	if (input_device_name != "Default") {
		PackedStringArray list = get_input_device_list();
		if (!list.has(input_device_name)) {
			input_device_name = "Default";
			new_input_device = "Default";
		}
	}

	detect_channels(true);
	switch (pa_rec_map.channels) {
	case 1: // Mono
	case 2: // Stereo
		break;

	default:
		WARN_PRINT(
			"PulseAudio: Unsupported number of input channels: " + itos(pa_rec_map.channels));
		pa_channel_map_init_stereo(&pa_rec_map);
		break;
	}

	print_verbose("PulseAudio: detected " + itos(pa_rec_map.channels) + " input channels");

	pa_sample_spec spec;

	spec.format = PA_SAMPLE_S16LE;
	spec.channels = pa_rec_map.channels;
	spec.rate = mix_rate;

	int input_latency = 30;
	int input_buffer_frames = Math::closest_power_of_2(input_latency * mix_rate / 1000);
	int input_buffer_size = input_buffer_frames * spec.channels;

	pa_buffer_attr attr = {};
	attr.maxlength = (uint32_t)-1;
	attr.fragsize = input_buffer_size * sizeof(int16_t);

	pa_rec_str = pa_stream_new(pa_ctx, "Record", &spec, &pa_rec_map);
	if (pa_rec_str == nullptr) {
		ERR_PRINT(
			"PulseAudio: pa_stream_new error: " + String(pa_strerror(pa_context_errno(pa_ctx))));
		ERR_FAIL_V(ERR_CANT_OPEN);
	}

	CharString output_device_name_nondefault =
		output_device_name == "Default" ? CharString() : output_device_name.utf8();
	const char* dev = output_device_name_nondefault.ptr(); // nullptr on CharString()

	pa_stream_flags flags = pa_stream_flags(
		PA_STREAM_INTERPOLATE_TIMING | PA_STREAM_ADJUST_LATENCY | PA_STREAM_AUTO_TIMING_UPDATE);
	int error_code = pa_stream_connect_record(pa_rec_str, dev, &attr, flags);
	if (error_code < 0) {
		ERR_PRINT("PulseAudio: pa_stream_connect_record error: " + String(pa_strerror(error_code)));
		ERR_FAIL_V(ERR_CANT_OPEN);
	}

	input_buffer_init(input_buffer_frames);

	print_verbose("PulseAudio: detected " + itos(pa_rec_map.channels) + " input channels");
	print_verbose("PulseAudio: input buffer frames: " + itos(input_buffer_frames) +
				  " calculated latency: " + itos(input_buffer_frames * 1000 / mix_rate) + "ms");

	return OK;
}

void AudioDriverPulseAudio::finish_input_device()
{
	if (pa_rec_str) {
		int ret = pa_stream_disconnect(pa_rec_str);
		if (ret != 0) {
			ERR_PRINT("PulseAudio: pa_stream_disconnect error: " + String(pa_strerror(ret)));
		}
		pa_stream_unref(pa_rec_str);
		pa_rec_str = nullptr;
	}
}

Error AudioDriverPulseAudio::input_start()
{
	lock();
	Error err = init_input_device();
	unlock();

	return err;
}

Error AudioDriverPulseAudio::input_stop()
{
	lock();
	finish_input_device();
	unlock();

	return OK;
}

void AudioDriverPulseAudio::pa_sourcelist_cb(
	pa_context* c, const pa_source_info* l, int eol, void* userdata)
{
	AudioDriverPulseAudio* ad = static_cast<AudioDriverPulseAudio*>(userdata);

	// If eol is set to a positive number, you're at the end of the list
	if (eol > 0) {
		return;
	}

	if (l->monitor_of_sink == PA_INVALID_INDEX) {
		ad->pa_rec_devices.push_back(l->name);
	}

	ad->pa_status++;
}

PackedStringArray AudioDriverPulseAudio::get_input_device_list()
{
	pa_rec_devices.clear();
	pa_rec_devices.push_back("Default");

	if (pa_ctx == nullptr) {
		return pa_rec_devices;
	}

	lock();

	// Get the device list
	pa_status = 0;
	pa_operation* pa_op = pa_context_get_source_info_list(pa_ctx, pa_sourcelist_cb, (void*)this);
	if (pa_op) {
		while (pa_status == 0) {
			int ret = pa_mainloop_iterate(pa_ml, 1, nullptr);
			if (ret < 0) {
				ERR_PRINT("pa_mainloop_iterate error");
			}
		}

		pa_operation_unref(pa_op);
	}
	else {
		ERR_PRINT("pa_context_get_server_info error");
	}

	unlock();

	return pa_rec_devices;
}

String AudioDriverPulseAudio::get_input_device()
{
	lock();
	String name = input_device_name;
	unlock();

	return name;
}

void AudioDriverPulseAudio::set_input_device(const String& p_name)
{
	lock();
	new_input_device = p_name;
	unlock();
}

AudioDriverPulseAudio::AudioDriverPulseAudio()
{
	samples_in.clear();
	samples_out.clear();
}

#endif // PULSEAUDIO_ENABLED

// ---------------------------------------------------------------------------
// Windows FileAccess (FileAccessWindows)
// ---------------------------------------------------------------------------

#ifdef WINDOWS_ENABLED

#include <io.h>
#include <share.h> // _SH_DENYNO
#include <shlwapi.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <tchar.h>

#include <cerrno>
#include <cwchar>

#ifdef _MSC_VER
#define S_ISREG(m) ((m) & _S_IFREG)
#endif

void FileAccessWindows::check_errors(bool p_write) const {
	ERR_FAIL_NULL(f);

	last_error = OK;
	if (ferror(f)) {
		if (p_write) {
			last_error = ERR_FILE_CANT_WRITE;
		} else {
			last_error = ERR_FILE_CANT_READ;
		}
	}
	if (!p_write && feof(f)) {
		last_error = ERR_FILE_EOF;
	}
}

bool FileAccessWindows::is_path_invalid(const String &p_path) {
	// Check for invalid operating system file.
	String fname = p_path.get_file().to_lower();
	if (fname.ends_with(".") || fname.ends_with(" ")) {
		return true;
	}

	int dot = fname.find_char('.');
	if (dot != -1) {
		fname = fname.substr(0, dot);
	}
	return invalid_files.has(fname);
}

String FileAccessWindows::fix_path(const String &p_path) const {
	String r_path = FileAccess::fix_path(p_path);

	if (r_path.is_relative_path()) {
		Char16String current_dir_name;
		size_t str_len = GetCurrentDirectoryW(0, nullptr);
		current_dir_name.resize_uninitialized(str_len + 1);
		GetCurrentDirectoryW(current_dir_name.size(), (LPWSTR)current_dir_name.ptrw());
		r_path = String::utf16((const char16_t *)current_dir_name.get_data()).trim_prefix(R"(\\?\)").replace_char('\\', '/').path_join(r_path);
	}
	r_path = r_path.simplify_path();
	r_path = r_path.replace_char('/', '\\');
	if (!r_path.is_network_share_path() && !r_path.begins_with(R"(\\?\)")) {
		r_path = R"(\\?\)" + r_path;
	}
	return r_path;
}

Error FileAccessWindows::open_internal(const String &p_path, int p_mode_flags) {
	if (is_path_invalid(p_path)) {
#ifdef DEBUG_ENABLED
		if (p_mode_flags != READ) {
			WARN_PRINT("The path :" + p_path + " is a reserved Windows system pipe, so it can't be used for creating files.");
		}
#endif
		return ERR_INVALID_PARAMETER;
	}

	_close();

	path_src = p_path;
	path = fix_path(p_path);

	const WCHAR *mode_string;

	if (p_mode_flags == READ) {
		mode_string = L"rb";
	} else if (p_mode_flags == WRITE) {
		mode_string = L"wb";
	} else if (p_mode_flags == READ_WRITE) {
		mode_string = L"rb+";
	} else if (p_mode_flags == WRITE_READ) {
		mode_string = L"wb+";
	} else {
		return ERR_INVALID_PARAMETER;
	}

	if (path.ends_with(":\\") || path.ends_with(":")) {
		return ERR_FILE_CANT_OPEN;
	}
	DWORD file_attr = GetFileAttributesW((LPCWSTR)(path.utf16().get_data()));
	if (file_attr != INVALID_FILE_ATTRIBUTES && (file_attr & FILE_ATTRIBUTE_DIRECTORY)) {
		return ERR_FILE_CANT_OPEN;
	}

#ifdef TOOLS_ENABLED
	// Windows is case insensitive in the default configuration, but other platforms can be sensitive to it
	// To ease cross-platform development, we issue a warning if users try to access
	// a file using the wrong case (which *works* on Windows, but won't on other
	// platforms), we only check for relative paths, or paths in res:// or user://,
	// other paths aren't likely to be portable anyway.
	if (p_mode_flags == READ && (p_path.is_relative_path() || get_access_type() != ACCESS_FILESYSTEM)) {
		String base_path = FileAccess::fix_path(p_path);
		String working_path;
		String proper_path;

		if (get_access_type() == ACCESS_RESOURCES) {
			if (ProjectSettings::is_initialized()) {
				working_path = ProjectSettings::get_resource_path();
				if (!working_path.is_empty()) {
					base_path = working_path.path_to_file(base_path);
				}
			}
			proper_path = "res://";
		} else if (get_access_type() == ACCESS_USERDATA) {
			working_path = OS::get_user_data_dir();
			if (!working_path.is_empty()) {
				base_path = working_path.path_to_file(base_path);
			}
			proper_path = "user://";
		}
		working_path = fix_path(working_path);

		WIN32_FIND_DATAW d;
		Vector<String> parts = base_path.simplify_path().split("/");

		bool mismatch = false;

		for (const String &part : parts) {
			working_path = working_path + "\\" + part;

			HANDLE fnd = FindFirstFileW((LPCWSTR)(working_path.utf16().get_data()), &d);
			if (fnd == INVALID_HANDLE_VALUE) {
				mismatch = false;
				break;
			}

			const String fname = String::utf16((const char16_t *)(d.cFileName));

			FindClose(fnd);

			if (!mismatch) {
				mismatch = (part != fname && part.findn(fname) == 0);
			}

			proper_path = proper_path.path_join(fname);
		}

		if (mismatch) {
			WARN_PRINT("Case mismatch opening requested file '" + p_path + "', stored as '" + proper_path + "' in the filesystem. This file will not open when exported to other case-sensitive platforms.");
		}
	}
#endif

	if (is_backup_save_enabled() && p_mode_flags == WRITE) {
		save_path = path;
		// Create a temporary file in the same directory as the target file.
		// Note: do not use GetTempFileNameW, it's not long path aware!
		String tmpfile;
		uint64_t id = OS::get_ticks_usec();
		while (true) {
			tmpfile = path + itos(id++) + ".tmp";
			HANDLE handle = CreateFileW((LPCWSTR)tmpfile.utf16().get_data(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
			if (handle != INVALID_HANDLE_VALUE) {
				CloseHandle(handle);
				break;
			}
			if (GetLastError() != ERROR_FILE_EXISTS && GetLastError() != ERROR_SHARING_VIOLATION) {
				last_error = ERR_FILE_CANT_WRITE;
				return FAILED;
			}
		}
		path = tmpfile;
	}

	f = _wfsopen((LPCWSTR)(path.utf16().get_data()), mode_string, is_backup_save_enabled() ? ((p_mode_flags == READ) ? _SH_DENYWR : _SH_DENYRW) : _SH_DENYNO);

	if (f == nullptr) {
		switch (errno) {
			case ENOENT: {
				last_error = ERR_FILE_NOT_FOUND;
			} break;
			default: {
				last_error = ERR_FILE_CANT_OPEN;
			} break;
		}
		return last_error;
	} else {
		last_error = OK;
		flags = p_mode_flags;
		return OK;
	}
}

void FileAccessWindows::_close() {
	if (!f) {
		return;
	}

	fclose(f);
	f = nullptr;

	if (!save_path.is_empty()) {
		// This workaround of trying multiple times is added to deal with paranoid Windows
		// antiviruses that love reading just written files even if they are not executable, thus
		// locking the file and preventing renaming from happening.

		bool rename_error = true;
		const Char16String &path_utf16 = path.utf16();
		const Char16String &save_path_utf16 = save_path.utf16();
		for (int i = 0; i < 1000; i++) {
			if (ReplaceFileW((LPCWSTR)(save_path_utf16.get_data()), (LPCWSTR)(path_utf16.get_data()), nullptr, REPLACEFILE_IGNORE_MERGE_ERRORS | REPLACEFILE_IGNORE_ACL_ERRORS, nullptr, nullptr)) {
				rename_error = false;
			} else {
				// Either the target exists and is locked (temporarily, hopefully)
				// or it doesn't exist; let's assume the latter before re-trying.
				rename_error = MoveFileW((LPCWSTR)(path_utf16.get_data()), (LPCWSTR)(save_path_utf16.get_data())) == 0;
			}

			if (!rename_error) {
				break;
			}

			OS::delay_usec(1000);
		}

		if (rename_error) {
			if (close_fail_notify) {
				close_fail_notify(save_path);
			}
		}

		save_path = "";

		ERR_FAIL_COND_MSG(rename_error, "Safe save failed. This may be a permissions problem, but also may happen because you are running a paranoid antivirus. If this is the case, please switch to Windows Defender or disable the 'safe save' option in editor settings. This makes it work, but increases the risk of file corruption in a crash.");
	}
}

String FileAccessWindows::get_path() const {
	return path_src;
}

String FileAccessWindows::get_path_absolute() const {
	return path.trim_prefix(R"(\\?\)").replace_char('\\', '/');
}

bool FileAccessWindows::is_open() const {
	return (f != nullptr);
}

void FileAccessWindows::seek(uint64_t p_position) {
	ERR_FAIL_NULL(f);

	if (_fseeki64(f, p_position, SEEK_SET)) {
		check_errors();
	}
	prev_op = 0;
}

void FileAccessWindows::seek_end(int64_t p_position) {
	ERR_FAIL_NULL(f);

	if (_fseeki64(f, p_position, SEEK_END)) {
		check_errors();
	}
	prev_op = 0;
}

uint64_t FileAccessWindows::get_position() const {
	ERR_FAIL_NULL_V_MSG(f, 0, "File must be opened before use.");

	int64_t aux_position = _ftelli64(f);
	if (aux_position < 0) {
		check_errors();
	}
	return aux_position;
}

uint64_t FileAccessWindows::get_length() const {
	ERR_FAIL_NULL_V(f, 0);

	uint64_t pos = get_position();
	_fseeki64(f, 0, SEEK_END);
	uint64_t size = get_position();
	_fseeki64(f, pos, SEEK_SET);

	return size;
}

bool FileAccessWindows::eof_reached() const {
	return feof(f);
}

uint64_t FileAccessWindows::get_buffer(uint8_t *p_dst, uint64_t p_length) const {
	ERR_FAIL_NULL_V(f, -1);
	ERR_FAIL_COND_V(!p_dst && p_length > 0, -1);

	if (flags == READ_WRITE || flags == WRITE_READ) {
		if (prev_op == WRITE) {
			fflush(f);
		}
		prev_op = READ;
	}

	uint64_t read = fread(p_dst, 1, p_length, f);
	check_errors();

	return read;
}

Error FileAccessWindows::get_error() const {
	return last_error;
}

Error FileAccessWindows::resize(int64_t p_length) {
	ERR_FAIL_NULL_V_MSG(f, FAILED, "File must be opened before use.");
	errno_t res = _chsize_s(_fileno(f), p_length);
	switch (res) {
		case 0:
			return OK;
		case EACCES:
		case EBADF:
			return ERR_FILE_CANT_OPEN;
		case ENOSPC:
			return ERR_OUT_OF_MEMORY;
		case EINVAL:
			return ERR_INVALID_PARAMETER;
		default:
			return FAILED;
	}
}

void FileAccessWindows::flush() {
	ERR_FAIL_NULL(f);

	fflush(f);
	if (prev_op == WRITE) {
		prev_op = 0;
	}
}

bool FileAccessWindows::store_buffer(const uint8_t *p_src, uint64_t p_length) {
	ERR_FAIL_NULL_V(f, false);
	ERR_FAIL_COND_V(!p_src && p_length > 0, false);

	if (flags == READ_WRITE || flags == WRITE_READ) {
		if (prev_op == READ) {
			if (last_error != ERR_FILE_EOF) {
				fseek(f, 0, SEEK_CUR);
			}
		}
		prev_op = WRITE;
	}

	bool res = fwrite(p_src, 1, p_length, f) == (size_t)p_length;
	check_errors(true);
	return res;
}

bool FileAccessWindows::file_exists(const String &p_name) {
	if (is_path_invalid(p_name)) {
		return false;
	}

	String filename = fix_path(p_name);
	DWORD file_attr = GetFileAttributesW((LPCWSTR)(filename.utf16().get_data()));
	return (file_attr != INVALID_FILE_ATTRIBUTES) && !(file_attr & FILE_ATTRIBUTE_DIRECTORY);
}

uint64_t FileAccessWindows::_get_modified_time(const String &p_file) {
	if (is_path_invalid(p_file)) {
		return 0;
	}

	String file = fix_path(p_file);
	if (file.ends_with("\\") && file != "\\") {
		file = file.substr(0, file.length() - 1);
	}

	HANDLE handle = CreateFileW((LPCWSTR)(file.utf16().get_data()), FILE_READ_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, nullptr);

	if (handle != INVALID_HANDLE_VALUE) {
		FILETIME ft_create, ft_write;

		bool status = GetFileTime(handle, &ft_create, nullptr, &ft_write);

		CloseHandle(handle);

		if (status) {
			uint64_t ret = 0;

			// If write time is invalid, fallback to creation time.
			if (ft_write.dwHighDateTime == 0 && ft_write.dwLowDateTime == 0) {
				ret = ft_create.dwHighDateTime;
				ret <<= 32;
				ret |= ft_create.dwLowDateTime;
			} else {
				ret = ft_write.dwHighDateTime;
				ret <<= 32;
				ret |= ft_write.dwLowDateTime;
			}

			const uint64_t WINDOWS_TICKS_PER_SECOND = 10000000;
			const uint64_t TICKS_TO_UNIX_EPOCH = 116444736000000000LL;

			if (ret >= TICKS_TO_UNIX_EPOCH) {
				return (ret - TICKS_TO_UNIX_EPOCH) / WINDOWS_TICKS_PER_SECOND;
			}
		}
	}

	return 0;
}

uint64_t FileAccessWindows::_get_access_time(const String &p_file) {
	if (is_path_invalid(p_file)) {
		return 0;
	}

	String file = fix_path(p_file);
	if (file.ends_with("\\") && file != "\\") {
		file = file.substr(0, file.length() - 1);
	}

	HANDLE handle = CreateFileW((LPCWSTR)(file.utf16().get_data()), FILE_READ_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, nullptr);

	if (handle != INVALID_HANDLE_VALUE) {
		FILETIME ft_create, ft_access;

		bool status = GetFileTime(handle, &ft_create, &ft_access, nullptr);

		CloseHandle(handle);

		if (status) {
			uint64_t ret = 0;

			// If access time is invalid, fallback to creation time.
			if (ft_access.dwHighDateTime == 0 && ft_access.dwLowDateTime == 0) {
				ret = ft_create.dwHighDateTime;
				ret <<= 32;
				ret |= ft_create.dwLowDateTime;
			} else {
				ret = ft_access.dwHighDateTime;
				ret <<= 32;
				ret |= ft_access.dwLowDateTime;
			}

			const uint64_t WINDOWS_TICKS_PER_SECOND = 10000000;
			const uint64_t TICKS_TO_UNIX_EPOCH = 116444736000000000LL;

			if (ret >= TICKS_TO_UNIX_EPOCH) {
				return (ret - TICKS_TO_UNIX_EPOCH) / WINDOWS_TICKS_PER_SECOND;
			}
		}
	}

	ERR_FAIL_V_MSG(0, "Failed to get access time for: " + p_file + "");
}

int64_t FileAccessWindows::_get_size(const String &p_file) {
	if (is_path_invalid(p_file)) {
		return 0;
	}

	String file = fix_path(p_file);
	if (file.ends_with("\\") && file != "\\") {
		file = file.substr(0, file.length() - 1);
	}

	DWORD file_attr = GetFileAttributesW((LPCWSTR)(file.utf16().get_data()));
	HANDLE handle = CreateFileW((LPCWSTR)(file.utf16().get_data()), FILE_READ_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, nullptr);

	if (handle != INVALID_HANDLE_VALUE && !(file_attr & FILE_ATTRIBUTE_DIRECTORY)) {
		LARGE_INTEGER fsize;

		bool status = GetFileSizeEx(handle, &fsize);

		CloseHandle(handle);

		if (status) {
			return (int64_t)fsize.QuadPart;
		}
	}
	ERR_FAIL_V_MSG(-1, "Failed to get size for: " + p_file + "");
}

uint32_t FileAccessWindows::_get_unix_permissions(const String &p_file) {
	return 0;
}

Error FileAccessWindows::_set_unix_permissions(const String &p_file, uint32_t p_permissions) {
	return ERR_UNAVAILABLE;
}

bool FileAccessWindows::_get_hidden_attribute(const String &p_file) {
	String file = fix_path(p_file);

	DWORD attrib = GetFileAttributesW((LPCWSTR)file.utf16().get_data());
	ERR_FAIL_COND_V_MSG(attrib == INVALID_FILE_ATTRIBUTES, false, "Failed to get attributes for: " + p_file);
	return (attrib & FILE_ATTRIBUTE_HIDDEN);
}

Error FileAccessWindows::_set_hidden_attribute(const String &p_file, bool p_hidden) {
	String file = fix_path(p_file);
	const Char16String &file_utf16 = file.utf16();

	DWORD attrib = GetFileAttributesW((LPCWSTR)file_utf16.get_data());
	ERR_FAIL_COND_V_MSG(attrib == INVALID_FILE_ATTRIBUTES, FAILED, "Failed to get attributes for: " + p_file);
	BOOL ok;
	if (p_hidden) {
		ok = SetFileAttributesW((LPCWSTR)file_utf16.get_data(), attrib | FILE_ATTRIBUTE_HIDDEN);
	} else {
		ok = SetFileAttributesW((LPCWSTR)file_utf16.get_data(), attrib & ~FILE_ATTRIBUTE_HIDDEN);
	}
	ERR_FAIL_COND_V_MSG(!ok, FAILED, "Failed to set attributes for: " + p_file);

	return OK;
}

bool FileAccessWindows::_get_read_only_attribute(const String &p_file) {
	String file = fix_path(p_file);

	DWORD attrib = GetFileAttributesW((LPCWSTR)file.utf16().get_data());
	ERR_FAIL_COND_V_MSG(attrib == INVALID_FILE_ATTRIBUTES, false, "Failed to get attributes for: " + p_file);
	return (attrib & FILE_ATTRIBUTE_READONLY);
}

Error FileAccessWindows::_set_read_only_attribute(const String &p_file, bool p_ro) {
	String file = fix_path(p_file);
	const Char16String &file_utf16 = file.utf16();

	DWORD attrib = GetFileAttributesW((LPCWSTR)file_utf16.get_data());
	ERR_FAIL_COND_V_MSG(attrib == INVALID_FILE_ATTRIBUTES, FAILED, "Failed to get attributes for: " + p_file);
	BOOL ok;
	if (p_ro) {
		ok = SetFileAttributesW((LPCWSTR)file_utf16.get_data(), attrib | FILE_ATTRIBUTE_READONLY);
	} else {
		ok = SetFileAttributesW((LPCWSTR)file_utf16.get_data(), attrib & ~FILE_ATTRIBUTE_READONLY);
	}
	ERR_FAIL_COND_V_MSG(!ok, FAILED, "Failed to set attributes for: " + p_file);

	return OK;
}

PackedByteArray FileAccessWindows::_get_extended_attribute(const String &p_file, const String &p_attribute_name) {
	ERR_FAIL_COND_V(p_attribute_name.is_empty(), PackedByteArray());

	String file = fix_path(p_file);
	file += ":" + p_attribute_name;
	const Char16String &file_utf16 = file.utf16();

	PackedByteArray data;
	HANDLE h = CreateFileW((LPCWSTR)file_utf16.get_data(), GENERIC_READ, 0, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
	if (h != INVALID_HANDLE_VALUE) {
		size_t bytes_in_buffer = 0;
		const int CHUNK_SIZE = 4096;

		DWORD read = 0;
		for (;;) {
			data.resize(bytes_in_buffer + CHUNK_SIZE);
			bool success = ReadFile(h, data.ptrw() + bytes_in_buffer, CHUNK_SIZE, &read, nullptr);
			if (!success || read == 0) {
				break;
			}
			bytes_in_buffer += read;
		}
		data.resize(bytes_in_buffer);
		CloseHandle(h);
	}
	return data;
}

Error FileAccessWindows::_set_extended_attribute(const String &p_file, const String &p_attribute_name, const PackedByteArray &p_data) {
	ERR_FAIL_COND_V(p_attribute_name.is_empty(), FAILED);

	String file = fix_path(p_file);
	file += ":" + p_attribute_name;
	const Char16String &file_utf16 = file.utf16();

	HANDLE h = CreateFileW((LPCWSTR)file_utf16.get_data(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
	if (h == INVALID_HANDLE_VALUE) {
		return FAILED;
	}

	DWORD written = 0;
	bool ok = true;
	if (p_data.size() > 0) {
		ok = WriteFile(h, p_data.ptr(), p_data.size(), &written, nullptr);
	}
	CloseHandle(h);

	ERR_FAIL_COND_V_MSG(!ok || written != p_data.size(), FAILED, "Failed to set extended attributes for: " + p_file);

	return OK;
}

Error FileAccessWindows::_remove_extended_attribute(const String &p_file, const String &p_attribute_name) {
	ERR_FAIL_COND_V(p_attribute_name.is_empty(), FAILED);

	String file = fix_path(p_file);
	file += ":" + p_attribute_name;
	const Char16String &file_utf16 = file.utf16();

	return DeleteFileW((LPCWSTR)(file_utf16.get_data())) != 0 ? OK : FAILED;
}

PackedStringArray FileAccessWindows::_get_extended_attributes_list(const String &p_file) {
	PackedStringArray ret;
	String file = fix_path(p_file);

	char info_block[65536] = {};
	PFILE_STREAM_INFO stream_info = (PFILE_STREAM_INFO)info_block;

	HANDLE h = CreateFileW((LPCWSTR)file.utf16().get_data(), 0, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr);
	if (h == INVALID_HANDLE_VALUE) {
		return ret;
	}
	BOOL out = GetFileInformationByHandleEx(h, FileStreamInfo, info_block, sizeof(info_block));
	CloseHandle(h);
	if (!out) {
		return ret;
	}
	while (true) {
		if (stream_info->StreamNameLength != 0) {
			String name = String::utf16((const char16_t *)stream_info->StreamName, stream_info->StreamNameLength / sizeof(WCHAR));
			if (name.ends_with(":$DATA")) {
				name = name.trim_prefix(":").trim_suffix(":$DATA");
				if (!name.is_empty()) {
					ret.push_back(name);
				}
			}
		}
		if (stream_info->NextEntryOffset == 0) {
			break;
		}
		stream_info = (PFILE_STREAM_INFO)((LPBYTE)stream_info + stream_info->NextEntryOffset);
	}

	return ret;
}

void FileAccessWindows::close() {
	_close();
}

FileAccessWindows::~FileAccessWindows() {
	_close();
}

HashSet<String> FileAccessWindows::invalid_files;

void FileAccessWindows::initialize() {
	static const char *reserved_files[]{
		"con", "prn", "aux", "nul", "com0", "com1", "com2", "com3", "com4", "com5", "com6", "com7", "com8", "com9", "com¹", "com²", "com³", "lpt0", "lpt1", "lpt2", "lpt3", "lpt4", "lpt5", "lpt6", "lpt7", "lpt8", "lpt9", "lpt¹", "lpt²", "lpt³", nullptr
	};
	int reserved_file_index = 0;
	while (reserved_files[reserved_file_index] != nullptr) {
		invalid_files.insert(String::utf8(reserved_files[reserved_file_index]));
		reserved_file_index++;
	}

	_setmaxstdio(8192);
	print_verbose(vformat("Maximum number of file handles: %d", _getmaxstdio()));
}

void FileAccessWindows::finalize() {
	invalid_files.clear();
}

#endif // WINDOWS_ENABLED

#ifdef _MSC_VER
#ifdef S_ISREG
#undef S_ISREG
#endif
#endif

// ---------------------------------------------------------------------------
// Windows DirAccess (DirAccessWindows)
// ---------------------------------------------------------------------------

#if defined(WINDOWS_ENABLED)

#include <windows.h>

#include <cstdio>
#include <cwchar>

typedef struct _NT_IO_STATUS_BLOCK {
	union {
		LONG Status;
		PVOID Pointer;
	} DUMMY;
	ULONG_PTR Information;
} NT_IO_STATUS_BLOCK;

typedef struct _NT_FILE_CASE_SENSITIVE_INFO {
	ULONG Flags;
} NT_FILE_CASE_SENSITIVE_INFO;

typedef enum _NT_FILE_INFORMATION_CLASS {
	FileCaseSensitiveInformation = 71,
} NT_FILE_INFORMATION_CLASS;

#define NT_FILE_CS_FLAG_CASE_SENSITIVE_DIR 0x00000001

extern "C" NTSYSAPI LONG NTAPI NtQueryInformationFile(HANDLE FileHandle, NT_IO_STATUS_BLOCK *IoStatusBlock, PVOID FileInformation, ULONG Length, NT_FILE_INFORMATION_CLASS FileInformationClass);


String DirAccessWindows::fix_path(const String &p_path) const {
	String r_path = DirAccess::fix_path(p_path.trim_prefix(R"(\\?\)").replace_char('\\', '/'));
	if (r_path.ends_with(":")) {
		r_path += "/";
	}
	if (r_path.is_relative_path()) {
		r_path = current_dir.trim_prefix(R"(\\?\)").replace_char('\\', '/').path_join(r_path);
	} else if (r_path == ".") {
		r_path = current_dir.trim_prefix(R"(\\?\)").replace_char('\\', '/');
	}
	r_path = r_path.simplify_path();
	r_path = r_path.replace_char('/', '\\');
	if (!r_path.is_network_share_path() && !r_path.begins_with(R"(\\?\)")) {
		r_path = R"(\\?\)" + r_path;
	}
	return r_path;
}

// CreateFolderAsync

Error DirAccessWindows::list_dir_begin() {
	_cisdir = false;
	_cishidden = false;

	list_dir_end();
	h = FindFirstFileExW((LPCWSTR)(String(current_dir + "\\*").utf16().get_data()), FindExInfoStandard, &fu, FindExSearchNameMatch, nullptr, 0);

	if (h == INVALID_HANDLE_VALUE) {
		return ERR_CANT_OPEN;
	}

	return OK;
}

String DirAccessWindows::get_next() {
	if (h == INVALID_HANDLE_VALUE) {
		return "";
	}

	_cisdir = (fu.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY);
	_cishidden = (fu.dwFileAttributes & FILE_ATTRIBUTE_HIDDEN);

	String name = String::utf16((const char16_t *)(fu.cFileName));

	if (FindNextFileW(h, &fu) == 0) {
		FindClose(h);
		h = INVALID_HANDLE_VALUE;
	}

	return name;
}

bool DirAccessWindows::current_is_dir() const {
	return _cisdir;
}

bool DirAccessWindows::current_is_hidden() const {
	return _cishidden;
}

void DirAccessWindows::list_dir_end() {
	if (h != INVALID_HANDLE_VALUE) {
		FindClose(h);
		h = INVALID_HANDLE_VALUE;
	}
}

void DirAccessWindows::_update_drives() {
	drives.clear();
	DWORD mask = GetLogicalDrives();
	for (int i = 0; i < MAX_DRIVES; i++) {
		if (mask & (1 << i)) {
			String drive = String::chr('A' + i) + ':';
			String path = drive + '\\';
			String label;
			Char16String cs = path.utf16();
			UINT type = GetDriveTypeW((LPCWSTR)cs.get_data());
			if (type == DRIVE_REMOTE) {
				drives.push_back(DriveInfo(drive, "<network>"));
				continue;
			}
			char16_t wlabel[4096];
			if (GetVolumeInformationW((LPCWSTR)cs.get_data(), (LPWSTR)wlabel, 4096, nullptr, nullptr, nullptr, nullptr, 0)) {
				label = String::utf16(wlabel);
			}
			drives.push_back(DriveInfo(drive, label));
		}
	}
}

int DirAccessWindows::get_drive_count() {
	if (drives.size() == 0) {
		_update_drives();
	}
	return drives.size();
}

String DirAccessWindows::get_drive_label(int p_drive) {
	if (drives.size() == 0) {
		_update_drives();
	}
	if (p_drive < 0 || p_drive >= (int)drives.size()) {
		return String();
	}
	return drives[p_drive].second;
}

String DirAccessWindows::get_drive(int p_drive) {
	if (drives.size() == 0) {
		_update_drives();
	}
	if (p_drive < 0 || p_drive >= (int)drives.size()) {
		return String();
	}
	return drives[p_drive].first;
}

Error DirAccessWindows::change_dir(String p_dir) {
	GLOBAL_LOCK_FUNCTION

	String dir = fix_path(p_dir);

	Char16String real_current_dir_name;
	size_t str_len = GetCurrentDirectoryW(0, nullptr);
	real_current_dir_name.resize_uninitialized(str_len + 1);
	GetCurrentDirectoryW(real_current_dir_name.size(), (LPWSTR)real_current_dir_name.ptrw());
	String prev_dir = String::utf16((const char16_t *)real_current_dir_name.get_data());

	SetCurrentDirectoryW((LPCWSTR)(current_dir.utf16().get_data()));
	bool worked = (SetCurrentDirectoryW((LPCWSTR)(dir.utf16().get_data())) != 0);

	String base = _get_root_path();
	if (!base.is_empty()) {
		str_len = GetCurrentDirectoryW(0, nullptr);
		real_current_dir_name.resize_uninitialized(str_len + 1);
		GetCurrentDirectoryW(real_current_dir_name.size(), (LPWSTR)real_current_dir_name.ptrw());
		String new_dir = String::utf16((const char16_t *)real_current_dir_name.get_data()).trim_prefix(R"(\\?\)").replace_char('\\', '/');
		if (!new_dir.begins_with(base)) {
			worked = false;
		}
	}

	if (worked) {
		str_len = GetCurrentDirectoryW(0, nullptr);
		real_current_dir_name.resize_uninitialized(str_len + 1);
		GetCurrentDirectoryW(real_current_dir_name.size(), (LPWSTR)real_current_dir_name.ptrw());
		current_dir = String::utf16((const char16_t *)real_current_dir_name.get_data());
	}

	SetCurrentDirectoryW((LPCWSTR)(prev_dir.utf16().get_data()));

	return worked ? OK : ERR_INVALID_PARAMETER;
}

Error DirAccessWindows::make_dir(String p_dir) {
	GLOBAL_LOCK_FUNCTION

	if (FileAccessWindows::is_path_invalid(p_dir)) {
#ifdef DEBUG_ENABLED
		WARN_PRINT("The path :" + p_dir + " is a reserved Windows system pipe, so it can't be used for creating directories.");
#endif
		return ERR_INVALID_PARAMETER;
	}

	String dir = fix_path(p_dir);

	bool success;
	int err;

	success = CreateDirectoryW((LPCWSTR)(dir.utf16().get_data()), nullptr);
	err = GetLastError();

	if (success) {
		return OK;
	}

	if (err == ERROR_ALREADY_EXISTS || err == ERROR_ACCESS_DENIED) {
		return ERR_ALREADY_EXISTS;
	}

	return ERR_CANT_CREATE;
}

String DirAccessWindows::get_current_dir(bool p_include_drive) const {
	String cdir = current_dir.trim_prefix(R"(\\?\)").replace_char('\\', '/');
	String base = _get_root_path();
	if (!base.is_empty()) {
		String bd = cdir.replace_first(base, "");
		if (bd.begins_with("/")) {
			return _get_root_string() + bd.substr(1);
		} else {
			return _get_root_string() + bd;
		}
	}

	if (p_include_drive) {
		return cdir;
	} else {
		if (_get_root_string().is_empty()) {
			int pos = cdir.find_char(':');
			if (pos != -1) {
				return cdir.substr(pos + 1);
			}
		}
		return cdir;
	}
}

bool DirAccessWindows::file_exists(String p_file) {
	GLOBAL_LOCK_FUNCTION

	String file = fix_path(p_file);

	DWORD fileAttr;
	fileAttr = GetFileAttributesW((LPCWSTR)(file.utf16().get_data()));
	if (INVALID_FILE_ATTRIBUTES == fileAttr) {
		return false;
	}

	return !(fileAttr & FILE_ATTRIBUTE_DIRECTORY);
}

bool DirAccessWindows::dir_exists(String p_dir) {
	GLOBAL_LOCK_FUNCTION

	String dir = fix_path(p_dir);

	DWORD fileAttr;
	fileAttr = GetFileAttributesW((LPCWSTR)(dir.utf16().get_data()));
	if (INVALID_FILE_ATTRIBUTES == fileAttr) {
		return false;
	}
	return (fileAttr & FILE_ATTRIBUTE_DIRECTORY);
}

Error DirAccessWindows::rename(String p_path, String p_new_path) {
	String path = fix_path(p_path);
	String new_path = fix_path(p_new_path);

	// If we're only changing file name case we need to do a little juggling
	if (path.to_lower() == new_path.to_lower()) {
		if (dir_exists(path)) {
			// The path is a dir; just rename
			return MoveFileW((LPCWSTR)(path.utf16().get_data()), (LPCWSTR)(new_path.utf16().get_data())) != 0 ? OK : FAILED;
		}
		// The path is a file; juggle
		// Note: do not use GetTempFileNameW, it's not long path aware!
		Char16String tmpfile_utf16;
		uint64_t id = OS::get_ticks_usec();
		while (true) {
			tmpfile_utf16 = (path + itos(id++) + ".tmp").utf16();
			HANDLE handle = CreateFileW((LPCWSTR)tmpfile_utf16.get_data(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
			if (handle != INVALID_HANDLE_VALUE) {
				CloseHandle(handle);
				break;
			}
			if (GetLastError() != ERROR_FILE_EXISTS && GetLastError() != ERROR_SHARING_VIOLATION) {
				return FAILED;
			}
		}

		if (!::ReplaceFileW((LPCWSTR)tmpfile_utf16.get_data(), (LPCWSTR)(path.utf16().get_data()), nullptr, 0, nullptr, nullptr)) {
			DeleteFileW((LPCWSTR)tmpfile_utf16.get_data());
			return FAILED;
		}

		return MoveFileW((LPCWSTR)tmpfile_utf16.get_data(), (LPCWSTR)(new_path.utf16().get_data())) != 0 ? OK : FAILED;

	} else {
		if (file_exists(new_path)) {
			if (remove(new_path) != OK) {
				return FAILED;
			}
		}

		return MoveFileW((LPCWSTR)(path.utf16().get_data()), (LPCWSTR)(new_path.utf16().get_data())) != 0 ? OK : FAILED;
	}
}

Error DirAccessWindows::remove(String p_path) {
	String path = fix_path(p_path);
	const Char16String &path_utf16 = path.utf16();

	DWORD fileAttr;

	fileAttr = GetFileAttributesW((LPCWSTR)(path_utf16.get_data()));
	if (INVALID_FILE_ATTRIBUTES == fileAttr) {
		return FAILED;
	}
	if ((fileAttr & FILE_ATTRIBUTE_DIRECTORY)) {
		return RemoveDirectoryW((LPCWSTR)(path_utf16.get_data())) != 0 ? OK : FAILED;
	} else {
		return DeleteFileW((LPCWSTR)(path_utf16.get_data())) != 0 ? OK : FAILED;
	}
}

uint64_t DirAccessWindows::get_space_left() {
	uint64_t bytes = 0;

	String path = fix_path(current_dir);

	if (!path.ends_with("\\")) {
		path += "\\";
	}

	if (!GetDiskFreeSpaceExW((LPCWSTR)(path.utf16().get_data()), (PULARGE_INTEGER)&bytes, nullptr, nullptr)) {
		return 0;
	}

	// This is either 0 or a value in bytes.
	return bytes;
}

String DirAccessWindows::get_filesystem_type() const {
	String path = current_dir.trim_prefix(R"(\\?\)");

	if (path.is_network_share_path()) {
		return "Network Share";
	}

	int unit_end = path.find_char(':');
	ERR_FAIL_COND_V(unit_end == -1, String());
	String unit = path.substr(0, unit_end + 1) + "\\";

	WCHAR szVolumeName[100];
	WCHAR szFileSystemName[10];
	DWORD dwSerialNumber = 0;
	DWORD dwMaxFileNameLength = 0;
	DWORD dwFileSystemFlags = 0;

	if (::GetVolumeInformationW((LPCWSTR)(unit.utf16().get_data()),
				szVolumeName,
				sizeof(szVolumeName),
				&dwSerialNumber,
				&dwMaxFileNameLength,
				&dwFileSystemFlags,
				szFileSystemName,
				sizeof(szFileSystemName)) == TRUE) {
		return String::utf16((const char16_t *)szFileSystemName).to_upper();
	}

	ERR_FAIL_V("");
}

bool DirAccessWindows::is_case_sensitive(const String &p_path) const {
	String f = fix_path(p_path);

	HANDLE h_file = ::CreateFileW((LPCWSTR)(f.utf16().get_data()), 0,
			FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
			nullptr, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, nullptr);

	if (h_file == INVALID_HANDLE_VALUE) {
		return false;
	}

	NT_IO_STATUS_BLOCK io_status_block;
	NT_FILE_CASE_SENSITIVE_INFO file_info;
	LONG out = NtQueryInformationFile(h_file, &io_status_block, &file_info, sizeof(NT_FILE_CASE_SENSITIVE_INFO), FileCaseSensitiveInformation);
	::CloseHandle(h_file);

	if (out >= 0) {
		return file_info.Flags & NT_FILE_CS_FLAG_CASE_SENSITIVE_DIR;
	} else {
		return false;
	}
}

typedef struct {
	ULONGLONG LowPart;
	ULONGLONG HighPart;
} GD_FILE_ID_128;

typedef struct {
	ULONGLONG VolumeSerialNumber;
	GD_FILE_ID_128 FileId;
} GD_FILE_ID_INFO;

bool DirAccessWindows::is_equivalent(const String &p_path_a, const String &p_path_b) const {
	GD_FILE_ID_INFO ex1;
	bool did_fallback1 = false;
	BY_HANDLE_FILE_INFORMATION fallback1 = {};

	String f1 = fix_path(p_path_a);
	HANDLE h1 = ::CreateFileW((LPCWSTR)(f1.utf16().get_data()), FILE_READ_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, nullptr);
	if (h1 == INVALID_HANDLE_VALUE) {
		return DirAccess::is_equivalent(p_path_a, p_path_b);
	}
	if (!::GetFileInformationByHandleEx(h1, (FILE_INFO_BY_HANDLE_CLASS)0x12 /*FileIdInfo*/, &ex1, sizeof(ex1))) {
		// Try `GetFileInformationByHandle` since the Ex version is not supported by certain USB and network drives.
		did_fallback1 = true;
		if (!::GetFileInformationByHandle(h1, &fallback1)) {
			::CloseHandle(h1);
			return DirAccess::is_equivalent(p_path_a, p_path_b);
		}
	}

	GD_FILE_ID_INFO ex2;
	bool did_fallback2 = false;
	BY_HANDLE_FILE_INFORMATION fallback2 = {};

	String f2 = fix_path(p_path_b);
	HANDLE h2 = ::CreateFileW((LPCWSTR)(f2.utf16().get_data()), FILE_READ_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, nullptr);
	if (h2 == INVALID_HANDLE_VALUE) {
		::CloseHandle(h1);
		return DirAccess::is_equivalent(p_path_a, p_path_b);
	}
	if (!::GetFileInformationByHandleEx(h2, (FILE_INFO_BY_HANDLE_CLASS)0x12 /*FileIdInfo*/, &ex2, sizeof(ex2))) {
		// Try `GetFileInformationByHandle` since the Ex version is not supported by certain USB and network drives.
		did_fallback2 = true;
		if (!::GetFileInformationByHandle(h2, &fallback2)) {
			::CloseHandle(h1);
			::CloseHandle(h2);
			return DirAccess::is_equivalent(p_path_a, p_path_b);
		}
	}

	// Keep both handles open while retrieving ids, since file ids are only unique for open handles.
	::CloseHandle(h1);
	::CloseHandle(h2);

	if (did_fallback1 != did_fallback2) {
		// Assuming different drives due to different syscall support.
		return false;
	}

	if (did_fallback1) {
		return fallback1.dwVolumeSerialNumber == fallback2.dwVolumeSerialNumber && fallback1.nFileIndexLow == fallback2.nFileIndexLow && fallback1.nFileIndexHigh == fallback2.nFileIndexHigh;
	}

	return ex1.VolumeSerialNumber == ex2.VolumeSerialNumber && ex1.FileId.LowPart == ex2.FileId.LowPart && ex1.FileId.HighPart == ex2.FileId.HighPart;
}

bool DirAccessWindows::is_link(String p_file) {
	String f = fix_path(p_file);

	DWORD attr = GetFileAttributesW((LPCWSTR)(f.utf16().get_data()));
	if (attr == INVALID_FILE_ATTRIBUTES) {
		return false;
	}

	return (attr & FILE_ATTRIBUTE_REPARSE_POINT);
}

String DirAccessWindows::read_link(String p_file) {
	String f = fix_path(p_file);

	HANDLE hfile = CreateFileW((LPCWSTR)(f.utf16().get_data()), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, nullptr);
	if (hfile == INVALID_HANDLE_VALUE) {
		return f;
	}

	DWORD ret = GetFinalPathNameByHandleW(hfile, nullptr, 0, VOLUME_NAME_DOS | FILE_NAME_NORMALIZED);
	if (ret == 0) {
		return f;
	}
	Char16String cs;
	cs.resize_uninitialized(ret + 1);
	GetFinalPathNameByHandleW(hfile, (LPWSTR)cs.ptrw(), ret, VOLUME_NAME_DOS | FILE_NAME_NORMALIZED);
	CloseHandle(hfile);

	return String::utf16((const char16_t *)cs.ptr(), ret).trim_prefix(R"(\\?\)").replace_char('\\', '/');
}

Error DirAccessWindows::create_link(String p_source, String p_target) {
	String source = fix_path(p_source);
	String target = fix_path(p_target);

	DWORD file_attr = GetFileAttributesW((LPCWSTR)(source.utf16().get_data()));
	bool is_dir = (file_attr & FILE_ATTRIBUTE_DIRECTORY);

	DWORD flags = ((is_dir) ? SYMBOLIC_LINK_FLAG_DIRECTORY : 0) | SYMBOLIC_LINK_FLAG_ALLOW_UNPRIVILEGED_CREATE;
	if (CreateSymbolicLinkW((LPCWSTR)target.utf16().get_data(), (LPCWSTR)source.utf16().get_data(), flags) != 0) {
		return OK;
	} else {
		return FAILED;
	}
}

DirAccessWindows::DirAccessWindows() {
	h = INVALID_HANDLE_VALUE;

	Char16String real_current_dir_name;
	size_t str_len = GetCurrentDirectoryW(0, nullptr);
	real_current_dir_name.resize_uninitialized(str_len + 1);
	GetCurrentDirectoryW(real_current_dir_name.size(), (LPWSTR)real_current_dir_name.ptrw());
	current_dir = String::utf16((const char16_t *)real_current_dir_name.get_data());

	change_dir(".");
}

DirAccessWindows::~DirAccessWindows() {
	list_dir_end();
}

#endif // WINDOWS_ENABLED

#ifdef NT_FILE_CS_FLAG_CASE_SENSITIVE_DIR
#undef NT_FILE_CS_FLAG_CASE_SENSITIVE_DIR
#endif

// ---------------------------------------------------------------------------
// Windows Pipe Access (FileAccessPipe)
// ---------------------------------------------------------------------------

#ifdef WINDOWS_ENABLED

#include <winbase.h>

Error FileAccessPipe::open_existing(HANDLE p_rfd, HANDLE p_wfd, bool p_blocking) {
	// Open pipe using handles created by CreatePipe(rfd, wfd, NULL, 4096) call in the OS.execute_with_pipe.
	_close();

	path_src = String();
	ERR_FAIL_COND_V_MSG(fd[0] != nullptr || fd[1] != nullptr, ERR_ALREADY_IN_USE, "Pipe is already in use.");
	fd[0] = p_rfd;
	fd[1] = p_wfd;

	if (!p_blocking) {
		DWORD mode = PIPE_READMODE_BYTE | PIPE_NOWAIT;
		SetNamedPipeHandleState(fd[0], &mode, nullptr, nullptr);
		SetNamedPipeHandleState(fd[1], &mode, nullptr, nullptr);
	}

	last_error = OK;
	return OK;
}

Error FileAccessPipe::open_internal(const String &p_path, int p_mode_flags) {
	_close();

	path_src = p_path;
	ERR_FAIL_COND_V_MSG(fd[0] != nullptr || fd[1] != nullptr, ERR_ALREADY_IN_USE, "Pipe is already in use.");

	path = String("\\\\.\\pipe\\LOCAL\\") + p_path.replace("pipe://", "").replace_char('/', '_');

	HANDLE h = CreateFileW((LPCWSTR)path.utf16().get_data(), GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
	if (h == INVALID_HANDLE_VALUE) {
		h = CreateNamedPipeW((LPCWSTR)path.utf16().get_data(), PIPE_ACCESS_DUPLEX, PIPE_TYPE_BYTE | PIPE_READMODE_BYTE | PIPE_NOWAIT, 1, 4096, 4096, 0, nullptr);
		if (h == INVALID_HANDLE_VALUE) {
			last_error = ERR_FILE_CANT_OPEN;
			return last_error;
		}
		ConnectNamedPipe(h, nullptr);
	}
	fd[0] = h;
	fd[1] = h;

	last_error = OK;
	return OK;
}

void FileAccessPipe::_close() {
	if (fd[0] == nullptr) {
		return;
	}
	if (fd[1] != fd[0]) {
		CloseHandle(fd[1]);
	}
	CloseHandle(fd[0]);
	fd[0] = nullptr;
	fd[1] = nullptr;
}

bool FileAccessPipe::is_open() const {
	return (fd[0] != nullptr || fd[1] != nullptr);
}

String FileAccessPipe::get_path() const {
	return path_src;
}

String FileAccessPipe::get_path_absolute() const {
	return path_src;
}

uint64_t FileAccessPipe::get_length() const {
	ERR_FAIL_COND_V_MSG(fd[0] == nullptr, -1, "Pipe must be opened before use.");

	DWORD buf_rem = 0;
	ERR_FAIL_COND_V(!PeekNamedPipe(fd[0], nullptr, 0, nullptr, &buf_rem, nullptr), 0);
	return buf_rem;
}

uint64_t FileAccessPipe::get_buffer(uint8_t *p_dst, uint64_t p_length) const {
	ERR_FAIL_COND_V_MSG(fd[0] == nullptr, -1, "Pipe must be opened before use.");
	ERR_FAIL_COND_V(!p_dst && p_length > 0, -1);

	DWORD read = 0;
	if (!ReadFile(fd[0], p_dst, p_length, &read, nullptr) || read != p_length) {
		last_error = ERR_FILE_CANT_READ;
	} else {
		last_error = OK;
	}
	return read;
}

Error FileAccessPipe::get_error() const {
	return last_error;
}

bool FileAccessPipe::store_buffer(const uint8_t *p_src, uint64_t p_length) {
	ERR_FAIL_COND_V_MSG(fd[1] == nullptr, false, "Pipe must be opened before use.");
	ERR_FAIL_COND_V(!p_src && p_length > 0, false);

	DWORD read = -1;
	bool ok = WriteFile(fd[1], p_src, p_length, &read, nullptr);
	if (!ok || read != p_length) {
		last_error = ERR_FILE_CANT_WRITE;
		return false;
	} else {
		last_error = OK;
		return true;
	}
}

void FileAccessPipe::close() {
	_close();
}

FileAccessPipe::~FileAccessPipe() {
	_close();
}

#endif // WINDOWS_ENABLED

// ---------------------------------------------------------------------------
// Windows IP, Winsock NetSocket & Threading
// ---------------------------------------------------------------------------

#if defined(WINDOWS_ENABLED)

#include <winsock2.h>
#include <ws2tcpip.h>
// Include winsock2 before iphlpapi.
#include <iphlpapi.h>

static IPAddress _sockaddr2ip(struct sockaddr *p_addr) {
	IPAddress ip;

	if (p_addr->sa_family == AF_INET) {
		struct sockaddr_in *addr = (struct sockaddr_in *)p_addr;
		ip.set_ipv4((uint8_t *)&(addr->sin_addr));
	} else if (p_addr->sa_family == AF_INET6) {
		struct sockaddr_in6 *addr6 = (struct sockaddr_in6 *)p_addr;
		ip.set_ipv6(addr6->sin6_addr.s6_addr);
	}

	return ip;
}

static void _ip_windows_resolve_hostname(
	List<IPAddress>& r_addresses, const String& p_hostname, IP::Type p_type)
{
	struct addrinfo hints;
	struct addrinfo* result = nullptr;

	memset(&hints, 0, sizeof(struct addrinfo));
	if (p_type == IP::TYPE_IPV4) {
		hints.ai_family = AF_INET;
	}
	else if (p_type == IP::TYPE_IPV6) {
		hints.ai_family = AF_INET6;
		hints.ai_flags = 0;
	}
	else {
		hints.ai_family = AF_UNSPEC;
		hints.ai_flags = AI_ADDRCONFIG;
	}
	hints.ai_flags &= ~AI_NUMERICHOST;

	int s = getaddrinfo(p_hostname.utf8().get_data(), nullptr, &hints, &result);
	if (s != 0) {
		print_verbose("getaddrinfo failed! Cannot resolve hostname.");
		return;
	}

	if (result == nullptr || result->ai_addr == nullptr) {
		print_verbose("Invalid response from getaddrinfo.");
		if (result) {
			freeaddrinfo(result);
		}
		return;
	}

	struct addrinfo *next = result;

	do {
		if (next->ai_addr == nullptr) {
			next = next->ai_next;
			continue;
		}
		IPAddress ip = _sockaddr2ip(next->ai_addr);
		if (ip.is_valid() && !r_addresses.find(ip)) {
			r_addresses.push_back(ip);
		}
		next = next->ai_next;
	} while (next);

	freeaddrinfo(result);
}

static void _ip_windows_get_local_interfaces(HashMap<String, IP::Interface_Info>* r_interfaces)
{
	ULONG buf_size = 1024;
	IP_ADAPTER_ADDRESSES* addrs;

	while (true) {
		addrs = (IP_ADAPTER_ADDRESSES*)memalloc(buf_size);
		int err = GetAdaptersAddresses(AF_UNSPEC,
			GAA_FLAG_SKIP_ANYCAST | GAA_FLAG_SKIP_MULTICAST | GAA_FLAG_SKIP_DNS_SERVER |
				GAA_FLAG_SKIP_FRIENDLY_NAME,
			nullptr, addrs, &buf_size);
		if (err == NO_ERROR) {
			break;
		}
		memfree(addrs);
		if (err == ERROR_BUFFER_OVERFLOW) {
			continue; // Will go back and alloc the right size.
		}

		ERR_FAIL_MSG("Call to GetAdaptersAddresses failed with error " + itos(err) + ".");
	}

	IP_ADAPTER_ADDRESSES* adapter = addrs;

	while (adapter != nullptr) {
		IP::Interface_Info info;
		info.first.first = adapter->AdapterName;
		info.first.second = adapter->FriendlyName;
		info.second.first = String::num_uint64(adapter->IfIndex);

		IP_ADAPTER_UNICAST_ADDRESS* address = adapter->FirstUnicastAddress;
		while (address != nullptr) {
			int family = address->Address.lpSockaddr->sa_family;
			if (family != AF_INET && family != AF_INET6) {
				continue;
			}
			info.second.second.push_front(_sockaddr2ip(address->Address.lpSockaddr));
			address = address->Next;
		}
		adapter = adapter->Next;
		// Only add interface if it has at least one IP.
		if (info.second.second.size() > 0) {
			r_interfaces->insert(info.first.first, info);
		}
	}

	memfree(addrs);
}

void _ip_windows_make_default()
{
	IP::bind(&_ip_windows_resolve_hostname, &_ip_windows_get_local_interfaces);
}

#endif // WINDOWS_ENABLED

#ifdef WINDOWS_ENABLED

#include "servers/display/display_server.hh"
#include "drivers/gles3/gles3_rasterizer.hh"
#include "drivers/d3d12/rendering_d3d12.hh"
#include "drivers/metal/rendering_metal.hh"
#include "drivers/vulkan/rendering_context_vulkan.hh"
#include "drivers/unix_and_audio_drivers.hh"

#include <mswsock.h>
#include <winsock2.h>
#include <ws2tcpip.h>

// Workaround missing flag in MinGW
#if defined(__MINGW32__) && !defined(SIO_UDP_NETRESET)
#define SIO_UDP_NETRESET _WSAIOW(IOC_VENDOR, 15)
#endif

static size_t _winsock_set_addr_storage(struct sockaddr_storage *p_addr, const IPAddress &p_ip, uint16_t p_port, IP::Type p_ip_type) {
	memset(p_addr, 0, sizeof(struct sockaddr_storage));
	if (p_ip_type == IP::TYPE_IPV6 || p_ip_type == IP::TYPE_ANY) { // IPv6 socket.

		// IPv6 only socket with IPv4 address.
		ERR_FAIL_COND_V(!p_ip.is_wildcard() && p_ip_type == IP::TYPE_IPV6 && p_ip.is_ipv4(), 0);

		struct sockaddr_in6 *addr6 = (struct sockaddr_in6 *)p_addr;
		addr6->sin6_family = AF_INET6;
		addr6->sin6_port = htons(p_port);
		if (p_ip.is_valid()) {
			memcpy(&addr6->sin6_addr.s6_addr, p_ip.get_ipv6(), 16);
		} else {
			addr6->sin6_addr = in6addr_any;
		}
		return sizeof(sockaddr_in6);
	} else { // IPv4 socket.

		// IPv4 socket with IPv6 address.
		ERR_FAIL_COND_V(!p_ip.is_wildcard() && !p_ip.is_ipv4(), 0);

		struct sockaddr_in *addr4 = (struct sockaddr_in *)p_addr;
		addr4->sin_family = AF_INET;
		addr4->sin_port = htons(p_port); // Short, network byte order.

		if (p_ip.is_valid()) {
			memcpy(&addr4->sin_addr.s_addr, p_ip.get_ipv4(), 4);
		} else {
			addr4->sin_addr.s_addr = INADDR_ANY;
		}

		return sizeof(sockaddr_in);
	}
}

static void _winsock_set_ip_port(struct sockaddr_storage *p_addr, IPAddress *r_ip, uint16_t *r_port) {
	if (p_addr->ss_family == AF_INET) {
		struct sockaddr_in *addr4 = (struct sockaddr_in *)p_addr;
		if (r_ip) {
			r_ip->set_ipv4((uint8_t *)&(addr4->sin_addr.s_addr));
		}
		if (r_port) {
			*r_port = ntohs(addr4->sin_port);
		}
	} else if (p_addr->ss_family == AF_INET6) {
		struct sockaddr_in6 *addr6 = (struct sockaddr_in6 *)p_addr;
		if (r_ip) {
			r_ip->set_ipv6(addr6->sin6_addr.s6_addr);
		}
		if (r_port) {
			*r_port = ntohs(addr6->sin6_port);
		}
	}
}

Ref<NetSocket> NetSocket::_create_func() {
	return memnew(NetSocket);
}

void NetSocket::make_default() {
	ERR_FAIL_COND(_create != nullptr);

	WSADATA data;
	WSAStartup(MAKEWORD(2, 2), &data);
	_create = _create_func;
}

void NetSocket::cleanup() {
	ERR_FAIL_COND(_create == nullptr);

	WSACleanup();
	_create = nullptr;
}

NetSocket::NetSocket() {
}

NetSocket::~NetSocket() {
	close();
}

NetSocket::NetError NetSocket::_get_socket_error() const {
	int err = WSAGetLastError();
	if (err == WSAEISCONN) {
		return ERR_NET_IS_CONNECTED;
	}
	if (err == WSAEINPROGRESS || err == WSAEALREADY) {
		return ERR_NET_IN_PROGRESS;
	}
	if (err == WSAEWOULDBLOCK) {
		return ERR_NET_WOULD_BLOCK;
	}
	if (err == WSAEADDRINUSE || err == WSAEADDRNOTAVAIL) {
		return ERR_NET_ADDRESS_INVALID_OR_UNAVAILABLE;
	}
	if (err == WSAEACCES) {
		return ERR_NET_UNAUTHORIZED;
	}
	if (err == WSAEMSGSIZE || err == WSAENOBUFS) {
		return ERR_NET_BUFFER_TOO_SMALL;
	}
	print_verbose("Socket error: " + itos(err) + ".");
	return ERR_NET_OTHER;
}

bool NetSocket::_can_use_ip(const IPAddress &p_ip, const bool p_for_bind) const {
	if (p_for_bind && !(p_ip.is_valid() || p_ip.is_wildcard())) {
		return false;
	} else if (!p_for_bind && !p_ip.is_valid()) {
		return false;
	}
	// Check if socket support this IP type.
	IP::Type type = p_ip.is_ipv4() ? IP::TYPE_IPV4 : IP::TYPE_IPV6;
	return !(_ip_type != IP::TYPE_ANY && !p_ip.is_wildcard() && _ip_type != type);
}

_FORCE_INLINE_ Error NetSocket::_change_multicast_group(IPAddress p_ip, String p_if_name, bool p_add) {
	ERR_FAIL_COND_V(!is_open(), ERR_UNCONFIGURED);
	ERR_FAIL_COND_V(!_can_use_ip(p_ip, false), ERR_INVALID_PARAMETER);

	// Need to force level and af_family to IP(v4) when using dual stacking and provided multicast group is IPv4.
	IP::Type type = _ip_type == IP::TYPE_ANY && p_ip.is_ipv4() ? IP::TYPE_IPV4 : _ip_type;
	// This needs to be the proper level for the multicast group, no matter if the socket is dual stacking.
	int level = type == IP::TYPE_IPV4 ? IPPROTO_IP : IPPROTO_IPV6;
	int ret = -1;

	IPAddress if_ip;
	uint32_t if_v6id = 0;
	HashMap<String, IP::Interface_Info> if_info;
	IP::get_local_interfaces(&if_info);
	for (KeyValue<String, IP::Interface_Info> &E : if_info) {
		IP::Interface_Info &c = E.value;
		if (c.first.first != p_if_name) {
			continue;
		}

		if_v6id = (uint32_t)c.second.first.to_int();
		if (type == IP::TYPE_IPV6) {
			break; // IPv6 uses index.
		}

		for (const IPAddress &F : c.second.second) {
			if (!F.is_ipv4()) {
				continue; // Wrong IP type.
			}
			if_ip = F;
			break;
		}
		break;
	}

	if (level == IPPROTO_IP) {
		ERR_FAIL_COND_V(!if_ip.is_valid(), ERR_INVALID_PARAMETER);
		struct ip_mreq greq;
		int sock_opt = p_add ? IP_ADD_MEMBERSHIP : IP_DROP_MEMBERSHIP;
		memcpy(&greq.imr_multiaddr, p_ip.get_ipv4(), 4);
		memcpy(&greq.imr_interface, if_ip.get_ipv4(), 4);
		ret = setsockopt(_sock, level, sock_opt, (const char *)&greq, sizeof(greq));
	} else {
		struct ipv6_mreq greq;
		int sock_opt = p_add ? IPV6_ADD_MEMBERSHIP : IPV6_DROP_MEMBERSHIP;
		memcpy(&greq.ipv6mr_multiaddr, p_ip.get_ipv6(), 16);
		greq.ipv6mr_interface = if_v6id;
		ret = setsockopt(_sock, level, sock_opt, (const char *)&greq, sizeof(greq));
	}
	ERR_FAIL_COND_V(ret != 0, FAILED);

	return OK;
}

void NetSocket::_set_socket(uintptr_t p_sock, IP::Type p_ip_type, bool p_is_stream) {
	_sock = p_sock;
	_ip_type = p_ip_type;
	_is_stream = p_is_stream;
}

Error NetSocket::open(Family p_family, Type p_sock_type, IP::Type &ip_type) {
	ERR_FAIL_COND_V(p_family != Family::INET, ERR_UNAVAILABLE);
	ERR_FAIL_COND_V(is_open(), ERR_ALREADY_IN_USE);
	ERR_FAIL_COND_V(ip_type > IP::TYPE_ANY || ip_type < IP::TYPE_NONE, ERR_INVALID_PARAMETER);

	int family = ip_type == IP::TYPE_IPV4 ? AF_INET : AF_INET6;
	int protocol = p_sock_type == TYPE_TCP ? IPPROTO_TCP : IPPROTO_UDP;
	int type = p_sock_type == TYPE_TCP ? SOCK_STREAM : SOCK_DGRAM;
	_sock = socket(family, type, protocol);

	if (_sock == INVALID_SOCKET && ip_type == IP::TYPE_ANY) {
		// Careful here, changing the referenced parameter so the caller knows that we are using an IPv4 socket
		// in place of a dual stack one, and further calls to _set_sock_addr will work as expected.
		ip_type = IP::TYPE_IPV4;
		family = AF_INET;
		_sock = socket(family, type, protocol);
	}

	ERR_FAIL_COND_V(_sock == INVALID_SOCKET, FAILED);
	_ip_type = ip_type;

	if (family == AF_INET6) {
		// Select IPv4 over IPv6 mapping.
		set_ipv6_only_enabled(ip_type != IP::TYPE_ANY);
	}

	if (protocol == IPPROTO_UDP) {
		// Make sure to disable broadcasting for UDP sockets.
		// Depending on the OS, this option might or might not be enabled by default. Let's normalize it.
		set_broadcasting_enabled(false);
	}

	_is_stream = p_sock_type == TYPE_TCP;

	if (!_is_stream) {
		// Disable windows feature/bug reporting WSAECONNRESET/WSAENETRESET when
		// recv/recvfrom and an ICMP reply was received from a previous send/sendto.
		unsigned long disable = 0;
		if (ioctlsocket(_sock, SIO_UDP_CONNRESET, &disable) == SOCKET_ERROR) {
			print_verbose("Unable to turn off UDP WSAECONNRESET behavior on Windows.");
		}
		if (ioctlsocket(_sock, SIO_UDP_NETRESET, &disable) == SOCKET_ERROR) {
			// This feature seems not to be supported on wine.
			print_verbose("Unable to turn off UDP WSAENETRESET behavior on Windows.");
		}
	}
	return OK;
}

void NetSocket::close() {
	if (_sock != INVALID_SOCKET) {
		closesocket(_sock);
	}

	_sock = INVALID_SOCKET;
	_ip_type = IP::TYPE_NONE;
	_is_stream = false;
}

Error NetSocket::bind(Address p_addr) {
	ERR_FAIL_COND_V(!p_addr.is_inet(), ERR_UNAVAILABLE);
	ERR_FAIL_COND_V(!is_open(), ERR_UNCONFIGURED);
	ERR_FAIL_COND_V(!_can_use_ip(p_addr.ip(), true), ERR_INVALID_PARAMETER);

	sockaddr_storage addr;
	size_t addr_size = _winsock_set_addr_storage(&addr, p_addr.ip(), p_addr.port(), _ip_type);

	if (::bind(_sock, (struct sockaddr *)&addr, addr_size) != 0) {
		NetError err = _get_socket_error();
		print_verbose("Failed to bind socket. Error: " + itos(err) + ".");
		close();
		return ERR_UNAVAILABLE;
	}

	return OK;
}

Error NetSocket::listen(int p_max_pending) {
	ERR_FAIL_COND_V(!is_open(), ERR_UNCONFIGURED);

	if (::listen(_sock, p_max_pending) != 0) {
		_get_socket_error();
		print_verbose("Failed to listen from socket.");
		close();
		return FAILED;
	}

	return OK;
}

Error NetSocket::connect_to_host(Address p_addr) {
	ERR_FAIL_COND_V(!p_addr.is_inet(), ERR_UNAVAILABLE);
	ERR_FAIL_COND_V(!is_open(), ERR_UNCONFIGURED);
	ERR_FAIL_COND_V(!_can_use_ip(p_addr.ip(), false), ERR_INVALID_PARAMETER);

	struct sockaddr_storage addr;
	size_t addr_size = _winsock_set_addr_storage(&addr, p_addr.ip(), p_addr.port(), _ip_type);

	if (::WSAConnect(_sock, (struct sockaddr *)&addr, addr_size, nullptr, nullptr, nullptr, nullptr) != 0) {
		NetError err = _get_socket_error();

		switch (err) {
			// We are already connected.
			case ERR_NET_IS_CONNECTED:
				return OK;
			// Still waiting to connect, try again in a while.
			case ERR_NET_WOULD_BLOCK:
			case ERR_NET_IN_PROGRESS:
				return ERR_BUSY;
			default:
				print_verbose("Connection to remote host failed.");
				close();
				return FAILED;
		}
	}

	return OK;
}

Error NetSocket::poll(PollType p_type, int p_timeout) const {
	ERR_FAIL_COND_V(!is_open(), ERR_UNCONFIGURED);

	bool ready = false;
	fd_set rd, wr, ex;
	fd_set *rdp = nullptr;
	fd_set *wrp = nullptr;
	FD_ZERO(&rd);
	FD_ZERO(&wr);
	FD_ZERO(&ex);
	FD_SET(_sock, &ex);
	struct timeval timeout = { p_timeout / 1000, (p_timeout % 1000) * 1000 };
	// For blocking operation, pass nullptr timeout pointer to select.
	struct timeval *tp = nullptr;
	if (p_timeout >= 0) {
		// If timeout is non-negative, we want to specify the timeout instead.
		tp = &timeout;
	}

	switch (p_type) {
		case POLL_TYPE_IN:
			FD_SET(_sock, &rd);
			rdp = &rd;
			break;
		case POLL_TYPE_OUT:
			FD_SET(_sock, &wr);
			wrp = &wr;
			break;
		case POLL_TYPE_IN_OUT:
			FD_SET(_sock, &rd);
			FD_SET(_sock, &wr);
			rdp = &rd;
			wrp = &wr;
	}
	// WSAPoll is broken: https://daniel.haxx.se/blog/2012/10/10/wsapoll-is-broken/.
	int ret = select(1, rdp, wrp, &ex, tp);

	if (ret == SOCKET_ERROR) {
		return FAILED;
	}

	if (ret == 0) {
		return ERR_BUSY;
	}

	if (FD_ISSET(_sock, &ex)) {
		_get_socket_error();
		print_verbose("Exception when polling socket.");
		return FAILED;
	}

	if (rdp && FD_ISSET(_sock, rdp)) {
		ready = true;
	}
	if (wrp && FD_ISSET(_sock, wrp)) {
		ready = true;
	}

	return ready ? OK : ERR_BUSY;
}

Error NetSocket::recv(uint8_t *p_buffer, int p_len, int &r_read) {
	ERR_FAIL_COND_V(!is_open(), ERR_UNCONFIGURED);

	r_read = ::recv(_sock, (char *)p_buffer, p_len, 0);

	if (r_read < 0) {
		NetError err = _get_socket_error();
		if (err == ERR_NET_WOULD_BLOCK) {
			return ERR_BUSY;
		}

		if (err == ERR_NET_BUFFER_TOO_SMALL) {
			return ERR_OUT_OF_MEMORY;
		}

		return FAILED;
	}

	return OK;
}

Error NetSocket::recvfrom(uint8_t *p_buffer, int p_len, int &r_read, IPAddress &r_ip, uint16_t &r_port, bool p_peek) {
	ERR_FAIL_COND_V(!is_open(), ERR_UNCONFIGURED);

	struct sockaddr_storage from;
	socklen_t len = sizeof(struct sockaddr_storage);
	memset(&from, 0, len);

	r_read = ::recvfrom(_sock, (char *)p_buffer, p_len, p_peek ? MSG_PEEK : 0, (struct sockaddr *)&from, &len);

	if (r_read < 0) {
		NetError err = _get_socket_error();
		if (err == ERR_NET_WOULD_BLOCK) {
			return ERR_BUSY;
		}

		if (err == ERR_NET_BUFFER_TOO_SMALL) {
			return ERR_OUT_OF_MEMORY;
		}

		return FAILED;
	}

	if (from.ss_family == AF_INET) {
		struct sockaddr_in *sin_from = (struct sockaddr_in *)&from;
		r_ip.set_ipv4((uint8_t *)&sin_from->sin_addr);
		r_port = ntohs(sin_from->sin_port);
	} else if (from.ss_family == AF_INET6) {
		struct sockaddr_in6 *s6_from = (struct sockaddr_in6 *)&from;
		r_ip.set_ipv6((uint8_t *)&s6_from->sin6_addr);
		r_port = ntohs(s6_from->sin6_port);
	} else {
		// Unsupported socket family, should never happen.
		ERR_FAIL_V(FAILED);
	}

	return OK;
}

Error NetSocket::send(const uint8_t *p_buffer, int p_len, int &r_sent) {
	ERR_FAIL_COND_V(!is_open(), ERR_UNCONFIGURED);

	int flags = 0;
	r_sent = ::send(_sock, (const char *)p_buffer, p_len, flags);

	if (r_sent < 0) {
		NetError err = _get_socket_error();
		if (err == ERR_NET_WOULD_BLOCK) {
			return ERR_BUSY;
		}
		if (err == ERR_NET_BUFFER_TOO_SMALL) {
			return ERR_OUT_OF_MEMORY;
		}

		return FAILED;
	}

	return OK;
}

Error NetSocket::sendto(const uint8_t *p_buffer, int p_len, int &r_sent, IPAddress p_ip, uint16_t p_port) {
	ERR_FAIL_COND_V(!is_open(), ERR_UNCONFIGURED);

	struct sockaddr_storage addr;
	size_t addr_size = _winsock_set_addr_storage(&addr, p_ip, p_port, _ip_type);
	r_sent = ::sendto(_sock, (const char *)p_buffer, p_len, 0, (struct sockaddr *)&addr, addr_size);

	if (r_sent < 0) {
		NetError err = _get_socket_error();
		if (err == ERR_NET_WOULD_BLOCK) {
			return ERR_BUSY;
		}
		if (err == ERR_NET_BUFFER_TOO_SMALL) {
			return ERR_OUT_OF_MEMORY;
		}

		return FAILED;
	}

	return OK;
}

Error NetSocket::set_broadcasting_enabled(bool p_enabled) {
	ERR_FAIL_COND_V(!is_open(), ERR_UNCONFIGURED);
	// IPv6 has no broadcast support.
	if (_ip_type == IP::TYPE_IPV6) {
		return ERR_UNAVAILABLE;
	}

	int par = p_enabled ? 1 : 0;
	if (setsockopt(_sock, SOL_SOCKET, SO_BROADCAST, (const char *)&par, sizeof(int)) != 0) {
		WARN_PRINT("Unable to change broadcast setting.");
		return FAILED;
	}
	return OK;
}

void NetSocket::set_blocking_enabled(bool p_enabled) {
	ERR_FAIL_COND(!is_open());

	int ret = 0;
	unsigned long par = p_enabled ? 0 : 1;
	ret = ioctlsocket(_sock, FIONBIO, &par);
	if (ret != 0) {
		WARN_PRINT("Unable to change non-block mode.");
	}
}

void NetSocket::set_ipv6_only_enabled(bool p_enabled) {
	ERR_FAIL_COND(!is_open());
	// This option is only available in IPv6 sockets.
	ERR_FAIL_COND(_ip_type == IP::TYPE_IPV4);

	int par = p_enabled ? 1 : 0;
	if (setsockopt(_sock, IPPROTO_IPV6, IPV6_V6ONLY, (const char *)&par, sizeof(int)) != 0) {
		WARN_PRINT("Unable to change IPv4 address mapping over IPv6 option.");
	}
}

void NetSocket::set_tcp_no_delay_enabled(bool p_enabled) {
	ERR_FAIL_COND(!is_open());
	ERR_FAIL_COND(!_is_stream); // Not TCP.

	int par = p_enabled ? 1 : 0;
	if (setsockopt(_sock, IPPROTO_TCP, TCP_NODELAY, (const char *)&par, sizeof(int)) < 0) {
		WARN_PRINT("Unable to set TCP no delay option.");
	}
}

void NetSocket::set_reuse_address_enabled(bool p_enabled) {
	ERR_FAIL_COND(!is_open());

	// On Windows, enabling SO_REUSEADDR actually would also enable reuse port, very bad on TCP. Denying...
	// Windows does not have this option, SO_REUSEADDR in this magical world means SO_REUSEPORT
}

bool NetSocket::is_open() const {
	return _sock != INVALID_SOCKET;
}

int NetSocket::get_available_bytes() const {
	ERR_FAIL_COND_V(!is_open(), -1);

	unsigned long len;
	int ret = ioctlsocket(_sock, FIONREAD, &len);
	if (ret == -1) {
		_get_socket_error();
		print_verbose("Error when checking available bytes on socket.");
		return -1;
	}
	return len;
}

Error NetSocket::get_socket_address(Address *r_addr) const {
	ERR_FAIL_COND_V(!is_open(), FAILED);

	struct sockaddr_storage saddr;
	socklen_t len = sizeof(saddr);
	if (getsockname(_sock, (struct sockaddr *)&saddr, &len) != 0) {
		_get_socket_error();
		print_verbose("Error when reading local socket address.");
		return FAILED;
	}
	IPAddress ip;
	uint16_t port = 0;
	_winsock_set_ip_port(&saddr, &ip, &port);
	if (r_addr) {
		*r_addr = Address(ip, port);
	}
	return OK;
}

Ref<NetSocket> NetSocket::accept(Address &r_addr) {
	Ref<NetSocket> out;
	ERR_FAIL_COND_V(!is_open(), out);

	struct sockaddr_storage their_addr;
	socklen_t size = sizeof(their_addr);
	SOCKET fd = ::accept(_sock, (struct sockaddr *)&their_addr, &size);
	if (fd == INVALID_SOCKET) {
		_get_socket_error();
		print_verbose("Error when accepting socket connection.");
		return out;
	}

	IPAddress ip;
	uint16_t port = 0;
	_winsock_set_ip_port(&their_addr, &ip, &port);
	r_addr = Address(ip, port);

	Ref<NetSocket> ns = memnew(NetSocket);
	ns->_set_socket(fd, _ip_type, _is_stream);
	ns->set_blocking_enabled(false);
	return Ref<NetSocket>(ns);
}

Error NetSocket::join_multicast_group(const IPAddress &p_multi_address, const String &p_if_name) {
	return _change_multicast_group(p_multi_address, p_if_name, true);
}

Error NetSocket::leave_multicast_group(const IPAddress &p_multi_address, const String &p_if_name) {
	return _change_multicast_group(p_multi_address, p_if_name, false);
}

#endif // WINDOWS_ENABLED

#ifdef SIO_UDP_NETRESET
#undef SIO_UDP_NETRESET
#endif

#ifdef WINDOWS_ENABLED

#include "servers/display/display_server.hh"
#include "drivers/gles3/gles3_rasterizer.hh"
#include "drivers/d3d12/rendering_d3d12.hh"
#include "drivers/metal/rendering_metal.hh"
#include "drivers/vulkan/rendering_context_vulkan.hh"
#include "drivers/unix_and_audio_drivers.hh"

#include <windows.h>

typedef HRESULT(WINAPI *SetThreadDescriptionPtr)(HANDLE p_thread, PCWSTR p_thread_description);
SetThreadDescriptionPtr w10_SetThreadDescription = nullptr;

static Error set_name(const String &p_name) {
	HANDLE hThread = GetCurrentThread();
	HRESULT res = E_FAIL;
	if (w10_SetThreadDescription) {
		res = w10_SetThreadDescription(hThread, (LPCWSTR)p_name.utf16().get_data()); // Windows 10 Redstone (1607) only.
	}
	return SUCCEEDED(res) ? OK : ERR_INVALID_PARAMETER;
}

void init_thread_win() {
	w10_SetThreadDescription = (SetThreadDescriptionPtr)(void *)GetProcAddress(LoadLibraryW(L"kernel32.dll"), "SetThreadDescription");

	Thread::_set_platform_functions(set_name);
}

#endif // WINDOWS_ENABLED

// ---------------------------------------------------------------------------
// Windows MIDI Driver (MIDIDriverWinMidi)
// ---------------------------------------------------------------------------

#ifdef WINMIDI_ENABLED

void MIDIDriverWinMidi::read(
	HMIDIIN hMidiIn, UINT wMsg, DWORD_PTR dwInstance, DWORD_PTR dwParam1, DWORD_PTR dwParam2)
{
	(void)hMidiIn;
	(void)dwParam2;
	if (wMsg == MIM_DATA) {
		// For MIM_DATA: dwParam1 = wMidiMessage, dwParam2 = dwTimestamp.
		// Windows implementation has already unpacked running status and dropped any SysEx,
		// so we can just forward straight to the event.
		const uint8_t* midi_msg = (uint8_t*)&dwParam1;
		MIDIDriver::send_event((int)dwInstance, midi_msg[0], &midi_msg[1], 2);
	}
}

void MIDIDriverWinMidi::initialize() {}

void MIDIDriverWinMidi::finalize()
{
	close();
}

Error MIDIDriverWinMidi::open()
{
	ERR_FAIL_NULL_V(MIDIDriver::data, ERR_UNCONFIGURED);

	int device_index = 0;
	for (UINT i = 0; i < midiInGetNumDevs(); i++) {
		HMIDIIN midi_in;
		MIDIINCAPS caps;

		MMRESULT open_res =
			midiInOpen(&midi_in, i, (DWORD_PTR)read, (DWORD_PTR)device_index, CALLBACK_FUNCTION);
		MMRESULT caps_res = midiInGetDevCaps(i, &caps, sizeof(MIDIINCAPS));

		if (open_res == MMSYSERR_NOERROR) {
			midiInStart(midi_in);
			MIDIDriver::data->winmidi_inputs.push_back((void*)midi_in);
			if (caps_res == MMSYSERR_NOERROR) {
				MIDIDriver::add_connected_input(caps.szPname);
			}
			else {
				MIDIDriver::add_connected_input("ERROR");
			}
			device_index++;
		}
		else {
			char err[256];
			midiInGetErrorText(open_res, err, 256);
			ERR_PRINT("midiInOpen error: " + String(err));

			if (caps_res == MMSYSERR_NOERROR) {
				ERR_PRINT("Can't open MIDI device \"" + String(caps.szPname) +
						  "\", is it being used by another application?");
			}
		}
	}

	return OK;
}

void MIDIDriverWinMidi::close()
{
	if (MIDIDriver::data == nullptr) {
		return;
	}

	for (int i = 0; i < MIDIDriver::data->winmidi_inputs.size(); i++) {
		HMIDIIN midi_in = (HMIDIIN)MIDIDriver::data->winmidi_inputs[i];
		midiInStop(midi_in);
		midiInClose(midi_in);
	}
	MIDIDriver::data->winmidi_inputs.clear();
	MIDIDriver::clear_connected_inputs();
}

#endif // WINMIDI_ENABLED

// ---------------------------------------------------------------------------
// PNG Image Loader & Resource Saver (PNGDriverCommon)
// ---------------------------------------------------------------------------

#include <png.h>

namespace PNGDriverCommon
{

// Print any warnings.
// On error, set explain and return true.
// Call should be wrapped in ERR_FAIL_COND
static bool check_error(const png_image& image)
{
	const png_uint_32 failed = PNG_IMAGE_FAILED(image);
	if (failed & PNG_IMAGE_ERROR) {
		return true;
	}
	else if (failed) {
#ifdef TOOLS_ENABLED
		// suppress this warning, to avoid log spam when opening assetlib
		const static char* const noisy = "iCCP: known incorrect sRGB profile";
		if (Engine::is_editor_hint() && !strcmp(image.message, noisy)) {
			return false;
		}
#endif
		WARN_PRINT(image.message);
	}
	return false;
}

Error png_to_image(const uint8_t* p_source, size_t p_size, bool p_force_linear, Ref<Image> p_image)
{
	png_image png_img;
	memset(&png_img, 0, sizeof(png_img));
	png_img.version = PNG_IMAGE_VERSION;

	// fetch image properties
	int success = png_image_begin_read_from_memory(&png_img, p_source, p_size);
	ERR_FAIL_COND_V_MSG(check_error(png_img), ERR_FILE_CORRUPT, png_img.message);
	ERR_FAIL_COND_V(!success, ERR_FILE_CORRUPT);

	// flags to be masked out of input format to give target format
	const png_uint_32 format_mask = ~(
		// convert component order to RGBA
		PNG_FORMAT_FLAG_BGR |
		PNG_FORMAT_FLAG_AFIRST
		// convert 16 bit components to 8 bit
		| PNG_FORMAT_FLAG_LINEAR
		// convert indexed image to direct color
		| PNG_FORMAT_FLAG_COLORMAP);

	png_img.format &= format_mask;

	Image::Format dest_format;
	switch (png_img.format) {
	case PNG_FORMAT_GRAY:
		dest_format = Image::FORMAT_L8;
		break;
	case PNG_FORMAT_GA:
		dest_format = Image::FORMAT_LA8;
		break;
	case PNG_FORMAT_RGB:
		dest_format = Image::FORMAT_RGB8;
		break;
	case PNG_FORMAT_RGBA:
		dest_format = Image::FORMAT_RGBA8;
		break;
	default:
		png_image_free(&png_img); // only required when we return before finish_read
		ERR_PRINT("Unsupported png format.");
		return ERR_UNAVAILABLE;
	}

	if (!p_force_linear) {
		// assume 16 bit pngs without sRGB or gAMA chunks are in sRGB format
		png_img.flags |= PNG_IMAGE_FLAG_16BIT_sRGB;
	}

	const png_uint_32 stride = PNG_IMAGE_ROW_STRIDE(png_img);
	Vector<uint8_t> buffer;
	Error err = buffer.resize(PNG_IMAGE_BUFFER_SIZE(png_img, stride));
	if (err) {
		png_image_free(&png_img); // only required when we return before finish_read
		return err;
	}
	uint8_t* writer = buffer.ptrw();

	// read image data to buffer and release libpng resources
	success = png_image_finish_read(&png_img, nullptr, writer, stride, nullptr);
	ERR_FAIL_COND_V_MSG(check_error(png_img), ERR_FILE_CORRUPT, png_img.message);
	ERR_FAIL_COND_V(!success, ERR_FILE_CORRUPT);

	p_image->set_data(png_img.width, png_img.height, false, dest_format, buffer);

	return OK;
}

Error image_to_png(const Ref<Image>& p_image, Vector<uint8_t>& p_buffer)
{
	ERR_FAIL_COND_V(p_image.is_null() || p_image->is_empty(), ERR_INVALID_PARAMETER);
	Ref<Image> source_image = Image::create_from_data(p_image->get_width(), p_image->get_height(),
		p_image->has_mipmaps(), p_image->get_format(), p_image->get_data());
	if (source_image->is_compressed()) {
		source_image->decompress();
	}
	ERR_FAIL_COND_V(source_image->is_compressed(), ERR_INVALID_PARAMETER);

	png_uint_32 png_format = 0;
	switch (source_image->get_format()) {
	case Image::FORMAT_L8:
		png_format = PNG_FORMAT_GRAY;
		break;
	case Image::FORMAT_LA8:
		png_format = PNG_FORMAT_GA;
		break;
	case Image::FORMAT_RGB8:
		png_format = PNG_FORMAT_RGB;
		break;
	case Image::FORMAT_RGBA8:
		png_format = PNG_FORMAT_RGBA;
		break;
	default:
		if (source_image->detect_alpha() != Image::ALPHA_NONE) {
			source_image->convert(Image::FORMAT_RGBA8);
			png_format = PNG_FORMAT_RGBA;
		} else {
			source_image->convert(Image::FORMAT_RGB8);
			png_format = PNG_FORMAT_RGB;
		}
		break;
	}

	png_image png_img;
	memset(&png_img, 0, sizeof(png_img));
	png_img.version = PNG_IMAGE_VERSION;
	png_img.width = source_image->get_width();
	png_img.height = source_image->get_height();
	png_img.format = png_format;

	const uint8_t* reader = source_image->ptr();
	png_alloc_size_t compressed_size = 0;
	int ok = png_image_write_to_memory(&png_img, nullptr, &compressed_size, 0, reader, 0, nullptr);
	ERR_FAIL_COND_V_MSG(check_error(png_img), FAILED, png_img.message);
	ERR_FAIL_COND_V(!ok || compressed_size == 0, FAILED);

	const size_t begin_ofs = p_buffer.size();
	Error err = p_buffer.resize(begin_ofs + compressed_size);
	if (err != OK) {
		png_image_free(&png_img);
		return err;
	}

	ok = png_image_write_to_memory(
		&png_img, p_buffer.ptrw() + begin_ofs, &compressed_size, 0, reader, 0, nullptr);
	ERR_FAIL_COND_V_MSG(check_error(png_img), FAILED, png_img.message);
	ERR_FAIL_COND_V(!ok, FAILED);

	p_buffer.resize(begin_ofs + compressed_size);
	return OK;
}

} // namespace PNGDriverCommon

static Error _png_load_image(Ref<Image> p_image, Ref<FileAccess> f, uint32_t p_flags, float p_scale) {
	const uint64_t buffer_size = f->get_length();
	Vector<uint8_t> file_buffer;
	Error err = file_buffer.resize(buffer_size);
	if (err) {
		return err;
	}
	{
		uint8_t *writer = file_buffer.ptrw();
		f->get_buffer(writer, buffer_size);
	}
	const uint8_t *reader = file_buffer.ptr();
	return PNGDriverCommon::png_to_image(reader, buffer_size, p_flags & ImageFormatLoader::FLAG_FORCE_LINEAR, p_image);
}

static Ref<Image> _png_load_mem(const uint8_t *p_png, int p_size) {
	Ref<Image> img;
	img.instantiate();
	Error err = PNGDriverCommon::png_to_image(p_png, p_size, false, img);
	ERR_FAIL_COND_V(err, Ref<Image>());
	return img;
}

static Ref<Image> _png_unpack_mem(const uint8_t *p_png, int p_size) {
	ERR_FAIL_COND_V(p_size < 4, Ref<Image>());
	ERR_FAIL_COND_V(p_png[0] != 'P' || p_png[1] != 'N' || p_png[2] != 'G' || p_png[3] != ' ', Ref<Image>());
	return _png_load_mem(&p_png[4], p_size - 4);
}

static Ref<Image> _png_lossless_unpack(const Vector<uint8_t> &p_data) {
	return _png_unpack_mem(p_data.ptr(), p_data.size());
}

static Vector<uint8_t> _png_lossless_pack(const Ref<Image> &p_image) {
	Vector<uint8_t> out_buffer;
	if (out_buffer.resize(4) != OK) {
		ERR_FAIL_V(Vector<uint8_t>());
	}
	{
		uint8_t *writer = out_buffer.ptrw();
		memcpy(writer, "PNG ", 4);
	}
	Error err = PNGDriverCommon::image_to_png(p_image, out_buffer);
	if (err) {
		ERR_FAIL_V(Vector<uint8_t>());
	}
	return out_buffer;
}

static Error _png_save_image(const String& p_path, const Ref<Image>& p_img)
{
	Vector<uint8_t> buffer;
	Error err = PNGDriverCommon::image_to_png(p_img, buffer);
	ERR_FAIL_COND_V_MSG(err, err, "Can't convert image to PNG.");
	Ref<FileAccess> file = FileAccess::open(p_path, FileAccess::WRITE, &err);
	ERR_FAIL_COND_V_MSG(err, err, vformat("Can't save PNG at path: '%s'.", p_path));
	file->store_buffer(buffer.ptr(), buffer.size());
	if (file->get_error() != OK && file->get_error() != ERR_FILE_EOF) {
		return ERR_CANT_CREATE;
	}
	return OK;
}

static Vector<uint8_t> _png_save_image_to_buffer(const Ref<Image>& p_img)
{
	Vector<uint8_t> buffer;
	Error err = PNGDriverCommon::image_to_png(p_img, buffer);
	ERR_FAIL_COND_V_MSG(err, Vector<uint8_t>(), "Can't convert image to PNG.");
	return buffer;
}

static Error _png_save_resource(
	const Ref<Resource>& p_resource, const String& p_path, uint32_t p_flags)
{
	Ref<ImageTexture> texture = p_resource;
	ERR_FAIL_COND_V_MSG(texture.is_null(), ERR_INVALID_PARAMETER, "Can't save invalid texture as PNG.");
	ERR_FAIL_COND_V_MSG(!texture->get_width(), ERR_INVALID_PARAMETER, "Can't save empty texture as PNG.");
	return _png_save_image(p_path, texture->get_image());
}

// ---------------------------------------------------------------------------
// SDL3 Joypad Driver (JoypadSDL)
// ---------------------------------------------------------------------------

#if defined(SDL_ENABLED)

#ifdef SDL_ENABLED

#include <SDL3/SDL.h>
#include <SDL3/SDL_error.h>
#include <SDL3/SDL_events.h>
#include <SDL3/SDL_gamepad.h>
#include <SDL3/SDL_iostream.h>
#include <SDL3/SDL_joystick.h>

// Macro to skip the SDL joystick event handling if the device is an SDL gamepad, because
// there are separate events for SDL gamepads
#define SKIP_EVENT_FOR_GAMEPAD                                                                     \
	if (SDL_IsGamepad(sdl_event.jdevice.which)) {                                                  \
		continue;                                                                                  \
	}

JoypadSDL::~JoypadSDL()
{
	// Process any remaining input events
	process_events();
	for (int i = 0; i < Input::JOYPADS_MAX; i++) {
		if (joypads[i].attached) {
			close_joypad(i);
		}
	}
	SDL_Quit();
}

Error JoypadSDL::initialize()
{
	SDL_SetHint(SDL_HINT_JOYSTICK_THREAD, "1");
	SDL_SetHint(SDL_HINT_NO_SIGNAL_HANDLERS, "1");
	ERR_FAIL_COND_V_MSG(!SDL_Init(SDL_INIT_JOYSTICK | SDL_INIT_GAMEPAD), FAILED, SDL_GetError());

	// Add Godot's mapping database from memory
	int i = 0;
	while (DefaultControllerMappings::mappings[i]) {
		String mapping_string = DefaultControllerMappings::mappings[i++];
		CharString data = mapping_string.utf8();
		SDL_IOStream* rw = SDL_IOFromMem((void*)data.ptr(), data.size());
		SDL_AddGamepadMappingsFromIO(rw, true);
	}

	// Make sure that we handle already connected joypads when the driver is initialized.
	process_events();

	print_verbose("SDL: Init OK!");
	return OK;
}

void JoypadSDL::process_events()
{
	// Update rumble first for it to be applied when we handle SDL events
	for (int i = 0; i < Input::JOYPADS_MAX; i++) {
		Joypad& joy = joypads[i];
		if (joy.attached && joy.supports_force_feedback) {
			uint64_t timestamp = Input::get_joy_vibration_timestamp(i);

			// Update the joypad rumble only if there was a new vibration request
			if (timestamp > joy.ff_effect_timestamp) {
				joy.ff_effect_timestamp = timestamp;

				SDL_Joystick* sdl_joy = SDL_GetJoystickFromID(joypads[i].instance_id);
				Vector2 strength = Input::get_joy_vibration_strength(i);
				// Invalid values for strength are filtered by Input::start_joy_vibration().

				float duration = Input::get_joy_vibration_duration(i);
				Uint32 duration_ms = 0;
				if (duration < 0.0f) {
					continue; // Invalid duration.
				}
				else if (duration == 0.0f) {
					duration_ms = 0xFFFF; // SDL_MAX_RUMBLE_DURATION_MS
				}
				else {
					duration_ms = duration * 1000;
				}

				/*
					If the vibration was requested to start, SDL_RumbleJoystick will start it.
					If the vibration was requested to stop, strength and duration will be 0, so SDL
				   will stop the rumble.

					Here strength.y goes first and then strength.x, because
				   Input.get_joy_vibration_strength().x is vibration's weak magnitude (high
				   frequency rumble), and .y is strong magnitude (low frequency rumble),
					SDL_RumbleJoystick takes low frequency rumble first and then high frequency
				   rumble.

					Rumble strength goes from 0 to 0xFFFF.
				*/
				SDL_RumbleJoystick(
					sdl_joy, strength.y * UINT16_MAX, strength.x * UINT16_MAX, duration_ms);
			}
		}
	}

	SDL_Event sdl_event;
	while (SDL_PollEvent(&sdl_event)) {
		// A new joypad was attached
		if (sdl_event.type == SDL_EVENT_JOYSTICK_ADDED) {
			int joy_id = Input::get_unused_joy_id();
			if (joy_id == -1) {
				// There is no space for more joypads...
				print_error("A new joypad was attached but couldn't allocate a new id for it "
							"because joypad limit was reached.");
			}
			else {
				SDL_Joystick* joy = nullptr;
				SDL_Gamepad* gamepad = nullptr;
				String device_name;

				// Gamepads must be opened with SDL_OpenGamepad to get their special remapped events
				if (SDL_IsGamepad(sdl_event.jdevice.which)) {
					gamepad = SDL_OpenGamepad(sdl_event.jdevice.which);

					ERR_CONTINUE_MSG(!gamepad, vformat("Error opening gamepad at index %d: %s",
												   sdl_event.jdevice.which, SDL_GetError()));

					device_name = SDL_GetGamepadName(gamepad);
					joy = SDL_GetGamepadJoystick(gamepad);

					print_verbose(
						vformat("SDL: Gamepad %s connected", SDL_GetGamepadName(gamepad)));
				}
				else {
					joy = SDL_OpenJoystick(sdl_event.jdevice.which);
					ERR_CONTINUE_MSG(!joy, vformat("Error opening joystick at index %d: %s",
											   sdl_event.jdevice.which, SDL_GetError()));

					device_name = SDL_GetJoystickName(joy);

					print_verbose(vformat("SDL: Joystick %s connected", SDL_GetJoystickName(joy)));
				}

				const int MAX_GUID_SIZE = 64;
				char guid[MAX_GUID_SIZE] = {};
				SDL_GUID joy_guid = SDL_GetJoystickGUID(joy);
				SDL_GUIDToString(joy_guid, guid, MAX_GUID_SIZE);
				SDL_PropertiesID propertiesID = SDL_GetJoystickProperties(joy);

				joypads[joy_id].attached = true;
				joypads[joy_id].instance_id = sdl_event.jdevice.which;
				joypads[joy_id].supports_force_feedback = SDL_GetBooleanProperty(
					propertiesID, SDL_PROP_JOYSTICK_CAP_RUMBLE_BOOLEAN, false);
				joypads[joy_id].guid = String(String(guid));
				joypads[joy_id].has_sensors =
					SDL_GamepadHasSensor(gamepad, SDL_SENSOR_ACCEL) ||
					SDL_GamepadHasSensor(gamepad, SDL_SENSOR_GYRO);

				sdl_instance_id_to_joypad_id.insert(sdl_event.jdevice.which, joy_id);

				const String serial = String(SDL_GetJoystickSerial(joy));

#if defined(WINDOWS_ENABLED) || defined(LINUXBSD_ENABLED) || defined(MACOS_ENABLED)
				const uint64_t steam_handle = SDL_GetGamepadSteamHandle(gamepad);
#endif

#ifdef WINDOWS_ENABLED
				const int player_index = SDL_GetJoystickPlayerIndex(joy);
				if (player_index >= 0 &&
					joy_guid.data[14] == 'x') { // See also "SDL_IsJoystickXInput" in
												// "thirdparty/sdl/joystick/SDL_joystick.c".
					// For XInput controllers SDL_GetJoystickPlayerIndex returns the XInput user
					// index.
					joypad_info["xinput_index"] = itos(player_index);
				}
#endif

				Input::set_joy_features(joy_id, &joypads[joy_id]);

				if (joypads[joy_id].has_sensors) {
					// Data rate for all sensors should be the same.
					Input::set_joy_motion_sensors_rate(
						joy_id, SDL_GetGamepadSensorDataRate(gamepad, SDL_SENSOR_ACCEL));
				}
			}
			// An event for an attached joypad
		}
		else if (sdl_event.type >= SDL_EVENT_JOYSTICK_AXIS_MOTION &&
				   sdl_event.type < SDL_EVENT_FINGER_DOWN &&
				   sdl_instance_id_to_joypad_id.has(sdl_event.jdevice.which)) {
			int joy_id = sdl_instance_id_to_joypad_id.get(sdl_event.jdevice.which);

			switch (sdl_event.type) {
			case SDL_EVENT_JOYSTICK_REMOVED:
				close_joypad(joy_id);
				break;

			case SDL_EVENT_JOYSTICK_AXIS_MOTION:
				SKIP_EVENT_FOR_GAMEPAD;

				Input::joy_axis(joy_id,
					static_cast<JoyAxis>(
						sdl_event.jaxis.axis), // Godot joy axis constants are already intentionally
											   // the same as SDL's
					((sdl_event.jaxis.value - SDL_JOYSTICK_AXIS_MIN) /
							(float)(SDL_JOYSTICK_AXIS_MAX - SDL_JOYSTICK_AXIS_MIN) -
						0.5f) *
						2.0f);
				break;

			case SDL_EVENT_JOYSTICK_BUTTON_UP:
			case SDL_EVENT_JOYSTICK_BUTTON_DOWN:
				SKIP_EVENT_FOR_GAMEPAD;

				// Some devices report pressing buttons with indices like 232+, 241+, etc. that are
				// not valid, so we ignore them here.
				if (sdl_event.jbutton.button >= (int)JoyButton::MAX) {
					continue;
				}

				Input::joy_button(joy_id,
					static_cast<JoyButton>(
						sdl_event.jbutton
							.button), // Godot button constants are intentionally the same as SDL's,
									  // so we can just straight up use them
					sdl_event.jbutton.down);
				break;

			case SDL_EVENT_JOYSTICK_HAT_MOTION:
				SKIP_EVENT_FOR_GAMEPAD;

				Input::joy_hat(joy_id,
					(uint32_t)sdl_event.jhat.value // Godot hat masks are identical to SDL hat
												   // masks, so we can just use them as-is.
				);
				break;

			case SDL_EVENT_GAMEPAD_AXIS_MOTION: {
				float axis_value;

				if (sdl_event.gaxis.axis == SDL_GAMEPAD_AXIS_LEFT_TRIGGER ||
					sdl_event.gaxis.axis == SDL_GAMEPAD_AXIS_RIGHT_TRIGGER) {
					// Gamepad triggers go from 0 to SDL_JOYSTICK_AXIS_MAX
					axis_value = sdl_event.gaxis.value / (float)SDL_JOYSTICK_AXIS_MAX;
				}
				else {
					// Other axis go from SDL_JOYSTICK_AXIS_MIN to SDL_JOYSTICK_AXIS_MAX
					axis_value = ((sdl_event.gaxis.value - SDL_JOYSTICK_AXIS_MIN) /
										 (float)(SDL_JOYSTICK_AXIS_MAX - SDL_JOYSTICK_AXIS_MIN) -
									 0.5f) *
								 2.0f;
				}

				Input::joy_axis(joy_id,
					static_cast<JoyAxis>(
						sdl_event.gaxis.axis), // Godot joy axis constants are already intentionally
											   // the same as SDL's
					axis_value);
			} break;

			// Do note SDL gamepads do not have separate events for the dpad
			case SDL_EVENT_GAMEPAD_BUTTON_UP:
			case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
				Input::joy_button(joy_id,
					static_cast<JoyButton>(
						sdl_event.gbutton
							.button), // Godot button constants are intentionally the same as SDL's,
									  // so we can just straight up use them
					sdl_event.gbutton.down);
				break;

			case SDL_EVENT_GAMEPAD_TOUCHPAD_DOWN:
			case SDL_EVENT_GAMEPAD_TOUCHPAD_MOTION:
			case SDL_EVENT_GAMEPAD_TOUCHPAD_UP:
				Input::joy_touchpad(joy_id, sdl_event.gtouchpad.touchpad,
					sdl_event.gtouchpad.finger,
					Vector2(sdl_event.gtouchpad.x, sdl_event.gtouchpad.y),
					sdl_event.gtouchpad.pressure, sdl_event.type != SDL_EVENT_GAMEPAD_TOUCHPAD_UP);
				break;
			}
		}
	}

	for (int i = 0; i < Input::JOYPADS_MAX; i++) {
		Joypad& joy = joypads[i];
		if (!joy.attached || !joy.has_sensors) {
			continue;
		}
		SDL_Gamepad* gamepad = SDL_GetGamepadFromID(joy.instance_id);
		// gamepad should not be NULL since joy.has_sensors is true here.

		float accel_data[3];
		float gyro_data[3];
		SDL_GetGamepadSensorData(gamepad, SDL_SENSOR_ACCEL, accel_data, 3);
		SDL_GetGamepadSensorData(gamepad, SDL_SENSOR_GYRO, gyro_data, 3);

		Input::joy_motion_sensors(i,
			Vector3(-accel_data[0], -accel_data[1], -accel_data[2]),
			Vector3(gyro_data[0], gyro_data[1], gyro_data[2]));
	}
}

void JoypadSDL::close_joypad(int p_pad_idx)
{
	int sdl_instance_idx = joypads[p_pad_idx].instance_id;

	joypads[p_pad_idx].attached = false;
	sdl_instance_id_to_joypad_id.erase(sdl_instance_idx);

	if (SDL_IsGamepad(sdl_instance_idx)) {
		SDL_Gamepad* gamepad = SDL_GetGamepadFromID(sdl_instance_idx);
		SDL_CloseGamepad(gamepad);
	}
	else {
		SDL_Joystick* joy = SDL_GetJoystickFromID(sdl_instance_idx);
		SDL_CloseJoystick(joy);
	}
}

bool JoypadSDL::joypad_has_light(const Joypad& p_joy)
{
	SDL_Joystick* joystick = joypad_get_sdl_joystick(p_joy);
	SDL_PropertiesID properties_id = SDL_GetJoystickProperties(joystick);
	if (properties_id == 0) {
		return false;
	}
	return SDL_GetBooleanProperty(properties_id, SDL_PROP_JOYSTICK_CAP_RGB_LED_BOOLEAN, false) ||
		   SDL_GetBooleanProperty(properties_id, SDL_PROP_JOYSTICK_CAP_MONO_LED_BOOLEAN, false);
}

void JoypadSDL::joypad_set_light(const Joypad& p_joy, const Color& p_color)
{
	SDL_SetJoystickLED(joypad_get_sdl_joystick(p_joy), p_color.get_r8(), p_color.get_g8(), p_color.get_b8());
}

bool JoypadSDL::joypad_has_motion_sensors(const Joypad& p_joy) { return p_joy.has_sensors; }

void JoypadSDL::joypad_set_motion_sensors_enabled(const Joypad& p_joy, bool p_enable)
{
	SDL_Gamepad* gamepad = joypad_get_sdl_gamepad(p_joy);
	SDL_SetGamepadSensorEnabled(gamepad, SDL_SENSOR_ACCEL, p_enable);
	SDL_SetGamepadSensorEnabled(gamepad, SDL_SENSOR_GYRO, p_enable);
}

bool JoypadSDL::joypad_has_vibration(const Joypad& p_joy) { return p_joy.supports_force_feedback; }

int JoypadSDL::joypad_get_num_touchpads(const Joypad& p_joy)
{
	return SDL_GetNumGamepadTouchpads(joypad_get_sdl_gamepad(p_joy));
}

SDL_Joystick* JoypadSDL::joypad_get_sdl_joystick(const Joypad& p_joy)
{
	return SDL_GetJoystickFromID(p_joy.instance_id);
}

SDL_Gamepad* JoypadSDL::joypad_get_sdl_gamepad(const Joypad& p_joy)
{
	return SDL_GetGamepadFromID(p_joy.instance_id);
}

#endif // SDL_ENABLED
#endif // defined(SDL_ENABLED)


// ---------------------------------------------------------------------------
// Vulkan Context Driver (RenderingContextDriverVulkan)
// ---------------------------------------------------------------------------

#ifdef VULKAN_ENABLED
#include <drivers/vulkan/godot_vulkan.h>
#ifdef VULKAN_ENABLED

#include <vk_enum_string_helper.h>

#if defined(VK_TRACK_DRIVER_MEMORY)
// Driver memory tracking
// Total driver memory and allocation amount.
SafeNumeric<size_t> driver_memory_total_memory;
SafeNumeric<size_t> driver_memory_total_alloc_count;
// Amount of driver memory for every object type.
SafeNumeric<size_t>
	driver_memory_tracker[RenderingContextDriverVulkan::VK_TRACKED_OBJECT_TYPE_COUNT]
						 [RenderingContextDriverVulkan::VK_TRACKED_SYSTEM_ALLOCATION_SCOPE_COUNT];
// Amount of allocations for every object type.
SafeNumeric<uint32_t> driver_memory_allocation_count
	[RenderingContextDriverVulkan::VK_TRACKED_OBJECT_TYPE_COUNT]
	[RenderingContextDriverVulkan::VK_TRACKED_SYSTEM_ALLOCATION_SCOPE_COUNT];
#endif

#if defined(VK_TRACK_DEVICE_MEMORY)
// Device memory report
// Total device memory and allocation amount.
HashMap<uint64_t, size_t> memory_report_table;
// Total memory and allocation amount.
SafeNumeric<uint64_t> memory_report_total_memory;
SafeNumeric<uint64_t> memory_report_total_alloc_count;
// Amount of device memory for every object type.
SafeNumeric<size_t>
	memory_report_mem_usage[RenderingContextDriverVulkan::VK_TRACKED_OBJECT_TYPE_COUNT];
// Amount of device memory allocations for every object type.
SafeNumeric<size_t>
	memory_report_allocation_count[RenderingContextDriverVulkan::VK_TRACKED_OBJECT_TYPE_COUNT];
#endif

const char* RenderingContextDriverVulkan::get_tracked_object_name(uint32_t p_type_index) const
{
#if defined(VK_TRACK_DRIVER_MEMORY) || defined(VK_TRACK_DEVICE_MEMORY)
	static constexpr const char* vkTrackedObjectTypeNames[] = {"UNKNOWN", "INSTANCE",
		"PHYSICAL_DEVICE", "DEVICE", "QUEUE", "SEMAPHORE", "COMMAND_BUFFER", "FENCE",
		"DEVICE_MEMORY", "BUFFER", "IMAGE", "EVENT", "QUERY_POOL", "BUFFER_VIEW", "IMAGE_VIEW",
		"SHADER_MODULE", "PIPELINE_CACHE", "PIPELINE_LAYOUT", "RENDER_PASS", "PIPELINE",
		"DESCRIPTOR_SET_LAYOUT", "SAMPLER", "DESCRIPTOR_POOL", "DESCRIPTOR_SET", "FRAMEBUFFER",
		"COMMAND_POOL", "DESCRIPTOR_UPDATE_TEMPLATE_KHR", "SURFACE_KHR", "SWAPCHAIN_KHR",
		"DEBUG_UTILS_MESSENGER_EXT", "DEBUG_REPORT_CALLBACK_EXT", "ACCELERATION_STRUCTURE",
		"VMA_BUFFER_OR_IMAGE"};

	return vkTrackedObjectTypeNames[p_type_index];
#else
	return "VK_TRACK_*_MEMORY disabled at build time";
#endif
}

#if defined(VK_TRACK_DRIVER_MEMORY) || defined(VK_TRACK_DEVICE_MEMORY)
uint64_t RenderingContextDriverVulkan::get_tracked_object_type_count() const
{
	return VK_TRACKED_OBJECT_TYPE_COUNT;
}
#endif

#if defined(VK_TRACK_DRIVER_MEMORY) || defined(VK_TRACK_DEVICE_MEMORY)
RenderingContextDriverVulkan::VkTrackedObjectType vk_object_to_tracked_object(VkObjectType p_type)
{
	if (p_type > VK_OBJECT_TYPE_COMMAND_POOL &&
		p_type != (VkObjectType)RenderingContextDriverVulkan::VK_TRACKED_OBJECT_TYPE_VMA) {
		switch (p_type) {
		case VK_OBJECT_TYPE_DESCRIPTOR_UPDATE_TEMPLATE:
			return RenderingContextDriverVulkan::VK_TRACKED_OBJECT_DESCRIPTOR_UPDATE_TEMPLATE_KHR;
		case VK_OBJECT_TYPE_SURFACE_KHR:
			return RenderingContextDriverVulkan::VK_TRACKED_OBJECT_TYPE_SURFACE;
		case VK_OBJECT_TYPE_SWAPCHAIN_KHR:
			return RenderingContextDriverVulkan::VK_TRACKED_OBJECT_TYPE_SWAPCHAIN;
		case VK_OBJECT_TYPE_DEBUG_UTILS_MESSENGER_EXT:
			return RenderingContextDriverVulkan::VK_TRACKED_OBJECT_TYPE_DEBUG_UTILS_MESSENGER_EXT;
		case VK_OBJECT_TYPE_DEBUG_REPORT_CALLBACK_EXT:
			return RenderingContextDriverVulkan::VK_TRACKED_OBJECT_TYPE_DEBUG_REPORT_CALLBACK_EXT;
		case VK_OBJECT_TYPE_ACCELERATION_STRUCTURE_KHR:
		case VK_OBJECT_TYPE_ACCELERATION_STRUCTURE_NV:
			return RenderingContextDriverVulkan::VK_TRACKED_OBJECT_TYPE_ACCELERATION_STRUCTURE;
		default:
			_err_print_error(FUNCTION_STR, __FILE__, __LINE__,
				"Unknown VkObjectType enum value " + itos((uint32_t)p_type) +
					".Please add it to VkTrackedObjectType, switch statement in "
					"vk_object_to_tracked_object and get_tracked_object_name.",
				(int)p_type);
			return (RenderingContextDriverVulkan::VkTrackedObjectType)VK_OBJECT_TYPE_UNKNOWN;
		}
	}

	return (RenderingContextDriverVulkan::VkTrackedObjectType)p_type;
}
#endif

#if defined(VK_TRACK_DEVICE_MEMORY)
uint64_t RenderingContextDriverVulkan::get_device_total_memory() const
{
	return memory_report_total_memory.get();
}

uint64_t RenderingContextDriverVulkan::get_device_allocation_count() const
{
	return memory_report_total_alloc_count.get();
}

uint64_t RenderingContextDriverVulkan::get_device_memory_by_object_type(uint32_t p_type) const
{
	return memory_report_mem_usage[p_type].get();
}

uint64_t RenderingContextDriverVulkan::get_device_allocs_by_object_type(uint32_t p_type) const
{
	return memory_report_allocation_count[p_type].get();
}
#endif

#if defined(VK_TRACK_DRIVER_MEMORY)
uint64_t RenderingContextDriverVulkan::get_driver_total_memory() const
{
	return driver_memory_total_memory.get();
}

uint64_t RenderingContextDriverVulkan::get_driver_allocation_count() const
{
	return driver_memory_total_alloc_count.get();
}

uint64_t RenderingContextDriverVulkan::get_driver_memory_by_object_type(uint32_t p_type) const
{
	uint64_t ret = 0;
	for (uint32_t i = 0; i < VK_TRACKED_SYSTEM_ALLOCATION_SCOPE_COUNT; i++) {
		ret += driver_memory_tracker[p_type][i].get();
	}

	return ret;
}

uint64_t RenderingContextDriverVulkan::get_driver_allocs_by_object_type(uint32_t p_type) const
{
	uint64_t ret = 0;
	for (uint32_t i = 0; i < VK_TRACKED_SYSTEM_ALLOCATION_SCOPE_COUNT; i++) {
		ret += driver_memory_allocation_count[p_type][i].get();
	}

	return ret;
}
#endif

#if defined(VK_TRACK_DEVICE_MEMORY)
void RenderingContextDriverVulkan::memory_report_callback(
	const VkDeviceMemoryReportCallbackDataEXT* p_callback_data, void* p_user_data)
{
	if (!p_callback_data) {
		return;
	}
	const RenderingContextDriverVulkan::VkTrackedObjectType obj_type =
		vk_object_to_tracked_object(p_callback_data->objectType);
	uint64_t obj_id = p_callback_data->memoryObjectId;

	if (p_callback_data->type == VK_DEVICE_MEMORY_REPORT_EVENT_TYPE_ALLOCATE_EXT) {
		// Realloc, update size
		if (memory_report_table.has(obj_id)) {
			memory_report_total_memory.sub(memory_report_table[obj_id]);
			memory_report_mem_usage[obj_type].sub(memory_report_table[obj_id]);

			memory_report_total_memory.add(p_callback_data->size);
			memory_report_mem_usage[obj_type].add(p_callback_data->size);

			memory_report_table[p_callback_data->memoryObjectId] = p_callback_data->size;
		}
		else {
			memory_report_table[obj_id] = p_callback_data->size;

			memory_report_total_alloc_count.increment();
			memory_report_allocation_count[obj_type].increment();
			memory_report_mem_usage[obj_type].add(p_callback_data->size);
			memory_report_total_memory.add(p_callback_data->size);
		}
	}
	else if (p_callback_data->type == VK_DEVICE_MEMORY_REPORT_EVENT_TYPE_FREE_EXT) {
		if (memory_report_table.has(obj_id)) {
			memory_report_total_alloc_count.decrement();
			memory_report_allocation_count[obj_type].decrement();
			memory_report_mem_usage[obj_type].sub(p_callback_data->size);
			memory_report_total_memory.sub(p_callback_data->size);

			memory_report_table.remove(memory_report_table.find(obj_id));
		}
	}
}
#endif

VkAllocationCallbacks* RenderingContextDriverVulkan::get_allocation_callbacks(VkObjectType p_type)
{
#if !defined(VK_TRACK_DRIVER_MEMORY)
	return nullptr;
#else
	if (!Engine::is_extra_gpu_memory_tracking_enabled()) {
		return nullptr;
	}

#ifdef _MSC_VER
#define LAMBDA_VK_CALL_CONV
#else
#define LAMBDA_VK_CALL_CONV VKAPI_PTR
#endif

	using TrackedMemHeader = Pair<size_t, Pair<VkSystemAllocationScope, VkTrackedObjectType>>;

	VkAllocationCallbacks tracking_callbacks = {
		// Allocation function
		nullptr,
		[](void* p_user_data, size_t size, size_t alignment,
			VkSystemAllocationScope allocation_scope) LAMBDA_VK_CALL_CONV -> void* {
			static constexpr size_t tracking_data_size = 32;
			VkTrackedObjectType type = static_cast<VkTrackedObjectType>(
				*reinterpret_cast<VkTrackedObjectType*>(p_user_data));

			driver_memory_total_memory.add(size);
			driver_memory_total_alloc_count.increment();
			driver_memory_tracker[type][allocation_scope].add(size);
			driver_memory_allocation_count[type][allocation_scope].increment();

			alignment = MAX(alignment, tracking_data_size);

			uint8_t* ret = reinterpret_cast<uint8_t*>(
				Memory::alloc_aligned_static(size + alignment, alignment));
			if (ret == nullptr) {
				return nullptr;
			}

			// Track allocation
			TrackedMemHeader* header = reinterpret_cast<TrackedMemHeader*>(ret);
			header->first = size;
			header->second.first = allocation_scope;
			header->second.second = type;
			*reinterpret_cast<size_t*>(ret + alignment - sizeof(size_t)) = alignment;

			// Return first available chunk of memory
			return ret + alignment;
		},

		// Reallocation function
		[](void* p_user_data, void* p_original, size_t size, size_t alignment,
			VkSystemAllocationScope allocation_scope) LAMBDA_VK_CALL_CONV -> void* {
			if (p_original == nullptr) {
				VkObjectType type =
					static_cast<VkObjectType>(*reinterpret_cast<uint32_t*>(p_user_data));
				return get_allocation_callbacks(type)->pfnAllocation(
					p_user_data, size, alignment, allocation_scope);
			}

			uint8_t* mem = reinterpret_cast<uint8_t*>(p_original);
			// Retrieve alignment
			alignment = *reinterpret_cast<size_t*>(mem - sizeof(size_t));
			// Retrieve allocation data
			TrackedMemHeader* header = reinterpret_cast<TrackedMemHeader*>(mem - alignment);

			// Update allocation size
			driver_memory_total_memory.sub(header->first);
			driver_memory_total_memory.add(size);
			driver_memory_tracker[header->second.second][header->second.first].sub(header->first);
			driver_memory_tracker[header->second.second][header->second.first].add(size);

			uint8_t* ret = reinterpret_cast<uint8_t*>(Memory::realloc_aligned_static(
				header, size + alignment, header->first + alignment, alignment));
			if (ret == nullptr) {
				return nullptr;
			}
			// Update tracker
			header = reinterpret_cast<TrackedMemHeader*>(ret);
			header->first = size;
			return ret + alignment;
		},

		// Free function
		[](void* p_user_data, void* p_memory) LAMBDA_VK_CALL_CONV {
			if (!p_memory) {
				return;
			}

			uint8_t* mem = reinterpret_cast<uint8_t*>(p_memory);
			size_t alignment = *reinterpret_cast<size_t*>(mem - sizeof(size_t));
			TrackedMemHeader* header = reinterpret_cast<TrackedMemHeader*>(mem - alignment);

			driver_memory_total_alloc_count.decrement();
			driver_memory_total_memory.sub(header->first);
			driver_memory_tracker[header->second.second][header->second.first].sub(header->first);
			driver_memory_allocation_count[header->second.second][header->second.first].decrement();

			Memory::free_aligned_static(header);
		},
		// Internal allocation / deallocation. We don't track them as they cannot really be
		// controlled or optimized by the programmer.
		[](void* p_user_data, size_t size, VkInternalAllocationType allocation_type,
			VkSystemAllocationScope allocation_scope) LAMBDA_VK_CALL_CONV {},
		[](void* p_user_data, size_t size, VkInternalAllocationType allocation_type,
			VkSystemAllocationScope allocation_scope) LAMBDA_VK_CALL_CONV {},
	};

	// Create a callback per object type
	static VkAllocationCallbacks object_callbacks[VK_TRACKED_OBJECT_TYPE_COUNT] = {};
	static uint32_t object_user_data[VK_TRACKED_OBJECT_TYPE_COUNT] = {};

	// Only build the first time
	if (!object_callbacks[0].pfnAllocation) {
		for (uint32_t c = 0; c < VK_TRACKED_OBJECT_TYPE_COUNT; ++c) {
			object_callbacks[c] = tracking_callbacks;
			object_user_data[c] = c;
			object_callbacks[c].pUserData = &object_user_data[c];

			for (uint32_t i = 0; i < VK_TRACKED_SYSTEM_ALLOCATION_SCOPE_COUNT; i++) {
				driver_memory_tracker[c][i].set(0);
				driver_memory_allocation_count[c][i].set(0);
			}
		}
	}

	uint32_t type_index = vk_object_to_tracked_object(p_type);
	return &object_callbacks[type_index];
#endif
}

RenderingContextDriverVulkan::RenderingContextDriverVulkan(SurfaceMode p_surface_mode) :
		surface_mode(p_surface_mode)
{
#ifdef WINDOWS_ENABLED
	if (surface_mode != SURFACE_NONE) {
		OS::set_environment("DISABLE_LAYER_AMD_SWITCHABLE_GRAPHICS_1", "1");
	}
#endif
}

RenderingContextDriverVulkan::~RenderingContextDriverVulkan()
{
	if (debug_messenger != VK_NULL_HANDLE && functions.DestroyDebugUtilsMessengerEXT != nullptr) {
		functions.DestroyDebugUtilsMessengerEXT(instance, debug_messenger,
			get_allocation_callbacks(VK_OBJECT_TYPE_DEBUG_UTILS_MESSENGER_EXT));
	}

	if (debug_report != VK_NULL_HANDLE && functions.DestroyDebugReportCallbackEXT != nullptr) {
		functions.DestroyDebugReportCallbackEXT(instance, debug_report,
			get_allocation_callbacks(VK_OBJECT_TYPE_DEBUG_REPORT_CALLBACK_EXT));
	}

	if (instance != VK_NULL_HANDLE) {
		vkDestroyInstance(instance, get_allocation_callbacks(VK_OBJECT_TYPE_INSTANCE));
	}
}

Error RenderingContextDriverVulkan::_initialize_vulkan_version()
{
	// https://www.khronos.org/registry/vulkan/specs/1.2-extensions/man/html/VkApplicationInfo.html#_description
	// For Vulkan 1.0 vkEnumerateInstanceVersion is not available, including not in the loader we
	// compile against on Android.
	typedef VkResult(VKAPI_PTR * _vkEnumerateInstanceVersion)(uint32_t*);
	_vkEnumerateInstanceVersion func =
		(_vkEnumerateInstanceVersion)vkGetInstanceProcAddr(nullptr, "vkEnumerateInstanceVersion");
	if (func != nullptr) {
		uint32_t api_version;
		VkResult res = func(&api_version);
		if (res == VK_SUCCESS) {
			instance_api_version = api_version;
		}
		else {
			// According to the documentation this shouldn't fail with anything except a memory
			// allocation error in which case we're in deep trouble anyway.
			ERR_FAIL_V(ERR_CANT_CREATE);
		}
	}
	else {
		__print_line("vkEnumerateInstanceVersion not available, assuming Vulkan 1.0.");
		instance_api_version = VK_API_VERSION_1_0;
	}

	return OK;
}

void RenderingContextDriverVulkan::_register_requested_instance_extension(
	const CharString& p_extension_name, bool p_required)
{
	ERR_FAIL_COND(requested_instance_extensions.has(p_extension_name));
	requested_instance_extensions[p_extension_name] = p_required;
}

Error RenderingContextDriverVulkan::_initialize_instance_extensions()
{
	enabled_instance_extension_names.clear();

	// The surface extension and the platform-specific surface extension are core requirements.
	_register_requested_instance_extension(VK_KHR_SURFACE_EXTENSION_NAME, true);
	if (_get_platform_surface_extension()) {
		_register_requested_instance_extension(_get_platform_surface_extension(), true);
	}

	if (_use_validation_layers()) {
		_register_requested_instance_extension(VK_EXT_DEBUG_REPORT_EXTENSION_NAME, false);
	}

	// This extension allows us to use the properties2 features to query additional device
	// capabilities.
	_register_requested_instance_extension(
		VK_KHR_GET_PHYSICAL_DEVICE_PROPERTIES_2_EXTENSION_NAME, false);

	// This extension allows us to use colorspaces other than SRGB.
	_register_requested_instance_extension(VK_EXT_SWAPCHAIN_COLOR_SPACE_EXTENSION_NAME, false);

#if defined(USE_VOLK) && (defined(MACOS_ENABLED) || defined(IOS_ENABLED))
	_register_requested_instance_extension(VK_KHR_PORTABILITY_ENUMERATION_EXTENSION_NAME, true);
#endif

	// Only enable debug utils in verbose mode or DEV_ENABLED.
	// End users would get spammed with messages of varying verbosity due to the
	// mess that thirdparty layers/extensions and drivers seem to leave in their
	// wake, making the Windows registry a bottomless pit of broken layer JSON.
#ifdef DEV_ENABLED
	bool want_debug_utils = true;
#else
	bool want_debug_utils = OS::is_stdout_verbose();
#endif
	if (want_debug_utils) {
		_register_requested_instance_extension(VK_EXT_DEBUG_UTILS_EXTENSION_NAME, false);
	}

	// Load instance extensions that are available.
	uint32_t instance_extension_count = 0;
	VkResult err =
		vkEnumerateInstanceExtensionProperties(nullptr, &instance_extension_count, nullptr);
	ERR_FAIL_COND_V(err != VK_SUCCESS && err != VK_INCOMPLETE, ERR_CANT_CREATE);
	ERR_FAIL_COND_V_MSG(
		instance_extension_count == 0, ERR_CANT_CREATE, "No instance extensions were found.");

	TightLocalVector<VkExtensionProperties> instance_extensions;
	instance_extensions.resize(instance_extension_count);
	err = vkEnumerateInstanceExtensionProperties(
		nullptr, &instance_extension_count, instance_extensions.ptr());
	if (err != VK_SUCCESS && err != VK_INCOMPLETE) {
		ERR_FAIL_V(ERR_CANT_CREATE);
	}

#ifdef DEV_ENABLED
	for (uint32_t i = 0; i < instance_extension_count; i++) {
		print_verbose(String("Vulkan: Found instance extension ") +
					  String::utf8(instance_extensions[i].extensionName) + String("."));
	}
#endif

	// Enable all extensions that are supported and requested.
	for (uint32_t i = 0; i < instance_extension_count; i++) {
		CharString extension_name(instance_extensions[i].extensionName);
		if (requested_instance_extensions.has(extension_name)) {
			enabled_instance_extension_names.insert(extension_name);
		}
	}

	// Now check our requested extensions.
	for (KeyValue<CharString, bool>& requested_extension : requested_instance_extensions) {
		if (!enabled_instance_extension_names.has(requested_extension.key)) {
			if (requested_extension.value) {
				ERR_FAIL_V_MSG(ERR_BUG, String("Required Vulkan instance extension ") +
											String::utf8(requested_extension.key) +
											String(" not found."));
			}
			else {
				print_verbose(String("Optional Vulkan instance extension ") +
							  String::utf8(requested_extension.key) + String(" not found."));
			}
		}
	}

	return OK;
}

Error RenderingContextDriverVulkan::_find_validation_layers(
	TightLocalVector<const char*>& r_layer_names) const
{
	r_layer_names.clear();

	uint32_t instance_layer_count = 0;
	VkResult err = vkEnumerateInstanceLayerProperties(&instance_layer_count, nullptr);
	ERR_FAIL_COND_V(err != VK_SUCCESS, ERR_CANT_CREATE);
	if (instance_layer_count > 0) {
		TightLocalVector<VkLayerProperties> layer_properties;
		layer_properties.resize(instance_layer_count);
		err = vkEnumerateInstanceLayerProperties(&instance_layer_count, layer_properties.ptr());
		ERR_FAIL_COND_V(err != VK_SUCCESS, ERR_CANT_CREATE);

		// Preferred set of validation layers.
		const std::initializer_list<const char*> preferred = {"VK_LAYER_KHRONOS_validation"};

		// Alternative (deprecated, removed in SDK 1.1.126.0) set of validation layers.
		const std::initializer_list<const char*> lunarg = {"VK_LAYER_LUNARG_standard_validation"};

		// Alternative (deprecated, removed in SDK 1.1.121.1) set of validation layers.
		const std::initializer_list<const char*> google = {"VK_LAYER_GOOGLE_threading",
			"VK_LAYER_LUNARG_parameter_validation", "VK_LAYER_LUNARG_object_tracker",
			"VK_LAYER_LUNARG_core_validation", "VK_LAYER_GOOGLE_unique_objects"};

		// Verify all the layers of the list are present.
		for (const std::initializer_list<const char*>& list : {preferred, lunarg, google}) {
			bool layers_found = false;
			for (const char* layer_name : list) {
				layers_found = false;

				for (const VkLayerProperties& properties : layer_properties) {
					if (!strcmp(properties.layerName, layer_name)) {
						layers_found = true;
						break;
					}
				}

				if (!layers_found) {
					break;
				}
			}

			if (layers_found) {
				r_layer_names.reserve(list.size());
				for (const char* layer_name : list) {
					r_layer_names.push_back(layer_name);
				}

				break;
			}
		}
	}

	return OK;
}

VKAPI_ATTR VkBool32 VKAPI_CALL RenderingContextDriverVulkan::_debug_messenger_callback(
	VkDebugUtilsMessageSeverityFlagBitsEXT p_message_severity,
	VkDebugUtilsMessageTypeFlagsEXT p_message_type,
	const VkDebugUtilsMessengerCallbackDataEXT* p_callback_data, void* p_user_data)
{
	// This error needs to be ignored because the AMD allocator will mix up memory types on IGP
	// processors.
	if (strstr(p_callback_data->pMessage, "Mapping an image with layout") != nullptr &&
		strstr(p_callback_data->pMessage,
			"can result in undefined behavior if this memory is used by the device") != nullptr) {
		return VK_FALSE;
	}
	// This needs to be ignored because Validator is wrong here.
	if (strstr(p_callback_data->pMessage, "Invalid SPIR-V binary version 1.3") != nullptr) {
		return VK_FALSE;
	}
	// This needs to be ignored because Validator is wrong here.
	if (strstr(p_callback_data->pMessage, "Shader requires flag") != nullptr) {
		return VK_FALSE;
	}

	// This needs to be ignored because Validator is wrong here.
	if (strstr(p_callback_data->pMessage, "SPIR-V module not valid: Pointer operand") != nullptr &&
		strstr(p_callback_data->pMessage, "must be a memory object") != nullptr) {
		return VK_FALSE;
	}

	// Suppress warning about incompatible drivers (-9), even though this should arguably be the
	// loader's responsibility. This was generating noise on Linux when Mesa Dozen is provided.
	if (strstr(p_callback_data->pMessage,
			"Received return code -9 from call to vkCreateInstance in ICD") != nullptr &&
		strstr(p_callback_data->pMessage, "Skipping this driver") != nullptr) {
		return VK_FALSE;
	}

	if (p_callback_data->pMessageIdName &&
		strstr(p_callback_data->pMessageIdName,
			"UNASSIGNED-CoreValidation-DrawState-ClearCmdBeforeDraw") != nullptr) {
		return VK_FALSE;
	}

	String type_string;
	switch (p_message_type) {
	case (VK_DEBUG_UTILS_MESSAGE_TYPE_GENERAL_BIT_EXT):
		type_string = "GENERAL";
		break;
	case (VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT):
		type_string = "VALIDATION";
		break;
	case (VK_DEBUG_UTILS_MESSAGE_TYPE_PERFORMANCE_BIT_EXT):
		type_string = "PERFORMANCE";
		break;
	case (VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT &
		  VK_DEBUG_UTILS_MESSAGE_TYPE_PERFORMANCE_BIT_EXT):
		type_string = "VALIDATION|PERFORMANCE";
		break;
	}

	String objects_string;
	if (p_callback_data->objectCount > 0) {
		objects_string = "\n\tObjects - " + String::num_int64(p_callback_data->objectCount);
		for (uint32_t object = 0; object < p_callback_data->objectCount; ++object) {
			objects_string += "\n\t\tObject[" + String::num_int64(object) + "]" + " - " +
							  string_VkObjectType(p_callback_data->pObjects[object].objectType) +
							  ", Handle " +
							  String::num_int64(p_callback_data->pObjects[object].objectHandle);

			if (p_callback_data->pObjects[object].pObjectName != nullptr &&
				strlen(p_callback_data->pObjects[object].pObjectName) > 0) {
				objects_string +=
					", Name \"" + String(p_callback_data->pObjects[object].pObjectName) + "\"";
			}
		}
	}

	String labels_string;
	if (p_callback_data->cmdBufLabelCount > 0) {
		labels_string =
			"\n\tCommand Buffer Labels - " + String::num_int64(p_callback_data->cmdBufLabelCount);
		for (uint32_t cmd_buf_label = 0; cmd_buf_label < p_callback_data->cmdBufLabelCount;
			 ++cmd_buf_label) {
			labels_string += "\n\t\tLabel[" + String::num_int64(cmd_buf_label) + "]" + " - " +
							 p_callback_data->pCmdBufLabels[cmd_buf_label].pLabelName + "{ ";

			for (int color_idx = 0; color_idx < 4; ++color_idx) {
				labels_string +=
					String::num(p_callback_data->pCmdBufLabels[cmd_buf_label].color[color_idx]);
				if (color_idx < 3) {
					labels_string += ", ";
				}
			}

			labels_string += " }";
		}
	}

	String error_message(type_string + " - Message Id Number: " +
						 String::num_int64(p_callback_data->messageIdNumber) +
						 " | Message Id Name: " + p_callback_data->pMessageIdName + "\n\t" +
						 p_callback_data->pMessage + objects_string + labels_string);

	// Convert VK severity to our own log macros.
	// Note: Which severity we receive depends on what's set in VkDebugUtilsMessengerCreateInfoEXT,
	// we don't enable everything by default.
	switch (p_message_severity) {
	case VK_DEBUG_UTILS_MESSAGE_SEVERITY_VERBOSE_BIT_EXT:
		print_verbose(error_message);
		break;
	case VK_DEBUG_UTILS_MESSAGE_SEVERITY_INFO_BIT_EXT:
		__print_line(error_message);
		break;
	case VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT:
		WARN_PRINT(error_message);
		break;
	case VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT:
		ERR_PRINT(error_message);
		CRASH_COND_MSG(Engine::is_abort_on_gpu_errors_enabled(),
			"Crashing, because abort on GPU errors is enabled.");
		break;
	case VK_DEBUG_UTILS_MESSAGE_SEVERITY_FLAG_BITS_MAX_ENUM_EXT:
		break; // Shouldn't happen, only handling to make compilers happy.
	}

	return VK_FALSE;
}

VKAPI_ATTR VkBool32 VKAPI_CALL RenderingContextDriverVulkan::_debug_report_callback(
	VkDebugReportFlagsEXT p_flags, VkDebugReportObjectTypeEXT p_object_type, uint64_t p_object,
	size_t p_location, int32_t p_message_code, const char* p_layer_prefix, const char* p_message,
	void* p_user_data)
{
	String debug_message =
		String("Vulkan Debug Report: object - ") + String::num_int64(p_object) + "\n" + p_message;

	switch (p_flags) {
	case VK_DEBUG_REPORT_DEBUG_BIT_EXT:
	case VK_DEBUG_REPORT_INFORMATION_BIT_EXT:
		__print_line(debug_message);
		break;
	case VK_DEBUG_REPORT_WARNING_BIT_EXT:
	case VK_DEBUG_REPORT_PERFORMANCE_WARNING_BIT_EXT:
		WARN_PRINT(debug_message);
		break;
	case VK_DEBUG_REPORT_ERROR_BIT_EXT:
		ERR_PRINT(debug_message);
		break;
	}

	return VK_FALSE;
}

Error RenderingContextDriverVulkan::_initialize_instance()
{
	Error err;
	TightLocalVector<const char*> enabled_extension_names;
	enabled_extension_names.reserve(enabled_instance_extension_names.size());
	for (const CharString& extension_name : enabled_instance_extension_names) {
		enabled_extension_names.push_back(extension_name.ptr());
	}

	// We'll set application version to the Vulkan version we're developing against, even if our
	// instance is based on an older Vulkan version, devices can still support newer versions of
	// Vulkan. The exception is when we're on Vulkan 1.0, we should not set this to anything
	// but 1.0. Note that this value is only used by validation layers to warn us about version
	// issues.
	uint32_t application_api_version =
		instance_api_version == VK_API_VERSION_1_0 ? VK_API_VERSION_1_0 : VK_API_VERSION_1_2;

	VkApplicationInfo app_info = {};
	app_info.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO;
	app_info.pEngineName = VLTR_VERSION_NAME;
	app_info.engineVersion =
		VK_MAKE_VERSION(VLTR_VERSION_MAJOR, VLTR_VERSION_MINOR, VLTR_VERSION_PATCH);
	app_info.apiVersion = application_api_version;

	TightLocalVector<const char*> enabled_layer_names;
	if (_use_validation_layers()) {
		err = _find_validation_layers(enabled_layer_names);
		ERR_FAIL_COND_V(err != OK, err);
	}

	VkInstanceCreateInfo instance_info = {};
	instance_info.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;

#if defined(USE_VOLK) && (defined(MACOS_ENABLED) || defined(IOS_ENABLED))
	instance_info.flags = VK_INSTANCE_CREATE_ENUMERATE_PORTABILITY_BIT_KHR;
#endif

	instance_info.pApplicationInfo = &app_info;
	instance_info.enabledExtensionCount = enabled_extension_names.size();
	instance_info.ppEnabledExtensionNames = enabled_extension_names.ptr();
	instance_info.enabledLayerCount = enabled_layer_names.size();
	instance_info.ppEnabledLayerNames = enabled_layer_names.ptr();

	// This is info for a temp callback to use during CreateInstance. After the instance is created,
	// we use the instance-based function to register the final callback.
	VkDebugUtilsMessengerCreateInfoEXT debug_messenger_create_info = {};
	VkDebugReportCallbackCreateInfoEXT debug_report_callback_create_info = {};
	const bool has_debug_utils_extension =
		enabled_instance_extension_names.has(VK_EXT_DEBUG_UTILS_EXTENSION_NAME);
	const bool has_debug_report_extension =
		enabled_instance_extension_names.has(VK_EXT_DEBUG_REPORT_EXTENSION_NAME);
	if (has_debug_utils_extension) {
		debug_messenger_create_info.sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CREATE_INFO_EXT;
		debug_messenger_create_info.pNext = nullptr;
		debug_messenger_create_info.flags = 0;
		debug_messenger_create_info.messageSeverity =
			VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT |
			VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT;
		debug_messenger_create_info.messageType = VK_DEBUG_UTILS_MESSAGE_TYPE_GENERAL_BIT_EXT |
												  VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT |
												  VK_DEBUG_UTILS_MESSAGE_TYPE_PERFORMANCE_BIT_EXT;
		debug_messenger_create_info.pfnUserCallback = _debug_messenger_callback;
		debug_messenger_create_info.pUserData = this;
		instance_info.pNext = &debug_messenger_create_info;
	}
	else if (has_debug_report_extension) {
		debug_report_callback_create_info.sType =
			VK_STRUCTURE_TYPE_DEBUG_REPORT_CALLBACK_CREATE_INFO_EXT;
		debug_report_callback_create_info.flags =
			VK_DEBUG_REPORT_INFORMATION_BIT_EXT | VK_DEBUG_REPORT_WARNING_BIT_EXT |
			VK_DEBUG_REPORT_PERFORMANCE_WARNING_BIT_EXT | VK_DEBUG_REPORT_ERROR_BIT_EXT |
			VK_DEBUG_REPORT_DEBUG_BIT_EXT;
		debug_report_callback_create_info.pfnCallback = _debug_report_callback;
		debug_report_callback_create_info.pUserData = this;
		instance_info.pNext = &debug_report_callback_create_info;
	}

	err = _create_vulkan_instance(&instance_info, &instance);
	ERR_FAIL_COND_V(err != OK, err);

#ifdef USE_VOLK
	volkLoadInstance(instance);
#endif

	// Physical device.
	if (enabled_instance_extension_names.has(
			VK_KHR_GET_PHYSICAL_DEVICE_PROPERTIES_2_EXTENSION_NAME)) {
		functions.GetPhysicalDeviceFeatures2 = PFN_vkGetPhysicalDeviceFeatures2(
			vkGetInstanceProcAddr(instance, "vkGetPhysicalDeviceFeatures2"));
		functions.GetPhysicalDeviceProperties2 = PFN_vkGetPhysicalDeviceProperties2(
			vkGetInstanceProcAddr(instance, "vkGetPhysicalDeviceProperties2"));

		// In Vulkan 1.0, the functions might be accessible under their original extension names.
		if (functions.GetPhysicalDeviceFeatures2 == nullptr) {
			functions.GetPhysicalDeviceFeatures2 = PFN_vkGetPhysicalDeviceFeatures2(
				vkGetInstanceProcAddr(instance, "vkGetPhysicalDeviceFeatures2KHR"));
		}

		if (functions.GetPhysicalDeviceProperties2 == nullptr) {
			functions.GetPhysicalDeviceProperties2 = PFN_vkGetPhysicalDeviceProperties2(
				vkGetInstanceProcAddr(instance, "vkGetPhysicalDeviceProperties2KHR"));
		}
	}

	// Device.
	functions.GetDeviceProcAddr =
		PFN_vkGetDeviceProcAddr(vkGetInstanceProcAddr(instance, "vkGetDeviceProcAddr"));

	// Surfaces.
	functions.GetPhysicalDeviceSurfaceSupportKHR = PFN_vkGetPhysicalDeviceSurfaceSupportKHR(
		vkGetInstanceProcAddr(instance, "vkGetPhysicalDeviceSurfaceSupportKHR"));
	functions.GetPhysicalDeviceSurfaceFormatsKHR = PFN_vkGetPhysicalDeviceSurfaceFormatsKHR(
		vkGetInstanceProcAddr(instance, "vkGetPhysicalDeviceSurfaceFormatsKHR"));
	functions.GetPhysicalDeviceSurfaceCapabilitiesKHR =
		PFN_vkGetPhysicalDeviceSurfaceCapabilitiesKHR(
			vkGetInstanceProcAddr(instance, "vkGetPhysicalDeviceSurfaceCapabilitiesKHR"));
	functions.GetPhysicalDeviceSurfacePresentModesKHR =
		PFN_vkGetPhysicalDeviceSurfacePresentModesKHR(
			vkGetInstanceProcAddr(instance, "vkGetPhysicalDeviceSurfacePresentModesKHR"));

	// Debug utils and report.
	if (has_debug_utils_extension) {
		// Setup VK_EXT_debug_utils function pointers always (we use them for debug labels and
		// names).
		functions.CreateDebugUtilsMessengerEXT =
			(PFN_vkCreateDebugUtilsMessengerEXT)vkGetInstanceProcAddr(
				instance, "vkCreateDebugUtilsMessengerEXT");
		functions.DestroyDebugUtilsMessengerEXT =
			(PFN_vkDestroyDebugUtilsMessengerEXT)vkGetInstanceProcAddr(
				instance, "vkDestroyDebugUtilsMessengerEXT");
		functions.CmdBeginDebugUtilsLabelEXT =
			(PFN_vkCmdBeginDebugUtilsLabelEXT)vkGetInstanceProcAddr(
				instance, "vkCmdBeginDebugUtilsLabelEXT");
		functions.CmdEndDebugUtilsLabelEXT = (PFN_vkCmdEndDebugUtilsLabelEXT)vkGetInstanceProcAddr(
			instance, "vkCmdEndDebugUtilsLabelEXT");
		functions.SetDebugUtilsObjectNameEXT =
			(PFN_vkSetDebugUtilsObjectNameEXT)vkGetInstanceProcAddr(
				instance, "vkSetDebugUtilsObjectNameEXT");

		if (!functions.debug_util_functions_available()) {
			ERR_FAIL_V_MSG(ERR_CANT_CREATE,
				"GetProcAddr: Failed to init VK_EXT_debug_utils\nGetProcAddr: Failure");
		}

		VkResult res = functions.CreateDebugUtilsMessengerEXT(instance,
			&debug_messenger_create_info,
			get_allocation_callbacks(VK_OBJECT_TYPE_DEBUG_UTILS_MESSENGER_EXT), &debug_messenger);
		switch (res) {
		case VK_SUCCESS:
			break;
		case VK_ERROR_OUT_OF_HOST_MEMORY:
			ERR_FAIL_V_MSG(ERR_CANT_CREATE, "CreateDebugUtilsMessengerEXT: out of host "
											"memory\nCreateDebugUtilsMessengerEXT Failure");
			break;
		default:
			ERR_FAIL_V_MSG(ERR_CANT_CREATE, "CreateDebugUtilsMessengerEXT: unknown "
											"failure\nCreateDebugUtilsMessengerEXT Failure");
			break;
		}
	}
	else if (has_debug_report_extension) {
		functions.CreateDebugReportCallbackEXT =
			(PFN_vkCreateDebugReportCallbackEXT)vkGetInstanceProcAddr(
				instance, "vkCreateDebugReportCallbackEXT");
		functions.DebugReportMessageEXT =
			(PFN_vkDebugReportMessageEXT)vkGetInstanceProcAddr(instance, "vkDebugReportMessageEXT");
		functions.DestroyDebugReportCallbackEXT =
			(PFN_vkDestroyDebugReportCallbackEXT)vkGetInstanceProcAddr(
				instance, "vkDestroyDebugReportCallbackEXT");

		if (!functions.debug_report_functions_available()) {
			ERR_FAIL_V_MSG(ERR_CANT_CREATE,
				"GetProcAddr: Failed to init VK_EXT_debug_report\nGetProcAddr: Failure");
		}

		VkResult res =
			functions.CreateDebugReportCallbackEXT(instance, &debug_report_callback_create_info,
				get_allocation_callbacks(VK_OBJECT_TYPE_DEBUG_REPORT_CALLBACK_EXT), &debug_report);
		switch (res) {
		case VK_SUCCESS:
			break;
		case VK_ERROR_OUT_OF_HOST_MEMORY:
			ERR_FAIL_V_MSG(ERR_CANT_CREATE, "CreateDebugReportCallbackEXT: out of host "
											"memory\nCreateDebugReportCallbackEXT Failure");
			break;
		default:
			ERR_FAIL_V_MSG(ERR_CANT_CREATE, "CreateDebugReportCallbackEXT: unknown "
											"failure\nCreateDebugReportCallbackEXT Failure");
			break;
		}
	}

	return OK;
}

Error RenderingContextDriverVulkan::_initialize_devices()
{
	if (VulkanHooks::is_bound()) {
		VkPhysicalDevice physical_device;
		bool device_retrieved = VulkanHooks::get_physical_device(&physical_device);
		ERR_FAIL_COND_V(!device_retrieved, ERR_CANT_CREATE);

		// When a hook is active, pretend the device returned by the hook is the only device
		// available.
		driver_devices.resize(1);
		physical_devices.resize(1);
		device_queue_families.resize(1);
		physical_devices[0] = physical_device;

	}
	else {
		uint32_t physical_device_count = 0;
		VkResult err = vkEnumeratePhysicalDevices(instance, &physical_device_count, nullptr);
		ERR_FAIL_COND_V(err != VK_SUCCESS, ERR_CANT_CREATE);
		ERR_FAIL_COND_V_MSG(physical_device_count == 0, ERR_CANT_CREATE,
			"vkEnumeratePhysicalDevices reported zero accessible devices.\n\nDo you have a "
			"compatible Vulkan installable client driver (ICD) "
			"installed?\nvkEnumeratePhysicalDevices Failure.");

		driver_devices.resize(physical_device_count);
		physical_devices.resize(physical_device_count);
		device_queue_families.resize(physical_device_count);
		err = vkEnumeratePhysicalDevices(instance, &physical_device_count, physical_devices.ptr());
		ERR_FAIL_COND_V(err != VK_SUCCESS, ERR_CANT_CREATE);
	}

	// Fill the list of driver devices with the properties from the physical devices.
	for (uint32_t i = 0; i < physical_devices.size(); i++) {
		VkPhysicalDeviceProperties props;
		vkGetPhysicalDeviceProperties(physical_devices[i], &props);

		Device& driver_device = driver_devices[i];
		driver_device.name = String::utf8(props.deviceName);
		driver_device.vendor = props.vendorID;
		driver_device.type = DeviceType(props.deviceType);

		uint32_t queue_family_properties_count = 0;
		vkGetPhysicalDeviceQueueFamilyProperties(
			physical_devices[i], &queue_family_properties_count, nullptr);

		if (queue_family_properties_count > 0) {
			device_queue_families[i].resize(queue_family_properties_count);
			vkGetPhysicalDeviceQueueFamilyProperties(physical_devices[i],
				&queue_family_properties_count, device_queue_families[i].ptr());
		}
	}

	return OK;
}

bool RenderingContextDriverVulkan::_use_validation_layers() const
{
#ifdef ANDROID_ENABLED
	TightLocalVector<const char*> layer_names;
	Error err = _find_validation_layers(layer_names);
	return (err == OK) && !layer_names.is_empty();
#else
	return Engine::is_validation_layers_enabled();
#endif
}

Error RenderingContextDriverVulkan::_create_vulkan_instance(
	const VkInstanceCreateInfo* p_create_info, VkInstance* r_instance)
{
	if (VulkanHooks::is_bound()) {
		return VulkanHooks::create_vulkan_instance(p_create_info, r_instance)
				   ? OK
				   : ERR_CANT_CREATE;
	}
	else {
		VkResult err = vkCreateInstance(
			p_create_info, get_allocation_callbacks(VK_OBJECT_TYPE_INSTANCE), r_instance);
		ERR_FAIL_COND_V_MSG(err == VK_ERROR_INCOMPATIBLE_DRIVER, ERR_CANT_CREATE,
			"Cannot find a compatible Vulkan installable client driver (ICD).\n\n"
			"vkCreateInstance Failure");
		ERR_FAIL_COND_V_MSG(err == VK_ERROR_EXTENSION_NOT_PRESENT, ERR_CANT_CREATE,
			"Cannot find a specified extension library.\n"
			"Make sure your layers path is set appropriately.\n"
			"vkCreateInstance Failure");
		ERR_FAIL_COND_V_MSG(err, ERR_CANT_CREATE,
			"vkCreateInstance failed.\n\n"
			"Do you have a compatible Vulkan installable client driver (ICD) installed?\n"
			"Please look at the Getting Started guide for additional information.\n"
			"vkCreateInstance Failure");
	}

	return OK;
}

Error RenderingContextDriverVulkan::initialize()
{
	Error err;

#ifdef USE_VOLK
	if (volkInitialize() != VK_SUCCESS) {
		return FAILED;
	}
#endif

	err = _initialize_vulkan_version();
	ERR_FAIL_COND_V(err != OK, err);

	err = _initialize_instance_extensions();
	ERR_FAIL_COND_V(err != OK, err);

	err = _initialize_instance();
	ERR_FAIL_COND_V(err != OK, err);

	err = _initialize_devices();
	ERR_FAIL_COND_V(err != OK, err);

	return OK;
}

const RenderingContextDriver::Device& RenderingContextDriverVulkan::device_get(
	uint32_t p_device_index) const
{
	DEV_ASSERT(p_device_index < driver_devices.size());
	return driver_devices[p_device_index];
}

uint32_t RenderingContextDriverVulkan::device_get_count() const { return driver_devices.size(); }

bool RenderingContextDriverVulkan::device_supports_present(
	uint32_t p_device_index, SurfaceID p_surface) const
{
	DEV_ASSERT(p_device_index < physical_devices.size());

	// Check if any of the queues supported by the device supports presenting to the window's
	// surface.
	const VkPhysicalDevice physical_device = physical_devices[p_device_index];
	const DeviceQueueFamilies& queue_families = device_queue_families[p_device_index];
	for (uint32_t i = 0; i < queue_families.size(); i++) {
		if ((queue_families[i].queueFlags & VK_QUEUE_GRAPHICS_BIT) &&
			queue_family_supports_present(physical_device, i, p_surface)) {
			return true;
		}
	}

	return false;
}

#if !defined(LINUXBSD_ENABLED) && !defined(WINDOWS_ENABLED) && !defined(ANDROID_ENABLED) && !defined(MACOS_ENABLED) && !defined(APPLE_EMBEDDED_ENABLED)
const char* RenderingContextDriverVulkan::_get_platform_surface_extension() const
{
	return nullptr;
}

RenderingContextDriver::SurfaceID RenderingContextDriverVulkan::surface_create(
	const void* p_platform_data)
{
	(void)p_platform_data;
	return SurfaceID();
}
#endif

void RenderingContextDriverVulkan::surface_set_size(
	SurfaceID p_surface, uint32_t p_width, uint32_t p_height)
{
	Surface* surface = (Surface*)(p_surface);
	tuple_get<1>(*surface) = p_width;
	tuple_get<2>(*surface) = p_height;
	tuple_get<4>(*surface) = true;
}

void RenderingContextDriverVulkan::surface_set_vsync_mode(
	SurfaceID p_surface, DisplayServerEnums::VSyncMode p_vsync_mode)
{
	Surface* surface = (Surface*)(p_surface);
	tuple_get<3>(*surface) = p_vsync_mode;
	tuple_get<4>(*surface) = true;
}

DisplayServerEnums::VSyncMode RenderingContextDriverVulkan::surface_get_vsync_mode(
	SurfaceID p_surface) const
{
	Surface* surface = (Surface*)(p_surface);
	return tuple_get<3>(*surface);
}

void RenderingContextDriverVulkan::surface_set_hdr_output_enabled(
	SurfaceID p_surface, bool p_enabled)
{
	Surface* surface = (Surface*)(p_surface);
	tuple_get<5>(*surface) = p_enabled;
	tuple_get<4>(*surface) = true;
}

bool RenderingContextDriverVulkan::surface_get_hdr_output_enabled(SurfaceID p_surface) const
{
	Surface* surface = (Surface*)(p_surface);
	return tuple_get<5>(*surface);
}

void RenderingContextDriverVulkan::surface_set_hdr_output_reference_luminance(
	SurfaceID p_surface, float p_reference_luminance)
{
	Surface* surface = (Surface*)(p_surface);
	tuple_get<6>(*surface) = p_reference_luminance;
}

float RenderingContextDriverVulkan::surface_get_hdr_output_reference_luminance(
	SurfaceID p_surface) const
{
	Surface* surface = (Surface*)(p_surface);
	return tuple_get<6>(*surface);
}

void RenderingContextDriverVulkan::surface_set_hdr_output_max_luminance(
	SurfaceID p_surface, float p_max_luminance)
{
	Surface* surface = (Surface*)(p_surface);
	tuple_get<7>(*surface) = p_max_luminance;
}

float RenderingContextDriverVulkan::surface_get_hdr_output_max_luminance(SurfaceID p_surface) const
{
	Surface* surface = (Surface*)(p_surface);
	return tuple_get<7>(*surface);
}

void RenderingContextDriverVulkan::surface_set_hdr_output_linear_luminance_scale(
	SurfaceID p_surface, float p_linear_luminance_scale)
{
	Surface* surface = (Surface*)(p_surface);
	tuple_get<8>(*surface) = p_linear_luminance_scale;
}

float RenderingContextDriverVulkan::surface_get_hdr_output_linear_luminance_scale(
	SurfaceID p_surface) const
{
	Surface* surface = (Surface*)(p_surface);
	return tuple_get<8>(*surface);
}

float RenderingContextDriverVulkan::surface_get_hdr_output_max_value(SurfaceID p_surface) const
{
	Surface* surface = (Surface*)(p_surface);
	return MAX(tuple_get<7>(*surface) / MAX(tuple_get<6>(*surface), 1.0f), 1.0f);
}

uint32_t RenderingContextDriverVulkan::surface_get_width(SurfaceID p_surface) const
{
	Surface* surface = (Surface*)(p_surface);
	return tuple_get<1>(*surface);
}

uint32_t RenderingContextDriverVulkan::surface_get_height(SurfaceID p_surface) const
{
	Surface* surface = (Surface*)(p_surface);
	return tuple_get<2>(*surface);
}

void RenderingContextDriverVulkan::surface_set_needs_resize(
	SurfaceID p_surface, bool p_needs_resize)
{
	Surface* surface = (Surface*)(p_surface);
	tuple_get<4>(*surface) = p_needs_resize;
}

bool RenderingContextDriverVulkan::surface_get_needs_resize(SurfaceID p_surface) const
{
	Surface* surface = (Surface*)(p_surface);
	return tuple_get<4>(*surface);
}

void RenderingContextDriverVulkan::surface_destroy(SurfaceID p_surface)
{
	Surface* surface = (Surface*)(p_surface);
	vkDestroySurfaceKHR(
		instance, tuple_get<0>(*surface), get_allocation_callbacks(VK_OBJECT_TYPE_SURFACE_KHR));
	memdelete(surface);
}

bool RenderingContextDriverVulkan::is_debug_utils_enabled() const
{
	return enabled_instance_extension_names.has(VK_EXT_DEBUG_UTILS_EXTENSION_NAME);
}

bool RenderingContextDriverVulkan::is_colorspace_supported() const
{
	return enabled_instance_extension_names.has(VK_EXT_SWAPCHAIN_COLOR_SPACE_EXTENSION_NAME);
}

VkInstance RenderingContextDriverVulkan::instance_get() const { return instance; }

VkPhysicalDevice RenderingContextDriverVulkan::physical_device_get(uint32_t p_device_index) const
{
	DEV_ASSERT(p_device_index < physical_devices.size());
	return physical_devices[p_device_index];
}

uint32_t RenderingContextDriverVulkan::queue_family_get_count(uint32_t p_device_index) const
{
	DEV_ASSERT(p_device_index < physical_devices.size());
	return device_queue_families[p_device_index].size();
}

VkQueueFamilyProperties RenderingContextDriverVulkan::queue_family_get(
	uint32_t p_device_index, uint32_t p_queue_family_index) const
{
	DEV_ASSERT(p_device_index < physical_devices.size());
	DEV_ASSERT(p_queue_family_index < queue_family_get_count(p_device_index));
	return device_queue_families[p_device_index][p_queue_family_index];
}

bool RenderingContextDriverVulkan::queue_family_supports_present(
		VkPhysicalDevice p_physical_device, uint32_t p_queue_family_index, SurfaceID p_surface) const
{
	DEV_ASSERT(p_physical_device != VK_NULL_HANDLE);
	DEV_ASSERT(p_surface != 0);

	Surface *surface = (Surface *)(p_surface);
	VkBool32 present_supported = VK_FALSE;
	VkResult err = vkGetPhysicalDeviceSurfaceSupportKHR(
			p_physical_device, p_queue_family_index, tuple_get<0>(*surface), &present_supported);

	return (err == VK_SUCCESS) && (present_supported == VK_TRUE);
}

const RenderingContextDriverVulkan::Functions& RenderingContextDriverVulkan::functions_get() const
{
	return functions;
}

#endif // VULKAN_ENABLED

#ifdef LAMBDA_VK_CALL_CONV
#undef LAMBDA_VK_CALL_CONV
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

// ---------------------------------------------------------------------------
// SPIR-V Shader Container (RenderingShaderContainer)
// ---------------------------------------------------------------------------

#include <thirdparty/misc/smolv.h>

uint32_t RenderingShaderContainer::_format() const { return 0x43565053; }

uint32_t RenderingShaderContainer::_format_version() const { return FORMAT_VERSION; }

bool RenderingShaderContainer::_set_code_from_spirv(const ReflectShader& p_shader)
{
	const LocalVector<ReflectShaderStage>& p_spirv = p_shader.shader_stages;

	PackedByteArray code_bytes;
	shaders.resize(p_spirv.size());
	for (uint64_t i = 0; i < p_spirv.size(); i++) {
		RenderingShaderContainer::Shader& shader = shaders.ptrw()[i];
		if (debug_info_enabled) {
			// Store SPIR-V as is when debug info is required.
			shader.code_compressed_bytes = p_spirv[i].spirv_data();
			shader.code_compression_flags = 0;
			shader.code_decompressed_size = 0;
		}
		else {
			// Encode into smolv.
			Span<uint8_t> spirv = p_spirv[i].spirv().reinterpret<uint8_t>();
			smolv::ByteArray smolv_bytes;
			bool smolv_encoded = smolv::Encode(
				spirv.ptr(), spirv.size(), smolv_bytes, smolv::kEncodeFlagStripDebugInfo);
			ERR_FAIL_COND_V_MSG(!smolv_encoded, false, "Failed to compress SPIR-V into smolv.");

			code_bytes.resize(smolv_bytes.size());
			memcpy(code_bytes.ptrw(), smolv_bytes.data(), code_bytes.size());

			// Compress.
			uint32_t compressed_size = 0;
			shader.code_decompressed_size = code_bytes.size();
			shader.code_compressed_bytes.resize(code_bytes.size());

			bool compressed = compress_code(code_bytes.ptr(), code_bytes.size(),
				shader.code_compressed_bytes.ptrw(), &compressed_size,
				&shader.code_compression_flags);
			ERR_FAIL_COND_V_MSG(!compressed, false,
				vformat("Failed to compress native code to native for SPIR-V #%d.", i));

			shader.code_compressed_bytes.resize(compressed_size);

			// Indicate it uses smolv for compression.
			shader.code_compression_flags |= COMPRESSION_FLAG_SMOLV;
		}

		shader.shader_stage = p_spirv[i].shader_stage;
	}

	return true;
}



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

// ---------------------------------------------------------------------------
// Vulkan Extension Hooks (VulkanHooks)
// ---------------------------------------------------------------------------

// VulkanHooks::reset() is now inline in servers/xr_camera_physics_servers.hh.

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
#endif // VULKAN_ENABLED

