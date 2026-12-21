/**************************************************************************/
/*  editor_ui_widgets.cc                                                  */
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

#include <cmath>
#include <cstdint>

#include "core/os/os.hh"
#include "core/io/resource_io.hh"
#include "servers/display/display_server.hh"
#include "scene/main/scene_tree.hh"
#include "editor/editor_data_importers.hh"
#include "editor/editor_ui_widgets.hh"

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

static String _ui_split_config_file_path()
{
	String dir = EditorPaths::get_config_dir();
	if (dir.is_empty()) {
		dir = EditorPaths::get_data_dir();
	}
	if (dir.is_empty()) {
		dir = OS::get_config_path();
	}
	if (dir.is_empty()) {
		dir = OS::get_data_path();
	}
	return dir.is_empty() ? String() : dir.path_join("panel_splits.cfg");
}

struct PersistedSplitValues
{
	float left_ratio = -1.0f;
	float right_ratio = -1.0f;
	float bottom_ratio = -1.0f;
	float left_inner_ratio = -1.0f;
	float sidebar_ratio = -1.0f;
	bool loaded = false;
};

static PersistedSplitValues s_persisted_splits;

static void _ui_split_ensure_persisted_loaded()
{
	if (s_persisted_splits.loaded) {
		return;
	}
	s_persisted_splits.loaded = true;
	String cfg_path = _ui_split_config_file_path();
	if (cfg_path.is_empty() || !FileAccess::exists(cfg_path)) {
		return;
	}
	Ref<FileAccess> fa = FileAccess::open(cfg_path, FileAccess::READ);
	if (fa.is_null()) {
		return;
	}
	while (!fa->eof_reached()) {
		String line = fa->get_line().strip_edges();
		if (line.is_empty() || line.begins_with("#") || line.begins_with(";")) {
			continue;
		}
		int eq = line.find("=");
		if (eq <= 0) {
			continue;
		}
		String key = line.substr(0, eq).strip_edges();
		float val = (float)line.substr(eq + 1).strip_edges().to_float();
		if (key == "left_ratio") {
			s_persisted_splits.left_ratio = (val > 0.05f && val < 0.85f) ? val : -1.0f;
		} else if (key == "right_ratio") {
			s_persisted_splits.right_ratio = (val > 0.05f && val < 0.85f) ? val : -1.0f;
		} else if (key == "bottom_ratio") {
			s_persisted_splits.bottom_ratio = (val > 0.05f && val < 0.85f) ? val : -1.0f;
		} else if (key == "left_inner_ratio") {
			s_persisted_splits.left_inner_ratio = (val > 0.08f && val < 0.92f) ? val : -1.0f;
		} else if (key == "sidebar_ratio") {
			s_persisted_splits.sidebar_ratio = (val > 0.08f && val < 0.80f) ? val : -1.0f;
		}
	}
}

void ui_split_load_persisted(UISplitLayout& r_layout, bool p_is_workspace)
{
	_ui_split_ensure_persisted_loaded();
	if (p_is_workspace) {
		r_layout.custom_left_ratio = s_persisted_splits.left_ratio;
		r_layout.custom_right_ratio = s_persisted_splits.right_ratio;
		r_layout.custom_bottom_ratio = s_persisted_splits.bottom_ratio;
		r_layout.custom_left_inner_ratio = s_persisted_splits.left_inner_ratio;
	} else {
		r_layout.custom_sidebar_ratio = s_persisted_splits.sidebar_ratio;
	}
}

void ui_split_save_persisted(const UISplitLayout& p_layout, bool p_is_workspace)
{
	_ui_split_ensure_persisted_loaded();
	if (p_is_workspace) {
		s_persisted_splits.left_ratio = p_layout.custom_left_ratio;
		s_persisted_splits.right_ratio = p_layout.custom_right_ratio;
		s_persisted_splits.bottom_ratio = p_layout.custom_bottom_ratio;
		s_persisted_splits.left_inner_ratio = p_layout.custom_left_inner_ratio;
	} else {
		s_persisted_splits.sidebar_ratio = p_layout.custom_sidebar_ratio;
	}

	String cfg_path = _ui_split_config_file_path();
	if (cfg_path.is_empty()) {
		return;
	}
	String dir = cfg_path.get_base_dir();
	if (dir.is_empty() || !DirAccess::dir_exists_absolute(dir)) {
		return;
	}
	Ref<FileAccess> fa = FileAccess::open(cfg_path, FileAccess::WRITE);
	if (fa.is_null()) {
		return;
	}
	fa->store_line("# Voltaire Editor Panel Split Ratios");
	fa->store_line(vformat("left_ratio=%.4f", s_persisted_splits.left_ratio));
	fa->store_line(vformat("right_ratio=%.4f", s_persisted_splits.right_ratio));
	fa->store_line(vformat("bottom_ratio=%.4f", s_persisted_splits.bottom_ratio));
	fa->store_line(vformat("left_inner_ratio=%.4f", s_persisted_splits.left_inner_ratio));
	fa->store_line(vformat("sidebar_ratio=%.4f", s_persisted_splits.sidebar_ratio));
}

void ui_split_compute_sidebar(UISplitLayout& r_layout, const Rect2& p_area,
	float p_min_width_for_sidebar, float p_max_sidebar_w, float p_sidebar_ratio, float p_gap)
{
	r_layout.area_rect = p_area;
	r_layout.gap = p_gap;
	r_layout.visual_rects[UI_SPLIT_SIDEBAR] = Rect2();
	r_layout.handle_rects[UI_SPLIT_SIDEBAR] = Rect2();

	r_layout.show_sidebar = p_area.size.x >= p_min_width_for_sidebar;
	const float gap = r_layout.show_sidebar ? p_gap : 0.0f;
	float side_w = 0.0f;
	if (r_layout.show_sidebar) {
		if (r_layout.custom_sidebar_ratio > 0.0f) {
			const float min_side_w = MIN(132.0f, p_area.size.x * 0.25f);
			const float min_prim_w = MIN(220.0f, p_area.size.x * 0.40f);
			const float max_side_w = MAX(min_side_w, p_area.size.x - gap - min_prim_w);
			side_w = Math::round(
				CLAMP(p_area.size.x * r_layout.custom_sidebar_ratio, min_side_w, max_side_w));
		} else {
			side_w = MIN(p_max_sidebar_w, p_area.size.x * p_sidebar_ratio);
		}
	}
	const float prim_w = MAX(0.0f, p_area.size.x - side_w - gap);

	r_layout.primary_rect = Rect2(p_area.position.x, p_area.position.y, prim_w, p_area.size.y);
	r_layout.sidebar_rect = r_layout.show_sidebar
		? Rect2(p_area.position.x + prim_w + gap, p_area.position.y, side_w, p_area.size.y)
		: Rect2();
	if (r_layout.show_sidebar && gap > 0.0f) {
		Rect2 vr(p_area.position.x + prim_w, p_area.position.y, gap, p_area.size.y);
		r_layout.visual_rects[UI_SPLIT_SIDEBAR] = vr;
		r_layout.handle_rects[UI_SPLIT_SIDEBAR] = vr.grow_individual(2.0f, 0.0f, 2.0f, 0.0f);
	}
}

void ui_split_compute_workspace(UISplitLayout& r_layout, const Rect2& p_area, float p_gap)
{
	r_layout.area_rect = p_area;
	r_layout.gap = p_gap;
	r_layout.inner_gap = p_gap;
	for (int i = 0; i < UI_SPLIT_SIDEBAR; i++) {
		r_layout.visual_rects[i] = Rect2();
		r_layout.handle_rects[i] = Rect2();
	}

	const float ds = DisplayScale::get_dock_scale();
	const float cap_ds = MIN(ds, 1.35f);
	r_layout.show_bottom = p_area.size.y >= 220.0f;
	const float bot_gap = r_layout.show_bottom ? p_gap : 0.0f;
	float bot_h = 0.0f;
	if (r_layout.show_bottom) {
		if (r_layout.custom_bottom_ratio > 0.0f) {
			const float min_bot_h = MIN(Math::round(56.0f * cap_ds), p_area.size.y * 0.25f);
			const float min_main_h = MIN(Math::round(130.0f * cap_ds), p_area.size.y * 0.35f);
			const float max_bot_h = MAX(min_bot_h, p_area.size.y - bot_gap - min_main_h);
			bot_h = Math::round(
				CLAMP(p_area.size.y * r_layout.custom_bottom_ratio, min_bot_h, max_bot_h));
		} else {
			bot_h = MIN(Math::round(124.0f * ds), p_area.size.y * CLAMP(0.24f * ds, 0.16f, 0.42f));
		}
	}
	const float main_h = MAX(0.0f, p_area.size.y - bot_h - bot_gap);

	r_layout.show_left = p_area.size.x >= 580.0f;
	r_layout.show_right = p_area.size.x >= 780.0f;

	const float min_left_w = Math::round(132.0f * cap_ds);
	const float min_right_w = Math::round(144.0f * cap_ds);
	const float min_center_w = Math::round(170.0f * cap_ds);

	float left_w = 0.0f;
	if (r_layout.show_left) {
		left_w = (r_layout.custom_left_ratio > 0.0f)
			? Math::round(MAX(min_left_w, p_area.size.x * r_layout.custom_left_ratio))
			: MIN(Math::round(230.0f * ds), p_area.size.x * CLAMP(0.23f * ds, 0.15f, 0.35f));
	}

	float right_w = 0.0f;
	if (r_layout.show_right) {
		right_w = (r_layout.custom_right_ratio > 0.0f)
			? Math::round(MAX(min_right_w, p_area.size.x * r_layout.custom_right_ratio))
			: MIN(Math::round(250.0f * ds), p_area.size.x * CLAMP(0.25f * ds, 0.15f, 0.36f));
	}

	const float side_gaps = (r_layout.show_left ? p_gap : 0.0f) + (r_layout.show_right ? p_gap : 0.0f);
	const float max_docks_w = MAX(0.0f, p_area.size.x - side_gaps - min_center_w);
	if (left_w + right_w > max_docks_w && (left_w + right_w) > 1.0f) {
		if (r_layout.dragging_handle == UI_SPLIT_LEFT) {
			left_w = MAX(min_left_w, max_docks_w - right_w);
		} else if (r_layout.dragging_handle == UI_SPLIT_RIGHT) {
			right_w = MAX(min_right_w, max_docks_w - left_w);
		} else {
			const float scale = max_docks_w / (left_w + right_w);
			left_w = Math::floor(left_w * scale);
			right_w = Math::floor(right_w * scale);
		}
	}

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

	if (r_layout.show_left && main_h > 96.0f) {
		r_layout.show_left_split = true;
		const float avail_lh = MAX(0.0f, main_h - p_gap);
		const float min_pane_h = MIN(Math::round(56.0f * cap_ds), avail_lh * 0.45f);
		const float ratio = (r_layout.custom_left_inner_ratio > 0.0f)
			? CLAMP(r_layout.custom_left_inner_ratio, 0.12f, 0.88f)
			: 0.52f;
		const float top_h = Math::round(
			CLAMP(avail_lh * ratio, min_pane_h, MAX(min_pane_h, avail_lh - min_pane_h)));
		const float bot_lh = MAX(0.0f, avail_lh - top_h);
		r_layout.left_top_rect = Rect2(
			r_layout.left_rect.position.x, r_layout.left_rect.position.y, left_w, top_h);
		r_layout.left_bottom_rect = Rect2(r_layout.left_rect.position.x,
			r_layout.left_rect.position.y + top_h + p_gap, left_w, bot_lh);

		Rect2 vr_in(r_layout.left_rect.position.x, r_layout.left_rect.position.y + top_h, left_w, p_gap);
		r_layout.visual_rects[UI_SPLIT_LEFT_INNER] = vr_in;
		r_layout.handle_rects[UI_SPLIT_LEFT_INNER] = vr_in.grow_individual(0.0f, 2.0f, 0.0f, 2.0f);
	} else {
		r_layout.show_left_split = false;
		r_layout.left_top_rect = r_layout.left_rect;
		r_layout.left_bottom_rect = Rect2();
	}

	if (r_layout.show_left && p_gap > 0.0f) {
		Rect2 vr_l(p_area.position.x + left_w, p_area.position.y, p_gap, main_h);
		r_layout.visual_rects[UI_SPLIT_LEFT] = vr_l;
		r_layout.handle_rects[UI_SPLIT_LEFT] = vr_l.grow_individual(2.0f, 0.0f, 2.0f, 0.0f);
	}
	if (r_layout.show_right && p_gap > 0.0f) {
		Rect2 vr_r(center_x + center_w, p_area.position.y, p_gap, main_h);
		r_layout.visual_rects[UI_SPLIT_RIGHT] = vr_r;
		r_layout.handle_rects[UI_SPLIT_RIGHT] = vr_r.grow_individual(2.0f, 0.0f, 2.0f, 0.0f);
	}
	if (r_layout.show_bottom && bot_gap > 0.0f) {
		Rect2 vr_b(p_area.position.x, p_area.position.y + main_h, p_area.size.x, bot_gap);
		r_layout.visual_rects[UI_SPLIT_BOTTOM] = vr_b;
		r_layout.handle_rects[UI_SPLIT_BOTTOM] = vr_b.grow_individual(0.0f, 2.0f, 0.0f, 2.0f);
	}
}

static inline bool _ui_split_is_vertical_bar(int8_t p_handle)
{
	return p_handle == UI_SPLIT_LEFT || p_handle == UI_SPLIT_RIGHT || p_handle == UI_SPLIT_SIDEBAR;
}

static int8_t _ui_split_hit_test(const UISplitLayout& p_layout, Point2 p_pt)
{
	const int8_t order[UI_SPLIT_COUNT] = {
		UI_SPLIT_LEFT_INNER,
		UI_SPLIT_LEFT,
		UI_SPLIT_RIGHT,
		UI_SPLIT_BOTTOM,
		UI_SPLIT_SIDEBAR,
	};
	for (int i = 0; i < UI_SPLIT_COUNT; i++) {
		int8_t h = order[i];
		const Rect2& r = p_layout.handle_rects[h];
		if (r.size.x > 0.0f && r.size.y > 0.0f && r.has_point(p_pt)) {
			return h;
		}
	}
	return UI_SPLIT_NONE;
}

bool ui_split_is_active(const UISplitLayout& p_layout)
{
	return p_layout.dragging_handle != UI_SPLIT_NONE || p_layout.hovered_handle != UI_SPLIT_NONE;
}

DisplayServerEnums::CursorShape ui_split_cursor_shape(const UISplitLayout& p_layout)
{
	int8_t h = (p_layout.dragging_handle != UI_SPLIT_NONE) ? p_layout.dragging_handle
														   : p_layout.hovered_handle;
	if (h == UI_SPLIT_NONE) {
		return DisplayServerEnums::CURSOR_ARROW;
	}
	return _ui_split_is_vertical_bar(h) ? DisplayServerEnums::CURSOR_HSPLIT
										: DisplayServerEnums::CURSOR_VSPLIT;
}

bool ui_split_handle_mouse_motion(UISplitLayout& r_layout, Point2 p_mouse)
{
	if (r_layout.dragging_handle != UI_SPLIT_NONE) {
		const Vector2 delta = p_mouse - r_layout.drag_anchor_mouse;
		const float aw = MAX(1.0f, r_layout.area_rect.size.x);
		const float ah = MAX(1.0f, r_layout.area_rect.size.y);
		const float ds = MIN(DisplayScale::get_dock_scale(), 1.35f);

		switch (r_layout.dragging_handle) {
		case UI_SPLIT_LEFT: {
			const float min_w = Math::round(132.0f * ds);
			const float min_center = Math::round(170.0f * ds);
			const float right_used = r_layout.show_right ? (r_layout.right_rect.size.x + r_layout.gap) : 0.0f;
			const float max_w = MAX(min_w, aw - r_layout.gap - min_center - right_used);
			const float target_w = CLAMP(r_layout.drag_anchor_size + delta.x, min_w, max_w);
			r_layout.custom_left_ratio = target_w / aw;
			ui_split_compute_workspace(r_layout, r_layout.area_rect, r_layout.gap);
		} break;
		case UI_SPLIT_RIGHT: {
			const float min_w = Math::round(144.0f * ds);
			const float min_center = Math::round(170.0f * ds);
			const float left_used = r_layout.show_left ? (r_layout.left_rect.size.x + r_layout.gap) : 0.0f;
			const float max_w = MAX(min_w, aw - r_layout.gap - min_center - left_used);
			const float target_w = CLAMP(r_layout.drag_anchor_size - delta.x, min_w, max_w);
			r_layout.custom_right_ratio = target_w / aw;
			ui_split_compute_workspace(r_layout, r_layout.area_rect, r_layout.gap);
		} break;
		case UI_SPLIT_BOTTOM: {
			const float min_h = MIN(Math::round(56.0f * ds), ah * 0.25f);
			const float min_main = MIN(Math::round(130.0f * ds), ah * 0.35f);
			const float max_h = MAX(min_h, ah - r_layout.gap - min_main);
			const float target_h = CLAMP(r_layout.drag_anchor_size - delta.y, min_h, max_h);
			r_layout.custom_bottom_ratio = target_h / ah;
			ui_split_compute_workspace(r_layout, r_layout.area_rect, r_layout.gap);
		} break;
		case UI_SPLIT_LEFT_INNER: {
			const float avail_lh = MAX(1.0f, r_layout.left_rect.size.y - r_layout.inner_gap);
			const float min_pane = MIN(Math::round(56.0f * ds), avail_lh * 0.45f);
			const float max_pane = MAX(min_pane, avail_lh - min_pane);
			const float target_h = CLAMP(r_layout.drag_anchor_size + delta.y, min_pane, max_pane);
			r_layout.custom_left_inner_ratio = CLAMP(target_h / avail_lh, 0.12f, 0.88f);
			ui_split_compute_workspace(r_layout, r_layout.area_rect, r_layout.gap);
		} break;
		case UI_SPLIT_SIDEBAR: {
			const float min_w = MIN(132.0f, aw * 0.25f);
			const float min_prim = MIN(220.0f, aw * 0.40f);
			const float max_w = MAX(min_w, aw - r_layout.gap - min_prim);
			const float target_w = CLAMP(r_layout.drag_anchor_size - delta.x, min_w, max_w);
			r_layout.custom_sidebar_ratio = target_w / aw;
			ui_split_compute_sidebar(
				r_layout, r_layout.area_rect, 420.0f, target_w, r_layout.custom_sidebar_ratio, r_layout.gap);
		} break;
		default:
			break;
		}
		return true;
	}

	int8_t next_hover = _ui_split_hit_test(r_layout, p_mouse);
	if (r_layout.hovered_handle != next_hover) {
		r_layout.hovered_handle = next_hover;
		return true;
	}
	return false;
}

bool ui_split_handle_mouse_button(
	UISplitLayout& r_layout, const InputEvent& p_event, bool p_is_workspace, bool* r_reset)
{
	if (r_reset) {
		*r_reset = false;
	}
	if (p_event.type != InputEventType::MOUSE_BUTTON ||
		p_event.mouse_button.button_index != MouseButton::LEFT) {
		return false;
	}

	const Point2 pos = p_event.mouse_button.position;
	if (p_event.is_pressed()) {
		int8_t hit = _ui_split_hit_test(r_layout, pos);
		if (hit == UI_SPLIT_NONE) {
			return false;
		}
		r_layout.hovered_handle = hit;
		if (p_event.mouse_button.double_click) {
			switch (hit) {
			case UI_SPLIT_LEFT:
				r_layout.custom_left_ratio = -1.0f;
				break;
			case UI_SPLIT_RIGHT:
				r_layout.custom_right_ratio = -1.0f;
				break;
			case UI_SPLIT_BOTTOM:
				r_layout.custom_bottom_ratio = -1.0f;
				break;
			case UI_SPLIT_LEFT_INNER:
				r_layout.custom_left_inner_ratio = -1.0f;
				break;
			case UI_SPLIT_SIDEBAR:
				r_layout.custom_sidebar_ratio = -1.0f;
				break;
			default:
				break;
			}
			r_layout.dragging_handle = UI_SPLIT_NONE;
			ui_split_save_persisted(r_layout, p_is_workspace);
			if (r_reset) {
				*r_reset = true;
			}
			return true;
		}

		r_layout.dragging_handle = hit;
		r_layout.drag_anchor_mouse = pos;
		switch (hit) {
		case UI_SPLIT_LEFT:
			r_layout.drag_anchor_size = r_layout.left_rect.size.x;
			break;
		case UI_SPLIT_RIGHT:
			r_layout.drag_anchor_size = r_layout.right_rect.size.x;
			break;
		case UI_SPLIT_BOTTOM:
			r_layout.drag_anchor_size = r_layout.bottom_rect.size.y;
			break;
		case UI_SPLIT_LEFT_INNER:
			r_layout.drag_anchor_size = r_layout.left_top_rect.size.y;
			break;
		case UI_SPLIT_SIDEBAR:
			r_layout.drag_anchor_size = r_layout.sidebar_rect.size.x;
			break;
		default:
			r_layout.drag_anchor_size = 0.0f;
			break;
		}
		return true;
	}

	if (r_layout.dragging_handle != UI_SPLIT_NONE) {
		r_layout.dragging_handle = UI_SPLIT_NONE;
		r_layout.hovered_handle = _ui_split_hit_test(r_layout, pos);
		ui_split_save_persisted(r_layout, p_is_workspace);
		return true;
	}
	return false;
}

void ui_split_draw_handles(RID p_ci, const UISplitLayout& p_layout, const Color& p_accent)
{
	if (!p_ci.is_valid()) {
		return;
	}
	for (int i = 0; i < UI_SPLIT_COUNT; i++) {
		const Rect2& vr = p_layout.visual_rects[i];
		if (vr.size.x <= 0.0f || vr.size.y <= 0.0f) {
			continue;
		}
		const bool is_drag = (p_layout.dragging_handle == i);
		const bool is_hov = (p_layout.hovered_handle == i);
		const bool vert = _ui_split_is_vertical_bar((int8_t)i);

		if (is_drag || is_hov) {
			Color track_col(p_accent.r, p_accent.g, p_accent.b, is_drag ? 0.22f : 0.11f);
			Rect2 track_r = vert
				? Rect2(vr.position.x + Math::floor((vr.size.x - 4.0f) * 0.5f), vr.position.y, 4.0f, vr.size.y)
				: Rect2(vr.position.x, vr.position.y + Math::floor((vr.size.y - 4.0f) * 0.5f), vr.size.x, 4.0f);
			Renderer::canvas_item_add_rect(p_ci, track_r, track_col);
		}

		const float pill_len = is_drag ? 54.0f : (is_hov ? 40.0f : 24.0f);
		const float pill_thk = (is_drag || is_hov) ? 3.0f : 2.0f;
		const Color pill_col = is_drag
			? Color(0.42f, 0.94f, 1.0f, 1.0f)
			: (is_hov ? Color(p_accent.r, p_accent.g, p_accent.b, 0.92f)
					  : Color(0.24f, 0.29f, 0.36f, 0.68f));

		if (vert) {
			const float len = MIN(pill_len, MAX(8.0f, vr.size.y - 12.0f));
			Rect2 pill(
				Math::round(vr.position.x + (vr.size.x - pill_thk) * 0.5f),
				Math::round(vr.position.y + (vr.size.y - len) * 0.5f),
				pill_thk,
				len);
			Renderer::canvas_item_add_rect(p_ci, pill, pill_col);
		} else {
			const float len = MIN(pill_len, MAX(8.0f, vr.size.x - 12.0f));
			Rect2 pill(
				Math::round(vr.position.x + (vr.size.x - len) * 0.5f),
				Math::round(vr.position.y + (vr.size.y - pill_thk) * 0.5f),
				len,
				pill_thk);
			Renderer::canvas_item_add_rect(p_ci, pill, pill_col);
		}
	}
}

#endif // TOOLS_ENABLED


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

