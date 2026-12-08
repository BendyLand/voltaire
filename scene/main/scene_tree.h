/**************************************************************************/
/*  scene_tree.h                                                          */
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

#include "servers/display/display_server.h"

#include <array>
#include <cstdlib>
#include <tuple>
#include "core/os/os.h"
#include "core/io/ip.h"
#include "core/io/ip.h"
#include "core/io/ip.h"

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
#include "core/os/os.h"
#include <utility>



#ifndef MEM_UNIQUE_PTR_H
#define MEM_UNIQUE_PTR_H

#include <memory>
#include <utility>
#include "core/os/memory.h"

template <typename T> struct MemDeleter
{
	void operator()(T* p) const
	{
		if (p) {
			memdelete(p);
		}
	}
};

template <typename T> using mem_unique_ptr = std::unique_ptr<T, MemDeleter<T>>;

template <typename T, typename... Args> mem_unique_ptr<T> mem_make_unique(Args&&... p_args)
{
	return mem_unique_ptr<T>(memnew(T(std::forward<Args>(p_args)...)));
}

#endif // MEM_UNIQUE_PTR_H

class PackedScene;
#include "core/os/memory.h"
#include "core/string/ustring.h"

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

#include "core/io/ip.h"
#include "core/typedefs.h"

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

	using NodeData = Pair<std::array<int, 6>, Pair<Vector<int>, Vector<int>>>;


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

#include "core/io/file_access.h"
#include "core/io/net_socket.h"
#include "core/io/ip.h"

class ResourceLoaderText
{
public:
	enum
	{
		// Version 2: Changed names for Basis, AABB, Vectors, etc.
		// Version 3: New string ID for ext/subresources, breaks forward compat.
		// Version 4: PackedByteArray can be base64 encoded, and PackedVector4Array was added.
		FORMAT_VERSION = 4,
		// For compat, save as version 3 if not using PackedVector4Array or no big PackedByteArray.
		FORMAT_VERSION_COMPAT = 3,
	};

private:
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

	friend class ResourceFormatLoaderText;
	friend
 class ResourceFormatSaverText;

	Error error = OK;

	Ref<Resource> resource;

public:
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

class ResourceFormatLoaderText : public ResourceFormatLoader
{
public:
	virtual Ref<Resource> load(const String& p_path, const String& p_original_path = "",
		Error* r_error = nullptr, bool p_use_sub_threads = false, float* r_progress = nullptr,
		CacheMode p_cache_mode = CACHE_MODE_REUSE) override;
	virtual void get_recognized_extensions_for_type(
		const String& p_type, List<String>* p_extensions) const override;
	virtual void get_recognized_extensions(List<String>* p_extensions) const override;
	virtual bool handles_type(const String& p_type) const override;
	virtual void get_classes_used(const String& p_path, HashSet<String>* r_classes) override;

	virtual String get_resource_type(const String& p_path) const override;
	virtual String get_resource_script_class(const String& p_path) const override;
	virtual ResourceUID::ID get_resource_uid(const String& p_path) const override;
	virtual bool has_custom_uid_support() const override;
	virtual void get_dependencies(
		const String& p_path, List<String>* p_dependencies, bool p_add_types = false) override;
	virtual Error rename_dependencies(
		const String& p_path, const HashMap<String, String>& p_map) override;

	ResourceFormatLoaderText() = default;
};


class ResourceFormatSaverText : public ResourceFormatSaver
{
public:
	virtual Error save(
		const Ref<Resource>& p_resource, const String& p_path, uint32_t p_flags = 0) override;
	virtual Error set_uid(const String& p_path, ResourceUID::ID p_uid) override;
	virtual bool recognize(const Ref<Resource>& p_resource) const override;
	virtual void get_recognized_extensions(
		const Ref<Resource>& p_resource, List<String>* p_extensions) const override;

	ResourceFormatSaverText() = default;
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

#include <memory>
#include "core/io/ip.h"
#include "core/string/ustring.h"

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

#include "core/io/ip.h"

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

	using PlaybackInfo = std::tuple<double, double, double, double, bool, bool, Animation::LoopedFlag, real_t, LocalVector<real_t>*>;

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
		Ref<AudioStreamPolyphonic> audio_stream;
		Ref<AudioStreamPlaybackPolyphonic> audio_stream_playback;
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

class AnimationNodeBlendTree;
class AnimationTree;
struct AnimationNodeInstance;

class AnimationNode : public Resource
{
public:
	friend class AnimationTree;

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

	bool closable = false;
	LocalVector<String> inputs;
	HashSet<NodePath> filter;
	bool filter_enabled = false;

	// To propagate information from upstream for use in estimation of playback progress.
	// These values must be taken from the result of blend_node() or blend_input() and must be
	// essentially read-only. For example, if you want to change the position, you need to change
	// the pi.time value of PlaybackInfo passed to blend_input(pi) and get the result.
	using NodeTimeInfo = std::tuple<double, double, double, Animation::LoopMode, bool, bool>;
	static _FORCE_INLINE_ bool _nti_is_looping(const NodeTimeInfo& p_nti)
	{
		return std::get<3>(p_nti) != Animation::LOOP_NONE;
	}
	static _FORCE_INLINE_ double _nti_get_remain(const NodeTimeInfo& p_nti, bool p_break_loop = false)
	{
		if ((_nti_is_looping(p_nti) && !p_break_loop) || std::get<5>(p_nti)) {
			return HUGE_LENGTH;
		}
		if (_nti_is_looping(p_nti) && p_break_loop && std::get<4>(p_nti)) {
			return 0;
		}
		double remain = std::get<0>(p_nti) - std::get<1>(p_nti);
		if (Math::is_zero_approx(remain)) {
			return 0;
		}
		return remain;
	}

	using InputError = Pair<int, String>;
	using InvalidInstance = Pair<LocalVector<String>, LocalVector<InputError>>;

	// Temporary state for blending process which needs to be started in the AnimationTree, pass
	// through the AnimationNodes, and then return to the AnimationTree.
	using ProcessState = std::tuple<AnimationTree*, const AHashMap<NodePath, int>*, bool, bool, bool, AHashMap<String, InvalidInstance>, uint64_t>;

	// For performance ProcessState needs to be passed down,
	// but the scripting api was already exposed before this optimization was made.
	// So to keep compatibility, we need this internal state, so that the scripting api can continue
	// working as before. It also must be thread_local, because multiple AnimationTrees can be
	// processed in different threads.
	static thread_local ProcessState* tls_process_state;
	static thread_local AnimationNodeInstance* current_instance;

public:
	void _update_filter_cache(
		const ProcessState& p_process_state, const AnimationNodeInstance& p_instance);

	friend class AnimationNodeBlendTree;

	virtual void validate_node(const AnimationTree* p_tree, const String& p_path) const {}

	// The time information is passed from upstream to downstream by
	// AnimationMixer::PlaybackInfo::p_playback_info until AnimationNodeAnimation processes it.
	// Conversely, AnimationNodeAnimation returns the processed result as NodeTimeInfo from
	// downstream to upstream.
	NodeTimeInfo _blend_node(ProcessState& p_process_state, AnimationNodeInstance& p_instance,
		AnimationNodeInstance& p_other, AnimationMixer::PlaybackInfo p_playback_info,
		FilterAction p_filter = FILTER_IGNORE, bool p_sync = true, bool p_test_only = false,
		real_t* r_activity = nullptr);
	NodeTimeInfo _pre_process(ProcessState& p_process_state, AnimationNodeInstance& p_instance,
		const AnimationMixer::PlaybackInfo& p_playback_info, bool p_test_only = false);

protected:
	bool root_node = false;
	bool sync = false;
	StateEndpoint endpoint_type = ENDPOINT_NONE;

	void _add_node(const Ref<AnimationNode>& p_node);
	void _remove_node(const Ref<AnimationNode>& p_node);
	virtual void _tree_changed();

	String current_length = "current_length";
	String current_position = "current_position";
	String current_delta = "current_delta";

	// Virtualizing for especially AnimationNodeAnimation needs to take "backward" into account.
	_FORCE_INLINE_ virtual double get_process_delta(AnimationNodeInstance& p_instance,
		const AnimationMixer::PlaybackInfo& p_playback_info) const
	{
		return std::get<1>(p_playback_info);
	}

	virtual NodeTimeInfo _process(ProcessState& p_process_state, AnimationNodeInstance& p_instance,
		const AnimationMixer::PlaybackInfo& p_playback_info,
		bool p_test_only = false); // Main process.

	void blend_animation(ProcessState& p_process_state, AnimationNodeInstance& p_instance,
		const String& p_animation, AnimationMixer::PlaybackInfo& p_playback_info);
	NodeTimeInfo blend_node(ProcessState& p_process_state, AnimationNodeInstance& p_instance,
		AnimationNodeInstance* p_other, const AnimationMixer::PlaybackInfo& p_playback_info,
		FilterAction p_filter = FILTER_IGNORE, bool p_sync = true, bool p_test_only = false);
	NodeTimeInfo blend_input(ProcessState& p_process_state, AnimationNodeInstance& p_instance,
		int p_input, const AnimationMixer::PlaybackInfo& p_playback_info,
		FilterAction p_filter = FILTER_IGNORE, bool p_sync = true, bool p_test_only = false);

	// Bind-able methods to expose for compatibility, moreover AnimationMixer::PlaybackInfo is not
	// exposed.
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

private:
	mutable uint32_t filters_version = 1;
	void _mark_filters_dirty();

public:
	virtual bool is_parameter_read_only(const String& p_parameter) const;

	using ChildNode = Pair<String, Ref<AnimationNode>>;

	virtual void get_child_nodes(LocalVector<ChildNode>* r_child_nodes);

	virtual String get_caption() const;

	virtual bool add_input(const String& p_name);
	virtual void remove_input(int p_index);
	virtual bool set_input_name(int p_input, const String& p_name);
	virtual String get_input_name(int p_input) const;
	int get_input_count() const;
	int find_input(const String& p_name) const;

	void set_filter_path(const NodePath& p_path, bool p_enable);
	bool is_path_filtered(const NodePath& p_path) const;

	void set_filter_enabled(bool p_enable);
	bool is_filter_enabled() const;

	void set_deletable(bool p_closable);
	bool is_deletable() const;

	bool is_process_testing() const;

	virtual bool has_filter() const;

#ifdef TOOLS_ENABLED
	virtual void get_argument_options(
		const String& p_function, int p_idx, List<String>* r_options) const;
#endif

	bool is_root_node() const { return root_node; }

	virtual void set_use_sync(bool p_sync);
	virtual bool is_using_sync() const;

	void set_endpoint_type(StateEndpoint p_endpoint)
	{
		endpoint_type = p_endpoint;
		if (p_endpoint != ENDPOINT_NONE) {
			root_node = true;
		}
	}
	StateEndpoint get_endpoint_type() const { return endpoint_type; }

	virtual Ref<AnimationNode> get_child_by_name(const String& p_name) const;
	Ref<AnimationNode> find_node_by_path(const String& p_name) const;

	AnimationNode();
};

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

	// TODO: these fields are like only used during initialization, or editor, or already slow
	// paths. Consider moving them out of this struct.
	// AnimationNodeInstance *parent = nullptr;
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

class AnimationNodeBlendNode final : public AnimationNode
{
public:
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

	static LocalVector<String> (*get_editable_animation_list)();

private:
	NodeType node_type = NODE_ANIMATION;

	// NODE_ANIMATION
	String backward = "backward"; // Only used by pingpong animation.
	String animation;
	mutable uint32_t animation_version = 1;
	PlayMode play_mode = PLAY_MODE_FORWARD;
	bool advance_on_start = false;
	bool use_custom_timeline = false;
	double timeline_length = 1.0;
	Animation::LoopMode loop_mode = Animation::LOOP_NONE;
	bool stretch_time_scale = true;
	double start_offset = 0.0;

	// NODE_ONESHOT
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

	// NODE_ADD / NODE_BLEND / NODE_SUB
	String add_amount = PNAME("add_amount");
	String blend_amount = PNAME("blend_amount");
	String sub_amount = PNAME("sub_amount");
	bool three_way = false;

	// NODE_TIME_SCALE / NODE_TIME_SEEK
	String scale = PNAME("scale");
	String seek_request = PNAME("seek_request");
	bool explicit_elapse = true;

	// NODE_TRANSITION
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

	void _update_animation_cache(AnimationTree* p_tree, AnimationNodeInstance& p_instance) const;

public:
	NodeType get_node_type() const { return node_type; }
	bool is_three_way() const { return three_way; }

	virtual void validate_node(
		const AnimationTree* p_tree, const String& p_path) const override;
	virtual bool is_parameter_read_only(const String& p_parameter) const override;
	virtual String get_caption() const override;
	virtual bool has_filter() const override;

	_FORCE_INLINE_ virtual double get_process_delta(AnimationNodeInstance& p_instance,
		const AnimationMixer::PlaybackInfo& p_playback_info) const override
	{
		return std::get<1>(p_playback_info);
	}

	virtual NodeTimeInfo _process(ProcessState& p_process_state, AnimationNodeInstance& p_instance,
		const AnimationMixer::PlaybackInfo& p_playback_info, bool p_test_only = false) override;

	// NODE_ANIMATION API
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

	// NODE_ONESHOT API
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

	// NODE_TIME_SEEK API
	void set_explicit_elapse(bool p_enable);
	bool is_explicit_elapse() const;

	// NODE_TRANSITION API
	void set_input_count(int p_inputs);
	virtual bool add_input(const String& p_name) override;
	virtual void remove_input(int p_index) override;
	virtual bool set_input_name(int p_input, const String& p_name) override;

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

	void set_allow_transition_to_self(bool p_enable);
	bool is_allow_transition_to_self() const;

	AnimationNodeBlendNode(NodeType p_type = NODE_ANIMATION, bool p_three_way = false);
};

class AnimationNodeBlendTree final : public AnimationNode
{
	using Node = Pair<Ref<AnimationNode>, Pair<Vector2, LocalVector<String>>>;

	AHashMap<String, Node> nodes;

	Vector2 graph_offset;

	void _child_node_changed(const String& p_node);

	void _initialize_node_tree();

protected:
	virtual void _tree_changed() override;

	virtual void reset_state() override;

public:
	enum ConnectionError
	{
		CONNECTION_OK,
		CONNECTION_ERROR_NO_INPUT,
		CONNECTION_ERROR_NO_INPUT_INDEX,
		CONNECTION_ERROR_NO_OUTPUT,
		CONNECTION_ERROR_SAME_NODE,
		CONNECTION_ERROR_CONNECTION_EXISTS,
		// no need to check for cycles due to tree topology
	};

	virtual void validate_node(
		const AnimationTree* p_tree, const String& p_path) const override;

	void add_node(const String& p_name, const Ref<AnimationNode>& p_node,
		const Vector2& p_position = Vector2());
	Ref<AnimationNode> get_node(const String& p_name) const;
	void remove_node(const String& p_name);
	void rename_node(const String& p_name, const String& p_new_name);
	bool has_node(const String& p_name) const;
	const LocalVector<String>* get_node_connection_array(const String& p_name) const;

	void set_node_position(const String& p_node, const Vector2& p_position);
	Vector2 get_node_position(const String& p_node) const;

	virtual void get_child_nodes(LocalVector<ChildNode>* r_child_nodes) override;

	void connect_node(
		const String& p_input_node, int p_input_index, const String& p_output_node);
	void disconnect_node(const String& p_node, int p_input_index);

	ConnectionError can_connect_node(
		const String& p_input_node, int p_input_index, const String& p_output_node) const;

	virtual String get_caption() const override;
	virtual NodeTimeInfo _process(ProcessState& p_process_state, AnimationNodeInstance& p_instance,
		const AnimationMixer::PlaybackInfo& p_playback_info, bool p_test_only = false) override;

	LocalVector<String> get_node_list() const;

	void set_graph_offset(const Vector2& p_graph_offset);
	Vector2 get_graph_offset() const;

	virtual Ref<AnimationNode> get_child_by_name(const String& p_name) const override;

#ifdef TOOLS_ENABLED
	virtual void get_argument_options(
		const String& p_function, int p_idx, List<String>* r_options) const override;
#endif

	AnimationNodeBlendTree();
	~AnimationNodeBlendTree() = default;
};

#include "core/os/memory.h"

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
#include "core/io/ip.h"
#include "core/io/net_socket.h"

class MultiplayerPeer : public PacketPeer
{
public:
	enum TransferMode
	{
		TRANSFER_MODE_UNRELIABLE,
		TRANSFER_MODE_UNRELIABLE_ORDERED,
		TRANSFER_MODE_RELIABLE
	};

protected:

private:
	int transfer_channel = 0;
	TransferMode transfer_mode = TRANSFER_MODE_RELIABLE;
	bool refuse_connections = false;

public:
	enum
	{
		TARGET_PEER_BROADCAST = 0,
		TARGET_PEER_SERVER = 1
	};

	enum ConnectionStatus
	{
		CONNECTION_DISCONNECTED,
		CONNECTION_CONNECTING,
		CONNECTION_CONNECTED,
	};

	virtual void set_transfer_channel(int p_channel);
	virtual int get_transfer_channel() const;
	virtual void set_transfer_mode(TransferMode p_mode);
	virtual TransferMode get_transfer_mode() const;
	virtual void set_refuse_new_connections(bool p_enable);
	virtual bool is_refusing_new_connections() const;
	virtual bool is_server_relay_supported() const;

	virtual void set_target_peer(int p_peer_id) = 0;

	virtual int get_packet_peer() const = 0;
	virtual TransferMode get_packet_mode() const = 0;
	virtual int get_packet_channel() const = 0;

	virtual void disconnect_peer(int p_peer, bool p_force = false) = 0;

	virtual bool is_server() const = 0;

	virtual void poll() = 0;
	virtual void close() = 0;

	virtual int get_unique_id() const = 0;

	virtual ConnectionStatus get_connection_status() const = 0;

	uint32_t generate_unique_id() const;
};

class MultiplayerAPI : public RefCounted
{
private:
	static String default_interface;
	Ref<MultiplayerPeer> multiplayer_peer;
	MultiplayerPeer::ConnectionStatus last_connection_status =
		MultiplayerPeer::CONNECTION_DISCONNECTED;
	uint64_t auth_timeout = 3000;
	HashSet<int> connected_peers;
	int remote_sender_id = 0;
	int remote_sender_override = 0;
	Vector<uint8_t> packet_cache;
	NodePath root_path;
	bool allow_object_decoding = false;
	bool server_relay = true;
	Ref<StreamPeerBuffer> relay_buffer;
	int sync_mtu = 1350;
	int delta_mtu = 65535;

	Error _send(const uint8_t* p_packet, int p_packet_len);
	void _process_packet(int p_from, const uint8_t* p_packet, int p_packet_len);
	void _process_raw(int p_from, const uint8_t* p_packet, int p_packet_len);
	void _process_sys(int p_from, const uint8_t* p_packet, int p_packet_len,
		MultiplayerPeer::TransferMode p_mode, int p_channel);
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
	void set_multiplayer_peer(const Ref<MultiplayerPeer>& p_peer);
	Ref<MultiplayerPeer> get_multiplayer_peer();
	int get_unique_id();
	Vector<int> get_peer_ids();
	int get_remote_sender_id() const;

	bool has_multiplayer_peer() { return get_multiplayer_peer().is_valid(); }
	bool is_server() { return get_unique_id() == MultiplayerPeer::TARGET_PEER_SERVER; }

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
	Error send_bytes(Vector<uint8_t> p_data, int p_to = MultiplayerPeer::TARGET_PEER_BROADCAST,
		MultiplayerPeer::TransferMode p_mode = MultiplayerPeer::TRANSFER_MODE_RELIABLE,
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
#include "core/os/mutex.h"
#include "core/string/ustring.h"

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

class ArrayMesh;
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

	using ProcessGroup = Pair<Pair<Vector<Node*>, Vector<Node*>>, Pair<std::array<bool, 3>, Pair<Node*, uint64_t>>>;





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
		Ref<ArrayMesh> debug_contact_mesh;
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
	static Ref<ArrayMesh> get_debug_contact_mesh();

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

protected:
	void _notification(int p_what);
	VOLTAIRE_NOTIFICATION(Timer, Node)

private:
	TimeoutCallback timeout_callback = nullptr;
	void* timeout_user_data = nullptr;
	TimerProcessCallback timer_process_callback = TIMER_PROCESS_IDLE;
	void _set_process(bool p_process, bool p_force = false);
};

#include "core/io/ip.h"
#include "core/io/net_socket.h"
#include "core/templates/rb_set.h"

class Node;
class MultiplayerSynchronizer;

class OfflineMultiplayerPeer final : public MultiplayerPeer
{
public:
	virtual int get_available_packet_count() const override { return 0; }

	virtual Error get_packet(const uint8_t** r_buffer, int& r_buffer_size) override
	{
		*r_buffer = nullptr;
		r_buffer_size = 0;
		return OK;
	}

	virtual Error put_packet(const uint8_t* p_buffer, int p_buffer_size) override { return OK; }

	virtual int get_max_packet_size() const override { return 0; }

	virtual void set_target_peer(int p_peer_id) override {}

	virtual int get_packet_peer() const override { return 0; }

	virtual TransferMode get_packet_mode() const override { return TRANSFER_MODE_RELIABLE; }

	virtual int get_packet_channel() const override { return 0; }

	virtual void disconnect_peer(int p_peer, bool p_force = false) override {}

	virtual bool is_server() const override { return true; }

	virtual void poll() override {}

	virtual void close() override {}

	virtual int get_unique_id() const override { return TARGET_PEER_SERVER; }

	virtual ConnectionStatus get_connection_status() const override { return CONNECTION_CONNECTED; }
};

class SceneReplicationConfig final : public Resource
{
public:
	enum ReplicationMode
	{
		REPLICATION_MODE_NEVER,
		REPLICATION_MODE_ALWAYS,
		REPLICATION_MODE_ON_CHANGE,
	};

private:
	using ReplicationProperty = Pair<NodePath, Pair<bool, ReplicationMode>>;

	List<ReplicationProperty> properties;
	List<ReplicationProperty>::Element* _find_prop(const NodePath& p_path)
	{
		for (List<ReplicationProperty>::Element* E = properties.front(); E; E = E->next()) {
			if (E->get().first == p_path) {
				return E;
			}
		}
		return nullptr;
	}
	List<NodePath> spawn_props;
	List<NodePath> sync_props;
	List<NodePath> watch_props;
	bool dirty = false;

	void _update();

public:
	virtual void reset_state() override; // Required since we use variable amount of properties.

	void add_property(const NodePath& p_path, int p_index = -1);
	void remove_property(const NodePath& p_path);
	bool has_property(const NodePath& p_path) const;

	int property_get_index(const NodePath& p_path) const;
	bool property_get_spawn(const NodePath& p_path);
	void property_set_spawn(const NodePath& p_path, bool p_enabled);

	bool property_get_sync(const NodePath& p_path);
	void property_set_sync(const NodePath& p_path, bool p_enabled);

	bool property_get_watch(const NodePath& p_path);
	void property_set_watch(const NodePath& p_path, bool p_enabled);

	ReplicationMode property_get_replication_mode(const NodePath& p_path);
	void property_set_replication_mode(const NodePath& p_path, ReplicationMode p_mode);

	const List<NodePath>& get_spawn_properties();
	const List<NodePath>& get_sync_properties();
	const List<NodePath>& get_watch_properties();

	SceneReplicationConfig() {}
};


#include "core/string/ustring.h"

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
class Window;
class World2D;

class CanvasItem : public Node
{
	friend class CanvasLayer;
	friend class Node2D;

public:
	using DrawCallback = void (*)(CanvasItem*);
    DrawCallback draw_callback = nullptr;

	RID canvas_item;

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

private:
	mutable SelfList<Node> xform_change{this};

	String canvas_group;

	CanvasLayer* canvas_layer = nullptr;

	Color modulate = Color(1, 1, 1, 1);
	Color self_modulate = Color(1, 1, 1, 1);


	int light_mask = 1;
	uint32_t visibility_layer = 1;

	int z_index = 0;
	bool z_relative = true;
	bool y_sort_enabled = false;

	static constexpr int DEFAULT_FONT_SIZE = 16; // Keep synced with font.h.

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
	OversamplingWithScale oversampling_with_scale = OVERSAMPLING_WITH_SCALE_PARENT_NODE;
	double oversampling_override = -1.0;
	bool is_oversampling_with_scale_cache = false;
	double oversampling_override_cache = -1.0;

	void _update_oversampling(bool p_propagate = false);
	bool _is_oversampling_with_scale() const;

	ClipChildrenMode clip_children_mode = CLIP_CHILDREN_DISABLED;

	mutable RSE::CanvasItemTextureFilter texture_filter_cache =
		RSE::CANVAS_ITEM_TEXTURE_FILTER_LINEAR;
	mutable RSE::CanvasItemTextureRepeat texture_repeat_cache =
		RSE::CANVAS_ITEM_TEXTURE_REPEAT_DISABLED;
	TextureFilter texture_filter = TEXTURE_FILTER_PARENT_NODE;
	TextureRepeat texture_repeat = TEXTURE_REPEAT_PARENT_NODE;

	Ref<Material> material;

	mutable Transform2D global_transform;
	mutable MTFlag global_invalid;

	_FORCE_INLINE_ bool _is_global_invalid() const
	{
		return is_group_processing() ? global_invalid.mt.is_set() : global_invalid.st;
	}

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

	static CanvasItem* current_item_drawn;
	friend class Viewport;
	void _refresh_texture_repeat_cache() const;
	void _update_texture_repeat_changed(bool p_propagate);
	void _refresh_texture_filter_cache() const;
	void _update_texture_filter_changed(bool p_propagate);

	void _notify_transform_deferred();
	const String* _instance_shader_parameter_get_remap(const String& p_name) const;

protected:
#ifdef TOOLS_ENABLED
	bool _property_can_revert(const String& p_name) const;
#endif

	virtual void _physics_interpolated_changed() override;

	virtual void _update_self_texture_repeat(RSE::CanvasItemTextureRepeat p_texture_repeat);
	virtual void _update_self_texture_filter(RSE::CanvasItemTextureFilter p_texture_filter);

	void item_rect_changed(bool p_size_changed = true);

	void set_canvas_item_use_identity_transform(bool p_enable);

	void _notification(int p_what);
	VOLTAIRE_NOTIFICATION(CanvasItem, Node)
	static void _bind_methods();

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

	_FORCE_INLINE_ void set_hide_clip_children(bool p_value) { hide_clip_children = p_value; }

public:
	bool drawing = false;
	enum
	{
		NOTIFICATION_TRANSFORM_CHANGED = 2000, // Keep in sync with SceneTree.
		NOTIFICATION_DRAW = 30,
		NOTIFICATION_VISIBILITY_CHANGED = 31,
		NOTIFICATION_ENTER_CANVAS = 32,
		NOTIFICATION_EXIT_CANVAS = 33,
		NOTIFICATION_LOCAL_TRANSFORM_CHANGED = 35,
		NOTIFICATION_WORLD_2D_CHANGED = 36,
	};

	/* EDITOR AND DEBUGGING */

#ifdef TOOLS_ENABLED
	// Save and restore a CanvasItem state

	// Used to move the node
	virtual void _edit_set_position(const Point2& p_position);
	virtual Point2 _edit_get_position() const;

	// Used to scale the node
	virtual void _edit_set_scale(const Size2& p_scale);
	virtual Size2 _edit_get_scale() const;

	// Used to rotate the node
	virtual bool _edit_use_rotation() const { return false; }

	virtual void _edit_set_rotation(real_t p_rotation) {}

	virtual real_t _edit_get_rotation() const { return 0.0; }

	// Used to resize/move the node
	virtual void _edit_set_rect(const Rect2& p_rect) {}

	virtual Size2 _edit_get_minimum_size() const { return Size2(-1, -1); } // LOOKS WEIRD

	// Used to set a pivot
	virtual bool _edit_use_pivot() const { return false; }

	virtual void _edit_set_pivot(const Point2& p_pivot) {}

	virtual Point2 _edit_get_pivot() const { return Point2(); }

	virtual Transform2D _edit_get_transform() const;
#endif // TOOLS_ENABLED

#ifdef DEBUG_ENABLED
	// Those need to be available in debug runtime, to allow for node selection.

	// Select the node.
	virtual bool _edit_is_selected_on_click(const Point2& p_point, double p_tolerance) const;

	// Used to resize/move the node.
	virtual bool _edit_use_rect() const
	{
		return false;
	} // Maybe replace with _edit_get_editmode().

	virtual Rect2 _edit_get_rect() const { return Rect2(0, 0, 0, 0); }
#endif // DEBUG_ENABLED

	void update_draw_order();

	/* VISIBILITY */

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

	/* ORDERING */

	virtual void set_z_index(int p_z);
	int get_z_index() const;
	int get_effective_z_index() const;

	void set_z_as_relative(bool p_enabled);
	bool is_z_relative() const;

	virtual void set_y_sort_enabled(bool p_enabled);
	virtual bool is_y_sort_enabled() const;

	/* DRAWING API */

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

	static CanvasItem* get_current_item_drawn();

	/* RECT / TRANSFORM */

	void set_as_top_level(bool p_top_level);
	bool is_set_as_top_level() const;

	void set_draw_behind_parent(bool p_enable);
	bool is_draw_behind_parent_enabled() const;

	CanvasItem* get_parent_item() const;

	virtual Transform2D get_transform() const;

	virtual Transform2D get_global_transform() const;
	virtual Transform2D get_global_transform_const() const;
	virtual Transform2D get_global_transform_with_canvas() const;
	virtual Transform2D get_screen_transform() const;

	CanvasItem* get_top_level() const;

	_FORCE_INLINE_ RID get_canvas_item() const { return canvas_item; }

	void set_block_transform_notify(bool p_enable);
	bool is_block_transform_notify_enabled() const;

	Transform2D get_canvas_transform() const;
	Transform2D get_viewport_transform() const;
	Rect2 get_viewport_rect() const;
	RID get_viewport_rid() const;
	RID get_canvas() const;
	Ref<World2D> get_world_2d() const;

	virtual void set_material(const Ref<Material>& p_material);
	Ref<Material> get_material() const;

	virtual void set_use_parent_material(bool p_use_parent_material);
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

	// Used by control nodes to retrieve the parent's anchorable area
	virtual Rect2 get_anchorable_rect() const { return Rect2(0, 0, 0, 0); }

	int get_canvas_layer() const;
	CanvasLayer* get_canvas_layer_node() const;

	virtual PackedStringArray get_configuration_warnings() const override;

	CanvasItem();
	~CanvasItem();
};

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

class Label;
class Panel;
class ThemeContext;
class ThemeOwner;
class Viewport;
struct Transform2D;

class Control : public CanvasItem
{
#ifdef TOOLS_ENABLED
	bool saving = false;
#endif // TOOLS_ENABLED

public:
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

	// Keep synced with InputClassEnums and DisplayServerEnums enums.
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
	// This Data struct is to avoid namespace pollution in derived classes.
	struct Data
	{
		bool initialized = false;

		// Global relations.

		List<Control*>::Element* RI = nullptr;

		Control* parent_control = nullptr;
		Window* parent_window = nullptr;
		CanvasItem* parent_canvas_item = nullptr;

		// Positioning and sizing.
		LayoutMode stored_layout_mode = LayoutMode::LAYOUT_MODE_POSITION;
		bool stored_use_custom_anchors = false;

		real_t offset[4] = {0.0, 0.0, 0.0, 0.0};
		real_t anchor[4] = {ANCHOR_BEGIN, ANCHOR_BEGIN, ANCHOR_BEGIN, ANCHOR_BEGIN};
		FocusMode focus_mode = FOCUS_NONE;
		FocusBehaviorRecursive focus_behavior_recursive = FOCUS_BEHAVIOR_INHERITED;
		bool parent_focus_behavior_recursive_enabled = false;
		GrowDirection h_grow = GROW_DIRECTION_END;
		GrowDirection v_grow = GROW_DIRECTION_END;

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

		// Container sizing.

		uint32_t h_size_flags = SIZE_FILL;
		uint32_t v_size_flags = SIZE_FILL;
		real_t expand = 1.0;
		Size2 custom_maximum_size = Size2(-1, -1);
		Size2 custom_minimum_size;

		bool propagate_maximum_size = false;

		// Input events and rendering.

		MouseFilter mouse_filter = MOUSE_FILTER_STOP;
		MouseBehaviorRecursive mouse_behavior_recursive = MOUSE_BEHAVIOR_INHERITED;
		bool parent_mouse_behavior_recursive_enabled = true;
		bool force_pass_scroll_events = true;

		bool clip_contents = false;
		bool disable_visibility_clip = false;

		CursorShape default_cursor = CURSOR_ARROW;

		// Focus.

		NodePath focus_neighbor[4];
		NodePath focus_next;
		NodePath focus_prev;

		// Accessibility.

		String accessibility_name;
		String accessibility_description;
		AccessibilityServerEnums::AccessibilityLiveMode accessibility_live =
			AccessibilityServerEnums::AccessibilityLiveMode::LIVE_OFF;

		Vector<NodePath> accessibility_controls_nodes;
		Vector<NodePath> accessibility_described_by_nodes;
		Vector<NodePath> accessibility_labeled_by_nodes;
		Vector<NodePath> accessibility_flow_to_nodes;

		// Theming.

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

		// Internationalization.

		LayoutDirection layout_dir = LAYOUT_DIRECTION_INHERITED;
		mutable bool is_rtl_dirty = true;
		mutable bool is_rtl = false;

		bool localize_numeral_system = true;

		// Extra properties.

		String tooltip;
		String translation_context;
		AutoTranslateMode tooltip_auto_translate_mode = AUTO_TRANSLATE_MODE_INHERIT;

	} data;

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
	VOLTAIRE_NOTIFICATION(Control, CanvasItem)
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

	virtual Transform2D get_transform() const override;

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

	Control() = default;
	~Control() = default;
};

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

class Node2D : public CanvasItem
{
	mutable MTFlag xform_dirty;
	mutable Point2 position;
	mutable real_t rotation = 0.0;
	mutable Size2 scale = Vector2(1, 1);
	mutable real_t skew = 0.0;

	Transform2D transform;

	_FORCE_INLINE_ bool _is_xform_dirty() const
	{
		return is_group_processing() ? xform_dirty.mt.is_set() : xform_dirty.st;
	}

	void _set_xform_dirty(bool p_dirty) const;

	void _update_transform();

	void _update_xform_values() const;

protected:
	void _notification(int p_notification);
	VOLTAIRE_NOTIFICATION(Node2D, CanvasItem)

public:
	void reparent(Node* p_parent, bool p_keep_global_transform);

	void set_position(const Point2& p_pos);
	void set_rotation(real_t p_radians);
	void set_rotation_degrees(real_t p_degrees);
	void set_skew(real_t p_radians);
	void set_scale(const Size2& p_scale);

	void rotate(real_t p_radians);
	void move_x(real_t p_delta, bool p_scaled = false);
	void move_y(real_t p_delta, bool p_scaled = false);
	void translate(const Vector2& p_amount);
	void global_translate(const Vector2& p_amount);
	void apply_scale(const Size2& p_amount);

	Point2 get_position() const;
	real_t get_rotation() const;
	real_t get_rotation_degrees() const;
	real_t get_skew() const;
	Size2 get_scale() const;

	Point2 get_global_position() const;
	real_t get_global_rotation() const;
	real_t get_global_rotation_degrees() const;
	real_t get_global_skew() const;
	Size2 get_global_scale() const;

	void set_transform(const Transform2D& p_transform);
	void set_global_transform(const Transform2D& p_transform);
	void set_global_position(const Point2& p_pos);
	void set_global_rotation(const real_t p_radians);
	void set_global_rotation_degrees(const real_t p_degrees);
	void set_global_skew(const real_t p_radians);
	void set_global_scale(const Size2& p_scale);

	void look_at(const Vector2& p_pos);
	real_t get_angle_to(const Vector2& p_pos) const;

	Point2 to_local(const Point2& p_global) const;
	Point2 to_global(const Point2& p_local) const;

	Transform2D get_relative_transform_to_parent(const Node* rp_parent) const;

	Transform2D get_transform() const override;

	virtual CollisionState2D* get_collision_state_2d() { return nullptr; }
	virtual const CollisionState2D* get_collision_state_2d() const { return nullptr; }

	Node2D() = default;
};

class Camera2D : public Node2D
{
public:
	enum AnchorMode
	{
		ANCHOR_MODE_FIXED_TOP_LEFT,
		ANCHOR_MODE_DRAG_CENTER
	};

	enum Camera2DProcessCallback
	{
		CAMERA2D_PROCESS_PHYSICS,
		CAMERA2D_PROCESS_IDLE
	};

protected:
	Point2 camera_pos;
	Point2 smoothed_camera_pos;
	bool first = true;
	bool just_exited_tree = false;

	Viewport* custom_viewport = nullptr;
	Viewport* viewport = nullptr;

	String group_name;
	String canvas_group_name;
	RID canvas;
	Vector2 offset;
	Vector2 zoom = Vector2(1, 1);
	Vector2 zoom_scale = Vector2(1, 1);
	AnchorMode anchor_mode = ANCHOR_MODE_DRAG_CENTER;
	bool ignore_rotation = true;
	bool enabled = true;
	real_t position_smoothing_speed = 5.0;
	bool position_smoothing_enabled = false;

	real_t camera_angle = 0.0;
	real_t rotation_smoothing_speed = 5.0;
	bool rotation_smoothing_enabled = false;

	bool limit_enabled = true;
	int limit[4] = {-10000000, -10000000, 10000000, 10000000}; // Left, top, right, bottom.
	bool limit_smoothing_enabled = false;

	real_t drag_margin[4] = {0.2, 0.2, 0.2, 0.2};
	bool drag_horizontal_enabled = false;
	bool drag_vertical_enabled = false;
	real_t drag_horizontal_offset = 0.0;
	real_t drag_vertical_offset = 0.0;
	bool drag_horizontal_offset_changed = false;
	bool drag_vertical_offset_changed = false;

	Point2 camera_screen_center;
	bool _is_editing_in_editor() const;
	void _update_process_callback();
	void _update_scroll();

#ifdef TOOLS_ENABLED
	void _project_settings_changed();
#endif

	void _reset_just_exited() { just_exited_tree = false; }

	void _update_process_internal_for_smoothing();

	bool screen_drawing_enabled = true;
	bool limit_drawing_enabled = false;
	bool margin_drawing_enabled = false;

	Camera2DProcessCallback process_callback = CAMERA2D_PROCESS_IDLE;

public:
	using Node2DInterpolationData = Pair<Pair<Transform2D, Transform2D>, Pair<uint32_t, bool>>;

private:
	Node2DInterpolationData _interpolation_data = {{}, {UINT32_MAX, false}};

	void _ensure_update_interpolation_data();

	Size2 _get_camera_screen_size() const;

protected:
	virtual Transform2D get_camera_transform();


public:
	void set_limit_rect(const Rect2i& p_limit_rect);
	Rect2i get_limit_rect() const;

	void set_offset(const Vector2& p_offset);
	Vector2 get_offset() const;

	void set_anchor_mode(AnchorMode p_anchor_mode);
	AnchorMode get_anchor_mode() const;

	void set_ignore_rotation(bool p_ignore);
	bool is_ignoring_rotation() const;

	void set_limit_enabled(bool p_limit_enabled);
	bool is_limit_enabled() const;

	void set_limit(Side p_side, int p_limit);
	int get_limit(Side p_side) const;

	void set_limit_smoothing_enabled(bool p_enabled);
	bool is_limit_smoothing_enabled() const;

	void set_drag_horizontal_enabled(bool p_enabled);
	bool is_drag_horizontal_enabled() const;

	void set_drag_vertical_enabled(bool p_enabled);
	bool is_drag_vertical_enabled() const;

	void set_drag_margin(Side p_side, real_t p_drag_margin);
	real_t get_drag_margin(Side p_side) const;

	void set_drag_horizontal_offset(real_t p_offset);
	real_t get_drag_horizontal_offset() const;

	void set_drag_vertical_offset(real_t p_offset);
	real_t get_drag_vertical_offset() const;

	void set_position_smoothing_enabled(bool p_enabled);
	bool is_position_smoothing_enabled() const;

	void set_position_smoothing_speed(real_t p_speed);
	real_t get_position_smoothing_speed() const;

	void set_rotation_smoothing_speed(real_t p_speed);
	real_t get_rotation_smoothing_speed() const;

	void set_rotation_smoothing_enabled(bool p_enabled);
	bool is_rotation_smoothing_enabled() const;

	void set_process_callback(Camera2DProcessCallback p_mode);
	Camera2DProcessCallback get_process_callback() const;

	void set_enabled(bool p_enabled);
	bool is_enabled() const;

	void make_current();
	void clear_current();
	bool is_current() const;

	void set_zoom(const Vector2& p_zoom);
	Vector2 get_zoom() const;

	Point2 get_camera_screen_center() const;
	real_t get_screen_rotation() const;

	void set_custom_viewport(Node* p_viewport);
	Node* get_custom_viewport() const;

	Vector2 get_camera_position() const;
	void force_update_scroll();
	void reset_smoothing();
	void align();

	void set_screen_drawing_enabled(bool p_enabled);
	bool is_screen_drawing_enabled() const;

	void set_limit_drawing_enabled(bool p_enabled);
	bool is_limit_drawing_enabled() const;

	void set_margin_drawing_enabled(bool p_enabled);
	bool is_margin_drawing_enabled() const;

	Camera2D();
};

class AudioListener2D : public Node2D
{
private:
	bool current = false;

	friend class Viewport;

protected:
	void _notification(int p_what);
	VOLTAIRE_NOTIFICATION(AudioListener2D, Node2D)

public:
	void make_current();
	void clear_current();
	bool is_current() const;

	AudioListener2D();
};

struct AudioFrame;
class AudioStream;
class AudioStreamPlayback;
class AudioStreamPlayerInternal;

class AudioStreamPlayer2D : public Node2D
{
private:
	enum
	{
		MAX_OUTPUTS = 8,
		MAX_INTERSECT_AREAS = 32

	};

	AudioStreamPlayerInternal* internal = nullptr;

	SafeNumeric<float> setplay{-1.0};
	Ref<AudioStreamPlayback> setplayback;

	Vector<AudioFrame> volume_vector;

	uint64_t last_mix_count = -1;
	bool force_update_panning = false;

	AudioServer::PlaybackType playback_type = AudioServer::PlaybackType::PLAYBACK_TYPE_DEFAULT;

	void _set_playing(bool p_enable);
	bool _is_active() const;

	String _get_actual_bus();
	void _update_panning();

	static void _listener_changed_cb(void* self)
	{
		reinterpret_cast<AudioStreamPlayer2D*>(self)->force_update_panning = true;
	}

	uint32_t area_mask = 0;

	float max_distance = 2000.0;
	float attenuation = 1.0;

	float panning_strength = 1.0f;
	float cached_global_panning_strength = 0.5f;

protected:
	void _notification(int p_what);
	VOLTAIRE_NOTIFICATION(AudioStreamPlayer2D, Node2D)

#ifndef DISABLE_DEPRECATED
	bool _is_autoplay_enabled_bind_compat_86907();
	static void _bind_compatibility_methods();
#endif // DISABLE_DEPRECATED

public:
	void set_stream(Ref<AudioStream> p_stream);
	Ref<AudioStream> get_stream() const;

	void set_volume_db(float p_volume);
	float get_volume_db() const;

	void set_volume_linear(float p_volume);
	float get_volume_linear() const;

	void set_pitch_scale(float p_pitch_scale);
	float get_pitch_scale() const;

	void play(float p_from_pos = 0.0);
	void seek(float p_seconds);
	void stop();
	bool is_playing() const;
	float get_playback_position();

	void set_bus(const String& p_bus);
	String get_bus() const;

	void set_autoplay(bool p_enable);
	bool is_autoplay_enabled() const;

	void set_max_distance(float p_pixels);
	float get_max_distance() const;

	void set_attenuation(float p_curve);
	float get_attenuation() const;

	void set_area_mask(uint32_t p_mask);
	uint32_t get_area_mask() const;

	void set_stream_paused(bool p_pause);
	bool get_stream_paused() const;

	void set_max_polyphony(int p_max_polyphony);
	int get_max_polyphony() const;

	void set_panning_strength(float p_panning_strength);
	float get_panning_strength() const;

	bool has_stream_playback();
	Ref<AudioStreamPlayback> get_stream_playback();

	AudioServer::PlaybackType get_playback_type() const;
	void set_playback_type(AudioServer::PlaybackType p_playback_type);

	AudioStreamPlayer2D();
	~AudioStreamPlayer2D();
};

class CanvasGroup : public Node2D
{
	real_t fit_margin = 10.0;
	real_t clear_margin = 10.0;
	bool use_mipmaps = false;

protected:

public:
	void set_fit_margin(real_t p_fit_margin);
	real_t get_fit_margin() const;

	void set_clear_margin(real_t p_clear_margin);
	real_t get_clear_margin() const;

	void set_use_mipmaps(bool p_use_mipmaps);
	bool is_using_mipmaps() const;

	virtual PackedStringArray get_configuration_warnings() const override;

	CanvasGroup();
	~CanvasGroup();
};

class Viewport;

class VisibleOnScreenNotifier2D : public Node2D
{
public:
	enum EnableMode
	{
		ENABLE_MODE_INHERIT,
		ENABLE_MODE_ALWAYS,
		ENABLE_MODE_WHEN_PAUSED,
	};

private:
	Rect2 rect;
	bool show_rect = true;
	bool on_screen = false;
	bool enabler_enabled = false;
	EnableMode enable_mode = ENABLE_MODE_INHERIT;
	NodePath enable_node_path = NodePath("..");

	void _visibility_enter();
	void _visibility_exit();
	void _update_enable_mode(bool p_enable);

protected:
	void _notification(int p_what);
	VOLTAIRE_NOTIFICATION(VisibleOnScreenNotifier2D, Node2D)

public:
#ifdef TOOLS_ENABLED
	virtual Vector2 _edit_get_minimum_size() const override { return Vector2(); }
	virtual void _edit_set_rect(const Rect2& p_edit_rect) override;
#endif // TOOLS_ENABLED

#ifdef DEBUG_ENABLED
	virtual Rect2 _edit_get_rect() const override;
	virtual bool _edit_use_rect() const override;
#endif // DEBUG_ENABLED

	void set_rect(const Rect2& p_rect);
	Rect2 get_rect() const;

	void set_show_rect(bool p_show_rect);
	bool is_showing_rect() const;

	bool is_on_screen() const;

	void set_enabler_enabled(bool p_enabled);
	bool is_enabler_enabled() const { return enabler_enabled; }

	void set_enable_mode(EnableMode p_mode);
	EnableMode get_enable_mode() const { return enable_mode; }

	void set_enable_node_path(const NodePath& p_path);
	NodePath get_enable_node_path() const { return enable_node_path; }

	VisibleOnScreenNotifier2D(bool p_enabler = false);
};

#include "core/string/ustring.h"
#include "core/io/ip.h"
#include "core/io/ip.h"

class Shape2D : public Resource
{
public:
	enum ShapeType
	{
		SHAPE_WORLD_BOUNDARY,
		SHAPE_SEPARATION_RAY,
		SHAPE_SEGMENT,
		SHAPE_CIRCLE,
		SHAPE_RECTANGLE,
		SHAPE_CAPSULE,
		SHAPE_CONVEX_POLYGON,
		SHAPE_CONCAVE_POLYGON,
	};

private:
	ShapeType shape_type = SHAPE_RECTANGLE;
	RID shape;
	real_t custom_bias = 0.0;

	// World boundary parameters
	Vector2 normal = Vector2(0, -1);
	real_t distance = 0.0;

	// Separation ray parameters
	real_t length = 20.0;
	bool slide_on_slope = false;

	// Segment parameters
	Vector2 a;
	Vector2 b = Vector2(0, 10);

	// Circle / Capsule parameters
	real_t radius = 10.0;
	real_t height = 30.0;

	// Rectangle parameters
	Size2 size = Size2(20, 20);

	// Convex polygon parameters
	Vector<Vector2> points;

	// Concave polygon parameters
	Vector<Vector2> segments;

	static RID _create_shape_rid(ShapeType p_type);
	void _update_shape();
	Vector<Vector2> _get_capsule_points() const;

public:
	ShapeType get_shape_type() const { return shape_type; }
	void set_shape_type(ShapeType p_type);

	// World boundary
	void set_normal(const Vector2& p_normal);
	Vector2 get_normal() const;
	void set_distance(real_t p_distance);
	real_t get_distance() const;

	// Separation ray
	void set_length(real_t p_length);
	real_t get_length() const;
	void set_slide_on_slope(bool p_active);
	bool get_slide_on_slope() const;

	// Segment
	void set_a(const Vector2& p_a);
	Vector2 get_a() const;
	void set_b(const Vector2& p_b);
	Vector2 get_b() const;

	// Circle / Capsule
	void set_radius(real_t p_radius);
	real_t get_radius() const;
	void set_height(real_t p_height);
	real_t get_height() const;
	void set_mid_height(real_t p_mid_height);
	real_t get_mid_height() const;

	// Rectangle
	void set_size(const Size2& p_size);
	Size2 get_size() const;

	// Convex polygon
	void set_point_cloud(const Vector<Vector2>& p_points);
	void set_points(const Vector<Vector2>& p_points);
	Vector<Vector2> get_points() const;

	// Concave polygon
	void set_segments(const Vector<Vector2>& p_segments);
	Vector<Vector2> get_segments() const;

	bool _edit_is_selected_on_click(const Point2& p_point, double p_tolerance) const;

	void set_custom_solver_bias(real_t p_bias);
	real_t get_custom_solver_bias() const;

	bool collide_with_motion(const Transform2D& p_local_xform, const Vector2& p_local_motion,
		Shape2D* rp_shape, const Transform2D& p_shape_xform,
		const Vector2& p_shape_motion);
	bool collide(const Transform2D& p_local_xform, Shape2D* rp_shape,
		const Transform2D& p_shape_xform);

	PackedVector2Array collide_with_motion_and_get_contacts(const Transform2D& p_local_xform,
		const Vector2& p_local_motion, Shape2D* rp_shape,
		const Transform2D& p_shape_xform, const Vector2& p_shape_motion);
	PackedVector2Array collide_and_get_contacts(const Transform2D& p_local_xform,
		Shape2D* rp_shape, const Transform2D& p_shape_xform);

	void draw(const RID& p_to_rid, const Color& p_color);
	Rect2 get_rect() const;

	/// Returns the radius of a circle that fully encloses this shape.
	real_t get_enclosing_radius() const;
	virtual RID get_rid() const override;

	static bool is_collision_outline_enabled();

	Shape2D(ShapeType p_type = SHAPE_RECTANGLE);
	~Shape2D();
};
#include "core/io/ip.h"

#ifndef PHYSICS_3D_DISABLED
#include "core/io/ip.h"

class ArrayMesh;
class Image;
class Material;

class Shape3D : public Resource
{
public:
	enum ShapeType
	{
		SHAPE_WORLD_BOUNDARY,
		SHAPE_SEPARATION_RAY,
		SHAPE_SPHERE,
		SHAPE_BOX,
		SHAPE_CAPSULE,
		SHAPE_CYLINDER,
		SHAPE_CONVEX_POLYGON,
		SHAPE_CONCAVE_POLYGON,
		SHAPE_HEIGHTMAP,
	};

private:
	using DrawEdge = Pair<Vector3, Vector3>;
	static DrawEdge make_draw_edge(Vector3 a, Vector3 b)
	{
		if (a < b) {
			SWAP(a, b);
		}
		return DrawEdge(a, b);
	}

	ShapeType shape_type = SHAPE_BOX;
	RID shape;
	real_t custom_bias = 0.0;
	real_t margin = 0.04;

	Ref<ArrayMesh> debug_mesh_cache;

	// Not wrapped in `#ifdef DEBUG_ENABLED` as it is used for rendering.
	Color debug_color = Color(0.0, 0.0, 0.0, 0.0);
	bool debug_fill = true;
#ifdef DEBUG_ENABLED
	bool debug_properties_edited = false;
#endif // DEBUG_ENABLED

	// World boundary parameters
	Plane plane = Plane(0, 1, 0, 0);

	// Separation ray parameters
	float length = 1.0f;
	bool slide_on_slope = false;

	// Sphere / Capsule / Cylinder parameters
	float radius = 0.5f;
	float height = 2.0f;

	// Box parameters
	Vector3 size = Vector3(1, 1, 1);

	// Convex polygon parameters
	Vector<Vector3> points;

	// Concave polygon parameters
	Vector<Vector3> faces;
	bool backface_collision = false;

	// Heightmap parameters
	int map_width = 2;
	int map_depth = 2;
	Vector<real_t> map_data;
	real_t min_height = 0.0;
	real_t max_height = 0.0;

	static RID _create_shape_rid(ShapeType p_type);
	void _ensure_heightmap_initialized();
	void _update_shape();

public:
	ShapeType get_shape_type() const { return shape_type; }
	void set_shape_type(ShapeType p_type);

	virtual RID get_rid() const override { return shape; }

	// World boundary
	void set_plane(const Plane& p_plane);
	const Plane& get_plane() const;

	// Separation ray
	void set_length(float p_length);
	float get_length() const;
	void set_slide_on_slope(bool p_active);
	bool get_slide_on_slope() const;

	// Sphere / Capsule / Cylinder
	void set_radius(float p_radius);
	float get_radius() const;
	void set_height(float p_height);
	float get_height() const;
	void set_mid_height(real_t p_mid_height);
	real_t get_mid_height() const;

	// Box
	void set_size(const Vector3& p_size);
	Vector3 get_size() const;

	// Convex polygon
	void set_points(const Vector<Vector3>& p_points);
	Vector<Vector3> get_points() const;

	// Concave polygon
	void set_faces(const Vector<Vector3>& p_faces);
	Vector<Vector3> get_faces() const;
	void set_backface_collision_enabled(bool p_enabled);
	bool is_backface_collision_enabled() const;

	// Heightmap
	void set_map_width(int p_new);
	int get_map_width() const;
	void set_map_depth(int p_new);
	int get_map_depth() const;
	void set_map_data(Vector<real_t> p_new);
	Vector<real_t> get_map_data() const;
	real_t get_min_height() const;
	real_t get_max_height() const;
	void update_map_data_from_image(
		const Ref<Image>& p_image, real_t p_height_min, real_t p_height_max);

	Ref<ArrayMesh> get_debug_mesh();
	Vector<Vector3> get_debug_mesh_lines() const;
	Ref<ArrayMesh> get_debug_arraymesh_faces(const Color& p_modulate) const;
	/// Returns the radius of a sphere that fully encloses this shape.
	real_t get_enclosing_radius() const;

	void add_vertices_to_array(Vector<Vector3>& array, const Transform3D& p_xform);

	void set_custom_solver_bias(real_t p_bias);
	real_t get_custom_solver_bias() const;

	real_t get_margin() const;
	void set_margin(real_t p_margin);

	void set_debug_color(const Color& p_color);
	Color get_debug_color() const;

	void set_debug_fill(bool p_fill);
	bool get_debug_fill() const;

#ifdef DEBUG_ENABLED
	_FORCE_INLINE_ bool are_debug_properties_edited() const { return debug_properties_edited; }
#endif // DEBUG_ENABLED

	Shape3D(ShapeType p_type = SHAPE_BOX);
	~Shape3D();
};

class Shape3D;
#endif // PHYSICS_3D_DISABLED
class MeshConvexDecompositionSettings;

class Mesh : public Resource
{
	mutable Ref<TriangleMesh> triangle_mesh;				   // cached
	mutable Vector<Ref<TriangleMesh>> surface_triangle_meshes; // cached
	mutable Vector<Vector3> debug_lines;
	Size2i lightmap_size_hint;

	Vector<Vector3> _get_faces() const;

public:
	enum PrimitiveType
	{
		PRIMITIVE_POINTS = RSE::PRIMITIVE_POINTS,
		PRIMITIVE_LINES = RSE::PRIMITIVE_LINES,
		PRIMITIVE_LINE_STRIP = RSE::PRIMITIVE_LINE_STRIP,
		PRIMITIVE_TRIANGLES = RSE::PRIMITIVE_TRIANGLES,
		PRIMITIVE_TRIANGLE_STRIP = RSE::PRIMITIVE_TRIANGLE_STRIP,
		PRIMITIVE_MAX = RSE::PRIMITIVE_MAX,
	};

protected:

public:
	enum
	{
		NO_INDEX_ARRAY = RSE::NO_INDEX_ARRAY,
		ARRAY_WEIGHTS_SIZE = RSE::ARRAY_WEIGHTS_SIZE
	};

	enum BlendShapeMode
	{
		BLEND_SHAPE_MODE_NORMALIZED = RSE::BLEND_SHAPE_MODE_NORMALIZED,
		BLEND_SHAPE_MODE_RELATIVE = RSE::BLEND_SHAPE_MODE_RELATIVE,
	};

	enum ArrayType
	{
		ARRAY_VERTEX = RSE::ARRAY_VERTEX,
		ARRAY_NORMAL = RSE::ARRAY_NORMAL,
		ARRAY_TANGENT = RSE::ARRAY_TANGENT,
		ARRAY_COLOR = RSE::ARRAY_COLOR,
		ARRAY_TEX_UV = RSE::ARRAY_TEX_UV,
		ARRAY_TEX_UV2 = RSE::ARRAY_TEX_UV2,
		ARRAY_CUSTOM0 = RSE::ARRAY_CUSTOM0,
		ARRAY_CUSTOM1 = RSE::ARRAY_CUSTOM1,
		ARRAY_CUSTOM2 = RSE::ARRAY_CUSTOM2,
		ARRAY_CUSTOM3 = RSE::ARRAY_CUSTOM3,
		ARRAY_BONES = RSE::ARRAY_BONES,
		ARRAY_WEIGHTS = RSE::ARRAY_WEIGHTS,
		ARRAY_INDEX = RSE::ARRAY_INDEX,
		ARRAY_MAX = RSE::ARRAY_MAX

	};

	enum ArrayCustomFormat
	{
		ARRAY_CUSTOM_RGBA8_UNORM = RSE::ARRAY_CUSTOM_RGBA8_UNORM,
		ARRAY_CUSTOM_RGBA8_SNORM = RSE::ARRAY_CUSTOM_RGBA8_SNORM,
		ARRAY_CUSTOM_RG_HALF = RSE::ARRAY_CUSTOM_RG_HALF,
		ARRAY_CUSTOM_RGBA_HALF = RSE::ARRAY_CUSTOM_RGBA_HALF,
		ARRAY_CUSTOM_R_FLOAT = RSE::ARRAY_CUSTOM_R_FLOAT,
		ARRAY_CUSTOM_RG_FLOAT = RSE::ARRAY_CUSTOM_RG_FLOAT,
		ARRAY_CUSTOM_RGB_FLOAT = RSE::ARRAY_CUSTOM_RGB_FLOAT,
		ARRAY_CUSTOM_RGBA_FLOAT = RSE::ARRAY_CUSTOM_RGBA_FLOAT,
		ARRAY_CUSTOM_MAX = RSE::ARRAY_CUSTOM_MAX
	};

	enum ArrayFormat : uint64_t
	{
		ARRAY_FORMAT_VERTEX = RSE::ARRAY_FORMAT_VERTEX,
		ARRAY_FORMAT_NORMAL = RSE::ARRAY_FORMAT_NORMAL,
		ARRAY_FORMAT_TANGENT = RSE::ARRAY_FORMAT_TANGENT,
		ARRAY_FORMAT_COLOR = RSE::ARRAY_FORMAT_COLOR,
		ARRAY_FORMAT_TEX_UV = RSE::ARRAY_FORMAT_TEX_UV,
		ARRAY_FORMAT_TEX_UV2 = RSE::ARRAY_FORMAT_TEX_UV2,
		ARRAY_FORMAT_CUSTOM0 = RSE::ARRAY_FORMAT_CUSTOM0,
		ARRAY_FORMAT_CUSTOM1 = RSE::ARRAY_FORMAT_CUSTOM1,
		ARRAY_FORMAT_CUSTOM2 = RSE::ARRAY_FORMAT_CUSTOM2,
		ARRAY_FORMAT_CUSTOM3 = RSE::ARRAY_FORMAT_CUSTOM3,
		ARRAY_FORMAT_BONES = RSE::ARRAY_FORMAT_BONES,
		ARRAY_FORMAT_WEIGHTS = RSE::ARRAY_FORMAT_WEIGHTS,
		ARRAY_FORMAT_INDEX = RSE::ARRAY_FORMAT_INDEX,

		ARRAY_FORMAT_BLEND_SHAPE_MASK = RSE::ARRAY_FORMAT_BLEND_SHAPE_MASK,

		ARRAY_FORMAT_CUSTOM_BASE = RSE::ARRAY_FORMAT_CUSTOM_BASE,
		ARRAY_FORMAT_CUSTOM_BITS = RSE::ARRAY_FORMAT_CUSTOM_BITS,
		ARRAY_FORMAT_CUSTOM0_SHIFT = RSE::ARRAY_FORMAT_CUSTOM0_SHIFT,
		ARRAY_FORMAT_CUSTOM1_SHIFT = RSE::ARRAY_FORMAT_CUSTOM1_SHIFT,
		ARRAY_FORMAT_CUSTOM2_SHIFT = RSE::ARRAY_FORMAT_CUSTOM2_SHIFT,
		ARRAY_FORMAT_CUSTOM3_SHIFT = RSE::ARRAY_FORMAT_CUSTOM3_SHIFT,

		ARRAY_FORMAT_CUSTOM_MASK = RSE::ARRAY_FORMAT_CUSTOM_MASK,
		ARRAY_COMPRESS_FLAGS_BASE = RSE::ARRAY_COMPRESS_FLAGS_BASE,

		ARRAY_FLAG_USE_2D_VERTICES = RSE::ARRAY_FLAG_USE_2D_VERTICES,
		ARRAY_FLAG_USE_DYNAMIC_UPDATE = RSE::ARRAY_FLAG_USE_DYNAMIC_UPDATE,
		ARRAY_FLAG_USE_8_BONE_WEIGHTS = RSE::ARRAY_FLAG_USE_8_BONE_WEIGHTS,

		ARRAY_FLAG_USES_EMPTY_VERTEX_ARRAY = RSE::ARRAY_FLAG_USES_EMPTY_VERTEX_ARRAY,
		ARRAY_FLAG_COMPRESS_ATTRIBUTES = RSE::ARRAY_FLAG_COMPRESS_ATTRIBUTES,
		ARRAY_FLAG_USE_STORAGE_BUFFER = RSE::ARRAY_FLAG_USE_STORAGE_BUFFER,

		ARRAY_FLAG_FORMAT_VERSION_BASE = RSE::ARRAY_FLAG_FORMAT_VERSION_BASE,
		ARRAY_FLAG_FORMAT_VERSION_SHIFT = RSE::ARRAY_FLAG_FORMAT_VERSION_SHIFT,
		ARRAY_FLAG_FORMAT_VERSION_1 = RSE::ARRAY_FLAG_FORMAT_VERSION_1,
		ARRAY_FLAG_FORMAT_VERSION_2 = (uint64_t)RSE::ARRAY_FLAG_FORMAT_VERSION_2,
		ARRAY_FLAG_FORMAT_CURRENT_VERSION = (uint64_t)RSE::ARRAY_FLAG_FORMAT_CURRENT_VERSION,
		ARRAY_FLAG_FORMAT_VERSION_MASK = RSE::ARRAY_FLAG_FORMAT_VERSION_MASK,
	};

	virtual int get_surface_count() const;
	virtual int surface_get_array_len(int p_idx) const;
	virtual int surface_get_array_index_len(int p_idx) const;
	virtual uint32_t surface_get_format(int p_idx) const;
	virtual PrimitiveType surface_get_primitive_type(int p_idx) const;
	virtual void surface_set_material(int p_idx, const Ref<Material>& p_material);
	virtual Ref<Material> surface_get_material(int p_idx) const;
	virtual int get_blend_shape_count() const;
	virtual String get_blend_shape_name(int p_index) const;
	virtual void set_blend_shape_name(int p_index, const String& p_name);
	virtual AABB get_aabb() const;

	Vector<Face3> get_faces() const;
	Vector<Face3> get_surface_faces(int p_surface) const;
	Ref<TriangleMesh> generate_triangle_mesh() const;
	Ref<TriangleMesh> generate_surface_triangle_mesh(int p_surface) const;
	void generate_debug_mesh_lines(Vector<Vector3>& r_lines);
	void generate_debug_mesh_indices(Vector<Vector3>& r_points);

	Ref<Mesh> create_outline(float p_margin) const;

	void set_lightmap_size_hint(const Size2i& p_size);
	Size2i get_lightmap_size_hint() const;
	void clear_cache() const;

#ifndef PHYSICS_3D_DISABLED
	typedef Vector<Vector<Vector3>> (*ConvexDecompositionFunc)(const real_t* p_vertices,
		int p_vertex_count, const uint32_t* p_triangles, int p_triangle_count,
		const Ref<MeshConvexDecompositionSettings>& p_settings,
		Vector<Vector<uint32_t>>* r_convex_indices);

	static ConvexDecompositionFunc convex_decomposition_function;

	Vector<Ref<Shape3D>> convex_decompose(
		const Ref<MeshConvexDecompositionSettings>& p_settings) const;
	Ref<Shape3D> create_convex_shape(
		bool p_clean = true, bool p_simplify = false) const;
	Ref<Shape3D> create_trimesh_shape() const;
#endif // PHYSICS_3D_DISABLED

	virtual int get_builtin_bind_pose_count() const;
	virtual Transform3D get_builtin_bind_pose(int p_index) const;

	virtual Ref<Resource> create_placeholder() const;

	Mesh();
};

class MeshConvexDecompositionSettings : public RefCounted
{
public:
	enum Mode : int
	{
		CONVEX_DECOMPOSITION_MODE_VOXEL = 0,
		CONVEX_DECOMPOSITION_MODE_TETRAHEDRON = 1
	};

private:
	Mode mode = CONVEX_DECOMPOSITION_MODE_VOXEL;

	/// Maximum concavity. [Range: 0.0 -> 1.0]
	real_t max_concavity = 1.0;
	/// Controls the bias toward clipping along symmetry planes. [Range: 0.0 -> 1.0]
	real_t symmetry_planes_clipping_bias = 0.05;
	/// Controls the bias toward clipping along revolution axes. [Range: 0.0 -> 1.0]
	real_t revolution_axes_clipping_bias = 0.05;
	real_t min_volume_per_convex_hull = 0.0001;
	/// Maximum number of voxels generated during the voxelization stage.
	uint32_t resolution = 10'000;
	uint32_t max_num_vertices_per_convex_hull = 32;
	/// Controls the granularity of the search for the "best" clipping plane.
	/// [Range: 1 -> 16]
	uint32_t plane_downsampling = 4;
	/// Controls the precision of the convex-hull generation process during the
	/// clipping plane selection stage.
	/// [Range: 1 -> 16]
	uint32_t convex_hull_downsampling = 4;
	/// enable/disable normalizing the mesh before applying the convex decomposition.
	bool normalize_mesh = false;

	bool convex_hull_approximation = true;
	/// This is the maximum number of convex hulls to produce from the merge operation.
	uint32_t max_convex_hulls = 1;
	bool project_hull_vertices = true;

protected:

public:
	void set_max_concavity(real_t p_max_concavity);
	real_t get_max_concavity() const;

	void set_symmetry_planes_clipping_bias(real_t p_symmetry_planes_clipping_bias);
	real_t get_symmetry_planes_clipping_bias() const;

	void set_revolution_axes_clipping_bias(real_t p_revolution_axes_clipping_bias);
	real_t get_revolution_axes_clipping_bias() const;

	void set_min_volume_per_convex_hull(real_t p_min_volume_per_convex_hull);
	real_t get_min_volume_per_convex_hull() const;

	void set_resolution(uint32_t p_resolution);
	uint32_t get_resolution() const;

	void set_max_num_vertices_per_convex_hull(uint32_t p_max_num_vertices_per_convex_hull);
	uint32_t get_max_num_vertices_per_convex_hull() const;

	void set_plane_downsampling(uint32_t p_plane_downsampling);
	uint32_t get_plane_downsampling() const;

	void set_convex_hull_downsampling(uint32_t p_convex_hull_downsampling);
	uint32_t get_convex_hull_downsampling() const;

	void set_normalize_mesh(bool p_normalize_mesh);
	bool get_normalize_mesh() const;

	void set_mode(Mode p_mode);
	Mode get_mode() const;

	void set_convex_hull_approximation(bool p_convex_hull_approximation);
	bool get_convex_hull_approximation() const;

	void set_max_convex_hulls(uint32_t p_max_convex_hulls);
	uint32_t get_max_convex_hulls() const;

	void set_project_hull_vertices(bool p_project_hull_vertices);
	bool get_project_hull_vertices() const;
};

class ArrayMesh : public Mesh
{
	PackedStringArray _get_blend_shape_names() const;
	void _set_blend_shape_names(const PackedStringArray& p_names);

	Ref<ArrayMesh> shadow_mesh;

private:
	using Surface = std::tuple<uint64_t, int, int, PrimitiveType, String, AABB, Ref<Material>, bool>;

	Vector<Surface> surfaces;
	mutable RID mesh;
	AABB aabb;
	BlendShapeMode blend_shape_mode = BLEND_SHAPE_MODE_RELATIVE;
	Vector<String> blend_shapes;
	AABB custom_aabb;

	_FORCE_INLINE_ void _create_if_empty() const;
	void _recompute_aabb();

protected:
	virtual bool _is_generated() const { return false; }

	bool surface_index_0 = false;

	virtual void reset_state() override;

public:
	void add_surface(uint32_t p_format, PrimitiveType p_primitive,
		const Vector<uint8_t>& p_array, const Vector<uint8_t>& p_attribute_array,
		const Vector<uint8_t>& p_skin_array, int p_vertex_count,
		const Vector<uint8_t>& p_index_array, int p_index_count, const AABB& p_aabb,
		const Vector<uint8_t>& p_blend_shape_data = Vector<uint8_t>(),
		const Vector<AABB>& p_bone_aabbs = Vector<AABB>(),
		const Vector<RenderingServerTypes::SurfaceData::LOD>& p_lods =
			Vector<RenderingServerTypes::SurfaceData::LOD>(),
		const Vector4 p_uv_scale = Vector4());

	void add_blend_shape(const String& p_name);
	int get_blend_shape_count() const override;
	String get_blend_shape_name(int p_index) const override;
	void set_blend_shape_name(int p_index, const String& p_name) override;
	void clear_blend_shapes();

	void set_blend_shape_mode(BlendShapeMode p_mode);
	BlendShapeMode get_blend_shape_mode() const;

	void surface_update_vertex_region(int p_surface, int p_offset, const Vector<uint8_t>& p_data);
	void surface_update_attribute_region(
		int p_surface, int p_offset, const Vector<uint8_t>& p_data);
	void surface_update_skin_region(int p_surface, int p_offset, const Vector<uint8_t>& p_data);

	int get_surface_count() const override;

	void surface_remove(int p_surface);
	void clear_surfaces();

	void surface_set_custom_aabb(int p_idx, const AABB& p_aabb); // only recognized by driver

	int surface_get_array_len(int p_idx) const override;
	int surface_get_array_index_len(int p_idx) const override;
	uint32_t surface_get_format(int p_idx) const override;
	PrimitiveType surface_get_primitive_type(int p_idx) const override;

	virtual void surface_set_material(int p_idx, const Ref<Material>& p_material) override;
	virtual Ref<Material> surface_get_material(int p_idx) const override;

	int surface_find_by_name(const String& p_name) const;
	void surface_set_name(int p_idx, const String& p_name);
	String surface_get_name(int p_idx) const;

	void set_custom_aabb(const AABB& p_custom);
	AABB get_custom_aabb() const;

	AABB get_aabb() const override;
	virtual RID get_rid() const override;

	void regen_normal_maps();

	Error lightmap_unwrap(
		const Transform3D& p_base_transform = Transform3D(), float p_texel_size = 0.05);
	Error lightmap_unwrap_cached(const Transform3D& p_base_transform, float p_texel_size,
		const Vector<uint8_t>& p_src_cache, Vector<uint8_t>& r_dst_cache,
		bool p_generate_cache = true);

	virtual void reload_from_file() override;

	void set_shadow_mesh(const Ref<ArrayMesh>& p_mesh);
	Ref<ArrayMesh> get_shadow_mesh() const;

	ArrayMesh();

	~ArrayMesh();
};

class PlaceholderMesh : public Mesh
{
	RID rid;
	AABB aabb;

protected:

public:
	virtual int get_surface_count() const override { return 0; }

	virtual int surface_get_array_len(int p_idx) const override { return 0; }

	virtual int surface_get_array_index_len(int p_idx) const override { return 0; }

	virtual uint32_t surface_get_format(int p_idx) const override { return 0; }

	virtual PrimitiveType surface_get_primitive_type(int p_idx) const override
	{
		return PRIMITIVE_TRIANGLES;
	}

	virtual void surface_set_material(int p_idx, const Ref<Material>& p_material) override {}

	virtual Ref<Material> surface_get_material(int p_idx) const override { return Ref<Material>(); }

	virtual int get_blend_shape_count() const override { return 0; }

	virtual String get_blend_shape_name(int p_index) const override { return String(); }

	virtual void set_blend_shape_name(int p_index, const String& p_name) override {}

	virtual RID get_rid() const override { return rid; }

	virtual AABB get_aabb() const override { return aabb; }

	void set_aabb(const AABB& p_aabb) { aabb = p_aabb; }

	virtual int get_builtin_bind_pose_count() const override { return 0; }

	virtual Transform3D get_builtin_bind_pose(int p_index) const override { return Transform3D(); }

	PlaceholderMesh();
	~PlaceholderMesh();
};

#include "core/string/ustring.h"

class ImmediateMesh : public Mesh
{
	RID mesh;

	bool uses_colors = false;
	bool uses_normals = false;
	bool uses_tangents = false;
	bool uses_uvs = false;
	bool uses_uv2s = false;

	Color current_color;
	Vector3 current_normal;
	Plane current_tangent;
	Vector2 current_uv;
	Vector2 current_uv2;

	LocalVector<Color> colors;
	LocalVector<Vector3> normals;
	LocalVector<Plane> tangents;
	LocalVector<Vector2> uvs;
	LocalVector<Vector2> uv2s;
	LocalVector<Vector3> vertices;

	using Surface = std::tuple<PrimitiveType, Ref<Material>, bool, int, uint64_t, AABB>;

	LocalVector<Surface> surfaces;

	bool surface_active = false;
	Surface active_surface_data;

	Vector<uint8_t> surface_vertex_create_cache;
	Vector<uint8_t> surface_attribute_create_cache;

	const Vector3 SMALL_VEC3 = Vector3(CMP_EPSILON, CMP_EPSILON, CMP_EPSILON);

protected:

public:
	void surface_begin(
		PrimitiveType p_primitive, const Ref<Material>& p_material = Ref<Material>());
	void surface_set_color(const Color& p_color);
	void surface_set_normal(const Vector3& p_normal);
	void surface_set_tangent(const Plane& p_tangent);
	void surface_set_uv(const Vector2& p_uv);
	void surface_set_uv2(const Vector2& p_uv2);
	void surface_add_vertex(const Vector3& p_vertex);
	void surface_add_vertex_2d(const Vector2& p_vertex);
	void surface_end();

	void clear_surfaces();

	virtual int get_surface_count() const override;
	virtual int surface_get_array_len(int p_idx) const override;
	virtual int surface_get_array_index_len(int p_idx) const override;
	virtual uint32_t surface_get_format(int p_idx) const override;
	virtual PrimitiveType surface_get_primitive_type(int p_idx) const override;
	virtual void surface_set_material(int p_idx, const Ref<Material>& p_material) override;
	virtual Ref<Material> surface_get_material(int p_idx) const override;
	virtual int get_blend_shape_count() const override;
	virtual String get_blend_shape_name(int p_index) const override;
	virtual void set_blend_shape_name(int p_index, const String& p_name) override;

	virtual AABB get_aabb() const override;

	virtual RID get_rid() const override;

	ImmediateMesh();
	~ImmediateMesh();
};

#include "core/io/ip.h"
#include "core/string/ustring.h"

class SurfaceTool : public RefCounted
{
	static const uint32_t custom_mask[RSE::ARRAY_CUSTOM_COUNT];
	static const uint32_t custom_shift[RSE::ARRAY_CUSTOM_COUNT];

public:
	struct TangentVertex
	{
		float position[3];
		float normal[3];
		float uv[2];
	};
	struct Vertex
	{
		// Trivial data for which the hash is computed using hash_buffer.
		// ----------------------------------------------------------------
		uint32_t smooth_group = 0; // Must be first.

		Color color;
		Vector3 normal;
		Vector4 tangent; // xyz tangent, w orientation.
		Vector2 uv;
		Vector2 uv2;
		Color custom[RSE::ARRAY_CUSTOM_COUNT];

		Vector3 vertex; // Must be last.
		// ----------------------------------------------------------------

		Vector<int> bones;
		Vector<float> weights;

		bool operator==(const Vertex& p_vertex) const;
		uint32_t hash() const;
	};

	enum CustomFormat
	{
		CUSTOM_RGBA8_UNORM = RSE::ARRAY_CUSTOM_RGBA8_UNORM,
		CUSTOM_RGBA8_SNORM = RSE::ARRAY_CUSTOM_RGBA8_SNORM,
		CUSTOM_RG_HALF = RSE::ARRAY_CUSTOM_RG_HALF,
		CUSTOM_RGBA_HALF = RSE::ARRAY_CUSTOM_RGBA_HALF,
		CUSTOM_R_FLOAT = RSE::ARRAY_CUSTOM_R_FLOAT,
		CUSTOM_RG_FLOAT = RSE::ARRAY_CUSTOM_RG_FLOAT,
		CUSTOM_RGB_FLOAT = RSE::ARRAY_CUSTOM_RGB_FLOAT,
		CUSTOM_RGBA_FLOAT = RSE::ARRAY_CUSTOM_RGBA_FLOAT,
		CUSTOM_MAX = RSE::ARRAY_CUSTOM_MAX
	};

	enum SkinWeightCount
	{
		SKIN_4_WEIGHTS,
		SKIN_8_WEIGHTS
	};

	enum
	{
		/* Do not move vertices that are located on the topological border (vertices on triangle
		   edges that don't have a paired triangle). Useful for simplifying portions of the larger
		   mesh. */
		SIMPLIFY_LOCK_BORDER = 1 << 0, // From meshopt_SimplifyLockBorder
		/* Improve simplification performance assuming input indices are a sparse subset of the
		   mesh. Note that error becomes relative to subset extents. */
		SIMPLIFY_SPARSE = 1 << 1, // From meshopt_SimplifySparse
		/* Treat error limit and resulting error as absolute instead of relative to mesh extents. */
		SIMPLIFY_ERROR_ABSOLUTE = 1 << 2, // From meshopt_SimplifyErrorAbsolute
		/* Remove disconnected parts of the mesh during simplification incrementally, regardless of
		   the topological restrictions inside components. */
		SIMPLIFY_PRUNE = 1 << 3, // From meshopt_SimplifyPrune
		/* Produce more regular triangle sizes and shapes during simplification, at some cost to
		   geometric quality. */
		SIMPLIFY_REGULARIZE = 1 << 4, // From meshopt_SimplifyRegularize
		/* Allow collapses across attribute discontinuities, except for vertices that are tagged
		   with 0x02 in vertex_lock. */
		SIMPLIFY_PERMISSIVE = 1 << 5, // From meshopt_SimplifyPermissive
		/* Produce tangents compatible with MikkTSpace (same weighting and fallbacks) at the cost of
		   reduced quality. Not recommended unless normal maps are baked. */
		TANGENT_COMPATIBLE = 1 << 0, // From meshopt_TangentCompatible
	};

	typedef void (*OptimizeVertexCacheFunc)(unsigned int* destination, const unsigned int* indices,
		size_t index_count, size_t vertex_count);
	static OptimizeVertexCacheFunc optimize_vertex_cache_func;
	typedef size_t (*OptimizeVertexFetchRemapFunc)(unsigned int* destination,
		const unsigned int* indices, size_t index_count, size_t vertex_count);
	static OptimizeVertexFetchRemapFunc optimize_vertex_fetch_remap_func;
	typedef size_t (*SimplifyFunc)(unsigned int* destination, const unsigned int* indices,
		size_t index_count, const float* vertex_positions, size_t vertex_count,
		size_t vertex_positions_stride, size_t target_index_count, float target_error,
		unsigned int options, float* r_error);
	static SimplifyFunc simplify_func;
	typedef size_t (*SimplifyWithAttribFunc)(unsigned int* destination, const unsigned int* indices,
		size_t index_count, const float* vertex_data, size_t vertex_count, size_t vertex_stride,
		const float* attributes, size_t attribute_stride, const float* attribute_weights,
		size_t attribute_count, const unsigned char* vertex_lock, size_t target_index_count,
		float target_error, unsigned int options, float* result_error);
	static SimplifyWithAttribFunc simplify_with_attrib_func;
	typedef float (*SimplifyScaleFunc)(
		const float* vertex_positions, size_t vertex_count, size_t vertex_positions_stride);
	static SimplifyScaleFunc simplify_scale_func;
	typedef size_t (*GenerateRemapFunc)(unsigned int* destination, const unsigned int* indices,
		size_t index_count, const void* vertices, size_t vertex_count, size_t vertex_size);
	static GenerateRemapFunc generate_remap_func;
	typedef void (*RemapVertexFunc)(void* destination, const void* vertices, size_t vertex_count,
		size_t vertex_size, const unsigned int* remap);
	static RemapVertexFunc remap_vertex_func;
	typedef void (*RemapIndexFunc)(unsigned int* destination, const unsigned int* indices,
		size_t index_count, const unsigned int* remap);
	static RemapIndexFunc remap_index_func;
	typedef void (*GenerateTangentsFunc)(float* result, const unsigned int* indices,
		size_t index_count, const float* vertex_positions, size_t vertex_count,
		size_t vertex_positions_stride, const float* vertex_normals, size_t vertex_normals_stride,
		const float* vertex_uvs, size_t vertex_uvs_stride, unsigned int options);
	static GenerateTangentsFunc generate_tangents_func;
	static void strip_mesh_arrays(PackedVector3Array& r_vertices, PackedInt32Array& r_indices);

private:
	using SmoothGroupVertex = Pair<Vector3, uint32_t>;

	bool begun = false;
	bool first = false;
	Mesh::PrimitiveType primitive = Mesh::PRIMITIVE_LINES;
	uint64_t format = 0;
	Ref<Material> material;
	// arrays
	LocalVector<Vertex> vertex_array;
	LocalVector<int> index_array;

	// memory
	Color last_color;
	Vector3 last_normal;
	Vector2 last_uv;
	Vector2 last_uv2;
	Vector<int> last_bones;
	Vector<float> last_weights;
	Vector4 last_tangent;
	uint32_t last_smooth_group = 0;

	SkinWeightCount skin_weights = SKIN_4_WEIGHTS;

	Color last_custom[RSE::ARRAY_CUSTOM_COUNT];

	CustomFormat last_custom_format[RSE::ARRAY_CUSTOM_COUNT];

	void _create_list(const Ref<Mesh>& p_existing, int p_surface, LocalVector<Vertex>* r_vertex,
		LocalVector<int>* r_index, uint64_t& lformat);

	void _generate_tangents_bind();

protected:

public:
	void set_skin_weight_count(SkinWeightCount p_weights);
	SkinWeightCount get_skin_weight_count() const;

	void set_custom_format(int p_channel_index, CustomFormat p_format);
	CustomFormat get_custom_format(int p_channel_index) const;

	Mesh::PrimitiveType get_primitive_type() const;

	void begin(Mesh::PrimitiveType p_primitive);

	void set_color(Color p_color);
	void set_normal(const Vector3& p_normal);
	void set_tangent(const Plane& p_tangent);
	void set_uv(const Vector2& p_uv);
	void set_uv2(const Vector2& p_uv2);
	void set_custom(int p_channel_index, const Color& p_custom);
	void set_bones(const Vector<int>& p_bones);
	void set_weights(const Vector<float>& p_weights);
	void set_smooth_group(uint32_t p_group);

	void add_vertex(const Vector3& p_vertex);

	void add_triangle_fan(const Vector<Vector3>& p_vertices,
		const Vector<Vector2>& p_uvs = Vector<Vector2>(),
		const Vector<Color>& p_colors = Vector<Color>(),
		const Vector<Vector2>& p_uv2s = Vector<Vector2>(),
		const Vector<Vector3>& p_normals = Vector<Vector3>(),
		const Vector<Plane>& p_tangents = Vector<Plane>());

	void add_index(int p_index);

	void index();
	void deindex();
	void generate_normals(bool p_flip = false);
	void generate_tangents(bool p_split = false);

	void optimize_indices_for_cache();
	AABB get_aabb() const;
	Vector<int> generate_lod(float p_threshold, int p_target_index_count = 3);

	void set_material(const Ref<Material>& p_material);
	Ref<Material> get_material() const;

	void clear();

	LocalVector<Vertex>& get_vertex_array() { return vertex_array; }

	void create_from(const Ref<Mesh>& p_existing, int p_surface);
	void create_from_blend_shape(
		const Ref<Mesh>& p_existing, int p_surface, const String& p_blend_shape_name);
	void append_from(const Ref<Mesh>& p_existing, int p_surface, const Transform3D& p_xform);
	Ref<ArrayMesh> commit(
		const Ref<ArrayMesh>& p_existing = Ref<ArrayMesh>(), uint64_t p_compress_flags = 0);

	SurfaceTool();
};

#include "core/os/mutex.h"

class NavigationMesh : public Resource
{
	RWLock rwlock;

	Vector<Vector3> vertices;
	Vector<Vector<int>> polygons;
	Ref<ArrayMesh> debug_mesh;

protected:

public:
	enum SamplePartitionType
	{
		SAMPLE_PARTITION_WATERSHED = 0,
		SAMPLE_PARTITION_MONOTONE,
		SAMPLE_PARTITION_LAYERS,
		SAMPLE_PARTITION_MAX
	};

	enum ParsedGeometryType
	{
		PARSED_GEOMETRY_MESH_INSTANCES = 0,
		PARSED_GEOMETRY_STATIC_COLLIDERS,
		PARSED_GEOMETRY_BOTH,
		PARSED_GEOMETRY_MAX
	};

	enum SourceGeometryMode
	{
		SOURCE_GEOMETRY_ROOT_NODE_CHILDREN = 0,
		SOURCE_GEOMETRY_GROUPS_WITH_CHILDREN,
		SOURCE_GEOMETRY_GROUPS_EXPLICIT,
		SOURCE_GEOMETRY_MAX
	};

protected:
	float cell_size = 0.25f;
	float cell_height = 0.25f;
	float border_size = 0.0f;
	float agent_height = 1.5f;
	float agent_radius = 0.5f;
	float agent_max_climb = 0.25f;
	float agent_max_slope = 45.0f;
	float region_min_size = 2.0f;
	float region_merge_size = 20.0f;
	float edge_max_length = 0.0f;
	float edge_max_error = 1.3f;
	float vertices_per_polygon = 6.0f;
	float detail_sample_distance = 6.0f;
	float detail_sample_max_error = 1.0f;

	SamplePartitionType partition_type = SAMPLE_PARTITION_WATERSHED;
	ParsedGeometryType parsed_geometry_type = PARSED_GEOMETRY_BOTH;
	uint32_t collision_mask = 0xFFFFFFFF;

	SourceGeometryMode source_geometry_mode = SOURCE_GEOMETRY_ROOT_NODE_CHILDREN;
	String source_group_name = "navigation_mesh_source_group";

	bool filter_low_hanging_obstacles = false;
	bool filter_ledge_spans = false;
	bool filter_walkable_low_height_spans = false;
	AABB filter_baking_aabb;
	Vector3 filter_baking_aabb_offset;

public:
	NavigationMesh();

	// Recast settings
	void set_sample_partition_type(SamplePartitionType p_value);
	SamplePartitionType get_sample_partition_type() const;

	void set_parsed_geometry_type(ParsedGeometryType p_value);
	ParsedGeometryType get_parsed_geometry_type() const;

	void set_collision_mask(uint32_t p_mask);
	uint32_t get_collision_mask() const;

	void set_collision_mask_value(int p_layer_number, bool p_value);
	bool get_collision_mask_value(int p_layer_number) const;

	void set_source_geometry_mode(SourceGeometryMode p_geometry_mode);
	SourceGeometryMode get_source_geometry_mode() const;

	void set_source_group_name(const String& p_group_name);
	String get_source_group_name() const;

	void set_cell_size(float p_value);
	float get_cell_size() const;

	void set_cell_height(float p_value);
	float get_cell_height() const;

	void set_border_size(float p_value);
	float get_border_size() const;

	void set_agent_height(float p_value);
	float get_agent_height() const;

	void set_agent_radius(float p_value);
	float get_agent_radius();

	void set_agent_max_climb(float p_value);
	float get_agent_max_climb() const;

	void set_agent_max_slope(float p_value);
	float get_agent_max_slope() const;

	void set_region_min_size(float p_value);
	float get_region_min_size() const;

	void set_region_merge_size(float p_value);
	float get_region_merge_size() const;

	void set_edge_max_length(float p_value);
	float get_edge_max_length() const;

	void set_edge_max_error(float p_value);
	float get_edge_max_error() const;

	void set_vertices_per_polygon(float p_value);
	float get_vertices_per_polygon() const;

	void set_detail_sample_distance(float p_value);
	float get_detail_sample_distance() const;

	void set_detail_sample_max_error(float p_value);
	float get_detail_sample_max_error() const;

	void set_filter_low_hanging_obstacles(bool p_value);
	bool get_filter_low_hanging_obstacles() const;

	void set_filter_ledge_spans(bool p_value);
	bool get_filter_ledge_spans() const;

	void set_filter_walkable_low_height_spans(bool p_value);
	bool get_filter_walkable_low_height_spans() const;

	void set_filter_baking_aabb(const AABB& p_aabb);
	AABB get_filter_baking_aabb() const;

	void set_filter_baking_aabb_offset(const Vector3& p_aabb_offset);
	Vector3 get_filter_baking_aabb_offset() const;

	void create_from_mesh(const Ref<Mesh>& p_mesh);

	void set_vertices(const Vector<Vector3>& p_vertices);
	Vector<Vector3> get_vertices() const;

	void add_polygon(const Vector<int>& p_polygon);
	int get_polygon_count() const;
	Vector<int> get_polygon(int p_idx);
	void clear_polygons();
	void set_polygons(const Vector<Vector<int>>& p_polygons);
	Vector<Vector<int>> get_polygons() const;

	void clear();

	void set_data(const Vector<Vector3>& p_vertices, const Vector<Vector<int>>& p_polygons);
	void get_data(Vector<Vector3>& r_vertices, Vector<Vector<int>>& r_polygons);

#ifdef DEBUG_ENABLED
	Ref<ArrayMesh> get_debug_mesh();
#endif // DEBUG_ENABLED
};

#include "core/io/ip.h"

#ifndef PHYSICS_3D_DISABLED

#endif // PHYSICS_3D_DISABLED

// The following classes are used by importers instead of ArrayMesh and MeshInstance3D
// so the data is not registered (hence, quality loss), importing happens faster and
// its easier to modify before saving

using BlendShape = Pair<uint32_t, uint32_t>;

class ImporterMesh : public Resource
{
	using SurfaceLOD = Pair<Vector<int>, float>;
	using Surface = std::tuple<Mesh::PrimitiveType, Vector<BlendShape>, Vector<SurfaceLOD>, Ref<Material>, String, uint64_t>;

	Vector<Surface> surfaces;
	Vector<String> blend_shapes;
	Mesh::BlendShapeMode blend_shape_mode = Mesh::BLEND_SHAPE_MODE_NORMALIZED;

	Ref<ArrayMesh> mesh;

	Ref<ImporterMesh> shadow_mesh;

	Size2i lightmap_size_hint;

protected:

public:
	void add_blend_shape(const String& p_name);
	int get_blend_shape_count() const;
	String get_blend_shape_name(int p_blend_shape) const;

	static String validate_blend_shape_name(const String& p_name);

	int get_surface_count() const;

	void set_blend_shape_mode(Mesh::BlendShapeMode p_blend_shape_mode);
	Mesh::BlendShapeMode get_blend_shape_mode() const;

	Mesh::PrimitiveType get_surface_primitive_type(int p_surface);
	String get_surface_name(int p_surface) const;
	void set_surface_name(int p_surface, const String& p_name);
	int get_surface_lod_count(int p_surface) const;
	Vector<int> get_surface_lod_indices(int p_surface, int p_lod) const;
	float get_surface_lod_size(int p_surface, int p_lod) const;
	Ref<Material> get_surface_material(int p_surface) const;
	uint64_t get_surface_format(int p_surface) const;

	void set_surface_material(int p_surface, const Ref<Material>& p_material);

	void optimize_indices();

	void create_shadow_mesh();
	Ref<ImporterMesh> get_shadow_mesh() const;

	Vector<Face3> get_faces() const;
#ifndef PHYSICS_3D_DISABLED
	Vector<Ref<Shape3D>> convex_decompose(
		const Ref<MeshConvexDecompositionSettings>& p_settings) const;
	Ref<Shape3D> create_convex_shape(
		bool p_clean = true, bool p_simplify = false) const;
	Ref<Shape3D> create_trimesh_shape() const;
#endif // PHYSICS_3D_DISABLED
	Ref<NavigationMesh> create_navigation_mesh();
	Error lightmap_unwrap_cached(const Transform3D& p_base_transform, float p_texel_size,
		const Vector<uint8_t>& p_src_cache, Vector<uint8_t>& r_dst_cache);

	void set_lightmap_size_hint(const Size2i& p_size);
	Size2i get_lightmap_size_hint() const;

	bool has_mesh() const;
	Ref<ArrayMesh> get_mesh(const Ref<ArrayMesh>& p_base = Ref<ArrayMesh>());
	static Ref<ImporterMesh> from_mesh(const Ref<Mesh>& p_mesh);
	void clear();
};

#include <memory>

/**
	Parameterized procedural single-surface mesh covering box, capsule, cylinder,
	plane, quad, prism, sphere, torus, point, tube trail, ribbon trail, and 3D text.
*/
class PrimitiveMesh : public Mesh
{
public:
	enum MeshType
	{
		MESH_BOX,
		MESH_CAPSULE,
		MESH_CYLINDER,
		MESH_PLANE,
		MESH_QUAD,
		MESH_PRISM,
		MESH_SPHERE,
		MESH_TORUS,
		MESH_POINT,
		MESH_TUBE_TRAIL,
		MESH_RIBBON_TRAIL,
		MESH_TEXT,
	};

	enum Orientation
	{
		FACE_X,
		FACE_Y,
		FACE_Z,
	};

	enum RibbonShape
	{
		SHAPE_FLAT,
		SHAPE_CROSS,
	};

private:


	using TextMeshState = std::tuple<
		RID, Vector<RID>, String, String, int, Ref<Font>,
		TextServer::AutowrapMode, uint32_t, float, float, Point2,
		HorizontalAlignment, VerticalAlignment, bool, String,
		TextServer::Direction, TextServer::StructuredTextParser,
		real_t, real_t, real_t, bool, bool, bool, bool>;
	static inline TextMeshState make_text_mesh_state()
	{
		return TextMeshState{
			RID(), Vector<RID>(), String(), String(), 16, Ref<Font>(),
			TextServer::AUTOWRAP_OFF,
			TextServer::JUSTIFICATION_WORD_BOUND | TextServer::JUSTIFICATION_KASHIDA |
				TextServer::JUSTIFICATION_SKIP_LAST_LINE | TextServer::JUSTIFICATION_DO_NOT_SKIP_SINGLE_LINE,
			500.0f, 0.0f, Point2(),
			HORIZONTAL_ALIGNMENT_CENTER, VERTICAL_ALIGNMENT_CENTER, false, String(),
			TextServer::DIRECTION_AUTO, TextServer::STRUCTURED_TEXT_DEFAULT,
			0.05, 0.01, 0.5, true, true, true, true};
	}

	MeshType mesh_type = MESH_BOX;

	RID mesh;
	mutable AABB aabb;
	AABB custom_aabb;

	mutable int array_len = 0;
	mutable int index_array_len = 0;

	Ref<Material> material;
	bool flip_faces = false;

	bool add_uv2 = false;
	float uv2_padding = 2.0f;

	mutable bool pending_request = true;
	Mesh::PrimitiveType primitive_type = Mesh::PRIMITIVE_TRIANGLES;
	float texel_size = 0.2f;

	Vector3 box_prism_size = Vector3(1.0f, 1.0f, 1.0f);
	float box_prism_left_to_right = 0.5f;
	int box_prism_subdivide_w = 0;
	int box_prism_subdivide_h = 0;
	int box_prism_subdivide_d = 0;
	Size2 plane_size = Size2(2.0f, 2.0f);
	Vector3 plane_center_offset;
	Orientation plane_orientation = FACE_Y;
	float radial_radius = 0.5f;
	float radial_top_radius = 0.5f;
	float radial_bottom_radius = 0.5f;
	float radial_inner_radius = 0.5f;
	float radial_outer_radius = 1.0f;
	float radial_height = 2.0f;
	int radial_radial_segments = 64;
	int radial_rings = 8;
	int radial_ring_segments = 32;
	bool radial_cap_top = true;
	bool radial_cap_bottom = true;
	bool radial_is_hemisphere = false;
	float trail_ribbon_size = 1.0f;
	int trail_radial_steps = 8;
	int trail_sections = 5;
	float trail_section_length = 0.2f;
	int trail_section_rings = 3;
	int trail_section_segments = 3;
	RibbonShape trail_ribbon_shape = SHAPE_CROSS;
	Ref<Curve> trail_curve;
	std::unique_ptr<TextMeshState> text_state;

	void _apply_mesh_type_defaults(MeshType p_type);
	TextMeshState& _ensure_text_state();
	const TextMeshState& _get_text_state() const;

	Vector2 get_uv2_scale(Vector2 p_margin_scale = Vector2(1.0f, 1.0f)) const;
	float get_lightmap_texel_size() const;

	void _update() const;
	void _update_lightmap_size();
	void _on_settings_changed();
	void _curve_changed();
	void _font_changed();

public:
	PrimitiveMesh(MeshType p_type = MESH_BOX);
	virtual ~PrimitiveMesh() override;

	void set_mesh_type(MeshType p_type);
	MeshType get_mesh_type() const { return mesh_type; }

	virtual int get_surface_count() const override;
	virtual int surface_get_array_len(int p_idx) const override;
	virtual int surface_get_array_index_len(int p_idx) const override;
	virtual uint32_t surface_get_format(int p_idx) const override;
	virtual Mesh::PrimitiveType surface_get_primitive_type(int p_idx) const override;
	virtual void surface_set_material(int p_idx, const Ref<Material>& p_material) override;
	virtual Ref<Material> surface_get_material(int p_idx) const override;
	virtual int get_blend_shape_count() const override;
	virtual String get_blend_shape_name(int p_index) const override;
	virtual void set_blend_shape_name(int p_index, const String& p_name) override;
	virtual AABB get_aabb() const override;
	virtual RID get_rid() const override;
	virtual int get_builtin_bind_pose_count() const override;
	virtual Transform3D get_builtin_bind_pose(int p_index) const override;

	void set_material(const Ref<Material>& p_material);
	Ref<Material> get_material() const;

	void set_custom_aabb(const AABB& p_custom);
	AABB get_custom_aabb() const;

	void set_flip_faces(bool p_enable);
	bool get_flip_faces() const;

	void set_add_uv2(bool p_enable);
	bool get_add_uv2() const { return add_uv2; }

	void set_uv2_padding(float p_padding);
	float get_uv2_padding() const { return uv2_padding; }

	void request_update();

	// Box / Prism / Plane / Quad parameters.
	void set_size(const Vector3& p_size);
	Vector3 get_size() const;

	void set_plane_size(const Size2& p_size);
	Size2 get_plane_size() const;
	void set_size(const Size2& p_size) { set_plane_size(p_size); }

	void set_subdivide_width(int p_divisions);
	int get_subdivide_width() const;

	void set_subdivide_height(int p_divisions);
	int get_subdivide_height() const;

	void set_subdivide_depth(int p_divisions);
	int get_subdivide_depth() const;

	void set_center_offset(const Vector3& p_offset);
	Vector3 get_center_offset() const;

	void set_orientation(Orientation p_orientation);
	Orientation get_orientation() const;

	void set_left_to_right(float p_left_to_right);
	float get_left_to_right() const;

	// Capsule / Cylinder / Sphere / Torus parameters.
	void set_radius(float p_radius);
	float get_radius() const;

	void set_top_radius(float p_radius);
	float get_top_radius() const;

	void set_bottom_radius(float p_radius);
	float get_bottom_radius() const;

	void set_inner_radius(float p_inner_radius);
	float get_inner_radius() const;

	void set_outer_radius(float p_outer_radius);
	float get_outer_radius() const;

	void set_height(float p_height);
	float get_height() const;

	void set_radial_segments(int p_segments);
	int get_radial_segments() const;

	void set_rings(int p_rings);
	int get_rings() const;

	void set_ring_segments(int p_ring_segments);
	int get_ring_segments() const;

	void set_cap_top(bool p_cap_top);
	bool is_cap_top() const;

	void set_cap_bottom(bool p_cap_bottom);
	bool is_cap_bottom() const;

	void set_is_hemisphere(bool p_is_hemisphere);
	bool get_is_hemisphere() const;

	// TubeTrail / RibbonTrail parameters.
	void set_radial_steps(int p_radial_steps);
	int get_radial_steps() const;

	void set_sections(int p_sections);
	int get_sections() const;

	void set_section_length(float p_section_length);
	float get_section_length() const;

	void set_section_rings(int p_section_rings);
	int get_section_rings() const;

	void set_section_segments(int p_section_segments);
	int get_section_segments() const;

	void set_ribbon_size(float p_size);
	float get_ribbon_size() const;

	void set_ribbon_shape(RibbonShape p_shape);
	RibbonShape get_ribbon_shape() const;
	void set_shape(RibbonShape p_shape) { set_ribbon_shape(p_shape); }
	RibbonShape get_shape() const { return get_ribbon_shape(); }

	void set_curve(const Ref<Curve>& p_curve);
	Ref<Curve> get_curve() const;

	// Text parameters.
	void set_horizontal_alignment(HorizontalAlignment p_alignment);
	HorizontalAlignment get_horizontal_alignment() const;

	void set_vertical_alignment(VerticalAlignment p_alignment);
	VerticalAlignment get_vertical_alignment() const;

	void set_text(const String& p_string);
	String get_text() const;

	void set_font(const Ref<Font>& p_font);
	Ref<Font> get_font() const;
	Ref<Font> _get_font_or_default() const;

	void set_font_size(int p_size);
	int get_font_size() const;

	void set_line_spacing(float p_line_spacing);
	float get_line_spacing() const;

	void set_autowrap_mode(TextServer::AutowrapMode p_mode);
	TextServer::AutowrapMode get_autowrap_mode() const;

	void set_justification_flags(uint32_t p_flags);
	uint32_t get_justification_flags() const;

	void set_text_direction(TextServer::Direction p_text_direction);
	TextServer::Direction get_text_direction() const;

	void set_language(const String& p_language);
	String get_language() const;

	void set_structured_text_bidi_override(TextServer::StructuredTextParser p_parser);
	TextServer::StructuredTextParser get_structured_text_bidi_override() const;

	void set_uppercase(bool p_uppercase);
	bool is_uppercase() const;

	void set_width(real_t p_width);
	real_t get_width() const;

	void set_depth(real_t p_depth);
	real_t get_depth() const;

	void set_curve_step(real_t p_step);
	real_t get_curve_step() const;

	void set_pixel_size(real_t p_amount);
	real_t get_pixel_size() const;

	void set_offset(const Point2& p_offset);
	Point2 get_offset() const;
};

#include "core/io/ip.h"

#ifndef PHYSICS_3D_DISABLED

#endif // PHYSICS_3D_DISABLED

class MeshLibrary : public Resource
{
	static inline PropertyListHelper base_property_helper;
	PropertyListHelper property_helper;
	bool init_property = false;

	bool _validate_index(int p_idx);

public:
#ifndef PHYSICS_3D_DISABLED
	using ShapeData = Pair<Ref<Shape3D>, Transform3D>;
#endif // PHYSICS_3D_DISABLED

	using Item = std::tuple<String, String, Ref<Mesh>, Transform3D, RSE::ShadowCastingSetting, Vector<ShapeData>, Ref<Texture2D>, Ref<NavigationMesh>, Transform3D, uint32_t>;
	static inline Item make_item()
	{
		return Item(String(), String(), Ref<Mesh>(), Transform3D(), RSE::SHADOW_CASTING_SETTING_ON, Vector<ShapeData>(), Ref<Texture2D>(), Ref<NavigationMesh>(), Transform3D(), 1);
	}

private:
	RBMap<int, Item> item_map;

protected:
	bool _property_can_revert(const String& p_name) const
	{
		return property_helper.property_can_revert(p_name);
	}

	virtual void reset_state() override;

public:
	void create_item(int p_item);
	void set_item_name(int p_item, const String& p_name);
	void set_item_category(int p_item, const String& p_category);
	void set_item_mesh(int p_item, const Ref<Mesh>& p_mesh);
	void set_item_mesh_transform(int p_item, const Transform3D& p_transform);
	void set_item_mesh_cast_shadow(int p_item, RSE::ShadowCastingSetting p_shadow_casting_setting);
#ifndef NAVIGATION_3D_DISABLED
	void set_item_navigation_mesh(int p_item, const Ref<NavigationMesh>& p_navigation_mesh);
	void set_item_navigation_mesh_transform(int p_item, const Transform3D& p_transform);
	void set_item_navigation_layers(int p_item, uint32_t p_navigation_layers);
#endif // NAVIGATION_3D_DISABLED

#ifndef PHYSICS_3D_DISABLED
	void set_item_shapes(int p_item, const Vector<ShapeData>& p_shapes);
#endif // PHYSICS_3D_DISABLED
	void set_item_preview(int p_item, const Ref<Texture2D>& p_preview);

	String get_item_name(int p_item) const;
	String get_item_category(int p_item) const;
	Ref<Mesh> get_item_mesh(int p_item) const;
	Transform3D get_item_mesh_transform(int p_item) const;
	RSE::ShadowCastingSetting get_item_mesh_cast_shadow(int p_item) const;
	Ref<NavigationMesh> get_item_navigation_mesh(int p_item) const;
	Transform3D get_item_navigation_mesh_transform(int p_item) const;
	uint32_t get_item_navigation_layers(int p_item) const;
#ifndef PHYSICS_3D_DISABLED
	Vector<ShapeData> get_item_shapes(int p_item) const;
#endif // PHYSICS_3D_DISABLED
	Ref<Texture2D> get_item_preview(int p_item) const;

	void remove_item(int p_item);
	bool has_item(int p_item) const;

	void clear();

	int find_item_by_name(const String& p_name) const;

	Vector<int> get_item_list() const;

	int get_item_count() const { return item_map.size(); }

	int get_last_unused_item_id() const;

	MeshLibrary();
};

#include "core/math/vector2.h"
#include "core/io/ip.h"
#include "core/math/vector2.h"

template <typename VecT>
using PhysicsRayParametersT = std::tuple<VecT, VecT, HashSet<RID>, uint32_t, bool, bool, bool, bool, bool>;
template <typename VecT>
inline PhysicsRayParametersT<VecT> make_physics_ray_params()
{
	return PhysicsRayParametersT<VecT>(VecT(), VecT(), HashSet<RID>(), UINT32_MAX, true, false, false, true, false);
}

template <typename VecT>
using PhysicsRayResultT = std::tuple<VecT, VecT, RID, int, int>;
template <typename VecT>
inline PhysicsRayResultT<VecT> make_physics_ray_result()
{
	return PhysicsRayResultT<VecT>(VecT(), VecT(), RID(), 0, -1);
}

using PhysicsShapeResult = Pair<RID, int>;

template <typename VecT, typename XformT = Transform2D>
using PhysicsShapeParametersT = std::tuple<RID, XformT, VecT, real_t, HashSet<RID>, uint32_t, bool, bool>;
template <typename VecT, typename XformT = Transform2D>
inline PhysicsShapeParametersT<VecT, XformT> make_physics_shape_params()
{
	return PhysicsShapeParametersT<VecT, XformT>(RID(), XformT(), VecT(), 0.0, HashSet<RID>(), UINT32_MAX, true, false);
}

template <typename VecT>
using PhysicsPointParametersT = std::tuple<VecT, HashSet<RID>, uint32_t, bool, bool, bool>;
template <typename VecT>
inline PhysicsPointParametersT<VecT> make_physics_point_params()
{
	return PhysicsPointParametersT<VecT>(VecT(), HashSet<RID>(), UINT32_MAX, true, false, false);
}

template <typename VecT>
using PhysicsShapeRestInfoT = std::tuple<VecT, VecT, RID, int, VecT>;

namespace PhysicsServer2DTypes
{

using RayParameters = PhysicsRayParametersT<Vector2>;
using RayResult = PhysicsRayResultT<Vector2>;
using ShapeResult = PhysicsShapeResult;
using PointParameters = PhysicsPointParametersT<Vector2>;
using ShapeParameters = PhysicsShapeParametersT<Vector2, Transform2D>;
using ShapeRestInfo = PhysicsShapeRestInfoT<Vector2>;

using MotionParameters = std::tuple<Vector2, real_t, bool, HashSet<RID>, bool>;
inline MotionParameters make_motion_params(const Vector2& p_motion = Vector2(), real_t p_margin = 0.08, bool p_recovery = false)
{
	return MotionParameters(p_motion, p_margin, false, HashSet<RID>(), p_recovery);
}

using MotionResult = std::tuple<Vector2, Vector2, Vector2, Vector2, Vector2, real_t, real_t, real_t, int, RID, int>;

#ifndef DISABLE_DEPRECATED
// Graveyard.
#endif

} // namespace PhysicsServer2DTypes

// Alias to make it easier to use.
#define PS2DT PhysicsServer2DTypes

#include "core/io/ip.h"

template <typename T> class TypedArray;

#include "core/io/ip.h"

class Resource;
template <typename T> class Ref;

class GodotSpace2D;

class PhysicsDirectSpaceState2D final
{
	GodotSpace2D* space = nullptr;

public:
	PhysicsDirectSpaceState2D() = default;
	explicit PhysicsDirectSpaceState2D(GodotSpace2D* p_space);

	bool intersect_ray(
		const PS2DT::RayParameters& p_parameters, PS2DT::RayResult& r_result);

	int intersect_point(const PS2DT::PointParameters& p_parameters,
		PS2DT::ShapeResult* r_results, int p_result_max);

	int intersect_shape(const PS2DT::ShapeParameters& p_parameters,
		PS2DT::ShapeResult* r_results, int p_result_max);
	bool cast_motion(const PS2DT::ShapeParameters& p_parameters, real_t& p_closest_safe,
		real_t& p_closest_unsafe);
	bool collide_shape(const PS2DT::ShapeParameters& p_parameters, Vector2* r_results,
		int p_result_max, int& r_result_count);
	bool rest_info(
		const PS2DT::ShapeParameters& p_parameters, PS2DT::ShapeRestInfo* r_info);

	GodotSpace2D& get_space() const { return *space; }
};

class GodotBody2D;

class PhysicsDirectBodyState2D final
{
	GodotBody2D* body = nullptr;

public:
	PhysicsDirectBodyState2D() = default;
	explicit PhysicsDirectBodyState2D(GodotBody2D* p_body);

	Vector2 get_total_gravity() const;
	real_t get_total_linear_damp() const;
	real_t get_total_angular_damp() const;

	Vector2 get_center_of_mass() const;
	Vector2 get_center_of_mass_local() const;
	real_t get_inverse_mass() const;
	real_t get_inverse_inertia() const;

	void set_linear_velocity(const Vector2& p_velocity);
	Vector2 get_linear_velocity() const;

	void set_angular_velocity(real_t p_velocity);
	real_t get_angular_velocity() const;

	void set_transform(const Transform2D& p_transform);
	Transform2D get_transform() const;

	Vector2 get_velocity_at_local_position(const Vector2& p_position) const;

	void apply_central_impulse(const Vector2& p_impulse);
	void apply_torque_impulse(real_t p_torque);
	void apply_impulse(const Vector2& p_impulse, const Vector2& p_position = Vector2());

	void apply_central_force(const Vector2& p_force);
	void apply_force(const Vector2& p_force, const Vector2& p_position = Vector2());
	void apply_torque(real_t p_torque);

	void add_constant_central_force(const Vector2& p_force);
	void add_constant_force(const Vector2& p_force, const Vector2& p_position = Vector2());
	void add_constant_torque(real_t p_torque);

	void set_constant_force(const Vector2& p_force);
	Vector2 get_constant_force() const;

	void set_constant_torque(real_t p_torque);
	real_t get_constant_torque() const;

	void set_sleep_state(bool p_enable);
	bool is_sleeping() const;

	void set_collision_layer(uint32_t p_layer);
	uint32_t get_collision_layer() const;

	void set_collision_mask(uint32_t p_mask);
	uint32_t get_collision_mask() const;

	int get_contact_count() const;

	Vector2 get_contact_local_position(int p_contact_idx) const;
	Vector2 get_contact_local_normal(int p_contact_idx) const;
	int get_contact_local_shape(int p_contact_idx) const;
	Vector2 get_contact_local_velocity_at_position(int p_contact_idx) const;

	RID get_contact_collider(int p_contact_idx) const;
	Vector2 get_contact_collider_position(int p_contact_idx) const;
	int get_contact_collider_shape(int p_contact_idx) const;
	Vector2 get_contact_collider_velocity_at_position(int p_contact_idx) const;
	Vector2 get_contact_impulse(int p_contact_idx) const;

	real_t get_step() const;
	void integrate_forces();

	PhysicsDirectSpaceState2D* get_space_state();
};

namespace PhysicsServer2DEnums {

/* SHAPE API */

enum ShapeType {
	SHAPE_WORLD_BOUNDARY, ///< plane:"plane"
	SHAPE_SEPARATION_RAY, ///< float:"length"
	SHAPE_SEGMENT, ///< float:"length"
	SHAPE_CIRCLE, ///< float:"radius"
	SHAPE_RECTANGLE, ///< vec3:"extents"
	SHAPE_CAPSULE,
	SHAPE_CONVEX_POLYGON, ///< array of planes:"planes"
	SHAPE_CONCAVE_POLYGON, ///< Vector2 array:"triangles" , or Dictionary with "indices" (int array) and "triangles" (Vector2 array)
	SHAPE_CUSTOM, ///< Server-Implementation based custom shape, calling shape_create() with this value will result in an error
};

/* SPACE API */

enum SpaceParameter {
	SPACE_PARAM_CONTACT_RECYCLE_RADIUS,
	SPACE_PARAM_CONTACT_MAX_SEPARATION,
	SPACE_PARAM_CONTACT_MAX_ALLOWED_PENETRATION,
	SPACE_PARAM_CONTACT_DEFAULT_BIAS,
	SPACE_PARAM_BODY_LINEAR_VELOCITY_SLEEP_THRESHOLD,
	SPACE_PARAM_BODY_ANGULAR_VELOCITY_SLEEP_THRESHOLD,
	SPACE_PARAM_BODY_TIME_TO_SLEEP,
	SPACE_PARAM_CONSTRAINT_DEFAULT_BIAS,
	SPACE_PARAM_SOLVER_ITERATIONS,
};

/* AREA API */

enum AreaParameter {
	AREA_PARAM_GRAVITY_OVERRIDE_MODE,
	AREA_PARAM_GRAVITY,
	AREA_PARAM_GRAVITY_VECTOR,
	AREA_PARAM_GRAVITY_IS_POINT,
	AREA_PARAM_GRAVITY_POINT_UNIT_DISTANCE,
	AREA_PARAM_LINEAR_DAMP_OVERRIDE_MODE,
	AREA_PARAM_LINEAR_DAMP,
	AREA_PARAM_ANGULAR_DAMP_OVERRIDE_MODE,
	AREA_PARAM_ANGULAR_DAMP,
	AREA_PARAM_PRIORITY
};

enum AreaSpaceOverrideMode {
	AREA_SPACE_OVERRIDE_DISABLED,
	AREA_SPACE_OVERRIDE_COMBINE,
	AREA_SPACE_OVERRIDE_COMBINE_REPLACE, // Combines, then discards all subsequent calculations
	AREA_SPACE_OVERRIDE_REPLACE,
	AREA_SPACE_OVERRIDE_REPLACE_COMBINE // Discards all previous calculations, then keeps combining
};

/* BODY API */

enum BodyMode {
	BODY_MODE_STATIC,
	BODY_MODE_KINEMATIC,
	BODY_MODE_RIGID,
	BODY_MODE_RIGID_LINEAR,
};

enum BodyDampMode {
	BODY_DAMP_MODE_COMBINE,
	BODY_DAMP_MODE_REPLACE,
};

// common body variables
enum BodyParameter {
	BODY_PARAM_BOUNCE,
	BODY_PARAM_FRICTION,
	BODY_PARAM_MASS, ///< unused for static, always infinite
	BODY_PARAM_INERTIA,
	BODY_PARAM_CENTER_OF_MASS,
	BODY_PARAM_GRAVITY_SCALE,
	BODY_PARAM_LINEAR_DAMP_MODE,
	BODY_PARAM_ANGULAR_DAMP_MODE,
	BODY_PARAM_LINEAR_DAMP,
	BODY_PARAM_ANGULAR_DAMP,
	BODY_PARAM_MAX,
};

enum BodyState {
	BODY_STATE_TRANSFORM,
	BODY_STATE_LINEAR_VELOCITY,
	BODY_STATE_ANGULAR_VELOCITY,
	BODY_STATE_SLEEPING,
	BODY_STATE_CAN_SLEEP,
};

enum CCDMode {
	CCD_MODE_DISABLED,
	CCD_MODE_CAST_RAY,
	CCD_MODE_CAST_SHAPE,
};

/* JOINT API */

enum JointType {
	JOINT_TYPE_PIN,
	JOINT_TYPE_GROOVE,
	JOINT_TYPE_DAMPED_SPRING,
	JOINT_TYPE_MAX
};

enum JointParam {
	JOINT_PARAM_BIAS,
	JOINT_PARAM_MAX_BIAS,
	JOINT_PARAM_MAX_FORCE,
};

enum PinJointParam {
	PIN_JOINT_SOFTNESS,
	PIN_JOINT_LIMIT_UPPER,
	PIN_JOINT_LIMIT_LOWER,
	PIN_JOINT_MOTOR_TARGET_VELOCITY
};

enum PinJointFlag {
	PIN_JOINT_FLAG_ANGULAR_LIMIT_ENABLED,
	PIN_JOINT_FLAG_MOTOR_ENABLED
};

enum DampedSpringParam {
	DAMPED_SPRING_REST_LENGTH,
	DAMPED_SPRING_STIFFNESS,
	DAMPED_SPRING_DAMPING
};

/* QUERY API */

enum AreaBodyStatus {
	AREA_BODY_ADDED,
	AREA_BODY_REMOVED
};

enum ProcessInfo {
	INFO_ACTIVE_OBJECTS,
	INFO_COLLISION_PAIRS,
	INFO_ISLAND_COUNT
};

#ifndef DISABLE_DEPRECATED
// Graveyard.
#endif

} // namespace PhysicsServer2DEnums

// Alias to make it easier to use.
#define PS2DE PhysicsServer2DEnums

#include "core/io/ip.h"

class GodotPhysicsServer2D;
class PhysicsDirectSpaceState2D;
template <typename T> class TypedArray;

template <typename T> class Ref;

namespace PhysicsServer2D
{
	inline GodotPhysicsServer2D* server = nullptr;

	void initialize(bool p_using_threads = false);
	void finalize();
	_FORCE_INLINE_ bool is_initialized() { return server != nullptr; }
	_FORCE_INLINE_ GodotPhysicsServer2D* get_driver() { return server; }

	RID world_boundary_shape_create();
	RID separation_ray_shape_create();
	RID segment_shape_create();
	RID circle_shape_create();
	RID rectangle_shape_create();
	RID capsule_shape_create();
	RID convex_polygon_shape_create();
	RID concave_polygon_shape_create();
	void shape_set_custom_solver_bias(RID p_shape, real_t p_bias);
	PS2DE::ShapeType shape_get_type(RID p_shape);
	real_t shape_get_custom_solver_bias(RID p_shape);
	bool shape_collide(RID p_shape_A, const Transform2D& p_xform_A, const Vector2& p_motion_A, RID p_shape_B, const Transform2D& p_xform_B, const Vector2& p_motion_B, Vector2* r_results, int p_result_max, int& r_result_count);
	RID space_create();
	void space_set_active(RID p_space, bool p_active);
	bool space_is_active(RID p_space);
	void space_set_param(RID p_space, PS2DE::SpaceParameter p_param, real_t p_value);
	real_t space_get_param(RID p_space, PS2DE::SpaceParameter p_param);
	PhysicsDirectSpaceState2D* space_get_direct_state(RID p_space);
	void space_set_debug_contacts(RID p_space, int p_max_contacts);
	Vector<Vector2> space_get_contacts(RID p_space);
	int space_get_contact_count(RID p_space);
	RID area_create();
	void area_set_space(RID p_area, RID p_space);
	RID area_get_space(RID p_area);
	void area_add_shape(RID p_area, RID p_shape, const Transform2D& p_transform = Transform2D(), bool p_disabled = false);
	void area_set_shape(RID p_area, int p_shape_idx, RID p_shape);
	void area_set_shape_transform(RID p_area, int p_shape_idx, const Transform2D& p_transform);
	int area_get_shape_count(RID p_area);
	RID area_get_shape(RID p_area, int p_shape_idx);
	Transform2D area_get_shape_transform(RID p_area, int p_shape_idx);
	void area_remove_shape(RID p_area, int p_shape_idx);
	void area_clear_shapes(RID p_area);
	void area_set_shape_disabled(RID p_area, int p_shape, bool p_disabled);
	void area_set_transform(RID p_area, const Transform2D& p_transform);
	Transform2D area_get_transform(RID p_area);
	void area_set_collision_layer(RID p_area, uint32_t p_layer);
	uint32_t area_get_collision_layer(RID p_area);
	void area_set_collision_mask(RID p_area, uint32_t p_mask);
	uint32_t area_get_collision_mask(RID p_area);
	void area_set_monitorable(RID p_area, bool p_monitorable);
	void area_set_pickable(RID p_area, bool p_pickable);
	RID body_create();
	void body_set_space(RID p_body, RID p_space);
	RID body_get_space(RID p_body);
	void body_set_mode(RID p_body, PS2DE::BodyMode p_mode);
	PS2DE::BodyMode body_get_mode(RID p_body);
	void body_add_shape(RID p_body, RID p_shape, const Transform2D& p_transform = Transform2D(), bool p_disabled = false);
	void body_set_shape(RID p_body, int p_shape_idx, RID p_shape);
	void body_set_shape_transform(RID p_body, int p_shape_idx, const Transform2D& p_transform);
	int body_get_shape_count(RID p_body);
	RID body_get_shape(RID p_body, int p_shape_idx);
	Transform2D body_get_shape_transform(RID p_body, int p_shape_idx);
	void body_set_shape_disabled(RID p_body, int p_shape, bool p_disabled);
	void body_set_shape_as_one_way_collision(RID p_body, int p_shape, bool p_enabled, real_t p_margin = 0, const Vector2& p_direction = Vector2(0, 1));
	void body_remove_shape(RID p_body, int p_shape_idx);
	void body_clear_shapes(RID p_body);
	void body_set_continuous_collision_detection_mode(RID p_body, PS2DE::CCDMode p_mode);
	PS2DE::CCDMode body_get_continuous_collision_detection_mode(RID p_body);
	void body_set_collision_layer(RID p_body, uint32_t p_layer);
	uint32_t body_get_collision_layer(RID p_body);
	void body_set_collision_mask(RID p_body, uint32_t p_mask);
	uint32_t body_get_collision_mask(RID p_body);
	void body_set_collision_priority(RID p_body, real_t p_priority);
	real_t body_get_collision_priority(RID p_body);
	void body_reset_mass_properties(RID p_body);
	void body_apply_central_impulse(RID p_body, const Vector2& p_impulse);
	void body_apply_torque_impulse(RID p_body, real_t p_torque);
	void body_apply_impulse(RID p_body, const Vector2& p_impulse, const Vector2& p_position = Vector2());
	void body_apply_central_force(RID p_body, const Vector2& p_force);
	void body_apply_force(RID p_body, const Vector2& p_force, const Vector2& p_position = Vector2());
	void body_apply_torque(RID p_body, real_t p_torque);
	void body_add_constant_central_force(RID p_body, const Vector2& p_force);
	void body_add_constant_force(RID p_body, const Vector2& p_force, const Vector2& p_position = Vector2());
	void body_add_constant_torque(RID p_body, real_t p_torque);
	void body_set_constant_force(RID p_body, const Vector2& p_force);
	Vector2 body_get_constant_force(RID p_body);
	void body_set_constant_torque(RID p_body, real_t p_torque);
	real_t body_get_constant_torque(RID p_body);
	void body_set_axis_velocity(RID p_body, const Vector2& p_axis_velocity);
	void body_add_collision_exception(RID p_body, RID p_body_b);
	void body_remove_collision_exception(RID p_body, RID p_body_b);
	void body_get_collision_exceptions(RID p_body, List<RID>* p_exceptions);
	void body_set_max_contacts_reported(RID p_body, int p_contacts);
	int body_get_max_contacts_reported(RID p_body);
	void body_set_contacts_reported_depth_threshold(RID p_body, real_t p_threshold);
	real_t body_get_contacts_reported_depth_threshold(RID p_body);
	void body_set_omit_force_integration(RID p_body, bool p_omit);
	bool body_is_omitting_force_integration(RID p_body);
	bool body_collide_shape(RID p_body, int p_body_shape, RID p_shape, const Transform2D& p_shape_xform, const Vector2& p_motion, Vector2* r_results, int p_result_max, int& r_result_count);
	void body_set_pickable(RID p_body, bool p_pickable);
	PhysicsDirectBodyState2D* body_get_direct_state(RID p_body);
	bool body_test_motion(RID p_body, const PS2DT::MotionParameters& p_parameters, PS2DT::MotionResult* r_result = nullptr);
	RID joint_create();
	void joint_clear(RID p_joint);
	void joint_set_param(RID p_joint, PS2DE::JointParam p_param, real_t p_value);
	real_t joint_get_param(RID p_joint, PS2DE::JointParam p_param);
	void joint_disable_collisions_between_bodies(RID p_joint, const bool p_disable);
	bool joint_is_disabled_collisions_between_bodies(RID p_joint);
	void joint_make_pin(RID p_joint, const Vector2& p_anchor, RID p_body_a, RID p_body_b = RID());
	void joint_make_groove(RID p_joint, const Vector2& p_a_groove1, const Vector2& p_a_groove2, const Vector2& p_b_anchor, RID p_body_a, RID p_body_b);
	void joint_make_damped_spring(RID p_joint, const Vector2& p_anchor_a, const Vector2& p_anchor_b, RID p_body_a, RID p_body_b = RID());
	void pin_joint_set_param(RID p_joint, PS2DE::PinJointParam p_param, real_t p_value);
	real_t pin_joint_get_param(RID p_joint, PS2DE::PinJointParam p_param);
	void pin_joint_set_flag(RID p_joint, PS2DE::PinJointFlag p_flag, bool p_enabled);
	bool pin_joint_get_flag(RID p_joint, PS2DE::PinJointFlag p_flag);
	void damped_spring_joint_set_param(RID p_joint, PS2DE::DampedSpringParam p_param, real_t p_value);
	real_t damped_spring_joint_get_param(RID p_joint, PS2DE::DampedSpringParam p_param);
	PS2DE::JointType joint_get_type(RID p_joint);
	void free_rid(RID p_rid);
	void set_active(bool p_active);
	void init();
	void step(real_t p_step);
	void sync();
	void flush_queries();
	void end_sync();
	void finish();
	bool is_flushing_queries();
	int get_process_info(PS2DE::ProcessInfo p_info);
#ifndef DISABLE_DEPRECATED
	[[deprecated("Use `free_rid()` instead.")]] inline void free(RID p_rid) { free_rid(p_rid); }
#endif // DISABLE_DEPRECATED

} // namespace PhysicsServer2D

namespace PhysicsServer2DConstants {

constexpr int MAX_CONTACTS_REPORTED_2D_MAX = 4096;

} // namespace PhysicsServer2DConstants

// Alias to make it easier to use.
#define PS2DC PhysicsServer2DConstants

#ifndef VOLTAIRE_GAME_MODULE
#include "core/io/ip.h"
#include "core/io/ip.h"
#include "core/templates/list.h"
#include "core/math/vector2.h"
#include "core/io/ip.h"
#include "core/string/ustring.h"
#include "core/typedefs.h"
#include "core/io/ip.h"
#include "core/math/vector2.h"
#include "core/string/ustring.h"

class GodotCollisionObject2D;

class GodotShape2D final
{
public:
	// Returns true to stop the query.
	typedef bool (*QueryCallback)(void* p_userdata, GodotShape2D* p_convex);

	using ConvexPoint = Pair<Vector2, Vector2>;

	using ConcaveSegment = Vector2i;

	using BVH = Pair<Rect2, Vector2i>;

private:
	RID self;
	PS2DE::ShapeType type = PS2DE::SHAPE_CUSTOM;
	Rect2 aabb;
	bool configured = false;
	real_t custom_bias = 0.0;

	HashMap<GodotCollisionObject2D*, int> owners;

	// World boundary data
	Vector2 wb_normal;
	real_t wb_d = 0.0;

	// Separation ray data
	real_t ray_length = 0.0;
	bool slide_on_slope = false;

	// Segment data
	Vector2 seg_a;
	Vector2 seg_b;
	Vector2 seg_n;

	// Circle / Capsule data
	real_t radius = 0.0;
	real_t height = 0.0;

	// Rectangle data
	Vector2 half_extents;

	// Convex polygon data
	ConvexPoint* convex_points = nullptr;
	int convex_point_count = 0;

	// Concave polygon data
	Vector<ConcaveSegment> concave_segments;
	Vector<Point2> concave_points;
	Vector<BVH> concave_bvh;
	int concave_bvh_depth = 0;


	static constexpr double segment_is_valid_support_threshold = 0.99998;
	static inline const double segment_is_valid_support_threshold_lower =
		Math::sqrt(1.0 - segment_is_valid_support_threshold * segment_is_valid_support_threshold);

	void configure(const Rect2& p_aabb);
	int _generate_bvh(BVH* p_bvh, int p_len, int p_depth);

public:
	_FORCE_INLINE_ void set_self(const RID& p_self) { self = p_self; }

	_FORCE_INLINE_ RID get_self() const { return self; }

	_FORCE_INLINE_ PS2DE::ShapeType get_type() const { return type; }

	_FORCE_INLINE_ Rect2 get_aabb() const { return aabb; }

	_FORCE_INLINE_ bool is_configured() const { return configured; }

	_FORCE_INLINE_ bool allows_one_way_collision() const
	{
		return type != PS2DE::SHAPE_SEPARATION_RAY;
	}

	_FORCE_INLINE_ bool is_concave() const { return type == PS2DE::SHAPE_CONCAVE_POLYGON; }

	_FORCE_INLINE_ void set_custom_bias(real_t p_bias) { custom_bias = p_bias; }

	_FORCE_INLINE_ real_t get_custom_bias() const { return custom_bias; }

	void add_owner(GodotCollisionObject2D* p_owner);
	void remove_owner(GodotCollisionObject2D* p_owner);
	bool is_owner(GodotCollisionObject2D* p_owner) const;
	const HashMap<GodotCollisionObject2D*, int>& get_owners() const;

	// Typed shape configuration setters
	void set_world_boundary(const Vector2& p_normal, real_t p_d);
	void set_separation_ray(real_t p_length, bool p_slide_on_slope);
	void set_segment(const Vector2& p_a, const Vector2& p_b);
	void set_circle(real_t p_radius);
	void set_rectangle(const Vector2& p_half_extents);
	void set_capsule(real_t p_height, real_t p_radius);
	void set_convex_polygon(const Vector<Vector2>& p_points);
	void set_concave_polygon(const Vector<Vector2>& p_segments);

	// Shape-specific inline accessors
	_FORCE_INLINE_ const Vector2& get_world_boundary_normal() const { return wb_normal; }
	_FORCE_INLINE_ real_t get_world_boundary_d() const { return wb_d; }

	_FORCE_INLINE_ real_t get_length() const { return ray_length; }
	_FORCE_INLINE_ bool get_slide_on_slope() const { return slide_on_slope; }

	_FORCE_INLINE_ const Vector2& get_a() const { return seg_a; }
	_FORCE_INLINE_ const Vector2& get_b() const { return seg_b; }
	_FORCE_INLINE_ const Vector2& get_segment_normal() const { return seg_n; }
	_FORCE_INLINE_ Vector2 get_xformed_normal(const Transform2D& p_xform) const
	{
		return (p_xform.xform(seg_b) - p_xform.xform(seg_a)).normalized().orthogonal();
	}

	_FORCE_INLINE_ const real_t& get_radius() const { return radius; }
	_FORCE_INLINE_ const real_t& get_height() const { return height; }

	_FORCE_INLINE_ const Vector2& get_half_extents() const { return half_extents; }

	_FORCE_INLINE_ Vector2 get_circle_axis(
		const Transform2D& p_xform, const Transform2D& p_xform_inv, const Vector2& p_circle) const
	{
		Vector2 local_v = p_xform_inv.xform(p_circle);

		Vector2 he((local_v.x < 0) ? -half_extents.x : half_extents.x,
			(local_v.y < 0) ? -half_extents.y : half_extents.y);

		return (p_xform.xform(he) - p_circle).normalized();
	}

	_FORCE_INLINE_ Vector2 get_box_axis(const Transform2D& p_xform, const Transform2D& p_xform_inv,
		const GodotShape2D* p_B, const Transform2D& p_B_xform,
		const Transform2D& p_B_xform_inv) const
	{
		Vector2 a, b;

		{
			Vector2 local_v = p_xform_inv.xform(p_B_xform.get_origin());

			Vector2 he((local_v.x < 0) ? -half_extents.x : half_extents.x,
				(local_v.y < 0) ? -half_extents.y : half_extents.y);

			a = p_xform.xform(he);
		}
		{
			Vector2 local_v = p_B_xform_inv.xform(p_xform.get_origin());

			Vector2 he((local_v.x < 0) ? -p_B->half_extents.x : p_B->half_extents.x,
				(local_v.y < 0) ? -p_B->half_extents.y : p_B->half_extents.y);

			b = p_B_xform.xform(he);
		}

		return (a - b).normalized();
	}

	_FORCE_INLINE_ int get_point_count() const { return convex_point_count; }
	_FORCE_INLINE_ const Vector2& get_point(int p_idx) const { return convex_points[p_idx].first; }
	_FORCE_INLINE_ const Vector2& get_convex_segment_normal(int p_idx) const
	{
		return convex_points[p_idx].second;
	}
	_FORCE_INLINE_ Vector2 get_xformed_segment_normal(const Transform2D& p_xform, int p_idx) const
	{
		Vector2 a = convex_points[p_idx].first;
		p_idx++;
		Vector2 b = convex_points[p_idx == convex_point_count ? 0 : p_idx].first;
		return (p_xform.xform(b) - p_xform.xform(a)).normalized().orthogonal();
	}

	void cull(const Rect2& p_local_aabb, QueryCallback p_callback, void* p_userdata) const;

	// Non-virtual query methods
	bool contains_point(const Vector2& p_point) const;
	bool intersect_segment(
		const Vector2& p_begin, const Vector2& p_end, Vector2& r_point, Vector2& r_normal) const;
	real_t get_moment_of_inertia(real_t p_mass, const Size2& p_scale) const;

	Vector2 get_support(const Vector2& p_normal) const;
	void get_supports(const Vector2& p_normal, Vector2* r_supports, int& r_amount) const;

	template <PS2DE::ShapeType T>
	_FORCE_INLINE_ void project_range_t(
		const Vector2& p_normal, const Transform2D& p_transform, real_t& r_min, real_t& r_max) const
	{
		if constexpr (T == PS2DE::SHAPE_WORLD_BOUNDARY) {
			r_min = -1e10;
			r_max = 1e10;
		}
		else if constexpr (T == PS2DE::SHAPE_SEPARATION_RAY) {
			r_max = p_normal.dot(p_transform.get_origin());
			r_min = p_normal.dot(p_transform.xform(Vector2(0, ray_length)));
			if (r_max < r_min) {
				SWAP(r_max, r_min);
			}
		}
		else if constexpr (T == PS2DE::SHAPE_SEGMENT) {
			r_max = p_normal.dot(p_transform.xform(seg_a));
			r_min = p_normal.dot(p_transform.xform(seg_b));
			if (r_max < r_min) {
				SWAP(r_max, r_min);
			}
		}
		else if constexpr (T == PS2DE::SHAPE_CIRCLE) {
			real_t d = p_normal.dot(p_transform.get_origin());
			Vector2 local_normal = p_transform.basis_xform_inv(p_normal);
			real_t scale = local_normal.length();
			r_min = d - radius * scale;
			r_max = d + radius * scale;
		}
		else if constexpr (T == PS2DE::SHAPE_RECTANGLE) {
			r_max = -1e20;
			r_min = 1e20;
			for (int i = 0; i < 4; i++) {
				real_t d = p_normal.dot(p_transform.xform(Vector2(
					((i & 1) * 2 - 1) * half_extents.x, ((i >> 1) * 2 - 1) * half_extents.y)));

				if (d > r_max) {
					r_max = d;
				}
				if (d < r_min) {
					r_min = d;
				}
			}
		}
		else if constexpr (T == PS2DE::SHAPE_CAPSULE) {
			Vector2 n = p_transform.basis_xform_inv(p_normal).normalized();
			real_t h = height * 0.5 - radius;

			n *= radius;
			n.y += (n.y > 0) ? h : -h;

			r_max = p_normal.dot(p_transform.xform(n));
			r_min = p_normal.dot(p_transform.xform(-n));

			if (r_max < r_min) {
				SWAP(r_max, r_min);
			}
		}
		else if constexpr (T == PS2DE::SHAPE_CONVEX_POLYGON) {
			if (!convex_points || convex_point_count <= 0) {
				r_min = r_max = 0;
				return;
			}

			r_min = r_max = p_normal.dot(p_transform.xform(convex_points[0].first));
			for (int i = 1; i < convex_point_count; i++) {
				real_t d = p_normal.dot(p_transform.xform(convex_points[i].first));
				if (d > r_max) {
					r_max = d;
				}
				if (d < r_min) {
					r_min = d;
				}
			}
		}
		else {
			r_min = 0;
			r_max = 0;
			ERR_FAIL_MSG("Unsupported call to project_range in GodotShape2D");
		}
	}

	template <PS2DE::ShapeType T>
	_FORCE_INLINE_ void project_range_cast_t(const Vector2& p_cast, const Vector2& p_normal,
		const Transform2D& p_transform, real_t& r_min, real_t& r_max) const
	{
		if constexpr (T == PS2DE::SHAPE_WORLD_BOUNDARY) {
			r_min = -1e10;
			r_max = 1e10;
		}
		else {
			real_t mina, maxa;
			real_t minb, maxb;
			Transform2D ofsb = p_transform;
			ofsb.columns[2] += p_cast;
			project_range_t<T>(p_normal, p_transform, mina, maxa);
			project_range_t<T>(p_normal, ofsb, minb, maxb);
			r_min = MIN(mina, minb);
			r_max = MAX(maxa, maxb);
		}
	}

	void project_range(
		const Vector2& p_normal, const Transform2D& p_transform, real_t& r_min, real_t& r_max) const;
	void project_range_cast(const Vector2& p_cast, const Vector2& p_normal,
		const Transform2D& p_transform, real_t& r_min, real_t& r_max) const;

	_FORCE_INLINE_ void project_rangev(
		const Vector2& p_normal, const Transform2D& p_transform, real_t& r_min, real_t& r_max) const
	{
		project_range(p_normal, p_transform, r_min, r_max);
	}

	_FORCE_INLINE_ void project_range_castv(const Vector2& p_cast, const Vector2& p_normal,
		const Transform2D& p_transform, real_t& r_min, real_t& r_max) const
	{
		project_range_cast(p_cast, p_normal, p_transform, r_min, r_max);
	}

	_FORCE_INLINE_ void get_supports_transformed_cast(const Vector2& p_cast,
		const Vector2& p_normal, const Transform2D& p_xform, Vector2* r_supports,
		int& r_amount) const
	{
		get_supports(p_xform.basis_xform_inv(p_normal).normalized(), r_supports, r_amount);
		for (int i = 0; i < r_amount; i++) {
			r_supports[i] = p_xform.xform(r_supports[i]);
		}

		if (r_amount == 1) {
			if (Math::abs(p_normal.dot(p_cast.normalized())) <
				segment_is_valid_support_threshold_lower) {
				// make line because they are parallel
				r_amount = 2;
				r_supports[1] = r_supports[0] + p_cast;
			}
			else if (p_cast.dot(p_normal) > 0) {
				// normal points towards cast, add cast
				r_supports[0] += p_cast;
			}
		}
		else {
			if (Math::abs(p_normal.dot(p_cast.normalized())) <
				segment_is_valid_support_threshold_lower) {
				// optimize line and make it larger because they are parallel
				if ((r_supports[1] - r_supports[0]).dot(p_cast) > 0) {
					// larger towards 1
					r_supports[1] += p_cast;
				}
				else {
					// larger towards 0
					r_supports[0] += p_cast;
				}
			}
			else if (p_cast.dot(p_normal) > 0) {
				// normal points towards cast, add cast
				r_supports[0] += p_cast;
				r_supports[1] += p_cast;
			}
		}
	}

	explicit GodotShape2D(PS2DE::ShapeType p_type) : type(p_type) {}

	_FORCE_INLINE_ GodotShape2D(const Vector2& p_a, const Vector2& p_b, const Vector2& p_n)
		: type(PS2DE::SHAPE_SEGMENT), seg_a(p_a), seg_b(p_b), seg_n(p_n)
	{
	}

	GodotShape2D(const GodotShape2D&) = delete;
	GodotShape2D& operator=(const GodotShape2D&) = delete;

	~GodotShape2D();
};

namespace GodotCollisionSolver2D
{

	typedef void (*CallbackResult)(const Vector2 &p_point_A, const Vector2 &p_point_B, void *p_userdata);

	bool solve_static_world_boundary(const GodotShape2D *p_shape_A, const Transform2D &p_transform_A, const GodotShape2D *p_shape_B, const Transform2D &p_transform_B, const Vector2 &p_motion_B, CallbackResult p_result_callback, void *p_userdata, bool p_swap_result, real_t p_margin = 0);
	bool concave_callback(void *p_userdata, GodotShape2D *p_convex);
	bool solve_concave(const GodotShape2D *p_shape_A, const Transform2D &p_transform_A, const Vector2 &p_motion_A, const GodotShape2D *p_shape_B, const Transform2D &p_transform_B, const Vector2 &p_motion_B, CallbackResult p_result_callback, void *p_userdata, bool p_swap_result, Vector2 *r_sep_axis = nullptr, real_t p_margin_A = 0, real_t p_margin_B = 0);
	bool solve_separation_ray(const GodotShape2D *p_shape_A, const Vector2 &p_motion_A, const Transform2D &p_transform_A, const GodotShape2D *p_shape_B, const Transform2D &p_transform_B, CallbackResult p_result_callback, void *p_userdata, bool p_swap_result, Vector2 *r_sep_axis = nullptr, real_t p_margin = 0);

	bool solve(const GodotShape2D *p_shape_A, const Transform2D &p_transform_A, const Vector2 &p_motion_A, const GodotShape2D *p_shape_B, const Transform2D &p_transform_B, const Vector2 &p_motion_B, CallbackResult p_result_callback, void *p_userdata, Vector2 *r_sep_axis = nullptr, real_t p_margin_A = 0, real_t p_margin_B = 0);
} // namespace GodotCollisionSolver2D

class GodotSpace2D;
class GodotArea2D;
class GodotBody2D;
class GodotConstraint2D;
class PhysicsDirectBodyState2D;

class GodotCollisionObject2D
{
public:
	enum Type
	{
		TYPE_AREA,
		TYPE_BODY
	};

private:
	Type type;
	RID self;
	bool pickable = true;

	using Shape = std::tuple<Transform2D, Transform2D, uint32_t, Rect2, GodotShape2D*, bool, bool, real_t, Vector2>;

	Vector<Shape> shapes;
	GodotSpace2D* space = nullptr;
	Transform2D transform;
	Transform2D inv_transform;
	uint32_t collision_mask = 1;
	uint32_t collision_layer = 1;
	real_t collision_priority = 1.0;
	bool _static = true;

	SelfList<GodotCollisionObject2D> pending_shape_update_list;

protected:
	void _update_shapes();
	void _update_shapes_with_motion(const Vector2& p_motion);
	void _unregister_shapes();

	_FORCE_INLINE_ void _set_transform(const Transform2D& p_transform, bool p_update_shapes = true)
	{
		transform = p_transform;
		if (p_update_shapes) {
			_update_shapes();
		}
	}

	_FORCE_INLINE_ void _set_inv_transform(const Transform2D& p_transform)
	{
		inv_transform = p_transform;
	}

	void _set_static(bool p_static);

	virtual void _shapes_changed() = 0;
	void _set_space(GodotSpace2D* p_space);

	GodotCollisionObject2D(Type p_type);

public:
	_FORCE_INLINE_ void set_self(const RID& p_self) { self = p_self; }

	_FORCE_INLINE_ RID get_self() const { return self; }

	void _shape_changed();

	_FORCE_INLINE_ Type get_type() const { return type; }

	void add_shape(GodotShape2D* p_shape, const Transform2D& p_transform = Transform2D(),
		bool p_disabled = false);
	void set_shape(int p_index, GodotShape2D* p_shape);
	void set_shape_transform(int p_index, const Transform2D& p_transform);

	_FORCE_INLINE_ int get_shape_count() const { return shapes.size(); }

	_FORCE_INLINE_ GodotShape2D* get_shape(int p_index) const
	{
		CRASH_BAD_INDEX(p_index, shapes.size());
		return std::get<4>(shapes[p_index]);
	}

	_FORCE_INLINE_ const Transform2D& get_shape_transform(int p_index) const
	{
		CRASH_BAD_INDEX(p_index, shapes.size());
		return std::get<0>(shapes[p_index]);
	}

	_FORCE_INLINE_ const Transform2D& get_shape_inv_transform(int p_index) const
	{
		CRASH_BAD_INDEX(p_index, shapes.size());
		return std::get<1>(shapes[p_index]);
	}

	_FORCE_INLINE_ const Rect2& get_shape_aabb(int p_index) const
	{
		CRASH_BAD_INDEX(p_index, shapes.size());
		return std::get<3>(shapes[p_index]);
	}

	_FORCE_INLINE_ const Transform2D& get_transform() const { return transform; }

	_FORCE_INLINE_ const Transform2D& get_inv_transform() const { return inv_transform; }

	_FORCE_INLINE_ GodotSpace2D* get_space() const { return space; }

	void set_shape_disabled(int p_idx, bool p_disabled);

	_FORCE_INLINE_ bool is_shape_disabled(int p_idx) const
	{
		ERR_FAIL_INDEX_V(p_idx, shapes.size(), false);
		return std::get<5>(shapes[p_idx]);
	}

	_FORCE_INLINE_ void set_shape_as_one_way_collision(
		int p_idx, bool p_one_way_collision, real_t p_margin, const Vector2& p_direction)
	{
		CRASH_BAD_INDEX(p_idx, shapes.size());
		std::get<6>(shapes.write[p_idx]) = p_one_way_collision;
		std::get<7>(shapes.write[p_idx]) = p_margin;
		std::get<8>(shapes.write[p_idx]) = p_direction;
	}

	_FORCE_INLINE_ bool is_shape_set_as_one_way_collision(int p_idx) const
	{
		CRASH_BAD_INDEX(p_idx, shapes.size());
		return std::get<6>(shapes[p_idx]);
	}

	_FORCE_INLINE_ real_t get_shape_one_way_collision_margin(int p_idx) const
	{
		CRASH_BAD_INDEX(p_idx, shapes.size());
		return std::get<7>(shapes[p_idx]);
	}

	Vector2 get_shape_one_way_collision_direction(int p_idx) const
	{
		CRASH_BAD_INDEX(p_idx, shapes.size());
		return std::get<8>(shapes[p_idx]);
	}

	void set_collision_mask(uint32_t p_mask)
	{
		collision_mask = p_mask;
		_shape_changed();
	}

	_FORCE_INLINE_ uint32_t get_collision_mask() const { return collision_mask; }

	void set_collision_layer(uint32_t p_layer)
	{
		collision_layer = p_layer;
		_shape_changed();
	}

	_FORCE_INLINE_ uint32_t get_collision_layer() const { return collision_layer; }

	_FORCE_INLINE_ void set_collision_priority(real_t p_priority)
	{
		ERR_FAIL_COND_MSG(p_priority <= 0, "Priority must be greater than 0.");
		collision_priority = p_priority;
		_shape_changed();
	}

	_FORCE_INLINE_ real_t get_collision_priority() const { return collision_priority; }

	void remove_shape(GodotShape2D* p_shape);
	void remove_shape(int p_index);

	virtual void set_space(GodotSpace2D* p_space) = 0;

	_FORCE_INLINE_ bool is_static() const { return _static; }

	void set_pickable(bool p_pickable) { pickable = p_pickable; }

	_FORCE_INLINE_ bool is_pickable() const { return pickable; }

	_FORCE_INLINE_ bool collides_with(GodotCollisionObject2D* p_other) const
	{
		return p_other->collision_layer & collision_mask;
	}

	_FORCE_INLINE_ bool interacts_with(const GodotCollisionObject2D* p_other) const
	{
		return collision_layer & p_other->collision_mask ||
			   p_other->collision_layer & collision_mask;
	}

	virtual ~GodotCollisionObject2D() {}
};

class GodotArea2D final : public GodotCollisionObject2D
{
	PS2DE::AreaSpaceOverrideMode gravity_override_mode = PS2DE::AREA_SPACE_OVERRIDE_DISABLED;
	PS2DE::AreaSpaceOverrideMode linear_damping_override_mode = PS2DE::AREA_SPACE_OVERRIDE_DISABLED;
	PS2DE::AreaSpaceOverrideMode angular_damping_override_mode =
		PS2DE::AREA_SPACE_OVERRIDE_DISABLED;

	real_t gravity = 9.80665;
	Vector2 gravity_vector = Vector2(0, -1);
	bool gravity_is_point = false;
	real_t gravity_point_unit_distance = 0.0;
	real_t linear_damp = 0.1;
	real_t angular_damp = 1.0;
	int priority = 0;
	bool monitorable = false;

	SelfList<GodotArea2D> monitor_query_list;
	SelfList<GodotArea2D> moved_list;

	using BodyKey = Pair<uint64_t, Pair<uint32_t, uint32_t>>;
	static BodyKey _make_body_key(GodotBody2D* p_body, uint32_t p_body_shape, uint32_t p_area_shape);
	static BodyKey _make_body_key(GodotArea2D* p_body, uint32_t p_body_shape, uint32_t p_area_shape);

	HashMap<BodyKey, int> monitored_bodies;
	HashMap<BodyKey, int> monitored_areas;

	HashSet<GodotConstraint2D*> constraints;

	virtual void _shapes_changed() override;
	void _queue_monitor_update();

	void _set_space_override_mode(
		PS2DE::AreaSpaceOverrideMode& r_mode, PS2DE::AreaSpaceOverrideMode p_new_mode);

public:
	_FORCE_INLINE_ void add_body_to_query(
		GodotBody2D* p_body, uint32_t p_body_shape, uint32_t p_area_shape);
	_FORCE_INLINE_ void remove_body_from_query(
		GodotBody2D* p_body, uint32_t p_body_shape, uint32_t p_area_shape);

	_FORCE_INLINE_ void add_area_to_query(
		GodotArea2D* p_area, uint32_t p_area_shape, uint32_t p_self_shape);
	_FORCE_INLINE_ void remove_area_from_query(
		GodotArea2D* p_area, uint32_t p_area_shape, uint32_t p_self_shape);

	_FORCE_INLINE_ void set_gravity(real_t p_gravity) { gravity = p_gravity; }

	_FORCE_INLINE_ real_t get_gravity() const { return gravity; }

	_FORCE_INLINE_ void set_gravity_vector(const Vector2& p_gravity) { gravity_vector = p_gravity; }

	_FORCE_INLINE_ Vector2 get_gravity_vector() const { return gravity_vector; }

	_FORCE_INLINE_ void set_gravity_as_point(bool p_enable) { gravity_is_point = p_enable; }

	_FORCE_INLINE_ bool is_gravity_point() const { return gravity_is_point; }

	_FORCE_INLINE_ void set_gravity_point_unit_distance(real_t scale)
	{
		gravity_point_unit_distance = scale;
	}

	_FORCE_INLINE_ real_t get_gravity_point_unit_distance() const
	{
		return gravity_point_unit_distance;
	}

	_FORCE_INLINE_ void set_linear_damp(real_t p_linear_damp) { linear_damp = p_linear_damp; }

	_FORCE_INLINE_ real_t get_linear_damp() const { return linear_damp; }

	_FORCE_INLINE_ void set_angular_damp(real_t p_angular_damp) { angular_damp = p_angular_damp; }

	_FORCE_INLINE_ real_t get_angular_damp() const { return angular_damp; }

	_FORCE_INLINE_ void set_priority(int p_priority) { priority = p_priority; }

	_FORCE_INLINE_ int get_priority() const { return priority; }

	_FORCE_INLINE_ void add_constraint(GodotConstraint2D* p_constraint)
	{
		constraints.insert(p_constraint);
	}

	_FORCE_INLINE_ void remove_constraint(GodotConstraint2D* p_constraint)
	{
		constraints.erase(p_constraint);
	}

	_FORCE_INLINE_ const HashSet<GodotConstraint2D*>& get_constraints() const
	{
		return constraints;
	}

	_FORCE_INLINE_ void clear_constraints() { constraints.clear(); }

	void set_monitorable(bool p_monitorable);

	_FORCE_INLINE_ bool is_monitorable() const { return monitorable; }

	void set_transform(const Transform2D& p_transform);

	void set_space(GodotSpace2D* p_space) override;

	void call_queries();

	void compute_gravity(const Vector2& p_position, Vector2& r_gravity) const;

	GodotArea2D();
	~GodotArea2D();
};

void GodotArea2D::add_body_to_query(
	GodotBody2D* p_body, uint32_t p_body_shape, uint32_t p_area_shape)
{
	BodyKey bk = _make_body_key(p_body, p_body_shape, p_area_shape);
	monitored_bodies[bk]++;
	if (!monitor_query_list.in_list()) {
		_queue_monitor_update();
	}
}

void GodotArea2D::remove_body_from_query(
	GodotBody2D* p_body, uint32_t p_body_shape, uint32_t p_area_shape)
{
	BodyKey bk = _make_body_key(p_body, p_body_shape, p_area_shape);
	monitored_bodies[bk]--;
	if (get_space() && !monitor_query_list.in_list()) {
		_queue_monitor_update();
	}
}

void GodotArea2D::add_area_to_query(
	GodotArea2D* p_area, uint32_t p_area_shape, uint32_t p_self_shape)
{
	BodyKey bk = _make_body_key(p_area, p_area_shape, p_self_shape);
	monitored_areas[bk]++;
	if (!monitor_query_list.in_list()) {
		_queue_monitor_update();
	}
}

void GodotArea2D::remove_area_from_query(
	GodotArea2D* p_area, uint32_t p_area_shape, uint32_t p_self_shape)
{
	BodyKey bk = _make_body_key(p_area, p_area_shape, p_self_shape);
	monitored_areas[bk]--;
	if (get_space() && !monitor_query_list.in_list()) {
		_queue_monitor_update();
	}
}

class GodotBody2D final : public GodotCollisionObject2D
{
	PS2DE::BodyMode mode = PS2DE::BODY_MODE_RIGID;

	Vector2 biased_linear_velocity;
	real_t biased_angular_velocity = 0.0;

	Vector2 linear_velocity;
	real_t angular_velocity = 0.0;

	Vector2 prev_linear_velocity;
	real_t prev_angular_velocity = 0.0;

	Vector2 constant_linear_velocity;
	real_t constant_angular_velocity = 0.0;

	PS2DE::BodyDampMode linear_damp_mode = PS2DE::BODY_DAMP_MODE_COMBINE;
	PS2DE::BodyDampMode angular_damp_mode = PS2DE::BODY_DAMP_MODE_COMBINE;

	real_t linear_damp = 0.0;
	real_t angular_damp = 0.0;

	real_t total_linear_damp = 0.0;
	real_t total_angular_damp = 0.0;

	real_t gravity_scale = 1.0;

	real_t bounce = 0.0;
	real_t friction = 1.0;

	real_t mass = 1.0;
	real_t _inv_mass = 1.0;

	real_t inertia = 0.0;
	real_t _inv_inertia = 0.0;

	Vector2 center_of_mass_local;
	Vector2 center_of_mass;

	bool calculate_inertia = true;
	bool calculate_center_of_mass = true;

	Vector2 gravity;

	real_t still_time = 0.0;

	Vector2 applied_force;
	real_t applied_torque = 0.0;

	Vector2 constant_force;
	real_t constant_torque = 0.0;

	SelfList<GodotBody2D> active_list;
	SelfList<GodotBody2D> mass_properties_update_list;
	SelfList<GodotBody2D> direct_state_query_list;

	VSet<RID> exceptions;
	PS2DE::CCDMode continuous_cd_mode = PS2DE::CCD_MODE_DISABLED;
	bool omit_force_integration = false;
	bool active = true;
	bool can_sleep = true;
	bool first_time_kinematic = false;
	void _mass_properties_changed();
	virtual void _shapes_changed() override;
	Transform2D new_transform;

	List<Pair<GodotConstraint2D*, int>> constraint_list;

	using Contact = std::tuple<Vector2, Vector2, Vector2, real_t, int, Vector2, int, RID, Vector2, Vector2>;

	Vector<Contact> contacts; // no contacts by default
	int contact_count = 0;

	PhysicsDirectBodyState2D* direct_state = nullptr;

	uint64_t island_step = 0;

	void _update_transform_dependent();

	friend class PhysicsDirectBodyState2D;

public:
	void add_contact(const Vector2& p_local_pos, const Vector2& p_local_normal, real_t p_depth,
		int p_local_shape, const Vector2& p_local_velocity_at_pos, const Vector2& p_collider_pos,
		int p_collider_shape, const RID& p_collider, const Vector2& p_collider_velocity_at_pos,
		const Vector2& p_impulse);

	PhysicsDirectBodyState2D* get_direct_state();

	_FORCE_INLINE_ void set_max_contacts_reported(int p_size)
	{
		ERR_FAIL_INDEX(p_size, PS2DC::MAX_CONTACTS_REPORTED_2D_MAX);
		contacts.resize(p_size);
		contact_count = 0;
		if (mode == PS2DE::BODY_MODE_KINEMATIC && p_size) {
			set_active(true);
		}
	}

	_FORCE_INLINE_ int get_max_contacts_reported() const { return contacts.size(); }

	_FORCE_INLINE_ bool can_report_contacts() const { return !contacts.is_empty(); }

	_FORCE_INLINE_ void add_exception(const RID& p_exception) { exceptions.insert(p_exception); }

	_FORCE_INLINE_ void remove_exception(const RID& p_exception) { exceptions.erase(p_exception); }

	_FORCE_INLINE_ bool has_exception(const RID& p_exception) const
	{
		return exceptions.has(p_exception);
	}

	_FORCE_INLINE_ const VSet<RID>& get_exceptions() const { return exceptions; }

	_FORCE_INLINE_ uint64_t get_island_step() const { return island_step; }

	_FORCE_INLINE_ void set_island_step(uint64_t p_step) { island_step = p_step; }

	_FORCE_INLINE_ void add_constraint(GodotConstraint2D* p_constraint, int p_pos)
	{
		constraint_list.push_back({p_constraint, p_pos});
	}

	_FORCE_INLINE_ void remove_constraint(GodotConstraint2D* p_constraint, int p_pos)
	{
		constraint_list.erase({p_constraint, p_pos});
	}

	const List<Pair<GodotConstraint2D*, int>>& get_constraint_list() const
	{
		return constraint_list;
	}

	_FORCE_INLINE_ void clear_constraint_list() { constraint_list.clear(); }

	_FORCE_INLINE_ void set_omit_force_integration(bool p_omit_force_integration)
	{
		omit_force_integration = p_omit_force_integration;
	}

	_FORCE_INLINE_ bool get_omit_force_integration() const { return omit_force_integration; }

	_FORCE_INLINE_ void set_linear_velocity(const Vector2& p_velocity)
	{
		linear_velocity = p_velocity;
	}

	_FORCE_INLINE_ Vector2 get_linear_velocity() const { return linear_velocity; }

	_FORCE_INLINE_ void set_angular_velocity(real_t p_velocity) { angular_velocity = p_velocity; }

	_FORCE_INLINE_ real_t get_angular_velocity() const { return angular_velocity; }

	_FORCE_INLINE_ Vector2 get_prev_linear_velocity() const { return prev_linear_velocity; }

	_FORCE_INLINE_ real_t get_prev_angular_velocity() const { return prev_angular_velocity; }

	_FORCE_INLINE_ void set_biased_linear_velocity(const Vector2& p_velocity)
	{
		biased_linear_velocity = p_velocity;
	}

	_FORCE_INLINE_ Vector2 get_biased_linear_velocity() const { return biased_linear_velocity; }

	_FORCE_INLINE_ void set_biased_angular_velocity(real_t p_velocity)
	{
		biased_angular_velocity = p_velocity;
	}

	_FORCE_INLINE_ real_t get_biased_angular_velocity() const { return biased_angular_velocity; }

	_FORCE_INLINE_ void apply_central_impulse(const Vector2& p_impulse)
	{
		linear_velocity += p_impulse * _inv_mass;
	}

	_FORCE_INLINE_ void apply_impulse(
		const Vector2& p_impulse, const Vector2& p_position = Vector2())
	{
		linear_velocity += p_impulse * _inv_mass;
		angular_velocity += _inv_inertia * (p_position - center_of_mass).cross(p_impulse);
	}

	_FORCE_INLINE_ void apply_torque_impulse(real_t p_torque)
	{
		angular_velocity += _inv_inertia * p_torque;
	}

	_FORCE_INLINE_ void apply_bias_impulse(const Vector2& p_impulse,
		const Vector2& p_position = Vector2(), real_t p_max_delta_av = -1.0)
	{
		biased_linear_velocity += p_impulse * _inv_mass;
		if (p_max_delta_av != 0.0) {
			real_t delta_av = _inv_inertia * (p_position - center_of_mass).cross(p_impulse);
			if (p_max_delta_av > 0 && delta_av > p_max_delta_av) {
				delta_av = p_max_delta_av;
			}
			biased_angular_velocity += delta_av;
		}
	}

	_FORCE_INLINE_ void apply_central_force(const Vector2& p_force) { applied_force += p_force; }

	_FORCE_INLINE_ void apply_force(const Vector2& p_force, const Vector2& p_position = Vector2())
	{
		applied_force += p_force;
		applied_torque += (p_position - center_of_mass).cross(p_force);
	}

	_FORCE_INLINE_ void apply_torque(real_t p_torque) { applied_torque += p_torque; }

	_FORCE_INLINE_ void add_constant_central_force(const Vector2& p_force)
	{
		constant_force += p_force;
	}

	_FORCE_INLINE_ void add_constant_force(
		const Vector2& p_force, const Vector2& p_position = Vector2())
	{
		constant_force += p_force;
		constant_torque += (p_position - center_of_mass).cross(p_force);
	}

	_FORCE_INLINE_ void add_constant_torque(real_t p_torque) { constant_torque += p_torque; }

	void set_constant_force(const Vector2& p_force) { constant_force = p_force; }

	Vector2 get_constant_force() const { return constant_force; }

	void set_constant_torque(real_t p_torque) { constant_torque = p_torque; }

	real_t get_constant_torque() const { return constant_torque; }

	void set_active(bool p_active);

	_FORCE_INLINE_ bool is_active() const { return active; }

	_FORCE_INLINE_ void wakeup()
	{
		if ((!get_space()) || mode == PS2DE::BODY_MODE_STATIC ||
			mode == PS2DE::BODY_MODE_KINEMATIC) {
			return;
		}
		set_active(true);
	}

	void set_mode(PS2DE::BodyMode p_mode);
	PS2DE::BodyMode get_mode() const;

	_FORCE_INLINE_ void set_continuous_collision_detection_mode(PS2DE::CCDMode p_mode)
	{
		continuous_cd_mode = p_mode;
	}

	_FORCE_INLINE_ PS2DE::CCDMode get_continuous_collision_detection_mode() const
	{
		return continuous_cd_mode;
	}

	void set_space(GodotSpace2D* p_space) override;

	void update_mass_properties();
	void reset_mass_properties();

	_FORCE_INLINE_ const Vector2& get_center_of_mass() const { return center_of_mass; }

	_FORCE_INLINE_ const Vector2& get_center_of_mass_local() const { return center_of_mass_local; }

	_FORCE_INLINE_ real_t get_inv_mass() const { return _inv_mass; }

	_FORCE_INLINE_ real_t get_inv_inertia() const { return _inv_inertia; }

	_FORCE_INLINE_ real_t get_friction() const { return friction; }

	_FORCE_INLINE_ real_t get_bounce() const { return bounce; }

	void integrate_forces(real_t p_step);
	void integrate_velocities(real_t p_step);

	_FORCE_INLINE_ Vector2 get_velocity_in_local_point(const Vector2& rel_pos) const
	{
		return linear_velocity + Vector2(-angular_velocity * (rel_pos.y - center_of_mass.y),
									 angular_velocity * (rel_pos.x - center_of_mass.x));
	}

	_FORCE_INLINE_ Vector2 get_motion() const
	{
		if (mode > PS2DE::BODY_MODE_KINEMATIC) {
			return new_transform.get_origin() - get_transform().get_origin();
		}
		else if (mode == PS2DE::BODY_MODE_KINEMATIC) {
			return get_transform().get_origin() -
				   new_transform.get_origin(); // kinematic simulates forward
		}
		return Vector2();
	}

	void call_queries();
	void wakeup_neighbours();

	bool sleep_test(real_t p_step);

	GodotBody2D();
	~GodotBody2D();
};

_FORCE_INLINE_ void GodotBody2D::add_contact(const Vector2& p_local_pos, const Vector2& p_local_normal,
	real_t p_depth, int p_local_shape, const Vector2& p_local_velocity_at_pos,
	const Vector2& p_collider_pos, int p_collider_shape, const RID& p_collider,
	const Vector2& p_collider_velocity_at_pos, const Vector2& p_impulse)
{
	int c_max = contacts.size();

	if (c_max == 0) {
		return;
	}

	Contact* c = contacts.ptrw();

	int idx = -1;

	if (contact_count < c_max) {
		idx = contact_count++;
	}
	else {
		real_t least_depth = 1e20;
		int least_deep = -1;
		for (int i = 0; i < c_max; i++) {
			if (i == 0 || std::get<3>(c[i]) < least_depth) {
				least_deep = i;
				least_depth = std::get<3>(c[i]);
			}
		}

		if (least_deep >= 0 && least_depth < p_depth) {
			idx = least_deep;
		}
		if (idx == -1) {
			return; // none least deepe than this
		}
	}

	std::get<0>(c[idx]) = p_local_pos;
	std::get<1>(c[idx]) = p_local_normal;
	std::get<2>(c[idx]) = p_local_velocity_at_pos;
	std::get<3>(c[idx]) = p_depth;
	std::get<4>(c[idx]) = p_local_shape;
	std::get<5>(c[idx]) = p_collider_pos;
	std::get<6>(c[idx]) = p_collider_shape;
	std::get<7>(c[idx]) = p_collider;
	std::get<8>(c[idx]) = p_collider_velocity_at_pos;
	std::get<9>(c[idx]) = p_impulse;
}

class GodotConstraint2D final {
	GodotBody2D **_body_ptr = nullptr;
	int _body_count = 0;
	uint64_t island_step = 0;
	bool disabled_collisions_between_bodies = true;
	bool is_joint = false;

	RID self;

	enum {
		MAX_CONTACTS = 2
	};
	GodotBody2D *_arr[2] = { nullptr, nullptr };

	// Body / Area pair fields
	int shape_A = 0;
	int shape_B = 0;
	bool collide_A = false;
	bool collide_B = false;
	GodotSpace2D *space = nullptr;

	using Contact = std::tuple<Vector2, Vector2, Vector2, Vector2, Vector2, real_t, real_t, real_t, real_t, real_t, real_t, real_t, real_t, bool, bool, Vector2, Vector2, real_t>;

	Vector2 offset_B;
	Vector2 sep_axis;
	Contact contacts[MAX_CONTACTS];
	int contact_count = 0;
	bool collided = false;
	bool check_ccd = false;
	bool oneway_disabled = false;
	bool report_contacts_only = false;

	// Joint fields
	PS2DE::JointType type = PS2DE::JOINT_TYPE_MAX;
	real_t bias = 0.0;
	real_t max_bias = 3.40282e+38;
	real_t max_force = 3.40282e+38;
	bool dynamic_A = false;
	bool dynamic_B = false;

	Vector2 rA, rB;
	Vector2 anchor_A;
	Vector2 anchor_B;
	real_t jn_max = 0.0;

	// Pin joint fields
	Transform2D M;
	Vector2 pin_bias;
	real_t initial_angle = 0.0;
	real_t bias_velocity = 0.0;
	real_t j_acc = 0.0;
	real_t i_sum = 0.0;
	Vector2 P;
	real_t softness = 0.0;
	real_t angular_limit_lower = 0.0;
	real_t angular_limit_upper = 0.0;
	real_t motor_target_velocity = 0.0;
	bool is_joint_at_limit = false;
	bool motor_enabled = false;
	bool angular_limit_enabled = false;

	// Groove joint fields
	Vector2 A_groove_1;
	Vector2 A_groove_2;
	Vector2 A_groove_normal;
	Vector2 B_anchor;
	Vector2 jn_acc;
	Vector2 gbias;
	real_t clamp = 0.0;
	Vector2 xf_normal;
	Vector2 k1, k2;
	bool correct = false;

	// Damped spring joint fields
	real_t rest_length = 0.0;
	real_t damping = 1.5;
	real_t stiffness = 20.0;
	Vector2 n;
	Vector2 j;
	real_t n_mass = 0.0;
	real_t target_vrn = 0.0;
	real_t v_coef = 0.0;

	bool _test_ccd(real_t p_step, GodotBody2D *p_A, int p_shape_A, const Transform2D &p_xform_A, GodotBody2D *p_B, int p_shape_B, const Transform2D &p_xform_B);
	void _validate_contacts();
	static void _add_contact(const Vector2 &p_point_A, const Vector2 &p_point_B, void *p_self);
	_FORCE_INLINE_ void _contact_added_callback(const Vector2 &p_point_A, const Vector2 &p_point_B);
	bool _setup_pair(real_t p_step);
	bool _pre_solve_pair(real_t p_step);
	void _solve_pair(real_t p_step);

	bool _setup_pin(real_t p_step);
	bool _pre_solve_pin(real_t p_step);
	void _solve_pin(real_t p_step);

	bool _setup_groove(real_t p_step);
	bool _pre_solve_groove(real_t p_step);
	void _solve_groove(real_t p_step);

	bool _setup_damped_spring(real_t p_step);
	bool _pre_solve_damped_spring(real_t p_step);
	void _solve_damped_spring(real_t p_step);

	bool _setup_joint(real_t p_step);
	bool _pre_solve_joint(real_t p_step);
	void _solve_joint(real_t p_step);

public:
	enum PairMode {
		PAIR_BODY_BODY,
		PAIR_BODY_AREA,
		PAIR_AREA_AREA,
	};
	PairMode pair_mode = PAIR_BODY_BODY;
	GodotArea2D *area_a = nullptr;
	GodotArea2D *area_b = nullptr;

	_FORCE_INLINE_ void set_self(const RID &p_self) { self = p_self; }
	_FORCE_INLINE_ RID get_self() const { return self; }

	_FORCE_INLINE_ uint64_t get_island_step() const { return island_step; }
	_FORCE_INLINE_ void set_island_step(uint64_t p_step) { island_step = p_step; }

	_FORCE_INLINE_ GodotBody2D **get_body_ptr() const { return _body_ptr; }
	_FORCE_INLINE_ int get_body_count() const { return _body_count; }

	_FORCE_INLINE_ void disable_collisions_between_bodies(const bool p_disabled) { disabled_collisions_between_bodies = p_disabled; }
	_FORCE_INLINE_ bool is_disabled_collisions_between_bodies() const { return disabled_collisions_between_bodies; }

	_FORCE_INLINE_ PS2DE::JointType get_type() const { return type; }
	_FORCE_INLINE_ void set_max_force(real_t p_force) { max_force = p_force; }
	_FORCE_INLINE_ real_t get_max_force() const { return max_force; }
	_FORCE_INLINE_ void set_bias(real_t p_bias) { bias = p_bias; }
	_FORCE_INLINE_ real_t get_bias() const { return bias; }
	_FORCE_INLINE_ void set_max_bias(real_t p_bias) { max_bias = p_bias; }
	_FORCE_INLINE_ real_t get_max_bias() const { return max_bias; }

	void copy_settings_from(GodotConstraint2D *p_joint);

	bool setup(real_t p_step) { return is_joint ? _setup_joint(p_step) : _setup_pair(p_step); }
	bool pre_solve(real_t p_step) { return is_joint ? _pre_solve_joint(p_step) : _pre_solve_pair(p_step); }
	void solve(real_t p_step) { if (is_joint) { _solve_joint(p_step); } else { _solve_pair(p_step); } }

	void set_param(PS2DE::PinJointParam p_param, real_t p_value);
	real_t get_param(PS2DE::PinJointParam p_param) const;
	void set_flag(PS2DE::PinJointFlag p_flag, bool p_enabled);
	bool get_flag(PS2DE::PinJointFlag p_flag) const;

	void set_param(PS2DE::DampedSpringParam p_param, real_t p_value);
	real_t get_param(PS2DE::DampedSpringParam p_param) const;

	// Body / Area pair constructors
	GodotConstraint2D(GodotBody2D *p_A, int p_shape_A, GodotBody2D *p_B, int p_shape_B);
	GodotConstraint2D(GodotBody2D *p_body, int p_body_shape, GodotArea2D *p_area, int p_area_shape);
	GodotConstraint2D(GodotArea2D *p_area_a, int p_shape_a, GodotArea2D *p_area_b, int p_shape_b);

	// Joint constructors
	GodotConstraint2D() : _body_ptr(_arr), _body_count(0), is_joint(true) {}
	GodotConstraint2D(const Vector2 &p_pos, GodotBody2D *p_body_a, GodotBody2D *p_body_b = nullptr);
	GodotConstraint2D(const Vector2 &p_a_groove1, const Vector2 &p_a_groove2, const Vector2 &p_b_anchor, GodotBody2D *p_body_a, GodotBody2D *p_body_b);
	GodotConstraint2D(const Vector2 &p_anchor_a, const Vector2 &p_anchor_b, GodotBody2D *p_body_a, GodotBody2D *p_body_b);

	GodotConstraint2D(const GodotConstraint2D &) = delete;
	GodotConstraint2D &operator=(const GodotConstraint2D &) = delete;

	~GodotConstraint2D();
};

using GodotBodyPair2D = GodotConstraint2D;
using GodotJoint2D = GodotConstraint2D;

// BVH
// This class provides a wrapper around BVH tree, which contains most of the functionality
// for a dynamic BVH with templated leaf size.
// However BVH also adds facilities for pairing, to maintain compatibility with Godot 3.2.
// Pairing is a collision pairing system, on top of the basic BVH.

// Some notes on the use of BVH / Octree from Godot 3.2.
// This is not well explained elsewhere.
// The rendering tree mask and types that are sent to the BVH are NOT layer masks.
// They are INSTANCE_TYPES (defined in visual_server.h), e.g. MESH, MULTIMESH, PARTICLES etc.
// Thus the lights do no cull by layer mask in the BVH.

// Layer masks are implemented in the renderers as a later step, and light_cull_mask appears to be
// implemented in GLES3 but not GLES2. Layer masks are not yet implemented for directional lights.

// In the physics, the pairable_type is based on 1 << p_object->get_type() where:
// TYPE_AREA,
// TYPE_BODY
// and pairable_mask is either 0 if static, or set to all if non static
// BVH Tree
// This is an implementation of a dynamic BVH with templated leaf size.
// This differs from most dynamic BVH in that it can handle more than 1 object
// in leaf nodes. This can make it far more efficient in certain circumstances.
// It also means that the splitting logic etc have to be completely different
// to a simpler tree.
// Note that MAX_CHILDREN should be fixed at 2 for now.

#include "core/io/ip.h"
#include "core/io/ip.h"

#include <cfloat> // FLT_MAX

// special optimized version of axis aligned bounding box
template <typename BOUNDS = AABB, typename POINT = Vector3>
struct BVH_ABB {
	using ConvexHull = Pair<Pair<const Plane *, int>, Pair<const Vector3 *, int>>;

	using Segment = Pair<POINT, POINT>;

	enum IntersectResult {
		IR_MISS = 0,
		IR_PARTIAL,
		IR_FULL,
	};

	// we store mins with a negative value in order to test them with SIMD
	POINT min;
	POINT neg_max;

	bool operator==(const BVH_ABB &p_other) const { return (min == p_other.min) && (neg_max == p_other.neg_max); }
	bool operator!=(const BVH_ABB &p_other) const { return (*this == p_other) == false; }

	void set(const POINT &p_min, const POINT &p_max) {
		min = p_min;
		neg_max = -p_max;
	}

	// to and from standard AABB
	void from(const BOUNDS &p_aabb) {
		min = p_aabb.position;
		neg_max = -(p_aabb.position + p_aabb.size);
	}

	void to(BOUNDS &r_aabb) const {
		r_aabb.position = min;
		r_aabb.size = calculate_size();
	}

	void merge(const BVH_ABB &p_o) {
		for (int axis = 0; axis < POINT::AXIS_COUNT; ++axis) {
			neg_max[axis] = MIN(neg_max[axis], p_o.neg_max[axis]);
			min[axis] = MIN(min[axis], p_o.min[axis]);
		}
	}

	POINT calculate_size() const {
		return -neg_max - min;
	}

	POINT calculate_center() const {
		return POINT((calculate_size() * 0.5) + min);
	}

	real_t get_proximity_to(const BVH_ABB &p_b) const {
		const POINT d = (min - neg_max) - (p_b.min - p_b.neg_max);
		real_t proximity = 0.0;
		for (int axis = 0; axis < POINT::AXIS_COUNT; ++axis) {
			proximity += Math::abs(d[axis]);
		}
		return proximity;
	}

	int select_by_proximity(const BVH_ABB &p_a, const BVH_ABB &p_b) const {
		return (get_proximity_to(p_a) < get_proximity_to(p_b) ? 0 : 1);
	}

	uint32_t find_cutting_planes(const typename BVH_ABB::ConvexHull &p_hull, uint32_t *p_plane_ids) const {
		uint32_t count = 0;

		for (int n = 0; n < p_hull.first.second; n++) {
			const Plane &p = p_hull.first.first[n];
			if (intersects_plane(p)) {
				p_plane_ids[count++] = n;
			}
		}

		return count;
	}

	bool intersects_plane(const Plane &p_p) const {
		Vector3 size = calculate_size();
		Vector3 half_extents = size * 0.5;
		Vector3 ofs = min + half_extents;

		// forward side of plane?
		Vector3 point_offset(
				(p_p.normal.x < 0) ? -half_extents.x : half_extents.x,
				(p_p.normal.y < 0) ? -half_extents.y : half_extents.y,
				(p_p.normal.z < 0) ? -half_extents.z : half_extents.z);
		Vector3 point = point_offset + ofs;

		if (!p_p.is_point_over(point)) {
			return false;
		}

		point = -point_offset + ofs;
		if (p_p.is_point_over(point)) {
			return false;
		}

		return true;
	}

	bool intersects_convex_optimized(const ConvexHull &p_hull, const uint32_t *p_plane_ids, uint32_t p_num_planes) const {
		Vector3 size = calculate_size();
		Vector3 half_extents = size * 0.5;
		Vector3 ofs = min + half_extents;

		for (unsigned int i = 0; i < p_num_planes; i++) {
			const Plane &p = p_hull.first.first[p_plane_ids[i]];
			Vector3 point(
					(p.normal.x > 0) ? -half_extents.x : half_extents.x,
					(p.normal.y > 0) ? -half_extents.y : half_extents.y,
					(p.normal.z > 0) ? -half_extents.z : half_extents.z);
			point += ofs;
			if (p.is_point_over(point)) {
				return false;
			}
		}

		return true;
	}

	bool intersects_convex_partial(const ConvexHull &p_hull) const {
		BOUNDS bb;
		to(bb);
		return bb.intersects_convex_shape(p_hull.first.first, p_hull.first.second, p_hull.second.first, p_hull.second.second);
	}

	IntersectResult intersects_convex(const ConvexHull &p_hull) const {
		if (intersects_convex_partial(p_hull)) {
			// fully within? very important for tree checks
			if (is_within_convex(p_hull)) {
				return IR_FULL;
			}

			return IR_PARTIAL;
		}

		return IR_MISS;
	}

	bool is_within_convex(const ConvexHull &p_hull) const {
		// use half extents routine
		BOUNDS bb;
		to(bb);
		return bb.inside_convex_shape(p_hull.first.first, p_hull.first.second);
	}

	bool is_point_within_hull(const ConvexHull &p_hull, const Vector3 &p_pt) const {
		for (int n = 0; n < p_hull.first.second; n++) {
			if (p_hull.first.first[n].distance_to(p_pt) > 0.0f) {
				return false;
			}
		}
		return true;
	}

	bool intersects_segment(const Segment &p_s) const {
		BOUNDS bb;
		to(bb);
		return bb.intersects_segment(p_s.first, p_s.second);
	}

	bool intersects_point(const POINT &p_pt) const {
		if (_any_lessthan(-p_pt, neg_max)) {
			return false;
		}
		if (_any_lessthan(p_pt, min)) {
			return false;
		}
		return true;
	}

	// Very hot in profiling, make sure optimized
	bool intersects(const BVH_ABB &p_o) const {
		if (_any_morethan(p_o.min, -neg_max)) {
			return false;
		}
		if (_any_morethan(min, -p_o.neg_max)) {
			return false;
		}
		return true;
	}

	// for pre-swizzled tester (this object)
	bool intersects_swizzled(const BVH_ABB &p_o) const {
		if (_any_lessthan(min, p_o.min)) {
			return false;
		}
		if (_any_lessthan(neg_max, p_o.neg_max)) {
			return false;
		}
		return true;
	}

	bool is_other_within(const BVH_ABB &p_o) const {
		if (_any_lessthan(p_o.neg_max, neg_max)) {
			return false;
		}
		if (_any_lessthan(p_o.min, min)) {
			return false;
		}
		return true;
	}

	void grow(const POINT &p_change) {
		neg_max -= p_change;
		min -= p_change;
	}

	void expand(real_t p_change) {
		POINT change;
		for (int axis = 0; axis < POINT::AXIS_COUNT; ++axis) {
			change[axis] = p_change;
		}
		grow(change);
	}

	// Actually surface area metric.
	real_t get_area() const {
		POINT d = calculate_size();
		return 2.0f * (d.x * d.y + d.y * d.z + d.z * d.x);
	}

	void set_to_max_opposite_extents() {
		for (int axis = 0; axis < POINT::AXIS_COUNT; ++axis) {
			neg_max[axis] = FLT_MAX;
		}
		min = neg_max;
	}

	bool _any_morethan(const POINT &p_a, const POINT &p_b) const {
		for (int axis = 0; axis < POINT::AXIS_COUNT; ++axis) {
			if (p_a[axis] > p_b[axis]) {
				return true;
			}
		}
		return false;
	}

	bool _any_lessthan(const POINT &p_a, const POINT &p_b) const {
		for (int axis = 0; axis < POINT::AXIS_COUNT; ++axis) {
			if (p_a[axis] < p_b[axis]) {
				return true;
			}
		}
		return false;
	}
};

#include "core/io/ip.h"
#include "core/string/ustring.h"

#define BVHABB_CLASS BVH_ABB<BOUNDS, POINT>

// not sure if this is better yet so making optional
#define BVH_EXPAND_LEAF_AABBS

// never do these checks in release
#ifdef DEV_ENABLED
//#define BVH_VERBOSE
//#define BVH_VERBOSE_TREE
//#define BVH_VERBOSE_PAIRING
//#define BVH_VERBOSE_MOVES

//#define BVH_VERBOSE_FRAME
//#define BVH_CHECKS
//#define BVH_INTEGRITY_CHECKS
#endif

// debug only assert
#ifdef BVH_CHECKS
#define BVH_ASSERT(a) CRASH_COND((a) == false)
#else
#define BVH_ASSERT(a)
#endif

#ifdef BVH_VERBOSE
#define VERBOSE_PRINT print_line
#else
#define VERBOSE_PRINT(a)
#endif


template <typename T>
class BVH_IterativeInfo {
public:
	constexpr static const size_t ALLOCA_STACK_SIZE = 128;

	int32_t depth = 1;
	int32_t threshold = ALLOCA_STACK_SIZE - 2;
	T *stack;
	LocalVector<T> aux_stack;
	int32_t get_alloca_stacksize() const { return ALLOCA_STACK_SIZE * sizeof(T); }

	T *get_first() const {
		return &stack[0];
	}

	bool pop(T &r_value) {
		if (!depth) {
			return false;
		}

		depth--;
		r_value = stack[depth];
		return true;
	}

	T *request() {
		if (depth > threshold) {
			if (aux_stack.is_empty()) {
				aux_stack.resize(ALLOCA_STACK_SIZE * 2);
				memcpy(aux_stack.ptr(), stack, get_alloca_stacksize());
			} else {
				aux_stack.resize(aux_stack.size() * 2);
			}
			stack = aux_stack.ptr();
			threshold = aux_stack.size() - 2;
		}
		return &stack[depth++];
	}
};

namespace BVHCommon {
	inline constexpr uint32_t INVALID = 0xffffffff;
	inline constexpr uint32_t INACTIVE = 0xfffffffe;
} // namespace BVHCommon

// really a handle, can be anything
// note that zero is a valid reference for the BVH .. this may involve using
// a plus one based ID for clients that expect 0 to be invalid.
struct BVHHandle {
	// conversion operator
	operator uint32_t() const { return _data; }
	void set(uint32_t p_value) { _data = p_value; }

	uint32_t _data;

	void set_invalid() { _data = BVHCommon::INVALID; }
	bool is_invalid() const { return _data == BVHCommon::INVALID; }
	uint32_t id() const { return _data; }
	void set_id(uint32_t p_id) { _data = p_id; }

	bool operator==(const BVHHandle &p_h) const { return _data == p_h._data; }
	bool operator!=(const BVHHandle &p_h) const { return (*this == p_h) == false; }
};

// helper class to make iterative versions of recursive functions

template <typename T, int NUM_TREES, int MAX_CHILDREN, int MAX_ITEMS, bool USE_PAIRS = false, typename BOUNDS = AABB, typename POINT = Vector3>
class BVH_Tree {
	friend class BVH;

#include "core/math/bvh_pair.inc"
#include "core/math/bvh_structs.inc"

public:
	BVH_Tree() {
		for (int n = 0; n < NUM_TREES; n++) {
			_root_node_id[n] = BVHCommon::INVALID;
		}

		// disallow zero leaf ids
		// (as these ids are stored as negative numbers in the node)
		uint32_t dummy_leaf_id;
		_leaves.request(dummy_leaf_id);

		// In many cases you may want to change this default in the client code,
		// or expose this value to the user.
		// This default may make sense for a typically scaled 3d game, but maybe not for 2d on a pixel scale.
		params_set_pairing_expansion(0.1);
	}

private:
	bool node_add_child(uint32_t p_node_id, uint32_t p_child_node_id) {
		TNode &tnode = _nodes[p_node_id];
		if (tnode.is_full_of_children()) {
			return false;
		}

		tnode.children[tnode.num_children] = p_child_node_id;
		tnode.num_children += 1;

		// back link in the child to the parent
		TNode &tnode_child = _nodes[p_child_node_id];
		tnode_child.parent_id = p_node_id;

		return true;
	}

	void node_replace_child(uint32_t p_parent_id, uint32_t p_old_child_id, uint32_t p_new_child_id) {
		TNode &parent = _nodes[p_parent_id];
		BVH_ASSERT(!parent.is_leaf());

		int child_num = parent.find_child(p_old_child_id);
		BVH_ASSERT(child_num != -1);
		parent.children[child_num] = p_new_child_id;

		TNode &new_child = _nodes[p_new_child_id];
		new_child.parent_id = p_parent_id;
	}

	void node_remove_child(uint32_t p_parent_id, uint32_t p_child_id, uint32_t p_tree_id, bool p_prevent_sibling = false) {
		TNode &parent = _nodes[p_parent_id];
		BVH_ASSERT(!parent.is_leaf());

		int child_num = parent.find_child(p_child_id);
		BVH_ASSERT(child_num != -1);

		parent.remove_child_internal(child_num);

		// no need to keep back references for children at the moment

		uint32_t sibling_id = 0; // always a node id, as tnode is never a leaf
		bool sibling_present = false;

		// if there are more children, or this is the root node, don't try and delete
		if (parent.num_children > 1) {
			return;
		}

		// if there is 1 sibling, it can be moved to be a child of the
		if (parent.num_children == 1) {
			// else there is now a redundant node with one child, which can be removed
			sibling_id = parent.children[0];
			sibling_present = true;
		}

		// now there may be no children in this node .. in which case it can be deleted
		// remove node if empty
		// remove link from parent
		uint32_t grandparent_id = parent.parent_id;

		// special case for root node
		if (grandparent_id == BVHCommon::INVALID) {
			if (sibling_present) {
				// change the root node
				change_root_node(sibling_id, p_tree_id);

				// delete the old root node as no longer needed
				node_free_node_and_leaf(p_parent_id);
			}

			return;
		}

		if (sibling_present) {
			node_replace_child(grandparent_id, p_parent_id, sibling_id);
		} else {
			node_remove_child(grandparent_id, p_parent_id, p_tree_id, true);
		}

		// put the node on the free list to recycle
		node_free_node_and_leaf(p_parent_id);
	}

	// A node can either be a node, or a node AND a leaf combo.
	// Both must be deleted to prevent a leak.
	void node_free_node_and_leaf(uint32_t p_node_id) {
		TNode &node = _nodes[p_node_id];
		if (node.is_leaf()) {
			int leaf_id = node.get_leaf_id();
			_leaves.free(leaf_id);
		}

		_nodes.free(p_node_id);
	}

	void change_root_node(uint32_t p_new_root_id, uint32_t p_tree_id) {
		_root_node_id[p_tree_id] = p_new_root_id;
		TNode &root = _nodes[p_new_root_id];

		// mark no parent
		root.parent_id = BVHCommon::INVALID;
	}

	void node_make_leaf(uint32_t p_node_id) {
		uint32_t child_leaf_id;
		TLeaf *child_leaf = _leaves.request(child_leaf_id);
		child_leaf->clear();

		// zero is reserved at startup, to prevent this id being used
		// (as they are stored as negative values in the node, and zero is already taken)
		BVH_ASSERT(child_leaf_id != 0);

		TNode &node = _nodes[p_node_id];
		node.neg_leaf_id = -(int)child_leaf_id;
	}

	void node_remove_item(uint32_t p_ref_id, uint32_t p_tree_id, BVHABB_CLASS *r_old_aabb = nullptr) {
		// get the reference
		ItemRef &ref = _refs[p_ref_id];
		uint32_t owner_node_id = ref.first;

		// debug draw special
		// This may not be needed
		if (owner_node_id == BVHCommon::INVALID) {
			return;
		}

		TNode &tnode = _nodes[owner_node_id];
		CRASH_COND(!tnode.is_leaf());

		TLeaf &leaf = _node_get_leaf(tnode);

		// if the aabb is not determining the corner size, then there is no need to refit!
		// (optimization, as merging AABBs takes a lot of time)
		const BVHABB_CLASS &old_aabb = leaf.get_aabb(ref.second);

		// shrink a little to prevent using corner aabbs
		// in order to miss the corners first we shrink by node_expansion
		// (which is added to the overall bound of the leaf), then we also
		// shrink by an epsilon, in order to miss out the very corner aabbs
		// which are important in determining the bound. Any other aabb
		// within this can be removed and not affect the overall bound.
		BVHABB_CLASS node_bound = tnode.aabb;
		node_bound.expand(-_node_expansion - 0.001f);
		bool refit = true;

		if (node_bound.is_other_within(old_aabb)) {
			refit = false;
		}

		// record the old aabb if required (for incremental remove_and_reinsert)
		if (r_old_aabb) {
			*r_old_aabb = old_aabb;
		}

		leaf.remove_item_unordered(ref.second);

		if (leaf.num_items) {
			// the swapped item has to have its reference changed to, to point to the new item id
			uint32_t swapped_ref_id = leaf.get_item_ref_id(ref.second);

			ItemRef &swapped_ref = _refs[swapped_ref_id];

			swapped_ref.second = ref.second;

			// only have to refit if it is an edge item
			// This is a VERY EXPENSIVE STEP
			// we defer the refit updates until the update function is called once per frame
			if (refit) {
				leaf.set_dirty(true);
			}
		} else {
			// remove node if empty
			// remove link from parent
			if (tnode.parent_id != BVHCommon::INVALID) {
				// DANGER .. this can potentially end up with root node with 1 child ...
				// we don't want this and must check for it

				uint32_t parent_id = tnode.parent_id;

				node_remove_child(parent_id, owner_node_id, p_tree_id);
				refit_upward(parent_id);

				// put the node on the free list to recycle
				node_free_node_and_leaf(owner_node_id);
			}

			// else if no parent, it is the root node. Do not delete
		}

		ref.first = BVHCommon::INVALID;
		ref.second = BVHCommon::INVALID; // unset
	}

	// returns true if needs refit of PARENT tree only, the node itself AABB is calculated
	// within this routine
	bool _node_add_item(uint32_t p_node_id, uint32_t p_ref_id, const BVHABB_CLASS &p_aabb) {
		ItemRef &ref = _refs[p_ref_id];
		ref.first = p_node_id;

		TNode &node = _nodes[p_node_id];
		BVH_ASSERT(node.is_leaf());
		TLeaf &leaf = _node_get_leaf(node);

		// optimization - we only need to do a refit
		// if the added item is changing the AABB of the node.
		// in most cases it won't.
		bool needs_refit = true;

		// expand bound now
		BVHABB_CLASS expanded = p_aabb;
		expanded.expand(_node_expansion);

		// the bound will only be valid if there is an item in there already
		if (leaf.num_items) {
			if (node.aabb.is_other_within(expanded)) {
				// no change to node AABBs
				needs_refit = false;
			} else {
				node.aabb.merge(expanded);
			}
		} else {
			// bound of the node = the new aabb
			node.aabb = expanded;
		}

		ref.second = leaf.request_item();
		BVH_ASSERT(ref.second != BVHCommon::INVALID);

		// set the aabb of the new item
		leaf.get_aabb(ref.second) = p_aabb;

		// back reference on the item back to the item reference
		leaf.get_item_ref_id(ref.second) = p_ref_id;

		return needs_refit;
	}

	uint32_t _node_create_another_child(uint32_t p_node_id, const BVHABB_CLASS &p_aabb) {
		uint32_t child_node_id;
		TNode *child_node = _nodes.request(child_node_id);
		child_node->clear();

		// may not be necessary
		child_node->aabb = p_aabb;

		node_add_child(p_node_id, child_node_id);

		return child_node_id;
	}

#include "core/math/bvh_cull.inc"
#include "core/math/bvh_debug.inc"
#include "core/math/bvh_integrity.inc"
#include "core/math/bvh_logic.inc"
#include "core/math/bvh_misc.inc"
#include "core/math/bvh_public.inc"
#include "core/math/bvh_refit.inc"
#include "core/math/bvh_split.inc"
};

#undef VERBOSE_PRINT

#include "core/os/mutex.h"

#include <climits> // INT_MAX

#define BVHTREE_CLASS BVH_Tree<T, NUM_TREES, 2, MAX_ITEMS, USE_PAIRS, BOUNDS, POINT>
#define BVH_LOCKED_FUNCTION THREADING_NAMESPACE::unique_lock<Mutex> _lock_guard(_mutex, THREADING_NAMESPACE::defer_lock); if (BVH_THREAD_SAFE && _thread_safe) { _lock_guard.lock(); }

template <typename T, int NUM_TREES = 1, bool USE_PAIRS = false, int MAX_ITEMS = 32, typename BOUNDS = AABB, typename POINT = Vector3, bool BVH_THREAD_SAFE = true>
class BVH_Manager {
public:
	// note we are using uint32_t instead of BVHHandle, losing type safety, but this
	// is for compatibility with octree
	typedef void *(*PairCallback)(void *, uint32_t, T *, int, uint32_t, T *, int);
	typedef void (*UnpairCallback)(void *, uint32_t, T *, int, uint32_t, T *, int, void *);
	typedef void *(*CheckPairCallback)(void *, uint32_t, T *, int, uint32_t, T *, int, void *);

	// allow locally toggling thread safety if the template has been compiled with BVH_THREAD_SAFE
	void params_set_thread_safe(bool p_enable) {
		_thread_safe = p_enable;
	}

	// these 2 are crucial for fine tuning, and can be applied manually
	// see the variable declarations for more info.
	void params_set_node_expansion(real_t p_value) {
		BVH_LOCKED_FUNCTION
		if (p_value >= 0.0) {
			tree._node_expansion = p_value;
			tree._auto_node_expansion = false;
		} else {
			tree._auto_node_expansion = true;
		}
	}

	void params_set_pairing_expansion(real_t p_value) {
		BVH_LOCKED_FUNCTION
		tree.params_set_pairing_expansion(p_value);
	}

	void set_pair_callback(PairCallback p_callback, void *p_userdata) {
		BVH_LOCKED_FUNCTION
		pair_callback = p_callback;
		pair_callback_userdata = p_userdata;
	}
	void set_unpair_callback(UnpairCallback p_callback, void *p_userdata) {
		BVH_LOCKED_FUNCTION
		unpair_callback = p_callback;
		unpair_callback_userdata = p_userdata;
	}
	void set_check_pair_callback(CheckPairCallback p_callback, void *p_userdata) {
		BVH_LOCKED_FUNCTION
		check_pair_callback = p_callback;
		check_pair_callback_userdata = p_userdata;
	}

	BVHHandle create(T *p_userdata, bool p_active = true, uint32_t p_tree_id = 0, uint32_t p_tree_collision_mask = 1, const BOUNDS &p_aabb = BOUNDS(), int p_subindex = 0) {
		BVH_LOCKED_FUNCTION

		// not sure if absolutely necessary to flush collisions here. It will cost performance to, instead
		// of waiting for update, so only uncomment this if there are bugs.
		if (USE_PAIRS) {
			//_check_for_collisions();
		}

		BVHHandle h = tree.item_add(p_userdata, p_active, p_aabb, p_subindex, p_tree_id, p_tree_collision_mask);

		if (USE_PAIRS) {
			// for safety initialize the expanded AABB
			BOUNDS &expanded_aabb = tree._pairs[h.id()].expanded_aabb;
			expanded_aabb = p_aabb;
			expanded_aabb.grow_by(tree._pairing_expansion);

			// force a collision check no matter the AABB
			if (p_active) {
				_add_changed_item(h, p_aabb, false);
				_check_for_collisions(true);
			}
		}

		return h;
	}

	////////////////////////////////////////////////////
	// wrapper versions that use uint32_t instead of handle
	// for backward compatibility. Less type safe
	void move(uint32_t p_handle, const BOUNDS &p_aabb) {
		BVHHandle h;
		h.set(p_handle);
		move(h, p_aabb);
	}

	void recheck_pairs(uint32_t p_handle) {
		BVHHandle h;
		h.set(p_handle);
		recheck_pairs(h);
	}

	void erase(uint32_t p_handle) {
		BVHHandle h;
		h.set(p_handle);
		erase(h);
	}

	void force_collision_check(uint32_t p_handle) {
		BVHHandle h;
		h.set(p_handle);
		force_collision_check(h);
	}

	bool activate(uint32_t p_handle, const BOUNDS &p_aabb, bool p_delay_collision_check = false) {
		BVHHandle h;
		h.set(p_handle);
		return activate(h, p_aabb, p_delay_collision_check);
	}

	bool deactivate(uint32_t p_handle) {
		BVHHandle h;
		h.set(p_handle);
		return deactivate(h);
	}

	void set_tree(uint32_t p_handle, uint32_t p_tree_id, uint32_t p_tree_collision_mask, bool p_force_collision_check = true) {
		BVHHandle h;
		h.set(p_handle);
		set_tree(h, p_tree_id, p_tree_collision_mask, p_force_collision_check);
	}

	uint32_t get_tree_id(uint32_t p_handle) const {
		BVHHandle h;
		h.set(p_handle);
		return item_get_tree_id(h);
	}
	int get_subindex(uint32_t p_handle) const {
		BVHHandle h;
		h.set(p_handle);
		return item_get_subindex(h);
	}

	T *get(uint32_t p_handle) const {
		BVHHandle h;
		h.set(p_handle);
		return item_get_userdata(h);
	}

	////////////////////////////////////////////////////

	void move(BVHHandle p_handle, const BOUNDS &p_aabb) {
		DEV_ASSERT(!p_handle.is_invalid());
		BVH_LOCKED_FUNCTION
		if (tree.item_move(p_handle, p_aabb)) {
			if (USE_PAIRS) {
				_add_changed_item(p_handle, p_aabb);
			}
		}
	}

	void recheck_pairs(BVHHandle p_handle) {
		DEV_ASSERT(!p_handle.is_invalid());
		force_collision_check(p_handle);
	}

	void erase(BVHHandle p_handle) {
		DEV_ASSERT(!p_handle.is_invalid());
		BVH_LOCKED_FUNCTION
		// call unpair and remove all references to the item
		// before deleting from the tree
		if (USE_PAIRS) {
			_remove_changed_item(p_handle);
		}

		tree.item_remove(p_handle);

		_check_for_collisions(true);
	}

	// use in conjunction with activate if you have deferred the collision check, and
	// set pairable has never been called.
	// (deferred collision checks are a workaround for visual server for historical reasons)
	void force_collision_check(BVHHandle p_handle) {
		DEV_ASSERT(!p_handle.is_invalid());
		BVH_LOCKED_FUNCTION
		if (USE_PAIRS) {
			// the aabb should already be up to date in the BVH
			BOUNDS aabb;
			item_get_AABB(p_handle, aabb);

			// add it as changed even if aabb not different
			_add_changed_item(p_handle, aabb, false);

			// force an immediate full collision check, much like calls to set_pairable
			_check_for_collisions(true);
		}
	}

	// these should be read as set_visible for render trees,
	// but generically this makes items add or remove from the
	// tree internally, to speed things up by ignoring inactive items
	bool activate(BVHHandle p_handle, const BOUNDS &p_aabb, bool p_delay_collision_check = false) {
		DEV_ASSERT(!p_handle.is_invalid());
		BVH_LOCKED_FUNCTION
		// sending the aabb here prevents the need for the BVH to maintain
		// a redundant copy of the aabb.
		// returns success
		if (tree.item_activate(p_handle, p_aabb)) {
			if (USE_PAIRS) {
				// in the special case of the render tree, when setting visibility we are using the combination of
				// activate then set_pairable. This would case 2 sets of collision checks. For efficiency here we allow
				// deferring to have a single collision check at the set_pairable call.
				// Watch for bugs! This may cause bugs if set_pairable is not called.
				if (!p_delay_collision_check) {
					_add_changed_item(p_handle, p_aabb, false);

					// force an immediate collision check, much like calls to set_pairable
					_check_for_collisions(true);
				}
			}
			return true;
		}

		return false;
	}

	bool deactivate(BVHHandle p_handle) {
		DEV_ASSERT(!p_handle.is_invalid());
		BVH_LOCKED_FUNCTION
		// returns success
		if (tree.item_deactivate(p_handle)) {
			// call unpair and remove all references to the item
			// before deleting from the tree
			if (USE_PAIRS) {
				_remove_changed_item(p_handle);

				// force check for collisions, much like an erase was called
				_check_for_collisions(true);
			}
			return true;
		}

		return false;
	}

	bool get_active(BVHHandle p_handle) {
		DEV_ASSERT(!p_handle.is_invalid());
		BVH_LOCKED_FUNCTION
		return tree.item_get_active(p_handle);
	}

	// call e.g. once per frame (this does a trickle optimize)
	void update() {
		BVH_LOCKED_FUNCTION
		tree.update();
		_check_for_collisions();
#ifdef BVH_INTEGRITY_CHECKS
		tree._integrity_check_all();
#endif
	}

	// this can be called more frequently than per frame if necessary
	void update_collisions() {
		BVH_LOCKED_FUNCTION
		_check_for_collisions();
	}

	// prefer calling this directly as type safe
	void set_tree(const BVHHandle &p_handle, uint32_t p_tree_id, uint32_t p_tree_collision_mask, bool p_force_collision_check = true) {
		DEV_ASSERT(!p_handle.is_invalid());
		BVH_LOCKED_FUNCTION
		// Returns true if the pairing state has changed.
		bool state_changed = tree.item_set_tree(p_handle, p_tree_id, p_tree_collision_mask);

		if (USE_PAIRS) {
			// not sure if absolutely necessary to flush collisions here. It will cost performance to, instead
			// of waiting for update, so only uncomment this if there are bugs.
			//_check_for_collisions();

			if ((p_force_collision_check || state_changed) && tree.item_get_active(p_handle)) {
				// when the pairable state changes, we need to force a collision check because newly pairable
				// items may be in collision, and unpairable items might move out of collision.
				// We cannot depend on waiting for the next update, because that may come much later.
				BOUNDS aabb;
				item_get_AABB(p_handle, aabb);

				// passing false disables the optimization which prevents collision checks if
				// the aabb hasn't changed
				_add_changed_item(p_handle, aabb, false);

				// force an immediate collision check (probably just for this one item)
				// but it must be a FULL collision check, also checking pairable state and masks.
				// This is because AABB intersecting objects may have changed pairable state / mask
				// such that they should no longer be paired. E.g. lights.
				_check_for_collisions(true);
			} // only if active
		}
	}

	// cull tests
	int cull_aabb(const BOUNDS &p_aabb, T **p_result_array, int p_result_max, const T *p_tester, uint32_t p_tree_collision_mask = 0xFFFFFFFF, int *p_subindex_array = nullptr) {
		BVH_LOCKED_FUNCTION
		typename BVHTREE_CLASS::CullParams params;

		params.result_count_overall = 0;
		params.result_max = p_result_max;
		params.result_array = p_result_array;
		params.subindex_array = p_subindex_array;
		params.tree_collision_mask = p_tree_collision_mask;
		params.abb.from(p_aabb);
		params.tester = p_tester;

		tree.cull_aabb(params);

		return params.result_count_overall;
	}

	int cull_segment(const POINT &p_from, const POINT &p_to, T **p_result_array, int p_result_max, const T *p_tester, uint32_t p_tree_collision_mask = 0xFFFFFFFF, int *p_subindex_array = nullptr) {
		BVH_LOCKED_FUNCTION
		typename BVHTREE_CLASS::CullParams params;

		params.result_count_overall = 0;
		params.result_max = p_result_max;
		params.result_array = p_result_array;
		params.subindex_array = p_subindex_array;
		params.tester = p_tester;
		params.tree_collision_mask = p_tree_collision_mask;

		params.segment = typename BVHABB_CLASS::Segment(p_from, p_to);

		tree.cull_segment(params);

		return params.result_count_overall;
	}

	int cull_point(const POINT &p_point, T **p_result_array, int p_result_max, const T *p_tester, uint32_t p_tree_collision_mask = 0xFFFFFFFF, int *p_subindex_array = nullptr) {
		BVH_LOCKED_FUNCTION
		typename BVHTREE_CLASS::CullParams params;

		params.result_count_overall = 0;
		params.result_max = p_result_max;
		params.result_array = p_result_array;
		params.subindex_array = p_subindex_array;
		params.tester = p_tester;
		params.tree_collision_mask = p_tree_collision_mask;

		params.point = p_point;

		tree.cull_point(params);
		return params.result_count_overall;
	}

	int cull_convex(const Vector<Plane> &p_convex, T **p_result_array, int p_result_max, const T *p_tester, uint32_t p_tree_collision_mask = 0xFFFFFFFF) {
		BVH_LOCKED_FUNCTION
		if (!p_convex.size()) {
			return 0;
		}

		Vector<Vector3> convex_points = Geometry3D::compute_convex_mesh_points(&p_convex[0], p_convex.size());
		if (convex_points.is_empty()) {
			return 0;
		}

		typename BVHTREE_CLASS::CullParams params;
		params.result_count_overall = 0;
		params.result_max = p_result_max;
		params.result_array = p_result_array;
		params.subindex_array = nullptr;
		params.tester = p_tester;
		params.tree_collision_mask = p_tree_collision_mask;

		params.hull.planes = &p_convex[0];
		params.hull.num_planes = p_convex.size();
		params.hull.points = &convex_points[0];
		params.hull.num_points = convex_points.size();

		tree.cull_convex(params);

		return params.result_count_overall;
	}

private:
	// do this after moving etc.
	void _check_for_collisions(bool p_full_check = false) {
		if (!changed_items.size()) {
			// noop
			return;
		}

		typename BVHTREE_CLASS::CullParams params;

		params.result_count_overall = 0;
		params.result_max = INT_MAX;
		params.result_array = nullptr;
		params.subindex_array = nullptr;

		for (const BVHHandle &h : changed_items) {
			// use the expanded aabb for pairing
			const BOUNDS &expanded_aabb = tree._pairs[h.id()].expanded_aabb;
			BVHABB_CLASS abb;
			abb.from(expanded_aabb);

			tree.item_fill_cullparams(h, params);

			// find all the existing paired aabbs that are no longer
			// paired, and send callbacks
			_find_leavers(h, abb, p_full_check);

			uint32_t changed_item_ref_id = h.id();

			params.abb = abb;

			params.result_count_overall = 0; // might not be needed
			tree.cull_aabb(params, false);

			for (const uint32_t ref_id : tree._cull_hits) {
				// don't collide against ourself
				if (ref_id == changed_item_ref_id) {
					continue;
				}

				// checkmasks is already done in the cull routine.
				BVHHandle h_collidee;
				h_collidee.set_id(ref_id);

				// find NEW enterers, and send callbacks for them only
				_collide(h, h_collidee);
			}
		}
		_reset();
	}

public:
	void item_get_AABB(BVHHandle p_handle, BOUNDS &r_aabb) {
		DEV_ASSERT(!p_handle.is_invalid());
		BVHABB_CLASS abb;
		tree.item_get_ABB(p_handle, abb);
		abb.to(r_aabb);
	}

private:
	// supplemental funcs
	uint32_t item_get_tree_id(BVHHandle p_handle) const { return _get_extra(p_handle).tree_id; }
	T *item_get_userdata(BVHHandle p_handle) const { return _get_extra(p_handle).userdata; }
	int item_get_subindex(BVHHandle p_handle) const { return _get_extra(p_handle).subindex; }

	void _unpair(BVHHandle p_from, BVHHandle p_to) {
		tree._handle_sort(p_from, p_to);

		typename BVHTREE_CLASS::ItemExtra &exa = tree._extra[p_from.id()];
		typename BVHTREE_CLASS::ItemExtra &exb = tree._extra[p_to.id()];

		// if the userdata is the same, no collisions should occur
		if ((exa.userdata == exb.userdata) && exa.userdata) {
			return;
		}

		typename BVHTREE_CLASS::ItemPairs &pairs_from = tree._pairs[p_from.id()];
		typename BVHTREE_CLASS::ItemPairs &pairs_to = tree._pairs[p_to.id()];

		void *ud_from = pairs_from.remove_pair_to(p_to);
		pairs_to.remove_pair_to(p_from);

#ifdef BVH_VERBOSE_PAIRING
		print_line("_unpair " + itos(p_from.id()) + " from " + itos(p_to.id()));
#endif

		// callback
		if (unpair_callback) {
			unpair_callback(pair_callback_userdata, p_from, exa.userdata, exa.subindex, p_to, exb.userdata, exb.subindex, ud_from);
		}
	}

	void *_recheck_pair(BVHHandle p_from, BVHHandle p_to, void *p_pair_data) {
		tree._handle_sort(p_from, p_to);

		typename BVHTREE_CLASS::ItemExtra &exa = tree._extra[p_from.id()];
		typename BVHTREE_CLASS::ItemExtra &exb = tree._extra[p_to.id()];

		// if the userdata is the same, no collisions should occur
		if ((exa.userdata == exb.userdata) && exa.userdata) {
			return p_pair_data;
		}

		// callback
		if (check_pair_callback) {
			return check_pair_callback(check_pair_callback_userdata, p_from, exa.userdata, exa.subindex, p_to, exb.userdata, exb.subindex, p_pair_data);
		}

		return p_pair_data;
	}

	// returns true if unpair
	bool _find_leavers_process_pair(typename BVHTREE_CLASS::ItemPairs &p_pairs_from, const BVHABB_CLASS &p_abb_from, BVHHandle p_from, BVHHandle p_to, bool p_full_check) {
		BVHABB_CLASS abb_to;
		tree.item_get_ABB(p_to, abb_to);

		// do they overlap?
		if (p_abb_from.intersects(abb_to)) {
			// the full check for pairable / non pairable (i.e. tree_id and tree_masks) and mask changes is extra expense
			// this need not be done in most cases (for speed) except in the case where set_tree is called
			// where the masks etc of the objects in question may have changed
			if (!p_full_check) {
				return false;
			}
			const typename BVHTREE_CLASS::ItemExtra &exa = _get_extra(p_from);
			const typename BVHTREE_CLASS::ItemExtra &exb = _get_extra(p_to);

			// Checking tree_ids and tree_collision_masks
			if (exa.are_item_trees_compatible(exb)) {
				bool pair_allowed = exa.userdata->interacts_with(exb.userdata);

				// the masks must still be compatible to pair
				// i.e. if there is a hit between the two and they intersect, then they should stay paired
				if (pair_allowed) {
					return false;
				}
			}
		}

		_unpair(p_from, p_to);
		return true;
	}

	// find all the existing paired aabbs that are no longer
	// paired, and send callbacks
	void _find_leavers(BVHHandle p_handle, const BVHABB_CLASS &p_expanded_abb_from, bool p_full_check) {
		typename BVHTREE_CLASS::ItemPairs &p_from = tree._pairs[p_handle.id()];

		BVHABB_CLASS abb_from = p_expanded_abb_from;

		// remove from pairing list for every partner
		for (unsigned int n = 0; n < p_from.extended_pairs.size(); n++) {
			BVHHandle h_to = p_from.extended_pairs[n].first;
			if (_find_leavers_process_pair(p_from, abb_from, p_handle, h_to, p_full_check)) {
				// we need to keep the counter n up to date if we deleted a pair
				// as the number of items in p_from.extended_pairs will have decreased by 1
				// and we don't want to miss an item
				n--;
			}
		}
	}

	// find NEW enterers, and send callbacks for them only
	// handle a and b
	void _collide(BVHHandle p_ha, BVHHandle p_hb) {
		// only have to do this oneway, lower ID then higher ID
		tree._handle_sort(p_ha, p_hb);

		const typename BVHTREE_CLASS::ItemExtra &exa = _get_extra(p_ha);
		const typename BVHTREE_CLASS::ItemExtra &exb = _get_extra(p_hb);

		// user collision callback
		if (!exa.userdata->interacts_with(exb.userdata)) {
			return;
		}

		// if the userdata is the same, no collisions should occur
		if ((exa.userdata == exb.userdata) && exa.userdata) {
			return;
		}

		typename BVHTREE_CLASS::ItemPairs &p_from = tree._pairs[p_ha.id()];
		typename BVHTREE_CLASS::ItemPairs &p_to = tree._pairs[p_hb.id()];

		// does this pair exist already?
		// or only check the one with lower number of pairs for greater speed
		if (p_from.num_pairs <= p_to.num_pairs) {
			if (p_from.contains_pair_to(p_hb)) {
				return;
			}
		} else {
			if (p_to.contains_pair_to(p_ha)) {
				return;
			}
		}

		// callback
		void *callback_userdata = nullptr;

#ifdef BVH_VERBOSE_PAIRING
		print_line("_pair " + itos(p_ha.id()) + " to " + itos(p_hb.id()));
#endif

		if (pair_callback) {
			callback_userdata = pair_callback(pair_callback_userdata, p_ha, exa.userdata, exa.subindex, p_hb, exb.userdata, exb.subindex);
		}

		// new pair! .. only really need to store the userdata on the lower handle, but both have storage so...
		p_from.add_pair_to(p_hb, callback_userdata);
		p_to.add_pair_to(p_ha, callback_userdata);
	}

	// if we remove an item, we need to immediately remove the pairs, to prevent reading the pair after deletion
	void _remove_pairs_containing(BVHHandle p_handle) {
		typename BVHTREE_CLASS::ItemPairs &p_from = tree._pairs[p_handle.id()];

		// remove from pairing list for every partner.
		// can't easily use a for loop here, because removing changes the size of the list
		while (p_from.extended_pairs.size()) {
			BVHHandle h_to = p_from.extended_pairs[0].first;
			_unpair(p_handle, h_to);
		}
	}

	// Send pair callbacks again for all existing pairs for the given handle.
	void _recheck_pairs(BVHHandle p_handle) {
		typename BVHTREE_CLASS::ItemPairs &from = tree._pairs[p_handle.id()];

		// checking pair for every partner.
		for (unsigned int n = 0; n < from.extended_pairs.size(); n++) {
			typename BVHTREE_CLASS::ItemPairs::Link &pair = from.extended_pairs[n];
			BVHHandle h_to = pair.first;
			void *new_pair_data = _recheck_pair(p_handle, h_to, pair.second);

			if (new_pair_data != pair.second) {
				pair.second = new_pair_data;

				// Update pair data for the second item.
				typename BVHTREE_CLASS::ItemPairs &to = tree._pairs[h_to.id()];
				for (unsigned int to_index = 0; to_index < to.extended_pairs.size(); to_index++) {
					typename BVHTREE_CLASS::ItemPairs::Link &to_pair = to.extended_pairs[to_index];
					if (to_pair.first == p_handle) {
						to_pair.second = new_pair_data;
						break;
					}
				}
			}
		}
	}

private:
	const typename BVHTREE_CLASS::ItemExtra &_get_extra(BVHHandle p_handle) const {
		return tree._extra[p_handle.id()];
	}
	const typename BVHTREE_CLASS::ItemRef &_get_ref(BVHHandle p_handle) const {
		return tree._refs[p_handle.id()];
	}

	void _reset() {
		changed_items.clear();
		_tick++;
	}

	void _add_changed_item(BVHHandle p_handle, const BOUNDS &p_aabb, bool p_check_aabb = true) {
		// Note that non pairable items can pair with pairable,
		// so all types must be added to the list

#ifdef BVH_EXPAND_LEAF_AABBS
		// if using expanded AABB in the leaf, the redundancy check will already have been made
		BOUNDS &expanded_aabb = tree._pairs[p_handle.id()].expanded_aabb;
		item_get_AABB(p_handle, expanded_aabb);
#else
		// aabb check with expanded aabb. This greatly decreases processing
		// at the cost of slightly less accurate pairing checks
		// Note this pairing AABB is separate from the AABB in the actual tree
		BOUNDS &expanded_aabb = tree._pairs[p_handle.id()].expanded_aabb;

		// passing p_check_aabb false disables the optimization which prevents collision checks if
		// the aabb hasn't changed. This is needed where set_pairable has been called, but the position
		// has not changed.
		if (p_check_aabb && tree.expanded_aabb_encloses_not_shrink(expanded_aabb, p_aabb)) {
			return;
		}

		// ALWAYS update the new expanded aabb, even if already changed once
		// this tick, because it is vital that the AABB is kept up to date
		expanded_aabb = p_aabb;
		expanded_aabb.grow_by(tree._pairing_expansion);
#endif

		// this code is to ensure that changed items only appear once on the updated list
		// collision checking them multiple times is not needed, and repeats the same thing
		uint32_t &last_updated_tick = tree._extra[p_handle.id()].last_updated_tick;

		if (last_updated_tick == _tick) {
			return; // already on changed list
		}

		// mark as on list
		last_updated_tick = _tick;

		// add to the list
		changed_items.push_back(p_handle);
	}

	void _remove_changed_item(BVHHandle p_handle) {
		// Care has to be taken here for items that are deleted. The ref ID
		// could be reused on the same tick for new items. This is probably
		// rare but should be taken into consideration

		// callbacks
		_remove_pairs_containing(p_handle);

		// remove from changed items (not very efficient yet)
		for (int n = 0; n < (int)changed_items.size(); n++) {
			if (changed_items[n] == p_handle) {
				changed_items.remove_at_unordered(n);

				// because we are using an unordered remove,
				// the last changed item will now be at spot 'n',
				// and we need to redo it, so we prevent moving on to
				// the next n at the next for iteration.
				n--;
			}
		}

		// reset the last updated tick (may not be necessary but just in case)
		tree._extra[p_handle.id()].last_updated_tick = 0;
	}

	PairCallback pair_callback = nullptr;
	UnpairCallback unpair_callback = nullptr;
	CheckPairCallback check_pair_callback = nullptr;
	void *pair_callback_userdata = nullptr;
	void *unpair_callback_userdata = nullptr;
	void *check_pair_callback_userdata = nullptr;

	BVHTREE_CLASS tree;

	// for collision pairing,
	// maintain a list of all items moved etc on each frame / tick
	LocalVector<BVHHandle> changed_items;
	uint32_t _tick = 1; // Start from 1 so items with 0 indicate never updated.

	Mutex _mutex;

	// local toggle for turning on and off thread safety in project settings
	bool _thread_safe = BVH_THREAD_SAFE;
};

#undef BVHTREE_CLASS

#include "core/io/ip.h"
#include "core/math/vector2.h"
#include "core/string/ustring.h"
#include "core/typedefs.h"

class GodotConstraint2D;

using GodotBroadPhase2D_ID = uint32_t;
using GodotBroadPhase2D_PairCallback = void* (*)(GodotCollisionObject2D* A, int p_subindex_A, GodotCollisionObject2D* B, int p_subindex_B, void* p_userdata);
using GodotBroadPhase2D_UnpairCallback = void (*)(GodotCollisionObject2D* A, int p_subindex_A, GodotCollisionObject2D* B, int p_subindex_B, void* p_data, void* p_userdata);
using GodotBroadPhase2D = std::tuple<
	BVH_Manager<GodotCollisionObject2D, 2, true, 128, Rect2, Vector2>,
	GodotBroadPhase2D_PairCallback, void*,
	GodotBroadPhase2D_UnpairCallback, void*>;
GodotBroadPhase2D* bp2d_alloc();
GodotBroadPhase2D_ID bp2d_create(GodotBroadPhase2D& r_bp, GodotCollisionObject2D* p_object, int p_subindex = 0, const Rect2& p_aabb = Rect2(), bool p_static = false);
void bp2d_move(GodotBroadPhase2D& r_bp, GodotBroadPhase2D_ID p_id, const Rect2& p_aabb);
void bp2d_set_static(GodotBroadPhase2D& r_bp, GodotBroadPhase2D_ID p_id, bool p_static);
void bp2d_remove(GodotBroadPhase2D& r_bp, GodotBroadPhase2D_ID p_id);
GodotCollisionObject2D* bp2d_get_object(GodotBroadPhase2D& r_bp, GodotBroadPhase2D_ID p_id);
bool bp2d_is_static(GodotBroadPhase2D& r_bp, GodotBroadPhase2D_ID p_id);
int bp2d_get_subindex(GodotBroadPhase2D& r_bp, GodotBroadPhase2D_ID p_id);
int bp2d_cull_segment(GodotBroadPhase2D& r_bp, const Vector2& p_from, const Vector2& p_to, GodotCollisionObject2D** p_results, int p_max_results, int* p_result_indices = nullptr);
int bp2d_cull_aabb(GodotBroadPhase2D& r_bp, const Rect2& p_aabb, GodotCollisionObject2D** p_results, int p_max_results, int* p_result_indices = nullptr);
void bp2d_set_pair_callback(GodotBroadPhase2D& r_bp, GodotBroadPhase2D_PairCallback p_pair_callback, void* p_userdata);
void bp2d_set_unpair_callback(GodotBroadPhase2D& r_bp, GodotBroadPhase2D_UnpairCallback p_unpair_callback, void* p_userdata);
void bp2d_update(GodotBroadPhase2D& r_bp);

class GodotSpace2D final
{
public:
	enum ElapsedTime
	{
		ELAPSED_TIME_INTEGRATE_FORCES,
		ELAPSED_TIME_GENERATE_ISLANDS,
		ELAPSED_TIME_SETUP_CONSTRAINTS,
		ELAPSED_TIME_SOLVE_CONSTRAINTS,
		ELAPSED_TIME_INTEGRATE_VELOCITIES,
		ELAPSED_TIME_MAX
	};

private:

	uint64_t elapsed_time[ELAPSED_TIME_MAX] = {};

	PhysicsDirectSpaceState2D* direct_access = nullptr;
	RID self;

	GodotBroadPhase2D* broadphase = nullptr;
	SelfList<GodotBody2D>::List active_list;
	SelfList<GodotBody2D>::List mass_properties_update_list;
	SelfList<GodotBody2D>::List state_query_list;
	SelfList<GodotArea2D>::List monitor_query_list;
	SelfList<GodotArea2D>::List area_moved_list;

	static void* _broadphase_pair(GodotCollisionObject2D* A, int p_subindex_A,
		GodotCollisionObject2D* B, int p_subindex_B, void* p_self);
	static void _broadphase_unpair(GodotCollisionObject2D* A, int p_subindex_A,
		GodotCollisionObject2D* B, int p_subindex_B, void* p_data, void* p_self);

	HashSet<GodotCollisionObject2D*> objects;

	GodotArea2D* area = nullptr;

	int solver_iterations = 0;

	real_t contact_recycle_radius = 0.0;
	real_t contact_max_separation = 0.0;
	real_t contact_max_allowed_penetration = 0.0;
	real_t contact_bias = 0.0;
	real_t constraint_bias = 0.0;

	enum
	{
		INTERSECTION_QUERY_MAX = 2048
	};

	GodotCollisionObject2D* intersection_query_results[INTERSECTION_QUERY_MAX];
	int intersection_query_subindex_results[INTERSECTION_QUERY_MAX];

	real_t body_linear_velocity_sleep_threshold = 0.0;
	real_t body_angular_velocity_sleep_threshold = 0.0;
	real_t body_time_to_sleep = 0.0;

	bool locked = false;

	real_t last_step = 0.001;

	int island_count = 0;
	int active_objects = 0;
	int collision_pairs = 0;

	int _cull_aabb_for_body(GodotBody2D* p_body, const Rect2& p_aabb);

	Vector<Vector2> contact_debug;
	int contact_debug_count = 0;

	friend class PhysicsDirectSpaceState2D;

public:
	_FORCE_INLINE_ void set_self(const RID& p_self) { self = p_self; }

	_FORCE_INLINE_ RID get_self() const { return self; }

	void set_default_area(GodotArea2D* p_area) { area = p_area; }

	GodotArea2D* get_default_area() const { return area; }

	const SelfList<GodotBody2D>::List& get_active_body_list() const;
	void body_add_to_active_list(SelfList<GodotBody2D>* p_body);
	void body_remove_from_active_list(SelfList<GodotBody2D>* p_body);
	void body_add_to_mass_properties_update_list(SelfList<GodotBody2D>* p_body);
	void body_remove_from_mass_properties_update_list(SelfList<GodotBody2D>* p_body);
	void area_add_to_moved_list(SelfList<GodotArea2D>* p_area);
	void area_remove_from_moved_list(SelfList<GodotArea2D>* p_area);
	const SelfList<GodotArea2D>::List& get_moved_area_list() const;

	void body_add_to_state_query_list(SelfList<GodotBody2D>* p_body);
	void body_remove_from_state_query_list(SelfList<GodotBody2D>* p_body);

	void area_add_to_monitor_query_list(SelfList<GodotArea2D>* p_area);
	void area_remove_from_monitor_query_list(SelfList<GodotArea2D>* p_area);

	GodotBroadPhase2D* get_broadphase();

	void add_object(GodotCollisionObject2D* p_object);
	void remove_object(GodotCollisionObject2D* p_object);
	const HashSet<GodotCollisionObject2D*>& get_objects() const;

	_FORCE_INLINE_ int get_solver_iterations() const { return solver_iterations; }

	_FORCE_INLINE_ real_t get_contact_recycle_radius() const { return contact_recycle_radius; }

	_FORCE_INLINE_ real_t get_contact_max_separation() const { return contact_max_separation; }

	_FORCE_INLINE_ real_t get_contact_max_allowed_penetration() const
	{
		return contact_max_allowed_penetration;
	}

	_FORCE_INLINE_ real_t get_contact_bias() const { return contact_bias; }

	_FORCE_INLINE_ real_t get_constraint_bias() const { return constraint_bias; }

	_FORCE_INLINE_ real_t get_body_linear_velocity_sleep_threshold() const
	{
		return body_linear_velocity_sleep_threshold;
	}

	_FORCE_INLINE_ real_t get_body_angular_velocity_sleep_threshold() const
	{
		return body_angular_velocity_sleep_threshold;
	}

	_FORCE_INLINE_ real_t get_body_time_to_sleep() const { return body_time_to_sleep; }

	void update();
	void setup();
	void call_queries();

	bool is_locked() const;
	void lock();
	void unlock();

	real_t get_last_step() const { return last_step; }

	void set_last_step(real_t p_step) { last_step = p_step; }

	void set_param(PS2DE::SpaceParameter p_param, real_t p_value);
	real_t get_param(PS2DE::SpaceParameter p_param) const;

	void set_island_count(int p_island_count) { island_count = p_island_count; }

	int get_island_count() const { return island_count; }

	void set_active_objects(int p_active_objects) { active_objects = p_active_objects; }

	int get_active_objects() const { return active_objects; }

	int get_collision_pairs() const { return collision_pairs; }

	bool test_body_motion(GodotBody2D* p_body, const PS2DT::MotionParameters& p_parameters,
		PS2DT::MotionResult* r_result);

	void set_debug_contacts(int p_amount) { contact_debug.resize(p_amount); }

	_FORCE_INLINE_ bool is_debugging_contacts() const { return !contact_debug.is_empty(); }

	_FORCE_INLINE_ void add_debug_contact(const Vector2& p_contact)
	{
		if (contact_debug_count < contact_debug.size()) {
			contact_debug.write[contact_debug_count++] = p_contact;
		}
	}

	_FORCE_INLINE_ Vector<Vector2> get_debug_contacts() { return contact_debug; }

	_FORCE_INLINE_ int get_debug_contact_count() { return contact_debug_count; }

	PhysicsDirectSpaceState2D* get_direct_state();

	void set_elapsed_time(ElapsedTime p_time, uint64_t p_msec) { elapsed_time[p_time] = p_msec; }

	uint64_t get_elapsed_time(ElapsedTime p_time) const { return elapsed_time[p_time]; }

	GodotSpace2D();
	~GodotSpace2D();
};

using GodotStep2D = std::tuple<
	uint64_t, int, real_t,
	LocalVector<LocalVector<GodotBody2D*>>,
	LocalVector<LocalVector<GodotConstraint2D*>>,
	LocalVector<GodotConstraint2D*>>;
GodotStep2D* step2d_alloc();
void step2d_step(GodotStep2D& r_s, GodotSpace2D* p_space, real_t p_delta);

class GodotPhysicsServer2D final
{
	friend class PhysicsDirectSpaceState2D;
	friend class PhysicsDirectBodyState2D;
	bool active = true;
	bool doing_sync = false;

	int island_count = 0;
	int active_objects = 0;
	int collision_pairs = 0;

	bool using_threads = false;

	bool flushing_queries = false;

	GodotStep2D* stepper = nullptr;
	HashSet<GodotSpace2D*> active_spaces;

	mutable RID_PtrOwner<GodotShape2D, true> shape_owner;
	mutable RID_PtrOwner<GodotSpace2D, true> space_owner;
	mutable RID_PtrOwner<GodotArea2D, true> area_owner;
	mutable RID_PtrOwner<GodotBody2D, true> body_owner{65536, 1048576};
	mutable RID_PtrOwner<GodotJoint2D, true> joint_owner;

	friend class GodotCollisionObject2D;
	SelfList<GodotCollisionObject2D>::List pending_shape_update_list;
	void _update_shapes();

	RID _shape_create(PS2DE::ShapeType p_shape);

public:
	using CollCbkData = Pair<Pair<Vector2, real_t>, Pair<std::array<int, 4>, Vector2*>>;

	RID world_boundary_shape_create();
	RID separation_ray_shape_create();
	RID segment_shape_create();
	RID circle_shape_create();
	RID rectangle_shape_create();
	RID capsule_shape_create();
	RID convex_polygon_shape_create();
	RID concave_polygon_shape_create();

	static void _shape_col_cbk(
		const Vector2& p_point_A, const Vector2& p_point_B, void* p_userdata);

	void shape_set_custom_solver_bias(RID p_shape, real_t p_bias);

	PS2DE::ShapeType shape_get_type(RID p_shape) const;
	real_t shape_get_custom_solver_bias(RID p_shape) const;

	bool shape_collide(RID p_shape_A, const Transform2D& p_xform_A,
		const Vector2& p_motion_A, RID p_shape_B, const Transform2D& p_xform_B,
		const Vector2& p_motion_B, Vector2* r_results, int p_result_max,
		int& r_result_count);

	/* SPACE API */

	RID space_create();
	void space_set_active(RID p_space, bool p_active);
	bool space_is_active(RID p_space) const;

	void space_set_param(
		RID p_space, PS2DE::SpaceParameter p_param, real_t p_value);
	real_t space_get_param(RID p_space, PS2DE::SpaceParameter p_param) const;

	void space_set_debug_contacts(RID p_space, int p_max_contacts);
	Vector<Vector2> space_get_contacts(RID p_space) const;
	int space_get_contact_count(RID p_space) const;

	// this function only works on physics process, errors and returns null otherwise
	PhysicsDirectSpaceState2D* space_get_direct_state(RID p_space);

	/* AREA API */

	RID area_create();

	void area_set_space(RID p_area, RID p_space);
	RID area_get_space(RID p_area) const;

	void area_add_shape(RID p_area, RID p_shape,
		const Transform2D& p_transform = Transform2D(), bool p_disabled = false);
	void area_set_shape(RID p_area, int p_shape_idx, RID p_shape);
	void area_set_shape_transform(
		RID p_area, int p_shape_idx, const Transform2D& p_transform);

	int area_get_shape_count(RID p_area) const;
	RID area_get_shape(RID p_area, int p_shape_idx) const;
	Transform2D area_get_shape_transform(RID p_area, int p_shape_idx) const;

	void area_set_shape_disabled(RID p_area, int p_shape, bool p_disabled);

	void area_remove_shape(RID p_area, int p_shape_idx);
	void area_clear_shapes(RID p_area);

	void area_set_transform(RID p_area, const Transform2D& p_transform);

	Transform2D area_get_transform(RID p_area) const;
	void area_set_monitorable(RID p_area, bool p_monitorable);

	void area_set_collision_layer(RID p_area, uint32_t p_layer);
	uint32_t area_get_collision_layer(RID p_area) const;

	void area_set_collision_mask(RID p_area, uint32_t p_mask);
	uint32_t area_get_collision_mask(RID p_area) const;

	void area_set_pickable(RID p_area, bool p_pickable);

	/* BODY API */

	RID body_create();

	void body_set_space(RID p_body, RID p_space);
	RID body_get_space(RID p_body) const;

	void body_set_mode(RID p_body, PS2DE::BodyMode p_mode);
	PS2DE::BodyMode body_get_mode(RID p_body) const;

	void body_add_shape(RID p_body, RID p_shape,
		const Transform2D& p_transform = Transform2D(), bool p_disabled = false);
	void body_set_shape(RID p_body, int p_shape_idx, RID p_shape);
	void body_set_shape_transform(
		RID p_body, int p_shape_idx, const Transform2D& p_transform);

	int body_get_shape_count(RID p_body) const;
	RID body_get_shape(RID p_body, int p_shape_idx) const;
	Transform2D body_get_shape_transform(RID p_body, int p_shape_idx) const;

	void body_remove_shape(RID p_body, int p_shape_idx);
	void body_clear_shapes(RID p_body);

	void body_set_shape_disabled(RID p_body, int p_shape_idx, bool p_disabled);
	void body_set_shape_as_one_way_collision(RID p_body, int p_shape_idx, bool p_enable,
		real_t p_margin = 0, const Vector2& p_direction = Vector2(0, 1));

	void body_set_continuous_collision_detection_mode(
		RID p_body, PS2DE::CCDMode p_mode);
	PS2DE::CCDMode body_get_continuous_collision_detection_mode(RID p_body) const;

	void body_set_collision_layer(RID p_body, uint32_t p_layer);
	uint32_t body_get_collision_layer(RID p_body) const;

	void body_set_collision_mask(RID p_body, uint32_t p_mask);
	uint32_t body_get_collision_mask(RID p_body) const;

	void body_set_collision_priority(RID p_body, real_t p_priority);
	real_t body_get_collision_priority(RID p_body) const;

	void body_reset_mass_properties(RID p_body);

	void body_apply_central_impulse(RID p_body, const Vector2& p_impulse);
	void body_apply_torque_impulse(RID p_body, real_t p_torque);
	void body_apply_impulse(
		RID p_body, const Vector2& p_impulse, const Vector2& p_position = Vector2());

	void body_apply_central_force(RID p_body, const Vector2& p_force);
	void body_apply_force(
		RID p_body, const Vector2& p_force, const Vector2& p_position = Vector2());
	void body_apply_torque(RID p_body, real_t p_torque);

	void body_add_constant_central_force(RID p_body, const Vector2& p_force);
	void body_add_constant_force(
		RID p_body, const Vector2& p_force, const Vector2& p_position = Vector2());
	void body_add_constant_torque(RID p_body, real_t p_torque);

	void body_set_constant_force(RID p_body, const Vector2& p_force);
	Vector2 body_get_constant_force(RID p_body) const;

	void body_set_constant_torque(RID p_body, real_t p_torque);
	real_t body_get_constant_torque(RID p_body) const;

	void body_set_axis_velocity(RID p_body, const Vector2& p_axis_velocity);

	void body_add_collision_exception(RID p_body, RID p_body_b);
	void body_remove_collision_exception(RID p_body, RID p_body_b);
	void body_get_collision_exceptions(RID p_body, List<RID>* p_exceptions);

	void body_set_contacts_reported_depth_threshold(
		RID p_body, real_t p_threshold);
	real_t body_get_contacts_reported_depth_threshold(RID p_body) const;

	void body_set_omit_force_integration(RID p_body, bool p_omit);
	bool body_is_omitting_force_integration(RID p_body) const;

	void body_set_max_contacts_reported(RID p_body, int p_contacts);
	int body_get_max_contacts_reported(RID p_body) const;

	bool body_collide_shape(RID p_body, int p_body_shape, RID p_shape,
		const Transform2D& p_shape_xform, const Vector2& p_motion, Vector2* r_results,
		int p_result_max, int& r_result_count);

	void body_set_pickable(RID p_body, bool p_pickable);

	bool body_test_motion(RID p_body, const PS2DT::MotionParameters& p_parameters,
		PS2DT::MotionResult* r_result = nullptr);

	// this function only works on physics process, errors and returns null otherwise
	PhysicsDirectBodyState2D* body_get_direct_state(RID p_body);

	/* JOINT API */

	RID joint_create();

	void joint_clear(RID p_joint);

	void joint_set_param(RID p_joint, PS2DE::JointParam p_param, real_t p_value);
	real_t joint_get_param(RID p_joint, PS2DE::JointParam p_param) const;

	void joint_disable_collisions_between_bodies(
		RID p_joint, const bool p_disabled);
	bool joint_is_disabled_collisions_between_bodies(RID p_joint) const;

	void joint_make_pin(
		RID p_joint, const Vector2& p_anchor, RID p_body_a, RID p_body_b = RID());
	void joint_make_groove(RID p_joint, const Vector2& p_a_groove1,
		const Vector2& p_a_groove2, const Vector2& p_b_anchor, RID p_body_a, RID p_body_b);
	void joint_make_damped_spring(RID p_joint, const Vector2& p_anchor_a,
		const Vector2& p_anchor_b, RID p_body_a, RID p_body_b = RID());

	void pin_joint_set_flag(
		RID p_joint, PS2DE::PinJointFlag p_flag, bool p_enabled);
	bool pin_joint_get_flag(RID p_joint, PS2DE::PinJointFlag p_flag) const;
	void pin_joint_set_param(
		RID p_joint, PS2DE::PinJointParam p_param, real_t p_value);
	real_t pin_joint_get_param(RID p_joint, PS2DE::PinJointParam p_param) const;
	void damped_spring_joint_set_param(
		RID p_joint, PS2DE::DampedSpringParam p_param, real_t p_value);
	real_t damped_spring_joint_get_param(
		RID p_joint, PS2DE::DampedSpringParam p_param) const;

	PS2DE::JointType joint_get_type(RID p_joint) const;

	/* MISC */

	void free_rid(RID p_rid);
#ifndef DISABLE_DEPRECATED
	[[deprecated("Use `free_rid()` instead.")]] void free(RID p_rid) { free_rid(p_rid); }
#endif // DISABLE_DEPRECATED

	void set_active(bool p_active);
	void init();
	void step(real_t p_step);
	void sync();
	void flush_queries();
	void end_sync();
	void finish();

	bool is_flushing_queries() const { return flushing_queries; }

	int get_process_info(PS2DE::ProcessInfo p_info);

	explicit GodotPhysicsServer2D(bool p_using_threads = false);

	~GodotPhysicsServer2D()
	{
		finish();
	}
};
#endif // !VOLTAIRE_GAME_MODULE

#include "core/io/ip.h"
#include "core/math/vector2.h"
#include "core/os/os.h"
#include "core/string/ustring.h"
#include "core/math/vector2.h"
#include "core/io/ip.h"
#include "core/string/ustring.h"
#include "core/io/ip.h"
#include "core/io/ip.h"
#include "core/os/mutex.h"

class NavigationMeshSourceGeometryData2D : public Resource
{
public:
	RWLock geometry_rwlock;

	Vector<Vector<Vector2>> traversable_outlines;
	Vector<Vector<Vector2>> obstruction_outlines;

	Rect2 bounds;
	bool bounds_dirty = true;

	using ProjectedObstruction = Pair<Pair<Vector<float>, bool>, Pair<float, float>>;

	Vector<ProjectedObstruction> _projected_obstructions;

	void _set_traversable_outlines(const Vector<Vector<Vector2>>& p_traversable_outlines);
	const Vector<Vector<Vector2>>& _get_traversable_outlines() const;

	void _set_obstruction_outlines(const Vector<Vector<Vector2>>& p_obstruction_outlines);
	const Vector<Vector<Vector2>>& _get_obstruction_outlines() const;

	void _add_traversable_outline(const Vector<Vector2>& p_shape_outline);
	void _add_obstruction_outline(const Vector<Vector2>& p_shape_outline);

	// kept root node transform here on the geometry data
	// if we add this transform to all exposed functions we need to break comp on all functions
	// later when navmesh changes from global transform to relative to navregion but if it stays
	// here we can just remove it and change the internal functions only
	Transform2D root_node_transform;

	void add_traversable_outline(const PackedVector2Array& p_shape_outline);
	void add_obstruction_outline(const PackedVector2Array& p_shape_outline);

	bool has_data();
	void clear();
	void clear_projected_obstructions();

	void add_projected_obstruction(const Vector<Vector2>& p_vertices, bool p_carve);
	Vector<ProjectedObstruction> _get_projected_obstructions() const;

	void merge(const Ref<NavigationMeshSourceGeometryData2D>& p_other_geometry);

	void set_data(const Vector<Vector<Vector2>>& p_traversable_outlines,
		const Vector<Vector<Vector2>>& p_obstruction_outlines,
		Vector<ProjectedObstruction>& p_projected_obstructions);
	void get_data(Vector<Vector<Vector2>>& r_traversable_outlines,
		Vector<Vector<Vector2>>& r_obstruction_outlines,
		Vector<ProjectedObstruction>& r_projected_obstructions);

	Rect2 get_bounds();

	~NavigationMeshSourceGeometryData2D() { clear(); }
};

class NavigationPolygon : public Resource
{
	RWLock rwlock;

	Vector<Vector2> vertices;
	Vector<Vector<int>> polygons;
	Vector<Vector<Vector2>> outlines;

	mutable Rect2 item_rect;
	mutable bool rect_cache_dirty = true;

	Mutex navigation_mesh_generation;
	// Navigation mesh
	Ref<NavigationMesh> navigation_mesh;

	real_t cell_size = 1.0f;
	real_t border_size = 0.0f;

	Rect2 baking_rect;
	Vector2 baking_rect_offset;

protected:

public:
	NavigationPolygon();

#ifdef DEBUG_ENABLED
	Rect2 _edit_get_rect() const;
	bool _edit_is_selected_on_click(const Point2& p_point, double p_tolerance) const;
#endif // DEBUG_ENABLED

	enum SamplePartitionType
	{
		SAMPLE_PARTITION_CONVEX_PARTITION = 0,
		SAMPLE_PARTITION_TRIANGULATE,
		SAMPLE_PARTITION_MAX
	};

	enum ParsedGeometryType
	{
		PARSED_GEOMETRY_MESH_INSTANCES = 0,
		PARSED_GEOMETRY_STATIC_COLLIDERS,
		PARSED_GEOMETRY_BOTH,
		PARSED_GEOMETRY_MAX
	};

	enum SourceGeometryMode
	{
		SOURCE_GEOMETRY_ROOT_NODE_CHILDREN = 0,
		SOURCE_GEOMETRY_GROUPS_WITH_CHILDREN,
		SOURCE_GEOMETRY_GROUPS_EXPLICIT,
		SOURCE_GEOMETRY_MAX
	};

	real_t agent_radius = 10.0f;

	SamplePartitionType partition_type = SAMPLE_PARTITION_CONVEX_PARTITION;
	ParsedGeometryType parsed_geometry_type = PARSED_GEOMETRY_BOTH;
	uint32_t parsed_collision_mask = 0xFFFFFFFF;

	SourceGeometryMode source_geometry_mode = SOURCE_GEOMETRY_ROOT_NODE_CHILDREN;
	String source_geometry_group_name = "navigation_polygon_source_geometry_group";

	void set_vertices(const Vector<Vector2>& p_vertices);
	const Vector<Vector2>& get_vertices() const _LIFETIME_BOUND_;

	void add_polygon(const Vector<int>& p_polygon);
	int get_polygon_count() const;

	void add_outline(const Vector<Vector2>& p_outline);
	void add_outline_at_index(const Vector<Vector2>& p_outline, int p_index);
	void set_outline(int p_idx, const Vector<Vector2>& p_outline);
	Vector<Vector2> get_outline(int p_idx) const;
	void remove_outline(int p_idx);
	int get_outline_count() const;
	void set_outlines(const Vector<Vector<Vector2>>& p_outlines);
	Vector<Vector<Vector2>> get_outlines() const;

	void clear_outlines();
#ifndef DISABLE_DEPRECATED
	void make_polygons_from_outlines();
#endif // DISABLE_DEPRECATED

	void set_polygons(const Vector<Vector<int>>& p_polygons);
	Vector<Vector<int>> get_polygons() const;
	Vector<int> get_polygon(int p_idx);
	void clear_polygons();

	void set_sample_partition_type(SamplePartitionType p_value);
	SamplePartitionType get_sample_partition_type() const;

	void set_parsed_geometry_type(ParsedGeometryType p_geometry_type);
	ParsedGeometryType get_parsed_geometry_type() const;

	void set_parsed_collision_mask(uint32_t p_mask);
	uint32_t get_parsed_collision_mask() const;

	void set_parsed_collision_mask_value(int p_layer_number, bool p_value);
	bool get_parsed_collision_mask_value(int p_layer_number) const;

	void set_source_geometry_mode(SourceGeometryMode p_geometry_mode);
	SourceGeometryMode get_source_geometry_mode() const;

	void set_source_geometry_group_name(const String& p_group_name);
	String get_source_geometry_group_name() const;

	void set_agent_radius(real_t p_value);
	real_t get_agent_radius() const;

	Ref<NavigationMesh> get_navigation_mesh();

	void set_cell_size(real_t p_cell_size);
	real_t get_cell_size() const;

	void set_border_size(real_t p_value);
	real_t get_border_size() const;

	void set_baking_rect(const Rect2& p_rect);
	Rect2 get_baking_rect() const;

	void set_baking_rect_offset(const Vector2& p_rect_offset);
	Vector2 get_baking_rect_offset() const;

	void clear();

	void set_data(const Vector<Vector2>& p_vertices, const Vector<Vector<int>>& p_polygons);
	void set_data(const Vector<Vector2>& p_vertices, const Vector<Vector<int>>& p_polygons,
		const Vector<Vector<Vector2>>& p_outlines);
	void get_data(Vector<Vector2>& r_vertices, Vector<Vector<int>>& r_polygons);
	void get_data(Vector<Vector2>& r_vertices, Vector<Vector<int>>& r_polygons,
		Vector<Vector<Vector2>>& r_outlines);
};

namespace NavigationEnums2D {

enum PathfindingAlgorithm {
	PATHFINDING_ALGORITHM_ASTAR = 0,
};

enum PathPostProcessing {
	PATH_POSTPROCESSING_CORRIDORFUNNEL = 0,
	PATH_POSTPROCESSING_EDGECENTERED,
	PATH_POSTPROCESSING_NONE,
};

enum PathSegmentType {
	PATH_SEGMENT_TYPE_REGION = 0,
	PATH_SEGMENT_TYPE_LINK
};

enum PathMetadataFlags {
	PATH_INCLUDE_NONE = 0,
	PATH_INCLUDE_TYPES = 1,
	PATH_INCLUDE_RIDS = 2,
	PATH_INCLUDE_OWNERS = 4,
	PATH_INCLUDE_ALL = PATH_INCLUDE_TYPES | PATH_INCLUDE_RIDS | PATH_INCLUDE_OWNERS
};

} // namespace NavigationEnums2D

namespace NavigationDefaults2D {

// Rasterization.

// Same as in 3D but larger since 1px is treated as 1m.
constexpr float NAV_MESH_CELL_SIZE = 1.0f; // Must match ProjectSettings default 2D cell_size.
constexpr float NAV_MESH_CELL_SIZE_MIN = 0.01f;
constexpr const char *const NAV_MESH_CELL_SIZE_HINT = "0.001,100,0.001,or_greater";

// Map.

constexpr float EDGE_CONNECTION_MARGIN = 1.0f;
constexpr float LINK_CONNECTION_RADIUS = 4.0f;
constexpr int path_search_max_polygons = 4096;

// Agent.

constexpr float AVOIDANCE_AGENT_RADIUS = 10.0;
constexpr float AVOIDANCE_AGENT_MAX_SPEED = 100.0;
constexpr float AVOIDANCE_AGENT_TIME_HORIZON_AGENTS = 1.0;
constexpr float AVOIDANCE_AGENT_TIME_HORIZON_OBSTACLES = 0.0;
constexpr int AVOIDANCE_AGENT_MAX_NEIGHBORS = 10;
constexpr float AVOIDANCE_AGENT_NEIGHBOR_DISTANCE = 500.0;

} // namespace NavigationDefaults2D

class NavigationPathQueryParameters2D final : public RefCounted
{
public:
	enum PathfindingAlgorithm
	{
		PATHFINDING_ALGORITHM_ASTAR = NavigationEnums2D::PATHFINDING_ALGORITHM_ASTAR,
	};

	enum PathPostProcessing
	{
		PATH_POSTPROCESSING_CORRIDORFUNNEL = NavigationEnums2D::PATH_POSTPROCESSING_CORRIDORFUNNEL,
		PATH_POSTPROCESSING_EDGECENTERED = NavigationEnums2D::PATH_POSTPROCESSING_EDGECENTERED,
		PATH_POSTPROCESSING_NONE = NavigationEnums2D::PATH_POSTPROCESSING_NONE,
	};

	enum PathMetadataFlags
	{
		PATH_METADATA_INCLUDE_NONE = NavigationEnums2D::PathMetadataFlags::PATH_INCLUDE_NONE,
		PATH_METADATA_INCLUDE_TYPES = NavigationEnums2D::PathMetadataFlags::PATH_INCLUDE_TYPES,
		PATH_METADATA_INCLUDE_RIDS = NavigationEnums2D::PathMetadataFlags::PATH_INCLUDE_RIDS,
		PATH_METADATA_INCLUDE_OWNERS = NavigationEnums2D::PathMetadataFlags::PATH_INCLUDE_OWNERS,
		PATH_METADATA_INCLUDE_ALL = NavigationEnums2D::PathMetadataFlags::PATH_INCLUDE_ALL
	};

private:
	PathfindingAlgorithm pathfinding_algorithm = PATHFINDING_ALGORITHM_ASTAR;
	PathPostProcessing path_postprocessing = PATH_POSTPROCESSING_CORRIDORFUNNEL;
	RID map;
	Vector2 start_position;
	Vector2 target_position;
	uint32_t navigation_layers = 1;
	uint32_t metadata_flags = PATH_METADATA_INCLUDE_ALL;
	bool simplify_path = false;
	real_t simplify_epsilon = 0.0;

	LocalVector<RID> _excluded_regions;
	LocalVector<RID> _included_regions;

	float path_return_max_length = 0.0;
	float path_return_max_radius = 0.0;
	int path_search_max_polygons = NavigationDefaults2D::path_search_max_polygons;
	float path_search_max_distance = 0.0;

public:
	void set_pathfinding_algorithm(const PathfindingAlgorithm p_pathfinding_algorithm);
	PathfindingAlgorithm get_pathfinding_algorithm() const;

	void set_path_postprocessing(const PathPostProcessing p_path_postprocessing);
	PathPostProcessing get_path_postprocessing() const;

	void set_map(RID p_map);
	RID get_map() const;

	void set_start_position(const Vector2 p_start_position);
	Vector2 get_start_position() const;

	void set_target_position(const Vector2 p_target_position);
	Vector2 get_target_position() const;

	void set_navigation_layers(uint32_t p_navigation_layers);
	uint32_t get_navigation_layers() const;

	void set_metadata_flags(uint32_t p_flags);
	uint32_t get_metadata_flags() const;

	void set_simplify_path(bool p_enabled);
	bool get_simplify_path() const;

	void set_simplify_epsilon(real_t p_epsilon);
	real_t get_simplify_epsilon() const;

	void set_path_return_max_length(float p_length);
	float get_path_return_max_length() const;

	void set_path_return_max_radius(float p_radius);
	float get_path_return_max_radius() const;

	void set_path_search_max_polygons(int p_max_polygons);
	int get_path_search_max_polygons() const;

	void set_path_search_max_distance(float p_distance);
	float get_path_search_max_distance() const;
};

class NavigationPathQueryResult2D final : public RefCounted
{
	Vector<Vector2> path;
	Vector<int32_t> path_types;
	Vector<int64_t> path_owner_ids;
	float path_length = 0.0;

public:
	enum PathSegmentType
	{
		PATH_SEGMENT_TYPE_REGION = NavigationEnums2D::PathSegmentType::PATH_SEGMENT_TYPE_REGION,
		PATH_SEGMENT_TYPE_LINK = NavigationEnums2D::PathSegmentType::PATH_SEGMENT_TYPE_LINK,
	};

	void set_path(const Vector<Vector2>& p_path);
	const Vector<Vector2>& get_path() const;

	void set_path_types(const Vector<int32_t>& p_path_types);
	const Vector<int32_t>& get_path_types() const;

	void set_path_owner_ids(const Vector<int64_t>& p_path_owner_ids);
	const Vector<int64_t>& get_path_owner_ids() const;

	void set_path_length(float p_length);
	float get_path_length() const;

	void reset();

	void set_data(const LocalVector<Vector2>& p_path, const LocalVector<int32_t>& p_path_types,
		const LocalVector<RID>& p_path_rids, const LocalVector<int64_t>& p_path_owner_ids);
};

namespace NavigationServer2D
{
	inline BinaryMutex _thread_safe_mutex;
	enum ProcessInfo
	{
		INFO_ACTIVE_MAPS,
		INFO_REGION_COUNT,
		INFO_AGENT_COUNT,
		INFO_LINK_COUNT,
		INFO_POLYGON_COUNT,
		INFO_EDGE_COUNT,
		INFO_EDGE_MERGE_COUNT,
		INFO_EDGE_CONNECTION_COUNT,
		INFO_EDGE_FREE_COUNT,
		INFO_OBSTACLE_COUNT,
	};
	inline bool _initialized = false;
	inline bool active = true;
	inline bool debug_enabled = false;

#ifdef DEBUG_ENABLED
	inline bool debug_navigation_enable_agent_radius = false;
	inline bool debug_navigation_enable_obstacles = false;
	inline bool debug_dirty = true;
	inline bool debug_navigation_enabled = false;
	inline bool navigation_debug_dirty = true;
	inline bool debug_avoidance_enabled = false;
	inline bool avoidance_debug_dirty = true;

	inline Color debug_navigation_edge_connection_color = Color(1.0, 0.0, 1.0, 1.0);
	inline Color debug_navigation_geometry_edge_color = Color(0.5, 1.0, 1.0, 1.0);
	inline Color debug_navigation_geometry_face_color = Color(0.5, 1.0, 1.0, 0.4);
	inline Color debug_navigation_geometry_edge_disabled_color = Color(0.5, 0.5, 0.5, 1.0);
	inline Color debug_navigation_geometry_face_disabled_color = Color(0.5, 0.5, 0.5, 0.4);
	inline Color debug_navigation_link_connection_color = Color(1.0, 0.5, 1.0, 1.0);
	inline Color debug_navigation_link_connection_disabled_color = Color(0.5, 0.5, 0.5, 1.0);
	inline Color debug_navigation_agent_path_color = Color(1.0, 0.0, 0.0, 1.0);

	inline real_t debug_navigation_agent_path_point_size = 4.0;

	inline Color debug_navigation_avoidance_agents_radius_color = Color(1.0, 1.0, 0.0, 0.25);
	inline Color debug_navigation_avoidance_obstacles_radius_color = Color(1.0, 0.5, 0.0, 0.25);

	inline Color debug_navigation_avoidance_static_obstacle_pushin_face_color =
		Color(1.0, 0.0, 0.0, 0.0);
	inline Color debug_navigation_avoidance_static_obstacle_pushout_face_color =
		Color(1.0, 1.0, 0.0, 0.5);
	inline Color debug_navigation_avoidance_static_obstacle_pushin_edge_color =
		Color(1.0, 0.0, 0.0, 1.0);
	inline Color debug_navigation_avoidance_static_obstacle_pushout_edge_color =
		Color(1.0, 1.0, 0.0, 1.0);

	inline bool debug_navigation_enable_edge_connections = true;
	inline bool debug_navigation_enable_edge_lines = true;
	inline bool debug_navigation_enable_geometry_face_random_color = true;
	inline bool debug_navigation_enable_link_connections = true;
	inline bool debug_navigation_enable_agent_paths = true;

	inline bool debug_navigation_avoidance_enable_agents_radius = true;
	inline bool debug_navigation_avoidance_enable_obstacles_radius = true;
	inline bool debug_navigation_avoidance_enable_obstacles_static = true;
#endif // DEBUG_ENABLED

	/* SERVER LIFECYCLE */

	void initialize();
	void finalize();

	inline bool is_initialized() { return _initialized; }

	void set_active(bool p_active);
	void sync();
	void process(double p_delta_time);
	void physics_process(double p_delta_time);
	void free_rid(RID p_rid);

	int get_process_info(ProcessInfo p_info);

	/* MAP API */

	RID map_create();
	void map_set_active(RID p_map, bool p_active);
	bool map_is_active(RID p_map);

	void map_set_cell_size(RID p_map, real_t p_cell_size);
	real_t map_get_cell_size(RID p_map);

	void map_set_merge_rasterizer_cell_scale(RID p_map, float p_value);
	float map_get_merge_rasterizer_cell_scale(RID p_map);

	void map_set_use_edge_connections(RID p_map, bool p_enabled);
	bool map_get_use_edge_connections(RID p_map);

	void map_set_edge_connection_margin(RID p_map, real_t p_connection_margin);
	real_t map_get_edge_connection_margin(RID p_map);

	void map_set_link_connection_radius(RID p_map, real_t p_connection_radius);
	real_t map_get_link_connection_radius(RID p_map);

	Vector<Vector2> map_get_path(RID p_map, Vector2 p_origin, Vector2 p_destination,
		bool p_optimize, uint32_t p_navigation_layers = 1);
	Vector2 map_get_closest_point(RID p_map, const Vector2& p_point);
	RID map_get_closest_point_owner(RID p_map, const Vector2& p_point);

	void map_force_update(RID p_map);
	uint32_t map_get_iteration_id(RID p_map);

	void map_set_use_async_iterations(RID p_map, bool p_enabled);
	bool map_get_use_async_iterations(RID p_map);

	Vector2 map_get_random_point(RID p_map, uint32_t p_navigation_layers, bool p_uniformly);

	/* REGION API */

	RID region_create();
	uint32_t region_get_iteration_id(RID p_region);

	void region_set_use_async_iterations(RID p_region, bool p_enabled);
	bool region_get_use_async_iterations(RID p_region);

	void region_set_enabled(RID p_region, bool p_enabled);
	bool region_get_enabled(RID p_region);

	void region_set_use_edge_connections(RID p_region, bool p_enabled);
	bool region_get_use_edge_connections(RID p_region);

	void region_set_enter_cost(RID p_region, real_t p_enter_cost);
	real_t region_get_enter_cost(RID p_region);

	void region_set_travel_cost(RID p_region, real_t p_travel_cost);
	real_t region_get_travel_cost(RID p_region);

	bool region_owns_point(RID p_region, const Vector2& p_point);

	void region_set_map(RID p_region, RID p_map);
	RID region_get_map(RID p_region);

	void region_set_navigation_layers(RID p_region, uint32_t p_navigation_layers);
	uint32_t region_get_navigation_layers(RID p_region);

	void region_set_transform(RID p_region, Transform2D p_transform);
	Transform2D region_get_transform(RID p_region);

	void region_set_navigation_polygon(
		RID p_region, Ref<NavigationPolygon> p_navigation_polygon);

	int region_get_connections_count(RID p_region);
	Vector2 region_get_connection_pathway_start(RID p_region, int p_connection_id);
	Vector2 region_get_connection_pathway_end(RID p_region, int p_connection_id);

	Vector2 region_get_closest_point(RID p_region, const Vector2& p_point);
	Vector2 region_get_random_point(
		RID p_region, uint32_t p_navigation_layers, bool p_uniformly);
	Rect2 region_get_bounds(RID p_region);

	/* LINK API */

	RID link_create();
	uint32_t link_get_iteration_id(RID p_link);

	void link_set_map(RID p_link, RID p_map);
	RID link_get_map(RID p_link);

	void link_set_enabled(RID p_link, bool p_enabled);
	bool link_get_enabled(RID p_link);

	void link_set_bidirectional(RID p_link, bool p_bidirectional);
	bool link_is_bidirectional(RID p_link);

	void link_set_navigation_layers(RID p_link, uint32_t p_navigation_layers);
	uint32_t link_get_navigation_layers(RID p_link);

	void link_set_start_position(RID p_link, Vector2 p_position);
	Vector2 link_get_start_position(RID p_link);

	void link_set_end_position(RID p_link, Vector2 p_position);
	Vector2 link_get_end_position(RID p_link);

	void link_set_enter_cost(RID p_link, real_t p_enter_cost);
	real_t link_get_enter_cost(RID p_link);

	void link_set_travel_cost(RID p_link, real_t p_travel_cost);
	real_t link_get_travel_cost(RID p_link);

	/* AGENT API */

	RID agent_create();

	void agent_set_map(RID p_agent, RID p_map);
	RID agent_get_map(RID p_agent);

	void agent_set_paused(RID p_agent, bool p_paused);
	bool agent_get_paused(RID p_agent);

	void agent_set_avoidance_enabled(RID p_agent, bool p_enabled);
	bool agent_get_avoidance_enabled(RID p_agent);

	void agent_set_neighbor_distance(RID p_agent, real_t p_distance);
	real_t agent_get_neighbor_distance(RID p_agent);

	void agent_set_max_neighbors(RID p_agent, int p_count);
	int agent_get_max_neighbors(RID p_agent);

	void agent_set_time_horizon_agents(RID p_agent, real_t p_time_horizon);
	real_t agent_get_time_horizon_agents(RID p_agent);

	void agent_set_time_horizon_obstacles(RID p_agent, real_t p_time_horizon);
	real_t agent_get_time_horizon_obstacles(RID p_agent);

	void agent_set_radius(RID p_agent, real_t p_radius);
	real_t agent_get_radius(RID p_agent);

	void agent_set_max_speed(RID p_agent, real_t p_max_speed);
	real_t agent_get_max_speed(RID p_agent);

	void agent_set_velocity_forced(RID p_agent, Vector2 p_velocity);
	void agent_set_velocity(RID p_agent, Vector2 p_velocity);
	Vector2 agent_get_velocity(RID p_agent);

	void agent_set_position(RID p_agent, Vector2 p_position);
	Vector2 agent_get_position(RID p_agent);

	bool agent_is_map_changed(RID p_agent);
	bool agent_has_avoidance_callback(RID p_agent);

	void agent_set_avoidance_layers(RID p_agent, uint32_t p_layers);
	uint32_t agent_get_avoidance_layers(RID p_agent);

	void agent_set_avoidance_mask(RID p_agent, uint32_t p_mask);
	uint32_t agent_get_avoidance_mask(RID p_agent);

	void agent_set_avoidance_priority(RID p_agent, real_t p_priority);
	real_t agent_get_avoidance_priority(RID p_agent);

	/* OBSTACLE API */

	RID obstacle_create();

	void obstacle_set_avoidance_enabled(RID p_obstacle, bool p_enabled);
	bool obstacle_get_avoidance_enabled(RID p_obstacle);

	void obstacle_set_map(RID p_obstacle, RID p_map);
	RID obstacle_get_map(RID p_obstacle);

	void obstacle_set_paused(RID p_obstacle, bool p_paused);
	bool obstacle_get_paused(RID p_obstacle);

	void obstacle_set_radius(RID p_obstacle, real_t p_radius);
	real_t obstacle_get_radius(RID p_obstacle);

	void obstacle_set_velocity(RID p_obstacle, Vector2 p_velocity);
	Vector2 obstacle_get_velocity(RID p_obstacle);

	void obstacle_set_position(RID p_obstacle, Vector2 p_position);
	Vector2 obstacle_get_position(RID p_obstacle);

	void obstacle_set_vertices(RID p_obstacle, const Vector<Vector2>& p_vertices);
	Vector<Vector2> obstacle_get_vertices(RID p_obstacle);

	void obstacle_set_avoidance_layers(RID p_obstacle, uint32_t p_layers);
	uint32_t obstacle_get_avoidance_layers(RID p_obstacle);

	/* PATH QUERY & UTILITIES */

	void query_path(const Ref<NavigationPathQueryParameters2D>& p_query_parameters,
		Ref<NavigationPathQueryResult2D> p_query_result);
	Vector<Vector2> simplify_path(const Vector<Vector2>& p_path, real_t p_epsilon);

	/* DEBUG API */

	void set_debug_enabled(bool p_enabled);
	bool get_debug_enabled();

#ifdef DEBUG_ENABLED
	void set_debug_navigation_enabled(bool p_enabled);
	bool get_debug_navigation_enabled();

	void set_debug_avoidance_enabled(bool p_enabled);
	bool get_debug_avoidance_enabled();

	void set_debug_navigation_edge_connection_color(const Color& p_color);
	Color get_debug_navigation_edge_connection_color();

	void set_debug_navigation_geometry_face_color(const Color& p_color);
	Color get_debug_navigation_geometry_face_color();

	void set_debug_navigation_geometry_face_disabled_color(const Color& p_color);
	Color get_debug_navigation_geometry_face_disabled_color();

	void set_debug_navigation_geometry_edge_color(const Color& p_color);
	Color get_debug_navigation_geometry_edge_color();

	void set_debug_navigation_enable_obstacles(bool p_enable);
	bool get_debug_navigation_enable_obstacles();

	void set_debug_navigation_geometry_edge_disabled_color(const Color& p_color);
	Color get_debug_navigation_geometry_edge_disabled_color();

	void set_debug_navigation_link_connection_color(const Color& p_color);
	Color get_debug_navigation_link_connection_color();

	void set_debug_navigation_link_connection_disabled_color(const Color& p_color);
	Color get_debug_navigation_link_connection_disabled_color();

	void set_debug_navigation_enable_edge_connections(bool p_value);
	bool get_debug_navigation_enable_edge_connections();

	void set_debug_navigation_enable_geometry_face_random_color(bool p_value);
	bool get_debug_navigation_enable_geometry_face_random_color();

	void set_debug_navigation_enable_link_connections(bool p_enable);
	bool get_debug_navigation_enable_link_connections();

	void set_debug_navigation_enable_edge_lines(bool p_value);
	bool get_debug_navigation_enable_edge_lines();

	void set_debug_navigation_agent_path_color(const Color& p_color);
	Color get_debug_navigation_agent_path_color();

	void set_debug_navigation_enable_agent_radius(bool p_enable);
	bool get_debug_navigation_enable_agent_radius();

	void set_debug_navigation_enable_agent_paths(bool p_value);
	bool get_debug_navigation_enable_agent_paths();

	void set_debug_navigation_agent_path_point_size(real_t p_point_size);
	real_t get_debug_navigation_agent_path_point_size();

	void set_debug_navigation_avoidance_enable_agents_radius(bool p_value);
	bool get_debug_navigation_avoidance_enable_agents_radius();

	void set_debug_navigation_avoidance_enable_obstacles_radius(bool p_value);
	bool get_debug_navigation_avoidance_enable_obstacles_radius();

	void set_debug_navigation_avoidance_agents_radius_color(const Color& p_color);
	Color get_debug_navigation_avoidance_agents_radius_color();

	void set_debug_navigation_avoidance_obstacles_radius_color(const Color& p_color);
	Color get_debug_navigation_avoidance_obstacles_radius_color();

	void set_debug_navigation_avoidance_static_obstacle_pushin_face_color(
		const Color& p_color);
	Color get_debug_navigation_avoidance_static_obstacle_pushin_face_color();

	void set_debug_navigation_avoidance_static_obstacle_pushout_face_color(
		const Color& p_color);
	Color get_debug_navigation_avoidance_static_obstacle_pushout_face_color();

	void set_debug_navigation_avoidance_static_obstacle_pushin_edge_color(
		const Color& p_color);
	Color get_debug_navigation_avoidance_static_obstacle_pushin_edge_color();

	void set_debug_navigation_avoidance_static_obstacle_pushout_edge_color(
		const Color& p_color);
	Color get_debug_navigation_avoidance_static_obstacle_pushout_edge_color();

	void set_debug_navigation_avoidance_enable_obstacles_static(bool p_value);
	bool get_debug_navigation_avoidance_enable_obstacles_static();
#endif // DEBUG_ENABLED

	/* LIFECYCLE DISALLOWANCE */
} // namespace NavigationServer2D

#include "core/string/ustring.h"

// This file contains Heap which is used by both 2D and 3D navigation.


#ifdef CLIPPER2_ENABLED

class Node;

namespace NavMeshGenerator2D
{
	inline bool _initialized = false;

	extern Mutex baking_navmesh_mutex;
	extern Mutex generator_task_mutex;

	extern bool use_threads;
	extern bool baking_use_multiple_threads;
	extern bool baking_use_high_priority_threads;

	enum TaskStatus
	{
		BAKING_STARTED,
		BAKING_FINISHED,
		BAKING_FAILED,
		CALLBACK_DISPATCHED,
		CALLBACK_FAILED,
	};
	using NavMeshGeneratorTask2D = Pair<Pair<Ref<NavigationPolygon>, Ref<NavigationMeshSourceGeometryData2D>>, TaskStatus>;

	void generator_thread_bake(void* p_arg);

	extern HashSet<Ref<NavigationPolygon>> baking_navmeshes;

	void generator_parse_geometry_node(Ref<NavigationPolygon> p_navigation_mesh,
		Ref<NavigationMeshSourceGeometryData2D> p_source_geometry_data, Node* p_node,
		bool p_recurse_children);
	void generator_parse_source_geometry_data(Ref<NavigationPolygon> p_navigation_mesh,
		Ref<NavigationMeshSourceGeometryData2D> p_source_geometry_data, Node* p_root_node);
	void generator_bake_from_source_geometry_data(Ref<NavigationPolygon> p_navigation_mesh,
		Ref<NavigationMeshSourceGeometryData2D> p_source_geometry_data);

	void initialize();
	void finalize();
	_FORCE_INLINE_ bool is_initialized() { return _initialized; }

	void sync();
	void cleanup();
	void finish();

	bool is_baking(Ref<NavigationPolygon> p_navigation_polygon);
} // namespace NavMeshGenerator2D

#endif // CLIPPER2_ENABLED

// Plain non-virtual composed component for 2D collision state (shared by PhysicsBody2D and Area2D).
// Supports both inline ShapeSlots directly on the body/area and child CollisionShape2D/CollisionPolygon2D owners.
template <typename XformT, typename ShapeT>
using CollisionShapeSlotT = Pair<Pair<XformT, Ref<ShapeT>>, Pair<bool, uint32_t>>;

struct CollisionState2D {
	enum DisableMode {
		DISABLE_MODE_REMOVE,
		DISABLE_MODE_MAKE_STATIC,
		DISABLE_MODE_KEEP_ACTIVE,
	};

	using ShapeSlot = CollisionShapeSlotT<Transform2D, Shape2D>;

	using ShapeEntry = Pair<Ref<Shape2D>, int>;
	using ShapeData = std::tuple<Transform2D, Node*, Vector<ShapeEntry>, bool, bool, real_t, Vector2>;
	static inline ShapeData make_shape_data(Node *p_owner = nullptr) {
		return ShapeData(Transform2D(), p_owner, Vector<ShapeEntry>(), false, false, 0.0f, Vector2(0.0f, 1.0f));
	}

	RID rid;
	bool area = false;
	uint32_t collision_layer = 1;
	uint32_t collision_mask = 1;
	real_t collision_priority = 1.0f;
	uint32_t callback_lock = 0;
	bool pickable = false;
	DisableMode disable_mode = DISABLE_MODE_REMOVE;
	PS2DE::BodyMode body_mode = PS2DE::BODY_MODE_STATIC;
	bool only_update_transform_changes = false;

	int total_subshapes = 0;
	uint32_t next_owner_id = 1;
	RBMap<uint32_t, ShapeData> shapes;
	LocalVector<ShapeSlot> inline_shapes;

	void init(bool p_area, PS2DE::BodyMode p_mode = PS2DE::BODY_MODE_STATIC);
	void free_rid();

	_FORCE_INLINE_ void lock_callback() { callback_lock++; }
	_FORCE_INLINE_ void unlock_callback() {
		ERR_FAIL_COND(callback_lock == 0);
		callback_lock--;
	}

	void handle_notification(Node2D *p_owner, int p_what);
	void apply_disabled(Node2D *p_owner);
	void apply_enabled(Node2D *p_owner);
	void update_pickable(const Node2D *p_owner);
	void set_body_mode(const Node2D *p_owner, PS2DE::BodyMode p_mode);

	void set_collision_layer(uint32_t p_layer);
	void set_collision_mask(uint32_t p_mask);
	void set_collision_layer_value(int p_layer_number, bool p_value);
	bool get_collision_layer_value(int p_layer_number) const;
	void set_collision_mask_value(int p_layer_number, bool p_value);
	bool get_collision_mask_value(int p_layer_number) const;
	void set_collision_priority(real_t p_priority);
	void set_disable_mode(Node2D *p_owner, DisableMode p_mode);
	void set_pickable(const Node2D *p_owner, bool p_enabled);

	// Inline shape slots (no child CollisionShape2D node required).
	int add_inline_shape(const Ref<Shape2D> &p_shape, const Transform2D &p_xform = Transform2D(), bool p_disabled = false);
	void set_inline_shape(int p_index, const Ref<Shape2D> &p_shape);
	Ref<Shape2D> get_inline_shape(int p_index) const;
	void set_inline_shape_transform(int p_index, const Transform2D &p_xform);
	Transform2D get_inline_shape_transform(int p_index) const;
	void set_inline_shape_disabled(int p_index, bool p_disabled);
	bool is_inline_shape_disabled(int p_index) const;
	void remove_inline_shape(int p_index);
	void clear_inline_shapes();
	int get_inline_shape_count() const { return (int)inline_shapes.size(); }

	// Shape owner API (for inline slots & child CollisionShape2D / CollisionPolygon2D).
	uint32_t create_shape_owner(Node *p_owner = nullptr);
	void remove_shape_owner(uint32_t p_owner);
	void get_shape_owners(List<uint32_t> *r_owners) const;
	PackedInt32Array get_shape_owners_array() const;

	void shape_owner_set_transform(uint32_t p_owner, const Transform2D &p_transform);
	Transform2D shape_owner_get_transform(uint32_t p_owner) const;
	void shape_owner_set_disabled(uint32_t p_owner, bool p_disabled);
	bool is_shape_owner_disabled(uint32_t p_owner) const;
	void shape_owner_set_one_way_collision(uint32_t p_owner, bool p_enable);
	bool is_shape_owner_one_way_collision_enabled(uint32_t p_owner) const;
	void shape_owner_set_one_way_collision_margin(uint32_t p_owner, real_t p_margin);
	real_t get_shape_owner_one_way_collision_margin(uint32_t p_owner) const;
	void shape_owner_set_one_way_collision_direction(uint32_t p_owner, const Vector2 &p_direction);
	Vector2 get_shape_owner_one_way_collision_direction(uint32_t p_owner) const;

	void shape_owner_add_shape(uint32_t p_owner, Shape2D *rp_shape);
	int shape_owner_get_shape_count(uint32_t p_owner) const;
	Ref<Shape2D> shape_owner_get_shape(uint32_t p_owner, int p_shape) const;
	int shape_owner_get_shape_index(uint32_t p_owner, int p_shape) const;
	void shape_owner_remove_shape(uint32_t p_owner, int p_shape);
	void shape_owner_clear_shapes(uint32_t p_owner);
	uint32_t shape_find_owner(int p_shape_index) const;

	bool has_any_shapes() const { return !shapes.is_empty(); }
};

#include "core/string/ustring.h"

class Area2D : public Node2D {
public:
	enum SpaceOverride {
		SPACE_OVERRIDE_DISABLED,
		SPACE_OVERRIDE_COMBINE,
		SPACE_OVERRIDE_COMBINE_REPLACE,
		SPACE_OVERRIDE_REPLACE,
		SPACE_OVERRIDE_REPLACE_COMBINE
	};

	using DisableMode = CollisionState2D::DisableMode;

private:
	CollisionState2D collision_state;

	SpaceOverride gravity_space_override = SPACE_OVERRIDE_DISABLED;
	Vector2 gravity_vec = Vector2(0, 1);
	real_t gravity = 980.0f;
	bool gravity_is_point = false;
	real_t gravity_point_unit_distance = 0.0f;

	SpaceOverride linear_damp_space_override = SPACE_OVERRIDE_DISABLED;
	SpaceOverride angular_damp_space_override = SPACE_OVERRIDE_DISABLED;
	real_t linear_damp = 0.1f;
	real_t angular_damp = 1.0f;

	int priority = 0;

	bool monitoring = false;
	bool monitorable = false;
	bool locked = false;

	bool audio_bus_override = false;
	String audio_bus;

	void _clear_monitoring();

protected:
	void _notification(int p_what);
	VOLTAIRE_NOTIFICATION(Area2D, Node2D)

public:
	Area2D();
	~Area2D();

	virtual CollisionState2D *get_collision_state_2d() override { return &collision_state; }
	virtual const CollisionState2D *get_collision_state_2d() const override { return &collision_state; }

	_FORCE_INLINE_ RID get_rid() const { return collision_state.rid; }

	void set_collision_layer(uint32_t p_layer) { collision_state.set_collision_layer(p_layer); }
	uint32_t get_collision_layer() const { return collision_state.collision_layer; }
	void set_collision_mask(uint32_t p_mask) { collision_state.set_collision_mask(p_mask); }
	uint32_t get_collision_mask() const { return collision_state.collision_mask; }
	void set_collision_layer_value(int p_layer_number, bool p_value) { collision_state.set_collision_layer_value(p_layer_number, p_value); }
	bool get_collision_layer_value(int p_layer_number) const { return collision_state.get_collision_layer_value(p_layer_number); }
	void set_collision_mask_value(int p_layer_number, bool p_value) { collision_state.set_collision_mask_value(p_layer_number, p_value); }
	bool get_collision_mask_value(int p_layer_number) const { return collision_state.get_collision_mask_value(p_layer_number); }
	void set_disable_mode(DisableMode p_mode) { collision_state.set_disable_mode(this, p_mode); }
	DisableMode get_disable_mode() const { return collision_state.disable_mode; }
	void set_pickable(bool p_enabled) { collision_state.set_pickable(this, p_enabled); }
	bool is_pickable() const { return collision_state.pickable; }

	// Inline shape API.
	int add_inline_shape(const Ref<Shape2D> &p_shape, const Transform2D &p_xform = Transform2D(), bool p_disabled = false) {
		return collision_state.add_inline_shape(p_shape, p_xform, p_disabled);
	}
	void set_inline_shape(int p_index, const Ref<Shape2D> &p_shape) { collision_state.set_inline_shape(p_index, p_shape); }
	Ref<Shape2D> get_inline_shape(int p_index) const { return collision_state.get_inline_shape(p_index); }
	void remove_inline_shape(int p_index) { collision_state.remove_inline_shape(p_index); }
	void clear_inline_shapes() { collision_state.clear_inline_shapes(); }
	int get_inline_shape_count() const { return collision_state.get_inline_shape_count(); }

	void set_gravity_space_override_mode(SpaceOverride p_mode);
	SpaceOverride get_gravity_space_override_mode() const;

	void set_gravity_is_point(bool p_enabled);
	bool is_gravity_a_point() const;

	void set_gravity_point_unit_distance(real_t p_scale);
	real_t get_gravity_point_unit_distance() const;

	void set_gravity_point_center(const Vector2 &p_center);
	const Vector2 &get_gravity_point_center() const;

	void set_gravity_direction(const Vector2 &p_direction);
	const Vector2 &get_gravity_direction() const;

	void set_gravity(real_t p_gravity);
	real_t get_gravity() const;

	void set_linear_damp_space_override_mode(SpaceOverride p_mode);
	SpaceOverride get_linear_damp_space_override_mode() const;

	void set_angular_damp_space_override_mode(SpaceOverride p_mode);
	SpaceOverride get_angular_damp_space_override_mode() const;

	void set_linear_damp(real_t p_linear_damp);
	real_t get_linear_damp() const;

	void set_angular_damp(real_t p_angular_damp);
	real_t get_angular_damp() const;

	void set_priority(int p_priority);
	int get_priority() const;

	void set_monitoring(bool p_enable);
	bool is_monitoring() const;

	void set_monitorable(bool p_enable);
	bool is_monitorable() const;

	bool has_overlapping_bodies() const;
	bool has_overlapping_areas() const;

	bool overlaps_area(Node *rp_area) const;
	bool overlaps_body(Node *rp_body) const;

	void set_audio_bus_override(bool p_override);
	bool is_overriding_audio_bus() const;

	void set_audio_bus_name(const String &p_audio_bus);
	String get_audio_bus_name() const;

	virtual PackedStringArray get_configuration_warnings() const override;
};

class CollisionShape2D : public Node2D {
	Ref<Shape2D> shape;
	Rect2 rect = Rect2(-Point2(10, 10), Point2(20, 20));
	uint32_t owner_id = 0;
	CollisionState2D *collision_state = nullptr;
	bool disabled = false;
	bool one_way_collision = false;
	real_t one_way_collision_margin = 1.0f;
	Vector2 one_way_collision_direction = Vector2(0.0f, 1.0f);

	void _shape_changed();
	void _update_in_shape_owner(bool p_xform_only = false);

	Color debug_color = Color(0.0, 0.0, 0.0, 0.0);
	Color _get_default_debug_color() const;

protected:
	void _notification(int p_what);
	VOLTAIRE_NOTIFICATION(CollisionShape2D, Node2D)

#ifdef DEBUG_ENABLED
	bool _property_can_revert(const String &p_name) const;
#endif // DEBUG_ENABLED

public:
#ifdef DEBUG_ENABLED
	virtual bool _edit_is_selected_on_click(const Point2 &p_point, double p_tolerance) const override;
#else
	virtual bool _edit_is_selected_on_click(const Point2 &p_point, double p_tolerance) const;
#endif // DEBUG_ENABLED

	void set_shape(const Ref<Shape2D> &p_shape);
	Ref<Shape2D> get_shape() const;

	void set_disabled(bool p_disabled);
	bool is_disabled() const;

	void set_one_way_collision(bool p_enable);
	bool is_one_way_collision_enabled() const;

	void set_one_way_collision_margin(real_t p_margin);
	real_t get_one_way_collision_margin() const;

	void set_one_way_collision_direction(const Vector2 &p_direction);
	Vector2 get_one_way_collision_direction() const;

	void set_debug_color(const Color &p_color);
	Color get_debug_color() const;

	PackedStringArray get_configuration_warnings() const override;

	CollisionShape2D();
};

#include "core/io/ip.h"

class PhysicsBody2D;

class Joint2D;
class Skeleton2D;

class PhysicsBody2D : public Node2D {
public:
	enum BodyMode {
		MODE_STATIC,
		MODE_ANIMATABLE,
		MODE_CHARACTER,
		MODE_RIGID,
		MODE_PHYSICAL_BONE,
	};

	enum FreezeMode {
		FREEZE_MODE_STATIC,
		FREEZE_MODE_KINEMATIC,
	};

	enum CenterOfMassMode {
		CENTER_OF_MASS_MODE_AUTO,
		CENTER_OF_MASS_MODE_CUSTOM,
	};

	enum DampMode {
		DAMP_MODE_COMBINE,
		DAMP_MODE_REPLACE,
	};

	enum CCDMode {
		CCD_MODE_DISABLED,
		CCD_MODE_CAST_RAY,
		CCD_MODE_CAST_SHAPE,
	};

	enum MotionMode {
		MOTION_MODE_GROUNDED,
		MOTION_MODE_FLOATING,
	};

	enum PlatformOnLeave {
		PLATFORM_ON_LEAVE_ADD_VELOCITY,
		PLATFORM_ON_LEAVE_ADD_UPWARD_VELOCITY,
		PLATFORM_ON_LEAVE_DO_NOTHING,
	};

	using DisableMode = CollisionState2D::DisableMode;


private:
	BodyMode mode = MODE_STATIC;
	CollisionState2D collision_state;

	// Static / Animatable properties.
	Vector2 constant_linear_velocity;
	real_t constant_angular_velocity = 0.0f;
	bool sync_to_physics = true;
	Transform2D last_valid_transform;

	// Rigid / PhysicalBone properties.
	Ref<PhysicsMaterial> physics_material_override;
	bool can_sleep = true;
	bool lock_rotation = false;
	bool freeze = false;
	FreezeMode freeze_mode = FREEZE_MODE_STATIC;

	real_t mass = 1.0f;
	real_t inertia = 0.0f;
	CenterOfMassMode center_of_mass_mode = CENTER_OF_MASS_MODE_AUTO;
	Vector2 center_of_mass;
	real_t gravity_scale = 1.0f;

	DampMode linear_damp_mode = DAMP_MODE_COMBINE;
	DampMode angular_damp_mode = DAMP_MODE_COMBINE;
	real_t linear_damp = 0.0f;
	real_t angular_damp = 0.0f;

	Vector2 linear_velocity;
	real_t angular_velocity = 0.0f;
	bool sleeping = false;
	int max_contacts_reported = 0;
	int contact_count = 0;
	bool custom_integrator = false;
	CCDMode ccd_mode = CCD_MODE_DISABLED;

	// CharacterMover2D flattened fields.
	real_t cm_margin = 0.08f;
	MotionMode cm_motion_mode = MOTION_MODE_GROUNDED;
	PlatformOnLeave cm_platform_on_leave = PLATFORM_ON_LEAVE_ADD_VELOCITY;
	bool cm_floor_constant_speed = false;
	bool cm_floor_stop_on_slope = true;
	bool cm_floor_block_on_wall = true;
	bool cm_slide_on_ceiling = true;
	int cm_max_slides = 4;
	int cm_platform_layer = 0;
	real_t cm_floor_max_angle = Math::deg_to_rad((real_t)45.0);
	real_t cm_floor_snap_length = 1.0f;
	real_t cm_wall_min_slide_angle = Math::deg_to_rad((real_t)15.0);
	Vector2 cm_up_direction = Vector2(0.0f, -1.0f);
	uint32_t cm_platform_floor_layers = UINT32_MAX;
	uint32_t cm_platform_wall_layers = 0;
	Vector2 cm_velocity;
	Vector2 cm_floor_normal;
	Vector2 cm_platform_velocity;
	Vector2 cm_wall_normal;
	Vector2 cm_last_motion;
	Vector2 cm_previous_position;
	Vector2 cm_real_velocity;
	RID cm_platform_rid;
	bool cm_on_floor = false;
	bool cm_on_ceiling = false;
	bool cm_on_wall = false;
	Vector<PS2DT::MotionResult> cm_motion_results;
	// PhysicalBoneState2D flattened fields.
	Skeleton2D *pbs_parent_skeleton = nullptr;
	int pbs_bone2d_index = -1;
	NodePath pbs_bone2d_nodepath;
	bool pbs_follow_bone_when_simulating = false;
	Joint2D *pbs_child_joint = nullptr;
	bool pbs_auto_configure_joint = true;
	bool pbs_simulate_physics = false;
	bool pbs_internal_simulate_physics = false;

	void _apply_server_body_mode();
	void _reload_physics_characteristics();
	static void _body_state_changed_callback(void *p_instance, PhysicsDirectBodyState2D *p_state);
	void _body_state_changed(PhysicsDirectBodyState2D *p_state);

	void _position_at_bone2d();
	void _start_bone_physics_simulation();
	void _stop_bone_physics_simulation();

protected:
	void _notification(int p_what);
	VOLTAIRE_NOTIFICATION(PhysicsBody2D, Node2D)

public:
	PhysicsBody2D(BodyMode p_mode = MODE_STATIC);
	~PhysicsBody2D();

	void set_body_mode(BodyMode p_mode);
	BodyMode get_body_mode() const { return mode; }

	virtual CollisionState2D *get_collision_state_2d() override { return &collision_state; }
	virtual const CollisionState2D *get_collision_state_2d() const override { return &collision_state; }

	_FORCE_INLINE_ RID get_rid() const { return collision_state.rid; }

	// Collision state forwarding.
	void set_collision_layer(uint32_t p_layer) { collision_state.set_collision_layer(p_layer); }
	uint32_t get_collision_layer() const { return collision_state.collision_layer; }
	void set_collision_mask(uint32_t p_mask) { collision_state.set_collision_mask(p_mask); }
	uint32_t get_collision_mask() const { return collision_state.collision_mask; }
	void set_collision_layer_value(int p_layer_number, bool p_value) { collision_state.set_collision_layer_value(p_layer_number, p_value); }
	bool get_collision_layer_value(int p_layer_number) const { return collision_state.get_collision_layer_value(p_layer_number); }
	void set_collision_mask_value(int p_layer_number, bool p_value) { collision_state.set_collision_mask_value(p_layer_number, p_value); }
	bool get_collision_mask_value(int p_layer_number) const { return collision_state.get_collision_mask_value(p_layer_number); }
	void set_collision_priority(real_t p_priority) { collision_state.set_collision_priority(p_priority); }
	real_t get_collision_priority() const { return collision_state.collision_priority; }
	void set_disable_mode(DisableMode p_mode) { collision_state.set_disable_mode(this, p_mode); }
	DisableMode get_disable_mode() const { return collision_state.disable_mode; }
	void set_pickable(bool p_enabled) { collision_state.set_pickable(this, p_enabled); }
	bool is_pickable() const { return collision_state.pickable; }

	// Inline shape slots (direct collision shapes without child CollisionShape2D).
	int add_inline_shape(const Ref<Shape2D> &p_shape, const Transform2D &p_xform = Transform2D(), bool p_disabled = false) {
		return collision_state.add_inline_shape(p_shape, p_xform, p_disabled);
	}
	void set_inline_shape(int p_index, const Ref<Shape2D> &p_shape) { collision_state.set_inline_shape(p_index, p_shape); }
	Ref<Shape2D> get_inline_shape(int p_index) const { return collision_state.get_inline_shape(p_index); }
	void set_inline_shape_transform(int p_index, const Transform2D &p_xform) { collision_state.set_inline_shape_transform(p_index, p_xform); }
	Transform2D get_inline_shape_transform(int p_index) const { return collision_state.get_inline_shape_transform(p_index); }
	void set_inline_shape_disabled(int p_index, bool p_disabled) { collision_state.set_inline_shape_disabled(p_index, p_disabled); }
	bool is_inline_shape_disabled(int p_index) const { return collision_state.is_inline_shape_disabled(p_index); }
	void remove_inline_shape(int p_index) { collision_state.remove_inline_shape(p_index); }
	void clear_inline_shapes() { collision_state.clear_inline_shapes(); }
	int get_inline_shape_count() const { return collision_state.get_inline_shape_count(); }

	// Common PhysicsBody2D motion & exceptions.
	bool move_and_collide(const PS2DT::MotionParameters &p_parameters, PS2DT::MotionResult &r_result, bool p_test_only = false, bool p_cancel_sliding = true);
	bool test_move(const Transform2D &p_from, const Vector2 &p_motion, PS2DT::MotionResult *r_result = nullptr, real_t p_margin = 0.08f, bool p_recovery_as_collision = false);
	Vector2 get_gravity() const;
	void add_collision_exception_with(Node *rp_node);
	void remove_collision_exception_with(Node *rp_node);

	// Static / Animatable API.
	void set_physics_material_override(const Ref<PhysicsMaterial> &p_physics_material_override);
	Ref<PhysicsMaterial> get_physics_material_override() const { return physics_material_override; }
	void set_constant_linear_velocity(const Vector2 &p_vel);
	Vector2 get_constant_linear_velocity() const { return constant_linear_velocity; }
	void set_constant_angular_velocity(real_t p_vel);
	real_t get_constant_angular_velocity() const { return constant_angular_velocity; }
	void set_sync_to_physics(bool p_enable);
	bool is_sync_to_physics_enabled() const { return sync_to_physics; }

	// RigidBody API.
	void set_lock_rotation_enabled(bool p_lock_rotation);
	bool is_lock_rotation_enabled() const { return lock_rotation; }
	void set_freeze_enabled(bool p_freeze);
	bool is_freeze_enabled() const { return freeze; }
	void set_freeze_mode(FreezeMode p_freeze_mode);
	FreezeMode get_freeze_mode() const { return freeze_mode; }

	void set_mass(real_t p_mass);
	real_t get_mass() const { return mass; }
	void set_inertia(real_t p_inertia);
	real_t get_inertia() const { return inertia; }
	void set_center_of_mass_mode(CenterOfMassMode p_mode);
	CenterOfMassMode get_center_of_mass_mode() const { return center_of_mass_mode; }
	void set_center_of_mass(const Vector2 &p_center_of_mass);
	const Vector2 &get_center_of_mass() const { return center_of_mass; }

	void set_gravity_scale(real_t p_gravity_scale);
	real_t get_gravity_scale() const { return gravity_scale; }
	void set_linear_damp_mode(DampMode p_mode);
	DampMode get_linear_damp_mode() const { return linear_damp_mode; }
	void set_angular_damp_mode(DampMode p_mode);
	DampMode get_angular_damp_mode() const { return angular_damp_mode; }
	void set_linear_damp(real_t p_linear_damp);
	real_t get_linear_damp() const { return linear_damp; }
	void set_angular_damp(real_t p_angular_damp);
	real_t get_angular_damp() const { return angular_damp; }

	void set_linear_velocity(const Vector2 &p_velocity);
	Vector2 get_linear_velocity() const { return linear_velocity; }
	void set_axis_velocity(const Vector2 &p_axis);
	void set_angular_velocity(real_t p_velocity);
	real_t get_angular_velocity() const { return angular_velocity; }

	void set_use_custom_integrator(bool p_enable);
	bool is_using_custom_integrator() const { return custom_integrator; }
	void set_sleeping(bool p_sleeping);
	bool is_sleeping() const { return sleeping; }
	void set_can_sleep(bool p_active);
	bool is_able_to_sleep() const { return can_sleep; }
	void set_max_contacts_reported(int p_amount);
	int get_max_contacts_reported() const { return max_contacts_reported; }
	int get_contact_count() const { return contact_count; }
	void set_continuous_collision_detection_mode(CCDMode p_mode);
	CCDMode get_continuous_collision_detection_mode() const { return ccd_mode; }

	void apply_central_impulse(const Vector2 &p_impulse);
	void apply_impulse(const Vector2 &p_impulse, const Vector2 &p_position = Vector2());
	void apply_torque_impulse(real_t p_torque);
	void apply_central_force(const Vector2 &p_force);
	void apply_force(const Vector2 &p_force, const Vector2 &p_position = Vector2());
	void apply_torque(real_t p_torque);
	void add_constant_central_force(const Vector2 &p_force);
	void add_constant_force(const Vector2 &p_force, const Vector2 &p_position = Vector2());
	void add_constant_torque(real_t p_torque);
	void set_constant_force(const Vector2 &p_force);
	Vector2 get_constant_force() const;
	void set_constant_torque(real_t p_torque);
	real_t get_constant_torque() const;

	// CharacterMover2D API.
	bool move_and_slide();
	void apply_floor_snap();
	const Vector2 &get_velocity() const { return cm_velocity; }
	void set_velocity(const Vector2 &p_velocity) { cm_velocity = p_velocity; }
	const Vector2 &get_up_direction() const { return cm_up_direction; }
	void set_up_direction(const Vector2 &p_up_direction);
	bool is_on_floor() const { return cm_on_floor; }
	bool is_on_floor_only() const { return cm_on_floor && !cm_on_wall && !cm_on_ceiling; }
	bool is_on_wall() const { return cm_on_wall; }
	bool is_on_wall_only() const { return cm_on_wall && !cm_on_floor && !cm_on_ceiling; }
	bool is_on_ceiling() const { return cm_on_ceiling; }
	bool is_on_ceiling_only() const { return cm_on_ceiling && !cm_on_floor && !cm_on_wall; }
	const Vector2 &get_last_motion() const { return cm_last_motion; }
	Vector2 get_position_delta() const { return get_global_transform().columns[2] - cm_previous_position; }
	const Vector2 &get_floor_normal() const { return cm_floor_normal; }
	const Vector2 &get_wall_normal() const { return cm_wall_normal; }
	const Vector2 &get_real_velocity() const { return cm_real_velocity; }
	real_t get_floor_angle(const Vector2 &p_up_direction = Vector2(0.0f, -1.0f)) const;
	const Vector2 &get_platform_velocity() const { return cm_platform_velocity; }
	int get_slide_collision_count() const { return cm_motion_results.size(); }
	PS2DT::MotionResult get_slide_collision(int p_bounce) const;
	void set_safe_margin(real_t p_margin) { cm_margin = p_margin; }
	real_t get_safe_margin() const { return cm_margin; }
	void set_motion_mode(MotionMode p_mode) { cm_motion_mode = p_mode; }
	MotionMode get_motion_mode() const { return cm_motion_mode; }
	void set_platform_on_leave(PlatformOnLeave p_on_leave) { cm_platform_on_leave = p_on_leave; }
	PlatformOnLeave get_platform_on_leave() const { return cm_platform_on_leave; }
	void set_max_slides(int p_max_slides);
	int get_max_slides() const { return cm_max_slides; }
	void set_floor_max_angle(real_t p_radians) { cm_floor_max_angle = p_radians; }
	real_t get_floor_max_angle() const { return cm_floor_max_angle; }
	void set_floor_snap_length(real_t p_len);
	real_t get_floor_snap_length() const { return cm_floor_snap_length; }
	void set_wall_min_slide_angle(real_t p_radians) { cm_wall_min_slide_angle = p_radians; }
	real_t get_wall_min_slide_angle() const { return cm_wall_min_slide_angle; }

	// PhysicalBoneState2D API.
	Joint2D *get_joint() const { return pbs_child_joint; }
	bool get_auto_configure_joint() const { return pbs_auto_configure_joint; }
	void set_auto_configure_joint(bool p_auto_configure);
	void set_simulate_physics(bool p_simulate);
	bool get_simulate_physics() const { return pbs_simulate_physics; }
	bool is_simulating_physics() const { return pbs_internal_simulate_physics; }
	void set_bone2d_nodepath(const NodePath &p_nodepath) { pbs_bone2d_nodepath = p_nodepath; }
	NodePath get_bone2d_nodepath() const { return pbs_bone2d_nodepath; }
	void set_bone2d_index(int p_bone_idx) { pbs_bone2d_index = p_bone_idx; }
	int get_bone2d_index() const { return pbs_bone2d_index; }
	void set_follow_bone_when_simulating(bool p_follow);
	bool get_follow_bone_when_simulating() const { return pbs_follow_bone_when_simulating; }

	virtual PackedStringArray get_configuration_warnings() const override;
};

class Sprite2D : public Node2D
{
	Ref<Texture2D> texture;

#ifdef TOOLS_ENABLED
	bool dragging_to_resize_rect = false;
#endif // TOOLS_ENABLED

	bool centered = true;
	Point2 offset;

	bool hflip = false;
	bool vflip = false;
	bool region_enabled = false;
	Rect2 region_rect;
	bool region_filter_clip_enabled = false;

	int frame = 0;

	int vframes = 1;
	int hframes = 1;

	void _get_rects(Rect2& r_src_rect, Rect2& r_dst_rect, bool& r_filter_clip_enabled) const;
	Point2 _get_rect_offset(const Size2i& p_size) const;

	void _texture_changed();
	void _emit_region_rect_enabled();

protected:
	void _notification(int p_what);
	VOLTAIRE_NOTIFICATION(Sprite2D, Node2D)

public:
#ifdef DEBUG_ENABLED
	virtual bool _edit_is_selected_on_click(
		const Point2& p_point, double p_tolerance) const override;

	virtual Rect2 _edit_get_rect() const override;
	virtual bool _edit_use_rect() const override;
#endif // DEBUG_ENABLED

	bool is_pixel_opaque(const Point2& p_point) const;
	bool is_editor_region_rect_draggable() const;

	void set_texture(const Ref<Texture2D>& p_texture);
	Ref<Texture2D> get_texture() const;

	void set_centered(bool p_center);
	bool is_centered() const;

	void set_offset(const Point2& p_offset);
	Point2 get_offset() const;

	void set_flip_h(bool p_flip);
	bool is_flipped_h() const;

	void set_flip_v(bool p_flip);
	bool is_flipped_v() const;

	void set_region_enabled(bool p_enabled);
	bool is_region_enabled() const;

	void set_region_filter_clip_enabled(bool p_enabled);
	bool is_region_filter_clip_enabled() const;

	void set_region_rect(const Rect2& p_region_rect);
	Rect2 get_region_rect() const;

	void set_frame(int p_frame);
	int get_frame() const;

	void set_frame_coords(const Vector2i& p_coord);
	Vector2i get_frame_coords() const;

	void set_vframes(int p_amount);
	int get_vframes() const;

	void set_hframes(int p_amount);
	int get_hframes() const;

	Rect2 get_rect() const;
	virtual Rect2 get_anchorable_rect() const override;

	Sprite2D();
};

class NavigationPolygon;
class NavigationMeshSourceGeometryData2D;

class Polygon2D : public Node2D
{
	Vector<Vector2> polygon;
	Vector<Vector2> uv;
	Vector<Color> vertex_colors;
	int internal_vertices = 0;

	using Bone = Pair<NodePath, Vector<float>>;

	Vector<Bone> bone_weights;

	Color color = Color(1, 1, 1);
	Ref<Texture2D> texture;

	Size2 tex_scale = Vector2(1, 1);
	Vector2 tex_ofs;
	real_t tex_rot = 0.0;
	bool invert = false;
	real_t invert_border = 100.0;
	bool antialiased = false;

	Vector2 offset;
	mutable bool rect_cache_dirty = true;
	mutable Rect2 item_rect;

	NodePath skeleton;

	void _skeleton_bone_setup_changed();

	RID mesh;
	int last_len = 0;
	int last_index_count = 0;
	bool last_has_uv = false;
	bool last_has_color = false;
	bool last_has_bones = false;

protected:

public:
#ifdef TOOLS_ENABLED
	virtual void _edit_set_pivot(const Point2& p_pivot) override;
	virtual Point2 _edit_get_pivot() const override;
	virtual bool _edit_use_pivot() const override;
#endif // TOOLS_ENABLED

#ifdef DEBUG_ENABLED
	virtual Rect2 _edit_get_rect() const override;
	virtual bool _edit_use_rect() const override;

	virtual bool _edit_is_selected_on_click(
		const Point2& p_point, double p_tolerance) const override;
#endif // DEBUG_ENABLED

	void set_polygon(const Vector<Vector2>& p_polygon);
	Vector<Vector2> get_polygon() const;

	void set_internal_vertex_count(int p_count);
	int get_internal_vertex_count() const;

	void set_uv(const Vector<Vector2>& p_uv);
	Vector<Vector2> get_uv() const;

	void set_color(const Color& p_color);
	Color get_color() const;

	void set_vertex_colors(const Vector<Color>& p_colors);
	Vector<Color> get_vertex_colors() const;

	void set_texture(const Ref<Texture2D>& p_texture);
	Ref<Texture2D> get_texture() const;

	void set_texture_offset(const Vector2& p_offset);
	Vector2 get_texture_offset() const;

	void set_texture_rotation(real_t p_rot);
	real_t get_texture_rotation() const;

	void set_texture_scale(const Size2& p_scale);
	Size2 get_texture_scale() const;

	void set_invert(bool p_invert);
	bool get_invert() const;

	void set_antialiased(bool p_antialiased);
	bool get_antialiased() const;

	void set_invert_border(real_t p_invert_border);
	real_t get_invert_border() const;

	void set_offset(const Vector2& p_offset);
	Vector2 get_offset() const;

	void add_bone(
		const NodePath& p_path = NodePath(), const Vector<float>& p_weights = Vector<float>());
	int get_bone_count() const;
	NodePath get_bone_path(int p_index) const;
	const Vector<float>& get_bone_weights(int p_index) const _LIFETIME_BOUND_;
	void erase_bone(int p_idx);
	void clear_bones();
	void set_bone_weights(int p_index, const Vector<float>& p_weights);
	void set_bone_path(int p_index, const NodePath& p_path);

	void set_skeleton(const NodePath& p_skeleton);
	NodePath get_skeleton() const;

#ifndef NAVIGATION_2D_DISABLED
private:
	static RID _navmesh_source_geometry_parser;
#endif // NAVIGATION_2D_DISABLED

public:
#ifndef NAVIGATION_2D_DISABLED
	static void navmesh_parse_init();
	static void navmesh_parse_source_geometry(const Ref<NavigationPolygon>& p_navigation_mesh,
		Ref<NavigationMeshSourceGeometryData2D> p_source_geometry_data, Node* p_node);
#endif // NAVIGATION_2D_DISABLED

	Polygon2D();
	~Polygon2D();
};

#include "core/io/ip.h"

///////////////////////////////////////
// SkeletonModificationStack2D
///////////////////////////////////////

class Skeleton2D;
class SkeletonModification2D;
class Bone2D;

class SkeletonModificationStack2D : public Resource
{
	friend class Skeleton2D;
	friend class SkeletonModification2D;

protected:

public:
	Skeleton2D* skeleton = nullptr;
	bool is_setup = false;
	bool enabled = false;
	float strength = 1.0;

	enum EXECUTION_MODE
	{
		execution_mode_process,
		execution_mode_physics_process
	};

	Vector<Ref<SkeletonModification2D>> modifications;

	void setup();
	void execute(float p_delta, int p_execution_mode);

	bool editor_gizmo_dirty = false;
	void draw_editor_gizmos();
	void set_editor_gizmos_dirty(bool p_dirty);

	void enable_all_modifications(bool p_enable);
	Ref<SkeletonModification2D> get_modification(int p_mod_idx) const;
	void add_modification(Ref<SkeletonModification2D> p_mod);
	void delete_modification(int p_mod_idx);
	void set_modification(int p_mod_idx, Ref<SkeletonModification2D> p_mod);

	void set_modification_count(int p_count);
	int get_modification_count() const;

	void set_skeleton(Skeleton2D* p_skeleton);
	Skeleton2D* get_skeleton() const;

	bool get_is_setup() const;

	void set_enabled(bool p_enabled);
	bool get_enabled() const;

	void set_strength(float p_strength);
	float get_strength() const;

	SkeletonModificationStack2D();
};

class Bone2D;
class Node2D;

class SkeletonModification2D final : public Resource {
	friend class Skeleton2D;
	friend class Bone2D;

public:
	enum Type {
		MODIFICATION_NONE,
		MODIFICATION_LOOKAT,
		MODIFICATION_CCDIK,
		MODIFICATION_FABRIK,
		MODIFICATION_JIGGLE,
		MODIFICATION_TWOBONEIK,
		MODIFICATION_PHYSICALBONES,
		MODIFICATION_STACKHOLDER,
	};

	using JointData = std::tuple<int, NodePath, NodePath, bool, bool, float, float, bool, bool, bool, Vector2, bool, bool, float, float, float, bool, Vector2, Vector2, Vector2, Vector2, Vector2, Vector2, Vector2, bool>;
	static inline JointData make_joint_data() {
		return JointData(-1, NodePath(), NodePath(), false, false, 0.0f, float(Math::TAU), false, true, true, Vector2(), false, false, 3.0f, 0.75f, 0.75f, false, Vector2(0, 6.0f), Vector2(), Vector2(), Vector2(), Vector2(), Vector2(), Vector2(), false);
	}

private:
	Type modification_type = MODIFICATION_NONE;

	SkeletonModificationStack2D *stack = nullptr;
	int execution_mode = 0; // 0 = process
	NodePath target_node;

	bool enabled = true;
	bool is_setup = false;

	int bone_idx = -1;
	NodePath bone2d_node;
	float additional_rotation = 0.0f;
	bool enable_constraint = false;
	float constraint_angle_min = 0.0f;
	float constraint_angle_max = float(Math::TAU);
	bool constraint_angle_invert = false;
	bool constraint_in_localspace = true;
	Vector<JointData> chain;
	NodePath tip_node;
	Vector<Transform2D> transform_chain;
	float chain_tolerance = 0.01f;
	int chain_max_iterations = 10;
	Transform2D target_global_pose;
	Transform2D origin_global_pose;
	float stiffness = 3.0f;
	float mass = 0.75f;
	float damping = 0.75f;
	bool use_gravity = false;
	Vector2 gravity = Vector2(0, 6.0f);
	bool use_colliders = false;
	uint32_t collision_mask = 1;
	float target_minimum_distance = 0.0f;
	float target_maximum_distance = 0.0f;
	bool flip_bend_direction = false;
	NodePath joint_one_bone2d_node;
	int joint_one_bone_idx = -1;
	NodePath joint_two_bone2d_node;
	int joint_two_bone_idx = -1;
#ifdef TOOLS_ENABLED
	bool editor_draw_min_max = false;
#endif // TOOLS_ENABLED
	bool simulation_active = false;
	Ref<SkeletonModificationStack2D> held_modification_stack;

	void _alloc_mode_data(Type p_type);
	void _free_mode_data();
	void _ensure_mode(Type p_expected);

	SkeletonModification2D *_get_lookat() { return modification_type == MODIFICATION_LOOKAT ? this : nullptr; }
	const SkeletonModification2D *_get_lookat() const { return modification_type == MODIFICATION_LOOKAT ? this : nullptr; }
	SkeletonModification2D *_get_ccdik() { return modification_type == MODIFICATION_CCDIK ? this : nullptr; }
	const SkeletonModification2D *_get_ccdik() const { return modification_type == MODIFICATION_CCDIK ? this : nullptr; }
	SkeletonModification2D *_get_fabrik() { return modification_type == MODIFICATION_FABRIK ? this : nullptr; }
	const SkeletonModification2D *_get_fabrik() const { return modification_type == MODIFICATION_FABRIK ? this : nullptr; }
	SkeletonModification2D *_get_jiggle() { return modification_type == MODIFICATION_JIGGLE ? this : nullptr; }
	const SkeletonModification2D *_get_jiggle() const { return modification_type == MODIFICATION_JIGGLE ? this : nullptr; }
	SkeletonModification2D *_get_twoboneik() { return modification_type == MODIFICATION_TWOBONEIK ? this : nullptr; }
	const SkeletonModification2D *_get_twoboneik() const { return modification_type == MODIFICATION_TWOBONEIK ? this : nullptr; }
	SkeletonModification2D *_get_physicalbones() { return modification_type == MODIFICATION_PHYSICALBONES ? this : nullptr; }
	const SkeletonModification2D *_get_physicalbones() const { return modification_type == MODIFICATION_PHYSICALBONES ? this : nullptr; }
	SkeletonModification2D *_get_stackholder() { return modification_type == MODIFICATION_STACKHOLDER ? this : nullptr; }
	const SkeletonModification2D *_get_stackholder() const { return modification_type == MODIFICATION_STACKHOLDER ? this : nullptr; }

	Node2D *_resolve_node_2d(const NodePath &p_path) const;
	Bone2D *_resolve_bone_2d(const NodePath &p_path, int &r_bone_idx) const;

	void _execute_lookat(float p_delta);
	void _execute_ccdik(float p_delta);
	void _execute_ccdik_joint(int p_joint_idx, Node2D *p_target, Node2D *p_tip);
	void _execute_fabrik(float p_delta);
	void _fabrik_chain_backwards();
	void _fabrik_chain_forwards();
	void _execute_jiggle(float p_delta);
	void _execute_jiggle_joint(int p_joint_idx, Node2D *p_target, float p_delta);
	void _update_jiggle_joint_data();
	void _execute_twoboneik(float p_delta);
	void _execute_physicalbones(float p_delta);
	void _execute_stackholder(float p_delta);

	bool _print_execution_error(bool p_condition, const String &p_message);

	virtual void reset_state() override;

public:
	bool editor_draw_gizmo = false;

	SkeletonModification2D(Type p_type = MODIFICATION_NONE);
	~SkeletonModification2D();

	void set_modification_type(Type p_type);
	Type get_modification_type() const { return modification_type; }

	void _execute(float p_delta);
	void _setup_modification(SkeletonModificationStack2D *p_stack);
	void _draw_editor_gizmo();

	void set_editor_draw_gizmo(bool p_draw_gizmo);
	bool get_editor_draw_gizmo() const;

	void set_enabled(bool p_enabled);
	bool get_enabled() const;

	Ref<SkeletonModificationStack2D> get_modification_stack();
	void set_is_setup(bool p_setup);
	bool get_is_setup() const;

	void set_execution_mode(int p_mode);
	int get_execution_mode() const;

	float clamp_angle(float p_angle, float p_min_bound, float p_max_bound, bool p_invert_clamp = false);
	void editor_draw_angle_constraints(Bone2D *p_operation_bone, float p_min_bound, float p_max_bound, bool p_constraint_enabled, bool p_constraint_in_localspace, bool p_constraint_inverted);

	// Shared target node (LookAt, CCDIK, FABRIK, Jiggle, TwoBoneIK).
	void set_target_node(const NodePath &p_target_node);
	NodePath get_target_node() const;

	// LookAt accessors.
	void set_bone2d_node(const NodePath &p_target_node);
	NodePath get_bone2d_node() const;
	void set_bone_index(int p_idx);
	int get_bone_index() const;
	void set_additional_rotation(float p_rotation);
	float get_additional_rotation() const;
	void set_enable_constraint(bool p_constraint);
	bool get_enable_constraint() const;
	void set_constraint_angle_min(float p_angle_min);
	float get_constraint_angle_min() const;
	void set_constraint_angle_max(float p_angle_max);
	float get_constraint_angle_max() const;
	void set_constraint_angle_invert(bool p_invert);
	bool get_constraint_angle_invert() const;
	void set_constraint_in_localspace(bool p_constraint_in_localspace);
	bool get_constraint_in_localspace() const;

	// CCDIK accessors.
	void set_tip_node(const NodePath &p_tip_node);
	NodePath get_tip_node() const;
	int get_ccdik_data_chain_length() const;
	void set_ccdik_data_chain_length(int p_new_length);
	void set_ccdik_joint_bone2d_node(int p_joint_idx, const NodePath &p_target_node);
	NodePath get_ccdik_joint_bone2d_node(int p_joint_idx) const;
	void set_ccdik_joint_bone_index(int p_joint_idx, int p_bone_idx);
	int get_ccdik_joint_bone_index(int p_joint_idx) const;
	void set_ccdik_joint_rotate_from_joint(int p_joint_idx, bool p_rotate_from_joint);
	bool get_ccdik_joint_rotate_from_joint(int p_joint_idx) const;
	void set_ccdik_joint_enable_constraint(int p_joint_idx, bool p_constraint);
	bool get_ccdik_joint_enable_constraint(int p_joint_idx) const;
	void set_ccdik_joint_constraint_angle_min(int p_joint_idx, float p_angle_min);
	float get_ccdik_joint_constraint_angle_min(int p_joint_idx) const;
	void set_ccdik_joint_constraint_angle_max(int p_joint_idx, float p_angle_max);
	float get_ccdik_joint_constraint_angle_max(int p_joint_idx) const;
	void set_ccdik_joint_constraint_angle_invert(int p_joint_idx, bool p_invert);
	bool get_ccdik_joint_constraint_angle_invert(int p_joint_idx) const;
	void set_ccdik_joint_constraint_in_localspace(int p_joint_idx, bool p_constraint_in_localspace);
	bool get_ccdik_joint_constraint_in_localspace(int p_joint_idx) const;
	void set_ccdik_joint_editor_draw_gizmo(int p_joint_idx, bool p_draw_gizmo);
	bool get_ccdik_joint_editor_draw_gizmo(int p_joint_idx) const;

	// FABRIK accessors.
	int get_fabrik_data_chain_length() const;
	void set_fabrik_data_chain_length(int p_new_length);
	void set_fabrik_joint_bone2d_node(int p_joint_idx, const NodePath &p_target_node);
	NodePath get_fabrik_joint_bone2d_node(int p_joint_idx) const;
	void set_fabrik_joint_bone_index(int p_joint_idx, int p_bone_idx);
	int get_fabrik_joint_bone_index(int p_joint_idx) const;
	void set_fabrik_joint_magnet_position(int p_joint_idx, Vector2 p_magnet_position);
	Vector2 get_fabrik_joint_magnet_position(int p_joint_idx) const;
	void set_fabrik_joint_use_target_rotation(int p_joint_idx, bool p_use_target_rotation);
	bool get_fabrik_joint_use_target_rotation(int p_joint_idx) const;
	void set_chain_tolerance(float p_tolerance);
	float get_chain_tolerance() const;
	void set_chain_max_iterations(int p_iterations);
	int get_chain_max_iterations() const;

	// Jiggle accessors.
	void reset();
	void set_stiffness(float p_stiffness);
	float get_stiffness() const;
	void set_mass(float p_mass);
	float get_mass() const;
	void set_damping(float p_damping);
	float get_damping() const;
	void set_use_gravity(bool p_use_gravity);
	bool get_use_gravity() const;
	void set_gravity(Vector2 p_gravity);
	Vector2 get_gravity() const;
	void set_use_colliders(bool p_use_colliders);
	bool get_use_colliders() const;
	void set_collision_mask(int p_mask);
	int get_collision_mask() const;
	int get_jiggle_data_chain_length() const;
	void set_jiggle_data_chain_length(int p_new_length);
	void set_jiggle_joint_bone2d_node(int p_joint_idx, const NodePath &p_target_node);
	NodePath get_jiggle_joint_bone2d_node(int p_joint_idx) const;
	void set_jiggle_joint_bone_index(int p_joint_idx, int p_bone_idx);
	int get_jiggle_joint_bone_index(int p_joint_idx) const;
	void set_jiggle_joint_override(int p_joint_idx, bool p_override);
	bool get_jiggle_joint_override(int p_joint_idx) const;
	void set_jiggle_joint_stiffness(int p_joint_idx, float p_stiffness);
	float get_jiggle_joint_stiffness(int p_joint_idx) const;
	void set_jiggle_joint_mass(int p_joint_idx, float p_mass);
	float get_jiggle_joint_mass(int p_joint_idx) const;
	void set_jiggle_joint_damping(int p_joint_idx, float p_damping);
	float get_jiggle_joint_damping(int p_joint_idx) const;
	void set_jiggle_joint_use_gravity(int p_joint_idx, bool p_use_gravity);
	bool get_jiggle_joint_use_gravity(int p_joint_idx) const;
	void set_jiggle_joint_gravity(int p_joint_idx, Vector2 p_gravity);
	Vector2 get_jiggle_joint_gravity(int p_joint_idx) const;

	// TwoBoneIK accessors.
	void set_target_minimum_distance(float p_minimum_distance);
	float get_target_minimum_distance() const;
	void set_target_maximum_distance(float p_maximum_distance);
	float get_target_maximum_distance() const;
	void set_flip_bend_direction(bool p_flip_direction);
	bool get_flip_bend_direction() const;
	void set_joint_one_bone2d_node(const NodePath &p_node);
	NodePath get_joint_one_bone2d_node() const;
	void set_joint_one_bone_idx(int p_bone_idx);
	int get_joint_one_bone_idx() const;
	void set_joint_two_bone2d_node(const NodePath &p_node);
	NodePath get_joint_two_bone2d_node() const;
	void set_joint_two_bone_idx(int p_bone_idx);
	int get_joint_two_bone_idx() const;
#ifdef TOOLS_ENABLED
	void set_editor_draw_min_max(bool p_draw);
	bool get_editor_draw_min_max() const;
#endif // TOOLS_ENABLED

	// PhysicalBones accessors.
	int get_physical_bone_chain_length() const;
	void set_physical_bone_chain_length(int p_new_length);
	void set_physical_bone_node(int p_joint_idx, const NodePath &p_path);
	NodePath get_physical_bone_node(int p_joint_idx) const;
	void fetch_physical_bones();
	void start_simulation(const Vector<String> &p_bones = Vector<String>());
	void stop_simulation(const Vector<String> &p_bones = Vector<String>());

	// StackHolder accessors.
	void set_held_modification_stack(Ref<SkeletonModificationStack2D> p_held_stack);
	Ref<SkeletonModificationStack2D> get_held_modification_stack() const;
};

class Skeleton2D;

class Bone2D : public Node2D
{
	friend class Skeleton2D;
#ifdef TOOLS_ENABLED
#endif

	Bone2D* parent_bone = nullptr;
	Skeleton2D* skeleton = nullptr;
	Transform2D rest;

	bool autocalculate_length_and_angle = true;
	real_t length = 16;
	real_t bone_angle = 0;

	int skeleton_index = -1;

	void calculate_length_and_rotation();

#ifdef TOOLS_ENABLED
	RID editor_gizmo_rid;
	bool _editor_get_bone_shape(
		Vector<Vector2>* p_shape, Vector<Vector2>* p_outline_shape, Bone2D* p_other_bone);
	bool _editor_show_bone_gizmo = true;
#endif // TOOLS ENABLED

protected:

public:
	Transform2D cache_transform;
	bool copy_transform_to_cache = true;

	Transform2D get_rest() const;
	void apply_rest();
	Transform2D get_skeleton_rest() const;

	PackedStringArray get_configuration_warnings() const override;

	void set_autocalculate_length_and_angle(bool p_autocalculate);
	bool get_autocalculate_length_and_angle() const;
	void set_length(real_t p_length);
	real_t get_length() const;
	void set_bone_angle(real_t p_angle);
	real_t get_bone_angle() const;

	int get_index_in_skeleton() const;

#ifdef TOOLS_ENABLED
	void _editor_set_show_bone_gizmo(bool p_show_gizmo);
	bool _editor_get_show_bone_gizmo() const;
#endif // TOOLS_ENABLED

	Bone2D();
	~Bone2D();
};

class SkeletonModificationStack2D;

class Skeleton2D : public Node2D
{
	friend class Bone2D;
#ifdef TOOLS_ENABLED
#endif

	using Bone = std::tuple<Bone2D*, int, Transform2D, Transform2D, Transform2D, real_t, bool>;

	LocalVector<Bone> bones;

	bool bone_setup_dirty = true;
	void _make_bone_setup_dirty();
	void _update_bone_setup();

	bool transform_dirty = true;
	void _make_transform_dirty();
	void _update_transform();

	RID skeleton;

	Ref<SkeletonModificationStack2D> modification_stack;

	///////////////////////////////////////////////////////
	// INTERPOLATION
	Camera2D::Node2DInterpolationData _interpolation_data = {{}, {UINT32_MAX, false}};

	void _update_process_mode();
	void _ensure_update_interpolation_data();

protected:
	virtual void _physics_interpolated_changed() override;
	///////////////////////////////////////////////////////

	void _notification(int p_what);
	VOLTAIRE_NOTIFICATION(Skeleton2D, Node2D)

public:
	int get_bone_count() const;
	Bone2D* get_bone(int p_idx);

	RID get_skeleton() const;

	void set_bone_local_pose_override(
		int p_bone_idx, Transform2D p_override, real_t p_amount, bool p_persistent = true);
	Transform2D get_bone_local_pose_override(int p_bone_idx);

	Ref<SkeletonModificationStack2D> get_modification_stack() const;
	void set_modification_stack(Ref<SkeletonModificationStack2D> p_stack);
	void execute_modifications(real_t p_delta, int p_execution_mode);

	Skeleton2D();
	~Skeleton2D();
};

class Line2D : public Node2D
{
public:
	enum LineJointMode
	{
		LINE_JOINT_SHARP = 0,
		LINE_JOINT_BEVEL,
		LINE_JOINT_ROUND
	};

	enum LineCapMode
	{
		LINE_CAP_NONE = 0,
		LINE_CAP_BOX,
		LINE_CAP_ROUND
	};

	enum LineTextureMode
	{
		LINE_TEXTURE_NONE = 0,
		LINE_TEXTURE_TILE,
		LINE_TEXTURE_STRETCH
	};

#ifdef DEBUG_ENABLED
	virtual Rect2 _edit_get_rect() const override;
	virtual bool _edit_use_rect() const override;
	virtual bool _edit_is_selected_on_click(
		const Point2& p_point, double p_tolerance) const override;
#endif

	Line2D();

	void set_points(const Vector<Vector2>& p_points);
	Vector<Vector2> get_points() const;

	void set_point_position(int i, Vector2 pos);
	Vector2 get_point_position(int i) const;

	int get_point_count() const;

	void clear_points();

	void add_point(Vector2 pos, int atpos = -1);
	void remove_point(int i);

	void set_closed(bool p_closed);
	bool is_closed() const;

	void set_width(float width);
	float get_width() const;

	void set_curve(const Ref<Curve>& curve);
	Ref<Curve> get_curve() const;

	void set_default_color(Color color);
	Color get_default_color() const;

	void set_gradient(const Ref<Gradient>& gradient);
	Ref<Gradient> get_gradient() const;

	void set_texture(const Ref<Texture2D>& texture);
	Ref<Texture2D> get_texture() const;

	void set_texture_mode(const LineTextureMode mode);
	LineTextureMode get_texture_mode() const;

	void set_joint_mode(LineJointMode mode);
	LineJointMode get_joint_mode() const;

	void set_begin_cap_mode(LineCapMode mode);
	LineCapMode get_begin_cap_mode() const;

	void set_end_cap_mode(LineCapMode mode);
	LineCapMode get_end_cap_mode() const;

	void set_sharp_limit(float limit);
	float get_sharp_limit() const;

	void set_round_precision(int precision);
	int get_round_precision() const;

	void set_antialiased(bool p_antialiased);
	bool get_antialiased() const;

protected:
	void _notification(int p_what);
	VOLTAIRE_NOTIFICATION(Line2D, Node2D)
	void _draw();

private:
	void _gradient_changed();
	void _curve_changed();

private:
	Vector<Vector2> _points;
	LineJointMode _joint_mode = LINE_JOINT_SHARP;
	LineCapMode _begin_cap_mode = LINE_CAP_NONE;
	LineCapMode _end_cap_mode = LINE_CAP_NONE;
	bool _closed = false;
	float _width = 10.0;
	Ref<Curve> _curve;
	Color _default_color = Color(1, 1, 1);
	Ref<Gradient> _gradient;
	Ref<Texture2D> _texture;
	LineTextureMode _texture_mode = LINE_TEXTURE_NONE;
	float _sharp_limit = 2.f;
	int _round_precision = 8;
	bool _antialiased = false;
};

class OccluderPolygon2D : public Resource
{
public:
	enum CullMode
	{
		CULL_DISABLED,
		CULL_CLOCKWISE,
		CULL_COUNTER_CLOCKWISE
	};

private:
	RID occ_polygon;
	Vector<Vector2> polygon;
	bool closed = true;
	CullMode cull = CULL_DISABLED;

	mutable Rect2 item_rect;
	mutable bool rect_cache_dirty = true;

protected:

public:
#ifdef DEBUG_ENABLED
	virtual Rect2 _edit_get_rect() const;
	virtual bool _edit_is_selected_on_click(const Point2& p_point, double p_tolerance) const;
#endif // DEBUG_ENABLED
	void set_polygon(const Vector<Vector2>& p_polygon);
	Vector<Vector2> get_polygon() const;

	void set_closed(bool p_closed);
	bool is_closed() const;

	void set_cull_mode(CullMode p_mode);
	CullMode get_cull_mode() const;

	virtual RID get_rid() const override;
	OccluderPolygon2D();
	~OccluderPolygon2D();
};

class LightOccluder2D : public Node2D
{
	RID occluder;
	int mask = 1;
	Ref<OccluderPolygon2D> occluder_polygon;
	bool sdf_collision = false;
	void _poly_changed();

	virtual void _physics_interpolated_changed() override;

protected:

public:
#ifdef DEBUG_ENABLED
	virtual Rect2 _edit_get_rect() const override;
	virtual bool _edit_is_selected_on_click(
		const Point2& p_point, double p_tolerance) const override;
#endif // DEBUG_ENABLED

	void set_occluder_polygon(const Ref<OccluderPolygon2D>& p_polygon);
	Ref<OccluderPolygon2D> get_occluder_polygon() const;

	void set_occluder_light_mask(int p_mask);
	int get_occluder_light_mask() const;

	void set_as_sdf_collision(bool p_enable);
	bool is_set_as_sdf_collision() const;

	PackedStringArray get_configuration_warnings() const override;

	LightOccluder2D();
	~LightOccluder2D();
};

class Parallax2D : public Node2D
{
	static constexpr real_t DEFAULT_LIMIT = 10000000;

	String group_name;
	Size2 scroll_scale = Size2(1, 1);
	Point2 scroll_offset;
	Point2 screen_offset;
	Vector2 repeat_size;
	int repeat_times = 1;
	Point2 limit_begin = Point2(-DEFAULT_LIMIT, -DEFAULT_LIMIT);
	Point2 limit_end = Point2(DEFAULT_LIMIT, DEFAULT_LIMIT);
	Point2 autoscroll;
	bool follow_viewport = true;
	bool ignore_camera_scroll = false;

	void _update_process();
	void _update_repeat();
	void _update_scroll();

protected:
#ifdef TOOLS_ENABLED
	void _edit_set_position(const Point2& p_position) override;
#endif // TOOLS_ENABLED
	void _camera_moved(const Transform2D& p_transform, const Point2& p_screen_offset,
		const Point2& p_adj_screen_offset);
	void _notification(int p_what);
	VOLTAIRE_NOTIFICATION(Parallax2D, Node2D)

public:
	void set_scroll_scale(const Size2& p_scale);
	Size2 get_scroll_scale() const;

	void set_repeat_size(const Size2& p_repeat_size);
	Size2 get_repeat_size() const;

	void set_repeat_times(int p_repeat_times);
	int get_repeat_times() const;

	void set_autoscroll(const Point2& p_autoscroll);
	Point2 get_autoscroll() const;

	void set_scroll_offset(const Point2& p_offset);
	Point2 get_scroll_offset() const;

	void set_screen_offset(const Point2& p_offset);
	Point2 get_screen_offset() const;

	void set_limit_begin(const Point2& p_offset);
	Point2 get_limit_begin() const;

	void set_limit_end(const Point2& p_offset);
	Point2 get_limit_end() const;

	void set_follow_viewport(bool p_follow);
	bool get_follow_viewport();

	void set_ignore_camera_scroll(bool p_ignore);
	bool is_ignore_camera_scroll();

	Parallax2D() = default;
};

class ParallaxLayer : public Node2D
{
	Point2 orig_offset;
	Point2 orig_scale;
	Size2 motion_scale = Size2(1, 1);
	Vector2 motion_offset;
	Vector2 mirroring;
	void _update_mirroring();

protected:
	void _notification(int p_what);
	VOLTAIRE_NOTIFICATION(ParallaxLayer, Node2D)

public:
	void set_motion_offset(const Size2& p_offset);
	Size2 get_motion_offset() const;

	void set_motion_scale(const Size2& p_scale);
	Size2 get_motion_scale() const;

	void set_mirroring(const Size2& p_mirroring);
	Size2 get_mirroring() const;

	void set_base_offset_and_scale(const Point2& p_offset, real_t p_scale);

	PackedStringArray get_configuration_warnings() const override;
	ParallaxLayer() = default;
};

class Timer;

class Path2D : public Node2D
{
	Ref<Curve2D> curve;

	void _curve_changed();

#ifdef DEBUG_ENABLED
	RID debug_mesh_rid;
	RID debug_instance;

	void _debug_create();
	void _debug_update();
	void _debug_free();
#endif // DEBUG_ENABLED

protected:
	void _notification(int p_what);
	VOLTAIRE_NOTIFICATION(Path2D, Node2D)

public:
#ifdef DEBUG_ENABLED
	virtual Rect2 _edit_get_rect() const override;
	virtual bool _edit_use_rect() const override;
	virtual bool _edit_is_selected_on_click(
		const Point2& p_point, double p_tolerance) const override;
#endif

	void set_curve(const Ref<Curve2D>& p_curve);
	Ref<Curve2D> get_curve() const;
};

class PathFollow2D : public Node2D
{
private:
	Path2D* path = nullptr;
	real_t progress = 0.0;
	Timer* update_timer = nullptr;
	real_t h_offset = 0.0;
	real_t v_offset = 0.0;
	bool cubic = true;
	bool loop = true;
	bool rotates = true;

	void _update_transform();

protected:

public:
	void set_progress(real_t p_progress);
	real_t get_progress() const;

	void set_h_offset(real_t p_h_offset);
	real_t get_h_offset() const;

	void set_v_offset(real_t p_v_offset);
	real_t get_v_offset() const;

	void set_progress_ratio(real_t p_ratio);
	real_t get_progress_ratio() const;

	void set_loop(bool p_loop);
	bool has_loop() const;

	void set_rotation_enabled(bool p_enabled);
	bool is_rotation_enabled() const;

	void set_cubic_interpolation_enabled(bool p_enabled);
	bool is_cubic_interpolation_enabled() const;

	PackedStringArray get_configuration_warnings() const override;
};

class NavigationMeshSourceGeometryData2D;

class NavigationAgent2D final : public Node
{
	Node2D* agent_parent = nullptr;

	RID agent;
	RID map_override;

	bool avoidance_enabled = false;
	uint32_t avoidance_layers = 1;
	uint32_t avoidance_mask = 1;
	real_t avoidance_priority = 1.0;
	uint32_t navigation_layers = 1;
	NavigationPathQueryParameters2D::PathfindingAlgorithm pathfinding_algorithm =
		NavigationPathQueryParameters2D::PathfindingAlgorithm::PATHFINDING_ALGORITHM_ASTAR;
	NavigationPathQueryParameters2D::PathPostProcessing path_postprocessing =
		NavigationPathQueryParameters2D::PathPostProcessing::PATH_POSTPROCESSING_CORRIDORFUNNEL;
	uint32_t path_metadata_flags =
		NavigationPathQueryParameters2D::PathMetadataFlags::PATH_METADATA_INCLUDE_ALL;

	real_t path_desired_distance = 20.0;
	real_t target_desired_distance = 10.0;
	real_t radius = NavigationDefaults2D::AVOIDANCE_AGENT_RADIUS;
	real_t neighbor_distance = NavigationDefaults2D::AVOIDANCE_AGENT_NEIGHBOR_DISTANCE;
	int max_neighbors = NavigationDefaults2D::AVOIDANCE_AGENT_MAX_NEIGHBORS;
	real_t time_horizon_agents = NavigationDefaults2D::AVOIDANCE_AGENT_TIME_HORIZON_AGENTS;
	real_t time_horizon_obstacles = NavigationDefaults2D::AVOIDANCE_AGENT_TIME_HORIZON_OBSTACLES;
	real_t max_speed = NavigationDefaults2D::AVOIDANCE_AGENT_MAX_SPEED;
	real_t path_max_distance = 100.0;
	bool simplify_path = false;
	real_t simplify_epsilon = 0.0;
	float path_return_max_length = 0.0;
	float path_return_max_radius = 0.0;
	int path_search_max_polygons = NavigationDefaults2D::path_search_max_polygons;
	float path_search_max_distance = 0.0;

	Vector2 target_position;

	Ref<NavigationPathQueryParameters2D> navigation_query;
	Ref<NavigationPathQueryResult2D> navigation_result;
	int navigation_path_index = 0;

	Vector2 safe_velocity;

	Vector2 velocity;
	bool velocity_submitted = false;

	Vector2 velocity_forced;
	bool velocity_forced_submitted = false;

	bool target_position_submitted = false;

	bool target_reached = false;
	bool navigation_finished = true;
	bool last_waypoint_reached = false;

	bool debug_enabled = false;
	float debug_path_custom_point_size = 4.0;
	float debug_path_custom_line_width = -1.0;
	bool debug_use_custom = false;
	Color debug_path_custom_color = Color(1.0, 1.0, 1.0, 1.0);

#ifdef DEBUG_ENABLED
	bool debug_path_dirty = true;
	RID debug_path_instance;
#endif // DEBUG_ENABLED

protected:
	void _notification(int p_what);
	VOLTAIRE_NOTIFICATION(NavigationAgent2D, Node)

public:
	NavigationAgent2D();
	~NavigationAgent2D();

	RID get_rid() const { return agent; }

	void set_avoidance_enabled(bool p_enabled);
	bool get_avoidance_enabled() const;

	void set_agent_parent(Node* p_agent_parent);

	void set_navigation_layers(uint32_t p_navigation_layers);
	uint32_t get_navigation_layers() const;

	void set_navigation_layer_value(int p_layer_number, bool p_value);
	bool get_navigation_layer_value(int p_layer_number) const;

	void set_pathfinding_algorithm(
		const NavigationPathQueryParameters2D::PathfindingAlgorithm p_pathfinding_algorithm);

	NavigationPathQueryParameters2D::PathfindingAlgorithm get_pathfinding_algorithm() const
	{
		return pathfinding_algorithm;
	}

	void set_path_postprocessing(
		const NavigationPathQueryParameters2D::PathPostProcessing p_path_postprocessing);

	NavigationPathQueryParameters2D::PathPostProcessing get_path_postprocessing() const
	{
		return path_postprocessing;
	}

	void set_path_metadata_flags(uint32_t p_flags);

	uint32_t get_path_metadata_flags() const { return path_metadata_flags; }

	void set_navigation_map(RID p_navigation_map);
	RID get_navigation_map() const;

	void set_path_desired_distance(real_t p_dd);

	real_t get_path_desired_distance() const { return path_desired_distance; }

	void set_target_desired_distance(real_t p_dd);

	real_t get_target_desired_distance() const { return target_desired_distance; }

	void set_radius(real_t p_radius);

	real_t get_radius() const { return radius; }

	void set_neighbor_distance(real_t p_distance);

	real_t get_neighbor_distance() const { return neighbor_distance; }

	void set_max_neighbors(int p_count);

	int get_max_neighbors() const { return max_neighbors; }

	void set_time_horizon_agents(real_t p_time_horizon);

	real_t get_time_horizon_agents() const { return time_horizon_agents; }

	void set_time_horizon_obstacles(real_t p_time_horizon);

	real_t get_time_horizon_obstacles() const { return time_horizon_obstacles; }

	void set_max_speed(real_t p_max_speed);

	real_t get_max_speed() const { return max_speed; }

	void set_path_max_distance(real_t p_pmd);
	real_t get_path_max_distance();

	void set_target_position(Vector2 p_position);
	Vector2 get_target_position() const;

	void set_simplify_path(bool p_enabled);
	bool get_simplify_path() const;

	void set_simplify_epsilon(real_t p_epsilon);
	real_t get_simplify_epsilon() const;

	void set_path_return_max_length(float p_length);
	float get_path_return_max_length() const;

	void set_path_return_max_radius(float p_radius);
	float get_path_return_max_radius() const;

	void set_path_search_max_polygons(int p_max_polygons);
	int get_path_search_max_polygons() const;

	void set_path_search_max_distance(float p_distance);
	float get_path_search_max_distance() const;

	float get_path_length() const;

	Vector2 get_next_path_position();

	Ref<NavigationPathQueryResult2D> get_current_navigation_result() const
	{
		return navigation_result;
	}

	const Vector<Vector2>& get_current_navigation_path() const
	{
		return navigation_result->get_path();
	}

	int get_current_navigation_path_index() const { return navigation_path_index; }

	real_t distance_to_target() const;
	bool is_target_reached() const;
	bool is_target_reachable();
	bool is_navigation_finished();
	Vector2 get_final_position();

	void set_velocity(const Vector2 p_velocity);

	Vector2 get_velocity() { return velocity; }

	void set_velocity_forced(const Vector2 p_velocity);

	void _avoidance_done(Vector2 p_new_velocity);

	PackedStringArray get_configuration_warnings() const override;

	void set_avoidance_layers(uint32_t p_layers);
	uint32_t get_avoidance_layers() const;

	void set_avoidance_mask(uint32_t p_mask);
	uint32_t get_avoidance_mask() const;

	void set_avoidance_layer_value(int p_layer_number, bool p_value);
	bool get_avoidance_layer_value(int p_layer_number) const;

	void set_avoidance_mask_value(int p_mask_number, bool p_value);
	bool get_avoidance_mask_value(int p_mask_number) const;

	void set_avoidance_priority(real_t p_priority);
	real_t get_avoidance_priority() const;

	void set_debug_enabled(bool p_enabled);
	bool get_debug_enabled() const;

	void set_debug_use_custom(bool p_enabled);
	bool get_debug_use_custom() const;

	void set_debug_path_custom_color(Color p_color);
	Color get_debug_path_custom_color() const;

	void set_debug_path_custom_point_size(float p_point_size);
	float get_debug_path_custom_point_size() const;

	void set_debug_path_custom_line_width(float p_line_width);
	float get_debug_path_custom_line_width() const;

private:
	bool _is_target_reachable() const;
	Vector2 _get_final_position() const;

	void _update_navigation();
	void _advance_waypoints(const Vector2& p_origin);
	void _request_repath();

	bool _is_last_waypoint() const;
	void _move_to_next_waypoint();
	bool _is_within_waypoint_distance(const Vector2& p_origin) const;
	bool _is_within_target_distance(const Vector2& p_origin) const;

	void _trigger_waypoint_reached();
	void _transition_to_navigation_finished();
	void _transition_to_target_reached();

#ifdef DEBUG_ENABLED
	void _navigation_debug_changed();
	void _update_debug_path();
#endif // DEBUG_ENABLED
};

class NavigationLink2D final : public Node2D
{
	bool enabled = true;
	RID link;
	RID map_override;
	bool bidirectional = true;
	uint32_t navigation_layers = 1;
	Vector2 end_position;
	Vector2 start_position;
	real_t enter_cost = 0.0;
	real_t travel_cost = 1.0;

#ifdef DEBUG_ENABLED
	void _update_debug_mesh();
#endif // DEBUG_ENABLED

protected:
	void _notification(int p_what);
	VOLTAIRE_NOTIFICATION(NavigationLink2D, Node2D)

public:
#ifdef DEBUG_ENABLED
	Rect2 _edit_get_rect() const override;
	bool _edit_is_selected_on_click(
		const Point2& p_point, double p_tolerance) const override;
#endif // DEBUG_ENABLED
	RID get_rid() const;

	void set_enabled(bool p_enabled);

	bool is_enabled() const { return enabled; }

	void set_navigation_map(RID p_navigation_map);
	RID get_navigation_map() const;

	void set_bidirectional(bool p_bidirectional);

	bool is_bidirectional() const { return bidirectional; }

	void set_navigation_layers(uint32_t p_navigation_layers);

	uint32_t get_navigation_layers() const { return navigation_layers; }

	void set_navigation_layer_value(int p_layer_number, bool p_value);
	bool get_navigation_layer_value(int p_layer_number) const;

	void set_start_position(Vector2 p_position);

	Vector2 get_start_position() const { return start_position; }

	void set_end_position(Vector2 p_position);

	Vector2 get_end_position() const { return end_position; }

	void set_global_start_position(Vector2 p_position);
	Vector2 get_global_start_position() const;

	void set_global_end_position(Vector2 p_position);
	Vector2 get_global_end_position() const;

	void set_enter_cost(real_t p_enter_cost);

	real_t get_enter_cost() const { return enter_cost; }

	void set_travel_cost(real_t p_travel_cost);

	real_t get_travel_cost() const { return travel_cost; }

	PackedStringArray get_configuration_warnings() const override;

	NavigationLink2D();
	~NavigationLink2D();

private:
	void _link_enter_navigation_map();
	void _link_exit_navigation_map();
	void _link_update_transform();
};

class NavigationObstacle2D final : public Node2D
{
	RID obstacle;
	RID map_before_pause;
	RID map_override;
	RID map_current;

	real_t radius = 0.0;

	Vector<Vector2> vertices;
	bool vertices_are_clockwise = true;
	bool vertices_are_valid = true;

	bool avoidance_enabled = true;
	uint32_t avoidance_layers = 1;

	Transform2D previous_transform;

	Vector2 velocity;
	Vector2 previous_velocity;
	bool velocity_submitted = false;

	bool affect_navigation_mesh = false;
	bool carve_navigation_mesh = false;

#ifdef DEBUG_ENABLED
private:
	RID debug_canvas_item;
	RID debug_mesh_rid;

	void _update_fake_agent_radius_debug();
	void _update_static_obstacle_debug();
#endif // DEBUG_ENABLED

protected:
	void _notification(int p_what);
	VOLTAIRE_NOTIFICATION(NavigationObstacle2D, Node2D)

public:
	NavigationObstacle2D();
	~NavigationObstacle2D();

	RID get_rid() const { return obstacle; }

	void set_avoidance_enabled(bool p_enabled);
	bool get_avoidance_enabled() const;

	void set_navigation_map(RID p_navigation_map);
	RID get_navigation_map() const;

	void set_radius(real_t p_radius);

	real_t get_radius() const { return radius; }

	void set_vertices(const Vector<Vector2>& p_vertices);

	const Vector<Vector2>& get_vertices() const { return vertices; }

	bool are_vertices_clockwise() const { return vertices_are_clockwise; }

	bool are_vertices_valid() const { return vertices_are_valid; }

	void set_avoidance_layers(uint32_t p_layers);
	uint32_t get_avoidance_layers() const;

	void set_avoidance_mask(uint32_t p_mask);
	uint32_t get_avoidance_mask() const;

	void set_avoidance_layer_value(int p_layer_number, bool p_value);
	bool get_avoidance_layer_value(int p_layer_number) const;

	void set_velocity(const Vector2 p_velocity);

	Vector2 get_velocity() const { return velocity; }

	void _avoidance_done(Vector3 p_new_velocity); // Dummy

	void set_affect_navigation_mesh(bool p_enabled);
	bool get_affect_navigation_mesh() const;

	void set_carve_navigation_mesh(bool p_enabled);
	bool get_carve_navigation_mesh() const;

	PackedStringArray get_configuration_warnings() const override;

private:
	static RID _navmesh_source_geometry_parser;

public:
	static void navmesh_parse_init();
	static void navmesh_parse_source_geometry(const Ref<NavigationPolygon>& p_navigation_mesh,
		Ref<NavigationMeshSourceGeometryData2D> p_source_geometry_data, Node* p_node);

private:
	void _update_map(RID p_map);
	void _update_position(const Vector2 p_position);
	void _update_transform();
};

class NavigationRegion2D final : public Node2D
{
	bool enabled = true;
	bool use_edge_connections = true;

	RID region;
	RID map_override;
	uint32_t navigation_layers = 1;
	real_t enter_cost = 0.0;
	real_t travel_cost = 1.0;
	Ref<NavigationPolygon> navigation_polygon;

	void _navigation_polygon_changed();

	Rect2 bounds;

#ifdef DEBUG_ENABLED
private:
	RID debug_mesh_rid;
	RID debug_instance_rid;

	bool debug_mesh_dirty = true;

	void _set_debug_visible(bool p_visible);
	void _update_debug_mesh();
	void _update_debug_edge_connections_mesh();
	void _update_debug_baking_rect();
	void _navigation_map_changed(RID p_map);
	void _navigation_debug_changed();
#endif // DEBUG_ENABLED

protected:
	void _notification(int p_what);
	VOLTAIRE_NOTIFICATION(NavigationRegion2D, Node2D)

public:
#ifdef DEBUG_ENABLED
	Rect2 _edit_get_rect() const override;
	bool _edit_is_selected_on_click(
		const Point2& p_point, double p_tolerance) const override;
#endif // DEBUG_ENABLED
	RID get_rid() const;

	void set_enabled(bool p_enabled);
	bool is_enabled() const;

	void set_navigation_map(RID p_navigation_map);
	RID get_navigation_map() const;

	void set_use_edge_connections(bool p_enabled);
	bool get_use_edge_connections() const;

	void set_navigation_layers(uint32_t p_navigation_layers);
	uint32_t get_navigation_layers() const;

	void set_navigation_layer_value(int p_layer_number, bool p_value);
	bool get_navigation_layer_value(int p_layer_number) const;

	RID get_region_rid() const;

	void set_enter_cost(real_t p_enter_cost);
	real_t get_enter_cost() const;

	void set_travel_cost(real_t p_travel_cost);
	real_t get_travel_cost() const;

	void set_navigation_polygon(const Ref<NavigationPolygon>& p_navigation_polygon);
	Ref<NavigationPolygon> get_navigation_polygon() const;

	PackedStringArray get_configuration_warnings() const override;

	void bake_navigation_polygon(bool p_on_thread);
	void _bake_finished();
	bool is_baking() const;

	Rect2 get_bounds() const { return bounds; }

	NavigationRegion2D();
	~NavigationRegion2D();

private:
	void _update_bounds();
	void _region_enter_navigation_map();
	void _region_exit_navigation_map();
	void _region_update_transform();
};

#include "core/io/ip.h"
#include "core/string/ustring.h"
#include "core/io/ip.h"
#include "core/templates/rb_set.h"

#ifndef PHYSICS_2D_DISABLED

#endif // PHYSICS_2D_DISABLED

#ifndef NAVIGATION_2D_DISABLED

#endif // NAVIGATION_2D_DISABLED

#ifndef DISABLE_DEPRECATED
#endif

class ArrayMesh;
class TileMap;
class TileSetSource;
class TileSetAtlasSource;
class TileData;

union TileMapCell
{
	int16_t _i16[4];
	uint64_t _u64t;

	static uint32_t hash(const TileMapCell& p_hash) { return hash_one_uint64(p_hash._u64t); }

	TileMapCell(int p_source_id = -1, Vector2i p_atlas_coords = Vector2i(-1, -1),
		int p_alternative_tile = -1)
	{ // default are INVALID_SOURCE, INVALID_ATLAS_COORDS, INVALID_TILE_ALTERNATIVE
		_i16[0] = p_source_id;
		set_atlas_coords(p_atlas_coords);
		_i16[3] = p_alternative_tile;
	}

	Vector2i get_atlas_coords() const { return Vector2i(_i16[1], _i16[2]); }

	void set_atlas_coords(const Vector2i& r_coords)
	{
		_i16[1] = r_coords.x;
		_i16[2] = r_coords.y;
	}

	bool operator<(const TileMapCell& p_other) const
	{
		if (_i16[0] == p_other._i16[0]) {
			if (_i16[1] == p_other._i16[1]) {
				if (_i16[2] == p_other._i16[2]) {
					return _i16[3] < p_other._i16[3];
				}
				else {
					return _i16[2] < p_other._i16[2];
				}
			}
			else {
				return _i16[1] < p_other._i16[1];
			}
		}
		else {
			return _i16[0] < p_other._i16[0];
		}
	}

	bool operator!=(const TileMapCell& p_other) const
	{
		return !(_i16[0] == p_other._i16[0] && _i16[1] == p_other._i16[1] &&
				 _i16[2] == p_other._i16[2] && _i16[3] == p_other._i16[3]);
	}

	bool operator==(const TileMapCell& p_other) const
	{
		return _i16[0] == p_other._i16[0] && _i16[1] == p_other._i16[1] &&
			   _i16[2] == p_other._i16[2] && _i16[3] == p_other._i16[3];
	}
};

class TileMapPattern : public Resource
{
	Size2i size;
	HashMap<Vector2i, TileMapCell> pattern;

	void _set_tile_data(const Vector<int>& p_data);
	Vector<int> _get_tile_data() const;

public:
	void set_cell(const Vector2i& p_coords, int p_source_id, const Vector2i p_atlas_coords,
		int p_alternative_tile = 0);
	bool has_cell(const Vector2i& p_coords) const;
	void remove_cell(const Vector2i& p_coords, bool p_update_size = true);
	int get_cell_source_id(const Vector2i& p_coords) const;
	Vector2i get_cell_atlas_coords(const Vector2i& p_coords) const;
	int get_cell_alternative_tile(const Vector2i& p_coords) const;

	const HashMap<Vector2i, TileMapCell>& get_pattern() const { return pattern; }

	TypedArray<Vector2i> get_used_cells() const;

	Size2i get_size() const;
	void set_size(const Size2i& p_size);
	bool is_empty() const;

	void clear();
};

class TileSet : public Resource
{

public:
	static const int INVALID_SOURCE; // -1;

	enum CellNeighbor
	{
		CELL_NEIGHBOR_RIGHT_SIDE = 0,
		CELL_NEIGHBOR_RIGHT_CORNER,
		CELL_NEIGHBOR_BOTTOM_RIGHT_SIDE,
		CELL_NEIGHBOR_BOTTOM_RIGHT_CORNER,
		CELL_NEIGHBOR_BOTTOM_SIDE,
		CELL_NEIGHBOR_BOTTOM_CORNER,
		CELL_NEIGHBOR_BOTTOM_LEFT_SIDE,
		CELL_NEIGHBOR_BOTTOM_LEFT_CORNER,
		CELL_NEIGHBOR_LEFT_SIDE,
		CELL_NEIGHBOR_LEFT_CORNER,
		CELL_NEIGHBOR_TOP_LEFT_SIDE,
		CELL_NEIGHBOR_TOP_LEFT_CORNER,
		CELL_NEIGHBOR_TOP_SIDE,
		CELL_NEIGHBOR_TOP_CORNER,
		CELL_NEIGHBOR_TOP_RIGHT_SIDE,
		CELL_NEIGHBOR_TOP_RIGHT_CORNER,
		CELL_NEIGHBOR_MAX,
	};

	static const char* CELL_NEIGHBOR_ENUM_TO_TEXT[];

	enum TerrainMode
	{
		TERRAIN_MODE_MATCH_CORNERS_AND_SIDES = 0,
		TERRAIN_MODE_MATCH_CORNERS,
		TERRAIN_MODE_MATCH_SIDES,
	};

	enum TileShape
	{
		TILE_SHAPE_SQUARE,
		TILE_SHAPE_ISOMETRIC,
		TILE_SHAPE_HALF_OFFSET_SQUARE,
		TILE_SHAPE_HEXAGON,
	};

	enum TileLayout
	{
		TILE_LAYOUT_STACKED,
		TILE_LAYOUT_STACKED_OFFSET,
		TILE_LAYOUT_STAIRS_RIGHT,
		TILE_LAYOUT_STAIRS_DOWN,
		TILE_LAYOUT_DIAMOND_RIGHT,
		TILE_LAYOUT_DIAMOND_DOWN,
	};

	enum TileOffsetAxis
	{
		TILE_OFFSET_AXIS_HORIZONTAL,
		TILE_OFFSET_AXIS_VERTICAL,
	};


	class TerrainsPattern
	{
		bool valid = false;
		int terrain = -1;
		int bits[TileSet::CELL_NEIGHBOR_MAX] = {};
		bool is_valid_bit[TileSet::CELL_NEIGHBOR_MAX] = {};

		int not_empty_terrains_count = 0;

	public:
		bool is_valid() const;
		bool is_erase_pattern() const;

		bool operator<(const TerrainsPattern& p_terrains_pattern) const;
		bool operator==(const TerrainsPattern& p_terrains_pattern) const;

		bool operator!=(const TerrainsPattern& p_terrains_pattern) const
		{
			return !operator==(p_terrains_pattern);
		}

		void set_terrain(int p_terrain);
		int get_terrain() const;

		void set_terrain_peering_bit(TileSet::CellNeighbor p_peering_bit, int p_terrain);
		int get_terrain_peering_bit(TileSet::CellNeighbor p_peering_bit) const;

		TerrainsPattern(const TileSet* p_tile_set, int p_terrain_set);

		TerrainsPattern() {}
	};

private:
	// --- TileSet data ---
	// Basic shape and layout.
	TileShape tile_shape = TILE_SHAPE_SQUARE;
	TileLayout tile_layout = TILE_LAYOUT_STACKED;
	TileOffsetAxis tile_offset_axis = TILE_OFFSET_AXIS_HORIZONTAL;
	Size2i tile_size = Size2i(16, 16); // Size2(64, 64);

	// Rendering.
	bool uv_clipping = false;

	using OcclusionLayer = Pair<uint32_t, bool>;

	Vector<OcclusionLayer> occlusion_layers;

	Ref<ArrayMesh> tile_lines_mesh;
	Ref<ArrayMesh> tile_filled_mesh;
	mutable bool tile_meshes_dirty = true;

	// Terrains
	using Terrain = Pair<String, Color>;
	using TerrainSet = Pair<TerrainMode, Vector<Terrain>>;

	Vector<TerrainSet> terrain_sets;

	HashMap<TerrainMode, Ref<ArrayMesh>> terrain_meshes;
	HashMap<TerrainMode, HashMap<CellNeighbor, Ref<ArrayMesh>>> terrain_peering_bits_meshes;
	bool terrain_bits_meshes_dirty = true;

	LocalVector<RBMap<TileSet::TerrainsPattern, RBSet<TileMapCell>>>
		per_terrain_pattern_tiles; // Cached data.
	bool terrains_cache_dirty = true;
	void _update_terrains_cache();

	// Navigation
	Vector<uint32_t> navigation_layers;

	HashMap<String, int> custom_data_layers_by_name;

	// Per Atlas source data.
	HashMap<int, Ref<TileSetSource>> sources;
	Vector<int> source_ids;
	int next_source_id = 0;
	// ---------------------

	LocalVector<Ref<TileMapPattern>> patterns;

	void _compute_next_source_id();
	void _source_changed();

	// Tile proxies
	RBMap<int, int> source_level_proxies;

	// Helpers
	Vector<Point2> _get_square_terrain_polygon(Vector2i p_size);
	Vector<Point2> _get_square_corner_or_side_terrain_peering_bit_polygon(
		Vector2i p_size, TileSet::CellNeighbor p_bit);
	Vector<Point2> _get_square_corner_terrain_peering_bit_polygon(
		Vector2i p_size, TileSet::CellNeighbor p_bit);
	Vector<Point2> _get_square_side_terrain_peering_bit_polygon(
		Vector2i p_size, TileSet::CellNeighbor p_bit);

	Vector<Point2> _get_isometric_terrain_polygon(Vector2i p_size);
	Vector<Point2> _get_isometric_corner_or_side_terrain_peering_bit_polygon(
		Vector2i p_size, TileSet::CellNeighbor p_bit);
	Vector<Point2> _get_isometric_corner_terrain_peering_bit_polygon(
		Vector2i p_size, TileSet::CellNeighbor p_bit);
	Vector<Point2> _get_isometric_side_terrain_peering_bit_polygon(
		Vector2i p_size, TileSet::CellNeighbor p_bit);

	Vector<Point2> _get_half_offset_terrain_polygon(
		Vector2i p_size, float p_overlap, TileSet::TileOffsetAxis p_offset_axis);
	Vector<Point2> _get_half_offset_corner_or_side_terrain_peering_bit_polygon(Vector2i p_size,
		float p_overlap, TileSet::TileOffsetAxis p_offset_axis, TileSet::CellNeighbor p_bit);
	Vector<Point2> _get_half_offset_corner_terrain_peering_bit_polygon(Vector2i p_size,
		float p_overlap, TileSet::TileOffsetAxis p_offset_axis, TileSet::CellNeighbor p_bit);
	Vector<Point2> _get_half_offset_side_terrain_peering_bit_polygon(Vector2i p_size,
		float p_overlap, TileSet::TileOffsetAxis p_offset_axis, TileSet::CellNeighbor p_bit);

protected:
public:
	// --- Accessors for TileSet data ---

	// -- Shape and layout --
	void set_tile_shape(TileShape p_shape);
	TileShape get_tile_shape() const;
	void set_tile_layout(TileLayout p_layout);
	TileLayout get_tile_layout() const;
	void set_tile_offset_axis(TileOffsetAxis p_alignment);
	TileOffsetAxis get_tile_offset_axis() const;
	void set_tile_size(Size2i p_size);
	Size2i get_tile_size() const;

	// -- Sources management --
	int get_next_source_id() const;
	int get_source_count() const;
	int get_source_id(int p_index) const;
	int add_source(Ref<TileSetSource> p_tile_set_source, int p_source_id_override = -1);
	void set_source_id(int p_source_id, int p_new_id);
	void remove_source(int p_source_id);
	void remove_source_ptr(TileSetSource* p_tile_set_source); // Not exposed
	bool has_source(int p_source_id) const;
	Ref<TileSetSource> get_source(int p_source_id) const;

	// Rendering
	void set_uv_clipping(bool p_uv_clipping);
	bool is_uv_clipping() const;

	int get_occlusion_layers_count() const;
	void add_occlusion_layer(int p_index = -1);
	void move_occlusion_layer(int p_from_index, int p_to_pos);
	void remove_occlusion_layer(int p_index);
	void set_occlusion_layer_light_mask(int p_layer_index, int p_light_mask);
	int get_occlusion_layer_light_mask(int p_layer_index) const;
	void set_occlusion_layer_sdf_collision(int p_layer_index, bool p_sdf_collision);
	bool get_occlusion_layer_sdf_collision(int p_layer_index) const;

#ifndef PHYSICS_2D_DISABLED
	// Physics
	int get_physics_layers_count() const;
	void add_physics_layer(int p_index = -1);
	void move_physics_layer(int p_from_index, int p_to_pos);
	void remove_physics_layer(int p_index);
	void set_physics_layer_collision_layer(int p_layer_index, uint32_t p_layer);
	uint32_t get_physics_layer_collision_layer(int p_layer_index) const;
	void set_physics_layer_collision_mask(int p_layer_index, uint32_t p_mask);
	uint32_t get_physics_layer_collision_mask(int p_layer_index) const;
	void set_physics_layer_collision_priority(int p_layer_index, real_t p_priority);
	real_t get_physics_layer_collision_priority(int p_layer_index) const;
	void set_physics_layer_physics_material(
		int p_layer_index, Ref<PhysicsMaterial> p_physics_material);
	Ref<PhysicsMaterial> get_physics_layer_physics_material(int p_layer_index) const;
#endif // PHYSICS_2D_DISABLED

	// Terrain sets
	int get_terrain_sets_count() const;
	void add_terrain_set(int p_index = -1);
	void move_terrain_set(int p_from_index, int p_to_pos);
	void remove_terrain_set(int p_index);
	void set_terrain_set_mode(int p_terrain_set, TerrainMode p_terrain_mode);
	TerrainMode get_terrain_set_mode(int p_terrain_set) const;

	// Terrains
	int get_terrains_count(int p_terrain_set) const;
	void add_terrain(int p_terrain_set, int p_index = -1);
	void move_terrain(int p_terrain_set, int p_from_index, int p_to_pos);
	void remove_terrain(int p_terrain_set, int p_index);
	void clear_terrains(int p_terrain_set);
	void set_terrain_name(int p_terrain_set, int p_terrain_index, String p_name);
	String get_terrain_name(int p_terrain_set, int p_terrain_index) const;
	void set_terrain_color(int p_terrain_set, int p_terrain_index, Color p_color);
	Color get_terrain_color(int p_terrain_set, int p_terrain_index) const;
	bool is_valid_terrain_peering_bit_for_mode(
		TileSet::TerrainMode p_terrain_mode, TileSet::CellNeighbor p_peering_bit) const;
	bool is_valid_terrain_peering_bit(int p_terrain_set, TileSet::CellNeighbor p_peering_bit) const;

#ifndef NAVIGATION_2D_DISABLED
	// Navigation
	int get_navigation_layers_count() const;
	void add_navigation_layer(int p_index = -1);
	void move_navigation_layer(int p_from_index, int p_to_pos);
	void remove_navigation_layer(int p_index);
	void set_navigation_layer_layers(int p_layer_index, uint32_t p_layers);
	uint32_t get_navigation_layer_layers(int p_layer_index) const;
	void set_navigation_layer_layer_value(int p_layer_index, int p_layer_number, bool p_value);
	bool get_navigation_layer_layer_value(int p_layer_index, int p_layer_number) const;
#endif // NAVIGATION_2D_DISABLED

	// Custom data
	int get_custom_data_layers_count() const;
	void add_custom_data_layer(int p_index = -1);
	void move_custom_data_layer(int p_from_index, int p_to_pos);
	void remove_custom_data_layer(int p_index);
	int get_custom_data_layer_by_name(String p_value) const;
	void set_custom_data_layer_name(int p_layer_id, String p_value);
	bool has_custom_data_layer_by_name(const String& p_value) const;
	String get_custom_data_layer_name(int p_layer_id) const;

	// Tiles proxies.
	void set_source_level_tile_proxy(int p_source_from, int p_source_to);
	int get_source_level_tile_proxy(int p_source_from);
	bool has_source_level_tile_proxy(int p_source_from);
	void remove_source_level_tile_proxy(int p_source_from);

	void set_coords_level_tile_proxy(
		int p_source_from, Vector2i p_coords_from, int p_source_to, Vector2i p_coords_to);
	bool has_coords_level_tile_proxy(int p_source_from, Vector2i p_coords_from);
	void remove_coords_level_tile_proxy(int p_source_from, Vector2i p_coords_from);

	void set_alternative_level_tile_proxy(int p_source_from, Vector2i p_coords_from,
		int p_alternative_from, int p_source_to, Vector2i p_coords_to, int p_alternative_to);
	bool has_alternative_level_tile_proxy(
		int p_source_from, Vector2i p_coords_from, int p_alternative_from);
	void remove_alternative_level_tile_proxy(
		int p_source_from, Vector2i p_coords_from, int p_alternative_from);

	void cleanup_invalid_tile_proxies();
	void clear_tile_proxies();

	// Patterns.
	int add_pattern(Ref<TileMapPattern> p_pattern, int p_index = -1);
	Ref<TileMapPattern> get_pattern(int p_index);
	void remove_pattern(int p_index);
	int get_patterns_count();

	// Terrains.
	RBSet<TerrainsPattern> get_terrains_pattern_set(int p_terrain_set);
	RBSet<TileMapCell> get_tiles_for_terrains_pattern(
		int p_terrain_set, TerrainsPattern p_terrain_tile_pattern);
	TileMapCell get_random_tile_from_terrains_pattern(
		int p_terrain_set, TerrainsPattern p_terrain_tile_pattern);

	// Helpers
	Vector<Vector2> get_tile_shape_polygon() const;
	void draw_tile_shape(CanvasItem* p_canvas_item, Transform2D p_transform, Color p_color,
		bool p_filled = false, Ref<Texture2D> p_texture = Ref<Texture2D>()) const;

	// Used by TileMap/TileMapLayer
	Vector2 map_to_local(const Vector2i& p_pos) const;
	Vector2i local_to_map(const Vector2& p_pos) const;
	bool is_existing_neighbor(TileSet::CellNeighbor p_cell_neighbor) const;
	Vector2i get_neighbor_cell(
		const Vector2i& p_coords, TileSet::CellNeighbor p_cell_neighbor) const;
	TypedArray<Vector2i> get_surrounding_cells(const Vector2i& p_coords) const;
	Vector2i map_pattern(const Vector2i& p_position_in_tilemap, const Vector2i& p_coords_in_pattern,
		Ref<TileMapPattern> p_pattern) const;
	void draw_cells_outline(CanvasItem* p_canvas_item, const RBSet<Vector2i>& p_cells,
		Color p_color, Transform2D p_transform = Transform2D()) const;

	Vector<Point2> get_terrain_polygon(int p_terrain_set);
	Vector<Point2> get_terrain_peering_bit_polygon(int p_terrain_set, TileSet::CellNeighbor p_bit);
	void draw_terrains(
		CanvasItem* p_canvas_item, Transform2D p_transform, const TileData* p_tile_data);
	Vector<Vector<Ref<Texture2D>>> generate_terrains_icons(Size2i p_size);

	// Resource management
	virtual void reset_state() override;

	// Helpers.
	static Vector2i transform_coords_layout(const Vector2i& p_coords,
		TileSet::TileOffsetAxis p_offset_axis, TileSet::TileLayout p_from_layout,
		TileSet::TileLayout p_to_layout);

	TileSet();
	~TileSet();
};

class TileSetSource : public Resource
{
protected:
	const TileSet* tile_set = nullptr;

public:
	static const Vector2i INVALID_ATLAS_COORDS; // Vector2i(-1, -1);
	static const int INVALID_TILE_ALTERNATIVE;	// -1;

	// Not exposed.
	virtual void set_tile_set(const TileSet* p_tile_set);
	TileSet* get_tile_set() const;

	virtual void notify_tile_data_properties_should_change() {}

	virtual void add_occlusion_layer(int p_index) {}

	virtual void move_occlusion_layer(int p_from_index, int p_to_pos) {}

	virtual void remove_occlusion_layer(int p_index) {}

	virtual void add_physics_layer(int p_index) {}

	virtual void move_physics_layer(int p_from_index, int p_to_pos) {}

	virtual void remove_physics_layer(int p_index) {}

	virtual void add_terrain_set(int p_index) {}

	virtual void move_terrain_set(int p_from_index, int p_to_pos) {}

	virtual void remove_terrain_set(int p_index) {}

	virtual void add_terrain(int p_terrain_set, int p_index) {}

	virtual void move_terrain(int p_terrain_set, int p_from_index, int p_to_pos) {}

	virtual void remove_terrain(int p_terrain_set, int p_index) {}

	virtual void add_navigation_layer(int p_index) {}

	virtual void move_navigation_layer(int p_from_index, int p_to_pos) {}

	virtual void remove_navigation_layer(int p_index) {}

	virtual void add_custom_data_layer(int p_index) {}

	virtual void move_custom_data_layer(int p_from_index, int p_to_pos) {}

	virtual void remove_custom_data_layer(int p_index) {}

	virtual void reset_state() override;

	// Tiles.
	virtual int get_tiles_count() const = 0;
	virtual Vector2i get_tile_id(int tile_index) const = 0;
	virtual bool has_tile(Vector2i p_atlas_coords) const = 0;

	// Alternative tiles.
	virtual int get_alternative_tiles_count(const Vector2i p_atlas_coords) const = 0;
	virtual int get_alternative_tile_id(const Vector2i p_atlas_coords, int p_index) const = 0;
	virtual bool has_alternative_tile(
		const Vector2i p_atlas_coords, int p_alternative_tile) const = 0;
};

class TileSetAtlasSource : public TileSetSource
{
public:
	enum TileAnimationMode
	{
		TILE_ANIMATION_MODE_DEFAULT,
		TILE_ANIMATION_MODE_RANDOM_START_TIMES,
		TILE_ANIMATION_MODE_MAX,
	};

	enum TransformBits
	{
		TRANSFORM_FLIP_H = 1 << 12,
		TRANSFORM_FLIP_V = 1 << 13,
		TRANSFORM_TRANSPOSE = 1 << 14,
	};

	static const int16_t UNTRANSFORM_MASK =
		~(TileSetAtlasSource::TRANSFORM_FLIP_H + TileSetAtlasSource::TRANSFORM_FLIP_V +
			TileSetAtlasSource::TRANSFORM_TRANSPOSE);

private:
	using TileAlternativesData = std::tuple<Vector2i, Vector2i, int, Vector2i, real_t, TileSetAtlasSource::TileAnimationMode, LocalVector<real_t>, HashMap<int, TileData*>, Vector<int>, int>;
	static inline TileAlternativesData make_tile_alternatives_data()
	{
		return TileAlternativesData(Vector2i(1, 1), Vector2i(), 0, Vector2i(), 1.0, TILE_ANIMATION_MODE_DEFAULT, LocalVector<real_t>(), HashMap<int, TileData*>(), Vector<int>(), 1);
	}

	bool initializing = true;

	Ref<Texture2D> texture;
	Vector2i margins;
	Vector2i separation;
	Size2i texture_region_size = Size2i(16, 16);

	HashMap<Vector2i, TileAlternativesData> tiles;
	Vector<Vector2i> tiles_ids;
	HashMap<Vector2i, Vector2i> _coords_mapping_cache; // Maps any coordinate to the including tile

	TileData* _get_atlas_tile_data(Vector2i p_atlas_coords, int p_alternative_tile);
	const TileData* _get_atlas_tile_data(Vector2i p_atlas_coords, int p_alternative_tile) const;

	void _compute_next_alternative_id(const Vector2i p_atlas_coords);

	void _clear_coords_mapping_cache(Vector2i p_atlas_coords);
	void _create_coords_mapping_cache(Vector2i p_atlas_coords);

	bool use_texture_padding = true;
	Ref<CanvasTexture> padded_texture;
	bool padded_texture_needs_update = false;
	void _queue_update_padded_texture();
	Ref<ImageTexture> _create_padded_image_texture(const Ref<Texture2D>& p_source);
	void _update_padded_texture();
	void _try_emit_changed();

protected:

public:
	// Not exposed.
	virtual void set_tile_set(const TileSet* p_tile_set) override;
	const TileSet* get_tile_set() const;
	virtual void notify_tile_data_properties_should_change() override;
	virtual void add_occlusion_layer(int p_index) override;
	virtual void move_occlusion_layer(int p_from_index, int p_to_pos) override;
	virtual void remove_occlusion_layer(int p_index) override;
#ifndef PHYSICS_2D_DISABLED
	virtual void add_physics_layer(int p_index) override;
	virtual void move_physics_layer(int p_from_index, int p_to_pos) override;
	virtual void remove_physics_layer(int p_index) override;
#endif // PHYSICS_2D_DISABLED
	virtual void add_terrain_set(int p_index) override;
	virtual void move_terrain_set(int p_from_index, int p_to_pos) override;
	virtual void remove_terrain_set(int p_index) override;
	virtual void add_terrain(int p_terrain_set, int p_index) override;
	virtual void move_terrain(int p_terrain_set, int p_from_index, int p_to_pos) override;
	virtual void remove_terrain(int p_terrain_set, int p_index) override;
#ifndef NAVIGATION_2D_DISABLED
	virtual void add_navigation_layer(int p_index) override;
	virtual void move_navigation_layer(int p_from_index, int p_to_pos) override;
	virtual void remove_navigation_layer(int p_index) override;
#endif // NAVIGATION_2D_DISABLED
	virtual void add_custom_data_layer(int p_index) override;
	virtual void move_custom_data_layer(int p_from_index, int p_to_pos) override;
	virtual void remove_custom_data_layer(int p_index) override;
	virtual void reset_state() override;

	// Base properties.
	void set_texture(Ref<Texture2D> p_texture);
	Ref<Texture2D> get_texture() const;
	void set_margins(Vector2i p_margins);
	Vector2i get_margins() const;
	void set_separation(Vector2i p_separation);
	Vector2i get_separation() const;
	void set_texture_region_size(Vector2i p_tile_size);
	Vector2i get_texture_region_size() const;

	// Padding.
	void set_use_texture_padding(bool p_use_padding);
	bool get_use_texture_padding() const;

	// Base tiles.
	void create_tile(const Vector2i p_atlas_coords, const Vector2i p_size = Vector2i(1, 1));
	void remove_tile(Vector2i p_atlas_coords);
	virtual bool has_tile(Vector2i p_atlas_coords) const override;
	void move_tile_in_atlas(Vector2i p_atlas_coords,
		Vector2i p_new_atlas_coords = INVALID_ATLAS_COORDS, Vector2i p_new_size = Vector2i(-1, -1));
	Vector2i get_tile_size_in_atlas(Vector2i p_atlas_coords) const;

	virtual int get_tiles_count() const override;
	virtual Vector2i get_tile_id(int p_index) const override;

	bool has_room_for_tile(Vector2i p_atlas_coords, Vector2i p_size, int p_animation_columns,
		Vector2i p_animation_separation, int p_frames_count,
		Vector2i p_ignored_tile = INVALID_ATLAS_COORDS) const;
	PackedVector2Array get_tiles_to_be_removed_on_change(Ref<Texture2D> p_texture,
		Vector2i p_margins, Vector2i p_separation, Vector2i p_texture_region_size);
	Vector2i get_tile_at_coords(Vector2i p_atlas_coords) const;

	bool has_tiles_outside_texture() const;
	Vector<Vector2i> get_tiles_outside_texture() const;
	void clear_tiles_outside_texture();

	// Animation.
	void set_tile_animation_columns(const Vector2i p_atlas_coords, int p_frame_columns);
	int get_tile_animation_columns(const Vector2i p_atlas_coords) const;
	void set_tile_animation_separation(const Vector2i p_atlas_coords, const Vector2i p_separation);
	Vector2i get_tile_animation_separation(const Vector2i p_atlas_coords) const;
	void set_tile_animation_speed(const Vector2i p_atlas_coords, real_t p_speed);
	real_t get_tile_animation_speed(const Vector2i p_atlas_coords) const;
	void set_tile_animation_mode(
		const Vector2i p_atlas_coords, const TileSetAtlasSource::TileAnimationMode p_mode);
	TileSetAtlasSource::TileAnimationMode get_tile_animation_mode(
		const Vector2i p_atlas_coords) const;
	void set_tile_animation_frames_count(const Vector2i p_atlas_coords, int p_frames_count);
	int get_tile_animation_frames_count(const Vector2i p_atlas_coords) const;
	void set_tile_animation_frame_duration(
		const Vector2i p_atlas_coords, int p_frame_index, real_t p_duration);
	real_t get_tile_animation_frame_duration(
		const Vector2i p_atlas_coords, int p_frame_index) const;
	real_t get_tile_animation_total_duration(const Vector2i p_atlas_coords) const;

	// Alternative tiles.
	int create_alternative_tile(const Vector2i p_atlas_coords, int p_alternative_id_override = -1);
	void remove_alternative_tile(const Vector2i p_atlas_coords, int p_alternative_tile);
	void set_alternative_tile_id(
		const Vector2i p_atlas_coords, int p_alternative_tile, int p_new_id);
	virtual bool has_alternative_tile(
		const Vector2i p_atlas_coords, int p_alternative_tile) const override;
	int get_next_alternative_tile_id(const Vector2i p_atlas_coords) const;

	virtual int get_alternative_tiles_count(const Vector2i p_atlas_coords) const override;
	virtual int get_alternative_tile_id(const Vector2i p_atlas_coords, int p_index) const override;

	// Get data associated to a tile.
	TileData* get_tile_data(const Vector2i p_atlas_coords, int p_alternative_tile) const;

	// Helpers.
	Vector2i get_atlas_grid_size() const;
	Rect2i get_tile_texture_region(Vector2i p_atlas_coords, int p_frame = 0) const;
	bool is_position_in_tile_texture_region(
		const Vector2i p_atlas_coords, int p_alternative_tile, Vector2 p_position) const;
	bool is_rect_in_tile_texture_region(
		const Vector2i p_atlas_coords, int p_alternative_tile, Rect2 p_rect) const;

	static int alternative_no_transform(int p_alternative_id);

	// Getters for texture and tile region (padded or not)
	Ref<Texture2D> get_runtime_texture() const;
	Rect2i get_runtime_tile_texture_region(Vector2i p_atlas_coords, int p_frame = 0) const;

	~TileSetAtlasSource();
};

class TileSetScenesCollectionSource : public TileSetSource
{
private:
	using SceneData = Pair<Ref<PackedScene>, bool>;

	Vector<int> scenes_ids;
	HashMap<int, SceneData> scenes;
	int next_scene_id = 1;

	bool initializing = true;

	void _compute_next_alternative_id();
	void _try_emit_changed();

protected:

public:
	// Tiles.
	int get_tiles_count() const override;
	Vector2i get_tile_id(int p_tile_index) const override;
	bool has_tile(Vector2i p_atlas_coords) const override;

	// Alternative tiles.
	int get_alternative_tiles_count(const Vector2i p_atlas_coords) const override;
	int get_alternative_tile_id(const Vector2i p_atlas_coords, int p_index) const override;
	bool has_alternative_tile(const Vector2i p_atlas_coords, int p_alternative_tile) const override;

	// Scenes accessors. Lot are similar to "Alternative tiles".
	int get_scene_tiles_count() { return get_alternative_tiles_count(Vector2i()); }

	int get_scene_tile_id(int p_index) { return get_alternative_tile_id(Vector2i(), p_index); }

	bool has_scene_tile_id(int p_id) { return has_alternative_tile(Vector2i(), p_id); }

	int create_scene_tile(
		Ref<PackedScene> p_packed_scene = Ref<PackedScene>(), int p_id_override = -1);
	void set_scene_tile_id(int p_id, int p_new_id);
	void set_scene_tile_scene(int p_id, Ref<PackedScene> p_packed_scene);
	Ref<PackedScene> get_scene_tile_scene(int p_id) const;
	void set_scene_tile_display_placeholder(int p_id, bool p_packed_scene);
	bool get_scene_tile_display_placeholder(int p_id) const;
	void remove_scene_tile(int p_id);
	int get_next_scene_tile_id() const;
};

class TileData
{
private:
	const TileSet* tile_set = nullptr;
	bool allow_transform = true;

	// Rendering
	bool flip_h = false;
	bool flip_v = false;
	bool transpose = false;
	Vector2i texture_origin;
	Ref<Material> material;
	Color modulate = Color(1.0, 1.0, 1.0, 1.0);
	int z_index = 0;
	int y_sort_origin = 0;

	using PolygonOccluderTileData = Pair<Ref<OccluderPolygon2D>, HashMap<int, Ref<OccluderPolygon2D>>>;
	mutable Vector<Vector<PolygonOccluderTileData>> occluders;

#ifndef PHYSICS_2D_DISABLED
	int physics_layers_count = 0;
#endif // PHYSICS_2D_DISABLED

	// Terrain
	int terrain_set = -1;
	int terrain = -1;
	int terrain_peering_bits[16] = {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1};

#ifndef NAVIGATION_2D_DISABLED
	// Navigation
	using NavigationLayerTileData = Pair<Ref<NavigationPolygon>, HashMap<int, Ref<NavigationPolygon>>>;
	mutable Vector<NavigationLayerTileData> navigation;
#endif // NAVIGATION_2D_DISABLED

	// Misc
	double probability = 1.0;

#ifndef DISABLE_DEPRECATED
#ifndef NAVIGATION_2D_DISABLED
	Ref<NavigationPolygon> _get_navigation_polygon_bind_compat_84660(int p_layer_id) const;
#endif // NAVIGATION_2D_DISABLED
	Ref<OccluderPolygon2D> _get_occluder_bind_compat_84660(int p_layer_id) const;

	static void _bind_compatibility_methods();
#endif

public:
	// Not exposed.
	void set_tile_set(const TileSet* p_tile_set);
	void notify_tile_data_properties_should_change();
	void add_occlusion_layer(int p_index);
	void move_occlusion_layer(int p_from_index, int p_to_pos);
	void remove_occlusion_layer(int p_index);
#ifndef PHYSICS_2D_DISABLED
	void add_physics_layer(int p_index);
	void move_physics_layer(int p_from_index, int p_to_pos);
	void remove_physics_layer(int p_index);
#endif // PHYSICS_2D_DISABLED
	void add_terrain_set(int p_index);
	void move_terrain_set(int p_from_index, int p_to_pos);
	void remove_terrain_set(int p_index);
	void add_terrain(int p_terrain_set, int p_index);
	void move_terrain(int p_terrain_set, int p_from_index, int p_to_pos);
	void remove_terrain(int p_terrain_set, int p_index);
	void add_navigation_layer(int p_index);
	void move_navigation_layer(int p_from_index, int p_to_pos);
	void remove_navigation_layer(int p_index);
	void add_custom_data_layer(int p_index);
	void move_custom_data_layer(int p_from_index, int p_to_pos);
	void remove_custom_data_layer(int p_index);
	void set_allow_transform(bool p_allow_transform);
	bool is_allowing_transform() const;

	// To duplicate a TileData object, needed for runtiume update.
	TileData* duplicate();

	// Rendering
	void set_flip_h(bool p_flip_h);
	bool get_flip_h() const;
	void set_flip_v(bool p_flip_v);
	bool get_flip_v() const;
	void set_transpose(bool p_transpose);
	bool get_transpose() const;

	void set_texture_origin(Vector2i p_texture_origin);
	Vector2i get_texture_origin() const;
	void set_material(Ref<Material> p_material);
	Ref<Material> get_material() const;
	void set_modulate(Color p_modulate);
	Color get_modulate() const;
	void set_z_index(int p_z_index);
	int get_z_index() const;
	void set_y_sort_origin(int p_y_sort_origin);
	int get_y_sort_origin() const;

#ifndef DISABLE_DEPRECATED
	void set_occluder(int p_layer_id, Ref<OccluderPolygon2D> p_occluder_polygon);
	Ref<OccluderPolygon2D> get_occluder(int p_layer_id, bool p_flip_h = false,
		bool p_flip_v = false, bool p_transpose = false) const;
#endif // DISABLE_DEPRECATED

	void set_occluder_polygons_count(int p_layer_id, int p_polygons_count);
	int get_occluder_polygons_count(int p_layer_id) const;
	void add_occluder_polygon(int p_layer_id);
	void remove_occluder_polygon(int p_layer_id, int p_polygon_index);
	void set_occluder_polygon(
		int p_layer_id, int p_polygon_index, const Ref<OccluderPolygon2D>& p_occluder_polygon);
	Ref<OccluderPolygon2D> get_occluder_polygon(int p_layer_id, int p_polygon_index,
		bool p_flip_h = false, bool p_flip_v = false, bool p_transpose = false) const;

#ifndef PHYSICS_2D_DISABLED
	// Physics
	void set_constant_linear_velocity(int p_layer_id, const Vector2& p_velocity);
	Vector2 get_constant_linear_velocity(int p_layer_id) const;
	void set_constant_angular_velocity(int p_layer_id, real_t p_velocity);
	real_t get_constant_angular_velocity(int p_layer_id) const;
	void set_collision_polygons_count(int p_layer_id, int p_shapes_count);
	int get_collision_polygons_count(int p_layer_id) const;
	void add_collision_polygon(int p_layer_id);
	void remove_collision_polygon(int p_layer_id, int p_polygon_index);
	void set_collision_polygon_points(
		int p_layer_id, int p_polygon_index, Vector<Vector2> p_polygon);
	Vector<Vector2> get_collision_polygon_points(int p_layer_id, int p_polygon_index) const;
	void set_collision_polygon_one_way(int p_layer_id, int p_polygon_index, bool p_one_way);
	bool is_collision_polygon_one_way(int p_layer_id, int p_polygon_index) const;
	void set_collision_polygon_one_way_margin(
		int p_layer_id, int p_polygon_index, float p_one_way_margin);
	float get_collision_polygon_one_way_margin(int p_layer_id, int p_polygon_index) const;
	int get_collision_polygon_shapes_count(int p_layer_id, int p_polygon_index) const;
	Ref<Shape2D> get_collision_polygon_shape(int p_layer_id, int p_polygon_index,
		int shape_index, bool p_flip_h = false, bool p_flip_v = false,
		bool p_transpose = false) const;
#endif // PHYSICS_2D_DISABLED

	// Terrain
	void set_terrain_set(int p_terrain_id);
	int get_terrain_set() const;
	void set_terrain(int p_terrain_id);
	int get_terrain() const;
	void set_terrain_peering_bit(TileSet::CellNeighbor p_peering_bit, int p_terrain_id);
	int get_terrain_peering_bit(TileSet::CellNeighbor p_peering_bit) const;
	bool is_valid_terrain_peering_bit(TileSet::CellNeighbor p_peering_bit) const;

	TileSet::TerrainsPattern get_terrains_pattern() const; // Not exposed.

#ifndef NAVIGATION_2D_DISABLED
	// Navigation
	void set_navigation_polygon(int p_layer_id, Ref<NavigationPolygon> p_navigation_polygon);
	Ref<NavigationPolygon> get_navigation_polygon(int p_layer_id, bool p_flip_h = false,
		bool p_flip_v = false, bool p_transpose = false) const;
#endif // NAVIGATION_2D_DISABLED

	// Misc
	void set_probability(float p_probability);
	float get_probability() const;

	// Custom data.
	bool has_custom_data(const String& p_layer_name) const;

	// Polygons.
	static PackedVector2Array get_transformed_vertices(const PackedVector2Array& p_vertices,
		bool p_flip_h, bool p_flip_v, bool p_transpose, bool p_preserve_winding_order = false);
};

#ifndef NAVIGATION_2D_DISABLED
class NavigationMeshSourceGeometryData2D;
#endif // NAVIGATION_2D_DISABLED
class TileSetAtlasSource;
class TileMap;

enum TileMapLayerDataFormat
{
	TILE_MAP_LAYER_DATA_FORMAT_0 = 0,
	TILE_MAP_LAYER_DATA_FORMAT_MAX,
};

class TerrainConstraint
{
private:
	Ref<TileSet> tile_set;
	Vector2i base_cell_coords;
	int bit = -1;
	int terrain = -1;

	int priority = 1;

public:
	bool operator<(const TerrainConstraint& p_other) const
	{
		if (base_cell_coords == p_other.base_cell_coords) {
			return bit < p_other.bit;
		}
		return base_cell_coords < p_other.base_cell_coords;
	}

	String to_string() const
	{
		return vformat("Constraint {pos:%s, bit:%d, terrain:%d, priority:%d}", base_cell_coords,
			bit, terrain, priority);
	}

	Vector2i get_base_cell_coords() const { return base_cell_coords; }

	bool is_center_bit() const { return bit == 0; }

	HashMap<Vector2i, TileSet::CellNeighbor> get_overlapping_coords_and_peering_bits() const;

	void set_terrain(int p_terrain) { terrain = p_terrain; }

	int get_terrain() const { return terrain; }

	void set_priority(int p_priority) { priority = p_priority; }

	int get_priority() const { return priority; }

	TerrainConstraint(Ref<TileSet> p_tile_set, const Vector2i& p_position,
		int p_terrain); // For the center terrain bit
	TerrainConstraint(Ref<TileSet> p_tile_set, const Vector2i& p_position,
		const TileSet::CellNeighbor& p_bit, int p_terrain); // For peering bits

	TerrainConstraint() {}
};

class RenderingQuadrant;

struct CellData
{
	Vector2i coords;
	TileMapCell cell;

	// Rendering.
	Ref<RenderingQuadrant> rendering_quadrant;
	SelfList<CellData> rendering_quadrant_list_element;
	LocalVector<LocalVector<RID>> occluders;


	// Navigation.
	LocalVector<RID> navigation_regions;

	// Scenes.
	String scene;

	// Runtime TileData cache.
	TileData* runtime_tile_data_cache = nullptr;

	// List elements.
	SelfList<CellData> dirty_list_element;

	bool operator<(const CellData& p_other) const { return coords < p_other.coords; }

	// For those, copy everything but SelfList elements.
	void operator=(const CellData& p_other)
	{
		coords = p_other.coords;
		cell = p_other.cell;
		occluders = p_other.occluders;
		navigation_regions = p_other.navigation_regions;
		scene = p_other.scene;
		runtime_tile_data_cache = p_other.runtime_tile_data_cache;
	}

	CellData(const CellData& p_other)
		: rendering_quadrant_list_element(this), dirty_list_element(this)
	{
		coords = p_other.coords;
		cell = p_other.cell;
		occluders = p_other.occluders;
		navigation_regions = p_other.navigation_regions;
		scene = p_other.scene;
		runtime_tile_data_cache = p_other.runtime_tile_data_cache;
	}

	CellData()
		: rendering_quadrant_list_element(this), dirty_list_element(this)
	{
	}
};

class RenderingQuadrant : public RefCounted
{
public:

	Vector2i quadrant_coords;
	SelfList<CellData>::List cells;
	List<RID> canvas_items;
	Vector2 canvas_items_position;

	SelfList<RenderingQuadrant> dirty_quadrant_list_element;

	RenderingQuadrant() : dirty_quadrant_list_element(this) {}

	~RenderingQuadrant() { cells.clear(); }
};


class TileMapLayer : public Node2D
{
public:
	enum HighlightMode
	{
		HIGHLIGHT_MODE_DEFAULT,
		HIGHLIGHT_MODE_ABOVE,
		HIGHLIGHT_MODE_BELOW,
	};

	enum DebugVisibilityMode
	{
		DEBUG_VISIBILITY_MODE_DEFAULT,
		DEBUG_VISIBILITY_MODE_FORCE_SHOW,
		DEBUG_VISIBILITY_MODE_FORCE_HIDE,
	};

	enum DirtyFlags
	{
		DIRTY_FLAGS_LAYER_ENABLED = 0,

		DIRTY_FLAGS_LAYER_IN_TREE,
		DIRTY_FLAGS_LAYER_IN_CANVAS,
		DIRTY_FLAGS_LAYER_LOCAL_TRANSFORM,
		DIRTY_FLAGS_LAYER_VISIBILITY,
		DIRTY_FLAGS_LAYER_SELF_MODULATE,
		DIRTY_FLAGS_LAYER_Y_SORT_ENABLED,
		DIRTY_FLAGS_LAYER_Y_SORT_ORIGIN,
		DIRTY_FLAGS_LAYER_X_DRAW_ORDER_REVERSED,
		DIRTY_FLAGS_LAYER_Z_INDEX,
		DIRTY_FLAGS_LAYER_LIGHT_MASK,
		DIRTY_FLAGS_LAYER_TEXTURE_FILTER,
		DIRTY_FLAGS_LAYER_TEXTURE_REPEAT,
		DIRTY_FLAGS_LAYER_RENDERING_QUADRANT_SIZE,
		DIRTY_FLAGS_LAYER_COLLISION_ENABLED,
		DIRTY_FLAGS_LAYER_USE_KINEMATIC_BODIES,
		DIRTY_FLAGS_LAYER_PHYSICS_QUADRANT_SIZE,
		DIRTY_FLAGS_LAYER_COLLISION_VISIBILITY_MODE,
		DIRTY_FLAGS_LAYER_OCCLUSION_ENABLED,
		DIRTY_FLAGS_LAYER_NAVIGATION_ENABLED,
		DIRTY_FLAGS_LAYER_NAVIGATION_MAP,
		DIRTY_FLAGS_LAYER_NAVIGATION_VISIBILITY_MODE,
		DIRTY_FLAGS_LAYER_RUNTIME_UPDATE,
		DIRTY_FLAGS_LAYER_HIGHLIGHT_MODE,

		DIRTY_FLAGS_LAYER_INDEX_IN_TILE_MAP_NODE, // For compatibility.

		DIRTY_FLAGS_LAYER_GROUP_SELECTED_LAYERS,
		DIRTY_FLAGS_LAYER_GROUP_HIGHLIGHT_SELECTED,

		DIRTY_FLAGS_TILE_SET,

		DIRTY_FLAGS_MAX,
	};

private:
	static constexpr float FP_ADJUST = 0.00001;

	// Properties.
	HashMap<Vector2i, CellData> tile_map_layer_data;

	bool enabled = true;
	Ref<TileSet> tile_set;

	HighlightMode highlight_mode = HIGHLIGHT_MODE_DEFAULT;

	int y_sort_origin = 0;
	bool x_draw_order_reversed = false;
	int rendering_quadrant_size = 16;

	bool collision_enabled = true;
	bool use_kinematic_bodies = false;
	int physics_quadrant_size = 16;
	DebugVisibilityMode collision_visibility_mode = DEBUG_VISIBILITY_MODE_DEFAULT;

	bool occlusion_enabled = true;

	bool navigation_enabled = true;
	RID navigation_map_override;
	DebugVisibilityMode navigation_visibility_mode = DEBUG_VISIBILITY_MODE_DEFAULT;

	// Internal.
	bool pending_update = false;

	// For keeping compatibility with TileMap.
	TileMap* tile_map_node = nullptr;
	int layer_index_in_tile_map_node = -1;

	// Dirty flag. Allows knowing what was modified since the last update.
	bool dirty_flags[DIRTY_FLAGS_MAX] = {false};
	SelfList<CellData>::List dirty_cell_list;

	// Rect cache.
	mutable Rect2 rect_cache;
	mutable bool rect_cache_dirty = true;
	mutable Rect2i used_rect_cache;
	mutable bool used_rect_cache_dirty = true;

	// Runtime tile data.
	bool _runtime_update_tile_data_was_cleaned_up = false;
	void _build_runtime_update_tile_data(bool p_force_cleanup);
	void _build_runtime_update_tile_data_for_cell(CellData& r_cell_data,
		bool p_use_tilemap_for_runtime, bool p_auto_add_to_dirty_list = false);
	bool _runtime_update_needs_all_cells_cleaned_up = false;
	void _clear_runtime_update_tile_data();
	void _clear_runtime_update_tile_data_for_cell(CellData& r_cell_data);
	void _update_cells_callback(bool p_force_cleanup);

	// Coords to quadrant coords
	Vector2i _coords_to_quadrant_coords(const Vector2i& p_coords, const int p_quadrant_size) const;

	// Per-system methods.
#ifdef DEBUG_ENABLED
	void _debug_update(bool p_force_cleanup);
#endif // DEBUG_ENABLED

	HashMap<Vector2i, Ref<RenderingQuadrant>> rendering_quadrant_map;
	bool _rendering_was_cleaned_up = true;
	bool _occlusion_was_cleaned_up = true;
	void _rendering_update(bool p_force_cleanup);
	void _rendering_notification(int p_what);
	Color _highlight_color(const Color& p_modulate) const;
	void _rendering_quadrants_update_cell(
		CellData& r_cell_data, SelfList<RenderingQuadrant>::List& r_dirty_rendering_quadrant_list);
	void _rendering_occluders_clear_cell(CellData& r_cell_data);
	void _rendering_occluders_update_cell(CellData& r_cell_data);
#ifdef DEBUG_ENABLED
	void _rendering_draw_cell_debug(
		const RID& p_canvas_item, const Vector2& p_quadrant_pos, const CellData& r_cell_data);
#endif // DEBUG_ENABLED

#ifndef PHYSICS_2D_DISABLED
	HashMap<RID, Vector2i> bodies_coords; // Mapping for RID to coords.
	bool _physics_was_cleaned_up = true;
	void _physics_update(bool p_force_cleanup);
	void _physics_notification(int p_what);
	void _physics_clear_cell(CellData& r_cell_data);
	void _physics_update_cell(CellData& r_cell_data);
#endif // PHYSICS_2D_DISABLED

#ifndef NAVIGATION_2D_DISABLED
	bool _navigation_was_cleaned_up = true;
	void _navigation_update(bool p_force_cleanup);
	void _navigation_notification(int p_what);
	void _navigation_clear_cell(CellData& r_cell_data);
	void _navigation_update_cell(CellData& r_cell_data);
#ifdef DEBUG_ENABLED
	void _navigation_draw_cell_debug(
		const RID& p_canvas_item, const Vector2& p_quadrant_pos, const CellData& r_cell_data);
#endif // DEBUG_ENABLED
#endif // NAVIGATION_2D_DISABLED

	bool _scenes_was_cleaned_up = true;
	void _scenes_update(bool p_force_cleanup);
	void _scenes_clear_cell(CellData& r_cell_data);
	void _scenes_update_cell(CellData& r_cell_data);
#ifdef DEBUG_ENABLED
	void _scenes_draw_cell_debug(
		const RID& p_canvas_item, const Vector2& p_quadrant_pos, const CellData& r_cell_data);
#endif // DEBUG_ENABLED
	void _set_scene_transform_with_alternative(
		Node2D* p_scene, const Vector2& p_cell_position, const int p_alternative_id);

	// Terrains.
	TileSet::TerrainsPattern _get_best_terrain_pattern_for_constraints(int p_terrain_set,
		const Vector2i& p_position, const RBSet<TerrainConstraint>& p_constraints,
		TileSet::TerrainsPattern p_current_pattern) const;
	RBSet<TerrainConstraint> _get_terrain_constraints_from_added_pattern(const Vector2i& p_position,
		int p_terrain_set, TileSet::TerrainsPattern p_terrains_pattern) const;
	RBSet<TerrainConstraint> _get_terrain_constraints_from_painted_cells_list(
		const RBSet<Vector2i>& p_painted, int p_terrain_set, bool p_ignore_empty_terrains) const;

	void _tile_set_changed();

	void _renamed();
	void _update_notify_local_transform();

	// Internal updates.
	void _queue_internal_update();
	void _deferred_internal_update();
	void _internal_update(bool p_force_cleanup);

	virtual void _physics_interpolated_changed() override;

protected:

	virtual void _update_self_texture_filter(
		RSE::CanvasItemTextureFilter p_texture_filter) override;
	virtual void _update_self_texture_repeat(
		RSE::CanvasItemTextureRepeat p_texture_repeat) override;

public:
#ifdef TOOLS_ENABLED
	virtual bool _edit_is_selected_on_click(
		const Point2& p_point, double p_tolerance) const override;
#endif

	// TileMap node.
	void set_as_tile_map_internal_node(int p_index);

	int get_index_in_tile_map() const { return layer_index_in_tile_map_node; }

	const HashMap<Vector2i, CellData>& get_tile_map_layer_data() const
	{
		return tile_map_layer_data;
	}

	// Rect caching.
	Rect2 get_rect(bool& r_changed) const;

	// Terrains.
	HashMap<Vector2i, TileSet::TerrainsPattern> terrain_fill_constraints(
		const Vector<Vector2i>& p_to_replace, int p_terrain_set,
		const RBSet<TerrainConstraint>& p_constraints) const; // Not exposed.
	HashMap<Vector2i, TileSet::TerrainsPattern> terrain_fill_connect(
		const Vector<Vector2i>& p_coords_array, int p_terrain_set, int p_terrain,
		bool p_ignore_empty_terrains = true) const; // Not exposed.
	HashMap<Vector2i, TileSet::TerrainsPattern> terrain_fill_path(
		const Vector<Vector2i>& p_coords_array, int p_terrain_set, int p_terrain,
		bool p_ignore_empty_terrains = true) const; // Not exposed.
	HashMap<Vector2i, TileSet::TerrainsPattern> terrain_fill_pattern(
		const Vector<Vector2i>& p_coords_array, int p_terrain_set,
		TileSet::TerrainsPattern p_terrains_pattern,
		bool p_ignore_empty_terrains = true) const; // Not exposed.

	// Not exposed to users.
	TileMapCell get_cell(const Vector2i& p_coords) const;

	static void compute_transformed_tile_dest_rect(Rect2& r_dest_rect, bool& r_transpose,
		const Vector2& p_position, const Vector2& p_dest_rect_size, const TileData* p_tile_data,
		int p_alternative_tile);
	static void draw_tile(RID p_canvas_item, const Vector2& p_position,
		const Ref<TileSet> p_tile_set, int p_atlas_source_id, const Vector2i& p_atlas_coords,
		int p_alternative_tile, int p_frame = -1, const TileData* p_tile_data_override = nullptr,
		real_t p_normalized_animation_offset = 0.0);

	////////////// Exposed functions //////////////

	// --- Cells manipulation ---
	// Generic cells manipulations and data access.
	void set_cell(const Vector2i& p_coords, int p_source_id = TileSet::INVALID_SOURCE,
		const Vector2i& p_atlas_coords = TileSetSource::INVALID_ATLAS_COORDS,
		int p_alternative_tile = 0);
	void erase_cell(const Vector2i& p_coords);
	void fix_invalid_tiles();
	void clear();

	int get_cell_source_id(const Vector2i& p_coords) const;
	Vector2i get_cell_atlas_coords(const Vector2i& p_coords) const;
	int get_cell_alternative_tile(const Vector2i& p_coords) const;
	TileData* get_cell_tile_data(
		const Vector2i& p_coords) const; // Helper method to make accessing the data easier.

	TypedArray<Vector2i> get_used_cells() const;
	TypedArray<Vector2i> get_used_cells_by_id(int p_source_id = TileSet::INVALID_SOURCE,
		const Vector2i& p_atlas_coords = TileSetSource::INVALID_ATLAS_COORDS,
		int p_alternative_tile = TileSetSource::INVALID_TILE_ALTERNATIVE) const;
	Rect2i get_used_rect() const;

	bool is_cell_flipped_h(const Vector2i& p_coords) const;
	bool is_cell_flipped_v(const Vector2i& p_coords) const;
	bool is_cell_transposed(const Vector2i& p_coords) const;

	// Patterns.
	Ref<TileMapPattern> get_pattern(TypedArray<Vector2i> p_coords_array);
	void set_pattern(const Vector2i& p_position, const Ref<TileMapPattern> p_pattern);

	// Terrains.
	void set_cells_terrain_connect(TypedArray<Vector2i> p_cells, int p_terrain_set, int p_terrain,
		bool p_ignore_empty_terrains = true);
	void set_cells_terrain_path(TypedArray<Vector2i> p_path, int p_terrain_set, int p_terrain,
		bool p_ignore_empty_terrains = true);

#ifndef PHYSICS_2D_DISABLED
	// --- Physics helpers ---
	bool has_body_rid(RID p_physics_body) const;
	Vector2i get_coords_for_body_rid(RID p_physics_body) const; // For finding tiles from collision.
#endif															// PHYSICS_2D_DISABLED

	// --- Runtime ---
	void update_internals();
	void notify_runtime_tile_data_update();

	// --- Shortcuts to methods defined in TileSet ---
	Vector2i map_pattern(const Vector2i& p_position_in_tilemap, const Vector2i& p_coords_in_pattern,
		Ref<TileMapPattern> p_pattern);
	TypedArray<Vector2i> get_surrounding_cells(const Vector2i& p_coords);
	Vector2i get_neighbor_cell(
		const Vector2i& p_coords, TileSet::CellNeighbor p_cell_neighbor) const;
	Vector2 map_to_local(const Vector2i& p_pos) const;
	Vector2i local_to_map(const Vector2& p_pos) const;

	// --- Accessors ---
	void set_tile_map_data_from_array(const Vector<uint8_t>& p_data);
	Vector<uint8_t> get_tile_map_data_as_array() const;

	void set_enabled(bool p_enabled);
	bool is_enabled() const;
	void set_tile_set(const Ref<TileSet>& p_tile_set);
	Ref<TileSet> get_tile_set() const;

	void set_highlight_mode(HighlightMode p_highlight_mode);
	HighlightMode get_highlight_mode() const;

	virtual void set_self_modulate(const Color& p_self_modulate) override;
	virtual void set_y_sort_enabled(bool p_y_sort_enabled) override;
	void set_y_sort_origin(int p_y_sort_origin);
	int get_y_sort_origin() const;
	void set_x_draw_order_reversed(bool p_x_draw_order_reversed);
	bool is_x_draw_order_reversed() const;
	virtual void set_z_index(int p_z_index);
	virtual void set_light_mask(int p_light_mask) override;
	void set_rendering_quadrant_size(int p_size);
	int get_rendering_quadrant_size() const;

	void set_collision_enabled(bool p_enabled);
	bool is_collision_enabled() const;
	void set_use_kinematic_bodies(bool p_use_kinematic_bodies);
	bool is_using_kinematic_bodies() const;
	void set_collision_visibility_mode(DebugVisibilityMode p_show_collision);
	DebugVisibilityMode get_collision_visibility_mode() const;
	void set_physics_quadrant_size(int p_size);
	int get_physics_quadrant_size() const;

	void set_occlusion_enabled(bool p_enabled);
	bool is_occlusion_enabled() const;

	void set_navigation_enabled(bool p_enabled);
	bool is_navigation_enabled() const;
	void set_navigation_map(RID p_map);
	RID get_navigation_map() const;
	void set_navigation_visibility_mode(DebugVisibilityMode p_show_navigation);
	DebugVisibilityMode get_navigation_visibility_mode() const;

private:
#ifndef NAVIGATION_2D_DISABLED
	static RID _navmesh_source_geometry_parser;
#endif // NAVIGATION_2D_DISABLED

public:
#ifndef NAVIGATION_2D_DISABLED
	static void navmesh_parse_init();
	static void navmesh_parse_source_geometry(const Ref<NavigationPolygon>& p_navigation_mesh,
		Ref<NavigationMeshSourceGeometryData2D> p_source_geometry_data, Node* p_node);
#endif // NAVIGATION_2D_DISABLED

	TileMapLayer();
	~TileMapLayer();
};

#include "core/io/ip.h"

class CameraAttributes;
class Camera3D;
class Compositor;
class VisibleOnScreenNotifier3D;
struct SpatialIndexer;

class World3D : public Resource
{
private:
	RID scenario;
	mutable RID space;
#ifndef NAVIGATION_3D_DISABLED
	mutable RID navigation_map;
#endif // NAVIGATION_3D_DISABLED

	Ref<Environment> environment;
	Ref<Environment> fallback_environment;
	Ref<CameraAttributes> camera_attributes;
	Ref<Compositor> compositor;

	HashSet<Camera3D*> cameras;

protected:

	friend class Camera3D;

	void _register_camera(Camera3D* p_camera);
	void _remove_camera(Camera3D* p_camera);

public:
	RID get_space() const;
#ifndef NAVIGATION_3D_DISABLED
	RID get_navigation_map() const;
#endif // NAVIGATION_3D_DISABLED
	RID get_scenario() const;

	void set_environment(const Ref<Environment>& p_environment);
	Ref<Environment> get_environment() const;

	void set_fallback_environment(const Ref<Environment>& p_environment);
	Ref<Environment> get_fallback_environment() const;

	void set_camera_attributes(const Ref<CameraAttributes>& p_camera_attributes);
	Ref<CameraAttributes> get_camera_attributes() const;

	void set_compositor(const Ref<Compositor>& p_compositor);
	Ref<Compositor> get_compositor() const;

	_FORCE_INLINE_ const HashSet<Camera3D*>& get_cameras() const { return cameras; }

#ifndef PHYSICS_3D_DISABLED
	PhysicsDirectSpaceState3D* get_direct_space_state();
#endif // PHYSICS_3D_DISABLED

	World3D();
	~World3D();
};

struct CollisionState3D;


class Node3D : public Node
{
	friend struct RenderInstance3D;

public:
	// Edit mode for the rotation.
	// THIS MODE ONLY AFFECTS HOW DATA IS EDITED AND SAVED
	// IT DOES _NOT_ AFFECT THE TRANSFORM LOGIC (see comment in TransformDirty).
	enum RotationEditMode
	{
		ROTATION_EDIT_MODE_EULER,
		ROTATION_EDIT_MODE_QUATERNION,
		ROTATION_EDIT_MODE_BASIS,
	};

private:
	// For the sake of ease of use, Node3D can operate with Transforms (Basis+Origin),
	// Quaternion/Scale and Euler Rotation/Scale. Transform and Quaternion are stored in
	// data.local_transform Basis (so quaternion is not really stored, but converted back/forth from
	// 3x3 matrix on demand). Euler needs to be kept separate because converting to Basis and back
	// may result in a different vector (which is troublesome for users editing in the inspector,
	// not only because of the numerical precision loss but because they expect these rotations to
	// be consistent, or support "redundant" rotations for animation interpolation, like going from
	// 0 to 720 degrees).
	//
	// As such, the system works in a way where if the local transform is set (via
	// transform/basis/quaternion), the EULER rotation and scale becomes dirty. It will remain dirty
	// until reading back is attempted (for performance reasons). Likewise, if the Euler rotation
	// scale are set, the local transform will become dirty (and again, will not become valid again
	// until read).
	//
	// All this is transparent from outside the Node3D API, which allows everything to works by
	// calling these functions in exchange.
	//
	// Additionally, setting either transform, quaternion, Euler rotation or scale makes the global
	// transform dirty, which will be updated when read again.
	//
	// NOTE: Again, RotationEditMode is _independent_ of this mechanism, it is only meant to expose
	// the right set of properties for editing (editor) and saving (to scene, in order to keep the
	// same values and avoid data loss on conversions). It has zero influence in the logic described
	// above.
	enum TransformDirty
	{
		DIRTY_NONE = 0,
		DIRTY_EULER_ROTATION_AND_SCALE = 1,
		DIRTY_LOCAL_TRANSFORM = 2,
		DIRTY_GLOBAL_TRANSFORM = 4,
		DIRTY_GLOBAL_INTERPOLATED_TRANSFORM = 8,
	};

	using ClientPhysicsInterpolationData = Pair<Pair<Transform3D, Transform3D>, Pair<uint64_t, uint64_t>>;

	mutable SelfList<Node> xform_change{this};
	SelfList<Node3D> _client_physics_interpolation_node_3d_list{this};

	// This Data struct is to avoid namespace pollution in derived classes.

public:
	struct Data
	{
		// Interpolated global transform - correct on the frame only.
		// Only used with FTI.
		Transform3D global_transform_interpolated;

		// Current xforms are either
		// * Used for everything (when not using FTI)
		// * Correct on the physics tick (when using FTI)
		mutable Transform3D global_transform;
		mutable Transform3D local_transform;

		// Only used with FTI.
		Transform3D local_transform_prev;

		mutable EulerOrder euler_rotation_order = EulerOrder::YXZ;
		mutable Vector3 euler_rotation;
		mutable Vector3 scale = Vector3(1, 1, 1);
		mutable RotationEditMode rotation_edit_mode = ROTATION_EDIT_MODE_EULER;

		mutable MTNumeric<uint32_t> dirty;

		Viewport* viewport = nullptr;

		bool top_level : 1 = false;
		bool inside_world : 1 = false;

		bool vi_visible : 1 = false;

		bool ignore_notification : 1 = false;
		bool notify_local_transform : 1 = false;
		bool notify_transform : 1 = false;

		bool visible : 1 = true;
		bool disable_scale : 1 = false;

		// Scene tree interpolation.
		bool fti_on_frame_xform_list : 1 = false;
		bool fti_on_frame_property_list : 1 = false;
		bool fti_on_tick_xform_list : 1 = false;
		bool fti_on_tick_property_list : 1 = false;
		bool fti_global_xform_interp_set : 1 = false;
		bool fti_frame_xform_force_update : 1 = false;
		bool fti_is_identity_xform : 1 = true;
		bool fti_processed : 1 = false;

		RID visibility_parent;

		Node3D* parent = nullptr;

		// An unordered vector of `Spatial` children only.
		// This is a subset of the `Node::children`, purely
		// an optimization for faster traversal.
		LocalVector<Node3D*> node3d_children;
		uint32_t index_in_parent = UINT32_MAX;

		ClientPhysicsInterpolationData* client_physics_interpolation_data = nullptr;

#ifdef TOOLS_ENABLED
		bool gizmos_requested : 1 = false;
		bool gizmos_disabled : 1 = false;
		bool gizmos_dirty : 1 = false;
		bool transform_gizmo_visible : 1 = false;
#endif

	} data;

private:
	NodePath visibility_parent_path;

	_FORCE_INLINE_ uint32_t _read_dirty_mask() const
	{
		return is_group_processing() ? data.dirty.mt.get() : data.dirty.st;
	}

	_FORCE_INLINE_ bool _test_dirty_bits(uint32_t p_bits) const
	{
		return (is_group_processing() ? data.dirty.mt.get() : data.dirty.st) & p_bits;
	}

	void _replace_dirty_mask(uint32_t p_mask) const;
	void _set_dirty_bits(uint32_t p_bits) const;
	void _clear_dirty_bits(uint32_t p_bits) const;

	void _update_gizmos();
	void _notify_dirty();
	void _propagate_transform_changed(Node3D* p_origin);

	void _propagate_visibility_changed();

	void _propagate_visibility_parent();
	void _update_visibility_parent(bool p_update_root);
	void _propagate_transform_changed_deferred();

protected:
	_FORCE_INLINE_ void set_ignore_transform_notification(bool p_ignore)
	{
		data.ignore_notification = p_ignore;
	}

	_FORCE_INLINE_ void _update_local_transform() const;
	_FORCE_INLINE_ void _update_rotation_and_scale() const;

	void _set_vi_visible(bool p_visible) { data.vi_visible = p_visible; }

	bool _is_vi_visible() const { return data.vi_visible; }

	Transform3D _get_global_transform_interpolated(real_t p_interpolation_fraction);

	const Transform3D& _get_cached_global_transform_interpolated() const
	{
		return data.global_transform_interpolated;
	}

	void _disable_client_physics_interpolation();

	// Calling this announces to the FTI system that a node has been moved,
	// or requires an update in terms of interpolation
	// (e.g. changing Camera zoom even if position hasn't changed).
	void fti_notify_node_changed(bool p_transform_changed = true);

	// Opportunity after FTI to update the servers
	// with global_transform_interpolated,
	// and any custom interpolated data in derived classes.
	// Make sure to call the parent class fti_update_servers(),
	// so all data is updated to the servers.
public:
	virtual void fti_update_servers_xform() {}

	virtual void fti_update_servers_property() {}

	// Pump the FTI data, also gives a chance for inherited classes
	// to pump custom data, but they *must* call the base class here too.
	// This is the opportunity for classes to move current values for
	// transforms and properties to stored previous values,
	// and this should take place both on ticks, and during resets.
	virtual void fti_pump_xform();

	virtual void fti_pump_property() {}

protected:
	void _notification(int p_what);
	VOLTAIRE_NOTIFICATION(Node3D, Node)
	static void _bind_methods();

	bool _property_can_revert(const String& p_name) const;

public:
	enum
	{
		NOTIFICATION_TRANSFORM_CHANGED = 2000, // Keep in sync with SceneTree.
		NOTIFICATION_ENTER_WORLD = 41,
		NOTIFICATION_EXIT_WORLD = 42,
		NOTIFICATION_VISIBILITY_CHANGED = 43,
		NOTIFICATION_LOCAL_TRANSFORM_CHANGED = 44,
	};

	Node3D* get_parent_node_3d() const;

	Ref<World3D> get_world_3d() const;

	void set_position(const Vector3& p_position);

	void set_rotation_edit_mode(RotationEditMode p_mode);
	RotationEditMode get_rotation_edit_mode() const;

	void set_rotation_order(EulerOrder p_order);
	void set_rotation(const Vector3& p_euler_rad);
	void set_rotation_degrees(const Vector3& p_euler_degrees);
	void set_scale(const Vector3& p_scale);

	void set_global_position(const Vector3& p_position);
	void set_global_basis(const Basis& p_basis);
	void set_global_rotation(const Vector3& p_euler_rad);
	void set_global_rotation_degrees(const Vector3& p_euler_degrees);

	Vector3 get_position() const;

	EulerOrder get_rotation_order() const;
	Vector3 get_rotation() const;
	Vector3 get_rotation_degrees() const;
	Vector3 get_scale() const;

	Vector3 get_global_position() const;
	Basis get_global_basis() const;
	Vector3 get_global_rotation() const;
	Vector3 get_global_rotation_degrees() const;

	void set_transform(const Transform3D& p_transform);
	void set_basis(const Basis& p_basis);
	void set_quaternion(const Quaternion& p_quaternion);
	void set_global_transform(const Transform3D& p_transform);

	Transform3D get_transform() const;
	Basis get_basis() const;
	Quaternion get_quaternion() const;
	Transform3D get_global_transform() const;

	Transform3D get_global_transform_interpolated();
	bool update_client_physics_interpolation_data();

#ifdef TOOLS_ENABLED
	virtual Transform3D get_global_gizmo_transform() const;
	virtual Transform3D get_local_gizmo_transform() const;

	virtual void set_transform_gizmo_visible(bool p_enabled)
	{
		data.transform_gizmo_visible = p_enabled;
	}

	virtual bool is_transform_gizmo_visible() const { return data.transform_gizmo_visible; }
#endif
	void reparent(Node* p_parent, bool p_keep_global_transform);
	void set_disable_gizmos(bool p_enabled);
	void update_gizmos();
	void clear_subgizmo_selection();
	void clear_gizmos();

	void set_as_top_level(bool p_enabled);
	void set_as_top_level_keep_local(bool p_enabled);
	bool is_set_as_top_level() const;

	void set_disable_scale(bool p_enabled);
	bool is_scale_disabled() const;

	_FORCE_INLINE_ bool is_inside_world() const { return data.inside_world; }

	Transform3D get_relative_transform(const Node* p_parent) const;

	void rotate(const Vector3& p_axis, real_t p_angle);
	void rotate_x(real_t p_angle);
	void rotate_y(real_t p_angle);
	void rotate_z(real_t p_angle);
	void translate(const Vector3& p_offset);
	void scale(const Vector3& p_ratio);

	void rotate_object_local(const Vector3& p_axis, real_t p_angle);
	void scale_object_local(const Vector3& p_scale);
	void translate_object_local(const Vector3& p_offset);

	void global_rotate(const Vector3& p_axis, real_t p_angle);
	void global_scale(const Vector3& p_scale);
	void global_translate(const Vector3& p_offset);

	void look_at(
		const Vector3& p_target, const Vector3& p_up = Vector3::UP, bool p_use_model_front = false);
	void look_at_from_position(const Vector3& p_pos, const Vector3& p_target,
		const Vector3& p_up = Vector3::UP, bool p_use_model_front = false);

	Vector3 to_local(Vector3 p_global) const;
	Vector3 to_global(Vector3 p_local) const;

	void set_notify_transform(bool p_enabled);
	bool is_transform_notification_enabled() const;

	void set_notify_local_transform(bool p_enabled);
	bool is_local_transform_notification_enabled() const;

	void orthonormalize();
	void set_identity();

	void set_visible(bool p_visible);
	void show();
	void hide();
	bool is_visible() const;
	bool is_visible_in_tree() const;

	void force_update_transform();

	void set_visibility_parent(const NodePath& p_path);
	NodePath get_visibility_parent() const;

	virtual bool has_render_instance() const { return false; }
	virtual CollisionState3D* get_collision_state_3d() { return nullptr; }
	virtual const CollisionState3D* get_collision_state_3d() const { return nullptr; }

	Node3D() = default;
	~Node3D();
};

#include "core/io/ip.h"
#include "core/math/vector2.h"
#include "core/io/ip.h"

namespace PhysicsServer3DTypes
{

using RayParameters = PhysicsRayParametersT<Vector3>;
using RayResult = PhysicsRayResultT<Vector3>;
using ShapeResult = PhysicsShapeResult;
using PointParameters = PhysicsPointParametersT<Vector3>;

using ShapeParameters = PhysicsShapeParametersT<Vector3, Transform3D>;

using ShapeRestInfo = PhysicsShapeRestInfoT<Vector3>;

using MotionParameters = std::tuple<Transform3D, Vector3, real_t, int, bool, HashSet<RID>, bool>;
inline MotionParameters make_motion_params(const Transform3D& p_from = Transform3D(), const Vector3& p_motion = Vector3(), real_t p_margin = 0.001)
{
	return MotionParameters(p_from, p_motion, p_margin, 1, false, HashSet<RID>(), false);
}

using MotionCollision = Pair<Pair<std::array<Vector3, 4>, real_t>, Pair<RID, Pair<int, int>>>;
inline constexpr int MOTION_MAX_COLLISIONS = 32;
using MotionResult = std::tuple<Vector3, Vector3, real_t, real_t, real_t, std::array<MotionCollision, MOTION_MAX_COLLISIONS>, int>;

#ifndef DISABLE_DEPRECATED
// Graveyard.
#endif

} // namespace PhysicsServer3DTypes

// Alias to make it easier to use.
#define PS3DT PhysicsServer3DTypes

#include "core/io/ip.h"

#include "core/io/ip.h"

#include "core/io/ip.h"

class Resource;

class JoltBody3D;
class JoltSpace3D;

class PhysicsDirectSpaceState3D final
{
	JoltSpace3D* space = nullptr;

public:
	PhysicsDirectSpaceState3D() = default;
	explicit PhysicsDirectSpaceState3D(JoltSpace3D* p_space);

	bool intersect_ray(
		const PS3DT::RayParameters& p_parameters, PS3DT::RayResult& r_result);
	int intersect_point(const PS3DT::PointParameters& p_parameters,
		PS3DT::ShapeResult* r_results, int p_result_max);
	int intersect_shape(const PS3DT::ShapeParameters& p_parameters,
		PS3DT::ShapeResult* r_results, int p_result_max);
	bool cast_motion(const PS3DT::ShapeParameters& p_parameters, real_t& r_closest_safe,
		real_t& r_closest_unsafe, PS3DT::ShapeRestInfo* r_info = nullptr);
	bool collide_shape(const PS3DT::ShapeParameters& p_parameters, Vector3* r_results,
		int p_result_max, int& r_result_count);
	bool rest_info(
		const PS3DT::ShapeParameters& p_parameters, PS3DT::ShapeRestInfo* r_info);
	Vector3 get_closest_point_to_object_volume(
		RID p_object, Vector3 p_point) const;

	bool body_test_motion(const JoltBody3D& p_body, const PS3DT::MotionParameters& p_parameters,
		PS3DT::MotionResult* r_result) const;

	JoltSpace3D& get_space() const { return *space; }
};

class JoltBody3D;

class PhysicsDirectBodyState3D final
{
	JoltBody3D* body = nullptr;

public:
	PhysicsDirectBodyState3D() = default;
	explicit PhysicsDirectBodyState3D(JoltBody3D* p_body);

	Vector3 get_total_gravity() const;
	real_t get_total_angular_damp() const;
	real_t get_total_linear_damp() const;

	Vector3 get_center_of_mass() const;
	Vector3 get_center_of_mass_local() const;
	Basis get_principal_inertia_axes() const;
	real_t get_inverse_mass() const;
	Vector3 get_inverse_inertia() const;
	Basis get_inverse_inertia_tensor() const;

	void set_linear_velocity(const Vector3& p_velocity);
	Vector3 get_linear_velocity() const;

	void set_angular_velocity(const Vector3& p_velocity);
	Vector3 get_angular_velocity() const;

	void set_transform(const Transform3D& p_transform);
	Transform3D get_transform() const;

	Vector3 get_velocity_at_local_position(const Vector3& p_position) const;

	void apply_central_impulse(const Vector3& p_impulse);
	void apply_impulse(const Vector3& p_impulse, const Vector3& p_position = Vector3());
	void apply_torque_impulse(const Vector3& p_impulse);

	void apply_central_force(const Vector3& p_force);
	void apply_force(const Vector3& p_force, const Vector3& p_position = Vector3());
	void apply_torque(const Vector3& p_torque);

	void add_constant_central_force(const Vector3& p_force);
	void add_constant_force(const Vector3& p_force, const Vector3& p_position = Vector3());
	void add_constant_torque(const Vector3& p_torque);

	void set_constant_force(const Vector3& p_force);
	Vector3 get_constant_force() const;

	void set_constant_torque(const Vector3& p_torque);
	Vector3 get_constant_torque() const;

	void set_sleep_state(bool p_sleep);
	bool is_sleeping() const;

	void set_collision_layer(uint32_t p_layer);
	uint32_t get_collision_layer() const;

	void set_collision_mask(uint32_t p_mask);
	uint32_t get_collision_mask() const;

	int get_contact_count() const;

	Vector3 get_contact_local_position(int p_contact_idx) const;
	Vector3 get_contact_local_normal(int p_contact_idx) const;
	Vector3 get_contact_impulse(int p_contact_idx) const;
	int get_contact_local_shape(int p_contact_idx) const;
	Vector3 get_contact_local_velocity_at_position(int p_contact_idx) const;

	RID get_contact_collider(int p_contact_idx) const;
	Vector3 get_contact_collider_position(int p_contact_idx) const;
	int get_contact_collider_shape(int p_contact_idx) const;
	Vector3 get_contact_collider_velocity_at_position(int p_contact_idx) const;

	real_t get_step() const;
	void integrate_forces();

	PhysicsDirectSpaceState3D* get_space_state();
};

namespace PhysicsServer3DEnums
{

/* SHAPE API */

enum ShapeType
{
	SHAPE_WORLD_BOUNDARY,  ///< plane:"plane"
	SHAPE_SEPARATION_RAY,  ///< float:"length"
	SHAPE_SPHERE,		   ///< float:"radius"
	SHAPE_BOX,			   ///< vec3:"extents"
	SHAPE_CAPSULE,		   ///< dict( float:"radius", float:"height"):capsule
	SHAPE_CYLINDER,		   ///< dict( float:"radius", float:"height"):cylinder
	SHAPE_CONVEX_POLYGON,  ///< array of planes:"planes"
	SHAPE_CONCAVE_POLYGON, ///< vector3 array:"triangles" , or Dictionary with "indices" (int array)
						   ///< and "triangles" (Vector3 array)
	SHAPE_HEIGHTMAP, ///< dict( int:"width", int:"depth",float:"cell_size", float_array:"heights"
	SHAPE_SOFT_BODY, ///< Used internally, can't be created from the physics server.
	SHAPE_CUSTOM,	 ///< Server-Implementation based custom shape, calling shape_create() with this
					 ///< value will result in an error
};

/* SPACE API */

enum SpaceParameter
{
	SPACE_PARAM_CONTACT_RECYCLE_RADIUS,
	SPACE_PARAM_CONTACT_MAX_SEPARATION,
	SPACE_PARAM_CONTACT_MAX_ALLOWED_PENETRATION,
	SPACE_PARAM_CONTACT_DEFAULT_BIAS,
	SPACE_PARAM_BODY_LINEAR_VELOCITY_SLEEP_THRESHOLD,
	SPACE_PARAM_BODY_ANGULAR_VELOCITY_SLEEP_THRESHOLD,
	SPACE_PARAM_BODY_TIME_TO_SLEEP,
	SPACE_PARAM_SOLVER_ITERATIONS,
};

/* AREA API */

enum AreaParameter
{
	AREA_PARAM_GRAVITY_OVERRIDE_MODE,
	AREA_PARAM_GRAVITY,
	AREA_PARAM_GRAVITY_VECTOR,
	AREA_PARAM_GRAVITY_IS_POINT,
	AREA_PARAM_GRAVITY_POINT_UNIT_DISTANCE,
	AREA_PARAM_LINEAR_DAMP_OVERRIDE_MODE,
	AREA_PARAM_LINEAR_DAMP,
	AREA_PARAM_ANGULAR_DAMP_OVERRIDE_MODE,
	AREA_PARAM_ANGULAR_DAMP,
	AREA_PARAM_PRIORITY,
	AREA_PARAM_WIND_FORCE_MAGNITUDE,
	AREA_PARAM_WIND_SOURCE,
	AREA_PARAM_WIND_DIRECTION,
	AREA_PARAM_WIND_ATTENUATION_FACTOR,
};

enum AreaSpaceOverrideMode
{
	AREA_SPACE_OVERRIDE_DISABLED,
	AREA_SPACE_OVERRIDE_COMBINE,
	AREA_SPACE_OVERRIDE_COMBINE_REPLACE,
	AREA_SPACE_OVERRIDE_REPLACE,
	AREA_SPACE_OVERRIDE_REPLACE_COMBINE
};

/* BODY API */

enum BodyMode
{
	BODY_MODE_STATIC,
	BODY_MODE_KINEMATIC,
	BODY_MODE_RIGID,
	BODY_MODE_RIGID_LINEAR,
};

enum BodyDampMode
{
	BODY_DAMP_MODE_COMBINE,
	BODY_DAMP_MODE_REPLACE,
};

enum BodyParameter
{
	BODY_PARAM_BOUNCE,
	BODY_PARAM_FRICTION,
	BODY_PARAM_MASS, ///< unused for static, always infinite
	BODY_PARAM_INERTIA,
	BODY_PARAM_CENTER_OF_MASS,
	BODY_PARAM_GRAVITY_SCALE,
	BODY_PARAM_LINEAR_DAMP_MODE,
	BODY_PARAM_ANGULAR_DAMP_MODE,
	BODY_PARAM_LINEAR_DAMP,
	BODY_PARAM_ANGULAR_DAMP,
	BODY_PARAM_MAX,
};

enum BodyState
{
	BODY_STATE_TRANSFORM,
	BODY_STATE_LINEAR_VELOCITY,
	BODY_STATE_ANGULAR_VELOCITY,
	BODY_STATE_SLEEPING,
	BODY_STATE_CAN_SLEEP
};

enum BodyAxis
{
	BODY_AXIS_LINEAR_X = 1 << 0,
	BODY_AXIS_LINEAR_Y = 1 << 1,
	BODY_AXIS_LINEAR_Z = 1 << 2,
	BODY_AXIS_ANGULAR_X = 1 << 3,
	BODY_AXIS_ANGULAR_Y = 1 << 4,
	BODY_AXIS_ANGULAR_Z = 1 << 5
};

/* JOINT API */

enum JointType
{
	JOINT_TYPE_PIN,
	JOINT_TYPE_HINGE,
	JOINT_TYPE_SLIDER,
	JOINT_TYPE_CONE_TWIST,
	JOINT_TYPE_6DOF,
	JOINT_TYPE_MAX,

};

enum PinJointParam
{
	PIN_JOINT_BIAS,
	PIN_JOINT_DAMPING,
	PIN_JOINT_IMPULSE_CLAMP
};

enum HingeJointParam
{
	HINGE_JOINT_BIAS,
	HINGE_JOINT_LIMIT_UPPER,
	HINGE_JOINT_LIMIT_LOWER,
	HINGE_JOINT_LIMIT_BIAS,
	HINGE_JOINT_LIMIT_SOFTNESS,
	HINGE_JOINT_LIMIT_RELAXATION,
	HINGE_JOINT_MOTOR_TARGET_VELOCITY,
	HINGE_JOINT_MOTOR_MAX_IMPULSE,
	HINGE_JOINT_MAX
};

enum HingeJointFlag
{
	HINGE_JOINT_FLAG_USE_LIMIT,
	HINGE_JOINT_FLAG_ENABLE_MOTOR,
	HINGE_JOINT_FLAG_MAX
};

enum SliderJointParam
{
	SLIDER_JOINT_LINEAR_LIMIT_UPPER,
	SLIDER_JOINT_LINEAR_LIMIT_LOWER,
	SLIDER_JOINT_LINEAR_LIMIT_SOFTNESS,
	SLIDER_JOINT_LINEAR_LIMIT_RESTITUTION,
	SLIDER_JOINT_LINEAR_LIMIT_DAMPING,
	SLIDER_JOINT_LINEAR_MOTION_SOFTNESS,
	SLIDER_JOINT_LINEAR_MOTION_RESTITUTION,
	SLIDER_JOINT_LINEAR_MOTION_DAMPING,
	SLIDER_JOINT_LINEAR_ORTHOGONAL_SOFTNESS,
	SLIDER_JOINT_LINEAR_ORTHOGONAL_RESTITUTION,
	SLIDER_JOINT_LINEAR_ORTHOGONAL_DAMPING,

	SLIDER_JOINT_ANGULAR_LIMIT_UPPER,
	SLIDER_JOINT_ANGULAR_LIMIT_LOWER,
	SLIDER_JOINT_ANGULAR_LIMIT_SOFTNESS,
	SLIDER_JOINT_ANGULAR_LIMIT_RESTITUTION,
	SLIDER_JOINT_ANGULAR_LIMIT_DAMPING,
	SLIDER_JOINT_ANGULAR_MOTION_SOFTNESS,
	SLIDER_JOINT_ANGULAR_MOTION_RESTITUTION,
	SLIDER_JOINT_ANGULAR_MOTION_DAMPING,
	SLIDER_JOINT_ANGULAR_ORTHOGONAL_SOFTNESS,
	SLIDER_JOINT_ANGULAR_ORTHOGONAL_RESTITUTION,
	SLIDER_JOINT_ANGULAR_ORTHOGONAL_DAMPING,
	SLIDER_JOINT_MAX
};

enum ConeTwistJointParam
{
	CONE_TWIST_JOINT_SWING_SPAN,
	CONE_TWIST_JOINT_TWIST_SPAN,
	CONE_TWIST_JOINT_BIAS,
	CONE_TWIST_JOINT_SOFTNESS,
	CONE_TWIST_JOINT_RELAXATION,
	CONE_TWIST_MAX
};

enum G6DOFJointAxisParam
{
	G6DOF_JOINT_LINEAR_LOWER_LIMIT,
	G6DOF_JOINT_LINEAR_UPPER_LIMIT,
	G6DOF_JOINT_LINEAR_LIMIT_SOFTNESS,
	G6DOF_JOINT_LINEAR_RESTITUTION,
	G6DOF_JOINT_LINEAR_DAMPING,
	G6DOF_JOINT_LINEAR_MOTOR_TARGET_VELOCITY,
	G6DOF_JOINT_LINEAR_MOTOR_FORCE_LIMIT,
	G6DOF_JOINT_LINEAR_SPRING_STIFFNESS,
	G6DOF_JOINT_LINEAR_SPRING_DAMPING,
	G6DOF_JOINT_LINEAR_SPRING_EQUILIBRIUM_POINT,
	G6DOF_JOINT_ANGULAR_LOWER_LIMIT,
	G6DOF_JOINT_ANGULAR_UPPER_LIMIT,
	G6DOF_JOINT_ANGULAR_LIMIT_SOFTNESS,
	G6DOF_JOINT_ANGULAR_DAMPING,
	G6DOF_JOINT_ANGULAR_RESTITUTION,
	G6DOF_JOINT_ANGULAR_FORCE_LIMIT,
	G6DOF_JOINT_ANGULAR_ERP,
	G6DOF_JOINT_ANGULAR_MOTOR_TARGET_VELOCITY,
	G6DOF_JOINT_ANGULAR_MOTOR_FORCE_LIMIT,
	G6DOF_JOINT_ANGULAR_SPRING_STIFFNESS,
	G6DOF_JOINT_ANGULAR_SPRING_DAMPING,
	G6DOF_JOINT_ANGULAR_SPRING_EQUILIBRIUM_POINT,
	G6DOF_JOINT_LINEAR_DRIVE_FORCE_LIMIT,
	G6DOF_JOINT_ANGULAR_DRIVE_TORQUE_LIMIT,
	G6DOF_JOINT_MAX
};

enum G6DOFJointAxisFlag
{
	G6DOF_JOINT_FLAG_ENABLE_LINEAR_LIMIT,
	G6DOF_JOINT_FLAG_ENABLE_ANGULAR_LIMIT,
	G6DOF_JOINT_FLAG_ENABLE_ANGULAR_SPRING,
	G6DOF_JOINT_FLAG_ENABLE_LINEAR_SPRING,
	G6DOF_JOINT_FLAG_ENABLE_ANGULAR_MOTOR,
#ifndef DISABLE_DEPRECATED
	G6DOF_JOINT_FLAG_ENABLE_MOTOR = G6DOF_JOINT_FLAG_ENABLE_ANGULAR_MOTOR,
#endif // DISABLE_DEPRECATED
	G6DOF_JOINT_FLAG_ENABLE_LINEAR_MOTOR,
	G6DOF_JOINT_FLAG_MAX
};

/* QUERY API */

enum AreaBodyStatus
{
	AREA_BODY_ADDED,
	AREA_BODY_REMOVED
};

enum ProcessInfo
{
	INFO_ACTIVE_OBJECTS,
	INFO_COLLISION_PAIRS,
	INFO_ISLAND_COUNT
};

#ifndef DISABLE_DEPRECATED
// Graveyard.
#endif

} // namespace PhysicsServer3DEnums

// Alias to make it easier to use.
#define PS3DE PhysicsServer3DEnums

#include "core/io/ip.h"
#include "core/math/vector2.h"
#include "core/string/ustring.h"

using PhysicsServer3DRenderingServerHandler = std::tuple<RID, int, Vector<uint8_t>, uint32_t, uint32_t, uint32_t, uint32_t, uint8_t*>;
inline bool ps3d_rsh_is_ready(const PhysicsServer3DRenderingServerHandler& r_h, RID p_mesh_rid) { return std::get<0>(r_h).is_valid() && std::get<0>(r_h) == p_mesh_rid; }
void ps3d_rsh_prepare(PhysicsServer3DRenderingServerHandler& r_h, RID p_mesh_rid, int p_surface);
void ps3d_rsh_clear(PhysicsServer3DRenderingServerHandler& r_h);
void ps3d_rsh_open(PhysicsServer3DRenderingServerHandler& r_h);
void ps3d_rsh_close(PhysicsServer3DRenderingServerHandler& r_h);
void ps3d_rsh_commit_changes(PhysicsServer3DRenderingServerHandler& r_h);
void ps3d_rsh_set_vertex(PhysicsServer3DRenderingServerHandler& r_h, int p_vertex_id, const Vector3& p_vertex);
void ps3d_rsh_set_normal(PhysicsServer3DRenderingServerHandler& r_h, int p_vertex_id, const Vector3& p_normal);
void ps3d_rsh_set_aabb(PhysicsServer3DRenderingServerHandler& r_h, const AABB& p_aabb);

#include "core/io/ip.h"

class JoltPhysicsServer3D;
class PhysicsDirectSpaceState3D;
template <typename T> class TypedArray;

template <typename T> class Ref;

namespace PhysicsServer3D
{
	inline JoltPhysicsServer3D* server = nullptr;

	void initialize(bool p_on_separate_thread = false);
	void finalize();
	_FORCE_INLINE_ bool is_initialized() { return server != nullptr; }
	_FORCE_INLINE_ JoltPhysicsServer3D* get_driver() { return server; }

	void soft_body_update_rendering_server(RID p_body, PhysicsServer3DRenderingServerHandler* rp_rendering_server_handler);
	RID shape_create(PS3DE::ShapeType p_shape);
	RID world_boundary_shape_create();
	RID separation_ray_shape_create();
	RID sphere_shape_create();
	RID box_shape_create();
	RID capsule_shape_create();
	RID cylinder_shape_create();
	RID convex_polygon_shape_create();
	RID concave_polygon_shape_create();
	RID heightmap_shape_create();
	RID custom_shape_create();
	void shape_set_custom_solver_bias(RID p_shape, real_t p_bias);
	PS3DE::ShapeType shape_get_type(RID p_shape);
	void shape_set_margin(RID p_shape, real_t p_margin);
	real_t shape_get_margin(RID p_shape);
	real_t shape_get_custom_solver_bias(RID p_shape);
	RID space_create();
	void space_set_active(RID p_space, bool p_active);
	bool space_is_active(RID p_space);
	void space_set_param(RID p_space, PS3DE::SpaceParameter p_param, real_t p_value);
	real_t space_get_param(RID p_space, PS3DE::SpaceParameter p_param);
	PhysicsDirectSpaceState3D* space_get_direct_state(RID p_space);
	void space_set_debug_contacts(RID p_space, int p_max_contacts);
	Vector<Vector3> space_get_contacts(RID p_space);
	int space_get_contact_count(RID p_space);
	RID area_create();
	void area_set_space(RID p_area, RID p_space);
	RID area_get_space(RID p_area);
	void area_add_shape(RID p_area, RID p_shape, const Transform3D& p_transform = Transform3D(), bool p_disabled = false);
	void area_set_shape(RID p_area, int p_shape_idx, RID p_shape);
	void area_set_shape_transform(RID p_area, int p_shape_idx, const Transform3D& p_transform);
	int area_get_shape_count(RID p_area);
	RID area_get_shape(RID p_area, int p_shape_idx);
	Transform3D area_get_shape_transform(RID p_area, int p_shape_idx);
	void area_remove_shape(RID p_area, int p_shape_idx);
	void area_clear_shapes(RID p_area);
	void area_set_shape_disabled(RID p_area, int p_shape_idx, bool p_disabled);
	void area_set_transform(RID p_area, const Transform3D& p_transform);
	Transform3D area_get_transform(RID p_area);
	void area_set_collision_layer(RID p_area, uint32_t p_layer);
	uint32_t area_get_collision_layer(RID p_area);
	void area_set_collision_mask(RID p_area, uint32_t p_mask);
	uint32_t area_get_collision_mask(RID p_area);
	void area_set_monitorable(RID p_area, bool p_monitorable);
	void area_set_ray_pickable(RID p_area, bool p_enable);
	RID body_create();
	void body_set_space(RID p_body, RID p_space);
	RID body_get_space(RID p_body);
	void body_set_mode(RID p_body, PS3DE::BodyMode p_mode);
	PS3DE::BodyMode body_get_mode(RID p_body);
	void body_add_shape(RID p_body, RID p_shape, const Transform3D& p_transform = Transform3D(), bool p_disabled = false);
	void body_set_shape(RID p_body, int p_shape_idx, RID p_shape);
	void body_set_shape_transform(RID p_body, int p_shape_idx, const Transform3D& p_transform);
	int body_get_shape_count(RID p_body);
	RID body_get_shape(RID p_body, int p_shape_idx);
	Transform3D body_get_shape_transform(RID p_body, int p_shape_idx);
	void body_remove_shape(RID p_body, int p_shape_idx);
	void body_clear_shapes(RID p_body);
	void body_set_shape_disabled(RID p_body, int p_shape_idx, bool p_disabled);
	void body_set_enable_continuous_collision_detection(RID p_body, bool p_enable);
	bool body_is_continuous_collision_detection_enabled(RID p_body);
	void body_set_collision_layer(RID p_body, uint32_t p_layer);
	uint32_t body_get_collision_layer(RID p_body);
	void body_set_collision_mask(RID p_body, uint32_t p_mask);
	uint32_t body_get_collision_mask(RID p_body);
	void body_set_collision_priority(RID p_body, real_t p_priority);
	real_t body_get_collision_priority(RID p_body);
	void body_set_user_flags(RID p_body, uint32_t p_flags);
	uint32_t body_get_user_flags(RID p_body);
	void body_reset_mass_properties(RID p_body);
	void body_apply_central_impulse(RID p_body, const Vector3& p_impulse);
	void body_apply_impulse(RID p_body, const Vector3& p_impulse, const Vector3& p_position = Vector3());
	void body_apply_torque_impulse(RID p_body, const Vector3& p_impulse);
	void body_apply_central_force(RID p_body, const Vector3& p_force);
	void body_apply_force(RID p_body, const Vector3& p_force, const Vector3& p_position = Vector3());
	void body_apply_torque(RID p_body, const Vector3& p_torque);
	void body_add_constant_central_force(RID p_body, const Vector3& p_force);
	void body_add_constant_force(RID p_body, const Vector3& p_force, const Vector3& p_position = Vector3());
	void body_add_constant_torque(RID p_body, const Vector3& p_torque);
	void body_set_constant_force(RID p_body, const Vector3& p_force);
	Vector3 body_get_constant_force(RID p_body);
	void body_set_constant_torque(RID p_body, const Vector3& p_torque);
	Vector3 body_get_constant_torque(RID p_body);
	void body_set_axis_velocity(RID p_body, const Vector3& p_axis_velocity);
	void body_set_axis_lock(RID p_body, PS3DE::BodyAxis p_axis, bool p_lock);
	bool body_is_axis_locked(RID p_body, PS3DE::BodyAxis p_axis);
	void body_add_collision_exception(RID p_body, RID p_body_b);
	void body_remove_collision_exception(RID p_body, RID p_body_b);
	void body_get_collision_exceptions(RID p_body, List<RID>* p_exceptions);
	void body_set_max_contacts_reported(RID p_body, int p_contacts);
	int body_get_max_contacts_reported(RID p_body);
	void body_set_contacts_reported_depth_threshold(RID p_body, real_t p_threshold);
	real_t body_get_contacts_reported_depth_threshold(RID p_body);
	void body_set_omit_force_integration(RID p_body, bool p_omit);
	bool body_is_omitting_force_integration(RID p_body);
	void body_set_ray_pickable(RID p_body, bool p_enable);
	PhysicsDirectBodyState3D* body_get_direct_state(RID p_body);
	bool body_test_motion(RID p_body, const PS3DT::MotionParameters& p_parameters, PS3DT::MotionResult* r_result = nullptr);
	RID soft_body_create();
	void soft_body_set_space(RID p_body, RID p_space);
	RID soft_body_get_space(RID p_body);
	void soft_body_set_mesh(RID p_body, RID p_mesh);
	AABB soft_body_get_bounds(RID p_body);
	void soft_body_set_collision_layer(RID p_body, uint32_t p_layer);
	uint32_t soft_body_get_collision_layer(RID p_body);
	void soft_body_set_collision_mask(RID p_body, uint32_t p_mask);
	uint32_t soft_body_get_collision_mask(RID p_body);
	void soft_body_add_collision_exception(RID p_body, RID p_body_b);
	void soft_body_remove_collision_exception(RID p_body, RID p_body_b);
	void soft_body_get_collision_exceptions(RID p_body, List<RID>* p_exceptions);
	void soft_body_set_transform(RID p_body, const Transform3D& p_transform);
	void soft_body_set_ray_pickable(RID p_body, bool p_enable);
	void soft_body_set_simulation_precision(RID p_body, int p_simulation_precision);
	int soft_body_get_simulation_precision(RID p_body);
	void soft_body_set_total_mass(RID p_body, real_t p_total_mass);
	real_t soft_body_get_total_mass(RID p_body);
	void soft_body_set_linear_stiffness(RID p_body, real_t p_stiffness);
	real_t soft_body_get_linear_stiffness(RID p_body);
	void soft_body_set_shrinking_factor(RID p_body, real_t p_shrinking_factor);
	real_t soft_body_get_shrinking_factor(RID p_body);
	void soft_body_set_pressure_coefficient(RID p_body, real_t p_pressure_coefficient);
	real_t soft_body_get_pressure_coefficient(RID p_body);
	void soft_body_set_damping_coefficient(RID p_body, real_t p_damping_coefficient);
	real_t soft_body_get_damping_coefficient(RID p_body);
	void soft_body_set_drag_coefficient(RID p_body, real_t p_drag_coefficient);
	real_t soft_body_get_drag_coefficient(RID p_body);
	void soft_body_move_point(RID p_body, int p_point_index, const Vector3& p_global_position);
	Vector3 soft_body_get_point_global_position(RID p_body, int p_point_index);
	void soft_body_apply_point_impulse(RID p_body, int p_point_index, const Vector3& p_impulse);
	void soft_body_apply_point_force(RID p_body, int p_point_index, const Vector3& p_force);
	void soft_body_apply_central_impulse(RID p_body, const Vector3& p_impulse);
	void soft_body_apply_central_force(RID p_body, const Vector3& p_force);
	void soft_body_remove_all_pinned_points(RID p_body);
	void soft_body_pin_point(RID p_body, int p_point_index, bool p_pin);
	bool soft_body_is_point_pinned(RID p_body, int p_point_index);
	RID joint_create();
	void joint_clear(RID p_joint);
	PS3DE::JointType joint_get_type(RID p_joint);
	void joint_set_solver_priority(RID p_joint, int p_priority);
	int joint_get_solver_priority(RID p_joint);
	void joint_disable_collisions_between_bodies(RID p_joint, bool p_disable);
	bool joint_is_disabled_collisions_between_bodies(RID p_joint);
	void joint_make_pin(RID p_joint, RID p_body_A, const Vector3& p_local_A, RID p_body_B, const Vector3& p_local_B);
	void pin_joint_set_param(RID p_joint, PS3DE::PinJointParam p_param, real_t p_value);
	real_t pin_joint_get_param(RID p_joint, PS3DE::PinJointParam p_param);
	void pin_joint_set_local_a(RID p_joint, const Vector3& p_A);
	Vector3 pin_joint_get_local_a(RID p_joint);
	void pin_joint_set_local_b(RID p_joint, const Vector3& p_B);
	Vector3 pin_joint_get_local_b(RID p_joint);
	void joint_make_hinge(RID p_joint, RID p_body_A, const Transform3D& p_hinge_A, RID p_body_B, const Transform3D& p_hinge_B);
	void joint_make_hinge_simple(RID p_joint, RID p_body_A, const Vector3& p_pivot_A, const Vector3& p_axis_A, RID p_body_B, const Vector3& p_pivot_B, const Vector3& p_axis_B);
	void hinge_joint_set_param(RID p_joint, PS3DE::HingeJointParam p_param, real_t p_value);
	real_t hinge_joint_get_param(RID p_joint, PS3DE::HingeJointParam p_param);
	void hinge_joint_set_flag(RID p_joint, PS3DE::HingeJointFlag p_flag, bool p_enabled);
	bool hinge_joint_get_flag(RID p_joint, PS3DE::HingeJointFlag p_flag);
	void joint_make_slider(RID p_joint, RID p_body_A, const Transform3D& p_local_frame_A, RID p_body_B, const Transform3D& p_local_frame_B);
	void slider_joint_set_param(RID p_joint, PS3DE::SliderJointParam p_param, real_t p_value);
	real_t slider_joint_get_param(RID p_joint, PS3DE::SliderJointParam p_param);
	void joint_make_cone_twist(RID p_joint, RID p_body_A, const Transform3D& p_local_frame_A, RID p_body_B, const Transform3D& p_local_frame_B);
	void cone_twist_joint_set_param(RID p_joint, PS3DE::ConeTwistJointParam p_param, real_t p_value);
	real_t cone_twist_joint_get_param(RID p_joint, PS3DE::ConeTwistJointParam p_param);
	void joint_make_generic_6dof(RID p_joint, RID p_body_A, const Transform3D& p_local_frame_A, RID p_body_B, const Transform3D& p_local_frame_B);
	void generic_6dof_joint_set_param(RID p_joint, Vector3::Axis, PS3DE::G6DOFJointAxisParam p_param, real_t p_value);
	real_t generic_6dof_joint_get_param(RID p_joint, Vector3::Axis, PS3DE::G6DOFJointAxisParam p_param);
	void generic_6dof_joint_set_flag(RID p_joint, Vector3::Axis, PS3DE::G6DOFJointAxisFlag p_flag, bool p_enable);
	bool generic_6dof_joint_get_flag(RID p_joint, Vector3::Axis, PS3DE::G6DOFJointAxisFlag p_flag);
	void generic_6dof_joint_set_angular_target_rotation(RID p_joint, const Quaternion& p_target_rotation);
	Quaternion generic_6dof_joint_get_angular_target_rotation(RID p_joint);
	void free_rid(RID p_rid);
	void set_active(bool p_active);
	void init();
	void step(real_t p_step);
	void sync();
	void flush_queries();
	void end_sync();
	void finish();
	bool is_flushing_queries();
	int get_process_info(PS3DE::ProcessInfo p_info);
#ifndef DISABLE_DEPRECATED
	[[deprecated("Use `free_rid()` instead.")]] inline void free(RID p_rid) { free_rid(p_rid); }
#endif // DISABLE_DEPRECATED

} // namespace PhysicsServer3D

namespace PhysicsServer3DConstants {

constexpr int MAX_CONTACTS_REPORTED_3D_MAX = 4096;

} // namespace PhysicsServer3DConstants

// Alias to make it easier to use.
#define PS3DC PhysicsServer3DConstants

#ifndef VOLTAIRE_GAME_MODULE
#include "core/io/ip.h"

class JoltArea3D;
class JoltBody3D;
class JoltJobSystem;
class JoltJoint3D;
class JoltShape3D;
class JoltSoftBody3D;
class JoltSpace3D;
class JoltTempAllocator;

class JoltPhysicsServer3D final
{
	mutable RID_PtrOwner<JoltSpace3D, true> space_owner;
	mutable RID_PtrOwner<JoltArea3D, true> area_owner;
	mutable RID_PtrOwner<JoltBody3D, true> body_owner{65536, 1048576};
	mutable RID_PtrOwner<JoltSoftBody3D, true> soft_body_owner;
	mutable RID_PtrOwner<JoltShape3D, true> shape_owner;
	mutable RID_PtrOwner<JoltJoint3D, true> joint_owner;

	HashSet<JoltSpace3D*> active_spaces;

	JoltJobSystem* job_system = nullptr;
	JoltTempAllocator* temp_allocator = nullptr;

	bool on_separate_thread = false;
	bool active = true;
	bool flushing_queries = false;
	bool doing_sync = false;

public:
	enum HingeJointParamJolt
	{
		HINGE_JOINT_LIMIT_SPRING_FREQUENCY = 100,
		HINGE_JOINT_LIMIT_SPRING_DAMPING,
		HINGE_JOINT_MOTOR_MAX_TORQUE,
	};

	enum HingeJointFlagJolt
	{
		HINGE_JOINT_FLAG_USE_LIMIT_SPRING = 100,
	};

	enum SliderJointParamJolt
	{
		SLIDER_JOINT_LIMIT_SPRING_FREQUENCY = 100,
		SLIDER_JOINT_LIMIT_SPRING_DAMPING,
		SLIDER_JOINT_MOTOR_TARGET_VELOCITY,
		SLIDER_JOINT_MOTOR_MAX_FORCE,
	};

	enum SliderJointFlagJolt
	{
		SLIDER_JOINT_FLAG_USE_LIMIT = 100,
		SLIDER_JOINT_FLAG_USE_LIMIT_SPRING,
		SLIDER_JOINT_FLAG_ENABLE_MOTOR,
	};

	enum ConeTwistJointParamJolt
	{
		CONE_TWIST_JOINT_SWING_MOTOR_TARGET_VELOCITY_Y = 100,
		CONE_TWIST_JOINT_SWING_MOTOR_TARGET_VELOCITY_Z,
		CONE_TWIST_JOINT_TWIST_MOTOR_TARGET_VELOCITY,
		CONE_TWIST_JOINT_SWING_MOTOR_MAX_TORQUE,
		CONE_TWIST_JOINT_TWIST_MOTOR_MAX_TORQUE,
	};

	enum ConeTwistJointFlagJolt
	{
		CONE_TWIST_JOINT_FLAG_USE_SWING_LIMIT = 100,
		CONE_TWIST_JOINT_FLAG_USE_TWIST_LIMIT,
		CONE_TWIST_JOINT_FLAG_ENABLE_SWING_MOTOR,
		CONE_TWIST_JOINT_FLAG_ENABLE_TWIST_MOTOR,
	};

	enum G6DOFJointAxisParamJolt
	{
		G6DOF_JOINT_LINEAR_SPRING_FREQUENCY = 100,
		G6DOF_JOINT_LINEAR_LIMIT_SPRING_FREQUENCY,
		G6DOF_JOINT_LINEAR_LIMIT_SPRING_DAMPING,
		G6DOF_JOINT_ANGULAR_SPRING_FREQUENCY,
	};

	enum G6DOFJointAxisFlagJolt
	{
		G6DOF_JOINT_FLAG_ENABLE_LINEAR_LIMIT_SPRING = 100,
		G6DOF_JOINT_FLAG_ENABLE_LINEAR_SPRING_FREQUENCY,
		G6DOF_JOINT_FLAG_ENABLE_ANGULAR_SPRING_FREQUENCY,
	};

public:
	explicit JoltPhysicsServer3D(bool p_on_separate_thread);
	~JoltPhysicsServer3D();

	RID shape_create(PS3DE::ShapeType p_shape);

	RID world_boundary_shape_create();
	RID separation_ray_shape_create();
	RID sphere_shape_create();
	RID box_shape_create();
	RID capsule_shape_create();
	RID cylinder_shape_create();
	RID convex_polygon_shape_create();
	RID concave_polygon_shape_create();
	RID heightmap_shape_create();
	RID custom_shape_create();

	void shape_set_custom_solver_bias(RID p_shape, real_t p_bias);

	void shape_set_margin(RID p_shape, real_t p_margin);
	real_t shape_get_margin(RID p_shape) const;

	PS3DE::ShapeType shape_get_type(RID p_shape) const;

	real_t shape_get_custom_solver_bias(RID p_shape) const;

	RID space_create();

	void space_set_active(RID p_space, bool p_active);
	bool space_is_active(RID p_space) const;

	void space_set_param(RID p_space, PS3DE::SpaceParameter p_param, real_t p_value);
	real_t space_get_param(RID p_space, PS3DE::SpaceParameter p_param) const;

	PhysicsDirectSpaceState3D* space_get_direct_state(RID p_space);

	void space_set_debug_contacts(RID p_space, int p_max_contacts);
	PackedVector3Array space_get_contacts(RID p_space) const;
	int space_get_contact_count(RID p_space) const;

	RID area_create();

	void area_set_space(RID p_area, RID p_space);
	RID area_get_space(RID p_area) const;

	void area_add_shape(RID p_area, RID p_shape,
		const Transform3D& p_transform = Transform3D(), bool p_disabled = false);

	void area_set_shape(RID p_area, int p_shape_idx, RID p_shape);
	RID area_get_shape(RID p_area, int p_shape_idx) const;

	void area_set_shape_transform(RID p_area, int p_shape_idx, const Transform3D& p_transform);
	Transform3D area_get_shape_transform(RID p_area, int p_shape_idx) const;

	void area_set_shape_disabled(RID p_area, int p_shape_idx, bool p_disabled);

	int area_get_shape_count(RID p_area) const;

	void area_remove_shape(RID p_area, int p_shape_idx);
	void area_clear_shapes(RID p_area);

	void area_set_transform(RID p_area, const Transform3D& p_transform);
	Transform3D area_get_transform(RID p_area) const;

	void area_set_collision_layer(RID p_area, uint32_t p_layer);
	uint32_t area_get_collision_layer(RID p_area) const;

	void area_set_collision_mask(RID p_area, uint32_t p_mask);
	uint32_t area_get_collision_mask(RID p_area) const;

	void area_set_monitorable(RID p_area, bool p_monitorable);

	void area_set_ray_pickable(RID p_area, bool p_enable);

	RID body_create();

	void body_set_space(RID p_body, RID p_space);
	RID body_get_space(RID p_body) const;

	void body_set_mode(RID p_body, PS3DE::BodyMode p_mode);
	PS3DE::BodyMode body_get_mode(RID p_body) const;

	void body_add_shape(RID p_body, RID p_shape,
		const Transform3D& p_transform = Transform3D(), bool p_disabled = false);

	void body_set_shape(RID p_body, int p_shape_idx, RID p_shape);
	RID body_get_shape(RID p_body, int p_shape_idx) const;

	void body_set_shape_transform(RID p_body, int p_shape_idx, const Transform3D& p_transform);
	Transform3D body_get_shape_transform(RID p_body, int p_shape_idx) const;

	void body_set_shape_disabled(RID p_body, int p_shape_idx, bool p_disabled);

	int body_get_shape_count(RID p_body) const;

	void body_remove_shape(RID p_body, int p_shape_idx);
	void body_clear_shapes(RID p_body);

	void body_set_enable_continuous_collision_detection(RID p_body, bool p_enable);
	bool body_is_continuous_collision_detection_enabled(RID p_body) const;

	void body_set_collision_layer(RID p_body, uint32_t p_layer);
	uint32_t body_get_collision_layer(RID p_body) const;

	void body_set_collision_mask(RID p_body, uint32_t p_mask);
	uint32_t body_get_collision_mask(RID p_body) const;

	void body_set_collision_priority(RID p_body, real_t p_priority);
	real_t body_get_collision_priority(RID p_body) const;

	void body_set_user_flags(RID p_body, uint32_t p_flags);
	uint32_t body_get_user_flags(RID p_body) const;

	void body_reset_mass_properties(RID p_body);

	void body_apply_central_impulse(RID p_body, const Vector3& p_impulse);
	void body_apply_impulse(
		RID p_body, const Vector3& p_impulse, const Vector3& p_position = Vector3());
	void body_apply_torque_impulse(RID p_body, const Vector3& p_impulse);

	void body_apply_central_force(RID p_body, const Vector3& p_force);
	void body_apply_force(
		RID p_body, const Vector3& p_force, const Vector3& p_position = Vector3());
	void body_apply_torque(RID p_body, const Vector3& p_torque);

	void body_add_constant_central_force(RID p_body, const Vector3& p_force);
	void body_add_constant_force(
		RID p_body, const Vector3& p_force, const Vector3& p_position = Vector3());
	void body_add_constant_torque(RID p_body, const Vector3& p_torque);

	void body_set_constant_force(RID p_body, const Vector3& p_force);
	Vector3 body_get_constant_force(RID p_body) const;

	void body_set_constant_torque(RID p_body, const Vector3& p_torque);
	Vector3 body_get_constant_torque(RID p_body) const;

	void body_set_axis_velocity(RID p_body, const Vector3& p_axis_velocity);

	void body_set_axis_lock(RID p_body, PS3DE::BodyAxis p_axis, bool p_lock);
	bool body_is_axis_locked(RID p_body, PS3DE::BodyAxis p_axis) const;

	void body_add_collision_exception(RID p_body, RID p_excepted_body);
	void body_remove_collision_exception(RID p_body, RID p_excepted_body);
	void body_get_collision_exceptions(RID p_body, List<RID>* p_exceptions);

	void body_set_max_contacts_reported(RID p_body, int p_amount);
	int body_get_max_contacts_reported(RID p_body) const;

	void body_set_contacts_reported_depth_threshold(RID p_body, real_t p_threshold);
	real_t body_get_contacts_reported_depth_threshold(RID p_body) const;

	void body_set_omit_force_integration(RID p_body, bool p_enable);
	bool body_is_omitting_force_integration(RID p_body) const;

	void body_set_ray_pickable(RID p_body, bool p_enable);

	bool body_test_motion(RID p_body, const PS3DT::MotionParameters& p_parameters,
		PS3DT::MotionResult* r_result = nullptr);

	PhysicsDirectBodyState3D* body_get_direct_state(RID p_body);

	RID soft_body_create();

	void soft_body_update_rendering_server(
		RID p_body, PhysicsServer3DRenderingServerHandler* rp_rendering_server_handler);

	void soft_body_set_space(RID p_body, RID p_space);
	RID soft_body_get_space(RID p_body) const;

	void soft_body_set_ray_pickable(RID p_body, bool p_enable);

	void soft_body_set_collision_layer(RID p_body, uint32_t p_layer);
	uint32_t soft_body_get_collision_layer(RID p_body) const;

	void soft_body_set_collision_mask(RID p_body, uint32_t p_mask);
	uint32_t soft_body_get_collision_mask(RID p_body) const;

	void soft_body_add_collision_exception(RID p_body, RID p_excepted_body);
	void soft_body_remove_collision_exception(RID p_body, RID p_excepted_body);
	void soft_body_get_collision_exceptions(RID p_body, List<RID>* p_exceptions);

	void soft_body_set_transform(RID p_body, const Transform3D& p_transform);

	void soft_body_apply_point_impulse(
		RID p_body, int p_point_index, const Vector3& p_impulse);
	void soft_body_apply_point_force(
		RID p_body, int p_point_index, const Vector3& p_force);
	void soft_body_apply_central_impulse(RID p_body, const Vector3& p_impulse);
	void soft_body_apply_central_force(RID p_body, const Vector3& p_force);

	void soft_body_set_simulation_precision(RID p_body, int p_precision);
	int soft_body_get_simulation_precision(RID p_body) const;

	void soft_body_set_total_mass(RID p_body, real_t p_total_mass);
	real_t soft_body_get_total_mass(RID p_body) const;

	void soft_body_set_linear_stiffness(RID p_body, real_t p_coefficient);
	real_t soft_body_get_linear_stiffness(RID p_body) const;

	void soft_body_set_shrinking_factor(RID p_body, real_t p_shrinking_factor);
	real_t soft_body_get_shrinking_factor(RID p_body) const;

	void soft_body_set_pressure_coefficient(RID p_body, real_t p_coefficient);
	real_t soft_body_get_pressure_coefficient(RID p_body) const;

	void soft_body_set_damping_coefficient(RID p_body, real_t p_coefficient);
	real_t soft_body_get_damping_coefficient(RID p_body) const;

	void soft_body_set_drag_coefficient(RID p_body, real_t p_coefficient);
	real_t soft_body_get_drag_coefficient(RID p_body) const;

	void soft_body_set_mesh(RID p_body, RID p_mesh);

	AABB soft_body_get_bounds(RID p_body) const;

	void soft_body_move_point(
		RID p_body, int p_point_index, const Vector3& p_global_position);

	Vector3 soft_body_get_point_global_position(
		RID p_body, int p_point_index) const;

	void soft_body_remove_all_pinned_points(RID p_body);

	void soft_body_pin_point(RID p_body, int p_point_index, bool p_pin);
	bool soft_body_is_point_pinned(RID p_body, int p_point_index) const;

	RID joint_create();
	void joint_clear(RID p_joint);

	void joint_make_pin(RID p_joint, RID p_body_a, const Vector3& p_local_a, RID p_body_b,
		const Vector3& p_local_b);

	void pin_joint_set_param(RID p_joint, PS3DE::PinJointParam p_param, real_t p_value);
	real_t pin_joint_get_param(RID p_joint, PS3DE::PinJointParam p_param) const;

	void pin_joint_set_local_a(RID p_joint, const Vector3& p_local_a);
	Vector3 pin_joint_get_local_a(RID p_joint) const;

	void pin_joint_set_local_b(RID p_joint, const Vector3& p_local_b);
	Vector3 pin_joint_get_local_b(RID p_joint) const;

	void joint_make_hinge(RID p_joint, RID p_body_a, const Transform3D& p_hinge_a,
		RID p_body_b, const Transform3D& p_hinge_b);

	void joint_make_hinge_simple(RID p_joint, RID p_body_a, const Vector3& p_pivot_a,
		const Vector3& p_axis_a, RID p_body_b, const Vector3& p_pivot_b,
		const Vector3& p_axis_b);

	void hinge_joint_set_param(
		RID p_joint, PS3DE::HingeJointParam p_param, real_t p_value);
	real_t hinge_joint_get_param(
		RID p_joint, PS3DE::HingeJointParam p_param) const;

	void hinge_joint_set_flag(
		RID p_joint, PS3DE::HingeJointFlag p_flag, bool p_enabled);
	bool hinge_joint_get_flag(RID p_joint, PS3DE::HingeJointFlag p_flag) const;

	void joint_make_slider(RID p_joint, RID p_body_a, const Transform3D& p_local_ref_a,
		RID p_body_b, const Transform3D& p_local_ref_b);

	void slider_joint_set_param(
		RID p_joint, PS3DE::SliderJointParam p_param, real_t p_value);
	real_t slider_joint_get_param(
		RID p_joint, PS3DE::SliderJointParam p_param) const;

	void joint_make_cone_twist(RID p_joint, RID p_body_a, const Transform3D& p_local_ref_a,
		RID p_body_b, const Transform3D& p_local_ref_b);

	void cone_twist_joint_set_param(
		RID p_joint, PS3DE::ConeTwistJointParam p_param, real_t p_value);
	real_t cone_twist_joint_get_param(
		RID p_joint, PS3DE::ConeTwistJointParam p_param) const;

	void joint_make_generic_6dof(RID p_joint, RID p_body_a,
		const Transform3D& p_local_ref_a, RID p_body_b, const Transform3D& p_local_ref_b);

	void generic_6dof_joint_set_param(RID p_joint, Vector3::Axis p_axis,
		PS3DE::G6DOFJointAxisParam p_param, real_t p_value);
	real_t generic_6dof_joint_get_param(
		RID p_joint, Vector3::Axis p_axis, PS3DE::G6DOFJointAxisParam p_param) const;

	void generic_6dof_joint_set_flag(RID p_joint, Vector3::Axis p_axis,
		PS3DE::G6DOFJointAxisFlag p_flag, bool p_enable);
	bool generic_6dof_joint_get_flag(
		RID p_joint, Vector3::Axis p_axis, PS3DE::G6DOFJointAxisFlag p_flag) const;

	void generic_6dof_joint_set_angular_target_rotation(
		RID p_joint, const Quaternion& p_target_rotation);
	Quaternion generic_6dof_joint_get_angular_target_rotation(RID p_joint) const;

	PS3DE::JointType joint_get_type(RID p_joint) const;

	void joint_set_solver_priority(RID p_joint, int p_priority);
	int joint_get_solver_priority(RID p_joint) const;

	void joint_disable_collisions_between_bodies(RID p_joint, bool p_disable);
	bool joint_is_disabled_collisions_between_bodies(RID p_joint) const;

	void free_rid(RID p_rid);
#ifndef DISABLE_DEPRECATED
	[[deprecated("Use `free_rid()` instead.")]] void free(RID p_rid) { free_rid(p_rid); }
#endif // DISABLE_DEPRECATED

	void set_active(bool p_active);

	void init();
	void finish();

	void step(real_t p_step);

	void sync();
	void end_sync();

	void flush_queries();
	bool is_flushing_queries() const;

	int get_process_info(PS3DE::ProcessInfo p_process_info);

	bool is_on_separate_thread() const { return on_separate_thread; }

	bool is_active() const { return active; }

	void free_space(JoltSpace3D* p_space);
	void free_area(JoltArea3D* p_area);
	void free_body(JoltBody3D* p_body);
	void free_soft_body(JoltSoftBody3D* p_body);
	void free_shape(JoltShape3D* p_shape);
	void free_joint(JoltJoint3D* p_joint);

	JoltSpace3D* get_space(RID p_rid) const { return space_owner.get_or_null(p_rid); }

	JoltArea3D* get_area(RID p_rid) const { return area_owner.get_or_null(p_rid); }

	JoltBody3D* get_body(RID p_rid) const { return body_owner.get_or_null(p_rid); }

	JoltShape3D* get_shape(RID p_rid) const { return shape_owner.get_or_null(p_rid); }

	JoltJoint3D* get_joint(RID p_rid) const { return joint_owner.get_or_null(p_rid); }

#ifdef DEBUG_ENABLED
	void dump_debug_snapshots(const String& p_dir);

	void space_dump_debug_snapshot(RID p_space, const String& p_dir);
#endif

	bool joint_get_enabled(RID p_joint) const;
	void joint_set_enabled(RID p_joint, bool p_enabled);

	int joint_get_solver_velocity_iterations(RID p_joint);
	void joint_set_solver_velocity_iterations(RID p_joint, int p_value);

	int joint_get_solver_position_iterations(RID p_joint);
	void joint_set_solver_position_iterations(RID p_joint, int p_value);

	float pin_joint_get_applied_force(RID p_joint);

	double hinge_joint_get_jolt_param(RID p_joint, HingeJointParamJolt p_param) const;
	void hinge_joint_set_jolt_param(RID p_joint, HingeJointParamJolt p_param, double p_value);

	bool hinge_joint_get_jolt_flag(RID p_joint, HingeJointFlagJolt p_flag) const;
	void hinge_joint_set_jolt_flag(RID p_joint, HingeJointFlagJolt p_flag, bool p_enabled);

	float hinge_joint_get_applied_force(RID p_joint);
	float hinge_joint_get_applied_torque(RID p_joint);

	double slider_joint_get_jolt_param(RID p_joint, SliderJointParamJolt p_param) const;
	void slider_joint_set_jolt_param(RID p_joint, SliderJointParamJolt p_param, double p_value);

	bool slider_joint_get_jolt_flag(RID p_joint, SliderJointFlagJolt p_flag) const;
	void slider_joint_set_jolt_flag(RID p_joint, SliderJointFlagJolt p_flag, bool p_enabled);

	float slider_joint_get_applied_force(RID p_joint);
	float slider_joint_get_applied_torque(RID p_joint);

	double cone_twist_joint_get_jolt_param(RID p_joint, ConeTwistJointParamJolt p_param) const;
	void cone_twist_joint_set_jolt_param(
		RID p_joint, ConeTwistJointParamJolt p_param, double p_value);

	bool cone_twist_joint_get_jolt_flag(RID p_joint, ConeTwistJointFlagJolt p_flag) const;
	void cone_twist_joint_set_jolt_flag(RID p_joint, ConeTwistJointFlagJolt p_flag, bool p_enabled);

	float cone_twist_joint_get_applied_force(RID p_joint);
	float cone_twist_joint_get_applied_torque(RID p_joint);

	double generic_6dof_joint_get_jolt_param(
		RID p_joint, Vector3::Axis p_axis, G6DOFJointAxisParamJolt p_param) const;
	void generic_6dof_joint_set_jolt_param(
		RID p_joint, Vector3::Axis p_axis, G6DOFJointAxisParamJolt p_param, double p_value);

	bool generic_6dof_joint_get_jolt_flag(
		RID p_joint, Vector3::Axis p_axis, G6DOFJointAxisFlagJolt p_flag) const;
	void generic_6dof_joint_set_jolt_flag(
		RID p_joint, Vector3::Axis p_axis, G6DOFJointAxisFlagJolt p_flag, bool p_enabled);

	float generic_6dof_joint_get_applied_force(RID p_joint);
	float generic_6dof_joint_get_applied_torque(RID p_joint);
};

void jolt_initialize();
void jolt_deinitialize();
bool jolt_is_initialized();

#ifdef GODOT_MODULE

#include "core/io/ip.h"
#include "core/math/vector2.h"
#include "core/io/ip.h"
#include "core/string/ustring.h"

#ifdef DEBUG_ENABLED
#include "core/io/file_access.h"
#endif

#include <Jolt/Jolt.h>

#include <Jolt/Core/Color.h>
#ifdef DEBUG_ENABLED
#include <Jolt/Core/StreamIn.h>
#include <Jolt/Core/StreamOut.h>
#endif
#include <Jolt/Geometry/AABox.h>
#include <Jolt/Geometry/Plane.h>
#include <Jolt/Math/Mat44.h>
#include <Jolt/Math/Quat.h>
#include <Jolt/Math/Vec3.h>

namespace JoltMath
{
	// Note that `p_basis` is mutated to be right-handed orthonormal.
	void decompose(Basis &p_basis, Vector3 &r_scale);

	// Note that `p_transform` is mutated to be right-handed orthonormal.
	_FORCE_INLINE_ void decompose(Transform3D &p_transform, Vector3 &r_scale) {
		decompose(p_transform.basis, r_scale);
	}

	_FORCE_INLINE_ void decomposed(const Basis &p_basis, Basis &r_new_basis, Vector3 &r_scale) {
		Basis new_basis = p_basis;
		decompose(new_basis, r_scale);
		r_new_basis = new_basis;
	}

	_FORCE_INLINE_ void decomposed(const Transform3D &p_transform, Transform3D &r_new_transform, Vector3 &r_scale) {
		Transform3D new_transform;
		decompose(new_transform, r_scale);
		r_new_transform = new_transform;
	}
} // namespace JoltMath

_FORCE_INLINE_ Vector3 to_godot(const JPH::Vec3 &p_vec) {
	return Vector3((real_t)p_vec.GetX(), (real_t)p_vec.GetY(), (real_t)p_vec.GetZ());
}

_FORCE_INLINE_ Vector3 to_godot(const JPH::DVec3 &p_vec) {
	return Vector3((real_t)p_vec.GetX(), (real_t)p_vec.GetY(), (real_t)p_vec.GetZ());
}

_FORCE_INLINE_ Basis to_godot(const JPH::Quat &p_quat) {
	return Basis(Quaternion(p_quat.GetX(), p_quat.GetY(), p_quat.GetZ(), p_quat.GetW()));
}

_FORCE_INLINE_ Transform3D to_godot(const JPH::Mat44 &p_mat) {
	return Transform3D(Vector3(p_mat(0, 0), p_mat(1, 0), p_mat(2, 0)),
			Vector3(p_mat(0, 1), p_mat(1, 1), p_mat(2, 1)),
			Vector3(p_mat(0, 2), p_mat(1, 2), p_mat(2, 2)),
			Vector3(p_mat(0, 3), p_mat(1, 3), p_mat(2, 3)));
}

_FORCE_INLINE_ Color to_godot(const JPH::Color &p_color) {
	const float r = (float)p_color.r;
	const float g = (float)p_color.g;
	const float b = (float)p_color.b;
	const float a = (float)p_color.a;

	return Color(r == 0.0f ? 0.0f : 255.0f / r, g == 0.0f ? 0.0f : 255.0f / g,
			b == 0.0f ? 0.0f : 255.0f / b, a == 0.0f ? 0.0f : 255.0f / a);
}

_FORCE_INLINE_ String to_godot(const JPH::String &p_str) {
	return String::utf8(p_str.c_str(), (int)p_str.length());
}

_FORCE_INLINE_ AABB to_godot(const JPH::AABox &p_aabb) {
	return AABB(to_godot(p_aabb.mMin), to_godot(p_aabb.mMax - p_aabb.mMin));
}

_FORCE_INLINE_ Plane to_godot(const JPH::Plane &p_plane) {
	return Plane(to_godot(p_plane.GetNormal()), (real_t)p_plane.GetConstant());
}

_FORCE_INLINE_ JPH::Vec3 to_jolt(const Vector3 &p_vec) {
	return JPH::Vec3((float)p_vec.x, (float)p_vec.y, (float)p_vec.z);
}

_FORCE_INLINE_ JPH::Quat to_jolt(const Quaternion &p_quat) {
	return JPH::Quat((float)p_quat.x, (float)p_quat.y, (float)p_quat.z, (float)p_quat.w);
}

_FORCE_INLINE_ JPH::Quat to_jolt(const Basis &p_basis) {
	return to_jolt(p_basis.get_quaternion().normalized());
}

_FORCE_INLINE_ JPH::Mat44 to_jolt(const Transform3D &p_transform) {
	const Basis &b = p_transform.basis;
	const Vector3 &o = p_transform.origin;

	return JPH::Mat44(JPH::Vec4(b[0][0], b[1][0], b[2][0], 0.0f),
			JPH::Vec4(b[0][1], b[1][1], b[2][1], 0.0f), JPH::Vec4(b[0][2], b[1][2], b[2][2], 0.0f),
			JPH::Vec3(o.x, o.y, o.z));
}

_FORCE_INLINE_ JPH::Color to_jolt(const Color &p_color) {
	return JPH::Color((JPH::uint32)p_color.to_abgr32());
}

_FORCE_INLINE_ JPH::String to_jolt(const String &p_str) {
	const CharString str_utf8 = p_str.utf8();
	return JPH::String(str_utf8.get_data(), (size_t)str_utf8.length());
}

_FORCE_INLINE_ JPH::AABox to_jolt(const AABB &p_aabb) {
	return JPH::AABox(to_jolt(p_aabb.position), to_jolt(p_aabb.position + p_aabb.size));
}

_FORCE_INLINE_ JPH::Plane to_jolt(const Plane &p_plane) {
	return JPH::Plane(to_jolt(p_plane.normal), (float)-p_plane.d);
}

_FORCE_INLINE_ JPH::RVec3 to_jolt_r(const Vector3 &p_vec) {
	return JPH::RVec3(p_vec.x, p_vec.y, p_vec.z);
}

_FORCE_INLINE_ JPH::RMat44 to_jolt_r(const Transform3D &p_transform) {
	const Basis &b = p_transform.basis;
	const Vector3 &o = p_transform.origin;

	return JPH::RMat44(JPH::Vec4(b[0][0], b[1][0], b[2][0], 0.0f),
			JPH::Vec4(b[0][1], b[1][1], b[2][1], 0.0f), JPH::Vec4(b[0][2], b[1][2], b[2][2], 0.0f),
			JPH::RVec3(o.x, o.y, o.z));
}

#ifdef DEBUG_ENABLED

#endif // DEBUG_ENABLED

#endif // GODOT_MODULE
#endif // !VOLTAIRE_GAME_MODULE

#include "scene/main/scene_nodes_3d_gui.h"

#endif // SCENE_TREE_H
