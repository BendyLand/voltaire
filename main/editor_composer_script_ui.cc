/**************************************************************************/
/*  editor_composer_script_ui.cc                                          */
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
#include "core/voltaire_c.h"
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
#include "main/main_runtime.hh"
#include "main/gameplay_runtime.hh"
#include "main/editor_system.hh"

// ---------------------------------------------------------------------------
// UI Widgets & UITextField Input Handling
// ---------------------------------------------------------------------------

#ifdef TOOLS_ENABLED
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
	if (p_font.is_null() || p_tf.text.is_empty()) {
		return 0;
	}
	float local_x = p_mouse_x - (p_tf.rect.position.x + 10.0f) + p_tf.scroll_x;
	if (local_x <= 0.0f) {
		return 0;
	}
	int len = p_tf.text.length();
	float prev_w = 0.0f;
	for (int i = 1; i <= len; i++) {
		float w = p_font->get_string_size(
			p_tf.text.substr(0, i), HORIZONTAL_ALIGNMENT_LEFT, -1, p_font_size).x;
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
		if (r_tf.mouse_selecting) {
			r_tf.mouse_selecting = false;
			return true;
		}
		return false;
	}
	if (!r_tf.rect.has_point(p_event.mouse_button.position)) {
		r_tf.mouse_selecting = false;
		return false;
	}

	int len = r_tf.text.length();
	r_tf.caret = CLAMP(r_tf.caret, 0, len);
	r_tf.anchor = CLAMP(r_tf.anchor, 0, len);

	if (p_event.mouse_button.double_click) {
		r_tf.anchor = 0;
		r_tf.caret = r_tf.text.length();
		r_tf.mouse_selecting = false;
		return true;
	}

	int idx = ui_tf_hit_test_cursor(r_tf, p_font, p_font_size, p_event.mouse_button.position.x);
	r_tf.caret = idx;
	if (!p_event.is_shift_pressed()) {
		r_tf.anchor = idx;
	}
	r_tf.mouse_selecting = true;
	return true;
}

bool ui_tf_handle_mouse_motion(
	UITextField& r_tf, const InputEvent& p_event, const Ref<Font>& p_font, int p_font_size)
{
	if (p_event.type != InputEventType::MOUSE_MOTION) {
		return false;
	}
	bool changed = false;
	const bool now_hovered = r_tf.rect.has_point(p_event.mouse_motion.position);
	if (r_tf.hovered != now_hovered) {
		r_tf.hovered = now_hovered;
		changed = true;
	}
	if (!r_tf.mouse_selecting) {
		return changed;
	}
	int next = ui_tf_hit_test_cursor(r_tf, p_font, p_font_size, p_event.mouse_motion.position.x);
	if (next != r_tf.caret) {
		r_tf.caret = next;
		changed = true;
	}
	return changed;
}

bool ui_tf_handle_key(UITextField& r_tf, const InputEvent& p_key_event, char32_t p_disallow_char)
{
	if (p_key_event.type != InputEventType::KEY || !p_key_event.is_pressed()) {
		return false;
	}

	int len = r_tf.text.length();
	r_tf.caret = CLAMP(r_tf.caret, 0, len);
	r_tf.anchor = CLAMP(r_tf.anchor, 0, len);

	const Key code = p_key_event.key.keycode;
	const bool ctrl = p_key_event.is_ctrl_pressed() || p_key_event.is_meta_pressed();
	const bool shift = p_key_event.is_shift_pressed();

	auto erase_selection = [&]() -> bool {
		int sel_a = MIN(r_tf.caret, r_tf.anchor);
		int sel_b = MAX(r_tf.caret, r_tf.anchor);
		if (sel_a == sel_b) {
			return false;
		}
		r_tf.text = r_tf.text.substr(0, sel_a) + r_tf.text.substr(sel_b);
		r_tf.caret = r_tf.anchor = sel_a;
		return true;
	};

	if (ctrl && code == Key::A) {
		r_tf.anchor = 0;
		r_tf.caret = r_tf.text.length();
		return true;
	}
	if (ctrl && (code == Key::C || code == Key::X)) {
		int sel_a = MIN(r_tf.caret, r_tf.anchor);
		int sel_b = MAX(r_tf.caret, r_tf.anchor);
		if (sel_a < sel_b && DisplayServer::is_initialized()) {
			DisplayServer::clipboard_set(r_tf.text.substr(sel_a, sel_b - sel_a));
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
			r_tf.text = r_tf.text.substr(0, r_tf.caret) + clip + r_tf.text.substr(r_tf.caret);
			r_tf.caret += clip.length();
			r_tf.anchor = r_tf.caret;
			changed = true;
		}
		return changed;
	}
	if (code == Key::LEFT || code == Key::RIGHT || code == Key::HOME || code == Key::END) {
		int next = r_tf.caret;
		if (code == Key::LEFT) {
			next = (!shift && r_tf.caret != r_tf.anchor)
				? MIN(r_tf.caret, r_tf.anchor)
				: (ctrl ? _uitf_prev_word_boundary(r_tf.text, r_tf.caret)
						: MAX(0, r_tf.caret - 1));
		} else if (code == Key::RIGHT) {
			next = (!shift && r_tf.caret != r_tf.anchor)
				? MAX(r_tf.caret, r_tf.anchor)
				: (ctrl ? _uitf_next_word_boundary(r_tf.text, r_tf.caret)
						: MIN(len, r_tf.caret + 1));
		} else if (code == Key::HOME) {
			next = 0;
		} else if (code == Key::END) {
			next = len;
		}
		r_tf.caret = next;
		if (!shift) {
			r_tf.anchor = r_tf.caret;
		}
		return true;
	}
	if (code == Key::BACKSPACE) {
		if (erase_selection()) {
			return true;
		}
		if (r_tf.caret > 0) {
			int del_from = ctrl ? _uitf_prev_word_boundary(r_tf.text, r_tf.caret)
								: (r_tf.caret - 1);
			r_tf.text = r_tf.text.substr(0, del_from) + r_tf.text.substr(r_tf.caret);
			r_tf.caret = r_tf.anchor = del_from;
			return true;
		}
		return false;
	}
	if (code == Key::KEY_DELETE) {
		if (erase_selection()) {
			return true;
		}
		if (r_tf.caret < len) {
			int del_to = ctrl ? _uitf_next_word_boundary(r_tf.text, r_tf.caret)
							  : (r_tf.caret + 1);
			r_tf.text = r_tf.text.substr(0, r_tf.caret) + r_tf.text.substr(del_to);
			r_tf.anchor = r_tf.caret;
			return true;
		}
		return false;
	}
	char32_t ch = p_key_event.key.unicode;
	if (ch >= 32 && ch != 127 && ch != p_disallow_char && !ctrl) {
		erase_selection();
		r_tf.text = r_tf.text.substr(0, r_tf.caret) + String::chr(ch) + r_tf.text.substr(r_tf.caret);
		r_tf.caret += 1;
		r_tf.anchor = r_tf.caret;
		return true;
	}
	return false;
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

#endif // TOOLS_ENABLED

// ---------------------------------------------------------------------------
// EditorUI: FileSystem Dock & Embedded C/C++/Lua Script Editor
// ---------------------------------------------------------------------------

namespace EditorUI
{

// ---------------------------------------------------------------------------
// FileSystem Dock Search & Navigation
// ---------------------------------------------------------------------------

#ifdef TOOLS_ENABLED
static UITextField s_fs_search_tf = {Rect2(), String(), "Search files (Ctrl+P)...", 0, 0, 0.0f, false};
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
		while (j >= 0 && cur.name.filenocasecmp_to(r_vec[j].name) < 0) {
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
	s_fs_search_tf = {Rect2(), String(), "Search files (Ctrl+P)...", 0, 0, 0.0f, false};
	s_fs_clear_rect = Rect2();
	s_fs_clear_hovered = false;
	s_fs_current_subdir = String();
	s_fs_all_files.clear();
}

void editor_fs_focus_search()
{
	s_fs_search_tf.anchor = 0;
	s_fs_search_tf.caret = s_fs_search_tf.text.length();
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
	String needle = s_fs_search_tf.text.strip_edges().to_lower();
	if (!needle.is_empty()) {
		Vector<String> tokens = needle.split(" ", false);
		struct ScoredFile
		{
			int score = 0;
			String rel;
			String abs_path;
		};
		LocalVector<ScoredFile> scored;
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
			scored.push_back({sc, s_fs_all_files[i].first, s_fs_all_files[i].second});
		}
		for (uint32_t i = 1; i < scored.size(); i++) {
			ScoredFile cur = scored[i];
			int j = (int)i - 1;
			while (j >= 0 && (cur.score > scored[j].score ||
				(cur.score == scored[j].score &&
					cur.rel.filenocasecmp_to(scored[j].rel) < 0))) {
				scored[j + 1] = scored[j];
				j--;
			}
			scored[j + 1] = cur;
		}
		for (uint32_t i = 0; i < scored.size(); i++) {
			FileEntry fe;
			fe.name = scored[i].rel;
			fe.path = scored[i].abs_path;
			fe.is_dir = false;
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
			up.name = "..";
			up.path = "..";
			up.is_dir = true;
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
					fe.name = item;
					fe.path = target_dir.path_join(item);
					fe.is_dir = da->current_is_dir();
					if (fe.is_dir) {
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
	const bool filtering = !s_fs_search_tf.text.strip_edges().is_empty();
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
	r_refresh_btn.rect = Rect2(p_fs_rect.position.x + p_fs_rect.size.x - fb2_w - 6.0f,
		btn_y, fb2_w, p_dock_btn_h);
	r_new_lua_btn.rect = Rect2(r_refresh_btn.rect.position.x - fb1_w - 4.0f,
		btn_y, fb1_w, p_dock_btn_h);
	if (fit_three) {
		r_new_png_btn.rect = Rect2(r_new_lua_btn.rect.position.x - fb0_w - 4.0f,
			btn_y, fb0_w, p_dock_btn_h);
		UIDraw::draw_button(p_ci, p_font, r_new_png_btn, 11);
	} else {
		r_new_png_btn.rect = Rect2();
	}
	UIDraw::draw_button(p_ci, p_font, r_new_lua_btn, 11);
	UIDraw::draw_button(p_ci, p_font, r_refresh_btn, 11);

	float fy = fs_y + p_dock_hdr_h + 5.0f;
	const float search_h = Math::round(26.0f * p_dock_sc);
	if (fy + search_h + 8.0f <= fs_y + fs_h && p_fs_rect.size.x > 36.0f) {
		Rect2 srect(p_fs_rect.position.x + 6.0f, fy, p_fs_rect.size.x - 12.0f, search_h);
		s_fs_search_tf.rect = srect;
		const bool has_clear = !s_fs_search_tf.text.is_empty() && srect.size.x > 48.0f;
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
		s_fs_search_tf.rect = Rect2();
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
		fe.rect = frect;
		const bool fsel = ((int)i == p_selected_idx) ||
			(!fe.is_dir &&
				(fe.path == p_open_file_path ||
					(!p_open_image_path.is_empty() && fe.path == p_open_image_path)));
		if (fsel || fe.hovered) {
			Renderer::canvas_item_add_rect(p_ci, frect,
				fsel ? Color(0.17f, 0.26f, 0.35f, 1.0f) : Color(0.15f, 0.19f, 0.24f, 1.0f));
		}
		if (p_font.is_valid() && p_fs_rect.size.x > 28.0f) {
			String disp = fe.is_dir
				? (fe.name == ".." ? String("[..]  Parent Folder") : ("[DIR] " + fe.name))
				: fe.name;
			p_font->draw_string(p_ci,
				Point2(p_fs_rect.position.x + 12.0f, UIDraw::centered_baseline_y(p_font, frect, p_dock_font)),
				disp, HORIZONTAL_ALIGNMENT_LEFT, p_fs_rect.size.x - 24.0f, p_dock_font,
				fe.is_dir ? p_col_accent : p_col_text);
		}
		fy += fs_row_h + 1.0f;
	}
}

bool editor_fs_handle_mouse_motion(const InputEvent& p_event, Point2 p_mouse,
	const Ref<Font>& p_font, int p_dock_font, LocalVector<FileEntry>& r_files)
{
	bool changed = ui_tf_handle_mouse_motion(s_fs_search_tf, p_event, p_font, p_dock_font);
	bool ch = !s_fs_search_tf.text.is_empty() && s_fs_clear_rect.has_point(p_mouse);
	if (s_fs_clear_hovered != ch) {
		s_fs_clear_hovered = ch;
		changed = true;
	}
	for (uint32_t i = 0; i < r_files.size(); i++) {
		bool h = r_files[i].rect.has_point(p_mouse);
		if (r_files[i].hovered != h) {
			r_files[i].hovered = h;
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
	if (!s_fs_search_tf.text.is_empty() && s_fs_clear_rect.has_point(p_mouse)) {
		s_fs_search_tf.text = String();
		s_fs_search_tf.caret = s_fs_search_tf.anchor = 0;
		s_fs_search_tf.scroll_x = 0.0f;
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
		if (r_files[i].rect.has_point(p_mouse)) {
			r_selected_idx = (int)i;
			if (r_files[i].is_dir) {
				_fs_enter_directory(r_files[i].name, p_project_path, r_files, r_selected_idx, r_scroll_idx);
				return 1;
			}
			r_pick_file_path = r_files[i].path;
			return 2;
		}
	}
	return 0;
}

void editor_fs_handle_mouse_release(const InputEvent& p_event, const Ref<Font>& p_font, int p_dock_font)
{
	if (s_fs_search_tf.mouse_selecting) {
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
		if (!s_fs_search_tf.text.is_empty()) {
			s_fs_search_tf.text = String();
			s_fs_search_tf.caret = s_fs_search_tf.anchor = 0;
			s_fs_search_tf.scroll_x = 0.0f;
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
			if (r_files[r_selected_idx].is_dir) {
				_fs_enter_directory(
					r_files[r_selected_idx].name, p_project_path, r_files, r_selected_idx, r_scroll_idx);
				return 1;
			}
			r_pick_file_path = r_files[r_selected_idx].path;
			r_keep_focus = false;
			return 2;
		}
		r_keep_focus = false;
		return 1;
	}
	String prev_q = s_fs_search_tf.text;
	if (ui_tf_handle_key(s_fs_search_tf, p_event)) {
		if (s_fs_search_tf.text != prev_q) {
			editor_fs_rebuild_visible(p_project_path, r_files, r_selected_idx, r_scroll_idx, true);
		}
		return 1;
	}
	return 1;
}
#endif // TOOLS_ENABLED

// ---------------------------------------------------------------------------
// Embedded C/C++ & Lua Syntax Highlighting
// ---------------------------------------------------------------------------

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

// ---------------------------------------------------------------------------
// Script Editor Undo/Redo, Selection & Clipboard Helpers
// ---------------------------------------------------------------------------

namespace {

/* Single undo/redo snapshot for the embedded C/C++ script editor. */
struct ScriptUndoSnapshot
{
	Vector<String> lines;
	int caret_line = 0;
	int caret_col = 0;
	int anchor_line = 0;
	int anchor_col = 0;
	bool dirty = false;
};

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
	s_undo_stack.push_back(ScriptUndoSnapshot{
		p_lines, p_caret_line, p_caret_col, p_anchor_line, p_anchor_col, p_dirty});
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

// ---------------------------------------------------------------------------
// Script Editor Input, Rendering & Source Navigation
// ---------------------------------------------------------------------------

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
		s_redo_stack.push_back(ScriptUndoSnapshot{
			r_lines, r_caret_line, s_caret_col, s_anchor_line, s_anchor_col, r_dirty});

		const ScriptUndoSnapshot snap = s_undo_stack[s_undo_stack.size() - 1];
		s_undo_stack.remove_at(s_undo_stack.size() - 1);

		r_lines = snap.lines;
		if (r_lines.is_empty()) {
			r_lines.push_back("");
		}
		r_caret_line = snap.caret_line;
		s_caret_col = snap.caret_col;
		s_anchor_line = snap.anchor_line;
		s_anchor_col = snap.anchor_col;
		r_dirty = snap.dirty;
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
		s_undo_stack.push_back(ScriptUndoSnapshot{
			r_lines, r_caret_line, s_caret_col, s_anchor_line, s_anchor_col, r_dirty});

		const ScriptUndoSnapshot snap = s_redo_stack[s_redo_stack.size() - 1];
		s_redo_stack.remove_at(s_redo_stack.size() - 1);

		r_lines = snap.lines;
		if (r_lines.is_empty()) {
			r_lines.push_back("");
		}
		r_caret_line = snap.caret_line;
		s_caret_col = snap.caret_col;
		s_anchor_line = snap.anchor_line;
		s_anchor_col = snap.anchor_col;
		r_dirty = snap.dirty;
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
		if (low_open.ends_with(".lua") || low_open.ends_with(".cc") || low_open.ends_with(".cpp") ||
			low_open.ends_with(".cxx") || low_open.ends_with(".h") || low_open.ends_with(".hh") ||
			low_open.ends_with(".hpp")) {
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
				if (low.ends_with(".lua") || low.ends_with(".c") || low.ends_with(".cc") ||
					low.ends_with(".cpp") || low.ends_with(".cxx") || low.ends_with(".h") ||
					low.ends_with(".hh") || low.ends_with(".hpp") || low.ends_with(".odin") ||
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

// ---------------------------------------------------------------------------
// DisplayScale: Interactive Editor Scale Modal UI
// ---------------------------------------------------------------------------

#ifdef TOOLS_ENABLED
namespace DisplayScale
{

static bool s_modal_open = false;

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
		if (DisplayServer::is_initialized()) {
			DisplayServer::cursor_set_shape(
				s_hover_id >= 0 ? DisplayServerEnums::CURSOR_POINTING_HAND : DisplayServerEnums::CURSOR_ARROW);
		}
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
			fit_main_window_to_scale(true);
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
		bool active = Math::abs(get_ui_scale() - k_presets[p]) < 0.03f;
		_draw_modal_btn(p_ci, p_font, s_preset_rects[p],
			vformat("%d%%", (int)Math::round(k_presets[p] * 100.0f)), p, false, active);
	}

	for (int i = 0; i < LAYER_COUNT; i++) {
		const Rect2& vr = s_val_rects[i];
		const Rect2& dr = s_dec_rects[i];
		const float layer_sc = get_scale(i);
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
			const bool non_default = Math::abs(layer_sc - 1.0f) >= 0.03f;
			p_font->draw_string(p_ci, Point2(vr.position.x + 2.0f, v_by),
				vformat("%d%%", (int)Math::round(layer_sc * 100.0f)),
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
#endif // TOOLS_ENABLED

// ---------------------------------------------------------------------------
// EditorUI: 2D Image & Primitive Shape Composer
// ---------------------------------------------------------------------------

#ifdef TOOLS_ENABLED
namespace EditorUI
{
// Built-in 2D Image & Primitive Shape Composer.
enum ImgToolKind
{
	IMG_TOOL_SELECT = 0,
	IMG_TOOL_RECT = 1,
	IMG_TOOL_ELLIPSE = 2,
	IMG_TOOL_TRIANGLE = 3,
	IMG_TOOL_DIAMOND = 4,
	IMG_TOOL_LINE = 5,
	IMG_TOOL_BRUSH = 6,
	IMG_TOOL_ERASER = 7,
	IMG_TOOL_FILL = 8,
	IMG_TOOL_COUNT = 9,
};

enum ImgShapeKind
{
	IMG_SHAPE_RECT = 1,
	IMG_SHAPE_ELLIPSE = 2,
	IMG_SHAPE_TRIANGLE = 3,
	IMG_SHAPE_DIAMOND = 4,
	IMG_SHAPE_LINE = 5,
};

/* Editable 2D primitive shape layer in the Image Composer. */
struct ImgShape
{
	int kind = IMG_SHAPE_RECT;
	Vector2 p0;
	Vector2 p1;
	Color color;
	bool filled = true;
	int thickness = 2;
	bool mirror_x = false;
	int orient = 0; // 0=Up, 1=Right, 2=Down, 3=Left
};

/* Undo/redo snapshot of the Image Composer pixel buffer and shape layers. */
struct ImgUndoSnap
{
	Vector<uint8_t> base_rgba_bytes;
	int width = 0;
	int height = 0;
	LocalVector<ImgShape> shapes;
	int selected_shape_idx = -1;
	bool smooth_aa = false;
};

/* Clickable toolbar or inspector button hitbox in the Image Composer. */
struct ImgHitBtn
{
	int id = 0;
	Rect2 rect;
	String label;
	bool active = false;
	bool primary = false;
};

static Ref<Image> s_img_base;
static Ref<Image> s_img_comp;
static Ref<ImageTexture> s_img_tex;
static RID s_img_nearest_ci;
static RID s_img_overlay_ci;
static RID s_img_parent_ci;

static String s_img_open_path;
static String s_img_open_name;
static UITextField s_img_name_tf = {Rect2(), "sprite_1.png", "filename.png", 12, 12, 0.0f, false};
static bool s_img_name_focused = false;
static Ref<Font> s_img_last_font;
static int s_img_last_bfont = 11;
static bool s_img_dirty = false;
static bool s_img_comp_dirty = true;

static LocalVector<ImgShape> s_img_shapes;
static int s_img_selected_shape = -1;

static LocalVector<ImgUndoSnap> s_img_undo;
static LocalVector<ImgUndoSnap> s_img_redo;

static int s_img_tool = IMG_TOOL_RECT;
static Color s_img_color = Color(0.20f, 0.82f, 0.98f, 1.0f);
static bool s_img_filled = true;
static int s_img_thickness = 2;
static bool s_img_mirror_x = false;
static bool s_img_smooth_aa = false;
static int s_img_tri_orient = 0;

static float s_img_zoom = 10.0f;
static bool s_img_zoom_auto = true;
static Vector2 s_img_pan;
static Point2i s_img_hover_px = Point2i(-1, -1);
static bool s_img_hover_in_canvas = false;

static int s_img_hover_btn = -1;
static int s_img_pressed_btn = -1;
static int s_img_drag_slider = -1; // 0=R, 1=G, 2=B, 3=A
static int s_img_layer_scroll = 0;

// Canvas drag state: 0=none, 1=creating_shape, 2=moving_shape, 3=resizing_handle, 4=brush_stroke, 5=panning
static int s_img_drag_mode = 0;
static int s_img_resize_handle = -1;
static Vector2 s_img_drag_start_px;
static Vector2 s_img_drag_orig_p0;
static Vector2 s_img_drag_orig_p1;
static Point2i s_img_last_brush_px = Point2i(-1, -1);

static LocalVector<ImgHitBtn> s_img_btns;
static Rect2 s_img_swatch_rects[24];
static Rect2 s_img_slider_rects[4];
static LocalVector<Pair<int, Rect2>> s_img_layer_rects;
static Rect2 s_img_canvas_area;

static const Color k_img_palette[24] = {
	Color(0.20f, 0.82f, 0.98f, 1.0f), Color(0.08f, 0.44f, 0.76f, 1.0f),
	Color(0.18f, 0.28f, 0.46f, 1.0f), Color(0.95f, 0.98f, 1.00f, 1.0f),
	Color(0.74f, 0.80f, 0.88f, 1.0f), Color(0.42f, 0.48f, 0.56f, 1.0f),
	Color(0.20f, 0.24f, 0.30f, 1.0f), Color(0.06f, 0.08f, 0.11f, 1.0f),
	Color(1.00f, 0.62f, 0.18f, 1.0f), Color(1.00f, 0.86f, 0.24f, 1.0f),
	Color(0.96f, 0.26f, 0.30f, 1.0f), Color(0.68f, 0.12f, 0.22f, 1.0f),
	Color(0.24f, 0.94f, 0.58f, 1.0f), Color(0.14f, 0.62f, 0.38f, 1.0f),
	Color(0.56f, 0.88f, 0.24f, 1.0f), Color(0.22f, 0.76f, 0.72f, 1.0f),
	Color(0.66f, 0.38f, 0.96f, 1.0f), Color(0.94f, 0.36f, 0.76f, 1.0f),
	Color(0.86f, 0.56f, 0.32f, 1.0f), Color(0.52f, 0.32f, 0.18f, 1.0f),
	Color(0.25f, 0.95f, 1.00f, 0.45f), Color(1.00f, 0.72f, 0.22f, 0.50f),
	Color(0.00f, 0.00f, 0.00f, 0.55f), Color(0.00f, 0.00f, 0.00f, 0.00f),
};

static const char* _img_shape_kind_name(int p_kind)
{
	switch (p_kind) {
	case IMG_SHAPE_RECT:
		return "Rect";
	case IMG_SHAPE_ELLIPSE:
		return "Circle";
	case IMG_SHAPE_TRIANGLE:
		return "Tri";
	case IMG_SHAPE_DIAMOND:
		return "Diamond";
	case IMG_SHAPE_LINE:
		return "Line";
	default:
		return "Shape";
	}
}

static ImgUndoSnap _img_make_snap()
{
	ImgUndoSnap snap;
	snap.base_rgba_bytes = s_img_base->get_data();
	snap.width = s_img_base->get_width();
	snap.height = s_img_base->get_height();
	snap.shapes = s_img_shapes;
	snap.selected_shape_idx = s_img_selected_shape;
	snap.smooth_aa = s_img_smooth_aa;
	return snap;
}

static void _img_push_undo()
{
	if (s_img_base.is_null()) {
		return;
	}
	if (s_img_undo.size() >= 48) {
		s_img_undo.remove_at(0);
	}
	s_img_undo.push_back(_img_make_snap());
	s_img_redo.clear();
}

static void _img_apply_snap(const ImgUndoSnap& p_snap)
{
	s_img_base = Image::create_from_data(
		p_snap.width, p_snap.height, false, Image::FORMAT_RGBA8, p_snap.base_rgba_bytes);
	s_img_shapes = p_snap.shapes;
	s_img_selected_shape = CLAMP(p_snap.selected_shape_idx, -1, (int)s_img_shapes.size() - 1);
	s_img_smooth_aa = p_snap.smooth_aa;
	s_img_comp_dirty = true;
	s_img_dirty = true;
}

static bool _img_do_undo()
{
	if (s_img_undo.is_empty() || s_img_base.is_null()) {
		return false;
	}
	s_img_redo.push_back(_img_make_snap());
	ImgUndoSnap snap = s_img_undo[s_img_undo.size() - 1];
	s_img_undo.remove_at(s_img_undo.size() - 1);
	_img_apply_snap(snap);
	return true;
}

static bool _img_do_redo()
{
	if (s_img_redo.is_empty() || s_img_base.is_null()) {
		return false;
	}
	s_img_undo.push_back(_img_make_snap());
	ImgUndoSnap snap = s_img_redo[s_img_redo.size() - 1];
	s_img_redo.remove_at(s_img_redo.size() - 1);
	_img_apply_snap(snap);
	return true;
}

static inline Color _img_blend_src_over(const Color& p_dst, const Color& p_src)
{
	const float sa = CLAMP(p_src.a, 0.0f, 1.0f);
	if (sa <= 0.0005f) {
		return p_dst;
	}
	if (sa >= 0.9995f) {
		return Color(p_src.r, p_src.g, p_src.b, 1.0f);
	}
	const float da = CLAMP(p_dst.a, 0.0f, 1.0f);
	const float out_a = sa + da * (1.0f - sa);
	if (out_a <= 0.0005f) {
		return Color(0, 0, 0, 0);
	}
	const float inv_a = 1.0f / out_a;
	return Color((p_src.r * sa + p_dst.r * da * (1.0f - sa)) * inv_a,
		(p_src.g * sa + p_dst.g * da * (1.0f - sa)) * inv_a,
		(p_src.b * sa + p_dst.b * da * (1.0f - sa)) * inv_a, out_a);
}

static inline float _img_tri_edge_dist(Vector2 p_pt, Vector2 p_a, Vector2 p_b, float p_sign)
{
	Vector2 e = p_b - p_a;
	float len = e.length();
	if (len <= 1e-5f) {
		return -1.0f;
	}
	return p_sign * (e.x * (p_pt.y - p_a.y) - e.y * (p_pt.x - p_a.x)) / len;
}

static bool _img_shape_hit_single(const ImgShape& p_sh, float p_cx, float p_cy)
{
	const int kind = p_sh.kind;
	const Vector2 p0 = p_sh.p0;
	const Vector2 p1 = p_sh.p1;
	const bool filled = p_sh.filled;
	const float thick = (float)MAX(1, p_sh.thickness);

	if (kind == IMG_SHAPE_LINE) {
		Vector2 ab = p1 - p0;
		float len2 = ab.length_squared();
		Vector2 pt(p_cx, p_cy);
		float u = (len2 > 1e-6f) ? CLAMP((pt - p0).dot(ab) / len2, 0.0f, 1.0f) : 0.0f;
		float d = pt.distance_to(p0 + ab * u);
		return d <= MAX(0.55f, thick * 0.5f);
	}

	const float x0 = MIN(p0.x, p1.x);
	const float y0 = MIN(p0.y, p1.y);
	const float x1 = MAX(x0 + 1.0f, MAX(p0.x, p1.x));
	const float y1 = MAX(y0 + 1.0f, MAX(p0.y, p1.y));
	const float mx = 0.5f * (x0 + x1);
	const float my = 0.5f * (y0 + y1);
	const float rx = MAX(0.5f, 0.5f * (x1 - x0));
	const float ry = MAX(0.5f, 0.5f * (y1 - y0));

	if (kind == IMG_SHAPE_RECT) {
		if (p_cx < x0 || p_cx > x1 || p_cy < y0 || p_cy > y1) {
			return false;
		}
		if (filled) {
			return true;
		}
		return (p_cx < x0 + thick || p_cx > x1 - thick || p_cy < y0 + thick || p_cy > y1 - thick);
	}

	if (kind == IMG_SHAPE_ELLIPSE) {
		float nx = (p_cx - mx) / rx;
		float ny = (p_cy - my) / ry;
		if (nx * nx + ny * ny > 1.0f) {
			return false;
		}
		if (filled || rx <= thick || ry <= thick) {
			return true;
		}
		float inx = (p_cx - mx) / (rx - thick);
		float iny = (p_cy - my) / (ry - thick);
		return (inx * inx + iny * iny) > 1.0f;
	}

	if (kind == IMG_SHAPE_DIAMOND) {
		float ax = std::abs(p_cx - mx);
		float ay = std::abs(p_cy - my);
		float hyp = std::hypot(rx, ry);
		if (hyp <= 1e-5f) {
			return false;
		}
		float d = (rx * ry - (ax * ry + ay * rx)) / hyp;
		if (d < -0.02f) {
			return false;
		}
		return filled ? true : (d < thick);
	}

	if (kind == IMG_SHAPE_TRIANGLE) {
		const int orient = p_sh.orient & 3;
		Vector2 a, b, c;
		if (orient == 0) {
			a = Vector2(mx, y0);
			b = Vector2(x1, y1);
			c = Vector2(x0, y1);
		} else if (orient == 1) {
			a = Vector2(x1, my);
			b = Vector2(x0, y1);
			c = Vector2(x0, y0);
		} else if (orient == 2) {
			a = Vector2(mx, y1);
			b = Vector2(x0, y0);
			c = Vector2(x1, y0);
		} else {
			a = Vector2(x0, my);
			b = Vector2(x1, y0);
			c = Vector2(x1, y1);
		}
		Vector2 cen = (a + b + c) / 3.0f;
		float sgn = ((b.x - a.x) * (cen.y - a.y) - (b.y - a.y) * (cen.x - a.x)) >= 0.0f ? 1.0f : -1.0f;
		Vector2 pt(p_cx, p_cy);
		float d0 = _img_tri_edge_dist(pt, a, b, sgn);
		float d1 = _img_tri_edge_dist(pt, b, c, sgn);
		float d2 = _img_tri_edge_dist(pt, c, a, sgn);
		float md = MIN(d0, MIN(d1, d2));
		if (md < -0.02f) {
			return false;
		}
		return filled ? true : (md < thick);
	}

	return false;
}

static void _img_rasterize_shape_onto(Ref<Image>& r_dst, const ImgShape& p_sh, bool p_aa)
{
	if (r_dst.is_null()) {
		return;
	}
	const int w = r_dst->get_width();
	const int h = r_dst->get_height();
	const Color col = p_sh.color;
	if (col.a <= 0.0005f || w <= 0 || h <= 0) {
		return;
	}
	const bool mir = p_sh.mirror_x;
	const Vector2 p0 = p_sh.p0;
	const Vector2 p1 = p_sh.p1;
	const float pad = (float)MAX(2, p_sh.thickness) + 2.0f;
	int min_x = mir ? 0 : CLAMP((int)Math::floor(MIN(p0.x, p1.x) - pad), 0, w - 1);
	int max_x = mir ? (w - 1) : CLAMP((int)Math::ceil(MAX(p0.x, p1.x) + pad), 0, w - 1);
	int min_y = CLAMP((int)Math::floor(MIN(p0.y, p1.y) - pad), 0, h - 1);
	int max_y = CLAMP((int)Math::ceil(MAX(p0.y, p1.y) + pad), 0, h - 1);

	for (int py = min_y; py <= max_y; py++) {
		for (int px = min_x; px <= max_x; px++) {
			float cov = 0.0f;
			if (!p_aa) {
				float cx = (float)px + 0.5f;
				float cy = (float)py + 0.5f;
				bool hit = _img_shape_hit_single(p_sh, cx, cy) ||
					(mir && _img_shape_hit_single(p_sh, (float)w - cx, cy));
				cov = hit ? 1.0f : 0.0f;
			} else {
				int hits = 0;
				for (int sy = 0; sy < 4; sy++) {
					float cy = (float)py + ((float)sy + 0.5f) * 0.25f;
					for (int sx = 0; sx < 4; sx++) {
						float cx = (float)px + ((float)sx + 0.5f) * 0.25f;
						if (_img_shape_hit_single(p_sh, cx, cy) ||
							(mir && _img_shape_hit_single(p_sh, (float)w - cx, cy))) {
							hits++;
						}
					}
				}
				cov = (float)hits / 16.0f;
			}
			if (cov > 0.0f) {
				Color dst_c = r_dst->get_pixel(px, py);
				Color src_c(col.r, col.g, col.b, col.a * cov);
				r_dst->set_pixel(px, py, _img_blend_src_over(dst_c, src_c));
			}
		}
	}
}

static void _img_rebuild_composite()
{
	if (s_img_base.is_null()) {
		return;
	}
	s_img_comp = Image::create_from_data(s_img_base->get_width(), s_img_base->get_height(), false,
		Image::FORMAT_RGBA8, s_img_base->get_data());
	for (uint32_t i = 0; i < s_img_shapes.size(); i++) {
		_img_rasterize_shape_onto(s_img_comp, s_img_shapes[i], s_img_smooth_aa);
	}
	if (s_img_tex.is_null() || s_img_tex->get_width() != s_img_comp->get_width() ||
		s_img_tex->get_height() != s_img_comp->get_height()) {
		s_img_tex = ImageTexture::create_from_image(s_img_comp);
	} else {
		s_img_tex->update(s_img_comp);
	}
	s_img_comp_dirty = false;
}

static void _img_paint_dab(int p_px, int p_py, int p_diam, const Color& p_col, bool p_erase, bool p_mir)
{
	if (s_img_base.is_null()) {
		return;
	}
	const int w = s_img_base->get_width();
	const int h = s_img_base->get_height();
	const float rad = MAX(0.5f, (float)p_diam * 0.5f);
	const int ir = (int)Math::ceil(rad);
	auto apply_at = [&](int cx_i, int cy_i) {
		for (int dy = -ir; dy <= ir; dy++) {
			for (int dx = -ir; dx <= ir; dx++) {
				int x = cx_i + dx;
				int y = cy_i + dy;
				if (x < 0 || x >= w || y < 0 || y >= h) {
					continue;
				}
				if (p_diam > 1 && ((float)(dx * dx + dy * dy) > rad * rad)) {
					continue;
				}
				if (p_erase || p_col.a <= 0.001f) {
					s_img_base->set_pixel(x, y, Color(0, 0, 0, 0));
				} else {
					s_img_base->set_pixel(x, y, _img_blend_src_over(s_img_base->get_pixel(x, y), p_col));
				}
			}
		}
	};
	apply_at(p_px, p_py);
	if (p_mir) {
		apply_at(w - 1 - p_px, p_py);
	}
}

static void _img_paint_segment(Point2i p_a, Point2i p_b, int p_diam, const Color& p_col, bool p_erase, bool p_mir)
{
	int x0 = p_a.x;
	int y0 = p_a.y;
	int x1 = p_b.x;
	int y1 = p_b.y;
	int dx = std::abs(x1 - x0);
	int sx = (x0 < x1) ? 1 : -1;
	int dy = -std::abs(y1 - y0);
	int sy = (y0 < y1) ? 1 : -1;
	int err = dx + dy;
	for (int guard = 0; guard < 2048; guard++) {
		_img_paint_dab(x0, y0, p_diam, p_col, p_erase, p_mir);
		if (x0 == x1 && y0 == y1) {
			break;
		}
		int e2 = 2 * err;
		if (e2 >= dy) {
			err += dy;
			x0 += sx;
		}
		if (e2 <= dx) {
			err += dx;
			y0 += sy;
		}
	}
	s_img_comp_dirty = true;
	s_img_dirty = true;
}

static void _img_flood_fill(int p_sx, int p_sy, const Color& p_fill_col)
{
	if (s_img_base.is_null()) {
		return;
	}
	if (!s_img_shapes.is_empty()) {
		_img_rebuild_composite();
		s_img_base = Image::create_from_data(s_img_comp->get_width(), s_img_comp->get_height(),
			false, Image::FORMAT_RGBA8, s_img_comp->get_data());
		s_img_shapes.clear();
		s_img_selected_shape = -1;
	}
	const int w = s_img_base->get_width();
	const int h = s_img_base->get_height();
	if (p_sx < 0 || p_sx >= w || p_sy < 0 || p_sy >= h) {
		return;
	}
	const Color target = s_img_base->get_pixel(p_sx, p_sy);
	auto same_col = [&](const Color& a, const Color& b) -> bool {
		if (a.a < 0.02f && b.a < 0.02f) {
			return true;
		}
		return std::abs(a.r - b.r) < 0.025f && std::abs(a.g - b.g) < 0.025f &&
			std::abs(a.b - b.b) < 0.025f && std::abs(a.a - b.a) < 0.025f;
	};
	if (same_col(target, p_fill_col)) {
		return;
	}
	LocalVector<uint8_t> visited;
	visited.resize(w * h);
	for (uint32_t i = 0; i < visited.size(); i++) {
		visited[i] = 0;
	}
	LocalVector<Point2i> queue;
	queue.push_back(Point2i(p_sx, p_sy));
	visited[p_sy * w + p_sx] = 1;
	uint32_t head = 0;
	while (head < queue.size()) {
		Point2i cur = queue[head++];
		s_img_base->set_pixel(cur.x, cur.y, p_fill_col);
		const int nx[4] = {cur.x - 1, cur.x + 1, cur.x, cur.x};
		const int ny[4] = {cur.y, cur.y, cur.y - 1, cur.y + 1};
		for (int k = 0; k < 4; k++) {
			if (nx[k] >= 0 && nx[k] < w && ny[k] >= 0 && ny[k] < h) {
				int idx = ny[k] * w + nx[k];
				if (!visited[idx] && same_col(s_img_base->get_pixel(nx[k], ny[k]), target)) {
					visited[idx] = 1;
					queue.push_back(Point2i(nx[k], ny[k]));
				}
			}
		}
	}
	s_img_comp_dirty = true;
	s_img_dirty = true;
}

static void _img_resize_canvas(int p_new_w, int p_new_h)
{
	if (s_img_base.is_null() || p_new_w <= 0 || p_new_h <= 0) {
		return;
	}
	const int old_w = s_img_base->get_width();
	const int old_h = s_img_base->get_height();
	if (old_w == p_new_w && old_h == p_new_h) {
		return;
	}
	_img_push_undo();
	Ref<Image> next = Image::create_empty(p_new_w, p_new_h, false, Image::FORMAT_RGBA8);
	next->fill(Color(0, 0, 0, 0));
	const int ox = (p_new_w - old_w) / 2;
	const int oy = (p_new_h - old_h) / 2;
	for (int y = 0; y < old_h; y++) {
		int dy = y + oy;
		if (dy < 0 || dy >= p_new_h) {
			continue;
		}
		for (int x = 0; x < old_w; x++) {
			int dx = x + ox;
			if (dx >= 0 && dx < p_new_w) {
				next->set_pixel(dx, dy, s_img_base->get_pixel(x, y));
			}
		}
	}
	Vector2 shift((float)ox, (float)oy);
	for (uint32_t i = 0; i < s_img_shapes.size(); i++) {
		s_img_shapes[i].p0 += shift;
		s_img_shapes[i].p1 += shift;
	}
	s_img_base = next;
	s_img_zoom_auto = true;
	s_img_pan = Vector2();
	s_img_comp_dirty = true;
	s_img_dirty = true;
}

static void _img_sync_name_tf(const String& p_rel_name)
{
	String nm = p_rel_name.is_empty() ? String("sprite_1.png") : p_rel_name;
	s_img_name_tf.text = nm;
	s_img_name_tf.caret = nm.length();
	s_img_name_tf.anchor = nm.length();
	s_img_name_tf.scroll_x = 0.0f;
	s_img_name_tf.mouse_selecting = false;
}

bool editor_img_is_name_focused()
{
	return s_img_name_focused;
}

void editor_img_unfocus_name()
{
	s_img_name_focused = false;
	s_img_name_tf.mouse_selecting = false;
}

void editor_img_hide_overlays()
{
	if (s_img_nearest_ci.is_valid()) {
		Renderer::canvas_item_clear(s_img_nearest_ci);
	}
	if (s_img_overlay_ci.is_valid()) {
		Renderer::canvas_item_clear(s_img_overlay_ci);
	}
}

void editor_img_reset()
{
	if (s_img_nearest_ci.is_valid()) {
		Renderer::free_rid(s_img_nearest_ci);
		s_img_nearest_ci = RID();
	}
	if (s_img_overlay_ci.is_valid()) {
		Renderer::free_rid(s_img_overlay_ci);
		s_img_overlay_ci = RID();
	}
	s_img_parent_ci = RID();
	s_img_base = Ref<Image>();
	s_img_comp = Ref<Image>();
	s_img_tex = Ref<ImageTexture>();
	s_img_open_path = String();
	s_img_open_name = String();
	_img_sync_name_tf("sprite_1.png");
	s_img_name_focused = false;
	s_img_shapes.clear();
	s_img_selected_shape = -1;
	s_img_undo.clear();
	s_img_redo.clear();
	s_img_dirty = false;
	s_img_comp_dirty = true;
	s_img_drag_mode = 0;
	s_img_drag_slider = -1;
	s_img_hover_btn = -1;
	s_img_pressed_btn = -1;
}

bool editor_img_is_image_file(const String& p_path)
{
	String low = p_path.to_lower();
	return low.ends_with(".png") || low.ends_with(".jpg") || low.ends_with(".jpeg") ||
		low.ends_with(".webp") || low.ends_with(".bmp") || low.ends_with(".tga");
}

bool editor_img_is_dirty()
{
	return s_img_dirty;
}

String editor_img_get_open_path()
{
	return s_img_open_path;
}

String editor_img_get_open_rel_name()
{
	return s_img_open_name;
}

void editor_img_ensure_default_canvas(const String& p_project_path)
{
	(void)p_project_path;
	if (s_img_base.is_valid()) {
		return;
	}
	s_img_base = Image::create_empty(64, 64, false, Image::FORMAT_RGBA8);
	s_img_base->fill(Color(0, 0, 0, 0));
	s_img_shapes.clear();
	s_img_selected_shape = -1;
	s_img_undo.clear();
	s_img_redo.clear();
	s_img_open_path = String();
	s_img_open_name = String();
	_img_sync_name_tf("sprite_1.png");
	s_img_dirty = false;
	s_img_zoom_auto = true;
	s_img_pan = Vector2();
	s_img_comp_dirty = true;
}

bool editor_img_open_file(const String& p_path, const String& p_project_path, String& r_log_msg)
{
	if (p_path.is_empty() || !FileAccess::exists(p_path)) {
		r_log_msg = "Image file not found: " + p_path;
		return false;
	}
	Ref<Image> loaded;
	loaded.instantiate();
	if (ImageLoader::load_image(p_path, loaded) != OK || loaded.is_null() || loaded->is_empty()) {
		r_log_msg = "Failed to decode image: " + p_path.get_file();
		return false;
	}
	if (loaded->get_format() != Image::FORMAT_RGBA8) {
		loaded->convert(Image::FORMAT_RGBA8);
	}
	s_img_base = loaded;
	s_img_shapes.clear();
	s_img_selected_shape = -1;
	s_img_undo.clear();
	s_img_redo.clear();
	s_img_open_path = p_path;
	s_img_open_name = (!p_project_path.is_empty() && p_path.begins_with(p_project_path + "/"))
		? p_path.trim_prefix(p_project_path + "/")
		: p_path.get_file();
	_img_sync_name_tf(s_img_open_name);
	s_img_name_focused = false;
	s_img_dirty = false;
	s_img_smooth_aa = (loaded->get_width() >= 96 || loaded->get_height() >= 96);
	s_img_zoom_auto = true;
	s_img_pan = Vector2();
	s_img_comp_dirty = true;
	_img_rebuild_composite();
	r_log_msg = vformat("Opened image: res://%s (%dx%d RGBA8)",
		s_img_open_name, loaded->get_width(), loaded->get_height());
	return true;
}

static String _img_pick_next_sprite_path(const String& p_project_path, const String& p_subdir)
{
	String dir = p_subdir.is_empty() ? p_project_path : p_project_path.path_join(p_subdir);
	if (!DirAccess::dir_exists_absolute(dir)) {
		DirAccess::make_dir_recursive_absolute(dir);
	}
	for (int idx = 1; idx < 1000; idx++) {
		String candidate = dir.path_join(vformat("sprite_%d.png", idx));
		if (!FileAccess::exists(candidate)) {
			return candidate;
		}
	}
	return dir.path_join("sprite_custom.png");
}

bool editor_img_create_new(const String& p_project_path, const String& p_subdir, int p_w, int p_h,
	String& r_created_path, String& r_log_msg)
{
	if (p_project_path.is_empty()) {
		return false;
	}
	const int w = CLAMP(p_w, 8, 512);
	const int h = CLAMP(p_h, 8, 512);
	String target = _img_pick_next_sprite_path(p_project_path, p_subdir);
	Ref<Image> img = Image::create_empty(w, h, false, Image::FORMAT_RGBA8);
	img->fill(Color(0, 0, 0, 0));
	if (img->save_png(target) != OK) {
		r_log_msg = "ERROR: Failed to write new PNG: " + target;
		return false;
	}
	r_created_path = target;
	editor_img_open_file(target, p_project_path, r_log_msg);
	r_log_msg = vformat("Created new PNG: res://%s (%dx%d)", s_img_open_name, w, h);
	return true;
}

bool editor_img_save(const String& p_project_path, const String& p_subdir, String& r_saved_path,
	bool& r_created_new_file, String& r_log_msg)
{
	r_created_new_file = false;
	if (s_img_base.is_null()) {
		return false;
	}
	_img_rebuild_composite();
	if (s_img_comp.is_null()) {
		return false;
	}
	String target;
	String typed = s_img_name_tf.text.strip_edges().replace("\\", "/");
	if (typed.begins_with("res://")) {
		typed = typed.trim_prefix("res://");
	}
	while (typed.begins_with("/")) {
		typed = typed.substr(1);
	}
	if (typed.contains("..")) {
		typed = typed.get_file();
	}
	if (!typed.is_empty() && !p_project_path.is_empty()) {
		if (!typed.to_lower().ends_with(".png")) {
			String ext = typed.get_extension().to_lower();
			typed = (ext == "jpg" || ext == "jpeg" || ext == "webp" || ext == "bmp" || ext == "tga")
				? (typed.get_basename() + ".png")
				: (typed + ".png");
		}
		String base_dir = typed.contains("/")
			? p_project_path
			: (p_subdir.is_empty() ? p_project_path : p_project_path.path_join(p_subdir));
		target = base_dir.path_join(typed);
		DirAccess::make_dir_recursive_absolute(target.get_base_dir());
		r_created_new_file = !FileAccess::exists(target) || (target != s_img_open_path);
	} else {
		target = s_img_open_path;
		if (target.is_empty()) {
			if (p_project_path.is_empty()) {
				return false;
			}
			target = _img_pick_next_sprite_path(p_project_path, p_subdir);
			r_created_new_file = true;
		} else if (!target.to_lower().ends_with(".png")) {
			target = target.get_basename() + ".png";
			r_created_new_file = !FileAccess::exists(target);
		}
	}
	if (s_img_comp->save_png(target) != OK) {
		r_log_msg = "ERROR: Could not save PNG to " + target;
		return false;
	}
	s_img_open_path = target;
	s_img_open_name = (!p_project_path.is_empty() && target.begins_with(p_project_path + "/"))
		? target.trim_prefix(p_project_path + "/")
		: target.get_file();
	_img_sync_name_tf(s_img_open_name);
	s_img_dirty = false;
	r_saved_path = target;
	r_log_msg = vformat("Saved PNG: res://%s (%dx%d, %d shape layers)",
		s_img_open_name, s_img_comp->get_width(), s_img_comp->get_height(), (int)s_img_shapes.size());
	return true;
}

static Rect2 _img_compute_canvas_screen_rect(const Rect2& p_area)
{
	if (s_img_base.is_null()) {
		return Rect2();
	}
	const float iw = (float)s_img_base->get_width();
	const float ih = (float)s_img_base->get_height();
	if (s_img_zoom_auto && p_area.size.x > 32.0f && p_area.size.y > 32.0f) {
		float zx = (p_area.size.x - 36.0f) / MAX(1.0f, iw);
		float zy = (p_area.size.y - 36.0f) / MAX(1.0f, ih);
		s_img_zoom = CLAMP(Math::floor(MIN(zx, zy) * 2.0f) * 0.5f, 1.0f, 24.0f);
		if (s_img_zoom < 1.0f) {
			s_img_zoom = 1.0f;
		}
	}
	const float sw = iw * s_img_zoom;
	const float sh = ih * s_img_zoom;
	const float cx = Math::round(p_area.position.x + (p_area.size.x - sw) * 0.5f + s_img_pan.x);
	const float cy = Math::round(p_area.position.y + (p_area.size.y - sh) * 0.5f + s_img_pan.y);
	return Rect2(cx, cy, sw, sh);
}

static Vector2 _img_screen_to_pixel_f(Point2 p_pt, const Rect2& p_canvas_rect)
{
	if (p_canvas_rect.size.x <= 0.0f || p_canvas_rect.size.y <= 0.0f || s_img_zoom <= 0.01f) {
		return Vector2();
	}
	return (p_pt - p_canvas_rect.position) / s_img_zoom;
}

static void _img_draw_pill_btn(RID p_ci, const Ref<Font>& p_font, int p_id, const Rect2& p_rect,
	const String& p_label, bool p_active, bool p_primary, int p_font_sz)
{
	s_img_btns.push_back({p_id, p_rect, p_label, p_active, p_primary});
	const bool hov = (s_img_hover_btn == p_id);
	const bool prs = (s_img_pressed_btn == p_id && hov);

	Color bg(0.16f, 0.20f, 0.26f, 1.0f);
	Color border(0.24f, 0.30f, 0.38f, 1.0f);
	Color txt(0.90f, 0.93f, 0.97f, 1.0f);

	if (p_primary) {
		bg = prs ? Color(0.0f, 0.48f, 0.66f, 1.0f)
				 : (hov ? Color(0.06f, 0.68f, 0.88f, 1.0f) : Color(0.02f, 0.58f, 0.78f, 1.0f));
		border = Color(0.42f, 0.90f, 1.0f, 1.0f);
	} else if (p_active) {
		bg = hov ? Color(0.22f, 0.36f, 0.48f, 1.0f) : Color(0.18f, 0.31f, 0.43f, 1.0f);
		border = Color(0.0f, 0.82f, 0.98f, 1.0f);
		txt = Color(0.98f, 1.0f, 1.0f, 1.0f);
	} else if (prs) {
		bg = Color(0.12f, 0.16f, 0.22f, 1.0f);
	} else if (hov) {
		bg = Color(0.24f, 0.30f, 0.38f, 1.0f);
		border = Color(0.36f, 0.46f, 0.58f, 1.0f);
	}

	UIDraw::draw_bordered_rect(p_ci, p_rect, bg, border, p_active ? 1.5f : 1.0f);
	if (p_font.is_valid() && p_rect.size.x > 8.0f) {
		p_font->draw_string(p_ci,
			Point2(p_rect.position.x + 2.0f, UIDraw::centered_baseline_y(p_font, p_rect, p_font_sz)),
			p_label, HORIZONTAL_ALIGNMENT_CENTER, p_rect.size.x - 4.0f, p_font_sz, txt);
	}
}

static void _img_draw_checkerboard(RID p_ci, const Rect2& p_rect, const Rect2& p_clip, float p_cell)
{
	Rect2 vis = p_rect.intersection(p_clip);
	if (vis.size.x <= 0.5f || vis.size.y <= 0.5f) {
		return;
	}
	const Color c_dark(0.13f, 0.15f, 0.19f, 1.0f);
	const Color c_light(0.20f, 0.23f, 0.28f, 1.0f);
	Renderer::canvas_item_add_rect(p_ci, vis, c_dark);

	const float cell = MAX(4.0f, p_cell);
	const int c0 = MAX(0, (int)Math::floor((vis.position.x - p_rect.position.x) / cell));
	const int c1 = (int)Math::ceil((vis.position.x + vis.size.x - p_rect.position.x) / cell);
	const int r0 = MAX(0, (int)Math::floor((vis.position.y - p_rect.position.y) / cell));
	const int r1 = (int)Math::ceil((vis.position.y + vis.size.y - p_rect.position.y) / cell);

	for (int r = r0; r < r1; r++) {
		for (int c = c0; c < c1; c++) {
			if (((r + c) & 1) == 0) {
				continue;
			}
			Rect2 cell_r(p_rect.position.x + c * cell, p_rect.position.y + r * cell, cell, cell);
			Rect2 clipped = cell_r.intersection(vis);
			if (clipped.size.x > 0.2f && clipped.size.y > 0.2f) {
				Renderer::canvas_item_add_rect(p_ci, clipped, c_light);
			}
		}
	}
}

// Button IDs:
//   10..18  = Tools (Select, Rect, Circle, Tri, Diamond, Line, Brush, Erase, Fill)
//   30      = + New PNG
//   31..35  = Size presets (16, 32, 40, 48, 64)
//   36      = Fit zoom
//   37      = Undo
//   38      = Redo
//   39      = Flatten shapes
//   40      = Clear canvas
//   41      = Save PNG
//   42..45  = Width / Height steppers (W-, W+, H-, H+)
//   50      = Toggle Filled / Outline
//   51      = Thickness -
//   52      = Thickness +
//   53      = Toggle Mirror X
//   54      = Toggle Crisp / Smooth AA
//   55      = Rotate Tri 90°
//   60      = Shape Layer Up
//   61      = Shape Layer Down
//   62      = Shape Duplicate
//   63      = Shape Delete
//   64      = Apply PNG to selected 2D Scene Node
void editor_img_draw_workspace(RID p_ci, const Ref<Font>& p_font, const Rect2& p_vp,
	const Rect2& p_right_dock, bool p_show_right_dock, float p_ui_sc, float p_dock_sc,
	bool p_can_assign_2d_entity)
{
	editor_img_ensure_default_canvas(String());
	s_img_last_font = p_font;
	if (s_img_comp_dirty || s_img_tex.is_null()) {
		_img_rebuild_composite();
	}

	if (!s_img_nearest_ci.is_valid()) {
		s_img_nearest_ci = Renderer::canvas_item_create();
		Renderer::canvas_item_set_default_texture_filter(
			s_img_nearest_ci, RSE::CANVAS_ITEM_TEXTURE_FILTER_NEAREST);
		Renderer::canvas_item_set_z_index(s_img_nearest_ci, 1);
	}
	if (!s_img_overlay_ci.is_valid()) {
		s_img_overlay_ci = Renderer::canvas_item_create();
		Renderer::canvas_item_set_z_index(s_img_overlay_ci, 2);
	}
	if (s_img_parent_ci != p_ci) {
		Renderer::canvas_item_set_parent(s_img_nearest_ci, p_ci);
		Renderer::canvas_item_set_parent(s_img_overlay_ci, p_ci);
		s_img_parent_ci = p_ci;
	}
	Renderer::canvas_item_clear(s_img_nearest_ci);
	Renderer::canvas_item_clear(s_img_overlay_ci);

	s_img_btns.clear();
	s_img_layer_rects.clear();
	for (int i = 0; i < 24; i++) {
		s_img_swatch_rects[i] = Rect2();
	}
	for (int i = 0; i < 4; i++) {
		s_img_slider_rects[i] = Rect2();
	}

	const Color col_hdr(0.13f, 0.16f, 0.20f, 1.0f);
	const Color col_subbar(0.10f, 0.12f, 0.16f, 1.0f);
	const Color col_dock(0.11f, 0.13f, 0.16f, 1.0f);
	const Color col_vp_bg(0.06f, 0.07f, 0.09f, 1.0f);
	const Color col_border(0.20f, 0.24f, 0.30f, 1.0f);
	const Color col_accent(0.0f, 0.78f, 0.96f, 1.0f);
	const Color col_text(0.92f, 0.94f, 0.97f, 1.0f);
	const Color col_subtext(0.58f, 0.65f, 0.74f, 1.0f);

	const float bar_h = Math::round(30.0f * p_ui_sc);
	const float btn_h = Math::round(22.0f * p_ui_sc);
	const int bfont = CLAMP((int)Math::round(11.0f * p_ui_sc), 9, 18);
	s_img_last_bfont = bfont;

	// 1. Top Header Bar inside Center Viewport
	Rect2 hdr1(p_vp.position.x + 1.0f, p_vp.position.y + 1.0f, p_vp.size.x - 2.0f, bar_h);
	Renderer::canvas_item_add_rect(p_ci, hdr1, col_hdr);

	float rx = hdr1.position.x + hdr1.size.x - 6.0f;
	const float by1 = hdr1.position.y + (bar_h - btn_h) * 0.5f;
	auto place_right = [&](int id, const String& lbl, float w, bool act, bool prim) {
		float sw = Math::round(w * p_ui_sc);
		if (rx - sw >= hdr1.position.x + 146.0f) {
			rx -= sw;
			_img_draw_pill_btn(p_ci, p_font, id, Rect2(rx, by1, sw, btn_h), lbl, act, prim, bfont);
			rx -= 4.0f;
		}
	};
	place_right(41, "Save PNG", 68.0f, false, true);
	place_right(40, "Clear", 44.0f, false, false);
	place_right(39, "Flatten", 52.0f, !s_img_shapes.is_empty(), false);
	place_right(38, "Redo", 40.0f, false, false);
	place_right(37, "Undo", 42.0f, false, false);
	place_right(36, "Fit", 32.0f, s_img_zoom_auto, false);

	const int presets[6] = {16, 32, 40, 48, 64, 128};
	const int preset_ids[6] = {31, 32, 33, 34, 35, 65};
	const int cur_w = s_img_base->get_width();
	const int cur_h = s_img_base->get_height();
	for (int p = 5; p >= 0; p--) {
		bool match_sz = (cur_w == presets[p] && cur_h == presets[p]);
		place_right(preset_ids[p], itos(presets[p]), presets[p] >= 100 ? 34.0f : 28.0f, match_sz, false);
	}
	place_right(30, "+ New", 46.0f, false, false);

	// Editable filename box + live dimensions badge on left of hdr1
	const float avail_left = MAX(0.0f, rx - hdr1.position.x - 10.0f);
	if (avail_left >= 72.0f) {
		const float tf_w = CLAMP(avail_left - (avail_left > 175.0f ? 62.0f : 4.0f), 68.0f, 196.0f);
		s_img_name_tf.rect = Rect2(hdr1.position.x + 6.0f, by1, tf_w, btn_h);
		ui_tf_draw(s_img_name_tf, p_ci, p_font, s_img_name_focused, bfont,
			col_vp_bg, col_accent, col_border);
		if (p_font.is_valid() && avail_left > tf_w + 18.0f) {
			String dim_lbl = vformat("%dx%d%s", cur_w, cur_h, s_img_dirty ? "*" : "");
			p_font->draw_string(p_ci,
				Point2(hdr1.position.x + 10.0f + tf_w, UIDraw::centered_baseline_y(p_font, hdr1, bfont)),
				dim_lbl, HORIZONTAL_ALIGNMENT_LEFT, avail_left - tf_w - 6.0f, bfont, col_subtext);
		}
	} else {
		s_img_name_tf.rect = Rect2();
	}

	// 2. Second Tool & Primitive Style Bar
	Rect2 hdr2(p_vp.position.x + 1.0f, hdr1.position.y + bar_h, p_vp.size.x - 2.0f, bar_h);
	Renderer::canvas_item_add_rect(p_ci, hdr2, col_subbar);

	const char* tool_labels[IMG_TOOL_COUNT] = {
		"Select", "Rect", "Circle", "Tri", "Diamond", "Line", "Brush", "Erase", "Fill"
	};
	const float tool_widths[IMG_TOOL_COUNT] = {
		46.0f, 38.0f, 44.0f, 32.0f, 56.0f, 36.0f, 44.0f, 42.0f, 32.0f
	};
	float lx = hdr2.position.x + 6.0f;
	const float by2 = hdr2.position.y + (bar_h - btn_h) * 0.5f;
	for (int t = 0; t < IMG_TOOL_COUNT; t++) {
		float tw = Math::round(tool_widths[t] * p_ui_sc);
		if (lx + tw > hdr2.position.x + hdr2.size.x - 6.0f) {
			break;
		}
		_img_draw_pill_btn(
			p_ci, p_font, 10 + t, Rect2(lx, by2, tw, btn_h), tool_labels[t], s_img_tool == t, false, bfont);
		lx += tw + 3.0f;
	}

	// Style controls on right half of bar 2 (sync with selected shape if one is selected)
	bool cur_filled = s_img_filled;
	int cur_thick = s_img_thickness;
	bool cur_mir = s_img_mirror_x;
	if (s_img_selected_shape >= 0 && s_img_selected_shape < (int)s_img_shapes.size()) {
		const ImgShape& sel_sh = s_img_shapes[s_img_selected_shape];
		cur_filled = sel_sh.filled;
		cur_thick = sel_sh.thickness;
		cur_mir = sel_sh.mirror_x;
	}

	lx += 8.0f;
	auto place_opt = [&](int id, const String& lbl, float w, bool act) {
		float ow = Math::round(w * p_ui_sc);
		if (lx + ow <= hdr2.position.x + hdr2.size.x - 6.0f) {
			_img_draw_pill_btn(p_ci, p_font, id, Rect2(lx, by2, ow, btn_h), lbl, act, false, bfont);
			lx += ow + 3.0f;
		}
	};
	place_opt(50, cur_filled ? "Filled" : "Outline", 52.0f, cur_filled);
	place_opt(51, "-", 22.0f, false);
	if (p_font.is_valid() && lx + 34.0f * p_ui_sc <= hdr2.position.x + hdr2.size.x - 6.0f) {
		Rect2 tr(lx, by2, Math::round(32.0f * p_ui_sc), btn_h);
		p_font->draw_string(p_ci, Point2(tr.position.x, UIDraw::centered_baseline_y(p_font, tr, bfont)),
			vformat("%dpx", cur_thick), HORIZONTAL_ALIGNMENT_CENTER, tr.size.x, bfont, col_text);
		lx += tr.size.x + 3.0f;
	}
	place_opt(52, "+", 22.0f, false);
	place_opt(53, "Mirror X", 58.0f, cur_mir);
	place_opt(54, s_img_smooth_aa ? "Smooth AA" : "Crisp Px", 64.0f, s_img_smooth_aa);

	// 3. Zoomable Sprite Canvas Area
	s_img_canvas_area = Rect2(p_vp.position.x + 1.0f, hdr2.position.y + bar_h,
		p_vp.size.x - 2.0f, MAX(10.0f, p_vp.size.y - bar_h * 2.0f - 2.0f));
	Rect2 crect = _img_compute_canvas_screen_rect(s_img_canvas_area);

	_img_draw_checkerboard(p_ci, crect, s_img_canvas_area, CLAMP(s_img_zoom, 6.0f, 16.0f));
	UIDraw::draw_bordered_rect(p_ci, crect.intersection(s_img_canvas_area), Color(0, 0, 0, 0),
		Color(0.32f, 0.40f, 0.52f, 0.9f), 1.0f);

	// Draw razor-sharp nearest-neighbor sprite texture inside s_img_nearest_ci
	if (s_img_tex.is_valid() && s_img_tex->get_rid().is_valid()) {
		Rect2 vis_c = crect.intersection(s_img_canvas_area);
		if (vis_c.size.x > 0.5f && vis_c.size.y > 0.5f) {
			Rect2 src_px((vis_c.position - crect.position) / s_img_zoom, vis_c.size / s_img_zoom);
			Renderer::canvas_item_add_texture_rect_region(
				s_img_nearest_ci, vis_c, s_img_tex->get_rid(), src_px, Color(1, 1, 1, 1));
		}
	}

	// Pixel grid lines (when zoomed >= 7x), Mirror-X centerline, and Selected Shape bounding handles
	if (s_img_zoom >= 7.0f && cur_w <= 128 && cur_h <= 128) {
		const Color gcol(0.45f, 0.52f, 0.64f, 0.16f);
		for (int x = 1; x < cur_w; x++) {
			float sx = crect.position.x + x * s_img_zoom;
			UIDraw::draw_clipped_line(s_img_overlay_ci, s_img_canvas_area,
				Point2(sx, crect.position.y), Point2(sx, crect.position.y + crect.size.y), gcol, 1.0f);
		}
		for (int y = 1; y < cur_h; y++) {
			float sy = crect.position.y + y * s_img_zoom;
			UIDraw::draw_clipped_line(s_img_overlay_ci, s_img_canvas_area,
				Point2(crect.position.x, sy), Point2(crect.position.x + crect.size.x, sy), gcol, 1.0f);
		}
	}
	if (cur_mir) {
		float mx_s = crect.position.x + crect.size.x * 0.5f;
		UIDraw::draw_clipped_line(s_img_overlay_ci, s_img_canvas_area,
			Point2(mx_s, crect.position.y), Point2(mx_s, crect.position.y + crect.size.y),
			Color(0.0f, 0.88f, 1.0f, 0.55f), 1.4f);
	}

	if (s_img_selected_shape >= 0 && s_img_selected_shape < (int)s_img_shapes.size()) {
		const ImgShape& sh = s_img_shapes[s_img_selected_shape];
		Vector2 p0 = crect.position + sh.p0 * s_img_zoom;
		Vector2 p1 = crect.position + sh.p1 * s_img_zoom;
		Rect2 sbox(Point2(MIN(p0.x, p1.x), MIN(p0.y, p1.y)),
			Size2(MAX(2.0f, std::abs(p1.x - p0.x)), MAX(2.0f, std::abs(p1.y - p0.y))));
		Rect2 cbox = sbox.intersection(s_img_canvas_area);
		if (cbox.size.x > 0.5f && cbox.size.y > 0.5f) {
			UIDraw::draw_bordered_rect(s_img_overlay_ci, cbox, Color(0, 0, 0, 0),
				Color(0.15f, 0.94f, 1.0f, 0.92f), 1.5f);
		}
		const Point2 corners[4] = {
			sbox.position,
			Point2(sbox.position.x + sbox.size.x, sbox.position.y),
			Point2(sbox.position.x, sbox.position.y + sbox.size.y),
			sbox.position + sbox.size,
		};
		for (int c = 0; c < 4; c++) {
			if (s_img_canvas_area.has_point(corners[c])) {
				UIDraw::draw_bordered_rect(s_img_overlay_ci,
					Rect2(corners[c] - Vector2(4.0f, 4.0f), Size2(8.0f, 8.0f)),
					Color(0.98f, 1.0f, 1.0f, 1.0f), Color(0.0f, 0.55f, 0.80f, 1.0f), 1.5f);
			}
		}
	}

	// Bottom-left status HUD inside canvas area
	if (p_font.is_valid() && s_img_canvas_area.size.x > 160.0f) {
		String coord_str = s_img_hover_in_canvas
			? vformat("XY: (%d, %d)   |   ", s_img_hover_px.x, s_img_hover_px.y)
			: String();
		String status = vformat("%sZoom: %d%%   |   Shapes: %d   |   Drag to place primitives, Wheel zoom, Middle-drag pan, Alt+Click eyedropper, Ctrl+S Save PNG",
			coord_str, (int)Math::round(s_img_zoom * 100.0f), (int)s_img_shapes.size());
		Rect2 hud_bg(s_img_canvas_area.position.x + 8.0f,
			s_img_canvas_area.position.y + s_img_canvas_area.size.y - 24.0f,
			MIN(s_img_canvas_area.size.x - 16.0f, 760.0f), 20.0f);
		Renderer::canvas_item_add_rect(s_img_overlay_ci, hud_bg, Color(0.04f, 0.06f, 0.09f, 0.82f));
		p_font->draw_string(s_img_overlay_ci, Point2(hud_bg.position.x + 6.0f, hud_bg.position.y + 14.0f),
			status, HORIZONTAL_ALIGNMENT_LEFT, hud_bg.size.x - 12.0f, 11, col_subtext);
	}

	// 4. Right Column: IMAGE COMPOSER Inspector Dock (1:1 Preview, Palette, RGBA Sliders, Shape Layers)
	if (!p_show_right_dock || p_right_dock.size.y <= 40.0f || p_right_dock.size.x <= 80.0f) {
		return;
	}
	const float dhdr_h = Math::round(30.0f * p_dock_sc);
	const int dfont = CLAMP((int)Math::round(12.0f * p_dock_sc), 9, 22);
	UIDraw::draw_dock_panel(p_ci, p_font, p_right_dock, "IMAGE COMPOSER", col_dock, col_hdr,
		col_accent, dhdr_h, 10.0f);

	const float ix = p_right_dock.position.x + 10.0f;
	const float iw = p_right_dock.size.x - 20.0f;
	const float max_y = p_right_dock.position.y + p_right_dock.size.y - 8.0f;
	float iy = p_right_dock.position.y + dhdr_h + 8.0f;

	// A. 1:1 & 2x Live Preview Strip
	const float prev_box_h = Math::round(64.0f * p_dock_sc);
	if (iy + prev_box_h <= max_y) {
		Rect2 pbox(ix, iy, iw, prev_box_h);
		UIDraw::draw_bordered_rect(p_ci, pbox, col_vp_bg, col_border, 1.0f);
		if (s_img_tex.is_valid() && s_img_tex->get_rid().is_valid()) {
			float fit_s = MIN(1.0f, MIN((iw * 0.48f) / MAX(1.0f, (float)cur_w),
										(prev_box_h - 10.0f) / MAX(1.0f, (float)cur_h)));
			Size2 sz1(MAX(1.0f, cur_w * fit_s), MAX(1.0f, cur_h * fit_s));
			Rect2 r1(ix + 10.0f, iy + Math::round((prev_box_h - sz1.y) * 0.5f), sz1.x, sz1.y);
			_img_draw_checkerboard(p_ci, r1, pbox, 4.0f);
			Renderer::canvas_item_add_texture_rect(
				s_img_nearest_ci, r1, s_img_tex->get_rid(), false, Color(1, 1, 1, 1));

			if (cur_w <= 48 && cur_h <= 48 && r1.position.x + r1.size.x + cur_w * 2.0f + 22.0f <= ix + iw) {
				Rect2 r2(r1.position.x + r1.size.x + 14.0f,
					iy + Math::round((prev_box_h - MIN(prev_box_h - 6.0f, cur_h * 2.0f)) * 0.5f),
					MIN(iw * 0.45f, cur_w * 2.0f), MIN(prev_box_h - 6.0f, cur_h * 2.0f));
				_img_draw_checkerboard(p_ci, r2, pbox, 4.0f);
				Renderer::canvas_item_add_texture_rect(
					s_img_nearest_ci, r2, s_img_tex->get_rid(), false, Color(1, 1, 1, 1));
			}
		}
		if (p_font.is_valid()) {
			p_font->draw_string(p_ci, Point2(ix + iw - 74.0f, iy + 15.0f), "1:1 Preview",
				HORIZONTAL_ALIGNMENT_RIGHT, 68.0f, 10, col_subtext);
		}
		iy += prev_box_h + 6.0f;
	}

	// A2. Independent Width & Height Canvas Steppers (W-/W+ and H-/H+, Shift=1px, normal=2px)
	const float sz_bh = Math::round(20.0f * p_dock_sc);
	if (iy + sz_bh <= max_y) {
		const float sbw = Math::round(25.0f * p_dock_sc);
		float bx = ix + iw - (sbw * 4.0f + 3.0f * 3.0f);
		if (p_font.is_valid() && bx > ix + 44.0f) {
			p_font->draw_string(p_ci,
				Point2(ix, UIDraw::centered_baseline_y(p_font, Rect2(ix, iy, bx - ix, sz_bh), 11)),
				vformat("Size %dx%d", cur_w, cur_h), HORIZONTAL_ALIGNMENT_LEFT, bx - ix - 4.0f, 11, col_subtext);
		}
		const char* sz_lbls[4] = {"W-", "W+", "H-", "H+"};
		for (int s = 0; s < 4; s++) {
			_img_draw_pill_btn(p_ci, p_font, 42 + s,
				Rect2(bx + s * (sbw + 3.0f), iy, sbw, sz_bh), sz_lbls[s], false, false, 10);
		}
		iy += sz_bh + 6.0f;
	}

	// B. Active Color & 24-Swatch Palette
	Color active_c = (s_img_selected_shape >= 0 && s_img_selected_shape < (int)s_img_shapes.size())
		? s_img_shapes[s_img_selected_shape].color
		: s_img_color;

	if (p_font.is_valid() && iy + 18.0f <= max_y) {
		String hex = vformat("Color  #%02X%02X%02X%02X",
			CLAMP((int)Math::round(active_c.r * 255.0f), 0, 255),
			CLAMP((int)Math::round(active_c.g * 255.0f), 0, 255),
			CLAMP((int)Math::round(active_c.b * 255.0f), 0, 255),
			CLAMP((int)Math::round(active_c.a * 255.0f), 0, 255));
		p_font->draw_string(p_ci, Point2(ix, iy + 12.0f), hex, HORIZONTAL_ALIGNMENT_LEFT, iw - 34.0f, 11, col_subtext);
		Rect2 cur_sw(ix + iw - 28.0f, iy, 28.0f, 15.0f);
		_img_draw_checkerboard(p_ci, cur_sw, cur_sw, 4.0f);
		UIDraw::draw_bordered_rect(p_ci, cur_sw, active_c, Color(1, 1, 1, 0.85f), 1.0f);
		iy += 19.0f;
	}

	const int cols = 8;
	const float sw_gap = 3.0f;
	const float sw_w = Math::floor((iw - sw_gap * (cols - 1)) / (float)cols);
	const float sw_h = Math::round(18.0f * p_dock_sc);
	if (iy + sw_h * 3.0f + sw_gap * 2.0f <= max_y) {
		for (int i = 0; i < 24; i++) {
			int r = i / cols;
			int c = i % cols;
			Rect2 sr(ix + c * (sw_w + sw_gap), iy + r * (sw_h + sw_gap), sw_w, sw_h);
			s_img_swatch_rects[i] = sr;
			if (k_img_palette[i].a < 0.99f) {
				_img_draw_checkerboard(p_ci, sr, sr, 4.0f);
			}
			bool match = active_c.is_equal_approx(k_img_palette[i]);
			UIDraw::draw_bordered_rect(p_ci, sr, k_img_palette[i],
				match ? Color(1, 1, 1, 1) : col_border, match ? 2.0f : 1.0f);
		}
		iy += sw_h * 3.0f + sw_gap * 2.0f + 8.0f;
	}

	// C. Interactive R / G / B / A Sliders
	const char* ch_names[4] = {"R", "G", "B", "A"};
	const float ch_vals[4] = {active_c.r, active_c.g, active_c.b, active_c.a};
	const Color ch_cols[4] = {
		Color(0.92f, 0.26f, 0.30f, 1.0f), Color(0.24f, 0.88f, 0.48f, 1.0f),
		Color(0.24f, 0.66f, 0.98f, 1.0f), Color(0.72f, 0.78f, 0.86f, 1.0f)
	};
	const float sl_h = Math::round(14.0f * p_dock_sc);
	if (iy + (sl_h + 4.0f) * 4.0f <= max_y) {
		for (int ch = 0; ch < 4; ch++) {
			if (p_font.is_valid()) {
				p_font->draw_string(p_ci, Point2(ix, iy + sl_h - 2.0f), ch_names[ch],
					HORIZONTAL_ALIGNMENT_LEFT, 14.0f, 11, col_text);
			}
			Rect2 bar_r(ix + 16.0f, iy, iw - 48.0f, sl_h);
			s_img_slider_rects[ch] = bar_r;
			UIDraw::draw_bordered_rect(p_ci, bar_r, col_vp_bg, col_border, 1.0f);
			float fill_w = Math::round((bar_r.size.x - 2.0f) * CLAMP(ch_vals[ch], 0.0f, 1.0f));
			if (fill_w > 0.5f) {
				Renderer::canvas_item_add_rect(p_ci,
					Rect2(bar_r.position.x + 1.0f, bar_r.position.y + 1.0f, fill_w, bar_r.size.y - 2.0f),
					ch_cols[ch]);
			}
			if (p_font.is_valid()) {
				p_font->draw_string(p_ci, Point2(bar_r.position.x + bar_r.size.x + 4.0f, iy + sl_h - 2.0f),
					itos(CLAMP((int)Math::round(ch_vals[ch] * 255.0f), 0, 255)),
					HORIZONTAL_ALIGNMENT_RIGHT, 28.0f, 10, col_subtext);
			}
			iy += sl_h + 4.0f;
		}
		iy += 6.0f;
	}

	// D. Selected Shape Actions ([Rot 90°] [Up] [Dn] [Dup] [Del])
	const float act_bh = Math::round(22.0f * p_dock_sc);
	if (iy + act_bh <= max_y) {
		const int act_ids[5] = {55, 60, 61, 62, 63};
		const char* act_lbls[5] = {"Rot", "Up", "Dn", "Dup", "Del"};
		const float abw = Math::floor((iw - 4.0f * 4.0f) / 5.0f);
		for (int a = 0; a < 5; a++) {
			_img_draw_pill_btn(p_ci, p_font, act_ids[a],
				Rect2(ix + a * (abw + 4.0f), iy, abw, act_bh), act_lbls[a], false, false, 10);
		}
		iy += act_bh + 8.0f;
	}

	// E. Optional [Use on Selected 2D Node] quick-assign button
	if (p_can_assign_2d_entity && !s_img_open_name.is_empty() && iy + act_bh + 28.0f <= max_y) {
		_img_draw_pill_btn(p_ci, p_font, 64, Rect2(ix, iy, iw, act_bh),
			"Assign PNG to Selected 2D Node", false, false, 10);
		iy += act_bh + 8.0f;
	}

	// F. Editable Primitive Shape Layers List
	if (p_font.is_valid() && iy + 18.0f <= max_y) {
		p_font->draw_string(p_ci, Point2(ix, iy + 12.0f),
			vformat("Shape Layers (%d):", (int)s_img_shapes.size()),
			HORIZONTAL_ALIGNMENT_LEFT, iw, dfont - 1, col_subtext);
		iy += 17.0f;
	}

	const float row_h = Math::round(21.0f * p_dock_sc);
	const int max_rows = MAX(1, (int)((max_y - iy) / (row_h + 2.0f)));
	s_img_layer_scroll = CLAMP(s_img_layer_scroll, 0, MAX(0, (int)s_img_shapes.size() - max_rows));

	if (s_img_shapes.is_empty() && p_font.is_valid() && iy + row_h <= max_y) {
		p_font->draw_string(p_ci, Point2(ix + 4.0f, iy + 14.0f),
			"Drag on canvas to add shapes", HORIZONTAL_ALIGNMENT_LEFT, iw - 8.0f, 11, col_subtext);
	} else {
		for (int vis = 0; vis < max_rows; vis++) {
			int idx = (int)s_img_shapes.size() - 1 - (s_img_layer_scroll + vis);
			if (idx < 0) {
				break;
			}
			const ImgShape& sh = s_img_shapes[idx];
			Rect2 rr(ix, iy, iw, row_h);
			s_img_layer_rects.push_back({idx, rr});
			const bool sel = (idx == s_img_selected_shape);
			Renderer::canvas_item_add_rect(p_ci, rr,
				sel ? Color(0.18f, 0.29f, 0.40f, 1.0f) : Color(0.14f, 0.17f, 0.21f, 1.0f));
			Renderer::canvas_item_add_rect(p_ci, Rect2(ix + 5.0f, iy + 4.0f, 10.0f, row_h - 8.0f), sh.color);
			if (p_font.is_valid()) {
				String desc = vformat("#%d %s (%s%s)", idx + 1, _img_shape_kind_name(sh.kind),
					sh.filled ? "Fill" : "Out", sh.mirror_x ? ", MirX" : "");
				p_font->draw_string(p_ci,
					Point2(ix + 20.0f, UIDraw::centered_baseline_y(p_font, rr, 11)),
					desc, HORIZONTAL_ALIGNMENT_LEFT, iw - 24.0f, 11, sel ? col_text : col_subtext);
			}
			iy += row_h + 2.0f;
		}
	}
}

static void _img_set_active_color(const Color& p_col, bool p_record_undo)
{
	s_img_color = p_col;
	if (s_img_selected_shape >= 0 && s_img_selected_shape < (int)s_img_shapes.size()) {
		if (p_record_undo) {
			_img_push_undo();
		}
		s_img_shapes[s_img_selected_shape].color = p_col;
		s_img_comp_dirty = true;
		s_img_dirty = true;
	}
}

static void _img_update_slider_at(int p_ch, float p_mouse_x, bool p_record_undo)
{
	if (p_ch < 0 || p_ch > 3) {
		return;
	}
	const Rect2& br = s_img_slider_rects[p_ch];
	if (br.size.x <= 2.0f) {
		return;
	}
	float t = CLAMP((p_mouse_x - br.position.x) / br.size.x, 0.0f, 1.0f);
	Color c = (s_img_selected_shape >= 0 && s_img_selected_shape < (int)s_img_shapes.size())
		? s_img_shapes[s_img_selected_shape].color
		: s_img_color;
	if (p_ch == 0) {
		c.r = t;
	} else if (p_ch == 1) {
		c.g = t;
	} else if (p_ch == 2) {
		c.b = t;
	} else {
		c.a = t;
	}
	_img_set_active_color(c, p_record_undo);
}

static int _img_hit_test_button(Point2 p_pt)
{
	for (uint32_t i = 0; i < s_img_btns.size(); i++) {
		if (s_img_btns[i].rect.has_point(p_pt)) {
			return s_img_btns[i].id;
		}
	}
	return -1;
}

static void _img_execute_button(int p_id, bool p_shift, const String& p_project_path,
	const String& p_subdir, int& r_action_out, String& r_log_msg)
{
	if (p_id >= 10 && p_id < 10 + IMG_TOOL_COUNT) {
		s_img_tool = p_id - 10;
		if (s_img_tool != IMG_TOOL_SELECT) {
			s_img_selected_shape = -1;
		}
		return;
	}
	if (p_id == 30) {
		String created;
		if (editor_img_create_new(p_project_path, p_subdir, 48, 48, created, r_log_msg)) {
			r_action_out = 2;
		}
		return;
	}
	if ((p_id >= 31 && p_id <= 35) || p_id == 65) {
		const int presets[5] = {16, 32, 40, 48, 64};
		int sz = (p_id == 65) ? 128 : presets[p_id - 31];
		_img_resize_canvas(sz, sz);
		r_log_msg = vformat("Resized image canvas to %dx%d.", sz, sz);
		return;
	}
	if (p_id == 36) {
		s_img_zoom_auto = true;
		s_img_pan = Vector2();
		return;
	}
	if (p_id == 37) {
		_img_do_undo();
		return;
	}
	if (p_id == 38) {
		_img_do_redo();
		return;
	}
	if (p_id == 39) {
		if (!s_img_shapes.is_empty() && s_img_base.is_valid()) {
			_img_push_undo();
			_img_rebuild_composite();
			s_img_base = Image::create_from_data(s_img_comp->get_width(), s_img_comp->get_height(),
				false, Image::FORMAT_RGBA8, s_img_comp->get_data());
			int count = (int)s_img_shapes.size();
			s_img_shapes.clear();
			s_img_selected_shape = -1;
			s_img_comp_dirty = true;
			s_img_dirty = true;
			r_log_msg = vformat("Flattened %d primitive shape layers onto pixel canvas.", count);
		}
		return;
	}
	if (p_id == 40) {
		if (s_img_base.is_valid()) {
			_img_push_undo();
			s_img_base->fill(Color(0, 0, 0, 0));
			s_img_shapes.clear();
			s_img_selected_shape = -1;
			s_img_comp_dirty = true;
			s_img_dirty = true;
			r_log_msg = "Cleared image canvas.";
		}
		return;
	}
	if (p_id == 41) {
		String saved;
		bool is_new = false;
		if (editor_img_save(p_project_path, p_subdir, saved, is_new, r_log_msg)) {
			r_action_out = is_new ? 2 : 1;
		}
		return;
	}
	if (p_id >= 42 && p_id <= 45 && s_img_base.is_valid()) {
		int step = p_shift ? 1 : 2;
		int nw = s_img_base->get_width();
		int nh = s_img_base->get_height();
		if (p_id == 42) {
			nw = CLAMP(nw - step, 4, 512);
		} else if (p_id == 43) {
			nw = CLAMP(nw + step, 4, 512);
		} else if (p_id == 44) {
			nh = CLAMP(nh - step, 4, 512);
		} else {
			nh = CLAMP(nh + step, 4, 512);
		}
		_img_resize_canvas(nw, nh);
		r_log_msg = vformat("Resized image canvas to %dx%d.", nw, nh);
		return;
	}
	if (p_id == 50) {
		if (s_img_selected_shape >= 0 && s_img_selected_shape < (int)s_img_shapes.size()) {
			_img_push_undo();
			bool next = !s_img_shapes[s_img_selected_shape].filled;
			s_img_shapes[s_img_selected_shape].filled = next;
			s_img_filled = next;
			s_img_comp_dirty = true;
			s_img_dirty = true;
		} else {
			s_img_filled = !s_img_filled;
		}
		return;
	}
	if (p_id == 51 || p_id == 52) {
		int step = (p_id == 52) ? 1 : -1;
		if (s_img_selected_shape >= 0 && s_img_selected_shape < (int)s_img_shapes.size()) {
			_img_push_undo();
			int next = CLAMP(s_img_shapes[s_img_selected_shape].thickness + step, 1, 16);
			s_img_shapes[s_img_selected_shape].thickness = next;
			s_img_thickness = next;
			s_img_comp_dirty = true;
			s_img_dirty = true;
		} else {
			s_img_thickness = CLAMP(s_img_thickness + step, 1, 16);
		}
		return;
	}
	if (p_id == 53) {
		if (s_img_selected_shape >= 0 && s_img_selected_shape < (int)s_img_shapes.size()) {
			_img_push_undo();
			bool next = !s_img_shapes[s_img_selected_shape].mirror_x;
			s_img_shapes[s_img_selected_shape].mirror_x = next;
			s_img_mirror_x = next;
			s_img_comp_dirty = true;
			s_img_dirty = true;
		} else {
			s_img_mirror_x = !s_img_mirror_x;
		}
		return;
	}
	if (p_id == 54) {
		_img_push_undo();
		s_img_smooth_aa = !s_img_smooth_aa;
		s_img_comp_dirty = true;
		s_img_dirty = true;
		return;
	}
	if (p_id == 55) {
		int tidx = (s_img_selected_shape >= 0 && s_img_selected_shape < (int)s_img_shapes.size())
			? s_img_selected_shape
			: ((int)s_img_shapes.size() - 1);
		if (tidx >= 0 && s_img_shapes[tidx].kind == IMG_SHAPE_TRIANGLE) {
			_img_push_undo();
			int next_o = (s_img_shapes[tidx].orient + 1) & 3;
			s_img_shapes[tidx].orient = next_o;
			s_img_tri_orient = next_o;
			s_img_comp_dirty = true;
			s_img_dirty = true;
		} else {
			s_img_tri_orient = (s_img_tri_orient + 1) & 3;
		}
		return;
	}
	if (p_id == 60 && s_img_selected_shape >= 0 && s_img_selected_shape + 1 < (int)s_img_shapes.size()) {
		_img_push_undo();
		SWAP(s_img_shapes[s_img_selected_shape], s_img_shapes[s_img_selected_shape + 1]);
		s_img_selected_shape++;
		s_img_comp_dirty = true;
		s_img_dirty = true;
		return;
	}
	if (p_id == 61 && s_img_selected_shape > 0 && s_img_selected_shape < (int)s_img_shapes.size()) {
		_img_push_undo();
		SWAP(s_img_shapes[s_img_selected_shape], s_img_shapes[s_img_selected_shape - 1]);
		s_img_selected_shape--;
		s_img_comp_dirty = true;
		s_img_dirty = true;
		return;
	}
	if (p_id == 62 && s_img_selected_shape >= 0 && s_img_selected_shape < (int)s_img_shapes.size()) {
		_img_push_undo();
		ImgShape copy = s_img_shapes[s_img_selected_shape];
		copy.p0 += Vector2(2.0f, 2.0f);
		copy.p1 += Vector2(2.0f, 2.0f);
		s_img_shapes.push_back(copy);
		s_img_selected_shape = (int)s_img_shapes.size() - 1;
		s_img_comp_dirty = true;
		s_img_dirty = true;
		return;
	}
	if (p_id == 63 && s_img_selected_shape >= 0 && s_img_selected_shape < (int)s_img_shapes.size()) {
		_img_push_undo();
		s_img_shapes.remove_at(s_img_selected_shape);
		s_img_selected_shape = MIN(s_img_selected_shape, (int)s_img_shapes.size() - 1);
		s_img_comp_dirty = true;
		s_img_dirty = true;
		return;
	}
	if (p_id == 64 && !s_img_open_name.is_empty()) {
		r_action_out = 3;
		return;
	}
}

bool editor_img_handle_mouse_button(const InputEvent& p_event, const Rect2& p_vp,
	const Rect2& p_right_dock, bool p_show_right_dock, const String& p_project_path,
	const String& p_subdir, int& r_action_out, String& r_log_msg)
{
	r_action_out = 0;
	r_log_msg = String();
	editor_img_ensure_default_canvas(p_project_path);

	const MouseButton btn = p_event.mouse_button.button_index;
	const bool pressed = p_event.is_pressed();
	const Point2 mpos = p_event.mouse_button.position;
	const bool in_vp = p_vp.has_point(mpos);
	const bool in_dock = p_show_right_dock && p_right_dock.has_point(mpos);

	if (pressed && (btn == MouseButton::WHEEL_UP || btn == MouseButton::WHEEL_DOWN)) {
		if (in_vp && s_img_canvas_area.has_point(mpos)) {
			s_img_zoom_auto = false;
			s_img_zoom = CLAMP(s_img_zoom * (btn == MouseButton::WHEEL_UP ? 1.18f : 0.85f), 1.0f, 36.0f);
			return true;
		}
		if (in_dock) {
			int step = (btn == MouseButton::WHEEL_UP) ? -1 : 1;
			s_img_layer_scroll = CLAMP(s_img_layer_scroll + step, 0, MAX(0, (int)s_img_shapes.size() - 3));
			return true;
		}
	}

	if (btn == MouseButton::MIDDLE || (btn == MouseButton::RIGHT && s_img_tool != IMG_TOOL_BRUSH)) {
		if (pressed && in_vp && s_img_canvas_area.has_point(mpos)) {
			s_img_drag_mode = 5;
			s_img_zoom_auto = false;
			return true;
		}
		if (!pressed && s_img_drag_mode == 5) {
			s_img_drag_mode = 0;
			return true;
		}
	}

	// Right-click in Brush mode acts as quick pixel eraser!
	if (btn == MouseButton::RIGHT && s_img_tool == IMG_TOOL_BRUSH) {
		if (pressed && in_vp && s_img_canvas_area.has_point(mpos)) {
			Rect2 crect = _img_compute_canvas_screen_rect(s_img_canvas_area);
			Vector2 pxf = _img_screen_to_pixel_f(mpos, crect);
			Point2i pxi((int)Math::floor(pxf.x), (int)Math::floor(pxf.y));
			_img_push_undo();
			s_img_drag_mode = 4;
			s_img_pressed_btn = -99; // flag right-erase
			s_img_last_brush_px = pxi;
			_img_paint_segment(pxi, pxi, s_img_thickness, Color(0, 0, 0, 0), true, s_img_mirror_x);
			return true;
		}
		if (!pressed && s_img_drag_mode == 4 && s_img_pressed_btn == -99) {
			s_img_drag_mode = 0;
			s_img_pressed_btn = -1;
			return true;
		}
	}

	if (btn != MouseButton::LEFT) {
		return false;
	}

	if (!pressed) {
		if (s_img_name_tf.mouse_selecting) {
			ui_tf_handle_mouse_button(s_img_name_tf, p_event, s_img_last_font, s_img_last_bfont);
			return true;
		}
		bool handled = (s_img_drag_mode != 0 || s_img_drag_slider >= 0 || s_img_pressed_btn >= 0);
		if (s_img_pressed_btn >= 0) {
			int hit = _img_hit_test_button(mpos);
			if (hit == s_img_pressed_btn) {
				_img_execute_button(
					hit, p_event.is_shift_pressed(), p_project_path, p_subdir, r_action_out, r_log_msg);
			}
		}
		if (s_img_drag_mode == 1 && s_img_tool != IMG_TOOL_SELECT) {
			s_img_selected_shape = -1;
		}
		s_img_pressed_btn = -1;
		s_img_drag_slider = -1;
		s_img_drag_mode = 0;
		s_img_resize_handle = -1;
		return handled;
	}

	if (!in_vp && !in_dock) {
		s_img_name_focused = false;
		return false;
	}

	// 0. Editable Filename Box in Top Bar
	if (s_img_name_tf.rect.size.x > 4.0f &&
		ui_tf_handle_mouse_button(s_img_name_tf, p_event, s_img_last_font, s_img_last_bfont)) {
		s_img_name_focused = true;
		return true;
	}
	s_img_name_focused = false;

	// 1. Check Composer UI buttons (both center toolbars and right dock buttons)
	int hit_btn = _img_hit_test_button(mpos);
	if (hit_btn >= 0) {
		s_img_pressed_btn = hit_btn;
		s_img_hover_btn = hit_btn;
		return true;
	}

	// 2. Check Right Dock Swatches, RGBA Sliders, and Shape Layer Rows
	if (in_dock) {
		for (int i = 0; i < 24; i++) {
			if (s_img_swatch_rects[i].has_point(mpos)) {
				_img_set_active_color(k_img_palette[i], true);
				return true;
			}
		}
		for (int ch = 0; ch < 4; ch++) {
			if (s_img_slider_rects[ch].grow(3.0f).has_point(mpos)) {
				if (s_img_selected_shape >= 0 && s_img_selected_shape < (int)s_img_shapes.size()) {
					_img_push_undo();
				}
				s_img_drag_slider = ch;
				_img_update_slider_at(ch, mpos.x, false);
				return true;
			}
		}
		for (uint32_t i = 0; i < s_img_layer_rects.size(); i++) {
			if (s_img_layer_rects[i].second.has_point(mpos)) {
				s_img_selected_shape = s_img_layer_rects[i].first;
				s_img_tool = IMG_TOOL_SELECT;
				const ImgShape& sh = s_img_shapes[s_img_selected_shape];
				s_img_color = sh.color;
				s_img_filled = sh.filled;
				s_img_thickness = sh.thickness;
				s_img_mirror_x = sh.mirror_x;
				return true;
			}
		}
		return true;
	}

	// 3. Center Canvas Interactions
	if (!s_img_canvas_area.has_point(mpos) || s_img_base.is_null()) {
		return in_vp;
	}

	Rect2 crect = _img_compute_canvas_screen_rect(s_img_canvas_area);
	Vector2 pxf = _img_screen_to_pixel_f(mpos, crect);
	Point2i pxi((int)Math::floor(pxf.x), (int)Math::floor(pxf.y));

	// Alt + Click = Eyedropper anywhere on composited canvas!
	if (p_event.is_alt_pressed()) {
		if (s_img_comp_dirty || s_img_comp.is_null()) {
			_img_rebuild_composite();
		}
		if (s_img_comp.is_valid() && pxi.x >= 0 && pxi.x < s_img_comp->get_width() &&
			pxi.y >= 0 && pxi.y < s_img_comp->get_height()) {
			s_img_color = s_img_comp->get_pixel(pxi.x, pxi.y);
			r_log_msg = vformat("Sampled pixel (%d, %d) RGBA(%.2f, %.2f, %.2f, %.2f)",
				pxi.x, pxi.y, s_img_color.r, s_img_color.g, s_img_color.b, s_img_color.a);
		}
		return true;
	}

	// Check corner resize handles of currently selected shape when in Select tool
	if (s_img_tool == IMG_TOOL_SELECT && s_img_selected_shape >= 0 &&
		s_img_selected_shape < (int)s_img_shapes.size()) {
		const ImgShape& sh = s_img_shapes[s_img_selected_shape];
		Vector2 sp0 = crect.position + sh.p0 * s_img_zoom;
		Vector2 sp1 = crect.position + sh.p1 * s_img_zoom;
		Rect2 sbox(Point2(MIN(sp0.x, sp1.x), MIN(sp0.y, sp1.y)),
			Size2(MAX(2.0f, std::abs(sp1.x - sp0.x)), MAX(2.0f, std::abs(sp1.y - sp0.y))));
		const Point2 corners[4] = {
			sbox.position,
			Point2(sbox.position.x + sbox.size.x, sbox.position.y),
			Point2(sbox.position.x, sbox.position.y + sbox.size.y),
			sbox.position + sbox.size,
		};
		for (int c = 0; c < 4; c++) {
			if (mpos.distance_to(corners[c]) <= 8.0f) {
				_img_push_undo();
				// Normalize p0 <= p1 for box shapes before corner resize
				if (sh.kind != IMG_SHAPE_LINE) {
					Vector2 np0(MIN(sh.p0.x, sh.p1.x), MIN(sh.p0.y, sh.p1.y));
					Vector2 np1(MAX(sh.p0.x, sh.p1.x), MAX(sh.p0.y, sh.p1.y));
					s_img_shapes[s_img_selected_shape].p0 = np0;
					s_img_shapes[s_img_selected_shape].p1 = np1;
				}
				s_img_drag_mode = 3;
				s_img_resize_handle = c;
				s_img_drag_start_px = pxf;
				s_img_drag_orig_p0 = s_img_shapes[s_img_selected_shape].p0;
				s_img_drag_orig_p1 = s_img_shapes[s_img_selected_shape].p1;
				return true;
			}
		}
	}

	if (s_img_tool == IMG_TOOL_SELECT) {
		// Pick topmost shape hit at pxf
		int picked = -1;
		for (int i = (int)s_img_shapes.size() - 1; i >= 0; i--) {
			const ImgShape& sh = s_img_shapes[i];
			bool hit = _img_shape_hit_single(sh, pxf.x, pxf.y) ||
				(sh.mirror_x && _img_shape_hit_single(sh, (float)s_img_base->get_width() - pxf.x, pxf.y));
			if (!hit) {
				Rect2 bb(Point2(MIN(sh.p0.x, sh.p1.x), MIN(sh.p0.y, sh.p1.y)),
					Size2(std::abs(sh.p1.x - sh.p0.x), std::abs(sh.p1.y - sh.p0.y)));
				hit = bb.grow(0.75f).has_point(pxf);
			}
			if (hit) {
				picked = i;
				break;
			}
		}
		s_img_selected_shape = picked;
		if (picked >= 0) {
			_img_push_undo();
			const ImgShape& sh = s_img_shapes[picked];
			s_img_color = sh.color;
			s_img_filled = sh.filled;
			s_img_thickness = sh.thickness;
			s_img_mirror_x = sh.mirror_x;
			s_img_drag_mode = 2;
			s_img_drag_start_px = pxf;
			s_img_drag_orig_p0 = sh.p0;
			s_img_drag_orig_p1 = sh.p1;
		}
		return true;
	}

	if (s_img_tool >= IMG_TOOL_RECT && s_img_tool <= IMG_TOOL_LINE) {
		_img_push_undo();
		Vector2 snapped(Math::round(pxf.x), Math::round(pxf.y));
		Vector2 init_end = (s_img_tool == IMG_TOOL_LINE)
			? (snapped + Vector2(1.0f, 0.0f))
			: (snapped + Vector2(1.0f, 1.0f));
		ImgShape sh = {s_img_tool, snapped, init_end, s_img_color, s_img_filled,
			s_img_thickness, s_img_mirror_x, s_img_tri_orient};
		s_img_shapes.push_back(sh);
		s_img_selected_shape = (int)s_img_shapes.size() - 1;
		s_img_drag_mode = 1;
		s_img_drag_start_px = snapped;
		s_img_comp_dirty = true;
		s_img_dirty = true;
		return true;
	}

	if (s_img_tool == IMG_TOOL_BRUSH || s_img_tool == IMG_TOOL_ERASER) {
		_img_push_undo();
		s_img_selected_shape = -1;
		s_img_drag_mode = 4;
		s_img_last_brush_px = pxi;
		_img_paint_segment(
			pxi, pxi, s_img_thickness, s_img_color, s_img_tool == IMG_TOOL_ERASER, s_img_mirror_x);
		return true;
	}

	if (s_img_tool == IMG_TOOL_FILL) {
		if (pxi.x >= 0 && pxi.x < s_img_base->get_width() &&
			pxi.y >= 0 && pxi.y < s_img_base->get_height()) {
			_img_push_undo();
			_img_flood_fill(pxi.x, pxi.y, s_img_color);
		}
		return true;
	}

	return true;
}

bool editor_img_handle_mouse_motion(const InputEvent& p_event, Vector2 p_delta, const Rect2& p_vp,
	const Rect2& p_right_dock, bool p_show_right_dock)
{
	(void)p_vp;
	(void)p_right_dock;
	(void)p_show_right_dock;
	if (s_img_base.is_null()) {
		return false;
	}
	const Point2 mpos = p_event.mouse_motion.position;
	bool changed = ui_tf_handle_mouse_motion(s_img_name_tf, p_event, s_img_last_font, s_img_last_bfont);

	int prev_hov = s_img_hover_btn;
	s_img_hover_btn = _img_hit_test_button(mpos);
	if (s_img_hover_btn != prev_hov) {
		changed = true;
	}

	Rect2 crect = _img_compute_canvas_screen_rect(s_img_canvas_area);
	if (s_img_canvas_area.has_point(mpos)) {
		Vector2 pxf = _img_screen_to_pixel_f(mpos, crect);
		Point2i pxi((int)Math::floor(pxf.x), (int)Math::floor(pxf.y));
		bool inside = (pxi.x >= 0 && pxi.x < s_img_base->get_width() &&
			pxi.y >= 0 && pxi.y < s_img_base->get_height());
		if (inside != s_img_hover_in_canvas || (inside && pxi != s_img_hover_px)) {
			s_img_hover_in_canvas = inside;
			s_img_hover_px = pxi;
			changed = true;
		}
	} else if (s_img_hover_in_canvas) {
		s_img_hover_in_canvas = false;
		changed = true;
	}

	if (s_img_drag_slider >= 0) {
		_img_update_slider_at(s_img_drag_slider, mpos.x, false);
		return true;
	}

	if (s_img_drag_mode == 5) {
		s_img_pan += p_delta;
		return true;
	}

	Vector2 pxf = _img_screen_to_pixel_f(mpos, crect);

	if (s_img_drag_mode == 1 && s_img_selected_shape >= 0 &&
		s_img_selected_shape < (int)s_img_shapes.size()) {
		ImgShape& sh = s_img_shapes[s_img_selected_shape];
		Vector2 end_pt(Math::round(pxf.x), Math::round(pxf.y));
		Vector2 d = end_pt - s_img_drag_start_px;

		if (p_event.is_shift_pressed()) {
			if (sh.kind == IMG_SHAPE_LINE) {
				float ang = std::round(std::atan2(d.y, d.x) / (Math::PI * 0.25f)) * (Math::PI * 0.25f);
				float len = d.length();
				end_pt = (s_img_drag_start_px + Vector2(std::cos(ang), std::sin(ang)) * len).round();
			} else {
				float side = MAX(std::abs(d.x), std::abs(d.y));
				end_pt = s_img_drag_start_px +
					Vector2(d.x < 0.0f ? -side : side, d.y < 0.0f ? -side : side);
			}
		}

		if (sh.kind == IMG_SHAPE_TRIANGLE) {
			if (std::abs(d.x) > std::abs(d.y) * 2.5f && std::abs(d.x) >= 3.0f) {
				sh.orient = (d.x >= 0.0f) ? 1 : 3;
			} else if (std::abs(d.y) >= 2.0f) {
				sh.orient = (d.y <= 0.0f) ? 0 : 2;
			}
		}

		if (sh.kind != IMG_SHAPE_LINE) {
			if (std::abs(end_pt.x - s_img_drag_start_px.x) < 1.0f) {
				end_pt.x = s_img_drag_start_px.x + 1.0f;
			}
			if (std::abs(end_pt.y - s_img_drag_start_px.y) < 1.0f) {
				end_pt.y = s_img_drag_start_px.y + 1.0f;
			}
		}
		sh.p0 = s_img_drag_start_px;
		sh.p1 = end_pt;
		s_img_comp_dirty = true;
		s_img_dirty = true;
		return true;
	}

	if (s_img_drag_mode == 2 && s_img_selected_shape >= 0 &&
		s_img_selected_shape < (int)s_img_shapes.size()) {
		Vector2 delta_px = (pxf - s_img_drag_start_px).round();
		s_img_shapes[s_img_selected_shape].p0 = s_img_drag_orig_p0 + delta_px;
		s_img_shapes[s_img_selected_shape].p1 = s_img_drag_orig_p1 + delta_px;
		s_img_comp_dirty = true;
		s_img_dirty = true;
		return true;
	}

	if (s_img_drag_mode == 3 && s_img_selected_shape >= 0 &&
		s_img_selected_shape < (int)s_img_shapes.size()) {
		ImgShape& sh = s_img_shapes[s_img_selected_shape];
		Vector2 cur_px(Math::round(pxf.x), Math::round(pxf.y));
		Vector2 p0 = s_img_drag_orig_p0;
		Vector2 p1 = s_img_drag_orig_p1;
		if (s_img_resize_handle == 0) {
			p0 = cur_px;
		} else if (s_img_resize_handle == 1) {
			p1.x = cur_px.x;
			p0.y = cur_px.y;
		} else if (s_img_resize_handle == 2) {
			p0.x = cur_px.x;
			p1.y = cur_px.y;
		} else if (s_img_resize_handle == 3) {
			p1 = cur_px;
		}
		sh.p0 = p0;
		sh.p1 = p1;
		s_img_comp_dirty = true;
		s_img_dirty = true;
		return true;
	}

	if (s_img_drag_mode == 4) {
		Point2i pxi((int)Math::floor(pxf.x), (int)Math::floor(pxf.y));
		bool erase = (s_img_tool == IMG_TOOL_ERASER) || (s_img_pressed_btn == -99);
		_img_paint_segment(s_img_last_brush_px, pxi, s_img_thickness, s_img_color, erase, s_img_mirror_x);
		s_img_last_brush_px = pxi;
		return true;
	}

	return changed;
}

bool editor_img_handle_key(const InputEvent& p_event, const String& p_project_path,
	const String& p_subdir, int& r_action_out, String& r_log_msg)
{
	r_action_out = 0;
	r_log_msg = String();
	if (p_event.type != InputEventType::KEY || !p_event.is_pressed()) {
		return false;
	}
	const Key code = (p_event.key.keycode != Key::NONE) ? p_event.key.keycode : p_event.key.physical_keycode;
	const bool mod = p_event.is_ctrl_pressed() || p_event.is_meta_pressed();
	const bool shift = p_event.is_shift_pressed();

	if (s_img_name_focused) {
		if (code == Key::ESCAPE) {
			s_img_name_focused = false;
			return true;
		}
		if (code == Key::ENTER || code == Key::KP_ENTER) {
			s_img_name_focused = false;
			String saved;
			bool is_new = false;
			if (editor_img_save(p_project_path, p_subdir, saved, is_new, r_log_msg)) {
				r_action_out = is_new ? 2 : 1;
			}
			return true;
		}
		ui_tf_handle_key(s_img_name_tf, p_event, '|');
		return true;
	}

	if (mod && code == Key::Z) {
		return shift ? _img_do_redo() : _img_do_undo();
	}
	if (mod && code == Key::Y) {
		return _img_do_redo();
	}
	if (mod && code == Key::D) {
		_img_execute_button(62, shift, p_project_path, p_subdir, r_action_out, r_log_msg);
		return true;
	}
	if (mod) {
		return false;
	}

	// Single-key tool shortcuts & selected shape manipulation
	switch (code) {
	case Key::V:
		s_img_tool = IMG_TOOL_SELECT;
		return true;
	case Key::R:
		s_img_tool = IMG_TOOL_RECT;
		s_img_selected_shape = -1;
		return true;
	case Key::C:
		s_img_tool = IMG_TOOL_ELLIPSE;
		s_img_selected_shape = -1;
		return true;
	case Key::T:
		s_img_tool = IMG_TOOL_TRIANGLE;
		s_img_selected_shape = -1;
		return true;
	case Key::D:
		s_img_tool = IMG_TOOL_DIAMOND;
		s_img_selected_shape = -1;
		return true;
	case Key::L:
		s_img_tool = IMG_TOOL_LINE;
		s_img_selected_shape = -1;
		return true;
	case Key::B:
		s_img_tool = IMG_TOOL_BRUSH;
		s_img_selected_shape = -1;
		return true;
	case Key::E:
		s_img_tool = IMG_TOOL_ERASER;
		s_img_selected_shape = -1;
		return true;
	case Key::G:
		s_img_tool = IMG_TOOL_FILL;
		s_img_selected_shape = -1;
		return true;
	case Key::M:
		_img_execute_button(53, shift, p_project_path, p_subdir, r_action_out, r_log_msg);
		return true;
	case Key::O:
		_img_execute_button(55, shift, p_project_path, p_subdir, r_action_out, r_log_msg);
		return true;
	case Key::BRACKETLEFT:
		_img_execute_button(61, shift, p_project_path, p_subdir, r_action_out, r_log_msg);
		return true;
	case Key::BRACKETRIGHT:
		_img_execute_button(60, shift, p_project_path, p_subdir, r_action_out, r_log_msg);
		return true;
	case Key::KEY_DELETE:
	case Key::BACKSPACE:
		if (s_img_selected_shape >= 0 && s_img_selected_shape < (int)s_img_shapes.size()) {
			_img_execute_button(63, shift, p_project_path, p_subdir, r_action_out, r_log_msg);
			return true;
		}
		break;
	case Key::LEFT:
	case Key::RIGHT:
	case Key::UP:
	case Key::DOWN:
		if (s_img_selected_shape >= 0 && s_img_selected_shape < (int)s_img_shapes.size()) {
			_img_push_undo();
			float step = shift ? 4.0f : 1.0f;
			Vector2 d;
			if (code == Key::LEFT) {
				d.x = -step;
			} else if (code == Key::RIGHT) {
				d.x = step;
			} else if (code == Key::UP) {
				d.y = -step;
			} else {
				d.y = step;
			}
			s_img_shapes[s_img_selected_shape].p0 += d;
			s_img_shapes[s_img_selected_shape].p1 += d;
			s_img_comp_dirty = true;
			s_img_dirty = true;
			return true;
		}
		break;
	default:
		break;
	}
	return false;
}

// ---------------------------------------------------------------------------
// Add Primitive Palette Modal (2D / 3D / Lighting & Cameras / Audio & Utility)
// ---------------------------------------------------------------------------

namespace
{

enum PrimTab
{
	PRIM_TAB_2D = 0,
	PRIM_TAB_3D = 1,
	PRIM_TAB_LIGHT_CAM = 2,
	PRIM_TAB_AUDIO_UTIL = 3,
	PRIM_TAB_COUNT = 4
};

enum PrimLang
{
	PRIM_LANG_C = 0,
	PRIM_LANG_CPP = 1,
	PRIM_LANG_RUST = 2,
	PRIM_LANG_LUA = 3,
	PRIM_LANG_COUNT = 4
};

struct PrimCatalogItem
{
	PrimTab tab;
	const char* label;
	const char* subtitle;
	const char* type_name;
	const char* name_prefix;
	float def_w;
	float def_h;
	float col_r;
	float col_g;
	float col_b;
	bool is_3d;
	const char* code_c;
	const char* code_cpp;
	const char* code_rust;
	const char* code_lua;
};

static const PrimCatalogItem k_prim_catalog[] = {
	// --- Tab 0: 2D Primitives ---
	{ PRIM_TAB_2D, "Sprite2D", "2D textured or tinted quad", "Sprite2D", "Sprite2D", 88.0f, 72.0f, 0.22f, 0.78f, 0.96f, false,
	  "VltrNode spr = vltr_sprite2d_create(\"Sprite2D\", tex, root);\nvltr_node2d_set_position(spr, 320.0f, 240.0f);",
	  "Sprite2D* spr = memnew(Sprite2D);\nspr->set_position(Point2(320.0f, 240.0f));\nroot->add_child(spr);",
	  "let spr = (api.vltr_sprite2d_create)(c\"Sprite2D\".as_ptr(), tex, root);\n(api.vltr_node2d_set_position)(spr, 320.0, 240.0);",
	  "local spr = vltr.spawn_sprite2d(\"Sprite2D\", \"res://icon.png\", 320, 240, 64, 64)" },
	{ PRIM_TAB_2D, "Rect2D", "2D filled rectangle primitive", "Rect2D", "Rect2D", 96.0f, 64.0f, 0.28f, 0.86f, 0.64f, false,
	  "vltr_draw_rect(canvas, -48.0f, -32.0f, 96.0f, 64.0f, 0.28f, 0.86f, 0.64f, 1.0f, true, -1.0f);",
	  "canvas->draw_rect(Rect2(-48.0f, -32.0f, 96.0f, 64.0f), Color(0.28f, 0.86f, 0.64f));",
	  "(api.vltr_draw_rect)(canvas, -48.0, -32.0, 96.0, 64.0, 0.28, 0.86, 0.64, 1.0, true, -1.0);",
	  "self:draw_rect(-48, -32, 96, 64, 0.28, 0.86, 0.64, 1.0)" },
	{ PRIM_TAB_2D, "Circle2D", "2D circle / arc canvas shape", "Circle2D", "Circle2D", 72.0f, 72.0f, 0.98f, 0.72f, 0.24f, false,
	  "vltr_draw_circle_ex(canvas, 0.0f, 0.0f, 36.0f, 0.98f, 0.72f, 0.24f, 1.0f, true, -1.0f);",
	  "canvas->draw_circle(Point2(), 36.0f, Color(0.98f, 0.72f, 0.24f));",
	  "(api.vltr_draw_circle_ex)(canvas, 0.0, 0.0, 36.0, 0.98, 0.72, 0.24, 1.0, true, -1.0);",
	  "self:draw_circle(0, 0, 36, 0.98, 0.72, 0.24, 1.0)" },
	{ PRIM_TAB_2D, "Triangle2D", "2D polygon / triangle primitive", "Triangle2D", "Triangle2D", 76.0f, 72.0f, 0.96f, 0.42f, 0.56f, false,
	  "vltr_draw_triangle(canvas, 0.0f, -36.0f, 38.0f, 36.0f, -38.0f, 36.0f, 0.96f, 0.42f, 0.56f, 1.0f, true, -1.0f);",
	  "vltr_draw_triangle(canvas_h, 0.0f, -36.0f, 38.0f, 36.0f, -38.0f, 36.0f, 0.96f, 0.42f, 0.56f, 1.0f, true, -1.0f);",
	  "(api.vltr_draw_triangle)(canvas, 0.0, -36.0, 38.0, 36.0, -38.0, 36.0, 0.96, 0.42, 0.56, 1.0, true, -1.0);",
	  "self:draw_triangle(0, -36, 38, 36, -38, 36, 0.96, 0.42, 0.56, 1.0)" },
	{ PRIM_TAB_2D, "Camera2D", "2D scrolling & zoom camera", "Camera2D", "Camera2D", 96.0f, 60.0f, 0.58f, 0.74f, 0.98f, false,
	  "VltrNode cam2 = vltr_camera2d_create(\"Camera2D\", true, root);\nvltr_node2d_set_position(cam2, 576.0f, 324.0f);",
	  "Camera2D* cam2 = memnew(Camera2D);\ncam2->set_position(Point2(576.0f, 324.0f));\nroot->add_child(cam2);\ncam2->make_current();",
	  "let cam2 = (api.vltr_camera2d_create)(c\"Camera2D\".as_ptr(), true, root);",
	  "local cam2 = vltr.spawn_node2d(\"Camera2D\", 576, 324)" },
	{ PRIM_TAB_2D, "StaticBody2D", "Immovable 2D floor / wall collider", "StaticBody2D", "Wall2D", 220.0f, 32.0f, 0.34f, 0.44f, 0.56f, false,
	  "VltrNode wall = vltr_body2d_create_box(\"Wall2D\", VLTR_BODY_STATIC, 576.0f, 600.0f, 800.0f, 32.0f, root);",
	  "VltrNode wall = vltr_body2d_create_box(\"Wall2D\", VLTR_BODY_STATIC, 576.0f, 600.0f, 800.0f, 32.0f, VLTR_NULL_NODE);",
	  "let wall = (api.vltr_body2d_create_box)(c\"Wall2D\".as_ptr(), 0, 576.0, 600.0, 800.0, 32.0, root);",
	  "local wall = vltr.spawn_body2d(\"static\", \"Wall2D\", 576, 600, 800, 32)" },
	{ PRIM_TAB_2D, "CharacterBody2D", "2D move_and_slide player collider", "CharacterBody2D", "Player2D", 48.0f, 72.0f, 0.24f, 0.88f, 0.96f, false,
	  "VltrNode player = vltr_body2d_create_capsule(\"Player2D\", VLTR_BODY_CHARACTER, 300.0f, 200.0f, 20.0f, 64.0f, root);",
	  "VltrNode player = vltr_body2d_create_capsule(\"Player2D\", VLTR_BODY_CHARACTER, 300.0f, 200.0f, 20.0f, 64.0f, VLTR_NULL_NODE);",
	  "let player = (api.vltr_body2d_create_capsule)(c\"Player2D\".as_ptr(), 2, 300.0, 200.0, 20.0, 64.0, root);",
	  "local player = vltr.spawn_body2d(\"character\", \"Player2D\", 300, 200, 40, 64)" },
	{ PRIM_TAB_2D, "RigidBody2D", "Dynamic 2D physics box", "RigidBody2D", "Crate2D", 56.0f, 56.0f, 0.94f, 0.62f, 0.26f, false,
	  "VltrNode crate = vltr_body2d_create_box(\"Crate2D\", VLTR_BODY_RIGID, 400.0f, 120.0f, 48.0f, 48.0f, root);",
	  "VltrNode crate = vltr_body2d_create_box(\"Crate2D\", VLTR_BODY_RIGID, 400.0f, 120.0f, 48.0f, 48.0f, VLTR_NULL_NODE);",
	  "let crate = (api.vltr_body2d_create_box)(c\"Crate2D\".as_ptr(), 1, 400.0, 120.0, 48.0, 48.0, root);",
	  "local crate = vltr.spawn_body2d(\"rigid\", \"Crate2D\", 400, 120, 48, 48)" },
	{ PRIM_TAB_2D, "CircleBody2D", "Dynamic 2D physics ball + raycast", "CircleBody2D", "Ball2D", 52.0f, 52.0f, 0.98f, 0.84f, 0.28f, false,
	  "VltrNode ball = vltr_body2d_create_circle(\"Ball2D\", VLTR_BODY_RIGID, 420.0f, 100.0f, 24.0f, root);",
	  "VltrNode ball = vltr_body2d_create_circle(\"Ball2D\", VLTR_BODY_RIGID, 420.0f, 100.0f, 24.0f, VLTR_NULL_NODE);",
	  "let ball = (api.vltr_body2d_create_circle)(c\"Ball2D\".as_ptr(), 1, 420.0, 100.0, 24.0, root);",
	  "local ball = vltr.spawn_body2d(\"rigid\", \"Ball2D\", 420, 100, 48, 48, \"circle\")" },

	// --- Tab 1: 3D Shapes & Physics ---
	{ PRIM_TAB_3D, "Box3D", "3D PBR box mesh", "Box3D", "Box3D", 140.0f, 100.0f, 0.24f, 0.78f, 0.96f, true,
	  "VltrNode box = vltr_mesh3d_create_box(\"Box3D\", 1.6f, 1.6f, 1.6f, mat, root);\nvltr_node3d_set_position(box, 0.0f, 1.0f, 0.0f);",
	  "MeshInstance3D* box = vltr::spawn_box_3d(root, \"Box3D\", Vector3(0, 1, 0), Vector3(1.6f, 1.6f, 1.6f), Color(0.24f, 0.78f, 0.96f));",
	  "let box_n = (api.vltr_mesh3d_create_box)(c\"Box3D\".as_ptr(), 1.6, 1.6, 1.6, mat, root);",
	  "local box = vltr.spawn_box3d(\"Box3D\", 0, 1, 0, 1.6, 1.6, 1.6, 0.24, 0.78, 0.96)" },
	{ PRIM_TAB_3D, "Sphere3D", "3D PBR UV sphere mesh", "Sphere3D", "Sphere3D", 120.0f, 100.0f, 0.98f, 0.68f, 0.24f, true,
	  "VltrNode sph = vltr_mesh3d_create_sphere(\"Sphere3D\", 0.8f, mat, root);\nvltr_node3d_set_position(sph, 0.0f, 1.0f, 0.0f);",
	  "MeshInstance3D* sph = vltr::spawn_sphere_3d(root, \"Sphere3D\", Vector3(0, 1, 0), 0.8f, Color(0.98f, 0.68f, 0.24f));",
	  "let sph = (api.vltr_mesh3d_create_sphere)(c\"Sphere3D\".as_ptr(), 0.8, mat, root);",
	  "local sph = vltr.spawn_sphere3d(\"Sphere3D\", 0, 1, 0, 0.8, 0.98, 0.68, 0.24)" },
	{ PRIM_TAB_3D, "Capsule3D", "3D PBR capsule mesh", "Capsule3D", "Capsule3D", 96.0f, 140.0f, 0.30f, 0.90f, 0.72f, true,
	  "VltrNode cap = vltr_mesh3d_create_capsule(\"Capsule3D\", 0.45f, 1.8f, mat, root);\nvltr_node3d_set_position(cap, 0.0f, 1.1f, 0.0f);",
	  "MeshInstance3D* cap = vltr::spawn_capsule_3d(root, \"Capsule3D\", Vector3(0, 1.1f, 0), 0.45f, 1.8f, Color(0.30f, 0.90f, 0.72f));",
	  "let cap = (api.vltr_mesh3d_create_capsule)(c\"Capsule3D\".as_ptr(), 0.45, 1.8, mat, root);",
	  "local cap = vltr.spawn_capsule3d(\"Capsule3D\", 0, 1.1, 0, 0.45, 1.8, 0.30, 0.90, 0.72)" },
	{ PRIM_TAB_3D, "Cylinder3D", "3D PBR cylinder pillar mesh", "Cylinder3D", "Cylinder3D", 110.0f, 130.0f, 0.44f, 0.84f, 0.56f, true,
	  "VltrNode cyl = vltr_mesh3d_create_cylinder(\"Cylinder3D\", 0.6f, 0.6f, 2.0f, 24, mat, root);\nvltr_node3d_set_position(cyl, 0.0f, 1.0f, 0.0f);",
	  "MeshInstance3D* cyl = vltr::spawn_cylinder_3d(root, \"Cylinder3D\", Vector3(0, 1, 0), 0.6f, 0.6f, 2.0f, Color(0.44f, 0.84f, 0.56f));",
	  "let cyl = (api.vltr_mesh3d_create_cylinder)(c\"Cylinder3D\".as_ptr(), 0.6, 0.6, 2.0, 24, mat, root);",
	  "local cyl = vltr.spawn_cylinder3d(\"Cylinder3D\", 0, 1, 0, 0.6, 0.6, 2.0, 0.44, 0.84, 0.56)" },
	{ PRIM_TAB_3D, "Cone3D", "3D tapered cone mesh (top_r = 0)", "Cone3D", "Cone3D", 120.0f, 130.0f, 0.96f, 0.42f, 0.32f, true,
	  "VltrNode cone = vltr_mesh3d_create_cylinder(\"Cone3D\", 0.0f, 0.8f, 2.0f, 24, mat, root);\nvltr_node3d_set_position(cone, 0.0f, 1.0f, 0.0f);",
	  "MeshInstance3D* cone = vltr::spawn_cone_3d(root, \"Cone3D\", Vector3(0, 1, 0), 0.8f, 2.0f, Color(0.96f, 0.42f, 0.32f));",
	  "let cone = (api.vltr_mesh3d_create_cylinder)(c\"Cone3D\".as_ptr(), 0.0, 0.8, 2.0, 24, mat, root);",
	  "local cone = vltr.spawn_cone3d(\"Cone3D\", 0, 1, 0, 0.8, 2.0, 0.96, 0.42, 0.32)" },
	{ PRIM_TAB_3D, "Prism3D", "3D wedge / ramp prism mesh", "Prism3D", "Prism3D", 140.0f, 100.0f, 0.72f, 0.48f, 0.96f, true,
	  "VltrNode ramp = vltr_mesh3d_create_prism(\"Prism3D\", 0.5f, 2.0f, 1.5f, 2.0f, mat, root);\nvltr_node3d_set_position(ramp, 0.0f, 0.75f, 0.0f);",
	  "MeshInstance3D* ramp = vltr::spawn_prism_3d(root, \"Prism3D\", Vector3(0, 0.75f, 0), Vector3(2.0f, 1.5f, 2.0f), 0.5f, Color(0.72f, 0.48f, 0.96f));",
	  "let ramp = (api.vltr_mesh3d_create_prism)(c\"Prism3D\".as_ptr(), 0.5, 2.0, 1.5, 2.0, mat, root);",
	  "local ramp = vltr.spawn_prism3d(\"Prism3D\", 0, 0.75, 0, 2.0, 1.5, 2.0, 0.5, 0.72, 0.48, 0.96)" },
	{ PRIM_TAB_3D, "Torus3D", "3D ring / portal torus mesh", "Torus3D", "Torus3D", 140.0f, 80.0f, 0.98f, 0.80f, 0.22f, true,
	  "VltrNode ring = vltr_mesh3d_create_torus(\"Torus3D\", 0.55f, 1.0f, 32, 16, mat, root);\nvltr_node3d_set_position(ring, 0.0f, 1.2f, 0.0f);",
	  "MeshInstance3D* ring = vltr::spawn_torus_3d(root, \"Torus3D\", Vector3(0, 1.2f, 0), 0.55f, 1.0f, Color(0.98f, 0.80f, 0.22f));",
	  "let ring = (api.vltr_mesh3d_create_torus)(c\"Torus3D\".as_ptr(), 0.55, 1.0, 32, 16, mat, root);",
	  "local ring = vltr.spawn_torus3d(\"Torus3D\", 0, 1.2, 0, 0.55, 1.0, 0.98, 0.80, 0.22)" },
	{ PRIM_TAB_3D, "Plane3D", "3D ground plane / quad mesh", "Plane3D", "Floor3D", 220.0f, 220.0f, 0.20f, 0.24f, 0.30f, true,
	  "VltrNode plane = vltr_mesh3d_create_plane(\"Floor3D\", 20.0f, 20.0f, 1, 1, mat, root);",
	  "MeshInstance3D* plane = vltr::spawn_plane_3d(root, \"Floor3D\", Vector3(), Size2(20.0f, 20.0f), Color(0.20f, 0.24f, 0.30f));",
	  "let plane = (api.vltr_mesh3d_create_plane)(c\"Floor3D\".as_ptr(), 20.0, 20.0, 1, 1, mat, root);",
	  "local plane = vltr.spawn_plane3d(\"Floor3D\", 0, 0, 0, 20, 20, 0.20, 0.24, 0.30)" },
	{ PRIM_TAB_3D, "Text3D", "Extruded 3D title / label mesh", "Text3D", "Banner3D", 150.0f, 80.0f, 0.32f, 0.96f, 0.62f, true,
	  "VltrNode txt = vltr_mesh3d_create_text(\"Banner3D\", \"VOLTAIRE\", 32, 0.02f, 0.14f, mat, root);\nvltr_node3d_set_position(txt, 0.0f, 2.5f, 0.0f);",
	  "VltrNode txt = vltr_mesh3d_create_text(\"Banner3D\", \"VOLTAIRE\", 32, 0.02f, 0.14f, VLTR_NULL_RES, VLTR_NULL_NODE);",
	  "let txt = (api.vltr_mesh3d_create_text)(c\"Banner3D\".as_ptr(), c\"VOLTAIRE\".as_ptr(), 32, 0.02, 0.14, mat, root);",
	  "local txt = vltr.spawn_box3d(\"Banner3D\", 0, 2.5, 0, 2.4, 0.6, 0.2, 0.32, 0.96, 0.62)" },
	{ PRIM_TAB_3D, "StaticBody3D", "Jolt 3D static floor / obstacle", "StaticBody3D", "FloorBody3D", 280.0f, 280.0f, 0.24f, 0.30f, 0.38f, true,
	  "VltrNode floor3 = vltr_body3d_create_box(\"FloorBody3D\", VLTR_BODY_STATIC, 0.0f, -0.25f, 0.0f, 20.0f, 0.5f, 20.0f, mat, root);",
	  "VltrNode floor3 = vltr_body3d_create_box(\"FloorBody3D\", VLTR_BODY_STATIC, 0.0f, -0.25f, 0.0f, 20.0f, 0.5f, 20.0f, mat, VLTR_NULL_NODE);",
	  "let floor3 = (api.vltr_body3d_create_box)(c\"FloorBody3D\".as_ptr(), 0, 0.0, -0.25, 0.0, 20.0, 0.5, 20.0, mat, root);",
	  "local floor3 = vltr.spawn_box3d(\"FloorBody3D\", 0, -0.25, 0, 20, 0.5, 20, 0.24, 0.30, 0.38, \"static\")" },
	{ PRIM_TAB_3D, "CharacterBody3D", "Jolt 3D capsule player controller", "CharacterBody3D", "Player3D", 96.0f, 140.0f, 0.20f, 0.86f, 1.0f, true,
	  "VltrNode p3 = vltr_body3d_create_capsule(\"Player3D\", VLTR_BODY_CHARACTER, 0.0f, 1.2f, 0.0f, 0.42f, 1.7f, mat, root);",
	  "VltrNode p3 = vltr_body3d_create_capsule(\"Player3D\", VLTR_BODY_CHARACTER, 0.0f, 1.2f, 0.0f, 0.42f, 1.7f, mat, VLTR_NULL_NODE);",
	  "let p3 = (api.vltr_body3d_create_capsule)(c\"Player3D\".as_ptr(), 2, 0.0, 1.2, 0.0, 0.42, 1.7, mat, root);",
	  "local p3 = vltr.spawn_capsule3d(\"Player3D\", 0, 1.2, 0, 0.42, 1.7, 0.20, 0.86, 1.0, \"character\")" },
	{ PRIM_TAB_3D, "RigidBody3D", "Jolt 3D dynamic rigid body + raycast", "RigidBody3D", "Crate3D", 110.0f, 110.0f, 0.96f, 0.58f, 0.24f, true,
	  "VltrNode rb3 = vltr_body3d_create_box(\"Crate3D\", VLTR_BODY_RIGID, 0.0f, 4.0f, 0.0f, 1.0f, 1.0f, 1.0f, mat, root);",
	  "VltrNode rb3 = vltr_body3d_create_box(\"Crate3D\", VLTR_BODY_RIGID, 0.0f, 4.0f, 0.0f, 1.0f, 1.0f, 1.0f, mat, VLTR_NULL_NODE);",
	  "let rb3 = (api.vltr_body3d_create_box)(c\"Crate3D\".as_ptr(), 1, 0.0, 4.0, 0.0, 1.0, 1.0, 1.0, mat, root);",
	  "local rb3 = vltr.spawn_box3d(\"Crate3D\", 0, 4.0, 0, 1.0, 1.0, 1.0, 0.96, 0.58, 0.24, \"rigid\")" },

	// --- Tab 2: Lighting & Cameras ---
	{ PRIM_TAB_LIGHT_CAM, "DirectionalLight3D", "Sun / key directional shadow light", "DirectionalLight3D", "SunLight", 80.0f, 80.0f, 1.0f, 0.96f, 0.88f, true,
	  "VltrNode sun = vltr_light3d_create_directional(\"SunLight\", 1.0f, 0.96f, 0.88f, 1.4f, true, root);\nvltr_node3d_look_at_from(sun, 8.0f, 14.0f, 10.0f, 0.0f, 0.0f, 0.0f);",
	  "VltrNode sun = vltr_light3d_create_directional(\"SunLight\", 1.0f, 0.96f, 0.88f, 1.4f, true, VLTR_NULL_NODE);\nvltr_node3d_look_at_from(sun, 8.0f, 14.0f, 10.0f, 0.0f, 0.0f, 0.0f);",
	  "let sun = (api.vltr_light3d_create_directional)(c\"SunLight\".as_ptr(), 1.0, 0.96, 0.88, 1.4, true, root);",
	  "local sun = vltr.spawn_light3d(\"directional\", \"SunLight\", 8, 14, 10, 1.4, 1.0, 0.96, 0.88)" },
	{ PRIM_TAB_LIGHT_CAM, "OmniLight3D", "3D point / omni radial light", "OmniLight3D", "PointLight", 72.0f, 72.0f, 0.32f, 0.86f, 1.0f, true,
	  "VltrNode omni = vltr_light3d_create_omni(\"PointLight\", 0.0f, 3.0f, 0.0f, 0.32f, 0.86f, 1.0f, 2.2f, 16.0f, root);",
	  "VltrNode omni = vltr_light3d_create_omni(\"PointLight\", 0.0f, 3.0f, 0.0f, 0.32f, 0.86f, 1.0f, 2.2f, 16.0f, VLTR_NULL_NODE);",
	  "let omni = (api.vltr_light3d_create_omni)(c\"PointLight\".as_ptr(), 0.0, 3.0, 0.0, 0.32, 0.86, 1.0, 2.2, 16.0, root);",
	  "local omni = vltr.spawn_light3d(\"omni\", \"PointLight\", 0, 3, 0, 2.2, 0.32, 0.86, 1.0, 16.0)" },
	{ PRIM_TAB_LIGHT_CAM, "SpotLight3D", "3D cone spotlight with shadows", "SpotLight3D", "SpotLight", 76.0f, 76.0f, 1.0f, 0.78f, 0.36f, true,
	  "VltrNode spot = vltr_light3d_create_spot(\"SpotLight\", 0.0f, 6.0f, 4.0f, 1.0f, 0.78f, 0.36f, 3.0f, 22.0f, 38.0f, true, root);\nvltr_node3d_look_at_from(spot, 0.0f, 6.0f, 4.0f, 0.0f, 0.0f, 0.0f);",
	  "Light3D* spot = vltr::spawn_spot_light_3d(root, \"SpotLight\", Vector3(0, 6, 4), Vector3(), Color(1.0f, 0.78f, 0.36f), 3.0f, 22.0f, 38.0f);",
	  "let spot = (api.vltr_light3d_create_spot)(c\"SpotLight\".as_ptr(), 0.0, 6.0, 4.0, 1.0, 0.78, 0.36, 3.0, 22.0, 38.0, true, root);",
	  "local spot = vltr.spawn_light3d(\"spot\", \"SpotLight\", 0, 6, 4, 3.0, 1.0, 0.78, 0.36, 22.0)" },
	{ PRIM_TAB_LIGHT_CAM, "Camera3D", "3D perspective / ortho camera", "Camera3D", "MainCamera3D", 84.0f, 68.0f, 0.62f, 0.78f, 1.0f, true,
	  "VltrNode cam = vltr_camera3d_create(\"MainCamera3D\", 65.0f, 0.1f, 350.0f, true, root);\nvltr_node3d_look_at_from(cam, 0.0f, 6.0f, 11.0f, 0.0f, 1.0f, 0.0f);",
	  "VltrNode cam = vltr_camera3d_create(\"MainCamera3D\", 65.0f, 0.1f, 350.0f, true, VLTR_NULL_NODE);\nvltr_node3d_look_at_from(cam, 0.0f, 6.0f, 11.0f, 0.0f, 1.0f, 0.0f);",
	  "let cam = (api.vltr_camera3d_create)(c\"MainCamera3D\".as_ptr(), 65.0, 0.1, 350.0, true, root);",
	  "local cam = vltr.spawn_camera3d(\"MainCamera3D\", 0, 6, 11, 0, 1, 0, 65)" },
	{ PRIM_TAB_LIGHT_CAM, "WorldEnvironment", "Sky, fog, ACES tonemap, glow & SSAO", "WorldEnvironment", "WorldEnv", 96.0f, 64.0f, 0.10f, 0.16f, 0.28f, true,
	  "VltrNode env = vltr_environment_create(\"WorldEnv\", 0.05f, 0.08f, 0.13f, 0.30f, 0.38f, 0.50f, 0.65f, root);\nvltr_environment_set_fog(env, true, 0.08f, 0.12f, 0.20f, 0.008f);",
	  "VltrNode env = vltr_environment_create(\"WorldEnv\", 0.05f, 0.08f, 0.13f, 0.30f, 0.38f, 0.50f, 0.65f, VLTR_NULL_NODE);",
	  "let env = (api.vltr_environment_create)(c\"WorldEnv\".as_ptr(), 0.05, 0.08, 0.13, 0.30, 0.38, 0.50, 0.65, root);",
	  "vltr.setup_environment(0.05, 0.08, 0.13, 0.30, 0.38, 0.50, 0.65, true)" },

	// --- Tab 3: Audio & Utility ---
	{ PRIM_TAB_AUDIO_UTIL, "ToneSfxPlayer", "Procedural synth SFX player node", "ToneSfxPlayer", "SfxPlayer", 76.0f, 56.0f, 0.34f, 0.94f, 0.68f, false,
	  "vltr_audio_play_tone(VLTR_WAVE_SQUARE, 320.0f, 680.0f, 0.16f, 0.35f);",
	  "vltr_audio_play_tone(VLTR_WAVE_SQUARE, 320.0f, 680.0f, 0.16f, 0.35f);",
	  "(api.vltr_audio_play_tone)(1, 320.0, 680.0, 0.16, 0.35);",
	  "vltr.play_tone(\"square\", 320, 680, 0.16, 0.35)" },
	{ PRIM_TAB_AUDIO_UTIL, "SpatialAudio3D", "3D positional WAV/OGG/MP3 emitter", "ToneSfxPlayer", "Audio3D", 76.0f, 56.0f, 0.52f, 0.78f, 0.98f, true,
	  "VltrResource sfx = vltr_audio_load(\"res://sfx_jump.wav\", false);\nVltrNode ap3 = vltr_audio_player3d_create(\"Audio3D\", sfx, 10.0f, 45.0f, root);\nvltr_audio_player_play(ap3, 0.0f);",
	  "VltrResource sfx = vltr_audio_load(\"res://sfx_jump.wav\", false);\nVltrNode ap3 = vltr_audio_player3d_create(\"Audio3D\", sfx, 10.0f, 45.0f, VLTR_NULL_NODE);",
	  "let sfx = (api.vltr_audio_load)(c\"res://sfx_jump.wav\".as_ptr(), false);\nlet ap3 = (api.vltr_audio_player3d_create)(c\"Audio3D\".as_ptr(), sfx, 10.0, 45.0, root);",
	  "vltr.play_tone(\"sine\", 440, 660, 0.20, 0.35)" },
	{ PRIM_TAB_AUDIO_UTIL, "PhysicsRaycast", "3D & 2D line-of-sight ray query", "Box3D", "RayProbe", 64.0f, 64.0f, 0.98f, 0.44f, 0.44f, true,
	  "VltrRaycastHit3D hit;\nif (vltr_physics3d_raycast(ox, oy, oz, tx, ty, tz, 0xFFFFFFFFu, self_node, &hit)) {\n    /* hit.position[0..2], hit.normal[0..2], hit.collider */\n}",
	  "VltrRaycastHit3D hit;\nif (vltr_physics3d_raycast(ox, oy, oz, tx, ty, tz, 0xFFFFFFFFu, VLTR_NULL_NODE, &hit)) { }",
	  "let mut hit = VltrRaycastHit3D::default();\nif (api.vltr_physics3d_raycast)(ox, oy, oz, tx, ty, tz, 0xFFFF_FFFF, 0, &mut hit) { }",
	  "local node, hx, hy, hz, nx, ny, nz, dist = vltr.raycast3d(0, 5, 0, 0, -5, 0)" },
	{ PRIM_TAB_AUDIO_UTIL, "CustomMesh3D", "Procedural triangle / line GPU mesh", "Box3D", "ProcMesh3D", 120.0f, 100.0f, 0.84f, 0.52f, 0.98f, true,
	  "VltrNode cm = vltr_mesh3d_create_custom(\"ProcMesh\", VLTR_PRIMITIVE_TRIANGLES, pos9, nrm9, uv6, NULL, 3, NULL, 0, mat, root);",
	  "VltrNode cm = vltr_mesh3d_create_custom(\"ProcMesh\", VLTR_PRIMITIVE_TRIANGLES, pos9, nrm9, uv6, nullptr, 3, nullptr, 0, mat, VLTR_NULL_NODE);",
	  "let cm = (api.vltr_mesh3d_create_custom)(c\"ProcMesh\".as_ptr(), 3, pos.as_ptr(), nrm.as_ptr(), std::ptr::null(), std::ptr::null(), 3, std::ptr::null(), 0, mat, root);",
	  "local cm = vltr.spawn_prism3d(\"ProcMesh\", 0, 1, 0, 1.5, 1.5, 1.5, 0.5)" },
	{ PRIM_TAB_AUDIO_UTIL, "ProcTextureRGBA", "CPU pixel buffer -> GPU Texture2D", "Sprite2D", "ProcTex2D", 80.0f, 80.0f, 0.28f, 0.92f, 0.88f, false,
	  "VltrResource tex = vltr_texture2d_create_rgba(64, 64, rgba_bytes);\nvltr_material3d_set_texture(mat, tex, false);",
	  "VltrResource tex = vltr_texture2d_create_rgba(64, 64, rgba_bytes);",
	  "let tex = (api.vltr_texture2d_create_rgba)(64, 64, rgba.as_ptr());",
	  "local spr = vltr.spawn_sprite2d(\"ProcTex\", \"res://sprite.png\", 320, 240, 64, 64)" },
	{ PRIM_TAB_AUDIO_UTIL, "Timer & SaveIO", "Countdown callback timer & user:// save", "Timer", "GameTimer", 60.0f, 40.0f, 0.96f, 0.78f, 0.30f, false,
	  "VltrNode tmr = vltr_timer_create(\"SpawnTimer\", 1.5f, false, true, on_timer_cb, ctx, root);\nvltr_storage_write_text(\"user://save.json\", \"{\\\"score\\\":100}\");",
	  "VltrNode tmr = vltr_timer_create(\"SpawnTimer\", 1.5f, false, true, on_timer_cb, ctx, VLTR_NULL_NODE);",
	  "let tmr = (api.vltr_timer_create)(c\"SpawnTimer\".as_ptr(), 1.5, false, true, Some(on_timer), ctx, root);",
	  "-- Save data & query time:\nlocal t = vltr.time()" },
};

static constexpr int k_prim_catalog_count = (int)(sizeof(k_prim_catalog) / sizeof(k_prim_catalog[0]));

struct SfxPreset
{
	const char* label;
	const char* filename;
	int32_t waveform;
	float start_hz;
	float end_hz;
	float duration;
	float volume;
};

static const SfxPreset k_sfx_presets[5] = {
	{ "Jump",  "sfx_jump.wav",  VLTR_WAVE_SQUARE,   220.0f, 620.0f, 0.16f, 0.32f },
	{ "Laser", "sfx_laser.wav", VLTR_WAVE_SAWTOOTH, 880.0f, 190.0f, 0.15f, 0.30f },
	{ "Coin",  "sfx_coin.wav",  VLTR_WAVE_SINE,     660.0f, 1320.0f, 0.18f, 0.35f },
	{ "Boom",  "sfx_boom.wav",  VLTR_WAVE_NOISE,    240.0f, 60.0f,  0.34f, 0.42f },
	{ "Blip",  "sfx_blip.wav",  VLTR_WAVE_TRIANGLE, 520.0f, 520.0f, 0.09f, 0.34f },
};

struct PrimBtnRect
{
	int id = -1;
	Rect2 rect;
};

static bool s_prim_open = false;
static PrimTab s_prim_tab = PRIM_TAB_2D;
static PrimLang s_prim_lang = PRIM_LANG_C;
static int s_prim_selected_idx = 0;
static int s_prim_selected_sfx = 0;
static int s_prim_hovered_id = -1;
static Rect2 s_prim_modal_rect;
static LocalVector<PrimBtnRect> s_prim_btns;

static int _prim_first_index_for_tab(PrimTab p_tab)
{
	for (int i = 0; i < k_prim_catalog_count; i++) {
		if (k_prim_catalog[i].tab == p_tab) {
			return i;
		}
	}
	return 0;
}

static const char* _prim_snippet_for(int p_idx, PrimLang p_lang)
{
	if (p_idx < 0 || p_idx >= k_prim_catalog_count) {
		return "";
	}
	const PrimCatalogItem& it = k_prim_catalog[p_idx];
	switch (p_lang) {
	case PRIM_LANG_CPP:  return it.code_cpp;
	case PRIM_LANG_RUST: return it.code_rust;
	case PRIM_LANG_LUA:  return it.code_lua;
	case PRIM_LANG_C:
	default:             return it.code_c;
	}
}

static PrimLang _detect_project_prim_lang(const String& p_project_path, const String& p_open_file)
{
	String low = p_open_file.to_lower();
	if (low.ends_with(".rs")) return PRIM_LANG_RUST;
	if (low.ends_with(".lua")) return PRIM_LANG_LUA;
	if (low.ends_with(".cc") || low.ends_with(".cpp") || low.ends_with(".hh")) return PRIM_LANG_CPP;
	if (low.ends_with(".c") || low.ends_with(".h")) return PRIM_LANG_C;

	if (!p_project_path.is_empty()) {
		if (FileAccess::exists(p_project_path.path_join("Cargo.toml")) ||
			FileAccess::exists(p_project_path.path_join("src/lib.rs"))) {
			return PRIM_LANG_RUST;
		}
		if (FileAccess::exists(p_project_path.path_join("main.lua")) ||
			FileAccess::exists(p_project_path.path_join("game.lua"))) {
			return PRIM_LANG_LUA;
		}
		if (FileAccess::exists(p_project_path.path_join("game.cc")) ||
			FileAccess::exists(p_project_path.path_join("src/game.cc")) ||
			FileAccess::exists(p_project_path.path_join("game.cpp"))) {
			return PRIM_LANG_CPP;
		}
	}
	return PRIM_LANG_C;
}

static void _prim_draw_btn(RID p_ci, const Ref<Font>& p_font, int p_id, const Rect2& p_rect,
	const String& p_label, bool p_active, bool p_primary, int p_font_size,
	const Color& p_col_accent, const Color& p_col_border, const Color& p_col_text)
{
	s_prim_btns.push_back({ p_id, p_rect });
	const bool hov = (s_prim_hovered_id == p_id);
	Color bg(0.15f, 0.18f, 0.23f, 1.0f);
	Color border = p_col_border;
	Color fg = p_col_text;
	if (p_primary) {
		bg = hov ? Color(0.08f, 0.68f, 0.88f, 1.0f) : Color(0.04f, 0.56f, 0.76f, 1.0f);
		border = p_col_accent;
		fg = Color(0.98f, 1.0f, 1.0f, 1.0f);
	} else if (p_active) {
		bg = Color(0.12f, 0.28f, 0.38f, 1.0f);
		border = p_col_accent;
	} else if (hov) {
		bg = Color(0.20f, 0.25f, 0.32f, 1.0f);
		border = Color(0.36f, 0.46f, 0.60f, 1.0f);
	}
	UIDraw::draw_bordered_rect(p_ci, p_rect, bg, border, (p_active || p_primary) ? 1.5f : 1.0f);
	if (p_font.is_valid()) {
		p_font->draw_string(p_ci,
			Point2(p_rect.position.x + 4.0f, UIDraw::centered_baseline_y(p_font, p_rect, p_font_size)),
			p_label, HORIZONTAL_ALIGNMENT_CENTER, MAX(4.0f, p_rect.size.x - 8.0f), p_font_size, fg);
	}
}

} // namespace

void editor_prim_reset()
{
	s_prim_open = false;
	s_prim_hovered_id = -1;
	s_prim_btns.clear();
}

bool editor_prim_is_open()
{
	return s_prim_open;
}

void editor_prim_open(const String& p_project_path, const String& p_open_file_name,
	bool p_prefer_3d, bool p_cpp_preview_active)
{
	(void)p_cpp_preview_active;
	s_prim_open = true;
	s_prim_hovered_id = -1;
	s_prim_lang = _detect_project_prim_lang(p_project_path, p_open_file_name);
	s_prim_tab = p_prefer_3d ? PRIM_TAB_3D : PRIM_TAB_2D;
	s_prim_selected_idx = _prim_first_index_for_tab(s_prim_tab);
}

void editor_prim_close()
{
	s_prim_open = false;
	s_prim_hovered_id = -1;
}

// Button ID map inside Add Primitive modal:
//   1..4     = Category tabs (2D, 3D, Lighting/Cameras, Audio/Utility)
//   10..13   = Language selector pills (C, C++, Rust, Lua)
//   20       = Close ("X" / "Cancel")
//   21       = Primary Spawn ".vscn Node" button
//   22       = "Copy Code" to clipboard
//   23       = "Insert in Script" at caret
//   30..34   = SFX Tone Synth Preview pills (Jump, Laser, Coin, Boom, Blip)
//   39       = "Save .wav to res://" button
//   100+idx  = Primitive card click (k_prim_catalog[idx])
void editor_prim_draw_modal(RID p_ci, const Ref<Font>& p_font, Size2 p_win_size,
	bool p_cpp_preview_active, bool p_has_open_script,
	const Color& p_col_dock, const Color& p_col_dock_hdr, const Color& p_col_vp_bg,
	const Color& p_col_border, const Color& p_col_accent,
	const Color& p_col_text, const Color& p_col_subtext)
{
	if (!s_prim_open) {
		return;
	}
	s_prim_btns.clear();

	const float W = p_win_size.x;
	const float H = p_win_size.y;
	Renderer::canvas_item_add_rect(p_ci, Rect2(0, 0, W, H), Color(0.02f, 0.03f, 0.05f, 0.76f));

	const float mw = CLAMP(W - 64.0f, 480.0f, 760.0f);
	const float mh = CLAMP(H - 56.0f, 400.0f, 560.0f);
	const float mx = Math::floor((W - mw) * 0.5f);
	const float my = Math::floor((H - mh) * 0.5f);
	s_prim_modal_rect = Rect2(mx, my, mw, mh);

	UIDraw::draw_bordered_rect(p_ci, s_prim_modal_rect, p_col_dock, p_col_accent, 2.0f);
	Rect2 mhdr(mx + 2.0f, my + 2.0f, mw - 4.0f, 36.0f);
	Renderer::canvas_item_add_rect(p_ci, mhdr, p_col_dock_hdr);
	if (p_font.is_valid()) {
		String title = p_cpp_preview_active
			? "ENGINE PRIMITIVES  (Single-Header Code API + Scene Spawner)"
			: "ADD PRIMITIVE NODE  (Scene + Single-Header Code Snippets)";
		p_font->draw_string(p_ci,
			Point2(mx + 16.0f, UIDraw::centered_baseline_y(p_font, mhdr, 14)),
			title, HORIZONTAL_ALIGNMENT_LEFT, mw - 96.0f, 14, p_col_text);
	}
	_prim_draw_btn(p_ci, p_font, 20, Rect2(mx + mw - 74.0f, my + 6.0f, 64.0f, 26.0f),
		"Close", false, false, 12, p_col_accent, p_col_border, p_col_text);

	const float ix = mx + 16.0f;
	const float iw = mw - 32.0f;
	float cy = my + 46.0f;

	// 1. Category Tabs
	const char* tab_names[PRIM_TAB_COUNT] = {
		"2D Primitives", "3D Shapes & Physics", "Lighting & Cameras", "Audio & Utility"
	};
	const float tab_gap = 6.0f;
	const float tab_w = Math::floor((iw - tab_gap * 3.0f) / 4.0f);
	for (int t = 0; t < PRIM_TAB_COUNT; t++) {
		_prim_draw_btn(p_ci, p_font, 1 + t,
			Rect2(ix + t * (tab_w + tab_gap), cy, tab_w, 28.0f),
			tab_names[t], s_prim_tab == (PrimTab)t, false, 12,
			p_col_accent, p_col_border, p_col_text);
	}
	cy += 36.0f;

	// Optional procedural SFX synth preview strip on Audio & Utility tab
	if (s_prim_tab == PRIM_TAB_AUDIO_UTIL) {
		Rect2 sfx_bar(ix, cy, iw, 34.0f);
		UIDraw::draw_bordered_rect(p_ci, sfx_bar, p_col_vp_bg, p_col_border, 1.0f);
		float sx = ix + 8.0f;
		if (p_font.is_valid()) {
			p_font->draw_string(p_ci,
				Point2(sx, UIDraw::centered_baseline_y(p_font, sfx_bar, 11)),
				"Procedural SFX Synth:", HORIZONTAL_ALIGNMENT_LEFT, 130.0f, 11, p_col_subtext);
		}
		sx += 132.0f;
		for (int s = 0; s < 5; s++) {
			_prim_draw_btn(p_ci, p_font, 30 + s, Rect2(sx, cy + 4.0f, 58.0f, 26.0f),
				String("Play ") + k_sfx_presets[s].label, s_prim_selected_sfx == s, false, 11,
				p_col_accent, p_col_border, p_col_text);
			sx += 62.0f;
		}
		const float save_w = MIN(152.0f, ix + iw - sx - 6.0f);
		if (save_w >= 88.0f) {
			_prim_draw_btn(p_ci, p_font, 39, Rect2(ix + iw - save_w - 6.0f, cy + 4.0f, save_w, 26.0f),
				String("Save ") + k_sfx_presets[s_prim_selected_sfx].filename, false, true, 11,
				p_col_accent, p_col_border, p_col_text);
		}
		cy += 40.0f;
	}

	// 2. Grid of Primitive Cards for active tab
	const float footer_h = 114.0f;
	const float grid_h = MAX(100.0f, (my + mh - footer_h) - cy - 8.0f);
	const int cols = 3;
	const float cgap = 8.0f;
	const float card_w = Math::floor((iw - cgap * (cols - 1)) / (float)cols);
	const float card_h = 52.0f;

	int slot = 0;
	for (int i = 0; i < k_prim_catalog_count; i++) {
		const PrimCatalogItem& item = k_prim_catalog[i];
		if (item.tab != s_prim_tab) {
			continue;
		}
		int col_idx = slot % cols;
		int row_idx = slot / cols;
		float ry = cy + row_idx * (card_h + cgap);
		if (ry + card_h > cy + grid_h + 6.0f) {
			break;
		}
		Rect2 cr(ix + col_idx * (card_w + cgap), ry, card_w, card_h);
		s_prim_btns.push_back({ 100 + i, cr });

		const bool is_sel = (s_prim_selected_idx == i);
		const bool is_hov = (s_prim_hovered_id == 100 + i);
		Color cbg = is_sel ? Color(0.12f, 0.24f, 0.34f, 1.0f)
						   : (is_hov ? Color(0.17f, 0.21f, 0.27f, 1.0f) : p_col_vp_bg);
		Color cbd = is_sel ? p_col_accent : (is_hov ? Color(0.36f, 0.46f, 0.58f, 1.0f) : p_col_border);
		UIDraw::draw_bordered_rect(p_ci, cr, cbg, cbd, is_sel ? 1.8f : 1.0f);

		// Color swatch pill on left of card
		Color sw_col(item.col_r, item.col_g, item.col_b, 1.0f);
		Renderer::canvas_item_add_rect(
			p_ci, Rect2(cr.position.x + 7.0f, cr.position.y + 8.0f, 6.0f, card_h - 16.0f), sw_col);

		if (p_font.is_valid()) {
			p_font->draw_string(p_ci, Point2(cr.position.x + 19.0f, cr.position.y + 21.0f),
				item.label, HORIZONTAL_ALIGNMENT_LEFT, card_w - 26.0f, 13, p_col_text);
			p_font->draw_string(p_ci, Point2(cr.position.x + 19.0f, cr.position.y + 39.0f),
				item.subtitle, HORIZONTAL_ALIGNMENT_LEFT, card_w - 26.0f, 10, p_col_subtext);
		}
		slot++;
	}

	// 3. Bottom Single-Header Code Snippet & Action Footer
	const float fy = my + mh - footer_h;
	Rect2 code_panel(ix, fy, iw, footer_h - 12.0f);
	UIDraw::draw_bordered_rect(p_ci, code_panel, p_col_vp_bg, p_col_border, 1.0f);

	// Language selector pills + action buttons along top of footer
	const char* lang_names[PRIM_LANG_COUNT] = {
		"C (voltaire_c.h)", "C++ (voltaire_game.hh)", "Rust FFI", "Lua (vltr.*)"
	};
	float lx = ix + 8.0f;
	const float lby = fy + 6.0f;
	for (int l = 0; l < PRIM_LANG_COUNT; l++) {
		float lw = (l == 0) ? 110.0f : ((l == 1) ? 134.0f : ((l == 2) ? 70.0f : 84.0f));
		_prim_draw_btn(p_ci, p_font, 10 + l, Rect2(lx, lby, lw, 24.0f),
			lang_names[l], s_prim_lang == (PrimLang)l, false, 11,
			p_col_accent, p_col_border, p_col_text);
		lx += lw + 5.0f;
	}

	// Right-aligned action buttons in footer header
	float arx = ix + iw - 8.0f;
	auto place_fbtn = [&](int id, const String& lbl, float w, bool prim) {
		arx -= w;
		if (arx >= lx + 4.0f) {
			_prim_draw_btn(p_ci, p_font, id, Rect2(arx, lby, w, 24.0f),
				lbl, false, prim, 11, p_col_accent, p_col_border, p_col_text);
			arx -= 6.0f;
		}
	};
	if (p_cpp_preview_active) {
		place_fbtn(22, "Copy Code", 80.0f, !p_has_open_script);
		if (p_has_open_script) {
			place_fbtn(23, "Insert in Script", 104.0f, true);
		}
		place_fbtn(21, "+ .vscn Node", 88.0f, false);
	} else {
		place_fbtn(21, "Add Node to Scene", 122.0f, true);
		if (p_has_open_script) {
			place_fbtn(23, "Insert Code", 84.0f, false);
		}
		place_fbtn(22, "Copy Code", 76.0f, false);
	}

	// Render snippet lines
	if (p_font.is_valid() && s_prim_selected_idx >= 0 && s_prim_selected_idx < k_prim_catalog_count) {
		String snip = String::utf8(_prim_snippet_for(s_prim_selected_idx, s_prim_lang));
		Vector<String> slines = snip.split("\n");
		float sy = fy + 47.0f;
		for (int sl = 0; sl < MIN(3, slines.size()); sl++) {
			p_font->draw_string(p_ci, Point2(ix + 12.0f, sy), slines[sl],
				HORIZONTAL_ALIGNMENT_LEFT, iw - 24.0f, 12, Color(0.56f, 0.92f, 0.78f, 1.0f));
			sy += 17.0f;
		}
	}
}

bool editor_prim_handle_mouse_motion(Point2 p_mouse)
{
	if (!s_prim_open) {
		return false;
	}
	int hit = -1;
	for (uint32_t i = 0; i < s_prim_btns.size(); i++) {
		if (s_prim_btns[i].rect.has_point(p_mouse)) {
			hit = s_prim_btns[i].id;
			break;
		}
	}
	if (hit != s_prim_hovered_id) {
		s_prim_hovered_id = hit;
		return true;
	}
	return false;
}

int editor_prim_handle_mouse_button(const InputEvent& p_event, const String& p_project_path,
	bool p_cpp_preview_active, bool p_has_open_script,
	PrimSpawnSpec& r_spawn_out, String& r_code_snippet_out, String& r_log_msg)
{
	(void)p_has_open_script;
	r_log_msg = String();
	if (!s_prim_open) {
		return 0;
	}
	if (p_event.mouse_button.button_index != MouseButton::LEFT || !p_event.is_pressed()) {
		return 0;
	}
	const Point2 mpos = p_event.mouse_button.position;
	if (!s_prim_modal_rect.has_point(mpos)) {
		editor_prim_close();
		return 0;
	}

	int hit = -1;
	for (uint32_t i = 0; i < s_prim_btns.size(); i++) {
		if (s_prim_btns[i].rect.has_point(mpos)) {
			hit = s_prim_btns[i].id;
			break;
		}
	}
	if (hit < 0) {
		return 0;
	}

	if (hit == 20) {
		editor_prim_close();
		return 0;
	}
	if (hit >= 1 && hit <= PRIM_TAB_COUNT) {
		s_prim_tab = (PrimTab)(hit - 1);
		s_prim_selected_idx = _prim_first_index_for_tab(s_prim_tab);
		return 0;
	}
	if (hit >= 10 && hit < 10 + PRIM_LANG_COUNT) {
		s_prim_lang = (PrimLang)(hit - 10);
		return 0;
	}
	if (hit >= 30 && hit < 35) {
		s_prim_selected_sfx = hit - 30;
		const SfxPreset& sp = k_sfx_presets[s_prim_selected_sfx];
		vltr_audio_play_tone(sp.waveform, sp.start_hz, sp.end_hz, sp.duration, sp.volume);
		r_log_msg = vformat("Previewed procedural SFX '%s' (%.0f -> %.0f Hz).", sp.label, sp.start_hz, sp.end_hz);
		return 0;
	}
	if (hit == 39) {
		const SfxPreset& sp = k_sfx_presets[s_prim_selected_sfx];
		VltrResource res = vltr_audio_create_tone(sp.waveform, sp.start_hz, sp.end_hz, sp.duration, sp.volume);
		String out_path = p_project_path.is_empty() ? String(sp.filename) : p_project_path.path_join(sp.filename);
		bool ok = vltr_audio_save_wav(res, out_path.utf8().get_data());
		vltr_resource_release(res);
		if (ok) {
			vltr_audio_play_tone(sp.waveform, sp.start_hz, sp.end_hz, sp.duration, sp.volume);
			r_log_msg = String("Saved procedural WAV asset: res://") + sp.filename;
			return 3;
		}
		r_log_msg = String("Failed to write WAV asset: ") + out_path;
		return 0;
	}
	if (hit == 22) {
		String snip = String::utf8(_prim_snippet_for(s_prim_selected_idx, s_prim_lang));
		if (DisplayServer::is_initialized()) {
			DisplayServer::clipboard_set(snip);
		}
		r_log_msg = String("Copied primitive snippet to clipboard: ") + k_prim_catalog[s_prim_selected_idx].label;
		return 0;
	}
	if (hit == 23) {
		r_code_snippet_out = String::utf8(_prim_snippet_for(s_prim_selected_idx, s_prim_lang));
		r_log_msg = String("Inserted primitive snippet: ") + k_prim_catalog[s_prim_selected_idx].label;
		editor_prim_close();
		return 2;
	}

	auto populate_spawn = [&](int idx) {
		const PrimCatalogItem& it = k_prim_catalog[idx];
		r_spawn_out.name_prefix = String::utf8(it.name_prefix);
		r_spawn_out.type_name = String::utf8(it.type_name);
		r_spawn_out.default_size = Size2(it.def_w, it.def_h);
		r_spawn_out.default_color = Color(it.col_r, it.col_g, it.col_b, 1.0f);
		r_spawn_out.is_3d = it.is_3d;
	};

	if (hit == 21) {
		populate_spawn(s_prim_selected_idx);
		editor_prim_close();
		return 1;
	}
	if (hit >= 100 && hit < 100 + k_prim_catalog_count) {
		int idx = hit - 100;
		bool was_selected = (s_prim_selected_idx == idx);
		s_prim_selected_idx = idx;
		// In .vscn scene mode, clicking a card spawns immediately (or double-clicking in code mode)!
		if (!p_cpp_preview_active || p_event.mouse_button.double_click || was_selected) {
			if (!p_cpp_preview_active) {
				populate_spawn(idx);
				editor_prim_close();
				return 1;
			}
			if (p_event.mouse_button.double_click) {
				String snip = String::utf8(_prim_snippet_for(idx, s_prim_lang));
				if (DisplayServer::is_initialized()) {
					DisplayServer::clipboard_set(snip);
				}
				r_log_msg = String("Copied primitive snippet to clipboard: ") + k_prim_catalog[idx].label;
			}
		}
		return 0;
	}
	return 0;
}

bool editor_prim_handle_key(const InputEvent& p_event)
{
	if (!s_prim_open || p_event.type != InputEventType::KEY || !p_event.is_pressed()) {
		return false;
	}
	if (p_event.key.keycode == Key::ESCAPE) {
		editor_prim_close();
		return true;
	}
	return true;
}

} // namespace EditorUI
#endif // TOOLS_ENABLED

