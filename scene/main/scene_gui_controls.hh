/**************************************************************************/
/*  scene_gui_controls.hh                                                 */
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

#ifndef SCENE_TREE_H
#include "scene/main/scene_tree.hh"
#endif

#ifndef SCENE_GUI_CONTROLS_H
#define SCENE_GUI_CONTROLS_H

class Timer;

class TabBar : public Control
{
public:
	enum AlignmentMode
	{
		ALIGNMENT_LEFT,
		ALIGNMENT_CENTER,
		ALIGNMENT_RIGHT,
		ALIGNMENT_MAX,
	};

	enum CloseButtonDisplayPolicy
	{
		CLOSE_BUTTON_SHOW_NEVER,
		CLOSE_BUTTON_SHOW_ACTIVE_ONLY,
		CLOSE_BUTTON_SHOW_ALWAYS,
		CLOSE_BUTTON_MAX
	};

	enum DrawMode
	{
		DRAW_NORMAL,
		DRAW_PRESSED,
		DRAW_HOVER,
		DRAW_DISABLED,
		DRAW_MAX,
	};

private:
	struct Tab
	{
		mutable RID accessibility_item_element;
		mutable bool accessibility_item_dirty = true;

		// Corresponds to color overrides for the DrawMode enum
		Color font_color_overrides[DrawMode::DRAW_MAX] = {
			Color(0, 0, 0, 0), Color(0, 0, 0, 0), Color(0, 0, 0, 0), Color(0, 0, 0, 0)};

		String text;
		String tooltip;

		String language;
		Control::TextDirection text_direction = Control::TEXT_DIRECTION_INHERITED;

		Ref<TextLine> text_buf;
		Ref<Texture2D> icon;
		int icon_max_width = 0;

		bool disabled = false;
		bool hidden = false;
		bool truncated = false;

		int ofs_cache = 0;
		int size_cache = 0;
		int size_text = 0;

		Ref<Texture2D> right_button;
		Rect2 rb_rect;
		Rect2 cb_rect;

		Tab() { text_buf.instantiate(); }

		Tab(bool p_dummy) {}
	};

	static inline PropertyListHelper base_property_helper;
	PropertyListHelper property_helper;

	int offset = 0;
	int max_drawn_tab = 0;
	int highlight_arrow = -1;
	bool buttons_visible = false;
	bool missing_right = false;
	Vector<Tab> tabs;
	int current = -1;
	int previous = -1;
	AlignmentMode tab_alignment = ALIGNMENT_LEFT;
	bool clip_tabs = true;
	int rb_hover = -1;
	bool rb_pressing = false;
	bool tab_style_v_flip = false;

	bool select_with_rmb = false;
	bool deselect_enabled = false;
	bool switch_on_release = false;

	int cb_hover = -1;
	bool cb_pressing = false;
	CloseButtonDisplayPolicy cb_displaypolicy = CLOSE_BUTTON_SHOW_NEVER;
	bool close_with_middle_mouse = true;

	int hover = -1; // Hovered tab.
	int max_width = 0;
	bool scrolling_enabled = true;
	bool drag_to_rearrange_enabled = false;
	bool dragging_valid_tab = false;
	bool scroll_to_selected = true;
	int tabs_rearrange_group = -1;
	bool switch_on_drag_hover = true;

	static const int CURRENT_TAB_UNINITIALIZED = -2;
	bool initialized = false;
	int queued_current = CURRENT_TAB_UNINITIALIZED;

	const float DEFAULT_GAMEPAD_EVENT_DELAY_MS = 0.5;
	const float GAMEPAD_EVENT_REPEAT_RATE_MS = 1.0 / 20;
	float gamepad_event_delay_ms = DEFAULT_GAMEPAD_EVENT_DELAY_MS;

		int tc_h_separation = 0;
		int tc_tab_separation = 0;
		int tc_icon_max_width = 0;
		int tc_hover_switch_wait_msec = 500;

		Ref<StyleBox> tc_tab_unselected_style;
		Ref<StyleBox> tc_tab_hovered_style;
		Ref<StyleBox> tc_tab_selected_style;
		Ref<StyleBox> tc_tab_disabled_style;
		Ref<StyleBox> tc_tab_focus_style;

		Ref<Texture2D> tc_increment_icon;
		Ref<Texture2D> tc_increment_hl_icon;
		Ref<Texture2D> tc_decrement_icon;
		Ref<Texture2D> tc_decrement_hl_icon;
		Ref<Texture2D> tc_drop_mark_icon;
		Color tc_drop_mark_color;

		Ref<Font> tc_font;
		int tc_font_size;
		int tc_outline_size = 0;

		Color tc_font_selected_color;
		Color tc_font_hovered_color;
		Color tc_font_unselected_color;
		Color tc_font_disabled_color;
		Color tc_font_outline_color;

		Color tc_icon_selected_color;
		Color tc_icon_hovered_color;
		Color tc_icon_unselected_color;
		Color tc_icon_disabled_color;

		Ref<Texture2D> tc_close_icon;
		Ref<StyleBox> tc_button_pressed_style;
		Ref<StyleBox> tc_button_hl_style;

	Timer* hover_switch_delay = nullptr;

	int get_tab_width(int p_idx) const;
	Size2 _get_tab_icon_size(int p_idx) const;
	void _ensure_no_over_offset();
	bool _can_deselect() const;

	void _update_hover();
	void _update_cache(bool p_update_hover = true);
	void _hover_switch_timeout();

	void _on_mouse_exited();

	void _shape(int p_tab);
	void _draw_tab(Ref<StyleBox>& p_tab_style, const Color& p_font_color, const Color& p_icon_color,
		int p_index, float p_x, bool p_focus);

protected:
	bool _property_can_revert(const String& p_name) const
	{
		return property_helper.property_can_revert(p_name);
	}


	void _move_tab_from(TabBar* p_from_tabbar, int p_from_index, int p_to_index);

public:
	RID get_tab_accessibility_element(int p_tab) const;
	virtual RID get_focused_accessibility_element() const override;

	void _draw_tab_drop(RID p_canvas_item);

	void add_tab(const String& p_str = "", const Ref<Texture2D>& p_icon = Ref<Texture2D>());

	void set_tab_title(int p_tab, const String& p_title);
	String get_tab_title(int p_tab) const;

	void set_tab_tooltip(int p_tab, const String& p_tooltip);
	String get_tab_tooltip(int p_tab) const;

	void set_tab_text_direction(int p_tab, TextDirection p_text_direction);
	TextDirection get_tab_text_direction(int p_tab) const;

	void set_tab_language(int p_tab, const String& p_language);
	String get_tab_language(int p_tab) const;

	void set_tab_icon(int p_tab, const Ref<Texture2D>& p_icon);
	Ref<Texture2D> get_tab_icon(int p_tab) const;

	void set_tab_icon_max_width(int p_tab, int p_width);
	int get_tab_icon_max_width(int p_tab) const;

	void set_font_color_override_all(int p_tab, const Color& p_color);
	void set_font_color_override(int p_tab, DrawMode p_draw_mode, const Color& p_color);
	Color get_font_color_override(int p_tab, DrawMode p_draw_mode) const;

	void set_tab_disabled(int p_tab, bool p_disabled);
	bool is_tab_disabled(int p_tab) const;

	void set_tab_hidden(int p_tab, bool p_hidden);
	bool is_tab_hidden(int p_tab) const;

	void set_tab_button_icon(int p_tab, const Ref<Texture2D>& p_icon);
	Ref<Texture2D> get_tab_button_icon(int p_tab) const;

	int get_tab_idx_at_point(const Point2& p_point) const;
	int get_closest_tab_idx_to_point(const Point2& p_point) const;

	void set_tab_alignment(AlignmentMode p_alignment);
	AlignmentMode get_tab_alignment() const;

	void set_clip_tabs(bool p_clip_tabs);
	bool get_clip_tabs() const;

	void set_tab_style_v_flip(bool p_tab_style_v_flip);

	void move_tab(int p_from, int p_to);

	void set_tab_close_display_policy(CloseButtonDisplayPolicy p_policy);
	CloseButtonDisplayPolicy get_tab_close_display_policy() const;

	void set_close_with_middle_mouse(bool p_scroll_close);
	bool get_close_with_middle_mouse() const;

	void set_tab_count(int p_count);
	int get_tab_count() const;

	void set_current_tab(int p_current);
	int get_current_tab() const;
	int get_previous_tab() const;
	int get_hovered_tab() const;

	int get_previous_available(int p_idx = -1) const;
	int get_next_available(int p_idx = -1) const;

	bool select_previous_available();
	bool select_next_available();

	void set_tab_offset(int p_offset);
	int get_tab_offset() const;
	bool get_offset_buttons_visible() const;

	void remove_tab(int p_idx);

	void clear_tabs();

	void set_scrolling_enabled(bool p_enabled);
	bool get_scrolling_enabled() const;

	void set_drag_to_rearrange_enabled(bool p_enabled);
	bool get_drag_to_rearrange_enabled() const;
	void set_tabs_rearrange_group(int p_group_id);
	int get_tabs_rearrange_group() const;

	void set_scroll_to_selected(bool p_enabled);
	bool get_scroll_to_selected() const;

	void set_switch_on_drag_hover(bool p_enabled);
	bool get_switch_on_drag_hover() const;

	void set_select_with_rmb(bool p_enabled);
	bool get_select_with_rmb() const;

	void set_deselect_enabled(bool p_enabled);
	bool get_deselect_enabled() const;

	void ensure_tab_visible(int p_idx);

	void set_max_tab_width(int p_width);
	int get_max_tab_width() const;

	void set_switch_on_release(bool p_switch) { switch_on_release = p_switch; }

	Rect2 get_tab_rect(int p_tab) const;
	Size2 get_minimum_size() const override;
	Size2 get_desired_size() const override;

	TabBar();
};

class Button;
class Popup;

class TabContainer : public Control
{
public:
	enum TabPosition
	{
		POSITION_TOP,
		POSITION_BOTTOM,
		POSITION_MAX,
	};

private:
	Control* internal_container = nullptr;
	TabBar* tab_bar = nullptr;
	Button* popup_button = nullptr;

	bool tabs_visible = true;
	TabPosition tabs_position = POSITION_TOP;
	bool use_hidden_tabs_for_min_size = false;
	bool theme_changing = false;
	Vector<Control*> children_removing;
	bool drag_to_rearrange_enabled = false;
	// Set the default setup current tab to be an invalid index.
	int setup_current_tab = -2;
	bool updating_visibility = false;

		int tc_side_margin = 0;

		Ref<StyleBox> tc_panel_style;
		Ref<StyleBox> tc_tabbar_style;

		Ref<Texture2D> tc_menu_icon;
		Ref<Texture2D> tc_menu_hl_icon;

		// TabBar overrides.
		int tc_icon_separation = 0;
		int tc_tab_separation = 0;
		int tc_icon_max_width = 0;
		int tc_outline_size = 0;

		Ref<StyleBox> tc_tab_unselected_style;
		Ref<StyleBox> tc_tab_hovered_style;
		Ref<StyleBox> tc_tab_selected_style;
		Ref<StyleBox> tc_tab_disabled_style;
		Ref<StyleBox> tc_tab_focus_style;

		Ref<Texture2D> tc_increment_icon;
		Ref<Texture2D> tc_increment_hl_icon;
		Ref<Texture2D> tc_decrement_icon;
		Ref<Texture2D> tc_decrement_hl_icon;
		Ref<Texture2D> tc_drop_mark_icon;
		Color tc_drop_mark_color;

		Color tc_font_selected_color;
		Color tc_font_hovered_color;
		Color tc_font_unselected_color;
		Color tc_font_disabled_color;
		Color tc_font_outline_color;

		Color tc_icon_selected_color;
		Color tc_icon_hovered_color;
		Color tc_icon_unselected_color;
		Color tc_icon_disabled_color;

		Ref<Font> tc_tab_font;
		int tc_tab_font_size;

	static inline PropertyListHelper base_property_helper;
	PropertyListHelper property_helper;

	HashMap<Node*, RID> tab_panels;

	int _get_tab_height() const;
	Control* _as_tab_control(Node* p_child) const;
	Vector<Control*> _get_tab_controls() const;
	void _on_theme_changed();
	void _repaint_call_deferred();
	void _repaint();
	void _repaint_internal();
	void _refresh_tab_indices();
	void _refresh_tab_names();
	void _update_margins();
	void _on_tab_changed(int p_tab);
	void _on_tab_clicked(int p_tab);
	void _on_tab_hovered(int p_tab);
	void _on_tab_selected(int p_tab);
	void _on_tab_button_pressed(int p_tab);
	void _on_active_tab_rearranged(int p_tab);

	void _drag_move_tab(int p_from_index, int p_to_index);
	void _drag_move_tab_from(TabBar* p_from_tabbar, int p_from_index, int p_to_index);

	void _popup_button_hovered(bool p_hover);
	void _popup_button_pressed();

	Size2 _get_minimum_size(bool p_use_desired_sizes) const;

protected:
	bool _property_can_revert(const String& p_name) const
	{
		return property_helper.property_can_revert(p_name);
	}

	virtual void add_child_notify(Node* p_child) override;
	virtual void move_child_notify(Node* p_child) override;
	virtual void remove_child_notify(Node* p_child) override;

public:
	virtual bool accessibility_override_tree_hierarchy() const override { return true; }

	Control* get_internal_container() { return internal_container; }

	TabBar* get_tab_bar() const;

	int get_tab_idx_at_point(const Point2& p_point) const;
	int get_tab_idx_from_control(Control* p_child) const;

	void set_tab_alignment(TabBar::AlignmentMode p_alignment);
	TabBar::AlignmentMode get_tab_alignment() const;

	void set_tabs_position(TabPosition p_tab_position);
	TabPosition get_tabs_position() const;

	void set_tab_focus_mode(FocusMode p_focus_mode);
	FocusMode get_tab_focus_mode() const;

	void set_clip_tabs(bool p_clip_tabs);
	bool get_clip_tabs() const;

	void set_tabs_visible(bool p_visible);
	bool are_tabs_visible() const;

#ifndef DISABLE_DEPRECATED
	void set_all_tabs_in_front(bool p_is_front);
	bool is_all_tabs_in_front() const;
#endif

	void set_tab_title(int p_tab, const String& p_title);
	String get_tab_title(int p_tab) const;

	void set_tab_tooltip(int p_tab, const String& p_tooltip);
	String get_tab_tooltip(int p_tab) const;

	void set_tab_icon(int p_tab, const Ref<Texture2D>& p_icon);
	Ref<Texture2D> get_tab_icon(int p_tab) const;

	void set_tab_icon_max_width(int p_tab, int p_width);
	int get_tab_icon_max_width(int p_tab) const;

	void set_tab_disabled(int p_tab, bool p_disabled);
	bool is_tab_disabled(int p_tab) const;

	void set_tab_hidden(int p_tab, bool p_hidden);
	bool is_tab_hidden(int p_tab) const;

	void set_tab_button_icon(int p_tab, const Ref<Texture2D>& p_icon);
	Ref<Texture2D> get_tab_button_icon(int p_tab) const;

	int get_tab_count() const;
	void set_current_tab(int p_current);
	int get_current_tab() const;
	int get_previous_tab() const;

	bool select_previous_available();
	bool select_next_available();

	void set_deselect_enabled(bool p_enabled);
	bool get_deselect_enabled() const;

	Control* get_tab_control(int p_idx) const;
	Control* get_current_tab_control() const;

	virtual Size2 get_minimum_size() const override;
	virtual Size2 get_inner_combined_maximum_size() const override;
	virtual Size2 get_desired_size() const override;

	void set_popup(Node* p_popup);
	Popup* get_popup() const;

	void move_tab_from_tab_container(TabContainer* p_from, int p_from_index, int p_to_index = -1);

	void set_switch_on_drag_hover(bool p_enabled);
	bool get_switch_on_drag_hover() const;
	void set_drag_to_rearrange_enabled(bool p_enabled);
	bool get_drag_to_rearrange_enabled() const;
	void set_tabs_rearrange_group(int p_group_id);
	int get_tabs_rearrange_group() const;
	void set_use_hidden_tabs_for_min_size(bool p_use_hidden_tabs);
	bool get_use_hidden_tabs_for_min_size() const;

	virtual Vector<int> get_allowed_size_flags_horizontal() const override;
	virtual Vector<int> get_allowed_size_flags_vertical() const override;

	TabContainer();
};

class Panel;
class LineEdit;
class Timer;

class PopupMenu : public Window
{

public:
	using HideReason = PopupTracker::HideReason;
	static constexpr HideReason HIDE_REASON_NONE = PopupTracker::HIDE_REASON_NONE;
	static constexpr HideReason HIDE_REASON_CANCELED = PopupTracker::HIDE_REASON_CANCELED;
	static constexpr HideReason HIDE_REASON_UNFOCUSED = PopupTracker::HIDE_REASON_UNFOCUSED;

private:
	PopupTracker::State tracker = {{}, {false, HIDE_REASON_NONE}};

	static HashMap<NativeMenu::SystemMenus, PopupMenu*> system_menus;

	struct Item
	{
		mutable RID accessibility_item_element;
		mutable bool accessibility_item_dirty = true;

		Ref<Texture2D> icon;
		int icon_max_width = 0;
		Color icon_modulate = Color(1, 1, 1, 1);
		String text;
		String xl_text;
		Ref<TextLine> text_buf;
		Ref<TextLine> accel_text_buf;

		String language;
		Control::TextDirection text_direction = Control::TEXT_DIRECTION_AUTO;
		AutoTranslateMode auto_translate_mode = AUTO_TRANSLATE_MODE_INHERIT;

		bool checked = false;
		bool visible = true;

		enum
		{
			CHECKABLE_TYPE_NONE,
			CHECKABLE_TYPE_CHECK_BOX,
			CHECKABLE_TYPE_RADIO_BUTTON,
		} checkable_type = CHECKABLE_TYPE_NONE;

		int max_states = 0;
		int state = 0;
		bool separator = false;
		bool disabled = false;
		bool indeterminate = false;
		bool dirty = true;
		int id = 0;
		String submenu_name; // Compatibility.
		PopupMenu* submenu = nullptr;
		String tooltip;
		Key accel = Key::NONE;
		int _ofs_cache = 0;
		int _height_cache = 0;
		int indent = 0;
		Ref<Shortcut> shortcut;
		bool shortcut_is_global = false;
		bool shortcut_is_disabled = false;
		bool allow_echo = false;
		bool submenu_bound = false;

		// Returns (0,0) if icon is null.
		Size2 get_icon_size() const { return icon.is_null() ? Size2() : icon->get_size(); }

		Item()
		{
			text_buf.instantiate();
			accel_text_buf.instantiate();
			checkable_type = CHECKABLE_TYPE_NONE;
		}

		Item(bool p_dummy) {}
	};

	RID accessibility_scroll_element;

	mutable Rect2i pre_popup_rect;
	void _update_shadow_offsets() const;

	static inline PropertyListHelper base_property_helper;
	PropertyListHelper property_helper;

	// To make Item available.
	friend class OptionButton;
	friend class MenuButton;

	RID global_menu;
	RID system_menu;
	NativeMenu::SystemMenus system_menu_id = NativeMenu::INVALID_MENU_ID;
	bool prefer_native = false;

	bool activated_by_keyboard = false;

	Timer* close_suspended_timer = nullptr;
	bool close_was_suspended = false;
	Timer* submenu_timer = nullptr;
	List<Rect2> autohide_areas;
	mutable Vector<Item> items;
	uint32_t initial_button_mask = 0;
	bool during_grabbed_click = false;
	bool is_scrolling = false;
	int mouse_over = -1;
	int prev_mouse_over = -1;
	int submenu_over = -1;
	int this_submenu_index =
		-1; // Always -1 for the parent popup, and always a positive int for every open submenu.
	int active_submenu_index = -1; // A positive int for the parent popup if any submenu is open.
	bool is_active_submenu_left = false;
	Vector<Point2> active_submenu_target_line;
	Point2 last_submenu_mouse_position;
	int submenu_mouse_exited_ticks_msec = -1;
	bool mouse_movement_was_tested = false;
	Point2 panel_offset_start;
	float submenu_timer_popup_delay = 0.2;
	const float CLOSE_SUSPENDED_TIMER_DELAY = 0.5;
	String _get_accel_text(const Item& p_item) const;
	int _get_mouse_over(const Point2& p_over) const;
	void _mouse_over_update(const Point2& p_over);
	virtual Size2 _get_contents_minimum_size() const override;

	int _get_item_height(int p_idx) const;
	int _get_items_total_height() const;
	Size2 _get_item_icon_size(int p_idx) const;

	void _shape_item(int p_idx) const;

	void _activate_submenu(int p_over, bool p_by_keyboard = false);
	void _submenu_timeout();
	bool _is_mouse_moving_toward_submenu(const Vector2& p_relative, bool p_is_submenu_left,
		const Vector2& p_mouse_position, const Vector<Point2>& p_active_submenu_target_line) const;
	void _close_or_suspend();
	void _close_suspended_timeout();

	uint64_t popup_time_msec = 0;
	bool hide_on_item_selection = true;
	bool hide_on_checkable_item_selection = true;
	bool hide_on_multistate_item_selection = false;
	Vector2 moved;

	HashMap<Ref<Shortcut>, int> shortcut_refcount;

	void _ref_shortcut(Ref<Shortcut> p_sc);
	void _unref_shortcut(Ref<Shortcut> p_sc);

	void _shortcut_changed();

	bool allow_search = true;
	uint64_t search_time_msec = 0;
	String search_string = "";

	bool search_bar_enabled = false;
	int search_bar_min_item_count = 0;
	bool search_bar_fuzzy_search_enabled = true;
	int search_bar_fuzzy_search_max_misses = 2;
	Panel* panel = nullptr;
	Control* vbox_container = nullptr;
	LineEdit* search_bar = nullptr;
	ScrollContainer* scroll_container = nullptr;

	const float DEFAULT_GAMEPAD_EVENT_DELAY_MS = 0.5;
	const float GAMEPAD_EVENT_REPEAT_RATE_MS = 1.0 / 20;
	float gamepad_event_delay_ms = DEFAULT_GAMEPAD_EVENT_DELAY_MS;
	bool joypad_event_process = false;

		Ref<StyleBox> tc_panel_style;
		Ref<StyleBox> tc_hover_style;

		Ref<StyleBox> tc_separator_style;
		Ref<StyleBox> tc_labeled_separator_left;
		Ref<StyleBox> tc_labeled_separator_right;

		int tc_v_separation = 0;
		int tc_h_separation = 0;
		int tc_search_bar_separation = 0;
		int tc_indent = 0;
		int tc_item_start_padding = 0;
		int tc_item_end_padding = 0;
		int tc_icon_max_width = 0;
		int tc_gutter_compact = 0;

		Ref<Texture2D> tc_checked;
		Ref<Texture2D> tc_checked_disabled;
		Ref<Texture2D> tc_unchecked;
		Ref<Texture2D> tc_unchecked_disabled;
		Ref<Texture2D> tc_indeterminate;
		Ref<Texture2D> tc_indeterminate_disabled;
		Ref<Texture2D> tc_radio_checked;
		Ref<Texture2D> tc_radio_checked_disabled;
		Ref<Texture2D> tc_radio_unchecked;
		Ref<Texture2D> tc_radio_unchecked_disabled;

		Ref<Texture2D> tc_search;
		Ref<Texture2D> tc_submenu;
		Ref<Texture2D> tc_submenu_mirrored;

		Ref<Font> tc_font;
		int tc_font_size = 0;
		Ref<Font> tc_font_separator;
		int tc_font_separator_size = 0;

		Color tc_font_color;
		Color tc_font_hover_color;
		Color tc_font_disabled_color;
		Color tc_font_accelerator_color;
		int tc_font_outline_size = 0;
		Color tc_font_outline_color;

		Color tc_font_separator_color;
		int tc_font_separator_outline_size = 0;
		Color tc_font_separator_outline_color;

	void _draw_items();
	void _update_search_bar_visibility();
	void _items_focus_entered();
	void _search_bar_text_changed(const String& p_new_text);
	void _search_bar_focus_entered();
	void _filter_items(const String& p_query);

	void _close_pressed();
	void _menu_changed();
	void _input_from_window_internal(const InputEvent& p_event);
	bool _set_item_accelerator(int p_index, const InputEvent& p_ie);
	void _set_item_checkable_type(int p_index, int p_checkable_type);
	int _get_item_checkable_type(int p_index) const;
	void _native_popup(const Rect2i& p_rect);
	String _atr(int p_idx, const String& p_text) const;
	void _submenu_hidden();

	bool shrink_height = true;
	bool shrink_width = true;

protected:
	virtual void _pre_popup(const Size2i& p_size) override;
	virtual void _post_popup() override;
	virtual Rect2i _popup_adjust_rect() const override;

	virtual void add_child_notify(Node* p_child) override;
	virtual void remove_child_notify(Node* p_child) override;
	virtual void _input_from_window(const InputEvent& p_event) override;

	virtual void _popup_base(const Rect2i& p_bounds = Rect2i()) override;
	void _notification(int p_what);
	VOLTAIRE_NOTIFICATION(PopupMenu, Window)

	bool _property_can_revert(const String& p_name) const
	{
		return property_helper.property_can_revert(p_name);
	}

	virtual String _get_accessibility_name() const override;

#ifndef DISABLE_DEPRECATED
	void _add_shortcut_bind_compat_36493(
		const Ref<Shortcut>& p_shortcut, int p_id = -1, bool p_global = false);
	void _add_icon_shortcut_bind_compat_36493(const Ref<Texture2D>& p_icon,
		const Ref<Shortcut>& p_shortcut, int p_id = -1, bool p_global = false);
	void _clear_bind_compat_79965();

	void _set_system_menu_root_bind_compat_87452(const String& p_special);
	String _get_system_menu_root_bind_compat_87452() const;

	static void _bind_compatibility_methods();
#endif

public:
	// ATTENTION: This is used by the POT generator's scene parser. If the number of properties
	// returned by `_get_items()` ever changes, this value should be updated to reflect the new
	// size.
	static const int ITEM_PROPERTY_SIZE = 10;

	virtual RID get_focused_accessibility_element() const override;

	HideReason get_hide_reason() const { return tracker.second.second; }

	void _parent_focused();

	RID bind_global_menu();
	void unbind_global_menu();
	bool is_system_menu() const;

	void set_system_menu(NativeMenu::SystemMenus p_system_menu_id);
	NativeMenu::SystemMenus get_system_menu() const;

	void add_item(const String& p_label, int p_id = -1, Key p_accel = Key::NONE);
	void add_icon_item(const Ref<Texture2D>& p_icon, const String& p_label, int p_id = -1,
		Key p_accel = Key::NONE);
	void add_check_item(const String& p_label, int p_id = -1, Key p_accel = Key::NONE);
	void add_icon_check_item(const Ref<Texture2D>& p_icon, const String& p_label, int p_id = -1,
		Key p_accel = Key::NONE);
	void add_radio_check_item(const String& p_label, int p_id = -1, Key p_accel = Key::NONE);
	void add_icon_radio_check_item(const Ref<Texture2D>& p_icon, const String& p_label,
		int p_id = -1, Key p_accel = Key::NONE);

	void add_multistate_item(const String& p_label, int p_max_states, int p_default_state = 0,
		int p_id = -1, Key p_accel = Key::NONE);

	void add_shortcut(const Ref<Shortcut>& p_shortcut, int p_id = -1, bool p_global = false,
		bool p_allow_echo = false);
	void add_icon_shortcut(const Ref<Texture2D>& p_icon, const Ref<Shortcut>& p_shortcut,
		int p_id = -1, bool p_global = false, bool p_allow_echo = false);
	void add_check_shortcut(const Ref<Shortcut>& p_shortcut, int p_id = -1, bool p_global = false);
	void add_icon_check_shortcut(const Ref<Texture2D>& p_icon, const Ref<Shortcut>& p_shortcut,
		int p_id = -1, bool p_global = false);
	void add_radio_check_shortcut(
		const Ref<Shortcut>& p_shortcut, int p_id = -1, bool p_global = false);
	void add_icon_radio_check_shortcut(const Ref<Texture2D>& p_icon,
		const Ref<Shortcut>& p_shortcut, int p_id = -1, bool p_global = false);

	void add_submenu_item(const String& p_label, const String& p_submenu, int p_id = -1);
	void add_submenu_node_item(const String& p_label, PopupMenu* p_submenu, int p_id = -1);

	void set_item_text(int p_idx, const String& p_text);

	void set_item_text_direction(int p_idx, Control::TextDirection p_text_direction);
	void set_item_language(int p_idx, const String& p_language);
	void set_item_auto_translate_mode(int p_idx, AutoTranslateMode p_mode);
	void set_item_icon(int p_idx, const Ref<Texture2D>& p_icon);
	void set_item_icon_max_width(int p_idx, int p_width);
	void set_item_icon_modulate(int p_idx, const Color& p_modulate);
	void set_item_checked(int p_idx, bool p_checked);
	void set_item_indeterminate(int p_idx, bool p_indeterminate);
	void set_item_id(int p_idx, int p_id);
	void set_item_accelerator(int p_idx, Key p_accel);
	void set_item_disabled(int p_idx, bool p_disabled);
	void set_item_submenu(int p_idx, const String& p_submenu);
	void set_item_submenu_node(int p_idx, PopupMenu* p_submenu);
	void set_item_as_separator(int p_idx, bool p_separator);
	void set_item_as_checkable(int p_idx, bool p_checkable);
	void set_item_as_radio_checkable(int p_idx, bool p_radio_checkable);
	void set_item_tooltip(int p_idx, const String& p_tooltip);
	void set_item_shortcut(int p_idx, const Ref<Shortcut>& p_shortcut, bool p_global = false);
	void set_item_indent(int p_idx, int p_indent);
	void set_item_max_states(int p_idx, int p_max_states);
	void set_item_multistate(int p_idx, int p_state);
	void toggle_item_multistate(int p_idx);
	void set_item_shortcut_disabled(int p_idx, bool p_disabled);
	void set_item_index(int p_idx, int p_target_idx);

	void toggle_item_checked(int p_idx);

	String get_item_text(int p_idx) const;
	String get_item_xl_text(int p_idx) const;
	Control::TextDirection get_item_text_direction(int p_idx) const;
	String get_item_language(int p_idx) const;
	AutoTranslateMode get_item_auto_translate_mode(int p_idx) const;
	int get_item_idx_from_text(const String& text) const;
	Ref<Texture2D> get_item_icon(int p_idx) const;
	int get_item_icon_max_width(int p_idx) const;
	Color get_item_icon_modulate(int p_idx) const;
	bool is_item_checked(int p_idx) const;
	bool is_item_indeterminate(int p_idx) const;
	int get_item_id(int p_idx) const;
	int get_item_index(int p_id) const;
	Key get_item_accelerator(int p_idx) const;
	bool is_item_disabled(int p_idx) const;
	String get_item_submenu(int p_idx) const;
	PopupMenu* get_item_submenu_node(int p_idx) const;
	bool is_item_separator(int p_idx) const;
	bool is_item_checkable(int p_idx) const;
	bool is_item_radio_checkable(int p_idx) const;
	bool is_item_shortcut_disabled(int p_idx) const;
	bool is_item_shortcut_global(int p_idx) const;
	String get_item_tooltip(int p_idx) const;
	Ref<Shortcut> get_item_shortcut(int p_idx) const;
	int get_item_indent(int p_idx) const;
	int get_item_max_states(int p_idx) const;
	int get_item_state(int p_idx) const;

	void set_focused_item(int p_idx);
	int get_focused_item() const;

	void set_item_count(int p_count);
	int get_item_count() const;

	void set_prefer_native_menu(bool p_enabled);
	bool is_prefer_native_menu() const;

	void set_search_bar_enabled(bool p_enabled);
	bool is_search_bar_enabled() const;

	void set_search_bar_min_item_count(int p_count);
	int get_search_bar_min_item_count() const;

	void set_search_bar_fuzzy_search_enabled(bool p_enabled);
	bool is_search_bar_fuzzy_search_enabled() const;

	void set_search_bar_fuzzy_search_max_misses(int p_max_misses);
	int get_search_bar_fuzzy_search_max_misses() const;

	bool is_native_menu() const;

	void scroll_to_item(int p_idx);

	bool activate_item_by_event(const InputEvent& p_event, bool p_for_global_only = false);
	void activate_item(int p_idx);

	void _about_to_popup();
	void _about_to_close();

	void remove_item(int p_idx);

	void add_separator(const String& p_text = String(), int p_id = -1);

	void clear(bool p_free_submenus = true);

#ifdef TOOLS_ENABLED
	PackedStringArray get_configuration_warnings() const override;
#endif

	void add_autohide_area(const Rect2& p_area);
	void clear_autohide_areas();

	void set_hide_on_item_selection(bool p_enabled);
	bool is_hide_on_item_selection() const;

	void set_hide_on_checkable_item_selection(bool p_enabled);
	bool is_hide_on_checkable_item_selection() const;

	void set_hide_on_multistate_item_selection(bool p_enabled);
	bool is_hide_on_multistate_item_selection() const;

	void set_submenu_popup_delay(float p_time);
	float get_submenu_popup_delay() const;

	void set_allow_search(bool p_allow);
	bool get_allow_search() const;

	void set_shrink_height(bool p_shrink);
	bool get_shrink_height() const;

	void set_shrink_width(bool p_shrink);
	bool get_shrink_width() const;

	virtual void set_visible(bool p_visible) override;

	PopupMenu();
	~PopupMenu();
};


class MenuBar : public Control
{
	Mutex mutex;

	bool switch_on_hover = true;
	bool disable_shortcuts = false;
	bool prefer_native = true;
	bool flat = false;
	int start_index = -1;

	String language;
	TextDirection text_direction = TEXT_DIRECTION_AUTO;

	using Menu = FlatTuple<String, String, Ref<TextLine>, bool, bool, RID, NativeMenu::SystemMenus>;
	static inline Menu make_menu(const String& p_name = String())
	{
		Ref<TextLine> tb;
		tb.instantiate();
		return Menu(p_name, String(), tb, false, false, RID(), NativeMenu::INVALID_MENU_ID);
	}

	Vector<Menu> menu_cache;

	int focused_menu = -1;
	int selected_menu = -1;
	int active_menu = -1;

	Vector2i old_mouse_pos;

		Ref<StyleBox> tc_normal;
		Ref<StyleBox> tc_normal_mirrored;
		Ref<StyleBox> tc_disabled;
		Ref<StyleBox> tc_disabled_mirrored;
		Ref<StyleBox> tc_pressed;
		Ref<StyleBox> tc_pressed_mirrored;
		Ref<StyleBox> tc_hover;
		Ref<StyleBox> tc_hover_mirrored;
		Ref<StyleBox> tc_hover_pressed;
		Ref<StyleBox> tc_hover_pressed_mirrored;

		Ref<Font> tc_font;
		int tc_font_size = 0;
		int tc_outline_size = 0;
		Color tc_font_outline_color;

		Color tc_font_color;
		Color tc_font_disabled_color;
		Color tc_font_pressed_color;
		Color tc_font_hover_color;
		Color tc_font_hover_pressed_color;
		Color tc_font_focus_color;

		int tc_h_separation = 0;

	int _get_index_at_point(const Point2& p_point) const;
	Rect2 _get_menu_item_rect(int p_index) const;
	void _draw_menu_item(int p_index);

	void shape(Menu& p_menu);
	void _refresh_menu_names();
	Vector<PopupMenu*> _get_popups() const;
	int get_menu_idx_from_control(PopupMenu* p_child) const;

	void _open_popup(int p_index, bool p_focus_item = false);
	void _popup_visibility_changed(bool p_visible);

	String global_menu_tag;

	void bind_global_menu();
	void unbind_global_menu();

protected:
	virtual void add_child_notify(Node* p_child) override;
	virtual void move_child_notify(Node* p_child) override;
	virtual void remove_child_notify(Node* p_child) override;

public:
	void set_switch_on_hover(bool p_enabled);
	bool is_switch_on_hover();
	void set_disable_shortcuts(bool p_disabled);

	void set_prefer_global_menu(bool p_enabled);
	bool is_prefer_global_menu() const;

	bool is_native_menu() const;

	virtual Size2 get_minimum_size() const override;

	int get_menu_count() const;

	void set_text_direction(TextDirection p_text_direction);
	TextDirection get_text_direction() const;

	void set_language(const String& p_language);
	String get_language() const;

	void set_start_index(int p_index);
	int get_start_index() const;

	void set_flat(bool p_enabled);
	bool is_flat() const;

	void set_menu_title(int p_menu, const String& p_title);
	String get_menu_title(int p_menu) const;

	void set_menu_tooltip(int p_menu, const String& p_tooltip);
	String get_menu_tooltip(int p_menu) const;

	void set_menu_disabled(int p_menu, bool p_disabled);
	bool is_menu_disabled(int p_menu) const;

	void set_menu_hidden(int p_menu, bool p_hidden);
	bool is_menu_hidden(int p_menu) const;

	PopupMenu* get_menu_popup(int p_menu) const;

	virtual String get_tooltip(const Point2& p_pos) const;

	MenuBar();
	~MenuBar() = default;
};

class MenuButton : public Control
{
	bool switch_on_hover = false;
	bool disable_shortcuts = false;
	Button* button = nullptr;
	PopupMenu* popup = nullptr;

	static inline PropertyListHelper base_property_helper;
	PropertyListHelper property_helper;

protected:

	bool _property_can_revert(const String& p_name) const
	{
		return property_helper.property_can_revert(p_name);
	}

public:
	void pressed();

	Button* get_button() const { return button; }
	PopupMenu* get_popup() const;
	void show_popup();

	void set_text(const String& p_text)
	{
		if (button) {
			button->set_text(p_text);
		}
	}
	String get_text() const { return button ? button->get_text() : String(); }
	void set_flat(bool p_flat)
	{
		if (button) {
			button->set_flat(p_flat);
		}
	}
	bool is_flat() const { return button ? button->is_flat() : true; }
	void set_disabled(bool p_disabled)
	{
		if (button) {
			button->set_disabled(p_disabled);
		}
	}
	bool is_disabled() const { return button ? button->is_disabled() : false; }

	void set_switch_on_hover(bool p_enabled);
	bool is_switch_on_hover();
	void set_disable_shortcuts(bool p_disabled);

	void set_item_count(int p_count);
	int get_item_count() const;

	virtual Size2 get_minimum_size() const override
	{
		return button ? button->get_minimum_size() : Size2();
	}

#ifdef TOOLS_ENABLED
	PackedStringArray get_configuration_warnings() const override;
#endif

	MenuButton(const String& p_text = String());
	~MenuButton();
};

class OptionButton : public Control
{
	bool disable_shortcuts = false;
	Button* button = nullptr;
	PopupMenu* popup = nullptr;
	int current = -1;
	bool fit_to_longest_item = true;
	Vector2 _cached_size;
	bool cache_refresh_pending = false;
	bool allow_reselect = false;
	bool initialized = false;
	int queued_current = -1;

		Ref<StyleBox> tc_normal;

		Color tc_font_color;
		Color tc_font_focus_color;
		Color tc_font_pressed_color;
		Color tc_font_hover_color;
		Color tc_font_hover_pressed_color;
		Color tc_font_disabled_color;

		int tc_h_separation = 0;

		Ref<Texture2D> tc_arrow_icon;
		int tc_arrow_margin = 0;
		int tc_modulate_arrow = 0;


	static inline PropertyListHelper base_property_helper;
	PropertyListHelper property_helper;

	void _focused(int p_which);
	void _selected(int p_which);
	void _select(int p_which, bool p_emit = false);
	void _select_int(int p_which);
	void _refresh_size_cache();

	void _dummy_setter() {}

	void pressed();

protected:
	Size2 get_minimum_size() const override;
	void _queue_update_size_cache();
	String _get_translated_text(const String& p_text) const;


	bool _property_can_revert(const String& p_name) const
	{
		return property_helper.property_can_revert(p_name);
	}

public:
	static const int ITEM_PROPERTY_SIZE = 5;

	Button* get_button() const { return button; }
	void set_text(const String& p_text)
	{
		if (button) {
			button->set_text(p_text);
		}
	}
	String get_text() const { return button ? button->get_text() : String(); }
	void set_disabled(bool p_disabled)
	{
		if (button) {
			button->set_disabled(p_disabled);
		}
	}
	bool is_disabled() const { return button ? button->is_disabled() : false; }

	void add_icon_item(const Ref<Texture2D>& p_icon, const String& p_label, int p_id = -1);
	void add_item(const String& p_label, int p_id = -1);

	void set_item_text(int p_idx, const String& p_text);
	void set_item_icon(int p_idx, const Ref<Texture2D>& p_icon);
	void set_item_id(int p_idx, int p_id);
	void set_item_tooltip(int p_idx, const String& p_tooltip);
	void set_item_auto_translate_mode(int p_idx, AutoTranslateMode p_mode);

	String get_item_text(int p_idx) const;
	Ref<Texture2D> get_item_icon(int p_idx) const;
	int get_item_id(int p_idx) const;
	int get_item_index(int p_id) const;
	bool is_item_disabled(int p_idx) const;
	bool is_item_separator(int p_idx) const;
	String get_item_tooltip(int p_idx) const;
	AutoTranslateMode get_item_auto_translate_mode(int p_idx) const;

	bool is_search_bar_enabled() const;

	int get_search_bar_min_item_count() const;

	void set_search_bar_fuzzy_search_enabled(bool p_enabled);
	bool is_search_bar_fuzzy_search_enabled() const;

	void set_search_bar_fuzzy_search_max_misses(int p_max_misses);
	int get_search_bar_fuzzy_search_max_misses() const;

	bool has_selectable_items() const;
	int get_selectable_item(bool p_from_last = false) const;

	void set_item_count(int p_count);
	int get_item_count() const;
	void set_fit_to_longest_item(bool p_fit);
	bool is_fit_to_longest_item() const;

	void set_allow_reselect(bool p_allow);
	bool get_allow_reselect() const;

	void add_separator(const String& p_text = "");

	void clear();

	void select(int p_idx);
	int get_selected() const;
	int get_selected_id() const;

	void remove_item(int p_idx);

	PopupMenu* get_popup() const;
	void show_popup();

	void set_disable_shortcuts(bool p_disabled);

#ifdef TOOLS_ENABLED
	PackedStringArray get_configuration_warnings() const override;
#endif

	OptionButton(const String& p_text = String());
	~OptionButton();
};

class TextureRect : public Control
{
public:
	enum ExpandMode
	{
		EXPAND_KEEP_SIZE,
		EXPAND_IGNORE_SIZE,
		EXPAND_FIT_WIDTH,
		EXPAND_FIT_WIDTH_PROPORTIONAL,
		EXPAND_FIT_HEIGHT,
		EXPAND_FIT_HEIGHT_PROPORTIONAL,
	};

	enum StretchMode
	{
		STRETCH_SCALE,
		STRETCH_TILE,
		STRETCH_KEEP,
		STRETCH_KEEP_CENTERED,
		STRETCH_KEEP_ASPECT,
		STRETCH_KEEP_ASPECT_CENTERED,
		STRETCH_KEEP_ASPECT_COVERED,
	};

private:
	bool hflip = false;
	bool vflip = false;
	Ref<Texture2D> texture;
	ExpandMode expand_mode = EXPAND_KEEP_SIZE;
	StretchMode stretch_mode = STRETCH_SCALE;

	void _texture_changed();

protected:
	virtual Size2 get_minimum_size() const override;

public:
	void set_texture(const Ref<Texture2D>& p_tex);
	Ref<Texture2D> get_texture() const;

	void set_expand_mode(ExpandMode p_mode);
	ExpandMode get_expand_mode() const;

	void set_stretch_mode(StretchMode p_mode);
	StretchMode get_stretch_mode() const;

	void set_flip_h(bool p_flip);
	bool is_flipped_h() const;

	void set_flip_v(bool p_flip);
	bool is_flipped_v() const;

	PackedStringArray get_configuration_warnings() const override;

	TextureRect();
	~TextureRect();
};

#include "core/io/ip.hh"

class LabelSettings : public Resource
{
public:
	using StackedOutlineData = Pair<int32_t, Color>;

	using StackedShadowData = Pair<Pair<Vector2, Color>, int32_t>;

private:
	real_t line_spacing = 3;
	real_t paragraph_spacing = 0;

	Ref<Font> font;
	int font_size = Font::DEFAULT_FONT_SIZE;
	Color font_color = Color(1, 1, 1);

	int outline_size = 0;
	Color outline_color = Color(1, 1, 1);

	int shadow_size = 1;
	Color shadow_color = Color(0, 0, 0, 0);
	Vector2 shadow_offset = Vector2(1, 1);

	Vector<StackedOutlineData> stacked_outline_data;
	Vector<StackedShadowData> stacked_shadow_data;

	static inline PropertyListHelper stacked_outline_base_property_helper;
	static inline PropertyListHelper stacked_shadow_base_property_helper;
	PropertyListHelper stacked_outline_property_helper;
	PropertyListHelper stacked_shadow_property_helper;

	void _font_changed();

protected:

	bool _property_can_revert(const String& p_name) const
	{
		return stacked_outline_property_helper.property_can_revert(p_name) ||
			   stacked_shadow_property_helper.property_can_revert(p_name);
	}

public:
	void set_line_spacing(real_t p_spacing);
	real_t get_line_spacing() const;

	void set_paragraph_spacing(real_t p_spacing);
	real_t get_paragraph_spacing() const;

	void set_font(const Ref<Font>& p_font);
	Ref<Font> get_font() const;

	void set_font_size(int p_size);
	int get_font_size() const;

	void set_font_color(const Color& p_color);
	Color get_font_color() const;

	void set_outline_size(int p_size);
	int get_outline_size() const;

	void set_outline_color(const Color& p_color);
	Color get_outline_color() const;

	void set_shadow_size(int p_size);
	int get_shadow_size() const;

	void set_shadow_color(const Color& p_color);
	Color get_shadow_color() const;

	void set_shadow_offset(const Vector2& p_offset);
	Vector2 get_shadow_offset() const;

	Vector<StackedOutlineData> get_stacked_outline_data() const;
	int get_stacked_outline_count() const;
	void set_stacked_outline_count(int p_count);
	void add_stacked_outline(int p_index = -1);
	void move_stacked_outline(int p_from_index, int p_to_position);
	void remove_stacked_outline(int p_index);
	void set_stacked_outline_size(int p_index, int p_size);
	int get_stacked_outline_size(int p_index) const;
	void set_stacked_outline_color(int p_index, const Color& p_color);
	Color get_stacked_outline_color(int p_index) const;

	Vector<StackedShadowData> get_stacked_shadow_data() const;
	int get_stacked_shadow_count() const;
	void set_stacked_shadow_count(int p_count);
	void add_stacked_shadow(int p_index = -1);
	void move_stacked_shadow(int p_from_index, int p_to_position);
	void remove_stacked_shadow(int p_index);
	void set_stacked_shadow_offset(int p_index, const Vector2& p_offset);
	Vector2 get_stacked_shadow_offset(int p_index) const;
	void set_stacked_shadow_color(int p_index, const Color& p_color);
	Color get_stacked_shadow_color(int p_index) const;
	void set_stacked_shadow_outline_size(int p_index, int p_size);
	int get_stacked_shadow_outline_size(int p_index) const;

	LabelSettings() {}
};

class Label : public Control
{
private:
	HorizontalAlignment horizontal_alignment = HORIZONTAL_ALIGNMENT_LEFT;
	VerticalAlignment vertical_alignment = VERTICAL_ALIGNMENT_TOP;
	String text;
	String xl_text;
	TextServer::AutowrapMode autowrap_mode = TextServer::AUTOWRAP_OFF;
	uint32_t autowrap_flags_trim =
		TextServer::BREAK_TRIM_START_EDGE_SPACES | TextServer::BREAK_TRIM_END_EDGE_SPACES;
	uint32_t jst_flags =
		TextServer::JUSTIFICATION_WORD_BOUND | TextServer::JUSTIFICATION_KASHIDA |
		TextServer::JUSTIFICATION_SKIP_LAST_LINE |
		TextServer::JUSTIFICATION_DO_NOT_SKIP_SINGLE_LINE;
	bool clip = false;
	String el_char = U"…";
	TextServer::OverrunBehavior overrun_behavior = TextServer::OVERRUN_NO_TRIMMING;
	mutable Size2 minsize;
	bool uppercase = false;

	using Paragraph = Pair<Pair<Pair<bool, bool>, int>, Pair<String, Pair<RID, Vector<RID>>>>;

	mutable bool dirty = true;
	mutable bool font_dirty = true;
	mutable bool text_dirty = true;
	mutable Vector<Paragraph> paragraphs;
	mutable int total_line_count = 0;
	String paragraph_separator = "\\n";

	String language;
	TextDirection text_direction = TEXT_DIRECTION_AUTO;
	TextServer::StructuredTextParser st_parser = TextServer::STRUCTURED_TEXT_DEFAULT;
	TextServer::VisibleCharactersBehavior visible_chars_behavior =
		TextServer::VC_CHARS_BEFORE_SHAPING;
	int visible_chars = -1;
	float visible_ratio = 1.0;
	int lines_skipped = 0;
	int max_lines_visible = -1;
	PackedFloat32Array tab_stops;

	Ref<LabelSettings> settings;

		Ref<StyleBox> tc_normal_style;
		Ref<StyleBox> tc_focus_style;
		Ref<Font> tc_font;

		int tc_font_size = 0;
		int tc_line_spacing = 0;
		int tc_paragraph_spacing = 0;
		Color tc_font_color;
		Color tc_font_shadow_color;
		Point2 tc_font_shadow_offset;
		Color tc_font_outline_color;
		int tc_font_outline_size;
		int tc_font_shadow_outline_size;


	Rect2 _get_line_rect(int p_para, int p_line) const;
	void _ensure_shaped() const;
	void _update_visible() const;
	void _shape() const;
	void _invalidate();
	void _maximum_size_changed();

protected:
	RID get_line_rid(int p_line) const;
	Rect2 get_line_rect(int p_line) const;
	int get_layout_data(Vector2& r_offset, int& r_last_line, int& r_line_spacing) const;


public:
	virtual Size2 get_minimum_size() const override;
	virtual Size2 get_desired_size() const override;
	virtual PackedStringArray get_configuration_warnings() const override;

	void set_horizontal_alignment(HorizontalAlignment p_alignment);
	HorizontalAlignment get_horizontal_alignment() const;

	void set_vertical_alignment(VerticalAlignment p_alignment);
	VerticalAlignment get_vertical_alignment() const;

	void set_text(const String& p_string);
	String get_text() const;

	void set_label_settings(const Ref<LabelSettings>& p_settings);
	Ref<LabelSettings> get_label_settings() const;

	void set_text_direction(TextDirection p_text_direction);
	TextDirection get_text_direction() const;

	void set_language(const String& p_language);
	String get_language() const;

	void set_paragraph_separator(const String& p_paragraph_separator);
	String get_paragraph_separator() const;

	void set_structured_text_bidi_override(TextServer::StructuredTextParser p_parser);
	TextServer::StructuredTextParser get_structured_text_bidi_override() const;

	void set_autowrap_mode(TextServer::AutowrapMode p_mode);
	TextServer::AutowrapMode get_autowrap_mode() const;

	void set_autowrap_trim_flags(uint32_t p_flags);
	uint32_t get_autowrap_trim_flags() const;

	void set_justification_flags(uint32_t p_flags);
	uint32_t get_justification_flags() const;

	void set_uppercase(bool p_uppercase);
	bool is_uppercase() const;

	void set_visible_characters_behavior(TextServer::VisibleCharactersBehavior p_behavior);
	TextServer::VisibleCharactersBehavior get_visible_characters_behavior() const;

	void set_visible_characters(int p_amount);
	int get_visible_characters() const;
	int get_total_character_count() const;

	void set_visible_ratio(float p_ratio);
	float get_visible_ratio() const;

	void set_clip_text(bool p_clip);
	bool is_clipping_text() const;

	void set_tab_stops(const PackedFloat32Array& p_tab_stops);
	PackedFloat32Array get_tab_stops() const;

	void set_text_overrun_behavior(TextServer::OverrunBehavior p_behavior);
	TextServer::OverrunBehavior get_text_overrun_behavior() const;

	void set_ellipsis_char(const String& p_char);
	String get_ellipsis_char() const;

	void set_lines_skipped(int p_lines);
	int get_lines_skipped() const;

	void set_max_lines_visible(int p_lines);
	int get_max_lines_visible() const;

	int get_line_height(int p_line = -1) const;
	int get_line_count() const;
	int get_visible_line_count() const;

	Rect2 get_character_bounds(int p_pos) const;

	Label(const String& p_text = String()) : text(p_text) {}
	~Label();

	template <typename... VarArgsFunc, typename... VarArgs>
	void draw_text(bool p_rtl, int p_ellipsis_pos, int p_ellipsis_gl_size,
		const Glyph* p_ellipsis_glyphs, bool p_trim_chars, int p_para_start, int p_visible_chars,
		bool p_trim_glyphs_ltr, int& p_processed_glyphs_step, int p_processed_glyphs,
		int p_visible_glyphs, bool p_trim_glyphs_rtl, int p_total_glyphs, const RID& p_ci,
		const Vector2& p_ofs, int p_gl_size, int p_trim_pos, const Glyph* p_glyphs,
		const Color& p_color,
		void (*p_draw_func)(const Glyph& p_gl, const RID& p_canvas,
			const Color& p_font_outline_color, const Vector2& p_ofs, VarArgsFunc... p_args),
		VarArgs&&... p_args)
	{
		p_processed_glyphs_step = p_processed_glyphs;
		Vector2 offset_step = p_ofs; /* Draw RTL ellipsis string when necessary. */
		if (p_rtl && p_ellipsis_pos >= 0) {
			for (int gl_idx = p_ellipsis_gl_size - 1; gl_idx >= 0; gl_idx--) {
				for (int j = 0; j < p_ellipsis_glyphs[gl_idx].repeat; j++) {
					bool skip =
						(p_trim_chars &&
							p_ellipsis_glyphs[gl_idx].end + p_para_start > p_visible_chars) ||
						(p_trim_glyphs_ltr && (p_processed_glyphs_step >= p_visible_glyphs)) ||
						(p_trim_glyphs_rtl &&
							(p_processed_glyphs_step < p_total_glyphs - p_visible_glyphs));
					if (!skip) {
						p_draw_func(p_ellipsis_glyphs[gl_idx], p_ci, p_color, offset_step,
							std::forward<VarArgs>(p_args)...);
					}
					p_processed_glyphs_step++;
					offset_step.x += p_ellipsis_glyphs[gl_idx].advance;
				}
			}
		}									  /* Draw main text. */
		for (int j = 0; j < p_gl_size; j++) { /* Trim when necessary. */
			if (p_trim_pos >= 0) {
				if (p_rtl) {
					if (j < p_trim_pos) {
						continue;
					}
				}
				else {
					if (j >= p_trim_pos) {
						break;
					}
				}
			}
			for (int k = 0; k < p_glyphs[j].repeat; k++) {
				bool skip = (p_trim_chars && p_glyphs[j].end + p_para_start > p_visible_chars) ||
							(p_trim_glyphs_ltr && (p_processed_glyphs_step >= p_visible_glyphs)) ||
							(p_trim_glyphs_rtl &&
								(p_processed_glyphs_step < p_total_glyphs - p_visible_glyphs));
				if (!skip) {
					p_draw_func(
						p_glyphs[j], p_ci, p_color, offset_step, std::forward<VarArgs>(p_args)...);
				}
				p_processed_glyphs_step++;
				offset_step.x += p_glyphs[j].advance;
			}
		} /* Draw LTR ellipsis string when necessary. */
		if (!p_rtl && p_ellipsis_pos >= 0) {
			for (int gl_idx = 0; gl_idx < p_ellipsis_gl_size; gl_idx++) {
				for (int j = 0; j < p_ellipsis_glyphs[gl_idx].repeat; j++) {
					bool skip =
						(p_trim_chars &&
							p_ellipsis_glyphs[gl_idx].end + p_para_start > p_visible_chars) ||
						(p_trim_glyphs_ltr && (p_processed_glyphs_step >= p_visible_glyphs)) ||
						(p_trim_glyphs_rtl &&
							(p_processed_glyphs_step < p_total_glyphs - p_visible_glyphs));
					if (!skip) {
						p_draw_func(p_ellipsis_glyphs[gl_idx], p_ci, p_color, offset_step,
							std::forward<VarArgs>(p_args)...);
					}
					p_processed_glyphs_step++;
					offset_step.x += p_ellipsis_glyphs[gl_idx].advance;
				}
			}
		}
	}
};

class ItemList : public Control
{
public:
	enum IconMode
	{
		ICON_MODE_TOP,
		ICON_MODE_LEFT
	};

	enum SelectMode
	{
		SELECT_SINGLE,
		SELECT_MULTI,
		SELECT_TOGGLE,
	};

	enum ScrollHintMode
	{
		SCROLL_HINT_MODE_DISABLED,
		SCROLL_HINT_MODE_BOTH,
		SCROLL_HINT_MODE_TOP,
		SCROLL_HINT_MODE_BOTTOM,
	};

private:
	struct Item
	{
		mutable RID accessibility_item_element;
		mutable bool accessibility_item_dirty = true;

		Ref<Texture2D> icon;
		bool icon_transposed = false;
		Rect2i icon_region;
		Color icon_modulate = Color(1, 1, 1, 1);
		Ref<Texture2D> tag_icon;
		String text;
		String xl_text;
		Ref<TextParagraph> text_buf;
		String language;
		TextDirection text_direction = TEXT_DIRECTION_AUTO;
		AutoTranslateMode auto_translate_mode = AUTO_TRANSLATE_MODE_INHERIT;

		bool selectable = true;
		bool selected = false;
		bool disabled = false;
		bool tooltip_enabled = true;
		String tooltip;
		Color custom_fg;
		Color custom_bg = Color(0.0, 0.0, 0.0, 0.0);

		int column = 0;
		Rect2 rect_cache;
		Rect2 min_rect_cache;

		Size2 get_icon_size() const;

		bool operator<(const Item& p_another) const { return text < p_another.text; }

		Item() { text_buf.instantiate(); }

		Item(bool p_dummy) {}
	};

	RID accessibility_scroll_element;

	static inline PropertyListHelper base_property_helper;
	PropertyListHelper property_helper;

	int current = -1;
	int hovered = -1;
	int prev_hovered = -1;
	int shift_anchor = -1;

	bool shape_changed = true;

	bool ensure_selected_visible = false;
	bool same_column_width = false;
	bool allow_search = true;

	bool auto_width = false;
	float auto_width_value = 0.0;

	bool auto_height = false;
	float auto_height_value = 0.0;

	bool wraparound_items = true;

	Vector<Item> items;
	Vector<int> separators;

	SelectMode select_mode = SELECT_SINGLE;
	IconMode icon_mode = ICON_MODE_LEFT;
	ScrollBar* scroll_bar_v = nullptr;
	ScrollBar* scroll_bar_h = nullptr;
	TextServer::OverrunBehavior text_overrun_behavior = TextServer::OVERRUN_TRIM_ELLIPSIS;

	ScrollHintMode scroll_hint_mode = SCROLL_HINT_MODE_DISABLED;
	bool tile_scroll_hint = false;

	uint64_t search_time_msec = 0;
	String search_string;

	int current_columns = 1;
	int fixed_column_width = 0;
	int max_text_lines = 1;
	int max_columns = 1;

	Size2 fixed_icon_size;
	Size2 fixed_tag_icon_size;

	int defer_select_single = -1;
	bool allow_rmb_select = false;
	bool allow_reselect = false;

	real_t icon_scale = 1.0;

	bool do_autoscroll_to_bottom = false;

	void _scroll_changed(double);
	void _mouse_exited();
	void _shift_range_select(int p_from, int p_to);

protected:
		int tc_h_separation = 0;
		int tc_v_separation = 0;
		int tc_scroll_bar_h_separation = 0;

		Ref<StyleBox> tc_panel_style;
		Ref<StyleBox> tc_focus_style;

		Ref<Font> tc_font;
		int tc_font_size = 0;
		Color tc_font_color;
		Color tc_font_hovered_color;
		Color tc_font_hovered_selected_color;
		Color tc_font_selected_color;
		int tc_font_outline_size = 0;
		Color tc_font_outline_color;
		Color tc_font_disabled_color;
		Color tc_font_disabled_hovered_color;

		int tc_line_separation = 0;
		int tc_icon_margin = 0;
		Ref<StyleBox> tc_hovered_style;
		Ref<StyleBox> tc_hovered_selected_style;
		Ref<StyleBox> tc_hovered_selected_focus_style;
		Ref<StyleBox> tc_selected_style;
		Ref<StyleBox> tc_selected_focus_style;
		Ref<StyleBox> tc_cursor_style;
		Ref<StyleBox> tc_cursor_focus_style;
		Ref<StyleBox> tc_disabled_style;
		Ref<StyleBox> tc_disabled_hovered_style;
		Color tc_guide_color;

		Ref<Texture2D> tc_scroll_hint;
		Color tc_scroll_hint_color;


	bool _property_can_revert(const String& p_name) const
	{
		return property_helper.property_can_revert(p_name);
	}

public:
	virtual RID get_focused_accessibility_element() const override;

	int add_item(const String& p_item, const Ref<Texture2D>& p_texture = Ref<Texture2D>(),
		bool p_selectable = true);
	int add_icon_item(const Ref<Texture2D>& p_item, bool p_selectable = true);

	void set_item_text(int p_idx, const String& p_text);
	String get_item_text(int p_idx) const;

	void set_item_text_direction(int p_idx, TextDirection p_text_direction);
	TextDirection get_item_text_direction(int p_idx) const;

	void set_item_language(int p_idx, const String& p_language);
	String get_item_language(int p_idx) const;

	void set_item_auto_translate_mode(int p_idx, AutoTranslateMode p_mode);
	AutoTranslateMode get_item_auto_translate_mode(int p_idx) const;

	void set_item_icon(int p_idx, const Ref<Texture2D>& p_icon);
	Ref<Texture2D> get_item_icon(int p_idx) const;

	void set_item_icon_transposed(int p_idx, const bool transposed);
	bool is_item_icon_transposed(int p_idx) const;

	void set_item_icon_region(int p_idx, const Rect2& p_region);
	Rect2 get_item_icon_region(int p_idx) const;

	void set_item_icon_modulate(int p_idx, const Color& p_modulate);
	Color get_item_icon_modulate(int p_idx) const;

	void set_item_selectable(int p_idx, bool p_selectable);
	bool is_item_selectable(int p_idx) const;

	void set_item_disabled(int p_idx, bool p_disabled);
	bool is_item_disabled(int p_idx) const;

	void set_item_tag_icon(int p_idx, const Ref<Texture2D>& p_tag_icon);

	void set_item_tooltip_enabled(int p_idx, const bool p_enabled);
	bool is_item_tooltip_enabled(int p_idx) const;

	void set_item_tooltip(int p_idx, const String& p_tooltip);
	String get_item_tooltip(int p_idx) const;

	void set_item_custom_bg_color(int p_idx, const Color& p_custom_bg_color);
	Color get_item_custom_bg_color(int p_idx) const;

	void set_item_custom_fg_color(int p_idx, const Color& p_custom_fg_color);
	Color get_item_custom_fg_color(int p_idx) const;

	Rect2 get_item_rect(int p_idx, bool p_expand = true) const;

	void set_text_overrun_behavior(TextServer::OverrunBehavior p_behavior);
	TextServer::OverrunBehavior get_text_overrun_behavior() const;

	void select(int p_idx, bool p_single = true);
	void deselect(int p_idx);
	void deselect_all();
	bool is_selected(int p_idx) const;
	Vector<int> get_selected_items();
	bool is_anything_selected();

	void set_current(int p_current);
	int get_current() const;

	void move_item(int p_from_idx, int p_to_idx);

	void set_item_count(int p_count);
	int get_item_count() const;
	void remove_item(int p_idx);

	void clear();

	void set_fixed_column_width(int p_size);
	int get_fixed_column_width() const;

	void set_same_column_width(bool p_enable);
	bool is_same_column_width() const;

	void set_max_text_lines(int p_lines);
	int get_max_text_lines() const;

	void set_max_columns(int p_amount);
	int get_max_columns() const;

	void set_select_mode(SelectMode p_mode);
	SelectMode get_select_mode() const;

	void set_icon_mode(IconMode p_mode);
	IconMode get_icon_mode() const;

	void set_fixed_icon_size(const Size2i& p_size);
	Size2i get_fixed_icon_size() const;

	void set_fixed_tag_icon_size(const Size2i& p_size);

	void set_allow_rmb_select(bool p_allow);
	bool get_allow_rmb_select() const;

	void set_allow_reselect(bool p_allow);
	bool get_allow_reselect() const;

	void set_allow_search(bool p_allow);
	bool get_allow_search() const;

	void ensure_current_is_visible();
	void center_on_current(bool p_center_verically = true, bool p_center_horizontally = true);

	void sort_items_by_text();

	virtual AutoTranslateMode get_tooltip_auto_translate_mode_at(const Point2& p_at) const override;
	int get_item_at_position(const Point2& p_pos, bool p_exact = false) const;
	bool is_pos_at_end_of_items(const Point2& p_pos) const;

	void set_icon_scale(real_t p_scale);
	real_t get_icon_scale() const;

	void set_auto_width(bool p_enable);
	bool has_auto_width() const;

	void set_auto_height(bool p_enable);
	bool has_auto_height() const;

	void set_wraparound_items(bool p_enable);
	bool has_wraparound_items() const;

	Size2 get_minimum_size() const override;

	void set_autoscroll_to_bottom(const bool p_enable);

	void force_update_list_size();

	ScrollBar* get_v_scroll_bar() { return scroll_bar_v; }

	ScrollBar* get_h_scroll_bar() { return scroll_bar_h; }

	void set_scroll_hint_mode(ScrollHintMode p_mode);
	ScrollHintMode get_scroll_hint_mode() const;

	void set_tile_scroll_hint(bool p_enable);
	bool is_scroll_hint_tiled();

	ItemList();
	~ItemList();
};

class NinePatchRect : public Control
{
public:
	enum AxisStretchMode
	{
		AXIS_STRETCH_MODE_STRETCH,
		AXIS_STRETCH_MODE_TILE,
		AXIS_STRETCH_MODE_TILE_FIT,
	};

	bool draw_center = true;
	int margin[4] = {};
	Rect2 region_rect;
	Ref<Texture2D> texture;

	AxisStretchMode axis_h = AXIS_STRETCH_MODE_STRETCH;
	AxisStretchMode axis_v = AXIS_STRETCH_MODE_STRETCH;

	void _texture_changed();

protected:
	void _notification(int p_what);
	VOLTAIRE_NOTIFICATION(NinePatchRect, Control)
	virtual Size2 get_minimum_size() const override;

public:
	void set_texture(const Ref<Texture2D>& p_tex);
	Ref<Texture2D> get_texture() const;

	void set_patch_margin(Side p_side, int p_size);
	int get_patch_margin(Side p_side) const;

	void set_region_rect(const Rect2& p_region_rect);
	Rect2 get_region_rect() const;

	void set_draw_center(bool p_enabled);
	bool is_draw_center_enabled() const;

	void set_h_axis_stretch_mode(AxisStretchMode p_mode);
	AxisStretchMode get_h_axis_stretch_mode() const;

	void set_v_axis_stretch_mode(AxisStretchMode p_mode);
	AxisStretchMode get_v_axis_stretch_mode() const;

	NinePatchRect();
	~NinePatchRect();
};

class ReferenceRect : public Control {

	Color border_color = Color(1, 0, 0);
	float border_width = 1.0;
	bool editor_only = true;

protected:
	void _notification(int p_what);
	VOLTAIRE_NOTIFICATION(ReferenceRect, Control)

public:
	void set_border_color(const Color &p_color);
	Color get_border_color() const;

	void set_border_width(float p_width);
	float get_border_width() const;

	void set_editor_only(const bool &p_enabled);
	bool get_editor_only() const;
};

class Panel : public Control
{
		Ref<StyleBox> tc_panel_style;

	bool fit_children = false;

protected:
	void _notification(int p_what);
	VOLTAIRE_NOTIFICATION(Panel, Control)

public:
	void set_fit_children(bool p_fit) { fit_children = p_fit; }
	bool is_fitting_children() const { return fit_children; }

	virtual Size2 get_inner_combined_maximum_size() const override;

	Panel(bool p_fit_children = false);
};

class LineEdit;

using DialogChrome = FlatTuple<
	Window*, Panel*, Label*, Control*, Button*, Button*,
	bool, bool, String, String, bool, bool,
	Ref<StyleBox>, int, int, int>;
inline bool dlg_chrome_swap_cancel_ok = false;
inline DialogChrome make_dialog_chrome(bool p_with_cancel = false)
{
	return DialogChrome{nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
		p_with_cancel, false, String(), "OK", true, true,
		Ref<StyleBox>(), 0, 0, 0};
}
void dlg_chrome_init_controls(DialogChrome& r_c, Window* p_owner);
bool dlg_chrome_handle_escape_input(const DialogChrome& r_c, const InputEvent& p_event);
bool dlg_chrome_should_cancel_on_parent_focus(const DialogChrome& r_c, const Window* p_owner);
inline void dlg_chrome_post_popup(DialogChrome& r_c) { tuple_get<7>(r_c) = true; }
void dlg_chrome_update_child_rects(DialogChrome& r_c, Window* p_owner);
void dlg_chrome_update_ok_text(DialogChrome& r_c, Window* p_owner);
void dlg_chrome_set_default_ok_text(DialogChrome& r_c, Window* p_owner, const String& p_text);
void dlg_chrome_set_cancel_button_text(DialogChrome& r_c, const String& p_cancel_button_text);
String dlg_chrome_get_cancel_button_text(const DialogChrome& r_c);
void dlg_chrome_set_text(DialogChrome& r_c, Window* p_owner, const String& p_text);
String dlg_chrome_get_text(const DialogChrome& r_c);
void dlg_chrome_set_autowrap(DialogChrome& r_c, bool p_autowrap);
bool dlg_chrome_has_autowrap(const DialogChrome& r_c);
void dlg_chrome_set_ok_button_text(DialogChrome& r_c, Window* p_owner, const String& p_ok_button_text);

class Dialog : public Window
{
	DialogChrome chrome = make_dialog_chrome(false);

	void _parent_focused();
	void _text_submitted(const String& p_text);
	void _ok_pressed();
	void _cancel_pressed();
	void _update_child_rects() { dlg_chrome_update_child_rects(chrome, this); }

protected:
	virtual void _input_from_window(const InputEvent& p_event) override;
	virtual Size2 _get_contents_minimum_size() const override;
	virtual void _post_popup() override;

	void _notification(int p_what);
	VOLTAIRE_NOTIFICATION(Dialog, Window)

public:
	Label* get_label() { return tuple_get<2>(chrome); }

	Button* get_ok_button() { return tuple_get<4>(chrome); }
	Button* get_cancel_button() { return tuple_get<5>(chrome); }

	void set_cancel_button_enabled(bool p_enabled) { tuple_get<6>(chrome) = p_enabled; }
	bool is_cancel_button_enabled() const { return tuple_get<6>(chrome); }

	void set_cancel_button_text(String p_cancel_button_text)
	{
		dlg_chrome_set_cancel_button_text(chrome, p_cancel_button_text);
	}
	String get_cancel_button_text() const { return dlg_chrome_get_cancel_button_text(chrome); }

	static void set_swap_cancel_ok(bool p_swap);

	void set_hide_on_ok(bool p_hide) { tuple_get<10>(chrome) = p_hide; }
	bool get_hide_on_ok() const { return tuple_get<10>(chrome); }

	void set_close_on_escape(bool p_enable) { tuple_get<11>(chrome) = p_enable; }
	bool get_close_on_escape() const { return tuple_get<11>(chrome); }

	void set_text(String p_text) { dlg_chrome_set_text(chrome, this, p_text); }
	String get_text() const { return dlg_chrome_get_text(chrome); }

	void set_autowrap(bool p_autowrap) { dlg_chrome_set_autowrap(chrome, p_autowrap); }
	bool has_autowrap() const { return dlg_chrome_has_autowrap(chrome); }

	void set_ok_button_text(String p_ok_button_text)
	{
		dlg_chrome_set_ok_button_text(chrome, this, p_ok_button_text);
	}
	String get_ok_button_text() const { return tuple_get<8>(chrome); }

	Dialog(bool p_with_cancel = false);
	~Dialog() = default;
};

#include "core/io/net_socket.hh"

class DirAccess;
class ItemList;
class LineEdit;
class MenuButton;
class OptionButton;
class PopupMenu;
class Separator;

class FileDialog : public Window
{
	inline static constexpr int MAX_RECENTS = 20;

	DialogChrome chrome = make_dialog_chrome(true);

	using Option = Pair<String, Pair<Vector<String>, int>>;



	enum class FileSortOption
	{
		NAME,
		NAME_REVERSE,
		TYPE,
		TYPE_REVERSE,
		MODIFIED_TIME,
		MODIFIED_TIME_REVERSE,
		MAX
	};

public:
	enum Access
	{
		ACCESS_RESOURCES,
		ACCESS_USERDATA,
		ACCESS_FILESYSTEM,
	};

	enum FileMode
	{
		FILE_MODE_OPEN_FILE,
		FILE_MODE_OPEN_FILES,
		FILE_MODE_OPEN_DIR,
		FILE_MODE_OPEN_ANY,
		FILE_MODE_SAVE_FILE,
	};

	enum DisplayMode
	{
		DISPLAY_THUMBNAILS,
		DISPLAY_LIST,
		DISPLAY_MAX
	};

	enum ItemMenu
	{
		ITEM_MENU_COPY_PATH,
		ITEM_MENU_DELETE,
		ITEM_MENU_REFRESH,
		ITEM_MENU_NEW_FOLDER,
		ITEM_MENU_SHOW_IN_EXPLORER,
		ITEM_MENU_SHOW_BUNDLE_CONTENT,
		// Not in the menu, only for shortcuts.
		ITEM_MENU_GO_UP,
		ITEM_MENU_TOGGLE_HIDDEN,
		ITEM_MENU_FIND,
		ITEM_MENU_FOCUS_PATH,
	};

	enum Customization
	{
		CUSTOMIZATION_HIDDEN_FILES,
		CUSTOMIZATION_CREATE_FOLDER,
		CUSTOMIZATION_FILE_FILTER,
		CUSTOMIZATION_FILE_SORT,
		CUSTOMIZATION_FAVORITES,
		CUSTOMIZATION_RECENT,
		CUSTOMIZATION_LAYOUT,
		CUSTOMIZATION_OVERWRITE_WARNING,
		CUSTOMIZATION_DELETE,
		CUSTOMIZATION_MAX
	};

	typedef void (*RegisterFunc)(FileDialog*);

	inline static RegisterFunc register_func = nullptr;
	inline static RegisterFunc unregister_func = nullptr;

private:
	static inline PropertyListHelper base_property_helper;
	PropertyListHelper property_helper;

	inline static bool default_show_hidden_files = false;
	static inline DisplayMode default_display_mode = DISPLAY_THUMBNAILS;
	bool show_hidden_files = false;
	bool use_native_dialog = false;
	bool can_create_folders = true;
	bool customization_flags[CUSTOMIZATION_MAX]; // Initialized to true in the constructor.

	HashMap<ItemMenu, Ref<Shortcut>> action_shortcuts;

	inline static LocalVector<String> global_favorites;
	inline static LocalVector<String> global_recents;

	Access access = ACCESS_RESOURCES;
	FileMode mode = FILE_MODE_SAVE_FILE;
	DisplayMode display_mode = DISPLAY_THUMBNAILS;
	FileSortOption file_sort = FileSortOption::NAME;

	Vector<String> filters;
	Vector<String> processed_filters;

	Vector<Option> options;
	bool options_dirty = false;

	String file_name_filter;
	bool show_filename_filter = false;

	Vector<String> local_history;
	int local_history_pos = 0;

	bool mode_overrides_title = true;
	String root_subfolder;
	String root_prefix;
	String full_dir;

	bool is_invalidating = false;
	bool ensure_visible_after_invalidating = false;

	Control* main_vbox = nullptr;

	Button* dir_prev = nullptr;
	Button* dir_next = nullptr;
	Button* dir_up = nullptr;

	Control* drives_container = nullptr;
	MenuButton* drives = nullptr;
	int selected_drive = 0;
	LineEdit* directory_edit = nullptr;
	Control* shortcuts_container = nullptr;

	Button* refresh_button = nullptr;
	Button* favorite_button = nullptr;
	Control* make_dir_container = nullptr;
	Button* make_dir_button = nullptr;

	Button* show_hidden = nullptr;
	Separator* show_hidden_separator = nullptr;
	Control* layout_container = nullptr;
	Separator* layout_separator = nullptr;
	Button* thumbnail_mode_button = nullptr;
	Button* list_mode_button = nullptr;
	Button* show_filename_filter_button = nullptr;
	MenuButton* file_sort_button = nullptr;

	Control* favorite_vbox = nullptr;
	Button* fav_up_button = nullptr;
	Button* fav_down_button = nullptr;
	ItemList* favorite_list = nullptr;
	Control* recent_vbox = nullptr;
	ItemList* recent_list = nullptr;

	ItemList* file_list = nullptr;
	Label* message = nullptr;
	PopupMenu* item_menu = nullptr;

	Control* filename_filter_box = nullptr;
	LineEdit* filename_filter = nullptr;

	Control* file_box = nullptr;
	LineEdit* filename_edit = nullptr;
	OptionButton* filter = nullptr;

	Control* flow_checkbox_options = nullptr;
	Control* grid_select_options = nullptr;

	Dialog* delete_dialog = nullptr;
	Dialog* make_dir_dialog = nullptr;
	LineEdit* new_dir_name = nullptr;
	Dialog* mkdirerr = nullptr;
	Dialog* exterr = nullptr;
	Dialog* confirm_save = nullptr;

		int tc_thumbnail_size = 64;

		Ref<Texture2D> tc_parent_folder;
		Ref<Texture2D> tc_forward_folder;
		Ref<Texture2D> tc_back_folder;
		Ref<Texture2D> tc_reload;
		Ref<Texture2D> tc_toggle_hidden;
		Ref<Texture2D> tc_toggle_filename_filter;
		Ref<Texture2D> tc_thumbnail_mode;
		Ref<Texture2D> tc_list_mode;
		Ref<Texture2D> tc_folder;
		Ref<Texture2D> tc_file;
		Ref<Texture2D> tc_create_folder;
		Ref<Texture2D> tc_sort;
		Ref<Texture2D> tc_favorite;
		Ref<Texture2D> tc_favorite_up;
		Ref<Texture2D> tc_favorite_down;
		Ref<Texture2D> tc_file_thumbnail;
		Ref<Texture2D> tc_folder_thumbnail;

		Ref<Texture2D> tc_menu_copy_path;
		Ref<Texture2D> tc_menu_delete;
		Ref<Texture2D> tc_menu_refresh;
		Ref<Texture2D> tc_menu_new_folder;
		Ref<Texture2D> tc_menu_show_in_file_manager;
		Ref<Texture2D> tc_menu_open_bundle;

		Color tc_folder_icon_color;
		Color tc_file_icon_color;
		Color tc_file_disabled_color;

		Color tc_icon_normal_color;
		Color tc_icon_hover_color;
		Color tc_icon_focus_color;
		Color tc_icon_pressed_color;


	void update_dir();
	void update_file_name();
	void update_file_list();
	void update_filename_filter();
	void update_filters();

	void _empty_clicked(const Vector2& p_pos, MouseButton p_button);
	void _item_clicked(int p_item, const Vector2& p_pos, MouseButton p_button);
	void _popup_menu(const Vector2& p_pos, int p_for_item);

	void _focus_file_text();

	int _get_selected_file_idx();
	String _get_item_path(int p_idx) const;
	void _file_list_multi_selected(int p_item, bool p_selected);
	void _file_list_selected(int p_item);
	void _file_list_item_activated(int p_item);

	void _select_drive(int p_idx);
	void _dir_submitted(String p_dir);
	void _action_pressed();
	void _save_confirm_pressed();
	void _cancel_pressed();
	void _filter_selected(int);
	void _filename_filter_changed();
	void _filename_filter_selected();
	void _file_list_select_first();
	void _delete_confirm();
	void _make_dir_confirm();
	void _go_up();
	void _go_back();
	void _go_forward();
	void _push_history();

	void _change_dir(const String& p_new_dir);
	void _update_drives(bool p_select = true);

	void _favorite_selected(int p_item);
	void _favorite_pressed();
	void _favorite_move_up();
	void _favorite_move_down();
	void _update_favorite_list();
	void _update_fav_buttons();

	void _recent_selected(int p_item);
	void _save_to_recent();
	void _update_recent_list();
	bool _path_matches_access(const String& p_path) const;

	void _invalidate();
	void _setup_button(Button* p_button, const Ref<Texture2D>& p_icon);

	void _native_popup();
	void _native_dialog_cb(bool p_ok, const Vector<String>& p_files, int p_filter);

	bool _is_open_should_be_disabled();
	void _thumbnail_callback(const Ref<Texture2D>& p_texture, const String& p_path);

	void _update_option_controls();
	void _option_changed_checkbox_toggled(bool p_pressed, const String& p_name);
	void _option_changed_item_selected(int p_idx, const String& p_name);

protected:
	Ref<DirAccess> dir_access;

	bool favorites_changed = false;
	bool recents_changed = false;

	bool _can_use_native_popup() const;
	virtual bool _should_use_native_popup() const;

	virtual void _item_menu_id_pressed(int p_option);

	virtual void _dir_contents_changed() {}

	virtual bool _should_hide_file(const String& p_file) const { return false; }

	virtual Color _get_folder_color(const String& p_path) const
	{
		return tc_folder_icon_color;
	}

	Vector2i _get_list_mode_icon_size() const;

	virtual void _input_from_window(const InputEvent& p_event) override;
	virtual void _post_popup() override;
	virtual void _popup_base(const Rect2i& p_screen_rect = Rect2i()) override;
	void _clear_changed_status();

	void _notification(int p_what);
	VOLTAIRE_NOTIFICATION(FileDialog, Window)

	bool _property_can_revert(const String& p_name) const
	{
		return property_helper.property_can_revert(p_name);
	}

#ifndef DISABLE_DEPRECATED
	void _add_filter_bind_compat_111439(const String& p_filter, const String& p_description = "");

	static void _bind_compatibility_methods();
#endif

public:
	Label* get_label() { return tuple_get<2>(chrome); }
	Button* get_ok_button() { return tuple_get<4>(chrome); }
	Button* get_cancel_button() { return tuple_get<5>(chrome); }

	void set_ok_button_text(String p_ok_button_text)
	{
		dlg_chrome_set_ok_button_text(chrome, this, p_ok_button_text);
	}
	String get_ok_button_text() const { return tuple_get<8>(chrome); }

	void set_cancel_button_text(String p_cancel_button_text)
	{
		dlg_chrome_set_cancel_button_text(chrome, p_cancel_button_text);
	}
	String get_cancel_button_text() const { return dlg_chrome_get_cancel_button_text(chrome); }

	void set_hide_on_ok(bool p_hide) { tuple_get<10>(chrome) = p_hide; }
	bool get_hide_on_ok() const { return tuple_get<10>(chrome); }

	void set_close_on_escape(bool p_enable) { tuple_get<11>(chrome) = p_enable; }
	bool get_close_on_escape() const { return tuple_get<11>(chrome); }

	void set_text(String p_text) { dlg_chrome_set_text(chrome, this, p_text); }
	String get_text() const { return dlg_chrome_get_text(chrome); }

	void set_autowrap(bool p_autowrap) { dlg_chrome_set_autowrap(chrome, p_autowrap); }
	bool has_autowrap() const { return dlg_chrome_has_autowrap(chrome); }

	virtual void set_visible(bool p_visible) override;

	void popup_file_dialog();
	void clear_filters();
	void add_filter(
		const String& p_filter, const String& p_description = "", const String& p_mime = "");
	void set_filters(const Vector<String>& p_filters);
	Vector<String> get_filters() const;
	void set_filename_filter(const String& p_filename_filter);
	String get_filename_filter() const;

	Vector<String> get_selected_files() const;

	String get_current_dir() const;
	String get_current_file() const;
	String get_current_path() const;
	void set_current_dir(const String& p_dir);
	void set_current_file(const String& p_file);
	void set_current_path(const String& p_path);

	String get_option_name(int p_option) const;
	Vector<String> get_option_values(int p_option) const;
	int get_option_default(int p_option) const;
	void set_option_name(int p_option, const String& p_name);
	void set_option_values(int p_option, const Vector<String>& p_values);
	void set_option_default(int p_option, int p_index);

	void add_option(const String& p_name, const Vector<String>& p_values, int p_index);

	void set_option_count(int p_count);
	int get_option_count() const;

	void set_root_subfolder(const String& p_root);
	String get_root_subfolder() const;

	void set_mode_overrides_title(bool p_override);
	bool is_mode_overriding_title() const;

	void set_use_native_dialog(bool p_native);
	bool get_use_native_dialog() const;

	void set_file_mode(FileMode p_mode);
	FileMode get_file_mode() const;

	DisplayMode get_display_mode() const;

	static void set_favorite_list(const PackedStringArray& p_favorites);
	static PackedStringArray get_favorite_list();

	static void set_recent_list(const PackedStringArray& p_recents);
	static PackedStringArray get_recent_list();

	bool is_customization_flag_enabled(Customization p_flag) const;

	Control* get_vbox() { return main_vbox; }

	LineEdit* get_line_edit() { return filename_edit; }

	ItemList* get_file_item_list() { return file_list; }

	void set_access(Access p_access);
	Access get_access() const;

	bool is_showing_hidden_files() const;
	void set_show_filename_filter(bool p_show);
	bool get_show_filename_filter() const;

	static void set_default_show_hidden_files(bool p_show);
	static void set_default_display_mode(DisplayMode p_mode);

	void invalidate();

	void deselect_all();

	FileDialog();
	~FileDialog();
};

#include "core/io/ip.hh"

class Label;

class GraphNode : public Control
{
	friend class GraphEdit;

public:
	enum Mode
	{
		MODE_ELEMENT,
		MODE_NODE,
		MODE_FRAME,
	};

private:
	using Slot = FlatTuple<bool, int, Color, Ref<Texture2D>, bool, int, Color, Ref<Texture2D>, bool>;
	static inline Slot make_slot()
	{
		return Slot(false, 0, Color(1, 1, 1, 1), Ref<Texture2D>(), false, 0, Color(1, 1, 1, 1), Ref<Texture2D>(), true);
	}




	enum CustomAccessibilityAction
	{
		ACTION_CONNECT_INPUT,
		ACTION_CONNECT_OUTPUT,
		ACTION_FOLLOW_INPUT,
		ACTION_FOLLOW_OUTPUT,
	};

	Mode mode = MODE_NODE;

	// Shared graph element state.
	bool selected = false;
	bool resizable = false;
	bool resizing = false;
	bool draggable = true;
	bool selectable = true;

	Vector2 drag_from;
	Vector2 resizing_from;
	Vector2 resizing_from_size;
	Vector2 position_offset;

	bool scaling_menus = false;

	// Shared titlebar state (used in MODE_NODE and MODE_FRAME).
	Control* titlebar_hbox = nullptr;
	Label* title_label = nullptr;
	String title;

	// Slot/port state (active in MODE_NODE).
	HashMap<int, Slot> slot_table;
	Vector<int> slot_y_cache;

	Control::FocusMode slots_focus_mode = Control::FOCUS_ACCESSIBILITY;
	int slot_count = 0;
	int selected_slot = -1;
	bool port_pos_dirty = true;
	bool ignore_invalid_connection_type = false;

	// Frame autoshrink/tint state (active in MODE_FRAME).
	bool autoshrink_enabled = true;
	int autoshrink_margin = 40;
	int drag_margin = 16;
	bool tint_color_enabled = false;
	Color tint_color = Color(0.3, 0.3, 0.3, 0.75);

		Ref<StyleBox> tc_panel;
		Ref<StyleBox> tc_panel_selected;
		Ref<StyleBox> tc_panel_focus;
		Ref<StyleBox> tc_titlebar;
		Ref<StyleBox> tc_titlebar_selected;
		Ref<StyleBox> tc_slot;
		Ref<StyleBox> tc_slot_selected;

		int tc_separation = 0;
		int tc_port_h_offset = 0;

		Ref<Texture2D> tc_port;
		Ref<Texture2D> tc_resizer;
		Color tc_resizer_color;

#ifdef TOOLS_ENABLED
	void _edit_set_position(const Point2& p_position) override;
#endif

	void _port_pos_update();
	Size2 _get_minimum_size(bool p_use_desired_sizes) const;

protected:
	void _notification(int p_what);
	VOLTAIRE_NOTIFICATION(GraphNode, Control)
	void draw_port(int p_slot_index, Point2i p_pos, bool p_left, const Color& p_color);
	void _resort();

	virtual String _get_accessibility_name() const override;

public:
	Mode get_mode() const { return mode; }
	void set_mode(Mode p_mode);
	bool is_frame() const { return mode == MODE_FRAME; }
	bool is_node() const { return mode == MODE_NODE; }
	bool is_element_only() const { return mode == MODE_ELEMENT; }

	// GraphElement API.
	void set_position_offset(const Vector2& p_offset);
	Vector2 get_position_offset() const { return position_offset; }

	void set_selected(bool p_selected);
	bool is_selected() const { return selected; }

	void set_drag(bool p_drag);
	Vector2 get_drag_from() const { return drag_from; }

	void set_resizable(bool p_enable);
	bool is_resizable() const { return resizable; }

	void set_draggable(bool p_draggable) { draggable = p_draggable; }
	bool is_draggable() const { return draggable; }

	void set_selectable(bool p_selectable);
	bool is_selectable() const { return selectable; }

	void set_scaling_menus(bool p_scaling_menus) { scaling_menus = p_scaling_menus; }
	bool is_scaling_menus() const { return scaling_menus; }

	bool is_resizing() const { return resizing; }

	// Shared titlebar API.
	void set_title(const String& p_title);
	String get_title() const { return title; }

	Control* get_titlebar_hbox() { return titlebar_hbox; }
	Size2 get_titlebar_size() const;

	// MODE_FRAME API.
	void set_autoshrink_enabled(bool p_enable);
	bool is_autoshrink_enabled() const { return autoshrink_enabled; }

	void set_autoshrink_margin(const int& p_margin);
	int get_autoshrink_margin() const { return autoshrink_margin; }

	void set_drag_margin(int p_margin) { drag_margin = p_margin; }
	int get_drag_margin() const { return drag_margin; }

	void set_tint_color_enabled(bool p_enable);
	bool is_tint_color_enabled() const { return tint_color_enabled; }

	void set_tint_color(const Color& p_tint_color);
	Color get_tint_color() const { return tint_color; }

	// MODE_NODE slot/port API.
	virtual String get_accessibility_container_name(const Node* p_node) const override;

	void set_slot(int p_slot_index, bool p_enable_left, int p_type_left, const Color& p_color_left,
		bool p_enable_right, int p_type_right, const Color& p_color_right,
		const Ref<Texture2D>& p_custom_left = Ref<Texture2D>(),
		const Ref<Texture2D>& p_custom_right = Ref<Texture2D>(), bool p_draw_stylebox = true);
	void clear_slot(int p_slot_index);
	void clear_all_slots();

	bool is_slot_enabled_left(int p_slot_index) const;
	void set_slot_enabled_left(int p_slot_index, bool p_enable);

	void set_slot_type_left(int p_slot_index, int p_type);
	int get_slot_type_left(int p_slot_index) const;

	void set_slot_color_left(int p_slot_index, const Color& p_color);
	Color get_slot_color_left(int p_slot_index) const;

	void set_slot_custom_icon_left(int p_slot_index, const Ref<Texture2D>& p_custom_icon);
	Ref<Texture2D> get_slot_custom_icon_left(int p_slot_index) const;

	bool is_slot_enabled_right(int p_slot_index) const;
	void set_slot_enabled_right(int p_slot_index, bool p_enable);

	void set_slot_type_right(int p_slot_index, int p_type);
	int get_slot_type_right(int p_slot_index) const;

	void set_slot_color_right(int p_slot_index, const Color& p_color);
	Color get_slot_color_right(int p_slot_index) const;

	void set_slot_custom_icon_right(int p_slot_index, const Ref<Texture2D>& p_custom_icon);
	Ref<Texture2D> get_slot_custom_icon_right(int p_slot_index) const;

	bool is_slot_draw_stylebox(int p_slot_index) const;
	void set_slot_draw_stylebox(int p_slot_index, bool p_enable);

	void set_ignore_invalid_connection_type(bool p_ignore);
	bool is_ignoring_valid_connection_type() const;

	int get_input_port_count();
	Vector2 get_input_port_position(int p_port_idx);
	int get_input_port_type(int p_port_idx);
	Color get_input_port_color(int p_port_idx);
	int get_input_port_slot(int p_port_idx);

	int get_output_port_count();
	Vector2 get_output_port_position(int p_port_idx);
	int get_output_port_type(int p_port_idx);
	Color get_output_port_color(int p_port_idx);
	int get_output_port_slot(int p_port_idx);

	void set_slots_focus_mode(Control::FocusMode p_focus_mode);
	Control::FocusMode get_slots_focus_mode() const;

	virtual bool has_point(const Point2& p_point) const override;
	virtual Size2 get_minimum_size() const override;
	virtual Size2 get_desired_size() const override;

	virtual CursorShape get_cursor_shape(const Point2& p_pos = Point2i()) const override;

	virtual Vector<int> get_allowed_size_flags_horizontal() const override;
	virtual Vector<int> get_allowed_size_flags_vertical() const override;

	GraphNode(Mode p_mode = MODE_NODE);
};

inline GraphNode* node_as_graph_node(Node* p_node) { return (p_node && (p_node->node_type_flags & Node::NODE_FLAG_GRAPH_NODE)) ? static_cast<GraphNode*>(p_node) : nullptr; }
inline const GraphNode* node_as_graph_node(const Node* p_node) { return (p_node && (p_node->node_type_flags & Node::NODE_FLAG_GRAPH_NODE)) ? static_cast<const GraphNode*>(p_node) : nullptr; }

class Button;
class GraphEdit;
class Label;
class Line2D;
class Panel;
class ScrollBar;
class Shortcut;
class SpinBox;

class GraphEditMinimap : public Control
{
	friend class GraphEdit;

	GraphEdit* ge = nullptr;

	Vector2 minimap_padding;
	Vector2 minimap_offset;
	Vector2 graph_proportions = Vector2(1, 1);
	Vector2 graph_padding = Vector2(0, 0);
	Vector2 camera_position = Vector2(100, 50);
	Vector2 camera_size = Vector2(200, 200);

	bool is_pressing = false;
	bool is_resizing = false;

		Ref<StyleBox> tc_panel;
		Ref<StyleBox> tc_node_style;
		Ref<StyleBox> tc_camera_style;

		Ref<Texture2D> tc_resizer;
		Color tc_resizer_color;

	Vector2 _get_render_size();
	Vector2 _get_graph_offset();
	Vector2 _get_graph_size();

	Vector2 _convert_from_graph_position(const Vector2& p_position);
	Vector2 _convert_to_graph_position(const Vector2& p_position);

	void _adjust_graph_scroll(const Vector2& p_offset);

protected:

public:
	virtual CursorShape get_cursor_shape(const Point2& p_pos = Point2i()) const override;

	void update_minimap();
	Rect2 get_camera_rect();

	GraphEditMinimap(GraphEdit* p_edit);
};

class GraphEdit : public Control
{
public:
	struct Connection : RefCounted
	{
		String from_node;
		String to_node;
		int from_port = 0;
		int to_port = 0;
		float activity = 0.0;
		bool keep_alive = true;

	private:
		bool cache_dirty = true;
		Vector2 cache_from_pos;
		Vector2 cache_to_pos;
		Color cache_from_color;
		Color cache_to_color;
		Rect2 cache_aabb;
		Line2D* cache_line = nullptr;

		friend class GraphEdit;
	};

	enum PanningScheme
	{
		SCROLL_ZOOMS,
		SCROLL_PANS,
	};

	enum GridPattern
	{
		GRID_PATTERN_LINES,
		GRID_PATTERN_DOTS
	};

private:
	static uint64_t _conn_type_key(uint32_t a, uint32_t b) { return (uint64_t(b) << 32) | uint64_t(a); }

	Label* zoom_label = nullptr;
	Button* zoom_minus_button = nullptr;
	Button* zoom_reset_button = nullptr;
	Button* zoom_plus_button = nullptr;

	Button* toggle_snapping_button = nullptr;
	SpinBox* snapping_distance_spinbox = nullptr;
	Button* toggle_grid_button = nullptr;
	Button* minimap_button = nullptr;
	Button* arrange_button = nullptr;

	ScrollBar* h_scrollbar = nullptr;
	ScrollBar* v_scrollbar = nullptr;

	bool warped_panning = true;

	bool show_menu = true;
	bool show_zoom_label = false;
	bool show_grid_buttons = true;
	bool show_zoom_buttons = true;
	bool show_minimap_button = true;
	bool show_arrange_button = true;

	bool snapping_enabled = true;
	int snapping_distance = 20;
	bool show_grid = true;
	GridPattern grid_pattern = GRID_PATTERN_LINES;

	bool keyboard_connecting = false;
	bool connecting = false;
	String connecting_from_node;
	bool connecting_from_output = false;
	int connecting_type = 0;
	Color connecting_color;
	Vector2 connecting_to_point; // In local screen space.
	bool connecting_target_valid = false;
	String connecting_target_node;
	int connecting_from_port_index = 0;
	int connecting_target_port_index = 0;

	bool just_disconnected = false;
	bool connecting_valid = false;

	Vector2 click_pos;

	PanningScheme panning_scheme = SCROLL_ZOOMS;
	bool dragging = false;
	bool just_selected = false;
	bool moving_selection = false;
	Vector2 drag_accum;

	float zoom = 1.0;
	float zoom_step = 1.2;
	// Proper values set in constructor.
	float zoom_min = 0.0;
	float zoom_max = 0.0;

	Vector2 min_scroll_offset;
	Vector2 max_scroll_offset;
	Vector2 scroll_offset;

	bool box_selecting = false;
	bool box_selection_mode_additive = false;
	Point2 box_selecting_from;
	Point2 box_selecting_to;
	Rect2 box_selecting_rect;
	List<GraphNode*> prev_selected;

	bool setting_scroll_offset = false;
	bool right_disconnects = false;
	bool updating = false;
	bool awaiting_scroll_offset_update = false;

	Vector<Ref<Connection>> connections;
	HashMap<String, List<Ref<Connection>>> connection_map;
	Ref<Connection> hovered_connection;

	float lines_thickness = 4.0f;
	float lines_curvature = 0.5f;
	bool lines_antialiased = true;

	Panel* menu_panel = nullptr;
	Control* menu_hbox = nullptr;
	Control* connections_layer = nullptr;

	Line2D* dragged_connection_line = nullptr;
	Control* top_layer = nullptr; // Used for drawing the box selection rect. Contains the minimap,
								  // menu panel and the scrollbars.

	GraphEditMinimap* minimap = nullptr;

	static Ref<Shader> default_connections_shader;
	Ref<Shader> connections_shader;

	HashSet<uint64_t> valid_connection_types;
	HashSet<int> valid_left_disconnect_types;
	HashSet<int> valid_right_disconnect_types;

		float tc_base_scale = 1.0;

		Ref<StyleBox> tc_panel;
		Ref<StyleBox> tc_panel_focus;
		Color tc_grid_major;
		Color tc_grid_minor;

		Color tc_activity_color;
		Color tc_connection_hover_tint_color;
		int tc_connection_hover_thickness;
		Color tc_connection_valid_target_tint_color;
		Color tc_connection_rim_color;

		Color tc_selection_fill;
		Color tc_selection_stroke;

		Ref<StyleBox> tc_menu_panel;

		Ref<Texture2D> tc_zoom_in;
		Ref<Texture2D> tc_zoom_out;
		Ref<Texture2D> tc_zoom_reset;

		Ref<Texture2D> tc_snapping_toggle;
		Ref<Texture2D> tc_grid_toggle;
		Ref<Texture2D> tc_minimap_toggle;
		Ref<Texture2D> tc_layout;

		float tc_port_hotzone_inner_extent = 0.0;
		float tc_port_hotzone_outer_extent = 0.0;

	// This separates the children in two layers to ensure the order
	// of both background nodes (e.g frame nodes) and foreground nodes (connectable nodes).
	int background_nodes_separator_idx = 0;

	HashMap<String, HashSet<String>> frame_attached_nodes;
	HashMap<String, String> linked_parent_map;

	void _pan_callback(Vector2 p_scroll_vec, const InputEvent& p_event);
	void _zoom_callback(float p_zoom_factor, Vector2 p_origin, const InputEvent& p_event);

	void _zoom_minus();
	void _zoom_reset();
	void _zoom_plus();
	void _update_zoom_label();

	void _graph_element_selected(Node* p_node);
	void _graph_element_deselected(Node* p_node);
	void _graph_element_visibility_changed(GraphNode* p_graph_element);
	void _graph_element_resize_request(const Vector2& p_new_minsize, Node* p_node);
	void _graph_frame_autoshrink_changed(const Vector2& p_new_minsize, GraphNode* p_frame);
	void _graph_element_moved(Node* p_node);
	void _graph_node_slot_updated(int p_index, Node* p_node);
	void _graph_node_rect_changed(GraphNode* p_node);

	void _ensure_node_order_from_root(const String& p_node);
	void _ensure_node_order_from(Node* p_node);

	void _update_scrollbars();
	void _update_scroll_offset();
	void _scrollbar_moved(double);
	void _top_connection_layer_input(const InputEvent& p_ev);

	float _get_shader_line_width();
	void _draw_minimap_connection_line(const Vector2& p_from_graph_position,
		const Vector2& p_to_graph_position, const Color& p_from_color, const Color& p_to_color);
	void _invalidate_connection_line_cache();
	void _update_top_connection_layer();
	void _update_connections();

	void _top_layer_draw();
	void _minimap_draw();
	void _draw_grid();

	bool is_in_port_hotzone(
		const Vector2& p_pos, const Vector2& p_mouse_pos, const Vector2i& p_port_size, bool p_left);

	Rect2 _compute_shrinked_frame_rect(const GraphNode* p_frame);
	void _set_drag_frame_attached_nodes(GraphNode* p_frame, bool p_drag);
	void _set_position_of_frame_attached_nodes(GraphNode* p_frame, const Vector2& p_pos);

	bool _filter_input(const Point2& p_point);
	void _snapping_toggled();
	void _snapping_distance_changed(double);
	void _show_grid_toggled();

	friend class GraphEditMinimap;
	void _minimap_toggled();

	bool _check_clickable_control(
		Control* p_control, const Vector2& r_mouse_pos, const Vector2& p_offset);

#ifndef DISABLE_DEPRECATED
	bool _is_arrange_nodes_button_hidden_bind_compat_81582() const;
	PackedVector2Array _get_connection_line_bind_compat_86158(
		const Vector2& p_from, const Vector2& p_to);
	Error _connect_node_bind_compat_97449(
		const String& p_from, int p_from_port, const String& p_to, int p_to_port);
#endif

protected:
	virtual void _update_theme_item_cache() override;

	virtual void add_child_notify(Node* p_child) override;
	virtual void remove_child_notify(Node* p_child) override;

#ifndef DISABLE_DEPRECATED
	static void _bind_compatibility_methods();
#endif

	virtual bool is_in_input_hotzone(GraphNode* p_graph_node, int p_port_idx,
		const Vector2& p_mouse_pos, const Vector2i& p_port_size);
	virtual bool is_in_output_hotzone(GraphNode* p_graph_node, int p_port_idx,
		const Vector2& p_mouse_pos, const Vector2i& p_port_size);

public:
	static void init_shaders();
	static void finish_shaders();

	virtual CursorShape get_cursor_shape(const Point2& p_pos = Point2i()) const override;

	void key_input(const InputEvent& p_ev);

	// This method has to be public (for undo redo).
	// TODO: Find a better way to do this.
	void _update_graph_frame(GraphNode* p_frame);

	// Connection related methods.
	Error connect_node(const String& p_from, int p_from_port, const String& p_to,
		int p_to_port, bool keep_alive = false);
	bool is_node_connected(
		const String& p_from, int p_from_port, const String& p_to, int p_to_port);
	int get_connection_count(const String& p_node, int p_port);
	GraphNode* get_input_connection_target(const String& p_node, int p_port);
	GraphNode* get_output_connection_target(const String& p_node, int p_port);
	String get_connections_description(const String& p_node, int p_port);
	void disconnect_node(
		const String& p_from, int p_from_port, const String& p_to, int p_to_port);

	void force_connection_drag_end();
	const Vector<Ref<Connection>>& get_connections() const;
	void clear_connections();
	virtual PackedVector2Array get_connection_line(
		const Vector2& p_from, const Vector2& p_to) const;
	Ref<Connection> get_closest_connection_at_point(
		const Vector2& p_point, float p_max_distance = 4.0) const;
	List<Ref<Connection>> get_connections_intersecting_with_rect(const Rect2& p_rect) const;

	bool is_keyboard_connecting() const { return keyboard_connecting; }

	void start_keyboard_connecting(GraphNode* p_node, int p_in_port, int p_out_port);
	void end_keyboard_connecting(GraphNode* p_node, int p_in_port, int p_out_port);

	virtual bool is_node_hover_valid(
		const String& p_from, int p_from_port, const String& p_to, int p_to_port);

	void set_connection_activity(const String& p_from, int p_from_port, const String& p_to,
		int p_to_port, float p_activity);
	void reset_all_connection_activity();

	void add_valid_connection_type(int p_type, int p_with_type);
	void remove_valid_connection_type(int p_type, int p_with_type);
	bool is_valid_connection_type(int p_type, int p_with_type) const;

	// Frame related methods (GraphNode in MODE_FRAME).
	void attach_graph_element_to_frame(
		const String& p_graph_element, const String& p_parent_frame);
	void detach_graph_element_from_frame(const String& p_graph_element);
	GraphNode* get_element_frame(const String& p_attached_graph_element);
	Vector<String> get_attached_nodes_of_frame(const String& p_graph_frame) const;

	void set_panning_scheme(PanningScheme p_scheme);
	PanningScheme get_panning_scheme() const;

	void set_zoom(float p_zoom);
	void set_zoom_custom(float p_zoom, const Vector2& p_center);
	float get_zoom() const;

	void set_zoom_min(float p_zoom_min);
	float get_zoom_min() const;

	void set_zoom_max(float p_zoom_max);
	float get_zoom_max() const;

	void set_zoom_step(float p_zoom_step);
	float get_zoom_step() const;

	void set_minimap_size(Vector2 p_size);
	Vector2 get_minimap_size() const;
	void set_minimap_opacity(float p_opacity);
	float get_minimap_opacity() const;

	void set_minimap_enabled(bool p_enable);
	bool is_minimap_enabled() const;

	bool is_showing_menu() const;
	bool is_showing_zoom_label() const;
	bool is_showing_grid_buttons() const;
	bool is_showing_zoom_buttons() const;
	bool is_showing_minimap_button() const;
	bool is_showing_arrange_button() const;

	Control* get_top_layer() const { return top_layer; }

	GraphEditMinimap* get_minimap() const { return minimap; }

	void override_connections_shader(const Ref<Shader>& p_shader);

	void set_right_disconnects(bool p_enable);
	bool is_right_disconnects_enabled() const;

	void add_valid_right_disconnect_type(int p_type);
	void remove_valid_right_disconnect_type(int p_type);

	void add_valid_left_disconnect_type(int p_type);
	void remove_valid_left_disconnect_type(int p_type);

	void set_scroll_offset(const Vector2& p_ofs);
	Vector2 get_scroll_offset() const;

	void set_selected(Node* p_child);

	void set_snapping_enabled(bool p_enable);
	bool is_snapping_enabled() const;

	void set_snapping_distance(int p_snapping_distance);
	int get_snapping_distance() const;

	void set_show_grid(bool p_enable);
	bool is_showing_grid() const;

	void set_grid_pattern(GridPattern p_pattern);
	GridPattern get_grid_pattern() const;

	void set_connection_lines_curvature(float p_curvature);
	float get_connection_lines_curvature() const;

	void set_connection_lines_thickness(float p_thickness);
	float get_connection_lines_thickness() const;

	void set_connection_lines_antialiased(bool p_antialiased);
	bool is_connection_lines_antialiased() const;

	Control* get_menu_hbox();
	void set_warped_panning(bool p_warped);
	void update_warped_panning();

	void arrange_nodes();

	GraphEdit();
};


class FileDialog;
class Label;
class LineEdit;
class MenuButton;
class OptionButton;
class PopupMenu;
class Slider;
class SpinBox;
class TextureRect;

class ColorPicker : public Control
{

public:
	enum ColorModeType
	{
		MODE_RGB,
		MODE_HSV,
#ifndef DISABLE_DEPRECATED
		MODE_RAW = 2,
#endif
		MODE_LINEAR = 2,
		MODE_OKHSL,

		MODE_MAX
	};

	enum PickerShapeType
	{
		SHAPE_HSV_RECTANGLE,
		SHAPE_HSV_WHEEL,
		SHAPE_VHS_CIRCLE,
		SHAPE_OKHSL_CIRCLE,
		SHAPE_NONE,
		SHAPE_OK_HS_RECTANGLE,
		SHAPE_OK_HL_RECTANGLE,

		SHAPE_MAX
	};

private:
	inline int get_current_shape_index() { return shape_to_index(current_shape); }

	static inline int shape_to_index(PickerShapeType p_shape)
	{
		if (p_shape == SHAPE_NONE) {
			return -1;
		}
		if (p_shape > SHAPE_NONE) {
			return p_shape - 1;
		}
		return p_shape;
	}

	static inline PickerShapeType index_to_shape(int p_index)
	{
		if (p_index == -1) {
			return SHAPE_NONE;
		}
		if (p_index >= SHAPE_NONE) {
			return (PickerShapeType)(p_index + 1);
		}
		return (PickerShapeType)p_index;
	}

public:
	static const int MODE_SLIDER_COUNT = 3;

	enum SLIDER_EXTRA
	{
		SLIDER_INTENSITY = MODE_SLIDER_COUNT,
		SLIDER_ALPHA,

		SLIDER_MAX
	};


private:
	static inline List<Color> preset_cache;
	static inline List<Color> recent_preset_cache;

	int current_slider_count = MODE_SLIDER_COUNT;

	const float DEFAULT_GAMEPAD_EVENT_DELAY_MS = 1.0 / 2;
	const float GAMEPAD_EVENT_REPEAT_RATE_MS = 1.0 / 30;
	float gamepad_event_delay_ms = DEFAULT_GAMEPAD_EVENT_DELAY_MS;

	static constexpr int MODE_BUTTON_COUNT = 3;

	bool slider_theme_modified = true;


	Popup* picker_window = nullptr;
	TextureRect* picker_texture_zoom = nullptr;
	Panel* picker_preview = nullptr;
	Panel* picker_preview_color = nullptr;
	Ref<StyleBox> picker_preview_style_box;
	Ref<StyleBox> picker_preview_style_box_color;

	TextureRect* picker_texture_rect = nullptr;
	Color picker_color;
	FileDialog* file_dialog = nullptr;
	MenuButton* menu_btn = nullptr;
	PopupMenu* options_menu = nullptr;

	Control* internal_margin = nullptr;
	Control* shape_container = nullptr;
	TextureRect* sample = nullptr;
	Control* swatches_vbc = nullptr;
	Control* preset_container = nullptr;
	Control* recent_preset_hbc = nullptr;
	Button* btn_add_preset = nullptr;
	Button* btn_pick = nullptr;
	Label* palette_name = nullptr;
	String palette_path;
	bool presets_just_loaded = false;
	Button* btn_preset = nullptr;
	Button* btn_recent_preset = nullptr;
	PopupMenu* shape_popup = nullptr;
	PopupMenu* mode_popup = nullptr;
	MenuButton* btn_shape = nullptr;
	Control* mode_hbc = nullptr;
	Control* sample_hbc = nullptr;
	Control* slider_gc = nullptr;
	Control* hex_hbc = nullptr;
	Label* hex_label = nullptr;
	MenuButton* btn_mode = nullptr;
	Button* mode_btns[MODE_BUTTON_COUNT];
	Ref<ButtonGroup> mode_group;
	Button* selected_recent_preset = nullptr;
	Ref<ButtonGroup> preset_group;
	Ref<ButtonGroup> recent_preset_group;

	Control* perm_hb = nullptr;
	void _req_permission();

	OptionButton* mode_option_button = nullptr;

	Slider* sliders[SLIDER_MAX];
	SpinBox* values[SLIDER_MAX];
	Label* labels[SLIDER_MAX];

	Button* text_type = nullptr;
	LineEdit* c_text = nullptr;
	Button* text_copy = nullptr;

	Slider* alpha_slider = nullptr;
	SpinBox* alpha_value = nullptr;
	Label* alpha_label = nullptr;

	bool edit_alpha = true;

	Slider* intensity_slider = nullptr;
	SpinBox* intensity_value = nullptr;
	Label* intensity_label = nullptr;

	bool edit_intensity = true;

	Size2i ms;
	bool text_is_constructor = false;
	PickerShapeType current_shape = SHAPE_HSV_RECTANGLE;
	ColorModeType current_mode = MODE_RGB;
	bool colorize_sliders = true;

	const int PRESET_COLUMN_COUNT = 9;
	int prev_preset_size = 0;
	int prev_rencet_preset_size = 0;
	List<Color> presets;
	List<Color> recent_presets;

	Color color;
	Color color_normalized;
	Color old_color;
	Color pre_picking_color;
	bool is_picking_color = false;

	bool display_old_color = false;
	bool deferred_mode_enabled = false;
	bool updating = true;
	bool changing_color = false;
	bool spinning = false;
	bool can_add_swatches = true;
	bool presets_visible = true;
	bool color_modes_visible = true;
	bool sampler_visible = true;
	bool sliders_visible = true;
	bool hex_visible = true;
	bool line_edit_mouse_release = false;
	bool text_changed = false;
	bool currently_dragging = false;

	float h = 0.0;
	float s = 0.0;
	float v = 0.0;

	float ok_hsl_h = 0.0;
	float ok_hsl_s = 0.0;
	float ok_hsl_l = 0.0;

	bool hsv_cached = false;
	bool okhsl_cached = false;

	float intensity = 0.0;

		float tc_base_scale = 1.0;

		int tc_content_margin = 0;
		int tc_label_width = 0;

		int tc_sv_height = 0;
		int tc_sv_width = 0;
		int tc_h_width = 0;

		bool tc_center_slider_grabbers = true;

		Ref<StyleBox> tc_picker_focus_rectangle;
		Ref<StyleBox> tc_picker_focus_circle;
		Color tc_focused_not_editing_cursor_color;
		Ref<Texture2D> tc_menu_option;
		Ref<Texture2D> tc_screen_picker;
		Ref<Texture2D> tc_expanded_arrow;
		Ref<Texture2D> tc_folded_arrow;
		Ref<Texture2D> tc_add_preset;

		Ref<Texture2D> tc_shape_rect;
		Ref<Texture2D> tc_shape_rect_wheel;
		Ref<Texture2D> tc_shape_circle;

		Ref<Texture2D> tc_bar_arrow;
		Ref<Texture2D> tc_sample_bg;
		Ref<Texture2D> tc_sample_revert;
		Ref<StyleBox> tc_sample_focus;
		Ref<Texture2D> tc_overbright_indicator;
		Ref<Texture2D> tc_picker_cursor;
		Ref<Texture2D> tc_picker_cursor_bg;
		Ref<Texture2D> tc_color_hue;

		Ref<Texture2D> tc_color_script;
		Ref<Texture2D> tc_color_copy;

		Ref<StyleBox> tc_mode_button_normal;
		Ref<StyleBox> tc_mode_button_pressed;
		Ref<StyleBox> tc_mode_button_hover;
		Ref<StyleBox> tc_mode_button_hover_pressed;


	void _copy_normalized_to_hsv_okhsl();
	void _copy_hsv_okhsl_to_normalized();

	Color _color_apply_intensity(const Color& col) const;
	void _normalized_apply_intensity_to_color();
	void _copy_color_to_normalized_and_intensity();

	void _reset_sliders_theme();
	void _slider_drag_started();
	void _text_copy_pressed();
	void _sample_draw();
	void _slider_draw(int p_which);
	void _alpha_slider_draw();

	void _line_edit_input(const InputEvent& p_event);
	void _text_changed(const String& p_new_text);
	void _block_input_on_popup_show();
	void _enable_input_on_popup_hide();

	inline int _get_preset_size();
	void _load_palette();

protected:
	virtual void _update_theme_item_cache() override;

public:
	Control* get_slider_container();
	Slider* get_slider(int idx);
	Vector<float> get_active_slider_values();


	bool is_editing_alpha() const;

	bool is_editing_intensity() const;

	Color get_pick_color() const;
	void set_old_color(const Color& p_color);

	Color get_old_color() const;

	void set_display_old_color(bool p_enabled);
	bool is_displaying_old_color() const;

	PickerShapeType get_picker_shape() const;

	PackedColorArray get_presets() const;
	PackedColorArray get_recent_presets() const;

	ColorModeType get_color_mode() const;

	void set_colorize_sliders(bool p_colorize_sliders);
	bool is_colorizing_sliders() const;

	void set_deferred_mode(bool p_enabled);
	bool is_deferred_mode() const;

	bool are_swatches_enabled() const;

	bool are_presets_visible() const;

	bool are_modes_visible() const;

	bool is_sampler_visible() const;

	bool are_sliders_visible() const;

	bool is_hex_visible() const;

	void set_focus_on_picker_shape();

	ColorPicker();
	~ColorPicker();
};

class ColorPickerButton : public Control
{
	Button* button = nullptr;
	Popup* popup = nullptr;
	ColorPicker* picker = nullptr;
	Color color;
	bool edit_alpha = true;
	bool edit_intensity = true;
	bool popup_was_open = false;

		Ref<StyleBox> tc_normal_style;
		Ref<Texture2D> tc_background_icon;
		Ref<Texture2D> tc_overbright_indicator;


	void _update_picker();

protected:
	void _notification(int);
	VOLTAIRE_NOTIFICATION(ColorPickerButton, Control)

public:
	Button* get_button() const { return button; }
	Popup* get_popup();
	ColorPicker* get_picker();

	Color get_pick_color() const;

	bool is_editing_alpha() const;

	bool is_editing_intensity() const;

	virtual Size2 get_minimum_size() const override
	{
		return button ? button->get_minimum_size() : Size2();
	}

	ColorPickerButton(const String& p_text = String());
};

class ColorRect : public Control
{
	Color color = Color(1, 1, 1);

protected:
	void _notification(int p_what);
	VOLTAIRE_NOTIFICATION(ColorRect, Control)

public:
	static void _color_rect_draw_static(CanvasItem* p_item)
	{
		ColorRect* rect = static_cast<ColorRect*>(p_item);
		rect->_notification(CanvasItem::NOTIFICATION_DRAW);
	}

	ColorRect() { draw_callback = &_color_rect_draw_static; }

	void notification(int p_what);
	void set_color(const Color& p_color);
	Color get_color() const;
	void queue_redraw();
};

#include "core/io/ip.hh"

#include "core/io/ip.hh"

#ifdef TOOLS_ENABLED
#ifndef VOLTAIRE_GAME_MODULE
#include "core/os/os.hh"
#include "core/io/net_socket.hh"
#include "core/io/ip.hh"
#include "core/os/os.hh"

namespace EditorSettings
{
	inline BinaryMutex _thread_safe_mutex;

	enum NetworkMode
	{
		NETWORK_OFFLINE,
		NETWORK_ONLINE,
	};

	// Keep values synced with DisplayServerEnums constants.
	enum InitialScreen
	{
		INITIAL_SCREEN_AUTO = -5, // Remembers last screen position.
		INITIAL_SCREEN_WITH_MOUSE_FOCUS = -4,
		INITIAL_SCREEN_WITH_KEYBOARD_FOCUS = -3,
		INITIAL_SCREEN_PRIMARY = -2,
	};
	inline bool _data_initialized = false;
	inline HashSet<String> changed_settings;
	inline String auto_language;

	inline Ref<ConfigFile> project_metadata;
	inline bool project_metadata_dirty = false;
	inline int last_order = 0;

	inline Ref<Resource> clipboard;
	inline HashMap<String, Ref<Shortcut>> shortcuts;
	inline HashMap<String, List<InputEvent>> builtin_action_overrides;

	inline Vector<String> favorites;
	inline HashMap<String, PackedStringArray> favorite_properties;
	inline Vector<String> recent_dirs;

	inline bool save_changed_setting = true;
	inline bool optimize_save = true;
	inline bool initialized = false;
#ifndef DISABLE_DEPRECATED
	inline HashMap<String, String> compat_map;
#endif

	bool _property_can_revert(const String& p_name);

	void _set_initialized();
	void _load_defaults(Ref<ConfigFile> p_extra_config = Ref<ConfigFile>());
	void _load_default_visual_shader_editor_theme();
	String _guess_exec_args_for_extenal_editor(const String& p_value);
	String _get_project_metadata_path();
#ifndef DISABLE_DEPRECATED
	void _handle_setting_compatibility();
	void _rename_setting(const String& p_old_name, const String& p_new_name);
	void _rename_shortcut(const String& p_old_path, const String& p_new_path);
#endif

	// Bind helpers.
	Vector<String> _get_shortcut_list();
	enum
	{
		NOTIFICATION_EDITOR_SETTINGS_CHANGED = 10000
	};

	void initialize();
	void finalize();
	inline bool is_initialized() { return _data_initialized; }

	String get_existing_settings_path();
	String get_newest_settings_path();

	void init_shortcuts();
	void setup_language(bool p_initial_setup);
	void setup_network();
	void save();
	void set_optimize_save(bool p_optimize);

	bool has_default_value(const String& p_setting);
	bool has_setting(const String& p_setting);
	void erase(const String& p_setting);
	void raise_order(const String& p_setting);
	void set_restart_if_changed(const String& p_setting, bool p_restart);
	void set_basic(const String& p_setting, bool p_basic);

	PackedStringArray get_changed_settings();
	bool check_changed_settings_in_group(const String& p_setting_prefix);
	void mark_setting_changed(const String& p_setting);

	inline void set_resource_clipboard(const Ref<Resource>& p_resource)
	{
		if (_data_initialized) {
			clipboard = p_resource;
		}
	}

	inline Ref<Resource> get_resource_clipboard()
	{
		return _data_initialized ? clipboard : Ref<Resource>();
	}

	void save_project_metadata();

	void set_favorites(const Vector<String>& p_favorites, bool p_update_file_dialog = true);
	void set_favorites_bind(const Vector<String>& p_favorites);
	Vector<String> get_favorites();
	Vector<String> get_favorite_folders();
	void set_favorite_properties(
		const HashMap<String, PackedStringArray>& p_favorite_properties);
	HashMap<String, PackedStringArray> get_favorite_properties();
	void set_recent_dirs(
		const Vector<String>& p_recent_dirs, bool p_update_file_dialog = true);
	void set_recent_dirs_bind(const Vector<String>& p_recent_dirs);
	Vector<String> get_recent_dirs();
	void load_favorites_and_recent_dirs();

	HashMap<String, Color> get_godot2_text_editor_theme();
	bool is_default_text_editor_theme(const String& p_theme_name);
	void update_text_editor_themes_list();

	Vector<String> get_script_templates(
		const String& p_extension, const String& p_custom_path = String());
	String get_editor_layouts_config();
	float get_auto_display_scale();
	String get_language();

	void _add_shortcut_default(const String& p_path, const Ref<Shortcut>& p_shortcut);
	void add_shortcut(const String& p_path, const Ref<Shortcut>& p_shortcut);
	void remove_shortcut(const String& p_path);
	bool is_shortcut(const String& p_path, const InputEvent& p_event);
	bool has_shortcut(const String& p_path);
	Ref<Shortcut> get_shortcut(const String& p_path);
	void get_shortcut_list(List<String>* r_shortcuts);

	void notify_changes();

#ifdef TOOLS_ENABLED
	void get_argument_options(
		const String& p_function, int p_idx, List<String>* r_options);
#endif

} // namespace EditorSettings

#define EDITOR_DEF(m_var, m_val) _EDITOR_DEF(m_var, Variant(m_val))
#define EDITOR_DEF_RST(m_var, m_val) _EDITOR_DEF(m_var, Variant(m_val), true)
#define EDITOR_DEF_BASIC(m_var, m_val) _EDITOR_DEF(m_var, Variant(m_val), false, true)
#define ED_IS_SHORTCUT(p_name, p_ev) (EditorSettings::is_shortcut(p_name, p_ev))
Ref<Shortcut> ED_SHORTCUT(
	const String& p_path, const String& p_name, Key p_keycode = Key::NONE, bool p_physical = false);
Ref<Shortcut> ED_SHORTCUT_ARRAY(const String& p_path, const String& p_name,
	const PackedInt32Array& p_keycodes, bool p_physical = false);
void ED_SHORTCUT_OVERRIDE(const String& p_path, const String& p_feature, Key p_keycode = Key::NONE,
	bool p_physical = false);
void ED_SHORTCUT_OVERRIDE_ARRAY(const String& p_path, const String& p_feature,
	const PackedInt32Array& p_keycodes, bool p_physical = false);
Ref<Shortcut> ED_GET_SHORTCUT(const String& p_path);

#include "core/string/ustring.hh"

Vector<String> get_editor_locales();
void load_editor_translations(const String &p_locale);
void load_doc_translations(const String &p_locale);
Vector<Vector<String>> get_extractable_message_list();

#include "core/string/ustring.hh"

namespace EditorPaths
{
inline bool _initialized = false;
inline bool paths_valid = false;
inline String data_dir;
inline String config_dir;
inline String cache_dir;
inline String temp_dir;
inline String project_data_dir;
inline bool self_contained = false;
inline String self_contained_file;
inline String export_templates_folder;
inline String text_editor_themes_folder;
inline String script_templates_folder;
inline String feature_profiles_folder;

void initialize();
void finalize();
_FORCE_INLINE_ bool is_initialized() { return _initialized; }

bool are_paths_valid();

String get_data_dir();
String get_config_dir();
String get_cache_dir();
String get_temp_dir();
String get_project_data_dir();
String get_export_templates_dir();
String get_debug_keystore_path();
String get_project_settings_dir();
String get_text_editor_themes_dir();
String get_script_templates_dir();
String get_project_script_templates_dir();
String get_feature_profiles_dir();

bool is_self_contained();
String get_self_contained_file();
} // namespace EditorPaths

#include "core/io/net_socket.hh"
#include "core/os/mutex.hh"
#include "core/os/os.hh"
#include "core/io/ip.hh"
#include "core/os/memory.hh"

class FileAccess;

class EditorFileSystemDirectory
{
	String name;
	uint64_t modified_time;
	bool verified = false; // used for checking changes

	EditorFileSystemDirectory* parent = nullptr;
	Vector<EditorFileSystemDirectory*> subdirs;

	/* Cached metadata and dependency state for a single project file in EditorFileSystem. */
	struct FileInfo
	{
		String file;
		String type;
		String resource_script_class;
		ResourceUID::ID uid = ResourceUID::INVALID_ID;
		uint64_t modified_time = 0;
		uint64_t import_modified_time = 0;
		String import_md5;
		Vector<String> import_dest_paths;
		bool import_valid = false;
		String import_group_file;
		Vector<String> deps;
		bool verified = false;
	};

	Vector<FileInfo*> files;

	friend class EditorFileSystem;

public:
	String get_name();
	String get_path() const;

	int get_subdir_count() const;
	EditorFileSystemDirectory* get_subdir(int p_idx);
	int get_file_count() const;
	String get_file(int p_idx) const;
	String get_file_path(int p_idx) const;
	ResourceUID::ID get_file_uid(int p_idx) const;
	String get_file_type(int p_idx) const;
	String get_file_resource_script_class(int p_idx) const;
	Vector<String> get_file_deps(int p_idx) const;
	bool get_file_import_is_valid(int p_idx) const;
	uint64_t get_file_modified_time(int p_idx) const;
	uint64_t get_file_import_modified_time(int p_idx) const;
	String get_file_script_class_name(int p_idx) const;		 // used for scripts
	String get_file_script_class_extends(int p_idx) const;	 // used for scripts
	String get_file_script_class_icon_path(int p_idx) const; // used for scripts
	String get_file_icon_path(int p_idx) const;				 // used for FileSystemDock

	EditorFileSystemDirectory* get_parent();

	int find_file_index(const String& p_file) const;
	int find_dir_index(const String& p_dir) const;

	void force_update();

	EditorFileSystemDirectory();
	~EditorFileSystemDirectory();
};

class EditorFileSystem : public Node
{
	_THREAD_SAFE_CLASS_

	struct ScannedDirectory
	{
		String name;
		String full_path;
		Vector<ScannedDirectory*> subdirs;
		List<String> files;

		~ScannedDirectory();
	};

	bool is_case_sensitive = true;
	bool use_threads = false;
	Thread thread;

	EditorFileSystemDirectory* new_filesystem = nullptr;
	static ScannedDirectory* first_scan_root_dir;

	SafeFlag filesystem_changed_queued;
	bool scanning = false;
	bool importing = false;
	bool first_scan = true;
	bool scan_changes_pending = false;
	float scan_total;
	String filesystem_settings_version_for_import;
	bool revalidate_import_files = false;
	static int nb_files_total;

	static void _scan_for_uid_directory(
		const ScannedDirectory* p_scan_dir, const HashSet<String>& p_import_extensions);

	static void _load_first_scan_root_dir();

	HashSet<String> late_update_files;

	void _save_late_updated_files();

	EditorFileSystemDirectory* filesystem = nullptr;

	HashSet<String> dep_update_list;


	void _save_filesystem_cache();
	void _save_filesystem_cache(EditorFileSystemDirectory* p_dir, Ref<FileAccess> p_file);

	bool _find_file(const String& p_file, EditorFileSystemDirectory** r_d, int& r_file_pos) const;

	void _delete_internal_files(const String& p_file);
	int _insert_actions_delete_files_directory(EditorFileSystemDirectory* p_dir);

	HashSet<String> textfile_extensions;
	HashSet<String> other_file_extensions;
	HashSet<String> valid_extensions;
	HashSet<String> import_extensions;

	static int _scan_new_dir(ScannedDirectory* p_dir, Ref<DirAccess>& da);

	Thread thread_sources;
	bool scanning_changes = false;
	SafeFlag scanning_changes_done;

	List<String> sources_changed;

	bool _is_test_for_reimport_needed(const String& p_path, uint64_t p_last_modification_time,
		uint64_t p_modification_time, uint64_t p_last_import_modification_time,
		uint64_t p_import_modification_time, const Vector<String>& p_import_dest_paths);
	bool _can_import_file(const String& p_path);

	bool reimport_on_missing_imported_files;

	Vector<String> _get_dependencies(const String& p_path);


	void _process_removed_files(const HashSet<String>& p_processed_files);

	Mutex update_scene_mutex;
	HashSet<String> update_scene_paths;
	void _queue_update_scene_groups(const String& p_path);
	void _get_all_scenes(EditorFileSystemDirectory* p_dir, HashSet<String>& r_list);

	bool using_fat32_or_exfat; // Workaround for projects in FAT32 or exFAT filesystem (pendrives,
							   // most of the time)

	void _find_group_files(EditorFileSystemDirectory* efd,
		HashMap<String, Vector<String>>& group_files, HashSet<String>& groups_to_reimport);

	HashSet<String> group_file_cache;
	HashMap<String, String> file_icon_cache;

	bool refresh_queued = false;


	static ResourceUID::ID _resource_saver_get_resource_id_for_path(
		const String& p_path, bool p_generate);

	bool _scan_extensions();

	String _get_file_by_class_name(EditorFileSystemDirectory* p_dir, const String& p_class_name,
		EditorFileSystemDirectory::FileInfo*& r_file_info);

public:
	static inline EditorFileSystem* instance = nullptr;
	_FORCE_INLINE_ static bool is_initialized() { return instance != nullptr; }

	EditorFileSystemDirectory* _impl_get_filesystem();
	static EditorFileSystemDirectory* get_filesystem();
	bool _impl_is_scanning() const;
	static bool is_scanning();

	bool is_importing() const { return importing; }

	bool _impl_doing_first_scan() const { return first_scan; }
	static bool doing_first_scan() { return instance->_impl_doing_first_scan(); }

	float get_scanning_progress() const;
	HashSet<String> get_valid_extensions() const;

	EditorFileSystemDirectory* _impl_get_filesystem_path(const String& p_path);
	static EditorFileSystemDirectory* get_filesystem_path(const String& p_path);
	String _impl_get_file_type(const String& p_file) const;
	static String get_file_type(const String& p_file);
	EditorFileSystemDirectory* _impl_find_file(const String& p_file, int* r_index) const;
	static EditorFileSystemDirectory* find_file(const String& p_file, int* r_index);
	ResourceUID::ID _impl_get_file_uid(const String& p_path) const;
	static ResourceUID::ID get_file_uid(const String& p_path);

	bool is_group_file(const String& p_path) const;

	static bool _should_skip_directory(const String& p_path);

	static void scan_for_uid();

	EditorFileSystem() = default;
	~EditorFileSystem();
};
#endif // !VOLTAIRE_GAME_MODULE

namespace EditorScale
{
	extern float _scale;
	void set_scale(float p_scale);
	float get_scale();
} // namespace EditorScale

#define EDSCALE (EditorScale::get_scale())
#endif

class PopupMenu;
class ScrollBar;
class Texture2D;
class Timer;

class RichTextLabel : public Control
{
	enum RTLDrawStep
	{
		DRAW_STEP_BACKGROUND,
		DRAW_STEP_SHADOW_OUTLINE,
		DRAW_STEP_SHADOW,
		DRAW_STEP_OUTLINE,
		DRAW_STEP_TEXT,
		DRAW_STEP_FOREGROUND,
		DRAW_STEP_MAX,
	};

public:
	enum ListType
	{
		LIST_NUMBERS,
		LIST_LETTERS,
		LIST_ROMAN,
		LIST_DOTS
	};

	enum MetaUnderline
	{
		META_UNDERLINE_NEVER,
		META_UNDERLINE_ALWAYS,
		META_UNDERLINE_ON_HOVER,
	};

	enum ItemType
	{
		ITEM_FRAME,
		ITEM_TEXT,
		ITEM_IMAGE,
		ITEM_NEWLINE,
		ITEM_FONT,
		ITEM_FONT_SIZE,
		ITEM_FONT_FEATURES,
		ITEM_COLOR,
		ITEM_OUTLINE_SIZE,
		ITEM_OUTLINE_COLOR,
		ITEM_UNDERLINE,
		ITEM_STRIKETHROUGH,
		ITEM_PARAGRAPH,
		ITEM_INDENT,
		ITEM_LIST,
		ITEM_TABLE,
		ITEM_FADE,
		ITEM_SHAKE,
		ITEM_WAVE,
		ITEM_TORNADO,
		ITEM_RAINBOW,
		ITEM_PULSE,
		ITEM_BGCOLOR,
		ITEM_FGCOLOR,
		ITEM_META,
		ITEM_HINT,
		ITEM_DROPCAP,
		ITEM_CUSTOMFX,
		ITEM_CONTEXT,
		ITEM_LANGUAGE,
	};

	enum MenuItems
	{
		MENU_COPY,
		MENU_SELECT_ALL,
		MENU_MAX
	};

	enum DefaultFont
	{
		RTL_NORMAL_FONT,
		RTL_BOLD_FONT,
		RTL_ITALICS_FONT,
		RTL_BOLD_ITALICS_FONT,
		RTL_MONO_FONT,
		RTL_CUSTOM_FONT,
	};

	enum ImageUpdateMask
	{
		UPDATE_TEXTURE = 1 << 0,
		UPDATE_SIZE = 1 << 1,
		UPDATE_COLOR = 1 << 2,
		UPDATE_ALIGNMENT = 1 << 3,
		UPDATE_REGION = 1 << 4,
		UPDATE_PAD = 1 << 5,
		UPDATE_TOOLTIP = 1 << 6,
		UPDATE_WIDTH_UNIT = 1 << 7,
	};

	enum ImageUnit
	{
		IMAGE_UNIT_PIXEL,
		IMAGE_UNIT_PERCENT,
		IMAGE_UNIT_EM,
	};

protected:
	virtual void _update_theme_item_cache() override;


#ifndef DISABLE_DEPRECATED
	void _push_font_bind_compat_79053(const Ref<Font>& p_font, int p_size);
#endif

private:
	struct Item;

	struct Line
	{						  // Line is a paragraph.
		Item* from = nullptr; // `from` is main if this Line is the first Line in the doc, otherwise
							  // `from` is the previous Item in the doc of any type.

		Ref<TextLine> text_prefix;
		Color prefix_color = Color(0, 0, 0, 0);
		int prefix_outline_size = -1;
		Color prefix_outline_color = Color(0, 0, 0, 0);
		float prefix_width = 0;
		Ref<TextParagraph> text_buf;
		Ref<TextParagraph> text_buf_disp;

		RID accessibility_line_element;
		RID accessibility_text_element;

		Item* dc_item = nullptr;
		Color dc_color;
		int dc_ol_size = 0;
		Color dc_ol_color;

		Vector2 offset;
		float indent = 0.0;
		int char_offset = 0;
		int char_count = 0;

		Line() { text_buf.instantiate(); }

		~Line();

		_FORCE_INLINE_ float get_height(float p_line_separation, float p_paragraph_separation) const
		{
			return offset.y + text_buf->get_size().y +
				   text_buf->get_line_count() * p_line_separation + p_paragraph_separation;
		}
	};

	struct FrameData
	{
		bool cell = false;

		LocalVector<Line> lines;
		Atomic<int> first_invalid_line;
		Atomic<int> first_invalid_font_line;
		Atomic<int> first_resized_line;

		Item* parent_frame = nullptr;

		Color odd_row_bg = Color(0, 0, 0, 0);
		Color even_row_bg = Color(0, 0, 0, 0);
		Color border = Color(0, 0, 0, 0);
		Size2 min_size_over = Size2(-1, -1);
		Size2 max_size_over = Size2(-1, -1);
		Rect2 padding;

		FrameData()
		{
			first_invalid_line.store(0);
			first_invalid_font_line.store(0);
			first_resized_line.store(0);
		}
	};


	using ImageData = Pair<Pair<Pair<Ref<Texture2D>, String>, Pair<Pair<InlineAlignment, bool>, Pair<ImageUnit, ImageUnit>>>, Pair<Pair<Rect2, Pair<Size2, Size2>>, Pair<Color, String>>>;
	using TableColumn = Pair<Pair<String, Pair<bool, bool>>, FixedArray<int, 4>>;
	using TableData = Pair<Pair<LocalVector<TableColumn>, Pair<LocalVector<float>, LocalVector<float>>>, Pair<String, Pair<FixedArray<int, 4>, InlineAlignment>>>;

	using FXData = FlatTuple<double, bool, int, float, uint64_t, uint64_t, Vector2, float, float, float, float, float, float, Color, float>;
	static inline FXData make_fx_data()
	{
		return FXData(0.0, true, 0, 0.0f, 0, 0, Vector2(), 1.0f, 1.0f, 1.0f, 0.9f, 1.0f, 1.0f, Color(1.0, 1.0, 1.0, 0.25), -2.0f);
	}
	static inline void _fx_reroll_random(FXData& p_fx)
	{
		tuple_get<5>(p_fx) = tuple_get<4>(p_fx);
		tuple_get<4>(p_fx) = Math::rand();
	}

	struct Item
	{
		int index = 0;
		int char_ofs = 0;
		Item* parent = nullptr; // "parent" means "enclosing item tag", if any. It is an interval
								// predecessor, not a hierarchical parent.
		ItemType type = ITEM_FRAME;
		int line = 0; // `line` is the index number of the paragraph (Line) this item is inside of
					  // (zero if the first paragraph).
		List<Item*> subitems;
		List<Item*>::Element* E = nullptr;
		RID rid;
		RID accessibility_item_element;

		union
		{
			void* extra = nullptr;
			FrameData* frame;
			ImageData* image;
			TableData* table;
			FXData* fx;
		};

		// Lightweight inline fields for frequent leaf/style tags:
		// `text` holds text (ITEM_TEXT), tooltip (ITEM_META), description (ITEM_HINT),
		// language (ITEM_LANGUAGE), or bullet (ITEM_LIST).
		String text;
		Ref<Font> font;
		Color color;

		int font_size = 0;
		int outline_size = 0;
		int level = 0;
		float max_width = 0.0f;
		int starting_index = 0;
		int fade_length = 0;

		DefaultFont def_font = RTL_CUSTOM_FONT;
		MetaUnderline meta_underline = META_UNDERLINE_ALWAYS;
		ListType list_type = LIST_DOTS;
		bool variation = false;
		bool def_size = false;
		bool capitalize = false;

		_FORCE_INLINE_ bool is_fx() const
		{
			return type == ITEM_CUSTOMFX || type == ITEM_SHAKE || type == ITEM_WAVE ||
				   type == ITEM_TORNADO || type == ITEM_RAINBOW || type == ITEM_PULSE;
		}

		void _clear_children();

		explicit Item(ItemType p_type = ITEM_FRAME);
		~Item();

		Item(const Item&) = delete;
		Item& operator=(const Item&) = delete;
	};

	Item* main = nullptr;
	Item* current = nullptr;
	Item* current_frame = nullptr;

	Mutex data_mutex;
	bool threaded = false;
	AtomicBool stop_thread;
	AtomicBool updating;
	AtomicBool validating;
	Atomic<double> loaded;
	AtomicBool parsing_bbcode;

	uint64_t loading_started = 0;
	int progress_delay = 1000;

	ScrollBar* vscroll = nullptr;

	TextServer::AutowrapMode autowrap_mode = TextServer::AUTOWRAP_WORD_SMART;
	uint32_t autowrap_flags_trim =
		TextServer::BREAK_TRIM_START_EDGE_SPACES | TextServer::BREAK_TRIM_END_EDGE_SPACES;

	bool scroll_visible = false;
	bool scroll_follow = false;
	bool scroll_follow_visible_characters = false;
	int follow_vc_pos = 0;
	bool scroll_following = false;
	bool scroll_active = true;
	int scroll_w = 0;
	bool scroll_updated = false;
	bool updating_scroll = false;
	int current_idx = 1;
	int current_char_ofs = 0;
	int visible_paragraph_count = 0;
	int visible_line_count = 0;
	Rect2i visible_rect;

	int tab_size = 4;
	bool underline_meta = true;
	bool underline_hint = true;
	bool use_selected_font_color = false;

	HorizontalAlignment default_alignment = HORIZONTAL_ALIGNMENT_LEFT;
	VerticalAlignment vertical_alignment = VERTICAL_ALIGNMENT_TOP;
	uint32_t default_jst_flags =
		TextServer::JUSTIFICATION_WORD_BOUND | TextServer::JUSTIFICATION_KASHIDA |
		TextServer::JUSTIFICATION_SKIP_LAST_LINE |
		TextServer::JUSTIFICATION_DO_NOT_SKIP_SINGLE_LINE;
	PackedFloat32Array default_tab_stops;

	Item* meta_hovering = nullptr;

	HashMap<RID, Rect2> ac_element_bounds_cache;

	void _update_follow_vc();
	void _invalidate_accessibility();
	void _invalidate_current_line(Item* p_frame);

	void _prepare_scroll_anchor();

	void _thread_function(void* p_userdata);
	void _thread_end();
	bool _validate_line_caches();
	void _process_line_caches();

	void _add_item(Item* p_item, bool p_enter = false, bool p_ensure_newline = false);
	void _remove_frame(HashSet<Item*>& r_erase_list, Item* p_frame, int p_line, bool p_erase,
		int p_char_offset, int p_line_offset);

	void _texture_changed(RID p_item);

	static inline RID_PtrOwner<Item, true> items{65536, 1048576};
	List<String> tag_stack;
	HashSet<RID> hr_list;

	String language;
	TextDirection text_direction = TEXT_DIRECTION_AUTO;
	TextServer::StructuredTextParser st_parser = TextServer::STRUCTURED_TEXT_DEFAULT;
	enum SelectionMode
	{
		SINGLE_CLICK,
		DOUBLE_CLICK,
		TRIPLE_CLICK,
	};

	Item* sel_click_frame = nullptr;
	int sel_click_line = 0;
	Item* sel_click_item = nullptr;
	int sel_click_char = 0;
	Item* sel_from_frame = nullptr;
	int sel_from_line = 0;
	Item* sel_from_item = nullptr;
	int sel_from_char = 0;
	mutable bool sel_from_line_found = false;
	Item* sel_to_frame = nullptr;
	int sel_to_line = 0;
	Item* sel_to_item = nullptr;
	int sel_to_char = 0;
	mutable bool sel_to_line_found = false;
	SelectionMode sel_selection_mode = SINGLE_CLICK;
	bool sel_active = false;
	bool sel_enabled = false;
	bool sel_drag_attempt = false;
	uint64_t last_double_click = 0;
	Vector2 last_double_click_pos;
	bool deselect_on_focus_loss_enabled = true;
	bool drag_and_drop_selection_enabled = true;

	Item* keyboard_focus_frame = nullptr;
	int keyboard_focus_line = 0;
	Item* keyboard_focus_item = nullptr;
	bool keyboard_focus_on_text = true;

	bool context_menu_enabled = false;
	bool shortcut_keys_enabled = true;

	// Context menu.
	PopupMenu* menu = nullptr;
	void _generate_context_menu();
	Key _get_menu_action_accelerator(const String& p_action);

	int visible_characters = -1;
	float visible_ratio = 1.0;
	TextServer::VisibleCharactersBehavior visible_chars_behavior =
		TextServer::VC_CHARS_BEFORE_SHAPING;

	bool _is_click_inside_selection() const;
	void _find_click(Item* p_frame, const Point2i& p_click,
		Item** r_click_frame = nullptr, int* r_click_line = nullptr,
		Item** r_click_item = nullptr, int* r_click_char = nullptr, bool* r_outside = nullptr,
		bool p_meta = false);

	String _get_line_text(Item* p_frame, int p_line) const;
	bool _search_table_cell(Item* p_table, List<Item*>::Element* p_cell,
		const String& p_string, bool p_reverse_search, int p_from_line);
	bool _search_table(Item* p_table, List<Item*>::Element* p_from, const String& p_string,
		bool p_reverse_search);
	bool _search_line(Item* p_frame, int p_line, const String& p_string, int p_char_idx,
		bool p_reverse_search);

	float _shape_line(Item* p_frame, int p_line, const Ref<Font>& p_base_font,
		int p_base_font_size, int p_width, float p_h, int* r_char_offset);
	float _resize_line(Item* p_frame, int p_line, const Ref<Font>& p_base_font,
		int p_base_font_size, int p_width, float p_h);

	int _get_line_max_width(Item* p_frame, int p_line) const;
	void _update_table_column_width(Item* p_table, int p_available_width);
	void _update_table_size(Item* p_table);

	void _update_line_font(
		Item* p_frame, int p_line, const Ref<Font>& p_base_font, int p_base_font_size);
	int _draw_line(Item* p_frame, int p_line, const Vector2& p_ofs, int p_width, float p_vsep,
		const Color& p_base_color, int p_outline_size, const Color& p_outline_color,
		const Color& p_font_shadow_color, int p_shadow_outline_size, const Point2& p_shadow_ofs,
		int& r_processed_glyphs);
	float _find_click_in_line(Item* p_frame, int p_line, const Vector2& p_ofs, int p_width,
		float p_vsep, const Point2i& p_click, Item** r_click_frame = nullptr,
		int* r_click_line = nullptr, Item** r_click_item = nullptr, int* r_click_char = nullptr,
		bool p_table = false, bool p_meta = false);
	void _accessibility_update_line(
		RID p_id, Item* p_frame, int p_line, const Vector2& p_ofs, int p_width, float p_vsep);

	String _roman(int p_num, bool p_capitalize) const;
	String _letters(int p_num, bool p_capitalize) const;

	Item* _find_indentable(Item* p_item);
	Item* _get_item_at_pos(Item* p_item_from, Item* p_item_to, int p_position);
	void _find_frame(Item* p_item, Item** r_frame, int* r_line);
	Item* _find_font_size(Item* p_item);
	Item* _find_font(Item* p_item);
	int _find_outline_size(Item* p_item, int p_default);
	Item* _find_list_item(Item* p_item);
	Item* _find_dc_item(Item* p_item);
	int _find_list(
		Item* p_item, Vector<int>& r_index, Vector<int>& r_count, Vector<Item*>& r_list);
	int _find_margin(Item* p_item, const Ref<Font>& p_base_font, int p_base_font_size);
	PackedFloat32Array _find_tab_stops(Item* p_item);
	HorizontalAlignment _find_alignment(Item* p_item);
	uint32_t _find_jst_flags(Item* p_item);
	TextServer::Direction _find_direction(Item* p_item);
	TextServer::StructuredTextParser _find_stt(Item* p_item);
	String _find_language(Item* p_item);
	Color _find_color(Item* p_item, const Color& p_default_color);
	Color _find_outline_color(Item* p_item, const Color& p_default_color);
	bool _find_underline(Item* p_item, Color* r_color = nullptr);
	bool _find_strikethrough(Item* p_item, Color* r_color = nullptr);
	bool _find_hint(Item* p_item, String* r_description);
	Color _find_bgcolor(Item* p_item);
	Color _find_fgcolor(Item* p_item);
	bool _find_layout_subitem(Item* from, Item* to);
	void _fetch_item_fx_stack(Item* p_item, Vector<Item*>& r_stack);
	void _normalize_subtags(Vector<String>& subtags);

	void _update_fx(Item* p_frame, double p_delta_time);
	void _scroll_changed(double);
	int _find_first_line(int p_from, int p_to, int p_vofs) const;

#ifdef TOOLS_ENABLED
	const real_t auto_scroll_speed = EDSCALE * 2.0f;
#else
	const real_t auto_scroll_speed = 2.0f;
#endif
	Vector2 last_clamped_mouse_pos;
	Timer* click_select_held = nullptr;
	Vector2 local_mouse_pos;
	bool is_selecting_text = false;
	void _update_selection();

	_FORCE_INLINE_ float _calculate_line_vertical_offset(const Line& line) const;

	Item* _get_next_item(Item* p_item, bool p_free = false) const;
	Item* _get_prev_item(Item* p_item, bool p_free = false) const;

	Rect2 _get_text_rect();
	int _get_wrap_width(const Rect2& p_text_rect) const;

	void _maximum_size_changed();

	void _invalidate_fonts();

	Size2 _get_image_size(const Ref<Texture2D>& p_image, float p_width = 0, float p_height = 0,
		const Rect2& p_region = Rect2());
	Size2 _get_item_image_final_size(Item* p_img, float p_orig_width, float p_base_font_size);

	String _get_prefix(
		Item* p_item, const Vector<int>& p_list_index, const Vector<Item*>& p_list_items);
	void _add_list_prefixes(Item* p_frame, int p_line, Line& r_l);

	static int _find_unquoted(const String& p_src, char32_t p_chr, int p_from);
	static Vector<String> _split_unquoted(const String& p_src, char32_t p_splitter);
	static String _get_tag_value(const String& p_tag);

	bool use_bbcode = false;
	String text;
	void _apply_translation();

	bool internal_stack_editing = false;
	bool stack_externally_modified = false;

	RID accessibility_scroll_element;

	bool fit_content = false;

		Ref<StyleBox> tc_normal_style;
		Ref<StyleBox> tc_focus_style;
		Ref<StyleBox> tc_progress_bg_style;
		Ref<StyleBox> tc_progress_fg_style;

		Ref<Texture2D> tc_horizontal_rule;

		int tc_line_separation;
		int tc_paragraph_separation;

		Ref<Font> tc_normal_font;
		int tc_normal_font_size;

		Color tc_default_color;
		Color tc_font_selected_color;
		Color tc_selection_color;
		Color tc_font_outline_color;
		Color tc_font_shadow_color;
		int tc_shadow_outline_size;
		int tc_shadow_offset_x;
		int tc_shadow_offset_y;
		int tc_outline_size;
		Color tc_outline_color;

		Ref<Font> tc_bold_font;
		int tc_bold_font_size;
		Ref<Font> tc_bold_italics_font;
		int tc_bold_italics_font_size;
		Ref<Font> tc_italics_font;
		int tc_italics_font_size;
		Ref<Font> tc_mono_font;
		int tc_mono_font_size;

		int tc_text_highlight_h_padding;
		int tc_text_highlight_v_padding;

		int tc_underline_alpha;
		int tc_strikethrough_alpha;

		int tc_table_h_separation;
		int tc_table_v_separation;
		Color tc_table_odd_row_bg;
		Color tc_table_even_row_bg;
		Color tc_table_border;

		float tc_base_scale = 1.0;

public:
	virtual RID get_focused_accessibility_element() const override;
	PackedStringArray get_accessibility_configuration_warnings() const;

	String get_parsed_text() const;
	void add_text(const String& p_text);
	void add_hr(int p_width = 90, int p_height = 2, const Color& p_color = Color(1.0, 1.0, 1.0),
		HorizontalAlignment p_alignment = HORIZONTAL_ALIGNMENT_LEFT, bool p_width_in_percent = true,
		bool p_height_in_percent = false);
	void add_newline();
	bool remove_paragraph(int p_paragraph, bool p_no_invalidate = false);
	bool invalidate_paragraph(int p_paragraph);
	void push_dropcap(const String& p_string, const Ref<Font>& p_font, int p_size,
		const Rect2& p_dropcap_margins = Rect2(), const Color& p_color = Color(1, 1, 1),
		int p_ol_size = 0, const Color& p_ol_color = Color(0, 0, 0, 0));
	void _push_def_font(DefaultFont p_def_font);
	void _push_def_font_var(DefaultFont p_def_font, const Ref<Font>& p_font, int p_size = -1);
	void push_font(const Ref<Font>& p_font, int p_size = 0);
	void push_normal();
	void push_bold();
	void push_bold_italics();
	void push_italics();
	void push_mono();
	int get_current_table_column() const;

	void clear();

	void set_offset(int p_pixel);

	void set_meta_underline(bool p_underline);
	bool is_meta_underlined() const;

	void set_hint_underline(bool p_underline);
	bool is_hint_underlined() const;

	void set_scroll_active(bool p_active);
	bool is_scroll_active() const;

	void set_scroll_follow(bool p_follow);
	bool is_scroll_following() const;

	void set_scroll_follow_visible_characters(bool p_follow);
	bool is_scroll_following_visible_characters() const;

	void set_tab_size(int p_spaces);
	int get_tab_size() const;

	void set_context_menu_enabled(bool p_enabled);
	bool is_context_menu_enabled() const;

	void set_shortcut_keys_enabled(bool p_enabled);
	bool is_shortcut_keys_enabled() const;

	void set_fit_content(bool p_enabled);
	bool is_fit_content_enabled() const;

	bool search(
		const String& p_string, bool p_from_selection = false, bool p_search_previous = false);

	void scroll_to_paragraph(int p_paragraph);
	int get_paragraph_count() const;
	int get_visible_paragraph_count() const;

	float get_line_offset(int p_line);
	float get_paragraph_offset(int p_paragraph);

	void scroll_to_line(int p_line);
	int get_line_count() const;
	Vector2i get_line_range(int p_line);
	int get_visible_line_count() const;

	int get_content_height() const;
	int get_content_width() const;

	int get_line_height(int p_line) const;
	int get_line_width(int p_line) const;

	Rect2i get_visible_content_rect() const;

	void scroll_to_selection();

	ScrollBar* get_v_scroll_bar() { return vscroll; }

	virtual CursorShape get_cursor_shape(const Point2& p_pos) const override;

	void set_selection_enabled(bool p_enabled);
	bool is_selection_enabled() const;
	int get_selection_from() const;
	int get_selection_to() const;
	float get_selection_line_offset() const;
	String get_selected_text() const;
	void select_all();

	void set_deselect_on_focus_loss_enabled(const bool p_enabled);
	bool is_deselect_on_focus_loss_enabled() const;

	void set_drag_and_drop_selection_enabled(const bool p_enabled);
	bool is_drag_and_drop_selection_enabled() const;

	void deselect();

	int get_pending_paragraphs() const;
	bool is_finished() const;
	bool is_updating() const;

	void set_threaded(bool p_threaded);
	bool is_threaded() const;

	void set_progress_bar_delay(int p_delay_ms);
	int get_progress_bar_delay() const;

	// Context menu.
	PopupMenu* get_menu() const;
	bool is_menu_visible() const;
	void menu_option(int p_option);

	void parse_bbcode(const String& p_bbcode);
	void append_text(const String& p_bbcode);

	void set_use_bbcode(bool p_enable);
	bool is_using_bbcode() const;

	void set_text(const String& p_bbcode);
	String get_text() const;

	void set_horizontal_alignment(HorizontalAlignment p_alignment);
	HorizontalAlignment get_horizontal_alignment() const;

	void set_vertical_alignment(VerticalAlignment p_alignment);
	VerticalAlignment get_vertical_alignment() const;

	void set_justification_flags(uint32_t p_flags);
	uint32_t get_justification_flags() const;

	void set_tab_stops(const PackedFloat32Array& p_tab_stops);
	PackedFloat32Array get_tab_stops() const;

	void set_text_direction(TextDirection p_text_direction);
	TextDirection get_text_direction() const;

	void set_language(const String& p_language);
	String get_language() const;

	void set_autowrap_mode(TextServer::AutowrapMode p_mode);
	TextServer::AutowrapMode get_autowrap_mode() const;

	void set_autowrap_trim_flags(uint32_t p_flags);
	uint32_t get_autowrap_trim_flags() const;

	void set_structured_text_bidi_override(TextServer::StructuredTextParser p_parser);
	TextServer::StructuredTextParser get_structured_text_bidi_override() const;

	void set_visible_characters(int p_visible);
	int get_visible_characters() const;
	int get_character_line(int p_char);
	int get_character_paragraph(int p_char);
	int get_total_character_count() const;
	int get_total_glyph_count() const;

	void set_visible_ratio(float p_ratio);
	float get_visible_ratio() const;

	TextServer::VisibleCharactersBehavior get_visible_characters_behavior() const;
	void set_visible_characters_behavior(TextServer::VisibleCharactersBehavior p_behavior);

	void reload_effects();
	void wait_until_finished();

	virtual Size2 get_minimum_size() const override;

	RichTextLabel(const String& p_text = String());
	~RichTextLabel() = default;
};

#include "scene/main/scene_gui_editors_3d.hh"

#endif // SCENE_GUI_CONTROLS_H
