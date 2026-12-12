/**************************************************************************/
/*  main_editor_ui.cpp                                                    */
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

extern bool s_quit_requested;

extern String s_initial_launch_cwd;

#ifdef TOOLS_ENABLED
#include "main/splash.gen.h"
#include "servers/display/display_server.h"

// Composable, zero-inheritance Canvas UI state structs and drawing primitives
// shared by Voltaire's EditorUI and ProjectManager.

using UIContext = std::tuple<RID, RID, RID, Size2i, Point2, Ref<Font>, Input::EventDispatchFunc, bool, bool>;
inline UIContext make_ui_context()
{
	return UIContext(RID(), RID(), RID(), Size2i(), Point2(), Ref<Font>(), nullptr, false, true);
}
void ui_ctx_initialize(UIContext& r_ui, RID p_viewport_rid, Size2i p_size, Size2i p_default_size,
	Input::EventDispatchFunc p_handler);
void ui_ctx_teardown(UIContext& r_ui, Input::EventDispatchFunc p_handler);
void ui_ctx_forward_input(const UIContext& p_ui, const InputEvent& p_event, Input::EventDispatchFunc p_handler);
bool ui_ctx_sync_window_size(UIContext& r_ui);
RID ui_ctx_begin_draw(const UIContext& p_ui);
Size2 ui_ctx_logical_size(const UIContext& p_ui);
InputEvent ui_ctx_scale_event(const InputEvent& p_event);

using UIButton = std::tuple<String, Rect2, void (*)(), bool (*)(), bool, bool, bool, bool>;
using UIButtonGroup = LocalVector<UIButton>;

void ui_buttons_clear_rects(UIButtonGroup& r_group);
void ui_buttons_add(UIButtonGroup& r_group, const String& p_label, void (*p_on_click)(),
	bool (*p_is_enabled)() = nullptr, bool p_primary = false, bool p_active_tab = false);
bool ui_buttons_update_hover(UIButtonGroup& r_group, Point2 p_mouse);
bool ui_buttons_press(UIButtonGroup& r_group, Point2 p_mouse);
void (*ui_buttons_release(UIButtonGroup& r_group, Point2 p_mouse))();

using UITextField = std::tuple<Rect2, String, String, int, int, float, bool>;
inline bool ui_tf_has_point(const UITextField& p_tf, Point2 p_point) { return std::get<0>(p_tf).has_point(p_point); }
inline void ui_tf_select_all(UITextField& r_tf)
{
	std::get<4>(r_tf) = 0;
	std::get<3>(r_tf) = std::get<1>(r_tf).length();
}
inline void ui_tf_set_text(UITextField& r_tf, const String& p_text, bool p_select_all = false)
{
	std::get<1>(r_tf) = p_text;
	std::get<3>(r_tf) = p_text.length();
	std::get<4>(r_tf) = p_select_all ? 0 : std::get<3>(r_tf);
	std::get<5>(r_tf) = 0.0f;
}
int ui_tf_hit_test_cursor(const UITextField& p_tf, const Ref<Font>& p_font, int p_font_size, float p_mouse_x);
bool ui_tf_handle_mouse_button(UITextField& r_tf, const InputEvent& p_event, const Ref<Font>& p_font, int p_font_size);
bool ui_tf_handle_mouse_motion(UITextField& r_tf, const InputEvent& p_event, const Ref<Font>& p_font, int p_font_size);
bool ui_tf_handle_key(UITextField& r_tf, const InputEvent& p_key_event, char32_t p_disallow_char = 0);
void ui_tf_draw(const UITextField& p_tf, RID p_ci, const Ref<Font>& p_font, bool p_focused, int p_font_size,
	const Color& p_bg, const Color& p_accent, const Color& p_border, float p_right_reserve = 0.0f);

using UIScrollView = std::tuple<Rect2, float, float>;
void ui_scroll_update_metrics(UIScrollView& r_scroll, float p_content_h, float p_view_h);
bool ui_scroll_handle_wheel(UIScrollView& r_scroll, MouseButton p_btn, float p_step);
void ui_scroll_draw(const UIScrollView& p_scroll, RID p_ci, float p_track_x, float p_top_y,
	float p_view_h, float p_content_h, const Color& p_accent = Color(0.0f, 0.75f, 0.95f, 1.0f));

using UISplitLayout = std::tuple<Rect2, Rect2, bool, Rect2, Rect2, Rect2, Rect2, bool, bool, bool>;
void ui_split_compute_sidebar(UISplitLayout& r_layout, const Rect2& p_area,
	float p_min_width_for_sidebar, float p_max_sidebar_w, float p_sidebar_ratio, float p_gap);
void ui_split_compute_workspace(UISplitLayout& r_layout, const Rect2& p_area, float p_gap);

namespace UIDraw
{
float centered_baseline_y(const Ref<Font>& p_font, const Rect2& p_rect, int p_font_size);

void draw_bordered_rect(RID p_ci, const Rect2& p_rect, const Color& p_fill, const Color& p_border,
	float p_border_w = 1.0f);

void draw_header_banner(RID p_ci, const Rect2& p_rect, const Color& p_bg, const Color& p_accent,
	float p_strip_w = 4.0f);

void draw_dock_panel(RID p_ci, const Ref<Font>& p_font, const Rect2& p_rect, const String& p_title,
	const Color& p_dock_bg, const Color& p_hdr_bg, const Color& p_title_col, float p_hdr_h = 30.0f,
	float p_right_reserve = 12.0f);

void draw_button(RID p_ci, const Ref<Font>& p_font, const UIButton& p_btn, int p_font_size = 13);

bool clip_segment(const Rect2& p_bounds, Point2& r_a, Point2& r_b);

void draw_clipped_line(RID p_ci, const Rect2& p_clip, Point2 p_a, Point2 p_b, const Color& p_col,
	float p_width = 1.0f);

String read_project_name(const String& p_dir);
} // namespace UIDraw

namespace EditorUI
{
	inline bool _initialized = false;

	inline constexpr int DEFAULT_WINDOW_WIDTH = 1280;
	inline constexpr int DEFAULT_WINDOW_HEIGHT = 720;

	enum ViewMode
	{
		VIEW_2D = 0,
		VIEW_3D = 1,
		VIEW_SCRIPT = 2,
	};

	enum FocusField
	{
		FOCUS_NONE = 0,
		FOCUS_NODE_NAME,
		FOCUS_SCRIPT_EDITOR,
		FOCUS_PS_NAME,
		FOCUS_PS_MAIN_SCENE,
		FOCUS_FS_SEARCH,
	};

	using SceneEntity = std::tuple<String, String, Vector2, Size2, Color, Vector2, Vector2, Rect2, bool, String, Ref<Texture2D>, String>;
	inline SceneEntity make_scene_entity()
	{
		return SceneEntity(String(), "Node2D", Vector2(), Size2(96.0f, 64.0f),
			Color(0.0f, 0.75f, 0.95f, 1.0f), Vector2(), Vector2(140.0f, 95.0f), Rect2(), false,
			String(), Ref<Texture2D>(), String());
	}

	using FileEntry = Pair<Pair<String, String>, Pair<bool, Pair<Rect2, bool>>>;

	using ColorSwatch = Pair<Pair<Color, Rect2>, bool>;

	// Live C++ preview tree entry:
	// <0>=Node*, <1>=display_name, <2>=type_label, <3>=depth, <4>=badge_color,
	// <5>=row_rect, <6>=arrow_rect, <7>=hovered, <8>=has_children
	using CppNodeEntry = std::tuple<Node*, String, String, int, Color, Rect2, Rect2, bool, bool>;

	struct Data
	{
		// Composed shared Canvas UI context, layout & widgets
		UIContext ui = make_ui_context();
		UISplitLayout layout;
		UIButtonGroup top_buttons;
		UIButtonGroup dock_buttons;
		UIButtonGroup inspector_buttons;
		UIButtonGroup runtime_buttons;
		UITextField inspector_name_field;
		VoltaireProjectFile project_data;
		bool show_project_settings = false;
		VoltaireProjectFile ps_draft;
		UITextField ps_name_field;
		UITextField ps_main_scene_field;
		UIButtonGroup ps_buttons;

		String project_path;
		String project_name = "Untitled Project";

		ViewMode view_mode = VIEW_2D;
		FocusField focus_field = FOCUS_NONE;

		bool playing = false;
		bool live_scenetree_active = false;
		bool launched_directly_to_play = false;
		ProcessID game_pid = 0;
		double play_time = 0.0;
		double fps_accum = 0.0;
		int fps_frames = 0;
		int display_fps = 60;

		// Viewport interaction state
		Rect2 center_viewport_rect;
		Vector2 pan_2d = Vector2(0.0f, 0.0f);
		float zoom_2d = 0.58f;
		bool zoom_2d_auto = true;
		bool dragging_node_2d = false;
		Vector2 drag_node_offset;
		bool panning_viewport = false;
		bool panning_3d_target = false;
		bool freelook_3d = false;
		bool vp_pick_pending_3d = false;
		bool vp_dragged_3d = false;
		Point2 vp_press_pos_3d;
		float orbit_yaw = 0.65f;
		float orbit_pitch = 0.42f;
		float orbit_distance = 10.5f;
		Vector3 orbit_target_3d = Vector3(0.0f, 1.0f, -4.0f);
		float default_orbit_yaw = 0.65f;
		float default_orbit_pitch = 0.42f;
		float default_orbit_distance = 10.5f;
		Vector3 default_orbit_target_3d = Vector3(0.0f, 1.0f, -4.0f);

		// Live C++ GameModule offscreen preview state
		bool cpp_preview_active = false;
		bool cpp_has_3d_content = false;
		bool cpp_has_2d_content = false;
		bool use_game_cam_3d = false;
		Size2i preview_vp_size;
		Camera3D* editor_cam_3d = nullptr;
		Camera3D* game_cam_3d = nullptr;
		Light3D* editor_fallback_light = nullptr;
		WorldEnvironment* editor_fallback_env = nullptr;
		LocalVector<CppNodeEntry> cpp_nodes;
		HashSet<String> expanded_cpp_paths;
		String selected_cpp_path;
		int selected_cpp_idx = 0;
		bool dragging_cpp_node_2d = false;
		Vector2 drag_cpp_offset_2d;
		Point2 drag_cpp_start_local_2d;
		Point2 drag_cpp_start_global_2d;
		bool play_after_build = false;

		// Dock scroll & hit-testing rects
		int scene_scroll_idx = 0;
		int fs_scroll_idx = 0;
		Rect2 scene_dock_rect;
		Rect2 fs_dock_rect;

		// Scene & Inspector state
		LocalVector<SceneEntity> entities;
		int selected_entity_idx = 0;
		int next_entity_serial = 1;
		bool scene_dirty = false;
		LocalVector<ColorSwatch> swatches;

		// FileSystem & Script editor state
		LocalVector<FileEntry> files;
		int selected_file_idx = -1;
		String open_file_path;
		String open_file_name;
		Vector<String> script_lines;
		int caret_line = 0;
		int script_scroll_line = 0;
		bool script_dirty = false;

		// Output log
		Vector<String> logs;

		// Asynchronous build_game.sh runner state
		ProcessID build_pid = 0;
		String build_log_path;
		int64_t build_log_offset = 0;
		uint64_t build_start_msec = 0;

		bool pending_return_to_pm = false;
		uint32_t prewarm_frames = 0;
		uint32_t preview_settle_frames = 0;
	};

	inline Data* data = nullptr;

	bool is_initialized() { return _initialized; }
	bool is_playing_live() { return _initialized && data && data->playing && data->live_scenetree_active; }

	void initialize(RID p_viewport_rid, Size2i p_size, const String& p_project_path,
		const String& p_project_name, bool p_start_playing = false);
	void poll(double p_delta = 0.016);
	void process_and_draw();
	void finalize();

	void handle_input_event(const InputEvent& p_event);
	void add_log(const String& p_msg);
	void scan_project_files();
	void load_scene();
	void save_scene();
	void open_text_file(const String& p_path);
	void save_open_text_file();
	void start_play();
	void stop_play();
	bool refresh_cpp_preview(bool p_reset_camera = false);
	void teardown_cpp_preview();
	void rebuild_cpp_node_list();
	void sync_preview_camera_and_viewport(const Rect2& p_vp_rect);
	void sync_cpp_selected_node_position(Node* p_node, bool p_is_3d, const Vector3& p_old_local,
		const Vector3& p_new_local, const Vector3& p_old_global, const Vector3& p_new_global);
	void sync_cpp_selected_node_color(Node* p_node, const Color& p_old_col, const Color& p_new_col);

	// Button callbacks
	void _back_to_project_list();
	void _switch_view_2d();
	void _switch_view_3d();
	void _switch_view_script();
	void _add_node();
	void _save_all();
	void _build_game();
	void _toggle_play();
	void _stop_and_edit();
	void _reset_simulation();
	void _reset_camera_view();
	void _focus_selected_node();
	void _toggle_preview_camera_mode();
	void _reload_cpp_preview();
	void _find_selected_in_cpp();
	void _refresh_files();
	void _new_script_file();
	void _clear_output();
	void _duplicate_selected_node();
	void _delete_selected_node();
	void _nudge_pos_x_neg();
	void _nudge_pos_x_pos();
	void _nudge_pos_y_neg();
	void _nudge_pos_y_pos();
	void _nudge_pos_z_neg();
	void _nudge_pos_z_pos();
	void _nudge_size_w_neg();
	void _nudge_size_w_pos();
	void _nudge_size_h_neg();
	void _nudge_size_h_pos();
	void _open_project_settings();
	void _open_display_scale_modal();
	void _close_project_settings();
	void _save_project_settings();
	void _ps_width_dec();
	void _ps_width_inc();
	void _ps_height_dec();
	void _ps_height_inc();
	void _ps_ticks_dec();
	void _ps_ticks_inc();
	void _ps_toggle_vsync();
	void _ps_toggle_resizable();
	void _ps_toggle_borderless();
	void _ps_toggle_use_3d();

	bool _can_modify_selected_node();
	bool _can_delete_selected_node();
	bool _can_build_game();

	void editor_script_reset_file(const String& p_path, const Vector<String>& p_prev_lines,
		bool p_prev_dirty, int p_prev_caret_line, bool p_preserve_undo_if_same,
		const Vector<String>& p_new_lines);
	void editor_script_set_caret(
		const Vector<String>& p_lines, int& r_caret_line, int p_line, int p_col);
	bool editor_script_is_dragging();
	bool editor_script_handle_mouse_button(const InputEvent& p_event, const Ref<Font>& p_font,
		const Rect2& p_vp, float p_gutter_w, float p_line_h, const Vector<String>& p_lines,
		int& r_scroll_line, int& r_caret_line);
	bool editor_script_handle_mouse_motion(const InputEvent& p_event, const Ref<Font>& p_font,
		const Rect2& p_vp, float p_gutter_w, float p_line_h, const Vector<String>& p_lines,
		int& r_scroll_line, int& r_caret_line);
	bool editor_script_handle_key(const InputEvent& p_event, const Rect2& p_vp, float p_line_h,
		Vector<String>& r_lines, int& r_scroll_line, int& r_caret_line, bool& r_dirty);
	void editor_draw_script_view_lines(RID p_ci, const Ref<Font>& p_font, const Rect2& p_vp,
		float p_gutter_w, float p_line_h, const String& p_open_file_name,
		const Vector<String>& p_lines, int p_scroll_line, int p_max_vis, int p_caret_line,
		bool p_focused, const Color& p_col_text, const Color& p_col_subtext);
	bool editor_create_lua_prototype_script(const String& p_project_path,
		const String& p_project_name, bool p_use_3d, String& r_created_path, bool& r_is_entry_script);
	bool editor_find_node_in_project_sources(const String& p_project_path,
		const String& p_open_file_path, const String& p_node_nm, const String& p_type_nm,
		String& r_best_file, int& r_best_line);
	void editor_fs_reset();
	void editor_fs_focus_search();
	void editor_fs_scan(const String& p_project_path, LocalVector<FileEntry>& r_files,
		int& r_selected_idx, int& r_scroll_idx);
	void editor_fs_draw_dock(RID p_ci, const Ref<Font>& p_font, const Rect2& p_fs_rect, float p_dock_sc,
		float p_dock_hdr_h, float p_dock_btn_h, int p_dock_font, UIButton& r_new_lua_btn,
		UIButton& r_refresh_btn, LocalVector<FileEntry>& r_files, int p_selected_idx, int& r_scroll_idx,
		const String& p_open_file_path, bool p_search_focused, const Color& p_col_dock,
		const Color& p_col_dock_hdr, const Color& p_col_vp_bg, const Color& p_col_border,
		const Color& p_col_accent, const Color& p_col_text, const Color& p_col_subtext);
	bool editor_fs_handle_mouse_motion(const InputEvent& p_event, Point2 p_mouse,
		const Ref<Font>& p_font, int p_dock_font, LocalVector<FileEntry>& r_files);
	int editor_fs_handle_mouse_press(const InputEvent& p_event, Point2 p_mouse, const Ref<Font>& p_font,
		int p_dock_font, const String& p_project_path, LocalVector<FileEntry>& r_files,
		int& r_selected_idx, int& r_scroll_idx, bool& r_focus_search, String& r_pick_file_path);
	void editor_fs_handle_mouse_release(const InputEvent& p_event, const Ref<Font>& p_font, int p_dock_font);
	int editor_fs_handle_key(const InputEvent& p_event, const String& p_project_path,
		LocalVector<FileEntry>& r_files, int& r_selected_idx, int& r_scroll_idx,
		bool& r_keep_focus, String& r_pick_file_path);
} // namespace EditorUI

namespace ProjectManager
{
	inline bool _initialized = false;

	inline constexpr int DEFAULT_WINDOW_WIDTH = 1152;
	inline constexpr int DEFAULT_WINDOW_HEIGHT = 648;

	enum ModalMode
	{
		MODAL_NONE = 0,
		MODAL_NEW_PROJECT,
		MODAL_IMPORT_PROJECT,
		MODAL_SCAN_PROJECTS,
	};

	enum ActiveField
	{
		FIELD_NONE = 0,
		FIELD_SEARCH,
		FIELD_MODAL_PRIMARY,
		FIELD_MODAL_SECONDARY,
	};

	using ProjectEntry = std::tuple<String, String, bool, bool, Rect2, bool>;

	struct Data
	{
		// Composed shared Canvas UI context, layout & widgets
		UIContext ui = make_ui_context();
		UISplitLayout layout;
		UIScrollView list_scroll;
		UIButtonGroup buttons;
		UIButtonGroup sidebar_buttons;
		UIButtonGroup modal_buttons;
		UITextField search_field;
		UITextField modal_primary_field;
		UITextField modal_secondary_field;

		String status_text = "Voltaire Project Manager ready.";
		String config_path;

		LocalVector<ProjectEntry> projects;
		LocalVector<int> filtered_indices;
		int selected_project_idx = -1;
		int hovered_project_idx = -1;

		Rect2 clear_search_rect;
		bool clear_search_hovered = false;

		ModalMode modal_mode = MODAL_NONE;
		ActiveField active_field = FIELD_NONE;
		String modal_error_text;
		Rect2 modal_panel_rect;

		String pending_open_path;
		String pending_open_name;
		bool pending_open_play = false;

		ProcessID build_pid = 0;
		String build_project_name;
		String build_log_path;
		int64_t build_log_offset = 0;
		uint64_t build_start_msec = 0;
	};

	inline Data* data = nullptr;

	// Lifecycle & Frame Hooks
	bool is_initialized() { return _initialized; }

	void initialize(RID p_viewport_rid, Size2i p_size);
	void poll();
	void process_and_draw();
	void finalize();

	void handle_input_event(const InputEvent& p_event);
	void load_projects();
	void save_projects();
	void rebuild_filtered_list();

	// Button callbacks
	void _new_project();
	void _import_project();
	void _scan_projects();
	void _open_display_scale_modal();
	void _open_donate_page();
	void _edit_selected_project();
	void _run_selected_project();
	void _build_selected_project();
	void _open_selected_folder();
	void _toggle_favorite_selected();
	void _remove_selected_project();
	void _quit_manager();
	void _cancel_modal();
	void _confirm_modal();
	void _confirm_modal_and_edit();

	bool _has_valid_selected_project();
	bool _has_any_selected_project();
	bool _can_build_selected_project();
	bool _read_voltaire_project(const String& p_dir, VoltaireProjectFile* r_out);
	String _get_default_projects_dir();
	void _scan_dir_for_projects(
		const String& p_dir, int p_depth, int p_max_depth, LocalVector<String>& r_found);
} // namespace ProjectManager


#define EditorString(m_name) SceneStrings::_get_data()->m_name

#include "servers/display/display_server.h"
#endif // TOOLS_ENABLED

#if defined(STEAMAPI_ENABLED)
#if defined(STEAMAPI_ENABLED)

// SteamTracker is used to load SteamAPI dynamic library and initialize
// the interface, this notifies Steam that Godot editor is running and
// allow tracking of the usage time of child instances of the engine
// (e.g., opened projects).
//
// Currently, SteamAPI is not used by the engine in any way, and is not
// exposed to the scripting APIs.

enum SteamAPIInitResult {
	SteamAPIInitResult_OK = 0,
	SteamAPIInitResult_FailedGeneric = 1,
	SteamAPIInitResult_NoSteamClient = 2,
	SteamAPIInitResult_VersionMismatch = 3,
};

// https://partner.steamgames.com/doc/api/steam_api#SteamAPI_Init
typedef bool (*SteamAPI_InitFunction)();
typedef SteamAPIInitResult (*SteamAPI_InitFlatFunction)(char *r_err_msg);

// https://partner.steamgames.com/doc/api/steam_api#SteamAPI_Shutdown
typedef void (*SteamAPI_ShutdownFunction)();

namespace SteamTracker {
	void init();
	void shutdown();
} // namespace SteamTracker

#endif // STEAMAPI_ENABLED

#endif

#if defined(STEAMAPI_ENABLED)

// https://partner.steamgames.com/doc/sdk/api#initialization_and_shutdown

namespace SteamTracker {
static void *steam_library_handle = nullptr;
static SteamAPI_InitFunction steam_init_function = nullptr;
static SteamAPI_InitFlatFunction steam_init_flat_function = nullptr;
static SteamAPI_ShutdownFunction steam_shutdown_function = nullptr;
static bool steam_initialized = false;
static bool steam_active = false;

void init() {
	steam_active = true;
	String path;
	if (OS::has_feature("linuxbsd")) {
		path = OS::get_executable_path().get_base_dir().path_join("libsteam_api.so");
		if (!FileAccess::exists(path)) {
			path = OS::get_executable_path().get_base_dir().path_join("../lib").path_join("libsteam_api.so");
			if (!FileAccess::exists(path)) {
				return;
			}
		}
	} else if (OS::has_feature("windows")) {
		if (OS::has_feature("64")) {
			path = OS::get_executable_path().get_base_dir().path_join("steam_api64.dll");
		} else {
			path = OS::get_executable_path().get_base_dir().path_join("steam_api.dll");
		}
		if (!FileAccess::exists(path)) {
			return;
		}
	} else if (OS::has_feature("macos")) {
		path = OS::get_executable_path().get_base_dir().path_join("libsteam_api.dylib");
		if (!FileAccess::exists(path)) {
			path = OS::get_executable_path().get_base_dir().path_join("../Frameworks").path_join("libsteam_api.dylib");
			if (!FileAccess::exists(path)) {
				return;
			}
		}
	} else {
		return;
	}

	Error err = OS::open_dynamic_library(path, steam_library_handle);
	if (err != OK) {
		steam_library_handle = nullptr;
		return;
	}
	print_verbose("Loaded SteamAPI library");

	void *symbol_handle = nullptr;
	err = OS::get_dynamic_library_symbol_handle(steam_library_handle, "SteamAPI_InitFlat", symbol_handle, true); // Try new API, 1.59+.
	if (err != OK) {
		err = OS::get_dynamic_library_symbol_handle(steam_library_handle, "SteamAPI_Init", symbol_handle); // Try old API.
		if (err != OK) {
			return;
		}
		steam_init_function = (SteamAPI_InitFunction)symbol_handle;
	} else {
		steam_init_flat_function = (SteamAPI_InitFlatFunction)symbol_handle;
	}

	err = OS::get_dynamic_library_symbol_handle(steam_library_handle, "SteamAPI_Shutdown", symbol_handle);
	if (err != OK) {
		return;
	}
	steam_shutdown_function = (SteamAPI_ShutdownFunction)symbol_handle;

	if (steam_init_flat_function) {
		char err_msg[1024] = {};
		steam_initialized = (steam_init_flat_function(&err_msg[0]) == SteamAPIInitResult_OK);
	} else if (steam_init_function) {
		steam_initialized = steam_init_function();
	}
}

void shutdown() {
	if (!steam_active) {
		return;
	}
	if (steam_shutdown_function && steam_initialized) {
		steam_shutdown_function();
	}
	if (steam_library_handle) {
		OS::close_dynamic_library(steam_library_handle);
	}
	steam_library_handle = nullptr;
	steam_init_function = nullptr;
	steam_init_flat_function = nullptr;
	steam_shutdown_function = nullptr;
	steam_initialized = false;
	steam_active = false;
}
} // namespace SteamTracker

#endif // STEAMAPI_ENABLED

namespace
{
String _detect_voltaire_engine_root()
{
	String env_root = OS::get_environment("VOLTAIRE_ROOT").strip_edges();
	if (!env_root.is_empty() && DirAccess::dir_exists_absolute(env_root)) {
		return env_root.simplify_path();
	}

	auto probe_upwards = [](const String& p_start) -> String {
		if (p_start.is_empty()) {
			return String();
		}
		String cur = p_start.simplify_path();
		for (int depth = 0; depth < 7 && !cur.is_empty(); depth++) {
			if (FileAccess::exists(cur.path_join("build/voltaire.ninja")) ||
				FileAccess::exists(cur.path_join("premake5.lua")) ||
				FileAccess::exists(cur.path_join("scene/main/scene_tree.h"))) {
				return cur;
			}
			String parent = cur.get_base_dir();
			if (parent.is_empty() || parent == cur) {
				break;
			}
			cur = parent;
		}
		return String();
	};

	String found = probe_upwards(OS::get_executable_path().get_base_dir());
	if (!found.is_empty()) {
		return found;
	}
	found = probe_upwards(s_initial_launch_cwd);
	if (!found.is_empty()) {
		return found;
	}
	return probe_upwards(OS::get_cwd());
}

void _collect_game_cpp_sources_dir(const String& p_dir, bool p_recurse, Vector<String>& r_out)
{
	if (!DirAccess::dir_exists_absolute(p_dir)) {
		return;
	}
	Ref<DirAccess> da = DirAccess::open(p_dir);
	if (da.is_null()) {
		return;
	}
	Vector<String> files;
	Vector<String> subdirs;
	da->list_dir_begin();
	String item = da->get_next();
	while (!item.is_empty()) {
		if (item != "." && item != "..") {
			if (da->current_is_dir()) {
				if (p_recurse && !item.begins_with(".")) {
					subdirs.push_back(p_dir.path_join(item));
				}
			} else if (item.to_lower().ends_with(".cpp") || item.to_lower().ends_with(".c")) {
				files.push_back(p_dir.path_join(item));
			}
		}
		item = da->get_next();
	}
	da->list_dir_end();
	files.sort();
	subdirs.sort();
	for (int i = 0; i < files.size(); i++) {
		r_out.push_back(files[i]);
	}
	for (int i = 0; i < subdirs.size(); i++) {
		_collect_game_cpp_sources_dir(subdirs[i], true, r_out);
	}
}

void _split_ninja_shell_flags(const String& p_line, Vector<String>& r_tokens)
{
	String cur;
	bool in_single = false;
	bool in_double = false;
	const int len = p_line.length();
	for (int i = 0; i < len; i++) {
		const char32_t c = p_line[i];
		if (c == '\\' && !in_single && i + 1 < len) {
			const char32_t nxt = p_line[i + 1];
			if (in_double && (nxt == '"' || nxt == '\\' || nxt == '$' || nxt == '`')) {
				cur += String::chr(nxt);
				i++;
				continue;
			}
			if (!in_double) {
				cur += String::chr(nxt);
				i++;
				continue;
			}
		}
		if (c == '\'' && !in_double) {
			in_single = !in_single;
			continue;
		}
		if (c == '"' && !in_single) {
			in_double = !in_double;
			continue;
		}
		if (!in_single && !in_double && (c == ' ' || c == '\t' || c == '\r' || c == '\n')) {
			if (!cur.is_empty()) {
				r_tokens.push_back(cur);
				cur = String();
			}
			continue;
		}
		cur += String::chr(c);
	}
	if (!cur.is_empty()) {
		r_tokens.push_back(cur);
	}
}

uint64_t _fnv1a_mix_str(uint64_t p_hash, const String& p_str)
{
	CharString utf8 = p_str.utf8();
	const uint8_t* ptr = reinterpret_cast<const uint8_t*>(utf8.get_data());
	const int n = utf8.length();
	for (int i = 0; i < n; i++) {
		p_hash ^= uint64_t(ptr[i]);
		p_hash *= 1099511628211ULL;
	}
	p_hash ^= 0xFFu;
	p_hash *= 1099511628211ULL;
	return p_hash;
}

uint64_t _fnv1a_mix_u64(uint64_t p_hash, uint64_t p_val)
{
	for (int b = 0; b < 8; b++) {
		p_hash ^= (p_val >> (b * 8)) & 0xFFULL;
		p_hash *= 1099511628211ULL;
	}
	return p_hash;
}

uint64_t _file_mtime_ns(const String& p_path)
{
#if defined(UNIX_ENABLED)
	CharString utf8 = p_path.utf8();
	struct stat st;
	if (::stat(utf8.get_data(), &st) == 0) {
#if defined(__APPLE__)
		return uint64_t(st.st_mtimespec.tv_sec) * 1000000000ULL + uint64_t(st.st_mtimespec.tv_nsec);
#else
		return uint64_t(st.st_mtim.tv_sec) * 1000000000ULL + uint64_t(st.st_mtim.tv_nsec);
#endif
	}
	return 0;
#else
	return FileAccess::exists(p_path) ? FileAccess::get_modified_time(p_path) * 1000000000ULL : 0;
#endif
}

bool _depfile_inputs_up_to_date(const String& p_dep_path, uint64_t p_obj_mtime_ns)
{
	if (!FileAccess::exists(p_dep_path)) {
		return false;
	}
	String txt = FileAccess::get_file_as_string(p_dep_path);
	int colon = txt.find(":");
	if (colon < 0) {
		return false;
	}
	String rhs = txt.substr(colon + 1).replace("\\\r\n", " ").replace("\\\n", " ");
	Vector<String> deps;
	String cur;
	const int len = rhs.length();
	for (int i = 0; i < len; i++) {
		const char32_t c = rhs[i];
		if (c == '\\' && i + 1 < len && rhs[i + 1] == ' ') {
			cur += " ";
			i++;
			continue;
		}
		if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
			if (!cur.is_empty()) {
				deps.push_back(cur);
				cur = String();
			}
			continue;
		}
		cur += String::chr(c);
	}
	if (!cur.is_empty()) {
		deps.push_back(cur);
	}
	if (deps.is_empty()) {
		return false;
	}
	for (int i = 0; i < deps.size(); i++) {
		const String& dep = deps[i];
		if (dep.ends_with(".gch")) {
			continue;
		}
		uint64_t dep_mt = _file_mtime_ns(dep);
		if (dep_mt == 0 || dep_mt > p_obj_mtime_ns) {
			return false;
		}
	}
	return true;
}

bool _host_supports_cpp_builds()
{
#if defined(WEB_ENABLED) || defined(ANDROID_ENABLED) || defined(IOS_ENABLED) || defined(VISIONOS_ENABLED)
	return false;
#else
	return true;
#endif
}

const char* _primary_game_module_relpath()
{
#if defined(WINDOWS_ENABLED)
	return "bin/game.dll";
#elif defined(MACOS_ENABLED)
	return "bin/libgame.dylib";
#elif defined(WEB_ENABLED)
	return "bin/libgame.wasm";
#elif defined(IOS_ENABLED) || defined(VISIONOS_ENABLED)
	return "Frameworks/libgame.framework";
#else
	return "bin/libgame.so";
#endif
}

const char* _primary_build_script_name()
{
#if defined(WINDOWS_ENABLED)
	return "build_game.bat";
#else
	return "build_game.sh";
#endif
}

String _voltaire_sdk_cache_base_dir(const String& p_fallback_dir)
{
	const char* env_keys[] = { "TMPDIR", "TEMP", "TMP" };
	for (size_t i = 0; i < sizeof(env_keys) / sizeof(env_keys[0]); i++) {
		String v = OS::get_environment(env_keys[i]).strip_edges();
		if (!v.is_empty() && DirAccess::dir_exists_absolute(v)) {
			return v.simplify_path();
		}
	}
	String cp = OS::get_cache_path().strip_edges();
	if (!cp.is_empty() && DirAccess::dir_exists_absolute(cp)) {
		return cp.simplify_path();
	}
#if defined(UNIX_ENABLED)
	if (DirAccess::dir_exists_absolute("/tmp")) {
		return "/tmp";
	}
#endif
	return p_fallback_dir;
}
} // namespace

namespace GameModule
{
String derive_c_compiler(const String& p_cxx_bin, bool p_use_msvc_cl);
void build_c_compile_args(const Vector<String>& p_sdk_flags, bool p_use_msvc_cl,
	const String& p_clean_dir, const String& p_src, const String& p_obj_path,
	const String& p_dep_path, List<String>& r_args);
bool try_build_foreign_c_abi_project(
	const String& p_clean_dir, const String& p_engine_root, const String& p_out_so, bool& r_attempted);

bool build_project(const String& p_project_dir, const String& p_project_name)
{
	if (!_host_supports_cpp_builds()) {
		OS::printerr("GameModule::build_project: On-device C++ compilation is not available on this platform.\n");
		return false;
	}
	String base_cwd = s_initial_launch_cwd.is_empty() ? OS::get_cwd() : s_initial_launch_cwd;
	String target_dir = p_project_dir.strip_edges();
	if (target_dir.is_empty()) {
		target_dir = base_cwd;
	} else if (target_dir.is_relative_path()) {
		target_dir = base_cwd.path_join(target_dir);
	}
	String clean_dir = target_dir.simplify_path();
	if (!DirAccess::dir_exists_absolute(clean_dir)) {
		OS::printerr("GameModule::build_project: Project directory does not exist: %s\n",
			clean_dir.utf8().get_data());
		return false;
	}

	String vltr_path = clean_dir.path_join("project.vltr");
	if (!FileAccess::exists(vltr_path)) {
		VoltaireProjectFile pf;
		String title = p_project_name.strip_edges();
		if (title.is_empty()) {
			title = clean_dir.get_file();
		}
		vltr_project_init(&pf, title.utf8().get_data(), "res://main.vscn");
		pf.header.flags |= PROJECT_FLAG_USE_3D;
		Ref<FileAccess> vfa = FileAccess::open(vltr_path, FileAccess::WRITE);
		if (vfa.is_valid()) {
			vfa->store_buffer(reinterpret_cast<const uint8_t*>(&pf), sizeof(VoltaireProjectFile));
			vfa->close();
			OS::print("Wrote %s\n", vltr_path.utf8().get_data());
		}
	}

	String engine_root = _detect_voltaire_engine_root();
	if (engine_root.is_empty()) {
		OS::printerr("GameModule::build_project: Could not locate Voltaire engine root. Set VOLTAIRE_ROOT.\n");
		return false;
	}
	String out_dir = clean_dir.path_join("bin");
#if defined(WINDOWS_ENABLED)
	String out_so = out_dir.path_join("game.dll");
#elif defined(MACOS_ENABLED)
	String out_so = out_dir.path_join("libgame.dylib");
#else
	String out_so = out_dir.path_join("libgame.so");
#endif

	Vector<String> sources;
	_collect_game_cpp_sources_dir(clean_dir, false, sources);
	_collect_game_cpp_sources_dir(clean_dir.path_join("src"), true, sources);
	if (sources.is_empty()) {
		bool foreign_attempted = false;
		bool foreign_ok = try_build_foreign_c_abi_project(clean_dir, engine_root, out_so, foreign_attempted);
		if (foreign_attempted) {
			if (foreign_ok) {
				OS::print("Built %s\n", out_so.utf8().get_data());
			}
			return foreign_ok;
		}
		OS::print("No C/C++ or C-ABI module sources found in %s; nothing to compile yet.\n",
			clean_dir.utf8().get_data());
		return true;
	}
	bool any_cpp = false;
	for (int i = 0; i < sources.size(); i++) {
		if (!sources[i].to_lower().ends_with(".c")) {
			any_cpp = true;
			break;
		}
	}

	String raw_cxxflags;
	String ninja_cxx;
	String ninja_path = engine_root.path_join("build/voltaire.ninja");
	if (FileAccess::exists(ninja_path)) {
		Ref<FileAccess> nfa = FileAccess::open(ninja_path, FileAccess::READ);
		if (nfa.is_valid()) {
			while (!nfa->eof_reached()) {
				String ln = nfa->get_line().strip_edges();
				if (raw_cxxflags.is_empty() &&
					(ln.begins_with("cxxflags_voltaire_editor_") ||
						ln.begins_with("cxxflags_voltaire_debug_") ||
						ln.begins_with("cxxflags_voltaire_template_debug_"))) {
					int eq = ln.find("=");
					if (eq >= 0) {
						raw_cxxflags = ln.substr(eq + 1).strip_edges();
					}
				} else if (ninja_cxx.is_empty() && ln.begins_with("command = ") &&
						   (ln.contains("$cxxflags ") || ln.contains("$cxxflags_voltaire_"))) {
					String cmd_rhs = ln.substr(10).strip_edges();
					int sp = cmd_rhs.find(" ");
					if (sp > 0) {
						String cand_cc = cmd_rhs.substr(0, sp).strip_edges();
						if (!cand_cc.begins_with("$")) {
							ninja_cxx = cand_cc;
						}
					}
				}
				if (!raw_cxxflags.is_empty() && !ninja_cxx.is_empty()) {
					break;
				}
			}
		}
	}

	String cxx_bin = OS::get_environment("VOLTAIRE_CXX").strip_edges();
	if (cxx_bin.is_empty() && !ninja_cxx.is_empty()) {
		cxx_bin = ninja_cxx;
	}
	if (cxx_bin.is_empty()) {
		cxx_bin = OS::get_environment("CXX").strip_edges();
	}

	bool use_msvc_cl = false;
#if defined(WINDOWS_ENABLED)
	{
		String low_cc = cxx_bin.to_lower();
		if (low_cc == "cl" || low_cc == "cl.exe" || low_cc.ends_with("/cl.exe") ||
			low_cc.ends_with("\\cl.exe") || (cxx_bin.is_empty() && raw_cxxflags.begins_with("/"))) {
			use_msvc_cl = true;
		}
	}
#endif
	if (cxx_bin.is_empty()) {
		if (use_msvc_cl) {
			cxx_bin = "cl";
		} else {
#if defined(MACOS_ENABLED)
			cxx_bin = "clang++";
#else
			cxx_bin = "g++";
#endif
		}
	}
#if defined(UNIX_ENABLED) && !defined(MACOS_ENABLED)
	if (cxx_bin == "g++") {
		List<String> ver_args;
		ver_args.push_back("--version");
		String ver_out;
		int vrc = 0;
		if (OS::execute("g++", ver_args, &ver_out, &vrc, false) != OK || vrc != 0) {
			cxx_bin = "clang++";
		}
	}
#endif
	const bool is_clang = !use_msvc_cl && cxx_bin.to_lower().contains("clang");

	Vector<String> sdk_flags;
	if (!raw_cxxflags.is_empty()) {
		Vector<String> parsed_tokens;
		_split_ninja_shell_flags(raw_cxxflags, parsed_tokens);
		for (int i = 0; i < parsed_tokens.size(); i++) {
			const String& tok = parsed_tokens[i];
			if (use_msvc_cl) {
				if (tok.begins_with("/I") || tok.begins_with("-I") || tok == "/Zi" ||
					tok == "/Z7" || tok.begins_with("/Fd")) {
					continue;
				}
			} else {
				if (tok.begins_with("-I") || tok == "-g" || tok == "-gdwarf-4" || tok == "-g2") {
					continue;
				}
			}
			sdk_flags.push_back(tok);
		}
	} else if (use_msvc_cl) {
		sdk_flags.push_back("/nologo");
		sdk_flags.push_back("/std:c++17");
		sdk_flags.push_back("/O2");
		sdk_flags.push_back("/w");
		sdk_flags.push_back("/EHsc-");
		sdk_flags.push_back("/GR");
		sdk_flags.push_back("/MD");
		sdk_flags.push_back("/DVOLTAIRE_BUILD");
		sdk_flags.push_back("/DNDEBUG");
		sdk_flags.push_back("/DTHREADS_ENABLED");
		sdk_flags.push_back("/DTOOLS_ENABLED");
		sdk_flags.push_back("/DDEBUG_ENABLED");
		sdk_flags.push_back("/DWINDOWS_ENABLED");
#if defined(REAL_T_IS_DOUBLE)
		sdk_flags.push_back("/DREAL_T_IS_DOUBLE");
#endif
	} else {
		sdk_flags.push_back("-std=gnu++17");
		sdk_flags.push_back("-O2");
		sdk_flags.push_back("-w");
		sdk_flags.push_back("-fno-exceptions");
		sdk_flags.push_back("-DVOLTAIRE_BUILD");
		sdk_flags.push_back("-DNDEBUG");
		sdk_flags.push_back("-DTHREADS_ENABLED");
		sdk_flags.push_back("-DTOOLS_ENABLED");
		sdk_flags.push_back("-DDEBUG_ENABLED");
#if defined(MACOS_ENABLED)
		sdk_flags.push_back("-DMACOS_ENABLED");
		sdk_flags.push_back("-DUNIX_ENABLED");
#elif defined(WINDOWS_ENABLED)
		sdk_flags.push_back("-DWINDOWS_ENABLED");
#else
		sdk_flags.push_back("-DLINUXBSD_ENABLED");
		sdk_flags.push_back("-DUNIX_ENABLED");
#endif
#if defined(REAL_T_IS_DOUBLE)
		sdk_flags.push_back("-DREAL_T_IS_DOUBLE");
#endif
	}

	if (use_msvc_cl) {
		sdk_flags.push_back("/DVOLTAIRE_GAME_MODULE");
		sdk_flags.push_back("/I" + engine_root);
		sdk_flags.push_back("/I" + engine_root.path_join("platform/windows"));
	} else {
		sdk_flags.push_back("-g0");
#if !defined(WINDOWS_ENABLED)
		sdk_flags.push_back("-fPIC");
#endif
#if defined(MACOS_ENABLED)
		if (!sdk_flags.has("-arch")) {
#if defined(__aarch64__) || defined(_M_ARM64)
			sdk_flags.push_back("-arch");
			sdk_flags.push_back("arm64");
#elif defined(__x86_64__) || defined(_M_X64)
			sdk_flags.push_back("-arch");
			sdk_flags.push_back("x86_64");
#endif
		}
#endif
		sdk_flags.push_back("-DVOLTAIRE_GAME_MODULE");
		sdk_flags.push_back("-I" + engine_root);
#if defined(LINUXBSD_ENABLED)
		sdk_flags.push_back("-I" + engine_root.path_join("platform/linuxbsd"));
#elif defined(MACOS_ENABLED)
		sdk_flags.push_back("-I" + engine_root.path_join("platform/macos"));
#elif defined(WINDOWS_ENABLED)
		sdk_flags.push_back("-I" + engine_root.path_join("platform/windows"));
#endif
	}

	uint64_t h = 14695981039346656037ULL;
	h = _fnv1a_mix_str(h, cxx_bin);
	for (int i = 0; i < sdk_flags.size(); i++) {
		h = _fnv1a_mix_str(h, sdk_flags[i]);
	}
	static const char* const k_sdk_headers[] = {
		"core/voltaire_c.h",
		"core/voltaire_game.h",
		"core/typedefs.h",
		"core/os/memory.h",
		"core/os/os.h",
		"core/io/file_access.h",
		"core/io/ip.h",
		"core/io/net_socket.h",
		"core/math/vector2.h",
		"core/string/ustring.h",
		"servers/display/display_server.h",
		"servers/rendering/rendering_server_types.h",
		"servers/rendering/rendering_materials_rd.h",
		"servers/rendering/rendering_backends.h",
		"servers/rendering/platform_os_drivers.h",
		"scene/main/scene_tree.h",
		"scene/main/scene_nodes_2d_3d.h",
		"scene/main/scene_nodes_3d_gui.h",
	};
	for (size_t i = 0; i < sizeof(k_sdk_headers) / sizeof(k_sdk_headers[0]); i++) {
		String hp = engine_root.path_join(k_sdk_headers[i]);
		uint64_t mt = _file_mtime_ns(hp);
		h = _fnv1a_mix_str(h, k_sdk_headers[i]);
		h = _fnv1a_mix_u64(h, mt);
	}
	String sdk_hash_hex = String::num_uint64(h, 16);

	String obj_dir = out_dir.path_join(".obj_" + sdk_hash_hex);
	DirAccess::make_dir_recursive_absolute(obj_dir);

	String sdk_src_hdr = engine_root.path_join("core/voltaire_game.h");
	String cache_base = _voltaire_sdk_cache_base_dir(out_dir);
	String pch_dir = cache_base.path_join("voltaire_game_sdk_" + sdk_hash_hex);
	String pch_hdr = pch_dir.path_join("core/voltaire_game.h");
	String pch_gch = pch_hdr + (is_clang ? ".pch" : ".gch");
	bool has_pch = any_cpp && !use_msvc_cl && FileAccess::exists(pch_gch);
	if (any_cpp && !use_msvc_cl && !has_pch && FileAccess::exists(sdk_src_hdr)) {
		DirAccess::make_dir_recursive_absolute(pch_dir.path_join("core"));
		String hdr_contents = FileAccess::get_file_as_string(sdk_src_hdr);
		{
			Ref<FileAccess> pfa = FileAccess::open(pch_hdr, FileAccess::WRITE);
			if (pfa.is_valid()) {
				pfa->store_string(hdr_contents);
				pfa->close();
			}
		}
		OS::print("Caching Voltaire Game SDK precompiled header (%s) ...\n",
			sdk_hash_hex.utf8().get_data());
		String tmp_gch = pch_gch + ".tmp_" + itos(OS::get_process_id());
		List<String> pch_args;
		pch_args.push_back("-x");
		pch_args.push_back("c++-header");
		for (int i = 0; i < sdk_flags.size(); i++) {
			pch_args.push_back(sdk_flags[i]);
		}
		pch_args.push_back(pch_hdr);
		pch_args.push_back("-o");
		pch_args.push_back(tmp_gch);
		String pipe_out;
		int rc = 0;
		Error err = OS::execute(cxx_bin, pch_args, &pipe_out, &rc, true);
		if (err == OK && rc == 0 && FileAccess::exists(tmp_gch)) {
#if defined(WINDOWS_ENABLED)
			std::remove(pch_gch.utf8().get_data());
#endif
			if (std::rename(tmp_gch.utf8().get_data(), pch_gch.utf8().get_data()) == 0) {
				has_pch = true;
			} else {
				std::remove(tmp_gch.utf8().get_data());
				has_pch = FileAccess::exists(pch_gch);
			}
		} else {
			std::remove(tmp_gch.utf8().get_data());
			if (!pipe_out.is_empty()) {
				OS::printerr("%s\n", pipe_out.utf8().get_data());
			}
		}
	}

	uint64_t pch_mtime = has_pch ? _file_mtime_ns(pch_gch) : 0;
	const char* obj_ext = use_msvc_cl ? ".obj" : ".o";

	Vector<String> obj_paths;
	Vector<int> dirty_indices;
	uint64_t max_obj_mtime = 0;
	String norm_clean = clean_dir.replace("\\", "/");
	for (int i = 0; i < sources.size(); i++) {
		const String& src = sources[i];
		String norm_src = src.replace("\\", "/");
		String rel = norm_src.begins_with(norm_clean + "/")
						 ? norm_src.substr(norm_clean.length() + 1)
						 : norm_src.get_file();
		String safe_name = rel.replace("/", "__").replace("\\", "__") + obj_ext;
		String obj_path = obj_dir.path_join(safe_name);
		String dep_path = obj_path + ".d";
		obj_paths.push_back(obj_path);

		bool up_to_date = false;
		uint64_t obj_mt = _file_mtime_ns(obj_path);
		if (obj_mt > 0) {
			uint64_t src_mt = _file_mtime_ns(src);
			if (obj_mt >= src_mt && (pch_mtime == 0 || obj_mt >= pch_mtime) &&
				(use_msvc_cl || _depfile_inputs_up_to_date(dep_path, obj_mt))) {
				up_to_date = true;
				if (obj_mt > max_obj_mtime) {
					max_obj_mtime = obj_mt;
				}
			}
		}
		if (!up_to_date) {
			dirty_indices.push_back(i);
		}
	}

	uint64_t out_so_mt = _file_mtime_ns(out_so);
	if (dirty_indices.is_empty() && out_so_mt > 0 && out_so_mt >= max_obj_mtime) {
		OS::print("Up to date: %s\n", out_so.utf8().get_data());
		return true;
	}

	OS::print("Building %s (%d/%d source file(s) changed) ...\n",
		out_so.utf8().get_data(), dirty_indices.size(), sources.size());

	const String cc_bin = derive_c_compiler(cxx_bin, use_msvc_cl);
	for (int d = 0; d < dirty_indices.size(); d++) {
		int idx = dirty_indices[d];
		const String& src = sources[idx];
		const String& obj_path = obj_paths[idx];
		String dep_path = obj_path + ".d";
		const bool is_c_src = src.to_lower().ends_with(".c");

		List<String> c_args;
		if (is_c_src) {
			build_c_compile_args(sdk_flags, use_msvc_cl, clean_dir, src, obj_path, dep_path, c_args);
		} else if (use_msvc_cl) {
			for (int i = 0; i < sdk_flags.size(); i++) {
				c_args.push_back(sdk_flags[i]);
			}
			c_args.push_back("/I" + clean_dir);
			c_args.push_back("/c");
			c_args.push_back(src);
			c_args.push_back("/Fo" + obj_path);
		} else {
			if (has_pch) {
				if (is_clang) {
					c_args.push_back("-include-pch");
					c_args.push_back(pch_gch);
				} else {
					c_args.push_back("-I" + pch_dir);
					c_args.push_back("-include");
					c_args.push_back("core/voltaire_game.h");
				}
			}
			for (int i = 0; i < sdk_flags.size(); i++) {
				c_args.push_back(sdk_flags[i]);
			}
			c_args.push_back("-I" + clean_dir);
			c_args.push_back("-MMD");
			c_args.push_back("-MF");
			c_args.push_back(dep_path);
			c_args.push_back("-c");
			c_args.push_back(src);
			c_args.push_back("-o");
			c_args.push_back(obj_path);
		}

		String pipe_out;
		int rc = 0;
		Error err = OS::execute(is_c_src ? cc_bin : cxx_bin, c_args, &pipe_out, &rc, true);
		if (!pipe_out.strip_edges().is_empty()) {
			OS::printerr("%s\n", pipe_out.utf8().get_data());
		}
		if (err != OK || rc != 0) {
			std::remove(obj_path.utf8().get_data());
			return false;
		}
	}

	String tmp_so = out_so + ".tmp_" + itos(OS::get_process_id());
	List<String> link_args;
	if (use_msvc_cl) {
		link_args.push_back("/nologo");
		link_args.push_back("/LD");
		for (int i = 0; i < obj_paths.size(); i++) {
			link_args.push_back(obj_paths[i]);
		}
		String implib = OS::get_executable_path().get_base_dir().path_join("voltaire.lib");
		if (FileAccess::exists(implib)) {
			link_args.push_back(implib);
		}
		link_args.push_back("/Fe" + tmp_so);
	} else {
#if defined(MACOS_ENABLED)
		link_args.push_back("-dynamiclib");
		link_args.push_back("-Wl,-undefined,dynamic_lookup");
#if defined(__aarch64__) || defined(_M_ARM64)
		link_args.push_back("-arch");
		link_args.push_back("arm64");
#elif defined(__x86_64__) || defined(_M_X64)
		link_args.push_back("-arch");
		link_args.push_back("x86_64");
#endif
#elif defined(WINDOWS_ENABLED)
		link_args.push_back("-shared");
#else
		link_args.push_back("-shared");
		link_args.push_back("-fPIC");
#endif
		for (int i = 0; i < obj_paths.size(); i++) {
			link_args.push_back(obj_paths[i]);
		}
#if defined(WINDOWS_ENABLED)
		String mingw_implib =
			OS::get_executable_path().get_base_dir().path_join("libvoltaire.dll.a");
		if (FileAccess::exists(mingw_implib)) {
			link_args.push_back(mingw_implib);
		}
#endif
		link_args.push_back("-o");
		link_args.push_back(tmp_so);
	}

	String link_out;
	int link_rc = 0;
	Error link_err = OS::execute(any_cpp ? cxx_bin : cc_bin, link_args, &link_out, &link_rc, true);
	if (!link_out.strip_edges().is_empty()) {
		OS::printerr("%s\n", link_out.utf8().get_data());
	}
	if (link_err != OK || link_rc != 0 || !FileAccess::exists(tmp_so)) {
		std::remove(tmp_so.utf8().get_data());
		return false;
	}
#if defined(WINDOWS_ENABLED)
	std::remove(out_so.utf8().get_data());
#endif
	if (std::rename(tmp_so.utf8().get_data(), out_so.utf8().get_data()) != 0) {
		std::remove(tmp_so.utf8().get_data());
		OS::printerr("GameModule::build_project: Failed to move %s into place.\n",
			out_so.utf8().get_data());
		return false;
	}

	OS::print("Built %s\n", out_so.utf8().get_data());
	return true;
}
} // namespace GameModule

#ifdef TOOLS_ENABLED

#include "servers/display/display_server.h"

namespace
{
bool _project_3d(
	const Vector3& p_pt, float p_yaw, float p_pitch, const Rect2& p_vp, Point2& r_screen)
{
	const float cy = Math::cos(p_yaw);
	const float sy = Math::sin(p_yaw);
	const float cp = Math::cos(p_pitch);
	const float sp = Math::sin(p_pitch);

	// Orbit around origin at distance 9.0
	float x1 = p_pt.x * cy - p_pt.z * sy;
	float z1 = p_pt.x * sy + p_pt.z * cy;
	float y2 = p_pt.y * cp - z1 * sp;
	float z2 = p_pt.y * sp + z1 * cp + 9.0f;

	if (z2 <= 0.4f) {
		return false;
	}
	const float fov_scale = MIN(p_vp.size.x, p_vp.size.y) * 0.85f;
	r_screen.x = p_vp.position.x + p_vp.size.x * 0.5f + (x1 / z2) * fov_scale;
	r_screen.y = p_vp.position.y + p_vp.size.y * 0.5f - (y2 / z2) * fov_scale;
	return true;
}

bool _ensure_project_build_script(const String& p_project_dir, const String& p_project_name = String())
{
	(void)p_project_name;
	if (p_project_dir.is_empty() || p_project_dir.begins_with("res://")) {
		return false;
	}
	String clean_dir = p_project_dir.simplify_path();
	if (!DirAccess::dir_exists_absolute(clean_dir)) {
		return false;
	}

	String raw_root = _detect_voltaire_engine_root();
	String sh_root = raw_root.replace("\\", "/").replace("\"", "\\\"");
	String bat_root = raw_root.replace("/", "\\").replace("\"", "");
	bool wrote_any = false;

	String sh_path = clean_dir.path_join("build_game.sh");
	bool write_sh = !FileAccess::exists(sh_path);
	if (!write_sh) {
		String existing = FileAccess::get_file_as_string(sh_path);
		if (existing.contains("on a single low-priority CPU core.") || existing.contains("python3 - ")) {
			write_sh = true;
		}
	}
	if (write_sh) {
		Ref<FileAccess> fa = FileAccess::open(sh_path, FileAccess::WRITE);
		if (fa.is_valid()) {
			String sh_txt =
				"#!/bin/sh\n"
				"# Compiles C++ game module sources in this Voltaire project (Linux, macOS, *BSD & MSYS2).\n"
				"# Delegates to Voltaire's built-in incremental + precompiled-SDK builder (--build-game).\n"
				"set -eu\n\n"
				"SCRIPT_DIR=\"$(CDPATH= cd -- \"$(dirname -- \"$0\")\" && pwd)\"\n"
				"DEFAULT_VOLTAIRE_ROOT=\"" + sh_root + "\"\n"
				"ROOT_DIR=\"${VOLTAIRE_ROOT:-${DEFAULT_VOLTAIRE_ROOT}}\"\n"
				"if [ -z \"${ROOT_DIR}\" ] || [ ! -d \"${ROOT_DIR}\" ]; then\n"
				"    ROOT_DIR=\"$(CDPATH= cd -- \"${SCRIPT_DIR}/../..\" && pwd)\"\n"
				"fi\n\n"
				"for CAND in \"${VOLTAIRE_BIN:-}\" \\\n"
				"    \"${ROOT_DIR}\"/bin/*/editor/voltaire \\\n"
				"    \"${ROOT_DIR}\"/bin/*/editor/voltaire.exe \\\n"
				"    \"${ROOT_DIR}\"/bin/*/editor/Voltaire.app/Contents/MacOS/* \\\n"
				"    \"${ROOT_DIR}\"/bin/*/debug/voltaire \\\n"
				"    \"${ROOT_DIR}\"/bin/*/template_debug/voltaire; do\n"
				"    if [ -n \"${CAND}\" ] && [ -f \"${CAND}\" ] && [ -x \"${CAND}\" ]; then\n"
				"        if grep -aq -- \"--build-game\" \"${CAND}\" 2>/dev/null || strings \"${CAND}\" 2>/dev/null | grep -q -- \"--build-game\"; then\n"
				"            VOLTAIRE_ROOT=\"${ROOT_DIR}\" exec \"${CAND}\" --build-game \"${SCRIPT_DIR}\"\n"
				"        fi\n"
				"    fi\n"
				"done\n\n"
				"mkdir -p \"${SCRIPT_DIR}/bin\"\n"
				"UNAME_S=\"$(uname -s 2>/dev/null || echo Linux)\"\n"
				"case \"${UNAME_S}\" in\n"
				"    Darwin*)\n"
				"        CXX_BIN=\"${CXX:-clang++}\"; PLAT_DEF=\"-DMACOS_ENABLED -DUNIX_ENABLED\"\n"
				"        PLAT_INC=\"-I${ROOT_DIR}/platform/macos\"; SHARED_FLAGS=\"-dynamiclib -Wl,-undefined,dynamic_lookup -fPIC\"\n"
				"        OUT_LIB=\"${SCRIPT_DIR}/bin/libgame.dylib\" ;;\n"
				"    MINGW*|MSYS*|CYGWIN*)\n"
				"        CXX_BIN=\"${CXX:-g++}\"; PLAT_DEF=\"-DWINDOWS_ENABLED\"\n"
				"        PLAT_INC=\"-I${ROOT_DIR}/platform/windows\"; SHARED_FLAGS=\"-shared\"\n"
				"        OUT_LIB=\"${SCRIPT_DIR}/bin/game.dll\" ;;\n"
				"    *)\n"
				"        if [ -n \"${CXX:-}\" ]; then CXX_BIN=\"${CXX}\"; elif command -v g++ >/dev/null 2>&1; then CXX_BIN=\"g++\"; else CXX_BIN=\"clang++\"; fi\n"
				"        PLAT_DEF=\"-DLINUXBSD_ENABLED -DUNIX_ENABLED\"\n"
				"        PLAT_INC=\"-I${ROOT_DIR}/platform/linuxbsd\"; SHARED_FLAGS=\"-shared -fPIC\"\n"
				"        OUT_LIB=\"${SCRIPT_DIR}/bin/libgame.so\" ;;\n"
				"esac\n"
				"set --\n"
				"for SRC in \"${SCRIPT_DIR}\"/*.cpp \"${SCRIPT_DIR}\"/src/*.cpp \"${SCRIPT_DIR}\"/src/*/*.cpp; do\n"
				"    [ -f \"${SRC}\" ] && set -- \"$@\" \"${SRC}\"\n"
				"done\n"
				"[ \"$#\" -eq 0 ] && { echo \"No C++ sources found in ${SCRIPT_DIR}.\"; exit 0; }\n"
				"\"${CXX_BIN}\" -std=gnu++17 -O2 -g0 -w -fno-exceptions -DNDEBUG -DTOOLS_ENABLED -DDEBUG_ENABLED \\\n"
				"    -DVOLTAIRE_BUILD -DVOLTAIRE_GAME_MODULE ${PLAT_DEF} -I\"${ROOT_DIR}\" ${PLAT_INC} -I\"${SCRIPT_DIR}\" \\\n"
				"    ${SHARED_FLAGS} \"$@\" -o \"${OUT_LIB}\"\n"
				"echo \"Built ${OUT_LIB}\"\n";
			fa->store_string(sh_txt);
			fa->close();
#if defined(UNIX_ENABLED)
			FileAccess::set_unix_permissions(sh_path, 0755);
#endif
			wrote_any = true;
		}
	}

	String bat_path = clean_dir.path_join("build_game.bat");
	if (!FileAccess::exists(bat_path)) {
		Ref<FileAccess> bfa = FileAccess::open(bat_path, FileAccess::WRITE);
		if (bfa.is_valid()) {
			String bat_txt =
				"@echo off\r\n"
				"setlocal EnableExtensions EnableDelayedExpansion\r\n"
				"if \"%~1\"==\"--editor-bg\" (\r\n"
				"    set \"VOLTAIRE_BIN=%~2\"\r\n"
				"    call \"%~f0\" > \"%~3\" 2>&1\r\n"
				"    > \"%~4\" echo !ERRORLEVEL!\r\n"
				"    exit /b !ERRORLEVEL!\r\n"
				")\r\n"
				"set \"SCRIPT_DIR=%~dp0\"\r\n"
				"if \"%SCRIPT_DIR:~-1%\"==\"\\\" set \"SCRIPT_DIR=%SCRIPT_DIR:~0,-1%\"\r\n"
				"set \"DEFAULT_VOLTAIRE_ROOT=" + bat_root + "\"\r\n"
				"if defined VOLTAIRE_ROOT (set \"ROOT_DIR=%VOLTAIRE_ROOT%\") else (set \"ROOT_DIR=%DEFAULT_VOLTAIRE_ROOT%\")\r\n"
				"if not exist \"%ROOT_DIR%\\core\\voltaire_game.h\" for %%I in (\"%SCRIPT_DIR%\\..\\..\") do set \"ROOT_DIR=%%~fI\"\r\n"
				"if defined VOLTAIRE_BIN if exist \"%VOLTAIRE_BIN%\" (\r\n"
				"    \"%VOLTAIRE_BIN%\" --build-game \"%SCRIPT_DIR%\"\r\n"
				"    exit /b !ERRORLEVEL!\r\n"
				")\r\n"
				"for %%A in (x86_64 arm64 x86_32 arm32) do for %%C in (editor debug template_debug) do for %%E in (voltaire.console.exe voltaire.exe) do (\r\n"
				"    if exist \"%ROOT_DIR%\\bin\\%%A\\%%C\\%%E\" (\r\n"
				"        \"%ROOT_DIR%\\bin\\%%A\\%%C\\%%E\" --build-game \"%SCRIPT_DIR%\"\r\n"
				"        exit /b !ERRORLEVEL!\r\n"
				"    )\r\n"
				")\r\n"
				"if not exist \"%SCRIPT_DIR%\\bin\" mkdir \"%SCRIPT_DIR%\\bin\"\r\n"
				"set \"SRCS=\"\r\n"
				"for %%F in (\"%SCRIPT_DIR%\\*.cpp\") do set \"SRCS=!SRCS! \"%%~fF\"\"\r\n"
				"if exist \"%SCRIPT_DIR%\\src\" for /r \"%SCRIPT_DIR%\\src\" %%F in (*.cpp) do set \"SRCS=!SRCS! \"%%~fF\"\"\r\n"
				"if \"!SRCS!\"==\"\" (echo No C++ sources found in %SCRIPT_DIR%. & exit /b 0)\r\n"
				"where g++ >nul 2>&1 && (g++ -std=gnu++17 -O2 -g0 -w -fno-exceptions -DNDEBUG -DTOOLS_ENABLED -DDEBUG_ENABLED -DVOLTAIRE_BUILD -DVOLTAIRE_GAME_MODULE -DWINDOWS_ENABLED -I\"%ROOT_DIR%\" -I\"%ROOT_DIR%\\platform\\windows\" -I\"%SCRIPT_DIR%\" -shared !SRCS! -o \"%SCRIPT_DIR%\\bin\\game.dll\" & exit /b !ERRORLEVEL!)\r\n"
				"where clang++ >nul 2>&1 && (clang++ -std=gnu++17 -O2 -g0 -w -fno-exceptions -DNDEBUG -DTOOLS_ENABLED -DDEBUG_ENABLED -DVOLTAIRE_BUILD -DVOLTAIRE_GAME_MODULE -DWINDOWS_ENABLED -I\"%ROOT_DIR%\" -I\"%ROOT_DIR%\\platform\\windows\" -I\"%SCRIPT_DIR%\" -shared !SRCS! -o \"%SCRIPT_DIR%\\bin\\game.dll\" & exit /b !ERRORLEVEL!)\r\n"
				"where cl >nul 2>&1 && (cl /nologo /std:c++17 /O2 /w /EHsc- /GR /MD /DNDEBUG /DTOOLS_ENABLED /DDEBUG_ENABLED /DVOLTAIRE_BUILD /DVOLTAIRE_GAME_MODULE /DWINDOWS_ENABLED /I\"%ROOT_DIR%\" /I\"%ROOT_DIR%\\platform\\windows\" /I\"%SCRIPT_DIR%\" /LD !SRCS! /Fe:\"%SCRIPT_DIR%\\bin\\game.dll\" & exit /b !ERRORLEVEL!)\r\n"
				"echo Error: Could not find voltaire.exe or a C++ compiler (g++, clang++, or cl.exe).\r\n"
				"exit /b 1\r\n";
			bfa->store_string(bat_txt);
			bfa->close();
			wrote_any = true;
		}
	}
	return wrote_any;
}

static bool _is_native_module_source_name(const String& p_lower)
{
	return p_lower.ends_with(".c") || p_lower.ends_with(".cpp") || p_lower.ends_with(".odin") ||
		p_lower.ends_with(".zig") || p_lower.ends_with(".rs") || p_lower.ends_with(".nim") ||
		p_lower.ends_with(".c3");
}

bool _project_has_cpp_sources(const String& p_clean_dir)
{
	if (FileAccess::exists(p_clean_dir.path_join("game.cpp")) ||
		FileAccess::exists(p_clean_dir.path_join("game.c")) ||
		FileAccess::exists(p_clean_dir.path_join("Cargo.toml")) ||
		FileAccess::exists(p_clean_dir.path_join("build.zig"))) {
		return true;
	}
	const String dirs_to_check[2] = { p_clean_dir, p_clean_dir.path_join("src") };
	for (int d = 0; d < 2; d++) {
		if (!DirAccess::dir_exists_absolute(dirs_to_check[d])) {
			continue;
		}
		Ref<DirAccess> da = DirAccess::open(dirs_to_check[d]);
		if (da.is_null()) {
			continue;
		}
		da->list_dir_begin();
		String item = da->get_next();
		while (!item.is_empty()) {
			if (!da->current_is_dir() && _is_native_module_source_name(item.to_lower())) {
				da->list_dir_end();
				return true;
			}
			item = da->get_next();
		}
		da->list_dir_end();
	}
	return false;
}

bool _ensure_project_starter_game_source(const String& p_project_dir, const String& p_project_name = String())
{
	if (p_project_dir.is_empty() || p_project_dir.begins_with("res://")) {
		return false;
	}
	String clean_dir = p_project_dir.simplify_path();
	if (!DirAccess::dir_exists_absolute(clean_dir) ||
		!FileAccess::exists(clean_dir.path_join("project.vltr"))) {
		return false;
	}
	if (_project_has_cpp_sources(clean_dir)) {
		return false;
	}

	String game_cpp_path = clean_dir.path_join("game.cpp");
	Ref<FileAccess> fa = FileAccess::open(game_cpp_path, FileAccess::WRITE);
	if (fa.is_null()) {
		return false;
	}

	String proj_title = p_project_name.strip_edges();
	if (proj_title.is_empty()) {
		proj_title = UIDraw::read_project_name(clean_dir);
	}
	if (proj_title.is_empty()) {
		proj_title = clean_dir.get_file();
	}
	String escaped_title = proj_title.replace("\\", "\\\\").replace("\"", "\\\"");

	String content =
		"// " + proj_title + " - Voltaire Engine C++ Game Module (2D + 3D Starter)\n"
		"// Compile with: ./build_game.sh (Linux/macOS/BSD) or build_game.bat (Windows)\n"
		"\n"
		"// ===========================================================================\n"
		"// Voltaire Public Game SDK Header (Core, Display, Audio, Physics & SceneTree)\n"
		"// ===========================================================================\n"
		"#include \"core/voltaire_game.h\"\n"
		"\n"
		"// ===========================================================================\n"
		"// Starter Sample: 3D Third-Person Cube + 2D Canvas Node & HUD\n"
		"// ===========================================================================\n"
		"namespace {\n"
		"\n"
		"constexpr float ARENA_W = 1152.0f;\n"
		"constexpr float ARENA_H = 648.0f;\n"
		"constexpr float FLOOR_HALF_EXTENT = 6.5f;\n"
		"constexpr float CUBE_REST_Y = 0.5f;\n"
		"\n"
		"double g_elapsed = 0.0;\n"
		"\n"
		"// 3D scene nodes & third-person controller state\n"
		"Node3D* g_world_3d = nullptr;\n"
		"MeshInstance3D* g_cube_3d = nullptr;\n"
		"Camera3D* g_camera_3d = nullptr;\n"
		"float g_cam_yaw = 0.0f;\n"
		"float g_cube_vel_y = 0.0f;\n"
		"\n"
		"// 2D canvas nodes\n"
		"Node2D* g_player_2d = nullptr;\n"
		"Node2D* g_hud_2d = nullptr;\n"
		"\n"
		"// ---------------------------------------------------------------------------\n"
		"// 3D Example: Third-person cube movement (WASD), camera orbit (Q/E) & hop (Space)\n"
		"// ---------------------------------------------------------------------------\n"
		"void on_cube_3d_physics(Node* p_node, double p_delta, void* p_ud) {\n"
		"\t(void)p_ud;\n"
		"\tNode3D* self = static_cast<Node3D*>(p_node);\n"
		"\tconst float dt = static_cast<float>(CLAMP(p_delta, 0.0, 0.05));\n"
		"\n"
		"\tVector3 move_input;\n"
		"\tbool want_jump = false;\n"
		"\tif (Input::is_initialized()) {\n"
		"\t\tif (Input::is_key_pressed(Key::Q)) {\n"
		"\t\t\tg_cam_yaw += 1.9f * dt;\n"
		"\t\t}\n"
		"\t\tif (Input::is_key_pressed(Key::E)) {\n"
		"\t\t\tg_cam_yaw -= 1.9f * dt;\n"
		"\t\t}\n"
		"\t\tconst Vector3 forward(-std::sin(g_cam_yaw), 0.0f, -std::cos(g_cam_yaw));\n"
		"\t\tconst Vector3 right(std::cos(g_cam_yaw), 0.0f, -std::sin(g_cam_yaw));\n"
		"\t\tif (Input::is_key_pressed(Key::W)) {\n"
		"\t\t\tmove_input += forward;\n"
		"\t\t}\n"
		"\t\tif (Input::is_key_pressed(Key::S)) {\n"
		"\t\t\tmove_input -= forward;\n"
		"\t\t}\n"
		"\t\tif (Input::is_key_pressed(Key::A)) {\n"
		"\t\t\tmove_input -= right;\n"
		"\t\t}\n"
		"\t\tif (Input::is_key_pressed(Key::D)) {\n"
		"\t\t\tmove_input += right;\n"
		"\t\t}\n"
		"\t\twant_jump = Input::is_key_pressed(Key::SPACE);\n"
		"\t}\n"
		"\n"
		"\tVector3 pos = self->get_position();\n"
		"\tif (move_input.length_squared() > 0.0001f) {\n"
		"\t\tmove_input = move_input.normalized();\n"
		"\t\tpos += move_input * (5.5f * dt);\n"
		"\t\tpos.x = CLAMP(pos.x, -FLOOR_HALF_EXTENT, FLOOR_HALF_EXTENT);\n"
		"\t\tpos.z = CLAMP(pos.z, -FLOOR_HALF_EXTENT, FLOOR_HALF_EXTENT);\n"
		"\t\tconst float facing_yaw = std::atan2(-move_input.x, -move_input.z);\n"
		"\t\tself->set_rotation(Vector3(0.0f, facing_yaw, 0.0f));\n"
		"\t}\n"
		"\n"
		"\tif (pos.y <= CUBE_REST_Y + 0.001f && want_jump) {\n"
		"\t\tg_cube_vel_y = 5.8f;\n"
		"\t}\n"
		"\tg_cube_vel_y -= 16.5f * dt;\n"
		"\tpos.y += g_cube_vel_y * dt;\n"
		"\tif (pos.y < CUBE_REST_Y) {\n"
		"\t\tpos.y = CUBE_REST_Y;\n"
		"\t\tg_cube_vel_y = 0.0f;\n"
		"\t}\n"
		"\tself->set_position(pos);\n"
		"\n"
		"\tif (g_camera_3d && g_camera_3d->is_inside_tree()) {\n"
		"\t\tconst Vector3 cam_offset(std::sin(g_cam_yaw) * 6.0f, 3.4f, std::cos(g_cam_yaw) * 6.0f);\n"
		"\t\tconst Vector3 desired_cam = pos + cam_offset;\n"
		"\t\tconst float follow = 1.0f - std::exp(-10.0f * dt);\n"
		"\t\tconst Vector3 cam_pos = g_camera_3d->get_position().lerp(desired_cam, follow);\n"
		"\t\tg_camera_3d->look_at_from_position(cam_pos, pos + Vector3(0.0f, 0.35f, 0.0f));\n"
		"\t}\n"
		"}\n"
		"\n"
		"// ---------------------------------------------------------------------------\n"
		"// 2D Example: Custom-drawn Node2D moved with Arrow keys + 2D HUD overlay\n"
		"// ---------------------------------------------------------------------------\n"
		"void draw_player_2d(CanvasItem* p_item) {\n"
		"\tfloat pulse = 24.0f + 3.0f * std::sin(static_cast<float>(g_elapsed * 5.0));\n"
		"\tp_item->draw_circle(Point2(), pulse, Color(0.18f, 0.82f, 0.98f, 0.22f));\n"
		"\tp_item->draw_rect(Rect2(Point2(-16.0f, -16.0f), Size2(32.0f, 32.0f)), Color(0.20f, 0.85f, 0.98f, 1.0f));\n"
		"\tp_item->draw_rect(Rect2(Point2(-6.0f, -6.0f), Size2(12.0f, 12.0f)), Color(0.95f, 0.98f, 1.0f, 1.0f));\n"
		"}\n"
		"\n"
		"void on_player_2d_physics(Node* p_node, double p_delta, void* p_ud) {\n"
		"\t(void)p_ud;\n"
		"\tNode2D* self = static_cast<Node2D*>(p_node);\n"
		"\tVector2 dir;\n"
		"\tif (Input::is_initialized()) {\n"
		"\t\tif (Input::is_key_pressed(Key::LEFT)) {\n"
		"\t\t\tdir.x -= 1.0f;\n"
		"\t\t}\n"
		"\t\tif (Input::is_key_pressed(Key::RIGHT)) {\n"
		"\t\t\tdir.x += 1.0f;\n"
		"\t\t}\n"
		"\t\tif (Input::is_key_pressed(Key::UP)) {\n"
		"\t\t\tdir.y -= 1.0f;\n"
		"\t\t}\n"
		"\t\tif (Input::is_key_pressed(Key::DOWN)) {\n"
		"\t\t\tdir.y += 1.0f;\n"
		"\t\t}\n"
		"\t}\n"
		"\tif (dir.length_squared() > 0.0f) {\n"
		"\t\tdir = dir.normalized();\n"
		"\t}\n"
		"\tconst float speed = 360.0f;\n"
		"\tPoint2 pos = self->get_position() + dir * (speed * static_cast<float>(p_delta));\n"
		"\tpos.x = CLAMP(pos.x, 28.0f, ARENA_W - 28.0f);\n"
		"\tpos.y = CLAMP(pos.y, 72.0f, ARENA_H - 28.0f);\n"
		"\tself->set_position(pos);\n"
		"\tself->queue_redraw();\n"
		"}\n"
		"\n"
		"void on_game_input(Node* p_node, const InputEvent& p_event, void* p_ud) {\n"
		"\t(void)p_node;\n"
		"\t(void)p_ud;\n"
		"\tif (p_event.type == InputEventType::KEY && p_event.pressed && !p_event.key.echo &&\n"
		"\t\tp_event.key.keycode == Key::ESCAPE) {\n"
		"\t\tSceneTree::quit();\n"
		"\t}\n"
		"}\n"
		"\n"
		"void draw_hud_2d(CanvasItem* p_item) {\n"
		"\tp_item->draw_rect(Rect2(Point2(16.0f, 12.0f), Size2(ARENA_W - 32.0f, 38.0f)),\n"
		"\t\tColor(0.06f, 0.09f, 0.16f, 0.86f));\n"
		"\tRef<Font> font = ThemeDB::is_initialized() ? ThemeDB::get_fallback_font() : Ref<Font>();\n"
		"\tif (font.is_valid()) {\n"
		"\t\tp_item->draw_string(font.ptr(), Point2(28.0f, 36.0f),\n"
		"\t\t\tString::utf8(\"" + escaped_title + "  |  WASD + Space + Q/E: 3D Cube & Cam   Arrows: 2D Node   ESC: Quit\"),\n"
		"\t\t\tHORIZONTAL_ALIGNMENT_LEFT, -1.0f, 15, Color(0.90f, 0.96f, 1.0f, 1.0f));\n"
		"\t}\n"
		"}\n"
		"\n"
		"} // namespace\n"
		"// --- End Starter Sample ---\n"
		"\n"
		"// ===========================================================================\n"
		"// Voltaire Dynamic Game Module Entrypoints\n"
		"// ===========================================================================\n"
		"\n"
		"extern \"C\" void voltaire_game_init(Window* p_root) {\n"
		"\tg_elapsed = 0.0;\n"
		"\tg_cam_yaw = 0.0f;\n"
		"\tg_cube_vel_y = 0.0f;\n"
		"\tp_root->set_title(\"" + escaped_title + "\");\n"
		"\n"
		"\t// 1. 3D World (Environment, Directional Light, Floor, Player Cube & Third-Person Camera)\n"
		"\tg_world_3d = memnew(Node3D);\n"
		"\tg_world_3d->set_name(\"World3D\");\n"
		"\tp_root->add_child(g_world_3d);\n"
		"\n"
		"\tRef<Environment> env;\n"
		"\tenv.instantiate();\n"
		"\tenv->set_background(Environment::BG_COLOR);\n"
		"\tenv->set_bg_color(Color(0.08f, 0.11f, 0.17f, 1.0f));\n"
		"\tenv->set_ambient_source(Environment::AMBIENT_SOURCE_COLOR);\n"
		"\tenv->set_ambient_light_color(Color(0.60f, 0.68f, 0.84f, 1.0f));\n"
		"\tenv->set_ambient_light_energy(0.75f);\n"
		"\tWorldEnvironment* world_env = memnew(WorldEnvironment);\n"
		"\tworld_env->set_name(\"WorldEnvironment\");\n"
		"\tworld_env->set_environment(env);\n"
		"\tg_world_3d->add_child(world_env);\n"
		"\n"
		"\tLight3D* sun = memnew(Light3D(RSE::LIGHT_DIRECTIONAL));\n"
		"\tsun->set_name(\"SunLight3D\");\n"
		"\tsun->set_color(Color(1.0f, 0.96f, 0.90f, 1.0f));\n"
		"\tsun->set_param(Light3D::PARAM_ENERGY, 1.30f);\n"
		"\tsun->look_at_from_position(Vector3(8.0f, 14.0f, 10.0f), Vector3(0.0f, 0.0f, 0.0f));\n"
		"\tg_world_3d->add_child(sun);\n"
		"\n"
		"\tMeshInstance3D* floor_3d = memnew(MeshInstance3D);\n"
		"\tfloor_3d->set_name(\"Floor3D\");\n"
		"\tfloor_3d->set_position(Vector3(0.0f, -0.2f, 0.0f));\n"
		"\tRef<PrimitiveMesh> floor_mesh = memnew(PrimitiveMesh(PrimitiveMesh::MESH_BOX));\n"
		"\tfloor_mesh->set_size(Vector3(14.0f, 0.4f, 14.0f));\n"
		"\tfloor_3d->set_mesh(floor_mesh);\n"
		"\tRef<StandardMaterial3D> floor_mat;\n"
		"\tfloor_mat.instantiate();\n"
		"\tfloor_mat->set_albedo(Color(0.18f, 0.22f, 0.30f, 1.0f));\n"
		"\tfloor_mat->set_roughness(0.75f);\n"
		"\tfloor_3d->set_material_override(floor_mat);\n"
		"\tg_world_3d->add_child(floor_3d);\n"
		"\n"
		"\tg_cube_3d = memnew(MeshInstance3D);\n"
		"\tg_cube_3d->set_name(\"PlayerCube3D\");\n"
		"\tg_cube_3d->set_position(Vector3(0.0f, CUBE_REST_Y, 0.0f));\n"
		"\tRef<PrimitiveMesh> cube_mesh = memnew(PrimitiveMesh(PrimitiveMesh::MESH_BOX));\n"
		"\tcube_mesh->set_size(Vector3(1.0f, 1.0f, 1.0f));\n"
		"\tg_cube_3d->set_mesh(cube_mesh);\n"
		"\tRef<StandardMaterial3D> cube_mat;\n"
		"\tcube_mat.instantiate();\n"
		"\tcube_mat->set_albedo(Color(0.20f, 0.82f, 0.98f, 1.0f));\n"
		"\tcube_mat->set_roughness(0.32f);\n"
		"\tg_cube_3d->set_material_override(cube_mat);\n"
		"\tg_cube_3d->set_physics_process_callback(&on_cube_3d_physics, nullptr);\n"
		"\tg_world_3d->add_child(g_cube_3d);\n"
		"\n"
		"\tg_camera_3d = memnew(Camera3D);\n"
		"\tg_camera_3d->set_name(\"ThirdPersonCamera3D\");\n"
		"\tg_camera_3d->set_perspective(60.0f, 0.1f, 200.0f);\n"
		"\tg_camera_3d->look_at_from_position(Vector3(0.0f, 3.9f, 6.0f), Vector3(0.0f, 0.85f, 0.0f));\n"
		"\tg_camera_3d->make_current();\n"
		"\tg_world_3d->add_child(g_camera_3d);\n"
		"\n"
		"\t// 2. 2D Canvas Nodes (Interactive 2D Node + Top HUD Overlay)\n"
		"\tg_player_2d = memnew(Node2D);\n"
		"\tg_player_2d->set_name(\"Player2D\");\n"
		"\tg_player_2d->set_position(Point2(140.0f, 540.0f));\n"
		"\tg_player_2d->set_custom_draw_size(Size2(40.0f, 40.0f));\n"
		"\tg_player_2d->draw_callback = &draw_player_2d;\n"
		"\tg_player_2d->set_physics_process_callback(&on_player_2d_physics, nullptr);\n"
		"\tg_player_2d->set_input_callback(&on_game_input, nullptr);\n"
		"\tp_root->add_child(g_player_2d);\n"
		"\n"
		"\tg_hud_2d = memnew(Node2D);\n"
		"\tg_hud_2d->set_name(\"Hud2D\");\n"
		"\tg_hud_2d->set_z_index(10);\n"
		"\tg_hud_2d->draw_callback = &draw_hud_2d;\n"
		"\tp_root->add_child(g_hud_2d);\n"
		"\tg_hud_2d->queue_redraw();\n"
		"}\n"
		"\n"
		"extern \"C\" void voltaire_game_process(double p_delta) {\n"
		"\tg_elapsed += p_delta;\n"
		"\tif (g_player_2d && g_player_2d->is_inside_tree()) {\n"
		"\t\tg_player_2d->queue_redraw();\n"
		"\t}\n"
		"}\n"
		"\n"
		"extern \"C\" void voltaire_game_physics_process(double p_delta) {\n"
		"\t(void)p_delta;\n"
		"}\n"
		"\n"
		"extern \"C\" void voltaire_game_shutdown() {\n"
		"\tg_world_3d = nullptr;\n"
		"\tg_cube_3d = nullptr;\n"
		"\tg_camera_3d = nullptr;\n"
		"\tg_player_2d = nullptr;\n"
		"\tg_hud_2d = nullptr;\n"
		"}\n";

	fa->store_string(content);
	fa->close();
	return true;
}

bool _start_project_build_process(const String& p_project_dir, const String& p_project_name,
	ProcessID* r_pid, String* r_log_path, String* r_error_msg)
{
	if (r_pid) {
		*r_pid = 0;
	}
	if (!_host_supports_cpp_builds()) {
		if (r_error_msg) {
			*r_error_msg = "On-device C++ compilation is not supported on this platform; prebuild the game module on desktop.";
		}
		return false;
	}
	if (p_project_dir.is_empty() || p_project_dir.begins_with("res://")) {
		if (r_error_msg) {
			*r_error_msg = "Invalid project directory.";
		}
		return false;
	}
	String clean_dir = p_project_dir.simplify_path();
	if (!DirAccess::dir_exists_absolute(clean_dir)) {
		if (r_error_msg) {
			*r_error_msg = "Project directory does not exist: " + clean_dir;
		}
		return false;
	}

	_ensure_project_build_script(clean_dir, p_project_name);
	String script_name = _primary_build_script_name();
	String script_path = clean_dir.path_join(script_name);
	if (!FileAccess::exists(script_path)) {
		if (r_error_msg) {
			*r_error_msg = "Could not find or generate " + script_name + " in " + clean_dir;
		}
		return false;
	}

	String bin_dir = clean_dir.path_join("bin");
	DirAccess::make_dir_recursive_absolute(bin_dir);
	String log_path = bin_dir.path_join(".voltaire_build.log");
	String exit_path = log_path + ".exit";
	{
		Ref<FileAccess> log_fa = FileAccess::open(log_path, FileAccess::WRITE);
		if (log_fa.is_valid()) {
			log_fa->close();
		}
		if (FileAccess::exists(exit_path)) {
			Ref<DirAccess> da = DirAccess::open(bin_dir);
			if (da.is_valid()) {
				da->remove(exit_path.get_file());
			}
		}
	}

	List<String> args;
	ProcessID pid = 0;
#if defined(WINDOWS_ENABLED)
	String cmd_exe = OS::get_environment("ComSpec").strip_edges();
	if (cmd_exe.is_empty()) {
		cmd_exe = "cmd.exe";
	}
	args.push_back("/C");
	args.push_back(script_path);
	args.push_back("--editor-bg");
	args.push_back(OS::get_executable_path());
	args.push_back(log_path);
	args.push_back(exit_path);
	Error err = OS::create_process(cmd_exe, args, &pid, false);
#else
	args.push_back("-c");
	args.push_back("cd \"$1\" && VOLTAIRE_BIN=\"$5\" /bin/sh \"$2\" > \"$3\" 2>&1; rc=$?; printf '%d\\n' \"$rc\" > \"$4\"; exit \"$rc\"");
	args.push_back("voltaire_build");
	args.push_back(clean_dir);
	args.push_back(script_path);
	args.push_back(log_path);
	args.push_back(exit_path);
	args.push_back(OS::get_executable_path());
	Error err = OS::create_process("/bin/sh", args, &pid);
#endif
	if (err != OK || pid == 0) {
		if (r_error_msg) {
			*r_error_msg = "Failed to spawn build runner for " + script_name + ".";
		}
		return false;
	}

	if (r_pid) {
		*r_pid = pid;
	}
	if (r_log_path) {
		*r_log_path = log_path;
	}
	return true;
}

void _drain_build_log_lines(
	const String& p_log_path, int64_t& r_offset, bool p_flush_partial, Vector<String>& r_lines)
{
	if (p_log_path.is_empty() || !FileAccess::exists(p_log_path)) {
		return;
	}
	Ref<FileAccess> fa = FileAccess::open(p_log_path, FileAccess::READ);
	if (fa.is_null()) {
		return;
	}
	int64_t total_len = (int64_t)fa->get_length();
	if (total_len <= r_offset) {
		return;
	}
	fa->seek((uint64_t)r_offset);
	int64_t to_read = total_len - r_offset;
	Vector<uint8_t> buf;
	buf.resize((int)to_read);
	int64_t got = (int64_t)fa->get_buffer(buf.ptrw(), (uint64_t)to_read);
	if (got <= 0) {
		return;
	}

	int64_t consumed = 0;
	if (!p_flush_partial) {
		for (int64_t i = got - 1; i >= 0; i--) {
			if (buf[(int)i] == '\n') {
				consumed = i + 1;
				break;
			}
		}
		if (consumed <= 0) {
			return;
		}
	} else {
		consumed = got;
	}

	// Strip ANSI CSI sequences (e.g. GCC_COLORS) and sanitize any non-UTF-8 bytes so
	// compiler output never triggers String::append_utf8 errors or prints raw escape codes.
	Vector<uint8_t> clean;
	clean.reserve((int)consumed);
	const uint8_t* src = buf.ptr();
	int64_t idx = 0;
	while (idx < consumed) {
		uint8_t c = src[idx];
		if (c == 0x1b && idx + 1 < consumed && src[idx + 1] == '[') {
			idx += 2;
			while (idx < consumed && !(src[idx] >= 0x40 && src[idx] <= 0x7e)) {
				idx++;
			}
			if (idx < consumed) {
				idx++;
			}
			continue;
		}
		if (c == 0) {
			idx++;
			continue;
		}
		if (c < 0x80) {
			clean.push_back(c);
			idx++;
		} else if ((c >= 0xc2 && c <= 0xdf) && idx + 1 < consumed &&
				   (src[idx + 1] & 0xc0) == 0x80) {
			clean.push_back(c);
			clean.push_back(src[idx + 1]);
			idx += 2;
		} else if ((c >= 0xe0 && c <= 0xef) && idx + 2 < consumed &&
				   (src[idx + 1] & 0xc0) == 0x80 && (src[idx + 2] & 0xc0) == 0x80 &&
				   !(c == 0xe0 && src[idx + 1] < 0xa0) && !(c == 0xed && src[idx + 1] > 0x9f)) {
			clean.push_back(c);
			clean.push_back(src[idx + 1]);
			clean.push_back(src[idx + 2]);
			idx += 3;
		} else if ((c >= 0xf0 && c <= 0xf4) && idx + 3 < consumed &&
				   (src[idx + 1] & 0xc0) == 0x80 && (src[idx + 2] & 0xc0) == 0x80 &&
				   (src[idx + 3] & 0xc0) == 0x80 &&
				   !(c == 0xf0 && src[idx + 1] < 0x90) && !(c == 0xf4 && src[idx + 1] > 0x8f)) {
			clean.push_back(c);
			clean.push_back(src[idx + 1]);
			clean.push_back(src[idx + 2]);
			clean.push_back(src[idx + 3]);
			idx += 4;
		} else {
			clean.push_back('?');
			idx++;
		}
	}

	String chunk = clean.is_empty() ? String() : String::utf8((const char*)clean.ptr(), clean.size());
	r_offset += consumed;
	Vector<String> split = chunk.split("\n", false);
	for (int i = 0; i < split.size(); i++) {
		String line = split[i].trim_suffix("\r").strip_edges(false, true);
		if (!line.is_empty()) {
			r_lines.push_back(line);
		}
	}
}

int _read_build_exit_code(const String& p_log_path)
{
	String exit_path = p_log_path + ".exit";
	if (p_log_path.is_empty() || !FileAccess::exists(exit_path)) {
		return -1;
	}
	Error err = OK;
	String txt = FileAccess::get_file_as_string(exit_path, &err).strip_edges();
	if (err != OK || txt.is_empty()) {
		return -1;
	}
	return (int)txt.to_int();
}

static const char* const k_editor_preview_cam_name = "__voltaire_editor_preview_cam__";
static const char* const k_editor_preview_light_name = "__voltaire_editor_preview_light__";
static const char* const k_editor_preview_env_name = "__voltaire_editor_preview_env__";

bool _is_editor_preview_helper_node(const Node* p_node)
{
	if (!p_node) {
		return false;
	}
	String nm = String(p_node->get_name());
	return nm == k_editor_preview_cam_name || nm == k_editor_preview_light_name ||
		   nm == k_editor_preview_env_name;
}

bool _is_project_cpp_build_stale(const String& p_project_dir)
{
	if (!_host_supports_cpp_builds() || p_project_dir.is_empty() ||
		!_project_has_cpp_sources(p_project_dir)) {
		return false;
	}
#if defined(WINDOWS_ENABLED)
	const char* lib_cands[] = { "bin/game.dll", "bin/libgame.dll", "game.dll", "libgame.dll" };
#elif defined(MACOS_ENABLED)
	const char* lib_cands[] = {
		"bin/libgame.dylib", "libgame.dylib", "bin/game.dylib", "bin/libgame.so"
	};
#else
	const char* lib_cands[] = { "bin/libgame.so", "libgame.so" };
#endif
	uint64_t lib_mtime = 0;
	for (size_t i = 0; i < sizeof(lib_cands) / sizeof(lib_cands[0]); i++) {
		String cand = p_project_dir.path_join(lib_cands[i]);
		if (FileAccess::exists(cand)) {
			lib_mtime = _file_mtime_ns(cand);
			break;
		}
	}
	if (lib_mtime == 0) {
		return true;
	}

	const String dirs_to_check[2] = { p_project_dir, p_project_dir.path_join("src") };
	for (int d = 0; d < 2; d++) {
		if (!DirAccess::dir_exists_absolute(dirs_to_check[d])) {
			continue;
		}
		Ref<DirAccess> da = DirAccess::open(dirs_to_check[d]);
		if (da.is_null()) {
			continue;
		}
		da->list_dir_begin();
		String item = da->get_next();
		while (!item.is_empty()) {
			if (!da->current_is_dir()) {
				String low = item.to_lower();
				if (_is_native_module_source_name(low) || low.ends_with(".h") || low.ends_with(".hpp")) {
					uint64_t mt = _file_mtime_ns(dirs_to_check[d].path_join(item));
					if (mt > lib_mtime) {
						da->list_dir_end();
						return true;
					}
				}
			}
			item = da->get_next();
		}
		da->list_dir_end();
	}
	return false;
}

String _cpp_node_rel_path(const Node* p_node, const Node* p_root)
{
	if (!p_node || p_node == p_root) {
		return String();
	}
	String res = String(p_node->get_name());
	const Node* cur = p_node->get_parent();
	while (cur && cur != p_root) {
		res = String(cur->get_name()) + "/" + res;
		cur = cur->get_parent();
	}
	return res;
}

bool _extract_node3d_material_color(Node* p_node, Color& r_col)
{
	if (!p_node || _is_editor_preview_helper_node(p_node)) {
		return false;
	}
	if (MeshInstance3D* mi = dynamic_cast<MeshInstance3D*>(p_node)) {
		Ref<Material> mat = mi->get_material_override();
		if (mat.is_null() && mi->get_surface_override_material_count() > 0) {
			mat = mi->get_surface_override_material(0);
		}
		if (mat.is_null() && mi->get_mesh().is_valid() && mi->get_mesh()->get_surface_count() > 0) {
			mat = mi->get_mesh()->surface_get_material(0);
		}
		if (StandardMaterial3D* sm = dynamic_cast<StandardMaterial3D*>(mat.ptr())) {
			r_col = sm->get_albedo();
			r_col.a = 1.0f;
			return true;
		}
	}
	for (int i = 0; i < p_node->get_child_count(false); i++) {
		if (_extract_node3d_material_color(p_node->get_child(i, false), r_col)) {
			return true;
		}
	}
	return false;
}

void _apply_node3d_material_color(Node* p_node, const Color& p_col)
{
	if (!p_node || _is_editor_preview_helper_node(p_node)) {
		return;
	}
	if (Light3D* lt = dynamic_cast<Light3D*>(p_node)) {
		lt->set_color(p_col);
	}
	if (MeshInstance3D* mi = dynamic_cast<MeshInstance3D*>(p_node)) {
		Ref<StandardMaterial3D> dup;
		dup.instantiate();
		Ref<Material> cur = mi->get_material_override();
		if (StandardMaterial3D* sm = dynamic_cast<StandardMaterial3D*>(cur.ptr())) {
			dup->set_roughness(sm->get_roughness());
			dup->set_metallic(sm->get_metallic());
		}
		dup->set_albedo(p_col);
		mi->set_material_override(dup);
	}
	for (int i = 0; i < p_node->get_child_count(false); i++) {
		_apply_node3d_material_color(p_node->get_child(i, false), p_col);
	}
}

void _describe_cpp_node(Node* p_node, String& r_type, Color& r_col)
{
	r_type = "Node";
	r_col = Color(0.58f, 0.66f, 0.78f, 1.0f);
	if (!p_node) {
		return;
	}
	if (Camera3D* cam = dynamic_cast<Camera3D*>(p_node)) {
		(void)cam;
		r_type = "Camera3D";
		r_col = Color(0.96f, 0.82f, 0.26f, 1.0f);
		return;
	}
	if (Light3D* lt = dynamic_cast<Light3D*>(p_node)) {
		RSE::LightType ltype = lt->get_light_type();
		r_type = (ltype == RSE::LIGHT_DIRECTIONAL)
					 ? "DirectionalLight3D"
					 : ((ltype == RSE::LIGHT_OMNI) ? "OmniLight3D" : "SpotLight3D");
		r_col = lt->get_color();
		r_col.a = 1.0f;
		return;
	}
	if (dynamic_cast<WorldEnvironment*>(p_node)) {
		r_type = "WorldEnvironment";
		r_col = Color(0.38f, 0.76f, 0.98f, 1.0f);
		return;
	}
	if (PhysicsBody3D* pb3 = dynamic_cast<PhysicsBody3D*>(p_node)) {
		switch (pb3->get_body_mode()) {
		case PhysicsBody3D::MODE_STATIC:
			r_type = "StaticBody3D";
			r_col = Color(0.28f, 0.72f, 0.58f, 1.0f);
			break;
		case PhysicsBody3D::MODE_ANIMATABLE:
			r_type = "AnimatableBody3D";
			r_col = Color(0.72f, 0.46f, 0.98f, 1.0f);
			break;
		case PhysicsBody3D::MODE_CHARACTER:
			r_type = "CharacterBody3D";
			r_col = Color(0.18f, 0.86f, 0.98f, 1.0f);
			break;
		default:
			r_type = "RigidBody3D";
			r_col = Color(0.96f, 0.58f, 0.22f, 1.0f);
			break;
		}
		_extract_node3d_material_color(pb3, r_col);
		return;
	}
	if (MeshInstance3D* mi = dynamic_cast<MeshInstance3D*>(p_node)) {
		r_type = "MeshInstance3D";
		r_col = Color(0.92f, 0.48f, 0.52f, 1.0f);
		_extract_node3d_material_color(mi, r_col);
		return;
	}
	if (dynamic_cast<CollisionShape3D*>(p_node)) {
		r_type = "CollisionShape3D";
		r_col = Color(0.26f, 0.82f, 0.76f, 1.0f);
		return;
	}
	if (Node3D* n3 = dynamic_cast<Node3D*>(p_node)) {
		r_type = "Node3D";
		r_col = Color(0.90f, 0.44f, 0.54f, 1.0f);
		_extract_node3d_material_color(n3, r_col);
		return;
	}
	if (Sprite2D* sp = dynamic_cast<Sprite2D*>(p_node)) {
		r_type = "Sprite2D";
		Color sm = sp->get_self_modulate();
		r_col = (sm == Color(1, 1, 1, 1)) ? Color(0.20f, 0.82f, 0.98f, 1.0f) : Color(sm.r, sm.g, sm.b, 1.0f);
		return;
	}
	if (PhysicsBody2D* pb2 = dynamic_cast<PhysicsBody2D*>(p_node)) {
		switch (pb2->get_body_mode()) {
		case PhysicsBody2D::MODE_STATIC:
			r_type = "StaticBody2D";
			r_col = Color(0.24f, 0.78f, 0.56f, 1.0f);
			break;
		case PhysicsBody2D::MODE_CHARACTER:
			r_type = "CharacterBody2D";
			r_col = Color(0.18f, 0.86f, 0.98f, 1.0f);
			break;
		default:
			r_type = "RigidBody2D";
			r_col = Color(0.98f, 0.60f, 0.24f, 1.0f);
			break;
		}
		return;
	}
	if (dynamic_cast<CollisionShape2D*>(p_node)) {
		r_type = "CollisionShape2D";
		r_col = Color(0.24f, 0.82f, 0.76f, 1.0f);
		return;
	}
	if (Node2D* n2 = dynamic_cast<Node2D*>(p_node)) {
		r_type = "Node2D";
		Color sm = n2->get_self_modulate();
		r_col = (sm == Color(1, 1, 1, 1)) ? Color(0.36f, 0.74f, 0.98f, 1.0f) : Color(sm.r, sm.g, sm.b, 1.0f);
		return;
	}
	if (dynamic_cast<Control*>(p_node)) {
		r_type = "Control";
		r_col = Color(0.36f, 0.88f, 0.56f, 1.0f);
		return;
	}
	if (dynamic_cast<Timer*>(p_node)) {
		r_type = "Timer";
		r_col = Color(0.86f, 0.74f, 0.38f, 1.0f);
		return;
	}
}

bool _shape3d_local_aabb(const Ref<Shape3D>& p_shape, AABB& r_aabb)
{
	if (p_shape.is_null()) {
		return false;
	}
	switch (p_shape->get_shape_type()) {
	case Shape3D::SHAPE_BOX: {
		Vector3 sz = p_shape->get_size();
		r_aabb = AABB(-sz * 0.5f, sz);
		return true;
	}
	case Shape3D::SHAPE_SPHERE: {
		float r = MAX(0.05f, p_shape->get_radius());
		r_aabb = AABB(Vector3(-r, -r, -r), Vector3(r * 2.0f, r * 2.0f, r * 2.0f));
		return true;
	}
	case Shape3D::SHAPE_CAPSULE:
	case Shape3D::SHAPE_CYLINDER: {
		float r = MAX(0.05f, p_shape->get_radius());
		float h = MAX(r * 2.0f, p_shape->get_height());
		r_aabb = AABB(Vector3(-r, -h * 0.5f, -r), Vector3(r * 2.0f, h, r * 2.0f));
		return true;
	}
	default:
		break;
	}
	return false;
}

void _gather_node3d_geometry_aabb(Node* p_node, AABB& r_aabb, bool& r_found)
{
	if (!p_node || _is_editor_preview_helper_node(p_node)) {
		return;
	}
	if (MeshInstance3D* mi = dynamic_cast<MeshInstance3D*>(p_node)) {
		if (mi->is_visible_in_tree() && mi->get_mesh().is_valid()) {
			AABB world_box = mi->get_global_transform().xform(mi->get_mesh()->get_aabb());
			if (!r_found) {
				r_aabb = world_box;
				r_found = true;
			} else {
				r_aabb.merge_with(world_box);
			}
		}
	} else if (CollisionShape3D* cs = dynamic_cast<CollisionShape3D*>(p_node)) {
		AABB local_box;
		if (_shape3d_local_aabb(cs->get_shape(), local_box)) {
			AABB world_box = cs->get_global_transform().xform(local_box);
			if (!r_found) {
				r_aabb = world_box;
				r_found = true;
			} else {
				r_aabb.merge_with(world_box);
			}
		}
	}
	for (int i = 0; i < p_node->get_child_count(false); i++) {
		_gather_node3d_geometry_aabb(p_node->get_child(i, false), r_aabb, r_found);
	}
}

bool _compute_node3d_world_aabb(Node* p_node, AABB& r_aabb)
{
	Node3D* n3 = dynamic_cast<Node3D*>(p_node);
	if (!n3) {
		return false;
	}
	bool found = false;
	_gather_node3d_geometry_aabb(n3, r_aabb, found);
	if (!found) {
		Vector3 p = n3->get_global_position();
		r_aabb = AABB(p - Vector3(0.45f, 0.45f, 0.45f), Vector3(0.9f, 0.9f, 0.9f));
	}
	return true;
}

bool _compute_node2d_world_rect(Node* p_node, const Size2& p_canvas_sz, Rect2& r_rect)
{
	if (!p_node) {
		return false;
	}
	if (Control* ctrl = dynamic_cast<Control*>(p_node)) {
		r_rect = ctrl->get_global_rect();
		if (r_rect.size.x < 8.0f || r_rect.size.y < 8.0f) {
			r_rect.size = Size2(MAX(24.0f, r_rect.size.x), MAX(24.0f, r_rect.size.y));
		}
		return true;
	}
	Node2D* n2 = dynamic_cast<Node2D*>(p_node);
	if (!n2) {
		return false;
	}
	Point2 gp = n2->get_global_position();
	if (Sprite2D* sp = dynamic_cast<Sprite2D*>(n2)) {
		Size2 tsz(40.0f, 40.0f);
		if (sp->get_texture().is_valid()) {
			tsz = sp->get_texture()->get_size();
		}
		Vector2 sc = sp->get_global_scale().abs();
		Size2 wsz(MAX(8.0f, tsz.x * sc.x), MAX(8.0f, tsz.y * sc.y));
		Point2 tl = sp->is_centered() ? (gp - wsz * 0.5f) : gp;
		tl += sp->get_offset() * sc;
		r_rect = Rect2(tl, wsz);
		return true;
	}
	Size2 csz = n2->get_custom_draw_size();
	if (csz.x > 1.0f && csz.y > 1.0f) {
		r_rect = Rect2(gp - csz * 0.5f, csz);
		return true;
	}
	// Check direct Sprite2D or CollisionShape2D children (e.g. DefenderShip -> HeroShipSprite, StaticBody2D -> CollisionShape2D)
	bool has_sub = false;
	Rect2 merged;
	for (int i = 0; i < n2->get_child_count(false); i++) {
		Node* ch = n2->get_child(i, false);
		if (CollisionShape2D* cs2 = dynamic_cast<CollisionShape2D*>(ch)) {
			if (cs2->get_shape().is_valid()) {
				Rect2 sr = cs2->get_shape()->get_rect();
				sr.position += cs2->get_global_position();
				merged = has_sub ? merged.merge(sr) : sr;
				has_sub = true;
			}
		} else if (Sprite2D* sp2 = dynamic_cast<Sprite2D*>(ch)) {
			Rect2 sr;
			if (_compute_node2d_world_rect(sp2, p_canvas_sz, sr)) {
				merged = has_sub ? merged.merge(sr) : sr;
				has_sub = true;
			}
		}
	}
	if (has_sub) {
		r_rect = merged;
		return true;
	}
	// Full-canvas layer nodes (e.g. Backdrop, WorldLayer, HudLayer at origin)
	String nm_low = String(n2->get_name()).to_lower();
	if (gp.length_squared() < 1.0f &&
		(nm_low.contains("backdrop") || nm_low.contains("layer") || nm_low.contains("hud"))) {
		if (nm_low.contains("hud")) {
			r_rect = Rect2(Point2(0.0f, 0.0f), Size2(p_canvas_sz.x, MIN(64.0f, p_canvas_sz.y)));
		} else {
			r_rect = Rect2(Point2(0.0f, 0.0f), p_canvas_sz);
		}
		return true;
	}
	r_rect = Rect2(gp - Vector2(22.0f, 22.0f), Size2(44.0f, 44.0f));
	return true;
}

bool _draw_cam3d_segment(RID p_ci, Camera3D* p_cam, const Size2i& p_cam_vp_size,
	const Rect2& p_dest_rect, const Rect2& p_clip_rect, Vector3 p_a, Vector3 p_b,
	const Color& p_col, float p_width = 1.5f)
{
	if (!p_cam || p_cam_vp_size.x <= 0 || p_cam_vp_size.y <= 0) {
		return false;
	}
	const Transform3D cam_xf = p_cam->get_camera_transform();
	const float z_near = MAX(0.08f, (float)p_cam->get_near() * 1.15f);
	Vector3 la = cam_xf.xform_inv(p_a);
	Vector3 lb = cam_xf.xform_inv(p_b);
	if (la.z > -z_near && lb.z > -z_near) {
		return false;
	}
	if (la.z > -z_near) {
		float t = (-z_near - la.z) / (lb.z - la.z);
		la = la.lerp(lb, CLAMP(t, 0.0f, 1.0f));
		p_a = cam_xf.xform(la);
	} else if (lb.z > -z_near) {
		float t = (-z_near - lb.z) / (la.z - lb.z);
		lb = lb.lerp(la, CLAMP(t, 0.0f, 1.0f));
		p_b = cam_xf.xform(lb);
	}
	Point2 ua = p_cam->unproject_position(p_a);
	Point2 ub = p_cam->unproject_position(p_b);
	const Vector2 scale(
		p_dest_rect.size.x / (float)p_cam_vp_size.x,
		p_dest_rect.size.y / (float)p_cam_vp_size.y);
	Point2 sa = p_dest_rect.position + ua * scale;
	Point2 sb = p_dest_rect.position + ub * scale;
	UIDraw::draw_clipped_line(p_ci, p_clip_rect, sa, sb, p_col, p_width);
	return true;
}

void _draw_cam3d_aabb(RID p_ci, Camera3D* p_cam, const Size2i& p_cam_vp_size,
	const Rect2& p_dest_rect, const Rect2& p_clip_rect, const AABB& p_box,
	const Color& p_col, float p_width = 1.8f)
{
	const Vector3 p = p_box.position;
	const Vector3 s = p_box.size;
	const Vector3 c[8] = {
		p,
		p + Vector3(s.x, 0, 0),
		p + Vector3(s.x, 0, s.z),
		p + Vector3(0, 0, s.z),
		p + Vector3(0, s.y, 0),
		p + Vector3(s.x, s.y, 0),
		p + Vector3(s.x, s.y, s.z),
		p + Vector3(0, s.y, s.z),
	};
	const int edges[12][2] = {
		{0, 1}, {1, 2}, {2, 3}, {3, 0},
		{4, 5}, {5, 6}, {6, 7}, {7, 4},
		{0, 4}, {1, 5}, {2, 6}, {3, 7},
	};
	for (int e = 0; e < 12; e++) {
		_draw_cam3d_segment(p_ci, p_cam, p_cam_vp_size, p_dest_rect, p_clip_rect,
			c[edges[e][0]], c[edges[e][1]], p_col, p_width);
	}
}

bool _node_subtree_has_mesh3d(Node* p_node)
{
	if (!p_node || _is_editor_preview_helper_node(p_node)) {
		return false;
	}
	if (MeshInstance3D* mi = dynamic_cast<MeshInstance3D*>(p_node)) {
		if (mi->get_mesh().is_valid()) {
			return true;
		}
	}
	for (int i = 0; i < p_node->get_child_count(false); i++) {
		if (_node_subtree_has_mesh3d(p_node->get_child(i, false))) {
			return true;
		}
	}
	return false;
}

void _draw_meshless_collision3d_gizmos(RID p_ci, Node* p_node, Camera3D* p_cam,
	const Size2i& p_cam_vp_size, const Rect2& p_dest_rect, const Rect2& p_clip_rect)
{
	if (!p_node || _is_editor_preview_helper_node(p_node)) {
		return;
	}
	if (PhysicsBody3D* pb = dynamic_cast<PhysicsBody3D*>(p_node)) {
		if (!_node_subtree_has_mesh3d(pb)) {
			AABB box;
			if (_compute_node3d_world_aabb(pb, box)) {
				Color col = (pb->get_body_mode() == PhysicsBody3D::MODE_STATIC)
								? Color(0.28f, 0.80f, 0.62f, 0.85f)
								: Color(0.74f, 0.54f, 0.98f, 0.90f);
				_draw_cam3d_aabb(
					p_ci, p_cam, p_cam_vp_size, p_dest_rect, p_clip_rect, box, col, 1.5f);
			}
		}
	}
	for (int i = 0; i < p_node->get_child_count(false); i++) {
		_draw_meshless_collision3d_gizmos(
			p_ci, p_node->get_child(i, false), p_cam, p_cam_vp_size, p_dest_rect, p_clip_rect);
	}
}

bool _is_cpp_ident_char(char32_t p_ch)
{
	return (p_ch >= 'a' && p_ch <= 'z') || (p_ch >= 'A' && p_ch <= 'Z') ||
		   (p_ch >= '0' && p_ch <= '9') || p_ch == '_';
}

int _cpp_line_at_offset(const String& p_txt, int p_offset)
{
	int ln = 0;
	int lim = CLAMP(p_offset, 0, p_txt.length());
	for (int i = 0; i < lim; i++) {
		if (p_txt[i] == '\n') {
			ln++;
		}
	}
	return ln;
}

int _skip_cpp_comment_only(const String& p_txt, int p_idx)
{
	const int n = p_txt.length();
	if (p_idx + 1 < n && p_txt[p_idx] == '/') {
		if (p_txt[p_idx + 1] == '/') {
			int i = p_idx + 2;
			while (i < n && p_txt[i] != '\n') {
				i++;
			}
			return i;
		}
		if (p_txt[p_idx + 1] == '*') {
			int i = p_idx + 2;
			while (i + 1 < n && !(p_txt[i] == '*' && p_txt[i + 1] == '/')) {
				i++;
			}
			return (i + 1 < n) ? (i + 2) : n;
		}
	}
	return p_idx;
}

int _skip_cpp_comment_or_literal(const String& p_txt, int p_idx)
{
	const int n = p_txt.length();
	if (p_idx >= n) {
		return p_idx;
	}
	int after_comment = _skip_cpp_comment_only(p_txt, p_idx);
	if (after_comment != p_idx) {
		return after_comment;
	}
	char32_t ch = p_txt[p_idx];
	if (ch == '"' || ch == '\'') {
		int i = p_idx + 1;
		while (i < n) {
			if (p_txt[i] == '\\') {
				i += 2;
				continue;
			}
			if (p_txt[i] == ch) {
				return i + 1;
			}
			i++;
		}
		return n;
	}
	return p_idx;
}

int _find_matching_cpp_delim(
	const String& p_txt, int p_open_idx, char32_t p_open, char32_t p_close)
{
	const int n = p_txt.length();
	if (p_open_idx < 0 || p_open_idx >= n || p_txt[p_open_idx] != p_open) {
		return -1;
	}
	int depth = 1;
	int i = p_open_idx + 1;
	while (i < n) {
		int next_i = _skip_cpp_comment_or_literal(p_txt, i);
		if (next_i != i) {
			i = next_i;
			continue;
		}
		if (p_txt[i] == p_open) {
			depth++;
		} else if (p_txt[i] == p_close) {
			depth--;
			if (depth == 0) {
				return i;
			}
		}
		i++;
	}
	return -1;
}

void _split_cpp_call_args(
	const String& p_txt, int p_open_paren, int p_close_paren, Vector<Pair<int, int>>& r_args)
{
	r_args.clear();
	if (p_open_paren < 0 || p_close_paren <= p_open_paren) {
		return;
	}
	int seg_start = p_open_paren + 1;
	int depth = 0;
	int i = seg_start;
	while (i < p_close_paren) {
		int next_i = _skip_cpp_comment_or_literal(p_txt, i);
		if (next_i != i) {
			i = MIN(next_i, p_close_paren);
			continue;
		}
		char32_t c = p_txt[i];
		if (c == '(' || c == '[' || c == '{') {
			depth++;
		} else if (c == ')' || c == ']' || c == '}') {
			if (depth > 0) {
				depth--;
			}
		} else if (c == ',' && depth == 0) {
			int a = seg_start;
			int b = i;
			while (a < b && p_txt[a] <= 32) {
				a++;
			}
			while (b > a && p_txt[b - 1] <= 32) {
				b--;
			}
			r_args.push_back(Pair<int, int>(a, b));
			seg_start = i + 1;
		}
		i++;
	}
	int a = seg_start;
	int b = p_close_paren;
	while (a < b && p_txt[a] <= 32) {
		a++;
	}
	while (b > a && p_txt[b - 1] <= 32) {
		b--;
	}
	if (a < b || !r_args.is_empty()) {
		r_args.push_back(Pair<int, int>(a, b));
	}
}

String _format_cpp_float(float p_val, bool p_is_3d)
{
	if (!Math::is_finite(p_val) || Math::abs(p_val) < 0.00005f) {
		return "0.0f";
	}
	String s = p_is_3d ? vformat("%.2f", p_val) : vformat("%.1f", p_val);
	if (p_is_3d && s.ends_with("0") && !s.ends_with(".0")) {
		s = s.substr(0, s.length() - 1);
	}
	if (!s.contains(".")) {
		s += ".0";
	}
	return s + "f";
}

String _format_cpp_color_comp(float p_val)
{
	float c = CLAMP(Math::is_finite(p_val) ? p_val : 0.0f, 0.0f, 1.0f);
	if (c < 0.0005f) {
		return "0.0f";
	}
	return vformat("%.2ff", c);
}

bool _try_parse_cpp_float_literal(const String& p_expr, float& r_val)
{
	String s = p_expr.strip_edges();
	while (s.length() >= 2 && s.begins_with("(") && s.ends_with(")") &&
		   _find_matching_cpp_delim(s, 0, '(', ')') == s.length() - 1) {
		s = s.substr(1, s.length() - 2).strip_edges();
	}
	if (s.ends_with("f") || s.ends_with("F")) {
		s = s.substr(0, s.length() - 1).strip_edges();
	}
	if (s.is_empty()) {
		return false;
	}
	int i = 0;
	if (s[0] == '+' || s[0] == '-') {
		i++;
		while (i < s.length() && s[i] <= 32) {
			i++;
		}
	}
	bool has_digit = false;
	bool has_dot = false;
	bool has_exp = false;
	for (; i < s.length(); i++) {
		char32_t c = s[i];
		if (c >= '0' && c <= '9') {
			has_digit = true;
		} else if (c == '.' && !has_dot && !has_exp) {
			has_dot = true;
		} else if ((c == 'e' || c == 'E') && has_digit && !has_exp) {
			has_exp = true;
			has_digit = false;
			if (i + 1 < s.length() && (s[i + 1] == '+' || s[i + 1] == '-')) {
				i++;
			}
		} else {
			return false;
		}
	}
	if (!has_digit) {
		return false;
	}
	r_val = (float)s.to_float();
	return true;
}

void _collect_project_cpp_files(
	const String& p_project_dir, const String& p_open_file_path, Vector<String>& r_files)
{
	r_files.clear();
	if (!p_open_file_path.is_empty()) {
		String low = p_open_file_path.to_lower();
		if ((low.ends_with(".cpp") || low.ends_with(".h") || low.ends_with(".hpp")) &&
			FileAccess::exists(p_open_file_path)) {
			r_files.push_back(p_open_file_path);
		}
	}
	String primary_game = p_project_dir.path_join("game.cpp");
	if (FileAccess::exists(primary_game) && !r_files.has(primary_game)) {
		r_files.push_back(primary_game);
	}
	const String dirs[2] = { p_project_dir, p_project_dir.path_join("src") };
	for (int d = 0; d < 2; d++) {
		if (!DirAccess::dir_exists_absolute(dirs[d])) {
			continue;
		}
		Ref<DirAccess> da = DirAccess::open(dirs[d]);
		if (da.is_null()) {
			continue;
		}
		da->list_dir_begin();
		String it = da->get_next();
		while (!it.is_empty()) {
			if (!da->current_is_dir()) {
				String low = it.to_lower();
				if (_is_native_module_source_name(low) || low.ends_with(".h") || low.ends_with(".hpp")) {
					String fp = dirs[d].path_join(it);
					if (!r_files.has(fp)) {
						r_files.push_back(fp);
					}
				}
			}
			it = da->get_next();
		}
		da->list_dir_end();
	}
}

void _find_cpp_string_literal_hits(
	const String& p_txt, const String& p_target_unquoted, bool p_prefix_match, Vector<int>& r_hits)
{
	r_hits.clear();
	const int n = p_txt.length();
	int i = 0;
	while (i < n) {
		int after_comment = _skip_cpp_comment_only(p_txt, i);
		if (after_comment != i) {
			i = after_comment;
			continue;
		}
		if (p_txt[i] == '\'') {
			i = _skip_cpp_comment_or_literal(p_txt, i);
			continue;
		}
		if (p_txt[i] == '"') {
			int end_q = _skip_cpp_comment_or_literal(p_txt, i);
			if (end_q > i + 1) {
				String inner = p_txt.substr(i + 1, end_q - i - 2);
				if ((!p_prefix_match && inner == p_target_unquoted) ||
					(p_prefix_match && inner.begins_with(p_target_unquoted))) {
					r_hits.push_back(i);
				}
			}
			i = end_q;
			continue;
		}
		i++;
	}
}

void _find_cpp_ident_hits(const String& p_txt, const String& p_ident, Vector<int>& r_hits)
{
	r_hits.clear();
	if (p_ident.is_empty()) {
		return;
	}
	const int n = p_txt.length();
	const int m = p_ident.length();
	int i = 0;
	while (i < n) {
		int next_i = _skip_cpp_comment_or_literal(p_txt, i);
		if (next_i != i) {
			i = next_i;
			continue;
		}
		if (_is_cpp_ident_char(p_txt[i])) {
			int start = i;
			while (i < n && _is_cpp_ident_char(p_txt[i])) {
				i++;
			}
			if (i - start == m && p_txt.substr(start, m) == p_ident) {
				r_hits.push_back(start);
			}
			continue;
		}
		i++;
	}
}

String _extract_trailing_cpp_ident(const String& p_txt, int p_before_idx)
{
	int end = p_before_idx;
	while (end > 0 && p_txt[end - 1] <= 32) {
		end--;
	}
	int start = end;
	while (start > 0 && _is_cpp_ident_char(p_txt[start - 1])) {
		start--;
	}
	return (end > start) ? p_txt.substr(start, end - start) : String();
}

void _analyze_cpp_context_at(const String& p_txt, int p_target_pos, int& r_stmt_start,
	int& r_outer_open_paren, String& r_outer_call_name, String& r_enclosing_fn_name,
	int& r_enclosing_block_open, int& r_enclosing_type_open)
{
	r_stmt_start = 0;
	r_outer_open_paren = -1;
	r_outer_call_name = String();
	r_enclosing_fn_name = String();
	r_enclosing_block_open = -1;
	r_enclosing_type_open = -1;

	const int lim = CLAMP(p_target_pos, 0, p_txt.length());
	Vector<int> brace_stack;
	Vector<String> brace_fn_names;
	Vector<bool> brace_is_type;
	Vector<int> stmt_parens;
	int last_top_paren_open = -1;
	int last_top_paren_close = -1;

	int i = 0;
	while (i < lim) {
		int next_i = _skip_cpp_comment_or_literal(p_txt, i);
		if (next_i != i) {
			i = next_i;
			continue;
		}
		char32_t c = p_txt[i];
		if (c == '(') {
			stmt_parens.push_back(i);
		} else if (c == ')') {
			if (!stmt_parens.is_empty()) {
				int popped_open = stmt_parens[stmt_parens.size() - 1];
				stmt_parens.remove_at(stmt_parens.size() - 1);
				if (stmt_parens.is_empty()) {
					last_top_paren_open = popped_open;
					last_top_paren_close = i;
				}
			}
		} else if (c == '{') {
			String fn_name;
			bool is_type_decl = false;
			{
				String prev_tok;
				int ti = r_stmt_start;
				while (ti < i) {
					int nti = _skip_cpp_comment_or_literal(p_txt, ti);
					if (nti != ti) {
						ti = nti;
						continue;
					}
					if (_is_cpp_ident_char(p_txt[ti])) {
						int ts = ti;
						while (ti < i && _is_cpp_ident_char(p_txt[ti])) {
							ti++;
						}
						String tok = p_txt.substr(ts, ti - ts);
						if ((tok == "class" || tok == "struct") && prev_tok != "enum") {
							is_type_decl = true;
							break;
						}
						prev_tok = tok;
						continue;
					}
					ti++;
				}
			}
			if (!is_type_decl && last_top_paren_open >= r_stmt_start &&
				last_top_paren_close > last_top_paren_open) {
				String cand = _extract_trailing_cpp_ident(p_txt, last_top_paren_open);
				if (!cand.is_empty() && cand != "if" && cand != "for" && cand != "while" &&
					cand != "switch" && cand != "catch") {
					fn_name = cand;
				}
			}
			brace_stack.push_back(i);
			brace_fn_names.push_back(fn_name);
			brace_is_type.push_back(is_type_decl);
			stmt_parens.clear();
			last_top_paren_open = -1;
			last_top_paren_close = -1;
			r_stmt_start = i + 1;
		} else if (c == '}') {
			if (!brace_stack.is_empty()) {
				brace_stack.remove_at(brace_stack.size() - 1);
				brace_fn_names.remove_at(brace_fn_names.size() - 1);
				brace_is_type.remove_at(brace_is_type.size() - 1);
			}
			stmt_parens.clear();
			last_top_paren_open = -1;
			last_top_paren_close = -1;
			r_stmt_start = i + 1;
		} else if (c == ';' && stmt_parens.is_empty()) {
			last_top_paren_open = -1;
			last_top_paren_close = -1;
			r_stmt_start = i + 1;
		}
		i++;
	}

	if (!stmt_parens.is_empty()) {
		r_outer_open_paren = stmt_parens[0];
		r_outer_call_name = _extract_trailing_cpp_ident(p_txt, r_outer_open_paren);
	}
	if (!brace_stack.is_empty()) {
		r_enclosing_block_open = brace_stack[brace_stack.size() - 1];
		for (int b = brace_stack.size() - 1; b >= 0; b--) {
			if (r_enclosing_fn_name.is_empty() && !brace_fn_names[b].is_empty()) {
				r_enclosing_fn_name = brace_fn_names[b];
			}
			if (r_enclosing_type_open < 0 && brace_is_type[b]) {
				r_enclosing_type_open = brace_stack[b];
			}
		}
	}
}

int _find_cpp_stmt_semicolon(const String& p_txt, int p_from_idx)
{
	const int n = p_txt.length();
	int depth = 0;
	int i = MAX(0, p_from_idx);
	while (i < n) {
		int next_i = _skip_cpp_comment_or_literal(p_txt, i);
		if (next_i != i) {
			i = next_i;
			continue;
		}
		char32_t c = p_txt[i];
		if (c == '(' || c == '[' || c == '{') {
			depth++;
		} else if (c == ')' || c == ']' || c == '}') {
			if (depth == 0 && c == '}') {
				return -1;
			}
			if (depth > 0) {
				depth--;
			}
		} else if (c == ';' && depth == 0) {
			return i;
		}
		i++;
	}
	return -1;
}

String _cpp_line_indent_at(const String& p_txt, int p_idx)
{
	int ls = CLAMP(p_idx, 0, p_txt.length());
	while (ls > 0 && p_txt[ls - 1] != '\n') {
		ls--;
	}
	int le = ls;
	while (le < p_txt.length() && (p_txt[le] == ' ' || p_txt[le] == '\t')) {
		le++;
	}
	return p_txt.substr(ls, le - ls);
}

String _extract_tail_field_ident(const String& p_expr)
{
	String s = p_expr.strip_edges();
	int end = s.length();
	int start = end;
	while (start > 0 && _is_cpp_ident_char(s[start - 1])) {
		start--;
	}
	if (start == end) {
		return String();
	}
	for (int i = 0; i < start; i++) {
		char32_t c = s[i];
		if (!_is_cpp_ident_char(c) && c != '.' && c != '-' && c != '>' && c != ' ' && c != '\t') {
			return String();
		}
	}
	return s.substr(start, end - start);
}

bool _try_rewrite_best_vec_ctor_in_range(String& r_txt, int p_start, int p_end, bool p_is_3d,
	const Vector3& p_old_pos, const Vector3& p_new_pos, bool p_allow_all_symbolic,
	int* r_edit_offset, float* r_best_score = nullptr)
{
	const int n = r_txt.length();
	const int lo = CLAMP(p_start, 0, n);
	const int hi = CLAMP(p_end, lo, n);
	const int dim = p_is_3d ? 3 : 2;
	const float tol = p_is_3d ? 0.38f : 2.8f;

	int best_open = -1;
	int best_close = -1;
	Vector<Pair<int, int>> best_args;
	float best_score = 1e18f;

	int i = lo;
	while (i < hi) {
		int next_i = _skip_cpp_comment_or_literal(r_txt, i);
		if (next_i != i) {
			i = next_i;
			continue;
		}
		if (_is_cpp_ident_char(r_txt[i])) {
			int id_start = i;
			while (i < hi && _is_cpp_ident_char(r_txt[i])) {
				i++;
			}
			String tok = r_txt.substr(id_start, i - id_start);
			bool is_vec_ctor =
				p_is_3d ? (tok == "Vector3") : (tok == "Point2" || tok == "Vector2");
			if (!is_vec_ctor) {
				continue;
			}
			int p = i;
			while (p < hi && r_txt[p] <= 32) {
				p++;
			}
			if (p >= hi || r_txt[p] != '(') {
				continue;
			}
			int close_p = _find_matching_cpp_delim(r_txt, p, '(', ')');
			if (close_p < 0 || close_p > hi) {
				continue;
			}
			Vector<Pair<int, int>> args;
			_split_cpp_call_args(r_txt, p, close_p, args);

			int lit_cnt = 0;
			float err_sq = 0.0f;
			bool mismatch = false;
			if (args.is_empty()) {
				lit_cnt = dim;
				for (int k = 0; k < dim; k++) {
					float d = Math::abs(p_old_pos[k]);
					if (d > tol) {
						mismatch = true;
						break;
					}
					err_sq += d * d;
				}
			} else if (args.size() == dim) {
				for (int k = 0; k < dim; k++) {
					String expr = r_txt.substr(args[k].first, args[k].second - args[k].first);
					float lv = 0.0f;
					if (_try_parse_cpp_float_literal(expr, lv)) {
						float d = Math::abs(lv - p_old_pos[k]);
						if (d > tol) {
							mismatch = true;
							break;
						}
						lit_cnt++;
						err_sq += d * d;
					}
				}
			} else {
				mismatch = true;
			}

			if (!mismatch && (lit_cnt > 0 || p_allow_all_symbolic)) {
				float score = err_sq + (float)(dim - lit_cnt) * 0.25f;
				if (score < best_score) {
					best_score = score;
					best_open = p;
					best_close = close_p;
					best_args = args;
				}
			}
			i = close_p + 1;
			continue;
		}
		i++;
	}

	if (best_open < 0) {
		return false;
	}
	if (r_best_score) {
		*r_best_score = best_score;
	}
	if (r_edit_offset) {
		*r_edit_offset = best_open;
	}

	if (best_args.is_empty()) {
		String inside = _format_cpp_float(p_new_pos.x, p_is_3d) + ", " +
						_format_cpp_float(p_new_pos.y, p_is_3d);
		if (p_is_3d) {
			inside += ", " + _format_cpp_float(p_new_pos.z, true);
		}
		r_txt = r_txt.substr(0, best_open + 1) + inside + r_txt.substr(best_close);
		return true;
	}

	const float eps = p_is_3d ? 0.0005f : 0.01f;
	for (int k = dim - 1; k >= 0; k--) {
		float lv = 0.0f;
		String cur_expr = r_txt.substr(best_args[k].first, best_args[k].second - best_args[k].first);
		bool is_lit = _try_parse_cpp_float_literal(cur_expr, lv);
		bool axis_changed = Math::abs(p_new_pos[k] - p_old_pos[k]) > eps ||
							(is_lit && Math::abs(p_new_pos[k] - lv) > eps);
		if (axis_changed) {
			String rep = _format_cpp_float(p_new_pos[k], p_is_3d);
			r_txt = r_txt.substr(0, best_args[k].first) + rep + r_txt.substr(best_args[k].second);
		}
	}
	return true;
}

bool _try_rewrite_color_ctor_in_range(String& r_txt, int p_start, int p_end,
	const Color& p_old_col, const Color& p_new_col, bool p_require_old_match, int* r_edit_offset)
{
	const int n = r_txt.length();
	const int lo = CLAMP(p_start, 0, n);
	const int hi = CLAMP(p_end, lo, n);

	int best_open = -1;
	Vector<Pair<int, int>> best_args;
	float best_err = 1e18f;
	int first_open = -1;
	Vector<Pair<int, int>> first_args;

	int i = lo;
	while (i < hi) {
		int next_i = _skip_cpp_comment_or_literal(r_txt, i);
		if (next_i != i) {
			i = next_i;
			continue;
		}
		if (_is_cpp_ident_char(r_txt[i])) {
			int id_start = i;
			while (i < hi && _is_cpp_ident_char(r_txt[i])) {
				i++;
			}
			if (r_txt.substr(id_start, i - id_start) != "Color") {
				continue;
			}
			int p = i;
			while (p < hi && r_txt[p] <= 32) {
				p++;
			}
			if (p >= hi || r_txt[p] != '(') {
				continue;
			}
			int close_p = _find_matching_cpp_delim(r_txt, p, '(', ')');
			if (close_p < 0 || close_p > hi) {
				continue;
			}
			Vector<Pair<int, int>> args;
			_split_cpp_call_args(r_txt, p, close_p, args);
			if (args.size() == 3 || args.size() == 4) {
				if (first_open < 0) {
					first_open = p;
					first_args = args;
				}
				float cr = 0.0f, cg = 0.0f, cb = 0.0f;
				if (_try_parse_cpp_float_literal(
						r_txt.substr(args[0].first, args[0].second - args[0].first), cr) &&
					_try_parse_cpp_float_literal(
						r_txt.substr(args[1].first, args[1].second - args[1].first), cg) &&
					_try_parse_cpp_float_literal(
						r_txt.substr(args[2].first, args[2].second - args[2].first), cb)) {
					float dr = Math::abs(cr - p_old_col.r);
					float dg = Math::abs(cg - p_old_col.g);
					float db = Math::abs(cb - p_old_col.b);
					if (dr <= 0.22f && dg <= 0.22f && db <= 0.22f) {
						float err = dr * dr + dg * dg + db * db;
						if (err < best_err) {
							best_err = err;
							best_open = p;
							best_args = args;
						}
					}
				}
			}
			i = close_p + 1;
			continue;
		}
		i++;
	}

	if (best_open < 0) {
		if (p_require_old_match || first_open < 0) {
			return false;
		}
		best_open = first_open;
		best_args = first_args;
	}

	if (r_edit_offset) {
		*r_edit_offset = best_open;
	}
	const float comps[3] = { p_new_col.r, p_new_col.g, p_new_col.b };
	for (int k = 2; k >= 0; k--) {
		String rep = _format_cpp_color_comp(comps[k]);
		r_txt = r_txt.substr(0, best_args[k].first) + rep + r_txt.substr(best_args[k].second);
	}
	return true;
}

bool _write_updated_cpp_file(const String& p_path, const String& p_txt)
{
	Ref<FileAccess> fa = FileAccess::open(p_path, FileAccess::WRITE);
	if (fa.is_null()) {
		return false;
	}
	fa->store_string(p_txt);
	fa->close();
	return true;
}

bool _rewrite_indirect_cpp_vec_var(String& r_txt, const String& p_tail_ident, bool p_is_3d,
	const Vector3& p_old_pos, const Vector3& p_new_pos, int* r_edit_offset)
{
	if (p_tail_ident.is_empty()) {
		return false;
	}
	Vector<int> id_hits;
	_find_cpp_ident_hits(r_txt, p_tail_ident, id_hits);
	bool any_updated = false;
	for (int h = id_hits.size() - 1; h >= 0; h--) {
		int p = id_hits[h] + p_tail_ident.length();
		while (p < r_txt.length() && r_txt[p] <= 32) {
			p++;
		}
		if (p >= r_txt.length() || r_txt[p] != '=' ||
			(p + 1 < r_txt.length() && r_txt[p + 1] == '=')) {
			continue;
		}
		int semi = _find_cpp_stmt_semicolon(r_txt, p + 1);
		if (semi < 0) {
			continue;
		}
		int edit_off = -1;
		if (_try_rewrite_best_vec_ctor_in_range(
				r_txt, p + 1, semi, p_is_3d, p_old_pos, p_new_pos, true, &edit_off)) {
			if (r_edit_offset) {
				*r_edit_offset = edit_off;
			}
			any_updated = true;
		}
	}
	return any_updated;
}

bool _sync_cpp_node_position_in_project(const String& p_project_dir, const String& p_open_file_path,
	const String& p_node_name, bool p_is_3d, const Vector3& p_old_local, const Vector3& p_new_local,
	const Vector3& p_old_global, const Vector3& p_new_global, String* r_mod_file, int* r_mod_line)
{
	if (p_project_dir.is_empty() || p_node_name.is_empty() || p_node_name.begins_with("@")) {
		return false;
	}
	Vector<String> cpp_files;
	_collect_project_cpp_files(p_project_dir, p_open_file_path, cpp_files);
	if (cpp_files.is_empty()) {
		return false;
	}

	String base_unindexed;
	String base_prefix;
	int us_pos = p_node_name.rfind("_");
	if (us_pos >= 3) {
		bool suffix_digits = (us_pos + 1 < p_node_name.length());
		for (int k = us_pos + 1; k < p_node_name.length(); k++) {
			if (p_node_name[k] < '0' || p_node_name[k] > '9') {
				suffix_digits = false;
				break;
			}
		}
		if (suffix_digits) {
			base_unindexed = p_node_name.substr(0, us_pos);
			base_prefix = p_node_name.substr(0, us_pos + 1);
		}
	}

	const String new_local_ctor =
		p_is_3d ? vformat("Vector3(%s, %s, %s)", _format_cpp_float(p_new_local.x, true),
					  _format_cpp_float(p_new_local.y, true), _format_cpp_float(p_new_local.z, true))
				: vformat("Point2(%s, %s)", _format_cpp_float(p_new_local.x, false),
					  _format_cpp_float(p_new_local.y, false));

	for (int pass = 0; pass < 3; pass++) {
		if (pass == 1 && base_unindexed.is_empty()) {
			continue;
		}
		if (pass == 2 && base_prefix.is_empty()) {
			break;
		}
		const String target_lit =
			(pass == 0) ? p_node_name : ((pass == 1) ? base_unindexed : base_prefix);
		const bool is_pref = (pass == 2);
		for (int f = 0; f < cpp_files.size(); f++) {
			Error err = OK;
			String txt = FileAccess::get_file_as_string(cpp_files[f], &err);
			if (err != OK || txt.is_empty()) {
				continue;
			}
			Vector<int> lit_hits;
			_find_cpp_string_literal_hits(txt, target_lit, is_pref, lit_hits);
			if (lit_hits.is_empty()) {
				continue;
			}

			for (int h = 0; h < lit_hits.size(); h++) {
				int hit_pos = lit_hits[h];
				int stmt_start = 0;
				int outer_open_paren = -1;
				String outer_call;
				String enclosing_fn;
				int enclosing_block_open = -1;
				int enclosing_type_open = -1;
				_analyze_cpp_context_at(txt, hit_pos, stmt_start, outer_open_paren, outer_call,
					enclosing_fn, enclosing_block_open, enclosing_type_open);
				if (outer_open_paren < 0) {
					continue;
				}
				int outer_close_paren =
					_find_matching_cpp_delim(txt, outer_open_paren, '(', ')');
				if (outer_close_paren < 0) {
					continue;
				}
				int stmt_semi = _find_cpp_stmt_semicolon(txt, outer_close_paren + 1);

				// Pattern A: set_name("NodeName")
				if (outer_call == "set_name") {
					String lhs = txt.substr(stmt_start, outer_open_paren - stmt_start).strip_edges();
					String recv;
					String op;
					if (lhs.ends_with("->set_name")) {
						recv = lhs.substr(0, lhs.length() - 10).strip_edges();
						op = "->";
					} else if (lhs.ends_with(".set_name")) {
						recv = lhs.substr(0, lhs.length() - 9).strip_edges();
						op = ".";
					}

					if (!recv.is_empty() && stmt_semi > 0) {
						int block_end = (enclosing_block_open >= 0)
											? _find_matching_cpp_delim(txt, enclosing_block_open, '{', '}')
											: txt.length();
						if (block_end < 0) {
							block_end = txt.length();
						}
						int scan_end = MIN(block_end, stmt_semi + 2600);
						const char* setters[3] = {
							"set_position", "set_global_position", "look_at_from_position"
						};
						bool found_any_setter = false;
						for (int s = 0; s < 3; s++) {
							String prefix = recv + op + setters[s];
							int search_from = stmt_semi + 1;
							while (search_from < scan_end) {
								int pos_idx = txt.find(prefix, search_from);
								if (pos_idx < 0 || pos_idx >= scan_end) {
									break;
								}
								if (pos_idx > 0 && _is_cpp_ident_char(txt[pos_idx - 1])) {
									search_from = pos_idx + prefix.length();
									continue;
								}
								int p = pos_idx + prefix.length();
								while (p < scan_end && txt[p] <= 32) {
									p++;
								}
								if (p >= scan_end || txt[p] != '(') {
									search_from = p;
									continue;
								}
								int cp = _find_matching_cpp_delim(txt, p, '(', ')');
								if (cp < 0) {
									break;
								}
								found_any_setter = true;
								Vector<Pair<int, int>> sargs;
								_split_cpp_call_args(txt, p, cp, sargs);
								if (!sargs.is_empty()) {
									const bool is_glob = (s == 1);
									const Vector3& told = is_glob ? p_old_global : p_old_local;
									const Vector3& tnew = is_glob ? p_new_global : p_new_local;
									int edit_off = -1;
									if (_try_rewrite_best_vec_ctor_in_range(txt, sargs[0].first,
											sargs[0].second, p_is_3d, told, tnew, true, &edit_off)) {
										if (_write_updated_cpp_file(cpp_files[f], txt)) {
											if (r_mod_file) *r_mod_file = cpp_files[f];
											if (r_mod_line) *r_mod_line = _cpp_line_at_offset(txt, edit_off);
											return true;
										}
									}
									String arg0 = txt.substr(
										sargs[0].first, sargs[0].second - sargs[0].first);
									String tail = _extract_tail_field_ident(arg0);
									if (!tail.is_empty() &&
										_rewrite_indirect_cpp_vec_var(
											txt, tail, p_is_3d, told, tnew, &edit_off)) {
										if (_write_updated_cpp_file(cpp_files[f], txt)) {
											if (r_mod_file) *r_mod_file = cpp_files[f];
											if (r_mod_line) *r_mod_line = _cpp_line_at_offset(txt, edit_off);
											return true;
										}
									}
								}
								search_from = cp + 1;
							}
						}
						if (!found_any_setter && pass == 0) {
							String indent = _cpp_line_indent_at(txt, stmt_start);
							String ins = "\n" + indent + recv + op + "set_position(" + new_local_ctor + ");";
							txt = txt.substr(0, stmt_semi + 1) + ins + txt.substr(stmt_semi + 1);
							if (_write_updated_cpp_file(cpp_files[f], txt)) {
								if (r_mod_file) *r_mod_file = cpp_files[f];
								if (r_mod_line) *r_mod_line = _cpp_line_at_offset(txt, stmt_semi + 2);
								return true;
							}
						}
					} else if (recv.is_empty() && enclosing_type_open >= 0 && stmt_semi > 0) {
						// Unqualified set_name("...") inside a C++ Node subclass body (e.g. DefenderShip)
						int type_close =
							_find_matching_cpp_delim(txt, enclosing_type_open, '{', '}');
						if (type_close > enclosing_type_open) {
							Vector<int> sp_hits;
							_find_cpp_ident_hits(txt, "set_position", sp_hits);
							bool updated_in_type = false;
							int last_edit_off = stmt_semi;
							for (int k = sp_hits.size() - 1; k >= 0; k--) {
								int pos_idx = sp_hits[k];
								if (pos_idx < enclosing_type_open || pos_idx >= type_close) {
									continue;
								}
								int p = pos_idx + 12;
								while (p < type_close && txt[p] <= 32) {
									p++;
								}
								if (p >= type_close || txt[p] != '(') {
									continue;
								}
								int cp = _find_matching_cpp_delim(txt, p, '(', ')');
								if (cp < 0 || cp > type_close) {
									continue;
								}
								int edit_off = -1;
								if (_try_rewrite_best_vec_ctor_in_range(txt, p + 1, cp, p_is_3d,
										p_old_local, p_new_local, true, &edit_off)) {
									updated_in_type = true;
									last_edit_off = edit_off;
								}
							}
							if (!updated_in_type && pass == 0) {
								String indent = _cpp_line_indent_at(txt, stmt_start);
								String ins = "\n" + indent + "set_position(" + new_local_ctor + ");";
								txt = txt.substr(0, stmt_semi + 1) + ins + txt.substr(stmt_semi + 1);
								updated_in_type = true;
								last_edit_off = stmt_semi + 2;
							}
							if (updated_in_type && _write_updated_cpp_file(cpp_files[f], txt)) {
								if (r_mod_file) *r_mod_file = cpp_files[f];
								if (r_mod_line) *r_mod_line = _cpp_line_at_offset(txt, last_edit_off);
								return true;
							}
						}
					}
				} else if (!outer_call.is_empty()) {
					// Pattern B: Builder/helper call taking "NodeName" alongside Vector3/Point2
					Vector<Pair<int, int>> cargs;
					_split_cpp_call_args(txt, outer_open_paren, outer_close_paren, cargs);
					int vec_arg_cnt = 0;
					for (int a = 0; a < cargs.size(); a++) {
						String as = txt.substr(cargs[a].first, cargs[a].second - cargs[a].first);
						if ((p_is_3d && as.begins_with("Vector3")) ||
							(!p_is_3d && (as.begins_with("Point2") || as.begins_with("Vector2")))) {
							vec_arg_cnt++;
						}
					}
					bool allow_sym = (vec_arg_cnt == 1 && outer_call != "add_box_mesh");
					int edit_off = -1;
					if (_try_rewrite_best_vec_ctor_in_range(txt, hit_pos, outer_close_paren, p_is_3d,
							p_old_local, p_new_local, allow_sym, &edit_off) ||
						_try_rewrite_best_vec_ctor_in_range(txt, hit_pos, outer_close_paren, p_is_3d,
							p_old_global, p_new_global, allow_sym, &edit_off)) {
						if (_write_updated_cpp_file(cpp_files[f], txt)) {
							if (r_mod_file) *r_mod_file = cpp_files[f];
							if (r_mod_line) *r_mod_line = _cpp_line_at_offset(txt, edit_off);
							return true;
						}
					}
					if (p_is_3d && outer_call == "add_box_mesh" && cargs.size() == 4 &&
						p_old_local.length() <= 0.38f) {
						txt = txt.substr(0, outer_close_paren) + ", " + new_local_ctor +
							  txt.substr(outer_close_paren);
						if (_write_updated_cpp_file(cpp_files[f], txt)) {
							if (r_mod_file) *r_mod_file = cpp_files[f];
							if (r_mod_line) *r_mod_line = _cpp_line_at_offset(txt, outer_close_paren);
							return true;
						}
					}
				}

				// Pattern C: Factory helper function creating multiple instances (e.g. add_collectible_orb, add_rigid_crate, add_checkpoint)
				if (!enclosing_fn.is_empty() && enclosing_fn != "voltaire_game_init") {
					Vector<int> fn_hits;
					_find_cpp_ident_hits(txt, enclosing_fn, fn_hits);
					int best_call_idx = -1;
					float best_call_score = 1e18f;
					int best_call_open = -1;
					int best_call_close = -1;
					for (int c = 0; c < fn_hits.size(); c++) {
						int p = fn_hits[c] + enclosing_fn.length();
						while (p < txt.length() && txt[p] <= 32) {
							p++;
						}
						if (p >= txt.length() || txt[p] != '(') {
							continue;
						}
						int cp = _find_matching_cpp_delim(txt, p, '(', ')');
						if (cp < 0) {
							continue;
						}
						int after = cp + 1;
						while (after < txt.length() && txt[after] <= 32) {
							after++;
						}
						if (after < txt.length() && txt[after] == '{') {
							continue; // Skip the helper function definition itself
						}
						String probe = txt;
						float sc = 1e18f;
						int dummy_off = -1;
						if (_try_rewrite_best_vec_ctor_in_range(
								probe, p + 1, cp, p_is_3d, p_old_local, p_new_local, false, &dummy_off, &sc)) {
							if (sc < best_call_score) {
								best_call_score = sc;
								best_call_idx = c;
								best_call_open = p;
								best_call_close = cp;
							}
						}
					}
					if (best_call_idx >= 0) {
						int edit_off = -1;
						if (_try_rewrite_best_vec_ctor_in_range(txt, best_call_open + 1,
								best_call_close, p_is_3d, p_old_local, p_new_local, false, &edit_off)) {
							if (_write_updated_cpp_file(cpp_files[f], txt)) {
								if (r_mod_file) *r_mod_file = cpp_files[f];
								if (r_mod_line) *r_mod_line = _cpp_line_at_offset(txt, edit_off);
								return true;
							}
						}
					}
				}
			}
		}
	}
	return false;
}

bool _try_update_material_ident_color(String& r_txt, const String& p_mat_tail,
	const Color& p_old_col, const Color& p_new_col, bool p_require_old_match, int* r_edit_offset)
{
	if (p_mat_tail.is_empty()) {
		return false;
	}
	Vector<int> hits;
	_find_cpp_ident_hits(r_txt, p_mat_tail, hits);
	for (int h = 0; h < hits.size(); h++) {
		int p = hits[h] + p_mat_tail.length();
		while (p < r_txt.length() && r_txt[p] <= 32) {
			p++;
		}
		bool is_assign =
			(p < r_txt.length() && r_txt[p] == '=' && (p + 1 >= r_txt.length() || r_txt[p + 1] != '='));
		bool is_albedo = r_txt.substr(p, 13).begins_with("->set_albedo(") ||
						 r_txt.substr(p, 12).begins_with(".set_albedo(");
		if (!is_assign && !is_albedo) {
			continue;
		}
		int semi = _find_cpp_stmt_semicolon(r_txt, p);
		if (semi < 0) {
			continue;
		}
		if (_try_rewrite_color_ctor_in_range(
				r_txt, p, semi, p_old_col, p_new_col, p_require_old_match, r_edit_offset)) {
			return true;
		}
	}
	return false;
}

bool _sync_cpp_node_color_in_project(const String& p_project_dir, const String& p_open_file_path,
	const String& p_node_name, bool p_is_3d, const Vector3& p_node_local_pos,
	const Color& p_old_col, const Color& p_new_col, String* r_mod_file, int* r_mod_line)
{
	if (p_project_dir.is_empty() || p_node_name.is_empty() || p_node_name.begins_with("@")) {
		return false;
	}
	Vector<String> cpp_files;
	_collect_project_cpp_files(p_project_dir, p_open_file_path, cpp_files);
	if (cpp_files.is_empty()) {
		return false;
	}

	const String new_col_ctor = vformat("Color(%s, %s, %s, 1.0f)",
		_format_cpp_color_comp(p_new_col.r), _format_cpp_color_comp(p_new_col.g),
		_format_cpp_color_comp(p_new_col.b));

	for (int f = 0; f < cpp_files.size(); f++) {
		Error err = OK;
		String txt = FileAccess::get_file_as_string(cpp_files[f], &err);
		if (err != OK || txt.is_empty()) {
			continue;
		}
		Vector<int> lit_hits;
		_find_cpp_string_literal_hits(txt, p_node_name, false, lit_hits);
		if (lit_hits.is_empty()) {
			int us = p_node_name.rfind("_");
			if (us >= 3 && us + 1 < p_node_name.length()) {
				bool digs = true;
				for (int k = us + 1; k < p_node_name.length(); k++) {
					if (p_node_name[k] < '0' || p_node_name[k] > '9') {
						digs = false;
						break;
					}
				}
				if (digs) {
					_find_cpp_string_literal_hits(txt, p_node_name.substr(0, us), false, lit_hits);
				}
			}
		}
		if (lit_hits.is_empty()) {
			continue;
		}

		for (int h = 0; h < lit_hits.size(); h++) {
			int hit_pos = lit_hits[h];
			int stmt_start = 0;
			int outer_open_paren = -1;
			String outer_call;
			String enclosing_fn;
			int enclosing_block_open = -1;
			int enclosing_type_open = -1;
			_analyze_cpp_context_at(txt, hit_pos, stmt_start, outer_open_paren, outer_call,
				enclosing_fn, enclosing_block_open, enclosing_type_open);
			if (outer_open_paren < 0) {
				continue;
			}
			int outer_close_paren =
				_find_matching_cpp_delim(txt, outer_open_paren, '(', ')');
			if (outer_close_paren < 0) {
				continue;
			}
			int stmt_semi = _find_cpp_stmt_semicolon(txt, outer_close_paren + 1);

			if (outer_call != "set_name" && !outer_call.is_empty()) {
				int edit_off = -1;
				if (_try_rewrite_color_ctor_in_range(txt, outer_open_paren, outer_close_paren,
						p_old_col, p_new_col, false, &edit_off)) {
					if (_write_updated_cpp_file(cpp_files[f], txt)) {
						if (r_mod_file) *r_mod_file = cpp_files[f];
						if (r_mod_line) *r_mod_line = _cpp_line_at_offset(txt, edit_off);
						return true;
					}
				}
				Vector<Pair<int, int>> cargs;
				_split_cpp_call_args(txt, outer_open_paren, outer_close_paren, cargs);
				for (int req = 1; req >= 0; req--) {
					for (int a = 0; a < cargs.size(); a++) {
						if (cargs[a].first <= hit_pos) {
							continue;
						}
						String tail = _extract_tail_field_ident(
							txt.substr(cargs[a].first, cargs[a].second - cargs[a].first));
						if (!tail.is_empty() &&
							_try_update_material_ident_color(
								txt, tail, p_old_col, p_new_col, req == 1, &edit_off)) {
							if (_write_updated_cpp_file(cpp_files[f], txt)) {
								if (r_mod_file) *r_mod_file = cpp_files[f];
								if (r_mod_line) *r_mod_line = _cpp_line_at_offset(txt, edit_off);
								return true;
							}
						}
					}
				}
			} else if (outer_call == "set_name" && stmt_semi > 0) {
				String lhs = txt.substr(stmt_start, outer_open_paren - stmt_start).strip_edges();
				String recv;
				String op;
				if (lhs.ends_with("->set_name")) {
					recv = lhs.substr(0, lhs.length() - 10).strip_edges();
					op = "->";
				} else if (lhs.ends_with(".set_name")) {
					recv = lhs.substr(0, lhs.length() - 9).strip_edges();
					op = ".";
				}

				if (!recv.is_empty()) {
					int block_end = (enclosing_block_open >= 0)
										? _find_matching_cpp_delim(txt, enclosing_block_open, '{', '}')
										: txt.length();
					if (block_end < 0) {
						block_end = txt.length();
					}
					int scan_end = MIN(block_end, stmt_semi + 1500);
					const char* csetters[3] = { "set_color", "set_self_modulate", "set_modulate" };
					for (int s = 0; s < 3; s++) {
						String pref = recv + op + csetters[s];
						int idx = txt.find(pref, stmt_semi + 1);
						if (idx >= 0 && idx < scan_end) {
							int semi = _find_cpp_stmt_semicolon(txt, idx);
							int edit_off = -1;
							if (semi > idx &&
								_try_rewrite_color_ctor_in_range(
									txt, idx, semi, p_old_col, p_new_col, false, &edit_off)) {
								if (_write_updated_cpp_file(cpp_files[f], txt)) {
									if (r_mod_file) *r_mod_file = cpp_files[f];
									if (r_mod_line) *r_mod_line = _cpp_line_at_offset(txt, edit_off);
									return true;
								}
							}
						}
					}
					String mat_ov_pref = recv + op + "set_material_override";
					int mov_idx = txt.find(mat_ov_pref, stmt_semi + 1);
					if (mov_idx >= 0 && mov_idx < scan_end) {
						int p = mov_idx + mat_ov_pref.length();
						while (p < scan_end && txt[p] <= 32) {
							p++;
						}
						if (p < scan_end && txt[p] == '(') {
							int cp = _find_matching_cpp_delim(txt, p, '(', ')');
							if (cp > p) {
								String tail = _extract_tail_field_ident(txt.substr(p + 1, cp - p - 1));
								int edit_off = -1;
								if (!tail.is_empty() &&
									_try_update_material_ident_color(
										txt, tail, p_old_col, p_new_col, false, &edit_off)) {
									if (_write_updated_cpp_file(cpp_files[f], txt)) {
										if (r_mod_file) *r_mod_file = cpp_files[f];
										if (r_mod_line) *r_mod_line = _cpp_line_at_offset(txt, edit_off);
										return true;
									}
								}
							}
						}
					}
					// Check nearby sub-block material Color(...) matching old_col (e.g. RunnerCharacter3D -> player_body_mat)
					int nearby_off = -1;
					if (p_is_3d &&
						_try_rewrite_color_ctor_in_range(
							txt, stmt_semi + 1, MIN(block_end, stmt_semi + 950), p_old_col,
							p_new_col, true, &nearby_off)) {
						if (_write_updated_cpp_file(cpp_files[f], txt)) {
							if (r_mod_file) *r_mod_file = cpp_files[f];
							if (r_mod_line) *r_mod_line = _cpp_line_at_offset(txt, nearby_off);
							return true;
						}
					}
				} else if (enclosing_type_open >= 0) {
					int type_close = _find_matching_cpp_delim(txt, enclosing_type_open, '{', '}');
					if (type_close > enclosing_type_open) {
						const char* csetters[3] = { "set_color", "set_self_modulate", "set_modulate" };
						for (int s = 0; s < 3; s++) {
							Vector<int> chits;
							_find_cpp_ident_hits(txt, csetters[s], chits);
							for (int k = 0; k < chits.size(); k++) {
								if (chits[k] >= enclosing_type_open && chits[k] < type_close) {
									int semi = _find_cpp_stmt_semicolon(txt, chits[k]);
									int edit_off = -1;
									if (semi > chits[k] &&
										_try_rewrite_color_ctor_in_range(
											txt, chits[k], semi, p_old_col, p_new_col, false, &edit_off)) {
										if (_write_updated_cpp_file(cpp_files[f], txt)) {
											if (r_mod_file) *r_mod_file = cpp_files[f];
											if (r_mod_line) *r_mod_line = _cpp_line_at_offset(txt, edit_off);
											return true;
										}
									}
								}
							}
						}
					}
				}

				// Factory function callsite material match (e.g. add_rigid_crate / add_collectible_orb)
				if (!enclosing_fn.is_empty() && enclosing_fn != "voltaire_game_init") {
					Vector<int> fn_hits;
					_find_cpp_ident_hits(txt, enclosing_fn, fn_hits);
					for (int c = 0; c < fn_hits.size(); c++) {
						int p = fn_hits[c] + enclosing_fn.length();
						while (p < txt.length() && txt[p] <= 32) {
							p++;
						}
						if (p >= txt.length() || txt[p] != '(') {
							continue;
						}
						int cp = _find_matching_cpp_delim(txt, p, '(', ')');
						if (cp < 0) {
							continue;
						}
						int after = cp + 1;
						while (after < txt.length() && txt[after] <= 32) {
							after++;
						}
						if (after < txt.length() && txt[after] == '{') {
							continue;
						}
						String probe = txt;
						if (_try_rewrite_best_vec_ctor_in_range(probe, p + 1, cp, p_is_3d,
								p_node_local_pos, p_node_local_pos, false, nullptr)) {
							Vector<Pair<int, int>> fargs;
							_split_cpp_call_args(txt, p, cp, fargs);
							int edit_off = -1;
							for (int a = 0; a < fargs.size(); a++) {
								String tail = _extract_tail_field_ident(
									txt.substr(fargs[a].first, fargs[a].second - fargs[a].first));
								if (!tail.is_empty() &&
									_try_update_material_ident_color(
										txt, tail, p_old_col, p_new_col, false, &edit_off)) {
									if (_write_updated_cpp_file(cpp_files[f], txt)) {
										if (r_mod_file) *r_mod_file = cpp_files[f];
										if (r_mod_line) *r_mod_line = _cpp_line_at_offset(txt, edit_off);
										return true;
									}
								}
							}
						}
					}
				}
				if (!p_is_3d) {
					// 2D CanvasItem without existing color call: insert set_self_modulate(Color(...))
					String indent = _cpp_line_indent_at(txt, stmt_start);
					String prefix = recv.is_empty() ? String() : (recv + op);
					String ins = "\n" + indent + prefix + "set_self_modulate(" + new_col_ctor + ");";
					txt = txt.substr(0, stmt_semi + 1) + ins + txt.substr(stmt_semi + 1);
					if (_write_updated_cpp_file(cpp_files[f], txt)) {
						if (r_mod_file) *r_mod_file = cpp_files[f];
						if (r_mod_line) *r_mod_line = _cpp_line_at_offset(txt, stmt_semi + 2);
						return true;
					}
				}
			}
		}
	}
	return false;
}
} // namespace

static void _apply_editor_cpp_sync_ui_feedback(
	const String& p_node_nm, const String& p_mod_file, int p_mod_line)
{
	if (!EditorUI::data || p_mod_file.is_empty()) {
		return;
	}
	EditorUI::Data* d = EditorUI::data;
	if (d->open_file_path == p_mod_file || d->open_file_path.is_empty()) {
		int prev_scroll = d->script_scroll_line;
		bool was_script_view = (d->view_mode == EditorUI::VIEW_SCRIPT);
		EditorUI::open_text_file(p_mod_file);
		EditorUI::editor_script_set_caret(d->script_lines, d->caret_line, p_mod_line, 0);
		d->script_scroll_line = was_script_view
									? CLAMP(prev_scroll, 0, MAX(0, (int)d->script_lines.size() - 1))
									: MAX(0, d->caret_line - 6);
	}
	String prefix = "Auto-updated '" + p_node_nm + "' in res://";
	String msg = vformat("%s%s:%d", prefix, p_mod_file.get_file(), p_mod_line + 1);
	if (!d->logs.is_empty() && d->logs[d->logs.size() - 1].begins_with(prefix)) {
		d->logs.write[d->logs.size() - 1] = msg;
		std::get<8>(d->ui) = true;
	} else {
		EditorUI::add_log(msg);
	}
}

void EditorUI::sync_cpp_selected_node_position(Node* p_node, bool p_is_3d,
	const Vector3& p_old_local, const Vector3& p_new_local, const Vector3& p_old_global,
	const Vector3& p_new_global)
{
	if (!data || !p_node || data->project_path.is_empty()) {
		return;
	}
	if (!data->open_file_path.is_empty() && data->script_dirty) {
		save_open_text_file();
	}
	String raw_nm = String(p_node->get_name());
	String mod_file;
	int mod_line = 0;
	if (_sync_cpp_node_position_in_project(data->project_path, data->open_file_path, raw_nm,
			p_is_3d, p_old_local, p_new_local, p_old_global, p_new_global, &mod_file, &mod_line)) {
		_apply_editor_cpp_sync_ui_feedback(raw_nm, mod_file, mod_line);
	}
}

void EditorUI::sync_cpp_selected_node_color(
	Node* p_node, const Color& p_old_col, const Color& p_new_col)
{
	if (!data || !p_node || data->project_path.is_empty()) {
		return;
	}
	if (!data->open_file_path.is_empty() && data->script_dirty) {
		save_open_text_file();
	}
	String raw_nm = String(p_node->get_name());
	bool is_3d = (dynamic_cast<Node3D*>(p_node) != nullptr);
	Vector3 loc_pos;
	if (Node3D* n3 = dynamic_cast<Node3D*>(p_node)) {
		loc_pos = n3->get_position();
	} else if (Node2D* n2 = dynamic_cast<Node2D*>(p_node)) {
		loc_pos = Vector3(n2->get_position().x, n2->get_position().y, 0.0f);
	}
	String mod_file;
	int mod_line = 0;
	if (_sync_cpp_node_color_in_project(data->project_path, data->open_file_path, raw_nm, is_3d,
			loc_pos, p_old_col, p_new_col, &mod_file, &mod_line)) {
		_apply_editor_cpp_sync_ui_feedback(raw_nm, mod_file, mod_line);
	}
}

bool EditorUI::_can_modify_selected_node()
{
	if (!data) {
		return false;
	}
	if (data->cpp_preview_active) {
		return data->selected_cpp_idx >= 0 &&
			   data->selected_cpp_idx < (int)data->cpp_nodes.size() &&
			   std::get<0>(data->cpp_nodes[data->selected_cpp_idx]) != nullptr;
	}
	return data->selected_entity_idx >= 0 &&
		   data->selected_entity_idx < (int)data->entities.size();
}

bool EditorUI::_can_delete_selected_node()
{
	if (!data || data->cpp_preview_active) {
		return false;
	}
	// Keep index 0 (Root) so scene always has a root node
	return data->selected_entity_idx > 0 &&
		   data->selected_entity_idx < (int)data->entities.size();
}

bool EditorUI::_can_build_game()
{
	return _host_supports_cpp_builds() && data && !data->playing && data->build_pid == 0 &&
		   !data->project_path.is_empty();
}

void EditorUI::add_log(const String& p_msg)
{
	if (!data) {
		return;
	}
	data->logs.push_back(p_msg);
	if (data->logs.size() > 64) {
		data->logs.remove_at(0);
	}
	std::get<8>(data->ui) = true;
}

void EditorUI::scan_project_files()
{
	if (!data || data->project_path.is_empty()) {
		return;
	}
	editor_fs_scan(data->project_path, data->files, data->selected_file_idx, data->fs_scroll_idx);
}

static String _resolve_editor_scene_file(const String& p_project_path, const VoltaireProjectFile& p_proj)
{
	String cfg_scene = String::utf8(p_proj.config.main_scene).strip_edges();
	if (cfg_scene.begins_with("res://")) {
		cfg_scene = cfg_scene.substr(6);
	}
	if (!cfg_scene.is_empty() && cfg_scene.ends_with(".vscn")) {
		String candidate = p_project_path.path_join(cfg_scene);
		if (FileAccess::exists(candidate)) {
			return candidate;
		}
	}
	return p_project_path.path_join("main.vscn");
}

static Ref<Texture2D> _load_editor_entity_texture(const String& p_project_path, const String& p_tex_res)
{
	if (p_tex_res.is_empty()) {
		return Ref<Texture2D>();
	}
	String rel = p_tex_res.begins_with("res://") ? p_tex_res.substr(6) : p_tex_res;
	String full = p_project_path.path_join(rel);
	if (!FileAccess::exists(full)) {
		full = ProjectSettings::globalize_path(p_tex_res);
	}
	if (!FileAccess::exists(full)) {
		return Ref<Texture2D>();
	}
	Ref<Image> img;
	img.instantiate();
	if (ImageLoader::load_image(full, img) != OK || img.is_null() || img->is_empty()) {
		return Ref<Texture2D>();
	}
	return ImageTexture::create_from_image(img);
}

void EditorUI::load_scene()
{
	if (!data) {
		return;
	}
	data->entities.clear();

	String scene_path = _resolve_editor_scene_file(data->project_path, data->project_data);
	if (FileAccess::exists(scene_path)) {
		Ref<FileAccess> fa = FileAccess::open(scene_path, FileAccess::READ);
		if (fa.is_valid()) {
			while (!fa->eof_reached()) {
				String line = fa->get_line().strip_edges();
				if (line.is_empty() || line.begins_with("#") || line.begins_with(";")) {
					continue;
				}
				Vector<String> parts = line.split("|");
				if (parts.size() >= 9) {
					SceneEntity ent = make_scene_entity();
					std::get<0>(ent) = parts[0];
					std::get<1>(ent) = parts[1];
					std::get<2>(ent) = Vector2(parts[2].to_float(), parts[3].to_float());
					std::get<3>(ent) =
						Size2(MAX(8.0f, parts[4].to_float()), MAX(8.0f, parts[5].to_float()));
					std::get<4>(ent) =
						Color(parts[6].to_float(), parts[7].to_float(), parts[8].to_float(), 1.0f);
					std::get<6>(ent) = Vector2(130.0f + 25.0f * (data->entities.size() % 3),
						95.0f + 20.0f * (data->entities.size() % 2));
					if (parts.size() >= 10 && !parts[9].strip_edges().is_empty()) {
						std::get<9>(ent) = parts[9].strip_edges();
						std::get<10>(ent) = _load_editor_entity_texture(data->project_path, std::get<9>(ent));
					}
					if (parts.size() >= 11 && !parts[10].strip_edges().is_empty()) {
						std::get<11>(ent) = parts[10].strip_edges();
					}
					data->entities.push_back(ent);
				}
			}
		}
	}

	if (data->entities.is_empty()) {
		SceneEntity root = make_scene_entity();
		std::get<0>(root) = "MainScene";
		std::get<1>(root) = "Node2D";
		std::get<2>(root) = Vector2(0.0f, 0.0f);
		std::get<3>(root) = Size2(48.0f, 48.0f);
		std::get<4>(root) = Color(0.55f, 0.65f, 0.78f, 1.0f);
		data->entities.push_back(root);

		SceneEntity player = make_scene_entity();
		std::get<0>(player) = "Player";
		std::get<1>(player) = "Sprite2D";
		std::get<2>(player) = Vector2(220.0f, 180.0f);
		std::get<3>(player) = Size2(96.0f, 96.0f);
		std::get<4>(player) = Color(0.0f, 0.75f, 0.95f, 1.0f);
		std::get<6>(player) = Vector2(170.0f, 125.0f);
		data->entities.push_back(player);

		SceneEntity platform = make_scene_entity();
		std::get<0>(platform) = "GroundPlatform";
		std::get<1>(platform) = "StaticBody2D";
		std::get<2>(platform) = Vector2(160.0f, 380.0f);
		std::get<3>(platform) = Size2(360.0f, 44.0f);
		std::get<4>(platform) = Color(0.22f, 0.78f, 0.55f, 1.0f);
		std::get<6>(platform) = Vector2(-95.0f, 65.0f);
		data->entities.push_back(platform);
	}

	data->selected_entity_idx = data->entities.size() > 1 ? 1 : 0;
	data->next_entity_serial = (int)data->entities.size();
	data->scene_dirty = false;
	data->zoom_2d_auto = true;
}

void EditorUI::save_scene()
{
	if (!data || data->project_path.is_empty()) {
		return;
	}
	String scene_path = _resolve_editor_scene_file(data->project_path, data->project_data);
	Ref<FileAccess> fa = FileAccess::open(scene_path, FileAccess::WRITE);
	if (fa.is_null()) {
		add_log("ERROR: Could not write scene to " + scene_path);
		return;
	}
	fa->store_line("# Voltaire Scene v1");
	for (uint32_t i = 0; i < data->entities.size(); i++) {
		const SceneEntity& e = data->entities[i];
		String base = vformat("%s|%s|%.1f|%.1f|%.1f|%.1f|%.3f|%.3f|%.3f",
			std::get<0>(e).replace("|", "_"), std::get<1>(e).replace("|", "_"),
			std::get<2>(e).x, std::get<2>(e).y, std::get<3>(e).x, std::get<3>(e).y,
			std::get<4>(e).r, std::get<4>(e).g, std::get<4>(e).b);
		if (!std::get<9>(e).is_empty() || !std::get<11>(e).is_empty()) {
			base += "|" + std::get<9>(e).replace("|", "_") + "|" + std::get<11>(e).replace("|", "_");
		}
		fa->store_line(base);
	}
	fa->close();
	data->scene_dirty = false;
	scan_project_files();
	add_log("Saved scene: res://" + scene_path.get_file() + " (" + itos(data->entities.size()) + " nodes)");
}

void EditorUI::open_text_file(const String& p_path)
{
	if (!data || p_path.is_empty() || !FileAccess::exists(p_path)) {
		return;
	}
	String lower_name = p_path.get_file().to_lower();
	if (lower_name.ends_with(".vltr")) {
		_open_project_settings();
		return;
	}
	if (lower_name.ends_with(".so") || lower_name.ends_with(".dll") ||
		lower_name.ends_with(".dylib") || lower_name.ends_with(".o") ||
		lower_name.ends_with(".a") || lower_name.ends_with(".spv") ||
		lower_name.ends_with(".pck") || lower_name.ends_with(".png") ||
		lower_name.ends_with(".jpg") || lower_name.ends_with(".jpeg") ||
		lower_name.ends_with(".webp") || lower_name.ends_with(".bmp") ||
		lower_name.ends_with(".tga") || lower_name.ends_with(".wav") ||
		lower_name.ends_with(".ogg") || lower_name.ends_with(".mp3") ||
		lower_name.ends_with(".ttf") || lower_name.ends_with(".otf")) {
		add_log("Binary file (not editable as text): res://" + p_path.get_file());
		return;
	}

	Error err = OK;
	Vector<uint8_t> raw = FileAccess::get_file_as_bytes(p_path, &err);
	if (err != OK) {
		add_log("Could not open file: " + p_path.get_file());
		return;
	}
	const uint8_t* ptr = raw.ptr();
	const int n = raw.size();
	for (int i = 0; i < n; i++) {
		if (ptr[i] == 0) {
			add_log("Binary file (not editable as text): res://" + p_path.get_file());
			return;
		}
	}

	const String prev_path = data->open_file_path;
	const Vector<String> prev_lines = data->script_lines;
	const bool prev_dirty = data->script_dirty;
	const int prev_caret = data->caret_line;

	data->script_lines.clear();
	if (n > 0) {
		String text = String::utf8((const char*)ptr, n);
		Vector<String> lines = text.split("\n", true);
		// Drop a trailing empty line after final '\n' to match line-based editor display.
		int count = lines.size();
		if (count > 1 && lines[count - 1].is_empty() && ptr[n - 1] == '\n') {
			count--;
		}
		for (int i = 0; i < count; i++) {
			data->script_lines.push_back(lines[i].trim_suffix("\r").replace("\t", "    "));
		}
	}
	if (data->script_lines.is_empty()) {
		data->script_lines.push_back("");
	}
	const bool same_path = (!prev_path.is_empty() && prev_path == p_path);
	data->open_file_path = p_path;
	data->open_file_name = (!data->project_path.is_empty() && p_path.begins_with(data->project_path + "/"))
		? p_path.trim_prefix(data->project_path + "/")
		: p_path.get_file();
	data->caret_line = same_path ? CLAMP(prev_caret, 0, (int)data->script_lines.size() - 1) : 0;
	data->script_scroll_line = 0;
	data->script_dirty = false;
	editor_script_reset_file(
		p_path, prev_lines, prev_dirty, prev_caret, same_path, data->script_lines);
	std::get<8>(data->ui) = true;
}

void EditorUI::save_open_text_file()
{
	if (!data || data->open_file_path.is_empty()) {
		return;
	}
	Ref<FileAccess> fa = FileAccess::open(data->open_file_path, FileAccess::WRITE);
	if (fa.is_null()) {
		add_log("ERROR: Failed to save " + data->open_file_name);
		return;
	}
	for (int i = 0; i < data->script_lines.size(); i++) {
		fa->store_line(data->script_lines[i]);
	}
	fa->close();
	data->script_dirty = false;
	add_log("Saved file: res://" + data->open_file_name);
}

void EditorUI::initialize(RID p_viewport_rid, Size2i p_size, const String& p_project_path,
	const String& p_project_name, bool p_start_playing)
{
	if (data) {
		return;
	}
	data = memnew(Data);
	data->project_path = p_project_path.simplify_path();
	if (data->project_path.begins_with("res://")) {
		Ref<DirAccess> da = DirAccess::create(DirAccess::ACCESS_FILESYSTEM);
		if (da.is_valid()) {
			data->project_path = da->get_current_dir();
		}
	}
	data->project_name =
		p_project_name.is_empty() ? UIDraw::read_project_name(data->project_path) : p_project_name;
	if (data->project_name.is_empty()) {
		data->project_name = "Voltaire Project";
	}
	if (!data->project_path.is_empty()) {
		ProjectSettings::setup(data->project_path, String(), false, false);
	}
	LuaScripting::set_log_callback(&EditorUI::add_log);
	editor_fs_reset();

	ui_ctx_initialize(data->ui, p_viewport_rid, p_size, Size2i(DEFAULT_WINDOW_WIDTH, DEFAULT_WINDOW_HEIGHT),
		&EditorUI::handle_input_event);

	std::get<2>(data->inspector_name_field) = "Node";

	// Top toolbar buttons: [0]=< Project List, [1]=2D, [2]=3D, [3]=Script,
	// [4]=Scale, [5]=Project, [6]=+ Add Node, [7]=Save, [8]=Build, [9]=Play
	ui_buttons_add(data->top_buttons, "< Project List", &EditorUI::_back_to_project_list);
	ui_buttons_add(data->top_buttons, "2D", &EditorUI::_switch_view_2d, nullptr, false, true);
	ui_buttons_add(data->top_buttons, "3D", &EditorUI::_switch_view_3d);
	ui_buttons_add(data->top_buttons, "Script", &EditorUI::_switch_view_script);
	ui_buttons_add(data->top_buttons, DisplayScale::format_toolbar_label(), &EditorUI::_open_display_scale_modal);
	ui_buttons_add(data->top_buttons, "Project", &EditorUI::_open_project_settings);
	ui_buttons_add(data->top_buttons, "+ Add Node", &EditorUI::_add_node);
	ui_buttons_add(data->top_buttons, "Save", &EditorUI::_save_all);
	ui_buttons_add(data->top_buttons, "Build", &EditorUI::_build_game, &EditorUI::_can_build_game);
	ui_buttons_add(data->top_buttons, "Play", &EditorUI::_toggle_play, nullptr, true);

	// Dock & viewport utility buttons: [0]=+ Node, [1]=+ Script, [2]=Refresh, [3]=Reset View,
	// [4]=Clear Output, [5]=Focus Node, [6]=Cam Mode, [7]=Reload C++
	ui_buttons_add(data->dock_buttons, "+ Node", &EditorUI::_add_node);
	ui_buttons_add(data->dock_buttons, "+ Lua", &EditorUI::_new_script_file);
	ui_buttons_add(data->dock_buttons, "Refresh", &EditorUI::_refresh_files);
	ui_buttons_add(data->dock_buttons, "Reset View", &EditorUI::_reset_camera_view);
	ui_buttons_add(data->dock_buttons, "Clear", &EditorUI::_clear_output);
	ui_buttons_add(data->dock_buttons, "Focus", &EditorUI::_focus_selected_node, &EditorUI::_can_modify_selected_node);
	ui_buttons_add(data->dock_buttons, "Cam: Free", &EditorUI::_toggle_preview_camera_mode);
	ui_buttons_add(data->dock_buttons, "Reload", &EditorUI::_reload_cpp_preview);

	// Inspector buttons: [0..7]=pos/size nudges, [8]=Duplicate, [9]=Delete Node,
	// [10..11]=pos Z nudges, [12]=Focus Node, [13]=Find in C++
	ui_buttons_add(data->inspector_buttons, 
		"-10", &EditorUI::_nudge_pos_x_neg, &EditorUI::_can_modify_selected_node);
	ui_buttons_add(data->inspector_buttons, 
		"+10", &EditorUI::_nudge_pos_x_pos, &EditorUI::_can_modify_selected_node);
	ui_buttons_add(data->inspector_buttons, 
		"-10", &EditorUI::_nudge_pos_y_neg, &EditorUI::_can_modify_selected_node);
	ui_buttons_add(data->inspector_buttons, 
		"+10", &EditorUI::_nudge_pos_y_pos, &EditorUI::_can_modify_selected_node);
	ui_buttons_add(data->inspector_buttons, 
		"-10", &EditorUI::_nudge_size_w_neg, &EditorUI::_can_modify_selected_node);
	ui_buttons_add(data->inspector_buttons, 
		"+10", &EditorUI::_nudge_size_w_pos, &EditorUI::_can_modify_selected_node);
	ui_buttons_add(data->inspector_buttons, 
		"-10", &EditorUI::_nudge_size_h_neg, &EditorUI::_can_modify_selected_node);
	ui_buttons_add(data->inspector_buttons, 
		"+10", &EditorUI::_nudge_size_h_pos, &EditorUI::_can_modify_selected_node);
	ui_buttons_add(data->inspector_buttons, 
		"Duplicate", &EditorUI::_duplicate_selected_node, &EditorUI::_can_delete_selected_node);
	ui_buttons_add(data->inspector_buttons, 
		"Delete Node", &EditorUI::_delete_selected_node, &EditorUI::_can_delete_selected_node);
	ui_buttons_add(data->inspector_buttons,
		"-0.5", &EditorUI::_nudge_pos_z_neg, &EditorUI::_can_modify_selected_node);
	ui_buttons_add(data->inspector_buttons,
		"+0.5", &EditorUI::_nudge_pos_z_pos, &EditorUI::_can_modify_selected_node);
	ui_buttons_add(data->inspector_buttons,
		"Focus Node", &EditorUI::_focus_selected_node, &EditorUI::_can_modify_selected_node);
	ui_buttons_add(data->inspector_buttons,
		"Find in C++", &EditorUI::_find_selected_in_cpp, &EditorUI::_can_modify_selected_node);
		// Project Settings modal buttons:
	// [0..1]=Width -/+, [2..3]=Height -/+, [4..5]=Physics Ticks -/+,
	// [6]=VSync, [7]=Resizable, [8]=Borderless, [9]=Use 3D, [10]=Cancel, [11]=Save & Close
	ui_buttons_add(data->ps_buttons, "-80", &EditorUI::_ps_width_dec);
	ui_buttons_add(data->ps_buttons, "+80", &EditorUI::_ps_width_inc);
	ui_buttons_add(data->ps_buttons, "-45", &EditorUI::_ps_height_dec);
	ui_buttons_add(data->ps_buttons, "+45", &EditorUI::_ps_height_inc);
	ui_buttons_add(data->ps_buttons, "-10", &EditorUI::_ps_ticks_dec);
	ui_buttons_add(data->ps_buttons, "+10", &EditorUI::_ps_ticks_inc);
	ui_buttons_add(data->ps_buttons, "VSync: ON", &EditorUI::_ps_toggle_vsync);
	ui_buttons_add(data->ps_buttons, "Resizable: ON", &EditorUI::_ps_toggle_resizable);
	ui_buttons_add(data->ps_buttons, "Borderless: OFF", &EditorUI::_ps_toggle_borderless);
	ui_buttons_add(data->ps_buttons, "3D Mode: OFF", &EditorUI::_ps_toggle_use_3d);
	ui_buttons_add(data->ps_buttons, "Cancel", &EditorUI::_close_project_settings);
	ui_buttons_add(data->ps_buttons, "Save & Close", &EditorUI::_save_project_settings, nullptr, true);

	std::get<2>(data->ps_name_field) = "Project Name";
	std::get<2>(data->ps_main_scene_field) = "res://main.vscn";

	vltr_project_init(&data->project_data, data->project_name.utf8().get_data(), "res://main.vscn");
	String proj_path = data->project_path.path_join("project.vltr");
	Ref<FileAccess> fa = FileAccess::open(proj_path, FileAccess::READ);
	if (fa.is_valid() && fa->get_length() >= (int64_t)sizeof(VoltaireProjectFile)) {
		VoltaireProjectFile loaded;
		fa->get_buffer((uint8_t*)&loaded, sizeof(VoltaireProjectFile));
		if (vltr_project_valid(&loaded)) {
			data->project_data = loaded;
			if (loaded.config.project_name[0] != '\0') {
				data->project_name = String::utf8(loaded.config.project_name);
			}
			if ((loaded.header.flags & PROJECT_FLAG_USE_3D) != 0) {
				data->view_mode = VIEW_3D;
			}
		}
	}

	// Inspector color swatches
	data->swatches.push_back({{Color(0.0f, 0.75f, 0.95f, 1.0f), Rect2()}, false});
	data->swatches.push_back({{Color(0.95f, 0.40f, 0.42f, 1.0f), Rect2()}, false});
	data->swatches.push_back({{Color(0.95f, 0.75f, 0.22f, 1.0f), Rect2()}, false});
	data->swatches.push_back({{Color(0.22f, 0.80f, 0.55f, 1.0f), Rect2()}, false});
	data->swatches.push_back({{Color(0.68f, 0.48f, 0.96f, 1.0f), Rect2()}, false});

	// Runtime preview toolbar buttons: [0]=Reset Sim, [1]=Open in Editor, [2]=Stop
	ui_buttons_add(data->runtime_buttons, "Reset Sim", &EditorUI::_reset_simulation);
	ui_buttons_add(data->runtime_buttons, "Open in Editor", &EditorUI::_stop_and_edit);
	ui_buttons_add(data->runtime_buttons, "Stop", &EditorUI::_toggle_play, nullptr, true);

	bool generated_build_helper = _ensure_project_build_script(data->project_path, data->project_name);
	bool generated_starter_cpp = false;
	if (!FileAccess::exists(_resolve_editor_scene_file(data->project_path, data->project_data))) {
		generated_starter_cpp = _ensure_project_starter_game_source(data->project_path, data->project_name);
	}
	load_scene();
	scan_project_files();

	// Preload the project's primary script or C++ module source so the Script tab shows real code immediately
	for (uint32_t i = 0; i < data->files.size(); i++) {
		if (!data->files[i].second.first) {
			String fn = data->files[i].first.first.to_lower();
			if (fn.ends_with(".lua") || fn.ends_with(".vscript") || _is_native_module_source_name(fn) || fn.ends_with(".gd")) {
				open_text_file(data->files[i].first.second);
				break;
			}
		}
	}

	add_log(vformat("Opened project '%s' (%s)", data->project_name, data->project_path));
	if (generated_build_helper) {
		add_log(String("Generated helper script: res://") + _primary_build_script_name());
	}
	if (generated_starter_cpp) {
		add_log(vformat("Generated starter module: res://game.cpp (compile with %s)",
			_primary_build_script_name()));
	}

	if (DisplayServer::is_initialized()) {
		DisplayServer::window_set_title(
			data->project_name + (p_start_playing ? " (Running - ESC/F8 to Stop) - Voltaire" : " - Voltaire Editor"),
			DisplayServerEnums::MAIN_WINDOW_ID);
	}

	_initialized = true;
	if (p_start_playing) {
		data->launched_directly_to_play = true;
		start_play();
	} else {
		bool loaded_preview = refresh_cpp_preview(true);
		if (_host_supports_cpp_builds() && _is_project_cpp_build_stale(data->project_path)) {
			if (!loaded_preview) {
				add_log("Compiling C++ game module for live editor viewport preview...");
			} else {
				add_log(vformat("C++ source is newer than %s -- rebuilding preview...",
					_primary_game_module_relpath()));
			}
			_build_game();
		}
	}
	std::get<8>(data->ui) = false;
	if (!data->live_scenetree_active) {
		process_and_draw();
	}
}

void EditorUI::teardown_cpp_preview()
{
	if (!data) {
		return;
	}
	if (!data->cpp_preview_active && data->cpp_nodes.is_empty()) {
		SceneTree::set_editor_preview(false);
		return;
	}
	data->cpp_nodes.clear();
	data->editor_cam_3d = nullptr;
	data->game_cam_3d = nullptr;
	data->editor_fallback_light = nullptr;
	data->editor_fallback_env = nullptr;
	data->dragging_cpp_node_2d = false;
	data->cpp_preview_active = false;
	data->preview_vp_size = Size2i();

	if (std::get<0>(data->ui).is_valid()) {
		Renderer::viewport_set_parent_viewport(std::get<0>(data->ui), RID());
	}
	// Destroy runtime children BEFORE unloading libgame.so so C++ Node subclass destructors stay mapped!
	SceneTree::clear_runtime_children();
	GameModule::unload();
	SceneTree::clear_quit_request();
	SceneTree::set_editor_preview(false);

	if (Window* root = SceneTree::get_root()) {
		Renderer::viewport_set_disable_2d(root->get_viewport_rid(), false);
		Renderer::viewport_attach_to_screen(
			root->get_viewport_rid(), Rect2(), DisplayServerEnums::INVALID_WINDOW_ID);
		Renderer::viewport_set_active(root->get_viewport_rid(), false);
	}
}

static bool _node_has_visible_cpp_children(Node* p_node)
{
	if (!p_node) {
		return false;
	}
	for (int i = 0; i < p_node->get_child_count(false); i++) {
		Node* ch = p_node->get_child(i, false);
		if (!ch || _is_editor_preview_helper_node(ch)) {
			continue;
		}
		String nm = String(ch->get_name());
		if (!nm.begins_with("@")) {
			return true;
		}
		if (_node_has_visible_cpp_children(ch)) {
			return true;
		}
	}
	return false;
}

static void _collect_cpp_tree_entries(Node* p_node, Node* p_root, int p_depth,
	const HashSet<String>& p_expanded, LocalVector<EditorUI::CppNodeEntry>& r_out)
{
	if (!p_node || _is_editor_preview_helper_node(p_node)) {
		return;
	}
	String raw_name = String(p_node->get_name());
	const bool is_auto_unnamed = raw_name.begins_with("@");
	if (is_auto_unnamed && p_depth > 0) {
		// Fold auto-unnamed sub-parts (e.g. @CollisionShape3D@4) into their named parent
		for (int i = 0; i < p_node->get_child_count(false); i++) {
			_collect_cpp_tree_entries(p_node->get_child(i, false), p_root, p_depth, p_expanded, r_out);
		}
		return;
	}

	String type_lbl;
	Color badge_col;
	_describe_cpp_node(p_node, type_lbl, badge_col);
	String disp_name = is_auto_unnamed ? type_lbl : raw_name;
	const bool has_kids = _node_has_visible_cpp_children(p_node);
	String rel_path = _cpp_node_rel_path(p_node, p_root);

	r_out.push_back(EditorUI::CppNodeEntry(
		p_node, disp_name, type_lbl, p_depth, badge_col, Rect2(), Rect2(), false, has_kids));

	if (has_kids && p_expanded.has(rel_path)) {
		for (int i = 0; i < p_node->get_child_count(false); i++) {
			_collect_cpp_tree_entries(
				p_node->get_child(i, false), p_root, p_depth + 1, p_expanded, r_out);
		}
	}
}

void EditorUI::rebuild_cpp_node_list()
{
	if (!data) {
		return;
	}
	data->cpp_nodes.clear();
	Window* root = SceneTree::get_root();
	if (!root || !data->cpp_preview_active) {
		return;
	}
	for (int i = 0; i < root->get_child_count(false); i++) {
		_collect_cpp_tree_entries(
			root->get_child(i, false), root, 0, data->expanded_cpp_paths, data->cpp_nodes);
	}
	int matched_idx = -1;
	if (!data->selected_cpp_path.is_empty()) {
		for (uint32_t i = 0; i < data->cpp_nodes.size(); i++) {
			if (_cpp_node_rel_path(std::get<0>(data->cpp_nodes[i]), root) == data->selected_cpp_path) {
				matched_idx = (int)i;
				break;
			}
		}
	}
	if (matched_idx >= 0) {
		data->selected_cpp_idx = matched_idx;
	} else if (!data->cpp_nodes.is_empty()) {
		data->selected_cpp_idx = CLAMP(data->selected_cpp_idx, 0, (int)data->cpp_nodes.size() - 1);
		data->selected_cpp_path =
			_cpp_node_rel_path(std::get<0>(data->cpp_nodes[data->selected_cpp_idx]), root);
	} else {
		data->selected_cpp_idx = 0;
	}
}

static void _scan_cpp_scene_capabilities(Node* p_node, Node* p_root,
	bool& r_has_3d, bool& r_has_2d, bool& r_has_light3d, bool& r_has_env3d,
	Camera3D*& r_game_cam, HashSet<String>& r_default_expanded, bool p_seed_expanded)
{
	if (!p_node || _is_editor_preview_helper_node(p_node)) {
		return;
	}
	if (CanvasItem* ci = dynamic_cast<CanvasItem*>(p_node)) {
		ci->queue_redraw();
		if (p_node != p_root) {
			r_has_2d = true;
		}
	}
	if (Camera3D* cam = dynamic_cast<Camera3D*>(p_node)) {
		r_has_3d = true;
		if (!r_game_cam || cam->is_current()) {
			r_game_cam = cam;
		}
	}
	if (dynamic_cast<Light3D*>(p_node)) {
		r_has_3d = true;
		r_has_light3d = true;
	}
	if (dynamic_cast<WorldEnvironment*>(p_node)) {
		r_has_3d = true;
		r_has_env3d = true;
	}
	if (MeshInstance3D* mi = dynamic_cast<MeshInstance3D*>(p_node)) {
		if (mi->get_mesh().is_valid()) {
			r_has_3d = true;
		}
	}
	if (p_seed_expanded && p_node != p_root) {
		// Expand container nodes by default; keep composite PhysicsBody2D/3D collapsed for a clean hierarchy
		if (!dynamic_cast<PhysicsBody3D*>(p_node) && !dynamic_cast<PhysicsBody2D*>(p_node)) {
			String rel = _cpp_node_rel_path(p_node, p_root);
			if (!rel.is_empty()) {
				r_default_expanded.insert(rel);
			}
		}
	}
	for (int i = 0; i < p_node->get_child_count(false); i++) {
		_scan_cpp_scene_capabilities(p_node->get_child(i, false), p_root, r_has_3d, r_has_2d,
			r_has_light3d, r_has_env3d, r_game_cam, r_default_expanded, p_seed_expanded);
	}
}

void EditorUI::sync_preview_camera_and_viewport(const Rect2& p_vp_rect)
{
	if (!data || !data->cpp_preview_active) {
		return;
	}
	Window* root = SceneTree::get_root();
	if (!root) {
		return;
	}

	Size2i target_sz;
	bool disable_2d = false;
	const float ui_sc = DisplayScale::get_ui_scale();
	if (data->view_mode == VIEW_3D) {
		target_sz = Size2i(
			MAX(64, (int)Math::round((p_vp_rect.size.x - 2.0f) * ui_sc)),
			MAX(64, (int)Math::round((p_vp_rect.size.y - 2.0f) * ui_sc)));
		disable_2d = !data->use_game_cam_3d;
	} else {
		target_sz = Size2i(
			MAX(320, (int)data->project_data.config.window_width),
			MAX(240, (int)data->project_data.config.window_height));
		disable_2d = false;
	}

	if (target_sz != data->preview_vp_size) {
		data->preview_vp_size = target_sz;
		root->activate_offscreen_preview(target_sz, std::get<0>(data->ui));
	}
	root->set_scaling_3d_scale(DisplayScale::get_game_3d_scale());
	Renderer::viewport_set_disable_2d(root->get_viewport_rid(), disable_2d);
	Renderer::viewport_set_update_mode(root->get_viewport_rid(), RSE::VIEWPORT_UPDATE_ONCE);

	if (data->editor_cam_3d && data->editor_cam_3d->is_inside_tree()) {
		const bool want_game_cam = (data->view_mode == VIEW_2D) || data->use_game_cam_3d;
		if (want_game_cam && data->game_cam_3d && data->game_cam_3d->is_inside_tree()) {
			if (!data->game_cam_3d->is_current()) {
				data->game_cam_3d->make_current();
			}
		} else {
			if (data->view_mode == VIEW_3D) {
				data->use_game_cam_3d = false;
			}
			const float dist = CLAMP(data->orbit_distance, 0.8f, 300.0f);
			const float cp = Math::cos(data->orbit_pitch);
			Vector3 offset(
				Math::sin(data->orbit_yaw) * cp * dist,
				Math::sin(data->orbit_pitch) * dist,
				Math::cos(data->orbit_yaw) * cp * dist);
			Vector3 cam_pos = data->orbit_target_3d + offset;
			data->editor_cam_3d->look_at_from_position(cam_pos, data->orbit_target_3d);
			if (!data->editor_cam_3d->is_current()) {
				data->editor_cam_3d->make_current();
			}
		}
	}
}

bool EditorUI::refresh_cpp_preview(bool p_reset_camera)
{
	if (!data || data->playing || data->project_path.is_empty()) {
		return false;
	}
	Window* root = SceneTree::get_root();
	if (!root) {
		return false;
	}

	const bool first_seed = data->expanded_cpp_paths.is_empty();
	teardown_cpp_preview();

	const bool has_native = GameModule::try_autoload_for_project(data->project_path);
	const bool has_lua = LuaScripting::project_has_entry_script(data->project_path);
	if (!has_native && !has_lua) {
		return false;
	}

	const float* cc = data->project_data.config.clear_color;
	Renderer::set_default_clear_color(Color(cc[0], cc[1], cc[2], cc[3]));

	SceneTree::set_editor_preview(true);
	Size2i init_sz(
		MAX(320, (int)data->project_data.config.window_width),
		MAX(240, (int)data->project_data.config.window_height));
	data->preview_vp_size = init_sz;
	root->activate_offscreen_preview(init_sz, std::get<0>(data->ui));

	if (has_native) {
		GameModule::initialize_root(root);
	}
	if (has_lua) {
		LuaScripting::start_project(data->project_path, root, true);
	}
	SceneTree::clear_quit_request();

	if (DisplayServer::is_initialized()) {
		DisplayServer::window_set_title(
			data->project_name + " - Voltaire Editor", DisplayServerEnums::MAIN_WINDOW_ID);
	}

	data->cpp_preview_active = true;
	data->cpp_has_3d_content = false;
	data->cpp_has_2d_content = false;
	data->game_cam_3d = nullptr;
	bool has_light3d = false;
	bool has_env3d = false;
	for (int i = 0; i < root->get_child_count(false); i++) {
		_scan_cpp_scene_capabilities(root->get_child(i, false), root, data->cpp_has_3d_content,
			data->cpp_has_2d_content, has_light3d, has_env3d, data->game_cam_3d,
			data->expanded_cpp_paths, first_seed);
	}

	if (!has_env3d) {
		Ref<Environment> fenv;
		fenv.instantiate();
		fenv->set_background(Environment::BG_COLOR);
		fenv->set_bg_color(Color(cc[0], cc[1], cc[2], 1.0f));
		fenv->set_ambient_source(Environment::AMBIENT_SOURCE_COLOR);
		fenv->set_ambient_light_color(Color(0.62f, 0.70f, 0.84f, 1.0f));
		fenv->set_ambient_light_energy(0.75f);
		data->editor_fallback_env = memnew(WorldEnvironment);
		data->editor_fallback_env->set_name(k_editor_preview_env_name);
		data->editor_fallback_env->set_environment(fenv);
		root->add_child(data->editor_fallback_env);
	}
	if (!has_light3d) {
		data->editor_fallback_light = memnew(Light3D(RSE::LIGHT_DIRECTIONAL));
		data->editor_fallback_light->set_name(k_editor_preview_light_name);
		data->editor_fallback_light->set_color(Color(1.0f, 0.97f, 0.92f, 1.0f));
		data->editor_fallback_light->set_param(Light3D::PARAM_ENERGY, 1.25f);
		data->editor_fallback_light->look_at_from_position(
			Vector3(10.0f, 18.0f, 12.0f), Vector3(0.0f, 0.0f, 0.0f));
		root->add_child(data->editor_fallback_light);
	}

	data->editor_cam_3d = memnew(Camera3D);
	data->editor_cam_3d->set_name(k_editor_preview_cam_name);
	float fov = 66.0f;
	float znear = 0.1f;
	float zfar = 450.0f;
	if (data->game_cam_3d) {
		fov = CLAMP((float)data->game_cam_3d->get_fov(), 30.0f, 110.0f);
		znear = MAX(0.05f, (float)data->game_cam_3d->get_near());
		zfar = MAX(200.0f, (float)data->game_cam_3d->get_far());
	}
	data->editor_cam_3d->set_perspective(fov, znear, zfar);
	root->add_child(data->editor_cam_3d);

	if (p_reset_camera) {
		if (data->cpp_has_3d_content && (data->project_data.header.flags & PROJECT_FLAG_USE_3D) != 0) {
			data->view_mode = VIEW_3D;
		} else if (data->cpp_has_3d_content && !data->cpp_has_2d_content) {
			data->view_mode = VIEW_3D;
		}
		if (data->game_cam_3d) {
			Transform3D gxf = data->game_cam_3d->get_global_transform();
			Vector3 gpos = gxf.origin;
			Vector3 gback = gxf.basis.get_column(2).normalized();
			float dist = 11.5f;
			data->orbit_target_3d = gpos - gback * dist;
			data->orbit_distance = dist;
			data->orbit_pitch = CLAMP(std::asin(CLAMP(gback.y, -0.98f, 0.98f)), -1.35f, 1.35f);
			data->orbit_yaw = std::atan2(gback.x, gback.z);
		} else {
			data->orbit_target_3d = Vector3(0.0f, 2.0f, 0.0f);
			data->orbit_distance = 16.0f;
			data->orbit_yaw = 0.62f;
			data->orbit_pitch = 0.38f;
		}
		data->default_orbit_target_3d = data->orbit_target_3d;
		data->default_orbit_distance = data->orbit_distance;
		data->default_orbit_yaw = data->orbit_yaw;
		data->default_orbit_pitch = data->orbit_pitch;
	}

	rebuild_cpp_node_list();
	if (p_reset_camera && data->cpp_nodes.size() > 1) {
		// Default-select the first meaningful child node rather than the outer world container
		data->selected_cpp_idx = 1;
		data->selected_cpp_path =
			_cpp_node_rel_path(std::get<0>(data->cpp_nodes[1]), root);
	}
	data->preview_settle_frames = 3;
	std::get<8>(data->ui) = true;
	return true;
}

static void _draw_fallback_editor_entity_node(CanvasItem* p_item)
{
	if (!p_item) {
		return;
	}
	Size2 sz = p_item->get_custom_draw_size();
	if (sz.x > 0.0f && sz.y > 0.0f) {
		p_item->draw_rect(Rect2(-sz * 0.5f, sz), Color(1.0f, 1.0f, 1.0f, 1.0f));
	}
}

void EditorUI::start_play()
{
	if (!data) {
		return;
	}
	if (data->playing) {
		stop_play();
		return;
	}
	if (data->build_pid != 0) {
		data->play_after_build = true;
		add_log("Build in progress -- will launch Play automatically once build finishes.");
		return;
	}

	if (!data->project_path.is_empty()) {
		ProjectSettings::setup(data->project_path, String(), false, false);
	}
	LuaScripting::set_log_callback(&EditorUI::add_log);
	if (!data->open_file_path.is_empty() && data->script_dirty) {
		save_open_text_file();
	}
	if (data->scene_dirty) {
		save_scene();
	}
	if (!data->launched_directly_to_play && _is_project_cpp_build_stale(data->project_path)) {
		data->play_after_build = true;
		_build_game();
		if (data->build_pid != 0) {
			add_log("Rebuilding updated C++ source before launching Play...");
			return;
		}
		data->play_after_build = false;
	}

	teardown_cpp_preview();
	SceneTree::set_editor_preview(false);

	const float* cc = data->project_data.config.clear_color;
	Renderer::set_default_clear_color(Color(cc[0], cc[1], cc[2], cc[3]));

	Window* root = SceneTree::get_root();
	if (root) {
		if (std::get<0>(data->ui).is_valid()) {
			Renderer::viewport_attach_to_screen(
				std::get<0>(data->ui), Rect2(), DisplayServerEnums::INVALID_WINDOW_ID);
			Renderer::viewport_set_active(std::get<0>(data->ui), false);
		}

		Size2i run_size = std::get<3>(data->ui);
		if (DisplayServer::is_initialized()) {
			Size2i ds_sz = DisplayServer::window_get_size(DisplayServerEnums::MAIN_WINDOW_ID);
			if (ds_sz.x > 0 && ds_sz.y > 0) {
				run_size = ds_sz;
			}
		}

		SceneTree::clear_quit_request();
		SceneTree::clear_runtime_children();
		root->activate_standalone_viewport(run_size);

		bool loaded_native = GameModule::try_autoload_for_project(data->project_path);
		bool has_lua = LuaScripting::project_has_entry_script(data->project_path);
		if (loaded_native) {
			GameModule::initialize_root(root);
			if (has_lua && LuaScripting::start_project(data->project_path, root, false)) {
				add_log("Running C++ GameModule + Lua prototype (F6 Hot-Reload, ESC/F8 Stop).");
			} else {
				add_log("Running native C++ GameModule (ESC or F8 to stop).");
			}
		} else if (has_lua) {
			if ((data->project_data.header.flags & PROJECT_FLAG_USE_3D) == 0 &&
				data->project_data.config.window_width > 0 &&
				data->project_data.config.window_height > 0) {
				root->set_content_scale_size(Size2i((int)data->project_data.config.window_width,
					(int)data->project_data.config.window_height));
				root->set_content_scale_mode(Window::CONTENT_SCALE_MODE_CANVAS_ITEMS);
				root->set_content_scale_aspect(Window::CONTENT_SCALE_ASPECT_KEEP);
			}
			String scene_file = _resolve_editor_scene_file(data->project_path, data->project_data);
			if (FileAccess::exists(scene_file)) {
				SceneTree::load_vscn_scene(scene_file, root);
			}
			LuaScripting::start_project(data->project_path, root, false);
			add_log("Running Lua prototype (F6 Hot-Reload, ESC/F8 Stop).");
		} else {
			if (_project_has_cpp_sources(data->project_path)) {
				add_log(vformat("Note: C++ source found without %s. Run %s to compile native module.",
					_primary_game_module_relpath(), _primary_build_script_name()));
			}
			if ((data->project_data.header.flags & PROJECT_FLAG_USE_3D) == 0 &&
				data->project_data.config.window_width > 0 &&
				data->project_data.config.window_height > 0) {
				root->set_content_scale_size(Size2i((int)data->project_data.config.window_width,
					(int)data->project_data.config.window_height));
				root->set_content_scale_mode(Window::CONTENT_SCALE_MODE_CANVAS_ITEMS);
				root->set_content_scale_aspect(Window::CONTENT_SCALE_ASPECT_KEEP);
			}
			String scene_file = _resolve_editor_scene_file(data->project_path, data->project_data);
			int spawned = SceneTree::load_vscn_scene(scene_file, root);
			if (spawned <= 0) {
				// Instantiate unsaved default editor entities into live SceneTree nodes
				Node2D* container = memnew(Node2D);
				container->set_name("MainScene");
				root->add_child(container);
				for (uint32_t i = 1; i < data->entities.size(); i++) {
					const SceneEntity& e = data->entities[i];
					Point2 center = std::get<2>(e) + std::get<3>(e) * 0.5f;
					String tname = std::get<1>(e);
					if (tname == "StaticBody2D" || tname == "RigidBody2D") {
						PhysicsBody2D* b = memnew(PhysicsBody2D(
							tname == "RigidBody2D" ? PhysicsBody2D::MODE_RIGID : PhysicsBody2D::MODE_STATIC));
						b->set_name(std::get<0>(e));
						b->set_position(center);
						CollisionShape2D* cs = memnew(CollisionShape2D);
						Ref<Shape2D> sh = memnew(Shape2D(Shape2D::SHAPE_RECTANGLE));
						sh->set_size(std::get<3>(e));
						cs->set_shape(sh);
						b->add_child(cs);
						b->set_custom_draw_size(std::get<3>(e));
						b->set_self_modulate(std::get<4>(e));
						b->draw_callback = &_draw_fallback_editor_entity_node;
						container->add_child(b);
						b->queue_redraw();
					} else {
						Node2D* n = memnew(Node2D);
						n->set_name(std::get<0>(e));
						n->set_position(center);
						n->set_custom_draw_size(std::get<3>(e));
						n->set_self_modulate(std::get<4>(e));
						n->draw_callback = &_draw_fallback_editor_entity_node;
						n->set_script_source(vformat("velocity %.1f %.1f\nbounce_bounds 32 32 %d %d\n",
							std::get<6>(e).x, std::get<6>(e).y,
							MAX(128, run_size.x - 32), MAX(128, run_size.y - 32)));
						container->add_child(n);
						n->queue_redraw();
					}
				}
			}
			add_log("Running live SceneTree scene (ESC or F8 to stop).");
		}

		data->playing = true;
		data->live_scenetree_active = true;
		data->play_time = 0.0;
		if (DisplayServer::is_initialized()) {
			DisplayServer::window_set_title(
				data->project_name + " (Running - ESC/F8 to Stop) - Voltaire",
				DisplayServerEnums::MAIN_WINDOW_ID);
		}
		return;
	}
}

void EditorUI::stop_play()
{
	if (!data) {
		return;
	}
	if (data->live_scenetree_active) {
		SceneTree::clear_runtime_children();
		GameModule::unload();
		SceneTree::clear_quit_request();
		if (Window* root = SceneTree::get_root()) {
			Renderer::viewport_attach_to_screen(
				root->get_viewport_rid(), Rect2(), DisplayServerEnums::INVALID_WINDOW_ID);
			Renderer::viewport_set_active(root->get_viewport_rid(), false);
		}
		data->live_scenetree_active = false;
	}
	data->playing = false;

	if (data->launched_directly_to_play) {
		data->pending_return_to_pm = true;
		return;
	}

	if (std::get<0>(data->ui).is_valid()) {
		ui_ctx_sync_window_size(data->ui);
		Renderer::viewport_set_size(std::get<0>(data->ui), std::get<3>(data->ui).x, std::get<3>(data->ui).y);
		Renderer::viewport_set_active(std::get<0>(data->ui), true);
		Renderer::viewport_attach_to_screen(std::get<0>(data->ui),
			Rect2(0, 0, std::get<3>(data->ui).x, std::get<3>(data->ui).y),
			DisplayServerEnums::MAIN_WINDOW_ID);
	}
	if (DisplayServer::is_initialized()) {
		DisplayServer::window_set_title(
			data->project_name + " - Voltaire Editor", DisplayServerEnums::MAIN_WINDOW_ID);
	}
	refresh_cpp_preview(false);
	add_log("Stopped live game session.");
	std::get<8>(data->ui) = true;
	process_and_draw();
}

static void _detach_game_cam_3d_if_needed()
{
	if (EditorUI::data && EditorUI::data->use_game_cam_3d && EditorUI::data->game_cam_3d) {
		Transform3D gxf = EditorUI::data->game_cam_3d->get_global_transform();
		Vector3 gback = gxf.basis.get_column(2).normalized();
		EditorUI::data->orbit_distance = 11.5f;
		EditorUI::data->orbit_target_3d = gxf.origin - gback * EditorUI::data->orbit_distance;
		EditorUI::data->orbit_pitch = CLAMP(std::asin(CLAMP(gback.y, -0.98f, 0.98f)), -1.35f, 1.35f);
		EditorUI::data->orbit_yaw = std::atan2(gback.x, gback.z);
		EditorUI::data->use_game_cam_3d = false;
	}
}

static void _pick_cpp_node_3d_at(Point2 p_screen_pt)
{
	EditorUI::Data* d = EditorUI::data;
	if (!d || !d->cpp_preview_active) {
		return;
	}
	Camera3D* active_cam = (d->use_game_cam_3d && d->game_cam_3d) ? d->game_cam_3d : d->editor_cam_3d;
	Window* root = SceneTree::get_root();
	if (!active_cam || !root || d->preview_vp_size.x <= 0 || d->preview_vp_size.y <= 0) {
		return;
	}
	Rect2 inner_vp(
		d->center_viewport_rect.position + Vector2(1.0f, 1.0f),
		d->center_viewport_rect.size - Vector2(2.0f, 2.0f));
	Point2 rel = p_screen_pt - inner_vp.position;
	Point2 cam_pt(
		rel.x * ((float)d->preview_vp_size.x / MAX(1.0f, inner_vp.size.x)),
		rel.y * ((float)d->preview_vp_size.y / MAX(1.0f, inner_vp.size.y)));
	Vector3 ray_org = active_cam->project_ray_origin(cam_pt);
	Vector3 ray_dir = active_cam->project_ray_normal(cam_pt);
	int best_idx = -1;
	float best_dist = 1e18f;
	float best_vol = 1e18f;
	for (uint32_t i = 0; i < d->cpp_nodes.size(); i++) {
		Node* cn = std::get<0>(d->cpp_nodes[i]);
		if (!dynamic_cast<Node3D*>(cn)) {
			continue;
		}
		if (std::get<3>(d->cpp_nodes[i]) == 0 && cn->get_child_count(false) > 3 &&
			!dynamic_cast<MeshInstance3D*>(cn) && !dynamic_cast<PhysicsBody3D*>(cn)) {
			continue;
		}
		AABB box;
		if (!_compute_node3d_world_aabb(cn, box)) {
			continue;
		}
		AABB pick_box = box.grow(0.12f);
		bool inside = false;
		Vector3 hit_pt;
		if (pick_box.find_intersects_ray(ray_org, ray_dir, inside, &hit_pt)) {
			float dist = inside ? 0.0f : ray_org.distance_to(hit_pt);
			float vol = MAX(0.01f, box.get_volume());
			if (dist + 0.05f < best_dist || (Math::abs(dist - best_dist) <= 0.25f && vol < best_vol)) {
				best_dist = dist;
				best_vol = vol;
				best_idx = (int)i;
			}
		}
	}
	if (best_idx >= 0) {
		d->selected_cpp_idx = best_idx;
		d->selected_cpp_path = _cpp_node_rel_path(std::get<0>(d->cpp_nodes[best_idx]), root);
	}
}

void EditorUI::handle_input_event(const InputEvent& p_raw_event)
{
	if (!data || p_raw_event.is_null()) {
		return;
	}
	if (data->playing && data->live_scenetree_active) {
		ui_ctx_forward_input(data->ui, p_raw_event, &EditorUI::handle_input_event);
	}

	const InputEvent p_event = ui_ctx_scale_event(p_raw_event);
	const Point2 prev_mouse = std::get<4>(data->ui);
	Vector2 motion_delta;
	if (p_event.type == InputEventType::MOUSE_MOTION) {
		std::get<4>(data->ui) = p_event.mouse_motion.position;
		motion_delta = (p_event.mouse_motion.relative.length_squared() > 0.0f)
			? p_event.mouse_motion.relative
			: (p_event.mouse_motion.position - prev_mouse);
	} else if (p_event.type == InputEventType::MOUSE_BUTTON) {
		std::get<4>(data->ui) = p_event.mouse_button.position;
	}

	if (!data->playing && DisplayScale::is_modal_open()) {
		bool scales_changed = false;
		if (DisplayScale::handle_modal_input(
				p_event, std::get<4>(data->ui), ui_ctx_logical_size(data->ui), scales_changed)) {
			if (scales_changed) {
				ui_ctx_sync_window_size(data->ui);
				data->preview_settle_frames = 2;
			}
			std::get<8>(data->ui) = true;
			return;
		}
	}

	if (p_event.type == InputEventType::MOUSE_MOTION) {
		Vector2 delta = motion_delta;

		if (data->playing) {
			if (ui_buttons_update_hover(data->runtime_buttons, std::get<4>(data->ui))) {
				std::get<8>(data->ui) = true;
			}
			return;
		}

		if (data->show_project_settings) {
			if (std::get<6>(data->ps_name_field)) {
				if (ui_tf_handle_mouse_motion(data->ps_name_field, p_event, std::get<5>(data->ui), 13)) {
					std::get<8>(data->ui) = true;
				}
				return;
			}
			if (std::get<6>(data->ps_main_scene_field)) {
				if (ui_tf_handle_mouse_motion(data->ps_main_scene_field, p_event, std::get<5>(data->ui), 13)) {
					std::get<8>(data->ui) = true;
				}
				return;
			}
			if (ui_buttons_update_hover(data->ps_buttons, std::get<4>(data->ui))) {
				std::get<8>(data->ui) = true;
			}
			return;
		}

		if (std::get<6>(data->inspector_name_field)) {
			if (ui_tf_handle_mouse_motion(data->inspector_name_field, p_event, std::get<5>(data->ui), 13)) {
				std::get<8>(data->ui) = true;
			}
			return;
		}

		if (editor_script_is_dragging()) {
			if (editor_script_handle_mouse_motion(p_event, std::get<5>(data->ui),
					data->center_viewport_rect, DisplayScale::script_gutter_width(),
					DisplayScale::script_line_height(), data->script_lines,
					data->script_scroll_line, data->caret_line)) {
				std::get<8>(data->ui) = true;
			}
			return;
		}

		if (data->dragging_cpp_node_2d && data->cpp_preview_active && _can_modify_selected_node()) {
			const float z = MAX(0.15f, data->zoom_2d);
			Vector2 vp_origin =
				data->center_viewport_rect.position + Vector2(20.0f, 36.0f) + data->pan_2d;
			Node* sel_n = std::get<0>(data->cpp_nodes[data->selected_cpp_idx]);
			if (Node2D* n2 = dynamic_cast<Node2D*>(sel_n)) {
				Point2 new_gp = ((std::get<4>(data->ui) - vp_origin - data->drag_cpp_offset_2d) / z).round();
				n2->set_global_position(new_gp);
				n2->queue_redraw();
				std::get<8>(data->ui) = true;
			}
			return;
		}

		if (data->dragging_node_2d && !data->cpp_preview_active && _can_modify_selected_node()) {
			const float z = MAX(0.15f, data->zoom_2d);
			Vector2 vp_origin =
				data->center_viewport_rect.position + Vector2(20.0f, 36.0f) + data->pan_2d;
			SceneEntity& ent = data->entities[data->selected_entity_idx];
			std::get<2>(ent) =
				((std::get<4>(data->ui) - vp_origin - data->drag_node_offset) / z).round();
			data->scene_dirty = true;
			std::get<8>(data->ui) = true;
			return;
		}

		if (data->panning_viewport) {
			if (data->vp_pick_pending_3d &&
				std::get<4>(data->ui).distance_to(data->vp_press_pos_3d) > 3.5f) {
				data->vp_dragged_3d = true;
			}
			if (data->view_mode == VIEW_2D) {
				data->pan_2d += delta;
				std::get<8>(data->ui) = true;
			}
			else if (data->view_mode == VIEW_3D) {
				_detach_game_cam_3d_if_needed();
				if (data->freelook_3d) {
					const float dist = CLAMP(data->orbit_distance, 0.8f, 300.0f);
					const float old_cp = Math::cos(data->orbit_pitch);
					Vector3 cam_pos = data->orbit_target_3d + Vector3(
						Math::sin(data->orbit_yaw) * old_cp,
						Math::sin(data->orbit_pitch),
						Math::cos(data->orbit_yaw) * old_cp) * dist;
					data->orbit_yaw -= delta.x * 0.0058f;
					data->orbit_pitch = CLAMP(data->orbit_pitch + delta.y * 0.0058f, -1.45f, 1.45f);
					const float new_cp = Math::cos(data->orbit_pitch);
					Vector3 new_back(
						Math::sin(data->orbit_yaw) * new_cp,
						Math::sin(data->orbit_pitch),
						Math::cos(data->orbit_yaw) * new_cp);
					data->orbit_target_3d = cam_pos - new_back * dist;
				} else if (data->panning_3d_target || p_event.is_shift_pressed()) {
					float pan_scale = MAX(0.003f, data->orbit_distance * 0.0018f);
					float cy = Math::cos(data->orbit_yaw);
					float sy = Math::sin(data->orbit_yaw);
					float cp = Math::cos(data->orbit_pitch);
					float sp = Math::sin(data->orbit_pitch);
					Vector3 cam_right(cy, 0.0f, -sy);
					Vector3 cam_up(-sy * sp, cp, -cy * sp);
					data->orbit_target_3d -= cam_right * (delta.x * pan_scale);
					data->orbit_target_3d += cam_up * (delta.y * pan_scale);
				} else {
					data->orbit_yaw -= delta.x * 0.0078f;
					data->orbit_pitch = CLAMP(data->orbit_pitch + delta.y * 0.0078f, -1.45f, 1.45f);
				}
				std::get<8>(data->ui) = true;
			}
			return;
		}

		bool changed = false;
		changed |= ui_buttons_update_hover(data->top_buttons, std::get<4>(data->ui));
		changed |= ui_buttons_update_hover(data->dock_buttons, std::get<4>(data->ui));
		changed |= ui_buttons_update_hover(data->inspector_buttons, std::get<4>(data->ui));

		for (uint32_t i = 0; i < data->swatches.size(); i++) {
			bool h = data->swatches[i].first.second.has_point(std::get<4>(data->ui));
			if (data->swatches[i].second != h) {
				data->swatches[i].second = h;
				changed = true;
			}
		}
		if (data->cpp_preview_active) {
			for (uint32_t i = 0; i < data->cpp_nodes.size(); i++) {
				bool h = std::get<5>(data->cpp_nodes[i]).has_point(std::get<4>(data->ui));
				if (std::get<7>(data->cpp_nodes[i]) != h) {
					std::get<7>(data->cpp_nodes[i]) = h;
					changed = true;
				}
			}
		} else {
			for (uint32_t i = 0; i < data->entities.size(); i++) {
				bool h = std::get<7>(data->entities[i]).has_point(std::get<4>(data->ui));
				if (std::get<8>(data->entities[i]) != h) {
					std::get<8>(data->entities[i]) = h;
					changed = true;
				}
			}
		}
		const int dock_font_sz = CLAMP((int)Math::round(12.0f * DisplayScale::get_dock_scale()), 9, 24);
		changed |= editor_fs_handle_mouse_motion(
			p_event, std::get<4>(data->ui), std::get<5>(data->ui), dock_font_sz, data->files);
		if (changed) {
			std::get<8>(data->ui) = true;
		}
		return;
	}

	if (p_event.type == InputEventType::MOUSE_BUTTON) {
		const MouseButton btn = p_event.mouse_button.button_index;
		const bool is_pressed = p_event.is_pressed();
		std::get<4>(data->ui) = p_event.mouse_button.position;

		if (data->show_project_settings) {
			if (btn != MouseButton::LEFT) {
				return;
			}
			if (is_pressed) {
				if (ui_buttons_press(data->ps_buttons, std::get<4>(data->ui))) {
					std::get<8>(data->ui) = true;
					return;
				}
				if (ui_tf_has_point(data->ps_name_field, std::get<4>(data->ui))) {
					data->focus_field = FOCUS_PS_NAME;
					ui_tf_handle_mouse_button(data->ps_name_field, p_event, std::get<5>(data->ui), 13);
					std::get<8>(data->ui) = true;
					return;
				}
				if (ui_tf_has_point(data->ps_main_scene_field, std::get<4>(data->ui))) {
					data->focus_field = FOCUS_PS_MAIN_SCENE;
					ui_tf_handle_mouse_button(data->ps_main_scene_field, p_event, std::get<5>(data->ui), 13);
					std::get<8>(data->ui) = true;
					return;
				}
				data->focus_field = FOCUS_NONE;
				std::get<8>(data->ui) = true;
			}
			else {
				if (std::get<6>(data->ps_name_field)) {
					ui_tf_handle_mouse_button(data->ps_name_field, p_event, std::get<5>(data->ui), 13);
				}
				if (std::get<6>(data->ps_main_scene_field)) {
					ui_tf_handle_mouse_button(data->ps_main_scene_field, p_event, std::get<5>(data->ui), 13);
				}
				void (*to_call)() = ui_buttons_release(data->ps_buttons, std::get<4>(data->ui));
				std::get<8>(data->ui) = true;
				if (to_call) {
					to_call();
				}
			}
			return;
		}

		// Scroll wheel in SCENE dock, FILESYSTEM dock, 2D/3D Viewport zoom, or Script view
		if (is_pressed && !data->playing && (btn == MouseButton::WHEEL_UP || btn == MouseButton::WHEEL_DOWN)) {
			const int step_dir = (btn == MouseButton::WHEEL_UP) ? -1 : 1;
			if (data->scene_dock_rect.has_point(std::get<4>(data->ui))) {
				int total_rows = data->cpp_preview_active ? (int)data->cpp_nodes.size() : (int)data->entities.size();
				int max_sc = MAX(0, total_rows - 4);
				data->scene_scroll_idx = CLAMP(data->scene_scroll_idx + step_dir * 2, 0, max_sc);
				std::get<8>(data->ui) = true;
				return;
			}
			if (data->fs_dock_rect.has_point(std::get<4>(data->ui))) {
				int max_sc = MAX(0, (int)data->files.size() - 4);
				data->fs_scroll_idx = CLAMP(data->fs_scroll_idx + step_dir * 2, 0, max_sc);
				std::get<8>(data->ui) = true;
				return;
			}
			if (data->center_viewport_rect.has_point(std::get<4>(data->ui))) {
				if (data->view_mode == VIEW_2D) {
					data->zoom_2d_auto = false;
					data->zoom_2d = CLAMP(data->zoom_2d * (btn == MouseButton::WHEEL_UP ? 1.12f : 0.89f), 0.2f, 3.0f);
					std::get<8>(data->ui) = true;
					return;
				}
				if (data->view_mode == VIEW_3D) {
					_detach_game_cam_3d_if_needed();
					data->orbit_distance = CLAMP(
						data->orbit_distance * (btn == MouseButton::WHEEL_UP ? 0.86f : 1.16f), 1.0f, 240.0f);
					std::get<8>(data->ui) = true;
					return;
				}
				if (data->view_mode == VIEW_SCRIPT) {
					if (p_event.is_ctrl_pressed() || p_event.is_meta_pressed()) {
						DisplayScale::step_scale(
							DisplayScale::LAYER_SCRIPT, btn == MouseButton::WHEEL_UP ? 0.10f : -0.10f, true);
					} else {
						int max_sc = MAX(0, (int)data->script_lines.size() - 5);
						data->script_scroll_line = CLAMP(data->script_scroll_line + step_dir * 3, 0, max_sc);
					}
					std::get<8>(data->ui) = true;
					return;
				}
			}
		}

		// Right mouse freelook (3D) / pan (2D); Middle mouse orbit (or Shift+Middle pan)
		if (btn == MouseButton::RIGHT || btn == MouseButton::MIDDLE) {
			if (!data->playing && is_pressed &&
				data->center_viewport_rect.has_point(std::get<4>(data->ui))) {
				if (data->view_mode != VIEW_SCRIPT) {
					data->focus_field = FOCUS_NONE;
				}
				data->panning_viewport = true;
				data->freelook_3d = (btn == MouseButton::RIGHT);
				data->panning_3d_target = (btn == MouseButton::MIDDLE) && p_event.is_shift_pressed();
			}
			else if (!is_pressed) {
				data->panning_viewport = false;
				data->panning_3d_target = false;
				data->freelook_3d = false;
			}
			return;
		}

		if (btn != MouseButton::LEFT) {
			return;
		}

		if (data->playing) {
			if (is_pressed) {
				bool hit_btn = ui_buttons_press(data->runtime_buttons, std::get<4>(data->ui));
				// Clicking in the runtime arena gives moving entities an interactive bounce impulse
				if (!hit_btn && data->center_viewport_rect.has_point(std::get<4>(data->ui))) {
					for (uint32_t i = 1; i < data->entities.size(); i++) {
						std::get<6>(data->entities[i]) =
							Vector2(-std::get<6>(data->entities[i]).y * 1.05f,
								std::get<6>(data->entities[i]).x * 1.05f);
					}
				}
				std::get<8>(data->ui) = true;
			}
			else {
				void (*to_call)() = ui_buttons_release(data->runtime_buttons, std::get<4>(data->ui));
				std::get<8>(data->ui) = true;
				if (to_call) {
					to_call();
				}
			}
			return;
		}

		// Editor Mode Left Click
		if (is_pressed) {
			bool hit_btn = false;
			hit_btn |= ui_buttons_press(data->top_buttons, std::get<4>(data->ui));
			hit_btn |= ui_buttons_press(data->dock_buttons, std::get<4>(data->ui));
			hit_btn |= ui_buttons_press(data->inspector_buttons, std::get<4>(data->ui));
			if (hit_btn) {
				std::get<8>(data->ui) = true;
				return;
			}

			// Inspector node name box focus
			if (!data->cpp_preview_active &&
				ui_tf_has_point(data->inspector_name_field, std::get<4>(data->ui)) &&
				_can_modify_selected_node()) {
				const String& nm = std::get<0>(data->entities[data->selected_entity_idx]);
				if (data->focus_field != FOCUS_NODE_NAME || std::get<1>(data->inspector_name_field) != nm) {
					ui_tf_set_text(data->inspector_name_field, nm);
				}
				data->focus_field = FOCUS_NODE_NAME;
				ui_tf_handle_mouse_button(data->inspector_name_field, p_event, std::get<5>(data->ui), 13);
				std::get<8>(data->ui) = true;
				return;
			}

			// Color swatches
			if (_can_modify_selected_node()) {
				for (uint32_t i = 0; i < data->swatches.size(); i++) {
					if (data->swatches[i].first.second.has_point(std::get<4>(data->ui))) {
						const Color chosen = data->swatches[i].first.first;
						if (data->cpp_preview_active) {
							CppNodeEntry& cent = data->cpp_nodes[data->selected_cpp_idx];
							Node* cn = std::get<0>(cent);
							Color old_col = std::get<4>(cent);
							std::get<4>(cent) = chosen;
							if (dynamic_cast<Node3D*>(cn)) {
								_apply_node3d_material_color(cn, chosen);
							} else if (CanvasItem* citem = dynamic_cast<CanvasItem*>(cn)) {
								citem->set_self_modulate(chosen);
								citem->queue_redraw();
							}
							sync_cpp_selected_node_color(cn, old_col, chosen);
						} else {
							std::get<4>(data->entities[data->selected_entity_idx]) = chosen;
							data->scene_dirty = true;
						}
						std::get<8>(data->ui) = true;
						return;
					}
				}
			}

			// Scene Tree rows
			if (data->cpp_preview_active) {
				Window* root = SceneTree::get_root();
				for (uint32_t i = 0; i < data->cpp_nodes.size(); i++) {
					CppNodeEntry& cent = data->cpp_nodes[i];
					if (std::get<8>(cent) && std::get<6>(cent).has_point(std::get<4>(data->ui))) {
						String rel = _cpp_node_rel_path(std::get<0>(cent), root);
						if (data->expanded_cpp_paths.has(rel)) {
							data->expanded_cpp_paths.erase(rel);
						} else {
							data->expanded_cpp_paths.insert(rel);
						}
						rebuild_cpp_node_list();
						std::get<8>(data->ui) = true;
						return;
					}
					if (std::get<5>(cent).has_point(std::get<4>(data->ui))) {
						bool was_sel = ((int)i == data->selected_cpp_idx);
						data->selected_cpp_idx = (int)i;
						data->selected_cpp_path = _cpp_node_rel_path(std::get<0>(cent), root);
						data->focus_field = FOCUS_NONE;
						if (was_sel || p_event.mouse_button.double_click) {
							_focus_selected_node();
						}
						std::get<8>(data->ui) = true;
						return;
					}
				}
			} else {
				for (uint32_t i = 0; i < data->entities.size(); i++) {
					if (std::get<7>(data->entities[i]).has_point(std::get<4>(data->ui))) {
						data->selected_entity_idx = (int)i;
						data->focus_field = FOCUS_NONE;
						std::get<8>(data->ui) = true;
						return;
					}
				}
			}

			// FileSystem search bar & rows
			{
				const int dock_font_sz = CLAMP((int)Math::round(12.0f * DisplayScale::get_dock_scale()), 9, 24);
				bool focus_fs = false;
				String picked_path;
				int fs_res = editor_fs_handle_mouse_press(p_event, std::get<4>(data->ui),
					std::get<5>(data->ui), dock_font_sz, data->project_path, data->files,
					data->selected_file_idx, data->fs_scroll_idx, focus_fs, picked_path);
				if (fs_res != 0) {
					data->focus_field = focus_fs ? FOCUS_FS_SEARCH : FOCUS_NONE;
					if (fs_res == 2 && !picked_path.is_empty()) {
						String rel = picked_path.begins_with(data->project_path + "/")
							? picked_path.trim_prefix(data->project_path + "/")
							: picked_path.get_file();
						if (rel.to_lower().ends_with(".vltr")) {
							_open_project_settings();
							add_log("Opened Project Settings (res://" + rel + ")");
						} else {
							String prev_open = data->open_file_path;
							open_text_file(picked_path);
							if (data->open_file_path == picked_path) {
								_switch_view_script();
								data->focus_field = FOCUS_SCRIPT_EDITOR;
								if (prev_open != data->open_file_path) {
									add_log("Opened res://" + rel);
								}
							}
						}
					}
					std::get<8>(data->ui) = true;
					return;
				}
			}

			// Center Viewport click
			if (data->center_viewport_rect.has_point(std::get<4>(data->ui))) {
				if (data->view_mode == VIEW_SCRIPT) {
					data->focus_field = FOCUS_SCRIPT_EDITOR;
					editor_script_handle_mouse_button(p_event, std::get<5>(data->ui),
						data->center_viewport_rect, DisplayScale::script_gutter_width(),
						DisplayScale::script_line_height(), data->script_lines,
						data->script_scroll_line, data->caret_line);
					std::get<8>(data->ui) = true;
					return;
				}
				if (data->view_mode == VIEW_2D) {
					data->focus_field = FOCUS_NONE;
					const float z = MAX(0.15f, data->zoom_2d);
					Vector2 vp_origin =
						data->center_viewport_rect.position + Vector2(20.0f, 36.0f) + data->pan_2d;
					if (data->cpp_preview_active) {
						const Size2 canvas_sz(
							MAX(320.0f, (float)data->project_data.config.window_width),
							MAX(240.0f, (float)data->project_data.config.window_height));
						Window* root = SceneTree::get_root();
						int best_idx = -1;
						float best_area = 1e18f;
						for (int i = (int)data->cpp_nodes.size() - 1; i >= 0; i--) {
							Node* cn = std::get<0>(data->cpp_nodes[i]);
							Rect2 local_r;
							if (!_compute_node2d_world_rect(cn, canvas_sz, local_r)) {
								continue;
							}
							float area = local_r.size.x * local_r.size.y;
							if (area >= canvas_sz.x * canvas_sz.y * 0.85f) {
								continue; // Skip full-screen backdrop container on click-pick
							}
							Rect2 screen_r(vp_origin + local_r.position * z, local_r.size * z);
							if (screen_r.has_point(std::get<4>(data->ui)) && area < best_area) {
								best_area = area;
								best_idx = i;
							}
						}
						if (best_idx >= 0) {
							data->selected_cpp_idx = best_idx;
							Node* sel_n = std::get<0>(data->cpp_nodes[best_idx]);
							data->selected_cpp_path = _cpp_node_rel_path(sel_n, root);
							if (Node2D* n2 = dynamic_cast<Node2D*>(sel_n)) {
								data->dragging_cpp_node_2d = true;
								data->drag_cpp_start_local_2d = n2->get_position();
								data->drag_cpp_start_global_2d = n2->get_global_position();
								data->drag_cpp_offset_2d =
									std::get<4>(data->ui) - (vp_origin + n2->get_global_position() * z);
							}
							std::get<8>(data->ui) = true;
							return;
						}
					} else {
						// Hit-test entities front-to-back (reverse order)
						for (int i = (int)data->entities.size() - 1; i >= 1; i--) {
							Rect2 world_r(vp_origin + std::get<2>(data->entities[i]) * z,
								std::get<3>(data->entities[i]) * z);
							if (world_r.has_point(std::get<4>(data->ui))) {
								data->selected_entity_idx = i;
								data->dragging_node_2d = true;
								data->drag_node_offset = std::get<4>(data->ui) - world_r.position;
								if (!std::get<11>(data->entities[i]).is_empty()) {
									String rel = std::get<11>(data->entities[i]);
									if (rel.begins_with("res://")) {
										rel = rel.substr(6);
									}
									open_text_file(data->project_path.path_join(rel));
								}
								std::get<8>(data->ui) = true;
								return;
							}
						}
					}
					// Empty space in 2D viewport pans
					data->panning_viewport = true;
					std::get<8>(data->ui) = true;
					return;
				}
				if (data->view_mode == VIEW_3D) {
					data->focus_field = FOCUS_NONE;
					data->panning_viewport = true;
					data->freelook_3d = false;
					data->panning_3d_target = p_event.is_shift_pressed();
					data->vp_pick_pending_3d = !p_event.is_shift_pressed() && !p_event.is_alt_pressed();
					data->vp_dragged_3d = false;
					data->vp_press_pos_3d = std::get<4>(data->ui);
					std::get<8>(data->ui) = true;
					return;
				}
			}

			data->focus_field = FOCUS_NONE;
			std::get<8>(data->ui) = true;
		}
		else {
			if (std::get<6>(data->inspector_name_field)) {
				ui_tf_handle_mouse_button(data->inspector_name_field, p_event, std::get<5>(data->ui), 13);
			}
			editor_fs_handle_mouse_release(p_event, std::get<5>(data->ui),
				CLAMP((int)Math::round(12.0f * DisplayScale::get_dock_scale()), 9, 24));
			if (editor_script_is_dragging()) {
				editor_script_handle_mouse_button(p_event, std::get<5>(data->ui),
					data->center_viewport_rect, DisplayScale::script_gutter_width(),
					DisplayScale::script_line_height(), data->script_lines,
					data->script_scroll_line, data->caret_line);
			}
			if (data->dragging_cpp_node_2d && data->cpp_preview_active && _can_modify_selected_node()) {
				Node* sel_n = std::get<0>(data->cpp_nodes[data->selected_cpp_idx]);
				if (Node2D* n2 = dynamic_cast<Node2D*>(sel_n)) {
					Point2 new_loc = n2->get_position();
					Point2 new_glob = n2->get_global_position();
					if (!new_glob.is_equal_approx(data->drag_cpp_start_global_2d)) {
						sync_cpp_selected_node_position(n2, false,
							Vector3(data->drag_cpp_start_local_2d.x, data->drag_cpp_start_local_2d.y, 0.0f),
							Vector3(new_loc.x, new_loc.y, 0.0f),
							Vector3(data->drag_cpp_start_global_2d.x, data->drag_cpp_start_global_2d.y, 0.0f),
							Vector3(new_glob.x, new_glob.y, 0.0f));
					}
				}
			}
			if (data->vp_pick_pending_3d && !data->vp_dragged_3d && data->view_mode == VIEW_3D &&
				data->center_viewport_rect.has_point(std::get<4>(data->ui))) {
				_pick_cpp_node_3d_at(std::get<4>(data->ui));
			}
			data->dragging_node_2d = false;
			data->dragging_cpp_node_2d = false;
			data->panning_viewport = false;
			data->panning_3d_target = false;
			data->freelook_3d = false;
			data->vp_pick_pending_3d = false;
			data->vp_dragged_3d = false;

			void (*c0)() = ui_buttons_release(data->top_buttons, std::get<4>(data->ui));
			void (*c1)() = ui_buttons_release(data->dock_buttons, std::get<4>(data->ui));
			void (*c2)() = ui_buttons_release(data->inspector_buttons, std::get<4>(data->ui));
			void (*to_call)() = c2 ? c2 : (c1 ? c1 : c0);

			std::get<8>(data->ui) = true;
			if (to_call) {
				to_call();
			}
		}
		return;
	}

	if (p_event.type == InputEventType::KEY && p_event.is_pressed()) {
		const Key code = (p_event.key.keycode != Key::NONE) ? p_event.key.keycode
															: p_event.key.physical_keycode;

		String scale_msg;
		if (!data->playing && DisplayScale::handle_shortcut_key(p_event, &scale_msg)) {
			ui_ctx_sync_window_size(data->ui);
			add_log(scale_msg);
			data->preview_settle_frames = 2;
			std::get<8>(data->ui) = true;
			return;
		}

		if (data->show_project_settings) {
			if (code == Key::ESCAPE) {
				_close_project_settings();
				return;
			}
			if (code == Key::ENTER || code == Key::KP_ENTER) {
				_save_project_settings();
				return;
			}
			if (data->focus_field == FOCUS_PS_NAME) {
				if (ui_tf_handle_key(data->ps_name_field, p_event)) {
					std::get<8>(data->ui) = true;
				}
			}
			else if (data->focus_field == FOCUS_PS_MAIN_SCENE) {
				if (ui_tf_handle_key(data->ps_main_scene_field, p_event)) {
					std::get<8>(data->ui) = true;
				}
			}
			return;
		}

		const bool primary_mod = p_event.is_ctrl_pressed() || p_event.is_meta_pressed();
		if (data->playing) {
			if (code == Key::F8 || code == Key::ESCAPE) {
				stop_play();
			} else if (code == Key::F6 || (primary_mod && code == Key::R)) {
				if (LuaScripting::reload_project(data->project_path, SceneTree::get_root(), false)) {
					add_log("[Lua] Hot-reloaded active Lua prototype scripts.");
				}
			}
			return;
		}
		if (code == Key::F1 && !data->playing) {
			_switch_view_2d();
			return;
		}
		if (code == Key::F2 && !data->playing) {
			_switch_view_3d();
			return;
		}
		if (code == Key::F3 && !data->playing) {
			_switch_view_script();
			return;
		}
		if (code == Key::F5) {
			start_play();
			return;
		}
		if (code == Key::F6) {
			if (!data->open_file_path.is_empty() && data->script_dirty && data->open_file_path.to_lower().ends_with(".lua")) {
				save_open_text_file();
			}
			if (refresh_cpp_preview(false)) {
				add_log("[Lua] Reloaded live prototype preview.");
			}
			return;
		}
		if ((code == Key::F7 || (primary_mod && code == Key::B)) && !data->playing) {
			_build_game();
			return;
		}
		if (primary_mod && code == Key::S && !data->playing) {
			_save_all();
			return;
		}
		if (primary_mod && code == Key::P && !data->playing) {
			data->focus_field = FOCUS_FS_SEARCH;
			editor_fs_focus_search();
			std::get<8>(data->ui) = true;
			return;
		}
		if (data->focus_field == FOCUS_FS_SEARCH && !data->playing) {
			bool keep_focus = true;
			String picked_path;
			int fs_k = editor_fs_handle_key(p_event, data->project_path, data->files,
				data->selected_file_idx, data->fs_scroll_idx, keep_focus, picked_path);
			data->focus_field = keep_focus ? FOCUS_FS_SEARCH : FOCUS_NONE;
			if (fs_k == 2 && !picked_path.is_empty()) {
				String rel = picked_path.begins_with(data->project_path + "/")
					? picked_path.trim_prefix(data->project_path + "/")
					: picked_path.get_file();
				if (rel.to_lower().ends_with(".vltr")) {
					_open_project_settings();
					add_log("Opened Project Settings (res://" + rel + ")");
				} else {
					String prev_open = data->open_file_path;
					open_text_file(picked_path);
					if (data->open_file_path == picked_path) {
						_switch_view_script();
						data->focus_field = FOCUS_SCRIPT_EDITOR;
						if (prev_open != data->open_file_path) {
							add_log("Opened res://" + rel);
						}
					}
				}
			}
			std::get<8>(data->ui) = true;
			return;
		}
		if (data->view_mode == VIEW_SCRIPT && data->focus_field == FOCUS_NONE && primary_mod &&
			(code == Key::Z || code == Key::Y || code == Key::A || code == Key::C ||
				code == Key::X || code == Key::V)) {
			data->focus_field = FOCUS_SCRIPT_EDITOR;
		}
		if (code == Key::ESCAPE) {
			if (data->focus_field == FOCUS_SCRIPT_EDITOR && data->view_mode == VIEW_SCRIPT &&
				editor_script_handle_key(p_event, data->center_viewport_rect,
					DisplayScale::script_line_height(), data->script_lines,
					data->script_scroll_line, data->caret_line, data->script_dirty)) {
				std::get<8>(data->ui) = true;
				return;
			}
			data->focus_field = FOCUS_NONE;
			std::get<8>(data->ui) = true;
			return;
		}

		// Inspector Node Name editing via composed UITextField
		if (data->focus_field == FOCUS_NODE_NAME && _can_modify_selected_node()) {
			String& nm = std::get<0>(data->entities[data->selected_entity_idx]);
			if (code == Key::ENTER || code == Key::KP_ENTER) {
				if (nm.strip_edges().is_empty()) {
					nm = "Node";
				}
				data->focus_field = FOCUS_NONE;
				std::get<8>(data->ui) = true;
				return;
			}
			std::get<1>(data->inspector_name_field) = nm;
			if (ui_tf_handle_key(data->inspector_name_field, p_event, '|')) {
				nm = std::get<1>(data->inspector_name_field);
				data->scene_dirty = true;
				std::get<8>(data->ui) = true;
			}
			return;
		}

		// Script Editor keyboard editing (2D cursor, selection, clipboard, undo/redo)
		if (data->focus_field == FOCUS_SCRIPT_EDITOR && data->view_mode == VIEW_SCRIPT &&
			!data->script_lines.is_empty()) {
			if (editor_script_handle_key(p_event, data->center_viewport_rect,
					DisplayScale::script_line_height(), data->script_lines,
					data->script_scroll_line, data->caret_line, data->script_dirty)) {
				std::get<8>(data->ui) = true;
				return;
			}
		}

		// Viewport keyboard shortcuts when no text field is focused
		if (data->focus_field == FOCUS_NONE) {
			if (code == Key::F && _can_modify_selected_node()) {
				_focus_selected_node();
				return;
			}
		}

		// Arrow-key nudging in 2D view when no text field is focused
		if (data->focus_field == FOCUS_NONE && data->view_mode == VIEW_2D &&
			_can_modify_selected_node()) {
			float step = p_event.is_shift_pressed() ? 10.0f : 2.0f;
			if (data->cpp_preview_active) {
				Node* cn = std::get<0>(data->cpp_nodes[data->selected_cpp_idx]);
				if (Node2D* n2 = dynamic_cast<Node2D*>(cn)) {
					Vector2 delta_2d;
					if (code == Key::LEFT) {
						delta_2d.x = -step;
					} else if (code == Key::RIGHT) {
						delta_2d.x = step;
					} else if (code == Key::UP) {
						delta_2d.y = -step;
					} else if (code == Key::DOWN) {
						delta_2d.y = step;
					}
					if (delta_2d != Vector2()) {
						Point2 old_loc = n2->get_position();
						Point2 old_glob = n2->get_global_position();
						n2->set_global_position(old_glob + delta_2d);
						n2->queue_redraw();
						Point2 new_loc = n2->get_position();
						Point2 new_glob = n2->get_global_position();
						sync_cpp_selected_node_position(n2, false,
							Vector3(old_loc.x, old_loc.y, 0.0f), Vector3(new_loc.x, new_loc.y, 0.0f),
							Vector3(old_glob.x, old_glob.y, 0.0f), Vector3(new_glob.x, new_glob.y, 0.0f));
						std::get<8>(data->ui) = true;
					}
				}
			} else {
				SceneEntity& ent = data->entities[data->selected_entity_idx];
				if (code == Key::LEFT) {
					std::get<2>(ent).x -= step;
					data->scene_dirty = true;
					std::get<8>(data->ui) = true;
				}
				else if (code == Key::RIGHT) {
					std::get<2>(ent).x += step;
					data->scene_dirty = true;
					std::get<8>(data->ui) = true;
				}
				else if (code == Key::UP) {
					std::get<2>(ent).y -= step;
					data->scene_dirty = true;
					std::get<8>(data->ui) = true;
				}
				else if (code == Key::DOWN) {
					std::get<2>(ent).y += step;
					data->scene_dirty = true;
					std::get<8>(data->ui) = true;
				}
				else if (code == Key::KEY_DELETE && _can_delete_selected_node()) {
					_delete_selected_node();
				}
			}
		}
	}
}

void EditorUI::poll(double p_delta)
{
	if (!data) {
		return;
	}

	if (Input::is_initialized()) {
		Input::flush_buffered_events();
	}

	if (data->pending_return_to_pm) {
		Size2i win_size = std::get<3>(data->ui);
		String last_proj = data->project_path;
		finalize();
		if (DisplayServer::is_initialized()) {
			DisplayServer::window_set_title(
				"Voltaire - Project Manager", DisplayServerEnums::MAIN_WINDOW_ID);
		}
		ProjectManager::initialize(RID(), win_size);
		if (ProjectManager::data && !last_proj.is_empty()) {
			for (uint32_t i = 0; i < ProjectManager::data->projects.size(); i++) {
				if (std::get<1>(ProjectManager::data->projects[i]) == last_proj) {
					ProjectManager::data->selected_project_idx = (int)i;
					ProjectManager::rebuild_filtered_list();
					std::get<8>(ProjectManager::data->ui) = true;
					break;
				}
			}
		}
		return;
	}

	if (data->playing && data->live_scenetree_active) {
		if (DisplayServer::is_initialized()) {
			Size2i ds_sz = DisplayServer::window_get_size(DisplayServerEnums::MAIN_WINDOW_ID);
			if (ds_sz.x > 0 && ds_sz.y > 0 && ds_sz != std::get<3>(data->ui)) {
				std::get<3>(data->ui) = ds_sz;
				if (Window* root = SceneTree::get_root()) {
					root->activate_standalone_viewport(ds_sz);
				}
			}
		}
		return;
	}

	ui_ctx_sync_window_size(data->ui);

	// Smooth per-frame 3D viewport WASD / Q / E camera fly movement
	if (!data->playing && !data->show_project_settings && !DisplayScale::is_modal_open() &&
		data->view_mode == VIEW_3D && data->focus_field == FOCUS_NONE && Input::is_initialized() &&
		!Input::is_key_pressed(Key::CTRL) && !Input::is_key_pressed(Key::META)) {
		Vector3 move_in;
		if (Input::is_key_pressed(Key::W) || Input::is_key_pressed(Key::UP)) {
			move_in.z += 1.0f;
		}
		if (Input::is_key_pressed(Key::S) || Input::is_key_pressed(Key::DOWN)) {
			move_in.z -= 1.0f;
		}
		if (Input::is_key_pressed(Key::D) || Input::is_key_pressed(Key::RIGHT)) {
			move_in.x += 1.0f;
		}
		if (Input::is_key_pressed(Key::A) || Input::is_key_pressed(Key::LEFT)) {
			move_in.x -= 1.0f;
		}
		if (Input::is_key_pressed(Key::E)) {
			move_in.y += 1.0f;
		}
		if (Input::is_key_pressed(Key::Q)) {
			move_in.y -= 1.0f;
		}
		if (move_in.length_squared() > 0.0f) {
			_detach_game_cam_3d_if_needed();
			const float cy = Math::cos(data->orbit_yaw);
			const float sy = Math::sin(data->orbit_yaw);
			const float cp = Math::cos(data->orbit_pitch);
			const float sp = Math::sin(data->orbit_pitch);
			const Vector3 fwd(-sy * cp, -sp, -cy * cp);
			const Vector3 right(cy, 0.0f, -sy);
			Vector3 world_dir = fwd * move_in.z + right * move_in.x + Vector3(0.0f, move_in.y, 0.0f);
			if (world_dir.length_squared() > 1e-6f) {
				world_dir = world_dir.normalized();
				const float dt = (float)CLAMP(p_delta, 0.001, 0.05);
				float speed = CLAMP(data->orbit_distance * 0.95f, 8.0f, 42.0f);
				if (Input::is_key_pressed(Key::SHIFT)) {
					speed *= 2.6f;
				}
				data->orbit_target_3d += world_dir * (speed * dt);
				std::get<8>(data->ui) = true;
			}
		}
	}

	if (data->build_pid != 0) {
		Vector<String> build_lines;
		bool still_running = OS::is_process_running(data->build_pid);
		_drain_build_log_lines(
			data->build_log_path, data->build_log_offset, !still_running, build_lines);
		for (int i = 0; i < build_lines.size(); i++) {
			add_log("[build] " + build_lines[i]);
		}
		if (!still_running) {
			int exit_code = _read_build_exit_code(data->build_log_path);
			double secs = (double)(OS::get_ticks_msec() - data->build_start_msec) / 1000.0;
			data->build_pid = 0;
			bool want_play = data->play_after_build;
			data->play_after_build = false;
			scan_project_files();
			if (exit_code == 0) {
				if (want_play) {
					add_log(vformat("Build succeeded (%.1fs) -- launching Play...", secs));
					start_play();
					return;
				}
				bool had_prev = data->cpp_preview_active;
				bool reloaded = refresh_cpp_preview(!had_prev);
				if (reloaded) {
					add_log(vformat("Build succeeded (%.1fs) -- refreshed live C++ editor viewport (%d nodes).",
						secs, (int)data->cpp_nodes.size()));
				} else {
					add_log(vformat("Build succeeded (%.1fs) -- press Play (F5) to run.", secs));
				}
			} else {
				add_log(vformat("Build failed (exit code %d, %.1fs).", exit_code, secs));
			}
			std::get<8>(data->ui) = true;
		}
	}

	if (data->playing) {
		double dt = CLAMP(p_delta, 0.001, 0.05);
		data->play_time += dt;
		data->fps_accum += dt;
		data->fps_frames++;
		if (data->fps_accum >= 0.5) {
			data->display_fps = MAX(1, (int)Math::round(data->fps_frames / data->fps_accum));
			data->fps_accum = 0.0;
			data->fps_frames = 0;
		}

		const float arena_w = MAX(160.0f, data->center_viewport_rect.size.x - 32.0f);
		const float arena_h = MAX(120.0f, data->center_viewport_rect.size.y - 32.0f);
		for (uint32_t i = 1; i < data->entities.size(); i++) {
			SceneEntity& e = data->entities[i];
			std::get<5>(e) += std::get<6>(e) * (float)dt;
			if (std::get<5>(e).x < 0.0f) {
				std::get<5>(e).x = 0.0f;
				std::get<6>(e).x = Math::abs(std::get<6>(e).x);
			}
			else if (std::get<5>(e).x + std::get<3>(e).x > arena_w) {
				std::get<5>(e).x = MAX(0.0f, arena_w - std::get<3>(e).x);
				std::get<6>(e).x = -Math::abs(std::get<6>(e).x);
			}
			if (std::get<5>(e).y < 0.0f) {
				std::get<5>(e).y = 0.0f;
				std::get<6>(e).y = Math::abs(std::get<6>(e).y);
			}
			else if (std::get<5>(e).y + std::get<3>(e).y > arena_h) {
				std::get<5>(e).y = MAX(0.0f, arena_h - std::get<3>(e).y);
				std::get<6>(e).y = -Math::abs(std::get<6>(e).y);
			}
		}
		std::get<8>(data->ui) = true;
	}

	if (data->preview_settle_frames > 0) {
		data->preview_settle_frames--;
		std::get<8>(data->ui) = true;
	}

	if (std::get<8>(data->ui)) {
		std::get<8>(data->ui) = false;
		process_and_draw();
	}

	if (data->prewarm_frames == 0) {
		data->prewarm_frames = 1;
	} else if (data->prewarm_frames == 1) {
		data->prewarm_frames = 2;
		if (!data->playing && (data->project_data.header.flags & PROJECT_FLAG_USE_3D) != 0 &&
			Renderer::data != nullptr) {
			Ref<StandardMaterial3D> prewarm_mat;
			prewarm_mat.instantiate();
			(void)prewarm_mat->get_rid();
		}
	}
}

void EditorUI::process_and_draw()
{
	if (!data || (data->playing && data->live_scenetree_active)) {
		return;
	}

	RID ci = ui_ctx_begin_draw(data->ui);
	if (!ci.is_valid()) {
		return;
	}

	const Size2 logical_sz = ui_ctx_logical_size(data->ui);
	const float W = logical_sz.x;
	const float H = logical_sz.y;
	if (W <= 8.0f || H <= 8.0f) {
		return;
	}
	const float btn_sc = DisplayScale::get_button_scale();
	const float dock_sc = DisplayScale::get_dock_scale();
	const int dock_font = CLAMP((int)Math::round(12.0f * dock_sc), 9, 24);
	const int dock_val_font = CLAMP((int)Math::round(13.0f * dock_sc), 10, 26);

	const Ref<Font>& font = std::get<5>(data->ui);
	const Color col_bg(0.08f, 0.09f, 0.11f, 1.0f);
	const Color col_header(0.12f, 0.14f, 0.17f, 1.0f);
	const Color col_dock(0.11f, 0.13f, 0.16f, 1.0f);
	const Color col_dock_hdr(0.14f, 0.17f, 0.21f, 1.0f);
	const Color col_vp_bg(0.06f, 0.07f, 0.09f, 1.0f);
	const Color col_accent(0.0f, 0.75f, 0.95f, 1.0f);
	const Color col_text(0.92f, 0.94f, 0.96f, 1.0f);
	const Color col_subtext(0.56f, 0.62f, 0.70f, 1.0f);
	const Color col_border(0.19f, 0.23f, 0.28f, 1.0f);

	Renderer::canvas_item_add_rect(ci, Rect2(0, 0, W, H), col_bg);

	const float pad = 12.0f;
	const float content_w = MAX(0.0f, W - pad * 2.0f);

	// RUNTIME PREVIEW MODE
	if (data->playing) {
		const float bar_h = Math::round(46.0f * btn_sc);
		const float rbtn_h = Math::round(32.0f * btn_sc);
		Rect2 bar_rect(pad, pad, content_w, bar_h);
		UIDraw::draw_header_banner(
			ci, bar_rect, col_header, Color(0.22f, 0.85f, 0.52f, 1.0f), 4.0f);

		// Right-aligned runtime control buttons
		float rx = W - pad - 10.0f;
		for (int i = (int)data->runtime_buttons.size() - 1; i >= 0; i--) {
			UIButton& rb = data->runtime_buttons[i];
			if (std::get<2>(rb) == &EditorUI::_stop_and_edit && !data->launched_directly_to_play) {
				std::get<1>(rb) = Rect2();
				continue;
			}
			float bw = Math::round(((std::get<2>(rb) == &EditorUI::_stop_and_edit) ? 124.0f : 96.0f) * btn_sc);
			rx -= bw;
			std::get<1>(rb) = Rect2(rx, pad + (bar_h - rbtn_h) * 0.5f, bw, rbtn_h);
			UIDraw::draw_button(ci, font, rb, 13);
			rx -= 8.0f;
		}

		if (font.is_valid()) {
			float avail = MAX(0.0f, rx - (pad + 20.0f));
			if (avail > 30.0f) {
				String run_title = vformat("RUNNING // %s   |   %d FPS   |   %.1fs",
					data->project_name, data->display_fps, data->play_time);
				font->draw_string(ci,
					Point2(pad + 16.0f, UIDraw::centered_baseline_y(font, bar_rect, 15)), run_title,
					HORIZONTAL_ALIGNMENT_LEFT, avail, 15, col_text);
			}
		}

		float vp_y = pad + bar_h + 10.0f;
		float vp_h = MAX(0.0f, H - vp_y - pad);
		data->center_viewport_rect = Rect2(pad, vp_y, content_w, vp_h);
		UIDraw::draw_bordered_rect(ci, data->center_viewport_rect, col_vp_bg, col_border, 1.0f);

		Vector2 arena_origin = data->center_viewport_rect.position + Vector2(16.0f, 16.0f);
		for (uint32_t i = 1; i < data->entities.size(); i++) {
			const SceneEntity& e = data->entities[i];
			Rect2 r = Rect2(arena_origin + std::get<5>(e), std::get<3>(e))
						  .intersection(data->center_viewport_rect);
			if (r.size.x > 1.0f && r.size.y > 1.0f) {
				Renderer::canvas_item_add_rect(ci, r, std::get<4>(e));
				if (font.is_valid() && r.size.x > 24.0f && r.size.y >= 20.0f) {
					font->draw_string(ci,
						Point2(r.position.x + 6.0f, UIDraw::centered_baseline_y(font, r, 13)),
						std::get<0>(e), HORIZONTAL_ALIGNMENT_CENTER, r.size.x - 12.0f, 13,
						Color(0.06f, 0.08f, 0.10f, 1.0f));
				}
			}
		}

		if (font.is_valid() && vp_h > 40.0f && content_w > 80.0f) {
			font->draw_string(ci, Point2(pad + 16.0f, vp_y + vp_h - 14.0f),
				"Click inside viewport to impulse entities  |  Press Esc or Stop to exit runtime",
				HORIZONTAL_ALIGNMENT_LEFT, content_w - 32.0f, 12, col_subtext);
		}
		return;
	}

	// EDITOR WORKSPACE MODE
	for (uint32_t i = 0; i < data->entities.size(); i++) {
		std::get<7>(data->entities[i]) = Rect2();
	}
	for (uint32_t i = 0; i < data->cpp_nodes.size(); i++) {
		std::get<5>(data->cpp_nodes[i]) = Rect2();
		std::get<6>(data->cpp_nodes[i]) = Rect2();
	}
	for (uint32_t i = 0; i < data->files.size(); i++) {
		data->files[i].second.second.first = Rect2();
	}
	data->scene_dock_rect = Rect2();
	data->fs_dock_rect = Rect2();
	ui_buttons_clear_rects(data->dock_buttons);
	ui_buttons_clear_rects(data->inspector_buttons);
	for (uint32_t i = 0; i < data->swatches.size(); i++) {
		data->swatches[i].first.second = Rect2();
	}
	std::get<0>(data->inspector_name_field) = Rect2();

	// 1. Top Editor Bar
	const float top_h = Math::round(46.0f * btn_sc);
	Rect2 top_rect(pad, pad, content_w, top_h);
	UIDraw::draw_header_banner(ci, top_rect, col_header, col_accent, 4.0f);

	std::get<7>(data->top_buttons[1]) = (data->view_mode == VIEW_2D);
	std::get<7>(data->top_buttons[2]) = (data->view_mode == VIEW_3D);
	std::get<7>(data->top_buttons[3]) = (data->view_mode == VIEW_SCRIPT);
	std::get<0>(data->top_buttons[4]) = DisplayScale::format_toolbar_label();
	std::get<7>(data->top_buttons[4]) = DisplayScale::is_modal_open();

	const float tbtn_h = Math::round(32.0f * btn_sc);
	const float tbtn_y = pad + (top_h - tbtn_h) * 0.5f;
	const int tbtn_font = CLAMP((int)Math::round(13.0f * btn_sc), 11, 20);

	// Left '< Project List' button
	float left_cur = pad + 10.0f;
	const float back_w = MIN(Math::round(116.0f * btn_sc), MAX(68.0f, content_w * 0.20f));
	std::get<1>(data->top_buttons[0]) = Rect2(left_cur, tbtn_y, back_w, tbtn_h);
	UIDraw::draw_button(ci, font, data->top_buttons[0], tbtn_font);
	left_cur += back_w + 12.0f;

	// Compute center workspace switcher tabs ([2D] [3D] [Script]) first so they always keep priority
	const float tab_w = Math::round(((content_w < 780.0f * btn_sc) ? 52.0f : 62.0f) * btn_sc);
	const float tab_gap = 6.0f;
	const float tabs_total = tab_w * 3.0f + tab_gap * 2.0f;

	// Right action buttons: [Scale] [Project] [+ Add Node] [Save] [Build] [Play]
	std::get<0>(data->top_buttons[8]) = (data->build_pid != 0) ? "Building..." : "Build";
	std::get<7>(data->top_buttons[8]) = (data->build_pid != 0);
	float right_cur = W - pad - 10.0f;
	const float right_gap = 7.0f;
	const float right_widths[6] = {
		Math::round(88.0f * btn_sc), Math::round(70.0f * btn_sc), Math::round(90.0f * btn_sc),
		Math::round(58.0f * btn_sc), Math::round(((data->build_pid != 0) ? 88.0f : 64.0f) * btn_sc),
		Math::round(68.0f * btn_sc)
	};
	const float avail_right = MAX(0.0f, right_cur - (left_cur + tabs_total + 12.0f));
	const int right_priority[6] = {9, 8, 4, 7, 5, 6};
	bool show_right[6] = {false, false, false, false, false, false};
	float used_right = 0.0f;
	for (int p = 0; p < 6; p++) {
		int idx = right_priority[p];
		float need = right_widths[idx - 4] + right_gap;
		if (used_right + need <= avail_right) {
			show_right[idx - 4] = true;
			used_right += need;
		}
	}
	for (int idx = 9; idx >= 4; idx--) {
		if (show_right[idx - 4]) {
			float bw = right_widths[idx - 4];
			right_cur -= bw;
			std::get<1>(data->top_buttons[idx]) = Rect2(right_cur, tbtn_y, bw, tbtn_h);
			UIDraw::draw_button(ci, font, data->top_buttons[idx], tbtn_font);
			right_cur -= right_gap;
		} else {
			std::get<1>(data->top_buttons[idx]) = Rect2();
		}
	}

	// Place [2D] [3D] [Script] centered when wide, or shifted left into the reserved slot when tight
	float tabs_x = Math::floor((W - tabs_total) * 0.5f);
	if (tabs_x + tabs_total > right_cur - 4.0f) {
		tabs_x = right_cur - 4.0f - tabs_total;
	}
	if (tabs_x < left_cur + 4.0f) {
		tabs_x = left_cur + 4.0f;
	}
	if (tabs_x + tabs_total <= W - pad) {
		for (int t = 0; t < 3; t++) {
			std::get<1>(data->top_buttons[1 + t]) =
				Rect2(tabs_x + t * (tab_w + tab_gap), tbtn_y, tab_w, tbtn_h);
			UIDraw::draw_button(ci, font, data->top_buttons[1 + t], tbtn_font);
		}
	} else {
		for (int t = 0; t < 3; t++) {
			std::get<1>(data->top_buttons[1 + t]) = Rect2();
		}
	}

	// Project Title between '< Project List' and center tabs
	if (font.is_valid()) {
		float title_w = MAX(0.0f, tabs_x - left_cur - 12.0f);
		if (title_w > 24.0f) {
			String dirty_mark = (data->scene_dirty || data->script_dirty) ? " *" : "";
			String title = "VOLTAIRE // " + data->project_name + dirty_mark;
			font->draw_string(ci, Point2(left_cur, UIDraw::centered_baseline_y(font, top_rect, 15)),
				title, HORIZONTAL_ALIGNMENT_LEFT, title_w, 15, col_text);
		}
	}

	// 2. Main Body + Bottom Output Layout via composed UISplitLayout
	const float body_y = pad + top_h + 10.0f;
	const float avail_h = MAX(0.0f, H - body_y - pad);
	if (avail_h <= 20.0f) {
		return;
	}

	ui_split_compute_workspace(data->layout, Rect2(pad, body_y, content_w, avail_h), 10.0f);
	const Rect2 left_r = std::get<3>(data->layout);
	const Rect2 center_r = std::get<4>(data->layout);
	const Rect2 right_r = std::get<5>(data->layout);
	const Rect2 bottom_r = std::get<6>(data->layout);

	// 3. Left Column: SCENE Dock (top) + FILESYSTEM Dock (bottom)
	if (std::get<7>(data->layout) && left_r.size.y > 40.0f) {
		const float split_gap = 10.0f;
		const float scene_h = Math::floor((left_r.size.y - split_gap) * 0.52f);
		const float fs_h = MAX(0.0f, left_r.size.y - scene_h - split_gap);

		// SCENE Dock
		const float dock_hdr_h = Math::round(30.0f * dock_sc);
		const float dock_btn_h = Math::round(22.0f * dock_sc);
		Rect2 scene_rect(left_r.position.x, left_r.position.y, left_r.size.x, scene_h);
		data->scene_dock_rect = scene_rect;
		if (data->cpp_preview_active) {
			UIDraw::draw_dock_panel(ci, font, scene_rect,
				vformat("SCENE (C++ %d)", (int)data->cpp_nodes.size()), col_dock, col_dock_hdr,
				col_accent, dock_hdr_h, 66.0f * dock_sc);
			std::get<1>(data->dock_buttons[7]) =
				Rect2(scene_rect.position.x + scene_rect.size.x - Math::round(62.0f * dock_sc),
					scene_rect.position.y + (dock_hdr_h - dock_btn_h) * 0.5f,
					Math::round(56.0f * dock_sc), dock_btn_h);
			UIDraw::draw_button(ci, font, data->dock_buttons[7], 11);

			Window* root = SceneTree::get_root();
			float ry = scene_rect.position.y + dock_hdr_h + 6.0f;
			const float row_h = Math::round(25.0f * dock_sc);
			const int max_vis_rows = MAX(1, (int)((scene_h - 42.0f) / (row_h + 2.0f)));
			data->scene_scroll_idx =
				CLAMP(data->scene_scroll_idx, 0, MAX(0, (int)data->cpp_nodes.size() - max_vis_rows));
			for (uint32_t i = (uint32_t)data->scene_scroll_idx; i < data->cpp_nodes.size(); i++) {
				if (ry + row_h > scene_rect.position.y + scene_h - 6.0f) {
					break;
				}
				CppNodeEntry& cent = data->cpp_nodes[i];
				const int depth = MIN(5, std::get<3>(cent));
				const float indent = 8.0f + depth * 14.0f;
				Rect2 rrect(scene_rect.position.x + 6.0f, ry, scene_rect.size.x - 12.0f, row_h);
				std::get<5>(cent) = rrect;

				const bool is_sel = ((int)i == data->selected_cpp_idx);
				if (is_sel || std::get<7>(cent)) {
					Renderer::canvas_item_add_rect(ci, rrect,
						is_sel ? Color(0.18f, 0.28f, 0.38f, 1.0f) : Color(0.16f, 0.20f, 0.26f, 1.0f));
				}

				float badge_x = scene_rect.position.x + indent;
				if (std::get<8>(cent)) {
					Rect2 arrow_r(badge_x - 2.0f, ry, 16.0f, row_h);
					std::get<6>(cent) = arrow_r;
					bool is_exp = root && data->expanded_cpp_paths.has(
											  _cpp_node_rel_path(std::get<0>(cent), root));
					if (font.is_valid()) {
						font->draw_string(ci,
							Point2(badge_x, UIDraw::centered_baseline_y(font, rrect, 11)),
							is_exp ? "v" : ">", HORIZONTAL_ALIGNMENT_LEFT, 14.0f, 11, col_accent);
					}
				}
				badge_x += 13.0f;
				Renderer::canvas_item_add_rect(
					ci, Rect2(badge_x, ry + 6.5f, 9.0f, 12.0f), std::get<4>(cent));
				if (font.is_valid() && scene_rect.size.x > (badge_x - scene_rect.position.x) + 24.0f) {
					String row_lbl = std::get<1>(cent) + "  (" + std::get<2>(cent) + ")";
					float tx = badge_x + 14.0f;
					font->draw_string(ci,
						Point2(tx, UIDraw::centered_baseline_y(font, rrect, dock_font)),
						row_lbl, HORIZONTAL_ALIGNMENT_LEFT,
						scene_rect.position.x + scene_rect.size.x - tx - 8.0f, dock_font,
						is_sel ? col_text : Color(0.80f, 0.85f, 0.91f, 1.0f));
				}
				ry += row_h + 2.0f;
			}
		} else {
			UIDraw::draw_dock_panel(
				ci, font, scene_rect, "SCENE", col_dock, col_dock_hdr, col_subtext, dock_hdr_h, 66.0f * dock_sc);
			std::get<1>(data->dock_buttons[0]) =
				Rect2(scene_rect.position.x + scene_rect.size.x - Math::round(62.0f * dock_sc),
					scene_rect.position.y + (dock_hdr_h - dock_btn_h) * 0.5f,
					Math::round(56.0f * dock_sc), dock_btn_h);
			UIDraw::draw_button(ci, font, data->dock_buttons[0], 11);

			float ry = scene_rect.position.y + dock_hdr_h + 6.0f;
			const float row_h = Math::round(26.0f * dock_sc);
			const int max_vis_rows = MAX(1, (int)((scene_h - 42.0f) / (row_h + 2.0f)));
			data->scene_scroll_idx =
				CLAMP(data->scene_scroll_idx, 0, MAX(0, (int)data->entities.size() - max_vis_rows));
			for (uint32_t i = (uint32_t)data->scene_scroll_idx; i < data->entities.size(); i++) {
				if (ry + row_h > scene_rect.position.y + scene_h - 6.0f) {
					break;
				}
				SceneEntity& ent = data->entities[i];
				const float indent = (i == 0) ? 8.0f : 22.0f;
				Rect2 rrect(scene_rect.position.x + 6.0f, ry, scene_rect.size.x - 12.0f, row_h);
				std::get<7>(ent) = rrect;

				const bool is_sel = ((int)i == data->selected_entity_idx);
				if (is_sel || std::get<8>(ent)) {
					Renderer::canvas_item_add_rect(ci, rrect,
						is_sel ? Color(0.18f, 0.28f, 0.38f, 1.0f) : Color(0.16f, 0.20f, 0.26f, 1.0f));
				}
				Renderer::canvas_item_add_rect(
					ci, Rect2(scene_rect.position.x + indent, ry + 7.0f, 10.0f, 12.0f), std::get<4>(ent));
				if (font.is_valid() && scene_rect.size.x > indent + 28.0f) {
					String row_lbl = std::get<0>(ent) + "  (" + std::get<1>(ent) + ")";
					font->draw_string(ci,
						Point2(scene_rect.position.x + indent + 16.0f,
							UIDraw::centered_baseline_y(font, rrect, dock_font)),
						row_lbl, HORIZONTAL_ALIGNMENT_LEFT, scene_rect.size.x - indent - 26.0f, dock_font,
						is_sel ? col_text : Color(0.80f, 0.84f, 0.90f, 1.0f));
				}
				ry += row_h + 2.0f;
			}
		}

		// FILESYSTEM Dock (with live recursive search bar)
		const float fs_y = scene_rect.position.y + scene_h + split_gap;
		if (fs_h > 34.0f) {
			Rect2 fs_rect(left_r.position.x, fs_y, left_r.size.x, fs_h);
			data->fs_dock_rect = fs_rect;
			editor_fs_draw_dock(ci, font, fs_rect, dock_sc, dock_hdr_h, dock_btn_h, dock_font,
				data->dock_buttons[1], data->dock_buttons[2], data->files, data->selected_file_idx,
				data->fs_scroll_idx, data->open_file_path, data->focus_field == FOCUS_FS_SEARCH,
				col_dock, col_dock_hdr, col_vp_bg, col_border, col_accent, col_text, col_subtext);
		}
	}

	// 4. Center Main Viewport (2D / 3D / Script)
	data->center_viewport_rect = center_r;
	UIDraw::draw_bordered_rect(ci, data->center_viewport_rect, col_vp_bg, col_border, 1.0f);
	if (data->cpp_preview_active && data->view_mode != VIEW_SCRIPT) {
		sync_preview_camera_and_viewport(center_r);
	}

	if (center_r.size.x > 40.0f && center_r.size.y > 40.0f) {
		const Rect2 vp = data->center_viewport_rect;
		Window* preview_root = data->cpp_preview_active ? SceneTree::get_root() : nullptr;
		RID preview_tex = (preview_root && preview_root->get_viewport_rid().is_valid())
							  ? Renderer::viewport_get_texture(preview_root->get_viewport_rid())
							  : RID();

		if (data->view_mode == VIEW_2D) {
			const float cam_w = MAX(320.0f, (float)data->project_data.config.window_width);
			const float cam_h = MAX(240.0f, (float)data->project_data.config.window_height);
			if (data->zoom_2d_auto) {
				float zx = MAX(0.2f, (vp.size.x - 44.0f) / cam_w);
				float zy = MAX(0.2f, (vp.size.y - 54.0f) / cam_h);
				data->zoom_2d = CLAMP(MIN(zx, zy), 0.25f, 1.0f);
			}
			const float z = MAX(0.15f, data->zoom_2d);
			const Vector2 origin = vp.position + Vector2(20.0f, 36.0f) + data->pan_2d;
			const float step = MAX(24.0f, 64.0f * z);
			const Color grid_col(0.11f, 0.13f, 0.16f, 0.72f);

			// Project clear-color backdrop or live C++ 2D GameModule render inside camera frame
			const Vector2 cam_sz(cam_w * z, cam_h * z);
			Rect2 cam_rect = Rect2(origin, cam_sz).intersection(vp);
			if (cam_rect.size.x > 1.0f && cam_rect.size.y > 1.0f) {
				const float* cc = data->project_data.config.clear_color;
				Renderer::canvas_item_add_rect(ci, cam_rect, Color(cc[0], cc[1], cc[2], 1.0f));
				if (data->cpp_preview_active && preview_tex.is_valid()) {
					const float inv_z = 1.0f / z;
					Rect2 src_rect((cam_rect.position - origin) * inv_z, cam_rect.size * inv_z);
					Renderer::canvas_item_add_texture_rect_region(
						ci, cam_rect, preview_tex, src_rect, Color(1, 1, 1, 1));
				}
			}

			if (!data->cpp_preview_active) {
				float start_gx = vp.position.x + Math::fposmod(origin.x - vp.position.x, step);
				for (float gx = start_gx; gx < vp.position.x + vp.size.x; gx += step) {
					UIDraw::draw_clipped_line(ci, vp, Point2(gx, vp.position.y + 1.0f),
						Point2(gx, vp.position.y + vp.size.y - 1.0f), grid_col, 1.0f);
				}
				float start_gy = vp.position.y + Math::fposmod(origin.y - vp.position.y, step);
				for (float gy = start_gy; gy < vp.position.y + vp.size.y; gy += step) {
					UIDraw::draw_clipped_line(ci, vp, Point2(vp.position.x + 1.0f, gy),
						Point2(vp.position.x + vp.size.x - 1.0f, gy), grid_col, 1.0f);
				}

				// X & Y Origin Axes
				UIDraw::draw_clipped_line(ci, vp, Point2(vp.position.x + 1.0f, origin.y),
					Point2(vp.position.x + vp.size.x - 1.0f, origin.y),
					Color(0.55f, 0.22f, 0.26f, 1.0f), 1.5f);
				UIDraw::draw_clipped_line(ci, vp, Point2(origin.x, vp.position.y + 1.0f),
					Point2(origin.x, vp.position.y + vp.size.y - 1.0f),
					Color(0.20f, 0.52f, 0.34f, 1.0f), 1.5f);
			}

			// Reference project camera frame
			const Color cam_col(0.28f, 0.44f, 0.68f, 1.0f);
			UIDraw::draw_clipped_line(
				ci, vp, origin, origin + Vector2(cam_sz.x, 0.0f), cam_col, 1.5f);
			UIDraw::draw_clipped_line(
				ci, vp, origin + Vector2(cam_sz.x, 0.0f), origin + cam_sz, cam_col, 1.5f);
			UIDraw::draw_clipped_line(
				ci, vp, origin + cam_sz, origin + Vector2(0.0f, cam_sz.y), cam_col, 1.5f);
			UIDraw::draw_clipped_line(
				ci, vp, origin + Vector2(0.0f, cam_sz.y), origin, cam_col, 1.5f);

			if (data->cpp_preview_active) {
				// Overlay subtle 2D collision bounds + active C++ selection box
				const Size2 canvas_sz(cam_w, cam_h);
				for (uint32_t i = 0; i < data->cpp_nodes.size(); i++) {
					Node* cn = std::get<0>(data->cpp_nodes[i]);
					const bool is_sel = ((int)i == data->selected_cpp_idx);
					if (!is_sel && !dynamic_cast<PhysicsBody2D*>(cn)) {
						continue;
					}
					Rect2 local_r;
					if (!_compute_node2d_world_rect(cn, canvas_sz, local_r)) {
						continue;
					}
					Rect2 world_r(origin + local_r.position * z, local_r.size * z);
					Rect2 clipped = world_r.intersection(vp);
					if (clipped.size.x > 1.0f && clipped.size.y > 1.0f) {
						Color ocol = is_sel ? Color(0.18f, 0.90f, 1.0f, 0.95f)
											: Color(0.24f, 0.78f, 0.66f, 0.45f);
						UIDraw::draw_bordered_rect(
							ci, clipped, Color(0, 0, 0, 0), ocol, is_sel ? 2.0f : 1.0f);
						if (is_sel && font.is_valid() && clipped.position.y > vp.position.y + 18.0f) {
							font->draw_string(ci,
								Point2(clipped.position.x, clipped.position.y - 4.0f),
								std::get<1>(data->cpp_nodes[i]), HORIZONTAL_ALIGNMENT_LEFT,
								MAX(48.0f, vp.size.x - (clipped.position.x - vp.position.x) - 8.0f),
								11, Color(0.28f, 0.94f, 1.0f, 1.0f));
						}
					}
				}
			} else {
				// Draw 2D scene entities (real Sprite2D textures when attached, or tinted shapes)
				for (uint32_t i = 1; i < data->entities.size(); i++) {
					const SceneEntity& e = data->entities[i];
					Rect2 world_r(origin + std::get<2>(e) * z, std::get<3>(e) * z);
					Rect2 clipped = world_r.intersection(vp);
					if (clipped.size.x > 1.0f && clipped.size.y > 1.0f) {
						const bool is_sel = ((int)i == data->selected_entity_idx);
						const Ref<Texture2D>& tex = std::get<10>(e);
						if (tex.is_valid()) {
							Renderer::canvas_item_add_texture_rect(
								ci, clipped, tex->get_rid(), false, Color(1.0f, 1.0f, 1.0f, 1.0f));
							if (is_sel) {
								UIDraw::draw_bordered_rect(ci, clipped, Color(0, 0, 0, 0),
									Color(1.0f, 1.0f, 1.0f, 1.0f), 2.0f);
							}
						} else {
							UIDraw::draw_bordered_rect(ci, clipped, std::get<4>(e),
								is_sel ? Color(1.0f, 1.0f, 1.0f, 1.0f) : Color(0.05f, 0.07f, 0.09f, 0.8f),
								is_sel ? 2.0f : 1.0f);
							if (font.is_valid() && clipped.size.x > 28.0f && clipped.size.y >= 16.0f) {
								font->draw_string(ci,
									Point2(clipped.position.x + 4.0f,
										UIDraw::centered_baseline_y(font, clipped, 11)),
									std::get<0>(e), HORIZONTAL_ALIGNMENT_CENTER, clipped.size.x - 8.0f, 11,
									Color(0.06f, 0.08f, 0.10f, 1.0f));
							}
						}
					}
				}
			}

			// Top viewport header bar & utility buttons
			Renderer::canvas_item_add_rect(ci,
				Rect2(vp.position.x + 1.0f, vp.position.y + 1.0f, vp.size.x - 2.0f, 32.0f),
				Color(0.06f, 0.08f, 0.11f, 0.82f));
			std::get<0>(data->dock_buttons[3]) = "Reset View";
			std::get<1>(data->dock_buttons[3]) =
				Rect2(vp.position.x + vp.size.x - 92.0f, vp.position.y + 4.0f, 84.0f, 24.0f);
			UIDraw::draw_button(ci, font, data->dock_buttons[3], 11);
			float right_reserve_2d = 104.0f;
			if (data->cpp_preview_active && vp.size.x > 280.0f) {
				std::get<0>(data->dock_buttons[5]) = "Focus (F)";
				std::get<1>(data->dock_buttons[5]) =
					Rect2(vp.position.x + vp.size.x - 168.0f, vp.position.y + 4.0f, 70.0f, 24.0f);
				UIDraw::draw_button(ci, font, data->dock_buttons[5], 11);
				right_reserve_2d = 180.0f;
			}
			if (font.is_valid() && vp.size.x > right_reserve_2d + 60.0f) {
				String hdr_2d = data->cpp_preview_active
					? vformat("2D C++ PREVIEW (%dx%d @ %d%%)  --  Click/drag nodes, Wheel zoom, F7 Rebuild, F5 Play",
						  (int)cam_w, (int)cam_h, (int)Math::round(z * 100.0f))
					: vformat("2D VIEWPORT (%dx%d @ %d%%)  --  Drag nodes, Wheel zoom, F5 Play",
						  (int)cam_w, (int)cam_h, (int)Math::round(z * 100.0f));
				font->draw_string(ci, Point2(vp.position.x + 12.0f, vp.position.y + 21.0f),
					hdr_2d, HORIZONTAL_ALIGNMENT_LEFT, vp.size.x - right_reserve_2d - 16.0f, 12,
					data->cpp_preview_active ? col_text : col_subtext);
			}
		}
		else if (data->view_mode == VIEW_3D) {
			if (data->cpp_preview_active && preview_tex.is_valid() && preview_root) {
				Rect2 dest_3d(vp.position.x + 1.0f, vp.position.y + 1.0f,
					MAX(2.0f, vp.size.x - 2.0f), MAX(2.0f, vp.size.y - 2.0f));
				Renderer::canvas_item_add_texture_rect(
					ci, dest_3d, preview_tex, false, Color(1, 1, 1, 1));

				Camera3D* active_cam =
					(data->use_game_cam_3d && data->game_cam_3d) ? data->game_cam_3d : data->editor_cam_3d;
				if (active_cam && data->preview_vp_size.x > 0 && data->preview_vp_size.y > 0) {
					if (!data->use_game_cam_3d) {
						// Subtle world origin triad + reference grid
						const Color gcol(0.22f, 0.28f, 0.38f, 0.34f);
						for (int g = -5; g <= 5; g++) {
							_draw_cam3d_segment(ci, active_cam, data->preview_vp_size, dest_3d, vp,
								Vector3((float)g * 2.0f, 0.0f, -10.0f),
								Vector3((float)g * 2.0f, 0.0f, 10.0f),
								g == 0 ? Color(0.28f, 0.50f, 0.90f, 0.55f) : gcol,
								g == 0 ? 1.6f : 1.0f);
							_draw_cam3d_segment(ci, active_cam, data->preview_vp_size, dest_3d, vp,
								Vector3(-10.0f, 0.0f, (float)g * 2.0f),
								Vector3(10.0f, 0.0f, (float)g * 2.0f),
								g == 0 ? Color(0.88f, 0.30f, 0.34f, 0.55f) : gcol,
								g == 0 ? 1.6f : 1.0f);
						}
					}

					// Draw collision wireframes for any 3D physics bodies without meshes (e.g. OrbitalBeacon3D)
					_draw_meshless_collision3d_gizmos(
						ci, preview_root, active_cam, data->preview_vp_size, dest_3d, vp);

					// Draw selection bounding box + local XYZ axes on the selected C++ Node3D
					if (_can_modify_selected_node()) {
						Node* sel_n = std::get<0>(data->cpp_nodes[data->selected_cpp_idx]);
						if (Node3D* sel_3d = dynamic_cast<Node3D*>(sel_n)) {
							AABB sel_box;
							if (_compute_node3d_world_aabb(sel_3d, sel_box)) {
								_draw_cam3d_aabb(ci, active_cam, data->preview_vp_size, dest_3d, vp,
									sel_box.grow(0.04f), Color(0.18f, 0.92f, 1.0f, 0.95f), 2.0f);
							}
							Transform3D sxf = sel_3d->get_global_transform();
							float ax_len = CLAMP(data->orbit_distance * 0.09f, 0.6f, 3.0f);
							_draw_cam3d_segment(ci, active_cam, data->preview_vp_size, dest_3d, vp,
								sxf.origin, sxf.origin + sxf.basis.get_column(0).normalized() * ax_len,
								Color(0.98f, 0.28f, 0.32f, 0.95f), 2.2f);
							_draw_cam3d_segment(ci, active_cam, data->preview_vp_size, dest_3d, vp,
								sxf.origin, sxf.origin + sxf.basis.get_column(1).normalized() * ax_len,
								Color(0.28f, 0.96f, 0.44f, 0.95f), 2.2f);
							_draw_cam3d_segment(ci, active_cam, data->preview_vp_size, dest_3d, vp,
								sxf.origin, sxf.origin + sxf.basis.get_column(2).normalized() * ax_len,
								Color(0.30f, 0.62f, 1.0f, 0.95f), 2.2f);
						}
					}
				}

				// Translucent header overlay bar in 3D C++ preview
				Renderer::canvas_item_add_rect(ci,
					Rect2(vp.position.x + 1.0f, vp.position.y + 1.0f, vp.size.x - 2.0f, 32.0f),
					Color(0.05f, 0.07f, 0.10f, 0.76f));
				float btn_rx = vp.position.x + vp.size.x - 8.0f;
				std::get<0>(data->dock_buttons[3]) = "Reset Orbit";
				btn_rx -= 84.0f;
				std::get<1>(data->dock_buttons[3]) = Rect2(btn_rx, vp.position.y + 4.0f, 84.0f, 24.0f);
				UIDraw::draw_button(ci, font, data->dock_buttons[3], 11);
				btn_rx -= 6.0f;

				if (vp.size.x > 300.0f) {
					std::get<0>(data->dock_buttons[5]) = "Focus (F)";
					btn_rx -= 70.0f;
					std::get<1>(data->dock_buttons[5]) = Rect2(btn_rx, vp.position.y + 4.0f, 70.0f, 24.0f);
					UIDraw::draw_button(ci, font, data->dock_buttons[5], 11);
					btn_rx -= 6.0f;
				}
				if (data->game_cam_3d && vp.size.x > 400.0f) {
					std::get<0>(data->dock_buttons[6]) =
						data->use_game_cam_3d ? "Cam: Game" : "Cam: Free";
					std::get<7>(data->dock_buttons[6]) = data->use_game_cam_3d;
					btn_rx -= 80.0f;
					std::get<1>(data->dock_buttons[6]) = Rect2(btn_rx, vp.position.y + 4.0f, 80.0f, 24.0f);
					UIDraw::draw_button(ci, font, data->dock_buttons[6], 11);
					btn_rx -= 6.0f;
				}
				if (font.is_valid() && btn_rx > vp.position.x + 80.0f) {
					font->draw_string(ci, Point2(vp.position.x + 12.0f, vp.position.y + 21.0f),
						"3D C++ PREVIEW  --  Left/Mid-Drag orbit  |  Right-Drag + WASD fly  |  Shift+Drag pan  |  Wheel zoom",
						HORIZONTAL_ALIGNMENT_LEFT, btn_rx - vp.position.x - 18.0f, 12, col_text);
				}
			} else {
				// Fallback wireframe 3D view when no compiled C++ GameModule is loaded yet
				const Color gcol(0.14f, 0.17f, 0.22f, 1.0f);
				for (int g = -5; g <= 5; g++) {
					Point2 a, b;
					if (_project_3d(Vector3((float)g, 0.0f, -5.0f), data->orbit_yaw, data->orbit_pitch,
							vp, a) &&
						_project_3d(
							Vector3((float)g, 0.0f, 5.0f), data->orbit_yaw, data->orbit_pitch, vp, b)) {
						UIDraw::draw_clipped_line(ci, vp, a, b,
							g == 0 ? Color(0.24f, 0.42f, 0.78f, 1.0f) : gcol, g == 0 ? 2.0f : 1.0f);
					}
					if (_project_3d(Vector3(-5.0f, 0.0f, (float)g), data->orbit_yaw, data->orbit_pitch,
							vp, a) &&
						_project_3d(
							Vector3(5.0f, 0.0f, (float)g), data->orbit_yaw, data->orbit_pitch, vp, b)) {
						UIDraw::draw_clipped_line(ci, vp, a, b,
							g == 0 ? Color(0.78f, 0.26f, 0.30f, 1.0f) : gcol, g == 0 ? 2.0f : 1.0f);
					}
				}
				{
					Point2 o, up;
					if (_project_3d(Vector3(0, 0, 0), data->orbit_yaw, data->orbit_pitch, vp, o) &&
						_project_3d(Vector3(0, 2.5f, 0), data->orbit_yaw, data->orbit_pitch, vp, up)) {
						UIDraw::draw_clipped_line(
							ci, vp, o, up, Color(0.25f, 0.80f, 0.45f, 1.0f), 2.0f);
					}
				}

				for (uint32_t i = 1; i < data->entities.size(); i++) {
					const SceneEntity& e = data->entities[i];
					const float cx = (std::get<2>(e).x - 240.0f) / 80.0f;
					const float cz = (std::get<2>(e).y - 200.0f) / 80.0f;
					const float hw = MAX(0.25f, std::get<3>(e).x / 180.0f);
					const float hh = MAX(0.25f, std::get<3>(e).y / 120.0f);
					Vector3 corners[8] = {
						Vector3(cx - hw, 0.0f, cz - hw),
						Vector3(cx + hw, 0.0f, cz - hw),
						Vector3(cx + hw, 0.0f, cz + hw),
						Vector3(cx - hw, 0.0f, cz + hw),
						Vector3(cx - hw, hh * 2.0f, cz - hw),
						Vector3(cx + hw, hh * 2.0f, cz - hw),
						Vector3(cx + hw, hh * 2.0f, cz + hw),
						Vector3(cx - hw, hh * 2.0f, cz + hw),
					};
					Point2 pts[8];
					bool ok = true;
					for (int c = 0; c < 8; c++) {
						if (!_project_3d(corners[c], data->orbit_yaw, data->orbit_pitch, vp, pts[c])) {
							ok = false;
							break;
						}
					}
					if (ok) {
						const int edges[12][2] = {{0, 1}, {1, 2}, {2, 3}, {3, 0}, {4, 5}, {5, 6},
							{6, 7}, {7, 4}, {0, 4}, {1, 5}, {2, 6}, {3, 7}};
						const bool is_sel = ((int)i == data->selected_entity_idx);
						Color wire_col = is_sel ? Color(1.0f, 1.0f, 1.0f, 1.0f) : std::get<4>(e);
						for (int ed = 0; ed < 12; ed++) {
							UIDraw::draw_clipped_line(ci, vp, pts[edges[ed][0]], pts[edges[ed][1]],
								wire_col, is_sel ? 2.0f : 1.4f);
						}
					}
				}

				std::get<0>(data->dock_buttons[3]) = "Reset Orbit";
				std::get<1>(data->dock_buttons[3]) =
					Rect2(vp.position.x + vp.size.x - 96.0f, vp.position.y + 8.0f, 88.0f, 26.0f);
				UIDraw::draw_button(ci, font, data->dock_buttons[3], 11);
				if (font.is_valid() && vp.size.x > 160.0f) {
					String msg = (data->build_pid != 0)
									 ? "3D VIEWPORT  --  Building C++ GameModule preview..."
									 : "3D PERSPECTIVE VIEWPORT  --  Click Build (F7) to preview C++ scene";
					font->draw_string(ci, Point2(vp.position.x + 12.0f, vp.position.y + 24.0f),
						msg, HORIZONTAL_ALIGNMENT_LEFT, vp.size.x - 120.0f, 12, col_subtext);
				}
			}
		}
		else {
			// SCRIPT / TEXT EDITOR VIEW
			Rect2 shdr(vp.position.x + 1.0f, vp.position.y + 1.0f, vp.size.x - 2.0f, 30.0f);
			Renderer::canvas_item_add_rect(ci, shdr, col_dock_hdr);
			if (font.is_valid()) {
				String fname = data->open_file_name.is_empty() ? "No file open"
															   : ("res://" + data->open_file_name);
				if (data->script_dirty) {
					fname += " *";
				}
				font->draw_string(ci,
					Point2(shdr.position.x + 12.0f, UIDraw::centered_baseline_y(font, shdr, 13)),
#if defined(MACOS_ENABLED)
					fname + "   (Cmd+Z: Undo  |  Cmd+S: Save  |  F6: Reload Lua  |  F7: Build C++  |  F5: Play)",
#else
					fname + "   (Ctrl+Z/Y: Undo/Redo  |  Ctrl+S: Save  |  F6: Reload Lua  |  F7: Build C++  |  F5: Play)",
#endif
					HORIZONTAL_ALIGNMENT_LEFT, MAX(0.0f, shdr.size.x - 24.0f), 13, col_text);
			}

			const float gutter_w = DisplayScale::script_gutter_width();
			Renderer::canvas_item_add_rect(ci,
				Rect2(vp.position.x + 1.0f, vp.position.y + 31.0f, gutter_w, vp.size.y - 32.0f),
				Color(0.08f, 0.09f, 0.12f, 1.0f));

			const float line_h = DisplayScale::script_line_height();
			const int max_vis = MAX(1, (int)((vp.size.y - 42.0f) / line_h));
			editor_draw_script_view_lines(ci, font, vp, gutter_w, line_h, data->open_file_name,
				data->script_lines, data->script_scroll_line, max_vis, data->caret_line,
				data->focus_field == FOCUS_SCRIPT_EDITOR, col_text, col_subtext);
		}
	}

	// 5. Right Column: INSPECTOR Dock
	if (std::get<8>(data->layout) && right_r.size.y > 40.0f) {
		const float ix = right_r.position.x;
		const float right_w = right_r.size.x;
		const float main_h = right_r.size.y;
		UIDraw::draw_dock_panel(ci, font, right_r,
			data->cpp_preview_active ? "INSPECTOR (C++ NODE)" : "INSPECTOR",
			col_dock, col_dock_hdr, data->cpp_preview_active ? col_accent : col_subtext,
			Math::round(30.0f * dock_sc), 10.0f);

		if (data->cpp_preview_active && _can_modify_selected_node() && right_w > 60.0f) {
			const CppNodeEntry& csel = data->cpp_nodes[data->selected_cpp_idx];
			Node* cn = std::get<0>(csel);
			float iy = body_y + Math::round(30.0f * dock_sc) + 10.0f;
			const float inner_w = right_w - 20.0f;

			if (font.is_valid()) {
				font->draw_string(ci, Point2(ix + 10.0f, iy + 12.0f * dock_sc),
					"C++ Node (" + std::get<2>(csel) + "):", HORIZONTAL_ALIGNMENT_LEFT, inner_w, dock_font,
					col_subtext);
			}
			iy += Math::round(18.0f * dock_sc);
			Rect2 name_box(ix + 10.0f, iy, inner_w, Math::round(28.0f * dock_sc));
			UIDraw::draw_bordered_rect(ci, name_box, col_vp_bg, col_border, 1.0f);
			if (font.is_valid()) {
				font->draw_string(ci,
					Point2(ix + 18.0f, UIDraw::centered_baseline_y(font, name_box, dock_val_font)),
					std::get<1>(csel), HORIZONTAL_ALIGNMENT_LEFT, inner_w - 16.0f, dock_val_font, col_text);
			}
			iy += Math::round(38.0f * dock_sc);

			auto draw_cpp_stepper = [&](const String& p_lbl, const String& p_fmt_val,
										int p_btn_neg, int p_btn_pos, const char* p_neg_txt,
										const char* p_pos_txt) {
				const float st_h = Math::round(26.0f * dock_sc);
				if (iy + st_h + 20.0f > body_y + main_h - 46.0f) {
					return;
				}
				if (font.is_valid()) {
					font->draw_string(ci, Point2(ix + 10.0f, iy + 11.0f * dock_sc), p_lbl,
						HORIZONTAL_ALIGNMENT_LEFT, inner_w, dock_font, col_subtext);
				}
				iy += Math::round(16.0f * dock_sc);
				const float step_bw = Math::round(44.0f * dock_sc);
				std::get<0>(data->inspector_buttons[p_btn_neg]) = p_neg_txt;
				std::get<0>(data->inspector_buttons[p_btn_pos]) = p_pos_txt;
				std::get<1>(data->inspector_buttons[p_btn_neg]) = Rect2(ix + 10.0f, iy, step_bw, st_h);
				std::get<1>(data->inspector_buttons[p_btn_pos]) =
					Rect2(ix + 10.0f + inner_w - step_bw, iy, step_bw, st_h);
				UIDraw::draw_button(ci, font, data->inspector_buttons[p_btn_neg], 12);
				UIDraw::draw_button(ci, font, data->inspector_buttons[p_btn_pos], 12);

				Rect2 val_r(
					ix + 10.0f + step_bw + 6.0f, iy, inner_w - step_bw * 2.0f - 12.0f, st_h);
				Renderer::canvas_item_add_rect(ci, val_r, col_vp_bg);
				if (font.is_valid() && val_r.size.x > 12.0f) {
					font->draw_string(ci,
						Point2(val_r.position.x, UIDraw::centered_baseline_y(font, val_r, dock_val_font)),
						p_fmt_val, HORIZONTAL_ALIGNMENT_CENTER, val_r.size.x, dock_val_font, col_text);
				}
				iy += st_h + 7.0f;
			};

			if (Node3D* n3 = dynamic_cast<Node3D*>(cn)) {
				Vector3 gp = n3->get_global_position();
				draw_cpp_stepper("Position X (m)", vformat("%.2f", gp.x), 0, 1, "-0.5", "+0.5");
				draw_cpp_stepper("Position Y (m)", vformat("%.2f", gp.y), 2, 3, "-0.5", "+0.5");
				draw_cpp_stepper("Position Z (m)", vformat("%.2f", gp.z), 10, 11, "-0.5", "+0.5");

				AABB box;
				if (_compute_node3d_world_aabb(n3, box) && iy + 36.0f <= body_y + main_h - 46.0f &&
					font.is_valid()) {
					Vector3 rot_deg = n3->get_rotation_degrees();
					font->draw_string(ci, Point2(ix + 10.0f, iy + 11.0f),
						vformat("Bounds: %.1f x %.1f x %.1fm", box.size.x, box.size.y, box.size.z),
						HORIZONTAL_ALIGNMENT_LEFT, inner_w, 11, col_subtext);
					iy += 16.0f;
					font->draw_string(ci, Point2(ix + 10.0f, iy + 11.0f),
						vformat("Rot (deg): %.0f, %.0f, %.0f", rot_deg.x, rot_deg.y, rot_deg.z),
						HORIZONTAL_ALIGNMENT_LEFT, inner_w, 11, col_subtext);
					iy += 18.0f;
				}
			} else if (Node2D* n2 = dynamic_cast<Node2D*>(cn)) {
				Point2 gp = n2->get_global_position();
				draw_cpp_stepper("Position X (px)", vformat("%.1f", gp.x), 0, 1, "-10", "+10");
				draw_cpp_stepper("Position Y (px)", vformat("%.1f", gp.y), 2, 3, "-10", "+10");
				if (iy + 36.0f <= body_y + main_h - 46.0f && font.is_valid()) {
					Vector2 sc = n2->get_scale();
					font->draw_string(ci, Point2(ix + 10.0f, iy + 11.0f),
						vformat("Scale: %.2f, %.2f  |  Z: %d", sc.x, sc.y, n2->get_z_index()),
						HORIZONTAL_ALIGNMENT_LEFT, inner_w, 11, col_subtext);
					iy += 18.0f;
					if (!n2->get_script_path().is_empty()) {
						font->draw_string(ci, Point2(ix + 10.0f, iy + 11.0f),
							"Script: " + n2->get_script_path(), HORIZONTAL_ALIGNMENT_LEFT, inner_w, 11,
							col_accent);
						iy += 18.0f;
					}
				}
			} else if (Control* ctrl = dynamic_cast<Control*>(cn)) {
				Rect2 gr = ctrl->get_global_rect();
				if (iy + 36.0f <= body_y + main_h - 46.0f && font.is_valid()) {
					font->draw_string(ci, Point2(ix + 10.0f, iy + 11.0f),
						vformat("Rect: (%.0f, %.0f)  %.0fx%.0f", gr.position.x, gr.position.y,
							gr.size.x, gr.size.y),
						HORIZONTAL_ALIGNMENT_LEFT, inner_w, 11, col_subtext);
					iy += 18.0f;
				}
			} else if (Timer* tmr = dynamic_cast<Timer*>(cn)) {
				if (iy + 36.0f <= body_y + main_h - 46.0f && font.is_valid()) {
					font->draw_string(ci, Point2(ix + 10.0f, iy + 11.0f),
						vformat("Wait Time: %.2fs  |  OneShot: %s", tmr->get_wait_time(),
							tmr->is_one_shot() ? "Yes" : "No"),
						HORIZONTAL_ALIGNMENT_LEFT, inner_w, 11, col_subtext);
					iy += 18.0f;
				}
			}

			// Preview Color Swatches (tints 3D material/light or 2D CanvasItem)
			if ((dynamic_cast<Node3D*>(cn) || dynamic_cast<CanvasItem*>(cn)) &&
				iy + 46.0f <= body_y + main_h - 46.0f) {
				if (font.is_valid()) {
					font->draw_string(ci, Point2(ix + 10.0f, iy + 12.0f),
						"Color (C++ Sync):", HORIZONTAL_ALIGNMENT_LEFT, inner_w, 12, col_subtext);
				}
				iy += 18.0f;
				const float sw_gap = 8.0f;
				const float sw_w =
					(inner_w - sw_gap * (data->swatches.size() - 1)) / (float)data->swatches.size();
				for (uint32_t s = 0; s < data->swatches.size(); s++) {
					Rect2 sr(ix + 10.0f + s * (sw_w + sw_gap), iy, sw_w, 24.0f);
					data->swatches[s].first.second = sr;
					bool match = std::get<4>(csel).is_equal_approx(data->swatches[s].first.first);
					UIDraw::draw_bordered_rect(ci, sr, data->swatches[s].first.first,
						match ? Color(1, 1, 1, 1)
							  : (data->swatches[s].second ? col_accent : col_border),
						match ? 2.0f : 1.0f);
				}
				iy += 32.0f;
			}

			// Bottom Inspector Actions: [Focus Node]  [Find in C++]
			const float act_y = body_y + main_h - 38.0f;
			if (act_y > iy) {
				const float half_w = (inner_w - 8.0f) * 0.5f;
				std::get<1>(data->inspector_buttons[12]) = Rect2(ix + 10.0f, act_y, half_w, 28.0f);
				std::get<1>(data->inspector_buttons[13]) =
					Rect2(ix + 10.0f + half_w + 8.0f, act_y, half_w, 28.0f);
				UIDraw::draw_button(ci, font, data->inspector_buttons[12], 12);
				UIDraw::draw_button(ci, font, data->inspector_buttons[13], 12);
			}
		} else if (_can_modify_selected_node() && right_w > 60.0f) {
			const SceneEntity& sel = data->entities[data->selected_entity_idx];
			float iy = body_y + 40.0f;
			const float inner_w = right_w - 20.0f;

			if (font.is_valid()) {
				font->draw_string(ci, Point2(ix + 10.0f, iy + 12.0f),
					"Node Name (" + std::get<1>(sel) + "):", HORIZONTAL_ALIGNMENT_LEFT, inner_w, 12,
					col_subtext);
			}
			iy += 18.0f;
			std::get<1>(data->inspector_name_field) = std::get<0>(sel);
			std::get<0>(data->inspector_name_field) = Rect2(ix + 10.0f, iy, inner_w, 30.0f);
			ui_tf_draw(data->inspector_name_field, ci, font, data->focus_field == FOCUS_NODE_NAME, 13,
				col_vp_bg, col_accent, col_border);
			iy += 42.0f;

			std::get<0>(data->inspector_buttons[0]) = "-10";
			std::get<0>(data->inspector_buttons[1]) = "+10";
			std::get<0>(data->inspector_buttons[2]) = "-10";
			std::get<0>(data->inspector_buttons[3]) = "+10";

			auto draw_prop_stepper = [&](const String& p_lbl, float p_val, int p_btn_neg,
										 int p_btn_pos) {
				if (iy + 46.0f > body_y + main_h - 48.0f) {
					return;
				}
				if (font.is_valid()) {
					font->draw_string(ci, Point2(ix + 10.0f, iy + 11.0f), p_lbl,
						HORIZONTAL_ALIGNMENT_LEFT, inner_w, 12, col_subtext);
				}
				iy += 16.0f;
				const float step_bw = 42.0f;
				std::get<1>(data->inspector_buttons[p_btn_neg]) = Rect2(ix + 10.0f, iy, step_bw, 26.0f);
				std::get<1>(data->inspector_buttons[p_btn_pos]) =
					Rect2(ix + 10.0f + inner_w - step_bw, iy, step_bw, 26.0f);
				UIDraw::draw_button(ci, font, data->inspector_buttons[p_btn_neg], 12);
				UIDraw::draw_button(ci, font, data->inspector_buttons[p_btn_pos], 12);

				Rect2 val_r(
					ix + 10.0f + step_bw + 6.0f, iy, inner_w - step_bw * 2.0f - 12.0f, 26.0f);
				Renderer::canvas_item_add_rect(ci, val_r, col_vp_bg);
				if (font.is_valid() && val_r.size.x > 12.0f) {
					font->draw_string(ci,
						Point2(val_r.position.x, UIDraw::centered_baseline_y(font, val_r, 13)),
						vformat("%.0f", p_val), HORIZONTAL_ALIGNMENT_CENTER, val_r.size.x, 13,
						col_text);
				}
				iy += 34.0f;
			};

			draw_prop_stepper("Position X", std::get<2>(sel).x, 0, 1);
			draw_prop_stepper("Position Y", std::get<2>(sel).y, 2, 3);
			draw_prop_stepper("Width", std::get<3>(sel).x, 4, 5);
			draw_prop_stepper("Height", std::get<3>(sel).y, 6, 7);

			// Color Swatches
			if (iy + 46.0f <= body_y + main_h - 48.0f) {
				if (font.is_valid()) {
					font->draw_string(ci, Point2(ix + 10.0f, iy + 12.0f),
						"Tint Color:", HORIZONTAL_ALIGNMENT_LEFT, inner_w, 12, col_subtext);
				}
				iy += 18.0f;
				const float sw_gap = 8.0f;
				const float sw_w =
					(inner_w - sw_gap * (data->swatches.size() - 1)) / (float)data->swatches.size();
				for (uint32_t s = 0; s < data->swatches.size(); s++) {
					Rect2 sr(ix + 10.0f + s * (sw_w + sw_gap), iy, sw_w, 24.0f);
					data->swatches[s].first.second = sr;
					bool match = std::get<4>(sel).is_equal_approx(data->swatches[s].first.first);
					UIDraw::draw_bordered_rect(ci, sr, data->swatches[s].first.first,
						match ? Color(1, 1, 1, 1)
							  : (data->swatches[s].second ? col_accent : col_border),
						match ? 2.0f : 1.0f);
				}
				iy += 34.0f;
			}

			// Attached Texture / Script summary in Inspector
			if ((!std::get<9>(sel).is_empty() || !std::get<11>(sel).is_empty()) &&
				iy + 36.0f <= body_y + main_h - 44.0f && font.is_valid()) {
				if (!std::get<9>(sel).is_empty()) {
					font->draw_string(ci, Point2(ix + 10.0f, iy + 11.0f),
						"Texture: " + std::get<9>(sel), HORIZONTAL_ALIGNMENT_LEFT, inner_w, 11, col_accent);
					iy += 16.0f;
				}
				if (!std::get<11>(sel).is_empty()) {
					font->draw_string(ci, Point2(ix + 10.0f, iy + 11.0f),
						"Script: " + std::get<11>(sel), HORIZONTAL_ALIGNMENT_LEFT, inner_w, 11, col_accent);
					iy += 16.0f;
				}
			}

			// Bottom Inspector Duplicate & Delete buttons
			const float act_y = body_y + main_h - 38.0f;
			if (act_y > iy) {
				const float half_w = (inner_w - 8.0f) * 0.5f;
				std::get<1>(data->inspector_buttons[8]) = Rect2(ix + 10.0f, act_y, half_w, 28.0f);
				std::get<1>(data->inspector_buttons[9]) =
					Rect2(ix + 10.0f + half_w + 8.0f, act_y, half_w, 28.0f);
				UIDraw::draw_button(ci, font, data->inspector_buttons[8], 12);
				UIDraw::draw_button(ci, font, data->inspector_buttons[9], 12);
			}
		}
	}

	// 6. Bottom OUTPUT / CONSOLE Panel
	if (std::get<9>(data->layout)) {
		const float out_hdr_h = Math::round(26.0f * dock_sc);
		const float clr_bh = Math::round(20.0f * dock_sc);
		UIDraw::draw_dock_panel(ci, font, bottom_r,
			"OUTPUT   --   Shortcuts: Ctrl+S Save  |  F5 Play  |  Ctrl +/- UI Scale  |  Arrows Nudge", col_dock,
			col_dock_hdr, col_subtext, out_hdr_h, 80.0f * dock_sc);
		std::get<1>(data->dock_buttons[4]) = Rect2(
			bottom_r.position.x + bottom_r.size.x - Math::round(64.0f * dock_sc),
			bottom_r.position.y + (out_hdr_h - clr_bh) * 0.5f,
			Math::round(56.0f * dock_sc), clr_bh);
		UIDraw::draw_button(ci, font, data->dock_buttons[4], 11);

		if (font.is_valid()) {
			const float line_h = Math::round(18.0f * dock_sc);
			const int max_lines = MAX(1, (int)((bottom_r.size.y - out_hdr_h - 6.0f) / line_h));
			const int start_idx = MAX(0, (int)data->logs.size() - max_lines);
			float ly = bottom_r.position.y + out_hdr_h + 4.0f;
			for (int i = start_idx; i < data->logs.size(); i++) {
				Rect2 lr(bottom_r.position.x + 10.0f, ly, bottom_r.size.x - 20.0f, line_h);
				font->draw_string(ci,
					Point2(lr.position.x, UIDraw::centered_baseline_y(font, lr, dock_font)),
					"> " + data->logs[i], HORIZONTAL_ALIGNMENT_LEFT, lr.size.x, dock_font, col_text);
				ly += line_h;
			}
		}
	}

	// 7. Project Settings Modal Overlay (edits project.vltr)
	ui_buttons_clear_rects(data->ps_buttons);
	std::get<0>(data->ps_name_field) = Rect2();
	std::get<0>(data->ps_main_scene_field) = Rect2();

	if (data->show_project_settings) {
		Renderer::canvas_item_add_rect(ci, Rect2(0, 0, W, H), Color(0.02f, 0.03f, 0.04f, 0.72f));

		const float mw = MIN(520.0f, W - 40.0f);
		const float mh = MIN(470.0f, H - 40.0f);
		const float mx = Math::floor((W - mw) * 0.5f);
		const float my = Math::floor((H - mh) * 0.5f);
		Rect2 modal_r(mx, my, mw, mh);

		UIDraw::draw_bordered_rect(ci, modal_r, col_dock, col_accent, 2.0f);
		Rect2 mhdr(mx + 2.0f, my + 2.0f, mw - 4.0f, 36.0f);
		Renderer::canvas_item_add_rect(ci, mhdr, col_dock_hdr);
		if (font.is_valid()) {
			font->draw_string(ci,
				Point2(mx + 16.0f, UIDraw::centered_baseline_y(font, mhdr, 14)),
				"PROJECT SETTINGS  (project.vltr)", HORIZONTAL_ALIGNMENT_LEFT, mw - 32.0f, 14,
				col_text);
		}

		float cy = my + 50.0f;
		const float inner_x = mx + 18.0f;
		const float inner_w = mw - 36.0f;

		if (font.is_valid()) {
			font->draw_string(ci, Point2(inner_x, cy + 12.0f), "Project Name:",
				HORIZONTAL_ALIGNMENT_LEFT, inner_w, 12, col_subtext);
		}
		cy += 18.0f;
		std::get<0>(data->ps_name_field) = Rect2(inner_x, cy, inner_w, 30.0f);
		ui_tf_draw(data->ps_name_field, ci, font, data->focus_field == FOCUS_PS_NAME, 13, col_vp_bg,
			col_accent, col_border);
		cy += 40.0f;

		if (font.is_valid()) {
			font->draw_string(ci, Point2(inner_x, cy + 12.0f), "Main Scene:",
				HORIZONTAL_ALIGNMENT_LEFT, inner_w, 12, col_subtext);
		}
		cy += 18.0f;
		std::get<0>(data->ps_main_scene_field) = Rect2(inner_x, cy, inner_w, 30.0f);
		ui_tf_draw(data->ps_main_scene_field, ci, font, data->focus_field == FOCUS_PS_MAIN_SCENE, 13,
			col_vp_bg, col_accent, col_border);
		cy += 42.0f;

		auto draw_modal_stepper = [&](const String& p_lbl, uint32_t p_val, int p_dec, int p_inc) {
			if (font.is_valid()) {
				font->draw_string(ci, Point2(inner_x, cy + 18.0f), p_lbl,
					HORIZONTAL_ALIGNMENT_LEFT, inner_w * 0.45f, 13, col_text);
			}
			const float bw = 48.0f;
			const float val_w = 78.0f;
			const float right_edge = inner_x + inner_w;
			std::get<1>(data->ps_buttons[p_inc]) = Rect2(right_edge - bw, cy, bw, 28.0f);
			Rect2 vr(right_edge - bw - 6.0f - val_w, cy, val_w, 28.0f);
			std::get<1>(data->ps_buttons[p_dec]) = Rect2(vr.position.x - 6.0f - bw, cy, bw, 28.0f);

			UIDraw::draw_button(ci, font, data->ps_buttons[p_dec], 12);
			Renderer::canvas_item_add_rect(ci, vr, col_vp_bg);
			if (font.is_valid()) {
				font->draw_string(ci, Point2(vr.position.x, UIDraw::centered_baseline_y(font, vr, 13)),
					itos((int64_t)p_val), HORIZONTAL_ALIGNMENT_CENTER, vr.size.x, 13, col_text);
			}
			UIDraw::draw_button(ci, font, data->ps_buttons[p_inc], 12);
			cy += 36.0f;
		};

		draw_modal_stepper("Window Width", data->ps_draft.config.window_width, 0, 1);
		draw_modal_stepper("Window Height", data->ps_draft.config.window_height, 2, 3);
		draw_modal_stepper(
			"Physics Ticks / Sec", data->ps_draft.config.physics_ticks_per_second, 4, 5);

		cy += 4.0f;
		const uint32_t fl = data->ps_draft.header.flags;
		std::get<0>(data->ps_buttons[6]) = (fl & PROJECT_FLAG_VSYNC) ? "VSync: ON" : "VSync: OFF";
		std::get<0>(data->ps_buttons[7]) =
			(fl & PROJECT_FLAG_RESIZABLE) ? "Resizable: ON" : "Resizable: OFF";
		std::get<0>(data->ps_buttons[8]) =
			(fl & PROJECT_FLAG_BORDERLESS) ? "Borderless: ON" : "Borderless: OFF";
		std::get<0>(data->ps_buttons[9]) = (fl & PROJECT_FLAG_USE_3D) ? "3D Mode: ON" : "3D Mode: OFF";

		const float half_w = (inner_w - 10.0f) * 0.5f;
		std::get<1>(data->ps_buttons[6]) = Rect2(inner_x, cy, half_w, 30.0f);
		std::get<1>(data->ps_buttons[7]) = Rect2(inner_x + half_w + 10.0f, cy, half_w, 30.0f);
		UIDraw::draw_button(ci, font, data->ps_buttons[6], 12);
		UIDraw::draw_button(ci, font, data->ps_buttons[7], 12);
		cy += 38.0f;

		std::get<1>(data->ps_buttons[8]) = Rect2(inner_x, cy, half_w, 30.0f);
		std::get<1>(data->ps_buttons[9]) = Rect2(inner_x + half_w + 10.0f, cy, half_w, 30.0f);
		UIDraw::draw_button(ci, font, data->ps_buttons[8], 12);
		UIDraw::draw_button(ci, font, data->ps_buttons[9], 12);

		// Footer Cancel & Save buttons
		const float fy = my + mh - 44.0f;
		std::get<1>(data->ps_buttons[11]) = Rect2(inner_x + inner_w - 122.0f, fy, 122.0f, 30.0f);
		std::get<1>(data->ps_buttons[10]) =
			Rect2(std::get<1>(data->ps_buttons[11]).position.x - 94.0f, fy, 86.0f, 30.0f);
		UIDraw::draw_button(ci, font, data->ps_buttons[10], 12);
		UIDraw::draw_button(ci, font, data->ps_buttons[11], 12);
	}

	DisplayScale::draw_modal(ci, font, Size2(W, H));
}

void EditorUI::finalize()
{
	if (!data) {
		return;
	}
	if (data->live_scenetree_active) {
		data->launched_directly_to_play = false;
		stop_play();
	}
	teardown_cpp_preview();
	editor_fs_reset();
	LuaScripting::set_log_callback(nullptr);
	ui_ctx_teardown(data->ui, &EditorUI::handle_input_event);
	memdelete(data);
	data = nullptr;
	_initialized = false;
}

void EditorUI::_back_to_project_list()
{
	if (data) {
		data->pending_return_to_pm = true;
	}
}

void EditorUI::_switch_view_2d()
{
	if (data) {
		data->view_mode = VIEW_2D;
		data->focus_field = FOCUS_NONE;
		std::get<8>(data->ui) = true;
	}
}

void EditorUI::_switch_view_3d()
{
	if (data) {
		data->view_mode = VIEW_3D;
		data->focus_field = FOCUS_NONE;
		std::get<8>(data->ui) = true;
	}
}

void EditorUI::_switch_view_script()
{
	if (data) {
		data->view_mode = VIEW_SCRIPT;
		std::get<8>(data->ui) = true;
	}
}

void EditorUI::_add_node()
{
	if (!data) {
		return;
	}
	SceneEntity ent = make_scene_entity();
	std::get<0>(ent) = vformat("Sprite2D_%d", data->next_entity_serial++);
	std::get<1>(ent) = "Sprite2D";
	float offset = 36.0f * ((data->entities.size() % 5));
	std::get<2>(ent) = Vector2(140.0f + offset, 120.0f + offset);
	std::get<3>(ent) = Size2(88.0f, 72.0f);
	std::get<4>(ent) = data->swatches[data->entities.size() % data->swatches.size()].first.first;
	std::get<6>(ent) = Vector2(120.0f + offset, -110.0f);
	data->entities.push_back(ent);
	data->selected_entity_idx = (int)data->entities.size() - 1;
	data->scene_dirty = true;
	add_log("Added node: " + std::get<0>(ent));
}

void EditorUI::_save_all()
{
	if (!data) {
		return;
	}
	save_scene();
	bool saved_cpp = false;
	bool saved_lua = false;
	if (!data->open_file_path.is_empty() && data->script_dirty) {
		String low = data->open_file_path.to_lower();
		saved_cpp = _is_native_module_source_name(low) || low.ends_with(".h") || low.ends_with(".hpp");
		saved_lua = low.ends_with(".lua");
		save_open_text_file();
	}
	if (saved_cpp && data->build_pid == 0 && _is_project_cpp_build_stale(data->project_path)) {
		_build_game();
	} else if (saved_lua) {
		refresh_cpp_preview(false);
	}
}

void EditorUI::_build_game()
{
	if (!data || data->playing) {
		return;
	}
	if (data->build_pid != 0) {
		add_log("A build is already running.");
		return;
	}
	if (!data->open_file_path.is_empty() && data->script_dirty) {
		save_open_text_file();
	}
	if (data->scene_dirty) {
		save_scene();
	}

#if defined(WINDOWS_ENABLED)
	teardown_cpp_preview();
#endif

	String err_msg;
	ProcessID pid = 0;
	String log_path;
	if (!_start_project_build_process(
			data->project_path, data->project_name, &pid, &log_path, &err_msg)) {
		add_log("Build launch error: " + err_msg);
		return;
	}

	data->build_pid = pid;
	data->build_log_path = log_path;
	data->build_log_offset = 0;
	data->build_start_msec = OS::get_ticks_msec();
	add_log(String("Running res://") + _primary_build_script_name() + " ...");
	std::get<8>(data->ui) = true;
}

void EditorUI::_toggle_play()
{
	if (!data) {
		return;
	}
	if (data->playing) {
		stop_play();
	}
	else {
		start_play();
	}
}

void EditorUI::_stop_and_edit()
{
	if (!data) {
		return;
	}
	data->launched_directly_to_play = false;
	stop_play();
}

void EditorUI::_reset_simulation()
{
	if (!data) {
		return;
	}
	data->play_time = 0.0;
	for (uint32_t i = 0; i < data->entities.size(); i++) {
		std::get<5>(data->entities[i]) = std::get<2>(data->entities[i]);
	}
	std::get<8>(data->ui) = true;
}

void EditorUI::_reset_camera_view()
{
	if (!data) {
		return;
	}
	data->pan_2d = Vector2();
	data->zoom_2d_auto = true;
	data->use_game_cam_3d = false;
	if (data->cpp_preview_active) {
		data->orbit_target_3d = data->default_orbit_target_3d;
		data->orbit_distance = data->default_orbit_distance;
		data->orbit_yaw = data->default_orbit_yaw;
		data->orbit_pitch = data->default_orbit_pitch;
	} else {
		data->orbit_yaw = 0.65f;
		data->orbit_pitch = 0.42f;
	}
	std::get<8>(data->ui) = true;
	add_log("Reset viewport camera.");
}

void EditorUI::_focus_selected_node()
{
	if (!data || !_can_modify_selected_node()) {
		return;
	}
	if (data->cpp_preview_active) {
		Node* cn = std::get<0>(data->cpp_nodes[data->selected_cpp_idx]);
		if (Node3D* n3 = dynamic_cast<Node3D*>(cn)) {
			AABB box;
			if (_compute_node3d_world_aabb(n3, box)) {
				data->orbit_target_3d = box.get_center();
				float radius = MAX(0.8f, box.get_longest_axis_size());
				data->orbit_distance = CLAMP(radius * 1.65f, 3.0f, 160.0f);
			} else {
				data->orbit_target_3d = n3->get_global_position();
			}
			data->use_game_cam_3d = false;
			if (data->view_mode != VIEW_3D) {
				data->view_mode = VIEW_3D;
			}
			std::get<8>(data->ui) = true;
			return;
		}
		if (dynamic_cast<Node2D*>(cn) || dynamic_cast<Control*>(cn)) {
			const Size2 canvas_sz(
				MAX(320.0f, (float)data->project_data.config.window_width),
				MAX(240.0f, (float)data->project_data.config.window_height));
			Rect2 local_r;
			if (_compute_node2d_world_rect(cn, canvas_sz, local_r)) {
				if (data->view_mode != VIEW_2D) {
					data->view_mode = VIEW_2D;
				}
				const float z = MAX(0.15f, data->zoom_2d);
				Point2 center = local_r.get_center();
				data->pan_2d = (data->center_viewport_rect.size * 0.5f) - Vector2(20.0f, 36.0f) - center * z;
				std::get<8>(data->ui) = true;
			}
			return;
		}
	}
}

void EditorUI::_toggle_preview_camera_mode()
{
	if (!data || !data->cpp_preview_active || !data->game_cam_3d) {
		return;
	}
	data->use_game_cam_3d = !data->use_game_cam_3d;
	add_log(data->use_game_cam_3d
				? "3D Viewport: Switched to C++ Game Camera3D view."
				: "3D Viewport: Switched to Free Editor Orbit Camera.");
	std::get<8>(data->ui) = true;
}

void EditorUI::_reload_cpp_preview()
{
	if (!data || data->playing) {
		return;
	}
	if (_is_project_cpp_build_stale(data->project_path) && data->build_pid == 0) {
		_build_game();
		return;
	}
	if (refresh_cpp_preview(false)) {
		add_log(vformat("Reloaded live C++ preview (%d nodes).", (int)data->cpp_nodes.size()));
	} else if (_project_has_cpp_sources(data->project_path) && data->build_pid == 0) {
		_build_game();
	}
}

void EditorUI::_find_selected_in_cpp()
{
	if (!data || !data->cpp_preview_active || !_can_modify_selected_node()) {
		return;
	}
	const CppNodeEntry& csel = data->cpp_nodes[data->selected_cpp_idx];
	const String node_nm = std::get<1>(csel);
	const String type_nm = std::get<2>(csel);

	String best_file;
	int best_line = -1;
	if (editor_find_node_in_project_sources(
			data->project_path, data->open_file_path, node_nm, type_nm, best_file, best_line)) {
		if (data->open_file_path != best_file || !data->script_dirty) {
			open_text_file(best_file);
		}
		data->view_mode = VIEW_SCRIPT;
		data->focus_field = FOCUS_SCRIPT_EDITOR;
		editor_script_set_caret(data->script_lines, data->caret_line, best_line, 0);
		data->script_scroll_line = MAX(0, data->caret_line - 6);
		add_log(vformat("Jumped to '%s' in res://%s:%d", node_nm, best_file.get_file(), best_line + 1));
		std::get<8>(data->ui) = true;
	} else {
		add_log("Could not find '" + node_nm + "' in project Lua/C++ sources.");
	}
}

void EditorUI::_refresh_files()
{
	if (!data) {
		return;
	}
	scan_project_files();
	add_log(vformat("Refreshed res:// (%d items)", data->files.size()));
}

void EditorUI::_new_script_file()
{
	if (!data || data->project_path.is_empty()) {
		return;
	}
	String path;
	bool is_entry = false;
	const bool use_3d = ((data->project_data.header.flags & PROJECT_FLAG_USE_3D) != 0) ||
						data->view_mode == VIEW_3D || data->cpp_has_3d_content;
	if (!editor_create_lua_prototype_script(data->project_path, data->project_name, use_3d, path, is_entry)) {
		return;
	}
	if (!is_entry && !data->cpp_preview_active && data->selected_entity_idx > 0 &&
		data->selected_entity_idx < (int)data->entities.size()) {
		std::get<11>(data->entities[data->selected_entity_idx]) = "res://" + path.get_file();
		data->scene_dirty = true;
	}
	scan_project_files();
	open_text_file(path);
	_switch_view_script();
	if (is_entry) {
		refresh_cpp_preview(data->cpp_nodes.is_empty());
	}
	add_log("Created Lua prototype script: res://" + path.get_file() + " (F5 Play, Ctrl+S / F6 Hot-Reload)");
}

void EditorUI::_clear_output()
{
	if (data) {
		data->logs.clear();
		std::get<8>(data->ui) = true;
	}
}

void EditorUI::_duplicate_selected_node()
{
	if (!_can_delete_selected_node()) {
		return;
	}
	SceneEntity copy = data->entities[data->selected_entity_idx];
	std::get<0>(copy) = vformat("%s_%d", std::get<0>(copy), data->next_entity_serial++);
	std::get<2>(copy) += Vector2(24.0f, 24.0f);
	data->entities.push_back(copy);
	data->selected_entity_idx = (int)data->entities.size() - 1;
	data->scene_dirty = true;
	add_log("Duplicated node as " + std::get<0>(copy));
}

void EditorUI::_delete_selected_node()
{
	if (!_can_delete_selected_node()) {
		return;
	}
	String removed = std::get<0>(data->entities[data->selected_entity_idx]);
	data->entities.remove_at(data->selected_entity_idx);
	data->selected_entity_idx = MIN(data->selected_entity_idx, (int)data->entities.size() - 1);
	data->scene_dirty = true;
	add_log("Removed node: " + removed);
}

static void _nudge_selected_editor_node_pos(
	const Vector3& p_delta_3d, const Vector2& p_delta_2d, bool p_allow_entity_2d)
{
	if (!EditorUI::_can_modify_selected_node()) {
		return;
	}
	EditorUI::Data* d = EditorUI::data;
	if (d->cpp_preview_active) {
		Node* cn = std::get<0>(d->cpp_nodes[d->selected_cpp_idx]);
		if (Node3D* n3 = dynamic_cast<Node3D*>(cn)) {
			Vector3 old_loc = n3->get_position();
			Vector3 old_glob = n3->get_global_position();
			n3->set_global_position(old_glob + p_delta_3d);
			Vector3 new_loc = n3->get_position();
			Vector3 new_glob = n3->get_global_position();
			EditorUI::sync_cpp_selected_node_position(
				n3, true, old_loc, new_loc, old_glob, new_glob);
			std::get<8>(d->ui) = true;
		} else if (p_allow_entity_2d) {
			if (Node2D* n2 = dynamic_cast<Node2D*>(cn)) {
				Point2 old_loc = n2->get_position();
				Point2 old_glob = n2->get_global_position();
				n2->set_global_position(old_glob + p_delta_2d);
				n2->queue_redraw();
				Point2 new_loc = n2->get_position();
				Point2 new_glob = n2->get_global_position();
				EditorUI::sync_cpp_selected_node_position(n2, false,
					Vector3(old_loc.x, old_loc.y, 0.0f), Vector3(new_loc.x, new_loc.y, 0.0f),
					Vector3(old_glob.x, old_glob.y, 0.0f), Vector3(new_glob.x, new_glob.y, 0.0f));
				std::get<8>(d->ui) = true;
			}
		}
	} else if (p_allow_entity_2d) {
		std::get<2>(d->entities[d->selected_entity_idx]) += p_delta_2d;
		d->scene_dirty = true;
		std::get<8>(d->ui) = true;
	}
}

void EditorUI::_nudge_pos_x_neg()
{
	_nudge_selected_editor_node_pos(Vector3(-0.5f, 0.0f, 0.0f), Vector2(-10.0f, 0.0f), true);
}

void EditorUI::_nudge_pos_x_pos()
{
	_nudge_selected_editor_node_pos(Vector3(0.5f, 0.0f, 0.0f), Vector2(10.0f, 0.0f), true);
}

void EditorUI::_nudge_pos_y_neg()
{
	_nudge_selected_editor_node_pos(Vector3(0.0f, -0.5f, 0.0f), Vector2(0.0f, -10.0f), true);
}

void EditorUI::_nudge_pos_y_pos()
{
	_nudge_selected_editor_node_pos(Vector3(0.0f, 0.5f, 0.0f), Vector2(0.0f, 10.0f), true);
}

void EditorUI::_nudge_pos_z_neg()
{
	_nudge_selected_editor_node_pos(Vector3(0.0f, 0.0f, -0.5f), Vector2(), false);
}

void EditorUI::_nudge_pos_z_pos()
{
	_nudge_selected_editor_node_pos(Vector3(0.0f, 0.0f, 0.5f), Vector2(), false);
}

void EditorUI::_nudge_size_w_neg()
{
	if (_can_modify_selected_node()) {
		SceneEntity& e = data->entities[data->selected_entity_idx];
		std::get<3>(e).x = MAX(16.0f, std::get<3>(e).x - 10.0f);
		data->scene_dirty = true;
		std::get<8>(data->ui) = true;
	}
}

void EditorUI::_nudge_size_w_pos()
{
	if (_can_modify_selected_node()) {
		std::get<3>(data->entities[data->selected_entity_idx]).x += 10.0f;
		data->scene_dirty = true;
		std::get<8>(data->ui) = true;
	}
}

void EditorUI::_nudge_size_h_neg()
{
	if (_can_modify_selected_node()) {
		SceneEntity& e = data->entities[data->selected_entity_idx];
		std::get<3>(e).y = MAX(16.0f, std::get<3>(e).y - 10.0f);
		data->scene_dirty = true;
		std::get<8>(data->ui) = true;
	}
}

void EditorUI::_nudge_size_h_pos()
{
	if (_can_modify_selected_node()) {
		std::get<3>(data->entities[data->selected_entity_idx]).y += 10.0f;
		data->scene_dirty = true;
		std::get<8>(data->ui) = true;
	}
}

void EditorUI::_open_display_scale_modal()
{
	if (!data) {
		return;
	}
	data->show_project_settings = false;
	data->focus_field = FOCUS_NONE;
	DisplayScale::set_modal_open(!DisplayScale::is_modal_open());
	std::get<8>(data->ui) = true;
}

void EditorUI::_open_project_settings()
{
	if (!data) {
		return;
	}
	data->ps_draft = data->project_data;
	ui_tf_set_text(data->ps_name_field, String::utf8(data->ps_draft.config.project_name));
	ui_tf_set_text(data->ps_main_scene_field, String::utf8(data->ps_draft.config.main_scene));
	data->show_project_settings = true;
	data->focus_field = FOCUS_PS_NAME;
	std::get<8>(data->ui) = true;
}

void EditorUI::_close_project_settings()
{
	if (!data) {
		return;
	}
	data->show_project_settings = false;
	data->focus_field = FOCUS_NONE;
	std::get<8>(data->ui) = true;
}

void EditorUI::_save_project_settings()
{
	if (!data) {
		return;
	}
	String new_name = std::get<1>(data->ps_name_field).strip_edges();
	if (new_name.is_empty()) {
		new_name = "Voltaire Project";
	}
	String new_scene = std::get<1>(data->ps_main_scene_field).strip_edges();
	if (new_scene.is_empty()) {
		new_scene = "res://main.vscn";
	}

	vltr_copy_cstr(data->ps_draft.config.project_name, sizeof(data->ps_draft.config.project_name),
		new_name.utf8().get_data());
	vltr_copy_cstr(data->ps_draft.config.main_scene, sizeof(data->ps_draft.config.main_scene),
		new_scene.utf8().get_data());

	data->project_data = data->ps_draft;
	data->project_name = new_name;

	String proj_path = data->project_path.path_join("project.vltr");
	Ref<FileAccess> fa = FileAccess::open(proj_path, FileAccess::WRITE);
	if (fa.is_valid()) {
		fa->store_buffer((const uint8_t*)&data->project_data, sizeof(VoltaireProjectFile));
		fa->close();
		scan_project_files();
		add_log(vformat("Saved project.vltr (%s, %dx%d)", data->project_name,
			data->project_data.config.window_width, data->project_data.config.window_height));
	}
	else {
		add_log("ERROR: Failed to write " + proj_path);
	}

	if (DisplayServer::is_initialized()) {
		DisplayServer::window_set_title(
			data->project_name + " - Voltaire Editor", DisplayServerEnums::MAIN_WINDOW_ID);
	}

	data->show_project_settings = false;
	data->focus_field = FOCUS_NONE;
	std::get<8>(data->ui) = true;
}

void EditorUI::_ps_width_dec()
{
	if (data) {
		data->ps_draft.config.window_width = MAX(320u,
			data->ps_draft.config.window_width > 80u ? data->ps_draft.config.window_width - 80u
													: 320u);
		std::get<8>(data->ui) = true;
	}
}

void EditorUI::_ps_width_inc()
{
	if (data) {
		data->ps_draft.config.window_width = MIN(7680u, data->ps_draft.config.window_width + 80u);
		std::get<8>(data->ui) = true;
	}
}

void EditorUI::_ps_height_dec()
{
	if (data) {
		data->ps_draft.config.window_height = MAX(240u,
			data->ps_draft.config.window_height > 45u ? data->ps_draft.config.window_height - 45u
													 : 240u);
		std::get<8>(data->ui) = true;
	}
}

void EditorUI::_ps_height_inc()
{
	if (data) {
		data->ps_draft.config.window_height = MIN(4320u, data->ps_draft.config.window_height + 45u);
		std::get<8>(data->ui) = true;
	}
}

void EditorUI::_ps_ticks_dec()
{
	if (data) {
		data->ps_draft.config.physics_ticks_per_second =
			MAX(10u, data->ps_draft.config.physics_ticks_per_second > 10u
						 ? data->ps_draft.config.physics_ticks_per_second - 10u
						 : 10u);
		std::get<8>(data->ui) = true;
	}
}

void EditorUI::_ps_ticks_inc()
{
	if (data) {
		data->ps_draft.config.physics_ticks_per_second =
			MIN(240u, data->ps_draft.config.physics_ticks_per_second + 10u);
		std::get<8>(data->ui) = true;
	}
}

void EditorUI::_ps_toggle_vsync()
{
	if (data) {
		data->ps_draft.header.flags ^= PROJECT_FLAG_VSYNC;
		std::get<8>(data->ui) = true;
	}
}

void EditorUI::_ps_toggle_resizable()
{
	if (data) {
		data->ps_draft.header.flags ^= PROJECT_FLAG_RESIZABLE;
		std::get<8>(data->ui) = true;
	}
}

void EditorUI::_ps_toggle_borderless()
{
	if (data) {
		data->ps_draft.header.flags ^= PROJECT_FLAG_BORDERLESS;
		std::get<8>(data->ui) = true;
	}
}

void EditorUI::_ps_toggle_use_3d()
{
	if (data) {
		data->ps_draft.header.flags ^= PROJECT_FLAG_USE_3D;
		std::get<8>(data->ui) = true;
	}
}

#include "servers/display/display_server.h"

void ui_tf_draw(const UITextField& p_tf, RID p_ci, const Ref<Font>& p_font, bool p_focused, int p_font_size,
	const Color& p_bg, const Color& p_accent, const Color& p_border, float p_right_reserve)
{
	UIDraw::draw_bordered_rect(
		p_ci, std::get<0>(p_tf), p_bg, p_focused ? p_accent : p_border, p_focused ? 2.0f : 1.0f);

	const float max_w = std::get<0>(p_tf).size.x - 20.0f - p_right_reserve;
	if (p_font.is_null() || max_w <= 12.0f) {
		return;
	}

	const float text_x = std::get<0>(p_tf).position.x + 10.0f;
	const float base_y = UIDraw::centered_baseline_y(p_font, std::get<0>(p_tf), p_font_size);

	if (std::get<1>(p_tf).is_empty()) {
		if (!std::get<2>(p_tf).is_empty()) {
			p_font->draw_string(p_ci, Point2(text_x, base_y), std::get<2>(p_tf),
				HORIZONTAL_ALIGNMENT_LEFT, max_w, p_font_size, Color(0.58f, 0.64f, 0.72f, 1.0f));
		}
		if (p_focused) {
			float caret_h = MAX(12.0f, std::get<0>(p_tf).size.y - 14.0f);
			float caret_y = std::get<0>(p_tf).position.y + (std::get<0>(p_tf).size.y - caret_h) * 0.5f;
			Renderer::canvas_item_add_rect(p_ci, Rect2(text_x, caret_y, 2.0f, caret_h), p_accent);
		}
		return;
	}

	int len = std::get<1>(p_tf).length();
	int cur = CLAMP(std::get<3>(p_tf), 0, len);
	int anc = CLAMP(std::get<4>(p_tf), 0, len);

	auto prefix_w = [&](int idx) -> float {
		if (idx <= 0) {
			return 0.0f;
		}
		return p_font
			->get_string_size(std::get<1>(p_tf).substr(0, idx), HORIZONTAL_ALIGNMENT_LEFT, -1, p_font_size)
			.x;
	};

	float cur_px = prefix_w(cur);
	float sx = std::get<5>(p_tf);
	if (cur_px - sx > max_w - 4.0f) {
		sx = cur_px - max_w + 4.0f;
	}
	else if (cur_px - sx < 0.0f) {
		sx = cur_px;
	}
	std::get<5>(const_cast<UITextField&>(p_tf)) = MAX(0.0f, sx);

	// Find visible character slice [vis_start, vis_end) that fits inside max_w
	int vis_start = 0;
	while (vis_start < len && prefix_w(vis_start + 1) <= sx) {
		vis_start++;
	}
	float start_px = prefix_w(vis_start);
	int vis_end = vis_start;
	while (vis_end < len && (prefix_w(vis_end + 1) - start_px) <= max_w) {
		vis_end++;
	}

	const float caret_h = MAX(12.0f, std::get<0>(p_tf).size.y - 12.0f);
	const float caret_y = std::get<0>(p_tf).position.y + (std::get<0>(p_tf).size.y - caret_h) * 0.5f;

	// Draw selection highlight rectangle
	if (p_focused && cur != anc) {
		int sel_a = CLAMP(MIN(cur, anc), vis_start, vis_end);
		int sel_b = CLAMP(MAX(cur, anc), vis_start, vis_end);
		if (sel_b > sel_a) {
			float x0 = text_x + (prefix_w(sel_a) - start_px);
			float x1 = text_x + (prefix_w(sel_b) - start_px);
			Renderer::canvas_item_add_rect(p_ci, Rect2(x0, caret_y, x1 - x0, caret_h),
				Color(p_accent.r, p_accent.g, p_accent.b, 0.32f));
		}
	}

	// Draw visible std::get<1>(p_tf) slice
	String vis_str = std::get<1>(p_tf).substr(vis_start, vis_end - vis_start);
	p_font->draw_string(p_ci, Point2(text_x, base_y), vis_str, HORIZONTAL_ALIGNMENT_LEFT, max_w,
		p_font_size, Color(0.92f, 0.94f, 0.96f, 1.0f));

	// Draw vertical caret bar
	if (p_focused) {
		float caret_x = text_x + CLAMP(cur_px - start_px, 0.0f, max_w);
		Renderer::canvas_item_add_rect(p_ci, Rect2(caret_x, caret_y, 2.0f, caret_h), p_accent);
	}
}

void ui_ctx_initialize(
	UIContext& r_ui, RID p_viewport_rid, Size2i p_size, Size2i p_default_size, Input::EventDispatchFunc p_handler)
{
	std::get<3>(r_ui) = (p_size.x > 0 && p_size.y > 0) ? p_size : p_default_size;

	if (p_viewport_rid.is_valid()) {
		std::get<0>(r_ui) = p_viewport_rid;
		std::get<7>(r_ui) = false;
	}
	else {
		std::get<0>(r_ui) = Renderer::viewport_create();
		std::get<7>(r_ui) = true;
	}

	std::get<1>(r_ui) = Renderer::canvas_create();
	Renderer::viewport_attach_canvas(std::get<0>(r_ui), std::get<1>(r_ui));
	Renderer::viewport_set_size(std::get<0>(r_ui), std::get<3>(r_ui).x, std::get<3>(r_ui).y);
	Renderer::viewport_set_active(std::get<0>(r_ui), true);
	Renderer::viewport_set_update_mode(std::get<0>(r_ui), RSE::VIEWPORT_UPDATE_ALWAYS);
	Renderer::viewport_attach_to_screen(std::get<0>(r_ui), Rect2(0, 0, std::get<3>(r_ui).x, std::get<3>(r_ui).y),
		DisplayServerEnums::MAIN_WINDOW_ID);

	std::get<2>(r_ui) = Renderer::canvas_item_create();
	Renderer::canvas_item_set_parent(std::get<2>(r_ui), std::get<1>(r_ui));
	Renderer::canvas_item_set_visible(std::get<2>(r_ui), true);

	if (ThemeDB::is_initialized()) {
		std::get<5>(r_ui) = ThemeDB::get_fallback_font();
	}

	if (p_handler && Input::is_initialized() && Input::data) {
		std::get<6>(r_ui) = Input::data->event_dispatch_function;
		Input::set_event_dispatch_function(p_handler);
	}

	std::get<8>(r_ui) = true;
}

void ui_ctx_teardown(UIContext& r_ui, Input::EventDispatchFunc p_handler)
{
	if (p_handler && Input::is_initialized() && Input::data &&
		Input::data->event_dispatch_function == p_handler) {
		Input::set_event_dispatch_function(std::get<6>(r_ui));
	}
	std::get<6>(r_ui) = nullptr;

	if (std::get<2>(r_ui).is_valid()) {
		Renderer::free_rid(std::get<2>(r_ui));
		std::get<2>(r_ui) = RID();
	}
	if (std::get<1>(r_ui).is_valid()) {
		Renderer::free_rid(std::get<1>(r_ui));
		std::get<1>(r_ui) = RID();
	}
	if (std::get<7>(r_ui) && std::get<0>(r_ui).is_valid()) {
		Renderer::free_rid(std::get<0>(r_ui));
		std::get<0>(r_ui) = RID();
	}
	std::get<7>(r_ui) = false;
}

void ui_ctx_forward_input(const UIContext& p_ui, const InputEvent& p_event, Input::EventDispatchFunc p_handler)
{
	if (std::get<6>(p_ui) && std::get<6>(p_ui) != p_handler) {
		std::get<6>(p_ui)(p_event);
	}
}

bool ui_ctx_sync_window_size(UIContext& r_ui)
{
	if (!DisplayServer::is_initialized()) {
		return false;
	}
	Size2i ds_size = DisplayServer::window_get_size(DisplayServerEnums::MAIN_WINDOW_ID);
	if (ds_size.x > 0 && ds_size.y > 0 && ds_size != std::get<3>(r_ui)) {
		std::get<3>(r_ui) = ds_size;
		Renderer::viewport_set_size(std::get<0>(r_ui), std::get<3>(r_ui).x, std::get<3>(r_ui).y);
		Renderer::viewport_attach_to_screen(std::get<0>(r_ui), Rect2(0, 0, std::get<3>(r_ui).x, std::get<3>(r_ui).y),
			DisplayServerEnums::MAIN_WINDOW_ID);
		std::get<8>(r_ui) = true;
		return true;
	}
	return false;
}

RID ui_ctx_begin_draw(const UIContext& p_ui)
{
	if (!std::get<2>(p_ui).is_valid()) {
		return RID();
	}
	const float us = DisplayScale::get_ui_scale();
	DisplayScale::apply_font_oversampling(std::get<5>(p_ui));
	Renderer::canvas_item_clear(std::get<2>(p_ui));
	Renderer::canvas_item_set_transform(
		std::get<2>(p_ui), Transform2D(us, 0.0f, 0.0f, us, 0.0f, 0.0f));
	return std::get<2>(p_ui);
}

Size2 ui_ctx_logical_size(const UIContext& p_ui)
{
	const float us = MAX(0.25f, DisplayScale::get_ui_scale());
	return Size2((float)std::get<3>(p_ui).x / us, (float)std::get<3>(p_ui).y / us);
}

InputEvent ui_ctx_scale_event(const InputEvent& p_event)
{
	const float us = MAX(0.25f, DisplayScale::get_ui_scale());
	if (Math::abs(us - 1.0f) < 0.001f) {
		return p_event;
	}
	InputEvent ev = p_event;
	if (ev.type == InputEventType::MOUSE_MOTION) {
		ev.mouse_motion.position /= us;
		ev.mouse_motion.relative /= us;
	} else if (ev.type == InputEventType::MOUSE_BUTTON) {
		ev.mouse_button.position /= us;
	}
	return ev;
}

void ui_buttons_clear_rects(UIButtonGroup& r_group)
{
	for (uint32_t i = 0; i < r_group.size(); i++) {
		std::get<1>(r_group[i]) = Rect2();
	}
}

void ui_buttons_add(UIButtonGroup& r_group, const String& p_label, void (*p_on_click)(),
	bool (*p_is_enabled)(), bool p_primary, bool p_active_tab)
{
	r_group.push_back(
		UIButton(p_label, Rect2(), p_on_click, p_is_enabled, false, false, p_primary, p_active_tab));
}

bool ui_buttons_update_hover(UIButtonGroup& r_group, Point2 p_mouse)
{
	bool changed = false;
	for (uint32_t i = 0; i < r_group.size(); i++) {
		bool h = std::get<1>(r_group[i]).has_point(p_mouse);
		if (std::get<4>(r_group[i]) != h) {
			std::get<4>(r_group[i]) = h;
			changed = true;
		}
	}
	return changed;
}

bool ui_buttons_press(UIButtonGroup& r_group, Point2 p_mouse)
{
	bool any = false;
	for (uint32_t i = 0; i < r_group.size(); i++) {
		UIButton& b = r_group[i];
		std::get<4>(b) = std::get<1>(b).has_point(p_mouse);
		const bool enabled = (std::get<3>(b) == nullptr) || std::get<3>(b)();
		std::get<5>(b) = std::get<4>(b) && enabled;
		any |= std::get<5>(b);
	}
	return any;
}

void (*ui_buttons_release(UIButtonGroup& r_group, Point2 p_mouse))()
{
	void (*to_invoke)() = nullptr;
	for (uint32_t i = 0; i < r_group.size(); i++) {
		UIButton& b = r_group[i];
		const bool was_pressed = std::get<5>(b);
		std::get<5>(b) = false;
		std::get<4>(b) = std::get<1>(b).has_point(p_mouse);
		const bool enabled = (std::get<3>(b) == nullptr) || std::get<3>(b)();
		if (was_pressed && std::get<4>(b) && enabled && std::get<2>(b)) {
			to_invoke = std::get<2>(b);
		}
	}
	return to_invoke;
}

void ui_scroll_update_metrics(UIScrollView& r_scroll, float p_content_h, float p_view_h)
{
	std::get<2>(r_scroll) = MAX(0.0f, p_content_h - p_view_h);
	std::get<1>(r_scroll) = CLAMP(std::get<1>(r_scroll), 0.0f, std::get<2>(r_scroll));
}

bool ui_scroll_handle_wheel(UIScrollView& r_scroll, MouseButton p_btn, float p_step)
{
	if (p_btn == MouseButton::WHEEL_UP) {
		float next = MAX(0.0f, std::get<1>(r_scroll) - p_step);
		if (next != std::get<1>(r_scroll)) {
			std::get<1>(r_scroll) = next;
			return true;
		}
	}
	else if (p_btn == MouseButton::WHEEL_DOWN) {
		float next = MIN(std::get<2>(r_scroll), std::get<1>(r_scroll) + p_step);
		if (next != std::get<1>(r_scroll)) {
			std::get<1>(r_scroll) = next;
			return true;
		}
	}
	return false;
}

void ui_scroll_draw(const UIScrollView& p_scroll, RID p_ci, float p_track_x, float p_top_y,
	float p_view_h, float p_content_h, const Color& p_accent)
{
	if (std::get<2>(p_scroll) <= 0.0f || p_view_h <= 12.0f || p_content_h <= 0.0f) {
		return;
	}
	Renderer::canvas_item_add_rect(
		p_ci, Rect2(p_track_x, p_top_y, 4.0f, p_view_h), Color(0.08f, 0.09f, 0.11f, 1.0f));
	float thumb_h = MAX(20.0f, p_view_h * (p_view_h / p_content_h));
	float thumb_y = p_top_y + (p_view_h - thumb_h) * (std::get<1>(p_scroll) / std::get<2>(p_scroll));
	Renderer::canvas_item_add_rect(p_ci, Rect2(p_track_x, thumb_y, 4.0f, thumb_h), p_accent);
}

void ui_split_compute_sidebar(UISplitLayout& r_layout, const Rect2& p_area,
	float p_min_width_for_sidebar, float p_max_sidebar_w, float p_sidebar_ratio, float p_gap)
{
	std::get<2>(r_layout) = p_area.size.x >= p_min_width_for_sidebar;
	const float gap = std::get<2>(r_layout) ? p_gap : 0.0f;
	const float side_w =
		std::get<2>(r_layout) ? MIN(p_max_sidebar_w, p_area.size.x * p_sidebar_ratio) : 0.0f;
	const float prim_w = MAX(0.0f, p_area.size.x - side_w - gap);

	std::get<0>(r_layout) = Rect2(p_area.position.x, p_area.position.y, prim_w, p_area.size.y);
	std::get<1>(r_layout) = std::get<2>(r_layout)
		? Rect2(p_area.position.x + prim_w + gap, p_area.position.y, side_w, p_area.size.y)
		: Rect2();
}

void ui_split_compute_workspace(UISplitLayout& r_layout, const Rect2& p_area, float p_gap)
{
	const float ds = DisplayScale::get_dock_scale();
	std::get<9>(r_layout) = p_area.size.y >= 220.0f;
	const float bot_gap = std::get<9>(r_layout) ? p_gap : 0.0f;
	const float bot_h = std::get<9>(r_layout)
		? MIN(Math::round(124.0f * ds), p_area.size.y * CLAMP(0.24f * ds, 0.16f, 0.42f))
		: 0.0f;
	const float main_h = MAX(0.0f, p_area.size.y - bot_h - bot_gap);

	std::get<7>(r_layout) = p_area.size.x >= 580.0f;
	std::get<8>(r_layout) = p_area.size.x >= 780.0f;

	const float left_w = std::get<7>(r_layout)
		? MIN(Math::round(230.0f * ds), p_area.size.x * CLAMP(0.23f * ds, 0.15f, 0.35f))
		: 0.0f;
	const float right_w = std::get<8>(r_layout)
		? MIN(Math::round(250.0f * ds), p_area.size.x * CLAMP(0.25f * ds, 0.15f, 0.36f))
		: 0.0f;
	const float center_x = p_area.position.x + (std::get<7>(r_layout) ? left_w + p_gap : 0.0f);
	const float center_w = MAX(0.0f, p_area.size.x - (std::get<7>(r_layout) ? left_w + p_gap : 0.0f) -
										 (std::get<8>(r_layout) ? right_w + p_gap : 0.0f));

	std::get<3>(r_layout) = std::get<7>(r_layout) ? Rect2(p_area.position.x, p_area.position.y, left_w, main_h) : Rect2();
	std::get<4>(r_layout) = Rect2(center_x, p_area.position.y, center_w, main_h);
	std::get<5>(r_layout) = std::get<8>(r_layout) ? Rect2(center_x + center_w + p_gap, p_area.position.y, right_w, main_h)
							: Rect2();
	std::get<6>(r_layout) = std::get<9>(r_layout) ? Rect2(p_area.position.x, p_area.position.y + main_h + bot_gap,
									p_area.size.x, bot_h)
							  : Rect2();
}

namespace UIDraw
{
float centered_baseline_y(const Ref<Font>& p_font, const Rect2& p_rect, int p_font_size)
{
	if (p_font.is_valid()) {
		float ascent = p_font->get_ascent(p_font_size);
		float descent = p_font->get_descent(p_font_size);
		if (ascent > 0.0f) {
			return Math::round(p_rect.position.y + (p_rect.size.y + ascent - descent) * 0.5f);
		}
	}
	return Math::round(p_rect.position.y + p_rect.size.y * 0.65f);
}

void draw_bordered_rect(
	RID p_ci, const Rect2& p_rect, const Color& p_fill, const Color& p_border, float p_border_w)
{
	if (p_rect.size.x <= 0.0f || p_rect.size.y <= 0.0f) {
		return;
	}
	Renderer::canvas_item_add_rect(p_ci, p_rect, p_fill);
	const float bw = MIN(p_border_w, MIN(p_rect.size.x * 0.5f, p_rect.size.y * 0.5f));
	if (bw > 0.0f) {
		Renderer::canvas_item_add_rect(
			p_ci, Rect2(p_rect.position.x, p_rect.position.y, p_rect.size.x, bw), p_border);
		Renderer::canvas_item_add_rect(p_ci,
			Rect2(p_rect.position.x, p_rect.position.y + p_rect.size.y - bw, p_rect.size.x, bw),
			p_border);
		Renderer::canvas_item_add_rect(
			p_ci, Rect2(p_rect.position.x, p_rect.position.y, bw, p_rect.size.y), p_border);
		Renderer::canvas_item_add_rect(p_ci,
			Rect2(p_rect.position.x + p_rect.size.x - bw, p_rect.position.y, bw, p_rect.size.y),
			p_border);
	}
}

void draw_header_banner(
	RID p_ci, const Rect2& p_rect, const Color& p_bg, const Color& p_accent, float p_strip_w)
{
	if (p_rect.size.x <= 0.0f || p_rect.size.y <= 0.0f) {
		return;
	}
	Renderer::canvas_item_add_rect(p_ci, p_rect, p_bg);
	Renderer::canvas_item_add_rect(p_ci,
		Rect2(p_rect.position.x, p_rect.position.y, MIN(p_strip_w, p_rect.size.x), p_rect.size.y),
		p_accent);
}

void draw_dock_panel(RID p_ci, const Ref<Font>& p_font, const Rect2& p_rect, const String& p_title,
	const Color& p_dock_bg, const Color& p_hdr_bg, const Color& p_title_col, float p_hdr_h,
	float p_right_reserve)
{
	if (p_rect.size.x <= 0.0f || p_rect.size.y <= 0.0f) {
		return;
	}
	Renderer::canvas_item_add_rect(p_ci, p_rect, p_dock_bg);
	Rect2 hdr(p_rect.position.x, p_rect.position.y, p_rect.size.x, MIN(p_hdr_h, p_rect.size.y));
	Renderer::canvas_item_add_rect(p_ci, hdr, p_hdr_bg);
	if (p_font.is_valid()) {
		float max_w = MAX(0.0f, p_rect.size.x - 10.0f - p_right_reserve);
		if (max_w > 8.0f) {
			const int hdr_fs = CLAMP((int)Math::round(12.0f * DisplayScale::get_dock_scale()), 9, 24);
			p_font->draw_string(p_ci,
				Point2(p_rect.position.x + 10.0f, centered_baseline_y(p_font, hdr, hdr_fs)), p_title,
				HORIZONTAL_ALIGNMENT_LEFT, max_w, hdr_fs, p_title_col);
		}
	}
}

void draw_button(RID p_ci, const Ref<Font>& p_font, const UIButton& p_btn, int p_font_size)
{
	if (std::get<1>(p_btn).size.x <= 2.0f || std::get<1>(p_btn).size.y <= 2.0f) {
		return;
	}
	const bool enabled = (std::get<3>(p_btn) == nullptr) || std::get<3>(p_btn)();

	Color bg(0.19f, 0.23f, 0.29f, 1.0f);
	Color accent(0.0f, 0.75f, 0.95f, 1.0f);
	Color text_col(0.92f, 0.94f, 0.96f, 1.0f);

	if (!enabled) {
		bg = Color(0.13f, 0.15f, 0.18f, 1.0f);
		accent = Color(0.20f, 0.24f, 0.29f, 1.0f);
		text_col = Color(0.45f, 0.49f, 0.55f, 1.0f);
	}
	else if (std::get<6>(p_btn)) {
		if (std::get<5>(p_btn) && std::get<4>(p_btn)) {
			bg = Color(0.0f, 0.50f, 0.68f, 1.0f);
		}
		else if (std::get<4>(p_btn)) {
			bg = Color(0.06f, 0.68f, 0.88f, 1.0f);
		}
		else {
			bg = Color(0.02f, 0.58f, 0.78f, 1.0f);
		}
		accent = Color(0.45f, 0.92f, 1.0f, 1.0f);
		text_col = Color(0.98f, 0.99f, 1.0f, 1.0f);
	}
	else if (std::get<7>(p_btn)) {
		bg = std::get<4>(p_btn) ? Color(0.24f, 0.34f, 0.44f, 1.0f) : Color(0.20f, 0.30f, 0.40f, 1.0f);
		accent = Color(0.0f, 0.85f, 1.0f, 1.0f);
	}
	else {
		if (std::get<5>(p_btn) && std::get<4>(p_btn)) {
			bg = Color(0.15f, 0.20f, 0.27f, 1.0f);
		}
		else if (std::get<4>(p_btn)) {
			bg = Color(0.27f, 0.34f, 0.44f, 1.0f);
		}
	}

	const float strip_h = std::get<7>(p_btn) ? 3.0f : 2.0f;
	Renderer::canvas_item_add_rect(p_ci, std::get<1>(p_btn), bg);
	Renderer::canvas_item_add_rect(p_ci,
		Rect2(std::get<1>(p_btn).position.x, std::get<1>(p_btn).position.y + std::get<1>(p_btn).size.y - strip_h,
			std::get<1>(p_btn).size.x, strip_h),
		accent);

	if (p_font.is_valid() && std::get<1>(p_btn).size.x > 14.0f) {
		const float pad_x = 6.0f;
		const float avail_w = std::get<1>(p_btn).size.x - pad_x * 2.0f;
		const int scaled_fs = CLAMP(
			(int)Math::round((float)p_font_size * DisplayScale::get_button_scale()), 9, 34);
		const float base_y = centered_baseline_y(p_font, std::get<1>(p_btn), scaled_fs);
		p_font->draw_string(p_ci, Point2(std::get<1>(p_btn).position.x + pad_x, base_y), std::get<0>(p_btn),
			HORIZONTAL_ALIGNMENT_CENTER, avail_w, scaled_fs, text_col);
	}
}

bool clip_segment(const Rect2& p_bounds, Point2& r_a, Point2& r_b)
{
	const float xmin = p_bounds.position.x;
	const float ymin = p_bounds.position.y;
	const float xmax = p_bounds.position.x + p_bounds.size.x;
	const float ymax = p_bounds.position.y + p_bounds.size.y;

	auto outcode = [&](const Point2& p) -> int {
		int code = 0;
		if (p.x < xmin) {
			code |= 1;
		}
		else if (p.x > xmax) {
			code |= 2;
		}
		if (p.y < ymin) {
			code |= 4;
		}
		else if (p.y > ymax) {
			code |= 8;
		}
		return code;
	};

	int c0 = outcode(r_a);
	int c1 = outcode(r_b);
	for (int iter = 0; iter < 12; iter++) {
		if (!(c0 | c1)) {
			return true;
		}
		if (c0 & c1) {
			return false;
		}
		int cout = c0 ? c0 : c1;
		Point2 p;
		if (cout & 8) {
			p.x = r_a.x + (r_b.x - r_a.x) * (ymax - r_a.y) / (r_b.y - r_a.y);
			p.y = ymax;
		}
		else if (cout & 4) {
			p.x = r_a.x + (r_b.x - r_a.x) * (ymin - r_a.y) / (r_b.y - r_a.y);
			p.y = ymin;
		}
		else if (cout & 2) {
			p.y = r_a.y + (r_b.y - r_a.y) * (xmax - r_a.x) / (r_b.x - r_a.x);
			p.x = xmax;
		}
		else {
			p.y = r_a.y + (r_b.y - r_a.y) * (xmin - r_a.x) / (r_b.x - r_a.x);
			p.x = xmin;
		}
		if (cout == c0) {
			r_a = p;
			c0 = outcode(r_a);
		}
		else {
			r_b = p;
			c1 = outcode(r_b);
		}
	}
	return false;
}

void draw_clipped_line(
	RID p_ci, const Rect2& p_clip, Point2 p_a, Point2 p_b, const Color& p_col, float p_width)
{
	if (clip_segment(p_clip, p_a, p_b)) {
		Renderer::canvas_item_add_line(p_ci, p_a, p_b, p_col, p_width, true);
	}
}

bool read_voltaire_project(const String& p_dir, VoltaireProjectFile* r_out)
{
	if (!r_out) {
		return false;
	}
	String proj_file = p_dir.path_join("project.vltr");
	Ref<FileAccess> fa = FileAccess::open(proj_file, FileAccess::READ);
	if (fa.is_null() || fa->get_length() < (int64_t)sizeof(VoltaireProjectFile)) {
		return false;
	}
	fa->get_buffer((uint8_t*)r_out, sizeof(VoltaireProjectFile));
	return vltr_project_valid(r_out);
}

String read_project_name(const String& p_dir)
{
	VoltaireProjectFile proj;
	if (read_voltaire_project(p_dir, &proj) && proj.config.project_name[0] != '\0') {
		return String::utf8(proj.config.project_name);
	}
	String fallback = p_dir.get_file();
	return fallback.is_empty() ? p_dir : fallback;
}
} // namespace UIDraw

#include "servers/display/display_server.h"
#include "servers/display/display_server.h"

String ProjectManager::_get_default_projects_dir()
{
	String home = OS::get_environment("HOME");
	if (home.is_empty()) {
		home = OS::get_environment("USERPROFILE");
	}
	if (home.is_empty()) {
		home = OS::get_system_dir(OS::SYSTEM_DIR_DOCUMENTS);
	}
	if (!home.is_empty()) {
		return home.simplify_path();
	}
	Ref<DirAccess> da = DirAccess::create(DirAccess::ACCESS_FILESYSTEM);
	if (da.is_valid()) {
		return da->get_current_dir();
	}
	return ".";
}

void ProjectManager::_scan_dir_for_projects(
	const String& p_dir, int p_depth, int p_max_depth, LocalVector<String>& r_found)
{
	if (p_depth > p_max_depth) {
		return;
	}
	Ref<DirAccess> da = DirAccess::open(p_dir);
	if (da.is_null()) {
		return;
	}

	String cur_dir = da->get_current_dir();
	VoltaireProjectFile tmp;
	if (_read_voltaire_project(cur_dir, &tmp)) {
		r_found.push_back(cur_dir);
		return;
	}

	da->list_dir_begin();
	String item = da->get_next();
	while (!item.is_empty()) {
		if (item != "." && item != ".." && !item.begins_with(".")) {
			if (da->current_is_dir()) {
				_scan_dir_for_projects(cur_dir.path_join(item), p_depth + 1, p_max_depth, r_found);
			}
		}
		item = da->get_next();
	}
	da->list_dir_end();
}

bool ProjectManager::_has_valid_selected_project()
{
	if (!data || data->selected_project_idx < 0 ||
		data->selected_project_idx >= (int)data->projects.size()) {
		return false;
	}
	return !std::get<3>(data->projects[data->selected_project_idx]);
}

bool ProjectManager::_has_any_selected_project()
{
	return data && data->selected_project_idx >= 0 &&
		   data->selected_project_idx < (int)data->projects.size();
}

bool ProjectManager::_can_build_selected_project()
{
	return _host_supports_cpp_builds() && _has_valid_selected_project() && data->build_pid == 0;
}

void ProjectManager::load_projects()
{
	if (!data) {
		return;
	}
	data->projects.clear();

	String data_dir = EditorPaths::get_data_dir();
	if (data_dir.is_empty()) {
		data_dir = OS::get_data_path();
	}
	if (data_dir.is_empty()) {
		data_dir = _get_default_projects_dir().path_join(".local/share/voltaire");
	}
	data->config_path = data_dir.path_join("projects.cfg");

	if (FileAccess::exists(data->config_path)) {
		Ref<FileAccess> fa = FileAccess::open(data->config_path, FileAccess::READ);
		if (fa.is_valid()) {
			String current_section;
			bool current_fav = false;
			auto flush_section = [&]() {
				if (!current_section.is_empty()) {
					ProjectEntry entry;
					std::get<1>(entry) = current_section.simplify_path();
					std::get<2>(entry) = current_fav;
					VoltaireProjectFile proj_data;
					if (_read_voltaire_project(std::get<1>(entry), &proj_data)) {
						std::get<3>(entry) = false;
						std::get<0>(entry) = String::utf8(proj_data.config.project_name);
					}
					else {
						std::get<3>(entry) = true;
						std::get<0>(entry) = std::get<1>(entry).get_file();
					}
					data->projects.push_back(entry);
				}
			};

			while (!fa->eof_reached()) {
				String line = fa->get_line().strip_edges();
				if (line.is_empty() || line.begins_with(";") || line.begins_with("#")) {
					continue;
				}
				if (line.begins_with("[") && line.ends_with("]")) {
					flush_section();
					current_section = line.substr(1, line.length() - 2).strip_edges();
					current_fav = false;
				}
				else if (line.begins_with("favorite=")) {
					String val = line.substr(9).strip_edges().to_lower();
					current_fav = (val == "true" || val == "1");
				}
			}
			flush_section();
		}
	}

	rebuild_filtered_list();
	if (!data->filtered_indices.is_empty()) {
		data->selected_project_idx = data->filtered_indices[0];
		const ProjectEntry& sel0 = data->projects[data->selected_project_idx];
		if (!std::get<3>(sel0)) {
			_ensure_project_build_script(std::get<1>(sel0), std::get<0>(sel0));
		}
		data->status_text = vformat("Loaded %d project(s).", data->projects.size());
	}
	else {
		data->selected_project_idx = -1;
		data->status_text =
			"No projects registered yet. Click '+ New Project', 'Import', or 'Scan' to begin.";
	}
}

void ProjectManager::save_projects()
{
	if (!data || data->config_path.is_empty()) {
		return;
	}
	String base_dir = data->config_path.get_base_dir();
	if (!DirAccess::dir_exists_absolute(base_dir)) {
		DirAccess::make_dir_recursive_absolute(base_dir);
	}
	Ref<FileAccess> fa = FileAccess::open(data->config_path, FileAccess::WRITE);
	if (fa.is_null()) {
		return;
	}
	for (uint32_t i = 0; i < data->projects.size(); i++) {
		const ProjectEntry& p = data->projects[i];
		fa->store_line("[" + std::get<1>(p) + "]");
		fa->store_line(String("favorite=") + (std::get<2>(p) ? "true" : "false"));
		fa->store_line("");
	}
}

void ProjectManager::rebuild_filtered_list()
{
	if (!data) {
		return;
	}
	data->filtered_indices.clear();
	String needle = std::get<1>(data->search_field).strip_edges().to_lower();

	// Pass 1: favorites first, Pass 2: non-favorites
	for (int pass = 0; pass < 2; pass++) {
		const bool want_fav = (pass == 0);
		for (uint32_t i = 0; i < data->projects.size(); i++) {
			const ProjectEntry& p = data->projects[i];
			if (std::get<2>(p) != want_fav) {
				continue;
			}
			if (!needle.is_empty()) {
				if (!std::get<0>(p).to_lower().contains(needle) && !std::get<1>(p).to_lower().contains(needle)) {
					continue;
				}
			}
			data->filtered_indices.push_back((int)i);
		}
	}

	// Update Favorite button label dynamically based on current selection
	for (uint32_t i = 0; i < data->sidebar_buttons.size(); i++) {
		if (std::get<2>(data->sidebar_buttons[i]) == &ProjectManager::_toggle_favorite_selected) {
			if (_has_any_selected_project() &&
				std::get<2>(data->projects[data->selected_project_idx])) {
				std::get<0>(data->sidebar_buttons[i]) = "Unfavorite";
			}
			else {
				std::get<0>(data->sidebar_buttons[i]) = "Favorite";
			}
		}
	}
}

void ProjectManager::initialize(RID p_viewport_rid, Size2i p_size)
{
	if (data) {
		return;
	}
	data = memnew(Data);

	ui_ctx_initialize(data->ui, p_viewport_rid, p_size, Size2i(DEFAULT_WINDOW_WIDTH, DEFAULT_WINDOW_HEIGHT),
		&ProjectManager::handle_input_event);

	std::get<2>(data->search_field) = "Filter projects by name or path...";

	// Top toolbar buttons
	ui_buttons_add(data->buttons, "+ New Project", &ProjectManager::_new_project, nullptr, true);
	ui_buttons_add(data->buttons, "Import", &ProjectManager::_import_project);
	ui_buttons_add(data->buttons, "Scan", &ProjectManager::_scan_projects);
	ui_buttons_add(data->buttons, DisplayScale::format_toolbar_label(), &ProjectManager::_open_display_scale_modal);
	ui_buttons_add(data->buttons, "Donate", &ProjectManager::_open_donate_page);

	// Right-hand project action sidebar buttons
	ui_buttons_add(data->sidebar_buttons, "Edit", &ProjectManager::_edit_selected_project,
		&ProjectManager::_has_valid_selected_project, true);
	ui_buttons_add(data->sidebar_buttons, "Run", &ProjectManager::_run_selected_project,
		&ProjectManager::_has_valid_selected_project);
	ui_buttons_add(data->sidebar_buttons, "Build", &ProjectManager::_build_selected_project,
		&ProjectManager::_can_build_selected_project);
	ui_buttons_add(data->sidebar_buttons, "Open Folder", &ProjectManager::_open_selected_folder,
		&ProjectManager::_has_valid_selected_project);
	ui_buttons_add(data->sidebar_buttons, "Favorite", &ProjectManager::_toggle_favorite_selected,
		&ProjectManager::_has_any_selected_project);
	ui_buttons_add(data->sidebar_buttons, "Remove", &ProjectManager::_remove_selected_project,
		&ProjectManager::_has_any_selected_project);
	ui_buttons_add(data->sidebar_buttons, "Quit", &ProjectManager::_quit_manager);

	load_projects();

	_initialized = true;
	std::get<8>(data->ui) = false;
	process_and_draw();
}

void ProjectManager::handle_input_event(const InputEvent& p_raw_event)
{
	if (!data || p_raw_event.is_null()) {
		return;
	}
	ui_ctx_forward_input(data->ui, p_raw_event, &ProjectManager::handle_input_event);

	const InputEvent p_event = ui_ctx_scale_event(p_raw_event);
	if (p_event.type == InputEventType::MOUSE_MOTION) {
		std::get<4>(data->ui) = p_event.mouse_motion.position;
	} else if (p_event.type == InputEventType::MOUSE_BUTTON) {
		std::get<4>(data->ui) = p_event.mouse_button.position;
	}

	if (DisplayScale::is_modal_open()) {
		bool scales_changed = false;
		if (DisplayScale::handle_modal_input(
				p_event, std::get<4>(data->ui), ui_ctx_logical_size(data->ui), scales_changed)) {
			if (scales_changed) {
				ui_ctx_sync_window_size(data->ui);
				data->status_text = vformat("Display Scale: %d%% (saved per-device)",
					(int)Math::round(DisplayScale::get_ui_scale() * 100.0f));
			}
			std::get<8>(data->ui) = true;
			return;
		}
	}

	if (p_event.type == InputEventType::MOUSE_MOTION) {
		std::get<4>(data->ui) = p_event.mouse_motion.position;
		bool changed = false;

		if (data->modal_mode != MODAL_NONE) {
			changed |= ui_buttons_update_hover(data->modal_buttons, std::get<4>(data->ui));
			changed |= ui_tf_handle_mouse_motion(data->modal_primary_field, p_event, std::get<5>(data->ui), 14);
			changed |= ui_tf_handle_mouse_motion(data->modal_secondary_field, p_event, std::get<5>(data->ui), 14);
		}
		else {
			changed |= ui_tf_handle_mouse_motion(data->search_field, p_event, std::get<5>(data->ui), 14);
			changed |= ui_buttons_update_hover(data->buttons, std::get<4>(data->ui));
			changed |= ui_buttons_update_hover(data->sidebar_buttons, std::get<4>(data->ui));

			bool clear_h = !std::get<1>(data->search_field).is_empty() &&
						   data->clear_search_rect.has_point(std::get<4>(data->ui));
			if (data->clear_search_hovered != clear_h) {
				data->clear_search_hovered = clear_h;
				changed = true;
			}

			int new_hover_proj = -1;
			if (std::get<0>(data->list_scroll).has_point(std::get<4>(data->ui))) {
				for (uint32_t i = 0; i < data->filtered_indices.size(); i++) {
					int pidx = data->filtered_indices[i];
					if (std::get<4>(data->projects[pidx]).has_point(std::get<4>(data->ui))) {
						new_hover_proj = pidx;
						break;
					}
				}
			}
			if (data->hovered_project_idx != new_hover_proj) {
				if (data->hovered_project_idx >= 0 &&
					data->hovered_project_idx < (int)data->projects.size()) {
					std::get<5>(data->projects[data->hovered_project_idx]) = false;
				}
				data->hovered_project_idx = new_hover_proj;
				if (new_hover_proj >= 0) {
					std::get<5>(data->projects[new_hover_proj]) = true;
				}
				changed = true;
			}
		}

		if (changed) {
			std::get<8>(data->ui) = true;
		}
		return;
	}

	if (p_event.type == InputEventType::MOUSE_BUTTON) {
		const MouseButton btn = p_event.mouse_button.button_index;
		const bool is_pressed = p_event.is_pressed();
		std::get<4>(data->ui) = p_event.mouse_button.position;

		if (is_pressed && data->modal_mode == MODAL_NONE &&
			std::get<0>(data->list_scroll).has_point(std::get<4>(data->ui))) {
			if (ui_scroll_handle_wheel(data->list_scroll, btn, 40.0f)) {
				std::get<8>(data->ui) = true;
				return;
			}
		}

		if (btn != MouseButton::LEFT) {
			return;
		}

		if (data->modal_mode != MODAL_NONE) {
			if (is_pressed) {
				bool hit_button = ui_buttons_press(data->modal_buttons, std::get<4>(data->ui));
				if (!hit_button) {
					if (ui_tf_handle_mouse_button(data->modal_primary_field, p_event, std::get<5>(data->ui), 14)) {
						data->active_field = FIELD_MODAL_PRIMARY;
					}
					else if (data->modal_mode == MODAL_NEW_PROJECT &&
							   ui_tf_handle_mouse_button(data->modal_secondary_field, 
								   p_event, std::get<5>(data->ui), 14)) {
						data->active_field = FIELD_MODAL_SECONDARY;
					}
					else if (!data->modal_panel_rect.has_point(std::get<4>(data->ui))) {
						_cancel_modal();
						return;
					}
				}
				std::get<8>(data->ui) = true;
			}
			else {
				ui_tf_handle_mouse_button(data->modal_primary_field, p_event, std::get<5>(data->ui), 14);
				ui_tf_handle_mouse_button(data->modal_secondary_field, p_event, std::get<5>(data->ui), 14);
				void (*to_invoke)() = ui_buttons_release(data->modal_buttons, std::get<4>(data->ui));
				std::get<8>(data->ui) = true;
				if (to_invoke) {
					to_invoke();
				}
			}
			return;
		}

		// Normal (non-modal) left click press / release
		if (is_pressed) {
			bool hit_ui = false;
			hit_ui |= ui_buttons_press(data->buttons, std::get<4>(data->ui));
			hit_ui |= ui_buttons_press(data->sidebar_buttons, std::get<4>(data->ui));

			if (!std::get<1>(data->search_field).is_empty() &&
				data->clear_search_rect.has_point(std::get<4>(data->ui))) {
				std::get<1>(data->search_field) = String();
				rebuild_filtered_list();
				data->active_field = FIELD_SEARCH;
				std::get<8>(data->ui) = true;
				return;
			}

			if (ui_tf_handle_mouse_button(data->search_field, p_event, std::get<5>(data->ui), 14)) {
				data->active_field = FIELD_SEARCH;
				std::get<8>(data->ui) = true;
				return;
			}

			if (!hit_ui) {
				data->active_field = FIELD_NONE;
			}

			if (std::get<0>(data->list_scroll).has_point(std::get<4>(data->ui))) {
				for (uint32_t i = 0; i < data->filtered_indices.size(); i++) {
					int pidx = data->filtered_indices[i];
					if (std::get<4>(data->projects[pidx]).has_point(std::get<4>(data->ui))) {
						data->selected_project_idx = pidx;
						rebuild_filtered_list();
						const ProjectEntry& sel = data->projects[pidx];
						bool gen_helper = false;
						if (!std::get<3>(sel)) {
							gen_helper = _ensure_project_build_script(std::get<1>(sel), std::get<0>(sel));
						}
						data->status_text = std::get<3>(sel)
												? vformat("Selected missing project: %s", std::get<1>(sel))
												: (gen_helper
													  ? vformat("Selected '%s' (%s) -- generated %s",
															std::get<0>(sel), std::get<1>(sel), _primary_build_script_name())
													  : vformat("Selected '%s' (%s)", std::get<0>(sel), std::get<1>(sel)));
						std::get<8>(data->ui) = true;
						if (p_event.mouse_button.double_click && !std::get<3>(sel)) {
							_edit_selected_project();
						}
						return;
					}
				}
			}

			std::get<8>(data->ui) = true;
		}
		else {
			ui_tf_handle_mouse_button(data->search_field, p_event, std::get<5>(data->ui), 14);
			void (*c0)() = ui_buttons_release(data->buttons, std::get<4>(data->ui));
			void (*c1)() = ui_buttons_release(data->sidebar_buttons, std::get<4>(data->ui));
			void (*to_invoke)() = c1 ? c1 : c0;
			std::get<8>(data->ui) = true;
			if (to_invoke) {
				to_invoke();
			}
		}
		return;
	}

	if (p_event.type == InputEventType::KEY && p_event.is_pressed()) {
		const Key code = p_event.key.keycode;
		String scale_msg;
		if (DisplayScale::handle_shortcut_key(p_event, &scale_msg)) {
			ui_ctx_sync_window_size(data->ui);
			data->status_text = scale_msg;
			std::get<8>(data->ui) = true;
			return;
		}

		if (code == Key::ESCAPE) {
			if (data->modal_mode != MODAL_NONE) {
				_cancel_modal();
			}
			else if (data->active_field == FIELD_SEARCH) {
				if (!std::get<1>(data->search_field).is_empty()) {
					std::get<1>(data->search_field) = String();
					rebuild_filtered_list();
				}
				else {
					data->active_field = FIELD_NONE;
				}
				std::get<8>(data->ui) = true;
			}
			return;
		}

		if (code == Key::TAB && data->modal_mode == MODAL_NEW_PROJECT) {
			if (data->active_field == FIELD_MODAL_PRIMARY) {
				data->active_field = FIELD_MODAL_SECONDARY;
				ui_tf_select_all(data->modal_secondary_field);
			}
			else {
				data->active_field = FIELD_MODAL_PRIMARY;
				ui_tf_select_all(data->modal_primary_field);
			}
			std::get<8>(data->ui) = true;
			return;
		}

		if (code == Key::ENTER || code == Key::KP_ENTER) {
			if (data->modal_mode != MODAL_NONE) {
				_confirm_modal();
			}
			else if (data->active_field == FIELD_SEARCH) {
				data->active_field = FIELD_NONE;
				std::get<8>(data->ui) = true;
			}
			else if (_has_valid_selected_project()) {
				_edit_selected_project();
			}
			return;
		}

		UITextField* target_field = nullptr;
		if (data->active_field == FIELD_SEARCH) {
			target_field = &data->search_field;
		}
		else if (data->active_field == FIELD_MODAL_PRIMARY) {
			target_field = &data->modal_primary_field;
		}
		else if (data->active_field == FIELD_MODAL_SECONDARY) {
			target_field = &data->modal_secondary_field;
		}

		if (target_field) {
			if (ui_tf_handle_key(*target_field, p_event)) {
				if (data->active_field == FIELD_SEARCH) {
					std::get<1>(data->list_scroll) = 0.0f;
					rebuild_filtered_list();
				}
				data->modal_error_text = String();
				std::get<8>(data->ui) = true;
			}
			return;
		}

		if (data->modal_mode == MODAL_NONE && !data->filtered_indices.is_empty() &&
			(code == Key::UP || code == Key::DOWN)) {
			int cur_pos = -1;
			for (uint32_t i = 0; i < data->filtered_indices.size(); i++) {
				if (data->filtered_indices[i] == data->selected_project_idx) {
					cur_pos = (int)i;
					break;
				}
			}
			if (cur_pos < 0) {
				cur_pos = 0;
			}
			else if (code == Key::UP && cur_pos > 0) {
				cur_pos--;
			}
			else if (code == Key::DOWN && cur_pos + 1 < (int)data->filtered_indices.size()) {
				cur_pos++;
			}
			data->selected_project_idx = data->filtered_indices[cur_pos];
			rebuild_filtered_list();
			if (data->selected_project_idx >= 0 &&
				data->selected_project_idx < (int)data->projects.size()) {
				const ProjectEntry& sel = data->projects[data->selected_project_idx];
				if (!std::get<3>(sel)) {
					_ensure_project_build_script(std::get<1>(sel), std::get<0>(sel));
				}
			}
			std::get<8>(data->ui) = true;
		}
	}
}

void ProjectManager::poll()
{
	if (!data) {
		return;
	}

	if (Input::is_initialized()) {
		Input::flush_buffered_events();
	}

	if (!data->pending_open_path.is_empty()) {
		Size2i win_size = std::get<3>(data->ui);
		String open_path = data->pending_open_path;
		String open_name = data->pending_open_name;
		bool open_play = data->pending_open_play;
		finalize();
		EditorUI::initialize(RID(), win_size, open_path, open_name, open_play);
		return;
	}

	ui_ctx_sync_window_size(data->ui);

	if (data->build_pid != 0) {
		Vector<String> build_lines;
		bool still_running = OS::is_process_running(data->build_pid);
		_drain_build_log_lines(
			data->build_log_path, data->build_log_offset, !still_running, build_lines);
		if (!build_lines.is_empty()) {
			data->status_text = "[" + data->build_project_name + "] " + build_lines[build_lines.size() - 1];
			std::get<8>(data->ui) = true;
		}
		if (!still_running) {
			int exit_code = _read_build_exit_code(data->build_log_path);
			double secs = (double)(OS::get_ticks_msec() - data->build_start_msec) / 1000.0;
			data->build_pid = 0;
			for (uint32_t i = 0; i < data->sidebar_buttons.size(); i++) {
				if (std::get<2>(data->sidebar_buttons[i]) == &ProjectManager::_build_selected_project) {
					std::get<0>(data->sidebar_buttons[i]) = "Build";
					std::get<7>(data->sidebar_buttons[i]) = false;
				}
			}
			if (exit_code == 0) {
				data->status_text = vformat(
					"Built '%s' (%s) in %.1fs.", data->build_project_name, _primary_game_module_relpath(), secs);
			} else {
				String tail = build_lines.is_empty() ? String() : (" -- " + build_lines[build_lines.size() - 1]);
				data->status_text = vformat("Build failed for '%s' (exit code %d)%s",
					data->build_project_name, exit_code, tail);
			}
			std::get<8>(data->ui) = true;
		}
	}

	if (std::get<8>(data->ui)) {
		std::get<8>(data->ui) = false;
		process_and_draw();
	}
}

void ProjectManager::process_and_draw()
{
	if (!data) {
		return;
	}

	RID ci = ui_ctx_begin_draw(data->ui);
	if (!ci.is_valid()) {
		return;
	}

	const Size2 logical_sz = ui_ctx_logical_size(data->ui);
	const float W = logical_sz.x;
	const float H = logical_sz.y;
	const float btn_sc = DisplayScale::get_button_scale();
	const float dock_sc = DisplayScale::get_dock_scale();
	const float pad = 24.0f;
	const Ref<Font>& font = std::get<5>(data->ui);

	// Palette
	const Color col_bg(0.09f, 0.10f, 0.12f, 1.0f);
	const Color col_header(0.13f, 0.15f, 0.18f, 1.0f);
	const Color col_accent(0.0f, 0.75f, 0.95f, 1.0f);
	const Color col_search_bg(0.06f, 0.07f, 0.09f, 1.0f);
	const Color col_workspace(0.12f, 0.14f, 0.17f, 1.0f);
	const Color col_sidebar(0.11f, 0.13f, 0.16f, 1.0f);
	const Color col_card(0.16f, 0.19f, 0.24f, 1.0f);
	const Color col_card_hover(0.20f, 0.24f, 0.31f, 1.0f);
	const Color col_card_selected(0.18f, 0.27f, 0.36f, 1.0f);
	const Color col_text(0.92f, 0.94f, 0.96f, 1.0f);
	const Color col_subtext(0.58f, 0.64f, 0.72f, 1.0f);
	const Color col_warn(0.95f, 0.45f, 0.40f, 1.0f);
	const Color col_border(0.18f, 0.21f, 0.26f, 1.0f);

	// 1. Full-window background
	Renderer::canvas_item_add_rect(ci, Rect2(0, 0, W, H), col_bg);

	const float content_w = MAX(0.0f, W - pad * 2.0f);
	if (content_w <= 0.0f || H <= 0.0f) {
		return;
	}

	// 2. Top Header Bar
	float y = 20.0f;
	const float header_h = Math::round(48.0f * btn_sc);
	Rect2 header_rect(pad, y, content_w, header_h);
	UIDraw::draw_header_banner(ci, header_rect, col_header, col_accent, 4.0f);

	if (data->buttons.size() >= 4) {
		std::get<0>(data->buttons[3]) = DisplayScale::format_toolbar_label();
		std::get<7>(data->buttons[3]) = DisplayScale::is_modal_open();
	}

	// 3. Toolbar Buttons aligned to the right of the header bar
	const uint32_t btn_count = data->buttons.size();
	float btn_w = Math::round(118.0f * btn_sc);
	const float btn_h = Math::round(34.0f * btn_sc);
	const float btn_gap = 10.0f;
	if (btn_count > 0) {
		const float avail_btn_w = MAX(0.0f, content_w - 20.0f);
		const float total_gaps = btn_gap * (btn_count - 1);
		if (avail_btn_w < btn_count * btn_w + total_gaps) {
			btn_w = MAX(0.0f, (avail_btn_w - total_gaps) / (float)btn_count);
		}
	}
	float btn_x = (W - pad - 10.0f) - (btn_count * (btn_w + btn_gap)) + btn_gap;
	const float btn_y = y + (header_h - btn_h) * 0.5f;

	if (font.is_valid()) {
		const float title_max_w = MAX(0.0f, btn_x - (pad + 28.0f));
		if (title_max_w > 12.0f) {
			const float title_base_y = UIDraw::centered_baseline_y(font, header_rect, 16);
			font->draw_string(ci, Point2(pad + 18.0f, title_base_y), "VOLTAIRE // PROJECT MANAGER",
				HORIZONTAL_ALIGNMENT_LEFT, title_max_w, 16, col_text);
		}
	}

	for (uint32_t i = 0; i < btn_count; i++) {
		UIButton& btn = data->buttons[i];
		std::get<1>(btn) = Rect2(btn_x, btn_y, btn_w, btn_h);
		UIDraw::draw_button(ci, font, btn, 14);
		btn_x += btn_w + btn_gap;
	}

	y += header_h + 12.0f;

	// 4. Horizontal Separator
	Renderer::canvas_item_add_rect(
		ci, Rect2(pad, y, content_w, 2.0f), Color(0.22f, 0.25f, 0.30f, 1.0f));
	y += 14.0f;

	// 5. Search Bar Box via composed UITextField
	const float search_h = Math::round(38.0f * btn_sc);
	std::get<0>(data->search_field) = Rect2(pad, y, content_w, search_h);
	const bool has_clear = !std::get<1>(data->search_field).is_empty() && content_w > 64.0f;
	const float clear_reserve = has_clear ? 36.0f : 0.0f;
	ui_tf_draw(data->search_field, ci, font, data->active_field == FIELD_SEARCH, 14, col_search_bg,
		col_accent, col_border, clear_reserve);

	data->clear_search_rect = Rect2();
	if (has_clear) {
		const float clr_sz = 24.0f;
		data->clear_search_rect =
			Rect2(pad + content_w - clr_sz - 8.0f, y + (search_h - clr_sz) * 0.5f, clr_sz, clr_sz);
		Renderer::canvas_item_add_rect(ci, data->clear_search_rect,
			data->clear_search_hovered ? Color(0.30f, 0.36f, 0.45f, 1.0f)
									   : Color(0.16f, 0.19f, 0.24f, 1.0f));
		if (font.is_valid()) {
			font->draw_string(ci,
				Point2(data->clear_search_rect.position.x,
					UIDraw::centered_baseline_y(font, data->clear_search_rect, 13)),
				"X", HORIZONTAL_ALIGNMENT_CENTER, clr_sz, 13, col_text);
		}
	}
	y += search_h + 14.0f;

	// 6. Bottom Status Bar reservation & Main Workspace Split via composed UISplitLayout
	const float status_h = 30.0f;
	const float workspace_h = MAX(0.0f, H - y - pad - status_h - 10.0f);

	for (uint32_t i = 0; i < data->projects.size(); i++) {
		std::get<4>(data->projects[i]) = Rect2();
	}

	if (workspace_h > 0.0f) {
		ui_split_compute_sidebar(data->layout,
			Rect2(pad, y, content_w, workspace_h), 420.0f, Math::round(180.0f * btn_sc),
			CLAMP(0.28f * btn_sc, 0.22f, 0.42f), 14.0f);
		const Rect2 list_rect = std::get<0>(data->layout);
		const Rect2 sidebar_rect = std::get<1>(data->layout);

		std::get<0>(data->list_scroll) = list_rect;
		Renderer::canvas_item_add_rect(ci, list_rect, col_workspace);

		// Project cards inside list_scroll.bounds
		const float list_pad = 12.0f;
		const float card_h = Math::round(66.0f * dock_sc);
		const float card_gap = 8.0f;
		const float inner_h = MAX(0.0f, workspace_h - list_pad * 2.0f);
		const float card_w = MAX(0.0f, list_rect.size.x - list_pad * 2.0f - 8.0f);
		const uint32_t vis_count = data->filtered_indices.size();
		const float total_list_h =
			vis_count > 0 ? vis_count * card_h + (vis_count - 1) * card_gap : 0.0f;

		ui_scroll_update_metrics(data->list_scroll, total_list_h, inner_h);

		if (vis_count == 0) {
			if (font.is_valid() && card_w > 24.0f && inner_h > 30.0f) {
				String empty_msg =
					data->projects.is_empty()
						? "No projects yet. Use '+ New Project', 'Import', or 'Scan'."
						: "No projects match the current filter.";
				font->draw_string(ci, Point2(pad + list_pad, y + workspace_h * 0.5f), empty_msg,
					HORIZONTAL_ALIGNMENT_CENTER, card_w, 15, col_subtext);
			}
		}
		else if (card_w > 16.0f && inner_h > 16.0f) {
			const float top_clip = y + list_pad;
			const float bot_clip = y + workspace_h - list_pad;

			for (uint32_t i = 0; i < vis_count; i++) {
				int pidx = data->filtered_indices[i];
				ProjectEntry& proj = data->projects[pidx];
				float cy = top_clip + i * (card_h + card_gap) - std::get<1>(data->list_scroll);
				if (cy + card_h <= top_clip || cy >= bot_clip) {
					continue;
				}
				float draw_y = MAX(cy, top_clip);
				float draw_end = MIN(cy + card_h, bot_clip);
				float draw_h = draw_end - draw_y;
				if (draw_h <= 4.0f) {
					continue;
				}

				Rect2 crect(pad + list_pad, draw_y, card_w, draw_h);
				std::get<4>(proj) = crect;

				const bool is_sel = (pidx == data->selected_project_idx);
				Color cbg = is_sel ? col_card_selected : (std::get<5>(proj) ? col_card_hover : col_card);
				Color strip_col =
					std::get<3>(proj) ? col_warn
								 : (is_sel ? col_accent
										   : (std::get<2>(proj) ? Color(0.95f, 0.78f, 0.20f, 1.0f)
															: Color(0.26f, 0.31f, 0.38f, 1.0f)));
				UIDraw::draw_header_banner(ci, crect, cbg, strip_col, 4.0f);

				if (font.is_valid() && draw_h >= 40.0f && card_w > 32.0f) {
					String title = std::get<2>(proj) ? (String::utf8("[★] ") + std::get<0>(proj)) : std::get<0>(proj);
					if (std::get<3>(proj)) {
						title += "  [Missing]";
					}
					const int ct_fs = CLAMP((int)Math::round(15.0f * dock_sc), 11, 28);
					const int cp_fs = CLAMP((int)Math::round(12.0f * dock_sc), 9, 22);
					font->draw_string(ci, Point2(crect.position.x + 16.0f, cy + card_h * 0.41f), title,
						HORIZONTAL_ALIGNMENT_LEFT, card_w - 28.0f, ct_fs,
						std::get<3>(proj) ? col_warn : col_text);
					font->draw_string(ci, Point2(crect.position.x + 16.0f, cy + card_h * 0.77f), std::get<1>(proj),
						HORIZONTAL_ALIGNMENT_LEFT, card_w - 28.0f, cp_fs, col_subtext);
				}
			}

			ui_scroll_draw(data->list_scroll, 
				ci, pad + list_rect.size.x - 8.0f, top_clip, inner_h, total_list_h, col_accent);
		}

		// Right Action Sidebar
		if (std::get<2>(data->layout)) {
			const float sx = sidebar_rect.position.x;
			const float sidebar_w = sidebar_rect.size.x;
			Renderer::canvas_item_add_rect(ci, sidebar_rect, col_sidebar);

			float sy = y + 12.0f;
			if (font.is_valid() && sidebar_w > 24.0f) {
				font->draw_string(ci, Point2(sx + 12.0f, sy + 14.0f), "ACTIONS",
					HORIZONTAL_ALIGNMENT_LEFT, sidebar_w - 24.0f, 12, col_subtext);
				sy += 24.0f;
			}

			const float sbtn_h = Math::round(34.0f * btn_sc);
			const float sbtn_gap = 8.0f;
			const float sbtn_w = MAX(0.0f, sidebar_w - 24.0f);
			for (uint32_t i = 0; i < data->sidebar_buttons.size(); i++) {
				UIButton& sbtn = data->sidebar_buttons[i];
				if (i + 1 == data->sidebar_buttons.size()) {
					float bottom_y = y + workspace_h - 12.0f - sbtn_h;
					if (bottom_y > sy + 8.0f) {
						sy = bottom_y;
					}
				}
				if (sy + sbtn_h <= y + workspace_h - 6.0f) {
					std::get<1>(sbtn) = Rect2(sx + 12.0f, sy, sbtn_w, sbtn_h);
					UIDraw::draw_button(ci, font, sbtn, 14);
				}
				else {
					std::get<1>(sbtn) = Rect2();
				}
				sy += sbtn_h + sbtn_gap;
			}
		}
		else {
			ui_buttons_clear_rects(data->sidebar_buttons);
		}
	}

	// 8. Bottom Status Bar
	const float status_y = H - pad - status_h;
	if (status_y > y) {
		Rect2 status_rect(pad, status_y, content_w, status_h);
		UIDraw::draw_header_banner(ci, status_rect, col_header, col_accent, 3.0f);
		if (font.is_valid() && content_w > 24.0f) {
			String count_badge =
				vformat("%d / %d projects", data->filtered_indices.size(), data->projects.size());
			float badge_w = MIN(160.0f, content_w * 0.3f);
			float msg_w = MAX(0.0f, content_w - badge_w - 32.0f);
			float sbase_y = UIDraw::centered_baseline_y(font, status_rect, 13);
			if (msg_w > 16.0f) {
				font->draw_string(ci, Point2(pad + 14.0f, sbase_y), data->status_text,
					HORIZONTAL_ALIGNMENT_LEFT, msg_w, 13, col_text);
			}
			font->draw_string(ci, Point2(pad + content_w - badge_w - 12.0f, sbase_y), count_badge,
				HORIZONTAL_ALIGNMENT_RIGHT, badge_w, 13, col_subtext);
		}
	}

	// 9. Inline Modal Dialog Overlay (New Project / Import / Scan)
	if (data->modal_mode != MODAL_NONE) {
		Renderer::canvas_item_add_rect(ci, Rect2(0, 0, W, H), Color(0.03f, 0.04f, 0.06f, 0.72f));

		const float mw = MIN(540.0f, MAX(240.0f, content_w - 24.0f));
		const float mh = (data->modal_mode == MODAL_NEW_PROJECT) ? 268.0f : 204.0f;
		const float mx = (W - mw) * 0.5f;
		const float my = MAX(20.0f, (H - mh) * 0.5f);
		data->modal_panel_rect = Rect2(mx, my, mw, mh);

		UIDraw::draw_bordered_rect(
			ci, data->modal_panel_rect, Color(0.13f, 0.15f, 0.19f, 1.0f), col_accent, 2.0f);

		String modal_title;
		String label_1;
		String label_2;
		if (data->modal_mode == MODAL_NEW_PROJECT) {
			modal_title = "CREATE NEW VOLTAIRE PROJECT";
			label_1 = "Project Name:";
			label_2 = "Parent Directory:";
		}
		else if (data->modal_mode == MODAL_IMPORT_PROJECT) {
			modal_title = "IMPORT EXISTING PROJECT";
			label_1 = "Project Folder or project.vltr Path:";
		}
		else {
			modal_title = "SCAN DIRECTORY FOR PROJECTS";
			label_1 = "Directory to Scan Recursively:";
		}

		float cy = my + 16.0f;
		const float inner_w = MAX(0.0f, mw - 36.0f);
		if (font.is_valid() && inner_w > 20.0f) {
			font->draw_string(ci, Point2(mx + 18.0f, cy + 16.0f), modal_title,
				HORIZONTAL_ALIGNMENT_LEFT, inner_w, 15, col_text);
		}
		cy += 28.0f;
		const Color modal_field_border(0.24f, 0.28f, 0.34f, 1.0f);
		Renderer::canvas_item_add_rect(
			ci, Rect2(mx + 18.0f, cy, inner_w, 1.0f), modal_field_border);
		cy += 14.0f;

		// Primary Field
		if (font.is_valid() && inner_w > 20.0f) {
			font->draw_string(ci, Point2(mx + 18.0f, cy + 12.0f), label_1,
				HORIZONTAL_ALIGNMENT_LEFT, inner_w, 13, col_subtext);
		}
		cy += 18.0f;
		std::get<0>(data->modal_primary_field) = Rect2(mx + 18.0f, cy, inner_w, 34.0f);
		ui_tf_draw(data->modal_primary_field, ci, font, data->active_field == FIELD_MODAL_PRIMARY, 14,
			col_search_bg, col_accent, modal_field_border);
		cy += 44.0f;

		// Secondary Field (New Project parent directory)
		if (data->modal_mode == MODAL_NEW_PROJECT) {
			if (font.is_valid() && inner_w > 20.0f) {
				font->draw_string(ci, Point2(mx + 18.0f, cy + 12.0f), label_2,
					HORIZONTAL_ALIGNMENT_LEFT, inner_w, 13, col_subtext);
			}
			cy += 18.0f;
			std::get<0>(data->modal_secondary_field) = Rect2(mx + 18.0f, cy, inner_w, 34.0f);
			ui_tf_draw(data->modal_secondary_field, ci, font, data->active_field == FIELD_MODAL_SECONDARY,
				14, col_search_bg, col_accent, modal_field_border);
			cy += 42.0f;
		}
		else {
			std::get<0>(data->modal_secondary_field) = Rect2();
		}

		// Modal error or target preview hint
		const float mbtn_w = 108.0f;
		const float mbtn_h = 34.0f;
		const float mbtn_gap = 8.0f;
		const float total_mbtns_w = data->modal_buttons.size() * (mbtn_w + mbtn_gap) - mbtn_gap;

		if (font.is_valid() && inner_w > 20.0f) {
			float hint_max_w = MAX(20.0f, inner_w - total_mbtns_w - 14.0f);
			if (!data->modal_error_text.is_empty()) {
				font->draw_string(ci, Point2(mx + 18.0f, my + mh - 24.0f), data->modal_error_text,
					HORIZONTAL_ALIGNMENT_LEFT, hint_max_w, 12, col_warn);
			}
			else if (data->modal_mode == MODAL_NEW_PROJECT) {
				String folder_slug = std::get<1>(data->modal_primary_field).strip_edges();
				String preview =
					std::get<1>(data->modal_secondary_field).strip_edges().path_join(folder_slug);
				font->draw_string(ci, Point2(mx + 18.0f, my + mh - 24.0f), preview,
					HORIZONTAL_ALIGNMENT_LEFT, hint_max_w, 12, col_subtext);
			}
		}

		// Modal Action Buttons (bottom-right)
		float mbtn_x = mx + mw - 18.0f - total_mbtns_w;
		float mbtn_y = my + mh - 16.0f - mbtn_h;
		for (uint32_t i = 0; i < data->modal_buttons.size(); i++) {
			std::get<1>(data->modal_buttons[i]) = Rect2(mbtn_x, mbtn_y, mbtn_w, mbtn_h);
			UIDraw::draw_button(ci, font, data->modal_buttons[i], 13);
			mbtn_x += mbtn_w + mbtn_gap;
		}
	}

	DisplayScale::draw_modal(ci, font, Size2(W, H));
}

void ProjectManager::finalize()
{
	if (!data) {
		return;
	}
	ui_ctx_teardown(data->ui, &ProjectManager::handle_input_event);
	memdelete(data);
	data = nullptr;
	_initialized = false;
}

void ProjectManager::_new_project()
{
	if (!data) {
		return;
	}
	data->modal_mode = MODAL_NEW_PROJECT;
	std::get<1>(data->modal_primary_field) = "New Voltaire Project";
	std::get<1>(data->modal_secondary_field) = _get_default_projects_dir();
	data->modal_error_text = String();
	data->active_field = FIELD_MODAL_PRIMARY;
	data->modal_buttons.clear();
	ui_buttons_add(data->modal_buttons, "Cancel", &ProjectManager::_cancel_modal);
	ui_buttons_add(data->modal_buttons, "Create", &ProjectManager::_confirm_modal);
	ui_buttons_add(data->modal_buttons, 
		"Create & Edit", &ProjectManager::_confirm_modal_and_edit, nullptr, true);
	std::get<8>(data->ui) = true;
}

void ProjectManager::_import_project()
{
	if (!data) {
		return;
	}
	data->modal_mode = MODAL_IMPORT_PROJECT;
	std::get<1>(data->modal_primary_field) = _get_default_projects_dir();
	std::get<1>(data->modal_secondary_field) = String();
	data->modal_error_text = String();
	data->active_field = FIELD_MODAL_PRIMARY;
	data->modal_buttons.clear();
	ui_buttons_add(data->modal_buttons, "Cancel", &ProjectManager::_cancel_modal);
	ui_buttons_add(data->modal_buttons, "Import", &ProjectManager::_confirm_modal, nullptr, true);
	std::get<8>(data->ui) = true;
}

void ProjectManager::_scan_projects()
{
	if (!data) {
		return;
	}
	data->modal_mode = MODAL_SCAN_PROJECTS;
	std::get<1>(data->modal_primary_field) = _get_default_projects_dir();
	std::get<1>(data->modal_secondary_field) = String();
	data->modal_error_text = String();
	data->active_field = FIELD_MODAL_PRIMARY;
	data->modal_buttons.clear();
	ui_buttons_add(data->modal_buttons, "Cancel", &ProjectManager::_cancel_modal);
	ui_buttons_add(data->modal_buttons, "Scan Folder", &ProjectManager::_confirm_modal, nullptr, true);
	std::get<8>(data->ui) = true;
}

void ProjectManager::_open_display_scale_modal()
{
	if (!data) {
		return;
	}
	data->modal_mode = MODAL_NONE;
	data->active_field = FIELD_NONE;
	DisplayScale::set_modal_open(!DisplayScale::is_modal_open());
	std::get<8>(data->ui) = true;
}

void ProjectManager::_open_donate_page()
{
	Error err = OS::shell_open("https://ko-fi.com/bendyland");
	if (data) {
		data->status_text = (err == OK) ? "Opened support page in browser."
										: "Support URL: https://ko-fi.com/bendyland";
		std::get<8>(data->ui) = true;
	}
}

void ProjectManager::_edit_selected_project()
{
	if (!_has_valid_selected_project()) {
		return;
	}
	const ProjectEntry& proj = data->projects[data->selected_project_idx];
	_ensure_project_build_script(std::get<1>(proj), std::get<0>(proj));
	data->pending_open_path = std::get<1>(proj);
	data->pending_open_name = std::get<0>(proj);
	data->pending_open_play = false;
}

void ProjectManager::_run_selected_project()
{
	if (!_has_valid_selected_project()) {
		return;
	}
	if (data->build_pid != 0) {
		data->status_text = vformat("Build in progress -- wait for %s to finish before running.", _primary_build_script_name());
		std::get<8>(data->ui) = true;
		return;
	}
	const ProjectEntry& proj = data->projects[data->selected_project_idx];
	_ensure_project_build_script(std::get<1>(proj), std::get<0>(proj));
	data->pending_open_path = std::get<1>(proj);
	data->pending_open_name = std::get<0>(proj);
	data->pending_open_play = true;
}

void ProjectManager::_build_selected_project()
{
	if (!_can_build_selected_project()) {
		return;
	}
	const ProjectEntry& proj = data->projects[data->selected_project_idx];
	String err_msg;
	ProcessID pid = 0;
	String log_path;
	if (!_start_project_build_process(
			std::get<1>(proj), std::get<0>(proj), &pid, &log_path, &err_msg)) {
		data->status_text = "Build error: " + err_msg;
		std::get<8>(data->ui) = true;
		return;
	}
	data->build_pid = pid;
	data->build_project_name = std::get<0>(proj);
	data->build_log_path = log_path;
	data->build_log_offset = 0;
	data->build_start_msec = OS::get_ticks_msec();
	data->status_text = vformat("Building '%s' via %s ...", data->build_project_name, _primary_build_script_name());
	for (uint32_t i = 0; i < data->sidebar_buttons.size(); i++) {
		if (std::get<2>(data->sidebar_buttons[i]) == &ProjectManager::_build_selected_project) {
			std::get<0>(data->sidebar_buttons[i]) = "Building...";
			std::get<7>(data->sidebar_buttons[i]) = true;
		}
	}
	std::get<8>(data->ui) = true;
}

void ProjectManager::_open_selected_folder()
{
	if (!_has_valid_selected_project()) {
		return;
	}
	const ProjectEntry& proj = data->projects[data->selected_project_idx];
	_ensure_project_build_script(std::get<1>(proj), std::get<0>(proj));
	Error err = OS::shell_show_in_file_manager(std::get<1>(proj), true);
	data->status_text = (err == OK) ? vformat("Opened folder: %s", std::get<1>(proj))
									: vformat("Could not open folder: %s", std::get<1>(proj));
	std::get<8>(data->ui) = true;
}

void ProjectManager::_toggle_favorite_selected()
{
	if (!_has_any_selected_project()) {
		return;
	}
	ProjectEntry& proj = data->projects[data->selected_project_idx];
	std::get<2>(proj) = !std::get<2>(proj);
	String target_path = std::get<1>(proj);
	save_projects();
	rebuild_filtered_list();
	for (uint32_t i = 0; i < data->projects.size(); i++) {
		if (std::get<1>(data->projects[i]) == target_path) {
			data->selected_project_idx = (int)i;
			break;
		}
	}
	data->status_text = std::get<2>(proj) ? vformat("Pinned '%s' to favorites.", std::get<0>(proj))
									  : vformat("Unpinned '%s' from favorites.", std::get<0>(proj));
	std::get<8>(data->ui) = true;
}

void ProjectManager::_remove_selected_project()
{
	if (!_has_any_selected_project()) {
		return;
	}
	String removed_name = std::get<0>(data->projects[data->selected_project_idx]);
	data->projects.remove_at(data->selected_project_idx);
	save_projects();
	rebuild_filtered_list();
	if (!data->filtered_indices.is_empty()) {
		data->selected_project_idx = data->filtered_indices[0];
	}
	else {
		data->selected_project_idx = -1;
	}
	data->status_text = vformat("Removed '%s' from project list.", removed_name);
	std::get<8>(data->ui) = true;
}

void ProjectManager::_quit_manager()
{
	::s_quit_requested = true;
}

void ProjectManager::_cancel_modal()
{
	if (!data) {
		return;
	}
	data->modal_mode = MODAL_NONE;
	data->active_field = FIELD_NONE;
	data->modal_error_text = String();
	data->modal_buttons.clear();
	std::get<8>(data->ui) = true;
}

void ProjectManager::_confirm_modal_and_edit()
{
	if (!data) {
		return;
	}
	_confirm_modal();
	if (data && data->modal_mode == MODAL_NONE && _has_valid_selected_project()) {
		_edit_selected_project();
	}
}

void ProjectManager::_confirm_modal()
{
	if (!data) {
		return;
	}

	auto register_project_dir = [&](const String& p_dir) -> int {
		String clean = p_dir.simplify_path();
		for (uint32_t i = 0; i < data->projects.size(); i++) {
			if (std::get<1>(data->projects[i]) == clean) {
				VoltaireProjectFile proj_data;
				if (_read_voltaire_project(clean, &proj_data)) {
					std::get<3>(data->projects[i]) = false;
					std::get<0>(data->projects[i]) = String::utf8(proj_data.config.project_name);
				}
				else {
					std::get<3>(data->projects[i]) = true;
					std::get<0>(data->projects[i]) = clean.get_file();
				}
				return (int)i;
			}
		}
		ProjectEntry entry;
		std::get<1>(entry) = clean;
		VoltaireProjectFile proj_data;
		if (_read_voltaire_project(std::get<1>(entry), &proj_data)) {
			std::get<3>(entry) = false;
			std::get<0>(entry) = String::utf8(proj_data.config.project_name);
		}
		else {
			std::get<3>(entry) = true;
			std::get<0>(entry) = std::get<1>(entry).get_file();
		}
		data->projects.push_back(entry);
		return (int)data->projects.size() - 1;
	};

	if (data->modal_mode == MODAL_NEW_PROJECT) {
		String proj_name = std::get<1>(data->modal_primary_field).strip_edges();
		String parent_dir = std::get<1>(data->modal_secondary_field).strip_edges().simplify_path();
		if (proj_name.is_empty()) {
			data->modal_error_text = "Project name cannot be empty.";
			std::get<8>(data->ui) = true;
			return;
		}
		if (parent_dir.is_empty()) {
			data->modal_error_text = "Parent directory cannot be empty.";
			std::get<8>(data->ui) = true;
			return;
		}
		String target_dir = parent_dir.path_join(proj_name);
		String proj_file = target_dir.path_join("project.vltr");
		if (FileAccess::exists(proj_file)) {
			data->modal_error_text = "A project already exists at that path.";
			std::get<8>(data->ui) = true;
			return;
		}
		Error dir_err = DirAccess::make_dir_recursive_absolute(target_dir);
		if (dir_err != OK && !DirAccess::dir_exists_absolute(target_dir)) {
			data->modal_error_text = "Failed to create project directory.";
			std::get<8>(data->ui) = true;
			return;
		}
		Ref<FileAccess> fa = FileAccess::open(proj_file, FileAccess::WRITE);
		if (fa.is_null()) {
			data->modal_error_text = "Failed to write project.vltr.";
			std::get<8>(data->ui) = true;
			return;
		}

		VoltaireProjectFile new_proj;
		vltr_project_init(&new_proj, proj_name.utf8().get_data(), "res://main.vscn");
		new_proj.header.flags |= PROJECT_FLAG_USE_3D;
		fa->store_buffer((const uint8_t*)&new_proj, sizeof(new_proj));
		fa->close();
		_ensure_project_build_script(target_dir, proj_name);
		_ensure_project_starter_game_source(target_dir, proj_name);

		int idx = register_project_dir(target_dir);
		save_projects();
		rebuild_filtered_list();
		data->selected_project_idx = idx;
		rebuild_filtered_list();

		data->status_text = vformat("Created project '%s' at %s", proj_name, target_dir);
		_cancel_modal();
		return;
	}

	if (data->modal_mode == MODAL_IMPORT_PROJECT) {
		VoltaireProjectFile tmp;
		String raw_path = std::get<1>(data->modal_primary_field).strip_edges().simplify_path();
		if (raw_path.is_empty() || !_read_voltaire_project(raw_path, &tmp)) {
			data->modal_error_text = "Invalid or missing project.vltr in directory.";
			std::get<8>(data->ui) = true;
			return;
		}
		int idx = register_project_dir(raw_path);
		_ensure_project_build_script(raw_path, std::get<0>(data->projects[idx]));
		save_projects();
		rebuild_filtered_list();
		data->selected_project_idx = idx;
		rebuild_filtered_list();
		data->status_text = vformat("Imported project '%s'.", std::get<0>(data->projects[idx]));
		_cancel_modal();
		return;
	}

	if (data->modal_mode == MODAL_SCAN_PROJECTS) {
		String scan_dir = std::get<1>(data->modal_primary_field).strip_edges().simplify_path();
		if (scan_dir.is_empty() || !DirAccess::dir_exists_absolute(scan_dir)) {
			data->modal_error_text = "Directory does not exist.";
			std::get<8>(data->ui) = true;
			return;
		}
		LocalVector<String> found;
		_scan_dir_for_projects(scan_dir, 0, 3, found);
		int added = 0;
		int last_idx = data->selected_project_idx;
		for (uint32_t i = 0; i < found.size(); i++) {
			uint32_t before = data->projects.size();
			last_idx = register_project_dir(found[i]);
			if (data->projects.size() > before) {
				added++;
			}
		}
		save_projects();
		rebuild_filtered_list();
		if (last_idx >= 0) {
			data->selected_project_idx = last_idx;
			rebuild_filtered_list();
		}
		data->status_text =
			vformat("Scanned %s: %d project(s) found (%d new).", scan_dir, found.size(), added);
		_cancel_modal();
		return;
	}
}

bool ProjectManager::_read_voltaire_project(const String& p_dir, VoltaireProjectFile* r_out)
{
	String file_path = p_dir.path_join("project.vltr");
	Ref<FileAccess> fa = FileAccess::open(file_path, FileAccess::READ);
	if (fa.is_null() || fa->get_length() < (int64_t)sizeof(VoltaireProjectFile)) {
		return false;
	}
	fa->get_buffer((uint8_t*)r_out, sizeof(VoltaireProjectFile));
	return vltr_project_valid(r_out);
}

#include "main/splash.gen.h"
#include "servers/display/display_server.h"
#include "servers/display/display_server.h"
#include "servers/display/display_server.h"
#include "servers/display/display_server.h"

// PRIVATE METHODS

// Properties


// Default configs

void EditorSettings::_set_initialized()
{
	if (_data_initialized) {
		initialized = true;
	}
}

static LocalVector<String> _get_skipped_locales()
{
	// Skip locales if Text server lack required features.
	LocalVector<String> locales_to_skip;
	if (!TS->has_feature(TextServer::FEATURE_BIDI_LAYOUT) ||
		!TS->has_feature(TextServer::FEATURE_SHAPING)) {
		locales_to_skip.push_back("ar"); // Arabic.
		locales_to_skip.push_back("fa"); // Persian.
		locales_to_skip.push_back("ur"); // Urdu.
	}
	if (!TS->has_feature(TextServer::FEATURE_BIDI_LAYOUT)) {
		locales_to_skip.push_back("he"); // Hebrew.
	}
	if (!TS->has_feature(TextServer::FEATURE_SHAPING)) {
		locales_to_skip.push_back("bn"); // Bengali.
		locales_to_skip.push_back("hi"); // Hindi.
		locales_to_skip.push_back("ml"); // Malayalam.
		locales_to_skip.push_back("si"); // Sinhala.
		locales_to_skip.push_back("ta"); // Tamil.
		locales_to_skip.push_back("te"); // Telugu.
	}
	return locales_to_skip;
}

String EditorSettings::_get_project_metadata_path()
{
	return EditorPaths::get_project_settings_dir().path_join(
		"project_metadata.cfg");
}

#ifndef DISABLE_DEPRECATED
void EditorSettings::_handle_setting_compatibility()
{
	// Remove deprecated settings.
	erase("interface/theme/preset");
	erase("network/connection/engine_version_update_mode");
	erase("run/output/always_open_output_on_play");
	erase("run/output/always_close_output_on_stop");
	erase("text_editor/theme/line_spacing"); // See GH-106137.
	erase("interface/editors/show_scene_tree_root_selection");
	erase("asset_library/available_urls"); // Workaround bugged settings treating the previous
										   // default as a modified value (see GH-118755).

	// Handle renamed settings.
	_rename_setting(
		"interface/editor/editor_language", "interface/editor/localization/editor_language");
	_rename_setting(
		"interface/editor/localize_settings", "interface/editor/localization/localize_settings");
	_rename_setting("interface/editor/dock_tab_style", "interface/editor/docks/dock_tab_style");
	_rename_setting(
		"interface/editor/bottom_dock_tab_style", "interface/editor/docks/bottom_dock_tab_style");
	_rename_setting("interface/editor/ui_layout_direction",
		"interface/editor/localization/ui_layout_direction");
	_rename_setting("interface/editor/display_scale", "interface/editor/appearance/display_scale");
	_rename_setting("interface/editor/custom_display_scale",
		"interface/editor/appearance/custom_display_scale");
	_rename_setting("interface/editor/editor_screen", "interface/editor/appearance/editor_screen");
	_rename_setting("interface/editor/tablet_driver", "interface/editor/input/tablet_driver");
	_rename_setting("interface/editor/project_manager_screen",
		"interface/editor/appearance/project_manager_screen");
	_rename_setting(
		"interface/editor/use_embedded_menu", "interface/editor/appearance/use_embedded_menu");
	_rename_setting("interface/editor/use_native_file_dialogs",
		"interface/editor/appearance/use_native_file_dialogs");
	_rename_setting(
		"interface/editor/expand_to_title", "interface/editor/appearance/expand_to_title");
	_rename_setting("interface/editor/main_font_size", "interface/editor/fonts/main_font_size");
	_rename_setting("interface/editor/code_font_size", "interface/editor/fonts/code_font_size");
	_rename_setting("interface/editor/main_font_custom_opentype_features",
		"interface/editor/fonts/main_font_custom_opentype_features");
	_rename_setting("interface/editor/code_font_contextual_ligatures",
		"interface/editor/fonts/code_font_contextual_ligatures");
	_rename_setting("interface/editor/code_font_custom_opentype_features",
		"interface/editor/fonts/code_font_custom_opentype_features");
	_rename_setting("interface/editor/code_font_custom_variations",
		"interface/editor/fonts/code_font_custom_variations");
	_rename_setting(
		"interface/editor/font_antialiasing", "interface/editor/fonts/font_antialiasing");
	_rename_setting("interface/editor/font_hinting", "interface/editor/fonts/font_hinting");
	_rename_setting("interface/editor/font_subpixel_positioning",
		"interface/editor/fonts/font_subpixel_positioning");
	_rename_setting("interface/editor/font_disable_embedded_bitmaps",
		"interface/editor/fonts/font_disable_embedded_bitmaps");
	_rename_setting("interface/editor/font_allow_msdf", "interface/editor/fonts/font_allow_msdf");
	_rename_setting("interface/editor/main_font", "interface/editor/fonts/main_font");
	_rename_setting("interface/editor/main_font_bold", "interface/editor/fonts/main_font_bold");
	_rename_setting("interface/editor/code_font", "interface/editor/fonts/code_font");
	_rename_setting("interface/editor/dragging_hover_wait_seconds",
		"interface/editor/timers/dragging_hover_wait_seconds");
	_rename_setting("interface/editor/separate_distraction_mode",
		"interface/editor/behavior/separate_distraction_mode");
	_rename_setting("interface/editor/automatically_open_screenshots",
		"interface/editor/behavior/automatically_open_screenshots");
	_rename_setting(
		"interface/editor/single_window_mode", "interface/editor/display/single_window_mode");
	_rename_setting("interface/editor/mouse_extra_buttons_navigate_history",
		"interface/editor/input/mouse_extra_buttons_navigate_history");
	_rename_setting("interface/editor/save_each_scene_on_quit",
		"interface/editor/behavior/save_each_scene_on_quit");
	_rename_setting(
		"interface/editor/save_on_focus_loss", "interface/editor/behavior/save_on_focus_loss");
	_rename_setting("interface/editor/accept_dialog_cancel_ok_buttons",
		"interface/editor/appearance/accept_dialog_cancel_ok_buttons");
	_rename_setting("interface/editor/show_internal_errors_in_toast_notifications",
		"interface/editor/behavior/show_internal_errors_in_toast_notifications");
	_rename_setting(
		"interface/editor/show_update_spinner", "interface/editor/appearance/show_update_spinner");
	_rename_setting("interface/editor/keep_screen_on", "interface/editor/display/keep_screen_on");
	_rename_setting("interface/editor/low_processor_mode_sleep_usec",
		"interface/editor/timers/low_processor_mode_sleep_usec");
	_rename_setting("interface/editor/unfocused_low_processor_mode_sleep_usec",
		"interface/editor/timers/unfocused_low_processor_mode_sleep_usec");
	_rename_setting("interface/editor/import_resources_when_unfocused",
		"interface/editor/behavior/import_resources_when_unfocused");
	_rename_setting("interface/editor/vsync_mode", "interface/editor/display/vsync_mode");
	_rename_setting(
		"interface/editor/update_continuously", "interface/editor/display/update_continuously");
	_rename_setting(
		"interface/editor/collapse_main_menu", "interface/editor/appearance/collapse_main_menu");
	_rename_setting("asset_library/use_threads", "asset_store/use_threads");
	_rename_setting("interface/editors/derive_script_globals_by_name",
		"docks/scene_tree/derive_script_globals_by_name");

	// Handle renamed shortcuts.
	_rename_shortcut("editor/editor_assetlib", "editor/editor_asset_store");
}

void EditorSettings::_rename_shortcut(const String& p_old_path, const String& p_new_path)
{
	if (!_data_initialized || !shortcuts.has(p_old_path)) {
		return;
	}
	if (!shortcuts.has(p_new_path)) {
		shortcuts[p_new_path] = shortcuts[p_old_path];
	}
	shortcuts.erase(p_old_path);
}
#endif

// PUBLIC METHODS

void EditorSettings::initialize()
{
	if (!_data_initialized) {
		_data_initialized = true;
		project_metadata_dirty = false;
		last_order = 0;
		save_changed_setting = true;
		optimize_save = true;
		project_metadata.instantiate();
		initialized = true;
	}
}

void EditorSettings::finalize()
{
	if (!_data_initialized) {
		return;
	}
	save();
	changed_settings = HashSet<String>();
	auto_language = String();
	project_metadata.unref();
	clipboard.unref();
	shortcuts = HashMap<String, Ref<Shortcut>>();
	builtin_action_overrides = HashMap<String, List<InputEvent>>();
	favorites = Vector<String>();
	favorite_properties = HashMap<String, PackedStringArray>();
	recent_dirs = Vector<String>();
#ifndef DISABLE_DEPRECATED
	compat_map = HashMap<String, String>();
#endif
	initialized = false;
	_data_initialized = false;
}

String EditorSettings::get_existing_settings_path()
{
	const String config_dir = EditorPaths::get_config_dir();
	int minor = VLTR_VERSION_MINOR;
	String filename;

	do {
		if (VLTR_VERSION_MAJOR == 4 && minor < 3) {
			// Minor version is used since 4.3, so special case to load older settings.
			filename = vformat("editor_settings-%d.tres", VLTR_VERSION_MAJOR);
			minor = -1;
		}
		else {
			filename = vformat("editor_settings-%d.%d.tres", VLTR_VERSION_MAJOR, minor);
			minor--;
		}
	} while (minor >= 0 && !FileAccess::exists(config_dir.path_join(filename)));
	return config_dir.path_join(filename);
}

String EditorSettings::get_newest_settings_path()
{
	const String config_file_name =
		vformat("editor_settings-%d.%d.tres", VLTR_VERSION_MAJOR, VLTR_VERSION_MINOR);
	return EditorPaths::get_config_dir().path_join(config_file_name);
}

void EditorSettings::init_shortcuts()
{
	ED_SHORTCUT("editor/open_search", TTRC("Focus Search/Filter Bar"),
		KeyModifierMask::CMD_OR_CTRL | Key::F);
}

void EditorSettings::save()
{
	if (!_data_initialized) {
		return;
	}

	changed_settings.clear();
	print_verbose("EditorSettings: Save OK!");
}

PackedStringArray EditorSettings::get_changed_settings()
{
	PackedStringArray arr;
	if (!_data_initialized) {
		return arr;
	}
	for (const String& setting : changed_settings) {
		arr.push_back(setting);
	}

	return arr;
}

bool EditorSettings::check_changed_settings_in_group(const String& p_setting_prefix)
{
	if (!_data_initialized) {
		return false;
	}
	for (const String& setting : changed_settings) {
		if (setting.begins_with(p_setting_prefix)) {
			return true;
		}
	}

	return false;
}

void EditorSettings::mark_setting_changed(const String& p_setting)
{
	if (!_data_initialized) {
		return;
	}
	changed_settings.insert(p_setting);
}

void EditorSettings::set_optimize_save(bool p_optimize)
{
	if (_data_initialized) {
		optimize_save = p_optimize;
	}
}

// Properties

// Metadata

void EditorSettings::save_project_metadata()
{
	if (!_data_initialized || !project_metadata_dirty) {
		return;
	}
	const String path = _get_project_metadata_path();
	Error err = project_metadata->save(path);
	ERR_FAIL_COND_MSG(err != OK, "Cannot save project metadata to file '" + path + "'.");
	project_metadata_dirty = false;
}

void EditorSettings::set_favorites_bind(const Vector<String>& p_favorites)
{
	if (!_data_initialized) {
		return;
	}
	favorites = p_favorites;
	String favorites_file;
	if (Engine::is_project_manager_hint()) {
		favorites_file = EditorPaths::get_config_dir().path_join("favorite_dirs");
	}
	else {
		favorites_file =
			EditorPaths::get_project_settings_dir().path_join("favorites");
	}
	Ref<FileAccess> f = FileAccess::open(favorites_file, FileAccess::WRITE);
	if (f.is_valid()) {
		for (int i = 0; i < favorites.size(); i++) {
			f->store_line(favorites[i]);
		}
	}
}

Vector<String> EditorSettings::get_favorites()
{
	return _data_initialized ? favorites : Vector<String>();
}

Vector<String> EditorSettings::get_favorite_folders()
{
	Vector<String> folder_favorites;
	if (!_data_initialized) {
		return folder_favorites;
	}
	folder_favorites.resize(favorites.size());
	String* folder_write = folder_favorites.ptrw();

	int i = 0;
	for (const String& fav : favorites) {
		if (fav.ends_with("/")) {
			folder_write[i] = fav;
			i++;
		}
	}
	folder_favorites.resize(i);
	return folder_favorites;
}

HashMap<String, PackedStringArray> EditorSettings::get_favorite_properties()
{
	return _data_initialized ? HashMap<String, PackedStringArray>(favorite_properties)
				: HashMap<String, PackedStringArray>();
}

void EditorSettings::set_recent_dirs(const Vector<String>& p_recent_dirs, bool p_update_file_dialog)
{
	if (p_update_file_dialog) {
		FileDialog::set_recent_list(p_recent_dirs);
	}
	set_recent_dirs_bind(p_recent_dirs);
}

void EditorSettings::set_recent_dirs_bind(const Vector<String>& p_recent_dirs)
{
	if (!_data_initialized) {
		return;
	}
	recent_dirs = p_recent_dirs;
	String recent_dirs_file;
	if (Engine::is_project_manager_hint()) {
		recent_dirs_file = EditorPaths::get_config_dir().path_join("recent_dirs");
	}
	else {
		recent_dirs_file =
			EditorPaths::get_project_settings_dir().path_join("recent_dirs");
	}
	Ref<FileAccess> f = FileAccess::open(recent_dirs_file, FileAccess::WRITE);
	if (f.is_valid()) {
		for (int i = 0; i < recent_dirs.size(); i++) {
			f->store_line(recent_dirs[i]);
		}
	}
}

Vector<String> EditorSettings::get_recent_dirs()
{
	return _data_initialized ? recent_dirs : Vector<String>();
}

HashMap<String, Color> EditorSettings::get_godot2_text_editor_theme()
{
	// Godot 2 is only a dark theme; it doesn't have a light theme counterpart.
	HashMap<String, Color> colors;
	colors["text_editor/theme/highlighting/symbol_color"] = Color(0.73, 0.87, 1.0);
	colors["text_editor/theme/highlighting/keyword_color"] = Color(1.0, 1.0, 0.7);
	colors["text_editor/theme/highlighting/control_flow_keyword_color"] = Color(1.0, 0.85, 0.7);
	colors["text_editor/theme/highlighting/base_type_color"] = Color(0.64, 1.0, 0.83);
	colors["text_editor/theme/highlighting/engine_type_color"] = Color(0.51, 0.83, 1.0);
	colors["text_editor/theme/highlighting/user_type_color"] = Color(0.42, 0.67, 0.93);
	colors["text_editor/theme/highlighting/comment_color"] = Color(0.4, 0.4, 0.4);
	colors["text_editor/theme/highlighting/doc_comment_color"] = Color(0.5, 0.6, 0.7);
	colors["text_editor/theme/highlighting/string_color"] = Color(0.94, 0.43, 0.75);
	colors["text_editor/theme/highlighting/string_placeholder_color"] = Color(1, 0.75, 0.4);
	colors["text_editor/theme/highlighting/background_color"] = Color(0.13, 0.12, 0.15);
	colors["text_editor/theme/highlighting/completion_background_color"] = Color(0.17, 0.16, 0.2);
	colors["text_editor/theme/highlighting/completion_selected_color"] = Color(0.26, 0.26, 0.27);
	colors["text_editor/theme/highlighting/completion_existing_color"] =
		Color(0.87, 0.87, 0.87, 0.13);
	colors["text_editor/theme/highlighting/completion_scroll_color"] = Color(1, 1, 1, 0.29);
	colors["text_editor/theme/highlighting/completion_scroll_hovered_color"] = Color(1, 1, 1, 0.4);
	colors["text_editor/theme/highlighting/completion_font_color"] = Color(0.67, 0.67, 0.67);
	colors["text_editor/theme/highlighting/text_color"] = Color(0.67, 0.67, 0.67);
	colors["text_editor/theme/highlighting/line_number_color"] = Color(0.67, 0.67, 0.67, 0.4);
	colors["text_editor/theme/highlighting/safe_line_number_color"] = Color(0.67, 0.78, 0.67, 0.6);
	colors["text_editor/theme/highlighting/caret_color"] = Color(0.67, 0.67, 0.67);
	colors["text_editor/theme/highlighting/caret_background_color"] = Color(0, 0, 0);
	colors["text_editor/theme/highlighting/text_selected_color"] = Color(0, 0, 0, 0);
	colors["text_editor/theme/highlighting/selection_color"] = Color(0.41, 0.61, 0.91, 0.35);
	colors["text_editor/theme/highlighting/brace_mismatch_color"] = Color(1, 0.2, 0.2);
	colors["text_editor/theme/highlighting/current_line_color"] = Color(0.3, 0.5, 0.8, 0.15);
	colors["text_editor/theme/highlighting/line_length_guideline_color"] =
		Color(0.3, 0.5, 0.8, 0.1);
	colors["text_editor/theme/highlighting/word_highlighted_color"] = Color(0.8, 0.9, 0.9, 0.15);
	colors["text_editor/theme/highlighting/number_color"] = Color(0.92, 0.58, 0.2);
	colors["text_editor/theme/highlighting/function_color"] = Color(0.4, 0.64, 0.81);
	colors["text_editor/theme/highlighting/member_variable_color"] = Color(0.9, 0.31, 0.35);
	colors["text_editor/theme/highlighting/mark_color"] = Color(1.0, 0.4, 0.4, 0.4);
	colors["text_editor/theme/highlighting/warning_color"] = Color(1.0, 0.8, 0.4, 0.1);
	colors["text_editor/theme/highlighting/bookmark_color"] = Color(0.08, 0.49, 0.98);
	colors["text_editor/theme/highlighting/breakpoint_color"] = Color(0.9, 0.29, 0.3);
	colors["text_editor/theme/highlighting/executing_line_color"] = Color(0.98, 0.89, 0.27);
	colors["text_editor/theme/highlighting/code_folding_color"] = Color(0.8, 0.8, 0.8, 0.8);
	colors["text_editor/theme/highlighting/folded_code_region_color"] =
		Color(0.68, 0.46, 0.77, 0.2);
	colors["text_editor/theme/highlighting/search_result_color"] = Color(0.05, 0.25, 0.05, 1);
	colors["text_editor/theme/highlighting/search_result_border_color"] =
		Color(0.41, 0.61, 0.91, 0.38);
	colors["text_editor/theme/highlighting/gdscript/function_definition_color"] =
		Color(0.4, 0.9, 1.0);

	colors["text_editor/theme/highlighting/gdscript/global_function_color"] =
		Color(0.64, 0.64, 0.96);
	colors["text_editor/theme/highlighting/gdscript/node_path_color"] = Color(0.72, 0.77, 0.49);
	colors["text_editor/theme/highlighting/gdscript/node_reference_color"] =
		Color(0.39, 0.76, 0.35);
	colors["text_editor/theme/highlighting/gdscript/annotation_color"] = Color(1.0, 0.7, 0.45);
	colors["text_editor/theme/highlighting/gdscript/string_name_color"] = Color(1.0, 0.76, 0.65);
	colors["text_editor/theme/highlighting/comment_markers/critical_color"] =
		Color(0.77, 0.35, 0.35);
	colors["text_editor/theme/highlighting/comment_markers/warning_color"] =
		Color(0.72, 0.61, 0.48);
	colors["text_editor/theme/highlighting/comment_markers/notice_color"] = Color(0.56, 0.67, 0.51);
	return colors;
}

bool EditorSettings::is_default_text_editor_theme(const String& p_theme_name)
{
	return p_theme_name == "default" || p_theme_name == "godot 2" || p_theme_name == "custom";
}

Vector<String> EditorSettings::get_script_templates(
	const String& p_extension, const String& p_custom_path)
{
	Vector<String> templates;
	String template_dir = EditorPaths::get_script_templates_dir();
	if (!p_custom_path.is_empty()) {
		template_dir = p_custom_path;
	}
	Ref<DirAccess> d = DirAccess::open(template_dir);
	if (d.is_valid()) {
		d->list_dir_begin();
		String file = d->get_next();
		while (!file.is_empty()) {
			if (file.get_extension() == p_extension) {
				templates.push_back(file.get_basename());
			}
			file = d->get_next();
		}
		d->list_dir_end();
	}
	return templates;
}

String EditorSettings::get_editor_layouts_config()
{
	return EditorPaths::get_config_dir().path_join("editor_layouts.cfg");
}

float EditorSettings::get_auto_display_scale()
{
#ifdef LINUXBSD_ENABLED
	if (DisplayServer::get_name() == "Wayland") {
		float main_window_scale = DisplayServer::screen_get_scale(
			DisplayServerEnums::SCREEN_OF_MAIN_WINDOW);

		if (DisplayServer::get_screen_count() == 1 ||
			Math::fract(main_window_scale) != 0) {
			// If we have a single screen or the screen of the window is fractional, all
			// bets are off. At this point, let's just return the current's window scale,
			// which is special-cased to the scale of `DisplayServerEnums::SCREEN_OF_MAIN_WINDOW`.
			return main_window_scale;
		}

		// If the above branch didn't fire, fractional scaling isn't going to work
		// properly anyways (we're need the ability to change the UI scale at runtime).
		// At this point it's more convenient to "supersample" like we do with other
		// platforms, hoping that the user is only using integer-scaled screens.
		return DisplayServer::screen_get_max_scale();
	}
#endif

#if defined(MACOS_ENABLED) || defined(ANDROID_ENABLED)
	return DisplayServer::screen_get_max_scale();
#else
	const int screen = DisplayServer::window_get_current_screen();

	if (DisplayServer::screen_get_size(screen) == Vector2i()) {
		// Invalid screen size, skip.
		return 1.0;
	}

#if defined(WINDOWS_ENABLED)
	return DisplayServer::screen_get_dpi(screen) / 96.0;
#else
	// Use the smallest dimension to use a correct display scale on portrait displays.
	const int smallest_dimension = MIN(DisplayServer::screen_get_size(screen).x,
		DisplayServer::screen_get_size(screen).y);
	if (DisplayServer::screen_get_dpi(screen) >= 192 &&
		smallest_dimension >= 1400) {
		// hiDPI display.
		return 2.0;
	}
	else if (smallest_dimension >= 1700) {
		// Likely a hiDPI display, but we aren't certain due to the returned DPI.
		// Use an intermediate scale to handle this situation.
		return 1.5;
	}
	else if (smallest_dimension <= 800) {
		// Small loDPI display. Use a smaller display scale so that editor elements fit more easily.
		// Icons won't look great, but this is better than having editor elements overflow from its
		// window.
		return 0.75;
	}
	return 1.0;
#endif // defined(WINDOWS_ENABLED)

#endif // defined(MACOS_ENABLED) || defined(ANDROID_ENABLED)
}

// Shortcuts

void EditorSettings::_add_shortcut_default(const String& p_path, const Ref<Shortcut>& p_shortcut)
{
	if (_data_initialized) {
		shortcuts[p_path] = p_shortcut;
	}
}

void EditorSettings::remove_shortcut(const String& p_path)
{
	if (_data_initialized) {
		shortcuts.erase(p_path);
	}
}

bool EditorSettings::is_shortcut(const String& p_path, const InputEvent& p_event)
{
	if (!_data_initialized) {
		return false;
	}
	HashMap<String, Ref<Shortcut>>::ConstIterator E = shortcuts.find(p_path);
	ERR_FAIL_COND_V_MSG(!E, false, "Unknown Shortcut: " + p_path + ".");

	return E->value->matches_event(p_event);
}

bool EditorSettings::has_shortcut(const String& p_path)
{
	return get_shortcut(p_path).is_valid();
}

Ref<Shortcut> EditorSettings::get_shortcut(const String& p_path)
{
	if (!_data_initialized) {
		return Ref<Shortcut>();
	}
	HashMap<String, Ref<Shortcut>>::ConstIterator SC = shortcuts.find(p_path);
	if (SC) {
		return SC->value;
	}

	// If no shortcut with the provided name is found in the list, check the built-in shortcuts.
	// Use the first item in the action list for the shortcut event, since a shortcut can only have
	// 1 linked event.

	Ref<Shortcut> sc;
	HashMap<String, List<InputEvent>>::ConstIterator builtin_override =
		builtin_action_overrides.find(p_path);
	if (builtin_override) {
		sc.instantiate();
		sc->set_events_list(&builtin_override->value);
		sc->set_name(InputMap::get_builtin_display_name(p_path));
	}

	// If there was no override, check the default builtins to see if it has an InputEvent for the
	// provided name.
	if (sc.is_null()) {
		HashMap<String, List<InputEvent>>::ConstIterator builtin_default =
			InputMap::get_builtins_with_feature_overrides_applied().find(p_path);
		if (builtin_default) {
			sc.instantiate();
			sc->set_events_list(&builtin_default->value);
			sc->set_name(InputMap::get_builtin_display_name(p_path));
		}
	}

	if (sc.is_valid()) {
		// Add the shortcut to the list.
		shortcuts[p_path] = sc;
		return sc;
	}

	return Ref<Shortcut>();
}

Vector<String> EditorSettings::_get_shortcut_list()
{
	List<String> shortcut_list;
	get_shortcut_list(&shortcut_list);
	Vector<String> ret;
	for (const String& shortcut : shortcut_list) {
		ret.push_back(shortcut);
	}
	return ret;
}

void EditorSettings::get_shortcut_list(List<String>* r_shortcuts)
{
	if (!_data_initialized) {
		return;
	}
	for (const KeyValue<String, Ref<Shortcut>>& E : shortcuts) {
		r_shortcuts->push_back(E.key);
	}
}

Ref<Shortcut> ED_GET_SHORTCUT(const String& p_path)
{
	ERR_FAIL_COND_V_MSG(
		!EditorSettings::is_initialized(), nullptr, "EditorSettings not instantiated yet.");

	Ref<Shortcut> sc = EditorSettings::get_shortcut(p_path);

	ERR_FAIL_COND_V_MSG(sc.is_null(), sc, "Used ED_GET_SHORTCUT with invalid shortcut: " + p_path);

	return sc;
}

void ED_SHORTCUT_OVERRIDE(
	const String& p_path, const String& p_feature, Key p_keycode, bool p_physical)
{
	if (!EditorSettings::is_initialized()) {
		return;
	}

	Ref<Shortcut> sc = EditorSettings::get_shortcut(p_path);
	ERR_FAIL_COND_MSG(sc.is_null(), "Used ED_SHORTCUT_OVERRIDE with invalid shortcut: " + p_path);

	PackedInt32Array arr;
	arr.push_back((int32_t)p_keycode);

	ED_SHORTCUT_OVERRIDE_ARRAY(p_path, p_feature, arr, p_physical);
}

Ref<Shortcut> ED_SHORTCUT(
	const String& p_path, const String& p_name, Key p_keycode, bool p_physical)
{
	PackedInt32Array arr;
	arr.push_back((int32_t)p_keycode);
	return ED_SHORTCUT_ARRAY(p_path, p_name, arr, p_physical);
}

void EditorSettings::_rename_setting(const String& p_old_name, const String& p_new_name) {}

void EditorSettings::erase(const String& p_setting) {}

bool EditorSettings::has_setting(const String& p_setting) { return false; }

String EditorSettings::get_language() { return String(); }

void EditorSettings::set_favorites(const Vector<String>& p_favorites, bool p_update_file_dialog) {}

void EditorSettings::set_favorite_properties(
	const HashMap<String, PackedStringArray>& p_favorite_properties)
{
}

void EditorSettings::notify_changes() {}

void ED_SHORTCUT_OVERRIDE_ARRAY(const String& p_path, const String& p_feature,
	const PackedInt32Array& p_keycodes, bool p_physical)
{
}

Ref<Shortcut> ED_SHORTCUT_ARRAY(
	const String& p_path, const String& p_name, const PackedInt32Array& p_keycodes, bool p_physical)
{
	Ref<Shortcut> s = memnew(Shortcut);
	return s;
}

#include "servers/display/display_server.h"

float EditorScale::_scale = 1.0f;

void EditorScale::set_scale(float p_scale) {
	_scale = p_scale;
}

float EditorScale::get_scale() {
	return _scale;
}

#include "servers/display/display_server.h"

#include "main/splash.gen.h"
#include "editor/translations/editor_translations.gen.h"
#include "main/splash.gen.h"
#include "editor/translations/property_translations.gen.h"

Vector<String> get_editor_locales() {
	Vector<String> locales;

	for (const EditorTranslationList *etl = _editor_translations; etl->data; etl++) {
		const String &locale = etl->lang;
		locales.push_back(locale);
	}

	return locales;
}

static void _load(const Ref<TranslationDomain> p_domain, const String &p_locale, const EditorTranslationList *p_etl) {
	for (const EditorTranslationList *etl = p_etl; etl->data; etl++) {
		if (etl->lang == p_locale) {
			LocalVector<uint8_t> data;
			data.resize_uninitialized(etl->uncomp_size);
			const int64_t ret = Compression::decompress(data.ptr(), etl->uncomp_size, etl->data, etl->comp_size, Compression::MODE_DEFLATE);
			ERR_FAIL_COND_MSG(ret == -1, "Compressed file is corrupt.");

			Ref<FileAccessMemory> fa;
			fa.instantiate();
			fa->open_custom(data.ptr(), data.size());

			Ref<Translation> tr = ResourceLoader::load_translation(fa);
			if (tr.is_valid()) {
				tr->set_locale(etl->lang);
				p_domain->add_translation(tr);
				break;
			}
		}
	}
}

void load_editor_translations(const String &p_locale) {
	Ref<TranslationDomain> domain;

	domain = TranslationServer::get_editor_domain();
	domain->clear();
	_load(domain, p_locale, _editor_translations);
	_load(domain, p_locale, _extractable_translations);

	domain = TranslationServer::get_property_domain();
	domain->clear();
	_load(domain, p_locale, _property_translations);
}

void load_doc_translations(const String &p_locale) {
	const Ref<TranslationDomain> domain = TranslationServer::get_doc_domain();
	domain->clear();
	_load(domain, p_locale, _doc_translations);
}

Vector<Vector<String>> get_extractable_message_list() {
	Vector<Vector<String>> list;

	for (const EditorTranslationList *etl = _extractable_translations; etl->data; etl++) {
		if (strcmp(etl->lang, "source")) {
			continue;
		}

		LocalVector<uint8_t> data;
		data.resize_uninitialized(etl->uncomp_size);
		const int64_t ret = Compression::decompress(data.ptr(), etl->uncomp_size, etl->data, etl->comp_size, Compression::MODE_DEFLATE);
		ERR_FAIL_COND_V_MSG(ret == -1, list, "Compressed file is corrupt.");

		Ref<FileAccessMemory> fa;
		fa.instantiate();
		fa->open_custom(data.ptr(), data.size());

		// Taken from TranslationLoaderPO, modified to work specifically with POTs.
		{
			const String path = fa->get_path();

			fa->seek(0);

			enum Status {
				STATUS_NONE,
				STATUS_READING_ID,
				STATUS_READING_STRING,
				STATUS_READING_CONTEXT,
				STATUS_READING_PLURAL,
			};

			Status status = STATUS_NONE;

			String msg_id;
			String msg_id_plural;
			String msg_context;

			int line = 1;
			bool entered_context = false;
			bool is_eof = false;

			while (!is_eof) {
				String l = fa->get_line().strip_edges();
				is_eof = fa->eof_reached();

				// If we reached last line and it's not a content line, break, otherwise let processing that last loop.
				if (is_eof && l.is_empty()) {
					if (status == STATUS_READING_ID || status == STATUS_READING_CONTEXT || status == STATUS_READING_PLURAL) {
						ERR_FAIL_V_MSG(Vector<Vector<String>>(), "Unexpected EOF while reading POT file at: " + path + ":" + itos(line));
					} else {
						break;
					}
				}

				if (l.begins_with("msgctxt")) {
					ERR_FAIL_COND_V_MSG(status != STATUS_READING_STRING && status != STATUS_READING_PLURAL, Vector<Vector<String>>(),
							"Unexpected 'msgctxt', was expecting 'msgid_plural' or 'msgstr' before 'msgctxt' while parsing: " + path + ":" + itos(line));

					// In POT files, "msgctxt" appears before "msgid". If we encounter a "msgctxt", we add what we have read
					// and set "entered_context" to true to prevent adding twice.
					if (!msg_id.is_empty()) {
						Vector<String> msgs;
						msgs.push_back(msg_id);
						msgs.push_back(msg_context);
						msgs.push_back(msg_id_plural);
						list.push_back(msgs);
					}
					msg_context = "";
					l = l.substr(7).strip_edges();
					status = STATUS_READING_CONTEXT;
					entered_context = true;
				}

				if (l.begins_with("msgid_plural")) {
					if (status != STATUS_READING_ID) {
						ERR_FAIL_V_MSG(Vector<Vector<String>>(), "Unexpected 'msgid_plural', was expecting 'msgid' before 'msgid_plural' while parsing: " + path + ":" + itos(line));
					}
					l = l.substr(12).strip_edges();
					status = STATUS_READING_PLURAL;
				} else if (l.begins_with("msgid")) {
					ERR_FAIL_COND_V_MSG(status == STATUS_READING_ID, Vector<Vector<String>>(), "Unexpected 'msgid', was expecting 'msgstr' while parsing: " + path + ":" + itos(line));

					if (!msg_id.is_empty() && !entered_context) {
						Vector<String> msgs;
						msgs.push_back(msg_id);
						msgs.push_back(msg_context);
						msgs.push_back(msg_id_plural);
						list.push_back(msgs);
					}

					l = l.substr(5).strip_edges();
					status = STATUS_READING_ID;
					// If we did not encounter msgctxt, we reset context to empty to reset it.
					if (!entered_context) {
						msg_context = "";
					}
					msg_id = "";
					msg_id_plural = "";
					entered_context = false;
				}

				if (l.begins_with("msgstr[")) {
					ERR_FAIL_COND_V_MSG(status != STATUS_READING_PLURAL, Vector<Vector<String>>(),
							"Unexpected 'msgstr[]', was expecting 'msgid_plural' before 'msgstr[]' while parsing: " + path + ":" + itos(line));
					l = l.substr(9).strip_edges();
				} else if (l.begins_with("msgstr")) {
					ERR_FAIL_COND_V_MSG(status != STATUS_READING_ID, Vector<Vector<String>>(),
							"Unexpected 'msgstr', was expecting 'msgid' before 'msgstr' while parsing: " + path + ":" + itos(line));
					l = l.substr(6).strip_edges();
					status = STATUS_READING_STRING;
				}

				if (l.is_empty() || l.begins_with("#")) {
					line++;
					continue; // Nothing to read or comment.
				}

				ERR_FAIL_COND_V_MSG(!l.begins_with("\"") || status == STATUS_NONE, Vector<Vector<String>>(), "Invalid line '" + l + "' while parsing: " + path + ":" + itos(line));

				l = l.substr(1);
				// Find final quote, ignoring escaped ones (\").
				// The escape_next logic is necessary to properly parse things like \\"
				// where the backslash is the one being escaped, not the quote.
				int end_pos = -1;
				bool escape_next = false;
				for (int i = 0; i < l.length(); i++) {
					if (l[i] == '\\' && !escape_next) {
						escape_next = true;
						continue;
					}

					if (l[i] == '"' && !escape_next) {
						end_pos = i;
						break;
					}

					escape_next = false;
				}

				ERR_FAIL_COND_V_MSG(end_pos == -1, Vector<Vector<String>>(), "Expected '\"' at end of message while parsing: " + path + ":" + itos(line));

				l = l.substr(0, end_pos);
				l = l.c_unescape();

				if (status == STATUS_READING_ID) {
					msg_id += l;
				} else if (status == STATUS_READING_CONTEXT) {
					msg_context += l;
				} else if (status == STATUS_READING_PLURAL) {
					msg_id_plural += l;
				}

				line++;
			}
		}
	}

	return list;
}

#include "servers/display/display_server.h"
#include "servers/display/display_server.h"

int EditorFileSystem::nb_files_total = 0;
EditorFileSystem::ScannedDirectory* EditorFileSystem::first_scan_root_dir = nullptr;

// the name is the version, to keep compatibility with different versions of Godot
#define CACHE_FILE_NAME "filesystem_cache10"

int EditorFileSystemDirectory::find_file_index(const String& p_file) const
{
	for (int i = 0; i < files.size(); i++) {
		if (std::get<0>(*(files[i])) == p_file) {
			return i;
		}
	}
	return -1;
}

int EditorFileSystemDirectory::find_dir_index(const String& p_dir) const
{
	for (int i = 0; i < subdirs.size(); i++) {
		if (subdirs[i]->name == p_dir) {
			return i;
		}
	}

	return -1;
}

void EditorFileSystemDirectory::force_update()
{
	// We set modified_time to 0 to force `EditorFileSystem::_scan_fs_changes` to search changes in
	// the directory
	modified_time = 0;
}

int EditorFileSystemDirectory::get_subdir_count() const { return subdirs.size(); }

EditorFileSystemDirectory* EditorFileSystemDirectory::get_subdir(int p_idx)
{
	ERR_FAIL_INDEX_V(p_idx, subdirs.size(), nullptr);
	return subdirs[p_idx];
}

int EditorFileSystemDirectory::get_file_count() const { return files.size(); }

String EditorFileSystemDirectory::get_file(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, files.size(), "");

	return std::get<0>(*(files[p_idx]));
}

String EditorFileSystemDirectory::get_path() const
{
	int parents = 0;
	const EditorFileSystemDirectory* efd = this;
	// Determine the level of nesting.
	while (efd->parent) {
		parents++;
		efd = efd->parent;
	}

	if (parents == 0) {
		return "res://";
	}

	// Using PackedStringArray, because the path is built in reverse order.
	PackedStringArray path_bits;
	// Allocate an array based on nesting. It will store path bits.
	path_bits.resize(parents + 2); // Last String is empty, so paths end with /.
	String* path_write = path_bits.ptrw();
	path_write[0] = "res:/";

	efd = this;
	for (int i = parents; i > 0; i--) {
		path_write[i] = efd->name;
		efd = efd->parent;
	}
	return String("/").join(path_bits);
}

String EditorFileSystemDirectory::get_file_path(int p_idx) const
{
	return get_path().path_join(get_file(p_idx));
}

ResourceUID::ID EditorFileSystemDirectory::get_file_uid(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, files.size(), ResourceUID::INVALID_ID);
	return std::get<3>(*(files[p_idx]));
}

Vector<String> EditorFileSystemDirectory::get_file_deps(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, files.size(), Vector<String>());
	Vector<String> deps;

	for (int i = 0; i < std::get<10>(*(files[p_idx])).size(); i++) {
		String dep = std::get<10>(*(files[p_idx]))[i];
		int sep_idx = dep.find("::"); // may contain type information, unwanted
		if (sep_idx != -1) {
			dep = dep.substr(0, sep_idx);
		}
		ResourceUID::ID uid = ResourceUID::text_to_id(dep);
		if (uid != ResourceUID::INVALID_ID) {
			// return proper dependency resource from uid
			if (ResourceUID::has_id(uid)) {
				dep = ResourceUID::get_id_path(uid);
			}
			else {
				continue;
			}
		}
		deps.push_back(dep);
	}
	return deps;
}

bool EditorFileSystemDirectory::get_file_import_is_valid(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, files.size(), false);
	return std::get<8>(*(files[p_idx]));
}

uint64_t EditorFileSystemDirectory::get_file_modified_time(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, files.size(), 0);
	return std::get<4>(*(files[p_idx]));
}

uint64_t EditorFileSystemDirectory::get_file_import_modified_time(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, files.size(), 0);
	return std::get<5>(*(files[p_idx]));
}

String EditorFileSystemDirectory::get_file_script_class_name(int) const { return String(); }
String EditorFileSystemDirectory::get_file_script_class_extends(int) const { return String(); }
String EditorFileSystemDirectory::get_file_script_class_icon_path(int) const { return String(); }
String EditorFileSystemDirectory::get_file_icon_path(int) const { return String(); }

String EditorFileSystemDirectory::get_file_type(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, files.size(), "");
	return std::get<1>(*(files[p_idx]));
}

String EditorFileSystemDirectory::get_file_resource_script_class(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, files.size(), "");
	return std::get<2>(*(files[p_idx]));
}

String EditorFileSystemDirectory::get_name() { return name; }

EditorFileSystemDirectory* EditorFileSystemDirectory::get_parent() { return parent; }

EditorFileSystemDirectory::EditorFileSystemDirectory()
{
	modified_time = 0;
	parent = nullptr;
}

EditorFileSystemDirectory::~EditorFileSystemDirectory()
{
	for (EditorFileSystemDirectory::FileInfo* fi : files) {
		memdelete(fi);
	}

	for (EditorFileSystemDirectory* dir : subdirs) {
		memdelete(dir);
	}
}

EditorFileSystem::ScannedDirectory::~ScannedDirectory()
{
	for (ScannedDirectory* dir : subdirs) {
		memdelete(dir);
	}
}

void EditorFileSystem::_load_first_scan_root_dir()
{
	Ref<DirAccess> d = DirAccess::create(DirAccess::ACCESS_RESOURCES);
	first_scan_root_dir = memnew(ScannedDirectory);
	first_scan_root_dir->full_path = "res://";

	nb_files_total = _scan_new_dir(first_scan_root_dir, d);
}

void EditorFileSystem::scan_for_uid()
{
	// Load file structure into memory.
	_load_first_scan_root_dir();

	// Load extensions for which an .import should exists.
	List<String> extensionsl;
	HashSet<String> import_extensions;
	ResourceFormatImporter::get_recognized_extensions(&extensionsl);
	for (const String& E : extensionsl) {
		import_extensions.insert(E);
	}

	// Scan the file system to load uid.
	_scan_for_uid_directory(first_scan_root_dir, import_extensions);

	// It's done, resetting the callback method to prevent a second scan.
	ResourceUID::scan_for_uid_on_startup = nullptr;
}

void EditorFileSystem::_scan_for_uid_directory(
	const ScannedDirectory* p_scan_dir, const HashSet<String>& p_import_extensions)
{
	for (ScannedDirectory* scan_sub_dir : p_scan_dir->subdirs) {
		_scan_for_uid_directory(scan_sub_dir, p_import_extensions);
	}

	for (const String& scan_file : p_scan_dir->files) {
		const String ext = scan_file.get_extension().to_lower();

		if (ext == "uid" || ext == "import") {
			continue;
		}

		const String path = p_scan_dir->full_path.path_join(scan_file);
		ResourceUID::ID uid = ResourceUID::INVALID_ID;
		if (p_import_extensions.has(ext)) {
			if (FileAccess::exists(path + ".import")) {
				uid = ResourceFormatImporter::get_resource_uid(path);
			}
		}
		else {
			uid = ResourceLoader::get_resource_uid(path);
		}

		if (uid != ResourceUID::INVALID_ID) {
			if (!ResourceUID::has_id(uid)) {
				ResourceUID::add_id(uid, path);
			}
		}
	}
}

void EditorFileSystem::_save_filesystem_cache()
{
	group_file_cache.clear();

	String fscache =
		EditorPaths::get_project_settings_dir().path_join(CACHE_FILE_NAME);

	Ref<FileAccess> f = FileAccess::open(fscache, FileAccess::WRITE);
	ERR_FAIL_COND_MSG(
		f.is_null(), "Cannot create file '" + fscache + "'. Check user write permissions.");

	f->store_line(filesystem_settings_version_for_import);
	_save_filesystem_cache(filesystem, f);
}

bool EditorFileSystem::_is_test_for_reimport_needed(const String& p_path,
	uint64_t p_last_modification_time, uint64_t p_modification_time,
	uint64_t p_last_import_modification_time, uint64_t p_import_modification_time,
	const Vector<String>& p_import_dest_paths)
{
	// The idea here is to trust the cache. If the last modification times in the cache correspond
	// to the last modification times of the files on disk, it means the files have not changed
	// since the last import, and the files in .godot/imported (p_import_dest_paths) should all be
	// valid.
	if (p_last_modification_time != p_modification_time) {
		return true;
	}
	if (p_last_import_modification_time != p_import_modification_time) {
		return true;
	}
	if (reimport_on_missing_imported_files) {
		for (const String& path : p_import_dest_paths) {
			if (!FileAccess::exists(path)) {
				return true;
			}
		}
	}
	return false;
}

int EditorFileSystem::_scan_new_dir(ScannedDirectory* p_dir, Ref<DirAccess>& da)
{
	List<String> dirs;
	List<String> files;

	String cd = da->get_current_dir();

	da->list_dir_begin();
	while (true) {
		String f = da->get_next();
		if (f.is_empty()) {
			break;
		}

		if (da->current_is_hidden()) {
			continue;
		}

		if (da->current_is_dir()) {
			if (f.begins_with(".")) { // Ignore special and . / ..
				continue;
			}

			if (_should_skip_directory(cd.path_join(f))) {
				continue;
			}

			dirs.push_back(f);

		}
		else {
			files.push_back(f);
		}
	}

	da->list_dir_end();

	auto fn_cmp = [](const String& p_a, const String& p_b) { return p_a.filenocasecmp_to(p_b) < 0; };
	dirs.sort_custom<decltype(fn_cmp)>(fn_cmp);
	files.sort_custom<decltype(fn_cmp)>(fn_cmp);

	int nb_files_total_scan = 0;

	for (const String& dir : dirs) {
		if (da->change_dir(dir) == OK) {
			String d = da->get_current_dir();

			if (d == cd || !d.begins_with(cd)) {
				da->change_dir(cd); // avoid recursion
			}
			else {
				ScannedDirectory* sd = memnew(ScannedDirectory);
				sd->name = dir;
				sd->full_path = p_dir->full_path.path_join(sd->name);

				nb_files_total_scan += _scan_new_dir(sd, da);

				p_dir->subdirs.push_back(sd);

				da->change_dir("..");
			}
		}
		else {
			ERR_PRINT("Cannot go into subdir '" + dir + "'.");
		}
	}

	p_dir->files = files;
	nb_files_total_scan += files.size();

	return nb_files_total_scan;
}

void EditorFileSystem::_process_removed_files(const HashSet<String>& p_processed_files) {}

void EditorFileSystem::_delete_internal_files(const String& p_file)
{
	if (FileAccess::exists(p_file + ".import")) {
		List<String> paths;
		ResourceFormatImporter::get_internal_resource_path_list(p_file, &paths);
		Ref<DirAccess> da = DirAccess::create(DirAccess::ACCESS_RESOURCES);
		for (const String& E : paths) {
			da->remove(E);
		}
		da->remove(p_file + ".import");
	}
	if (FileAccess::exists(p_file + ".uid")) {
		DirAccess::remove_absolute(p_file + ".uid");
	}
}

int EditorFileSystem::_insert_actions_delete_files_directory(EditorFileSystemDirectory* p_dir)
{
	int nb_files = 0;
	nb_files += p_dir->files.size();

	for (EditorFileSystemDirectory* sub_dir : p_dir->subdirs) {
		nb_files += _insert_actions_delete_files_directory(sub_dir);
	}

	return nb_files;
}

String EditorFileSystem::_get_file_by_class_name(EditorFileSystemDirectory* p_dir,
	const String& p_class_name, EditorFileSystemDirectory::FileInfo*& r_file_info)
{
	if (p_class_name.is_empty() && !p_dir->files.is_empty()) {
		r_file_info = p_dir->files[0];
		return p_dir->get_path().path_join(std::get<0>(*(r_file_info)));
	}
	r_file_info = nullptr;
	return "";
}

bool EditorFileSystem::is_scanning()
{
	return EditorFileSystem::instance->_impl_is_scanning();
}

bool EditorFileSystem::_impl_is_scanning() const
{ return scanning || scanning_changes || first_scan; }

float EditorFileSystem::get_scanning_progress() const { return scan_total; }

EditorFileSystemDirectory* EditorFileSystem::get_filesystem()
{
	return EditorFileSystem::instance->_impl_get_filesystem();
}

EditorFileSystemDirectory* EditorFileSystem::_impl_get_filesystem()
{ return filesystem; }

void EditorFileSystem::_save_filesystem_cache(
	EditorFileSystemDirectory* p_dir, Ref<FileAccess> p_file)
{
	if (!p_dir) {
		return; // none
	}
	p_file->store_line("::" + p_dir->get_path() + "::" + String::num_int64(p_dir->modified_time));

	for (int i = 0; i < p_dir->files.size(); i++) {
		const EditorFileSystemDirectory::FileInfo* file_info = p_dir->files[i];
		if (!std::get<9>(*(file_info)).is_empty()) {
			group_file_cache.insert(std::get<9>(*(file_info)));
		}

		String type = std::get<1>(*(file_info));
		if (!std::get<2>(*(file_info)).is_empty()) {
			type += "/" + String(std::get<2>(*(file_info)));
		}

		PackedStringArray cache_string;
		cache_string.append(std::get<0>(*(file_info)));
		cache_string.append(type);
		cache_string.append(itos(std::get<3>(*(file_info))));
		cache_string.append(itos(std::get<4>(*(file_info))));
		cache_string.append(itos(std::get<5>(*(file_info))));
		cache_string.append(itos(std::get<8>(*(file_info))));
		cache_string.append(std::get<9>(*(file_info)));
		cache_string.append(String("<>").join({String(), String(), String(), "0", "0",
			std::get<6>(*(file_info)), String("<*>").join(std::get<7>(*(file_info)))}));
		cache_string.append(String("<>").join(std::get<10>(*(file_info))));

		p_file->store_line(String("::").join(cache_string));
	}

	for (int i = 0; i < p_dir->subdirs.size(); i++) {
		_save_filesystem_cache(p_dir->subdirs[i], p_file);
	}
}

bool EditorFileSystem::_find_file(
	const String& p_file, EditorFileSystemDirectory** r_d, int& r_file_pos) const
{
	// todo make faster

	if (!filesystem || scanning) {
		return false;
	}

	String f = ProjectSettings::localize_path(p_file);
	if (!f.begins_with("res://")) {
		return false;
	}
	f = f.substr(6);
	f = f.replace_char('\\', '/');

	Vector<String> path = f.split("/");

	if (path.is_empty()) {
		return false;
	}
	const String file = path[path.size() - 1];
	const String file_lower = file.to_lower();
	path.resize(path.size() - 1);

	Ref<DirAccess> dir = DirAccess::create(DirAccess::ACCESS_FILESYSTEM);
	EditorFileSystemDirectory* fs = filesystem;

	for (const String& path_bit : path) {
		if (path_bit.begins_with(".")) {
			return false;
		}
		const String path_bit_lower = path_bit.to_lower();

		int idx = -1;
		for (int j = 0; j < fs->get_subdir_count(); j++) {
			if (is_case_sensitive) {
				if (fs->get_subdir(j)->get_name() == path_bit) {
					idx = j;
					break;
				}
			}
			else {
				if (fs->get_subdir(j)->get_name().to_lower() == path_bit_lower) {
					idx = j;
					break;
				}
			}
		}

		if (idx == -1) {
			// Only create a missing directory in memory when it exists on disk.
			if (!dir->dir_exists(fs->get_path().path_join(path_bit))) {
				return false;
			}
			EditorFileSystemDirectory* efsd = memnew(EditorFileSystemDirectory);

			efsd->name = path_bit;
			efsd->parent = fs;

			int idx2 = 0;
			for (int j = 0; j < fs->get_subdir_count(); j++) {
				if (efsd->name.filenocasecmp_to(fs->get_subdir(j)->get_name()) < 0) {
					break;
				}
				idx2++;
			}

			if (idx2 == fs->get_subdir_count()) {
				fs->subdirs.push_back(efsd);
			}
			else {
				fs->subdirs.insert(idx2, efsd);
			}
			fs = efsd;
		}
		else {
			fs = fs->get_subdir(idx);
		}
	}

	int cpos = -1;
	for (int i = 0; i < fs->files.size(); i++) {
		if (is_case_sensitive) {
			if (std::get<0>(*(fs->files[i])) == file) {
				cpos = i;
				break;
			}
		}
		else {
			if (std::get<0>(*(fs->files[i])).to_lower() == file_lower) {
				cpos = i;
				break;
			}
		}
	}

	r_file_pos = cpos;
	*r_d = fs;

	return cpos != -1;
}

String EditorFileSystem::get_file_type(const String& p_file)
{
	return EditorFileSystem::instance->_impl_get_file_type(p_file);
}

String EditorFileSystem::_impl_get_file_type(const String& p_file) const
{
	EditorFileSystemDirectory* fs = nullptr;
	int cpos = -1;

	if (!_find_file(p_file, &fs, cpos)) {
		return "";
	}

	return std::get<1>(*(fs->files[cpos]));
}

EditorFileSystemDirectory* EditorFileSystem::find_file(const String& p_file, int* r_index)
{
	return EditorFileSystem::instance->_impl_find_file(p_file, r_index);
}

EditorFileSystemDirectory* EditorFileSystem::_impl_find_file(const String& p_file, int* r_index) const
{
	if (!filesystem || scanning) {
		return nullptr;
	}

	EditorFileSystemDirectory* fs = nullptr;
	int cpos = -1;
	if (!_find_file(p_file, &fs, cpos)) {
		return nullptr;
	}

	if (r_index) {
		*r_index = cpos;
	}

	return fs;
}

ResourceUID::ID EditorFileSystem::get_file_uid(const String& p_path)
{
	return EditorFileSystem::instance->_impl_get_file_uid(p_path);
}

ResourceUID::ID EditorFileSystem::_impl_get_file_uid(const String& p_path) const
{
	int file_idx;
	EditorFileSystemDirectory* directory = find_file(p_path, &file_idx);

	if (!directory) {
		return ResourceUID::INVALID_ID;
	}
	return std::get<3>(*(directory->files[file_idx]));
}

EditorFileSystemDirectory* EditorFileSystem::get_filesystem_path(const String& p_path)
{
	return EditorFileSystem::instance->_impl_get_filesystem_path(p_path);
}

EditorFileSystemDirectory* EditorFileSystem::_impl_get_filesystem_path(const String& p_path)
{
	if (!filesystem || scanning) {
		return nullptr;
	}

	String f = ProjectSettings::localize_path(p_path);

	if (!f.begins_with("res://")) {
		return nullptr;
	}

	f = f.substr(6);
	f = f.replace_char('\\', '/');
	if (f.is_empty()) {
		return filesystem;
	}

	if (f.ends_with("/")) {
		f = f.substr(0, f.length() - 1);
	}

	Vector<String> path = f.split("/");

	if (path.is_empty()) {
		return nullptr;
	}

	EditorFileSystemDirectory* fs = filesystem;

	for (int i = 0; i < path.size(); i++) {
		int idx = -1;
		for (int j = 0; j < fs->get_subdir_count(); j++) {
			if (fs->get_subdir(j)->get_name() == path[i]) {
				idx = j;
				break;
			}
		}

		if (idx == -1) {
			return nullptr;
		}
		else {
			fs = fs->get_subdir(idx);
		}
	}

	return fs;
}

void EditorFileSystem::_save_late_updated_files()
{
	// files that already existed, and were modified, need re-scanning for dependencies upon project
	// restart. This is done via saving this special file
	String fscache =
		EditorPaths::get_project_settings_dir().path_join("filesystem_update4");
	Ref<FileAccess> f = FileAccess::open(fscache, FileAccess::WRITE);
	ERR_FAIL_COND_MSG(
		f.is_null(), "Cannot create file '" + fscache + "'. Check user write permissions.");
	for (const String& E : late_update_files) {
		f->store_line(E);
	}
}

Vector<String> EditorFileSystem::_get_dependencies(const String& p_path)
{
	// Avoid error spam on first opening of a not yet imported project by treating the following
	// situation as a benign one, not letting the file open error happen: the resource is of an
	// importable type but it has not been imported yet.
	if (ResourceFormatImporter::recognize_path(p_path)) {
		const String& internal_path =
			ResourceFormatImporter::get_internal_resource_path(p_path);
		if (!internal_path.is_empty() &&
			!FileAccess::exists(
				internal_path)) { // If path is empty (error), keep the code flow to the error.
			return Vector<String>();
		}
	}

	List<String> deps;
	ResourceLoader::get_dependencies(p_path, &deps);

	Vector<String> ret;
	for (const String& E : deps) {
		ret.push_back(E);
	}

	return ret;
}

void EditorFileSystem::_queue_update_scene_groups(const String& p_path)
{
	MutexLock update_scene_lock(update_scene_mutex);
	update_scene_paths.insert(p_path);
}

void EditorFileSystem::_get_all_scenes(EditorFileSystemDirectory* p_dir, HashSet<String>& r_list)
{
	for (int i = 0; i < p_dir->get_file_count(); i++) {
		if (p_dir->get_file_type(i) == SNAME("PackedScene")) {
			r_list.insert(p_dir->get_file_path(i));
		}
	}

	for (int i = 0; i < p_dir->get_subdir_count(); i++) {
		_get_all_scenes(p_dir->get_subdir(i), r_list);
	}
}

HashSet<String> EditorFileSystem::get_valid_extensions() const
{
	return HashSet<String>(valid_extensions);
}

void EditorFileSystem::_find_group_files(EditorFileSystemDirectory* efd,
	HashMap<String, Vector<String>>& group_files, HashSet<String>& groups_to_reimport)
{
	int fc = efd->files.size();
	const EditorFileSystemDirectory::FileInfo* const* files = efd->files.ptr();
	for (int i = 0; i < fc; i++) {
		if (groups_to_reimport.has(std::get<9>(*(files[i])))) {
			if (!group_files.has(std::get<9>(*(files[i])))) {
				group_files[std::get<9>(*(files[i]))] = Vector<String>();
			}
			group_files[std::get<9>(*(files[i]))].push_back(efd->get_file_path(i));
		}
	}

	for (int i = 0; i < efd->get_subdir_count(); i++) {
		_find_group_files(efd->get_subdir(i), group_files, groups_to_reimport);
	}
}

bool EditorFileSystem::_should_skip_directory(const String& p_path)
{
	String project_data_path = ProjectSettings::get_project_data_path();
	if (p_path == project_data_path || p_path.begins_with(project_data_path + "/")) {
		return true;
	}

	if (FileAccess::exists(p_path.path_join("project.vltr"))) {
		// Skip if another project inside this.
		if (!EditorFileSystem::is_initialized() || EditorFileSystem::doing_first_scan()) {
			WARN_PRINT_ONCE(vformat(
				"Detected another project.vltr at %s. The folder will be ignored.", p_path));
		}
		return true;
	}

	if (FileAccess::exists(p_path.path_join(".gdignore"))) {
		// Skip if a `.gdignore` file is inside this.
		return true;
	}

	return false;
}

bool EditorFileSystem::is_group_file(const String& p_path) const
{
	return group_file_cache.has(p_path);
}

ResourceUID::ID EditorFileSystem::_resource_saver_get_resource_id_for_path(
	const String& p_path, bool p_generate)
{
	if (!p_path.is_resource_file() ||
		p_path.begins_with(ProjectSettings::get_project_data_path())) {
		// Saved externally (configuration file) or internal file, do not assign an ID.
		return ResourceUID::INVALID_ID;
	}

	EditorFileSystemDirectory* fs = nullptr;
	int cpos = -1;

	if (!EditorFileSystem::instance->_find_file(p_path, &fs, cpos)) {
		// Fallback to ResourceLoader if filesystem cache fails (can happen during scanning etc.).
		ResourceUID::ID fallback = ResourceLoader::get_resource_uid(p_path);
		if (fallback != ResourceUID::INVALID_ID) {
			return fallback;
		}

		if (p_generate) {
			return ResourceUID::create_id_for_path(
				p_path); // Just create a new one, we will be notified of save anyway and fetch the
						 // right UID at that time, to keep things simple.
		}
		else {
			return ResourceUID::INVALID_ID;
		}
	}
	else if (std::get<3>(*(fs->files[cpos])) != ResourceUID::INVALID_ID) {
		return std::get<3>(*(fs->files[cpos]));
	}
	else if (p_generate) {
		return ResourceUID::create_id_for_path(
			p_path); // Just create a new one, we will be notified of save anyway and fetch the
					 // right UID at that time, to keep things simple.
	}
	else {
		return ResourceUID::INVALID_ID;
	}
}

bool EditorFileSystem::_can_import_file(const String& p_file)
{
	for (const String& F : import_extensions) {
		if (p_file.right(F.length()).nocasecmp_to(F) == 0) {
			return true;
		}
	}

	return false;
}

EditorFileSystem::~EditorFileSystem()
{
	memdelete(filesystem);
	filesystem = nullptr;
	ResourceSaver::set_get_resource_id_for_path(nullptr);
}

bool EditorFileSystem::_scan_extensions() { return true; }

#ifdef CACHE_FILE_NAME
#undef CACHE_FILE_NAME
#endif

#include "core/templates/list.h"

#if defined(TOOLS_ENABLED)
#include "servers/display/display_server.h"
#include "servers/display/display_server.h"
#include "servers/display/display_server.h"

const String ResourceImporterScene::material_extension[3] = {".tres", ".res", ".material"};

String ResourceImporterScene::get_importer_name() const
{
	// For compatibility with 4.2 and earlier we need to keep the "scene" and "animation_library"
	// names. However this is arbitrary so for new import types we can use any string.
	if (_scene_import_type == "PackedScene") {
		return "scene";
	}
	else if (_scene_import_type == "AnimationLibrary") {
		return "animation_library";
	}
	return _scene_import_type;
}

String ResourceImporterScene::get_visible_name() const
{
	// This is displayed on the UI. Friendly names here are nice but not vital, so fall back to the
	// type.
	if (_scene_import_type == "PackedScene") {
		return "Scene";
	}
	else if (_scene_import_type == "ArrayMesh") {
		return "Single Mesh";
	}
	return _scene_import_type.capitalize();
}

void ResourceImporterScene::get_recognized_extensions(List<String>* p_extensions) const
{
	get_scene_importer_extensions(p_extensions);
}

String ResourceImporterScene::get_save_extension() const
{
	if (_scene_import_type == "PackedScene") {
		return "scn";
	}
	return "res";
}

String ResourceImporterScene::get_resource_type() const { return _scene_import_type; }

int ResourceImporterScene::get_format_version() const { return 1; }

int ResourceImporterScene::get_preset_count() const { return 0; }

String ResourceImporterScene::get_preset_name(int p_idx) const { return String(); }

static bool _teststr(const String& p_what, const String& p_str)
{
	String what = p_what;

	// Remove trailing spaces and numbers, some apps like blender add ".number" to duplicates
	// (dot is replaced with _ as invalid character) so also compensate for this.
	while (what.length() && (is_digit(what[what.length() - 1]) || what[what.length() - 1] <= 32 ||
								what[what.length() - 1] == '_')) {
		what = what.substr(0, what.length() - 1);
	}

	if (what.containsn("$" + p_str)) { // Blender and other stuff.
		return true;
	}
	if (what.to_lower().ends_with(
			"-" + p_str)) { // collada only supports "_" and "-" besides letters
		return true;
	}
	if (what.to_lower().ends_with(
			"_" + p_str)) { // collada only supports "_" and "-" besides letters
		return true;
	}
	return false;
}

static String _fixstr(const String& p_what, const String& p_str)
{
	String what = p_what;

	// Remove trailing spaces and numbers, some apps like blender add ".number" to duplicates
	// (dot is replaced with _ as invalid character) so also compensate for this.
	while (what.length() && (is_digit(what[what.length() - 1]) || what[what.length() - 1] <= 32 ||
								what[what.length() - 1] == '_')) {
		what = what.substr(0, what.length() - 1);
	}

	String end = p_what.substr(what.length());

	if (what.containsn("$" + p_str)) { // Blender and other stuff.
		return what.replace("$" + p_str, "") + end;
	}
	if (what.to_lower().ends_with(
			"-" + p_str)) { // collada only supports "_" and "-" besides letters
		return what.substr(0, what.length() - (p_str.length() + 1)) + end;
	}
	if (what.to_lower().ends_with(
			"_" + p_str)) { // collada only supports "_" and "-" besides letters
		return what.substr(0, what.length() - (p_str.length() + 1)) + end;
	}
	return what;
}

static void _pre_gen_shape_list(
	Ref<ImporterMesh>& mesh, Vector<Ref<Shape3D>>& r_shape_list, bool p_convex)
{
	ERR_FAIL_COND_MSG(mesh.is_null(), "Cannot generate shape list with null mesh value.");
	if (!p_convex) {
		Ref<Shape3D> shape = mesh->create_trimesh_shape();
		r_shape_list.push_back(shape);
	}
	else {
		Vector<Ref<Shape3D>> cd;
		cd.push_back(mesh->create_convex_shape(true,
			/*Passing false, otherwise VHACD will be used to simplify (Decompose) the Mesh.*/
			false));
		if (cd.size()) {
			for (int i = 0; i < cd.size(); i++) {
				r_shape_list.push_back(cd[i]);
			}
		}
	}
}


void _rescale_skin(Vector3 p_scale, Ref<Skin> p_skin)
{
	// MESH and SKIN data divide, to compensate for object position multiplying.
	for (int i = 0; i < p_skin->get_bind_count(); i++) {
		Transform3D transform = p_skin->get_bind_pose(i);
		p_skin->set_bind_pose(i, Transform3D(transform.basis, p_scale * transform.origin));
	}
}

void ResourceImporterScene::_optimize_animations(
	AnimationPlayer* anim, float p_max_vel_error, float p_max_ang_error, int p_prc_error)
{
	LocalVector<String> anim_names;
	anim->get_animation_list(&anim_names);
	for (const String& E : anim_names) {
		Ref<Animation> a = anim->get_animation(E);
		a->optimize(p_max_vel_error, p_max_ang_error, p_prc_error);
	}
}

void ResourceImporterScene::_compress_animations(AnimationPlayer* anim, int p_page_size_kb)
{
	LocalVector<String> anim_names;
	anim->get_animation_list(&anim_names);
	for (const String& E : anim_names) {
		Ref<Animation> a = anim->get_animation(E);
		a->compress(p_page_size_kb * 1024);
	}
}

void ResourceImporterScene::_replace_owner(Node* p_node, Node* p_scene, Node* p_new_owner)
{
	if (p_node != p_new_owner && p_node->get_owner() == p_scene) {
		p_node->set_owner(p_new_owner);
	}

	for (int i = 0; i < p_node->get_child_count(); i++) {
		Node* n = p_node->get_child(i);
		_replace_owner(n, p_scene, p_new_owner);
	}
}

void ResourceImporterScene::_add_shapes(Node* p_node, const Vector<Ref<Shape3D>>& p_shapes)
{
	for (const Ref<Shape3D>& E : p_shapes) {
		CollisionShape3D* cshape = memnew(CollisionShape3D);
		cshape->set_shape(E);
		p_node->add_child(cshape, true);

		cshape->set_owner(p_node->get_owner());
	}
}

Vector<Ref<EditorSceneFormatImporter>> ResourceImporterScene::scene_importers;

bool ResourceImporterScene::has_advanced_options() const { return false; }

void ResourceImporterScene::show_advanced_options(const String& p_path) {}

ResourceImporterScene::ResourceImporterScene(const String& p_scene_import_type)
{
	_scene_import_type = p_scene_import_type;
}

void ResourceImporterScene::add_scene_importer(
	Ref<EditorSceneFormatImporter> p_importer, bool p_first_priority)
{
	ERR_FAIL_COND(p_importer.is_null());
	if (p_first_priority) {
		scene_importers.insert(0, p_importer);
	}
	else {
		scene_importers.push_back(p_importer);
	}
}

void ResourceImporterScene::remove_scene_importer(Ref<EditorSceneFormatImporter> p_importer)
{
	scene_importers.erase(p_importer);
}

void ResourceImporterScene::clean_up_importer_plugins()
{
	scene_importers.clear();
}

void ResourceImporterScene::get_scene_importer_extensions(List<String>* p_extensions)
{
	for (Ref<EditorSceneFormatImporter> importer_elem : scene_importers) {
		importer_elem->get_extensions(p_extensions);
	}
}

void EditorSceneFormatImporter::get_extensions(List<String>* r_extensions) const
{
	if (is_fbx) {
		r_extensions->push_back("fbx");
	}
	else {
		r_extensions->push_back("gltf");
		r_extensions->push_back("glb");
	}
}

#include "servers/display/display_server.h"


#include "servers/display/display_server.h"

#include "servers/display/display_server.h"
#include "servers/display/display_server.h"
#include "editor/import/atlas_import_failed.xpm"

#include "servers/display/display_server.h"
#include "servers/display/display_server.h"
#include "servers/display/display_server.h"

void ResourceImporterTexture::_texture_reimport_roughness(const Ref<CompressedTexture2D>& p_tex,
	const String&, RSE::TextureDetectRoughnessChannel)
{
	ERR_FAIL_COND(p_tex.is_null());
}

void ResourceImporterTexture::_texture_reimport_3d(const Ref<CompressedTexture2D>& p_tex)
{
	ERR_FAIL_COND(p_tex.is_null());
}

void ResourceImporterTexture::_texture_reimport_normal(const Ref<CompressedTexture2D>& p_tex)
{
	ERR_FAIL_COND(p_tex.is_null());
}

void ResourceImporterTexture::set_mode(Mode p_mode)
{
	switch (p_mode) {
	case MODE_2D_ARRAY:
		target = TARGET_LAYERED_2D_ARRAY;
		break;
	case MODE_CUBEMAP:
		target = TARGET_CUBEMAP;
		break;
	case MODE_CUBEMAP_ARRAY:
		target = TARGET_CUBEMAP_ARRAY;
		break;
	case MODE_3D:
		target = TARGET_TEXTURE_3D;
		break;
	}
}

ResourceImporterTexture::Mode ResourceImporterTexture::_get_layered_mode() const
{
	switch (target) {
	case TARGET_LAYERED_2D_ARRAY:
		return MODE_2D_ARRAY;
	case TARGET_CUBEMAP:
		return MODE_CUBEMAP;
	case TARGET_CUBEMAP_ARRAY:
		return MODE_CUBEMAP_ARRAY;
	case TARGET_TEXTURE_3D:
		return MODE_3D;
	default:
		return MODE_CUBEMAP;
	}
}

String ResourceImporterTexture::get_importer_name() const
{
	switch (target) {
	case TARGET_TEXTURE_2D:
		return "texture";
	case TARGET_LAYERED_2D_ARRAY:
		return "2d_array_texture";
	case TARGET_CUBEMAP:
		return "cubemap_texture";
	case TARGET_CUBEMAP_ARRAY:
		return "cubemap_array_texture";
	case TARGET_TEXTURE_3D:
		return "3d_texture";
	case TARGET_TEXTURE_ATLAS:
		return "texture_atlas";
	case TARGET_IMAGE:
		return "image";
	case TARGET_BITMAP:
		return "bitmap";
	case TARGET_SVG:
		return "svg";
	}
	ERR_FAIL_V(String());
}

String ResourceImporterTexture::get_visible_name() const
{
	switch (target) {
	case TARGET_TEXTURE_2D:
		return "Texture2D";
	case TARGET_LAYERED_2D_ARRAY:
		return "Texture2DArray";
	case TARGET_CUBEMAP:
		return "Cubemap";
	case TARGET_CUBEMAP_ARRAY:
		return "CubemapArray";
	case TARGET_TEXTURE_3D:
		return "Texture3D";
	case TARGET_TEXTURE_ATLAS:
		return "TextureAtlas";
	case TARGET_IMAGE:
		return "Image";
	case TARGET_BITMAP:
		return "BitMap";
	case TARGET_SVG:
		return "ImageTexture";
	}
	ERR_FAIL_V(String());
}

void ResourceImporterTexture::get_recognized_extensions(List<String>* p_extensions) const
{
	if (!p_extensions) {
		return;
	}
	if (target == TARGET_SVG) {
		p_extensions->push_back("svg");
		return;
	}
	ImageLoader::get_recognized_extensions(p_extensions);
}

String ResourceImporterTexture::get_save_extension() const
{
	switch (target) {
	case TARGET_TEXTURE_2D:
		return "ctex";
	case TARGET_LAYERED_2D_ARRAY:
		return "ctexarray";
	case TARGET_CUBEMAP:
		return "ccube";
	case TARGET_CUBEMAP_ARRAY:
		return "ccubearray";
	case TARGET_TEXTURE_3D:
		return "ctex3d";
	case TARGET_TEXTURE_ATLAS:
		return "res";
	case TARGET_IMAGE:
		return "image";
	case TARGET_BITMAP:
		return "res";
	case TARGET_SVG:
		return "dpitex";
	}
	ERR_FAIL_V(String());
}

String ResourceImporterTexture::get_resource_type() const
{
	switch (target) {
	case TARGET_TEXTURE_2D:
		return "CompressedTexture2D";
	case TARGET_LAYERED_2D_ARRAY:
	case TARGET_CUBEMAP:
	case TARGET_CUBEMAP_ARRAY:
		return "CompressedTextureLayered";
	case TARGET_TEXTURE_3D:
		return "CompressedTexture3D";
	case TARGET_TEXTURE_ATLAS:
		return "Texture2D";
	case TARGET_IMAGE:
		return "Image";
	case TARGET_BITMAP:
		return "BitMap";
	case TARGET_SVG:
		return "ImageTexture";
	}
	ERR_FAIL_V(String());
}

int ResourceImporterTexture::get_preset_count() const
{
	if (target == TARGET_TEXTURE_2D) {
		return 3;
	}
	return 0;
}

String ResourceImporterTexture::get_preset_name(int p_idx) const
{
	if (target == TARGET_TEXTURE_2D && p_idx >= 0 && p_idx < 3) {
		static const char* preset_names[] = {
			TTRC("2D/3D (Auto-Detect)"),
			TTRC("2D"),
			TTRC("3D"),
		};

		return TTRGET(preset_names[p_idx]);
	}
	return String();
}

String ResourceImporterTexture::get_option_group_file() const
{
	if (target == TARGET_TEXTURE_ATLAS) {
		return "atlas_file";
	}
	return String();
}

void ResourceImporterTexture::_remap_channels(Ref<Image>& r_image, ChannelRemap p_options[4])
{
	ERR_FAIL_COND(r_image->is_compressed());

	// Currently HDR inverted remapping is not allowed.
	bool attempted_hdr_inverted = false;
	if (r_image->get_format() >= Image::FORMAT_RF &&
		r_image->get_format() <= Image::FORMAT_RGBE9995) {
		// Formats which can hold HDR data cannot be inverted the same way as unsigned normalized
		// ones (1.0 - channel).
		for (int i = 0; i < 4; i++) {
			switch (p_options[i]) {
			case REMAP_INV_R:
				attempted_hdr_inverted = true;
				p_options[i] = REMAP_R;
				break;
			case REMAP_INV_G:
				attempted_hdr_inverted = true;
				p_options[i] = REMAP_G;
				break;
			case REMAP_INV_B:
				attempted_hdr_inverted = true;
				p_options[i] = REMAP_B;
				break;
			case REMAP_INV_A:
				attempted_hdr_inverted = true;
				p_options[i] = REMAP_A;
				break;
			default:
				break;
			}
		}
	}

	if (attempted_hdr_inverted) {
		WARN_PRINT("Attempted to use an inverted channel remap on an HDR image. The remap has been "
				   "changed to its uninverted equivalent.");
	}

	// Optimization: Set the remap from 'unused' to either 0 or 1 to avoid repeated checks in the
	// conversion loop.
	for (int i = 0; i < 4; i++) {
		if (p_options[i] == REMAP_UNUSED) {
			p_options[i] = i == 3 ? REMAP_1 : REMAP_0;
		}
	}

	// Expand the image's channel count in the event that the current set of channels doesn't allow
	// for the desired remap.
	const Image::Format original_format = r_image->get_format();
	const uint32_t channel_mask = Image::get_format_component_mask(original_format);

	// Whether a channel is supported by the format itself.
	const bool has_channel_r = channel_mask & 0x1;
	const bool has_channel_g = channel_mask & 0x2;
	const bool has_channel_b = channel_mask & 0x4;
	const bool has_channel_a = channel_mask & 0x8;

	// Whether a certain channel needs to be remapped.
	const bool remap_r =
		p_options[0] != REMAP_R ? !(!has_channel_r && p_options[0] == REMAP_0) : false;
	const bool remap_g =
		p_options[1] != REMAP_G ? !(!has_channel_g && p_options[1] == REMAP_0) : false;
	const bool remap_b =
		p_options[2] != REMAP_B ? !(!has_channel_b && p_options[2] == REMAP_0) : false;
	const bool remap_a =
		p_options[3] != REMAP_A ? !(!has_channel_a && p_options[3] == REMAP_1) : false;

	if (!(remap_r || remap_g || remap_b || remap_a)) {
		// Default color map, do nothing.
		return;
	}

	// Whether a certain channel set is needed, either from the source or the remap.
	const bool needs_rg = remap_g || has_channel_g;
	const bool needs_rgb = remap_b || has_channel_b;
	const bool needs_rgba = remap_a || has_channel_a;

	bool could_not_expand = false;
	switch (original_format) {
	case Image::FORMAT_R8:
	case Image::FORMAT_RG8:
	case Image::FORMAT_RGB8: {
		// Convert to either RGBA8, RGB8 or RG8.
		if (needs_rgba) {
			r_image->convert(Image::FORMAT_RGBA8);
		}
		else if (needs_rgb) {
			r_image->convert(Image::FORMAT_RGB8);
		}
		else if (needs_rg) {
			r_image->convert(Image::FORMAT_RG8);
		}
	} break;
	case Image::FORMAT_RH:
	case Image::FORMAT_RGH:
	case Image::FORMAT_RGBH: {
		// Convert to either RGBAH, RGBH or RGH.
		if (needs_rgba) {
			r_image->convert(Image::FORMAT_RGBAH);
		}
		else if (needs_rgb) {
			r_image->convert(Image::FORMAT_RGBH);
		}
		else if (needs_rg) {
			r_image->convert(Image::FORMAT_RGH);
		}
	} break;
	case Image::FORMAT_RF:
	case Image::FORMAT_RGF:
	case Image::FORMAT_RGBF: {
		// Convert to either RGBAF, RGBF or RGF.
		if (needs_rgba) {
			r_image->convert(Image::FORMAT_RGBAF);
		}
		else if (needs_rgb) {
			r_image->convert(Image::FORMAT_RGBF);
		}
		else if (needs_rg) {
			r_image->convert(Image::FORMAT_RGF);
		}
	} break;
	case Image::FORMAT_L8: {
		const bool uniform_rgb = (p_options[0] == p_options[1] && p_options[1] == p_options[2]) ||
								 !(remap_r || remap_g || remap_b);
		if (uniform_rgb) {
			// Uniform RGB.
			if (needs_rgba) {
				r_image->convert(Image::FORMAT_LA8);
			}
		}
		else {
			// Non-uniform RGB.
			if (needs_rgba) {
				r_image->convert(Image::FORMAT_RGBA8);
			}
			else {
				r_image->convert(Image::FORMAT_RGB8);
			}
			could_not_expand = true;
		}
	} break;
	case Image::FORMAT_LA8: {
		const bool uniform_rgb = (p_options[0] == p_options[1] && p_options[1] == p_options[2]) ||
								 !(remap_r || remap_g || remap_b);
		if (!uniform_rgb) {
			// Non-uniform RGB.
			r_image->convert(Image::FORMAT_RGBA8);
			could_not_expand = true;
		}
	} break;
	case Image::FORMAT_RGB565: {
		if (needs_rgba) {
			// RGB565 doesn't have an alpha expansion, convert to RGBA8.
			r_image->convert(Image::FORMAT_RGBA8);
			could_not_expand = true;
		}
	} break;
	case Image::FORMAT_RGBE9995: {
		if (needs_rgba) {
			// RGB9995 doesn't have an alpha expansion, convert to RGBAH.
			r_image->convert(Image::FORMAT_RGBAH);
			could_not_expand = true;
		}
	} break;

	default: {
	} break;
	}

	if (could_not_expand) {
		WARN_PRINT(vformat("Unable to expand image format %s's channels (the target format does "
						   "not exist), converting to %s as a fallback.",
			Image::get_format_name(original_format),
			Image::get_format_name(r_image->get_format())));
	}

	// Remap the channels.
	for (int x = 0; x < r_image->get_width(); x++) {
		for (int y = 0; y < r_image->get_height(); y++) {
			Color src = r_image->get_pixel(x, y);
			Color dst;

			for (int i = 0; i < 4; i++) {
				switch (p_options[i]) {
				case REMAP_R:
					dst[i] = src.r;
					break;
				case REMAP_G:
					dst[i] = src.g;
					break;
				case REMAP_B:
					dst[i] = src.b;
					break;
				case REMAP_A:
					dst[i] = src.a;
					break;

				case REMAP_INV_R:
					dst[i] = 1.0f - src.r;
					break;
				case REMAP_INV_G:
					dst[i] = 1.0f - src.g;
					break;
				case REMAP_INV_B:
					dst[i] = 1.0f - src.b;
					break;
				case REMAP_INV_A:
					dst[i] = 1.0f - src.a;
					break;

				case REMAP_0:
					dst[i] = 0.0f;
					break;
				case REMAP_1:
					dst[i] = 1.0f;
					break;

				default:
					break;
				}
			}

			r_image->set_pixel(x, y, dst);
		}
	}
}

void ResourceImporterTexture::_invert_y_channel(Ref<Image>& r_image)
{
	// Inverting the green channel can be used to flip a normal map's direction.
	// There's no standard when it comes to normal map Y direction, so this is
	// sometimes needed when using a normal map exported from another program.
	// See <http://wiki.polycount.com/wiki/Normal_Map_Technical_Details#Common_Swizzle_Coordinates>.
	const int height = r_image->get_height();
	const int width = r_image->get_width();

	for (int i = 0; i < width; i++) {
		for (int j = 0; j < height; j++) {
			const Color color = r_image->get_pixel(i, j);
			r_image->set_pixel(i, j, Color(color.r, 1 - color.g, color.b, color.a));
		}
	}
}

void ResourceImporterTexture::_clamp_hdr_exposure(Ref<Image>& r_image)
{
	// Clamp HDR exposure following Filament's tonemapping formula.
	// This can be used to reduce fireflies in environment maps or reduce the influence
	// of the sun from an HDRI panorama on environment lighting (when a DirectionalLight3D is used
	// instead).
	const int height = r_image->get_height();
	const int width = r_image->get_width();

	// These values are chosen arbitrarily and seem to produce good results with 4,096 samples.
	const float linear = 4096.0;
	const float compressed = 16384.0;

	for (int i = 0; i < width; i++) {
		for (int j = 0; j < height; j++) {
			const Color color = r_image->get_pixel(i, j);
			const float luma = color.get_luminance();

			Color clamped_color;
			if (luma <= linear) {
				clamped_color = color;
			}
			else {
				clamped_color =
					(color / luma) * ((linear * linear - compressed * luma) /
										 (2 * linear - compressed - luma));
			}

			r_image->set_pixel(i, j, clamped_color);
		}
	}
}

void ResourceImporterTexture::_save_tex(Vector<Ref<Image>> p_images, const String& p_to_path,
	int p_compress_mode, float p_lossy, const Image::BasisUniversalPackerParams& p_basisu_params,
	Image::CompressMode p_vram_compression, Image::CompressProfile p_vram_compression_profile,
	Image::CompressSource p_csource, Image::UsedChannels used_channels, bool p_mipmaps,
	bool p_force_po2, Image::BPTCFormat p_bptc_format)
{
	Vector<Ref<Image>> mipmap_images; // for 3D
	Mode layered_mode = _get_layered_mode();

	if (layered_mode == MODE_3D) {
		// 3D saves in its own way

		for (int i = 0; i < p_images.size(); i++) {
			if (p_images.write[i]->has_mipmaps()) {
				p_images.write[i]->clear_mipmaps();
			}

			if (p_force_po2) {
				p_images.write[i]->resize_to_po2();
			}
		}

		if (p_mipmaps) {
			Vector<Ref<Image>> parent_images = p_images;
			// create 3D mipmaps, this is horrible, though not used very often
			int w = p_images[0]->get_width();
			int h = p_images[0]->get_height();
			int d = p_images.size();

			while (w > 1 || h > 1 || d > 1) {
				Vector<Ref<Image>> mipmaps;
				int mm_w = MAX(1, w >> 1);
				int mm_h = MAX(1, h >> 1);
				int mm_d = MAX(1, d >> 1);

				for (int i = 0; i < mm_d; i++) {
					Ref<Image> mm =
						Image::create_empty(mm_w, mm_h, false, p_images[0]->get_format());
					Vector3 pos;
					pos.z = float(i) * float(d) / float(mm_d) + 0.5;
					for (int x = 0; x < mm_w; x++) {
						for (int y = 0; y < mm_h; y++) {
							pos.x = float(x) * float(w) / float(mm_w) + 0.5;
							pos.y = float(y) * float(h) / float(mm_h) + 0.5;

							Vector3i posi = Vector3i(pos);
							Vector3 fract = pos - Vector3(posi);
							Vector3i posi_n = posi;
							if (posi_n.x < w - 1) {
								posi_n.x++;
							}
							if (posi_n.y < h - 1) {
								posi_n.y++;
							}
							if (posi_n.z < d - 1) {
								posi_n.z++;
							}

							Color c000 = parent_images[posi.z]->get_pixel(posi.x, posi.y);
							Color c100 = parent_images[posi.z]->get_pixel(posi_n.x, posi.y);
							Color c010 = parent_images[posi.z]->get_pixel(posi.x, posi_n.y);
							Color c110 = parent_images[posi.z]->get_pixel(posi_n.x, posi_n.y);
							Color c001 = parent_images[posi_n.z]->get_pixel(posi.x, posi.y);
							Color c101 = parent_images[posi_n.z]->get_pixel(posi_n.x, posi.y);
							Color c011 = parent_images[posi_n.z]->get_pixel(posi.x, posi_n.y);
							Color c111 = parent_images[posi_n.z]->get_pixel(posi_n.x, posi_n.y);

							Color cx00 = c000.lerp(c100, fract.x);
							Color cx01 = c001.lerp(c101, fract.x);
							Color cx10 = c010.lerp(c110, fract.x);
							Color cx11 = c011.lerp(c111, fract.x);

							Color cy0 = cx00.lerp(cx10, fract.y);
							Color cy1 = cx01.lerp(cx11, fract.y);

							Color cz = cy0.lerp(cy1, fract.z);

							mm->set_pixel(x, y, cz);
						}
					}

					mipmaps.push_back(mm);
				}

				w = mm_w;
				h = mm_h;
				d = mm_d;

				mipmap_images.append_array(mipmaps);
				parent_images = mipmaps;
			}
		}
	}
	else {
		for (int i = 0; i < p_images.size(); i++) {
			if (p_force_po2) {
				p_images.write[i]->resize_to_po2();
			}

			if (p_mipmaps) {
				p_images.write[i]->generate_mipmaps(p_csource == Image::COMPRESS_SOURCE_NORMAL);
			}
			else {
				p_images.write[i]->clear_mipmaps();
			}
		}
	}

	Ref<FileAccess> f = FileAccess::open(p_to_path, FileAccess::WRITE);
	f->store_8('G');
	f->store_8('S');
	f->store_8('T');
	f->store_8('L');

	f->store_32(CompressedTextureLayered::FORMAT_VERSION);
	f->store_32(p_images.size()); // For 2d layers or 3d depth.
	f->store_32(layered_mode);
	f->store_32(0);

	f->store_32(0);
	f->store_32(mipmap_images.size()); // Adjust the amount of mipmaps.
	f->store_32(0);
	f->store_32(0);

	if ((p_compress_mode == COMPRESS_LOSSLESS || p_compress_mode == COMPRESS_LOSSY) &&
		p_images[0]->get_format() >= Image::FORMAT_RF) {
		p_compress_mode = COMPRESS_VRAM_UNCOMPRESSED; // These can't go as lossy.
	}

	for (int i = 0; i < p_images.size(); i++) {
		ResourceImporterTexture::save_to_ctex_format(f, p_images[i],
			ResourceImporterTexture::CompressMode(p_compress_mode), used_channels,
			p_vram_compression, p_vram_compression_profile, p_lossy, p_basisu_params,
			p_bptc_format);
	}

	for (int i = 0; i < mipmap_images.size(); i++) {
		ResourceImporterTexture::save_to_ctex_format(f, mipmap_images[i],
			ResourceImporterTexture::CompressMode(p_compress_mode), used_channels,
			p_vram_compression, p_vram_compression_profile, p_lossy, p_basisu_params,
			p_bptc_format);
	}
}

// FIXME: Rasterization has issues, see
// https://github.com/godotengine/godot/issues/68350#issuecomment-1305610290
[[maybe_unused]] static void _plot_triangle(Vector2i* p_vertices, const Vector2i& p_offset,
	bool p_transposed, Ref<Image> p_image, const Ref<Image>& p_src_image)
{
	int width = p_image->get_width();
	int height = p_image->get_height();
	int src_width = p_src_image->get_width();
	int src_height = p_src_image->get_height();

	int x[3];
	int y[3];

	for (int j = 0; j < 3; j++) {
		x[j] = p_vertices[j].x;
		y[j] = p_vertices[j].y;
	}

	// sort the points vertically
	if (y[1] > y[2]) {
		SWAP(x[1], x[2]);
		SWAP(y[1], y[2]);
	}
	if (y[0] > y[1]) {
		SWAP(x[0], x[1]);
		SWAP(y[0], y[1]);
	}
	if (y[1] > y[2]) {
		SWAP(x[1], x[2]);
		SWAP(y[1], y[2]);
	}

	double dx_far = double(x[2] - x[0]) / (y[2] - y[0] + 1);
	double dx_upper = double(x[1] - x[0]) / (y[1] - y[0] + 1);
	double dx_low = double(x[2] - x[1]) / (y[2] - y[1] + 1);
	double xf = x[0];
	double xt = x[0] + dx_upper; // if y[0] == y[1], special case
	int max_y = MIN(y[2], p_transposed ? (width - p_offset.x - 1) : (height - p_offset.y - 1));
	for (int yi = y[0]; yi < max_y; yi++) {
		if (yi >= 0) {
			for (int xi = (xf > 0 ? int(xf) : 0); xi < (xt <= src_width ? xt : src_width); xi++) {
				int px = xi, py = yi;
				int sx = px, sy = py;
				sx = CLAMP(sx, 0, src_width - 1);
				sy = CLAMP(sy, 0, src_height - 1);
				Color color = p_src_image->get_pixel(sx, sy);
				if (p_transposed) {
					SWAP(px, py);
				}
				px += p_offset.x;
				py += p_offset.y;

				// may have been cropped, so don't blit what is not visible?
				if (px < 0 || px >= width) {
					continue;
				}
				if (py < 0 || py >= height) {
					continue;
				}
				p_image->set_pixel(px, py, color);
			}

			for (int xi = (xf < src_width ? int(xf) : src_width - 1); xi >= (xt > 0 ? xt : 0);
				 xi--) {
				int px = xi, py = yi;
				int sx = px, sy = py;
				sx = CLAMP(sx, 0, src_width - 1);
				sy = CLAMP(sy, 0, src_height - 1);
				Color color = p_src_image->get_pixel(sx, sy);
				if (p_transposed) {
					SWAP(px, py);
				}
				px += p_offset.x;
				py += p_offset.y;

				// may have been cropped, so don't blit what is not visible?
				if (px < 0 || px >= width) {
					continue;
				}
				if (py < 0 || py >= height) {
					continue;
				}
				p_image->set_pixel(px, py, color);
			}
		}
		xf += dx_far;
		if (yi < y[1]) {
			xt += dx_upper;
		}
		else {
			xt += dx_low;
		}
	}
}

const char* ResourceImporterTexture::compression_formats[] = {"s3tc_bptc", "etc2_astc", nullptr};

ResourceImporterTexture::ResourceImporterTexture(bool p_singleton) :
	ResourceImporterTexture(TARGET_TEXTURE_2D, p_singleton)
{
}

ResourceImporterTexture::ResourceImporterTexture(ImportTarget p_target, bool p_singleton) :
	target(p_target)
{
	if (p_singleton) {
		singleton = this;
	}
	if (target == TARGET_TEXTURE_2D) {
		CompressedTexture2D::request_3d_callback = _texture_reimport_3d;
		CompressedTexture2D::request_roughness_callback = _texture_reimport_roughness;
		CompressedTexture2D::request_normal_callback = _texture_reimport_normal;
	}
}

ResourceImporterTexture::~ResourceImporterTexture()
{
	if (singleton == this) {
		singleton = nullptr;
	}
}

void ResourceImporterTexture::save_to_ctex_format(Ref<FileAccess> f, const Ref<Image>& p_image,
	CompressMode p_compress_mode, Image::UsedChannels p_channels,
	Image::CompressMode p_compress_format, Image::CompressProfile p_compress_profile,
	float p_lossy_quality, const Image::BasisUniversalPackerParams& p_basisu_params,
	Image::BPTCFormat p_bptc_format)
{
}

String ResourceImporterTexture::get_import_settings_string() const { return String(); }

#endif // defined(TOOLS_ENABLED)
#endif // TOOLS_ENABLED

#ifdef TOOLS_ENABLED
inline void register_android_exporter() {}
inline void register_ios_exporter() {}
inline void register_linuxbsd_exporter() {}
inline void register_macos_exporter() {}
inline void register_visionos_exporter() {}
inline void register_web_exporter() {}
inline void register_windows_exporter() {}
inline void register_android_exporter_types() {}
inline void register_ios_exporter_types() {}
inline void register_linuxbsd_exporter_types() {}
inline void register_macos_exporter_types() {}
inline void register_visionos_exporter_types() {}
inline void register_web_exporter_types() {}
inline void register_windows_exporter_types() {}
#define DEFINE_EDITOR_EXPORTERS_AND_TRANSLATIONS
#include "main/splash.gen.h"
#endif

#include "core/version_generated.gen.h"

#if defined(MODULE_LIGHTMAPPER_RD_ENABLED)
#include "servers/display/display_server.h"
#include "servers/display/display_server.h"
#include "servers/display/display_server.h"
#include "servers/display/display_server.h"

class RenderingDevice;
class RDShaderFile;

struct Lightmapper::RDState
{

	using MeshInstance = Pair<MeshData, Pair<int, Vector2i>>;

	struct Light
	{
		float position[3] = {};
		uint32_t type = LIGHT_TYPE_DIRECTIONAL;
		float direction[3] = {};
		float energy = 0.0;
		float color[3] = {};
		float size = 0.0;
		float range = 0.0;
		float attenuation = 0.0;
		float cos_spot_angle = 0.0;
		float inv_spot_attenuation = 0.0;
		float indirect_energy = 0.0;
		float shadow_blur = 0.0;
		uint32_t static_bake = 0;
		uint32_t pad = 0;
		float area_width[4] = {};
		float area_height[4] = {};
		float area_texture_rect[4] = {};

		bool operator<(const Light& p_light) const { return type < p_light.type; }
	};

	struct Vertex
	{
		float position[3] = {};
		float normal_z = 0.0;
		float uv[2] = {};
		float normal_xy[2] = {};

		bool operator==(const Vertex& p_vtx) const
		{
			return (position[0] == p_vtx.position[0]) && (position[1] == p_vtx.position[1]) &&
				   (position[2] == p_vtx.position[2]) && (uv[0] == p_vtx.uv[0]) &&
				   (uv[1] == p_vtx.uv[1]) && (normal_xy[0] == p_vtx.normal_xy[0]) &&
				   (normal_xy[1] == p_vtx.normal_xy[1]) && (normal_z == p_vtx.normal_z);
		}

		_FORCE_INLINE_ uint32_t hash() const
		{
			uint32_t h = hash_murmur3_one_float(position[0]);
			h = hash_murmur3_one_float(position[1], h);
			h = hash_murmur3_one_float(position[2], h);
			h = hash_murmur3_one_float(uv[0], h);
			h = hash_murmur3_one_float(uv[1], h);
			h = hash_murmur3_one_float(normal_xy[0], h);
			h = hash_murmur3_one_float(normal_xy[1], h);
			h = hash_murmur3_one_float(normal_z, h);
			return hash_fmix32(h);
		}
	};

	struct Edge
	{
		Vector3 a;
		Vector3 b;
		Vector3 na;
		Vector3 nb;

		bool operator==(const Edge& p_seam) const
		{
			return a == p_seam.a && b == p_seam.b && na == p_seam.na && nb == p_seam.nb;
		}

		Edge() {}

		Edge(const Vector3& p_a, const Vector3& p_b, const Vector3& p_na, const Vector3& p_nb)
		{
			a = p_a;
			b = p_b;
			na = p_na;
			nb = p_nb;
		}

		_FORCE_INLINE_ uint32_t hash() const
		{
			uint32_t h = hash_murmur3_one_float(a.x);
			h = hash_murmur3_one_float(a.y, h);
			h = hash_murmur3_one_float(a.z, h);
			h = hash_murmur3_one_float(b.x, h);
			h = hash_murmur3_one_float(b.y, h);
			h = hash_murmur3_one_float(b.z, h);
			return h;
		}
	};

	using Probe = std::array<float, 4>;

	Vector<Probe> probe_positions;


	using EdgeUV2 = std::tuple<Vector2, Vector2, Vector2i, bool>;

	using Seam = Pair<Pair<Vector2i, Vector2i>, uint32_t>;


	struct Triangle
	{
		uint32_t indices[3] = {};
		uint32_t slice = 0;
		float min_bounds[3] = {};
		uint32_t cull_mode = 0;
		float max_bounds[3] = {};
		float pad1 = 0.0;

		bool operator<(const Triangle& p_triangle) const { return slice < p_triangle.slice; }
	};

	struct ClusterAABB
	{
		float min_bounds[3];
		float pad0 = 0.0f;
		float max_bounds[3];
		float pad1 = 0.0f;
	};

	Vector<MeshInstance> mesh_instances;

	Vector<Light> lights;

	int area_light_atlas_mipmap_count = 0;
	Vector2i area_light_atlas_size;
	PackedByteArray area_light_atlas_data;

	using TriangleSort = Pair<Pair<uint32_t, uint32_t>, AABB>;

	void _plot_triangle_into_triangle_index_list(int p_size, const Vector3i& p_ofs,
		const AABB& p_bounds, const Vector3 p_points[3], uint32_t p_triangle_index,
		LocalVector<TriangleSort>& triangles, uint32_t p_grid_size);
	void _sort_triangle_clusters(uint32_t p_cluster_size, uint32_t p_cluster_index,
		uint32_t p_index_start, uint32_t p_count, LocalVector<TriangleSort>& p_triangle_sort,
		LocalVector<ClusterAABB>& p_cluster_aabb);



	struct PushConstant
	{
		uint32_t atlas_slice = 0;
		uint32_t ray_count = 0;
		uint32_t ray_from = 0;
		uint32_t ray_to = 0;
		uint32_t region_ofs[2] = {};
		uint32_t probe_count = 0;
		uint32_t denoiser_range = 0;
	};

	Vector<Ref<Image>> lightmap_textures;
	Vector<Ref<Image>> shadowmask_textures;
	Vector<Color> probe_values;



	BakeError _blit_meshes_into_atlas(int p_max_texture_size, int p_denoiser_range,
		Vector<Ref<Image>>& albedo_images, Vector<Ref<Image>>& emission_images, AABB& bounds,
		Size2i& atlas_size, int& atlas_slices, float p_supersampling_factor,
		BakeStepFunc p_step_function, void* p_bake_userdata);
	void _create_acceleration_structures(RenderingDevice* rd, Size2i atlas_size, int atlas_slices,
		AABB& bounds, int grid_size, uint32_t p_cluster_size, Vector<Probe>& probe_positions,
		GenerateProbes p_generate_probes, Vector<int>& slice_triangle_count,
		Vector<int>& slice_seam_count, RID& vertex_buffer, RID& triangle_buffer, RID& lights_buffer,
		RID& r_triangle_indices_buffer, RID& r_cluster_indices_buffer, RID& r_cluster_aabbs_buffer,
		RID& probe_positions_buffer, RID& grid_texture, RID& seams_buffer,
		BakeStepFunc p_step_function, void* p_bake_userdata);
	void _raster_geometry(RenderingDevice* rd, Size2i atlas_size, int atlas_slices, int grid_size,
		AABB bounds, float p_bias, Vector<int> slice_triangle_count, RID position_tex,
		RID unocclude_tex, RID normal_tex, RID raster_depth_buffer, RID rasterize_shader,
		RID raster_base_uniform);

	BakeError _dilate(RenderingDevice* rd, Ref<RDShaderFile>& compute_shader,
		RID& compute_base_uniform_set, PushConstant& push_constant, RID& source_light_tex,
		RID& dest_light_tex, const Size2i& atlas_size, int atlas_slices);
	BakeError _denoise(RenderingDevice* p_rd, Ref<RDShaderFile>& p_compute_shader,
		const RID& p_compute_base_uniform_set, PushConstant& p_push_constant,
		RID p_source_light_tex, RID p_source_normal_tex, RID p_dest_light_tex, RID p_unocclude_tex,
		float p_denoiser_strength, int p_denoiser_range, const Size2i& p_atlas_size,
		int p_atlas_slices, bool p_bake_sh, BakeStepFunc p_step_function, void* p_bake_userdata);
	BakeError _pack_l1(RenderingDevice* rd, Ref<RDShaderFile>& compute_shader,
		RID& compute_base_uniform_set, PushConstant& push_constant, RID& source_light_tex,
		RID& dest_light_tex, const Size2i& atlas_size, int atlas_slices);

	Error _store_pfm(RenderingDevice* p_rd, RID p_atlas_tex, int p_index,
		const Size2i& p_atlas_size, const String& p_name, bool p_shadowmask);
	Ref<Image> _read_pfm(const String& p_name, bool p_shadowmask);
	BakeError _denoise_oidn(RenderingDevice* p_rd, RID p_source_light_tex, RID p_source_normal_tex,
		RID p_dest_light_tex, const Size2i& p_atlas_size, int p_atlas_slices, bool p_bake_sh,
		bool p_shadowmask, const String& p_exe);
};

#define DEFINE_RD_SHADERS_GEN
#include "main/splash.gen.h"
#include "servers/display/display_server.h"

// uncomment this if you want to see textures from all the process saved
// #define DEBUG_TEXTURES

Ref<Lightmapper> Lightmapper::create()
{
	return Ref<Lightmapper>(memnew(Lightmapper));
}

Lightmapper::Lightmapper()
{
	rd_state = memnew(RDState);
}

Lightmapper::~Lightmapper()
{
	memdelete(rd_state);
	rd_state = nullptr;
}

void Lightmapper::add_mesh(const MeshData& p_mesh)
{
	ERR_FAIL_COND(std::get<4>(p_mesh).is_null() || std::get<4>(p_mesh)->is_empty());
	ERR_FAIL_COND(std::get<5>(p_mesh).is_null() || std::get<5>(p_mesh)->is_empty());
	ERR_FAIL_COND(std::get<4>(p_mesh)->get_width() != std::get<5>(p_mesh)->get_width());
	ERR_FAIL_COND(std::get<4>(p_mesh)->get_height() != std::get<5>(p_mesh)->get_height());
	ERR_FAIL_COND(std::get<0>(p_mesh).is_empty());
	RDState::MeshInstance mi;
	mi.first = p_mesh;
	rd_state->mesh_instances.push_back(mi);
}

void Lightmapper::add_directional_light(const String& p_name, bool p_static,
	const Vector3& p_direction, const Color& p_color, float p_energy, float p_indirect_energy,
	float p_angular_distance, float p_shadow_blur)
{
	RDState::Light l;
	l.type = LIGHT_TYPE_DIRECTIONAL;
	l.direction[0] = p_direction.x;
	l.direction[1] = p_direction.y;
	l.direction[2] = p_direction.z;
	l.color[0] = p_color.r;
	l.color[1] = p_color.g;
	l.color[2] = p_color.b;
	l.energy = p_energy;
	l.indirect_energy = p_indirect_energy;
	l.static_bake = p_static;
	l.size = Math::tan(Math::deg_to_rad(p_angular_distance));
	l.shadow_blur = p_shadow_blur;
	rd_state->lights.push_back(l);

}

void Lightmapper::add_omni_light(const String& p_name, bool p_static, const Vector3& p_position,
	const Color& p_color, float p_energy, float p_indirect_energy, float p_range,
	float p_attenuation, float p_size, float p_shadow_blur)
{
	RDState::Light l;
	l.type = LIGHT_TYPE_OMNI;
	l.position[0] = p_position.x;
	l.position[1] = p_position.y;
	l.position[2] = p_position.z;
	l.range = p_range;
	l.attenuation = p_attenuation;
	l.color[0] = p_color.r;
	l.color[1] = p_color.g;
	l.color[2] = p_color.b;
	l.energy = p_energy;
	l.indirect_energy = p_indirect_energy;
	l.static_bake = p_static;
	l.size = p_size;
	l.shadow_blur = p_shadow_blur;
	rd_state->lights.push_back(l);

}

void Lightmapper::add_spot_light(const String& p_name, bool p_static, const Vector3& p_position,
	const Vector3& p_direction, const Color& p_color, float p_energy, float p_indirect_energy,
	float p_range, float p_attenuation, float p_spot_angle, float p_spot_attenuation, float p_size,
	float p_shadow_blur)
{
	RDState::Light l;
	l.type = LIGHT_TYPE_SPOT;
	l.position[0] = p_position.x;
	l.position[1] = p_position.y;
	l.position[2] = p_position.z;
	l.direction[0] = p_direction.x;
	l.direction[1] = p_direction.y;
	l.direction[2] = p_direction.z;
	l.range = p_range;
	l.attenuation = p_attenuation;
	l.cos_spot_angle = Math::cos(Math::deg_to_rad(p_spot_angle));
	l.inv_spot_attenuation = 1.0f / p_spot_attenuation;
	l.color[0] = p_color.r;
	l.color[1] = p_color.g;
	l.color[2] = p_color.b;
	l.energy = p_energy;
	l.indirect_energy = p_indirect_energy;
	l.static_bake = p_static;
	l.size = p_size;
	l.shadow_blur = p_shadow_blur;
	rd_state->lights.push_back(l);

}

void Lightmapper::add_area_light(const String& p_name, bool p_static, const Vector3& p_position,
	const Vector3& p_direction, const Color& p_color, float p_energy, float p_indirect_energy,
	float p_range, float p_attenuation, const Vector3& p_area_width, const Vector3& p_area_height,
	float p_size, float p_shadow_blur, const Rect2& p_texture_rect, float p_max_mipmap)
{
	RDState::Light l;
	l.type = LIGHT_TYPE_AREA;
	l.position[0] = p_position.x;
	l.position[1] = p_position.y;
	l.position[2] = p_position.z;
	l.direction[0] = p_direction.x;
	l.direction[1] = p_direction.y;
	l.direction[2] = p_direction.z;
	l.area_width[0] = p_area_width.x;
	l.area_width[1] = p_area_width.y;
	l.area_width[2] = p_area_width.z;
	l.area_height[0] = p_area_height.x;
	l.area_height[1] = p_area_height.y;
	l.area_height[2] = p_area_height.z;
	l.range = p_range;
	l.attenuation = p_attenuation;
	l.color[0] = p_color.r;
	l.color[1] = p_color.g;
	l.color[2] = p_color.b;
	l.energy = p_energy;
	l.indirect_energy = p_indirect_energy;
	l.static_bake = p_static;
	l.size = p_size;
	l.shadow_blur = p_shadow_blur;

	if (Renderer::get_current_rendering_method() == "gl_compatibility") {
		l.area_texture_rect[0] = 0.0;
		l.area_texture_rect[1] = 0.0;
		l.area_texture_rect[2] = 0.0;
		l.area_texture_rect[3] = 0.0;
	}
	else {
		l.area_texture_rect[0] = p_texture_rect.position.x;
		l.area_texture_rect[1] = p_texture_rect.position.y;
		l.area_texture_rect[2] = p_texture_rect.size.x;
		l.area_texture_rect[3] = p_texture_rect.size.y;
	}
	l.cos_spot_angle = p_max_mipmap;
	rd_state->lights.push_back(l);

}

void Lightmapper::add_area_light_atlas(
	const Vector2i& p_size, int p_mipmap_count, const PackedByteArray& p_atlas_data)
{
	rd_state->area_light_atlas_mipmap_count = p_mipmap_count;
	rd_state->area_light_atlas_size = p_size;
	rd_state->area_light_atlas_data = p_atlas_data;
}

void Lightmapper::add_probe(const Vector3& p_position)
{
	rd_state->probe_positions.push_back({p_position.x, p_position.y, p_position.z, 0.0f});
}

void Lightmapper::RDState::_plot_triangle_into_triangle_index_list(int p_size, const Vector3i& p_ofs,
	const AABB& p_bounds, const Vector3 p_points[3], uint32_t p_triangle_index,
	LocalVector<TriangleSort>& p_triangles_sort, uint32_t p_grid_size)
{
	int half_size = p_size / 2;

	for (int i = 0; i < 8; i++) {
		AABB aabb = p_bounds;
		aabb.size *= 0.5;
		Vector3i n = p_ofs;

		if (i & 1) {
			aabb.position.x += aabb.size.x;
			n.x += half_size;
		}
		if (i & 2) {
			aabb.position.y += aabb.size.y;
			n.y += half_size;
		}
		if (i & 4) {
			aabb.position.z += aabb.size.z;
			n.z += half_size;
		}

		{
			Vector3 qsize = aabb.size * 0.5; // quarter size, for fast aabb test

			if (!Geometry3D::triangle_box_overlap(aabb.position + qsize, qsize, p_points)) {
				// does not fit in child, go on
				continue;
			}
		}

		if (half_size == 1) {
			// got to the end
			TriangleSort ts;
			ts.first.first = n.x + (n.y * p_grid_size) + (n.z * p_grid_size * p_grid_size);
			ts.first.second = p_triangle_index;
			ts.second.position = p_points[0];
			ts.second.size = Vector3();
			ts.second.expand_to(p_points[1]);
			ts.second.expand_to(p_points[2]);
			p_triangles_sort.push_back(ts);
		}
		else {
			_plot_triangle_into_triangle_index_list(
				half_size, n, aabb, p_points, p_triangle_index, p_triangles_sort, p_grid_size);
		}
	}
}

void Lightmapper::RDState::_sort_triangle_clusters(uint32_t p_cluster_size, uint32_t p_cluster_index,
	uint32_t p_index_start, uint32_t p_count, LocalVector<TriangleSort>& p_triangle_sort,
	LocalVector<ClusterAABB>& p_cluster_aabb)
{
	if (p_count == 0) {
		return;
	}

	// Compute AABB for all triangles in the range.
	AABB cluster_aabb = p_triangle_sort[p_index_start].second;
	for (uint32_t i = 1; i < p_count; i++) {
		cluster_aabb.merge_with(p_triangle_sort[p_index_start + i].second);
	}

	if (p_count > p_cluster_size) {
		int longest_axis_index = cluster_aabb.get_longest_axis_index();
		DEV_ASSERT(longest_axis_index >= 0 && longest_axis_index < 3 && "Invalid axis returned by AABB.");
		auto axis_cmp = [longest_axis_index](const TriangleSort& p_a, const TriangleSort& p_b) {
			return p_a.second.get_center()[longest_axis_index] < p_b.second.get_center()[longest_axis_index];
		};
		SortArray<TriangleSort, decltype(axis_cmp)> triangle_sorter{axis_cmp};
		triangle_sorter.sort(&p_triangle_sort[p_index_start], p_count);

		uint32_t left_cluster_count = Math::next_power_of_2(p_count / 2);
		left_cluster_count = MAX(left_cluster_count, p_cluster_size);
		left_cluster_count = MIN(left_cluster_count, p_count);
		_sort_triangle_clusters(p_cluster_size, p_cluster_index, p_index_start, left_cluster_count,
			p_triangle_sort, p_cluster_aabb);

		if (left_cluster_count < p_count) {
			uint32_t cluster_index_right = p_cluster_index + (left_cluster_count / p_cluster_size);
			_sort_triangle_clusters(p_cluster_size, cluster_index_right,
				p_index_start + left_cluster_count, p_count - left_cluster_count, p_triangle_sort,
				p_cluster_aabb);
		}
	}
	else {
		ClusterAABB& aabb = p_cluster_aabb[p_cluster_index];
		Vector3 aabb_end = cluster_aabb.get_end();
		aabb.min_bounds[0] = cluster_aabb.position.x;
		aabb.min_bounds[1] = cluster_aabb.position.y;
		aabb.min_bounds[2] = cluster_aabb.position.z;
		aabb.max_bounds[0] = aabb_end.x;
		aabb.max_bounds[1] = aabb_end.y;
		aabb.max_bounds[2] = aabb_end.z;
	}
}

Lightmapper::BakeError Lightmapper::RDState::_blit_meshes_into_atlas(int p_max_texture_size,
	int p_denoiser_range, Vector<Ref<Image>>& albedo_images, Vector<Ref<Image>>& emission_images,
	AABB& bounds, Size2i& atlas_size, int& atlas_slices, float p_supersampling_factor,
	BakeStepFunc p_step_function, void* p_bake_userdata)
{
	Vector<Size2i> sizes;

	for (int m_i = 0; m_i < mesh_instances.size(); m_i++) {
		MeshInstance& mi = mesh_instances.write[m_i];
		Size2i s = Size2i(std::get<4>(mi.first)->get_width(), std::get<4>(mi.first)->get_height());
		sizes.push_back(s);
		atlas_size =
			atlas_size.max(s + Size2i(2, 2).maxi(p_denoiser_range) * p_supersampling_factor);
	}

	int max = Math::nearest_power_of_2_templated(atlas_size.width);
	max = MAX(max, Math::nearest_power_of_2_templated(atlas_size.height));

	if (max > p_max_texture_size) {
		return BAKE_ERROR_TEXTURE_EXCEEDS_MAX_SIZE;
	}

	if (p_step_function) {
		if (p_step_function(0.1, RTR("Determining optimal atlas size"), p_bake_userdata, true)) {
			return BAKE_ERROR_USER_ABORTED;
		}
	}

	atlas_size = Size2i(max, max);

	Size2i best_atlas_size;
	int best_atlas_slices = 0;
	int best_atlas_memory = 0x7FFFFFFF;
	Vector<Vector3i> best_atlas_offsets;

	// Determine best texture array atlas size by bruteforce fitting.
	while (atlas_size.x <= p_max_texture_size && atlas_size.y <= p_max_texture_size) {
		Vector<Vector2i> source_sizes;
		Vector<int> source_indices;
		source_sizes.resize(sizes.size());
		source_indices.resize(sizes.size());
		for (int i = 0; i < source_indices.size(); i++) {
			// Add padding between lightmaps.
			// Scale the padding if the lightmap will be downsampled at the end of the baking
			// process Otherwise the padding would be insufficient.
			source_sizes.write[i] =
				sizes[i] + Vector2i(2, 2).maxi(p_denoiser_range) * p_supersampling_factor;
			source_indices.write[i] = i;
		}
		Vector<Vector3i> atlas_offsets;
		atlas_offsets.resize(source_sizes.size());

		// Ensure the sizes can all fit into a single atlas layer.
		// This should always happen, and this check is only in place to prevent an infinite loop.
		for (int i = 0; i < source_sizes.size(); i++) {
			if (source_sizes[i] > atlas_size) {
				return BAKE_ERROR_ATLAS_TOO_SMALL;
			}
		}

		int slices = 0;

		while (source_sizes.size() > 0) {
			Vector<Vector3i> offsets = Geometry2D::partial_pack_rects(source_sizes, atlas_size);
			Vector<int> new_indices;
			Vector<Vector2i> new_sources;
			for (int i = 0; i < offsets.size(); i++) {
				Vector3i ofs = offsets[i];
				int sidx = source_indices[i];
				if (ofs.z > 0) {
					// valid
					ofs.z = slices;
					atlas_offsets.write[sidx] =
						ofs + Vector3i(1, 1, 0); // Center lightmap in the reserved oversized region
				}
				else {
					new_indices.push_back(sidx);
					new_sources.push_back(source_sizes[i]);
				}
			}

			source_sizes = new_sources;
			source_indices = new_indices;
			slices++;
		}

		int mem_used = atlas_size.x * atlas_size.y * slices;
		if (mem_used < best_atlas_memory) {
			best_atlas_size = atlas_size;
			best_atlas_offsets = atlas_offsets;
			best_atlas_slices = slices;
			best_atlas_memory = mem_used;
		}

		if (atlas_size.width == atlas_size.height) {
			atlas_size.width *= 2;
		}
		else {
			atlas_size.height *= 2;
		}
	}
	atlas_size = best_atlas_size;
	atlas_slices = best_atlas_slices;

	// apply the offsets and slice to all images, and also blit albedo and emission
	albedo_images.resize(atlas_slices);
	emission_images.resize(atlas_slices);

	if (p_step_function) {
		if (p_step_function(0.2, RTR("Blitting albedo and emission"), p_bake_userdata, true)) {
			return BAKE_ERROR_USER_ABORTED;
		}
	}

	for (int i = 0; i < atlas_slices; i++) {
		Ref<Image> albedo =
			Image::create_empty(atlas_size.width, atlas_size.height, false, Image::FORMAT_RGBA8);
		albedo->set_as_black();
		albedo_images.write[i] = albedo;

		Ref<Image> emission =
			Image::create_empty(atlas_size.width, atlas_size.height, false, Image::FORMAT_RGBAH);
		emission->set_as_black();
		emission_images.write[i] = emission;
	}

	// assign uv positions

	for (int m_i = 0; m_i < mesh_instances.size(); m_i++) {
		MeshInstance& mi = mesh_instances.write[m_i];
		mi.second.second.x = best_atlas_offsets[m_i].x;
		mi.second.second.y = best_atlas_offsets[m_i].y;
		mi.second.first = best_atlas_offsets[m_i].z;
		albedo_images.write[mi.second.first]->blit_rect(std::get<4>(mi.first),
			Rect2i(Vector2i(), std::get<4>(mi.first)->get_size()), mi.second.second);
		emission_images.write[mi.second.first]->blit_rect(std::get<5>(mi.first),
			Rect2(Vector2i(), std::get<5>(mi.first)->get_size()), mi.second.second);
	}

	return BAKE_OK;
}

void Lightmapper::RDState::_create_acceleration_structures(RenderingDevice* rd, Size2i atlas_size,
	int atlas_slices, AABB& bounds, int grid_size, uint32_t p_cluster_size,
	Vector<Probe>& p_probe_positions, GenerateProbes p_generate_probes,
	Vector<int>& slice_triangle_count, Vector<int>& slice_seam_count, RID& vertex_buffer,
	RID& triangle_buffer, RID& lights_buffer, RID& r_triangle_indices_buffer,
	RID& r_cluster_indices_buffer, RID& r_cluster_aabbs_buffer, RID& probe_positions_buffer,
	RID& grid_texture, RID& seams_buffer, BakeStepFunc p_step_function, void* p_bake_userdata)
{
	HashMap<Vertex, uint32_t> vertex_map;

	// fill triangles array and vertex array
	LocalVector<Triangle> triangles;
	LocalVector<Vertex> vertex_array;
	LocalVector<Seam> seams;

	slice_triangle_count.resize(atlas_slices);
	slice_seam_count.resize(atlas_slices);

	for (int i = 0; i < atlas_slices; i++) {
		slice_triangle_count.write[i] = 0;
		slice_seam_count.write[i] = 0;
	}

	bounds = AABB();

	for (int m_i = 0; m_i < mesh_instances.size(); m_i++) {
		if (p_step_function) {
			float p = float(m_i + 1) / MAX(1, mesh_instances.size()) * 0.1;
			p_step_function(0.3 + p,
				vformat(RTR("Plotting mesh into acceleration structure %d/%d"), m_i + 1,
					mesh_instances.size()),
				p_bake_userdata, false);
		}

		HashMap<Edge, EdgeUV2> edges;

		MeshInstance& mi = mesh_instances.write[m_i];

		Vector2 uv_scale =
			Vector2(std::get<4>(mi.first)->get_width(), std::get<4>(mi.first)->get_height()) /
			Vector2(atlas_size);
		Vector2 uv_offset = Vector2(mi.second.second) / Vector2(atlas_size);
		if (m_i == 0) {
			bounds.position = std::get<0>(mi.first)[0];
		}

		for (int i = 0; i < std::get<0>(mi.first).size(); i += 3) {
			Vector3 vtxs[3] = {std::get<0>(mi.first)[i + 0], std::get<0>(mi.first)[i + 1], std::get<0>(mi.first)[i + 2]};
			Vector2 uvs[3] = {std::get<1>(mi.first)[i + 0] * uv_scale + uv_offset,
				std::get<1>(mi.first)[i + 1] * uv_scale + uv_offset,
				std::get<1>(mi.first)[i + 2] * uv_scale + uv_offset};
			Vector3 normal[3] = {
				std::get<2>(mi.first)[i + 0], std::get<2>(mi.first)[i + 1], std::get<2>(mi.first)[i + 2]};

			AABB taabb;
			Triangle t;
			t.slice = mi.second.first;
			for (int k = 0; k < 3; k++) {
				bounds.expand_to(vtxs[k]);

				Vertex v;
				v.position[0] = vtxs[k].x;
				v.position[1] = vtxs[k].y;
				v.position[2] = vtxs[k].z;
				v.uv[0] = uvs[k].x;
				v.uv[1] = uvs[k].y;
				v.normal_xy[0] = normal[k].x;
				v.normal_xy[1] = normal[k].y;
				v.normal_z = normal[k].z;

				uint32_t* indexptr = vertex_map.getptr(v);

				if (indexptr) {
					t.indices[k] = *indexptr;
				}
				else {
					uint32_t new_index = vertex_map.size();
					t.indices[k] = new_index;
					vertex_map[v] = new_index;
					vertex_array.push_back(v);
				}

				if (k == 0) {
					taabb.position = vtxs[k];
				}
				else {
					taabb.expand_to(vtxs[k]);
				}
			}

			// compute seams that will need to be blended later
			for (int k = 0; k < 3; k++) {
				int n = (k + 1) % 3;

				Edge edge(vtxs[k], vtxs[n], normal[k], normal[n]);
				Vector2i edge_indices(t.indices[k], t.indices[n]);
				EdgeUV2 uv2(uvs[k], uvs[n], edge_indices, false);

				if (edge.b == edge.a) {
					continue; // degenerate, somehow
				}
				if (edge.b < edge.a) {
					SWAP(edge.a, edge.b);
					SWAP(edge.na, edge.nb);
					SWAP(std::get<0>(uv2), std::get<1>(uv2));
					SWAP(std::get<2>(uv2).x, std::get<2>(uv2).y);
					SWAP(edge_indices.x, edge_indices.y);
				}

				EdgeUV2* euv2 = edges.getptr(edge);
				if (!euv2) {
					edges[edge] = uv2;
				}
				else {
					if (std::get<0>(*euv2) == std::get<0>(uv2) && std::get<1>(*euv2) == std::get<1>(uv2)) {
						continue; // seam shared UV space, no need to blend
					}
					if (std::get<3>(*euv2)) {
						continue; // bad geometry
					}

					Seam seam = {{edge_indices, std::get<2>(*euv2)}, uint32_t(mi.second.first)};
					seams.push_back(seam);
					slice_seam_count.write[mi.second.first]++;
					std::get<3>(*euv2) = true;
				}
			}

			t.min_bounds[0] = taabb.position.x;
			t.min_bounds[1] = taabb.position.y;
			t.min_bounds[2] = taabb.position.z;
			t.max_bounds[0] = taabb.position.x + MAX(taabb.size.x, 0.0001);
			t.max_bounds[1] = taabb.position.y + MAX(taabb.size.y, 0.0001);
			t.max_bounds[2] = taabb.position.z + MAX(taabb.size.z, 0.0001);

			t.cull_mode = RSE::CULL_MODE_BACK;

			RID material = std::get<3>(mi.first)[i];
			if (material.is_valid()) {
				t.cull_mode = RendererRD::MaterialStorage::material_get_cull_mode(material);
			}
			t.pad1 = 0; // make valgrind not complain
			triangles.push_back(t);
			slice_triangle_count.write[t.slice]++;
		}
	}

	// also consider probe positions for bounds
	for (int i = 0; i < p_probe_positions.size(); i++) {
		Vector3 pp(p_probe_positions[i][0], p_probe_positions[i][1],
			p_probe_positions[i][2]);
		bounds.expand_to(pp);
	}
	bounds.grow_by(0.1); // grow a bit to avoid numerical error

	triangles.sort(); // sort by slice
	{ auto seam_cmp = [](const Seam& x, const Seam& y) { return x.second < y.second; }; SortArray<Seam, decltype(seam_cmp)>{seam_cmp}.sort(seams.ptr(), seams.size()); }

	if (p_step_function) {
		p_step_function(0.4, RTR("Optimizing acceleration structure"), p_bake_userdata, true);
	}

	// fill list of triangles in grid
	LocalVector<TriangleSort> triangle_sort;
	for (uint32_t i = 0; i < triangles.size(); i++) {
		const Triangle& t = triangles[i];
		Vector3 face[3] = {
			Vector3(vertex_array[t.indices[0]].position[0], vertex_array[t.indices[0]].position[1],
				vertex_array[t.indices[0]].position[2]),
			Vector3(vertex_array[t.indices[1]].position[0], vertex_array[t.indices[1]].position[1],
				vertex_array[t.indices[1]].position[2]),
			Vector3(vertex_array[t.indices[2]].position[0], vertex_array[t.indices[2]].position[1],
				vertex_array[t.indices[2]].position[2])};
		_plot_triangle_into_triangle_index_list(
			grid_size, Vector3i(), bounds, face, i, triangle_sort, grid_size);
	}
	// sort it
	auto cell_cmp = [](const TriangleSort& p_a, const TriangleSort& p_b) { return p_a.first.first < p_b.first.first; };
	SortArray<TriangleSort, decltype(cell_cmp)>{cell_cmp}.sort(triangle_sort.ptr(), triangle_sort.size());

	LocalVector<uint32_t> cluster_indices;
	LocalVector<ClusterAABB> cluster_aabbs;
	Vector<uint32_t> triangle_indices;
	triangle_indices.resize(triangle_sort.size());
	Vector<uint32_t> grid_indices;
	grid_indices.resize(grid_size * grid_size * grid_size * 2);
	memset(grid_indices.ptrw(), 0, grid_indices.size() * sizeof(uint32_t));

	{
		// Fill grid with cell indices.
		uint32_t last_cell = 0xFFFFFFFF;
		uint32_t* giw = grid_indices.ptrw();
		uint32_t cluster_count = 0;
		uint32_t solid_cell_count = 0;
		for (uint32_t i = 0; i < triangle_sort.size(); i++) {
			uint32_t cell = triangle_sort[i].first.first;
			if (cell != last_cell) {
				giw[cell * 2 + 1] = solid_cell_count;
				solid_cell_count++;
			}

			if ((giw[cell * 2] % p_cluster_size) == 0) {
				// Add an extra cluster every time the triangle counter reaches a multiple of the
				// cluster size.
				cluster_count++;
			}

			giw[cell * 2]++;
			last_cell = cell;
		}

		// Build fixed-size triangle clusters for all the cells to speed up the traversal. A cell
		// can hold multiple clusters that each contain a fixed amount of triangles and an AABB. The
		// tracer will check against the AABBs first to know whether it needs to visit the cell's
		// triangles.
		//
		// The building algorithm will divide the triangles recursively contained inside each cell,
		// sorting by the longest axis of the AABB on each step.
		//
		// - If the amount of triangles is less or equal to the cluster size, the AABB will be
		// stored and the algorithm stops.
		//
		// - The division by two is increased to the next power of two of half the amount of
		// triangles (with cluster size as the minimum value) to
		//   ensure the first half always fills the cluster.

		cluster_indices.resize(solid_cell_count * 2);
		cluster_aabbs.resize(cluster_count);

		uint32_t i = 0;
		uint32_t cluster_index = 0;
		uint32_t solid_cell_index = 0;
		uint32_t* tiw = triangle_indices.ptrw();
		while (i < triangle_sort.size()) {
			cluster_indices[solid_cell_index * 2] = cluster_index;
			cluster_indices[solid_cell_index * 2 + 1] = i;

			uint32_t cell = triangle_sort[i].first.first;
			uint32_t triangle_count = giw[cell * 2];
			uint32_t cell_cluster_count = (triangle_count + p_cluster_size - 1) / p_cluster_size;
			_sort_triangle_clusters(
				p_cluster_size, cluster_index, i, triangle_count, triangle_sort, cluster_aabbs);

			for (uint32_t j = 0; j < triangle_count; j++) {
				tiw[i + j] = triangle_sort[i + j].first.second;
			}

			i += triangle_count;
			cluster_index += cell_cluster_count;
			solid_cell_index++;
		}
	}
#if 0
	for (int i = 0; i < grid_size; i++) {
		for (int j = 0; j < grid_size; j++) {
			for (int k = 0; k < grid_size; k++) {
				uint32_t index = i * (grid_size * grid_size) + j * grid_size + k;
				grid_indices.write[index * 2] = float(i) / grid_size * 255;
				grid_indices.write[index * 2 + 1] = float(j) / grid_size * 255;
			}
		}
	}
#endif

#if 0
	for (int i = 0; i < grid_size; i++) {
		Vector<uint8_t> grid_usage;
		grid_usage.resize(grid_size * grid_size);
		for (int j = 0; j < grid_usage.size(); j++) {
			uint32_t ofs = i * grid_size * grid_size + j;
			uint32_t count = grid_indices[ofs * 2];
			grid_usage.write[j] = count > 0 ? 255 : 0;
		}

		Ref<Image> img = Image::create_from_data(grid_size, grid_size, false, Image::FORMAT_L8, grid_usage);
		img->save_png("res://grid_layer_" + itos(1000 + i).substr(1, 3) + ".png");
	}
#endif

	/*****************************/
	/*** CREATE GPU STRUCTURES ***/
	/*****************************/

	lights.sort();

	Vector<Vector2i> seam_buffer_vec;
	seam_buffer_vec.resize(seams.size() * 2);
	for (uint32_t i = 0; i < seams.size(); i++) {
		seam_buffer_vec.write[i * 2 + 0] = seams[i].first.first;
		seam_buffer_vec.write[i * 2 + 1] = seams[i].first.second;
	}

	{ // buffers
		vertex_buffer = rd->storage_buffer_create(
			vertex_array.size() * sizeof(Vertex), vertex_array.span().reinterpret<uint8_t>());

		triangle_buffer = rd->storage_buffer_create(
			triangles.size() * sizeof(Triangle), triangles.span().reinterpret<uint8_t>());

		r_triangle_indices_buffer =
			rd->storage_buffer_create(triangle_indices.size() * sizeof(uint32_t),
				triangle_indices.span().reinterpret<uint8_t>());

		r_cluster_indices_buffer =
			rd->storage_buffer_create(cluster_indices.size() * sizeof(uint32_t),
				cluster_indices.span().reinterpret<uint8_t>());

		r_cluster_aabbs_buffer =
			rd->storage_buffer_create(cluster_aabbs.size() * sizeof(ClusterAABB),
				cluster_aabbs.span().reinterpret<uint8_t>());

		// Even when there are no lights, the buffer must exist.
		static const Light empty_lights[1];
		Span<uint8_t> lb =
			(lights.is_empty() ? Span(empty_lights) : lights.span()).reinterpret<uint8_t>();
		lights_buffer = rd->storage_buffer_create(lb.size(), lb);

		// Even when there are no seams, the buffer must exist.
		static const Vector2i empty_seams[2] = {};
		Span<uint8_t> sb = (seam_buffer_vec.is_empty() ? Span(empty_seams) : seam_buffer_vec.span())
							   .reinterpret<uint8_t>();
		seams_buffer = rd->storage_buffer_create(sb.size(), sb);

		// Even when there are no probes, the buffer must exist.
		static const Probe empty_probes[1] = {};
		Span<uint8_t> pb =
			(p_probe_positions.is_empty() ? Span(empty_probes) : p_probe_positions.span())
				.reinterpret<uint8_t>();
		probe_positions_buffer = rd->storage_buffer_create(pb.size(), pb);
	}

	{ // grid

		RDC::TextureFormat tf;
		tf.width = grid_size;
		tf.height = grid_size;
		tf.depth = grid_size;
		tf.texture_type = RDC::TEXTURE_TYPE_3D;
		tf.usage_bits = RDC::TEXTURE_USAGE_SAMPLING_BIT | RDC::TEXTURE_USAGE_CAN_UPDATE_BIT;

		Vector<Vector<uint8_t>> texdata;
		texdata.resize(1);
		// grid and indices
		tf.format = RDC::DATA_FORMAT_R32G32_UINT;
		texdata.write[0] = grid_indices.to_byte_array();
		grid_texture = rd->texture_create(tf, RDD::TextureView(), texdata);
	}
}

static Vector<RD::Uniform> dilate_or_denoise_common_uniforms(
	RID& p_source_light_tex, RID& p_dest_light_tex)
{
	Vector<RD::Uniform> uniforms;
	{
		RD::Uniform u;
		u.uniform_type = RDC::UNIFORM_TYPE_IMAGE;
		u.binding = 0;
		u.append_id(p_dest_light_tex);
		uniforms.push_back(u);
	}

	{
		RD::Uniform u;
		u.uniform_type = RDC::UNIFORM_TYPE_TEXTURE;
		u.binding = 1;
		u.append_id(p_source_light_tex);
		uniforms.push_back(u);
	}

	return uniforms;
}

Error Lightmapper::RDState::_store_pfm(RenderingDevice* p_rd, RID p_atlas_tex, int p_index,
	const Size2i& p_atlas_size, const String& p_name, bool p_shadowmask)
{
	Vector<uint8_t> data = p_rd->texture_get_data(p_atlas_tex, p_index);
	Ref<Image> img = Image::create_from_data(p_atlas_size.width, p_atlas_size.height, false,
		p_shadowmask ? Image::FORMAT_RGBA8 : Image::FORMAT_RGBAH, data);
	img->convert(Image::FORMAT_RGBF);
	Vector<uint8_t> data_float = img->get_data();

	Error err = OK;
	Ref<FileAccess> file = FileAccess::open(p_name, FileAccess::WRITE, &err);
	ERR_FAIL_COND_V_MSG(err, err, vformat("Can't save PFN at path: '%s'.", p_name));
	file->store_line("PF");
	file->store_line(vformat("%d %d", img->get_width(), img->get_height()));
	file->store_line("-1.0");
	file->store_buffer(data_float);
	file->close();

	return OK;
}

Ref<Image> Lightmapper::RDState::_read_pfm(const String& p_name, bool p_shadowmask)
{
	Error err = OK;
	Ref<FileAccess> file = FileAccess::open(p_name, FileAccess::READ, &err);
	ERR_FAIL_COND_V_MSG(err, Ref<Image>(), vformat("Can't load PFM at path: '%s'.", p_name));
	ERR_FAIL_COND_V(file->get_line() != "PF", Ref<Image>());

	Vector<String> new_size = file->get_line().split(" ");
	ERR_FAIL_COND_V(new_size.size() != 2, Ref<Image>());
	int new_width = new_size[0].to_int();
	int new_height = new_size[1].to_int();

	float endian = file->get_line().to_float();
	Vector<uint8_t> new_data = file->get_buffer(file->get_length() - file->get_position());
	file->close();

	if (unlikely(endian > 0.0)) {
		uint32_t count = new_data.size() / 4;
		uint16_t* dst = (uint16_t*)new_data.ptrw();
		for (uint32_t j = 0; j < count; j++) {
			dst[j * 4] = BSWAP32(dst[j * 4]);
		}
	}
	Ref<Image> img =
		Image::create_from_data(new_width, new_height, false, Image::FORMAT_RGBF, new_data);
	img->convert(p_shadowmask ? Image::FORMAT_RGBA8 : Image::FORMAT_RGBAH);
	return img;
}

Lightmapper::BakeError Lightmapper::RDState::_denoise_oidn(RenderingDevice* p_rd,
	RID p_source_light_tex, RID p_source_normal_tex, RID p_dest_light_tex,
	const Size2i& p_atlas_size, int p_atlas_slices, bool p_bake_sh, bool p_shadowmask,
	const String& p_exe)
{
	Ref<DirAccess> da = DirAccess::create(DirAccess::ACCESS_FILESYSTEM);

	for (int i = 0; i < p_atlas_slices; i++) {
		String fname_norm_in =
			EditorPaths::get_cache_dir().path_join(vformat("temp_norm_%d.pfm", i));
		_store_pfm(p_rd, p_source_normal_tex, i, p_atlas_size, fname_norm_in, false);

		for (int j = 0; j < (p_bake_sh ? 4 : 1); j++) {
			int index = i * (p_bake_sh ? 4 : 1) + j;
			String fname_light_in = EditorPaths::get_cache_dir().path_join(
				vformat("temp_light_%d.pfm", index));
			String fname_out = EditorPaths::get_cache_dir().path_join(
				vformat("temp_denoised_%d.pfm", index));

			_store_pfm(p_rd, p_source_light_tex, index, p_atlas_size, fname_light_in, p_shadowmask);

			List<String> args;
			args.push_back("--device");
			args.push_back("default");

			args.push_back("--filter");
			args.push_back("RTLightmap");

			args.push_back(p_shadowmask ? "--ldr" : "--hdr");
			args.push_back(fname_light_in);

			args.push_back("--nrm");
			args.push_back(fname_norm_in);

			args.push_back("--output");
			args.push_back(fname_out);

			String str;
			int exitcode = 0;

			Error err = OS::execute(p_exe, args, &str, &exitcode, true);

			da->remove(fname_light_in);

			if (err != OK || exitcode != 0) {
				da->remove(fname_out);
				print_verbose(str);
				ERR_FAIL_V_MSG(BAKE_ERROR_LIGHTMAP_CANT_PRE_BAKE_MESHES,
					vformat("OIDN denoiser failed, return code: %d", exitcode));
			}

			Ref<Image> img = _read_pfm(fname_out, p_shadowmask);
			da->remove(fname_out);

			ERR_FAIL_COND_V(img.is_null(), BAKE_ERROR_LIGHTMAP_CANT_PRE_BAKE_MESHES);

			Vector<uint8_t> old_data = p_rd->texture_get_data(p_source_light_tex, index);
			Vector<uint8_t> new_data = img->get_data();
			img.unref(); // Avoid copy on write.

			uint32_t count = old_data.size() / 2;
			const uint16_t* src = (const uint16_t*)old_data.ptr();
			uint16_t* dst = (uint16_t*)new_data.ptrw();
			for (uint32_t k = 0; k < count; k += 4) {
				dst[k + 3] = src[k + 3];
			}

			p_rd->texture_update(p_dest_light_tex, index, new_data);
		}
		da->remove(fname_norm_in);
	}
	return BAKE_OK;
}

int Lightmapper::get_bake_texture_count() const { return rd_state->lightmap_textures.size(); }

Ref<Image> Lightmapper::get_bake_texture(int p_index) const
{
	ERR_FAIL_INDEX_V(p_index, rd_state->lightmap_textures.size(), Ref<Image>());
	return rd_state->lightmap_textures[p_index];
}

int Lightmapper::get_shadowmask_texture_count() const
{
	return rd_state->shadowmask_textures.size();
}

Ref<Image> Lightmapper::get_shadowmask_texture(int p_index) const
{
	ERR_FAIL_INDEX_V(p_index, rd_state->shadowmask_textures.size(), Ref<Image>());
	return rd_state->shadowmask_textures[p_index];
}

int Lightmapper::get_bake_mesh_count() const { return rd_state->mesh_instances.size(); }

Rect2 Lightmapper::get_bake_mesh_uv_scale(int p_index) const
{
	ERR_FAIL_COND_V(rd_state->lightmap_textures.is_empty(), Rect2());
	Rect2 uv_ofs;
	Vector2 atlas_size = Vector2(
		rd_state->lightmap_textures[0]->get_width(), rd_state->lightmap_textures[0]->get_height());
	uv_ofs.position = Vector2(rd_state->mesh_instances[p_index].second.second) / atlas_size;
	uv_ofs.size = Vector2(std::get<4>(rd_state->mesh_instances[p_index].first)->get_width(),
					  std::get<4>(rd_state->mesh_instances[p_index].first)->get_height()) /
				  atlas_size;
	return uv_ofs;
}

int Lightmapper::get_bake_probe_count() const { return rd_state->probe_positions.size(); }

Vector<Color> Lightmapper::get_bake_probe_sh(int p_probe) const
{
	ERR_FAIL_INDEX_V(p_probe, rd_state->probe_positions.size(), Vector<Color>());
	Vector<Color> ret;
	ret.resize(9);
	memcpy(ret.ptrw(), &rd_state->probe_values[p_probe * 9], sizeof(Color) * 9);
	return ret;
}

Lightmapper::BakeError Lightmapper::bake(Lightmapper::BakeQuality p_quality, bool p_use_denoiser,
	float p_denoiser_strength, int p_denoiser_range, int p_bounces, float p_bounce_indirect_energy,
	float p_bias, int p_max_texture_size, bool p_bake_sh, bool p_texture_based,
	bool p_generate_atlas, Lightmapper::GenerateProbes p_generate_probes,
	const Ref<Image>& p_environment_panorama, const Basis& p_environment_transform,
	BakeStepFunc p_step_function, void* p_step_userdata, float p_exposure_normalization,
	float p_supersampling_factor)
{
	return Lightmapper::BAKE_OK;
}

int Lightmapper::get_bake_mesh_texture_slice(int p_slice) const { return 0; }

Vector3 Lightmapper::get_bake_probe_point(int p_probe) const { return Vector3(); }

void uninitialize_lightmapper_rd_module(ModuleInitializationLevel p_level)
{
	if (p_level != MODULE_INITIALIZATION_LEVEL_SCENE) {
		return;
	}
}

void initialize_lightmapper_rd_module(ModuleInitializationLevel p_level) {}
#endif // defined(MODULE_LIGHTMAPPER_RD_ENABLED)

#if defined(MODULE_XATLAS_UNWRAP_ENABLED)
#include "servers/display/display_server.h"

#include <xatlas.h>

#include <cstring>

extern bool (*array_mesh_lightmap_unwrap_callback)(float p_texel_size, const float *p_vertices, const float *p_normals, int p_vertex_count, const int *p_indices, int p_index_count, const uint8_t *p_cache_data, bool *r_use_cache, uint8_t **r_mesh_cache, int *r_mesh_cache_size, float **r_uv, int **r_vertex, int *r_vertex_count, int **r_index, int *r_index_count, int *r_size_hint_x, int *r_size_hint_y);

bool xatlas_mesh_lightmap_unwrap_callback(float p_texel_size, const float *p_vertices, const float *p_normals, int p_vertex_count, const int *p_indices, int p_index_count, const uint8_t *p_cache_data, bool *r_use_cache, uint8_t **r_mesh_cache, int *r_mesh_cache_size, float **r_uv, int **r_vertex, int *r_vertex_count, int **r_index, int *r_index_count, int *r_size_hint_x, int *r_size_hint_y) {
	CryptoCore::HashContext ctx = CryptoCore::hash_ctx_create(CryptoCore::HASH_ALG_MD5);
	CryptoCore::hash_ctx_start(ctx);

	CryptoCore::hash_ctx_update(ctx, (unsigned char *)&p_texel_size, sizeof(float));
	CryptoCore::hash_ctx_update(ctx, (unsigned char *)p_indices, sizeof(int) * p_index_count);
	CryptoCore::hash_ctx_update(ctx, (unsigned char *)p_vertices, sizeof(float) * p_vertex_count * 3);
	CryptoCore::hash_ctx_update(ctx, (unsigned char *)p_normals, sizeof(float) * p_vertex_count * 3);

	unsigned char hash[16];
	CryptoCore::hash_ctx_finish(ctx, hash);
	CryptoCore::hash_ctx_free(ctx);

	bool cached = false;
	unsigned int cache_idx = 0;

	*r_mesh_cache = nullptr;
	*r_mesh_cache_size = 0;

	if (p_cache_data) {
		//Check if hash is in cache data
		int *cache_data = (int *)p_cache_data;
		int n_entries = cache_data[0];
		unsigned int read_idx = 1;
		for (int i = 0; i < n_entries; ++i) {
			if (memcmp(&cache_data[read_idx], hash, 16) == 0) {
				cached = true;
				cache_idx = read_idx;
				break;
			}

			read_idx += 4; // hash
			read_idx += 2; // size hint

			int vertex_count = cache_data[read_idx];
			read_idx += 1; // vertex count
			read_idx += vertex_count; // vertex
			read_idx += vertex_count * 2; // uvs

			int index_count = cache_data[read_idx];
			read_idx += 1; // index count
			read_idx += index_count; // indices
		}
	}

	if (cached) {
		int *cache_data = (int *)p_cache_data;

		cache_idx += 4;

		// Load size
		*r_size_hint_x = cache_data[cache_idx];
		*r_size_hint_y = cache_data[cache_idx + 1];
		cache_idx += 2;

		// Load vertices
		*r_vertex_count = cache_data[cache_idx];
		cache_idx++;
		*r_vertex = &cache_data[cache_idx];
		cache_idx += *r_vertex_count;

		// Load UVs
		*r_uv = (float *)&cache_data[cache_idx];
		cache_idx += *r_vertex_count * 2;

		// Load indices
		*r_index_count = cache_data[cache_idx];
		cache_idx++;
		*r_index = &cache_data[cache_idx];
	} else {
		// set up input mesh
		xatlas::MeshDecl input_mesh;
		input_mesh.indexData = p_indices;
		input_mesh.indexCount = p_index_count;
		input_mesh.indexFormat = xatlas::IndexFormat::UInt32;

		input_mesh.vertexCount = p_vertex_count;
		input_mesh.vertexPositionData = p_vertices;
		input_mesh.vertexPositionStride = sizeof(float) * 3;
		input_mesh.vertexNormalData = p_normals;
		input_mesh.vertexNormalStride = sizeof(uint32_t) * 3;
		input_mesh.vertexUvData = nullptr;
		input_mesh.vertexUvStride = 0;

		xatlas::ChartOptions chart_options;
		chart_options.fixWinding = true;

		ERR_FAIL_COND_V_MSG(p_texel_size <= 0.0f, false, "Texel size must be greater than 0.");

		xatlas::PackOptions pack_options;
		pack_options.padding = 1;
		pack_options.maxChartSize = 4094; // Lightmap atlassing needs 2 for padding between meshes, so 4096-2
		pack_options.blockAlign = true;
		pack_options.texelsPerUnit = 1.0 / p_texel_size;

		xatlas::Atlas *atlas = xatlas::Create();

		xatlas::AddMeshError err = xatlas::AddMesh(atlas, input_mesh, 1);
		ERR_FAIL_COND_V_MSG(err != xatlas::AddMeshError::Success, false, xatlas::StringForEnum(err));

		xatlas::Generate(atlas, chart_options, pack_options);

		*r_size_hint_x = atlas->width;
		*r_size_hint_y = atlas->height;

		float w = *r_size_hint_x;
		float h = *r_size_hint_y;

		if (w == 0 || h == 0) {
			xatlas::Destroy(atlas);
			return false; //could not bake because there is no area
		}

		const xatlas::Mesh &output = atlas->meshes[0];

		*r_vertex = (int *)memalloc(sizeof(int) * output.vertexCount);
		ERR_FAIL_NULL_V_MSG(*r_vertex, false, "Out of memory.");
		*r_uv = (float *)memalloc(sizeof(float) * output.vertexCount * 2);
		ERR_FAIL_NULL_V_MSG(*r_uv, false, "Out of memory.");
		*r_index = (int *)memalloc(sizeof(int) * output.indexCount);
		ERR_FAIL_NULL_V_MSG(*r_index, false, "Out of memory.");

		float max_x = 0;
		float max_y = 0;
		for (uint32_t i = 0; i < output.vertexCount; i++) {
			(*r_vertex)[i] = output.vertexArray[i].xref;
			(*r_uv)[i * 2 + 0] = output.vertexArray[i].uv[0] / w;
			(*r_uv)[i * 2 + 1] = output.vertexArray[i].uv[1] / h;
			max_x = MAX(max_x, output.vertexArray[i].uv[0]);
			max_y = MAX(max_y, output.vertexArray[i].uv[1]);
		}

		*r_vertex_count = output.vertexCount;

		for (uint32_t i = 0; i < output.indexCount; i++) {
			(*r_index)[i] = output.indexArray[i];
		}

		*r_index_count = output.indexCount;

		xatlas::Destroy(atlas);
	}

	if (*r_use_cache) {
		// Build cache data for current mesh

		unsigned int new_cache_size = 4 + 2 + 1 + *r_vertex_count + (*r_vertex_count * 2) + 1 + *r_index_count; // hash + size hint + vertex_count + vertices + uvs + index_count + indices
		new_cache_size *= sizeof(int);
		int *new_cache_data = (int *)memalloc(new_cache_size);
		unsigned int new_cache_idx = 0;

		// hash
		memcpy(&new_cache_data[new_cache_idx], hash, 16);
		new_cache_idx += 4;

		// size hint
		new_cache_data[new_cache_idx] = *r_size_hint_x;
		new_cache_data[new_cache_idx + 1] = *r_size_hint_y;
		new_cache_idx += 2;

		// vertex count
		new_cache_data[new_cache_idx] = *r_vertex_count;
		new_cache_idx++;

		// vertices
		memcpy(&new_cache_data[new_cache_idx], *r_vertex, sizeof(int) * (*r_vertex_count));
		new_cache_idx += *r_vertex_count;

		// uvs
		memcpy(&new_cache_data[new_cache_idx], *r_uv, sizeof(float) * (*r_vertex_count) * 2);
		new_cache_idx += *r_vertex_count * 2;

		// index count
		new_cache_data[new_cache_idx] = *r_index_count;
		new_cache_idx++;

		// indices
		memcpy(&new_cache_data[new_cache_idx], *r_index, sizeof(int) * (*r_index_count));

		// Return cache data to the caller
		*r_mesh_cache = (uint8_t *)new_cache_data;
		*r_mesh_cache_size = new_cache_size;
	}

	*r_use_cache = cached; // Return whether cache was used.

	return true;
}

void initialize_xatlas_unwrap_module(ModuleInitializationLevel p_level) {
	if (p_level != MODULE_INITIALIZATION_LEVEL_SCENE) {
		return;
	}

	array_mesh_lightmap_unwrap_callback = xatlas_mesh_lightmap_unwrap_callback;
}

void uninitialize_xatlas_unwrap_module(ModuleInitializationLevel p_level) {
	if (p_level != MODULE_INITIALIZATION_LEVEL_SCENE) {
		return;
	}
}
#endif // defined(MODULE_XATLAS_UNWRAP_ENABLED)

#if defined(MODULE_BETSY_ENABLED)
#include "main/splash.gen.h"
#include "servers/display/display_server.h"
#include "main/splash.gen.h"
static unsigned char stb__OMatch5[256][2] = {
	{ 0, 0 },
	{ 0, 0 },
	{ 0, 1 },
	{ 0, 1 },
	{ 1, 0 },
	{ 1, 0 },
	{ 1, 0 },
	{ 1, 1 },
	{ 1, 1 },
	{ 2, 0 },
	{ 2, 0 },
	{ 0, 4 },
	{ 2, 1 },
	{ 2, 1 },
	{ 2, 1 },
	{ 3, 0 },
	{ 3, 0 },
	{ 3, 0 },
	{ 3, 1 },
	{ 1, 5 },
	{ 3, 2 },
	{ 3, 2 },
	{ 4, 0 },
	{ 4, 0 },
	{ 4, 1 },
	{ 4, 1 },
	{ 4, 2 },
	{ 4, 2 },
	{ 4, 2 },
	{ 3, 5 },
	{ 5, 1 },
	{ 5, 1 },
	{ 5, 2 },
	{ 4, 4 },
	{ 5, 3 },
	{ 5, 3 },
	{ 5, 3 },
	{ 6, 2 },
	{ 6, 2 },
	{ 6, 2 },
	{ 6, 3 },
	{ 5, 5 },
	{ 6, 4 },
	{ 6, 4 },
	{ 4, 8 },
	{ 7, 3 },
	{ 7, 3 },
	{ 7, 3 },
	{ 7, 4 },
	{ 7, 4 },
	{ 7, 4 },
	{ 7, 5 },
	{ 5, 9 },
	{ 7, 6 },
	{ 7, 6 },
	{ 8, 4 },
	{ 8, 4 },
	{ 8, 5 },
	{ 8, 5 },
	{ 8, 6 },
	{ 8, 6 },
	{ 8, 6 },
	{ 7, 9 },
	{ 9, 5 },
	{ 9, 5 },
	{ 9, 6 },
	{ 8, 8 },
	{ 9, 7 },
	{ 9, 7 },
	{ 9, 7 },
	{ 10, 6 },
	{ 10, 6 },
	{ 10, 6 },
	{ 10, 7 },
	{ 9, 9 },
	{ 10, 8 },
	{ 10, 8 },
	{ 8, 12 },
	{ 11, 7 },
	{ 11, 7 },
	{ 11, 7 },
	{ 11, 8 },
	{ 11, 8 },
	{ 11, 8 },
	{ 11, 9 },
	{ 9, 13 },
	{ 11, 10 },
	{ 11, 10 },
	{ 12, 8 },
	{ 12, 8 },
	{ 12, 9 },
	{ 12, 9 },
	{ 12, 10 },
	{ 12, 10 },
	{ 12, 10 },
	{ 11, 13 },
	{ 13, 9 },
	{ 13, 9 },
	{ 13, 10 },
	{ 12, 12 },
	{ 13, 11 },
	{ 13, 11 },
	{ 13, 11 },
	{ 14, 10 },
	{ 14, 10 },
	{ 14, 10 },
	{ 14, 11 },
	{ 13, 13 },
	{ 14, 12 },
	{ 14, 12 },
	{ 12, 16 },
	{ 15, 11 },
	{ 15, 11 },
	{ 15, 11 },
	{ 15, 12 },
	{ 15, 12 },
	{ 15, 12 },
	{ 15, 13 },
	{ 13, 17 },
	{ 15, 14 },
	{ 15, 14 },
	{ 16, 12 },
	{ 16, 12 },
	{ 16, 13 },
	{ 16, 13 },
	{ 16, 14 },
	{ 16, 14 },
	{ 16, 14 },
	{ 15, 17 },
	{ 17, 13 },
	{ 17, 13 },
	{ 17, 14 },
	{ 16, 16 },
	{ 17, 15 },
	{ 17, 15 },
	{ 17, 15 },
	{ 18, 14 },
	{ 18, 14 },
	{ 18, 14 },
	{ 18, 15 },
	{ 17, 17 },
	{ 18, 16 },
	{ 18, 16 },
	{ 16, 20 },
	{ 19, 15 },
	{ 19, 15 },
	{ 19, 15 },
	{ 19, 16 },
	{ 19, 16 },
	{ 19, 16 },
	{ 19, 17 },
	{ 17, 21 },
	{ 19, 18 },
	{ 19, 18 },
	{ 20, 16 },
	{ 20, 16 },
	{ 20, 17 },
	{ 20, 17 },
	{ 20, 18 },
	{ 20, 18 },
	{ 20, 18 },
	{ 19, 21 },
	{ 21, 17 },
	{ 21, 17 },
	{ 21, 18 },
	{ 20, 20 },
	{ 21, 19 },
	{ 21, 19 },
	{ 21, 19 },
	{ 22, 18 },
	{ 22, 18 },
	{ 22, 18 },
	{ 22, 19 },
	{ 21, 21 },
	{ 22, 20 },
	{ 22, 20 },
	{ 20, 24 },
	{ 23, 19 },
	{ 23, 19 },
	{ 23, 19 },
	{ 23, 20 },
	{ 23, 20 },
	{ 23, 20 },
	{ 23, 21 },
	{ 21, 25 },
	{ 23, 22 },
	{ 23, 22 },
	{ 24, 20 },
	{ 24, 20 },
	{ 24, 21 },
	{ 24, 21 },
	{ 24, 22 },
	{ 24, 22 },
	{ 24, 22 },
	{ 23, 25 },
	{ 25, 21 },
	{ 25, 21 },
	{ 25, 22 },
	{ 24, 24 },
	{ 25, 23 },
	{ 25, 23 },
	{ 25, 23 },
	{ 26, 22 },
	{ 26, 22 },
	{ 26, 22 },
	{ 26, 23 },
	{ 25, 25 },
	{ 26, 24 },
	{ 26, 24 },
	{ 24, 28 },
	{ 27, 23 },
	{ 27, 23 },
	{ 27, 23 },
	{ 27, 24 },
	{ 27, 24 },
	{ 27, 24 },
	{ 27, 25 },
	{ 25, 29 },
	{ 27, 26 },
	{ 27, 26 },
	{ 28, 24 },
	{ 28, 24 },
	{ 28, 25 },
	{ 28, 25 },
	{ 28, 26 },
	{ 28, 26 },
	{ 28, 26 },
	{ 27, 29 },
	{ 29, 25 },
	{ 29, 25 },
	{ 29, 26 },
	{ 28, 28 },
	{ 29, 27 },
	{ 29, 27 },
	{ 29, 27 },
	{ 30, 26 },
	{ 30, 26 },
	{ 30, 26 },
	{ 30, 27 },
	{ 29, 29 },
	{ 30, 28 },
	{ 30, 28 },
	{ 30, 28 },
	{ 31, 27 },
	{ 31, 27 },
	{ 31, 27 },
	{ 31, 28 },
	{ 31, 28 },
	{ 31, 28 },
	{ 31, 29 },
	{ 31, 29 },
	{ 31, 30 },
	{ 31, 30 },
	{ 31, 30 },
	{ 31, 31 },
	{ 31, 31 },
};

static unsigned char stb__OMatch6[256][2] = {
	{ 0, 0 },
	{ 0, 1 },
	{ 1, 0 },
	{ 1, 0 },
	{ 1, 1 },
	{ 2, 0 },
	{ 2, 1 },
	{ 3, 0 },
	{ 3, 0 },
	{ 3, 1 },
	{ 4, 0 },
	{ 4, 0 },
	{ 4, 1 },
	{ 5, 0 },
	{ 5, 1 },
	{ 6, 0 },
	{ 6, 0 },
	{ 6, 1 },
	{ 7, 0 },
	{ 7, 0 },
	{ 7, 1 },
	{ 8, 0 },
	{ 8, 1 },
	{ 8, 1 },
	{ 8, 2 },
	{ 9, 1 },
	{ 9, 2 },
	{ 9, 2 },
	{ 9, 3 },
	{ 10, 2 },
	{ 10, 3 },
	{ 10, 3 },
	{ 10, 4 },
	{ 11, 3 },
	{ 11, 4 },
	{ 11, 4 },
	{ 11, 5 },
	{ 12, 4 },
	{ 12, 5 },
	{ 12, 5 },
	{ 12, 6 },
	{ 13, 5 },
	{ 13, 6 },
	{ 8, 16 },
	{ 13, 7 },
	{ 14, 6 },
	{ 14, 7 },
	{ 9, 17 },
	{ 14, 8 },
	{ 15, 7 },
	{ 15, 8 },
	{ 11, 16 },
	{ 15, 9 },
	{ 15, 10 },
	{ 16, 8 },
	{ 16, 9 },
	{ 16, 10 },
	{ 15, 13 },
	{ 17, 9 },
	{ 17, 10 },
	{ 17, 11 },
	{ 15, 16 },
	{ 18, 10 },
	{ 18, 11 },
	{ 18, 12 },
	{ 16, 16 },
	{ 19, 11 },
	{ 19, 12 },
	{ 19, 13 },
	{ 17, 17 },
	{ 20, 12 },
	{ 20, 13 },
	{ 20, 14 },
	{ 19, 16 },
	{ 21, 13 },
	{ 21, 14 },
	{ 21, 15 },
	{ 20, 17 },
	{ 22, 14 },
	{ 22, 15 },
	{ 25, 10 },
	{ 22, 16 },
	{ 23, 15 },
	{ 23, 16 },
	{ 26, 11 },
	{ 23, 17 },
	{ 24, 16 },
	{ 24, 17 },
	{ 27, 12 },
	{ 24, 18 },
	{ 25, 17 },
	{ 25, 18 },
	{ 28, 13 },
	{ 25, 19 },
	{ 26, 18 },
	{ 26, 19 },
	{ 29, 14 },
	{ 26, 20 },
	{ 27, 19 },
	{ 27, 20 },
	{ 30, 15 },
	{ 27, 21 },
	{ 28, 20 },
	{ 28, 21 },
	{ 28, 21 },
	{ 28, 22 },
	{ 29, 21 },
	{ 29, 22 },
	{ 24, 32 },
	{ 29, 23 },
	{ 30, 22 },
	{ 30, 23 },
	{ 25, 33 },
	{ 30, 24 },
	{ 31, 23 },
	{ 31, 24 },
	{ 27, 32 },
	{ 31, 25 },
	{ 31, 26 },
	{ 32, 24 },
	{ 32, 25 },
	{ 32, 26 },
	{ 31, 29 },
	{ 33, 25 },
	{ 33, 26 },
	{ 33, 27 },
	{ 31, 32 },
	{ 34, 26 },
	{ 34, 27 },
	{ 34, 28 },
	{ 32, 32 },
	{ 35, 27 },
	{ 35, 28 },
	{ 35, 29 },
	{ 33, 33 },
	{ 36, 28 },
	{ 36, 29 },
	{ 36, 30 },
	{ 35, 32 },
	{ 37, 29 },
	{ 37, 30 },
	{ 37, 31 },
	{ 36, 33 },
	{ 38, 30 },
	{ 38, 31 },
	{ 41, 26 },
	{ 38, 32 },
	{ 39, 31 },
	{ 39, 32 },
	{ 42, 27 },
	{ 39, 33 },
	{ 40, 32 },
	{ 40, 33 },
	{ 43, 28 },
	{ 40, 34 },
	{ 41, 33 },
	{ 41, 34 },
	{ 44, 29 },
	{ 41, 35 },
	{ 42, 34 },
	{ 42, 35 },
	{ 45, 30 },
	{ 42, 36 },
	{ 43, 35 },
	{ 43, 36 },
	{ 46, 31 },
	{ 43, 37 },
	{ 44, 36 },
	{ 44, 37 },
	{ 44, 37 },
	{ 44, 38 },
	{ 45, 37 },
	{ 45, 38 },
	{ 40, 48 },
	{ 45, 39 },
	{ 46, 38 },
	{ 46, 39 },
	{ 41, 49 },
	{ 46, 40 },
	{ 47, 39 },
	{ 47, 40 },
	{ 43, 48 },
	{ 47, 41 },
	{ 47, 42 },
	{ 48, 40 },
	{ 48, 41 },
	{ 48, 42 },
	{ 47, 45 },
	{ 49, 41 },
	{ 49, 42 },
	{ 49, 43 },
	{ 47, 48 },
	{ 50, 42 },
	{ 50, 43 },
	{ 50, 44 },
	{ 48, 48 },
	{ 51, 43 },
	{ 51, 44 },
	{ 51, 45 },
	{ 49, 49 },
	{ 52, 44 },
	{ 52, 45 },
	{ 52, 46 },
	{ 51, 48 },
	{ 53, 45 },
	{ 53, 46 },
	{ 53, 47 },
	{ 52, 49 },
	{ 54, 46 },
	{ 54, 47 },
	{ 57, 42 },
	{ 54, 48 },
	{ 55, 47 },
	{ 55, 48 },
	{ 58, 43 },
	{ 55, 49 },
	{ 56, 48 },
	{ 56, 49 },
	{ 59, 44 },
	{ 56, 50 },
	{ 57, 49 },
	{ 57, 50 },
	{ 60, 45 },
	{ 57, 51 },
	{ 58, 50 },
	{ 58, 51 },
	{ 61, 46 },
	{ 58, 52 },
	{ 59, 51 },
	{ 59, 52 },
	{ 62, 47 },
	{ 59, 53 },
	{ 60, 52 },
	{ 60, 53 },
	{ 60, 53 },
	{ 60, 54 },
	{ 61, 53 },
	{ 61, 54 },
	{ 61, 54 },
	{ 61, 55 },
	{ 62, 54 },
	{ 62, 55 },
	{ 62, 55 },
	{ 62, 56 },
	{ 63, 55 },
	{ 63, 56 },
	{ 63, 56 },
	{ 63, 57 },
	{ 63, 58 },
	{ 63, 59 },
	{ 63, 59 },
	{ 63, 60 },
	{ 63, 61 },
	{ 63, 62 },
	{ 63, 62 },
	{ 63, 63 },
};

class RDShaderFile;
class RenderingDevice;
class RenderingContextDriver;

enum BetsyFormat
{
	BETSY_FORMAT_BC1,
	BETSY_FORMAT_BC1_DITHER,
	BETSY_FORMAT_BC3,
	BETSY_FORMAT_BC4_SIGNED,
	BETSY_FORMAT_BC4_UNSIGNED,
	BETSY_FORMAT_BC5_SIGNED,
	BETSY_FORMAT_BC5_UNSIGNED,
	BETSY_FORMAT_BC6_SIGNED,
	BETSY_FORMAT_BC6_UNSIGNED,
	BETSY_FORMAT_MAX,
};

enum BetsyShaderType
{
	BETSY_SHADER_BC1_STANDARD,
	BETSY_SHADER_BC1_DITHER,
	BETSY_SHADER_BC4_SIGNED,
	BETSY_SHADER_BC4_UNSIGNED,
	BETSY_SHADER_BC6_SIGNED,
	BETSY_SHADER_BC6_UNSIGNED,
	BETSY_SHADER_ALPHA_STITCH,
	BETSY_SHADER_RGB_TO_RGBA_FLOAT,
	BETSY_SHADER_RGB_TO_RGBA_HALF,
	BETSY_SHADER_RGB_TO_RGBA_UNORM8,
	BETSY_SHADER_RGB_TO_RGBA_UNORM16,
	BETSY_SHADER_MAX,
};





void free_device();

Error _betsy_compress_bptc(
	Image* r_img, Image::UsedChannels p_channels, Image::BPTCFormat p_bptc_format);
Error _betsy_compress_s3tc(Image* r_img, Image::UsedChannels p_channels);

Error _betsy_compress_bptc(
	Image* r_img, Image::UsedChannels p_channels, Image::BPTCFormat p_bptc_format)
{
	(void)p_channels;
	(void)p_bptc_format;
	Image::Format format = r_img->get_format();
	return (format >= Image::FORMAT_RF && format <= Image::FORMAT_RGBE9995) ? OK : ERR_UNAVAILABLE;
}

Error _betsy_compress_s3tc(Image* r_img, Image::UsedChannels p_channels)
{
	(void)r_img;
	switch (p_channels) {
	case Image::USED_CHANNELS_RGB:
	case Image::USED_CHANNELS_L:
	case Image::USED_CHANNELS_RGBA:
	case Image::USED_CHANNELS_LA:
	case Image::USED_CHANNELS_R:
	case Image::USED_CHANNELS_RG:
		return OK;
	default:
		return ERR_UNAVAILABLE;
	}
}

void free_device() {}

void initialize_betsy_module(ModuleInitializationLevel p_level) {
	if (p_level != MODULE_INITIALIZATION_LEVEL_SCENE) {
		return;
	}

	Image::_image_compress_bptc_rd_func = _betsy_compress_bptc;
	Image::_image_compress_bc_rd_func = _betsy_compress_s3tc;
}

void uninitialize_betsy_module(ModuleInitializationLevel p_level) {
	if (p_level != MODULE_INITIALIZATION_LEVEL_SCENE) {
		return;
	}

	free_device();
}
#endif // defined(MODULE_BETSY_ENABLED)

#if defined(MODULE_CVTT_ENABLED)
#include <ConvectionKernels.h>
#include "servers/display/display_server.h"

void image_compress_cvtt(Image *p_image, Image::UsedChannels p_channels, Image::BPTCFormat p_bptc_format);
void image_decompress_cvtt(Image *p_image);

static void _digest_row_task(const uint8_t* in_bytes, uint8_t* out_bytes, int w, int h,
	int y_start, int bytes_per_pixel, bool is_hdr, bool is_signed,
	const cvtt::Options& p_options, const cvtt::BC7EncodingPlan& p_bc7_plan)
{
	int y_end = y_start + 4;

	cvtt::PixelBlockU8 input_blocks_ldr[cvtt::NumParallelBlocks];
	cvtt::PixelBlockF16 input_blocks_hdr[cvtt::NumParallelBlocks];

	for (int x_start = 0; x_start < w; x_start += 4 * cvtt::NumParallelBlocks) {
		int x_end = x_start + 4 * cvtt::NumParallelBlocks;

		for (int y = y_start; y < y_end; y++) {
			int first_input_element = (y - y_start) * 4;
			const uint8_t* row_start;
			if (y >= h) {
				row_start = in_bytes + (h - 1) * (w * bytes_per_pixel);
			}
			else {
				row_start = in_bytes + y * (w * bytes_per_pixel);
			}

			for (int x = x_start; x < x_end; x++) {
				const uint8_t* pixel_start;
				if (x >= w) {
					pixel_start = row_start + (w - 1) * bytes_per_pixel;
				}
				else {
					pixel_start = row_start + x * bytes_per_pixel;
				}

				int block_index = (x - x_start) / 4;
				int block_element = (x - x_start) % 4 + first_input_element;
				if (is_hdr) {
					memcpy(input_blocks_hdr[block_index].m_pixels[block_element], pixel_start,
						bytes_per_pixel);
					input_blocks_hdr[block_index].m_pixels[block_element][3] =
						0x3c00; // 1.0 (unused)
				}
				else {
					memcpy(input_blocks_ldr[block_index].m_pixels[block_element], pixel_start,
						bytes_per_pixel);
				}
			}
		}

		uint8_t output_blocks[16 * cvtt::NumParallelBlocks];

		if (is_hdr) {
			if (is_signed) {
				cvtt::Kernels::EncodeBC6HS(output_blocks, input_blocks_hdr, p_options);
			}
			else {
				cvtt::Kernels::EncodeBC6HU(output_blocks, input_blocks_hdr, p_options);
			}
		}
		else {
			cvtt::Kernels::EncodeBC7(
				output_blocks, input_blocks_ldr, p_options, p_bc7_plan);
		}

		unsigned int num_real_blocks = ((w - x_start) + 3) / 4;
		if (num_real_blocks > cvtt::NumParallelBlocks) {
			num_real_blocks = cvtt::NumParallelBlocks;
		}

		memcpy(out_bytes, output_blocks, 16 * num_real_blocks);
		out_bytes += 16 * num_real_blocks;
	}
}

void image_compress_cvtt(
	Image* p_image, Image::UsedChannels p_channels, Image::BPTCFormat p_bptc_format)
{
	uint64_t start_time = OS::get_ticks_msec();

	if (p_image->is_compressed()) {
		return; // do not compress, already compressed
	}

	int w = p_image->get_width();
	int h = p_image->get_height();

	if (w % 4 != 0 || h % 4 != 0) {
		w = w <= 2 ? w : (w + 3) & ~3;
		h = h <= 2 ? h : (h + 3) & ~3;
	}

	bool is_ldr = (p_image->get_format() <= Image::FORMAT_RGBA8);
	bool is_hdr = (p_image->get_format() >= Image::FORMAT_RF) &&
				  (p_image->get_format() <= Image::FORMAT_RGBE9995);

	if (!is_ldr && !is_hdr) {
		return; // Not a usable source format
	}

	cvtt::Options options;
	uint32_t flags = cvtt::Flags::Default;
	flags |= cvtt::Flags::BC7_RespectPunchThrough;
	if (p_channels == Image::USED_CHANNELS_RG) { // guessing this is a normal map
		flags |= cvtt::Flags::Uniform;
	}
	options.flags = flags;

	Image::Format target_format = Image::FORMAT_BPTC_RGBA;

	bool is_signed = false;
	if (is_hdr) {
		if (p_image->get_format() != Image::FORMAT_RGBH) {
			p_image->convert(Image::FORMAT_RGBH);
		}

		switch (p_bptc_format) {
		case Image::BPTC_DETECT:
			is_signed = p_image->detect_signed();
			break;
		case Image::BPTC_FORCE_SIGNED:
			is_signed = true;
			break;
		case Image::BPTC_FORCE_UNSIGNED:
			is_signed = false;
			break;
		}
		target_format = is_signed ? Image::FORMAT_BPTC_RGBF : Image::FORMAT_BPTC_RGBFU;
	}
	else {
		p_image->convert(Image::FORMAT_RGBA8); // still uses RGBA to convert
	}

	Vector<uint8_t> data;
	int64_t target_size = Image::get_image_data_size(w, h, target_format, p_image->has_mipmaps());
	int mm_count =
		p_image->has_mipmaps() ? Image::get_image_required_mipmaps(w, h, target_format) : 0;
	data.resize(target_size);

	uint8_t* wb = data.ptrw();

	int64_t dst_ofs = 0;

	int bytes_per_pixel = is_hdr ? 6 : 4;
	cvtt::BC7EncodingPlan bc7_plan;
	cvtt::Kernels::ConfigureBC7EncodingPlanFromQuality(bc7_plan, 5);

	for (int i = 0; i <= mm_count; i++) {
		Vector<uint8_t> in_data;
		int width, height;
		Image::get_image_mipmap_offset_and_dimensions(w, h, target_format, i, width, height);

		int bw = width % 4 != 0 ? width + (4 - width % 4) : width;
		int bh = height % 4 != 0 ? height + (4 - height % 4) : height;

		int64_t src_mip_ofs, src_mip_size;
		int src_mip_w, src_mip_h;
		p_image->get_mipmap_offset_size_and_dimensions(
			i, src_mip_ofs, src_mip_size, src_mip_w, src_mip_h);

		// Pad textures to nearest block by smearing.
		if (width != src_mip_w || height != src_mip_h) {
			const uint8_t* src_mip_read = p_image->ptr() + src_mip_ofs;

			// Reserve the buffer for padded image data.
			int px_size = Image::get_format_pixel_size(p_image->get_format());
			in_data.resize(width * height * px_size);
			uint8_t* ptrw = in_data.ptrw();

			int x = 0, y = 0;
			for (y = 0; y < src_mip_h; y++) {
				for (x = 0; x < src_mip_w; x++) {
					memcpy(ptrw + (width * y + x) * px_size,
						src_mip_read + (src_mip_w * y + x) * px_size, px_size);
				}

				// First, smear in x.
				for (; x < width; x++) {
					memcpy(ptrw + (width * y + x) * px_size, ptrw + (width * y + x - 1) * px_size,
						px_size);
				}
			}

			// Then, smear in y.
			for (; y < height; y++) {
				for (x = 0; x < width; x++) {
					memcpy(ptrw + (width * y + x) * px_size,
						ptrw + (width * y + x - width) * px_size, px_size);
				}
			}
		}
		else {
			// Create a buffer filled with the source mip layer data.
			in_data.resize(src_mip_size);
			memcpy(in_data.ptrw(), p_image->ptr() + src_mip_ofs, src_mip_size);
		}

		// const uint8_t *in_bytes = &rb[src_ofs];
		uint8_t* out_bytes = &wb[dst_ofs];

		for (int y_start = 0; y_start < height; y_start += 4) {
			_digest_row_task(in_data.ptr(), out_bytes, width, height, y_start, bytes_per_pixel,
				is_hdr, is_signed, options, bc7_plan);
			out_bytes += 16 * (bw / 4);
		}

		dst_ofs += Image::get_format_pixels_shifted(target_format, MAX(4, bw) * MAX(4, bh));
	}

	p_image->set_data(w, h, p_image->has_mipmaps(), target_format, data);

	print_verbose(
		vformat("CVTT: Encoding took %d ms.", OS::get_ticks_msec() - start_time));
}

void image_decompress_cvtt(Image* p_image)
{
	Image::Format target_format;
	bool is_signed = false;
	bool is_hdr = false;

	Image::Format input_format = p_image->get_format();

	switch (input_format) {
	case Image::FORMAT_BPTC_RGBA:
		target_format = Image::FORMAT_RGBA8;
		break;
	case Image::FORMAT_BPTC_RGBF:
	case Image::FORMAT_BPTC_RGBFU:
		target_format = Image::FORMAT_RGBH;
		is_signed = (input_format == Image::FORMAT_BPTC_RGBF);
		is_hdr = true;
		break;
	default:
		return; // Invalid input format
	};

	int w = p_image->get_width();
	int h = p_image->get_height();

	const uint8_t* rb = p_image->get_data().ptr();

	Vector<uint8_t> data;
	int64_t target_size = Image::get_image_data_size(w, h, target_format, p_image->has_mipmaps());
	int mm_count = p_image->get_mipmap_count();
	data.resize(target_size);

	uint8_t* wb = data.ptrw();

	int bytes_per_pixel = is_hdr ? 6 : 4;

	int64_t dst_ofs = 0;

	for (int i = 0; i <= mm_count; i++) {
		int64_t src_ofs = p_image->get_mipmap_offset(i);

		const uint8_t* in_bytes = &rb[src_ofs];
		uint8_t* out_bytes = &wb[dst_ofs];

		cvtt::PixelBlockU8 output_blocks_ldr[cvtt::NumParallelBlocks];
		cvtt::PixelBlockF16 output_blocks_hdr[cvtt::NumParallelBlocks];

		for (int y_start = 0; y_start < h; y_start += 4) {
			int y_end = y_start + 4;

			for (int x_start = 0; x_start < w; x_start += 4 * cvtt::NumParallelBlocks) {
				uint8_t input_blocks[16 * cvtt::NumParallelBlocks];
				memset(input_blocks, 0, sizeof(input_blocks));

				unsigned int num_real_blocks = ((w - x_start) + 3) / 4;
				if (num_real_blocks > cvtt::NumParallelBlocks) {
					num_real_blocks = cvtt::NumParallelBlocks;
				}

				memcpy(input_blocks, in_bytes, 16 * num_real_blocks);
				in_bytes += 16 * num_real_blocks;

				int x_end = x_start + 4 * num_real_blocks;

				if (is_hdr) {
					if (is_signed) {
						cvtt::Kernels::DecodeBC6HS(output_blocks_hdr, input_blocks);
					}
					else {
						cvtt::Kernels::DecodeBC6HU(output_blocks_hdr, input_blocks);
					}
				}
				else {
					cvtt::Kernels::DecodeBC7(output_blocks_ldr, input_blocks);
				}

				for (int y = y_start; y < y_end; y++) {
					int first_input_element = (y - y_start) * 4;
					uint8_t* row_start;
					if (y >= h) {
						row_start = out_bytes + (h - 1) * (w * bytes_per_pixel);
					}
					else {
						row_start = out_bytes + y * (w * bytes_per_pixel);
					}

					for (int x = x_start; x < x_end; x++) {
						uint8_t* pixel_start;
						if (x >= w) {
							pixel_start = row_start + (w - 1) * bytes_per_pixel;
						}
						else {
							pixel_start = row_start + x * bytes_per_pixel;
						}

						int block_index = (x - x_start) / 4;
						int block_element = (x - x_start) % 4 + first_input_element;
						if (is_hdr) {
							memcpy(pixel_start,
								output_blocks_hdr[block_index].m_pixels[block_element],
								bytes_per_pixel);
						}
						else {
							memcpy(pixel_start,
								output_blocks_ldr[block_index].m_pixels[block_element],
								bytes_per_pixel);
						}
					}
				}
			}
		}

		dst_ofs += w * h * bytes_per_pixel;
		w >>= 1;
		h >>= 1;
	}
	p_image->set_data(
		p_image->get_width(), p_image->get_height(), p_image->has_mipmaps(), target_format, data);
}

void initialize_cvtt_module(ModuleInitializationLevel p_level) {
	if (p_level != MODULE_INITIALIZATION_LEVEL_SCENE) {
		return;
	}

	Image::_image_compress_bptc_func = image_compress_cvtt;
}

void uninitialize_cvtt_module(ModuleInitializationLevel p_level) {
	if (p_level != MODULE_INITIALIZATION_LEVEL_SCENE) {
		return;
	}
}
#endif // defined(MODULE_CVTT_ENABLED)
