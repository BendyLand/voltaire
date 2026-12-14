/**************************************************************************/
/*  scene_gui_editors_3d.hh                                               */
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

#ifndef SCENE_GUI_EDITORS_3D_H
#define SCENE_GUI_EDITORS_3D_H

class LineEdit : public Control
{
public:
	enum MenuItems
	{
		MENU_CUT,
		MENU_COPY,
		MENU_PASTE,
		MENU_CLEAR,
		MENU_SELECT_ALL,
		MENU_UNDO,
		MENU_REDO,
		MENU_SUBMENU_TEXT_DIR,
		MENU_DIR_INHERITED,
		MENU_DIR_AUTO,
		MENU_DIR_LTR,
		MENU_DIR_RTL,
		MENU_DISPLAY_UCC,
		MENU_SUBMENU_INSERT_UCC,
		MENU_INSERT_LRM,
		MENU_INSERT_RLM,
		MENU_INSERT_LRE,
		MENU_INSERT_RLE,
		MENU_INSERT_LRO,
		MENU_INSERT_RLO,
		MENU_INSERT_PDF,
		MENU_INSERT_ALM,
		MENU_INSERT_LRI,
		MENU_INSERT_RLI,
		MENU_INSERT_FSI,
		MENU_INSERT_PDI,
		MENU_INSERT_ZWJ,
		MENU_INSERT_ZWNJ,
		MENU_INSERT_WJ,
		MENU_INSERT_SHY,
		MENU_EMOJI_AND_SYMBOL,
		MENU_MAX
	};

	// Keep synced with DisplayServerEnums::VirtualKeyboardType enum.
	enum VirtualKeyboardType
	{
		KEYBOARD_TYPE_DEFAULT,
		KEYBOARD_TYPE_MULTILINE,
		KEYBOARD_TYPE_NUMBER,
		KEYBOARD_TYPE_NUMBER_DECIMAL,
		KEYBOARD_TYPE_PHONE,
		KEYBOARD_TYPE_EMAIL_ADDRESS,
		KEYBOARD_TYPE_PASSWORD,
		KEYBOARD_TYPE_URL
	};

	enum ExpandMode
	{
		EXPAND_MODE_ORIGINAL_SIZE,
		EXPAND_MODE_FIT_TO_TEXT,
		EXPAND_MODE_FIT_TO_LINE_EDIT,
	};

private:
	HorizontalAlignment alignment = HORIZONTAL_ALIGNMENT_LEFT;

	bool editing = false;
	bool keep_editing_on_text_submit = false;
	bool editable = false;
	bool pass = false;
	bool text_changed_dirty = false;
	ExpandMode icon_expand_mode = EXPAND_MODE_ORIGINAL_SIZE;

	enum AltInputMode
	{
		ALT_INPUT_NONE,
		ALT_INPUT_UNICODE,
		ALT_INPUT_OEM,
		ALT_INPUT_WIN,
	};

	AltInputMode alt_mode = ALT_INPUT_NONE;
	bool alt_start = false;
	bool alt_start_no_hold = false;
	uint32_t alt_code = 0;

	String undo_text;
	String text;
	String placeholder;
	String placeholder_translated;
	String secret_character = U"•";
	String ime_text;
	Point2 ime_selection;

	RID text_rid;
	RID accessibility_text_root_element;
	float full_width = 0.0;

	bool selecting_enabled = true;
	bool deselect_on_focus_loss_enabled = true;
	bool drag_and_drop_selection_enabled = true;

	bool context_menu_enabled = true;
	bool emoji_menu_enabled = true;
	bool backspace_deletes_composite_character_enabled = false;
	PopupMenu* menu = nullptr;
	PopupMenu* menu_dir = nullptr;
	PopupMenu* menu_ctl = nullptr;

	bool caret_mid_grapheme_enabled = false;

	int caret_column = 0;
	float scroll_offset = 0.0;
	int max_length = 0; // 0 for no maximum.

	String language;
	TextDirection text_direction = TEXT_DIRECTION_AUTO;
	TextDirection input_direction = TEXT_DIRECTION_LTR;
	TextServer::StructuredTextParser st_parser = TextServer::STRUCTURED_TEXT_DEFAULT;
	bool draw_control_chars = false;

	bool expand_to_text_length = false;
	bool window_has_focus = true;

	bool clear_button_enabled = false;

	bool shortcut_keys_enabled = true;

	bool virtual_keyboard_enabled = true;
	bool virtual_keyboard_show_on_focus = true;
	VirtualKeyboardType virtual_keyboard_type = KEYBOARD_TYPE_DEFAULT;

	bool middle_mouse_paste_enabled = true;

	bool drag_action = false;
	bool drag_caret_force_displayed = false;

	Ref<Texture2D> right_icon;
	bool flat = false;
	bool spin_box_mode = false;
	float right_icon_scale = 1.0;

	int sel_begin = 0;
	int sel_end = 0;
	int sel_start_column = 0;
	bool sel_enabled = false;
	bool sel_creating = false;
	bool sel_double_click = false;
	bool sel_drag_attempt = false;

	using TextOperation = Pair<Pair<int, float>, String>;

	List<TextOperation> undo_stack;
	List<TextOperation>::Element* undo_stack_pos = nullptr;


	uint64_t last_dblclk = 0;
	Vector2 last_dblclk_pos;

	bool caret_blink_enabled = false;
	bool caret_force_displayed = false;
	bool draw_caret = true;
	float caret_blink_interval = 0.65;
	double caret_blink_timer = 0.0;
	bool caret_can_draw = false;

	bool pending_select_all_on_focus = false;
	bool select_all_on_focus = false;

		Ref<StyleBox> tc_normal;
		Ref<StyleBox> tc_read_only;
		Ref<StyleBox> tc_focus;

		Ref<Font> tc_font;
		int tc_font_size = 0;
		Color tc_font_color;
		Color tc_font_uneditable_color;
		Color tc_font_selected_color;
		int tc_font_outline_size;
		Color tc_font_outline_color;
		Color tc_font_placeholder_color;
		int tc_caret_width = 0;
		Color tc_caret_color;
		int tc_minimum_character_width = 0;
		Color tc_selection_color;

		Ref<Texture2D> tc_clear_icon;
		Color tc_clear_button_color;
		Color tc_clear_button_color_pressed;

		float tc_base_scale = 1.0;


	void _close_ime_window();
	void _update_ime_window_position();

	void _clear_undo_stack();
	void _clear_redo();
	void _create_undo_state();

	Key _get_menu_action_accelerator(const String& p_action);
	void _generate_context_menu();
	void _update_context_menu();

	void _shape();
	void _fit_to_width();
	void _text_changed();
	void _emit_text_change();

	void shift_selection_check_pre(bool);
	void shift_selection_check_post(bool);

	void selection_fill_at_caret();
	void set_scroll_offset(float p_pos);
	float get_scroll_offset() const;

	void set_caret_at_pixel_pos(int p_x);
	Vector2 get_caret_pixel_pos();

	void _reset_caret_blink_timer();
	void _toggle_draw_caret();
	void _validate_caret_can_draw();

	void clear_internal();

	void _editor_settings_changed();

	void _swap_current_input_direction();
	void _move_caret_left(bool p_select, bool p_move_by_word = false);
	void _move_caret_right(bool p_select, bool p_move_by_word = false);
	void _move_caret_start(bool p_select);
	void _move_caret_end(bool p_select);
	void _backspace(bool p_word = false, bool p_all_to_left = false);
	void _delete(bool p_word = false, bool p_all_to_right = false);
	void _texture_changed();

	void _edit(bool p_show_virtual_keyboard = true, bool p_hide_focus = false);
	Point2 _get_right_icon_size(Ref<Texture2D> p_right_icon) const;

protected:
	bool _is_over_clear_button(const Point2& p_pos) const;

	virtual void _update_theme_item_cache() override;

	static void _bind_methods();

#ifndef DISABLE_DEPRECATED
	void _edit_bind_compat_111117();
	static void _bind_compatibility_methods();
#endif

	virtual void unhandled_key_input(const InputEvent& p_event) override;
	virtual String _get_accessibility_name() const override;

public:
	void edit(bool p_hide_focus = false);
	void unedit();
	bool is_editing() const;
	void set_keep_editing_on_text_submit(bool p_enabled);
	bool is_editing_kept_on_text_submit() const;

	bool has_ime_text() const;
	void cancel_ime();
	void apply_ime();

	void set_horizontal_alignment(HorizontalAlignment p_alignment);
	HorizontalAlignment get_horizontal_alignment() const;

	virtual CursorShape get_cursor_shape(const Point2& p_pos) const override;

	void menu_option(int p_option);
	void set_context_menu_enabled(bool p_enable);
	bool is_context_menu_enabled();
	PopupMenu* get_menu() const;
	bool is_menu_visible() const;

	void show_emoji_and_symbol_picker();

	void set_emoji_menu_enabled(bool p_enabled);
	bool is_emoji_menu_enabled() const;

	void set_backspace_deletes_composite_character_enabled(bool p_enabled);
	bool is_backspace_deletes_composite_character_enabled() const;

	void select(int p_from = 0, int p_to = -1);
	void select_all();
	void selection_delete();
	void deselect();
	bool has_selection() const;
	String get_selected_text();
	int get_selection_from_column() const;
	int get_selection_to_column() const;

	void delete_char();
	void delete_text(int p_from_column, int p_to_column);

	void _set_text(String p_text, bool p_emit_signal = false);
	void set_text(String p_text);
	String get_text() const;
	void set_text_with_selection(const String& p_text); // Set text, while preserving selection.

	void set_text_direction(TextDirection p_text_direction);
	TextDirection get_text_direction() const;

	void set_language(const String& p_language);
	String get_language() const;

	void set_draw_control_chars(bool p_draw_control_chars);
	bool get_draw_control_chars() const;

	void set_structured_text_bidi_override(TextServer::StructuredTextParser p_parser);
	TextServer::StructuredTextParser get_structured_text_bidi_override() const;

	void set_placeholder(String p_text);
	String get_placeholder() const;

	void set_caret_column(int p_column);
	int get_caret_column() const;
	int get_next_composite_character_column(int p_column) const;
	int get_previous_composite_character_column(int p_column) const;

	void set_max_length(int p_max_length);
	int get_max_length() const;

	void insert_text_at_caret(String p_text);
	void clear();

	void set_caret_mid_grapheme_enabled(const bool p_enabled);
	bool is_caret_mid_grapheme_enabled() const;

	bool is_caret_blink_enabled() const;
	void set_caret_blink_enabled(const bool p_enabled);

	float get_caret_blink_interval() const;
	void set_caret_blink_interval(const float p_interval);

	void set_caret_force_displayed(const bool p_enabled);
	bool is_caret_force_displayed() const;

	void copy_text();
	void cut_text();
	void paste_text();
	bool has_undo() const;
	bool has_redo() const;
	void undo();
	void redo();

	void set_editable(bool p_editable);
	bool is_editable() const;

	void set_secret(bool p_secret);
	bool is_secret() const;

	void set_secret_character(const String& p_string);
	String get_secret_character() const;

	virtual Size2 get_minimum_size() const override;

	void set_expand_to_text_length_enabled(bool p_enabled);
	bool is_expand_to_text_length_enabled() const;

	void set_clear_button_enabled(bool p_enabled);
	bool is_clear_button_enabled() const;

	void set_shortcut_keys_enabled(bool p_enabled);
	bool is_shortcut_keys_enabled() const;

	void set_virtual_keyboard_enabled(bool p_enable);
	bool is_virtual_keyboard_enabled() const;

	void set_virtual_keyboard_show_on_focus(bool p_show_on_focus);
	bool get_virtual_keyboard_show_on_focus() const;

	void set_virtual_keyboard_type(VirtualKeyboardType p_type);
	VirtualKeyboardType get_virtual_keyboard_type() const;

	void set_middle_mouse_paste_enabled(bool p_enabled);
	bool is_middle_mouse_paste_enabled() const;

	void set_selecting_enabled(bool p_enabled);
	bool is_selecting_enabled() const;

	void set_deselect_on_focus_loss_enabled(const bool p_enabled);
	bool is_deselect_on_focus_loss_enabled() const;

	void set_drag_and_drop_selection_enabled(const bool p_enabled);
	bool is_drag_and_drop_selection_enabled() const;

	void set_right_icon(const Ref<Texture2D>& p_icon);
	Ref<Texture2D> get_right_icon();

	void set_icon_expand_mode(ExpandMode p_mode);
	ExpandMode get_icon_expand_mode() const;

	void set_right_icon_scale(float p_scale);
	float get_right_icon_scale() const;

	void set_flat(bool p_enabled);
	bool is_flat() const;

	void set_spin_box_mode(bool p_enabled) { spin_box_mode = p_enabled; }
	bool is_spin_box_mode() const { return spin_box_mode; }

	void set_select_all_on_focus(bool p_enabled);
	bool is_select_all_on_focus() const;
	void clear_pending_select_all_on_focus(); // For other controls, e.g. SpinBox.

	virtual bool is_text_field() const override;

	PackedStringArray get_configuration_warnings() const override;

	void show_virtual_keyboard();

	LineEdit(const String& p_placeholder = String());
	~LineEdit();
};

class SpinBox : public Control
{
	LineEdit* line_edit = nullptr;
	bool update_on_text_changed = false;
	bool accepted = true;

	int sizing_cache_buttons_block_width = 0;
	int sizing_cache_buttons_width = 0;
	int sizing_cache_buttons_vertical_separation = 0;
	int sizing_cache_buttons_left = 0;
	int sizing_cache_button_up_height = 0;
	int sizing_cache_button_down_height = 0;
	int sizing_cache_second_button_top = 0;
	int sizing_cache_buttons_separator_top = 0;
	int sizing_cache_field_and_buttons_separator_left = 0;
	int sizing_cache_field_and_buttons_separator_width = 0;

	Timer* range_click_timer = nullptr;
	void _release_mouse_from_drag_mode();
	void _arrow_clicked(bool p_up);

	void _update_text(bool p_only_update_if_value_changed = false);
	void _text_submitted(const String& p_string);
	void _text_changed(const String& p_string);

	String prefix;
	String suffix;
	String last_text_value;
	double custom_arrow_step = 0.0;
	bool custom_arrow_round = false;

	void _line_edit_input(const InputEvent& p_event);


	void _line_edit_editing_toggled(bool p_toggled_on);

	inline void _compute_sizes();
	inline int _get_widest_button_icon_width();

		Ref<Texture2D> tc_up_icon;
		Ref<Texture2D> tc_up_hover_icon;
		Ref<Texture2D> tc_up_pressed_icon;
		Ref<Texture2D> tc_up_disabled_icon;
		Ref<Texture2D> tc_down_icon;
		Ref<Texture2D> tc_down_hover_icon;
		Ref<Texture2D> tc_down_pressed_icon;
		Ref<Texture2D> tc_down_disabled_icon;

		Ref<StyleBox> tc_up_base_stylebox;
		Ref<StyleBox> tc_up_hover_stylebox;
		Ref<StyleBox> tc_up_pressed_stylebox;
		Ref<StyleBox> tc_up_disabled_stylebox;
		Ref<StyleBox> tc_down_base_stylebox;
		Ref<StyleBox> tc_down_hover_stylebox;
		Ref<StyleBox> tc_down_pressed_stylebox;
		Ref<StyleBox> tc_down_disabled_stylebox;

		Color tc_up_icon_modulate;
		Color tc_up_hover_icon_modulate;
		Color tc_up_pressed_icon_modulate;
		Color tc_up_disabled_icon_modulate;
		Color tc_down_icon_modulate;
		Color tc_down_hover_icon_modulate;
		Color tc_down_pressed_icon_modulate;
		Color tc_down_disabled_icon_modulate;

		Ref<StyleBox> tc_field_and_buttons_separator;
		Ref<StyleBox> tc_up_down_buttons_separator;

		int tc_buttons_vertical_separation = 0;
		int tc_field_and_buttons_separation = 0;
		int tc_buttons_width = 0;
#ifndef DISABLE_DEPRECATED
		Ref<Texture2D> tc_updown_icon;
		bool tc_is_updown_assigned = false;
		bool tc_set_min_buttons_width_from_icons = false;
#endif

	void _mouse_exited();
	void _update_buttons_state_for_current_value();

protected:
	void _value_changed(double p_value);


public:
	NumericRange range = make_numeric_range();

	double get_value() const { return tuple_get<0>(range); }
	double get_min() const { return tuple_get<1>(range); }
	double get_max() const { return tuple_get<2>(range); }
	double get_step() const { return tuple_get<3>(range); }
	double get_page() const { return tuple_get<4>(range); }
	double get_as_ratio() const { return num_range_get_as_ratio(range); }

	void set_value(double p_val)
	{
		if (num_range_set_value(range, p_val)) {
			_value_changed(tuple_get<0>(range));
			queue_redraw();
		}
		queue_accessibility_update();
	}

	void set_value_no_signal(double p_val)
	{
		if (num_range_set_value(range, p_val)) {
			_value_changed(tuple_get<0>(range));
			queue_redraw();
		}
	}

	void set_min(double p_min)
	{
		if (num_range_set_min(range, p_min)) {
			_value_changed(tuple_get<0>(range));
			queue_redraw();
			queue_accessibility_update();
		}
	}

	void set_max(double p_max)
	{
		if (num_range_set_max(range, p_max)) {
			_value_changed(tuple_get<0>(range));
			queue_redraw();
			queue_accessibility_update();
		}
	}

	void set_step(double p_step)
	{
		if (num_range_set_step(range, p_step)) {
			queue_accessibility_update();
		}
	}

	void set_page(double p_page)
	{
		if (num_range_set_page(range, p_page)) {
			_value_changed(tuple_get<0>(range));
			queue_redraw();
			queue_accessibility_update();
		}
	}

	void set_as_ratio(double p_value)
	{
		if (num_range_set_as_ratio(range, p_value)) {
			_value_changed(tuple_get<0>(range));
			queue_redraw();
		}
		queue_accessibility_update();
	}

	void set_allow_greater(bool p_allow) { tuple_get<6>(range) = p_allow; }
	bool is_greater_allowed() const { return tuple_get<6>(range); }
	void set_allow_lesser(bool p_allow) { tuple_get<7>(range) = p_allow; }
	bool is_lesser_allowed() const { return tuple_get<7>(range); }
	void set_use_rounded_values(bool p_enable) { tuple_get<8>(range) = p_enable; }
	bool is_using_rounded_values() const { return tuple_get<8>(range); }
	bool is_ratio_exp() const { return tuple_get<5>(range); }

	LineEdit* get_line_edit();

	virtual Size2 get_minimum_size() const override;
	PackedStringArray get_configuration_warnings() const override
	{
		PackedStringArray warnings = Control::get_configuration_warnings();
		num_range_append_configuration_warnings(range, warnings);
		return warnings;
	}

	void set_horizontal_alignment(HorizontalAlignment p_alignment);
	HorizontalAlignment get_horizontal_alignment() const;

	void set_editable(bool p_enabled);
	bool is_editable() const;

	void set_suffix(const String& p_suffix);
	String get_suffix() const;

	void set_prefix(const String& p_prefix);
	String get_prefix() const;

	void set_update_on_text_changed(bool p_enabled);
	bool get_update_on_text_changed() const;

	void set_select_all_on_focus(bool p_enabled);
	bool is_select_all_on_focus() const;

	void apply();
	void set_custom_arrow_step(const double p_custom_arrow_step);
	double get_custom_arrow_step() const;

	void set_custom_arrow_round(bool p_round);
	bool is_custom_arrow_rounding() const;

	SpinBox();
};

#include <type_traits>

#include "core/io/ip.hh"

class TextEdit;

class CodeHighlighter : public Resource
{
private:
	TextEdit* text_edit = nullptr;

	Vector<String> color_regions;
	HashMap<int, int> color_region_cache;

	Color font_color;
	Color member_color;
	Color function_color;
	Color symbol_color;
	Color number_color;

	bool uint_suffix_enabled = false;

	void _lines_edited_from(int p_from_line, int p_to_line);

public:
	void clear_highlighting_cache();
	void _clear_highlighting_cache();

	void update_cache();
	void _update_cache();

	void set_text_edit(TextEdit* p_text_edit);
	TextEdit* get_text_edit() const;

	void add_keyword_color(const String& p_keyword, const Color& p_color);
	void remove_keyword_color(const String& p_keyword);
	bool has_keyword_color(const String& p_keyword) const;
	Color get_keyword_color(const String& p_keyword) const;

	void clear_keyword_colors();

	void add_member_keyword_color(const String& p_member_keyword, const Color& p_color);
	void remove_member_keyword_color(const String& p_member_keyword);
	bool has_member_keyword_color(const String& p_member_keyword) const;
	Color get_member_keyword_color(const String& p_member_keyword) const;

	void clear_member_keyword_colors();

	void add_color_region(const String& p_start_key, const String& p_end_key, const Color& p_color,
		bool p_line_only = false);
	void remove_color_region(const String& p_start_key);
	bool has_color_region(const String& p_start_key) const;

	void clear_color_regions();

	void set_number_color(Color p_color);
	Color get_number_color() const;

	void set_symbol_color(Color p_color);
	Color get_symbol_color() const;

	void set_function_color(Color p_color);
	Color get_function_color() const;

	void set_member_variable_color(Color p_color);
	Color get_member_variable_color() const;

	void set_uint_suffix_enabled(bool p_enabled);
};

class TextEdit : public Control
{
public:
	/* Edit Actions. */
	enum EditAction
	{
		ACTION_NONE,
		ACTION_TYPING,
		ACTION_BACKSPACE,
		ACTION_DELETE,
	};

	/* Caret. */
	enum CaretType
	{
		CARET_TYPE_LINE,
		CARET_TYPE_BLOCK
	};

	/* Selection */
	enum SelectionMode
	{
		SELECTION_MODE_NONE,
		SELECTION_MODE_SHIFT,
		SELECTION_MODE_POINTER,
		SELECTION_MODE_WORD,
		SELECTION_MODE_LINE
	};

	/* Line Wrapping.*/
	enum LineWrappingMode
	{
		LINE_WRAPPING_NONE,
		LINE_WRAPPING_BOUNDARY
	};

	/* Gutters. */
	enum GutterType
	{
		GUTTER_TYPE_STRING,
		GUTTER_TYPE_ICON,
		GUTTER_TYPE_CUSTOM
	};

	/* Context Menu. */
	enum MenuItems
	{
		MENU_CUT,
		MENU_COPY,
		MENU_PASTE,
		MENU_CLEAR,
		MENU_SELECT_ALL,
		MENU_UNDO,
		MENU_REDO,
		MENU_SUBMENU_TEXT_DIR,
		MENU_DIR_INHERITED,
		MENU_DIR_AUTO,
		MENU_DIR_LTR,
		MENU_DIR_RTL,
		MENU_DISPLAY_UCC,
		MENU_SUBMENU_INSERT_UCC,
		MENU_INSERT_LRM,
		MENU_INSERT_RLM,
		MENU_INSERT_LRE,
		MENU_INSERT_RLE,
		MENU_INSERT_LRO,
		MENU_INSERT_RLO,
		MENU_INSERT_PDF,
		MENU_INSERT_ALM,
		MENU_INSERT_LRI,
		MENU_INSERT_RLI,
		MENU_INSERT_FSI,
		MENU_INSERT_PDI,
		MENU_INSERT_ZWJ,
		MENU_INSERT_ZWNJ,
		MENU_INSERT_WJ,
		MENU_INSERT_SHY,
		MENU_EMOJI_AND_SYMBOL,
		MENU_MAX

	};

	/* Search. */
	enum SearchFlags
	{
		SEARCH_MATCH_CASE = 1,
		SEARCH_WHOLE_WORDS = 2,
		SEARCH_BACKWARDS = 4
	};

	/* Code Completion. */
	enum CodeCompletionKind
	{
		KIND_CLASS,
		KIND_FUNCTION,
		KIND_SIGNAL,
		KIND_VARIABLE,
		KIND_MEMBER,
		KIND_ENUM,
		KIND_CONSTANT,
		KIND_NODE_PATH,
		KIND_FILE_PATH,
		KIND_PLAIN_TEXT,
		KIND_KEYWORD,
	};

	enum CodeCompletionLocation
	{
		LOCATION_LOCAL = 0,
		LOCATION_PARENT_MASK = 1 << 8,
		LOCATION_OTHER_USER_CODE = 1 << 9,
		LOCATION_OTHER = 1 << 10,
	};

private:
	using GutterInfo = Pair<Pair<GutterType, String>, Pair<int, FixedArray<bool, 3>>>;
	static GutterInfo _make_default_gutter_info() { return GutterInfo({GutterType::GUTTER_TYPE_STRING, String()}, {24, {true, false, false}}); }

	class Text
	{
	public:
		using Gutter = Pair<Pair<bool, Ref<Texture2D>>, Pair<String, Color>>;
		static Gutter _make_default_gutter() { return Gutter({false, Ref<Texture2D>()}, {String(), Color(1, 1, 1)}); }

		struct Line
		{
			Vector<Gutter> gutters;

			String data;
			Ref<TextParagraph> data_buf;
			Vector<RID> accessibility_text_root_element;

			String ime_data;

			Color background_color = Color(0, 0, 0, 0);
			bool hidden = false;
			int line_count = 0;
			int height = 0;
			int width = 0;
			float indent_ofs = -1.0;

			Line() { data_buf.instantiate(); }
		};

	private:
		bool is_dirty = false;
		bool tab_size_dirty = false;

		mutable Vector<Line> text;
		Ref<Font> font;
		int font_size = -1;
		int font_height = 0;

		String language;
		TextServer::Direction direction = TextServer::DIRECTION_AUTO;
		uint32_t brk_flags = TextServer::BREAK_MANDATORY;
		bool draw_control_chars = false;
		String custom_word_separators;
		bool use_default_word_separators = true;
		bool use_custom_word_separators = false;

		mutable bool max_line_width_dirty = true;
		mutable bool max_line_height_dirty = true;
		mutable int max_line_width = 0;
		mutable int max_line_height = 0;
		mutable int total_visible_line_count = 0;
		int width = -1;

		int tab_size = 4;
		int gutter_count = 0;
		bool indent_wrapped_lines = false;

	public:
		void set_tab_size(int p_tab_size);
		int get_tab_size() const;
		void set_indent_wrapped_lines(bool p_enabled);
		bool is_indent_wrapped_lines() const;

		void set_font(const Ref<Font>& p_font);
		void set_font_size(int p_font_size);
		void set_direction_and_language(
			TextServer::Direction p_direction, const String& p_language);
		void set_draw_control_chars(bool p_enabled);

		int get_line_height() const;
		int get_line_width(int p_line, int p_wrap_index = -1) const;
		int get_max_width() const;
		int get_total_visible_line_count() const;

		void set_use_default_word_separators(bool p_enabled);
		bool is_default_word_separators_enabled() const;

		void set_use_custom_word_separators(bool p_enabled);
		bool is_custom_word_separators_enabled() const;

		void set_custom_word_separators(const String& p_separators);
		String get_enabled_word_separators() const;
		String get_custom_word_separators() const;
		String get_default_word_separators() const;

		void set_width(float p_width);
		float get_width() const;
		void set_brk_flags(uint32_t p_flags);
		uint32_t get_brk_flags() const;
		int get_line_wrap_amount(int p_line) const;

		const Vector<RID> get_accessibility_elements(int p_line);
		void update_accessibility(int p_line, RID p_root);

		void clear_accessibility()
		{
			for (int i = 0; i < text.size(); i++) {
				text.write[i].accessibility_text_root_element.clear();
			}
		}

		Vector<Vector2i> get_line_wrap_ranges(int p_line) const;
		const Ref<TextParagraph> get_line_data(int p_line) const;
		float get_indent_offset(int p_line, bool p_rtl) const;

		void set_hidden(int p_line, bool p_hidden);
		bool is_hidden(int p_line) const;
		void remove_range(int p_from_line, int p_to_line);

		int size() const { return text.size(); }

		void clear();

		void invalidate_cache(int p_line, bool p_text_changed = false);
		void invalidate_font();
		void invalidate_all();
		void invalidate_all_lines();

		_FORCE_INLINE_ const String& operator[](int p_line) const;
		_FORCE_INLINE_ const String& get_text_with_ime(int p_line) const;

		/* Gutters. */
		void add_gutter(int p_at);
		void remove_gutter(int p_gutter);
		void move_gutters(int p_from_line, int p_to_line);

		void set_line_gutter_text(int p_line, int p_gutter, const String& p_text)
		{
			text.write[p_line].gutters.write[p_gutter].second.first = p_text;
		}

		const String& get_line_gutter_text(int p_line, int p_gutter) const
		{
			return text[p_line].gutters[p_gutter].second.first;
		}

		void set_line_gutter_icon(int p_line, int p_gutter, const Ref<Texture2D>& p_icon)
		{
			text.write[p_line].gutters.write[p_gutter].first.second = p_icon;
		}

		const Ref<Texture2D>& get_line_gutter_icon(int p_line, int p_gutter) const
		{
			return text[p_line].gutters[p_gutter].first.second;
		}

		void set_line_gutter_item_color(int p_line, int p_gutter, const Color& p_color)
		{
			text.write[p_line].gutters.write[p_gutter].second.second = p_color;
		}

		const Color& get_line_gutter_item_color(int p_line, int p_gutter) const
		{
			return text[p_line].gutters[p_gutter].second.second;
		}

		void set_line_gutter_clickable(int p_line, int p_gutter, bool p_clickable)
		{
			text.write[p_line].gutters.write[p_gutter].first.first = p_clickable;
		}

		bool is_line_gutter_clickable(int p_line, int p_gutter) const
		{
			return text[p_line].gutters[p_gutter].first.first;
		}

		/* Line style. */
		void set_line_background_color(int p_line, const Color& p_color)
		{
			text.write[p_line].background_color = p_color;
		}

		const Color get_line_background_color(int p_line) const
		{
			return text[p_line].background_color;
		}
	};

	/* Text */
	Text text;
	RID text_ci;
	bool setting_text = false;

	enum AltInputMode
	{
		ALT_INPUT_NONE,
		ALT_INPUT_UNICODE,
		ALT_INPUT_OEM,
		ALT_INPUT_WIN,
	};

	AltInputMode alt_mode = ALT_INPUT_NONE;
	bool alt_start = false;
	bool alt_start_no_hold = false;
	uint32_t alt_code = 0;

	bool tab_input_mode = true;

	// Text properties.
	String ime_text = "";
	Point2 ime_selection;

	// Placeholder
	String placeholder_text = "";
	Ref<TextParagraph> placeholder_data_buf;
	int placeholder_line_height = -1;
	int placeholder_max_width = -1;

	Vector<String> placeholder_wrapped_rows;

	void _update_placeholder();
	bool _using_placeholder() const;

	/* Initialize to opposite first, so we get past the early-out in set_editable. */
	bool editable = false;

	TextDirection text_direction = TEXT_DIRECTION_AUTO;
	TextDirection input_direction = TEXT_DIRECTION_LTR;

	String language = "";

	TextServer::StructuredTextParser st_parser = TextServer::STRUCTURED_TEXT_DEFAULT;

	void _clear();
	void _update_caches(bool p_invalidate_all = false);

	void _close_ime_window();
	void _update_ime_window_position();
	void _update_ime_text();

	// User control.
	bool overtype_mode = false;
	bool context_menu_enabled = true;
	bool emoji_menu_enabled = true;
	bool backspace_deletes_composite_character_enabled = false;
	bool shortcut_keys_enabled = true;
	bool virtual_keyboard_enabled = true;
	bool virtual_keyboard_show_on_focus = true;
	bool middle_mouse_paste_enabled = true;
	bool empty_selection_clipboard_enabled = true;

	// Overridable actions.
	String cut_copy_line = "";

	// Context menu.
	PopupMenu* menu = nullptr;
	PopupMenu* menu_dir = nullptr;
	PopupMenu* menu_ctl = nullptr;

	Key _get_menu_action_accelerator(const String& p_action);
	void _generate_context_menu();

	/* Versioning */
	using Caret = FlatTuple<bool, int, int, int, int, int, Point2, bool, int, int, int>;

	enum TextOperationType
	{
		TEXT_OP_NONE,
		TEXT_OP_INSERT,
		TEXT_OP_REMOVE
	};

	using TextOperation = FlatTuple<Vector<Caret>, Vector<Caret>, TextOperationType, int, int, int, int, String, uint32_t, uint32_t, bool, bool>;

	bool undo_enabled = true;
	int undo_stack_max_size = 50;

	EditAction current_action = EditAction::ACTION_NONE;
	bool pending_action_end = false;
	bool in_action = false;

	int complex_operation_count = 0;
	bool next_operation_is_complex = false;

	TextOperation current_op;
	List<TextOperation> undo_stack;
	List<TextOperation>::Element* undo_stack_pos = nullptr;

	Timer* idle_detect = nullptr;

	uint32_t version = 0;
	uint32_t saved_version = 0;

	void _push_current_op();
	void _do_text_op(const TextOperation& p_op, bool p_reverse);
	void _clear_redo();

	/* Search */
	String search_text = "";
	uint32_t search_flags = 0;

	int _get_column_pos_of_word(const String& p_key, const String& p_search,
		uint32_t p_search_flags, int p_from_column) const;

	/* Mouse */
	int _get_char_pos_for_line(int p_px, int p_line, int p_wrap_index = 0) const;

	/* Caret. */
	// Vector containing all the carets, index '0' is the "main caret" and should never be removed.
	Vector<Caret> carets;

	bool setting_caret_line = false;
	bool caret_pos_dirty = false;
	void _set_caret_pos_dirty(bool p_dirty);

	int multicaret_edit_count = 0;
	bool multicaret_edit_merge_queued = false;
	HashSet<int> multicaret_edit_ignore_carets;

	CaretType caret_type = CaretType::CARET_TYPE_LINE;

	bool draw_caret = true;
	bool draw_caret_when_editable_disabled = false;

	bool caret_blink_enabled = false;
	Timer* caret_blink_timer = nullptr;

	bool move_caret_on_right_click = true;

	bool caret_mid_grapheme_enabled = false;

	bool multi_carets_enabled = true;

	bool drag_action = false;
	bool drag_caret_force_displayed = false;

	void _caret_changed(int p_caret = -1);
	void _emit_caret_changed();

	void _show_virtual_keyboard();
	void _reset_caret_blink_timer();
	void _toggle_draw_caret();

	int _get_column_x_offset_for_line(int p_char, int p_line, int p_column) const;
	bool _is_line_col_in_range(int p_line, int p_column, int p_from_line, int p_from_column,
		int p_to_line, int p_to_column, bool p_include_edges = true) const;

	void _offset_carets_after(int p_old_line, int p_old_column, int p_new_line, int p_new_column,
		bool p_include_selection_begin = true, bool p_include_selection_end = true);

	void _cancel_drag_and_drop_text();

	/* Selection. */
	SelectionMode selecting_mode = SelectionMode::SELECTION_MODE_NONE;

	bool selecting_enabled = true;
	bool deselect_on_focus_loss_enabled = true;
	bool drag_and_drop_selection_enabled = true;

	bool use_selected_font_color = false;

	bool selection_drag_attempt = false;
	bool dragging_selection = false;
	int drag_and_drop_origin_caret_index = -1;
	int drag_caret_index = -1;

	Timer* click_select_held = nullptr;
	uint64_t last_dblclk = 0;
	Vector2 last_dblclk_pos;

	bool touch_dragging_starting = false;
	bool touch_dragging_in_progress = false;
	bool touch_dragging_deaccel = false;
	Vector2 drag_accum;
	Vector2 drag_from;
	Vector2 drag_speed;
	Vector2 last_drag_accum;
	double time_since_motion = 0.0;
	bool pan_gesture_performed = false;

	enum SelectionHandleDragType
	{
		SELECTION_HANDLE_NONE,
		SELECTION_HANDLE_START,
		SELECTION_HANDLE_END,
	};

	SelectionHandleDragType selection_handle_drag_type = SELECTION_HANDLE_NONE;
	float selection_handle_radius;
	int dragging_caret_index = -1;
	Vector2 selection_handle_drag_offset;
	bool show_selection_handle = false;
	bool selection_handle_enabled = true;
	Vector<Point2i> _get_selection_handles_pos(int p_cursor) const;
	bool _is_first_column(int p_line, int p_column) const;
	void _draw_selection_handle(Vector2 p_pos) const;

	void _cancel_inertial_scroll();

	void _on_drag_or_mouse_motion_event(Vector2i p_event_position, bool p_is_left_click_or_drag);

	void _selection_changed(int p_caret = -1);
	void _click_selection_held();

	void _pre_shift_selection(int p_caret);

	bool _selection_contains(int p_caret, int p_line, int p_column, bool p_include_edges = true,
		bool p_only_selections = true) const;

	/* Line wrapping. */
	LineWrappingMode line_wrapping_mode = LineWrappingMode::LINE_WRAPPING_NONE;
	TextServer::AutowrapMode autowrap_mode = TextServer::AUTOWRAP_WORD_SMART;

	int wrap_at_column = 0;

	void _update_wrap_at_column(bool p_force = false);

	/* Viewport. */
	ScrollBar* h_scroll = nullptr;
	ScrollBar* v_scroll = nullptr;

	Vector2i content_size_cache;
	bool fit_content_height = false;
	bool fit_content_width = false;
	bool scroll_past_end_of_file_enabled = false;

	// Smooth scrolling.
	bool smooth_scroll_enabled = false;
	float target_v_scroll = 0.0;
	float v_scroll_speed = 80.0;

	// Scrolling.
	int first_visible_line = 0;
	int first_visible_line_wrap_ofs = 0;
	int first_visible_col = 0;

	bool scrolling = false;
	bool updating_scrolls = false;

	void _update_scrollbars();
	int _get_control_height() const;

	void _v_scroll_input();
	void _scroll_moved(double p_to_val);

	double _get_visible_lines_offset() const;
	double _get_v_scroll_offset() const;

	void _scroll_up(real_t p_delta, bool p_animate);
	void _scroll_down(real_t p_delta, bool p_animate);

	void _scroll_lines_up();
	void _scroll_lines_down();

	void _adjust_viewport_to_caret_horizontally(int p_caret = 0, bool p_maximize_selection = true);

	// Minimap.
	bool draw_minimap = false;

	int minimap_width = 80;
	Point2 minimap_char_size = Point2(1, 2);
	int minimap_line_spacing = 1;

	// Minimap scroll.
	bool minimap_clicked = false;
	bool hovering_minimap = false;
	bool dragging_minimap = false;
	bool can_drag_minimap = false;

	double minimap_scroll_ratio = 0.0;
	double minimap_scroll_click_pos = 0.0;

	void _update_minimap_hover();
	void _update_minimap_click();
	void _update_minimap_drag();

	/* Gutters. */
	Vector<GutterInfo> gutters;
	int gutters_width = 0;
	int gutter_padding = 0;
	Vector2i hovered_gutter = Vector2i(-1, -1); // X = gutter index, Y = row.

	void _update_gutter_width();
	Vector2i _get_hovered_gutter(const Point2& p_mouse_pos) const;

	/* Syntax highlighting. */
	Ref<CodeHighlighter> syntax_highlighter;
	HashMap<int, Vector<Pair<int64_t, Color>>> syntax_highlighting_cache;

	Vector<Pair<int64_t, Color>> _get_line_syntax_highlighting(int p_line);
	void _clear_syntax_highlighting_cache();
	void _syntax_highlighter_changed();

	/* Code editing features (composed). */
	enum MainGutterType
	{
		MAIN_GUTTER_BREAKPOINT = 0x01,
		MAIN_GUTTER_BOOKMARK = 0x02,
		MAIN_GUTTER_EXECUTING = 0x04
	};

	enum DelimiterType
	{
		TYPE_STRING,
		TYPE_COMMENT,
	};

	using BracePair = Pair<String, String>;

	using Delimiter = Pair<Pair<DelimiterType, bool>, Pair<String, String>>;

	/* Indent management */
	int indent_size = 4;
	String indent_text = "\t";
	bool auto_indent = false;
	HashSet<char32_t> auto_indent_prefixes;
	bool indent_using_spaces = false;

	/* Auto brace completion */
	bool auto_brace_completion_enabled = false;
	Vector<BracePair> auto_brace_completion_pairs;

	/* Main Gutter */
	int main_gutter = -1;
	HashMap<int, bool> breakpointed_lines;
	HashMap<int, bool> bookmarked_lines;
	HashMap<int, bool> executing_lines;
	bool draw_breakpoints = false;
	bool draw_bookmarks = false;
	bool draw_executing_lines = false;

	/* Line numbers */
	int line_number_gutter = -1;
	int line_number_digits = 1;
	int line_numbers_min_digits = 3;
	String line_number_padding = " ";
	HashMap<int, RID> line_number_text_cache;

	/* Fold Gutter */
	int fold_gutter = -1;
	bool draw_fold_gutter = false;

	/* Line Folding */
	bool line_folding_enabled = false;
	String code_region_start_string;
	String code_region_end_string;
	String code_region_start_tag = "region";
	String code_region_end_tag = "endregion";

	/* Delimiters */
	bool setting_delimiters = false;
	Vector<Delimiter> delimiters;
	Vector<RBMap<int, int>> delimiter_cache;

	/* Code Hint */
	String code_hint = "";
	bool code_hint_draw_below = true;
	int code_hint_xpos = -0xFFFF;

	/* Code Completion */
	bool code_completion_enabled = false;
	bool code_completion_forced = false;
	Vector2 completion_touch_drag_accum;
	bool code_completion_active = false;
	bool is_code_completion_scroll_hovered = false;
	bool is_code_completion_scroll_pressed = false;
	bool is_code_completion_drag_started = false;
	Vector<RID> code_completion_ac_items;
	RID code_completion_ac_scroll_element;
	RID code_completion_ac_root_element;
	int code_completion_line_ofs = 0;
	int code_completion_current_selected = 0;
	int code_completion_force_item_center = -1;
	int code_completion_longest_line = 0;
	Rect2i code_completion_rect;
	Rect2i code_completion_scroll_rect;
	float code_completion_pan_offset = 0.0f;
	HashSet<char32_t> code_completion_prefixes;
	String code_completion_base;
	String code_completion_line;
	int code_completion_caret_line = 0;
	int code_completion_caret_column = 0;

	/* Line length guidelines */
	Vector<int> line_length_guideline_columns;

	/* Symbol lookup */
	bool symbol_lookup_on_click_enabled = false;
	Point2i symbol_lookup_pos;
	String symbol_lookup_new_word;
	String symbol_lookup_word;

	/* Symbol tooltip */
	bool symbol_tooltip_on_hover_enabled = false;
	Point2i symbol_tooltip_pos;
	String symbol_tooltip_word;
	Timer* symbol_tooltip_timer = nullptr;

	/* Callbacks */
	int lines_edited_changed = 0;
	int lines_edited_from = -1;
	int lines_edited_to = -1;

	bool code_mode = false;

	int _calculate_spaces_till_next_left_indent(int p_column) const;
	int _calculate_spaces_till_next_right_indent(int p_column) const;
	int _get_auto_brace_pair_open_at_pos(int p_line, int p_col);
	int _get_auto_brace_pair_close_at_pos(int p_line, int p_col);

	_FORCE_INLINE_ bool _is_bookmark_only() const
	{
		return draw_bookmarks && !draw_executing_lines && !draw_breakpoints;
	}

	void _ensure_code_gutters();
	void _update_draw_main_gutter();
	void _main_gutter_draw_callback(int p_line, int p_gutter, const Rect2& p_region);
	void _clear_line_number_text_cache();
	void _update_line_number_gutter_width();
	void _line_number_draw_callback(int p_line, int p_gutter, const Rect2& p_region);
	void _fold_gutter_draw_callback(int p_line, int p_gutter, Rect2 p_region);
	void _gutter_clicked(int p_line, int p_gutter);
	void _update_gutter_indexes();
	void _update_code_region_tags();
	bool _fold_line(int p_line);
	bool _unfold_line(int p_line);

	void _update_delimiter_cache(int p_from_line = 0, int p_to_line = -1);
	int _is_in_delimiter(int p_line, int p_column, DelimiterType p_type) const;
	void _add_delimiter(
		const String& p_start_key, const String& p_end_key, bool p_line_only, DelimiterType p_type);
	void _remove_delimiter(const String& p_start_key, DelimiterType p_type);
	bool _has_delimiter(const String& p_start_key, DelimiterType p_type) const;
	void _set_delimiters(const Vector<String>& p_delimiters, DelimiterType p_type);
	void _clear_delimiters(DelimiterType p_type);
	Vector<String> _get_delimiters(DelimiterType p_type) const;

	void _update_scroll_selected_line(float p_mouse_y);
	void _filter_code_completion_candidates_impl();
	void _on_symbol_tooltip_timer_timeout();

	void _code_lines_edited_from(int p_from_line, int p_to_line);
	void _code_text_set();
	void _code_line_col_changed();
	void _code_text_changed();

	/* Visual. */
		float tc_base_scale = 1.0;

		/* Search */
		Color tc_search_result_color = Color(1, 1, 1);
		Color tc_search_result_border_color = Color(1, 1, 1);

		/* Caret */
		int tc_caret_width = 1;
		Color tc_caret_color = Color(1, 1, 1);
		Color tc_caret_background_color = Color(0, 0, 0);

		/* Selection */
		Color tc_font_selected_color = Color(0, 0, 0, 0);
		Color tc_selection_color = Color(1, 1, 1);

		/* Other visuals */
		Ref<StyleBox> tc_style_normal;
		Ref<StyleBox> tc_style_focus;
		Ref<StyleBox> tc_style_readonly;

		Ref<Texture2D> tc_tab_icon;
		Ref<Texture2D> tc_space_icon;

		Ref<Font> tc_font;
		int tc_font_size = 16;
		Color tc_font_color = Color(1, 1, 1);
		Color tc_font_readonly_color = Color(1, 1, 1);
		Color tc_font_placeholder_color = Color(1, 1, 1, 0.6);

		int tc_outline_size = 0;
		Color tc_outline_color = Color(1, 1, 1);

		int tc_line_spacing = 1;
		int tc_wrap_offset = 10;

		Color tc_current_line_color = Color(1, 1, 1);
		Color tc_word_highlighted_color = Color(1, 1, 1);

		/* Code mode gutters */
		Color tc_code_folding_color = Color(1, 1, 1);
		Color tc_folded_code_region_color = Color(1, 1, 1);
		Ref<Texture2D> tc_can_fold_icon;
		Ref<Texture2D> tc_folded_icon;
		Ref<Texture2D> tc_can_fold_code_region_icon;
		Ref<Texture2D> tc_folded_code_region_icon;
		Ref<Texture2D> tc_folded_eol_icon;
		Ref<Texture2D> tc_completion_color_bg;

		Color tc_breakpoint_color = Color(1, 1, 1);
		Ref<Texture2D> tc_breakpoint_icon;

		Color tc_bookmark_color = Color(1, 1, 1);
		Ref<Texture2D> tc_bookmark_icon;

		Color tc_executing_line_color = Color(1, 1, 1);
		Ref<Texture2D> tc_executing_line_icon;

		Color tc_line_number_color = Color(1, 1, 1);

		/* Code Completion */
		Ref<StyleBox> tc_code_completion_style;
		int tc_code_completion_icon_separation = 0;

		int tc_code_completion_max_width = 0;
		int tc_code_completion_max_lines = 7;
		int tc_code_completion_scroll_width = 0;
		Color tc_code_completion_scroll_color = Color(0, 0, 0, 0);
		Color tc_code_completion_scroll_hovered_color = Color(0, 0, 0, 0);
		Color tc_code_completion_background_color = Color(0, 0, 0, 0);
		Color tc_code_completion_selected_color = Color(0, 0, 0, 0);
		Color tc_code_completion_existing_color = Color(0, 0, 0, 0);

		/* Code hint */
		Ref<StyleBox> tc_code_hint_style;
		Color tc_code_hint_color;

		/* Line length guideline & brace mismatch */
		Color tc_line_length_guideline_color;
		Color tc_brace_mismatch_color;

#ifndef DISABLE_DEPRECATED
		Color tc_background_color = Color(1, 1, 1);
#endif // DISABLE_DEPRECATED

	bool window_has_focus = true;
	bool first_draw = true;

	bool highlight_current_line = false;
	bool highlight_all_occurrences = false;
	bool draw_control_chars = false;
	bool draw_tabs = false;
	bool draw_spaces = false;

	// FIXME: Helper method to draw unfilled rects, should be moved to Renderer.
	void _draw_rect_unfilled(RID p_canvas_item, const Rect2& p_rect, const Color& p_color,
		real_t p_width = -1.0, bool p_antialiased = false) const;

	/* Theme. */
	Ref<StyleBox> _get_current_stylebox() const;

	/*** Super internal Core API. Everything builds on it. ***/
	bool text_changed_dirty = false;
	void _text_changed();
	void _emit_text_changed();

	void _base_insert_text(
		int p_line, int p_char, const String& p_text, int& r_end_line, int& r_end_column);
	String _base_get_text(int p_from_line, int p_from_column, int p_to_line, int p_to_column) const;
	void _base_remove_text(int p_from_line, int p_from_column, int p_to_line, int p_to_column);

	/* Input actions. */
	void _swap_current_input_direction();
	void _move_caret_left(bool p_select, bool p_move_by_word = false);
	void _move_caret_right(bool p_select, bool p_move_by_word = false);
	void _move_caret_up(bool p_select);
	void _move_caret_down(bool p_select);
	void _move_caret_to_line_start(bool p_select);
	void _move_caret_to_line_end(bool p_select);
	void _move_caret_page_up(bool p_select);
	void _move_caret_page_down(bool p_select);
	void _move_caret_document_start(bool p_select);
	void _move_caret_document_end(bool p_select);
	bool _clear_carets_and_selection();

protected:

#ifndef DISABLE_DEPRECATED
	void _set_selection_mode_bind_compat_86978(
		SelectionMode p_mode, int p_line = -1, int p_column = -1, int p_caret = 0);
	Point2i _get_line_column_at_pos_bind_compat_100913(
		const Point2i& p_pos, bool p_allow_out_of_bounds = true) const;
	static void _bind_compatibility_methods();
#endif // DISABLE_DEPRECATED

	void _draw_guidelines();

	virtual void _update_theme_item_cache() override;

	virtual String _get_accessibility_name() const override;

	// Brace matching.

	bool highlight_matching_braces_enabled = false;

	// Line hiding.
	bool hiding_enabled = false;

	void _set_hiding_enabled(bool p_enabled);
	bool _is_hiding_enabled() const;

	void _set_line_as_hidden(int p_line, bool p_hidden);
	bool _is_line_hidden(int p_line) const;

	void _unhide_all_lines();
	void _unhide_carets();

	int _get_wrapped_indent_level(int p_line, int& r_first_wrap) const;
	float _get_wrap_indent_offset(int p_line, int p_wrap_index, bool p_rtl) const;

	// Symbol lookup.
	String lookup_symbol_word;
	void _set_symbol_lookup_word(const String& p_symbol);

	/* Text manipulation */
	void _copy_internal(int p_caret);

public:
	/* General overrides. */
	virtual Size2 get_minimum_size() const override;
	virtual bool is_text_field() const override;
	virtual CursorShape get_cursor_shape(const Point2& p_pos = Point2i()) const override;

	/* Text */
	// Text properties.
	RID get_text_canvas_item() const;

	bool has_ime_text() const;
	void cancel_ime();

	void set_editable(bool p_editable);
	bool is_editable() const;

	void set_text_direction(TextDirection p_text_direction);
	TextDirection get_text_direction() const;

	void set_language(const String& p_language);
	String get_language() const;

	void set_structured_text_bidi_override(TextServer::StructuredTextParser p_parser);
	TextServer::StructuredTextParser get_structured_text_bidi_override() const;

	void set_tab_size(const int p_size);
	int get_tab_size() const;

	void set_indent_wrapped_lines(bool p_enabled);
	bool is_indent_wrapped_lines() const;

	void set_tab_input_mode(bool p_enabled);
	bool get_tab_input_mode() const;

	// User controls
	void set_overtype_mode_enabled(bool p_enabled);
	bool is_overtype_mode_enabled() const;

	void set_context_menu_enabled(bool p_enabled);
	bool is_context_menu_enabled() const;

	void show_emoji_and_symbol_picker();

	void set_emoji_menu_enabled(bool p_enabled);
	bool is_emoji_menu_enabled() const;

	void set_backspace_deletes_composite_character_enabled(bool p_enabled);
	bool is_backspace_deletes_composite_character_enabled() const;

	void set_shortcut_keys_enabled(bool p_enabled);
	bool is_shortcut_keys_enabled() const;

	void set_virtual_keyboard_enabled(bool p_enabled);
	bool is_virtual_keyboard_enabled() const;

	void set_virtual_keyboard_show_on_focus(bool p_show_on_focus);
	bool get_virtual_keyboard_show_on_focus() const;

	void set_middle_mouse_paste_enabled(bool p_enabled);
	bool is_middle_mouse_paste_enabled() const;

	void set_empty_selection_clipboard_enabled(bool p_enabled);
	bool is_empty_selection_clipboard_enabled() const;

	// Text manipulation
	void clear();

	void _set_text(const String& p_text, bool p_emit_signal = false);
	void set_text(const String& p_text);
	String get_text() const;

	int get_line_count() const;

	void set_placeholder(const String& p_text);
	String get_placeholder() const;

	String get_line(int p_line) const;
	String get_line_with_ime(int p_line) const;

	int get_line_width(int p_line, int p_wrap_index = -1) const;
	int get_line_height() const;

	int get_indent_level(int p_line) const;
	int get_first_non_whitespace_column(int p_line) const;

	void remove_line_at(int p_line, bool p_move_carets_down = true);

	int get_last_unhidden_line() const;
	int get_next_visible_line_offset_from(int p_line_from, int p_visible_amount) const;
	Point2i get_next_visible_line_index_offset_from(
		int p_line_from, int p_wrap_index_from, int p_visible_amount) const;

	// Overridable actions
	void copy(int p_caret = -1);

	// Context menu.
	PopupMenu* get_menu() const;
	bool is_menu_visible() const;
	void menu_option(int p_option);

	/* Versioning */
	void start_action(EditAction p_action);
	void end_action();
	EditAction get_current_action() const;

	void begin_complex_operation();
	void end_complex_operation();

	bool has_undo() const;
	bool has_redo() const;
	void undo();
	void redo();
	void clear_undo_history();

	bool is_insert_text_operation() const;

	void tag_saved_version();

	uint32_t get_version() const;
	uint32_t get_saved_version() const;

	/* Search */
	void set_search_text(const String& p_search_text);
	void set_search_flags(uint32_t p_flags);

	Point2i search(
		const String& p_key, uint32_t p_search_flags, int p_from_line, int p_from_column) const;

	/* Mouse */
	Point2 get_local_mouse_pos() const;

	String get_word_at_pos(const Vector2& p_pos) const;
	String get_word(int p_line, int p_column) const;

	Point2i get_line_column_at_pos(
		const Point2i& p_pos, bool p_clamp_line = true, bool p_clamp_column = true) const;
	Point2i get_pos_at_line_column(int p_line, int p_column) const;
	Rect2i get_rect_at_line_column(int p_line, int p_column) const;
	int get_line_start_margin() const;

	int get_minimap_line_at_pos(const Point2i& p_pos) const;

	bool is_dragging_cursor() const;
	bool is_mouse_over_selection(bool p_edges = true, int p_caret = -1) const;

	/* Caret */
	void set_caret_type(CaretType p_type);
	CaretType get_caret_type() const;

	bool is_caret_blink_enabled() const;

	float get_caret_blink_interval() const;

	void set_draw_caret_when_editable_disabled(bool p_enable);
	bool is_drawing_caret_when_editable_disabled() const;

	void set_move_caret_on_right_click_enabled(bool p_enabled);
	bool is_move_caret_on_right_click_enabled() const;

	void set_caret_mid_grapheme_enabled(bool p_enabled);
	bool is_caret_mid_grapheme_enabled() const;

	void set_multiple_carets_enabled(bool p_enabled);
	bool is_multiple_carets_enabled() const;

	int add_caret(int p_line, int p_column);
	void remove_caret(int p_caret);
	void remove_drag_caret();
	void remove_secondary_carets();
	int get_caret_count() const;
	void add_caret_at_carets(bool p_below);

	Vector<int> get_sorted_carets(bool p_include_ignored_carets = false) const;
	void collapse_carets(int p_from_line, int p_from_column, int p_to_line, int p_to_column,
		bool p_inclusive = false);

	void merge_overlapping_carets();
	void begin_multicaret_edit();
	void end_multicaret_edit();
	bool is_in_mulitcaret_edit() const;
	bool multicaret_edit_ignore_caret(int p_caret) const;

	bool is_caret_visible(int p_caret = 0) const;
	Point2 get_caret_draw_pos(int p_caret = 0) const;

	void set_caret_line(int p_line, bool p_adjust_viewport = true, bool p_can_be_hidden = true,
		int p_wrap_index = 0, int p_caret = 0);
	int get_caret_line(int p_caret = 0) const;

	void set_caret_column(int p_column, bool p_adjust_viewport = true, int p_caret = 0);
	int get_caret_column(int p_caret = 0) const;
	int get_next_composite_character_column(int p_line, int p_column) const;
	int get_previous_composite_character_column(int p_line, int p_column) const;

	int get_caret_wrap_index(int p_caret = 0) const;

	String get_word_under_caret(int p_caret = -1) const;

	/* Selection. */
	void set_selecting_enabled(bool p_enabled);
	bool is_selecting_enabled() const;

	void set_deselect_on_focus_loss_enabled(bool p_enabled);
	bool is_deselect_on_focus_loss_enabled() const;

	void set_drag_and_drop_selection_enabled(bool p_enabled);
	bool is_drag_and_drop_selection_enabled() const;

	void set_selection_mode(SelectionMode p_mode);
	SelectionMode get_selection_mode() const;

	void select_all();
	void select_word_under_caret(int p_caret = -1);
	void add_selection_for_next_occurrence();
	void skip_selection_for_next_occurrence();
	void select(int p_origin_line, int p_origin_column, int p_caret_line, int p_caret_column,
		int p_caret = 0);

	bool has_selection(int p_caret = -1) const;

	String get_selected_text(int p_caret = -1);
	int get_selection_at_line_column(
		int p_line, int p_column, bool p_include_edges = true, bool p_only_selections = true) const;
	Vector<Point2i> get_line_ranges_from_carets(
		bool p_only_selections = false, bool p_merge_adjacent = true) const;

	void set_selection_origin_line(
		int p_line, bool p_can_be_hidden = true, int p_wrap_index = -1, int p_caret = 0);
	void set_selection_origin_column(int p_column, int p_caret = 0);
	int get_selection_origin_line(int p_caret = 0) const;
	int get_selection_origin_column(int p_caret = 0) const;

	int get_selection_from_line(int p_caret = 0) const;
	int get_selection_from_column(int p_caret = 0) const;
	int get_selection_to_line(int p_caret = 0) const;
	int get_selection_to_column(int p_caret = 0) const;

	bool is_caret_after_selection_origin(int p_caret = 0) const;

	void deselect(int p_caret = -1);

	void set_selection_handle_enabled(bool p_enabled);
	bool is_selection_handle_enabled() const;

	/* Line wrapping. */
	void set_line_wrapping_mode(LineWrappingMode p_wrapping_mode);
	LineWrappingMode get_line_wrapping_mode() const;

	void set_autowrap_mode(TextServer::AutowrapMode p_mode);
	TextServer::AutowrapMode get_autowrap_mode() const;

	bool is_line_wrapped(int p_line) const;
	int get_line_wrap_count(int p_line) const;
	int get_line_wrap_index_at_column(int p_line, int p_column) const;

	Vector<String> get_line_wrapped_text(int p_line) const;

	/* Viewport. */
	// Scrolling.
	void set_smooth_scroll_enabled(bool p_enabled);
	bool is_smooth_scroll_enabled() const;

	void set_scroll_past_end_of_file_enabled(bool p_enabled);
	bool is_scroll_past_end_of_file_enabled() const;

	ScrollBar* get_v_scroll_bar() const;
	ScrollBar* get_h_scroll_bar() const;

	void set_v_scroll(double p_scroll);
	double get_v_scroll() const;

	void set_h_scroll(int p_scroll);
	int get_h_scroll() const;

	void set_v_scroll_speed(float p_speed);
	float get_v_scroll_speed() const;

	void set_fit_content_height_enabled(bool p_enabled);
	bool is_fit_content_height_enabled() const;

	void set_fit_content_width_enabled(bool p_enabled);
	bool is_fit_content_width_enabled() const;

	double get_scroll_pos_for_line(int p_line, int p_wrap_index = 0) const;

	// Visible lines.
	void set_line_as_first_visible(int p_line, int p_wrap_index = 0);
	int get_first_visible_line() const;

	void set_line_as_center_visible(int p_line, int p_wrap_index = 0);

	void set_line_as_last_visible(int p_line, int p_wrap_index = 0);
	int get_last_full_visible_line() const;
	int get_last_full_visible_line_wrap_index() const;

	int get_visible_line_count() const;
	int get_visible_line_count_in_range(int p_from, int p_to) const;
	int get_total_visible_line_count() const;

	// Auto Adjust
	bool is_line_in_viewport(int p_line) const;
	void adjust_viewport_to_caret(int p_caret = 0);
	void center_viewport_to_caret(int p_caret = 0);

	// Minimap
	void set_draw_minimap(bool p_enabled);
	bool is_drawing_minimap() const;

	void set_minimap_width(int p_minimap_width);
	int get_minimap_width() const;

	int get_minimap_visible_lines() const;

	/* Gutters. */
	void add_gutter(int p_at = -1);
	void remove_gutter(int p_gutter);
	int get_gutter_count() const;

	Vector2i get_hovered_gutter() const { return hovered_gutter; }

	void set_gutter_name(int p_gutter, const String& p_name);
	String get_gutter_name(int p_gutter) const;

	void set_gutter_type(int p_gutter, GutterType p_type);
	GutterType get_gutter_type(int p_gutter) const;

	void set_gutter_width(int p_gutter, int p_width);
	int get_gutter_width(int p_gutter) const;
	int get_total_gutter_width() const;

	void set_gutter_draw(int p_gutter, bool p_draw);
	bool is_gutter_drawn(int p_gutter) const;

	void set_gutter_clickable(int p_gutter, bool p_clickable);
	bool is_gutter_clickable(int p_gutter) const;

	void set_gutter_overwritable(int p_gutter, bool p_overwritable);
	bool is_gutter_overwritable(int p_gutter) const;

	void merge_gutters(int p_from_line, int p_to_line);

	void set_line_gutter_text(int p_line, int p_gutter, const String& p_text);
	String get_line_gutter_text(int p_line, int p_gutter) const;

	void set_line_gutter_icon(int p_line, int p_gutter, const Ref<Texture2D>& p_icon);
	Ref<Texture2D> get_line_gutter_icon(int p_line, int p_gutter) const;

	void set_line_gutter_item_color(int p_line, int p_gutter, const Color& p_color);
	Color get_line_gutter_item_color(int p_line, int p_gutter) const;

	void set_line_gutter_clickable(int p_line, int p_gutter, bool p_clickable);
	bool is_line_gutter_clickable(int p_line, int p_gutter) const;

	// Line style
	void set_line_background_color(int p_line, const Color& p_color);
	Color get_line_background_color(int p_line) const;

	/* Syntax Highlighting. */
	void set_syntax_highlighter(Ref<CodeHighlighter> p_syntax_highlighter);
	Ref<CodeHighlighter> get_syntax_highlighter() const;

	/* Code Mode & Code Features. */
	void set_code_mode(bool p_enabled);
	bool is_code_mode() const { return code_mode; }

	// Indent management
	void set_indent_size(const int p_size);
	int get_indent_size() const;

	void set_indent_using_spaces(const bool p_use_spaces);
	bool is_indent_using_spaces() const;

	void set_auto_indent_enabled(bool p_enabled);
	bool is_auto_indent_enabled() const;

	void set_auto_indent_prefixes(const Vector<String>& p_prefixes);
	Vector<String> get_auto_indent_prefixes() const;

	// Auto brace completion
	void set_auto_brace_completion_enabled(bool p_enabled);
	bool is_auto_brace_completion_enabled() const;

	void set_highlight_matching_braces_enabled(bool p_enabled);
	bool is_highlight_matching_braces_enabled() const;

	void add_auto_brace_completion_pair(const String& p_open_key, const String& p_close_key);

	bool has_auto_brace_completion_open_key(const String& p_open_key) const;
	bool has_auto_brace_completion_close_key(const String& p_close_key) const;

	String get_auto_brace_completion_close_key(const String& p_open_key) const;

	// Main Gutter
	void set_draw_breakpoints_gutter(bool p_draw);
	bool is_drawing_breakpoints_gutter() const;

	void set_draw_bookmarks_gutter(bool p_draw);
	bool is_drawing_bookmarks_gutter() const;

	void set_draw_executing_lines_gutter(bool p_draw);
	bool is_drawing_executing_lines_gutter() const;

	void set_line_as_breakpoint(int p_line, bool p_breakpointed);
	bool is_line_breakpointed(int p_line) const;
	void clear_breakpointed_lines();
	PackedInt32Array get_breakpointed_lines() const;

	void set_line_as_bookmarked(int p_line, bool p_bookmarked);
	bool is_line_bookmarked(int p_line) const;
	void clear_bookmarked_lines();
	PackedInt32Array get_bookmarked_lines() const;

	void set_line_as_executing(int p_line, bool p_executing);
	bool is_line_executing(int p_line) const;
	void clear_executing_lines();
	PackedInt32Array get_executing_lines() const;

	// Line numbers
	void set_draw_line_numbers(bool p_draw);
	bool is_draw_line_numbers_enabled() const;
	void set_line_numbers_zero_padded(bool p_zero_padded);
	bool is_line_numbers_zero_padded() const;
	void set_line_numbers_min_digits(int p_count);
	int get_line_numbers_min_digits() const;

	// Fold gutter
	void set_draw_fold_gutter(bool p_draw);
	bool is_drawing_fold_gutter() const;

	// Line Folding
	void set_line_folding_enabled(bool p_enabled);
	bool is_line_folding_enabled() const;

	bool can_fold_line(int p_line) const;

	void fold_line(int p_line);
	void unfold_line(int p_line);
	void fold_all_lines();
	void unfold_all_lines();
	void toggle_foldable_line(int p_line);
	void toggle_foldable_lines_at_carets();

	int get_folded_line_header(int p_line) const;
	bool is_line_folded(int p_line) const;
	Vector<int> get_folded_lines_bind() const;
	PackedInt32Array get_folded_lines() const;

	// Code region
	void create_code_region();
	String get_code_region_start_tag() const;
	String get_code_region_end_tag() const;
	void set_code_region_tags(const String& p_start = "region", const String& p_end = "endregion");
	bool is_line_code_region_start(int p_line) const;
	bool is_line_code_region_end(int p_line) const;

	// Delimiters
	void add_string_delimiter(
		const String& p_start_key, const String& p_end_key, bool p_line_only = false);
	void remove_string_delimiter(const String& p_start_key);
	bool has_string_delimiter(const String& p_start_key) const;

	void set_string_delimiters(const Vector<String>& p_string_delimiters);
	void clear_string_delimiters();
	Vector<String> get_string_delimiters() const;

	int is_in_string(int p_line, int p_column = -1) const;

	void add_comment_delimiter(
		const String& p_start_key, const String& p_end_key, bool p_line_only = false);
	void remove_comment_delimiter(const String& p_start_key);
	bool has_comment_delimiter(const String& p_start_key) const;

	void set_comment_delimiters(const Vector<String>& p_comment_delimiters);
	void clear_comment_delimiters();
	Vector<String> get_comment_delimiters() const;

	int is_in_comment(int p_line, int p_column = -1) const;

	String get_delimiter_start_key(int p_delimiter_idx) const;
	String get_delimiter_end_key(int p_delimiter_idx) const;

	Point2 get_delimiter_start_position(int p_line, int p_column) const;
	Point2 get_delimiter_end_position(int p_line, int p_column) const;

	// Code hint
	void set_code_hint(const String& p_hint);
	void set_code_hint_draw_below(bool p_below);

	// Code Completion
	void set_code_completion_enabled(bool p_enable);
	bool is_code_completion_enabled() const;

	void set_code_completion_prefixes(const Vector<String>& p_prefixes);
	Vector<String> get_code_completion_prefixes() const;

	String get_text_for_code_completion() const;

	void request_code_completion(bool p_force = false);
	void update_code_completion_options(bool p_forced = false);

	int get_code_completion_selected_index() const;
	void set_code_completion_selected_index(int p_index);

	void confirm_code_completion(bool p_replace = false);
	void cancel_code_completion();

	// Line length guidelines
	void set_line_length_guidelines(Vector<int> p_guideline_columns);
	Vector<int> get_line_length_guidelines() const;

	// Symbol lookup
	void set_symbol_lookup_on_click_enabled(bool p_enabled);
	bool is_symbol_lookup_on_click_enabled() const;

	String get_text_for_symbol_lookup() const;
	String get_text_with_cursor_char(int p_line, int p_column) const;
	String get_lookup_word(int p_line, int p_column) const;

	void set_symbol_lookup_word_as_valid(bool p_valid);

	// Symbol tooltip
	void set_symbol_tooltip_on_hover_enabled(bool p_enabled);
	bool is_symbol_tooltip_on_hover_enabled() const;

	/* Visual. */
	void set_highlight_current_line(bool p_enabled);
	bool is_highlight_current_line_enabled() const;

	void set_highlight_all_occurrences(bool p_enabled);
	bool is_highlight_all_occurrences_enabled() const;

	void set_draw_control_chars(bool p_enabled);
	bool get_draw_control_chars() const;

	void set_draw_tabs(bool p_enabled);
	bool is_drawing_tabs() const;

	void set_draw_spaces(bool p_enabled);
	bool is_drawing_spaces() const;

	Color get_font_color() const;

	/* Behavior */

	String get_default_word_separators() const;

	void set_use_default_word_separators(bool p_enabled);
	bool is_default_word_separators_enabled() const;

	void set_custom_word_separators(const String& p_separators);
	void set_use_custom_word_separators(bool p_enabled);
	bool is_custom_word_separators_enabled() const;

	String get_custom_word_separators() const;

	/* Deprecated. */
#ifndef DISABLE_DEPRECATED
	Vector<int> get_caret_index_edit_order();
	void adjust_carets_after_edit(
		int p_caret, int p_from_line, int p_from_col, int p_to_line, int p_to_col);

	int get_selection_line(int p_caret = 0) const;
	int get_selection_column(int p_caret = 0) const;
#endif

	TextEdit(const String& p_placeholder = String());
	template <typename T, typename = std::enable_if_t<std::is_same_v<T, bool>>>
	explicit TextEdit(T p_code_mode) : TextEdit(String())
	{
		if (p_code_mode) {
			set_code_mode(true);
		}
	}
	~TextEdit();
};

class LineEdit;
class Popup;
class PopupMenu;
class ScrollBar;
class Slider;
class TextEdit;
class Timer;
class Tree;

class TreeItem
{
public:
	enum TreeCellMode
	{
		CELL_MODE_STRING,
		CELL_MODE_CHECK,
		CELL_MODE_RANGE,
		CELL_MODE_ICON,
		CELL_MODE_CUSTOM,
	};

private:
	friend class Tree;

	struct Cell
	{
		mutable RID accessibility_cell_element;
		TreeCellMode mode = TreeItem::CELL_MODE_STRING;

		Ref<Texture2D> icon;
		Ref<Texture2D> icon_overlay;
		Rect2i icon_region;
		String text;
		String xl_text;
		Node::AutoTranslateMode auto_translate_mode = Node::AUTO_TRANSLATE_MODE_INHERIT;
		String description;
		bool edit_multiline = false;
		String suffix;
		Ref<TextParagraph> text_buf;
		String language;
		TextServer::StructuredTextParser st_parser = TextServer::STRUCTURED_TEXT_DEFAULT;
		Control::TextDirection text_direction = Control::TEXT_DIRECTION_INHERITED;
		TextServer::AutowrapMode autowrap_mode = TextServer::AUTOWRAP_OFF;
		uint32_t autowrap_trim_flags =
			TextServer::BREAK_TRIM_START_EDGE_SPACES | TextServer::BREAK_TRIM_END_EDGE_SPACES;
		bool dirty = true;
		double min = 0.0;
		double max = 100.0;
		double step = 1.0;
		double val = 0.0;
		int icon_max_w = 0;
		bool expr = false;
		bool checked = false;
		bool indeterminate = false;
		bool editable = false;
		bool selected = false;
		bool selectable = true;
		bool custom_color = false;
		Color color;
		bool custom_bg_color = false;
		bool custom_bg_outline = false;
		Color bg_color;
		bool custom_button = false;
		bool expand_right = false;
		Color icon_color = Color(1, 1, 1);
		Ref<StyleBox> custom_stylebox;

		Rect2 focus_rect;
		Size2i cached_minimum_size;
		bool cached_minimum_size_dirty = true;

		HorizontalAlignment text_alignment = HORIZONTAL_ALIGNMENT_LEFT;

		String tooltip;

		using Button = FlatTuple<RID, int, bool, Ref<Texture2D>, Color, String, String>;

		Vector<Button> buttons;

		Ref<Font> custom_font;
		int custom_font_size = -1;

		Cell()
		{
			text_buf.instantiate();
			text_buf->set_text_overrun_behavior(TextServer::OVERRUN_TRIM_ELLIPSIS);
		}

		Size2 get_icon_size() const;
		void draw_icon(const RID& p_where, const Point2& p_pos, const Size2& p_size = Size2(),
			const Rect2i& p_region = Rect2i(), const Color& p_color = Color()) const;
	};

	mutable RID accessibility_row_element;
	mutable bool accessibility_row_dirty = true;

	Vector<Cell> cells;

	Rect2 focus_rect;
	bool collapsed = false; // Won't show children.
	bool visible = true;
	bool parent_visible_in_tree = true;
	bool disable_folding = false;
	bool accepts_children = true;
	int custom_min_height = 0;

	TreeItem* parent = nullptr; // Parent item.
	TreeItem* prev = nullptr;	// Previous in list.
	TreeItem* next = nullptr;	// Next in list.
	TreeItem* first_child = nullptr;
	TreeItem* last_child = nullptr;

	int cached_start = 0;
	int cached_label_height = 0;
	int cached_total_end = 0;
	Point2 sticky_offset;

	LocalVector<TreeItem*> children_cache;
	bool is_root = false; // For tree root.
	Tree* tree = nullptr; // Tree (for reference).

	void _changed_notify(int p_cell);
	void _changed_notify();
	void _cell_selected(int p_cell, bool p_set_as_cursor);
	void _cell_deselected(int p_cell);
	void _handle_visibility_changed(bool p_visible);
	void _propagate_visibility_changed(bool p_parent_visible_in_tree);

	void _change_tree(Tree* p_tree);

	_FORCE_INLINE_ void _create_children_cache()
	{
		if (children_cache.is_empty()) {
			TreeItem* c = first_child;
			while (c) {
				children_cache.push_back(c);
				c = c->next;
			}
		}
	}

	_FORCE_INLINE_ void _unlink_from_tree()
	{
		if (accessibility_row_element.is_valid()) {
			AccessibilityServer::free_element(accessibility_row_element);
			accessibility_row_element = RID();
		}
		for (Cell& cell : cells) {
			if (cell.accessibility_cell_element.is_valid()) {
				AccessibilityServer::free_element(cell.accessibility_cell_element);
				cell.accessibility_cell_element = RID();
			}
			for (Cell::Button& btn : cell.buttons) {
				if (tuple_get<0>(btn).is_valid()) {
					AccessibilityServer::free_element(
						tuple_get<0>(btn));
					tuple_get<0>(btn) = RID();
				}
			}
		}
		TreeItem* p = get_prev();
		if (p) {
			p->next = next;
		}
		if (next) {
			next->prev = p;
		}
		if (parent) {
			if (!parent->children_cache.is_empty()) {
				parent->children_cache.erase(this);
			}
			if (parent->first_child == this) {
				parent->first_child = next;
			}
			if (parent->last_child == this) {
				parent->last_child = prev;
			}
		}
	}

	bool _is_any_collapsed(bool p_only_visible);

protected:
#ifndef DISABLE_DEPRECATED
	void _select_bind_compat_119367(int p_column);
	static void _bind_compatibility_methods();
#endif

public:
	TreeItem(Tree* p_tree);
	// Cell mode.
	void set_cell_mode(int p_column, TreeCellMode p_mode);
	TreeCellMode get_cell_mode(int p_column) const;

	// Auto translate mode.
	void set_auto_translate_mode(int p_column, Node::AutoTranslateMode p_mode);
	Node::AutoTranslateMode get_auto_translate_mode(int p_column) const;

	// Multiline editable.
	void set_edit_multiline(int p_column, bool p_multiline);
	bool is_edit_multiline(int p_column) const;

	// Check mode.
	void set_checked(int p_column, bool p_checked);
	void set_indeterminate(int p_column, bool p_indeterminate);
	bool is_checked(int p_column) const;
	bool is_indeterminate(int p_column) const;

	void propagate_check(int p_column, bool p_emit_signal = true);

	String atr(int p_column, const String& p_text) const;

private:
	// Check helpers.
	void _propagate_check_through_children(int p_column, bool p_checked, bool p_emit_signal);
	void _propagate_check_through_parents(int p_column, bool p_emit_signal);

	TreeItem* _get_prev_in_tree(bool p_wrap = false, bool p_include_invisible = false);
	TreeItem* _get_next_in_tree(bool p_wrap = false, bool p_include_invisible = false);

public:
	String get_text(int p_column) const;

	String get_description(int p_column) const;

	void set_text_direction(int p_column, Control::TextDirection p_text_direction);
	Control::TextDirection get_text_direction(int p_column) const;

	void set_autowrap_mode(int p_column, TextServer::AutowrapMode p_mode);
	TextServer::AutowrapMode get_autowrap_mode(int p_column) const;

	void set_autowrap_trim_flags(int p_column, uint32_t p_flags);
	uint32_t get_autowrap_trim_flags(int p_column) const;

	void set_text_overrun_behavior(int p_column, TextServer::OverrunBehavior p_behavior);
	TextServer::OverrunBehavior get_text_overrun_behavior(int p_column) const;

	void set_structured_text_bidi_override(int p_column, TextServer::StructuredTextParser p_parser);
	TextServer::StructuredTextParser get_structured_text_bidi_override(int p_column) const;

	void set_language(int p_column, const String& p_language);
	String get_language(int p_column) const;

	void set_suffix(int p_column, String p_suffix);
	String get_suffix(int p_column) const;

	void set_icon(int p_column, const Ref<Texture2D>& p_icon);
	Ref<Texture2D> get_icon(int p_column) const;

	void set_icon_overlay(int p_column, const Ref<Texture2D>& p_icon_overlay);
	Ref<Texture2D> get_icon_overlay(int p_column) const;

	void set_icon_region(int p_column, const Rect2& p_icon_region);
	Rect2 get_icon_region(int p_column) const;

	void set_icon_modulate(int p_column, const Color& p_modulate);
	Color get_icon_modulate(int p_column) const;

	void set_icon_max_width(int p_column, int p_max);
	int get_icon_max_width(int p_column) const;

	void clear_buttons();
	int get_button_count(int p_column) const;
	String get_button_tooltip_text(int p_column, int p_index) const;
	Ref<Texture2D> get_button(int p_column, int p_index) const;
	int get_button_id(int p_column, int p_index) const;
	int get_button_by_id(int p_column, int p_id) const;
	Color get_button_color(int p_column, int p_index) const;
	void set_button_tooltip_text(int p_column, int p_index, const String& p_tooltip);
	void set_button(int p_column, int p_index, const Ref<Texture2D>& p_button);
	void set_button_color(int p_column, int p_index, const Color& p_color);
	void set_button_disabled(int p_column, int p_index, bool p_disabled);
	bool is_button_disabled(int p_column, int p_index) const;

	// Range works for mode number or mode combo.
	void set_range(int p_column, double p_value);
	double get_range(int p_column) const;

	void set_range_config(
		int p_column, double p_min, double p_max, double p_step, bool p_exp = false);
	void get_range_config(int p_column, double& r_min, double& r_max, double& r_step) const;
	bool is_range_exponential(int p_column) const;

	void set_collapsed(bool p_collapsed);
	bool is_collapsed();

	void set_collapsed_recursive(bool p_collapsed);
	bool is_any_collapsed(bool p_only_visible = false);

	void set_visible(bool p_visible);
	bool is_visible();
	bool is_visible_in_tree() const;

	void uncollapse_tree();

	void set_custom_minimum_height(int p_height);
	int get_custom_minimum_height() const;

	void set_custom_stylebox(int p_column, const Ref<StyleBox>& p_stylebox);
	Ref<StyleBox> get_custom_stylebox(int p_column) const;

	void set_selectable(int p_column, bool p_selectable);
	bool is_selectable(int p_column) const;

	bool is_selected(int p_column);
	bool is_any_column_selected() const;
	void select(int p_column, bool p_set_as_cursor = true);
	void deselect(int p_column);
	void set_as_cursor(int p_column);

	void set_editable(int p_column, bool p_editable);
	bool is_editable(int p_column);

	void set_custom_color(int p_column, const Color& p_color);
	Color get_custom_color(int p_column) const;
	void clear_custom_color(int p_column);

	void set_custom_font(int p_column, const Ref<Font>& p_font);
	Ref<Font> get_custom_font(int p_column) const;

	void set_custom_font_size(int p_column, int p_font_size);
	int get_custom_font_size(int p_column) const;

	void set_custom_bg_color(int p_column, const Color& p_color, bool p_bg_outline = false);
	void clear_custom_bg_color(int p_column);
	Color get_custom_bg_color(int p_column) const;

	void set_custom_as_button(int p_column, bool p_button);
	bool is_custom_set_as_button(int p_column) const;

	void set_tooltip_text(int p_column, const String& p_tooltip);
	String get_tooltip_text(int p_column) const;

	void set_text_alignment(int p_column, HorizontalAlignment p_alignment);
	HorizontalAlignment get_text_alignment(int p_column) const;

	void set_expand_right(int p_column, bool p_enable);
	bool get_expand_right(int p_column) const;

	void set_disable_folding(bool p_disable);
	bool is_folding_disabled() const;

	void set_accept_children(bool p_allowed);
	bool is_accepting_children() const;

	Size2 get_minimum_size(int p_column);

	// Item manipulation.
	TreeItem* create_child(int p_index = -1);
	void add_child(TreeItem* p_item);
	void remove_child(TreeItem* p_item);

	Tree* get_tree() const;

	TreeItem* get_prev();
	TreeItem* get_next() const;
	TreeItem* get_parent() const;
	TreeItem* get_first_child() const;
	TreeItem* get_last_child() const;

	TreeItem* get_prev_in_tree(bool p_wrap = false);
	TreeItem* get_next_in_tree(bool p_wrap = false);

	TreeItem* get_prev_visible(bool p_wrap = false);
	TreeItem* get_next_visible(bool p_wrap = false);

	TreeItem* get_child(int p_index);
	int get_visible_child_count();
	int get_child_count();
	Vector<TreeItem*> get_children();
	void clear_children();
	int get_index();

#ifdef DEV_ENABLED
	void validate_cache() const;
#else
	void validate_cache() const {}
#endif

	void move_before(TreeItem* p_item);
	void move_after(TreeItem* p_item);

	~TreeItem();
};

class Tree : public Control
{
public:
	enum SelectMode
	{
		SELECT_SINGLE,
		SELECT_ROW,
		SELECT_MULTI
	};

	enum DropModeFlags
	{
		DROP_MODE_DISABLED = 0,
		DROP_MODE_ON_ITEM = 1,
		DROP_MODE_INBETWEEN = 2
	};

	enum ScrollHintMode
	{
		SCROLL_HINT_MODE_DISABLED,
		SCROLL_HINT_MODE_BOTH,
		SCROLL_HINT_MODE_TOP,
		SCROLL_HINT_MODE_BOTTOM,
	};

private:
	friend class TreeItem;

	TreeItem* root = nullptr;
	TreeItem* popup_edited_item = nullptr;
	TreeItem* selected_item = nullptr;
	TreeItem* edited_item = nullptr;
	TreeItem* shift_anchor = nullptr;

	TreeItem* popup_pressing_edited_item = nullptr; // Candidate.
	int popup_pressing_edited_item_column = -1;

	TreeItem* drop_mode_over = nullptr;
	int drop_mode_section = 0;
	bool drop_mode_unchanged = false;
	bool dragging_within_self = false;

	TreeItem* single_select_defer = nullptr;
	int single_select_defer_column = 0;

	int pressed_button = -1;
	bool pressing_for_editor = false;
	Vector2 pressing_pos;

	Vector2 hovered_pos = Vector2(-1.0, -1.0);
	bool is_mouse_hovering = false;

	float range_drag_base = 0.0;
	bool range_drag_enabled = false;
	Vector2 range_drag_capture_pos;

	bool propagate_mouse_activated = false;
	float content_scale_factor = 0.0;

	int sticky_stack_end = 0;
	LocalVector<TreeItem*> sticky_candidates;
	LocalVector<TreeItem*> sticky_list;

	Rect2 custom_popup_rect;
	int edited_col = -1;
	int selected_col = -1;
	int selected_button = -1;
	int popup_edited_item_col = -1;
	bool hide_root = false;
	SelectMode select_mode = SELECT_SINGLE;

	int blocked = 0;

	int drop_mode_flags = 0;
	static constexpr int COLUMN_NOT_FOUND = -100;

	using ColumnInfo = FlatTuple<RID, int, int, bool, bool, String, String, String, HorizontalAlignment, Ref<TextParagraph>, String, Control::TextDirection, int, bool>;
	static inline ColumnInfo make_column_info()
	{
		Ref<TextParagraph> tb;
		tb.instantiate();
		return ColumnInfo(RID(), 0, 1, true, false, String(), String(), String(), HORIZONTAL_ALIGNMENT_CENTER, tb, String(), Control::TEXT_DIRECTION_INHERITED, 0, true);
	}

	bool show_column_titles = false;

	bool popup_edit_committed = true;
	int scroll_pending = 0;
	RID accessibility_scroll_element;
	RID stylebox_ci;	// Separate canvas item for drawing native styleboxes.
	RID custom_ci;		// Separate canvas item for drawing custom content.
	RID header_ci;		// Separate canvas item for drawing column headers.
	RID content_ci;		// Separate canvas item for drawing tree rows.
	RID last_sticky_ci; // Separate canvas item for drawing the last sticky item, which can
						// partially hide underneath other sticky items.
	RID drop_indicator_ci;

	Control* popup_editor_vb = nullptr;
	Popup* popup_editor = nullptr;
	LineEdit* line_editor = nullptr;
	TextEdit* text_editor = nullptr;
	Slider* value_editor = nullptr;
	bool updating_value_editor = false;
	uint64_t focus_in_id = 0;
	PopupMenu* popup_menu = nullptr;

	Vector<ColumnInfo> columns;

	Timer* range_click_timer = nullptr;
	TreeItem* range_item_last = nullptr;
	bool range_up_last = false;
	void _range_click_timeout();

	int compute_item_height(TreeItem* p_item) const;
	int get_item_height(TreeItem* p_item) const;
	Point2i convert_rtl_position(const Point2i& p_pos, int p_width = 0) const;
	Point2 convert_rtl_position(const Point2& p_pos, int p_width = 0) const;
	Rect2i convert_rtl_rect(const Rect2i& p_rect) const;
	void _update_all();
	void update_column(int p_col);
	void update_item_cell(TreeItem* p_item, int p_col) const;
	void update_item_cache(TreeItem* p_item) const;
	void draw_item_rect(const TreeItem::Cell& p_cell, const Rect2i& p_rect, const Color& p_color,
		const Color& p_icon_color, int p_ol_size, const Color& p_ol_color, const RID& p_ci) const;
	int draw_item(const Point2i& p_pos, const Point2& p_draw_ofs, const Size2& p_draw_size,
		TreeItem* p_item, int& r_self_height, const RID& p_ci);
	void select_single_item(TreeItem* p_selected, TreeItem* p_current, int p_col,
		TreeItem* p_prev = nullptr, bool* r_in_range = nullptr, bool p_force_deselect = false);
	int propagate_mouse_event(const Point2i& p_pos, int x_ofs, int y_ofs, int x_limit,
		bool p_double_click, TreeItem* p_item, MouseButton p_button, const InputEvent& p_mod,
		bool p_first_call = true, bool p_skip_children = false);
	void _line_editor_submit(String p_text);
	void _apply_multiline_edit(bool p_hide_focus = false);
	void _text_editor_popup_modal_close();
	void _text_editor_gui_input(const InputEvent& p_event);
	void value_editor_changed(double p_value);
	void _update_popup_menu(const TreeItem::Cell& p_cell);

	void popup_select(int p_option);

	void item_edited(
		int p_column, TreeItem* p_item, MouseButton p_custom_mouse_index = MouseButton::NONE);
	void item_changed(int p_column, TreeItem* p_item);
	void item_selected(int p_column, TreeItem* p_item, bool p_set_as_cursor);
	void item_deselected(int p_column, TreeItem* p_item);
	void update_min_size_for_item_change();

	void propagate_set_columns(TreeItem* p_item);

		Ref<StyleBox> tc_panel_style;
		Ref<StyleBox> tc_focus_style;

		Ref<Font> tc_font;
		Ref<Font> tc_tb_font;
		int tc_font_size = 0;
		int tc_tb_font_size = 0;

		Ref<StyleBox> tc_hovered;
		Ref<StyleBox> tc_hovered_dimmed;
		Ref<StyleBox> tc_hovered_selected;
		Ref<StyleBox> tc_hovered_selected_focus;
		Ref<StyleBox> tc_selected;
		Ref<StyleBox> tc_selected_focus;
		Ref<StyleBox> tc_cursor;
		Ref<StyleBox> tc_cursor_unfocus;
		Ref<StyleBox> tc_button_hover;
		Ref<StyleBox> tc_button_pressed;
		Ref<StyleBox> tc_title_button;
		Ref<StyleBox> tc_title_button_hover;
		Ref<StyleBox> tc_title_button_pressed;
		Ref<StyleBox> tc_custom_button;
		Ref<StyleBox> tc_custom_button_hover;
		Ref<StyleBox> tc_custom_button_pressed;

		Color tc_title_button_color;

		Ref<Texture2D> tc_checked;
		Ref<Texture2D> tc_unchecked;
		Ref<Texture2D> tc_checked_disabled;
		Ref<Texture2D> tc_unchecked_disabled;
		Ref<Texture2D> tc_indeterminate;
		Ref<Texture2D> tc_indeterminate_disabled;
		Ref<Texture2D> tc_arrow;
		Ref<Texture2D> tc_arrow_collapsed;
		Ref<Texture2D> tc_arrow_collapsed_mirrored;
		Ref<Texture2D> tc_select_arrow;
		Ref<Texture2D> tc_updown;
		Ref<Texture2D> tc_scroll_hint;

		Color tc_font_color;
		Color tc_font_hovered_color;
		Color tc_font_hovered_dimmed_color;
		Color tc_font_hovered_selected_color;
		Color tc_font_selected_color;
		Color tc_font_disabled_color;
		Color tc_guide_color;
		Color tc_drop_on_item_color;
		Color tc_drop_position_color;
		Color tc_relationship_line_color;
		Color tc_parent_hl_line_color;
		Color tc_children_hl_line_color;
		Color tc_custom_button_font_highlight;
		Color tc_font_outline_color;
		Color tc_scroll_hint_color;

		float tc_base_scale = 1.0;
		int tc_font_outline_size = 0;

		int tc_h_separation = 0;
		int tc_v_separation = 0;
		int tc_inner_item_margin_bottom = 0;
		int tc_inner_item_margin_left = 0;
		int tc_inner_item_margin_right = 0;
		int tc_inner_item_margin_top = 0;
		int tc_item_margin = 0;
		int tc_check_h_separation = 0;
		int tc_icon_h_separation = 0;
		int tc_button_margin = 0;
		int tc_icon_max_width = 0;
		Point2 tc_offset;

		int tc_draw_relationship_lines = 0;
		int tc_relationship_line_width = 0;
		int tc_parent_hl_line_width = 0;
		int tc_children_hl_line_width = 0;
		int tc_parent_hl_line_margin = 0;
		int tc_draw_guides = 0;

		int tc_dragging_unfold_wait_msec = 500;

		int tc_scroll_border = 0;
		int tc_scroll_speed = 0;
		int tc_scroll_max_sticky_items = 5;

		int tc_scrollbar_margin_top = -1;
		int tc_scrollbar_margin_right = -1;
		int tc_scrollbar_margin_bottom = -1;
		int tc_scrollbar_margin_left = -1;
		int tc_scrollbar_h_separation = 0;
		int tc_scrollbar_v_separation = 0;

	bool cache_rtl = false;
	int cache_font_height = -1;

	int _get_title_button_height() const;
	Size2 _get_cell_icon_size(const TreeItem::Cell& p_cell) const;

	void _scroll_moved(float p_value);
	ScrollBar* h_scroll = nullptr;
	ScrollBar* v_scroll = nullptr;

	bool h_scroll_enabled = true;
	bool v_scroll_enabled = true;

	Size2 get_internal_min_size() const;

	Rect2 search_item_rect(TreeItem* p_from, TreeItem* p_item);
	uint64_t last_keypress = 0;
	String incr_search;
	bool cursor_can_exit_tree = true;
	void _do_incr_search(const String& p_add);
	void _incr_search_as_needed(const InputEvent& p_event_key);

	TreeItem* _search_item_text(TreeItem* p_at, const String& p_find, int* r_col, bool p_selectable,
		bool p_backwards = false);

	TreeItem* _find_item_at_pos(TreeItem* p_item, const Point2& p_pos, int& r_column, int& r_height,
		int& r_section, bool p_sticky_check = true) const;

	void _find_button_at_pos(
		const Point2& p_pos, TreeItem*& r_item, int& r_column, int& r_index, int& r_section) const;

	int _find_column_and_button_at_pos(
		int p_x, const TreeItem* p_item, int p_x_ofs, int p_x_limit) const;

	float drag_speed = 0.0;
	float drag_from = 0.0;
	float drag_accum = 0.0;
	bool drag_touching = false;
	bool drag_touching_deaccel = false;
	bool click_handled = false;
	bool allow_rmb_select = false;
	bool scrolling = false;
	bool using_native_touch = true;

	ScrollHintMode scroll_hint_mode = SCROLL_HINT_MODE_DISABLED;
	bool tile_scroll_hint = false;

	bool allow_reselect = false;
	bool allow_search = true;

	bool force_edit_checkbox_only_on_checkbox = false;

	bool hide_folding = false;

	bool enable_recursive_folding = true;

	bool enable_drag_unfolding = true;
	Timer* dropping_unfold_timer = nullptr;
	void _on_dropping_unfold_timer_timeout();
	void _reset_drop_mode_over();

	bool enable_auto_tooltip = true;

	bool hovered_update_queued = false;
	void _determine_hovered_item();
	void _queue_update_hovered_item();

	int _count_selected_items(TreeItem* p_from) const;
	bool _is_branch_selected(TreeItem* p_from) const;
	bool _is_sibling_branch_selected(TreeItem* p_from) const;
	void _go_left();
	void _go_right();
	void _go_down();
	void _go_up();
	void _shift_select_range(TreeItem* new_item);

	bool _scroll(bool p_horizontal, float p_pages);

	Rect2 _get_scrollbar_layout_rect() const;
	Rect2 _get_content_rect() const; // Considering the background stylebox and scrollbars.
	Rect2 _get_item_focus_rect(const TreeItem* p_item) const;

	void _check_item_accessibility(
		TreeItem* p_item, PackedStringArray& r_warnings, int& r_row) const;

	void _accessibility_clean_info(TreeItem* p_item);
	void _accessibility_update_item(Point2& r_ofs, TreeItem* p_item, int& r_row, int p_level);

protected:
	virtual void _update_theme_item_cache() override;


public:
	PackedStringArray get_accessibility_configuration_warnings() const;
	virtual RID get_focused_accessibility_element() const override;

	virtual void set_self_modulate(const Color& p_self_modulate) override;

	virtual AutoTranslateMode get_tooltip_auto_translate_mode_at(const Point2& p_at) const override;

	TreeItem* get_item_at_position(const Point2& p_pos) const;
	int get_column_at_position(const Point2& p_pos) const;
	int get_drop_section_at_position(const Point2& p_pos) const;
	int get_button_id_at_position(const Point2& p_pos) const;

	void clear();

	TreeItem* create_item(TreeItem* p_parent = nullptr, int p_index = -1);
	TreeItem* get_root() const;
	TreeItem* get_last_item() const;

	void set_column_custom_minimum_width(int p_column, int p_min_width);
	void set_column_expand(int p_column, bool p_expand);
	void set_column_expand_ratio(int p_column, int p_ratio);
	void set_column_clip_content(int p_column, bool p_fit);
	int get_column_minimum_width(int p_column) const;
	int get_column_width(int p_column) const;
	int get_column_expand_ratio(int p_column) const;

	bool is_column_expanding(int p_column) const;
	bool is_column_clipping_content(int p_column) const;

	void set_hide_root(bool p_enabled);
	bool is_root_hidden() const;
	TreeItem* get_next_selected(TreeItem* p_item);
	TreeItem* get_selected() const;
	void set_selected(TreeItem* p_item, int p_column = 0);
	int get_selected_column() const;
	int get_pressed_button() const;
	void set_select_mode(SelectMode p_mode);
	SelectMode get_select_mode() const;
	void deselect_all();
	bool is_anything_selected();

	void set_columns(int p_columns);
	int get_columns() const;

	void set_column_title(int p_column, const String& p_title);
	String get_column_title(int p_column) const;

	void set_column_title_tooltip_text(int p_column, const String& p_tooltip);
	String get_column_title_tooltip_text(int p_column) const;

	void set_column_title_alignment(int p_column, HorizontalAlignment p_alignment);
	HorizontalAlignment get_column_title_alignment(int p_column) const;

	void set_column_title_direction(int p_column, Control::TextDirection p_text_direction);
	Control::TextDirection get_column_title_direction(int p_column) const;

	void set_column_title_language(int p_column, const String& p_language);
	String get_column_title_language(int p_column) const;

	void set_column_titles_visible(bool p_show);
	bool are_column_titles_visible() const;

	RID get_custom_drawing_canvas_item() const { return custom_ci; }

	TreeItem* get_edited() const;
	int get_edited_column() const;

	void ensure_cursor_is_visible();

	Rect2 get_custom_popup_rect() const;

	int get_item_offset(TreeItem* p_item) const;
	Rect2 get_item_rect(TreeItem* p_item, int p_column = -1, int p_button = -1) const;
	bool edit_selected(bool p_force_edit = false);
	bool is_editing();
	void set_editor_selection(int p_from_line, int p_to_line, int p_from_column = -1,
		int p_to_column = -1, int p_caret = 0);

	// First item that starts with the text, from the current focused item down and wraps around.
	TreeItem* search_item_text(
		const String& p_find, int* r_col = nullptr, bool p_selectable = false);
	// First item that matches the whole text, from the first item down.
	TreeItem* get_item_with_text(const String& p_find) const;

	Point2 get_scroll() const;
	void set_h_scroll_enabled(bool p_enable);
	bool is_h_scroll_enabled() const;
	void set_v_scroll_enabled(bool p_enable);
	bool is_v_scroll_enabled() const;

	void set_scroll_hint_mode(ScrollHintMode p_mode);
	ScrollHintMode get_scroll_hint_mode() const;

	void set_tile_scroll_hint(bool p_enable);
	bool is_scroll_hint_tiled();

	void set_cursor_can_exit_tree(bool p_enable);

	ScrollBar* get_vscroll_bar() { return v_scroll; }

	void set_hide_folding(bool p_hide);
	bool is_folding_hidden() const;

	void set_enable_recursive_folding(bool p_enable);
	bool is_recursive_folding_enabled() const;

	void set_enable_drag_unfolding(bool p_enable);
	bool is_drag_unfolding_enabled() const;

	void set_drop_mode_flags(int p_flags);
	int get_drop_mode_flags() const;

	void set_edit_checkbox_cell_only_when_checkbox_is_pressed(bool p_enable);
	bool get_edit_checkbox_cell_only_when_checkbox_is_pressed() const;

	void set_allow_rmb_select(bool p_allow);
	bool get_allow_rmb_select() const;

	void set_allow_reselect(bool p_allow);
	bool get_allow_reselect() const;

	void set_allow_search(bool p_allow);
	bool get_allow_search() const;

	void set_auto_tooltip(bool p_enable);
	bool is_auto_tooltip_enabled() const;

	Size2 get_minimum_size() const override;

	Tree() = default;
	~Tree();
};

#include "core/io/net_socket.hh"
#include "core/io/ip.hh"

#include "core/io/ip.hh"
// This file should only be included by other headers.


#if defined(TOOLS_ENABLED) && !defined(VOLTAIRE_GAME_MODULE)
#include "core/typedefs.hh"
#include "core/io/net_socket.hh"

class AnimationPlayer;
class ImporterMesh;
class Material;

class EditorSceneFormatImporter final : public RefCounted
{
	bool is_fbx = false;

public:
	enum ImportFlags
	{
		IMPORT_SCENE = 1,
		IMPORT_ANIMATION = 2,
		IMPORT_FAIL_ON_MISSING_DEPENDENCIES = 4,
		IMPORT_GENERATE_TANGENT_ARRAYS = 8,
		IMPORT_USE_NAMED_SKIN_BINDS = 16,
		IMPORT_DISCARD_MESHES_AND_MATERIALS = 32, // used for optimizing animation import
		IMPORT_FORCE_DISABLE_MESH_COMPRESSION = 64,
	};

	explicit EditorSceneFormatImporter(bool p_is_fbx = false) : is_fbx(p_is_fbx) {}

	void get_extensions(List<String>* r_extensions) const;
};

/* Non-virtual scene import registry and collision shape helper state. */
struct ResourceImporterScene
{
	static Vector<Ref<EditorSceneFormatImporter>> scene_importers;

	enum LightBakeMode
	{
		LIGHT_BAKE_DISABLED,
		LIGHT_BAKE_STATIC,
		LIGHT_BAKE_STATIC_LIGHTMAPS,
		LIGHT_BAKE_DYNAMIC,
	};

	enum MeshPhysicsMode
	{
		MESH_PHYSICS_DISABLED,
		MESH_PHYSICS_MESH_AND_STATIC_COLLIDER,
		MESH_PHYSICS_RIGID_BODY_AND_MESH,
		MESH_PHYSICS_STATIC_COLLIDER_ONLY,
		MESH_PHYSICS_AREA_ONLY,
	};

	enum NavMeshMode
	{
		NAVMESH_DISABLED,
		NAVMESH_MESH_AND_NAVMESH,
		NAVMESH_NAVMESH_ONLY,
	};

	enum OccluderMode
	{
		OCCLUDER_DISABLED,
		OCCLUDER_MESH_AND_OCCLUDER,
		OCCLUDER_OCCLUDER_ONLY,
	};

	enum MeshOverride
	{
		MESH_OVERRIDE_DEFAULT,
		MESH_OVERRIDE_ENABLE,
		MESH_OVERRIDE_DISABLE,
	};

	enum BodyType
	{
		BODY_TYPE_STATIC,
		BODY_TYPE_DYNAMIC,
		BODY_TYPE_AREA
	};

	enum ShapeType
	{
		SHAPE_TYPE_DECOMPOSE_CONVEX,
		SHAPE_TYPE_SIMPLE_CONVEX,
		SHAPE_TYPE_TRIMESH,
		SHAPE_TYPE_BOX,
		SHAPE_TYPE_SPHERE,
		SHAPE_TYPE_CYLINDER,
		SHAPE_TYPE_CAPSULE,
		SHAPE_TYPE_AUTOMATIC,
	};

	enum AnimationImportTracks
	{
		ANIMATION_IMPORT_TRACKS_IF_PRESENT,
		ANIMATION_IMPORT_TRACKS_IF_PRESENT_FOR_ALL,
		ANIMATION_IMPORT_TRACKS_NEVER,
	};

	enum TrackChannel
	{
		TRACK_CHANNEL_POSITION,
		TRACK_CHANNEL_ROTATION,
		TRACK_CHANNEL_SCALE,
		TRACK_CHANNEL_BLEND_SHAPE,
		TRACK_CHANNEL_MAX
	};

	enum InternalImportCategory
	{
		INTERNAL_IMPORT_CATEGORY_NODE,
		INTERNAL_IMPORT_CATEGORY_MESH_3D_NODE,
		INTERNAL_IMPORT_CATEGORY_MESH,
		INTERNAL_IMPORT_CATEGORY_MATERIAL,
		INTERNAL_IMPORT_CATEGORY_ANIMATION,
		INTERNAL_IMPORT_CATEGORY_ANIMATION_NODE,
		INTERNAL_IMPORT_CATEGORY_SKELETON_3D_NODE,
		INTERNAL_IMPORT_CATEGORY_MAX
	};

	String _scene_import_type = "PackedScene";
	static const String material_extension[3];

	void _replace_owner(Node* p_node, Node* p_scene, Node* p_new_owner);
	void _add_shapes(Node* p_node, const Vector<Ref<Shape3D>>& p_shapes);
	void _optimize_track_usage(AnimationPlayer* p_player, AnimationImportTracks* p_track_actions);

	const Vector<Ref<EditorSceneFormatImporter>>& get_scene_importers() const
	{
		return scene_importers;
	}

	static void add_scene_importer(
		Ref<EditorSceneFormatImporter> p_importer, bool p_first_priority = false);
	static void remove_scene_importer(Ref<EditorSceneFormatImporter> p_importer);
	static void get_scene_importer_extensions(List<String>* p_extensions);
	static void clean_up_importer_plugins();

	String get_scene_import_type() const { return _scene_import_type; }
	void set_scene_import_type(const String& p_type) { _scene_import_type = p_type; }

	String get_importer_name() const;
	String get_visible_name() const;
	void get_recognized_extensions(List<String>* p_extensions) const;
	String get_save_extension() const;
	String get_resource_type() const;
	int get_format_version() const;
	int get_preset_count() const;
	String get_preset_name(int p_idx) const;
	int get_import_order() const { return ResourceImporter::IMPORT_ORDER_SCENE; }

	Ref<Animation> _save_animation_to_file(Ref<Animation> anim, bool p_save_to_file,
		const String& p_save_to_path, bool p_keep_custom_tracks);
	void _optimize_animations(
		AnimationPlayer* anim, float p_max_vel_error, float p_max_ang_error, int p_prc_error);
	void _compress_animations(AnimationPlayer* anim, int p_page_size_kb);

	bool has_advanced_options() const;
	void show_advanced_options(const String& p_path);

	ResourceImporterScene(const String& p_scene_import_type = "PackedScene");

	template <typename M>
	static Vector<Ref<Shape3D>> get_collision_shapes(
		const Ref<ImporterMesh>& p_mesh, const M& p_options, float p_applied_root_scale);

	template <typename M> static Transform3D get_collision_shapes_transform(const M& p_options);
};

template <typename M>
Vector<Ref<Shape3D>> ResourceImporterScene::get_collision_shapes(
	const Ref<ImporterMesh>& p_mesh, const M& p_options, float p_applied_root_scale)
{
	ERR_FAIL_COND_V(p_mesh.is_null(), Vector<Ref<Shape3D>>());

	ShapeType generate_shape_type = SHAPE_TYPE_AUTOMATIC;
	if (p_options.has(SNAME("physics/shape_type"))) {
		generate_shape_type = (ShapeType)p_options[SNAME("physics/shape_type")].operator int();
	}

	if (generate_shape_type == SHAPE_TYPE_AUTOMATIC) {
		BodyType body_type = BODY_TYPE_STATIC;
		if (p_options.has(SNAME("physics/body_type"))) {
			body_type = (BodyType)p_options[SNAME("physics/body_type")].operator int();
		}

		generate_shape_type =
			body_type == BODY_TYPE_DYNAMIC ? SHAPE_TYPE_DECOMPOSE_CONVEX : SHAPE_TYPE_TRIMESH;
	}

	if (generate_shape_type == SHAPE_TYPE_DECOMPOSE_CONVEX) {
		Ref<MeshConvexDecompositionSettings> decomposition_settings =
			Ref<MeshConvexDecompositionSettings>();
		decomposition_settings.instantiate();
		bool advanced = false;
		if (p_options.has(SNAME("decomposition/advanced"))) {
			advanced = p_options[SNAME("decomposition/advanced")];
		}

		if (advanced) {
			if (p_options.has(SNAME("decomposition/max_concavity"))) {
				decomposition_settings->set_max_concavity(
					p_options[SNAME("decomposition/max_concavity")]);
			}

			if (p_options.has(SNAME("decomposition/symmetry_planes_clipping_bias"))) {
				decomposition_settings->set_symmetry_planes_clipping_bias(
					p_options[SNAME("decomposition/symmetry_planes_clipping_bias")]);
			}

			if (p_options.has(SNAME("decomposition/revolution_axes_clipping_bias"))) {
				decomposition_settings->set_revolution_axes_clipping_bias(
					p_options[SNAME("decomposition/revolution_axes_clipping_bias")]);
			}

			if (p_options.has(SNAME("decomposition/min_volume_per_convex_hull"))) {
				decomposition_settings->set_min_volume_per_convex_hull(
					p_options[SNAME("decomposition/min_volume_per_convex_hull")]);
			}

			if (p_options.has(SNAME("decomposition/resolution"))) {
				decomposition_settings->set_resolution(
					p_options[SNAME("decomposition/resolution")]);
			}

			if (p_options.has(SNAME("decomposition/max_num_vertices_per_convex_hull"))) {
				decomposition_settings->set_max_num_vertices_per_convex_hull(
					p_options[SNAME("decomposition/max_num_vertices_per_convex_hull")]);
			}

			if (p_options.has(SNAME("decomposition/plane_downsampling"))) {
				decomposition_settings->set_plane_downsampling(
					p_options[SNAME("decomposition/plane_downsampling")]);
			}

			if (p_options.has(SNAME("decomposition/convexhull_downsampling"))) {
				decomposition_settings->set_convex_hull_downsampling(
					p_options[SNAME("decomposition/convexhull_downsampling")]);
			}

			if (p_options.has(SNAME("decomposition/normalize_mesh"))) {
				decomposition_settings->set_normalize_mesh(
					p_options[SNAME("decomposition/normalize_mesh")]);
			}

			if (p_options.has(SNAME("decomposition/mode"))) {
				decomposition_settings->set_mode(
					(MeshConvexDecompositionSettings::Mode)p_options[SNAME("decomposition/mode")].
					operator int());
			}

			if (p_options.has(SNAME("decomposition/convexhull_approximation"))) {
				decomposition_settings->set_convex_hull_approximation(
					p_options[SNAME("decomposition/convexhull_approximation")]);
			}

			if (p_options.has(SNAME("decomposition/max_convex_hulls"))) {
				decomposition_settings->set_max_convex_hulls(
					MAX(1, (int)p_options[SNAME("decomposition/max_convex_hulls")]));
			}

			if (p_options.has(SNAME("decomposition/project_hull_vertices"))) {
				decomposition_settings->set_project_hull_vertices(
					p_options[SNAME("decomposition/project_hull_vertices")]);
			}
		}
		else {
			int precision_level = 5;
			if (p_options.has(SNAME("decomposition/precision"))) {
				precision_level = p_options[SNAME("decomposition/precision")];
			}

			const real_t precision = real_t(precision_level - 1) / 9.0;

			decomposition_settings->set_max_concavity(
				Math::lerp(real_t(1.0), real_t(0.001), precision));
			decomposition_settings->set_min_volume_per_convex_hull(
				Math::lerp(real_t(0.01), real_t(0.0001), precision));
			decomposition_settings->set_resolution(Math::lerp(10'000, 100'000, precision));
			decomposition_settings->set_max_num_vertices_per_convex_hull(
				Math::lerp(32, 64, precision));
			decomposition_settings->set_plane_downsampling(Math::lerp(3, 16, precision));
			decomposition_settings->set_convex_hull_downsampling(Math::lerp(3, 16, precision));
			decomposition_settings->set_max_convex_hulls(Math::lerp(1, 32, precision));
		}

		return p_mesh->convex_decompose(decomposition_settings);
	}
	else if (generate_shape_type == SHAPE_TYPE_SIMPLE_CONVEX) {
		Vector<Ref<Shape3D>> shapes;
		shapes.push_back(p_mesh->create_convex_shape(true,
			/*Passing false, otherwise VHACD will be used to simplify (Decompose) the Mesh.*/
			false));
		return shapes;
	}
	else if (generate_shape_type == SHAPE_TYPE_TRIMESH) {
		Vector<Ref<Shape3D>> shapes;
		shapes.push_back(p_mesh->create_trimesh_shape());
		return shapes;
	}
	else if (generate_shape_type == SHAPE_TYPE_BOX) {
		Ref<Shape3D> box = memnew(Shape3D(Shape3D::SHAPE_BOX));
		if (p_options.has(SNAME("primitive/size"))) {
			box->set_size(
				p_options[SNAME("primitive/size")].operator Vector3() * p_applied_root_scale);
		}
		else {
			box->set_size(Vector3(2, 2, 2) * p_applied_root_scale);
		}

		Vector<Ref<Shape3D>> shapes;
		shapes.push_back(box);
		return shapes;

	}
	else if (generate_shape_type == SHAPE_TYPE_SPHERE) {
		Ref<Shape3D> sphere = memnew(Shape3D(Shape3D::SHAPE_SPHERE));
		if (p_options.has(SNAME("primitive/radius"))) {
			sphere->set_radius(
				p_options[SNAME("primitive/radius")].operator float() * p_applied_root_scale);
		}
		else {
			sphere->set_radius(1.0f * p_applied_root_scale);
		}

		Vector<Ref<Shape3D>> shapes;
		shapes.push_back(sphere);
		return shapes;
	}
	else if (generate_shape_type == SHAPE_TYPE_CYLINDER) {
		Ref<Shape3D> cylinder = memnew(Shape3D(Shape3D::SHAPE_CYLINDER));
		if (p_options.has(SNAME("primitive/height"))) {
			cylinder->set_height(
				p_options[SNAME("primitive/height")].operator float() * p_applied_root_scale);
		}
		else {
			cylinder->set_height(1.0f * p_applied_root_scale);
		}
		if (p_options.has(SNAME("primitive/radius"))) {
			cylinder->set_radius(
				p_options[SNAME("primitive/radius")].operator float() * p_applied_root_scale);
		}
		else {
			cylinder->set_radius(1.0f * p_applied_root_scale);
		}

		Vector<Ref<Shape3D>> shapes;
		shapes.push_back(cylinder);
		return shapes;
	}
	else if (generate_shape_type == SHAPE_TYPE_CAPSULE) {
		Ref<Shape3D> capsule = memnew(Shape3D(Shape3D::SHAPE_CAPSULE));
		if (p_options.has(SNAME("primitive/height"))) {
			capsule->set_height(
				p_options[SNAME("primitive/height")].operator float() * p_applied_root_scale);
		}
		else {
			capsule->set_height(1.0f * p_applied_root_scale);
		}
		if (p_options.has(SNAME("primitive/radius"))) {
			capsule->set_radius(
				p_options[SNAME("primitive/radius")].operator float() * p_applied_root_scale);
		}
		else {
			capsule->set_radius(1.0f * p_applied_root_scale);
		}

		Vector<Ref<Shape3D>> shapes;
		shapes.push_back(capsule);
		return shapes;
	}
	return Vector<Ref<Shape3D>>();
}

template <typename M>
Transform3D ResourceImporterScene::get_collision_shapes_transform(const M& p_options)
{
	Transform3D transform;

	ShapeType generate_shape_type = SHAPE_TYPE_AUTOMATIC;
	if (p_options.has(SNAME("physics/shape_type"))) {
		generate_shape_type = (ShapeType)p_options[SNAME("physics/shape_type")].operator int();
	}

	if (generate_shape_type == SHAPE_TYPE_AUTOMATIC) {
		BodyType body_type = BODY_TYPE_STATIC;
		if (p_options.has(SNAME("physics/body_type"))) {
			body_type = (BodyType)p_options[SNAME("physics/body_type")].operator int();
		}

		generate_shape_type =
			body_type == BODY_TYPE_DYNAMIC ? SHAPE_TYPE_DECOMPOSE_CONVEX : SHAPE_TYPE_TRIMESH;
	}

	if (generate_shape_type == SHAPE_TYPE_BOX || generate_shape_type == SHAPE_TYPE_SPHERE ||
		generate_shape_type == SHAPE_TYPE_CYLINDER || generate_shape_type == SHAPE_TYPE_CAPSULE) {
		if (p_options.has(SNAME("primitive/position"))) {
			transform.origin = p_options[SNAME("primitive/position")];
		}

		if (p_options.has(SNAME("primitive/rotation"))) {
			transform.basis = Basis::from_euler(
				p_options[SNAME("primitive/rotation")].operator Vector3() * (Math::PI / 180.0));
		}
	}
	return transform;
}

#include "core/io/net_socket.hh"

#include "core/io/net_socket.hh"


#include "core/io/file_access.hh"
#include "core/io/net_socket.hh"

class CompressedTexture2D;


/* Non-virtual texture import state and ctex serialization utilities. */
struct ResourceImporterTexture
{
	enum ImportTarget
	{
		TARGET_TEXTURE_2D,
		TARGET_LAYERED_2D_ARRAY,
		TARGET_CUBEMAP,
		TARGET_CUBEMAP_ARRAY,
		TARGET_TEXTURE_3D,
		TARGET_TEXTURE_ATLAS,
		TARGET_IMAGE,
		TARGET_BITMAP,
		TARGET_SVG,
	};

	enum Mode
	{
		MODE_2D_ARRAY,
		MODE_CUBEMAP,
		MODE_CUBEMAP_ARRAY,
		MODE_3D,
	};

	enum CubemapFormat
	{
		CUBEMAP_FORMAT_1X6,
		CUBEMAP_FORMAT_2X3,
		CUBEMAP_FORMAT_3X2,
		CUBEMAP_FORMAT_6X1,
	};

	enum TextureFlags
	{
		TEXTURE_FLAGS_MIPMAPS = 1
	};

	enum ImportMode
	{
		IMPORT_MODE_REGION,
		IMPORT_MODE_2D_MESH
	};

	enum CompressMode
	{
		COMPRESS_LOSSLESS,
		COMPRESS_LOSSY,
		COMPRESS_VRAM_COMPRESSED,
		COMPRESS_VRAM_UNCOMPRESSED,
		COMPRESS_BASIS_UNIVERSAL
	};

	enum ChannelRemap
	{
		REMAP_R,
		REMAP_G,
		REMAP_B,
		REMAP_A,
		REMAP_INV_R,
		REMAP_INV_G,
		REMAP_INV_B,
		REMAP_INV_A,
		REMAP_UNUSED,
		REMAP_0,
		REMAP_1,
	};

	enum Preset
	{
		PRESET_DETECT,
		PRESET_2D,
		PRESET_3D,
	};

	enum
	{
		MAKE_3D_FLAG = 1,
		MAKE_ROUGHNESS_FLAG = 2,
		MAKE_NORMAL_FLAG = 4
	};

	static inline ResourceImporterTexture* singleton = nullptr;
	ImportTarget target = TARGET_TEXTURE_2D;
	static inline Mutex mutex;
	static const char* compression_formats[];

	static void _texture_reimport_roughness(const Ref<CompressedTexture2D>& p_tex,
		const String& p_normal_path, RSE::TextureDetectRoughnessChannel p_channel);
	static void _texture_reimport_3d(const Ref<CompressedTexture2D>& p_tex);
	static void _texture_reimport_normal(const Ref<CompressedTexture2D>& p_tex);

	static inline void _remap_channels(Ref<Image>& r_image, ChannelRemap p_options[4]);
	static inline void _clamp_hdr_exposure(Ref<Image>& r_image);
	static inline void _invert_y_channel(Ref<Image>& r_image);

	Mode _get_layered_mode() const;

	static void save_to_ctex_format(Ref<FileAccess> f, const Ref<Image>& p_image,
		CompressMode p_compress_mode, Image::UsedChannels p_channels,
		Image::CompressMode p_compress_format, Image::CompressProfile p_compress_profile,
		float p_lossy_quality, const Image::BasisUniversalPackerParams& p_basisu_params,
		Image::BPTCFormat p_bptc_format);

	void _save_tex(Vector<Ref<Image>> p_images, const String& p_to_path, int p_compress_mode,
		float p_lossy, const Image::BasisUniversalPackerParams& p_basisu_params,
		Image::CompressMode p_vram_compression, Image::CompressProfile p_vram_compression_profile,
		Image::CompressSource p_csource, Image::UsedChannels used_channels, bool p_mipmaps,
		bool p_force_po2, Image::BPTCFormat p_bptc_format);

	String get_importer_name() const;
	String get_visible_name() const;
	void get_recognized_extensions(List<String>* p_extensions) const;
	String get_save_extension() const;
	String get_resource_type() const;
	int get_preset_count() const;
	String get_preset_name(int p_idx) const;
	String get_option_group_file() const;
	bool can_import_threaded() const { return true; }
	void update_imports();
	String get_import_settings_string() const;

	ImportTarget get_target() const { return target; }
	void set_target(ImportTarget p_target) { target = p_target; }
	void set_mode(Mode p_mode);

	ResourceImporterTexture(bool p_singleton = false);
	ResourceImporterTexture(ImportTarget p_target, bool p_singleton = false);
	~ResourceImporterTexture();
};

class Animation;
class Node;

#endif // TOOLS_ENABLED

#include "core/io/ip.hh"
#include "core/math/vector2.hh"
#include "core/io/ip.hh"
#include "core/string/ustring.hh"

using CSGBrushFace = FlatTuple<FixedArray<Vector3, 3>, FixedArray<Vector2, 3>, AABB, bool, bool, int>;
using CSGBrush = Pair<Vector<CSGBrushFace>, Vector<Ref<Material>>>;
inline void csg_brush_regen_face_aabbs(CSGBrush& r_b)
{
	for (int i = 0; i < r_b.first.size(); i++) {
		tuple_get<2>(r_b.first.write[i]) = AABB();
		tuple_get<2>(r_b.first.write[i]).position = tuple_get<0>(r_b.first[i])[0];
		tuple_get<2>(r_b.first.write[i]).expand_to(tuple_get<0>(r_b.first[i])[1]);
		tuple_get<2>(r_b.first.write[i]).expand_to(tuple_get<0>(r_b.first[i])[2]);
	}
}
void csg_brush_build_from_faces(CSGBrush& r_b, const Vector<Vector3>& p_vertices, const Vector<Vector2>& p_uvs,
	const Vector<bool>& p_smooth, const Vector<Ref<Material>>& p_materials,
	const Vector<bool>& p_invert_faces);
void csg_brush_copy_from(CSGBrush& r_b, const CSGBrush& p_brush, const Transform3D& p_xform);

#ifndef PHYSICS_3D_DISABLED

#endif // PHYSICS_3D_DISABLED

class NavigationMesh;
class NavigationMeshSourceGeometryData3D;

class CSGShape3D : public Node3D
{
public:
	enum ShapeType
	{
		SHAPE_COMBINER,
		SHAPE_BOX,
		SHAPE_SPHERE,
		SHAPE_CYLINDER,
		SHAPE_TORUS,
		SHAPE_MESH,
		SHAPE_POLYGON,
	};

	enum Operation
	{
		OPERATION_UNION,
		OPERATION_INTERSECTION,
		OPERATION_SUBTRACTION,
	};

	enum PolygonMode
	{
		POLYGON_MODE_DEPTH,
		POLYGON_MODE_SPIN,
		POLYGON_MODE_PATH,
	};

	enum PathIntervalType
	{
		PATH_INTERVAL_DISTANCE,
		PATH_INTERVAL_SUBDIVIDE,
	};

	enum PathRotation
	{
		PATH_ROTATION_POLYGON,
		PATH_ROTATION_PATH,
		PATH_ROTATION_PATH_FOLLOW,
	};

	RenderInstance3D render_instance;

private:
	ShapeType shape_type = SHAPE_BOX;
	Operation operation = OPERATION_UNION;
	CSGShape3D* parent_shape = nullptr;

	CSGBrush* brush = nullptr;
	AABB node_aabb;

	bool dirty = false;
	bool last_visible = false;
	float snap = 0.001f;

	bool autosmooth = false;
	float smoothing_angle = 50.0f;

#ifndef PHYSICS_3D_DISABLED
	bool use_collision = false;
	uint32_t collision_layer = 1;
	uint32_t collision_mask = 1;
	real_t collision_priority = 1.0;
	Ref<Shape3D> root_collision_shape;
	RID root_collision_body;
	RID root_collision_debug_instance;
	Transform3D debug_shape_old_transform;
#endif // PHYSICS_3D_DISABLED

	bool calculate_tangents = true;
	Ref<ArrayMesh> root_mesh;

	// Shared primitive fields
	bool flip_faces = false;
	bool smooth_faces = true;
	Ref<Material> material;

	// Box / Cylinder / Sphere / Torus parameters
	Vector3 size = Vector3(1, 1, 1);
	float radius = 0.5f;
	float height = 2.0f;
	float inner_radius = 0.5f;
	float outer_radius = 1.0f;
	int radial_segments = 12;
	int rings = 6;
	int sides = 8;
	int ring_sides = 6;
	bool cone = false;

	// Mesh parameters
	Ref<Mesh> mesh;

	// Polygon parameters
	Vector<Vector2> polygon;
	PolygonMode polygon_mode = POLYGON_MODE_DEPTH;
	float depth = 1.0f;
	float spin_degrees = 360.0f;
	int spin_sides = 8;
	NodePath path_node;
	PathIntervalType path_interval_type = PATH_INTERVAL_DISTANCE;
	float path_interval = 1.0f;
	float path_simplify_angle = 0.0f;
	PathRotation path_rotation = PATH_ROTATION_PATH_FOLLOW;
	bool path_rotation_accurate = false;
	bool path_local = false;
	Path3D* path = nullptr;
	bool path_continuous_u = true;
	real_t path_u_distance = 1.0;
	bool path_joined = false;

#ifndef PHYSICS_3D_DISABLED
	void _update_collision_faces();
	bool _is_debug_collision_shape_visible();
	void _update_debug_collision_shape();
	void _clear_debug_collision_shape();
	void _on_transform_changed();
	Vector<Vector3> _get_brush_collision_faces();
#endif // PHYSICS_3D_DISABLED

	CSGBrush* _create_brush_from_arrays(const Vector<Vector3>& p_vertices,
		const Vector<Vector2>& p_uv, const Vector<bool>& p_smooth,
		const Vector<Ref<Material>>& p_materials);
	CSGBrush* _build_brush();
	CSGBrush* _build_box_brush();
	CSGBrush* _build_sphere_brush();
	CSGBrush* _build_cylinder_brush();
	CSGBrush* _build_torus_brush();
	CSGBrush* _build_mesh_brush();
	CSGBrush* _build_polygon_brush();
	CSGBrush* _get_brush();

	void _make_dirty(bool p_parent_removing = false);
	void _path_exited();
	bool _is_editable_3d_polygon() const;
	bool _has_editable_3d_polygon_no_depth() const;

protected:
	void _notification(int p_what);
	VOLTAIRE_NOTIFICATION(CSGShape3D, Node3D)
	virtual void fti_update_servers_xform() override;
	PackedStringArray get_configuration_warnings() const override;

public:
	virtual bool has_render_instance() const override { return true; }
	RID get_instance() const { return render_instance.get_instance(); }
	void set_base(const RID& p_base) { render_instance.set_base(p_base); }
	RID get_base() const { return render_instance.get_base(); }

	void set_shape_type(ShapeType p_type);
	ShapeType get_shape_type() const { return shape_type; }

	void update_shape();

	void set_operation(Operation p_operation);
	Operation get_operation() const;

	Vector<Vector3> get_brush_faces();
	AABB get_aabb() const;

#ifndef PHYSICS_3D_DISABLED
	void set_use_collision(bool p_enable);
	bool is_using_collision() const;

	void set_collision_layer(uint32_t p_layer);
	uint32_t get_collision_layer() const;

	void set_collision_mask(uint32_t p_mask);
	uint32_t get_collision_mask() const;

	void set_collision_layer_value(int p_layer_number, bool p_value);
	bool get_collision_layer_value(int p_layer_number) const;

	void set_collision_mask_value(int p_layer_number, bool p_value);
	bool get_collision_mask_value(int p_layer_number) const;

	RID _get_root_collision_instance() const;

	void set_collision_priority(real_t p_priority);
	real_t get_collision_priority() const;

	void set_autosmooth(bool p_smooth);
	bool is_autosmooth() const;

	void set_smoothing_angle(const float p_angle);
	float get_smoothing_angle() const;
#endif // PHYSICS_3D_DISABLED

#ifndef DISABLE_DEPRECATED
	void set_snap(float p_snap);
	float get_snap() const;
#endif // DISABLE_DEPRECATED

	void set_calculate_tangents(bool p_calculate_tangents);
	bool is_calculating_tangents() const;

	bool is_root_shape() const;

	Ref<ArrayMesh> bake_static_mesh();
#ifndef PHYSICS_3D_DISABLED
	Ref<Shape3D> bake_collision_shape();
#endif // PHYSICS_3D_DISABLED

	Ref<TriangleMesh> generate_triangle_mesh() const;

	// Primitive / Shape parameters
	void set_flip_faces(bool p_invert);
	bool get_flip_faces() const;

	void set_smooth_faces(bool p_smooth_faces);
	bool get_smooth_faces() const;

	void set_material(const Ref<Material>& p_material);
	Ref<Material> get_material() const;

	void set_size(const Vector3& p_size);
	Vector3 get_size() const { return size; }

	void set_radius(float p_radius);
	float get_radius() const { return radius; }

	void set_height(float p_height);
	float get_height() const { return height; }

	void set_inner_radius(float p_radius);
	float get_inner_radius() const { return inner_radius; }

	void set_outer_radius(float p_radius);
	float get_outer_radius() const { return outer_radius; }

	void set_radial_segments(int p_segments);
	int get_radial_segments() const { return radial_segments; }

	void set_rings(int p_rings);
	int get_rings() const { return rings; }

	void set_sides(int p_sides);
	int get_sides() const { return sides; }

	void set_ring_sides(int p_ring_sides);
	int get_ring_sides() const { return ring_sides; }

	void set_cone(bool p_cone);
	bool is_cone() const { return cone; }

	void set_mesh(const Ref<Mesh>& p_mesh);
	Ref<Mesh> get_mesh() const { return mesh; }

	void set_polygon(const Vector<Vector2>& p_polygon);
	Vector<Vector2> get_polygon() const { return polygon; }

	void set_polygon_mode(PolygonMode p_mode);
	PolygonMode get_polygon_mode() const { return polygon_mode; }

	void set_depth(float p_depth);
	float get_depth() const { return depth; }

	void set_spin_degrees(float p_degrees);
	float get_spin_degrees() const { return spin_degrees; }

	void set_spin_sides(int p_sides);
	int get_spin_sides() const { return spin_sides; }

	void set_path_node(const NodePath& p_path);
	NodePath get_path_node() const { return path_node; }

	void set_path_interval_type(PathIntervalType p_type);
	PathIntervalType get_path_interval_type() const { return path_interval_type; }

	void set_path_interval(float p_interval);
	float get_path_interval() const { return path_interval; }

	void set_path_simplify_angle(float p_angle);
	float get_path_simplify_angle() const { return path_simplify_angle; }

	void set_path_rotation(PathRotation p_rotation);
	PathRotation get_path_rotation() const { return path_rotation; }

	void set_path_rotation_accurate(bool p_accurate);
	bool get_path_rotation_accurate() const { return path_rotation_accurate; }

	void set_path_local(bool p_local);
	bool is_path_local() const { return path_local; }

	void set_path_continuous_u(bool p_enable);
	bool is_path_continuous_u() const { return path_continuous_u; }

	void set_path_u_distance(real_t p_distance);
	real_t get_path_u_distance() const { return path_u_distance; }

	void set_path_joined(bool p_joined);
	bool is_path_joined() const { return path_joined; }

#ifndef NAVIGATION_3D_DISABLED
private:
	static RID _navmesh_source_geometry_parser;

public:
	static void navmesh_parse_init();
	static void navmesh_parse_source_geometry(const Ref<NavigationMesh>& p_navigation_mesh,
		Ref<NavigationMeshSourceGeometryData3D> p_source_geometry_data, Node* p_node);
#endif // NAVIGATION_3D_DISABLED

	CSGShape3D(ShapeType p_type = SHAPE_BOX);
	~CSGShape3D();
};

class NavigationMesh;
class NavigationMeshSourceGeometryData3D;
#ifndef PHYSICS_3D_DISABLED
class PhysicsMaterial;
#endif // PHYSICS_3D_DISABLED

class GridMap : public Node3D
{
	enum DebugVisibilityMode
	{
		DEBUG_VISIBILITY_MODE_DEFAULT,
		DEBUG_VISIBILITY_MODE_FORCE_SHOW,
		DEBUG_VISIBILITY_MODE_FORCE_HIDE,
	};

	enum
	{
		MAP_DIRTY_TRANSFORMS = 1,
		MAP_DIRTY_INSTANCES = 2,
	};

	union IndexKey
	{
		int16_t coords[3];
		uint64_t key = 0;

		static uint32_t hash(const IndexKey& p_key) { return hash_one_uint64(p_key.key); }

		_FORCE_INLINE_ bool operator<(const IndexKey& p_key) const { return key < p_key.key; }

		_FORCE_INLINE_ bool operator==(const IndexKey& p_key) const { return key == p_key.key; }

		_FORCE_INLINE_ operator Vector3i() const { return Vector3i(coords[0], coords[1], coords[2]); }

		uint32_t hash() const { return operator Vector3i().hash(); }

		IndexKey(Vector3i p_vector)
		{
			coords[0] = (int16_t)p_vector.x;
			coords[1] = (int16_t)p_vector.y;
			coords[2] = (int16_t)p_vector.z;
		}

		IndexKey() {}
	};

	using Cell = uint32_t;
	using Octant = FlatTuple<HashSet<IndexKey>, RID, RID, RID, Ref<ArrayMesh>, bool, RID>;

	union OctantKey
	{
		int16_t coords[4];
		uint64_t key = 0;

		static uint32_t hash(const OctantKey& p_key) { return hash_one_uint64(p_key.key); }

		_FORCE_INLINE_ bool operator==(const OctantKey& p_key) const { return key == p_key.key; }

		OctantKey() {}
	};

	OctantKey get_octant_key_from_index_key(const IndexKey& p_index_key) const;
	OctantKey get_octant_key_from_cell_coords(const Vector3i& p_cell_coords) const;

#ifndef PHYSICS_3D_DISABLED
	uint32_t collision_layer = 1;
	uint32_t collision_mask = 1;
	real_t collision_priority = 1.0;
	DebugVisibilityMode collision_visibility_mode = DEBUG_VISIBILITY_MODE_DEFAULT;
	Ref<PhysicsMaterial> physics_material;
#endif // PHYSICS_3D_DISABLED
	bool bake_navigation = false;
	RID map_override;

	Transform3D last_transform;

	bool _in_tree = false;
	Vector3 cell_size = Vector3(2, 2, 2);
	int octant_size = 8;
	bool center_x = true;
	bool center_y = true;
	bool center_z = true;
	float cell_scale = 1.0;

	bool recreating_octants = false;

	Ref<MeshLibrary> mesh_library;

	HashMap<OctantKey, Octant*, OctantKey> octant_map;
	HashMap<IndexKey, Cell, IndexKey> cell_map;

	void _recreate_octant_data();


	_FORCE_INLINE_ Vector3 _octant_get_offset(const OctantKey& p_key) const
	{
		return Vector3(p_key.coords[0], p_key.coords[1], p_key.coords[2]) * cell_size * octant_size;
	}

#ifndef PHYSICS_3D_DISABLED
	void _update_physics_bodies_collision_properties();
	void _update_physics_bodies_characteristics();
#endif // PHYSICS_3D_DISABLED
	void _octant_enter_world(const OctantKey& p_key);
	void _octant_exit_world(const OctantKey& p_key);
	bool _octant_update(const OctantKey& p_key);
	void _octant_clean_up(const OctantKey& p_key);
	void _octant_transform(const OctantKey& p_key);
#if defined(DEBUG_ENABLED) && !defined(NAVIGATION_3D_DISABLED)
	void _update_octant_navigation_debug_edge_connections_mesh(const OctantKey& p_key);
	void _navigation_map_changed(RID p_map);
	void _update_navigation_debug_edge_connections();
#endif // defined(DEBUG_ENABLED) && !defined(NAVIGATION_3D_DISABLED)
	bool awaiting_update = false;

	void _queue_octants_dirty();
	void _update_octants_callback();

#ifndef DISABLE_DEPRECATED
	void resource_changed(const Ref<Resource>& p_res);
#endif

	void _clear_internal();

	Vector3 _get_offset() const;

	Vector<RID> baked_meshes;

	bool debug_show_octants = false;
	Color debug_octant_color = Color(1.0, 1.0, 1.0, 1.0);
#ifdef DEBUG_ENABLED
	bool debug_dirty = false;
	Ref<StandardMaterial3D> debug_octant_line_material;

	void _debug_update();
	void _debug_update_octants();
	void _debug_clear_octants();

	RID debug_octant_line_mesh_rid;

	using OctantDebug = Pair<RID, RID>;

	HashMap<OctantKey, OctantDebug*, OctantKey> debug_octant_map;

#endif // DEBUG_ENABLED

protected:
	void _notification(int p_what);
	VOLTAIRE_NOTIFICATION(GridMap, Node3D)
	void _update_visibility();

public:
	enum
	{
		INVALID_CELL_ITEM = -1
	};

#ifndef PHYSICS_3D_DISABLED
	void set_collision_layer(uint32_t p_layer);
	uint32_t get_collision_layer() const;

	void set_collision_mask(uint32_t p_mask);
	uint32_t get_collision_mask() const;

	void set_collision_layer_value(int p_layer_number, bool p_value);
	bool get_collision_layer_value(int p_layer_number) const;

	void set_collision_mask_value(int p_layer_number, bool p_value);
	bool get_collision_mask_value(int p_layer_number) const;

	void set_collision_priority(real_t p_priority);
	real_t get_collision_priority() const;

	void set_collision_visibility_mode(DebugVisibilityMode p_visibility_mode);
	DebugVisibilityMode get_collision_visibility_mode() const;

	void set_physics_material(Ref<PhysicsMaterial> p_material);
	Ref<PhysicsMaterial> get_physics_material() const;

#endif // PHYSICS_3D_DISABLED

	void set_bake_navigation(bool p_bake_navigation);
	bool is_baking_navigation();

#ifndef NAVIGATION_3D_DISABLED
	void set_navigation_map(RID p_navigation_map);
	RID get_navigation_map() const;
#endif // NAVIGATION_3D_DISABLED

	void set_mesh_library(const Ref<MeshLibrary>& p_mesh_library);
	Ref<MeshLibrary> get_mesh_library() const;

	void set_cell_size(const Vector3& p_size);
	Vector3 get_cell_size() const;

	void set_octant_size(int p_size);
	int get_octant_size() const;

	void set_center_x(bool p_enable);
	bool get_center_x() const;
	void set_center_y(bool p_enable);
	bool get_center_y() const;
	void set_center_z(bool p_enable);
	bool get_center_z() const;

	void set_cell_item(const Vector3i& p_position, int p_item, int p_rot = 0);
	int get_cell_item(const Vector3i& p_position) const;
	int get_cell_item_orientation(const Vector3i& p_position) const;
	Basis get_cell_item_basis(const Vector3i& p_position) const;
	Basis get_basis_with_orthogonal_index(int p_index) const;
	int get_orthogonal_index_from_basis(const Basis& p_basis) const;

	Vector3i local_to_map(const Vector3& p_local_position) const;
	Vector3 map_to_local(const Vector3i& p_map_position) const;

	void set_cell_scale(float p_scale);
	float get_cell_scale() const;

	TypedArray<Vector3i> get_used_cells() const;
	TypedArray<Vector3i> get_used_cells_by_item(int p_item) const;

	TypedArray<Vector3i> get_used_octants() const;
	TypedArray<Vector3i> get_used_octants_by_item(int p_item) const;

	TypedArray<Vector3i> get_used_cells_in_octant(const Vector3i& p_octant_coords) const;
	TypedArray<Vector3i> get_used_cells_in_octant_by_item(
		const Vector3i& p_octant_coords, int p_item) const;

	// Fastpath functions for native modules that do not use Variant/TypedArray.
	LocalVector<IndexKey> get_index_keys_in_bounds(
		const AABB& p_bounds, bool p_used_only = true) const;
	LocalVector<OctantKey> get_octant_keys_in_bounds(
		const AABB& p_bounds, bool p_used_only = true) const;

	TypedArray<Vector3i> get_octants_in_bounds(const AABB& p_bounds) const;
	TypedArray<Vector3i> get_used_octants_in_bounds(const AABB& p_bounds) const;

	Vector3i get_octant_coords_from_cell_coords(const Vector3i& p_cell_coords) const;

#ifndef PHYSICS_3D_DISABLED
	RID get_physics_body_from_octant_coord(const Vector3i& p_octant_coords) const;
#endif

	void clear_baked_meshes();
	void make_baked_meshes(bool p_gen_lightmap_uv = false, float p_lightmap_uv_texel_size = 0.1);

	void clear();

	RID get_bake_mesh_instance(int p_idx);

	void set_debug_show_octants(bool p_enable);
	bool get_debug_show_octants() const;

	void set_debug_octant_color(const Color& p_color);
	Color get_debug_octant_color() const;

#ifndef NAVIGATION_3D_DISABLED
private:
	static RID _navmesh_source_geometry_parser;
#endif // NAVIGATION_3D_DISABLED

public:
#ifndef NAVIGATION_3D_DISABLED
	static void navmesh_parse_init();
	static void navmesh_parse_source_geometry(const Ref<NavigationMesh>& p_navigation_mesh,
		Ref<NavigationMeshSourceGeometryData3D> p_source_geometry_data, Node* p_node);
#endif // NAVIGATION_3D_DISABLED

	GridMap();
	~GridMap();
};

#endif // SCENE_GUI_EDITORS_3D_H
