/**************************************************************************/
/*  scene_nodes_3d_gui.h                                                  */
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
#include "scene/main/scene_tree.h"
#endif

#ifndef SCENE_NODES_3D_GUI_H
#define SCENE_NODES_3D_GUI_H

class Font;
class StyleBox;
class ThemeOwner;
class ThemeContext;

class Window : public Viewport
{
public:
	// Keep synced with enum hint for `mode` property.
	enum Mode
	{
		MODE_WINDOWED = DisplayServerEnums::WINDOW_MODE_WINDOWED,
		MODE_MINIMIZED = DisplayServerEnums::WINDOW_MODE_MINIMIZED,
		MODE_MAXIMIZED = DisplayServerEnums::WINDOW_MODE_MAXIMIZED,
		MODE_FULLSCREEN = DisplayServerEnums::WINDOW_MODE_FULLSCREEN,
		MODE_EXCLUSIVE_FULLSCREEN = DisplayServerEnums::WINDOW_MODE_EXCLUSIVE_FULLSCREEN,
	};

	enum Flags
	{
		FLAG_RESIZE_DISABLED = DisplayServerEnums::WINDOW_FLAG_RESIZE_DISABLED,
		FLAG_BORDERLESS = DisplayServerEnums::WINDOW_FLAG_BORDERLESS,
		FLAG_ALWAYS_ON_TOP = DisplayServerEnums::WINDOW_FLAG_ALWAYS_ON_TOP,
		FLAG_TRANSPARENT = DisplayServerEnums::WINDOW_FLAG_TRANSPARENT,
		FLAG_NO_FOCUS = DisplayServerEnums::WINDOW_FLAG_NO_FOCUS,
		FLAG_POPUP = DisplayServerEnums::WINDOW_FLAG_POPUP,
		FLAG_EXTEND_TO_TITLE = DisplayServerEnums::WINDOW_FLAG_EXTEND_TO_TITLE,
		FLAG_MOUSE_PASSTHROUGH = DisplayServerEnums::WINDOW_FLAG_MOUSE_PASSTHROUGH,
		FLAG_SHARP_CORNERS = DisplayServerEnums::WINDOW_FLAG_SHARP_CORNERS,
		FLAG_EXCLUDE_FROM_CAPTURE = DisplayServerEnums::WINDOW_FLAG_EXCLUDE_FROM_CAPTURE,
		FLAG_POPUP_WM_HINT = DisplayServerEnums::WINDOW_FLAG_POPUP_WM_HINT,
		FLAG_MINIMIZE_DISABLED = DisplayServerEnums::WINDOW_FLAG_MINIMIZE_DISABLED,
		FLAG_MAXIMIZE_DISABLED = DisplayServerEnums::WINDOW_FLAG_MAXIMIZE_DISABLED,
		FLAG_MAX = DisplayServerEnums::WINDOW_FLAG_MAX,
	};

	enum ContentScaleMode
	{
		CONTENT_SCALE_MODE_DISABLED,
		CONTENT_SCALE_MODE_CANVAS_ITEMS,
		CONTENT_SCALE_MODE_VIEWPORT,
	};

	enum ContentScaleAspect
	{
		CONTENT_SCALE_ASPECT_IGNORE,
		CONTENT_SCALE_ASPECT_KEEP,
		CONTENT_SCALE_ASPECT_KEEP_WIDTH,
		CONTENT_SCALE_ASPECT_KEEP_HEIGHT,
		CONTENT_SCALE_ASPECT_EXPAND,
	};

	enum ContentScaleStretch
	{
		CONTENT_SCALE_STRETCH_FRACTIONAL,
		CONTENT_SCALE_STRETCH_INTEGER,
	};

	enum LayoutDirection
	{
		LAYOUT_DIRECTION_INHERITED,
		LAYOUT_DIRECTION_APPLICATION_LOCALE,
		LAYOUT_DIRECTION_LTR,
		LAYOUT_DIRECTION_RTL,
		LAYOUT_DIRECTION_SYSTEM_LOCALE,
		LAYOUT_DIRECTION_MAX,
#ifndef DISABLE_DEPRECATED
		LAYOUT_DIRECTION_LOCALE = LAYOUT_DIRECTION_APPLICATION_LOCALE,
#endif // DISABLE_DEPRECATED
	};

	enum
	{
		DEFAULT_WINDOW_SIZE = 100,
	};

	// Keep synced with enum hint for `initial_position` property and
	// `display/window/size/initial_position_type` project setting.
	enum WindowInitialPosition
	{
		WINDOW_INITIAL_POSITION_ABSOLUTE,
		WINDOW_INITIAL_POSITION_CENTER_PRIMARY_SCREEN,
		WINDOW_INITIAL_POSITION_CENTER_MAIN_WINDOW_SCREEN,
		WINDOW_INITIAL_POSITION_CENTER_OTHER_SCREEN,
		WINDOW_INITIAL_POSITION_CENTER_SCREEN_WITH_MOUSE_FOCUS,
		WINDOW_INITIAL_POSITION_CENTER_SCREEN_WITH_KEYBOARD_FOCUS,
	};

private:
	DisplayServerEnums::WindowID window_id = DisplayServerEnums::INVALID_WINDOW_ID;
	bool initialized = false;

	String title;
	String displayed_title;
	mutable int current_screen = 0;
	mutable Point2i position;
	mutable Size2i size = Size2i(DEFAULT_WINDOW_SIZE, DEFAULT_WINDOW_SIZE);
	mutable Size2i min_size;
	mutable Size2i max_size;
	mutable Vector<Vector2> mpath;
	mutable Mode mode = MODE_WINDOWED;
	mutable Mode toggle_fullscreen_previous_mode = mode;
	mutable bool flags[FLAG_MAX] = {};
	bool visible = true;
	bool focused = false;
	WindowInitialPosition initial_position = WINDOW_INITIAL_POSITION_ABSOLUTE;
	bool force_native = false;

	mutable bool hdr_output_requested = false;

	void _update_viewport_for_hdr_output();

	bool fullscreen_shortcut_enabled = false;
	bool transient = false;
	bool transient_to_focused = false;
	bool exclusive = false;
	bool wrap_controls = false;
	bool updating_child_controls = false;
	bool updating_embedded_window = false;
	bool clamp_to_embedder = false;
	bool unparent_when_invisible = false;
	bool keep_title_visible = false;

	LayoutDirection layout_dir = LAYOUT_DIRECTION_INHERITED;

	void _update_child_controls();
	void _update_embedded_window();

	Size2i content_scale_size;
	ContentScaleMode content_scale_mode = CONTENT_SCALE_MODE_DISABLED;
	ContentScaleAspect content_scale_aspect = CONTENT_SCALE_ASPECT_IGNORE;
	ContentScaleStretch content_scale_stretch = CONTENT_SCALE_STRETCH_FRACTIONAL;
	real_t content_scale_factor = 1.0;

	RID accessibility_title_element;
	RID accessibility_announcement_element;
	String announcement;
	String accessibility_name;
	String accessibility_description;

	void _make_window();
	void _clear_window();
	void _update_from_window();
	void _accessibility_notify_enter(Node* p_node);
	void _accessibility_notify_exit(Node* p_node);

	void _accessibility_activate();
	void _accessibility_deactivate();

	bool _try_parent_dialog(Node* p_from_node);

	Size2i max_size_used;

	Rect2i nonclient_area;

	Size2i _clamp_limit_size(const Size2i& p_limit_size);
	Size2i _clamp_window_size(const Size2i& p_size);
	void _validate_limit_size();
	void _update_viewport_size();
	void _update_window_size();

	void _propagate_window_notification(Node* p_node, int p_notification);

	void _update_window_callbacks();

	Window* transient_parent = nullptr;
	Window* exclusive_child = nullptr;
	HashSet<Window*> transient_children;

	void _clear_transient();
	void _make_transient();
	void _set_transient_exclusive_child(bool p_clear_invalid = false);

	static Window* focused_window;

	ThemeOwner* theme_owner = nullptr;
	Ref<Theme> theme;
	String theme_type_variation;

	bool bulk_theme_override = false;
	Theme::ThemeIconMap theme_icon_override;
	Theme::ThemeStyleMap theme_style_override;
	Theme::ThemeFontMap theme_font_override;
	Theme::ThemeFontSizeMap theme_font_size_override;
	Theme::ThemeColorMap theme_color_override;
	Theme::ThemeConstantMap theme_constant_override;

	mutable HashMap<String, Theme::ThemeIconMap> theme_icon_cache;
	mutable HashMap<String, Theme::ThemeStyleMap> theme_style_cache;
	mutable HashMap<String, Theme::ThemeFontMap> theme_font_cache;
	mutable HashMap<String, Theme::ThemeFontSizeMap> theme_font_size_cache;
	mutable HashMap<String, Theme::ThemeColorMap> theme_color_cache;
	mutable HashMap<String, Theme::ThemeConstantMap> theme_constant_cache;

	void _theme_changed();
	void _notify_theme_override_changed();
	void _invalidate_theme_cache();

		Ref<StyleBox> tc_embedded_border;
		Ref<StyleBox> tc_embedded_unfocused_border;

		Ref<Font> tc_title_font;
		int tc_title_font_size = 0;
		Color tc_title_color;
		int tc_title_height = 0;
		Color tc_title_outline_modulate;
		int tc_title_outline_size = 0;

		Ref<Texture2D> tc_close;
		Ref<Texture2D> tc_close_pressed;
		int tc_close_h_offset = 0;
		int tc_close_v_offset = 0;

		int tc_resize_margin = 0;

	void _settings_changed();

	Viewport* embedder = nullptr;

	Transform2D window_transform;

	friend class Viewport; // friend back, can call the methods below

	void _window_input(const InputEvent& p_ev);
	void _window_input_text(const String& p_text, bool p_emit_signal = false);
	void _window_drop_files(const Vector<String>& p_files);
	void _rect_changed_callback(const Rect2i& p_callback);
	void _event_callback(DisplayServerEnums::WindowEvent p_event);
	virtual bool _can_consume_input_events() const override;

	bool mouse_in_window = false;
	void _update_mouse_over(Vector2 p_pos) override;
	void _mouse_leave_viewport() override;

	void _update_displayed_title();

	static int root_layout_direction;

protected:
	virtual void _popup_base(const Rect2i& p_screen_rect = Rect2i());

	virtual void _pre_popup(const Size2i& p_size) {
	} // Called after "about_to_popup", but before window is shown.

	virtual Rect2i _popup_adjust_rect() const { return Rect2i(); }

	virtual void _post_popup() {}

	virtual void _update_theme_item_cache();

	virtual void _input_from_window(const InputEvent& p_event) {}

	void _notification(int p_what);
	VOLTAIRE_NOTIFICATION(Window, Viewport)
	static void _bind_methods();

	virtual void add_child_notify(Node* p_child) override;
	virtual void remove_child_notify(Node* p_child) override;

	virtual String _get_accessibility_name() const;

public:
	enum
	{
		NOTIFICATION_VISIBILITY_CHANGED = 30,
		NOTIFICATION_POST_POPUP = 31,
		NOTIFICATION_THEME_CHANGED = 32
	};

	PackedStringArray get_accessibility_configuration_warnings() const;

	static void set_root_layout_direction(int p_root_dir);
	static Window* get_from_id(DisplayServerEnums::WindowID p_window_id);

	RID get_accessibility_element() const override;
	virtual RID get_focused_accessibility_element() const override;

	void set_title(const String& p_title);
	String get_title() const;
	String get_displayed_title() const;

	void set_initial_position(WindowInitialPosition p_initial_position);
	WindowInitialPosition get_initial_position() const;

	void set_force_native(bool p_force_native);
	bool get_force_native() const;

	void set_current_screen(int p_screen);
	int get_current_screen() const;

	void set_position(const Point2i& p_position);
	Point2i get_position() const;
	void move_to_center();

	void set_size(const Size2i& p_size);
	Size2i get_size() const;
	void reset_size();

	Point2i get_position_with_decorations() const;
	Size2i get_size_with_decorations() const;

	void set_max_size(const Size2i& p_max_size);
	Size2i get_max_size() const;

	void set_min_size(const Size2i& p_min_size);
	Size2i get_min_size() const;

	void set_mode(Mode p_mode);
	Mode get_mode() const;

	void set_fullscreen_shortcut_enabled(bool p_enabled);
	bool is_fullscreen_shortcut_enabled() const;

	void set_flag(Flags p_flag, bool p_enabled);
	bool get_flag(Flags p_flag) const;

	bool is_popup() const;

	void set_hdr_output_requested(bool p_enabled);
	bool is_hdr_output_requested() const;
	float get_output_max_linear_value() const;

	bool is_maximize_allowed() const;

	void request_attention();
	void set_taskbar_progress_value(float p_value);
	void set_taskbar_progress_state(DisplayServerEnums::ProgressState p_state);
#ifndef DISABLE_DEPRECATED
	void move_to_foreground();
#endif // DISABLE_DEPRECATED

	virtual void set_visible(bool p_visible);
	bool is_visible() const;

	void update_mouse_cursor_state() override;

	void show();
	void hide();
	void activate_standalone_viewport(const Size2i& p_size);
#ifndef VOLTAIRE_GAME_MODULE
	void activate_offscreen_preview(const Size2i& p_size, RID p_parent_viewport = RID());
#endif

	void set_transient(bool p_transient);
	bool is_transient() const;

	void set_transient_to_focused(bool p_transient_to_focused);
	bool is_transient_to_focused() const;

	void set_exclusive(bool p_exclusive);
	bool is_exclusive() const;

	void set_clamp_to_embedder(bool p_enable);
	bool is_clamped_to_embedder() const;

	void set_unparent_when_invisible(bool p_unparent);

	bool is_in_edited_scene_root() const;

	bool can_draw() const;

	void set_ime_active(bool p_active);
	void set_ime_position(const Point2i& p_pos);

	bool is_embedded() const;
	Viewport* get_embedder() const;

	void set_content_scale_size(const Size2i& p_size);
	Size2i get_content_scale_size() const;

	void set_content_scale_mode(ContentScaleMode p_mode);
	ContentScaleMode get_content_scale_mode() const;

	void set_content_scale_aspect(ContentScaleAspect p_aspect);
	ContentScaleAspect get_content_scale_aspect() const;

	void set_content_scale_stretch(ContentScaleStretch p_stretch);
	ContentScaleStretch get_content_scale_stretch() const;

	void set_keep_title_visible(bool p_title_visible);
	bool get_keep_title_visible() const;

	void set_content_scale_factor(real_t p_factor);
	real_t get_content_scale_factor() const;

	void set_nonclient_area(const Rect2i& p_rect);
	Rect2i get_nonclient_area() const;

	void set_mouse_passthrough_polygon(const Vector<Vector2>& p_region);
	Vector<Vector2> get_mouse_passthrough_polygon() const;

	void set_wrap_controls(bool p_enable);
	bool is_wrapping_controls() const;
	void child_controls_changed();

	Window* get_exclusive_child() const { return exclusive_child; }

	const HashSet<Window*>& get_transient_children() const { return transient_children; }

	Window* get_parent_visible_window() const;
	Window* get_non_popup_window() const;
	Viewport* get_parent_viewport() const;

	void popup(const Rect2i& p_screen_rect = Rect2i());
	void popup_on_parent(const Rect2i& p_parent_rect);
	void popup_centered(const Size2i& p_minsize = Size2i());
	void popup_centered_ratio(float p_ratio = 0.8);
	void popup_centered_clamped(const Size2i& p_size = Size2i(), float p_fallback_ratio = 0.75);

	void popup_exclusive(Node* p_from_node, const Rect2i& p_screen_rect = Rect2i());
	void popup_exclusive_on_parent(Node* p_from_node, const Rect2i& p_parent_rect);
	void popup_exclusive_centered(Node* p_from_node, const Size2i& p_minsize = Size2i());
	void popup_exclusive_centered_ratio(Node* p_from_node, float p_ratio = 0.8);
	void popup_exclusive_centered_clamped(
		Node* p_from_node, const Size2i& p_size = Size2i(), float p_fallback_ratio = 0.75);

	Rect2i fit_rect_in_parent(Rect2i p_rect, const Rect2i& p_parent_rect) const;
	Size2 get_contents_minimum_size() const;
	Size2 get_clamped_minimum_size() const;

	void grab_focus();
	bool has_focus() const;
	bool has_focus_or_active_popup() const;

	void start_drag();
	void start_resize(DisplayServerEnums::WindowResizeEdge p_edge);

	Rect2i get_usable_parent_rect() const;

	void set_accessibility_name(const String& p_name);
	String get_accessibility_name() const;

	void set_accessibility_description(const String& p_description);
	String get_accessibility_description() const;

	void accessibility_announcement(const String& p_announcement);

	virtual Transform2D get_accessibility_transform() const override;

	// Internationalization.

	void set_layout_direction(LayoutDirection p_direction);
	LayoutDirection get_layout_direction() const;
	bool is_layout_rtl() const;

#ifndef DISABLE_DEPRECATED
	void set_use_font_oversampling(bool p_oversampling);
	bool is_using_font_oversampling() const;

	void set_auto_translate(bool p_enable);
	bool is_auto_translating() const;
#endif

	// Theming.

	void set_theme_owner_node(Node* p_node);
	Node* get_theme_owner_node() const;
	bool has_theme_owner_node() const;

	void set_theme_context(ThemeContext* p_context, bool p_propagate = true);

	void set_theme(const Ref<Theme>& p_theme);
	Ref<Theme> get_theme() const;

	void set_theme_type_variation(const String& p_theme_type);
	String get_theme_type_variation() const;

	void begin_bulk_theme_override();
	void end_bulk_theme_override();

	void add_theme_icon_override(const String& p_name, const Ref<Texture2D>& p_icon);
	void add_theme_style_override(const String& p_name, const Ref<StyleBox>& p_style);
	void add_theme_font_override(const String& p_name, const Ref<Font>& p_font);
	void add_theme_font_size_override(const String& p_name, int p_font_size);
	void add_theme_color_override(const String& p_name, const Color& p_color);
	void add_theme_constant_override(const String& p_name, int p_constant);

	void remove_theme_icon_override(const String& p_name);
	void remove_theme_style_override(const String& p_name);
	void remove_theme_font_override(const String& p_name);
	void remove_theme_font_size_override(const String& p_name);
	void remove_theme_color_override(const String& p_name);
	void remove_theme_constant_override(const String& p_name);

	Ref<Texture2D> get_theme_icon(
		const String& p_name, const String& p_theme_type = String()) const;
	Ref<StyleBox> get_theme_stylebox(
		const String& p_name, const String& p_theme_type = String()) const;
	Ref<Font> get_theme_font(
		const String& p_name, const String& p_theme_type = String()) const;
	int get_theme_font_size(
		const String& p_name, const String& p_theme_type = String()) const;
	Color get_theme_color(
		const String& p_name, const String& p_theme_type = String()) const;
	int get_theme_constant(
		const String& p_name, const String& p_theme_type = String()) const;
#ifdef TOOLS_ENABLED
	Ref<Texture2D> get_editor_theme_icon(const String& p_name) const;
#endif

	bool has_theme_icon_override(const String& p_name) const;
	bool has_theme_stylebox_override(const String& p_name) const;
	bool has_theme_font_override(const String& p_name) const;
	bool has_theme_font_size_override(const String& p_name) const;
	bool has_theme_color_override(const String& p_name) const;
	bool has_theme_constant_override(const String& p_name) const;

	bool has_theme_icon(
		const String& p_name, const String& p_theme_type = String()) const;
	bool has_theme_stylebox(
		const String& p_name, const String& p_theme_type = String()) const;
	bool has_theme_font(
		const String& p_name, const String& p_theme_type = String()) const;
	bool has_theme_font_size(
		const String& p_name, const String& p_theme_type = String()) const;
	bool has_theme_color(
		const String& p_name, const String& p_theme_type = String()) const;
	bool has_theme_constant(
		const String& p_name, const String& p_theme_type = String()) const;

	float get_theme_default_base_scale() const;
	Ref<Font> get_theme_default_font() const;
	int get_theme_default_font_size() const;

	virtual Transform2D get_final_transform() const override;
	virtual Transform2D get_screen_transform_internal(
		bool p_absolute_position = false) const override;
	virtual Transform2D get_popup_base_transform() const override;
	virtual Transform2D get_popup_base_transform_native() const override;
	virtual Viewport* get_section_root_viewport() const override;
	virtual bool is_attached_in_viewport() const override;

	Rect2i get_parent_rect() const;
	virtual DisplayServerEnums::WindowID get_window_id() const override;

	static Window* get_focused_window() { return focused_window; }

	virtual Size2 _get_contents_minimum_size() const;

	Window();
	~Window() = default;
};

#include "core/os/os.h"

class Button;
class ButtonGroup;

class Button : public Control
{
public:
	enum ActionMode
	{
		ACTION_MODE_BUTTON_PRESS,
		ACTION_MODE_BUTTON_RELEASE,
	};

	enum DrawMode
	{
		DRAW_NORMAL,
		DRAW_PRESSED,
		DRAW_HOVER,
		DRAW_DISABLED,
		DRAW_HOVER_PRESSED,
	};

	enum Style
	{
		STYLE_STANDARD,
		STYLE_CHECK_BOX,
		STYLE_CHECK_BUTTON,
		STYLE_LINK,
		STYLE_TEXTURE,
		STYLE_COLOR_SWATCH,
	};

	enum UnderlineMode
	{
		UNDERLINE_MODE_ALWAYS,
		UNDERLINE_MODE_ON_HOVER,
		UNDERLINE_MODE_NEVER,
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

	uint32_t button_mask = 0;
	int click_margin = 0;
	int touch_index = -1;
	ActionMode action_mode = ACTION_MODE_BUTTON_RELEASE;

	bool toggle_mode = false;
	bool shortcut_in_tooltip = true;
	bool was_mouse_pressed = false;
	bool keep_pressed_outside = false;
	bool shortcut_feedback = true;
	bool in_shortcut_feedback = false;

	bool button_pressed = false;
	bool hovering = false;
	bool press_attempt = false;
	bool pressing_inside = false;
	bool pressed_down_with_focus = false;
	bool disabled = false;

	Ref<Shortcut> shortcut;
	Ref<ButtonGroup> button_group;
	Ref<Texture2D> tex_normal;
	Ref<Texture2D> tex_pressed;
	Ref<Texture2D> tex_hover;
	Ref<Texture2D> tex_disabled;
	Ref<Texture2D> tex_focused;
	Ref<BitMap> tex_click_mask;
	StretchMode tex_stretch_mode = STRETCH_KEEP;
	Rect2 tex_texture_region;
	Rect2 tex_position_rect;
	bool tex_ignore_texture_size = false;
	bool tex_tile = false;
	bool tex_hflip = false;
	bool tex_vflip = false;

private:
	Style style = STYLE_STANDARD;
	bool flat = false;
	String text;
	String xl_text;
	Ref<TextParagraph> text_buf;
	Ref<TextLine> link_text_buf;

	UnderlineMode underline_mode = UNDERLINE_MODE_ALWAYS;
	String uri;
	Color swatch_color;

	String language;
	TextDirection text_direction = TEXT_DIRECTION_AUTO;
	TextServer::AutowrapMode autowrap_mode = TextServer::AUTOWRAP_OFF;
	uint32_t autowrap_flags_trim = TextServer::BREAK_TRIM_END_EDGE_SPACES;
	TextServer::OverrunBehavior overrun_behavior = TextServer::OVERRUN_NO_TRIMMING;

	Ref<Texture2D> icon;
	bool expand_icon = false;
	bool clip_text = false;
	HorizontalAlignment alignment = HORIZONTAL_ALIGNMENT_CENTER;
	HorizontalAlignment horizontal_icon_alignment = HORIZONTAL_ALIGNMENT_LEFT;
	VerticalAlignment vertical_icon_alignment = VERTICAL_ALIGNMENT_CENTER;
	float _internal_margin[4] = {};

		Ref<StyleBox> tc_normal;
		Ref<StyleBox> tc_normal_mirrored;
		Ref<StyleBox> tc_pressed;
		Ref<StyleBox> tc_pressed_mirrored;
		Ref<StyleBox> tc_hover;
		Ref<StyleBox> tc_hover_mirrored;
		Ref<StyleBox> tc_hover_pressed;
		Ref<StyleBox> tc_hover_pressed_mirrored;
		Ref<StyleBox> tc_disabled;
		Ref<StyleBox> tc_disabled_mirrored;
		Ref<StyleBox> tc_focus;

		Size2 tc_max_style_size;
		float tc_style_margin_left = 0;
		float tc_style_margin_right = 0;
		float tc_style_margin_top = 0;
		float tc_style_margin_bottom = 0;

		bool tc_align_to_largest_stylebox = false;

		Color tc_font_color;
		Color tc_font_focus_color;
		Color tc_font_pressed_color;
		Color tc_font_hover_color;
		Color tc_font_hover_pressed_color;
		Color tc_font_disabled_color;

		Ref<Font> tc_font;
		int tc_font_size = 0;
		int tc_outline_size = 0;
		Color tc_font_outline_color;

		Color tc_icon_normal_color;
		Color tc_icon_focus_color;
		Color tc_icon_pressed_color;
		Color tc_icon_hover_color;
		Color tc_icon_hover_pressed_color;
		Color tc_icon_disabled_color;

		Ref<Texture2D> tc_icon;

		Ref<Texture2D> tc_checked;
		Ref<Texture2D> tc_unchecked;
		Ref<Texture2D> tc_checked_disabled;
		Ref<Texture2D> tc_unchecked_disabled;
		Ref<Texture2D> tc_checked_mirrored;
		Ref<Texture2D> tc_unchecked_mirrored;
		Ref<Texture2D> tc_checked_disabled_mirrored;
		Ref<Texture2D> tc_unchecked_disabled_mirrored;
		Ref<Texture2D> tc_radio_checked;
		Ref<Texture2D> tc_radio_unchecked;
		Ref<Texture2D> tc_radio_checked_disabled;
		Ref<Texture2D> tc_radio_unchecked_disabled;

		Color tc_check_checked_color = Color(1, 1, 1);
		Color tc_check_unchecked_color = Color(1, 1, 1);

		int tc_h_separation = 0;
		int tc_check_v_offset = 0;
		int tc_underline_spacing = 0;
		int tc_icon_max_width = 0;
		int tc_line_spacing = 0;

	void _shape(Ref<TextParagraph> p_paragraph = Ref<TextParagraph>(), String p_text = "") const;
	void _update_style_margins(const Ref<StyleBox>& p_stylebox);
	Size2 _get_check_icon_size() const;

protected:
	virtual void _update_theme_item_cache() override;

	void _set_internal_margin(Side p_side, float p_value);
	virtual void _queue_update_size_cache();
	virtual String _get_translated_text(const String& p_text) const;

	Size2 _fit_icon_size(const Size2& p_size) const;
	Ref<StyleBox> _get_current_stylebox() const;
	Size2 _get_largest_stylebox_size() const;
	void _notification(int p_what);
	VOLTAIRE_NOTIFICATION(Button, Control)

	virtual String _get_accessibility_name() const override;

public:
	Style get_style() const { return style; }
	void set_style(Style p_style);

	DrawMode get_draw_mode() const;
	bool is_pressed() const { return toggle_mode ? button_pressed : press_attempt; }
	bool is_pressing() const { return press_attempt; }
	bool is_hovered() const { return hovering; }
	bool is_disabled() const { return disabled; }
	bool is_radio() const { return button_group.is_valid(); }

	void set_pressed(bool p_pressed);
	void set_pressed_no_signal(bool p_pressed);
	void set_toggle_mode(bool p_on);
	bool is_toggle_mode() const { return toggle_mode; }
	void set_disabled(bool p_disabled);

	void set_shortcut_in_tooltip(bool p_on);
	bool is_shortcut_in_tooltip_enabled() const { return shortcut_in_tooltip; }

	void set_action_mode(ActionMode p_mode) { action_mode = p_mode; }
	ActionMode get_action_mode() const { return action_mode; }

	void set_keep_pressed_outside(bool p_on) { keep_pressed_outside = p_on; }
	bool is_keep_pressed_outside() const { return keep_pressed_outside; }

	void set_shortcut_feedback(bool p_enable) { shortcut_feedback = p_enable; }
	bool is_shortcut_feedback() const { return shortcut_feedback; }

	void set_button_mask(uint32_t p_mask) { button_mask = p_mask; }
	uint32_t get_button_mask() const { return button_mask; }

	void set_shortcut(const Ref<Shortcut>& p_shortcut);
	Ref<Shortcut> get_shortcut() const { return shortcut; }

	void set_button_group(const Ref<ButtonGroup>& p_group);
	Ref<ButtonGroup> get_button_group() const { return button_group; }

	virtual void pressed();
	virtual void toggled(bool p_pressed);

	virtual bool has_point(const Point2& p_point) const override;
	virtual CursorShape get_cursor_shape(const Point2& p_pos = Point2()) const override;
	virtual Size2 get_minimum_size() const override;
	PackedStringArray get_configuration_warnings() const override;

	Size2 get_minimum_size_for_text_and_icon(const String& p_text, Ref<Texture2D> p_icon) const;

	void set_text(const String& p_text);
	String get_text() const;

	void set_uri(const String& p_uri);
	String get_uri() const { return uri; }
	void set_underline_mode(UnderlineMode p_mode) { underline_mode = p_mode; }
	UnderlineMode get_underline_mode() const { return underline_mode; }

	void set_swatch_color(const Color& p_color);
	Color get_swatch_color() const { return swatch_color; }

	void set_texture_normal(const Ref<Texture2D>& p_normal) { tex_normal = p_normal; }
	void set_texture_pressed(const Ref<Texture2D>& p_pressed) { tex_pressed = p_pressed; }
	void set_texture_hover(const Ref<Texture2D>& p_hover) { tex_hover = p_hover; }
	void set_texture_disabled(const Ref<Texture2D>& p_disabled) { tex_disabled = p_disabled; }
	void set_texture_focused(const Ref<Texture2D>& p_focused) { tex_focused = p_focused; }
	void set_click_mask(const Ref<BitMap>& p_click_mask) { tex_click_mask = p_click_mask; }

	Ref<Texture2D> get_texture_normal() const { return tex_normal; }
	Ref<Texture2D> get_texture_pressed() const { return tex_pressed; }
	Ref<Texture2D> get_texture_hover() const { return tex_hover; }
	Ref<Texture2D> get_texture_disabled() const { return tex_disabled; }
	Ref<Texture2D> get_texture_focused() const { return tex_focused; }
	Ref<BitMap> get_click_mask() const { return tex_click_mask; }

	void set_ignore_texture_size(bool p_ignore) { tex_ignore_texture_size = p_ignore; }
	bool get_ignore_texture_size() const { return tex_ignore_texture_size; }
	void set_stretch_mode(StretchMode p_mode) { tex_stretch_mode = p_mode; }
	StretchMode get_stretch_mode() const { return tex_stretch_mode; }
	void set_flip_h(bool p_flip) { tex_hflip = p_flip; }
	bool is_flipped_h() const { return tex_hflip; }
	void set_flip_v(bool p_flip) { tex_vflip = p_flip; }
	bool is_flipped_v() const { return tex_vflip; }

	void set_text_overrun_behavior(TextServer::OverrunBehavior p_behavior);
	TextServer::OverrunBehavior get_text_overrun_behavior() const;

	void set_autowrap_mode(TextServer::AutowrapMode p_mode);
	TextServer::AutowrapMode get_autowrap_mode() const;

	void set_autowrap_trim_flags(uint32_t p_flags);
	uint32_t get_autowrap_trim_flags() const;

	void set_text_direction(TextDirection p_text_direction);
	TextDirection get_text_direction() const;

	void set_language(const String& p_language);
	String get_language() const;

	void set_button_icon(const Ref<Texture2D>& p_icon) { icon = p_icon; }
	Ref<Texture2D> get_button_icon() const;

	void set_expand_icon(bool p_enabled);
	bool is_expand_icon() const;

	void set_flat(bool p_enabled);
	bool is_flat() const;

	void set_clip_text(bool p_enabled);
	bool get_clip_text() const;

	void set_text_alignment(HorizontalAlignment p_alignment);
	HorizontalAlignment get_text_alignment() const;

	void set_icon_alignment(HorizontalAlignment p_alignment);
	void set_vertical_icon_alignment(VerticalAlignment p_alignment);
	HorizontalAlignment get_icon_alignment() const;
	VerticalAlignment get_vertical_icon_alignment() const;

	Button(const String& p_text = String(), Style p_style = STYLE_STANDARD);
	~Button();
};

class ButtonGroup : public Resource
{
	friend class Button;
	HashSet<Button*> buttons;
	bool allow_unpress = false;

public:
	Button* get_pressed_button();
	void get_buttons(List<Button*>* r_buttons);
	void set_allow_unpress(bool p_enabled) { allow_unpress = p_enabled; }
	bool is_allow_unpress() const { return allow_unpress; }
	ButtonGroup();
};

#include "core/os/os.h"
#include "core/string/ustring.h"

class Panel;

namespace PopupTracker
{
	enum HideReason
	{
		HIDE_REASON_NONE,
		HIDE_REASON_CANCELED,
		HIDE_REASON_UNFOCUSED,
	};

	using State = Pair<LocalVector<Window*>, Pair<bool, HideReason>>;

	void configure_window(Window* p_window);
	void initialize_visible_parents(State& r_state, Window* p_window);
	void deinitialize_visible_parents(State& r_state, Window* p_window);
	void post_popup(State& r_state);
	bool handle_cancel_input(State& r_state, const Window* p_window, const InputEvent& p_event);
	bool handle_parent_focused(State& r_state, const Window* p_window);
	void close_pressed(State& r_state, Window* p_window);
	Rect2i adjust_popup_rect(const Window* p_window);
} // namespace PopupTracker

class Popup : public Window
{
public:
	using HideReason = PopupTracker::HideReason;
	static constexpr HideReason HIDE_REASON_NONE = PopupTracker::HIDE_REASON_NONE;
	static constexpr HideReason HIDE_REASON_CANCELED = PopupTracker::HIDE_REASON_CANCELED;
	static constexpr HideReason HIDE_REASON_UNFOCUSED = PopupTracker::HIDE_REASON_UNFOCUSED;

private:
	PopupTracker::State tracker = {{}, {false, HIDE_REASON_NONE}};
	bool is_panel = false;
	Panel* panel = nullptr;
	bool close_on_accept = false;

		Ref<StyleBox> tc_panel_style;

	mutable Rect2i pre_popup_rect;

	void _update_shadow_offsets() const;
	void _update_child_rects() const;

protected:
	void _close_pressed();
	void _parent_focused();
	virtual Rect2i _popup_adjust_rect() const override;
	virtual void _input_from_window(const InputEvent& p_event) override;
	virtual void _post_popup() override;
	virtual Size2 _get_contents_minimum_size() const override;

	void _notification(int p_what);
	VOLTAIRE_NOTIFICATION(Popup, Window)

public:
	HideReason get_hide_reason() const { return tracker.second.second; }

	void set_panel_enabled(bool p_enabled);
	bool is_panel_enabled() const { return is_panel; }
	Panel* get_panel() const { return panel; }

	void set_close_on_accept(bool p_enable) { close_on_accept = p_enable; }
	bool is_closing_on_accept() const { return close_on_accept; }

#ifdef TOOLS_ENABLED
	PackedStringArray get_configuration_warnings() const override;
#endif

	Popup(bool p_panel = false);
	~Popup();
};

#include "core/io/ip.h"

using NumericRange = std::tuple<double, double, double, double, double, bool, bool, bool, bool>;
inline NumericRange make_numeric_range()
{
	return NumericRange{0.0, 0.0, 100.0, 1.0, 0.0, false, false, false, false};
}
double num_range_snapped_r128(double p_value, double p_step);
double num_range_calc_value(const NumericRange& r_r, double p_val, double p_step);
bool num_range_set_value(NumericRange& r_r, double p_val);
bool num_range_set_min(NumericRange& r_r, double p_min);
bool num_range_set_max(NumericRange& r_r, double p_max);
bool num_range_set_step(NumericRange& r_r, double p_step);
bool num_range_set_page(NumericRange& r_r, double p_page);
bool num_range_set_as_ratio(NumericRange& r_r, double p_ratio);
double num_range_get_as_ratio(const NumericRange& r_r);
void num_range_append_configuration_warnings(const NumericRange& r_r, PackedStringArray& r_warnings);

class Slider : public Control
{
public:
	enum TickPosition
	{
		TICK_POSITION_BOTTOM_RIGHT,
		TICK_POSITION_TOP_LEFT,
		TICK_POSITION_BOTH,
		TICK_POSITION_CENTER,
	};

private:
	int ticks = 0;
	TickPosition ticks_position = TICK_POSITION_BOTTOM_RIGHT;

	bool mouse_inside = false;
	Orientation orientation;
	double custom_step = -1.0;
	bool editable = true;
	bool scrollable = true;

	const float DEFAULT_GAMEPAD_EVENT_DELAY_MS = 0.5;
	const float GAMEPAD_EVENT_REPEAT_RATE_MS = 1.0 / 20;
	float gamepad_event_delay_ms = DEFAULT_GAMEPAD_EVENT_DELAY_MS;

		Ref<StyleBox> tc_slider_style;
		Ref<StyleBox> tc_grabber_area_style;
		Ref<StyleBox> tc_grabber_area_hl_style;

		Ref<Texture2D> tc_grabber_icon;
		Ref<Texture2D> tc_grabber_hl_icon;
		Ref<Texture2D> tc_grabber_disabled_icon;
		Ref<Texture2D> tc_tick_icon;

		bool tc_center_grabber = false;
		int tc_grabber_offset = 0;
		int tc_tick_offset = 0;

protected:
	bool ticks_on_borders = false;

	void _notification(int p_what);
	VOLTAIRE_NOTIFICATION(Slider, Control)

public:
	NumericRange range = make_numeric_range();

	Orientation get_orientation() const { return orientation; }

	double get_value() const { return std::get<0>(range); }
	double get_min() const { return std::get<1>(range); }
	double get_max() const { return std::get<2>(range); }
	double get_step() const { return std::get<3>(range); }
	double get_page() const { return std::get<4>(range); }
	double get_as_ratio() const { return num_range_get_as_ratio(range); }

	void set_value(double p_val)
	{
		if (num_range_set_value(range, p_val)) {
			queue_redraw();
		}
		queue_accessibility_update();
	}

	void set_value_no_signal(double p_val)
	{
		if (num_range_set_value(range, p_val)) {
			queue_redraw();
		}
	}

	void set_min(double p_min)
	{
		if (num_range_set_min(range, p_min)) {
			queue_redraw();
			queue_accessibility_update();
		}
	}

	void set_max(double p_max)
	{
		if (num_range_set_max(range, p_max)) {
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
			queue_redraw();
			queue_accessibility_update();
		}
	}

	void set_as_ratio(double p_value)
	{
		if (num_range_set_as_ratio(range, p_value)) {
			queue_redraw();
		}
		queue_accessibility_update();
	}

	void set_allow_greater(bool p_allow) { std::get<6>(range) = p_allow; }
	bool is_greater_allowed() const { return std::get<6>(range); }
	void set_allow_lesser(bool p_allow) { std::get<7>(range) = p_allow; }
	bool is_lesser_allowed() const { return std::get<7>(range); }
	void set_use_rounded_values(bool p_enable) { std::get<8>(range) = p_enable; }
	bool is_using_rounded_values() const { return std::get<8>(range); }
	bool is_ratio_exp() const { return std::get<5>(range); }

	virtual Size2 get_minimum_size() const override;
	PackedStringArray get_configuration_warnings() const override
	{
		PackedStringArray warnings = Control::get_configuration_warnings();
		num_range_append_configuration_warnings(range, warnings);
		return warnings;
	}

	void set_custom_step(double p_custom_step);
	double get_custom_step() const;

	void set_ticks(int p_count);
	int get_ticks() const;

	void set_ticks_on_borders(bool);
	bool get_ticks_on_borders() const;

	void set_ticks_position(TickPosition p_ticks_position);
	TickPosition get_ticks_position() const;

	void set_editable(bool p_editable);
	bool is_editable() const;

	void set_scrollable(bool p_scrollable);
	bool is_scrollable() const;

	Slider(Orientation p_orientation = HORIZONTAL);
};

class TextureProgressBar : public Control
{
	Ref<Texture2D> under;
	Ref<Texture2D> progress;
	Ref<Texture2D> over;

protected:
	void _notification(int p_what);
	VOLTAIRE_NOTIFICATION(TextureProgressBar, Control)

public:
	enum FillMode
	{
		FILL_LEFT_TO_RIGHT = 0,
		FILL_RIGHT_TO_LEFT,
		FILL_TOP_TO_BOTTOM,
		FILL_BOTTOM_TO_TOP,
		FILL_CLOCKWISE,
		FILL_COUNTER_CLOCKWISE,
		FILL_BILINEAR_LEFT_AND_RIGHT,
		FILL_BILINEAR_TOP_AND_BOTTOM,
		FILL_CLOCKWISE_AND_COUNTER_CLOCKWISE,
		FILL_MODE_MAX,
	};

	NumericRange range = make_numeric_range();

	double get_value() const { return std::get<0>(range); }
	double get_min() const { return std::get<1>(range); }
	double get_max() const { return std::get<2>(range); }
	double get_step() const { return std::get<3>(range); }
	double get_page() const { return std::get<4>(range); }
	double get_as_ratio() const { return num_range_get_as_ratio(range); }

	void set_value(double p_val)
	{
		if (num_range_set_value(range, p_val)) {
			queue_redraw();
		}
		queue_accessibility_update();
	}

	void set_value_no_signal(double p_val)
	{
		if (num_range_set_value(range, p_val)) {
			queue_redraw();
		}
	}

	void set_min(double p_min)
	{
		if (num_range_set_min(range, p_min)) {
			queue_redraw();
			queue_accessibility_update();
		}
	}

	void set_max(double p_max)
	{
		if (num_range_set_max(range, p_max)) {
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
			queue_redraw();
			queue_accessibility_update();
		}
	}

	void set_as_ratio(double p_value)
	{
		if (num_range_set_as_ratio(range, p_value)) {
			queue_redraw();
		}
		queue_accessibility_update();
	}

	void set_fill_mode(int p_fill);
	int get_fill_mode();

	void set_progress_offset(Point2 p_offset);
	Point2 get_progress_offset() const;

	void set_radial_initial_angle(float p_angle);
	float get_radial_initial_angle();

	void set_fill_degrees(float p_angle);
	float get_fill_degrees();

	void set_radial_center_offset(const Point2& p_off);
	Point2 get_radial_center_offset();

	void set_under_texture(const Ref<Texture2D>& p_texture);
	Ref<Texture2D> get_under_texture() const;

	void set_progress_texture(const Ref<Texture2D>& p_texture);
	Ref<Texture2D> get_progress_texture() const;

	void set_over_texture(const Ref<Texture2D>& p_texture);
	Ref<Texture2D> get_over_texture() const;

	void set_stretch_margin(Side p_side, int p_size);
	int get_stretch_margin(Side p_side) const;

	void set_nine_patch_stretch(bool p_stretch);
	bool get_nine_patch_stretch() const;

	void set_tint_under(const Color& p_tint);
	Color get_tint_under() const;

	void set_tint_progress(const Color& p_tint);
	Color get_tint_progress() const;

	void set_tint_over(const Color& p_tint);
	Color get_tint_over() const;

	Size2 get_minimum_size() const override;
	PackedStringArray get_configuration_warnings() const override
	{
		PackedStringArray warnings = Control::get_configuration_warnings();
		num_range_append_configuration_warnings(range, warnings);
		return warnings;
	}

	TextureProgressBar();

private:
	FillMode mode = FILL_LEFT_TO_RIGHT;
	Point2 progress_offset;
	float rad_init_angle = 0.0;
	float rad_max_degrees = 360.0;
	Point2 rad_center_off;
	bool nine_patch_stretch = false;
	int stretch_margin[4] = {};
	Color tint_under = Color(1, 1, 1);
	Color tint_progress = Color(1, 1, 1);
	Color tint_over = Color(1, 1, 1);

	void _set_texture(Ref<Texture2D>* p_destination, const Ref<Texture2D>& p_texture);
	void _texture_changed();
	Point2 unit_val_to_uv(float val);
	Point2 get_relative_center();
	void draw_nine_patch_stretched(
		const Ref<Texture2D>& p_texture, FillMode p_mode, double p_ratio, const Color& p_modulate);
};

class ScrollBar : public Control
{
	enum HighlightStatus
	{
		HIGHLIGHT_NONE,
		HIGHLIGHT_DECR,
		HIGHLIGHT_RANGE,
		HIGHLIGHT_INCR,
	};

	static bool focus_by_default;

	Orientation orientation;
	Size2 size;
	float custom_step = -1.0;

	HighlightStatus highlight = HIGHLIGHT_NONE;

	bool incr_active = false;
	bool decr_active = false;

	double get_grabber_size() const;
	double get_grabber_min_size() const;
	double get_area_size() const;
	double get_grabber_offset() const;

	static void set_can_focus_by_default(bool p_can_focus);

	Node* drag_node = nullptr;
	NodePath drag_node_path;
	bool drag_node_enabled = true;

	Vector2 drag_node_speed;
	Vector2 drag_node_accum;
	Vector2 drag_node_from;
	Vector2 last_drag_node_accum;
	float time_since_motion = 0.0;
	bool drag_node_touching = false;
	bool drag_node_touching_deaccel = false;

	bool scrolling = false;
	double target_scroll = 0.0;
	bool smooth_scroll_enabled = false;

	void _drag_node_exit();
	void _drag_node_input(const InputEvent& p_input);

protected:
		Ref<StyleBox> tc_scroll_style;
		Ref<StyleBox> tc_scroll_focus_style;
		Ref<StyleBox> tc_scroll_offset_style;
		Ref<StyleBox> tc_grabber_style;
		Ref<StyleBox> tc_grabber_hl_style;
		Ref<StyleBox> tc_grabber_pressed_style;

		Ref<Texture2D> tc_increment_icon;
		Ref<Texture2D> tc_increment_hl_icon;
		Ref<Texture2D> tc_increment_pressed_icon;
		Ref<Texture2D> tc_decrement_icon;
		Ref<Texture2D> tc_decrement_hl_icon;
		Ref<Texture2D> tc_decrement_pressed_icon;

		int tc_padding_left = 0;
		int tc_padding_top = 0;
		int tc_padding_right = 0;
		int tc_padding_bottom = 0;


public:
	static inline const int PAGE_DIVISOR = 8;

	NumericRange range = make_numeric_range();

	Orientation get_orientation() const { return orientation; }

	double get_value() const { return std::get<0>(range); }
	double get_min() const { return std::get<1>(range); }
	double get_max() const { return std::get<2>(range); }
	double get_step() const { return std::get<3>(range); }
	double get_page() const { return std::get<4>(range); }
	double get_as_ratio() const { return num_range_get_as_ratio(range); }

	void set_value(double p_val)
	{
		if (num_range_set_value(range, p_val)) {
			queue_redraw();
		}
		queue_accessibility_update();
	}

	void set_value_no_signal(double p_val)
	{
		if (num_range_set_value(range, p_val)) {
			queue_redraw();
		}
	}

	void set_min(double p_min)
	{
		if (num_range_set_min(range, p_min)) {
			queue_redraw();
			queue_accessibility_update();
		}
	}

	void set_max(double p_max)
	{
		if (num_range_set_max(range, p_max)) {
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
			queue_redraw();
			queue_accessibility_update();
		}
	}

	void set_as_ratio(double p_value)
	{
		if (num_range_set_as_ratio(range, p_value)) {
			queue_redraw();
		}
		queue_accessibility_update();
	}

	void set_allow_greater(bool p_allow) { std::get<6>(range) = p_allow; }
	bool is_greater_allowed() const { return std::get<6>(range); }
	void set_allow_lesser(bool p_allow) { std::get<7>(range) = p_allow; }
	bool is_lesser_allowed() const { return std::get<7>(range); }
	void set_use_rounded_values(bool p_enable) { std::get<8>(range) = p_enable; }
	bool is_using_rounded_values() const { return std::get<8>(range); }
	bool is_ratio_exp() const { return std::get<5>(range); }

	void scroll(double p_amount);
	void scroll_to(double p_position);

	void set_custom_step(float p_custom_step);
	float get_custom_step() const;

	void set_drag_node(const NodePath& p_path);
	NodePath get_drag_node() const;
	void set_drag_node_enabled(bool p_enable);

	void set_smooth_scroll_enabled(bool p_enable);
	bool is_smooth_scroll_enabled() const;

	virtual Size2 get_minimum_size() const override;
	PackedStringArray get_configuration_warnings() const override
	{
		PackedStringArray warnings = Control::get_configuration_warnings();
		num_range_append_configuration_warnings(range, warnings);
		return warnings;
	}

	ScrollBar(Orientation p_orientation = VERTICAL);
	~ScrollBar();
};

class Panel;
class TextureRect;

class ScrollContainer : public Control
{
public:
	enum ScrollMode
	{
		SCROLL_MODE_DISABLED = 0,
		SCROLL_MODE_AUTO,
		SCROLL_MODE_SHOW_ALWAYS,
		SCROLL_MODE_SHOW_NEVER,
		SCROLL_MODE_RESERVE,
		SCROLL_MODE_MAXIMIZE_FIRST,
	};

	enum ScrollHintMode
	{
		SCROLL_HINT_MODE_DISABLED,
		SCROLL_HINT_MODE_ALL,
		SCROLL_HINT_MODE_TOP_AND_LEFT,
		SCROLL_HINT_MODE_BOTTOM_AND_RIGHT,
	};

private:
	ScrollBar* h_scroll = nullptr;
	ScrollBar* v_scroll = nullptr;
	Panel* focus_panel = nullptr;

	mutable Size2 largest_child_min_size; // The largest one among the min sizes of all available
										  // child controls.

	void _update_scrollbars();

	Vector2 drag_speed;
	Vector2 drag_accum;
	Vector2 drag_from;
	Vector2 last_drag_accum;
	float time_since_motion = 0.0f;
	bool drag_touching = false;
	bool drag_touching_deaccel = false;
	bool beyond_deadzone = false;
	bool scroll_on_drag_hover = false;

	TextureRect* scroll_hint_top_left = nullptr;
	TextureRect* scroll_hint_bottom_right = nullptr;

	ScrollMode horizontal_scroll_mode = SCROLL_MODE_AUTO;
	ScrollMode vertical_scroll_mode = SCROLL_MODE_AUTO;

	int deadzone = 0;
	bool follow_focus = false;
	int scroll_border = 20;
	int scroll_speed = 12;
	bool scroll_horizontal_by_default = false;

	ScrollHintMode scroll_hint_mode = SCROLL_HINT_MODE_DISABLED;
	bool tile_scroll_hint = false;

	bool following = false;
	Vector2 scroll_diff;

		Ref<StyleBox> tc_panel_style;
		Ref<StyleBox> tc_focus_style;

		Ref<Texture2D> tc_scroll_hint_vertical;
		Ref<Texture2D> tc_scroll_hint_horizontal;

		Color tc_scroll_hint_vertical_color;
		Color tc_scroll_hint_horizontal_color;

		int tc_scrollbar_h_separation = 0;
		int tc_scrollbar_v_separation = 0;

	void _cancel_drag();

	bool _is_h_scroll_visible() const;
	bool _is_v_scroll_visible() const;

	Rect2 _get_margins() const;

	bool draw_focus_border = false;
	bool focus_border_is_drawn = false;
	bool child_has_focus();

	Size2 _get_minimum_size(bool p_use_desired_sizes) const;

	Rect2 _get_local_visible_rect() const;

protected:
	Size2 get_minimum_size() const override;
	Size2 get_desired_size() const override;
	Size2 get_inner_combined_maximum_size() const override;

	void _gui_focus_changed(Control* p_control);
	void _reposition_children();


	bool _updating_scrollbars = false;
	void _update_scrollbar_position();
	void _scroll_moved(float);

public:
	void set_h_scroll(int p_pos);
	int get_h_scroll() const;

	void set_v_scroll(int p_pos);
	int get_v_scroll() const;

	void set_horizontal_custom_step(float p_custom_step);
	float get_horizontal_custom_step() const;

	void set_vertical_custom_step(float p_custom_step);
	float get_vertical_custom_step() const;

	void set_horizontal_scroll_mode(ScrollMode p_mode);
	ScrollMode get_horizontal_scroll_mode() const;

	void set_vertical_scroll_mode(ScrollMode p_mode);
	ScrollMode get_vertical_scroll_mode() const;

	void set_scroll_horizontal_by_default(bool p_enable);
	bool is_scroll_horizontal_by_default() const;

	void set_deadzone(int p_deadzone);
	int get_deadzone() const;

	ScrollHintMode get_scroll_hint_mode() const;

	void set_tile_scroll_hint(bool p_enable);
	bool is_scroll_hint_tiled();

	bool is_following_focus() const;
	void set_follow_focus(bool p_follow);

	void set_scroll_on_drag_hover(bool p_scroll);

	ScrollBar* get_h_scroll_bar();
	ScrollBar* get_v_scroll_bar();
	void ensure_control_visible(Control* p_control);

	PackedStringArray get_configuration_warnings() const override;

	void set_draw_focus_border(bool p_draw);
	bool get_draw_focus_border();

	ScrollContainer() = default;
};

class FoldableGroup;
class TextLine;

class FoldableContainer : public Control
{
public:
	enum TitlePosition
	{
		POSITION_TOP,
		POSITION_BOTTOM,
		POSITION_MAX
	};

private:
	bool folded = false;
	String title;
	Ref<FoldableGroup> foldable_group;
	String language;
	TextDirection title_text_direction = TEXT_DIRECTION_AUTO;
	HorizontalAlignment title_alignment = HORIZONTAL_ALIGNMENT_LEFT;
	TextServer::OverrunBehavior overrun_behavior = TextServer::OVERRUN_NO_TRIMMING;
	TitlePosition title_position = POSITION_TOP;

	Ref<TextLine> text_buf;
	bool changing_group = false;
	bool is_hovering = false;
	mutable Vector2 title_minimum_size;

	LocalVector<Control*> title_controls;

		Ref<StyleBox> tc_title_style;
		Ref<StyleBox> tc_title_hover_style;
		Ref<StyleBox> tc_title_collapsed_style;
		Ref<StyleBox> tc_title_collapsed_hover_style;
		Ref<StyleBox> tc_panel_style;
		Ref<StyleBox> tc_focus_style;

		Color tc_title_font_color;
		Color tc_title_hovered_font_color;
		Color tc_title_collapsed_font_color;
		Color tc_title_font_outline_color;

		Ref<Font> tc_title_font;
		int tc_title_font_size = 0;
		int tc_title_font_outline_size = 0;

		Ref<Texture2D> tc_expanded_arrow;
		Ref<Texture2D> tc_expanded_arrow_mirrored;
		Ref<Texture2D> tc_folded_arrow;
		Ref<Texture2D> tc_folded_arrow_mirrored;

		int tc_h_separation = 0;

	Ref<StyleBox> _get_title_style() const;
	Ref<Texture2D> _get_title_icon() const;
	Rect2 _get_title_rect() const;

	int _get_h_separation() const { return MAX(tc_h_separation, 0); }

	real_t _get_title_controls_width() const;

	void _update_title_min_size() const;
	void _shape();
	HorizontalAlignment _get_actual_alignment() const;
	void _update_group();
	void _draw_flippable_stylebox(const Ref<StyleBox> p_stylebox, const Rect2& p_rect);

protected:
	virtual bool has_point(const Point2& p_point) const override;
	virtual void gui_input(const InputEvent& p_event);
	virtual String get_tooltip(const Point2& p_pos) const;
	void _notification(int p_what);
	VOLTAIRE_NOTIFICATION(FoldableContainer, Control)

public:
	void fold();
	void expand();

	void set_folded(bool p_folded);
	bool is_folded() const;

	void set_foldable_group(const Ref<FoldableGroup>& p_group);
	Ref<FoldableGroup> get_foldable_group() const;

	void set_title(const String& p_text);
	String get_title() const;

	void set_title_alignment(HorizontalAlignment p_alignment);
	HorizontalAlignment get_title_alignment() const;

	void set_title_text_direction(TextDirection p_text_direction);
	TextDirection get_title_text_direction() const;

	void set_title_text_overrun_behavior(TextServer::OverrunBehavior p_overrun_behavior);
	TextServer::OverrunBehavior get_title_text_overrun_behavior() const;

	void set_language(const String& p_language);
	String get_language() const;

	void set_title_position(TitlePosition p_title_position);
	TitlePosition get_title_position() const;

	void add_title_bar_control(Control* p_control);
	void remove_title_bar_control(Control* p_control);

	virtual Size2 get_minimum_size() const override;
	virtual Size2 get_desired_size() const override;
	virtual Size2 get_inner_combined_maximum_size() const override;

	virtual Vector<int> get_allowed_size_flags_horizontal() const override
	{
		return {SIZE_FILL, SIZE_SHRINK_BEGIN, SIZE_SHRINK_CENTER, SIZE_SHRINK_END};
	}

	virtual Vector<int> get_allowed_size_flags_vertical() const override
	{
		return {SIZE_FILL, SIZE_SHRINK_BEGIN, SIZE_SHRINK_CENTER, SIZE_SHRINK_END};
	}

	FoldableContainer(const String& p_text = String());
	~FoldableContainer();
};

class FoldableGroup : public Resource
{
	friend class FoldableContainer;

	HashSet<FoldableContainer*> containers;
	bool allow_folding_all = false;
	bool updating_group = false;

protected:

public:
	FoldableContainer* get_expanded_container() const;

	void get_containers(List<FoldableContainer*>* r_containers) const;

	void set_allow_folding_all(bool p_enabled);
	bool is_allow_folding_all() const;

	FoldableGroup();
};

class Separator : public Control
{
		int tc_separation = 0;
		Ref<StyleBox> tc_separator_style;

protected:
	Orientation orientation = Orientation::HORIZONTAL;

	void _notification(int p_what);
	VOLTAIRE_NOTIFICATION(Separator, Control)

public:
	Orientation get_orientation() const { return orientation; }
	void set_orientation(Orientation p_orientation)
	{
		if (orientation != p_orientation) {
			orientation = p_orientation;
			update_minimum_size();
			queue_redraw();
		}
	}

	virtual Size2 get_minimum_size() const override;

	Separator(Orientation p_orientation = HORIZONTAL);
	~Separator();
};

class TextureRect;
class SplitContainer;

class SplitContainerDragger : public Control
{
	friend class SplitContainer;

	bool dragging = false;
	int drag_from = 0;
	int start_drag_split_offset = 0;
	bool mouse_inside = false;

	Rect2 split_bar_rect;
	TextureRect* touch_dragger = nullptr;

	void _touch_dragger_mouse_exited();
	void _touch_dragger_gui_input(const InputEvent& p_event);

protected:
	virtual String _get_accessibility_name() const override;

public:
	int dragger_index = -1;

	virtual CursorShape get_cursor_shape(const Point2& p_pos = Point2i()) const override;

	void set_touch_dragger_enabled(bool p_enabled);
	void update_touch_dragger();
	void stop_dragging();

	SplitContainerDragger();
};

class SplitContainer : public Control
{
	friend class SplitContainerDragger;

public:
	enum DraggerVisibility
	{
		DRAGGER_VISIBLE,
		DRAGGER_HIDDEN,
		DRAGGER_HIDDEN_COLLAPSED
	};

private:
	bool show_drag_area = false;
	int drag_area_margin_begin = 0;
	int drag_area_margin_end = 0;
	int drag_area_offset = 0;

	PackedInt32Array split_offsets;
	LocalVector<int> default_dragger_positions;
	LocalVector<int> dragger_positions;
	LocalVector<Control*> valid_children;
	LocalVector<SplitContainerDragger*> dragging_area_controls;

	bool vertical = false;
	bool collapsed = false;
	DraggerVisibility dragger_visibility = DRAGGER_VISIBLE;
	bool dragging_enabled = true;
	bool split_offset_pending = false;
	bool can_use_desired_sizes = false;
	bool initialized = false;

	bool touch_dragger_enabled = false;
	bool drag_nested_intersections = false;
	int force_show_grabber_icon = -1;

		Color tc_touch_dragger_color;
		Color tc_touch_dragger_pressed_color;
		Color tc_touch_dragger_hover_color;
		int tc_separation = 0;
		int tc_minimum_grab_thickness = 0;
		bool tc_autohide = false;
		Ref<Texture2D> tc_touch_dragger_icon;
		Ref<Texture2D> tc_touch_dragger_icon_h;
		Ref<Texture2D> tc_touch_dragger_icon_v;
		Ref<Texture2D> tc_grabber_icon;
		Ref<Texture2D> tc_grabber_icon_h;
		Ref<Texture2D> tc_grabber_icon_v;
		float tc_base_scale = 1.0;
		Ref<StyleBox> tc_split_bar_background;

	Ref<Texture2D> _get_grabber_icon() const;
	Ref<Texture2D> _get_touch_dragger_icon() const;
	Point2i _get_valid_range(int p_dragger_index) const;

	PackedInt32Array _get_desired_sizes() const;
	void _set_desired_sizes(const PackedInt32Array& p_desired_sizes, int p_priority_index = -1);

	void _update_default_dragger_positions();
	void _update_dragger_positions(int p_clamp_index = -1);
	int _get_separation() const;
	void _resort();
	void _update_draggers();
	void _on_child_visibility_changed(Control* p_control);
	void _add_valid_child(Control* p_control);
	void _remove_valid_child(Control* p_control);

	void _remove_nested_descendent(SplitContainer* p_nested_sc);
	void _update_nested_descendent(SplitContainer* p_nested_sc, Control* p_direct_child);
	void _update_nested_ancestors(bool p_remove = false);
	void _update_all_nested_descendents(Control* p_control, Control* p_first_child = nullptr);

	Size2 _get_minimum_size(bool p_use_desired_sizes) const;

protected:
	bool is_fixed = false;


	virtual void add_child_notify(Node* p_child) override;
	virtual void remove_child_notify(Node* p_child) override;
	virtual void move_child_notify(Node* p_child) override;

#ifndef DISABLE_DEPRECATED
	void _clamp_split_offset_bind_compat_90411();
	static void _bind_compatibility_methods();
#endif // DISABLE_DEPRECATED

public:
	void set_split_offset(int p_offset, int p_index = 0);
	int get_split_offset(int p_index = 0) const;

	void set_split_offsets(const PackedInt32Array& p_offsets);
	PackedInt32Array get_split_offsets() const;

	void clamp_split_offset(int p_priority_index = 0);

	void set_collapsed(bool p_collapsed);
	bool is_collapsed() const;

	void set_dragger_visibility(DraggerVisibility p_visibility);
	DraggerVisibility get_dragger_visibility() const;

	void set_vertical(bool p_vertical);
	bool is_vertical() const;

	void set_dragging_enabled(bool p_enabled);
	bool is_dragging_enabled() const;

	virtual Size2 get_minimum_size() const override;
	virtual Size2 get_desired_size() const override;

	virtual Vector<int> get_allowed_size_flags_horizontal() const override;
	virtual Vector<int> get_allowed_size_flags_vertical() const override;

	void set_drag_area_margin_begin(int p_margin);
	int get_drag_area_margin_begin() const;

	void set_drag_area_margin_end(int p_margin);
	int get_drag_area_margin_end() const;

	void set_drag_area_offset(int p_offset);
	int get_drag_area_offset() const;

	void set_show_drag_area_enabled(bool p_enabled);
	bool is_show_drag_area_enabled() const;

	void set_touch_dragger_enabled(bool p_enabled);
	bool is_touch_dragger_enabled() const;

	void show_grabber_icon(int p_index);

	void set_drag_nested_intersections(bool p_enabled);
	bool is_dragging_nested_intersections() const;

#ifndef DISABLE_DEPRECATED
	Control* get_drag_area_control() { return dragging_area_controls[0]; }

	void _set_split_offset_first(int p_offset) { set_split_offset(p_offset); }

	int _get_split_offset_first() const { return get_split_offset(); }
#endif

	SplitContainer(bool p_vertical = false);
};

class SubViewportContainer : public Control
{
	bool stretch = false;
	int shrink = 1;
	bool mouse_target = false;

	void _notify_viewports(int p_notification);
	bool _is_propagated_in_gui_input(const InputEvent& p_event);
	void _send_event_to_viewports(const InputEvent& p_event);
	void _propagate_nonpositional_event(const InputEvent& p_event);

protected:

	virtual void add_child_notify(Node* p_child) override;
	virtual void remove_child_notify(Node* p_child) override;

public:
	void set_stretch(bool p_enable);
	bool is_stretch_enabled() const;

	virtual void input(const InputEvent& p_event) override;
	virtual void unhandled_input(const InputEvent& p_event) override;
	virtual void gui_input(const InputEvent& p_event);
	void set_stretch_shrink(int p_shrink);
	int get_stretch_shrink() const;
	void recalc_force_viewport_sizes();

	void set_mouse_target(bool p_enable);
	bool is_mouse_target_enabled();

	virtual Size2 get_minimum_size() const override;

	virtual Vector<int> get_allowed_size_flags_horizontal() const override;
	virtual Vector<int> get_allowed_size_flags_vertical() const override;

	PackedStringArray get_configuration_warnings() const override;

	SubViewportContainer();
};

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

	using Menu = std::tuple<String, String, Ref<TextLine>, bool, bool, RID, NativeMenu::SystemMenus>;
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

#include "core/io/ip.h"

/*************************************************************************/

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

using DialogChrome = std::tuple<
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
inline void dlg_chrome_post_popup(DialogChrome& r_c) { std::get<7>(r_c) = true; }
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
	Label* get_label() { return std::get<2>(chrome); }

	Button* get_ok_button() { return std::get<4>(chrome); }
	Button* get_cancel_button() { return std::get<5>(chrome); }

	void set_cancel_button_enabled(bool p_enabled) { std::get<6>(chrome) = p_enabled; }
	bool is_cancel_button_enabled() const { return std::get<6>(chrome); }

	void set_cancel_button_text(String p_cancel_button_text)
	{
		dlg_chrome_set_cancel_button_text(chrome, p_cancel_button_text);
	}
	String get_cancel_button_text() const { return dlg_chrome_get_cancel_button_text(chrome); }

	static void set_swap_cancel_ok(bool p_swap);

	void set_hide_on_ok(bool p_hide) { std::get<10>(chrome) = p_hide; }
	bool get_hide_on_ok() const { return std::get<10>(chrome); }

	void set_close_on_escape(bool p_enable) { std::get<11>(chrome) = p_enable; }
	bool get_close_on_escape() const { return std::get<11>(chrome); }

	void set_text(String p_text) { dlg_chrome_set_text(chrome, this, p_text); }
	String get_text() const { return dlg_chrome_get_text(chrome); }

	void set_autowrap(bool p_autowrap) { dlg_chrome_set_autowrap(chrome, p_autowrap); }
	bool has_autowrap() const { return dlg_chrome_has_autowrap(chrome); }

	void set_ok_button_text(String p_ok_button_text)
	{
		dlg_chrome_set_ok_button_text(chrome, this, p_ok_button_text);
	}
	String get_ok_button_text() const { return std::get<8>(chrome); }

	Dialog(bool p_with_cancel = false);
	~Dialog() = default;
};

#include "core/io/net_socket.h"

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
	Label* get_label() { return std::get<2>(chrome); }
	Button* get_ok_button() { return std::get<4>(chrome); }
	Button* get_cancel_button() { return std::get<5>(chrome); }

	void set_ok_button_text(String p_ok_button_text)
	{
		dlg_chrome_set_ok_button_text(chrome, this, p_ok_button_text);
	}
	String get_ok_button_text() const { return std::get<8>(chrome); }

	void set_cancel_button_text(String p_cancel_button_text)
	{
		dlg_chrome_set_cancel_button_text(chrome, p_cancel_button_text);
	}
	String get_cancel_button_text() const { return dlg_chrome_get_cancel_button_text(chrome); }

	void set_hide_on_ok(bool p_hide) { std::get<10>(chrome) = p_hide; }
	bool get_hide_on_ok() const { return std::get<10>(chrome); }

	void set_close_on_escape(bool p_enable) { std::get<11>(chrome) = p_enable; }
	bool get_close_on_escape() const { return std::get<11>(chrome); }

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

#include "core/io/ip.h"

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
	using Slot = std::tuple<bool, int, Color, Ref<Texture2D>, bool, int, Color, Ref<Texture2D>, bool>;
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

#include "core/io/ip.h"

#include "core/io/ip.h"

#ifdef TOOLS_ENABLED
#ifndef VOLTAIRE_GAME_MODULE
#include "core/os/os.h"
#include "core/io/net_socket.h"
#include "core/io/ip.h"
#include "core/os/os.h"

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

#include "core/string/ustring.h"

Vector<String> get_editor_locales();
void load_editor_translations(const String &p_locale);
void load_doc_translations(const String &p_locale);
Vector<Vector<String>> get_extractable_message_list();

#include "core/string/ustring.h"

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

#include "core/io/net_socket.h"
#include "core/os/mutex.h"
#include "core/os/os.h"
#include "core/io/ip.h"
#include "core/os/memory.h"

class FileAccess;

class EditorFileSystemDirectory
{
	String name;
	uint64_t modified_time;
	bool verified = false; // used for checking changes

	EditorFileSystemDirectory* parent = nullptr;
	Vector<EditorFileSystemDirectory*> subdirs;

	using FileInfo = std::tuple<String, String, String, ResourceUID::ID, uint64_t, uint64_t, String, Vector<String>, bool, String, Vector<String>, bool>;
	static inline FileInfo make_file_info()
	{
		return FileInfo(String(), String(), String(), ResourceUID::INVALID_ID, 0, 0, String(), Vector<String>(), false, String(), Vector<String>(), false);
	}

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
		std::atomic<int> first_invalid_line;
		std::atomic<int> first_invalid_font_line;
		std::atomic<int> first_resized_line;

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
	using TableColumn = Pair<Pair<String, Pair<bool, bool>>, std::array<int, 4>>;
	using TableData = Pair<Pair<LocalVector<TableColumn>, Pair<LocalVector<float>, LocalVector<float>>>, Pair<String, Pair<std::array<int, 4>, InlineAlignment>>>;

	using FXData = std::tuple<double, bool, int, float, uint64_t, uint64_t, Vector2, float, float, float, float, float, float, Color, float>;
	static inline FXData make_fx_data()
	{
		return FXData(0.0, true, 0, 0.0f, 0, 0, Vector2(), 1.0f, 1.0f, 1.0f, 0.9f, 1.0f, 1.0f, Color(1.0, 1.0, 1.0, 0.25), -2.0f);
	}
	static inline void _fx_reroll_random(FXData& p_fx)
	{
		std::get<5>(p_fx) = std::get<4>(p_fx);
		std::get<4>(p_fx) = Math::rand();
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
	std::atomic<bool> stop_thread;
	std::atomic<bool> updating;
	std::atomic<bool> validating;
	std::atomic<double> loaded;
	std::atomic<bool> parsing_bbcode;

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

	double get_value() const { return std::get<0>(range); }
	double get_min() const { return std::get<1>(range); }
	double get_max() const { return std::get<2>(range); }
	double get_step() const { return std::get<3>(range); }
	double get_page() const { return std::get<4>(range); }
	double get_as_ratio() const { return num_range_get_as_ratio(range); }

	void set_value(double p_val)
	{
		if (num_range_set_value(range, p_val)) {
			_value_changed(std::get<0>(range));
			queue_redraw();
		}
		queue_accessibility_update();
	}

	void set_value_no_signal(double p_val)
	{
		if (num_range_set_value(range, p_val)) {
			_value_changed(std::get<0>(range));
			queue_redraw();
		}
	}

	void set_min(double p_min)
	{
		if (num_range_set_min(range, p_min)) {
			_value_changed(std::get<0>(range));
			queue_redraw();
			queue_accessibility_update();
		}
	}

	void set_max(double p_max)
	{
		if (num_range_set_max(range, p_max)) {
			_value_changed(std::get<0>(range));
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
			_value_changed(std::get<0>(range));
			queue_redraw();
			queue_accessibility_update();
		}
	}

	void set_as_ratio(double p_value)
	{
		if (num_range_set_as_ratio(range, p_value)) {
			_value_changed(std::get<0>(range));
			queue_redraw();
		}
		queue_accessibility_update();
	}

	void set_allow_greater(bool p_allow) { std::get<6>(range) = p_allow; }
	bool is_greater_allowed() const { return std::get<6>(range); }
	void set_allow_lesser(bool p_allow) { std::get<7>(range) = p_allow; }
	bool is_lesser_allowed() const { return std::get<7>(range); }
	void set_use_rounded_values(bool p_enable) { std::get<8>(range) = p_enable; }
	bool is_using_rounded_values() const { return std::get<8>(range); }
	bool is_ratio_exp() const { return std::get<5>(range); }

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

#include "core/io/ip.h"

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
	using GutterInfo = Pair<Pair<GutterType, String>, Pair<int, std::array<bool, 3>>>;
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
	using Caret = std::tuple<bool, int, int, int, int, int, Point2, bool, int, int, int>;

	enum TextOperationType
	{
		TEXT_OP_NONE,
		TEXT_OP_INSERT,
		TEXT_OP_REMOVE
	};

	using TextOperation = std::tuple<Vector<Caret>, Vector<Caret>, TextOperationType, int, int, int, int, String, uint32_t, uint32_t, bool, bool>;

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

		using Button = std::tuple<RID, int, bool, Ref<Texture2D>, Color, String, String>;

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
				if (std::get<0>(btn).is_valid()) {
					AccessibilityServer::free_element(
						std::get<0>(btn));
					std::get<0>(btn) = RID();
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
	// This debugging code can be removed once the current refactoring of this class is complete.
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

	using ColumnInfo = std::tuple<RID, int, int, bool, bool, String, String, String, HorizontalAlignment, Ref<TextParagraph>, String, Control::TextDirection, int, bool>;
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

#include "core/io/net_socket.h"
#include "core/io/ip.h"

#include "core/io/ip.h"
// This file should only be included by other headers.


#if defined(TOOLS_ENABLED) && !defined(VOLTAIRE_GAME_MODULE)
#include "core/typedefs.h"
#include "core/io/net_socket.h"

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

class ResourceImporterScene : public ResourceImporter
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

	void _replace_owner(Node* p_node, Node* p_scene, Node* p_new_owner);
	void _add_shapes(Node* p_node, const Vector<Ref<Shape3D>>& p_shapes);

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

	void _optimize_track_usage(AnimationPlayer* p_player, AnimationImportTracks* p_track_actions);

	String _scene_import_type = "PackedScene";

public:
	static const String material_extension[3];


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

	virtual String get_importer_name() const override;
	virtual String get_visible_name() const override;
	virtual void get_recognized_extensions(List<String>* p_extensions) const override;
	virtual String get_save_extension() const override;
	virtual String get_resource_type() const override;
	virtual int get_format_version() const override;

	virtual int get_preset_count() const override;
	virtual String get_preset_name(int p_idx) const override;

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



	// Import scenes *after* everything else (such as textures).
	virtual int get_import_order() const override { return ResourceImporter::IMPORT_ORDER_SCENE; }

	Ref<Animation> _save_animation_to_file(Ref<Animation> anim, bool p_save_to_file,
		const String& p_save_to_path, bool p_keep_custom_tracks);
	void _optimize_animations(
		AnimationPlayer* anim, float p_max_vel_error, float p_max_ang_error, int p_prc_error);
	void _compress_animations(AnimationPlayer* anim, int p_page_size_kb);

	virtual bool has_advanced_options() const override;
	virtual void show_advanced_options(const String& p_path) override;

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

#include "core/io/net_socket.h"

#include "core/io/net_socket.h"


#include "core/io/file_access.h"
#include "core/io/net_socket.h"

class CompressedTexture2D;


class ResourceImporterTexture final : public ResourceImporter
{
public:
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

	static inline ResourceImporterTexture* singleton = nullptr;

private:

	enum
	{
		MAKE_3D_FLAG = 1,
		MAKE_ROUGHNESS_FLAG = 2,
		MAKE_NORMAL_FLAG = 4
	};

	ImportTarget target = TARGET_TEXTURE_2D;

	static inline Mutex mutex;

	static void _texture_reimport_roughness(const Ref<CompressedTexture2D>& p_tex,
		const String& p_normal_path, RSE::TextureDetectRoughnessChannel p_channel);
	static void _texture_reimport_3d(const Ref<CompressedTexture2D>& p_tex);
	static void _texture_reimport_normal(const Ref<CompressedTexture2D>& p_tex);

	static const char* compression_formats[];

	static inline void _remap_channels(Ref<Image>& r_image, ChannelRemap p_options[4]);
	static inline void _clamp_hdr_exposure(Ref<Image>& r_image);
	static inline void _invert_y_channel(Ref<Image>& r_image);

	Mode _get_layered_mode() const;

public:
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

	virtual String get_importer_name() const override;
	virtual String get_visible_name() const override;
	virtual void get_recognized_extensions(List<String>* p_extensions) const override;
	virtual String get_save_extension() const override;
	virtual String get_resource_type() const override;

	virtual int get_preset_count() const override;
	virtual String get_preset_name(int p_idx) const override;


	virtual String get_option_group_file() const override;

	virtual bool can_import_threaded() const override { return true; }

	void update_imports();

	virtual String get_import_settings_string() const override;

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

#include "core/io/ip.h"
#include "core/math/vector2.h"
#include "core/io/ip.h"
#include "core/string/ustring.h"

using CSGBrushFace = std::tuple<std::array<Vector3, 3>, std::array<Vector2, 3>, AABB, bool, bool, int>;
using CSGBrush = Pair<Vector<CSGBrushFace>, Vector<Ref<Material>>>;
inline void csg_brush_regen_face_aabbs(CSGBrush& r_b)
{
	for (int i = 0; i < r_b.first.size(); i++) {
		std::get<2>(r_b.first.write[i]) = AABB();
		std::get<2>(r_b.first.write[i]).position = std::get<0>(r_b.first[i])[0];
		std::get<2>(r_b.first.write[i]).expand_to(std::get<0>(r_b.first[i])[1]);
		std::get<2>(r_b.first.write[i]).expand_to(std::get<0>(r_b.first[i])[2]);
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
	using Octant = std::tuple<HashSet<IndexKey>, RID, RID, RID, Ref<ArrayMesh>, bool, RID>;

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

#endif // SCENE_NODES_3D_GUI_H
