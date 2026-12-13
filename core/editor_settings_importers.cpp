/**************************************************************************/
/*  editor_settings_importers.cpp                                         */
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

#ifdef TOOLS_ENABLED
using UITextField = std::tuple<Rect2, String, String, int, int, float, bool>;
using UIButton = std::tuple<String, Rect2, void (*)(), bool (*)(), bool, bool, bool, bool>;

bool ui_tf_handle_mouse_button(
	UITextField& r_tf, const InputEvent& p_event, const Ref<Font>& p_font, int p_font_size);
bool ui_tf_handle_mouse_motion(
	UITextField& r_tf, const InputEvent& p_event, const Ref<Font>& p_font, int p_font_size);
bool ui_tf_handle_key(UITextField& r_tf, const InputEvent& p_key_event, char32_t p_disallow_char = 0);
void ui_tf_draw(const UITextField& p_tf, RID p_ci, const Ref<Font>& p_font, bool p_focused, int p_font_size,
	const Color& p_bg, const Color& p_accent, const Color& p_border, float p_right_reserve = 0.0f);

namespace UIDraw
{
float centered_baseline_y(const Ref<Font>& p_font, const Rect2& p_rect, int p_font_size);
void draw_dock_panel(RID p_ci, const Ref<Font>& p_font, const Rect2& p_rect, const String& p_title,
	const Color& p_dock_bg, const Color& p_hdr_bg, const Color& p_title_col, float p_hdr_h = 30.0f,
	float p_right_reserve = 12.0f);
void draw_button(RID p_ci, const Ref<Font>& p_font, const UIButton& p_btn, int p_font_size = 13);
} // namespace UIDraw

namespace EditorUI
{
using FileEntry = Pair<Pair<String, String>, Pair<bool, Pair<Rect2, bool>>>;

static UITextField s_fs_search_tf = UITextField(Rect2(), String(), "Search files (Ctrl+P)...", 0, 0, 0.0f, false);
static Rect2 s_fs_clear_rect;
static bool s_fs_clear_hovered = false;
static String s_fs_current_subdir;
static int s_fs_last_vis_rows = 6;
static LocalVector<Pair<String, String>> s_fs_all_files;

static bool _fs_is_ignored_dir(const String& p_name)
{
	return p_name == "." || p_name == ".." || p_name.begins_with(".") || p_name == "obj" ||
		p_name == "build" || p_name == "node_modules" || p_name.begins_with("voltaire_game_sdk_");
}

static bool _fs_is_compiled_artifact(const String& p_name)
{
	String low = p_name.to_lower();
	return low.ends_with(".o") || low.ends_with(".d") || low.ends_with(".so") ||
		low.ends_with(".dll") || low.ends_with(".dylib") || low.ends_with(".a") ||
		low.ends_with(".gch") || low.ends_with(".pch") || low.ends_with(".pdb") ||
		low.ends_with(".ilk") || low.ends_with(".exp");
}

static void _fs_sort_entries(LocalVector<FileEntry>& r_vec)
{
	for (uint32_t i = 1; i < r_vec.size(); i++) {
		FileEntry cur = r_vec[i];
		int j = (int)i - 1;
		while (j >= 0 && cur.first.first.filenocasecmp_to(r_vec[j].first.first) < 0) {
			r_vec[j + 1] = r_vec[j];
			j--;
		}
		r_vec[j + 1] = cur;
	}
}

static void _fs_collect_recursive(const String& p_root, const String& p_rel_dir, int p_depth)
{
	if (p_depth > 5 || s_fs_all_files.size() >= 4096) {
		return;
	}
	String abs_dir = p_rel_dir.is_empty() ? p_root : p_root.path_join(p_rel_dir);
	Ref<DirAccess> da = DirAccess::open(abs_dir);
	if (da.is_null()) {
		return;
	}
	LocalVector<String> subdirs;
	da->list_dir_begin();
	String item = da->get_next();
	while (!item.is_empty()) {
		if (da->current_is_dir()) {
			if (!_fs_is_ignored_dir(item)) {
				subdirs.push_back(p_rel_dir.is_empty() ? item : p_rel_dir.path_join(item));
			}
		} else if (!item.begins_with(".") && !_fs_is_compiled_artifact(item)) {
			String rel = p_rel_dir.is_empty() ? item : p_rel_dir.path_join(item);
			s_fs_all_files.push_back({rel, p_root.path_join(rel)});
		}
		item = da->get_next();
	}
	da->list_dir_end();
	for (uint32_t i = 0; i < subdirs.size(); i++) {
		_fs_collect_recursive(p_root, subdirs[i], p_depth + 1);
	}
}

void editor_fs_reset()
{
	s_fs_search_tf = UITextField(Rect2(), String(), "Search files (Ctrl+P)...", 0, 0, 0.0f, false);
	s_fs_clear_rect = Rect2();
	s_fs_clear_hovered = false;
	s_fs_current_subdir = String();
	s_fs_all_files.clear();
}

void editor_fs_focus_search()
{
	std::get<4>(s_fs_search_tf) = 0;
	std::get<3>(s_fs_search_tf) = std::get<1>(s_fs_search_tf).length();
}

String editor_fs_get_current_subdir()
{
	return s_fs_current_subdir;
}

void editor_fs_rebuild_visible(const String& p_project_path, LocalVector<FileEntry>& r_files,
	int& r_selected_idx, int& r_scroll_idx, bool p_reset_selection)
{
	r_files.clear();
	if (p_project_path.is_empty()) {
		return;
	}
	String needle = std::get<1>(s_fs_search_tf).strip_edges().to_lower();
	if (!needle.is_empty()) {
		Vector<String> tokens = needle.split(" ", false);
		LocalVector<Pair<int, Pair<String, String>>> scored;
		for (uint32_t i = 0; i < s_fs_all_files.size(); i++) {
			const String& rel = s_fs_all_files[i].first;
			String rel_low = rel.to_lower();
			bool ok = true;
			for (int t = 0; t < tokens.size(); t++) {
				if (!rel_low.contains(tokens[t])) {
					ok = false;
					break;
				}
			}
			if (!ok) {
				continue;
			}
			String fname_low = rel.get_file().to_lower();
			const String& first_tok = tokens.is_empty() ? needle : tokens[0];
			int sc = fname_low == first_tok ? 400
				: (fname_low.begins_with(first_tok) ? 300
					: (fname_low.contains(first_tok) ? 200 : 100));
			sc -= MIN(90, rel.length());
			scored.push_back({sc, s_fs_all_files[i]});
		}
		for (uint32_t i = 1; i < scored.size(); i++) {
			auto cur = scored[i];
			int j = (int)i - 1;
			while (j >= 0 && (cur.first > scored[j].first ||
				(cur.first == scored[j].first &&
					cur.second.first.filenocasecmp_to(scored[j].second.first) < 0))) {
				scored[j + 1] = scored[j];
				j--;
			}
			scored[j + 1] = cur;
		}
		for (uint32_t i = 0; i < scored.size(); i++) {
			FileEntry fe;
			fe.first = scored[i].second;
			fe.second.first = false;
			r_files.push_back(fe);
		}
	} else {
		String target_dir = s_fs_current_subdir.is_empty()
			? p_project_path
			: p_project_path.path_join(s_fs_current_subdir);
		if (!DirAccess::dir_exists_absolute(target_dir)) {
			s_fs_current_subdir = String();
			target_dir = p_project_path;
		}
		if (!s_fs_current_subdir.is_empty()) {
			FileEntry up;
			up.first.first = "..";
			up.first.second = "..";
			up.second.first = true;
			r_files.push_back(up);
		}
		Ref<DirAccess> da = DirAccess::open(target_dir);
		if (da.is_valid()) {
			LocalVector<FileEntry> dirs;
			LocalVector<FileEntry> regular;
			da->list_dir_begin();
			String item = da->get_next();
			while (!item.is_empty()) {
				if (item != "." && item != ".." && !item.begins_with(".") &&
					!item.begins_with("voltaire_game_sdk_")) {
					FileEntry fe;
					fe.first.first = item;
					fe.first.second = target_dir.path_join(item);
					fe.second.first = da->current_is_dir();
					if (fe.second.first) {
						dirs.push_back(fe);
					} else {
						regular.push_back(fe);
					}
				}
				item = da->get_next();
			}
			da->list_dir_end();
			_fs_sort_entries(dirs);
			_fs_sort_entries(regular);
			for (uint32_t i = 0; i < dirs.size(); i++) {
				r_files.push_back(dirs[i]);
			}
			for (uint32_t i = 0; i < regular.size(); i++) {
				r_files.push_back(regular[i]);
			}
		}
	}
	if (p_reset_selection) {
		r_scroll_idx = 0;
		r_selected_idx = r_files.is_empty() ? -1 : 0;
	} else if (r_selected_idx >= (int)r_files.size()) {
		r_selected_idx = (int)r_files.size() - 1;
	}
}

void editor_fs_scan(const String& p_project_path, LocalVector<FileEntry>& r_files,
	int& r_selected_idx, int& r_scroll_idx)
{
	s_fs_all_files.clear();
	if (!p_project_path.is_empty()) {
		_fs_collect_recursive(p_project_path, String(), 0);
	}
	editor_fs_rebuild_visible(p_project_path, r_files, r_selected_idx, r_scroll_idx, false);
}

static void _fs_enter_directory(const String& p_dir_entry, const String& p_project_path,
	LocalVector<FileEntry>& r_files, int& r_selected_idx, int& r_scroll_idx)
{
	if (p_dir_entry == "..") {
		int slash = s_fs_current_subdir.rfind_char('/');
		s_fs_current_subdir = (slash >= 0) ? s_fs_current_subdir.substr(0, slash) : String();
	} else {
		s_fs_current_subdir = s_fs_current_subdir.is_empty()
			? p_dir_entry
			: s_fs_current_subdir.path_join(p_dir_entry);
	}
	editor_fs_rebuild_visible(p_project_path, r_files, r_selected_idx, r_scroll_idx, true);
}

void editor_fs_draw_dock(RID p_ci, const Ref<Font>& p_font, const Rect2& p_fs_rect, float p_dock_sc,
	float p_dock_hdr_h, float p_dock_btn_h, int p_dock_font, UIButton& r_new_png_btn,
	UIButton& r_new_lua_btn, UIButton& r_refresh_btn, LocalVector<FileEntry>& r_files,
	int p_selected_idx, int& r_scroll_idx, const String& p_open_file_path,
	const String& p_open_image_path, bool p_search_focused, const Color& p_col_dock,
	const Color& p_col_dock_hdr, const Color& p_col_vp_bg, const Color& p_col_border,
	const Color& p_col_accent, const Color& p_col_text, const Color& p_col_subtext)
{
	const bool filtering = !std::get<1>(s_fs_search_tf).strip_edges().is_empty();
	String hdr_title = filtering
		? vformat("FILES (%d)", (int)r_files.size())
		: (s_fs_current_subdir.is_empty() ? String("FILES") : ("FILES // " + s_fs_current_subdir));
	const float fb0_w = Math::round(48.0f * p_dock_sc);
	const float fb1_w = Math::round(48.0f * p_dock_sc);
	const float fb2_w = Math::round(52.0f * p_dock_sc);
	const bool fit_three = (p_fs_rect.size.x >= (fb0_w + fb1_w + fb2_w + 74.0f * p_dock_sc));
	const float reserve_w = fit_three ? (fb0_w + fb1_w + fb2_w + 18.0f) : (fb1_w + fb2_w + 14.0f);
	UIDraw::draw_dock_panel(p_ci, p_font, p_fs_rect, hdr_title, p_col_dock, p_col_dock_hdr,
		filtering ? p_col_accent : p_col_subtext, p_dock_hdr_h, reserve_w);

	const float fs_y = p_fs_rect.position.y;
	const float fs_h = p_fs_rect.size.y;
	const float btn_y = fs_y + (p_dock_hdr_h - p_dock_btn_h) * 0.5f;
	std::get<1>(r_refresh_btn) = Rect2(p_fs_rect.position.x + p_fs_rect.size.x - fb2_w - 6.0f,
		btn_y, fb2_w, p_dock_btn_h);
	std::get<1>(r_new_lua_btn) = Rect2(std::get<1>(r_refresh_btn).position.x - fb1_w - 4.0f,
		btn_y, fb1_w, p_dock_btn_h);
	if (fit_three) {
		std::get<1>(r_new_png_btn) = Rect2(std::get<1>(r_new_lua_btn).position.x - fb0_w - 4.0f,
			btn_y, fb0_w, p_dock_btn_h);
		UIDraw::draw_button(p_ci, p_font, r_new_png_btn, 11);
	} else {
		std::get<1>(r_new_png_btn) = Rect2();
	}
	UIDraw::draw_button(p_ci, p_font, r_new_lua_btn, 11);
	UIDraw::draw_button(p_ci, p_font, r_refresh_btn, 11);

	float fy = fs_y + p_dock_hdr_h + 5.0f;
	const float search_h = Math::round(26.0f * p_dock_sc);
	if (fy + search_h + 8.0f <= fs_y + fs_h && p_fs_rect.size.x > 36.0f) {
		Rect2 srect(p_fs_rect.position.x + 6.0f, fy, p_fs_rect.size.x - 12.0f, search_h);
		std::get<0>(s_fs_search_tf) = srect;
		const bool has_clear = !std::get<1>(s_fs_search_tf).is_empty() && srect.size.x > 48.0f;
		const float clr_sz = Math::round(18.0f * p_dock_sc);
		ui_tf_draw(s_fs_search_tf, p_ci, p_font, p_search_focused, p_dock_font, p_col_vp_bg,
			p_col_accent, p_col_border, has_clear ? (clr_sz + 8.0f) : 0.0f);
		s_fs_clear_rect = Rect2();
		if (has_clear) {
			s_fs_clear_rect = Rect2(srect.position.x + srect.size.x - clr_sz - 4.0f,
				srect.position.y + (search_h - clr_sz) * 0.5f, clr_sz, clr_sz);
			Renderer::canvas_item_add_rect(p_ci, s_fs_clear_rect,
				s_fs_clear_hovered ? Color(0.28f, 0.34f, 0.42f, 1.0f) : Color(0.16f, 0.20f, 0.25f, 1.0f));
			if (p_font.is_valid()) {
				p_font->draw_string(p_ci,
					Point2(s_fs_clear_rect.position.x, UIDraw::centered_baseline_y(p_font, s_fs_clear_rect, p_dock_font)),
					"x", HORIZONTAL_ALIGNMENT_CENTER, clr_sz, p_dock_font, p_col_text);
			}
		}
		fy += search_h + 5.0f;
	} else {
		std::get<0>(s_fs_search_tf) = Rect2();
		s_fs_clear_rect = Rect2();
	}

	const float fs_row_h = Math::round(24.0f * p_dock_sc);
	const float avail_list_h = MAX(0.0f, (fs_y + fs_h - 6.0f) - fy);
	const int max_fs_rows = MAX(1, (int)(avail_list_h / (fs_row_h + 1.0f)));
	s_fs_last_vis_rows = max_fs_rows;
	r_scroll_idx = CLAMP(r_scroll_idx, 0, MAX(0, (int)r_files.size() - max_fs_rows));

	if (r_files.is_empty() && p_font.is_valid() && avail_list_h >= fs_row_h && p_fs_rect.size.x > 36.0f) {
		p_font->draw_string(p_ci, Point2(p_fs_rect.position.x + 12.0f, fy + fs_row_h * 0.8f),
			filtering ? "No matching files" : "Empty folder", HORIZONTAL_ALIGNMENT_LEFT,
			p_fs_rect.size.x - 24.0f, p_dock_font, p_col_subtext);
		return;
	}

	for (uint32_t i = (uint32_t)r_scroll_idx; i < r_files.size(); i++) {
		if (fy + fs_row_h > fs_y + fs_h - 5.0f) {
			break;
		}
		FileEntry& fe = r_files[i];
		Rect2 frect(p_fs_rect.position.x + 6.0f, fy, p_fs_rect.size.x - 12.0f, fs_row_h);
		fe.second.second.first = frect;
		const bool fsel = ((int)i == p_selected_idx) ||
			(!fe.second.first &&
				(fe.first.second == p_open_file_path ||
					(!p_open_image_path.is_empty() && fe.first.second == p_open_image_path)));
		if (fsel || fe.second.second.second) {
			Renderer::canvas_item_add_rect(p_ci, frect,
				fsel ? Color(0.17f, 0.26f, 0.35f, 1.0f) : Color(0.15f, 0.19f, 0.24f, 1.0f));
		}
		if (p_font.is_valid() && p_fs_rect.size.x > 28.0f) {
			String disp = fe.second.first
				? (fe.first.first == ".." ? String("[..]  Parent Folder") : ("[DIR] " + fe.first.first))
				: fe.first.first;
			p_font->draw_string(p_ci,
				Point2(p_fs_rect.position.x + 12.0f, UIDraw::centered_baseline_y(p_font, frect, p_dock_font)),
				disp, HORIZONTAL_ALIGNMENT_LEFT, p_fs_rect.size.x - 24.0f, p_dock_font,
				fe.second.first ? p_col_accent : p_col_text);
		}
		fy += fs_row_h + 1.0f;
	}
}

bool editor_fs_handle_mouse_motion(const InputEvent& p_event, Point2 p_mouse,
	const Ref<Font>& p_font, int p_dock_font, LocalVector<FileEntry>& r_files)
{
	bool changed = ui_tf_handle_mouse_motion(s_fs_search_tf, p_event, p_font, p_dock_font);
	bool ch = !std::get<1>(s_fs_search_tf).is_empty() && s_fs_clear_rect.has_point(p_mouse);
	if (s_fs_clear_hovered != ch) {
		s_fs_clear_hovered = ch;
		changed = true;
	}
	for (uint32_t i = 0; i < r_files.size(); i++) {
		bool h = r_files[i].second.second.first.has_point(p_mouse);
		if (r_files[i].second.second.second != h) {
			r_files[i].second.second.second = h;
			changed = true;
		}
	}
	return changed;
}

int editor_fs_handle_mouse_press(const InputEvent& p_event, Point2 p_mouse, const Ref<Font>& p_font,
	int p_dock_font, const String& p_project_path, LocalVector<FileEntry>& r_files,
	int& r_selected_idx, int& r_scroll_idx, bool& r_focus_search, String& r_pick_file_path)
{
	r_focus_search = false;
	r_pick_file_path = String();
	if (!std::get<1>(s_fs_search_tf).is_empty() && s_fs_clear_rect.has_point(p_mouse)) {
		std::get<1>(s_fs_search_tf) = String();
		std::get<3>(s_fs_search_tf) = std::get<4>(s_fs_search_tf) = 0;
		std::get<5>(s_fs_search_tf) = 0.0f;
		s_fs_clear_hovered = false;
		editor_fs_rebuild_visible(p_project_path, r_files, r_selected_idx, r_scroll_idx, true);
		r_focus_search = true;
		return 1;
	}
	if (ui_tf_handle_mouse_button(s_fs_search_tf, p_event, p_font, p_dock_font)) {
		r_focus_search = true;
		return 1;
	}
	for (uint32_t i = 0; i < r_files.size(); i++) {
		if (r_files[i].second.second.first.has_point(p_mouse)) {
			r_selected_idx = (int)i;
			if (r_files[i].second.first) {
				_fs_enter_directory(r_files[i].first.first, p_project_path, r_files, r_selected_idx, r_scroll_idx);
				return 1;
			}
			r_pick_file_path = r_files[i].first.second;
			return 2;
		}
	}
	return 0;
}

void editor_fs_handle_mouse_release(const InputEvent& p_event, const Ref<Font>& p_font, int p_dock_font)
{
	if (std::get<6>(s_fs_search_tf)) {
		ui_tf_handle_mouse_button(s_fs_search_tf, p_event, p_font, p_dock_font);
	}
}

int editor_fs_handle_key(const InputEvent& p_event, const String& p_project_path,
	LocalVector<FileEntry>& r_files, int& r_selected_idx, int& r_scroll_idx,
	bool& r_keep_focus, String& r_pick_file_path)
{
	r_keep_focus = true;
	r_pick_file_path = String();
	const Key code = (p_event.key.keycode != Key::NONE) ? p_event.key.keycode : p_event.key.physical_keycode;
	if (code == Key::ESCAPE) {
		if (!std::get<1>(s_fs_search_tf).is_empty()) {
			std::get<1>(s_fs_search_tf) = String();
			std::get<3>(s_fs_search_tf) = std::get<4>(s_fs_search_tf) = 0;
			std::get<5>(s_fs_search_tf) = 0.0f;
			editor_fs_rebuild_visible(p_project_path, r_files, r_selected_idx, r_scroll_idx, true);
			return 1;
		}
		r_keep_focus = false;
		return 1;
	}
	if (code == Key::UP || code == Key::DOWN) {
		if (!r_files.is_empty()) {
			int step = (code == Key::UP) ? -1 : 1;
			r_selected_idx = (r_selected_idx < 0)
				? 0
				: CLAMP(r_selected_idx + step, 0, (int)r_files.size() - 1);
			if (r_selected_idx < r_scroll_idx) {
				r_scroll_idx = r_selected_idx;
			} else if (r_selected_idx >= r_scroll_idx + s_fs_last_vis_rows) {
				r_scroll_idx = r_selected_idx - s_fs_last_vis_rows + 1;
			}
		}
		return 1;
	}
	if (code == Key::ENTER || code == Key::KP_ENTER) {
		if (r_selected_idx >= 0 && r_selected_idx < (int)r_files.size()) {
			if (r_files[r_selected_idx].second.first) {
				_fs_enter_directory(
					r_files[r_selected_idx].first.first, p_project_path, r_files, r_selected_idx, r_scroll_idx);
				return 1;
			}
			r_pick_file_path = r_files[r_selected_idx].first.second;
			r_keep_focus = false;
			return 2;
		}
		r_keep_focus = false;
		return 1;
	}
	String prev_q = std::get<1>(s_fs_search_tf);
	if (ui_tf_handle_key(s_fs_search_tf, p_event)) {
		if (std::get<1>(s_fs_search_tf) != prev_q) {
			editor_fs_rebuild_visible(p_project_path, r_files, r_selected_idx, r_scroll_idx, true);
		}
		return 1;
	}
	return 1;
}
} // namespace EditorUI
#endif // TOOLS_ENABLED

/* -------------------------------------------------------------------------- */
/*              Embedded Editor C/C++ Syntax Highlighting Renderer            */
/* -------------------------------------------------------------------------- */

namespace {

constexpr int CPP_ML_NORMAL = 0;
constexpr int CPP_ML_BLOCK_COMMENT = 1;
constexpr int CPP_ML_RAW_STRING = 2;
constexpr int CPP_ML_PREPROC_CONT = 3;
constexpr int CPP_ML_STRING_CONT = 4;

inline bool _cpp_is_ident_start(char32_t p_ch)
{
	return (p_ch >= 'a' && p_ch <= 'z') || (p_ch >= 'A' && p_ch <= 'Z') || p_ch == '_';
}

inline bool _cpp_is_ident_char(char32_t p_ch)
{
	return _cpp_is_ident_start(p_ch) || (p_ch >= '0' && p_ch <= '9');
}

inline bool _cpp_is_digit(char32_t p_ch)
{
	return p_ch >= '0' && p_ch <= '9';
}

inline bool _cpp_is_hex_digit(char32_t p_ch)
{
	return _cpp_is_digit(p_ch) || (p_ch >= 'a' && p_ch <= 'f') || (p_ch >= 'A' && p_ch <= 'F');
}

bool _is_cpp_syntax_filename(const String& p_name)
{
	if (p_name.is_empty()) {
		return false;
	}
	String lower = p_name.to_lower();
	static const char* const k_exts[] = {
		".c", ".cpp", ".cc", ".cxx", ".c++",
		".h", ".hpp", ".hh", ".hxx", ".inl", ".ipp",
		".m", ".mm", ".glsl", ".gdshader",
		".odin", ".zig", ".rs", ".c3"
	};
	for (size_t i = 0; i < sizeof(k_exts) / sizeof(k_exts[0]); i++) {
		if (lower.ends_with(k_exts[i])) {
			return true;
		}
	}
	return false;
}

constexpr int LUA_ML_NORMAL = 0;
constexpr int LUA_ML_LONG_COMMENT = 1;
constexpr int LUA_ML_LONG_STRING = 2;

bool _is_lua_syntax_filename(const String& p_name)
{
	return !p_name.is_empty() && p_name.to_lower().ends_with(".lua");
}

bool _match_sorted_word(const String& p_word, const char* const* p_table, int p_count)
{
	CharString utf8 = p_word.utf8();
	const char* key = utf8.get_data();
	int lo = 0;
	int hi = p_count - 1;
	while (lo <= hi) {
		int mid = lo + ((hi - lo) >> 1);
		int cmp = strcmp(key, p_table[mid]);
		if (cmp == 0) {
			return true;
		}
		if (cmp < 0) {
			hi = mid - 1;
		} else {
			lo = mid + 1;
		}
	}
	return false;
}

bool _is_cpp_control_keyword(const String& p_word)
{
	static const char* const k_control[] = {
		"break", "case", "catch", "co_await", "co_return", "co_yield",
		"continue", "default", "do", "else", "for", "goto",
		"if", "return", "switch", "throw", "try", "while"
	};
	return _match_sorted_word(p_word, k_control, sizeof(k_control) / sizeof(k_control[0]));
}

bool _is_cpp_constant_keyword(const String& p_word)
{
	static const char* const k_constants[] = {
		"FAILED", "NULL", "OK", "false", "nullptr", "this", "true"
	};
	return _match_sorted_word(p_word, k_constants, sizeof(k_constants) / sizeof(k_constants[0]));
}

bool _is_cpp_builtin_type(const String& p_word)
{
	static const char* const k_types[] = {
		"auto", "bool", "char", "char16_t", "char32_t", "char8_t",
		"double", "float", "int", "int16_t", "int32_t", "int64_t", "int8_t",
		"intptr_t", "long", "ptrdiff_t", "real_t", "short", "signed",
		"size_t", "ssize_t", "uint16_t", "uint32_t", "uint64_t", "uint8_t",
		"uintptr_t", "unsigned", "void", "wchar_t"
	};
	return _match_sorted_word(p_word, k_types, sizeof(k_types) / sizeof(k_types[0]));
}

bool _is_cpp_lang_keyword(const String& p_word)
{
	static const char* const k_keywords[] = {
		"alignas", "alignof", "and", "asm", "class", "concept",
		"const", "const_cast", "consteval", "constexpr", "constinit",
		"decltype", "defined", "delete", "dynamic_cast", "enum",
		"explicit", "export", "extern", "final", "friend", "inline",
		"mutable", "namespace", "new", "noexcept", "not", "operator",
		"or", "override", "private", "protected", "public", "register",
		"reinterpret_cast", "requires", "sizeof", "static", "static_assert",
		"static_cast", "struct", "template", "thread_local", "typedef",
		"typeid", "typename", "union", "using", "virtual", "volatile"
	};
	return _match_sorted_word(p_word, k_keywords, sizeof(k_keywords) / sizeof(k_keywords[0]));
}

bool _is_lua_control_keyword(const String& p_word)
{
	static const char* const k_lua_control[] = {
		"break", "do", "else", "elseif", "end", "for", "goto",
		"if", "in", "repeat", "return", "then", "until", "while"
	};
	return _match_sorted_word(p_word, k_lua_control, sizeof(k_lua_control) / sizeof(k_lua_control[0]));
}

bool _is_lua_lang_keyword(const String& p_word)
{
	static const char* const k_lua_kw[] = {
		"and", "function", "local", "not", "or"
	};
	return _match_sorted_word(p_word, k_lua_kw, sizeof(k_lua_kw) / sizeof(k_lua_kw[0]));
}

bool _is_lua_constant_keyword(const String& p_word)
{
	static const char* const k_lua_const[] = {
		"_ENV", "_G", "_VERSION", "false", "nil", "self", "true"
	};
	return _match_sorted_word(p_word, k_lua_const, sizeof(k_lua_const) / sizeof(k_lua_const[0]));
}

bool _is_lua_builtin_module(const String& p_word)
{
	static const char* const k_lua_mods[] = {
		"coroutine", "debug", "io", "math", "os",
		"package", "string", "table", "utf8", "vltr", "voltaire"
	};
	return _match_sorted_word(p_word, k_lua_mods, sizeof(k_lua_mods) / sizeof(k_lua_mods[0]));
}

bool _try_parse_lua_long_bracket(const String& p_line, int p_pos, int& r_after_open, String& r_eqs)
{
	const int len = p_line.length();
	if (p_pos >= len || p_line[p_pos] != '[') {
		return false;
	}
	int cur = p_pos + 1;
	while (cur < len && p_line[cur] == '=') {
		cur++;
	}
	if (cur < len && p_line[cur] == '[') {
		r_eqs = p_line.substr(p_pos + 1, cur - (p_pos + 1));
		r_after_open = cur + 1;
		return true;
	}
	return false;
}

int _find_lua_long_bracket_close(const String& p_line, int p_from, const String& p_eqs)
{
	String needle = "]" + p_eqs + "]";
	int found = p_line.find(needle, p_from);
	return (found >= 0) ? (found + needle.length()) : -1;
}

bool _try_parse_raw_string_open(const String& p_line, int p_pos, int& r_after_open_paren, String& r_delim)
{
	const int len = p_line.length();
	int r_idx = p_pos;
	if (p_line[r_idx] == 'u' && r_idx + 1 < len && p_line[r_idx + 1] == '8') {
		r_idx += 2;
	} else if (p_line[r_idx] == 'u' || p_line[r_idx] == 'U' || p_line[r_idx] == 'L') {
		r_idx += 1;
	}
	if (r_idx + 2 >= len || p_line[r_idx] != 'R' || p_line[r_idx + 1] != '"') {
		return false;
	}
	int d_start = r_idx + 2;
	int d_cur = d_start;
	while (d_cur < len && (d_cur - d_start) <= 16) {
		char32_t c = p_line[d_cur];
		if (c == '(') {
			r_delim = p_line.substr(d_start, d_cur - d_start);
			r_after_open_paren = d_cur + 1;
			return true;
		}
		if (c == ' ' || c == '\t' || c == ')' || c == '\\') {
			return false;
		}
		d_cur++;
	}
	return false;
}

int _find_raw_string_close(const String& p_line, int p_from, const String& p_delim)
{
	String needle = ")" + p_delim + "\"";
	int found = p_line.find(needle, p_from);
	return (found >= 0) ? (found + needle.length()) : -1;
}

bool _line_has_trailing_backslash(const String& p_line, int p_limit)
{
	int k = p_limit - 1;
	while (k >= 0 && (p_line[k] == ' ' || p_line[k] == '\t' || p_line[k] == '\r')) {
		k--;
	}
	return (k >= 0 && p_line[k] == '\\');
}

void _push_cpp_span(LocalVector<std::pair<std::pair<int, int>, Color>>& r_spans,
	const String& p_line, int p_start, int p_end, const Color& p_color)
{
	if (p_end <= p_start) {
		return;
	}
	if (!r_spans.is_empty()) {
		std::pair<std::pair<int, int>, Color>& prev = r_spans[r_spans.size() - 1];
		if (prev.second == p_color) {
			bool only_spaces = true;
			for (int k = prev.first.second; k < p_start; k++) {
				if (p_line[k] != ' ') {
					only_spaces = false;
					break;
				}
			}
			if (only_spaces) {
				prev.first.second = p_end;
				return;
			}
		}
	}
	r_spans.push_back(std::make_pair(std::make_pair(p_start, p_end), p_color));
}

void _tokenize_cpp_line(const String& p_line, int& r_ml_state, String& r_raw_delim,
	LocalVector<std::pair<std::pair<int, int>, Color>>* r_out_spans, const Color& p_col_text)
{
	const Color col_comment(0.46f, 0.64f, 0.50f, 1.0f);
	const Color col_preproc(0.78f, 0.54f, 0.86f, 1.0f);
	const Color col_string(0.89f, 0.67f, 0.45f, 1.0f);
	const Color col_number(0.71f, 0.86f, 0.66f, 1.0f);
	const Color col_keyword(0.38f, 0.72f, 0.98f, 1.0f);
	const Color col_control(0.83f, 0.57f, 0.89f, 1.0f);
	const Color col_type(0.32f, 0.84f, 0.76f, 1.0f);
	const Color col_func(0.92f, 0.86f, 0.59f, 1.0f);
	const Color col_const(0.94f, 0.59f, 0.44f, 1.0f);
	const Color col_punct(0.68f, 0.75f, 0.83f, 1.0f);

	const int len = p_line.length();
	int i = 0;
	bool in_preproc = false;
	int comment_cut = len;

	if (r_ml_state == CPP_ML_BLOCK_COMMENT) {
		int close_idx = p_line.find("*/", 0);
		if (close_idx < 0) {
			if (r_out_spans && len > 0) {
				_push_cpp_span(*r_out_spans, p_line, 0, len, col_comment);
			}
			return;
		}
		if (r_out_spans) {
			_push_cpp_span(*r_out_spans, p_line, 0, close_idx + 2, col_comment);
		}
		i = close_idx + 2;
		r_ml_state = CPP_ML_NORMAL;
	} else if (r_ml_state == CPP_ML_RAW_STRING) {
		int close_end = _find_raw_string_close(p_line, 0, r_raw_delim);
		if (close_end < 0) {
			if (r_out_spans && len > 0) {
				_push_cpp_span(*r_out_spans, p_line, 0, len, col_string);
			}
			return;
		}
		if (r_out_spans) {
			_push_cpp_span(*r_out_spans, p_line, 0, close_end, col_string);
		}
		i = close_end;
		r_ml_state = CPP_ML_NORMAL;
		r_raw_delim = String();
	} else if (r_ml_state == CPP_ML_STRING_CONT) {
		int start = 0;
		bool closed = false;
		while (i < len) {
			if (p_line[i] == '\\') {
				if (i + 1 >= len) {
					i = len;
					break;
				}
				i += 2;
				continue;
			}
			if (p_line[i] == '"') {
				i++;
				closed = true;
				break;
			}
			i++;
		}
		if (r_out_spans && i > start) {
			_push_cpp_span(*r_out_spans, p_line, start, i, col_string);
		}
		if (!closed && _line_has_trailing_backslash(p_line, len)) {
			r_ml_state = CPP_ML_STRING_CONT;
			return;
		}
		r_ml_state = CPP_ML_NORMAL;
	} else if (r_ml_state == CPP_ML_PREPROC_CONT) {
		in_preproc = true;
		r_ml_state = CPP_ML_NORMAL;
	}

	// Check for leading '#' preprocessor directive on fresh lines.
	if (!in_preproc) {
		int ws = i;
		while (ws < len && (p_line[ws] == ' ' || p_line[ws] == '\t')) {
			ws++;
		}
		if (ws < len && p_line[ws] == '#') {
			in_preproc = true;
			int dir_start = ws;
			ws++;
			while (ws < len && (p_line[ws] == ' ' || p_line[ws] == '\t')) {
				ws++;
			}
			int word_start = ws;
			while (ws < len && _cpp_is_ident_char(p_line[ws])) {
				ws++;
			}
			String directive = p_line.substr(word_start, ws - word_start);
			if (r_out_spans) {
				_push_cpp_span(*r_out_spans, p_line, dir_start, ws, col_preproc);
			}
			i = ws;
			if (directive == "include") {
				while (i < len && (p_line[i] == ' ' || p_line[i] == '\t')) {
					i++;
				}
				if (i < len && p_line[i] == '<') {
					int hdr_start = i;
					i++;
					while (i < len && p_line[i] != '>') {
						i++;
					}
					if (i < len && p_line[i] == '>') {
						i++;
					}
					if (r_out_spans) {
						_push_cpp_span(*r_out_spans, p_line, hdr_start, i, col_string);
					}
				}
			}
		}
	}

	while (i < len) {
		char32_t ch = p_line[i];
		if (ch == ' ' || ch == '\t' || ch == '\r') {
			i++;
			continue;
		}

		// Line comment '//'
		if (ch == '/' && i + 1 < len && p_line[i + 1] == '/') {
			comment_cut = i;
			if (r_out_spans) {
				_push_cpp_span(*r_out_spans, p_line, i, len, col_comment);
			}
			i = len;
			break;
		}

		// Block comment '/* ... */'
		if (ch == '/' && i + 1 < len && p_line[i + 1] == '*') {
			int close_idx = p_line.find("*/", i + 2);
			if (close_idx < 0) {
				if (r_out_spans) {
					_push_cpp_span(*r_out_spans, p_line, i, len, col_comment);
				}
				r_ml_state = CPP_ML_BLOCK_COMMENT;
				return;
			}
			if (r_out_spans) {
				_push_cpp_span(*r_out_spans, p_line, i, close_idx + 2, col_comment);
			}
			i = close_idx + 2;
			continue;
		}

		// Raw string literal R"delim(...)delim" (with optional encoding prefix)
		if (ch == 'R' || ch == 'u' || ch == 'U' || ch == 'L') {
			int after_open = 0;
			String delim;
			if (_try_parse_raw_string_open(p_line, i, after_open, delim)) {
				int close_end = _find_raw_string_close(p_line, after_open, delim);
				if (close_end < 0) {
					if (r_out_spans) {
						_push_cpp_span(*r_out_spans, p_line, i, len, col_string);
					}
					r_ml_state = CPP_ML_RAW_STRING;
					r_raw_delim = delim;
					return;
				}
				if (r_out_spans) {
					_push_cpp_span(*r_out_spans, p_line, i, close_end, col_string);
				}
				i = close_end;
				continue;
			}
		}

		// Prefixed string/char literal (u8"...", u"...", U"...", L"...")
		int quote_pos = -1;
		if (ch == '"' || ch == '\'') {
			quote_pos = i;
		} else if ((ch == 'L' || ch == 'u' || ch == 'U') && i + 1 < len &&
				   (p_line[i + 1] == '"' || p_line[i + 1] == '\'')) {
			quote_pos = i + 1;
		} else if (ch == 'u' && i + 2 < len && p_line[i + 1] == '8' &&
				   (p_line[i + 2] == '"' || p_line[i + 2] == '\'')) {
			quote_pos = i + 2;
		}

		if (quote_pos >= 0) {
			const int lit_start = i;
			const char32_t q = p_line[quote_pos];
			i = quote_pos + 1;
			bool closed = false;
			while (i < len) {
				if (p_line[i] == '\\') {
					if (i + 1 >= len) {
						i = len;
						break;
					}
					i += 2;
					continue;
				}
				if (p_line[i] == q) {
					i++;
					closed = true;
					break;
				}
				i++;
			}
			if (r_out_spans) {
				_push_cpp_span(*r_out_spans, p_line, lit_start, i, col_string);
			}
			if (!closed && q == '"' && _line_has_trailing_backslash(p_line, len)) {
				r_ml_state = CPP_ML_STRING_CONT;
				return;
			}
			continue;
		}

		// Numeric literal
		if (_cpp_is_digit(ch) || (ch == '.' && i + 1 < len && _cpp_is_digit(p_line[i + 1]))) {
			const int num_start = i;
			if (ch == '0' && i + 1 < len && (p_line[i + 1] == 'x' || p_line[i + 1] == 'X')) {
				i += 2;
				while (i < len && (_cpp_is_hex_digit(p_line[i]) || p_line[i] == '\'' || p_line[i] == '.')) {
					i++;
				}
				if (i < len && (p_line[i] == 'p' || p_line[i] == 'P')) {
					i++;
					if (i < len && (p_line[i] == '+' || p_line[i] == '-')) {
						i++;
					}
					while (i < len && _cpp_is_digit(p_line[i])) {
						i++;
					}
				}
			} else {
				while (i < len && (_cpp_is_digit(p_line[i]) || p_line[i] == '\'' || p_line[i] == '.' ||
								   p_line[i] == 'b' || p_line[i] == 'B')) {
					i++;
				}
				if (i < len && (p_line[i] == 'e' || p_line[i] == 'E')) {
					i++;
					if (i < len && (p_line[i] == '+' || p_line[i] == '-')) {
						i++;
					}
					while (i < len && _cpp_is_digit(p_line[i])) {
						i++;
					}
				}
			}
			while (i < len && (p_line[i] == 'u' || p_line[i] == 'U' || p_line[i] == 'l' ||
							   p_line[i] == 'L' || p_line[i] == 'f' || p_line[i] == 'F')) {
				i++;
			}
			if (r_out_spans) {
				_push_cpp_span(*r_out_spans, p_line, num_start, i, col_number);
			}
			continue;
		}

		// Identifier / Keyword / Type / Function / Constant
		if (_cpp_is_ident_start(ch)) {
			const int id_start = i;
			bool has_lower = false;
			bool has_upper = false;
			while (i < len && _cpp_is_ident_char(p_line[i])) {
				char32_t ic = p_line[i];
				if (ic >= 'a' && ic <= 'z') {
					has_lower = true;
				} else if (ic >= 'A' && ic <= 'Z') {
					has_upper = true;
				}
				i++;
			}

			if (r_out_spans) {
				String word = p_line.substr(id_start, i - id_start);
				int look = i;
				while (look < len && (p_line[look] == ' ' || p_line[look] == '\t')) {
					look++;
				}
				const bool followed_by_paren = (look < len && p_line[look] == '(');
				const bool followed_by_scope =
					(look + 1 < len && p_line[look] == ':' && p_line[look + 1] == ':');

				Color tok_col = p_col_text;
				if (_is_cpp_control_keyword(word)) {
					tok_col = col_control;
				} else if (_is_cpp_constant_keyword(word)) {
					tok_col = col_const;
				} else if (_is_cpp_builtin_type(word)) {
					tok_col = col_type;
				} else if (_is_cpp_lang_keyword(word)) {
					tok_col = col_keyword;
				} else if (followed_by_scope) {
					tok_col = col_type;
				} else if (ch >= 'A' && ch <= 'Z' && has_lower) {
					tok_col = col_type;
				} else if (has_upper && !has_lower && (i - id_start) >= 2) {
					tok_col = followed_by_paren ? col_func : col_const;
				} else if (followed_by_paren) {
					tok_col = col_func;
				}

				_push_cpp_span(*r_out_spans, p_line, id_start, i, tok_col);
			}
			continue;
		}

		// Operators & punctuation
		const int punct_start = i;
		i++;
		while (i < len) {
			char32_t pc = p_line[i];
			if (pc == ' ' || pc == '\t' || pc == '\r' || pc == '"' || pc == '\'' ||
				_cpp_is_ident_start(pc) || _cpp_is_digit(pc)) {
				break;
			}
			if (pc == '/' && i + 1 < len && (p_line[i + 1] == '/' || p_line[i + 1] == '*')) {
				break;
			}
			if (pc == '.' && i + 1 < len && _cpp_is_digit(p_line[i + 1])) {
				break;
			}
			i++;
		}
		if (r_out_spans) {
			_push_cpp_span(*r_out_spans, p_line, punct_start, i, col_punct);
		}
	}

	if (in_preproc && _line_has_trailing_backslash(p_line, comment_cut)) {
		r_ml_state = CPP_ML_PREPROC_CONT;
	}
}

} // namespace

namespace EditorUI {

namespace {

using ScriptUndoSnapshot = std::tuple<Vector<String>, int, int, int, int, bool>;

constexpr int SCRIPT_MAX_UNDO_STEPS = 128;
constexpr int SCRIPT_COALESCE_NONE = 0;
constexpr int SCRIPT_COALESCE_INSERT = 1;
constexpr int SCRIPT_COALESCE_BACKSPACE = 2;
constexpr int SCRIPT_COALESCE_DELETE = 3;

String s_script_tracked_path;
int s_caret_col = 0;
int s_anchor_line = 0;
int s_anchor_col = 0;
int s_preferred_col = 0;
float s_scroll_x = 0.0f;
bool s_mouse_selecting = false;
uint64_t s_last_double_click_ms = 0;
int s_last_double_click_line = -1;
String s_internal_clipboard;

LocalVector<ScriptUndoSnapshot> s_undo_stack;
LocalVector<ScriptUndoSnapshot> s_redo_stack;
int s_last_coalesce_kind = SCRIPT_COALESCE_NONE;
int s_last_coalesce_line = -1;
uint64_t s_last_coalesce_ms = 0;

void _clamp_script_pos(const Vector<String>& p_lines, int& r_line, int& r_col)
{
	if (p_lines.is_empty()) {
		r_line = 0;
		r_col = 0;
		return;
	}
	r_line = CLAMP(r_line, 0, (int)p_lines.size() - 1);
	r_col = CLAMP(r_col, 0, p_lines[r_line].length());
}

void _clamp_all_script_positions(const Vector<String>& p_lines, int& r_caret_line)
{
	_clamp_script_pos(p_lines, r_caret_line, s_caret_col);
	_clamp_script_pos(p_lines, s_anchor_line, s_anchor_col);
}

bool _script_has_selection(int p_caret_line)
{
	return (p_caret_line != s_anchor_line) || (s_caret_col != s_anchor_col);
}

void _script_ordered_selection(int p_caret_line, int& r_l0, int& r_c0, int& r_l1, int& r_c1)
{
	if (s_anchor_line < p_caret_line ||
		(s_anchor_line == p_caret_line && s_anchor_col <= s_caret_col)) {
		r_l0 = s_anchor_line;
		r_c0 = s_anchor_col;
		r_l1 = p_caret_line;
		r_c1 = s_caret_col;
	} else {
		r_l0 = p_caret_line;
		r_c0 = s_caret_col;
		r_l1 = s_anchor_line;
		r_c1 = s_anchor_col;
	}
}

void _script_collapse_selection_to_caret(int p_caret_line)
{
	s_anchor_line = p_caret_line;
	s_anchor_col = s_caret_col;
}

void _script_ensure_caret_visible(
	const Vector<String>& p_lines, int p_caret_line, int& r_scroll_line, int p_max_vis)
{
	const int total = MAX(1, (int)p_lines.size());
	const int vis = MAX(1, p_max_vis);
	if (p_caret_line < r_scroll_line) {
		r_scroll_line = p_caret_line;
	} else if (p_caret_line >= r_scroll_line + vis) {
		r_scroll_line = p_caret_line - vis + 1;
	}
	r_scroll_line = CLAMP(r_scroll_line, 0, MAX(0, total - 1));
}

void _script_break_coalesce()
{
	s_last_coalesce_kind = SCRIPT_COALESCE_NONE;
	s_last_coalesce_line = -1;
	s_last_coalesce_ms = 0;
}

void _script_push_undo(const Vector<String>& p_lines, int p_caret_line, int p_caret_col,
	int p_anchor_line, int p_anchor_col, bool p_dirty, int p_coalesce_kind = SCRIPT_COALESCE_NONE)
{
	const uint64_t now_ms = OS::get_ticks_msec();
	if (p_coalesce_kind != SCRIPT_COALESCE_NONE &&
		p_coalesce_kind == s_last_coalesce_kind &&
		p_caret_line == s_last_coalesce_line &&
		!s_undo_stack.is_empty() &&
		(now_ms - s_last_coalesce_ms) <= 600) {
		s_last_coalesce_ms = now_ms;
		s_redo_stack.clear();
		return;
	}

	if ((int)s_undo_stack.size() >= SCRIPT_MAX_UNDO_STEPS) {
		s_undo_stack.remove_at(0);
	}
	s_undo_stack.push_back(ScriptUndoSnapshot(
		p_lines, p_caret_line, p_caret_col, p_anchor_line, p_anchor_col, p_dirty));
	s_redo_stack.clear();

	s_last_coalesce_kind = p_coalesce_kind;
	s_last_coalesce_line = p_caret_line;
	s_last_coalesce_ms = now_ms;
}

String _script_get_selected_text(const Vector<String>& p_lines, int p_caret_line)
{
	if (!_script_has_selection(p_caret_line) || p_lines.is_empty()) {
		return String();
	}
	int l0, c0, l1, c1;
	_script_ordered_selection(p_caret_line, l0, c0, l1, c1);
	_clamp_script_pos(p_lines, l0, c0);
	_clamp_script_pos(p_lines, l1, c1);

	if (l0 == l1) {
		return p_lines[l0].substr(c0, c1 - c0);
	}
	String out = p_lines[l0].substr(c0);
	for (int idx = l0 + 1; idx < l1; idx++) {
		out += "\n";
		out += p_lines[idx];
	}
	out += "\n";
	out += p_lines[l1].substr(0, c1);
	return out;
}

bool _script_delete_selection(Vector<String>& r_lines, int& r_caret_line)
{
	if (!_script_has_selection(r_caret_line) || r_lines.is_empty()) {
		return false;
	}
	int l0, c0, l1, c1;
	_script_ordered_selection(r_caret_line, l0, c0, l1, c1);
	_clamp_script_pos(r_lines, l0, c0);
	_clamp_script_pos(r_lines, l1, c1);

	String merged = r_lines[l0].substr(0, c0) + r_lines[l1].substr(c1);
	r_lines.write[l0] = merged;
	for (int count = l1 - l0; count > 0; count--) {
		r_lines.remove_at(l0 + 1);
	}
	if (r_lines.is_empty()) {
		r_lines.push_back("");
	}
	r_caret_line = l0;
	s_caret_col = c0;
	_script_collapse_selection_to_caret(r_caret_line);
	s_preferred_col = s_caret_col;
	return true;
}

void _script_insert_text(Vector<String>& r_lines, int& r_caret_line, const String& p_text)
{
	if (r_lines.is_empty()) {
		r_lines.push_back("");
	}
	_clamp_script_pos(r_lines, r_caret_line, s_caret_col);

	String clean = p_text.replace("\r\n", "\n").replace("\r", "\n").replace("\t", "    ");
	Vector<String> parts = clean.split("\n", true);
	if (parts.is_empty()) {
		return;
	}

	const String cur = r_lines[r_caret_line];
	const String prefix = cur.substr(0, s_caret_col);
	const String suffix = cur.substr(s_caret_col);

	if (parts.size() == 1) {
		r_lines.write[r_caret_line] = prefix + parts[0] + suffix;
		s_caret_col += parts[0].length();
	} else {
		r_lines.write[r_caret_line] = prefix + parts[0];
		for (int k = 1; k < parts.size() - 1; k++) {
			r_lines.insert(r_caret_line + k, parts[k]);
		}
		const int last_idx = parts.size() - 1;
		r_lines.insert(r_caret_line + last_idx, parts[last_idx] + suffix);
		r_caret_line += last_idx;
		s_caret_col = parts[last_idx].length();
	}
	_script_collapse_selection_to_caret(r_caret_line);
	s_preferred_col = s_caret_col;
}

int _script_char_class(char32_t p_ch)
{
	if (p_ch == ' ' || p_ch == '\t') {
		return 0;
	}
	if (_cpp_is_ident_char(p_ch)) {
		return 1;
	}
	return 2;
}

int _script_prev_word_col(const String& p_line, int p_col)
{
	int c = CLAMP(p_col, 0, p_line.length());
	while (c > 0 && _script_char_class(p_line[c - 1]) == 0) {
		c--;
	}
	if (c > 0) {
		int cls = _script_char_class(p_line[c - 1]);
		while (c > 0 && _script_char_class(p_line[c - 1]) == cls) {
			c--;
		}
	}
	return c;
}

int _script_next_word_col(const String& p_line, int p_col)
{
	const int len = p_line.length();
	int c = CLAMP(p_col, 0, len);
	if (c < len) {
		int cls = _script_char_class(p_line[c]);
		if (cls != 0) {
			while (c < len && _script_char_class(p_line[c]) == cls) {
				c++;
			}
		} else {
			while (c < len && _script_char_class(p_line[c]) == 0) {
				c++;
			}
		}
	}
	return c;
}

float _script_prefix_width(const Ref<Font>& p_font, const String& p_line, int p_col, int p_font_size)
{
	if (p_col <= 0 || p_font.is_null() || p_line.is_empty()) {
		return 0.0f;
	}
	int clamped = MIN(p_col, p_line.length());
	return p_font->get_string_size(p_line.substr(0, clamped), HORIZONTAL_ALIGNMENT_LEFT, -1, p_font_size).x;
}

int _script_hit_test_col(
	const Ref<Font>& p_font, const String& p_line, float p_local_x, int p_font_size)
{
	const int len = p_line.length();
	if (len == 0 || p_font.is_null() || p_local_x <= 0.0f) {
		return 0;
	}
	int lo = 0;
	int hi = len;
	while (lo < hi) {
		int mid = lo + ((hi - lo) >> 1);
		float w = _script_prefix_width(p_font, p_line, mid + 1, p_font_size);
		if (w < p_local_x) {
			lo = mid + 1;
		} else {
			hi = mid;
		}
	}
	if (lo >= len) {
		float w_prev = _script_prefix_width(p_font, p_line, len - 1, p_font_size);
		float w_end = _script_prefix_width(p_font, p_line, len, p_font_size);
		return (p_local_x < (w_prev + w_end) * 0.5f) ? (len - 1) : len;
	}
	float w0 = _script_prefix_width(p_font, p_line, lo, p_font_size);
	float w1 = _script_prefix_width(p_font, p_line, lo + 1, p_font_size);
	return (p_local_x < (w0 + w1) * 0.5f) ? lo : (lo + 1);
}

void _script_set_clipboard(const String& p_text)
{
	s_internal_clipboard = p_text;
	if (DisplayServer::is_initialized()) {
		DisplayServer::clipboard_set(p_text);
	}
}

String _script_get_clipboard()
{
	if (DisplayServer::is_initialized()) {
		String sys = DisplayServer::clipboard_get();
		if (!sys.is_empty()) {
			return sys;
		}
	}
	return s_internal_clipboard;
}

} // namespace

void editor_script_reset_file(const String& p_path, const Vector<String>& p_prev_lines,
	bool p_prev_dirty, int p_prev_caret_line, bool p_preserve_undo_if_same,
	const Vector<String>& p_new_lines)
{
	_script_break_coalesce();
	s_mouse_selecting = false;

	if (p_preserve_undo_if_same && !p_path.is_empty() && p_path == s_script_tracked_path &&
		!p_prev_lines.is_empty()) {
		bool differs = (p_prev_lines.size() != p_new_lines.size());
		if (!differs) {
			for (int i = 0; i < p_prev_lines.size(); i++) {
				if (p_prev_lines[i] != p_new_lines[i]) {
					differs = true;
					break;
				}
			}
		}
		if (differs) {
			int cl = p_prev_caret_line;
			int cc = s_caret_col;
			_clamp_script_pos(p_prev_lines, cl, cc);
			_script_push_undo(p_prev_lines, cl, cc, cl, cc, p_prev_dirty, SCRIPT_COALESCE_NONE);
		}
		int new_cl = CLAMP(p_prev_caret_line, 0, MAX(0, (int)p_new_lines.size() - 1));
		_clamp_script_pos(p_new_lines, new_cl, s_caret_col);
		s_anchor_line = new_cl;
		s_anchor_col = s_caret_col;
		s_preferred_col = s_caret_col;
		return;
	}

	s_script_tracked_path = p_path;
	s_caret_col = 0;
	s_anchor_line = 0;
	s_anchor_col = 0;
	s_preferred_col = 0;
	s_scroll_x = 0.0f;
	s_undo_stack.clear();
	s_redo_stack.clear();
}

void editor_script_set_caret(
	const Vector<String>& p_lines, int& r_caret_line, int p_line, int p_col)
{
	r_caret_line = p_line;
	s_caret_col = p_col;
	_clamp_script_pos(p_lines, r_caret_line, s_caret_col);
	_script_collapse_selection_to_caret(r_caret_line);
	s_preferred_col = s_caret_col;
	s_mouse_selecting = false;
	_script_break_coalesce();
}

bool editor_script_is_dragging()
{
	return s_mouse_selecting;
}

bool editor_script_handle_mouse_button(const InputEvent& p_event, const Ref<Font>& p_font,
	const Rect2& p_vp, float p_gutter_w, float p_line_h, const Vector<String>& p_lines,
	int& r_scroll_line, int& r_caret_line)
{
	if (p_event.type != InputEventType::MOUSE_BUTTON ||
		p_event.mouse_button.button_index != MouseButton::LEFT) {
		return false;
	}
	if (!p_event.is_pressed()) {
		if (s_mouse_selecting) {
			s_mouse_selecting = false;
			return true;
		}
		return false;
	}
	if (p_lines.is_empty()) {
		return false;
	}

	_clamp_all_script_positions(p_lines, r_caret_line);
	_script_break_coalesce();

	const Point2 mpos = p_event.mouse_button.position;
	if (mpos.y < p_vp.position.y + 31.0f) {
		return false;
	}
	const float top_y = p_vp.position.y + 36.0f;
	const float base_x = p_vp.position.x + p_gutter_w + 10.0f;
	const int row_offset = (int)Math::floor((mpos.y - top_y) / MAX(1.0f, p_line_h));
	const int hit_line = CLAMP(r_scroll_line + row_offset, 0, (int)p_lines.size() - 1);
	const float local_x = (mpos.x - base_x) + s_scroll_x;
	const int hit_col = _script_hit_test_col(
		p_font, p_lines[hit_line], local_x, DisplayScale::script_font_size());

	const uint64_t now_ms = OS::get_ticks_msec();

	// Triple-click selects the entire line
	if (!p_event.mouse_button.double_click && hit_line == s_last_double_click_line &&
		(now_ms - s_last_double_click_ms) < 400) {
		s_last_double_click_ms = 0;
		s_last_double_click_line = -1;
		s_anchor_line = hit_line;
		s_anchor_col = 0;
		if (hit_line + 1 < p_lines.size()) {
			r_caret_line = hit_line + 1;
			s_caret_col = 0;
		} else {
			r_caret_line = hit_line;
			s_caret_col = p_lines[hit_line].length();
		}
		s_preferred_col = s_caret_col;
		s_mouse_selecting = false;
		return true;
	}

	// Double-click selects the word / token under the cursor
	if (p_event.mouse_button.double_click) {
		s_last_double_click_ms = now_ms;
		s_last_double_click_line = hit_line;
		const String& ln = p_lines[hit_line];
		const int len = ln.length();
		if (len == 0) {
			r_caret_line = hit_line;
			s_caret_col = 0;
			_script_collapse_selection_to_caret(r_caret_line);
		} else {
			int pivot = CLAMP(hit_col, 0, len - 1);
			if (hit_col == len && len > 0) {
				pivot = len - 1;
			} else if (hit_col > 0 && !_cpp_is_ident_char(ln[pivot]) && _cpp_is_ident_char(ln[hit_col - 1])) {
				pivot = hit_col - 1;
			}
			const int cls = _script_char_class(ln[pivot]);
			int w0 = pivot;
			int w1 = pivot + 1;
			while (w0 > 0 && _script_char_class(ln[w0 - 1]) == cls) {
				w0--;
			}
			while (w1 < len && _script_char_class(ln[w1]) == cls) {
				w1++;
			}
			s_anchor_line = hit_line;
			s_anchor_col = w0;
			r_caret_line = hit_line;
			s_caret_col = w1;
		}
		s_preferred_col = s_caret_col;
		s_mouse_selecting = false;
		return true;
	}

	// Clicking in the line-number gutter selects the whole line (with Shift extending)
	if (mpos.x < p_vp.position.x + p_gutter_w + 2.0f) {
		if (!p_event.is_shift_pressed()) {
			s_anchor_line = hit_line;
			s_anchor_col = 0;
		}
		if (hit_line + 1 < p_lines.size()) {
			r_caret_line = hit_line + 1;
			s_caret_col = 0;
		} else {
			r_caret_line = hit_line;
			s_caret_col = p_lines[hit_line].length();
		}
		s_preferred_col = s_caret_col;
		s_mouse_selecting = true;
		return true;
	}

	r_caret_line = hit_line;
	s_caret_col = hit_col;
	if (!p_event.is_shift_pressed()) {
		_script_collapse_selection_to_caret(r_caret_line);
	}
	s_preferred_col = s_caret_col;
	s_mouse_selecting = true;
	return true;
}

bool editor_script_handle_mouse_motion(const InputEvent& p_event, const Ref<Font>& p_font,
	const Rect2& p_vp, float p_gutter_w, float p_line_h, const Vector<String>& p_lines,
	int& r_scroll_line, int& r_caret_line)
{
	if (!s_mouse_selecting || p_event.type != InputEventType::MOUSE_MOTION || p_lines.is_empty()) {
		return false;
	}
	if ((p_event.mouse_motion.button_mask & (uint32_t)MouseButtonMask::LEFT) == 0) {
		s_mouse_selecting = false;
		return false;
	}

	const Point2 mpos = p_event.mouse_motion.position;
	const float top_y = p_vp.position.y + 36.0f;
	const float bot_y = p_vp.position.y + p_vp.size.y - 6.0f;
	const int max_vis = MAX(1, (int)((p_vp.size.y - 42.0f) / MAX(1.0f, p_line_h)));

	if (mpos.y < top_y && r_scroll_line > 0) {
		r_scroll_line = MAX(0, r_scroll_line - 1);
	} else if (mpos.y > bot_y && r_scroll_line + max_vis < p_lines.size()) {
		r_scroll_line = MIN((int)p_lines.size() - 1, r_scroll_line + 1);
	}

	const float base_x = p_vp.position.x + p_gutter_w + 10.0f;
	const int row_offset = (int)Math::floor((mpos.y - top_y) / MAX(1.0f, p_line_h));
	const int hit_line = CLAMP(r_scroll_line + row_offset, 0, (int)p_lines.size() - 1);
	const float local_x = (mpos.x - base_x) + s_scroll_x;
	const int hit_col = _script_hit_test_col(
		p_font, p_lines[hit_line], local_x, DisplayScale::script_font_size());

	if (hit_line != r_caret_line || hit_col != s_caret_col) {
		r_caret_line = hit_line;
		s_caret_col = hit_col;
		s_preferred_col = s_caret_col;
		return true;
	}
	return false;
}

bool editor_script_handle_key(const InputEvent& p_event, const Rect2& p_vp, float p_line_h,
	Vector<String>& r_lines, int& r_scroll_line, int& r_caret_line, bool& r_dirty)
{
	if (p_event.type != InputEventType::KEY || !p_event.is_pressed()) {
		return false;
	}
	if (r_lines.is_empty()) {
		r_lines.push_back("");
	}
	_clamp_all_script_positions(r_lines, r_caret_line);

	const Key code = (p_event.key.keycode != Key::NONE) ? p_event.key.keycode
														: p_event.key.physical_keycode;
	const bool ctrl = p_event.is_ctrl_pressed() || p_event.is_meta_pressed();
	const bool shift = p_event.is_shift_pressed();
	const int max_vis = MAX(1, (int)((p_vp.size.y - 42.0f) / MAX(1.0f, p_line_h)));

	// Escape clears active selection first before unfocusing editor
	if (code == Key::ESCAPE) {
		if (_script_has_selection(r_caret_line)) {
			_script_collapse_selection_to_caret(r_caret_line);
			_script_break_coalesce();
			return true;
		}
		return false;
	}

	// Undo: Ctrl+Z / Cmd+Z (without Shift)
	if (ctrl && !shift && code == Key::Z) {
		_script_break_coalesce();
		if (s_undo_stack.is_empty()) {
			return true;
		}
		if ((int)s_redo_stack.size() >= SCRIPT_MAX_UNDO_STEPS) {
			s_redo_stack.remove_at(0);
		}
		s_redo_stack.push_back(ScriptUndoSnapshot(
			r_lines, r_caret_line, s_caret_col, s_anchor_line, s_anchor_col, r_dirty));

		const ScriptUndoSnapshot snap = s_undo_stack[s_undo_stack.size() - 1];
		s_undo_stack.remove_at(s_undo_stack.size() - 1);

		r_lines = std::get<0>(snap);
		if (r_lines.is_empty()) {
			r_lines.push_back("");
		}
		r_caret_line = std::get<1>(snap);
		s_caret_col = std::get<2>(snap);
		s_anchor_line = std::get<3>(snap);
		s_anchor_col = std::get<4>(snap);
		r_dirty = std::get<5>(snap);
		_clamp_all_script_positions(r_lines, r_caret_line);
		s_preferred_col = s_caret_col;
		_script_ensure_caret_visible(r_lines, r_caret_line, r_scroll_line, max_vis);
		return true;
	}

	// Redo: Ctrl+Y / Cmd+Y or Ctrl+Shift+Z / Cmd+Shift+Z
	if (ctrl && (code == Key::Y || (shift && code == Key::Z))) {
		_script_break_coalesce();
		if (s_redo_stack.is_empty()) {
			return true;
		}
		if ((int)s_undo_stack.size() >= SCRIPT_MAX_UNDO_STEPS) {
			s_undo_stack.remove_at(0);
		}
		s_undo_stack.push_back(ScriptUndoSnapshot(
			r_lines, r_caret_line, s_caret_col, s_anchor_line, s_anchor_col, r_dirty));

		const ScriptUndoSnapshot snap = s_redo_stack[s_redo_stack.size() - 1];
		s_redo_stack.remove_at(s_redo_stack.size() - 1);

		r_lines = std::get<0>(snap);
		if (r_lines.is_empty()) {
			r_lines.push_back("");
		}
		r_caret_line = std::get<1>(snap);
		s_caret_col = std::get<2>(snap);
		s_anchor_line = std::get<3>(snap);
		s_anchor_col = std::get<4>(snap);
		r_dirty = std::get<5>(snap);
		_clamp_all_script_positions(r_lines, r_caret_line);
		s_preferred_col = s_caret_col;
		_script_ensure_caret_visible(r_lines, r_caret_line, r_scroll_line, max_vis);
		return true;
	}

	// Select All: Ctrl+A / Cmd+A
	if (ctrl && code == Key::A) {
		_script_break_coalesce();
		s_anchor_line = 0;
		s_anchor_col = 0;
		r_caret_line = (int)r_lines.size() - 1;
		s_caret_col = r_lines[r_caret_line].length();
		s_preferred_col = s_caret_col;
		return true;
	}

	// Copy: Ctrl+C / Cmd+C
	if (ctrl && code == Key::C) {
		_script_break_coalesce();
		if (_script_has_selection(r_caret_line)) {
			_script_set_clipboard(_script_get_selected_text(r_lines, r_caret_line));
		} else {
			_script_set_clipboard(r_lines[r_caret_line] + "\n");
		}
		return true;
	}

	// Cut: Ctrl+X / Cmd+X
	if (ctrl && code == Key::X) {
		_script_push_undo(
			r_lines, r_caret_line, s_caret_col, s_anchor_line, s_anchor_col, r_dirty);
		if (_script_has_selection(r_caret_line)) {
			_script_set_clipboard(_script_get_selected_text(r_lines, r_caret_line));
			_script_delete_selection(r_lines, r_caret_line);
		} else {
			_script_set_clipboard(r_lines[r_caret_line] + "\n");
			if (r_lines.size() > 1) {
				r_lines.remove_at(r_caret_line);
				if (r_caret_line >= r_lines.size()) {
					r_caret_line = (int)r_lines.size() - 1;
				}
			} else {
				r_lines.write[0] = "";
			}
			s_caret_col = MIN(s_caret_col, r_lines[r_caret_line].length());
			_script_collapse_selection_to_caret(r_caret_line);
			s_preferred_col = s_caret_col;
		}
		r_dirty = true;
		_script_break_coalesce();
		_script_ensure_caret_visible(r_lines, r_caret_line, r_scroll_line, max_vis);
		return true;
	}

	// Paste: Ctrl+V / Cmd+V
	if (ctrl && code == Key::V) {
		String clip = _script_get_clipboard();
		if (clip.is_empty()) {
			return true;
		}
		_script_push_undo(
			r_lines, r_caret_line, s_caret_col, s_anchor_line, s_anchor_col, r_dirty);
		_script_delete_selection(r_lines, r_caret_line);
		_script_insert_text(r_lines, r_caret_line, clip);
		r_dirty = true;
		_script_break_coalesce();
		_script_ensure_caret_visible(r_lines, r_caret_line, r_scroll_line, max_vis);
		return true;
	}

	// Horizontal & Line-Boundary Navigation: Left, Right, Home, End
	if (code == Key::LEFT || code == Key::RIGHT || code == Key::HOME || code == Key::END) {
		_script_break_coalesce();
		const bool had_sel = _script_has_selection(r_caret_line);
		int l0, c0, l1, c1;
		_script_ordered_selection(r_caret_line, l0, c0, l1, c1);

		if (code == Key::LEFT) {
			if (!shift && had_sel) {
				r_caret_line = l0;
				s_caret_col = c0;
			} else if (ctrl) {
				if (s_caret_col > 0) {
					s_caret_col = _script_prev_word_col(r_lines[r_caret_line], s_caret_col);
				} else if (r_caret_line > 0) {
					r_caret_line--;
					s_caret_col = r_lines[r_caret_line].length();
				}
			} else {
				if (s_caret_col > 0) {
					s_caret_col--;
				} else if (r_caret_line > 0) {
					r_caret_line--;
					s_caret_col = r_lines[r_caret_line].length();
				}
			}
		} else if (code == Key::RIGHT) {
			if (!shift && had_sel) {
				r_caret_line = l1;
				s_caret_col = c1;
			} else if (ctrl) {
				if (s_caret_col < r_lines[r_caret_line].length()) {
					s_caret_col = _script_next_word_col(r_lines[r_caret_line], s_caret_col);
				} else if (r_caret_line + 1 < r_lines.size()) {
					r_caret_line++;
					s_caret_col = 0;
				}
			} else {
				if (s_caret_col < r_lines[r_caret_line].length()) {
					s_caret_col++;
				} else if (r_caret_line + 1 < r_lines.size()) {
					r_caret_line++;
					s_caret_col = 0;
				}
			}
		} else if (code == Key::HOME) {
			if (ctrl) {
				r_caret_line = 0;
				s_caret_col = 0;
			} else {
				const String& ln = r_lines[r_caret_line];
				int first_non_ws = 0;
				while (first_non_ws < ln.length() &&
					   (ln[first_non_ws] == ' ' || ln[first_non_ws] == '\t')) {
					first_non_ws++;
				}
				s_caret_col = (s_caret_col == first_non_ws) ? 0 : first_non_ws;
			}
		} else if (code == Key::END) {
			if (ctrl) {
				r_caret_line = (int)r_lines.size() - 1;
			}
			s_caret_col = r_lines[r_caret_line].length();
		}

		if (!shift) {
			_script_collapse_selection_to_caret(r_caret_line);
		}
		s_preferred_col = s_caret_col;
		_script_ensure_caret_visible(r_lines, r_caret_line, r_scroll_line, max_vis);
		return true;
	}

	// Vertical Navigation: Up, Down, PageUp, PageDown
	if (code == Key::UP || code == Key::DOWN || code == Key::PAGEUP || code == Key::PAGEDOWN) {
		_script_break_coalesce();
		const int step = (code == Key::PAGEUP || code == Key::PAGEDOWN) ? MAX(1, max_vis - 2) : 1;
		const int dir = (code == Key::UP || code == Key::PAGEUP) ? -1 : 1;

		if (!shift && _script_has_selection(r_caret_line) && step == 1) {
			int l0, c0, l1, c1;
			_script_ordered_selection(r_caret_line, l0, c0, l1, c1);
			r_caret_line = (dir < 0) ? l0 : l1;
			s_preferred_col = (dir < 0) ? c0 : c1;
		}

		int next_line = r_caret_line + dir * step;
		if (next_line < 0) {
			r_caret_line = 0;
			if (step == 1 && r_caret_line == 0) {
				s_caret_col = 0;
				s_preferred_col = 0;
			} else {
				s_caret_col = MIN(s_preferred_col, r_lines[0].length());
			}
		} else if (next_line >= r_lines.size()) {
			r_caret_line = (int)r_lines.size() - 1;
			if (step == 1) {
				s_caret_col = r_lines[r_caret_line].length();
			} else {
				s_caret_col = MIN(s_preferred_col, r_lines[r_caret_line].length());
			}
		} else {
			r_caret_line = next_line;
			s_caret_col = MIN(s_preferred_col, r_lines[r_caret_line].length());
		}

		if (!shift) {
			_script_collapse_selection_to_caret(r_caret_line);
		}
		_script_ensure_caret_visible(r_lines, r_caret_line, r_scroll_line, max_vis);
		return true;
	}

	// Tab / Shift+Tab (single-cursor indent or multi-line block indent/unindent)
	if (code == Key::TAB) {
		int l0, c0, l1, c1;
		_script_ordered_selection(r_caret_line, l0, c0, l1, c1);
		const bool multi_line_sel = _script_has_selection(r_caret_line) && (l0 != l1);

		if (shift || multi_line_sel) {
			_script_push_undo(
				r_lines, r_caret_line, s_caret_col, s_anchor_line, s_anchor_col, r_dirty);
			int last_line = l1;
			if (multi_line_sel && c1 == 0 && last_line > l0) {
				last_line--;
			}
			for (int idx = l0; idx <= last_line; idx++) {
				String ln = r_lines[idx];
				if (shift) {
					int rem = 0;
					while (rem < 4 && rem < ln.length() && ln[rem] == ' ') {
						rem++;
					}
					if (rem > 0) {
						r_lines.write[idx] = ln.substr(rem);
						if (idx == s_anchor_line) {
							s_anchor_col = MAX(0, s_anchor_col - rem);
						}
						if (idx == r_caret_line) {
							s_caret_col = MAX(0, s_caret_col - rem);
						}
					}
				} else {
					r_lines.write[idx] = "    " + ln;
					if (idx == s_anchor_line) {
						s_anchor_col += 4;
					}
					if (idx == r_caret_line) {
						s_caret_col += 4;
					}
				}
			}
			s_preferred_col = s_caret_col;
			r_dirty = true;
			_script_break_coalesce();
			return true;
		}

		_script_push_undo(
			r_lines, r_caret_line, s_caret_col, s_anchor_line, s_anchor_col, r_dirty);
		_script_delete_selection(r_lines, r_caret_line);
		const int spaces = 4 - (s_caret_col % 4);
		String pad;
		for (int sp = 0; sp < spaces; sp++) {
			pad += " ";
		}
		_script_insert_text(r_lines, r_caret_line, pad);
		r_dirty = true;
		_script_break_coalesce();
		_script_ensure_caret_visible(r_lines, r_caret_line, r_scroll_line, max_vis);
		return true;
	}

	// Enter / Return with automatic C/C++ block indentation
	if (code == Key::ENTER || code == Key::KP_ENTER) {
		_script_push_undo(
			r_lines, r_caret_line, s_caret_col, s_anchor_line, s_anchor_col, r_dirty);
		_script_delete_selection(r_lines, r_caret_line);

		const String cur = r_lines[r_caret_line];
		const String before = cur.substr(0, s_caret_col);
		const String after = cur.substr(s_caret_col);

		int lead = 0;
		while (lead < before.length() && before[lead] == ' ') {
			lead++;
		}
		String indent = before.substr(0, lead);
		String trimmed_before = before.strip_edges(false, true);
		if (trimmed_before.ends_with("{") || trimmed_before.ends_with(":") ||
			trimmed_before.ends_with(" then") || trimmed_before == "then" ||
			trimmed_before.ends_with(" do") || trimmed_before == "do" ||
			trimmed_before == "else" || trimmed_before == "repeat" ||
			(trimmed_before.contains("function") && trimmed_before.ends_with(")"))) {
			indent += "    ";
		}

		r_lines.write[r_caret_line] = before;
		r_lines.insert(r_caret_line + 1, indent + after.strip_edges(true, false));
		r_caret_line++;
		s_caret_col = indent.length();
		_script_collapse_selection_to_caret(r_caret_line);
		s_preferred_col = s_caret_col;
		r_dirty = true;
		_script_break_coalesce();
		_script_ensure_caret_visible(r_lines, r_caret_line, r_scroll_line, max_vis);
		return true;
	}

	// Backspace
	if (code == Key::BACKSPACE) {
		if (_script_has_selection(r_caret_line)) {
			_script_push_undo(
				r_lines, r_caret_line, s_caret_col, s_anchor_line, s_anchor_col, r_dirty);
			_script_delete_selection(r_lines, r_caret_line);
			r_dirty = true;
			_script_break_coalesce();
			_script_ensure_caret_visible(r_lines, r_caret_line, r_scroll_line, max_vis);
			return true;
		}
		if (s_caret_col == 0 && r_caret_line == 0) {
			return true;
		}
		if (s_caret_col > 0) {
			_script_push_undo(r_lines, r_caret_line, s_caret_col, s_anchor_line, s_anchor_col,
				r_dirty, ctrl ? SCRIPT_COALESCE_NONE : SCRIPT_COALESCE_BACKSPACE);
			const String cur = r_lines[r_caret_line];
			int del_from = s_caret_col - 1;
			if (ctrl) {
				del_from = _script_prev_word_col(cur, s_caret_col);
			} else {
				bool all_lead_spaces = true;
				for (int k = 0; k < s_caret_col; k++) {
					if (cur[k] != ' ') {
						all_lead_spaces = false;
						break;
					}
				}
				if (all_lead_spaces && s_caret_col >= 4 && (s_caret_col % 4) == 0) {
					del_from = s_caret_col - 4;
				}
			}
			r_lines.write[r_caret_line] = cur.substr(0, del_from) + cur.substr(s_caret_col);
			s_caret_col = del_from;
		} else {
			_script_push_undo(
				r_lines, r_caret_line, s_caret_col, s_anchor_line, s_anchor_col, r_dirty);
			const int prev_len = r_lines[r_caret_line - 1].length();
			r_lines.write[r_caret_line - 1] = r_lines[r_caret_line - 1] + r_lines[r_caret_line];
			r_lines.remove_at(r_caret_line);
			r_caret_line--;
			s_caret_col = prev_len;
			_script_break_coalesce();
		}
		_script_collapse_selection_to_caret(r_caret_line);
		s_preferred_col = s_caret_col;
		r_dirty = true;
		_script_ensure_caret_visible(r_lines, r_caret_line, r_scroll_line, max_vis);
		return true;
	}

	// Forward Delete
	if (code == Key::KEY_DELETE) {
		if (_script_has_selection(r_caret_line)) {
			_script_push_undo(
				r_lines, r_caret_line, s_caret_col, s_anchor_line, s_anchor_col, r_dirty);
			_script_delete_selection(r_lines, r_caret_line);
			r_dirty = true;
			_script_break_coalesce();
			_script_ensure_caret_visible(r_lines, r_caret_line, r_scroll_line, max_vis);
			return true;
		}
		const String cur = r_lines[r_caret_line];
		if (s_caret_col < cur.length()) {
			_script_push_undo(r_lines, r_caret_line, s_caret_col, s_anchor_line, s_anchor_col,
				r_dirty, ctrl ? SCRIPT_COALESCE_NONE : SCRIPT_COALESCE_DELETE);
			const int del_to = ctrl ? _script_next_word_col(cur, s_caret_col) : (s_caret_col + 1);
			r_lines.write[r_caret_line] = cur.substr(0, s_caret_col) + cur.substr(del_to);
		} else if (r_caret_line + 1 < r_lines.size()) {
			_script_push_undo(
				r_lines, r_caret_line, s_caret_col, s_anchor_line, s_anchor_col, r_dirty);
			r_lines.write[r_caret_line] = cur + r_lines[r_caret_line + 1];
			r_lines.remove_at(r_caret_line + 1);
			_script_break_coalesce();
		} else {
			return true;
		}
		_script_collapse_selection_to_caret(r_caret_line);
		s_preferred_col = s_caret_col;
		r_dirty = true;
		return true;
	}

	// Printable Unicode character typing
	char32_t ch = p_event.key.unicode;
	if (ch >= 32 && ch != 127 && !ctrl) {
		const bool had_sel = _script_has_selection(r_caret_line);
		const int coalesce_mode =
			(had_sel || ch == ' ') ? SCRIPT_COALESCE_NONE : SCRIPT_COALESCE_INSERT;
		_script_push_undo(r_lines, r_caret_line, s_caret_col, s_anchor_line, s_anchor_col, r_dirty,
			coalesce_mode);
		if (had_sel) {
			_script_delete_selection(r_lines, r_caret_line);
		}
		_script_insert_text(r_lines, r_caret_line, String::chr(ch));
		if (ch == ' ') {
			_script_break_coalesce();
		}
		r_dirty = true;
		_script_ensure_caret_visible(r_lines, r_caret_line, r_scroll_line, max_vis);
		return true;
	}

	return false;
}

void _tokenize_lua_line(const String& p_line, int& r_ml_state, String& r_eq_delim,
	LocalVector<std::pair<std::pair<int, int>, Color>>* r_spans, const Color& p_col_default)
{
	const int len = p_line.length();
	if (len == 0) {
		return;
	}

	const Color col_comment(0.45f, 0.63f, 0.49f, 1.0f);
	const Color col_string(0.91f, 0.67f, 0.45f, 1.0f);
	const Color col_number(0.73f, 0.87f, 0.65f, 1.0f);
	const Color col_keyword(0.38f, 0.69f, 0.96f, 1.0f);
	const Color col_control(0.84f, 0.56f, 0.92f, 1.0f);
	const Color col_module(0.35f, 0.84f, 0.75f, 1.0f);
	const Color col_func(0.93f, 0.86f, 0.57f, 1.0f);
	const Color col_const(0.95f, 0.60f, 0.48f, 1.0f);
	const Color col_punct(0.67f, 0.73f, 0.81f, 1.0f);

	int i = 0;
	if (r_ml_state == LUA_ML_LONG_COMMENT || r_ml_state == LUA_ML_LONG_STRING) {
		const Color ml_col = (r_ml_state == LUA_ML_LONG_COMMENT) ? col_comment : col_string;
		int close_end = _find_lua_long_bracket_close(p_line, 0, r_eq_delim);
		if (close_end < 0) {
			if (r_spans) {
				_push_cpp_span(*r_spans, p_line, 0, len, ml_col);
			}
			return;
		}
		if (r_spans) {
			_push_cpp_span(*r_spans, p_line, 0, close_end, ml_col);
		}
		r_ml_state = LUA_ML_NORMAL;
		r_eq_delim = String();
		i = close_end;
	}

	while (i < len) {
		char32_t ch = p_line[i];
		if (ch == ' ' || ch == '\t') {
			i++;
			continue;
		}

		if (ch == '-' && i + 1 < len && p_line[i + 1] == '-') {
			int after_open = 0;
			String eqs;
			if (_try_parse_lua_long_bracket(p_line, i + 2, after_open, eqs)) {
				int close_end = _find_lua_long_bracket_close(p_line, after_open, eqs);
				if (close_end < 0) {
					if (r_spans) {
						_push_cpp_span(*r_spans, p_line, i, len, col_comment);
					}
					r_ml_state = LUA_ML_LONG_COMMENT;
					r_eq_delim = eqs;
					return;
				}
				if (r_spans) {
					_push_cpp_span(*r_spans, p_line, i, close_end, col_comment);
				}
				i = close_end;
				continue;
			}
			if (r_spans) {
				_push_cpp_span(*r_spans, p_line, i, len, col_comment);
			}
			return;
		}

		if (ch == '[') {
			int after_open = 0;
			String eqs;
			if (_try_parse_lua_long_bracket(p_line, i, after_open, eqs)) {
				int close_end = _find_lua_long_bracket_close(p_line, after_open, eqs);
				if (close_end < 0) {
					if (r_spans) {
						_push_cpp_span(*r_spans, p_line, i, len, col_string);
					}
					r_ml_state = LUA_ML_LONG_STRING;
					r_eq_delim = eqs;
					return;
				}
				if (r_spans) {
					_push_cpp_span(*r_spans, p_line, i, close_end, col_string);
				}
				i = close_end;
				continue;
			}
		}

		if (ch == '"' || ch == '\'') {
			int start = i++;
			while (i < len) {
				if (p_line[i] == '\\') {
					i = MIN(len, i + 2);
					continue;
				}
				if (p_line[i] == ch) {
					i++;
					break;
				}
				i++;
			}
			if (r_spans) {
				_push_cpp_span(*r_spans, p_line, start, i, col_string);
			}
			continue;
		}

		if (_cpp_is_digit(ch) || (ch == '.' && i + 1 < len && _cpp_is_digit(p_line[i + 1]))) {
			int start = i;
			if (ch == '0' && i + 1 < len && (p_line[i + 1] == 'x' || p_line[i + 1] == 'X')) {
				i += 2;
				while (i < len && (_cpp_is_hex_digit(p_line[i]) || p_line[i] == '.')) {
					i++;
				}
			} else {
				i++;
				while (i < len && (_cpp_is_digit(p_line[i]) || p_line[i] == '.')) {
					i++;
				}
				if (i < len && (p_line[i] == 'e' || p_line[i] == 'E')) {
					i++;
					if (i < len && (p_line[i] == '+' || p_line[i] == '-')) {
						i++;
					}
					while (i < len && _cpp_is_digit(p_line[i])) {
						i++;
					}
				}
			}
			if (r_spans) {
				_push_cpp_span(*r_spans, p_line, start, i, col_number);
			}
			continue;
		}

		if (_cpp_is_ident_start(ch)) {
			int start = i++;
			while (i < len && _cpp_is_ident_char(p_line[i])) {
				i++;
			}
			if (r_spans) {
				String word = p_line.substr(start, i - start);
				int look = i;
				while (look < len && (p_line[look] == ' ' || p_line[look] == '\t')) {
					look++;
				}
				const bool next_is_call = (look < len && (p_line[look] == '(' || p_line[look] == '"' || p_line[look] == '\'' || p_line[look] == '{'));
				Color c = p_col_default;
				if (_is_lua_control_keyword(word)) {
					c = col_control;
				} else if (_is_lua_lang_keyword(word)) {
					c = col_keyword;
				} else if (_is_lua_constant_keyword(word)) {
					c = col_const;
				} else if (_is_lua_builtin_module(word)) {
					c = col_module;
				} else if (next_is_call) {
					c = col_func;
				}
				_push_cpp_span(*r_spans, p_line, start, i, c);
			}
			continue;
		}

		int start = i++;
		if (r_spans) {
			_push_cpp_span(*r_spans, p_line, start, i, col_punct);
		}
	}
}

void editor_draw_script_view_lines(RID p_ci, const Ref<Font>& p_font, const Rect2& p_vp,
	float p_gutter_w, float p_line_h, const String& p_open_file_name,
	const Vector<String>& p_lines, int p_scroll_line, int p_max_vis, int p_caret_line,
	bool p_focused, const Color& p_col_text, const Color& p_col_subtext)
{
	const int total_lines = p_lines.size();
	const int start_line = CLAMP(p_scroll_line, 0, MAX(0, total_lines));
	const bool use_cpp_syntax = _is_cpp_syntax_filename(p_open_file_name);
	const bool use_lua_syntax = !use_cpp_syntax && _is_lua_syntax_filename(p_open_file_name);
	const int font_size = DisplayScale::script_font_size();
	const int line_num_font_size = DisplayScale::script_line_num_font_size();

	int clamped_caret_line = p_caret_line;
	_clamp_all_script_positions(p_lines, clamped_caret_line);

	const float max_w = MAX(0.0f, (p_vp.size.x - p_gutter_w - 6.0f) - 16.0f);
	if (p_focused && p_font.is_valid() && total_lines > 0 && max_w > 24.0f) {
		const float caret_px =
			_script_prefix_width(p_font, p_lines[clamped_caret_line], s_caret_col, font_size);
		if (caret_px - s_scroll_x > max_w - 10.0f) {
			s_scroll_x = caret_px - (max_w - 10.0f);
		} else if (caret_px - s_scroll_x < 0.0f) {
			s_scroll_x = MAX(0.0f, caret_px - 24.0f);
		}
	}

	const bool has_sel = _script_has_selection(clamped_caret_line);
	int sel_l0 = 0, sel_c0 = 0, sel_l1 = 0, sel_c1 = 0;
	if (has_sel) {
		_script_ordered_selection(clamped_caret_line, sel_l0, sel_c0, sel_l1, sel_c1);
	}

	int ml_state = CPP_ML_NORMAL;
	String raw_delim;
	if (use_cpp_syntax) {
		for (int idx = 0; idx < start_line; idx++) {
			_tokenize_cpp_line(p_lines[idx], ml_state, raw_delim, nullptr, p_col_text);
		}
	} else if (use_lua_syntax) {
		for (int idx = 0; idx < start_line; idx++) {
			_tokenize_lua_line(p_lines[idx], ml_state, raw_delim, nullptr, p_col_text);
		}
	}

	LocalVector<std::pair<std::pair<int, int>, Color>> spans;
	float ly = p_vp.position.y + 36.0f;

	for (int idx = start_line; idx < total_lines && (idx - start_line) < p_max_vis; idx++) {
		const bool is_caret = (p_focused && idx == clamped_caret_line);
		Rect2 lrect(p_vp.position.x + p_gutter_w + 2.0f, ly, p_vp.size.x - p_gutter_w - 6.0f, p_line_h);
		if (is_caret && !has_sel) {
			Renderer::canvas_item_add_rect(p_ci, lrect, Color(0.13f, 0.18f, 0.25f, 1.0f));
		}

		if (p_font.is_valid()) {
			const float ascent = p_font->get_ascent(font_size);
			const float descent = p_font->get_descent(font_size);
			const float by = (ascent > 0.0f)
				? Math::round(lrect.position.y + (lrect.size.y + ascent - descent) * 0.5f)
				: Math::round(lrect.position.y + lrect.size.y * 0.65f);

			const Color line_num_col = is_caret ? Color(0.76f, 0.85f, 0.96f, 1.0f) : p_col_subtext;
			p_font->draw_string(p_ci, Point2(p_vp.position.x + 6.0f, by), itos(idx + 1),
				HORIZONTAL_ALIGNMENT_RIGHT, p_gutter_w - 12.0f, line_num_font_size, line_num_col);

			const float base_x = lrect.position.x + 8.0f;
			const String& line = p_lines[idx];

			if (max_w > 0.0f) {
				// Draw text selection highlight behind text spans
				if (has_sel && idx >= sel_l0 && idx <= sel_l1) {
					const int c0 = (idx == sel_l0) ? CLAMP(sel_c0, 0, line.length()) : 0;
					const int c1 = (idx == sel_l1) ? CLAMP(sel_c1, 0, line.length()) : line.length();
					float x0 = _script_prefix_width(p_font, line, c0, font_size) - s_scroll_x;
					float x1 = _script_prefix_width(p_font, line, c1, font_size) - s_scroll_x +
							   ((idx < sel_l1) ? 7.0f : 0.0f);
					x0 = CLAMP(x0, 0.0f, max_w);
					x1 = CLAMP(x1, 0.0f, max_w);
					if (x1 > x0) {
						const Color sel_col = p_focused
							? Color(0.22f, 0.56f, 0.92f, 0.36f)
							: Color(0.22f, 0.46f, 0.72f, 0.22f);
						Renderer::canvas_item_add_rect(p_ci,
							Rect2(base_x + x0, lrect.position.y + 1.0f, x1 - x0, p_line_h - 2.0f),
							sel_col);
					}
				}

				int vis_col = 0;
				if (s_scroll_x > 0.5f && !line.is_empty()) {
					int lo = 0;
					int hi = line.length();
					while (lo < hi) {
						int mid = lo + ((hi - lo) >> 1);
						if (_script_prefix_width(p_font, line, mid, font_size) < s_scroll_x) {
							lo = mid + 1;
						} else {
							hi = mid;
						}
					}
					vis_col = lo;
				}

				if (use_cpp_syntax || use_lua_syntax) {
					spans.clear();
					if (use_cpp_syntax) {
						_tokenize_cpp_line(line, ml_state, raw_delim, &spans, p_col_text);
					} else {
						_tokenize_lua_line(line, ml_state, raw_delim, &spans, p_col_text);
					}
					for (uint32_t s = 0; s < spans.size(); s++) {
						const int sp_end = spans[s].first.second;
						if (sp_end <= vis_col) {
							continue;
						}
						const int draw_start = MAX(spans[s].first.first, vis_col);
						const float x_off =
							_script_prefix_width(p_font, line, draw_start, font_size) - s_scroll_x;
						if (x_off >= max_w) {
							break;
						}
						String seg = line.substr(draw_start, sp_end - draw_start);
						p_font->draw_string(p_ci, Point2(base_x + x_off, by), seg,
							HORIZONTAL_ALIGNMENT_LEFT, max_w - x_off, font_size, spans[s].second);
					}
				} else if (vis_col < line.length()) {
					String trimmed = line.strip_edges();
					Color line_col = (trimmed.begins_with("#") || trimmed.begins_with(";"))
						? Color(0.46f, 0.64f, 0.50f, 1.0f)
						: p_col_text;
					const float x_off =
						_script_prefix_width(p_font, line, vis_col, font_size) - s_scroll_x;
					if (x_off < max_w) {
						p_font->draw_string(p_ci, Point2(base_x + x_off, by), line.substr(vis_col),
							HORIZONTAL_ALIGNMENT_LEFT, max_w - x_off, font_size, line_col);
					}
				}

				if (is_caret) {
					const float caret_off =
						_script_prefix_width(p_font, line, s_caret_col, font_size) - s_scroll_x;
					if (caret_off >= -1.0f && caret_off <= max_w + 2.0f) {
						const float bar_h = MIN(p_line_h - 4.0f,
							Math::round(16.0f * DisplayScale::get_script_scale()));
						const float bar_y = Math::round(lrect.position.y + (lrect.size.y - bar_h) * 0.5f);
						Renderer::canvas_item_add_rect(p_ci,
							Rect2(base_x + MAX(0.0f, caret_off), bar_y, 2.0f, bar_h),
							Color(0.38f, 0.80f, 1.0f, 0.95f));
					}
				}
			}
		}

		ly += p_line_h;
	}
}

bool editor_create_lua_prototype_script(const String& p_project_path,
	const String& p_project_name, bool p_use_3d, String& r_created_path, bool& r_is_entry_script)
{
	if (p_project_path.is_empty()) {
		return false;
	}
	const bool has_entry = FileAccess::exists(p_project_path.path_join("game.lua")) ||
						   FileAccess::exists(p_project_path.path_join("main.lua"));
	if (!has_entry) {
		r_created_path = p_project_path.path_join("game.lua");
		r_is_entry_script = true;
		Ref<FileAccess> fa = FileAccess::open(r_created_path, FileAccess::WRITE);
		if (fa.is_null()) {
			return false;
		}
		fa->store_line("-- " + p_project_name + " - Voltaire Rapid-Prototyping Lua Script");
		fa->store_line("-- Edit this file and press Ctrl+S (or F6 during Play) to hot-reload instantly!");
		fa->store_line("-- Note: Lua runs dynamically in Editor/Debug builds for zero-compile prototyping.");
		fa->store_line("");
		if (p_use_3d) {
			fa->store_line("local state = { cube = nil, orbs = {}, vy = 0.0, score = 0 }");
			fa->store_line("");
			fa->store_line("function init(root)");
			fa->store_line("    -- Works standalone OR layered directly on top of an existing C++ scene!");
			fa->store_line("    if root:get_child_count() == 0 then");
			fa->store_line("        voltaire.setup_environment(0.06, 0.09, 0.15, 0.58, 0.68, 0.84, 0.7)");
			fa->store_line("        voltaire.spawn_light3d(\"directional\", \"ProtoSun\", 9.0, 15.0, 11.0, 1.35)");
			fa->store_line("        voltaire.spawn_box3d(\"ProtoFloor\", 0.0, -0.25, 0.0, 18.0, 0.5, 18.0, 0.16, 0.22, 0.30, \"static\")");
			fa->store_line("        voltaire.spawn_camera3d(\"ProtoCam\", 0.0, 6.5, 11.0, 0.0, 0.8, 0.0, 64.0)");
			fa->store_line("    end");
			fa->store_line("");
			fa->store_line("    state.cube = voltaire.spawn_box3d(\"LuaProtoPlayer\", 0.0, 0.65, 2.5, 1.1, 1.1, 1.1, 0.18, 0.85, 0.98)");
			fa->store_line("    state.cube:set_material(0.18, 0.85, 0.98, 0.25, 0.20, 0.05, 0.35, 0.50, 1.2)");
			fa->store_line("    state.orbs = {}");
			fa->store_line("    for i = 1, 5 do");
			fa->store_line("        local ang = (i - 1) * (math.pi * 2.0 / 5.0)");
			fa->store_line("        local orb = voltaire.spawn_sphere3d(\"ProtoOrb_\" .. i, math.cos(ang) * 4.2, 0.8, math.sin(ang) * 4.2, 0.38, 0.98, 0.78, 0.22)");
			fa->store_line("        orb:set_material(0.98, 0.78, 0.22, 0.20, 0.35, 0.65, 0.42, 0.06, 1.5)");
			fa->store_line("        state.orbs[i] = { node = orb, bx = math.cos(ang) * 4.2, bz = math.sin(ang) * 4.2, phase = i * 0.9 }");
			fa->store_line("    end");
			fa->store_line("    print(\"Lua 3D prototype ready! Press F5 to play or F6 to hot-reload.\")");
			fa->store_line("end");
			fa->store_line("");
			fa->store_line("function process(dt)");
			fa->store_line("    if not state.cube or not state.cube:is_valid() then return end");
			fa->store_line("    local speed = 6.5");
			fa->store_line("    local dx, dz = 0.0, 0.0");
			fa->store_line("    if voltaire.key_down(\"A\") or voltaire.key_down(\"LEFT\")  then dx = dx - 1.0 end");
			fa->store_line("    if voltaire.key_down(\"D\") or voltaire.key_down(\"RIGHT\") then dx = dx + 1.0 end");
			fa->store_line("    if voltaire.key_down(\"W\") or voltaire.key_down(\"UP\")    then dz = dz - 1.0 end");
			fa->store_line("    if voltaire.key_down(\"S\") or voltaire.key_down(\"DOWN\")  then dz = dz + 1.0 end");
			fa->store_line("");
			fa->store_line("    local x, y, z = state.cube:get_position()");
			fa->store_line("    if voltaire.key_just_pressed(\"SPACE\") and y <= 0.68 then");
			fa->store_line("        state.vy = 7.8");
			fa->store_line("    end");
			fa->store_line("    state.vy = state.vy - 20.0 * dt");
			fa->store_line("    y = y + state.vy * dt");
			fa->store_line("    if y < 0.65 then y = 0.65; state.vy = 0.0 end");
			fa->store_line("    x = x + dx * speed * dt");
			fa->store_line("    z = z + dz * speed * dt");
			fa->store_line("    state.cube:set_position(x, y, z)");
			fa->store_line("    state.cube:rotate_y(1.4 * dt)");
			fa->store_line("");
			fa->store_line("    local t = voltaire.time()");
			fa->store_line("    for _, item in ipairs(state.orbs) do");
			fa->store_line("        if item.node and item.node:is_valid() and item.node:is_visible() then");
			fa->store_line("            local oy = 0.85 + math.sin(t * 3.2 + item.phase) * 0.22");
			fa->store_line("            item.node:set_position(item.bx, oy, item.bz)");
			fa->store_line("            local dist2 = (x - item.bx) * (x - item.bx) + (z - item.bz) * (z - item.bz)");
			fa->store_line("            if dist2 < 1.15 then");
			fa->store_line("                item.node:set_visible(false)");
			fa->store_line("                state.score = state.score + 1");
			fa->store_line("                print(\"Collected prototype orb! Score:\", state.score)");
			fa->store_line("            end");
			fa->store_line("        end");
			fa->store_line("    end");
			fa->store_line("end");
			fa->store_line("");
			fa->store_line("function draw(hud)");
			fa->store_line("    hud:draw_rect(18, 16, 470, 56, 0.05, 0.08, 0.14, 0.84)");
			fa->store_line("    hud:draw_text(30, 38, string.format(\"LUA PROTOTYPE  |  Orbs: %d / %d\", state.score, #state.orbs), 16, 0.30, 0.90, 1.0)");
			fa->store_line("    hud:draw_text(30, 59, \"WASD/Arrows: Move  |  Space: Hop  |  F6: Live Hot-Reload Lua\", 13, 0.76, 0.86, 0.96)");
			fa->store_line("end");
		} else {
			fa->store_line("local state = { player = nil, speed = 280.0 }");
			fa->store_line("");
			fa->store_line("function init(root)");
			fa->store_line("    state.player = voltaire.spawn_node2d(\"LuaPlayer2D\", 320, 240, 56, 56, 0.18, 0.84, 0.98, 1.0)");
			fa->store_line("    print(\"Lua 2D prototype ready! Press F5 to play or F6 to hot-reload.\")");
			fa->store_line("end");
			fa->store_line("");
			fa->store_line("function process(dt)");
			fa->store_line("    if not state.player or not state.player:is_valid() then return end");
			fa->store_line("    local dx, dy = 0.0, 0.0");
			fa->store_line("    if voltaire.key_down(\"A\") or voltaire.key_down(\"LEFT\")  then dx = dx - 1.0 end");
			fa->store_line("    if voltaire.key_down(\"D\") or voltaire.key_down(\"RIGHT\") then dx = dx + 1.0 end");
			fa->store_line("    if voltaire.key_down(\"W\") or voltaire.key_down(\"UP\")    then dy = dy - 1.0 end");
			fa->store_line("    if voltaire.key_down(\"S\") or voltaire.key_down(\"DOWN\")  then dy = dy + 1.0 end");
			fa->store_line("    state.player:translate(dx * state.speed * dt, dy * state.speed * dt)");
			fa->store_line("end");
			fa->store_line("");
			fa->store_line("function draw(hud)");
			fa->store_line("    hud:draw_rect(18, 16, 460, 52, 0.05, 0.08, 0.14, 0.84)");
			fa->store_line("    hud:draw_text(30, 38, \"LUA 2D PROTOTYPE  --  WASD / Arrows to Move\", 15, 0.30, 0.90, 1.0)");
			fa->store_line("    hud:draw_text(30, 57, \"Edit res://game.lua & press Ctrl+S or F6 to hot-reload!\", 13, 0.76, 0.86, 0.96)");
			fa->store_line("end");
		}
		fa->close();
		return true;
	}

	int idx = 1;
	String candidate = p_project_path.path_join("node_script.lua");
	while (FileAccess::exists(candidate)) {
		candidate = p_project_path.path_join(vformat("script_%d.lua", idx++));
	}
	r_created_path = candidate;
	r_is_entry_script = false;

	Ref<FileAccess> fa = FileAccess::open(r_created_path, FileAccess::WRITE);
	if (fa.is_null()) {
		return false;
	}
	fa->store_line("-- Per-Node Voltaire Lua Script (" + r_created_path.get_file() + ")");
	fa->store_line("-- Attach via `node:attach_script(\"res://" + r_created_path.get_file() + "\")` or .vscn scene.");
	fa->store_line("");
	fa->store_line("function ready(self)");
	fa->store_line("    self.speed = 180.0");
	fa->store_line("    print(\"Node ready:\", self:get_name())");
	fa->store_line("end");
	fa->store_line("");
	fa->store_line("function process(self, dt)");
	fa->store_line("    self:rotate(1.2 * dt)");
	fa->store_line("end");
	fa->close();
	return true;
}

bool editor_find_node_in_project_sources(const String& p_project_path,
	const String& p_open_file_path, const String& p_node_nm, const String& p_type_nm,
	String& r_best_file, int& r_best_line)
{
	r_best_file = String();
	r_best_line = -1;

	Vector<String> src_files;
	if (!p_open_file_path.is_empty()) {
		String low_open = p_open_file_path.to_lower();
		if (low_open.ends_with(".lua") || low_open.ends_with(".cpp") ||
			low_open.ends_with(".h") || low_open.ends_with(".hpp")) {
			src_files.push_back(p_open_file_path);
		}
	}
	const String dirs[3] = {
		p_project_path,
		p_project_path.path_join("scripts"),
		p_project_path.path_join("src")
	};
	for (int d = 0; d < 3; d++) {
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
				if (low.ends_with(".lua") || low.ends_with(".c") || low.ends_with(".cpp") ||
					low.ends_with(".h") || low.ends_with(".hpp") || low.ends_with(".odin") ||
					low.ends_with(".zig") || low.ends_with(".rs") || low.ends_with(".nim") ||
					low.ends_with(".c3")) {
					String fp = dirs[d].path_join(it);
					if (!src_files.has(fp)) {
						src_files.push_back(fp);
					}
				}
			}
			it = da->get_next();
		}
		da->list_dir_end();
	}

	String quoted = "\"" + p_node_nm + "\"";
	String base_prefix = p_node_nm;
	int us_pos = p_node_nm.rfind("_");
	if (us_pos > 0) {
		base_prefix = p_node_nm.substr(0, us_pos);
	}

	int best_score = 0;
	for (int f = 0; f < src_files.size(); f++) {
		Error err = OK;
		String txt = FileAccess::get_file_as_string(src_files[f], &err);
		if (err != OK || txt.is_empty()) {
			continue;
		}
		Vector<String> lines = txt.split("\n", true);
		for (int l = 0; l < lines.size(); l++) {
			const String& ln = lines[l];
			int score = 0;
			if (ln.contains(quoted)) {
				score = (ln.contains("set_name") || ln.contains("spawn_")) ? 100 : 90;
			} else if (base_prefix.length() >= 4 && ln.contains("\"" + base_prefix)) {
				score = 70;
			} else if (p_node_nm.length() >= 3 && ln.contains(p_node_nm)) {
				score = 50;
			} else if (p_type_nm.length() >= 4 && ln.contains(p_type_nm)) {
				score = 20;
			}
			if (score > best_score) {
				best_score = score;
				r_best_file = src_files[f];
				r_best_line = l;
				if (score == 100) {
					return true;
				}
			}
		}
	}
	return !r_best_file.is_empty() && r_best_line >= 0;
}

} // namespace EditorUI

/* -------------------------------------------------------------------------- */
/*             Per-Device Display & Engine Layer Scaling Controls             */
/* -------------------------------------------------------------------------- */

namespace DisplayScale
{

static bool s_loaded = false;
static bool s_modal_open = false;
static float s_scales[LAYER_COUNT] = { 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f };
static float s_last_oversampling = 0.0f;

static constexpr float k_min_scales[LAYER_COUNT] = { 0.75f, 0.75f, 0.75f, 0.75f, 0.50f, 0.50f };
static constexpr float k_max_scales[LAYER_COUNT] = { 2.50f, 2.00f, 1.75f, 2.00f, 2.50f, 2.00f };
static constexpr const char* k_cfg_keys[LAYER_COUNT] = {
	"ui_global", "buttons", "docks", "script", "game_2d", "game_3d"
};
static constexpr const char* k_layer_titles[LAYER_COUNT] = {
	"Global UI Scale  (Menus & Workspace)",
	"Buttons & Toolbars Layer",
	"Docks, Inspector & Console Layer",
	"Script / Code Editor Layer",
	"Game 2D / HUD Layer",
	"Game 3D Render Resolution"
};

static constexpr int k_preset_count = 5;
static constexpr float k_presets[k_preset_count] = { 1.00f, 1.25f, 1.50f, 1.75f, 2.00f };

// Modal hit-testing state
static Rect2 s_modal_rect;
static Rect2 s_preset_rects[k_preset_count];
static Rect2 s_dec_rects[LAYER_COUNT];
static Rect2 s_val_rects[LAYER_COUNT];
static Rect2 s_inc_rects[LAYER_COUNT];
static Rect2 s_fit_win_rect;
static Rect2 s_reset_all_rect;
static Rect2 s_done_rect;
static int s_hover_id = -1;
static int s_pressed_id = -1;

static float _quantize_scale(int p_layer, float p_val)
{
	if (p_layer < 0 || p_layer >= LAYER_COUNT) {
		return 1.0f;
	}
	float q = Math::round(p_val * 20.0f) / 20.0f; // 5% increments (supports 100%, 110%, 125%, 150%, 175%, etc.)
	return CLAMP(q, k_min_scales[p_layer], k_max_scales[p_layer]);
}

static float _parse_scale_str(const String& p_raw)
{
	String s = p_raw.strip_edges().trim_suffix("%").strip_edges();
	if (s.is_empty()) {
		return -1.0f;
	}
	float v = s.to_float();
	if (v >= 25.0f) {
		v *= 0.01f;
	}
	return (v >= 0.25f && v <= 4.0f) ? v : -1.0f;
}

static String _resolve_scale_cfg_path()
{
	String dir = EditorPaths::are_paths_valid() ? EditorPaths::get_data_dir() : String();
	if (dir.is_empty()) {
		dir = OS::get_data_path();
	}
	if (dir.is_empty()) {
		String home = OS::get_environment("HOME");
		if (home.is_empty()) {
			home = OS::get_environment("USERPROFILE");
		}
		if (!home.is_empty()) {
			dir = home.simplify_path().path_join(".local/share/voltaire");
		}
	}
	return dir.is_empty() ? String() : dir.path_join("display_scale.cfg");
}

static void _fit_main_window_to_scale(bool p_force)
{
	if (!DisplayServer::is_initialized()) {
		return;
	}
	const DisplayServerEnums::WindowMode wm =
		DisplayServer::window_get_mode(DisplayServerEnums::MAIN_WINDOW_ID);
	if (wm == DisplayServerEnums::WINDOW_MODE_FULLSCREEN ||
		wm == DisplayServerEnums::WINDOW_MODE_EXCLUSIVE_FULLSCREEN ||
		wm == DisplayServerEnums::WINDOW_MODE_MAXIMIZED) {
		return;
	}
	const float us = s_scales[LAYER_UI_GLOBAL];
	Size2i cur = DisplayServer::window_get_size(DisplayServerEnums::MAIN_WINDOW_ID);
	Size2i desired(
		(int)Math::round(1240.0f * us),
		(int)Math::round(700.0f * us));

	int scr = DisplayServer::window_get_current_screen(DisplayServerEnums::MAIN_WINDOW_ID);
	Rect2i usable = DisplayServer::screen_get_usable_rect(scr);
	if (usable.size.x > 320 && usable.size.y > 240) {
		desired.x = MIN(desired.x, (int)Math::round((float)usable.size.x * 0.92f));
		desired.y = MIN(desired.y, (int)Math::round((float)usable.size.y * 0.90f));
	}

	if (!p_force && cur.x >= (int)Math::round(980.0f * us) && cur.y >= (int)Math::round(560.0f * us)) {
		return;
	}
	Size2i target = p_force ? desired : Size2i(MAX(cur.x, desired.x), MAX(cur.y, desired.y));
	if (usable.size.x > 320 && usable.size.y > 240) {
		target.x = MIN(target.x, usable.size.x);
		target.y = MIN(target.y, usable.size.y);
	}
	if (target != cur && target.x > 0 && target.y > 0) {
		DisplayServer::window_set_size(target, DisplayServerEnums::MAIN_WINDOW_ID);
		if (p_force && usable.size.x >= target.x && usable.size.y >= target.y) {
			DisplayServer::window_set_position(
				usable.position + (usable.size - target) / 2,
				DisplayServerEnums::MAIN_WINDOW_ID);
		}
	}
}

void ensure_loaded()
{
	if (s_loaded) {
		return;
	}
	s_loaded = true;

	String cfg_path = _resolve_scale_cfg_path();
	if (!cfg_path.is_empty() && FileAccess::exists(cfg_path)) {
		Ref<FileAccess> fa = FileAccess::open(cfg_path, FileAccess::READ);
		if (fa.is_valid()) {
			while (!fa->eof_reached()) {
				String line = fa->get_line().strip_edges();
				if (line.is_empty() || line.begins_with("#") || line.begins_with(";")) {
					continue;
				}
				int eq = line.find_char('=');
				if (eq <= 0) {
					continue;
				}
				String key = line.substr(0, eq).strip_edges().to_lower();
				float val = _parse_scale_str(line.substr(eq + 1));
				if (val <= 0.0f) {
					continue;
				}
				for (int i = 0; i < LAYER_COUNT; i++) {
					if (key == k_cfg_keys[i]) {
						s_scales[i] = _quantize_scale(i, val);
						break;
					}
				}
			}
		}
	}

	// Environment & CLI session overrides (`VOLTAIRE_UI_SCALE` and `--ui-scale <factor>`)
	String env_s = OS::get_environment("VOLTAIRE_UI_SCALE");
	if (!env_s.is_empty()) {
		float ev = _parse_scale_str(env_s);
		if (ev > 0.0f) {
			s_scales[LAYER_UI_GLOBAL] = _quantize_scale(LAYER_UI_GLOBAL, ev);
		}
	}
	const List<String>& args = OS::get_cmdline_args();
	for (const List<String>::Element* E = args.front(); E; E = E->next()) {
		const String& a = E->get();
		if (a == "--ui-scale" && E->next()) {
			float cv = _parse_scale_str(E->next()->get());
			if (cv > 0.0f) {
				s_scales[LAYER_UI_GLOBAL] = _quantize_scale(LAYER_UI_GLOBAL, cv);
			}
			E = E->next();
		} else if (a.begins_with("--ui-scale=")) {
			float cv = _parse_scale_str(a.substr(11));
			if (cv > 0.0f) {
				s_scales[LAYER_UI_GLOBAL] = _quantize_scale(LAYER_UI_GLOBAL, cv);
			}
		}
	}
}

void save_config()
{
	ensure_loaded();
	String cfg_path = _resolve_scale_cfg_path();
	if (cfg_path.is_empty()) {
		return;
	}
	String base_dir = cfg_path.get_base_dir();
	if (!DirAccess::dir_exists_absolute(base_dir)) {
		DirAccess::make_dir_recursive_absolute(base_dir);
	}
	Ref<FileAccess> fa = FileAccess::open(cfg_path, FileAccess::WRITE);
	if (fa.is_null()) {
		return;
	}
	fa->store_line("# Voltaire Per-Device Display & Engine Layer Scales (1.00 = 100%)");
	for (int i = 0; i < LAYER_COUNT; i++) {
		fa->store_line(vformat("%s=%.2f", k_cfg_keys[i], s_scales[i]));
	}
}

float get_scale(int p_layer)
{
	ensure_loaded();
	if (p_layer < 0 || p_layer >= LAYER_COUNT) {
		return 1.0f;
	}
	return s_scales[p_layer];
}

void set_scale(int p_layer, float p_value, bool p_persist)
{
	ensure_loaded();
	if (p_layer < 0 || p_layer >= LAYER_COUNT) {
		return;
	}
	const float prev = s_scales[p_layer];
	s_scales[p_layer] = _quantize_scale(p_layer, p_value);
	if (p_layer == LAYER_UI_GLOBAL && s_scales[p_layer] > prev + 0.01f) {
		_fit_main_window_to_scale(false);
	}
	if (Window* root = SceneTree::get_root()) {
		if (p_layer == LAYER_GAME_2D || p_layer == LAYER_GAME_3D) {
			apply_to_game_window(root, SceneTree::is_editor_preview());
		}
	}
	if (p_persist) {
		save_config();
	}
}

void step_scale(int p_layer, float p_delta, bool p_persist)
{
	ensure_loaded();
	if (p_layer < 0 || p_layer >= LAYER_COUNT) {
		return;
	}
	set_scale(p_layer, s_scales[p_layer] + p_delta, p_persist);
}

void reset_all(bool p_persist)
{
	ensure_loaded();
	for (int i = 0; i < LAYER_COUNT; i++) {
		s_scales[i] = 1.0f;
	}
	if (Window* root = SceneTree::get_root()) {
		apply_to_game_window(root, SceneTree::is_editor_preview());
	}
	if (p_persist) {
		save_config();
	}
}

int script_font_size()
{
	return CLAMP((int)Math::round(13.0f * get_script_scale()), 9, 32);
}

int script_line_num_font_size()
{
	return CLAMP((int)Math::round(12.0f * get_script_scale()), 8, 28);
}

float script_line_height()
{
	return Math::round(22.0f * get_script_scale());
}

float script_gutter_width()
{
	return Math::round(44.0f * get_script_scale());
}

void apply_font_oversampling(const Ref<Font>& p_font)
{
	ensure_loaded();
	const float target = CLAMP(
		MAX(s_scales[LAYER_UI_GLOBAL], s_scales[LAYER_GAME_2D]), 1.0f, 4.0f);
	if (Math::abs(target - s_last_oversampling) < 0.01f) {
		return;
	}
	s_last_oversampling = target;

	auto apply_one = [&](const Ref<Font>& f) {
		if (f.is_null() || TS.is_null()) {
			return;
		}
		if (FontFile* ff = dynamic_cast<FontFile*>(f.ptr())) {
			ff->set_oversampling(target);
		} else if (SystemFont* sf = dynamic_cast<SystemFont*>(f.ptr())) {
			sf->set_oversampling(target);
		}
		RID rid = f->_get_rid();
		if (rid.is_valid()) {
			TS->font_set_oversampling(rid, target);
		}
	};
	apply_one(p_font);
	if (ThemeDB::is_initialized()) {
		apply_one(ThemeDB::get_fallback_font());
	}
}

void apply_to_game_window(Window* p_window, bool p_is_preview)
{
	if (!p_window) {
		return;
	}
	ensure_loaded();
	p_window->set_scaling_3d_scale(s_scales[LAYER_GAME_3D]);
	if (!p_is_preview) {
		p_window->set_content_scale_factor(s_scales[LAYER_GAME_2D]);
	}
	if (ThemeDB::is_initialized()) {
		apply_font_oversampling(ThemeDB::get_fallback_font());
	}
}

String format_toolbar_label()
{
	return vformat("Scale %d%%", (int)Math::round(get_ui_scale() * 100.0f));
}

bool is_modal_open()
{
	return s_modal_open;
}

void set_modal_open(bool p_open)
{
	s_modal_open = p_open;
	s_hover_id = -1;
	s_pressed_id = -1;
}

bool handle_shortcut_key(const InputEvent& p_event, String* r_feedback)
{
	if (p_event.type != InputEventType::KEY || !p_event.is_pressed()) {
		return false;
	}
	const bool mod = p_event.is_ctrl_pressed() || p_event.is_meta_pressed();
	if (!mod) {
		return false;
	}
	const Key code = (p_event.key.keycode != Key::NONE) ? p_event.key.keycode
														: p_event.key.physical_keycode;
	const char32_t uni = p_event.key.unicode;
	if (code == Key::EQUAL || code == Key::PLUS || code == Key::KP_ADD || uni == '+' || uni == '=') {
		step_scale(LAYER_UI_GLOBAL, 0.10f, true);
		if (r_feedback) {
			*r_feedback = vformat("Global UI Scale: %d%% (Ctrl +/- to adjust, Ctrl+0 to reset)",
				(int)Math::round(get_ui_scale() * 100.0f));
		}
		return true;
	}
	if (code == Key::MINUS || code == Key::KP_SUBTRACT || uni == '-') {
		step_scale(LAYER_UI_GLOBAL, -0.10f, true);
		if (r_feedback) {
			*r_feedback = vformat("Global UI Scale: %d%% (Ctrl +/- to adjust, Ctrl+0 to reset)",
				(int)Math::round(get_ui_scale() * 100.0f));
		}
		return true;
	}
	if (code == Key::KEY_0 || code == Key::KP_0) {
		set_scale(LAYER_UI_GLOBAL, 1.0f, true);
		if (r_feedback) {
			*r_feedback = "Global UI Scale reset to 100%.";
		}
		return true;
	}
	return false;
}

// Button ID encoding for modal:
//   0..4              = Quick presets (100%..200%)
//   10 + layer*3 + 0  = Layer -10%
//   10 + layer*3 + 1  = Layer value pill (click to reset that layer to 100%)
//   10 + layer*3 + 2  = Layer +10%
//   100               = Fit Window
//   101               = Reset All
//   102               = Done
static void _compute_modal_layout(Size2 p_win)
{
	const float mw = CLAMP(p_win.x - 32.0f, 320.0f, 540.0f);
	const float mh = CLAMP(p_win.y - 28.0f, 280.0f, 468.0f);
	const float mx = Math::floor((p_win.x - mw) * 0.5f);
	const float my = Math::floor((p_win.y - mh) * 0.5f);
	s_modal_rect = Rect2(mx, my, mw, mh);

	const float inner_x = mx + 18.0f;
	const float inner_w = MAX(120.0f, mw - 36.0f);
	float cy = my + 60.0f;

	const float gap = 6.0f;
	const float pw = (inner_w - gap * (k_preset_count - 1)) / (float)k_preset_count;
	for (int p = 0; p < k_preset_count; p++) {
		s_preset_rects[p] = Rect2(inner_x + p * (pw + gap), cy, pw, 28.0f);
	}
	cy += 42.0f;

	const float avail_rows_h = MAX(120.0f, (my + mh - 52.0f) - cy);
	const float row_step = MIN(50.0f, avail_rows_h / (float)LAYER_COUNT);
	const float row_bh = CLAMP(row_step - 8.0f, 22.0f, 30.0f);
	const float bw = 48.0f;
	const float vw = 68.0f;
	const float right_edge = inner_x + inner_w;

	for (int i = 0; i < LAYER_COUNT; i++) {
		s_inc_rects[i] = Rect2(right_edge - bw, cy, bw, row_bh);
		s_val_rects[i] = Rect2(right_edge - bw - 6.0f - vw, cy, vw, row_bh);
		s_dec_rects[i] = Rect2(s_val_rects[i].position.x - 6.0f - bw, cy, bw, row_bh);
		cy += row_step;
	}

	const float fy = my + mh - 40.0f;
	s_done_rect = Rect2(right_edge - 82.0f, fy, 82.0f, 28.0f);
	s_reset_all_rect = Rect2(s_done_rect.position.x - 8.0f - 94.0f, fy, 94.0f, 28.0f);
	s_fit_win_rect = Rect2(s_reset_all_rect.position.x - 8.0f - 96.0f, fy, 96.0f, 28.0f);
}

static int _hit_test_modal_id(Point2 p_pt)
{
	for (int p = 0; p < k_preset_count; p++) {
		if (s_preset_rects[p].has_point(p_pt)) {
			return p;
		}
	}
	for (int i = 0; i < LAYER_COUNT; i++) {
		if (s_dec_rects[i].has_point(p_pt)) {
			return 10 + i * 3 + 0;
		}
		if (s_val_rects[i].has_point(p_pt)) {
			return 10 + i * 3 + 1;
		}
		if (s_inc_rects[i].has_point(p_pt)) {
			return 10 + i * 3 + 2;
		}
	}
	if (s_fit_win_rect.has_point(p_pt)) {
		return 100;
	}
	if (s_reset_all_rect.has_point(p_pt)) {
		return 101;
	}
	if (s_done_rect.has_point(p_pt)) {
		return 102;
	}
	return -1;
}

bool handle_modal_input(const InputEvent& p_event, Point2 p_logical_mouse, Size2 p_logical_win,
	bool& r_scales_changed)
{
	r_scales_changed = false;
	if (!s_modal_open) {
		return false;
	}
	_compute_modal_layout(p_logical_win);

	if (p_event.type == InputEventType::KEY && p_event.is_pressed()) {
		const Key code = (p_event.key.keycode != Key::NONE) ? p_event.key.keycode
															: p_event.key.physical_keycode;
		if (code == Key::ESCAPE || code == Key::ENTER || code == Key::KP_ENTER) {
			set_modal_open(false);
			return true;
		}
		if (handle_shortcut_key(p_event)) {
			r_scales_changed = true;
			return true;
		}
		return true;
	}

	if (p_event.type == InputEventType::MOUSE_MOTION) {
		s_hover_id = _hit_test_modal_id(p_logical_mouse);
		return true;
	}

	if (p_event.type == InputEventType::MOUSE_BUTTON) {
		if (p_event.mouse_button.button_index != MouseButton::LEFT) {
			return true;
		}
		const int hit = _hit_test_modal_id(p_logical_mouse);
		if (p_event.is_pressed()) {
			if (hit < 0 && !s_modal_rect.has_point(p_logical_mouse)) {
				set_modal_open(false);
				return true;
			}
			s_pressed_id = hit;
			s_hover_id = hit;
			return true;
		}

		const int activated = (s_pressed_id >= 0 && s_pressed_id == hit) ? hit : -1;
		s_pressed_id = -1;
		s_hover_id = hit;

		if (activated >= 0 && activated < k_preset_count) {
			set_scale(LAYER_UI_GLOBAL, k_presets[activated], true);
			r_scales_changed = true;
		} else if (activated >= 10 && activated < 10 + LAYER_COUNT * 3) {
			const int rel = activated - 10;
			const int layer = rel / 3;
			const int action = rel % 3;
			if (action == 0) {
				step_scale(layer, -0.10f, true);
			} else if (action == 1) {
				set_scale(layer, 1.0f, true);
			} else {
				step_scale(layer, 0.10f, true);
			}
			r_scales_changed = true;
		} else if (activated == 100) {
			_fit_main_window_to_scale(true);
			r_scales_changed = true;
		} else if (activated == 101) {
			reset_all(true);
			r_scales_changed = true;
		} else if (activated == 102) {
			set_modal_open(false);
		}
		return true;
	}

	return false;
}

static void _draw_modal_btn(RID p_ci, const Ref<Font>& p_font, const Rect2& p_rect,
	const String& p_label, int p_id, bool p_primary, bool p_active)
{
	if (p_rect.size.x <= 4.0f || p_rect.size.y <= 4.0f) {
		return;
	}
	const bool hovered = (s_hover_id == p_id);
	const bool pressed = (s_pressed_id == p_id && hovered);

	Color bg(0.19f, 0.23f, 0.29f, 1.0f);
	Color accent(0.0f, 0.75f, 0.95f, 1.0f);
	Color text_col(0.92f, 0.94f, 0.96f, 1.0f);

	if (p_primary) {
		bg = pressed ? Color(0.0f, 0.50f, 0.68f, 1.0f)
					 : (hovered ? Color(0.06f, 0.68f, 0.88f, 1.0f) : Color(0.02f, 0.58f, 0.78f, 1.0f));
		accent = Color(0.45f, 0.92f, 1.0f, 1.0f);
	} else if (p_active) {
		bg = hovered ? Color(0.24f, 0.36f, 0.48f, 1.0f) : Color(0.20f, 0.31f, 0.42f, 1.0f);
		accent = Color(0.0f, 0.88f, 1.0f, 1.0f);
	} else if (pressed) {
		bg = Color(0.15f, 0.20f, 0.27f, 1.0f);
	} else if (hovered) {
		bg = Color(0.27f, 0.34f, 0.44f, 1.0f);
	}

	const float strip_h = p_active ? 3.0f : 2.0f;
	Renderer::canvas_item_add_rect(p_ci, p_rect, bg);
	Renderer::canvas_item_add_rect(p_ci,
		Rect2(p_rect.position.x, p_rect.position.y + p_rect.size.y - strip_h, p_rect.size.x, strip_h),
		accent);

	if (p_font.is_valid() && p_rect.size.x > 12.0f) {
		float asc = p_font->get_ascent(12);
		float dsc = p_font->get_descent(12);
		float by = (asc > 0.0f)
			? Math::round(p_rect.position.y + (p_rect.size.y + asc - dsc) * 0.5f)
			: Math::round(p_rect.position.y + p_rect.size.y * 0.65f);
		p_font->draw_string(p_ci, Point2(p_rect.position.x + 4.0f, by), p_label,
			HORIZONTAL_ALIGNMENT_CENTER, p_rect.size.x - 8.0f, 12, text_col);
	}
}

void draw_modal(RID p_ci, const Ref<Font>& p_font, Size2 p_logical_win)
{
	if (!s_modal_open || !p_ci.is_valid()) {
		return;
	}
	ensure_loaded();
	_compute_modal_layout(p_logical_win);

	const Color col_dock(0.11f, 0.13f, 0.16f, 1.0f);
	const Color col_hdr(0.14f, 0.17f, 0.21f, 1.0f);
	const Color col_vp(0.06f, 0.07f, 0.09f, 1.0f);
	const Color col_accent(0.0f, 0.75f, 0.95f, 1.0f);
	const Color col_text(0.92f, 0.94f, 0.96f, 1.0f);
	const Color col_subtext(0.58f, 0.64f, 0.72f, 1.0f);

	// Dimmed backdrop
	Renderer::canvas_item_add_rect(p_ci,
		Rect2(0.0f, 0.0f, p_logical_win.x, p_logical_win.y),
		Color(0.02f, 0.03f, 0.04f, 0.74f));

	// Bordered modal panel
	Renderer::canvas_item_add_rect(p_ci, s_modal_rect, col_accent);
	Rect2 inner_panel(s_modal_rect.position.x + 2.0f, s_modal_rect.position.y + 2.0f,
		s_modal_rect.size.x - 4.0f, s_modal_rect.size.y - 4.0f);
	Renderer::canvas_item_add_rect(p_ci, inner_panel, col_dock);

	Rect2 hdr(inner_panel.position.x, inner_panel.position.y, inner_panel.size.x, 36.0f);
	Renderer::canvas_item_add_rect(p_ci, hdr, col_hdr);

	const float inner_x = s_modal_rect.position.x + 18.0f;
	const float inner_w = MAX(120.0f, s_modal_rect.size.x - 36.0f);

	if (p_font.is_valid()) {
		float h_asc = p_font->get_ascent(14);
		float h_dsc = p_font->get_descent(14);
		float h_by = Math::round(hdr.position.y + (hdr.size.y + h_asc - h_dsc) * 0.5f);
		p_font->draw_string(p_ci, Point2(inner_x, h_by),
			"DISPLAY & ENGINE LAYER SCALES   (Ctrl +/-  Quick Zoom)",
			HORIZONTAL_ALIGNMENT_LEFT, inner_w, 14, col_text);

		p_font->draw_string(p_ci, Point2(inner_x, s_modal_rect.position.y + 53.0f),
			"Quick Global UI Presets:", HORIZONTAL_ALIGNMENT_LEFT, inner_w, 11, col_subtext);
	}

	for (int p = 0; p < k_preset_count; p++) {
		bool active = Math::abs(s_scales[LAYER_UI_GLOBAL] - k_presets[p]) < 0.03f;
		_draw_modal_btn(p_ci, p_font, s_preset_rects[p],
			vformat("%d%%", (int)Math::round(k_presets[p] * 100.0f)), p, false, active);
	}

	for (int i = 0; i < LAYER_COUNT; i++) {
		const Rect2& vr = s_val_rects[i];
		const Rect2& dr = s_dec_rects[i];
		if (p_font.is_valid()) {
			float l_asc = p_font->get_ascent(13);
			float l_dsc = p_font->get_descent(13);
			float l_by = Math::round(vr.position.y + (vr.size.y + l_asc - l_dsc) * 0.5f);
			float max_lw = MAX(40.0f, dr.position.x - inner_x - 10.0f);
			p_font->draw_string(p_ci, Point2(inner_x, l_by), k_layer_titles[i],
				HORIZONTAL_ALIGNMENT_LEFT, max_lw, 13, (i == 0) ? col_accent : col_text);
		}

		_draw_modal_btn(p_ci, p_font, dr, "-10%", 10 + i * 3 + 0, false, false);

		// Clickable value box (click to reset that layer back to 100%)
		const int val_id = 10 + i * 3 + 1;
		const bool val_hover = (s_hover_id == val_id);
		Renderer::canvas_item_add_rect(p_ci, vr,
			val_hover ? Color(0.14f, 0.20f, 0.27f, 1.0f) : col_vp);
		if (p_font.is_valid()) {
			float v_asc = p_font->get_ascent(13);
			float v_dsc = p_font->get_descent(13);
			float v_by = Math::round(vr.position.y + (vr.size.y + v_asc - v_dsc) * 0.5f);
			const bool non_default = Math::abs(s_scales[i] - 1.0f) >= 0.03f;
			p_font->draw_string(p_ci, Point2(vr.position.x + 2.0f, v_by),
				vformat("%d%%", (int)Math::round(s_scales[i] * 100.0f)),
				HORIZONTAL_ALIGNMENT_CENTER, vr.size.x - 4.0f, 13,
				non_default ? col_accent : col_text);
		}

		_draw_modal_btn(p_ci, p_font, s_inc_rects[i], "+10%", 10 + i * 3 + 2, false, false);
	}

	if (p_font.is_valid()) {
		float f_avail = MAX(0.0f, s_fit_win_rect.position.x - inner_x - 8.0f);
		if (f_avail > 40.0f) {
			p_font->draw_string(p_ci,
				Point2(inner_x, s_done_rect.position.y + 18.0f),
				"Saved per-device  |  Click % to reset layer",
				HORIZONTAL_ALIGNMENT_LEFT, f_avail, 11, col_subtext);
		}
	}
	if (s_fit_win_rect.position.x >= inner_x) {
		_draw_modal_btn(p_ci, p_font, s_fit_win_rect, "Fit Window", 100, false, false);
	}
	_draw_modal_btn(p_ci, p_font, s_reset_all_rect, "Reset All", 101, false, false);
	_draw_modal_btn(p_ci, p_font, s_done_rect, "Done", 102, true, false);
}

} // namespace DisplayScale

#ifdef TOOLS_ENABLED
using UITextField = std::tuple<Rect2, String, String, int, int, float, bool>;

static inline bool _uitf_is_word_char(char32_t c)
{
	return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_';
}

static inline int _uitf_prev_word_boundary(const String& s, int pos)
{
	pos = CLAMP(pos, 0, s.length());
	while (pos > 0 && !_uitf_is_word_char(s[pos - 1])) {
		pos--;
	}
	while (pos > 0 && _uitf_is_word_char(s[pos - 1])) {
		pos--;
	}
	return pos;
}

static inline int _uitf_next_word_boundary(const String& s, int pos)
{
	int len = s.length();
	pos = CLAMP(pos, 0, len);
	while (pos < len && _uitf_is_word_char(s[pos])) {
		pos++;
	}
	while (pos < len && !_uitf_is_word_char(s[pos])) {
		pos++;
	}
	return pos;
}

int ui_tf_hit_test_cursor(const UITextField& p_tf, const Ref<Font>& p_font, int p_font_size, float p_mouse_x)
{
	if (p_font.is_null() || std::get<1>(p_tf).is_empty()) {
		return 0;
	}
	float local_x = p_mouse_x - (std::get<0>(p_tf).position.x + 10.0f) + std::get<5>(p_tf);
	if (local_x <= 0.0f) {
		return 0;
	}
	int len = std::get<1>(p_tf).length();
	float prev_w = 0.0f;
	for (int i = 1; i <= len; i++) {
		float w = p_font->get_string_size(
			std::get<1>(p_tf).substr(0, i), HORIZONTAL_ALIGNMENT_LEFT, -1, p_font_size).x;
		if (local_x < (prev_w + w) * 0.5f) {
			return i - 1;
		}
		prev_w = w;
	}
	return len;
}

bool ui_tf_handle_mouse_button(
	UITextField& r_tf, const InputEvent& p_event, const Ref<Font>& p_font, int p_font_size)
{
	if (p_event.type != InputEventType::MOUSE_BUTTON ||
		p_event.mouse_button.button_index != MouseButton::LEFT) {
		return false;
	}
	if (!p_event.is_pressed()) {
		if (std::get<6>(r_tf)) {
			std::get<6>(r_tf) = false;
			return true;
		}
		return false;
	}
	if (!std::get<0>(r_tf).has_point(p_event.mouse_button.position)) {
		std::get<6>(r_tf) = false;
		return false;
	}

	int len = std::get<1>(r_tf).length();
	std::get<3>(r_tf) = CLAMP(std::get<3>(r_tf), 0, len);
	std::get<4>(r_tf) = CLAMP(std::get<4>(r_tf), 0, len);

	if (p_event.mouse_button.double_click) {
		std::get<4>(r_tf) = 0;
		std::get<3>(r_tf) = std::get<1>(r_tf).length();
		std::get<6>(r_tf) = false;
		return true;
	}

	int idx = ui_tf_hit_test_cursor(r_tf, p_font, p_font_size, p_event.mouse_button.position.x);
	std::get<3>(r_tf) = idx;
	if (!p_event.is_shift_pressed()) {
		std::get<4>(r_tf) = idx;
	}
	std::get<6>(r_tf) = true;
	return true;
}

bool ui_tf_handle_mouse_motion(
	UITextField& r_tf, const InputEvent& p_event, const Ref<Font>& p_font, int p_font_size)
{
	if (!std::get<6>(r_tf) || p_event.type != InputEventType::MOUSE_MOTION) {
		return false;
	}
	int next = ui_tf_hit_test_cursor(r_tf, p_font, p_font_size, p_event.mouse_motion.position.x);
	if (next != std::get<3>(r_tf)) {
		std::get<3>(r_tf) = next;
		return true;
	}
	return false;
}

bool ui_tf_handle_key(UITextField& r_tf, const InputEvent& p_key_event, char32_t p_disallow_char)
{
	if (p_key_event.type != InputEventType::KEY || !p_key_event.is_pressed()) {
		return false;
	}

	int len = std::get<1>(r_tf).length();
	std::get<3>(r_tf) = CLAMP(std::get<3>(r_tf), 0, len);
	std::get<4>(r_tf) = CLAMP(std::get<4>(r_tf), 0, len);

	const Key code = p_key_event.key.keycode;
	const bool ctrl = p_key_event.is_ctrl_pressed() || p_key_event.is_meta_pressed();
	const bool shift = p_key_event.is_shift_pressed();

	auto erase_selection = [&]() -> bool {
		int sel_a = MIN(std::get<3>(r_tf), std::get<4>(r_tf));
		int sel_b = MAX(std::get<3>(r_tf), std::get<4>(r_tf));
		if (sel_a == sel_b) {
			return false;
		}
		std::get<1>(r_tf) = std::get<1>(r_tf).substr(0, sel_a) + std::get<1>(r_tf).substr(sel_b);
		std::get<3>(r_tf) = std::get<4>(r_tf) = sel_a;
		return true;
	};

	if (ctrl && code == Key::A) {
		std::get<4>(r_tf) = 0;
		std::get<3>(r_tf) = std::get<1>(r_tf).length();
		return true;
	}
	if (ctrl && (code == Key::C || code == Key::X)) {
		int sel_a = MIN(std::get<3>(r_tf), std::get<4>(r_tf));
		int sel_b = MAX(std::get<3>(r_tf), std::get<4>(r_tf));
		if (sel_a < sel_b && DisplayServer::is_initialized()) {
			DisplayServer::clipboard_set(std::get<1>(r_tf).substr(sel_a, sel_b - sel_a));
			if (code == Key::X) {
				erase_selection();
			}
			return true;
		}
		return false;
	}
	if (ctrl && code == Key::V && DisplayServer::is_initialized()) {
		String clip = DisplayServer::clipboard_get().replace("\r", "").replace("\n", "");
		if (p_disallow_char != 0) {
			clip = clip.replace(String::chr(p_disallow_char), "_");
		}
		bool changed = erase_selection();
		if (!clip.is_empty()) {
			std::get<1>(r_tf) = std::get<1>(r_tf).substr(0, std::get<3>(r_tf)) + clip +
								std::get<1>(r_tf).substr(std::get<3>(r_tf));
			std::get<3>(r_tf) += clip.length();
			std::get<4>(r_tf) = std::get<3>(r_tf);
			changed = true;
		}
		return changed;
	}
	if (code == Key::LEFT || code == Key::RIGHT || code == Key::HOME || code == Key::END) {
		int next = std::get<3>(r_tf);
		if (code == Key::LEFT) {
			next = (!shift && std::get<3>(r_tf) != std::get<4>(r_tf))
				? MIN(std::get<3>(r_tf), std::get<4>(r_tf))
				: (ctrl ? _uitf_prev_word_boundary(std::get<1>(r_tf), std::get<3>(r_tf))
						: MAX(0, std::get<3>(r_tf) - 1));
		} else if (code == Key::RIGHT) {
			next = (!shift && std::get<3>(r_tf) != std::get<4>(r_tf))
				? MAX(std::get<3>(r_tf), std::get<4>(r_tf))
				: (ctrl ? _uitf_next_word_boundary(std::get<1>(r_tf), std::get<3>(r_tf))
						: MIN(len, std::get<3>(r_tf) + 1));
		} else if (code == Key::HOME) {
			next = 0;
		} else if (code == Key::END) {
			next = len;
		}
		std::get<3>(r_tf) = next;
		if (!shift) {
			std::get<4>(r_tf) = std::get<3>(r_tf);
		}
		return true;
	}
	if (code == Key::BACKSPACE) {
		if (erase_selection()) {
			return true;
		}
		if (std::get<3>(r_tf) > 0) {
			int del_from = ctrl ? _uitf_prev_word_boundary(std::get<1>(r_tf), std::get<3>(r_tf))
								: (std::get<3>(r_tf) - 1);
			std::get<1>(r_tf) = std::get<1>(r_tf).substr(0, del_from) +
								std::get<1>(r_tf).substr(std::get<3>(r_tf));
			std::get<3>(r_tf) = std::get<4>(r_tf) = del_from;
			return true;
		}
		return false;
	}
	if (code == Key::KEY_DELETE) {
		if (erase_selection()) {
			return true;
		}
		if (std::get<3>(r_tf) < len) {
			int del_to = ctrl ? _uitf_next_word_boundary(std::get<1>(r_tf), std::get<3>(r_tf))
							  : (std::get<3>(r_tf) + 1);
			std::get<1>(r_tf) = std::get<1>(r_tf).substr(0, std::get<3>(r_tf)) +
								std::get<1>(r_tf).substr(del_to);
			std::get<4>(r_tf) = std::get<3>(r_tf);
			return true;
		}
		return false;
	}
	char32_t ch = p_key_event.key.unicode;
	if (ch >= 32 && ch != 127 && ch != p_disallow_char && !ctrl) {
		erase_selection();
		std::get<1>(r_tf) = std::get<1>(r_tf).substr(0, std::get<3>(r_tf)) + String::chr(ch) +
							std::get<1>(r_tf).substr(std::get<3>(r_tf));
		std::get<3>(r_tf) += 1;
		std::get<4>(r_tf) = std::get<3>(r_tf);
		return true;
	}
	return false;
}
#endif // TOOLS_ENABLED


#ifdef TOOLS_ENABLED
#define EditorString(m_name) SceneStrings::_get_data()->m_name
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
