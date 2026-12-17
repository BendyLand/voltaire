/**************************************************************************/
/*  scene_viewport_control_base.hh                                        */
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
#ifndef SCENE_MAIN_VIEWPORT_CONTROL_BASE_HH
#define SCENE_MAIN_VIEWPORT_CONTROL_BASE_HH

#include "scene/main/scene_node_core.hh"


class LineEdit;
class ItemList;

struct Transform2D;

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

#ifndef DISABLE_DEPRECATED
	bool _has_focus_bind_compat_110250() const;
	void _grab_focus_bind_compat_110250();
	static void _bind_compatibility_methods();
#endif // DISABLE_DEPRECATED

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

struct CollisionState2D;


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

	AudioListener2D* audio_listener_2d = nullptr;
	bool is_audio_listener_2d_enabled = false;
	RID internal_audio_listener_2d;
	Camera2D* camera_2d = nullptr;

#ifndef _3D_DISABLED
#ifndef XR_DISABLED
	bool use_xr = false;
#endif
	AudioListener3D* audio_listener_3d = nullptr;
	HashSet<AudioListener3D*> audio_listener_3d_set;
	bool is_audio_listener_3d_enabled = false;
	RID internal_audio_listener_3d;
	Camera3D* camera_3d = nullptr;
	HashSet<Camera3D*> camera_3d_set;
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

struct PopupMenuItem;
struct PopupMenuState;
struct DialogState;
struct FileDialogState;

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
	mutable PopupMenuState* popup_menu_state = nullptr;
	mutable DialogState* dialog_state = nullptr;
	mutable FileDialogState* file_dialog_state = nullptr;

	SubViewportState* _ensure_sub_vp_state() const;
	WindowState* _ensure_window_state() const;
	PopupState* _ensure_popup_state() const;
	PopupMenuState* _ensure_popup_menu_state() const;
	DialogState* _ensure_dialog_state() const;
	FileDialogState* _ensure_file_dialog_state() const;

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

	void _audio_listener_2d_set(AudioListener2D* p_audio_listener);
	void _audio_listener_2d_remove(AudioListener2D* p_audio_listener);
	void _camera_2d_set(Camera2D* p_camera_2d);
#ifndef PHYSICS_2D_DISABLED
	void _cleanup_mouseover_colliders(
		bool p_clean_all_frames, bool p_paused_only, uint64_t p_frame_reference = 0);
#endif

#ifndef _3D_DISABLED
	void _update_audio_listener_3d();
	void _listener_transform_3d_changed_notify();
	void _audio_listener_3d_set(AudioListener3D* p_listener);
	bool _audio_listener_3d_add(AudioListener3D* p_listener);
	void _audio_listener_3d_remove(AudioListener3D* p_listener);
	void _audio_listener_3d_make_next_current(AudioListener3D* p_exclude);
#ifndef PHYSICS_3D_DISABLED
	void _collision_object_3d_input_event(Node3D* p_object, Camera3D* p_camera,
		const InputEvent& p_input_event, const Vector3& p_pos, const Vector3& p_normal,
		int p_shape);
#endif
	void _camera_3d_transform_changed_notify();
	void _camera_3d_set(Camera3D* p_camera);
	bool _camera_3d_add(Camera3D* p_camera);
	void _camera_3d_remove(Camera3D* p_camera);
	void _camera_3d_make_next_current(Camera3D* p_exclude);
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

#ifndef DISABLE_DEPRECATED
	void _add_shortcut_bind_compat_36493(
		const Ref<Shortcut>& p_shortcut, int p_id = -1, bool p_global = false);
	void _add_icon_shortcut_bind_compat_36493(const Ref<Texture2D>& p_icon,
		const Ref<Shortcut>& p_shortcut, int p_id = -1, bool p_global = false);
	void _clear_bind_compat_79965();
	void _set_system_menu_root_bind_compat_87452(const String& p_special);
	String _get_system_menu_root_bind_compat_87452() const;
	void _add_filter_bind_compat_111439(const String& p_filter, const String& p_description = "");
	static void _bind_compatibility_methods();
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
	Camera2D* get_overridden_camera_2d() const;
	Camera2D* get_override_camera_2d() const;
#endif

	AudioListener2D* get_audio_listener_2d() const;
	void set_as_audio_listener_2d(bool p_enable);
	bool is_audio_listener_2d() const;
	Camera2D* get_camera_2d() const;
	void assign_next_enabled_camera_2d(const String& p_camera_group);

#ifndef _3D_DISABLED
	AudioListener3D* get_audio_listener_3d() const;
	void set_as_audio_listener_3d(bool p_enable);
	bool is_audio_listener_3d() const;
	Camera3D* get_camera_3d() const;
#if DEBUG_ENABLED
	void enable_camera_3d_override(bool p_enable);
	bool is_camera_3d_override_enabled() const;
	Camera3D* get_overridden_camera_3d() const;
	Camera3D* get_override_camera_3d() const;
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
	LineEdit* get_line_edit();
	ItemList* get_file_item_list();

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

class VisibleOnScreenNotifier2D;
class Viewport;

inline Window* node_as_window(Node* p_node) { return (p_node && (p_node->node_type_flags & Node::NODE_FLAG_WINDOW)) ? static_cast<Window*>(p_node) : nullptr; }
inline const Window* node_as_window(const Node* p_node) { return (p_node && (p_node->node_type_flags & Node::NODE_FLAG_WINDOW)) ? static_cast<const Window*>(p_node) : nullptr; }

#endif // SCENE_MAIN_VIEWPORT_CONTROL_BASE_HH
