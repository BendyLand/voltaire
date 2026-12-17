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

class Tweener;
class Viewport;
class SkeletonModifier3D;
using PhysicalBoneSimulator3D = SkeletonModifier3D;
using Window = Viewport;
using SubViewport = Viewport;
using Popup = Viewport;
using PopupPanel = Viewport;
using PopupMenu = Viewport;
using AcceptDialog = Viewport;
using ConfirmationDialog = Viewport;
using FileDialog = Viewport;
class Node2D;
class Node3D;
class Camera2D;
class Camera3D;
class WorldEnvironment;
class AudioListener2D;
class AudioListener3D;

class Node;
class StyleBox;
class Texture2D;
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
class SceneTree;
class PhysicsDirectSpaceState3D;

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
class Font;
class Material;
class Mesh;
class MultiMesh;
class MultiplayerAPI;
class Node2D;
class NodePath;
class Resource;
class SceneState;
class SceneTree;
class StyleBox;
class Tween;
class Tweener;
class Viewport;
class SkeletonModifier3D;
using PhysicalBoneSimulator3D = SkeletonModifier3D;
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
	};
	uint32_t node_type_flags = 0;
	bool has_node_flag(uint32_t p_flag) const { return (node_type_flags & p_flag) != 0; }

	using ReadyCallback = void (*)(Node* p_node, void* p_user_data);
	using ProcessCallback = void (*)(Node* p_node, double p_delta, void* p_user_data);
	using InputCallback = void (*)(Node* p_node, const InputEvent& p_event, void* p_user_data);
	using DrawCallback = void (*)(Node*);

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

#ifndef DISABLE_DEPRECATED
	void _draw_string_bind_compat_104872(const Ref<Font>& p_font, const Point2& p_pos,
		const String& p_text, HorizontalAlignment p_alignment = HORIZONTAL_ALIGNMENT_LEFT,
		float p_width = -1, int p_font_size = DEFAULT_FONT_SIZE,
		const Color& p_modulate = Color(1.0, 1.0, 1.0),
		uint32_t p_jst_flags = TextServer::JUSTIFICATION_KASHIDA |
							   TextServer::JUSTIFICATION_WORD_BOUND,
		TextServer::Direction p_direction = TextServer::DIRECTION_AUTO,
		TextServer::Orientation p_orientation = TextServer::ORIENTATION_HORIZONTAL) const;
	void _draw_multiline_string_bind_compat_104872(const Ref<Font>& p_font, const Point2& p_pos,
		const String& p_text, HorizontalAlignment p_alignment = HORIZONTAL_ALIGNMENT_LEFT,
		float p_width = -1, int p_font_size = DEFAULT_FONT_SIZE, int p_max_lines = -1,
		const Color& p_modulate = Color(1.0, 1.0, 1.0),
		uint32_t p_brk_flags = TextServer::BREAK_MANDATORY | TextServer::BREAK_WORD_BOUND,
		uint32_t p_jst_flags = TextServer::JUSTIFICATION_KASHIDA |
							   TextServer::JUSTIFICATION_WORD_BOUND,
		TextServer::Direction p_direction = TextServer::DIRECTION_AUTO,
		TextServer::Orientation p_orientation = TextServer::ORIENTATION_HORIZONTAL) const;
	void _draw_string_outline_bind_compat_104872(const Ref<Font>& p_font, const Point2& p_pos,
		const String& p_text, HorizontalAlignment p_alignment = HORIZONTAL_ALIGNMENT_LEFT,
		float p_width = -1, int p_font_size = DEFAULT_FONT_SIZE, int p_size = 1,
		const Color& p_modulate = Color(1.0, 1.0, 1.0),
		uint32_t p_jst_flags = TextServer::JUSTIFICATION_KASHIDA |
							   TextServer::JUSTIFICATION_WORD_BOUND,
		TextServer::Direction p_direction = TextServer::DIRECTION_AUTO,
		TextServer::Orientation p_orientation = TextServer::ORIENTATION_HORIZONTAL) const;
	void _draw_multiline_string_outline_bind_compat_104872(const Ref<Font>& p_font,
		const Point2& p_pos, const String& p_text,
		HorizontalAlignment p_alignment = HORIZONTAL_ALIGNMENT_LEFT, float p_width = -1,
		int p_font_size = DEFAULT_FONT_SIZE, int p_max_lines = -1, int p_size = 1,
		const Color& p_modulate = Color(1.0, 1.0, 1.0),
		uint32_t p_brk_flags = TextServer::BREAK_MANDATORY | TextServer::BREAK_WORD_BOUND,
		uint32_t p_jst_flags = TextServer::JUSTIFICATION_KASHIDA |
							   TextServer::JUSTIFICATION_WORD_BOUND,
		TextServer::Direction p_direction = TextServer::DIRECTION_AUTO,
		TextServer::Orientation p_orientation = TextServer::ORIENTATION_HORIZONTAL) const;
	void _draw_char_bind_compat_104872(const Ref<Font>& p_font, const Point2& p_pos,
		const String& p_char, int p_font_size = DEFAULT_FONT_SIZE,
		const Color& p_modulate = Color(1.0, 1.0, 1.0)) const;
	void _draw_char_outline_bind_compat_104872(const Ref<Font>& p_font, const Point2& p_pos,
		const String& p_char, int p_font_size = DEFAULT_FONT_SIZE, int p_size = 1,
		const Color& p_modulate = Color(1.0, 1.0, 1.0)) const;
	void _draw_circle_bind_compat_84472(const Point2& p_pos, real_t p_radius, const Color& p_color);
	void _draw_rect_bind_compat_84523(
		const Rect2& p_rect, const Color& p_color, bool p_filled, real_t p_width);
	void _draw_dashed_line_bind_compat_84523(const Point2& p_from, const Point2& p_to,
		const Color& p_color, real_t p_width, real_t p_dash, bool p_aligned);
	void _draw_multiline_bind_compat_84523(
		const Vector<Point2>& p_points, const Color& p_color, real_t p_width);
	void _draw_multiline_colors_bind_compat_84523(
		const Vector<Point2>& p_points, const Vector<Color>& p_colors, real_t p_width);
	static void _bind_compatibility_methods();
#endif // DISABLE_DEPRECATED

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


struct AudioFrame;
class AudioStream;
class AudioStreamPlayback;
class AudioSamplePlayback;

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

class Node3D;
class Node;
struct Transform3D;

#ifdef DEV_ENABLED
// Uncomment this to verify traversal method results.
// #define GODOT_SCENE_TREE_FTI_VERIFY
#endif

namespace SceneTreeFTI
{
#ifdef _3D_DISABLED
	inline void initialize() {}
	inline void finalize() {}
	_FORCE_INLINE_ bool is_initialized() { return true; }
	inline void frame_update(Node* p_root, bool p_frame_start)
	{
		(void)p_root;
		(void)p_frame_start;
	}
	inline void tick_update() {}
	inline void set_enabled(Node* p_root, bool p_enabled)
	{
		(void)p_root;
		(void)p_enabled;
	}
	inline bool is_enabled() { return false; }
	inline void node_3d_notify_changed(Node3D& r_node, bool p_transform_changed)
	{
		(void)r_node;
		(void)p_transform_changed;
	}
	inline void node_3d_notify_delete(Node3D* p_node) { (void)p_node; }
	inline void node_3d_request_reset(Node3D* p_node) { (void)p_node; }
#else
	enum TraversalMode : unsigned
	{
		TM_DEFAULT,
		TM_LEGACY,
		TM_DEBUG,
	};

	inline constexpr uint32_t scene_tree_depth_limit = 48;
	inline LocalVector<Node3D*> tick_xform_list[2];
	inline LocalVector<Node3D*> frame_xform_list;
	inline LocalVector<Node3D*> frame_xform_list_forced;
	inline LocalVector<Node3D*> tick_property_list[2];
	inline LocalVector<Node3D*> frame_property_list;
	inline LocalVector<Node3D*> request_reset_list;
	inline LocalVector<Node3D*> dirty_node_depth_lists[scene_tree_depth_limit];
	inline uint32_t mirror = 0;
	inline bool enabled = false;
	inline bool in_frame = false;
	inline bool frame_start = true;
	inline Mutex mutex;
	inline TraversalMode traversal_mode = TM_DEFAULT;
	inline bool use_optimized_traversal_method = true;
	inline bool periodic_debug_log = false;
	inline uint32_t debug_node_count = 0;
	inline uint32_t debug_nodes_processed = 0;
	inline bool _initialized = false;

	void _update_dirty_nodes(Node* p_node, uint32_t p_current_half_frame,
		float p_interpolation_fraction, bool p_active,
		const Transform3D* p_parent_global_xform = nullptr, int p_depth = 0);
	void _update_request_resets();
	void _reset_flags(Node* p_node);
	void _reset_node3d_flags(Node3D& r_node);
	void _node_3d_notify_set_xform(Node3D& r_node);
	void _node_3d_notify_set_property(Node3D& r_node);
	void _node_add_to_frame_list(Node3D& r_node, bool p_forced);
	void _node_remove_from_frame_list(Node3D& r_node, bool p_forced);
	void _create_depth_lists();
	void _clear_depth_lists();

	void initialize();
	void finalize();
	_FORCE_INLINE_ bool is_initialized() { return _initialized; }

	inline void node_3d_notify_changed(Node3D& r_node, bool p_transform_changed)
	{
		if (!_initialized || !enabled) {
			return;
		}
		MutexLock lock(mutex);

		if (p_transform_changed) {
			_node_3d_notify_set_xform(r_node);
		}
		else {
			_node_3d_notify_set_property(r_node);
		}
	}

	void node_3d_request_reset(Node3D* p_node);
	void node_3d_notify_delete(Node3D* p_node);
	void frame_update(Node* p_root, bool p_frame_start);
	void tick_update();
	void set_enabled(Node* p_root, bool p_enabled);
	inline bool is_enabled() { return _initialized ? enabled : false; }

	inline void set_debug_next_frame()
	{
		if (_initialized) {
			periodic_debug_log = true;
		}
	}
#endif // ndef _3D_DISABLED
} // namespace SceneTreeFTI

class Mesh;
struct InputEvent;
class Material;
class MultiplayerAPI;
class Node;
class PackedScene;
class Tween;
class Tweener;
class Viewport;
class SkeletonModifier3D;
using PhysicalBoneSimulator3D = SkeletonModifier3D;

#ifndef _3D_DISABLED
class Node3D;
#endif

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

class SceneTree final
{
	static inline Mutex _thread_safe_;

public:
	typedef void (*IdleCallback)();

	using ProcessGroup = Pair<Pair<Vector<Node*>, Vector<Node*>>, Pair<FixedArray<bool, 3>, Pair<Node*, uint64_t>>>;





	struct Data
	{
		PagedAllocator<ProcessGroup, true> group_allocator;
		LocalVector<ProcessGroup*> process_groups;
		bool process_groups_dirty = true;
		LocalVector<ProcessGroup*> local_process_group_cache;
		uint64_t process_last_pass = 1;

		ProcessGroup default_process_group = {{{}, {}}, {{true, true, false}, {nullptr, 0}}};

		bool node_threading_disabled = false;

#ifndef _3D_DISABLED
		SelfList<Node3D>::List _client_physics_interpolation_list;
#endif

		Window* root = nullptr;

		double physics_process_time = 0.0;
		double process_time = 0.0;
		bool accept_quit = true;
		bool quit_on_go_back = true;

#ifdef DEBUG_ENABLED
		bool debug_collisions_hint = false;
		bool debug_paths_hint = false;
		bool debug_navigation_hint = false;
#endif
		bool paused = false;
		bool suspended = false;

		HashMap<String, SceneTreeGroup> group_map;
		bool _quit = false;

		String tree_changed_name = "tree_changed";
		String node_added_name = "node_added";
		String node_removed_name = "node_removed";
		String node_renamed_name = "node_renamed";

		int64_t current_frame = 0;
		int nodes_in_tree_count = 0;

#ifdef TOOLS_ENABLED
		Node* edited_scene_root = nullptr;
#endif

		int nodes_removed_on_group_call_lock = 0;
		HashSet<Node*> nodes_removed_on_group_call;

		uint64_t accessibility_upd_per_sec = 0;
		bool accessibility_force_update = true;
		uint64_t accessibility_last_update = 0;

		bool ugc_locked = false;

		Node* current_scene = nullptr;

		Color debug_collisions_color;
		Color debug_collision_contact_color;
		Color debug_paths_color;
		float debug_paths_width = 1.0f;
		Ref<Mesh> debug_contact_mesh;
		Ref<Material> debug_paths_material;
		Ref<Material> collision_material;
		int collision_debug_contacts = 0;

		List<Ref<SceneTreeTimer>> timers;
		List<Ref<Tween>> tweens;

		Ref<MultiplayerAPI> multiplayer;
		HashMap<NodePath, Ref<MultiplayerAPI>> custom_multiplayers;
		bool multiplayer_poll = true;

		SelfList<Node>::List xform_change_list;
		List<Node*> delete_queue;
		Node* pending_new_scene = nullptr;
	};

	static inline Data* data = nullptr;

private:
	// Static so we can get directly instead of via SceneTree::data.
	static bool _physics_interpolation_enabled;
	static bool _physics_interpolation_enabled_in_project;

	static void _flush_ugc();
	_FORCE_INLINE_ static void _update_group_order(SceneTreeGroup& g);
	static void _flush_scene_change();

	friend class Node;
	friend class Node3D;
	friend class Viewport;
#ifdef DEBUG_ENABLED
	friend class LiveEditor;
#endif

	static void tree_changed();
	static void node_added(Node* p_node);
	static void node_removed(Node* p_node);
	static void node_renamed(Node* p_node);
	static void process_timers(double p_delta, bool p_physics_frame);
	static void process_tweens(double p_delta, bool p_physics_frame);

	static SceneTreeGroup* add_to_group(const String& p_group, Node* p_node);
	static void remove_from_group(const String& p_group, Node* p_node);

	static void _process_group(ProcessGroup* p_group, bool p_physics);
	static void _process_groups_thread(uint32_t p_index, bool p_physics);
	static void _process(bool p_physics);

	static void _remove_process_group(Node* p_node);
	static void _add_process_group(Node* p_node);
	static void _remove_node_from_process_group(Node* p_node, Node* p_owner);
	static void _add_node_to_process_group(Node* p_node, Node* p_owner);

	static void _flush_delete_queue();

	enum
	{
		MAX_IDLE_CALLBACKS = 256
	};

	static IdleCallback idle_callbacks[MAX_IDLE_CALLBACKS];
	static int idle_callback_count;
	static void _call_idle_callbacks();

	static void _main_window_focus_in();
	static void _main_window_close();
	static void _main_window_go_back();

	enum CallInputType
	{
		CALL_INPUT_TYPE_INPUT,
		CALL_INPUT_TYPE_SHORTCUT_INPUT,
		CALL_INPUT_TYPE_UNHANDLED_INPUT,
		CALL_INPUT_TYPE_UNHANDLED_KEY_INPUT,
	};

	static void _call_input_pause(const String& p_group, CallInputType p_call_type,
		const InputEvent& p_input, Viewport* p_viewport);

public:
#ifndef _3D_DISABLED
	static void _client_physics_interpolation_process();
#endif
	SceneTree() = delete;

	enum
	{
		// Keep in sync with CanvasItem, Node3D, and MainLoop.
		NOTIFICATION_TRANSFORM_CHANGED = 2000,
		NOTIFICATION_OS_MEMORY_WARNING = MainLoop::NOTIFICATION_OS_MEMORY_WARNING,
		NOTIFICATION_TRANSLATION_CHANGED = MainLoop::NOTIFICATION_TRANSLATION_CHANGED,
		NOTIFICATION_WM_ABOUT = MainLoop::NOTIFICATION_WM_ABOUT,
		NOTIFICATION_CRASH = MainLoop::NOTIFICATION_CRASH,
		NOTIFICATION_OS_IME_UPDATE = MainLoop::NOTIFICATION_OS_IME_UPDATE,
		NOTIFICATION_APPLICATION_RESUMED = MainLoop::NOTIFICATION_APPLICATION_RESUMED,
		NOTIFICATION_APPLICATION_PAUSED = MainLoop::NOTIFICATION_APPLICATION_PAUSED,
		NOTIFICATION_APPLICATION_FOCUS_IN = MainLoop::NOTIFICATION_APPLICATION_FOCUS_IN,
		NOTIFICATION_APPLICATION_FOCUS_OUT = MainLoop::NOTIFICATION_APPLICATION_FOCUS_OUT,
		NOTIFICATION_TEXT_SERVER_CHANGED = MainLoop::NOTIFICATION_TEXT_SERVER_CHANGED,
		NOTIFICATION_APPLICATION_PIP_MODE_ENTERED =
			MainLoop::NOTIFICATION_APPLICATION_PIP_MODE_ENTERED,
		NOTIFICATION_APPLICATION_PIP_MODE_EXITED =
			MainLoop::NOTIFICATION_APPLICATION_PIP_MODE_EXITED,
	};

	enum GroupCallFlags
	{
		GROUP_CALL_DEFAULT = 0,
		GROUP_CALL_REVERSE = 1,
		GROUP_CALL_DEFERRED = 2,
		GROUP_CALL_UNIQUE = 4,
	};

	static void initialize();
	static void finalize();
	_FORCE_INLINE_ static bool is_initialized() { return data != nullptr; }

	static void initialize_tree();
	static void finalize_tree();
	static void notification(int p_notification);
	static void _dispatch_input_event(const InputEvent& p_event);

	static Window* get_root();

	static void notify_group_flags(
		uint32_t p_call_flags, const String& p_group, int p_notification);
	static void notify_group(const String& p_group, int p_notification);

	static void flush_transform_notifications();

	static bool is_accessibility_enabled();
	static bool is_accessibility_supported();
	static void _accessibility_force_update();
	static void _accessibility_notify_change(const Node* p_node, bool p_remove = false);
	static void _flush_accessibility_changes();
	static void _process_accessibility_changes(int p_window_id);

	static void iteration_prepare();
	static bool physics_process(double p_time);
	static void iteration_end();
	static bool process(double p_time);

	static bool is_auto_accept_quit();
	static void set_auto_accept_quit(bool p_enable);

	static bool is_quit_on_go_back();
	static void set_quit_on_go_back(bool p_enable);

	static void quit(int p_exit_code = EXIT_SUCCESS);

	_FORCE_INLINE_ static double get_physics_process_time()
	{
		return data ? data->physics_process_time : 0.0;
	}

	_FORCE_INLINE_ static double get_process_time() { return data ? data->process_time : 0.0; }

	static void set_pause(bool p_enabled);
	static bool is_paused();
	static void set_suspend(bool p_enabled);
	static bool is_suspended();

#ifdef DEBUG_ENABLED
	static void set_debug_collisions_hint(bool p_enabled);
	static bool is_debugging_collisions_hint();

	static void set_debug_paths_hint(bool p_enabled);
	static bool is_debugging_paths_hint();

	static void set_debug_navigation_hint(bool p_enabled);
	static bool is_debugging_navigation_hint();
#else
	static void set_debug_collisions_hint(bool p_enabled) { (void)p_enabled; }
	static bool is_debugging_collisions_hint() { return false; }

	static void set_debug_paths_hint(bool p_enabled) { (void)p_enabled; }
	static bool is_debugging_paths_hint() { return false; }

	static void set_debug_navigation_hint(bool p_enabled) { (void)p_enabled; }
	static bool is_debugging_navigation_hint() { return false; }
#endif

	static void set_debug_collisions_color(const Color& p_color);
	static Color get_debug_collisions_color();

	static void set_debug_collision_contact_color(const Color& p_color);
	static Color get_debug_collision_contact_color();

	static void set_debug_paths_color(const Color& p_color);
	static Color get_debug_paths_color();

	static void set_debug_paths_width(float p_width);
	static float get_debug_paths_width();

	static Ref<Material> get_debug_paths_material();
	static Ref<Material> get_debug_collision_material();
	static Ref<Mesh> get_debug_contact_mesh();

	static int get_collision_debug_contact_count()
	{
		return data ? data->collision_debug_contacts : 0;
	}

	static int64_t get_frame();

	static int get_node_count();

	static Vector<Node*> get_nodes_in_group(const String& p_group);
	static Node* get_first_node_in_group(const String& p_group);
	static bool has_group(const String& p_identifier);
	static int get_node_count_in_group(const String& p_group);

	static void set_edited_scene_root(Node* p_node);
	static Node* get_edited_scene_root();

	static void set_current_scene(Node* p_scene);
	static Node* get_current_scene();
	static Error change_scene_to_file(const String& p_path);
	static Error change_scene_to_packed(PackedScene* rp_scene);
	static Error change_scene_to_node(Node* rp_node);
	static Error reload_current_scene();
	static void unload_current_scene();

	static SceneTreeTimer* create_timer(double p_delay_sec, bool p_process_always = true,
		bool p_process_in_physics = false, bool p_ignore_time_scale = false);
	static Tween* create_tween();
	static void remove_tween(const Ref<Tween>& p_tween);

	// used by Main::start, don't use otherwise
	static void add_current_scene(Node* p_current);
	static bool is_quit_requested();
	static void clear_quit_request();
	static void clear_runtime_children();
	static int load_vscn_scene(const String& p_scene_path, Node* p_parent = nullptr);
#ifndef VOLTAIRE_GAME_MODULE
	static void set_editor_preview(bool p_enabled);
	static bool is_editor_preview();
#endif

#ifdef TOOLS_ENABLED
	static void get_argument_options(
		const String& p_function, int p_idx, List<String>* r_options);
#endif

	// network API
	static MultiplayerAPI* get_multiplayer(const NodePath& p_for_path = NodePath());
	static void set_multiplayer(
		Ref<MultiplayerAPI> p_multiplayer, const NodePath& p_root_path = NodePath());
	static void set_multiplayer_poll_enabled(bool p_enabled);
	static bool is_multiplayer_poll_enabled();

	static void add_idle_callback(IdleCallback p_callback);

	static void set_disable_node_threading(bool p_disable);

	static void set_physics_interpolation_enabled(bool p_enabled);
	static bool is_physics_interpolation_enabled() { return _physics_interpolation_enabled; }

	// Different name to disambiguate fast static versions from the user bound versions.
	static bool is_fti_enabled() { return _physics_interpolation_enabled; }
	static bool is_fti_enabled_in_project() { return _physics_interpolation_enabled_in_project; }

#ifndef _3D_DISABLED
	static void client_physics_interpolation_add_node_3d(SelfList<Node3D>* p_elem);
	static void client_physics_interpolation_remove_node_3d(SelfList<Node3D>* p_elem);
#endif
};

namespace GameModule
{
using InitFunc = void (*)(Window* p_root);
using TickFunc = void (*)(double p_delta);
using ShutdownFunc = void (*)();

bool load(const String& p_library_path);
bool try_autoload_for_project(const String& p_project_dir, const String& p_explicit_lib = String());
bool is_loaded();
void initialize_root(Window* p_root);
void frame_tick(double p_delta);
void physics_tick(double p_delta);
void unload();
bool build_project(const String& p_project_dir, const String& p_project_name = String());
} // namespace GameModule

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

	void ensure_loaded();
	void save_config();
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

	bool is_modal_open();
	void set_modal_open(bool p_open);
	bool handle_shortcut_key(const InputEvent& p_event, String* r_feedback = nullptr);
	bool handle_modal_input(const InputEvent& p_event, Point2 p_logical_mouse, Size2 p_logical_win,
		bool& r_scales_changed);
	void draw_modal(RID p_ci, const Ref<Font>& p_font, Size2 p_logical_win);
} // namespace DisplayScale

namespace LuaScripting
{
	using LogCallback = void (*)(const String&);

	void set_log_callback(LogCallback p_cb);
	bool is_available();
	String get_loaded_library_name();

	bool project_has_entry_script(const String& p_project_dir, String* r_script_path = nullptr);
	bool start_project(const String& p_project_dir, Window* p_root, bool p_is_preview);
	bool reload_project(const String& p_project_dir, Window* p_root, bool p_is_preview);
	void process_tick(double p_delta);
	void physics_tick(double p_delta);
	void stop_all();

	bool is_lua_node_script(const String& p_script_path, const String& p_script_source);
	void notify_node(Node* p_node, int p_what, double p_delta = 0.0);
	void on_node_destroyed(Node* p_node);
} // namespace LuaScripting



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
class Font;
class Material;
class Mesh;
class MultiMesh;
class StyleBox;
class World2D;


inline CanvasItem* node_as_canvas_item(Node* p_node) { return (p_node && (p_node->node_type_flags & Node::NODE_FLAG_CANVAS_ITEM)) ? p_node : nullptr; }
inline const CanvasItem* node_as_canvas_item(const Node* p_node) { return (p_node && (p_node->node_type_flags & Node::NODE_FLAG_CANVAS_ITEM)) ? p_node : nullptr; }

class Tweener;
class Viewport;
class SkeletonModifier3D;
using PhysicalBoneSimulator3D = SkeletonModifier3D;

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
class SkeletonModifier3D;
using PhysicalBoneSimulator3D = SkeletonModifier3D;

#endif // SCENE_MAIN_SCENE_NODE_CORE_HH
