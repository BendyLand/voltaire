/**************************************************************************/
/*  editor_tools_modals.hh                                                */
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

#pragma once
#ifndef EDITOR_TOOLS_MODALS_HH
#define EDITOR_TOOLS_MODALS_HH

#include "scene/main/scene_tree.hh"
#include "editor/editor_ui_widgets.hh"

#if defined(TOOLS_ENABLED) && !defined(VOLTAIRE_GAME_MODULE)

namespace EditorUI
{
	struct FileEntry
	{
		String name;
		String path;
		bool is_dir = false;
		Rect2 rect;
		bool hovered = false;
	};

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
	String editor_fs_get_current_subdir();
	void editor_fs_scan(const String& p_project_path, LocalVector<FileEntry>& r_files,
		int& r_selected_idx, int& r_scroll_idx);
	void editor_fs_draw_dock(RID p_ci, const Ref<Font>& p_font, const Rect2& p_fs_rect, float p_dock_sc,
		float p_dock_hdr_h, float p_dock_btn_h, int p_dock_font, UIButton& r_new_png_btn,
		UIButton& r_new_lua_btn, UIButton& r_refresh_btn, LocalVector<FileEntry>& r_files,
		int p_selected_idx, int& r_scroll_idx, const String& p_open_file_path,
		const String& p_open_image_path, bool p_search_focused, const Color& p_col_dock,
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

	void editor_img_reset();
	void editor_img_hide_overlays();
	bool editor_img_is_image_file(const String& p_path);
	bool editor_img_is_dirty();
	String editor_img_get_open_path();
	String editor_img_get_open_rel_name();
	void editor_img_ensure_default_canvas(const String& p_project_path);
	bool editor_img_open_file(const String& p_path, const String& p_project_path, String& r_log_msg);
	bool editor_img_create_new(const String& p_project_path, const String& p_subdir, int p_w, int p_h,
		String& r_created_path, String& r_log_msg);
	bool editor_img_save(const String& p_project_path, const String& p_subdir, String& r_saved_path,
		bool& r_created_new_file, String& r_log_msg);
	void editor_img_draw_workspace(RID p_ci, const Ref<Font>& p_font, const Rect2& p_vp,
		const Rect2& p_right_dock, bool p_show_right_dock, float p_ui_sc, float p_dock_sc,
		bool p_can_assign_2d_entity);
	bool editor_img_handle_mouse_button(const InputEvent& p_event, const Rect2& p_vp,
		const Rect2& p_right_dock, bool p_show_right_dock, const String& p_project_path,
		const String& p_subdir, int& r_action_out, String& r_log_msg);
	bool editor_img_handle_mouse_motion(const InputEvent& p_event, Vector2 p_delta, const Rect2& p_vp,
		const Rect2& p_right_dock, bool p_show_right_dock);
	bool editor_img_handle_key(const InputEvent& p_event, const String& p_project_path,
		const String& p_subdir, int& r_action_out, String& r_log_msg);
	bool editor_img_is_name_focused();
	void editor_img_unfocus_name();

	struct PrimSpawnSpec
	{
		String name_prefix;
		String type_name;
		Size2 default_size = Size2(88.0f, 72.0f);
		Color default_color = Color(0.22f, 0.78f, 0.96f, 1.0f);
		bool is_3d = false;
	};

	void editor_prim_reset();
	bool editor_prim_is_open();
	void editor_prim_open(const String& p_project_path, const String& p_open_file_name,
		bool p_prefer_3d, bool p_cpp_preview_active);
	void editor_prim_close();
	void editor_prim_draw_modal(RID p_ci, const Ref<Font>& p_font, Size2 p_win_size,
		bool p_cpp_preview_active, bool p_has_open_script,
		const Color& p_col_dock, const Color& p_col_dock_hdr, const Color& p_col_vp_bg,
		const Color& p_col_border, const Color& p_col_accent,
		const Color& p_col_text, const Color& p_col_subtext);
	bool editor_prim_handle_mouse_motion(Point2 p_mouse);
	int editor_prim_handle_mouse_button(const InputEvent& p_event, const String& p_project_path,
		bool p_cpp_preview_active, bool p_has_open_script,
		PrimSpawnSpec& r_spawn_out, String& r_code_snippet_out, String& r_log_msg);
	bool editor_prim_handle_key(const InputEvent& p_event);
} // namespace EditorUI


#endif // defined(TOOLS_ENABLED) && !defined(VOLTAIRE_GAME_MODULE)

#endif // EDITOR_TOOLS_MODALS_HH
