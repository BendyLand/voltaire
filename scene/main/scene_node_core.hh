/**************************************************************************/
/*  scene_node_core.hh                                                    */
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
#ifndef SCENE_MAIN_SCENE_NODE_CORE_HH
#define SCENE_MAIN_SCENE_NODE_CORE_HH

#include "scene/resources/scene_world_animation_resources.hh"

class Node;
using CanvasItem = Node;

using CanvasItem = Node;

class StyleBox : public Resource
{
public:
	enum StyleType
	{
		STYLE_EMPTY,
		STYLE_FLAT,
		STYLE_TEXTURE,
		STYLE_LINE,
	};

	enum AxisStretchMode
	{
		AXIS_STRETCH_MODE_STRETCH,
		AXIS_STRETCH_MODE_TILE,
		AXIS_STRETCH_MODE_TILE_FIT,
	};

private:
	StyleType style_type = STYLE_EMPTY;
	float content_margin[4];

	// Shared by STYLE_FLAT and STYLE_TEXTURE.
	real_t expand_margin[4] = {};
	bool draw_center = true;

	// STYLE_FLAT fields.
	Color bg_color = Color(0.6, 0.6, 0.6);
	Color shadow_color = Color(0, 0, 0, 0.6);
	Color border_color = Color(0.8, 0.8, 0.8);
	real_t border_width[4] = {};
	real_t corner_radius[4] = {};
	bool blend_border = false;
	Vector2 skew;
	bool anti_aliased = true;
	int corner_detail = 8;
	int shadow_size = 0;
	Point2 shadow_offset;
	real_t aa_size = 1;

	// STYLE_TEXTURE fields.
	float texture_margin[4] = {};
	Rect2 region_rect;
	Ref<Texture2D> texture;
	Color modulate = Color(1, 1, 1, 1);
	AxisStretchMode axis_h = AXIS_STRETCH_MODE_STRETCH;
	AxisStretchMode axis_v = AXIS_STRETCH_MODE_STRETCH;

	// STYLE_LINE fields.
	Color color;
	int thickness = 1;
	bool vertical = false;
	float grow_begin = 1.0;
	float grow_end = 1.0;

	void _draw_flat(RID p_canvas_item, const Rect2& p_rect) const;
	void _draw_texture(RID p_canvas_item, const Rect2& p_rect) const;
	void _draw_line(RID p_canvas_item, const Rect2& p_rect) const;

protected:
	float get_style_margin(Side p_side) const;

public:
	void set_style_type(StyleType p_type);
	StyleType get_style_type() const { return style_type; }

	Size2 get_minimum_size() const;

	void set_content_margin(Side p_side, float p_value);
	void set_content_margin_all(float p_value);
	void set_content_margin_individual(float p_left, float p_top, float p_right, float p_bottom);
	float get_content_margin(Side p_side) const;

	float get_margin(Side p_side) const;
	Point2 get_offset() const;

	void draw(RID p_canvas_item, const Rect2& p_rect) const;
	Rect2 get_draw_rect(const Rect2& p_rect) const;

	CanvasItem* get_current_item_drawn() const;

	bool test_mask(const Point2& p_point, const Rect2& p_rect) const;

	// Shared STYLE_FLAT / STYLE_TEXTURE properties.
	void set_expand_margin(Side p_expand_side, float p_size);
	void set_expand_margin_all(float p_expand_margin_size);
	void set_expand_margin_individual(float p_left, float p_top, float p_right, float p_bottom);
	float get_expand_margin(Side p_expand_side) const;

	void set_draw_center(bool p_enabled);
	bool is_draw_center_enabled() const;

	// STYLE_FLAT properties.
	void set_bg_color(const Color& p_color);
	Color get_bg_color() const;

	void set_border_color(const Color& p_color);
	Color get_border_color() const;

	void set_border_width_all(int p_size);
	int get_border_width_min() const;

	void set_border_width(Side p_side, int p_width);
	int get_border_width(Side p_side) const;

	void set_border_blend(bool p_blend);
	bool get_border_blend() const;

	void set_corner_radius_all(int radius);
	void set_corner_radius_individual(const int radius_top_left, const int radius_top_right,
		const int radius_bottom_right, const int radius_bottom_left);
	void set_corner_radius(Corner p_corner, const int radius);
	int get_corner_radius(Corner p_corner) const;

	void set_corner_detail(const int& p_corner_detail);
	int get_corner_detail() const;

	void set_skew(Vector2 p_skew);
	Vector2 get_skew() const;

	void set_shadow_color(const Color& p_color);
	Color get_shadow_color() const;

	void set_shadow_size(const int& p_size);
	int get_shadow_size() const;

	void set_shadow_offset(const Point2& p_offset);
	Point2 get_shadow_offset() const;

	void set_anti_aliased(const bool& p_anti_aliased);
	bool is_anti_aliased() const;
	void set_aa_size(const real_t p_aa_size);
	real_t get_aa_size() const;

	// STYLE_TEXTURE properties.
	void set_texture(Ref<Texture2D> p_texture);
	Ref<Texture2D> get_texture() const;

	void set_texture_margin(Side p_side, float p_size);
	void set_texture_margin_all(float p_size);
	void set_texture_margin_individual(float p_left, float p_top, float p_right, float p_bottom);
	float get_texture_margin(Side p_side) const;

	void set_region_rect(const Rect2& p_region_rect);
	Rect2 get_region_rect() const;

	void set_h_axis_stretch_mode(AxisStretchMode p_mode);
	AxisStretchMode get_h_axis_stretch_mode() const;

	void set_v_axis_stretch_mode(AxisStretchMode p_mode);
	AxisStretchMode get_v_axis_stretch_mode() const;

	void set_modulate(const Color& p_modulate);
	Color get_modulate() const;

	// STYLE_LINE properties.
	void set_color(const Color& p_color);
	Color get_color() const;

	void set_thickness(int p_thickness);
	int get_thickness() const;

	void set_vertical(bool p_vertical);
	bool is_vertical() const;

	void set_grow_begin(float p_grow);
	float get_grow_begin() const;

	void set_grow_end(float p_grow);
	float get_grow_end() const;

	StyleBox(StyleType p_type = STYLE_EMPTY);
};

class Theme : public Resource
{
#ifdef TOOLS_ENABLED
	friend class ThemeItemImportTree;
	friend class ThemeItemEditorDialog;
	friend class ThemeTypeEditor;
#endif

public:
	using ThemeIconMap = HashMap<String, Ref<Texture2D>>;
	using ThemeStyleMap = HashMap<String, Ref<StyleBox>>;
	using ThemeFontMap = HashMap<String, Ref<Font>>;
	using ThemeFontSizeMap = HashMap<String, int>;
	using ThemeColorMap = HashMap<String, Color>;
	using ThemeConstantMap = HashMap<String, int>;

	enum DataType
	{
		DATA_TYPE_COLOR,
		DATA_TYPE_CONSTANT,
		DATA_TYPE_FONT,
		DATA_TYPE_FONT_SIZE,
		DATA_TYPE_ICON,
		DATA_TYPE_STYLEBOX,
		DATA_TYPE_MAX
	};

private:
	bool no_change_propagation = false;

	void _emit_theme_changed(bool p_notify_list_changed = false);

	Vector<String> _get_icon_list(const String& p_theme_type) const;
	Vector<String> _get_icon_type_list() const;
	Vector<String> _get_stylebox_list(const String& p_theme_type) const;
	Vector<String> _get_stylebox_type_list() const;
	Vector<String> _get_font_list(const String& p_theme_type) const;
	Vector<String> _get_font_type_list() const;
	Vector<String> _get_font_size_list(const String& p_theme_type) const;
	Vector<String> _get_font_size_type_list() const;
	Vector<String> _get_color_list(const String& p_theme_type) const;
	Vector<String> _get_color_type_list() const;
	Vector<String> _get_constant_list(const String& p_theme_type) const;
	Vector<String> _get_constant_type_list() const;

	Vector<String> _get_theme_item_list(DataType p_data_type, const String& p_theme_type) const;
	Vector<String> _get_theme_item_type_list(DataType p_data_type) const;

	Vector<String> _get_type_variation_list(const String& p_theme_type) const;
	Vector<String> _get_type_list() const;

protected:
	// Default values configurable for each individual theme.
	float default_base_scale = 0.0;
	Ref<Font> default_font;
	int default_font_size = -1;

	HashMap<String, ThemeIconMap> icon_map;
	HashMap<String, ThemeStyleMap> style_map;
	HashMap<String, ThemeFontMap> font_map;
	HashMap<String, ThemeFontSizeMap> font_size_map;
	HashMap<String, ThemeColorMap> color_map;
	HashMap<String, ThemeConstantMap> constant_map;
	HashMap<String, String> variation_map;
	HashMap<String, List<String>> variation_base_map;

	void _freeze_change_propagation();
	void _unfreeze_and_propagate_changes();

	virtual void reset_state() override;

public:
	static bool is_valid_type_name(const String& p_name);
	static bool is_valid_item_name(const String& p_name);
	static String validate_type_name(const String& p_name);

	void set_default_base_scale(float p_base_scale);
	float get_default_base_scale() const;
	bool has_default_base_scale() const;

	void set_default_font(const Ref<Font>& p_default_font);
	Ref<Font> get_default_font() const;
	bool has_default_font() const;

	void set_default_font_size(int p_font_size);
	int get_default_font_size() const;
	bool has_default_font_size() const;

	void set_icon(
		const String& p_name, const String& p_theme_type, const Ref<Texture2D>& p_icon);
	virtual Ref<Texture2D> get_icon(const String& p_name, const String& p_theme_type) const;
	bool has_icon(const String& p_name, const String& p_theme_type) const;
	bool has_icon_nocheck(const String& p_name, const String& p_theme_type) const;
	void rename_icon(
		const String& p_old_name, const String& p_name, const String& p_theme_type);
	void clear_icon(const String& p_name, const String& p_theme_type);
	void get_icon_list(const String& p_theme_type, List<String>* p_list) const;
	void add_icon_type(const String& p_theme_type);
	void remove_icon_type(const String& p_theme_type);
	void rename_icon_type(const String& p_old_theme_type, const String& p_theme_type);
	void get_icon_type_list(List<String>* p_list) const;

	virtual Ref<StyleBox> get_stylebox(
		const String& p_name, const String& p_theme_type) const;
	bool has_stylebox(const String& p_name, const String& p_theme_type) const;
	bool has_stylebox_nocheck(const String& p_name, const String& p_theme_type) const;
	void rename_stylebox(
		const String& p_old_name, const String& p_name, const String& p_theme_type);
	void clear_stylebox(const String& p_name, const String& p_theme_type);
	void get_stylebox_list(const String& p_theme_type, List<String>* p_list) const;
	void add_stylebox_type(const String& p_theme_type);
	void remove_stylebox_type(const String& p_theme_type);
	void rename_stylebox_type(const String& p_old_theme_type, const String& p_theme_type);
	void get_stylebox_type_list(List<String>* p_list) const;

	void set_font(
		const String& p_name, const String& p_theme_type, const Ref<Font>& p_font);
	virtual Ref<Font> get_font(const String& p_name, const String& p_theme_type) const;
	bool has_font(const String& p_name, const String& p_theme_type) const;
	bool has_font_no_default(const String& p_name, const String& p_theme_type) const;
	bool has_font_nocheck(const String& p_name, const String& p_theme_type) const;
	void rename_font(
		const String& p_old_name, const String& p_name, const String& p_theme_type);
	void clear_font(const String& p_name, const String& p_theme_type);
	void get_font_list(const String& p_theme_type, List<String>* p_list) const;
	void add_font_type(const String& p_theme_type);
	void remove_font_type(const String& p_theme_type);
	void rename_font_type(const String& p_old_theme_type, const String& p_theme_type);
	void get_font_type_list(List<String>* p_list) const;

	void set_font_size(const String& p_name, const String& p_theme_type, int p_font_size);
	virtual int get_font_size(const String& p_name, const String& p_theme_type) const;
	bool has_font_size(const String& p_name, const String& p_theme_type) const;
	bool has_font_size_no_default(const String& p_name, const String& p_theme_type) const;
	bool has_font_size_nocheck(const String& p_name, const String& p_theme_type) const;
	void rename_font_size(
		const String& p_old_name, const String& p_name, const String& p_theme_type);
	void clear_font_size(const String& p_name, const String& p_theme_type);
	void get_font_size_list(const String& p_theme_type, List<String>* p_list) const;
	void add_font_size_type(const String& p_theme_type);
	void remove_font_size_type(const String& p_theme_type);
	void rename_font_size_type(const String& p_old_theme_type, const String& p_theme_type);
	void get_font_size_type_list(List<String>* p_list) const;

	void set_color(const String& p_name, const String& p_theme_type, const Color& p_color);
	virtual Color get_color(const String& p_name, const String& p_theme_type) const;
	bool has_color(const String& p_name, const String& p_theme_type) const;
	bool has_color_nocheck(const String& p_name, const String& p_theme_type) const;
	void rename_color(
		const String& p_old_name, const String& p_name, const String& p_theme_type);
	void clear_color(const String& p_name, const String& p_theme_type);
	void get_color_list(const String& p_theme_type, List<String>* p_list) const;
	void add_color_type(const String& p_theme_type);
	void remove_color_type(const String& p_theme_type);
	void rename_color_type(const String& p_old_theme_type, const String& p_theme_type);
	void get_color_type_list(List<String>* p_list) const;

	void set_constant(const String& p_name, const String& p_theme_type, int p_constant);
	virtual int get_constant(const String& p_name, const String& p_theme_type) const;
	bool has_constant(const String& p_name, const String& p_theme_type) const;
	bool has_constant_nocheck(const String& p_name, const String& p_theme_type) const;
	void rename_constant(
		const String& p_old_name, const String& p_name, const String& p_theme_type);
	void clear_constant(const String& p_name, const String& p_theme_type);
	void get_constant_list(const String& p_theme_type, List<String>* p_list) const;
	void add_constant_type(const String& p_theme_type);
	void remove_constant_type(const String& p_theme_type);
	void rename_constant_type(const String& p_old_theme_type, const String& p_theme_type);
	void get_constant_type_list(List<String>* p_list) const;

	bool has_theme_item(
		DataType p_data_type, const String& p_name, const String& p_theme_type) const;
	bool has_theme_item_nocheck(
		DataType p_data_type, const String& p_name, const String& p_theme_type) const;
	void rename_theme_item(DataType p_data_type, const String& p_old_name,
		const String& p_name, const String& p_theme_type);
	void clear_theme_item(
		DataType p_data_type, const String& p_name, const String& p_theme_type);
	void get_theme_item_list(
		DataType p_data_type, const String& p_theme_type, List<String>* p_list) const;
	void add_theme_item_type(DataType p_data_type, const String& p_theme_type);
	void remove_theme_item_type(DataType p_data_type,
const String& p_theme_type);
	void rename_theme_item_type(
		DataType p_data_type, const String& p_old_theme_type, const String& p_theme_type);
	void get_theme_item_type_list(DataType p_data_type, List<String>* p_list) const;

	void set_type_variation(const String& p_theme_type, const String& p_base_type);
	bool is_type_variation(const String& p_theme_type, const String& p_base_type) const;
	void clear_type_variation(const String& p_theme_type);
	String get_type_variation_base(const String& p_theme_type) const;
	void get_type_variation_list(const String& p_base_type, List<String>* p_list) const;

	void add_type(const String& p_theme_type);
	void remove_type(const String& p_theme_type);
	void rename_type(const String& p_old_theme_type, const String& p_theme_type);
	void get_type_list(List<String>* p_list) const;
	void get_type_dependencies(const String& p_base_type, const String& p_type_variant,
		Vector<String>& r_result);

	void merge_with(const Ref<Theme>& p_other);
	void clear();

	Theme();
	~Theme();
};



#define ANIM_MIN_LENGTH 0.001
#define ANIM_MIN_LENGTH 0.001


class Tweener;
class Viewport;
using Window = Viewport;
using SubViewport = Viewport;
using Popup = Viewport;
using PopupPanel = Viewport;
using PopupMenu = Viewport;
using AcceptDialog = Viewport;
using ConfirmationDialog = Viewport;
using FileDialog = Viewport;
class Node;
class StyleBox;
class ThemeContext;

namespace ThemeDB
{
	typedef void (*ThemeItemSetter)(Node*, const String&, const String&);

	// Binding descriptor mapping a Control property to a Theme item and setter callback.
	struct ThemeItemBind
	{
		Theme::DataType data_type = (Theme::DataType)0;
		String class_name;
		String item_name;
		String type_name;
		bool external = false;
		ThemeItemSetter setter = nullptr;
	};

	struct Data
	{
		Ref<Theme> default_theme;
		Ref<Theme> project_theme;

		float fallback_base_scale = 1.0f;
		Ref<Font> fallback_font;
		int fallback_font_size = 16;
		Ref<Texture2D> fallback_icon;
		Ref<StyleBox> fallback_stylebox;

		ThemeContext* default_theme_context = nullptr;
		HashMap<Node*, ThemeContext*> theme_contexts;

		HashMap<String, HashMap<String, ThemeItemBind>> theme_item_binds;
		HashMap<String, List<ThemeItemBind>> theme_item_binds_list;
	};

	inline Data* data = nullptr;

	void _propagate_theme_context(Node* p_from_node, ThemeContext* p_context);
	void _init_default_theme_context();
	void _finalize_theme_contexts();
	void _sort_theme_items();

	void initialize();
	void finalize();
	_FORCE_INLINE_ bool is_initialized() { return data != nullptr; }

	void initialize_theme();
	void initialize_theme_noproject();
	void finalize_theme();

	void set_default_theme(const Ref<Theme>& p_default);
	Ref<Theme> get_default_theme();

	void set_project_theme(const Ref<Theme>& p_project_default);
	Ref<Theme> get_project_theme();

	void set_fallback_base_scale(float p_base_scale);
	float get_fallback_base_scale();

	void set_fallback_font(const Ref<Font>& p_font);
	Ref<Font> get_fallback_font();

	void set_fallback_font_size(int p_font_size);
	int get_fallback_font_size();

	void set_fallback_icon(const Ref<Texture2D>& p_icon);
	Ref<Texture2D> get_fallback_icon();

	void set_fallback_stylebox(const Ref<StyleBox>& p_stylebox);
	Ref<StyleBox> get_fallback_stylebox();

	void get_native_type_dependencies(const String& p_base_type, Vector<String>& r_result);

	ThemeContext* create_theme_context(Node* p_node, Vector<Ref<Theme>>& p_themes);
	void destroy_theme_context(Node* p_node);

	ThemeContext* get_theme_context(Node* p_node);
	ThemeContext* get_default_theme_context();
	ThemeContext* get_nearest_theme_context(Node* p_for_node);

	void bind_class_item(Theme::DataType p_data_type, const String& p_class_name,
		const String& p_prop_name, const String& p_item_name, ThemeItemSetter p_setter);
	void bind_class_external_item(Theme::DataType p_data_type, const String& p_class_name,
		const String& p_prop_name, const String& p_item_name, const String& p_type_name,
		ThemeItemSetter p_setter);
	void update_class_instance_items(Node* p_instance);

	void get_class_items(const String& p_class_name, List<ThemeItemBind>* r_list,
		bool p_include_inherited = false, Theme::DataType p_filter_type = Theme::DATA_TYPE_MAX);
} // namespace ThemeDB

class ThemeContext
{
public:

	Node* node = nullptr;
	ThemeContext* parent = nullptr;

	// Themes are stacked in the order of relevance, for easy iteration.
	// This means that the first theme is the one you should check first,
	// and the last theme is the fallback theme where every lookup ends.
	Vector<Ref<Theme>> themes;

	void _emit_changed();

public:
	void set_themes(Vector<Ref<Theme>>& p_themes);
	const Vector<Ref<Theme>> get_themes() const;
	Ref<Theme> get_fallback_theme() const;
};

class Control;
class Node;
class ThemeContext;

class ThemeOwner
{
	Node* holder = nullptr;

	Node* owner_node = nullptr;
	ThemeContext* owner_context = nullptr;

	void _owner_context_changed();
	ThemeContext* _get_active_owner_context() const;

	Node* _get_next_owner_node(Node* p_from_node) const;
	Ref<Theme> _get_owner_node_theme(Node* p_owner_node) const;

public:
	// Theme owner node.
	void set_owner_node(Node* p_node);

	Node* get_owner_node() const { return owner_node; }

	bool has_owner_node() const { return owner_node != nullptr; }

	void set_owner_context(ThemeContext* p_context, bool p_propagate = true);

	// Theme propagation.

	void assign_theme_on_parented(Node* p_for_node);
	void clear_theme_on_unparented(Node* p_for_node);
	void propagate_theme_changed(Node* p_to_node, Node* p_owner_node, bool p_notify, bool p_assign);

	// Theme lookup.

	void get_theme_type_dependencies(
		const Node* p_for_node, const String& p_theme_type, Vector<String>& r_result) const;

	bool has_theme_item_in_types(Theme::DataType p_data_type, const String& p_name,
		const Vector<String>& p_theme_types);

	float get_theme_default_base_scale();
	Ref<Font> get_theme_default_font();
	int get_theme_default_font_size();

	ThemeOwner(Node* p_holder) { holder = p_holder; }
};


class Node;
class Tween final
{
	VOLTAIRE_REFCOUNT_BODY(Tween)
private:
	friend class Tweener;

public:
	enum TweenProcessMode
	{
		TWEEN_PROCESS_PHYSICS,
		TWEEN_PROCESS_IDLE,
	};

	enum TweenPauseMode
	{
		TWEEN_PAUSE_BOUND,
		TWEEN_PAUSE_STOP,
		TWEEN_PAUSE_PROCESS,
	};

	enum TransitionType
	{
		TRANS_LINEAR,
		TRANS_SINE,
		TRANS_QUINT,
		TRANS_QUART,
		TRANS_QUAD,
		TRANS_EXPO,
		TRANS_ELASTIC,
		TRANS_CUBIC,
		TRANS_CIRC,
		TRANS_BOUNCE,
		TRANS_BACK,
		TRANS_SPRING,
		TRANS_MAX
	};

	enum EaseType
	{
		EASE_IN,
		EASE_OUT,
		EASE_IN_OUT,
		EASE_OUT_IN,
		EASE_MAX
	};

private:
	TweenProcessMode process_mode = TweenProcessMode::TWEEN_PROCESS_IDLE;
	TweenPauseMode pause_mode = TweenPauseMode::TWEEN_PAUSE_BOUND;
	TransitionType default_transition = TransitionType::TRANS_LINEAR;
	EaseType default_ease = EaseType::EASE_IN_OUT;

	bool is_in_tree = false;
	LocalVector<List<Ref<Tweener>>> tweeners;
	LocalVector<Ref<Tween>> subtweens;
	double total_time = 0;
	int current_step = -1;
	int loops = 1;
	int loops_done = 0;
	float speed_scale = 1;
	bool ignore_time_scale = false;

	Node* bound_node = nullptr;
	bool is_bound = false;
	bool started = false;
	bool running = true;
	bool in_step = false;
	bool dead = false;
	bool valid = false;
	bool default_parallel = false;
	bool parallel_enabled = false;
#ifdef DEBUG_ENABLED
	bool is_infinite = false;
#endif

	typedef real_t (*interpolater)(real_t t, real_t b, real_t c, real_t d);
	static interpolater interpolaters[TRANS_MAX][EASE_MAX];

	void _start_tweeners();
	void _stop_internal(bool p_reset);

protected:
	String _to_string();

public:
	Ref<Tweener> tween_interval(double p_time);
	Ref<Tweener> tween_subtween(Tween* rp_subtween);
	Ref<Tweener> tween_callback(void (*p_callback)() = nullptr);
	Ref<Tweener> tween_property(const Vector<String>& p_property, double p_duration);
	Ref<Tweener> tween_method(double p_duration);
	void append(Ref<Tweener> p_tweener);

	bool custom_step(double p_delta);
	void stop();
	void pause();
	void play();
	void kill();

	bool has_tweeners() const;
	bool is_running();
	bool is_valid();
	void clear();

	Tween* bind_node(const Node* rp_node);
	Tween* set_process_mode(TweenProcessMode p_mode);
	TweenProcessMode get_process_mode() const;
	Tween* set_pause_mode(TweenPauseMode p_mode);
	TweenPauseMode get_pause_mode() const;
	Tween* set_ignore_time_scale(bool p_ignore = true);
	bool is_ignoring_time_scale() const;

	Tween* set_parallel(bool p_parallel);
	Tween* set_loops(int p_loops);
	int get_loops_left() const;
	Tween* set_speed_scale(float p_speed);
	Tween* set_trans(TransitionType p_trans);
	TransitionType get_trans() const;
	Tween* set_ease(EaseType p_ease);
	EaseType get_ease() const;

	Tween* parallel();
	Tween* chain();

	static real_t run_equation(
		TransitionType p_trans_type, EaseType p_ease_type, real_t t, real_t b, real_t c, real_t d);

	bool step(double p_delta);
	bool can_process(bool p_tree_paused) const;
	Node* get_bound_node() const;
	double get_total_time() const;

	Tween();
	explicit Tween(bool p_in_tree);
	~Tween();
};

class Tweener final
{
	VOLTAIRE_REFCOUNT_BODY(Tweener)
private:
	friend class Tween;

public:
	enum Type
	{
		TWEENER_INTERVAL,
		TWEENER_CALLBACK,
		TWEENER_SUBTWEEN,
		TWEENER_PROPERTY,
		TWEENER_METHOD,
		TWEENER_AWAIT,
	};

	Type get_type() const { return type; }

	Ref<Tweener> from(double p_value);
	Ref<Tweener> from_current();
	Ref<Tweener> as_relative();
	Ref<Tweener> set_trans(Tween::TransitionType p_trans);
	Ref<Tweener> set_ease(Tween::EaseType p_ease);
	Ref<Tweener> set_custom_interpolator(real_t (*p_interpolator)(real_t));
	Ref<Tweener> set_delay(double p_delay);
	Ref<Tweener> set_timeout(double p_timeout);

	void set_tween(const Ref<Tween>& p_tween);
	void start();
	bool step(double& r_delta);

	Tweener();
	explicit Tweener(Type p_type);
	Tweener(Type p_type, double p_duration);
	explicit Tweener(const Ref<Tween>& p_subtween);
	~Tweener() = default;

	Ref<Tween> subtween;

private:
	Ref<Tween> _get_tween();
	void _finish();

	Type type = TWEENER_INTERVAL;
	Tween* tween = nullptr;
	Vector<String> property;
	real_t (*custom_interpolator)(real_t) = nullptr;
	void (*callback)() = nullptr;

	double elapsed_time = 0.0;
	double duration = 0.0;
	double delay = 0.0;
	double timeout = -1.0;
	double initial_val = 0.0;
	Tween::TransitionType trans_type = Tween::TRANS_MAX;
	Tween::EaseType ease_type = Tween::EASE_MAX;

	bool finished = false;
	bool do_continue = true;
	bool do_continue_delayed = false;
	bool relative = false;
	bool received = false;
};
#include <utility>




class PackedScene;

namespace SceneStrings
{
	struct Data
	{
		const String Editor = "Editor";
		const String EditorFonts = "EditorFonts";
		const String EditorIcons = "EditorIcons";
		const String EditorStyles = "EditorStyles";

		const String resized = "resized";
		const String draw = "draw";
		const String hidden = "hidden";
		const String visibility_changed = "visibility_changed";

		const String input_event = "input_event";
		const String gui_input = "gui_input";
		const String window_input = "window_input";
		const String nonclient_window_input = "nonclient_window_input";

		const String tree_entered = "tree_entered";
		const String tree_exiting = "tree_exiting";
		const String tree_exited = "tree_exited";
		const String ready = "ready";
		const String _ready = "_ready";

		const String item_rect_changed = "item_rect_changed";
		const String size_flags_changed = "size_flags_changed";
		const String maximum_size_changed = "maximum_size_changed";
		const String minimum_size_changed = "minimum_size_changed";
		const String sleeping_state_changed = "sleeping_state_changed";
		const String node_configuration_warning_changed = "node_configuration_warning_changed";
		const String update = "update";
		const String updated = "updated";

		const String line_separation = "line_separation";
		const String paragraph_separation = "paragraph_separation";
		const String font = "font";
		const String font_size = "font_size";
		const String font_color = "font_color";

		const String mouse_entered = "mouse_entered";
		const String mouse_exited = "mouse_exited";
		const String mouse_shape_entered = "mouse_shape_entered";
		const String mouse_shape_exited = "mouse_shape_exited";
		const String focus_entered = "focus_entered";
		const String focus_exited = "focus_exited";

		const String pre_sort_children = "pre_sort_children";
		const String sort_children = "sort_children";

		const String finished = "finished";
		const String animation_finished = "animation_finished";
		const String animation_changed = "animation_changed";
		const String animation_started = "animation_started";
		const String RESET = "RESET";

		const String pose_updated = "pose_updated";
		const String skeleton_updated = "skeleton_updated";
		const String bone_enabled_changed = "bone_enabled_changed";
		const String show_rest_only_changed = "show_rest_only_changed";

		const String body_shape_entered = "body_shape_entered";
		const String body_entered = "body_entered";
		const String body_shape_exited = "body_shape_exited";
		const String body_exited = "body_exited";

		const String area_shape_entered = "area_shape_entered";
		const String area_shape_exited = "area_shape_exited";

		const String screen_entered = "screen_entered";
		const String screen_exited = "screen_exited";

		const String _spatial_editor_group = "_spatial_editor_group";
		const String _request_gizmo = "_request_gizmo";

		const String offset = "offset";
		const String rotation_mode = "rotation_mode";
		const String rotate = "rotate";
		const String h_offset = "h_offset";
		const String v_offset = "v_offset";

		const String area_entered = "area_entered";
		const String area_exited = "area_exited";

		const String frame_changed = "frame_changed";
		const String texture_changed = "texture_changed";

		const String autoplay = "autoplay";
		const String blend_times = "blend_times";
		const String speed = "speed";

		const String default_ = "default"; // default would conflict with C++ keyword.
		const String output = "output";

		const String Master = "Master"; // Audio bus name.

		const String theme_changed = "theme_changed";
		const String shader = "shader";
		const String shader_overrides_group = "_shader_overrides_group_";
		const String shader_overrides_group_active = "_shader_overrides_group_active_";

		const String _custom_type_script = "_custom_type_script";

		const String pressed = "pressed";
		const String id_pressed = "id_pressed";
		const String toggled = "toggled";
		const String hover = "hover";

		const String panel = "panel";
		const String item_selected = "item_selected";
		const String confirmed = "confirmed";

		const String text_changed = "text_changed";
		const String text_submitted = "text_submitted";
		const String value_changed = "value_changed";

		const String Start = "Start";
		const String End = "End";
		const String state_started = "state_started";
		const String state_finished = "state_finished";

		const String FlatButton = "FlatButton";
	};

	inline Data* data = nullptr;

	inline void initialize()
	{
		if (!data) {
			data = memnew(Data);
		}
	}

	inline void finalize()
	{
		if (data) {
			memdelete(data);
			data = nullptr;
		}
	}

	_FORCE_INLINE_ bool is_initialized() { return data != nullptr; }

	_FORCE_INLINE_ Data* _get_data()
	{
		if (!data) {
			initialize();
		}
		return data;
	}

} // namespace SceneStrings

#define SceneString(m_name) SceneStrings::_get_data()->m_name

class CanvasLayer;
class Control;
class MultiplayerAPI;
class SceneState;
class StyleBox;
class Tween;
class Tweener;
class Viewport;
using SubViewport = Viewport;
using Window = Viewport;
using Popup = Viewport;
using PopupMenu = Viewport;
using Dialog = Viewport;
using FileDialog = Viewport;
class World2D;
class Node;
using CanvasItem = Node;
using SceneTreeGroup = Pair<Vector<Node*>, bool>;
struct CanvasItemState;

SAFE_FLAG_TYPE_PUN_GUARANTEES
SAFE_NUMERIC_TYPE_PUN_GUARANTEES(uint32_t)

// During group processing, these are thread-safe.
// Outside group processing, these avoid the cost of sync by working as plain primitive types.
union NodeMTFlag
{
	SafeFlag mt;
	bool st;

	NodeMTFlag() : mt{} {}
};

template <typename T> union NodeMTNumeric
{
	SafeNumeric<T> mt;
	T st;

	NodeMTNumeric() : mt{} {}
};

namespace NodeEnums
{
enum ProcessMode : unsigned int
{
	PROCESS_MODE_INHERIT,
	PROCESS_MODE_PAUSABLE,
	PROCESS_MODE_WHEN_PAUSED,
	PROCESS_MODE_ALWAYS,
	PROCESS_MODE_DISABLED,
};

enum ProcessThreadGroup
{
	PROCESS_THREAD_GROUP_INHERIT,
	PROCESS_THREAD_GROUP_MAIN_THREAD,
	PROCESS_THREAD_GROUP_SUB_THREAD,
};

enum PhysicsInterpolationMode : unsigned int
{
	PHYSICS_INTERPOLATION_MODE_INHERIT,
	PHYSICS_INTERPOLATION_MODE_ON,
	PHYSICS_INTERPOLATION_MODE_OFF,
};

enum InternalMode
{
	INTERNAL_MODE_DISABLED,
	INTERNAL_MODE_FRONT,
	INTERNAL_MODE_BACK,
};

enum AutoTranslateMode : unsigned int
{
	AUTO_TRANSLATE_MODE_INHERIT,
	AUTO_TRANSLATE_MODE_ALWAYS,
	AUTO_TRANSLATE_MODE_DISABLED,
};
} // namespace NodeEnums

struct NodeState
{
	using GroupData = Pair<bool, SceneTreeGroup*>;
	using ReadyCallback = void (*)(Node* p_node, void* p_user_data);
	using ProcessCallback = void (*)(Node* p_node, double p_delta, void* p_user_data);
	using InputCallback = void (*)(Node* p_node, const InputEvent& p_event, void* p_user_data);

	String scene_file_path;
	Ref<SceneState> instance_state;
	Ref<SceneState> inherited_state;
	bool inside_tree = false;

	Node* parent = nullptr;
	Node* owner = nullptr;
	HashMap<String, Node*> children;
	mutable bool children_cache_dirty = false;
	mutable LocalVector<Node*> children_cache;
	HashMap<String, Node*> owned_unique_nodes;
	bool unique_name_in_owner = false;
	NodeEnums::InternalMode internal_mode = NodeEnums::INTERNAL_MODE_DISABLED;
	mutable int internal_children_front_count_cache = 0;
	mutable int internal_children_back_count_cache = 0;
	mutable int external_children_count_cache = 0;
	mutable int index = -1;
	int32_t depth = -1;
	int blocked = 0;
	String name;

	String editor_description;

	Viewport* viewport = nullptr;

	mutable RID accessibility_element;

	HashMap<String, GroupData> grouped;
	List<Node*>::Element* OW = nullptr;
	List<Node*> owned;

	Node* process_owner = nullptr;
	NodeEnums::ProcessThreadGroup process_thread_group = NodeEnums::PROCESS_THREAD_GROUP_INHERIT;
	Node* process_thread_group_owner = nullptr;
	int process_thread_group_order = 0;
	uint32_t process_thread_messages = 0;
	void* process_group = nullptr;

	int multiplayer_authority = 1;

	int process_priority = 0;
	int physics_process_priority = 0;

	NodeEnums::ProcessMode process_mode : 3 = NodeEnums::PROCESS_MODE_INHERIT;
	NodeEnums::PhysicsInterpolationMode physics_interpolation_mode : 2 =
		NodeEnums::PHYSICS_INTERPOLATION_MODE_INHERIT;
	NodeEnums::AutoTranslateMode auto_translate_mode : 2 = NodeEnums::AUTO_TRANSLATE_MODE_INHERIT;

	bool physics_process : 1 = false;
	bool process : 1 = false;

	bool physics_process_internal : 1 = false;
	bool process_internal : 1 = false;

	bool input : 1 = false;
	bool shortcut_input : 1 = false;
	bool unhandled_input : 1 = false;
	bool unhandled_key_input : 1 = false;

	bool physics_interpolated : 1 = true;
	bool physics_interpolation_reset_requested : 1 = false;
	bool physics_interpolated_client_side : 1 = false;

	bool use_identity_transform : 1 = false;
	bool use_placeholder : 1 = false;

	bool display_folded : 1 = false;
	bool editable_instance : 1 = false;

	bool ready_notified : 1 = false;
	bool ready_first : 1 = true;
	bool queued_for_deletion : 1 = false;

	mutable bool is_auto_translating : 1 = true;
	mutable bool is_auto_translate_dirty : 1 = true;

	mutable bool is_translation_domain_inherited : 1 = true;
	mutable bool is_translation_domain_dirty : 1 = true;

	int32_t unique_scene_id = 0;

	mutable NodePath* path_cache = nullptr;

	void* user_data = nullptr;
	ReadyCallback ready_callback = nullptr;
	ProcessCallback process_callback = nullptr;
	ProcessCallback physics_process_callback = nullptr;
	InputCallback input_callback = nullptr;
	String script_path;
	String script_source;
	Vector3 script_velocity;
	double script_lifetime = -1.0;
	bool script_initialized = false;
};

class Node
{
	friend class CanvasLayer;
	friend class Node2D;
	friend class Control;
	friend class Viewport;

protected:
	using MTFlag = NodeMTFlag;
	template <typename T> using MTNumeric = NodeMTNumeric<T>;

	virtual void _notificationv(int p_what, bool p_reversed)
	{
		if (!p_reversed) {
			_notification(p_what);
			if (node_type_flags & NODE_FLAG_CANVAS_ITEM) {
				_canvas_item_notification(p_what);
			}
		}
		else {
			if (node_type_flags & NODE_FLAG_CANVAS_ITEM) {
				_canvas_item_notification(p_what);
			}
			_notification(p_what);
		}
	}

public:
	enum NodeTypeFlags : uint32_t
	{
		NODE_FLAG_NONE               = 0,
		NODE_FLAG_CANVAS_ITEM        = 1u << 0,
		NODE_FLAG_NODE_2D            = 1u << 1,
		NODE_FLAG_SPRITE_2D          = 1u << 2,
		NODE_FLAG_PHYSICS_BODY_2D    = 1u << 3,
		NODE_FLAG_COLLISION_SHAPE_2D = 1u << 4,
		NODE_FLAG_BONE_2D            = 1u << 5,
		NODE_FLAG_PARALLAX_LAYER     = 1u << 6,
		NODE_FLAG_CONTROL            = 1u << 7,
		NODE_FLAG_GRAPH_NODE         = 1u << 8,
		NODE_FLAG_CANVAS_LAYER       = 1u << 9,
		NODE_FLAG_VIEWPORT           = 1u << 10,
		NODE_FLAG_WINDOW             = 1u << 11,
		NODE_FLAG_TIMER              = 1u << 12,
		NODE_FLAG_NODE_3D            = 1u << 13,
		NODE_FLAG_CAMERA_3D          = 1u << 14,
		NODE_FLAG_LIGHT_3D           = 1u << 15,
		NODE_FLAG_WORLD_ENVIRONMENT  = 1u << 16,
		NODE_FLAG_MESH_INSTANCE_3D   = 1u << 17,
		NODE_FLAG_PHYSICS_BODY_3D    = 1u << 18,
		NODE_FLAG_COLLISION_SHAPE_3D = 1u << 19,
		NODE_FLAG_PATH_3D            = 1u << 20,
		NODE_FLAG_XR_ORIGIN_3D       = 1u << 21,
		NODE_FLAG_SPRING_BONE_3D     = 1u << 22,
		NODE_FLAG_PHYSICAL_BONE_3D   = 1u << 23,
		NODE_FLAG_SKELETON_3D        = 1u << 24,
		NODE_FLAG_ANIMATION_MIXER    = 1u << 25,
	};
	uint32_t node_type_flags = 0;
	bool has_node_flag(uint32_t p_flag) const { return (node_type_flags & p_flag) != 0; }

	using ReadyCallback = void (*)(Node* p_node, void* p_user_data);
	using ProcessCallback = void (*)(Node* p_node, double p_delta, void* p_user_data);
	using InputCallback = void (*)(Node* p_node, const InputEvent& p_event, void* p_user_data);
	using DrawCallback = void (*)(Node*);
	using DestroyObserverFunc = void (*)(Node* p_node);
	using ExternalScriptCheckFunc = bool (*)(const String& p_script_path, const String& p_script_source);
	using ExternalScriptNotifyFunc = void (*)(Node* p_node, int p_what, double p_delta);

	static void set_runtime_script_hooks(DestroyObserverFunc p_on_destroy,
		ExternalScriptCheckFunc p_is_external_script, ExternalScriptNotifyFunc p_on_script_notify);

	DrawCallback draw_callback = nullptr;
	RID canvas_item;
	bool drawing = false;

	enum TextureFilter
	{
		TEXTURE_FILTER_PARENT_NODE,
		TEXTURE_FILTER_NEAREST,
		TEXTURE_FILTER_LINEAR,
		TEXTURE_FILTER_NEAREST_WITH_MIPMAPS,
		TEXTURE_FILTER_LINEAR_WITH_MIPMAPS,
		TEXTURE_FILTER_NEAREST_WITH_MIPMAPS_ANISOTROPIC,
		TEXTURE_FILTER_LINEAR_WITH_MIPMAPS_ANISOTROPIC,
		TEXTURE_FILTER_MAX
	};

	enum TextureRepeat
	{
		TEXTURE_REPEAT_PARENT_NODE,
		TEXTURE_REPEAT_DISABLED,
		TEXTURE_REPEAT_ENABLED,
		TEXTURE_REPEAT_MIRROR,
		TEXTURE_REPEAT_MAX,
	};

	enum ClipChildrenMode
	{
		CLIP_CHILDREN_DISABLED,
		CLIP_CHILDREN_ONLY,
		CLIP_CHILDREN_AND_DRAW,
		CLIP_CHILDREN_MAX,
	};

	enum OversamplingWithScale
	{
		OVERSAMPLING_WITH_SCALE_PARENT_NODE,
		OVERSAMPLING_WITH_SCALE_DISABLED,
		OVERSAMPLING_WITH_SCALE_ENABLED,
		OVERSAMPLING_WITH_SCALE_MAX,
	};

	static constexpr int DEFAULT_FONT_SIZE = 16;

	void notification(int p_what, bool p_reversed = false)
	{
		_notificationv(p_what, p_reversed);
	}

	using ProcessMode = NodeEnums::ProcessMode;
	static constexpr ProcessMode PROCESS_MODE_INHERIT = NodeEnums::PROCESS_MODE_INHERIT;
	static constexpr ProcessMode PROCESS_MODE_PAUSABLE = NodeEnums::PROCESS_MODE_PAUSABLE;
	static constexpr ProcessMode PROCESS_MODE_WHEN_PAUSED = NodeEnums::PROCESS_MODE_WHEN_PAUSED;
	static constexpr ProcessMode PROCESS_MODE_ALWAYS = NodeEnums::PROCESS_MODE_ALWAYS;
	static constexpr ProcessMode PROCESS_MODE_DISABLED = NodeEnums::PROCESS_MODE_DISABLED;

	using ProcessThreadGroup = NodeEnums::ProcessThreadGroup;
	static constexpr ProcessThreadGroup PROCESS_THREAD_GROUP_INHERIT = NodeEnums::PROCESS_THREAD_GROUP_INHERIT;
	static constexpr ProcessThreadGroup PROCESS_THREAD_GROUP_MAIN_THREAD = NodeEnums::PROCESS_THREAD_GROUP_MAIN_THREAD;
	static constexpr ProcessThreadGroup PROCESS_THREAD_GROUP_SUB_THREAD = NodeEnums::PROCESS_THREAD_GROUP_SUB_THREAD;

	enum ProcessThreadMessages
	{
		FLAG_PROCESS_THREAD_MESSAGES = 1,
		FLAG_PROCESS_THREAD_MESSAGES_PHYSICS = 2,
		FLAG_PROCESS_THREAD_MESSAGES_ALL = 3,
	};

	using PhysicsInterpolationMode = NodeEnums::PhysicsInterpolationMode;
	static constexpr PhysicsInterpolationMode PHYSICS_INTERPOLATION_MODE_INHERIT = NodeEnums::PHYSICS_INTERPOLATION_MODE_INHERIT;
	static constexpr PhysicsInterpolationMode PHYSICS_INTERPOLATION_MODE_ON = NodeEnums::PHYSICS_INTERPOLATION_MODE_ON;
	static constexpr PhysicsInterpolationMode PHYSICS_INTERPOLATION_MODE_OFF = NodeEnums::PHYSICS_INTERPOLATION_MODE_OFF;

	enum DuplicateFlags
	{
		DUPLICATE_SIGNALS = 1,
		DUPLICATE_GROUPS = 2,
		DUPLICATE_SCRIPTS = 4,
		DUPLICATE_USE_INSTANTIATION = 8,
		DUPLICATE_INTERNAL_STATE = 16,
		DUPLICATE_DEFAULT =
			DUPLICATE_SIGNALS | DUPLICATE_GROUPS | DUPLICATE_SCRIPTS | DUPLICATE_USE_INSTANTIATION,
#ifdef TOOLS_ENABLED
		DUPLICATE_FROM_EDITOR = 32,
#endif
	};

	enum NameCasing
	{
		NAME_CASING_PASCAL_CASE,
		NAME_CASING_CAMEL_CASE,
		NAME_CASING_SNAKE_CASE,
		NAME_CASING_KEBAB_CASE,
	};

	using InternalMode = NodeEnums::InternalMode;
	static constexpr InternalMode INTERNAL_MODE_DISABLED = NodeEnums::INTERNAL_MODE_DISABLED;
	static constexpr InternalMode INTERNAL_MODE_FRONT = NodeEnums::INTERNAL_MODE_FRONT;
	static constexpr InternalMode INTERNAL_MODE_BACK = NodeEnums::INTERNAL_MODE_BACK;

	using AutoTranslateMode = NodeEnums::AutoTranslateMode;
	static constexpr AutoTranslateMode AUTO_TRANSLATE_MODE_INHERIT = NodeEnums::AUTO_TRANSLATE_MODE_INHERIT;
	static constexpr AutoTranslateMode AUTO_TRANSLATE_MODE_ALWAYS = NodeEnums::AUTO_TRANSLATE_MODE_ALWAYS;
	static constexpr AutoTranslateMode AUTO_TRANSLATE_MODE_DISABLED = NodeEnums::AUTO_TRANSLATE_MODE_DISABLED;

#ifdef DEBUG_ENABLED
	static SafeNumeric<uint64_t> total_node_count;
#endif
	enum
	{
		UNIQUE_SCENE_ID_UNASSIGNED = 0
	};

	void _update_process(bool p_enable, bool p_for_children);

private:
	using GroupData = Pair<bool, SceneTreeGroup*>;

	NodeState data;
	mutable CanvasItemState* ci_state = nullptr;

	void _init_canvas_item();
	CanvasItemState* _ensure_ci() const;
	void _canvas_item_notification(int p_what);
	bool _is_global_invalid() const;
	void _set_global_invalid(bool p_invalid) const;
	void _top_level_raise_self();
	void _propagate_visibility_changed(bool p_parent_visible_in_tree);
	void _handle_visibility_change(bool p_visible);
	virtual void _top_level_changed();
	virtual void _top_level_changed_on_parent();
	void _redraw_callback();
	void _enter_canvas();
	void _exit_canvas();
	void _window_visibility_changed();
	static Node* current_item_drawn;
	void _refresh_texture_repeat_cache() const;
	void _update_texture_repeat_changed(bool p_propagate);
	void _refresh_texture_filter_cache() const;
	void _update_texture_filter_changed(bool p_propagate);
	void _notify_transform_deferred();
	const String* _instance_shader_parameter_get_remap(const String& p_name) const;
	void _update_oversampling(bool p_propagate = false);
	bool _is_oversampling_with_scale() const;

	String _get_tree_string_pretty(const String& p_prefix, bool p_last);
	String _get_tree_string(const Node* p_node);

	Node* _get_child_by_name(const String& p_name) const;

	void _replace_connections_target(Node* p_new_target);

	void _validate_child_name(Node* p_child, bool p_force_human_readable = false);
	void _generate_serial_child_name(const Node* p_child, String& name) const;

	void _propagate_enter_tree();
	void _propagate_ready();
	void _propagate_exit_tree();
	void _propagate_after_exit_tree();
	void _propagate_physics_interpolated(bool p_interpolated);
	void _propagate_physics_interpolation_reset_requested(bool p_requested);
	void _propagate_process_owner(
		Node* p_owner, int p_pause_notification, int p_enabled_notification);
	void _propagate_groups_dirty();
	void _propagate_translation_domain_dirty();

	void _duplicate_scripts(const Node* p_original, Node* p_copy) const;
	void _duplicate_properties(
		const Node* p_root, const Node* p_original, Node* p_copy, int p_flags) const;
	void _duplicate_signals(const Node* p_original, Node* p_copy) const;
	Node* _duplicate(int p_flags, HashMap<const Node*, Node*>* r_duplimap = nullptr) const;

	friend class SceneTree;

	void _set_tree(bool p_in_tree);
	void _propagate_pause_notification(bool p_enable);
	void _propagate_suspend_notification(bool p_enable);

	_FORCE_INLINE_ bool _can_process(bool p_paused) const;
	_FORCE_INLINE_ bool _is_enabled() const;

	void _release_unique_name_in_owner();
	void _acquire_unique_name_in_owner();

	void _clean_up_owner();

	_FORCE_INLINE_ void _update_children_cache() const
	{
		if (unlikely(data.children_cache_dirty)) {
			_update_children_cache_impl();
		}
	}

	void _update_children_cache_impl() const;

	// Process group management
	void _add_process_group();
	void _remove_process_group();
	void _add_to_process_thread_group();
	void _remove_from_process_thread_group();
	void _remove_tree_from_process_thread_group();
	void _add_tree_to_process_thread_group(Node* p_owner);

	static thread_local Node* current_process_thread_group;

	// Editor only signal to keep the SceneTreeEditor in sync.
#ifdef TOOLS_ENABLED
	void _emit_editor_state_changed();
#else
	void _emit_editor_state_changed() {}
#endif

protected:
	void _block() { data.blocked++; }

	void _unblock() { data.blocked--; }

	void _notification(int p_notification);

	virtual void _physics_interpolated_changed();

	virtual void add_child_notify(Node* p_child);
	virtual void remove_child_notify(Node* p_child);
	virtual void move_child_notify(Node* p_child);
	virtual void owner_changed_notify();

	void _propagate_replace_owner(Node* p_owner, Node* p_by_owner);

	static void _bind_methods();
	static String _get_name_num_separator();

	friend class SceneState;

	void _add_child_nocheck(Node* p_child, const String& p_name,
		InternalMode p_internal_mode = INTERNAL_MODE_DISABLED);
	void _set_owner_nocheck(Node* p_owner);
	void _set_name_nocheck(const String& p_name);

public:
	void _set_physics_interpolated_client_side(bool p_enable)
	{
		data.physics_interpolated_client_side = p_enable;
	}

	bool _is_physics_interpolated_client_side() const
	{
		return data.physics_interpolated_client_side;
	}

	void _set_physics_interpolation_reset_requested(bool p_enable)
	{
		data.physics_interpolation_reset_requested = p_enable;
	}

	bool _is_physics_interpolation_reset_requested() const
	{
		return data.physics_interpolation_reset_requested;
	}

	void _set_use_identity_transform(bool p_enable) { data.use_identity_transform = p_enable; }

	bool _is_using_identity_transform() const { return data.use_identity_transform; }

private:
	int32_t _get_scene_tree_depth() const { return data.depth; }

	// call from SceneTree
	void _call_input(const InputEvent& p_event);
	void _call_shortcut_input(const InputEvent& p_event);
	void _call_unhandled_input(const InputEvent& p_event);
	void _call_unhandled_key_input(const InputEvent& p_event);

	virtual String _to_string();

	// Localization

	virtual String _get_translation_context_with_override(const String& p_context) const
	{
		return p_context;
	}

protected:
	virtual bool _uses_signal_mutex() const { return false; } // Node uses thread guards instead.

	virtual void input(const InputEvent& p_event);
	virtual void unhandled_input(const InputEvent& p_event);
	virtual void unhandled_key_input(const InputEvent& p_key_event);

public:
	enum
	{
		// You can make your own, but don't use the same numbers as other notifications in other
		// nodes.
		NOTIFICATION_ENTER_TREE = 10,
		NOTIFICATION_EXIT_TREE = 11,
		NOTIFICATION_MOVED_IN_PARENT = 12,
		NOTIFICATION_READY = 13,
		NOTIFICATION_PAUSED = 14,
		NOTIFICATION_UNPAUSED = 15,
		NOTIFICATION_PHYSICS_PROCESS = 16,
		NOTIFICATION_PROCESS = 17,
		NOTIFICATION_PARENTED = 18,
		NOTIFICATION_UNPARENTED = 19,
		NOTIFICATION_SCENE_INSTANTIATED = 20,
		NOTIFICATION_DRAG_BEGIN = 21,
		NOTIFICATION_DRAG_END = 22,
		NOTIFICATION_PATH_RENAMED = 23,
		NOTIFICATION_CHILD_ORDER_CHANGED = 24,
		NOTIFICATION_INTERNAL_PROCESS = 25,
		NOTIFICATION_INTERNAL_PHYSICS_PROCESS = 26,
		NOTIFICATION_POST_ENTER_TREE = 27,
		NOTIFICATION_DISABLED = 28,
		NOTIFICATION_ENABLED = 29,
		NOTIFICATION_RESET_PHYSICS_INTERPOLATION = 2001, // A GodotSpace Odyssey.
														 // Keep these linked to Node.

		NOTIFICATION_ACCESSIBILITY_UPDATE = 3000,
		NOTIFICATION_ACCESSIBILITY_INVALIDATE = 3001,

		NOTIFICATION_WM_MOUSE_ENTER = 1002,
		NOTIFICATION_WM_MOUSE_EXIT = 1003,
		NOTIFICATION_WM_WINDOW_FOCUS_IN = 1004,
		NOTIFICATION_WM_WINDOW_FOCUS_OUT = 1005,
		NOTIFICATION_WM_CLOSE_REQUEST = 1006,
		NOTIFICATION_WM_GO_BACK_REQUEST = 1007,
		NOTIFICATION_WM_SIZE_CHANGED = 1008,
		NOTIFICATION_WM_DPI_CHANGE = 1009,
		NOTIFICATION_VP_MOUSE_ENTER = 1010,
		NOTIFICATION_VP_MOUSE_EXIT = 1011,
		NOTIFICATION_WM_POSITION_CHANGED = 1012,
		NOTIFICATION_WM_OUTPUT_MAX_LINEAR_VALUE_CHANGED = 1013,

		// Keep these in sync with MainLoop.
		NOTIFICATION_OS_MEMORY_WARNING = 2009,
		NOTIFICATION_TRANSLATION_CHANGED = 2010,
		NOTIFICATION_WM_ABOUT = 2011,
		NOTIFICATION_CRASH = 2012,
		NOTIFICATION_OS_IME_UPDATE = 2013,
		NOTIFICATION_APPLICATION_RESUMED = 2014,
		NOTIFICATION_APPLICATION_PAUSED = 2015,
		NOTIFICATION_APPLICATION_FOCUS_IN = 2016,
		NOTIFICATION_APPLICATION_FOCUS_OUT = 2017,
		NOTIFICATION_TEXT_SERVER_CHANGED = 2018,
		NOTIFICATION_APPLICATION_PIP_MODE_ENTERED = 2019,
		NOTIFICATION_APPLICATION_PIP_MODE_EXITED = 2020,

		// Editor specific node notifications
		NOTIFICATION_EDITOR_PRE_SAVE = 9001,
		NOTIFICATION_EDITOR_POST_SAVE = 9002,
		NOTIFICATION_SUSPENDED = 9003,
		NOTIFICATION_UNSUSPENDED = 9004,

		// 2D / CanvasItem notifications
		NOTIFICATION_TRANSFORM_CHANGED = 2000,
		NOTIFICATION_DRAW = 30,
		NOTIFICATION_VISIBILITY_CHANGED = 31,
		NOTIFICATION_ENTER_CANVAS = 32,
		NOTIFICATION_EXIT_CANVAS = 33,
		NOTIFICATION_LOCAL_TRANSFORM_CHANGED = 35,
		NOTIFICATION_WORLD_2D_CHANGED = 36,
	};

	/* NODE/TREE */

	String get_name() const;
	String get_description(bool p_show_not_in_tree = false) const;
	void set_name(const String& p_name);

	InternalMode get_internal_mode() const;

	// FIX: Check the hardcoded default args; remove if possible
	void add_child(Node* rp_child, bool p_force_readable_name = false,
		InternalMode p_internal = InternalMode::INTERNAL_MODE_DISABLED);
	// FIX: Check the hardcoded default arg; remove if possible
	void add_sibling(Node* rp_sibling, bool p_force_readable_name = false);
	void remove_child(Node* rp_child);

	/// Optimal way to iterate the children of this node.
	/// The caller is responsible to ensure:
	/// - The thread has the rights to access the node (is_accessible_from_caller_thread() == true).
	/// - No children are inserted, removed, or have their index changed during iteration.
	template <bool p_include_internal = true> Span<Node*> iterate_children() const;

	int get_child_count(bool p_include_internal = true) const;
	Node* get_child(int p_index, bool p_include_internal = true) const;
	Vector<Node*> get_children(bool p_include_internal = true) const;
	bool has_node(const NodePath& p_path) const;
	Node* get_node(const NodePath& p_path) const;
	Node* get_node_or_null(const NodePath& p_path) const;
	Node* find_child(const String& p_pattern, bool p_recursive = true, bool p_owned = true) const;
	Vector<Node*> find_children(const String& p_pattern, const String& p_type,
		bool p_recursive = true, bool p_owned = true) const;
	bool has_node_and_resource(const NodePath& p_path) const;
	Node* get_node_and_resource(const NodePath& p_path, Ref<Resource>& r_res,
		Vector<String>& r_leftover_subpath, bool p_last_is_property = true) const;

	void reparent(Node* rp_parent, bool p_keep_global_transform = true);
	Node* get_parent() const;
	Node* find_parent(const String& p_pattern) const;

	void set_unique_scene_id(int32_t p_unique_id);
	int32_t get_unique_scene_id() const;

	Window* get_window() const;
	Window* get_non_popup_window() const;
	Window* get_last_exclusive_window() const;

	_FORCE_INLINE_ bool is_inside_tree() const { return data.inside_tree; }

	bool is_internal() const { return data.internal_mode != INTERNAL_MODE_DISABLED; }

	bool is_ancestor_of(const Node* rp_node) const;
	bool is_greater_than(const Node* rp_node) const;

	NodePath get_path() const;
	NodePath get_path_to(const Node* rp_node, bool p_use_unique_path = false) const;
	Node* find_common_parent_with(const Node* p_node) const;

	void add_to_group(const String& p_identifier, bool p_persistent = false);
	void remove_from_group(const String& p_identifier);
	bool is_in_group(const String& p_identifier) const;

	using GroupInfo = Pair<String, bool>;

	void get_groups(List<GroupInfo>* p_groups) const;
	int get_persistent_group_count() const;

	void move_child(Node* rp_child, int p_index);
	void _move_child(Node* p_child, int p_index, bool p_ignore_end = false);

	void set_owner(Node* p_owner);
	Node* get_owner() const;
	void get_owned_by(Node* p_by, List<Node*>* p_owned);

	void set_unique_name_in_owner(bool p_enabled);
	bool is_unique_name_in_owner() const;

	_FORCE_INLINE_ int get_index(bool p_include_internal = true) const
	{
		// p_include_internal = false doesn't make sense if the node is internal.
		ERR_FAIL_COND_V_MSG(!p_include_internal && data.internal_mode != INTERNAL_MODE_DISABLED, -1,
			"Node is internal. Can't get index with 'include_internal' being false.");
		if (!data.parent) {
			return data.index;
		}
		data.parent->_update_children_cache();

		if (!p_include_internal) {
			return data.index;
		}
		else {
			switch (data.internal_mode) {
			case INTERNAL_MODE_DISABLED: {
				return data.parent->data.internal_children_front_count_cache + data.index;
			} break;
			case INTERNAL_MODE_FRONT: {
				return data.index;
			} break;
			case INTERNAL_MODE_BACK: {
				return data.parent->data.internal_children_front_count_cache +
					   data.parent->data.external_children_count_cache + data.index;
			} break;
			}
			return -1;
		}
	}

	Tween* create_tween();

	void print_tree();
	void print_tree_pretty();
	String get_tree_string();
	String get_tree_string_pretty();

	void set_scene_file_path(const String& p_scene_file_path);
	String get_scene_file_path() const;

	void set_editor_description(const String& p_editor_description);
	String get_editor_description() const;

	void set_editable_instance(Node* rp_node, bool p_editable);
	bool is_editable_instance(const Node* p_node) const;
	Node* get_deepest_editable_node(Node* p_start_node) const;

#ifdef TOOLS_ENABLED
	void set_property_pinned(const String& p_property, bool p_pinned);
	bool is_property_pinned(const String& p_property) const;
	virtual String get_property_store_alias(const String& p_property) const;
	bool is_part_of_edited_scene() const;
#else
	bool is_part_of_edited_scene() const { return false; }
#endif
	void get_storable_properties(HashSet<String>& r_storable_properties) const;

	/* NOTIFICATIONS */

	void propagate_notification(int p_notification);

	/* PROCESSING */

	void set_physics_process(bool p_process);
	double get_physics_process_delta_time() const;
	bool is_physics_processing() const;

	void set_process(bool p_process);
	double get_process_delta_time() const;
	bool is_processing() const;

	void set_physics_process_internal(bool p_process_internal);
	bool is_physics_processing_internal() const;

	void set_process_internal(bool p_process_internal);
	bool is_processing_internal() const;

	void set_process_priority(int p_priority);
	int get_process_priority() const;

	void set_process_thread_group_order(int p_order);
	int get_process_thread_group_order() const;

	void set_physics_process_priority(int p_priority);
	int get_physics_process_priority() const;

	void set_process_input(bool p_enable);
	bool is_processing_input() const;

	void set_process_shortcut_input(bool p_enable);
	bool is_processing_shortcut_input() const;

	void set_process_unhandled_input(bool p_enable);
	bool is_processing_unhandled_input() const;

	void set_process_unhandled_key_input(bool p_enable);
	bool is_processing_unhandled_key_input() const;

	_FORCE_INLINE_ bool _is_any_processing() const
	{
		return data.process || data.process_internal || data.physics_process ||
			   data.physics_process_internal;
	}

	_FORCE_INLINE_ bool is_accessible_from_caller_thread() const
	{
		if (current_process_thread_group == nullptr) {
			// No thread processing.
			// Only accessible if node is outside the scene tree
			// or access will happen from a node-safe thread.
			return !data.inside_tree || is_current_thread_safe_for_nodes();
		}
		else {
			// Thread processing.
			return current_process_thread_group == data.process_thread_group_owner;
		}
	}

	_FORCE_INLINE_ bool is_readable_from_caller_thread() const
	{
		if (current_process_thread_group == nullptr) {
			// No thread processing.
			// Only accessible if node is outside the scene tree
			// or access will happen from a node-safe thread.
			return is_current_thread_safe_for_nodes() || unlikely(!data.inside_tree);
		}
		else {
			// Thread processing.
			return true;
		}
	}

	_FORCE_INLINE_ static bool is_group_processing() { return current_process_thread_group; }

	void set_process_thread_messages(uint32_t p_flags);
	uint32_t get_process_thread_messages() const;

	void queue_accessibility_update();

	virtual RID get_accessibility_element() const;
	virtual RID get_focused_accessibility_element() const;

	virtual bool accessibility_override_tree_hierarchy() const { return false; }

	virtual Transform2D get_accessibility_transform() const;

	Node* duplicate(int p_flags = DUPLICATE_GROUPS | DUPLICATE_SIGNALS | DUPLICATE_SCRIPTS) const;
#ifdef TOOLS_ENABLED
	Node* duplicate_from_editor(HashMap<const Node*, Node*>& r_duplimap) const;
	Node* duplicate_from_editor(HashMap<const Node*, Node*>& r_duplimap, Node* p_scene_root,
		HashMap<Node*, HashMap<Ref<Resource>, Ref<Resource>>>& p_resource_remap) const;
	void remap_node_resources(Node* p_node, Node* p_scene_root,
		HashMap<Node*, HashMap<Ref<Resource>, Ref<Resource>>>& p_resource_remap) const;
	void remap_nested_resources(
		Ref<Resource> p_resource, HashMap<Ref<Resource>, Ref<Resource>>& p_resource_remap) const;
#endif

	// used by editors, to save what has changed only
	void set_scene_instance_state(const Ref<SceneState>& p_state);
	Ref<SceneState> get_scene_instance_state() const;

	void set_scene_inherited_state(const Ref<SceneState>& p_state);
	Ref<SceneState> get_scene_inherited_state() const;

	void set_scene_instance_load_placeholder(bool p_enable);
	bool get_scene_instance_load_placeholder() const;

	void replace_by(Node* rp_node, bool p_keep_groups = true);

	void set_process_mode(ProcessMode p_mode);
	ProcessMode get_process_mode() const;
	bool can_process() const;
	bool can_process_notification(int p_what) const;

	void set_physics_interpolation_mode(PhysicsInterpolationMode p_mode);

	PhysicsInterpolationMode get_physics_interpolation_mode() const
	{
		return data.physics_interpolation_mode;
	}

	_FORCE_INLINE_ bool is_physics_interpolated() const { return data.physics_interpolated; }

	bool is_physics_interpolated_and_enabled() const;
	void reset_physics_interpolation();

	bool is_enabled() const;
	bool is_ready() const;

	void request_ready();

	void set_process_thread_group(ProcessThreadGroup p_mode);
	ProcessThreadGroup get_process_thread_group() const;

	static void print_orphan_nodes();

#ifdef TOOLS_ENABLED
	String validate_child_name(Node* p_child);
	String prevalidate_child_name(Node* p_child, String p_name);
	void get_argument_options(
		const String& p_function, int p_idx, List<String>* r_options) const;
#endif
	static String adjust_name_casing(const String& p_name);

	void queue_free();
	_FORCE_INLINE_ bool is_queued_for_deletion() const { return data.queued_for_deletion; }

	// hacks for speed
	static void init_node_hrcr();

	bool is_owned_by_parent() const;

	void clear_internal_tree_resource_paths();

	_FORCE_INLINE_ Viewport* get_viewport() const { return data.viewport; }

	virtual Vector<String> get_configuration_warnings() const;

	void update_configuration_warnings();

	void set_display_folded(bool p_folded);
	bool is_displayed_folded() const;

	/* NETWORK */

	virtual void set_multiplayer_authority(int p_peer_id, bool p_recursive = true);
	int get_multiplayer_authority() const;
	bool is_multiplayer_authority() const;

	template <typename... VarArgs> Error rpc(const String& p_method, VarArgs... p_args);

	template <typename... VarArgs>
	Error rpc_id(int p_peer_id, const String& p_method, VarArgs... p_args);

	Ref<MultiplayerAPI> get_multiplayer() const;

	/* INTERNATIONALIZATION */

	void set_auto_translate_mode(AutoTranslateMode p_mode);
	AutoTranslateMode get_auto_translate_mode() const;
	bool can_auto_translate() const;

	virtual String get_translation_domain() const;
	virtual void set_translation_domain(const String& p_domain);
	void set_translation_domain_inherited();

	/* THREADING */

	void notify_deferred_thread_group(int p_notification);

	void notify_thread_safe(int p_notification);

	/* HELPER */

	bool is_instance() const { return !data.scene_file_path.is_empty(); }

	// These inherited functions need proper multithread locking when overridden in Node.
#ifdef DEBUG_ENABLED

	virtual bool has_meta(const String& p_name) const;
	virtual void remove_meta(const String& p_name);
	virtual void get_meta_list(List<String>* p_list) const;

	virtual bool has_signal(const String& p_name) const;
	virtual int get_persistent_signal_connection_count() const;

	virtual bool has_connections(const String& p_signal) const;
#endif
	virtual void shortcut_input(const InputEvent& p_event);

	/* GAMEPLAY LIFECYCLE HOOKS & LIGHTWEIGHT SCRIPTING */
	virtual void _enter_tree() {}
	virtual void _ready() {}
	virtual void _process(double p_delta) { (void)p_delta; }
	virtual void _physics_process(double p_delta) { (void)p_delta; }
	virtual void _exit_tree() {}

	void set_user_data(void* p_user_data) { data.user_data = p_user_data; }
	void* get_user_data() const { return data.user_data; }

	void set_ready_callback(ReadyCallback p_cb, void* p_user_data = nullptr);
	void set_process_callback(ProcessCallback p_cb, void* p_user_data = nullptr);
	void set_physics_process_callback(ProcessCallback p_cb, void* p_user_data = nullptr);
	void set_input_callback(InputCallback p_cb, void* p_user_data = nullptr);

	Error set_script_path(const String& p_path);
	void set_script_source(const String& p_source);
	String get_script_path() const { return data.script_path; }
	String get_script_source() const { return data.script_source; }
	void set_custom_draw_size(const Size2& p_size);
	Size2 get_custom_draw_size() const;

	/* 2D / CANVAS ITEM API */
protected:
	virtual void _update_self_texture_repeat(RSE::CanvasItemTextureRepeat p_texture_repeat);
	virtual void _update_self_texture_filter(RSE::CanvasItemTextureFilter p_texture_filter);
	void item_rect_changed(bool p_size_changed = true);
	void set_canvas_item_use_identity_transform(bool p_enable);
	void set_hide_clip_children(bool p_value);


public:
#ifdef TOOLS_ENABLED
	virtual void _edit_set_position(const Point2& p_position);
	virtual Point2 _edit_get_position() const;
	virtual void _edit_set_scale(const Size2& p_scale);
	virtual Size2 _edit_get_scale() const;
	virtual bool _edit_use_rotation() const { return false; }
	virtual void _edit_set_rotation(real_t p_rotation) { (void)p_rotation; }
	virtual real_t _edit_get_rotation() const { return 0.0; }
	virtual void _edit_set_rect(const Rect2& p_rect) { (void)p_rect; }
	virtual Size2 _edit_get_minimum_size() const { return Size2(-1, -1); }
	virtual bool _edit_use_pivot() const { return false; }
	virtual void _edit_set_pivot(const Point2& p_pivot) { (void)p_pivot; }
	virtual Point2 _edit_get_pivot() const { return Point2(); }
	virtual Transform2D _edit_get_transform() const;
#endif // TOOLS_ENABLED

#ifdef DEBUG_ENABLED
	virtual bool _edit_is_selected_on_click(const Point2& p_point, double p_tolerance) const;
	virtual bool _edit_use_rect() const { return false; }
	virtual Rect2 _edit_get_rect() const { return Rect2(0, 0, 0, 0); }
#endif // DEBUG_ENABLED

	void update_draw_order();

	void set_visible(bool p_visible);
	bool is_visible() const;
	bool is_visible_in_tree() const;
	void show();
	void hide();

	void queue_redraw();
	void move_to_front();

	void set_clip_children_mode(ClipChildrenMode p_clip_mode);
	ClipChildrenMode get_clip_children_mode() const;

	virtual void set_light_mask(int p_light_mask);
	int get_light_mask() const;

	void set_modulate(const Color& p_modulate);
	Color get_modulate() const;
	Color get_modulate_in_tree() const;

	virtual void set_self_modulate(const Color& p_self_modulate);
	Color get_self_modulate() const;

	void set_visibility_layer(uint32_t p_visibility_layer);
	uint32_t get_visibility_layer() const;

	void set_visibility_layer_bit(uint32_t p_visibility_layer, bool p_enable);
	bool get_visibility_layer_bit(uint32_t p_visibility_layer) const;

	virtual void set_z_index(int p_z);
	int get_z_index() const;
	int get_effective_z_index() const;

	void set_z_as_relative(bool p_enabled);
	bool is_z_relative() const;

	virtual void set_y_sort_enabled(bool p_enabled);
	virtual bool is_y_sort_enabled() const;

	void draw_dashed_line(const Point2& p_from, const Point2& p_to, const Color& p_color,
		real_t p_width = -1.0, real_t p_dash = 2.0, bool p_aligned = true,
		bool p_antialiased = false);
	void draw_line(const Point2& p_from, const Point2& p_to, const Color& p_color,
		real_t p_width = -1.0, bool p_antialiased = false);
	void draw_polyline(const Vector<Point2>& p_points, const Color& p_color, real_t p_width = -1.0,
		bool p_antialiased = false);
	void draw_polyline_colors(const Vector<Point2>& p_points, const Vector<Color>& p_colors,
		real_t p_width = -1.0, bool p_antialiased = false);
	void draw_ellipse_arc(const Vector2& p_center, real_t p_major, real_t p_minor,
		real_t p_start_angle, real_t p_end_angle, int p_point_count, const Color& p_color,
		real_t p_width = -1.0, bool p_antialiased = false);
	void draw_arc(const Vector2& p_center, real_t p_radius, real_t p_start_angle,
		real_t p_end_angle, int p_point_count, const Color& p_color, real_t p_width = -1.0,
		bool p_antialiased = false);
	void draw_multiline(const Vector<Point2>& p_points, const Color& p_color, real_t p_width = -1.0,
		bool p_antialiased = false);
	void draw_multiline_colors(const Vector<Point2>& p_points, const Vector<Color>& p_colors,
		real_t p_width = -1.0, bool p_antialiased = false);
	void draw_rect(const Rect2& p_rect, const Color& p_color, bool p_filled = true,
		real_t p_width = -1.0, bool p_antialiased = false);
	void draw_ellipse(const Point2& p_pos, real_t p_major, real_t p_minor, const Color& p_color,
		bool p_filled = true, real_t p_width = -1.0, bool p_antialiased = false);
	void draw_circle(const Point2& p_pos, real_t p_radius, const Color& p_color,
		bool p_filled = true, real_t p_width = -1.0, bool p_antialiased = false);
	void draw_texture(
		Texture2D* rp_texture, const Point2& p_pos, const Color& p_modulate = Color(1, 1, 1, 1));
	void draw_texture_rect(Texture2D* rp_texture, const Rect2& p_rect, bool p_tile = false,
		const Color& p_modulate = Color(1, 1, 1), bool p_transpose = false);
	void draw_texture_rect_region(Texture2D* rp_texture, const Rect2& p_rect,
		const Rect2& p_src_rect, const Color& p_modulate = Color(1, 1, 1), bool p_transpose = false,
		bool p_clip_uv = false);
	void draw_msdf_texture_rect_region(Texture2D* rp_texture, const Rect2& p_rect,
		const Rect2& p_src_rect, const Color& p_modulate = Color(1, 1, 1), double p_outline = 0.0,
		double p_pixel_range = 4.0, double p_scale = 1.0);
	void draw_lcd_texture_rect_region(Texture2D* rp_texture, const Rect2& p_rect,
		const Rect2& p_src_rect, const Color& p_modulate = Color(1, 1, 1));
	void draw_style_box(StyleBox* rp_style_box, const Rect2& p_rect);
	void draw_primitive(const Vector<Point2>& p_points, const Vector<Color>& p_colors,
		const Vector<Point2>& p_uvs, Ref<Texture2D> p_texture = Ref<Texture2D>());
	void draw_polygon(const Vector<Point2>& p_points, const Vector<Color>& p_colors,
		const Vector<Point2>& p_uvs = Vector<Point2>(),
		Ref<Texture2D> p_texture = Ref<Texture2D>());
	void draw_colored_polygon(const Vector<Point2>& p_points, const Color& p_color,
		const Vector<Point2>& p_uvs = Vector<Point2>(),
		Ref<Texture2D> p_texture = Ref<Texture2D>());

	void draw_mesh(Mesh* rp_mesh, const Ref<Texture2D>& p_texture,
		const Transform2D& p_transform = Transform2D(), const Color& p_modulate = Color(1, 1, 1));
	void draw_multimesh(MultiMesh* rp_multimesh, const Ref<Texture2D>& p_texture);

	void draw_string(Font* rp_font, const Point2& p_pos, const String& p_text,
		HorizontalAlignment p_alignment = HORIZONTAL_ALIGNMENT_LEFT, float p_width = -1,
		int p_font_size = DEFAULT_FONT_SIZE, const Color& p_modulate = Color(1.0, 1.0, 1.0),
		uint32_t p_jst_flags = TextServer::JUSTIFICATION_KASHIDA |
							   TextServer::JUSTIFICATION_WORD_BOUND,
		TextServer::Direction p_direction = TextServer::DIRECTION_AUTO,
		TextServer::Orientation p_orientation = TextServer::ORIENTATION_HORIZONTAL,
		float p_oversampling = 0.0) const;
	void draw_multiline_string(Font* rp_font, const Point2& p_pos, const String& p_text,
		HorizontalAlignment p_alignment = HORIZONTAL_ALIGNMENT_LEFT, float p_width = -1,
		int p_font_size = DEFAULT_FONT_SIZE, int p_max_lines = -1,
		const Color& p_modulate = Color(1.0, 1.0, 1.0),
		uint32_t p_brk_flags = TextServer::BREAK_MANDATORY | TextServer::BREAK_WORD_BOUND,
		uint32_t p_jst_flags = TextServer::JUSTIFICATION_KASHIDA |
							   TextServer::JUSTIFICATION_WORD_BOUND,
		TextServer::Direction p_direction = TextServer::DIRECTION_AUTO,
		TextServer::Orientation p_orientation = TextServer::ORIENTATION_HORIZONTAL,
		float p_oversampling = 0.0) const;

	void draw_string_outline(Font* rp_font, const Point2& p_pos, const String& p_text,
		HorizontalAlignment p_alignment = HORIZONTAL_ALIGNMENT_LEFT, float p_width = -1,
		int p_font_size = DEFAULT_FONT_SIZE, int p_size = 1,
		const Color& p_modulate = Color(1.0, 1.0, 1.0),
		uint32_t p_jst_flags = TextServer::JUSTIFICATION_KASHIDA |
							   TextServer::JUSTIFICATION_WORD_BOUND,
		TextServer::Direction p_direction = TextServer::DIRECTION_AUTO,
		TextServer::Orientation p_orientation = TextServer::ORIENTATION_HORIZONTAL,
		float p_oversampling = 0.0) const;
	void draw_multiline_string_outline(Font* rp_font, const Point2& p_pos, const String& p_text,
		HorizontalAlignment p_alignment = HORIZONTAL_ALIGNMENT_LEFT, float p_width = -1,
		int p_font_size = DEFAULT_FONT_SIZE, int p_max_lines = -1, int p_size = 1,
		const Color& p_modulate = Color(1.0, 1.0, 1.0),
		uint32_t p_brk_flags = TextServer::BREAK_MANDATORY | TextServer::BREAK_WORD_BOUND,
		uint32_t p_jst_flags = TextServer::JUSTIFICATION_KASHIDA |
							   TextServer::JUSTIFICATION_WORD_BOUND,
		TextServer::Direction p_direction = TextServer::DIRECTION_AUTO,
		TextServer::Orientation p_orientation = TextServer::ORIENTATION_HORIZONTAL,
		float p_oversampling = 0.0) const;

	void draw_char(Font* rp_font, const Point2& p_pos, const String& p_char,
		int p_font_size = DEFAULT_FONT_SIZE, const Color& p_modulate = Color(1.0, 1.0, 1.0),
		float p_oversampling = 0.0) const;
	void draw_char_outline(Font* rp_font, const Point2& p_pos, const String& p_char,
		int p_font_size = DEFAULT_FONT_SIZE, int p_size = 1,
		const Color& p_modulate = Color(1.0, 1.0, 1.0), float p_oversampling = 0.0) const;

	void draw_set_transform(
		const Point2& p_offset, real_t p_rot = 0.0, const Size2& p_scale = Size2(1.0, 1.0));
	void draw_set_transform_matrix(const Transform2D& p_matrix);
	void draw_animation_slice(
		double p_animation_length, double p_slice_begin, double p_slice_end, double p_offset = 0);
	void draw_end_animation();

	static Node* get_current_item_drawn();

	void set_as_top_level(bool p_top_level);
	bool is_set_as_top_level() const;

	void set_draw_behind_parent(bool p_enable);
	bool is_draw_behind_parent_enabled() const;

	Node* get_parent_item() const;

	Transform2D get_transform() const;
	Transform2D get_global_transform() const;
	Transform2D get_global_transform_const() const;
	Transform2D get_global_transform_with_canvas() const;
	Transform2D get_screen_transform() const;

	Node* get_top_level() const;

	_FORCE_INLINE_ RID get_canvas_item() const { return canvas_item; }

	void set_block_transform_notify(bool p_enable);
	bool is_block_transform_notify_enabled() const;

	Transform2D get_canvas_transform() const;
	Transform2D get_viewport_transform() const;
	Rect2 get_viewport_rect() const;
	RID get_viewport_rid() const;
	RID get_canvas() const;
	Ref<World2D> get_world_2d() const;

	void set_material(const Ref<Material>& p_material);
	Ref<Material> get_material() const;

	void set_use_parent_material(bool p_use_parent_material);
	bool get_use_parent_material() const;

	InputEvent make_input_local(const InputEvent& p_event) const;
	Vector2 make_canvas_position_local(const Vector2& screen_point) const;

	Vector2 get_global_mouse_position() const;
	Vector2 get_local_mouse_position() const;

	void set_notify_local_transform(bool p_enable);
	bool is_local_transform_notification_enabled() const;

	void set_notify_transform(bool p_enable);
	bool is_transform_notification_enabled() const;

	void force_update_transform();

	virtual void set_texture_filter(TextureFilter p_texture_filter);
	TextureFilter get_texture_filter() const;

	virtual void set_texture_repeat(TextureRepeat p_texture_repeat);
	TextureRepeat get_texture_repeat() const;

	TextureFilter get_texture_filter_in_tree() const;
	TextureRepeat get_texture_repeat_in_tree() const;

	OversamplingWithScale get_oversampling_with_scale() const;
	void set_oversampling_with_scale(OversamplingWithScale p_mode);

	virtual Rect2 get_anchorable_rect() const { return Rect2(0, 0, 0, 0); }

	int get_canvas_layer() const;
	CanvasLayer* get_canvas_layer_node() const;

	Node();
	virtual ~Node();
};

struct CanvasItemState
{
	mutable SelfList<Node> xform_change;
	String canvas_group;
	CanvasLayer* canvas_layer = nullptr;
	Color modulate = Color(1, 1, 1, 1);
	Color self_modulate = Color(1, 1, 1, 1);
	int light_mask = 1;
	uint32_t visibility_layer = 1;
	int z_index = 0;
	bool z_relative = true;
	bool y_sort_enabled = false;
	Window* window = nullptr;
	bool visible = true;
	bool parent_visible_in_tree = false;
	bool pending_update = false;
	bool draw_commands_dirty = false;
	bool top_level = false;
	bool block_transform_notify = false;
	bool behind = false;
	bool use_parent_material = false;
	bool notify_local_transform = false;
	bool notify_transform = false;
	bool hide_clip_children = false;
#ifdef TOOLS_ENABLED
	mutable HashMap<String, String> instance_parameter_cache;
#endif
	Node::OversamplingWithScale oversampling_with_scale = Node::OVERSAMPLING_WITH_SCALE_PARENT_NODE;
	double oversampling_override = -1.0;
	bool is_oversampling_with_scale_cache = false;
	double oversampling_override_cache = -1.0;
	Node::ClipChildrenMode clip_children_mode = Node::CLIP_CHILDREN_DISABLED;
	mutable RSE::CanvasItemTextureFilter texture_filter_cache =
		RSE::CANVAS_ITEM_TEXTURE_FILTER_LINEAR;
	mutable RSE::CanvasItemTextureRepeat texture_repeat_cache =
		RSE::CANVAS_ITEM_TEXTURE_REPEAT_DISABLED;
	Node::TextureFilter texture_filter = Node::TEXTURE_FILTER_PARENT_NODE;
	Node::TextureRepeat texture_repeat = Node::TEXTURE_REPEAT_PARENT_NODE;
	Ref<Material> material;
	mutable Transform2D global_transform;
	mutable NodeMTFlag global_invalid;

	explicit CanvasItemState(Node* p_owner) : xform_change(p_owner) {}
};

inline void Node::set_hide_clip_children(bool p_value)
{
	_ensure_ci()->hide_clip_children = p_value;
}

inline bool Node::_is_global_invalid() const
{
	const CanvasItemState* cs = _ensure_ci();
	return is_group_processing() ? cs->global_invalid.mt.is_set() : cs->global_invalid.st;
}

#define VOLTAIRE_NOTIFICATION(m_class, m_inherits)                                                 \
	virtual void _notificationv(int p_what, bool p_reversed) override                              \
	{                                                                                              \
		if (!p_reversed) {                                                                         \
			m_inherits::_notificationv(p_what, false);                                             \
		}                                                                                          \
		_notification(p_what);                                                                     \
		if (p_reversed) {                                                                          \
			m_inherits::_notificationv(p_what, true);                                              \
		}                                                                                          \
	}

// Template definitions must be in the header so they are always fully initialized before their
// usage. See this StackOverflow question for more information:
// https://stackoverflow.com/questions/495021/why-can-templates-only-be-implemented-in-the-header-file

template <typename... VarArgs> Error Node::rpc(const String& p_method, VarArgs... p_args)
{
	return rpc_id(0, p_method, p_args...);
}

#ifdef DEBUG_ENABLED
#define ERR_THREAD_GUARD                                                                           \
	ERR_FAIL_COND_MSG(!is_accessible_from_caller_thread(),                                         \
		vformat("%s: The caller thread can't call the function `%s()` on this node. Use "          \
				"`call_deferred()` or `call_deferred_thread_group()` instead.",                    \
			get_description(), FUNCTION_STR));
#define ERR_THREAD_GUARD_V(m_ret)                                                                  \
	ERR_FAIL_COND_V_MSG(!is_accessible_from_caller_thread(), (m_ret),                              \
		vformat("%s: The caller thread can't call the function `%s()` on this node. Use "          \
				"`call_deferred()` or `call_deferred_thread_group()` instead.",                    \
			get_description(), FUNCTION_STR));
#define ERR_MAIN_THREAD_GUARD                                                                      \
	ERR_FAIL_COND_MSG(is_inside_tree() && !is_current_thread_safe_for_nodes(),                     \
		vformat("%s: The function `%s()` on this node can only be accessed from the main thread. " \
				"Use `call_deferred()` instead.",                                                  \
			get_description(), FUNCTION_STR));
#define ERR_MAIN_THREAD_GUARD_V(m_ret)                                                             \
	ERR_FAIL_COND_V_MSG(is_inside_tree() && !is_current_thread_safe_for_nodes(), (m_ret),          \
		vformat("%s: The function `%s()` on this node can only be accessed from the main thread. " \
				"Use `call_deferred()` instead.",                                                  \
			get_description(), FUNCTION_STR));
#define ERR_READ_THREAD_GUARD                                                                      \
	ERR_FAIL_COND_MSG(!is_readable_from_caller_thread(),                                           \
		vformat("%s: The function `%s()` on this node can only be accessed from either the main "  \
				"thread or a thread group. Use `call_deferred()` instead.",                        \
			get_description(), FUNCTION_STR));
#define ERR_READ_THREAD_GUARD_V(m_ret)                                                             \
	ERR_FAIL_COND_V_MSG(!is_readable_from_caller_thread(), (m_ret),                                \
		vformat("%s: The function `%s()` on this node can only be accessed from either the main "  \
				"thread or a thread group. Use `call_deferred()` instead.",                        \
			get_description(), FUNCTION_STR));
#else
#define ERR_THREAD_GUARD
#define ERR_THREAD_GUARD_V(m_ret)
#define ERR_MAIN_THREAD_GUARD
#define ERR_MAIN_THREAD_GUARD_V(m_ret)
#define ERR_READ_THREAD_GUARD
#define ERR_READ_THREAD_GUARD_V(m_ret)
#endif

// Add these macro to your class's 'get_configuration_warnings' function to have warnings show up in
// the scene tree inspector.
#define DEPRECATED_NODE_WARNING                                                                    \
	warnings.push_back(                                                                            \
		RTR("This node is marked as deprecated and will be removed in future versions.\nPlease "   \
			"check the Godot documentation for information about migration."));
#define EXPERIMENTAL_NODE_WARNING                                                                  \
	warnings.push_back(RTR("This node is marked as experimental and may be subject to removal or " \
						   "major changes in future versions."));


class PackedScene;

class SceneState
{
	VOLTAIRE_REFCOUNT_BODY(SceneState)
private:
	Vector<String> names;
	Vector<NodePath> node_paths;
	Vector<PackedInt32Array> id_paths;
	mutable PackedInt32Array ids;
	Vector<NodePath> editable_instances;
	mutable HashMap<NodePath, int> node_path_cache;
	mutable HashMap<int, int> base_scene_node_remap;

	int base_scene_idx = -1;

	enum
	{
		NO_PARENT_SAVED = 0x7FFFFFFF,
		NAME_INDEX_BITS = 18,
		NAME_MASK = (1 << NAME_INDEX_BITS) - 1,
	};

	using NodeData = Pair<FixedArray<int, 6>, Pair<Vector<int>, Vector<int>>>;


	Vector<NodeData> nodes;

	String path;

	uint64_t last_modified_time = 0;

	static bool disable_placeholders;

	Vector<String> _get_node_groups(int p_idx) const;

	int _find_base_scene_node_remap_key(int p_idx) const;

	Node* _recover_node_path_index(Node* p_base, int p_idx) const;

#ifdef TOOLS_ENABLED
public:
	typedef void (*InstantiationWarningNotify)(const String& p_warning);

private:
	static InstantiationWarningNotify instantiation_warn_notify;
#endif

protected:

public:
	enum
	{
		FLAG_ID_IS_PATH = (1 << 30),
		TYPE_INSTANTIATED = 0x7FFFFFFF,
		FLAG_INSTANCE_IS_PLACEHOLDER = (1 << 30),
		FLAG_PATH_PROPERTY_IS_NODE = (1 << 30),
		FLAG_PROP_NAME_MASK = FLAG_PATH_PROPERTY_IS_NODE - 1,
		FLAG_MASK = (1 << 24) - 1,
	};

	enum GenEditState
	{
		GEN_EDIT_STATE_DISABLED,
		GEN_EDIT_STATE_INSTANCE,
		GEN_EDIT_STATE_MAIN,
		GEN_EDIT_STATE_MAIN_INHERITED,
	};


	static void set_disable_placeholders(bool p_disable);
	static Ref<Resource> get_remap_resource(const Ref<Resource>& p_resource,
		HashMap<Node*, HashMap<Ref<Resource>, Ref<Resource>>>& remap_cache,
		const Ref<Resource>& p_fallback, Node* p_for_scene);

	int find_node_by_path(const NodePath& p_node) const;
	bool is_node_in_group(int p_node, const String& p_group) const;
	bool is_connection(
		int p_node, const String& p_signal, int p_to_node, const String& p_to_method) const;

	Error pack(Node* p_scene);

	void set_path(const String& p_path);
	String get_path() const;

	void clear();
	Error copy_from(const Ref<SceneState>& p_scene_state);

	bool can_instantiate() const;
	Node* instantiate(GenEditState p_edit_state) const;

	Ref<SceneState> get_base_scene_state() const;

	void update_instance_resource(String p_path, Ref<PackedScene> p_packed_scene);

	// unbuild API

	int get_node_count() const;
	String get_node_type(int p_idx) const;
	String get_node_name(int p_idx) const;
	NodePath get_node_path(int p_idx, bool p_for_parent = false) const;
	int32_t get_node_unique_id(int p_idx) const;
	PackedInt32Array get_node_id_path(int p_idx) const;
	PackedInt32Array get_node_parent_id_path(int p_idx) const;
	NodePath get_node_owner_path(int p_idx) const;
	PackedInt32Array get_node_owner_id_path(int p_idx) const;
	Ref<PackedScene> get_node_instance(int p_idx) const;
	String get_node_instance_placeholder(int p_idx) const;
	bool is_node_instance_placeholder(int p_idx) const;
	Vector<String> get_node_groups(int p_idx) const;
	int get_node_index(int p_idx) const;

	int get_node_property_count(int p_idx) const;
	String get_node_property_name(int p_idx, int p_prop) const;
	Vector<String> get_node_deferred_nodepath_properties(int p_idx) const;

	int get_connection_count() const;
	NodePath get_connection_source(int p_idx) const;
	String get_connection_signal(int p_idx) const;
	NodePath get_connection_target(int p_idx) const;
	String get_connection_method(int p_idx) const;

	PackedInt32Array get_connection_source_id_path(int p_idx) const;
	PackedInt32Array get_connection_target_id_path(int p_idx) const;

	int get_connection_flags(int p_idx) const;
	int get_connection_unbinds(int p_idx) const;

	bool has_connection(const NodePath& p_node_from, const String& p_signal,
		const NodePath& p_node_to, const String& p_method, bool p_no_inheritance = false);

	Vector<NodePath> get_editable_instances() const;
	Ref<Resource> get_sub_resource(const String& p_path);
	Vector<Ref<Resource>> get_sub_resources();

	// build API

	int add_name(const String& p_name);
	int add_node_path(const NodePath& p_path, const PackedInt32Array& p_uid_path);
	int add_node(int p_parent, int p_owner, int p_type, int p_name, int p_instance, int p_index,
		int32_t p_unique_id);
	void add_node_property(int p_node, int p_name, int p_value, bool p_deferred_node_path = false);
	void add_node_group(int p_node, int p_group);
	void set_base_scene(int p_idx);
	void add_connection(int p_from, int p_to, int p_signal, int p_method, int p_flags,
		int p_unbinds, const Vector<int>& p_binds);
	void add_editable_instance(const NodePath& p_path);

	bool remove_group_references(const String& p_name);
	bool rename_group_references(const String& p_old_name, const String& p_new_name);
	HashSet<String> get_all_groups();

	virtual void set_last_modified_time(uint64_t p_time) { last_modified_time = p_time; }

	uint64_t get_last_modified_time() const { return last_modified_time; }

	// Used when saving pointers (saves a path property instead).
	static String get_meta_pointer_property(const String& p_property);

#ifdef TOOLS_ENABLED
	static void set_instantiation_warning_notify_func(InstantiationWarningNotify p_warn_notify)
	{
		instantiation_warn_notify = p_warn_notify;
	}
#endif

	SceneState() = default;
};

class PackedScene : public Resource
{
	Ref<SceneState> state;

protected:
	virtual bool editor_can_reload_from_file() override
	{
		return false;
	} // this is handled by editor better

	virtual void reset_state() override;

public:
	enum GenEditState
	{
		GEN_EDIT_STATE_DISABLED,
		GEN_EDIT_STATE_INSTANCE,
		GEN_EDIT_STATE_MAIN,
		GEN_EDIT_STATE_MAIN_INHERITED,
	};

	Error pack(Node* p_scene);

	void clear();

	bool can_instantiate() const;
	Node* instantiate(GenEditState p_edit_state = GEN_EDIT_STATE_DISABLED) const;

	void recreate_state();
	void replace_state(Ref<SceneState> p_by);

	virtual void reload_from_file() override;

	virtual void set_path(const String& p_path, bool p_take_over = false) override;
	virtual void set_path_cache(const String& p_path) override;

	Ref<SceneState> get_state() const;

	PackedScene();
};


// Text resource parser and loader state.
struct ResourceLoaderText
{
	enum
	{
		FORMAT_VERSION = 4,
		FORMAT_VERSION_COMPAT = 3,
	};

	bool translation_remapped = false;
	String local_path;
	String res_path;
	String error_text;

	Ref<FileAccess> f;

	bool is_scene = false;
	int format_version;
	String res_type;

	bool ignore_resource_parsing = false;

	HashMap<String, Ref<Resource>> int_resources;

	int resources_total = 0;
	int resource_current = 0;

	String resource_type;
	String script_class;

	ResourceFormatLoader::CacheMode cache_mode = ResourceFormatLoader::CACHE_MODE_REUSE;
	ResourceFormatLoader::CacheMode cache_mode_for_external =
		ResourceFormatLoader::CACHE_MODE_REUSE;

	bool use_sub_threads = false;
	float* progress = nullptr;

	mutable int lines = 0;

	ResourceUID::ID res_uid = ResourceUID::INVALID_ID;

	HashMap<String, String> remaps;

	void _count_resources();


	void _printerr();

	Error error = OK;

	Ref<Resource> resource;

	Ref<Resource> get_resource();
	Error load();
	Error set_uid(Ref<FileAccess> p_f, ResourceUID::ID p_uid);
	int get_stage() const;
	int get_stage_count() const;
	void set_translation_remapped(bool p_remapped);

	void open(Ref<FileAccess> p_f, bool p_skip_first_tag = false);
	String recognize(Ref<FileAccess> p_f);
	String recognize_script_class(Ref<FileAccess> p_f);
	ResourceUID::ID get_uid(Ref<FileAccess> p_f);
	void get_dependencies(Ref<FileAccess> p_f, List<String>* p_dependencies, bool p_add_types);
	Error rename_dependencies(
		Ref<FileAccess> p_f, const String& p_path, const HashMap<String, String>& p_map);
	Error get_classes_used(HashSet<String>* r_classes);

	ResourceLoaderText() = default;
};
class AudioStreamPlayerInternal
{
private:
	static inline const String PARAM_PREFIX = "parameters/";

	Node* node = nullptr;
	bool physical = false;
	AudioServer::PlaybackType playback_type = AudioServer::PlaybackType::PLAYBACK_TYPE_DEFAULT;

	void _set_process(bool p_enabled);

	_FORCE_INLINE_ bool _is_sample()
	{
		return (AudioServer::get_default_playback_type() ==
					   AudioServer::PlaybackType::PLAYBACK_TYPE_SAMPLE &&
				   get_playback_type() == AudioServer::PlaybackType::PLAYBACK_TYPE_DEFAULT) ||
			   get_playback_type() == AudioServer::PlaybackType::PLAYBACK_TYPE_SAMPLE;
	}

public:
	Vector<Ref<AudioStreamPlayback>> stream_playbacks;
	Ref<AudioStream> stream;

	SafeFlag active;

	float pitch_scale = 1.0;
	float volume_db = 0.0;
	bool autoplay = false;
	String bus;
	int max_polyphony = 1;

	void process();
	void ensure_playback_limit();

	void notification(int p_what);

	void set_stream(Ref<AudioStream> p_stream);
	void set_pitch_scale(float p_pitch_scale);
	void set_max_polyphony(int p_max_polyphony);

	String get_bus() const;

	Ref<AudioStreamPlayback> play_basic();
	void seek(float p_seconds);
	void stop_basic();
	bool is_playing() const;

	float get_playback_position();

	void set_playing(bool p_enable);
	bool is_active() const;

	void set_stream_paused(bool p_pause);
	bool get_stream_paused() const;

	bool has_stream_playback();
	Ref<AudioStreamPlayback> get_stream_playback();

	void set_playback_type(AudioServer::PlaybackType p_playback_type);
	AudioServer::PlaybackType get_playback_type() const;
};

class AudioStreamPlayer : public Node
{
public:
	enum MixTarget
	{
		MIX_TARGET_STEREO,
		MIX_TARGET_SURROUND,
		MIX_TARGET_CENTER
	};

private:
	AudioStreamPlayerInternal* internal = nullptr;

	MixTarget mix_target = MIX_TARGET_STEREO;

	void _set_playing(bool p_enable);
	bool _is_active() const;

	Vector<AudioFrame> _get_volume_vector();

protected:

public:
	void set_stream(Ref<AudioStream> p_stream);
	Ref<AudioStream> get_stream() const;

	void set_volume_db(float p_volume);
	float get_volume_db() const;

	void set_volume_linear(float p_volume);
	float get_volume_linear() const;

	void set_pitch_scale(float p_pitch_scale);
	float get_pitch_scale() const;

	void set_max_polyphony(int p_max_polyphony);
	int get_max_polyphony() const;

	void play(float p_from_pos = 0.0);
	void seek(float p_seconds);
	void stop();
	bool is_playing() const;
	float get_playback_position();

	void set_bus(const String& p_bus);
	String get_bus() const;

	void set_autoplay(bool p_enable);
	bool is_autoplay_enabled() const;

	void set_mix_target(MixTarget p_target);
	MixTarget get_mix_target() const;

	void set_stream_paused(bool p_pause);
	bool get_stream_paused() const;

	bool has_stream_playback();
	Ref<AudioStreamPlayback> get_stream_playback();

	AudioServer::PlaybackType get_playback_type() const;
	void set_playback_type(AudioServer::PlaybackType p_playback_type);

	AudioStreamPlayer();
	~AudioStreamPlayer();
};


class MultiplayerAPI
{
	VOLTAIRE_REFCOUNT_BODY(MultiplayerAPI)
private:
	static String default_interface;
	Ref<PacketPeer> multiplayer_peer;
	PacketPeer::ConnectionStatus last_connection_status =
		PacketPeer::CONNECTION_DISCONNECTED;
	uint64_t auth_timeout = 3000;
	HashSet<int> connected_peers;
	int remote_sender_id = 0;
	int remote_sender_override = 0;
	Vector<uint8_t> packet_cache;
	NodePath root_path;
	bool allow_object_decoding = false;
	bool server_relay = true;
	Ref<StreamPeer> relay_buffer;
	int sync_mtu = 1350;
	int delta_mtu = 65535;

	Error _send(const uint8_t* p_packet, int p_packet_len);
	void _process_packet(int p_from, const uint8_t* p_packet, int p_packet_len);
	void _process_raw(int p_from, const uint8_t* p_packet, int p_packet_len);
	void _process_sys(int p_from, const uint8_t* p_packet, int p_packet_len,
		PacketPeer::TransferMode p_mode, int p_channel);
	void _add_peer(int p_id);
	void _admit_peer(int p_id);
	void _del_peer(int p_id);
	void _update_status();

public:
	enum RPCMode
	{
		RPC_MODE_DISABLED,	// No rpc for this method, calls to this will be blocked (default)
		RPC_MODE_ANY_PEER,	// Any peer can call this RPC
		RPC_MODE_AUTHORITY, // Only the node's multiplayer authority (server by default) can call
							// this RPC
	};

	enum NetworkCommands
	{
		NETWORK_COMMAND_REMOTE_CALL = 0,
		NETWORK_COMMAND_SIMPLIFY_PATH,
		NETWORK_COMMAND_CONFIRM_PATH,
		NETWORK_COMMAND_RAW,
		NETWORK_COMMAND_SPAWN,
		NETWORK_COMMAND_DESPAWN,
		NETWORK_COMMAND_SYNC,
		NETWORK_COMMAND_SYS,
	};

	enum SysCommands
	{
		SYS_COMMAND_AUTH,
		SYS_COMMAND_ADD_PEER,
		SYS_COMMAND_DEL_PEER,
		SYS_COMMAND_RELAY,
	};

	enum
	{
		SYS_CMD_SIZE = 6, // Command + sys command + peer_id (+ optional payload).
	};

	// For each command, the 4 MSB can contain custom flags, as defined by subsystems.
	enum
	{
		CMD_FLAG_0_SHIFT = 4,
		CMD_FLAG_1_SHIFT = 5,
		CMD_FLAG_2_SHIFT = 6,
		CMD_FLAG_3_SHIFT = 7,
	};

	// This is the mask that will be used to extract the command.
	enum
	{
		CMD_MASK = 7, // 0x7 -> 0b00000111
	};

	static Ref<MultiplayerAPI> create_default_interface();
	static void set_default_interface(const String& p_interface);
	static String get_default_interface();

	Error poll();
	void set_multiplayer_peer(const Ref<PacketPeer>& p_peer);
	Ref<PacketPeer> get_multiplayer_peer();
	int get_unique_id();
	Vector<int> get_peer_ids();
	int get_remote_sender_id() const;

	bool has_multiplayer_peer() { return get_multiplayer_peer().is_valid(); }
	bool is_server() { return get_unique_id() == PacketPeer::TARGET_PEER_SERVER; }

	void clear();

	void set_root_path(const NodePath& p_path);
	NodePath get_root_path() const;

	void disconnect_peer(int p_id);

	Error send_auth(int p_to, Vector<uint8_t> p_bytes);
	Error complete_auth(int p_peer);
	void set_auth_timeout(double p_timeout);
	double get_auth_timeout() const;
	Vector<int> get_authenticating_peer_ids();

	Error send_command(int p_to, const uint8_t* p_packet, int p_packet_len);
	Error send_bytes(Vector<uint8_t> p_data, int p_to = PacketPeer::TARGET_PEER_BROADCAST,
		PacketPeer::TransferMode p_mode = PacketPeer::TRANSFER_MODE_RELIABLE,
		int p_channel = 0);

	HashSet<int> get_connected_peers() const;
	void set_remote_sender_override(int p_id);

	void set_refuse_new_connections(bool p_refuse);
	bool is_refusing_new_connections() const;

	void set_allow_object_decoding(bool p_enable);
	bool is_object_decoding_allowed() const;

	void set_server_relay_enabled(bool p_enabled);
	bool is_server_relay_enabled() const;

	void set_max_sync_packet_size(int p_size);
	int get_max_sync_packet_size() const;

	void set_max_delta_packet_size(int p_size);
	int get_max_delta_packet_size() const;

	MultiplayerAPI();
	~MultiplayerAPI();
};
class Node;
class SceneTreeTimer
{
	VOLTAIRE_REFCOUNT_BODY(SceneTreeTimer)
private:
	double time_left = 0.0;
	bool process_always = true;
	bool process_in_physics = false;
	bool ignore_time_scale = false;

public:
	void set_time_left(double p_time);
	double get_time_left() const;

	void set_process_always(bool p_process_always);
	bool is_process_always();

	void set_process_in_physics(bool p_process_in_physics);
	bool is_process_in_physics();

	void set_ignore_time_scale(bool p_ignore);
	bool is_ignoring_time_scale();

	void release_connections();
};

class PackedScene;

class InstancePlaceholder : public Node
{
	String path;

private:
	Node* try_get_node(
		InstancePlaceholder* p_placeholder, Node* p_instance, const NodePath& p_path);

public:
	void set_instance_path(const String& p_name);
	String get_instance_path() const;

	Node* create_instance(
		bool p_replace = false, const Ref<PackedScene>& p_custom_scene = Ref<PackedScene>());

	InstancePlaceholder();
};

class Timer : public Node
{
	double wait_time = 1.0;
	bool one_shot = false;
	bool autostart = false;
	bool processing = false;
	bool paused = false;
	bool ignore_time_scale = false;

	double time_left = -1.0;

public:
	enum TimerProcessCallback
	{
		TIMER_PROCESS_PHYSICS,
		TIMER_PROCESS_IDLE,
	};

	void set_wait_time(double p_time);
	double get_wait_time() const;

	void set_one_shot(bool p_one_shot);
	bool is_one_shot() const;

	void set_autostart(bool p_start);
	bool has_autostart() const;

	using TimeoutCallback = void (*)(Timer* p_timer, void* p_user_data);

	void start(double p_time_sec = -1.0);
	void stop();
	void set_timeout_callback(TimeoutCallback p_cb, void* p_user_data = nullptr)
	{
		timeout_callback = p_cb;
		timeout_user_data = p_user_data;
	}

	void set_paused(bool p_paused);
	bool is_paused() const;

	void set_ignore_time_scale(bool p_ignore);
	bool is_ignoring_time_scale();

	bool is_stopped() const;

	double get_time_left() const;

	PackedStringArray get_configuration_warnings() const override;

	void set_timer_process_callback(TimerProcessCallback p_callback);
	TimerProcessCallback get_timer_process_callback() const;

	Timer() { node_type_flags |= NODE_FLAG_TIMER; }

protected:
	void _notification(int p_what);
	VOLTAIRE_NOTIFICATION(Timer, Node)

private:
	TimeoutCallback timeout_callback = nullptr;
	void* timeout_user_data = nullptr;
	TimerProcessCallback timer_process_callback = TIMER_PROCESS_IDLE;
	void _set_process(bool p_process, bool p_force = false);
};

inline Timer* node_as_timer(Node* p_node) { return (p_node && (p_node->node_type_flags & Node::NODE_FLAG_TIMER)) ? static_cast<Timer*>(p_node) : nullptr; }
inline const Timer* node_as_timer(const Node* p_node) { return (p_node && (p_node->node_type_flags & Node::NODE_FLAG_TIMER)) ? static_cast<const Timer*>(p_node) : nullptr; }

namespace DisplayScale
{
	enum Layer
	{
		LAYER_UI_GLOBAL = 0,
		LAYER_BUTTONS = 1,
		LAYER_DOCKS = 2,
		LAYER_SCRIPT = 3,
		LAYER_GAME_2D = 4,
		LAYER_GAME_3D = 5,
		LAYER_COUNT = 6,
	};

	inline constexpr const char* k_layer_keys[LAYER_COUNT] = {
		"ui_global", "buttons", "docks", "script", "game_2d", "game_3d"
	};

	void set_config_dir_override(const String& p_dir);
	void ensure_loaded();
	void save_config();
	void fit_main_window_to_scale(bool p_force);
	float get_scale(int p_layer);
	void set_scale(int p_layer, float p_value, bool p_persist = true);
	void step_scale(int p_layer, float p_delta, bool p_persist = true);
	void reset_all(bool p_persist = true);

	inline float get_ui_scale() { return get_scale(LAYER_UI_GLOBAL); }
	inline float get_button_scale() { return get_scale(LAYER_BUTTONS); }
	inline float get_dock_scale() { return get_scale(LAYER_DOCKS); }
	inline float get_script_scale() { return get_scale(LAYER_SCRIPT); }
	inline float get_game_2d_scale() { return get_scale(LAYER_GAME_2D); }
	inline float get_game_3d_scale() { return get_scale(LAYER_GAME_3D); }

	int script_font_size();
	int script_line_num_font_size();
	float script_line_height();
	float script_gutter_width();

	void apply_font_oversampling(const Ref<Font>& p_font);
	void apply_to_game_window(Window* p_window, bool p_is_preview = false);
	String format_toolbar_label();
} // namespace DisplayScale

class MultiplayerSynchronizer final : public Node
{
public:
	enum Mode
	{
		MODE_SYNCHRONIZER,
		MODE_SPAWNER,
	};

	enum VisibilityUpdateMode
	{
		VISIBILITY_PROCESS_IDLE,
		VISIBILITY_PROCESS_PHYSICS,
		VISIBILITY_PROCESS_NONE,
	};

	enum
	{
		INVALID_ID = 0xFF,
	};

private:
	Mode mode = MODE_SYNCHRONIZER;

	// Synchronizer state.
	Ref<SceneReplicationConfig> replication_config;
	NodePath root_path = NodePath(".."); // Start with parent, like with AnimationPlayer.
	uint64_t sync_interval_usec = 0;
	uint64_t delta_interval_usec = 0;
	VisibilityUpdateMode visibility_update_mode = VISIBILITY_PROCESS_IDLE;
	HashSet<int> peer_visibility;
	uint64_t last_watch_usec = 0;

	uint64_t last_sync_usec = 0;
	uint16_t last_inbound_sync = 0;
	uint32_t net_id = 0;
	bool sync_started = false;

	// Spawner state.
	LocalVector<String> spawnable_scenes;
	HashSet<ResourceUID::ID> spawnable_ids;
	NodePath spawn_path;
	uint32_t spawn_limit = 0;

	void _start();
	void _stop();
	void _update_process();
	Error _watch_changes(uint64_t p_usec);

	void _update_spawn_node();
	void _node_added(Node* p_node);

	Vector<String> _get_spawnable_scenes() const;
	void _set_spawnable_scenes(const Vector<String>& p_scenes);

protected:
	void _notification(int p_what);
	VOLTAIRE_NOTIFICATION(MultiplayerSynchronizer, Node)

public:
	void set_mode(Mode p_mode) { mode = p_mode; }
	Mode get_mode() const { return mode; }

	void reset();
	Node* get_root_node();

	uint32_t get_net_id() const;
	void set_net_id(uint32_t p_net_id);

	bool update_outbound_sync_time(uint64_t p_usec);
	bool update_inbound_sync_time(uint16_t p_network_time);

	PackedStringArray get_configuration_warnings() const override;

	void set_replication_interval(double p_interval);
	double get_replication_interval() const;

	void set_delta_interval(double p_interval);
	double get_delta_interval() const;

	void set_replication_config(Ref<SceneReplicationConfig> p_config);
	Ref<SceneReplicationConfig> get_replication_config();

	NodePath get_root_path() const;
	virtual void set_multiplayer_authority(int p_peer_id, bool p_recursive = true) override;

	bool is_visibility_public() const;
	void set_visibility_public(bool p_public);
	bool is_visible_to(int p_peer);
	void set_visibility_for(int p_peer, bool p_visible);
	bool get_visibility_for(int p_peer) const;
	void update_visibility(int p_for_peer);
	void set_visibility_update_mode(VisibilityUpdateMode p_mode);
	VisibilityUpdateMode get_visibility_update_mode() const;

	List<NodePath> get_delta_properties(uint64_t p_indexes);
	SceneReplicationConfig* get_replication_config_ptr() const;

	// Spawner API.
	void add_spawnable_scene(const String& p_path);
	int get_spawnable_scene_count() const;
	String get_spawnable_scene(int p_idx) const;
	void clear_spawnable_scenes();

	NodePath get_spawn_path() const;

	uint32_t get_spawn_limit() const { return spawn_limit; }
	void set_spawn_limit(uint32_t p_limit) { spawn_limit = p_limit; }

	int find_spawnable_scene_index_from_path(const String& p_path) const;
	Node* instantiate_scene(int p_idx);

	MultiplayerSynchronizer();
};

class CanvasLayer;
class StyleBox;
class World2D;


inline CanvasItem* node_as_canvas_item(Node* p_node) { return (p_node && (p_node->node_type_flags & Node::NODE_FLAG_CANVAS_ITEM)) ? p_node : nullptr; }
inline const CanvasItem* node_as_canvas_item(const Node* p_node) { return (p_node && (p_node->node_type_flags & Node::NODE_FLAG_CANVAS_ITEM)) ? p_node : nullptr; }

class Tweener;
class Viewport;

class CanvasLayer : public Node
{
	mutable bool locrotscale_dirty = false;
	mutable Vector2 ofs;
	mutable Size2 scale = Vector2(1, 1);
	mutable real_t rot = 0.0;
	int layer = 1;
	Transform2D transform;
	RID canvas;

	Viewport* custom_viewport = nullptr;

	RID viewport;
	Viewport* vp = nullptr;

	int sort_index = 0;
	bool visible = true;

	bool follow_viewport = false;
	float follow_viewport_scale = 1.0;

	bool parallax_enabled = false;
	Point2 parallax_offset;
	real_t parallax_scale = 1.0;
	Point2 parallax_base_offset;
	Point2 parallax_base_scale = Vector2(1, 1);
	Point2 parallax_screen_offset;
	String parallax_group_name;
	Point2 parallax_limit_begin;
	Point2 parallax_limit_end;
	Point2 parallax_final_offset;
	bool parallax_ignore_camera_zoom = false;

	void _update_xform();
	void _update_locrotscale() const;
	void _update_follow_viewport(bool p_force_exit = false);
	void _update_scroll();

protected:
	void _notification(int p_what);
	VOLTAIRE_NOTIFICATION(CanvasLayer, Node)

public:
	void update_draw_order();

	void set_layer(int p_xform);
	int get_layer() const;

	void set_visible(bool p_visible);
	bool is_visible() const;
	void show();
	void hide();

	void set_transform(const Transform2D& p_xform);
	Transform2D get_transform() const;
	Transform2D get_final_transform() const;

	void set_offset(const Vector2& p_offset);
	Vector2 get_offset() const;

	void set_rotation(real_t p_radians);
	real_t get_rotation() const;

	void set_scale(const Size2& p_scale);
	Size2 get_scale() const;

	Size2 get_viewport_size() const;

	RID get_viewport() const;

	void set_custom_viewport(Node* p_viewport);
	Node* get_custom_viewport() const;

	void reset_sort_index();
	int get_sort_index();

	void set_follow_viewport(bool p_enable);
	bool is_following_viewport() const;

	void set_follow_viewport_scale(float p_ratio);
	float get_follow_viewport_scale() const;

	RID get_canvas() const;

	// Parallax background support.
	void set_parallax_enabled(bool p_enabled);
	bool is_parallax_enabled() const { return parallax_enabled; }

	void _camera_moved(const Transform2D& p_transform, const Point2& p_screen_offset,
		const Point2& p_adj_screen_offset);

	void set_scroll_offset(const Point2& p_ofs);
	Point2 get_scroll_offset() const;

	void set_scroll_scale(real_t p_scale);
	real_t get_scroll_scale() const;

	void set_scroll_base_offset(const Point2& p_ofs);
	Point2 get_scroll_base_offset() const;

	void set_scroll_base_scale(const Point2& p_ofs);
	Point2 get_scroll_base_scale() const;

	void set_limit_begin(const Point2& p_ofs);
	Point2 get_limit_begin() const;

	void set_limit_end(const Point2& p_ofs);
	Point2 get_limit_end() const;

	void set_ignore_camera_zoom(bool p_ignore);
	bool is_ignore_camera_zoom() const;

	Vector2 get_final_offset() const;

	CanvasLayer(bool p_parallax = false);
	~CanvasLayer();
};

inline CanvasLayer* node_as_canvas_layer(Node* p_node) { return (p_node && (p_node->node_type_flags & Node::NODE_FLAG_CANVAS_LAYER)) ? static_cast<CanvasLayer*>(p_node) : nullptr; }
inline const CanvasLayer* node_as_canvas_layer(const Node* p_node) { return (p_node && (p_node->node_type_flags & Node::NODE_FLAG_CANVAS_LAYER)) ? static_cast<const CanvasLayer*>(p_node) : nullptr; }

class Label;
class Panel;
class ThemeContext;
class ThemeOwner;
class Tweener;
class Viewport;
namespace ControlEnums
{
enum Anchor
{
	ANCHOR_BEGIN = 0,
	ANCHOR_END = 1
};

enum GrowDirection
{
	GROW_DIRECTION_BEGIN,
	GROW_DIRECTION_END,
	GROW_DIRECTION_BOTH
};

enum FocusMode
{
	FOCUS_NONE,
	FOCUS_CLICK,
	FOCUS_ALL,
	FOCUS_ACCESSIBILITY,
};

enum FocusBehaviorRecursive
{
	FOCUS_BEHAVIOR_INHERITED,
	FOCUS_BEHAVIOR_DISABLED,
	FOCUS_BEHAVIOR_ENABLED,
};

enum SizeFlags
{
	SIZE_SHRINK_BEGIN = 0,
	SIZE_FILL = 1,
	SIZE_EXPAND = 2,
	SIZE_SHRINK_CENTER = 4,
	SIZE_SHRINK_END = 8,
	SIZE_EXPAND_FILL = SIZE_EXPAND | SIZE_FILL,
};

enum MouseFilter
{
	MOUSE_FILTER_STOP,
	MOUSE_FILTER_PASS,
	MOUSE_FILTER_IGNORE
};

enum MouseBehaviorRecursive
{
	MOUSE_BEHAVIOR_INHERITED,
	MOUSE_BEHAVIOR_DISABLED,
	MOUSE_BEHAVIOR_ENABLED,
};

enum CursorShape
{
	CURSOR_ARROW,
	CURSOR_IBEAM,
	CURSOR_POINTING_HAND,
	CURSOR_CROSS,
	CURSOR_WAIT,
	CURSOR_BUSY,
	CURSOR_DRAG,
	CURSOR_CAN_DROP,
	CURSOR_FORBIDDEN,
	CURSOR_VSIZE,
	CURSOR_HSIZE,
	CURSOR_BDIAGSIZE,
	CURSOR_FDIAGSIZE,
	CURSOR_MOVE,
	CURSOR_VSPLIT,
	CURSOR_HSPLIT,
	CURSOR_HELP,
	CURSOR_MAX
};

enum LayoutMode
{
	LAYOUT_MODE_POSITION,
	LAYOUT_MODE_ANCHORS,
	LAYOUT_MODE_CONTAINER,
	LAYOUT_MODE_UNCONTROLLED,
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
} // namespace ControlEnums

struct ControlState
{
	bool initialized = false;

	List<Control*>::Element* RI = nullptr;

	Control* parent_control = nullptr;
	Window* parent_window = nullptr;
	CanvasItem* parent_canvas_item = nullptr;

	ControlEnums::LayoutMode stored_layout_mode = ControlEnums::LAYOUT_MODE_POSITION;
	bool stored_use_custom_anchors = false;

	real_t offset[4] = {0.0, 0.0, 0.0, 0.0};
	real_t anchor[4] = {ControlEnums::ANCHOR_BEGIN, ControlEnums::ANCHOR_BEGIN, ControlEnums::ANCHOR_BEGIN, ControlEnums::ANCHOR_BEGIN};
	ControlEnums::FocusMode focus_mode = ControlEnums::FOCUS_NONE;
	ControlEnums::FocusBehaviorRecursive focus_behavior_recursive = ControlEnums::FOCUS_BEHAVIOR_INHERITED;
	bool parent_focus_behavior_recursive_enabled = false;
	ControlEnums::GrowDirection h_grow = ControlEnums::GROW_DIRECTION_END;
	ControlEnums::GrowDirection v_grow = ControlEnums::GROW_DIRECTION_END;

	real_t rotation = 0.0;
	Vector2 scale = Vector2(1, 1);
	Vector2 pivot_offset;
	Vector2 pivot_offset_ratio;

	Point2 pos_cache;
	Size2 size_cache;

	mutable Size2 maximum_size_cache;
	mutable bool maximum_size_valid = false;

	mutable Size2 parent_maximum_size_cache = Size2(-1, -1);

	Size2 last_maximum_size;
	bool updating_last_maximum_size = false;
	bool block_maximum_size_adjust = false;

	mutable Size2 minimum_size_cache;
	mutable bool minimum_size_valid = false;

	Size2 last_minimum_size;
	bool updating_last_minimum_size = false;
	bool block_minimum_size_adjust = false;

	mutable Size2 desired_size_cache;
	mutable bool desired_size_valid = false;

	Size2 last_desired_size;
	bool updating_last_desired_size = false;

	bool expanded_by_desired_size = false;

	bool layout_pending = false;

	bool size_warning = true;

	uint32_t h_size_flags = ControlEnums::SIZE_FILL;
	uint32_t v_size_flags = ControlEnums::SIZE_FILL;
	real_t expand = 1.0;
	Size2 custom_maximum_size = Size2(-1, -1);
	Size2 custom_minimum_size;

	bool propagate_maximum_size = false;

	ControlEnums::MouseFilter mouse_filter = ControlEnums::MOUSE_FILTER_STOP;
	ControlEnums::MouseBehaviorRecursive mouse_behavior_recursive = ControlEnums::MOUSE_BEHAVIOR_INHERITED;
	bool parent_mouse_behavior_recursive_enabled = true;
	bool force_pass_scroll_events = true;

	bool clip_contents = false;
	bool disable_visibility_clip = false;

	ControlEnums::CursorShape default_cursor = ControlEnums::CURSOR_ARROW;

	NodePath focus_neighbor[4];
	NodePath focus_next;
	NodePath focus_prev;

	String accessibility_name;
	String accessibility_description;
	AccessibilityServerEnums::AccessibilityLiveMode accessibility_live =
		AccessibilityServerEnums::AccessibilityLiveMode::LIVE_OFF;

	Vector<NodePath> accessibility_controls_nodes;
	Vector<NodePath> accessibility_described_by_nodes;
	Vector<NodePath> accessibility_labeled_by_nodes;
	Vector<NodePath> accessibility_flow_to_nodes;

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

	ControlEnums::LayoutDirection layout_dir = ControlEnums::LAYOUT_DIRECTION_INHERITED;
	mutable bool is_rtl_dirty = true;
	mutable bool is_rtl = false;

	bool localize_numeral_system = true;

	String tooltip;
	String translation_context;
	NodeEnums::AutoTranslateMode tooltip_auto_translate_mode = NodeEnums::AUTO_TRANSLATE_MODE_INHERIT;
};

class Control : public Node
{
#ifdef TOOLS_ENABLED
	bool saving = false;
#endif // TOOLS_ENABLED

public:
	using Anchor = ControlEnums::Anchor;
	static constexpr Anchor ANCHOR_BEGIN = ControlEnums::ANCHOR_BEGIN;
	static constexpr Anchor ANCHOR_END = ControlEnums::ANCHOR_END;

	using GrowDirection = ControlEnums::GrowDirection;
	static constexpr GrowDirection GROW_DIRECTION_BEGIN = ControlEnums::GROW_DIRECTION_BEGIN;
	static constexpr GrowDirection GROW_DIRECTION_END = ControlEnums::GROW_DIRECTION_END;
	static constexpr GrowDirection GROW_DIRECTION_BOTH = ControlEnums::GROW_DIRECTION_BOTH;

	using FocusMode = ControlEnums::FocusMode;
	static constexpr FocusMode FOCUS_NONE = ControlEnums::FOCUS_NONE;
	static constexpr FocusMode FOCUS_CLICK = ControlEnums::FOCUS_CLICK;
	static constexpr FocusMode FOCUS_ALL = ControlEnums::FOCUS_ALL;
	static constexpr FocusMode FOCUS_ACCESSIBILITY = ControlEnums::FOCUS_ACCESSIBILITY;

	using FocusBehaviorRecursive = ControlEnums::FocusBehaviorRecursive;
	static constexpr FocusBehaviorRecursive FOCUS_BEHAVIOR_INHERITED = ControlEnums::FOCUS_BEHAVIOR_INHERITED;
	static constexpr FocusBehaviorRecursive FOCUS_BEHAVIOR_DISABLED = ControlEnums::FOCUS_BEHAVIOR_DISABLED;
	static constexpr FocusBehaviorRecursive FOCUS_BEHAVIOR_ENABLED = ControlEnums::FOCUS_BEHAVIOR_ENABLED;

	using SizeFlags = ControlEnums::SizeFlags;
	static constexpr SizeFlags SIZE_SHRINK_BEGIN = ControlEnums::SIZE_SHRINK_BEGIN;
	static constexpr SizeFlags SIZE_FILL = ControlEnums::SIZE_FILL;
	static constexpr SizeFlags SIZE_EXPAND = ControlEnums::SIZE_EXPAND;
	static constexpr SizeFlags SIZE_SHRINK_CENTER = ControlEnums::SIZE_SHRINK_CENTER;
	static constexpr SizeFlags SIZE_SHRINK_END = ControlEnums::SIZE_SHRINK_END;
	static constexpr SizeFlags SIZE_EXPAND_FILL = ControlEnums::SIZE_EXPAND_FILL;

	using MouseFilter = ControlEnums::MouseFilter;
	static constexpr MouseFilter MOUSE_FILTER_STOP = ControlEnums::MOUSE_FILTER_STOP;
	static constexpr MouseFilter MOUSE_FILTER_PASS = ControlEnums::MOUSE_FILTER_PASS;
	static constexpr MouseFilter MOUSE_FILTER_IGNORE = ControlEnums::MOUSE_FILTER_IGNORE;

	using MouseBehaviorRecursive = ControlEnums::MouseBehaviorRecursive;
	static constexpr MouseBehaviorRecursive MOUSE_BEHAVIOR_INHERITED = ControlEnums::MOUSE_BEHAVIOR_INHERITED;
	static constexpr MouseBehaviorRecursive MOUSE_BEHAVIOR_DISABLED = ControlEnums::MOUSE_BEHAVIOR_DISABLED;
	static constexpr MouseBehaviorRecursive MOUSE_BEHAVIOR_ENABLED = ControlEnums::MOUSE_BEHAVIOR_ENABLED;

	using CursorShape = ControlEnums::CursorShape;
	static constexpr CursorShape CURSOR_ARROW = ControlEnums::CURSOR_ARROW;
	static constexpr CursorShape CURSOR_IBEAM = ControlEnums::CURSOR_IBEAM;
	static constexpr CursorShape CURSOR_POINTING_HAND = ControlEnums::CURSOR_POINTING_HAND;
	static constexpr CursorShape CURSOR_CROSS = ControlEnums::CURSOR_CROSS;
	static constexpr CursorShape CURSOR_WAIT = ControlEnums::CURSOR_WAIT;
	static constexpr CursorShape CURSOR_BUSY = ControlEnums::CURSOR_BUSY;
	static constexpr CursorShape CURSOR_DRAG = ControlEnums::CURSOR_DRAG;
	static constexpr CursorShape CURSOR_CAN_DROP = ControlEnums::CURSOR_CAN_DROP;
	static constexpr CursorShape CURSOR_FORBIDDEN = ControlEnums::CURSOR_FORBIDDEN;
	static constexpr CursorShape CURSOR_VSIZE = ControlEnums::CURSOR_VSIZE;
	static constexpr CursorShape CURSOR_HSIZE = ControlEnums::CURSOR_HSIZE;
	static constexpr CursorShape CURSOR_BDIAGSIZE = ControlEnums::CURSOR_BDIAGSIZE;
	static constexpr CursorShape CURSOR_FDIAGSIZE = ControlEnums::CURSOR_FDIAGSIZE;
	static constexpr CursorShape CURSOR_MOVE = ControlEnums::CURSOR_MOVE;
	static constexpr CursorShape CURSOR_VSPLIT = ControlEnums::CURSOR_VSPLIT;
	static constexpr CursorShape CURSOR_HSPLIT = ControlEnums::CURSOR_HSPLIT;
	static constexpr CursorShape CURSOR_HELP = ControlEnums::CURSOR_HELP;
	static constexpr CursorShape CURSOR_MAX = ControlEnums::CURSOR_MAX;

	enum LayoutPreset
	{
		PRESET_TOP_LEFT,
		PRESET_TOP_RIGHT,
		PRESET_BOTTOM_LEFT,
		PRESET_BOTTOM_RIGHT,
		PRESET_CENTER_LEFT,
		PRESET_CENTER_TOP,
		PRESET_CENTER_RIGHT,
		PRESET_CENTER_BOTTOM,
		PRESET_CENTER,
		PRESET_LEFT_WIDE,
		PRESET_TOP_WIDE,
		PRESET_RIGHT_WIDE,
		PRESET_BOTTOM_WIDE,
		PRESET_VCENTER_WIDE,
		PRESET_HCENTER_WIDE,
		PRESET_FULL_RECT
	};

	enum LayoutPresetMode
	{
		PRESET_MODE_MINSIZE,
		PRESET_MODE_KEEP_WIDTH,
		PRESET_MODE_KEEP_HEIGHT,
		PRESET_MODE_KEEP_SIZE
	};

	using LayoutMode = ControlEnums::LayoutMode;
	static constexpr LayoutMode LAYOUT_MODE_POSITION = ControlEnums::LAYOUT_MODE_POSITION;
	static constexpr LayoutMode LAYOUT_MODE_ANCHORS = ControlEnums::LAYOUT_MODE_ANCHORS;
	static constexpr LayoutMode LAYOUT_MODE_CONTAINER = ControlEnums::LAYOUT_MODE_CONTAINER;
	static constexpr LayoutMode LAYOUT_MODE_UNCONTROLLED = ControlEnums::LAYOUT_MODE_UNCONTROLLED;

	using LayoutDirection = ControlEnums::LayoutDirection;
	static constexpr LayoutDirection LAYOUT_DIRECTION_INHERITED = ControlEnums::LAYOUT_DIRECTION_INHERITED;
	static constexpr LayoutDirection LAYOUT_DIRECTION_APPLICATION_LOCALE = ControlEnums::LAYOUT_DIRECTION_APPLICATION_LOCALE;
	static constexpr LayoutDirection LAYOUT_DIRECTION_LTR = ControlEnums::LAYOUT_DIRECTION_LTR;
	static constexpr LayoutDirection LAYOUT_DIRECTION_RTL = ControlEnums::LAYOUT_DIRECTION_RTL;
	static constexpr LayoutDirection LAYOUT_DIRECTION_SYSTEM_LOCALE = ControlEnums::LAYOUT_DIRECTION_SYSTEM_LOCALE;
	static constexpr LayoutDirection LAYOUT_DIRECTION_MAX = ControlEnums::LAYOUT_DIRECTION_MAX;
#ifndef DISABLE_DEPRECATED
	static constexpr LayoutDirection LAYOUT_DIRECTION_LOCALE = ControlEnums::LAYOUT_DIRECTION_LOCALE;
#endif // DISABLE_DEPRECATED

	enum TextDirection
	{
		TEXT_DIRECTION_AUTO = TextServer::DIRECTION_AUTO,
		TEXT_DIRECTION_LTR = TextServer::DIRECTION_LTR,
		TEXT_DIRECTION_RTL = TextServer::DIRECTION_RTL,
		TEXT_DIRECTION_INHERITED = TextServer::DIRECTION_INHERITED,
	};

	enum LayoutType
	{
		LAYOUT_NONE,
		LAYOUT_BOX,
		LAYOUT_GRID,
		LAYOUT_FLOW,
		LAYOUT_MARGIN,
		LAYOUT_CENTER,
		LAYOUT_ASPECT_RATIO,
		LAYOUT_SPLIT,
	};

	enum AlignmentMode
	{
		ALIGNMENT_BEGIN,
		ALIGNMENT_CENTER,
		ALIGNMENT_END,
	};

	enum LastWrapAlignmentMode
	{
		LAST_WRAP_ALIGNMENT_INHERIT,
		LAST_WRAP_ALIGNMENT_BEGIN,
		LAST_WRAP_ALIGNMENT_CENTER,
		LAST_WRAP_ALIGNMENT_END,
	};

	enum StretchMode
	{
		STRETCH_WIDTH_CONTROLS_HEIGHT,
		STRETCH_HEIGHT_CONTROLS_WIDTH,
		STRETCH_FIT,
		STRETCH_COVER,
	};

	enum SortableVisibilityMode
	{
		SORTABLE_VISIBILITY_VISIBLE,
		SORTABLE_VISIBILITY_VISIBLE_IN_TREE,
		SORTABLE_VISIBILITY_IGNORE,
	};

	LayoutType layout_type = LAYOUT_NONE;
	Orientation layout_orientation = HORIZONTAL;
	AlignmentMode layout_alignment = ALIGNMENT_BEGIN;
	AlignmentMode layout_v_alignment = ALIGNMENT_CENTER;
	LastWrapAlignmentMode layout_last_wrap_alignment = LAST_WRAP_ALIGNMENT_INHERIT;
	StretchMode layout_stretch_mode = STRETCH_FIT;
	int layout_columns = 1;
	int layout_separation = 0;
	int layout_h_separation = 0;
	int layout_v_separation = 0;
	int layout_margins[4] = {0, 0, 0, 0};
	float layout_ratio = 1.0f;
	bool layout_reverse_fill = false;
	bool layout_use_top_left = false;
	bool layout_accessibility_region = false;
	bool layout_pending_sort = false;

private:
	ControlState data;

	// Dynamic properties.

	static constexpr unsigned properties_managed_by_container_count = 12;
	static String properties_managed_by_container[properties_managed_by_container_count];

	// Global relations.

	friend class Viewport;

	// Positioning and sizing.

	void _update_canvas_item_transform();
	Transform2D _get_internal_transform() const;

	void _set_anchor(Side p_side, real_t p_anchor);
	void _set_position(const Point2& p_point);
	void _set_global_position(const Point2& p_point);
	void _set_size(const Size2& p_size);

	void _compute_layout_rect(Rect2 p_rect, bool p_keep_offsets = false);

	void _set_layout_mode(LayoutMode p_mode);
	void _update_layout_mode();
	LayoutMode _get_layout_mode() const;
	LayoutMode _get_default_layout_mode() const;
	void _set_anchors_layout_preset(int p_preset);
	int _get_anchors_layout_preset() const;

	void _update_maximum_size_cache() const;
	void _update_maximum_size();
	void _update_minimum_size_cache() const;
	void _update_minimum_size();
	void _update_desired_size_cache() const;
	void _update_desired_size();
	void _grow_to_desired_size();
	void _size_changed();

	void _top_level_changed() override {
	} // Controls don't need to do anything, only other CanvasItems.

	void _top_level_changed_on_parent() override;

	void _clear_size_warning();

	// Input events.

	void _call_gui_input(const InputEvent& p_event);

	// Mouse Filter.

	bool _is_mouse_filter_enabled() const;
	void _update_mouse_behavior_recursive();
	void _propagate_mouse_behavior_recursive_recursively(bool p_enabled, bool p_skip_non_inherited);

	// Focus.

	void _window_find_focus_neighbor(const Vector2& p_dir, Node* p_at, const Rect2& p_rect,
		const Rect2& p_clamp, real_t p_min, real_t& r_closest_dist_squared, Control** r_closest);
	Control* _get_focus_neighbor(Side p_side, int p_count = 0);
	bool _is_focus_mode_enabled() const;
	void _update_focus_behavior_recursive();
	void _propagate_focus_behavior_recursive_recursively(bool p_enabled, bool p_skip_non_inherited);

	// Theming.

	void _theme_changed();
	void _notify_theme_override_changed();
	void _invalidate_theme_cache();


	// Extra properties.

	static int root_layout_direction;

protected:
	bool _property_can_revert(const String& p_name) const;

	// Localization

	virtual String _get_translation_context_with_override(
		const String& p_context) const override;

	// Theming.

	virtual void _update_theme_item_cache();

	// Base object overrides.

	void _notification(int p_notification);
	VOLTAIRE_NOTIFICATION(Control, Node)
	static void _bind_methods();


	// Focus.
	bool _is_focusable() const;

	// Node overrides.

	virtual void add_child_notify(Node* p_child) override;
	virtual void remove_child_notify(Node* p_child) override;

public:
	enum
	{
		NOTIFICATION_RESIZED = 40,
		NOTIFICATION_MOUSE_ENTER = 41,
		NOTIFICATION_MOUSE_EXIT = 42,
		NOTIFICATION_FOCUS_ENTER = 43,
		NOTIFICATION_FOCUS_EXIT = 44,
		NOTIFICATION_THEME_CHANGED = 45,
		NOTIFICATION_SCROLL_BEGIN = 47,
		NOTIFICATION_SCROLL_END = 48,
		NOTIFICATION_LAYOUT_DIRECTION_CHANGED = 49,
		NOTIFICATION_PRE_SORT_CHILDREN = 50,
		NOTIFICATION_SORT_CHILDREN = 51,
		NOTIFICATION_MOUSE_ENTER_SELF = 60,
		NOTIFICATION_MOUSE_EXIT_SELF = 61,
	};

	// Editor plugin interoperability.

	// TODO: Decouple controls from their editor plugin and get rid of this.
#ifdef TOOLS_ENABLED
	virtual void _edit_set_position(const Point2& p_position) override;
	virtual Point2 _edit_get_position() const override;

	virtual void _edit_set_scale(const Size2& p_scale) override;
	virtual Size2 _edit_get_scale() const override;

	virtual void _edit_set_rect(const Rect2& p_edit_rect) override;

	virtual void _edit_set_rotation(real_t p_rotation) override;
	virtual real_t _edit_get_rotation() const override;
	virtual bool _edit_use_rotation() const override;

	virtual void _edit_set_pivot(const Point2& p_pivot) override;
	virtual Point2 _edit_get_pivot() const override;
	virtual bool _edit_use_pivot() const override;

	virtual Size2 _edit_get_minimum_size() const override;
#endif // TOOLS_ENABLED

#ifdef DEBUG_ENABLED
	virtual Rect2 _edit_get_rect() const override;
	virtual bool _edit_use_rect() const override;
#endif // DEBUG_ENABLED

	void reparent(Node* p_parent, bool p_keep_global_transform = true);

	// Editor integration.

	static void set_root_layout_direction(int p_root_dir);

	PackedStringArray get_configuration_warnings() const override;
	PackedStringArray get_accessibility_configuration_warnings() const ;
#ifdef TOOLS_ENABLED
	virtual void get_argument_options(
		const String& p_function, int p_idx, List<String>* r_options) const;
#endif // TOOLS_ENABLED

	virtual bool is_text_field() const;

	// Global relations.

	Control* get_parent_control() const;
	Window* get_parent_window() const;
	Control* get_root_parent_control() const;

	Size2 get_parent_area_size() const;
	Rect2 get_parent_anchorable_rect() const;

	// Positioning and sizing.

	Transform2D get_transform() const;

	void set_anchor(Side p_side, real_t p_anchor, bool p_keep_offset = true,
		bool p_push_opposite_anchor = true);
	real_t get_anchor(Side p_side) const;
	void set_offset(Side p_side, real_t p_value);
	real_t get_offset(Side p_side) const;
	void set_anchor_and_offset(
		Side p_side, real_t p_anchor, real_t p_pos, bool p_push_opposite_anchor = true);

	// TODO: Rename to set_begin/end_offsets ?
	void set_begin(const Point2& p_point);
	Point2 get_begin() const;
	void set_end(const Point2& p_point);
	Point2 get_end() const;

	void set_h_grow_direction(GrowDirection p_direction);
	GrowDirection get_h_grow_direction() const;
	void set_v_grow_direction(GrowDirection p_direction);
	GrowDirection get_v_grow_direction() const;

	void set_anchors_preset(LayoutPreset p_preset, bool p_keep_offsets = true);
	void set_offsets_preset(LayoutPreset p_preset,
		LayoutPresetMode p_resize_mode = PRESET_MODE_MINSIZE, int p_margin = 0);
	void set_anchors_and_offsets_preset(LayoutPreset p_preset,
		LayoutPresetMode p_resize_mode = PRESET_MODE_MINSIZE, int p_margin = 0);
	void set_grow_direction_preset(LayoutPreset p_preset);

	void set_position(const Point2& p_point, bool p_keep_offsets = false);
	void set_global_position(const Point2& p_point, bool p_keep_offsets = false);
	Point2 get_position() const;
	Point2 get_global_position() const;
	Point2 get_screen_position() const;

	void set_size(const Size2& p_size, bool p_keep_offsets = false);
	Size2 get_size() const;
	void reset_size();

	void set_rect(const Rect2&
			p_rect); // Reset anchors to begin and set rect, for faster container children sorting.
	Rect2 get_rect() const;
	Rect2 get_global_rect() const;
	Rect2 get_screen_rect() const;
	Rect2 get_anchorable_rect() const override;

	void set_scale(const Vector2& p_scale);
	Vector2 get_scale() const;
	void set_rotation(real_t p_radians);
	void set_rotation_degrees(real_t p_degrees);
	real_t get_rotation() const;
	real_t get_rotation_degrees() const;
	void set_pivot_offset_ratio(const Vector2& p_ratio);
	Vector2 get_pivot_offset_ratio() const;
	void set_pivot_offset(const Vector2& p_pivot);
	Vector2 get_pivot_offset() const;
	Vector2 get_combined_pivot_offset() const;

	void set_propagate_maximum_size(bool p_propagate);
	bool is_propagating_maximum_size();

	void update_maximum_size();
	void update_minimum_size();
	void update_desired_size();

	void grow_to_desired_size();
	bool is_expanded_by_desired_size() const;

	void set_block_maximum_size_adjust(bool p_block);
	void set_block_minimum_size_adjust(bool p_block);

	virtual Size2 get_maximum_size() const;
	virtual Size2 get_combined_maximum_size() const;
	virtual Size2 get_inner_combined_maximum_size() const;

	void set_custom_maximum_size(const Size2& p_custom);
	Size2 get_custom_maximum_size() const;

	void set_parent_maximum_size_cache(const Size2& p_size);

	virtual Size2 get_minimum_size() const;
	virtual Size2 get_combined_minimum_size() const;

	void set_custom_minimum_size(const Size2& p_custom);
	Size2 get_custom_minimum_size() const;

	virtual Size2 get_bound_minimum_size() const;

	Size2 get_bound_desired_size() const;
	virtual Size2 get_desired_size() const;

	bool is_layout_pending() const;
	bool is_layout_pending_in_tree() const;
	void layout_pending_start();
	void layout_pending_finish();
	Control* get_layout_pending_control_in_tree() const;

	// Container sizing & composed layout.

	void set_h_size_flags(uint32_t p_flags);
	uint32_t get_h_size_flags() const;
	void set_v_size_flags(uint32_t p_flags);
	uint32_t get_v_size_flags() const;
	void set_stretch_ratio(real_t p_ratio);
	real_t get_stretch_ratio() const;

	void set_layout_type(LayoutType p_type);
	LayoutType get_layout_type() const { return layout_type; }
	void queue_sort();
	void fit_child_in_rect(Control* p_child, const Rect2& p_rect);
	Control* as_sortable_control(Node* p_node,
		SortableVisibilityMode p_visibility_mode =
			SORTABLE_VISIBILITY_VISIBLE_IN_TREE) const;
	Control* add_spacer(bool p_begin = false);

	static Control* create_box(Orientation p_orientation,
		AlignmentMode p_alignment = ALIGNMENT_BEGIN);
	static Control* create_hbox(
		AlignmentMode p_alignment = ALIGNMENT_BEGIN)
	{
		return create_box(HORIZONTAL, p_alignment);
	}
	static Control* create_vbox(
		AlignmentMode p_alignment = ALIGNMENT_BEGIN)
	{
		return create_box(VERTICAL, p_alignment);
	}
	static Control* create_grid(int p_columns = 1);
	static Control* create_flow(Orientation p_orientation = HORIZONTAL);
	static Control* create_margin(
		int p_left = 0, int p_top = 0, int p_right = 0, int p_bottom = 0);

	virtual Vector<int> get_allowed_size_flags_horizontal() const;
	virtual Vector<int> get_allowed_size_flags_vertical() const;

	// Offset transform.

	void set_offset_transform_enabled(bool p_enabled);
	bool is_offset_transform_enabled() const;
	void set_offset_transform_position(const Vector2& p_offset);
	Vector2 get_offset_transform_position() const;
	void set_offset_transform_position_ratio(const Vector2& p_offset);
	Vector2 get_offset_transform_position_ratio() const;
	void set_offset_transform_scale(const Vector2& p_scale);
	Vector2 get_offset_transform_scale() const;
	void set_offset_transform_rotation(real_t p_rotation);
	real_t get_offset_transform_rotation() const;
	void set_offset_transform_pivot(const Vector2& p_pivot);
	Vector2 get_offset_transform_pivot() const;
	void set_offset_transform_pivot_ratio(const Vector2& p_pivot);
	Vector2 get_offset_transform_pivot_ratio() const;
	void set_offset_transform_visual_only(bool p_enabled);
	bool is_offset_transform_visual_only() const;
	Transform2D get_offset_transform() const;

	// Input events.
	void accept_event();

	virtual bool has_point(const Point2& p_point) const;

	void set_mouse_filter(MouseFilter p_filter);
	MouseFilter get_mouse_filter() const;
	MouseFilter get_mouse_filter_with_override() const;

	void set_mouse_behavior_recursive(MouseBehaviorRecursive p_mouse_behavior_recursive);
	MouseBehaviorRecursive get_mouse_behavior_recursive() const;

	void set_force_pass_scroll_events(bool p_force_pass_scroll_events);
	bool is_force_pass_scroll_events() const;

	void warp_mouse(const Point2& p_position);

	bool is_focus_owner_in_shortcut_context() const;
	void set_shortcut_context(const Node* p_node);
	Node* get_shortcut_context() const;

	// Drag and drop handling.

	void set_drag_preview(Control* p_control);
	void accessibility_drag();
	void accessibility_drop();
	bool is_drag_successful() const;

	// Focus.

	void set_focus_mode(FocusMode p_focus_mode);
	FocusMode get_focus_mode() const;
	FocusMode get_focus_mode_with_override() const;
	void set_focus_behavior_recursive(FocusBehaviorRecursive p_focus_behavior_recursive);
	FocusBehaviorRecursive get_focus_behavior_recursive() const;
	bool has_focus(bool p_ignore_hidden_focus = false) const;
	void grab_focus(bool p_hide_focus = false);
	void grab_click_focus();
	void release_focus();

	Control* find_next_valid_focus() const;
	Control* find_prev_valid_focus() const;
	Control* find_valid_focus_neighbor(Side p_size) const;

	void set_focus_neighbor(Side p_side, const NodePath& p_neighbor);
	NodePath get_focus_neighbor(Side p_side) const;

	void set_focus_next(const NodePath& p_next);
	NodePath get_focus_next() const;
	void set_focus_previous(const NodePath& p_prev);
	NodePath get_focus_previous() const;

	// Accessibility.

	virtual String get_accessibility_container_name(const Node* p_node) const;

	void set_accessibility_name(const String& p_name);
	String get_accessibility_name() const;

	virtual String _get_accessibility_name() const;

	void set_accessibility_description(const String& p_description);
	String get_accessibility_description() const;

	void set_accessibility_live(AccessibilityServerEnums::AccessibilityLiveMode p_mode);
	AccessibilityServerEnums::AccessibilityLiveMode get_accessibility_live() const;

	void set_accessibility_controls_nodes(const TypedArray<NodePath>& p_node_path);
	TypedArray<NodePath> get_accessibility_controls_nodes() const;

	void set_accessibility_described_by_nodes(const TypedArray<NodePath>& p_node_path);
	TypedArray<NodePath> get_accessibility_described_by_nodes() const;

	void set_accessibility_labeled_by_nodes(const TypedArray<NodePath>& p_node_path);
	TypedArray<NodePath> get_accessibility_labeled_by_nodes() const;

	void set_accessibility_flow_to_nodes(const TypedArray<NodePath>& p_node_path);
	TypedArray<NodePath> get_accessibility_flow_to_nodes() const;

	virtual Transform2D get_accessibility_transform() const override { return get_transform(); }

	// Rendering.

	void set_default_cursor_shape(CursorShape p_shape);
	CursorShape get_default_cursor_shape() const;
	virtual CursorShape get_cursor_shape(const Point2& p_pos = Point2()) const;

	void set_clip_contents(bool p_clip);
	bool is_clipping_contents();

	void set_disable_visibility_clip(bool p_ignore);
	bool is_visibility_clip_disabled() const;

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

	void add_theme_icon_override(const String& p_name, Texture2D* rp_icon);
	void add_theme_style_override(const String& p_name, StyleBox* rp_style);
	void add_theme_font_override(const String& p_name, Font* rp_font);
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
#endif // TOOLS_ENABLED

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

	// Internationalization.

	void set_layout_direction(LayoutDirection p_direction);
	LayoutDirection get_layout_direction() const;
	virtual bool is_layout_rtl() const;

	void set_localize_numeral_system(bool p_enable);
	bool is_localizing_numeral_system() const;

#ifndef DISABLE_DEPRECATED
	void set_auto_translate(bool p_enable);
	bool is_auto_translating() const;
#endif // DISABLE_DEPRECATED

	void set_tooltip_auto_translate_mode(AutoTranslateMode p_mode);
	AutoTranslateMode get_tooltip_auto_translate_mode() const;
	virtual AutoTranslateMode get_tooltip_auto_translate_mode_at(const Vector2& p_at) const;

	// Extra properties.

	String get_tooltip_text() const;
	void set_tooltip_text(const String& text);
	String get_translation_context() const;
	void set_translation_context(const String& p_context);
	virtual Control* make_custom_tooltip(const String& p_text) const;

	virtual String accessibility_get_contextual_info() const;

	Control()
	{
		_init_canvas_item();
		node_type_flags |= NODE_FLAG_CONTROL;
	}
	~Control() = default;
};

inline Control* node_as_control(Node* p_node) { return (p_node && (p_node->node_type_flags & Node::NODE_FLAG_CONTROL)) ? static_cast<Control*>(p_node) : nullptr; }
inline const Control* node_as_control(const Node* p_node) { return (p_node && (p_node->node_type_flags & Node::NODE_FLAG_CONTROL)) ? static_cast<const Control*>(p_node) : nullptr; }

// G = get_drag_data_fw, C = can_drop_data_fw, D = drop_data_fw, U = underscore
#define SET_DRAG_FORWARDING_CD(from, to)                                                           \
	from->set_drag_forwarding(Callable(), callable_mp(this, &to::can_drop_data_fw).bind(from),     \
		callable_mp(this, &to::drop_data_fw).bind(from));
#define SET_DRAG_FORWARDING_CDU(from, to)                                                          \
	from->set_drag_forwarding(Callable(), callable_mp(this, &to::_can_drop_data_fw).bind(from),    \
		callable_mp(this, &to::_drop_data_fw).bind(from));
#define SET_DRAG_FORWARDING_GCD(from, to)                                                          \
	from->set_drag_forwarding(callable_mp(this, &to::get_drag_data_fw).bind(from),                 \
		callable_mp(this, &to::can_drop_data_fw).bind(from),                                       \
		callable_mp(this, &to::drop_data_fw).bind(from));
#define SET_DRAG_FORWARDING_GCDU(from, to)                                                         \
	from->set_drag_forwarding(callable_mp(this, &to::_get_drag_data_fw).bind(from),                \
		callable_mp(this, &to::_can_drop_data_fw).bind(from),                                      \
		callable_mp(this, &to::_drop_data_fw).bind(from));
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


class Button;

class Button;
class ButtonGroup;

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
struct PopupMenuItem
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
	Node::AutoTranslateMode auto_translate_mode = Node::AUTO_TRANSLATE_MODE_INHERIT;

	bool checked = false;
	bool visible = true;

	enum CheckableType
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
	String submenu_name;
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

	Size2 get_icon_size() const { return icon.is_null() ? Size2() : icon->get_size(); }

	PopupMenuItem()
	{
		text_buf.instantiate();
		accel_text_buf.instantiate();
		checkable_type = CHECKABLE_TYPE_NONE;
	}

	PopupMenuItem(bool p_dummy) { (void)p_dummy; }
};


class World2D : public Resource
{
	RID canvas;
#ifndef NAVIGATION_2D_DISABLED
	mutable RID navigation_map;
#endif // NAVIGATION_2D_DISABLED
#ifndef PHYSICS_2D_DISABLED
	mutable RID space;
#endif // PHYSICS_2D_DISABLED

	HashSet<Viewport*> viewports;

protected:
	friend class Viewport;

public:
	RID get_canvas() const;
#ifndef NAVIGATION_2D_DISABLED
	RID get_navigation_map() const;
#endif // NAVIGATION_2D_DISABLED

#ifndef PHYSICS_2D_DISABLED
	RID get_space() const;
	PhysicsDirectSpaceState2D* get_direct_space_state();
#endif // PHYSICS_2D_DISABLED

	void register_viewport(Viewport* p_viewport);
	void remove_viewport(Viewport* p_viewport);

	_FORCE_INLINE_ const HashSet<Viewport*>& get_viewports() { return viewports; }

	World2D();
	~World2D();
};




namespace ViewportEnums
{
enum Scaling3DMode
{
	SCALING_3D_MODE_BILINEAR,
	SCALING_3D_MODE_FSR,
	SCALING_3D_MODE_FSR2,
	SCALING_3D_MODE_METALFX_SPATIAL,
	SCALING_3D_MODE_METALFX_TEMPORAL,
	SCALING_3D_MODE_NEAREST,
	SCALING_3D_MODE_MAX
};

enum PositionalShadowAtlasQuadrantSubdiv
{
	SHADOW_ATLAS_QUADRANT_SUBDIV_DISABLED,
	SHADOW_ATLAS_QUADRANT_SUBDIV_1,
	SHADOW_ATLAS_QUADRANT_SUBDIV_4,
	SHADOW_ATLAS_QUADRANT_SUBDIV_16,
	SHADOW_ATLAS_QUADRANT_SUBDIV_64,
	SHADOW_ATLAS_QUADRANT_SUBDIV_256,
	SHADOW_ATLAS_QUADRANT_SUBDIV_1024,
	SHADOW_ATLAS_QUADRANT_SUBDIV_MAX,
};

enum MSAA
{
	MSAA_DISABLED,
	MSAA_2X,
	MSAA_4X,
	MSAA_8X,
	MSAA_MAX
};

enum AnisotropicFiltering
{
	ANISOTROPY_DISABLED,
	ANISOTROPY_2X,
	ANISOTROPY_4X,
	ANISOTROPY_8X,
	ANISOTROPY_16X,
	ANISOTROPY_MAX
};

enum ScreenSpaceAA
{
	SCREEN_SPACE_AA_DISABLED,
	SCREEN_SPACE_AA_FXAA,
	SCREEN_SPACE_AA_SMAA,
	SCREEN_SPACE_AA_MAX
};

enum RenderInfo
{
	RENDER_INFO_OBJECTS_IN_FRAME,
	RENDER_INFO_PRIMITIVES_IN_FRAME,
	RENDER_INFO_DRAW_CALLS_IN_FRAME,
	RENDER_INFO_MAX
};

enum RenderInfoType
{
	RENDER_INFO_TYPE_VISIBLE,
	RENDER_INFO_TYPE_SHADOW,
	RENDER_INFO_TYPE_CANVAS,
	RENDER_INFO_TYPE_MAX
};

enum DebugDraw
{
	DEBUG_DRAW_DISABLED,
	DEBUG_DRAW_UNSHADED,
	DEBUG_DRAW_LIGHTING,
	DEBUG_DRAW_OVERDRAW,
	DEBUG_DRAW_WIREFRAME,
	DEBUG_DRAW_NORMAL_BUFFER,
	DEBUG_DRAW_VOXEL_GI_ALBEDO,
	DEBUG_DRAW_VOXEL_GI_LIGHTING,
	DEBUG_DRAW_VOXEL_GI_EMISSION,
	DEBUG_DRAW_SHADOW_ATLAS,
	DEBUG_DRAW_DIRECTIONAL_SHADOW_ATLAS,
	DEBUG_DRAW_SCENE_LUMINANCE,
	DEBUG_DRAW_SSAO,
	DEBUG_DRAW_SSIL,
	DEBUG_DRAW_PSSM_SPLITS,
	DEBUG_DRAW_DECAL_ATLAS,
	DEBUG_DRAW_SDFGI,
	DEBUG_DRAW_SDFGI_PROBES,
	DEBUG_DRAW_GI_BUFFER,
	DEBUG_DRAW_DISABLE_LOD,
	DEBUG_DRAW_CLUSTER_OMNI_LIGHTS,
	DEBUG_DRAW_CLUSTER_SPOT_LIGHTS,
	DEBUG_DRAW_CLUSTER_DECALS,
	DEBUG_DRAW_CLUSTER_REFLECTION_PROBES,
	DEBUG_DRAW_OCCLUDERS,
	DEBUG_DRAW_MOTION_VECTORS,
	DEBUG_DRAW_INTERNAL_BUFFER,
	DEBUG_DRAW_CLUSTER_AREA_LIGHTS,
	DEBUG_DRAW_AREA_LIGHT_ATLAS,
};

enum DefaultCanvasItemTextureFilter
{
	DEFAULT_CANVAS_ITEM_TEXTURE_FILTER_NEAREST,
	DEFAULT_CANVAS_ITEM_TEXTURE_FILTER_LINEAR,
	DEFAULT_CANVAS_ITEM_TEXTURE_FILTER_LINEAR_WITH_MIPMAPS,
	DEFAULT_CANVAS_ITEM_TEXTURE_FILTER_NEAREST_WITH_MIPMAPS,
	DEFAULT_CANVAS_ITEM_TEXTURE_FILTER_PARENT_NODE,
	DEFAULT_CANVAS_ITEM_TEXTURE_FILTER_MAX
};

enum DefaultCanvasItemTextureRepeat
{
	DEFAULT_CANVAS_ITEM_TEXTURE_REPEAT_DISABLED,
	DEFAULT_CANVAS_ITEM_TEXTURE_REPEAT_ENABLED,
	DEFAULT_CANVAS_ITEM_TEXTURE_REPEAT_MIRROR,
	DEFAULT_CANVAS_ITEM_TEXTURE_REPEAT_PARENT_NODE,
	DEFAULT_CANVAS_ITEM_TEXTURE_REPEAT_MAX,
};

enum SDFOversize
{
	SDF_OVERSIZE_100_PERCENT,
	SDF_OVERSIZE_120_PERCENT,
	SDF_OVERSIZE_150_PERCENT,
	SDF_OVERSIZE_200_PERCENT,
	SDF_OVERSIZE_MAX
};

enum SDFScale
{
	SDF_SCALE_100_PERCENT,
	SDF_SCALE_50_PERCENT,
	SDF_SCALE_25_PERCENT,
	SDF_SCALE_MAX
};

enum VRSMode
{
	VRS_DISABLED,
	VRS_TEXTURE,
	VRS_XR,
	VRS_MAX
};

enum VRSUpdateMode
{
	VRS_UPDATE_DISABLED,
	VRS_UPDATE_ONCE,
	VRS_UPDATE_ALWAYS,
	VRS_UPDATE_MAX
};

enum SubWindowDrag
{
	SUB_WINDOW_DRAG_DISABLED,
	SUB_WINDOW_DRAG_MOVE,
	SUB_WINDOW_DRAG_CLOSE,
	SUB_WINDOW_DRAG_RESIZE,
};

enum SubWindowResize
{
	SUB_WINDOW_RESIZE_DISABLED,
	SUB_WINDOW_RESIZE_TOP_LEFT,
	SUB_WINDOW_RESIZE_TOP,
	SUB_WINDOW_RESIZE_TOP_RIGHT,
	SUB_WINDOW_RESIZE_LEFT,
	SUB_WINDOW_RESIZE_RIGHT,
	SUB_WINDOW_RESIZE_BOTTOM_LEFT,
	SUB_WINDOW_RESIZE_BOTTOM,
	SUB_WINDOW_RESIZE_BOTTOM_RIGHT,
	SUB_WINDOW_RESIZE_MAX
};

enum ClearMode
{
	CLEAR_MODE_ALWAYS,
	CLEAR_MODE_NEVER,
	CLEAR_MODE_ONCE
};

enum UpdateMode
{
	UPDATE_DISABLED,
	UPDATE_ONCE,
	UPDATE_WHEN_VISIBLE,
	UPDATE_WHEN_PARENT_VISIBLE,
	UPDATE_ALWAYS
};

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

enum WindowInitialPosition
{
	WINDOW_INITIAL_POSITION_ABSOLUTE,
	WINDOW_INITIAL_POSITION_CENTER_PRIMARY_SCREEN,
	WINDOW_INITIAL_POSITION_CENTER_MAIN_WINDOW_SCREEN,
	WINDOW_INITIAL_POSITION_CENTER_OTHER_SCREEN,
	WINDOW_INITIAL_POSITION_CENTER_SCREEN_WITH_MOUSE_FOCUS,
	WINDOW_INITIAL_POSITION_CENTER_SCREEN_WITH_KEYBOARD_FOCUS,
};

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
} // namespace ViewportEnums

struct ViewportState
{
	using SubWindow = Pair<Pair<Window*, RID>, Pair<Rect2i, bool>>;

	Viewport* parent = nullptr;
	Viewport* gui_parent = nullptr;
	HashSet<CanvasLayer*> canvas_layers;

	bool use_font_oversampling = true;
	float font_oversampling = 1.0f;
	float font_oversampling_override = 0.0f;

	RID viewport;
	RID current_canvas;
	RID subwindow_canvas;

	Transform2D canvas_transform;
	Transform2D global_canvas_transform;
	Transform2D stretch_transform;

	Size2i size = Size2i(512, 512);
	int view_count = 1;
	Size2 size_2d_override;
	bool size_allocated = false;

	RID contact_2d_debug;
	RID contact_3d_debug_multimesh;
	RID contact_3d_debug_instance;

	bool transparent_bg = false;
	bool use_hdr_2d = false;

	bool snap_controls_to_pixels = true;
	bool snap_2d_transforms_to_pixel = false;
	bool snap_2d_vertices_to_pixel = false;

#if !defined(PHYSICS_2D_DISABLED) || !defined(PHYSICS_3D_DISABLED)
	bool physics_object_picking = false;
	bool physics_object_picking_sort = false;
	bool physics_object_picking_first_only = false;
	List<InputEvent> physics_picking_events;
	Transform3D physics_last_object_transform;
	Transform3D physics_last_camera_transform;
#endif

	bool handle_input_locally = true;
	bool local_input_handled = false;
	bool propagate_shortcuts_to_parent = false;
	bool shortcut_use_focus_owner = true;

	Ref<World2D> world_2d;

	String input_group;
	String shortcut_input_group;
	String unhandled_input_group;
	String unhandled_key_input_group;

	bool disable_3d = false;
	RID texture_rid;

	ViewportEnums::DebugDraw debug_draw = ViewportEnums::DEBUG_DRAW_DISABLED;

	int positional_shadow_atlas_size = 2048;
	bool positional_shadow_atlas_16_bits = true;
	ViewportEnums::PositionalShadowAtlasQuadrantSubdiv positional_shadow_atlas_quadrant_subdiv[4];

	ViewportEnums::MSAA msaa_2d = ViewportEnums::MSAA_DISABLED;
	ViewportEnums::MSAA msaa_3d = ViewportEnums::MSAA_DISABLED;
	ViewportEnums::ScreenSpaceAA screen_space_aa = ViewportEnums::SCREEN_SPACE_AA_DISABLED;
	bool use_taa = false;

	ViewportEnums::Scaling3DMode scaling_3d_mode = ViewportEnums::SCALING_3D_MODE_BILINEAR;
	float scaling_3d_scale = 1.0f;
	float fsr_sharpness = 0.2f;
	float texture_mipmap_bias = 0.0f;
	ViewportEnums::AnisotropicFiltering anisotropic_filtering_level = ViewportEnums::ANISOTROPY_4X;
	bool use_debanding = false;
	float mesh_lod_threshold = 1.0f;
	bool use_occlusion_culling = false;

	Ref<ViewportTexture> default_texture;
	HashSet<ViewportTexture*> viewport_textures;

	ViewportEnums::SDFOversize sdf_oversize = ViewportEnums::SDF_OVERSIZE_120_PERCENT;
	ViewportEnums::SDFScale sdf_scale = ViewportEnums::SDF_SCALE_50_PERCENT;
	uint32_t canvas_cull_mask = 0xffffffff;

	ViewportEnums::VRSMode vrs_mode = ViewportEnums::VRS_DISABLED;
	ViewportEnums::VRSUpdateMode vrs_update_mode = ViewportEnums::VRS_UPDATE_ONCE;
	Ref<Texture2D> vrs_texture;

	bool gui_mouse_in_viewport = false;
	Control* gui_mouse_focus = nullptr;
	Control* gui_mouse_click_grabber = nullptr;
	uint32_t gui_mouse_focus_mask = 0;
	Control* gui_key_focus = nullptr;
	bool gui_hide_focus = false;
	bool gui_sending_mouse_enter_exit_notifications = false;
	Window* gui_subwindow_over = nullptr;
	Window* gui_windowmanager_window_over = nullptr;
	Control* gui_drag_mouse_over = nullptr;
	Control* gui_tooltip_control = nullptr;
	Window* gui_tooltip_popup = nullptr;
	Label* gui_tooltip_label = nullptr;
	String gui_tooltip_text;
	Point2 gui_tooltip_pos;
	Point2 gui_last_mouse_pos;
	Point2 gui_drag_accum;
	bool gui_drag_attempted = false;
	String gui_drag_description;
	Ref<SceneTreeTimer> gui_tooltip_timer;
	double gui_tooltip_delay = 0.0;
	bool gui_roots_order_dirty = false;
	List<Control*> gui_roots;
	int gui_canvas_sort_index = 0;
	bool gui_dragging = false;
	bool gui_global_dragging = false;
	bool gui_drag_successful = false;
	Control* gui_target_control = nullptr;
	bool gui_embed_subwindows_hint = false;
	int gui_drag_threshold = 10;

	Window* gui_subwindow_focused = nullptr;
	Window* gui_currently_dragged_subwindow = nullptr;
	ViewportEnums::SubWindowDrag gui_subwindow_drag = ViewportEnums::SUB_WINDOW_DRAG_DISABLED;
	Vector2 gui_subwindow_drag_from;
	Vector2 gui_subwindow_drag_pos;
	Rect2i gui_subwindow_drag_close_rect;
	bool gui_subwindow_drag_close_inside = false;
	ViewportEnums::SubWindowResize gui_subwindow_resize_mode = ViewportEnums::SUB_WINDOW_RESIZE_DISABLED;
	Rect2i gui_subwindow_resize_from_rect;

	Vector<SubWindow> gui_sub_windows;

	ViewportEnums::DefaultCanvasItemTextureFilter default_canvas_item_texture_filter =
		ViewportEnums::DEFAULT_CANVAS_ITEM_TEXTURE_FILTER_LINEAR;
	mutable RenderingServerEnums::CanvasItemTextureFilter default_canvas_item_texture_filter_cache =
		RenderingServerEnums::CANVAS_ITEM_TEXTURE_FILTER_LINEAR;
	ViewportEnums::DefaultCanvasItemTextureRepeat default_canvas_item_texture_repeat =
		ViewportEnums::DEFAULT_CANVAS_ITEM_TEXTURE_REPEAT_DISABLED;
	mutable RenderingServerEnums::CanvasItemTextureRepeat default_canvas_item_texture_repeat_cache =
		RenderingServerEnums::CANVAS_ITEM_TEXTURE_REPEAT_DISABLED;

	bool disable_input = false;
	bool disable_input_override = false;
	uint64_t event_count = 0;

	Node* audio_listener_2d = nullptr;
	bool is_audio_listener_2d_enabled = false;
	RID internal_audio_listener_2d;
	Node* camera_2d = nullptr;

#ifndef _3D_DISABLED
#ifndef XR_DISABLED
	bool use_xr = false;
#endif
	Node* audio_listener_3d = nullptr;
	HashSet<Node*> audio_listener_3d_set;
	bool is_audio_listener_3d_enabled = false;
	RID internal_audio_listener_3d;
	Node* camera_3d = nullptr;
	HashSet<Node*> camera_3d_set;
	Ref<World3D> world_3d;
	Ref<World3D> own_world_3d;
#endif
};

struct SubViewportState
{
	ViewportEnums::UpdateMode update_mode = ViewportEnums::UPDATE_WHEN_VISIBLE;
	ViewportEnums::ClearMode clear_mode = ViewportEnums::CLEAR_MODE_ALWAYS;
	bool size_2d_override_stretch = false;
};

struct WindowState
{
	static constexpr int DEFAULT_WINDOW_SIZE = 100;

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
	mutable ViewportEnums::Mode mode = ViewportEnums::MODE_WINDOWED;
	mutable ViewportEnums::Mode toggle_fullscreen_previous_mode = ViewportEnums::MODE_WINDOWED;
	mutable bool flags[ViewportEnums::FLAG_MAX] = {};
	bool visible = true;
	bool focused = false;
	ViewportEnums::WindowInitialPosition initial_position =
		ViewportEnums::WINDOW_INITIAL_POSITION_ABSOLUTE;
	bool force_native = false;
	mutable bool hdr_output_requested = false;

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

	ViewportEnums::LayoutDirection layout_dir = ViewportEnums::LAYOUT_DIRECTION_INHERITED;

	Size2i content_scale_size;
	ViewportEnums::ContentScaleMode content_scale_mode = ViewportEnums::CONTENT_SCALE_MODE_DISABLED;
	ViewportEnums::ContentScaleAspect content_scale_aspect = ViewportEnums::CONTENT_SCALE_ASPECT_IGNORE;
	ViewportEnums::ContentScaleStretch content_scale_stretch = ViewportEnums::CONTENT_SCALE_STRETCH_FRACTIONAL;
	real_t content_scale_factor = 1.0;

	RID accessibility_title_element;
	RID accessibility_announcement_element;
	String announcement;
	String accessibility_name;
	String accessibility_description;

	Size2i max_size_used;
	Rect2i nonclient_area;

	Window* transient_parent = nullptr;
	Window* exclusive_child = nullptr;
	HashSet<Window*> transient_children;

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

	Viewport* embedder = nullptr;
	Transform2D window_transform;
	bool mouse_in_window = false;
};

struct PopupState
{
	PopupTracker::State tracker = {{}, {false, PopupTracker::HIDE_REASON_NONE}};
	bool is_panel = false;
	Panel* panel = nullptr;
	bool close_on_accept = false;
	Ref<StyleBox> tc_panel_style;
	mutable Rect2i pre_popup_rect;
};
class Viewport : public Node
{
public:
	enum ViewportKind
	{
		VIEWPORT_SUB_VIEWPORT,
		VIEWPORT_WINDOW,
		VIEWPORT_POPUP,
		VIEWPORT_POPUP_MENU,
		VIEWPORT_DIALOG,
		VIEWPORT_FILE_DIALOG,
	};

	using Scaling3DMode = ViewportEnums::Scaling3DMode;
	static constexpr Scaling3DMode SCALING_3D_MODE_BILINEAR = ViewportEnums::SCALING_3D_MODE_BILINEAR;
	static constexpr Scaling3DMode SCALING_3D_MODE_FSR = ViewportEnums::SCALING_3D_MODE_FSR;
	static constexpr Scaling3DMode SCALING_3D_MODE_FSR2 = ViewportEnums::SCALING_3D_MODE_FSR2;
	static constexpr Scaling3DMode SCALING_3D_MODE_METALFX_SPATIAL = ViewportEnums::SCALING_3D_MODE_METALFX_SPATIAL;
	static constexpr Scaling3DMode SCALING_3D_MODE_METALFX_TEMPORAL = ViewportEnums::SCALING_3D_MODE_METALFX_TEMPORAL;
	static constexpr Scaling3DMode SCALING_3D_MODE_NEAREST = ViewportEnums::SCALING_3D_MODE_NEAREST;
	static constexpr Scaling3DMode SCALING_3D_MODE_MAX = ViewportEnums::SCALING_3D_MODE_MAX;

	using PositionalShadowAtlasQuadrantSubdiv = ViewportEnums::PositionalShadowAtlasQuadrantSubdiv;
	static constexpr PositionalShadowAtlasQuadrantSubdiv SHADOW_ATLAS_QUADRANT_SUBDIV_DISABLED = ViewportEnums::SHADOW_ATLAS_QUADRANT_SUBDIV_DISABLED;
	static constexpr PositionalShadowAtlasQuadrantSubdiv SHADOW_ATLAS_QUADRANT_SUBDIV_1 = ViewportEnums::SHADOW_ATLAS_QUADRANT_SUBDIV_1;
	static constexpr PositionalShadowAtlasQuadrantSubdiv SHADOW_ATLAS_QUADRANT_SUBDIV_4 = ViewportEnums::SHADOW_ATLAS_QUADRANT_SUBDIV_4;
	static constexpr PositionalShadowAtlasQuadrantSubdiv SHADOW_ATLAS_QUADRANT_SUBDIV_16 = ViewportEnums::SHADOW_ATLAS_QUADRANT_SUBDIV_16;
	static constexpr PositionalShadowAtlasQuadrantSubdiv SHADOW_ATLAS_QUADRANT_SUBDIV_64 = ViewportEnums::SHADOW_ATLAS_QUADRANT_SUBDIV_64;
	static constexpr PositionalShadowAtlasQuadrantSubdiv SHADOW_ATLAS_QUADRANT_SUBDIV_256 = ViewportEnums::SHADOW_ATLAS_QUADRANT_SUBDIV_256;
	static constexpr PositionalShadowAtlasQuadrantSubdiv SHADOW_ATLAS_QUADRANT_SUBDIV_1024 = ViewportEnums::SHADOW_ATLAS_QUADRANT_SUBDIV_1024;
	static constexpr PositionalShadowAtlasQuadrantSubdiv SHADOW_ATLAS_QUADRANT_SUBDIV_MAX = ViewportEnums::SHADOW_ATLAS_QUADRANT_SUBDIV_MAX;

	using MSAA = ViewportEnums::MSAA;
	static constexpr MSAA MSAA_DISABLED = ViewportEnums::MSAA_DISABLED;
	static constexpr MSAA MSAA_2X = ViewportEnums::MSAA_2X;
	static constexpr MSAA MSAA_4X = ViewportEnums::MSAA_4X;
	static constexpr MSAA MSAA_8X = ViewportEnums::MSAA_8X;
	static constexpr MSAA MSAA_MAX = ViewportEnums::MSAA_MAX;

	using AnisotropicFiltering = ViewportEnums::AnisotropicFiltering;
	static constexpr AnisotropicFiltering ANISOTROPY_DISABLED = ViewportEnums::ANISOTROPY_DISABLED;
	static constexpr AnisotropicFiltering ANISOTROPY_2X = ViewportEnums::ANISOTROPY_2X;
	static constexpr AnisotropicFiltering ANISOTROPY_4X = ViewportEnums::ANISOTROPY_4X;
	static constexpr AnisotropicFiltering ANISOTROPY_8X = ViewportEnums::ANISOTROPY_8X;
	static constexpr AnisotropicFiltering ANISOTROPY_16X = ViewportEnums::ANISOTROPY_16X;
	static constexpr AnisotropicFiltering ANISOTROPY_MAX = ViewportEnums::ANISOTROPY_MAX;

	using ScreenSpaceAA = ViewportEnums::ScreenSpaceAA;
	static constexpr ScreenSpaceAA SCREEN_SPACE_AA_DISABLED = ViewportEnums::SCREEN_SPACE_AA_DISABLED;
	static constexpr ScreenSpaceAA SCREEN_SPACE_AA_FXAA = ViewportEnums::SCREEN_SPACE_AA_FXAA;
	static constexpr ScreenSpaceAA SCREEN_SPACE_AA_SMAA = ViewportEnums::SCREEN_SPACE_AA_SMAA;
	static constexpr ScreenSpaceAA SCREEN_SPACE_AA_MAX = ViewportEnums::SCREEN_SPACE_AA_MAX;

	using RenderInfo = ViewportEnums::RenderInfo;
	static constexpr RenderInfo RENDER_INFO_OBJECTS_IN_FRAME = ViewportEnums::RENDER_INFO_OBJECTS_IN_FRAME;
	static constexpr RenderInfo RENDER_INFO_PRIMITIVES_IN_FRAME = ViewportEnums::RENDER_INFO_PRIMITIVES_IN_FRAME;
	static constexpr RenderInfo RENDER_INFO_DRAW_CALLS_IN_FRAME = ViewportEnums::RENDER_INFO_DRAW_CALLS_IN_FRAME;
	static constexpr RenderInfo RENDER_INFO_MAX = ViewportEnums::RENDER_INFO_MAX;

	using RenderInfoType = ViewportEnums::RenderInfoType;
	static constexpr RenderInfoType RENDER_INFO_TYPE_VISIBLE = ViewportEnums::RENDER_INFO_TYPE_VISIBLE;
	static constexpr RenderInfoType RENDER_INFO_TYPE_SHADOW = ViewportEnums::RENDER_INFO_TYPE_SHADOW;
	static constexpr RenderInfoType RENDER_INFO_TYPE_CANVAS = ViewportEnums::RENDER_INFO_TYPE_CANVAS;
	static constexpr RenderInfoType RENDER_INFO_TYPE_MAX = ViewportEnums::RENDER_INFO_TYPE_MAX;

	using DebugDraw = ViewportEnums::DebugDraw;
	static constexpr DebugDraw DEBUG_DRAW_DISABLED = ViewportEnums::DEBUG_DRAW_DISABLED;
	static constexpr DebugDraw DEBUG_DRAW_UNSHADED = ViewportEnums::DEBUG_DRAW_UNSHADED;
	static constexpr DebugDraw DEBUG_DRAW_LIGHTING = ViewportEnums::DEBUG_DRAW_LIGHTING;
	static constexpr DebugDraw DEBUG_DRAW_OVERDRAW = ViewportEnums::DEBUG_DRAW_OVERDRAW;
	static constexpr DebugDraw DEBUG_DRAW_WIREFRAME = ViewportEnums::DEBUG_DRAW_WIREFRAME;
	static constexpr DebugDraw DEBUG_DRAW_NORMAL_BUFFER = ViewportEnums::DEBUG_DRAW_NORMAL_BUFFER;
	static constexpr DebugDraw DEBUG_DRAW_VOXEL_GI_ALBEDO = ViewportEnums::DEBUG_DRAW_VOXEL_GI_ALBEDO;
	static constexpr DebugDraw DEBUG_DRAW_VOXEL_GI_LIGHTING = ViewportEnums::DEBUG_DRAW_VOXEL_GI_LIGHTING;
	static constexpr DebugDraw DEBUG_DRAW_VOXEL_GI_EMISSION = ViewportEnums::DEBUG_DRAW_VOXEL_GI_EMISSION;
	static constexpr DebugDraw DEBUG_DRAW_SHADOW_ATLAS = ViewportEnums::DEBUG_DRAW_SHADOW_ATLAS;
	static constexpr DebugDraw DEBUG_DRAW_DIRECTIONAL_SHADOW_ATLAS = ViewportEnums::DEBUG_DRAW_DIRECTIONAL_SHADOW_ATLAS;
	static constexpr DebugDraw DEBUG_DRAW_SCENE_LUMINANCE = ViewportEnums::DEBUG_DRAW_SCENE_LUMINANCE;
	static constexpr DebugDraw DEBUG_DRAW_SSAO = ViewportEnums::DEBUG_DRAW_SSAO;
	static constexpr DebugDraw DEBUG_DRAW_SSIL = ViewportEnums::DEBUG_DRAW_SSIL;
	static constexpr DebugDraw DEBUG_DRAW_PSSM_SPLITS = ViewportEnums::DEBUG_DRAW_PSSM_SPLITS;
	static constexpr DebugDraw DEBUG_DRAW_DECAL_ATLAS = ViewportEnums::DEBUG_DRAW_DECAL_ATLAS;
	static constexpr DebugDraw DEBUG_DRAW_SDFGI = ViewportEnums::DEBUG_DRAW_SDFGI;
	static constexpr DebugDraw DEBUG_DRAW_SDFGI_PROBES = ViewportEnums::DEBUG_DRAW_SDFGI_PROBES;
	static constexpr DebugDraw DEBUG_DRAW_GI_BUFFER = ViewportEnums::DEBUG_DRAW_GI_BUFFER;
	static constexpr DebugDraw DEBUG_DRAW_DISABLE_LOD = ViewportEnums::DEBUG_DRAW_DISABLE_LOD;
	static constexpr DebugDraw DEBUG_DRAW_CLUSTER_OMNI_LIGHTS = ViewportEnums::DEBUG_DRAW_CLUSTER_OMNI_LIGHTS;
	static constexpr DebugDraw DEBUG_DRAW_CLUSTER_SPOT_LIGHTS = ViewportEnums::DEBUG_DRAW_CLUSTER_SPOT_LIGHTS;
	static constexpr DebugDraw DEBUG_DRAW_CLUSTER_DECALS = ViewportEnums::DEBUG_DRAW_CLUSTER_DECALS;
	static constexpr DebugDraw DEBUG_DRAW_CLUSTER_REFLECTION_PROBES = ViewportEnums::DEBUG_DRAW_CLUSTER_REFLECTION_PROBES;
	static constexpr DebugDraw DEBUG_DRAW_OCCLUDERS = ViewportEnums::DEBUG_DRAW_OCCLUDERS;
	static constexpr DebugDraw DEBUG_DRAW_MOTION_VECTORS = ViewportEnums::DEBUG_DRAW_MOTION_VECTORS;
	static constexpr DebugDraw DEBUG_DRAW_INTERNAL_BUFFER = ViewportEnums::DEBUG_DRAW_INTERNAL_BUFFER;
	static constexpr DebugDraw DEBUG_DRAW_CLUSTER_AREA_LIGHTS = ViewportEnums::DEBUG_DRAW_CLUSTER_AREA_LIGHTS;
	static constexpr DebugDraw DEBUG_DRAW_AREA_LIGHT_ATLAS = ViewportEnums::DEBUG_DRAW_AREA_LIGHT_ATLAS;

	using DefaultCanvasItemTextureFilter = ViewportEnums::DefaultCanvasItemTextureFilter;
	static constexpr DefaultCanvasItemTextureFilter DEFAULT_CANVAS_ITEM_TEXTURE_FILTER_NEAREST = ViewportEnums::DEFAULT_CANVAS_ITEM_TEXTURE_FILTER_NEAREST;
	static constexpr DefaultCanvasItemTextureFilter DEFAULT_CANVAS_ITEM_TEXTURE_FILTER_LINEAR = ViewportEnums::DEFAULT_CANVAS_ITEM_TEXTURE_FILTER_LINEAR;
	static constexpr DefaultCanvasItemTextureFilter DEFAULT_CANVAS_ITEM_TEXTURE_FILTER_LINEAR_WITH_MIPMAPS = ViewportEnums::DEFAULT_CANVAS_ITEM_TEXTURE_FILTER_LINEAR_WITH_MIPMAPS;
	static constexpr DefaultCanvasItemTextureFilter DEFAULT_CANVAS_ITEM_TEXTURE_FILTER_NEAREST_WITH_MIPMAPS = ViewportEnums::DEFAULT_CANVAS_ITEM_TEXTURE_FILTER_NEAREST_WITH_MIPMAPS;
	static constexpr DefaultCanvasItemTextureFilter DEFAULT_CANVAS_ITEM_TEXTURE_FILTER_PARENT_NODE = ViewportEnums::DEFAULT_CANVAS_ITEM_TEXTURE_FILTER_PARENT_NODE;
	static constexpr DefaultCanvasItemTextureFilter DEFAULT_CANVAS_ITEM_TEXTURE_FILTER_MAX = ViewportEnums::DEFAULT_CANVAS_ITEM_TEXTURE_FILTER_MAX;

	using DefaultCanvasItemTextureRepeat = ViewportEnums::DefaultCanvasItemTextureRepeat;
	static constexpr DefaultCanvasItemTextureRepeat DEFAULT_CANVAS_ITEM_TEXTURE_REPEAT_DISABLED = ViewportEnums::DEFAULT_CANVAS_ITEM_TEXTURE_REPEAT_DISABLED;
	static constexpr DefaultCanvasItemTextureRepeat DEFAULT_CANVAS_ITEM_TEXTURE_REPEAT_ENABLED = ViewportEnums::DEFAULT_CANVAS_ITEM_TEXTURE_REPEAT_ENABLED;
	static constexpr DefaultCanvasItemTextureRepeat DEFAULT_CANVAS_ITEM_TEXTURE_REPEAT_MIRROR = ViewportEnums::DEFAULT_CANVAS_ITEM_TEXTURE_REPEAT_MIRROR;
	static constexpr DefaultCanvasItemTextureRepeat DEFAULT_CANVAS_ITEM_TEXTURE_REPEAT_PARENT_NODE = ViewportEnums::DEFAULT_CANVAS_ITEM_TEXTURE_REPEAT_PARENT_NODE;
	static constexpr DefaultCanvasItemTextureRepeat DEFAULT_CANVAS_ITEM_TEXTURE_REPEAT_MAX = ViewportEnums::DEFAULT_CANVAS_ITEM_TEXTURE_REPEAT_MAX;

	using SDFOversize = ViewportEnums::SDFOversize;
	static constexpr SDFOversize SDF_OVERSIZE_100_PERCENT = ViewportEnums::SDF_OVERSIZE_100_PERCENT;
	static constexpr SDFOversize SDF_OVERSIZE_120_PERCENT = ViewportEnums::SDF_OVERSIZE_120_PERCENT;
	static constexpr SDFOversize SDF_OVERSIZE_150_PERCENT = ViewportEnums::SDF_OVERSIZE_150_PERCENT;
	static constexpr SDFOversize SDF_OVERSIZE_200_PERCENT = ViewportEnums::SDF_OVERSIZE_200_PERCENT;
	static constexpr SDFOversize SDF_OVERSIZE_MAX = ViewportEnums::SDF_OVERSIZE_MAX;

	using SDFScale = ViewportEnums::SDFScale;
	static constexpr SDFScale SDF_SCALE_100_PERCENT = ViewportEnums::SDF_SCALE_100_PERCENT;
	static constexpr SDFScale SDF_SCALE_50_PERCENT = ViewportEnums::SDF_SCALE_50_PERCENT;
	static constexpr SDFScale SDF_SCALE_25_PERCENT = ViewportEnums::SDF_SCALE_25_PERCENT;
	static constexpr SDFScale SDF_SCALE_MAX = ViewportEnums::SDF_SCALE_MAX;

	enum
	{
		SUBWINDOW_CANVAS_LAYER = 1024,
		DEFAULT_WINDOW_SIZE = 100,
	};

	using VRSMode = ViewportEnums::VRSMode;
	static constexpr VRSMode VRS_DISABLED = ViewportEnums::VRS_DISABLED;
	static constexpr VRSMode VRS_TEXTURE = ViewportEnums::VRS_TEXTURE;
	static constexpr VRSMode VRS_XR = ViewportEnums::VRS_XR;
	static constexpr VRSMode VRS_MAX = ViewportEnums::VRS_MAX;

	using VRSUpdateMode = ViewportEnums::VRSUpdateMode;
	static constexpr VRSUpdateMode VRS_UPDATE_DISABLED = ViewportEnums::VRS_UPDATE_DISABLED;
	static constexpr VRSUpdateMode VRS_UPDATE_ONCE = ViewportEnums::VRS_UPDATE_ONCE;
	static constexpr VRSUpdateMode VRS_UPDATE_ALWAYS = ViewportEnums::VRS_UPDATE_ALWAYS;
	static constexpr VRSUpdateMode VRS_UPDATE_MAX = ViewportEnums::VRS_UPDATE_MAX;

	using SubWindowDrag = ViewportEnums::SubWindowDrag;
	static constexpr SubWindowDrag SUB_WINDOW_DRAG_DISABLED = ViewportEnums::SUB_WINDOW_DRAG_DISABLED;
	static constexpr SubWindowDrag SUB_WINDOW_DRAG_MOVE = ViewportEnums::SUB_WINDOW_DRAG_MOVE;
	static constexpr SubWindowDrag SUB_WINDOW_DRAG_CLOSE = ViewportEnums::SUB_WINDOW_DRAG_CLOSE;
	static constexpr SubWindowDrag SUB_WINDOW_DRAG_RESIZE = ViewportEnums::SUB_WINDOW_DRAG_RESIZE;

	using SubWindowResize = ViewportEnums::SubWindowResize;
	static constexpr SubWindowResize SUB_WINDOW_RESIZE_DISABLED = ViewportEnums::SUB_WINDOW_RESIZE_DISABLED;
	static constexpr SubWindowResize SUB_WINDOW_RESIZE_TOP_LEFT = ViewportEnums::SUB_WINDOW_RESIZE_TOP_LEFT;
	static constexpr SubWindowResize SUB_WINDOW_RESIZE_TOP = ViewportEnums::SUB_WINDOW_RESIZE_TOP;
	static constexpr SubWindowResize SUB_WINDOW_RESIZE_TOP_RIGHT = ViewportEnums::SUB_WINDOW_RESIZE_TOP_RIGHT;
	static constexpr SubWindowResize SUB_WINDOW_RESIZE_LEFT = ViewportEnums::SUB_WINDOW_RESIZE_LEFT;
	static constexpr SubWindowResize SUB_WINDOW_RESIZE_RIGHT = ViewportEnums::SUB_WINDOW_RESIZE_RIGHT;
	static constexpr SubWindowResize SUB_WINDOW_RESIZE_BOTTOM_LEFT = ViewportEnums::SUB_WINDOW_RESIZE_BOTTOM_LEFT;
	static constexpr SubWindowResize SUB_WINDOW_RESIZE_BOTTOM = ViewportEnums::SUB_WINDOW_RESIZE_BOTTOM;
	static constexpr SubWindowResize SUB_WINDOW_RESIZE_BOTTOM_RIGHT = ViewportEnums::SUB_WINDOW_RESIZE_BOTTOM_RIGHT;
	static constexpr SubWindowResize SUB_WINDOW_RESIZE_MAX = ViewportEnums::SUB_WINDOW_RESIZE_MAX;

	// SubViewport enums
	using ClearMode = ViewportEnums::ClearMode;
	static constexpr ClearMode CLEAR_MODE_ALWAYS = ViewportEnums::CLEAR_MODE_ALWAYS;
	static constexpr ClearMode CLEAR_MODE_NEVER = ViewportEnums::CLEAR_MODE_NEVER;
	static constexpr ClearMode CLEAR_MODE_ONCE = ViewportEnums::CLEAR_MODE_ONCE;

	using UpdateMode = ViewportEnums::UpdateMode;
	static constexpr UpdateMode UPDATE_DISABLED = ViewportEnums::UPDATE_DISABLED;
	static constexpr UpdateMode UPDATE_ONCE = ViewportEnums::UPDATE_ONCE;
	static constexpr UpdateMode UPDATE_WHEN_VISIBLE = ViewportEnums::UPDATE_WHEN_VISIBLE;
	static constexpr UpdateMode UPDATE_WHEN_PARENT_VISIBLE = ViewportEnums::UPDATE_WHEN_PARENT_VISIBLE;
	static constexpr UpdateMode UPDATE_ALWAYS = ViewportEnums::UPDATE_ALWAYS;

	// Window enums
	using Mode = ViewportEnums::Mode;
	static constexpr Mode MODE_WINDOWED = ViewportEnums::MODE_WINDOWED;
	static constexpr Mode MODE_MINIMIZED = ViewportEnums::MODE_MINIMIZED;
	static constexpr Mode MODE_MAXIMIZED = ViewportEnums::MODE_MAXIMIZED;
	static constexpr Mode MODE_FULLSCREEN = ViewportEnums::MODE_FULLSCREEN;
	static constexpr Mode MODE_EXCLUSIVE_FULLSCREEN = ViewportEnums::MODE_EXCLUSIVE_FULLSCREEN;

	using Flags = ViewportEnums::Flags;
	static constexpr Flags FLAG_RESIZE_DISABLED = ViewportEnums::FLAG_RESIZE_DISABLED;
	static constexpr Flags FLAG_BORDERLESS = ViewportEnums::FLAG_BORDERLESS;
	static constexpr Flags FLAG_ALWAYS_ON_TOP = ViewportEnums::FLAG_ALWAYS_ON_TOP;
	static constexpr Flags FLAG_TRANSPARENT = ViewportEnums::FLAG_TRANSPARENT;
	static constexpr Flags FLAG_NO_FOCUS = ViewportEnums::FLAG_NO_FOCUS;
	static constexpr Flags FLAG_POPUP = ViewportEnums::FLAG_POPUP;
	static constexpr Flags FLAG_EXTEND_TO_TITLE = ViewportEnums::FLAG_EXTEND_TO_TITLE;
	static constexpr Flags FLAG_MOUSE_PASSTHROUGH = ViewportEnums::FLAG_MOUSE_PASSTHROUGH;
	static constexpr Flags FLAG_SHARP_CORNERS = ViewportEnums::FLAG_SHARP_CORNERS;
	static constexpr Flags FLAG_EXCLUDE_FROM_CAPTURE = ViewportEnums::FLAG_EXCLUDE_FROM_CAPTURE;
	static constexpr Flags FLAG_POPUP_WM_HINT = ViewportEnums::FLAG_POPUP_WM_HINT;
	static constexpr Flags FLAG_MINIMIZE_DISABLED = ViewportEnums::FLAG_MINIMIZE_DISABLED;
	static constexpr Flags FLAG_MAXIMIZE_DISABLED = ViewportEnums::FLAG_MAXIMIZE_DISABLED;
	static constexpr Flags FLAG_MAX = ViewportEnums::FLAG_MAX;

	using ContentScaleMode = ViewportEnums::ContentScaleMode;
	static constexpr ContentScaleMode CONTENT_SCALE_MODE_DISABLED = ViewportEnums::CONTENT_SCALE_MODE_DISABLED;
	static constexpr ContentScaleMode CONTENT_SCALE_MODE_CANVAS_ITEMS = ViewportEnums::CONTENT_SCALE_MODE_CANVAS_ITEMS;
	static constexpr ContentScaleMode CONTENT_SCALE_MODE_VIEWPORT = ViewportEnums::CONTENT_SCALE_MODE_VIEWPORT;

	using ContentScaleAspect = ViewportEnums::ContentScaleAspect;
	static constexpr ContentScaleAspect CONTENT_SCALE_ASPECT_IGNORE = ViewportEnums::CONTENT_SCALE_ASPECT_IGNORE;
	static constexpr ContentScaleAspect CONTENT_SCALE_ASPECT_KEEP = ViewportEnums::CONTENT_SCALE_ASPECT_KEEP;
	static constexpr ContentScaleAspect CONTENT_SCALE_ASPECT_KEEP_WIDTH = ViewportEnums::CONTENT_SCALE_ASPECT_KEEP_WIDTH;
	static constexpr ContentScaleAspect CONTENT_SCALE_ASPECT_KEEP_HEIGHT = ViewportEnums::CONTENT_SCALE_ASPECT_KEEP_HEIGHT;
	static constexpr ContentScaleAspect CONTENT_SCALE_ASPECT_EXPAND = ViewportEnums::CONTENT_SCALE_ASPECT_EXPAND;

	using ContentScaleStretch = ViewportEnums::ContentScaleStretch;
	static constexpr ContentScaleStretch CONTENT_SCALE_STRETCH_FRACTIONAL = ViewportEnums::CONTENT_SCALE_STRETCH_FRACTIONAL;
	static constexpr ContentScaleStretch CONTENT_SCALE_STRETCH_INTEGER = ViewportEnums::CONTENT_SCALE_STRETCH_INTEGER;

	using LayoutDirection = ViewportEnums::LayoutDirection;
	static constexpr LayoutDirection LAYOUT_DIRECTION_INHERITED = ViewportEnums::LAYOUT_DIRECTION_INHERITED;
	static constexpr LayoutDirection LAYOUT_DIRECTION_APPLICATION_LOCALE = ViewportEnums::LAYOUT_DIRECTION_APPLICATION_LOCALE;
	static constexpr LayoutDirection LAYOUT_DIRECTION_LTR = ViewportEnums::LAYOUT_DIRECTION_LTR;
	static constexpr LayoutDirection LAYOUT_DIRECTION_RTL = ViewportEnums::LAYOUT_DIRECTION_RTL;
	static constexpr LayoutDirection LAYOUT_DIRECTION_SYSTEM_LOCALE = ViewportEnums::LAYOUT_DIRECTION_SYSTEM_LOCALE;
	static constexpr LayoutDirection LAYOUT_DIRECTION_MAX = ViewportEnums::LAYOUT_DIRECTION_MAX;
#ifndef DISABLE_DEPRECATED
	static constexpr LayoutDirection LAYOUT_DIRECTION_LOCALE = ViewportEnums::LAYOUT_DIRECTION_LOCALE;
#endif

	using WindowInitialPosition = ViewportEnums::WindowInitialPosition;
	static constexpr WindowInitialPosition WINDOW_INITIAL_POSITION_ABSOLUTE = ViewportEnums::WINDOW_INITIAL_POSITION_ABSOLUTE;
	static constexpr WindowInitialPosition WINDOW_INITIAL_POSITION_CENTER_PRIMARY_SCREEN = ViewportEnums::WINDOW_INITIAL_POSITION_CENTER_PRIMARY_SCREEN;
	static constexpr WindowInitialPosition WINDOW_INITIAL_POSITION_CENTER_MAIN_WINDOW_SCREEN = ViewportEnums::WINDOW_INITIAL_POSITION_CENTER_MAIN_WINDOW_SCREEN;
	static constexpr WindowInitialPosition WINDOW_INITIAL_POSITION_CENTER_OTHER_SCREEN = ViewportEnums::WINDOW_INITIAL_POSITION_CENTER_OTHER_SCREEN;
	static constexpr WindowInitialPosition WINDOW_INITIAL_POSITION_CENTER_SCREEN_WITH_MOUSE_FOCUS = ViewportEnums::WINDOW_INITIAL_POSITION_CENTER_SCREEN_WITH_MOUSE_FOCUS;
	static constexpr WindowInitialPosition WINDOW_INITIAL_POSITION_CENTER_SCREEN_WITH_KEYBOARD_FOCUS = ViewportEnums::WINDOW_INITIAL_POSITION_CENTER_SCREEN_WITH_KEYBOARD_FOCUS;

	// Popup & PopupMenu
	using HideReason = PopupTracker::HideReason;
	static constexpr HideReason HIDE_REASON_NONE = PopupTracker::HIDE_REASON_NONE;
	static constexpr HideReason HIDE_REASON_CANCELED = PopupTracker::HIDE_REASON_CANCELED;
	static constexpr HideReason HIDE_REASON_UNFOCUSED = PopupTracker::HIDE_REASON_UNFOCUSED;
	static constexpr int ITEM_PROPERTY_SIZE = 10;

	// FileDialog enums
	static constexpr int MAX_RECENTS = 20;
	using FileSortOption = ViewportEnums::FileSortOption;
	using Access = ViewportEnums::Access;
	static constexpr Access ACCESS_RESOURCES = ViewportEnums::ACCESS_RESOURCES;
	static constexpr Access ACCESS_USERDATA = ViewportEnums::ACCESS_USERDATA;
	static constexpr Access ACCESS_FILESYSTEM = ViewportEnums::ACCESS_FILESYSTEM;

	using FileMode = ViewportEnums::FileMode;
	static constexpr FileMode FILE_MODE_OPEN_FILE = ViewportEnums::FILE_MODE_OPEN_FILE;
	static constexpr FileMode FILE_MODE_OPEN_FILES = ViewportEnums::FILE_MODE_OPEN_FILES;
	static constexpr FileMode FILE_MODE_OPEN_DIR = ViewportEnums::FILE_MODE_OPEN_DIR;
	static constexpr FileMode FILE_MODE_OPEN_ANY = ViewportEnums::FILE_MODE_OPEN_ANY;
	static constexpr FileMode FILE_MODE_SAVE_FILE = ViewportEnums::FILE_MODE_SAVE_FILE;

	using DisplayMode = ViewportEnums::DisplayMode;
	static constexpr DisplayMode DISPLAY_THUMBNAILS = ViewportEnums::DISPLAY_THUMBNAILS;
	static constexpr DisplayMode DISPLAY_LIST = ViewportEnums::DISPLAY_LIST;
	static constexpr DisplayMode DISPLAY_MAX = ViewportEnums::DISPLAY_MAX;

	using ItemMenu = ViewportEnums::ItemMenu;
	static constexpr ItemMenu ITEM_MENU_COPY_PATH = ViewportEnums::ITEM_MENU_COPY_PATH;
	static constexpr ItemMenu ITEM_MENU_DELETE = ViewportEnums::ITEM_MENU_DELETE;
	static constexpr ItemMenu ITEM_MENU_REFRESH = ViewportEnums::ITEM_MENU_REFRESH;
	static constexpr ItemMenu ITEM_MENU_NEW_FOLDER = ViewportEnums::ITEM_MENU_NEW_FOLDER;
	static constexpr ItemMenu ITEM_MENU_SHOW_IN_EXPLORER = ViewportEnums::ITEM_MENU_SHOW_IN_EXPLORER;
	static constexpr ItemMenu ITEM_MENU_SHOW_BUNDLE_CONTENT = ViewportEnums::ITEM_MENU_SHOW_BUNDLE_CONTENT;
	static constexpr ItemMenu ITEM_MENU_GO_UP = ViewportEnums::ITEM_MENU_GO_UP;
	static constexpr ItemMenu ITEM_MENU_TOGGLE_HIDDEN = ViewportEnums::ITEM_MENU_TOGGLE_HIDDEN;
	static constexpr ItemMenu ITEM_MENU_FIND = ViewportEnums::ITEM_MENU_FIND;
	static constexpr ItemMenu ITEM_MENU_FOCUS_PATH = ViewportEnums::ITEM_MENU_FOCUS_PATH;

	using Customization = ViewportEnums::Customization;
	static constexpr Customization CUSTOMIZATION_HIDDEN_FILES = ViewportEnums::CUSTOMIZATION_HIDDEN_FILES;
	static constexpr Customization CUSTOMIZATION_CREATE_FOLDER = ViewportEnums::CUSTOMIZATION_CREATE_FOLDER;
	static constexpr Customization CUSTOMIZATION_FILE_FILTER = ViewportEnums::CUSTOMIZATION_FILE_FILTER;
	static constexpr Customization CUSTOMIZATION_FILE_SORT = ViewportEnums::CUSTOMIZATION_FILE_SORT;
	static constexpr Customization CUSTOMIZATION_FAVORITES = ViewportEnums::CUSTOMIZATION_FAVORITES;
	static constexpr Customization CUSTOMIZATION_RECENT = ViewportEnums::CUSTOMIZATION_RECENT;
	static constexpr Customization CUSTOMIZATION_LAYOUT = ViewportEnums::CUSTOMIZATION_LAYOUT;
	static constexpr Customization CUSTOMIZATION_OVERWRITE_WARNING = ViewportEnums::CUSTOMIZATION_OVERWRITE_WARNING;
	static constexpr Customization CUSTOMIZATION_DELETE = ViewportEnums::CUSTOMIZATION_DELETE;
	static constexpr Customization CUSTOMIZATION_MAX = ViewportEnums::CUSTOMIZATION_MAX;

	typedef void (*RegisterFunc)(Viewport*);
	inline static RegisterFunc register_func = nullptr;
	inline static RegisterFunc unregister_func = nullptr;

	using SubWindow = ViewportState::SubWindow;
	using Item = PopupMenuItem;
	using Option = Pair<String, Pair<Vector<String>, int>>;

	enum
	{
		NOTIFICATION_VISIBILITY_CHANGED = 30,
		NOTIFICATION_POST_POPUP = 31,
		NOTIFICATION_THEME_CHANGED = 32
	};

private:
	friend class Texture2D;
	friend struct ViewportTextureSceneOps;
	friend class Control;
	friend class CanvasLayer;
	friend class AudioListener2D;
	friend class Camera2D;
	friend class OptionButton;
	friend class MenuButton;
#ifndef _3D_DISABLED
	friend class AudioListener3D;
	friend class Camera3D;
#endif

	ViewportKind vp_kind = VIEWPORT_WINDOW;
	ViewportState vp;
	mutable SubViewportState* sub_vp_state = nullptr;
	mutable WindowState* win_state = nullptr;
	mutable PopupState* popup_state = nullptr;
	mutable void* popup_menu_state = nullptr;
	mutable void* dialog_state = nullptr;
	mutable void* file_dialog_state = nullptr;

	SubViewportState* _ensure_sub_vp_state() const;
	WindowState* _ensure_window_state() const;
	PopupState* _ensure_popup_state() const;
public:
	void* _ensure_popup_menu_state_raw() const;
	void* _ensure_dialog_state_raw() const;
	void* _ensure_file_dialog_state_raw() const;
private:

	void _init_window_kind();

	static Window* focused_window;
	static int root_layout_direction;
	static HashMap<NativeMenu::SystemMenus, PopupMenu*> system_menus;
	inline static bool default_show_hidden_files = false;
	static inline DisplayMode default_display_mode = DISPLAY_THUMBNAILS;
	inline static LocalVector<String> global_favorites;
	inline static LocalVector<String> global_recents;

	// Viewport internal helpers
	void _update_audio_listener_2d();
	static void _propagate_drag_notification(Node* p_node, int p_what);
	void _update_global_transform();
	void _update_viewport_path();
	bool _can_hide_focus_state();
	void _on_settings_changed();
	void _refresh_texture_filter_cache() const;
	void _refresh_texture_repeat_cache() const;

	void _gui_call_input(Control* p_control, const InputEvent& p_input);
	void _gui_call_notification(Control* p_control, int p_what);
	void _gui_sort_roots();
	Control* _gui_find_control_at_pos(
		CanvasItem* p_node, const Point2& p_global, const Transform2D& p_xform);
	void _gui_input_event(InputEvent p_event);
	void _perform_drop(Control* p_control = nullptr);
	void _gui_cleanup_internal_state(InputEvent p_event);
	void _push_shortcut_input_internal(const InputEvent& p_event);
	void _push_unhandled_input_internal(const InputEvent& p_event);
	InputEvent _make_input_local(const InputEvent& ev);
	List<Control*>::Element* _gui_add_root_control(Control* p_control);
	void _gui_remove_root_control(List<Control*>::Element* RI);
	String _gui_get_tooltip(
		Control* p_control, const Vector2& p_pos, Control** r_tooltip_owner = nullptr);
	void _gui_cancel_tooltip();
	void _gui_show_tooltip();
	void _gui_show_tooltip_at(const Point2i& p_pos);
	void _gui_remove_control(Control* p_control);
	void _gui_hide_control(Control* p_control);
	void _gui_update_mouse_over();
	void _gui_force_drag_start();
	void _gui_force_drag_cancel();
	void _gui_set_drag_preview(Control* p_base, Control* p_control);
	Control* _gui_get_drag_preview();
	void _gui_remove_focus_for_window(Node* p_window);
	void _gui_unfocus_control(Control* p_control);
	bool _gui_control_has_focus(const Control* p_control, bool p_ignore_hidden_focus = false);
	void _gui_control_grab_focus(Control* p_control, bool p_hide_focus = false);
	void _gui_grab_click_focus(Control* p_control);
	void _post_gui_grab_click_focus();
	void _gui_accept_event();
	bool _gui_drop(Control* p_at_control, Point2 p_at_pos, bool p_just_check);

	void _canvas_layer_add(CanvasLayer* p_canvas_layer);
	void _canvas_layer_remove(CanvasLayer* p_canvas_layer);
	void _drop_mouse_over(Control* p_until_control = nullptr);
	void _drop_mouse_focus();
	void _drop_physics_mouseover(bool p_paused_only = false);
	void _update_canvas_items(Node* p_node);

	void _sub_window_update_order();
	void _sub_window_register(Window* p_window);
	void _sub_window_update(Window* p_window);
	void _sub_window_grab_focus(Window* p_window);
	void _sub_window_remove(Window* p_window);
	int _sub_window_find(Window* p_window) const;
	bool _sub_windows_forward_input(const InputEvent& p_event);
	SubWindowResize _sub_window_get_resize_margin(Window* p_subwindow, const Point2& p_point);

	void _update_mouse_over(const InputEvent& p_mm);
	void _update_mouse_over(Vector2 p_pos);
	void _mouse_leave_viewport();
	bool _can_consume_input_events() const;

	void _process_dirty_canvas_parent_orders();
	void _propagate_world_2d_changed(Node* p_node);
	void _window_start_drag(Window* p_window);
	void _window_start_resize(SubWindowResize p_edge, Window* p_window);

	void _audio_listener_2d_set(Node* p_audio_listener);
	void _audio_listener_2d_remove(Node* p_audio_listener);
	void _camera_2d_set(Node* p_camera_2d);
#ifndef PHYSICS_2D_DISABLED
	void _cleanup_mouseover_colliders(
		bool p_clean_all_frames, bool p_paused_only, uint64_t p_frame_reference = 0);
#endif

#ifndef _3D_DISABLED
	void _update_audio_listener_3d();
	void _listener_transform_3d_changed_notify();
	void _audio_listener_3d_set(Node* p_listener);
	bool _audio_listener_3d_add(Node* p_listener);
	void _audio_listener_3d_remove(Node* p_listener);
	void _audio_listener_3d_make_next_current(Node* p_exclude);
#ifndef PHYSICS_3D_DISABLED
#endif
	void _camera_3d_transform_changed_notify();
	void _camera_3d_set(Node* p_camera);
	bool _camera_3d_add(Node* p_camera);
	void _camera_3d_remove(Node* p_camera);
	void _camera_3d_make_next_current(Node* p_exclude);
	void _own_world_3d_changed();
	void _propagate_enter_world_3d(Node* p_node);
	void _propagate_exit_world_3d(Node* p_node);
#endif

	// SubViewport internal helpers
	void _internal_set_size(const Size2i& p_size, const int p_view_count = 1, bool p_force = false);

	// Window internal helpers
	void _update_viewport_for_hdr_output();
	void _update_child_controls();
	void _update_embedded_window();
	void _make_window();
	void _clear_window();
	void _update_from_window();
	void _accessibility_notify_enter(Node* p_node);
	void _accessibility_notify_exit(Node* p_node);
	void _accessibility_activate();
	void _accessibility_deactivate();
	bool _try_parent_dialog(Node* p_from_node);
	Size2i _clamp_limit_size(const Size2i& p_limit_size);
	Size2i _clamp_window_size(const Size2i& p_size);
	void _validate_limit_size();
	void _update_viewport_size();
	void _update_window_size();
	void _propagate_window_notification(Node* p_node, int p_notification);
	void _update_window_callbacks();
	void _clear_transient();
	void _make_transient();
	void _set_transient_exclusive_child(bool p_clear_invalid = false);
	void _theme_changed();
	void _notify_theme_override_changed();
	void _invalidate_theme_cache();
	void _settings_changed();
	void _window_input(const InputEvent& p_ev);
	void _window_input_text(const String& p_text, bool p_emit_signal = false);
	void _window_drop_files(const Vector<String>& p_files);
	void _rect_changed_callback(const Rect2i& p_callback);
	void _event_callback(DisplayServerEnums::WindowEvent p_event);
	void _update_displayed_title();

	// Popup & PopupMenu internal helpers
	void _update_shadow_offsets() const;
	void _popup_update_child_rects() const;
	void _close_pressed();
	String _get_accel_text(const PopupMenuItem& p_item) const;
	int _get_mouse_over(const Point2& p_over) const;
	void _mouse_over_update(const Point2& p_over);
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
	void _ref_shortcut(Ref<Shortcut> p_sc);
	void _unref_shortcut(Ref<Shortcut> p_sc);
	void _shortcut_changed();
	void _draw_items();
	void _update_search_bar_visibility();
	void _items_focus_entered();
	void _search_bar_text_changed(const String& p_new_text);
	void _search_bar_focus_entered();
	void _filter_items(const String& p_query);
	void _menu_changed();
	void _input_from_window_internal(const InputEvent& p_event);
	bool _set_item_accelerator(int p_index, const InputEvent& p_ie);
	void _set_item_checkable_type(int p_index, int p_checkable_type);
	int _get_item_checkable_type(int p_index) const;
	void _native_popup(const Rect2i& p_rect);
	String _atr(int p_idx, const String& p_text) const;
	void _submenu_hidden();

	// Dialog & FileDialog internal helpers
	void _text_submitted(const String& p_text);
	void _ok_pressed();
	void _dialog_cancel_pressed();
	void _dialog_update_child_rects();
	void _file_dialog_cancel_pressed();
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
	bool _can_use_native_popup() const;
	bool _should_use_native_popup() const;
	void _item_menu_id_pressed(int p_option);
	void _dir_contents_changed() {}
	bool _should_hide_file(const String& p_file) const { (void)p_file; return false; }
	Color _get_folder_color(const String& p_path) const;
	Vector2i _get_list_mode_icon_size() const;
	void _clear_changed_status();

protected:
	bool _set_size(const Size2i& p_size, const int p_view_count, const Size2& p_size_2d_override,
		bool p_allocated);
	void _check_xr_size();
	Size2i _get_size() const;
	Size2 _get_size_2d_override() const;
	int _get_view_count() const;
	bool _is_size_allocated() const;

	void _popup_base(const Rect2i& p_screen_rect = Rect2i());
	void _window_popup_base(const Rect2i& p_screen_rect = Rect2i());
	void _pre_popup(const Size2i& p_size);
	Rect2i _popup_adjust_rect() const;
	void _post_popup();
	void _update_theme_item_cache();
	void _input_from_window(const InputEvent& p_event);
	String _get_accessibility_name() const;
	bool _property_can_revert(const String& p_name) const;

	void _notification(int p_what);
	void _window_notification(int p_what);
	VOLTAIRE_NOTIFICATION(Viewport, Node)

	virtual void add_child_notify(Node* p_child) override;
	virtual void remove_child_notify(Node* p_child) override;

#if !defined(PHYSICS_2D_DISABLED) || !defined(PHYSICS_3D_DISABLED)
	void _process_picking();
#endif


public:
	ViewportKind get_viewport_kind() const { return vp_kind; }

	// ---- Base Viewport API ----
	void canvas_parent_mark_dirty(Node* p_node);
	void canvas_item_top_level_changed();
	uint64_t get_processed_events_count() const { return vp.event_count; }
	void cancel_tooltip();
	void show_tooltip(Control* p_control);
	void update_canvas_items();
	Rect2 get_visible_rect() const;
	RID get_viewport_rid() const;

	void set_world_2d(const Ref<World2D>& p_world_2d);
	Ref<World2D> get_world_2d() const;
	Ref<World2D> find_world_2d() const;

	void set_canvas_transform(const Transform2D& p_transform);
	Transform2D get_canvas_transform() const;
	void set_global_canvas_transform(const Transform2D& p_transform);
	Transform2D get_global_canvas_transform() const;
	Transform2D get_stretch_transform() const;
	Transform2D get_final_transform() const;

	void gui_set_root_order_dirty();
	void set_transparent_background(bool p_enable);
	bool has_transparent_background() const;
	void set_use_hdr_2d(bool p_enable);
	bool is_using_hdr_2d() const;
	Ref<ViewportTexture> get_texture() const;

	void set_positional_shadow_atlas_size(int p_size);
	int get_positional_shadow_atlas_size() const;
	void set_positional_shadow_atlas_16_bits(bool p_16_bits);
	bool get_positional_shadow_atlas_16_bits() const;
	void set_positional_shadow_atlas_quadrant_subdiv(
		int p_quadrant, PositionalShadowAtlasQuadrantSubdiv p_subdiv);
	PositionalShadowAtlasQuadrantSubdiv get_positional_shadow_atlas_quadrant_subdiv(
		int p_quadrant) const;

	void set_msaa_2d(MSAA p_msaa);
	MSAA get_msaa_2d() const;
	void set_msaa_3d(MSAA p_msaa);
	MSAA get_msaa_3d() const;
	void set_screen_space_aa(ScreenSpaceAA p_screen_space_aa);
	ScreenSpaceAA get_screen_space_aa() const;
	void set_use_taa(bool p_use_taa);
	bool is_using_taa() const;

	void set_use_oversampling(bool p_oversampling);
	bool is_using_oversampling() const;
	void set_oversampling_override(float p_oversampling);
	float get_oversampling_override() const;
	float get_oversampling() const { return vp.font_oversampling; }

	void set_scaling_3d_mode(Scaling3DMode p_scaling_3d_mode);
	Scaling3DMode get_scaling_3d_mode() const;
	void set_scaling_3d_scale(float p_scaling_3d_scale);
	float get_scaling_3d_scale() const;
	void set_fsr_sharpness(float p_fsr_sharpness);
	float get_fsr_sharpness() const;
	void set_texture_mipmap_bias(float p_texture_mipmap_bias);
	float get_texture_mipmap_bias() const;
	void set_anisotropic_filtering_level(AnisotropicFiltering p_anisotropic_filtering_level);
	AnisotropicFiltering get_anisotropic_filtering_level() const;
	void set_use_debanding(bool p_use_debanding);
	bool is_using_debanding() const;
	void set_mesh_lod_threshold(float p_pixels);
	float get_mesh_lod_threshold() const;
	void set_use_occlusion_culling(bool p_us_occlusion_culling);
	bool is_using_occlusion_culling() const;

	Vector2 get_camera_coords(const Vector2& p_viewport_coords) const;
	Vector2 get_camera_rect_size() const;

	void _push_text_input(const String& p_text, bool p_emit_text_changed_signal = false);
	void push_text_input(const String& p_text);
	void push_input(const InputEvent& p_event, bool p_local_coords = false);
#ifndef DISABLE_DEPRECATED
	void push_unhandled_input(const InputEvent& p_event, bool p_local_coords = false);
#endif
	void notify_mouse_entered();
	void notify_mouse_exited();

	void set_disable_input(bool p_disable);
	bool is_input_disabled() const;
	void set_disable_input_override(bool p_disable);

	Vector2 get_mouse_position() const;
	void warp_mouse(const Vector2& p_position);
	Point2 wrap_mouse_in_rect(const Vector2& p_relative, const Rect2& p_rect);
	void update_mouse_cursor_state();

#if !defined(PHYSICS_2D_DISABLED) || !defined(PHYSICS_3D_DISABLED)
	void set_physics_object_picking(bool p_enable);
	bool get_physics_object_picking();
	void set_physics_object_picking_sort(bool p_enable);
	bool get_physics_object_picking_sort();
	void set_physics_object_picking_first_only(bool p_enable);
	bool get_physics_object_picking_first_only();
#endif

	String gui_get_drag_description() const;
	void gui_set_drag_description(const String& p_description);
	void gui_reset_canvas_sort_index();
	int gui_get_canvas_sort_index();
	void gui_release_focus();
	Control* gui_get_focus_owner() const;
	Control* gui_get_hovered_control() const;
	Window* get_focused_subwindow() const { return vp.gui_subwindow_focused; }

	PackedStringArray get_configuration_warnings() const override;

	void set_debug_draw(DebugDraw p_debug_draw);
	DebugDraw get_debug_draw() const;
	int get_render_info(RenderInfoType p_type, RenderInfo p_info);

	void set_snap_controls_to_pixels(bool p_enable);
	bool is_snap_controls_to_pixels_enabled() const;
	void set_snap_2d_transforms_to_pixel(bool p_enable);
	bool is_snap_2d_transforms_to_pixel_enabled() const;
	void set_snap_2d_vertices_to_pixel(bool p_enable);
	bool is_snap_2d_vertices_to_pixel_enabled() const;

	void set_input_as_handled();
	bool is_input_handled() const;
	void set_handle_input_locally(bool p_enable);
	bool is_handling_input_locally() const;
	void set_propagate_shortcuts_to_parent(bool p_enable);
	bool gui_shortcut_use_focus_owner() const;

	bool gui_is_dragging() const;
	bool gui_is_drag_successful() const;
	void gui_cancel_drag();
	void gui_perform_drop_at(const Point2& p_pos, Control* p_control = nullptr);
	Control* gui_find_control(const Point2& p_global);

	void set_sdf_oversize(SDFOversize p_sdf_oversize);
	SDFOversize get_sdf_oversize() const;
	void set_sdf_scale(SDFScale p_sdf_scale);
	SDFScale get_sdf_scale() const;

	void set_default_canvas_item_texture_filter(DefaultCanvasItemTextureFilter p_filter);
	DefaultCanvasItemTextureFilter get_default_canvas_item_texture_filter() const;
	void _update_texture_filter_changed(bool p_propagate);

	void set_default_canvas_item_texture_repeat(DefaultCanvasItemTextureRepeat p_repeat);
	DefaultCanvasItemTextureRepeat get_default_canvas_item_texture_repeat() const;
	void _update_texture_repeat_changed(bool p_propagate);

	void set_vrs_mode(VRSMode p_vrs_mode);
	VRSMode get_vrs_mode() const;
	void set_vrs_update_mode(VRSUpdateMode p_vrs_update_mode);
	VRSUpdateMode get_vrs_update_mode() const;
	void set_vrs_texture(Ref<Texture2D> p_texture);
	Ref<Texture2D> get_vrs_texture() const;

	DisplayServerEnums::WindowID get_window_id() const;

	void set_embedding_subwindows(bool p_embed);
	bool is_embedding_subwindows() const;
	void subwindow_set_popup_safe_rect(Window* p_window, const Rect2i& p_rect);
	Rect2i subwindow_get_popup_safe_rect(Window* p_window) const;

	void set_drag_threshold(int p_threshold);
	int get_drag_threshold() const;

	Viewport* get_parent_viewport() const;
	Window* get_base_window();

	void set_canvas_cull_mask(uint32_t p_layers);
	uint32_t get_canvas_cull_mask() const;
	void set_canvas_cull_mask_bit(uint32_t p_layer, bool p_enable);
	bool get_canvas_cull_mask_bit(uint32_t p_layer) const;

#ifdef TOOLS_ENABLED
	bool is_visible_subviewport() const;
#endif

	bool is_size_2d_override_stretch_enabled() const;
	Transform2D get_screen_transform() const;
	Transform2D get_screen_transform_internal(bool p_absolute_position = false) const;
	Transform2D get_popup_base_transform_native() const;
	Transform2D get_popup_base_transform() const;
	Viewport* get_section_root_viewport() const;
	bool is_attached_in_viewport() const;
	bool is_sub_viewport() const { return vp_kind == VIEWPORT_SUB_VIEWPORT; }

#if DEBUG_ENABLED
	void enable_camera_2d_override(bool p_enable);
	bool is_camera_2d_override_enabled() const;
	Node* get_overridden_camera_2d() const;
	Node* get_override_camera_2d() const;
#endif

	Node* get_audio_listener_2d() const;
	void set_as_audio_listener_2d(bool p_enable);
	bool is_audio_listener_2d() const;
	Node* get_camera_2d() const;
	void assign_next_enabled_camera_2d(const String& p_camera_group);

#ifndef _3D_DISABLED
	Node* get_audio_listener_3d() const;
	void set_as_audio_listener_3d(bool p_enable);
	bool is_audio_listener_3d() const;
	Node* get_camera_3d() const;
#if DEBUG_ENABLED
	void enable_camera_3d_override(bool p_enable);
	bool is_camera_3d_override_enabled() const;
	Node* get_overridden_camera_3d() const;
	Node* get_override_camera_3d() const;
#endif
	void set_disable_3d(bool p_disable);
	bool is_3d_disabled() const;
	void set_world_3d(const Ref<World3D>& p_world_3d);
	Ref<World3D> get_world_3d() const;
	Ref<World3D> find_world_3d() const;
	void set_use_own_world_3d(bool p_use_own_world_3d);
	bool is_using_own_world_3d() const;
#ifndef XR_DISABLED
	void set_use_xr(bool p_use_xr);
	bool is_using_xr() const;
#ifndef DISABLE_DEPRECATED
	bool _is_using_xr_115799();
#endif
#endif
#endif

	// ---- SubViewport API ----
	void set_size_force(const Size2i& p_size);
	void set_view_count(const int p_view_count);
	int get_view_count() const;
	void set_size_2d_override(const Size2i& p_size);
	Size2i get_size_2d_override() const;
	void set_size_2d_override_stretch(bool p_enable);
	void set_update_mode(UpdateMode p_mode);
	UpdateMode get_update_mode() const;
	void set_clear_mode(ClearMode p_mode);
	ClearMode get_clear_mode() const;

	// ---- Window API ----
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
#endif

	void set_visible(bool p_visible);
	void _window_set_visible(bool p_visible);
	bool is_visible() const;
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

	Window* get_exclusive_child() const { return _ensure_window_state()->exclusive_child; }
	const HashSet<Window*>& get_transient_children() const { return _ensure_window_state()->transient_children; }
	Window* get_parent_visible_window() const;
	Window* get_non_popup_window() const;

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

	void set_layout_direction(LayoutDirection p_direction);
	LayoutDirection get_layout_direction() const;
	bool is_layout_rtl() const;

#ifndef DISABLE_DEPRECATED
	void set_use_font_oversampling(bool p_oversampling);
	bool is_using_font_oversampling() const;
	void set_auto_translate(bool p_enable);
	bool is_auto_translating() const;
#endif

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

	Ref<Texture2D> get_theme_icon(const String& p_name, const String& p_theme_type = String()) const;
	Ref<StyleBox> get_theme_stylebox(const String& p_name, const String& p_theme_type = String()) const;
	Ref<Font> get_theme_font(const String& p_name, const String& p_theme_type = String()) const;
	int get_theme_font_size(const String& p_name, const String& p_theme_type = String()) const;
	Color get_theme_color(const String& p_name, const String& p_theme_type = String()) const;
	int get_theme_constant(const String& p_name, const String& p_theme_type = String()) const;
#ifdef TOOLS_ENABLED
	Ref<Texture2D> get_editor_theme_icon(const String& p_name) const;
#endif

	bool has_theme_icon_override(const String& p_name) const;
	bool has_theme_stylebox_override(const String& p_name) const;
	bool has_theme_font_override(const String& p_name) const;
	bool has_theme_font_size_override(const String& p_name) const;
	bool has_theme_color_override(const String& p_name) const;
	bool has_theme_constant_override(const String& p_name) const;

	bool has_theme_icon(const String& p_name, const String& p_theme_type = String()) const;
	bool has_theme_stylebox(const String& p_name, const String& p_theme_type = String()) const;
	bool has_theme_font(const String& p_name, const String& p_theme_type = String()) const;
	bool has_theme_font_size(const String& p_name, const String& p_theme_type = String()) const;
	bool has_theme_color(const String& p_name, const String& p_theme_type = String()) const;
	bool has_theme_constant(const String& p_name, const String& p_theme_type = String()) const;

	float get_theme_default_base_scale() const;
	Ref<Font> get_theme_default_font() const;
	int get_theme_default_font_size() const;

	Rect2i get_parent_rect() const;
	static Window* get_focused_window() { return focused_window; }
	Size2 _get_contents_minimum_size() const;

	// ---- Popup & PopupMenu API ----
	HideReason get_hide_reason() const;
	void _parent_focused();

	void set_panel_enabled(bool p_enabled);
	bool is_panel_enabled() const { return _ensure_popup_state()->is_panel; }
	Panel* get_panel() const { return _ensure_popup_state()->panel; }
	void set_close_on_accept(bool p_enable) { _ensure_popup_state()->close_on_accept = p_enable; }
	bool is_closing_on_accept() const { return _ensure_popup_state()->close_on_accept; }

	RID bind_global_menu();
	void unbind_global_menu();
	bool is_system_menu() const;
	void set_system_menu(NativeMenu::SystemMenus p_system_menu_id);
	NativeMenu::SystemMenus get_system_menu() const;

	void add_item(const String& p_label, int p_id = -1, Key p_accel = Key::NONE);
	void add_icon_item(const Ref<Texture2D>& p_icon, const String& p_label, int p_id = -1, Key p_accel = Key::NONE);
	void add_check_item(const String& p_label, int p_id = -1, Key p_accel = Key::NONE);
	void add_icon_check_item(const Ref<Texture2D>& p_icon, const String& p_label, int p_id = -1, Key p_accel = Key::NONE);
	void add_radio_check_item(const String& p_label, int p_id = -1, Key p_accel = Key::NONE);
	void add_icon_radio_check_item(const Ref<Texture2D>& p_icon, const String& p_label, int p_id = -1, Key p_accel = Key::NONE);
	void add_multistate_item(const String& p_label, int p_max_states, int p_default_state = 0, int p_id = -1, Key p_accel = Key::NONE);

	void add_shortcut(const Ref<Shortcut>& p_shortcut, int p_id = -1, bool p_global = false, bool p_allow_echo = false);
	void add_icon_shortcut(const Ref<Texture2D>& p_icon, const Ref<Shortcut>& p_shortcut, int p_id = -1, bool p_global = false, bool p_allow_echo = false);
	void add_check_shortcut(const Ref<Shortcut>& p_shortcut, int p_id = -1, bool p_global = false);
	void add_icon_check_shortcut(const Ref<Texture2D>& p_icon, const Ref<Shortcut>& p_shortcut, int p_id = -1, bool p_global = false);
	void add_radio_check_shortcut(const Ref<Shortcut>& p_shortcut, int p_id = -1, bool p_global = false);
	void add_icon_radio_check_shortcut(const Ref<Texture2D>& p_icon, const Ref<Shortcut>& p_shortcut, int p_id = -1, bool p_global = false);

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

	// ---- Dialog & FileDialog API ----
	Label* get_label();
	Button* get_ok_button();
	Button* get_cancel_button();
	void set_cancel_button_enabled(bool p_enabled);
	bool is_cancel_button_enabled() const;
	void set_cancel_button_text(String p_cancel_button_text);
	String get_cancel_button_text() const;
	static void set_swap_cancel_ok(bool p_swap);
	void set_hide_on_ok(bool p_hide);
	bool get_hide_on_ok() const;
	void set_close_on_escape(bool p_enable);
	bool get_close_on_escape() const;
	void set_text(String p_text);
	String get_text() const;
	void set_autowrap(bool p_autowrap);
	bool has_autowrap() const;
	void set_ok_button_text(String p_ok_button_text);
	String get_ok_button_text() const;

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

	Control* get_vbox();

	void set_access(Access p_access);
	Access get_access() const;
	bool is_showing_hidden_files() const;
	void set_show_filename_filter(bool p_show);
	bool get_show_filename_filter() const;
	static void set_default_show_hidden_files(bool p_show);
	static void set_default_display_mode(DisplayMode p_mode);
	void invalidate();
	void deselect_all();

	Viewport(ViewportKind p_kind = VIEWPORT_WINDOW);
	Viewport(ViewportKind p_kind, bool p_flag);
	~Viewport();
};

inline Viewport* node_as_viewport(Node* p_node) { return (p_node && (p_node->node_type_flags & Node::NODE_FLAG_VIEWPORT)) ? static_cast<Viewport*>(p_node) : nullptr; }
inline const Viewport* node_as_viewport(const Node* p_node) { return (p_node && (p_node->node_type_flags & Node::NODE_FLAG_VIEWPORT)) ? static_cast<const Viewport*>(p_node) : nullptr; }



#ifndef PHYSICS_2D_DISABLED

#endif // PHYSICS_2D_DISABLED
class Viewport;

inline Window* node_as_window(Node* p_node) { return (p_node && (p_node->node_type_flags & Node::NODE_FLAG_WINDOW)) ? static_cast<Window*>(p_node) : nullptr; }
inline const Window* node_as_window(const Node* p_node) { return (p_node && (p_node->node_type_flags & Node::NODE_FLAG_WINDOW)) ? static_cast<const Window*>(p_node) : nullptr; }



#endif // SCENE_MAIN_SCENE_NODE_CORE_HH
