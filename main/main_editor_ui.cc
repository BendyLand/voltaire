/**************************************************************************/
/*  main_editor_ui.cc                                                     */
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
#include "drivers/gles3/gles3_rasterizer.hh"
#include "drivers/d3d12/rendering_d3d12.hh"
#include "drivers/metal/rendering_metal.hh"
#include "drivers/vulkan/rendering_context_vulkan.hh"
#include "drivers/unix_and_audio_drivers.hh"
#include "scene/main/scene_tree.hh"
#include "main/main_runtime.hh"
#include "main/editor_system.hh"

extern bool s_quit_requested;

extern String s_initial_launch_cwd;


String _detect_voltaire_engine_root();
uint64_t _file_mtime_ns(const String& p_path);
bool _host_supports_cpp_builds();
const char* _primary_game_module_relpath();
const char* _primary_build_script_name();

#ifdef WINDOWS_ENABLED
extern "C" void voltaire_win_input_trace_log(const char* p_msg);
#endif

#ifdef TOOLS_ENABLED
#include "main/splash.gen.h"

#define EditorString(m_name) SceneStrings::_get_data()->m_name

// ---------------------------------------------------------------------------
// UI Widgets, Layout & UIDraw Primitives
// ---------------------------------------------------------------------------

// Shared Canvas UI state structs, layout helpers, and immediate drawing primitives.

/* Shared viewport, canvas, font, and input dispatch state for EditorUI and ProjectManager. */
struct UIContext
{
	RID viewport_rid;
	RID canvas_rid;
	RID canvas_item_rid;
	Size2i window_size;
	Point2 mouse_pos;
	Ref<Font> font;
	Input::EventDispatchFunc prev_dispatch_fn = nullptr;
	bool owns_viewport = false;
	bool needs_redraw = true;
};

inline UIContext make_ui_context()
{
	return UIContext{};
}
void ui_ctx_initialize(UIContext& r_ui, RID p_viewport_rid, Size2i p_size, Size2i p_default_size,
	Input::EventDispatchFunc p_handler);
void ui_ctx_teardown(UIContext& r_ui, Input::EventDispatchFunc p_handler);
void ui_ctx_forward_input(const UIContext& p_ui, const InputEvent& p_event, Input::EventDispatchFunc p_handler);
bool ui_ctx_sync_window_size(UIContext& r_ui);
RID ui_ctx_begin_draw(const UIContext& p_ui);
Size2 ui_ctx_logical_size(const UIContext& p_ui);
InputEvent ui_ctx_scale_event(const InputEvent& p_event);

/* Single clickable toolbar, dock, or modal button state. */
struct UIButton
{
	String label;
	Rect2 rect;
	void (*on_click)() = nullptr;
	bool (*is_enabled)() = nullptr;
	bool hovered = false;
	bool pressed = false;
	bool primary = false;
	bool active_tab = false;
};
using UIButtonGroup = LocalVector<UIButton>;

void ui_buttons_clear_rects(UIButtonGroup& r_group);
void ui_buttons_add(UIButtonGroup& r_group, const String& p_label, void (*p_on_click)(),
	bool (*p_is_enabled)() = nullptr, bool p_primary = false, bool p_active_tab = false);
bool ui_buttons_update_hover(UIButtonGroup& r_group, Point2 p_mouse);
bool ui_buttons_any_enabled_hovered(const UIButtonGroup& p_group);
bool ui_buttons_hit_disabled(const UIButtonGroup& p_group, Point2 p_mouse);
bool ui_buttons_press(UIButtonGroup& r_group, Point2 p_mouse);
void (*ui_buttons_release(UIButtonGroup& r_group, Point2 p_mouse))();

/* Single-line editable text input field state. */
struct UITextField
{
	Rect2 rect;
	String text;
	String placeholder;
	int caret = 0;
	int anchor = 0;
	float scroll_x = 0.0f;
	bool mouse_selecting = false;
	bool hovered = false;
};
inline bool ui_tf_has_point(const UITextField& p_tf, Point2 p_point) { return p_tf.rect.has_point(p_point); }
inline void ui_tf_select_all(UITextField& r_tf)
{
	r_tf.anchor = 0;
	r_tf.caret = r_tf.text.length();
}
inline void ui_tf_set_text(UITextField& r_tf, const String& p_text, bool p_select_all = false)
{
	r_tf.text = p_text;
	r_tf.caret = p_text.length();
	r_tf.anchor = p_select_all ? 0 : r_tf.caret;
	r_tf.scroll_x = 0.0f;
}
int ui_tf_hit_test_cursor(const UITextField& p_tf, const Ref<Font>& p_font, int p_font_size, float p_mouse_x);
bool ui_tf_handle_mouse_button(UITextField& r_tf, const InputEvent& p_event, const Ref<Font>& p_font, int p_font_size);
bool ui_tf_handle_mouse_motion(UITextField& r_tf, const InputEvent& p_event, const Ref<Font>& p_font, int p_font_size);
bool ui_tf_handle_key(UITextField& r_tf, const InputEvent& p_key_event, char32_t p_disallow_char = 0);
void ui_tf_draw(const UITextField& p_tf, RID p_ci, const Ref<Font>& p_font, bool p_focused, int p_font_size,
	const Color& p_bg, const Color& p_accent, const Color& p_border, float p_right_reserve = 0.0f);

/* Vertical scrollable list viewport metrics and scroll offset. */
struct UIScrollView
{
	Rect2 bounds;
	float offset = 0.0f;
	float max_scroll = 0.0f;
};
void ui_scroll_update_metrics(UIScrollView& r_scroll, float p_content_h, float p_view_h);
bool ui_scroll_handle_wheel(UIScrollView& r_scroll, MouseButton p_btn, float p_step);
void ui_scroll_draw(const UIScrollView& p_scroll, RID p_ci, float p_track_x, float p_top_y,
	float p_view_h, float p_content_h, const Color& p_accent = Color(0.0f, 0.75f, 0.95f, 1.0f));

/* Responsive split-pane layout rectangles and visibility flags for docks and sidebars. */
struct UISplitLayout
{
	Rect2 primary_rect;
	Rect2 sidebar_rect;
	bool show_sidebar = false;
	Rect2 left_rect;
	Rect2 center_rect;
	Rect2 right_rect;
	Rect2 bottom_rect;
	bool show_left = false;
	bool show_right = false;
	bool show_bottom = false;
};
void ui_split_compute_sidebar(UISplitLayout& r_layout, const Rect2& p_area,
	float p_min_width_for_sidebar, float p_max_sidebar_w, float p_sidebar_ratio, float p_gap);
void ui_split_compute_workspace(UISplitLayout& r_layout, const Rect2& p_area, float p_gap);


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
	RID p_ci, const Rect2& p_rect, const Color& p_fill, const Color& p_border, float p_border_w = 1.0f)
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
	RID p_ci, const Rect2& p_rect, const Color& p_bg, const Color& p_accent, float p_strip_w = 4.0f)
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
	const Color& p_dock_bg, const Color& p_hdr_bg, const Color& p_title_col, float p_hdr_h = 30.0f,
	float p_right_reserve = 12.0f)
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

void draw_button(RID p_ci, const Ref<Font>& p_font, const UIButton& p_btn, int p_font_size = 13)
{
	if (p_btn.rect.size.x <= 2.0f || p_btn.rect.size.y <= 2.0f) {
		return;
	}
	const bool enabled = (p_btn.is_enabled == nullptr) || p_btn.is_enabled();

	Color bg(0.19f, 0.23f, 0.29f, 1.0f);
	Color accent(0.0f, 0.75f, 0.95f, 1.0f);
	Color text_col(0.92f, 0.94f, 0.96f, 1.0f);

	if (!enabled) {
		bg = Color(0.13f, 0.15f, 0.18f, 1.0f);
		accent = Color(0.20f, 0.24f, 0.29f, 1.0f);
		text_col = Color(0.45f, 0.49f, 0.55f, 1.0f);
	}
	else if (p_btn.primary) {
		if (p_btn.pressed && p_btn.hovered) {
			bg = Color(0.0f, 0.46f, 0.64f, 1.0f);
		}
		else if (p_btn.hovered) {
			bg = Color(0.14f, 0.78f, 0.98f, 1.0f);
		}
		else {
			bg = Color(0.02f, 0.58f, 0.78f, 1.0f);
		}
		accent = p_btn.hovered ? Color(0.75f, 0.97f, 1.0f, 1.0f) : Color(0.45f, 0.92f, 1.0f, 1.0f);
		text_col = Color(0.98f, 0.99f, 1.0f, 1.0f);
	}
	else if (p_btn.active_tab) {
		bg = p_btn.hovered ? Color(0.28f, 0.40f, 0.52f, 1.0f) : Color(0.20f, 0.30f, 0.40f, 1.0f);
		accent = Color(0.0f, 0.85f, 1.0f, 1.0f);
	}
	else {
		if (p_btn.pressed && p_btn.hovered) {
			bg = Color(0.14f, 0.19f, 0.26f, 1.0f);
		}
		else if (p_btn.hovered) {
			bg = Color(0.30f, 0.38f, 0.49f, 1.0f);
			accent = Color(0.35f, 0.88f, 1.0f, 1.0f);
		}
	}

	const float strip_h = (p_btn.active_tab || (enabled && p_btn.hovered)) ? 3.0f : 2.0f;
	Renderer::canvas_item_add_rect(p_ci, p_btn.rect, bg);
	Renderer::canvas_item_add_rect(p_ci,
		Rect2(p_btn.rect.position.x, p_btn.rect.position.y + p_btn.rect.size.y - strip_h,
			p_btn.rect.size.x, strip_h),
		accent);

	if (p_font.is_valid() && p_btn.rect.size.x > 14.0f) {
		const float pad_x = 6.0f;
		const float avail_w = p_btn.rect.size.x - pad_x * 2.0f;
		const int scaled_fs = CLAMP(
			(int)Math::round((float)p_font_size * DisplayScale::get_button_scale()), 9, 34);
		const float base_y = centered_baseline_y(p_font, p_btn.rect, scaled_fs);
		p_font->draw_string(p_ci, Point2(p_btn.rect.position.x + pad_x, base_y), p_btn.label,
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
	RID p_ci, const Rect2& p_clip, Point2 p_a, Point2 p_b, const Color& p_col, float p_width = 1.0f)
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

void ui_tf_draw(const UITextField& p_tf, RID p_ci, const Ref<Font>& p_font, bool p_focused, int p_font_size,
	const Color& p_bg, const Color& p_accent, const Color& p_border, float p_right_reserve)
{
	const Color hover_border(
		MIN(1.0f, p_border.r + 0.16f),
		MIN(1.0f, p_border.g + 0.22f),
		MIN(1.0f, p_border.b + 0.28f),
		p_border.a);
	const Color active_border = p_focused ? p_accent : (p_tf.hovered ? hover_border : p_border);
	const float border_w = p_focused ? 2.0f : (p_tf.hovered ? 1.5f : 1.0f);
	const Color active_bg = (!p_focused && p_tf.hovered)
		? Color(MIN(1.0f, p_bg.r + 0.02f), MIN(1.0f, p_bg.g + 0.025f), MIN(1.0f, p_bg.b + 0.03f), p_bg.a)
		: p_bg;
	UIDraw::draw_bordered_rect(p_ci, p_tf.rect, active_bg, active_border, border_w);

	const float max_w = p_tf.rect.size.x - 20.0f - p_right_reserve;
	if (p_font.is_null() || max_w <= 12.0f) {
		return;
	}

	const float text_x = p_tf.rect.position.x + 10.0f;
	const float base_y = UIDraw::centered_baseline_y(p_font, p_tf.rect, p_font_size);

	if (p_tf.text.is_empty()) {
		if (!p_tf.placeholder.is_empty()) {
			p_font->draw_string(p_ci, Point2(text_x, base_y), p_tf.placeholder,
				HORIZONTAL_ALIGNMENT_LEFT, max_w, p_font_size, Color(0.58f, 0.64f, 0.72f, 1.0f));
		}
		if (p_focused) {
			float caret_h = MAX(12.0f, p_tf.rect.size.y - 14.0f);
			float caret_y = p_tf.rect.position.y + (p_tf.rect.size.y - caret_h) * 0.5f;
			Renderer::canvas_item_add_rect(p_ci, Rect2(text_x, caret_y, 2.0f, caret_h), p_accent);
		}
		return;
	}

	int len = p_tf.text.length();
	int cur = CLAMP(p_tf.caret, 0, len);
	int anc = CLAMP(p_tf.anchor, 0, len);

	auto prefix_w = [&](int idx) -> float {
		if (idx <= 0) {
			return 0.0f;
		}
		return p_font
			->get_string_size(p_tf.text.substr(0, idx), HORIZONTAL_ALIGNMENT_LEFT, -1, p_font_size)
			.x;
	};

	float cur_px = prefix_w(cur);
	float sx = p_tf.scroll_x;
	if (cur_px - sx > max_w - 4.0f) {
		sx = cur_px - max_w + 4.0f;
	}
	else if (cur_px - sx < 0.0f) {
		sx = cur_px;
	}
	const_cast<UITextField&>(p_tf).scroll_x = MAX(0.0f, sx);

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

	const float caret_h = MAX(12.0f, p_tf.rect.size.y - 12.0f);
	const float caret_y = p_tf.rect.position.y + (p_tf.rect.size.y - caret_h) * 0.5f;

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

	// Draw visible p_tf.text slice
	String vis_str = p_tf.text.substr(vis_start, vis_end - vis_start);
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
	r_ui.window_size = (p_size.x > 0 && p_size.y > 0) ? p_size : p_default_size;

	if (p_viewport_rid.is_valid()) {
		r_ui.viewport_rid = p_viewport_rid;
		r_ui.owns_viewport = false;
	}
	else {
		r_ui.viewport_rid = Renderer::viewport_create();
		r_ui.owns_viewport = true;
	}

	r_ui.canvas_rid = Renderer::canvas_create();
	Renderer::viewport_attach_canvas(r_ui.viewport_rid, r_ui.canvas_rid);
	Renderer::viewport_set_size(r_ui.viewport_rid, r_ui.window_size.x, r_ui.window_size.y);
	Renderer::viewport_set_active(r_ui.viewport_rid, true);
	Renderer::viewport_set_update_mode(r_ui.viewport_rid, RSE::VIEWPORT_UPDATE_ALWAYS);
	Renderer::viewport_attach_to_screen(r_ui.viewport_rid, Rect2(0, 0, r_ui.window_size.x, r_ui.window_size.y),
		DisplayServerEnums::MAIN_WINDOW_ID);

	r_ui.canvas_item_rid = Renderer::canvas_item_create();
	Renderer::canvas_item_set_parent(r_ui.canvas_item_rid, r_ui.canvas_rid);
	Renderer::canvas_item_set_visible(r_ui.canvas_item_rid, true);

	if (ThemeDB::is_initialized()) {
		r_ui.font = ThemeDB::get_fallback_font();
	}

	if (p_handler && Input::is_initialized() && Input::data) {
		r_ui.prev_dispatch_fn = Input::data->event_dispatch_function;
		Input::set_event_dispatch_function(p_handler);
	}

	r_ui.needs_redraw = true;
}

void ui_ctx_teardown(UIContext& r_ui, Input::EventDispatchFunc p_handler)
{
	if (p_handler && Input::is_initialized() && Input::data &&
		Input::data->event_dispatch_function == p_handler) {
		Input::set_event_dispatch_function(r_ui.prev_dispatch_fn);
	}
	r_ui.prev_dispatch_fn = nullptr;

	if (r_ui.canvas_item_rid.is_valid()) {
		Renderer::free_rid(r_ui.canvas_item_rid);
		r_ui.canvas_item_rid = RID();
	}
	if (r_ui.canvas_rid.is_valid()) {
		Renderer::free_rid(r_ui.canvas_rid);
		r_ui.canvas_rid = RID();
	}
	if (r_ui.owns_viewport && r_ui.viewport_rid.is_valid()) {
		Renderer::free_rid(r_ui.viewport_rid);
		r_ui.viewport_rid = RID();
	}
	r_ui.owns_viewport = false;
}

void ui_ctx_forward_input(const UIContext& p_ui, const InputEvent& p_event, Input::EventDispatchFunc p_handler)
{
	if (p_ui.prev_dispatch_fn && p_ui.prev_dispatch_fn != p_handler) {
		p_ui.prev_dispatch_fn(p_event);
	}
}

bool ui_ctx_sync_window_size(UIContext& r_ui)
{
	if (!DisplayServer::is_initialized()) {
		return false;
	}
	Size2i ds_size = DisplayServer::window_get_size(DisplayServerEnums::MAIN_WINDOW_ID);
	if (ds_size.x > 0 && ds_size.y > 0 && ds_size != r_ui.window_size) {
		r_ui.window_size = ds_size;
		Renderer::viewport_set_size(r_ui.viewport_rid, r_ui.window_size.x, r_ui.window_size.y);
		Renderer::viewport_attach_to_screen(r_ui.viewport_rid, Rect2(0, 0, r_ui.window_size.x, r_ui.window_size.y),
			DisplayServerEnums::MAIN_WINDOW_ID);
		r_ui.needs_redraw = true;
		return true;
	}
	return false;
}

RID ui_ctx_begin_draw(const UIContext& p_ui)
{
	if (!p_ui.canvas_item_rid.is_valid()) {
		return RID();
	}
	const float us = DisplayScale::get_ui_scale();
	DisplayScale::apply_font_oversampling(p_ui.font);
	Renderer::canvas_item_clear(p_ui.canvas_item_rid);
	Renderer::canvas_item_set_transform(
		p_ui.canvas_item_rid, Transform2D(us, 0.0f, 0.0f, us, 0.0f, 0.0f));
	return p_ui.canvas_item_rid;
}

Size2 ui_ctx_logical_size(const UIContext& p_ui)
{
	const float us = MAX(0.25f, DisplayScale::get_ui_scale());
	return Size2((float)p_ui.window_size.x / us, (float)p_ui.window_size.y / us);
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
		r_group[i].rect = Rect2();
	}
}

void ui_buttons_add(UIButtonGroup& r_group, const String& p_label, void (*p_on_click)(),
	bool (*p_is_enabled)(), bool p_primary, bool p_active_tab)
{
	r_group.push_back({p_label, Rect2(), p_on_click, p_is_enabled, false, false, p_primary, p_active_tab});
}

bool ui_buttons_update_hover(UIButtonGroup& r_group, Point2 p_mouse)
{
	bool changed = false;
	for (uint32_t i = 0; i < r_group.size(); i++) {
		bool h = r_group[i].rect.has_point(p_mouse);
		if (r_group[i].hovered != h) {
			r_group[i].hovered = h;
			changed = true;
		}
	}
	return changed;
}

bool ui_buttons_any_enabled_hovered(const UIButtonGroup& p_group)
{
	for (uint32_t i = 0; i < p_group.size(); i++) {
		const UIButton& b = p_group[i];
		if (b.hovered && ((b.is_enabled == nullptr) || b.is_enabled())) {
			return true;
		}
	}
	return false;
}

bool ui_buttons_hit_disabled(const UIButtonGroup& p_group, Point2 p_mouse)
{
	for (uint32_t i = 0; i < p_group.size(); i++) {
		const UIButton& b = p_group[i];
		if (b.rect.has_point(p_mouse) && b.is_enabled != nullptr && !b.is_enabled()) {
			return true;
		}
	}
	return false;
}

bool ui_buttons_press(UIButtonGroup& r_group, Point2 p_mouse)
{
	bool any = false;
	for (uint32_t i = 0; i < r_group.size(); i++) {
		UIButton& b = r_group[i];
		b.hovered = b.rect.has_point(p_mouse);
		const bool enabled = (b.is_enabled == nullptr) || b.is_enabled();
		b.pressed = b.hovered && enabled;
		any |= b.pressed;
	}
	return any;
}

void (*ui_buttons_release(UIButtonGroup& r_group, Point2 p_mouse))()
{
	void (*to_invoke)() = nullptr;
	for (uint32_t i = 0; i < r_group.size(); i++) {
		UIButton& b = r_group[i];
		const bool was_pressed = b.pressed;
		b.pressed = false;
		b.hovered = b.rect.has_point(p_mouse);
		const bool enabled = (b.is_enabled == nullptr) || b.is_enabled();
		if (was_pressed && b.hovered && enabled && b.on_click) {
			to_invoke = b.on_click;
		}
	}
	return to_invoke;
}

void ui_scroll_update_metrics(UIScrollView& r_scroll, float p_content_h, float p_view_h)
{
	r_scroll.max_scroll = MAX(0.0f, p_content_h - p_view_h);
	r_scroll.offset = CLAMP(r_scroll.offset, 0.0f, r_scroll.max_scroll);
}

bool ui_scroll_handle_wheel(UIScrollView& r_scroll, MouseButton p_btn, float p_step)
{
	if (p_btn == MouseButton::WHEEL_UP) {
		float next = MAX(0.0f, r_scroll.offset - p_step);
		if (next != r_scroll.offset) {
			r_scroll.offset = next;
			return true;
		}
	}
	else if (p_btn == MouseButton::WHEEL_DOWN) {
		float next = MIN(r_scroll.max_scroll, r_scroll.offset + p_step);
		if (next != r_scroll.offset) {
			r_scroll.offset = next;
			return true;
		}
	}
	return false;
}

void ui_scroll_draw(const UIScrollView& p_scroll, RID p_ci, float p_track_x, float p_top_y,
	float p_view_h, float p_content_h, const Color& p_accent)
{
	if (p_scroll.max_scroll <= 0.0f || p_view_h <= 12.0f || p_content_h <= 0.0f) {
		return;
	}
	Renderer::canvas_item_add_rect(
		p_ci, Rect2(p_track_x, p_top_y, 4.0f, p_view_h), Color(0.08f, 0.09f, 0.11f, 1.0f));
	float thumb_h = MAX(20.0f, p_view_h * (p_view_h / p_content_h));
	float thumb_y = p_top_y + (p_view_h - thumb_h) * (p_scroll.offset / p_scroll.max_scroll);
	Renderer::canvas_item_add_rect(p_ci, Rect2(p_track_x, thumb_y, 4.0f, thumb_h), p_accent);
}

void ui_split_compute_sidebar(UISplitLayout& r_layout, const Rect2& p_area,
	float p_min_width_for_sidebar, float p_max_sidebar_w, float p_sidebar_ratio, float p_gap)
{
	r_layout.show_sidebar = p_area.size.x >= p_min_width_for_sidebar;
	const float gap = r_layout.show_sidebar ? p_gap : 0.0f;
	const float side_w =
		r_layout.show_sidebar ? MIN(p_max_sidebar_w, p_area.size.x * p_sidebar_ratio) : 0.0f;
	const float prim_w = MAX(0.0f, p_area.size.x - side_w - gap);

	r_layout.primary_rect = Rect2(p_area.position.x, p_area.position.y, prim_w, p_area.size.y);
	r_layout.sidebar_rect = r_layout.show_sidebar
		? Rect2(p_area.position.x + prim_w + gap, p_area.position.y, side_w, p_area.size.y)
		: Rect2();
}

void ui_split_compute_workspace(UISplitLayout& r_layout, const Rect2& p_area, float p_gap)
{
	const float ds = DisplayScale::get_dock_scale();
	r_layout.show_bottom = p_area.size.y >= 220.0f;
	const float bot_gap = r_layout.show_bottom ? p_gap : 0.0f;
	const float bot_h = r_layout.show_bottom
		? MIN(Math::round(124.0f * ds), p_area.size.y * CLAMP(0.24f * ds, 0.16f, 0.42f))
		: 0.0f;
	const float main_h = MAX(0.0f, p_area.size.y - bot_h - bot_gap);

	r_layout.show_left = p_area.size.x >= 580.0f;
	r_layout.show_right = p_area.size.x >= 780.0f;

	const float left_w = r_layout.show_left
		? MIN(Math::round(230.0f * ds), p_area.size.x * CLAMP(0.23f * ds, 0.15f, 0.35f))
		: 0.0f;
	const float right_w = r_layout.show_right
		? MIN(Math::round(250.0f * ds), p_area.size.x * CLAMP(0.25f * ds, 0.15f, 0.36f))
		: 0.0f;
	const float center_x = p_area.position.x + (r_layout.show_left ? left_w + p_gap : 0.0f);
	const float center_w = MAX(0.0f, p_area.size.x - (r_layout.show_left ? left_w + p_gap : 0.0f) -
										 (r_layout.show_right ? right_w + p_gap : 0.0f));

	r_layout.left_rect = r_layout.show_left ? Rect2(p_area.position.x, p_area.position.y, left_w, main_h) : Rect2();
	r_layout.center_rect = Rect2(center_x, p_area.position.y, center_w, main_h);
	r_layout.right_rect = r_layout.show_right ? Rect2(center_x + center_w + p_gap, p_area.position.y, right_w, main_h)
							: Rect2();
	r_layout.bottom_rect = r_layout.show_bottom ? Rect2(p_area.position.x, p_area.position.y + main_h + bot_gap,
									p_area.size.x, bot_h)
							  : Rect2();
}

// ---------------------------------------------------------------------------
// Project Build & Starter Template Helpers
// ---------------------------------------------------------------------------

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
				"for SRC in \"${SCRIPT_DIR}\"/*.cc \"${SCRIPT_DIR}\"/*.cpp \"${SCRIPT_DIR}\"/src/*.cc \"${SCRIPT_DIR}\"/src/*.cpp \"${SCRIPT_DIR}\"/src/*/*.cc \"${SCRIPT_DIR}\"/src/*/*.cpp; do\n"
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
				"if not exist \"%ROOT_DIR%\\core\\voltaire_c.h\" for %%I in (\"%SCRIPT_DIR%\\..\\..\") do set \"ROOT_DIR=%%~fI\"\r\n"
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
				"for %%F in (\"%SCRIPT_DIR%\\*.cc\" \"%SCRIPT_DIR%\\*.cpp\") do set \"SRCS=!SRCS! \"%%~fF\"\"\r\n"
				"if exist \"%SCRIPT_DIR%\\src\" for /r \"%SCRIPT_DIR%\\src\" %%F in (*.cc *.cpp) do set \"SRCS=!SRCS! \"%%~fF\"\"\r\n"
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
	return p_lower.ends_with(".c") || p_lower.ends_with(".cc") || p_lower.ends_with(".cpp") ||
		p_lower.ends_with(".cxx") || p_lower.ends_with(".odin") || p_lower.ends_with(".zig") ||
		p_lower.ends_with(".rs") || p_lower.ends_with(".nim") || p_lower.ends_with(".c3");
}

bool _project_has_cpp_sources(const String& p_clean_dir)
{
	if (FileAccess::exists(p_clean_dir.path_join("game.cc")) ||
		FileAccess::exists(p_clean_dir.path_join("game.cpp")) ||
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

	String game_cpp_path = clean_dir.path_join("game.cc");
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
		"#include \"core/voltaire_game.hh\"\n"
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
} // namespace

// ---------------------------------------------------------------------------
// Project Manager
// ---------------------------------------------------------------------------

namespace EditorUI
{
void initialize(RID p_viewport_rid, Size2i p_size, const String& p_project_path,
	const String& p_project_name, bool p_start_playing = false);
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

	/* Registered project card state in the Project Manager list. */
	struct ProjectEntry
	{
		String name;
		String path;
		bool favorite = false;
		bool missing = false;
		Rect2 card_rect;
		bool hovered = false;
	};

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

String _get_default_projects_dir()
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

void _scan_dir_for_projects(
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

bool _has_valid_selected_project()
{
	if (!data || data->selected_project_idx < 0 ||
		data->selected_project_idx >= (int)data->projects.size()) {
		return false;
	}
	return !data->projects[data->selected_project_idx].missing;
}

bool _has_any_selected_project()
{
	return data && data->selected_project_idx >= 0 &&
		   data->selected_project_idx < (int)data->projects.size();
}

bool _can_build_selected_project()
{
	return _host_supports_cpp_builds() && _has_valid_selected_project() && data->build_pid == 0;
}

void load_projects()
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
					entry.path = current_section.simplify_path();
					entry.favorite = current_fav;
					VoltaireProjectFile proj_data;
					if (_read_voltaire_project(entry.path, &proj_data)) {
						entry.missing = false;
						entry.name = String::utf8(proj_data.config.project_name);
					}
					else {
						entry.missing = true;
						entry.name = entry.path.get_file();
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
		if (!sel0.missing) {
			_ensure_project_build_script(sel0.path, sel0.name);
		}
		data->status_text = vformat("Loaded %d project(s).", data->projects.size());
	}
	else {
		data->selected_project_idx = -1;
		data->status_text =
			"No projects registered yet. Click '+ New Project', 'Import', or 'Scan' to begin.";
	}
}

void save_projects()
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
		fa->store_line("[" + p.path + "]");
		fa->store_line(String("favorite=") + (p.favorite ? "true" : "false"));
		fa->store_line("");
	}
}

void rebuild_filtered_list()
{
	if (!data) {
		return;
	}
	data->filtered_indices.clear();
	String needle = data->search_field.text.strip_edges().to_lower();

	// Pass 1: favorites first, Pass 2: non-favorites
	for (int pass = 0; pass < 2; pass++) {
		const bool want_fav = (pass == 0);
		for (uint32_t i = 0; i < data->projects.size(); i++) {
			const ProjectEntry& p = data->projects[i];
			if (p.favorite != want_fav) {
				continue;
			}
			if (!needle.is_empty()) {
				if (!p.name.to_lower().contains(needle) && !p.path.to_lower().contains(needle)) {
					continue;
				}
			}
			data->filtered_indices.push_back((int)i);
		}
	}

	// Update Favorite button label dynamically based on current selection
	for (uint32_t i = 0; i < data->sidebar_buttons.size(); i++) {
		if (data->sidebar_buttons[i].on_click == &ProjectManager::_toggle_favorite_selected) {
			if (_has_any_selected_project() &&
				data->projects[data->selected_project_idx].favorite) {
				data->sidebar_buttons[i].label = "Unfavorite";
			}
			else {
				data->sidebar_buttons[i].label = "Favorite";
			}
		}
	}
}

void initialize(RID p_viewport_rid, Size2i p_size)
{
	if (data) {
		return;
	}
	data = memnew(Data);

	ui_ctx_initialize(data->ui, p_viewport_rid, p_size, Size2i(DEFAULT_WINDOW_WIDTH, DEFAULT_WINDOW_HEIGHT),
		&ProjectManager::handle_input_event);

	data->search_field.placeholder = "Filter projects by name or path...";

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
	data->ui.needs_redraw = false;
	process_and_draw();
}

void handle_input_event(const InputEvent& p_raw_event)
{
	if (!data || p_raw_event.is_null()) {
		return;
	}
	ui_ctx_forward_input(data->ui, p_raw_event, &ProjectManager::handle_input_event);

	const InputEvent p_event = ui_ctx_scale_event(p_raw_event);
	if (p_event.type == InputEventType::MOUSE_MOTION) {
		data->ui.mouse_pos = p_event.mouse_motion.position;
	} else if (p_event.type == InputEventType::MOUSE_BUTTON) {
		data->ui.mouse_pos = p_event.mouse_button.position;
	}

	if (DisplayScale::is_modal_open()) {
		bool scales_changed = false;
		if (DisplayScale::handle_modal_input(
				p_event, data->ui.mouse_pos, ui_ctx_logical_size(data->ui), scales_changed)) {
			if (scales_changed) {
				ui_ctx_sync_window_size(data->ui);
				data->status_text = vformat("Display Scale: %d%% (saved per-device)",
					(int)Math::round(DisplayScale::get_ui_scale() * 100.0f));
			}
			data->ui.needs_redraw = true;
			return;
		}
	}

	if (p_event.type == InputEventType::MOUSE_MOTION) {
		data->ui.mouse_pos = p_event.mouse_motion.position;
		bool changed = false;

		DisplayServerEnums::CursorShape desired_cursor = DisplayServerEnums::CURSOR_ARROW;
		if (data->modal_mode != MODAL_NONE) {
			changed |= ui_buttons_update_hover(data->modal_buttons, data->ui.mouse_pos);
			changed |= ui_tf_handle_mouse_motion(data->modal_primary_field, p_event, data->ui.font, 14);
			changed |= ui_tf_handle_mouse_motion(data->modal_secondary_field, p_event, data->ui.font, 14);
			if (data->modal_primary_field.hovered ||
				(data->modal_mode == MODAL_NEW_PROJECT && data->modal_secondary_field.hovered)) {
				desired_cursor = DisplayServerEnums::CURSOR_IBEAM;
			}
			else if (ui_buttons_any_enabled_hovered(data->modal_buttons)) {
				desired_cursor = DisplayServerEnums::CURSOR_POINTING_HAND;
			}
		}
		else {
			changed |= ui_tf_handle_mouse_motion(data->search_field, p_event, data->ui.font, 14);
			changed |= ui_buttons_update_hover(data->buttons, data->ui.mouse_pos);
			changed |= ui_buttons_update_hover(data->sidebar_buttons, data->ui.mouse_pos);

			bool clear_h = !data->search_field.text.is_empty() &&
						   data->clear_search_rect.has_point(data->ui.mouse_pos);
			if (data->clear_search_hovered != clear_h) {
				data->clear_search_hovered = clear_h;
				changed = true;
			}

			int new_hover_proj = -1;
			if (data->list_scroll.bounds.has_point(data->ui.mouse_pos)) {
				for (uint32_t i = 0; i < data->filtered_indices.size(); i++) {
					int pidx = data->filtered_indices[i];
					if (data->projects[pidx].card_rect.has_point(data->ui.mouse_pos)) {
						new_hover_proj = pidx;
						break;
					}
				}
			}
			if (data->hovered_project_idx != new_hover_proj) {
				if (data->hovered_project_idx >= 0 &&
					data->hovered_project_idx < (int)data->projects.size()) {
					data->projects[data->hovered_project_idx].hovered = false;
				}
				data->hovered_project_idx = new_hover_proj;
				if (new_hover_proj >= 0) {
					data->projects[new_hover_proj].hovered = true;
				}
				changed = true;
			}

			if (data->clear_search_hovered ||
				ui_buttons_any_enabled_hovered(data->buttons) ||
				ui_buttons_any_enabled_hovered(data->sidebar_buttons) ||
				data->hovered_project_idx >= 0) {
				desired_cursor = DisplayServerEnums::CURSOR_POINTING_HAND;
			}
			else if (data->search_field.hovered) {
				desired_cursor = DisplayServerEnums::CURSOR_IBEAM;
			}
		}

		if (DisplayServer::is_initialized()) {
			DisplayServer::cursor_set_shape(desired_cursor);
		}

#ifdef WINDOWS_ENABLED
		{
			uint32_t bh_mask = 0;
			for (uint32_t i = 0; i < data->buttons.size(); i++) {
				if (data->buttons[i].hovered) {
					bh_mask |= (1u << i);
				}
			}
			uint32_t sh_mask = 0;
			for (uint32_t i = 0; i < data->sidebar_buttons.size(); i++) {
				if (data->sidebar_buttons[i].hovered) {
					sh_mask |= (1u << i);
				}
			}
			static uint64_t s_last_pm_mm = 0;
			static uint32_t s_last_bh = 0xFFFFFFFFu;
			static uint32_t s_last_sh = 0xFFFFFFFFu;
			static int s_last_cur = -1;
			uint64_t now_ms = OS::get_ticks_msec();
			if (changed || bh_mask != s_last_bh || sh_mask != s_last_sh ||
				(int)desired_cursor != s_last_cur || (now_ms - s_last_pm_mm >= 300)) {
				s_last_pm_mm = now_ms;
				s_last_bh = bh_mask;
				s_last_sh = sh_mask;
				s_last_cur = (int)desired_cursor;
				String tmsg = vformat(
					"PM_MOTION raw=(%.1f,%.1f) pos=(%.1f,%.1f) search_hov=%d bh=0x%x sh=0x%x cur=%d modal=%d",
					p_raw_event.mouse_motion.position.x, p_raw_event.mouse_motion.position.y,
					data->ui.mouse_pos.x, data->ui.mouse_pos.y,
					(int)data->search_field.hovered, bh_mask, sh_mask,
					(int)desired_cursor, (int)data->modal_mode);
				voltaire_win_input_trace_log(tmsg.utf8().get_data());
			}
		}
#endif

		if (changed) {
			data->ui.needs_redraw = true;
		}
		return;
	}

	if (p_event.type == InputEventType::MOUSE_BUTTON) {
		const MouseButton btn = p_event.mouse_button.button_index;
		const bool is_pressed = p_event.is_pressed();
		data->ui.mouse_pos = p_event.mouse_button.position;

		if (is_pressed && data->modal_mode == MODAL_NONE &&
			data->list_scroll.bounds.has_point(data->ui.mouse_pos)) {
			if (ui_scroll_handle_wheel(data->list_scroll, btn, 40.0f)) {
				data->ui.needs_redraw = true;
				return;
			}
		}

		if (btn != MouseButton::LEFT) {
			return;
		}

		if (data->modal_mode != MODAL_NONE) {
			if (is_pressed) {
				bool hit_button = ui_buttons_press(data->modal_buttons, data->ui.mouse_pos);
				if (!hit_button) {
					if (ui_tf_handle_mouse_button(data->modal_primary_field, p_event, data->ui.font, 14)) {
						data->active_field = FIELD_MODAL_PRIMARY;
					}
					else if (data->modal_mode == MODAL_NEW_PROJECT &&
							   ui_tf_handle_mouse_button(data->modal_secondary_field, 
								   p_event, data->ui.font, 14)) {
						data->active_field = FIELD_MODAL_SECONDARY;
					}
					else if (!data->modal_panel_rect.has_point(data->ui.mouse_pos)) {
						_cancel_modal();
						return;
					}
				}
				data->ui.needs_redraw = true;
			}
			else {
				ui_tf_handle_mouse_button(data->modal_primary_field, p_event, data->ui.font, 14);
				ui_tf_handle_mouse_button(data->modal_secondary_field, p_event, data->ui.font, 14);
				void (*to_invoke)() = ui_buttons_release(data->modal_buttons, data->ui.mouse_pos);
				data->ui.needs_redraw = true;
				if (to_invoke) {
					to_invoke();
				}
			}
			return;
		}

		// Normal (non-modal) left click press / release
		if (is_pressed) {
			if (OS::is_stdout_verbose()) {
				Rect2 b0 = data->buttons.is_empty() ? Rect2() : data->buttons[0].rect;
				print_verbose(vformat(
					"[ProjectManager] LMB down pos=(%.1f, %.1f) win=(%d, %d) btn0=(%.1f, %.1f, %.1f, %.1f) search=(%.1f, %.1f, %.1f, %.1f)",
					data->ui.mouse_pos.x, data->ui.mouse_pos.y,
					data->ui.window_size.x, data->ui.window_size.y,
					b0.position.x, b0.position.y, b0.size.x, b0.size.y,
					data->search_field.rect.position.x, data->search_field.rect.position.y,
					data->search_field.rect.size.x, data->search_field.rect.size.y));
			}
			bool hit_btn_group = ui_buttons_press(data->buttons, data->ui.mouse_pos);
			bool hit_side_group = ui_buttons_press(data->sidebar_buttons, data->ui.mouse_pos);
			bool hit_ui = hit_btn_group || hit_side_group;

#ifdef WINDOWS_ENABLED
			{
				const Rect2 b0 = data->buttons.is_empty() ? Rect2() : data->buttons[0].rect;
				const Rect2 q0 = data->sidebar_buttons.is_empty()
					? Rect2()
					: data->sidebar_buttons[data->sidebar_buttons.size() - 1].rect;
				String tmsg = vformat(
					"PM_LMB_DOWN raw=(%.1f,%.1f) pos=(%.1f,%.1f) hit_btn=%d hit_side=%d search_hit=%d btn0=(%.1f,%.1f,%.1f,%.1f) quit=(%.1f,%.1f,%.1f,%.1f) search=(%.1f,%.1f,%.1f,%.1f)",
					p_raw_event.mouse_button.position.x, p_raw_event.mouse_button.position.y,
					data->ui.mouse_pos.x, data->ui.mouse_pos.y,
					(int)hit_btn_group, (int)hit_side_group,
					(int)data->search_field.rect.has_point(data->ui.mouse_pos),
					b0.position.x, b0.position.y, b0.size.x, b0.size.y,
					q0.position.x, q0.position.y, q0.size.x, q0.size.y,
					data->search_field.rect.position.x, data->search_field.rect.position.y,
					data->search_field.rect.size.x, data->search_field.rect.size.y);
				voltaire_win_input_trace_log(tmsg.utf8().get_data());
			}
#endif

			if (!data->search_field.text.is_empty() &&
				data->clear_search_rect.has_point(data->ui.mouse_pos)) {
				data->search_field.text = String();
				rebuild_filtered_list();
				data->active_field = FIELD_SEARCH;
				data->ui.needs_redraw = true;
				return;
			}

			if (ui_tf_handle_mouse_button(data->search_field, p_event, data->ui.font, 14)) {
				data->active_field = FIELD_SEARCH;
				data->ui.needs_redraw = true;
				return;
			}

			if (!hit_ui) {
				data->active_field = FIELD_NONE;
				if (ui_buttons_hit_disabled(data->sidebar_buttons, data->ui.mouse_pos)) {
					data->status_text = "No project selected -- use '+ New Project', 'Import', or 'Scan' first.";
				}
#ifdef WINDOWS_ENABLED
				else if (!data->buttons.is_empty()) {
					const Rect2 b0 = data->buttons[0].rect;
					const Point2i wpos = DisplayServer::is_initialized()
						? DisplayServer::window_get_position(DisplayServerEnums::MAIN_WINDOW_ID)
						: Point2i();
					data->status_text = vformat(
						"Click (%.0f, %.0f) | btn0=(%.0f,%.0f,%.0fx%.0f) | win=%dx%d @ (%d,%d)",
						data->ui.mouse_pos.x, data->ui.mouse_pos.y,
						b0.position.x, b0.position.y, b0.size.x, b0.size.y,
						data->ui.window_size.x, data->ui.window_size.y,
						wpos.x, wpos.y);
				}
#endif
			}

			if (data->list_scroll.bounds.has_point(data->ui.mouse_pos)) {
				for (uint32_t i = 0; i < data->filtered_indices.size(); i++) {
					int pidx = data->filtered_indices[i];
					if (data->projects[pidx].card_rect.has_point(data->ui.mouse_pos)) {
						data->selected_project_idx = pidx;
						rebuild_filtered_list();
						const ProjectEntry& sel = data->projects[pidx];
						bool gen_helper = false;
						if (!sel.missing) {
							gen_helper = _ensure_project_build_script(sel.path, sel.name);
						}
						data->status_text = sel.missing
												? vformat("Selected missing project: %s", sel.path)
												: (gen_helper
													  ? vformat("Selected '%s' (%s) -- generated %s",
															sel.name, sel.path, _primary_build_script_name())
													  : vformat("Selected '%s' (%s)", sel.name, sel.path));
						data->ui.needs_redraw = true;
						if (p_event.mouse_button.double_click && !sel.missing) {
							_edit_selected_project();
						}
						return;
					}
				}
			}

			data->ui.needs_redraw = true;
		}
		else {
			ui_tf_handle_mouse_button(data->search_field, p_event, data->ui.font, 14);
			void (*c0)() = ui_buttons_release(data->buttons, data->ui.mouse_pos);
			void (*c1)() = ui_buttons_release(data->sidebar_buttons, data->ui.mouse_pos);
			void (*to_invoke)() = c1 ? c1 : c0;
#ifdef WINDOWS_ENABLED
			{
				String tmsg = vformat(
					"PM_LMB_UP raw=(%.1f,%.1f) pos=(%.1f,%.1f) invoke=%d",
					p_raw_event.mouse_button.position.x, p_raw_event.mouse_button.position.y,
					data->ui.mouse_pos.x, data->ui.mouse_pos.y,
					to_invoke != nullptr ? 1 : 0);
				voltaire_win_input_trace_log(tmsg.utf8().get_data());
			}
#endif
			data->ui.needs_redraw = true;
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
			data->ui.needs_redraw = true;
			return;
		}

		if (code == Key::ESCAPE) {
			if (data->modal_mode != MODAL_NONE) {
				_cancel_modal();
			}
			else if (data->active_field == FIELD_SEARCH) {
				if (!data->search_field.text.is_empty()) {
					data->search_field.text = String();
					rebuild_filtered_list();
				}
				else {
					data->active_field = FIELD_NONE;
				}
				data->ui.needs_redraw = true;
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
			data->ui.needs_redraw = true;
			return;
		}

		if (code == Key::ENTER || code == Key::KP_ENTER) {
			if (data->modal_mode != MODAL_NONE) {
				_confirm_modal();
			}
			else if (data->active_field == FIELD_SEARCH) {
				data->active_field = FIELD_NONE;
				data->ui.needs_redraw = true;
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
					data->list_scroll.offset = 0.0f;
					rebuild_filtered_list();
				}
				data->modal_error_text = String();
				data->ui.needs_redraw = true;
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
				if (!sel.missing) {
					_ensure_project_build_script(sel.path, sel.name);
				}
			}
			data->ui.needs_redraw = true;
		}
	}
}

void poll()
{
	if (!data) {
		return;
	}

	if (Input::is_initialized()) {
		Input::flush_buffered_events();
	}

	if (!data->pending_open_path.is_empty()) {
		Size2i win_size = data->ui.window_size;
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
			data->ui.needs_redraw = true;
		}
		if (!still_running) {
			int exit_code = _read_build_exit_code(data->build_log_path);
			double secs = (double)(OS::get_ticks_msec() - data->build_start_msec) / 1000.0;
			data->build_pid = 0;
			for (uint32_t i = 0; i < data->sidebar_buttons.size(); i++) {
				if (data->sidebar_buttons[i].on_click == &ProjectManager::_build_selected_project) {
					data->sidebar_buttons[i].label = "Build";
					data->sidebar_buttons[i].active_tab = false;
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
			data->ui.needs_redraw = true;
		}
	}

	if (data->ui.needs_redraw) {
		data->ui.needs_redraw = false;
		process_and_draw();
	}
}

void process_and_draw()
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
	const Ref<Font>& font = data->ui.font;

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
		data->buttons[3].label = DisplayScale::format_toolbar_label();
		data->buttons[3].active_tab = DisplayScale::is_modal_open();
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
		btn.rect = Rect2(btn_x, btn_y, btn_w, btn_h);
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
	data->search_field.rect = Rect2(pad, y, content_w, search_h);
	const bool has_clear = !data->search_field.text.is_empty() && content_w > 64.0f;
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
		data->projects[i].card_rect = Rect2();
	}

	if (workspace_h > 0.0f) {
		ui_split_compute_sidebar(data->layout,
			Rect2(pad, y, content_w, workspace_h), 420.0f, Math::round(180.0f * btn_sc),
			CLAMP(0.28f * btn_sc, 0.22f, 0.42f), 14.0f);
		const Rect2 list_rect = data->layout.primary_rect;
		const Rect2 sidebar_rect = data->layout.sidebar_rect;

		data->list_scroll.bounds = list_rect;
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
				float cy = top_clip + i * (card_h + card_gap) - data->list_scroll.offset;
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
				proj.card_rect = crect;

				const bool is_sel = (pidx == data->selected_project_idx);
				Color cbg = is_sel ? col_card_selected : (proj.hovered ? col_card_hover : col_card);
				Color strip_col =
					proj.missing ? col_warn
								 : (is_sel ? col_accent
										   : (proj.favorite ? Color(0.95f, 0.78f, 0.20f, 1.0f)
															: Color(0.26f, 0.31f, 0.38f, 1.0f)));
				UIDraw::draw_header_banner(ci, crect, cbg, strip_col, 4.0f);

				if (font.is_valid() && draw_h >= 40.0f && card_w > 32.0f) {
					String title = proj.favorite ? (String::utf8("[★] ") + proj.name) : proj.name;
					if (proj.missing) {
						title += "  [Missing]";
					}
					const int ct_fs = CLAMP((int)Math::round(15.0f * dock_sc), 11, 28);
					const int cp_fs = CLAMP((int)Math::round(12.0f * dock_sc), 9, 22);
					font->draw_string(ci, Point2(crect.position.x + 16.0f, cy + card_h * 0.41f), title,
						HORIZONTAL_ALIGNMENT_LEFT, card_w - 28.0f, ct_fs,
						proj.missing ? col_warn : col_text);
					font->draw_string(ci, Point2(crect.position.x + 16.0f, cy + card_h * 0.77f), proj.path,
						HORIZONTAL_ALIGNMENT_LEFT, card_w - 28.0f, cp_fs, col_subtext);
				}
			}

			ui_scroll_draw(data->list_scroll, 
				ci, pad + list_rect.size.x - 8.0f, top_clip, inner_h, total_list_h, col_accent);
		}

		// Right Action Sidebar
		if (data->layout.show_sidebar) {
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
					sbtn.rect = Rect2(sx + 12.0f, sy, sbtn_w, sbtn_h);
					UIDraw::draw_button(ci, font, sbtn, 14);
				}
				else {
					sbtn.rect = Rect2();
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
		data->modal_primary_field.rect = Rect2(mx + 18.0f, cy, inner_w, 34.0f);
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
			data->modal_secondary_field.rect = Rect2(mx + 18.0f, cy, inner_w, 34.0f);
			ui_tf_draw(data->modal_secondary_field, ci, font, data->active_field == FIELD_MODAL_SECONDARY,
				14, col_search_bg, col_accent, modal_field_border);
			cy += 42.0f;
		}
		else {
			data->modal_secondary_field.rect = Rect2();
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
				String folder_slug = data->modal_primary_field.text.strip_edges();
				String preview =
					data->modal_secondary_field.text.strip_edges().path_join(folder_slug);
				font->draw_string(ci, Point2(mx + 18.0f, my + mh - 24.0f), preview,
					HORIZONTAL_ALIGNMENT_LEFT, hint_max_w, 12, col_subtext);
			}
		}

		// Modal Action Buttons (bottom-right)
		float mbtn_x = mx + mw - 18.0f - total_mbtns_w;
		float mbtn_y = my + mh - 16.0f - mbtn_h;
		for (uint32_t i = 0; i < data->modal_buttons.size(); i++) {
			data->modal_buttons[i].rect = Rect2(mbtn_x, mbtn_y, mbtn_w, mbtn_h);
			UIDraw::draw_button(ci, font, data->modal_buttons[i], 13);
			mbtn_x += mbtn_w + mbtn_gap;
		}
	}

	DisplayScale::draw_modal(ci, font, Size2(W, H));

#ifdef WINDOWS_ENABLED
	{
		static Size2i s_last_win;
		static Rect2 s_last_b0;
		const Rect2 b0 = data->buttons.is_empty() ? Rect2() : data->buttons[0].rect;
		if (data->ui.window_size != s_last_win || b0 != s_last_b0) {
			s_last_win = data->ui.window_size;
			s_last_b0 = b0;
			const Rect2 b4 = data->buttons.size() >= 5 ? data->buttons[4].rect : Rect2();
			const Rect2 q0 = data->sidebar_buttons.is_empty()
				? Rect2()
				: data->sidebar_buttons[data->sidebar_buttons.size() - 1].rect;
			const Size2i ds_sz = DisplayServer::is_initialized()
				? DisplayServer::window_get_size(DisplayServerEnums::MAIN_WINDOW_ID)
				: Size2i();
			const Point2i ds_pos = DisplayServer::is_initialized()
				? DisplayServer::window_get_position(DisplayServerEnums::MAIN_WINDOW_ID)
				: Point2i();
			const int rd_w = RD::data ? RD::screen_get_width(DisplayServerEnums::MAIN_WINDOW_ID) : -1;
			const int rd_h = RD::data ? RD::screen_get_height(DisplayServerEnums::MAIN_WINDOW_ID) : -1;
			String tmsg = vformat(
				"PM_DRAW ui_win=(%d,%d) ds_win=(%d,%d) ds_pos=(%d,%d) rd_scr=(%d,%d) logical=(%.1f,%.1f) scale=(%.2f,%.2f) btn0=(%.1f,%.1f,%.1f,%.1f) btn4=(%.1f,%.1f,%.1f,%.1f) quit=(%.1f,%.1f,%.1f,%.1f) search=(%.1f,%.1f,%.1f,%.1f)",
				data->ui.window_size.x, data->ui.window_size.y,
				ds_sz.x, ds_sz.y, ds_pos.x, ds_pos.y, rd_w, rd_h,
				W, H, DisplayScale::get_ui_scale(), btn_sc,
				b0.position.x, b0.position.y, b0.size.x, b0.size.y,
				b4.position.x, b4.position.y, b4.size.x, b4.size.y,
				q0.position.x, q0.position.y, q0.size.x, q0.size.y,
				data->search_field.rect.position.x, data->search_field.rect.position.y,
				data->search_field.rect.size.x, data->search_field.rect.size.y);
			voltaire_win_input_trace_log(tmsg.utf8().get_data());
		}
	}
#endif
}

void finalize()
{
	if (!data) {
		return;
	}
	ui_ctx_teardown(data->ui, &ProjectManager::handle_input_event);
	memdelete(data);
	data = nullptr;
	_initialized = false;
}

void _new_project()
{
	if (!data) {
		return;
	}
	data->modal_mode = MODAL_NEW_PROJECT;
	data->modal_primary_field.text = "New Voltaire Project";
	data->modal_secondary_field.text = _get_default_projects_dir();
	data->modal_error_text = String();
	data->active_field = FIELD_MODAL_PRIMARY;
	data->modal_buttons.clear();
	ui_buttons_add(data->modal_buttons, "Cancel", &ProjectManager::_cancel_modal);
	ui_buttons_add(data->modal_buttons, "Create", &ProjectManager::_confirm_modal);
	ui_buttons_add(data->modal_buttons, 
		"Create & Edit", &ProjectManager::_confirm_modal_and_edit, nullptr, true);
	data->ui.needs_redraw = true;
}

void _import_project()
{
	if (!data) {
		return;
	}
	data->modal_mode = MODAL_IMPORT_PROJECT;
	data->modal_primary_field.text = _get_default_projects_dir();
	data->modal_secondary_field.text = String();
	data->modal_error_text = String();
	data->active_field = FIELD_MODAL_PRIMARY;
	data->modal_buttons.clear();
	ui_buttons_add(data->modal_buttons, "Cancel", &ProjectManager::_cancel_modal);
	ui_buttons_add(data->modal_buttons, "Import", &ProjectManager::_confirm_modal, nullptr, true);
	data->ui.needs_redraw = true;
}

void _scan_projects()
{
	if (!data) {
		return;
	}
	data->modal_mode = MODAL_SCAN_PROJECTS;
	data->modal_primary_field.text = _get_default_projects_dir();
	data->modal_secondary_field.text = String();
	data->modal_error_text = String();
	data->active_field = FIELD_MODAL_PRIMARY;
	data->modal_buttons.clear();
	ui_buttons_add(data->modal_buttons, "Cancel", &ProjectManager::_cancel_modal);
	ui_buttons_add(data->modal_buttons, "Scan Folder", &ProjectManager::_confirm_modal, nullptr, true);
	data->ui.needs_redraw = true;
}

void _open_display_scale_modal()
{
	if (!data) {
		return;
	}
	data->modal_mode = MODAL_NONE;
	data->active_field = FIELD_NONE;
	DisplayScale::set_modal_open(!DisplayScale::is_modal_open());
	data->ui.needs_redraw = true;
}

void _open_donate_page()
{
	Error err = OS::shell_open("https://ko-fi.com/bendyland");
	if (data) {
		data->status_text = (err == OK) ? "Opened support page in browser."
										: "Support URL: https://ko-fi.com/bendyland";
		data->ui.needs_redraw = true;
	}
}

void _edit_selected_project()
{
	if (!_has_valid_selected_project()) {
		return;
	}
	const ProjectEntry& proj = data->projects[data->selected_project_idx];
	_ensure_project_build_script(proj.path, proj.name);
	data->pending_open_path = proj.path;
	data->pending_open_name = proj.name;
	data->pending_open_play = false;
}

void _run_selected_project()
{
	if (!_has_valid_selected_project()) {
		return;
	}
	if (data->build_pid != 0) {
		data->status_text = vformat("Build in progress -- wait for %s to finish before running.", _primary_build_script_name());
		data->ui.needs_redraw = true;
		return;
	}
	const ProjectEntry& proj = data->projects[data->selected_project_idx];
	_ensure_project_build_script(proj.path, proj.name);
	data->pending_open_path = proj.path;
	data->pending_open_name = proj.name;
	data->pending_open_play = true;
}

void _build_selected_project()
{
	if (!_can_build_selected_project()) {
		return;
	}
	const ProjectEntry& proj = data->projects[data->selected_project_idx];
	String err_msg;
	ProcessID pid = 0;
	String log_path;
	if (!_start_project_build_process(
			proj.path, proj.name, &pid, &log_path, &err_msg)) {
		data->status_text = "Build error: " + err_msg;
		data->ui.needs_redraw = true;
		return;
	}
	data->build_pid = pid;
	data->build_project_name = proj.name;
	data->build_log_path = log_path;
	data->build_log_offset = 0;
	data->build_start_msec = OS::get_ticks_msec();
	data->status_text = vformat("Building '%s' via %s ...", data->build_project_name, _primary_build_script_name());
	for (uint32_t i = 0; i < data->sidebar_buttons.size(); i++) {
		if (data->sidebar_buttons[i].on_click == &ProjectManager::_build_selected_project) {
			data->sidebar_buttons[i].label = "Building...";
			data->sidebar_buttons[i].active_tab = true;
		}
	}
	data->ui.needs_redraw = true;
}

void _open_selected_folder()
{
	if (!_has_valid_selected_project()) {
		return;
	}
	const ProjectEntry& proj = data->projects[data->selected_project_idx];
	_ensure_project_build_script(proj.path, proj.name);
	Error err = OS::shell_show_in_file_manager(proj.path, true);
	data->status_text = (err == OK) ? vformat("Opened folder: %s", proj.path)
									: vformat("Could not open folder: %s", proj.path);
	data->ui.needs_redraw = true;
}

void _toggle_favorite_selected()
{
	if (!_has_any_selected_project()) {
		return;
	}
	ProjectEntry& proj = data->projects[data->selected_project_idx];
	proj.favorite = !proj.favorite;
	String target_path = proj.path;
	save_projects();
	rebuild_filtered_list();
	for (uint32_t i = 0; i < data->projects.size(); i++) {
		if (data->projects[i].path == target_path) {
			data->selected_project_idx = (int)i;
			break;
		}
	}
	data->status_text = proj.favorite ? vformat("Pinned '%s' to favorites.", proj.name)
									  : vformat("Unpinned '%s' from favorites.", proj.name);
	data->ui.needs_redraw = true;
}

void _remove_selected_project()
{
	if (!_has_any_selected_project()) {
		return;
	}
	String removed_name = data->projects[data->selected_project_idx].name;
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
	data->ui.needs_redraw = true;
}

void _quit_manager()
{
	::s_quit_requested = true;
}

void _cancel_modal()
{
	if (!data) {
		return;
	}
	data->modal_mode = MODAL_NONE;
	data->active_field = FIELD_NONE;
	data->modal_error_text = String();
	data->modal_buttons.clear();
	data->ui.needs_redraw = true;
}

void _confirm_modal_and_edit()
{
	if (!data) {
		return;
	}
	_confirm_modal();
	if (data && data->modal_mode == MODAL_NONE && _has_valid_selected_project()) {
		_edit_selected_project();
	}
}

void _confirm_modal()
{
	if (!data) {
		return;
	}

	auto register_project_dir = [&](const String& p_dir) -> int {
		String clean = p_dir.simplify_path();
		for (uint32_t i = 0; i < data->projects.size(); i++) {
			if (data->projects[i].path == clean) {
				VoltaireProjectFile proj_data;
				if (_read_voltaire_project(clean, &proj_data)) {
					data->projects[i].missing = false;
					data->projects[i].name = String::utf8(proj_data.config.project_name);
				}
				else {
					data->projects[i].missing = true;
					data->projects[i].name = clean.get_file();
				}
				return (int)i;
			}
		}
		ProjectEntry entry;
		entry.path = clean;
		VoltaireProjectFile proj_data;
		if (_read_voltaire_project(entry.path, &proj_data)) {
			entry.missing = false;
			entry.name = String::utf8(proj_data.config.project_name);
		}
		else {
			entry.missing = true;
			entry.name = entry.path.get_file();
		}
		data->projects.push_back(entry);
		return (int)data->projects.size() - 1;
	};

	if (data->modal_mode == MODAL_NEW_PROJECT) {
		String proj_name = data->modal_primary_field.text.strip_edges();
		String parent_dir = data->modal_secondary_field.text.strip_edges().simplify_path();
		if (proj_name.is_empty()) {
			data->modal_error_text = "Project name cannot be empty.";
			data->ui.needs_redraw = true;
			return;
		}
		if (parent_dir.is_empty()) {
			data->modal_error_text = "Parent directory cannot be empty.";
			data->ui.needs_redraw = true;
			return;
		}
		String target_dir = parent_dir.path_join(proj_name);
		String proj_file = target_dir.path_join("project.vltr");
		if (FileAccess::exists(proj_file)) {
			data->modal_error_text = "A project already exists at that path.";
			data->ui.needs_redraw = true;
			return;
		}
		Error dir_err = DirAccess::make_dir_recursive_absolute(target_dir);
		if (dir_err != OK && !DirAccess::dir_exists_absolute(target_dir)) {
			data->modal_error_text = "Failed to create project directory.";
			data->ui.needs_redraw = true;
			return;
		}
		Ref<FileAccess> fa = FileAccess::open(proj_file, FileAccess::WRITE);
		if (fa.is_null()) {
			data->modal_error_text = "Failed to write project.vltr.";
			data->ui.needs_redraw = true;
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
		String raw_path = data->modal_primary_field.text.strip_edges().simplify_path();
		if (raw_path.is_empty() || !_read_voltaire_project(raw_path, &tmp)) {
			data->modal_error_text = "Invalid or missing project.vltr in directory.";
			data->ui.needs_redraw = true;
			return;
		}
		int idx = register_project_dir(raw_path);
		_ensure_project_build_script(raw_path, data->projects[idx].name);
		save_projects();
		rebuild_filtered_list();
		data->selected_project_idx = idx;
		rebuild_filtered_list();
		data->status_text = vformat("Imported project '%s'.", data->projects[idx].name);
		_cancel_modal();
		return;
	}

	if (data->modal_mode == MODAL_SCAN_PROJECTS) {
		String scan_dir = data->modal_primary_field.text.strip_edges().simplify_path();
		if (scan_dir.is_empty() || !DirAccess::dir_exists_absolute(scan_dir)) {
			data->modal_error_text = "Directory does not exist.";
			data->ui.needs_redraw = true;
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

bool _read_voltaire_project(const String& p_dir, VoltaireProjectFile* r_out)
{
	String file_path = p_dir.path_join("project.vltr");
	Ref<FileAccess> fa = FileAccess::open(file_path, FileAccess::READ);
	if (fa.is_null() || fa->get_length() < (int64_t)sizeof(VoltaireProjectFile)) {
		return false;
	}
	fa->get_buffer((uint8_t*)r_out, sizeof(VoltaireProjectFile));
	return vltr_project_valid(r_out);
}
} // namespace ProjectManager

// ---------------------------------------------------------------------------
// EditorUI: State & Declarations
// ---------------------------------------------------------------------------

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
		VIEW_IMAGE = 3,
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

	/* Lightweight 2D editor scene entity state for .vscn scenes and runtime simulation. */
	struct SceneEntity
	{
		String name;
		String type = "Node2D";
		Vector2 position;
		Size2 size = Size2(96.0f, 64.0f);
		Color color = Color(0.0f, 0.75f, 0.95f, 1.0f);
		Vector2 sim_pos;
		Vector2 sim_vel = Vector2(140.0f, 95.0f);
		Rect2 tree_row_rect;
		bool hovered = false;
		String texture_path;
		Ref<Texture2D> texture;
		String script_path;
	};
	inline SceneEntity make_scene_entity()
	{
		return SceneEntity{};
	}

	/* FileSystem dock row entry (file or directory). */
	struct FileEntry
	{
		String name;
		String path;
		bool is_dir = false;
		Rect2 rect;
		bool hovered = false;
	};

	/* Clickable color palette swatch in the Inspector dock. */
	struct ColorSwatch
	{
		Color color;
		Rect2 rect;
		bool hovered = false;
	};

	/* Live C++ preview SceneTree hierarchy row state. */
	struct CppNodeEntry
	{
		Node* node = nullptr;
		String display_name;
		String type_label;
		int depth = 0;
		Color badge_color;
		Rect2 row_rect;
		Rect2 arrow_rect;
		bool hovered = false;
		bool has_children = false;
	};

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
		const String& p_project_name, bool p_start_playing);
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
	void _switch_view_image();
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
	void _new_image_file();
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
} // namespace EditorUI

// ---------------------------------------------------------------------------
// EditorUI: Scene Tree & Inspector
// ---------------------------------------------------------------------------

namespace
{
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
				if (_is_native_module_source_name(low) || low.ends_with(".h") ||
					low.ends_with(".hh") || low.ends_with(".hpp")) {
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
	if (MeshInstance3D* mi = node_as_mesh_instance_3d(p_node)) {
		Ref<Material> mat = mi->get_material_override();
		if (mat.is_null() && mi->get_surface_override_material_count() > 0) {
			mat = mi->get_surface_override_material(0);
		}
		if (mat.is_null() && mi->get_mesh().is_valid() && mi->get_mesh()->get_surface_count() > 0) {
			mat = mi->get_mesh()->surface_get_material(0);
		}
		if (StandardMaterial3D* sm = (mat.is_valid() && mat->is_standard_material_3d()) ? mat.ptr() : nullptr) {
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
	if (Light3D* lt = node_as_light_3d(p_node)) {
		lt->set_color(p_col);
	}
	if (MeshInstance3D* mi = node_as_mesh_instance_3d(p_node)) {
		Ref<StandardMaterial3D> dup;
		dup.instantiate();
		Ref<Material> cur = mi->get_material_override();
		if (StandardMaterial3D* sm = (cur.is_valid() && cur->is_standard_material_3d()) ? cur.ptr() : nullptr) {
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
	if (Camera3D* cam = node_as_camera_3d(p_node)) {
		(void)cam;
		r_type = "Camera3D";
		r_col = Color(0.96f, 0.82f, 0.26f, 1.0f);
		return;
	}
	if (Light3D* lt = node_as_light_3d(p_node)) {
		RSE::LightType ltype = lt->get_light_type();
		r_type = (ltype == RSE::LIGHT_DIRECTIONAL)
					 ? "DirectionalLight3D"
					 : ((ltype == RSE::LIGHT_OMNI) ? "OmniLight3D" : "SpotLight3D");
		r_col = lt->get_color();
		r_col.a = 1.0f;
		return;
	}
	if (node_as_world_environment(p_node)) {
		r_type = "WorldEnvironment";
		r_col = Color(0.38f, 0.76f, 0.98f, 1.0f);
		return;
	}
	if (PhysicsBody3D* pb3 = node_as_physics_body_3d(p_node)) {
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
	if (MeshInstance3D* mi = node_as_mesh_instance_3d(p_node)) {
		r_type = "MeshInstance3D";
		r_col = Color(0.92f, 0.48f, 0.52f, 1.0f);
		_extract_node3d_material_color(mi, r_col);
		return;
	}
	if (node_as_collision_shape_3d(p_node)) {
		r_type = "CollisionShape3D";
		r_col = Color(0.26f, 0.82f, 0.76f, 1.0f);
		return;
	}
	if (Node3D* n3 = node_as_node_3d(p_node)) {
		r_type = "Node3D";
		r_col = Color(0.90f, 0.44f, 0.54f, 1.0f);
		_extract_node3d_material_color(n3, r_col);
		return;
	}
	if (Sprite2D* sp = node_as_sprite_2d(p_node)) {
		r_type = "Sprite2D";
		Color sm = sp->get_self_modulate();
		r_col = (sm == Color(1, 1, 1, 1)) ? Color(0.20f, 0.82f, 0.98f, 1.0f) : Color(sm.r, sm.g, sm.b, 1.0f);
		return;
	}
	if (PhysicsBody2D* pb2 = node_as_physics_body_2d(p_node)) {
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
	if (node_as_collision_shape_2d(p_node)) {
		r_type = "CollisionShape2D";
		r_col = Color(0.24f, 0.82f, 0.76f, 1.0f);
		return;
	}
	if (Node2D* n2 = node_as_node_2d(p_node)) {
		r_type = "Node2D";
		Color sm = n2->get_self_modulate();
		r_col = (sm == Color(1, 1, 1, 1)) ? Color(0.36f, 0.74f, 0.98f, 1.0f) : Color(sm.r, sm.g, sm.b, 1.0f);
		return;
	}
	if (node_as_control(p_node)) {
		r_type = "Control";
		r_col = Color(0.36f, 0.88f, 0.56f, 1.0f);
		return;
	}
	if (node_as_timer(p_node)) {
		r_type = "Timer";
		r_col = Color(0.86f, 0.74f, 0.38f, 1.0f);
		return;
	}
}
} // namespace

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

	r_out.push_back(
		{p_node, disp_name, type_lbl, p_depth, badge_col, Rect2(), Rect2(), false, has_kids});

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
			if (_cpp_node_rel_path(data->cpp_nodes[i].node, root) == data->selected_cpp_path) {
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
			_cpp_node_rel_path(data->cpp_nodes[data->selected_cpp_idx].node, root);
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
	if (CanvasItem* ci = node_as_canvas_item(p_node)) {
		ci->queue_redraw();
		if (p_node != p_root) {
			r_has_2d = true;
		}
	}
	if (Camera3D* cam = node_as_camera_3d(p_node)) {
		r_has_3d = true;
		if (!r_game_cam || cam->is_current()) {
			r_game_cam = cam;
		}
	}
	if (node_as_light_3d(p_node)) {
		r_has_3d = true;
		r_has_light3d = true;
	}
	if (node_as_world_environment(p_node)) {
		r_has_3d = true;
		r_has_env3d = true;
	}
	if (MeshInstance3D* mi = node_as_mesh_instance_3d(p_node)) {
		if (mi->get_mesh().is_valid()) {
			r_has_3d = true;
		}
	}
	if (p_seed_expanded && p_node != p_root) {
		// Expand container nodes by default; keep composite PhysicsBody2D/3D collapsed for a clean hierarchy
		if (!node_as_physics_body_3d(p_node) && !node_as_physics_body_2d(p_node)) {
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

bool EditorUI::_can_modify_selected_node()
{
	if (!data) {
		return false;
	}
	if (data->cpp_preview_active) {
		return data->selected_cpp_idx >= 0 &&
			   data->selected_cpp_idx < (int)data->cpp_nodes.size() &&
			   data->cpp_nodes[data->selected_cpp_idx].node != nullptr;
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
	data->ui.needs_redraw = true;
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
					ent.name = parts[0];
					ent.type = parts[1];
					ent.position = Vector2(parts[2].to_float(), parts[3].to_float());
					ent.size =
						Size2(MAX(8.0f, parts[4].to_float()), MAX(8.0f, parts[5].to_float()));
					ent.color =
						Color(parts[6].to_float(), parts[7].to_float(), parts[8].to_float(), 1.0f);
					ent.sim_vel = Vector2(130.0f + 25.0f * (data->entities.size() % 3),
						95.0f + 20.0f * (data->entities.size() % 2));
					if (parts.size() >= 10 && !parts[9].strip_edges().is_empty()) {
						ent.texture_path = parts[9].strip_edges();
						ent.texture = _load_editor_entity_texture(data->project_path, ent.texture_path);
					}
					if (parts.size() >= 11 && !parts[10].strip_edges().is_empty()) {
						ent.script_path = parts[10].strip_edges();
					}
					data->entities.push_back(ent);
				}
			}
		}
	}

	if (data->entities.is_empty()) {
		SceneEntity root = make_scene_entity();
		root.name = "MainScene";
		root.type = "Node2D";
		root.position = Vector2(0.0f, 0.0f);
		root.size = Size2(48.0f, 48.0f);
		root.color = Color(0.55f, 0.65f, 0.78f, 1.0f);
		data->entities.push_back(root);

		SceneEntity player = make_scene_entity();
		player.name = "Player";
		player.type = "Sprite2D";
		player.position = Vector2(220.0f, 180.0f);
		player.size = Size2(96.0f, 96.0f);
		player.color = Color(0.0f, 0.75f, 0.95f, 1.0f);
		player.sim_vel = Vector2(170.0f, 125.0f);
		data->entities.push_back(player);

		SceneEntity platform = make_scene_entity();
		platform.name = "GroundPlatform";
		platform.type = "StaticBody2D";
		platform.position = Vector2(160.0f, 380.0f);
		platform.size = Size2(360.0f, 44.0f);
		platform.color = Color(0.22f, 0.78f, 0.55f, 1.0f);
		platform.sim_vel = Vector2(-95.0f, 65.0f);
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
			e.name.replace("|", "_"), e.type.replace("|", "_"),
			e.position.x, e.position.y, e.size.x, e.size.y,
			e.color.r, e.color.g, e.color.b);
		if (!e.texture_path.is_empty() || !e.script_path.is_empty()) {
			base += "|" + e.texture_path.replace("|", "_") + "|" + e.script_path.replace("|", "_");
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
	data->ui.needs_redraw = true;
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

// ---------------------------------------------------------------------------
// EditorUI: C++ Source Writeback
// ---------------------------------------------------------------------------

namespace
{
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
		if ((low.ends_with(".cc") || low.ends_with(".cpp") || low.ends_with(".cxx") ||
				low.ends_with(".h") || low.ends_with(".hh") || low.ends_with(".hpp")) &&
			FileAccess::exists(p_open_file_path)) {
			r_files.push_back(p_open_file_path);
		}
	}
	String primary_game_cc = p_project_dir.path_join("game.cc");
	if (FileAccess::exists(primary_game_cc) && !r_files.has(primary_game_cc)) {
		r_files.push_back(primary_game_cc);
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
				if (_is_native_module_source_name(low) || low.ends_with(".h") ||
					low.ends_with(".hh") || low.ends_with(".hpp")) {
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
		d->ui.needs_redraw = true;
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
	bool is_3d = (node_as_node_3d(p_node) != nullptr);
	Vector3 loc_pos;
	if (Node3D* n3 = node_as_node_3d(p_node)) {
		loc_pos = n3->get_position();
	} else if (Node2D* n2 = node_as_node_2d(p_node)) {
		loc_pos = Vector3(n2->get_position().x, n2->get_position().y, 0.0f);
	}
	String mod_file;
	int mod_line = 0;
	if (_sync_cpp_node_color_in_project(data->project_path, data->open_file_path, raw_nm, is_3d,
			loc_pos, p_old_col, p_new_col, &mod_file, &mod_line)) {
		_apply_editor_cpp_sync_ui_feedback(raw_nm, mod_file, mod_line);
	}
}

// ---------------------------------------------------------------------------
// EditorUI: 2D/3D Viewport & Gizmos
// ---------------------------------------------------------------------------

namespace
{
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
	if (MeshInstance3D* mi = node_as_mesh_instance_3d(p_node)) {
		if (mi->is_visible_in_tree() && mi->get_mesh().is_valid()) {
			AABB world_box = mi->get_global_transform().xform(mi->get_mesh()->get_aabb());
			if (!r_found) {
				r_aabb = world_box;
				r_found = true;
			} else {
				r_aabb.merge_with(world_box);
			}
		}
	} else if (CollisionShape3D* cs = node_as_collision_shape_3d(p_node)) {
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
	Node3D* n3 = node_as_node_3d(p_node);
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
	if (Control* ctrl = node_as_control(p_node)) {
		r_rect = ctrl->get_global_rect();
		if (r_rect.size.x < 8.0f || r_rect.size.y < 8.0f) {
			r_rect.size = Size2(MAX(24.0f, r_rect.size.x), MAX(24.0f, r_rect.size.y));
		}
		return true;
	}
	Node2D* n2 = node_as_node_2d(p_node);
	if (!n2) {
		return false;
	}
	Point2 gp = n2->get_global_position();
	if (Sprite2D* sp = node_as_sprite_2d(n2)) {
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
		if (CollisionShape2D* cs2 = node_as_collision_shape_2d(ch)) {
			if (cs2->get_shape().is_valid()) {
				Rect2 sr = cs2->get_shape()->get_rect();
				sr.position += cs2->get_global_position();
				merged = has_sub ? merged.merge(sr) : sr;
				has_sub = true;
			}
		} else if (Sprite2D* sp2 = node_as_sprite_2d(ch)) {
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
	if (MeshInstance3D* mi = node_as_mesh_instance_3d(p_node)) {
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
	if (PhysicsBody3D* pb = node_as_physics_body_3d(p_node)) {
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
} // namespace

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

	if (data->ui.viewport_rid.is_valid()) {
		Renderer::viewport_set_parent_viewport(data->ui.viewport_rid, RID());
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
		root->activate_offscreen_preview(target_sz, data->ui.viewport_rid);
	}
	root->set_scaling_3d_scale(DisplayScale::get_game_3d_scale());
	root->set_msaa_3d(data->view_mode == VIEW_3D ? Viewport::MSAA_2X : Viewport::MSAA_DISABLED);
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
	root->activate_offscreen_preview(init_sz, data->ui.viewport_rid);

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
		znear = CLAMP((float)data->game_cam_3d->get_near(), 0.05f, 0.30f);
		zfar = MAX(650.0f, (float)data->game_cam_3d->get_far());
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
			_cpp_node_rel_path(data->cpp_nodes[1].node, root);
	}
	data->preview_settle_frames = 3;
	data->ui.needs_redraw = true;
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
	editor_img_hide_overlays();
	if (editor_img_is_dirty()) {
		String saved_img, img_msg;
		bool created_new = false;
		if (editor_img_save(data->project_path, editor_fs_get_current_subdir(), saved_img, created_new, img_msg)) {
			if (created_new) {
				scan_project_files();
			}
			add_log(img_msg);
		}
	}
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
		if (data->ui.viewport_rid.is_valid()) {
			Renderer::viewport_attach_to_screen(
				data->ui.viewport_rid, Rect2(), DisplayServerEnums::INVALID_WINDOW_ID);
			Renderer::viewport_set_active(data->ui.viewport_rid, false);
		}

		Size2i run_size = data->ui.window_size;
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
					Point2 center = e.position + e.size * 0.5f;
					String tname = e.type;
					if (tname == "StaticBody2D" || tname == "RigidBody2D") {
						PhysicsBody2D* b = memnew(PhysicsBody2D(
							tname == "RigidBody2D" ? PhysicsBody2D::MODE_RIGID : PhysicsBody2D::MODE_STATIC));
						b->set_name(e.name);
						b->set_position(center);
						CollisionShape2D* cs = memnew(CollisionShape2D);
						Ref<Shape2D> sh = memnew(Shape2D(Shape2D::SHAPE_RECTANGLE));
						sh->set_size(e.size);
						cs->set_shape(sh);
						b->add_child(cs);
						b->set_custom_draw_size(e.size);
						b->set_self_modulate(e.color);
						b->draw_callback = &_draw_fallback_editor_entity_node;
						container->add_child(b);
						b->queue_redraw();
					} else {
						Node2D* n = memnew(Node2D);
						n->set_name(e.name);
						n->set_position(center);
						n->set_custom_draw_size(e.size);
						n->set_self_modulate(e.color);
						n->draw_callback = &_draw_fallback_editor_entity_node;
						n->set_script_source(vformat("velocity %.1f %.1f\nbounce_bounds 32 32 %d %d\n",
							e.sim_vel.x, e.sim_vel.y,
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

	if (data->ui.viewport_rid.is_valid()) {
		ui_ctx_sync_window_size(data->ui);
		Renderer::viewport_set_size(data->ui.viewport_rid, data->ui.window_size.x, data->ui.window_size.y);
		Renderer::viewport_set_active(data->ui.viewport_rid, true);
		Renderer::viewport_attach_to_screen(data->ui.viewport_rid,
			Rect2(0, 0, data->ui.window_size.x, data->ui.window_size.y),
			DisplayServerEnums::MAIN_WINDOW_ID);
	}
	if (DisplayServer::is_initialized()) {
		DisplayServer::window_set_title(
			data->project_name + " - Voltaire Editor", DisplayServerEnums::MAIN_WINDOW_ID);
	}
	refresh_cpp_preview(false);
	add_log("Stopped live game session.");
	data->ui.needs_redraw = true;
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
		Node* cn = d->cpp_nodes[i].node;
		if (!node_as_node_3d(cn)) {
			continue;
		}
		if (d->cpp_nodes[i].depth == 0 && cn->get_child_count(false) > 3 &&
			!node_as_mesh_instance_3d(cn) && !node_as_physics_body_3d(cn)) {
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
		d->selected_cpp_path = _cpp_node_rel_path(d->cpp_nodes[best_idx].node, root);
	}
}

// ---------------------------------------------------------------------------
// EditorUI: Editor Lifecycle, Workspace Rendering & Actions
// ---------------------------------------------------------------------------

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
	editor_img_reset();

	ui_ctx_initialize(data->ui, p_viewport_rid, p_size, Size2i(DEFAULT_WINDOW_WIDTH, DEFAULT_WINDOW_HEIGHT),
		&EditorUI::handle_input_event);

	data->inspector_name_field.placeholder = "Node";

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
	ui_buttons_add(data->top_buttons, "Image", &EditorUI::_switch_view_image);

	// Dock & viewport utility buttons: [0]=+ Node, [1]=+ Script, [2]=Refresh, [3]=Reset View,
	// [4]=Clear Output, [5]=Focus Node, [6]=Cam Mode, [7]=Reload C++, [8]=+ PNG
	ui_buttons_add(data->dock_buttons, "+ Node", &EditorUI::_add_node);
	ui_buttons_add(data->dock_buttons, "+ Lua", &EditorUI::_new_script_file);
	ui_buttons_add(data->dock_buttons, "Refresh", &EditorUI::_refresh_files);
	ui_buttons_add(data->dock_buttons, "Reset View", &EditorUI::_reset_camera_view);
	ui_buttons_add(data->dock_buttons, "Clear", &EditorUI::_clear_output);
	ui_buttons_add(data->dock_buttons, "Focus", &EditorUI::_focus_selected_node, &EditorUI::_can_modify_selected_node);
	ui_buttons_add(data->dock_buttons, "Cam: Free", &EditorUI::_toggle_preview_camera_mode);
	ui_buttons_add(data->dock_buttons, "Reload", &EditorUI::_reload_cpp_preview);
	ui_buttons_add(data->dock_buttons, "+ PNG", &EditorUI::_new_image_file);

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

	data->ps_name_field.placeholder = "Project Name";
	data->ps_main_scene_field.placeholder = "res://main.vscn";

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
	data->swatches.push_back({Color(0.0f, 0.75f, 0.95f, 1.0f), Rect2(), false});
	data->swatches.push_back({Color(0.95f, 0.40f, 0.42f, 1.0f), Rect2(), false});
	data->swatches.push_back({Color(0.95f, 0.75f, 0.22f, 1.0f), Rect2(), false});
	data->swatches.push_back({Color(0.22f, 0.80f, 0.55f, 1.0f), Rect2(), false});
	data->swatches.push_back({Color(0.68f, 0.48f, 0.96f, 1.0f), Rect2(), false});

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
		if (!data->files[i].is_dir) {
			String fn = data->files[i].name.to_lower();
			if (fn.ends_with(".lua") || fn.ends_with(".vscript") || _is_native_module_source_name(fn) || fn.ends_with(".gd")) {
				open_text_file(data->files[i].path);
				break;
			}
		}
	}

	add_log(vformat("Opened project '%s' (%s)", data->project_name, data->project_path));
	if (generated_build_helper) {
		add_log(String("Generated helper script: res://") + _primary_build_script_name());
	}
	if (generated_starter_cpp) {
		add_log(vformat("Generated starter module: res://game.cc (compile with %s)",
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
	data->ui.needs_redraw = false;
	if (!data->live_scenetree_active) {
		process_and_draw();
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
	const Point2 prev_mouse = data->ui.mouse_pos;
	Vector2 motion_delta;
	if (p_event.type == InputEventType::MOUSE_MOTION) {
		data->ui.mouse_pos = p_event.mouse_motion.position;
		motion_delta = (p_event.mouse_motion.relative.length_squared() > 0.0f)
			? p_event.mouse_motion.relative
			: (p_event.mouse_motion.position - prev_mouse);
	} else if (p_event.type == InputEventType::MOUSE_BUTTON) {
		data->ui.mouse_pos = p_event.mouse_button.position;
	}

	if (!data->playing && DisplayScale::is_modal_open()) {
		bool scales_changed = false;
		if (DisplayScale::handle_modal_input(
				p_event, data->ui.mouse_pos, ui_ctx_logical_size(data->ui), scales_changed)) {
			if (scales_changed) {
				ui_ctx_sync_window_size(data->ui);
				data->preview_settle_frames = 2;
			}
			data->ui.needs_redraw = true;
			return;
		}
	}

	if (p_event.type == InputEventType::MOUSE_MOTION) {
		Vector2 delta = motion_delta;

		if (data->playing) {
			if (ui_buttons_update_hover(data->runtime_buttons, data->ui.mouse_pos)) {
				data->ui.needs_redraw = true;
			}
			return;
		}

		if (data->show_project_settings) {
			if (data->ps_name_field.mouse_selecting) {
				if (ui_tf_handle_mouse_motion(data->ps_name_field, p_event, data->ui.font, 13)) {
					data->ui.needs_redraw = true;
				}
				return;
			}
			if (data->ps_main_scene_field.mouse_selecting) {
				if (ui_tf_handle_mouse_motion(data->ps_main_scene_field, p_event, data->ui.font, 13)) {
					data->ui.needs_redraw = true;
				}
				return;
			}
			if (ui_buttons_update_hover(data->ps_buttons, data->ui.mouse_pos)) {
				data->ui.needs_redraw = true;
			}
			return;
		}

		if (data->inspector_name_field.mouse_selecting) {
			if (ui_tf_handle_mouse_motion(data->inspector_name_field, p_event, data->ui.font, 13)) {
				data->ui.needs_redraw = true;
			}
			return;
		}

		if (data->view_mode == VIEW_IMAGE) {
			if (editor_img_handle_mouse_motion(p_event, delta, data->center_viewport_rect,
					data->layout.right_rect, data->layout.show_right)) {
				data->ui.needs_redraw = true;
			}
		}

		if (editor_script_is_dragging()) {
			if (editor_script_handle_mouse_motion(p_event, data->ui.font,
					data->center_viewport_rect, DisplayScale::script_gutter_width(),
					DisplayScale::script_line_height(), data->script_lines,
					data->script_scroll_line, data->caret_line)) {
				data->ui.needs_redraw = true;
			}
			return;
		}

		if (data->dragging_cpp_node_2d && data->cpp_preview_active && _can_modify_selected_node()) {
			const float z = MAX(0.15f, data->zoom_2d);
			Vector2 vp_origin =
				data->center_viewport_rect.position + Vector2(20.0f, 36.0f) + data->pan_2d;
			Node* sel_n = data->cpp_nodes[data->selected_cpp_idx].node;
			if (Node2D* n2 = node_as_node_2d(sel_n)) {
				Point2 new_gp = ((data->ui.mouse_pos - vp_origin - data->drag_cpp_offset_2d) / z).round();
				n2->set_global_position(new_gp);
				n2->queue_redraw();
				data->ui.needs_redraw = true;
			}
			return;
		}

		if (data->dragging_node_2d && !data->cpp_preview_active && _can_modify_selected_node()) {
			const float z = MAX(0.15f, data->zoom_2d);
			Vector2 vp_origin =
				data->center_viewport_rect.position + Vector2(20.0f, 36.0f) + data->pan_2d;
			SceneEntity& ent = data->entities[data->selected_entity_idx];
			ent.position =
				((data->ui.mouse_pos - vp_origin - data->drag_node_offset) / z).round();
			data->scene_dirty = true;
			data->ui.needs_redraw = true;
			return;
		}

		if (data->panning_viewport) {
			if (data->vp_pick_pending_3d &&
				data->ui.mouse_pos.distance_to(data->vp_press_pos_3d) > 3.5f) {
				data->vp_dragged_3d = true;
			}
			if (data->view_mode == VIEW_2D) {
				data->pan_2d += delta;
				data->ui.needs_redraw = true;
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
				data->ui.needs_redraw = true;
			}
			return;
		}

		bool changed = false;
		changed |= ui_buttons_update_hover(data->top_buttons, data->ui.mouse_pos);
		changed |= ui_buttons_update_hover(data->dock_buttons, data->ui.mouse_pos);
		changed |= ui_buttons_update_hover(data->inspector_buttons, data->ui.mouse_pos);

		for (uint32_t i = 0; i < data->swatches.size(); i++) {
			bool h = data->swatches[i].rect.has_point(data->ui.mouse_pos);
			if (data->swatches[i].hovered != h) {
				data->swatches[i].hovered = h;
				changed = true;
			}
		}
		if (data->cpp_preview_active) {
			for (uint32_t i = 0; i < data->cpp_nodes.size(); i++) {
				bool h = data->cpp_nodes[i].row_rect.has_point(data->ui.mouse_pos);
				if (data->cpp_nodes[i].hovered != h) {
					data->cpp_nodes[i].hovered = h;
					changed = true;
				}
			}
		} else {
			for (uint32_t i = 0; i < data->entities.size(); i++) {
				bool h = data->entities[i].tree_row_rect.has_point(data->ui.mouse_pos);
				if (data->entities[i].hovered != h) {
					data->entities[i].hovered = h;
					changed = true;
				}
			}
		}
		const int dock_font_sz = CLAMP((int)Math::round(12.0f * DisplayScale::get_dock_scale()), 9, 24);
		changed |= ui_tf_handle_mouse_motion(data->inspector_name_field, p_event, data->ui.font, 13);
		changed |= editor_fs_handle_mouse_motion(
			p_event, data->ui.mouse_pos, data->ui.font, dock_font_sz, data->files);
		if (DisplayServer::is_initialized()) {
			DisplayServerEnums::CursorShape ed_cursor = DisplayServerEnums::CURSOR_ARROW;
			if (ui_buttons_any_enabled_hovered(data->top_buttons) ||
				ui_buttons_any_enabled_hovered(data->dock_buttons) ||
				ui_buttons_any_enabled_hovered(data->inspector_buttons)) {
				ed_cursor = DisplayServerEnums::CURSOR_POINTING_HAND;
			}
			else if (data->inspector_name_field.hovered ||
					 (data->view_mode == VIEW_SCRIPT && data->center_viewport_rect.has_point(data->ui.mouse_pos))) {
				ed_cursor = DisplayServerEnums::CURSOR_IBEAM;
			}
			DisplayServer::cursor_set_shape(ed_cursor);
		}
		if (changed) {
			data->ui.needs_redraw = true;
		}
		return;
	}

	if (p_event.type == InputEventType::MOUSE_BUTTON) {
		const MouseButton btn = p_event.mouse_button.button_index;
		const bool is_pressed = p_event.is_pressed();
		data->ui.mouse_pos = p_event.mouse_button.position;

		if (data->show_project_settings) {
			if (btn != MouseButton::LEFT) {
				return;
			}
			if (is_pressed) {
				if (ui_buttons_press(data->ps_buttons, data->ui.mouse_pos)) {
					data->ui.needs_redraw = true;
					return;
				}
				if (ui_tf_has_point(data->ps_name_field, data->ui.mouse_pos)) {
					data->focus_field = FOCUS_PS_NAME;
					ui_tf_handle_mouse_button(data->ps_name_field, p_event, data->ui.font, 13);
					data->ui.needs_redraw = true;
					return;
				}
				if (ui_tf_has_point(data->ps_main_scene_field, data->ui.mouse_pos)) {
					data->focus_field = FOCUS_PS_MAIN_SCENE;
					ui_tf_handle_mouse_button(data->ps_main_scene_field, p_event, data->ui.font, 13);
					data->ui.needs_redraw = true;
					return;
				}
				data->focus_field = FOCUS_NONE;
				data->ui.needs_redraw = true;
			}
			else {
				if (data->ps_name_field.mouse_selecting) {
					ui_tf_handle_mouse_button(data->ps_name_field, p_event, data->ui.font, 13);
				}
				if (data->ps_main_scene_field.mouse_selecting) {
					ui_tf_handle_mouse_button(data->ps_main_scene_field, p_event, data->ui.font, 13);
				}
				void (*to_call)() = ui_buttons_release(data->ps_buttons, data->ui.mouse_pos);
				data->ui.needs_redraw = true;
				if (to_call) {
					to_call();
				}
			}
			return;
		}

		// Scroll wheel in SCENE dock, FILESYSTEM dock, 2D/3D Viewport zoom, or Script view
		if (is_pressed && !data->playing && (btn == MouseButton::WHEEL_UP || btn == MouseButton::WHEEL_DOWN)) {
			const int step_dir = (btn == MouseButton::WHEEL_UP) ? -1 : 1;
			if (data->scene_dock_rect.has_point(data->ui.mouse_pos)) {
				int total_rows = data->cpp_preview_active ? (int)data->cpp_nodes.size() : (int)data->entities.size();
				int max_sc = MAX(0, total_rows - 4);
				data->scene_scroll_idx = CLAMP(data->scene_scroll_idx + step_dir * 2, 0, max_sc);
				data->ui.needs_redraw = true;
				return;
			}
			if (data->fs_dock_rect.has_point(data->ui.mouse_pos)) {
				int max_sc = MAX(0, (int)data->files.size() - 4);
				data->fs_scroll_idx = CLAMP(data->fs_scroll_idx + step_dir * 2, 0, max_sc);
				data->ui.needs_redraw = true;
				return;
			}
			if (data->center_viewport_rect.has_point(data->ui.mouse_pos)) {
				if (data->view_mode == VIEW_2D) {
					data->zoom_2d_auto = false;
					data->zoom_2d = CLAMP(data->zoom_2d * (btn == MouseButton::WHEEL_UP ? 1.12f : 0.89f), 0.2f, 3.0f);
					data->ui.needs_redraw = true;
					return;
				}
				if (data->view_mode == VIEW_3D) {
					_detach_game_cam_3d_if_needed();
					data->orbit_distance = CLAMP(
						data->orbit_distance * (btn == MouseButton::WHEEL_UP ? 0.86f : 1.16f), 1.0f, 240.0f);
					data->ui.needs_redraw = true;
					return;
				}
				if (data->view_mode == VIEW_IMAGE) {
					int act_out = 0;
					String img_msg;
					if (editor_img_handle_mouse_button(p_event, data->center_viewport_rect,
							data->layout.right_rect, data->layout.show_right,
							data->project_path, editor_fs_get_current_subdir(), act_out, img_msg)) {
						data->ui.needs_redraw = true;
						return;
					}
				}
				if (data->view_mode == VIEW_SCRIPT) {
					if (p_event.is_ctrl_pressed() || p_event.is_meta_pressed()) {
						DisplayScale::step_scale(
							DisplayScale::LAYER_SCRIPT, btn == MouseButton::WHEEL_UP ? 0.10f : -0.10f, true);
					} else {
						int max_sc = MAX(0, (int)data->script_lines.size() - 5);
						data->script_scroll_line = CLAMP(data->script_scroll_line + step_dir * 3, 0, max_sc);
					}
					data->ui.needs_redraw = true;
					return;
				}
			}
		}

		// In VIEW_IMAGE, route middle/right mouse buttons on the center canvas directly to the Image Composer
		if (data->view_mode == VIEW_IMAGE && !data->playing &&
			(btn == MouseButton::RIGHT || btn == MouseButton::MIDDLE) &&
			(data->center_viewport_rect.has_point(data->ui.mouse_pos) || !is_pressed)) {
			int act_out = 0;
			String img_msg;
			if (editor_img_handle_mouse_button(p_event, data->center_viewport_rect,
					data->layout.right_rect, data->layout.show_right,
					data->project_path, editor_fs_get_current_subdir(), act_out, img_msg)) {
				data->ui.needs_redraw = true;
			}
			return;
		}

		// Right mouse freelook (3D) / pan (2D); Middle mouse orbit (or Shift+Middle pan)
		if (btn == MouseButton::RIGHT || btn == MouseButton::MIDDLE) {
			if (!data->playing && is_pressed &&
				data->center_viewport_rect.has_point(data->ui.mouse_pos)) {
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
				bool hit_btn = ui_buttons_press(data->runtime_buttons, data->ui.mouse_pos);
				// Clicking in the runtime arena gives moving entities an interactive bounce impulse
				if (!hit_btn && data->center_viewport_rect.has_point(data->ui.mouse_pos)) {
					for (uint32_t i = 1; i < data->entities.size(); i++) {
						data->entities[i].sim_vel =
							Vector2(-data->entities[i].sim_vel.y * 1.05f,
								data->entities[i].sim_vel.x * 1.05f);
					}
				}
				data->ui.needs_redraw = true;
			}
			else {
				void (*to_call)() = ui_buttons_release(data->runtime_buttons, data->ui.mouse_pos);
				data->ui.needs_redraw = true;
				if (to_call) {
					to_call();
				}
			}
			return;
		}

		// Editor Mode Left Click
		if (is_pressed) {
			bool hit_btn = false;
			hit_btn |= ui_buttons_press(data->top_buttons, data->ui.mouse_pos);
			hit_btn |= ui_buttons_press(data->dock_buttons, data->ui.mouse_pos);
			hit_btn |= ui_buttons_press(data->inspector_buttons, data->ui.mouse_pos);
			if (hit_btn) {
				editor_img_unfocus_name();
				data->ui.needs_redraw = true;
				return;
			}

			// Inspector node name box focus
			if (!data->cpp_preview_active &&
				ui_tf_has_point(data->inspector_name_field, data->ui.mouse_pos) &&
				_can_modify_selected_node()) {
				const String& nm = data->entities[data->selected_entity_idx].name;
				if (data->focus_field != FOCUS_NODE_NAME || data->inspector_name_field.text != nm) {
					ui_tf_set_text(data->inspector_name_field, nm);
				}
				data->focus_field = FOCUS_NODE_NAME;
				ui_tf_handle_mouse_button(data->inspector_name_field, p_event, data->ui.font, 13);
				data->ui.needs_redraw = true;
				return;
			}

			// Color swatches
			if (_can_modify_selected_node()) {
				for (uint32_t i = 0; i < data->swatches.size(); i++) {
					if (data->swatches[i].rect.has_point(data->ui.mouse_pos)) {
						const Color chosen = data->swatches[i].color;
						if (data->cpp_preview_active) {
							CppNodeEntry& cent = data->cpp_nodes[data->selected_cpp_idx];
							Node* cn = cent.node;
							Color old_col = cent.badge_color;
							cent.badge_color = chosen;
							if (node_as_node_3d(cn)) {
								_apply_node3d_material_color(cn, chosen);
							} else if (CanvasItem* citem = node_as_canvas_item(cn)) {
								citem->set_self_modulate(chosen);
								citem->queue_redraw();
							}
							sync_cpp_selected_node_color(cn, old_col, chosen);
						} else {
							data->entities[data->selected_entity_idx].color = chosen;
							data->scene_dirty = true;
						}
						data->ui.needs_redraw = true;
						return;
					}
				}
			}

			// Scene Tree rows
			if (data->cpp_preview_active) {
				Window* root = SceneTree::get_root();
				for (uint32_t i = 0; i < data->cpp_nodes.size(); i++) {
					CppNodeEntry& cent = data->cpp_nodes[i];
					if (cent.has_children && cent.arrow_rect.has_point(data->ui.mouse_pos)) {
						String rel = _cpp_node_rel_path(cent.node, root);
						if (data->expanded_cpp_paths.has(rel)) {
							data->expanded_cpp_paths.erase(rel);
						} else {
							data->expanded_cpp_paths.insert(rel);
						}
						rebuild_cpp_node_list();
						data->ui.needs_redraw = true;
						return;
					}
					if (cent.row_rect.has_point(data->ui.mouse_pos)) {
						bool was_sel = ((int)i == data->selected_cpp_idx);
						data->selected_cpp_idx = (int)i;
						data->selected_cpp_path = _cpp_node_rel_path(cent.node, root);
						data->focus_field = FOCUS_NONE;
						if (was_sel || p_event.mouse_button.double_click) {
							_focus_selected_node();
						}
						data->ui.needs_redraw = true;
						return;
					}
				}
			} else {
				for (uint32_t i = 0; i < data->entities.size(); i++) {
					if (data->entities[i].tree_row_rect.has_point(data->ui.mouse_pos)) {
						data->selected_entity_idx = (int)i;
						data->focus_field = FOCUS_NONE;
						data->ui.needs_redraw = true;
						return;
					}
				}
			}

			// FileSystem search bar & rows
			{
				const int dock_font_sz = CLAMP((int)Math::round(12.0f * DisplayScale::get_dock_scale()), 9, 24);
				bool focus_fs = false;
				String picked_path;
				int fs_res = editor_fs_handle_mouse_press(p_event, data->ui.mouse_pos,
					data->ui.font, dock_font_sz, data->project_path, data->files,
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
						} else if (editor_img_is_image_file(picked_path)) {
							String img_msg;
							if (editor_img_open_file(picked_path, data->project_path, img_msg)) {
								_switch_view_image();
								add_log(img_msg);
							} else if (!img_msg.is_empty()) {
								add_log(img_msg);
							}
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
					data->ui.needs_redraw = true;
					return;
				}
			}

			// Image Composer left-click in center viewport or right composer dock
			if (data->view_mode == VIEW_IMAGE &&
				(data->center_viewport_rect.has_point(data->ui.mouse_pos) ||
					(data->layout.show_right && data->layout.right_rect.has_point(data->ui.mouse_pos)))) {
				data->focus_field = FOCUS_NONE;
				int act_out = 0;
				String img_msg;
				editor_img_handle_mouse_button(p_event, data->center_viewport_rect,
					data->layout.right_rect, data->layout.show_right,
					data->project_path, editor_fs_get_current_subdir(), act_out, img_msg);
				if (!img_msg.is_empty()) {
					add_log(img_msg);
				}
				data->ui.needs_redraw = true;
				return;
			}

			// Center Viewport click
			if (data->center_viewport_rect.has_point(data->ui.mouse_pos)) {
				if (data->view_mode == VIEW_SCRIPT) {
					data->focus_field = FOCUS_SCRIPT_EDITOR;
					editor_script_handle_mouse_button(p_event, data->ui.font,
						data->center_viewport_rect, DisplayScale::script_gutter_width(),
						DisplayScale::script_line_height(), data->script_lines,
						data->script_scroll_line, data->caret_line);
					data->ui.needs_redraw = true;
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
							Node* cn = data->cpp_nodes[i].node;
							Rect2 local_r;
							if (!_compute_node2d_world_rect(cn, canvas_sz, local_r)) {
								continue;
							}
							float area = local_r.size.x * local_r.size.y;
							if (area >= canvas_sz.x * canvas_sz.y * 0.85f) {
								continue; // Skip full-screen backdrop container on click-pick
							}
							Rect2 screen_r(vp_origin + local_r.position * z, local_r.size * z);
							if (screen_r.has_point(data->ui.mouse_pos) && area < best_area) {
								best_area = area;
								best_idx = i;
							}
						}
						if (best_idx >= 0) {
							data->selected_cpp_idx = best_idx;
							Node* sel_n = data->cpp_nodes[best_idx].node;
							data->selected_cpp_path = _cpp_node_rel_path(sel_n, root);
							if (Node2D* n2 = node_as_node_2d(sel_n)) {
								data->dragging_cpp_node_2d = true;
								data->drag_cpp_start_local_2d = n2->get_position();
								data->drag_cpp_start_global_2d = n2->get_global_position();
								data->drag_cpp_offset_2d =
									data->ui.mouse_pos - (vp_origin + n2->get_global_position() * z);
							}
							data->ui.needs_redraw = true;
							return;
						}
					} else {
						// Hit-test entities front-to-back (reverse order)
						for (int i = (int)data->entities.size() - 1; i >= 1; i--) {
							Rect2 world_r(vp_origin + data->entities[i].position * z,
								data->entities[i].size * z);
							if (world_r.has_point(data->ui.mouse_pos)) {
								data->selected_entity_idx = i;
								data->dragging_node_2d = true;
								data->drag_node_offset = data->ui.mouse_pos - world_r.position;
								if (!data->entities[i].script_path.is_empty()) {
									String rel = data->entities[i].script_path;
									if (rel.begins_with("res://")) {
										rel = rel.substr(6);
									}
									open_text_file(data->project_path.path_join(rel));
								}
								data->ui.needs_redraw = true;
								return;
							}
						}
					}
					// Empty space in 2D viewport pans
					data->panning_viewport = true;
					data->ui.needs_redraw = true;
					return;
				}
				if (data->view_mode == VIEW_3D) {
					data->focus_field = FOCUS_NONE;
					data->panning_viewport = true;
					data->freelook_3d = false;
					data->panning_3d_target = p_event.is_shift_pressed();
					data->vp_pick_pending_3d = !p_event.is_shift_pressed() && !p_event.is_alt_pressed();
					data->vp_dragged_3d = false;
					data->vp_press_pos_3d = data->ui.mouse_pos;
					data->ui.needs_redraw = true;
					return;
				}
			}

			data->focus_field = FOCUS_NONE;
			data->ui.needs_redraw = true;
		}
		else {
			if (data->inspector_name_field.mouse_selecting) {
				ui_tf_handle_mouse_button(data->inspector_name_field, p_event, data->ui.font, 13);
			}
			editor_fs_handle_mouse_release(p_event, data->ui.font,
				CLAMP((int)Math::round(12.0f * DisplayScale::get_dock_scale()), 9, 24));
			if (data->view_mode == VIEW_IMAGE) {
				int act_out = 0;
				String img_msg;
				if (editor_img_handle_mouse_button(p_event, data->center_viewport_rect,
						data->layout.right_rect, data->layout.show_right,
						data->project_path, editor_fs_get_current_subdir(), act_out, img_msg)) {
					if (!img_msg.is_empty()) {
						add_log(img_msg);
					}
					if (act_out == 2) {
						scan_project_files();
					}
					if (act_out == 1 || act_out == 2) {
						for (uint32_t i = 0; i < data->entities.size(); i++) {
							if (!data->entities[i].texture_path.is_empty()) {
								data->entities[i].texture =
									_load_editor_entity_texture(data->project_path, data->entities[i].texture_path);
							}
						}
						if (data->cpp_preview_active) {
							refresh_cpp_preview(false);
						}
					} else if (act_out == 3 && !data->cpp_preview_active && _can_modify_selected_node()) {
						String rel_tex = "res://" + editor_img_get_open_rel_name();
						SceneEntity& sel_e = data->entities[data->selected_entity_idx];
						sel_e.texture_path = rel_tex;
						sel_e.texture = _load_editor_entity_texture(data->project_path, rel_tex);
						data->scene_dirty = true;
						add_log("Assigned " + rel_tex + " to node '" + sel_e.name + "'.");
					}
				}
			}
			if (editor_script_is_dragging()) {
				editor_script_handle_mouse_button(p_event, data->ui.font,
					data->center_viewport_rect, DisplayScale::script_gutter_width(),
					DisplayScale::script_line_height(), data->script_lines,
					data->script_scroll_line, data->caret_line);
			}
			if (data->dragging_cpp_node_2d && data->cpp_preview_active && _can_modify_selected_node()) {
				Node* sel_n = data->cpp_nodes[data->selected_cpp_idx].node;
				if (Node2D* n2 = node_as_node_2d(sel_n)) {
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
				data->center_viewport_rect.has_point(data->ui.mouse_pos)) {
				_pick_cpp_node_3d_at(data->ui.mouse_pos);
			}
			data->dragging_node_2d = false;
			data->dragging_cpp_node_2d = false;
			data->panning_viewport = false;
			data->panning_3d_target = false;
			data->freelook_3d = false;
			data->vp_pick_pending_3d = false;
			data->vp_dragged_3d = false;

			void (*c0)() = ui_buttons_release(data->top_buttons, data->ui.mouse_pos);
			void (*c1)() = ui_buttons_release(data->dock_buttons, data->ui.mouse_pos);
			void (*c2)() = ui_buttons_release(data->inspector_buttons, data->ui.mouse_pos);
			void (*to_call)() = c2 ? c2 : (c1 ? c1 : c0);

			data->ui.needs_redraw = true;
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
			data->ui.needs_redraw = true;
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
					data->ui.needs_redraw = true;
				}
			}
			else if (data->focus_field == FOCUS_PS_MAIN_SCENE) {
				if (ui_tf_handle_key(data->ps_main_scene_field, p_event)) {
					data->ui.needs_redraw = true;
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
		if (code == Key::F4 && !data->playing) {
			_switch_view_image();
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
			data->ui.needs_redraw = true;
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
				} else if (editor_img_is_image_file(picked_path)) {
					String img_msg;
					if (editor_img_open_file(picked_path, data->project_path, img_msg)) {
						_switch_view_image();
						add_log(img_msg);
					} else if (!img_msg.is_empty()) {
						add_log(img_msg);
					}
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
			data->ui.needs_redraw = true;
			return;
		}
		if (data->view_mode == VIEW_SCRIPT && data->focus_field == FOCUS_NONE && primary_mod &&
			(code == Key::Z || code == Key::Y || code == Key::A || code == Key::C ||
				code == Key::X || code == Key::V)) {
			data->focus_field = FOCUS_SCRIPT_EDITOR;
		}
		if (code == Key::ESCAPE) {
			if (data->view_mode == VIEW_IMAGE && editor_img_is_name_focused()) {
				editor_img_unfocus_name();
				data->ui.needs_redraw = true;
				return;
			}
			if (data->focus_field == FOCUS_SCRIPT_EDITOR && data->view_mode == VIEW_SCRIPT &&
				editor_script_handle_key(p_event, data->center_viewport_rect,
					DisplayScale::script_line_height(), data->script_lines,
					data->script_scroll_line, data->caret_line, data->script_dirty)) {
				data->ui.needs_redraw = true;
				return;
			}
			data->focus_field = FOCUS_NONE;
			data->ui.needs_redraw = true;
			return;
		}

		// Inspector Node Name editing via composed UITextField
		if (data->focus_field == FOCUS_NODE_NAME && _can_modify_selected_node()) {
			String& nm = data->entities[data->selected_entity_idx].name;
			if (code == Key::ENTER || code == Key::KP_ENTER) {
				if (nm.strip_edges().is_empty()) {
					nm = "Node";
				}
				data->focus_field = FOCUS_NONE;
				data->ui.needs_redraw = true;
				return;
			}
			data->inspector_name_field.text = nm;
			if (ui_tf_handle_key(data->inspector_name_field, p_event, '|')) {
				nm = data->inspector_name_field.text;
				data->scene_dirty = true;
				data->ui.needs_redraw = true;
			}
			return;
		}

		// Script Editor keyboard editing (2D cursor, selection, clipboard, undo/redo)
		if (data->focus_field == FOCUS_SCRIPT_EDITOR && data->view_mode == VIEW_SCRIPT &&
			!data->script_lines.is_empty()) {
			if (editor_script_handle_key(p_event, data->center_viewport_rect,
					DisplayScale::script_line_height(), data->script_lines,
					data->script_scroll_line, data->caret_line, data->script_dirty)) {
				data->ui.needs_redraw = true;
				return;
			}
		}

		// Image Composer keyboard shortcuts & filename field editing
		if (data->view_mode == VIEW_IMAGE && (data->focus_field == FOCUS_NONE || editor_img_is_name_focused())) {
			int act_out = 0;
			String img_msg;
			if (editor_img_handle_key(
					p_event, data->project_path, editor_fs_get_current_subdir(), act_out, img_msg)) {
				if (!img_msg.is_empty()) {
					add_log(img_msg);
				}
				if (act_out == 2) {
					scan_project_files();
				}
				if (act_out == 1 || act_out == 2) {
					for (uint32_t i = 0; i < data->entities.size(); i++) {
						if (!data->entities[i].texture_path.is_empty()) {
							data->entities[i].texture =
								_load_editor_entity_texture(data->project_path, data->entities[i].texture_path);
						}
					}
					if (data->cpp_preview_active) {
						refresh_cpp_preview(false);
					}
				}
				data->ui.needs_redraw = true;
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
				Node* cn = data->cpp_nodes[data->selected_cpp_idx].node;
				if (Node2D* n2 = node_as_node_2d(cn)) {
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
						data->ui.needs_redraw = true;
					}
				}
			} else {
				SceneEntity& ent = data->entities[data->selected_entity_idx];
				if (code == Key::LEFT) {
					ent.position.x -= step;
					data->scene_dirty = true;
					data->ui.needs_redraw = true;
				}
				else if (code == Key::RIGHT) {
					ent.position.x += step;
					data->scene_dirty = true;
					data->ui.needs_redraw = true;
				}
				else if (code == Key::UP) {
					ent.position.y -= step;
					data->scene_dirty = true;
					data->ui.needs_redraw = true;
				}
				else if (code == Key::DOWN) {
					ent.position.y += step;
					data->scene_dirty = true;
					data->ui.needs_redraw = true;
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
		Size2i win_size = data->ui.window_size;
		String last_proj = data->project_path;
		finalize();
		if (DisplayServer::is_initialized()) {
			DisplayServer::window_set_title(
				"Voltaire - Project Manager", DisplayServerEnums::MAIN_WINDOW_ID);
		}
		ProjectManager::initialize(RID(), win_size);
		if (ProjectManager::data && !last_proj.is_empty()) {
			for (uint32_t i = 0; i < ProjectManager::data->projects.size(); i++) {
				if (ProjectManager::data->projects[i].path == last_proj) {
					ProjectManager::data->selected_project_idx = (int)i;
					ProjectManager::rebuild_filtered_list();
					ProjectManager::data->ui.needs_redraw = true;
					break;
				}
			}
		}
		return;
	}

	if (data->playing && data->live_scenetree_active) {
		if (DisplayServer::is_initialized()) {
			Size2i ds_sz = DisplayServer::window_get_size(DisplayServerEnums::MAIN_WINDOW_ID);
			if (ds_sz.x > 0 && ds_sz.y > 0 && ds_sz != data->ui.window_size) {
				data->ui.window_size = ds_sz;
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
				data->ui.needs_redraw = true;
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
			data->ui.needs_redraw = true;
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
			e.sim_pos += e.sim_vel * (float)dt;
			if (e.sim_pos.x < 0.0f) {
				e.sim_pos.x = 0.0f;
				e.sim_vel.x = Math::abs(e.sim_vel.x);
			}
			else if (e.sim_pos.x + e.size.x > arena_w) {
				e.sim_pos.x = MAX(0.0f, arena_w - e.size.x);
				e.sim_vel.x = -Math::abs(e.sim_vel.x);
			}
			if (e.sim_pos.y < 0.0f) {
				e.sim_pos.y = 0.0f;
				e.sim_vel.y = Math::abs(e.sim_vel.y);
			}
			else if (e.sim_pos.y + e.size.y > arena_h) {
				e.sim_pos.y = MAX(0.0f, arena_h - e.size.y);
				e.sim_vel.y = -Math::abs(e.sim_vel.y);
			}
		}
		data->ui.needs_redraw = true;
	}

	if (data->preview_settle_frames > 0) {
		data->preview_settle_frames--;
		data->ui.needs_redraw = true;
	}

	if (data->ui.needs_redraw) {
		data->ui.needs_redraw = false;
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
	editor_img_hide_overlays();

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

	const Ref<Font>& font = data->ui.font;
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
			if (rb.on_click == &EditorUI::_stop_and_edit && !data->launched_directly_to_play) {
				rb.rect = Rect2();
				continue;
			}
			float bw = Math::round(((rb.on_click == &EditorUI::_stop_and_edit) ? 124.0f : 96.0f) * btn_sc);
			rx -= bw;
			rb.rect = Rect2(rx, pad + (bar_h - rbtn_h) * 0.5f, bw, rbtn_h);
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
			Rect2 r = Rect2(arena_origin + e.sim_pos, e.size)
						  .intersection(data->center_viewport_rect);
			if (r.size.x > 1.0f && r.size.y > 1.0f) {
				Renderer::canvas_item_add_rect(ci, r, e.color);
				if (font.is_valid() && r.size.x > 24.0f && r.size.y >= 20.0f) {
					font->draw_string(ci,
						Point2(r.position.x + 6.0f, UIDraw::centered_baseline_y(font, r, 13)),
						e.name, HORIZONTAL_ALIGNMENT_CENTER, r.size.x - 12.0f, 13,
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
		data->entities[i].tree_row_rect = Rect2();
	}
	for (uint32_t i = 0; i < data->cpp_nodes.size(); i++) {
		data->cpp_nodes[i].row_rect = Rect2();
		data->cpp_nodes[i].arrow_rect = Rect2();
	}
	for (uint32_t i = 0; i < data->files.size(); i++) {
		data->files[i].rect = Rect2();
	}
	data->scene_dock_rect = Rect2();
	data->fs_dock_rect = Rect2();
	ui_buttons_clear_rects(data->dock_buttons);
	ui_buttons_clear_rects(data->inspector_buttons);
	for (uint32_t i = 0; i < data->swatches.size(); i++) {
		data->swatches[i].rect = Rect2();
	}
	data->inspector_name_field.rect = Rect2();

	// 1. Top Editor Bar
	const float top_h = Math::round(46.0f * btn_sc);
	Rect2 top_rect(pad, pad, content_w, top_h);
	UIDraw::draw_header_banner(ci, top_rect, col_header, col_accent, 4.0f);

	data->top_buttons[1].active_tab = (data->view_mode == VIEW_2D);
	data->top_buttons[2].active_tab = (data->view_mode == VIEW_3D);
	data->top_buttons[3].active_tab = (data->view_mode == VIEW_SCRIPT);
	data->top_buttons[10].active_tab = (data->view_mode == VIEW_IMAGE);
	data->top_buttons[4].label = DisplayScale::format_toolbar_label();
	data->top_buttons[4].active_tab = DisplayScale::is_modal_open();

	const float tbtn_h = Math::round(32.0f * btn_sc);
	const float tbtn_y = pad + (top_h - tbtn_h) * 0.5f;
	const int tbtn_font = CLAMP((int)Math::round(13.0f * btn_sc), 11, 20);

	// Left '< Project List' button
	float left_cur = pad + 10.0f;
	const float back_w = MIN(Math::round(116.0f * btn_sc), MAX(68.0f, content_w * 0.20f));
	data->top_buttons[0].rect = Rect2(left_cur, tbtn_y, back_w, tbtn_h);
	UIDraw::draw_button(ci, font, data->top_buttons[0], tbtn_font);
	left_cur += back_w + 12.0f;

	// Compute center workspace switcher tabs ([2D] [3D] [Script] [Image]) first so they always keep priority
	const float tab_w = Math::round(((content_w < 860.0f * btn_sc) ? 50.0f : 58.0f) * btn_sc);
	const float tab_gap = 5.0f;
	const float tabs_total = tab_w * 4.0f + tab_gap * 3.0f;

	// Right action buttons: [Scale] [Project] [+ Add Node] [Save] [Build] [Play]
	data->top_buttons[8].label = (data->build_pid != 0) ? "Building..." : "Build";
	data->top_buttons[8].active_tab = (data->build_pid != 0);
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
			data->top_buttons[idx].rect = Rect2(right_cur, tbtn_y, bw, tbtn_h);
			UIDraw::draw_button(ci, font, data->top_buttons[idx], tbtn_font);
			right_cur -= right_gap;
		} else {
			data->top_buttons[idx].rect = Rect2();
		}
	}

	// Place [2D] [3D] [Script] [Image] centered when wide, or shifted left into the reserved slot when tight
	const int tab_btn_indices[4] = {1, 2, 3, 10};
	float tabs_x = Math::floor((W - tabs_total) * 0.5f);
	if (tabs_x + tabs_total > right_cur - 4.0f) {
		tabs_x = right_cur - 4.0f - tabs_total;
	}
	if (tabs_x < left_cur + 4.0f) {
		tabs_x = left_cur + 4.0f;
	}
	if (tabs_x + tabs_total <= W - pad) {
		for (int t = 0; t < 4; t++) {
			int tb = tab_btn_indices[t];
			data->top_buttons[tb].rect =
				Rect2(tabs_x + t * (tab_w + tab_gap), tbtn_y, tab_w, tbtn_h);
			UIDraw::draw_button(ci, font, data->top_buttons[tb], tbtn_font);
		}
	} else {
		for (int t = 0; t < 4; t++) {
			data->top_buttons[tab_btn_indices[t]].rect = Rect2();
		}
	}

	// Project Title between '< Project List' and center tabs
	if (font.is_valid()) {
		float title_w = MAX(0.0f, tabs_x - left_cur - 12.0f);
		if (title_w > 24.0f) {
			String dirty_mark =
				(data->scene_dirty || data->script_dirty || editor_img_is_dirty()) ? " *" : "";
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
	const Rect2 left_r = data->layout.left_rect;
	const Rect2 center_r = data->layout.center_rect;
	const Rect2 right_r = data->layout.right_rect;
	const Rect2 bottom_r = data->layout.bottom_rect;

	// 3. Left Column: SCENE Dock (top) + FILESYSTEM Dock (bottom)
	if (data->layout.show_left && left_r.size.y > 40.0f) {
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
			data->dock_buttons[7].rect =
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
				const int depth = MIN(5, cent.depth);
				const float indent = 8.0f + depth * 14.0f;
				Rect2 rrect(scene_rect.position.x + 6.0f, ry, scene_rect.size.x - 12.0f, row_h);
				cent.row_rect = rrect;

				const bool is_sel = ((int)i == data->selected_cpp_idx);
				if (is_sel || cent.hovered) {
					Renderer::canvas_item_add_rect(ci, rrect,
						is_sel ? Color(0.18f, 0.28f, 0.38f, 1.0f) : Color(0.16f, 0.20f, 0.26f, 1.0f));
				}

				float badge_x = scene_rect.position.x + indent;
				if (cent.has_children) {
					Rect2 arrow_r(badge_x - 2.0f, ry, 16.0f, row_h);
					cent.arrow_rect = arrow_r;
					bool is_exp = root && data->expanded_cpp_paths.has(
											  _cpp_node_rel_path(cent.node, root));
					if (font.is_valid()) {
						font->draw_string(ci,
							Point2(badge_x, UIDraw::centered_baseline_y(font, rrect, 11)),
							is_exp ? "v" : ">", HORIZONTAL_ALIGNMENT_LEFT, 14.0f, 11, col_accent);
					}
				}
				badge_x += 13.0f;
				Renderer::canvas_item_add_rect(
					ci, Rect2(badge_x, ry + 6.5f, 9.0f, 12.0f), cent.badge_color);
				if (font.is_valid() && scene_rect.size.x > (badge_x - scene_rect.position.x) + 24.0f) {
					String row_lbl = cent.display_name + "  (" + cent.type_label + ")";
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
			data->dock_buttons[0].rect =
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
				ent.tree_row_rect = rrect;

				const bool is_sel = ((int)i == data->selected_entity_idx);
				if (is_sel || ent.hovered) {
					Renderer::canvas_item_add_rect(ci, rrect,
						is_sel ? Color(0.18f, 0.28f, 0.38f, 1.0f) : Color(0.16f, 0.20f, 0.26f, 1.0f));
				}
				Renderer::canvas_item_add_rect(
					ci, Rect2(scene_rect.position.x + indent, ry + 7.0f, 10.0f, 12.0f), ent.color);
				if (font.is_valid() && scene_rect.size.x > indent + 28.0f) {
					String row_lbl = ent.name + "  (" + ent.type + ")";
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
				data->dock_buttons[8], data->dock_buttons[1], data->dock_buttons[2], data->files,
				data->selected_file_idx, data->fs_scroll_idx, data->open_file_path,
				editor_img_get_open_path(), data->focus_field == FOCUS_FS_SEARCH,
				col_dock, col_dock_hdr, col_vp_bg, col_border, col_accent, col_text, col_subtext);
		}
	}

	// 4. Center Main Viewport (2D / 3D / Script / Image)
	data->center_viewport_rect = center_r;
	UIDraw::draw_bordered_rect(ci, data->center_viewport_rect, col_vp_bg, col_border, 1.0f);
	if (data->cpp_preview_active && (data->view_mode == VIEW_2D || data->view_mode == VIEW_3D)) {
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
					Node* cn = data->cpp_nodes[i].node;
					const bool is_sel = ((int)i == data->selected_cpp_idx);
					if (!is_sel && !node_as_physics_body_2d(cn)) {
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
								data->cpp_nodes[i].display_name, HORIZONTAL_ALIGNMENT_LEFT,
								MAX(48.0f, vp.size.x - (clipped.position.x - vp.position.x) - 8.0f),
								11, Color(0.28f, 0.94f, 1.0f, 1.0f));
						}
					}
				}
			} else {
				// Draw 2D scene entities (real Sprite2D textures when attached, or tinted shapes)
				for (uint32_t i = 1; i < data->entities.size(); i++) {
					const SceneEntity& e = data->entities[i];
					Rect2 world_r(origin + e.position * z, e.size * z);
					Rect2 clipped = world_r.intersection(vp);
					if (clipped.size.x > 1.0f && clipped.size.y > 1.0f) {
						const bool is_sel = ((int)i == data->selected_entity_idx);
						const Ref<Texture2D>& tex = e.texture;
						if (tex.is_valid()) {
							Renderer::canvas_item_add_texture_rect(
								ci, clipped, tex->get_rid(), false, Color(1.0f, 1.0f, 1.0f, 1.0f));
							if (is_sel) {
								UIDraw::draw_bordered_rect(ci, clipped, Color(0, 0, 0, 0),
									Color(1.0f, 1.0f, 1.0f, 1.0f), 2.0f);
							}
						} else {
							UIDraw::draw_bordered_rect(ci, clipped, e.color,
								is_sel ? Color(1.0f, 1.0f, 1.0f, 1.0f) : Color(0.05f, 0.07f, 0.09f, 0.8f),
								is_sel ? 2.0f : 1.0f);
							if (font.is_valid() && clipped.size.x > 28.0f && clipped.size.y >= 16.0f) {
								font->draw_string(ci,
									Point2(clipped.position.x + 4.0f,
										UIDraw::centered_baseline_y(font, clipped, 11)),
									e.name, HORIZONTAL_ALIGNMENT_CENTER, clipped.size.x - 8.0f, 11,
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
			data->dock_buttons[3].label = "Reset View";
			data->dock_buttons[3].rect =
				Rect2(vp.position.x + vp.size.x - 92.0f, vp.position.y + 4.0f, 84.0f, 24.0f);
			UIDraw::draw_button(ci, font, data->dock_buttons[3], 11);
			float right_reserve_2d = 104.0f;
			if (data->cpp_preview_active && vp.size.x > 280.0f) {
				data->dock_buttons[5].label = "Focus (F)";
				data->dock_buttons[5].rect =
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
						Node* sel_n = data->cpp_nodes[data->selected_cpp_idx].node;
						if (Node3D* sel_3d = node_as_node_3d(sel_n)) {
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
				data->dock_buttons[3].label = "Reset Orbit";
				btn_rx -= 84.0f;
				data->dock_buttons[3].rect = Rect2(btn_rx, vp.position.y + 4.0f, 84.0f, 24.0f);
				UIDraw::draw_button(ci, font, data->dock_buttons[3], 11);
				btn_rx -= 6.0f;

				if (vp.size.x > 300.0f) {
					data->dock_buttons[5].label = "Focus (F)";
					btn_rx -= 70.0f;
					data->dock_buttons[5].rect = Rect2(btn_rx, vp.position.y + 4.0f, 70.0f, 24.0f);
					UIDraw::draw_button(ci, font, data->dock_buttons[5], 11);
					btn_rx -= 6.0f;
				}
				if (data->game_cam_3d && vp.size.x > 400.0f) {
					data->dock_buttons[6].label =
						data->use_game_cam_3d ? "Cam: Game" : "Cam: Free";
					data->dock_buttons[6].active_tab = data->use_game_cam_3d;
					btn_rx -= 80.0f;
					data->dock_buttons[6].rect = Rect2(btn_rx, vp.position.y + 4.0f, 80.0f, 24.0f);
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
					const float cx = (e.position.x - 240.0f) / 80.0f;
					const float cz = (e.position.y - 200.0f) / 80.0f;
					const float hw = MAX(0.25f, e.size.x / 180.0f);
					const float hh = MAX(0.25f, e.size.y / 120.0f);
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
						Color wire_col = is_sel ? Color(1.0f, 1.0f, 1.0f, 1.0f) : e.color;
						for (int ed = 0; ed < 12; ed++) {
							UIDraw::draw_clipped_line(ci, vp, pts[edges[ed][0]], pts[edges[ed][1]],
								wire_col, is_sel ? 2.0f : 1.4f);
						}
					}
				}

				data->dock_buttons[3].label = "Reset Orbit";
				data->dock_buttons[3].rect =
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
		else if (data->view_mode == VIEW_SCRIPT) {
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
		else if (data->view_mode == VIEW_IMAGE) {
			editor_img_draw_workspace(ci, font, data->center_viewport_rect, right_r,
				data->layout.show_right, btn_sc, dock_sc,
				!data->cpp_preview_active && _can_modify_selected_node());
		}
	}

	// 5. Right Column: INSPECTOR Dock (replaced by IMAGE COMPOSER dock when VIEW_IMAGE is active)
	if (data->view_mode != VIEW_IMAGE && data->layout.show_right && right_r.size.y > 40.0f) {
		const float ix = right_r.position.x;
		const float right_w = right_r.size.x;
		const float main_h = right_r.size.y;
		UIDraw::draw_dock_panel(ci, font, right_r,
			data->cpp_preview_active ? "INSPECTOR (C++ NODE)" : "INSPECTOR",
			col_dock, col_dock_hdr, data->cpp_preview_active ? col_accent : col_subtext,
			Math::round(30.0f * dock_sc), 10.0f);

		if (data->cpp_preview_active && _can_modify_selected_node() && right_w > 60.0f) {
			const CppNodeEntry& csel = data->cpp_nodes[data->selected_cpp_idx];
			Node* cn = csel.node;
			float iy = body_y + Math::round(30.0f * dock_sc) + 10.0f;
			const float inner_w = right_w - 20.0f;

			if (font.is_valid()) {
				font->draw_string(ci, Point2(ix + 10.0f, iy + 12.0f * dock_sc),
					"C++ Node (" + csel.type_label + "):", HORIZONTAL_ALIGNMENT_LEFT, inner_w, dock_font,
					col_subtext);
			}
			iy += Math::round(18.0f * dock_sc);
			Rect2 name_box(ix + 10.0f, iy, inner_w, Math::round(28.0f * dock_sc));
			UIDraw::draw_bordered_rect(ci, name_box, col_vp_bg, col_border, 1.0f);
			if (font.is_valid()) {
				font->draw_string(ci,
					Point2(ix + 18.0f, UIDraw::centered_baseline_y(font, name_box, dock_val_font)),
					csel.display_name, HORIZONTAL_ALIGNMENT_LEFT, inner_w - 16.0f, dock_val_font, col_text);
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
				data->inspector_buttons[p_btn_neg].label = p_neg_txt;
				data->inspector_buttons[p_btn_pos].label = p_pos_txt;
				data->inspector_buttons[p_btn_neg].rect = Rect2(ix + 10.0f, iy, step_bw, st_h);
				data->inspector_buttons[p_btn_pos].rect =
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

			if (Node3D* n3 = node_as_node_3d(cn)) {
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
			} else if (Node2D* n2 = node_as_node_2d(cn)) {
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
			} else if (Control* ctrl = node_as_control(cn)) {
				Rect2 gr = ctrl->get_global_rect();
				if (iy + 36.0f <= body_y + main_h - 46.0f && font.is_valid()) {
					font->draw_string(ci, Point2(ix + 10.0f, iy + 11.0f),
						vformat("Rect: (%.0f, %.0f)  %.0fx%.0f", gr.position.x, gr.position.y,
							gr.size.x, gr.size.y),
						HORIZONTAL_ALIGNMENT_LEFT, inner_w, 11, col_subtext);
					iy += 18.0f;
				}
			} else if (Timer* tmr = node_as_timer(cn)) {
				if (iy + 36.0f <= body_y + main_h - 46.0f && font.is_valid()) {
					font->draw_string(ci, Point2(ix + 10.0f, iy + 11.0f),
						vformat("Wait Time: %.2fs  |  OneShot: %s", tmr->get_wait_time(),
							tmr->is_one_shot() ? "Yes" : "No"),
						HORIZONTAL_ALIGNMENT_LEFT, inner_w, 11, col_subtext);
					iy += 18.0f;
				}
			}

			// Preview Color Swatches (tints 3D material/light or 2D CanvasItem)
			if ((node_as_node_3d(cn) || node_as_canvas_item(cn)) &&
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
					data->swatches[s].rect = sr;
					bool match = csel.badge_color.is_equal_approx(data->swatches[s].color);
					UIDraw::draw_bordered_rect(ci, sr, data->swatches[s].color,
						match ? Color(1, 1, 1, 1)
							  : (data->swatches[s].hovered ? col_accent : col_border),
						match ? 2.0f : 1.0f);
				}
				iy += 32.0f;
			}

			// Bottom Inspector Actions: [Focus Node]  [Find in C++]
			const float act_y = body_y + main_h - 38.0f;
			if (act_y > iy) {
				const float half_w = (inner_w - 8.0f) * 0.5f;
				data->inspector_buttons[12].rect = Rect2(ix + 10.0f, act_y, half_w, 28.0f);
				data->inspector_buttons[13].rect =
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
					"Node Name (" + sel.type + "):", HORIZONTAL_ALIGNMENT_LEFT, inner_w, 12,
					col_subtext);
			}
			iy += 18.0f;
			data->inspector_name_field.text = sel.name;
			data->inspector_name_field.rect = Rect2(ix + 10.0f, iy, inner_w, 30.0f);
			ui_tf_draw(data->inspector_name_field, ci, font, data->focus_field == FOCUS_NODE_NAME, 13,
				col_vp_bg, col_accent, col_border);
			iy += 42.0f;

			data->inspector_buttons[0].label = "-10";
			data->inspector_buttons[1].label = "+10";
			data->inspector_buttons[2].label = "-10";
			data->inspector_buttons[3].label = "+10";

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
				data->inspector_buttons[p_btn_neg].rect = Rect2(ix + 10.0f, iy, step_bw, 26.0f);
				data->inspector_buttons[p_btn_pos].rect =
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

			draw_prop_stepper("Position X", sel.position.x, 0, 1);
			draw_prop_stepper("Position Y", sel.position.y, 2, 3);
			draw_prop_stepper("Width", sel.size.x, 4, 5);
			draw_prop_stepper("Height", sel.size.y, 6, 7);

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
					data->swatches[s].rect = sr;
					bool match = sel.color.is_equal_approx(data->swatches[s].color);
					UIDraw::draw_bordered_rect(ci, sr, data->swatches[s].color,
						match ? Color(1, 1, 1, 1)
							  : (data->swatches[s].hovered ? col_accent : col_border),
						match ? 2.0f : 1.0f);
				}
				iy += 34.0f;
			}

			// Attached Texture / Script summary in Inspector
			if ((!sel.texture_path.is_empty() || !sel.script_path.is_empty()) &&
				iy + 36.0f <= body_y + main_h - 44.0f && font.is_valid()) {
				if (!sel.texture_path.is_empty()) {
					font->draw_string(ci, Point2(ix + 10.0f, iy + 11.0f),
						"Texture: " + sel.texture_path, HORIZONTAL_ALIGNMENT_LEFT, inner_w, 11, col_accent);
					iy += 16.0f;
				}
				if (!sel.script_path.is_empty()) {
					font->draw_string(ci, Point2(ix + 10.0f, iy + 11.0f),
						"Script: " + sel.script_path, HORIZONTAL_ALIGNMENT_LEFT, inner_w, 11, col_accent);
					iy += 16.0f;
				}
			}

			// Bottom Inspector Duplicate & Delete buttons
			const float act_y = body_y + main_h - 38.0f;
			if (act_y > iy) {
				const float half_w = (inner_w - 8.0f) * 0.5f;
				data->inspector_buttons[8].rect = Rect2(ix + 10.0f, act_y, half_w, 28.0f);
				data->inspector_buttons[9].rect =
					Rect2(ix + 10.0f + half_w + 8.0f, act_y, half_w, 28.0f);
				UIDraw::draw_button(ci, font, data->inspector_buttons[8], 12);
				UIDraw::draw_button(ci, font, data->inspector_buttons[9], 12);
			}
		}
	}

	// 6. Bottom OUTPUT / CONSOLE Panel
	if (data->layout.show_bottom) {
		const float out_hdr_h = Math::round(26.0f * dock_sc);
		const float clr_bh = Math::round(20.0f * dock_sc);
		UIDraw::draw_dock_panel(ci, font, bottom_r,
			"OUTPUT   --   Shortcuts: Ctrl+S Save  |  F5 Play  |  Ctrl +/- UI Scale  |  Arrows Nudge", col_dock,
			col_dock_hdr, col_subtext, out_hdr_h, 80.0f * dock_sc);
		data->dock_buttons[4].rect = Rect2(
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
	data->ps_name_field.rect = Rect2();
	data->ps_main_scene_field.rect = Rect2();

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
		data->ps_name_field.rect = Rect2(inner_x, cy, inner_w, 30.0f);
		ui_tf_draw(data->ps_name_field, ci, font, data->focus_field == FOCUS_PS_NAME, 13, col_vp_bg,
			col_accent, col_border);
		cy += 40.0f;

		if (font.is_valid()) {
			font->draw_string(ci, Point2(inner_x, cy + 12.0f), "Main Scene:",
				HORIZONTAL_ALIGNMENT_LEFT, inner_w, 12, col_subtext);
		}
		cy += 18.0f;
		data->ps_main_scene_field.rect = Rect2(inner_x, cy, inner_w, 30.0f);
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
			data->ps_buttons[p_inc].rect = Rect2(right_edge - bw, cy, bw, 28.0f);
			Rect2 vr(right_edge - bw - 6.0f - val_w, cy, val_w, 28.0f);
			data->ps_buttons[p_dec].rect = Rect2(vr.position.x - 6.0f - bw, cy, bw, 28.0f);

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
		data->ps_buttons[6].label = (fl & PROJECT_FLAG_VSYNC) ? "VSync: ON" : "VSync: OFF";
		data->ps_buttons[7].label =
			(fl & PROJECT_FLAG_RESIZABLE) ? "Resizable: ON" : "Resizable: OFF";
		data->ps_buttons[8].label =
			(fl & PROJECT_FLAG_BORDERLESS) ? "Borderless: ON" : "Borderless: OFF";
		data->ps_buttons[9].label = (fl & PROJECT_FLAG_USE_3D) ? "3D Mode: ON" : "3D Mode: OFF";

		const float half_w = (inner_w - 10.0f) * 0.5f;
		data->ps_buttons[6].rect = Rect2(inner_x, cy, half_w, 30.0f);
		data->ps_buttons[7].rect = Rect2(inner_x + half_w + 10.0f, cy, half_w, 30.0f);
		UIDraw::draw_button(ci, font, data->ps_buttons[6], 12);
		UIDraw::draw_button(ci, font, data->ps_buttons[7], 12);
		cy += 38.0f;

		data->ps_buttons[8].rect = Rect2(inner_x, cy, half_w, 30.0f);
		data->ps_buttons[9].rect = Rect2(inner_x + half_w + 10.0f, cy, half_w, 30.0f);
		UIDraw::draw_button(ci, font, data->ps_buttons[8], 12);
		UIDraw::draw_button(ci, font, data->ps_buttons[9], 12);

		// Footer Cancel & Save buttons
		const float fy = my + mh - 44.0f;
		data->ps_buttons[11].rect = Rect2(inner_x + inner_w - 122.0f, fy, 122.0f, 30.0f);
		data->ps_buttons[10].rect =
			Rect2(data->ps_buttons[11].rect.position.x - 94.0f, fy, 86.0f, 30.0f);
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
	editor_img_reset();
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
		data->ui.needs_redraw = true;
	}
}

void EditorUI::_switch_view_3d()
{
	if (data) {
		data->view_mode = VIEW_3D;
		data->focus_field = FOCUS_NONE;
		data->ui.needs_redraw = true;
	}
}

void EditorUI::_switch_view_script()
{
	if (data) {
		data->view_mode = VIEW_SCRIPT;
		data->ui.needs_redraw = true;
	}
}

void EditorUI::_switch_view_image()
{
	if (data) {
		editor_img_ensure_default_canvas(data->project_path);
		data->view_mode = VIEW_IMAGE;
		data->focus_field = FOCUS_NONE;
		data->ui.needs_redraw = true;
	}
}

void EditorUI::_add_node()
{
	if (!data) {
		return;
	}
	SceneEntity ent = make_scene_entity();
	ent.name = vformat("Sprite2D_%d", data->next_entity_serial++);
	ent.type = "Sprite2D";
	float offset = 36.0f * ((data->entities.size() % 5));
	ent.position = Vector2(140.0f + offset, 120.0f + offset);
	ent.size = Size2(88.0f, 72.0f);
	ent.color = data->swatches[data->entities.size() % data->swatches.size()].color;
	ent.sim_vel = Vector2(120.0f + offset, -110.0f);
	data->entities.push_back(ent);
	data->selected_entity_idx = (int)data->entities.size() - 1;
	data->scene_dirty = true;
	add_log("Added node: " + ent.name);
}

void EditorUI::_save_all()
{
	if (!data) {
		return;
	}
	save_scene();
	bool saved_cpp = false;
	bool saved_lua = false;
	bool saved_img = false;
	if (editor_img_is_dirty() || (data->view_mode == VIEW_IMAGE && editor_img_get_open_path().is_empty())) {
		String saved_path, img_msg;
		bool created_new = false;
		if (editor_img_save(data->project_path, editor_fs_get_current_subdir(), saved_path, created_new, img_msg)) {
			saved_img = true;
			if (created_new) {
				scan_project_files();
			}
			for (uint32_t i = 0; i < data->entities.size(); i++) {
				if (!data->entities[i].texture_path.is_empty()) {
					data->entities[i].texture =
						_load_editor_entity_texture(data->project_path, data->entities[i].texture_path);
				}
			}
			add_log(img_msg);
		} else if (!img_msg.is_empty()) {
			add_log(img_msg);
		}
	}
	if (!data->open_file_path.is_empty() && data->script_dirty) {
		String low = data->open_file_path.to_lower();
		saved_cpp = _is_native_module_source_name(low) || low.ends_with(".h") ||
			low.ends_with(".hh") || low.ends_with(".hpp");
		saved_lua = low.ends_with(".lua");
		save_open_text_file();
	}
	if (saved_cpp && data->build_pid == 0 && _is_project_cpp_build_stale(data->project_path)) {
		_build_game();
	} else if (saved_lua || (saved_img && data->cpp_preview_active)) {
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
	data->ui.needs_redraw = true;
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
		data->entities[i].sim_pos = data->entities[i].position;
	}
	data->ui.needs_redraw = true;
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
	data->ui.needs_redraw = true;
	add_log("Reset viewport camera.");
}

void EditorUI::_focus_selected_node()
{
	if (!data || !_can_modify_selected_node()) {
		return;
	}
	if (data->cpp_preview_active) {
		Node* cn = data->cpp_nodes[data->selected_cpp_idx].node;
		if (Node3D* n3 = node_as_node_3d(cn)) {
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
			data->ui.needs_redraw = true;
			return;
		}
		if (node_as_node_2d(cn) || node_as_control(cn)) {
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
				data->ui.needs_redraw = true;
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
	data->ui.needs_redraw = true;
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
	const String node_nm = csel.display_name;
	const String type_nm = csel.type_label;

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
		data->ui.needs_redraw = true;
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

void EditorUI::_new_image_file()
{
	if (!data || data->project_path.is_empty()) {
		return;
	}
	String created, msg;
	if (editor_img_create_new(
			data->project_path, editor_fs_get_current_subdir(), 64, 64, created, msg)) {
		scan_project_files();
		_switch_view_image();
		add_log(msg);
	} else if (!msg.is_empty()) {
		add_log(msg);
	}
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
		data->entities[data->selected_entity_idx].script_path = "res://" + path.get_file();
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
		data->ui.needs_redraw = true;
	}
}

void EditorUI::_duplicate_selected_node()
{
	if (!_can_delete_selected_node()) {
		return;
	}
	SceneEntity copy = data->entities[data->selected_entity_idx];
	copy.name = vformat("%s_%d", copy.name, data->next_entity_serial++);
	copy.position += Vector2(24.0f, 24.0f);
	data->entities.push_back(copy);
	data->selected_entity_idx = (int)data->entities.size() - 1;
	data->scene_dirty = true;
	add_log("Duplicated node as " + copy.name);
}

void EditorUI::_delete_selected_node()
{
	if (!_can_delete_selected_node()) {
		return;
	}
	String removed = data->entities[data->selected_entity_idx].name;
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
		Node* cn = d->cpp_nodes[d->selected_cpp_idx].node;
		if (Node3D* n3 = node_as_node_3d(cn)) {
			Vector3 old_loc = n3->get_position();
			Vector3 old_glob = n3->get_global_position();
			n3->set_global_position(old_glob + p_delta_3d);
			Vector3 new_loc = n3->get_position();
			Vector3 new_glob = n3->get_global_position();
			EditorUI::sync_cpp_selected_node_position(
				n3, true, old_loc, new_loc, old_glob, new_glob);
			d->ui.needs_redraw = true;
		} else if (p_allow_entity_2d) {
			if (Node2D* n2 = node_as_node_2d(cn)) {
				Point2 old_loc = n2->get_position();
				Point2 old_glob = n2->get_global_position();
				n2->set_global_position(old_glob + p_delta_2d);
				n2->queue_redraw();
				Point2 new_loc = n2->get_position();
				Point2 new_glob = n2->get_global_position();
				EditorUI::sync_cpp_selected_node_position(n2, false,
					Vector3(old_loc.x, old_loc.y, 0.0f), Vector3(new_loc.x, new_loc.y, 0.0f),
					Vector3(old_glob.x, old_glob.y, 0.0f), Vector3(new_glob.x, new_glob.y, 0.0f));
				d->ui.needs_redraw = true;
			}
		}
	} else if (p_allow_entity_2d) {
		d->entities[d->selected_entity_idx].position += p_delta_2d;
		d->scene_dirty = true;
		d->ui.needs_redraw = true;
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
		e.size.x = MAX(16.0f, e.size.x - 10.0f);
		data->scene_dirty = true;
		data->ui.needs_redraw = true;
	}
}

void EditorUI::_nudge_size_w_pos()
{
	if (_can_modify_selected_node()) {
		data->entities[data->selected_entity_idx].size.x += 10.0f;
		data->scene_dirty = true;
		data->ui.needs_redraw = true;
	}
}

void EditorUI::_nudge_size_h_neg()
{
	if (_can_modify_selected_node()) {
		SceneEntity& e = data->entities[data->selected_entity_idx];
		e.size.y = MAX(16.0f, e.size.y - 10.0f);
		data->scene_dirty = true;
		data->ui.needs_redraw = true;
	}
}

void EditorUI::_nudge_size_h_pos()
{
	if (_can_modify_selected_node()) {
		data->entities[data->selected_entity_idx].size.y += 10.0f;
		data->scene_dirty = true;
		data->ui.needs_redraw = true;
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
	data->ui.needs_redraw = true;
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
	data->ui.needs_redraw = true;
}

void EditorUI::_close_project_settings()
{
	if (!data) {
		return;
	}
	data->show_project_settings = false;
	data->focus_field = FOCUS_NONE;
	data->ui.needs_redraw = true;
}

void EditorUI::_save_project_settings()
{
	if (!data) {
		return;
	}
	String new_name = data->ps_name_field.text.strip_edges();
	if (new_name.is_empty()) {
		new_name = "Voltaire Project";
	}
	String new_scene = data->ps_main_scene_field.text.strip_edges();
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
	data->ui.needs_redraw = true;
}

void EditorUI::_ps_width_dec()
{
	if (data) {
		data->ps_draft.config.window_width = MAX(320u,
			data->ps_draft.config.window_width > 80u ? data->ps_draft.config.window_width - 80u
													: 320u);
		data->ui.needs_redraw = true;
	}
}

void EditorUI::_ps_width_inc()
{
	if (data) {
		data->ps_draft.config.window_width = MIN(7680u, data->ps_draft.config.window_width + 80u);
		data->ui.needs_redraw = true;
	}
}

void EditorUI::_ps_height_dec()
{
	if (data) {
		data->ps_draft.config.window_height = MAX(240u,
			data->ps_draft.config.window_height > 45u ? data->ps_draft.config.window_height - 45u
													 : 240u);
		data->ui.needs_redraw = true;
	}
}

void EditorUI::_ps_height_inc()
{
	if (data) {
		data->ps_draft.config.window_height = MIN(4320u, data->ps_draft.config.window_height + 45u);
		data->ui.needs_redraw = true;
	}
}

void EditorUI::_ps_ticks_dec()
{
	if (data) {
		data->ps_draft.config.physics_ticks_per_second =
			MAX(10u, data->ps_draft.config.physics_ticks_per_second > 10u
						 ? data->ps_draft.config.physics_ticks_per_second - 10u
						 : 10u);
		data->ui.needs_redraw = true;
	}
}

void EditorUI::_ps_ticks_inc()
{
	if (data) {
		data->ps_draft.config.physics_ticks_per_second =
			MIN(240u, data->ps_draft.config.physics_ticks_per_second + 10u);
		data->ui.needs_redraw = true;
	}
}

void EditorUI::_ps_toggle_vsync()
{
	if (data) {
		data->ps_draft.header.flags ^= PROJECT_FLAG_VSYNC;
		data->ui.needs_redraw = true;
	}
}

void EditorUI::_ps_toggle_resizable()
{
	if (data) {
		data->ps_draft.header.flags ^= PROJECT_FLAG_RESIZABLE;
		data->ui.needs_redraw = true;
	}
}

void EditorUI::_ps_toggle_borderless()
{
	if (data) {
		data->ps_draft.header.flags ^= PROJECT_FLAG_BORDERLESS;
		data->ui.needs_redraw = true;
	}
}

void EditorUI::_ps_toggle_use_3d()
{
	if (data) {
		data->ps_draft.header.flags ^= PROJECT_FLAG_USE_3D;
		data->ui.needs_redraw = true;
	}
}

#endif // TOOLS_ENABLED
