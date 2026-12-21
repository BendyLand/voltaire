/**************************************************************************/
/*  editor_ui_widgets.hh                                                  */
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
#ifndef EDITOR_UI_WIDGETS_HH
#define EDITOR_UI_WIDGETS_HH

#include "scene/main/scene_tree.hh"

#if defined(TOOLS_ENABLED) && !defined(VOLTAIRE_GAME_MODULE)

namespace DisplayScale
{
	bool is_modal_open();
	void set_modal_open(bool p_open);
	bool handle_shortcut_key(const InputEvent& p_event, String* r_feedback = nullptr);
	bool handle_modal_input(const InputEvent& p_event, Point2 p_logical_mouse, Size2 p_logical_win,
		bool& r_scales_changed);
	void draw_modal(RID p_ci, const Ref<Font>& p_font, Size2 p_logical_win);
} // namespace DisplayScale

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

inline UIContext make_ui_context() { return UIContext{}; }
void ui_ctx_initialize(UIContext& r_ui, RID p_viewport_rid, Size2i p_size, Size2i p_default_size,
	Input::EventDispatchFunc p_handler);
void ui_ctx_teardown(UIContext& r_ui, Input::EventDispatchFunc p_handler);
void ui_ctx_forward_input(const UIContext& p_ui, const InputEvent& p_event, Input::EventDispatchFunc p_handler);
bool ui_ctx_sync_window_size(UIContext& r_ui);
RID ui_ctx_begin_draw(const UIContext& p_ui);
Size2 ui_ctx_logical_size(const UIContext& p_ui);
InputEvent ui_ctx_scale_event(const InputEvent& p_event);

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

enum UISplitHandle : int8_t
{
	UI_SPLIT_NONE = -1,
	UI_SPLIT_LEFT = 0,
	UI_SPLIT_RIGHT = 1,
	UI_SPLIT_BOTTOM = 2,
	UI_SPLIT_LEFT_INNER = 3,
	UI_SPLIT_SIDEBAR = 4,
	UI_SPLIT_COUNT = 5
};

struct UISplitLayout
{
	Rect2 area_rect;
	float gap = 10.0f;
	float inner_gap = 10.0f;

	Rect2 primary_rect;
	Rect2 sidebar_rect;
	bool show_sidebar = false;

	Rect2 left_rect;
	Rect2 left_top_rect;
	Rect2 left_bottom_rect;
	Rect2 center_rect;
	Rect2 right_rect;
	Rect2 bottom_rect;
	bool show_left = false;
	bool show_left_split = false;
	bool show_right = false;
	bool show_bottom = false;

	Rect2 handle_rects[UI_SPLIT_COUNT];
	Rect2 visual_rects[UI_SPLIT_COUNT];

	float custom_left_ratio = -1.0f;
	float custom_right_ratio = -1.0f;
	float custom_bottom_ratio = -1.0f;
	float custom_left_inner_ratio = -1.0f;
	float custom_sidebar_ratio = -1.0f;

	int8_t hovered_handle = UI_SPLIT_NONE;
	int8_t dragging_handle = UI_SPLIT_NONE;
	Point2 drag_anchor_mouse;
	float drag_anchor_size = 0.0f;
};
void ui_split_compute_sidebar(UISplitLayout& r_layout, const Rect2& p_area,
	float p_min_width_for_sidebar, float p_max_sidebar_w, float p_sidebar_ratio, float p_gap);
void ui_split_compute_workspace(UISplitLayout& r_layout, const Rect2& p_area, float p_gap);
bool ui_split_is_active(const UISplitLayout& p_layout);
DisplayServerEnums::CursorShape ui_split_cursor_shape(const UISplitLayout& p_layout);
bool ui_split_handle_mouse_motion(UISplitLayout& r_layout, Point2 p_mouse);
bool ui_split_handle_mouse_button(
	UISplitLayout& r_layout, const InputEvent& p_event, bool p_is_workspace, bool* r_reset = nullptr);
void ui_split_draw_handles(RID p_ci, const UISplitLayout& p_layout,
	const Color& p_accent = Color(0.0f, 0.75f, 0.95f, 1.0f));
void ui_split_load_persisted(UISplitLayout& r_layout, bool p_is_workspace);
void ui_split_save_persisted(const UISplitLayout& p_layout, bool p_is_workspace);

namespace UIDraw
{
	float centered_baseline_y(const Ref<Font>& p_font, const Rect2& p_rect, int p_font_size);
	void draw_bordered_rect(RID p_ci, const Rect2& p_rect, const Color& p_fill,
		const Color& p_border, float p_border_w = 1.0f);
	void draw_header_banner(RID p_ci, const Rect2& p_rect, const Color& p_bg,
		const Color& p_accent, float p_strip_w = 4.0f);
	void draw_dock_panel(RID p_ci, const Ref<Font>& p_font, const Rect2& p_rect,
		const String& p_title, const Color& p_dock_bg, const Color& p_hdr_bg,
		const Color& p_title_col, float p_hdr_h = 30.0f, float p_right_reserve = 12.0f);
	void draw_button(RID p_ci, const Ref<Font>& p_font, const UIButton& p_btn, int p_font_size = 13);
	bool clip_segment(const Rect2& p_bounds, Point2& r_a, Point2& r_b);
	void draw_clipped_line(RID p_ci, const Rect2& p_clip, Point2 p_a, Point2 p_b,
		const Color& p_col, float p_width = 1.0f);
} // namespace UIDraw


#endif // defined(TOOLS_ENABLED) && !defined(VOLTAIRE_GAME_MODULE)

#endif // EDITOR_UI_WIDGETS_HH
