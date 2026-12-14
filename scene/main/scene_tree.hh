/**************************************************************************/
/*  scene_tree.hh                                                         */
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
#define SCENE_TREE_H

#include "servers/display/display_server.hh"

#include <cstdlib>
#include "core/os/os.hh"
#include "core/io/ip.hh"
#include "core/io/ip.hh"
#include "core/io/ip.hh"

class Tweener;
class Node;
class SceneTree;
class PhysicsDirectSpaceState3D;

class Tween final : public RefCounted
{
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

class Tweener final : public RefCounted
{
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
	Ref<RefCounted> ref_copy; // Makes sure that RefCounted objects are not freed too early.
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
#include "core/os/os.hh"
#include <utility>




class PackedScene;
#include "core/os/memory.hh"
#include "core/string/ustring.hh"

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

class MultiplayerAPI;
class NodePath;
class Resource;
class SceneState;
class SceneTree;
class Tween;
class Viewport;
class Window;
class Node;
using SceneTreeGroup = Pair<Vector<Node*>, bool>;

SAFE_FLAG_TYPE_PUN_GUARANTEES
SAFE_NUMERIC_TYPE_PUN_GUARANTEES(uint32_t)

class Node
{
protected:
	// During group processing, these are thread-safe.
	// Outside group processing, these avoid the cost of sync by working as plain primitive types.
	union MTFlag
	{
		SafeFlag mt;
		bool st;

		MTFlag() : mt{} {}
	};

	template <typename T> union MTNumeric
	{
		SafeNumeric<T> mt;
		T st;

		MTNumeric() : mt{} {}
	};

protected:
	virtual void _notificationv(int p_what, bool p_reversed)
	{
		(void)p_reversed;
		_notification(p_what);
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

	void notification(int p_what, bool p_reversed = false)
	{
		_notificationv(p_what, p_reversed);
	}
	// N.B. Any enum stored as a bitfield should be specified as UNSIGNED to work around
	// some compilers trying to store it as signed, and requiring 1 more bit than necessary.
	enum ProcessMode : unsigned int
	{
		PROCESS_MODE_INHERIT,	  // same as parent node
		PROCESS_MODE_PAUSABLE,	  // process only if not paused
		PROCESS_MODE_WHEN_PAUSED, // process only if paused
		PROCESS_MODE_ALWAYS,	  // process always
		PROCESS_MODE_DISABLED,	  // never process
	};

	enum ProcessThreadGroup
	{
		PROCESS_THREAD_GROUP_INHERIT,
		PROCESS_THREAD_GROUP_MAIN_THREAD,
		PROCESS_THREAD_GROUP_SUB_THREAD,
	};

	enum ProcessThreadMessages
	{
		FLAG_PROCESS_THREAD_MESSAGES = 1,
		FLAG_PROCESS_THREAD_MESSAGES_PHYSICS = 2,
		FLAG_PROCESS_THREAD_MESSAGES_ALL = 3,
	};

	enum PhysicsInterpolationMode : unsigned int
	{
		PHYSICS_INTERPOLATION_MODE_INHERIT,
		PHYSICS_INTERPOLATION_MODE_ON,
		PHYSICS_INTERPOLATION_MODE_OFF,
	};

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




	// This Data struct is to avoid namespace pollution in derived classes.
	struct Data
	{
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
		InternalMode internal_mode = INTERNAL_MODE_DISABLED;
		mutable int internal_children_front_count_cache = 0;
		mutable int internal_children_back_count_cache = 0;
		mutable int external_children_count_cache = 0;
		mutable int index = -1; // relative to front, normal or back.
		int32_t depth = -1;
		int blocked = 0; // Safeguard that throws an error when attempting to modify the tree in a
						 // harmful way while being traversed.
		String name;

		String editor_description;

		Viewport* viewport = nullptr;

		mutable RID accessibility_element;

		HashMap<String, GroupData> grouped;
		List<Node*>::Element* OW = nullptr; // Owned element.
		List<Node*> owned;

		Node* process_owner = nullptr;
		ProcessThreadGroup process_thread_group = PROCESS_THREAD_GROUP_INHERIT;
		Node* process_thread_group_owner = nullptr;
		int process_thread_group_order = 0;
		uint32_t process_thread_messages = 0;
		void* process_group = nullptr; // to avoid cyclic dependency

		int multiplayer_authority = 1; // Server by default.

		// Variables used to properly sort the node when processing, ignored otherwise.
		int process_priority = 0;
		int physics_process_priority = 0;

		// Keep bitpacked values together to get better packing.
		ProcessMode process_mode : 3 = PROCESS_MODE_INHERIT;
		PhysicsInterpolationMode physics_interpolation_mode : 2 = PHYSICS_INTERPOLATION_MODE_INHERIT;
		AutoTranslateMode auto_translate_mode : 2 = AUTO_TRANSLATE_MODE_INHERIT;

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

		int32_t unique_scene_id = UNIQUE_SCENE_ID_UNASSIGNED;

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

	Data data;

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
		NOTIFICATION_UNSUSPENDED = 9004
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

	Node();
	virtual ~Node();
};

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

#include "core/io/ip.hh"
#include "core/typedefs.hh"

class PackedScene;

class SceneState : public RefCounted
{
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

#include "core/io/file_access.hh"
#include "core/io/net_socket.hh"
#include "core/io/ip.hh"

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

class VideoStreamPlayback : public Resource
{
public:
	typedef int (*AudioMixCallback)(void* p_udata, const float* p_data, int p_frames);
	struct TheoraData;

private:
	TheoraData* data = nullptr;

protected:
	AudioMixCallback mix_callback = nullptr;
	void* mix_udata = nullptr;
	mutable int _channel_count = 0; // Used only to assist with bounds checking in mix_audio.

	int mix_audio(int num_frames, PackedFloat32Array buffer = {}, int offset = 0);

public:
	VideoStreamPlayback();
	~VideoStreamPlayback();

	void stop();
	void play();

	bool is_playing() const;

	void set_paused(bool p_paused);
	bool is_paused() const;

	double get_length() const;

	double get_playback_position() const;
	void seek(double p_time);

	void set_file(const String& p_file);
	void set_audio_track(int p_idx);

	Ref<Texture2D> get_texture() const;
	void update(double p_delta);

	void set_mix_callback(AudioMixCallback p_callback, void* p_userdata);
	int get_channels() const;
	int get_mix_rate() const;
};

class VideoStream : public Resource
{
protected:
	String file;
	int audio_track = 0;

public:
	void set_file(const String& p_file);
	String get_file();

	void set_audio_track(int p_track);
	Ref<VideoStreamPlayback> instantiate_playback();

	VideoStream();
	~VideoStream();
};

#include "core/io/ip.hh"
#include "core/string/ustring.hh"

#define ANIM_MIN_LENGTH 0.001

class Animation : public Resource
{
public:
	typedef uint64_t TrackCacheID;

	static inline String PARAMETERS_BASE_PATH = "parameters/";
	static constexpr real_t DEFAULT_STEP = 1.0 / 30;

	enum TrackType : uint8_t
	{
		TYPE_VALUE,		  // Set a value in a property, can be interpolated.
		TYPE_POSITION_3D, // Position 3D track, can be compressed.
		TYPE_ROTATION_3D, // Rotation 3D track, can be compressed.
		TYPE_SCALE_3D,	  // Scale 3D track, can be compressed.
		TYPE_BLEND_SHAPE, // Blend Shape track, can be compressed.
		TYPE_METHOD,	  // Call any method on a specific node.
		TYPE_BEZIER,	  // Bezier curve.
		TYPE_AUDIO,
		TYPE_ANIMATION,
	};

	enum InterpolationType : uint8_t
	{
		INTERPOLATION_NEAREST,
		INTERPOLATION_LINEAR,
		INTERPOLATION_CUBIC,
		INTERPOLATION_LINEAR_ANGLE,
		INTERPOLATION_CUBIC_ANGLE,
	};

	enum UpdateMode : uint8_t
	{
		UPDATE_CONTINUOUS,
		UPDATE_DISCRETE,
		UPDATE_CAPTURE,
	};

	enum LoopMode : uint8_t
	{
		LOOP_NONE,
		LOOP_LINEAR,
		LOOP_PINGPONG,
	};

	// LoopedFlag is used in Animataion to "process the keys at both ends correct".
	enum LoopedFlag : uint8_t
	{
		LOOPED_FLAG_NONE,
		LOOPED_FLAG_END,
		LOOPED_FLAG_START,
	};

	enum FindMode : uint8_t
	{
		FIND_MODE_NEAREST,
		FIND_MODE_APPROX,
		FIND_MODE_EXACT,
	};

#ifdef TOOLS_ENABLED
	enum HandleMode
	{
		HANDLE_MODE_FREE,
		HANDLE_MODE_LINEAR,
		HANDLE_MODE_BALANCED,
		HANDLE_MODE_MIRRORED,
	};

	enum HandleSetMode
	{
		HANDLE_SET_MODE_NONE,
		HANDLE_SET_MODE_RESET,
		HANDLE_SET_MODE_AUTO,
	};
#endif // TOOLS_ENABLED

	template <typename T> struct TKey
	{
		real_t transition = 1.0;
		double time = 0.0; // Time in secs.
		T value;
	};


	using BezierKey = Pair<Pair<Vector2, Vector2>, Pair<real_t, int>>;

	using AudioKey = Pair<Ref<Resource>, Vector2>;

	struct Track
	{
		TrackType type = TrackType::TYPE_ANIMATION;
		InterpolationType interpolation = INTERPOLATION_LINEAR;
		UpdateMode update_mode = UPDATE_CONTINUOUS;
		bool loop_wrap = true;
		NodePath path; // Path to something.
		String concatenated_path;
		bool imported = false;
		bool enabled = true;
		bool use_blend = true;
		int32_t compressed_track = -1;

		LocalVector<TKey<Vector3>> positions;
		LocalVector<TKey<Quaternion>> rotations;
		LocalVector<TKey<Vector3>> scales;
		LocalVector<TKey<float>> blend_shapes;
		LocalVector<TKey<BezierKey>> bezier_values;
		LocalVector<TKey<AudioKey>> audio_values;
		LocalVector<TKey<String>> animation_values;

		TrackCacheID get_unique_id() const
		{
			uint64_t h = concatenated_path.hash();
			return (TrackCacheID)((h << 8) | (uint8_t)type);
		}

		Track() = default;
		explicit Track(TrackType p_type) : type(p_type) {}
		~Track() = default;
	};

private:
	const int32_t POSITION_TRACK_SIZE = 5;
	const int32_t ROTATION_TRACK_SIZE = 6;
	const int32_t SCALE_TRACK_SIZE = 5;
	const int32_t BLEND_SHAPE_TRACK_SIZE = 3;

	/* Marker */

	using MarkerKey = Pair<double, String>;

	LocalVector<MarkerKey> marker_names;  // time -> name
	HashMap<String, double> marker_times; // name -> time
	HashMap<String, Color> marker_colors; // name -> color

	LocalVector<Track*> tracks;
#ifdef TOOLS_ENABLED
	HashSet<String> folded_groups;
	bool folded_groups_dirty =
		false; // Set when changing folding state to access .cfg to store the state.
#endif		   // TOOLS_ENABLED

	template <typename T, typename V> int _insert(double p_time, T& p_keys, const V& p_value);

	int _marker_insert(double p_time, LocalVector<MarkerKey>& p_keys, const MarkerKey& p_value);
	int _marker_find(const LocalVector<MarkerKey>& p_keys, double p_time) const;

	template <typename K>
	inline int _find(const LocalVector<K>& p_keys, double p_time, bool p_backward = false,
		bool p_limit = false) const;

	_FORCE_INLINE_ Vector3 _interpolate(const Vector3& p_a, const Vector3& p_b, real_t p_c) const;
	_FORCE_INLINE_ Quaternion _interpolate(
		const Quaternion& p_a, const Quaternion& p_b, real_t p_c) const;

	_FORCE_INLINE_ Vector3 _cubic_interpolate_in_time(const Vector3& p_pre_a, const Vector3& p_a,
		const Vector3& p_b, const Vector3& p_post_b, real_t p_c, real_t p_pre_a_t, real_t p_b_t,
		real_t p_post_b_t) const;
	_FORCE_INLINE_ Quaternion _cubic_interpolate_in_time(const Quaternion& p_pre_a,
		const Quaternion& p_a, const Quaternion& p_b, const Quaternion& p_post_b, real_t p_c,
		real_t p_pre_a_t, real_t p_b_t, real_t p_post_b_t) const;
	_FORCE_INLINE_ real_t _cubic_interpolate_in_time(const real_t& p_pre_a, const real_t& p_a,
		const real_t& p_b, const real_t& p_post_b, real_t p_c, real_t p_pre_a_t, real_t p_b_t,
		real_t p_post_b_t) const;

	template <typename T>
	_FORCE_INLINE_ T _interpolate(const LocalVector<TKey<T>>& p_keys, double p_time,
		InterpolationType p_interp, bool p_loop_wrap, bool* p_ok, bool p_backward = false) const;

	template <typename T>
	_FORCE_INLINE_ void _track_get_key_indices_in_range(const LocalVector<T>& p_array,
		double from_time, double to_time, LocalVector<int>* r_indices, bool p_is_backward) const;

	double length = 1.0;
	real_t step = DEFAULT_STEP;
	LoopMode loop_mode = LOOP_NONE;
	bool capture_included = false;
	void _check_capture_included();

	enum
	{
		COMPRESSION_BLEND_SHAPE_RANGE = 8
	};

	using CompressionPage = Pair<Vector<uint8_t>, double>;

	uint32_t compression_fps = 120;
	LocalVector<CompressionPage> compression_pages;
	LocalVector<AABB> compression_bounds;
	bool compression_enabled = false;

	Vector3i _compress_key(
		uint32_t p_track, const AABB& p_bounds, int32_t p_key = -1, float p_time = 0.0);
	bool _rotation_interpolate_compressed(
		uint32_t p_compressed_track, double p_time, Quaternion& r_ret) const;
	bool _pos_scale_interpolate_compressed(
		uint32_t p_compressed_track, double p_time, Vector3& r_ret) const;
	bool _blend_shape_interpolate_compressed(
		uint32_t p_compressed_track, double p_time, float& r_ret) const;
	template <uint32_t COMPONENTS>
	bool _fetch_compressed(uint32_t p_compressed_track, double p_time, Vector3i& r_current_value,
		double& r_current_time, Vector3i& r_next_value, double& r_next_time,
		uint32_t* key_index = nullptr) const;
	template <uint32_t COMPONENTS>
	bool _fetch_compressed_by_index(
		uint32_t p_compressed_track, int p_index, Vector3i& r_value, double& r_time) const;
	int _get_compressed_key_count(uint32_t p_compressed_track) const;
	template <uint32_t COMPONENTS>
	void _get_compressed_key_indices_in_range(uint32_t p_compressed_track, double p_time,
		double p_delta, LocalVector<int>* r_indices) const;
	_FORCE_INLINE_ Quaternion _uncompress_quaternion(const Vector3i& p_value) const;
	_FORCE_INLINE_ Vector3 _uncompress_pos_scale(
		uint32_t p_compressed_track, const Vector3i& p_value) const;
	_FORCE_INLINE_ float _uncompress_blend_shape(const Vector3i& p_value) const;

private:
	bool _float_track_optimize_key(const TKey<float> t0, const TKey<float> t1, const TKey<float> t2,
		real_t p_allowed_velocity_err, real_t p_allowed_precision_error, bool p_is_nearest);
	bool _vector2_track_optimize_key(const TKey<Vector2> t0, const TKey<Vector2> t1,
		const TKey<Vector2> t2, real_t p_allowed_velocity_err, real_t p_allowed_angular_error,
		real_t p_allowed_precision_error, bool p_is_nearest);
	bool _vector3_track_optimize_key(const TKey<Vector3> t0, const TKey<Vector3> t1,
		const TKey<Vector3> t2, real_t p_allowed_velocity_err, real_t p_allowed_angular_error,
		real_t p_allowed_precision_error, bool p_is_nearest);
	bool _quaternion_track_optimize_key(const TKey<Quaternion> t0, const TKey<Quaternion> t1,
		const TKey<Quaternion> t2, real_t p_allowed_velocity_err, real_t p_allowed_angular_error,
		real_t p_allowed_precision_error, bool p_is_nearest);

	void _position_track_optimize(int p_idx, real_t p_allowed_velocity_err,
		real_t p_allowed_angular_err, real_t p_allowed_precision_error);
	void _rotation_track_optimize(int p_idx, real_t p_allowed_velocity_err,
		real_t p_allowed_angular_error, real_t p_allowed_precision_error);
	void _scale_track_optimize(int p_idx, real_t p_allowed_velocity_err,
		real_t p_allowed_angular_err, real_t p_allowed_precision_error);
	void _blend_shape_track_optimize(
		int p_idx, real_t p_allowed_velocity_err, real_t p_allowed_precision_error);
	void _value_track_optimize(int p_idx, real_t p_allowed_velocity_err,
		real_t p_allowed_angular_err, real_t p_allowed_precision_error);

protected:
	virtual void reset_state() override;

	static bool inform_variant_array(
		int& r_min, int& r_max); // Returns true if max and min are swapped.

#ifndef DISABLE_DEPRECATED
	Vector3 _position_track_interpolate_bind_compat_86629(int p_track, double p_time) const;
	Quaternion _rotation_track_interpolate_bind_compat_86629(int p_track, double p_time) const;
	Vector3 _scale_track_interpolate_bind_compat_86629(int p_track, double p_time) const;
	float _blend_shape_track_interpolate_bind_compat_86629(int p_track, double p_time) const;
	int _track_find_key_bind_compat_92861(
		int p_track, double p_time, FindMode p_find_mode = FIND_MODE_NEAREST) const;
	static void _bind_compatibility_methods();
#endif // DISABLE_DEPRECATED

public:
	int add_track(TrackType p_type, int p_at_pos = -1);
	void remove_track(int p_track);

	_FORCE_INLINE_ const LocalVector<Track*>& get_tracks() { return tracks; }

	bool is_capture_included() const;

	int get_track_count() const;
	TrackType track_get_type(int p_track) const;

	void track_set_path(int p_track, const NodePath& p_path);
	NodePath track_get_path(int p_track) const;
	int find_track(const NodePath& p_path, const TrackType p_type) const;

	TrackCacheID track_get_unique_id(int p_track) const;

	void track_move_up(int p_track);
	void track_move_down(int p_track);
	void track_move_to(int p_track, int p_to_index);
	void track_swap(int p_track, int p_with_track);

	void track_set_imported(int p_track, bool p_imported);
	bool track_is_imported(int p_track) const;

	void track_set_enabled(int p_track, bool p_enabled);
	bool track_is_enabled(int p_track) const;

	void track_set_key_transition(int p_track, int p_key_idx, real_t p_transition);
	void track_set_key_time(int p_track, int p_key_idx, double p_time);
	int track_find_key(int p_track, double p_time, FindMode p_find_mode = FIND_MODE_NEAREST,
		bool p_limit = false, bool p_backward = false) const;
	void track_remove_key(int p_track, int p_idx);
	void track_remove_key_at_time(int p_track, double p_time);
	int track_get_key_count(int p_track) const;
	double track_get_key_time(int p_track, int p_key_idx) const;
	real_t track_get_key_transition(int p_track, int p_key_idx) const;
	bool track_is_compressed(int p_track) const;

	int position_track_insert_key(int p_track, double p_time, const Vector3& p_position);
	Error position_track_get_key(int p_track, int p_key, Vector3* r_position) const;
	Error try_position_track_interpolate(
		int p_track, double p_time, Vector3* r_interpolation, bool p_backward = false) const;
	Vector3 position_track_interpolate(int p_track, double p_time, bool p_backward = false) const;

	int rotation_track_insert_key(int p_track, double p_time, const Quaternion& p_rotation);
	Error rotation_track_get_key(int p_track, int p_key, Quaternion* r_rotation) const;
	Error try_rotation_track_interpolate(
		int p_track, double p_time, Quaternion* r_interpolation, bool p_backward = false) const;
	Quaternion rotation_track_interpolate(
		int p_track, double p_time, bool p_backward = false) const;

	int scale_track_insert_key(int p_track, double p_time, const Vector3& p_scale);
	Error scale_track_get_key(int p_track, int p_key, Vector3* r_scale) const;
	Error try_scale_track_interpolate(
		int p_track, double p_time, Vector3* r_interpolation, bool p_backward = false) const;
	Vector3 scale_track_interpolate(int p_track, double p_time, bool p_backward = false) const;

	int blend_shape_track_insert_key(int p_track, double p_time, float p_blend);
	Error blend_shape_track_get_key(int p_track, int p_key, float* r_blend) const;
	Error try_blend_shape_track_interpolate(
		int p_track, double p_time, float* r_blend, bool p_backward = false) const;
	float blend_shape_track_interpolate(int p_track, double p_time, bool p_backward = false) const;

	void track_set_interpolation_type(int p_track, InterpolationType p_interp);
	InterpolationType track_get_interpolation_type(int p_track) const;

	int bezier_track_insert_key(int p_track, double p_time, real_t p_value,
		const Vector2& p_in_handle, const Vector2& p_out_handle);
	void bezier_track_set_key_value(int p_track, int p_index, real_t p_value);
	void bezier_track_set_key_in_handle(int p_track, int p_index, const Vector2& p_handle,
		real_t p_balanced_value_time_ratio = 1.0);
	void bezier_track_set_key_out_handle(int p_track, int p_index, const Vector2& p_handle,
		real_t p_balanced_value_time_ratio = 1.0);
	real_t bezier_track_get_key_value(int p_track, int p_index) const;
	Vector2 bezier_track_get_key_in_handle(int p_track, int p_index) const;
	Vector2 bezier_track_get_key_out_handle(int p_track, int p_index) const;
#ifdef TOOLS_ENABLED
	void bezier_track_set_key_handle_mode(int p_track, int p_index, HandleMode p_mode,
		HandleSetMode p_set_mode = HANDLE_SET_MODE_NONE);
	HandleMode bezier_track_get_key_handle_mode(int p_track, int p_index) const;
	bool bezier_track_calculate_handles(int p_track, int p_index, HandleMode p_mode,
		HandleSetMode p_set_mode, Vector2* r_in_handle, Vector2* r_out_handle);
	bool bezier_track_calculate_handles(float p_time, float p_prev_time, float p_prev_value,
		float p_next_time, float p_next_value, HandleMode p_mode, HandleSetMode p_set_mode,
		Vector2* r_in_handle, Vector2* r_out_handle);
#endif // TOOLS_ENABLED

	real_t bezier_track_interpolate(int p_track, double p_time) const;

	int audio_track_insert_key(int p_track, double p_time, const Ref<Resource>& p_stream,
		real_t p_start_offset = 0, real_t p_end_offset = 0);
	void audio_track_set_key_stream(int p_track, int p_key, const Ref<Resource>& p_stream);
	void audio_track_set_key_start_offset(int p_track, int p_key, real_t p_offset);
	void audio_track_set_key_end_offset(int p_track, int p_key, real_t p_offset);
	Ref<Resource> audio_track_get_key_stream(int p_track, int p_key) const;
	real_t audio_track_get_key_start_offset(int p_track, int p_key) const;
	real_t audio_track_get_key_end_offset(int p_track, int p_key) const;
	void audio_track_set_use_blend(int p_track, bool p_enable);
	bool audio_track_is_use_blend(int p_track) const;

	int animation_track_insert_key(int p_track, double p_time, const String& p_animation);
	void animation_track_set_key_animation(int p_track, int p_key, const String& p_animation);
	String animation_track_get_key_animation(int p_track, int p_key) const;

	void track_set_interpolation_loop_wrap(int p_track, bool p_enable);
	bool track_get_interpolation_loop_wrap(int p_track) const;

	void value_track_set_update_mode(int p_track, UpdateMode p_mode);
	UpdateMode value_track_get_update_mode(int p_track) const;

	String method_track_get_name(int p_track, int p_key_idx) const;

	void track_get_key_indices_in_range(int p_track, double p_time, double p_delta, double p_start,
		double p_end, LocalVector<int>* r_indices,
		Animation::LoopedFlag p_looped_flag = Animation::LOOPED_FLAG_NONE) const;

	void add_marker(const String& p_name, double p_time);
	void remove_marker(const String& p_name);
	bool has_marker(const String& p_name) const;
	String get_marker_at_time(double p_time) const;
	String get_next_marker(double p_time) const;
	String get_prev_marker(double p_time) const;
	double get_marker_time(const String& p_time) const;
	PackedStringArray get_marker_names() const;
	Color get_marker_color(const String& p_name) const;
	void set_marker_color(const String& p_name, const Color& p_color);

	void set_length(double p_length);

	_FORCE_INLINE_ double get_length() const { return length; }

	void set_loop_mode(LoopMode p_loop_mode);

	_FORCE_INLINE_ LoopMode get_loop_mode() const { return loop_mode; }

	void set_step(real_t p_step);
	real_t get_step() const;

	void clear();

	void optimize(real_t p_allowed_velocity_err = 0.01, real_t p_allowed_angular_err = 0.01,
		int p_precision = 3);
	void compress(uint32_t p_page_size = 8192, uint32_t p_fps = 120,
		float p_split_tolerance =
			4.0); // 4.0 seems to be the split tolerance sweet spot from many tests.

#ifdef TOOLS_ENABLED
	const HashSet<String>& editor_get_folded_groups() const { return folded_groups; }

	void editor_clear_folded_groups() { folded_groups.clear(); }

	void editor_add_folded_group(const String& p_group_name) { folded_groups.insert(p_group_name); }

	void editor_remove_folded_group(const String& p_group_name)
	{
		folded_groups.erase(p_group_name);
	}

	bool editor_is_group_folded(const String& p_group_name) const
	{
		return folded_groups.has(p_group_name);
	}

	void editor_set_group_folded(const String& p_group_name, bool p_folded)
	{
		if (editor_is_group_folded(p_group_name) == p_folded) {
			return; // Do nothing.
		}
		if (p_folded) {
			editor_add_folded_group(p_group_name);
		}
		else {
			editor_remove_folded_group(p_group_name);
		}
		folded_groups_dirty = true;
	}

	bool editor_is_folding_dirty() const { return folded_groups_dirty; }

	void editor_set_folding_dirty(bool p_dirty) { folded_groups_dirty = p_dirty; }
#endif // TOOLS_ENABLED

	// Helper functions for Rotation.
	static double interpolate_via_rest(double p_from, double p_to, double p_weight,
		double p_rest = 0.0); // Deterministic slerp to prevent to cross the inverted rest axis.
	static Quaternion interpolate_via_rest(const Quaternion& p_from, const Quaternion& p_to,
		real_t p_weight,
		const Quaternion& p_rest =
			Quaternion()); // Deterministic slerp to prevent to cross the inverted rest axis.

	// Helper functions for Variant.
	static bool is_less_or_equal_approx(double a, double b)
	{
		return a < b || Math::is_equal_approx(a, b);
	}

	static bool is_less_approx(double a, double b) { return a < b && !Math::is_equal_approx(a, b); }

	static bool is_greater_or_equal_approx(double a, double b)
	{
		return a > b || Math::is_equal_approx(a, b);
	}

	static bool is_greater_approx(double a, double b)
	{
		return a > b && !Math::is_equal_approx(a, b);
	}

	static TrackType get_cache_type(TrackType p_type);

	Animation() = default;
	~Animation();
};

class SkeletonProfile : public Resource
{
public:
	enum TailDirection
	{
		TAIL_DIRECTION_AVERAGE_CHILDREN,
		TAIL_DIRECTION_SPECIFIC_CHILD,
		TAIL_DIRECTION_END
	};

protected:
	bool is_read_only = false;

	using SkeletonProfileGroup = Pair<String, Ref<Texture2D>>;

	using SkeletonProfileBone = Pair<Pair<Pair<String, String>, Pair<TailDirection, String>>, Pair<Pair<Transform3D, Vector2>, Pair<String, bool>>>;

	String root_bone;
	String scale_base_bone;

	Vector<SkeletonProfileGroup> groups;
	Vector<SkeletonProfileBone> bones;

public:
	String get_root_bone();
	void set_root_bone(const String& p_bone_name);

	String get_scale_base_bone();
	void set_scale_base_bone(const String& p_bone_name);

	int get_group_size();
	void set_group_size(int p_size);

	String get_group_name(int p_group_idx) const;
	void set_group_name(int p_group_idx, const String& p_group_name);

	Ref<Texture2D> get_texture(int p_group_idx) const;
	void set_texture(int p_group_idx, const Ref<Texture2D>& p_texture);

	int get_bone_size();
	void set_bone_size(int p_size);

	int find_bone(const String& p_bone_name) const;

	PackedStringArray get_bone_names();
	String get_bone_name(int p_bone_idx) const;
	void set_bone_name(int p_bone_idx, const String& p_bone_name);

	String get_bone_parent(int p_bone_idx) const;
	void set_bone_parent(int p_bone_idx, const String& p_bone_parent);

	TailDirection get_tail_direction(int p_bone_idx) const;
	void set_tail_direction(int p_bone_idx, TailDirection p_tail_direction);

	String get_bone_tail(int p_bone_idx) const;
	void set_bone_tail(int p_bone_idx, const String& p_bone_tail);

	Transform3D get_reference_pose(int p_bone_idx) const;
	void set_reference_pose(int p_bone_idx, const Transform3D& p_reference_pose);

	Vector2 get_handle_offset(int p_bone_idx) const;
	void set_handle_offset(int p_bone_idx, const Vector2& p_handle_offset);

	String get_group(int p_bone_idx) const;
	void set_group(int p_bone_idx, const String& p_group);

	bool is_required(int p_bone_idx) const;
	void set_required(int p_bone_idx, bool p_required);

	bool has_bone(const String& p_bone_name);
	bool is_humanoid() const { return is_read_only; }

	static Ref<SkeletonProfile> create_humanoid();

	SkeletonProfile(bool p_humanoid = false);
	~SkeletonProfile();
};

class BoneMap : public Resource
{
	Ref<SkeletonProfile> profile;
	HashMap<String, String> bone_map;

	void _update_profile();
	void _validate_bone_map();

public:
	Ref<SkeletonProfile> get_profile() const;
	void set_profile(const Ref<SkeletonProfile>& p_profile);

	int get_skeleton_bone_name_count(const String& p_skeleton_bone_name) const;

	String get_skeleton_bone_name(const String& p_profile_bone_name) const;
	void set_skeleton_bone_name(
		const String& p_profile_bone_name, const String& p_skeleton_bone_name);
	void _set_skeleton_bone_name(const String& p_profile_bone_name,
		const String& p_skeleton_bone_name); // Avoid to emit signal for editor.

	String find_profile_bone_name(const String& p_skeleton_bone_name) const;

	BoneMap();
	~BoneMap();
};

#include "core/io/ip.hh"

class AnimationLibrary : public Resource
{
	void _animation_changed(const String& p_name);

	friend class AnimationMixer; // For faster access.
	RBMap<String, Ref<Animation>> animations;

public:
	static bool is_valid_animation_name(const String& p_name);
	static bool is_valid_library_name(const String& p_name);
	static String validate_library_name(const String& p_name);

	Error add_animation(const String& p_name, const Ref<Animation>& p_animation);
	void remove_animation(const String& p_name);
	void rename_animation(const String& p_name, const String& p_new_name);
	bool has_animation(const String& p_name) const;
	Ref<Animation> get_animation(const String& p_name) const;
	void get_animation_list(LocalVector<String>* p_animations) const;
	int get_animation_list_size() const;

#ifdef TOOLS_ENABLED
	virtual void get_argument_options(
		const String& p_function, int p_idx, List<String>* r_options) const;
#endif

	AnimationLibrary();
};


class AnimationMixer : public Node
{
#ifdef TOOLS_ENABLED
	bool editing = false;
	bool dummy = false;
#endif // TOOLS_ENABLED

	bool reset_on_save = true;
	bool is_VLTRVIRTUAL_CALL_post_process_key_value = true;

public:
	enum AnimationCallbackModeProcess
	{
		ANIMATION_CALLBACK_MODE_PROCESS_PHYSICS,
		ANIMATION_CALLBACK_MODE_PROCESS_IDLE,
		ANIMATION_CALLBACK_MODE_PROCESS_MANUAL,
	};

	enum AnimationCallbackModeMethod
	{
		ANIMATION_CALLBACK_MODE_METHOD_DEFERRED,
		ANIMATION_CALLBACK_MODE_METHOD_IMMEDIATE,
	};

	enum AnimationCallbackModeDiscrete
	{
		ANIMATION_CALLBACK_MODE_DISCRETE_DOMINANT,
		ANIMATION_CALLBACK_MODE_DISCRETE_RECESSIVE,
		ANIMATION_CALLBACK_MODE_DISCRETE_FORCE_CONTINUOUS,
	};

	/* ---- Data ---- */
	using AnimationLibraryData = Pair<String, Ref<AnimationLibrary>>;

	using AnimationData = Pair<Ref<Animation>, String>;

	using PlaybackInfo = FlatTuple<double, double, double, double, bool, bool, Animation::LoopedFlag, real_t, LocalVector<real_t>*>;

	using AnimationInstance = Pair<Ref<Animation>, PlaybackInfo>;

protected:
	/* ---- Data lists ---- */
	LocalVector<AnimationLibraryData> animation_libraries;
	AHashMap<String, AnimationData>
		animation_set; // HashMap<Library name + Animation name, AnimationData>

	// TODO: This needs to be a TypedArray<String> see this PR for rationale
	// https://github.com/godotengine/godot/pull/110767/
	Vector<String> _get_animation_list() const
	{
		Vector<String> ret;
		LocalVector<String> animations = get_sorted_animation_list();
		ret.resize(animations.size());
		for (uint32_t i = 0; i < animations.size(); ++i) {
			ret.write[i] = animations[i];
		}
		return ret;
	}

	// For caches.
	uint64_t animation_set_update_pass = 1;
	void _animation_set_cache_update();

	// Signals.
	virtual void _animation_added(const String& p_name, const String& p_library);
	virtual void _animation_removed(const String& p_name, const String& p_library);
	virtual void _animation_renamed(
		const String& p_name, const String& p_to_name, const String& p_library);
	virtual void _animation_changed(const String& p_name);

	/* ---- General settings for animation ---- */
	AnimationCallbackModeProcess callback_mode_process = ANIMATION_CALLBACK_MODE_PROCESS_IDLE;
	AnimationCallbackModeMethod callback_mode_method = ANIMATION_CALLBACK_MODE_METHOD_DEFERRED;
	AnimationCallbackModeDiscrete callback_mode_discrete =
		ANIMATION_CALLBACK_MODE_DISCRETE_RECESSIVE;
	int audio_max_polyphony = 32;
	NodePath root_node;

	bool processing = false;
	bool active = true;

	void _set_process(bool p_process, bool p_force = false);

	/* ---- Caches for blending ---- */
	bool cache_valid = false;
	uint64_t setup_pass = 1;

	struct TrackCache
	{
		bool root_motion = false;
		uint64_t setup_pass = 0;
		Animation::TrackType type = Animation::TrackType::TYPE_ANIMATION;
		NodePath path;
		int blend_idx = -1;
		real_t total_weight = 0.0;
		uint64_t animation_instance_weight_applied_at = 0;

		// Transform (TYPE_POSITION_3D, TYPE_ROTATION_3D, TYPE_SCALE_3D)
		int bone_idx = -1;
		bool loc_used = false;
		bool rot_used = false;
		bool scale_used = false;
		Vector3 init_loc = Vector3(0, 0, 0);
		Quaternion init_rot = Quaternion(0, 0, 0, 1);
		Vector3 init_scale = Vector3(1, 1, 1);
		Vector3 loc;
		Quaternion rot;
		Vector3 scale;

		// BlendShape (TYPE_BLEND_SHAPE)
		float init_value = 0.0f;
		float value = 0.0f;
		int shape_index = -1;

		// Value / Bezier (TYPE_VALUE, TYPE_BEZIER)
		Vector<String> subpath;
		bool is_init = false;
		bool use_continuous = false;
		bool use_discrete = false;
		bool is_using_angle = false;
		bool is_variant_interpolatable = true;

		// Audio (TYPE_AUDIO)
		Ref<AudioStream> audio_stream;
		Ref<AudioStreamPlayback> audio_stream_playback;
		AudioServer::PlaybackType playback_type = {};
		String bus;

		// Animation (TYPE_ANIMATION)
		bool playing = false;

		TrackCache() = default;
		explicit TrackCache(Animation::TrackType p_type) : type(p_type) {}
		TrackCache(const TrackCache&) = default;
		TrackCache& operator=(const TrackCache&) = default;
		~TrackCache() = default;
	};


	AHashMap<Animation::TrackCacheID, TrackCache*> track_cache;
	AHashMap<Ref<Animation>, LocalVector<TrackCache*>> animation_track_num_to_track_cache;
	HashSet<TrackCache*> playing_caches;
	Vector<Node*> playing_audio_stream_players;

	// Helpers.
	void _clear_caches(bool p_clear_track_cache = true);
	void _clear_audio_streams();
	void _clear_playing_caches();
	bool _update_caches();
	void _create_track_num_to_track_cache_for_animation(const Ref<Animation>& p_animation);

	/* ---- Audio ---- */
	AudioServer::PlaybackType playback_type;

	/* ---- Blending processor ---- */
	LocalVector<AnimationInstance> animation_instances;
	uint64_t animation_instance_weight_pass_counter = 0;
	AHashMap<NodePath, int> track_map;
	uint64_t track_map_version = 1;
	int track_count = 0;
	bool deterministic = false;

	/* ---- Root motion accumulator for Skeleton3D ---- */
	NodePath root_motion_track;
	bool root_motion_local = false;
	Vector3 root_motion_position = Vector3(0, 0, 0);
	Quaternion root_motion_rotation = Quaternion(0, 0, 0, 1);
	Vector3 root_motion_scale = Vector3(0, 0, 0);
	Vector3 root_motion_position_accumulator = Vector3(0, 0, 0);
	Quaternion root_motion_rotation_accumulator = Quaternion(0, 0, 0, 1);
	Vector3 root_motion_scale_accumulator = Vector3(1, 1, 1);

	virtual uint32_t _get_libraries_property_usage() const;
	void _notification(int p_what);
	VOLTAIRE_NOTIFICATION(AnimationMixer, Node)

#ifdef TOOLS_ENABLED
	virtual void get_argument_options(
		const String& p_function, int p_idx, List<String>* r_options) const;
#endif

	void _node_removed(Node* p_node);

	// Helper for extended class.
	virtual void _set_active(bool p_active);
	virtual void _remove_animation(const String& p_name);

	/* ---- Blending processor ---- */
	virtual void _process_animation(double p_delta, bool p_update_only = false);

	// For post process with retrieved key value during blending.
	virtual bool _blend_pre_process(
		double p_delta, int p_track_count, const AHashMap<NodePath, int>& p_track_map);
	virtual void _blend_capture(double p_delta);
	void _blend_calc_total_weight(); // For indeterministic blending.
	void _blend_process(double p_delta, bool p_update_only = false);
	virtual void _blend_post_process();



	void blend_capture(double p_delta); // To blend capture track with all other animations.

public:
	/* ---- Data lists ---- */
	void get_animation_library_list(LocalVector<String>* p_animations) const;
	Ref<AnimationLibrary> get_animation_library(const String& p_name) const;
	bool has_animation_library(const String& p_name) const;
	const String& find_animation_library(const Ref<Animation>& p_animation) const;
	void remove_animation_library(const String& p_name);
	void rename_animation_library(const String& p_name, const String& p_new_name);

	LocalVector<String> get_sorted_animation_list() const;
	void get_animation_list(LocalVector<String>* p_animations) const;
	const Ref<Animation>& get_animation(const String& p_name) const;
	const Ref<Animation>& get_animation_or_null(const String& p_name) const;
	bool has_animation(const String& p_name) const;
	String find_animation(const Ref<Animation>& p_animation) const;

	/* ---- General settings for animation ---- */
	void set_active(bool p_active);
	bool is_active() const;

	void set_deterministic(bool p_deterministic);
	bool is_deterministic() const;

	void set_root_node(const NodePath& p_path);
	NodePath get_root_node() const;

	void set_callback_mode_process(AnimationCallbackModeProcess p_mode);
	AnimationCallbackModeProcess get_callback_mode_process() const;

	AnimationCallbackModeMethod get_callback_mode_method() const;

	void set_callback_mode_discrete(AnimationCallbackModeDiscrete p_mode);
	AnimationCallbackModeDiscrete get_callback_mode_discrete() const;

	/* ---- Audio ---- */
	void set_audio_max_polyphony(int p_audio_max_polyphony);
	int get_audio_max_polyphony() const;

	/* ---- Root motion accumulator for Skeleton3D ---- */
	void set_root_motion_track(const NodePath& p_track);
	NodePath get_root_motion_track() const;

	void set_root_motion_local(bool p_enabled);
	bool is_root_motion_local() const;

	Vector3 get_root_motion_position() const;
	Quaternion get_root_motion_rotation() const;
	Vector3 get_root_motion_scale() const;

	Vector3 get_root_motion_position_accumulator() const;
	Quaternion get_root_motion_rotation_accumulator() const;
	Vector3 get_root_motion_scale_accumulator() const;

	/* ---- Blending processor ---- */

void make_animation_instance(const String& p_name, const PlaybackInfo& p_playback_info);
	void clear_animation_instances();
	virtual void advance(double p_time);
	virtual void clear_caches(); // Must be called by hand if an animation was modified after added.

	/* ---- Reset on save ---- */
	void set_reset_on_save_enabled(bool p_enabled);
	bool is_reset_on_save_enabled() const;
	bool can_apply_reset() const;
	void reset();

#ifdef TOOLS_ENABLED
	void set_editing(bool p_editing);
	bool is_editing() const;

	void set_dummy(bool p_dummy);
	bool is_dummy() const;
#endif // TOOLS_ENABLED

	AnimationMixer();
	~AnimationMixer();
};

/**
 * 31540000 seconds mean 1 year... is it too long? It must be longer than any Animation
 * length and Transition xfade time to prevent time inversion for AnimationNodeStateMachine.
 */
#define HUGE_LENGTH 31540000

#ifdef TOOLS_ENABLED
#define ENABLE_ACTIVITY_TRACKING
#endif

class AnimationTree;
struct AnimationNodeInstance;
class AnimationNodeStateMachineTransition;
class AnimationNodeStateMachinePlayback;

class AnimationNode final : public Resource
{
public:
	friend class AnimationTree;
	friend class AnimationNodeStateMachinePlayback;

	enum Kind
	{
		KIND_BASE = 0,
		KIND_BLEND_NODE,
		KIND_BLEND_TREE,
		KIND_BLEND_SPACE_1D,
		KIND_BLEND_SPACE_2D,
		KIND_STATE_MACHINE,
	};

	enum FilterAction
	{
		FILTER_IGNORE,
		FILTER_PASS,
		FILTER_STOP,
		FILTER_BLEND
	};

	enum StateEndpoint
	{
		ENDPOINT_NONE,
		ENDPOINT_START,
		ENDPOINT_END,
	};

	enum NodeType
	{
		NODE_ANIMATION,
		NODE_ONESHOT,
		NODE_ADD,
		NODE_BLEND,
		NODE_SUB,
		NODE_TIME_SCALE,
		NODE_TIME_SEEK,
		NODE_TRANSITION,
		NODE_OUTPUT,
	};

	enum PlayMode
	{
		PLAY_MODE_FORWARD,
		PLAY_MODE_BACKWARD,
	};

	enum OneShotRequest
	{
		ONE_SHOT_REQUEST_NONE,
		ONE_SHOT_REQUEST_FIRE,
		ONE_SHOT_REQUEST_ABORT,
		ONE_SHOT_REQUEST_FADE_OUT,
	};

	enum MixMode
	{
		MIX_MODE_BLEND,
		MIX_MODE_ADD,
	};

	enum InputFlag : uint8_t { INPUT_AUTO_ADVANCE = 1, INPUT_BREAK_LOOP = 2, INPUT_RESET = 4 };

	enum ConnectionError
	{
		CONNECTION_OK,
		CONNECTION_ERROR_NO_INPUT,
		CONNECTION_ERROR_NO_INPUT_INDEX,
		CONNECTION_ERROR_NO_OUTPUT,
		CONNECTION_ERROR_SAME_NODE,
		CONNECTION_ERROR_CONNECTION_EXISTS,
	};

	enum Dimension
	{
		DIMENSION_1D,
		DIMENSION_2D,
	};

	enum BlendMode
	{
		BLEND_MODE_INTERPOLATED,
		BLEND_MODE_DISCRETE,
		BLEND_MODE_DISCRETE_CARRY,
	};

	enum SyncMode
	{
		SYNC_MODE_NONE,
		SYNC_MODE_INDEPENDENT,
		SYNC_MODE_CYCLIC_MUTABLE,
		SYNC_MODE_CYCLIC_CONSTANT,
	};

	enum StateMachineType
	{
		STATE_MACHINE_TYPE_ROOT,
		STATE_MACHINE_TYPE_NESTED,
		STATE_MACHINE_TYPE_GROUPED,
	};

	enum
	{
		MAX_BLEND_POINTS = 64
	};

	// Leaf and operator blend node state (KIND_BLEND_NODE).
	struct BlendNodeData
	{
		NodeType node_type = NODE_ANIMATION;
		String backward = "backward";
		String animation;
		mutable uint32_t animation_version = 1;
		PlayMode play_mode = PLAY_MODE_FORWARD;
		bool advance_on_start = false;
		bool use_custom_timeline = false;
		double timeline_length = 1.0;
		Animation::LoopMode loop_mode = Animation::LOOP_NONE;
		bool stretch_time_scale = true;
		double start_offset = 0.0;

		double fade_in = 0.0;
		Ref<Curve> fade_in_curve;
		double fade_out = 0.0;
		Ref<Curve> fade_out_curve;
		bool auto_restart = false;
		double auto_restart_delay = 1.0;
		double auto_restart_random_delay = 0.0;
		MixMode mix = MIX_MODE_BLEND;
		bool break_loop_at_end = false;
		bool abort_on_reset = false;
		String request = PNAME("request");
		String active = PNAME("active");
		String internal_active = PNAME("internal_active");
		String fade_in_remaining = "fade_in_remaining";
		String fade_out_remaining = "fade_out_remaining";
		String time_to_restart = "time_to_restart";

		String add_amount = PNAME("add_amount");
		String blend_amount = PNAME("blend_amount");
		String sub_amount = PNAME("sub_amount");
		bool three_way = false;

		String scale = PNAME("scale");
		String seek_request = PNAME("seek_request");
		bool explicit_elapse = true;

		LocalVector<uint8_t> input_data;
		String prev_xfading = "prev_xfading";
		String prev_index = "prev_index";
		String current_index = PNAME("current_index");
		String current_state = PNAME("current_state");
		String transition_request = PNAME("transition_request");
		double xfade_time = 0.0;
		Ref<Curve> xfade_curve;
		bool allow_transition_to_self = false;
		bool pending_update = false;
	};

	// Blend tree graph state (KIND_BLEND_TREE).
	struct BlendTreeData
	{
		struct TreeNodeEntry
		{
			Ref<AnimationNode> node;
			Vector2 position;
			LocalVector<String> connections;
		};

		AHashMap<String, TreeNodeEntry> nodes;
		Vector2 graph_offset;
	};

	// 1D and 2D blend space state (KIND_BLEND_SPACE_1D, KIND_BLEND_SPACE_2D).
	struct BlendSpaceData
	{
		struct BlendPoint
		{
			String name;
			Ref<AnimationNode> node;
			Vector2 position;
		};

		BlendPoint blend_points[MAX_BLEND_POINTS];
		int blend_points_used = 0;
		Vector<Vector3i> triangles;
		String blend_position = "blend_position";
		String closest = "closest";
		Vector2 max_space = Vector2(1, 1);
		Vector2 min_space = Vector2(-1, -1);
		Vector2 snap = Vector2(0.1f, 0.1f);
		String value_label = "value";
		String x_label = "x";
		String y_label = "y";
		BlendMode blend_mode = BLEND_MODE_INTERPOLATED;
		bool auto_triangles = true;
		bool triangles_dirty = false;
		SyncMode sync_mode = SYNC_MODE_NONE;
		double cyclic_length = 0.0;
		double inverted_cycle_length = 0.0;
		LocalVector<double> cached_lengths;
		bool lengths_dirty = true;
		bool is_contain_invalid_point = false;
	};

	// Animation state machine graph and transition state (KIND_STATE_MACHINE).
	struct StateMachineData
	{
		struct StateEntry
		{
			Ref<AnimationNode> node;
			Vector2 position;
		};

		StateMachineType state_machine_type = STATE_MACHINE_TYPE_ROOT;
		HashMap<String, StateEntry> states;
		bool allow_transition_to_self = false;
		bool reset_ends = false;
		String playback = "playback";
		Vector2 graph_offset;
	};

	static LocalVector<String> (*get_editable_animation_list)();

	bool closable = false;
	LocalVector<String> inputs;
	HashSet<NodePath> filter;
	bool filter_enabled = false;

	using NodeTimeInfo = FlatTuple<double, double, double, Animation::LoopMode, bool, bool>;
	static _FORCE_INLINE_ bool _nti_is_looping(const NodeTimeInfo& p_nti)
	{
		return tuple_get<3>(p_nti) != Animation::LOOP_NONE;
	}
	static _FORCE_INLINE_ double _nti_get_remain(const NodeTimeInfo& p_nti, bool p_break_loop = false)
	{
		if ((_nti_is_looping(p_nti) && !p_break_loop) || tuple_get<5>(p_nti)) {
			return HUGE_LENGTH;
		}
		if (_nti_is_looping(p_nti) && p_break_loop && tuple_get<4>(p_nti)) {
			return 0;
		}
		double remain = tuple_get<0>(p_nti) - tuple_get<1>(p_nti);
		if (Math::is_zero_approx(remain)) {
			return 0;
		}
		return remain;
	}

	using InputError = Pair<int, String>;
	using InvalidInstance = Pair<LocalVector<String>, LocalVector<InputError>>;
	using ProcessState = FlatTuple<AnimationTree*, const AHashMap<NodePath, int>*, bool, bool, bool, AHashMap<String, InvalidInstance>, uint64_t>;

	static thread_local ProcessState* tls_process_state;
	static thread_local AnimationNodeInstance* current_instance;

	void _update_filter_cache(
		const ProcessState& p_process_state, const AnimationNodeInstance& p_instance);

	void validate_node(const AnimationTree* p_tree, const String& p_path) const;

	NodeTimeInfo _blend_node(ProcessState& p_process_state, AnimationNodeInstance& p_instance,
		AnimationNodeInstance& p_other, AnimationMixer::PlaybackInfo p_playback_info,
		FilterAction p_filter = FILTER_IGNORE, bool p_sync = true, bool p_test_only = false,
		real_t* r_activity = nullptr);
	NodeTimeInfo _pre_process(ProcessState& p_process_state, AnimationNodeInstance& p_instance,
		const AnimationMixer::PlaybackInfo& p_playback_info, bool p_test_only = false);

private:
	Kind kind = KIND_BASE;
	BlendNodeData* blend_data = nullptr;
	BlendTreeData* tree_data = nullptr;
	BlendSpaceData* space_data = nullptr;
	StateMachineData* sm_data = nullptr;

	bool root_node = false;
	bool sync = false;
	StateEndpoint endpoint_type = ENDPOINT_NONE;
	mutable uint32_t filters_version = 1;

	String current_length = "current_length";
	String current_position = "current_position";
	String current_delta = "current_delta";

	void _mark_filters_dirty();
	void _add_node(const Ref<AnimationNode>& p_node);
	void _remove_node(const Ref<AnimationNode>& p_node);
	void _tree_changed();

	// KIND_BLEND_NODE helpers
	void _init_blend_node_inputs();
	void _update_animation_cache(AnimationTree* p_tree, AnimationNodeInstance& p_instance) const;

	// KIND_BLEND_TREE helpers
	void _child_node_changed(const String& p_node);
	void _initialize_node_tree();

	// KIND_BLEND_SPACE_1D / KIND_BLEND_SPACE_2D helpers
	void _set_triangles(const Vector<int>& p_triangles);
	Vector<int> _get_triangles() const;
#ifndef DISABLE_DEPRECATED
	void _retry_set_triangles(const Vector<int>& p_triangles);
	void _add_blend_point_bind_compat_110369(
		const Ref<AnimationNode>& p_node, float p_position, int p_at_index = -1);
	void _add_blend_point_bind_compat_110369(
		const Ref<AnimationNode>& p_node, const Vector2& p_position, int p_at_index = -1);
	static void _bind_compatibility_methods();
#endif
	void _blend_triangle(
		const Vector2& p_pos, const LocalVector<Vector2>& p_points, LocalVector<float>& r_weights);
	void _update_triangles();
	void _queue_auto_triangles();
	void _check_can_sync();

	// KIND_STATE_MACHINE helpers
	bool _can_connect(const String& p_name);
	bool _check_advance_condition(const Ref<AnimationNode> p_state_machine,
		const Ref<AnimationNodeStateMachineTransition> p_transition) const;

public:
	Kind get_kind() const { return kind; }

	_FORCE_INLINE_ double get_process_delta(AnimationNodeInstance& p_instance,
		const AnimationMixer::PlaybackInfo& p_playback_info) const
	{
		return tuple_get<1>(p_playback_info);
	}

	NodeTimeInfo _process(ProcessState& p_process_state, AnimationNodeInstance& p_instance,
		const AnimationMixer::PlaybackInfo& p_playback_info, bool p_test_only = false);

	void blend_animation(ProcessState& p_process_state, AnimationNodeInstance& p_instance,
		const String& p_animation, AnimationMixer::PlaybackInfo& p_playback_info);
	NodeTimeInfo blend_node(ProcessState& p_process_state, AnimationNodeInstance& p_instance,
		AnimationNodeInstance* p_other, const AnimationMixer::PlaybackInfo& p_playback_info,
		FilterAction p_filter = FILTER_IGNORE, bool p_sync = true, bool p_test_only = false);
	NodeTimeInfo blend_input(ProcessState& p_process_state, AnimationNodeInstance& p_instance,
		int p_input, const AnimationMixer::PlaybackInfo& p_playback_info,
		FilterAction p_filter = FILTER_IGNORE, bool p_sync = true, bool p_test_only = false);

	void blend_animation_ex(const String& p_animation, double p_time, double p_delta,
		bool p_seeked, bool p_is_external_seeking, real_t p_blend,
		Animation::LoopedFlag p_looped_flag = Animation::LOOPED_FLAG_NONE);
	double blend_node_ex(const String& p_sub_path, const Ref<AnimationNode>& p_node,
		double p_time, bool p_seek, bool p_is_external_seeking, real_t p_blend,
		FilterAction p_filter = FILTER_IGNORE, bool p_sync = true, bool p_test_only = false);
	double blend_input_ex(int p_input, double p_time, bool p_seek, bool p_is_external_seeking,
		real_t p_blend, FilterAction p_filter = FILTER_IGNORE, bool p_sync = true,
		bool p_test_only = false);

	void add_validation_error(const AnimationTree* p_tree, const String& p_path,
		const String& p_error, int p_input_index = -1) const;
	void make_invalid(
		ProcessState& p_process_state, AnimationNodeInstance& p_instance, const String& p_reason);

	void reset_state() override;
	bool is_parameter_read_only(const String& p_parameter) const;

	using ChildNode = Pair<String, Ref<AnimationNode>>;
	void get_child_nodes(LocalVector<ChildNode>* r_child_nodes);
	String get_caption() const;

	bool add_input(const String& p_name);
	void remove_input(int p_index);
	bool set_input_name(int p_input, const String& p_name);
	String get_input_name(int p_input) const;
	int get_input_count() const;
	int find_input(const String& p_name) const;

	void set_filter_path(const NodePath& p_path, bool p_enable);
	bool is_path_filtered(const NodePath& p_path) const;
	void set_filter_enabled(bool p_enable);
	bool is_filter_enabled() const;
	void set_deletable(bool p_closable);
	bool is_deletable() const;
	bool is_process_testing() const;
	bool has_filter() const;

#ifdef TOOLS_ENABLED
	void get_argument_options(
		const String& p_function, int p_idx, List<String>* r_options) const;
#endif

	bool is_root_node() const { return root_node; }
	void set_use_sync(bool p_sync);
	bool is_using_sync() const;

	void set_endpoint_type(StateEndpoint p_endpoint)
	{
		endpoint_type = p_endpoint;
		if (p_endpoint != ENDPOINT_NONE) {
			root_node = true;
		}
	}
	StateEndpoint get_endpoint_type() const { return endpoint_type; }

	Ref<AnimationNode> get_child_by_name(const String& p_name) const;
	Ref<AnimationNode> find_node_by_path(const String& p_name) const;

	// KIND_BLEND_NODE API
	NodeType get_node_type() const { return blend_data ? blend_data->node_type : NODE_ANIMATION; }
	bool is_three_way() const { return blend_data ? blend_data->three_way : false; }

	void set_animation(const String& p_name);
	String get_animation() const;
	void set_play_mode(PlayMode p_play_mode);
	PlayMode get_play_mode() const;
	void set_backward(
		AnimationNodeInstance& p_instance, ProcessState& p_process_state, bool p_backward);
	bool is_backward(AnimationNodeInstance& p_instance, ProcessState& p_process_state) const;
	void set_advance_on_start(bool p_advance_on_start);
	bool is_advance_on_start() const;
	void set_use_custom_timeline(bool p_use_custom_timeline);
	bool is_using_custom_timeline() const;
	void set_timeline_length(double p_length);
	double get_timeline_length() const;
	void set_stretch_time_scale(bool p_stretch_time_scale);
	bool is_stretching_time_scale() const;
	void set_start_offset(double p_offset);
	double get_start_offset() const;
	void set_loop_mode(Animation::LoopMode p_loop_mode);
	Animation::LoopMode get_loop_mode() const;

	void set_fade_in_time(double p_time);
	double get_fade_in_time() const;
	void set_fade_in_curve(const Ref<Curve>& p_curve);
	Ref<Curve> get_fade_in_curve() const;
	void set_fade_out_time(double p_time);
	double get_fade_out_time() const;
	void set_fade_out_curve(const Ref<Curve>& p_curve);
	Ref<Curve> get_fade_out_curve() const;
	void set_auto_restart_enabled(bool p_enabled);
	void set_auto_restart_delay(double p_time);
	void set_auto_restart_random_delay(double p_time);
	bool is_auto_restart_enabled() const;
	double get_auto_restart_delay() const;
	double get_auto_restart_random_delay() const;
	void set_mix_mode(MixMode p_mix);
	MixMode get_mix_mode() const;
	void set_break_loop_at_end(bool p_enable);
	bool is_loop_broken_at_end() const;
	void set_abort_on_reset(bool p_enable);
	bool is_aborted_on_reset() const;
	void set_explicit_elapse(bool p_enable);
	bool is_explicit_elapse() const;

	void set_input_count(int p_inputs);
	void set_input_as_auto_advance(int p_input, bool p_enable);
	bool is_input_set_as_auto_advance(int p_input) const;
	void set_input_break_loop_at_end(int p_input, bool p_enable);
	bool is_input_loop_broken_at_end(int p_input) const;
	void set_input_reset(int p_input, bool p_enable);
	bool is_input_reset(int p_input) const;
	void set_xfade_time(double p_fade);
	double get_xfade_time() const;
	void set_xfade_curve(const Ref<Curve>& p_curve);
	Ref<Curve> get_xfade_curve() const;

	// Shared KIND_BLEND_NODE (NODE_TRANSITION) & KIND_STATE_MACHINE API
	void set_allow_transition_to_self(bool p_enable);
	bool is_allow_transition_to_self() const;

	// Shared KIND_BLEND_TREE & KIND_STATE_MACHINE graph API
	void add_node(const String& p_name, const Ref<AnimationNode>& p_node,
		const Vector2& p_position = Vector2());
	void replace_node(const String& p_name, Ref<AnimationNode> p_node);
	Ref<AnimationNode> get_node(const String& p_name) const;
	void remove_node(const String& p_name);
	void rename_node(const String& p_name, const String& p_new_name);
	bool has_node(const String& p_name) const;
	String get_node_name(const Ref<AnimationNode>& p_node) const;
	LocalVector<String> get_node_list() const;
	void set_node_position(const String& p_name, const Vector2& p_position);
	Vector2 get_node_position(const String& p_name) const;
	void set_graph_offset(const Vector2& p_graph_offset);
	Vector2 get_graph_offset() const;

	// KIND_BLEND_TREE API
	const LocalVector<String>* get_node_connection_array(const String& p_name) const;
	void connect_node(
		const String& p_input_node, int p_input_index, const String& p_output_node);
	void disconnect_node(const String& p_node, int p_input_index);
	ConnectionError can_connect_node(
		const String& p_input_node, int p_input_index, const String& p_output_node) const;

	// KIND_BLEND_SPACE_1D / KIND_BLEND_SPACE_2D API
	Dimension get_dimension() const { return kind == KIND_BLEND_SPACE_2D ? DIMENSION_2D : DIMENSION_1D; }
	void add_blend_point(const Ref<AnimationNode>& p_node, float p_position,
		int p_at_index = -1, const String& p_name = String());
	void add_blend_point(const Ref<AnimationNode>& p_node, const Vector2& p_position,
		int p_at_index = -1, const String& p_name = String());
	void set_blend_point_position(int p_point, float p_position);
	void set_blend_point_position(int p_point, const Vector2& p_position);
	Vector2 get_blend_point_position(int p_point) const;
	float get_blend_point_position_1d(int p_point) const;
	void set_blend_point_node(int p_point, const Ref<AnimationNode>& p_node);
	Ref<AnimationNode> get_blend_point_node(int p_point) const;
	void set_blend_point_name(int p_point, const String& p_name);
	const String& get_blend_point_name(int p_point) const;
	int find_blend_point_by_name(const String& p_name) const;
	void remove_blend_point(int p_point);
	int get_blend_point_count() const;
	void reorder_blend_point(int p_from_index, int p_to_index);

	bool has_triangle(int p_x, int p_y, int p_z) const;
	void add_triangle(int p_x, int p_y, int p_z, int p_at_index = -1);
	int get_triangle_point(int p_triangle, int p_point);
	void remove_triangle(int p_triangle);
	int get_triangle_count() const;
	Vector2 get_closest_point(const Vector2& p_point);
	void set_auto_triangles(bool p_enable);
	bool get_auto_triangles() const;

	void set_min_space(float p_min);
	void set_min_space(const Vector2& p_min);
	Vector2 get_min_space() const;
	float get_min_space_1d() const;
	void set_max_space(float p_max);
	void set_max_space(const Vector2& p_max);
	Vector2 get_max_space() const;
	float get_max_space_1d() const;
	void set_snap(float p_snap);
	void set_snap(const Vector2& p_snap);
	Vector2 get_snap() const;
	float get_snap_1d() const;

	void set_value_label(const String& p_label);
	String get_value_label() const;
	void set_x_label(const String& p_label);
	String get_x_label() const;
	void set_y_label(const String& p_label);
	String get_y_label() const;
	void set_blend_mode(BlendMode p_blend_mode);
	BlendMode get_blend_mode() const;
	void set_cyclic_length(double p_length);
	double get_cyclic_length() const;
	void set_sync_mode(SyncMode p_sync_mode);
	SyncMode get_sync_mode() const;

	// KIND_STATE_MACHINE API
	bool has_transition(const String& p_from, const String& p_to) const;
	bool has_transition_from(const String& p_from) const;
	bool has_transition_to(const String& p_to) const;
	int find_transition(const String& p_from, const String& p_to) const;
	Vector<int> find_transition_from(const String& p_from) const;
	Vector<int> find_transition_to(const String& p_to) const;
	Ref<AnimationNodeStateMachineTransition> get_transition(int p_transition) const;
	String get_transition_from(int p_transition) const;
	String get_transition_to(int p_transition) const;
	int get_transition_count() const;
	bool is_transition_across_group(int p_transition) const;
	void remove_transition_by_index(const int p_transition);
	void remove_transition(const String& p_from, const String& p_to);
	void set_state_machine_type(StateMachineType p_state_machine_type);
	StateMachineType get_state_machine_type() const;
	void set_reset_ends(bool p_enable);
	bool are_ends_reset() const;
	bool can_edit_node(const String& p_name) const;
	Vector<String> get_nodes_with_transitions_from(const String& p_node) const;
	Vector<String> get_nodes_with_transitions_to(const String& p_node) const;

	AnimationNode(Kind p_kind = KIND_BASE);
	AnimationNode(NodeType p_type, bool p_three_way = false);
	explicit AnimationNode(Dimension p_dimension);
	~AnimationNode();
};

using AnimationNodeBlendNode = AnimationNode;
using AnimationNodeBlendTree = AnimationNode;
using AnimationNodeBlendSpace = AnimationNode;
using AnimationNodeStateMachine = AnimationNode;

// Per instance data, for a node.
// These get created/destroyed when the root AnimationNode is updated, so you cannot use it to store
// persistent data.
struct AnimationNodeInstance
{
	// This makes it faster to access the most commonly used parameters, since we just index an
	// array instead of doing a hash lookup. But unfortunately, these are still Variants, which are
	// quite slow, They are also pointers, which cause a level of indirection.
	//
	// In an ideal world, get_parameter and set_parameter are removed, and everything is made
	// strongly typed (without variant). But that is a ton of work, and this is a good enough
	// optimization for now.
	mutable LocalVector<AnimationNodeInstance*>
		connection_instances; // AnimationNodeInstance* | nullptr
	mutable LocalVector<real_t> track_weights;
	mutable bool blended = false;
	mutable LocalVector<int> filtered_track_indices_cache;
	mutable uint32_t filters_version = 0;
	mutable AHashMap<String, AnimationNodeInstance*>
		child_instances; // Child Name -> AnimationNodeInstance*

	// Multiple AnimationNodeInstances can share the same resource btw.
	Ref<AnimationNode> resource;

	// TODO: these fields are only used during initialization, editor, or slow paths;
	// consider moving them out of this struct.
	String path; // e.g. "parameters/node_name/sub_node_name/"

#ifdef ENABLE_ACTIVITY_TRACKING
	using Activity = Pair<uint64_t, real_t>;
	LocalVector<Activity> input_activity;
#endif

	// Cache for AnimationNodeAnimation
	Ref<Animation> cached_animation;
	uint32_t cached_animation_version = 0;

	// Macro to define all slots.
	// slot index, enum name, member name, variant type, native type
	// you can reuse slot index for different nodes if they don't overlap.
	// Just make sure you update SLOT_MAX accordingly.
#define ANIM_SLOT_LIST(X)                                                                          \
	/* Core parameters. */                                                                         \
	X(0, CURRENT_LENGTH, current_length, Variant::FLOAT, double)                                   \
	X(1, CURRENT_POSITION, current_position, Variant::FLOAT, double)                               \
	X(2, CURRENT_DELTA, current_delta, Variant::FLOAT, double)                                     \
	/* AnimationNodeTimeScale. */                                                                  \
	X(3, TIME_SCALE, scale, Variant::FLOAT, double)                                                \
	/* AnimationNodeTimeSeek. */                                                                   \
	X(3, SEEK_REQUEST, seek_request, Variant::FLOAT, double)                                       \
	/* AnimationNodeAdd2, AnimationNodeAdd3. */                                                    \
	X(3, ADD_AMOUNT, add_amount, Variant::FLOAT, double)                                           \
	/* AnimationNodeBlend2, AnimationNodeBlend3. */                                                \
	X(3, BLEND_AMOUNT, blend_amount, Variant::FLOAT, double)                                       \
	/* AnimationNodeSub2. */                                                                       \
	X(3, SUB_AMOUNT, sub_amount, Variant::FLOAT, double)                                           \
	/* AnimationNodeOneShot. */                                                                    \
	X(3, ONESHOT_TIME_TO_RESTART, time_to_restart, Variant::FLOAT, double)                         \
	X(4, ONESHOT_FADE_IN_REMAINING, fade_in_remaining, Variant::FLOAT, double)                     \
	X(5, ONESHOT_FADE_OUT_REMAINING, fade_out_remaining, Variant::FLOAT, double)                   \
	X(6, ONESHOT_ACTIVE, active, Variant::BOOL, bool)                                              \
	X(7, ONESHOT_INTERNAL_ACTIVE, internal_active, Variant::BOOL, bool)                            \
	X(8, ONESHOT_REQUEST, request, Variant::INT, int)                                              \
	/* AnimationNodeAnimation */                                                                   \
	X(3, ANIMATION_BACKWARD, backward, Variant::BOOL, bool)                                        \
	/* AnimationNodeTransition TODO: Make ref & */                                                 \
	X(3, TRANSITION_REQUEST, transition_request, Variant::STRING, String)                          \
	X(4, CURRENT_INDEX, current_index, Variant::INT, int)                                          \
	X(5, PREV_INDEX, prev_index, Variant::INT, int)                                                \
	X(6, PREV_XFADING, prev_xfading, Variant::FLOAT, double)                                       \
	X(7, CURRENT_STATE, current_state, Variant::STRING, String)                                    \
	/* AnimationNodeBlendSpace1D and AnimationNodeBlendSpace2D,                                    \
	We currently cannot do blend_position, due to type same name but different type */             \
	X(3, CLOSEST, closest, Variant::INT, int)

	enum Slot : uint8_t
	{

#define SLOT_ENUM(index, e, _member, _variant_type, _native_type) SLOT_##e = index,
		ANIM_SLOT_LIST(SLOT_ENUM)
#undef SLOT_ENUM
			SLOT_MAX = 9
	};

#define DEFINE_SET_PARAMETER_METHOD(_index, e, member, _variant_type, native_type)                 \
	_FORCE_INLINE_ void set_parameter_##member(const native_type p_value, bool p_test_only)        \
	{                                                                                              \
		if (p_test_only) {                                                                         \
			return;                                                                                \
		}                                                                                          \
		Variant& prop = *parameter_ptrs_by_slot[SLOT_##e];                                         \
		prop = p_value;                                                                            \
	}
#undef DEFINE_SET_PARAMETER_METHOD

#define DEFINE_GET_PARAMETER_METHOD(_index, e, member, _variant_type, native_type)                 \
	_FORCE_INLINE_ native_type get_parameter_##member() const                                      \
	{                                                                                              \
		return *parameter_ptrs_by_slot[SLOT_##e];                                                  \
	}
#undef DEFINE_GET_PARAMETER_METHOD

	_FORCE_INLINE_ AnimationNodeInstance* get_child_instance_by_path_or_null(
		const String& p_path)
	{
		AnimationNodeInstance** instance_ptr = child_instances.getptr(p_path);
		if (!instance_ptr) {
			return nullptr;
		}
		AnimationNodeInstance* instance = *instance_ptr;
		return instance;
	}

	_FORCE_INLINE_ AnimationNodeInstance& get_child_instance_by_path(const String& p_path)
	{
		AnimationNodeInstance** instance_ptr = child_instances.getptr(p_path);
		CRASH_COND_MSG(
			!instance_ptr, "No child instance found for path: \"" + String(p_path) + "\".");
		AnimationNodeInstance* instance = *instance_ptr;
		CRASH_COND_MSG(
			!instance, "Child instance pointer is null for path: \"" + String(p_path) + "\".");
		return *instance;
	}

	_FORCE_INLINE_ bool is_blended() const { return blended; }
};

class AnimationTree : public AnimationMixer
{
#ifndef DISABLE_DEPRECATED
public:
	enum AnimationProcessCallback
	{
		ANIMATION_PROCESS_PHYSICS,
		ANIMATION_PROCESS_IDLE,
		ANIMATION_PROCESS_MANUAL,
	};
#endif // DISABLE_DEPRECATED

private:
	Ref<AnimationNode> root_animation_node;
	NodePath advance_expression_base_node = NodePath(String("."));

	AnimationNode::ProcessState process_state;
	uint64_t process_pass = 1;
	uint64_t last_track_map_version = 0;

	bool started = true;

	friend class AnimationNode;
	mutable AHashMap<String, AnimationNodeInstance> instance_map;

	mutable bool properties_dirty = true;
	mutable bool validation_dirty = true;

	void _update_properties() const;
	void _update_connections();
	void _add_validation_error(
		const String& p_path, const String& p_error, int p_input_index = -1) const;
	void _update_properties_for_node(
		const String& p_base_path, const Ref<AnimationNode>& p_node) const;

	void _tree_changed();

	NodePath animation_player;

	void _setup_animation_player();
	void _animation_player_changed();

	virtual void _set_active(bool p_active) override;
	virtual uint32_t _get_libraries_property_usage() const override;
	void _notification(int p_what);
	VOLTAIRE_NOTIFICATION(AnimationTree, AnimationMixer)

	// Make animation instances.
	virtual bool _blend_pre_process(
		double p_delta, int p_track_count, const AHashMap<NodePath, int>& p_track_map) override;

#ifndef DISABLE_DEPRECATED
	void _set_process_callback_bind_compat_80813(AnimationProcessCallback p_mode);
	AnimationProcessCallback _get_process_callback_bind_compat_80813() const;
	void _set_tree_root_bind_compat_80813(const Ref<AnimationNode>& p_root);
	Ref<AnimationNode> _get_tree_root_bind_compat_80813() const;

	static void _bind_compatibility_methods();
#endif // DISABLE_DEPRECATED

public:
	AnimationNodeInstance& get_node_instance_by_path(const String& p_path)
	{
		AnimationNodeInstance* instance = instance_map.getptr(p_path);
		CRASH_COND_MSG(
			instance == nullptr, vformat(R"(No instance found for path "%s".)", String(p_path)));
		return *instance;
	}

	AnimationNodeInstance* get_node_instance_by_path_or_null(const String& p_path) const
	{
		return instance_map.getptr(p_path);
	}

#if TOOLS_ENABLED
	// Used in situations where instance_map is not built.
	// Intended for the editor, because its very slow.
	Ref<AnimationNode> get_animation_node_by_path(const String& p_path) const
	{
		Ref<AnimationNode> current = root_animation_node;
		int name_count = String(p_path).substr(0, String(p_path).length() - 1).count("/");
		for (int i = 0; i < name_count; i++) {
			if (current.is_null()) {
				return Ref<AnimationNode>();
			}

			String child_name = String(String(p_path).get_slicec('/', i + 1));
			current = current->get_child_by_name(child_name);
		}

		return current;
	}
#endif

	void set_animation_player(const NodePath& p_path);
	NodePath get_animation_player() const;

	void set_root_animation_node(const Ref<AnimationNode>& p_animation_node);
	Ref<AnimationNode> get_root_animation_node() const;

	void set_tree_root(const Ref<AnimationNode>& p_animation_node)
	{
		set_root_animation_node(p_animation_node);
	}
	Ref<AnimationNode> get_tree_root() const { return get_root_animation_node(); }

	void set_advance_expression_base_node(const NodePath& p_path);
	NodePath get_advance_expression_base_node() const;

	PackedStringArray get_configuration_warnings() const override;

	bool is_state_invalid() const;
	const AHashMap<String, AnimationNode::InvalidInstance>& get_invalid_instances() const;

	real_t get_connection_activity(const String& p_path, int p_connection) const;

#ifdef TOOLS_ENABLED
	String get_editor_error_message() const;
#endif

	AnimationTree();
	~AnimationTree();
};

#include "core/os/memory.hh"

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

class AnimationPlayer : public AnimationMixer
{
#ifndef DISABLE_DEPRECATED
public:
	enum AnimationProcessCallback
	{
		ANIMATION_PROCESS_PHYSICS,
		ANIMATION_PROCESS_IDLE,
		ANIMATION_PROCESS_MANUAL,
	};

	enum AnimationMethodCallMode
	{
		ANIMATION_METHOD_CALL_DEFERRED,
		ANIMATION_METHOD_CALL_IMMEDIATE,
	};
#endif // DISABLE_DEPRECATED

private:
	AHashMap<String, String> animation_next_set; // For auto advance.

	String finished_anim;

	float speed_scale = 1.0;
	double default_blend_time = 0.0;

	bool auto_capture = true;
	double auto_capture_duration = -1.0;
	Tween::TransitionType auto_capture_transition_type = Tween::TRANS_LINEAR;
	Tween::EaseType auto_capture_ease_type = Tween::EASE_IN;

	bool pb_is_enabled = false;
	String pb_animation_name;
	double pb_animation_length = 0.0;
	double pb_pos = 0.0;
	float pb_speed_scale = 1.0f;
	double pb_start_time = 0.0;
	double pb_end_time = 0.0;

	double _pb_get_start_time() const
	{
		if (pb_is_enabled && (Animation::is_less_approx(pb_start_time, 0) ||
								 Animation::is_greater_approx(pb_start_time, pb_animation_length))) {
			return 0;
		}
		return pb_start_time;
	}

	double _pb_get_end_time() const
	{
		if (pb_is_enabled && (Animation::is_less_approx(pb_end_time, 0) ||
								 Animation::is_greater_approx(pb_end_time, pb_animation_length))) {
			return pb_animation_length;
		}
		return pb_end_time;
	}
	String playback_assigned;
	bool playback_seeked = false;
	bool playback_internal_seeked = false;
	bool playback_started = false;

	using BlendKey = Pair<String, String>;

	HashMap<BlendKey, double> blend_times;

	List<String> playback_queue;
	bool end_reached = false;
	bool end_notify = false;

	String autoplay;

	bool movie_quit_on_finish = false;
	bool clear_cache_on_stop = true;

	void _play(const String& p_name, double p_custom_blend = -1, float p_custom_scale = 1.0,
		bool p_from_end = false);
	void _capture(const String& p_name, bool p_from_end = false, double p_duration = -1.0,
		Tween::TransitionType p_trans_type = Tween::TRANS_LINEAR,
		Tween::EaseType p_ease_type = Tween::EASE_IN);
	void _process_playback_data(double p_delta, float p_blend, bool p_seeked,
		bool p_internal_seeked, bool p_started);
	void _blend_playback_data(double p_delta, bool p_started);
	void _stop_internal(bool p_reset, bool p_keep_state);
	void _check_immediately_after_start();

	float get_current_blend_amount();

	bool playing = false;

protected:
	void _notification(int p_what);
	VOLTAIRE_NOTIFICATION(AnimationPlayer, AnimationMixer)

	// Make animation instances.
	virtual void _blend_capture(double p_delta) override;
	virtual bool _blend_pre_process(
		double p_delta, int p_track_count, const AHashMap<NodePath, int>& p_track_map) override;
	virtual void _blend_post_process() override;

	virtual void _animation_changed(const String& p_name) override;
	virtual void _animation_removed(const String& p_name, const String& p_library) override;
	virtual void _rename_animation(const String& p_from_name, const String& p_to_name);

#ifndef DISABLE_DEPRECATED
	void _set_process_callback_bind_compat_80813(AnimationProcessCallback p_mode);
	AnimationProcessCallback _get_process_callback_bind_compat_80813() const;
	void _set_method_call_mode_bind_compat_80813(AnimationMethodCallMode p_mode);
	AnimationMethodCallMode _get_method_call_mode_bind_compat_80813() const;
	void _set_root_bind_compat_80813(const NodePath& p_root);
	NodePath _get_root_bind_compat_80813() const;
	void _seek_bind_compat_80813(double p_time, bool p_update = false);
	void _play_bind_compat_84906(const String& p_name = String(), double p_custom_blend = -1,
		float p_custom_scale = 1.0, bool p_from_end = false);
	void _play_backwards_bind_compat_84906(
		const String& p_name = String(), double p_custom_blend = -1);

	Vector<String> _get_queue_bind_compat_110767();
	String _get_current_animation_bind_compat_110767() const;
	void _set_current_animation_bind_compat_110767(const String& p_animation);
	String _get_assigned_animation_bind_compat_110767() const;
	void _set_assigned_animation_bind_compat_110767(const String& p_animation);
	String _get_autoplay_bind_compat_110767() const;
	void _set_autoplay_bind_compat_110767(const String& p_name);

	static void _bind_compatibility_methods();
#endif // DISABLE_DEPRECATED

public:
	void animation_set_next(const String& p_animation, const String& p_next);
	String animation_get_next(const String& p_animation) const;

	void set_blend_time(const String& p_animation1, const String& p_animation2, double p_time);
	double get_blend_time(const String& p_animation1, const String& p_animation2) const;

	void set_default_blend_time(double p_default);
	double get_default_blend_time() const;

	void set_auto_capture(bool p_auto_capture);
	bool is_auto_capture() const;
	void set_auto_capture_duration(double p_auto_capture_duration);
	double get_auto_capture_duration() const;
	void set_auto_capture_transition_type(Tween::TransitionType p_auto_capture_transition_type);
	Tween::TransitionType get_auto_capture_transition_type() const;
	void set_auto_capture_ease_type(Tween::EaseType p_auto_capture_ease_type);
	Tween::EaseType get_auto_capture_ease_type() const;

#ifdef TOOLS_ENABLED
	void get_argument_options(
		const String& p_function, int p_idx, List<String>* r_options) const override;
#endif

	void play(const String& p_name = String(), double p_custom_blend = -1,
		float p_custom_scale = 1.0, bool p_from_end = false);
	void play_section_with_markers(const String& p_name = String(),
		const String& p_start_marker = String(), const String& p_end_marker = String(),
		double p_custom_blend = -1, float p_custom_scale = 1.0, bool p_from_end = false);
	void play_section(const String& p_name = String(), double p_start_time = -1,
		double p_end_time = -1, double p_custom_blend = -1, float p_custom_scale = 1.0,
		bool p_from_end = false);
	void play_backwards(const String& p_name = String(), double p_custom_blend = -1);
	void play_section_with_markers_backwards(const String& p_name = String(),
		const String& p_start_marker = String(), const String& p_end_marker = String(),
		double p_custom_blend = -1);
	void play_section_backwards(const String& p_name = String(), double p_start_time = -1,
		double p_end_time = -1, double p_custom_blend = -1);
	void play_with_capture(const String& p_name = String(), double p_duration = -1.0,
		double p_custom_blend = -1, float p_custom_scale = 1.0, bool p_from_end = false,
		Tween::TransitionType p_trans_type = Tween::TRANS_LINEAR,
		Tween::EaseType p_ease_type = Tween::EASE_IN);
	void queue(const String& p_name);
	void clear_queue();
	void pause();
	void stop(bool p_keep_state = false);
	bool is_playing() const;
	String get_current_animation() const;
	void set_current_animation(const String& p_animation);
	String get_assigned_animation() const;
	void set_assigned_animation(const String& p_animation);
	bool is_valid() const;

	void set_speed_scale(float p_speed);
	float get_speed_scale() const;
	float get_playing_speed() const;

	void set_autoplay(const String& p_name);
	String get_autoplay() const;

	void set_movie_quit_on_finish_enabled(bool p_enabled);
	bool is_movie_quit_on_finish_enabled() const;

	void set_clear_cache_on_stop_enabled(bool p_enabled);
	bool is_clear_cache_on_stop_enabled() const;

	void seek_internal(double p_time, bool p_update = false, bool p_update_only = false,
		bool p_is_internal_seek = false);
	void seek(double p_time, bool p_update = false, bool p_update_only = false);

	double get_current_animation_position() const;
	double get_current_animation_length() const;

	void set_section_with_markers(
		const String& p_start_marker = String(), const String& p_end_marker = String());
	void set_section(double p_start_time = -1, double p_end_time = -1);
	void reset_section();

	double get_section_start_time() const;
	double get_section_end_time() const;
	bool has_section() const;

	virtual void advance(double p_time) override;

	AnimationPlayer();
	~AnimationPlayer();
};
#include "core/io/ip.hh"
#include "core/io/net_socket.hh"

class MultiplayerAPI : public RefCounted
{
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
#include "core/os/mutex.hh"
#include "core/string/ustring.hh"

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
class Viewport;
class Window;

#ifndef _3D_DISABLED
class Node3D;
#endif

class SceneTreeTimer : public RefCounted
{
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
	friend class CanvasItem;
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

#include "scene/main/scene_canvas_mesh.hh"
#include "scene/main/scene_nodes_2d_3d.hh"
#include "scene/main/scene_nodes_3d_gui.hh"
#include "scene/main/scene_gui_controls.hh"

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

#endif // SCENE_TREE_H
