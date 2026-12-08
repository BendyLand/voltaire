/**************************************************************************/
/*  scene_tree.cpp                                                        */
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

#include "scene/main/scene_tree.h"

#include "core/os/os.h"
#include "core/io/net_socket.h"
#include "servers/display/display_server.h"
#include "servers/display/display_server.h"
#include "servers/display/display_server.h"
#include "servers/display/display_server.h"

#ifndef _3D_DISABLED
#include "servers/display/display_server.h"
#endif // _3D_DISABLED

#ifndef PHYSICS_2D_DISABLED
#include "servers/display/display_server.h"
#endif // PHYSICS_2D_DISABLED

#ifndef PHYSICS_3D_DISABLED
#include "servers/display/display_server.h"
#endif // PHYSICS_3D_DISABLED

void SceneTreeTimer::set_time_left(double p_time) { time_left = p_time; }

double SceneTreeTimer::get_time_left() const { return MAX(time_left, 0.0); }

void SceneTreeTimer::set_process_always(bool p_process_always)
{
	process_always = p_process_always;
}

bool SceneTreeTimer::is_process_always() { return process_always; }

void SceneTreeTimer::set_process_in_physics(bool p_process_in_physics)
{
	process_in_physics = p_process_in_physics;
}

bool SceneTreeTimer::is_process_in_physics() { return process_in_physics; }

void SceneTreeTimer::set_ignore_time_scale(bool p_ignore) { ignore_time_scale = p_ignore; }

bool SceneTreeTimer::is_ignoring_time_scale() { return ignore_time_scale; }

#ifndef _3D_DISABLED
void SceneTree::_client_physics_interpolation_process()
{
	if (!data) {
		return;
	}
	for (SelfList<Node3D>* E = data->_client_physics_interpolation_list.first(); E;) {
		Node3D* node_3d = E->self();
		SelfList<Node3D>* current = E;
		E = E->next();
		if (!node_3d->update_client_physics_interpolation_data()) {
			data->_client_physics_interpolation_list.remove(current);
		}
	}
}
#endif // _3D_DISABLED

bool SceneTree::_physics_interpolation_enabled = false;
bool SceneTree::_physics_interpolation_enabled_in_project = false;

void SceneTree::initialize()
{
	if (!data) {
		data = memnew(Data);
	}
	SceneTreeFTI::initialize();
	MainLoop::bind<SceneTree>();
}

void SceneTree::finalize()
{
	if (!data) {
		return;
	}

	finalize_tree();

	for (ProcessGroup* pg : data->process_groups) {
		if (pg) {
			memdelete(pg);
		}
	}
	data->process_groups.clear();

	SceneTreeFTI::finalize();

	memdelete(data);
	data = nullptr;

	_physics_interpolation_enabled = false;
	_physics_interpolation_enabled_in_project = false;

	if (MainLoop::destroy == &SceneTree::finalize) {
		MainLoop::reset_backend();
	}
}

void SceneTree::initialize_tree()
{
	if (!data || data->root) {
		return;
	}

	data->root = memnew(Window);
	data->root->_set_tree(true);

	data->root->set_name("root");
	data->root->set_position(Point2i());

	Size2i window_size = DisplayServer::is_initialized()
							 ? DisplayServer::window_get_size()
							 : Size2i();
	if (window_size.width <= 0 || window_size.height <= 0) {
		window_size = Size2i(1152, 648);
	}
	data->root->set_size(window_size);
	if (Input::is_initialized()) {
		Input::set_event_dispatch_function(&SceneTree::_dispatch_input_event);
	}
}

void SceneTree::finalize_tree()
{
	if (!data) {
		return;
	}

	_flush_delete_queue();
	_flush_ugc();

	if (data->root) {
		data->root->_set_tree(false);
		data->root->_propagate_after_exit_tree();
		memdelete(data->root);
		data->root = nullptr;

		_flush_delete_queue();
	}

	// Cleanup timers.
	for (Ref<SceneTreeTimer>& timer : data->timers) {
		timer->release_connections();
	}
	data->timers.clear();

	// Cleanup tweens.
	for (Ref<Tween>& tween : data->tweens) {
		tween->clear();
	}
	data->tweens.clear();
}

SceneTreeGroup* SceneTree::add_to_group(const String& p_group, Node* p_node)
{
	_THREAD_SAFE_METHOD_
	if (!data) {
		return nullptr;
	}

	HashMap<String, SceneTreeGroup>::Iterator E = data->group_map.find(p_group);
	if (!E) {
		E = data->group_map.insert(p_group, SceneTreeGroup());
	}

	ERR_FAIL_COND_V_MSG(
		E->value.first.has(p_node), &E->value, "Already in group: " + p_group + ".");
	E->value.first.push_back(p_node);
	E->value.second = true;
	return &E->value;
}

void SceneTree::remove_from_group(const String& p_group, Node* p_node)
{
	_THREAD_SAFE_METHOD_
	if (!data) {
		return;
	}

	HashMap<String, SceneTreeGroup>::Iterator E = data->group_map.find(p_group);
	ERR_FAIL_COND(!E);

	E->value.first.erase(p_node);
	if (E->value.first.is_empty()) {
		data->group_map.remove(E);
	}
}

bool SceneTree::is_accessibility_enabled()
{
	if (!DisplayServer::is_initialized() ||
		!DisplayServer::has_feature(
			DisplayServerEnums::FEATURE_ACCESSIBILITY_SCREEN_READER)) {
		return false;
	}

	if (!AccessibilityServer::is_initialized()) {
		return false;
	}

	AccessibilityServerEnums::AccessibilityMode accessibility_mode =
		AccessibilityServer::get_mode();
	int screen_reader_active = DisplayServer::accessibility_screen_reader_active();
	if ((accessibility_mode ==
			AccessibilityServerEnums::AccessibilityMode::ACCESSIBILITY_DISABLED) ||
		((accessibility_mode == AccessibilityServerEnums::AccessibilityMode::ACCESSIBILITY_AUTO) &&
			(screen_reader_active != 1))) {
		return false;
	}
	return true;
}

bool SceneTree::is_accessibility_supported()
{
	if (!DisplayServer::is_initialized() ||
		!DisplayServer::has_feature(
			DisplayServerEnums::FEATURE_ACCESSIBILITY_SCREEN_READER)) {
		return false;
	}

	if (!AccessibilityServer::is_initialized()) {
		return false;
	}

	AccessibilityServerEnums::AccessibilityMode accessibility_mode =
		AccessibilityServer::get_mode();
	if (accessibility_mode == AccessibilityServerEnums::AccessibilityMode::ACCESSIBILITY_DISABLED) {
		return false;
	}
	return true;
}

void SceneTree::_accessibility_force_update()
{
	if (data) {
		data->accessibility_force_update = true;
	}
}

void SceneTree::_update_group_order(SceneTreeGroup& g)
{
	if (!g.second) {
		return;
	}
	if (g.first.is_empty()) {
		return;
	}

	Node** gr_nodes = g.first.ptrw();
	int gr_node_count = g.first.size();

	auto cmp = [](const Node* p_a, const Node* p_b) { return p_b->is_greater_than(p_a); };
	SortArray<Node*, decltype(cmp)> node_sort{cmp};
	node_sort.sort(gr_nodes, gr_node_count);

	g.second = false;
}

Window* SceneTree::get_root() { return data ? data->root : nullptr; }

void SceneTree::notify_group(const String& p_group, int p_notification)
{
	notify_group_flags(GROUP_CALL_DEFAULT, p_group, p_notification);
}

void SceneTree::set_physics_interpolation_enabled(bool p_enabled)
{
	_physics_interpolation_enabled_in_project = p_enabled;

	if (Engine::is_editor_hint()) {
		p_enabled = false;
	}

	if (p_enabled == _physics_interpolation_enabled) {
		return;
	}

	_physics_interpolation_enabled = p_enabled;
	Renderer::set_physics_interpolation_enabled(p_enabled);

	SceneTreeFTI::set_enabled(get_root(), p_enabled);

	if (data && data->root) {
		data->root->reset_physics_interpolation();
	}
}

#ifndef _3D_DISABLED
void SceneTree::client_physics_interpolation_add_node_3d(SelfList<Node3D>* p_elem)
{
	if (data) {
		data->_client_physics_interpolation_list.add(p_elem);
	}
}

void SceneTree::client_physics_interpolation_remove_node_3d(SelfList<Node3D>* p_elem)
{
	if (data) {
		data->_client_physics_interpolation_list.remove(p_elem);
	}
}
#endif

void SceneTree::iteration_prepare()
{
	if (_physics_interpolation_enabled) {
		flush_transform_notifications();
		SceneTreeFTI::tick_update();
		Renderer::tick();
	}
}

void SceneTree::iteration_end()
{
	if (_physics_interpolation_enabled) {
		flush_transform_notifications();

#ifndef _3D_DISABLED
		if (data) {
			_client_physics_interpolation_process();
		}
#endif
	}
}

void SceneTree::process_tweens(double p_delta, bool p_physics)
{
	_THREAD_SAFE_METHOD_
	if (!data) {
		return;
	}

	const List<Ref<Tween>>::Element* L = data->tweens.back();
	const double unscaled_delta = Engine::get_process_step();

	for (List<Ref<Tween>>::Element* E = data->tweens.front(); E;) {
		List<Ref<Tween>>::Element* N = E->next();
		Ref<Tween>& tween = E->get();

		if (!tween->can_process(data->paused) ||
			(p_physics == (tween->get_process_mode() == Tween::TWEEN_PROCESS_IDLE))) {
			if (E == L) {
				break;
			}
			E = N;
			continue;
		}

		if (!tween->step(tween->is_ignoring_time_scale() ? unscaled_delta : p_delta)) {
			tween->clear();
			data->tweens.erase(E);
		}
		if (E == L) {
			break;
		}
		E = N;
	}
}

void SceneTree::quit(int p_exit_code)
{
	_THREAD_SAFE_METHOD_
	if (!data) {
		return;
	}

	OS::set_exit_code(p_exit_code);
	data->_quit = true;
}

void SceneTree::_main_window_close()
{
	if (data && data->accept_quit) {
		data->_quit = true;
	}
}

void SceneTree::_main_window_go_back()
{
	if (data && data->quit_on_go_back) {
		data->_quit = true;
	}
}

void SceneTree::_main_window_focus_in()
{
	if (Input::is_initialized()) {
		Input::ensure_touch_mouse_raised();
	}
}

void SceneTree::notification(int p_notification)
{
	Window* root_win = get_root();
	if (!root_win) {
		return;
	}

	switch (p_notification) {
	case NOTIFICATION_TRANSLATION_CHANGED: {
		root_win->propagate_notification(p_notification);
	} break;

	case NOTIFICATION_OS_MEMORY_WARNING:
	case NOTIFICATION_OS_IME_UPDATE:
	case NOTIFICATION_WM_ABOUT:
	case NOTIFICATION_CRASH:
	case NOTIFICATION_APPLICATION_RESUMED:
	case NOTIFICATION_APPLICATION_PAUSED:
	case NOTIFICATION_APPLICATION_PIP_MODE_ENTERED:
	case NOTIFICATION_APPLICATION_PIP_MODE_EXITED: {
		root_win->propagate_notification(p_notification);
	} break;

	case NOTIFICATION_APPLICATION_FOCUS_IN:
	case NOTIFICATION_APPLICATION_FOCUS_OUT: {
		if (Input::is_initialized()) {
			Input::set_application_focused(p_notification == NOTIFICATION_APPLICATION_FOCUS_IN);
			Input::release_pressed_events();
		}

		root_win->propagate_notification(p_notification);
	} break;
	}
}

bool SceneTree::is_auto_accept_quit() { return data ? data->accept_quit : true; }

void SceneTree::set_auto_accept_quit(bool p_enable)
{
	if (data) {
		data->accept_quit = p_enable;
	}
}

bool SceneTree::is_quit_on_go_back() { return data ? data->quit_on_go_back : true; }

void SceneTree::set_quit_on_go_back(bool p_enable)
{
	if (data) {
		data->quit_on_go_back = p_enable;
	}
}

#ifdef DEBUG_ENABLED
void SceneTree::set_debug_collisions_hint(bool p_enabled)
{
	if (data) {
		data->debug_collisions_hint = p_enabled;
	}
}

bool SceneTree::is_debugging_collisions_hint()
{
	return data ? data->debug_collisions_hint : false;
}

void SceneTree::set_debug_paths_hint(bool p_enabled)
{
	if (data) {
		data->debug_paths_hint = p_enabled;
	}
}

bool SceneTree::is_debugging_paths_hint() { return data ? data->debug_paths_hint : false; }

void SceneTree::set_debug_navigation_hint(bool p_enabled)
{
	if (data) {
		data->debug_navigation_hint = p_enabled;
	}
}

bool SceneTree::is_debugging_navigation_hint()
{
	return data ? data->debug_navigation_hint : false;
}
#endif

void SceneTree::set_debug_collisions_color(const Color& p_color)
{
	if (data) {
		data->debug_collisions_color = p_color;
	}
}

Color SceneTree::get_debug_collisions_color()
{
	return data ? data->debug_collisions_color : Color(0.0, 0.0, 0.0, 0.0);
}

void SceneTree::set_debug_collision_contact_color(const Color& p_color)
{
	if (data) {
		data->debug_collision_contact_color = p_color;
	}
}

Color SceneTree::get_debug_collision_contact_color()
{
	return data ? data->debug_collision_contact_color : Color();
}

void SceneTree::set_debug_paths_color(const Color& p_color)
{
	if (data) {
		data->debug_paths_color = p_color;
	}
}

Color SceneTree::get_debug_paths_color() { return data ? data->debug_paths_color : Color(); }

void SceneTree::set_debug_paths_width(float p_width)
{
	if (data) {
		data->debug_paths_width = p_width;
	}
}

float SceneTree::get_debug_paths_width() { return data ? data->debug_paths_width : 1.0f; }

Ref<Material> SceneTree::get_debug_paths_material()
{
	_THREAD_SAFE_METHOD_
	if (!data) {
		return Ref<Material>();
	}

	if (data->debug_paths_material.is_valid()) {
		return data->debug_paths_material;
	}

	Ref<StandardMaterial3D> _debug_material = Ref<StandardMaterial3D>(memnew(StandardMaterial3D));
	_debug_material->set_shading_mode(StandardMaterial3D::SHADING_MODE_UNSHADED);
	_debug_material->set_transparency(StandardMaterial3D::TRANSPARENCY_ALPHA);

	data->debug_paths_material = _debug_material;

	return data->debug_paths_material;
}

Ref<Material> SceneTree::get_debug_collision_material()
{
	_THREAD_SAFE_METHOD_
	if (!data) {
		return Ref<Material>();
	}

	if (data->collision_material.is_valid()) {
		return data->collision_material;
	}

	Ref<StandardMaterial3D> material = Ref<StandardMaterial3D>(memnew(StandardMaterial3D));
	material->set_shading_mode(StandardMaterial3D::SHADING_MODE_UNSHADED);
	material->set_transparency(StandardMaterial3D::TRANSPARENCY_ALPHA);
	material->set_render_priority(StandardMaterial3D::RENDER_PRIORITY_MIN + 1);
	material->set_cull_mode(StandardMaterial3D::CULL_BACK);
	data->collision_material = material;

	return data->collision_material;
}

void SceneTree::set_pause(bool p_enabled)
{
	ERR_FAIL_COND_MSG(!Thread::is_main_thread(), "Pause can only be set from the main thread.");
	if (!data) {
		return;
	}
	ERR_FAIL_COND_MSG(data->suspended, "Pause state cannot be modified while suspended.");

	if (p_enabled == data->paused) {
		return;
	}

	data->paused = p_enabled;

#ifndef PHYSICS_3D_DISABLED
	if (PhysicsServer3D::is_initialized()) {
		PhysicsServer3D::set_active(!p_enabled);
	}
#endif // PHYSICS_3D_DISABLED
#ifndef PHYSICS_2D_DISABLED
	if (PhysicsServer2D::is_initialized()) {
		PhysicsServer2D::set_active(!p_enabled);
	}
#endif // PHYSICS_2D_DISABLED
	if (data->root) {
		data->root->_propagate_pause_notification(p_enabled);
	}
}

bool SceneTree::is_paused() { return data ? data->paused : false; }

void SceneTree::set_suspend(bool p_enabled)
{
	ERR_FAIL_COND_MSG(!Thread::is_main_thread(), "Suspend can only be set from the main thread.");
	if (!data || p_enabled == data->suspended) {
		return;
	}

	data->suspended = p_enabled;

	Engine::set_freeze_time_scale(p_enabled);

#ifndef PHYSICS_3D_DISABLED
	if (PhysicsServer3D::is_initialized()) {
		PhysicsServer3D::set_active(!p_enabled && !data->paused);
	}
#endif // PHYSICS_3D_DISABLED
#ifndef PHYSICS_2D_DISABLED
	if (PhysicsServer2D::is_initialized()) {
		PhysicsServer2D::set_active(!p_enabled && !data->paused);
	}
#endif // PHYSICS_2D_DISABLED
	if (data->root) {
		data->root->_propagate_suspend_notification(p_enabled);
	}
}

bool SceneTree::is_suspended() { return data ? data->suspended : false; }

void SceneTree::_process_groups_thread(uint32_t p_index, bool p_physics)
{
	if (!data) {
		return;
	}
	Node::current_process_thread_group = data->local_process_group_cache[p_index]->second.second.first;
	_process_group(data->local_process_group_cache[p_index], p_physics);
	Node::current_process_thread_group = nullptr;
}


void SceneTree::_remove_process_group(Node* p_node)
{
	_THREAD_SAFE_METHOD_
	if (!data || !p_node) {
		return;
	}
	ProcessGroup* pg = (ProcessGroup*)p_node->data.process_group;
	ERR_FAIL_NULL(pg);
	ERR_FAIL_COND(pg->second.first[2]);
	pg->second.first[2] = true;
	pg->second.second.first = nullptr;
	p_node->data.process_group = nullptr;
	data->process_groups_dirty = true;
}

void SceneTree::_add_process_group(Node* p_node)
{
	_THREAD_SAFE_METHOD_
	if (!data) {
		return;
	}
	ERR_FAIL_NULL(p_node);

	ProcessGroup* pg = memnew(ProcessGroup({{}, {}}, {{true, true, false}, {p_node, 0}}));
	p_node->data.process_group = pg;

	data->process_groups.push_back(pg);

	data->process_groups_dirty = true;
}

void SceneTree::_remove_node_from_process_group(Node* p_node, Node* p_owner)
{
	_THREAD_SAFE_METHOD_
	if (!data || !p_node) {
		return;
	}
	ProcessGroup* pg =
		p_owner ? (ProcessGroup*)p_owner->data.process_group : &data->default_process_group;
	ERR_FAIL_NULL(pg);

	if (p_node->is_processing() || p_node->is_processing_internal()) {
		bool found = pg->first.first.erase(p_node);
		ERR_FAIL_COND(!found);
	}

	if (p_node->is_physics_processing() || p_node->is_physics_processing_internal()) {
		bool found = pg->first.second.erase(p_node);
		ERR_FAIL_COND(!found);
	}
}

void SceneTree::_add_node_to_process_group(Node* p_node, Node* p_owner)
{
	_THREAD_SAFE_METHOD_
	if (!data || !p_node) {
		return;
	}
	ProcessGroup* pg =
		p_owner ? (ProcessGroup*)p_owner->data.process_group : &data->default_process_group;
	ERR_FAIL_NULL(pg);

	if (p_node->is_processing() || p_node->is_processing_internal()) {
		pg->first.first.push_back(p_node);
		pg->second.first[0] = true;
	}

	if (p_node->is_physics_processing() || p_node->is_physics_processing_internal()) {
		pg->first.second.push_back(p_node);
		pg->second.first[1] = true;
	}
}

int64_t SceneTree::get_frame() { return data ? data->current_frame : 0; }

bool SceneTree::has_group(const String& p_identifier)
{
	_THREAD_SAFE_METHOD_
	return data ? data->group_map.has(p_identifier) : false;
}

int SceneTree::get_node_count_in_group(const String& p_group)
{
	_THREAD_SAFE_METHOD_
	if (!data) {
		return 0;
	}
	HashMap<String, SceneTreeGroup>::ConstIterator E = data->group_map.find(p_group);
	if (!E) {
		return 0;
	}

	return E->value.first.size();
}

Node* SceneTree::get_first_node_in_group(const String& p_group)
{
	_THREAD_SAFE_METHOD_
	if (!data) {
		return nullptr;
	}
	HashMap<String, SceneTreeGroup>::Iterator E = data->group_map.find(p_group);
	if (!E) {
		return nullptr;
	}

	_update_group_order(E->value);

	if (E->value.first.is_empty()) {
		return nullptr;
	}

	return E->value.first[0];
}

Vector<Node*> SceneTree::get_nodes_in_group(const String& p_group)
{
	_THREAD_SAFE_METHOD_
	if (!data) {
		return {};
	}
	HashMap<String, SceneTreeGroup>::Iterator E = data->group_map.find(p_group);
	if (!E) {
		return {};
	}

	_update_group_order(E->value);
	int nc = E->value.first.size();
	if (nc == 0) {
		return {};
	}

	return E->value.first;
}

int SceneTree::get_node_count() { return data ? data->nodes_in_tree_count : 0; }

void SceneTree::set_edited_scene_root(Node* p_node)
{
#ifdef TOOLS_ENABLED
	if (data) {
		data->edited_scene_root = p_node;
	}
#else
	(void)p_node;
#endif
}

Node* SceneTree::get_edited_scene_root()
{
#ifdef TOOLS_ENABLED
	return data ? data->edited_scene_root : nullptr;
#else
	return nullptr;
#endif
}

void SceneTree::set_current_scene(Node* p_scene)
{
	ERR_FAIL_COND_MSG(
		!Thread::is_main_thread(), "Changing scene can only be done from the main thread.");
	if (!data) {
		return;
	}
	ERR_FAIL_COND(p_scene && p_scene->get_parent() != data->root);
	data->current_scene = p_scene;
}

Node* SceneTree::get_current_scene() { return data ? data->current_scene : nullptr; }

Error SceneTree::change_scene_to_file(const String& p_path)
{
	ERR_FAIL_COND_V_MSG(!Thread::is_main_thread(), ERR_INVALID_PARAMETER,
		"Changing scene can only be done from the main thread.");
	Ref<PackedScene> new_scene = ResourceLoader::load(p_path);
	if (new_scene.is_null()) {
		return ERR_CANT_OPEN;
	}

	return change_scene_to_packed(new_scene.ptr());
}

Error SceneTree::change_scene_to_packed(PackedScene* rp_scene)
{
	ERR_FAIL_NULL_V(rp_scene, ERR_INVALID_PARAMETER);
	Node* new_scene = rp_scene->instantiate();
	ERR_FAIL_NULL_V(new_scene, ERR_CANT_CREATE);
	return change_scene_to_node(new_scene);
}

Error SceneTree::reload_current_scene()
{
	ERR_FAIL_COND_V_MSG(!Thread::is_main_thread(), ERR_INVALID_PARAMETER,
		"Reloading scene can only be done from the main thread.");
	ERR_FAIL_COND_V(!data || !data->current_scene, ERR_UNCONFIGURED);
	String fname = data->current_scene->get_scene_file_path();
	return change_scene_to_file(fname);
}

void SceneTree::unload_current_scene()
{
	ERR_FAIL_COND_MSG(!Thread::is_main_thread(),
		"Unloading the current scene can only be done from the main thread.");
	if (data && data->current_scene) {
		memdelete(data->current_scene);
		data->current_scene = nullptr;
	}
}

void SceneTree::add_current_scene(Node* p_current)
{
	ERR_FAIL_COND_MSG(
		!Thread::is_main_thread(), "Adding a current scene can only be done from the main thread.");
	if (!data || !data->root) {
		return;
	}
	data->current_scene = p_current;
	data->root->add_child(p_current);
}

SceneTreeTimer* SceneTree::create_timer(
	double p_delay_sec, bool p_process_always, bool p_process_in_physics, bool p_ignore_time_scale)
{
	_THREAD_SAFE_METHOD_
	if (!data) {
		return nullptr;
	}
	Ref<SceneTreeTimer> stt;
	stt.instantiate();
	stt->set_process_always(p_process_always);
	stt->set_time_left(p_delay_sec);
	stt->set_process_in_physics(p_process_in_physics);
	stt->set_ignore_time_scale(p_ignore_time_scale);
	data->timers.push_back(stt);
	return stt.ptr();
}

Tween* SceneTree::create_tween()
{
	_THREAD_SAFE_METHOD_
	if (!data) {
		return nullptr;
	}
	Ref<Tween> tween;
	tween.instantiate(true);
	data->tweens.push_back(tween);
	return tween.ptr();
}

void SceneTree::remove_tween(const Ref<Tween>& p_tween)
{
	_THREAD_SAFE_METHOD_
	if (!data) {
		return;
	}
	for (List<Ref<Tween>>::Element* E = data->tweens.back(); E; E = E->prev()) {
		if (E->get() == p_tween) {
			E->erase();
			break;
		}
	}
}

MultiplayerAPI* SceneTree::get_multiplayer(const NodePath& p_for_path)
{
	ERR_FAIL_COND_V_MSG(!Thread::is_main_thread(), Ref<MultiplayerAPI>().ptr(),
		"Multiplayer can only be manipulated from the main thread.");
	if (!data) {
		return nullptr;
	}
	if (p_for_path.is_empty()) {
		return data->multiplayer.ptr();
	}

	const Vector<String> tnames = p_for_path.get_names();
	const String* nptr = tnames.ptr();
	for (const KeyValue<NodePath, Ref<MultiplayerAPI>>& E : data->custom_multiplayers) {
		const Vector<String> snames = E.key.get_names();
		if (tnames.size() < snames.size()) {
			continue;
		}
		const String* sptr = snames.ptr();
		bool valid = true;
		for (int i = 0; i < snames.size(); i++) {
			if (sptr[i] != nptr[i]) {
				valid = false;
				break;
			}
		}
		if (valid) {
			return E.value.ptr();
		}
	}

	return data->multiplayer.ptr();
}

void SceneTree::set_multiplayer(Ref<MultiplayerAPI> p_multiplayer, const NodePath& p_root_path)
{
	ERR_FAIL_COND_MSG(
		!Thread::is_main_thread(), "Multiplayer can only be manipulated from the main thread.");
	if (!data) {
		return;
	}
	if (p_root_path.is_empty()) {
		ERR_FAIL_COND(p_multiplayer.is_null());
		data->multiplayer = p_multiplayer;
	}
	else if (p_multiplayer.is_valid()) {
		data->custom_multiplayers[p_root_path] = p_multiplayer;
	}
	else {
		data->custom_multiplayers.erase(p_root_path);
	}
}

void SceneTree::set_multiplayer_poll_enabled(bool p_enabled)
{
	ERR_FAIL_COND_MSG(
		!Thread::is_main_thread(), "Multiplayer can only be manipulated from the main thread.");
	if (data) {
		data->multiplayer_poll = p_enabled;
	}
}

bool SceneTree::is_multiplayer_poll_enabled() { return data ? data->multiplayer_poll : true; }

SceneTree::IdleCallback SceneTree::idle_callbacks[SceneTree::MAX_IDLE_CALLBACKS];
int SceneTree::idle_callback_count = 0;

void SceneTree::_call_idle_callbacks()
{
	for (int i = 0; i < idle_callback_count; i++) {
		idle_callbacks[i]();
	}
}

void SceneTree::add_idle_callback(IdleCallback p_callback)
{
	ERR_FAIL_COND(idle_callback_count >= MAX_IDLE_CALLBACKS);
	idle_callbacks[idle_callback_count++] = p_callback;
}

void SceneTree::set_disable_node_threading(bool p_disable)
{
	if (data) {
		data->node_threading_disabled = p_disable;
	}
}

void SceneTree::tree_changed() {}

void SceneTree::node_added(Node* p_node) { (void)p_node; }

void SceneTree::node_removed(Node* p_node)
{
	if (!data || !p_node) {
		return;
	}
	if (data->current_scene == p_node) {
		data->current_scene = nullptr;
	}
	if (data->nodes_removed_on_group_call_lock > 0) {
		data->nodes_removed_on_group_call.insert(p_node);
	}
}

void SceneTree::node_renamed(Node* p_node) { (void)p_node; }

void SceneTreeTimer::release_connections() {}

void SceneTree::_dispatch_input_event(const InputEvent& p_event)
{
	if (data && data->root) {
		data->root->push_input(p_event);
	}
}

void SceneTree::_call_input_pause(const String& p_group, CallInputType p_call_type,
	const InputEvent& p_input, Viewport* p_viewport)
{
	if (!data || !p_viewport) {
		return;
	}
	HashMap<String, SceneTreeGroup>::Iterator E = data->group_map.find(p_group);
	if (!E) {
		return;
	}
	_update_group_order(E->value);
	Vector<Node*> nodes_copy = E->value.first;
	data->nodes_removed_on_group_call_lock++;
	for (int i = nodes_copy.size() - 1; i >= 0; i--) {
		if (p_viewport->is_input_handled()) {
			break;
		}
		Node* n = nodes_copy[i];
		if (!n || data->nodes_removed_on_group_call.has(n) || !n->is_inside_tree() || !n->can_process()) {
			continue;
		}
		switch (p_call_type) {
		case CALL_INPUT_TYPE_INPUT:
			n->_call_input(p_input);
			break;
		case CALL_INPUT_TYPE_SHORTCUT_INPUT:
			n->_call_shortcut_input(p_input);
			break;
		case CALL_INPUT_TYPE_UNHANDLED_INPUT:
			n->_call_unhandled_input(p_input);
			break;
		case CALL_INPUT_TYPE_UNHANDLED_KEY_INPUT:
			n->_call_unhandled_key_input(p_input);
			break;
		}
	}
	data->nodes_removed_on_group_call_lock--;
	if (data->nodes_removed_on_group_call_lock == 0) {
		data->nodes_removed_on_group_call.clear();
	}
}

void SceneTree::flush_transform_notifications()
{
	if (!data) {
		return;
	}
	SelfList<Node>* n = data->xform_change_list.first();
	while (n) {
		Node* self = n->self();
		SelfList<Node>* next = n->next();
		data->xform_change_list.remove(n);
		n = next;
		if (self && self->is_inside_tree()) {
			self->notification(NOTIFICATION_TRANSFORM_CHANGED);
		}
	}
}

void SceneTree::_flush_delete_queue()
{
	if (!data) {
		return;
	}
	while (data->delete_queue.size()) {
		Node* n = data->delete_queue.front()->get();
		data->delete_queue.pop_front();
		if (!n) {
			continue;
		}
		if (n->get_parent()) {
			n->get_parent()->remove_child(n);
		}
		memdelete(n);
	}
}

void SceneTree::_flush_scene_change()
{
	if (!data || !data->pending_new_scene) {
		return;
	}
	Node* next = data->pending_new_scene;
	data->pending_new_scene = nullptr;
	if (data->current_scene) {
		if (data->current_scene->get_parent()) {
			data->current_scene->get_parent()->remove_child(data->current_scene);
		}
		memdelete(data->current_scene);
		data->current_scene = nullptr;
	}
	if (data->root) {
		data->current_scene = next;
		data->root->add_child(next);
	} else {
		memdelete(next);
	}
}

Error SceneTree::change_scene_to_node(Node* p_node)
{
	ERR_FAIL_NULL_V(p_node, ERR_INVALID_PARAMETER);
	ERR_FAIL_COND_V(!data, ERR_UNCONFIGURED);
	if (data->pending_new_scene && data->pending_new_scene != p_node) {
		memdelete(data->pending_new_scene);
	}
	data->pending_new_scene = p_node;
	return OK;
}

void SceneTree::process_timers(double p_delta, bool p_physics_frame)
{
	if (!data || data->timers.is_empty()) {
		return;
	}
	const double unscaled_delta = Engine::get_process_step();
	List<Ref<SceneTreeTimer>>::Element* L = data->timers.back();
	for (List<Ref<SceneTreeTimer>>::Element* E = data->timers.front(); E;) {
		List<Ref<SceneTreeTimer>>::Element* N = E->next();
		Ref<SceneTreeTimer> timer = E->get();
		if ((data->paused && !timer->is_process_always()) ||
			(timer->is_process_in_physics() != p_physics_frame)) {
			if (E == L) {
				break;
			}
			E = N;
			continue;
		}
		double step = timer->is_ignoring_time_scale() ? unscaled_delta : p_delta;
		timer->set_time_left(timer->get_time_left() - step);
		if (timer->get_time_left() <= 0.0) {
			data->timers.erase(E);
		}
		if (E == L) {
			break;
		}
		E = N;
	}
}

void SceneTree::_process_group(SceneTree::ProcessGroup* p_group, bool p_physics)
{
	if (!data || !p_group) {
		return;
	}
	Vector<Node*>& nodes = p_physics ? p_group->first.second : p_group->first.first;
	if (nodes.is_empty()) {
		return;
	}
	bool& order_dirty = p_group->second.first[p_physics ? 1 : 0];
	if (order_dirty) {
		Node** ptr = nodes.ptrw();
		int count = nodes.size();
		auto cmp = [p_physics](const Node* a, const Node* b) {
			int pa = p_physics ? a->get_physics_process_priority() : a->get_process_priority();
			int pb = p_physics ? b->get_physics_process_priority() : b->get_process_priority();
			if (pa != pb) {
				return pa < pb;
			}
			if (a->is_inside_tree() && b->is_inside_tree() && a != b) {
				return b->is_greater_than(a);
			}
			return a < b;
		};
		SortArray<Node*, decltype(cmp)> sorter{cmp};
		sorter.sort(ptr, count);
		order_dirty = false;
	}

	Vector<Node*> copy = nodes;
	data->nodes_removed_on_group_call_lock++;
	int internal_notif = p_physics ? Node::NOTIFICATION_INTERNAL_PHYSICS_PROCESS : Node::NOTIFICATION_INTERNAL_PROCESS;
	int user_notif = p_physics ? Node::NOTIFICATION_PHYSICS_PROCESS : Node::NOTIFICATION_PROCESS;

	for (int i = 0; i < copy.size(); i++) {
		Node* n = copy[i];
		if (!n || data->nodes_removed_on_group_call.has(n) || !n->is_inside_tree() || !n->can_process()) {
			continue;
		}
		if (p_physics) {
			if (n->is_physics_processing_internal()) {
				n->notification(internal_notif);
			}
			if (!data->nodes_removed_on_group_call.has(n) && n->is_inside_tree() && n->is_physics_processing()) {
				n->notification(user_notif);
			}
		} else {
			if (n->is_processing_internal()) {
				n->notification(internal_notif);
			}
			if (!data->nodes_removed_on_group_call.has(n) && n->is_inside_tree() && n->is_processing()) {
				n->notification(user_notif);
			}
		}
	}
	data->nodes_removed_on_group_call_lock--;
	if (data->nodes_removed_on_group_call_lock == 0) {
		data->nodes_removed_on_group_call.clear();
	}
}

void SceneTree::_process(bool p_physics)
{
	if (!data) {
		return;
	}
	_process_group(&data->default_process_group, p_physics);
	for (uint32_t i = 0; i < data->process_groups.size(); i++) {
		ProcessGroup* pg = data->process_groups[i];
		if (pg && !pg->second.first[2]) {
			_process_group(pg, p_physics);
		}
	}
}

void SceneTree::notify_group_flags(uint32_t p_call_flags, const String& p_group, int p_notification)
{
	if (!data) {
		return;
	}
	HashMap<String, SceneTreeGroup>::Iterator E = data->group_map.find(p_group);
	if (!E || E->value.first.is_empty()) {
		return;
	}
	_update_group_order(E->value);
	Vector<Node*> nodes = E->value.first;
	data->nodes_removed_on_group_call_lock++;
	if (p_call_flags & GROUP_CALL_REVERSE) {
		for (int i = nodes.size() - 1; i >= 0; i--) {
			Node* n = nodes[i];
			if (n && !data->nodes_removed_on_group_call.has(n) && n->is_inside_tree()) {
				n->notification(p_notification);
			}
		}
	} else {
		for (int i = 0; i < nodes.size(); i++) {
			Node* n = nodes[i];
			if (n && !data->nodes_removed_on_group_call.has(n) && n->is_inside_tree()) {
				n->notification(p_notification);
			}
		}
	}
	data->nodes_removed_on_group_call_lock--;
	if (data->nodes_removed_on_group_call_lock == 0) {
		data->nodes_removed_on_group_call.clear();
	}
}

void SceneTree::_flush_ugc() {}

void SceneTree::_accessibility_notify_change(Node const*, bool) {}

static bool s_scene_tree_editor_preview = false;

void SceneTree::set_editor_preview(bool p_enabled)
{
	if (s_scene_tree_editor_preview == p_enabled) {
		return;
	}
	s_scene_tree_editor_preview = p_enabled;
	const bool phys_active = !p_enabled && !is_paused() && !is_suspended();
#ifndef PHYSICS_3D_DISABLED
	if (PhysicsServer3D::is_initialized()) {
		PhysicsServer3D::set_active(phys_active);
	}
#endif
#ifndef PHYSICS_2D_DISABLED
	if (PhysicsServer2D::is_initialized()) {
		PhysicsServer2D::set_active(phys_active);
	}
#endif
}

bool SceneTree::is_editor_preview()
{
	return s_scene_tree_editor_preview;
}

bool SceneTree::physics_process(double p_time)
{
	if (!data) {
		return true;
	}
	data->physics_process_time = p_time;
	flush_transform_notifications();
	if (!s_scene_tree_editor_preview) {
		_process(true);
		GameModule::physics_tick(p_time);
		_flush_ugc();
		process_timers(p_time, true);
		process_tweens(p_time, true);
	}
	flush_transform_notifications();
	_flush_delete_queue();
	_call_idle_callbacks();
	return data->_quit;
}

bool SceneTree::process(double p_time)
{
	if (!data) {
		return true;
	}
	data->process_time = p_time;
	flush_transform_notifications();
	if (!s_scene_tree_editor_preview) {
		_process(false);
		GameModule::frame_tick(p_time);
		_flush_ugc();
		process_timers(p_time, false);
		process_tweens(p_time, false);
	}
	flush_transform_notifications();
	_flush_scene_change();
	_flush_delete_queue();
	_call_idle_callbacks();
	data->current_frame++;
	return data->_quit;
}

bool SceneTree::is_quit_requested()
{
	return data && data->_quit;
}

void SceneTree::clear_quit_request()
{
	if (data) {
		data->_quit = false;
	}
}

void SceneTree::clear_runtime_children()
{
	if (!data || !data->root) {
		return;
	}
	_flush_delete_queue();
	while (data->root->get_child_count(false) > 0) {
		Node* child = data->root->get_child(0, false);
		if (!child) {
			break;
		}
		data->root->remove_child(child);
		memdelete(child);
	}
	_flush_delete_queue();
}

static void _draw_vscn_box_item(CanvasItem* p_item)
{
	if (!p_item) {
		return;
	}
	Size2 sz = p_item->get_custom_draw_size();
	if (sz.x <= 0.0f || sz.y <= 0.0f) {
		return;
	}
	p_item->draw_rect(Rect2(-sz * 0.5f, sz), Color(1.0f, 1.0f, 1.0f, 1.0f));
}

static Ref<ImageTexture> _load_vscn_texture(const String& p_tex_path)
{
	if (p_tex_path.is_empty()) {
		return Ref<ImageTexture>();
	}
	String resolved = p_tex_path;
	if (resolved.begins_with("res://") || !FileAccess::exists(resolved)) {
		String global_p = ProjectSettings::globalize_path(p_tex_path);
		if (FileAccess::exists(global_p)) {
			resolved = global_p;
		}
	}
	if (!FileAccess::exists(resolved)) {
		return Ref<ImageTexture>();
	}
	Ref<Image> img;
	img.instantiate();
	if (ImageLoader::load_image(resolved, img) != OK || img.is_null() || img->is_empty()) {
		return Ref<ImageTexture>();
	}
	return ImageTexture::create_from_image(img);
}

int SceneTree::load_vscn_scene(const String& p_scene_path, Node* p_parent)
{
	Node* target_parent = p_parent ? p_parent : static_cast<Node*>(get_root());
	if (!target_parent || p_scene_path.is_empty()) {
		return 0;
	}

	String resolved = p_scene_path;
	if (resolved.begins_with("res://") || !FileAccess::exists(resolved)) {
		String global_p = ProjectSettings::globalize_path(p_scene_path);
		if (FileAccess::exists(global_p)) {
			resolved = global_p;
		}
	}
	if (!FileAccess::exists(resolved)) {
		return 0;
	}

	Ref<FileAccess> fa = FileAccess::open(resolved, FileAccess::READ);
	if (fa.is_null()) {
		return 0;
	}

	Node* scene_root = nullptr;
	int spawned = 0;
	int row_index = 0;

	while (!fa->eof_reached()) {
		String line = fa->get_line().strip_edges();
		if (line.is_empty() || line.begins_with("#") || line.begins_with(";")) {
			continue;
		}
		Vector<String> parts = line.split("|");
		if (parts.size() < 9) {
			continue;
		}

		String name = parts[0].strip_edges();
		String type_name = parts[1].strip_edges();
		float x = (float)parts[2].to_float();
		float y = (float)parts[3].to_float();
		float w = MAX(4.0f, (float)parts[4].to_float());
		float h = MAX(4.0f, (float)parts[5].to_float());
		Color col((float)parts[6].to_float(), (float)parts[7].to_float(), (float)parts[8].to_float(), 1.0f);
		String tex_path = parts.size() >= 10 ? parts[9].strip_edges() : String();
		String script_path = parts.size() >= 11 ? parts[10].strip_edges() : String();

		if (row_index == 0 && (type_name == "Node2D" || type_name == "Node") && tex_path.is_empty() && script_path.is_empty()) {
			Node2D* container = memnew(Node2D);
			container->set_name(name.is_empty() ? "MainScene" : name);
			container->set_position(Point2(x, y));
			target_parent->add_child(container);
			scene_root = container;
			spawned++;
			row_index++;
			continue;
		}

		Node* attach_parent = scene_root ? scene_root : target_parent;
		Point2 center_pos(x + w * 0.5f, y + h * 0.5f);
		Ref<ImageTexture> tex = _load_vscn_texture(tex_path);
		Node* created = nullptr;

		if (type_name == "Sprite2D") {
			Sprite2D* spr = memnew(Sprite2D);
			spr->set_position(center_pos);
			if (tex.is_valid()) {
				spr->set_texture(tex);
				Size2 tsz = tex->get_size();
				if (tsz.x > 0.0f && tsz.y > 0.0f) {
					spr->set_scale(Size2(w / tsz.x, h / tsz.y));
				}
			} else {
				spr->set_custom_draw_size(Size2(w, h));
				spr->set_self_modulate(col);
				spr->draw_callback = &_draw_vscn_box_item;
			}
			created = spr;
		} else if (type_name == "StaticBody2D" || type_name == "RigidBody2D" || type_name == "CharacterBody2D") {
			PhysicsBody2D::BodyMode bmode = PhysicsBody2D::MODE_STATIC;
			if (type_name == "RigidBody2D") {
				bmode = PhysicsBody2D::MODE_RIGID;
			} else if (type_name == "CharacterBody2D") {
				bmode = PhysicsBody2D::MODE_CHARACTER;
			}
			PhysicsBody2D* body = memnew(PhysicsBody2D(bmode));
			body->set_position(center_pos);

			CollisionShape2D* cs = memnew(CollisionShape2D);
			if (bmode == PhysicsBody2D::MODE_RIGID && Math::is_equal_approx(w, h)) {
				Ref<Shape2D> circle = memnew(Shape2D(Shape2D::SHAPE_CIRCLE));
				circle->set_radius(w * 0.5f);
				cs->set_shape(circle);
			} else {
				Ref<Shape2D> rect = memnew(Shape2D(Shape2D::SHAPE_RECTANGLE));
				rect->set_size(Size2(w, h));
				cs->set_shape(rect);
			}
			body->add_child(cs);

			if (tex.is_valid()) {
				Sprite2D* vis = memnew(Sprite2D);
				vis->set_texture(tex);
				Size2 tsz = tex->get_size();
				if (tsz.x > 0.0f && tsz.y > 0.0f) {
					vis->set_scale(Size2(w / tsz.x, h / tsz.y));
				}
				body->add_child(vis);
			} else {
				body->set_custom_draw_size(Size2(w, h));
				body->set_self_modulate(col);
				body->draw_callback = &_draw_vscn_box_item;
			}
			created = body;
		} else if (type_name == "StaticBody3D" || type_name == "RigidBody3D") {
			PhysicsBody3D::BodyMode m3 =
				(type_name == "RigidBody3D") ? PhysicsBody3D::MODE_RIGID : PhysicsBody3D::MODE_STATIC;
			PhysicsBody3D* b3 = memnew(PhysicsBody3D(m3));
			b3->set_position(Vector3((x - 576.0f) / 64.0f, MAX(0.5f, (600.0f - y) / 64.0f), 0.0f));
			CollisionShape3D* cs3 = memnew(CollisionShape3D);
			Ref<Shape3D> box3 = memnew(Shape3D(Shape3D::SHAPE_BOX));
			box3->set_size(Vector3(MAX(0.5f, w / 64.0f), MAX(0.5f, h / 64.0f), 1.0f));
			cs3->set_shape(box3);
			b3->add_child(cs3);
			created = b3;
		} else {
			Node2D* n2 = memnew(Node2D);
			n2->set_position(center_pos);
			if (tex.is_valid()) {
				Sprite2D* vis = memnew(Sprite2D);
				vis->set_texture(tex);
				Size2 tsz = tex->get_size();
				if (tsz.x > 0.0f && tsz.y > 0.0f) {
					vis->set_scale(Size2(w / tsz.x, h / tsz.y));
				}
				n2->add_child(vis);
			} else {
				n2->set_custom_draw_size(Size2(w, h));
				n2->set_self_modulate(col);
				n2->draw_callback = &_draw_vscn_box_item;
			}
			created = n2;
		}

		if (created) {
			created->set_name(name.is_empty() ? type_name : name);
			if (!script_path.is_empty()) {
				created->set_script_path(script_path);
			}
			attach_parent->add_child(created);
			if (CanvasItem* ci = dynamic_cast<CanvasItem*>(created)) {
				ci->queue_redraw();
			}
			spawned++;
		}
		row_index++;
	}

	return spawned;
}

#if defined(UNIX_ENABLED) && !defined(WEB_ENABLED)
#include <dlfcn.h>
#endif

// Exported marker used to detect whether the engine executable was linked with
// dynamic symbol export (`-rdynamic` / `--export-all-symbols` / `-export_dynamic`).
#if defined(_MSC_VER)
extern "C" __declspec(dllexport) int voltaire_engine_exports_symbols()
#elif defined(__GNUC__) || defined(__clang__)
extern "C" __attribute__((visibility("default"), used)) int voltaire_engine_exports_symbols()
#else
extern "C" int voltaire_engine_exports_symbols()
#endif
{
	return 1;
}

namespace GameModule
{
static void* library_handle = nullptr;
static bool loaded_is_self_handle = false;
static InitFunc init_fn = nullptr;
static TickFunc process_fn = nullptr;
static TickFunc physics_fn = nullptr;
static ShutdownFunc shutdown_fn = nullptr;
static String loaded_path;

bool is_loaded()
{
	return library_handle != nullptr && init_fn != nullptr;
}

bool load(const String& p_library_path)
{
	if (p_library_path.is_empty()) {
		return false;
	}
	if (library_handle) {
		unload();
	}

	const bool use_self = (p_library_path == "__self__");
	String resolved;
	if (!use_self) {
		resolved = ProjectSettings::globalize_path(p_library_path);
		if (!FileAccess::exists(resolved)) {
			if (FileAccess::exists(p_library_path)) {
				resolved = p_library_path;
			} else {
#if defined(ANDROID_ENABLED) || defined(WEB_ENABLED)
				resolved = p_library_path.get_file();
#else
				return false;
#endif
			}
		}
	}

#if defined(UNIX_ENABLED) && !defined(WEB_ENABLED) && !defined(MACOS_ENABLED) && !defined(IOS_ENABLED) && !defined(VISIONOS_ENABLED)
	if (!use_self && dlsym(RTLD_DEFAULT, "voltaire_engine_exports_symbols") == nullptr) {
		ERR_PRINT("GameModule: This engine executable was linked without '-rdynamic', so game "
				  "modules cannot resolve engine symbols (e.g. 'typeinfo for Node2D'). Regenerate "
				  "the build files (`premake5 ninja`) and rebuild the engine, then try again: " +
			resolved);
		return false;
	}
#endif

	void* handle = nullptr;
	bool self_handle = false;
	if (use_self) {
#if defined(UNIX_ENABLED)
#if defined(RTLD_SELF)
		handle = RTLD_SELF;
#else
		handle = RTLD_DEFAULT;
#endif
		self_handle = true;
#else
		return false;
#endif
	} else {
		OS::GDExtensionData ext_data;
#if defined(WINDOWS_ENABLED) && defined(TOOLS_ENABLED)
		// Load a shadow copy (~game.dll) so Windows does not lock bin/game.dll during editor builds.
		ext_data.second.first = true;
#endif
		Error err = OS::open_dynamic_library(resolved, handle, &ext_data);
		if (err != OK || !handle) {
#if !defined(ANDROID_ENABLED) && !defined(WEB_ENABLED)
			ERR_PRINT("GameModule: Failed to open dynamic library: " + resolved);
#endif
			return false;
		}
	}

	void* sym_init = nullptr;
	if (OS::get_dynamic_library_symbol_handle(handle, "voltaire_game_init", sym_init, use_self) != OK || !sym_init) {
		if (!use_self) {
			ERR_PRINT("GameModule: Missing required 'voltaire_game_init' symbol in: " + resolved);
			OS::close_dynamic_library(handle);
		}
		return false;
	}

	void* sym_proc = nullptr;
	void* sym_phys = nullptr;
	void* sym_shut = nullptr;
	OS::get_dynamic_library_symbol_handle(handle, "voltaire_game_process", sym_proc, true);
	OS::get_dynamic_library_symbol_handle(handle, "voltaire_game_physics_process", sym_phys, true);
	OS::get_dynamic_library_symbol_handle(handle, "voltaire_game_shutdown", sym_shut, true);

	library_handle = handle;
	loaded_is_self_handle = self_handle;
	init_fn = reinterpret_cast<InitFunc>(sym_init);
	process_fn = reinterpret_cast<TickFunc>(sym_proc);
	physics_fn = reinterpret_cast<TickFunc>(sym_phys);
	shutdown_fn = reinterpret_cast<ShutdownFunc>(sym_shut);
	loaded_path = use_self ? String("__self__") : resolved;
	return true;
}

bool try_autoload_for_project(const String& p_project_dir, const String& p_explicit_lib)
{
	if (!p_explicit_lib.is_empty()) {
		return load(p_explicit_lib);
	}
	String base = p_project_dir;
	if (base.is_empty() || base == "res://") {
		base = OS::get_cwd();
	} else if (base.begins_with("res://")) {
		base = ProjectSettings::globalize_path(base);
	}
#if defined(WINDOWS_ENABLED)
	const char* candidates[] = { "bin/game.dll", "bin/libgame.dll", "game.dll", "libgame.dll" };
#elif defined(MACOS_ENABLED)
	const char* candidates[] = {
		"bin/libgame.dylib", "libgame.dylib", "bin/game.dylib", "bin/libgame.so"
	};
#elif defined(IOS_ENABLED) || defined(VISIONOS_ENABLED)
	const char* candidates[] = {
		"Frameworks/libgame.framework", "libgame.framework",
		"Frameworks/libgame.dylib", "libgame.dylib", "bin/libgame.dylib"
	};
#elif defined(WEB_ENABLED)
	const char* candidates[] = { "bin/libgame.wasm", "libgame.wasm", "game.wasm", "bin/libgame.so" };
#else
	const char* candidates[] = { "bin/libgame.so", "libgame.so" };
#endif
	for (size_t i = 0; i < sizeof(candidates) / sizeof(candidates[0]); i++) {
		String candidate = base.path_join(candidates[i]);
		if (FileAccess::exists(candidate)) {
			return load(candidate);
		}
	}
#if defined(MACOS_ENABLED)
	String bundle_fw =
		OS::get_executable_path().get_base_dir().path_join("../Frameworks/libgame.dylib").simplify_path();
	if (FileAccess::exists(bundle_fw)) {
		return load(bundle_fw);
	}
#elif defined(ANDROID_ENABLED)
	if (load("libgame.so")) {
		return true;
	}
#elif defined(IOS_ENABLED) || defined(VISIONOS_ENABLED) || defined(WEB_ENABLED)
	if (load("__self__")) {
		return true;
	}
#endif
	return false;
}

void initialize_root(Window* p_root)
{
	if (init_fn && p_root) {
		init_fn(p_root);
	}
}

void frame_tick(double p_delta)
{
	if (process_fn) {
		process_fn(p_delta);
	}
}

void physics_tick(double p_delta)
{
	if (physics_fn) {
		physics_fn(p_delta);
	}
}

void unload()
{
	if (!library_handle) {
		return;
	}
	if (shutdown_fn) {
		shutdown_fn();
	}
	if (!loaded_is_self_handle) {
		OS::close_dynamic_library(library_handle);
	}
	library_handle = nullptr;
	loaded_is_self_handle = false;
	init_fn = nullptr;
	process_fn = nullptr;
	physics_fn = nullptr;
	shutdown_fn = nullptr;
	loaded_path = String();
}
} // namespace GameModule

#ifndef _3D_DISABLED

#include "servers/display/display_server.h"
#include "servers/display/display_server.h"


#ifdef DEV_ENABLED

// Uncomment this to enable some slow extra DEV_ENABLED
// checks to ensure there aren't more than one object added to the lists.
// #define GODOT_SCENE_TREE_FTI_EXTRA_CHECKS

// Uncomment this to regularly print the tree that is being interpolated.
// #define GODOT_SCENE_TREE_FTI_PRINT_TREE

#endif

void SceneTreeFTI::initialize()
{
	if (!_initialized) {
		mirror = 0;
		enabled = false;
		in_frame = false;
		frame_start = true;
		traversal_mode = TM_DEFAULT;
		use_optimized_traversal_method = true;
		periodic_debug_log = false;
		debug_node_count = 0;
		debug_nodes_processed = 0;
		_initialized = true;
	}
}

void SceneTreeFTI::finalize()
{
	if (!_initialized) {
		return;
	}
	tick_xform_list[0] = LocalVector<Node3D*>();
	tick_xform_list[1] = LocalVector<Node3D*>();
	frame_xform_list = LocalVector<Node3D*>();
	frame_xform_list_forced = LocalVector<Node3D*>();
	tick_property_list[0] = LocalVector<Node3D*>();
	tick_property_list[1] = LocalVector<Node3D*>();
	frame_property_list = LocalVector<Node3D*>();
	request_reset_list = LocalVector<Node3D*>();
	for (uint32_t d = 0; d < scene_tree_depth_limit; d++) {
		dirty_node_depth_lists[d] = LocalVector<Node3D*>();
	}
	enabled = false;
	_initialized = false;
}

void SceneTreeFTI::_reset_node3d_flags(Node3D& r_node)
{
	r_node.data.fti_on_tick_xform_list = false;
	r_node.data.fti_on_tick_property_list = false;
	r_node.data.fti_on_frame_xform_list = false;
	r_node.data.fti_on_frame_property_list = false;
	r_node.data.fti_global_xform_interp_set = false;
	r_node.data.fti_frame_xform_force_update = false;
	r_node.data.fti_processed = false;
}

void SceneTreeFTI::set_enabled(Node* p_root, bool p_enabled)
{
	if (!_initialized || enabled == p_enabled) {
		return;
	}
	MutexLock lock(mutex);

	tick_xform_list[0].clear();
	tick_xform_list[1].clear();

	frame_xform_list.clear();
	frame_xform_list_forced.clear();

	tick_property_list[0].clear();
	tick_property_list[1].clear();

	frame_property_list.clear();
	request_reset_list.clear();

	_clear_depth_lists();

	// Node3D flags must be reset.
	if (p_root) {
		_reset_flags(p_root);
	}

	enabled = p_enabled;
}

void SceneTreeFTI::tick_update()
{
	if (!_initialized || !enabled) {
		return;
	}
	MutexLock lock(mutex);

	_update_request_resets();

	uint32_t curr_mirror = mirror;
	uint32_t prev_mirror = curr_mirror ? 0 : 1;

	LocalVector<Node3D*>& curr = tick_xform_list[curr_mirror];
	LocalVector<Node3D*>& prev = tick_xform_list[prev_mirror];

	// First detect on the previous list but not on this tick list.
	for (uint32_t n = 0; n < prev.size(); n++) {
		Node3D* s = prev[n];
		if (!s->data.fti_on_tick_xform_list) {
			// Needs a reset so jittering will stop.
			s->fti_pump_xform();

			// Optimization - detect whether we have rested at identity xform.
			s->data.fti_is_identity_xform = s->data.local_transform == Transform3D();

			// This may not get updated so set it to the same as global xform.
			// TODO: double check this is the best value.
			s->data.global_transform_interpolated = s->get_global_transform();

			// Remove from interpolation list.
			if (s->data.fti_on_frame_xform_list) {
				_node_remove_from_frame_list(*s, false);
			}

			// Ensure that the node gets at least ONE further
			// update in the resting position in the next frame update.
			if (!s->data.fti_frame_xform_force_update) {
				_node_add_to_frame_list(*s, true);
			}
		}
	}

	LocalVector<Node3D*>& curr_prop = tick_property_list[curr_mirror];
	LocalVector<Node3D*>& prev_prop = tick_property_list[prev_mirror];

	// Detect on the previous property list but not on this tick list.
	for (uint32_t n = 0; n < prev_prop.size(); n++) {
		Node3D* s = prev_prop[n];

		if (!s->data.fti_on_tick_property_list) {
			// Needs a reset so jittering will stop.
			s->fti_pump_xform();

			// Ensure the servers are up to date with the final resting value.
			s->fti_update_servers_property();

			// Remove from interpolation list.
			if (s->data.fti_on_frame_property_list) {
				s->data.fti_on_frame_property_list = false;
				frame_property_list.erase_unordered(s);

#ifdef GODOT_SCENE_TREE_FTI_EXTRA_CHECKS
				DEV_CHECK_ONCE(frame_property_list.find(s) == -1);
#endif
			}
		}
	}

	// Pump all on the property list that are NOT on the tick list.
	for (uint32_t n = 0; n < curr_prop.size(); n++) {
		Node3D* s = curr_prop[n];

		// Reset, needs to be marked each tick.
		s->data.fti_on_tick_property_list = false;
		s->fti_pump_property();
	}

	// Now pump all on the current list.
	for (uint32_t n = 0; n < curr.size(); n++) {
		Node3D* s = curr[n];

		// Reset, needs to be marked each tick.
		s->data.fti_on_tick_xform_list = false;

		// Pump.
		s->fti_pump_xform();
	}

	// Clear previous list and flip.
	prev.clear();
	prev_prop.clear();
	mirror = prev_mirror;
}

void SceneTreeFTI::node_3d_request_reset(Node3D* p_node)
{
	if (!_initialized) {
		return;
	}
	DEV_CHECK_ONCE(enabled);
	DEV_ASSERT(p_node);

	MutexLock lock(mutex);

	if (!p_node->_is_physics_interpolation_reset_requested()) {
		p_node->_set_physics_interpolation_reset_requested(true);
#ifdef GODOT_SCENE_TREE_FTI_EXTRA_CHECKS
		DEV_CHECK_ONCE(request_reset_list.find(p_node) == -1);
#endif
		request_reset_list.push_back(p_node);
	}
}

void SceneTreeFTI::_node_3d_notify_set_property(Node3D& r_node)
{
	if (!_initialized || !r_node.is_physics_interpolated()) {
		return;
	}

	DEV_CHECK_ONCE(enabled);

	// Note that a Node3D can be on BOTH the transform list and the property list.
	if (!r_node.data.fti_on_tick_property_list) {
		r_node.data.fti_on_tick_property_list = true;

		// Should only appear once in the property list.
#ifdef GODOT_SCENE_TREE_FTI_EXTRA_CHECKS
		DEV_CHECK_ONCE(tick_property_list[mirror].find(&r_node) == -1);
#endif
		tick_property_list[mirror].push_back(&r_node);
	}

	if (!r_node.data.fti_on_frame_property_list) {
		r_node.data.fti_on_frame_property_list = true;

		// Should only appear once in the property frame list.
#ifdef GODOT_SCENE_TREE_FTI_EXTRA_CHECKS
		DEV_CHECK_ONCE(frame_property_list.find(&r_node) == -1);
#endif
		frame_property_list.push_back(&r_node);
	}
}

void SceneTreeFTI::_clear_depth_lists()
{
	if (!_initialized) {
		return;
	}
	for (uint32_t d = 0; d < scene_tree_depth_limit; d++) {
		dirty_node_depth_lists[d].clear();
	}
}

void SceneTreeFTI::_node_add_to_frame_list(Node3D& r_node, bool p_forced)
{
	if (!_initialized) {
		return;
	}
	if (p_forced) {
		DEV_ASSERT(!r_node.data.fti_frame_xform_force_update);
#ifdef GODOT_SCENE_TREE_FTI_EXTRA_CHECKS
		int64_t found = frame_xform_list_forced.find(&r_node);
		if (found != -1) {
			ERR_FAIL_COND(found != -1);
		}
#endif
		frame_xform_list_forced.push_back(&r_node);
		r_node.data.fti_frame_xform_force_update = true;
	}
	else {
		DEV_ASSERT(!r_node.data.fti_on_frame_xform_list);
#ifdef GODOT_SCENE_TREE_FTI_EXTRA_CHECKS
		int64_t found = frame_xform_list.find(&r_node);
		if (found != -1) {
			ERR_FAIL_COND(found != -1);
		}
#endif
		frame_xform_list.push_back(&r_node);
		r_node.data.fti_on_frame_xform_list = true;
	}
}

void SceneTreeFTI::_node_remove_from_frame_list(Node3D& r_node, bool p_forced)
{
	if (!_initialized) {
		return;
	}
	if (p_forced) {
		DEV_ASSERT(r_node.data.fti_frame_xform_force_update);
		frame_xform_list_forced.erase_unordered(&r_node);
		r_node.data.fti_frame_xform_force_update = false;
	}
	else {
		DEV_ASSERT(r_node.data.fti_on_frame_xform_list);
		frame_xform_list.erase_unordered(&r_node);
		r_node.data.fti_on_frame_xform_list = false;
	}
}

void SceneTreeFTI::_node_3d_notify_set_xform(Node3D& r_node)
{
	if (!_initialized) {
		return;
	}
	DEV_CHECK_ONCE(enabled);

	if (!r_node.is_physics_interpolated()) {
		// Force an update of non-interpolated to servers
		// on the next traversal.
		if (!r_node.data.fti_frame_xform_force_update) {
			_node_add_to_frame_list(r_node, true);
		}

		// ToDo: Double check this is a win,
		// non-interpolated nodes we always check for identity,
		// *just in case*.
		r_node.data.fti_is_identity_xform = r_node.get_transform() == Transform3D();
		return;
	}

	r_node.data.fti_is_identity_xform = false;

	if (!r_node.data.fti_on_tick_xform_list) {
		r_node.data.fti_on_tick_xform_list = true;

		// Should only appear once in the xform list.
#ifdef GODOT_SCENE_TREE_FTI_EXTRA_CHECKS
		DEV_CHECK_ONCE(tick_xform_list[mirror].find(&r_node) == -1);
#endif
		tick_xform_list[mirror].push_back(&r_node);
	}

	if (!r_node.data.fti_on_frame_xform_list) {
		_node_add_to_frame_list(r_node, false);
	}

	// If we are in the second half of a frame, always add to the force update list,
	// because we ignore the tick update list during the second update.
	if (in_frame) {
		if (!r_node.data.fti_frame_xform_force_update) {
			_node_add_to_frame_list(r_node, true);
		}
	}
}

void SceneTreeFTI::node_3d_notify_delete(Node3D* p_node)
{
	if (!_initialized || !enabled) {
		return;
	}

	ERR_FAIL_NULL(p_node);

	MutexLock lock(mutex);

	// Remove from frame lists.
	if (p_node->data.fti_on_frame_xform_list) {
		_node_remove_from_frame_list(*p_node, false);
	}
	if (p_node->data.fti_frame_xform_force_update) {
		_node_remove_from_frame_list(*p_node, true);
	}

	// Ensure this is kept in sync with the lists, in case a node
	// is removed and re-added to the scene tree multiple times
	// on the same frame / tick.
	p_node->_set_physics_interpolation_reset_requested(false);

	// Keep flags consistent for the same as a new node,
	// because this node may re-enter the scene tree.
	_reset_node3d_flags(*p_node);

	// This can potentially be optimized for large scenes with large churn,
	// as it will be doing a linear search through the lists.
	tick_xform_list[0].erase_unordered(p_node);
	tick_xform_list[1].erase_unordered(p_node);

	tick_property_list[0].erase_unordered(p_node);
	tick_property_list[1].erase_unordered(p_node);

	frame_property_list.erase_unordered(p_node);
	request_reset_list.erase_unordered(p_node);

#ifdef GODOT_SCENE_TREE_FTI_EXTRA_CHECKS
	// There should only be one occurrence on the lists.
	// Check this in DEV_ENABLED builds.
	DEV_CHECK_ONCE(tick_xform_list[0].find(p_node) == -1);
	DEV_CHECK_ONCE(tick_xform_list[1].find(p_node) == -1);

	DEV_CHECK_ONCE(tick_property_list[0].find(p_node) == -1);
	DEV_CHECK_ONCE(tick_property_list[1].find(p_node) == -1);

	DEV_CHECK_ONCE(frame_property_list.find(p_node) == -1);
	DEV_CHECK_ONCE(request_reset_list.find(p_node) == -1);

	DEV_CHECK_ONCE(frame_xform_list.find(p_node) == -1);
	DEV_CHECK_ONCE(frame_xform_list_forced.find(p_node) == -1);
#endif
}

void SceneTreeFTI::frame_update(Node* p_root, bool p_frame_start)
{
	(void)p_root;
	(void)p_frame_start;
}

void SceneTreeFTI::_create_depth_lists() {}

void SceneTreeFTI::_update_request_resets() {}

void SceneTreeFTI::_reset_flags(Node*) {}

#endif // ndef _3D_DISABLED

#ifndef _3D_DISABLED


#endif // ndef _3D_DISABLED

#include "servers/display/display_server.h"

#include "core/version_generated.gen.h"

String MultiplayerAPI::default_interface;

void MultiplayerAPI::set_default_interface(const String& p_interface)
{
	default_interface = String(p_interface);
}

String MultiplayerAPI::get_default_interface() { return default_interface; }

Ref<MultiplayerAPI> MultiplayerAPI::create_default_interface()
{
	return Ref<MultiplayerAPI>(memnew(MultiplayerAPI));
}

#ifndef MODULE_MULTIPLAYER_ENABLED

MultiplayerAPI::MultiplayerAPI() {}

MultiplayerAPI::~MultiplayerAPI() {}

int MultiplayerAPI::get_unique_id() { return 0; }

Vector<int> MultiplayerAPI::get_peer_ids() { return Vector<int>(); }

int MultiplayerAPI::get_remote_sender_id() const { return 0; }

Error MultiplayerAPI::poll() { return OK; }

void MultiplayerAPI::set_multiplayer_peer(const Ref<MultiplayerPeer>& p_peer) {}

Ref<MultiplayerPeer> MultiplayerAPI::get_multiplayer_peer() { return Ref<MultiplayerPeer>(); }

void MultiplayerAPI::clear() {}

void MultiplayerAPI::set_root_path(const NodePath& p_path) {}

NodePath MultiplayerAPI::get_root_path() const { return NodePath(); }

void MultiplayerAPI::disconnect_peer(int p_id) {}

Error MultiplayerAPI::send_auth(int p_to, Vector<uint8_t> p_bytes) { return ERR_UNCONFIGURED; }

Error MultiplayerAPI::complete_auth(int p_peer) { return ERR_UNCONFIGURED; }

void MultiplayerAPI::set_auth_timeout(double p_timeout) {}

double MultiplayerAPI::get_auth_timeout() const { return 0.0; }

Vector<int> MultiplayerAPI::get_authenticating_peer_ids() { return Vector<int>(); }

Error MultiplayerAPI::send_command(int p_to, const uint8_t* p_packet, int p_packet_len)
{
	return ERR_UNCONFIGURED;
}

Error MultiplayerAPI::send_bytes(
	Vector<uint8_t> p_data, int p_to, MultiplayerPeer::TransferMode p_mode, int p_channel)
{
	return ERR_UNCONFIGURED;
}

HashSet<int> MultiplayerAPI::get_connected_peers() const { return HashSet<int>(); }

void MultiplayerAPI::set_remote_sender_override(int p_id) {}

void MultiplayerAPI::set_refuse_new_connections(bool p_refuse) {}

bool MultiplayerAPI::is_refusing_new_connections() const { return false; }

void MultiplayerAPI::set_allow_object_decoding(bool p_enable) {}

bool MultiplayerAPI::is_object_decoding_allowed() const { return false; }

void MultiplayerAPI::set_server_relay_enabled(bool p_enabled) {}

bool MultiplayerAPI::is_server_relay_enabled() const { return false; }

void MultiplayerAPI::set_max_sync_packet_size(int p_size) {}

int MultiplayerAPI::get_max_sync_packet_size() const { return 0; }

void MultiplayerAPI::set_max_delta_packet_size(int p_size) {}

int MultiplayerAPI::get_max_delta_packet_size() const { return 0; }

#endif // MODULE_MULTIPLAYER_ENABLED

#include "servers/display/display_server.h"

uint32_t MultiplayerPeer::generate_unique_id() const
{
	uint32_t hash = 0;

	while (hash == 0 || hash == 1) {
		hash = hash_murmur3_one_32((uint32_t)OS::get_ticks_usec());
		hash = hash_murmur3_one_32((uint32_t)OS::get_unix_time(), hash);
		hash =
			hash_murmur3_one_32((uint32_t)OS::get_user_data_dir().hash64(), hash);
		hash = hash_murmur3_one_32((uint32_t)((uint64_t)this), hash);  // Rely on ASLR heap
		hash = hash_murmur3_one_32((uint32_t)((uint64_t)&hash), hash); // Rely on ASLR stack

		hash = hash_fmix32(hash);
		hash =
			hash &
			0x7FFFFFFF; // Make it compatible with unsigned, since negative ID is used for exclusion
	}

	return hash;
}

void MultiplayerPeer::set_transfer_channel(int p_channel) { transfer_channel = p_channel; }

int MultiplayerPeer::get_transfer_channel() const { return transfer_channel; }

void MultiplayerPeer::set_transfer_mode(TransferMode p_mode) { transfer_mode = p_mode; }

MultiplayerPeer::TransferMode MultiplayerPeer::get_transfer_mode() const { return transfer_mode; }

void MultiplayerPeer::set_refuse_new_connections(bool p_enable) { refuse_connections = p_enable; }

bool MultiplayerPeer::is_refusing_new_connections() const { return refuse_connections; }

bool MultiplayerPeer::is_server_relay_supported() const { return false; }

/*************/

#include "core/io/file_access.h"
#include "core/os/mutex.h"
#include "core/os/memory.h"
#include "servers/display/display_server.h"

class Thread;
class Timer;
class StreamPeerGZIP;

class HTTPRequest : public Node
{
public:
	enum Result
	{
		RESULT_SUCCESS,
		RESULT_CHUNKED_BODY_SIZE_MISMATCH,
		RESULT_CANT_CONNECT,
		RESULT_CANT_RESOLVE,
		RESULT_CONNECTION_ERROR,
		RESULT_TLS_HANDSHAKE_ERROR,
		RESULT_NO_RESPONSE,
		RESULT_BODY_SIZE_LIMIT_EXCEEDED,
		RESULT_BODY_DECOMPRESS_FAILED,
		RESULT_REQUEST_FAILED,
		RESULT_DOWNLOAD_FILE_CANT_OPEN,
		RESULT_DOWNLOAD_FILE_WRITE_ERROR,
		RESULT_REDIRECT_LIMIT_REACHED,
		RESULT_TIMEOUT

	};

private:
	bool requesting = false;
	bool download_complete = false;

	String request_string;
	String url;
	int port = 80;
	Vector<String> headers;
	bool use_tls = false;
	Ref<TLSOptions> tls_options;
	HTTPClient::Method method;
	Vector<uint8_t> request_data;

	bool request_sent = false;
	Ref<HTTPClient> client;
	PackedByteArray body;
	SafeFlag use_threads;
	bool accept_gzip = true;

	bool got_response = false;
	int response_code = 0;
	Vector<String> response_headers;

	String download_to_file;
	bool keep_partial_download = false;
	bool append_to_download_file = false;

	Ref<StreamPeerGZIP> decompressor;
	Ref<FileAccess> file;

	int body_len = -1;
	SafeNumeric<int> downloaded;
	SafeNumeric<int> final_body_size;
	int body_size_limit = -1;

	int redirections = 0;

	bool _update_connection();

	int max_redirects = 8;

	double timeout = 0;

	void _redirect_request(const String& p_new_url);

	bool _is_content_header(const String& p_header) const;
	bool _is_method_safe() const;
	Error _get_redirect_headers(Vector<String>* r_headers);
	bool _is_automatic_redirect() const;

	bool _handle_response(bool* ret_value);

	Error _parse_url(const String& p_url);
	Error _request();

	bool has_header(const PackedStringArray& p_headers, const String& p_header_name);
	String get_header_value(const PackedStringArray& p_headers, const String& header_name);

	SafeFlag thread_done;
	SafeFlag thread_request_quit;

	Thread thread;

	void _defer_done(int p_status, int p_code, const PackedStringArray& p_headers,
		const PackedByteArray& p_data);
	void _request_done(int p_status, int p_code, const PackedStringArray& p_headers,
		const PackedByteArray& p_data);
	static void _thread_func(void* p_userdata);

protected:
	void _notification(int p_what);
	VOLTAIRE_NOTIFICATION(HTTPRequest, Node)

public:
	void cancel_request();
	HTTPClient::Status get_http_client_status() const;

	void set_use_threads(bool p_use);
	bool is_using_threads() const;

	void set_accept_gzip(bool p_gzip);
	bool is_accepting_gzip() const;

	void set_download_file(const String& p_file);
	String get_download_file() const;

	void set_keep_partial_download(bool p_keep);
	bool is_keeping_partial_download() const;

	void set_append_to_download_file(bool p_append);
	bool is_appending_to_download_file() const;

	void set_download_chunk_size(int p_chunk_size);
	int get_download_chunk_size() const;

	void set_body_size_limit(int p_bytes);
	int get_body_size_limit() const;

	void set_max_redirects(int p_max);
	int get_max_redirects() const;

	Timer* timer = nullptr;

	void set_timeout(double p_timeout);
	double get_timeout();

	void _timeout();

	int get_downloaded_bytes() const;
	int get_body_size() const;

	void set_http_proxy(const String& p_host, int p_port);
	void set_https_proxy(const String& p_host, int p_port);

	void set_tls_options(const Ref<TLSOptions>& p_options);

	HTTPRequest();
};

#include "servers/display/display_server.h"

Error HTTPRequest::_request()
{
	return client->connect_to_host(url, port, use_tls ? tls_options : nullptr);
}

Error HTTPRequest::_parse_url(const String& p_url)
{
	use_tls = false;
	request_string = "";
	port = 80;
	request_sent = false;
	got_response = false;
	body_len = -1;
	body.clear();
	downloaded.set(0);
	final_body_size.set(0);
	redirections = 0;

	String scheme;
	String fragment;
	Error err = p_url.parse_url(scheme, url, port, request_string, fragment);
	ERR_FAIL_COND_V_MSG(err != OK, err, vformat("Error parsing URL: '%s'.", p_url));

	if (scheme == "https://") {
		use_tls = true;
	}
	else if (scheme != "http://") {
		ERR_FAIL_V_MSG(ERR_INVALID_PARAMETER, vformat("Invalid URL scheme: '%s'.", scheme));
	}

	if (port == 0) {
		port = use_tls ? 443 : 80;
	}
	if (request_string.is_empty()) {
		request_string = "/";
	}
	return OK;
}

bool HTTPRequest::has_header(const PackedStringArray& p_headers, const String& p_header_name)
{
	bool exists = false;

	String lower_case_header_name = p_header_name.to_lower();
	for (int i = 0; i < p_headers.size() && !exists; i++) {
		String sanitized = p_headers[i].strip_edges().to_lower();
		if (sanitized.begins_with(lower_case_header_name)) {
			exists = true;
		}
	}

	return exists;
}

String HTTPRequest::get_header_value(
	const PackedStringArray& p_headers, const String& p_header_name)
{
	String value = "";

	String lowwer_case_header_name = p_header_name.to_lower();
	for (int i = 0; i < p_headers.size(); i++) {
		if (p_headers[i].find_char(':') > 0) {
			Vector<String> parts = p_headers[i].split(":", false, 1);
			if (parts.size() > 1 && parts[0].strip_edges().to_lower() == lowwer_case_header_name) {
				value = parts[1].strip_edges();
				break;
			}
		}
	}

	return value;
}

void HTTPRequest::_thread_func(void* p_userdata)
{
	HTTPRequest* hr = static_cast<HTTPRequest*>(p_userdata);

	Error err = hr->_request();

	if (err != OK) {
		hr->_defer_done(RESULT_CANT_CONNECT, 0, PackedStringArray(), PackedByteArray());
	}
	else {
		while (!hr->thread_request_quit.is_set()) {
			bool exit = hr->_update_connection();
			if (exit) {
				break;
			}
			OS::delay_usec(1);
		}
	}

	hr->thread_done.set();
}

void HTTPRequest::cancel_request()
{
	timer->stop();

	if (!requesting) {
		return;
	}

	if (!use_threads.is_set()) {
		set_process_internal(false);
	}
	else {
		thread_request_quit.set();
		if (thread.is_started()) {
			thread.wait_to_finish();
		}
	}

	if (file.is_valid()) {
		file.unref();
		if (!download_complete && !keep_partial_download) {
			DirAccess::remove_absolute(download_to_file);
		}
	}

	decompressor.unref();
	client->close();
	body.clear();
	got_response = false;
	response_code = -1;
	request_sent = false;
	download_complete = false;
	append_to_download_file = false;
	requesting = false;
}

bool HTTPRequest::_is_content_header(const String& p_header) const
{
	return (p_header.begins_with("content-type:") || p_header.begins_with("content-length:") ||
			p_header.begins_with("content-location:") ||
			p_header.begins_with("content-encoding:") ||
			p_header.begins_with("transfer-encoding:") || p_header.begins_with("connection:") ||
			p_header.begins_with("authorization:"));
}

bool HTTPRequest::_is_method_safe() const
{
	return (method == HTTPClient::METHOD_GET || method == HTTPClient::METHOD_HEAD ||
			method == HTTPClient::METHOD_OPTIONS || method == HTTPClient::METHOD_TRACE);
}

Error HTTPRequest::_get_redirect_headers(Vector<String>* r_headers)
{
	for (const String& E : headers) {
		const String h = E.to_lower();
		// We strip content headers when changing a redirect to GET.
		if (!_is_content_header(h)) {
			r_headers->push_back(E);
		}
	}
	return OK;
}

bool HTTPRequest::_is_automatic_redirect() const
{
	if (unlikely(method == HTTPClient::METHOD_CONNECT)) {
		// Never automatically redirect CONNECT requests.
		return false;
	}
	else if (response_code == 301 || response_code == 302 || response_code == 303 ||
			   response_code == 305) {
		// We change unsafe methods to GET for 301, 302, and 303, so these are always redirected.
		// 305 is deprecated and treated as equivalent to 302.
		return true;
	}
	else if ((response_code == 307 || response_code == 308) && _is_method_safe()) {
		// We only automatically redirect for safe methods on method-preserving status codes.
		return true;
	}
	else {
		return false;
	}
}

bool HTTPRequest::_handle_response(bool* ret_value)
{
	if (!client->has_response()) {
		_defer_done(RESULT_NO_RESPONSE, 0, PackedStringArray(), PackedByteArray());
		*ret_value = true;
		return true;
	}

	got_response = true;
	response_code = client->get_response_code();
	List<String> rheaders;
	client->get_response_headers(&rheaders);
	response_headers.clear();
	downloaded.set(0);
	final_body_size.set(0);
	decompressor.unref();

	for (const String& E : rheaders) {
		response_headers.push_back(E);
	}

	if (_is_automatic_redirect()) {
		// Follow redirect.

		if (max_redirects >= 0 && redirections >= max_redirects) {
			_defer_done(
				RESULT_REDIRECT_LIMIT_REACHED, response_code, response_headers, PackedByteArray());
			*ret_value = true;
			return true;
		}

		String new_request;

		for (const String& E : rheaders) {
			if (E.to_lower().begins_with("location: ")) {
				new_request = E.substr(9).strip_edges();
			}
		}

		if (!new_request.is_empty()) {
			// Process redirect.
			client->close();
			int new_redirs = redirections + 1; // Because _request() will clear it.
			Error err;
			if (new_request.begins_with("http")) {
				// New url, new request.
				_parse_url(new_request);
			}
			else {
				request_string = new_request;
			}

			err = _request();
			if (err == OK) {
				request_sent = false;
				got_response = false;
				body_len = -1;
				body.clear();
				downloaded.set(0);
				final_body_size.set(0);
				redirections = new_redirs;
				*ret_value = false;
				if (!_is_method_safe()) {
					// 301, 302, and 303 are changed to GET for unsafe methods.
					// See: https://www.rfc-editor.org/rfc/rfc9110#section-15.4-3.1
					method = HTTPClient::METHOD_GET;
					// Content headers should be dropped if changing method.
					// See: https://www.rfc-editor.org/rfc/rfc9110#section-15.4-6.2.1
					Vector<String> req_headers;
					_get_redirect_headers(&req_headers);
					headers = req_headers;
				}
				return true;
			}
		}
	}

	// Check if we need to start streaming decompression.
	String content_encoding;
	if (accept_gzip) {
		content_encoding = get_header_value(response_headers, "Content-Encoding").to_lower();
	}
	if (content_encoding == "gzip") {
		decompressor.instantiate();
		decompressor->start_decompression(false, get_download_chunk_size());
	}
	else if (content_encoding == "deflate") {
		decompressor.instantiate();
		decompressor->start_decompression(true, get_download_chunk_size());
	}

	return false;
}

bool HTTPRequest::_update_connection()
{
	switch (client->get_status()) {
	case HTTPClient::STATUS_DISCONNECTED: {
		_defer_done(RESULT_CANT_CONNECT, 0, PackedStringArray(), PackedByteArray());
		return true; // End it, since it's disconnected.
	} break;
	case HTTPClient::STATUS_RESOLVING: {
		client->poll();
		// Must wait.
		return false;
	} break;
	case HTTPClient::STATUS_CANT_RESOLVE: {
		_defer_done(RESULT_CANT_RESOLVE, 0, PackedStringArray(), PackedByteArray());
		return true;

	} break;
	case HTTPClient::STATUS_CONNECTING: {
		client->poll();
		// Must wait.
		return false;
	} break; // Connecting to IP.
	case HTTPClient::STATUS_CANT_CONNECT: {
		_defer_done(RESULT_CANT_CONNECT, 0, PackedStringArray(), PackedByteArray());
		return true;

	} break;
	case HTTPClient::STATUS_CONNECTED: {
		if (request_sent) {
			if (!got_response) {
				// No body.

				bool ret_value;

				if (_handle_response(&ret_value)) {
					return ret_value;
				}

				_defer_done(RESULT_SUCCESS, response_code, response_headers, PackedByteArray());
				return true;
			}
			if (body_len < 0) {
				// Chunked transfer is done.
				download_complete = true;
				_defer_done(RESULT_SUCCESS, response_code, response_headers, body);
				return true;
			}

			_defer_done(RESULT_CHUNKED_BODY_SIZE_MISMATCH, response_code, response_headers,
				PackedByteArray());
			return true;
			// Request might have been done.
		}
		else {
			// Did not request yet, do request.

			int size = request_data.size();
			Error err = client->request(
				method, request_string, headers, size > 0 ? request_data.ptr() : nullptr, size);
			if (err != OK) {
				_defer_done(RESULT_CONNECTION_ERROR, 0, PackedStringArray(), PackedByteArray());
				return true;
			}

			request_sent = true;
			return false;
		}
	} break; // Connected: break requests only accepted here.
	case HTTPClient::STATUS_REQUESTING: {
		// Must wait, still requesting.
		client->poll();
		return false;

	} break; // Request in progress.
	case HTTPClient::STATUS_BODY: {
		if (!got_response) {
			bool ret_value;

			if (_handle_response(&ret_value)) {
				return ret_value;
			}

			if (!client->is_response_chunked() && client->get_response_body_length() == 0) {
				_defer_done(RESULT_SUCCESS, response_code, response_headers, PackedByteArray());
				return true;
			}

			// No body len (-1) if chunked or no content-length header was provided.
			// Change your webserver configuration if you want body len.
			body_len = client->get_response_body_length();

			if (body_size_limit >= 0 && body_len > body_size_limit) {
				_defer_done(RESULT_BODY_SIZE_LIMIT_EXCEEDED, response_code, response_headers,
					PackedByteArray());
				return true;
			}

			if (!download_to_file.is_empty()) {
				if (append_to_download_file &&
					response_code == HTTPClient::RESPONSE_PARTIAL_CONTENT) {
					file = FileAccess::open(download_to_file, FileAccess::READ_WRITE);
					if (file.is_valid()) {
						file->seek_end();
					}
				}
				else {
					file = FileAccess::open(download_to_file, FileAccess::WRITE);
				}
				if (file.is_null()) {
					_defer_done(RESULT_DOWNLOAD_FILE_CANT_OPEN, response_code, response_headers,
						PackedByteArray());
					return true;
				}
			}
		}

		client->poll();
		if (client->get_status() != HTTPClient::STATUS_BODY) {
			return false;
		}

		PackedByteArray chunk;
		if (decompressor.is_null()) {
			// Chunk can be read directly.
			chunk = client->read_response_body_chunk();
			downloaded.add(chunk.size());
		}
		else {
			// Chunk is the result of decompression.
			PackedByteArray compressed = client->read_response_body_chunk();
			downloaded.add(compressed.size());

			int pos = 0;
			int left = compressed.size();
			while (left) {
				int w = 0;
				Error err = decompressor->put_partial_data(compressed.ptr() + pos, left, w);
				if (err == OK) {
					PackedByteArray dc;
					dc.resize(decompressor->get_available_bytes());
					err = decompressor->get_data(dc.ptrw(), dc.size());
					chunk.append_array(dc);
				}
				if (err != OK) {
					_defer_done(RESULT_BODY_DECOMPRESS_FAILED, response_code, response_headers,
						PackedByteArray());
					return true;
				}
				// We need this check here because a "zip bomb" could result in a chunk of few kilos
				// decompressing into gigabytes of data.
				if (body_size_limit >= 0 &&
					final_body_size.get() + chunk.size() > body_size_limit) {
					_defer_done(RESULT_BODY_SIZE_LIMIT_EXCEEDED, response_code, response_headers,
						PackedByteArray());
					return true;
				}
				pos += w;
				left -= w;
			}
		}
		final_body_size.add(chunk.size());

		if (body_size_limit >= 0 && final_body_size.get() > body_size_limit) {
			_defer_done(RESULT_BODY_SIZE_LIMIT_EXCEEDED, response_code, response_headers,
				PackedByteArray());
			return true;
		}

		if (chunk.size()) {
			if (file.is_valid()) {
				const uint8_t* r = chunk.ptr();
				file->store_buffer(r, chunk.size());
				if (file->get_error() != OK) {
					_defer_done(RESULT_DOWNLOAD_FILE_WRITE_ERROR, response_code, response_headers,
						PackedByteArray());
					return true;
				}
			}
			else {
				body.append_array(chunk);
			}
		}

		if (body_len >= 0) {
			if (downloaded.get() == body_len) {
				download_complete = true;
				_defer_done(RESULT_SUCCESS, response_code, response_headers, body);
				return true;
			}
		}
		else if (client->get_status() == HTTPClient::STATUS_DISCONNECTED) {
			// We read till EOF, with no errors. Request is done.
			download_complete = true;
			_defer_done(RESULT_SUCCESS, response_code, response_headers, body);
			return true;
		}

		return false;

	} break; // Request resulted in body: break which must be read.
	case HTTPClient::STATUS_CONNECTION_ERROR: {
		_defer_done(RESULT_CONNECTION_ERROR, 0, PackedStringArray(), PackedByteArray());
		return true;
	} break;
	case HTTPClient::STATUS_TLS_HANDSHAKE_ERROR: {
		_defer_done(RESULT_TLS_HANDSHAKE_ERROR, 0, PackedStringArray(), PackedByteArray());
		return true;
	} break;
	}

	ERR_FAIL_V(false);
}

void HTTPRequest::_notification(int p_what)
{
	switch (p_what) {
	case NOTIFICATION_INTERNAL_PROCESS: {
		if (use_threads.is_set()) {
			return;
		}
		bool done = _update_connection();
		if (done) {
			set_process_internal(false);
		}
	} break;

	case NOTIFICATION_EXIT_TREE: {
		if (requesting) {
			cancel_request();
		}
	} break;
	}
}

void HTTPRequest::set_use_threads(bool p_use)
{
	ERR_FAIL_COND(get_http_client_status() != HTTPClient::STATUS_DISCONNECTED);
#ifdef THREADS_ENABLED
	use_threads.set_to(p_use);
#endif
}

bool HTTPRequest::is_using_threads() const { return use_threads.is_set(); }

void HTTPRequest::set_accept_gzip(bool p_gzip) { accept_gzip = p_gzip; }

bool HTTPRequest::is_accepting_gzip() const { return accept_gzip; }

void HTTPRequest::set_body_size_limit(int p_bytes)
{
	ERR_FAIL_COND(get_http_client_status() != HTTPClient::STATUS_DISCONNECTED);

	body_size_limit = p_bytes;
}

int HTTPRequest::get_body_size_limit() const { return body_size_limit; }

void HTTPRequest::set_download_file(const String& p_file)
{
	ERR_FAIL_COND(get_http_client_status() != HTTPClient::STATUS_DISCONNECTED);

	download_to_file = p_file;
}

String HTTPRequest::get_download_file() const { return download_to_file; }

void HTTPRequest::set_keep_partial_download(bool p_keep) { keep_partial_download = p_keep; }

bool HTTPRequest::is_keeping_partial_download() const { return keep_partial_download; }

void HTTPRequest::set_append_to_download_file(bool p_append) { append_to_download_file = p_append; }

bool HTTPRequest::is_appending_to_download_file() const { return append_to_download_file; }

void HTTPRequest::set_download_chunk_size(int p_chunk_size)
{
	ERR_FAIL_COND(get_http_client_status() != HTTPClient::STATUS_DISCONNECTED);

	client->set_read_chunk_size(p_chunk_size);
}

int HTTPRequest::get_download_chunk_size() const { return client->get_read_chunk_size(); }

HTTPClient::Status HTTPRequest::get_http_client_status() const { return client->get_status(); }

void HTTPRequest::set_max_redirects(int p_max) { max_redirects = p_max; }

int HTTPRequest::get_max_redirects() const { return max_redirects; }

int HTTPRequest::get_downloaded_bytes() const { return downloaded.get(); }

int HTTPRequest::get_body_size() const { return body_len; }

void HTTPRequest::set_http_proxy(const String& p_host, int p_port)
{
	client->set_http_proxy(p_host, p_port);
}

void HTTPRequest::set_https_proxy(const String& p_host, int p_port)
{
	client->set_https_proxy(p_host, p_port);
}

void HTTPRequest::set_timeout(double p_timeout)
{
	ERR_FAIL_COND(p_timeout < 0);
	timeout = p_timeout;
}

double HTTPRequest::get_timeout() { return timeout; }

void HTTPRequest::_timeout()
{
	cancel_request();
	_defer_done(RESULT_TIMEOUT, 0, PackedStringArray(), PackedByteArray());
}

void HTTPRequest::set_tls_options(const Ref<TLSOptions>& p_options)
{
	ERR_FAIL_COND(p_options.is_null() || p_options->is_server());
	tls_options = p_options;
}

void HTTPRequest::_defer_done(int p_status, int p_code, const PackedStringArray& p_headers,
	const PackedByteArray& p_data) {}

#include "core/string/ustring.h"
#include "core/io/ip.h"
#include "servers/display/display_server.h"
#include "servers/display/display_server.h"
#include "servers/display/display_server.h"
#include "servers/display/display_server.h"

#ifdef DEBUG_ENABLED
#endif

#ifdef DEBUG_ENABLED
SafeNumeric<uint64_t> Node::total_node_count{0};
#endif

thread_local Node* Node::current_process_thread_group = nullptr;

void Node::_propagate_physics_interpolation_reset_requested(bool p_requested)
{
	if (is_physics_interpolated()) {
		data.physics_interpolation_reset_requested = p_requested;
	}

	data.blocked++;
	for (KeyValue<String, Node*>& K : data.children) {
		K.value->_propagate_physics_interpolation_reset_requested(p_requested);
	}
	data.blocked--;
}

void Node::move_child(Node* rp_child, int p_index)
{
	ERR_FAIL_COND_MSG(data.inside_tree && !Thread::is_main_thread(),
		"Moving child node positions inside the SceneTree is only allowed from the main thread. "
		"Use call_deferred(\"move_child\",child,index).");

	_update_children_cache();
	// We need to check whether node is internal and move it only in the relevant node range.
	if (rp_child->data.internal_mode == INTERNAL_MODE_FRONT) {
		if (p_index < 0) {
			p_index += data.internal_children_front_count_cache;
		}
		ERR_FAIL_INDEX_MSG(p_index, data.internal_children_front_count_cache,
			vformat("Invalid new child index: %d. Child is internal.", p_index));
		_move_child(rp_child, p_index);
	}
	else if (rp_child->data.internal_mode == INTERNAL_MODE_BACK) {
		if (p_index < 0) {
			p_index += data.internal_children_back_count_cache;
		}
		ERR_FAIL_INDEX_MSG(p_index, data.internal_children_back_count_cache,
			vformat("Invalid new child index: %d. Child is internal.", p_index));
		_move_child(rp_child,
			(int)data.children_cache.size() - data.internal_children_back_count_cache + p_index);
	}
	else {
		if (p_index < 0) {
			p_index += get_child_count(false);
		}
		ERR_FAIL_INDEX_MSG(p_index,
			(int)data.children_cache.size() + 1 - data.internal_children_front_count_cache -
				data.internal_children_back_count_cache,
			vformat("Invalid new child index: %d.", p_index));
		_move_child(rp_child, p_index + data.internal_children_front_count_cache);
	}
}

void Node::_propagate_groups_dirty()
{
	for (const KeyValue<String, GroupData>& E : data.grouped) {
		if (E.value.second) {
			E.value.second->second = true;
		}
	}

	for (KeyValue<String, Node*>& K : data.children) {
		K.value->_propagate_groups_dirty();
	}
}

void Node::add_child_notify(Node* p_child)
{
	// to be used when not wanted
}

void Node::remove_child_notify(Node* p_child)
{
	// to be used when not wanted
}

void Node::move_child_notify(Node* p_child)
{
	// to be used when not wanted
}

void Node::owner_changed_notify() {}

void Node::_physics_interpolated_changed() {}

void Node::set_physics_process(bool p_process)
{
	ERR_THREAD_GUARD
	if (data.physics_process == p_process) {
		return;
	}

	if (!is_inside_tree()) {
		data.physics_process = p_process;
		return;
	}

	if (_is_any_processing()) {
		_remove_from_process_thread_group();
	}

	data.physics_process = p_process;

	if (_is_any_processing()) {
		_add_to_process_thread_group();
	}
}

bool Node::is_physics_processing() const { return data.physics_process; }

void Node::set_physics_process_internal(bool p_process_internal)
{
	ERR_THREAD_GUARD
	if (data.physics_process_internal == p_process_internal) {
		return;
	}

	if (!is_inside_tree()) {
		data.physics_process_internal = p_process_internal;
		return;
	}

	if (_is_any_processing()) {
		_remove_from_process_thread_group();
	}

	data.physics_process_internal = p_process_internal;

	if (_is_any_processing()) {
		_add_to_process_thread_group();
	}
}

bool Node::is_physics_processing_internal() const { return data.physics_process_internal; }

Node::ProcessMode Node::get_process_mode() const { return data.process_mode; }

void Node::set_multiplayer_authority(int p_peer_id, bool p_recursive)
{
	ERR_THREAD_GUARD
	data.multiplayer_authority = p_peer_id;

	if (p_recursive) {
		for (KeyValue<String, Node*>& K : data.children) {
			K.value->set_multiplayer_authority(p_peer_id, true);
		}
	}
}

int Node::get_multiplayer_authority() const { return data.multiplayer_authority; }

bool Node::is_multiplayer_authority() const
{
	ERR_FAIL_COND_V(!is_inside_tree(), false);

	Ref<MultiplayerAPI> api = get_multiplayer();
	return api.is_valid() && (api->get_unique_id() == data.multiplayer_authority);
}

Ref<MultiplayerAPI> Node::get_multiplayer() const
{
	if (!is_inside_tree()) {
		return Ref<MultiplayerAPI>();
	}
	return SceneTree::get_multiplayer(get_path());
}

bool Node::can_process_notification(int p_what) const
{
	switch (p_what) {
	case NOTIFICATION_PHYSICS_PROCESS:
		return data.physics_process;
	case NOTIFICATION_PROCESS:
		return data.process;
	case NOTIFICATION_INTERNAL_PROCESS:
		return data.process_internal;
	case NOTIFICATION_INTERNAL_PHYSICS_PROCESS:
		return data.physics_process_internal;
	}

	return true;
}

bool Node::can_process() const
{
	return is_inside_tree() && !SceneTree::is_suspended() && _can_process(SceneTree::is_paused());
}

bool Node::_can_process(bool p_paused) const
{
	ProcessMode process_mode;

	if (data.process_mode == PROCESS_MODE_INHERIT) {
		if (!data.process_owner) {
			process_mode = PROCESS_MODE_PAUSABLE;
		}
		else {
			process_mode = data.process_owner->data.process_mode;
		}
	}
	else {
		process_mode = data.process_mode;
	}

	// The owner can't be set to inherit, must be a bug.
	ERR_FAIL_COND_V(process_mode == PROCESS_MODE_INHERIT, false);

	if (process_mode == PROCESS_MODE_DISABLED) {
		return false;
	}
	else if (process_mode == PROCESS_MODE_ALWAYS) {
		return true;
	}

	if (p_paused) {
		return process_mode == PROCESS_MODE_WHEN_PAUSED;
	}
	else {
		return process_mode == PROCESS_MODE_PAUSABLE;
	}
}

void Node::set_physics_interpolation_mode(PhysicsInterpolationMode p_mode)
{
	ERR_THREAD_GUARD
	if (data.physics_interpolation_mode == p_mode) {
		return;
	}
	data.physics_interpolation_mode = p_mode;
	if (p_mode == PHYSICS_INTERPOLATION_MODE_OFF) {
		data.physics_interpolated = false;
	} else if (p_mode == PHYSICS_INTERPOLATION_MODE_ON) {
		data.physics_interpolated = true;
	}
	_physics_interpolated_changed();
}

bool Node::is_physics_interpolated_and_enabled() const
{
	return SceneTree::is_fti_enabled() && is_physics_interpolated();
}

void Node::reset_physics_interpolation()
{
	if (SceneTree::is_fti_enabled() && is_inside_tree()) {
		propagate_notification(NOTIFICATION_RESET_PHYSICS_INTERPOLATION);

		// If `reset_physics_interpolation()` is called explicitly by the user
		// (e.g. from scripts) then we prevent deferred auto-resets taking place.
		// The user is trusted to call reset in the right order, and auto-reset
		// will interfere with their control of prev / curr, so should be turned off.
		_propagate_physics_interpolation_reset_requested(false);
	}
}

bool Node::_is_enabled() const
{
	ProcessMode process_mode;

	if (data.process_mode == PROCESS_MODE_INHERIT) {
		if (!data.process_owner) {
			process_mode = PROCESS_MODE_PAUSABLE;
		}
		else {
			process_mode = data.process_owner->data.process_mode;
		}
	}
	else {
		process_mode = data.process_mode;
	}

	return (process_mode != PROCESS_MODE_DISABLED);
}

bool Node::is_enabled() const
{
	ERR_FAIL_COND_V(!is_inside_tree(), false);
	return _is_enabled();
}

double Node::get_physics_process_delta_time() const
{
	if (data.inside_tree) {
		return SceneTree::get_physics_process_time();
	}
	else {
		return 0;
	}
}

double Node::get_process_delta_time() const
{
	if (data.inside_tree) {
		return SceneTree::get_process_time();
	}
	else {
		return 0;
	}
}

void Node::set_process(bool p_process)
{
	ERR_THREAD_GUARD
	if (data.process == p_process) {
		return;
	}

	if (!is_inside_tree()) {
		data.process = p_process;
		return;
	}

	if (_is_any_processing()) {
		_remove_from_process_thread_group();
	}

	data.process = p_process;

	if (_is_any_processing()) {
		_add_to_process_thread_group();
	}
}

bool Node::is_processing() const { return data.process; }

void Node::set_process_internal(bool p_process_internal)
{
	ERR_THREAD_GUARD
	if (data.process_internal == p_process_internal) {
		return;
	}

	if (!is_inside_tree()) {
		data.process_internal = p_process_internal;
		return;
	}

	if (_is_any_processing()) {
		_remove_from_process_thread_group();
	}

	data.process_internal = p_process_internal;

	if (_is_any_processing()) {
		_add_to_process_thread_group();
	}
}

void Node::_add_process_group() { SceneTree::_add_process_group(this); }

void Node::_remove_process_group() { SceneTree::_remove_process_group(this); }

void Node::_remove_from_process_thread_group()
{
	SceneTree::_remove_node_from_process_group(this, data.process_thread_group_owner);
}

void Node::_add_to_process_thread_group()
{
	SceneTree::_add_node_to_process_group(this, data.process_thread_group_owner);
}

void Node::_remove_tree_from_process_thread_group()
{
	if (!is_inside_tree()) {
		return; // May not be initialized yet.
	}

	for (KeyValue<String, Node*>& K : data.children) {
		if (K.value->data.process_thread_group != PROCESS_THREAD_GROUP_INHERIT) {
			continue;
		}

		K.value->_remove_tree_from_process_thread_group();
	}

	if (_is_any_processing()) {
		_remove_from_process_thread_group();
	}
}

void Node::_add_tree_to_process_thread_group(Node* p_owner)
{
	data.process_thread_group_owner = p_owner;
	if (p_owner != nullptr) {
		data.process_group = p_owner->data.process_group;
	}
	else {
		data.process_group = SceneTree::data ? &SceneTree::data->default_process_group : nullptr;
	}

	if (_is_any_processing()) {
		_add_to_process_thread_group();
	}

	for (KeyValue<String, Node*>& K : data.children) {
		if (K.value->data.process_thread_group != PROCESS_THREAD_GROUP_INHERIT) {
			continue;
		}

		K.value->_add_tree_to_process_thread_group(p_owner);
	}
}

bool Node::is_processing_internal() const { return data.process_internal; }

void Node::set_process_thread_group_order(int p_order)
{
	ERR_THREAD_GUARD
	if (data.process_thread_group_order == p_order) {
		return;
	}

	data.process_thread_group_order = p_order;

	// Not yet in the tree (or not a group owner, in whose case this is pointless but harmless);
	// trivial update.
	if (!is_inside_tree() || data.process_thread_group_owner != this) {
		return;
	}

	if (SceneTree::data) {
		SceneTree::data->process_groups_dirty = true;
	}
}

int Node::get_process_thread_group_order() const { return data.process_thread_group_order; }

void Node::set_process_priority(int p_priority)
{
	ERR_THREAD_GUARD
	if (data.process_priority == p_priority) {
		return;
	}
	if (!is_inside_tree()) {
		// Not yet in the tree; trivial update.
		data.process_priority = p_priority;
		return;
	}

	if (_is_any_processing()) {
		_remove_from_process_thread_group();
	}

	data.process_priority = p_priority;

	if (_is_any_processing()) {
		_add_to_process_thread_group();
	}
}

int Node::get_process_priority() const { return data.process_priority; }

void Node::set_physics_process_priority(int p_priority)
{
	ERR_THREAD_GUARD
	if (data.physics_process_priority == p_priority) {
		return;
	}
	if (!is_inside_tree()) {
		// Not yet in the tree; trivial update.
		data.physics_process_priority = p_priority;
		return;
	}

	if (_is_any_processing()) {
		_remove_from_process_thread_group();
	}

	data.physics_process_priority = p_priority;

	if (_is_any_processing()) {
		_add_to_process_thread_group();
	}
}

int Node::get_physics_process_priority() const { return data.physics_process_priority; }

Node::ProcessThreadGroup Node::get_process_thread_group() const
{
	return data.process_thread_group;
}

void Node::set_process_thread_messages(uint32_t p_flags)
{
	ERR_THREAD_GUARD
	if (data.process_thread_messages == p_flags) {
		return;
	}

	data.process_thread_messages = p_flags;
}

uint32_t Node::get_process_thread_messages() const { return data.process_thread_messages; }

bool Node::is_processing_input() const { return data.input; }

bool Node::is_processing_shortcut_input() const { return data.shortcut_input; }

bool Node::is_processing_unhandled_input() const { return data.unhandled_input; }

bool Node::is_processing_unhandled_key_input() const { return data.unhandled_key_input; }

void Node::set_auto_translate_mode(AutoTranslateMode p_mode)
{
	ERR_THREAD_GUARD
	if (data.auto_translate_mode == p_mode) {
		return;
	}

	if (p_mode == AUTO_TRANSLATE_MODE_INHERIT && data.inside_tree && !data.parent) {
		ERR_FAIL_MSG("The root node can't be set to Inherit auto translate mode.");
	}

	data.auto_translate_mode = p_mode;
	data.is_auto_translating = p_mode != AUTO_TRANSLATE_MODE_DISABLED;
	data.is_auto_translate_dirty = true;

	propagate_notification(NOTIFICATION_TRANSLATION_CHANGED);
}

Node::AutoTranslateMode Node::get_auto_translate_mode() const { return data.auto_translate_mode; }

bool Node::can_auto_translate() const
{
	ERR_READ_THREAD_GUARD_V(false);
	if (!data.is_auto_translate_dirty || data.auto_translate_mode != AUTO_TRANSLATE_MODE_INHERIT) {
		return data.is_auto_translating;
	}

	data.is_auto_translate_dirty = false;

	Node* parent = data.parent;
	while (parent) {
		if (parent->data.auto_translate_mode == AUTO_TRANSLATE_MODE_INHERIT) {
			parent = parent->data.parent;
			continue;
		}

		data.is_auto_translating = parent->data.auto_translate_mode == AUTO_TRANSLATE_MODE_ALWAYS;
		break;
	}

	return data.is_auto_translating;
}

void Node::set_translation_domain_inherited()
{
	ERR_THREAD_GUARD

	if (data.is_translation_domain_inherited) {
		return;
	}
	data.is_translation_domain_inherited = true;
	data.is_translation_domain_dirty = true;
	_propagate_translation_domain_dirty();
}

String Node::get_name() const { return data.name; }

void Node::_set_name_nocheck(const String& p_name) { data.name = p_name; }

static SafeRefCount node_hrcr_count;

void Node::queue_free()
{
	if (data.queued_for_deletion) {
		return;
	}
	data.queued_for_deletion = true;
	if (SceneTree::data) {
		SceneTree::data->delete_queue.push_back(this);
	}
}

void Node::init_node_hrcr() { node_hrcr_count.init(1); }

#ifdef TOOLS_ENABLED
String Node::validate_child_name(Node* p_child)
{
	String name = p_child->data.name;
	_generate_serial_child_name(p_child, name);
	return name;
}

String Node::prevalidate_child_name(Node* p_child, String p_name)
{
	_generate_serial_child_name(p_child, p_name);
	return p_name;
}
#endif

// Return s + 1 as if it were an integer
String increase_numeric_string(const String& s)
{
	String res = s;
	bool carry = res.length() > 0;

	for (int i = res.length() - 1; i >= 0; i--) {
		if (!carry) {
			break;
		}
		char32_t n = s[i];
		if (n == '9') { // keep carry as true: 9 + 1
			res[i] = '0';
		}
		else {
			res[i] = s[i] + 1;
			carry = false;
		}
	}

	if (carry) {
		res = "1" + res;
	}

	return res;
}

Node::InternalMode Node::get_internal_mode() const { return data.internal_mode; }

void Node::add_child(Node* rp_child, bool p_force_readable_name, InternalMode p_internal)
{
	ERR_FAIL_COND_MSG(data.inside_tree && !Thread::is_main_thread(),
		"Adding children to a node inside the SceneTree is only allowed from the main thread. Use "
		"call_deferred(\"add_child\",node).");

	ERR_THREAD_GUARD
	ERR_FAIL_COND_MSG(rp_child->data.parent,
		vformat("Can't add child '%s' to '%s', already has a parent '%s'.", rp_child->get_name(),
			get_name(), rp_child->data.parent->get_name())); // Fail if node has a parent
#ifdef DEBUG_ENABLED
	ERR_FAIL_COND_MSG(rp_child->is_ancestor_of(this),
		vformat("Can't add child '%s' to '%s' as it would result in a cyclic dependency since '%s' "
				"is already a parent of '%s'.",
			rp_child->get_name(), get_name(), rp_child->get_name(), get_name()));
#endif
	ERR_FAIL_COND_MSG(data.blocked > 0,
		"Parent node is busy setting up children, `add_child()` failed. Consider "
		"using `add_child.call_deferred(child)` instead.");

	_validate_child_name(rp_child, p_force_readable_name);

#ifdef DEBUG_ENABLED
	if (rp_child->data.owner && !rp_child->data.owner->is_ancestor_of(rp_child)) {
		// Owner of rp_child should be ancestor of rp_child.
		WARN_PRINT(vformat("Adding '%s' as child to '%s' will make owner '%s' inconsistent. "
						   "Consider unsetting the owner beforehand.",
			rp_child->get_name(), get_name(), rp_child->data.owner->get_name()));
	}
#endif // DEBUG_ENABLED

	_add_child_nocheck(rp_child, rp_child->data.name, p_internal);
}

void Node::remove_child(Node* rp_child)
{
	ERR_THREAD_GUARD
	ERR_FAIL_NULL(rp_child);
	ERR_FAIL_COND_MSG(data.blocked > 0, "Parent node is busy setting up/removing children.");
	ERR_FAIL_COND_MSG(rp_child->data.parent != this,
		vformat("Cannot remove child '%s' from '%s' because it is not a child of this node.",
			rp_child->get_name(), get_name()));

	data.blocked++;
	if (data.inside_tree) {
		rp_child->_set_tree(false);
	}
	remove_child_notify(rp_child);
	data.children.erase(rp_child->data.name);
	rp_child->data.parent = nullptr;
	rp_child->data.index = -1;
	data.children_cache_dirty = true;
	data.blocked--;

	if (data.inside_tree) {
		rp_child->_propagate_after_exit_tree();
	} else {
		rp_child->notification(NOTIFICATION_UNPARENTED);
	}
	notification(NOTIFICATION_CHILD_ORDER_CHANGED);
}

void Node::add_sibling(Node* rp_sibling, bool p_force_readable_name)
{
	ERR_FAIL_COND_MSG(data.inside_tree && !Thread::is_main_thread(),
		"Adding a sibling to a node inside the SceneTree is only allowed from the main thread. Use "
		"call_deferred(\"add_sibling\",node).");
	data.parent->add_child(rp_sibling, p_force_readable_name, data.internal_mode);
	data.parent->_update_children_cache();
	data.parent->_move_child(rp_sibling, get_index() + 1);
}

void Node::_update_children_cache_impl() const
{
	// Assign children
	data.children_cache.resize(data.children.size());
	int idx = 0;
	for (const KeyValue<String, Node*>& K : data.children) {
		data.children_cache[idx] = K.value;
		idx++;
	}
	// Sort them
	auto idx_cmp = [](const Node* p_left, const Node* p_right) {
		constexpr uint32_t order[3] = {1, 0, 2};
		uint32_t order_left = order[p_left->data.internal_mode];
		uint32_t order_right = order[p_right->data.internal_mode];
		return order_left == order_right ? (p_left->data.index < p_right->data.index) : (order_left < order_right);
	};
	data.children_cache.sort_custom<decltype(idx_cmp)>(idx_cmp);
	// Update indices
	data.external_children_count_cache = 0;
	data.internal_children_back_count_cache = 0;
	data.internal_children_front_count_cache = 0;

	for (uint32_t i = 0; i < data.children_cache.size(); i++) {
		switch (data.children_cache[i]->data.internal_mode) {
		case INTERNAL_MODE_DISABLED: {
			data.children_cache[i]->data.index = data.external_children_count_cache++;
		} break;
		case INTERNAL_MODE_FRONT: {
			data.children_cache[i]->data.index = data.internal_children_front_count_cache++;
		} break;
		case INTERNAL_MODE_BACK: {
			data.children_cache[i]->data.index = data.internal_children_back_count_cache++;
		} break;
		}
	}
	data.children_cache_dirty = false;
}

template <bool p_include_internal> Span<Node*> Node::iterate_children() const
{
	_update_children_cache();
	const uint32_t size = data.children_cache.size();
	Node** ptr = data.children_cache.ptr();

	if constexpr (p_include_internal) {
		return Span<Node*>(ptr, size);
	}
	else {
		return Span<Node*>(ptr + data.internal_children_front_count_cache,
			size - data.internal_children_front_count_cache - data.internal_children_back_count_cache);
	}
}

template Span<Node*> Node::iterate_children<true>() const;
template Span<Node*> Node::iterate_children<false>() const;

int Node::get_child_count(bool p_include_internal) const
{
	ERR_THREAD_GUARD_V(0);
	if (p_include_internal) {
		return data.children.size();
	}

	_update_children_cache();
	return data.children_cache.size() - data.internal_children_front_count_cache -
		   data.internal_children_back_count_cache;
}

Node* Node::get_child(int p_index, bool p_include_internal) const
{
	ERR_THREAD_GUARD_V(nullptr);
	_update_children_cache();

	if (p_include_internal) {
		if (p_index < 0) {
			p_index += data.children_cache.size();
		}
		ERR_FAIL_INDEX_V(p_index, (int)data.children_cache.size(), nullptr);
		return data.children_cache[p_index];
	}
	else {
		if (p_index < 0) {
			p_index += (int)data.children_cache.size() - data.internal_children_front_count_cache -
					   data.internal_children_back_count_cache;
		}
		ERR_FAIL_INDEX_V(p_index,
			(int)data.children_cache.size() - data.internal_children_front_count_cache -
				data.internal_children_back_count_cache,
			nullptr);
		p_index += data.internal_children_front_count_cache;
		return data.children_cache[p_index];
	}
}

Vector<Node*> Node::get_children(bool p_include_internal) const
{
	ERR_THREAD_GUARD_V(Vector<Node*>());
	_update_children_cache();

	Vector<Node*> children;

	if (p_include_internal) {
		children.resize(data.children_cache.size());
		Vector<Node*>::Iterator itr = children.begin();
		for (Node* child : data.children_cache) {
			*itr = child;
			++itr;
		}
	}
	else {
		const int size = data.children_cache.size() - data.internal_children_back_count_cache;
		children.resize(size - data.internal_children_front_count_cache);

		Vector<Node*>::Iterator itr = children.begin();
		for (int i = data.internal_children_front_count_cache; i < size; i++) {
			*itr = data.children_cache[i];
			++itr;
		}
	}

	return children;
}

Node* Node::_get_child_by_name(const String& p_name) const
{
	const Node* const* node = data.children.getptr(p_name);
	if (node) {
		return const_cast<Node*>(*node);
	}
	else {
		return nullptr;
	}
}

Node* Node::get_node_or_null(const NodePath& p_path) const
{
	ERR_THREAD_GUARD_V(nullptr);
	if (p_path.is_empty()) {
		return nullptr;
	}

	ERR_FAIL_COND_V_MSG(!data.inside_tree && p_path.is_absolute(), nullptr,
		"Can't use get_node() with absolute paths from outside the active scene tree.");

	Node* current = nullptr;
	Node* root = nullptr;

	if (!p_path.is_absolute()) {
		current = const_cast<Node*>(this); // start from this
	}
	else {
		root = const_cast<Node*>(this);
		while (root->data.parent) {
			root = root->data.parent; // start from root
		}
	}

	for (int i = 0; i < p_path.get_name_count(); i++) {
		String name = p_path.get_name(i);
		Node* next = nullptr;

		if (name == SNAME(".")) {
			next = current;

		}
		else if (name == SNAME("..")) {
			if (current == nullptr || !current->data.parent) {
				return nullptr;
			}

			next = current->data.parent;
		}
		else if (current == nullptr) {
			if (name == root->get_name()) {
				next = root;
			}

		}
		else if (name.is_node_unique_name()) {
			Node** unique = current->data.owned_unique_nodes.getptr(name);
			if (!unique && current->data.owner) {
				unique = current->data.owner->data.owned_unique_nodes.getptr(name);
			}
			if (!unique) {
				return nullptr;
			}
			next = *unique;
		}
		else {
			next = nullptr;
			const Node* const* node = current->data.children.getptr(name);
			if (node) {
				next = const_cast<Node*>(*node);
			}
			else {
				return nullptr;
			}
		}
		current = next;
	}

	return current;
}

Node* Node::get_node(const NodePath& p_path) const
{
	Node* node = get_node_or_null(p_path);

	if (unlikely(!node)) {
		const String desc = "";
		if (p_path.is_absolute()) {
			ERR_FAIL_V_MSG(
				nullptr, vformat(R"(Node not found: "%s" (absolute path attempted from "%s").)",
							 p_path, desc));
		}
		else {
			ERR_FAIL_V_MSG(
				nullptr, vformat(R"(Node not found: "%s" (relative to "%s").)", p_path, desc));
		}
	}

	return node;
}

bool Node::has_node(const NodePath& p_path) const { return get_node_or_null(p_path) != nullptr; }

// Finds the first child node (in tree order) whose name matches the given pattern.
// Can be recursive or not, and limited to owned nodes.
Node* Node::find_child(const String& p_pattern, bool p_recursive, bool p_owned) const
{
	ERR_THREAD_GUARD_V(nullptr);
	ERR_FAIL_COND_V(p_pattern.is_empty(), nullptr);
	_update_children_cache();
	Node* const* cptr = data.children_cache.ptr();
	int ccount = data.children_cache.size();
	for (int i = 0; i < ccount; i++) {
		if (p_owned && !cptr[i]->data.owner) {
			continue;
		}
		if (cptr[i]->data.name.match(p_pattern)) {
			return cptr[i];
		}

		if (!p_recursive) {
			continue;
		}

		Node* ret = cptr[i]->find_child(p_pattern, true, p_owned);
		if (ret) {
			return ret;
		}
	}
	return nullptr;
}

void Node::reparent(Node* rp_parent, bool p_keep_global_transform)
{
	ERR_THREAD_GUARD
	ERR_FAIL_NULL_MSG(data.parent, "Node needs a parent to be reparented.");
	ERR_FAIL_COND_MSG(
		rp_parent == this, vformat("Can't reparent '%s' to itself.", rp_parent->get_name()));

	if (rp_parent == data.parent) {
		return;
	}

	bool preserve_owner =
		data.owner && (data.owner == rp_parent || data.owner->is_ancestor_of(rp_parent));
	Node* owner_temp = data.owner;
	LocalVector<Node*> common_parents;

	// If the new parent is related to the owner, find all children of the reparented node who have
	// the same owner so that we can reassign them.
	if (preserve_owner) {
		LocalVector<Node*> to_visit;

		to_visit.push_back(this);
		common_parents.push_back(this);

		while (to_visit.size() > 0) {
			Node* check = to_visit[to_visit.size() - 1];
			to_visit.resize(to_visit.size() - 1);

			for (int i = 0; i < check->get_child_count(false); i++) {
				Node* child = check->get_child(i, false);
				to_visit.push_back(child);
				if (child->data.owner == owner_temp) {
					common_parents.push_back(child);
				}
			}
		}
	}

	data.parent->remove_child(this);
	rp_parent->add_child(this);
	// Reassign the old owner to those found nodes.
	if (preserve_owner) {
		for (Node* E : common_parents) {
			E->set_owner(owner_temp);
		}
	}
}

Node* Node::get_parent() const { return data.parent; }

Node* Node::find_parent(const String& p_pattern) const
{
	ERR_THREAD_GUARD_V(nullptr);
	Node* p = data.parent;
	while (p) {
		if (p->data.name.match(p_pattern)) {
			return p;
		}
		p = p->data.parent;
	}

	return nullptr;
}

void Node::set_unique_scene_id(int32_t p_unique_id) { data.unique_scene_id = p_unique_id; }

int32_t Node::get_unique_scene_id() const { return data.unique_scene_id; }

Window* Node::get_window() const
{
	ERR_THREAD_GUARD_V(nullptr);
	Viewport* vp = get_viewport();
	if (vp) {
		return vp->get_base_window();
	}
	return nullptr;
}

Window* Node::get_non_popup_window() const
{
	Window* w = get_window();
	while (w && w->is_popup()) {
		w = w->get_parent_visible_window();
	}
	return w;
}

Window* Node::get_last_exclusive_window() const
{
	Window* w = get_window();
	while (w && w->get_exclusive_child()) {
		w = w->get_exclusive_child();
	}

	return w;
}

bool Node::is_ancestor_of(const Node* rp_node) const
{
	const Node* n = rp_node;

	if (is_inside_tree() && rp_node->data.inside_tree) {
		const int depth = data.depth;
		while (n->data.depth > depth) {
			n = n->data.parent;
		}
		return n == this;
	}

	n = rp_node->data.parent;
	while (n) {
		if (n == this) {
			return true;
		}
		n = n->data.parent;
	}

	return false;
}

bool Node::is_greater_than(const Node* rp_node) const
{
	// parent->get_child(1) > parent->get_child(0) > parent

	ERR_FAIL_COND_V(!data.inside_tree, false);
	ERR_FAIL_COND_V(data.depth < 0, false);

	_update_children_cache();

	bool this_is_deeper = this->data.depth > rp_node->data.depth;

	const Node* deep = this;
	const Node* shallow = rp_node;
	if (!this_is_deeper) {
		deep = rp_node;
		shallow = this;
	}

	while (deep->data.depth > shallow->data.depth) {
		deep = deep->data.parent;
	}

	if (deep == shallow) { // Shallow is ancestor of deep.
		return this_is_deeper;
	}

	while (deep->data.parent != shallow->data.parent) {
		deep = deep->data.parent;
		shallow = shallow->data.parent;
	}

	return (deep->get_index() > shallow->get_index()) == this_is_deeper;
}

void Node::get_owned_by(Node* p_by, List<Node*>* p_owned)
{
	if (data.owner == p_by) {
		p_owned->push_back(this);
	}

	for (KeyValue<String, Node*>& K : data.children) {
		K.value->get_owned_by(p_by, p_owned);
	}
}

void Node::_set_owner_nocheck(Node* p_owner)
{
	if (data.owner == p_owner) {
		return;
	}

	ERR_FAIL_COND(data.owner);
	data.owner = p_owner;
	data.owner->data.owned.push_back(this);
	data.OW = data.owner->data.owned.back();

	owner_changed_notify();
}

void Node::_release_unique_name_in_owner()
{
	ERR_FAIL_NULL(data.owner); // Safety check.
	String key = String(UNIQUE_NODE_PREFIX + data.name);
	Node** which = data.owner->data.owned_unique_nodes.getptr(key);
	if (which == nullptr || *which != this) {
		return; // Ignore.
	}
	data.owner->data.owned_unique_nodes.erase(key);
}

void Node::_acquire_unique_name_in_owner()
{
	ERR_FAIL_NULL(data.owner); // Safety check.
	String key = String(UNIQUE_NODE_PREFIX + data.name);
	Node** which = data.owner->data.owned_unique_nodes.getptr(key);
	if (which != nullptr && *which != this) {
		String which_path =
			String(is_inside_tree() ? (*which)->get_path() : data.owner->get_path_to(*which));
		WARN_PRINT(
			vformat("Setting node name '%s' to be unique within scene for '%s', but it's already "
					"claimed by '%s'.\n'%s' is no longer set as having a unique name.",
				get_name(), is_inside_tree() ? get_path() : data.owner->get_path_to(this),
				which_path, which_path));
		data.unique_name_in_owner = false;
		return;
	}
	data.owner->data.owned_unique_nodes[key] = this;
}

bool Node::is_unique_name_in_owner() const { return data.unique_name_in_owner; }

void Node::set_owner(Node* p_owner)
{
	ERR_MAIN_THREAD_GUARD
	if (data.owner) {
		_clean_up_owner();
	}

	ERR_FAIL_COND(p_owner == this);

	if (!p_owner) {
		return;
	}

	bool owner_valid = p_owner->is_ancestor_of(this);

	ERR_FAIL_COND_MSG(!owner_valid, "Invalid owner. Owner must be an ancestor in the tree.");

	_set_owner_nocheck(p_owner);

	if (data.unique_name_in_owner) {
		_acquire_unique_name_in_owner();
	}

	_emit_editor_state_changed();
}

Node* Node::get_owner() const { return data.owner; }

void Node::_clean_up_owner()
{
	ERR_FAIL_NULL(data.owner); // Safety check.

	if (data.unique_name_in_owner) {
		_release_unique_name_in_owner();
	}
	data.owner->data.owned.erase(data.OW);
	data.owner = nullptr;
	data.OW = nullptr;
}

Node* Node::find_common_parent_with(const Node* p_node) const
{
	if (this == p_node) {
		return const_cast<Node*>(p_node);
	}

	HashSet<const Node*> visited;

	const Node* n = this;

	while (n) {
		visited.insert(n);
		n = n->data.parent;
	}

	const Node* common_parent = p_node;

	while (common_parent) {
		if (visited.has(common_parent)) {
			break;
		}
		common_parent = common_parent->data.parent;
	}

	if (!common_parent) {
		return nullptr;
	}

	return const_cast<Node*>(common_parent);
}

NodePath Node::get_path_to(const Node* rp_node, bool p_use_unique_path) const
{
	if (this == rp_node) {
		return NodePath(".");
	}

	HashSet<const Node*> visited;

	const Node* n = this;

	while (n) {
		visited.insert(n);
		n = n->data.parent;
	}

	const Node* common_parent = rp_node;

	while (common_parent) {
		if (visited.has(common_parent)) {
			break;
		}
		common_parent = common_parent->data.parent;
	}

	ERR_FAIL_NULL_V_MSG(common_parent, NodePath(),
		vformat("No path can be resolved between the nodes and as they share no common ancestor."));

	visited.clear();

	Vector<String> path;
	String up = String("..");

	if (p_use_unique_path) {
		n = rp_node;

		bool is_detected = false;
		while (n != common_parent) {
			if (n->is_unique_name_in_owner() && n->get_owner() == get_owner()) {
				path.push_back(UNIQUE_NODE_PREFIX + String(n->get_name()));
				is_detected = true;
				break;
			}
			path.push_back(n->get_name());
			n = n->data.parent;
		}

		if (!is_detected) {
			n = this;

			String detected_name;
			int up_count = 0;
			while (n != common_parent) {
				if (n->is_unique_name_in_owner() && n->get_owner() == get_owner()) {
					detected_name = n->get_name();
					up_count = 0;
				}
				up_count++;
				n = n->data.parent;
			}

			for (int i = 0; i < up_count; i++) {
				path.push_back(up);
			}

			if (!detected_name.is_empty()) {
				path.push_back(UNIQUE_NODE_PREFIX + detected_name);
			}
		}
	}
	else {
		n = rp_node;

		while (n != common_parent) {
			path.push_back(n->get_name());
			n = n->data.parent;
		}

		n = this;

		while (n != common_parent) {
			path.push_back(up);
			n = n->data.parent;
		}
	}

	path.reverse();

	return NodePath(path, false);
}

NodePath Node::get_path() const
{
	ERR_FAIL_COND_V_MSG(
		!is_inside_tree(), NodePath(), "Cannot get path of node as it is not in a scene tree.");

	if (data.path_cache) {
		return *data.path_cache;
	}

	const Node* n = this;

	Vector<String> path;
	path.resize(data.depth);

	String* ptrw = path.ptrw();
	while (n) {
		ptrw[n->data.depth - 1] = n->get_name();
		n = n->data.parent;
	}

	data.path_cache = memnew(NodePath(path, true));

	return *data.path_cache;
}

bool Node::is_in_group(const String& p_identifier) const
{
	ERR_THREAD_GUARD_V(false);
	return data.grouped.has(p_identifier);
}

void Node::add_to_group(const String& p_identifier, bool p_persistent)
{
	ERR_THREAD_GUARD
	ERR_FAIL_COND_MSG(p_identifier.is_empty(),
		vformat("Cannot add node '%s' to a group with an empty name.", get_name()));

	if (data.grouped.has(p_identifier)) {
		return;
	}

	data.grouped[p_identifier] = GroupData(
		p_persistent, data.inside_tree ? SceneTree::add_to_group(p_identifier, this) : nullptr);
	if (p_persistent) {
		_emit_editor_state_changed();
	}
}

void Node::remove_from_group(const String& p_identifier)
{
	ERR_THREAD_GUARD
	HashMap<String, GroupData>::Iterator E = data.grouped.find(p_identifier);

	if (!E) {
		return;
	}

#ifdef TOOLS_ENABLED
	bool persistent = E->value.first;
#endif

	if (data.inside_tree) {
		SceneTree::remove_from_group(E->key, this);
	}

	data.grouped.remove(E);

#ifdef TOOLS_ENABLED
	if (persistent) {
		_emit_editor_state_changed();
	}
#endif
}

void Node::get_groups(List<GroupInfo>* p_groups) const
{
	ERR_THREAD_GUARD
	for (const KeyValue<String, GroupData>& E : data.grouped) {
		p_groups->push_back(GroupInfo(E.key, E.value.first));
	}
}

int Node::get_persistent_group_count() const
{
	ERR_THREAD_GUARD_V(0);
	int count = 0;

	for (const KeyValue<String, GroupData>& E : data.grouped) {
		if (E.value.first) {
			count += 1;
		}
	}

	return count;
}

String Node::_get_tree_string_pretty(const String& p_prefix, bool p_last)
{
	String new_prefix = p_last ? String::utf8(" ┖╴") : String::utf8(" ┠╴");
	_update_children_cache();
	String return_tree = p_prefix + new_prefix + String(get_name()) + "\n";
	for (uint32_t i = 0; i < data.children_cache.size(); i++) {
		new_prefix = p_last ? String::utf8("   ") : String::utf8(" ┃ ");
		return_tree += data.children_cache[i]->_get_tree_string_pretty(
			p_prefix + new_prefix, i == data.children_cache.size() - 1);
	}
	return return_tree;
}

String Node::get_tree_string_pretty() { return _get_tree_string_pretty("", true); }

String Node::_get_tree_string(const Node* p_node)
{
	_update_children_cache();
	String return_tree = String(p_node->get_path_to(this)) + "\n";
	for (uint32_t i = 0; i < data.children_cache.size(); i++) {
		return_tree += data.children_cache[i]->_get_tree_string(p_node);
	}
	return return_tree;
}

String Node::get_tree_string() { return _get_tree_string(this); }

void Node::_propagate_replace_owner(Node* p_owner, Node* p_by_owner)
{
	if (get_owner() == p_owner) {
		set_owner(p_by_owner);
	}

	data.blocked++;
	for (KeyValue<String, Node*>& K : data.children) {
		K.value->_propagate_replace_owner(p_owner, p_by_owner);
	}
	data.blocked--;
}

Tween* Node::create_tween()
{
	ERR_THREAD_GUARD_V(Ref<Tween>().ptr());

	ERR_FAIL_COND_V_MSG(!SceneTree::is_initialized(), Ref<Tween>().ptr(),
		"No available SceneTree to create the Tween.");

	Ref<Tween> tween = SceneTree::create_tween();
	tween->bind_node(this);
	return tween.ptr();
}

void Node::set_scene_file_path(const String& p_scene_file_path)
{
	ERR_THREAD_GUARD
	data.scene_file_path = p_scene_file_path;
	_emit_editor_state_changed();
}

String Node::get_scene_file_path() const { return data.scene_file_path; }

String Node::get_editor_description() const { return data.editor_description; }

void Node::set_editable_instance(Node* rp_node, bool p_editable)
{
	ERR_THREAD_GUARD
	ERR_FAIL_COND(!is_ancestor_of(rp_node));
	if (!p_editable) {
		rp_node->data.editable_instance = false;
		// Avoid this flag being needlessly saved;
		// also give more visual feedback if editable children are re-enabled
		set_display_folded(false);
	}
	else {
		rp_node->data.editable_instance = true;
	}

	rp_node->_emit_editor_state_changed();
}

bool Node::is_editable_instance(const Node* p_node) const
{
	if (!p_node) {
		return false; // Easier, null is never editable. :)
	}
	ERR_FAIL_COND_V(!is_ancestor_of(p_node), false);
	return p_node->data.editable_instance;
}

Node* Node::get_deepest_editable_node(Node* p_start_node) const
{
	ERR_THREAD_GUARD_V(nullptr);
	ERR_FAIL_NULL_V(p_start_node, nullptr);
	ERR_FAIL_COND_V(!is_ancestor_of(p_start_node), p_start_node);

	const Node* iterated_item = p_start_node;
	Node* node = p_start_node;

	while (iterated_item->get_owner() && iterated_item->get_owner() != this) {
		if (!is_editable_instance(iterated_item->get_owner())) {
			node = iterated_item->get_owner();
		}

		iterated_item = iterated_item->get_owner();
	}

	return node;
}

#ifdef TOOLS_ENABLED

String Node::get_property_store_alias(const String& p_property) const { return p_property; }

bool Node::is_part_of_edited_scene() const
{
	Node* edited_root = SceneTree::get_edited_scene_root();
	return Engine::is_editor_hint() && is_inside_tree() && edited_root &&
		   edited_root->get_parent() && // Defend against edge cases when creating new scenes and
										// they are not fully added to the tree yet.
		   edited_root->get_parent()->is_ancestor_of(this);
}
#endif

void Node::set_scene_instance_state(const Ref<SceneState>& p_state)
{
	ERR_THREAD_GUARD
	data.instance_state = p_state;
}

Ref<SceneState> Node::get_scene_instance_state() const { return data.instance_state; }

void Node::set_scene_inherited_state(const Ref<SceneState>& p_state)
{
	ERR_THREAD_GUARD
	data.inherited_state = p_state;
	_emit_editor_state_changed();
}

Ref<SceneState> Node::get_scene_inherited_state() const { return data.inherited_state; }

void Node::set_scene_instance_load_placeholder(bool p_enable) { data.use_placeholder = p_enable; }

bool Node::get_scene_instance_load_placeholder() const { return data.use_placeholder; }

Node* Node::duplicate(int p_flags) const
{
	ERR_THREAD_GUARD_V(nullptr);
	Node* dupe = _duplicate(p_flags);

	ERR_FAIL_NULL_V_MSG(dupe, nullptr, "Failed to duplicate node.");

	if (p_flags & DUPLICATE_SCRIPTS) {
		_duplicate_scripts(this, dupe);
	}

	_duplicate_properties(this, this, dupe, p_flags);

	if (p_flags & DUPLICATE_SIGNALS) {
		_duplicate_signals(this, dupe);
	}

	return dupe;
}

#ifdef TOOLS_ENABLED
Node* Node::duplicate_from_editor(HashMap<const Node*, Node*>& r_duplimap) const
{
	HashMap<Node*, HashMap<Ref<Resource>, Ref<Resource>>> tmp;
	return duplicate_from_editor(r_duplimap, nullptr, tmp);
}

Node* Node::duplicate_from_editor(HashMap<const Node*, Node*>& r_duplimap, Node* p_scene_root,
	HashMap<Node*, HashMap<Ref<Resource>, Ref<Resource>>>& p_resource_remap) const
{
	int flags = DUPLICATE_SIGNALS | DUPLICATE_GROUPS | DUPLICATE_SCRIPTS |
				DUPLICATE_USE_INSTANTIATION | DUPLICATE_FROM_EDITOR;
	Node* dupe = _duplicate(flags, &r_duplimap);

	ERR_FAIL_NULL_V_MSG(dupe, nullptr, "Failed to duplicate node.");

	if (flags & DUPLICATE_SCRIPTS) {
		_duplicate_scripts(this, dupe);
	}

	_duplicate_properties(this, this, dupe, flags);

	// This is used by SceneTreeDock's paste functionality. When pasting to foreign scene, resources
	// are duplicated.
	if (p_scene_root) {
		remap_node_resources(dupe, p_scene_root, p_resource_remap);
	}

	// Duplication of signals must happen after all the node descendants have been copied,
	// because re-targeting of connections from some descendant to another is not possible
	// if the emitter node comes later in tree order than the receiver
	_duplicate_signals(this, dupe);

	return dupe;
}

#endif

static void find_owned_by(Node* p_by, Node* p_node, List<Node*>* p_owned)
{
	if (p_node->get_owner() == p_by) {
		p_owned->push_back(p_node);
	}

	for (int i = 0; i < p_node->get_child_count(); i++) {
		find_owned_by(p_by, p_node->get_child(i), p_owned);
	}
}

bool Node::has_node_and_resource(const NodePath& p_path) const
{
	ERR_THREAD_GUARD_V(false);
	if (!has_node(p_path)) {
		return false;
	}
	Ref<Resource> res;
	Vector<String> leftover_path;
	Node* node = get_node_and_resource(p_path, res, leftover_path, false);

	return node;
}

void Node::_set_tree(bool p_in_tree)
{
	bool tree_changed_a = false;
	bool tree_changed_b = false;

	if (data.inside_tree) {
		_propagate_exit_tree();
		tree_changed_a = true;
	}

	if (p_in_tree) {
		_propagate_enter_tree();
		if (!data.parent || data.parent->data.ready_notified) { // No parent (root) or parent ready
			_propagate_ready(); // reverse_notification(NOTIFICATION_READY);
		}
		tree_changed_b = true;
	}

	if (tree_changed_a && SceneTree::is_initialized()) {
		SceneTree::tree_changed();
	}
	if (tree_changed_b && SceneTree::is_initialized()) {
		SceneTree::tree_changed();
	}
}

#ifdef TOOLS_ENABLED
static void _add_nodes_to_options(const Node* p_base, const Node* p_node, List<String>* r_options)
{
	if (p_node != p_base && !p_node->get_owner()) {
		return;
	}
	if (p_node->is_unique_name_in_owner() && p_node->get_owner() == p_base) {
		String n = "%" + p_node->get_name();
		r_options->push_back(n.quote());
	}
	String n = String(p_base->get_path_to(p_node));
	r_options->push_back(n.quote());
	for (int i = 0; i < p_node->get_child_count(); i++) {
		_add_nodes_to_options(p_base, p_node->get_child(i), r_options);
	}
}

#endif

PackedStringArray Node::get_configuration_warnings() const
{
	ERR_THREAD_GUARD_V(PackedStringArray());
	PackedStringArray ret;
	return ret;
}

void Node::update_configuration_warnings() {}

void Node::set_display_folded(bool p_folded)
{
	ERR_THREAD_GUARD
	data.display_folded = p_folded;
}

bool Node::is_displayed_folded() const { return data.display_folded; }

bool Node::is_ready() const { return !data.ready_first; }

void Node::request_ready()
{
	ERR_THREAD_GUARD
	data.ready_first = true;
}

void Node::_call_input(const InputEvent& p_event)
{
	if (!is_inside_tree() || !get_viewport() || get_viewport()->is_input_handled()) {
		return;
	}
	input(p_event);
	if (data.input_callback && get_viewport() && !get_viewport()->is_input_handled()) {
		data.input_callback(this, p_event, data.user_data);
	}
}

void Node::_call_unhandled_input(const InputEvent& p_event)
{
	if (!is_inside_tree() || !get_viewport() || get_viewport()->is_input_handled()) {
		return;
	}
	unhandled_input(p_event);
}

String Node::_to_string() { return String(); }

void Node::_call_unhandled_key_input(const InputEvent& p_event)
{
	if (!is_inside_tree() || !get_viewport() || get_viewport()->is_input_handled()) {
		return;
	}
	unhandled_key_input(p_event);
}

void Node::_call_shortcut_input(const InputEvent& p_event)
{
	if (!is_inside_tree() || !get_viewport() || get_viewport()->is_input_handled()) {
		return;
	}
	shortcut_input(p_event);
}

void Node::input(const InputEvent& p_event) { (void)p_event; }

void Node::shortcut_input(const InputEvent& p_event) { (void)p_event; }

void Node::unhandled_input(const InputEvent& p_event) { (void)p_event; }

void Node::unhandled_key_input(const InputEvent& p_key_event) { (void)p_key_event; }

RID Node::get_focused_accessibility_element() const { return get_accessibility_element(); }

Transform2D Node::get_accessibility_transform() const
{
	if (is_inside_tree() && data.parent) {
		return data.parent->get_accessibility_transform();
	}
	else {
		return Transform2D();
	}
}

void Node::queue_accessibility_update()
{
	if (is_inside_tree() && !is_part_of_edited_scene()) {
		SceneTree::_accessibility_notify_change(this);
	}
}

RID Node::get_accessibility_element() const
{
	if (is_part_of_edited_scene()) {
		return RID();
	}
	if (unlikely(data.accessibility_element.is_null())) {
		Window* w = get_non_popup_window();
		if (w && w->get_window_id() != DisplayServerEnums::INVALID_WINDOW_ID &&
			get_window()->is_visible()) {
			data.accessibility_element = AccessibilityServer::create_element(
				w->get_window_id(), AccessibilityServerEnums::ROLE_CONTAINER);
		}
	}
	return data.accessibility_element;
}

static HashMap<const Node*, Pair<double, Size2>> _node_vscn_extra;

void Node::set_custom_draw_size(const Size2& p_size)
{
	Pair<double, Size2>* entry = _node_vscn_extra.getptr(this);
	if (entry) {
		entry->second = p_size;
	} else {
		_node_vscn_extra.insert(this, Pair<double, Size2>(0.0, p_size));
	}
}

Size2 Node::get_custom_draw_size() const
{
	const Pair<double, Size2>* entry = _node_vscn_extra.getptr(this);
	return entry ? entry->second : Size2();
}

Node::~Node()
{
	_node_vscn_extra.erase(this);
	if (SceneTree::data) {
		if (data.queued_for_deletion) {
			SceneTree::data->delete_queue.erase(this);
		}
		SceneTree::node_removed(this);
	}
	if (data.owner) {
		_clean_up_owner();
	}
	while (data.owned.size()) {
		data.owned.front()->get()->_clean_up_owner();
	}
	if (data.parent) {
		data.parent->remove_child(this);
	}
	while (data.children.size()) {
		Node* child = data.children.begin()->value;
		remove_child(child);
		memdelete(child);
	}
	if (data.path_cache) {
		memdelete(data.path_cache);
		data.path_cache = nullptr;
	}
	data.grouped.clear();
	data.owned.clear();
	data.children.clear();
	data.children_cache.clear();

	ERR_FAIL_COND(data.parent);
	ERR_FAIL_COND(data.children_cache.size());

#ifdef DEBUG_ENABLED
	total_node_count.decrement();
#endif
}

Node::Node()
{
	// Initialize scalar and pointer fields
	data.name = String();
	data.parent = nullptr;
	data.owner = nullptr;
	data.inside_tree = false;
	data.viewport = nullptr;
	data.depth = -1;
	data.index = -1;
	data.blocked = 0;
	data.internal_mode = INTERNAL_MODE_DISABLED;
	data.unique_name_in_owner = false;
	data.instance_state = Ref<SceneState>();
	data.inherited_state = Ref<SceneState>();

	data.children_cache_dirty = true;
	data.internal_children_front_count_cache = 0;
	data.internal_children_back_count_cache = 0;
	data.external_children_count_cache = 0;

	data.process_owner = nullptr;
	data.process_group = nullptr;
	data.process_thread_group_order = 0;
	data.process_thread_messages = 0;
	data.process_thread_group = PROCESS_THREAD_GROUP_INHERIT;
	data.multiplayer_authority = 1;

#ifdef DEBUG_ENABLED
	total_node_count.increment();
#endif
}

String Node::get_description(bool p_show_not_in_tree) const { return String(); }

void Node::set_name(const String& p_name) { data.name = p_name; }

void Node::_emit_editor_state_changed() {}

void Node::_move_child(Node* p_child, int p_index, bool p_ignore_end)
{
	ERR_FAIL_NULL(p_child);
	ERR_FAIL_COND(p_child->data.parent != this);
	_update_children_cache();
	int count = 0;
	switch (p_child->data.internal_mode) {
	case INTERNAL_MODE_FRONT:
		count = data.internal_children_front_count_cache;
		break;
	case INTERNAL_MODE_DISABLED:
		count = data.external_children_count_cache;
		break;
	case INTERNAL_MODE_BACK:
		count = data.internal_children_back_count_cache;
		break;
	}
	if (p_index < 0) {
		p_index += count + (p_ignore_end ? 1 : 0);
	}
	p_index = CLAMP(p_index, 0, MAX(0, count - 1));
	if (p_child->data.index == p_index) {
		return;
	}
	int old_idx = p_child->data.index;
	for (uint32_t i = 0; i < data.children_cache.size(); i++) {
		Node* c = data.children_cache[i];
		if (c->data.internal_mode != p_child->data.internal_mode || c == p_child) {
			continue;
		}
		if (old_idx < p_index && c->data.index > old_idx && c->data.index <= p_index) {
			c->data.index--;
		} else if (p_index < old_idx && c->data.index >= p_index && c->data.index < old_idx) {
			c->data.index++;
		}
	}
	p_child->data.index = p_index;
	data.children_cache_dirty = true;
	_update_children_cache();
	p_child->notification(NOTIFICATION_MOVED_IN_PARENT);
	move_child_notify(p_child);
	notification(NOTIFICATION_CHILD_ORDER_CHANGED);
}

void Node::set_process_shortcut_input(bool p_enable)
{
	ERR_THREAD_GUARD
	if (data.shortcut_input == p_enable) {
		return;
	}
	data.shortcut_input = p_enable;
	if (!is_inside_tree() || !data.viewport) {
		return;
	}
	String grp = "_vp_shortcut_input" + itos((uint64_t)(uintptr_t)data.viewport);
	if (p_enable) {
		SceneTree::add_to_group(grp, this);
	} else {
		SceneTree::remove_from_group(grp, this);
	}
}

void Node::set_process_input(bool p_enable)
{
	ERR_THREAD_GUARD
	if (data.input == p_enable) {
		return;
	}
	data.input = p_enable;
	if (!is_inside_tree() || !data.viewport) {
		return;
	}
	String grp = "_vp_input" + itos((uint64_t)(uintptr_t)data.viewport);
	if (p_enable) {
		SceneTree::add_to_group(grp, this);
	} else {
		SceneTree::remove_from_group(grp, this);
	}
}

void Node::set_process_mode(ProcessMode p_mode)
{
	ERR_THREAD_GUARD
	if (data.process_mode == p_mode) {
		return;
	}
	data.process_mode = p_mode;
	if (is_inside_tree()) {
		Node* next_owner = (p_mode == PROCESS_MODE_INHERIT)
			? (data.parent ? data.parent->data.process_owner : nullptr)
			: this;
		data.process_owner = next_owner;
	}
}

void Node::get_argument_options(String const&, int, List<String, DefaultAllocator>*) const {}

void Node::notify_deferred_thread_group(int) {}

void Node::_generate_serial_child_name(Node const*, String&) const {}

void Node::_duplicate_signals(Node const*, Node*) const {}

void Node::_duplicate_scripts(Node const*, Node*) const {}

void Node::_duplicate_properties(Node const*, Node const*, Node*, int) const {}

Node* Node::_duplicate(int,
	HashMap<Node const*, Node*, HashMapHasherDefault, HashMapComparatorDefault<Node const*, void>,
		DefaultTypedAllocator<HashMapElement<Node const*, Node*>>>*) const
{
	return nullptr;
}

void Node::set_process_unhandled_key_input(bool p_enable)
{
	ERR_THREAD_GUARD
	if (data.unhandled_key_input == p_enable) {
		return;
	}
	data.unhandled_key_input = p_enable;
	if (!is_inside_tree() || !data.viewport) {
		return;
	}
	String grp = "_vp_unhandled_key_input" + itos((uint64_t)(uintptr_t)data.viewport);
	if (p_enable) {
		SceneTree::add_to_group(grp, this);
	} else {
		SceneTree::remove_from_group(grp, this);
	}
}

void Node::set_process_unhandled_input(bool p_enable)
{
	ERR_THREAD_GUARD
	if (data.unhandled_input == p_enable) {
		return;
	}
	data.unhandled_input = p_enable;
	if (!is_inside_tree() || !data.viewport) {
		return;
	}
	String grp = "_vp_unhandled_input" + itos((uint64_t)(uintptr_t)data.viewport);
	if (p_enable) {
		SceneTree::add_to_group(grp, this);
	} else {
		SceneTree::remove_from_group(grp, this);
	}
}

void Node::remap_node_resources(Node* p_node, Node* p_scene_root,
	HashMap<Node*, HashMap<Ref<Resource>, Ref<Resource>>>& p_resource_remap) const
{
}

void Node::_propagate_translation_domain_dirty() {}

void Node::_propagate_suspend_notification(bool p_enable)
{
	notification(p_enable ? NOTIFICATION_SUSPENDED : NOTIFICATION_UNSUSPENDED);
	_update_children_cache();
	for (uint32_t i = 0; i < data.children_cache.size(); i++) {
		if (data.children_cache[i]) {
			data.children_cache[i]->_propagate_suspend_notification(p_enable);
		}
	}
}

void Node::_propagate_pause_notification(bool p_enable)
{
	notification(p_enable ? NOTIFICATION_PAUSED : NOTIFICATION_UNPAUSED);
	_update_children_cache();
	for (uint32_t i = 0; i < data.children_cache.size(); i++) {
		if (data.children_cache[i]) {
			data.children_cache[i]->_propagate_pause_notification(p_enable);
		}
	}
}

void Node::_propagate_enter_tree()
{
	if (data.parent) {
		data.depth = data.parent->data.depth + 1;
	} else {
		data.depth = 1;
	}

	Viewport* self_vp = dynamic_cast<Viewport*>(this);
	data.viewport = self_vp ? self_vp : (data.parent ? data.parent->data.viewport : nullptr);

	if (data.process_mode == PROCESS_MODE_INHERIT) {
		data.process_owner = data.parent ? data.parent->data.process_owner : nullptr;
	} else {
		data.process_owner = this;
	}

	if (data.path_cache) {
		memdelete(data.path_cache);
		data.path_cache = nullptr;
	}

	data.inside_tree = true;

	if (SceneTree::data) {
		SceneTree::data->nodes_in_tree_count++;
	}

	for (KeyValue<String, GroupData>& E : data.grouped) {
		E.value.second = SceneTree::add_to_group(E.key, this);
	}

	if (data.viewport) {
		String vp_id = itos((uint64_t)(uintptr_t)data.viewport);
		if (data.input) {
			SceneTree::add_to_group("_vp_input" + vp_id, this);
		}
		if (data.shortcut_input) {
			SceneTree::add_to_group("_vp_shortcut_input" + vp_id, this);
		}
		if (data.unhandled_input) {
			SceneTree::add_to_group("_vp_unhandled_input" + vp_id, this);
		}
		if (data.unhandled_key_input) {
			SceneTree::add_to_group("_vp_unhandled_key_input" + vp_id, this);
		}
	}

	if (_is_any_processing()) {
		_add_to_process_thread_group();
	}

	notification(NOTIFICATION_ENTER_TREE);
	SceneTree::node_added(this);

	_update_children_cache();
	for (uint32_t i = 0; i < data.children_cache.size(); i++) {
		Node* c = data.children_cache[i];
		if (c && !c->is_inside_tree()) {
			c->_propagate_enter_tree();
		}
	}
}

void Node::_propagate_ready()
{
    _update_children_cache();
    for (uint32_t i = 0; i < data.children_cache.size(); i++) {
        Node* c = data.children_cache[i];
        if (c) {
            c->_propagate_ready();
        }
    }

    notification(NOTIFICATION_POST_ENTER_TREE);

	if (data.ready_first) {
		data.ready_first = false;
		notification(NOTIFICATION_READY);
		_ready();
		if (data.ready_callback) {
			data.ready_callback(this, data.user_data);
		}
	}
	data.ready_notified = true;
}

void Node::_propagate_exit_tree()
{
	_update_children_cache();
	for (int i = (int)data.children_cache.size() - 1; i >= 0; i--) {
		Node* c = data.children_cache[i];
		if (c && c->is_inside_tree()) {
			c->_propagate_exit_tree();
		}
	}

	notification(NOTIFICATION_EXIT_TREE, true);

	if (_is_any_processing()) {
		_remove_from_process_thread_group();
	}

	if (data.viewport) {
		String vp_id = itos((uint64_t)(uintptr_t)data.viewport);
		if (data.input) {
			SceneTree::remove_from_group("_vp_input" + vp_id, this);
		}
		if (data.shortcut_input) {
			SceneTree::remove_from_group("_vp_shortcut_input" + vp_id, this);
		}
		if (data.unhandled_input) {
			SceneTree::remove_from_group("_vp_unhandled_input" + vp_id, this);
		}
		if (data.unhandled_key_input) {
			SceneTree::remove_from_group("_vp_unhandled_key_input" + vp_id, this);
		}
	}

	for (KeyValue<String, GroupData>& E : data.grouped) {
		SceneTree::remove_from_group(E.key, this);
		E.value.second = nullptr;
	}

	if (data.path_cache) {
		memdelete(data.path_cache);
		data.path_cache = nullptr;
	}

	SceneTree::node_removed(this);
	if (SceneTree::data) {
		SceneTree::data->nodes_in_tree_count--;
	}

	data.inside_tree = false;
	data.ready_notified = false;
	data.ready_first = true;
	data.depth = -1;
	data.viewport = nullptr;
	data.process_owner = nullptr;
}

void Node::_propagate_after_exit_tree()
{
    _update_children_cache();
    for (uint32_t i = 0; i < data.children_cache.size(); i++) {
        Node* c = data.children_cache[i];
        if (c) {
            c->_propagate_after_exit_tree();
        }
    }
    notification(NOTIFICATION_UNPARENTED);
}

void Node::propagate_notification(int p_notification)
{
    notification(p_notification);
    _update_children_cache();
    for (uint32_t i = 0; i < data.children_cache.size(); i++) {
        if (data.children_cache[i]) {
            data.children_cache[i]->propagate_notification(p_notification);
        }
    }
}

Node* Node::get_node_and_resource(NodePath const&, Ref<Resource>&, Vector<String>&, bool) const
{
	return nullptr;
}

void Node::set_translation_domain(const String& p_domain) {}

void Node::remove_meta(const String& p_name) {}

bool Node::has_signal(const String& p_name) const { return false; }

bool Node::has_meta(const String& p_name) const { return false; }

bool Node::has_connections(const String& p_signal) const { return false; }

String Node::get_translation_domain() const { return String(); }

int Node::get_persistent_signal_connection_count() const { return 0; }

void Node::get_meta_list(List<String>* p_list) const {}

static void _init_node_script_state(Node* p_node, const String& p_source, Vector3& r_vel, double& r_lifetime)
{
	(void)p_node;
	r_vel = Vector3();
	r_lifetime = -1.0;
	Vector<String> lines = p_source.split("\n", false);
	for (int i = 0; i < lines.size(); i++) {
		String line = lines[i].strip_edges();
		if (line.is_empty() || line.begins_with("#") || line.begins_with("//")) {
			continue;
		}
		Vector<String> tok = line.split(" ", false);
		if (tok.is_empty()) {
			continue;
		}
		String cmd = tok[0].to_lower();
		if (cmd == "velocity" && tok.size() >= 3) {
			r_vel.x = tok[1].to_float();
			r_vel.y = tok[2].to_float();
			r_vel.z = tok.size() >= 4 ? tok[3].to_float() : 0.0f;
		} else if (cmd == "lifetime" && tok.size() >= 2) {
			r_lifetime = tok[1].to_float();
		} else if (cmd == "group" && tok.size() >= 2 && p_node) {
			p_node->add_to_group(tok[1]);
		}
	}
}

static Key _parse_vscript_key(const String& p_key_str)
{
	String k = p_key_str.to_lower();
	if (k == "space") return Key::SPACE;
	if (k == "up") return Key::UP;
	if (k == "down") return Key::DOWN;
	if (k == "left") return Key::LEFT;
	if (k == "right") return Key::RIGHT;
	if (k == "w") return Key::W;
	if (k == "a") return Key::A;
	if (k == "s") return Key::S;
	if (k == "d") return Key::D;
	if (k == "enter") return Key::ENTER;
	return Key::SPACE;
}

static void _evaluate_node_script(Node* p_node, const String& p_source, double p_delta,
	bool p_physics, Vector3& r_vel, double& r_lifetime, double& r_cooldown, bool& r_initialized)
{
	if (p_source.is_empty() || !p_node || !p_node->is_inside_tree()) {
		return;
	}
	if (!r_initialized) {
		_init_node_script_state(p_node, p_source, r_vel, r_lifetime);
		r_cooldown = 0.0;
		r_initialized = true;
	}
	if (p_physics && r_cooldown > 0.0) {
		r_cooldown = MAX(0.0, r_cooldown - p_delta);
	}

	PhysicsBody2D* body_2d = dynamic_cast<PhysicsBody2D*>(p_node);
	Node2D* node_2d = dynamic_cast<Node2D*>(p_node);
	Node3D* node_3d = dynamic_cast<Node3D*>(p_node);

	bool has_constant_vel = false;
	bool use_input_move = false;
	Vector2 input_vel_2d;
	Vector3 input_vel_3d;
	bool has_clamp = false;
	Rect2 clamp_rect;
	bool has_wrap = false;
	Rect2 wrap_rect;

	Vector<String> lines = p_source.split("\n", false);
	for (int i = 0; i < lines.size(); i++) {
		String line = lines[i].strip_edges();
		if (line.is_empty() || line.begins_with("#") || line.begins_with("//")) {
			continue;
		}
		Vector<String> tok = line.split(" ", false);
		if (tok.is_empty()) {
			continue;
		}
		String cmd = tok[0].to_lower();

		if (cmd == "velocity") {
			has_constant_vel = true;
		} else if (cmd == "move_horizontal" && tok.size() >= 2) {
			float speed = (float)tok[1].to_float();
			float dx = 0.0f;
			if (Input::is_initialized()) {
				if (Input::is_key_pressed(Key::RIGHT) || Input::is_key_pressed(Key::D)) dx += 1.0f;
				if (Input::is_key_pressed(Key::LEFT) || Input::is_key_pressed(Key::A)) dx -= 1.0f;
			}
			use_input_move = true;
			input_vel_2d = Vector2(dx * speed, 0.0f);
			input_vel_3d = Vector3(dx * speed, 0.0f, 0.0f);
		} else if ((cmd == "move_arrows" || cmd == "move_wasd") && tok.size() >= 2) {
			float speed = (float)tok[1].to_float();
			bool arrows = (cmd == "move_arrows");
			float dx = 0.0f;
			float dy = 0.0f;
			if (Input::is_initialized()) {
				if (Input::is_key_pressed(arrows ? Key::RIGHT : Key::D)) dx += 1.0f;
				if (Input::is_key_pressed(arrows ? Key::LEFT : Key::A)) dx -= 1.0f;
				if (Input::is_key_pressed(arrows ? Key::DOWN : Key::S)) dy += 1.0f;
				if (Input::is_key_pressed(arrows ? Key::UP : Key::W)) dy -= 1.0f;
			}
			use_input_move = true;
			input_vel_2d = Vector2(dx, dy) * speed;
			input_vel_3d = Vector3(dx, 0.0f, dy) * speed;
		} else if (cmd == "gravity" && tok.size() >= 2 && p_physics) {
			float g = (float)tok[1].to_float();
			r_vel.y += g * (float)p_delta;
			has_constant_vel = true;
		} else if (cmd == "jump" && tok.size() >= 2 && p_physics) {
			float impulse = (float)tok[1].to_float();
			Key jkey = Key::SPACE;
			if (tok.size() >= 3) {
				String k = tok[2].to_lower();
				if (k == "up") jkey = Key::UP;
				else if (k == "w") jkey = Key::W;
			}
			if (Input::is_initialized() && Input::is_key_pressed(jkey)) {
				if (!body_2d || body_2d->get_body_mode() != PhysicsBody2D::MODE_CHARACTER || body_2d->is_on_floor()) {
					r_vel.y = -Math::abs(impulse);
				}
			}
		} else if (cmd == "rotate" && tok.size() >= 2 && !p_physics) {
			float rad = Math::deg_to_rad((float)tok[1].to_float()) * (float)p_delta;
			if (node_2d) {
				node_2d->rotate(rad);
			} else if (node_3d) {
				node_3d->rotate_y(rad);
			}
		} else if (cmd == "bounce_bounds" && tok.size() >= 5 && p_physics && node_2d) {
			float min_x = (float)tok[1].to_float();
			float min_y = (float)tok[2].to_float();
			float max_x = (float)tok[3].to_float();
			float max_y = (float)tok[4].to_float();
			Point2 pos = node_2d->get_position();
			if ((pos.x < min_x && r_vel.x < 0.0f) || (pos.x > max_x && r_vel.x > 0.0f)) {
				r_vel.x = -r_vel.x;
			}
			if ((pos.y < min_y && r_vel.y < 0.0f) || (pos.y > max_y && r_vel.y > 0.0f)) {
				r_vel.y = -r_vel.y;
			}
		} else if (cmd == "clamp_bounds" && tok.size() >= 5 && p_physics && node_2d) {
			float min_x = (float)tok[1].to_float();
			float min_y = (float)tok[2].to_float();
			float max_x = (float)tok[3].to_float();
			float max_y = (float)tok[4].to_float();
			has_clamp = true;
			clamp_rect = Rect2(Point2(min_x, min_y), Size2(MAX(0.0f, max_x - min_x), MAX(0.0f, max_y - min_y)));
		} else if (cmd == "wrap_bounds" && tok.size() >= 5 && p_physics && node_2d) {
			float min_x = (float)tok[1].to_float();
			float min_y = (float)tok[2].to_float();
			float max_x = (float)tok[3].to_float();
			float max_y = (float)tok[4].to_float();
			has_wrap = true;
			wrap_rect = Rect2(Point2(min_x, min_y), Size2(MAX(1.0f, max_x - min_x), MAX(1.0f, max_y - min_y)));
		} else if (cmd == "spawn_laser" && tok.size() >= 7 && p_physics && node_2d) {
			Key fire_key = _parse_vscript_key(tok[1]);
			double cd = MAX(0.05, tok[2].to_float());
			float ox = (float)tok[3].to_float();
			float oy = (float)tok[4].to_float();
			String tex_p = tok[5];
			String scr_p = tok[6];
			if (r_cooldown <= 0.0 && Input::is_initialized() && Input::is_key_pressed(fire_key) && p_node->get_parent()) {
				Sprite2D* bolt = memnew(Sprite2D);
				bolt->set_name("LaserBolt");
				bolt->set_position(node_2d->get_position() + Vector2(ox, oy));
				Ref<ImageTexture> btex = _load_vscn_texture(tex_p);
				if (btex.is_valid()) {
					bolt->set_texture(btex);
				} else {
					bolt->set_custom_draw_size(Size2(6.0f, 22.0f));
					bolt->set_self_modulate(Color(0.35f, 0.96f, 1.0f, 1.0f));
					bolt->draw_callback = &_draw_vscn_box_item;
				}
				bolt->set_script_path(scr_p);
				p_node->get_parent()->add_child(bolt);
				r_cooldown = cd;
			}
		} else if (cmd == "hit_wrap_group" && tok.size() >= 4 && p_physics && node_2d) {
			String grp = tok[1];
			float hit_r = (float)tok[2].to_float();
			float reset_y = (float)tok[3].to_float();
			Vector<Node*> targets = SceneTree::get_nodes_in_group(grp);
			Point2 my_pos = node_2d->get_global_position();
			for (int t = 0; t < targets.size(); t++) {
				Node2D* tn = dynamic_cast<Node2D*>(targets[t]);
				if (tn && tn != node_2d && tn->is_inside_tree()) {
					if (my_pos.distance_to(tn->get_global_position()) <= hit_r) {
						if (PhysicsBody2D* pb = dynamic_cast<PhysicsBody2D*>(tn)) {
							PhysicsDirectBodyState2D* st = PhysicsServer2D::body_get_direct_state(pb->get_rid());
							if (st) {
								Transform2D xf = st->get_transform();
								xf.columns[2].y = reset_y;
								st->set_transform(xf);
								st->set_linear_velocity(Vector2(0.0f, 140.0f));
							}
						}
						Point2 tp = tn->get_position();
						tp.y = reset_y;
						tn->set_position(tp);
						p_node->queue_free();
						return;
					}
				}
			}
		} else if (cmd == "quit_on_escape" && !p_physics) {
			if (Input::is_initialized() && Input::is_key_pressed(Key::ESCAPE)) {
				SceneTree::quit();
			}
		}
	}

	if (p_physics) {
		if (body_2d && body_2d->get_body_mode() == PhysicsBody2D::MODE_CHARACTER && (has_constant_vel || use_input_move)) {
			Vector2 v(use_input_move ? input_vel_2d.x : r_vel.x, r_vel.y + (use_input_move ? input_vel_2d.y : 0.0f));
			body_2d->set_velocity(v);
			body_2d->move_and_slide();
			r_vel.y = body_2d->get_velocity().y;
		} else if (node_2d && (has_constant_vel || use_input_move)) {
			Vector2 v(r_vel.x + input_vel_2d.x, r_vel.y + input_vel_2d.y);
			node_2d->translate(v * (float)p_delta);
		} else if (node_3d && (has_constant_vel || use_input_move)) {
			Vector3 v = r_vel + input_vel_3d;
			node_3d->translate(v * (float)p_delta);
		}

		if (node_2d && has_clamp) {
			Point2 cp = node_2d->get_position();
			cp.x = CLAMP(cp.x, clamp_rect.position.x, clamp_rect.position.x + clamp_rect.size.x);
			cp.y = CLAMP(cp.y, clamp_rect.position.y, clamp_rect.position.y + clamp_rect.size.y);
			node_2d->set_position(cp);
		}
		if (node_2d && has_wrap) {
			Point2 wp = node_2d->get_position();
			bool wrapped = false;
			if (wp.y > wrap_rect.position.y + wrap_rect.size.y) {
				wp.y = wrap_rect.position.y;
				wrapped = true;
			} else if (wp.y < wrap_rect.position.y - 64.0f && r_vel.y < 0.0f) {
				wp.y = wrap_rect.position.y + wrap_rect.size.y;
				wrapped = true;
			}
			if (wp.x < wrap_rect.position.x) {
				wp.x = wrap_rect.position.x + wrap_rect.size.x;
				wrapped = true;
			} else if (wp.x > wrap_rect.position.x + wrap_rect.size.x) {
				wp.x = wrap_rect.position.x;
				wrapped = true;
			}
			if (wrapped) {
				node_2d->set_position(wp);
				if (body_2d) {
					PhysicsDirectBodyState2D* st = PhysicsServer2D::body_get_direct_state(body_2d->get_rid());
					if (st) {
						Transform2D xf = st->get_transform();
						xf.columns[2] = wp;
						st->set_transform(xf);
						st->set_linear_velocity(Vector2(r_vel.x, MAX(90.0f, r_vel.y)));
					}
				}
			}
		}

		if (r_lifetime > 0.0) {
			r_lifetime -= p_delta;
			if (r_lifetime <= 0.0) {
				p_node->queue_free();
			}
		}
	}
}

void Node::set_ready_callback(ReadyCallback p_cb, void* p_user_data)
{
	data.ready_callback = p_cb;
	if (p_user_data) {
		data.user_data = p_user_data;
	}
}

void Node::set_process_callback(ProcessCallback p_cb, void* p_user_data)
{
	data.process_callback = p_cb;
	if (p_user_data) {
		data.user_data = p_user_data;
	}
	set_process(p_cb != nullptr || !data.script_source.is_empty());
}

void Node::set_physics_process_callback(ProcessCallback p_cb, void* p_user_data)
{
	data.physics_process_callback = p_cb;
	if (p_user_data) {
		data.user_data = p_user_data;
	}
	set_physics_process(p_cb != nullptr || !data.script_source.is_empty());
}

void Node::set_input_callback(InputCallback p_cb, void* p_user_data)
{
	data.input_callback = p_cb;
	if (p_user_data) {
		data.user_data = p_user_data;
	}
	set_process_input(p_cb != nullptr);
}

void Node::set_script_source(const String& p_source)
{
	data.script_source = p_source;
	data.script_initialized = false;
	if (!p_source.is_empty()) {
		set_process(true);
		set_physics_process(true);
	}
}

Error Node::set_script_path(const String& p_path)
{
	data.script_path = p_path;
	if (p_path.is_empty()) {
		set_script_source(String());
		return OK;
	}
	Error err = OK;
	String src = FileAccess::get_file_as_string(p_path, &err);
	if (err != OK) {
		String global_p = ProjectSettings::globalize_path(p_path);
		src = FileAccess::get_file_as_string(global_p, &err);
	}
	ERR_FAIL_COND_V_MSG(err != OK, err, "Failed to load node script: " + p_path);
	set_script_source(src);
	return OK;
}

void Node::_notification(int p_what)
{
	switch (p_what) {
	case NOTIFICATION_ENTER_TREE: {
		ERR_FAIL_COND(!data.inside_tree);
		_enter_tree();
	} break;
	case NOTIFICATION_EXIT_TREE: {
		ERR_FAIL_COND(!data.inside_tree);
		_exit_tree();
	} break;
	case NOTIFICATION_READY: {
	} break;
	case NOTIFICATION_PROCESS: {
		double dt = get_process_delta_time();
		_process(dt);
		if (data.process_callback && is_inside_tree()) {
			data.process_callback(this, dt, data.user_data);
		}
		if (!data.script_source.is_empty() && is_inside_tree()) {
			Pair<double, Size2>& ex = _node_vscn_extra[this];
			_evaluate_node_script(this, data.script_source, dt, false,
				data.script_velocity, data.script_lifetime, ex.first, data.script_initialized);
		}
	} break;
	case NOTIFICATION_PHYSICS_PROCESS: {
		double dt = get_physics_process_delta_time();
		_physics_process(dt);
		if (data.physics_process_callback && is_inside_tree()) {
			data.physics_process_callback(this, dt, data.user_data);
		}
		if (!data.script_source.is_empty() && is_inside_tree()) {
			Pair<double, Size2>& ex = _node_vscn_extra[this];
			_evaluate_node_script(this, data.script_source, dt, true,
				data.script_velocity, data.script_lifetime, ex.first, data.script_initialized);
		}
	} break;
	}
}

void Node::_validate_child_name(Node* p_child, bool p_force_human_readable)
{
	(void)p_force_human_readable;
	String name = p_child->data.name;
	if (name.is_empty()) {
		// Generate a guaranteed unique key so HashMap doesn't overwrite unnamed UI children
		static uint64_t auto_id = 0;
		p_child->data.name = vformat("@Node@%d", ++auto_id);
	} else if (data.children.has(name)) {
		if (name.begins_with("@")) {
			static uint64_t auto_id_dup = 0;
			p_child->data.name = vformat("@Node@%d", 1000000ULL + (++auto_id_dup));
		} else {
			int suffix = 2;
			String cand = vformat("%s_%d", name, suffix);
			while (data.children.has(cand)) {
				suffix++;
				cand = vformat("%s_%d", name, suffix);
			}
			p_child->data.name = cand;
		}
	}
}

void Node::_add_child_nocheck(Node* p_child, const String& p_name, InternalMode p_internal)
{
	p_child->data.name = p_name;
	_validate_child_name(p_child, false);

	p_child->data.parent = this;
	p_child->data.internal_mode = p_internal;
	p_child->data.index = (int)data.children.size();

	data.children.insert(p_child->data.name, p_child);
	data.children_cache_dirty = true;

	p_child->notification(NOTIFICATION_PARENTED);

	if (data.inside_tree) {
		p_child->_set_tree(true);
	}

	add_child_notify(p_child);
	notification(NOTIFICATION_CHILD_ORDER_CHANGED);
}

#include "servers/display/display_server.h"

void InstancePlaceholder::set_instance_path(const String& p_name) { path = p_name; }

String InstancePlaceholder::get_instance_path() const { return path; }

Node* InstancePlaceholder::try_get_node(
	InstancePlaceholder* p_placeholder, Node* p_instance, const NodePath& p_path)
{
	// First try to resolve internally,
	// if that fails try resolving externally.
	Node* node = p_instance->get_node_or_null(p_path);
	if (node == nullptr) {
		node = p_placeholder->get_node_or_null(p_path);
	}

	return node;
}

InstancePlaceholder::InstancePlaceholder() {}

#include "servers/display/display_server.h"

#include "core/templates/rb_set.h"
#include "servers/display/display_server.h"

class ResourcePreloader : public Node
{
	HashMap<String, Ref<Resource>> resources;

	Vector<String> _get_resource_list() const;

protected:

public:
	void add_resource(const String& p_name, const Ref<Resource>& p_resource);
	void remove_resource(const String& p_name);
	void rename_resource(const String& p_from_name, const String& p_to_name);
	bool has_resource(const String& p_name) const;
	Ref<Resource> get_resource(const String& p_name) const;

	void get_resource_list(List<String>* p_list);

	ResourcePreloader();
};

void ResourcePreloader::rename_resource(const String& p_from_name, const String& p_to_name)
{
	ERR_FAIL_COND(!resources.has(p_from_name));

	Ref<Resource> res = resources[p_from_name];

	resources.erase(p_from_name);
	add_resource(p_to_name, res);
}

bool ResourcePreloader::has_resource(const String& p_name) const
{
	return resources.has(p_name);
}

Ref<Resource> ResourcePreloader::get_resource(const String& p_name) const
{
	ERR_FAIL_COND_V(!resources.has(p_name), Ref<Resource>());
	return resources[p_name];
}

Vector<String> ResourcePreloader::_get_resource_list() const
{
	Vector<String> res;
	res.resize(resources.size());
	int i = 0;
	for (const KeyValue<String, Ref<Resource>>& E : resources) {
		res.set(i, E.key);
		i++;
	}

	return res;
}

void ResourcePreloader::get_resource_list(List<String>* p_list)
{
	for (const KeyValue<String, Ref<Resource>>& E : resources) {
		p_list->push_back(E.key);
	}
}

ResourcePreloader::ResourcePreloader() {}

void ResourcePreloader::add_resource(String const&, Ref<Resource> const&) {}

#include "servers/display/display_server.h"
#include "servers/display/display_server.h"
#include "servers/display/display_server.h"

#include "servers/display/display_server.h"

void Timer::set_wait_time(double p_time)
{
	ERR_FAIL_COND_MSG(p_time <= 0, "Time should be greater than zero.");
	wait_time = p_time;
	update_configuration_warnings();
}

double Timer::get_wait_time() const { return wait_time; }

void Timer::set_one_shot(bool p_one_shot) { one_shot = p_one_shot; }

bool Timer::is_one_shot() const { return one_shot; }

void Timer::set_autostart(bool p_start) { autostart = p_start; }

bool Timer::has_autostart() const { return autostart; }

void Timer::start(double p_time_sec)
{
	if (p_time_sec > 0.0) {
		wait_time = p_time_sec;
	}
	time_left = wait_time;
	_set_process(true);
}

void Timer::stop()
{
	time_left = -1;
	_set_process(false);
	autostart = false;
}

void Timer::_notification(int p_what)
{
	switch (p_what) {
	case NOTIFICATION_READY: {
		if (autostart) {
			start();
			autostart = false;
		}
	} break;
	case NOTIFICATION_INTERNAL_PROCESS: {
		if (!processing || timer_process_callback != TIMER_PROCESS_IDLE || !is_inside_tree()) {
			return;
		}
		double dt = ignore_time_scale ? Engine::get_process_step() : get_process_delta_time();
		time_left -= dt;
		if (time_left <= 0.0) {
			if (one_shot) {
				stop();
			} else {
				time_left = wait_time + time_left;
				if (time_left <= 0.0) {
					time_left = wait_time;
				}
			}
			if (timeout_callback) {
				timeout_callback(this, timeout_user_data);
			}
		}
	} break;
	case NOTIFICATION_INTERNAL_PHYSICS_PROCESS: {
		if (!processing || timer_process_callback != TIMER_PROCESS_PHYSICS || !is_inside_tree()) {
			return;
		}
		double dt = ignore_time_scale ? (1.0 / Engine::get_user_physics_ticks_per_second()) : get_physics_process_delta_time();
		time_left -= dt;
		if (time_left <= 0.0) {
			if (one_shot) {
				stop();
			} else {
				time_left = wait_time + time_left;
				if (time_left <= 0.0) {
					time_left = wait_time;
				}
			}
			if (timeout_callback) {
				timeout_callback(this, timeout_user_data);
			}
		}
	} break;
	}
}

void Timer::set_paused(bool p_paused)
{
	if (paused == p_paused) {
		return;
	}

	paused = p_paused;
	_set_process(processing);
}

bool Timer::is_paused() const { return paused; }

void Timer::set_ignore_time_scale(bool p_ignore) { ignore_time_scale = p_ignore; }

bool Timer::is_ignoring_time_scale() { return ignore_time_scale; }

bool Timer::is_stopped() const { return get_time_left() <= 0; }

double Timer::get_time_left() const { return time_left > 0 ? time_left : 0; }

void Timer::set_timer_process_callback(TimerProcessCallback p_callback)
{
	if (timer_process_callback == p_callback) {
		return;
	}

	switch (timer_process_callback) {
	case TIMER_PROCESS_PHYSICS:
		if (is_physics_processing_internal()) {

		set_physics_process_internal(false);
			set_process_internal(true);
		}
		break;
	case TIMER_PROCESS_IDLE:
		if (is_processing_internal()) {
			set_process_internal(false);
			set_physics_process_internal(true);
		}
		break;
	}
	timer_process_callback = p_callback;
}

Timer::TimerProcessCallback Timer::get_timer_process_callback() const
{
	return timer_process_callback;
}

void Timer::_set_process(bool p_process, bool p_force)
{
	switch (timer_process_callback) {
	case TIMER_PROCESS_PHYSICS:
		set_physics_process_internal(p_process && !paused);
		break;
	case TIMER_PROCESS_IDLE:
		set_process_internal(p_process && !paused);
		break;
	}
	processing = p_process;
}

PackedStringArray Timer::get_configuration_warnings() const
{
	PackedStringArray warnings = Node::get_configuration_warnings();

	if (wait_time < 0.05 - CMP_EPSILON) {
		warnings.push_back(
			RTR("Very low timer wait times (< 0.05 seconds) may behave in significantly different "
				"ways depending on the rendered or physics frame rate.\nConsider using a script's "
				"process loop instead of relying on a Timer for very low wait times."));
	}

	return warnings;
}

#include "servers/display/display_server.h"
#include "servers/display/display_server.h"
#include "servers/display/display_server.h"
#include "servers/display/display_server.h"

class StatusIndicator : public Node {

	Ref<Texture2D> icon;
	String tooltip;
	bool visible = true;
	DisplayServerEnums::IndicatorID iid = DisplayServerEnums::INVALID_INDICATOR_ID;
	NodePath menu;

protected:

	void _callback(MouseButton p_index, const Point2i &p_pos);

public:
	void set_icon(const Ref<Texture2D> &p_icon);
	Ref<Texture2D> get_icon() const;

	void set_tooltip(const String &p_tooltip);
	String get_tooltip() const;

	void set_menu(const NodePath &p_menu);
	NodePath get_menu() const;

	void set_visible(bool p_visible);
	bool is_visible() const;

	Rect2 get_rect() const;
};

void StatusIndicator::set_icon(const Ref<Texture2D>& p_icon)
{
	ERR_MAIN_THREAD_GUARD;
	icon = p_icon;
	if (iid != DisplayServerEnums::INVALID_INDICATOR_ID) {
		DisplayServer::status_indicator_set_icon(iid, icon);
	}
}

Ref<Texture2D> StatusIndicator::get_icon() const { return icon; }

void StatusIndicator::set_tooltip(const String& p_tooltip)
{
	ERR_MAIN_THREAD_GUARD;
	tooltip = p_tooltip;
	if (iid != DisplayServerEnums::INVALID_INDICATOR_ID) {
		DisplayServer::status_indicator_set_tooltip(iid, tooltip);
	}
}

String StatusIndicator::get_tooltip() const { return tooltip; }

NodePath StatusIndicator::get_menu() const { return menu; }

bool StatusIndicator::is_visible() const { return visible; }

Rect2 StatusIndicator::get_rect() const
{
	if (iid == DisplayServerEnums::INVALID_INDICATOR_ID) {
		return Rect2();
	}
	return DisplayServer::status_indicator_get_rect(iid);
}

#include "servers/display/display_server.h"
#include "servers/display/display_server.h"
#include "servers/display/display_server.h"
#include "servers/display/display_server.h"
#include "servers/display/display_server.h"
#include "servers/display/display_server.h"

#define ERR_DRAW_GUARD                                                                             \
	ERR_FAIL_COND_MSG(!drawing,                                                                    \
		"Drawing is only allowed inside this node's `_draw()`, functions connected to "            \
		"its `draw` signal, or when it receives NOTIFICATION_DRAW.")

#ifdef DEBUG_ENABLED
bool CanvasItem::_edit_is_selected_on_click(const Point2& p_point, double p_tolerance) const
{
	if (_edit_use_rect()) {
		return _edit_get_rect().has_point(p_point);
	}
	else {
		return p_point.length() < p_tolerance;
	}
}
#endif // DEBUG_ENABLED

#ifdef TOOLS_ENABLED
Transform2D CanvasItem::_edit_get_transform() const
{
	return Transform2D(_edit_get_rotation(), _edit_get_position() + _edit_get_pivot());
}
#endif // TOOLS_ENABLED

bool CanvasItem::is_visible_in_tree() const
{
	ERR_READ_THREAD_GUARD_V(false);
	return visible && parent_visible_in_tree;
}

void CanvasItem::_propagate_visibility_changed(bool p_parent_visible_in_tree)
{
	parent_visible_in_tree = p_parent_visible_in_tree;
	if (!visible) {
		return;
	}

	_handle_visibility_change(p_parent_visible_in_tree);
}

void CanvasItem::set_visible(bool p_visible)
{
	if (visible == p_visible) {
		return;
	}
	visible = p_visible;
	if (canvas_item.is_valid()) {
		Renderer::canvas_item_set_visible(canvas_item, visible);
	}
	if (is_inside_tree()) {
		_handle_visibility_change(visible && parent_visible_in_tree);
	}
}

void CanvasItem::show()
{
	ERR_MAIN_THREAD_GUARD;
	set_visible(true);
}

void CanvasItem::hide()
{
	ERR_MAIN_THREAD_GUARD;
	set_visible(false);
}

bool CanvasItem::is_visible() const
{
	ERR_READ_THREAD_GUARD_V(false);
	return visible;
}

CanvasItem* CanvasItem::current_item_drawn = nullptr;

CanvasItem* CanvasItem::get_current_item_drawn() { return current_item_drawn; }

Transform2D CanvasItem::get_global_transform_with_canvas() const
{
	ERR_READ_THREAD_GUARD_V(Transform2D());
	if (canvas_layer) {
		return canvas_layer->get_final_transform() * get_global_transform();
	}
	else if (is_inside_tree()) {
		return get_viewport()->get_canvas_transform() * get_global_transform();
	}
	else {
		return get_global_transform();
	}
}

Transform2D CanvasItem::get_screen_transform() const
{
	ERR_READ_THREAD_GUARD_V(Transform2D());
	ERR_FAIL_COND_V(!is_inside_tree(), Transform2D());
	return get_viewport()->get_popup_base_transform() * get_global_transform_with_canvas();
}

CanvasItem* CanvasItem::get_parent_item() const
{
	if (top_level) {
		return nullptr;
	}
	return dynamic_cast<CanvasItem*>(get_parent());
}

Transform2D CanvasItem::get_global_transform() const
{
	ERR_READ_THREAD_GUARD_V(Transform2D());

	if (_is_global_invalid()) {
		// This code can enter multiple times from threads if dirty, this is expected.
		const CanvasItem* pi = get_parent_item();
		Transform2D new_global;
		if (pi) {
			new_global = pi->get_global_transform() * get_transform();
		}
		else {
			new_global = get_transform();
		}

		global_transform = new_global;
		_set_global_invalid(false);
	}

	return global_transform;
}

// Same as get_global_transform() but no reset for `global_invalid`.
Transform2D CanvasItem::get_global_transform_const() const
{
	if (_is_global_invalid()) {
		const CanvasItem* pi = get_parent_item();
		if (pi) {
			global_transform = pi->get_global_transform_const() * get_transform();
		}
		else {
			global_transform = get_transform();
		}
	}

	return global_transform;
}

void CanvasItem::_set_global_invalid(bool p_invalid) const
{
	if (is_group_processing()) {
		if (p_invalid) {
			global_invalid.mt.set();
		}
		else {
			global_invalid.mt.clear();
		}
	}
	else {
		global_invalid.st = p_invalid;
	}
}

void CanvasItem::_top_level_raise_self()
{
	if (!is_inside_tree()) {
		return;
	}

	if (canvas_layer) {
		Renderer::canvas_item_set_draw_index(canvas_item, canvas_layer->get_sort_index());
	}
	else {
		Renderer::canvas_item_set_draw_index(
			canvas_item, get_viewport()->gui_get_canvas_sort_index());
	}
}

bool CanvasItem::_is_oversampling_with_scale() const
{
	if (oversampling_with_scale == OVERSAMPLING_WITH_SCALE_PARENT_NODE) {
		CanvasItem* ci = get_parent_item();
		if (ci) {
			return ci->_is_oversampling_with_scale();
		}
	}
	return oversampling_with_scale == OVERSAMPLING_WITH_SCALE_ENABLED;
}

CanvasItem::OversamplingWithScale CanvasItem::get_oversampling_with_scale() const
{
	return oversampling_with_scale;
}

void CanvasItem::set_oversampling_with_scale(CanvasItem::OversamplingWithScale p_mode)
{
	if (oversampling_with_scale == p_mode) {
		return;
	}
	oversampling_with_scale = p_mode;
	_update_oversampling(true);
}

void CanvasItem::_window_visibility_changed()
{
	_propagate_visibility_changed(window->is_visible());
}

void CanvasItem::move_to_front()
{
	ERR_MAIN_THREAD_GUARD;
	if (!get_parent()) {
		return;
	}
	get_parent()->move_child(this, -1);
}

void CanvasItem::set_modulate(const Color& p_modulate)
{
	ERR_THREAD_GUARD;
	if (modulate == p_modulate) {
		return;
	}

	modulate = p_modulate;
	Renderer::canvas_item_set_modulate(canvas_item, modulate);
}

Color CanvasItem::get_modulate() const
{
	ERR_READ_THREAD_GUARD_V(Color());
	return modulate;
}

Color CanvasItem::get_modulate_in_tree() const
{
	ERR_READ_THREAD_GUARD_V(Color());
	Color final_modulate = modulate;
	CanvasItem* parent_item = get_parent_item();
	while (parent_item) {
		final_modulate *= parent_item->get_modulate();
		parent_item = parent_item->get_parent_item();
	}
	return final_modulate;
}

bool CanvasItem::is_set_as_top_level() const { return top_level; }

void CanvasItem::set_self_modulate(const Color& p_self_modulate)
{
	ERR_THREAD_GUARD;
	if (self_modulate == p_self_modulate) {
		return;
	}

	self_modulate = p_self_modulate;
	Renderer::canvas_item_set_self_modulate(canvas_item, self_modulate);
}

Color CanvasItem::get_self_modulate() const
{
	ERR_READ_THREAD_GUARD_V(Color());
	return self_modulate;
}

void CanvasItem::set_light_mask(int p_light_mask)
{
	ERR_THREAD_GUARD;
	if (light_mask == p_light_mask) {
		return;
	}

	light_mask = p_light_mask;
	Renderer::canvas_item_set_light_mask(canvas_item, p_light_mask);
}

int CanvasItem::get_light_mask() const
{
	ERR_READ_THREAD_GUARD_V(0);
	return light_mask;
}

void CanvasItem::set_z_as_relative(bool p_enabled)
{
	ERR_THREAD_GUARD;
	if (z_relative == p_enabled) {
		return;
	}
	z_relative = p_enabled;
	Renderer::canvas_item_set_z_as_relative_to_parent(canvas_item, p_enabled);
}

bool CanvasItem::is_z_relative() const
{
	ERR_READ_THREAD_GUARD_V(false);
	return z_relative;
}

int CanvasItem::get_z_index() const
{
	ERR_READ_THREAD_GUARD_V(0);
	return z_index;
}

int CanvasItem::get_effective_z_index() const
{
	ERR_READ_THREAD_GUARD_V(0);
	int effective_z_index = z_index;
	if (is_z_relative()) {
		CanvasItem* p = get_parent_item();
		if (p) {
			effective_z_index += p->get_effective_z_index();
		}
	}
	return effective_z_index;
}

void CanvasItem::set_y_sort_enabled(bool p_enabled)
{
	ERR_THREAD_GUARD;
	y_sort_enabled = p_enabled;
	Renderer::canvas_item_set_sort_children_by_y(canvas_item, y_sort_enabled);
}

bool CanvasItem::is_y_sort_enabled() const
{
	ERR_READ_THREAD_GUARD_V(false);
	return y_sort_enabled;
}

void CanvasItem::draw_dashed_line(const Point2& p_from, const Point2& p_to, const Color& p_color,
	real_t p_width, real_t p_dash, bool p_aligned, bool p_antialiased)
{
	ERR_THREAD_GUARD;
	ERR_DRAW_GUARD;
	ERR_FAIL_COND(p_dash <= 0.0);

	float length = (p_to - p_from).length();
	Vector2 step = p_dash * (p_to - p_from).normalized();

	if (length < p_dash || step == Vector2()) {
		Renderer::canvas_item_add_line(canvas_item, p_from, p_to, p_color, p_width, p_antialiased);
		return;
	}

	int steps = (p_aligned) ? Math::ceil(length / p_dash) : Math::floor(length / p_dash);
	if (steps % 2 == 0) {
		steps--;
	}

	Point2 off = p_from;
	if (p_aligned) {
		off += (p_to - p_from).normalized() * (length - steps * p_dash) / 2.0;
	}

	Vector<Vector2> points;
	points.resize(steps + 1);
	for (int i = 0; i < steps; i += 2) {
		points.write[i] = (i == 0) ? p_from : off;
		points.write[i + 1] = (p_aligned && i == steps - 1) ? p_to : (off + step);
		off += step * 2;
	}

	Vector<Color> colors = {p_color};

	Renderer::canvas_item_add_multiline(canvas_item, points, colors, p_width, p_antialiased);
}

void CanvasItem::draw_line(const Point2& p_from, const Point2& p_to, const Color& p_color,
	real_t p_width, bool p_antialiased)
{
	ERR_THREAD_GUARD;
	ERR_DRAW_GUARD;

	Renderer::canvas_item_add_line(canvas_item, p_from, p_to, p_color, p_width, p_antialiased);
}

void CanvasItem::draw_polyline(
	const Vector<Point2>& p_points, const Color& p_color, real_t p_width, bool p_antialiased)
{
	ERR_THREAD_GUARD;
	ERR_DRAW_GUARD;

	Vector<Color> colors = {p_color};
	Renderer::canvas_item_add_polyline(canvas_item, p_points, colors, p_width, p_antialiased);
}

void CanvasItem::draw_polyline_colors(const Vector<Point2>& p_points, const Vector<Color>& p_colors,
	real_t p_width, bool p_antialiased)
{
	ERR_THREAD_GUARD;
	ERR_DRAW_GUARD;

	Renderer::canvas_item_add_polyline(canvas_item, p_points, p_colors, p_width, p_antialiased);
}

void CanvasItem::draw_ellipse_arc(const Vector2& p_center, real_t p_major, real_t p_minor,
	real_t p_start_angle, real_t p_end_angle, int p_point_count, const Color& p_color,
	real_t p_width, bool p_antialiased)
{
	ERR_THREAD_GUARD;
	ERR_DRAW_GUARD;

	Vector<Point2> points;
	points.resize(p_point_count);
	Point2* points_ptr = points.ptrw();

	// Clamp angle difference to full circle so arc won't overlap itself.
	const real_t delta_angle = CLAMP(p_end_angle - p_start_angle, -Math::TAU, Math::TAU);
	for (int i = 0; i < p_point_count; i++) {
		real_t theta = (i / (p_point_count - 1.0f)) * delta_angle + p_start_angle;
		points_ptr[i] = p_center + Vector2(p_major * Math::cos(theta), p_minor * Math::sin(theta));
	}

	draw_polyline(points, p_color, p_width, p_antialiased);
}

void CanvasItem::draw_arc(const Vector2& p_center, real_t p_radius, real_t p_start_angle,
	real_t p_end_angle, int p_point_count, const Color& p_color, real_t p_width, bool p_antialiased)
{
	ERR_THREAD_GUARD;
	ERR_DRAW_GUARD;

	draw_ellipse_arc(p_center, p_radius, p_radius, p_start_angle, p_end_angle, p_point_count,
		p_color, p_width, p_antialiased);
}

void CanvasItem::draw_multiline(
	const Vector<Point2>& p_points, const Color& p_color, real_t p_width, bool p_antialiased)
{
	ERR_THREAD_GUARD;
	ERR_DRAW_GUARD;

	Vector<Color> colors = {p_color};
	Renderer::canvas_item_add_multiline(canvas_item, p_points, colors, p_width, p_antialiased);
}

void CanvasItem::draw_multiline_colors(const Vector<Point2>& p_points,
	const Vector<Color>& p_colors, real_t p_width, bool p_antialiased)
{
	ERR_THREAD_GUARD;
	ERR_DRAW_GUARD;

	Renderer::canvas_item_add_multiline(canvas_item, p_points, p_colors, p_width, p_antialiased);
}

void CanvasItem::draw_rect(
	const Rect2& p_rect, const Color& p_color, bool p_filled, real_t p_width, bool p_antialiased)
{
	ERR_THREAD_GUARD;
	ERR_DRAW_GUARD;

	Rect2 rect = p_rect.abs();

	if (p_filled) {
		if (p_width != -1.0) {
			WARN_PRINT(
				"The draw_rect() \"width\" argument has no effect when \"filled\" is \"true\".");
		}

		Renderer::canvas_item_add_rect(canvas_item, rect, p_color, p_antialiased);
	}
	else if (p_width >= rect.size.width || p_width >= rect.size.height) {
		Renderer::canvas_item_add_rect(
			canvas_item, rect.grow(0.5f * p_width), p_color, p_antialiased);
	}
	else {
		Vector<Vector2> points;
		points.resize(5);
		points.write[0] = rect.position;
		points.write[1] = rect.position + Vector2(rect.size.x, 0);
		points.write[2] = rect.position + rect.size;
		points.write[3] = rect.position + Vector2(0, rect.size.y);
		points.write[4] = rect.position;

		Vector<Color> colors = {p_color};

		Renderer::canvas_item_add_polyline(canvas_item, points, colors, p_width, p_antialiased);
	}
}

void CanvasItem::draw_ellipse(const Point2& p_pos, real_t p_major, real_t p_minor,
	const Color& p_color, bool p_filled, real_t p_width, bool p_antialiased)
{
	ERR_THREAD_GUARD;
	ERR_DRAW_GUARD;

	if (p_filled) {
		if (p_width != -1.0) {
			WARN_PRINT("The \"width\" argument has no effect when \"filled\" is \"true\".");
		}

		Renderer::canvas_item_add_ellipse(
			canvas_item, p_pos, p_major, p_minor, p_color, p_antialiased);
	}
	else if (p_width >= 2.0 * MAX(p_major, p_minor)) {
		Renderer::canvas_item_add_ellipse(canvas_item, p_pos, p_major + 0.5 * p_width,
			p_minor + 0.5 * p_width, p_color, p_antialiased);
	}
	else {
		// Tessellation count is hardcoded. Keep in sync with the same variable in
		// `RendererCanvasCull::canvas_item_add_circle()`.
		const int circle_segments = 64;

		Vector<Vector2> points;
		points.resize(circle_segments + 1);

		Vector2* points_ptr = points.ptrw();
		const real_t circle_point_step = Math::TAU / circle_segments;

		for (int i = 0; i < circle_segments; i++) {
			float angle = i * circle_point_step;
			points_ptr[i].x = Math::cos(angle) * p_major;
			points_ptr[i].y = Math::sin(angle) * p_minor;
			points_ptr[i] += p_pos;
		}
		points_ptr[circle_segments] = points_ptr[0];

		Vector<Color> colors = {p_color};

		Renderer::canvas_item_add_polyline(canvas_item, points, colors, p_width, p_antialiased);
	}
}

void CanvasItem::draw_circle(const Point2& p_pos, real_t p_radius, const Color& p_color,
	bool p_filled, real_t p_width, bool p_antialiased)
{
	ERR_THREAD_GUARD;
	ERR_DRAW_GUARD;

	draw_ellipse(p_pos, p_radius, p_radius, p_color, p_filled, p_width, p_antialiased);
}

void CanvasItem::draw_texture(Texture2D* rp_texture, const Point2& p_pos, const Color& p_modulate)
{
	ERR_THREAD_GUARD;
	ERR_DRAW_GUARD;

	rp_texture->draw(canvas_item, p_pos, p_modulate, false);
}

void CanvasItem::draw_texture_rect(Texture2D* rp_texture, const Rect2& p_rect, bool p_tile,
	const Color& p_modulate, bool p_transpose)
{
	ERR_THREAD_GUARD;
	ERR_DRAW_GUARD;

	rp_texture->draw_rect(canvas_item, p_rect, p_tile, p_modulate, p_transpose);
}

void CanvasItem::draw_texture_rect_region(Texture2D* rp_texture, const Rect2& p_rect,
	const Rect2& p_src_rect, const Color& p_modulate, bool p_transpose, bool p_clip_uv)
{
	ERR_THREAD_GUARD;
	ERR_DRAW_GUARD;
	rp_texture->draw_rect_region(
		canvas_item, p_rect, p_src_rect, p_modulate, p_transpose, p_clip_uv);
}

void CanvasItem::draw_msdf_texture_rect_region(Texture2D* rp_texture, const Rect2& p_rect,
	const Rect2& p_src_rect, const Color& p_modulate, double p_outline, double p_pixel_range,
	double p_scale)
{
	ERR_THREAD_GUARD;
	ERR_DRAW_GUARD;
	Renderer::canvas_item_add_msdf_texture_rect_region(canvas_item, p_rect, rp_texture->get_rid(),
		p_src_rect, p_modulate, p_outline, p_pixel_range, p_scale);
}

void CanvasItem::draw_lcd_texture_rect_region(
	Texture2D* rp_texture, const Rect2& p_rect, const Rect2& p_src_rect, const Color& p_modulate)
{
	ERR_THREAD_GUARD;
	ERR_DRAW_GUARD;
	Renderer::canvas_item_add_lcd_texture_rect_region(
		canvas_item, p_rect, rp_texture->get_rid(), p_src_rect, p_modulate);
}

void CanvasItem::draw_style_box(StyleBox* rp_style_box, const Rect2& p_rect)
{
	ERR_THREAD_GUARD;
	ERR_DRAW_GUARD;

	rp_style_box->draw(canvas_item, p_rect);
}

void CanvasItem::draw_primitive(const Vector<Point2>& p_points, const Vector<Color>& p_colors,
	const Vector<Point2>& p_uvs, Ref<Texture2D> p_texture)
{
	ERR_THREAD_GUARD;
	ERR_DRAW_GUARD;

	RID rid = p_texture.is_valid() ? p_texture->get_rid() : RID();
	Renderer::canvas_item_add_primitive(canvas_item, p_points, p_colors, p_uvs, rid);
}

void CanvasItem::draw_set_transform(const Point2& p_offset, real_t p_rot, const Size2& p_scale)
{
	ERR_THREAD_GUARD;
	ERR_DRAW_GUARD;

	Transform2D xform(p_rot, p_scale, 0.0, p_offset);
	Renderer::canvas_item_add_set_transform(canvas_item, xform);
}

void CanvasItem::draw_set_transform_matrix(const Transform2D& p_matrix)
{
	ERR_THREAD_GUARD;
	ERR_DRAW_GUARD;

	Renderer::canvas_item_add_set_transform(canvas_item, p_matrix);
}

void CanvasItem::draw_animation_slice(
	double p_animation_length, double p_slice_begin, double p_slice_end, double p_offset)
{
	ERR_THREAD_GUARD;
	ERR_DRAW_GUARD;

	Renderer::canvas_item_add_animation_slice(
		canvas_item, p_animation_length, p_slice_begin, p_slice_end, p_offset);
}

void CanvasItem::draw_end_animation()
{
	ERR_THREAD_GUARD;
	ERR_DRAW_GUARD;

	Renderer::canvas_item_add_animation_slice(canvas_item, 1, 0, 2, 0);
}

void CanvasItem::draw_polygon(const Vector<Point2>& p_points, const Vector<Color>& p_colors,
	const Vector<Point2>& p_uvs, Ref<Texture2D> p_texture)
{
	ERR_THREAD_GUARD;
	ERR_DRAW_GUARD;

	const Ref<AtlasTexture> atlas = p_texture;
	if (atlas.is_valid() && !atlas->is_animated() && atlas->get_atlas().is_valid()) {
		const Ref<Texture2D>& texture = atlas->get_atlas();
		const Vector2 atlas_size = texture->get_size();

		const Vector2 remap_min = atlas->get_region().position / atlas_size;
		const Vector2 remap_max = atlas->get_region().get_end() / atlas_size;

		PackedVector2Array uvs = p_uvs;
		for (Vector2& p : uvs) {
			p.x = Math::remap(p.x, 0, 1, remap_min.x, remap_max.x);
			p.y = Math::remap(p.y, 0, 1, remap_min.y, remap_max.y);
		}
		Renderer::canvas_item_add_polygon(canvas_item, p_points, p_colors, uvs, texture->get_rid());
	}
	else {
		RID texture_rid = p_texture.is_valid() ? p_texture->get_rid() : RID();
		Renderer::canvas_item_add_polygon(canvas_item, p_points, p_colors, p_uvs, texture_rid);
	}
}

void CanvasItem::draw_colored_polygon(const Vector<Point2>& p_points, const Color& p_color,
	const Vector<Point2>& p_uvs, Ref<Texture2D> p_texture)
{
	draw_polygon(p_points, {p_color}, p_uvs, p_texture);
}

void CanvasItem::draw_mesh(Mesh* rp_mesh, const Ref<Texture2D>& p_texture,
	const Transform2D& p_transform, const Color& p_modulate)
{
	ERR_THREAD_GUARD;
	RID texture_rid = p_texture.is_valid() ? p_texture->get_rid() : RID();

	Renderer::canvas_item_add_mesh(
		canvas_item, rp_mesh->get_rid(), p_transform, p_modulate, texture_rid);
}

void CanvasItem::draw_multimesh(MultiMesh* rp_multimesh, const Ref<Texture2D>& p_texture)
{
	ERR_THREAD_GUARD;
	RID texture_rid = p_texture.is_valid() ? p_texture->get_rid() : RID();
	Renderer::canvas_item_add_multimesh(canvas_item, rp_multimesh->get_rid(), texture_rid);
}

void CanvasItem::draw_string(Font* rp_font, const Point2& p_pos, const String& p_text,
	HorizontalAlignment p_alignment, float p_width, int p_font_size, const Color& p_modulate,
	uint32_t p_jst_flags, TextServer::Direction p_direction, TextServer::Orientation p_orientation,
	float p_oversampling) const
{
	ERR_THREAD_GUARD;
	ERR_DRAW_GUARD;
	rp_font->draw_string(canvas_item, p_pos, p_text, p_alignment, p_width, p_font_size, p_modulate,
		p_jst_flags, p_direction, p_orientation, p_oversampling);
}

void CanvasItem::draw_multiline_string(Font* rp_font, const Point2& p_pos, const String& p_text,
	HorizontalAlignment p_alignment, float p_width, int p_font_size, int p_max_lines,
	const Color& p_modulate, uint32_t p_brk_flags, uint32_t p_jst_flags,
	TextServer::Direction p_direction, TextServer::Orientation p_orientation,
	float p_oversampling) const
{
	ERR_THREAD_GUARD;
	ERR_DRAW_GUARD;
	rp_font->draw_multiline_string(canvas_item, p_pos, p_text, p_alignment, p_width, p_font_size,
		p_max_lines, p_modulate, p_brk_flags, p_jst_flags, p_direction, p_orientation,
		p_oversampling);
}

void CanvasItem::draw_string_outline(Font* rp_font, const Point2& p_pos, const String& p_text,
	HorizontalAlignment p_alignment, float p_width, int p_font_size, int p_size,
	const Color& p_modulate, uint32_t p_jst_flags, TextServer::Direction p_direction,
	TextServer::Orientation p_orientation, float p_oversampling) const
{
	ERR_THREAD_GUARD;
	ERR_DRAW_GUARD;

	rp_font->draw_string_outline(canvas_item, p_pos, p_text, p_alignment, p_width, p_font_size,
		p_size, p_modulate, p_jst_flags, p_direction, p_orientation, p_oversampling);
}

void CanvasItem::draw_multiline_string_outline(Font* rp_font, const Point2& p_pos,
	const String& p_text, HorizontalAlignment p_alignment, float p_width, int p_font_size,
	int p_max_lines, int p_size, const Color& p_modulate, uint32_t p_brk_flags,
	uint32_t p_jst_flags, TextServer::Direction p_direction, TextServer::Orientation p_orientation,
	float p_oversampling) const
{
	ERR_THREAD_GUARD;
	ERR_DRAW_GUARD;
	rp_font->draw_multiline_string_outline(canvas_item, p_pos, p_text, p_alignment, p_width,
		p_font_size, p_max_lines, p_size, p_modulate, p_brk_flags, p_jst_flags, p_direction,
		p_orientation, p_oversampling);
}

void CanvasItem::draw_char(Font* rp_font, const Point2& p_pos, const String& p_char,
	int p_font_size, const Color& p_modulate, float p_oversampling) const
{
	ERR_THREAD_GUARD;
	ERR_DRAW_GUARD;
	ERR_FAIL_COND(p_char.length() != 1);

	rp_font->draw_char(canvas_item, p_pos, p_char[0], p_font_size, p_modulate, p_oversampling);
}

void CanvasItem::draw_char_outline(Font* rp_font, const Point2& p_pos, const String& p_char,
	int p_font_size, int p_size, const Color& p_modulate, float p_oversampling) const
{
	ERR_THREAD_GUARD;
	ERR_DRAW_GUARD;
	ERR_FAIL_COND(p_char.length() != 1);

	rp_font->draw_char_outline(
		canvas_item, p_pos, p_char[0], p_font_size, p_size, p_modulate, p_oversampling);
}

void CanvasItem::_notify_transform_deferred()
{
	if (is_inside_tree() && notify_transform && !xform_change.in_list() && SceneTree::data) {
		SceneTree::data->xform_change_list.add(&xform_change);
	}
}

void CanvasItem::force_update_transform()
{
	ERR_THREAD_GUARD;
	if (!is_inside_tree()) {
		return;
	}
	if (!xform_change.in_list()) {
		return;
	}
	if (SceneTree::data) {
		SceneTree::data->xform_change_list.remove(&xform_change);
	}
	notification(NOTIFICATION_TRANSFORM_CHANGED);
}

void CanvasItem::_physics_interpolated_changed()
{
	Renderer::canvas_item_set_interpolated(canvas_item, is_physics_interpolated());
}

void CanvasItem::set_canvas_item_use_identity_transform(bool p_enable)
{
	// Prevent sending item transforms to Renderer when using global coords.
	_set_use_identity_transform(p_enable);

	// Let Renderer know not to concatenate the parent transform during the render.
	Renderer::canvas_item_set_use_identity_transform(get_canvas_item(), p_enable);

	if (is_inside_tree()) {
		if (p_enable) {
			// Make sure item is using identity transform in server.
			Renderer::canvas_item_set_transform(get_canvas_item(), Transform2D());
		}
		else {
			// Make sure item transform is up to date in server if switching identity transform off.
			Renderer::canvas_item_set_transform(get_canvas_item(), get_transform());
		}
	}
}

Rect2 CanvasItem::get_viewport_rect() const
{
	ERR_READ_THREAD_GUARD_V(Rect2());
	ERR_FAIL_COND_V(!is_inside_tree(), Rect2());
	return get_viewport()->get_visible_rect();
}

RID CanvasItem::get_canvas() const
{
	ERR_READ_THREAD_GUARD_V(RID());
	ERR_FAIL_COND_V(!is_inside_tree(), RID());

	if (canvas_layer) {
		return canvas_layer->get_canvas();
	}
	else {
		return get_viewport()->find_world_2d()->get_canvas();
	}
}

Ref<World2D> CanvasItem::get_world_2d() const
{
	ERR_READ_THREAD_GUARD_V(Ref<World2D>());
	ERR_FAIL_COND_V(!is_inside_tree(), Ref<World2D>());

	CanvasItem* tl = get_top_level();

	if (tl->get_viewport()) {
		return tl->get_viewport()->find_world_2d();
	}
	else {
		return Ref<World2D>();
	}
}

RID CanvasItem::get_viewport_rid() const
{
	ERR_READ_THREAD_GUARD_V(RID());
	ERR_FAIL_COND_V(!is_inside_tree(), RID());
	return get_viewport()->get_viewport_rid();
}

void CanvasItem::set_block_transform_notify(bool p_enable)
{
	ERR_THREAD_GUARD;
	block_transform_notify = p_enable;
}

bool CanvasItem::is_block_transform_notify_enabled() const
{
	ERR_READ_THREAD_GUARD_V(false);
	return block_transform_notify;
}

void CanvasItem::set_draw_behind_parent(bool p_enable)
{
	ERR_THREAD_GUARD;
	if (behind == p_enable) {
		return;
	}
	behind = p_enable;
	Renderer::canvas_item_set_draw_behind_parent(canvas_item, behind);
}

bool CanvasItem::is_draw_behind_parent_enabled() const
{
	ERR_READ_THREAD_GUARD_V(false);
	return behind;
}

void CanvasItem::set_use_parent_material(bool p_use_parent_material)
{
	ERR_THREAD_GUARD;
	use_parent_material = p_use_parent_material;
	Renderer::canvas_item_set_use_parent_material(canvas_item, p_use_parent_material);
}

bool CanvasItem::get_use_parent_material() const
{
	ERR_READ_THREAD_GUARD_V(false);
	return use_parent_material;
}

void CanvasItem::set_material(const Ref<Material>& p_material) {}

void CanvasItem::_update_self_texture_repeat(RSE::CanvasItemTextureRepeat p_texture_repeat) {}

void CanvasItem::_update_self_texture_filter(RSE::CanvasItemTextureFilter p_texture_filter) {}

void CanvasItem::set_z_index(int p_z)
{
	z_index = CLAMP(p_z, RSE::CANVAS_ITEM_Z_MIN, RSE::CANVAS_ITEM_Z_MAX);
	if (canvas_item.is_valid()) {
		Renderer::canvas_item_set_z_index(canvas_item, z_index);
	}
}

Ref<Material> CanvasItem::get_material() const
{
	ERR_READ_THREAD_GUARD_V(Ref<Material>());
	return material;
}

Vector2 CanvasItem::make_canvas_position_local(const Vector2& screen_point) const
{
	ERR_READ_THREAD_GUARD_V(Vector2());
	ERR_FAIL_COND_V(!is_inside_tree(), screen_point);

	Transform2D local_matrix = (get_canvas_transform() * get_global_transform()).affine_inverse();

	return local_matrix.xform(screen_point);
}

InputEvent CanvasItem::make_input_local(const InputEvent& p_event) const
{
	ERR_FAIL_COND_V(!is_inside_tree(), p_event);
	return p_event.xformed_by((get_canvas_transform() * get_global_transform()).affine_inverse());
}

Vector2 CanvasItem::get_global_mouse_position() const
{
	ERR_READ_THREAD_GUARD_V(Vector2());
	ERR_FAIL_NULL_V(get_viewport(), Vector2());
	return get_canvas_transform().affine_inverse().xform(get_viewport()->get_mouse_position());
}

Vector2 CanvasItem::get_local_mouse_position() const
{
	ERR_READ_THREAD_GUARD_V(Vector2());
	ERR_FAIL_NULL_V(get_viewport(), Vector2());

	return get_global_transform().affine_inverse().xform(get_global_mouse_position());
}

Transform2D CanvasItem::get_viewport_transform() const
{
	ERR_READ_THREAD_GUARD_V(Transform2D());
	ERR_FAIL_COND_V(!is_inside_tree(), Transform2D());

	if (canvas_layer) {
		return get_viewport()->get_final_transform() * canvas_layer->get_final_transform();
	}
	else {
		return get_viewport()->get_final_transform() * get_viewport()->get_canvas_transform();
	}
}

void CanvasItem::set_notify_local_transform(bool p_enable)
{
	ERR_THREAD_GUARD;
	notify_local_transform = p_enable;
}

bool CanvasItem::is_local_transform_notification_enabled() const
{
	ERR_READ_THREAD_GUARD_V(false);
	return notify_local_transform;
}

void CanvasItem::set_notify_transform(bool p_enable)
{
	ERR_THREAD_GUARD;
	if (notify_transform == p_enable) {
		return;
	}

	notify_transform = p_enable;

	if (notify_transform && is_inside_tree()) {
		// This ensures that invalid globals get resolved, so notifications can be received.
		_ALLOW_DISCARD_ get_global_transform();
	}
}

bool CanvasItem::is_transform_notification_enabled() const
{
	ERR_READ_THREAD_GUARD_V(false);
	return notify_transform;
}

int CanvasItem::get_canvas_layer() const
{
	ERR_READ_THREAD_GUARD_V(0);
	if (canvas_layer) {
		return canvas_layer->get_layer();
	}
	else {
		return 0;
	}
}

CanvasLayer* CanvasItem::get_canvas_layer_node() const
{
	ERR_READ_THREAD_GUARD_V(nullptr);
	return canvas_layer;
}

void CanvasItem::set_visibility_layer(uint32_t p_visibility_layer)
{
	ERR_THREAD_GUARD;
	visibility_layer = p_visibility_layer;
	Renderer::canvas_item_set_visibility_layer(canvas_item, p_visibility_layer);
}

uint32_t CanvasItem::get_visibility_layer() const
{
	ERR_READ_THREAD_GUARD_V(0);
	return visibility_layer;
}

void CanvasItem::set_visibility_layer_bit(uint32_t p_visibility_layer, bool p_enable)
{
	ERR_THREAD_GUARD;
	ERR_FAIL_UNSIGNED_INDEX(p_visibility_layer, 32);
	if (p_enable) {
		set_visibility_layer(visibility_layer | (1 << p_visibility_layer));
	}
	else {
		set_visibility_layer(visibility_layer & (~(1 << p_visibility_layer)));
	}
}

bool CanvasItem::get_visibility_layer_bit(uint32_t p_visibility_layer) const
{
	ERR_READ_THREAD_GUARD_V(false);
	ERR_FAIL_UNSIGNED_INDEX_V(p_visibility_layer, 32, false);
	return (visibility_layer & (1 << p_visibility_layer));
}

void CanvasItem::_refresh_texture_filter_cache() const
{
	if (!is_inside_tree()) {
		return;
	}

	if (texture_filter == TEXTURE_FILTER_PARENT_NODE) {
		CanvasItem* parent_item = get_parent_item();
		if (parent_item) {
			texture_filter_cache = parent_item->texture_filter_cache;
		}
		else {
			texture_filter_cache = RSE::CANVAS_ITEM_TEXTURE_FILTER_DEFAULT;
		}
	}
	else {
		texture_filter_cache = RSE::CanvasItemTextureFilter(texture_filter);
	}
}

CanvasItem::TextureFilter CanvasItem::get_texture_filter() const
{
	ERR_READ_THREAD_GUARD_V(TEXTURE_FILTER_NEAREST);
	return texture_filter;
}

void CanvasItem::_refresh_texture_repeat_cache() const
{
	if (!is_inside_tree()) {
		return;
	}

	if (texture_repeat == TEXTURE_REPEAT_PARENT_NODE) {
		CanvasItem* parent_item = get_parent_item();
		if (parent_item) {
			texture_repeat_cache = parent_item->texture_repeat_cache;
		}
		else {
			texture_repeat_cache = RSE::CANVAS_ITEM_TEXTURE_REPEAT_DEFAULT;
		}
	}
	else {
		texture_repeat_cache = RSE::CanvasItemTextureRepeat(texture_repeat);
	}
}

CanvasItem::ClipChildrenMode CanvasItem::get_clip_children_mode() const
{
	ERR_READ_THREAD_GUARD_V(CLIP_CHILDREN_DISABLED);
	return clip_children_mode;
}

CanvasItem::TextureRepeat CanvasItem::get_texture_repeat() const
{
	ERR_READ_THREAD_GUARD_V(TEXTURE_REPEAT_DISABLED);
	return texture_repeat;
}

CanvasItem::TextureFilter CanvasItem::get_texture_filter_in_tree() const
{
	ERR_READ_THREAD_GUARD_V(TEXTURE_FILTER_NEAREST);
	_refresh_texture_filter_cache();
	return (TextureFilter)texture_filter_cache;
}

CanvasItem::TextureRepeat CanvasItem::get_texture_repeat_in_tree() const
{
	ERR_READ_THREAD_GUARD_V(TEXTURE_REPEAT_DISABLED);
	_refresh_texture_repeat_cache();
	return (TextureRepeat)texture_repeat_cache;
}

PackedStringArray CanvasItem::get_configuration_warnings() const { return PackedStringArray(); }

CanvasItem::CanvasItem()
{
	canvas_item = Renderer::canvas_item_create();
	_set_global_invalid(true);
}

CanvasItem::~CanvasItem()
{
	ERR_FAIL_NULL(Renderer::data);
	Renderer::free_rid(canvas_item);
}

void CanvasItem::queue_redraw()
{
    if (!is_inside_tree() || !canvas_item.is_valid()) {
        return;
    }
    Renderer::canvas_item_clear(canvas_item);
    if (is_visible_in_tree()) {
        drawing = true;
        notification(NOTIFICATION_DRAW);
        if (draw_callback) {
            draw_callback(this);
        }
        drawing = false;
    }
}

void CanvasItem::_top_level_changed() {}

void CanvasItem::_top_level_changed_on_parent() {}

void CanvasItem::item_rect_changed(bool p_size_changed) {}

Transform2D CanvasItem::get_canvas_transform() const { return Transform2D(); }

void CanvasItem::set_texture_filter(CanvasItem::TextureFilter) {}

void CanvasItem::_handle_visibility_change(bool p_visible)
{
	notification(NOTIFICATION_VISIBILITY_CHANGED);
	if (p_visible) {
		queue_redraw();
	}
	Span<Node*> children = iterate_children<true>();
	for (uint32_t i = 0; i < children.size(); i++) {
		CanvasItem* ci = dynamic_cast<CanvasItem*>(children[i]);
		if (ci && !ci->top_level) {
			ci->_propagate_visibility_changed(p_visible);
		}
	}
}

void CanvasItem::_update_oversampling(bool) {}

void CanvasItem::set_texture_repeat(CanvasItem::TextureRepeat p_repeat) { texture_repeat = p_repeat; }

void CanvasItem::set_as_top_level(bool p_top_level)
{
	if (top_level == p_top_level) {
		return;
	}
	if (!is_inside_tree()) {
		top_level = p_top_level;
		return;
	}
	_exit_canvas();
	top_level = p_top_level;
	_enter_canvas();
}

CanvasItem* CanvasItem::get_top_level() const
{
	CanvasItem* ci = const_cast<CanvasItem*>(this);
	while (!ci->top_level) {
		CanvasItem* parent_ci = dynamic_cast<CanvasItem*>(ci->get_parent());
		if (!parent_ci) {
			break;
		}
		ci = parent_ci;
	}
	return ci;
}

void CanvasItem::_enter_canvas()
{
	CanvasItem* parent_item = get_parent_item();
	canvas_layer = nullptr;
	if (parent_item) {
		canvas_layer = parent_item->canvas_layer;
		parent_visible_in_tree = parent_item->is_visible_in_tree();
		Renderer::canvas_item_set_parent(canvas_item, parent_item->get_canvas_item());
		Renderer::canvas_item_set_draw_index(canvas_item, get_index());
	} else {
		Node* n = this;
		while (n) {
			canvas_layer = dynamic_cast<CanvasLayer*>(n);
			if (canvas_layer || dynamic_cast<Viewport*>(n)) {
				break;
			}
			n = n->get_parent();
		}
		parent_visible_in_tree = true;
		RID canvas = get_canvas();
		Renderer::canvas_item_set_parent(canvas_item, canvas);
		_top_level_raise_self();
	}

	_set_global_invalid(true);
	Renderer::canvas_item_set_visible(canvas_item, visible);
	Renderer::canvas_item_set_modulate(canvas_item, modulate);
	Renderer::canvas_item_set_self_modulate(canvas_item, self_modulate);
	Renderer::canvas_item_set_z_index(canvas_item, z_index);
	Renderer::canvas_item_set_z_as_relative_to_parent(canvas_item, z_relative);
	if (!_is_using_identity_transform()) {
		Renderer::canvas_item_set_transform(canvas_item, get_transform());
	}
	notification(NOTIFICATION_ENTER_CANVAS);
	queue_redraw();
	if (notify_transform && !xform_change.in_list()) {
		_notify_transform_deferred();
	}
}

void CanvasItem::_exit_canvas()
{
	notification(NOTIFICATION_EXIT_CANVAS, true);
	Renderer::canvas_item_set_parent(canvas_item, RID());
	canvas_layer = nullptr;
	if (xform_change.in_list() && SceneTree::data) {
		SceneTree::data->xform_change_list.remove(&xform_change);
	}
}

void CanvasItem::_edit_set_scale(const Size2& p_scale) { (void)p_scale; }

Size2 CanvasItem::_edit_get_scale() const { return Size2(1, 1); }

Point2 CanvasItem::_edit_get_position() const { return Point2(); }

void CanvasItem::_edit_set_position(const Point2& p_position) { (void)p_position; }

Transform2D CanvasItem::get_transform() const { return Transform2D(); }

void CanvasItem::_notification(int p_what)
{
	switch (p_what) {
	case NOTIFICATION_ENTER_TREE: {
		_enter_canvas();
	} break;
	case NOTIFICATION_MOVED_IN_PARENT: {
		if (is_inside_tree() && get_parent_item()) {
			Renderer::canvas_item_set_draw_index(canvas_item, get_index());
		}
	} break;
	case NOTIFICATION_EXIT_TREE: {
		_exit_canvas();
	} break;
	}
}

// --- canvas_item.compat.inc ---

#ifndef DISABLE_DEPRECATED

#include "servers/display/display_server.h"
#include "servers/display/display_server.h"

void CanvasItem::_draw_char_bind_compat_104872(const Ref<Font>& p_font, const Point2& p_pos,
	const String& p_char, int p_font_size, const Color& p_modulate) const
{
	draw_char(p_font.ptr(), p_pos, p_char, p_font_size, p_modulate, 0.0);
}

void CanvasItem::_draw_char_outline_bind_compat_104872(const Ref<Font>& p_font, const Point2& p_pos,
	const String& p_char, int p_font_size, int p_size, const Color& p_modulate) const
{
	draw_char_outline(p_font.ptr(), p_pos, p_char, p_font_size, p_size, p_modulate, 0.0);
}

void CanvasItem::_draw_circle_bind_compat_84472(
	const Point2& p_pos, real_t p_radius, const Color& p_color)
{
	draw_circle(p_pos, p_radius, p_color, true, -1.0, false);
}

void CanvasItem::_draw_rect_bind_compat_84523(
	const Rect2& p_rect, const Color& p_color, bool p_filled, real_t p_width)
{
	draw_rect(p_rect, p_color, p_filled, p_width, false);
}

void CanvasItem::_draw_dashed_line_bind_compat_84523(const Point2& p_from, const Point2& p_to,
	const Color& p_color, real_t p_width, real_t p_dash, bool p_aligned)
{
	draw_dashed_line(p_from, p_to, p_color, p_width, p_dash, p_aligned, false);
}

void CanvasItem::_draw_multiline_bind_compat_84523(
	const Vector<Point2>& p_points, const Color& p_color, real_t p_width)
{
	draw_multiline(p_points, p_color, p_width, false);
}

void CanvasItem::_draw_multiline_colors_bind_compat_84523(
	const Vector<Point2>& p_points, const Vector<Color>& p_colors, real_t p_width)
{
	draw_multiline_colors(p_points, p_colors, p_width, false);
}

void CanvasItem::_bind_compatibility_methods() {}

#endif // DISABLE_DEPRECATED

#undef ERR_DRAW_GUARD

#include "servers/display/display_server.h"
#include "servers/display/display_server.h"

void CanvasLayer::_notification(int p_what)
{
	if (!parallax_enabled) {
		return;
	}

	switch (p_what) {
	case NOTIFICATION_ENTER_TREE: {
		parallax_group_name = "__cameras_" + itos(get_viewport().get_id());
		add_to_group(parallax_group_name);
	} break;

	case NOTIFICATION_EXIT_TREE: {
		remove_from_group(parallax_group_name);
	} break;
	}
}

void CanvasLayer::set_layer(int p_xform)
{
	layer = p_xform;
	if (viewport.is_valid()) {
		Renderer::viewport_set_canvas_stacking(
			viewport, canvas, layer, get_index());
		vp->gui_set_root_order_dirty();
	}
}

int CanvasLayer::get_layer() const { return layer; }

void CanvasLayer::show() { set_visible(true); }

void CanvasLayer::hide() { set_visible(false); }

bool CanvasLayer::is_visible() const { return visible; }

void CanvasLayer::set_transform(const Transform2D& p_xform)
{
	transform = p_xform;
	locrotscale_dirty = true;
	if (viewport.is_valid()) {
		Renderer::viewport_set_canvas_transform(
			viewport, canvas, transform);
	}
}

Transform2D CanvasLayer::get_transform() const { return transform; }

Transform2D CanvasLayer::get_final_transform() const
{
	if (is_following_viewport()) {
		Transform2D follow;
		follow.scale(Vector2(get_follow_viewport_scale(), get_follow_viewport_scale()));
		if (vp) {
			follow = vp->get_canvas_transform() * follow;
		}
		return follow * transform;
	}
	return transform;
}

void CanvasLayer::_update_xform()
{
	transform.set_rotation_and_scale(rot, scale);
	transform.set_origin(ofs);
	if (viewport.is_valid()) {
		Renderer::viewport_set_canvas_transform(
			viewport, canvas, transform);
	}
}

void CanvasLayer::_update_locrotscale() const
{
	ofs = transform.columns[2];
	rot = transform.get_rotation();
	scale = transform.get_scale();
	locrotscale_dirty = false;
}

void CanvasLayer::set_offset(const Vector2& p_offset)
{
	if (locrotscale_dirty) {
		_update_locrotscale();
	}

	ofs = p_offset;
	_update_xform();
}

Vector2 CanvasLayer::get_offset() const
{
	if (locrotscale_dirty) {
		_update_locrotscale();
	}

	return ofs;
}

void CanvasLayer::set_rotation(real_t p_radians)
{
	if (locrotscale_dirty) {
		_update_locrotscale();
	}

	rot = p_radians;
	_update_xform();
}

real_t CanvasLayer::get_rotation() const
{
	if (locrotscale_dirty) {
		_update_locrotscale();
	}

	return rot;
}

void CanvasLayer::set_scale(const Vector2& p_scale)
{
	if (locrotscale_dirty) {
		_update_locrotscale();
	}

	scale = p_scale;
	_update_xform();
}

Vector2 CanvasLayer::get_scale() const
{
	if (locrotscale_dirty) {
		_update_locrotscale();
	}

	return scale;
}

void CanvasLayer::update_draw_order()
{
	if (is_inside_tree()) {
		Renderer::viewport_set_canvas_stacking(
			viewport, canvas, layer, get_index());
	}
}

Size2 CanvasLayer::get_viewport_size() const
{
	if (!is_inside_tree()) {
		return Size2(1, 1);
	}

	ERR_FAIL_NULL_V_MSG(vp, Size2(1, 1), "Viewport is not initialized.");

	Rect2 r = vp->get_visible_rect();
	return r.size;
}

RID CanvasLayer::get_viewport() const { return viewport; }

Node* CanvasLayer::get_custom_viewport() const { return custom_viewport; }

void CanvasLayer::reset_sort_index() { sort_index = 0; }

int CanvasLayer::get_sort_index() { return sort_index++; }

RID CanvasLayer::get_canvas() const { return canvas; }

void CanvasLayer::set_follow_viewport(bool p_enable)
{
	if (follow_viewport == p_enable) {
		return;
	}

	follow_viewport = p_enable;
	_update_follow_viewport();
}

bool CanvasLayer::is_following_viewport() const { return follow_viewport; }

void CanvasLayer::set_follow_viewport_scale(float p_ratio)
{
	follow_viewport_scale = p_ratio;
	_update_follow_viewport();
}

float CanvasLayer::get_follow_viewport_scale() const { return follow_viewport_scale; }

void CanvasLayer::_update_follow_viewport(bool p_force_exit)
{
	if (!is_inside_tree()) {
		return;
	}
	if (p_force_exit || !follow_viewport) {
		Renderer::canvas_set_parent(canvas, RID(), 1.0);
	}
	else {
		Renderer::canvas_set_parent(
			canvas, vp->get_world_2d()->get_canvas(), follow_viewport_scale);
	}
}

void CanvasLayer::set_parallax_enabled(bool p_enabled)
{
	if (parallax_enabled == p_enabled) {
		return;
	}

	if (parallax_enabled && is_inside_tree() && !parallax_group_name.is_empty()) {
		remove_from_group(parallax_group_name);
	}

	parallax_enabled = p_enabled;

	if (parallax_enabled && is_inside_tree()) {
		parallax_group_name = "__cameras_" + itos(get_viewport().get_id());
		add_to_group(parallax_group_name);
		_update_scroll();
	}
}

void CanvasLayer::_camera_moved(const Transform2D& p_transform, const Point2& p_screen_offset,
	const Point2& p_adj_screen_offset)
{
	if (!parallax_enabled) {
		return;
	}

	parallax_screen_offset = p_screen_offset;

	set_scroll_scale(p_transform.get_scale().dot(Vector2(0.5, 0.5)));
	set_scroll_offset(p_transform.get_origin());
}

void CanvasLayer::set_scroll_scale(real_t p_scale) { parallax_scale = p_scale; }

real_t CanvasLayer::get_scroll_scale() const { return parallax_scale; }

void CanvasLayer::set_scroll_offset(const Point2& p_ofs)
{
	parallax_offset = p_ofs;
	_update_scroll();
}

Point2 CanvasLayer::get_scroll_offset() const { return parallax_offset; }

void CanvasLayer::set_scroll_base_offset(const Point2& p_ofs)
{
	parallax_base_offset = p_ofs;
	_update_scroll();
}

Point2 CanvasLayer::get_scroll_base_offset() const { return parallax_base_offset; }

void CanvasLayer::set_scroll_base_scale(const Point2& p_ofs)
{
	parallax_base_scale = p_ofs;
	_update_scroll();
}

Point2 CanvasLayer::get_scroll_base_scale() const { return parallax_base_scale; }

void CanvasLayer::set_limit_begin(const Point2& p_ofs)
{
	parallax_limit_begin = p_ofs;
	_update_scroll();
}

Point2 CanvasLayer::get_limit_begin() const { return parallax_limit_begin; }

void CanvasLayer::set_limit_end(const Point2& p_ofs)
{
	parallax_limit_end = p_ofs;
	_update_scroll();
}

Point2 CanvasLayer::get_limit_end() const { return parallax_limit_end; }

void CanvasLayer::set_ignore_camera_zoom(bool p_ignore) { parallax_ignore_camera_zoom = p_ignore; }

bool CanvasLayer::is_ignore_camera_zoom() const { return parallax_ignore_camera_zoom; }

Vector2 CanvasLayer::get_final_offset() const { return parallax_final_offset; }

void CanvasLayer::_update_scroll()
{
	if (!parallax_enabled || !is_inside_tree()) {
		return;
	}

	Vector2 scroll_ofs = parallax_base_offset + parallax_offset * parallax_base_scale;

	Size2 vps = get_viewport_size();
	scroll_ofs = -scroll_ofs;
	if (parallax_limit_begin.x < parallax_limit_end.x) {
		if (scroll_ofs.x < parallax_limit_begin.x) {
			scroll_ofs.x = parallax_limit_begin.x;
		}
		else if (scroll_ofs.x + vps.x > parallax_limit_end.x) {
			scroll_ofs.x = parallax_limit_end.x - vps.x;
		}
	}

	if (parallax_limit_begin.y < parallax_limit_end.y) {
		if (scroll_ofs.y < parallax_limit_begin.y) {
			scroll_ofs.y = parallax_limit_begin.y;
		}
		else if (scroll_ofs.y + vps.y > parallax_limit_end.y) {
			scroll_ofs.y = parallax_limit_end.y - vps.y;
		}
	}
	scroll_ofs = -scroll_ofs;

	parallax_final_offset = scroll_ofs;

	real_t scroll_scale = parallax_scale;
	for (int i = 0; i < get_child_count(); i++) {
		ParallaxLayer* l = dynamic_cast<ParallaxLayer*>(get_child(i));
		if (!l) {
			continue;
		}

		if (parallax_ignore_camera_zoom) {
			l->set_base_offset_and_scale(
				(scroll_ofs + parallax_screen_offset * (scroll_scale - 1.0)) / scroll_scale, 1.0);
		}
		else {
			l->set_base_offset_and_scale(scroll_ofs, scroll_scale);
		}
	}
}

CanvasLayer::CanvasLayer(bool p_parallax)
{
	canvas = Renderer::canvas_create();
	if (p_parallax) {
		parallax_enabled = true;
		set_layer(-100);
	}
}

CanvasLayer::~CanvasLayer()
{
	ERR_FAIL_NULL(Renderer::data);
	Renderer::free_rid(canvas);
}

void CanvasLayer::set_visible(bool) {}

void CanvasLayer::set_custom_viewport(Node*) {}

#include <execinfo.h>
#include <unistd.h>
#include "servers/display/display_server.h"
#include "core/math/vector2.h"
#include "servers/display/display_server.h"
#include "servers/display/display_server.h"

// 2D.
#include "servers/display/display_server.h"

#ifndef _3D_DISABLED
#include "servers/display/display_server.h"
#endif // _3D_DISABLED

#ifndef PHYSICS_2D_DISABLED
#include "servers/display/display_server.h"
#endif // PHYSICS_2D_DISABLED

#ifndef XR_DISABLED
#include "servers/display/display_server.h"
#endif // XR_DISABLED

void ViewportTexture::reset_local_to_scene()
{
	vp_changed = true;

	if (vp) {
		vp->viewport_textures.erase(this);
		vp = nullptr;
	}

	if (proxy.is_valid() && proxy_ph.is_null()) {
		proxy_ph = Renderer::texture_2d_placeholder_create();
		Renderer::texture_proxy_update(proxy, proxy_ph);
	}
}

void ViewportTexture::set_viewport_path_in_scene(const NodePath& p_path)
{
	if (path == p_path) {
		return;
	}

	path = p_path;

	reset_local_to_scene();

	if (get_local_scene() && !path.is_empty()) {
		setup_local_to_scene();
	}
	else {
		if (path.is_empty()) {
			vp_changed = false;
		}
		emit_changed();
	}
}

NodePath ViewportTexture::get_viewport_path_in_scene() const { return path; }

int ViewportTexture::get_width() const
{
	if (!vp) {
		_err_print_viewport_not_set();
		return 0;
	}
	if (vp->is_sub_viewport()) {
		return vp->size.width;
	}
	return vp->size.width * vp->get_stretch_transform().get_scale().width;
}

int ViewportTexture::get_height() const
{
	if (!vp) {
		_err_print_viewport_not_set();
		return 0;
	}
	if (vp->is_sub_viewport()) {
		return vp->size.height;
	}
	return vp->size.height * vp->get_stretch_transform().get_scale().height;
}

Size2 ViewportTexture::get_size() const
{
	if (!vp) {
		_err_print_viewport_not_set();
		return Size2();
	}
	if (vp->is_sub_viewport()) {
		return vp->size;
	}
	Size2 scale = vp->get_stretch_transform().get_scale();
	return Size2(vp->size.width * scale.width, vp->size.height * scale.height).ceil();
}

RID ViewportTexture::get_rid() const
{
	if (proxy.is_null()) {
		proxy_ph = Renderer::texture_2d_placeholder_create();
		proxy = Renderer::texture_proxy_create(proxy_ph);
	}
	return proxy;
}

bool ViewportTexture::has_alpha() const { return false; }

Ref<Image> ViewportTexture::get_image() const
{
	if (!vp) {
		_err_print_viewport_not_set();
		return Ref<Image>();
	}
	return Renderer::texture_2d_get(vp->texture_rid);
}

void ViewportTexture::_err_print_viewport_not_set() const
{
	if (!vp_pending && !vp_changed) {
		ERR_PRINT("Viewport Texture must be set to use it.");
	}
}

ViewportTexture::ViewportTexture() { set_local_to_scene(true); }

ViewportTexture::~ViewportTexture()
{
	if (vp) {
		vp->viewport_textures.erase(this);
	}

	ERR_FAIL_NULL(Renderer::data);

	if (proxy_ph.is_valid()) {
		Renderer::free_rid(proxy_ph);
	}
	if (proxy.is_valid()) {
		Renderer::free_rid(proxy);
	}
}

void Viewport::_sub_window_update_order()
{
	if (gui_sub_windows.size() < 2) {
		return;
	}

	// Reorder 'always on top' windows.
	int last_index = gui_sub_windows.size() - 1;
	for (int index = last_index, insert_index = last_index; index >= 0; index--) {
		SubWindow sw = gui_sub_windows[index];
		Window* parent_window = sw.first.first->get_parent_visible_window();
		bool parent_is_always_on_top =
			(parent_window != nullptr) && parent_window->get_flag(Window::FLAG_ALWAYS_ON_TOP);
		if (sw.first.first->get_flag(Window::FLAG_ALWAYS_ON_TOP) ||
			(parent_is_always_on_top && sw.first.first->is_exclusive())) {
			if (index != insert_index) {
				gui_sub_windows.remove_at(index);
				gui_sub_windows.insert(insert_index, sw);
			}
			insert_index--;
		}
	}

	// Reorder exclusive children.
	for (int parent_index = 0; parent_index < gui_sub_windows.size(); parent_index++) {
		Window* exclusive_child = gui_sub_windows[parent_index].first.first->get_exclusive_child();
		if (exclusive_child != nullptr && exclusive_child->is_visible()) {
			int child_index = _sub_window_find(exclusive_child);
			if (child_index < parent_index) {
				SubWindow sw = gui_sub_windows[child_index];
				gui_sub_windows.remove_at(child_index);
				gui_sub_windows.insert(parent_index, sw);
			}
		}
	}

	for (int i = 0; i < gui_sub_windows.size(); i++) {
		Renderer::canvas_item_set_draw_index(gui_sub_windows[i].first.second, i);
	}
}

void Viewport::_sub_window_register(Window* p_window)
{
	ERR_FAIL_COND(!is_inside_tree());
	for (int i = 0; i < gui_sub_windows.size(); i++) {
		ERR_FAIL_COND(gui_sub_windows[i].first.first == p_window);
	}

	if (gui_sub_windows.is_empty()) {
		subwindow_canvas = Renderer::canvas_create();
		Renderer::viewport_attach_canvas(viewport, subwindow_canvas);
		Renderer::viewport_set_canvas_stacking(viewport, subwindow_canvas, SUBWINDOW_CANVAS_LAYER, 0);
	}
	SubWindow sw;
	sw.first.second = Renderer::canvas_item_create();
	Renderer::canvas_item_set_parent(sw.first.second, subwindow_canvas);
	sw.first.first = p_window;
	gui_sub_windows.push_back(sw);

	if (gui_subwindow_drag == SUB_WINDOW_DRAG_DISABLED) {
		if (p_window->get_flag(Window::FLAG_NO_FOCUS)) {
			_sub_window_update_order();
		}
		else {
			_sub_window_grab_focus(p_window);
		}
	}
	else {
		int index = _sub_window_find(gui_currently_dragged_subwindow);
		sw = gui_sub_windows[index];
		gui_sub_windows.remove_at(index);
		gui_sub_windows.push_back(sw);
		_sub_window_update_order();
	}

	Renderer::viewport_set_parent_viewport(p_window->viewport, viewport);
}

void Viewport::_sub_window_update(Window* p_window)
{
	int index = _sub_window_find(p_window);

	// _sub_window_update is sometimes called deferred, and the window may have been closed since
	// then. For example, when the user resizes the game window. In that case, _sub_window_find will
	// not find it, which is expected.
	if (index == -1) {
		return;
	}

	SubWindow& sw = gui_sub_windows.write[index];
	sw.second.second = false;

	Renderer::canvas_item_clear(sw.first.second);
	const Rect2i r = Rect2i(p_window->get_position(), p_window->get_size());

	if (!p_window->get_flag(Window::FLAG_BORDERLESS)) {
		TextServer::set_current_drawn_item_oversampling(get_oversampling());

		Ref<StyleBox> panel = gui_subwindow_focused == p_window
								  ? p_window->tc_embedded_border
								  : p_window->tc_embedded_unfocused_border;
		panel->draw(sw.first.second, r);

		// Draw the title bar text.
		Ref<Font> title_font = p_window->tc_title_font;
		int font_size = p_window->tc_title_font_size;
		Color title_color = p_window->tc_title_color;
		int title_height = p_window->tc_title_height;
		int close_h_ofs = p_window->tc_close_h_offset;
		int close_v_ofs = p_window->tc_close_v_offset;

		const real_t title_space = r.size.width - panel->get_minimum_size().x - close_h_ofs;
		if (title_space > 0) {
			TextLine title_text = TextLine(p_window->get_displayed_title(), title_font, font_size);
			title_text.set_width(title_space);
			title_text.set_direction(
				p_window->is_layout_rtl() ? TextServer::DIRECTION_RTL : TextServer::DIRECTION_LTR);
			int x = (r.size.width - title_text.get_size().x) / 2;
			int y = (-title_height - title_text.get_size().y) / 2;

			Color font_outline_color = p_window->tc_title_outline_modulate;
			int outline_size = p_window->tc_title_outline_size;
			if (outline_size > 0 && font_outline_color.a > 0) {
				title_text.draw_outline(
					sw.first.second, r.position + Point2(x, y), outline_size, font_outline_color);
			}
			title_text.draw(sw.first.second, r.position + Point2(x, y), title_color);
		}

		bool pressed = gui_subwindow_focused == sw.first.first &&
					   gui_subwindow_drag == SUB_WINDOW_DRAG_CLOSE &&
					   gui_subwindow_drag_close_inside;
		Ref<Texture2D> close_icon =
			pressed ? p_window->tc_close_pressed : p_window->tc_close;
		close_icon->draw(
			sw.first.second, r.position + Vector2(r.size.width - close_h_ofs, -close_v_ofs));

		TextServer::set_current_drawn_item_oversampling(0.0);
	}

	const Transform2D xform = sw.first.first->window_transform * sw.first.first->stretch_transform;
	Rect2 vr = xform.xform(sw.first.first->get_visible_rect());
	vr.position += p_window->get_position();
	if (vr != r) {
		Renderer::canvas_item_add_rect(sw.first.second, r, Color());
	}
	Renderer::canvas_item_add_texture_rect(sw.first.second, vr, sw.first.first->get_texture()->get_rid());
}

int Viewport::_sub_window_find(Window* p_window) const
{
	for (int i = 0; i < gui_sub_windows.size(); i++) {
		if (gui_sub_windows[i].first.first == p_window) {
			return i;
		}
	}

	return -1;
}

void Viewport::_update_viewport_path()
{
	if (!is_inside_tree()) {
		return;
	}

	for (ViewportTexture* E : viewport_textures) {
		Node* loc_scene = E->get_local_scene();
		if (loc_scene && loc_scene->is_inside_tree()) {
			E->path = loc_scene->get_path_to(this);
		}
	}
}

bool Viewport::_can_hide_focus_state()
{
	return Engine::is_editor_hint() ||
		   GLOBAL_GET_CACHED(int, "gui/common/show_focus_state_on_pointer_event") < 2;
}

RID Viewport::get_viewport_rid() const
{
	ERR_READ_THREAD_GUARD_V(RID());
	return viewport;
}

void Viewport::set_use_oversampling(bool p_oversampling)
{
	ERR_MAIN_THREAD_GUARD;
	if (use_font_oversampling == p_oversampling) {
		return;
	}
	use_font_oversampling = p_oversampling;
	_set_size(_get_size(), _get_view_count(), _get_size_2d_override(), _is_size_allocated());
}

bool Viewport::is_using_oversampling() const
{
	ERR_READ_THREAD_GUARD_V(false);
	return use_font_oversampling;
}

void Viewport::set_oversampling_override(float p_oversampling)
{
	ERR_MAIN_THREAD_GUARD;
	if (font_oversampling_override == p_oversampling) {
		return;
	}
	font_oversampling_override = p_oversampling;
	_set_size(_get_size(), _get_view_count(), _get_size_2d_override(), _is_size_allocated());
}

float Viewport::get_oversampling_override() const
{
	ERR_READ_THREAD_GUARD_V(0.0);
	return font_oversampling_override;
}

void Viewport::_check_xr_size()
{
#ifndef XR_DISABLED
	// If our viewport has the use_xr flag set, our size and layout is managed by the XRServer.
	if (use_xr && XRServer::is_initialized()) {
		Ref<XRInterface> xr_interface = XRServer::get_primary_interface();
		if (xr_interface.is_valid() && xr_interface->is_initialized()) {
			Size2 xr_size = xr_interface->get_render_target_size();
			int xr_view_count = xr_interface->get_view_count();

			_set_size((Size2i)xr_size, xr_view_count, Size2i(0, 0), true);
		}
		else {
			// Set to default and prevent rendering for now (unless in editor, so we get a preview).
			bool is_editor = Engine::is_editor_hint();
			_set_size(is_editor ? Size2i(512, 512) : Size2i(0, 0), is_editor ? 1 : 0, Size2i(0, 0),
				false);
		}
	}
#endif // XR_DISABLED
}

Size2i Viewport::_get_size() const { return size; }

Size2 Viewport::_get_size_2d_override() const { return size_2d_override; }

int Viewport::_get_view_count() const { return view_count; }

bool Viewport::_is_size_allocated() const { return size_allocated; }

Rect2 Viewport::get_visible_rect() const
{
	ERR_READ_THREAD_GUARD_V(Rect2());
	Rect2 r;

	if (size == Size2()) {
		r = Rect2(Point2(), DisplayServer::window_get_size());
	}
	else {
		r = Rect2(Point2(), size);
	}

	if (size_2d_override != Size2()) {
		r.size = size_2d_override;
	}
	return r;
}

void Viewport::set_canvas_transform(const Transform2D& p_transform)
{
	ERR_MAIN_THREAD_GUARD;
	canvas_transform = p_transform;

	Renderer::viewport_set_canvas_transform(
		viewport, find_world_2d()->get_canvas(), canvas_transform);
}

Transform2D Viewport::get_canvas_transform() const
{
	ERR_READ_THREAD_GUARD_V(Transform2D());
	return canvas_transform;
}

void Viewport::_update_global_transform()
{
	Transform2D sxform = stretch_transform * global_canvas_transform;

	Renderer::viewport_set_global_canvas_transform(viewport, sxform);
}

void Viewport::set_global_canvas_transform(const Transform2D& p_transform)
{
	ERR_MAIN_THREAD_GUARD;
	global_canvas_transform = p_transform;

	_update_global_transform();
}

Transform2D Viewport::get_global_canvas_transform() const
{
	ERR_READ_THREAD_GUARD_V(Transform2D());
	return global_canvas_transform;
}

void Viewport::_canvas_layer_add(CanvasLayer* p_canvas_layer)
{
	canvas_layers.insert(p_canvas_layer);
}

void Viewport::_canvas_layer_remove(CanvasLayer* p_canvas_layer)
{
	canvas_layers.erase(p_canvas_layer);
}

void Viewport::set_transparent_background(bool p_enable)
{
	ERR_MAIN_THREAD_GUARD;
	transparent_bg = p_enable;
	Renderer::viewport_set_transparent_background(viewport, p_enable);
}

bool Viewport::has_transparent_background() const
{
	ERR_READ_THREAD_GUARD_V(false);
	return transparent_bg;
}

void Viewport::set_use_hdr_2d(bool p_enable)
{
	ERR_MAIN_THREAD_GUARD;
	use_hdr_2d = p_enable;
	Renderer::viewport_set_use_hdr_2d(viewport, p_enable);
}

bool Viewport::is_using_hdr_2d() const
{
	ERR_READ_THREAD_GUARD_V(false);
	return use_hdr_2d;
}

void Viewport::set_world_2d(const Ref<World2D>& p_world_2d)
{
	ERR_MAIN_THREAD_GUARD;
	if (world_2d == p_world_2d) {
		return;
	}

	if (is_inside_tree()) {
		Renderer::viewport_remove_canvas(viewport, current_canvas);
	}

	if (world_2d.is_valid()) {
		world_2d->remove_viewport(this);
	}

	if (p_world_2d.is_valid()) {
		bool do_propagate = world_2d.is_valid() && is_inside_tree();
		world_2d = p_world_2d;
		if (do_propagate) {
			_propagate_world_2d_changed(this);
		}
	}
	else {
		WARN_PRINT("Invalid world_2d");
		world_2d.instantiate();
	}

	world_2d->register_viewport(this);
	_update_audio_listener_2d();

	if (is_inside_tree()) {
		current_canvas = find_world_2d()->get_canvas();
		Renderer::viewport_attach_canvas(viewport, current_canvas);
	}
}

Ref<World2D> Viewport::find_world_2d() const
{
	ERR_READ_THREAD_GUARD_V(Ref<World2D>());
	if (world_2d.is_valid()) {
		return world_2d;
	}
	else if (parent) {
		return parent->find_world_2d();
	}
	else {
		return Ref<World2D>();
	}
}

Ref<World2D> Viewport::get_world_2d() const
{
	ERR_READ_THREAD_GUARD_V(Ref<World2D>());
	return world_2d;
}

Transform2D Viewport::get_stretch_transform() const { return stretch_transform; }

Transform2D Viewport::get_final_transform() const
{
	ERR_READ_THREAD_GUARD_V(Transform2D());
	return stretch_transform * global_canvas_transform;
}

Ref<ViewportTexture> Viewport::get_texture() const
{
	ERR_READ_THREAD_GUARD_V(Ref<ViewportTexture>());
	return default_texture;
}

void Viewport::set_positional_shadow_atlas_size(int p_size)
{
	ERR_MAIN_THREAD_GUARD;
	positional_shadow_atlas_size = p_size;
	Renderer::viewport_set_positional_shadow_atlas_size(
		viewport, p_size, positional_shadow_atlas_16_bits);
}

int Viewport::get_positional_shadow_atlas_size() const
{
	ERR_READ_THREAD_GUARD_V(0);
	return positional_shadow_atlas_size;
}

void Viewport::set_positional_shadow_atlas_16_bits(bool p_16_bits)
{
	ERR_MAIN_THREAD_GUARD;
	if (positional_shadow_atlas_16_bits == p_16_bits) {
		return;
	}

	positional_shadow_atlas_16_bits = p_16_bits;
	Renderer::viewport_set_positional_shadow_atlas_size(
		viewport, positional_shadow_atlas_size, positional_shadow_atlas_16_bits);
}

bool Viewport::get_positional_shadow_atlas_16_bits() const
{
	ERR_READ_THREAD_GUARD_V(false);
	return positional_shadow_atlas_16_bits;
}

void Viewport::set_positional_shadow_atlas_quadrant_subdiv(
	int p_quadrant, PositionalShadowAtlasQuadrantSubdiv p_subdiv)
{
	ERR_MAIN_THREAD_GUARD;
	ERR_FAIL_INDEX(p_quadrant, 4);
	ERR_FAIL_INDEX(p_subdiv, SHADOW_ATLAS_QUADRANT_SUBDIV_MAX);

	if (positional_shadow_atlas_quadrant_subdiv[p_quadrant] == p_subdiv) {
		return;
	}

	positional_shadow_atlas_quadrant_subdiv[p_quadrant] = p_subdiv;
	static const int subdiv[SHADOW_ATLAS_QUADRANT_SUBDIV_MAX] = {0, 1, 4, 16, 64, 256, 1024};

	Renderer::viewport_set_positional_shadow_atlas_quadrant_subdivision(
		viewport, p_quadrant, subdiv[p_subdiv]);
}

Viewport::PositionalShadowAtlasQuadrantSubdiv Viewport::get_positional_shadow_atlas_quadrant_subdiv(
	int p_quadrant) const
{
	ERR_READ_THREAD_GUARD_V(SHADOW_ATLAS_QUADRANT_SUBDIV_DISABLED);
	ERR_FAIL_INDEX_V(p_quadrant, 4, SHADOW_ATLAS_QUADRANT_SUBDIV_DISABLED);
	return positional_shadow_atlas_quadrant_subdiv[p_quadrant];
}

Vector2 Viewport::get_mouse_position() const
{
	ERR_READ_THREAD_GUARD_V(Vector2());
	if (get_section_root_viewport() != SceneTree::get_root()) {
		// Rely on the most recent mouse coordinate from an InputEventMouse in push_input.
		// In this case get_screen_transform is not applicable, because it is ambiguous.
		return gui_last_mouse_pos;
	}
	else if (DisplayServer::has_feature(DisplayServerEnums::FEATURE_MOUSE)) {
		Transform2D xform = get_screen_transform_internal(true);
		if (xform.determinant() == 0) {
			// Screen transform can be non-invertible when the Window is minimized.
			return Vector2();
		}
		return xform.affine_inverse().xform(DisplayServer::mouse_get_position());
	}
	else {
		// Fallback to Input for getting mouse position in case of emulated mouse.
		return get_screen_transform_internal().affine_inverse().xform(
			Input::get_mouse_position());
	}
}

void Viewport::warp_mouse(const Vector2& p_position)
{
	ERR_MAIN_THREAD_GUARD;
	Transform2D xform = get_screen_transform_internal();
	Vector2 gpos = xform.xform(p_position);
	Input::warp_mouse(gpos);
}

Point2 Viewport::wrap_mouse_in_rect(const Vector2& p_relative, const Rect2& p_rect)
{
	// Move the mouse cursor from its current position to a location bounded by `p_rect`
	// in accordance with a heuristic that takes the traveled distance `p_relative` of the mouse
	// into account.

	// All parameters are in viewport coordinates.
	// p_relative denotes the distance to the previous mouse position.
	// p_rect denotes the area, in which the mouse should be confined in.

	// The relative distance reported for the next event after a warp is in the boundaries of the
	// size of the rect on that axis, but it may be greater, in which case there's no problem as
	// fmod() will warp it, but if the pointer has moved in the opposite direction between the
	// pointer relocation and the subsequent event, the reported relative distance will be less
	// than the size of the rect and thus fmod() will be disabled for handling the situation.
	// And due to this mouse warping mechanism being stateless, we need to apply some heuristics
	// to detect the warp: if the relative distance is greater than the half of the size of the
	// relevant rect (checked per each axis), it will be considered as the consequence of a former
	// pointer warp.

	const Point2 rel_sign(p_relative.x >= 0.0f ? 1 : -1, p_relative.y >= 0.0 ? 1 : -1);
	const Size2 warp_margin = p_rect.size * 0.5f;
	const Point2 rel_warped(Math::fmod(p_relative.x + rel_sign.x * warp_margin.x, p_rect.size.x) -
								rel_sign.x * warp_margin.x,
		Math::fmod(p_relative.y + rel_sign.y * warp_margin.y, p_rect.size.y) -
			rel_sign.y * warp_margin.y);

	const Point2 pos_local = get_mouse_position() - p_rect.position;
	const Point2 pos_warped(
		Math::fposmod(pos_local.x, p_rect.size.x), Math::fposmod(pos_local.y, p_rect.size.y));
	if (pos_warped != pos_local) {
		warp_mouse(pos_warped + p_rect.position);
	}

	return rel_warped;
}

void Viewport::_gui_cancel_tooltip()
{
	gui_tooltip_control = nullptr;
	gui_tooltip_text = "";

	if (gui_tooltip_timer.is_valid()) {
		gui_tooltip_timer->release_connections();
		gui_tooltip_timer = Ref<SceneTreeTimer>();
	}
	if (gui_tooltip_popup) {
		gui_tooltip_popup->queue_free();
	}
}

void Viewport::cancel_tooltip() { _gui_cancel_tooltip(); }

void Viewport::show_tooltip(Control* p_control)
{
	if (!p_control) {
		return;
	}

	if (gui_tooltip_timer.is_valid()) {
		gui_tooltip_timer->release_connections();
		gui_tooltip_timer = Ref<SceneTreeTimer>();
	}
	gui_tooltip_control = p_control;
	_gui_show_tooltip_at(p_control->get_size() / 2);
}

void Viewport::_gui_show_tooltip() { _gui_show_tooltip_at(gui_last_mouse_pos); }

// `gui_find_control` doesn't take embedded windows into account. So the caller of this function
// needs to make sure, that there is no embedded window at the specified position.
Control* Viewport::gui_find_control(const Point2& p_global)
{
	ERR_MAIN_THREAD_GUARD_V(nullptr);

	_gui_sort_roots();

	for (List<Control*>::Element* E = gui_roots.back(); E; E = E->prev()) {
		Control* sw = E->get();
		if (!sw->is_visible_in_tree()) {
			continue;
		}

		Transform2D xform;
		CanvasItem* pci = sw->get_parent_item();
		if (pci) {
			xform = pci->get_global_transform_with_canvas();
		}
		else {
			xform = sw->get_canvas_transform();
		}

		Control* ret = _gui_find_control_at_pos(sw, p_global, xform);
		if (ret) {
			return ret;
		}
	}

	return nullptr;
}

void Viewport::_perform_drop(Control* p_control)
{
	gui_perform_drop_at(p_control ? p_control->get_local_mouse_position() : Vector2(), p_control);
}

List<Control*>::Element* Viewport::_gui_add_root_control(Control* p_control)
{
	gui_roots_order_dirty = true;
	return gui_roots.push_back(p_control);
}

void Viewport::gui_set_root_order_dirty()
{
	ERR_MAIN_THREAD_GUARD;
	gui_roots_order_dirty = true;
}

void Viewport::_gui_force_drag_start()
{
	Viewport* section_root = get_section_root_viewport();
	section_root->gui_global_dragging = true;
}

void Viewport::_gui_force_drag_cancel()
{
	Viewport* section_root = get_section_root_viewport();
	section_root->gui_global_dragging = false;
}

void Viewport::_gui_remove_root_control(List<Control*>::Element* RI) { gui_roots.erase(RI); }

void Viewport::_gui_unfocus_control(Control* p_control)
{
	if (gui_key_focus == p_control) {
		gui_key_focus->release_focus();
	}
}

void Viewport::canvas_item_top_level_changed() { _gui_update_mouse_over(); }

void Viewport::_gui_remove_focus_for_window(Node* p_window)
{
	if (get_base_window() == p_window) {
		gui_release_focus();
	}
}

bool Viewport::_gui_control_has_focus(const Control* p_control, bool p_ignore_hidden_focus)
{
	return (!p_ignore_hidden_focus || !gui_hide_focus) && gui_key_focus == p_control;
}

void Viewport::_gui_accept_event()
{
	if (is_inside_tree()) {
		set_input_as_handled();
	}
}

void Viewport::push_text_input(const String& p_text) { _push_text_input(p_text, false); }

Viewport::SubWindowResize Viewport::_sub_window_get_resize_margin(
	Window* p_subwindow, const Point2& p_point)
{
	if (p_subwindow->get_flag(Window::FLAG_BORDERLESS) ||
		p_subwindow->get_flag(Window::FLAG_RESIZE_DISABLED)) {
		return SUB_WINDOW_RESIZE_DISABLED;
	}

	Rect2i r = Rect2i(p_subwindow->get_position(), p_subwindow->get_size());

	int title_height = p_subwindow->tc_title_height;

	r.position.y -= title_height;
	r.size.y += title_height;

	if (r.has_point(p_point)) {
		return SUB_WINDOW_RESIZE_DISABLED; // It's inside, so no resize.
	}

	int dist_x =
		p_point.x < r.position.x
			? (p_point.x - r.position.x)
			: (p_point.x > (r.position.x + r.size.x) ? (p_point.x - (r.position.x + r.size.x)) : 0);
	int dist_y =
		p_point.y < r.position.y
			? (p_point.y - r.position.y)
			: (p_point.y > (r.position.y + r.size.y) ? (p_point.y - (r.position.y + r.size.y)) : 0);

	int limit = p_subwindow->tc_resize_margin;

	if (Math::abs(dist_x) > limit) {
		return SUB_WINDOW_RESIZE_DISABLED;
	}

	if (Math::abs(dist_y) > limit) {
		return SUB_WINDOW_RESIZE_DISABLED;
	}

	if (dist_x < 0 && dist_y < 0) {
		return SUB_WINDOW_RESIZE_TOP_LEFT;
	}

	if (dist_x == 0 && dist_y < 0) {
		return SUB_WINDOW_RESIZE_TOP;
	}

	if (dist_x > 0 && dist_y < 0) {
		return SUB_WINDOW_RESIZE_TOP_RIGHT;
	}

	if (dist_x < 0 && dist_y == 0) {
		return SUB_WINDOW_RESIZE_LEFT;
	}

	if (dist_x > 0 && dist_y == 0) {
		return SUB_WINDOW_RESIZE_RIGHT;
	}

	if (dist_x < 0 && dist_y > 0) {
		return SUB_WINDOW_RESIZE_BOTTOM_LEFT;
	}

	if (dist_x == 0 && dist_y > 0) {
		return SUB_WINDOW_RESIZE_BOTTOM;
	}

	if (dist_x > 0 && dist_y > 0) {
		return SUB_WINDOW_RESIZE_BOTTOM_RIGHT;
	}

	return SUB_WINDOW_RESIZE_DISABLED;
}

bool Viewport::_sub_windows_forward_input(const InputEvent& p_event)
{
	if (gui_subwindow_drag != SUB_WINDOW_DRAG_DISABLED) {
		ERR_FAIL_NULL_V(gui_currently_dragged_subwindow, false);

		if (p_event.type == InputEventType::MOUSE_BUTTON && !p_event.is_pressed() &&
			p_event.mouse_button.button_index == MouseButton::LEFT) {
			if (gui_subwindow_drag == SUB_WINDOW_DRAG_CLOSE) {
				if (gui_subwindow_drag_close_rect.has_point(p_event.mouse_button.position)) {
					// Close window.
					gui_currently_dragged_subwindow->_event_callback(
						DisplayServerEnums::WINDOW_EVENT_CLOSE_REQUEST);
				}
			}
			gui_subwindow_drag = SUB_WINDOW_DRAG_DISABLED;
			if (gui_currently_dragged_subwindow != nullptr) { // May have been erased.
				_sub_window_update(gui_currently_dragged_subwindow);
				gui_currently_dragged_subwindow = nullptr;
			}
		}

		if (p_event.type == InputEventType::MOUSE_MOTION) {
			const Vector2 mm_pos = p_event.mouse_motion.position;
			if (gui_subwindow_drag == SUB_WINDOW_DRAG_MOVE) {
				Vector2 diff = mm_pos - gui_subwindow_drag_from;
				Rect2i new_rect(
					gui_subwindow_drag_pos + diff, gui_currently_dragged_subwindow->get_size());

				if (gui_currently_dragged_subwindow->is_clamped_to_embedder()) {
					new_rect = gui_currently_dragged_subwindow->fit_rect_in_parent(
						new_rect, get_visible_rect());
				}

				gui_currently_dragged_subwindow->_rect_changed_callback(new_rect);

				if (DisplayServer::has_feature(DisplayServerEnums::FEATURE_CURSOR_SHAPE)) {
					DisplayServer::cursor_set_shape(DisplayServerEnums::CURSOR_MOVE);
				}
			}
			if (gui_subwindow_drag == SUB_WINDOW_DRAG_CLOSE) {
				gui_subwindow_drag_close_inside = gui_subwindow_drag_close_rect.has_point(mm_pos);
			}
			if (gui_subwindow_drag == SUB_WINDOW_DRAG_RESIZE) {
				Vector2i diff = mm_pos - gui_subwindow_drag_from;
				Size2i min_size = gui_currently_dragged_subwindow->get_min_size();
				Size2i min_size_clamped =
					gui_currently_dragged_subwindow->get_clamped_minimum_size();

				min_size_clamped = min_size_clamped.maxi(1);

				Rect2i r = gui_subwindow_resize_from_rect;

				Size2i limit = r.size - min_size_clamped;

				switch (gui_subwindow_resize_mode) {
				case SUB_WINDOW_RESIZE_TOP_LEFT: {
					diff.x = MIN(diff.x, limit.x);
					diff.y = MIN(diff.y, limit.y);
					r.position += diff;
					r.size -= diff;
				} break;
				case SUB_WINDOW_RESIZE_TOP: {
					diff.x = 0;
					diff.y = MIN(diff.y, limit.y);
					r.position += diff;
					r.size -= diff;
				} break;
				case SUB_WINDOW_RESIZE_TOP_RIGHT: {
					diff.x = MAX(diff.x, -limit.x);
					diff.y = MIN(diff.y, limit.y);
					r.position.y += diff.y;
					r.size.y -= diff.y;
					r.size.x += diff.x;
				} break;
				case SUB_WINDOW_RESIZE_LEFT: {
					diff.x = MIN(diff.x, limit.x);
					diff.y = 0;
					r.position += diff;
					r.size -= diff;

				} break;
				case SUB_WINDOW_RESIZE_RIGHT: {
					diff.x = MAX(diff.x, -limit.x);
					r.size.x += diff.x;
				} break;
				case SUB_WINDOW_RESIZE_BOTTOM_LEFT: {
					diff.x = MIN(diff.x, limit.x);
					diff.y = MAX(diff.y, -limit.y);
					r.position.x += diff.x;
					r.size.x -= diff.x;
					r.size.y += diff.y;

				} break;
				case SUB_WINDOW_RESIZE_BOTTOM: {
					diff.y = MAX(diff.y, -limit.y);
					r.size.y += diff.y;
				} break;
				case SUB_WINDOW_RESIZE_BOTTOM_RIGHT: {
					diff.x = MAX(diff.x, -limit.x);
					diff.y = MAX(diff.y, -limit.y);
					r.size += diff;

				} break;
				default: {
				}
				}

				Size2i max_size = gui_currently_dragged_subwindow->get_max_size();
				if ((max_size.x > 0 || max_size.y > 0) &&
					(max_size.x >= min_size.x && max_size.y >= min_size.y)) {
					max_size = max_size.maxi(1);

					if (r.size.x > max_size.x) {
						r.size.x = max_size.x;
					}
					if (r.size.y > max_size.y) {
						r.size.y = max_size.y;
					}
				}

				gui_currently_dragged_subwindow->_rect_changed_callback(r);
			}

			if (gui_currently_dragged_subwindow) { // May have been erased.
				_sub_window_update(gui_currently_dragged_subwindow);
			}
		}

		return true; // Handled.
	}
	// If the event is a mouse button, we need to check whether another window was clicked.
	if (p_event.type == InputEventType::MOUSE_BUTTON && p_event.is_pressed() &&
		p_event.mouse_button.button_index == MouseButton::LEFT) {
		const Vector2 mb_pos = p_event.mouse_button.position;
		Window* click_on_window = nullptr;
		for (int i = gui_sub_windows.size() - 1; i >= 0; i--) {
			SubWindow sw = gui_sub_windows.write[i];

			// Clicked inside window?

			Rect2i r = Rect2i(sw.first.first->get_position(), sw.first.first->get_size());

			if (!sw.first.first->get_flag(Window::FLAG_BORDERLESS)) {
				// Check top bar.
				int title_height = sw.first.first->tc_title_height;
				Rect2i title_bar = r;
				title_bar.position.y -= title_height;
				title_bar.size.y = title_height;

				if (title_bar.size.y > 0 && title_bar.has_point(mb_pos)) {
					click_on_window = sw.first.first;

					int close_h_ofs = sw.first.first->tc_close_h_offset;
					int close_v_ofs = sw.first.first->tc_close_v_offset;
					bool pressed = gui_subwindow_focused == sw.first.first &&
								   gui_subwindow_drag == SUB_WINDOW_DRAG_CLOSE &&
								   gui_subwindow_drag_close_inside;
					Ref<Texture2D> close_icon = pressed ? sw.first.first->tc_close_pressed
														: sw.first.first->tc_close;

					Rect2 close_rect;
					close_rect.position =
						Vector2(r.position.x + r.size.x - close_h_ofs, r.position.y - close_v_ofs);
					close_rect.size = close_icon->get_size();

					if (gui_subwindow_focused != sw.first.first) {
						// Refocus.
						_sub_window_grab_focus(sw.first.first);
					}

					if (close_rect.has_point(mb_pos)) {
						gui_subwindow_drag = SUB_WINDOW_DRAG_CLOSE;
						gui_subwindow_drag_close_inside = true; // Starts inside.
						gui_subwindow_drag_close_rect = close_rect;
					}
					else {
						gui_subwindow_drag = SUB_WINDOW_DRAG_MOVE;
					}

					gui_subwindow_drag_from = mb_pos;
					gui_subwindow_drag_pos = sw.first.first->get_position();

					_sub_window_update(sw.first.first);
				}
				else {
					gui_subwindow_resize_mode =
						_sub_window_get_resize_margin(sw.first.first, mb_pos);
					if (gui_subwindow_resize_mode != SUB_WINDOW_RESIZE_DISABLED) {
						if (gui_subwindow_focused != sw.first.first) {
							// Refocus.
							_sub_window_grab_focus(sw.first.first);
						}

						gui_subwindow_resize_from_rect = r;
						gui_subwindow_drag_from = mb_pos;
						gui_subwindow_drag = SUB_WINDOW_DRAG_RESIZE;
						click_on_window = sw.first.first;
					}
				}
			}
			if (!click_on_window && r.has_point(mb_pos)) {
				// Clicked, see if it needs to fetch focus.
				if (gui_subwindow_focused != sw.first.first) {
					// Refocus.
					_sub_window_grab_focus(sw.first.first);
				}

				click_on_window = sw.first.first;
			}

			if (click_on_window) {
				break;
			}
		}

		gui_currently_dragged_subwindow = click_on_window;

		if (!click_on_window && gui_subwindow_focused) {
			// No window found and clicked, remove focus.
			_sub_window_grab_focus(nullptr);
		}
	}

	if (gui_subwindow_focused && p_event.type == InputEventType::MOUSE_MOTION) {
		SubWindowResize resize = _sub_window_get_resize_margin(
			gui_subwindow_focused, p_event.mouse_motion.position);
		if (resize != SUB_WINDOW_RESIZE_DISABLED) {
			DisplayServerEnums::CursorShape shapes[SUB_WINDOW_RESIZE_MAX] = {
				DisplayServerEnums::CURSOR_ARROW, DisplayServerEnums::CURSOR_FDIAGSIZE,
				DisplayServerEnums::CURSOR_VSIZE, DisplayServerEnums::CURSOR_BDIAGSIZE,
				DisplayServerEnums::CURSOR_HSIZE, DisplayServerEnums::CURSOR_HSIZE,
				DisplayServerEnums::CURSOR_BDIAGSIZE, DisplayServerEnums::CURSOR_VSIZE,
				DisplayServerEnums::CURSOR_FDIAGSIZE};

			if (DisplayServer::has_feature(DisplayServerEnums::FEATURE_CURSOR_SHAPE)) {
				DisplayServer::cursor_set_shape(shapes[resize]);
			}

			return true; // Reserved for showing the resize cursor.
		}
	}

	if (gui_subwindow_drag != SUB_WINDOW_DRAG_DISABLED) {
		return true; // Dragging, don't pass the event.
	}

	if (!gui_subwindow_focused) {
		// No window focus, check for unfocusable windows under the cursor.
		if (p_event.is_mouse()) {
			const Vector2 me_pos = p_event.get_mouse_position();
			for (int i = gui_sub_windows.size() - 1; i >= 0; i--) {
				const SubWindow& sw = gui_sub_windows[i];
				if (!sw.first.first->get_flag(Window::FLAG_NO_FOCUS) ||
					sw.first.first->get_flag(Window::FLAG_MOUSE_PASSTHROUGH)) {
					continue;
				}
				Rect2i r = Rect2i(sw.first.first->get_position(), sw.first.first->get_size());
				if (r.has_point(me_pos)) {
					Transform2D window_ofs;
					window_ofs.set_origin(-sw.first.first->get_position());
					InputEvent ev = p_event.xformed_by(window_ofs);
					sw.first.first->_window_input(ev);
					return true;
				}
			}
		}
		return false;
	}

	Transform2D window_ofs;
	window_ofs.set_origin(-gui_subwindow_focused->get_position());

	InputEvent ev = p_event.xformed_by(window_ofs);

	gui_subwindow_focused->_window_input(ev);

	return true;
}

void Viewport::_window_start_drag(Window* p_window)
{
	int index = _sub_window_find(p_window);
	ERR_FAIL_COND(index == -1);

	SubWindow sw = gui_sub_windows.write[index];

	if (gui_subwindow_focused != sw.first.first) {
		// Refocus.
		_sub_window_grab_focus(sw.first.first);
	}

	gui_subwindow_drag = SUB_WINDOW_DRAG_MOVE;
	gui_subwindow_drag_from = get_mouse_position();
	gui_subwindow_drag_pos = sw.first.first->get_position();
	gui_currently_dragged_subwindow = sw.first.first;

	_sub_window_update(sw.first.first);
}

void Viewport::_window_start_resize(SubWindowResize p_edge, Window* p_window)
{
	int index = _sub_window_find(p_window);
	ERR_FAIL_COND(index == -1);

	SubWindow sw = gui_sub_windows.write[index];
	Rect2i r = Rect2i(sw.first.first->get_position(), sw.first.first->get_size());

	if (gui_subwindow_focused != sw.first.first) {
		// Refocus.
		_sub_window_grab_focus(sw.first.first);
	}

	gui_subwindow_drag = SUB_WINDOW_DRAG_RESIZE;
	gui_subwindow_resize_mode = p_edge;
	gui_subwindow_resize_from_rect = r;
	gui_subwindow_drag_from = get_mouse_position();
	gui_subwindow_drag_pos = sw.first.first->get_position();
	gui_currently_dragged_subwindow = sw.first.first;

	_sub_window_update(sw.first.first);
}

void Viewport::_update_mouse_over(const InputEvent& p_mm)
{
	if (!p_mm.is_mouse() || is_attached_in_viewport()) {
		return;
	}

	const Vector2 mm_pos = p_mm.get_mouse_position();
	if (SceneTree::get_root()->is_embedding_subwindows() || is_sub_viewport()) {
		_update_mouse_over(mm_pos);
	}
	else {
		Window* receiving_window = SceneTree::get_root()->gui_windowmanager_window_over;
		if (!receiving_window) {
			return;
		}
		if (receiving_window->get_window_id() != p_mm.window_id) {
			Vector2 pos = DisplayServer::mouse_get_position() - receiving_window->get_position();
			pos = receiving_window->get_final_transform().affine_inverse().xform(pos);
			receiving_window->_update_mouse_over(pos);
		}
		else {
			receiving_window->_update_mouse_over(mm_pos);
		}
	}
}

#ifndef DISABLE_DEPRECATED
void Viewport::push_unhandled_input(const InputEvent& p_event, bool p_local_coords)
{
	ERR_MAIN_THREAD_GUARD;
	WARN_DEPRECATED_MSG(
		R"*(The "push_unhandled_input()" method is deprecated, use "push_input()" instead.)*");
	ERR_FAIL_COND(!is_inside_tree());

	local_input_handled = false;

	if (disable_input || disable_input_override || !_can_consume_input_events()) {
		return;
	}

	if (Engine::is_editor_hint() && SceneTree::get_edited_scene_root() &&
		SceneTree::get_edited_scene_root()->is_ancestor_of(this)) {
		return;
	}

	InputEvent ev = p_local_coords ? p_event : _make_input_local(p_event);
	_push_unhandled_input_internal(ev);
}
#endif // DISABLE_DEPRECATED

void Viewport::notify_mouse_exited()
{
	if (!gui_mouse_in_viewport) {
		WARN_PRINT_ED("The Viewport was previously notified that the mouse has left its area. "
					  "There is no need to notify it at this time.");
		return;
	}
	_mouse_leave_viewport();
}

#if !defined(PHYSICS_2D_DISABLED) || !defined(PHYSICS_3D_DISABLED)
void Viewport::set_physics_object_picking(bool p_enable)
{
	ERR_MAIN_THREAD_GUARD;
	physics_object_picking = p_enable;
	if (physics_object_picking) {
		add_to_group("_picking_viewports");
	}
	else {
		physics_picking_events.clear();
		if (is_in_group("_picking_viewports")) {
			remove_from_group("_picking_viewports");
		}
	}
}

bool Viewport::get_physics_object_picking()
{
	ERR_READ_THREAD_GUARD_V(false);
	return physics_object_picking;
}

void Viewport::set_physics_object_picking_sort(bool p_enable)
{
	ERR_MAIN_THREAD_GUARD;
	physics_object_picking_sort = p_enable;
}

bool Viewport::get_physics_object_picking_sort()
{
	ERR_READ_THREAD_GUARD_V(false);
	return physics_object_picking_sort;
}

void Viewport::set_physics_object_picking_first_only(bool p_enable)
{
	physics_object_picking_first_only = p_enable;
}

bool Viewport::get_physics_object_picking_first_only() { return physics_object_picking_first_only; }
#endif // !defined(PHYSICS_2D_DISABLED) || !defined(PHYSICS_3D_DISABLED)

Vector2 Viewport::get_camera_coords(const Vector2& p_viewport_coords) const
{
	ERR_READ_THREAD_GUARD_V(Vector2());
	Transform2D xf = stretch_transform * global_canvas_transform;
	return xf.xform(p_viewport_coords);
}

Vector2 Viewport::get_camera_rect_size() const
{
	ERR_READ_THREAD_GUARD_V(Vector2());
	return size;
}

void Viewport::set_disable_input(bool p_disable)
{
	ERR_MAIN_THREAD_GUARD;
	if (p_disable == disable_input) {
		return;
	}
	if (p_disable && !disable_input_override) {
		_drop_mouse_focus();
		_mouse_leave_viewport();
		_gui_cancel_tooltip();
	}
	disable_input = p_disable;
}

bool Viewport::is_input_disabled() const
{
	ERR_READ_THREAD_GUARD_V(false);
	return disable_input;
}

void Viewport::set_disable_input_override(bool p_disable)
{
	ERR_MAIN_THREAD_GUARD;
	if (p_disable == disable_input_override) {
		return;
	}
	if (p_disable && !disable_input) {
		_drop_mouse_focus();
		_mouse_leave_viewport();
		_gui_cancel_tooltip();
	}
	disable_input_override = p_disable;
}

String Viewport::gui_get_drag_description() const
{
	ERR_READ_THREAD_GUARD_V(String());
	if (get_section_root_viewport()->gui_drag_description.is_empty()) {
		return RTR("Drag-and-drop data");
	}
	else {
		return get_section_root_viewport()->gui_drag_description;
	}
}

void Viewport::gui_set_drag_description(const String& p_description)
{
	gui_drag_description = p_description;
}

PackedStringArray Viewport::get_configuration_warnings() const
{
	ERR_MAIN_THREAD_GUARD_V(PackedStringArray());
	PackedStringArray warnings = Node::get_configuration_warnings();

	if (size.x <= 1 || size.y <= 1) {
		warnings.push_back(RTR("The Viewport size must be greater than or equal to 2 pixels on "
							   "both dimensions to render anything."));
	}
	return warnings;
}

void Viewport::gui_reset_canvas_sort_index()
{
	ERR_MAIN_THREAD_GUARD;
	gui_canvas_sort_index = 0;
}

int Viewport::gui_get_canvas_sort_index()
{
	ERR_MAIN_THREAD_GUARD_V(0);
	return gui_canvas_sort_index++;
}

Control* Viewport::gui_get_focus_owner() const
{
	ERR_READ_THREAD_GUARD_V(nullptr);
	return gui_key_focus;
}

void Viewport::set_msaa_2d(MSAA p_msaa)
{
	ERR_MAIN_THREAD_GUARD;
	ERR_FAIL_INDEX(p_msaa, MSAA_MAX);
	if (msaa_2d == p_msaa) {
		return;
	}
	msaa_2d = p_msaa;
	Renderer::viewport_set_msaa_2d(viewport, RSE::ViewportMSAA(p_msaa));
}

Viewport::MSAA Viewport::get_msaa_2d() const
{
	ERR_READ_THREAD_GUARD_V(MSAA_DISABLED);
	return msaa_2d;
}

void Viewport::set_msaa_3d(MSAA p_msaa)
{
	ERR_MAIN_THREAD_GUARD;
	ERR_FAIL_INDEX(p_msaa, MSAA_MAX);
	if (msaa_3d == p_msaa) {
		return;
	}
	msaa_3d = p_msaa;
	Renderer::viewport_set_msaa_3d(viewport, RSE::ViewportMSAA(p_msaa));
}

Viewport::MSAA Viewport::get_msaa_3d() const
{
	ERR_READ_THREAD_GUARD_V(MSAA_DISABLED);
	return msaa_3d;
}

void Viewport::set_screen_space_aa(ScreenSpaceAA p_screen_space_aa)
{
	ERR_MAIN_THREAD_GUARD;
	ERR_FAIL_INDEX(p_screen_space_aa, SCREEN_SPACE_AA_MAX);
	if (screen_space_aa == p_screen_space_aa) {
		return;
	}
	screen_space_aa = p_screen_space_aa;
	Renderer::viewport_set_screen_space_aa(viewport, RSE::ViewportScreenSpaceAA(p_screen_space_aa));
}

Viewport::ScreenSpaceAA Viewport::get_screen_space_aa() const
{
	ERR_READ_THREAD_GUARD_V(SCREEN_SPACE_AA_DISABLED);
	return screen_space_aa;
}

void Viewport::set_use_taa(bool p_use_taa)
{
	ERR_MAIN_THREAD_GUARD;
	if (use_taa == p_use_taa) {
		return;
	}
	use_taa = p_use_taa;
	Renderer::viewport_set_use_taa(viewport, p_use_taa);
}

bool Viewport::is_using_taa() const
{
	ERR_READ_THREAD_GUARD_V(false);
	return use_taa;
}

void Viewport::set_use_debanding(bool p_use_debanding)
{
	ERR_MAIN_THREAD_GUARD;
	if (use_debanding == p_use_debanding) {
		return;
	}
	use_debanding = p_use_debanding;
	Renderer::viewport_set_use_debanding(viewport, p_use_debanding);
}

bool Viewport::is_using_debanding() const
{
	ERR_READ_THREAD_GUARD_V(false);
	return use_debanding;
}

void Viewport::set_mesh_lod_threshold(float p_pixels)
{
	ERR_MAIN_THREAD_GUARD;
	mesh_lod_threshold = p_pixels;
	Renderer::viewport_set_mesh_lod_threshold(viewport, mesh_lod_threshold);
}

float Viewport::get_mesh_lod_threshold() const
{
	ERR_READ_THREAD_GUARD_V(0);
	return mesh_lod_threshold;
}

bool Viewport::is_using_occlusion_culling() const
{
	ERR_READ_THREAD_GUARD_V(false);
	return use_occlusion_culling;
}

void Viewport::set_debug_draw(DebugDraw p_debug_draw)
{
	ERR_MAIN_THREAD_GUARD;
	debug_draw = p_debug_draw;
	Renderer::viewport_set_debug_draw(viewport, RSE::ViewportDebugDraw(p_debug_draw));
}

Viewport::DebugDraw Viewport::get_debug_draw() const
{
	ERR_READ_THREAD_GUARD_V(DEBUG_DRAW_DISABLED);
	return debug_draw;
}

int Viewport::get_render_info(RenderInfoType p_type, RenderInfo p_info)
{
	ERR_READ_THREAD_GUARD_V(0);
	return Renderer::viewport_get_render_info(
		viewport, RSE::ViewportRenderInfoType(p_type), RSE::ViewportRenderInfo(p_info));
}

void Viewport::set_snap_controls_to_pixels(bool p_enable)
{
	ERR_MAIN_THREAD_GUARD;
	snap_controls_to_pixels = p_enable;
}

bool Viewport::is_snap_controls_to_pixels_enabled() const
{
	ERR_READ_THREAD_GUARD_V(false);
	return snap_controls_to_pixels;
}

void Viewport::set_snap_2d_transforms_to_pixel(bool p_enable)
{
	ERR_MAIN_THREAD_GUARD;
	snap_2d_transforms_to_pixel = p_enable;
	Renderer::viewport_set_snap_2d_transforms_to_pixel(viewport, snap_2d_transforms_to_pixel);
}

bool Viewport::is_snap_2d_transforms_to_pixel_enabled() const
{
	ERR_READ_THREAD_GUARD_V(false);
	return snap_2d_transforms_to_pixel;
}

void Viewport::set_snap_2d_vertices_to_pixel(bool p_enable)
{
	ERR_MAIN_THREAD_GUARD;
	snap_2d_vertices_to_pixel = p_enable;
	Renderer::viewport_set_snap_2d_vertices_to_pixel(viewport, snap_2d_vertices_to_pixel);
}

bool Viewport::is_snap_2d_vertices_to_pixel_enabled() const
{
	ERR_READ_THREAD_GUARD_V(false);
	return snap_2d_vertices_to_pixel;
}

bool Viewport::gui_is_dragging() const
{
	ERR_READ_THREAD_GUARD_V(false);
	return get_section_root_viewport()->gui_global_dragging;
}

bool Viewport::gui_is_drag_successful() const
{
	ERR_READ_THREAD_GUARD_V(false);
	return gui_drag_successful;
}

void Viewport::gui_cancel_drag()
{
	ERR_MAIN_THREAD_GUARD;
	if (gui_is_dragging()) {
		_perform_drop();
	}
}

void Viewport::set_handle_input_locally(bool p_enable)
{
	ERR_MAIN_THREAD_GUARD;
	handle_input_locally = p_enable;
}

bool Viewport::is_handling_input_locally() const
{
	ERR_READ_THREAD_GUARD_V(false);
	return handle_input_locally;
}

void Viewport::set_propagate_shortcuts_to_parent(bool p_enable)
{
	ERR_MAIN_THREAD_GUARD;
	propagate_shortcuts_to_parent = p_enable;
}

bool Viewport::gui_shortcut_use_focus_owner() const
{
	ERR_READ_THREAD_GUARD_V(false);
	return shortcut_use_focus_owner;
}

void Viewport::set_default_canvas_item_texture_filter(DefaultCanvasItemTextureFilter p_filter)
{
	ERR_MAIN_THREAD_GUARD;
	ERR_FAIL_INDEX(p_filter, DEFAULT_CANVAS_ITEM_TEXTURE_FILTER_MAX);

	if (default_canvas_item_texture_filter == p_filter) {
		return;
	}
	default_canvas_item_texture_filter = p_filter;
	_update_texture_filter_changed(true);
}

Viewport::DefaultCanvasItemTextureFilter Viewport::get_default_canvas_item_texture_filter() const
{
	ERR_READ_THREAD_GUARD_V(DEFAULT_CANVAS_ITEM_TEXTURE_FILTER_NEAREST);
	return default_canvas_item_texture_filter;
}

RenderingServerEnums::CanvasItemTextureFilter Viewport::get_texture_filter_in_tree() const
{
	ERR_READ_THREAD_GUARD_V(RSE::CANVAS_ITEM_TEXTURE_FILTER_LINEAR);
	_refresh_texture_filter_cache();
	return default_canvas_item_texture_filter_cache;
}

void Viewport::set_default_canvas_item_texture_repeat(DefaultCanvasItemTextureRepeat p_repeat)
{
	ERR_MAIN_THREAD_GUARD;
	ERR_FAIL_INDEX(p_repeat, DEFAULT_CANVAS_ITEM_TEXTURE_REPEAT_MAX);

	if (default_canvas_item_texture_repeat == p_repeat) {
		return;
	}

	default_canvas_item_texture_repeat = p_repeat;
	_update_texture_repeat_changed(true);
}

Viewport::DefaultCanvasItemTextureRepeat Viewport::get_default_canvas_item_texture_repeat() const
{
	ERR_READ_THREAD_GUARD_V(DEFAULT_CANVAS_ITEM_TEXTURE_REPEAT_DISABLED);
	return default_canvas_item_texture_repeat;
}

RenderingServerEnums::CanvasItemTextureRepeat Viewport::get_texture_repeat_in_tree() const
{
	ERR_READ_THREAD_GUARD_V(RSE::CANVAS_ITEM_TEXTURE_REPEAT_DISABLED);
	_refresh_texture_repeat_cache();
	return default_canvas_item_texture_repeat_cache;
}

Viewport::VRSMode Viewport::get_vrs_mode() const
{
	ERR_READ_THREAD_GUARD_V(VRS_DISABLED);
	return vrs_mode;
}

void Viewport::set_vrs_update_mode(VRSUpdateMode p_vrs_update_mode)
{
	ERR_MAIN_THREAD_GUARD;

	vrs_update_mode = p_vrs_update_mode;
	switch (p_vrs_update_mode) {
	case VRS_UPDATE_ONCE: {
		Renderer::viewport_set_vrs_update_mode(viewport, RSE::VIEWPORT_VRS_UPDATE_ONCE);
	} break;
	case VRS_UPDATE_ALWAYS: {
		Renderer::viewport_set_vrs_update_mode(viewport, RSE::VIEWPORT_VRS_UPDATE_ALWAYS);
	} break;
	default: {
		Renderer::viewport_set_vrs_update_mode(viewport, RSE::VIEWPORT_VRS_UPDATE_DISABLED);
	} break;
	}
}

Viewport::VRSUpdateMode Viewport::get_vrs_update_mode() const
{
	ERR_READ_THREAD_GUARD_V(VRS_UPDATE_DISABLED);
	return vrs_update_mode;
}

void Viewport::set_vrs_texture(Ref<Texture2D> p_texture)
{
	ERR_MAIN_THREAD_GUARD;
	vrs_texture = p_texture;

	// TODO need to add something here in case the RID changes
	RID tex = p_texture.is_valid() ? p_texture->get_rid() : RID();
	Renderer::viewport_set_vrs_texture(viewport, tex);
}

Ref<Texture2D> Viewport::get_vrs_texture() const
{
	ERR_READ_THREAD_GUARD_V(Ref<Texture2D>());
	return vrs_texture;
}

DisplayServerEnums::WindowID Viewport::get_window_id() const
{
	ERR_READ_THREAD_GUARD_V(DisplayServerEnums::INVALID_WINDOW_ID);
	return DisplayServerEnums::MAIN_WINDOW_ID;
}

Viewport* Viewport::get_parent_viewport() const
{
	ERR_READ_THREAD_GUARD_V(nullptr);
	ERR_FAIL_COND_V(!is_inside_tree(), nullptr);
	if (!get_parent()) {
		return nullptr; // root viewport
	}

	return get_parent()->get_viewport();
}

void Viewport::set_embedding_subwindows(bool p_embed)
{
	ERR_THREAD_GUARD;
	if (gui_embed_subwindows_hint == p_embed) {
		return;
	}

	bool allow_change = true;

	if (!is_inside_tree()) {
		// Change can happen since no child window is displayed.
	}
	else if (gui_embed_subwindows_hint) {
		if (!gui_sub_windows.is_empty()) {
			// Prevent change when this viewport has embedded windows.
			allow_change = false;
		}
	}
	else {
		Viewport* vp = this;
		while (true) {
			if (!vp->get_parent()) {
				// Root window reached.
				break;
			}
			vp = vp->get_parent()->get_viewport();
			if (vp->is_embedding_subwindows()) {
				for (int i = 0; i < vp->gui_sub_windows.size(); i++) {
					if (is_ancestor_of(vp->gui_sub_windows[i].first.first)) {
						// Prevent change when this viewport has child windows that are displayed in
						// an ancestor viewport.
						allow_change = false;
						break;
					}
				}
			}
		}

		if (allow_change) {
			Vector<DisplayServerEnums::WindowID> wl =
				DisplayServer::get_window_list();
			for (const DisplayServerEnums::WindowID& window_id : wl) {
				const Window* w = Window::get_from_id(window_id);
				if (w && is_ancestor_of(w)) {
					// Prevent change when this viewport has child windows that are displayed as
					// native windows.
					allow_change = false;
					break;
				}
			}
		}
	}

	if (allow_change) {
		gui_embed_subwindows_hint = p_embed;
	}
	else {
		WARN_PRINT("Can't change \"gui_embed_subwindows\" while a child window is displayed. "
				   "Consider hiding all child windows before changing this value.");
	}
}

bool Viewport::is_embedding_subwindows() const
{
	ERR_READ_THREAD_GUARD_V(false);
	return gui_embed_subwindows_hint;
}

void Viewport::set_drag_threshold(int p_threshold)
{
	ERR_MAIN_THREAD_GUARD
	gui_drag_threshold = p_threshold;
}

int Viewport::get_drag_threshold() const
{
	ERR_READ_THREAD_GUARD_V(10);
	return gui_drag_threshold;
}

void Viewport::subwindow_set_popup_safe_rect(Window* p_window, const Rect2i& p_rect)
{
	int index = _sub_window_find(p_window);
	ERR_FAIL_COND(index == -1);

	gui_sub_windows.write[index].second.first = p_rect;
}

Rect2i Viewport::subwindow_get_popup_safe_rect(Window* p_window) const
{
	int index = _sub_window_find(p_window);
	// FIXME: Re-enable ERR_FAIL_COND after rewriting embedded window popup closing.
	// Currently it is expected, that index == -1 can happen.
	if (index == -1) {
		return Rect2i();
	}
	// ERR_FAIL_COND_V(index == -1, Rect2i());

	return gui_sub_windows[index].second.first;
}

void Viewport::set_sdf_oversize(SDFOversize p_sdf_oversize)
{
	ERR_MAIN_THREAD_GUARD;
	ERR_FAIL_INDEX(p_sdf_oversize, SDF_OVERSIZE_MAX);
	sdf_oversize = p_sdf_oversize;
	Renderer::viewport_set_sdf_oversize_and_scale(
		viewport, RSE::ViewportSDFOversize(sdf_oversize), RSE::ViewportSDFScale(sdf_scale));
}

Viewport::SDFOversize Viewport::get_sdf_oversize() const
{
	ERR_READ_THREAD_GUARD_V(SDF_OVERSIZE_100_PERCENT);
	return sdf_oversize;
}

void Viewport::set_sdf_scale(SDFScale p_sdf_scale)
{
	ERR_MAIN_THREAD_GUARD;
	ERR_FAIL_INDEX(p_sdf_scale, SDF_SCALE_MAX);
	sdf_scale = p_sdf_scale;
	Renderer::viewport_set_sdf_oversize_and_scale(
		viewport, RSE::ViewportSDFOversize(sdf_oversize), RSE::ViewportSDFScale(sdf_scale));
}

Viewport::SDFScale Viewport::get_sdf_scale() const
{
	ERR_READ_THREAD_GUARD_V(SDF_SCALE_100_PERCENT);
	return sdf_scale;
}

Transform2D Viewport::get_screen_transform() const
{
	ERR_READ_THREAD_GUARD_V(Transform2D());
	return get_screen_transform_internal();
}

Transform2D Viewport::get_screen_transform_internal(bool p_absolute_position) const
{
	ERR_READ_THREAD_GUARD_V(Transform2D());
	return get_final_transform();
}

void Viewport::update_mouse_cursor_state()
{
	// Updates need to happen in Window, because SubViewportContainers might be hidden behind other
	// Controls.
	Window* base_window = get_base_window();
	if (base_window) {
		base_window->update_mouse_cursor_state();
	}
}

void Viewport::set_canvas_cull_mask(uint32_t p_canvas_cull_mask)
{
	ERR_MAIN_THREAD_GUARD;
	canvas_cull_mask = p_canvas_cull_mask;
	Renderer::viewport_set_canvas_cull_mask(viewport, canvas_cull_mask);
}

uint32_t Viewport::get_canvas_cull_mask() const
{
	ERR_READ_THREAD_GUARD_V(0);
	return canvas_cull_mask;
}

void Viewport::set_canvas_cull_mask_bit(uint32_t p_layer, bool p_enable)
{
	ERR_MAIN_THREAD_GUARD;
	ERR_FAIL_UNSIGNED_INDEX(p_layer, 32);
	if (p_enable) {
		set_canvas_cull_mask(canvas_cull_mask | (1 << p_layer));
	}
	else {
		set_canvas_cull_mask(canvas_cull_mask & (~(1 << p_layer)));
	}
}

bool Viewport::get_canvas_cull_mask_bit(uint32_t p_layer) const
{
	ERR_READ_THREAD_GUARD_V(false);
	ERR_FAIL_UNSIGNED_INDEX_V(p_layer, 32, false);
	return (canvas_cull_mask & (1 << p_layer));
}

void Viewport::_update_audio_listener_2d()
{
	if (AudioServer::is_initialized()) {
		AudioServer::notify_listener_changed();
	}
}

void Viewport::_audio_listener_2d_set(AudioListener2D* p_audio_listener)
{
	if (audio_listener_2d == p_audio_listener) {
		return;
	}
	else if (audio_listener_2d) {
		audio_listener_2d->clear_current();
	}
	audio_listener_2d = p_audio_listener;
}

void Viewport::_audio_listener_2d_remove(AudioListener2D* p_audio_listener)
{
	if (audio_listener_2d == p_audio_listener) {
		audio_listener_2d = nullptr;
	}
}

void Viewport::_camera_2d_set(Camera2D* p_camera_2d)
{
	camera_2d = p_camera_2d;
}

AudioListener2D* Viewport::get_audio_listener_2d() const
{
	ERR_READ_THREAD_GUARD_V(nullptr);
	return audio_listener_2d;
}

void Viewport::set_as_audio_listener_2d(bool p_enable)
{
	ERR_MAIN_THREAD_GUARD;
	if (p_enable == is_audio_listener_2d_enabled) {
		return;
	}

	is_audio_listener_2d_enabled = p_enable;
	_update_audio_listener_2d();
}

bool Viewport::is_audio_listener_2d() const
{
	ERR_READ_THREAD_GUARD_V(false);
	return is_audio_listener_2d_enabled;
}

Camera2D* Viewport::get_camera_2d() const
{
	ERR_READ_THREAD_GUARD_V(nullptr);
	return camera_2d;
}

#if DEBUG_ENABLED
void Viewport::enable_camera_2d_override(bool p_enable) { ERR_MAIN_THREAD_GUARD; }

bool Viewport::is_camera_2d_override_enabled() const
{
	ERR_READ_THREAD_GUARD_V(false);
	return false;
}

Camera2D* Viewport::get_overridden_camera_2d() const
{
	ERR_READ_THREAD_GUARD_V(nullptr);
	ERR_FAIL_V(nullptr);
}

Camera2D* Viewport::get_override_camera_2d() const
{
	ERR_READ_THREAD_GUARD_V(nullptr);
	ERR_FAIL_V(nullptr);
}
#endif // DEBUG_ENABLED

#ifndef _3D_DISABLED
AudioListener3D* Viewport::get_audio_listener_3d() const
{
	ERR_READ_THREAD_GUARD_V(nullptr);
	return audio_listener_3d;
}

void Viewport::set_as_audio_listener_3d(bool p_enable)
{
	ERR_MAIN_THREAD_GUARD;
	if (p_enable == is_audio_listener_3d_enabled) {
		return;
	}

	is_audio_listener_3d_enabled = p_enable;
	_update_audio_listener_3d();
}

bool Viewport::is_audio_listener_3d() const
{
	ERR_READ_THREAD_GUARD_V(false);
	return is_audio_listener_3d_enabled;
}

void Viewport::_update_audio_listener_3d()
{
	if (AudioServer::is_initialized()) {
		AudioServer::notify_listener_changed();
	}
}

void Viewport::_listener_transform_3d_changed_notify() {}

void Viewport::_audio_listener_3d_set(AudioListener3D* p_listener)
{
	if (audio_listener_3d == p_listener) {
		return;
	}

	audio_listener_3d = p_listener;

	_update_audio_listener_3d();
	_listener_transform_3d_changed_notify();
}

bool Viewport::_audio_listener_3d_add(AudioListener3D* p_listener)
{
	audio_listener_3d_set.insert(p_listener);
	return audio_listener_3d_set.size() == 1;
}

void Viewport::_audio_listener_3d_remove(AudioListener3D* p_listener)
{
	audio_listener_3d_set.erase(p_listener);
	if (audio_listener_3d == p_listener) {
		audio_listener_3d = nullptr;
	}
}

void Viewport::_audio_listener_3d_make_next_current(AudioListener3D* p_exclude)
{
	if (audio_listener_3d_set.size() > 0) {
		for (AudioListener3D* E : audio_listener_3d_set) {
			if (p_exclude == E) {
				continue;
			}
			if (!E->is_inside_tree()) {
				continue;
			}
			if (audio_listener_3d != nullptr) {
				return;
			}

			E->make_current();
		}
	}
	else {
		// Attempt to reset listener to the camera position.
		if (camera_3d != nullptr) {
			_update_audio_listener_3d();
			_camera_3d_transform_changed_notify();
		}
	}
}

Camera3D* Viewport::get_camera_3d() const
{
	ERR_READ_THREAD_GUARD_V(nullptr);
	return camera_3d;
}

void Viewport::_camera_3d_transform_changed_notify() {}

bool Viewport::_camera_3d_add(Camera3D* p_camera)
{
	camera_3d_set.insert(p_camera);
	return camera_3d_set.size() == 1;
}

void Viewport::_camera_3d_remove(Camera3D* p_camera)
{
	camera_3d_set.erase(p_camera);
	if (camera_3d == p_camera) {
		_camera_3d_set(nullptr);
	}
}

void Viewport::_camera_3d_make_next_current(Camera3D* p_exclude)
{
	for (Camera3D* E : camera_3d_set) {
		if (p_exclude == E) {
			continue;
		}
		if (!E->is_inside_tree()) {
			continue;
		}
		if (camera_3d != nullptr) {
			return;
		}

		E->make_current();
	}
}

#if DEBUG_ENABLED
void Viewport::enable_camera_3d_override(bool p_enable) { ERR_MAIN_THREAD_GUARD; }

bool Viewport::is_camera_3d_override_enabled() const
{
	ERR_READ_THREAD_GUARD_V(false);
	return false;
}

Camera3D* Viewport::get_overridden_camera_3d() const
{
	ERR_READ_THREAD_GUARD_V(nullptr);
	ERR_FAIL_V(nullptr);
}

Camera3D* Viewport::get_override_camera_3d() const
{
	ERR_READ_THREAD_GUARD_V(nullptr);
	ERR_FAIL_V(nullptr);
}
#endif // DEBUG_ENABLED

void Viewport::set_disable_3d(bool p_disable)
{
	ERR_MAIN_THREAD_GUARD;
	disable_3d = p_disable;
	Renderer::viewport_set_disable_3d(viewport, disable_3d);
}

bool Viewport::is_3d_disabled() const
{
	ERR_READ_THREAD_GUARD_V(false);
	return disable_3d;
}

Ref<World3D> Viewport::get_world_3d() const
{
	ERR_READ_THREAD_GUARD_V(Ref<World3D>());
	return world_3d;
}

Ref<World3D> Viewport::find_world_3d() const
{
	ERR_READ_THREAD_GUARD_V(Ref<World3D>());
	if (own_world_3d.is_valid()) {
		return own_world_3d;
	}
	else if (world_3d.is_valid()) {
		return world_3d;
	}
	else if (parent) {
		return parent->find_world_3d();
	}
	else {
		return Ref<World3D>();
	}
}

void Viewport::_own_world_3d_changed()
{
	ERR_FAIL_COND(world_3d.is_null());
	ERR_FAIL_COND(own_world_3d.is_null());

	if (is_inside_tree()) {
		_propagate_exit_world_3d(this);
	}

	if (is_inside_tree()) {
		_propagate_enter_world_3d(this);
	}

	if (is_inside_tree()) {
		Renderer::viewport_set_scenario(viewport, find_world_3d()->get_scenario());
	}

	_update_audio_listener_3d();
}

bool Viewport::is_using_own_world_3d() const
{
	ERR_READ_THREAD_GUARD_V(false);
	return own_world_3d.is_valid();
}

#ifndef XR_DISABLED

bool Viewport::is_using_xr() const
{
	ERR_READ_THREAD_GUARD_V(false);
	return use_xr;
}
#endif // XR_DISABLED

void Viewport::set_scaling_3d_mode(Scaling3DMode p_scaling_3d_mode)
{
	ERR_MAIN_THREAD_GUARD;
	if (scaling_3d_mode == p_scaling_3d_mode) {
		return;
	}

	scaling_3d_mode = p_scaling_3d_mode;
	Renderer::viewport_set_scaling_3d_mode(viewport, (RSE::ViewportScaling3DMode)(int)p_scaling_3d_mode);
}

Viewport::Scaling3DMode Viewport::get_scaling_3d_mode() const
{
	ERR_READ_THREAD_GUARD_V(SCALING_3D_MODE_BILINEAR);
	return scaling_3d_mode;
}

void Viewport::set_scaling_3d_scale(float p_scaling_3d_scale)
{
	ERR_MAIN_THREAD_GUARD;
	// Clamp to reasonable values that are actually useful.
	// Values above 2.0 don't serve a practical purpose since the viewport
	// isn't displayed with mipmaps.
	scaling_3d_scale = CLAMP(p_scaling_3d_scale, 0.1, 2.0);

	Renderer::viewport_set_scaling_3d_scale(viewport, scaling_3d_scale);
}

float Viewport::get_scaling_3d_scale() const
{
	ERR_READ_THREAD_GUARD_V(0);
	return scaling_3d_scale;
}

void Viewport::set_fsr_sharpness(float p_fsr_sharpness)
{
	ERR_MAIN_THREAD_GUARD;
	if (fsr_sharpness == p_fsr_sharpness) {
		return;
	}

	if (p_fsr_sharpness < 0.0f) {
		p_fsr_sharpness = 0.0f;
	}

	fsr_sharpness = p_fsr_sharpness;
	Renderer::viewport_set_fsr_sharpness(viewport, p_fsr_sharpness);
}

float Viewport::get_fsr_sharpness() const
{
	ERR_READ_THREAD_GUARD_V(0);
	return fsr_sharpness;
}

void Viewport::set_texture_mipmap_bias(float p_texture_mipmap_bias)
{
	ERR_MAIN_THREAD_GUARD;
	if (texture_mipmap_bias == p_texture_mipmap_bias) {
		return;
	}

	texture_mipmap_bias = p_texture_mipmap_bias;
	Renderer::viewport_set_texture_mipmap_bias(viewport, p_texture_mipmap_bias);
}

float Viewport::get_texture_mipmap_bias() const
{
	ERR_READ_THREAD_GUARD_V(0);
	return texture_mipmap_bias;
}

void Viewport::set_anisotropic_filtering_level(AnisotropicFiltering p_anisotropic_filtering_level)
{
	ERR_MAIN_THREAD_GUARD;
	if (anisotropic_filtering_level == p_anisotropic_filtering_level) {
		return;
	}

	anisotropic_filtering_level = p_anisotropic_filtering_level;
	Renderer::viewport_set_anisotropic_filtering_level(
		viewport, (RSE::ViewportAnisotropicFiltering)(int)p_anisotropic_filtering_level);
}

Viewport::AnisotropicFiltering Viewport::get_anisotropic_filtering_level() const
{
	ERR_READ_THREAD_GUARD_V(ANISOTROPY_DISABLED);
	return anisotropic_filtering_level;
}

#endif // _3D_DISABLED

Viewport::~Viewport()
{
	// Erase itself from viewport textures.
	for (ViewportTexture* E : viewport_textures) {
		E->vp = nullptr;
	}
	if (world_2d.is_valid()) {
		world_2d->remove_viewport(this);
	}
	ERR_FAIL_NULL(Renderer::data);
	Renderer::free_rid(viewport);
}

void SubViewport::set_size(const Size2i& p_size)
{
	ERR_MAIN_THREAD_GUARD;
	_internal_set_size(p_size, _get_view_count());
}

void SubViewport::set_size_force(const Size2i& p_size)
{
	ERR_MAIN_THREAD_GUARD;
	// Use only for setting the size from the parent SubViewportContainer with enabled stretch mode.
	// Don't expose function to scripting.
	_internal_set_size(p_size, _get_view_count(), true);
}

Size2i SubViewport::get_size() const
{
	ERR_READ_THREAD_GUARD_V(Size2());
	return _get_size();
}

void SubViewport::set_view_count(const int p_view_count)
{
	ERR_MAIN_THREAD_GUARD;

	// Q: add `, _get_size_2d_override(), true` ?
	_internal_set_size(_get_size(), p_view_count);
}

int SubViewport::get_view_count() const
{
	ERR_READ_THREAD_GUARD_V(1);

	return _get_view_count();
}

void SubViewport::set_size_2d_override(const Size2i& p_size)
{
	ERR_MAIN_THREAD_GUARD;
	_set_size(_get_size(), _get_view_count(), p_size, true);
}

Size2i SubViewport::get_size_2d_override() const
{
	ERR_READ_THREAD_GUARD_V(Size2i());
	// Rounding will cause offset issues with the
	// exact positioning of subwindows, but changing the
	// type of size_2d_override would break compatibility.
	return Size2i((_get_size_2d_override() + Size2(0.5, 0.5)).floor());
}

void SubViewport::set_size_2d_override_stretch(bool p_enable)
{
	ERR_MAIN_THREAD_GUARD;
	if (p_enable == size_2d_override_stretch) {
		return;
	}

	size_2d_override_stretch = p_enable;
	_set_size(_get_size(), _get_view_count(), _get_size_2d_override(), true);
}

bool SubViewport::is_size_2d_override_stretch_enabled() const
{
	ERR_READ_THREAD_GUARD_V(false);
	return size_2d_override_stretch;
}

void SubViewport::set_update_mode(UpdateMode p_mode)
{
	ERR_MAIN_THREAD_GUARD;
	update_mode = p_mode;
	Renderer::viewport_set_update_mode(get_viewport_rid(), RSE::ViewportUpdateMode(p_mode));
}

SubViewport::UpdateMode SubViewport::get_update_mode() const
{
	ERR_READ_THREAD_GUARD_V(UPDATE_DISABLED);
	return update_mode;
}

void SubViewport::set_clear_mode(ClearMode p_mode)
{
	ERR_MAIN_THREAD_GUARD;
	clear_mode = p_mode;
	Renderer::viewport_set_clear_mode(get_viewport_rid(), RSE::ViewportClearMode(p_mode));
}

SubViewport::ClearMode SubViewport::get_clear_mode() const
{
	ERR_READ_THREAD_GUARD_V(CLEAR_MODE_ALWAYS);
	return clear_mode;
}

DisplayServerEnums::WindowID SubViewport::get_window_id() const
{
	ERR_READ_THREAD_GUARD_V(DisplayServerEnums::INVALID_WINDOW_ID);
	return DisplayServerEnums::INVALID_WINDOW_ID;
}

SubViewport::SubViewport()
{
	Renderer::viewport_set_size(
		get_viewport_rid(), get_size().width, get_size().height, get_view_count());
}

void Viewport::_sub_window_grab_focus(Window* p_window) {}

bool Viewport::_set_size(
	const Size2i& p_size, const int p_view_count, const Size2& p_size_2d_override, bool p_allocated)
{
	size = p_size;
	Renderer::viewport_set_size(viewport, p_size.width, p_size.height, p_view_count);
	return true;
}

void Viewport::set_input_as_handled() { local_input_handled = true; }

bool Viewport::is_input_handled() const { return local_input_handled; }

void Viewport::_camera_3d_set(Camera3D* p_camera)
{
	camera_3d = p_camera;
	Renderer::viewport_attach_camera(viewport, p_camera ? p_camera->get_camera() : RID());
}

bool Viewport::is_visible_subviewport() const { return false; }

void Viewport::gui_perform_drop_at(Vector2 const&, Control*) {}

Window* Viewport::get_base_window()
{
	Viewport* v = this;
	while (v) {
		if (Window* w = dynamic_cast<Window*>(v)) {
			return w;
		}
		v = v->get_parent_viewport();
	}
	return nullptr;
}

void SubViewport::_internal_set_size(Vector2i const& p_size, int p_view_count, bool p_force)
{
	_set_size(p_size, p_view_count, _get_size_2d_override(), p_force);
}

void SubViewport::_notification(int p_what)
{
	if (p_what == NOTIFICATION_ENTER_TREE) {
		Renderer::viewport_set_active(get_viewport_rid(), update_mode != UPDATE_DISABLED);
	} else if (p_what == NOTIFICATION_EXIT_TREE) {
		Renderer::viewport_set_active(get_viewport_rid(), false);
	}
}

void Viewport::_notification(int p_what)
{
	switch (p_what) {
	case NOTIFICATION_ENTER_TREE: {
		if (get_parent()) {
			parent = get_parent()->get_viewport();
			Renderer::viewport_set_parent_viewport(viewport, parent ? parent->get_viewport_rid() : RID());
		}
	} break;
	case NOTIFICATION_EXIT_TREE: {
		Renderer::viewport_set_parent_viewport(viewport, RID());
		parent = nullptr;
	} break;
	}
}

Viewport::Viewport()
{
	viewport = Renderer::viewport_create();
	world_2d.instantiate();
	world_2d->register_viewport(this);
	current_canvas = world_2d->get_canvas();
	Renderer::viewport_attach_canvas(viewport, current_canvas);
#ifndef _3D_DISABLED
	world_3d.instantiate();
	Renderer::viewport_set_scenario(viewport, world_3d->get_scenario());
#endif
	String vp_id = itos((uint64_t)(uintptr_t)this);
	input_group = "_vp_input" + vp_id;
	shortcut_input_group = "_vp_shortcut_input" + vp_id;
	unhandled_input_group = "_vp_unhandled_input" + vp_id;
	unhandled_key_input_group = "_vp_unhandled_key_input" + vp_id;
}

void Viewport::_push_text_input(String const&, bool) {}

void Viewport::_gui_update_mouse_over() {}

void Viewport::_gui_show_tooltip_at(Vector2i const&) {}

void Viewport::gui_release_focus() {}

void Viewport::_drop_mouse_focus() {}

void Viewport::_update_texture_repeat_changed(bool) {}

void Viewport::_update_texture_filter_changed(bool) {}

void Viewport::_refresh_texture_repeat_cache() const {}

void Viewport::_refresh_texture_filter_cache() const {}

void Viewport::_push_unhandled_input_internal(const InputEvent& p_event)
{
	if (p_event.type == InputEventType::KEY && !is_input_handled()) {
		SceneTree::_call_input_pause(
			unhandled_key_input_group, SceneTree::CALL_INPUT_TYPE_UNHANDLED_KEY_INPUT, p_event, this);
	}
	if (!is_input_handled()) {
		SceneTree::_call_input_pause(
			unhandled_input_group, SceneTree::CALL_INPUT_TYPE_UNHANDLED_INPUT, p_event, this);
	}
}

void Viewport::push_input(const InputEvent& p_event, bool p_local_coords)
{
	if (disable_input || disable_input_override || !is_inside_tree()) {
		return;
	}
	event_count++;
	local_input_handled = false;
	InputEvent ev = p_local_coords ? p_event : _make_input_local(p_event);

	SceneTree::_call_input_pause(input_group, SceneTree::CALL_INPUT_TYPE_INPUT, ev, this);
	if (is_input_handled()) {
		return;
	}
	SceneTree::_call_input_pause(
		shortcut_input_group, SceneTree::CALL_INPUT_TYPE_SHORTCUT_INPUT, ev, this);
	if (is_input_handled()) {
		return;
	}
	_push_unhandled_input_internal(ev);
}

void Viewport::_propagate_world_2d_changed(Node*) {}

void Viewport::_propagate_exit_world_3d(Node*) {}

void Viewport::_propagate_enter_world_3d(Node*) {}

void Viewport::_mouse_leave_viewport() {}

void Viewport::_update_mouse_over(Vector2 p_pos) {}

InputEvent Viewport::_make_input_local(const InputEvent& p_ev)
{
	return p_ev;
}

void Viewport::_gui_sort_roots() {}

void Viewport::_gui_set_drag_preview(Control*, Control*) {}

void Viewport::_gui_grab_click_focus(Control*) {}

Control* Viewport::_gui_find_control_at_pos(CanvasItem*, Vector2 const&, Transform2D const&)
{
	return nullptr;
}

void Viewport::_gui_control_grab_focus(Control*, bool) {}

void ViewportTexture::setup_local_to_scene() {}

Transform2D SubViewport::get_screen_transform_internal(bool p_include_canvas_transform) const
{
	return Transform2D();
}

Transform2D SubViewport::get_popup_base_transform() const { return Transform2D(); }

Viewport* SubViewport::get_section_root_viewport() const { return nullptr; }

bool SubViewport::is_attached_in_viewport() const { return false; }

// --- viewport.compat.inc ---

#ifndef DISABLE_DEPRECATED

#include "servers/display/display_server.h"

#ifndef XR_DISABLED
bool Viewport::_is_using_xr_115799() { return is_using_xr(); }
#endif

void Viewport::_bind_compatibility_methods() {}

#endif // DISABLE_DEPRECATED

#include "servers/display/display_server.h"
#include "servers/display/display_server.h"
#include "servers/display/display_server.h"

// Editor integration.

int Window::root_layout_direction = 0;

void Window::set_root_layout_direction(int p_root_dir) { root_layout_direction = p_root_dir; }

// Dynamic properties.

Window* Window::focused_window = nullptr;

void Window::set_title(const String& p_title) {}

String Window::get_title() const
{
	ERR_READ_THREAD_GUARD_V(String());
	return title;
}

String Window::get_displayed_title() const
{
	ERR_READ_THREAD_GUARD_V(String());
	return displayed_title;
}

Window::WindowInitialPosition Window::get_initial_position() const
{
	ERR_READ_THREAD_GUARD_V(WINDOW_INITIAL_POSITION_ABSOLUTE);
	return initial_position;
}

void Window::set_current_screen(int p_screen)
{
	ERR_MAIN_THREAD_GUARD;

	current_screen = p_screen;
	if (window_id == DisplayServerEnums::INVALID_WINDOW_ID) {
		return;
	}
	DisplayServer::window_set_current_screen(p_screen, window_id);
}

int Window::get_current_screen() const
{
	ERR_READ_THREAD_GUARD_V(0);

	if (window_id != DisplayServerEnums::INVALID_WINDOW_ID) {
		current_screen = DisplayServer::window_get_current_screen(window_id);
	}
	return current_screen;
}

void Window::set_position(const Point2i& p_position)
{
	ERR_MAIN_THREAD_GUARD;

	position = p_position;

	if (embedder) {
		embedder->_sub_window_update(this);

	}
	else if (window_id != DisplayServerEnums::INVALID_WINDOW_ID) {
		DisplayServer::window_set_position(p_position, window_id);
	}
}

Point2i Window::get_position() const
{
	ERR_READ_THREAD_GUARD_V(Point2i());

	return position;
}

void Window::move_to_center()
{
	ERR_MAIN_THREAD_GUARD;
	ERR_FAIL_COND(!is_inside_tree());

	Rect2 parent_rect;

	if (is_embedded()) {
		parent_rect = get_embedder()->get_visible_rect();
	}
	else {
		int parent_screen =
			DisplayServer::window_get_current_screen(get_window_id());
		parent_rect.position = DisplayServer::screen_get_position(parent_screen);
		parent_rect.size = DisplayServer::screen_get_size(parent_screen);
	}

	if (parent_rect != Rect2()) {
		set_position(parent_rect.position + (parent_rect.size - get_size()) / 2);
	}
}

void Window::set_size(const Size2i& p_size)
{
	ERR_MAIN_THREAD_GUARD;
#if defined(ANDROID_ENABLED)
	if (!get_parent() && is_inside_tree()) {
		// Can't set root window size on Android.
		return;
	}
#endif

	size = p_size;
	_update_window_size();
	_settings_changed();
}

Size2i Window::get_size() const
{
	ERR_READ_THREAD_GUARD_V(Size2i());
	return size;
}

void Window::reset_size()
{
	ERR_MAIN_THREAD_GUARD;
	set_size(Size2i());
}

Point2i Window::get_position_with_decorations() const
{
	ERR_READ_THREAD_GUARD_V(Point2i());
	if (window_id != DisplayServerEnums::INVALID_WINDOW_ID) {
		return DisplayServer::window_get_position_with_decorations(window_id);
	}
	if (visible && is_embedded() && !get_flag(Window::FLAG_BORDERLESS)) {
		Size2 border_offset;
		if (tc_embedded_border.is_valid()) {
			border_offset = tc_embedded_border->get_offset();
		}
		if (tc_embedded_unfocused_border.is_valid()) {
			border_offset = border_offset.max(tc_embedded_unfocused_border->get_offset());
		}
		return position - border_offset;
	}
	return position;
}

Size2i Window::get_size_with_decorations() const
{
	ERR_READ_THREAD_GUARD_V(Size2i());
	if (window_id != DisplayServerEnums::INVALID_WINDOW_ID) {
		return DisplayServer::window_get_size_with_decorations(window_id);
	}
	if (visible && is_embedded() && !get_flag(Window::FLAG_BORDERLESS)) {
		Size2 border_size;
		if (tc_embedded_border.is_valid()) {
			border_size = tc_embedded_border->get_minimum_size();
		}
		if (tc_embedded_unfocused_border.is_valid()) {
			border_size =
				border_size.max(tc_embedded_unfocused_border->get_minimum_size());
		}
		return size + border_size;
	}
	return size;
}

Size2i Window::_clamp_limit_size(const Size2i& p_limit_size)
{
	// Force window limits to respect size limitations of rendering server.
	Size2i max_window_size = Renderer::get_maximum_viewport_size();
	if (max_window_size != Size2i()) {
		return p_limit_size.clamp(Vector2i(), max_window_size);
	}
	else {
		return p_limit_size.maxi(0);
	}
}

void Window::_validate_limit_size()
{
	// When max_size is invalid, max_size_used falls back to respect size limitations of rendering
	// server.
	bool max_size_valid =
		(max_size.x > 0 || max_size.y > 0) && max_size.x >= min_size.x && max_size.y >= min_size.y;
	max_size_used = max_size_valid ? max_size : Renderer::get_maximum_viewport_size();
}

void Window::set_max_size(const Size2i& p_max_size)
{
	ERR_MAIN_THREAD_GUARD;
#if defined(ANDROID_ENABLED)
	if (!get_parent() && is_inside_tree()) {
		// Can't set root window size on Android.
		return;
	}
#endif
	Size2i max_size_clamped = _clamp_limit_size(p_max_size);
	if (max_size == max_size_clamped) {
		return;
	}
	max_size = max_size_clamped;

	_validate_limit_size();
	_update_window_size();
}

Size2i Window::get_max_size() const
{
	ERR_READ_THREAD_GUARD_V(Size2i());
	return max_size;
}

void Window::set_min_size(const Size2i& p_min_size)
{
	ERR_MAIN_THREAD_GUARD;
#if defined(ANDROID_ENABLED)
	if (!get_parent() && is_inside_tree()) {
		// Can't set root window size on Android.
		return;
	}
#endif
	Size2i min_size_clamped = _clamp_limit_size(p_min_size);
	if (min_size == min_size_clamped) {
		return;
	}
	min_size = min_size_clamped;

	_validate_limit_size();
	_update_window_size();
}

Size2i Window::get_min_size() const
{
	ERR_READ_THREAD_GUARD_V(Size2i());
	return min_size;
}

void Window::set_mode(Mode p_mode)
{
	ERR_MAIN_THREAD_GUARD;
	mode = p_mode;

	if (embedder) {
		embedder->_sub_window_update(this);

	}
	else if (window_id != DisplayServerEnums::INVALID_WINDOW_ID) {
		DisplayServer::window_set_mode(
			DisplayServerEnums::WindowMode(p_mode), window_id);
	}
}

Window::Mode Window::get_mode() const
{
	ERR_READ_THREAD_GUARD_V(MODE_WINDOWED);
	if (window_id != DisplayServerEnums::INVALID_WINDOW_ID) {
		mode = (Mode)DisplayServer::window_get_mode(window_id);
	}
	return mode;
}

void Window::set_fullscreen_shortcut_enabled(bool p_enabled)
{
	fullscreen_shortcut_enabled = p_enabled;
}

bool Window::is_fullscreen_shortcut_enabled() const { return fullscreen_shortcut_enabled; }

void Window::set_flag(Flags p_flag, bool p_enabled)
{
	ERR_MAIN_THREAD_GUARD;
	ERR_FAIL_INDEX(p_flag, FLAG_MAX);
	flags[p_flag] = p_enabled;

	if (p_flag == FLAG_TRANSPARENT) {
		set_transparent_background(p_enabled);
	}

	if (embedder) {
		embedder->_sub_window_update(this);
	}
	else if (window_id != DisplayServerEnums::INVALID_WINDOW_ID) {
		if (!is_in_edited_scene_root()) {
			DisplayServer::window_set_flag(
				DisplayServerEnums::WindowFlags(p_flag), p_enabled, window_id);
		}
	}
}

bool Window::get_flag(Flags p_flag) const
{
	ERR_READ_THREAD_GUARD_V(false);
	ERR_FAIL_INDEX_V(p_flag, FLAG_MAX, false);
	if (window_id != DisplayServerEnums::INVALID_WINDOW_ID) {
		if (!is_in_edited_scene_root()) {
			flags[p_flag] = DisplayServer::window_get_flag(
				DisplayServerEnums::WindowFlags(p_flag), window_id);
		}
	}
	return flags[p_flag];
}

bool Window::is_popup() const
{
	return (get_flag(Window::FLAG_POPUP) && get_flag(Window::FLAG_NO_FOCUS)) ||
		   get_flag(Window::FLAG_MOUSE_PASSTHROUGH);
}

void Window::set_hdr_output_requested(bool p_requested)
{
	ERR_MAIN_THREAD_GUARD;

	hdr_output_requested = p_requested;

	if (window_id != DisplayServerEnums::INVALID_WINDOW_ID) {
		DisplayServer::window_request_hdr_output(hdr_output_requested, window_id);
	}

	_update_viewport_for_hdr_output();
}

bool Window::is_hdr_output_requested() const
{
	ERR_READ_THREAD_GUARD_V(false);

	if (window_id != DisplayServerEnums::INVALID_WINDOW_ID) {
		hdr_output_requested =
			DisplayServer::window_is_hdr_output_requested(window_id);
	}

	return hdr_output_requested;
}

float Window::get_output_max_linear_value() const
{
	ERR_READ_THREAD_GUARD_V(1.0f);

	if (window_id != DisplayServerEnums::INVALID_WINDOW_ID) {
		return DisplayServer::window_get_output_max_linear_value(window_id);
	}

	return 1.0f;
}

bool Window::is_maximize_allowed() const
{
	ERR_READ_THREAD_GUARD_V(false);
	if (window_id != DisplayServerEnums::INVALID_WINDOW_ID) {
		return DisplayServer::window_is_maximize_allowed(window_id);
	}
	return true;
}

void Window::request_attention()
{
	ERR_MAIN_THREAD_GUARD;
	if (window_id != DisplayServerEnums::INVALID_WINDOW_ID) {
		DisplayServer::window_request_attention(window_id);
	}
}

void Window::set_taskbar_progress_value(float p_value)
{
	ERR_MAIN_THREAD_GUARD;
	if (window_id != DisplayServerEnums::INVALID_WINDOW_ID) {
		DisplayServer::window_set_taskbar_progress_value(p_value, window_id);
	}
}

void Window::set_taskbar_progress_state(DisplayServerEnums::ProgressState p_state)
{
	ERR_MAIN_THREAD_GUARD;
	if (window_id != DisplayServerEnums::INVALID_WINDOW_ID) {
		DisplayServer::window_set_taskbar_progress_state(p_state);
	}
}

#ifndef DISABLE_DEPRECATED
void Window::move_to_foreground()
{
	WARN_DEPRECATED_MSG(
		R"*(The "move_to_foreground()" method is deprecated, use "grab_focus()" instead.)*");
	grab_focus();
}
#endif // DISABLE_DEPRECATED

bool Window::can_draw() const
{
	ERR_READ_THREAD_GUARD_V(false);
	if (!is_inside_tree()) {
		return false;
	}
	if (window_id != DisplayServerEnums::INVALID_WINDOW_ID) {
		return DisplayServer::window_can_draw(window_id);
	}

	return visible;
}

void Window::set_ime_active(bool p_active)
{
	ERR_MAIN_THREAD_GUARD;
	if (window_id != DisplayServerEnums::INVALID_WINDOW_ID) {
		DisplayServer::window_set_ime_active(p_active, window_id);
	}
}

void Window::set_ime_position(const Point2i& p_pos)
{
	ERR_MAIN_THREAD_GUARD;
	if (window_id != DisplayServerEnums::INVALID_WINDOW_ID) {
		DisplayServer::window_set_ime_position(p_pos, window_id);
	}
}

bool Window::is_embedded() const
{
	ERR_READ_THREAD_GUARD_V(false);
	return get_embedder() != nullptr;
}

bool Window::is_in_edited_scene_root() const
{
	ERR_READ_THREAD_GUARD_V(false);
#ifdef TOOLS_ENABLED
	return is_part_of_edited_scene();
#else
	return false;
#endif
}

void Window::_update_from_window()
{
	ERR_FAIL_COND(window_id == DisplayServerEnums::INVALID_WINDOW_ID);
	mode = (Mode)DisplayServer::window_get_mode(window_id);
	for (int i = 0; i < FLAG_MAX; i++) {
		flags[i] = DisplayServer::window_get_flag(
			DisplayServerEnums::WindowFlags(i), window_id);
	}
}

void Window::_clear_window()
{
	ERR_FAIL_COND(window_id == DisplayServerEnums::INVALID_WINDOW_ID);

	bool had_focus = has_focus();

	if (DisplayServer::has_feature(
			DisplayServerEnums::FEATURE_SELF_FITTING_WINDOWS)) {
		float win_scale = DisplayServer::window_get_scale(window_id);

		Size2i adjusted_size = Size2i(size.width / win_scale, size.height / win_scale);
		Size2i adjusted_pos = Size2i(position.x / win_scale, position.y / win_scale);

		_rect_changed_callback(Rect2i(adjusted_pos, adjusted_size));
	}

	if (transient_parent && transient_parent->window_id != DisplayServerEnums::INVALID_WINDOW_ID) {
		DisplayServer::window_set_transient(
			window_id, DisplayServerEnums::INVALID_WINDOW_ID);
	}

	for (const Window* E : transient_children) {
		if (E->window_id != DisplayServerEnums::INVALID_WINDOW_ID) {
			DisplayServer::window_set_transient(
				E->window_id, DisplayServerEnums::INVALID_WINDOW_ID);
		}
	}

	_update_from_window();

	DisplayServer::delete_sub_window(window_id);
	window_id = DisplayServerEnums::INVALID_WINDOW_ID;

	// If closing window was focused and has a parent, return focus.
	if (had_focus && transient_parent) {
		transient_parent->grab_focus();
	}

	_update_viewport_size();
	Renderer::viewport_set_update_mode(
		get_viewport_rid(), RSE::VIEWPORT_UPDATE_DISABLED);

	if (transient && transient_to_focused) {
		_clear_transient();
	}
}

void Window::_rect_changed_callback(const Rect2i& p_callback)
{
	// we must always accept this as the truth
	if (size == p_callback.size && position == p_callback.position) {
		return;
	}

	if (position != p_callback.position) {
		position = p_callback.position;
		_propagate_window_notification(this, NOTIFICATION_WM_POSITION_CHANGED);
	}

	if (size != p_callback.size) {
		size = p_callback.size;
		_update_viewport_size();
	}
	if (window_id != DisplayServerEnums::INVALID_WINDOW_ID &&
		!DisplayServer::has_feature(
			DisplayServerEnums::FEATURE_SELF_FITTING_WINDOWS)) {
		Vector2 sz_out =
			DisplayServer::window_get_size_with_decorations(window_id);
		Vector2 pos_out =
			DisplayServer::window_get_position_with_decorations(window_id);
		Vector2 sz_in = DisplayServer::window_get_size(window_id);
		Vector2 pos_in = DisplayServer::window_get_position(window_id);
		AccessibilityServer::set_window_rect(
			window_id, Rect2(pos_out, sz_out), Rect2(pos_in, sz_in));
	}
	queue_accessibility_update();
}

void Window::update_mouse_cursor_state()
{
	ERR_MAIN_THREAD_GUARD;
	// Update states based on mouse cursor position.
	// This includes updated mouse_enter or mouse_exit signals or the current mouse cursor shape.
	// These details are set in Viewport::_gui_input_event. To instantly
	// see the changes in the viewport, we need to trigger a mouse motion event.
	// This function should be called whenever scene tree changes affect the mouse cursor.
	InputEvent mm = InputEvent::make_mouse_motion();
	Vector2 pos = get_mouse_position();
	Transform2D xform = get_global_canvas_transform().affine_inverse();
	mm.mouse_motion.position = pos;
	mm.mouse_motion.global_position = xform.xform(pos);
	mm.device = InputEvent::DEVICE_ID_INTERNAL;
	push_input(mm, true);
}

void Window::show()
{
	ERR_MAIN_THREAD_GUARD;
	set_visible(true);
}

void Window::hide()
{
	ERR_MAIN_THREAD_GUARD;
	set_visible(false);
}

void Window::_accessibility_activate()
{
	_accessibility_notify_enter(this);
	if (!get_embedder()) {
		AccessibilityServer::window_activation_completed(get_window_id());
	}
}

void Window::_accessibility_deactivate()
{
	_accessibility_notify_exit(this);
	if (!get_embedder()) {
		AccessibilityServer::window_deactivation_completed(get_window_id());
	}
}

void Window::_clear_transient()
{
	if (transient_parent) {
		if (transient_parent->window_id != DisplayServerEnums::INVALID_WINDOW_ID &&
			window_id != DisplayServerEnums::INVALID_WINDOW_ID) {
			DisplayServer::window_set_transient(
				window_id, DisplayServerEnums::INVALID_WINDOW_ID);
		}
		transient_parent->transient_children.erase(this);
		if (transient_parent->exclusive_child == this) {
			transient_parent->exclusive_child = nullptr;
		}
		transient_parent = nullptr;
	}
}

void Window::_set_transient_exclusive_child(bool p_clear_invalid)
{
	if (exclusive && visible && is_inside_tree()) {
		if (!is_in_edited_scene_root()) {
			// Transient parent has another exclusive child.
			if (transient_parent->exclusive_child && transient_parent->exclusive_child != this) {
				ERR_PRINT(vformat("Attempting to make child window exclusive, but the parent "
								  "window already has another exclusive child. This window, "
								  "parent window, and current exclusive child window"));
			}
			transient_parent->exclusive_child = this;
		}
	}
	else if (p_clear_invalid) {
		if (transient_parent->exclusive_child == this) {
			transient_parent->exclusive_child = nullptr;
		}
	}
}

void Window::set_transient(bool p_transient)
{
	ERR_MAIN_THREAD_GUARD;
	if (transient == p_transient) {
		return;
	}

	transient = p_transient;

	if (!is_inside_tree()) {
		return;
	}

	if (transient) {
		if (!transient_to_focused) {
			_make_transient();
		}
	}
	else {
		_clear_transient();
	}
}

bool Window::is_transient() const { return transient; }

void Window::set_transient_to_focused(bool p_transient_to_focused)
{
	ERR_MAIN_THREAD_GUARD;
	if (transient_to_focused == p_transient_to_focused) {
		return;
	}

	transient_to_focused = p_transient_to_focused;
}

bool Window::is_transient_to_focused() const
{
	ERR_READ_THREAD_GUARD_V(false);
	return transient_to_focused;
}

void Window::set_exclusive(bool p_exclusive)
{
	ERR_MAIN_THREAD_GUARD;
	if (exclusive == p_exclusive) {
		return;
	}

	exclusive = p_exclusive;

	if (!embedder && window_id != DisplayServerEnums::INVALID_WINDOW_ID) {
		if (is_in_edited_scene_root()) {
			DisplayServer::window_set_exclusive(window_id, false);
		}
		else {
			DisplayServer::window_set_exclusive(window_id, exclusive);
		}
	}

	if (transient_parent) {
		_set_transient_exclusive_child(true);
	}
}

bool Window::is_exclusive() const
{
	ERR_READ_THREAD_GUARD_V(false);
	return exclusive;
}

bool Window::is_visible() const
{
	ERR_READ_THREAD_GUARD_V(false);
	return visible;
}

Size2i Window::_clamp_window_size(const Size2i& p_size)
{
	Size2i window_size_clamped = p_size;
	Size2 minsize = get_clamped_minimum_size();
	window_size_clamped = window_size_clamped.max(minsize);

	if (max_size_used != Size2i()) {
		window_size_clamped = window_size_clamped.min(max_size_used);
	}

	return window_size_clamped;
}

void Window::_update_window_size()
{
	Size2i size_limit = get_clamped_minimum_size();
	if (!embedder && window_id != DisplayServerEnums::INVALID_WINDOW_ID && keep_title_visible) {
		Size2i title_size =
			DisplayServer::window_get_title_size(displayed_title, window_id);
		size_limit = size_limit.max(title_size);
	}

	size = size.max(size_limit);

	bool reset_min_first = false;

	if (max_size_used != Size2i()) {
		// Force window size to respect size limitations of max_size_used.
		size = size.min(max_size_used);

		if (size_limit.x > max_size_used.x) {
			size_limit.x = max_size_used.x;
			reset_min_first = true;
		}
		if (size_limit.y > max_size_used.y) {
			size_limit.y = max_size_used.y;
			reset_min_first = true;
		}
	}

	if (embedder) {
		size = size.maxi(1);

		embedder->_sub_window_update(this);
	}
	else if (window_id != DisplayServerEnums::INVALID_WINDOW_ID) {
		// When main window embedded in the editor, we can't resize the main window.
		if (window_id != DisplayServerEnums::MAIN_WINDOW_ID ||
			!Engine::is_embedded_in_editor()) {
			if (reset_min_first && wrap_controls) {
				// Avoid an error if setting max_size to a value between min_size and the previous
				// size_limit.
				DisplayServer::window_set_min_size(Size2i(), window_id);
			}

			DisplayServer::window_set_max_size(max_size_used, window_id);
			DisplayServer::window_set_min_size(size_limit, window_id);
			DisplayServer::window_set_size(size, window_id);
		}
		else if (Engine::is_embedded_in_editor()) {
			size = DisplayServer::window_get_size(window_id); // Reset size.
		}
	}

	// update the viewport
	_update_viewport_size();
}

void Window::set_force_native(bool p_force_native)
{
	if (force_native == p_force_native) {
		return;
	}
	if (is_visible() && !is_in_edited_scene_root()) {
		ERR_FAIL_MSG("Can't change \"force_native\" while a window is displayed. Consider hiding "
					 "window before changing this value.");
	}
	if (window_id == DisplayServerEnums::MAIN_WINDOW_ID) {
		return;
	}
	force_native = p_force_native;
	if (!is_in_edited_scene_root() && is_inside_tree() &&
		SceneTree::get_root()->is_embedding_subwindows()) {
		set_embedding_subwindows(force_native);
	}
}

bool Window::get_force_native() const { return force_native; }

Viewport* Window::get_embedder() const
{
	ERR_READ_THREAD_GUARD_V(nullptr);
	if (force_native &&
		DisplayServer::has_feature(DisplayServerEnums::FEATURE_SUBWINDOWS) &&
		!is_in_edited_scene_root()) {
		return nullptr;
	}

	Viewport* vp = get_parent_viewport();

	while (vp) {
		if (vp->is_embedding_subwindows()) {
			return vp;
		}

		if (vp->get_parent()) {
			vp = vp->get_parent()->get_viewport();
		}
		else {
			vp = nullptr;
		}
	}
	return nullptr;
}

RID Window::get_accessibility_element() const
{
	if (!visible || is_part_of_edited_scene()) {
		return RID();
	}
	if (get_embedder() || is_popup()) {
		return Node::get_accessibility_element();
	}
	else if (window_id != DisplayServerEnums::INVALID_WINDOW_ID) {
		return AccessibilityServer::get_window_root(window_id);
	}
	else {
		return RID();
	}
}

RID Window::get_focused_accessibility_element() const
{
	if (window_id == DisplayServerEnums::MAIN_WINDOW_ID) {
		if (get_child_count() > 0) {
			return get_child(0)->get_focused_accessibility_element(); // Try scene tree root node.
		}
	}
	return Node::get_focused_accessibility_element();
}

String Window::_get_accessibility_name() const
{
	if (accessibility_name.is_empty()) {
		return displayed_title;
	}
	else {
		return accessibility_name;
	}
}

Transform2D Window::get_accessibility_transform() const
{
	if (is_inside_tree() && get_parent()) {
		Transform2D parent_tr = get_parent()->get_accessibility_transform();
		Transform2D window_tr;
		if (window_id == DisplayServerEnums::INVALID_WINDOW_ID) {
			window_tr.set_origin(position);
		}
		else {
			Window* np = get_non_popup_window();
			if (np) {
				window_tr.set_origin(get_position() - np->get_position());
			}
		}
		window_tr.set_scale(Vector2(1.f, 1.f) * get_content_scale_factor());
		return parent_tr.affine_inverse() * window_tr;
	}
	else {
		return Transform2D();
	}
}

void Window::set_content_scale_size(const Size2i& p_size)
{
	ERR_MAIN_THREAD_GUARD;
	ERR_FAIL_COND(p_size.x < 0);
	ERR_FAIL_COND(p_size.y < 0);
	content_scale_size = p_size;
	_update_viewport_size();
}

Size2i Window::get_content_scale_size() const
{
	ERR_READ_THREAD_GUARD_V(Size2i());
	return content_scale_size;
}

void Window::set_content_scale_mode(ContentScaleMode p_mode)
{
	ERR_MAIN_THREAD_GUARD;
	content_scale_mode = p_mode;
	_update_viewport_size();
}

Window::ContentScaleMode Window::get_content_scale_mode() const
{
	ERR_READ_THREAD_GUARD_V(CONTENT_SCALE_MODE_DISABLED);
	return content_scale_mode;
}

void Window::set_content_scale_aspect(ContentScaleAspect p_aspect)
{
	ERR_MAIN_THREAD_GUARD;

	content_scale_aspect = p_aspect;
	_update_viewport_size();
}

Window::ContentScaleAspect Window::get_content_scale_aspect() const
{
	ERR_READ_THREAD_GUARD_V(CONTENT_SCALE_ASPECT_IGNORE);
	return content_scale_aspect;
}

void Window::set_content_scale_stretch(ContentScaleStretch p_stretch)
{
	content_scale_stretch = p_stretch;
	_update_viewport_size();
}

Window::ContentScaleStretch Window::get_content_scale_stretch() const
{
	return content_scale_stretch;
}

void Window::set_keep_title_visible(bool p_title_visible)
{
	if (keep_title_visible == p_title_visible) {
		return;
	}
	keep_title_visible = p_title_visible;
	if (window_id != DisplayServerEnums::INVALID_WINDOW_ID) {
		_update_window_size();
	}
}

bool Window::get_keep_title_visible() const { return keep_title_visible; }

void Window::set_content_scale_factor(real_t p_factor)
{
	ERR_MAIN_THREAD_GUARD;
	ERR_FAIL_COND(p_factor <= 0);
	content_scale_factor = p_factor;
	_update_viewport_size();
}

real_t Window::get_content_scale_factor() const
{
	ERR_READ_THREAD_GUARD_V(0);
	return content_scale_factor;
}

void Window::set_nonclient_area(const Rect2i& p_rect)
{
	ERR_MAIN_THREAD_GUARD;
	nonclient_area = p_rect;
}

Rect2i Window::get_nonclient_area() const { return nonclient_area; }

DisplayServerEnums::WindowID Window::get_window_id() const
{
	ERR_READ_THREAD_GUARD_V(DisplayServerEnums::INVALID_WINDOW_ID);
	if (get_embedder()) {
#ifdef TOOLS_ENABLED
		if (is_part_of_edited_scene()) {
			return DisplayServerEnums::MAIN_WINDOW_ID;
		}
#endif
		return parent->get_window_id();
	}
	return window_id;
}

void Window::set_mouse_passthrough_polygon(const Vector<Vector2>& p_region)
{
	ERR_MAIN_THREAD_GUARD;
	mpath = p_region;
	if (window_id == DisplayServerEnums::INVALID_WINDOW_ID) {
		return;
	}
	DisplayServer::window_set_mouse_passthrough(mpath, window_id);
}

Vector<Vector2> Window::get_mouse_passthrough_polygon() const { return mpath; }

void Window::set_wrap_controls(bool p_enable)
{
	ERR_MAIN_THREAD_GUARD;
	wrap_controls = p_enable;

	if (!is_inside_tree()) {
		return;
	}

	if (updating_child_controls) {
		_update_child_controls();
	}
	else {
		_update_window_size();
	}
}

void Window::child_controls_changed() {}

bool Window::is_wrapping_controls() const
{
	ERR_READ_THREAD_GUARD_V(false);
	return wrap_controls;
}

void Window::_update_viewport_for_hdr_output()
{
	// If HDR output is enabled, we need to enable HDR 2D rendering as well.
	// This is required to get the correct dynamic range for the final output.
	// We only need to do this if the viewport is not already set up for HDR 2D rendering.

	if (!is_using_hdr_2d()) {
		Renderer::viewport_set_use_hdr_2d(viewport, hdr_output_requested);
	}
}

void Window::_update_child_controls()
{
	if (!updating_child_controls) {
		return;
	}

	_update_window_size();

	updating_child_controls = false;
}

bool Window::_can_consume_input_events() const { return exclusive_child == nullptr; }

void Window::_window_input_text(const String& p_text, bool p_emit_signal)
{
	_push_text_input(p_text, p_emit_signal);
}

Viewport* Window::get_parent_viewport() const
{
	ERR_READ_THREAD_GUARD_V(nullptr);
	if (get_parent()) {
		return get_parent()->get_viewport();
	}
	else {
		return nullptr;
	}
}

Window* Window::get_non_popup_window() const
{
	Window* w = const_cast<Window*>(this);
	while (w && w->is_popup()) {
		w = w->get_parent_visible_window();
	}
	return w;
}

void Window::popup(const Rect2i& p_screen_rect) {}

void Window::popup_on_parent(const Rect2i& p_parent_rect)
{
	ERR_MAIN_THREAD_GUARD;
	ERR_FAIL_COND(!is_inside_tree());
	ERR_FAIL_COND_MSG(
		window_id == DisplayServerEnums::MAIN_WINDOW_ID, "Can't popup the main window.");

	if (!is_embedded()) {
		Window* window = get_parent_visible_window();

		if (!window) {
			popup(p_parent_rect);
		}
		else {
			popup(Rect2i(window->get_position() + p_parent_rect.position, p_parent_rect.size));
		}
	}
	else {
		popup(p_parent_rect);
	}
}

bool Window::_try_parent_dialog(Node* p_from_node)
{
	ERR_FAIL_NULL_V(p_from_node, false);
	ERR_FAIL_COND_V_MSG(is_inside_tree(), false,
		"Attempting to parent and popup a dialog that already has a parent.");

	Window* w = p_from_node->get_last_exclusive_window();
	if (w && w != this) {
		w->add_child(this);
		return true;
	}
	return false;
}

void Window::popup_centered(const Size2i& p_minsize) {}

void Window::popup_centered_ratio(float p_ratio) {}

void Window::popup_centered_clamped(const Size2i& p_size, float p_fallback_ratio) {}

void Window::popup_exclusive(Node* p_from_node, const Rect2i& p_screen_rect)
{
	if (_try_parent_dialog(p_from_node)) {
		popup(p_screen_rect);
	}
}

void Window::popup_exclusive_on_parent(Node* p_from_node, const Rect2i& p_parent_rect)
{
	if (_try_parent_dialog(p_from_node)) {
		popup_on_parent(p_parent_rect);
	}
}

void Window::popup_exclusive_centered_ratio(Node* p_from_node, float p_ratio)
{
	if (_try_parent_dialog(p_from_node)) {
		popup_centered_ratio(p_ratio);
	}
}

void Window::popup_exclusive_centered_clamped(
	Node* p_from_node, const Size2i& p_size, float p_fallback_ratio)
{
	if (_try_parent_dialog(p_from_node)) {
		popup_centered_clamped(p_size, p_fallback_ratio);
	}
}

Rect2i Window::fit_rect_in_parent(Rect2i p_rect, const Rect2i& p_parent_rect) const
{
	ERR_READ_THREAD_GUARD_V(Rect2i());
	Size2i limit = p_parent_rect.size;
	if (p_rect.position.x + p_rect.size.x > limit.x) {
		p_rect.position.x = limit.x - p_rect.size.x;
	}
	if (p_rect.position.y + p_rect.size.y > limit.y) {
		p_rect.position.y = limit.y - p_rect.size.y;
	}

	if (p_rect.position.x < 0) {
		p_rect.position.x = 0;
	}

	int title_height = get_flag(Window::FLAG_BORDERLESS) ? 0 : tc_title_height;

	if (p_rect.position.y < title_height) {
		p_rect.position.y = title_height;
	}

	return p_rect;
}

Size2 Window::get_contents_minimum_size() const
{
	ERR_READ_THREAD_GUARD_V(Size2());
	return _get_contents_minimum_size();
}

Size2 Window::get_clamped_minimum_size() const
{
	ERR_READ_THREAD_GUARD_V(Size2());
	if (!wrap_controls) {
		return min_size;
	}

	return min_size.max(get_contents_minimum_size() * get_content_scale_factor());
}

void Window::grab_focus()
{
	ERR_MAIN_THREAD_GUARD;
	if (embedder) {
		embedder->_sub_window_grab_focus(this);
	}
	else if (window_id != DisplayServerEnums::INVALID_WINDOW_ID) {
		DisplayServer::window_move_to_foreground(window_id);
	}
}

bool Window::has_focus() const
{
	ERR_READ_THREAD_GUARD_V(false);
	if (window_id != DisplayServerEnums::INVALID_WINDOW_ID) {
		return DisplayServer::window_is_focused(window_id);
	}
	return focused;
}

bool Window::has_focus_or_active_popup() const
{
	ERR_READ_THREAD_GUARD_V(false);
	if (window_id != DisplayServerEnums::INVALID_WINDOW_ID) {
		return DisplayServer::window_is_focused(window_id) ||
			   (DisplayServer::window_get_active_popup() == window_id);
	}
	return focused;
}

void Window::start_drag()
{
	ERR_MAIN_THREAD_GUARD;
	if (window_id != DisplayServerEnums::INVALID_WINDOW_ID) {
		DisplayServer::window_start_drag(window_id);
	}
	else if (embedder) {
		embedder->_window_start_drag(this);
	}
}

void Window::start_resize(DisplayServerEnums::WindowResizeEdge p_edge)
{
	ERR_MAIN_THREAD_GUARD;
	if (get_flag(FLAG_RESIZE_DISABLED)) {
		return;
	}
	if (window_id != DisplayServerEnums::INVALID_WINDOW_ID) {
		DisplayServer::window_start_resize(p_edge, window_id);
	}
	else if (embedder) {
		switch (p_edge) {
		case DisplayServerEnums::WINDOW_EDGE_TOP_LEFT: {
			embedder->_window_start_resize(Viewport::SUB_WINDOW_RESIZE_TOP_LEFT, this);
		} break;
		case DisplayServerEnums::WINDOW_EDGE_TOP: {
			embedder->_window_start_resize(Viewport::SUB_WINDOW_RESIZE_TOP, this);
		} break;
		case DisplayServerEnums::WINDOW_EDGE_TOP_RIGHT: {
			embedder->_window_start_resize(Viewport::SUB_WINDOW_RESIZE_TOP_RIGHT, this);
		} break;
		case DisplayServerEnums::WINDOW_EDGE_LEFT: {
			embedder->_window_start_resize(Viewport::SUB_WINDOW_RESIZE_LEFT, this);
		} break;
		case DisplayServerEnums::WINDOW_EDGE_RIGHT: {
			embedder->_window_start_resize(Viewport::SUB_WINDOW_RESIZE_RIGHT, this);
		} break;
		case DisplayServerEnums::WINDOW_EDGE_BOTTOM_LEFT: {
			embedder->_window_start_resize(Viewport::SUB_WINDOW_RESIZE_BOTTOM_LEFT, this);
		} break;
		case DisplayServerEnums::WINDOW_EDGE_BOTTOM: {
			embedder->_window_start_resize(Viewport::SUB_WINDOW_RESIZE_BOTTOM, this);
		} break;
		case DisplayServerEnums::WINDOW_EDGE_BOTTOM_RIGHT: {
			embedder->_window_start_resize(Viewport::SUB_WINDOW_RESIZE_BOTTOM_RIGHT, this);
		} break;
		default:
			break;
		}
	}
}

Rect2i Window::get_usable_parent_rect() const
{
	ERR_READ_THREAD_GUARD_V(Rect2i());
	ERR_FAIL_COND_V(!is_inside_tree(), Rect2());
	Rect2i parent_rect;
	if (is_embedded()) {
		parent_rect = get_embedder()->get_visible_rect();
	}
	else {
		const Window* w = is_visible() ? this : get_parent_visible_window();
		// find a parent that can contain us
		ERR_FAIL_NULL_V(w, Rect2());

		parent_rect = DisplayServer::screen_get_usable_rect(
			DisplayServer::window_get_current_screen(w->get_window_id()));
	}
	return parent_rect;
}

void Window::set_accessibility_description(const String& p_description)
{
	ERR_MAIN_THREAD_GUARD;
	if (accessibility_description != p_description) {
		accessibility_description = p_description;
		queue_accessibility_update();
	}
}

void Window::accessibility_announcement(const String& p_announcement)
{
	ERR_MAIN_THREAD_GUARD;
	announcement = p_announcement;
	queue_accessibility_update();
}

void Window::add_child_notify(Node* p_child)
{
	if (is_inside_tree() && wrap_controls) {
		child_controls_changed();
	}
}

void Window::remove_child_notify(Node* p_child)
{
	if (is_inside_tree() && wrap_controls) {
		child_controls_changed();
	}
}

// Theming.

void Window::set_theme_owner_node(Node* p_node)
{
	ERR_MAIN_THREAD_GUARD;
	theme_owner->set_owner_node(p_node);
}

Node* Window::get_theme_owner_node() const
{
	ERR_READ_THREAD_GUARD_V(nullptr);
	return theme_owner->get_owner_node();
}

bool Window::has_theme_owner_node() const
{
	ERR_READ_THREAD_GUARD_V(false);
	return theme_owner->has_owner_node();
}

void Window::set_theme_context(ThemeContext* p_context, bool p_propagate)
{
	ERR_MAIN_THREAD_GUARD;
	theme_owner->set_owner_context(p_context, p_propagate);
}

Ref<Theme> Window::get_theme() const
{
	ERR_READ_THREAD_GUARD_V(Ref<Theme>());
	return theme;
}

void Window::_theme_changed()
{
	if (is_inside_tree()) {
		theme_owner->propagate_theme_changed(this, this, true, false);
	}
}

void Window::_invalidate_theme_cache()
{
	theme_icon_cache.clear();
	theme_style_cache.clear();
	theme_font_cache.clear();
	theme_font_size_cache.clear();
	theme_color_cache.clear();
	theme_constant_cache.clear();
}

void Window::_update_embedded_window()
{
	if (!updating_embedded_window) {
		return;
	}

	if (embedder) {
		embedder->_sub_window_update(this);
	};

	updating_embedded_window = false;
}

String Window::get_theme_type_variation() const
{
	ERR_READ_THREAD_GUARD_V(String());
	return theme_type_variation;
}

/// Theme property lookup.

#ifdef TOOLS_ENABLED
Ref<Texture2D> Window::get_editor_theme_icon(const String& p_name) const
{
	return get_theme_icon(p_name, SNAME("EditorIcons"));
}
#endif

void Window::add_theme_font_size_override(const String& p_name, int p_font_size)
{
	ERR_MAIN_THREAD_GUARD;
	theme_font_size_override[p_name] = p_font_size;
	_notify_theme_override_changed();
}

void Window::add_theme_color_override(const String& p_name, const Color& p_color)
{
	ERR_MAIN_THREAD_GUARD;
	theme_color_override[p_name] = p_color;
	_notify_theme_override_changed();
}

void Window::add_theme_constant_override(const String& p_name, int p_constant)
{
	ERR_MAIN_THREAD_GUARD;
	theme_constant_override[p_name] = p_constant;
	_notify_theme_override_changed();
}

void Window::remove_theme_font_size_override(const String& p_name)
{
	ERR_MAIN_THREAD_GUARD;
	theme_font_size_override.erase(p_name);
	_notify_theme_override_changed();
}

void Window::remove_theme_color_override(const String& p_name)
{
	ERR_MAIN_THREAD_GUARD;
	theme_color_override.erase(p_name);
	_notify_theme_override_changed();
}

Ref<StyleBox> Window::get_theme_stylebox(const String& p_name, const String& p_theme_type) const
{
	Ref<StyleBox> sb = memnew(StyleBox);
	return sb;
}

void Window::remove_theme_constant_override(const String& p_name)
{
	ERR_MAIN_THREAD_GUARD;
	theme_constant_override.erase(p_name);
	_notify_theme_override_changed();
}

bool Window::has_theme_icon_override(const String& p_name) const
{
	ERR_READ_THREAD_GUARD_V(false);
	const Ref<Texture2D>* tex = theme_icon_override.getptr(p_name);
	return tex != nullptr;
}

bool Window::has_theme_stylebox_override(const String& p_name) const
{
	ERR_READ_THREAD_GUARD_V(false);
	const Ref<StyleBox>* style = theme_style_override.getptr(p_name);
	return style != nullptr;
}

bool Window::has_theme_font_override(const String& p_name) const
{
	ERR_READ_THREAD_GUARD_V(false);
	const Ref<Font>* font = theme_font_override.getptr(p_name);
	return font != nullptr;
}

bool Window::has_theme_font_size_override(const String& p_name) const
{
	ERR_READ_THREAD_GUARD_V(false);
	const int* font_size = theme_font_size_override.getptr(p_name);
	return font_size != nullptr;
}

bool Window::has_theme_color_override(const String& p_name) const
{
	ERR_READ_THREAD_GUARD_V(false);
	const Color* color = theme_color_override.getptr(p_name);
	return color != nullptr;
}

bool Window::has_theme_constant_override(const String& p_name) const
{
	ERR_READ_THREAD_GUARD_V(false);
	const int* constant = theme_constant_override.getptr(p_name);
	return constant != nullptr;
}

/// Default theme properties.

float Window::get_theme_default_base_scale() const
{
	ERR_READ_THREAD_GUARD_V(0);
	return theme_owner->get_theme_default_base_scale();
}

Ref<Font> Window::get_theme_default_font() const
{
	ERR_READ_THREAD_GUARD_V(Ref<Font>());
	return theme_owner->get_theme_default_font();
}

int Window::get_theme_default_font_size() const
{
	ERR_READ_THREAD_GUARD_V(0);
	return theme_owner->get_theme_default_font_size();
}

/// Bulk actions.

void Window::begin_bulk_theme_override()
{
	ERR_MAIN_THREAD_GUARD;
	bulk_theme_override = true;
}

void Window::end_bulk_theme_override()
{
	ERR_MAIN_THREAD_GUARD;
	ERR_FAIL_COND(!bulk_theme_override);

	bulk_theme_override = false;
	_notify_theme_override_changed();
}

//

Rect2i Window::get_parent_rect() const
{
	ERR_READ_THREAD_GUARD_V(Rect2i());
	ERR_FAIL_COND_V(!is_inside_tree(), Rect2i());
	if (is_embedded()) {
		// viewport
		Node* n = get_parent();
		ERR_FAIL_NULL_V(n, Rect2i());
		Viewport* p = n->get_viewport();
		ERR_FAIL_NULL_V(p, Rect2i());

		return p->get_visible_rect();
	}
	else {
		int x = get_position().x;
		int closest_dist = 0x7FFFFFFF;
		Rect2i closest_rect;
		for (int i = 0; i < DisplayServer::get_screen_count(); i++) {
			Rect2i s(DisplayServer::screen_get_position(i),
				DisplayServer::screen_get_size(i));
			int d;
			if (x >= s.position.x && x < s.size.x) {
				// contained
				closest_rect = s;
				break;
			}
			else if (x < s.position.x) {
				d = s.position.x - x;
			}
			else {
				d = x - (s.position.x + s.size.x);
			}

			if (d < closest_dist) {
				closest_dist = d;
				closest_rect = s;
			}
		}
		return closest_rect;
	}
}

void Window::set_clamp_to_embedder(bool p_enable)
{
	ERR_MAIN_THREAD_GUARD;
	clamp_to_embedder = p_enable;
}

bool Window::is_clamped_to_embedder() const
{
	ERR_READ_THREAD_GUARD_V(false);
	return clamp_to_embedder;
}

void Window::set_unparent_when_invisible(bool p_unparent) { unparent_when_invisible = p_unparent; }

void Window::set_layout_direction(Window::LayoutDirection p_direction)
{
	ERR_MAIN_THREAD_GUARD;
	ERR_FAIL_INDEX(p_direction, LAYOUT_DIRECTION_MAX);

	layout_dir = p_direction;
	propagate_notification(Control::NOTIFICATION_LAYOUT_DIRECTION_CHANGED);
}

Window::LayoutDirection Window::get_layout_direction() const
{
	ERR_READ_THREAD_GUARD_V(LAYOUT_DIRECTION_INHERITED);
	return layout_dir;
}

#ifndef DISABLE_DEPRECATED

void Window::set_use_font_oversampling(bool p_oversampling)
{
	Viewport::set_use_oversampling(p_oversampling);
}

bool Window::is_using_font_oversampling() const { return Viewport::is_using_oversampling(); }

void Window::set_auto_translate(bool p_enable)
{
	ERR_MAIN_THREAD_GUARD;
	set_auto_translate_mode(p_enable ? AUTO_TRANSLATE_MODE_ALWAYS : AUTO_TRANSLATE_MODE_DISABLED);
}

bool Window::is_auto_translating() const
{
	ERR_READ_THREAD_GUARD_V(false);
	return can_auto_translate();
}
#endif

Transform2D Window::get_final_transform() const
{
	ERR_READ_THREAD_GUARD_V(Transform2D());
	return window_transform * stretch_transform * global_canvas_transform;
}

Transform2D Window::get_screen_transform_internal(bool p_absolute_position) const
{
	ERR_READ_THREAD_GUARD_V(Transform2D());
	Transform2D embedder_transform;
	if (get_embedder()) {
		embedder_transform.translate_local(get_position());
		embedder_transform =
			get_embedder()->get_screen_transform_internal(p_absolute_position) * embedder_transform;
	}
	else if (p_absolute_position) {
		embedder_transform.translate_local(get_position());
	}
	return embedder_transform * get_final_transform();
}

Transform2D Window::get_popup_base_transform_native() const
{
	ERR_READ_THREAD_GUARD_V(Transform2D());
	if (!DisplayServer::has_feature(DisplayServerEnums::FEATURE_SUBWINDOWS)) {
		return Transform2D();
	}
	Transform2D popup_base_transform;
	popup_base_transform.set_origin(get_position());
	popup_base_transform *= get_final_transform();
	if (get_embedder()) {
		return get_embedder()->get_popup_base_transform_native() * popup_base_transform;
	}
	return popup_base_transform;
}

Transform2D Window::get_popup_base_transform() const
{
	ERR_READ_THREAD_GUARD_V(Transform2D());
	if (is_embedding_subwindows()) {
		return Transform2D();
	}
	Transform2D popup_base_transform;
	popup_base_transform.set_origin(get_position());
	popup_base_transform *= get_final_transform();
	if (get_embedder()) {
		return get_embedder()->get_popup_base_transform() * popup_base_transform;
	}
	return popup_base_transform;
}

Viewport* Window::get_section_root_viewport() const
{
	if (get_embedder()) {
		return get_embedder()->get_section_root_viewport();
	}
	if (is_inside_tree()) {
		// Native window.
		return SceneTree::get_root();
	}
	Window* vp = const_cast<Window*>(this);
	return vp;
}

bool Window::is_attached_in_viewport() const { return get_embedder(); }

void Window::_update_mouse_over(Vector2 p_pos) {}

void Window::_mouse_leave_viewport()
{
	Viewport::_mouse_leave_viewport();
	if (is_embedded()) {
		mouse_in_window = false;
		_propagate_window_notification(this, NOTIFICATION_WM_MOUSE_EXIT);
	}
}

Window::Window()
{
	if (Renderer::data) {
		max_size = Renderer::get_maximum_viewport_size();
		max_size_used = max_size; // Update max_size_used.
	}

	theme_owner = memnew(ThemeOwner(this));
	Renderer::viewport_set_update_mode(
		get_viewport_rid(), RSE::VIEWPORT_UPDATE_DISABLED);
}

void Window::_update_viewport_size()
{
	Size2i clamped = size.maxi(1);
	_set_size(clamped, 1, Size2(), true);
}

void Window::activate_standalone_viewport(const Size2i& p_size)
{
	window_id = DisplayServerEnums::MAIN_WINDOW_ID;
	size = p_size.maxi(1);
	_set_size(size, 1, Size2(), true);
	Renderer::viewport_set_parent_viewport(get_viewport_rid(), RID());
	Renderer::viewport_set_disable_2d(get_viewport_rid(), false);
	Renderer::viewport_set_active(get_viewport_rid(), false);
	Renderer::viewport_set_active(get_viewport_rid(), true);
	Renderer::viewport_set_update_mode(get_viewport_rid(), RSE::VIEWPORT_UPDATE_ALWAYS);
	Renderer::viewport_attach_to_screen(
		get_viewport_rid(), Rect2(Point2(), size), DisplayServerEnums::MAIN_WINDOW_ID);
}

void Window::activate_offscreen_preview(const Size2i& p_size, RID p_parent_viewport)
{
	window_id = DisplayServerEnums::INVALID_WINDOW_ID;
	size = p_size.maxi(1);
	_set_size(size, 1, Size2(), true);
	Renderer::viewport_attach_to_screen(
		get_viewport_rid(), Rect2(), DisplayServerEnums::INVALID_WINDOW_ID);
	Renderer::viewport_set_active(get_viewport_rid(), false);
	Renderer::viewport_set_active(get_viewport_rid(), true);
	Renderer::viewport_set_update_mode(get_viewport_rid(), RSE::VIEWPORT_UPDATE_ALWAYS);
	if (p_parent_viewport.is_valid()) {
		Renderer::viewport_set_parent_viewport(p_parent_viewport, get_viewport_rid());
	}
}

void Window::_notification(int p_what)
{
	if (p_what == NOTIFICATION_ENTER_TREE) {
		_update_viewport_size();
	}
}

Color Window::get_theme_color(const String& p_name, const String& p_theme_type) const
{
	(void)p_name;
	(void)p_theme_type;
	return Color();
}

Window* Window::get_parent_visible_window() const
{
	Viewport* vp = get_parent_viewport();
	while (vp) {
		Window* w = dynamic_cast<Window*>(vp);
		if (w && w->is_visible()) {
			return w;
		}
		vp = vp->get_parent_viewport();
	}
	return nullptr;
}

void Window::_notify_theme_override_changed() {}

bool Window::is_layout_rtl() const { return layout_dir == LAYOUT_DIRECTION_RTL; }

void Window::set_visible(bool p_visible) { visible = p_visible; }

Ref<Font> Window::get_theme_font(String const&, String const&) const { return Ref<Font>(); }

Window* Window::get_from_id(int p_id)
{
	if (p_id == DisplayServerEnums::MAIN_WINDOW_ID) {
		return SceneTree::get_root();
	}
	return nullptr;
}

void Window::_window_input(const InputEvent& p_ev) { push_input(p_ev); }

void Window::_propagate_window_notification(Node* p_node, int p_what)
{
	if (p_node) {
		p_node->propagate_notification(p_what);
	}
}

void Window::_popup_base(Rect2i const&) {}

int Window::get_theme_font_size(String const&, String const&) const { return 16; }

void Window::_update_theme_item_cache() {}

void Window::_settings_changed() {}

void Window::_make_transient() {}

Ref<Texture2D> Window::get_theme_icon(String const&, String const&) const { return Ref<Texture2D>(); }

void Window::_event_callback(DisplayServerEnums::WindowEvent) {}

void Window::add_theme_font_override(String const&, Ref<Font> const&) {}

void Window::_accessibility_notify_exit(Node*) {}

void Window::_accessibility_notify_enter(Node*) {}

Size2 Window::_get_contents_minimum_size() const { return Size2(); }

#include "servers/display/display_server.h"

#include "servers/display/display_server.h"
#include "servers/display/display_server.h"
#include "servers/display/display_server.h"

static Ref<ResourceFormatSaverText> resource_saver_text;
static Ref<ResourceFormatLoaderText> resource_loader_text;

void unregister_scene_types() { SceneStrings::finalize(); }

void register_scene_types() { SceneStrings::initialize(); }

void register_scene_singletons() {}

#include "servers/display/display_server.h"

HashMap<String, Vector<PropertyListHelper*>> PropertyListHelper::base_helpers; // static

void PropertyListHelper::clear_base_helpers()
{ // static
	for (KeyValue<String, Vector<PropertyListHelper*>>& E : base_helpers) {
		for (PropertyListHelper* helper : E.value) {
			helper->clear();
		}
	}
	base_helpers.clear();
}

void PropertyListHelper::register_base_helper(
	const String& p_class_name, PropertyListHelper* p_helper)
{ // static
	base_helpers[p_class_name].push_back(p_helper);
}

Vector<PropertyListHelper*> PropertyListHelper::get_helpers_for_class(
	const String& p_class_name)
{
	if (base_helpers.has(p_class_name)) {
		return base_helpers[p_class_name];
	}
	else {
		return Vector<PropertyListHelper*>();
	}
}

void PropertyListHelper::set_prefix(const String& p_prefix) { prefix = p_prefix; }

#ifdef TOOLS_ENABLED

#endif

bool PropertyListHelper::property_can_revert(const String& p_property) const
{
	return is_property_valid(p_property);
}

bool PropertyListHelper::is_property_valid(const String& p_property, int* r_index) const
{
	return false;
}

void PropertyListHelper::clear() {}

#include "servers/display/display_server.h"


#include "servers/display/display_server.h"
#include "servers/display/display_server.h"

void AudioStreamPlayer::set_stream(Ref<AudioStream> p_stream) { internal->set_stream(p_stream); }

Ref<AudioStream> AudioStreamPlayer::get_stream() const { return internal->stream; }

void AudioStreamPlayer::set_volume_db(float p_volume)
{
	ERR_FAIL_COND_MSG(Math::is_nan(p_volume), "Volume can't be set to NaN.");
	internal->volume_db = p_volume;

	Vector<AudioFrame> volume_vector = _get_volume_vector();
	for (Ref<AudioStreamPlayback>& playback : internal->stream_playbacks) {
		AudioServer::set_playback_all_bus_volumes_linear(playback, volume_vector);
	}
}

float AudioStreamPlayer::get_volume_db() const { return internal->volume_db; }

void AudioStreamPlayer::set_volume_linear(float p_volume)
{
	set_volume_db(Math::linear_to_db(p_volume));
}

float AudioStreamPlayer::get_volume_linear() const { return Math::db_to_linear(get_volume_db()); }

void AudioStreamPlayer::set_pitch_scale(float p_pitch_scale)
{
	internal->set_pitch_scale(p_pitch_scale);
}

float AudioStreamPlayer::get_pitch_scale() const { return internal->pitch_scale; }

void AudioStreamPlayer::set_max_polyphony(int p_max_polyphony)
{
	internal->set_max_polyphony(p_max_polyphony);
}

int AudioStreamPlayer::get_max_polyphony() const { return internal->max_polyphony; }

void AudioStreamPlayer::play(float p_from_pos)
{
	Ref<AudioStreamPlayback> stream_playback = internal->play_basic();
	if (stream_playback.is_null()) {
		return;
	}
	AudioServer::start_playback_stream(
		stream_playback, internal->bus, _get_volume_vector(), p_from_pos, internal->pitch_scale);
	internal->ensure_playback_limit();

	// Sample handling.
	if (stream_playback->get_is_sample() && stream_playback->get_sample_playback().is_valid()) {
		Ref<AudioSamplePlayback> sample_playback = stream_playback->get_sample_playback();
		sample_playback->offset = p_from_pos;
		sample_playback->volume_vector = _get_volume_vector();
		sample_playback->bus = get_bus();

		AudioServer::start_sample_playback(sample_playback);
	}
}

void AudioStreamPlayer::seek(float p_seconds) { internal->seek(p_seconds); }

void AudioStreamPlayer::stop() { internal->stop_basic(); }

bool AudioStreamPlayer::is_playing() const { return internal->is_playing(); }

float AudioStreamPlayer::get_playback_position() { return internal->get_playback_position(); }

void AudioStreamPlayer::set_bus(const String& p_bus)
{
	internal->bus = p_bus;
	for (const Ref<AudioStreamPlayback>& playback : internal->stream_playbacks) {
		AudioServer::set_playback_bus_exclusive(
			playback, p_bus, _get_volume_vector());
	}
}

String AudioStreamPlayer::get_bus() const { return internal->get_bus(); }

void AudioStreamPlayer::set_autoplay(bool p_enable) { internal->autoplay = p_enable; }

bool AudioStreamPlayer::is_autoplay_enabled() const { return internal->autoplay; }

void AudioStreamPlayer::set_mix_target(MixTarget p_target) { mix_target = p_target; }

AudioStreamPlayer::MixTarget AudioStreamPlayer::get_mix_target() const { return mix_target; }

void AudioStreamPlayer::_set_playing(bool p_enable) { internal->set_playing(p_enable); }

void AudioStreamPlayer::set_stream_paused(bool p_pause) { internal->set_stream_paused(p_pause); }

bool AudioStreamPlayer::get_stream_paused() const { return internal->get_stream_paused(); }

Vector<AudioFrame> AudioStreamPlayer::_get_volume_vector()
{
	Vector<AudioFrame> volume_vector;
	// We need at most four stereo pairs (for 7.1 systems).
	volume_vector.resize(4);

	// Initialize the volume vector to zero.
	for (AudioFrame& channel_volume_db : volume_vector) {
		channel_volume_db = AudioFrame(0, 0);
	}

	float volume_linear = Math::db_to_linear(internal->volume_db);

	// Set the volume vector up according to the speaker mode and mix target.
	// TODO do we need to scale the volume down when we output to more channels?
	if (AudioServer::get_speaker_mode() == AudioServer::SPEAKER_MODE_STEREO) {
		volume_vector.write[0] = AudioFrame(volume_linear, volume_linear);
	}
	else {
		switch (mix_target) {
		case MIX_TARGET_STEREO: {
			volume_vector.write[0] = AudioFrame(volume_linear, volume_linear);
		} break;
		case MIX_TARGET_SURROUND: {
			// TODO Make sure this is right.
			volume_vector.write[0] = AudioFrame(volume_linear, volume_linear);
			volume_vector.write[1] = AudioFrame(volume_linear, /* LFE= */ 1.0f);
			volume_vector.write[2] = AudioFrame(volume_linear, volume_linear);
			volume_vector.write[3] = AudioFrame(volume_linear, volume_linear);
		} break;
		case MIX_TARGET_CENTER: {
			// TODO Make sure this is right.
			volume_vector.write[1] = AudioFrame(volume_linear, /* LFE= */ 1.0f);
		} break;
		}
	}
	return volume_vector;
}

bool AudioStreamPlayer::has_stream_playback() { return internal->has_stream_playback(); }

Ref<AudioStreamPlayback> AudioStreamPlayer::get_stream_playback()
{
	return internal->get_stream_playback();
}

AudioServer::PlaybackType AudioStreamPlayer::get_playback_type() const
{
	return internal->get_playback_type();
}

void AudioStreamPlayer::set_playback_type(AudioServer::PlaybackType p_playback_type)
{
	internal->set_playback_type(p_playback_type);
}

AudioStreamPlayer::~AudioStreamPlayer() { memdelete(internal); }

void AudioStreamPlayerInternal::set_stream(Ref<AudioStream>) {}

void AudioStreamPlayerInternal::set_playing(bool) {}

void AudioStreamPlayerInternal::seek(float) {}

Ref<AudioStreamPlayback> AudioStreamPlayerInternal::play_basic()
{
	Ref<AudioStreamPlayback> asp = memnew(AudioStreamPlayback);
	return asp;
}

Error AudioServer::set_input_device_active(bool) { return OK; }

int AudioDriver::_get_configured_mix_rate() { return 0; }

void AudioStreamPlayerInternal::process() {}

void AudioStreamPlayerInternal::notification(int) {}

#include "servers/display/display_server.h"
#include "servers/display/display_server.h"

void AudioStreamPlayerInternal::_set_process(bool p_enabled)
{
	if (physical) {
		node->set_physics_process_internal(p_enabled);
	}
	else {
		node->set_process_internal(p_enabled);
	}
}

void AudioStreamPlayerInternal::ensure_playback_limit()
{
	while (stream_playbacks.size() > max_polyphony) {
		AudioServer::stop_playback_stream(stream_playbacks[0]);
		stream_playbacks.remove_at(0);
	}
}

void AudioStreamPlayerInternal::set_stream_paused(bool p_pause)
{
	// TODO this does not have perfect recall, fix that maybe? If there are zero playbacks
	// registered with the AudioServer, this bool isn't persisted.
	for (Ref<AudioStreamPlayback>& playback : stream_playbacks) {
		AudioServer::set_playback_paused(playback, p_pause);
		if (_is_sample() && playback->get_sample_playback().is_valid()) {
			AudioServer::set_sample_playback_pause(
				playback->get_sample_playback(), p_pause);
		}
	}
}

bool AudioStreamPlayerInternal::get_stream_paused() const
{
	// There's currently no way to pause some playback streams but not others. Check the first and
	// don't bother looking at the rest.
	if (!stream_playbacks.is_empty()) {
		return AudioServer::is_playback_paused(stream_playbacks[0]);
	}
	return false;
}

void AudioStreamPlayerInternal::stop_basic()
{
	for (Ref<AudioStreamPlayback>& playback : stream_playbacks) {
		AudioServer::stop_playback_stream(playback);
	}
	stream_playbacks.clear();

	active.clear();
	_set_process(false);
}

bool AudioStreamPlayerInternal::is_playing() const
{
	for (const Ref<AudioStreamPlayback>& playback : stream_playbacks) {
		if (AudioServer::is_playback_active(playback)) {
			return true;
		}
	}
	return false;
}

float AudioStreamPlayerInternal::get_playback_position()
{
	// Return the playback position of the most recently started playback stream.
	if (!stream_playbacks.is_empty()) {
		return AudioServer::get_playback_position(
			stream_playbacks[stream_playbacks.size() - 1]);
	}
	return 0;
}

bool AudioStreamPlayerInternal::is_active() const { return active.is_set(); }

void AudioStreamPlayerInternal::set_pitch_scale(float p_pitch_scale)
{
	ERR_FAIL_COND(p_pitch_scale <= 0.0);
	pitch_scale = p_pitch_scale;

	for (Ref<AudioStreamPlayback>& playback : stream_playbacks) {
		AudioServer::set_playback_pitch_scale(playback, pitch_scale);
	}
}

void AudioStreamPlayerInternal::set_max_polyphony(int p_max_polyphony)
{
	if (p_max_polyphony > 0) {
		max_polyphony = p_max_polyphony;
	}
}

bool AudioStreamPlayerInternal::has_stream_playback() { return !stream_playbacks.is_empty(); }

Ref<AudioStreamPlayback> AudioStreamPlayerInternal::get_stream_playback()
{
	ERR_FAIL_COND_V_MSG(stream_playbacks.is_empty(), Ref<AudioStreamPlayback>(),
		"Player is inactive. Call play() before requesting get_stream_playback().");
	return stream_playbacks[stream_playbacks.size() - 1];
}

void AudioStreamPlayerInternal::set_playback_type(AudioServer::PlaybackType p_playback_type)
{
	playback_type = p_playback_type;
}

AudioServer::PlaybackType AudioStreamPlayerInternal::get_playback_type() const
{
	return playback_type;
}

String AudioStreamPlayerInternal::get_bus() const
{
	const String bus_name = bus;
	for (int i = 0; i < AudioServer::get_bus_count(); i++) {
		if (AudioServer::get_bus_name(i) == bus_name) {
			return bus;
		}
	}
	return SceneString(Master);
}

#include "servers/display/display_server.h"
#include "servers/display/display_server.h"
#include "servers/display/display_server.h"

void fill_default_theme(Ref<Theme> &theme, const Ref<Font> &default_font, const Ref<Font> &bold_font, const Ref<Font> &bold_italics_font, const Ref<Font> &italics_font, Ref<Texture2D> &default_icon, Ref<StyleBox> &default_style, float p_scale);
void make_default_theme(float p_scale, Ref<Font> p_font, TextServer::SubpixelPositioning p_font_subpixel = TextServer::SUBPIXEL_POSITIONING_AUTO, TextServer::Hinting p_font_hinting = TextServer::HINTING_LIGHT, TextServer::FontAntialiasing p_font_antialiased = TextServer::FONT_ANTIALIASING_GRAY, bool p_font_msdf = false, bool p_font_generate_mipmaps = false);

#include "servers/display/display_server.h"

void ThemeDB::initialize()
{
	if (!data) {
		data = memnew(Data);
	}
}

void ThemeDB::finalize()
{
	if (!data) {
		return;
	}
	_finalize_theme_contexts();
	data->default_theme.unref();
	data->project_theme.unref();
	data->fallback_font.unref();
	data->fallback_icon.unref();
	data->fallback_stylebox.unref();
	memdelete(data);
	data = nullptr;
}

void ThemeDB::initialize_theme()
{
	if (!data) {
		return;
	}
	if (Renderer::data) {
		make_default_theme(1.0, Ref<Font>());
	}
	_init_default_theme_context();
}

void ThemeDB::initialize_theme_noproject()
{
	if (!data) {
		return;
	}
	if (Renderer::data) {
		make_default_theme(1.0, Ref<Font>());
	}
	_init_default_theme_context();
}

void ThemeDB::finalize_theme()
{
	if (!data) {
		return;
	}
	if (!Renderer::data) {
		WARN_PRINT("Finalizing theme when there is no Renderer is an error; check the order "
				   "of operations.");
	}
	_finalize_theme_contexts();
	data->default_theme.unref();
	data->fallback_font.unref();
	data->fallback_icon.unref();
	data->fallback_stylebox.unref();
}

// Global Theme resources.

void ThemeDB::set_default_theme(const Ref<Theme>& p_default)
{
	if (data) {
		data->default_theme = p_default;
	}
}

Ref<Theme> ThemeDB::get_default_theme() { return data ? data->default_theme : Ref<Theme>(); }

void ThemeDB::set_project_theme(const Ref<Theme>& p_project_default)
{
	if (data) {
		data->project_theme = p_project_default;
	}
}

Ref<Theme> ThemeDB::get_project_theme() { return data ? data->project_theme : Ref<Theme>(); }

void ThemeDB::set_fallback_base_scale(float p_base_scale)
{
	if (data) {
		data->fallback_base_scale = p_base_scale;
	}
}

float ThemeDB::get_fallback_base_scale() { return data ? data->fallback_base_scale : 1.0f; }

void ThemeDB::set_fallback_font(const Ref<Font>& p_font)
{
	if (data) {
		data->fallback_font = p_font;
	}
}

Ref<Font> ThemeDB::get_fallback_font() { return data ? data->fallback_font : Ref<Font>(); }

void ThemeDB::set_fallback_font_size(int p_font_size)
{
	if (data) {
		data->fallback_font_size = p_font_size;
	}
}

int ThemeDB::get_fallback_font_size() { return data ? data->fallback_font_size : 16; }

void ThemeDB::set_fallback_icon(const Ref<Texture2D>& p_icon)
{
	if (data) {
		data->fallback_icon = p_icon;
	}
}

Ref<Texture2D> ThemeDB::get_fallback_icon()
{
	return data ? data->fallback_icon : Ref<Texture2D>();
}

void ThemeDB::set_fallback_stylebox(const Ref<StyleBox>& p_stylebox)
{
	if (data) {
		data->fallback_stylebox = p_stylebox;
	}
}

Ref<StyleBox> ThemeDB::get_fallback_stylebox()
{
	return data ? data->fallback_stylebox : Ref<StyleBox>();
}

void ThemeDB::get_native_type_dependencies(const String& p_base_type, Vector<String>& r_result)
{
	(void)r_result;
	if (p_base_type == String()) {
		return;
	}
}

void ThemeDB::_init_default_theme_context()
{
	if (!data) {
		return;
	}
	if (data->default_theme_context) {
		memdelete(data->default_theme_context);
	}
	data->default_theme_context = memnew(ThemeContext);
	Vector<Ref<Theme>> themes;

#ifdef TOOLS_ENABLED
	if (!Engine::is_editor_hint()) {
		themes.push_back(data->project_theme);
	}
#else
	themes.push_back(data->project_theme);
#endif
	themes.push_back(data->default_theme);
	data->default_theme_context->set_themes(themes);
}

void ThemeDB::_finalize_theme_contexts()
{
	if (!data) {
		return;
	}
	if (data->default_theme_context) {
		memdelete(data->default_theme_context);
		data->default_theme_context = nullptr;
	}
	while (data->theme_contexts.size()) {
		HashMap<Node*, ThemeContext*>::Iterator E = data->theme_contexts.begin();
		memdelete(E->value);
		data->theme_contexts.remove(E);
	}
}

ThemeContext* ThemeDB::create_theme_context(Node* p_node, Vector<Ref<Theme>>& p_themes)
{
	(void)p_node;
	(void)p_themes;
	return nullptr;
}

void ThemeDB::destroy_theme_context(Node* p_node)
{
	if (!data || !data->theme_contexts.has(p_node)) {
		return;
	}
	memdelete(data->theme_contexts[p_node]);
	data->theme_contexts.erase(p_node);
}

ThemeContext* ThemeDB::get_theme_context(Node* p_node)
{
	if (!data || !data->theme_contexts.has(p_node)) {
		return nullptr;
	}
	return data->theme_contexts[p_node];
}

ThemeContext* ThemeDB::get_default_theme_context()
{
	return data ? data->default_theme_context : nullptr;
}

ThemeContext* ThemeDB::get_nearest_theme_context(Node* p_for_node)
{
	if (!data || !p_for_node) {
		return nullptr;
	}
	ERR_FAIL_COND_V(!p_for_node->is_inside_tree(), nullptr);
	Node* parent_node = p_for_node->get_parent();
	while (parent_node) {
		if (data->theme_contexts.has(parent_node)) {
			return data->theme_contexts[parent_node];
		}
		parent_node = parent_node->get_parent();
	}
	return nullptr;
}

// Theme item binding.

void ThemeDB::bind_class_item(Theme::DataType p_data_type, const String& p_class_name,
	const String& p_prop_name, const String& p_item_name, ThemeItemSetter p_setter)
{
	if (!data) {
		return;
	}
	ERR_FAIL_COND_MSG(data->theme_item_binds[p_class_name].has(p_prop_name),
		vformat("Failed to bind theme item '%s' in class '%s': already bound", p_prop_name,
			p_class_name));
	ThemeItemBind bind;
	std::get<0>(bind) = p_data_type;
	std::get<1>(bind) = p_class_name;
	std::get<2>(bind) = p_item_name;
	std::get<5>(bind) = p_setter;
	data->theme_item_binds[p_class_name][p_prop_name] = bind;
	data->theme_item_binds_list[p_class_name].push_back(bind);
}

void ThemeDB::bind_class_external_item(Theme::DataType p_data_type, const String& p_class_name,
	const String& p_prop_name, const String& p_item_name, const String& p_type_name,
	ThemeItemSetter p_setter)
{
	if (!data) {
		return;
	}
	ERR_FAIL_COND_MSG(data->theme_item_binds[p_class_name].has(p_prop_name),
		vformat("Failed to bind theme item '%s' in class '%s': already bound", p_prop_name,
			p_class_name));
	ThemeItemBind bind;
	std::get<0>(bind) = p_data_type;
	std::get<1>(bind) = p_class_name;
	std::get<2>(bind) = p_item_name;
	std::get<3>(bind) = p_type_name;
	std::get<4>(bind) = true;
	std::get<5>(bind) = p_setter;
	data->theme_item_binds[p_class_name][p_prop_name] = bind;
	data->theme_item_binds_list[p_class_name].push_back(bind);
}

void ThemeDB::update_class_instance_items(Node* p_instance) { (void)p_instance; }

void ThemeDB::get_class_items(const String& p_class_name, List<ThemeItemBind>* r_list,
	bool p_include_inherited, Theme::DataType p_filter_type)
{
	if (!data) {
		return;
	}
	List<String> class_hierarchy;
	String class_name = p_class_name;
	while (class_name != String()) {
		class_hierarchy.push_front(class_name);
	}
	HashSet<String> inherited_props;
	for (const String& theme_type : class_hierarchy) {
		HashMap<String, List<ThemeItemBind>>::Iterator E =
			data->theme_item_binds_list.find(theme_type);
		if (E) {
			for (const ThemeItemBind& F : E->value) {
				if (p_filter_type != Theme::DATA_TYPE_MAX && std::get<0>(F) != p_filter_type) {
					continue;
				}
				if (inherited_props.has(std::get<2>(F))) {
					continue;
				}
				if (std::get<4>(F) || std::get<1>(F) != p_class_name) {
					inherited_props.insert(std::get<2>(F));
					if (!p_include_inherited) {
						continue;
					}
				}
				r_list->push_back(F);
			}
		}
	}
}

void ThemeDB::_sort_theme_items()
{
	if (!data) {
		return;
	}
	auto sort_by_type = [](const ThemeDB::ThemeItemBind& l, const ThemeDB::ThemeItemBind& r) { return std::get<0>(l) < std::get<0>(r); };
	for (KeyValue<String, List<ThemeDB::ThemeItemBind>>& E : data->theme_item_binds_list) {
		E.value.sort_custom<decltype(sort_by_type)>(sort_by_type);
	}
}

const Vector<Ref<Theme>> ThemeContext::get_themes() const { return themes; }

Ref<Theme> ThemeContext::get_fallback_theme() const
{
	if (themes.is_empty()) {
		return ThemeDB::get_default_theme();
	}
	return themes[themes.size() - 1];
}

// --- theme_owner.cpp ---

#include "servers/display/display_server.h"
#include "servers/display/display_server.h"

Node* ThemeOwner::_get_next_owner_node(Node* p_from_node) const
{
	Node n = Node();
	return &n;
}

Ref<Theme> ThemeOwner::_get_owner_node_theme(Node* p_owner_node) const
{
	Ref<Theme> t = memnew(Theme);
	return t;
}

ThemeContext* ThemeOwner::_get_active_owner_context() const
{
	if (owner_context) {
		return owner_context;
	}

	return ThemeDB::get_default_theme_context();
}

bool ThemeOwner::has_theme_item_in_types(
	Theme::DataType p_data_type, const String& p_name, const Vector<String>& p_theme_types)
{
	ERR_FAIL_COND_V_MSG(
		p_theme_types.is_empty(), false, "At least one theme type must be specified.");

	// First, look through each control or window node in the branch, until no valid parent can be
	// found. Only nodes with a theme resource attached are considered.
	Node* current_owner = owner_node;

	while (current_owner) {
		// For each theme resource check the theme types provided and see if p_name exists with any
		// of them.
		for (const String& E : p_theme_types) {
			Ref<Theme> owner_theme = _get_owner_node_theme(current_owner);

			if (owner_theme.is_valid() && owner_theme->has_theme_item(p_data_type, p_name, E)) {
				return true;
			}
		}

		current_owner = _get_next_owner_node(current_owner);
	}

	// Second, check global themes from the appropriate context.
	ThemeContext* global_context = _get_active_owner_context();
	for (const Ref<Theme>& theme : global_context->get_themes()) {
		if (theme.is_valid()) {
			for (const String& E : p_theme_types) {
				if (theme->has_theme_item(p_data_type, p_name, E)) {
					return true;
				}
			}
		}
	}

	// Finally, if no match exists, return false.
	return false;
}

float ThemeOwner::get_theme_default_base_scale()
{
	// First, look through each control or window node in the branch, until no valid parent can be
	// found. Only nodes with a theme resource attached are considered. For each theme resource see
	// if their assigned theme has the default value defined and valid.
	Node* current_owner = owner_node;

	while (current_owner) {
		Ref<Theme> owner_theme = _get_owner_node_theme(current_owner);

		if (owner_theme.is_valid() && owner_theme->has_default_base_scale()) {
			return owner_theme->get_default_base_scale();
		}

		current_owner = _get_next_owner_node(current_owner);
	}

	// Second, check global themes from the appropriate context.
	ThemeContext* global_context = _get_active_owner_context();
	for (const Ref<Theme>& theme : global_context->get_themes()) {
		if (theme.is_valid()) {
			if (theme->has_default_base_scale()) {
				return theme->get_default_base_scale();
			}
		}
	}

	// Finally, if no match exists, return the universal default.
	return ThemeDB::get_fallback_base_scale();
}

Ref<Font> ThemeOwner::get_theme_default_font()
{
	// First, look through each control or window node in the branch, until no valid parent can be
	// found. Only nodes with a theme resource attached are considered. For each theme resource see
	// if their assigned theme has the default value defined and valid.
	Node* current_owner = owner_node;

	while (current_owner) {
		Ref<Theme> owner_theme = _get_owner_node_theme(current_owner);

		if (owner_theme.is_valid() && owner_theme->has_default_font()) {
			return owner_theme->get_default_font();
		}

		current_owner = _get_next_owner_node(current_owner);
	}

	// Second, check global themes from the appropriate context.
	ThemeContext* global_context = _get_active_owner_context();
	for (const Ref<Theme>& theme : global_context->get_themes()) {
		if (theme.is_valid()) {
			if (theme->has_default_font()) {
				return theme->get_default_font();
			}
		}
	}

	// Finally, if no match exists, return the universal default.
	return ThemeDB::get_fallback_font();
}

int ThemeOwner::get_theme_default_font_size()
{
	// First, look through each control or window node in the branch, until no valid parent can be
	// found. Only nodes with a theme resource attached are considered. For each theme resource see
	// if their assigned theme has the default value defined and valid.
	Node* current_owner = owner_node;

	while (current_owner) {
		Ref<Theme> owner_theme = _get_owner_node_theme(current_owner);

		if (owner_theme.is_valid() && owner_theme->has_default_font_size()) {
			return owner_theme->get_default_font_size();
		}

		current_owner = _get_next_owner_node(current_owner);
	}

	// Second, check global themes from the appropriate context.
	ThemeContext* global_context = _get_active_owner_context();
	for (const Ref<Theme>& theme : global_context->get_themes()) {
		if (theme.is_valid()) {
			if (theme->has_default_font_size()) {
				return theme->get_default_font_size();
			}
		}
	}

	// Finally, if no match exists, return the universal default.
	return ThemeDB::get_fallback_font_size();
}

void ThemeOwner::set_owner_node(Node*) {}

void ThemeOwner::set_owner_context(ThemeContext*, bool) {}

void ThemeOwner::propagate_theme_changed(Node*, Node*, bool, bool) {}

void ThemeContext::set_themes(Vector<Ref<Theme>>&) {}

// --- default_theme.cpp ---

#include "servers/display/display_server.h"
#include "servers/display/display_server.h"
#include "main/splash.gen.h"
#include "servers/display/display_server.h"

#ifdef BROTLI_ENABLED
#include "main/splash.gen.h"
#endif

static const int default_font_size = 16;

static float scale = 1.0;

static const int default_margin = 4;
static const int default_corner_radius = 3;

static Ref<StyleBox> make_flat_stylebox(Color p_color, float p_margin_left = default_margin,
	float p_margin_top = default_margin, float p_margin_right = default_margin,
	float p_margin_bottom = default_margin, int p_corner_radius = default_corner_radius,
	bool p_draw_center = true, int p_border_width = 0)
{
	Ref<StyleBox> style(memnew(StyleBox(StyleBox::STYLE_FLAT)));
	style->set_bg_color(p_color);
	style->set_content_margin_individual(Math::round(p_margin_left * scale),
		Math::round(p_margin_top * scale), Math::round(p_margin_right * scale),
		Math::round(p_margin_bottom * scale));

	style->set_corner_radius_all(Math::round(p_corner_radius * scale));
	style->set_anti_aliased(true);
	// Adjust level of detail based on the corners' effective sizes.
	style->set_corner_detail(MIN(Math::ceil(1.5 * p_corner_radius), 6) * scale);

	style->set_draw_center(p_draw_center);
	style->set_border_width_all(Math::round(p_border_width * scale));

	return style;
}

static Ref<StyleBox> sb_expand(
	Ref<StyleBox> p_sbox, float p_left, float p_top, float p_right, float p_bottom)
{
	p_sbox->set_expand_margin(SIDE_LEFT, Math::round(p_left * scale));
	p_sbox->set_expand_margin(SIDE_TOP, Math::round(p_top * scale));
	p_sbox->set_expand_margin(SIDE_RIGHT, Math::round(p_right * scale));
	p_sbox->set_expand_margin(SIDE_BOTTOM, Math::round(p_bottom * scale));
	return p_sbox;
}

static Ref<StyleBox> make_empty_stylebox(float p_margin_left = -1, float p_margin_top = -1,
	float p_margin_right = -1, float p_margin_bottom = -1)
{
	Ref<StyleBox> style(memnew(StyleBox(StyleBox::STYLE_EMPTY)));
	style->set_content_margin_individual(Math::round(p_margin_left * scale),
		Math::round(p_margin_top * scale), Math::round(p_margin_right * scale),
		Math::round(p_margin_bottom * scale));
	return style;
}

void make_default_theme(float p_scale, Ref<Font> p_font,
	TextServer::SubpixelPositioning p_font_subpixel, TextServer::Hinting p_font_hinting,
	TextServer::FontAntialiasing p_font_antialiasing, bool p_font_msdf,
	bool p_font_generate_mipmaps)
{
	Ref<Theme> t;
	t.instantiate();
	Ref<StyleBox> default_style;
	Ref<Texture2D> default_icon;
	Ref<Font> default_font;
	Ref<FontVariation> bold_font;
	Ref<FontVariation> bold_italics_font;
	Ref<FontVariation> italics_font;
	float default_scale = CLAMP(p_scale, 0.5, 8.0);
	if (p_font.is_valid()) {
		// Use the custom font defined in the Project Settings.
		default_font = p_font;
	}
	else {
		// Use the default DynamicFont (separate from the editor font).
		// The default DynamicFont is chosen to have a small file size since it's
		// embedded in both editor and export template binaries.
		Ref<FontFile> dynamic_font;
		dynamic_font.instantiate();
#ifdef BROTLI_ENABLED
		dynamic_font->set_data_ptr(_font_OpenSans_SemiBold, _font_OpenSans_SemiBold_size);
		dynamic_font->set_subpixel_positioning(p_font_subpixel);
		dynamic_font->set_hinting(p_font_hinting);
		dynamic_font->set_antialiasing(p_font_antialiasing);
		dynamic_font->set_multichannel_signed_distance_field(p_font_msdf);
		dynamic_font->set_generate_mipmaps(p_font_generate_mipmaps);
#endif
		default_font = dynamic_font;
	}
	if (default_font.is_valid()) {
		bold_font.instantiate();
		bold_font->set_base_font(default_font);
		bold_font->set_variation_embolden(1.2);
		bold_italics_font.instantiate();
		bold_italics_font->set_base_font(default_font);
		bold_italics_font->set_variation_embolden(1.2);
		bold_italics_font->set_variation_transform(Transform2D(1.0, 0.2, 0.0, 1.0, 0.0, 0.0));
		italics_font.instantiate();
		italics_font->set_base_font(default_font);
		italics_font->set_variation_transform(Transform2D(1.0, 0.2, 0.0, 1.0, 0.0, 0.0));
	}
	fill_default_theme(t, default_font, bold_font, bold_italics_font, italics_font, default_icon,
		default_style, default_scale);
	ThemeDB::set_default_theme(t);
	ThemeDB::set_fallback_base_scale(default_scale);
	ThemeDB::set_fallback_icon(default_icon);
	ThemeDB::set_fallback_stylebox(default_style);
	ThemeDB::set_fallback_font(default_font);
	ThemeDB::set_fallback_font_size(default_font_size * default_scale);
}

void fill_default_theme(Ref<Theme>& r_theme, const Ref<Font>& p_font, const Ref<Font>& p_bold_font,
	const Ref<Font>& p_bold_italics_font, const Ref<Font>& p_italics_font, Ref<Texture2D>& r_icons,
	Ref<StyleBox>& r_style, float p_scale)
{
}

// --- animation_tree.compat.inc ---
#ifndef DISABLE_DEPRECATED

#include "servers/display/display_server.h"

void AnimationTree::_set_process_callback_bind_compat_80813(
	AnimationTree::AnimationProcessCallback p_mode)
{
	set_callback_mode_process(
		static_cast<AnimationMixer::AnimationCallbackModeProcess>(static_cast<int>(p_mode)));
}

AnimationTree::AnimationProcessCallback
AnimationTree::_get_process_callback_bind_compat_80813() const
{
	return static_cast<AnimationProcessCallback>(static_cast<int>(get_callback_mode_process()));
}

Ref<AnimationNode> AnimationTree::_get_tree_root_bind_compat_80813() const
{
	return get_root_animation_node();
}

void AnimationTree::_bind_compatibility_methods() {}

#endif // DISABLE_DEPRECATED
#include "servers/display/display_server.h"
#include "servers/display/display_server.h"

thread_local AnimationNode::ProcessState* AnimationNode::tls_process_state = nullptr;
thread_local AnimationNodeInstance* AnimationNode::current_instance = nullptr;

bool AnimationNode::is_parameter_read_only(const String& p_parameter) const
{
	if (p_parameter == current_length || p_parameter == current_position ||
		p_parameter == current_delta) {
		return true;
	}

	return false;
}

void AnimationNode::blend_animation(ProcessState& p_process_state,
	AnimationNodeInstance& p_instance, const String& p_animation,
	AnimationMixer::PlaybackInfo& p_playback_info)
{
	std::get<8>(p_playback_info) = &p_instance.track_weights;
	std::get<0>(p_process_state)->make_animation_instance(p_animation, p_playback_info);
}

void AnimationNode::add_validation_error(const AnimationTree* p_tree, const String& p_path,
	const String& p_error, int p_input_index) const
{
	p_tree->_add_validation_error(p_path, p_error, p_input_index);
}

void AnimationNode::make_invalid(
	ProcessState& p_process_state, AnimationNodeInstance& p_instance, const String& p_reason)
{
	std::get<4>(p_process_state) = false;

	// TODO:
	// Currently, if the AnimationTree stops due to an error as valid state at runtime, there is no
	// way for the user to be aware of the error. I assume we should output an error when there is a
	// change in std::get<4>(p_process_state) between frames. Caching invalid_instance and checking the
	// difference every frame is accurate, but it is somewhat costly and therefore likely not
	// preferred. If we were to implement it, we should add an option in the project settings'
	// animation tab, like `enum PrintErrorMode: {NONE, LOOSE, STRICT}`.
	InvalidInstance& invalid_instance = std::get<5>(p_process_state)[p_instance.path];
	invalid_instance.first.push_back(p_reason);
}

AnimationNode::NodeTimeInfo AnimationNode::blend_input(ProcessState& p_process_state,
	AnimationNodeInstance& p_instance, int p_input,
	const AnimationMixer::PlaybackInfo& p_playback_info, FilterAction p_filter, bool p_sync,
	bool p_test_only)
{
	ERR_FAIL_INDEX_V(p_input, (int64_t)inputs.size(), NodeTimeInfo());

	AnimationNodeInstance* node_instance = nullptr;
	if (likely(p_instance.connection_instances.size() > 0)) {
		node_instance = p_instance.connection_instances[p_input];
	}
	if (unlikely(!node_instance)) {
		if (!p_test_only && p_instance.is_blended()) {
			make_invalid(p_process_state, p_instance,
				vformat(RTR("Nothing connected to input %d."), p_input));
		}
		return NodeTimeInfo();
	}

	real_t activity = 0.0;

	NodeTimeInfo nti = _blend_node(p_process_state, p_instance, *node_instance, p_playback_info,
		p_filter, p_sync, p_test_only, &activity);

#ifdef ENABLE_ACTIVITY_TRACKING
	LocalVector<AnimationNodeInstance::Activity>& input_activity = p_instance.input_activity;
	input_activity[p_input].first = std::get<6>(p_process_state);
	input_activity[p_input].second = activity;
#endif

	return nti;
}

AnimationNode::NodeTimeInfo AnimationNode::blend_node(ProcessState& p_process_state,
	AnimationNodeInstance& p_instance, AnimationNodeInstance* p_other,
	const AnimationMixer::PlaybackInfo& p_playback_info, FilterAction p_filter, bool p_sync,
	bool p_test_only)
{
	ERR_FAIL_NULL_V(p_other, NodeTimeInfo());
	return _blend_node(p_process_state, p_instance, *p_other, p_playback_info, p_filter, p_sync,
		p_test_only, nullptr);
}

AnimationNode::NodeTimeInfo AnimationNode::_blend_node(ProcessState& p_process_state,
	AnimationNodeInstance& p_instance, AnimationNodeInstance& p_other,
	AnimationMixer::PlaybackInfo p_playback_info, FilterAction p_filter, bool p_sync,
	bool p_test_only, real_t* r_activity)
{
	int blend_count = p_instance.track_weights.size();

	if ((int64_t)p_other.track_weights.size() != blend_count) {
		p_other.track_weights.resize(blend_count);
	}

	real_t* blendw = p_other.track_weights.ptr();
	const real_t* blendr = p_instance.track_weights.ptr();

	bool any_valid = false;

	if (has_filter() && is_filter_enabled() && p_filter != FILTER_IGNORE) {
		_update_filter_cache(p_process_state, p_instance);
		// All to zero by default.
		memset(blendw, 0, sizeof(real_t) * blend_count);

		for (const int idx : p_instance.filtered_track_indices_cache) {
			blendw[idx] = 1.0; // Filtered goes to one.
		}

		switch (p_filter) {
		case FILTER_IGNORE:
			break; // Will not happen anyway.
		case FILTER_PASS: {
			// Values filtered pass, the rest don't.
			for (int i = 0; i < blend_count; i++) {
				if (blendw[i] == 0) { // Not filtered, does not pass.
					continue;
				}

				blendw[i] = blendr[i] * std::get<7>(p_playback_info);
				if (!Math::is_zero_approx(blendw[i])) {
					any_valid = true;
				}
			}

		} break;
		case FILTER_STOP: {
			// Values filtered don't pass, the rest are blended.

			for (int i = 0; i < blend_count; i++) {
				if (blendw[i] > 0) { // Filtered, does not pass.
					continue;
				}

				blendw[i] = blendr[i] * std::get<7>(p_playback_info);
				if (!Math::is_zero_approx(blendw[i])) {
					any_valid = true;
				}
			}

		} break;
		case FILTER_BLEND: {
			// Filtered values are blended, the rest are passed without blending.

			for (int i = 0; i < blend_count; i++) {
				if (blendw[i] == 1.0) {
					blendw[i] = blendr[i] * std::get<7>(p_playback_info); // Filtered, blend.
				}
				else {
					blendw[i] = blendr[i]; // Not filtered, do not blend.
				}

				if (!Math::is_zero_approx(blendw[i])) {
					any_valid = true;
				}
			}

		} break;
		}
	}
	else {
		for (int i = 0; i < blend_count; i++) {
			// Regular blend.
			blendw[i] = blendr[i] * std::get<7>(p_playback_info);
			if (!Math::is_zero_approx(blendw[i])) {
				any_valid = true;
			}
		}
	}

	if (r_activity) {
		*r_activity = 0;
#ifdef ENABLE_ACTIVITY_TRACKING
		for (int i = 0; i < blend_count; i++) {
			*r_activity = MAX(*r_activity, Math::abs(blendw[i]));
		}
#endif
	}

	// This process, which depends on p_sync is needed to process sync correctly in the case of
	// that a synced AnimationNode exists under an un-synced AnimationNode.
	if (!std::get<4>(p_playback_info) && !p_sync && !any_valid) {
		std::get<1>(p_playback_info) = 0.0;
	}
	p_other.blended = any_valid;
	return p_other.resource->_pre_process(p_process_state, p_other, p_playback_info, p_test_only);
}

void AnimationNode::get_child_nodes(LocalVector<ChildNode>* r_child_nodes) {}

String AnimationNode::get_caption() const
{
	if (endpoint_type == ENDPOINT_START) {
		return "Start";
	}
	if (endpoint_type == ENDPOINT_END) {
		return "End";
	}
	return "Node";
}

void AnimationNode::set_use_sync(bool p_sync) { sync = p_sync; }

bool AnimationNode::is_using_sync() const { return sync; }

void AnimationNode::remove_input(int p_index)
{
	ERR_FAIL_INDEX(p_index, (int64_t)inputs.size());
	inputs.remove_at(p_index);
	emit_changed();
}

bool AnimationNode::set_input_name(int p_input, const String& p_name)
{
	ERR_FAIL_INDEX_V(p_input, (int64_t)inputs.size(), false);
	ERR_FAIL_COND_V(p_name.contains_char('.') || p_name.contains_char('/'), false);
	inputs[p_input] = p_name;
	emit_changed();
	return true;
}

String AnimationNode::get_input_name(int p_input) const
{
	ERR_FAIL_INDEX_V(p_input, (int64_t)inputs.size(), String());
	return inputs[p_input];
}

int AnimationNode::get_input_count() const { return inputs.size(); }

int AnimationNode::find_input(const String& p_name) const
{
	int idx = -1;
	for (int i = 0; i < (int64_t)inputs.size(); i++) {
		if (inputs[i] == p_name) {
			idx = i;
			break;
		}
	}
	return idx;
}

AnimationNode::NodeTimeInfo AnimationNode::_process(ProcessState& p_process_state,
	AnimationNodeInstance& p_instance, const AnimationMixer::PlaybackInfo& p_playback_info,
	bool p_test_only)
{
	double r_ret = 0.0;
	NodeTimeInfo nti;
	std::get<2>(nti) = r_ret;
	return nti;
}

void AnimationNode::set_filter_path(const NodePath& p_path, bool p_enable)
{
	if (p_enable) {
		(void)p_path.hash(); // Make sure the cache is valid.
		filter.insert(p_path);
	}
	else {
		filter.erase(p_path);
	}
	_mark_filters_dirty();
}

void AnimationNode::set_filter_enabled(bool p_enable)
{
	filter_enabled = p_enable;
	_mark_filters_dirty();
}

bool AnimationNode::is_filter_enabled() const { return filter_enabled; }

void AnimationNode::_mark_filters_dirty()
{
	filters_version++;
	if (unlikely(filters_version == 0)) {
		filters_version = 1;
	}
}

void AnimationNode::set_deletable(bool p_closable) { closable = p_closable; }

bool AnimationNode::is_deletable() const { return closable; }

bool AnimationNode::is_process_testing() const
{
	ERR_FAIL_NULL_V(tls_process_state, false);
	return std::get<3>(*(tls_process_state));
}

bool AnimationNode::is_path_filtered(const NodePath& p_path) const { return filter.has(p_path); }

void AnimationNode::_update_filter_cache(
	const ProcessState& p_process_state, const AnimationNodeInstance& p_instance)
{
	bool filters_dirty = p_instance.filters_version != filters_version;
	if (!std::get<2>(p_process_state) && !filters_dirty) {
		return; // Cache is valid.
	}

	p_instance.filtered_track_indices_cache.clear();
	if (p_instance.filtered_track_indices_cache.size() < filter.size()) {
		p_instance.filtered_track_indices_cache.reserve(filter.size());
	}

	for (const NodePath& path : filter) {
		if (const int* p = std::get<1>(p_process_state)->getptr(path)) {
			p_instance.filtered_track_indices_cache.push_back(*p);
		}
	}
	p_instance.filters_version = filters_version;
}

Ref<AnimationNode> AnimationNode::find_node_by_path(const String& p_name) const
{
	Vector<String> split = p_name.split("/");
	Ref<AnimationNode> ret = const_cast<AnimationNode*>(this);
	for (int i = 0; i < split.size(); i++) {
		ret = ret->get_child_by_name(split[i]);
		if (ret.is_null()) {
			break;
		}
	}
	return ret;
}

void AnimationNode::blend_animation_ex(const String& p_animation, double p_time, double p_delta,
	bool p_seeked, bool p_is_external_seeking, real_t p_blend, Animation::LoopedFlag p_looped_flag)
{
	ERR_FAIL_NULL(tls_process_state);
	ERR_FAIL_NULL(current_instance);

	AnimationMixer::PlaybackInfo info;
	std::get<0>(info) = p_time;
	std::get<1>(info) = p_delta;
	std::get<4>(info) = p_seeked;
	std::get<5>(info) = p_is_external_seeking;
	std::get<7>(info) = p_blend;
	std::get<6>(info) = p_looped_flag;

	blend_animation(*tls_process_state, *current_instance, p_animation, info);
}

double AnimationNode::blend_node_ex(const String& p_sub_path, const Ref<AnimationNode>& p_node,
	double p_time, bool p_seek, bool p_is_external_seeking, real_t p_blend, FilterAction p_filter,
	bool p_sync, bool p_test_only)
{
	ERR_FAIL_NULL_V(tls_process_state, 0.0);
	ERR_FAIL_NULL_V(current_instance, 0.0);

	AnimationNodeInstance* other_instance =
		current_instance->get_child_instance_by_path_or_null(p_sub_path);
	ERR_FAIL_NULL_V_MSG(other_instance, 0.0,
		vformat("The sub-path '%s' does not exist under the current node instance.",
			String(p_sub_path)));

	AnimationMixer::PlaybackInfo info;
	std::get<0>(info) = p_time;
	std::get<4>(info) = p_seek;
	std::get<5>(info) = p_is_external_seeking;
	std::get<7>(info) = p_blend;

	NodeTimeInfo nti = blend_node(
		*tls_process_state, *current_instance, other_instance, info, p_filter, p_sync, p_test_only);
	return std::get<0>(nti) - std::get<1>(nti);
}

double AnimationNode::blend_input_ex(int p_input, double p_time, bool p_seek,
	bool p_is_external_seeking, real_t p_blend, FilterAction p_filter, bool p_sync,
	bool p_test_only)
{
	ERR_FAIL_NULL_V(tls_process_state, 0.0);
	ERR_FAIL_NULL_V(current_instance, 0.0);

	AnimationMixer::PlaybackInfo info;
	std::get<0>(info) = p_time;
	std::get<4>(info) = p_seek;
	std::get<5>(info) = p_is_external_seeking;
	std::get<7>(info) = p_blend;

	NodeTimeInfo nti = blend_input(
		*tls_process_state, *current_instance, p_input, info, p_filter, p_sync, p_test_only);
	return std::get<0>(nti) - std::get<1>(nti);
}

#ifdef TOOLS_ENABLED

#endif

AnimationNode::AnimationNode() {}

void AnimationTree::set_root_animation_node(const Ref<AnimationNode>& p_animation_node)
{
	root_animation_node = p_animation_node;
	validation_dirty = true;
	properties_dirty = true;
}

Ref<AnimationNode> AnimationTree::get_root_animation_node() const
{
	return root_animation_node;
}

bool AnimationTree::_blend_pre_process(
	double p_delta, int p_track_count, const AHashMap<NodePath, int>& p_track_map)
{
	_update_properties(); // If properties need updating, update them.

	if (root_animation_node.is_null()) {
		process_state = AnimationNode::ProcessState();
		return false; // Abort after _update_properties() and init process_state.
	}

	if (validation_dirty) {
		_update_connections();
		validation_dirty = false;
	}

	AnimationNodeInstance& instance =
		get_node_instance_by_path(SNAME(Animation::PARAMETERS_BASE_PATH.ascii().get_data()));

	{ // Setup.
		process_pass++;
		if (unlikely(process_pass == 0)) {
			process_pass = 1;
		}

		// Init process state.
		process_state = AnimationNode::ProcessState();
		std::get<0>(process_state) = this;
		std::get<4>(process_state) = true;
		std::get<5>(process_state).clear();
		std::get<6>(process_state) = process_pass;
		std::get<1>(process_state) = &p_track_map;
		std::get<2>(process_state) = track_map_version != last_track_map_version;
		std::get<3>(process_state) = false;

		last_track_map_version = track_map_version;

		// Init node state for root AnimationNode.
		instance.track_weights.resize(p_track_count);
		real_t* src_blendsw = instance.track_weights.ptr();
		for (int i = 0; i < p_track_count; i++) {
			src_blendsw[i] = 1.0; // By default all go to 1 for the root input.
		}
		instance.blended = true;
		instance.path = SNAME(Animation::PARAMETERS_BASE_PATH.ascii().get_data());
	}

	// Process.
	{
		PlaybackInfo pi;
		std::get<1>(pi) = p_delta;

		if (started) {
			started = false;
			// If started, seek.
			std::get<4>(pi) = true;
		}
		else {
			std::get<4>(pi) = false;
		}

		AnimationNode::tls_process_state = &process_state;
		root_animation_node->_pre_process(process_state, instance, pi, false);
		AnimationNode::tls_process_state = nullptr;
	}

	if (!std::get<4>(process_state)) {
		return false; // State is not valid, abort process.
	}

	return true;
}

void AnimationTree::_set_active(bool p_active)
{
	_set_process(p_active);
	started = p_active;
}

void AnimationTree::set_advance_expression_base_node(const NodePath& p_path)
{
	advance_expression_base_node = p_path;
}

NodePath AnimationTree::get_advance_expression_base_node() const
{
	return advance_expression_base_node;
}

bool AnimationTree::is_state_invalid() const { return !std::get<4>(process_state); }

const AHashMap<String, AnimationNode::InvalidInstance>&
AnimationTree::get_invalid_instances() const
{
	return std::get<5>(process_state);
}

PackedStringArray AnimationTree::get_configuration_warnings() const
{
	PackedStringArray warnings = AnimationMixer::get_configuration_warnings();
	if (root_animation_node.is_null()) {
		warnings.push_back(RTR("No root AnimationNode for the graph is set."));
	}
	return warnings;
}

void AnimationTree::_add_validation_error(
	const String& p_path, const String& p_error, int p_input_index) const
{
	AnimationNode::InvalidInstance& invalid_instance = const_cast<AHashMap<String, AnimationNode::InvalidInstance>&>(std::get<5>(process_state))[p_path];

	if (p_input_index == -1) {
		if (invalid_instance.first.find(p_error) == -1) {
			invalid_instance.first.push_back(p_error);
		}
	}
	else {
		for (const AnimationNode::InputError& E : invalid_instance.second) {
			if (E.first == p_input_index) {
				return;
			}
		}
		invalid_instance.second.push_back({p_input_index, p_error});
	}
}

void AnimationTree::_notification(int p_what)
{
	switch (p_what) {
	case NOTIFICATION_ENTER_TREE: {
		_setup_animation_player();
		if (active) {
			_set_process(true);
		}
	} break;
	}
}

NodePath AnimationTree::get_animation_player() const { return animation_player; }

#ifdef ENABLE_ACTIVITY_TRACKING
real_t AnimationTree::get_connection_activity(const String& p_path, int p_connection) const
{
	const AnimationNodeInstance* a = get_node_instance_by_path_or_null(p_path);
	if (!a) {
		return 0;
	}

	const LocalVector<AnimationNodeInstance::Activity>& activity = a->input_activity;
	if (p_connection < 0 || p_connection >= (int64_t)activity.size() ||
		activity[p_connection].first != process_pass) {
		return 0;
	}

	return activity[p_connection].second;
}
#endif

#ifdef TOOLS_ENABLED
String AnimationTree::get_editor_error_message() const
{
	if (!is_active()) {
		return TTR("The AnimationTree is inactive.\nActivate it in the inspector to enable "
				   "playback; check node warnings if activation fails.");
	}
	else if (!is_enabled()) {
		return TTR("The AnimationTree node (or one of its ancestors) has its process mode set to "
				   "Disabled.\nChange the process mode in the inspector to allow playback.");
	}

	return "";
}
#endif

AnimationTree::AnimationTree()
{
	deterministic = true;
	callback_mode_discrete = ANIMATION_CALLBACK_MODE_DISCRETE_FORCE_CONTINUOUS;
}

AnimationTree::~AnimationTree() {}

bool AnimationNode::has_filter() const { return false; }

Ref<AnimationNode> AnimationNode::get_child_by_name(const String& p_name) const
{
	return Ref<AnimationNode>();
}

void AnimationNode::_tree_changed() {}

void AnimationNode::_add_node(const Ref<AnimationNode>& p_node) {}

void AnimationNode::_remove_node(const Ref<AnimationNode>& p_node) {}

bool AnimationNode::add_input(const String& p_name) { return true; }

uint32_t AnimationTree::_get_libraries_property_usage() const { return 0; }

void AnimationTree::_update_properties() const {}

void AnimationTree::_update_connections() {}

void AnimationTree::_setup_animation_player() {}

// --- AnimationNode base methods (moved from animation_node_extension.cpp) ---

AnimationNode::NodeTimeInfo AnimationNode::_pre_process(
	AnimationNode::ProcessState&, AnimationNodeInstance&, AnimationMixer::PlaybackInfo const&, bool)
{
	return AnimationNode::NodeTimeInfo();
}

void AnimationNode::get_argument_options(
	String const&, int, List<String, DefaultAllocator>*) const
{
}

#include "servers/display/display_server.h"

class AnimationNodeBlendSpace final : public AnimationNode
{
	const String ERR_NO_BLEND_POINT = "No blend points exist, so blending cannot take place.";
	const String ERR_NO_TRIANGLE = "No triangles exist, so blending cannot take place.";
	const String ERR_INVALID_POINT =
		"Cyclic sync modes require that all blend points in BlendSpace use non-nested Animation "
		"nodes with a finite, immutable length.";

public:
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
		SYNC_MODE_NONE,			   // Inactive animations are frozen (not advanced).
		SYNC_MODE_INDEPENDENT,	   // Inactive animations advance with weight=0 (previous "sync"
								   // behavior).
		SYNC_MODE_CYCLIC_MUTABLE,  // Time-scaled with blend-weight-dependent cycle length
								   // (self-normalizing).
		SYNC_MODE_CYCLIC_CONSTANT, // Time-scaled to complete one cycle in cyclic_length seconds.
	};

private:
	enum
	{
		MAX_BLEND_POINTS = 64
	};

	using BlendPoint = Pair<Pair<String, Ref<AnimationNode>>, Vector2>;

	using BlendTriangle = Vector3i;

	Dimension dimension = DIMENSION_1D;
	BlendPoint blend_points[MAX_BLEND_POINTS];
	int blend_points_used = 0;

	Vector<BlendTriangle> triangles;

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
	double inverted_cycle_length = 0.0; // Cached 1/cyclic_length.
	LocalVector<double> cached_lengths;
	bool lengths_dirty = true;
	bool is_contain_invalid_point = false;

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

protected:
	virtual void _tree_changed() override;

public:
	Dimension get_dimension() const { return dimension; }

	virtual void validate_node(
		const AnimationTree* p_tree, const String& p_path) const override;
	virtual void get_child_nodes(LocalVector<ChildNode>* r_child_nodes) override;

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

	// 2D triangle methods
	bool has_triangle(int p_x, int p_y, int p_z) const;
	void add_triangle(int p_x, int p_y, int p_z, int p_at_index = -1);
	int get_triangle_point(int p_triangle, int p_point);
	void remove_triangle(int p_triangle);
	int get_triangle_count() const;
	Vector2 get_closest_point(const Vector2& p_point);
	void set_auto_triangles(bool p_enable);
	bool get_auto_triangles() const;

	// Space & snap (1D and 2D)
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

	// Labels
	void set_value_label(const String& p_label);
	String get_value_label() const;
	void set_x_label(const String& p_label);
	String get_x_label() const;
	void set_y_label(const String& p_label);
	String get_y_label() const;

	// Blend & sync modes
	void set_blend_mode(BlendMode p_blend_mode);
	BlendMode get_blend_mode() const;

	void set_cyclic_length(double p_length);
	double get_cyclic_length() const;

#ifndef DISABLE_DEPRECATED
	virtual void set_use_sync(bool p_sync) override;
	virtual bool is_using_sync() const override;
#endif // DISABLE_DEPRECATED

	void set_sync_mode(SyncMode p_sync_mode);
	SyncMode get_sync_mode() const;

	virtual NodeTimeInfo _process(ProcessState& p_process_state, AnimationNodeInstance& p_instance,
		const AnimationMixer::PlaybackInfo& p_playback_info, bool p_test_only = false) override;
	virtual String get_caption() const override;
	virtual Ref<AnimationNode> get_child_by_name(const String& p_name) const override;

	explicit AnimationNodeBlendSpace(Dimension p_dimension = DIMENSION_1D) : dimension(p_dimension)
	{
		root_node = true;
	}
};

#include "servers/display/display_server.h"
#include "servers/display/display_server.h"

#ifndef DISABLE_DEPRECATED
void AnimationNodeBlendSpace::_add_blend_point_bind_compat_110369(
	const Ref<AnimationNode>& p_node, float p_position, int p_at_index)
{
	int n = p_at_index == -1 ? blend_points_used : p_at_index;
	while (find_blend_point_by_name(itos(n)) != -1) {
		n++;
	}
	add_blend_point(p_node, p_position, p_at_index, String(itos(n)));
}

void AnimationNodeBlendSpace::_add_blend_point_bind_compat_110369(
	const Ref<AnimationNode>& p_node, const Vector2& p_position, int p_at_index)
{
	int n = p_at_index == -1 ? blend_points_used : p_at_index;
	while (find_blend_point_by_name(itos(n)) != -1) {
		n++;
	}
	add_blend_point(p_node, p_position, p_at_index, String(itos(n)));
}

void AnimationNodeBlendSpace::_bind_compatibility_methods() {}
#endif // DISABLE_DEPRECATED

Ref<AnimationNode> AnimationNodeBlendSpace::get_child_by_name(const String& p_name) const
{
	int point_index = find_blend_point_by_name(p_name);
	if (point_index != -1) {
		return get_blend_point_node(point_index);
	}
	return Ref<AnimationNode>();
}

void AnimationNodeBlendSpace::_tree_changed()
{
	AnimationNode::_tree_changed();
	_check_can_sync();
}

void AnimationNodeBlendSpace::validate_node(
	const AnimationTree* p_tree, const String& p_path) const
{
	AnimationNode::validate_node(p_tree, p_path);

	if (dimension == DIMENSION_1D) {
		if (get_blend_point_count() == 0) {
			add_validation_error(p_tree, p_path, RTR(ERR_NO_BLEND_POINT));
		}
	}
	else {
		const_cast<AnimationNodeBlendSpace*>(this)->_update_triangles();
		if (get_triangle_count() == 0) {
			add_validation_error(p_tree, p_path, RTR(ERR_NO_TRIANGLE));
		}
	}

	const_cast<AnimationNodeBlendSpace*>(this)->_check_can_sync();
	if (is_contain_invalid_point) {
		add_validation_error(p_tree, p_path, RTR(ERR_INVALID_POINT));
	}
}

void AnimationNodeBlendSpace::get_child_nodes(LocalVector<ChildNode>* r_child_nodes)
{
	for (int i = 0; i < blend_points_used; i++) {
		r_child_nodes->push_back(ChildNode(blend_points[i].first.first, blend_points[i].first.second));
	}
}

void AnimationNodeBlendSpace::add_blend_point(const Ref<AnimationNode>& p_node,
	float p_position, int p_at_index, const String& p_name)
{
	add_blend_point(p_node, Vector2(p_position, 0.0f), p_at_index, p_name);
}

void AnimationNodeBlendSpace::add_blend_point(const Ref<AnimationNode>& p_node,
	const Vector2& p_position, int p_at_index, const String& p_name)
{
	ERR_FAIL_COND(blend_points_used >= MAX_BLEND_POINTS);
	ERR_FAIL_COND(p_node.is_null());
	ERR_FAIL_COND(p_at_index < -1 || p_at_index > blend_points_used);
#ifndef DISABLE_DEPRECATED
	if (p_name == String()) {
		_add_blend_point_bind_compat_110369(p_node, p_position, p_at_index);
		WARN_PRINT_ED("AnimationNodeBlendSpace::add_blend_point: No name provided, using safe "
					  "index as reference. In the future, empty names will be deprecated, so "
					  "explicitly passing a name is recommended.");
		return;
	}
#else
	ERR_FAIL_COND(p_name == String());
#endif

	if (p_at_index == -1 || p_at_index == blend_points_used) {
		p_at_index = blend_points_used;
	}
	else {
		for (int i = blend_points_used; i > p_at_index; i--) {
			blend_points[i] = blend_points[i - 1];
		}
		if (dimension == DIMENSION_2D) {
			for (int i = 0; i < triangles.size(); i++) {
				for (int j = 0; j < 3; j++) {
					if (triangles[i][j] >= p_at_index) {
						triangles.write[i][j]++;
					}
				}
			}
		}
	}

	blend_points[p_at_index] = BlendPoint(Pair<String, Ref<AnimationNode>>(p_name, p_node), p_position);

	_add_node(blend_points[p_at_index].first.second);
	blend_points_used++;

	lengths_dirty = true;
	if (dimension == DIMENSION_2D) {
		_queue_auto_triangles();
	}

	_tree_changed();
}

void AnimationNodeBlendSpace::set_blend_point_position(int p_point, float p_position)
{
	set_blend_point_position(p_point, Vector2(p_position, 0.0f));
}

void AnimationNodeBlendSpace::set_blend_point_position(int p_point, const Vector2& p_position)
{
	ERR_FAIL_INDEX(p_point, blend_points_used);
	blend_points[p_point].second = p_position;
	if (dimension == DIMENSION_2D) {
		_queue_auto_triangles();
	}
}

Vector2 AnimationNodeBlendSpace::get_blend_point_position(int p_point) const
{
	ERR_FAIL_INDEX_V(p_point, MAX_BLEND_POINTS, Vector2());
	return blend_points[p_point].second;
}

float AnimationNodeBlendSpace::get_blend_point_position_1d(int p_point) const
{
	ERR_FAIL_INDEX_V(p_point, MAX_BLEND_POINTS, 0.0f);
	return blend_points[p_point].second.x;
}

void AnimationNodeBlendSpace::set_blend_point_node(
	int p_point, const Ref<AnimationNode>& p_node)
{
	ERR_FAIL_INDEX(p_point, blend_points_used);
	ERR_FAIL_COND(p_node.is_null());

	if (blend_points[p_point].first.second.is_valid()) {
		_remove_node(blend_points[p_point].first.second);
	}
	blend_points[p_point].first.second = p_node;
	_add_node(blend_points[p_point].first.second);

	lengths_dirty = true;
	_tree_changed();
}

Ref<AnimationNode> AnimationNodeBlendSpace::get_blend_point_node(int p_point) const
{
	ERR_FAIL_INDEX_V(p_point, MAX_BLEND_POINTS, Ref<AnimationNode>());
	return blend_points[p_point].first.second;
}

void AnimationNodeBlendSpace::set_blend_point_name(int p_point, const String& p_name)
{
	ERR_FAIL_INDEX(p_point, blend_points_used);
	ERR_FAIL_COND(p_name.is_empty());
	blend_points[p_point].first.first = p_name;
}

const String& AnimationNodeBlendSpace::get_blend_point_name(int p_point) const
{
	const static String empty = String();
	ERR_FAIL_INDEX_V(p_point, blend_points_used, empty);
	return blend_points[p_point].first.first;
}

int AnimationNodeBlendSpace::find_blend_point_by_name(const String& p_name) const
{
	for (int i = 0; i < blend_points_used; i++) {
		if (blend_points[i].first.first == p_name) {
			return i;
		}
	}
	return -1;
}

void AnimationNodeBlendSpace::remove_blend_point(int p_point)
{
	ERR_FAIL_INDEX(p_point, blend_points_used);
	if (blend_points[p_point].first.second.is_valid()) {
		_remove_node(blend_points[p_point].first.second);
	}
	for (int i = p_point; i < blend_points_used - 1; i++) {
		blend_points[i] = blend_points[i + 1];
	}
	blend_points[blend_points_used - 1] = BlendPoint();
	blend_points_used--;

	if (dimension == DIMENSION_2D) {
		for (int i = triangles.size() - 1; i >= 0; i--) {
			if (triangles[i][0] == p_point || triangles[i][1] == p_point ||
				triangles[i][2] == p_point) {
				triangles.remove_at(i);
			}
			else {
				for (int j = 0; j < 3; j++) {
					if (triangles[i][j] > p_point) {
						triangles.write[i][j]--;
					}
				}
			}
		}
		_queue_auto_triangles();
	}

	lengths_dirty = true;
	_tree_changed();
}

int AnimationNodeBlendSpace::get_blend_point_count() const { return blend_points_used; }

void AnimationNodeBlendSpace::reorder_blend_point(int p_from_index, int p_to_index)
{
	ERR_FAIL_INDEX(p_from_index, blend_points_used);
	ERR_FAIL_INDEX(p_to_index, blend_points_used);
	if (p_from_index == p_to_index) {
		return;
	}
	SWAP(blend_points[p_from_index], blend_points[p_to_index]);
	if (dimension == DIMENSION_2D) {
		for (int i = 0; i < triangles.size(); i++) {
			for (int j = 0; j < 3; j++) {
				if (triangles[i][j] == p_from_index) {
					triangles.write[i][j] = p_to_index;
				}
				else if (triangles[i][j] == p_to_index) {
					triangles.write[i][j] = p_from_index;
				}
			}
		}
	}
	lengths_dirty = true;
	_tree_changed();
}

bool AnimationNodeBlendSpace::has_triangle(int p_x, int p_y, int p_z) const
{
	ERR_FAIL_INDEX_V(p_x, blend_points_used, false);
	ERR_FAIL_INDEX_V(p_y, blend_points_used, false);
	ERR_FAIL_INDEX_V(p_z, blend_points_used, false);

	BlendTriangle t(p_x, p_y, p_z);

	SortArray<int> sort;
	sort.sort(&t[0], 3);

	for (int i = 0; i < triangles.size(); i++) {
		bool all_equal = (triangles[i] == t);
		if (all_equal) {
			return true;
		}
	}

	return false;
}

void AnimationNodeBlendSpace::add_triangle(int p_x, int p_y, int p_z, int p_at_index)
{
	ERR_FAIL_INDEX(p_x, blend_points_used);
	ERR_FAIL_INDEX(p_y, blend_points_used);
	ERR_FAIL_INDEX(p_z, blend_points_used);

	_update_triangles();

	BlendTriangle t(p_x, p_y, p_z);

	SortArray<int> sort;
	sort.sort(&t[0], 3);

	for (int i = 0; i < triangles.size(); i++) {
		bool all_equal = (triangles[i] == t);
		ERR_FAIL_COND(all_equal);
	}

	if (p_at_index == -1 || p_at_index == triangles.size()) {
		triangles.push_back(t);
	}
	else {
		triangles.insert(p_at_index, t);
	}
}

int AnimationNodeBlendSpace::get_triangle_point(int p_triangle, int p_point)
{
	_update_triangles();

	ERR_FAIL_INDEX_V(p_point, 3, -1);
	ERR_FAIL_INDEX_V(p_triangle, triangles.size(), -1);
	return triangles[p_triangle][p_point];
}

void AnimationNodeBlendSpace::remove_triangle(int p_triangle)
{
	ERR_FAIL_INDEX(p_triangle, triangles.size());
	triangles.remove_at(p_triangle);
}

int AnimationNodeBlendSpace::get_triangle_count() const { return triangles.size(); }

void AnimationNodeBlendSpace::set_min_space(float p_min)
{
	min_space.x = p_min;
	if (min_space.x >= max_space.x) {
		min_space.x = max_space.x - 1;
	}
}

void AnimationNodeBlendSpace::set_min_space(const Vector2& p_min)
{
	min_space = p_min;
	if (min_space.x >= max_space.x) {
		min_space.x = max_space.x - 1;
	}
	if (min_space.y >= max_space.y) {
		min_space.y = max_space.y - 1;
	}
}

Vector2 AnimationNodeBlendSpace::get_min_space() const { return min_space; }

float AnimationNodeBlendSpace::get_min_space_1d() const { return min_space.x; }

void AnimationNodeBlendSpace::set_max_space(float p_max)
{
	max_space.x = p_max;
	if (max_space.x <= min_space.x) {
		max_space.x = min_space.x + 1;
	}
}

void AnimationNodeBlendSpace::set_max_space(const Vector2& p_max)
{
	max_space = p_max;
	if (max_space.x <= min_space.x) {
		max_space.x = min_space.x + 1;
	}
	if (max_space.y <= min_space.y) {
		max_space.y = min_space.y + 1;
	}
}

Vector2 AnimationNodeBlendSpace::get_max_space() const { return max_space; }

float AnimationNodeBlendSpace::get_max_space_1d() const { return max_space.x; }

void AnimationNodeBlendSpace::set_snap(float p_snap) { snap.x = p_snap; }

void AnimationNodeBlendSpace::set_snap(const Vector2& p_snap) { snap = p_snap; }

Vector2 AnimationNodeBlendSpace::get_snap() const { return snap; }

float AnimationNodeBlendSpace::get_snap_1d() const { return snap.x; }

void AnimationNodeBlendSpace::set_value_label(const String& p_label) { value_label = p_label; }

String AnimationNodeBlendSpace::get_value_label() const { return value_label; }

void AnimationNodeBlendSpace::set_x_label(const String& p_label) { x_label = p_label; }

String AnimationNodeBlendSpace::get_x_label() const { return x_label; }

void AnimationNodeBlendSpace::set_y_label(const String& p_label) { y_label = p_label; }

String AnimationNodeBlendSpace::get_y_label() const { return y_label; }

void AnimationNodeBlendSpace::_set_triangles(const Vector<int>& p_triangles)
{
	triangles.clear();
	if (p_triangles.size() % 3 != 0) {
		return;
	}
	for (int i = 0; i < p_triangles.size(); i += 3) {
		add_triangle(p_triangles[i + 0], p_triangles[i + 1], p_triangles[i + 2]);
	}
}

#ifndef DISABLE_DEPRECATED
void AnimationNodeBlendSpace::_retry_set_triangles(const Vector<int>& p_triangles)
{
	for (int i = 0; i < p_triangles.size(); i += 3) {
		int x = p_triangles[i + 0];
		int y = p_triangles[i + 1];
		int z = p_triangles[i + 2];
		if (x >= blend_points_used || y >= blend_points_used || z >= blend_points_used ||
			has_triangle(x, y, z)) {
			continue;
		}
		add_triangle(x, y, z);
	}
}
#endif // DISABLE_DEPRECATED

Vector<int> AnimationNodeBlendSpace::_get_triangles() const
{
	Vector<int> t;
	if (auto_triangles && triangles_dirty) {
		return t;
	}

	t.resize(triangles.size() * 3);
	for (int i = 0; i < triangles.size(); i++) {
		t.write[i * 3 + 0] = triangles[i][0];
		t.write[i * 3 + 1] = triangles[i][1];
		t.write[i * 3 + 2] = triangles[i][2];
	}
	return t;
}

Vector2 AnimationNodeBlendSpace::get_closest_point(const Vector2& p_point)
{
	_update_triangles();

	if (triangles.is_empty()) {
		return Vector2();
	}

	Vector2 best_point;
	bool first = true;

	for (int i = 0; i < triangles.size(); i++) {
		Vector2 points[3];
		for (int j = 0; j < 3; j++) {
			points[j] = get_blend_point_position(get_triangle_point(i, j));
		}

		if (Geometry2D::is_point_in_triangle(p_point, points[0], points[1], points[2])) {
			return p_point;
		}

		for (int j = 0; j < 3; j++) {
			const Vector2 segment_a = points[j];
			const Vector2 segment_b = points[(j + 1) % 3];
			Vector2 closest_point =
				Geometry2D::get_closest_point_to_segment(p_point, segment_a, segment_b);
			if (first || closest_point.distance_to(p_point) < best_point.distance_to(p_point)) {
				best_point = closest_point;
				first = false;
			}
		}
	}

	return best_point;
}

void AnimationNodeBlendSpace::_blend_triangle(
	const Vector2& p_pos, const LocalVector<Vector2>& p_points, LocalVector<float>& r_weights)
{
	if (p_pos.is_equal_approx(p_points[0])) {
		r_weights[0] = 1;
		r_weights[1] = 0;
		r_weights[2] = 0;
		return;
	}
	if (p_pos.is_equal_approx(p_points[1])) {
		r_weights[0] = 0;
		r_weights[1] = 1;
		r_weights[2] = 0;
		return;
	}
	if (p_pos.is_equal_approx(p_points[2])) {
		r_weights[0] = 0;
		r_weights[1] = 0;
		r_weights[2] = 1;
		return;
	}

	Vector2 v0 = p_points[1] - p_points[0];
	Vector2 v1 = p_points[2] - p_points[0];
	Vector2 v2 = p_pos - p_points[0];

	float d00 = v0.dot(v0);
	float d01 = v0.dot(v1);
	float d11 = v1.dot(v1);
	float d20 = v2.dot(v0);
	float d21 = v2.dot(v1);
	float denom = (d00 * d11 - d01 * d01);
	if (denom == 0) {
		r_weights[0] = 1;
		r_weights[1] = 0;
		r_weights[2] = 0;
		return;
	}
	float v = (d11 * d20 - d01 * d21) / denom;
	float w = (d00 * d21 - d01 * d20) / denom;
	float u = 1.0f - v - w;

	r_weights[0] = u;
	r_weights[1] = v;
	r_weights[2] = w;
}

void AnimationNodeBlendSpace::_check_can_sync()
{
	is_contain_invalid_point = false;
	if (sync_mode < SYNC_MODE_CYCLIC_MUTABLE) {
		return;
	}
	for (int i = 0; i < blend_points_used; i++) {
		Ref<AnimationNodeBlendNode> na = blend_points[i].first.second;
		if (na.is_null() || na->get_node_type() != AnimationNodeBlendNode::NODE_ANIMATION) {
			is_contain_invalid_point = true;
			break;
		}
	}
}

String AnimationNodeBlendSpace::get_caption() const
{
	return dimension == DIMENSION_2D ? "BlendSpace2D" : "BlendSpace1D";
}

void AnimationNodeBlendSpace::set_auto_triangles(bool p_enable)
{
	if (auto_triangles == p_enable) {
		return;
	}

	auto_triangles = p_enable;
	_queue_auto_triangles();
}

bool AnimationNodeBlendSpace::get_auto_triangles() const { return auto_triangles; }

void AnimationNodeBlendSpace::set_blend_mode(BlendMode p_blend_mode)
{
	blend_mode = p_blend_mode;
}

AnimationNodeBlendSpace::BlendMode AnimationNodeBlendSpace::get_blend_mode() const
{
	return blend_mode;
}

#ifndef DISABLE_DEPRECATED
void AnimationNodeBlendSpace::set_use_sync(bool p_sync)
{
	sync_mode = p_sync ? SYNC_MODE_INDEPENDENT : SYNC_MODE_NONE;
}

bool AnimationNodeBlendSpace::is_using_sync() const { return sync_mode != SYNC_MODE_NONE; }
#endif // DISABLE_DEPRECATED

void AnimationNodeBlendSpace::set_sync_mode(SyncMode p_sync_mode)
{
	sync_mode = p_sync_mode;
	_check_can_sync();
}

AnimationNodeBlendSpace::SyncMode AnimationNodeBlendSpace::get_sync_mode() const
{
	return sync_mode;
}

void AnimationNodeBlendSpace::set_cyclic_length(double p_length)
{
	cyclic_length = p_length;
	inverted_cycle_length = (p_length > CMP_EPSILON) ? (1.0 / p_length) : 0.0;
}

double AnimationNodeBlendSpace::get_cyclic_length() const { return cyclic_length; }

AnimationNode::NodeTimeInfo AnimationNodeBlendSpace::_process(
	AnimationNode::ProcessState& r_process_state, AnimationNodeInstance& p_instance,
	const AnimationMixer::PlaybackInfo& p_playback_info, bool p_test_only)
{
	return AnimationNode::NodeTimeInfo();
}

void AnimationNodeBlendSpace::_update_triangles() {}

void AnimationNodeBlendSpace::_queue_auto_triangles() {}

#include "servers/display/display_server.h"
#include "servers/display/display_server.h"

LocalVector<String> (*AnimationNodeBlendNode::get_editable_animation_list)() = nullptr;

void AnimationNodeBlendNode::validate_node(
	const AnimationTree* p_tree, const String& p_path) const
{
	AnimationNode::validate_node(p_tree, p_path);

	if (node_type == NODE_ANIMATION) {
		const Ref<Animation>& animation_resource = p_tree->get_animation_or_null(animation);
		if (animation_resource.is_null()) {
			add_validation_error(
				p_tree, p_path, vformat(RTR("Animation '%s' not found."), animation));
		}
	}
}

bool AnimationNodeBlendNode::is_parameter_read_only(const String& p_parameter) const
{
	if (AnimationNode::is_parameter_read_only(p_parameter)) {
		return true;
	}

	if (node_type == NODE_ONESHOT) {
		return p_parameter == active || p_parameter == internal_active;
	}
	if (node_type == NODE_TRANSITION) {
		return p_parameter == current_state || p_parameter == current_index;
	}
	return false;
}

String AnimationNodeBlendNode::get_caption() const
{
	switch (node_type) {
	case NODE_ANIMATION:
		return "Animation";
	case NODE_ONESHOT:
		return "OneShot";
	case NODE_ADD:
		return three_way ? "Add3" : "Add2";
	case NODE_BLEND:
		return three_way ? "Blend3" : "Blend2";
	case NODE_SUB:
		return "Sub2";
	case NODE_TIME_SCALE:
		return "TimeScale";
	case NODE_TIME_SEEK:
		return "TimeSeek";
	case NODE_TRANSITION:
		return "Transition";
	case NODE_OUTPUT:
		return "Output";
	}
	return "Node";
}

bool AnimationNodeBlendNode::has_filter() const
{
	switch (node_type) {
	case NODE_ONESHOT:
	case NODE_ADD:
	case NODE_SUB:
		return true;
	case NODE_BLEND:
		return !three_way;
	case NODE_ANIMATION:
	case NODE_TIME_SCALE:
	case NODE_TIME_SEEK:
	case NODE_TRANSITION:
	case NODE_OUTPUT:
		return false;
	}
	return false;
}

AnimationNode::NodeTimeInfo AnimationNodeBlendNode::_process(ProcessState& p_process_state,
	AnimationNodeInstance& p_instance, const AnimationMixer::PlaybackInfo& p_playback_info,
	bool p_test_only)
{
	if (node_type == NODE_OUTPUT) {
		AnimationMixer::PlaybackInfo pi = p_playback_info;
		std::get<7>(pi) = 1.0;
		return blend_input(p_process_state, p_instance, 0, pi, FILTER_IGNORE, true, p_test_only);
	}
	return AnimationNode::NodeTimeInfo();
}

void AnimationNodeBlendNode::set_animation(const String& p_name)
{
	animation = p_name;
	animation_version++;
	if (unlikely(animation_version == 0)) {
		animation_version = 1;
	}
	emit_changed();
}

String AnimationNodeBlendNode::get_animation() const { return animation; }

void AnimationNodeBlendNode::set_play_mode(PlayMode p_play_mode) { play_mode = p_play_mode; }

AnimationNodeBlendNode::PlayMode AnimationNodeBlendNode::get_play_mode() const
{
	return play_mode;
}

void AnimationNodeBlendNode::set_backward(
	AnimationNodeInstance& p_instance, ProcessState& p_process_state, bool p_backward)
{
}

bool AnimationNodeBlendNode::is_backward(
	AnimationNodeInstance& p_instance, ProcessState& p_process_state) const
{
	return false;
}

void AnimationNodeBlendNode::set_advance_on_start(bool p_advance_on_start)
{
	advance_on_start = p_advance_on_start;
}

bool AnimationNodeBlendNode::is_advance_on_start() const { return advance_on_start; }

void AnimationNodeBlendNode::set_use_custom_timeline(bool p_use_custom_timeline)
{
	use_custom_timeline = p_use_custom_timeline;
}

bool AnimationNodeBlendNode::is_using_custom_timeline() const { return use_custom_timeline; }

void AnimationNodeBlendNode::set_timeline_length(double p_length) { timeline_length = p_length; }

double AnimationNodeBlendNode::get_timeline_length() const { return timeline_length; }

void AnimationNodeBlendNode::set_stretch_time_scale(bool p_stretch_time_scale)
{
	stretch_time_scale = p_stretch_time_scale;
}

bool AnimationNodeBlendNode::is_stretching_time_scale() const { return stretch_time_scale; }

void AnimationNodeBlendNode::set_start_offset(double p_offset) { start_offset = p_offset; }

double AnimationNodeBlendNode::get_start_offset() const { return start_offset; }

void AnimationNodeBlendNode::set_loop_mode(Animation::LoopMode p_loop_mode)
{
	loop_mode = p_loop_mode;
}

Animation::LoopMode AnimationNodeBlendNode::get_loop_mode() const { return loop_mode; }

void AnimationNodeBlendNode::_update_animation_cache(
	AnimationTree* p_tree, AnimationNodeInstance& p_instance) const
{
	if (p_instance.cached_animation_version == animation_version) {
		return;
	}

	const Ref<Animation>& anim = p_tree->get_animation_or_null(animation);
	if (anim.is_null()) {
		return;
	}

	p_instance.cached_animation = anim;
	p_instance.cached_animation_version = animation_version;
}

void AnimationNodeBlendNode::set_fade_in_time(double p_time) { fade_in = p_time; }

double AnimationNodeBlendNode::get_fade_in_time() const { return fade_in; }

void AnimationNodeBlendNode::set_fade_out_time(double p_time) { fade_out = p_time; }

double AnimationNodeBlendNode::get_fade_out_time() const { return fade_out; }

void AnimationNodeBlendNode::set_fade_in_curve(const Ref<Curve>& p_curve)
{
	fade_in_curve = p_curve;
}

Ref<Curve> AnimationNodeBlendNode::get_fade_in_curve() const { return fade_in_curve; }

void AnimationNodeBlendNode::set_fade_out_curve(const Ref<Curve>& p_curve)
{
	fade_out_curve = p_curve;
}

Ref<Curve> AnimationNodeBlendNode::get_fade_out_curve() const { return fade_out_curve; }

void AnimationNodeBlendNode::set_auto_restart_enabled(bool p_enabled) { auto_restart = p_enabled; }

void AnimationNodeBlendNode::set_auto_restart_delay(double p_time) { auto_restart_delay = p_time; }

void AnimationNodeBlendNode::set_auto_restart_random_delay(double p_time)
{
	auto_restart_random_delay = p_time;
}

bool AnimationNodeBlendNode::is_auto_restart_enabled() const { return auto_restart; }

double AnimationNodeBlendNode::get_auto_restart_delay() const { return auto_restart_delay; }

double AnimationNodeBlendNode::get_auto_restart_random_delay() const
{
	return auto_restart_random_delay;
}

void AnimationNodeBlendNode::set_mix_mode(MixMode p_mix) { mix = p_mix; }

AnimationNodeBlendNode::MixMode AnimationNodeBlendNode::get_mix_mode() const { return mix; }

void AnimationNodeBlendNode::set_break_loop_at_end(bool p_enable) { break_loop_at_end = p_enable; }

bool AnimationNodeBlendNode::is_loop_broken_at_end() const { return break_loop_at_end; }

void AnimationNodeBlendNode::set_abort_on_reset(bool p_enable) { abort_on_reset = p_enable; }

bool AnimationNodeBlendNode::is_aborted_on_reset() const { return abort_on_reset; }

void AnimationNodeBlendNode::set_explicit_elapse(bool p_enable) { explicit_elapse = p_enable; }

bool AnimationNodeBlendNode::is_explicit_elapse() const { return explicit_elapse; }

void AnimationNodeBlendNode::set_input_count(int p_inputs)
{
	while (get_input_count() < p_inputs) {
		add_input("state_" + itos(get_input_count()));
	}
	while (get_input_count() > p_inputs) {
		remove_input(get_input_count() - 1);
	}
}

bool AnimationNodeBlendNode::add_input(const String& p_name)
{
	if (AnimationNode::add_input(p_name)) {
		if (node_type == NODE_TRANSITION) {
			input_data.push_back(INPUT_RESET);
		}
		return true;
	}
	return false;
}

void AnimationNodeBlendNode::remove_input(int p_index)
{
	if (node_type == NODE_TRANSITION) {
		input_data.remove_at(p_index);
	}
	AnimationNode::remove_input(p_index);
}

bool AnimationNodeBlendNode::set_input_name(int p_input, const String& p_name)
{
	if (node_type == NODE_TRANSITION) {
		return false;
	}
	return AnimationNode::set_input_name(p_input, p_name);
}

void AnimationNodeBlendNode::set_input_as_auto_advance(int p_input, bool p_enable)
{
	ERR_FAIL_INDEX(p_input, (int)input_data.size());
	if (p_enable) { input_data[p_input] |= INPUT_AUTO_ADVANCE; } else { input_data[p_input] &= ~INPUT_AUTO_ADVANCE; }
}

bool AnimationNodeBlendNode::is_input_set_as_auto_advance(int p_input) const
{
	ERR_FAIL_INDEX_V(p_input, (int)input_data.size(), false);
	return (input_data[p_input] & INPUT_AUTO_ADVANCE) != 0;
}

void AnimationNodeBlendNode::set_input_break_loop_at_end(int p_input, bool p_enable)
{
	ERR_FAIL_INDEX(p_input, (int)input_data.size());
	if (p_enable) { input_data[p_input] |= INPUT_BREAK_LOOP; } else { input_data[p_input] &= ~INPUT_BREAK_LOOP; }
}

bool AnimationNodeBlendNode::is_input_loop_broken_at_end(int p_input) const
{
	ERR_FAIL_INDEX_V(p_input, (int)input_data.size(), false);
	return (input_data[p_input] & INPUT_BREAK_LOOP) != 0;
}

void AnimationNodeBlendNode::set_input_reset(int p_input, bool p_enable)
{
	ERR_FAIL_INDEX(p_input, (int)input_data.size());
	if (p_enable) { input_data[p_input] |= INPUT_RESET; } else { input_data[p_input] &= ~INPUT_RESET; }
}

bool AnimationNodeBlendNode::is_input_reset(int p_input) const
{
	ERR_FAIL_INDEX_V(p_input, (int)input_data.size(), true);
	return (input_data[p_input] & INPUT_RESET) != 0;
}

void AnimationNodeBlendNode::set_xfade_time(double p_fade) { xfade_time = p_fade; }

double AnimationNodeBlendNode::get_xfade_time() const { return xfade_time; }

void AnimationNodeBlendNode::set_xfade_curve(const Ref<Curve>& p_curve) { xfade_curve = p_curve; }

Ref<Curve> AnimationNodeBlendNode::get_xfade_curve() const { return xfade_curve; }

void AnimationNodeBlendNode::set_allow_transition_to_self(bool p_enable)
{
	allow_transition_to_self = p_enable;
}

bool AnimationNodeBlendNode::is_allow_transition_to_self() const
{
	return allow_transition_to_self;
}

AnimationNodeBlendNode::AnimationNodeBlendNode(NodeType p_type, bool p_three_way)
	: node_type(p_type), three_way(p_three_way)
{
	switch (node_type) {
	case NODE_ANIMATION: {
		root_node = true;
	} break;
	case NODE_ONESHOT: {
		add_input("in");
		add_input("shot");
	} break;
	case NODE_ADD: {
		if (three_way) {
			add_input("-add");
			add_input("in");
			add_input("+add");
		}
		else {
			add_input("in");
			add_input("add");
		}
	} break;
	case NODE_BLEND: {
		if (three_way) {
			add_input("-blend");
			add_input("in");
			add_input("+blend");
		}
		else {
			add_input("in");
			add_input("blend");
		}
	} break;
	case NODE_SUB: {
		add_input("in");
		add_input("sub");
	} break;
	case NODE_TIME_SCALE:
	case NODE_TIME_SEEK: {
		add_input("in");
	} break;
	case NODE_TRANSITION:
		break;
	case NODE_OUTPUT: {
		add_input("output");
	} break;
	}
}

Ref<AnimationNode> AnimationNodeBlendTree::get_node(const String& p_name) const
{
	const Node* node = nodes.getptr(p_name);
	ERR_FAIL_NULL_V(node, Ref<AnimationNode>());
	return node->first;
}

void AnimationNodeBlendTree::set_node_position(const String& p_node, const Vector2& p_position)
{
	ERR_FAIL_COND(!nodes.has(p_node));
	nodes[p_node].second.first = p_position;
}

Vector2 AnimationNodeBlendTree::get_node_position(const String& p_node) const
{
	ERR_FAIL_COND_V(!nodes.has(p_node), Vector2());
	return nodes[p_node].second.first;
}

void AnimationNodeBlendTree::get_child_nodes(LocalVector<ChildNode>* r_child_nodes)
{
	for (const KeyValue<String, Node>& E : nodes) {
		r_child_nodes->push_back(ChildNode(E.key, E.value.first));
	}
}

bool AnimationNodeBlendTree::has_node(const String& p_name) const { return nodes.has(p_name); }

const LocalVector<String>* AnimationNodeBlendTree::get_node_connection_array(
	const String& p_name) const
{
	const Node* node = nodes.getptr(p_name);
	ERR_FAIL_NULL_V(node, nullptr);
	return &node->second.second;
}

AnimationNodeBlendTree::ConnectionError AnimationNodeBlendTree::can_connect_node(
	const String& p_input_node, int p_input_index, const String& p_output_node) const
{
	if (!nodes.has(p_output_node) || p_output_node == SceneString(output)) {
		return CONNECTION_ERROR_NO_OUTPUT;
	}

	if (!nodes.has(p_input_node)) {
		return CONNECTION_ERROR_NO_INPUT;
	}

	if (p_input_node == p_output_node) {
		return CONNECTION_ERROR_SAME_NODE;
	}

	Ref<AnimationNode> input = nodes[p_input_node].first;

	if (p_input_index < 0 || p_input_index >= (int)nodes[p_input_node].second.second.size()) {
		return CONNECTION_ERROR_NO_INPUT_INDEX;
	}

	if (nodes[p_input_node].second.second[p_input_index] != String()) {
		return CONNECTION_ERROR_CONNECTION_EXISTS;
	}

	for (const KeyValue<String, Node>& E : nodes) {
		for (uint32_t i = 0; i < E.value.second.second.size(); i++) {
			const String output = E.value.second.second[i];
			if (output == p_output_node) {
				return CONNECTION_ERROR_CONNECTION_EXISTS;
			}
		}
	}
	return CONNECTION_OK;
}

String AnimationNodeBlendTree::get_caption() const { return "BlendTree"; }

AnimationNode::NodeTimeInfo AnimationNodeBlendTree::_process(ProcessState& p_process_state,
	AnimationNodeInstance& p_instance, const AnimationMixer::PlaybackInfo& p_playback_info,
	bool p_test_only)
{
	const Ref<AnimationNodeBlendNode> output = nodes[SceneString(output)].first;
	ERR_FAIL_COND_V(
		output.is_null() || output->get_node_type() != AnimationNodeBlendNode::NODE_OUTPUT,
		NodeTimeInfo());

	AnimationMixer::PlaybackInfo pi = p_playback_info;
	std::get<7>(pi) = 1.0;

	AnimationNodeInstance& output_instance =
		p_instance.get_child_instance_by_path(SceneString(output));
	return _blend_node(p_process_state, p_instance, output_instance, pi, FILTER_IGNORE, true,
		p_test_only, nullptr);
}

LocalVector<String> AnimationNodeBlendTree::get_node_list() const
{
	LocalVector<String> list;
	list.reserve(nodes.size());
	for (const KeyValue<String, Node>& E : nodes) {
		list.push_back(E.key);
	}
	list.sort();
	return list;
}

void AnimationNodeBlendTree::set_graph_offset(const Vector2& p_graph_offset)
{
	graph_offset = p_graph_offset;
}

Vector2 AnimationNodeBlendTree::get_graph_offset() const { return graph_offset; }

Ref<AnimationNode> AnimationNodeBlendTree::get_child_by_name(const String& p_name) const
{
	return get_node(p_name);
}

void AnimationNodeBlendTree::_tree_changed() { AnimationNode::_tree_changed(); }

void AnimationNodeBlendTree::validate_node(
	const AnimationTree* p_tree, const String& p_path) const
{
	AnimationNode::validate_node(p_tree, p_path);

	// Validate output connection.
	{
		const LocalVector<String>* output_connections =
			get_node_connection_array(SceneString(output));
		const String& node_name = output_connections->operator[](0);

		if (const Node* child_node = nodes.getptr(node_name); !child_node) {
			add_validation_error(p_tree, String(p_path) + SceneString(output) + "/",
				RTR("Nothing connected to output."));
		}
	}

	// Rest of children.
	for (const KeyValue<String, Node>& E : nodes) {
		const Node& child = E.value;

		// Skip output node, already validated.
		if (E.key == SceneString(output)) {
			continue;
		}

		for (uint32_t input = 0; input < child.second.second.size(); input++) {
			const String& connected_node_name = child.second.second[input];
			if (const Node* connected_to = nodes.getptr(connected_node_name); !connected_to) {
				String path = String(p_path) + String(E.key) + "/";
				add_validation_error(p_tree, path, "Nothing connected to", input);
			}
		}
	}
}

#ifdef TOOLS_ENABLED
void AnimationNodeBlendTree::get_argument_options(
	const String& p_function, int p_idx, List<String>* r_options) const
{
	const String pf = p_function;
	bool add_node_options = false;
	if (p_idx == 0) {
		add_node_options =
			(pf == "get_node" || pf == "has_node" || pf == "rename_node" || pf == "remove_node" ||
				pf == "set_node_position" || pf == "get_node_position" || pf == "connect_node" ||
				pf == "disconnect_node");
	}
	else if (p_idx == 2) {
		add_node_options = (pf == "connect_node" || pf == "disconnect_node");
	}
	if (add_node_options) {
		for (const KeyValue<String, Node>& E : nodes) {
			r_options->push_back(String(E.key).quote());
		}
	}
	AnimationNode::get_argument_options(p_function, p_idx, r_options);
}
#endif

void AnimationNodeBlendTree::_initialize_node_tree()
{
	Ref<AnimationNodeBlendNode> output;
	output.instantiate(AnimationNodeBlendNode::NODE_OUTPUT);
	Node n;
	n.first = output;
	n.second.first = Vector2(300, 150);
	n.second.second.resize(1);
	nodes[SceneString(output)] = std::move(n);
}

AnimationNodeBlendTree::AnimationNodeBlendTree()
{
	root_node = true;
	_initialize_node_tree();
}

void AnimationNodeBlendTree::reset_state() {}

#include "servers/display/display_server.h"
#include "servers/display/display_server.h"

class AnimationNodeStateMachineTransition : public Resource
{
public:
	enum SwitchMode
	{
		SWITCH_MODE_IMMEDIATE,
		SWITCH_MODE_SYNC,
		SWITCH_MODE_AT_END,
	};

	enum AdvanceMode
	{
		ADVANCE_MODE_DISABLED,
		ADVANCE_MODE_ENABLED,
		ADVANCE_MODE_AUTO,
	};

private:
	SwitchMode switch_mode = SWITCH_MODE_IMMEDIATE;
	AdvanceMode advance_mode = ADVANCE_MODE_ENABLED;
	String advance_condition;
	String advance_condition_name;
	float xfade_time = 0.0;
	Ref<Curve> xfade_curve;
	bool break_loop_at_end = false;
	bool reset = true;
	int priority = 1;
	String advance_expression;

	friend class AnimationNodeStateMachinePlayback;
	Ref<Expression> expression;

protected:

public:
	void set_switch_mode(SwitchMode p_mode);
	SwitchMode get_switch_mode() const;

	void set_advance_mode(AdvanceMode p_mode);
	AdvanceMode get_advance_mode() const;

	void set_advance_condition(const String& p_condition);
	String get_advance_condition() const;

	String get_advance_condition_name() const;

	void set_advance_expression(const String& p_expression);
	String get_advance_expression() const;

	void set_xfade_time(float p_xfade);
	float get_xfade_time() const;

	void set_break_loop_at_end(bool p_enable);
	bool is_loop_broken_at_end() const;

	void set_reset(bool p_reset);
	bool is_reset() const;

	void set_xfade_curve(const Ref<Curve>& p_curve);
	Ref<Curve> get_xfade_curve() const;

	void set_priority(int p_priority);
	int get_priority() const;

	AnimationNodeStateMachineTransition();
};

class AnimationNodeStateMachinePlayback;

class AnimationNodeStateMachine final : public AnimationNode
{
public:
	enum StateMachineType
	{
		STATE_MACHINE_TYPE_ROOT,
		STATE_MACHINE_TYPE_NESTED,
		STATE_MACHINE_TYPE_GROUPED,
	};

private:
	friend class AnimationNodeStateMachinePlayback;

	StateMachineType state_machine_type = STATE_MACHINE_TYPE_ROOT;

	using State = Pair<Ref<AnimationNode>, Vector2>;

	HashMap<String, State> states;
	bool allow_transition_to_self = false;
	bool reset_ends = false;

	String playback = "playback";

	Vector2 graph_offset;
	bool _can_connect(const String& p_name);

protected:
	bool _check_advance_condition(const Ref<AnimationNodeStateMachine> p_state_machine,
		const Ref<AnimationNodeStateMachineTransition> p_transition) const;

	virtual void _tree_changed() override;

	virtual void reset_state() override;

public:
	virtual void validate_node(
		const AnimationTree* p_tree, const String& p_path) const override;

	virtual bool is_parameter_read_only(const String& p_parameter) const override;

	void add_node(
		const String& p_name, Ref<AnimationNode> p_node, const Vector2& p_position = Vector2());
	void replace_node(const String& p_name, Ref<AnimationNode> p_node);
	Ref<AnimationNode> get_node(const String& p_name) const;
	void remove_node(const String& p_name);
	void rename_node(const String& p_name, const String& p_new_name);
	bool has_node(const String& p_name) const;
	String get_node_name(const Ref<AnimationNode>& p_node) const;
	LocalVector<String> get_node_list() const;

	void set_node_position(const String& p_name, const Vector2& p_position);
	Vector2 get_node_position(const String& p_name) const;

	virtual void get_child_nodes(LocalVector<ChildNode>* r_child_nodes) override;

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

	void set_allow_transition_to_self(bool p_enable);
	bool is_allow_transition_to_self() const;

	void set_reset_ends(bool p_enable);
	bool are_ends_reset() const;

	bool can_edit_node(const String& p_name) const;

	void set_graph_offset(const Vector2& p_offset);
	Vector2 get_graph_offset() const;

	virtual NodeTimeInfo _process(ProcessState& p_process_state, AnimationNodeInstance& p_instance,
		const AnimationMixer::PlaybackInfo& p_playback_info, bool p_test_only = false) override;
	virtual String get_caption() const override;

	virtual Ref<AnimationNode> get_child_by_name(const String& p_name) const override;

#ifdef TOOLS_ENABLED
	virtual void get_argument_options(
		const String& p_function, int p_idx, List<String>* r_options) const override;
#endif

	Vector<String> get_nodes_with_transitions_from(const String& p_node) const;
	Vector<String> get_nodes_with_transitions_to(const String& p_node) const;

	AnimationNodeStateMachine();
};

class AnimationNodeStateMachinePlayback : public Resource
{
	friend class AnimationNodeStateMachine;



	Ref<AnimationNodeStateMachineTransition> default_transition;
	String base_path;

	AnimationNode::NodeTimeInfo current_nti;
	String current = SceneString(Start);
	Ref<Curve> current_curve;

	Ref<AnimationNodeStateMachineTransition> group_start_transition;
	Ref<AnimationNodeStateMachineTransition> group_end_transition;

	AnimationNode::NodeTimeInfo fadeing_from_nti;
	String fading_from;
	float fading_time = 0.0;
	float fading_pos = 0.0;

	Vector<String> path;
	bool playing = false;

	String start_request;
	String travel_request;
	bool reset_request = false;
	bool reset_request_on_teleport = false;
	bool _reset_request_for_fading_from = false;
	bool next_request = false;
	bool stop_request = false;
	bool teleport_request = false;

	bool is_grouped = false;

	void _clear_fading(AnimationNode::ProcessState& p_process_state,
		AnimationNodeStateMachine* p_state_machine, const String& p_state);
	void _signal_state_change(
		AnimationTree* p_animation_tree, const String& p_state, bool p_started);
	void _travel_main(const String& p_state, bool p_reset_on_teleport = true);
	void _start_main(const String& p_state, bool p_reset = true);
	void _next_main();
	void _stop_main();

	bool _make_travel_path(AnimationNode::ProcessState& p_process_state, AnimationTree* p_tree,
		AnimationNodeStateMachine* p_state_machine, bool p_is_allow_transition_to_self,
		Vector<String>& r_path, bool p_test_only);
	String _validate_path(AnimationNodeStateMachine* p_state_machine, const String& p_path);
	bool _travel(AnimationNode::ProcessState& p_process_state, AnimationTree* p_tree,
		AnimationNodeStateMachine* p_state_machine, bool p_is_allow_transition_to_self,
		bool p_test_only);
	void _start(
		AnimationNode::ProcessState& p_process_state, AnimationNodeStateMachine* p_state_machine);

	void _clear_path_children(AnimationNode::ProcessState& p_process_state, AnimationTree* p_tree,
		AnimationNodeStateMachine* p_state_machine, bool p_test_only);
	void _start_children(AnimationTree* p_tree, AnimationNodeStateMachine* p_state_machine,
		const String& p_path, bool p_test_only);

	AnimationNode::NodeTimeInfo process(AnimationNode::ProcessState& p_process_state,
		AnimationNodeInstance& p_instance, AnimationNodeStateMachine* p_state_machine,
		const AnimationMixer::PlaybackInfo p_playback_info, bool p_test_only);
	AnimationNode::NodeTimeInfo _process(AnimationNode::ProcessState& p_process_state,
		AnimationNodeInstance& p_instance, AnimationNodeStateMachine* p_state_machine,
		const AnimationMixer::PlaybackInfo p_playback_info, bool p_test_only);

	bool _transition_to_next_recursive(AnimationNode::ProcessState& p_process_state,
		AnimationNodeInstance& p_instance, AnimationTree* p_tree,
		AnimationNodeStateMachine* p_state_machine, double p_delta, bool p_test_only);

	void _set_current(AnimationNode::ProcessState& p_process_state,
		AnimationNodeStateMachine* p_state_machine, const String& p_state);
	void _set_grouped(bool p_is_grouped);
	void _set_base_path(const String& p_base_path);
	Ref<AnimationNodeStateMachinePlayback> _get_parent_playback(AnimationTree* p_tree) const;
	Ref<AnimationNodeStateMachine> _get_parent_state_machine(AnimationTree* p_tree) const;
	Ref<AnimationNodeStateMachineTransition> _get_group_start_transition() const;
	Ref<AnimationNodeStateMachineTransition> _get_group_end_transition() const;

protected:

public:
	void travel(const String& p_state, bool p_reset_on_teleport = true);
	void start(const String& p_state, bool p_reset = true);
	void next();
	void stop();
	bool is_playing() const;
	bool is_end() const;
	String get_current_node() const;
	String get_fading_from_node() const;
	Vector<String> get_travel_path() const;
	float get_current_play_pos() const;
	float get_current_length() const;

	float get_fading_from_play_pos() const;
	float get_fading_from_length() const;

	float get_fading_time() const;
	float get_fading_pos() const;

	void clear_path();
	void push_path(const String& p_state);

	AnimationNodeStateMachinePlayback();
};

/////////////////////////////////////////////////

void AnimationNodeStateMachineTransition::set_switch_mode(SwitchMode p_mode)
{
	switch_mode = p_mode;
}

AnimationNodeStateMachineTransition::SwitchMode
AnimationNodeStateMachineTransition::get_switch_mode() const
{
	return switch_mode;
}

void AnimationNodeStateMachineTransition::set_advance_mode(AdvanceMode p_mode)
{
	advance_mode = p_mode;
}

AnimationNodeStateMachineTransition::AdvanceMode
AnimationNodeStateMachineTransition::get_advance_mode() const
{
	return advance_mode;
}

String AnimationNodeStateMachineTransition::get_advance_condition() const
{
	return advance_condition;
}

String AnimationNodeStateMachineTransition::get_advance_condition_name() const
{
	return advance_condition_name;
}

void AnimationNodeStateMachineTransition::set_advance_expression(const String& p_expression)
{
	advance_expression = p_expression;

	String advance_expression_stripped = advance_expression.strip_edges();
	if (advance_expression_stripped == String()) {
		expression.unref();
		return;
	}

	if (expression.is_null()) {
		expression.instantiate();
	}

	expression->parse(advance_expression_stripped);
}

String AnimationNodeStateMachineTransition::get_advance_expression() const
{
	return advance_expression;
}

void AnimationNodeStateMachineTransition::set_xfade_time(float p_xfade)
{
	ERR_FAIL_COND(p_xfade < 0);
	xfade_time = p_xfade;
	emit_changed();
}

float AnimationNodeStateMachineTransition::get_xfade_time() const { return xfade_time; }

void AnimationNodeStateMachineTransition::set_xfade_curve(const Ref<Curve>& p_curve)
{
	xfade_curve = p_curve;
	emit_changed();
}

Ref<Curve> AnimationNodeStateMachineTransition::get_xfade_curve() const { return xfade_curve; }

void AnimationNodeStateMachineTransition::set_break_loop_at_end(bool p_enable)
{
	break_loop_at_end = p_enable;
	emit_changed();
}

bool AnimationNodeStateMachineTransition::is_loop_broken_at_end() const
{
	return break_loop_at_end;
}

void AnimationNodeStateMachineTransition::set_reset(bool p_reset)
{
	reset = p_reset;
	emit_changed();
}

bool AnimationNodeStateMachineTransition::is_reset() const { return reset; }

void AnimationNodeStateMachineTransition::set_priority(int p_priority)
{
	priority = p_priority;
	emit_changed();
}

int AnimationNodeStateMachineTransition::get_priority() const { return priority; }

AnimationNodeStateMachineTransition::AnimationNodeStateMachineTransition() {}

////////////////////////////////////////////////////////

void AnimationNodeStateMachinePlayback::_set_current(AnimationNode::ProcessState& p_process_state,
	AnimationNodeStateMachine* p_state_machine, const String& p_state)
{
	current = p_state;
	if (current == String()) {
		group_start_transition = Ref<AnimationNodeStateMachineTransition>();
		group_end_transition = Ref<AnimationNodeStateMachineTransition>();
		return;
	}

	AnimationTree* tree = std::get<0>(p_process_state);
	Ref<AnimationNodeStateMachine> anodesm = p_state_machine->find_node_by_path(current);
	if (anodesm.is_null()) {
		group_start_transition = Ref<AnimationNodeStateMachineTransition>();
		group_end_transition = Ref<AnimationNodeStateMachineTransition>();
		_signal_state_change(tree, current, true);
		return;
	}

	Vector<int> indices = p_state_machine->find_transition_to(current);
	int group_start_size = indices.size();
	if (group_start_size) {
		group_start_transition = p_state_machine->get_transition(indices[0]);
	}
	else {
		group_start_transition = Ref<AnimationNodeStateMachineTransition>();
	}

	indices = p_state_machine->find_transition_from(current);
	int group_end_size = indices.size();
	if (group_end_size) {
		group_end_transition = p_state_machine->get_transition(indices[0]);
	}
	else {
		group_end_transition = Ref<AnimationNodeStateMachineTransition>();
	}

	// Validation.
	if (anodesm->get_state_machine_type() ==
		AnimationNodeStateMachine::STATE_MACHINE_TYPE_GROUPED) {
		indices = anodesm->find_transition_from(SceneString(Start));
		int anodesm_start_size = indices.size();
		indices = anodesm->find_transition_to(SceneString(End));
		int anodesm_end_size = indices.size();
		if (group_start_size > 1) {
			WARN_PRINT_ED("There are two or more transitions to the Grouped "
						  "AnimationNodeStateMachine in AnimationNodeStateMachine: " +
						  base_path + ", which may result in unintended transitions.");
		}
		if (group_end_size > 1) {
			WARN_PRINT_ED("There are two or more transitions from the Grouped "
						  "AnimationNodeStateMachine in AnimationNodeStateMachine: " +
						  base_path + ", which may result in unintended transitions.");
		}
		if (anodesm_start_size > 1) {
			WARN_PRINT_ED("There are two or more transitions from the Start of Grouped "
						  "AnimationNodeStateMachine in AnimationNodeStateMachine: " +
						  base_path + current + ", which may result in unintended transitions.");
		}
		if (anodesm_end_size > 1) {
			WARN_PRINT_ED("There are two or more transitions to the End of Grouped "
						  "AnimationNodeStateMachine in AnimationNodeStateMachine: " +
						  base_path + current + ", which may result in unintended transitions.");
		}
		if (anodesm_start_size != group_start_size) {
			ERR_PRINT_ED("There is a mismatch in the number of start transitions in and out of the "
						 "Grouped AnimationNodeStateMachine on AnimationNodeStateMachine: " +
						 base_path + current + ".");
		}
		if (anodesm_end_size != group_end_size) {
			ERR_PRINT_ED("There is a mismatch in the number of end transitions in and out of the "
						 "Grouped AnimationNodeStateMachine on AnimationNodeStateMachine: " +
						 base_path + current + ".");
		}
	}
	else {
		_signal_state_change(tree, current, true);
	}
}

void AnimationNodeStateMachinePlayback::_set_grouped(bool p_is_grouped)
{
	is_grouped = p_is_grouped;
}

void AnimationNodeStateMachinePlayback::travel(const String& p_state, bool p_reset_on_teleport)
{
	ERR_FAIL_COND_EDMSG(is_grouped, "Grouped AnimationNodeStateMachinePlayback must be handled by "
									"parent AnimationNodeStateMachinePlayback. You need to "
									"retrieve the parent Root/Nested AnimationNodeStateMachine.");
	ERR_FAIL_COND_EDMSG(String(p_state).contains("/Start") || String(p_state).contains("/End"),
		"Grouped AnimationNodeStateMachinePlayback doesn't allow to play Start/End directly. "
		"Instead, play the prev or next state of group in the parent AnimationNodeStateMachine.");
	_travel_main(p_state, p_reset_on_teleport);
}

void AnimationNodeStateMachinePlayback::start(const String& p_state, bool p_reset)
{
	ERR_FAIL_COND_EDMSG(is_grouped, "Grouped AnimationNodeStateMachinePlayback must be handled by "
									"parent AnimationNodeStateMachinePlayback. You need to "
									"retrieve the parent Root/Nested AnimationNodeStateMachine.");
	ERR_FAIL_COND_EDMSG(String(p_state).contains("/Start") || String(p_state).contains("/End"),
		"Grouped AnimationNodeStateMachinePlayback doesn't allow to play Start/End directly. "
		"Instead, play the prev or next state of group in the parent AnimationNodeStateMachine.");
	_start_main(p_state, p_reset);
}

void AnimationNodeStateMachinePlayback::next()
{
	ERR_FAIL_COND_EDMSG(is_grouped, "Grouped AnimationNodeStateMachinePlayback must be handled by "
									"parent AnimationNodeStateMachinePlayback. You need to "
									"retrieve the parent Root/Nested AnimationNodeStateMachine.");
	_next_main();
}

void AnimationNodeStateMachinePlayback::stop()
{
	ERR_FAIL_COND_EDMSG(is_grouped, "Grouped AnimationNodeStateMachinePlayback must be handled by "
									"parent AnimationNodeStateMachinePlayback. You need to "
									"retrieve the parent Root/Nested AnimationNodeStateMachine.");
	_stop_main();
}

void AnimationNodeStateMachinePlayback::_travel_main(
	const String& p_state, bool p_reset_on_teleport)
{
	travel_request = p_state;
	reset_request_on_teleport = p_reset_on_teleport;
	stop_request = false;
}

void AnimationNodeStateMachinePlayback::_start_main(const String& p_state, bool p_reset)
{
	travel_request = String();
	path.clear();
	reset_request = p_reset;
	start_request = p_state;
	stop_request = false;
}

void AnimationNodeStateMachinePlayback::_next_main() { next_request = true; }

void AnimationNodeStateMachinePlayback::_stop_main() { stop_request = true; }

bool AnimationNodeStateMachinePlayback::is_playing() const { return playing; }

bool AnimationNodeStateMachinePlayback::is_end() const
{
	return current == SceneString(End) && fading_from == String();
}

String AnimationNodeStateMachinePlayback::get_current_node() const { return current; }

String AnimationNodeStateMachinePlayback::get_fading_from_node() const { return fading_from; }

Vector<String> AnimationNodeStateMachinePlayback::get_travel_path() const { return path; }

float AnimationNodeStateMachinePlayback::get_current_play_pos() const
{
	return std::get<1>(current_nti);
}

float AnimationNodeStateMachinePlayback::get_current_length() const { return std::get<0>(current_nti); }

float AnimationNodeStateMachinePlayback::get_fading_from_play_pos() const
{
	return std::get<1>(fadeing_from_nti);
}

float AnimationNodeStateMachinePlayback::get_fading_from_length() const
{
	return std::get<0>(fadeing_from_nti);
}

float AnimationNodeStateMachinePlayback::get_fading_time() const { return fading_time; }

float AnimationNodeStateMachinePlayback::get_fading_pos() const { return fading_pos; }

bool _is_grouped_state_machine(const Ref<AnimationNodeStateMachine> p_node)
{
	return p_node.is_valid() && p_node->get_state_machine_type() ==
									AnimationNodeStateMachine::STATE_MACHINE_TYPE_GROUPED;
}

void AnimationNodeStateMachinePlayback::_clear_fading(AnimationNode::ProcessState& p_process_state,
	AnimationNodeStateMachine* p_state_machine, const String& p_state)
{
	if (!p_state.is_empty() && !_is_grouped_state_machine(p_state_machine->get_node(p_state))) {
		_signal_state_change(std::get<0>(p_process_state), p_state, false);
	}
	fading_from = String();
	fadeing_from_nti = AnimationNode::NodeTimeInfo();
}

void AnimationNodeStateMachinePlayback::_start(
	AnimationNode::ProcessState& p_process_state, AnimationNodeStateMachine* p_state_machine)
{
	playing = true;
	_set_current(p_process_state, p_state_machine,
		start_request != String() ? start_request : SceneString(Start));
	teleport_request = true;
	stop_request = false;
	start_request = String();
}

bool AnimationNodeStateMachinePlayback::_travel(AnimationNode::ProcessState& p_process_state,
	AnimationTree* p_tree, AnimationNodeStateMachine* p_state_machine,
	bool p_is_allow_transition_to_self, bool p_test_only)
{
	return _make_travel_path(
		p_process_state, p_tree, p_state_machine, p_is_allow_transition_to_self, path, p_test_only);
}

String AnimationNodeStateMachinePlayback::_validate_path(
	AnimationNodeStateMachine* p_state_machine, const String& p_path)
{
	if (p_state_machine->get_state_machine_type() ==
		AnimationNodeStateMachine::STATE_MACHINE_TYPE_GROUPED) {
		return p_path; // Grouped state machine doesn't allow validate-able request.
	}
	String target = p_path;
	Ref<AnimationNodeStateMachine> anodesm = p_state_machine->find_node_by_path(target);
	while (anodesm.is_valid() && anodesm->get_state_machine_type() ==
									 AnimationNodeStateMachine::STATE_MACHINE_TYPE_GROUPED) {
		Vector<int> indices = anodesm->find_transition_from(SceneString(Start));
		if (indices.size()) {
			target =
				target + "/" + anodesm->get_transition_to(indices[0]); // Find next state of Start.
		}
		else {
			break; // There is no transition in Start state of grouped state machine.
		}
		anodesm = p_state_machine->find_node_by_path(target);
	}
	return target;
}

AnimationNode::NodeTimeInfo AnimationNodeStateMachinePlayback::process(
	AnimationNode::ProcessState& p_process_state, AnimationNodeInstance& p_instance,
	AnimationNodeStateMachine* p_state_machine, const AnimationMixer::PlaybackInfo p_playback_info,
	bool p_test_only)
{
	AnimationNode::NodeTimeInfo nti =
		_process(p_process_state, p_instance, p_state_machine, p_playback_info, p_test_only);
	start_request = String();
	next_request = false;
	stop_request = false;
	reset_request_on_teleport = false;
	return nti;
}

AnimationNode::NodeTimeInfo AnimationNodeStateMachinePlayback::_process(
	AnimationNode::ProcessState& p_process_state, AnimationNodeInstance& p_instance,
	AnimationNodeStateMachine* p_state_machine, const AnimationMixer::PlaybackInfo p_playback_info,
	bool p_test_only)
{
	AnimationTree* tree = std::get<0>(p_process_state);

	double p_time = std::get<0>(p_playback_info);
	double p_delta = std::get<1>(p_playback_info);
	bool p_seek = std::get<4>(p_playback_info);
	bool p_is_external_seeking = std::get<5>(p_playback_info);

	// Check seek to 0 (means reset) by parent AnimationNode.
	if (Math::is_zero_approx(p_time) && p_seek && !p_is_external_seeking) {
		if (p_state_machine->state_machine_type !=
				AnimationNodeStateMachine::STATE_MACHINE_TYPE_NESTED ||
			is_end() || !playing) {
			// Restart state machine.
			if (p_state_machine->get_state_machine_type() !=
				AnimationNodeStateMachine::STATE_MACHINE_TYPE_GROUPED) {
				path.clear();
				_clear_path_children(p_process_state, tree, p_state_machine, p_test_only);
			}
			_start(p_process_state, p_state_machine);
			reset_request = true;
		}
		else {
			// Reset current state.
			reset_request = true;
			teleport_request = true;
		}
	}

	if (stop_request) {
		start_request = String();
		travel_request = String();
		path.clear();
		playing = false;
		return AnimationNode::NodeTimeInfo();
	}

	if (!playing && start_request != String() && travel_request != String()) {
		return AnimationNode::NodeTimeInfo();
	}

	// Process start/travel request.
	if (start_request != String() || travel_request != String()) {
		if (p_state_machine->get_state_machine_type() !=
			AnimationNodeStateMachine::STATE_MACHINE_TYPE_GROUPED) {
			_clear_path_children(p_process_state, tree, p_state_machine, p_test_only);
		}
	}

	if (start_request != String()) {
		path.clear();
		String start_target = _validate_path(p_state_machine, start_request);
		Vector<String> start_path = String(start_target).split("/");
		start_request = start_path[0];
		if (start_path.size()) {
			_start_children(tree, p_state_machine, start_target, p_test_only);
		}
		// Teleport to start.
		if (p_state_machine->states.has(start_request)) {
			_start(p_process_state, p_state_machine);
		}
		else {
			String node = start_request;
			ERR_FAIL_V_MSG(AnimationNode::NodeTimeInfo(), "No such node: '" + node + "'");
		}
	}

	if (travel_request != String()) {
		// Fix path.
		String travel_target = _validate_path(p_state_machine, travel_request);
		Vector<String> travel_path = travel_target.split("/");
		travel_request = travel_path[0];
		String temp_travel_request = travel_request; // For the case that can't travel.
		// Process children.
		Vector<String> new_path;
		bool can_travel = _make_travel_path(p_process_state, tree, p_state_machine,
			travel_path.size() <= 1 ? p_state_machine->is_allow_transition_to_self() : false,
			new_path, p_test_only);
		if (travel_path.size()) {
			_start_children(tree, p_state_machine, travel_target, p_test_only);
		}
		// Process to travel.
		if (can_travel) {
			path = new_path;
		}
		else {
			// Can't travel, then teleport.
			if (p_state_machine->states.has(temp_travel_request)) {
				path.clear();
				if (current != temp_travel_request || reset_request_on_teleport) {
					_set_current(p_process_state, p_state_machine, temp_travel_request);
					reset_request = reset_request_on_teleport;
					teleport_request = true;
				}
			}
			else {
				ERR_FAIL_V_MSG(
					AnimationNode::NodeTimeInfo(), "No such node: '" + temp_travel_request + "'");
			}
		}
	}

	AnimationMixer::PlaybackInfo pi = p_playback_info;

	if (teleport_request) {
		teleport_request = false;
		// Clear fading on teleport.
		fading_from = String();
		fadeing_from_nti = AnimationNode::NodeTimeInfo();
		fading_pos = 0;
		// Init current length.
		std::get<0>(pi) = 0;
		std::get<4>(pi) = true;
		std::get<5>(pi) = false;
		std::get<7>(pi) = 0;
		AnimationNodeInstance* other_instance =
			p_instance.get_child_instance_by_path_or_null(current);
		current_nti = p_state_machine->blend_node(p_process_state, p_instance, other_instance, pi,
			AnimationNode::FILTER_IGNORE, true, true);
		// Don't process first node if not necessary, instead process next node.
		_transition_to_next_recursive(
			p_process_state, p_instance, tree, p_state_machine, p_delta, p_test_only);
	}

	// Check current node existence.
	if (!p_state_machine->states.has(current)) {
		playing = false; // Current does not exist.
		_set_current(p_process_state, p_state_machine, String());
		return AnimationNode::NodeTimeInfo();
	}

	// Special case for grouped state machine Start/End to make priority with parent blend (means
	// don't treat Start and End states as RESET animations).
	bool is_start_of_group = false;
	bool is_end_of_group = false;
	if (!p_state_machine->are_ends_reset() ||
		p_state_machine->get_state_machine_type() ==
			AnimationNodeStateMachine::STATE_MACHINE_TYPE_GROUPED) {
		is_start_of_group = fading_from == SceneString(Start);
		is_end_of_group = current == SceneString(End);
	}

	// Calc blend amount by cross-fade.
	float fade_blend = 1.0;
	if (fading_time && fading_from != String()) {
		if (!p_state_machine->states.has(fading_from)) {
			fading_from = String();
		}
		else {
			if (!p_seek) {
				fading_pos += Math::abs(p_delta);
			}
			fade_blend = MIN(1.0, fading_pos / fading_time);
		}
	}
	if (current_curve.is_valid()) {
		fade_blend = current_curve->sample(fade_blend);
	}
	fade_blend = Math::is_zero_approx(fade_blend) ? CMP_EPSILON : fade_blend;
	if (is_start_of_group) {
		fade_blend = 1.0;
	}
	else if (is_end_of_group) {
		fade_blend = 0.0;
	}

	// Main process.
	pi = p_playback_info;
	std::get<7>(pi) = fade_blend;
	if (reset_request) {
		reset_request = false;
		std::get<0>(pi) = 0;
		std::get<4>(pi) = true;
	}
	AnimationNodeInstance* other_instance = p_instance.get_child_instance_by_path_or_null(current);
	current_nti = p_state_machine->blend_node(p_process_state, p_instance, other_instance, pi,
		AnimationNode::FILTER_IGNORE, true,
		p_test_only); // Blend values must be more than CMP_EPSILON to process discrete keys in
					  // edge.

	// Cross-fade process.
	if (fading_from != String()) {
		double fade_blend_inv = 1.0 - fade_blend;
		fade_blend_inv = Math::is_zero_approx(fade_blend_inv) ? CMP_EPSILON : fade_blend_inv;
		if (is_start_of_group) {
			fade_blend_inv = 0.0;
		}
		else if (is_end_of_group) {
			fade_blend_inv = 1.0;
		}

		pi = p_playback_info;
		std::get<7>(pi) = fade_blend_inv;
		if (_reset_request_for_fading_from) {
			_reset_request_for_fading_from = false;
			std::get<0>(pi) = 0;
			std::get<4>(pi) = true;
		}
		AnimationNodeInstance* fading_from_instance =
			p_instance.get_child_instance_by_path_or_null(fading_from);
		fadeing_from_nti = p_state_machine->blend_node(p_process_state, p_instance,
			fading_from_instance, pi, AnimationNode::FILTER_IGNORE, true,
			p_test_only); // Blend values must be more than CMP_EPSILON to process discrete keys in
						  // edge.

		if (Animation::is_greater_or_equal_approx(fading_pos, fading_time)) {
			// Finish fading.
			_clear_fading(p_process_state, p_state_machine, fading_from);
		}
	}

	// Find next and see when to transition.
	bool will_end = _transition_to_next_recursive(
						p_process_state, p_instance, tree, p_state_machine, p_delta, p_test_only) ||
					current == SceneString(End);

	// Predict remaining time.
	if (will_end || ((p_state_machine->get_state_machine_type() ==
						 AnimationNodeStateMachine::STATE_MACHINE_TYPE_NESTED) &&
						!p_state_machine->has_transition_from(current))) {
		// There is no next transition.
		if (fading_from != String()) {
			return Animation::is_greater_approx(
					   AnimationNode::_nti_get_remain(current_nti), AnimationNode::_nti_get_remain(fadeing_from_nti))
					   ? current_nti
					   : fadeing_from_nti;
		}
		return current_nti;
	}

	if (!is_end()) {
		std::get<5>(current_nti) = true;
	}

	return current_nti;
}

bool AnimationNodeStateMachinePlayback::_transition_to_next_recursive(
	AnimationNode::ProcessState& p_process_state, AnimationNodeInstance& p_instance,
	AnimationTree* p_tree, AnimationNodeStateMachine* p_state_machine, double p_delta,
	bool p_test_only)
{
	_reset_request_for_fading_from = false;

	if (current.is_empty()) {
		return false;
	}
	AnimationMixer::PlaybackInfo pi;
	std::get<1>(pi) = p_delta;
	if (reset_request) {
		std::get<0>(pi) = 0;
		std::get<4>(pi) = true;
		std::get<5>(pi) = false;
		std::get<7>(pi) = 0;
		AnimationNodeInstance* other_instance =
			p_instance.get_child_instance_by_path_or_null(current);
		p_state_machine->blend_node(p_process_state, p_instance, other_instance, pi,
			AnimationNode::FILTER_IGNORE, true, p_test_only);
	}
	_clear_fading(p_process_state, p_state_machine, current);
	fading_time = 0;
	fading_pos = 0;
	if (path.size()) {
		path.remove_at(0);
	}
	_set_current(p_process_state, p_state_machine, String());
	current_curve = Ref<Curve>();
	_reset_request_for_fading_from = reset_request;
	reset_request = false;
	fadeing_from_nti = current_nti;
	AnimationNodeInstance* other_instance = p_instance.get_child_instance_by_path_or_null(current);
	std::get<0>(pi) = 0;
	std::get<5>(pi) = false;
	std::get<7>(pi) = 0;
	std::get<4>(pi) = false;
	current_nti = p_state_machine->blend_node(
		p_process_state, p_instance, other_instance, pi, AnimationNode::FILTER_IGNORE, true, true);
	return false;
}

void AnimationNodeStateMachinePlayback::clear_path() { path.clear(); }

void AnimationNodeStateMachinePlayback::push_path(const String& p_state)
{
	path.push_back(p_state);
}

void AnimationNodeStateMachinePlayback::_set_base_path(const String& p_base_path)
{
	base_path = p_base_path;
}

Ref<AnimationNodeStateMachine> AnimationNodeStateMachinePlayback::_get_parent_state_machine(
	AnimationTree* p_tree) const
{
	if (base_path.is_empty()) {
		return Ref<AnimationNodeStateMachine>();
	}
	Vector<String> split = base_path.split("/");
	ERR_FAIL_COND_V_MSG(split.size() < 3, Ref<AnimationNodeStateMachine>(), "Path is too short.");
	split = split.slice(1, split.size() - 2);
	Ref<AnimationNode> root = p_tree->get_root_animation_node();
	ERR_FAIL_COND_V_MSG(root.is_null(), Ref<AnimationNodeStateMachine>(),
		"There is no root AnimationNode in AnimationTree: " + String(p_tree->get_name()));
	String anodesm_path = String("/").join(split);
	Ref<AnimationNodeStateMachine> anodesm =
		!anodesm_path.size() ? root : root->find_node_by_path(anodesm_path);
	ERR_FAIL_COND_V_MSG(anodesm.is_null(), Ref<AnimationNodeStateMachine>(),
		"Can't get state machine with path: " + anodesm_path);
	return anodesm;
}

Ref<AnimationNodeStateMachineTransition>
AnimationNodeStateMachinePlayback::_get_group_start_transition() const
{
	ERR_FAIL_COND_V_MSG(group_start_transition.is_null(),
		Ref<AnimationNodeStateMachineTransition>(), "Group start transition is null.");
	return group_start_transition;
}

Ref<AnimationNodeStateMachineTransition>
AnimationNodeStateMachinePlayback::_get_group_end_transition() const
{
	ERR_FAIL_COND_V_MSG(group_end_transition.is_null(), Ref<AnimationNodeStateMachineTransition>(),
		"Group end transition is null.");
	return group_end_transition;
}

AnimationNodeStateMachinePlayback::AnimationNodeStateMachinePlayback()
{
	set_local_to_scene(true); // Only one per instantiated scene.
	default_transition.instantiate();
	default_transition->set_xfade_time(0);
	default_transition->set_reset(true);
	default_transition->set_advance_mode(AnimationNodeStateMachineTransition::ADVANCE_MODE_AUTO);
	default_transition->set_switch_mode(AnimationNodeStateMachineTransition::SWITCH_MODE_IMMEDIATE);
}

///////////////////////////////////////////////////////

bool AnimationNodeStateMachine::is_parameter_read_only(const String& p_parameter) const
{
	if (AnimationNode::is_parameter_read_only(p_parameter)) {
		return true;
	}

	if (p_parameter == playback) {
		return true;
	}
	return false;
}

void AnimationNodeStateMachine::add_node(
	const String& p_name, Ref<AnimationNode> p_node, const Vector2& p_position)
{
	ERR_FAIL_COND(states.has(p_name));
	ERR_FAIL_COND(p_node.is_null());
	ERR_FAIL_COND(String(p_name).contains_char('/'));

	State state_new;
	state_new.first = p_node;
	state_new.second = p_position;

	states[p_name] = state_new;

	_add_node(p_node);
	emit_changed();
	_tree_changed();
}

void AnimationNodeStateMachine::replace_node(const String& p_name, Ref<AnimationNode> p_node)
{
	ERR_FAIL_COND(states.has(p_name) == false);
	ERR_FAIL_COND(p_node.is_null());
	ERR_FAIL_COND(String(p_name).contains_char('/'));

	{
		Ref<AnimationNode> node = states[p_name].first;
		if (node.is_valid()) {
			_remove_node(node);
		}
	}

	states[p_name].first = p_node;

	_add_node(p_node);
	emit_changed();
	_tree_changed();
}

AnimationNodeStateMachine::StateMachineType
AnimationNodeStateMachine::get_state_machine_type() const
{
	return state_machine_type;
}

void AnimationNodeStateMachine::set_allow_transition_to_self(bool p_enable)
{
	allow_transition_to_self = p_enable;
}

bool AnimationNodeStateMachine::is_allow_transition_to_self() const
{
	return allow_transition_to_self;
}

void AnimationNodeStateMachine::set_reset_ends(bool p_enable) { reset_ends = p_enable; }

bool AnimationNodeStateMachine::are_ends_reset() const { return reset_ends; }

Ref<AnimationNode> AnimationNodeStateMachine::get_node(const String& p_name) const
{
	ERR_FAIL_COND_V_EDMSG(
		!states.has(p_name), Ref<AnimationNode>(), String(p_name) + " is not found current state.");

	return states[p_name].first;
}

String AnimationNodeStateMachine::get_node_name(const Ref<AnimationNode>& p_node) const
{
	for (const KeyValue<String, State>& E : states) {
		if (E.value.first == p_node) {
			return E.key;
		}
	}

	ERR_FAIL_V(String());
}

void AnimationNodeStateMachine::get_child_nodes(LocalVector<ChildNode>* r_child_nodes)
{
	Vector<String> nodes;

	for (const KeyValue<String, State>& E : states) {
		nodes.push_back(E.key);
	}

	nodes.sort();

	for (int i = 0; i < nodes.size(); i++) {
		r_child_nodes->push_back(ChildNode(nodes[i], states[nodes[i]].first));
	}
}

bool AnimationNodeStateMachine::has_node(const String& p_name) const
{
	return states.has(p_name);
}

LocalVector<String> AnimationNodeStateMachine::get_node_list() const
{
	LocalVector<String> nodes;
	nodes.reserve(states.size());
	for (const KeyValue<String, State>& E : states) {
		nodes.push_back(E.key);
	}
	nodes.sort();
	return nodes;
}

bool AnimationNodeStateMachine::has_transition(const String&, const String&) const { return false; }
bool AnimationNodeStateMachine::has_transition_from(const String&) const { return false; }
bool AnimationNodeStateMachine::has_transition_to(const String&) const { return false; }
int AnimationNodeStateMachine::find_transition(const String&, const String&) const { return -1; }
Vector<int> AnimationNodeStateMachine::find_transition_from(const String&) const { return Vector<int>(); }
Vector<int> AnimationNodeStateMachine::find_transition_to(const String&) const { return Vector<int>(); }
bool AnimationNodeStateMachine::_can_connect(const String& p_name) { return states.has(p_name); }
Ref<AnimationNodeStateMachineTransition> AnimationNodeStateMachine::get_transition(int p_transition) const
{
	ERR_FAIL_INDEX_V(p_transition, 0, Ref<AnimationNodeStateMachineTransition>());
	return Ref<AnimationNodeStateMachineTransition>();
}
String AnimationNodeStateMachine::get_transition_from(int p_transition) const { ERR_FAIL_INDEX_V(p_transition, 0, String()); return String(); }
String AnimationNodeStateMachine::get_transition_to(int p_transition) const { ERR_FAIL_INDEX_V(p_transition, 0, String()); return String(); }
bool AnimationNodeStateMachine::is_transition_across_group(int p_transition) const { ERR_FAIL_INDEX_V(p_transition, 0, false); return false; }
int AnimationNodeStateMachine::get_transition_count() const { return 0; }
void AnimationNodeStateMachine::remove_transition(const String&, const String&) {}

void AnimationNodeStateMachine::set_graph_offset(const Vector2& p_offset)
{
	graph_offset = p_offset;
}

Vector2 AnimationNodeStateMachine::get_graph_offset() const { return graph_offset; }

String AnimationNodeStateMachine::get_caption() const { return "StateMachine"; }

Ref<AnimationNode> AnimationNodeStateMachine::get_child_by_name(const String& p_name) const
{
	return get_node(p_name);
}

void AnimationNodeStateMachine::reset_state()
{
	states.clear();
	playback = "playback";
	graph_offset = Vector2();

	Ref<AnimationNode> s;
	s.instantiate();
	s->set_endpoint_type(AnimationNode::ENDPOINT_START);
	State start;
	start.first = s;
	start.second = Vector2(200, 100);
	states[SceneString(Start)] = start;

	Ref<AnimationNode> e;
	e.instantiate();
	e->set_endpoint_type(AnimationNode::ENDPOINT_END);
	State end;
	end.first = e;
	end.second = Vector2(900, 100);
	states[SceneString(End)] = end;

	emit_changed();
	_tree_changed();
}

void AnimationNodeStateMachine::set_node_position(
	const String& p_name, const Vector2& p_position)
{
	ERR_FAIL_COND(!states.has(p_name));
	states[p_name].second = p_position;
}

Vector2 AnimationNodeStateMachine::get_node_position(const String& p_name) const
{
	ERR_FAIL_COND_V(!states.has(p_name), Vector2());
	return states[p_name].second;
}

void AnimationNodeStateMachine::_tree_changed()
{
	emit_changed();
	AnimationNode::_tree_changed();
}

#ifdef TOOLS_ENABLED
void AnimationNodeStateMachine::get_argument_options(
	const String& p_function, int p_idx, List<String>* r_options) const
{
	const String pf = p_function;
	bool add_state_options = false;
	if (p_idx == 0) {
		add_state_options =
			(pf == "get_node" || pf == "has_node" || pf == "rename_node" || pf == "remove_node" ||
				pf == "replace_node" || pf == "set_node_position" || pf == "get_node_position");
	}
	else if (p_idx <= 1) {
		add_state_options =
			(pf == "has_transition" || pf == "add_transition" || pf == "remove_transition");
	}
	if (add_state_options) {
		for (const KeyValue<String, State>& E : states) {
			r_options->push_back(String(E.key).quote());
		}
	}
	AnimationNode::get_argument_options(p_function, p_idx, r_options);
}
#endif

Vector<String> AnimationNodeStateMachine::get_nodes_with_transitions_from(const String&) const { return Vector<String>(); }
Vector<String> AnimationNodeStateMachine::get_nodes_with_transitions_to(const String&) const { return Vector<String>(); }

AnimationNodeStateMachine::AnimationNodeStateMachine()
{
	root_node = true;

	Ref<AnimationNode> s;
	s.instantiate();
	s->set_endpoint_type(AnimationNode::ENDPOINT_START);
	State start;
	start.first = s;
	start.second = Vector2(200, 100);
	states[SceneString(Start)] = start;

	Ref<AnimationNode> e;
	e.instantiate();
	e->set_endpoint_type(AnimationNode::ENDPOINT_END);
	State end;
	end.first = e;
	end.second = Vector2(900, 100);
	states[SceneString(End)] = end;
}

void AnimationNodeStateMachinePlayback::_signal_state_change(
	AnimationTree*, String const&, bool)
{
}

void AnimationNodeStateMachine::remove_transition_by_index(int) {}

void AnimationNodeStateMachinePlayback::_start_children(
	AnimationTree*, AnimationNodeStateMachine*, String const&, bool)
{
}

bool AnimationNodeStateMachinePlayback::_make_travel_path(AnimationNode::ProcessState&,
	AnimationTree*, AnimationNodeStateMachine*, bool, Vector<String>&, bool)
{
	return true;
}

Ref<AnimationNodeStateMachinePlayback> AnimationNodeStateMachinePlayback::_get_parent_playback(
	AnimationTree*) const
{
	Ref<AnimationNodeStateMachinePlayback> ansmp = memnew(AnimationNodeStateMachinePlayback);
	return ansmp;
}

void AnimationNodeStateMachinePlayback::_clear_path_children(
	AnimationNode::ProcessState&, AnimationTree*, AnimationNodeStateMachine*, bool)
{
}

bool AnimationNodeStateMachine::can_edit_node(String const&) const { return true; }

void AnimationNodeStateMachine::validate_node(
	const AnimationTree* p_tree, const String& p_node) const
{
}

AnimationNode::NodeTimeInfo AnimationNodeStateMachine::_process(
	AnimationNode::ProcessState& r_process_state, AnimationNodeInstance& p_instance,
	const AnimationMixer::PlaybackInfo& p_playback_info, bool p_test_only)
{
	return AnimationNode::NodeTimeInfo();
}

#include "servers/display/display_server.h"
#include "servers/display/display_server.h"
#include "servers/display/display_server.h"

#ifndef _3D_DISABLED
#include "servers/display/display_server.h"
#endif // _3D_DISABLED

void AnimationMixer::_animation_added(const String& p_name, const String& p_library)
{
	_animation_set_cache_update();
}

void AnimationMixer::_animation_removed(const String& p_name, const String& p_library)
{
	const String name =
		p_library == String() ? p_name : String(String(p_library) + "/" + String(p_name));

	if (!animation_set.has(name)) {
		return; // No need to update because not the one from the library being used.
	}

	_animation_set_cache_update();

	_remove_animation(name);
}

void AnimationMixer::_animation_changed(const String& p_name) { _clear_caches(); }

void AnimationMixer::get_animation_library_list(LocalVector<String>* p_libraries) const
{
	for (const AnimationLibraryData& lib : animation_libraries) {
		p_libraries->push_back(lib.first);
	}
}

Ref<AnimationLibrary> AnimationMixer::get_animation_library(const String& p_name) const
{
	for (const AnimationLibraryData& lib : animation_libraries) {
		if (lib.first == p_name) {
			return lib.second;
		}
	}
	ERR_FAIL_V(Ref<AnimationLibrary>());
}

bool AnimationMixer::has_animation_library(const String& p_name) const
{
	for (const AnimationLibraryData& lib : animation_libraries) {
		if (lib.first == p_name) {
			return true;
		}
	}

	return false;
}

const String& AnimationMixer::find_animation_library(const Ref<Animation>& p_animation) const
{
	for (const KeyValue<String, AnimationData>& E : animation_set) {
		if (E.value.first == p_animation) {
			return E.value.second;
		}
	}
	const static String empty = String();
	return empty;
}

LocalVector<String> AnimationMixer::get_sorted_animation_list() const
{
	LocalVector<String> animations;
	get_animation_list(&animations);
	animations.sort();
	return animations;
}

void AnimationMixer::get_animation_list(LocalVector<String>* p_animations) const
{
	p_animations->reserve(p_animations->size() + animation_set.size());
	for (const KeyValue<String, AnimationData>& E : animation_set) {
		p_animations->push_back(E.key);
	}
}

const Ref<Animation>& AnimationMixer::get_animation(const String& p_name) const
{
	const Ref<Animation>& animation = get_animation_or_null(p_name);
	ERR_FAIL_COND_V_MSG(
		animation.is_null(), animation, vformat("Animation not found: \"%s\".", p_name));
	return animation;
}

const Ref<Animation>& AnimationMixer::get_animation_or_null(const String& p_name) const
{
	const AnimationData* ad = animation_set.getptr(p_name);
	if (!ad) {
		const static Ref<Animation> empty = Ref<Animation>();
		return empty;
	}
	return ad->first;
}

bool AnimationMixer::has_animation(const String& p_name) const
{
	return animation_set.has(p_name);
}

String AnimationMixer::find_animation(const Ref<Animation>& p_animation) const
{
	for (const KeyValue<String, AnimationData>& E : animation_set) {
		if (E.value.first == p_animation) {
			return E.key;
		}
	}
	return String();
}

void AnimationMixer::_set_process(bool p_process, bool p_force)
{
	if (processing == p_process && !p_force) {
		return;
	}

	switch (callback_mode_process) {
	case ANIMATION_CALLBACK_MODE_PROCESS_PHYSICS:
#ifdef TOOLS_ENABLED
		set_physics_process_internal(p_process && active && !editing);
#else
		set_physics_process_internal(p_process && active);
#endif // TOOLS_ENABLED
		break;
	case ANIMATION_CALLBACK_MODE_PROCESS_IDLE:
#ifdef TOOLS_ENABLED
		set_process_internal(p_process && active && !editing);
#else
		set_process_internal(p_process && active);
#endif // TOOLS_ENABLED
		break;
	case ANIMATION_CALLBACK_MODE_PROCESS_MANUAL:
		break;
	}

	processing = p_process;
}

void AnimationMixer::set_active(bool p_active)
{
	if (active == p_active) {
		return;
	}

	active = p_active;
	_set_active(active);
	_set_process(processing, true);

	if (!active && is_inside_tree()) {
		_clear_caches();
	}
}

bool AnimationMixer::is_active() const { return active; }

void AnimationMixer::set_root_node(const NodePath& p_path)
{
	root_node = p_path;
	_clear_caches();
}

NodePath AnimationMixer::get_root_node() const { return root_node; }

void AnimationMixer::set_deterministic(bool p_deterministic)
{
	deterministic = p_deterministic;
	_clear_caches();
}

bool AnimationMixer::is_deterministic() const { return deterministic; }

void AnimationMixer::set_callback_mode_process(AnimationCallbackModeProcess p_mode)
{
	if (callback_mode_process == p_mode) {
		return;
	}

	bool was_active = is_active();
	if (was_active) {
		set_active(false);
	}

	callback_mode_process = p_mode;

	if (was_active) {
		set_active(true);
	}
}

AnimationMixer::AnimationCallbackModeProcess AnimationMixer::get_callback_mode_process() const
{
	return callback_mode_process;
}

AnimationMixer::AnimationCallbackModeMethod AnimationMixer::get_callback_mode_method() const
{
	return callback_mode_method;
}

AnimationMixer::AnimationCallbackModeDiscrete AnimationMixer::get_callback_mode_discrete() const
{
	return callback_mode_discrete;
}

void AnimationMixer::set_audio_max_polyphony(int p_audio_max_polyphony)
{
	ERR_FAIL_COND(p_audio_max_polyphony < 0 || p_audio_max_polyphony > 128);
	audio_max_polyphony = p_audio_max_polyphony;
}

int AnimationMixer::get_audio_max_polyphony() const { return audio_max_polyphony; }

#ifdef TOOLS_ENABLED

bool AnimationMixer::is_editing() const { return editing; }

void AnimationMixer::set_dummy(bool p_dummy) { dummy = p_dummy; }

bool AnimationMixer::is_dummy() const { return dummy; }
#endif // TOOLS_ENABLED

void AnimationMixer::_clear_caches(bool p_clear_track_cache) {}


void AnimationMixer::_create_track_num_to_track_cache_for_animation(
	const Ref<Animation>& p_animation)
{
	if (animation_track_num_to_track_cache.has(p_animation)) {
		// In AnimationMixer::_update_caches, it retrieves all animations via
		// AnimationMixer::get_animation_list Since multiple AnimationLibraries can share the same
		// Animation, it is possible that the cache is already created.
		return;
	}
	LocalVector<TrackCache*>& track_num_to_track_cache =
		animation_track_num_to_track_cache.insert_new(p_animation, LocalVector<TrackCache*>())
			->value;
	const LocalVector<Animation::Track*>& tracks = p_animation->get_tracks();

	track_num_to_track_cache.resize(tracks.size());
	for (uint32_t i = 0; i < tracks.size(); i++) {
		TrackCache** track_ptr = track_cache.getptr(tracks[i]->get_unique_id());
		if (track_ptr == nullptr) {
			track_num_to_track_cache[i] = nullptr;
		}
		else {
			track_num_to_track_cache[i] = *track_ptr;
		}
	}
}

bool AnimationMixer::_blend_pre_process(
	double p_delta, int p_track_count, const AHashMap<NodePath, int>& p_track_map)
{
	return true;
}

void AnimationMixer::_blend_capture(double p_delta) { blend_capture(p_delta); }

void AnimationMixer::blend_capture(double p_delta) {}

void AnimationMixer::_blend_calc_total_weight()
{
	for (const AnimationInstance& ai : animation_instances) {
		const Ref<Animation>& a = ai.first;
		real_t weight = std::get<7>(ai.second);
		if (Math::is_zero_approx(weight)) {
			continue;
		}
		Span<real_t> track_weights = std::get<8>(ai.second) != nullptr
										 ? *std::get<8>(ai.second)
										 : Span<real_t>();

		LocalVector<TrackCache*>* t_cache = animation_track_num_to_track_cache.getptr(a);
		ERR_CONTINUE_EDMSG(!t_cache, "No animation in cache.");
		LocalVector<TrackCache*>& track_num_to_track_cache = *t_cache;

		uint64_t pass_id = ++animation_instance_weight_pass_counter;
		// Handle wrap (slower but rare).
		if (unlikely(pass_id == 0)) {
			for (KeyValue<Animation::TrackCacheID, TrackCache*>& kv : track_cache) {
				if (kv.value) {
					kv.value->animation_instance_weight_applied_at = 0;
				}
			}
			animation_instance_weight_pass_counter = 1;
			pass_id = 1;
		}

		const LocalVector<Animation::Track*>& tracks = a->get_tracks();
		Animation::Track* const* tracks_ptr = tracks.ptr();
		int count = tracks.size();
		for (int i = 0; i < count; i++) {
			Animation::Track* animation_track = tracks_ptr[i];
			if (!animation_track->enabled) {
				continue;
			}
			TrackCache* track = track_num_to_track_cache[i];
			if (track == nullptr) {
				// No path, but avoid error spamming.
				continue;
			}

			// In some cases (e.g. transform TrackCache),
			// multiple Animation::Tracks (e.g. TYPE_POSITION_3D, TYPE_ROTATION_3D and
			// TYPE_SCALE_3D) can point to the same TrackCache instance. So we need to make sure
			// that the weight is added only once per AnimationInstance.
			if (track->animation_instance_weight_applied_at == pass_id) {
				continue;
			}

			int blend_idx = track->blend_idx;
			ERR_CONTINUE(blend_idx < 0 || blend_idx >= track_count);
			real_t blend;
			if (!track_weights.is_empty() && blend_idx < static_cast<int>(track_weights.size())) {
				blend = track_weights[blend_idx] * weight;
			}
			else {
				blend = weight;
			}
			track->total_weight += blend;
			track->animation_instance_weight_applied_at = pass_id;
		}
	}
}

void AnimationMixer::make_animation_instance(
	const String& p_name, const PlaybackInfo& p_playback_info)
{
	const Ref<Animation>& animation = get_animation_or_null(p_name);
	ERR_FAIL_COND(animation.is_null());

	animation_instances.push_back(AnimationInstance(animation, p_playback_info));
}

void AnimationMixer::clear_animation_instances() { animation_instances.clear(); }

void AnimationMixer::advance(double p_time) { _process_animation(p_time); }

void AnimationMixer::clear_caches() { _clear_caches(); }

NodePath AnimationMixer::get_root_motion_track() const { return root_motion_track; }

void AnimationMixer::set_root_motion_local(bool p_enabled) { root_motion_local = p_enabled; }

bool AnimationMixer::is_root_motion_local() const { return root_motion_local; }

Vector3 AnimationMixer::get_root_motion_position() const { return root_motion_position; }

Quaternion AnimationMixer::get_root_motion_rotation() const { return root_motion_rotation; }

Vector3 AnimationMixer::get_root_motion_scale() const { return root_motion_scale; }

Vector3 AnimationMixer::get_root_motion_position_accumulator() const
{
	return root_motion_position_accumulator;
}

Quaternion AnimationMixer::get_root_motion_rotation_accumulator() const
{
	return root_motion_rotation_accumulator;
}

Vector3 AnimationMixer::get_root_motion_scale_accumulator() const
{
	return root_motion_scale_accumulator;
}

void AnimationMixer::set_reset_on_save_enabled(bool p_enabled) { reset_on_save = p_enabled; }

bool AnimationMixer::is_reset_on_save_enabled() const { return reset_on_save; }

bool AnimationMixer::can_apply_reset() const { return has_animation(SceneString(RESET)); }

void AnimationMixer::_node_removed(Node* p_node) { _clear_caches(); }

void AnimationMixer::_notification(int p_what)
{
	switch (p_what) {
	case NOTIFICATION_ENTER_TREE: {
		if (!processing) {
			set_physics_process_internal(false);
			set_process_internal(false);
		}
		_clear_caches();
	} break;

	case NOTIFICATION_INTERNAL_PROCESS: {
		if (active && callback_mode_process == ANIMATION_CALLBACK_MODE_PROCESS_IDLE) {
			_process_animation(get_process_delta_time());
		}
	} break;

	case NOTIFICATION_INTERNAL_PHYSICS_PROCESS: {
		if (active && callback_mode_process == ANIMATION_CALLBACK_MODE_PROCESS_PHYSICS) {
			_process_animation(get_physics_process_delta_time());
		}
	} break;

	case NOTIFICATION_EXIT_TREE: {
		_clear_caches();
	} break;
	}
}

#ifdef TOOLS_ENABLED
void AnimationMixer::get_argument_options(
	const String& p_function, int p_idx, List<String>* r_options) const
{
	const String pf = p_function;
	if (p_idx == 0) {
		if (pf == "get_animation" || pf == "has_animation") {
			for (const String& name : get_sorted_animation_list()) {
				r_options->push_back(String(name).quote());
			}
		}
		else if (pf == "get_animation_library" || pf == "has_animation_library" ||
				   pf == "remove_animation_library" || pf == "rename_animation_library") {
			LocalVector<String> al;
			get_animation_library_list(&al);
			for (const String& name : al) {
				r_options->push_back(String(name).quote());
			}
		}
	}
	Node::get_argument_options(p_function, p_idx, r_options);
}
#endif

AnimationMixer::AnimationMixer() { root_node = NodePath(".."); }

AnimationMixer::~AnimationMixer() {}

void AnimationMixer::_animation_set_cache_update() {}

void AnimationMixer::_remove_animation(const String& p_name) {}

void AnimationMixer::_process_animation(double p_delta, bool p_update_only) {}

void AnimationMixer::_animation_renamed(
	const String& p_name, const String& p_to_name, const String& p_library)
{
}

void AnimationMixer::_set_active(bool p_active) {}

uint32_t AnimationMixer::_get_libraries_property_usage() const { return 0; }

void AnimationMixer::_blend_post_process() {}

// --- animation_player.compat.inc ---
#ifndef DISABLE_DEPRECATED

#include "servers/display/display_server.h"

void AnimationPlayer::_set_process_callback_bind_compat_80813(
	AnimationPlayer::AnimationProcessCallback p_mode)
{
	set_callback_mode_process(
		static_cast<AnimationMixer::AnimationCallbackModeProcess>(static_cast<int>(p_mode)));
}

AnimationPlayer::AnimationProcessCallback
AnimationPlayer::_get_process_callback_bind_compat_80813() const
{
	return static_cast<AnimationProcessCallback>(static_cast<int>(get_callback_mode_process()));
}

AnimationPlayer::AnimationMethodCallMode
AnimationPlayer::_get_method_call_mode_bind_compat_80813() const
{
	return static_cast<AnimationMethodCallMode>(static_cast<int>(get_callback_mode_method()));
}

void AnimationPlayer::_set_root_bind_compat_80813(const NodePath& p_root) { set_root_node(p_root); }

NodePath AnimationPlayer::_get_root_bind_compat_80813() const { return get_root_node(); }

void AnimationPlayer::_seek_bind_compat_80813(double p_time, bool p_update)
{
	seek(p_time, p_update, false);
}

String AnimationPlayer::_get_current_animation_bind_compat_110767() const
{
	return get_current_animation();
}

void AnimationPlayer::_set_current_animation_bind_compat_110767(const String& p_animation)
{
	set_current_animation(p_animation);
}

String AnimationPlayer::_get_assigned_animation_bind_compat_110767() const
{
	return get_assigned_animation();
}

void AnimationPlayer::_set_assigned_animation_bind_compat_110767(const String& p_animation)
{
	set_assigned_animation(p_animation);
}

String AnimationPlayer::_get_autoplay_bind_compat_110767() const { return get_autoplay(); }

void AnimationPlayer::_set_autoplay_bind_compat_110767(const String& p_name)
{
	set_autoplay(p_name);
}

void AnimationPlayer::_bind_compatibility_methods() {}

#endif // DISABLE_DEPRECATED
#include "servers/display/display_server.h"
#include "servers/display/display_server.h"

void AnimationPlayer::_notification(int p_what)
{
	switch (p_what) {
	case NOTIFICATION_READY: {
		if (!Engine::is_editor_hint() && animation_set.has(autoplay)) {
			set_active(active);
			play(autoplay);
			_check_immediately_after_start();
		}
	} break;
	}
}

void AnimationPlayer::_process_playback_data(double p_delta, float p_blend,
	bool p_seeked, bool p_internal_seeked, bool p_started)
{
	double speed = speed_scale * pb_speed_scale;
	bool backwards = std::signbit(speed); // Negative zero means playing backwards too.
	double delta = p_started ? 0 : p_delta * speed;
	double next_pos = pb_pos + delta;

	double start = _pb_get_start_time();
	double end = _pb_get_end_time();
	AnimationData* p_from = &animation_set[pb_animation_name];

	Animation::LoopedFlag looped_flag = Animation::LOOPED_FLAG_NONE;

	switch (p_from->first->get_loop_mode()) {
	case Animation::LOOP_NONE: {
		if (Animation::is_less_approx(next_pos, start)) {
			next_pos = start;
		}
		else if (Animation::is_greater_approx(next_pos, end)) {
			next_pos = end;
		}
		delta = next_pos - pb_pos; // Fix delta (after determination of backwards because negative
								   // zero is lost here).
	} break;

	case Animation::LOOP_LINEAR: {
		if (Animation::is_less_approx(next_pos, start) &&
			Animation::is_greater_or_equal_approx(pb_pos, start)) {
			looped_flag = Animation::LOOPED_FLAG_START;
		}
		if (Animation::is_greater_approx(next_pos, end) &&
			Animation::is_less_or_equal_approx(pb_pos, end)) {
			looped_flag = Animation::LOOPED_FLAG_END;
		}
		next_pos = Math::fposmod(next_pos - start, end - start) + start;
	} break;

	case Animation::LOOP_PINGPONG: {
		if (Animation::is_less_approx(next_pos, start) &&
			Animation::is_greater_or_equal_approx(pb_pos, start)) {
			pb_speed_scale *= -1.0;
			looped_flag = Animation::LOOPED_FLAG_START;
		}
		if (Animation::is_greater_approx(next_pos, end) &&
			Animation::is_less_or_equal_approx(pb_pos, end)) {
			pb_speed_scale *= -1.0;
			looped_flag = Animation::LOOPED_FLAG_END;
		}
		next_pos = Math::pingpong(next_pos - start, end - start) + start;
	} break;

	default:
		break;
	}

	double prev_pos = pb_pos; // The animation may be changed during process, so it is safer that
							  // the state is changed before process.

	// End detection.
	{
		if (p_from->first->get_loop_mode() == Animation::LOOP_NONE) {
			if (!backwards && Animation::is_less_or_equal_approx(prev_pos, end) &&
				Math::is_equal_approx(next_pos, end)) {
				// Playback finished.
				next_pos = end; // Snap to the edge.
				end_reached = true;
				end_notify = Animation::is_less_approx(
					prev_pos, end); // Notify only if not already at the end.
				p_blend = 1.0;
			}
			if (backwards && Animation::is_greater_or_equal_approx(prev_pos, start) &&
				Math::is_equal_approx(next_pos, start)) {
				// Playback finished.
				next_pos = start; // Snap to the edge.
				end_reached = true;
				end_notify = Animation::is_greater_approx(
					prev_pos, start); // Notify only if not already at the beginning.
				p_blend = 1.0;
			}
		}
	}

	pb_pos = next_pos;

	PlaybackInfo pi;
	if (p_started) {
		std::get<0>(pi) = prev_pos;
		std::get<1>(pi) = 0;
		std::get<2>(pi) = start;
		std::get<3>(pi) = end;
		std::get<4>(pi) = true;
	}
	else {
		std::get<0>(pi) = next_pos;
		std::get<1>(pi) = delta;
		std::get<2>(pi) = start;
		std::get<3>(pi) = end;
		std::get<4>(pi) = p_seeked;
	}
	if (Math::is_zero_approx(std::get<1>(pi)) && backwards) {
		std::get<1>(pi) = -0.0; // Sign is needed to handle converted Continuous track from Discrete track
						 // correctly.
	}
	// Immediately after playback, discrete keys should be retrieved with EXACT mode since behind
	// keys must be ignored at that time.
	std::get<5>(pi) = !p_internal_seeked && !p_started;
	std::get<6>(pi) = looped_flag;
	std::get<7>(pi) = p_blend;
	make_animation_instance(pb_animation_name, pi);
}

float AnimationPlayer::get_current_blend_amount()
{
	return 1.0f;
}

void AnimationPlayer::_blend_playback_data(double p_delta, bool p_started)
{
	bool seeked = playback_seeked;
	bool internal_seeked = playback_internal_seeked;

	if (!Math::is_zero_approx(p_delta)) {
		playback_seeked = false;
		playback_internal_seeked = false;
	}

	_process_playback_data(
		p_delta, 1.0f, seeked, internal_seeked, p_started);

	if (end_reached && end_notify) {
		finished_anim = playback_assigned;
	}
}

void AnimationPlayer::_blend_capture(double p_delta)
{
	blend_capture(p_delta * Math::abs(speed_scale));
}

void AnimationPlayer::queue(const String& p_name)
{
	if (!is_playing()) {
		play(p_name);
	}
	else {
		playback_queue.push_back(p_name);
	}
}

void AnimationPlayer::clear_queue() { playback_queue.clear(); }

void AnimationPlayer::play_backwards(const String& p_name, double p_custom_blend)
{
	play(p_name, p_custom_blend, -1, true);
}

void AnimationPlayer::play_section_with_markers_backwards(const String& p_name,
	const String& p_start_marker, const String& p_end_marker, double p_custom_blend)
{
	play_section_with_markers(p_name, p_start_marker, p_end_marker, p_custom_blend, -1, true);
}

void AnimationPlayer::play_section_backwards(
	const String& p_name, double p_start_time, double p_end_time, double p_custom_blend)
{
	play_section(p_name, p_start_time, p_end_time, p_custom_blend, -1, true);
}

void AnimationPlayer::play(
	const String& p_name, double p_custom_blend, float p_custom_scale, bool p_from_end)
{
	if (auto_capture) {
		play_with_capture(p_name, auto_capture_duration, p_custom_blend, p_custom_scale, p_from_end,
			auto_capture_transition_type, auto_capture_ease_type);
	}
	else {
		_play(p_name, p_custom_blend, p_custom_scale, p_from_end);
	}
}

void AnimationPlayer::_play(
	const String& p_name, double p_custom_blend, float p_custom_scale, bool p_from_end)
{
	play_section_with_markers(
		p_name, String(), String(), p_custom_blend, p_custom_scale, p_from_end);
}

void AnimationPlayer::play_section_with_markers(const String& p_name,
	const String& p_start_marker, const String& p_end_marker, double p_custom_blend,
	float p_custom_scale, bool p_from_end)
{
	String name = p_name;

	if (name == String()) {
		name = playback_assigned;
	}

	AnimationData* ad = animation_set.getptr(name);
	ERR_FAIL_NULL_MSG(ad, vformat("Animation not found: %s.", name));

	const Ref<Animation>& animation = ad->first;

	ERR_FAIL_COND_MSG(p_start_marker == p_end_marker && !p_start_marker.is_empty(),
		vformat("Start marker and end marker cannot be the same marker: %s.", p_start_marker));
	ERR_FAIL_COND_MSG(!p_start_marker.is_empty() && !animation->has_marker(p_start_marker),
		vformat("Marker %s not found in animation: %s.", p_start_marker, name));
	ERR_FAIL_COND_MSG(!p_end_marker.is_empty() && !animation->has_marker(p_end_marker),
		vformat("Marker %s not found in animation: %s.", p_end_marker, name));

	double start_time = !p_start_marker.is_empty() ? animation->get_marker_time(p_start_marker) : -1;
	double end_time = !p_end_marker.is_empty() ? animation->get_marker_time(p_end_marker) : -1;

	ERR_FAIL_COND_MSG(
		!p_start_marker.is_empty() && !p_end_marker.is_empty() && Animation::is_greater_approx(start_time, end_time),
		vformat("End marker %s is placed earlier than start marker %s in animation: %s.",
			p_end_marker, p_start_marker, name));

	if (!p_start_marker.is_empty() && Animation::is_less_approx(start_time, 0)) {
		WARN_PRINT_ED(vformat("Negative time start marker: %s is invalid in the section, so the "
							  "start of the animation: %s is used instead.",
			p_start_marker, pb_animation_name));
	}
	if (!p_end_marker.is_empty() && Animation::is_less_approx(end_time, 0)) {
		WARN_PRINT_ED(vformat("Negative time end marker: %s is invalid in the section, so the end "
							  "of the animation: %s is used instead.",
			p_end_marker, pb_animation_name));
	}

	play_section(name, start_time, end_time, p_custom_blend, p_custom_scale, p_from_end);
}

void AnimationPlayer::play_with_capture(const String& p_name, double p_duration,
	double p_custom_blend, float p_custom_scale, bool p_from_end,
	Tween::TransitionType p_trans_type, Tween::EaseType p_ease_type)
{
	_capture(p_name, p_from_end, p_duration, p_trans_type, p_ease_type);
	_play(p_name, p_custom_blend, p_custom_scale, p_from_end);
}

bool AnimationPlayer::is_playing() const { return playing; }

String AnimationPlayer::get_current_animation() const
{
	return (is_playing() ? playback_assigned : String());
}

String AnimationPlayer::get_assigned_animation() const { return playback_assigned; }

void AnimationPlayer::pause() { _stop_internal(false, false); }

void AnimationPlayer::stop(bool p_keep_state) { _stop_internal(true, p_keep_state); }

void AnimationPlayer::set_speed_scale(float p_speed) { speed_scale = p_speed; }

float AnimationPlayer::get_speed_scale() const { return speed_scale; }

float AnimationPlayer::get_playing_speed() const
{
	if (!playing) {
		return 0;
	}
	return speed_scale * pb_speed_scale;
}

void AnimationPlayer::seek_internal(
	double p_time, bool p_update, bool p_update_only, bool p_is_internal_seek)
{
	if (!active) {
		return;
	}

	bool is_backward = Animation::is_less_approx(p_time, pb_pos);

	_check_immediately_after_start();

	pb_pos = p_time;
	if (!pb_is_enabled) {
		if (!playback_assigned.is_empty()) {
			AnimationData* ad = animation_set.getptr(playback_assigned);
			ERR_FAIL_NULL_MSG(ad, vformat("Animation not found: %s.", playback_assigned));
			pb_is_enabled = true;
			pb_animation_name = playback_assigned;
			pb_animation_length = ad->first->get_length();
		}
		if (!pb_is_enabled) {
			return; // There is no animation.
		}
	}

	double start = _pb_get_start_time();
	double end = _pb_get_end_time();

	// Clamp the seek position.
	p_time = CLAMP(p_time, start, end);

	playback_seeked = true;
	playback_internal_seeked = p_is_internal_seek;

	if (p_update) {
		_process_animation(is_backward ? -0.0 : 0.0, p_update_only);
		playback_seeked =
			false; // If animation was proceeded here, no more seek in internal process.
	}
}

void AnimationPlayer::seek(double p_time, bool p_update, bool p_update_only)
{
	seek_internal(p_time, p_update, p_update_only);
}

void AnimationPlayer::advance(double p_time)
{
	_check_immediately_after_start();
	AnimationMixer::advance(p_time);
}

void AnimationPlayer::_check_immediately_after_start()
{
	if (playback_started) {
		_process_animation(
			0); // Force process current key for Discrete/Method/Audio/AnimationPlayback. Then,
				// started flag is cleared.
	}
}

bool AnimationPlayer::is_valid() const { return pb_is_enabled; }

double AnimationPlayer::get_current_animation_position() const
{
	ERR_FAIL_COND_V_MSG(
		!pb_is_enabled, 0, "AnimationPlayer has no current animation.");
	return pb_pos;
}

double AnimationPlayer::get_current_animation_length() const
{
	ERR_FAIL_COND_V_MSG(
		!pb_is_enabled, 0, "AnimationPlayer has no current animation.");
	return pb_animation_length;
}

void AnimationPlayer::set_section_with_markers(
	const String& p_start_marker, const String& p_end_marker)
{
	ERR_FAIL_COND_MSG(!pb_is_enabled, "AnimationPlayer has no current animation.");
	ERR_FAIL_COND_MSG(p_start_marker == p_end_marker && !p_start_marker.is_empty(),
		vformat("Start marker and end marker cannot be the same marker: %s.", p_start_marker));
	ERR_FAIL_COND_MSG(
		!p_start_marker.is_empty() &&
			!animation_set[pb_animation_name].first->has_marker(p_start_marker),
		vformat("Marker %s not found in animation: %s.", p_start_marker,
			pb_animation_name));
	ERR_FAIL_COND_MSG(
		!p_end_marker.is_empty() &&
			!animation_set[pb_animation_name].first->has_marker(p_end_marker),
		vformat("Marker %s not found in animation: %s.", p_end_marker,
			pb_animation_name));
	double start_time =
		!p_start_marker.is_empty() ? animation_set[pb_animation_name].first->get_marker_time(
							 p_start_marker)
					   : -1;
	double end_time =
		!p_end_marker.is_empty() ? animation_set[pb_animation_name].first->get_marker_time(
						   p_end_marker)
					 : -1;
	if (!p_start_marker.is_empty() && Animation::is_less_approx(start_time, 0)) {
		WARN_PRINT_ONCE_ED(vformat("Marker %s time must be positive in animation: %s.",
			p_start_marker, pb_animation_name));
	}
	if (!p_end_marker.is_empty() && Animation::is_less_approx(end_time, 0)) {
		WARN_PRINT_ONCE_ED(vformat("Marker %s time must be positive in animation: %s.",
			p_end_marker, pb_animation_name));
	}
	set_section(start_time, end_time);
}

void AnimationPlayer::set_section(double p_start_time, double p_end_time)
{
	ERR_FAIL_COND_MSG(!pb_is_enabled, "AnimationPlayer has no current animation.");
	ERR_FAIL_COND_MSG(Animation::is_greater_or_equal_approx(p_start_time, 0) &&
						  Animation::is_greater_or_equal_approx(p_end_time, 0) &&
						  Animation::is_greater_or_equal_approx(p_start_time, p_end_time),
		vformat("Start time %f is greater than end time %f.", p_start_time, p_end_time));
	pb_start_time = p_start_time;
	pb_end_time = p_end_time;
	pb_pos = CLAMP(
		pb_pos, _pb_get_start_time(), _pb_get_end_time());
}

void AnimationPlayer::reset_section()
{
	pb_start_time = -1;
	pb_end_time = -1;
}

double AnimationPlayer::get_section_start_time() const
{
	ERR_FAIL_COND_V_MSG(!pb_is_enabled, pb_start_time,
		"AnimationPlayer has no current animation.");
	return _pb_get_start_time();
}

double AnimationPlayer::get_section_end_time() const
{
	ERR_FAIL_COND_V_MSG(!pb_is_enabled, pb_end_time,
		"AnimationPlayer has no current animation.");
	return _pb_get_end_time();
}

bool AnimationPlayer::has_section() const
{
	return Animation::is_greater_or_equal_approx(pb_start_time, 0) ||
		   Animation::is_greater_or_equal_approx(pb_end_time, 0);
}

void AnimationPlayer::set_autoplay(const String& p_name)
{
	if (is_inside_tree() && !Engine::is_editor_hint()) {
		WARN_PRINT("Setting autoplay after the node has been added to the scene has no effect.");
	}

	autoplay = p_name;
}

String AnimationPlayer::get_autoplay() const { return autoplay; }

void AnimationPlayer::set_movie_quit_on_finish_enabled(bool p_enabled)
{
	movie_quit_on_finish = p_enabled;
}

bool AnimationPlayer::is_movie_quit_on_finish_enabled() const { return movie_quit_on_finish; }

void AnimationPlayer::set_clear_cache_on_stop_enabled(bool p_enabled)
{
	clear_cache_on_stop = p_enabled;
}

bool AnimationPlayer::is_clear_cache_on_stop_enabled() const { return clear_cache_on_stop; }

void AnimationPlayer::_animation_changed(const String& p_name)
{
	AnimationMixer::_animation_changed(p_name);
	if (pb_is_enabled && pb_animation_name == p_name &&
		animation_set.has(p_name)) {
		pb_animation_length = animation_set[p_name].first->get_length();
	}
}

void AnimationPlayer::animation_set_next(const String& p_animation, const String& p_next)
{
	ERR_FAIL_COND_MSG(
		!animation_set.has(p_animation), vformat("Animation not found: %s.", p_animation));
	animation_next_set[p_animation] = p_next;
}

String AnimationPlayer::animation_get_next(const String& p_animation) const
{
	const String* next = animation_next_set.getptr(p_animation);
	if (!next) {
		return String();
	}
	return *next;
}

void AnimationPlayer::set_default_blend_time(double p_default) { default_blend_time = p_default; }

double AnimationPlayer::get_default_blend_time() const { return default_blend_time; }

void AnimationPlayer::set_blend_time(
	const String& p_animation1, const String& p_animation2, double p_time)
{
	ERR_FAIL_COND_MSG(
		!animation_set.has(p_animation1), vformat("Animation not found: %s.", p_animation1));
	ERR_FAIL_COND_MSG(
		!animation_set.has(p_animation2), vformat("Animation not found: %s.", p_animation2));
	ERR_FAIL_COND_MSG(p_time < 0, "Blend time cannot be smaller than 0.");

	BlendKey bk(p_animation1, p_animation2);
	if (Math::is_zero_approx(p_time)) {
		blend_times.erase(bk);
	}
	else {
		blend_times[bk] = p_time;
	}
}

double AnimationPlayer::get_blend_time(
	const String& p_animation1, const String& p_animation2) const
{
	BlendKey bk(p_animation1, p_animation2);

	if (const double* blend_time = blend_times.getptr(bk)) {
		return *blend_time;
	}
	else {
		return 0;
	}
}

bool AnimationPlayer::is_auto_capture() const { return auto_capture; }

void AnimationPlayer::set_auto_capture_duration(double p_auto_capture_duration)
{
	auto_capture_duration = p_auto_capture_duration;
}

double AnimationPlayer::get_auto_capture_duration() const { return auto_capture_duration; }

void AnimationPlayer::set_auto_capture_transition_type(
	Tween::TransitionType p_auto_capture_transition_type)
{
	auto_capture_transition_type = p_auto_capture_transition_type;
}

Tween::TransitionType AnimationPlayer::get_auto_capture_transition_type() const
{
	return auto_capture_transition_type;
}

void AnimationPlayer::set_auto_capture_ease_type(Tween::EaseType p_auto_capture_ease_type)
{
	auto_capture_ease_type = p_auto_capture_ease_type;
}

Tween::EaseType AnimationPlayer::get_auto_capture_ease_type() const
{
	return auto_capture_ease_type;
}

#ifdef TOOLS_ENABLED
void AnimationPlayer::get_argument_options(
	const String& p_function, int p_idx, List<String>* r_options) const
{
	const String pf = p_function;
	if (p_idx == 0 &&
		(pf == "play" || pf == "play_backwards" || pf == "has_animation" || pf == "queue")) {
		for (const String& name : get_sorted_animation_list()) {
			r_options->push_back(String(name).quote());
		}
	}
	AnimationMixer::get_argument_options(p_function, p_idx, r_options);
}
#endif

void AnimationPlayer::_animation_removed(const String& p_name, const String& p_library)
{
	AnimationMixer::_animation_removed(p_name, p_library);

	const String& name =
		p_library == String() ? p_name : String(String(p_library) + "/" + String(p_name));

	if (!animation_set.has(name)) {
		return; // No need to update because not the one from the library being used.
	}

	_animation_set_cache_update();

	// Erase blends if needed
	LocalVector<BlendKey> to_erase;
	for (const KeyValue<BlendKey, double>& E : blend_times) {
		const BlendKey& bk = E.key;
		if (bk.first == name || bk.second == name) {
			to_erase.push_back(bk);
		}
	}

	for (const BlendKey& bk : to_erase) {
		blend_times.erase(bk);
	}
}

void AnimationPlayer::_rename_animation(const String& p_from_name, const String& p_to_name)
{
	// Rename autoplay or blends if needed.
	LocalVector<BlendKey> to_erase;
	HashMap<BlendKey, double> to_insert;
	for (const KeyValue<BlendKey, double>& E : blend_times) {
		BlendKey bk = E.key;
		BlendKey new_bk = bk;
		bool erase = false;
		if (bk.first == p_from_name) {
			new_bk.first = p_to_name;
			erase = true;
		}
		if (bk.second == p_from_name) {
			new_bk.second = p_to_name;
			erase = true;
		}

		if (erase) {
			to_erase.push_back(bk);
			to_insert[new_bk] = E.value;
		}
	}

	for (const BlendKey& bk : to_erase) {
		blend_times.erase(bk);
	}

	while (to_insert.size()) {
		blend_times[to_insert.begin()->key] = to_insert.begin()->value;
		to_insert.remove(to_insert.begin());
	}

	if (autoplay == p_from_name) {
		autoplay = p_to_name;
	}
}

AnimationPlayer::AnimationPlayer() {}

AnimationPlayer::~AnimationPlayer() {}

void AnimationPlayer::_capture(
	String const&, bool, double, Tween::TransitionType, Tween::EaseType)
{
}

void AnimationPlayer::_stop_internal(bool, bool) {}

void AnimationPlayer::play_section(String const&, double, double, double, float, bool) {}

void AnimationPlayer::set_current_animation(String const&) {}

void AnimationPlayer::set_assigned_animation(String const&) {}

bool AnimationPlayer::_blend_pre_process(
		double p_delta, int p_track_count, const AHashMap<NodePath, int>& p_track_map)
{
	return false;
}

void AnimationPlayer::_blend_post_process() {}

#ifndef _3D_DISABLED

#include "servers/display/display_server.h"

class RootMotionView : public Node3D {
public:
	RenderInstance3D render_instance;

	Ref<ImmediateMesh> immediate;
	NodePath path;
	real_t cell_size = 1.0;
	real_t radius = 10.0;
	bool use_in_game = false;
	Color color = Color(0.5, 0.5, 1.0);
	bool first = true;
	bool zero_y = true;

	Ref<Material> immediate_material;

	Transform3D accumulated;

protected:
	void _notification(int p_what);
	VOLTAIRE_NOTIFICATION(RootMotionView, Node3D)
	virtual void fti_update_servers_xform() override;

public:
	virtual bool has_render_instance() const override { return true; }
	RID get_instance() const { return render_instance.get_instance(); }
	void set_base(const RID &p_base) { render_instance.set_base(p_base); }
	RID get_base() const { return render_instance.get_base(); }

	void set_animation_mixer(const NodePath &p_path);
	NodePath get_animation_mixer() const;

	void set_color(const Color &p_color);
	Color get_color() const;

	void set_cell_size(float p_size);
	float get_cell_size() const;

	void set_radius(float p_radius);
	float get_radius() const;

	void set_zero_y(bool p_zero_y);
	bool get_zero_y() const;

	AABB get_aabb() const;

	RootMotionView();
	~RootMotionView();
};

#include "servers/display/display_server.h"
#include "servers/display/display_server.h"

void RootMotionView::set_animation_mixer(const NodePath& p_path)
{
	path = p_path;
	first = true;
}

NodePath RootMotionView::get_animation_mixer() const { return path; }

void RootMotionView::set_color(const Color& p_color)
{
	color = p_color;
	first = true;
}

Color RootMotionView::get_color() const { return color; }

void RootMotionView::set_cell_size(float p_size)
{
	cell_size = p_size;
	first = true;
}

float RootMotionView::get_cell_size() const { return cell_size; }

void RootMotionView::set_radius(float p_radius)
{
	radius = p_radius;
	first = true;
}

float RootMotionView::get_radius() const { return radius; }

void RootMotionView::set_zero_y(bool p_zero_y) { zero_y = p_zero_y; }

bool RootMotionView::get_zero_y() const { return zero_y; }

AABB RootMotionView::get_aabb() const
{
	return AABB(Vector3(-radius, 0, -radius), Vector3(radius * 2, 0.001, radius * 2));
}

void RootMotionView::_notification(int p_what)
{
	render_instance.notification(this, p_what);
}

void RootMotionView::fti_update_servers_xform()
{
	render_instance.fti_update_servers_xform(this);
}

RootMotionView::RootMotionView()
{
	if (Engine::is_editor_hint()) {
		set_process_internal(true);
	}
	immediate.instantiate();
	set_base(immediate->get_rid());
}

RootMotionView::~RootMotionView() { set_base(RID()); }

#endif // _3D_DISABLED

#include "servers/display/display_server.h"
#include "core/typedefs.h"

/*
 * Derived from Robert Penner's easing equations: http://robertpenner.com/easing/
 *
 * Copyright (c) 2001 Robert Penner
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to deal
 * in the Software without restriction, including without limitation the rights
 * to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in all
 * copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 * SOFTWARE.
 */

namespace Linear {
inline real_t in(real_t t, real_t b, real_t c, real_t d) {
	return c * t / d + b;
}
}; // namespace Linear

namespace Sine {
inline real_t in(real_t t, real_t b, real_t c, real_t d) {
	return -c * Math::cos(t / d * (Math::PI / 2)) + c + b;
}

inline real_t out(real_t t, real_t b, real_t c, real_t d) {
	return c * Math::sin(t / d * (Math::PI / 2)) + b;
}

inline real_t in_out(real_t t, real_t b, real_t c, real_t d) {
	return -c / 2 * (Math::cos(Math::PI * t / d) - 1) + b;
}

inline real_t out_in(real_t t, real_t b, real_t c, real_t d) {
	if (t < d / 2) {
		return out(t * 2, b, c / 2, d);
	}
	real_t h = c / 2;
	return in(t * 2 - d, b + h, h, d);
}
}; // namespace Sine

namespace Quint {
inline real_t in(real_t t, real_t b, real_t c, real_t d) {
	return c * Math::pow(t / d, 5) + b;
}

inline real_t out(real_t t, real_t b, real_t c, real_t d) {
	return c * (Math::pow(t / d - 1, 5) + 1) + b;
}

inline real_t in_out(real_t t, real_t b, real_t c, real_t d) {
	t = t / d * 2;

	if (t < 1) {
		return c / 2 * Math::pow(t, 5) + b;
	}
	return c / 2 * (Math::pow(t - 2, 5) + 2) + b;
}

inline real_t out_in(real_t t, real_t b, real_t c, real_t d) {
	if (t < d / 2) {
		return out(t * 2, b, c / 2, d);
	}
	real_t h = c / 2;
	return in(t * 2 - d, b + h, h, d);
}
}; // namespace Quint

namespace Quart {
inline real_t in(real_t t, real_t b, real_t c, real_t d) {
	return c * Math::pow(t / d, 4) + b;
}

inline real_t out(real_t t, real_t b, real_t c, real_t d) {
	return -c * (Math::pow(t / d - 1, 4) - 1) + b;
}

inline real_t in_out(real_t t, real_t b, real_t c, real_t d) {
	t = t / d * 2;

	if (t < 1) {
		return c / 2 * Math::pow(t, 4) + b;
	}
	return -c / 2 * (Math::pow(t - 2, 4) - 2) + b;
}

inline real_t out_in(real_t t, real_t b, real_t c, real_t d) {
	if (t < d / 2) {
		return out(t * 2, b, c / 2, d);
	}
	real_t h = c / 2;
	return in(t * 2 - d, b + h, h, d);
}
}; // namespace Quart

namespace Quad {
inline real_t in(real_t t, real_t b, real_t c, real_t d) {
	return c * Math::pow(t / d, 2) + b;
}

inline real_t out(real_t t, real_t b, real_t c, real_t d) {
	t /= d;
	return -c * t * (t - 2) + b;
}

inline real_t in_out(real_t t, real_t b, real_t c, real_t d) {
	t = t / d * 2;

	if (t < 1) {
		return c / 2 * Math::pow(t, 2) + b;
	}
	return -c / 2 * ((t - 1) * (t - 3) - 1) + b;
}

inline real_t out_in(real_t t, real_t b, real_t c, real_t d) {
	if (t < d / 2) {
		return out(t * 2, b, c / 2, d);
	}
	real_t h = c / 2;
	return in(t * 2 - d, b + h, h, d);
}
}; // namespace Quad

namespace Expo {
inline real_t in(real_t t, real_t b, real_t c, real_t d) {
	if (t == 0) {
		return b;
	}
	return c * Math::pow(2, 10 * (t / d - 1)) + b - c * 0.001;
}

inline real_t out(real_t t, real_t b, real_t c, real_t d) {
	if (t == d) {
		return b + c;
	}
	return c * 1.001 * (-Math::pow(2, -10 * t / d) + 1) + b;
}

inline real_t in_out(real_t t, real_t b, real_t c, real_t d) {
	if (t == 0) {
		return b;
	}

	if (t == d) {
		return b + c;
	}

	t = t / d * 2;

	if (t < 1) {
		return c / 2 * Math::pow(2, 10 * (t - 1)) + b - c * 0.0005;
	}
	return c / 2 * 1.0005 * (-Math::pow(2, -10 * (t - 1)) + 2) + b;
}

inline real_t out_in(real_t t, real_t b, real_t c, real_t d) {
	if (t < d / 2) {
		return out(t * 2, b, c / 2, d);
	}
	real_t h = c / 2;
	return in(t * 2 - d, b + h, h, d);
}
}; // namespace Expo

namespace Elastic {
inline real_t in(real_t t, real_t b, real_t c, real_t d) {
	if (t == 0) {
		return b;
	}

	t /= d;
	if (t == 1) {
		return b + c;
	}

	t -= 1;
	float p = d * 0.3f;
	float a = c * Math::pow(2, 10 * t);
	float s = p / 4;

	return -(a * Math::sin((t * d - s) * (2 * Math::PI) / p)) + b;
}

inline real_t out(real_t t, real_t b, real_t c, real_t d) {
	if (t == 0) {
		return b;
	}

	t /= d;
	if (t == 1) {
		return b + c;
	}

	float p = d * 0.3f;
	float s = p / 4;

	return (c * Math::pow(2, -10 * t) * Math::sin((t * d - s) * (2 * Math::PI) / p) + c + b);
}

inline real_t in_out(real_t t, real_t b, real_t c, real_t d) {
	if (t == 0) {
		return b;
	}

	if ((t /= d / 2) == 2) {
		return b + c;
	}

	float p = d * (0.3f * 1.5f);
	float a = c;
	float s = p / 4;

	if (t < 1) {
		t -= 1;
		a *= Math::pow(2, 10 * t);
		return -0.5f * (a * Math::sin((t * d - s) * (2 * Math::PI) / p)) + b;
	}

	t -= 1;
	a *= Math::pow(2, -10 * t);
	return a * Math::sin((t * d - s) * (2 * Math::PI) / p) * 0.5f + c + b;
}

inline real_t out_in(real_t t, real_t b, real_t c, real_t d) {
	if (t < d / 2) {
		return out(t * 2, b, c / 2, d);
	}
	real_t h = c / 2;
	return in(t * 2 - d, b + h, h, d);
}
}; // namespace Elastic

namespace Cubic {
inline real_t in(real_t t, real_t b, real_t c, real_t d) {
	t /= d;
	return c * t * t * t + b;
}

inline real_t out(real_t t, real_t b, real_t c, real_t d) {
	t = t / d - 1;
	return c * (t * t * t + 1) + b;
}

inline real_t in_out(real_t t, real_t b, real_t c, real_t d) {
	t /= d / 2;
	if (t < 1) {
		return c / 2 * t * t * t + b;
	}

	t -= 2;
	return c / 2 * (t * t * t + 2) + b;
}

inline real_t out_in(real_t t, real_t b, real_t c, real_t d) {
	if (t < d / 2) {
		return out(t * 2, b, c / 2, d);
	}
	real_t h = c / 2;
	return in(t * 2 - d, b + h, h, d);
}
}; // namespace Cubic

namespace Circ {
inline real_t in(real_t t, real_t b, real_t c, real_t d) {
	t /= d;
	return -c * (Math::sqrt(1 - t * t) - 1) + b;
}

inline real_t out(real_t t, real_t b, real_t c, real_t d) {
	t = t / d - 1;
	return c * Math::sqrt(1 - t * t) + b;
}

inline real_t in_out(real_t t, real_t b, real_t c, real_t d) {
	t /= d / 2;
	if (t < 1) {
		return -c / 2 * (Math::sqrt(1 - t * t) - 1) + b;
	}

	t -= 2;
	return c / 2 * (Math::sqrt(1 - t * t) + 1) + b;
}

inline real_t out_in(real_t t, real_t b, real_t c, real_t d) {
	if (t < d / 2) {
		return out(t * 2, b, c / 2, d);
	}
	real_t h = c / 2;
	return in(t * 2 - d, b + h, h, d);
}
}; // namespace Circ

namespace Bounce {
inline real_t out(real_t t, real_t b, real_t c, real_t d) {
	t /= d;

	if (t < (1 / 2.75f)) {
		return c * (7.5625f * t * t) + b;
	}

	if (t < (2 / 2.75f)) {
		t -= 1.5f / 2.75f;
		return c * (7.5625f * t * t + 0.75f) + b;
	}

	if (t < (2.5 / 2.75)) {
		t -= 2.25f / 2.75f;
		return c * (7.5625f * t * t + 0.9375f) + b;
	}

	t -= 2.625f / 2.75f;
	return c * (7.5625f * t * t + 0.984375f) + b;
}

inline real_t in(real_t t, real_t b, real_t c, real_t d) {
	return c - out(d - t, 0, c, d) + b;
}

inline real_t in_out(real_t t, real_t b, real_t c, real_t d) {
	if (t < d / 2) {
		return in(t * 2, b, c / 2, d);
	}
	real_t h = c / 2;
	return out(t * 2 - d, b + h, h, d);
}

inline real_t out_in(real_t t, real_t b, real_t c, real_t d) {
	if (t < d / 2) {
		return out(t * 2, b, c / 2, d);
	}
	real_t h = c / 2;
	return in(t * 2 - d, b + h, h, d);
}
}; // namespace Bounce

namespace Back {
inline real_t in(real_t t, real_t b, real_t c, real_t d) {
	float s = 1.70158f;
	t /= d;

	return c * t * t * ((s + 1) * t - s) + b;
}

inline real_t out(real_t t, real_t b, real_t c, real_t d) {
	float s = 1.70158f;
	t = t / d - 1;

	return c * (t * t * ((s + 1) * t + s) + 1) + b;
}

inline real_t in_out(real_t t, real_t b, real_t c, real_t d) {
	float s = 1.70158f * 1.525f;
	t /= d / 2;

	if (t < 1) {
		return c / 2 * (t * t * ((s + 1) * t - s)) + b;
	}

	t -= 2;
	return c / 2 * (t * t * ((s + 1) * t + s) + 2) + b;
}

inline real_t out_in(real_t t, real_t b, real_t c, real_t d) {
	if (t < d / 2) {
		return out(t * 2, b, c / 2, d);
	}
	real_t h = c / 2;
	return in(t * 2 - d, b + h, h, d);
}
}; // namespace Back

namespace Spring {
inline real_t out(real_t t, real_t b, real_t c, real_t d) {
	t /= d;
	real_t s = 1.0 - t;
	t = (Math::sin(t * Math::PI * (0.2 + 2.5 * t * t * t)) * Math::pow(s, (real_t)2.2) + t) * (1.0 + (1.2 * s));
	return c * t + b;
}

inline real_t in(real_t t, real_t b, real_t c, real_t d) {
	return c - out(d - t, 0, c, d) + b;
}

inline real_t in_out(real_t t, real_t b, real_t c, real_t d) {
	if (t < d / 2) {
		return in(t * 2, b, c / 2, d);
	}
	real_t h = c / 2;
	return out(t * 2 - d, b + h, h, d);
}

inline real_t out_in(real_t t, real_t b, real_t c, real_t d) {
	if (t < d / 2) {
		return out(t * 2, b, c / 2, d);
	}
	real_t h = c / 2;
	return in(t * 2 - d, b + h, h, d);
}
}; // namespace Spring

#include "servers/display/display_server.h"

#define CHECK_VALID()                                                                              \
	ERR_FAIL_COND_V_MSG(                                                                           \
		!valid, nullptr, "Tween invalid. Either finished or created outside scene tree.");         \
	ERR_FAIL_COND_V_MSG(                                                                           \
		started, nullptr, "Can't append to a Tween that has started. Use stop() first.");

Tween::interpolater Tween::interpolaters[Tween::TRANS_MAX][Tween::EASE_MAX] = {
	{&Linear::in, &Linear::in, &Linear::in, &Linear::in}, // Linear is the same for each easing.
	{&Sine::in, &Sine::out, &Sine::in_out, &Sine::out_in},
	{&Quint::in, &Quint::out, &Quint::in_out, &Quint::out_in},
	{&Quart::in, &Quart::out, &Quart::in_out, &Quart::out_in},
	{&Quad::in, &Quad::out, &Quad::in_out, &Quad::out_in},
	{&Expo::in, &Expo::out, &Expo::in_out, &Expo::out_in},
	{&Elastic::in, &Elastic::out, &Elastic::in_out, &Elastic::out_in},
	{&Cubic::in, &Cubic::out, &Cubic::in_out, &Cubic::out_in},
	{&Circ::in, &Circ::out, &Circ::in_out, &Circ::out_in},
	{&Bounce::in, &Bounce::out, &Bounce::in_out, &Bounce::out_in},
	{&Back::in, &Back::out, &Back::in_out, &Back::out_in},
	{&Spring::in, &Spring::out, &Spring::in_out, &Spring::out_in},
};

void Tween::_start_tweeners()
{
	if (tweeners.is_empty()) {
		dead = true;
		ERR_FAIL_MSG("Tween without commands, aborting.");
	}

	for (Ref<Tweener>& tweener : tweeners[current_step]) {
		tweener->start();
	}
}

void Tween::_stop_internal(bool p_reset)
{
	running = false;
	if (p_reset) {
		started = false;
		dead = false;
		total_time = 0;
	}
}

Ref<Tweener> Tween::tween_interval(double p_time)
{
	CHECK_VALID();
	Ref<Tweener> tweener;
	tweener.instantiate(Tweener::TWEENER_INTERVAL, p_time);
	append(tweener);
	return tweener;
}

Ref<Tweener> Tween::tween_subtween(Tween* rp_subtween)
{
	CHECK_VALID();
	ERR_FAIL_NULL_V(rp_subtween, nullptr);

	Ref<Tweener> tweener;
	tweener.instantiate(Ref<Tween>(rp_subtween));

	// Remove the tween from its parent tree, if it has one.
	// If the user created this tween without a parent tree attached,
	// then this step isn't necessary.
	if (tweener->subtween->is_in_tree) {
		SceneTree::remove_tween(tweener->subtween);
		tweener->subtween->is_in_tree = false;
	}
	subtweens.push_back(rp_subtween);
	append(tweener);
	return tweener;
}

Ref<Tweener> Tween::tween_callback(void (*p_callback)())
{
	CHECK_VALID();
	Ref<Tweener> tweener;
	tweener.instantiate(Tweener::TWEENER_CALLBACK);
	tweener->callback = p_callback;
	append(tweener);
	return tweener;
}

Ref<Tweener> Tween::tween_property(const Vector<String>& p_property, double p_duration)
{
	CHECK_VALID();
	Ref<Tweener> tweener;
	tweener.instantiate(Tweener::TWEENER_PROPERTY, p_duration);
	tweener->property = p_property;
	append(tweener);
	return tweener;
}

Ref<Tweener> Tween::tween_method(double p_duration)
{
	CHECK_VALID();
	Ref<Tweener> tweener;
	tweener.instantiate(Tweener::TWEENER_METHOD, p_duration);
	append(tweener);
	return tweener;
}

void Tween::append(Ref<Tweener> p_tweener)
{
	p_tweener->set_tween(this);

	if (parallel_enabled) {
		current_step = MAX(current_step, 0);
	}
	else {
		current_step++;
	}
	parallel_enabled = default_parallel;

	tweeners.resize(current_step + 1);
	tweeners[current_step].push_back(p_tweener);
}

void Tween::stop() { _stop_internal(true); }

void Tween::pause() { _stop_internal(false); }

void Tween::play()
{
	ERR_FAIL_COND_MSG(!valid, "Tween invalid. Either finished or created outside scene tree.");
	ERR_FAIL_COND_MSG(dead, "Can't play finished Tween, use stop() first to reset its state.");
	running = true;
}

void Tween::kill()
{
	running = false; // For the sake of is_running().
	valid = false;
	dead = true;

	// Kill all subtweens of this tween.
	for (Ref<Tween>& st : subtweens) {
		st->kill();
	}
}

bool Tween::has_tweeners() const { return !tweeners.is_empty(); }

bool Tween::is_running() { return running; }

bool Tween::is_valid() { return valid; }

void Tween::clear()
{
	valid = false;
	tweeners.clear();
}

Tween* Tween::set_process_mode(TweenProcessMode p_mode)
{
	process_mode = p_mode;
	return this;
}

Tween::TweenProcessMode Tween::get_process_mode() const { return process_mode; }

Tween* Tween::set_pause_mode(TweenPauseMode p_mode)
{
	pause_mode = p_mode;
	return this;
}

Tween::TweenPauseMode Tween::get_pause_mode() const { return pause_mode; }

Tween* Tween::set_ignore_time_scale(bool p_ignore)
{
	ignore_time_scale = p_ignore;
	return this;
}

bool Tween::is_ignoring_time_scale() const { return ignore_time_scale; }

Tween* Tween::set_parallel(bool p_parallel)
{
	default_parallel = p_parallel;
	parallel_enabled = p_parallel;
	return this;
}

Tween* Tween::set_loops(int p_loops)
{
	loops = p_loops;
	return this;
}

int Tween::get_loops_left() const
{
	if (loops <= 0) {
		return -1; // Infinite loop.
	}
	else {
		return loops - loops_done;
	}
}

Tween* Tween::set_speed_scale(float p_speed)
{
	speed_scale = p_speed;
	return this;
}

Tween* Tween::set_trans(TransitionType p_trans)
{
	default_transition = p_trans;
	return this;
}

Tween::TransitionType Tween::get_trans() const { return default_transition; }

Tween* Tween::set_ease(EaseType p_ease)
{
	default_ease = p_ease;
	return this;
}

Tween::EaseType Tween::get_ease() const { return default_ease; }

Tween* Tween::parallel()
{
	parallel_enabled = true;
	return this;
}

Tween* Tween::chain()
{
	parallel_enabled = false;
	return this;
}

bool Tween::custom_step(double p_delta)
{
	ERR_FAIL_COND_V_MSG(in_step, true, "Can't call custom_step() during another Tween step.");

	bool r = running;
	running = true;
	bool ret = step(p_delta);
	running = running && r; // Running might turn false when Tween finished.
	return ret;
}

bool Tween::step(double p_delta) { return true; }

bool Tween::can_process(bool p_tree_paused) const
{
	if (is_bound && pause_mode == TWEEN_PAUSE_BOUND) {
		Node* node = get_bound_node();
		if (node) {
			return node->is_inside_tree() && node->can_process();
		}
	}

	return !p_tree_paused || pause_mode == TWEEN_PAUSE_PROCESS;
}

double Tween::get_total_time() const { return total_time; }

real_t Tween::run_equation(TransitionType p_trans_type, EaseType p_ease_type, real_t p_time,
	real_t p_initial, real_t p_delta, real_t p_duration)
{
	if (p_duration == 0) {
		// Special case to avoid dividing by 0 in equations.
		return p_initial + p_delta;
	}

	interpolater func = interpolaters[p_trans_type][p_ease_type];
	return func(p_time, p_initial, p_delta, p_duration);
}

Tween* Tween::bind_node(const Node* rp_node)
{
	ERR_FAIL_NULL_V(rp_node, this);
	bound_node = const_cast<Node*>(rp_node);
	is_bound = true;
	return this;
}

Node* Tween::get_bound_node() const { return bound_node; }

String Tween::_to_string() { return String(); }

Tween::Tween() { ERR_FAIL_MSG("Tween can't be created directly. Use create_tween() method."); }

Tween::Tween(bool p_in_tree)
{
	is_in_tree = p_in_tree;
	valid = true;
}

Tween::~Tween() = default;

Ref<Tweener> Tweener::from(double p_value)
{
	initial_val = p_value;
	do_continue = false;
	return this;
}

Ref<Tweener> Tweener::from_current()
{
	do_continue = false;
	return this;
}

Ref<Tweener> Tweener::as_relative()
{
	relative = true;
	return this;
}

Ref<Tweener> Tweener::set_trans(Tween::TransitionType p_trans)
{
	trans_type = p_trans;
	return this;
}

Ref<Tweener> Tweener::set_ease(Tween::EaseType p_ease)
{
	ease_type = p_ease;
	return this;
}

Ref<Tweener> Tweener::set_custom_interpolator(real_t (*p_interpolator)(real_t))
{
	custom_interpolator = p_interpolator;
	return this;
}

Ref<Tweener> Tweener::set_delay(double p_delay)
{
	delay = p_delay;
	return this;
}

Ref<Tweener> Tweener::set_timeout(double p_timeout)
{
	timeout = p_timeout;
	return this;
}

void Tweener::set_tween(const Ref<Tween>& p_tween)
{
	tween = p_tween.ptr();
	if (type == TWEENER_PROPERTY || type == TWEENER_METHOD) {
		if (trans_type == Tween::TRANS_MAX && p_tween.is_valid()) {
			trans_type = p_tween->get_trans();
		}
		if (ease_type == Tween::EASE_MAX && p_tween.is_valid()) {
			ease_type = p_tween->get_ease();
		}
	}
}

Ref<Tween> Tweener::_get_tween() { return Ref<Tween>(tween); }

void Tweener::_finish() { finished = true; }

void Tweener::start()
{
	elapsed_time = 0;
	finished = false;

	switch (type) {
	case TWEENER_SUBTWEEN: {
		if (subtween.is_null()) {
			_finish();
			return;
		}
		// Reset the subtween.
		subtween->stop();

		// It's possible that a subtween could be killed before it is started;
		// if so, we just want to skip it entirely.
		if (subtween->is_valid()) {
			subtween->play();
		}
		else {
			_finish();
		}
	} break;
	case TWEENER_AWAIT: {
		received = false;
	} break;
	case TWEENER_INTERVAL:
	case TWEENER_CALLBACK:
	case TWEENER_PROPERTY:
	case TWEENER_METHOD:
		break;
	}
}

bool Tweener::step(double& r_delta)
{
	switch (type) {
	case TWEENER_INTERVAL: {
		if (finished) {
			return false;
		}

		elapsed_time += r_delta;

		if (elapsed_time < duration) {
			r_delta = 0;
			return true;
		}
		else {
			r_delta = elapsed_time - duration;
			_finish();
			return false;
		}
	}
	case TWEENER_SUBTWEEN: {
		if (finished) {
			return false;
		}

		elapsed_time += r_delta;

		if (elapsed_time < delay) {
			r_delta = 0;
			return true;
		}

		if (subtween.is_null() || !subtween->step(r_delta)) {
			r_delta = elapsed_time - delay - (subtween.is_valid() ? subtween->get_total_time() : 0.0);
			_finish();
			return false;
		}

		r_delta = 0;
		return true;
	}
	case TWEENER_CALLBACK: {
		if (finished) {
			return false;
		}

		elapsed_time += r_delta;
		if (elapsed_time < delay) {
			r_delta = 0;
			return true;
		}

		if (callback) {
			callback();
		}
		r_delta = elapsed_time - delay;
		_finish();
		return false;
	}
	case TWEENER_PROPERTY:
	case TWEENER_METHOD:
	case TWEENER_AWAIT: {
		return true;
	}
	}
	return false;
}

Tweener::Tweener()
{
	ERR_FAIL_MSG("Tweener can't be created directly. Use the tween_*() methods in Tween.");
}

Tweener::Tweener(Type p_type) : type(p_type) {}

Tweener::Tweener(Type p_type, double p_duration) : type(p_type), duration(p_duration) {}

Tweener::Tweener(const Ref<Tween>& p_subtween) : subtween(p_subtween), type(TWEENER_SUBTWEEN) {}

#include "servers/display/display_server.h"
#include "servers/display/display_server.h"
#include "servers/display/display_server.h"
#include "servers/display/display_server.h"
#include "servers/display/display_server.h"
#include "servers/display/display_server.h"
#include "servers/display/display_server.h"
#include "servers/display/display_server.h"

#ifdef TOOLS_ENABLED
#endif

void dlg_chrome_init_controls(DialogChrome& r_c, Window* p_owner)
{
	p_owner->set_wrap_controls(true);
	p_owner->set_visible(false);
	p_owner->set_transient(true);
	p_owner->set_exclusive(true);
	p_owner->set_clamp_to_embedder(true);
	p_owner->set_keep_title_visible(true);

	std::get<1>(r_c) = memnew(Panel);
	p_owner->add_child(std::get<1>(r_c), false, Node::INTERNAL_MODE_FRONT);

	std::get<2>(r_c) = memnew(Label);
	std::get<2>(r_c)->set_anchors_and_offsets_preset(Control::PRESET_FULL_RECT);
	p_owner->add_child(std::get<2>(r_c), false, Node::INTERNAL_MODE_FRONT);

	std::get<3>(r_c) = Control::create_hbox();
	p_owner->add_child(std::get<3>(r_c), false, Node::INTERNAL_MODE_FRONT);

	std::get<4>(r_c) = memnew(Button);
	std::get<4>(r_c)->set_text(std::get<9>(r_c));
	std::get<3>(r_c)->add_child(std::get<4>(r_c));

	if (std::get<6>(r_c)) {
		std::get<5>(r_c) = memnew(Button);
		std::get<5>(r_c)->set_text("Cancel");
		std::get<3>(r_c)->add_child(std::get<5>(r_c));
		if (dlg_chrome_swap_cancel_ok) {
			std::get<3>(r_c)->move_child(std::get<5>(r_c), 0);
		}
	}
}

bool dlg_chrome_handle_escape_input(const DialogChrome& r_c, const InputEvent& p_event)
{
	return std::get<11>(r_c) && p_event.is_action_pressed(SNAME("ui_close_dialog"), false, true);
}

bool dlg_chrome_should_cancel_on_parent_focus(const DialogChrome& r_c, const Window* p_owner)
{
	return std::get<7>(r_c) && !p_owner->is_exclusive() && p_owner->get_flag(Window::FLAG_POPUP);
}

void dlg_chrome_update_child_rects(DialogChrome&, Window*) {}

void dlg_chrome_update_ok_text(DialogChrome& r_c, Window* p_owner)
{
	if (!std::get<4>(r_c)) {
		return;
	}
	String prev_text = std::get<4>(r_c)->get_text();
	String new_text = std::get<8>(r_c).is_empty() ? std::get<9>(r_c) : std::get<8>(r_c);

	if (new_text == prev_text) {
		return;
	}
	std::get<4>(r_c)->set_text(new_text);

	p_owner->child_controls_changed();
	if (p_owner->is_visible()) {
		dlg_chrome_update_child_rects(r_c, p_owner);
	}
}

void dlg_chrome_set_default_ok_text(DialogChrome& r_c, Window* p_owner, const String& p_text)
{
	std::get<9>(r_c) = p_text;
	dlg_chrome_update_ok_text(r_c, p_owner);
}

void dlg_chrome_set_cancel_button_text(DialogChrome& r_c, const String& p_cancel_button_text)
{
	if (std::get<5>(r_c)) {
		std::get<5>(r_c)->set_text(p_cancel_button_text);
	}
}

String dlg_chrome_get_cancel_button_text(const DialogChrome& r_c)
{
	return std::get<5>(r_c) ? std::get<5>(r_c)->get_text() : String();
}

void dlg_chrome_set_text(DialogChrome& r_c, Window* p_owner, const String& p_text)
{
	if (!std::get<2>(r_c) || std::get<2>(r_c)->get_text() == p_text) {
		return;
	}

	std::get<2>(r_c)->set_text(p_text);

	p_owner->child_controls_changed();
	if (p_owner->is_visible()) {
		dlg_chrome_update_child_rects(r_c, p_owner);
	}
}

String dlg_chrome_get_text(const DialogChrome& r_c)
{
	return std::get<2>(r_c) ? std::get<2>(r_c)->get_text() : String();
}

void dlg_chrome_set_autowrap(DialogChrome& r_c, bool p_autowrap)
{
	if (std::get<2>(r_c)) {
		std::get<2>(r_c)->set_autowrap_mode(
			p_autowrap ? TextServer::AUTOWRAP_WORD : TextServer::AUTOWRAP_OFF);
	}
}

bool dlg_chrome_has_autowrap(const DialogChrome& r_c)
{
	return std::get<2>(r_c) && std::get<2>(r_c)->get_autowrap_mode() != TextServer::AUTOWRAP_OFF;
}

void dlg_chrome_set_ok_button_text(DialogChrome& r_c, Window* p_owner, const String& p_ok_button_text)
{
	std::get<8>(r_c) = p_ok_button_text;
	dlg_chrome_update_ok_text(r_c, p_owner);
}

Size2 Dialog::_get_contents_minimum_size() const { return Size2(); }

void Dialog::_input_from_window(const InputEvent& p_event)
{
	if (dlg_chrome_handle_escape_input(chrome, p_event)) {
		_cancel_pressed();
	}
	Window::_input_from_window(p_event);
}

void Dialog::_parent_focused()
{
	if (dlg_chrome_should_cancel_on_parent_focus(chrome, this)) {
		_cancel_pressed();
	}
}

void Dialog::_text_submitted(const String& p_text)
{
	if (get_ok_button() && get_ok_button()->is_disabled()) {
		return;
	}
	_ok_pressed();
}

void Dialog::_post_popup()
{
	Window::_post_popup();
	dlg_chrome_post_popup(chrome);
}

void Dialog::_notification(int p_what)
{
	if (p_what == NOTIFICATION_VISIBILITY_CHANGED && !is_visible()) {
		std::get<7>(chrome) = false;
	}
}

void Dialog::set_swap_cancel_ok(bool p_swap) { dlg_chrome_swap_cancel_ok = p_swap; }

void Dialog::_cancel_pressed()
{
	hide();
}

void Dialog::_ok_pressed()
{
	if (std::get<10>(chrome)) {
		hide();
	}
}

Dialog::Dialog(bool p_with_cancel) : chrome(make_dialog_chrome(p_with_cancel))
{
	dlg_chrome_init_controls(chrome, this);
}

// --- file_dialog.cpp ---

void FileDialog::popup_file_dialog()
{
	popup_centered_clamped(Vector2(1050, 700) * get_theme_default_base_scale(), 0.8f);
	_focus_file_text();
}

void FileDialog::_focus_file_text()
{
	int lp = filename_edit->get_text().rfind_char('.');
	if (lp != -1) {
		filename_edit->select(0, lp);
		if (filename_edit->is_inside_tree() && !is_part_of_edited_scene()) {
			filename_edit->grab_focus();
		}
	}
}

bool FileDialog::_can_use_native_popup() const
{
	if (access == ACCESS_RESOURCES || access == ACCESS_USERDATA || options.size() > 0) {
		return DisplayServer::has_feature(
			DisplayServerEnums::FEATURE_NATIVE_DIALOG_FILE_EXTRA);
	}
	return DisplayServer::has_feature(
		DisplayServerEnums::FEATURE_NATIVE_DIALOG_FILE);
}

Vector2i FileDialog::_get_list_mode_icon_size() const { return tc_file->get_size(); }

void FileDialog::_input_from_window(const InputEvent& p_event)
{
	if (dlg_chrome_handle_escape_input(chrome, p_event)) {
		_cancel_pressed();
	}
	Window::_input_from_window(p_event);
}

void FileDialog::_post_popup()
{
	Window::_post_popup();
	dlg_chrome_post_popup(chrome);
}

void FileDialog::_notification(int p_what)
{
	if (p_what == NOTIFICATION_VISIBILITY_CHANGED && !is_visible()) {
		std::get<7>(chrome) = false;
	}
}

void FileDialog::_popup_base(const Rect2i& p_screen_rect)
{
#ifdef TOOLS_ENABLED
	if (is_part_of_edited_scene()) {
		Window::_popup_base(p_screen_rect);
		return;
	}
#endif

	if (_should_use_native_popup()) {
		_native_popup();
	}
	else {
		Window::_popup_base(p_screen_rect);
	}
}

void FileDialog::_clear_changed_status()
{
	favorites_changed = false;
	recents_changed = false;
}

void FileDialog::set_visible(bool p_visible)
{
	if (p_visible) {
		_update_option_controls();
	}

#ifdef TOOLS_ENABLED
	if (is_part_of_edited_scene()) {
		Window::set_visible(p_visible);
		return;
	}
#endif

	if (_should_use_native_popup()) {
		if (p_visible) {
			_native_popup();
		}
	}
	else {
		Window::set_visible(p_visible);
	}
}

bool FileDialog::_should_use_native_popup() const
{
	return _can_use_native_popup() && (use_native_dialog || OS::is_sandboxed());
}

Vector<String> FileDialog::get_selected_files() const
{
	const String current_dir = dir_access->get_current_dir();
	Vector<String> list;
	for (int idx : file_list->get_selected_items()) {
		list.push_back(current_dir.path_join(file_list->get_item_text(idx)));
	}
	return list;
}

void FileDialog::_dir_submitted(String p_dir)
{
	String new_dir = OS::expand_path(p_dir);
#ifdef WINDOWS_ENABLED
	if (root_prefix.is_empty() && drives->is_visible() && !new_dir.is_network_share_path() &&
		new_dir.is_absolute_path() && new_dir.find(":/") == -1 && new_dir.find(":\\") == -1) {
		// Non network path without X:/ prefix on Windows, add drive letter.
		new_dir = drives->get_popup()
					  ->get_item_metadata(selected_drive)
					  .
					  operator Dictionary()["path"]
					  .
					  operator String()
					  .path_join(new_dir);
	}
#endif
	if (!root_prefix.is_empty()) {
		new_dir = root_prefix.path_join(new_dir);
	}
	_change_dir(new_dir);
	if (mode != FILE_MODE_SAVE_FILE) {
		filename_edit->set_text("");
	}
	_push_history();
}

void FileDialog::_cancel_pressed()
{
	filename_edit->set_text("");
	hide();
}

void FileDialog::_go_up()
{
	_change_dir(get_current_dir().trim_suffix("/").get_base_dir());
	_push_history();
}

int FileDialog::_get_selected_file_idx()
{
	const PackedInt32Array selected = file_list->get_selected_items();
	return selected.is_empty() ? -1 : selected[0];
}

void FileDialog::update_file_name()
{
	int idx = filter->get_selected() - 1;
	if ((idx == -1 && filter->get_item_count() == 2) ||
		(filter->get_item_count() > 2 && idx >= 0 && idx < filter->get_item_count() - 2)) {
		if (idx == -1) {
			idx += 1;
		}
		String filter_str = filters[idx];
		String file_str = filename_edit->get_text();
		String base_name = file_str.get_basename();
		Vector<String> filter_substr = filter_str.split(";");
		if (filter_substr.size() >= 2) {
			file_str = base_name + "." + filter_substr[0].strip_edges().get_extension().to_lower();
		}
		else {
			file_str = base_name + "." + filter_str.strip_edges().get_extension().to_lower();
		}
		filename_edit->set_text(file_str);
	}
}

void FileDialog::_empty_clicked(const Vector2& p_pos, MouseButton p_button)
{
	if (p_button == MouseButton::RIGHT) {
		_popup_menu(p_pos, -1);
	}
	else if (p_button == MouseButton::LEFT) {
		deselect_all();
	}
}

void FileDialog::_item_clicked(int p_item, const Vector2& p_pos, MouseButton p_button)
{
	if (p_button == MouseButton::RIGHT) {
		_popup_menu(p_pos, p_item);
	}
}

void FileDialog::_filter_selected(int)
{
	update_file_name();
	update_file_list();
}

void FileDialog::_file_list_select_first()
{
	if (file_list->get_item_count() > 0) {
		file_list->select(0);
		_file_list_selected(0);
	}
}

void FileDialog::_delete_confirm()
{
	Error err = OS::move_to_trash(_get_item_path(_get_selected_file_idx()));
	if (err == OK) {
		invalidate();
		_dir_contents_changed();
	}
}

void FileDialog::update_filename_filter()
{
	if (filename_filter->get_text() == file_name_filter) {
		return;
	}
	set_filename_filter(filename_filter->get_text());
}

void FileDialog::clear_filters()
{
	filters.clear();
	update_filters();
	invalidate();
}

void FileDialog::add_filter(
	const String& p_filter, const String& p_description, const String& p_mime)
{
	ERR_FAIL_COND_MSG(
		p_filter.begins_with("."), "Filter must be \"filename.extension\", can't start with dot.");
	if (p_description.is_empty() && p_mime.is_empty()) {
		filters.push_back(p_filter);
	}
	else if (p_mime.is_empty()) {
		filters.push_back(vformat("%s ; %s", p_filter, p_description));
	}
	else {
		filters.push_back(vformat("%s ; %s ; %s", p_filter, p_description, p_mime));
	}
	update_filters();
	invalidate();
}

void FileDialog::set_filters(const Vector<String>& p_filters)
{
	if (filters == p_filters) {
		return;
	}
	filters = p_filters;
	update_filters();
	invalidate();
}

Vector<String> FileDialog::get_filters() const { return filters; }

String FileDialog::get_filename_filter() const { return file_name_filter; }

String FileDialog::get_current_dir() const { return full_dir; }

String FileDialog::get_current_file() const { return filename_edit->get_text(); }

String FileDialog::get_current_path() const
{
	return full_dir.path_join(filename_edit->get_text());
}

void FileDialog::set_current_dir(const String& p_dir)
{
	if (p_dir.is_relative_path()) {
		dir_access->change_dir(OS::get_resource_dir());
	}
	_change_dir(p_dir);

	_push_history();
}

void FileDialog::set_current_file(const String& p_file)
{
	if (filename_edit->get_text() == p_file) {
		return;
	}
	filename_edit->set_text(p_file);
	update_dir();
	invalidate();
	_focus_file_text();
}

void FileDialog::set_current_path(const String& p_path)
{
	if (!p_path.size()) {
		return;
	}

	String path = OS::expand_path(p_path);

	int pos = MAX(path.rfind_char('/'), path.rfind_char('\\'));
	if (pos == -1) {
		set_current_file(path);
	}
	else {
		String path_dir = path.substr(0, pos);
		String path_file = path.substr(pos + 1);
		set_current_dir(path_dir);
		set_current_file(path_file);
	}
}

void FileDialog::set_root_subfolder(const String& p_root)
{
	root_subfolder = p_root;
	ERR_FAIL_COND_MSG(
		!dir_access->dir_exists(p_root), "root_subfolder must be an existing sub-directory.");

	local_history.clear();
	local_history_pos = -1;

	dir_access->change_dir(root_subfolder);
	if (root_subfolder.is_empty()) {
		root_prefix = "";
	}
	else {
		root_prefix = dir_access->get_current_dir();
	}
	invalidate();
	_update_drives();
	update_dir();
}

String FileDialog::get_root_subfolder() const { return root_subfolder; }

void FileDialog::set_mode_overrides_title(bool p_override) { mode_overrides_title = p_override; }

bool FileDialog::is_mode_overriding_title() const { return mode_overrides_title; }

FileDialog::FileMode FileDialog::get_file_mode() const { return mode; }

void FileDialog::set_file_mode(FileMode p_mode) {}

FileDialog::DisplayMode FileDialog::get_display_mode() const { return display_mode; }

void FileDialog::set_favorite_list(const PackedStringArray& p_favorites)
{
	ERR_FAIL_COND_MSG(Thread::get_caller_id() != Thread::get_main_id(),
		"Setting favorite list can only be done on the main thread.");

	global_favorites.clear();
	global_favorites.reserve(p_favorites.size());
	for (const String& fav : p_favorites) {
		if (fav.ends_with("/")) {
			global_favorites.push_back(fav);
		}
		else {
			global_favorites.push_back(fav + "/");
		}
	}
}

PackedStringArray FileDialog::get_favorite_list()
{
	PackedStringArray ret;
	ERR_FAIL_COND_V_MSG(Thread::get_caller_id() != Thread::get_main_id(), ret,
		"Getting favorite list can only be done on the main thread.");

	ret.resize(global_favorites.size());

	String* fav_write = ret.ptrw();
	int i = 0;
	for (const String& fav : global_favorites) {
		fav_write[i] = fav;
		i++;
	}
	return ret;
}

void FileDialog::set_recent_list(const PackedStringArray& p_recents)
{
	ERR_FAIL_COND_MSG(Thread::get_caller_id() != Thread::get_main_id(),
		"Setting recent list can only be done on the main thread.");

	global_recents.clear();
	global_recents.reserve(p_recents.size());
	for (const String& recent : p_recents) {
		if (recent.ends_with("/")) {
			global_recents.push_back(recent);
		}
		else {
			global_recents.push_back(recent + "/");
		}
	}
}

PackedStringArray FileDialog::get_recent_list()
{
	PackedStringArray ret;
	ERR_FAIL_COND_V_MSG(Thread::get_caller_id() != Thread::get_main_id(), ret,
		"Getting recent list can only be done on the main thread.");

	ret.resize(global_recents.size());

	String* recent_write = ret.ptrw();
	int i = 0;
	for (const String& recent : global_recents) {
		recent_write[i] = recent;
		i++;
	}
	return ret;
}

bool FileDialog::is_customization_flag_enabled(Customization p_flag) const
{
	ERR_FAIL_INDEX_V(p_flag, CUSTOMIZATION_MAX, false);
	return customization_flags[p_flag];
}

void FileDialog::set_access(Access p_access)
{
	ERR_FAIL_INDEX(p_access, 3);
	if (access == p_access) {
		return;
	}
	access = p_access;
	root_prefix = "";
	root_subfolder = "";

	switch (p_access) {
	case ACCESS_FILESYSTEM: {
		dir_access = DirAccess::create(DirAccess::ACCESS_FILESYSTEM);
#ifdef ANDROID_ENABLED
		set_current_dir(OS::get_system_dir(OS::SYSTEM_DIR_DESKTOP));
#endif
	} break;
	case ACCESS_RESOURCES: {
		dir_access = DirAccess::create(DirAccess::ACCESS_RESOURCES);
	} break;
	case ACCESS_USERDATA: {
		dir_access = DirAccess::create(DirAccess::ACCESS_USERDATA);
	} break;
	}
	_update_drives();
	invalidate();
	update_filters();
	update_dir();
	_update_favorite_list();
	_update_recent_list();
}

void FileDialog::_invalidate()
{
	if (!is_invalidating) {
		return;
	}

	update_file_list();

	if (ensure_visible_after_invalidating) {
		file_list->ensure_current_is_visible();
		ensure_visible_after_invalidating = false;
	}
	is_invalidating = false;
}

FileDialog::Access FileDialog::get_access() const { return access; }

void FileDialog::_make_dir_confirm()
{
	Error err = dir_access->make_dir(new_dir_name->get_text().strip_edges());
	if (err == OK) {
		_dir_contents_changed();
		_change_dir(new_dir_name->get_text().strip_edges());
		update_filters();
		_push_history();
	}
	new_dir_name->set_text(""); // reset label
}

void FileDialog::_change_dir(const String& p_new_dir)
{
	if (access == ACCESS_RESOURCES && p_new_dir.begins_with("user://")) {
		ERR_FAIL_MSG("Can't change to userdata folder when using ACCESS_RESOURCES.");
	}
	else if (access == ACCESS_USERDATA && p_new_dir.begins_with("res://")) {
		ERR_FAIL_MSG("Can't change to resources folder when using ACCESS_USERDATA.");
	}

	if (root_prefix.is_empty()) {
		dir_access->change_dir(p_new_dir);
	}
	else {
		String old_dir = dir_access->get_current_dir();
		dir_access->change_dir(p_new_dir);
		if (!dir_access->get_current_dir().begins_with(root_prefix)) {
			dir_access->change_dir(old_dir);
			return;
		}
	}

	invalidate();
	update_dir();
}

void FileDialog::_favorite_pressed()
{
	String directory = get_current_dir();
	if (!directory.ends_with("/")) {
		directory += "/";
	}

	bool found = false;
	for (const String& name : global_favorites) {
		if (!_path_matches_access(name)) {
			continue;
		}

		if (name == directory) {
			found = true;
			break;
		}
	}

	if (found) {
		global_favorites.erase(directory);
	}
	else {
		global_favorites.push_back(directory);
	}
	favorites_changed = true;
	_update_favorite_list();
}

void FileDialog::_save_to_recent()
{
	String directory = get_current_dir();
	if (!directory.ends_with("/")) {
		directory += "/";
	}

	int count = 0;
	for (uint32_t i = 0; i < global_recents.size(); i++) {
		const String& dir = global_recents[i];
		if (!_path_matches_access(dir)) {
			continue;
		}

		if (dir == directory || count > MAX_RECENTS) {
			global_recents.remove_at(i);
			i--;
		}
		else {
			count++;
		}
	}
	global_recents.insert(0, directory);
	recents_changed = true;

	_update_recent_list();
}

bool FileDialog::_path_matches_access(const String& p_path) const
{
	bool is_res = p_path.begins_with("res://");
	bool is_user = p_path.begins_with("user://");
	if (access == ACCESS_RESOURCES) {
		return is_res;
	}
	else if (access == ACCESS_USERDATA) {
		return is_user;
	}
	return !is_res && !is_user;
}

String FileDialog::get_option_name(int p_option) const
{
	ERR_FAIL_INDEX_V(p_option, options.size(), String());
	return options[p_option].first;
}

Vector<String> FileDialog::get_option_values(int p_option) const
{
	ERR_FAIL_INDEX_V(p_option, options.size(), Vector<String>());
	return options[p_option].second.first;
}

int FileDialog::get_option_default(int p_option) const
{
	ERR_FAIL_INDEX_V(p_option, options.size(), -1);
	return options[p_option].second.second;
}

void FileDialog::set_option_name(int p_option, const String& p_name)
{
	if (p_option < 0) {
		p_option += get_option_count();
	}
	ERR_FAIL_INDEX(p_option, options.size());
	options.write[p_option].first = p_name;
	options_dirty = true;
	if (is_visible()) {
		_update_option_controls();
	}
}

void FileDialog::set_option_values(int p_option, const Vector<String>& p_values)
{
	if (p_option < 0) {
		p_option += get_option_count();
	}
	ERR_FAIL_INDEX(p_option, options.size());
	options.write[p_option].second.first = p_values;
	if (p_values.is_empty()) {
		options.write[p_option].second.second = CLAMP(options[p_option].second.second, 0, 1);
	}
	else {
		options.write[p_option].second.second =
			CLAMP(options[p_option].second.second, 0, options[p_option].second.first.size() - 1);
	}
	options_dirty = true;
	if (is_visible()) {
		_update_option_controls();
	}
}

void FileDialog::set_option_default(int p_option, int p_index)
{
	if (p_option < 0) {
		p_option += get_option_count();
	}
	ERR_FAIL_INDEX(p_option, options.size());
	if (options[p_option].second.first.is_empty()) {
		options.write[p_option].second.second = CLAMP(p_index, 0, 1);
	}
	else {
		options.write[p_option].second.second =
			CLAMP(p_index, 0, options[p_option].second.first.size() - 1);
	}
	options_dirty = true;
	if (is_visible()) {
		_update_option_controls();
	}
}

void FileDialog::add_option(const String& p_name, const Vector<String>& p_values, int p_index)
{
	Option opt;
	opt.first = p_name;
	opt.second.first = p_values;
	if (opt.second.first.is_empty()) {
		opt.second.second = CLAMP(p_index, 0, 1);
	}
	else {
		opt.second.second = CLAMP(p_index, 0, opt.second.first.size() - 1);
	}
	options.push_back(opt);
	options_dirty = true;
	if (is_visible()) {
		_update_option_controls();
	}
}

int FileDialog::get_option_count() const { return options.size(); }

bool FileDialog::get_show_filename_filter() const { return show_filename_filter; }

bool FileDialog::is_showing_hidden_files() const { return show_hidden_files; }

void FileDialog::set_default_show_hidden_files(bool p_show) { default_show_hidden_files = p_show; }

void FileDialog::set_default_display_mode(DisplayMode p_mode) { default_display_mode = p_mode; }

void FileDialog::set_use_native_dialog(bool p_native)
{
	use_native_dialog = p_native;

#ifdef TOOLS_ENABLED
	if (is_part_of_edited_scene()) {
		return;
	}
#endif

	// Replace the built-in dialog with the native one if it's currently visible.
	if (is_inside_tree() && is_visible() && _should_use_native_popup()) {
		Window::set_visible(false);
		_native_popup();
	}
}

bool FileDialog::get_use_native_dialog() const { return use_native_dialog; }

FileDialog::FileDialog()
{
	for (int i = 0; i < CUSTOMIZATION_MAX; i++) {
		customization_flags[i] = true;
	}
	dlg_chrome_init_controls(chrome, this);
}

FileDialog::~FileDialog()
{
	if (unregister_func) {
		unregister_func(this);
	}
}

void FileDialog::invalidate() {}

void FileDialog::_update_option_controls() {}

void FileDialog::update_filters() {}

void FileDialog::update_dir() {}

void FileDialog::_push_history() {}

void FileDialog::_native_popup() {}

void FileDialog::_update_recent_list() {}

void FileDialog::update_file_list() {}

void FileDialog::_update_favorite_list() {}

void FileDialog::_update_drives(bool) {}

void FileDialog::_popup_menu(Vector2 const&, int) {}

void FileDialog::set_filename_filter(String const&) {}

String FileDialog::_get_item_path(int) const { return String(); }

void FileDialog::_file_list_selected(int) {}

void FileDialog::deselect_all() {}

void FileDialog::_item_menu_id_pressed(int p_id) {}

// --- file_dialog.compat.inc ---

#ifndef DISABLE_DEPRECATED

void FileDialog::_add_filter_bind_compat_111439(const String& p_filter, const String& p_description)
{
	add_filter(p_filter, p_description, "");
}

void FileDialog::_bind_compatibility_methods() {}

#endif // DISABLE_DEPRECATED

// --- popup.cpp ---

void PopupTracker::configure_window(Window* p_window)
{
	p_window->set_wrap_controls(true);
	p_window->set_visible(false);
	p_window->set_transient(true);
	p_window->set_flag(Window::FLAG_BORDERLESS, true);
	p_window->set_flag(Window::FLAG_RESIZE_DISABLED, true);
	p_window->set_flag(Window::FLAG_MINIMIZE_DISABLED, true);
	p_window->set_flag(Window::FLAG_MAXIMIZE_DISABLED, true);
	p_window->set_flag(Window::FLAG_POPUP, true);
	p_window->set_flag(Window::FLAG_POPUP_WM_HINT, true);
}

void PopupTracker::initialize_visible_parents(State& r_state, Window* p_window)
{
	if (p_window->is_embedded()) {
		r_state.first.clear();

		Window* parent_window = p_window;
		while (parent_window) {
			parent_window = parent_window->get_parent_visible_window();
			if (parent_window) {
				r_state.first.push_back(parent_window);
			}
		}
	}
}

void PopupTracker::deinitialize_visible_parents(State& r_state, Window* p_window)
{
	(void)p_window;
	r_state.first.clear();
}

void PopupTracker::post_popup(State& r_state)
{
	r_state.second.first = true;
}

bool PopupTracker::handle_cancel_input(State& r_state, const Window* p_window, const InputEvent& p_event)
{
	if (p_window->get_flag(Window::FLAG_POPUP) &&
		p_event.is_action_pressed(SNAME("ui_cancel"), false, true)) {
		r_state.second.second = HIDE_REASON_CANCELED;
		return true;
	}
	return false;
}

bool PopupTracker::handle_parent_focused(State& r_state, const Window* p_window)
{
	if (r_state.second.first && p_window->get_flag(Window::FLAG_POPUP)) {
		if (r_state.second.second == HIDE_REASON_NONE) {
			r_state.second.second = HIDE_REASON_UNFOCUSED;
		}
		return true;
	}
	return false;
}

void PopupTracker::close_pressed(State& r_state, Window* p_window)
{
	r_state.second.first = false;
	deinitialize_visible_parents(r_state, p_window);
	p_window->hide();
}

Rect2i PopupTracker::adjust_popup_rect(const Window* p_window)
{
	ERR_FAIL_COND_V(!p_window->is_inside_tree(), Rect2());
	Rect2i parent_rect = p_window->get_usable_parent_rect();

	if (parent_rect == Rect2i()) {
		return Rect2i();
	}

	Rect2i current(p_window->get_position(), p_window->get_size());

	if (!p_window->is_embedded() &&
		DisplayServer::has_feature(DisplayServerEnums::FEATURE_SELF_FITTING_WINDOWS)) {
		// We're fine as is, the Display Server will take care of that for us.
		return current;
	}

	if (current.position.x + current.size.x > parent_rect.position.x + parent_rect.size.x) {
		current.position.x = parent_rect.position.x + parent_rect.size.x - current.size.x;
	}

	if (current.position.x < parent_rect.position.x) {
		current.position.x = parent_rect.position.x;
	}

	if (current.position.y + current.size.y > parent_rect.position.y + parent_rect.size.y) {
		current.position.y = parent_rect.position.y + parent_rect.size.y - current.size.y;
	}

	if (current.position.y < parent_rect.position.y) {
		current.position.y = parent_rect.position.y;
	}

	if (current.size.y > parent_rect.size.y) {
		current.size.y = parent_rect.size.y;
	}

	if (current.size.x > parent_rect.size.x) {
		current.size.x = parent_rect.size.x;
	}

	// Early out if max size not set.
	Size2i popup_max_size = p_window->get_max_size();
	if (popup_max_size <= Size2()) {
		return current;
	}

	if (current.size.x > popup_max_size.x) {
		current.size.x = popup_max_size.x;
	}

	if (current.size.y > popup_max_size.y) {
		current.size.y = popup_max_size.y;
	}

	return current;
}

void Popup::set_panel_enabled(bool p_enabled)
{
	if (is_panel == p_enabled) {
		return;
	}
	is_panel = p_enabled;
	if (is_panel) {
		if (!panel) {
			panel = memnew(Panel);
			panel->set_anchors_and_offsets_preset(Control::PRESET_FULL_RECT);
			add_child(panel, false, INTERNAL_MODE_FRONT);
		}
	}
	else if (panel) {
		remove_child(panel);
		memdelete(panel);
		panel = nullptr;
	}
}

void Popup::_input_from_window(const InputEvent& p_event)
{
	if (is_panel) {
		if (close_on_accept && p_event.is_action_pressed(SNAME("ui_accept"), false, true)) {
			_close_pressed();
		}
		if (p_event.is_valid()) {
			if (!get_flag(FLAG_POPUP)) {
				return;
			}

			// Hide it if the shadows have been clicked.
			if (panel && p_event.type == InputEventType::MOUSE_BUTTON && p_event.is_pressed() &&
				p_event.mouse_button.button_index == MouseButton::LEFT) {
				Rect2 panel_area = panel->get_global_rect();
				float win_scale = get_content_scale_factor();
				panel_area.position *= win_scale;
				panel_area.size *= win_scale;
				if (!panel_area.has_point(p_event.mouse_button.position)) {
					_close_pressed();
				}
			}
		}
		else {
			WARN_PRINT_ONCE("Popup has received an invalid InputEvent. Consider filtering out "
							"invalid events.");
		}
	}

	if (PopupTracker::handle_cancel_input(tracker, this, p_event)) {
		_close_pressed();
	}
	Window::_input_from_window(p_event);
}

void Popup::_parent_focused()
{
	if (PopupTracker::handle_parent_focused(tracker, this)) {
		_close_pressed();
	}
}

void Popup::_post_popup()
{
	Window::_post_popup();
	PopupTracker::post_popup(tracker);
}

Rect2i Popup::_popup_adjust_rect() const
{
	Rect2i current = PopupTracker::adjust_popup_rect(this);
	if (!is_panel || !panel || current == Rect2i()) {
		return current;
	}

	pre_popup_rect = current;

	_update_shadow_offsets();
	_update_child_rects();

	if (is_layout_rtl()) {
		current.position -= Vector2(-panel->get_offset(SIDE_RIGHT), panel->get_offset(SIDE_TOP)) *
							get_content_scale_factor();
	}
	else {
		current.position -= Vector2(panel->get_offset(SIDE_LEFT), panel->get_offset(SIDE_TOP)) *
							get_content_scale_factor();
	}
	current.size += Vector2(panel->get_offset(SIDE_LEFT) - panel->get_offset(SIDE_RIGHT),
						panel->get_offset(SIDE_TOP) - panel->get_offset(SIDE_BOTTOM)) *
					get_content_scale_factor();

	return current;
}

void Popup::_update_shadow_offsets() const
{
	if (!panel) {
		return;
	}

	if (!DisplayServer::is_window_transparency_available() && !is_embedded()) {
		panel->set_offsets_preset(Control::PRESET_FULL_RECT, Control::PRESET_MODE_MINSIZE, 0);
		return;
	}

	const Ref<StyleBox> sb = tc_panel_style;
	if (sb.is_null() || sb->get_style_type() != StyleBox::STYLE_FLAT) {
		panel->set_offsets_preset(Control::PRESET_FULL_RECT, Control::PRESET_MODE_MINSIZE, 0);
		return;
	}

	const int shadow_size = sb->get_shadow_size();
	if (shadow_size == 0) {
		panel->set_offsets_preset(Control::PRESET_FULL_RECT, Control::PRESET_MODE_MINSIZE, 0);
		return;
	}

	// Offset the background panel so it leaves space inside the window for the shadows to be drawn.
	const Point2 shadow_offset = sb->get_shadow_offset();
	if (is_layout_rtl()) {
		panel->set_offset(SIDE_LEFT, MAX(0, shadow_size + shadow_offset.x));
		panel->set_offset(SIDE_RIGHT, MIN(0, -shadow_size + shadow_offset.x));
	}
	else {
		panel->set_offset(SIDE_LEFT, MAX(0, shadow_size - shadow_offset.x));
		panel->set_offset(SIDE_RIGHT, MIN(0, -shadow_size - shadow_offset.x));
	}
	panel->set_offset(SIDE_TOP, MAX(0, shadow_size - shadow_offset.y));
	panel->set_offset(SIDE_BOTTOM, MIN(0, -shadow_size - shadow_offset.y));
}

void Popup::_notification(int p_what)
{
	switch (p_what) {
	case NOTIFICATION_VISIBILITY_CHANGED: {
		if (is_visible()) {
			tracker.second.second = HIDE_REASON_NONE;
			PopupTracker::initialize_visible_parents(tracker, this);
		}
		else {
			PopupTracker::deinitialize_visible_parents(tracker, this);
			tracker.second.first = false;
		}

		if (is_panel && panel) {
			if (!is_visible()) {
				// Remove the extra space used by the shadows, so they can be ignored when the popup
				// is hidden.
				panel->set_offsets_preset(
					Control::PRESET_FULL_RECT, Control::PRESET_MODE_MINSIZE, 0);
				_update_child_rects();

				if (pre_popup_rect != Rect2i()) {
					set_position(pre_popup_rect.position);
					set_size(pre_popup_rect.size);

					pre_popup_rect = Rect2i();
				}
			}
			else if (pre_popup_rect == Rect2i()) {
				// The popup was made visible directly (without `popup_*()`), so just update the
				// offsets without touching the rect.
				_update_shadow_offsets();
				_update_child_rects();
			}
		}
	} break;

	case NOTIFICATION_THEME_CHANGED: {
		if (is_panel && panel) {
			panel->add_theme_style_override(SceneString(panel), tc_panel_style.ptr());

			if (is_visible()) {
				_update_shadow_offsets();
			}

			_update_child_rects();
		}
	} break;

	case Control::NOTIFICATION_TRANSLATION_CHANGED:
	case Control::NOTIFICATION_LAYOUT_DIRECTION_CHANGED: {
		if (is_panel && panel && is_visible()) {
			_update_shadow_offsets();
		}
	} break;

	case NOTIFICATION_WM_SIZE_CHANGED: {
		if (is_panel && panel) {
			_update_child_rects();

			if (is_visible()) {
				const Vector2i offsets =
					Vector2i(panel->get_offset(SIDE_LEFT) - panel->get_offset(SIDE_RIGHT),
						panel->get_offset(SIDE_TOP) - panel->get_offset(SIDE_BOTTOM));
				// Check if the size actually changed.
				if (pre_popup_rect.size + offsets != get_size()) {
					// Play safe, and stick with the new size.
					pre_popup_rect = Rect2i();
				}
			}
		}
	} break;

	case NOTIFICATION_EXIT_TREE: {
		PopupTracker::deinitialize_visible_parents(tracker, this);
	} break;
	}
}

void Popup::_update_child_rects() const {}

void Popup::_close_pressed()
{
	PopupTracker::close_pressed(tracker, this);
}

Size2 Popup::_get_contents_minimum_size() const { return Size2(); }

#ifdef TOOLS_ENABLED
PackedStringArray Popup::get_configuration_warnings() const
{
	PackedStringArray warnings = Window::get_configuration_warnings();

	if (is_panel && !DisplayServer::is_window_transparency_available() &&
		!GLOBAL_GET_CACHED(bool, "display/window/subwindows/embed_subwindows")) {
		Ref<StyleBox> sb = tc_panel_style;
		if (sb.is_valid() && sb->get_style_type() == StyleBox::STYLE_FLAT &&
			(sb->get_shadow_size() > 0 || sb->get_corner_radius(CORNER_TOP_LEFT) > 0 ||
				sb->get_corner_radius(CORNER_TOP_RIGHT) > 0 ||
				sb->get_corner_radius(CORNER_BOTTOM_LEFT) > 0 ||
				sb->get_corner_radius(CORNER_BOTTOM_RIGHT) > 0)) {
			warnings.push_back(RTR(
				"The current theme style has shadows and/or rounded corners for popups, but those "
				"won't display correctly if \"display/window/per_pixel_transparency/allowed\" "
				"isn't enabled in the Project Settings, nor if it isn't supported."));
		}
	}

	return warnings;
}
#endif

Popup::Popup(bool p_panel)
{
	PopupTracker::configure_window(this);
	if (p_panel) {
		set_panel_enabled(true);
	}
}

Popup::~Popup() {}

// --- popup_menu.cpp ---

HashMap<NativeMenu::SystemMenus, PopupMenu*> PopupMenu::system_menus;

bool PopupMenu::_set_item_accelerator(int p_index, const InputEvent& p_ie)
{
	if (p_ie.type != InputEventType::KEY) {
		return false;
	}
	if (p_ie.key.physical_keycode == Key::NONE && p_ie.key.keycode == Key::NONE &&
		p_ie.key.key_label != Key::NONE) {
		NativeMenu::set_item_accelerator(global_menu, p_index, p_ie.get_key_label_with_modifiers());
		return true;
	}
	else if (p_ie.key.keycode != Key::NONE) {
		NativeMenu::set_item_accelerator(global_menu, p_index, p_ie.get_keycode_with_modifiers());
		return true;
	}
	else if (p_ie.key.physical_keycode != Key::NONE) {
		NativeMenu::set_item_accelerator(global_menu, p_index,
			DisplayServer::keyboard_get_keycode_from_physical(
				p_ie.get_physical_keycode_with_modifiers()));
		return true;
	}
	return false;
}

void PopupMenu::_set_item_checkable_type(int p_index, int p_checkable_type) {}

int PopupMenu::_get_item_checkable_type(int p_index) const
{
	ERR_FAIL_INDEX_V(p_index, items.size(), Item::CHECKABLE_TYPE_NONE);
	return items[p_index].checkable_type;
}

void PopupMenu::unbind_global_menu()
{
	if (global_menu.is_null()) {
		return;
	}

	if (global_menu == system_menu && system_menus[system_menu_id] == this) {
		system_menus.erase(system_menu_id);
	}

	for (int i = 0; i < items.size(); i++) {
		Item& item = items.write[i];
		if (item.submenu) {
			item.submenu->unbind_global_menu();
			item.submenu_bound = false;
		}
	}
	if (system_menu != global_menu) {
		NativeMenu::free_menu(global_menu);
	}
	else {
		NativeMenu::clear(global_menu);
	}

	system_menu = RID();
	global_menu = RID();
}

bool PopupMenu::is_system_menu() const
{
	return (global_menu == system_menu) && (system_menu_id != NativeMenu::INVALID_MENU_ID);
}

void PopupMenu::add_icon_item(
	const Ref<Texture2D>& p_icon, const String& p_label, int p_id, Key p_accel)
{
}

void PopupMenu::add_item(const String& p_label, int p_id, Key p_accel) {}

void PopupMenu::set_system_menu(NativeMenu::SystemMenus p_system_menu_id)
{
	if (is_inside_tree() && system_menu_id != NativeMenu::INVALID_MENU_ID) {
		unbind_global_menu();
	}
	system_menu_id = p_system_menu_id;
}

void PopupMenu::add_shortcut(
	const Ref<Shortcut>& p_shortcut, int p_id, bool p_global, bool p_allow_echo)
{
}

NativeMenu::SystemMenus PopupMenu::get_system_menu() const { return system_menu_id; }

String PopupMenu::_get_accel_text(const Item& p_item) const
{
	if (p_item.shortcut.is_valid()) {
		return p_item.shortcut->get_as_text();
	}
	else if (p_item.accel != Key::NONE) {
		return keycode_get_string(p_item.accel);
	}
	return String();
}

Size2 PopupMenu::_get_item_icon_size(int p_idx) const
{
	const PopupMenu::Item& item = items[p_idx];
	Size2 icon_size = item.get_icon_size();

	int max_width = 0;
	if (tc_icon_max_width > 0) {
		max_width = tc_icon_max_width;
	}
	if (item.icon_max_width > 0 && (max_width == 0 || item.icon_max_width < max_width)) {
		max_width = item.icon_max_width;
	}

	if (max_width > 0 && icon_size.width > max_width) {
		icon_size.height = icon_size.height * max_width / icon_size.width;
		icon_size.width = max_width;
	}

	return icon_size;
}

Size2 PopupMenu::_get_contents_minimum_size() const
{
	Size2 minsize = tc_panel_style->get_minimum_size();
	minsize.width += scroll_container->get_v_scroll_bar()->get_size().width;
	// Take shadows into account.
	minsize.width += panel->get_offset(SIDE_LEFT) - panel->get_offset(SIDE_RIGHT);
	minsize.height += panel->get_offset(SIDE_TOP) - panel->get_offset(SIDE_BOTTOM);

	real_t body_max_w = 0.0; // Indentation, text, and submenu arrow.
	real_t icon_max_w = 0.0;
	real_t accel_max_w = 0.0;
	bool has_check_gutter = false;
	bool gutter_compact = tc_gutter_compact;

	for (int i = 0; i < items.size(); i++) {
		_shape_item(i);

		icon_max_w = MAX(_get_item_icon_size(i).width, icon_max_w);

		if (items[i].checkable_type && !items[i].separator) {
			has_check_gutter = true;
			if (items[i].icon.is_valid()) {
				gutter_compact = false;
			}
		}

		if (items[i].accel != Key::NONE ||
			(items[i].shortcut.is_valid() && items[i].shortcut->has_valid_event())) {
			real_t accel_w = tc_h_separation * 2 + items[i].accel_text_buf->get_size().x;
			accel_max_w = MAX(accel_w, accel_max_w);
		}

		real_t body_w = items[i].indent * tc_indent + items[i].text_buf->get_size().x;
		if (items[i].submenu) {
			body_w += tc_submenu->get_width();
		}
		body_max_w = MAX(body_max_w, body_w);

		minsize.height += _get_item_height(i) + tc_v_separation;
	}

	body_max_w =
		tc_item_start_padding + body_max_w + accel_max_w + tc_item_end_padding;

	const int check_w =
		MAX(tc_checked->get_width(), tc_radio_checked->get_width());
	if (gutter_compact) {
		body_max_w += MAX(icon_max_w, check_w) + tc_h_separation;
	}
	else {
		if (icon_max_w > 0) {
			body_max_w += icon_max_w + tc_h_separation;
		}
		if (has_check_gutter) {
			body_max_w += check_w + tc_h_separation;
		}
	}

	if (search_bar->is_visible()) {
		Size2 sb_min_size = search_bar->get_minimum_size();
		minsize.width += MAX(body_max_w, sb_min_size.width);
		minsize.height += sb_min_size.height + tc_search_bar_separation;
	}
	else {
		minsize.width += body_max_w;
	}

	if (is_inside_tree()) {
		int height_limit = get_usable_parent_rect().size.height;
		if (minsize.height > height_limit) {
			minsize.height = height_limit;
		}
	}

	minsize.height = Math::ceil(minsize.height); // Ensures enough height at fractional content
												 // scales to prevent the v_scroll_bar from showing.
	return minsize;
}

int PopupMenu::_get_item_height(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, items.size(), 0);

	Size2 icon_size = _get_item_icon_size(p_idx);
	int icon_height = icon_size.height;
	if (items[p_idx].checkable_type && !items[p_idx].separator) {
		icon_height = MAX(icon_height,
			MAX(tc_checked->get_height(), tc_radio_checked->get_height()));
	}

	int text_height = items[p_idx].text_buf->get_size().height;
	if (text_height == 0 && !items[p_idx].separator) {
		text_height = tc_font->get_height(tc_font_size);
	}

	int separator_height = 0;
	if (items[p_idx].separator) {
		separator_height = MAX(tc_separator_style->get_minimum_size().height,
			MAX(tc_labeled_separator_left->get_minimum_size().height,
				tc_labeled_separator_right->get_minimum_size().height));
	}

	return MAX(separator_height, MAX(text_height, icon_height));
}

int PopupMenu::_get_items_total_height() const
{
	// Get total height of all items by taking max of icon height and font height
	int items_total_height = 0;
	for (int i = 0; i < items.size(); i++) {
		if (!items[i].visible) {
			continue;
		}
		items_total_height += _get_item_height(i) + tc_v_separation;
	}

	return items_total_height;
}

int PopupMenu::_get_mouse_over(const Point2& p_over) const { return -1; }

void PopupMenu::_submenu_timeout()
{
	if (mouse_over == submenu_over) {
		_activate_submenu(mouse_over);
	}
}

void PopupMenu::_input_from_window(const InputEvent& p_event)
{
	if (p_event.is_valid()) {
		_input_from_window_internal(p_event);
	}
	else {
		WARN_PRINT_ONCE(
			"PopupMenu has received an invalid InputEvent. Consider filtering out invalid events.");
	}
	if (PopupTracker::handle_cancel_input(tracker, this, p_event)) {
		_close_pressed();
	}
	Window::_input_from_window(p_event);
}

bool PopupMenu::_is_mouse_moving_toward_submenu(const Vector2& p_relative, bool p_is_submenu_left,
	const Vector2& p_mouse_position, const Vector<Point2>& p_active_submenu_target_line) const
{
	Vector2 top_target = (p_active_submenu_target_line[0] - p_mouse_position)
							 .rotated(p_is_submenu_left ? -Math::PI * 0.5 : Math::PI * 0.5);
	Vector2 bottom_target = (p_active_submenu_target_line[1] - p_mouse_position)
								.rotated(p_is_submenu_left ? Math::PI * 0.5 : -Math::PI * 0.5);
	// The top_target vector is perpendicular to the vector between the mouse position and the top
	// point of the submenu target line. The dot product is > 0 if the relative vector is +/- 90
	// degrees of the top_vector. The bottom_target vector is perpendicular to the vector between
	// the mouse position and the bottom point of the submenu target line, but pointing in the
	// opposite direction of the top_target vector. Thus, the intersection of top and bottom test
	// semicircles is the area in which the relative vector is deemed to be moving toward the
	// submenu. Without normalization, the comparison is correct by testing only the sign, but would
	// not work against a range of +/- 1.
	return bottom_target.dot(p_relative) > 0 && top_target.dot(p_relative) > 0;
}

void PopupMenu::_draw_items() {}

void PopupMenu::_update_search_bar_visibility()
{
	if (search_bar) {
		if (search_bar_enabled) {
			int item_count = 0;
			for (const Item& item : items) {
				if (!item.separator) {
					item_count++;
				}
			}
			search_bar->set_visible(item_count >= search_bar_min_item_count);
		}
		else {
			search_bar->hide();
		}
	}
}

void PopupMenu::_filter_items(const String& p_query)
{
	for (PopupMenu::Item& item : items) {
		if (item.submenu) {
			item.submenu->_filter_items(p_query);
		}
	}

	for (PopupMenu::Item& item : items) {
		item.visible = true;
	}

	if (p_query.is_empty()) {
		return;
	}

	PackedStringArray search_candidates;
	search_candidates.reserve(items.size());

	Vector<int> search_candidate_to_item;
	search_candidate_to_item.reserve(items.size());

	for (int i = 0; i < items.size(); i++) {
		Item& item = items.write[i];
		item.visible = false;

		if (item.submenu) {
			for (const PopupMenu::Item& submenu_item : item.submenu->items) {
				if (submenu_item.visible) {
					item.visible = true;
					break;
				}
			}
		}

		if (!item.separator) {
			search_candidates.append(item.text);
			search_candidate_to_item.append(i);
		}
	}

	FuzzySearch fuzzy;
	fuzzy.set_max_results(search_candidates.size());
	fuzzy.set_max_misses(search_bar_fuzzy_search_max_misses);
	fuzzy.set_use_exact_tokens(!search_bar_fuzzy_search_enabled);

	for (const Ref<FuzzySearchMatch>& result : fuzzy.search_all(p_query, search_candidates)) {
		PopupMenu::Item& item = items.write[search_candidate_to_item[result->get_original_index()]];
		item.visible = true;
		if (item.submenu) {
			for (PopupMenu::Item& submenu_item : item.submenu->items) {
				submenu_item.visible = true;
			}
		}
	}
}

void PopupMenu::_close_pressed()
{
	if (this_submenu_index != -1 &&
		active_submenu_index != -1) { // Close secondary submenus on first submenu close.
		ERR_FAIL_INDEX_MSG(active_submenu_index, items.size(),
			vformat(
				"Invalid active_submenu_index index %d in _close_pressed.", active_submenu_index));
		items[active_submenu_index].submenu->_close_pressed();
	}
	PopupTracker::close_pressed(tracker, this);
}

void PopupMenu::_update_shadow_offsets() const
{
	if (!DisplayServer::is_window_transparency_available() && !is_embedded()) {
		panel->set_offsets_preset(Control::PRESET_FULL_RECT, Control::PRESET_MODE_MINSIZE, 0);
		return;
	}

	Ref<StyleBox> sb = tc_panel_style;
	if (sb.is_null() || sb->get_style_type() != StyleBox::STYLE_FLAT) {
		panel->set_offsets_preset(Control::PRESET_FULL_RECT, Control::PRESET_MODE_MINSIZE, 0);
		return;
	}

	const int shadow_size = sb->get_shadow_size();
	if (shadow_size == 0) {
		panel->set_offsets_preset(Control::PRESET_FULL_RECT, Control::PRESET_MODE_MINSIZE, 0);
		return;
	}

	// Offset the background panel so it leaves space inside the window for the shadows to be drawn.
	const Point2 shadow_offset = sb->get_shadow_offset();
	if (is_layout_rtl()) {
		panel->set_offset(SIDE_LEFT, MAX(0, shadow_size + shadow_offset.x));
		panel->set_offset(SIDE_RIGHT, MIN(0, -shadow_size + shadow_offset.x));
	}
	else {
		panel->set_offset(SIDE_LEFT, MAX(0, shadow_size - shadow_offset.x));
		panel->set_offset(SIDE_RIGHT, MIN(0, -shadow_size - shadow_offset.x));
	}
	panel->set_offset(SIDE_TOP, MAX(0, shadow_size - shadow_offset.y));
	panel->set_offset(SIDE_BOTTOM, MIN(0, -shadow_size - shadow_offset.y));
}

Rect2i PopupMenu::_popup_adjust_rect() const
{
	Rect2i current = PopupTracker::adjust_popup_rect(this);
	if (current == Rect2i()) {
		return current;
	}

	pre_popup_rect = current;

	_update_shadow_offsets();

	if (is_layout_rtl()) {
		current.position -= Vector2(-panel->get_offset(SIDE_RIGHT), panel->get_offset(SIDE_TOP)) *
							get_content_scale_factor();
	}
	else {
		current.position -= Vector2(panel->get_offset(SIDE_LEFT), panel->get_offset(SIDE_TOP)) *
							get_content_scale_factor();
	}
	current.size += Vector2(panel->get_offset(SIDE_LEFT) - panel->get_offset(SIDE_RIGHT),
						panel->get_offset(SIDE_TOP) - panel->get_offset(SIDE_BOTTOM)) *
					get_content_scale_factor();

	return current;
}

RID PopupMenu::get_focused_accessibility_element() const
{
	if (mouse_over == -1) {
		return get_accessibility_element();
	}
	else {
		const Item& item = items[mouse_over];
		return item.accessibility_item_element;
	}
}

#define ITEM_SETUP_WITH_ACCEL(p_label, p_id, p_accel)                                              \
	item.text = p_label;                                                                           \
	item.xl_text = atr(p_label);                                                                   \
	item.id = p_id == -1 ? items.size() : p_id;                                                    \
	item.accel = p_accel;

#define ITEM_SETUP_WITH_SHORTCUT(p_shortcut, p_id, p_global, p_allow_echo)                         \
	ERR_FAIL_COND_MSG(p_shortcut.is_null(), "Cannot add item with invalid Shortcut.");             \
	_ref_shortcut(p_shortcut);                                                                     \
	item.text = p_shortcut->get_name();                                                            \
	item.xl_text = atr(item.text);                                                                 \
	item.id = p_id == -1 ? items.size() : p_id;                                                    \
	item.shortcut = p_shortcut;                                                                    \
	item.shortcut_is_global = p_global;                                                            \
	item.allow_echo = p_allow_echo;

#undef ITEM_SETUP_WITH_ACCEL
#undef ITEM_SETUP_WITH_SHORTCUT

void PopupMenu::_close_suspended_timeout()
{
	if (submenu_over != -1 && is_embedded()) {
		ERR_FAIL_INDEX_MSG(submenu_over, items.size(),
			vformat("Invalid submenu index %d in _close_suspended_timeout.", submenu_over));
		if (items[submenu_over].submenu->is_visible()) {
			items[submenu_over].submenu->_close_or_suspend();
		}
	}
	if (active_submenu_index != -1 && items[active_submenu_index].submenu->is_visible()) {
		// Closes the submenu if the mouse is moved off the parent item toward the submenu,
		// but comes to a stop before reaching the submenu and the timeout is reached.
		items[active_submenu_index].submenu->_close_pressed();
	}
}

void PopupMenu::set_item_checked(int p_idx, bool p_checked) {}

void PopupMenu::set_item_disabled(int p_idx, bool p_disabled) {}

String PopupMenu::get_item_text(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, items.size(), "");
	return items[p_idx].text;
}

String PopupMenu::get_item_xl_text(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, items.size(), "");
	return items[p_idx].xl_text;
}

Control::TextDirection PopupMenu::get_item_text_direction(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, items.size(), Control::TEXT_DIRECTION_INHERITED);
	return items[p_idx].text_direction;
}

String PopupMenu::get_item_language(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, items.size(), "");
	return items[p_idx].language;
}

Node::AutoTranslateMode PopupMenu::get_item_auto_translate_mode(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, items.size(), AUTO_TRANSLATE_MODE_INHERIT);
	return items[p_idx].auto_translate_mode;
}

int PopupMenu::get_item_idx_from_text(const String& text) const
{
	for (int idx = 0; idx < items.size(); idx++) {
		if (items[idx].text == text) {
			return idx;
		}
	}

	return -1;
}

Ref<Texture2D> PopupMenu::get_item_icon(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, items.size(), Ref<Texture2D>());
	return items[p_idx].icon;
}

int PopupMenu::get_item_icon_max_width(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, items.size(), 0);
	return items[p_idx].icon_max_width;
}

Color PopupMenu::get_item_icon_modulate(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, items.size(), Color());
	return items[p_idx].icon_modulate;
}

Key PopupMenu::get_item_accelerator(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, items.size(), Key::NONE);
	return items[p_idx].accel;
}

bool PopupMenu::is_item_disabled(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, items.size(), false);
	return items[p_idx].disabled;
}

bool PopupMenu::is_item_checked(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, items.size(), false);
	return items[p_idx].checked;
}

bool PopupMenu::is_item_indeterminate(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, items.size(), false);
	return items[p_idx].indeterminate;
}

int PopupMenu::get_item_id(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, items.size(), 0);
	return items[p_idx].id;
}

int PopupMenu::get_item_index(int p_id) const
{
	for (int i = 0; i < items.size(); i++) {
		if (items[i].id == p_id) {
			return i;
		}
	}

	return -1;
}

String PopupMenu::get_item_submenu(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, items.size(), "");
	return items[p_idx].submenu_name;
}

PopupMenu* PopupMenu::get_item_submenu_node(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, items.size(), nullptr);
	return items[p_idx].submenu;
}

String PopupMenu::get_item_tooltip(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, items.size(), "");
	return items[p_idx].tooltip;
}

Ref<Shortcut> PopupMenu::get_item_shortcut(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, items.size(), Ref<Shortcut>());
	return items[p_idx].shortcut;
}

int PopupMenu::get_item_indent(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, items.size(), 0);
	return items[p_idx].indent;
}

int PopupMenu::get_item_max_states(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, items.size(), -1);
	return items[p_idx].max_states;
}

int PopupMenu::get_item_state(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, items.size(), -1);
	return items[p_idx].state;
}

bool PopupMenu::is_item_separator(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, items.size(), false);
	return items[p_idx].separator;
}

bool PopupMenu::is_item_checkable(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, items.size(), false);
	return items[p_idx].checkable_type;
}

bool PopupMenu::is_item_radio_checkable(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, items.size(), false);
	return items[p_idx].checkable_type == Item::CHECKABLE_TYPE_RADIO_BUTTON;
}

bool PopupMenu::is_item_shortcut_global(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, items.size(), false);
	return items[p_idx].shortcut_is_global;
}

bool PopupMenu::is_item_shortcut_disabled(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, items.size(), false);
	return items[p_idx].shortcut_is_disabled;
}

int PopupMenu::get_focused_item() const { return mouse_over; }

int PopupMenu::get_item_count() const { return items.size(); }

void PopupMenu::scroll_to_item(int p_idx)
{
	ERR_FAIL_INDEX(p_idx, items.size());

	// Calculate the position of the item relative to the visible area.
	int item_y = items[p_idx]._ofs_cache;
	int visible_height = scroll_container->get_size().height;
	int relative_y = item_y - scroll_container->get_v_scroll();

	// If item is not fully visible, adjust scroll.
	if (relative_y < 0) {
		scroll_container->set_v_scroll(item_y);
	}
	else if (relative_y + items[p_idx]._height_cache > visible_height) {
		scroll_container->set_v_scroll(item_y + items[p_idx]._height_cache - visible_height);
	}
}

void PopupMenu::set_prefer_native_menu(bool p_enabled)
{
	if (prefer_native != p_enabled) {
		prefer_native = p_enabled;
		unbind_global_menu();
	}
}

bool PopupMenu::is_prefer_native_menu() const { return prefer_native; }

bool PopupMenu::is_native_menu() const
{
#ifdef TOOLS_ENABLED
	if (is_part_of_edited_scene()) {
		return false;
	}
#endif

	return global_menu.is_valid();
}

void PopupMenu::add_separator(const String& p_text, int p_id) {}

bool PopupMenu::activate_item_by_event(const InputEvent& p_event, bool p_for_global_only)
{
	ERR_FAIL_COND_V(p_event.is_null(), false);
	Key code = Key::NONE;

	if (p_event.type == InputEventType::KEY) {
		code = p_event.key.keycode;
		if (code == Key::NONE) {
			code = (Key)p_event.key.unicode;
		}
		if (p_event.is_ctrl_pressed()) {
			code |= KeyModifierMask::CTRL;
		}
		if (p_event.is_alt_pressed()) {
			code |= KeyModifierMask::ALT;
		}
		if (p_event.is_meta_pressed()) {
			code |= KeyModifierMask::META;
		}
		if (p_event.is_shift_pressed()) {
			code |= KeyModifierMask::SHIFT;
		}
	}

	for (int i = 0; i < items.size(); i++) {
		if (is_item_disabled(i) || items[i].shortcut_is_disabled ||
			(!items[i].allow_echo && p_event.is_echo())) {
			continue;
		}

		if (items[i].shortcut.is_valid() && items[i].shortcut->matches_event(p_event) &&
			(items[i].shortcut_is_global || !p_for_global_only)) {
			return true;
		}

		if (code != Key::NONE && items[i].accel == code) {
			return true;
		}

		if (items[i].submenu) {
			if (items[i].submenu->activate_item_by_event(p_event, p_for_global_only)) {
				return true;
			}
		}
	}
	return false;
}

// Hide on item selection determines whether or not the popup will close after item selection
void PopupMenu::set_hide_on_item_selection(bool p_enabled) { hide_on_item_selection = p_enabled; }

bool PopupMenu::is_hide_on_item_selection() const { return hide_on_item_selection; }

void PopupMenu::set_hide_on_checkable_item_selection(bool p_enabled)
{
	hide_on_checkable_item_selection = p_enabled;
}

bool PopupMenu::is_hide_on_checkable_item_selection() const
{
	return hide_on_checkable_item_selection;
}

void PopupMenu::set_hide_on_multistate_item_selection(bool p_enabled)
{
	hide_on_multistate_item_selection = p_enabled;
}

bool PopupMenu::is_hide_on_multistate_item_selection() const
{
	return hide_on_multistate_item_selection;
}

float PopupMenu::get_submenu_popup_delay() const { return submenu_timer->get_wait_time(); }

void PopupMenu::set_allow_search(bool p_allow) { allow_search = p_allow; }

bool PopupMenu::get_allow_search() const { return allow_search; }

bool PopupMenu::is_search_bar_enabled() const { return search_bar_enabled; }

int PopupMenu::get_search_bar_min_item_count() const { return search_bar_min_item_count; }

void PopupMenu::set_search_bar_fuzzy_search_enabled(bool p_enabled)
{
	search_bar_fuzzy_search_enabled = p_enabled;
}

bool PopupMenu::is_search_bar_fuzzy_search_enabled() const
{
	return search_bar_fuzzy_search_enabled;
}

void PopupMenu::set_search_bar_fuzzy_search_max_misses(int p_max_misses)
{
	ERR_FAIL_COND(p_max_misses < 0);
	search_bar_fuzzy_search_max_misses = p_max_misses;
}

int PopupMenu::get_search_bar_fuzzy_search_max_misses() const
{
	return search_bar_fuzzy_search_max_misses;
}

void PopupMenu::clear(bool p_free_submenus) {}

#ifdef TOOLS_ENABLED
PackedStringArray PopupMenu::get_configuration_warnings() const
{
	PackedStringArray warnings = Window::get_configuration_warnings();

	if (!DisplayServer::is_window_transparency_available() &&
		!GLOBAL_GET_CACHED(bool, "display/window/subwindows/embed_subwindows")) {
		Ref<StyleBox> sb = tc_panel_style;
		if (sb.is_valid() && sb->get_style_type() == StyleBox::STYLE_FLAT &&
			(sb->get_shadow_size() > 0 || sb->get_corner_radius(CORNER_TOP_LEFT) > 0 ||
				sb->get_corner_radius(CORNER_TOP_RIGHT) > 0 ||
				sb->get_corner_radius(CORNER_BOTTOM_LEFT) > 0 ||
				sb->get_corner_radius(CORNER_BOTTOM_RIGHT) > 0)) {
			warnings.push_back(RTR(
				"The current theme style has shadows and/or rounded corners for popups, but those "
				"won't display correctly if \"display/window/per_pixel_transparency/allowed\" "
				"isn't enabled in the Project Settings, nor if it isn't supported."));
		}
	}

	return warnings;
}
#endif

void PopupMenu::add_autohide_area(const Rect2& p_area) { autohide_areas.push_back(p_area); }

void PopupMenu::clear_autohide_areas() { autohide_areas.clear(); }

void PopupMenu::_native_popup(const Rect2i& p_rect)
{
	Point2i popup_pos = p_rect.position;
	if (is_embedded()) {
		popup_pos = get_embedder()->get_screen_transform().xform(
			popup_pos); // Note: for embedded windows "screen transform" is transform relative to
						// embedder not the actual screen.
		DisplayServerEnums::WindowID wid = get_window_id();
		if (wid == DisplayServerEnums::INVALID_WINDOW_ID) {
			wid = DisplayServerEnums::MAIN_WINDOW_ID;
		}
		popup_pos += DisplayServer::window_get_position(wid);
	}
	float win_scale = get_parent_visible_window()->get_content_scale_factor();
	NativeMenu::set_minimum_width(global_menu, p_rect.size.x * win_scale);
	NativeMenu::popup(global_menu, popup_pos);
}

void PopupMenu::_popup_base(const Rect2i& p_bounds)
{
	bool native = global_menu.is_valid();
#ifdef TOOLS_ENABLED
	if (is_part_of_edited_scene()) {
		native = false;
	}
#endif

	if (native) {
		_native_popup(p_bounds != Rect2i() ? p_bounds : Rect2i(get_position(), Size2i()));
	}
	else {
		if (is_inside_tree()) {
			set_flag(FLAG_POPUP, true);
			set_flag(FLAG_NO_FOCUS, !is_embedded());
		}

		moved = Vector2();
		popup_time_msec = OS::get_ticks_msec();

		Window::_popup_base(p_bounds);
	}
}

void PopupMenu::set_shrink_height(bool p_shrink) { shrink_height = p_shrink; }

bool PopupMenu::get_shrink_height() const { return shrink_height; }

void PopupMenu::set_shrink_width(bool p_shrink) { shrink_width = p_shrink; }

bool PopupMenu::get_shrink_width() const { return shrink_width; }


void PopupMenu::set_item_icon(int p_idx, const Ref<Texture2D>& p_icon) {}

PopupMenu::PopupMenu()
{
	PopupTracker::configure_window(this);
}

PopupMenu::~PopupMenu() { unbind_global_menu(); }

void PopupMenu::_notification(int p_what)
{
	switch (p_what) {
	case NOTIFICATION_VISIBILITY_CHANGED: {
		if (is_visible()) {
			tracker.second.second = HIDE_REASON_NONE;
			PopupTracker::initialize_visible_parents(tracker, this);
		}
		else {
			PopupTracker::deinitialize_visible_parents(tracker, this);
			tracker.second.first = false;
		}
	} break;
	case NOTIFICATION_EXIT_TREE: {
		PopupTracker::deinitialize_visible_parents(tracker, this);
	} break;
	}
}

void PopupMenu::_post_popup()
{
	Window::_post_popup();
	PopupTracker::post_popup(tracker);
}

void PopupMenu::_shape_item(int) const {}

void PopupMenu::_input_from_window_internal(const InputEvent&) {}

void PopupMenu::_close_or_suspend() {}

void PopupMenu::_activate_submenu(int, bool) {}

void PopupMenu::set_visible(bool p_visible) { Window::set_visible(p_visible); }

void PopupMenu::remove_child_notify(Node* p_child) {}

void PopupMenu::_pre_popup(const Size2i& p_size) {}

void PopupMenu::_parent_focused()
{
	if (PopupTracker::handle_parent_focused(tracker, this)) {
		_close_pressed();
	}
}

String PopupMenu::_get_accessibility_name() const { return String(); }

void PopupMenu::add_child_notify(Node* p_child) {}

// --- popup_menu.compat.inc ---

#ifndef DISABLE_DEPRECATED

void PopupMenu::_add_shortcut_bind_compat_36493(
	const Ref<Shortcut>& p_shortcut, int p_id, bool p_global)
{
}

void PopupMenu::_add_icon_shortcut_bind_compat_36493(
	const Ref<Texture2D>& p_icon, const Ref<Shortcut>& p_shortcut, int p_id, bool p_global)
{
}

void PopupMenu::_clear_bind_compat_79965() {}

void PopupMenu::_set_system_menu_root_bind_compat_87452(const String& p_special)
{
	if (p_special == "_dock") {
		set_system_menu(NativeMenu::DOCK_MENU_ID);
	}
	else if (p_special == "_apple") {
		set_system_menu(NativeMenu::APPLICATION_MENU_ID);
	}
	else if (p_special == "_window") {
		set_system_menu(NativeMenu::WINDOW_MENU_ID);
	}
	else if (p_special == "_help") {
		set_system_menu(NativeMenu::HELP_MENU_ID);
	}
}

String PopupMenu::_get_system_menu_root_bind_compat_87452() const
{
	switch (get_system_menu()) {
	case NativeMenu::APPLICATION_MENU_ID:
		return "_apple";
	case NativeMenu::WINDOW_MENU_ID:
		return "_window";
	case NativeMenu::HELP_MENU_ID:
		return "_help";
	case NativeMenu::DOCK_MENU_ID:
		return "_dock";
	default:
		return "";
	}
}

void PopupMenu::_bind_compatibility_methods() {}

#endif // DISABLE_DEPRECATED

#include "servers/display/display_server.h"
#include "servers/display/display_server.h"
#include "servers/display/display_server.h"
#include "servers/display/display_server.h"
#include "servers/display/display_server.h"
#include "servers/display/display_server.h"
#include <thirdparty/misc/ok_color_shader.h>
#include "servers/display/display_server.h"
#include "servers/display/display_server.h"

#ifdef MACOS_ENABLED
#endif

static inline bool is_color_overbright(const Color& color)
{
	return (color.r > 1.0) || (color.g > 1.0) || (color.b > 1.0);
}

void ColorPicker::_update_theme_item_cache()
{
	Control::_update_theme_item_cache();

	tc_base_scale = get_theme_default_base_scale();
}

void ColorPicker::set_focus_on_picker_shape() {}

void ColorPicker::set_old_color(const Color& p_color) { old_color = p_color; }

void ColorPicker::set_display_old_color(bool p_enabled) { display_old_color = p_enabled; }

bool ColorPicker::is_displaying_old_color() const { return display_old_color; }

bool ColorPicker::is_editing_alpha() const { return edit_alpha; }

bool ColorPicker::is_editing_intensity() const { return edit_intensity; }

void ColorPicker::_slider_drag_started() { currently_dragging = true; }


Slider* ColorPicker::get_slider(int p_idx)
{
	ERR_FAIL_INDEX_V(p_idx, MODE_MAX, nullptr);
	return sliders[p_idx];
}

Vector<float> ColorPicker::get_active_slider_values()
{
	Vector<float> cur_values;
	for (int i = 0; i < current_slider_count; i++) {
		cur_values.push_back(sliders[i]->get_value());
	}
	cur_values.push_back(alpha_slider->get_value());
	return cur_values;
}

void ColorPicker::_copy_normalized_to_hsv_okhsl()
{
	if (!okhsl_cached) {
		ok_hsl_h = color_normalized.get_ok_hsl_h();
		ok_hsl_s = color_normalized.get_ok_hsl_s();
		ok_hsl_l = color_normalized.get_ok_hsl_l();
	}
	if (!hsv_cached) {
		h = color_normalized.get_h();
		s = color_normalized.get_s();
		v = color_normalized.get_v();
	}
	hsv_cached = false;
	okhsl_cached = false;
}

void ColorPicker::_copy_hsv_okhsl_to_normalized()
{
	color_normalized.set_hsv(h, s, v, color_normalized.a);
}

Color ColorPicker::_color_apply_intensity(const Color& col) const
{
	if (intensity == 0.0f) {
		return col;
	}
	Color linear_color = col.srgb_to_linear();
	Color result;
	float multiplier = Math::pow(2, intensity);
	for (int i = 0; i < 3; i++) {
		result[i] = linear_color[i] * multiplier;
	}
	result.a = col.a;
	return result.linear_to_srgb();
}

void ColorPicker::_normalized_apply_intensity_to_color()
{
	color = _color_apply_intensity(color_normalized);
}

void ColorPicker::_copy_color_to_normalized_and_intensity()
{
	Color linear_color = color.srgb_to_linear();
	float multiplier = MAX(1, MAX(MAX(linear_color.r, linear_color.g), linear_color.b));
	for (int i = 0; i < 3; i++) {
		color_normalized[i] = linear_color[i] / multiplier;
	}
	color_normalized.a = linear_color.a;
	color_normalized = color_normalized.linear_to_srgb();
	intensity = Math::log2(multiplier);
}

void ColorPicker::_reset_sliders_theme()
{
	Ref<StyleBox> style_box_flat(memnew(StyleBox(StyleBox::STYLE_FLAT)));
	style_box_flat->set_content_margin(SIDE_TOP, 16 * tc_base_scale);
	style_box_flat->set_bg_color(Color(0.2, 0.23, 0.31).lerp(Color(0, 0, 0, 1), 0.3).clamp());

	for (int i = 0; i < MODE_SLIDER_COUNT; i++) {
		sliders[i]->begin_bulk_theme_override();
		sliders[i]->add_theme_icon_override(SNAME("grabber"), tc_bar_arrow.ptr());
		sliders[i]->add_theme_icon_override(
			SNAME("grabber_highlight"), tc_bar_arrow.ptr());
		sliders[i]->add_theme_constant_override(
			SNAME("grabber_offset"), 8 * tc_base_scale);
		if (!colorize_sliders) {
			sliders[i]->add_theme_style_override(SNAME("slider"), style_box_flat.ptr());
		}
		sliders[i]->end_bulk_theme_override();
	}

	alpha_slider->begin_bulk_theme_override();
	alpha_slider->add_theme_icon_override(SNAME("grabber"), tc_bar_arrow.ptr());
	alpha_slider->add_theme_icon_override(SNAME("grabber_highlight"), tc_bar_arrow.ptr());
	alpha_slider->add_theme_constant_override(SNAME("grabber_offset"), 8 * tc_base_scale);
	if (!colorize_sliders) {
		alpha_slider->add_theme_style_override(SNAME("slider"), style_box_flat.ptr());
	}
	alpha_slider->end_bulk_theme_override();
}

void ColorPicker::_text_copy_pressed()
{
	DisplayServer::clipboard_set(c_text->get_text());
}

Color ColorPicker::get_pick_color() const { return color; }

Color ColorPicker::get_old_color() const { return old_color; }

ColorPicker::PickerShapeType ColorPicker::get_picker_shape() const { return current_shape; }

inline int ColorPicker::_get_preset_size()
{
	int sep = preset_container ? preset_container->layout_h_separation : 0;
	return (int(get_minimum_size().width) - (sep * (PRESET_COLUMN_COUNT - 1))) /
		   PRESET_COLUMN_COUNT;
}

void ColorPicker::_load_palette()
{
	List<String> extensions;
	ResourceLoader::get_recognized_extensions_for_type("ColorPalette", &extensions);

	file_dialog->set_title(ETR("Load Color Palette"));
	file_dialog->clear_filters();
	for (const String& K : extensions) {
		file_dialog->add_filter("*." + K);
	}

	file_dialog->set_file_mode(FileDialog::FILE_MODE_OPEN_FILE);
	file_dialog->set_current_file("");
	file_dialog->popup_centered_ratio();
}

Control* ColorPicker::get_slider_container() { return slider_gc; }

PackedColorArray ColorPicker::get_presets() const
{
	PackedColorArray arr;
	arr.resize(presets.size());
	int i = 0;
	for (List<Color>::ConstIterator itr = presets.begin(); itr != presets.end(); ++itr, ++i) {
		arr.set(i, *itr);
	}
	return arr;
}

PackedColorArray ColorPicker::get_recent_presets() const
{
	PackedColorArray arr;
	arr.resize(recent_presets.size());
	int i = 0;
	for (List<Color>::ConstIterator itr = recent_presets.begin(); itr != recent_presets.end();
		 ++itr, ++i) {
		arr.set(i, *itr);
	}
	return arr;
}

ColorPicker::ColorModeType ColorPicker::get_color_mode() const { return current_mode; }

void ColorPicker::set_colorize_sliders(bool p_colorize_sliders)
{
	if (colorize_sliders == p_colorize_sliders) {
		return;
	}

	colorize_sliders = p_colorize_sliders;

	if (colorize_sliders) {
		Ref<StyleBox> style_box_empty(memnew(StyleBox(StyleBox::STYLE_EMPTY)));

		for (int i = 0; i < MODE_SLIDER_COUNT; i++) {
			sliders[i]->add_theme_style_override("slider", style_box_empty.ptr());
		}

		alpha_slider->add_theme_style_override("slider", style_box_empty.ptr());
	}
	else {
		Ref<StyleBox> style_box_flat(memnew(StyleBox(StyleBox::STYLE_FLAT)));
		style_box_flat->set_content_margin(SIDE_TOP, 16 * tc_base_scale);
		style_box_flat->set_bg_color(Color(0.2, 0.23, 0.31).lerp(Color(0, 0, 0, 1), 0.3).clamp());

		for (int i = 0; i < MODE_SLIDER_COUNT; i++) {
			sliders[i]->add_theme_style_override("slider", style_box_flat.ptr());
		}

		alpha_slider->add_theme_style_override("slider", style_box_flat.ptr());
	}
}

bool ColorPicker::is_colorizing_sliders() const { return colorize_sliders; }

void ColorPicker::set_deferred_mode(bool p_enabled) { deferred_mode_enabled = p_enabled; }

bool ColorPicker::is_deferred_mode() const { return deferred_mode_enabled; }

void ColorPicker::_sample_draw()
{
	Rect2 rect_new;
	Rect2 rect_old;

	if (display_old_color) {
		rect_new = Rect2(Point2(sample->get_size().width * 0.5, 0),
			Size2(sample->get_size().width * 0.5, sample->get_size().height * 0.95));

		rect_old = Rect2(
			Point2(), Size2(sample->get_size().width * 0.5, sample->get_size().height * 0.95));

		if (old_color.a < 1.0) {
			sample->draw_texture_rect(tc_sample_bg.ptr(), rect_old, true);
		}

		sample->draw_rect(rect_old, old_color);

		if (!old_color.is_equal_approx(color)) {
			sample->draw_texture(tc_sample_revert.ptr(),
				rect_old.size * 0.5 - tc_sample_revert->get_size() * 0.5,
				Math::lerp(0.75f, old_color.get_luminance(), old_color.a) < 0.455
					? Color(1, 1, 1)
					: (Color(0.01, 0.01, 0.01)));

			sample->set_focus_mode(FOCUS_ALL);
		}
		else {
			sample->set_focus_mode(FOCUS_NONE);
		}

		if (is_color_overbright(color)) {
			sample->draw_texture(tc_overbright_indicator.ptr(), Point2());
		}
	}
	else {
		rect_new =
			Rect2(Point2(), Size2(sample->get_size().width, sample->get_size().height * 0.95));
	}

	if (color.a < 1.0) {
		sample->draw_texture_rect(tc_sample_bg.ptr(), rect_new, true);
	}

	sample->draw_rect(rect_new, color);

	if (display_old_color && !old_color.is_equal_approx(color) && sample->has_focus(true)) {
		RID ci = sample->get_canvas_item();
		tc_sample_focus->draw(ci, rect_old);
	}

	if (is_color_overbright(color)) {
		sample->draw_texture(
			tc_overbright_indicator.ptr(), Point2(sample->get_size().width * 0.5, 0));
	}
}

void ColorPicker::_slider_draw(int p_which) { (void)p_which; }

void ColorPicker::_alpha_slider_draw()
{
	if (!colorize_sliders) {
		return;
	}
	Vector<Vector2> pos;
	pos.resize(4);
	Vector<Color> col;
	col.resize(4);
	Size2 size = alpha_slider->get_size();
	Color left_color;
	Color right_color;
	const real_t margin = 16 * tc_base_scale;
	alpha_slider->draw_texture_rect(
		tc_sample_bg.ptr(), Rect2(Point2(0, 0), Size2(size.x, margin)), true);

	left_color = color_normalized;
	left_color.a = 0;
	right_color = color_normalized;
	right_color.a = 1;

	col.set(0, left_color);
	col.set(1, right_color);
	col.set(2, right_color);
	col.set(3, left_color);
	pos.set(0, Vector2(0, 0));
	pos.set(1, Vector2(size.x, 0));
	pos.set(2, Vector2(size.x, margin));
	pos.set(3, Vector2(0, margin));

	alpha_slider->draw_polygon(pos, col);
}

void ColorPicker::_line_edit_input(const InputEvent& p_event)
{
	if (p_event.type == InputEventType::MOUSE_BUTTON && !p_event.is_pressed() &&
		p_event.mouse_button.button_index == MouseButton::LEFT) {
		line_edit_mouse_release = true;
	}
}

void ColorPicker::_text_changed(const String&) { text_changed = true; }

void ColorPicker::_block_input_on_popup_show()
{
	if (!SceneTree::get_root()->is_embedding_subwindows()) {
		get_viewport()->set_disable_input(true);
	}
}

void ColorPicker::_enable_input_on_popup_hide()
{
	if (!SceneTree::get_root()->is_embedding_subwindows()) {
		get_viewport()->set_disable_input(false);
	}
}

bool ColorPicker::are_swatches_enabled() const { return can_add_swatches; }

bool ColorPicker::are_presets_visible() const { return presets_visible; }

bool ColorPicker::are_modes_visible() const { return color_modes_visible; }

bool ColorPicker::is_sampler_visible() const { return sampler_visible; }

bool ColorPicker::are_sliders_visible() const { return sliders_visible; }

bool ColorPicker::is_hex_visible() const { return hex_visible; }

void ColorPicker::_req_permission()
{
#ifdef MACOS_ENABLED
	OS::request_permission("macos.permission.RECORD_SCREEN");
#endif
}

ColorPicker::ColorPicker()
{
	layout_type = LAYOUT_BOX;
	layout_orientation = VERTICAL;
}

ColorPicker::~ColorPicker() {}

void ColorPickerButton::_notification(int p_what)
{
	switch (p_what) {
	case NOTIFICATION_ACCESSIBILITY_UPDATE: {
		RID ae = get_accessibility_element();
		ERR_FAIL_COND(ae.is_null());

		AccessibilityServer::update_set_role(
			ae, AccessibilityServerEnums::AccessibilityRole::ROLE_BUTTON);
		AccessibilityServer::update_set_popup_type(
			ae, AccessibilityServerEnums::AccessibilityPopupType::POPUP_DIALOG);
		AccessibilityServer::update_set_color_value(ae, color);
	} break;

	case NOTIFICATION_DRAW: {
		if (tc_normal_style.is_valid()) {
			const Rect2 r = Rect2(tc_normal_style->get_offset(),
				get_size() - tc_normal_style->get_minimum_size());
			if (tc_background_icon.is_valid()) {
				draw_texture_rect(tc_background_icon.ptr(), r, true);
			}
			draw_rect(r, color);

			if ((color.r > 1 || color.g > 1 || color.b > 1) &&
				tc_overbright_indicator.is_valid()) {
				draw_texture(tc_overbright_indicator.ptr(),
					tc_normal_style->get_offset());
			}
		}
	} break;

	case NOTIFICATION_WM_CLOSE_REQUEST: {
		if (popup) {
			popup->hide();
		}
	} break;

	case NOTIFICATION_VISIBILITY_CHANGED: {
		if (popup && !is_visible_in_tree()) {
			popup->hide();
		}
	} break;
	}
}

void ColorPickerButton::_update_picker()
{
	if (!popup) {
		popup = memnew(Popup(true));
		picker = memnew(ColorPicker);
		popup->add_child(picker);
		add_child(popup, false, INTERNAL_MODE_FRONT);
	}
}

Popup* ColorPickerButton::get_popup()
{
	_update_picker();
	return popup;
}

ColorPicker* ColorPickerButton::get_picker()
{
	_update_picker();
	return picker;
}

Color ColorPickerButton::get_pick_color() const { return color; }

bool ColorPickerButton::is_editing_alpha() const { return edit_alpha; }

bool ColorPickerButton::is_editing_intensity() const { return edit_intensity; }

ColorPickerButton::ColorPickerButton(const String& p_text)
{
	button = memnew(Button(p_text));
	button->set_anchors_and_offsets_preset(PRESET_FULL_RECT);
	add_child(button, false, INTERNAL_MODE_FRONT);
}

// --- color_rect.cpp ---

Color ColorRect::get_color() const { return color; }

void ColorRect::_notification(int p_what)
{
	switch (p_what) {
	case NOTIFICATION_ACCESSIBILITY_UPDATE: {
		RID ae = get_accessibility_element();
		ERR_FAIL_COND(ae.is_null());

		AccessibilityServer::update_set_color_value(ae, color);
	} break;

	case NOTIFICATION_DRAW: {
		drawing = true;
		printf(">>> ColorRect NOTIFICATION_DRAW running! size = (%f, %f)\n", get_size().x,
			get_size().y);
		draw_rect(Rect2(Point2(), get_size()), color);
		drawing = false;
	} break;
	}
}

void ColorRect::notification(int p_what) { _notification(p_what); }

void ColorRect::queue_redraw()
{
	if (!canvas_item.is_valid()) {
		return;
	}
	Renderer::canvas_item_clear(canvas_item);
	drawing = true;
	_notification(NOTIFICATION_DRAW);
	drawing = false;
}

void ColorRect::set_color(const Color& p_color)
{
	color = p_color;
	queue_redraw(); // Statically calls ColorRect::queue_redraw()
}

#include "servers/display/display_server.h"
#include "servers/display/display_server.h"
#include "servers/display/display_server.h"
#include <cfloat>
#include "servers/display/display_server.h"
#include "servers/display/display_server.h"

constexpr int MINIMAP_OFFSET = 12;
constexpr int MINIMAP_PADDING = 5;
constexpr int MIN_DRAG_DISTANCE_FOR_VALID_CONNECTION = 20;
constexpr int MAX_CONNECTION_LINE_CURVE_TESSELATION_STAGES = 5;
constexpr int GRID_MINOR_STEPS_PER_MAJOR_LINE = 10;
constexpr int GRID_MINOR_STEPS_PER_MAJOR_DOT = 5;
constexpr int GRID_MIN_SNAPPING_DISTANCE = 2;
constexpr int GRID_MAX_SNAPPING_DISTANCE = 100;


Control::CursorShape GraphEditMinimap::get_cursor_shape(const Point2& p_pos) const
{
	if (is_resizing || (p_pos.x < tc_resizer->get_width() &&
						   p_pos.y < tc_resizer->get_height())) {
		return CURSOR_FDIAGSIZE;
	}

	return Control::get_cursor_shape(p_pos);
}

void GraphEditMinimap::update_minimap()
{
	Vector2 graph_offset = _get_graph_offset();
	Vector2 graph_size = _get_graph_size();

	camera_position = ge->get_scroll_offset() - graph_offset;
	camera_size = ge->get_size();

	Vector2 render_size = _get_render_size();
	float target_ratio = render_size.width / render_size.height;
	float graph_ratio = graph_size.width / graph_size.height;

	graph_proportions = graph_size;
	graph_padding = Vector2(0, 0);
	if (graph_ratio > target_ratio) {
		graph_proportions.width = graph_size.width;
		graph_proportions.height = graph_size.width / target_ratio;
		graph_padding.y = Math::abs(graph_size.height - graph_proportions.y) / 2;
	}
	else {
		graph_proportions.width = graph_size.height * target_ratio;
		graph_proportions.height = graph_size.height;
		graph_padding.x = Math::abs(graph_size.width - graph_proportions.x) / 2;
	}

	// This centers minimap inside the minimap rectangle.
	minimap_offset = minimap_padding + _convert_from_graph_position(graph_padding);
}

Rect2 GraphEditMinimap::get_camera_rect()
{
	Vector2 camera_center =
		_convert_from_graph_position(camera_position + camera_size / 2) + minimap_offset;
	Vector2 camera_viewport = _convert_from_graph_position(camera_size);
	Vector2 camera_pos = (camera_center - camera_viewport / 2);
	return Rect2(camera_pos, camera_viewport);
}

Vector2 GraphEditMinimap::_get_render_size()
{
	if (!is_inside_tree()) {
		return Vector2(0, 0);
	}

	return get_size() - 2 * minimap_padding;
}

Vector2 GraphEditMinimap::_get_graph_offset() { return ge->min_scroll_offset; }

Vector2 GraphEditMinimap::_get_graph_size()
{
	Vector2 graph_size = ge->max_scroll_offset - ge->min_scroll_offset;

	if (graph_size.width == 0) {
		graph_size.width = 1;
	}
	if (graph_size.height == 0) {
		graph_size.height = 1;
	}

	return graph_size;
}

Vector2 GraphEditMinimap::_convert_from_graph_position(const Vector2& p_position)
{
	Vector2 map_position = Vector2(0, 0);
	Vector2 render_size = _get_render_size();

	map_position.x = p_position.x * render_size.width / graph_proportions.x;
	map_position.y = p_position.y * render_size.height / graph_proportions.y;

	return map_position;
}

Vector2 GraphEditMinimap::_convert_to_graph_position(const Vector2& p_position)
{
	Vector2 graph_position = Vector2(0, 0);
	Vector2 render_size = _get_render_size();

	graph_position.x = p_position.x * graph_proportions.x / render_size.width;
	graph_position.y = p_position.y * graph_proportions.y / render_size.height;

	return graph_position;
}

void GraphEditMinimap::_adjust_graph_scroll(const Vector2& p_offset)
{
	Vector2 graph_offset = _get_graph_offset();
	ge->set_scroll_offset(p_offset + graph_offset - camera_size / 2);
}

GraphEditMinimap::GraphEditMinimap(GraphEdit* p_edit)
{
	ge = p_edit;

	minimap_padding = Vector2(MINIMAP_PADDING, MINIMAP_PADDING);
	minimap_offset = minimap_padding + _convert_from_graph_position(graph_padding);
}

Ref<Shader> GraphEdit::default_connections_shader;

void GraphEdit::init_shaders()
{
	default_connections_shader.instantiate();
	default_connections_shader->set_code(R"(
// Connection lines shader.
shader_type canvas_item;
render_mode blend_mix;

uniform vec4 rim_color : source_color;
uniform int from_type;
uniform int to_type;
uniform float line_width;

void fragment(){
	float fake_aa_width = 1.5/line_width;
	float rim_width = 1.5/line_width;

	float dist = abs(UV.y - 0.5);
	float alpha = smoothstep(0.5, 0.5-fake_aa_width, dist);
	vec4 final_color = mix(rim_color, COLOR, smoothstep(0.5-rim_width, 0.5-fake_aa_width-rim_width, dist));
	COLOR = vec4(final_color.rgb, final_color.a*alpha);
}
)");
}

void GraphEdit::finish_shaders() { default_connections_shader.unref(); }

Control::CursorShape GraphEdit::get_cursor_shape(const Point2& p_pos) const
{
	if (moving_selection) {
		return CURSOR_MOVE;
	}

	return Control::get_cursor_shape(p_pos);
}

bool GraphEdit::is_node_connected(
	const String& p_from, int p_from_port, const String& p_to, int p_to_port)
{
	for (const Ref<Connection>& conn : connection_map[p_from]) {
		if (conn->from_node == p_from && conn->from_port == p_from_port && conn->to_node == p_to &&
			conn->to_port == p_to_port) {
			return true;
		}
	}

	return false;
}

const Vector<Ref<GraphEdit::Connection>>& GraphEdit::get_connections() const { return connections; }

int GraphEdit::get_connection_count(const String& p_node, int p_port)
{
	int count = 0;
	for (const Ref<Connection>& conn : connections) {
		if ((conn->from_node == p_node && conn->from_port == p_port) ||
			(conn->to_node == p_node && conn->to_port == p_port)) {
			count += 1;
		}
	}
	return count;
}

Vector2 GraphEdit::get_scroll_offset() const { return scroll_offset; }

void GraphEdit::_graph_element_visibility_changed(GraphNode* p_graph_element)
{
	if (p_graph_element->is_selected() && !p_graph_element->is_visible()) {
		p_graph_element->set_selected(false);
	}
}

void GraphEdit::_update_theme_item_cache()
{
	Control::_update_theme_item_cache();

	tc_base_scale = get_theme_default_base_scale();
}

bool GraphEdit::is_in_input_hotzone(GraphNode* p_graph_node, int p_port_idx,
	const Vector2& p_mouse_pos, const Vector2i& p_port_size)
{
	Vector2 pos =
		p_graph_node->get_input_port_position(p_port_idx) * zoom + p_graph_node->get_position();
	return is_in_port_hotzone(pos / zoom, p_mouse_pos, p_port_size, true);
}

bool GraphEdit::is_in_output_hotzone(GraphNode* p_graph_node, int p_port_idx,
	const Vector2& p_mouse_pos, const Vector2i& p_port_size)
{
	if (p_graph_node->is_resizable()) {
		Ref<Texture2D> resizer = p_graph_node->tc_resizer;
		Rect2 resizer_rect = Rect2(
			p_graph_node->get_position() / zoom + p_graph_node->get_size() - resizer->get_size(),
			resizer->get_size());
		if (resizer_rect.has_point(p_mouse_pos)) {
			return false;
		}
	}
	Vector2 pos =
		p_graph_node->get_output_port_position(p_port_idx) * zoom + p_graph_node->get_position();
	return is_in_port_hotzone(pos / zoom, p_mouse_pos, p_port_size, false);
}

PackedVector2Array GraphEdit::get_connection_line(const Vector2& p_from, const Vector2& p_to) const
{
	float x_diff = (p_to.x - p_from.x);
	float cp_offset = x_diff * lines_curvature;
	if (x_diff < 0) {
		cp_offset *= -1;
	}

	Curve2D curve;
	curve.add_point(p_from);
	curve.set_point_out(0, Vector2(cp_offset, 0));
	curve.add_point(p_to);
	curve.set_point_in(1, Vector2(-cp_offset, 0));

	if (lines_curvature > 0) {
		return curve.tessellate(MAX_CONNECTION_LINE_CURVE_TESSELATION_STAGES, 2.0);
	}
	else {
		return curve.tessellate(1);
	}
}

Ref<GraphEdit::Connection> GraphEdit::get_closest_connection_at_point(
	const Vector2& p_point, float p_max_distance) const
{
	Vector2 transformed_point = p_point + get_scroll_offset();

	Ref<GraphEdit::Connection> closest_connection;
	float closest_distance = p_max_distance;
	for (const Ref<Connection>& conn : connections) {
		if (conn->cache_aabb.distance_to(transformed_point) > p_max_distance) {
			continue;
		}

		Vector<Vector2> points =
			get_connection_line(conn->cache_from_pos * zoom, conn->cache_to_pos * zoom);
		for (int i = 0; i < points.size() - 1; i++) {
			const real_t distance =
				Geometry2D::get_distance_to_segment(transformed_point, points[i], points[i + 1]);
			if (distance <= lines_thickness * 0.5 + p_max_distance && distance < closest_distance) {
				closest_connection = conn;
				closest_distance = distance;
			}
		}
	}

	return closest_connection;
}

List<Ref<GraphEdit::Connection>> GraphEdit::get_connections_intersecting_with_rect(
	const Rect2& p_rect) const
{
	Rect2 transformed_rect = p_rect;
	transformed_rect.position += get_scroll_offset();

	List<Ref<Connection>> intersecting_connections;
	for (const Ref<Connection>& conn : connections) {
		if (!conn->cache_aabb.intersects(transformed_rect)) {
			continue;
		}

		Vector<Vector2> points =
			get_connection_line(conn->cache_from_pos * zoom, conn->cache_to_pos * zoom);
		for (int i = 0; i < points.size() - 1; i++) {
			if (Geometry2D::segment_intersects_rect(points[i], points[i + 1], transformed_rect)) {
				intersecting_connections.push_back(conn);
				break;
			}
		}
	}
	return intersecting_connections;
}

void GraphEdit::_draw_minimap_connection_line(const Vector2& p_from_graph_position,
	const Vector2& p_to_graph_position, const Color& p_from_color, const Color& p_to_color)
{
	Vector<Vector2> points = get_connection_line(p_from_graph_position, p_to_graph_position);
	ERR_FAIL_COND_MSG(points.size() < 2, "\"_get_connection_line()\" returned an invalid line.");
	// Convert to minimap points.
	for (Vector2& point : points) {
		point = minimap->_convert_from_graph_position(point) + minimap->minimap_offset;
	}

	// Setup polyline colors.
	LocalVector<Color> colors;
	colors.reserve(points.size());
	const Vector2& from = points[0];
	const Vector2& to = points[points.size() - 1];
	float length_inv = 1.0 / (from).distance_to(to);
	for (const Vector2& point : points) {
		float normalized_curve_position = from.distance_to(point) * length_inv;
		colors.push_back(p_from_color.lerp(p_to_color, normalized_curve_position));
	}

	minimap->draw_polyline_colors(points, Vector<Color>(colors), 0.5, lines_antialiased);
}

void GraphEdit::_top_layer_draw()
{
	if (!box_selecting) {
		return;
	}

	top_layer->draw_rect(box_selecting_rect, tc_selection_fill);
	top_layer->draw_rect(box_selecting_rect, tc_selection_stroke, false);
}

void GraphEdit::_draw_grid()
{
	Vector2 offset = get_scroll_offset() / zoom;
	Size2 size = get_size() / zoom;

	Point2i from_pos = (offset / float(snapping_distance)).floor();
	Point2i len = (size / float(snapping_distance)).floor() + Vector2(1, 1);

	switch (grid_pattern) {
	case GRID_PATTERN_LINES: {
		for (int i = from_pos.x; i < from_pos.x + len.x; i++) {
			Color color;

			if (Math::abs(i) % GRID_MINOR_STEPS_PER_MAJOR_LINE == 0) {
				color = tc_grid_major;
			}
			else {
				color = tc_grid_minor;
			}

			float base_offset = i * snapping_distance * zoom - offset.x * zoom;
			draw_line(Vector2(base_offset, 0), Vector2(base_offset, get_size().height), color);
		}

		for (int i = from_pos.y; i < from_pos.y + len.y; i++) {
			Color color;

			if (Math::abs(i) % GRID_MINOR_STEPS_PER_MAJOR_LINE == 0) {
				color = tc_grid_major;
			}
			else {
				color = tc_grid_minor;
			}

			float base_offset = i * snapping_distance * zoom - offset.y * zoom;
			draw_line(Vector2(0, base_offset), Vector2(get_size().width, base_offset), color);
		}
	} break;
	case GRID_PATTERN_DOTS: {
		Color transparent_grid_minor = tc_grid_minor;
		transparent_grid_minor.a *= CLAMP(1.0 * (zoom - 0.4), 0, 1);

		// Minor dots.
		if (transparent_grid_minor.a != 0) {
			for (int i = from_pos.x; i < from_pos.x + len.x; i++) {
				for (int j = from_pos.y; j < from_pos.y + len.y; j++) {
					if (Math::abs(i) % GRID_MINOR_STEPS_PER_MAJOR_DOT == 0 &&
						Math::abs(j) % GRID_MINOR_STEPS_PER_MAJOR_DOT == 0) {
						continue;
					}

					float base_offset_x = i * snapping_distance * zoom - offset.x * zoom;
					float base_offset_y = j * snapping_distance * zoom - offset.y * zoom;

					draw_rect(
						Rect2(base_offset_x - 1, base_offset_y - 1, 3, 3), transparent_grid_minor);
				}
			}
		}

		// Major dots.
		if (tc_grid_major.a != 0) {
			for (int i = from_pos.x - from_pos.x % GRID_MINOR_STEPS_PER_MAJOR_DOT;
				 i < from_pos.x + len.x; i += GRID_MINOR_STEPS_PER_MAJOR_DOT) {
				for (int j = from_pos.y - from_pos.y % GRID_MINOR_STEPS_PER_MAJOR_DOT;
					 j < from_pos.y + len.y; j += GRID_MINOR_STEPS_PER_MAJOR_DOT) {
					float base_offset_x = i * snapping_distance * zoom - offset.x * zoom;
					float base_offset_y = j * snapping_distance * zoom - offset.y * zoom;

					draw_rect(
						Rect2(base_offset_x - 1, base_offset_y - 1, 3, 3), tc_grid_major);
				}
			}
		}

	} break;
	}
}

void GraphEdit::_zoom_callback(float p_zoom_factor, Vector2 p_origin, const InputEvent& p_event)
{
	// We need to invalidate all connections since we don't know whether
	// the user is zooming/panning at the same time.
	_invalidate_connection_line_cache();

	set_zoom_custom(zoom * p_zoom_factor, p_origin);
}

void GraphEdit::set_panning_scheme(PanningScheme p_scheme)
{
	panning_scheme = p_scheme;
}

GraphEdit::PanningScheme GraphEdit::get_panning_scheme() const { return panning_scheme; }

void GraphEdit::set_zoom(float p_zoom) { set_zoom_custom(p_zoom, get_size() / 2); }

float GraphEdit::get_zoom() const { return zoom; }

void GraphEdit::set_zoom_step(float p_zoom_step)
{
	p_zoom_step = std::abs(p_zoom_step);
	ERR_FAIL_COND(!std::isfinite(p_zoom_step));
	if (zoom_step == p_zoom_step) {
		return;
	}

	zoom_step = p_zoom_step;
}

float GraphEdit::get_zoom_step() const { return zoom_step; }

void GraphEdit::set_zoom_min(float p_zoom_min)
{
	ERR_FAIL_COND_MSG(
		p_zoom_min > zoom_max, "Cannot set min zoom level greater than max zoom level.");

	if (zoom_min == p_zoom_min) {
		return;
	}

	zoom_min = p_zoom_min;
	set_zoom(zoom);
}

float GraphEdit::get_zoom_min() const { return zoom_min; }

void GraphEdit::set_zoom_max(float p_zoom_max)
{
	ERR_FAIL_COND_MSG(
		p_zoom_max < zoom_min, "Cannot set max zoom level lesser than min zoom level.");

	if (zoom_max == p_zoom_max) {
		return;
	}

	zoom_max = p_zoom_max;
	set_zoom(zoom);
}

float GraphEdit::get_zoom_max() const { return zoom_max; }

void GraphEdit::set_right_disconnects(bool p_enable) { right_disconnects = p_enable; }

bool GraphEdit::is_right_disconnects_enabled() const { return right_disconnects; }

void GraphEdit::add_valid_right_disconnect_type(int p_type)
{
	valid_right_disconnect_types.insert(p_type);
}

void GraphEdit::remove_valid_right_disconnect_type(int p_type)
{
	valid_right_disconnect_types.erase(p_type);
}

void GraphEdit::add_valid_left_disconnect_type(int p_type)
{
	valid_left_disconnect_types.insert(p_type);
}

void GraphEdit::remove_valid_left_disconnect_type(int p_type)
{
	valid_left_disconnect_types.erase(p_type);
}

void GraphEdit::_zoom_minus() { set_zoom(zoom / zoom_step); }

void GraphEdit::_zoom_reset() { set_zoom(1); }

void GraphEdit::_zoom_plus() { set_zoom(zoom * zoom_step); }

void GraphEdit::_update_zoom_label()
{
	int zoom_percent = static_cast<int>(Math::round(zoom * 100));
	String zoom_text = itos(zoom_percent) + "%";
	zoom_label->set_text(zoom_text);
}

void GraphEdit::_invalidate_connection_line_cache()
{
	for (Ref<Connection>& conn : connections) {
		conn->cache_dirty = true;
	}
}

float GraphEdit::_get_shader_line_width() { return lines_thickness * tc_base_scale + 4.0; }

void GraphEdit::add_valid_connection_type(int p_type, int p_with_type)
{
	valid_connection_types.insert(_conn_type_key(p_type, p_with_type));
}

void GraphEdit::remove_valid_connection_type(int p_type, int p_with_type)
{
	valid_connection_types.erase(_conn_type_key(p_type, p_with_type));
}

bool GraphEdit::is_valid_connection_type(int p_type, int p_with_type) const
{
	return valid_connection_types.has(_conn_type_key(p_type, p_with_type));
}

bool GraphEdit::is_snapping_enabled() const { return snapping_enabled; }

int GraphEdit::get_snapping_distance() const { return snapping_distance; }

bool GraphEdit::is_showing_grid() const { return show_grid; }

GraphEdit::GridPattern GraphEdit::get_grid_pattern() const { return grid_pattern; }

void GraphEdit::_snapping_toggled() { snapping_enabled = toggle_snapping_button->is_pressed(); }

Vector2 GraphEdit::get_minimap_size() const { return minimap->get_size(); }

float GraphEdit::get_minimap_opacity() const
{
	Color minimap_modulate = minimap->get_modulate();
	return minimap_modulate.a;
}

bool GraphEdit::is_minimap_enabled() const { return minimap_button->is_pressed(); }

bool GraphEdit::is_showing_menu() const { return show_menu; }

bool GraphEdit::is_showing_zoom_label() const { return show_zoom_label; }

bool GraphEdit::is_showing_zoom_buttons() const { return show_zoom_buttons; }

bool GraphEdit::is_showing_grid_buttons() const { return show_grid_buttons; }

bool GraphEdit::is_showing_minimap_button() const { return show_minimap_button; }

bool GraphEdit::is_showing_arrange_button() const { return show_arrange_button; }

float GraphEdit::get_connection_lines_curvature() const { return lines_curvature; }

float GraphEdit::get_connection_lines_thickness() const { return lines_thickness; }

bool GraphEdit::is_connection_lines_antialiased() const { return lines_antialiased; }

Control* GraphEdit::get_menu_hbox() { return menu_hbox; }

void GraphEdit::set_warped_panning(bool p_warped)
{
	warped_panning = p_warped;

	update_warped_panning();
}

void GraphEdit::update_warped_panning() {}

void GraphEdit::arrange_nodes() {}

bool GraphEdit::is_node_hover_valid(
	const String& p_from, int p_from_port, const String& p_to, int p_to_port)
{
	return true;
}

void GraphEdit::set_zoom_custom(float p_zoom, const Vector2& p_center) {}

bool GraphEdit::is_in_port_hotzone(Vector2 const&, Vector2 const&, Vector2i const&, bool) { return true; }

void GraphEdit::set_scroll_offset(Vector2 const&) {}

bool GraphEdit::_filter_input(Vector2 const&) { return false; }

Error GraphEdit::connect_node(String const&, int, String const&, int, bool) { return OK; }

void GraphEdit::add_child_notify(Node* p_child) {}

void GraphEdit::remove_child_notify(Node* p_child) {}

GraphNode* GraphEdit::get_element_frame(const String& p_attached_graph_element)
{
	if (!linked_parent_map.has(p_attached_graph_element)) {
		return nullptr;
	}
	Node* parent = get_node_or_null(NodePath(linked_parent_map[p_attached_graph_element]));
	GraphNode* frame = dynamic_cast<GraphNode*>(parent);
	return (frame && frame->is_frame()) ? frame : nullptr;
}

Vector<String> GraphEdit::get_attached_nodes_of_frame(const String& p_graph_frame) const
{
	Vector<String> attached_nodes;
	if (!frame_attached_nodes.has(p_graph_frame)) {
		return attached_nodes;
	}
	for (const String& elem : frame_attached_nodes[p_graph_frame]) {
		attached_nodes.push_back(elem);
	}
	return attached_nodes;
}

// --- graph_edit.compat.inc ---

#ifndef DISABLE_DEPRECATED

bool GraphEdit::_is_arrange_nodes_button_hidden_bind_compat_81582() const
{
	return !is_showing_arrange_button();
}

PackedVector2Array GraphEdit::_get_connection_line_bind_compat_86158(
	const Vector2& p_from, const Vector2& p_to)
{
	return get_connection_line(p_from, p_to);
}

Error GraphEdit::_connect_node_bind_compat_97449(
	const String& p_from, int p_from_port, const String& p_to, int p_to_port)
{
	return connect_node(p_from, p_from_port, p_to, p_to_port);
}

void GraphEdit::_bind_compatibility_methods() {}

#endif // DISABLE_DEPRECATED

// --- graph_node.cpp ---

void GraphNode::set_mode(Mode p_mode)
{
	if (mode == p_mode) {
		return;
	}
	mode = p_mode;

	if (mode == MODE_ELEMENT) {
		if (titlebar_hbox) {
			remove_child(titlebar_hbox);
			memdelete(titlebar_hbox);
			titlebar_hbox = nullptr;
			title_label = nullptr;
		}
		set_focus_mode(FOCUS_NONE);
	}
	else {
		if (!titlebar_hbox) {
			titlebar_hbox = Control::create_hbox();
			titlebar_hbox->set_h_size_flags(SIZE_EXPAND_FILL);
			titlebar_hbox->set_use_parent_material(true);
			add_child(titlebar_hbox, false, INTERNAL_MODE_FRONT);

			title_label = memnew(Label);
			title_label->set_h_size_flags(SIZE_EXPAND_FILL);
			titlebar_hbox->add_child(title_label);
		}
		if (title_label) {
			title_label->set_theme_type_variation(
				mode == MODE_FRAME ? "GraphFrameTitleLabel" : "GraphNodeTitleLabel");
			title_label->set_horizontal_alignment(
				mode == MODE_FRAME ? HORIZONTAL_ALIGNMENT_CENTER : HORIZONTAL_ALIGNMENT_LEFT);
			title_label->set_use_parent_material(mode == MODE_FRAME);
			title_label->set_text(title);
		}
		set_focus_mode(mode == MODE_NODE ? FOCUS_ACCESSIBILITY : FOCUS_NONE);
	}
	queue_redraw();
}

#ifdef TOOLS_ENABLED
void GraphNode::_edit_set_position(const Point2& p_position) {}
#endif

void GraphNode::set_position_offset(const Vector2& p_offset)
{
	if (position_offset == p_offset) {
		return;
	}
	position_offset = p_offset;
	queue_redraw();
}

void GraphNode::set_selected(bool p_selected)
{
	if (!is_selectable() && p_selected) {
		return;
	}
	if (selected == p_selected) {
		return;
	}
	selected = p_selected;
	queue_redraw();
}

void GraphNode::set_drag(bool p_drag)
{
	if (p_drag) {
		drag_from = get_position_offset();
	}
}

void GraphNode::set_resizable(bool p_enable)
{
	if (resizable == p_enable) {
		return;
	}
	resizable = p_enable;
	queue_redraw();
}

void GraphNode::set_selectable(bool p_selectable)
{
	if (!p_selectable) {
		set_selected(false);
	}
	selectable = p_selectable;
}

void GraphNode::set_title(const String& p_title)
{
	if (title == p_title) {
		return;
	}
	title = p_title;
	if (title_label) {
		title_label->set_text(title);
	}
	update_minimum_size();
}

Size2 GraphNode::get_titlebar_size() const
{
	if (!titlebar_hbox) {
		return Size2();
	}
	Size2 min_size = titlebar_hbox->get_bound_minimum_size();
	if (tc_titlebar.is_valid()) {
		min_size += tc_titlebar->get_minimum_size();
	}
	return min_size;
}

void GraphNode::set_autoshrink_enabled(bool p_enable)
{
	if (autoshrink_enabled == p_enable) {
		return;
	}
	autoshrink_enabled = p_enable;
	update_minimum_size();
	queue_redraw();
}

void GraphNode::set_autoshrink_margin(const int& p_margin)
{
	if (autoshrink_margin == p_margin) {
		return;
	}
	autoshrink_margin = p_margin;
	update_minimum_size();
	queue_redraw();
}

void GraphNode::set_tint_color_enabled(bool p_enable)
{
	if (tint_color_enabled == p_enable) {
		return;
	}
	tint_color_enabled = p_enable;
	queue_redraw();
}

void GraphNode::set_tint_color(const Color& p_tint_color)
{
	if (tint_color == p_tint_color) {
		return;
	}
	tint_color = p_tint_color;
	queue_redraw();
}

void GraphNode::_notification(int p_what)
{
	switch (p_what) {
	case NOTIFICATION_SORT_CHILDREN: {
		_resort();
	} break;

	case NOTIFICATION_DRAW: {
		if (mode == MODE_FRAME) {
			if (tc_panel.is_null() || tc_titlebar.is_null() || !titlebar_hbox) {
				break;
			}
			// Used for layout calculations.
			Ref<StyleBox> sb_panel = tc_panel;
			Ref<StyleBox> sb_titlebar = tc_titlebar;

			// Used for drawing.
			Ref<StyleBox> sb_to_draw_panel =
				(selected && tc_panel_selected.is_valid()) ? tc_panel_selected
																	: sb_panel;
			Ref<StyleBox> sb_to_draw_titlebar =
				(selected && tc_titlebar_selected.is_valid())
					? tc_titlebar_selected
					: sb_titlebar;

			Rect2 titlebar_rect(
				Point2(), titlebar_hbox->get_bound_minimum_size() + sb_titlebar->get_minimum_size());
			Size2 body_size = get_size();
			titlebar_rect.size.width = body_size.width;
			body_size.y -= titlebar_rect.size.height;
			Rect2 body_rect(Point2(0, titlebar_rect.size.height), body_size);

			// Draw body stylebox.
			draw_style_box(sb_to_draw_panel.ptr(), body_rect);

			// Draw title bar stylebox above.
			draw_style_box(sb_to_draw_titlebar.ptr(), titlebar_rect);

			// Only draw the resize handle if the frame is not auto-resizing.
			if (resizable && !autoshrink_enabled && tc_resizer.is_valid()) {
				Ref<Texture2D> resizer = tc_resizer;
				draw_texture(
					resizer.ptr(), get_size() - resizer->get_size(), tc_resizer_color);
			}
		}
	} break;
	}
}

void GraphNode::draw_port(int p_slot_index, Point2i p_pos, bool p_left, const Color& p_color)
{
	if (mode != MODE_NODE) {
		return;
	}
	Slot slot = slot_table.has(p_slot_index) ? slot_table[p_slot_index] : make_slot();
	Ref<Texture2D> port_icon = p_left ? std::get<3>(slot) : std::get<7>(slot);

	if (port_icon.is_null()) {
		port_icon = tc_port;
	}
	if (port_icon.is_null()) {
		return;
	}

	Point2 icon_offset = -port_icon->get_size() * 0.5;
	port_icon->draw(get_canvas_item(), p_pos + icon_offset, p_color);
}

void GraphNode::set_slot(int p_slot_index, bool p_enable_left, int p_type_left,
	const Color& p_color_left, bool p_enable_right, int p_type_right, const Color& p_color_right,
	const Ref<Texture2D>& p_custom_left, const Ref<Texture2D>& p_custom_right, bool p_draw_stylebox)
{
	ERR_FAIL_COND_MSG(
		p_slot_index < 0, vformat("Cannot set slot with index (%d) lesser than zero.", p_slot_index));

	if (!p_enable_left && p_type_left == 0 && p_color_left == Color(1, 1, 1, 1) &&
		!p_enable_right && p_type_right == 0 && p_color_right == Color(1, 1, 1, 1) &&
		p_custom_left.is_null() && p_custom_right.is_null()) {
		slot_table.erase(p_slot_index);
		return;
	}

	Slot s = make_slot();
	std::get<0>(s) = p_enable_left;
	std::get<1>(s) = p_type_left;
	std::get<2>(s) = p_color_left;
	std::get<3>(s) = p_custom_left;
	std::get<4>(s) = p_enable_right;
	std::get<5>(s) = p_type_right;
	std::get<6>(s) = p_color_right;
	std::get<7>(s) = p_custom_right;
	std::get<8>(s) = p_draw_stylebox;
	slot_table[p_slot_index] = s;
	port_pos_dirty = true;
	queue_redraw();
}

void GraphNode::clear_slot(int p_slot_index)
{
	slot_table.erase(p_slot_index);
	port_pos_dirty = true;
	queue_redraw();
}

void GraphNode::clear_all_slots()
{
	slot_table.clear();
	port_pos_dirty = true;
	queue_redraw();
}

bool GraphNode::is_slot_enabled_left(int p_slot_index) const
{
	if (!slot_table.has(p_slot_index)) {
		return false;
	}
	return std::get<0>(slot_table[p_slot_index]);
}

void GraphNode::set_slot_enabled_left(int p_slot_index, bool p_enable)
{
	ERR_FAIL_COND_MSG(
		p_slot_index < 0, vformat("Cannot set enable_left for the slot (%d).", p_slot_index));
	if (!slot_table.has(p_slot_index)) { slot_table[p_slot_index] = make_slot(); }
	std::get<0>(slot_table[p_slot_index]) = p_enable;
	port_pos_dirty = true;
	queue_redraw();
}

void GraphNode::set_slot_type_left(int p_slot_index, int p_type)
{
	ERR_FAIL_COND(!slot_table.has(p_slot_index));
	std::get<1>(slot_table[p_slot_index]) = p_type;
	port_pos_dirty = true;
	queue_redraw();
}

int GraphNode::get_slot_type_left(int p_slot_index) const
{
	if (!slot_table.has(p_slot_index)) {
		return 0;
	}
	return std::get<1>(slot_table[p_slot_index]);
}

void GraphNode::set_slot_color_left(int p_slot_index, const Color& p_color)
{
	ERR_FAIL_COND(!slot_table.has(p_slot_index));
	std::get<2>(slot_table[p_slot_index]) = p_color;
	port_pos_dirty = true;
	queue_redraw();
}

Color GraphNode::get_slot_color_left(int p_slot_index) const
{
	if (!slot_table.has(p_slot_index)) {
		return Color(1, 1, 1, 1);
	}
	return std::get<2>(slot_table[p_slot_index]);
}

void GraphNode::set_slot_custom_icon_left(int p_slot_index, const Ref<Texture2D>& p_custom_icon)
{
	ERR_FAIL_COND(!slot_table.has(p_slot_index));
	std::get<3>(slot_table[p_slot_index]) = p_custom_icon;
	port_pos_dirty = true;
	queue_redraw();
}

Ref<Texture2D> GraphNode::get_slot_custom_icon_left(int p_slot_index) const
{
	if (!slot_table.has(p_slot_index)) {
		return Ref<Texture2D>();
	}
	return std::get<3>(slot_table[p_slot_index]);
}

bool GraphNode::is_slot_enabled_right(int p_slot_index) const
{
	if (!slot_table.has(p_slot_index)) {
		return false;
	}
	return std::get<4>(slot_table[p_slot_index]);
}

void GraphNode::set_slot_enabled_right(int p_slot_index, bool p_enable)
{
	ERR_FAIL_COND_MSG(
		p_slot_index < 0, vformat("Cannot set enable_right for the slot (%d).", p_slot_index));
	if (!slot_table.has(p_slot_index)) { slot_table[p_slot_index] = make_slot(); }
	std::get<4>(slot_table[p_slot_index]) = p_enable;
	port_pos_dirty = true;
	queue_redraw();
}

void GraphNode::set_slot_type_right(int p_slot_index, int p_type)
{
	ERR_FAIL_COND(!slot_table.has(p_slot_index));
	std::get<5>(slot_table[p_slot_index]) = p_type;
	port_pos_dirty = true;
	queue_redraw();
}

int GraphNode::get_slot_type_right(int p_slot_index) const
{
	if (!slot_table.has(p_slot_index)) {
		return 0;
	}
	return std::get<5>(slot_table[p_slot_index]);
}

void GraphNode::set_slot_color_right(int p_slot_index, const Color& p_color)
{
	ERR_FAIL_COND(!slot_table.has(p_slot_index));
	std::get<6>(slot_table[p_slot_index]) = p_color;
	port_pos_dirty = true;
	queue_redraw();
}

Color GraphNode::get_slot_color_right(int p_slot_index) const
{
	if (!slot_table.has(p_slot_index)) {
		return Color(1, 1, 1, 1);
	}
	return std::get<6>(slot_table[p_slot_index]);
}

void GraphNode::set_slot_custom_icon_right(int p_slot_index, const Ref<Texture2D>& p_custom_icon)
{
	ERR_FAIL_COND(!slot_table.has(p_slot_index));
	std::get<7>(slot_table[p_slot_index]) = p_custom_icon;
	port_pos_dirty = true;
	queue_redraw();
}

Ref<Texture2D> GraphNode::get_slot_custom_icon_right(int p_slot_index) const
{
	if (!slot_table.has(p_slot_index)) {
		return Ref<Texture2D>();
	}
	return std::get<7>(slot_table[p_slot_index]);
}

bool GraphNode::is_slot_draw_stylebox(int p_slot_index) const
{
	if (!slot_table.has(p_slot_index)) {
		return false;
	}
	return std::get<8>(slot_table[p_slot_index]);
}

void GraphNode::set_slot_draw_stylebox(int p_slot_index, bool p_enable)
{
	ERR_FAIL_COND(!slot_table.has(p_slot_index));
	std::get<8>(slot_table[p_slot_index]) = p_enable;
	queue_redraw();
}

void GraphNode::set_ignore_invalid_connection_type(bool p_ignore)
{
	ignore_invalid_connection_type = p_ignore;
}

bool GraphNode::is_ignoring_valid_connection_type() const { return ignore_invalid_connection_type; }

bool GraphNode::has_point(const Point2& p_point) const
{
	if (mode == MODE_FRAME) {
		if (tc_resizer.is_valid()) {
			Ref<Texture2D> resizer = tc_resizer;
			if (Rect2(get_size() - resizer->get_size(), resizer->get_size()).has_point(p_point)) {
				return true;
			}
		}

		// For grabbing on the titlebar.
		int titlebar_height = get_titlebar_size().height;
		if (Rect2(0, 0, get_size().width, titlebar_height).has_point(p_point)) {
			return true;
		}

		// Allow grabbing on all sides of the frame.
		Rect2 frame_rect = Rect2(0, 0, get_size().width, get_size().height);
		Rect2 no_drag_rect = frame_rect.grow(-drag_margin);

		if (frame_rect.has_point(p_point) && !no_drag_rect.has_point(p_point)) {
			return true;
		}

		return false;
	}

	return Control::has_point(p_point);
}

Size2 GraphNode::get_minimum_size() const { return _get_minimum_size(false); }

Size2 GraphNode::get_desired_size() const { return _get_minimum_size(true); }

int GraphNode::get_input_port_count()
{
	if (mode != MODE_NODE) {
		return 0;
	}
	if (port_pos_dirty) {
		_port_pos_update();
	}

	return 0;
}

int GraphNode::get_output_port_count()
{
	if (mode != MODE_NODE) {
		return 0;
	}
	if (port_pos_dirty) {
		_port_pos_update();
	}
	return 0;
}

Vector2 GraphNode::get_input_port_position(int p_port_idx)
{
	if (mode != MODE_NODE) {
		return Vector2();
	}
	if (port_pos_dirty) {
		_port_pos_update();
	}
	ERR_FAIL_INDEX_V(p_port_idx, 0, Vector2());
	return Vector2();
}

int GraphNode::get_input_port_type(int p_port_idx)
{
	if (mode != MODE_NODE) {
		return 0;
	}
	if (port_pos_dirty) {
		_port_pos_update();
	}
	ERR_FAIL_INDEX_V(p_port_idx, 0, 0);
	return 0;
}

Color GraphNode::get_input_port_color(int p_port_idx)
{
	if (mode != MODE_NODE) {
		return Color();
	}
	if (port_pos_dirty) {
		_port_pos_update();
	}
	ERR_FAIL_INDEX_V(p_port_idx, 0, Color());
	return Color();
}

int GraphNode::get_input_port_slot(int p_port_idx)
{
	if (mode != MODE_NODE) {
		return -1;
	}
	if (port_pos_dirty) {
		_port_pos_update();
	}
	ERR_FAIL_INDEX_V(p_port_idx, 0, -1);
	return -1;
}

Vector2 GraphNode::get_output_port_position(int p_port_idx)
{
	if (mode != MODE_NODE) {
		return Vector2();
	}
	if (port_pos_dirty) {
		_port_pos_update();
	}
	ERR_FAIL_INDEX_V(p_port_idx, 0, Vector2());
	return Vector2();
}

int GraphNode::get_output_port_type(int p_port_idx)
{
	if (mode != MODE_NODE) {
		return 0;
	}
	if (port_pos_dirty) {
		_port_pos_update();
	}
	ERR_FAIL_INDEX_V(p_port_idx, 0, 0);
	return 0;
}

Color GraphNode::get_output_port_color(int p_port_idx)
{
	if (mode != MODE_NODE) {
		return Color();
	}
	if (port_pos_dirty) {
		_port_pos_update();
	}
	ERR_FAIL_INDEX_V(p_port_idx, 0, Color());
	return Color();
}

int GraphNode::get_output_port_slot(int p_port_idx)
{
	if (mode != MODE_NODE) {
		return -1;
	}
	if (port_pos_dirty) {
		_port_pos_update();
	}
	ERR_FAIL_INDEX_V(p_port_idx, 0, -1);
	return -1;
}

Control::CursorShape GraphNode::get_cursor_shape(const Point2& p_pos) const
{
	const bool can_resize = (mode == MODE_FRAME) ? (resizable && !autoshrink_enabled) : resizable;
	if (can_resize && tc_resizer.is_valid()) {
		if (resizing || (p_pos.x > get_size().x - tc_resizer->get_width() &&
							p_pos.y > get_size().y - tc_resizer->get_height())) {
			return CURSOR_FDIAGSIZE;
		}
	}

	return Control::get_cursor_shape(p_pos);
}

Vector<int> GraphNode::get_allowed_size_flags_horizontal() const
{
	Vector<int> flags;
	flags.append(SIZE_FILL);
	flags.append(SIZE_SHRINK_BEGIN);
	flags.append(SIZE_SHRINK_CENTER);
	flags.append(SIZE_SHRINK_END);
	return flags;
}

Vector<int> GraphNode::get_allowed_size_flags_vertical() const
{
	Vector<int> flags;
	flags.append(SIZE_FILL);
	flags.append(SIZE_EXPAND);
	flags.append(SIZE_SHRINK_BEGIN);
	flags.append(SIZE_SHRINK_CENTER);
	flags.append(SIZE_SHRINK_END);
	return flags;
}

void GraphNode::set_slots_focus_mode(Control::FocusMode p_focus_mode)
{
	slots_focus_mode = p_focus_mode;
}

Control::FocusMode GraphNode::get_slots_focus_mode() const { return slots_focus_mode; }

GraphNode::GraphNode(Mode p_mode) : mode(p_mode)
{
	if (mode != MODE_ELEMENT) {
		titlebar_hbox = Control::create_hbox();
		titlebar_hbox->set_h_size_flags(SIZE_EXPAND_FILL);
		titlebar_hbox->set_use_parent_material(true);
		add_child(titlebar_hbox, false, INTERNAL_MODE_FRONT);

		title_label = memnew(Label);
		title_label->set_theme_type_variation(
			mode == MODE_FRAME ? "GraphFrameTitleLabel" : "GraphNodeTitleLabel");
		title_label->set_h_size_flags(SIZE_EXPAND_FILL);
		if (mode == MODE_FRAME) {
			title_label->set_horizontal_alignment(HORIZONTAL_ALIGNMENT_CENTER);
			title_label->set_use_parent_material(true);
		}
		titlebar_hbox->add_child(title_label);
	}

	set_mouse_filter(MOUSE_FILTER_STOP);
	if (mode == MODE_NODE) {
		set_focus_mode(FOCUS_ACCESSIBILITY);
	}
}

void GraphNode::_port_pos_update()
{
	port_pos_dirty = false;
}

Size2 GraphNode::_get_minimum_size(bool) const { return Size2(); }

String GraphNode::get_accessibility_container_name(const Node* p_child) const { return String(); }

String GraphNode::_get_accessibility_name() const { return String(); }

void GraphNode::_resort()
{
	if (mode == MODE_FRAME && titlebar_hbox && tc_titlebar.is_valid()) {
		Ref<StyleBox> sb_titlebar = tc_titlebar;
		Size2 titlebar_size = Size2(get_size().width, titlebar_hbox->get_size().height);
		titlebar_size -= sb_titlebar->get_minimum_size();
		Rect2 titlebar_rect = Rect2(sb_titlebar->get_offset(), titlebar_size);
		fit_child_in_rect(titlebar_hbox, titlebar_rect);
	}
}

#include <climits>
#include "servers/display/display_server.h"
#include "servers/display/display_server.h"
#include "servers/display/display_server.h"

Size2 TreeItem::Cell::get_icon_size() const
{
	if (icon.is_null()) {
		return Size2();
	}
	if (icon_region == Rect2i()) {
		return icon->get_size();
	}
	else {
		return icon_region.size;
	}
}

void TreeItem::Cell::draw_icon(const RID& p_where, const Point2& p_pos, const Size2& p_size,
	const Rect2i& p_region, const Color& p_color) const
{
	if (icon.is_null()) {
		return;
	}

	Size2i dsize = (p_size == Size2()) ? icon->get_size() : p_size;

	if (p_region == Rect2i()) {
		icon->draw_rect_region(
			p_where, Rect2(p_pos, dsize), Rect2(Point2(), icon->get_size()), p_color);
		if (icon_overlay.is_valid()) {
			Vector2 offset = icon->get_size() - icon_overlay->get_size();
			icon_overlay->draw_rect_region(p_where, Rect2(p_pos + offset, dsize),
				Rect2(Point2(), icon_overlay->get_size()), p_color);
		}
	}
	else {
		icon->draw_rect_region(p_where, Rect2(p_pos, dsize), p_region, p_color);
		if (icon_overlay.is_valid()) {
			icon_overlay->draw_rect_region(p_where, Rect2(p_pos, dsize), p_region, p_color);
		}
	}
}

void TreeItem::_changed_notify(int p_cell)
{
	if (tree) {
		tree->item_changed(p_cell, this);
	}
}

void TreeItem::_changed_notify()
{
	if (tree) {
		tree->item_changed(-1, this);
	}
}

void TreeItem::_cell_selected(int p_cell, bool p_set_as_cursor)
{
	if (tree) {
		tree->item_selected(p_cell, this, p_set_as_cursor);
	}
}

void TreeItem::_cell_deselected(int p_cell)
{
	if (tree) {
		tree->item_deselected(p_cell, this);
	}
}

void TreeItem::set_cell_mode(int p_column, TreeCellMode p_mode)
{
	ERR_FAIL_INDEX(p_column, cells.size());

	if (cells[p_column].mode == p_mode) {
		return;
	}

	Cell& c = cells.write[p_column];
	c.mode = p_mode;
	c.min = 0;
	c.max = 100;
	c.step = 1;
	c.val = 0;
	c.checked = false;
	c.icon = Ref<Texture2D>();
	c.text = "";
	c.dirty = true;
	c.icon_max_w = 0;
	c.cached_minimum_size_dirty = true;

	_changed_notify(p_column);
}

TreeItem::TreeCellMode TreeItem::get_cell_mode(int p_column) const
{
	ERR_FAIL_INDEX_V(p_column, cells.size(), TreeItem::CELL_MODE_STRING);
	return cells[p_column].mode;
}

void TreeItem::set_auto_translate_mode(int p_column, Node::AutoTranslateMode p_mode)
{
	ERR_FAIL_INDEX(p_column, cells.size());

	if (cells[p_column].auto_translate_mode == p_mode) {
		return;
	}

	cells.write[p_column].auto_translate_mode = p_mode;
	cells.write[p_column].dirty = true;
	cells.write[p_column].cached_minimum_size_dirty = true;

	_changed_notify(p_column);
}

Node::AutoTranslateMode TreeItem::get_auto_translate_mode(int p_column) const
{
	ERR_FAIL_INDEX_V(p_column, cells.size(), Node::AUTO_TRANSLATE_MODE_INHERIT);
	return cells[p_column].auto_translate_mode;
}

void TreeItem::set_edit_multiline(int p_column, bool p_multiline)
{
	ERR_FAIL_INDEX(p_column, cells.size());
	cells.write[p_column].edit_multiline = p_multiline;
	_changed_notify(p_column);
}

bool TreeItem::is_edit_multiline(int p_column) const
{
	ERR_FAIL_INDEX_V(p_column, cells.size(), false);
	return cells[p_column].edit_multiline;
}

void TreeItem::set_checked(int p_column, bool p_checked)
{
	ERR_FAIL_INDEX(p_column, cells.size());

	if (cells[p_column].checked == p_checked) {
		return;
	}

	cells.write[p_column].checked = p_checked;
	cells.write[p_column].indeterminate = false;
	cells.write[p_column].cached_minimum_size_dirty = true;

	_changed_notify(p_column);
}

void TreeItem::set_indeterminate(int p_column, bool p_indeterminate)
{
	ERR_FAIL_INDEX(p_column, cells.size());

	// Prevent uncheck if indeterminate set to false twice.
	if (p_indeterminate == cells[p_column].indeterminate) {
		return;
	}

	cells.write[p_column].indeterminate = p_indeterminate;
	cells.write[p_column].checked = false;
	cells.write[p_column].cached_minimum_size_dirty = true;

	_changed_notify(p_column);
}

bool TreeItem::is_checked(int p_column) const
{
	ERR_FAIL_INDEX_V(p_column, cells.size(), false);
	return cells[p_column].checked;
}

bool TreeItem::is_indeterminate(int p_column) const
{
	ERR_FAIL_INDEX_V(p_column, cells.size(), false);
	return cells[p_column].indeterminate;
}

String TreeItem::get_text(int p_column) const
{
	ERR_FAIL_INDEX_V(p_column, cells.size(), "");
	return cells[p_column].text;
}

String TreeItem::get_description(int p_column) const
{
	ERR_FAIL_INDEX_V(p_column, cells.size(), "");
	return cells[p_column].description;
}

void TreeItem::set_text_direction(int p_column, Control::TextDirection p_text_direction)
{
	ERR_FAIL_INDEX(p_column, cells.size());
	ERR_FAIL_COND((int)p_text_direction < -1 || (int)p_text_direction > 3);

	if (cells[p_column].text_direction == p_text_direction) {
		return;
	}

	cells.write[p_column].text_direction = p_text_direction;
	cells.write[p_column].dirty = true;
	_changed_notify(p_column);
	cells.write[p_column].cached_minimum_size_dirty = true;
}

Control::TextDirection TreeItem::get_text_direction(int p_column) const
{
	ERR_FAIL_INDEX_V(p_column, cells.size(), Control::TEXT_DIRECTION_INHERITED);
	return cells[p_column].text_direction;
}

void TreeItem::set_autowrap_mode(int p_column, TextServer::AutowrapMode p_mode)
{
	ERR_FAIL_INDEX(p_column, cells.size());
	ERR_FAIL_COND(p_mode < TextServer::AUTOWRAP_OFF || p_mode > TextServer::AUTOWRAP_WORD_SMART);

	if (cells[p_column].autowrap_mode == p_mode) {
		return;
	}

	cells.write[p_column].autowrap_mode = p_mode;
	cells.write[p_column].dirty = true;
	_changed_notify(p_column);
	cells.write[p_column].cached_minimum_size_dirty = true;
}

TextServer::AutowrapMode TreeItem::get_autowrap_mode(int p_column) const
{
	ERR_FAIL_INDEX_V(p_column, cells.size(), TextServer::AUTOWRAP_OFF);
	return cells[p_column].autowrap_mode;
}

void TreeItem::set_autowrap_trim_flags(int p_column, uint32_t p_flags)
{
	ERR_FAIL_INDEX(p_column, cells.size());

	// Only trim-related flags are valid for this property.
	uint32_t masked_flags = p_flags & TextServer::BREAK_TRIM_MASK;
	if (cells[p_column].autowrap_trim_flags == masked_flags) {
		return;
	}

	cells.write[p_column].autowrap_trim_flags = masked_flags;
	cells.write[p_column].dirty = true;
	_changed_notify(p_column);
	cells.write[p_column].cached_minimum_size_dirty = true;
}

uint32_t TreeItem::get_autowrap_trim_flags(int p_column) const
{
	ERR_FAIL_INDEX_V(p_column, cells.size(),
		TextServer::BREAK_TRIM_START_EDGE_SPACES | TextServer::BREAK_TRIM_END_EDGE_SPACES);
	return cells[p_column].autowrap_trim_flags;
}

void TreeItem::set_text_overrun_behavior(int p_column, TextServer::OverrunBehavior p_behavior)
{
	ERR_FAIL_INDEX(p_column, cells.size());

	if (cells[p_column].text_buf->get_text_overrun_behavior() == p_behavior) {
		return;
	}

	cells.write[p_column].text_buf->set_text_overrun_behavior(p_behavior);
	cells.write[p_column].dirty = true;
	cells.write[p_column].cached_minimum_size_dirty = true;
	_changed_notify(p_column);
}

TextServer::OverrunBehavior TreeItem::get_text_overrun_behavior(int p_column) const
{
	ERR_FAIL_INDEX_V(p_column, cells.size(), TextServer::OVERRUN_TRIM_ELLIPSIS);
	return cells[p_column].text_buf->get_text_overrun_behavior();
}

void TreeItem::set_structured_text_bidi_override(
	int p_column, TextServer::StructuredTextParser p_parser)
{
	ERR_FAIL_INDEX(p_column, cells.size());

	if (cells[p_column].st_parser != p_parser) {
		cells.write[p_column].st_parser = p_parser;
		cells.write[p_column].dirty = true;
		cells.write[p_column].cached_minimum_size_dirty = true;

		_changed_notify(p_column);
	}
}

TextServer::StructuredTextParser TreeItem::get_structured_text_bidi_override(int p_column) const
{
	ERR_FAIL_INDEX_V(p_column, cells.size(), TextServer::STRUCTURED_TEXT_DEFAULT);
	return cells[p_column].st_parser;
}

void TreeItem::set_language(int p_column, const String& p_language)
{
	ERR_FAIL_INDEX(p_column, cells.size());

	if (cells[p_column].language != p_language) {
		cells.write[p_column].language = p_language;
		cells.write[p_column].dirty = true;
		cells.write[p_column].cached_minimum_size_dirty = true;

		_changed_notify(p_column);
	}
}

String TreeItem::get_language(int p_column) const
{
	ERR_FAIL_INDEX_V(p_column, cells.size(), "");
	return cells[p_column].language;
}

void TreeItem::set_suffix(int p_column, String p_suffix)
{
	ERR_FAIL_INDEX(p_column, cells.size());

	if (cells[p_column].suffix == p_suffix) {
		return;
	}

	cells.write[p_column].suffix = p_suffix;
	cells.write[p_column].cached_minimum_size_dirty = true;

	_changed_notify(p_column);
}

String TreeItem::get_suffix(int p_column) const
{
	ERR_FAIL_INDEX_V(p_column, cells.size(), "");
	return cells[p_column].suffix;
}

void TreeItem::set_icon(int p_column, const Ref<Texture2D>& p_icon)
{
	ERR_FAIL_INDEX(p_column, cells.size());

	if (cells[p_column].icon == p_icon) {
		return;
	}

	cells.write[p_column].icon = p_icon;
	cells.write[p_column].cached_minimum_size_dirty = true;

	_changed_notify(p_column);
}

Ref<Texture2D> TreeItem::get_icon(int p_column) const
{
	ERR_FAIL_INDEX_V(p_column, cells.size(), Ref<Texture2D>());
	return cells[p_column].icon;
}

void TreeItem::set_icon_overlay(int p_column, const Ref<Texture2D>& p_icon_overlay)
{
	ERR_FAIL_INDEX(p_column, cells.size());

	if (cells[p_column].icon_overlay == p_icon_overlay) {
		return;
	}

	cells.write[p_column].icon_overlay = p_icon_overlay;
	cells.write[p_column].cached_minimum_size_dirty = true;

	_changed_notify(p_column);
}

Ref<Texture2D> TreeItem::get_icon_overlay(int p_column) const
{
	ERR_FAIL_INDEX_V(p_column, cells.size(), Ref<Texture2D>());
	return cells[p_column].icon_overlay;
}

void TreeItem::set_icon_region(int p_column, const Rect2& p_icon_region)
{
	ERR_FAIL_INDEX(p_column, cells.size());

	if (cells[p_column].icon_region == p_icon_region) {
		return;
	}

	cells.write[p_column].icon_region = p_icon_region;
	cells.write[p_column].cached_minimum_size_dirty = true;

	_changed_notify(p_column);
}

Rect2 TreeItem::get_icon_region(int p_column) const
{
	ERR_FAIL_INDEX_V(p_column, cells.size(), Rect2());
	return cells[p_column].icon_region;
}

void TreeItem::set_icon_modulate(int p_column, const Color& p_modulate)
{
	ERR_FAIL_INDEX(p_column, cells.size());

	if (cells[p_column].icon_color == p_modulate) {
		return;
	}

	cells.write[p_column].icon_color = p_modulate;
	_changed_notify(p_column);
}

Color TreeItem::get_icon_modulate(int p_column) const
{
	ERR_FAIL_INDEX_V(p_column, cells.size(), Color());
	return cells[p_column].icon_color;
}

void TreeItem::set_icon_max_width(int p_column, int p_max)
{
	ERR_FAIL_INDEX(p_column, cells.size());

	if (cells[p_column].icon_max_w == p_max) {
		return;
	}

	cells.write[p_column].icon_max_w = p_max;
	cells.write[p_column].cached_minimum_size_dirty = true;

	_changed_notify(p_column);
}

int TreeItem::get_icon_max_width(int p_column) const
{
	ERR_FAIL_INDEX_V(p_column, cells.size(), 0);
	return cells[p_column].icon_max_w;
}

void TreeItem::set_range(int p_column, double p_value)
{
	ERR_FAIL_INDEX(p_column, cells.size());
	if (cells[p_column].step > 0) {
		p_value = Math::snapped(p_value, cells[p_column].step);
	}
	if (p_value < cells[p_column].min) {
		p_value = cells[p_column].min;
	}
	if (p_value > cells[p_column].max) {
		p_value = cells[p_column].max;
	}

	if (cells[p_column].val == p_value) {
		return;
	}

	cells.write[p_column].val = p_value;
	cells.write[p_column].dirty = true;
	_changed_notify(p_column);
}

double TreeItem::get_range(int p_column) const
{
	ERR_FAIL_INDEX_V(p_column, cells.size(), 0);
	return cells[p_column].val;
}

bool TreeItem::is_range_exponential(int p_column) const
{
	ERR_FAIL_INDEX_V(p_column, cells.size(), false);
	return cells[p_column].expr;
}

void TreeItem::set_range_config(int p_column, double p_min, double p_max, double p_step, bool p_exp)
{
	ERR_FAIL_INDEX(p_column, cells.size());

	if (cells[p_column].min == p_min && cells[p_column].max == p_max &&
		cells[p_column].step == p_step && cells[p_column].expr == p_exp) {
		return;
	}

	cells.write[p_column].min = p_min;
	cells.write[p_column].max = p_max;
	cells.write[p_column].step = p_step;
	cells.write[p_column].expr = p_exp;
	_changed_notify(p_column);
}

void TreeItem::get_range_config(int p_column, double& r_min, double& r_max, double& r_step) const
{
	ERR_FAIL_INDEX(p_column, cells.size());
	r_min = cells[p_column].min;
	r_max = cells[p_column].max;
	r_step = cells[p_column].step;
}

void TreeItem::set_collapsed(bool p_collapsed) {}

bool TreeItem::is_collapsed() { return collapsed; }

void TreeItem::set_collapsed_recursive(bool p_collapsed)
{
	if (!tree) {
		return;
	}

	set_collapsed(p_collapsed);

	TreeItem* child = get_first_child();
	while (child) {
		child->set_collapsed_recursive(p_collapsed);
		child = child->get_next();
	}
}

bool TreeItem::_is_any_collapsed(bool p_only_visible)
{
	TreeItem* child = get_first_child();

	// Check on children directly first (avoid recursing if possible).
	while (child) {
		if (child->get_first_child() && child->is_collapsed() &&
			(!p_only_visible || (child->is_visible() && child->get_visible_child_count()))) {
			return true;
		}
		child = child->get_next();
	}

	child = get_first_child();

	// Otherwise recurse on children.
	while (child) {
		if (child->get_first_child() &&
			(!p_only_visible || (child->is_visible() && child->get_visible_child_count())) &&
			child->_is_any_collapsed(p_only_visible)) {
			return true;
		}
		child = child->get_next();
	}

	return false;
}

bool TreeItem::is_any_collapsed(bool p_only_visible)
{
	if (p_only_visible && !is_visible_in_tree()) {
		return false;
	}

	// Collapsed if this is collapsed and it has children (only considers visible if only visible is
	// set).
	if (is_collapsed() && get_first_child() && (!p_only_visible || get_visible_child_count())) {
		return true;
	}

	return _is_any_collapsed(p_only_visible);
}

void TreeItem::set_visible(bool p_visible) {}

bool TreeItem::is_visible() { return visible; }

bool TreeItem::is_visible_in_tree() const { return visible && parent_visible_in_tree; }

void TreeItem::_handle_visibility_changed(bool p_visible)
{
	TreeItem* child = get_first_child();
	while (child) {
		child->_propagate_visibility_changed(p_visible);
		child = child->get_next();
	}
}

void TreeItem::_propagate_visibility_changed(bool p_parent_visible_in_tree)
{
	parent_visible_in_tree = p_parent_visible_in_tree;
	_handle_visibility_changed(p_parent_visible_in_tree);
}

void TreeItem::uncollapse_tree()
{
	TreeItem* t = this;
	while (t) {
		t->set_collapsed(false);
		t = t->parent;
	}
}

void TreeItem::set_custom_minimum_height(int p_height)
{
	if (custom_min_height == p_height) {
		return;
	}

	custom_min_height = p_height;

	for (Cell& c : cells) {
		c.cached_minimum_size_dirty = true;
	}

	_changed_notify();
}

int TreeItem::get_custom_minimum_height() const { return custom_min_height; }

void TreeItem::set_custom_stylebox(int p_column, const Ref<StyleBox>& p_stylebox)
{
	ERR_FAIL_INDEX(p_column, cells.size());
	cells.write[p_column].custom_stylebox = p_stylebox;
	_changed_notify(p_column);
}

Ref<StyleBox> TreeItem::get_custom_stylebox(int p_column) const
{
	ERR_FAIL_INDEX_V(p_column, cells.size(), Ref<StyleBox>());
	return cells[p_column].custom_stylebox;
}

void TreeItem::add_child(TreeItem* p_item)
{
	ERR_FAIL_NULL(p_item);
	ERR_FAIL_COND(p_item->tree);
	ERR_FAIL_COND(p_item->parent);

	p_item->_change_tree(tree);
	p_item->parent = this;
	p_item->parent_visible_in_tree = is_visible_in_tree();
	p_item->_handle_visibility_changed(p_item->parent_visible_in_tree);

	if (last_child) {
		last_child->next = p_item;
		p_item->prev = last_child;
	}
	else {
		first_child = p_item;
	}
	last_child = p_item;

	if (!children_cache.is_empty()) {
		children_cache.push_back(p_item);
	}

	validate_cache();
}

void TreeItem::remove_child(TreeItem* p_item)
{
	ERR_FAIL_NULL(p_item);
	ERR_FAIL_COND(p_item->parent != this);

	p_item->_unlink_from_tree();
	p_item->_change_tree(nullptr);
	p_item->prev = nullptr;
	p_item->next = nullptr;
	p_item->parent = nullptr;

	validate_cache();
}

Tree* TreeItem::get_tree() const { return tree; }

TreeItem* TreeItem::get_next() const { return next; }

TreeItem* TreeItem::get_prev()
{
	if (prev) {
		return prev;
	}

	if (!parent || parent->first_child == this) {
		return nullptr;
	}
	// This is an edge case.
	TreeItem* l_prev = parent->first_child;
	while (l_prev && l_prev->next != this) {
		l_prev = l_prev->next;
	}

	prev = l_prev;

	return prev;
}

TreeItem* TreeItem::get_parent() const { return parent; }

TreeItem* TreeItem::get_first_child() const { return first_child; }

TreeItem* TreeItem::get_last_child() const { return last_child; }

TreeItem* TreeItem::_get_prev_in_tree(bool p_wrap, bool p_include_invisible)
{
	TreeItem* current = this;

	TreeItem* prev_item = current->get_prev();

	if (!prev_item) {
		current = current->parent;
		if (!current || (current == tree->root && tree->hide_root)) {
			if (!p_wrap) {
				return nullptr;
			}
			// Wrap around to the last visible item.
			current = this;
			TreeItem* temp = get_next_visible();
			while (temp) {
				current = temp;
				temp = temp->get_next_visible();
			}
		}
	}
	else {
		current = prev_item;
		while ((!current->collapsed || p_include_invisible) && current->last_child) {
			current = current->last_child;
		}
	}

	return current;
}

TreeItem* TreeItem::get_prev_visible(bool p_wrap)
{
	TreeItem* loop = this;
	TreeItem* prev_item = _get_prev_in_tree(p_wrap);
	while (prev_item && !prev_item->is_visible_in_tree()) {
		prev_item = prev_item->_get_prev_in_tree(p_wrap);
		if (prev_item == loop) {
			// Check that we haven't looped all the way around to the start.
			prev_item = nullptr;
			break;
		}
	}
	return prev_item;
}

TreeItem* TreeItem::_get_next_in_tree(bool p_wrap, bool p_include_invisible)
{
	TreeItem* current = this;

	if ((!current->collapsed || p_include_invisible) && current->first_child) {
		current = current->first_child;

	}
	else if (current->next) {
		current = current->next;
	}
	else {
		while (current && !current->next) {
			current = current->parent;
		}

		if (!current) {
			if (p_wrap) {
				return tree->root;
			}
			else {
				return nullptr;
			}
		}
		else {
			current = current->next;
		}
	}

	return current;
}

TreeItem* TreeItem::get_next_visible(bool p_wrap)
{
	TreeItem* loop = this;
	TreeItem* next_item = _get_next_in_tree(p_wrap);
	while (next_item && !next_item->is_visible_in_tree()) {
		next_item = next_item->_get_next_in_tree(p_wrap);
		if (next_item == loop) {
			// Check that we haven't looped all the way around to the start.
			next_item = nullptr;
			break;
		}
	}
	return next_item;
}

TreeItem* TreeItem::get_prev_in_tree(bool p_wrap)
{
	TreeItem* prev_item = _get_prev_in_tree(p_wrap, true);
	return prev_item;
}

TreeItem* TreeItem::get_next_in_tree(bool p_wrap)
{
	TreeItem* next_item = _get_next_in_tree(p_wrap, true);
	return next_item;
}

TreeItem* TreeItem::get_child(int p_index)
{
	_create_children_cache();

	if (p_index < 0) {
		p_index += children_cache.size();
	}
	ERR_FAIL_INDEX_V(p_index, (int)children_cache.size(), nullptr);

	return children_cache[p_index];
}

int TreeItem::get_visible_child_count()
{
	_create_children_cache();
	int visible_count = 0;
	for (uint32_t i = 0; i < children_cache.size(); i++) {
		if (children_cache[i]->is_visible()) {
			visible_count += 1;
		}
	}
	return visible_count;
}

int TreeItem::get_child_count()
{
	_create_children_cache();
	return children_cache.size();
}

Vector<TreeItem*> TreeItem::get_children()
{
	// Don't need to explicitly create children cache, because get_child_count creates it.
	int size = get_child_count();
	Vector<TreeItem*> vec;
	vec.resize(size);
	for (int i = 0; i < size; i++) {
		vec.write[i] = children_cache[i];
	}
	return vec;
}

void TreeItem::clear_children()
{
	TreeItem* c = first_child;
	while (c) {
		TreeItem* aux = c;
		c = c->get_next();
		aux->parent = nullptr; // So it won't try to recursively auto-remove from me in here.
		memdelete(aux);
	}

	first_child = nullptr;
	last_child = nullptr;
	children_cache.clear();
}

int TreeItem::get_index()
{
	int idx = 0;
	TreeItem* c = this;

	while (c) {
		c = c->get_prev();
		idx++;
	}
	return idx - 1;
}

#ifdef DEV_ENABLED
void TreeItem::validate_cache() const
{
	if (!parent || parent->children_cache.is_empty()) {
		return;
	}
	TreeItem* scan = parent->first_child;
	uint32_t index = 0;
	while (scan) {
		DEV_ASSERT(parent->children_cache[index] == scan);
		++index;
		scan = scan->get_next();
	}
	DEV_ASSERT(index == parent->children_cache.size());
}
#endif

void TreeItem::set_selectable(int p_column, bool p_selectable)
{
	ERR_FAIL_INDEX(p_column, cells.size());
	cells.write[p_column].selectable = p_selectable;
}

bool TreeItem::is_selectable(int p_column) const
{
	ERR_FAIL_INDEX_V(p_column, cells.size(), false);
	return cells[p_column].selectable;
}

bool TreeItem::is_selected(int p_column)
{
	ERR_FAIL_INDEX_V(p_column, cells.size(), false);
	return cells[p_column].selectable && cells[p_column].selected;
}

bool TreeItem::is_any_column_selected() const
{
	for (const Cell& cell : cells) {
		if (cell.selectable && cell.selected) {
			return true;
		}
	}
	return false;
}

void TreeItem::select(int p_column, bool p_set_as_cursor)
{
	ERR_FAIL_INDEX(p_column, cells.size());
	_cell_selected(p_column, p_set_as_cursor);
}

void TreeItem::deselect(int p_column)
{
	ERR_FAIL_INDEX(p_column, cells.size());
	_cell_deselected(p_column);
}

void TreeItem::clear_buttons()
{
	int i = 0;
	for (Cell& cell : cells) {
		if (!cell.buttons.is_empty()) {
			for (Cell::Button& btn : cell.buttons) {
				if (std::get<0>(btn).is_valid()) {
					AccessibilityServer::free_element(
						std::get<0>(btn));
				}
			}
			cell.buttons.clear();
			cell.cached_minimum_size_dirty = true;
			_changed_notify(i);
		}
		++i;
	}
}

int TreeItem::get_button_count(int p_column) const
{
	ERR_FAIL_INDEX_V(p_column, cells.size(), -1);
	return cells[p_column].buttons.size();
}

Ref<Texture2D> TreeItem::get_button(int p_column, int p_index) const
{
	ERR_FAIL_INDEX_V(p_column, cells.size(), Ref<Texture2D>());
	ERR_FAIL_INDEX_V(p_index, cells[p_column].buttons.size(), Ref<Texture2D>());
	return std::get<3>(cells[p_column].buttons[p_index]);
}

String TreeItem::get_button_tooltip_text(int p_column, int p_index) const
{
	ERR_FAIL_INDEX_V(p_column, cells.size(), String());
	ERR_FAIL_INDEX_V(p_index, cells[p_column].buttons.size(), String());
	return std::get<5>(cells[p_column].buttons[p_index]);
}

int TreeItem::get_button_id(int p_column, int p_index) const
{
	ERR_FAIL_INDEX_V(p_column, cells.size(), -1);
	ERR_FAIL_INDEX_V(p_index, cells[p_column].buttons.size(), -1);
	return std::get<1>(cells[p_column].buttons[p_index]);
}

int TreeItem::get_button_by_id(int p_column, int p_id) const
{
	ERR_FAIL_INDEX_V(p_column, cells.size(), -1);
	for (int i = 0; i < cells[p_column].buttons.size(); i++) {
		if (std::get<1>(cells[p_column].buttons[i]) == p_id) {
			return i;
		}
	}

	return -1;
}

Color TreeItem::get_button_color(int p_column, int p_index) const
{
	ERR_FAIL_INDEX_V(p_column, cells.size(), Color());
	ERR_FAIL_INDEX_V(p_index, cells[p_column].buttons.size(), Color());
	return std::get<4>(cells[p_column].buttons[p_index]);
}

void TreeItem::set_button_tooltip_text(int p_column, int p_index, const String& p_tooltip)
{
	ERR_FAIL_INDEX(p_column, cells.size());
	if (p_index < 0) {
		p_index += cells[p_column].buttons.size();
	}

	ERR_FAIL_INDEX(p_index, cells[p_column].buttons.size());
	std::get<5>(cells.write[p_column].buttons.write[p_index]) = p_tooltip;

	_changed_notify(p_column);
}

void TreeItem::set_button(int p_column, int p_index, const Ref<Texture2D>& p_button)
{
	ERR_FAIL_COND(p_button.is_null());
	ERR_FAIL_INDEX(p_column, cells.size());
	if (p_index < 0) {
		p_index += cells[p_column].buttons.size();
	}
	ERR_FAIL_INDEX(p_index, cells[p_column].buttons.size());

	if (std::get<3>(cells[p_column].buttons[p_index]) == p_button) {
		return;
	}

	std::get<3>(cells.write[p_column].buttons.write[p_index]) = p_button;
	cells.write[p_column].cached_minimum_size_dirty = true;

	_changed_notify(p_column);
}

void TreeItem::set_button_color(int p_column, int p_index, const Color& p_color)
{
	ERR_FAIL_INDEX(p_column, cells.size());
	if (p_index < 0) {
		p_index += cells[p_column].buttons.size();
	}
	ERR_FAIL_INDEX(p_index, cells[p_column].buttons.size());

	if (std::get<4>(cells[p_column].buttons[p_index]) == p_color) {
		return;
	}

	std::get<4>(cells.write[p_column].buttons.write[p_index]) = p_color;
	_changed_notify(p_column);
}

void TreeItem::set_button_disabled(int p_column, int p_index, bool p_disabled)
{
	ERR_FAIL_INDEX(p_column, cells.size());
	if (p_index < 0) {
		p_index += cells[p_column].buttons.size();
	}
	ERR_FAIL_INDEX(p_index, cells[p_column].buttons.size());

	if (std::get<2>(cells[p_column].buttons[p_index]) == p_disabled) {
		return;
	}

	std::get<2>(cells.write[p_column].buttons.write[p_index]) = p_disabled;
	cells.write[p_column].cached_minimum_size_dirty = true;

	_changed_notify(p_column);
}

bool TreeItem::is_button_disabled(int p_column, int p_index) const
{
	ERR_FAIL_INDEX_V(p_column, cells.size(), false);
	ERR_FAIL_INDEX_V(p_index, cells[p_column].buttons.size(), false);

	return std::get<2>(cells[p_column].buttons[p_index]);
}

void TreeItem::set_editable(int p_column, bool p_editable)
{
	ERR_FAIL_INDEX(p_column, cells.size());

	if (cells[p_column].editable == p_editable) {
		return;
	}

	cells.write[p_column].editable = p_editable;
	cells.write[p_column].cached_minimum_size_dirty = true;

	_changed_notify(p_column);
}

bool TreeItem::is_editable(int p_column)
{
	ERR_FAIL_INDEX_V(p_column, cells.size(), false);
	return cells[p_column].editable;
}

void TreeItem::set_custom_color(int p_column, const Color& p_color)
{
	ERR_FAIL_INDEX(p_column, cells.size());

	if (cells[p_column].custom_color && cells[p_column].color == p_color) {
		return;
	}

	cells.write[p_column].custom_color = true;
	cells.write[p_column].color = p_color;
	_changed_notify(p_column);
}

Color TreeItem::get_custom_color(int p_column) const
{
	ERR_FAIL_INDEX_V(p_column, cells.size(), Color());
	if (!cells[p_column].custom_color) {
		return Color();
	}
	return cells[p_column].color;
}

void TreeItem::clear_custom_color(int p_column)
{
	ERR_FAIL_INDEX(p_column, cells.size());
	cells.write[p_column].custom_color = false;
	cells.write[p_column].color = Color();
	_changed_notify(p_column);
}

void TreeItem::set_custom_font(int p_column, const Ref<Font>& p_font)
{
	ERR_FAIL_INDEX(p_column, cells.size());

	if (cells[p_column].custom_font == p_font) {
		return;
	}

	cells.write[p_column].custom_font = p_font;
	cells.write[p_column].cached_minimum_size_dirty = true;

	_changed_notify(p_column);
}

Ref<Font> TreeItem::get_custom_font(int p_column) const
{
	ERR_FAIL_INDEX_V(p_column, cells.size(), Ref<Font>());
	return cells[p_column].custom_font;
}

void TreeItem::set_custom_font_size(int p_column, int p_font_size)
{
	ERR_FAIL_INDEX(p_column, cells.size());

	if (cells[p_column].custom_font_size == p_font_size) {
		return;
	}

	cells.write[p_column].custom_font_size = p_font_size;
	cells.write[p_column].cached_minimum_size_dirty = true;

	_changed_notify(p_column);
}

int TreeItem::get_custom_font_size(int p_column) const
{
	ERR_FAIL_INDEX_V(p_column, cells.size(), -1);
	return cells[p_column].custom_font_size;
}

void TreeItem::set_tooltip_text(int p_column, const String& p_tooltip)
{
	ERR_FAIL_INDEX(p_column, cells.size());
	cells.write[p_column].tooltip = p_tooltip;
}

String TreeItem::get_tooltip_text(int p_column) const
{
	ERR_FAIL_INDEX_V(p_column, cells.size(), "");
	return cells[p_column].tooltip;
}

void TreeItem::set_custom_bg_color(int p_column, const Color& p_color, bool p_bg_outline)
{
	ERR_FAIL_INDEX(p_column, cells.size());

	if (cells[p_column].custom_bg_color && cells[p_column].custom_bg_outline == p_bg_outline &&
		cells[p_column].bg_color == p_color) {
		return;
	}

	cells.write[p_column].custom_bg_color = true;
	cells.write[p_column].custom_bg_outline = p_bg_outline;
	cells.write[p_column].bg_color = p_color;
	_changed_notify(p_column);
}

void TreeItem::clear_custom_bg_color(int p_column)
{
	ERR_FAIL_INDEX(p_column, cells.size());
	cells.write[p_column].custom_bg_color = false;
	cells.write[p_column].bg_color = Color();
	_changed_notify(p_column);
}

Color TreeItem::get_custom_bg_color(int p_column) const
{
	ERR_FAIL_INDEX_V(p_column, cells.size(), Color());
	if (!cells[p_column].custom_bg_color) {
		return Color();
	}
	return cells[p_column].bg_color;
}

void TreeItem::set_custom_as_button(int p_column, bool p_button)
{
	ERR_FAIL_INDEX(p_column, cells.size());

	if (cells[p_column].custom_button == p_button) {
		return;
	}

	cells.write[p_column].custom_button = p_button;
	cells.write[p_column].cached_minimum_size_dirty = true;

	_changed_notify(p_column);
}

bool TreeItem::is_custom_set_as_button(int p_column) const
{
	ERR_FAIL_INDEX_V(p_column, cells.size(), false);
	return cells[p_column].custom_button;
}

void TreeItem::set_text_alignment(int p_column, HorizontalAlignment p_alignment)
{
	ERR_FAIL_INDEX(p_column, cells.size());

	if (cells[p_column].text_alignment == p_alignment) {
		return;
	}

	cells.write[p_column].text_alignment = p_alignment;
	cells.write[p_column].cached_minimum_size_dirty = true;

	_changed_notify(p_column);
}

HorizontalAlignment TreeItem::get_text_alignment(int p_column) const
{
	ERR_FAIL_INDEX_V(p_column, cells.size(), HORIZONTAL_ALIGNMENT_LEFT);
	return cells[p_column].text_alignment;
}

void TreeItem::set_expand_right(int p_column, bool p_enable)
{
	ERR_FAIL_INDEX(p_column, cells.size());

	if (cells[p_column].expand_right == p_enable) {
		return;
	}

	cells.write[p_column].expand_right = p_enable;
	cells.write[p_column].cached_minimum_size_dirty = true;

	_changed_notify(p_column);
}

bool TreeItem::get_expand_right(int p_column) const
{
	ERR_FAIL_INDEX_V(p_column, cells.size(), false);
	return cells[p_column].expand_right;
}

void TreeItem::set_disable_folding(bool p_disable)
{
	if (disable_folding == p_disable) {
		return;
	}

	disable_folding = p_disable;

	for (Cell& c : cells) {
		c.cached_minimum_size_dirty = true;
	}

	_changed_notify(0);
}

bool TreeItem::is_folding_disabled() const { return disable_folding; }

void TreeItem::set_accept_children(bool p_allowed) { accepts_children = p_allowed; }

bool TreeItem::is_accepting_children() const { return accepts_children; }

Size2 TreeItem::get_minimum_size(int p_column)
{
	ERR_FAIL_INDEX_V(p_column, cells.size(), Size2());
	Tree* parent_tree = get_tree();
	ERR_FAIL_NULL_V(parent_tree, Size2());

	const TreeItem::Cell& cell = cells[p_column];

	if (cell.cached_minimum_size_dirty || cell.text_buf->is_dirty() || cell.dirty) {
		Size2 size = Size2(parent_tree->tc_inner_item_margin_left +
							   parent_tree->tc_inner_item_margin_right,
			parent_tree->tc_inner_item_margin_top +
				parent_tree->tc_inner_item_margin_bottom);
		int content_height = size.height;

		// Text.
		if (!cell.text.is_empty()) {
			if (cell.dirty) {
				parent_tree->update_item_cell(this, p_column);
			}
			Size2 text_size = cell.text_buf->get_size();
			if (get_text_overrun_behavior(p_column) == TextServer::OVERRUN_NO_TRIMMING) {
				size.width += text_size.width;
			}
			content_height = MAX(content_height, text_size.height);
		}

		// Icon.
		if (cell.mode == CELL_MODE_CHECK) {
			Size2i check_size = parent_tree->tc_checked->get_size();
			size.width += check_size.width + parent_tree->tc_h_separation;
			content_height = MAX(content_height, check_size.height);
		}
		else if (cell.mode == CELL_MODE_RANGE) {
			Ref<Texture2D> icon = cell.text.is_empty() ? parent_tree->tc_updown
													   : parent_tree->tc_select_arrow;
			Size2i icon_size = icon->get_size();
			size.width += icon_size.width + parent_tree->tc_h_separation;
			content_height = MAX(content_height, icon_size.height);
		}
		if (cell.icon.is_valid()) {
			Size2i icon_size = parent_tree->_get_cell_icon_size(cell);
			size.width += icon_size.width + parent_tree->tc_icon_h_separation;
			content_height = MAX(content_height, icon_size.height);
		}

		// Buttons.
		for (int i = 0; i < cell.buttons.size(); i++) {
			Ref<Texture2D> texture = std::get<3>(cell.buttons[i]);
			if (texture.is_valid()) {
				Size2 button_size = texture->get_size();
				button_size.width +=
					parent_tree->tc_button_pressed->get_minimum_size().width;
				size.width += button_size.width + parent_tree->tc_button_margin;
				content_height = MAX(content_height, button_size.height);
			}
		}

		size.height += content_height;
		cells.write[p_column].cached_minimum_size = size;
		cells.write[p_column].cached_minimum_size_dirty = false;
	}

	return cell.cached_minimum_size;
}

TreeItem::TreeItem(Tree* p_tree) { tree = p_tree; }

TreeItem::~TreeItem()
{
	_unlink_from_tree();
	_change_tree(nullptr);

	validate_cache();
	prev = nullptr;
	clear_children();
}

/*************************** END of TreeItem ***************************/

void Tree::_update_theme_item_cache()
{
	Control::_update_theme_item_cache();

	tc_base_scale = get_theme_default_base_scale();
}

Size2 Tree::_get_cell_icon_size(const TreeItem::Cell& p_cell) const
{
	Size2i icon_size = p_cell.get_icon_size();

	int max_width = 0;
	if (tc_icon_max_width > 0) {
		max_width = tc_icon_max_width;
	}
	if (p_cell.icon_max_w > 0 && (max_width == 0 || p_cell.icon_max_w < max_width)) {
		max_width = p_cell.icon_max_w;
	}

	if (max_width > 0 && icon_size.width > max_width) {
		icon_size.height = icon_size.height * max_width / icon_size.width;
		icon_size.width = max_width;
	}

	return icon_size;
}

int Tree::compute_item_height(TreeItem* p_item) const
{
	if ((p_item == root && hide_root) || !p_item->is_visible_in_tree()) {
		return 0;
	}

	ERR_FAIL_COND_V(tc_font.is_null(), 0);
	int height = 0;

	for (int i = 0; i < columns.size(); i++) {
		height = MAX(height, p_item->get_minimum_size(i).y);
	}
	int font_height = cache_font_height != -1 ? cache_font_height
											  : tc_font->get_height(tc_font_size);
	int item_min_height = MAX(font_height, p_item->get_custom_minimum_height());
	if (height < item_min_height) {
		height = item_min_height;
	}

	height += tc_v_separation;

	return height;
}

int Tree::get_item_height(TreeItem* p_item) const
{
	if (!p_item->is_visible_in_tree()) {
		return 0;
	}
	int height = compute_item_height(p_item);
	height += tc_v_separation;

	if (!p_item->collapsed) { // If not collapsed, check the children.

		TreeItem* c = p_item->first_child;

		while (c) {
			height += get_item_height(c);

			c = c->next;
		}
	}

	return height;
}

Point2i Tree::convert_rtl_position(const Point2i& p_pos, int p_width) const
{
	if (cache_rtl) {
		return Point2i(get_size().width - p_pos.x - p_width, p_pos.y);
	}
	return p_pos;
}

Point2 Tree::convert_rtl_position(const Point2& p_pos, int p_width) const
{
	if (cache_rtl) {
		return Point2(get_size().width - p_pos.x - p_width, p_pos.y);
	}
	return p_pos;
}

Rect2i Tree::convert_rtl_rect(const Rect2i& p_rect) const
{
	if (cache_rtl) {
		return Rect2i(
			Point2i(get_size().width - p_rect.position.x - p_rect.size.x, p_rect.position.y),
			p_rect.size);
	}
	return p_rect;
}

void Tree::draw_item_rect(const TreeItem::Cell& p_cell, const Rect2i& p_rect, const Color& p_color,
	const Color& p_icon_color, int p_ol_size, const Color& p_ol_color, const RID& p_ci) const
{
	ERR_FAIL_COND(tc_font.is_null());

	Rect2i rect = p_rect;
	Size2 ts = p_cell.text_buf->get_size();
	bool rtl = is_layout_rtl();

	Size2i icon_size;
	if (p_cell.icon.is_valid()) {
		icon_size = _get_cell_icon_size(p_cell);
	}

	int displayed_width = 0;
	if (p_cell.icon.is_valid()) {
		displayed_width =
			MIN(displayed_width + icon_size.width + tc_icon_h_separation, rect.size.width);
	}
	if (displayed_width + ts.width > rect.size.width) {
		ts.width = rect.size.width - displayed_width;
	}
	displayed_width += ts.width;

	int empty_width = rect.size.width - displayed_width;

	switch (p_cell.text_alignment) {
	case HORIZONTAL_ALIGNMENT_FILL:
	case HORIZONTAL_ALIGNMENT_LEFT: {
		if (rtl) {
			rect.position.x += empty_width;
		}
	} break;
	case HORIZONTAL_ALIGNMENT_CENTER:
		rect.position.x += empty_width / 2;
		break;
	case HORIZONTAL_ALIGNMENT_RIGHT:
		if (!rtl) {
			rect.position.x += empty_width;
		}
		break;
	}

	RID ci = p_ci;

	if (rtl) {
		if (ts.width > 0) {
			Point2 draw_pos = rect.position;
			draw_pos.y += Math::floor((rect.size.y - p_cell.text_buf->get_size().y) * 0.5);
			if (p_ol_size > 0 && p_ol_color.a > 0) {
				p_cell.text_buf->draw_outline(ci, draw_pos, p_ol_size, p_ol_color);
			}
			p_cell.text_buf->draw(ci, draw_pos, p_color);
		}
		rect.position.x += ts.width + tc_icon_h_separation;
	}

	if (p_cell.icon.is_valid()) {
		Point2 icon_pos =
			rect.position + Size2i(0, Math::floor((real_t)(rect.size.y - icon_size.y) / 2));
		Rect2i icon_region = (p_cell.icon_region == Rect2i())
								 ? Rect2i(Point2(), p_cell.icon->get_size())
								 : p_cell.icon_region;
		if (icon_size.width > rect.size.width) {
			icon_region.size.width = icon_region.size.width * rect.size.width / icon_size.width;
			icon_size.width = rect.size.width;
		}
		p_cell.draw_icon(ci, icon_pos, icon_size, icon_region, p_icon_color);
		rect.position.x += icon_size.x + tc_icon_h_separation;
	}

	if (!rtl && ts.width > 0) {
		Point2 draw_pos = rect.position;
		draw_pos.y += Math::floor((rect.size.y - p_cell.text_buf->get_size().y) * 0.5);
		if (p_ol_size > 0 && p_ol_color.a > 0) {
			p_cell.text_buf->draw_outline(ci, draw_pos, p_ol_size, p_ol_color);
		}
		p_cell.text_buf->draw(ci, draw_pos, p_color);
	}
}

void Tree::update_item_cache(TreeItem* p_item) const
{
	for (int i = 0; i < p_item->cells.size(); i++) {
		update_item_cell(p_item, i);
	}

	TreeItem* c = p_item->first_child;
	while (c) {
		update_item_cache(c);
		c = c->next;
	}
}

int Tree::_count_selected_items(TreeItem* p_from) const
{
	int count = 0;
	for (int i = 0; i < columns.size(); i++) {
		if (p_from->is_selected(i)) {
			count++;
		}
	}

	for (TreeItem* c = p_from->get_first_child(); c; c = c->get_next()) {
		count += _count_selected_items(c);
	}

	return count;
}

bool Tree::_is_branch_selected(TreeItem* p_from) const
{
	if (p_from->is_any_column_selected()) {
		return true;
	}

	TreeItem* child_item = p_from->get_first_child();
	while (child_item) {
		if (_is_branch_selected(child_item)) {
			return true;
		}
		child_item = child_item->get_next();
	}

	return false;
}

bool Tree::_is_sibling_branch_selected(TreeItem* p_from) const
{
	TreeItem* sibling_item = p_from->get_next();
	while (sibling_item) {
		if (_is_branch_selected(sibling_item)) {
			return true;
		}
		sibling_item = sibling_item->get_next();
	}

	return false;
}

Rect2 Tree::search_item_rect(TreeItem* p_from, TreeItem* p_item) { return Rect2(); }

void Tree::_text_editor_popup_modal_close()
{
	if (popup_edit_committed) {
		return; // Already processed by `LineEdit` / `TextEdit` commit.
	}

	if (popup_editor->get_hide_reason() == Popup::HIDE_REASON_CANCELED) {
		return; // ESC pressed, app focus lost, or forced close from code.
	}

	if (value_editor && value_editor->has_point(value_editor->get_local_mouse_position())) {
		return;
	}

	if (!popup_edited_item) {
		return;
	}

	if (popup_edited_item->is_edit_multiline(popup_edited_item_col) &&
		popup_edited_item->get_cell_mode(popup_edited_item_col) == TreeItem::CELL_MODE_STRING) {
		_apply_multiline_edit();
	}
	else {
		_line_editor_submit(line_editor->get_text());
	}
}

void Tree::_text_editor_gui_input(const InputEvent& p_event)
{
	if (popup_edit_committed) {
		return; // Already processed by `_text_editor_popup_modal_close`.
	}

	if (popup_editor->get_hide_reason() == Popup::HIDE_REASON_CANCELED) {
		return; // ESC pressed, app focus lost, or forced close from code.
	}

	if (p_event.is_action_pressed("ui_text_newline_blank", true)) {
		accept_event();
	}
	else if (p_event.is_action_pressed("ui_text_newline")) {
		bool hide_focus = !text_editor->has_focus(true);
		popup_edit_committed = true; // End edit popup processing.
		popup_editor->hide();
		_apply_multiline_edit(hide_focus);
		accept_event();
	}
}

void Tree::_update_popup_menu(const TreeItem::Cell& p_cell)
{
	if (popup_menu == nullptr) {
		popup_menu = memnew(PopupMenu);
		popup_menu->set_shrink_width(false);
		popup_menu->hide();
		add_child(popup_menu, false, INTERNAL_MODE_FRONT);
	}
}

bool Tree::_scroll(bool p_horizontal, float p_pages)
{
	ScrollBar* scroll = p_horizontal ? (ScrollBar*)h_scroll : (ScrollBar*)v_scroll;

	double prev_value = scroll->get_value();
	scroll->set_value(scroll->get_value() + scroll->get_page() * p_pages);

	bool scroll_happened = scroll->get_value() != prev_value;
	if (scroll_happened) {
		_determine_hovered_item();
	}
	return scroll_happened;
}

Rect2 Tree::_get_scrollbar_layout_rect() const
{
	const Size2 control_size = get_size();
	const Ref<StyleBox> background = tc_panel_style;

	// This is the background stylebox's content rect.
	const real_t width =
		control_size.x - background->get_margin(SIDE_LEFT) - background->get_margin(SIDE_RIGHT);
	const real_t height =
		control_size.y - background->get_margin(SIDE_TOP) - background->get_margin(SIDE_BOTTOM);
	const Rect2 content_rect = Rect2(background->get_offset(), Size2(width, height));

	// Use the stylebox's margins by default. Can be overridden by `scrollbar_margin_*`.
	const real_t top = tc_scrollbar_margin_top < 0 ? content_rect.get_position().y
															: tc_scrollbar_margin_top;
	const real_t right = tc_scrollbar_margin_right < 0
							 ? content_rect.get_end().x
							 : (control_size.x - tc_scrollbar_margin_right);
	const real_t bottom = tc_scrollbar_margin_bottom < 0
							  ? content_rect.get_end().y
							  : (control_size.y - tc_scrollbar_margin_bottom);
	const real_t left = tc_scrollbar_margin_left < 0 ? content_rect.get_position().x
															  : tc_scrollbar_margin_left;

	return Rect2(left, top, right - left, bottom - top);
}

Rect2 Tree::_get_content_rect() const
{
	const Size2 control_size = get_size();
	const Ref<StyleBox> background = tc_panel_style;

	// This is the background stylebox's content rect.
	const real_t width =
		control_size.x - background->get_margin(SIDE_LEFT) - background->get_margin(SIDE_RIGHT);
	const real_t height =
		control_size.y - background->get_margin(SIDE_TOP) - background->get_margin(SIDE_BOTTOM);
	const Rect2 content_rect = Rect2(background->get_offset(), Size2(width, height));

	// Scrollbars won't affect Tree's content rect if they're not visible or placed inside the
	// stylebox margin area.
	const real_t v_size =
		v_scroll->is_visible()
			? (v_scroll->get_bound_minimum_size().x + tc_scrollbar_h_separation)
			: 0;
	const real_t h_size =
		h_scroll->is_visible()
			? (h_scroll->get_bound_minimum_size().y + tc_scrollbar_v_separation)
			: 0;
	const Point2 scroll_begin = _get_scrollbar_layout_rect().get_end() - Vector2(v_size, h_size);
	const Size2 offset = (content_rect.get_end() - scroll_begin).maxf(0);

	return content_rect.grow_individual(0, 0, -offset.x, -offset.y);
}

void Tree::_incr_search_as_needed(const InputEvent& p_event_key)
{
	if (p_event_key.type == InputEventType::KEY && !get_viewport()->is_input_handled()) {
		_do_incr_search(String::chr(p_event_key.key.unicode));
	}
}

void Tree::_on_dropping_unfold_timer_timeout()
{
	if (enable_drag_unfolding && drop_mode_over &&
		(drop_mode_section == 0 || drop_mode_section == 2)) {
		drop_mode_over->set_collapsed(false);
	}
}

void Tree::_reset_drop_mode_over()
{
	drop_mode_over = nullptr;
	if (!dropping_unfold_timer->is_stopped()) {
		dropping_unfold_timer->stop();
	}
}

void Tree::_queue_update_hovered_item()
{
	if (hovered_update_queued) {
		return;
	}
	hovered_update_queued = true;
}

Rect2 Tree::_get_item_focus_rect(const TreeItem* p_item) const
{
	Rect2 rect;
	if (select_mode == SELECT_ROW) {
		rect = p_item->cells[selected_col].focus_rect;
	}
	else {
		rect = p_item->focus_rect;
	}
	return rect;
}

bool Tree::is_editing() { return popup_editor->is_visible(); }

void Tree::set_editor_selection(
	int p_from_line, int p_to_line, int p_from_column, int p_to_column, int p_caret)
{
	if (p_from_column == -1 || p_to_column == -1) {
		line_editor->select(p_from_line, p_to_line);
	}
	else {
		text_editor->select(p_from_line, p_from_column, p_to_line, p_to_column, p_caret);
	}
}

Size2 Tree::get_internal_min_size() const
{
	Size2i size;
	if (root) {
		size.height += get_item_height(root);
	}
	for (int i = 0; i < columns.size(); i++) {
		size.width += get_column_minimum_width(i);
	}

	return size;
}

int Tree::_get_title_button_height() const
{
	ERR_FAIL_COND_V(tc_tb_font.is_null() || tc_title_button.is_null(), 0);
	int h = 0;
	if (show_column_titles) {
		for (int i = 0; i < columns.size(); i++) {
			h = MAX(h, std::get<9>(columns[i])->get_size().y +
						   tc_title_button->get_minimum_size().height);
		}
	}
	return h;
}

void Tree::_check_item_accessibility(
	TreeItem* p_item, PackedStringArray& r_warnings, int& r_row) const
{
	for (int i = 0; i < p_item->cells.size(); i++) {
		const TreeItem::Cell& cell = p_item->cells[i];
		if (cell.description.strip_edges().is_empty() && cell.text.strip_edges().is_empty()) {
			r_warnings.push_back(vformat(
				RTR("Cell %d x %d: either text or alternative text must not be empty."), r_row, i));
		}
		for (int j = 0; j < cell.buttons.size(); j++) {
			if (std::get<6>(cell.buttons[j]).strip_edges().is_empty()) {
				r_warnings.push_back(vformat(
					RTR("Button %d in %d x %d: alternative text must not be empty."), j, r_row, i));
			}
		}
	}
	r_row++;

	// Children.
	if (!p_item->collapsed) {
		TreeItem* c = p_item->first_child;
		while (c) {
			_check_item_accessibility(c, r_warnings, r_row);
			c = c->next;
		}
	}
}

PackedStringArray Tree::get_accessibility_configuration_warnings() const
{
	PackedStringArray warnings = Control::get_accessibility_configuration_warnings();

	if (root) {
		int row = 1;
		_check_item_accessibility(root, warnings, row);
	}

	return warnings;
}

RID Tree::get_focused_accessibility_element() const
{
	if (selected_item) {
		if (selected_col >= 0) {
			if (selected_button >= 0) {
				return std::get<0>(selected_item->cells[selected_col]
					.buttons[selected_button]);
			}
			else {
				return selected_item->cells[selected_col].accessibility_cell_element;
			}
		}
		else {
			return selected_item->accessibility_row_element;
		}
	}
	else {
		return get_accessibility_element();
	}
}

void Tree::_accessibility_clean_info(TreeItem* p_item)
{
	p_item->accessibility_row_element = RID();
	for (TreeItem::Cell& cell : p_item->cells) {
		cell.accessibility_cell_element = RID();
		for (TreeItem::Cell::Button& btn : cell.buttons) {
			std::get<0>(btn) = RID();
		}
	}

	// Children.
	TreeItem* c = p_item->first_child;
	while (c) {
		_accessibility_clean_info(c);
		c = c->next;
	}
}

void Tree::_accessibility_update_item(Point2& r_ofs, TreeItem* p_item, int& r_row, int p_level)
{
	// Row.
	if ((p_item != root || !hide_root) && p_item->is_visible()) {
		if (p_item->accessibility_row_element.is_null()) {
			p_item->accessibility_row_element =
				AccessibilityServer::create_sub_element(
					accessibility_scroll_element,
					AccessibilityServerEnums::AccessibilityRole::ROLE_TREE_ITEM);
			p_item->accessibility_row_dirty = true;
		}

		AccessibilityServer::update_set_table_row_index(
			p_item->accessibility_row_element, r_row);
		AccessibilityServer::update_set_list_item_level(
			p_item->accessibility_row_element, p_level);
		AccessibilityServer::update_set_list_item_expanded(
			p_item->accessibility_row_element, !p_item->collapsed);
		AccessibilityServer::update_set_flag(p_item->accessibility_row_element,
			AccessibilityServerEnums::AccessibilityFlags::FLAG_HIDDEN,
			!(p_item->visible && !p_item->parent_visible_in_tree));

		AccessibilityServer::update_set_list_item_selected(
			p_item->accessibility_row_element, selected_item == p_item);
		if (p_item == root && is_root_hidden()) {
			AccessibilityServer::update_set_flag(p_item->accessibility_row_element,
				AccessibilityServerEnums::AccessibilityFlags::FLAG_HIDDEN, true);
		}
		Transform2D row_xform;
		row_xform.set_origin(r_ofs);
		AccessibilityServer::update_set_transform(
			p_item->accessibility_row_element, row_xform);

		Size2 item_size = Size2(get_size().width, compute_item_height(p_item));
		AccessibilityServer::update_set_bounds(
			p_item->accessibility_row_element, Rect2(Vector2(), item_size));

		if (p_item->accessibility_row_dirty) {
			// Cells.
			int col_offset = 0;
			for (int i = 0; i < p_item->cells.size(); i++) {
				TreeItem::Cell& cell = p_item->cells.write[i];

				if (cell.accessibility_cell_element.is_null()) {
					cell.accessibility_cell_element =
						AccessibilityServer::create_sub_element(
							p_item->accessibility_row_element,
							AccessibilityServerEnums::AccessibilityRole::ROLE_CELL);
				}

				float cw = get_column_width(i);

				AccessibilityServer::update_set_table_cell_position(
					cell.accessibility_cell_element, r_row, i);
				AccessibilityServer::update_set_list_item_selected(
					cell.accessibility_cell_element, cell.selected);
				if (cell.description.is_empty()) {
					AccessibilityServer::update_set_name(
						cell.accessibility_cell_element, cell.xl_text);
				}
				else {
					AccessibilityServer::update_set_name(
						cell.accessibility_cell_element, cell.description);
				}

				AccessibilityServer::update_set_text_align(
					cell.accessibility_cell_element, cell.text_alignment);
				AccessibilityServer::update_set_flag(
					cell.accessibility_cell_element,
					AccessibilityServerEnums::AccessibilityFlags::FLAG_HIDDEN,
					!(p_item->visible && !p_item->parent_visible_in_tree));
				AccessibilityServer::update_set_flag(
					cell.accessibility_cell_element,
					AccessibilityServerEnums::AccessibilityFlags::FLAG_READONLY, !cell.editable);
				AccessibilityServer::update_set_tooltip(
					cell.accessibility_cell_element, cell.tooltip);
				switch (cell.mode) {
				case TreeItem::CELL_MODE_STRING: {
					AccessibilityServer::update_set_value(
						cell.accessibility_cell_element, cell.xl_text);
				} break;
				case TreeItem::CELL_MODE_CHECK: {
					AccessibilityServer::update_set_checked(
						cell.accessibility_cell_element, cell.checked);
				} break;
				case TreeItem::CELL_MODE_RANGE: {
					AccessibilityServer::update_set_num_value(
						cell.accessibility_cell_element, cell.val);
					AccessibilityServer::update_set_num_range(
						cell.accessibility_cell_element, cell.min, cell.max);
					if (cell.step > 0) {
						AccessibilityServer::update_set_num_step(
							cell.accessibility_cell_element, cell.step);
					}
					else {
						AccessibilityServer::update_set_num_step(
							cell.accessibility_cell_element, 1);
					}
				} break;
				case TreeItem::CELL_MODE_ICON: {
					// NOP
				} break;
				case TreeItem::CELL_MODE_CUSTOM: {
				} break;
				}
				AccessibilityServer::update_set_background_color(
					cell.accessibility_cell_element, cell.color);
				AccessibilityServer::update_set_foreground_color(
					cell.accessibility_cell_element, cell.bg_color);

				AccessibilityServer::update_set_bounds(
					cell.accessibility_cell_element,
					Rect2(Point2(col_offset, 0), Size2(cw, item_size.y)));

				Vector2 ofst = Vector2(col_offset + cw, 0);
				for (int j = cell.buttons.size() - 1; j >= 0; j--) {
					if (std::get<0>(cell.buttons[j]).is_null()) {
						std::get<0>(cell.buttons.write[j]) =
							AccessibilityServer::create_sub_element(
								cell.accessibility_cell_element,
								AccessibilityServerEnums::AccessibilityRole::ROLE_BUTTON);
					}

					AccessibilityServer::update_set_flag(
						std::get<0>(cell.buttons[j]),
						AccessibilityServerEnums::AccessibilityFlags::FLAG_DISABLED,
						std::get<2>(cell.buttons[j]));
					AccessibilityServer::update_set_tooltip(
						std::get<0>(cell.buttons[j]), std::get<5>(cell.buttons[j]));
					if (std::get<6>(cell.buttons[j]).is_empty()) {
						AccessibilityServer::update_set_name(
							std::get<0>(cell.buttons[j]), std::get<5>(cell.buttons[j]));
					}
					else {
						AccessibilityServer::update_set_name(
							std::get<0>(cell.buttons[j]),
							std::get<6>(cell.buttons[j]));
					}

					Ref<Texture2D> b = std::get<3>(cell.buttons[j]);
					Size2 b_size = b->get_size() + tc_button_pressed->get_minimum_size();
					ofst.x -= b_size.x;

					AccessibilityServer::update_set_bounds(
						std::get<0>(cell.buttons[j]), Rect2(ofst, b_size));
				}
				col_offset += cw;
			}
		}

		r_ofs.y += item_size.y;
		r_ofs.y += tc_v_separation;

		p_item->accessibility_row_dirty = false;
		r_row++;
	}

	// Children.
	if (!p_item->collapsed) {
		TreeItem* c = p_item->first_child;
		while (c) {
			_accessibility_update_item(r_ofs, c, r_row, p_level + 1);
			c = c->next;
		}
	}
}

void Tree::set_self_modulate(const Color& p_self_modulate)
{
	if (get_self_modulate() == p_self_modulate) {
		return;
	}

	CanvasItem::set_self_modulate(p_self_modulate);
	Renderer::canvas_item_set_self_modulate(header_ci, p_self_modulate);
	Renderer::canvas_item_set_self_modulate(last_sticky_ci, p_self_modulate);
	Renderer::canvas_item_set_self_modulate(content_ci, p_self_modulate);
	Renderer::canvas_item_set_self_modulate(custom_ci, p_self_modulate);
	Renderer::canvas_item_set_self_modulate(stylebox_ci, p_self_modulate);
}

void Tree::_update_all()
{
	cache_font_height = tc_font->get_height(tc_font_size);
	for (int i = 0; i < columns.size(); i++) {
		update_column(i);
	}
	if (root) {
		update_item_cache(root);
	}
}

Size2 Tree::get_minimum_size() const
{
	Vector2 min_size = Vector2(0, _get_title_button_height());

	if (tc_panel_style.is_valid()) {
		min_size += tc_panel_style->get_minimum_size();
	}

	Vector2 content_min_size = get_internal_min_size();
	if (h_scroll_enabled) {
		content_min_size.x = 0;
		min_size.y += h_scroll->get_bound_minimum_size().height;
	}
	if (v_scroll_enabled) {
		min_size.x += v_scroll->get_bound_minimum_size().width;
		content_min_size.y = 0;
	}

	return min_size + content_min_size;
}

TreeItem* Tree::create_item(TreeItem* p_parent, int p_index)
{
	ERR_FAIL_COND_V_MSG(
		blocked > 0, nullptr, "The tree cannot create items during mouse selection events.");

	TreeItem* ti = nullptr;

	if (p_parent) {
		ERR_FAIL_COND_V_MSG(
			p_parent->tree != this, nullptr, "A different tree owns the given parent");
		ti = p_parent->create_child(p_index);
	}
	else {
		if (!root) {
			// No root exists, make the given item the new root.
			ti = memnew(TreeItem(this));
			ERR_FAIL_NULL_V(ti, nullptr);
			ti->cells.resize(columns.size());
			ti->is_root = true;
			root = ti;
		}
		else {
			// Root exists, append or insert to root.
			ti = create_item(root, p_index);
		}
	}
	_queue_update_hovered_item();
	queue_accessibility_update();
	return ti;
}

TreeItem* Tree::get_root() const { return root; }

TreeItem* Tree::get_last_item() const
{
	TreeItem* last = root;
	while (last && last->last_child && !last->collapsed) {
		last = last->last_child;
	}

	return last;
}

void Tree::set_select_mode(SelectMode p_mode) { select_mode = p_mode; }

Tree::SelectMode Tree::get_select_mode() const { return select_mode; }

bool Tree::is_anything_selected() { return (selected_item != nullptr); }

bool Tree::is_root_hidden() const { return hide_root; }

bool Tree::is_column_expanding(int p_column) const
{
	ERR_FAIL_INDEX_V(p_column, columns.size(), false);

	return std::get<3>(columns[p_column]);
}

int Tree::get_column_expand_ratio(int p_column) const
{
	ERR_FAIL_INDEX_V(p_column, columns.size(), 1);

	return std::get<2>(columns[p_column]);
}

bool Tree::is_column_clipping_content(int p_column) const
{
	ERR_FAIL_INDEX_V(p_column, columns.size(), false);

	return std::get<4>(columns[p_column]);
}

TreeItem* Tree::get_selected() const { return selected_item; }

void Tree::set_selected(TreeItem* p_item, int p_column)
{
	ERR_FAIL_INDEX(p_column, columns.size());
	ERR_FAIL_NULL(p_item);
	ERR_FAIL_COND_MSG(p_item->get_tree() != this,
		"The provided TreeItem does not belong to this Tree. Ensure that the TreeItem is a part of "
		"the Tree before setting it as selected.");

	select_single_item(p_item, get_root(), p_column);
}

int Tree::get_selected_column() const { return selected_col; }

TreeItem* Tree::get_edited() const { return edited_item; }

int Tree::get_edited_column() const { return edited_col; }

TreeItem* Tree::get_next_selected(TreeItem* p_item)
{
	if (!root) {
		return nullptr;
	}

	while (true) {
		if (!p_item) {
			p_item = root;
		}
		else {
			if (p_item->first_child) {
				p_item = p_item->first_child;

			}
			else if (p_item->next) {
				p_item = p_item->next;
			}
			else {
				while (!p_item->next) {
					p_item = p_item->parent;
					if (p_item == nullptr) {
						return nullptr;
					}
				}

				p_item = p_item->next;
			}
		}

		for (int i = 0; i < columns.size(); i++) {
			if (p_item->cells[i].selected) {
				return p_item;
			}
		}
	}

	return nullptr;
}

int Tree::get_column_minimum_width(int p_column) const
{
	ERR_FAIL_INDEX_V(p_column, columns.size(), -1);

	if (std::get<13>(columns[p_column])) {
		// Use the custom minimum width.
		int min_width = std::get<1>(columns[p_column]);

		// Check if the visible title of the column is wider.
		if (show_column_titles) {
			const float padding = tc_title_button->get_margin(SIDE_LEFT) +
								  tc_title_button->get_margin(SIDE_RIGHT);
			min_width = MAX(tc_font
									->get_string_size(std::get<7>(columns[p_column]),
										HORIZONTAL_ALIGNMENT_LEFT, -1, tc_font_size)
									.width +
								padding,
				min_width);
		}

		if (root && !std::get<4>(columns[p_column])) {
			int depth = 1;

			TreeItem* last = nullptr;
			TreeItem* first = hide_root ? root->get_next_visible() : root;
			for (TreeItem* item = first; item; last = item, item = item->get_next_visible()) {
				// Get column indentation.
				int indent;
				if (p_column == 0) {
					if (last) {
						if (item->parent == last) {
							depth += 1;
						}
						else if (item->parent != last->parent) {
							depth = hide_root ? 0 : 1;
							for (TreeItem* iter = item->parent; iter; iter = iter->parent) {
								depth += 1;
							}
						}
					}
					indent = tc_item_margin * depth;
				}
				else {
					indent = tc_h_separation;
				}

				// Get the item minimum size.
				Size2 item_size = item->get_minimum_size(p_column);
				item_size.width += indent;

				// Check if the item is wider.
				min_width = MAX(min_width, item_size.width);
			}
		}

		std::get<12>(const_cast<Vector<ColumnInfo>&>(columns).write[p_column]) = min_width;
		std::get<13>(const_cast<Vector<ColumnInfo>&>(columns).write[p_column]) = false;
	}

	return std::get<12>(columns[p_column]);
}

int Tree::get_column_width(int p_column) const
{
	ERR_FAIL_INDEX_V(p_column, columns.size(), -1);

	int column_width = get_column_minimum_width(p_column);

	if (std::get<3>(columns[p_column])) {
		int expand_area = _get_content_rect().size.width;
		int expanding_total = 0;

		for (int i = 0; i < columns.size(); i++) {
			expand_area -= get_column_minimum_width(i);
			if (std::get<3>(columns[i])) {
				expanding_total += std::get<2>(columns[i]);
			}
		}

		if (expand_area >= expanding_total && expanding_total > 0) {
			column_width += expand_area * std::get<2>(columns[p_column]) / expanding_total;
		}
	}

	return column_width;
}

void Tree::propagate_set_columns(TreeItem* p_item)
{
	p_item->cells.resize(columns.size());
	p_item->accessibility_row_dirty = true;
	for (TreeItem::Cell& cell : p_item->cells) {
		if (cell.accessibility_cell_element.is_valid()) {
			AccessibilityServer::free_element(cell.accessibility_cell_element);
			cell.accessibility_cell_element = RID();
		}
		for (TreeItem::Cell::Button& btn : cell.buttons) {
			if (std::get<0>(btn).is_valid()) {
				AccessibilityServer::free_element(
					std::get<0>(btn));
				std::get<0>(btn) = RID();
			}
		}
	}

	TreeItem* c = p_item->get_first_child();
	while (c) {
		propagate_set_columns(c);
		c = c->next;
	}
}

int Tree::get_columns() const { return columns.size(); }

Rect2 Tree::get_custom_popup_rect() const { return custom_popup_rect; }

int Tree::get_item_offset(TreeItem* p_item) const
{
	TreeItem* it = root;
	int ofs = _get_title_button_height();
	if (!it) {
		return 0;
	}

	while (true) {
		if (it == p_item) {
			return ofs;
		}

		if ((it != root || !hide_root) && it->is_visible_in_tree()) {
			ofs += compute_item_height(it);
			ofs += tc_v_separation;
		}

		if (it->first_child && !it->collapsed) {
			it = it->first_child;

		}
		else if (it->next) {
			it = it->next;
		}
		else {
			while (!it->next) {
				it = it->parent;
				if (it == nullptr) {
					return 0;
				}
			}

			it = it->next;
		}
	}

	return -1; // Not found.
}

void Tree::ensure_cursor_is_visible()
{
	if (!is_inside_tree()) {
		return;
	}
	if (!selected_item || (selected_col == -1)) {
		return; // Nothing under cursor.
	}

	// Note: Code below similar to `Tree::scroll_to_item()`, in case of bug fix both.
	const Size2 area_size = _get_content_rect().size;

	double delta_v = 0;
	int y_offset = get_item_offset(selected_item);
	if (y_offset != -1) {
		const int tbh = _get_title_button_height();
		y_offset -= tbh;

		bool selected_is_sticky = false;
		for (TreeItem* item : sticky_list) {
			if (selected_item == item) {
				y_offset -= item->sticky_offset.y;
				selected_is_sticky = true;
				break;
			}
		}

		if (!selected_is_sticky) {
			y_offset -= sticky_stack_end;
		}

		const int cell_h = compute_item_height(selected_item) + tc_v_separation;
		int screen_h = area_size.height - tbh - sticky_stack_end;

		if (cell_h > screen_h) { // Screen size is too small, maybe it was not resized yet.
			delta_v = y_offset - v_scroll->get_value();
			v_scroll->set_value(y_offset);
		}
		else if (y_offset + cell_h > v_scroll->get_value() + screen_h) {
			delta_v = y_offset - screen_h + cell_h - v_scroll->get_value();
			scroll_pending++;
		}
		else if (y_offset < v_scroll->get_value()) {
			delta_v = y_offset - v_scroll->get_value();
			v_scroll->set_value(y_offset);
		}
	}

	double delta_h = 0;
	if (select_mode != SELECT_ROW) { // Cursor always at column 0 in this mode.
		int x_offset = 0;
		for (int i = 0; i < selected_col; i++) {
			x_offset += get_column_width(i);
		}

		const int cell_w = get_column_width(selected_col);
		const int screen_w = area_size.width;

		if (cell_w > screen_w) {
			delta_h = x_offset - h_scroll->get_value();
			scroll_pending++;
			h_scroll->set_value(x_offset);
		}
		else if (x_offset + cell_w > h_scroll->get_value() + screen_w) {
			delta_h = x_offset - screen_w + cell_w - h_scroll->get_value();
			scroll_pending++;
		}
		else if (x_offset < h_scroll->get_value()) {
			delta_h = x_offset - h_scroll->get_value();
			h_scroll->set_value(x_offset);
		}
	}

	// Move focus_rect.
	if (select_mode == SELECT_ROW) {
		Rect2 r = selected_item->cells[selected_col].focus_rect;
		r.position -= Vector2(delta_h, delta_v);
		selected_item->cells.write[selected_col].focus_rect = r;
	}
	else {
		Rect2 r = selected_item->focus_rect;
		r.position -= Vector2(delta_h, delta_v);
		selected_item->focus_rect = r;
	}

	queue_accessibility_update();
}

int Tree::get_pressed_button() const { return pressed_button; }

Rect2 Tree::get_item_rect(TreeItem* p_item, int p_column, int p_button) const
{
	ERR_FAIL_NULL_V(p_item, Rect2());
	ERR_FAIL_COND_V(p_item->tree != this, Rect2());
	if (p_column != -1) {
		ERR_FAIL_INDEX_V(p_column, columns.size(), Rect2());
	}
	if (p_button != -1) {
		ERR_FAIL_COND_V(p_column == -1, Rect2()); // Pass a column if you want to pass a button.
		ERR_FAIL_INDEX_V(p_button, p_item->cells[p_column].buttons.size(), Rect2());
	}

	int ofs = get_item_offset(p_item);
	int height = compute_item_height(p_item) + tc_v_separation;
	Rect2 r;
	r.position.y = ofs - tc_offset.y + tc_panel_style->get_offset().y;
	r.size.height = height;
	bool rtl = is_layout_rtl();
	const Rect2 content_rect = _get_content_rect();

	if (p_column == -1) {
		r.position.x = 0;
		r.size.x = get_size().width;
	}
	else {
		int accum = 0;
		for (int i = 0; i < p_column; i++) {
			accum += get_column_width(i);
		}
		r.position.x =
			(rtl) ? get_size().x - (accum - tc_offset.x) - get_column_width(p_column) -
						tc_panel_style->get_margin(SIDE_LEFT)
				  : accum - tc_offset.x + tc_panel_style->get_margin(SIDE_LEFT);
		r.size.x = get_column_width(p_column);
		if (p_button != -1) {
			// RTL direction support for button rect is different due to buttons not
			// having same behavior as they do in LTR when tree is scrolled.
			const TreeItem::Cell& c = p_item->cells[p_column];
			Vector2 ofst =
				Vector2(r.position.x + r.size.x + tc_button_margin, r.position.y);

			// Compute total width of buttons block including spacings.
			int buttons_width = 0;
			for (int j = c.buttons.size() - 1; j >= 0; j--) {
				Ref<Texture2D> b = std::get<3>(c.buttons[j]);
				Size2 size = b->get_size() + tc_button_pressed->get_minimum_size();
				buttons_width += size.width + tc_button_margin;
			}
			for (int j = c.buttons.size() - 1; j >= 0; j--) {
				Ref<Texture2D> b = std::get<3>(c.buttons[j]);
				Size2 size = b->get_size() + tc_button_pressed->get_minimum_size();
				ofst.x -= size.x + tc_button_margin;

				if (rtl) {
					if (j == p_button) {
						return Rect2(r.position, Size2(size.x, r.size.y));
					}
					r.position.x += size.x + tc_button_margin;
					continue;
				}

				if (j == p_button) {
					float content_rect_end_x = content_rect.position.x + content_rect.size.width;
					if (r.position.x + r.size.x < content_rect_end_x) {
						return Rect2(ofst, Size2(size.x, r.size.y));
					}
					// Button block can be outside of `content_rect`.
					if (content_rect_end_x - (r.position.x + tc_h_separation) <
						buttons_width) {
						return Rect2(
							r.position +
								Point2(tc_h_separation +
										   (buttons_width - ((r.position.x + r.size.x) - ofst.x)),
									0),
							Size2(size.x, r.size.y));
					}

					return Rect2(ofst - Vector2((r.position.x + r.size.x) - content_rect_end_x, 0),
						Size2(size.x, r.size.y));
				}
			}
		}
	}

	return r;
}

bool Tree::are_column_titles_visible() const { return show_column_titles; }

String Tree::get_column_title(int p_column) const
{
	ERR_FAIL_INDEX_V(p_column, columns.size(), "");
	return std::get<6>(columns[p_column]);
}

void Tree::set_column_title_tooltip_text(int p_column, const String& p_tooltip)
{
	ERR_FAIL_INDEX(p_column, columns.size());
	std::get<5>(columns.write[p_column]) = p_tooltip;
}

String Tree::get_column_title_tooltip_text(int p_column) const
{
	ERR_FAIL_INDEX_V(p_column, columns.size(), "");
	return std::get<5>(columns[p_column]);
}

HorizontalAlignment Tree::get_column_title_alignment(int p_column) const
{
	ERR_FAIL_INDEX_V(p_column, columns.size(), HorizontalAlignment::HORIZONTAL_ALIGNMENT_CENTER);
	return std::get<8>(columns[p_column]);
}

Control::TextDirection Tree::get_column_title_direction(int p_column) const
{
	ERR_FAIL_INDEX_V(p_column, columns.size(), TEXT_DIRECTION_INHERITED);
	return std::get<11>(columns[p_column]);
}

String Tree::get_column_title_language(int p_column) const
{
	ERR_FAIL_INDEX_V(p_column, columns.size(), "");
	return std::get<10>(columns[p_column]);
}

Point2 Tree::get_scroll() const
{
	Point2 ofs;
	if (h_scroll->is_visible_in_tree()) {
		ofs.x = h_scroll->get_value();
	}
	if (v_scroll->is_visible_in_tree()) {
		ofs.y = v_scroll->get_value();
	}
	return ofs;
}

bool Tree::is_h_scroll_enabled() const { return h_scroll_enabled; }

bool Tree::is_v_scroll_enabled() const { return v_scroll_enabled; }

Tree::ScrollHintMode Tree::get_scroll_hint_mode() const { return scroll_hint_mode; }

bool Tree::is_scroll_hint_tiled() { return tile_scroll_hint; }

TreeItem* Tree::_search_item_text(
	TreeItem* p_at, const String& p_find, int* r_col, bool p_selectable, bool p_backwards)
{
	TreeItem* from = p_at;
	TreeItem* loop = nullptr; // Safe-guard against infinite loop.

	while (p_at) {
		for (int i = 0; i < columns.size(); i++) {
			if (p_at->get_text(i).findn(p_find) == 0 && (!p_selectable || p_at->is_selectable(i))) {
				if (r_col) {
					*r_col = i;
				}
				return p_at;
			}
		}

		if (p_backwards) {
			p_at = p_at->get_prev_visible(true);
		}
		else {
			p_at = p_at->get_next_visible(true);
		}

		if ((p_at) == from) {
			break;
		}

		if (!loop) {
			loop = p_at;
		}
		else if (loop == p_at) {
			break;
		}
	}

	return nullptr;
}

TreeItem* Tree::search_item_text(const String& p_find, int* r_col, bool p_selectable)
{
	TreeItem* from = get_selected();

	if (!from) {
		from = root;
	}
	if (!from) {
		return nullptr;
	}

	return _search_item_text(from->get_next_visible(true), p_find, r_col, p_selectable);
}

TreeItem* Tree::get_item_with_text(const String& p_find) const
{
	for (TreeItem* current = root; current; current = current->get_next_visible()) {
		for (int i = 0; i < columns.size(); i++) {
			if (current->get_text(i) == p_find) {
				return current;
			}
		}
	}
	return nullptr;
}

void Tree::_do_incr_search(const String& p_add)
{
	uint64_t time = OS::get_ticks_usec() / 1000; // Convert to msec.
	uint64_t diff = time - last_keypress;
	if (diff >
		uint64_t(GLOBAL_GET_CACHED(uint64_t, "gui/timers/incremental_search_max_interval_msec"))) {
		incr_search = p_add;
	}
	else if (incr_search != p_add) {
		incr_search += p_add;
	}

	last_keypress = time;
	int col;
	TreeItem* item = search_item_text(incr_search, &col, true);
	if (!item) {
		return;
	}

	if (select_mode == SELECT_MULTI) {
		item->set_as_cursor(col);
	}
	else {
		item->select(col);
	}
	ensure_cursor_is_visible();
}

TreeItem* Tree::_find_item_at_pos(TreeItem* p_item, const Point2& p_pos, int& r_column,
	int& r_height, int& r_section, bool p_sticky_check) const
{
	r_column = -1;
	r_height = 0;
	r_section = COLUMN_NOT_FOUND;

	if (!root) {
		return nullptr;
	}

	if (p_sticky_check) {
		Point2 relative_pos = p_pos - tc_offset;
		for (TreeItem* item : sticky_list) {
			if (item && relative_pos.y >= item->sticky_offset.y &&
				relative_pos.y < item->sticky_offset.y + item->cached_label_height) {
				item = _find_item_at_pos(item, relative_pos - Point2(0, item->cached_start),
					r_column, r_height, r_section, false);
				return item;
			}
		}
	}

	Point2 pos = p_pos;

	// Calculate target parent based on horizontal mouse position.
	int indent_width = tc_item_margin;
	int target_depth =
		MAX(0, (p_pos.x / indent_width) + 1); // +1 to overlap with relationship lines.
	int current_item_depth = 0;
	for (TreeItem* depth_parent = p_item->get_parent(); depth_parent;
		 depth_parent = depth_parent->get_parent()) {
		if (depth_parent == root && hide_root) {
			break;
		}
		current_item_depth++;
	}

	if (drop_mode_flags && drop_mode_flags != DROP_MODE_ON_ITEM) {
		// Clamp maximum depth to current item's depth.
		target_depth = MIN(target_depth, current_item_depth);
	}
	else if (drop_mode_flags == DROP_MODE_ON_ITEM) {
		// Ignore indent space and always target items directly.
		target_depth = current_item_depth;
	}

	bool is_at_target_depth = (drop_mode_flags && current_item_depth == target_depth);

	if ((root != p_item || !hide_root) && p_item->is_visible_in_tree()) {
		r_height = compute_item_height(p_item) + tc_v_separation;

		bool within_vertical_bounds = (pos.y < r_height);

		if (within_vertical_bounds) {
			bool skip_item = false;
			if (drop_mode_flags && current_item_depth != target_depth) {
				// Skip items not at target depth.
				skip_item = true;
			}

			if (!skip_item) {
				int item_content_start_x = current_item_depth * tc_item_margin;
				if (!p_item->first_child) {
					item_content_start_x +=
						((p_item->disable_folding || hide_folding) ? tc_h_separation
																   : tc_item_margin);
				}
				bool over_content_area = (p_pos.x >= item_content_start_x);

				bool item_allows_drop = p_item->is_accepting_children();
				bool parent_allows_drop =
					p_item->get_parent() && p_item->get_parent()->is_accepting_children();

				if (drop_mode_flags == DROP_MODE_ON_ITEM) {
					// When only on item drops are allowed.
					r_section = item_allows_drop ? 0 : COLUMN_NOT_FOUND;
				}
				else if (drop_mode_flags == DROP_MODE_INBETWEEN) {
					// When only sibling drops are allowed.
					if (parent_allows_drop) {					   // Parent must accept children.
						r_section = pos.y < r_height / 2 ? -1 : 1; // Above or below.
					}
					else {
						r_section = COLUMN_NOT_FOUND;
					}
				}
				else if (drop_mode_flags) {
					// When either are allowed, section is determined by cursor position.
					if (!over_content_area) {
						// In indent space.
						if (pos.y < r_height / 2 && current_item_depth > 0) {
							r_section =
								parent_allows_drop ? -1 : COLUMN_NOT_FOUND; // Sibling above.
						}
						else {
							r_section = parent_allows_drop ? 1 : COLUMN_NOT_FOUND; // Sibling below.
						}
					}
					else if (pos.y < r_height / 4) {
						// Near top edge.
						bool item_can_have_siblings =
							(p_item != root) &&
							(current_item_depth > 0 || hide_root); // Disqualify root.
						if (item_can_have_siblings) {
							r_section =
								parent_allows_drop ? -1 : COLUMN_NOT_FOUND; // Sibling above.
						}
						else {
							r_section =
								item_allows_drop
									? 0
									: COLUMN_NOT_FOUND; // On root, or as last child of root.
						}
					}
					else if (pos.y >= r_height * 3 / 4) {
						// Near bottom edge.
						if (p_item->first_child && item_allows_drop) {
							r_section = 2; // As first child.
						}
						else {
							r_section = parent_allows_drop ? 1 : COLUMN_NOT_FOUND; // Sibling below.
						}
					}
					else {
						// Middle zone.
						if (item_allows_drop) {
							r_section = 0; // On item, or as last child.
						}
						else if (parent_allows_drop) {
							r_section = pos.y < r_height / 2 ? -1 : 1; // Above or below as sibling.
						}
						else {
							r_section = COLUMN_NOT_FOUND;
						}
					}
				}
				else {
					r_section = 0;
				}

				for (int i = 0; i < columns.size(); i++) {
					int col_width = get_column_width(i);

					if (p_item->cells[i].expand_right) {
						int plus = 1;
						while (i + plus < columns.size() && !p_item->cells[i + plus].editable &&
							   p_item->cells[i + plus].mode == TreeItem::CELL_MODE_STRING &&
							   p_item->cells[i + plus].text.is_empty() &&
							   p_item->cells[i + plus].icon.is_null() &&
							   p_item->cells[i + plus].buttons.is_empty()) {
							col_width += tc_h_separation;
							col_width += get_column_width(i + plus);
							plus++;
						}
					}

					if (pos.x < col_width) {
						r_column = i;
						return p_item;
					}
					pos.x -= col_width;
				}
				return nullptr;
			}
		}
		else {
			pos.y -= r_height;
		}
	}
	else {
		r_height = 0;
	}

	if (p_item->is_collapsed() || !p_item->is_visible_in_tree()) {
		return nullptr; // Do not try children, it's collapsed.
	}

	TreeItem* n = p_item->get_first_child();
	while (n) {
		int ch;
		TreeItem* r = _find_item_at_pos(n, pos, r_column, ch, r_section, false);
		pos.y -= ch;
		r_height += ch;
		if (r) {
			return r;
		}
		n = n->get_next();
	}

	// Fallback: if in drop mode, at target depth, and mouse is below all nodes (pos.y is now
	// negative after subtracting all children).
	if (drop_mode_flags && is_at_target_depth && (root != p_item || !hide_root) &&
		p_item->is_visible_in_tree() && pos.y < 0) {
		// Dropping below the last item at specified depth level.
		if (!p_item->get_parent() || !p_item->get_parent()->is_accepting_children()) {
			return nullptr;
		}
		r_section = 1;

		Point2 col_pos = p_pos;
		for (int i = 0; i < columns.size(); i++) {
			int col_width = get_column_width(i);

			if (p_item->cells[i].expand_right) {
				int plus = 1;
				while (i + plus < columns.size() && !p_item->cells[i + plus].editable &&
					   p_item->cells[i + plus].mode == TreeItem::CELL_MODE_STRING &&
					   p_item->cells[i + plus].text.is_empty() &&
					   p_item->cells[i + plus].icon.is_null() &&
					   p_item->cells[i + plus].buttons.is_empty()) {
					col_width += tc_h_separation;
					col_width += get_column_width(i + plus);
					plus++;
				}
			}

			if (col_pos.x < col_width) {
				r_column = i;
				return p_item;
			}
			col_pos.x -= col_width;
		}
	}

	return nullptr;
}

void Tree::_find_button_at_pos(
	const Point2& p_pos, TreeItem*& r_item, int& r_column, int& r_index, int& r_section) const
{
	// When on a button, `r_index` is valid.
	// When on an item, both `r_item` and `r_column` are valid.
	// Otherwise, all output arguments are invalid.
	r_item = nullptr;
	r_column = -1;
	r_index = -1;
	r_section = -1;

	if (!root) {
		return;
	}

	Point2 pos = p_pos;
	if (cache_rtl) {
		pos.x = get_size().width - pos.x - 1;
	}
	Point2 margin_offset = tc_panel_style->get_offset();
	pos -= margin_offset;
	pos.y -= _get_title_button_height();
	if (pos.y + margin_offset.y < 0) {
		return;
	}
	pos += tc_offset; // Scrolling.

	int x_limit = _get_content_rect().size.x + tc_offset.width;

	if (pos.x > x_limit) {
		// Inside the scroll area.
		return;
	}

	int col, h, section;
	TreeItem* it = _find_item_at_pos(root, pos, col, h, section);
	if (!it) {
		return;
	}

	r_item = it;
	r_column = col;
	r_section = section;

	const TreeItem::Cell& c = it->cells[col];
	if (c.buttons.is_empty()) {
		return;
	}

	// Search the button index.
	r_index = _find_column_and_button_at_pos(pos.x, it, 0, x_limit);
}

int Tree::_find_column_and_button_at_pos(
	int p_x, const TreeItem* p_item, int p_x_ofs, int p_x_limit) const
{
	int x = p_x;

	int col = -1;
	int col_ofs = 0;
	int col_width = 0;

	int limit_w = p_x_limit;

	int button_index = -1;

	for (int i = 0; i < columns.size(); i++) {
		col_width = get_column_width(i);

		if (p_item->cells[i].expand_right) {
			int plus = 1;
			while (i + plus < columns.size() && !p_item->cells[i + plus].editable &&
				   p_item->cells[i + plus].mode == TreeItem::CELL_MODE_STRING &&
				   p_item->cells[i + plus].text.is_empty() &&
				   p_item->cells[i + plus].icon.is_null()) {
				col_width += tc_h_separation;
				col_width += get_column_width(i + plus);
				plus++;
			}
		}

		if (x < col_width) {
			col = i;
			break;
		}

		col_ofs += col_width;
		x -= col_width;
		limit_w -= col_width;
	}

	if (col >= 0) {
		if (col == 0) {
			int margin = p_x_ofs + tc_item_margin;
			col_width -= margin;
			limit_w -= margin;
			col_ofs += margin;
			x -= margin;
		}
		else {
			col_width -= tc_h_separation;
			limit_w -= tc_h_separation;
			x -= tc_h_separation;
		}

		if (!cache_rtl && !p_item->cells[col].buttons.is_empty()) {
			int button_w = 0;
			for (int j = p_item->cells[col].buttons.size() - 1; j >= 0; j--) {
				const Ref<Texture2D>& b = std::get<3>(p_item->cells[col].buttons[j]);
				button_w += b->get_size().width +
							tc_button_pressed->get_minimum_size().width +
							tc_button_margin;
			}

			col_width = MAX(button_w, MIN(limit_w, col_width));
		}

		// Cell button detection code.
		// The first half of the button margin will be applied to the left button,
		// and the other half to the right button.
		const int offset_button_width = tc_button_margin / 2;
		const TreeItem::Cell& c = p_item->cells[col];
		for (int j = c.buttons.size() - 1; j >= 0; j--) {
			const Ref<Texture2D>& b = std::get<3>(c.buttons[j]);
			int w = b->get_size().width + tc_button_pressed->get_minimum_size().width;

			if (x >= col_width - w - offset_button_width - 1) {
				button_index = j;
				break;
			}

			col_width -= w + tc_button_margin;
		}
	}

	return button_index;
}

int Tree::get_column_at_position(const Point2& p_pos) const
{
	if (!root || !Rect2(Vector2(), get_size()).has_point(p_pos)) {
		return -1;
	}

	Point2 pos = p_pos;
	if (is_layout_rtl()) {
		pos.x = get_size().width - pos.x - 1;
	}
	Point2 margin_offset = tc_panel_style->get_offset();
	pos -= margin_offset;
	pos.y -= _get_title_button_height();
	if (pos.y + margin_offset.y < 0) {
		return -1;
	}

	if (h_scroll->is_visible_in_tree()) {
		pos.x += h_scroll->get_value();
	}
	if (v_scroll->is_visible_in_tree()) {
		pos.y += v_scroll->get_value();
	}

	int col, h, section;
	TreeItem* it = _find_item_at_pos(root, pos, col, h, section);

	if (it) {
		return col;
	}
	return -1;
}

int Tree::get_drop_section_at_position(const Point2& p_pos) const
{
	if (!root || !Rect2(Vector2(), get_size()).has_point(p_pos) || !drop_mode_flags) {
		return COLUMN_NOT_FOUND;
	}

	Point2 pos = p_pos;
	if (is_layout_rtl()) {
		pos.x = get_size().width - pos.x - 1;
	}
	Point2 margin_offset = tc_panel_style->get_offset();
	pos -= margin_offset;
	pos.y -= _get_title_button_height();
	if (pos.y + margin_offset.y < 0) {
		return COLUMN_NOT_FOUND;
	}

	if (h_scroll->is_visible_in_tree()) {
		pos.x += h_scroll->get_value();
	}
	if (v_scroll->is_visible_in_tree()) {
		pos.y += v_scroll->get_value();
	}

	int col, h, section;
	TreeItem* it = _find_item_at_pos(root, pos, col, h, section);

	if (it) {
		if (dragging_within_self) {
			TreeItem* check = it->get_parent();
			while (check) {
				if (check->is_any_column_selected()) {
					return COLUMN_NOT_FOUND;
				}
				check = check->get_parent();
			}
		}
		return section;
	}
	return COLUMN_NOT_FOUND;
}

TreeItem* Tree::get_item_at_position(const Point2& p_pos) const
{
	if (!root || !Rect2(Vector2(), get_size()).has_point(p_pos)) {
		return nullptr;
	}

	Point2 pos = p_pos;
	if (is_layout_rtl()) {
		pos.x = get_size().width - pos.x - 1;
	}
	Point2 margin_offset = tc_panel_style->get_offset();
	pos -= margin_offset;
	pos.y -= _get_title_button_height();
	if (pos.y + margin_offset.y < 0) {
		return nullptr;
	}

	if (h_scroll->is_visible_in_tree()) {
		pos.x += h_scroll->get_value();
	}
	if (v_scroll->is_visible_in_tree()) {
		pos.y += v_scroll->get_value();
	}

	int col, h, section;
	TreeItem* it = _find_item_at_pos(root, pos, col, h, section);

	if (it) {
		return it;
	}
	return nullptr;
}

int Tree::get_button_id_at_position(const Point2& p_pos) const
{
	if (!root) {
		return -1;
	}

	if (p_pos == Vector2(Math::INF, Math::INF)) {
		if (selected_item && selected_button >= 0) {
			return std::get<1>(selected_item->cells[selected_col].buttons[selected_button]);
		}
	}
	else {
		if (!Rect2(Vector2(), get_size()).has_point(p_pos)) {
			return -1;
		}

		TreeItem* it;
		int col, index, section;
		_find_button_at_pos(p_pos, it, col, index, section);

		if (index == -1) {
			return -1;
		}
		return std::get<1>(it->cells[col].buttons[index]);
	}
	return -1;
}

Node::AutoTranslateMode Tree::get_tooltip_auto_translate_mode_at(const Point2& p_at) const
{
	Point2 pos = p_at - tc_panel_style->get_offset();
	pos.y -= _get_title_button_height();

	// `pos.y` less than 0 indicates we're in the header.
	if (pos.y < 0) {
		// Columns don't have auto-translate mode, so return the default.
		return Control::get_tooltip_auto_translate_mode_at(p_at);
	}

	TreeItem* it;
	int col, index, section;
	_find_button_at_pos(p_at, it, col, index, section);

	if (it) {
		return it->get_auto_translate_mode(col);
	}
	return Control::get_tooltip_auto_translate_mode_at(p_at);
}

void Tree::set_cursor_can_exit_tree(bool p_enable) { cursor_can_exit_tree = p_enable; }

bool Tree::is_folding_hidden() const { return hide_folding; }

void Tree::set_enable_recursive_folding(bool p_enable) { enable_recursive_folding = p_enable; }

bool Tree::is_recursive_folding_enabled() const { return enable_recursive_folding; }

void Tree::set_enable_drag_unfolding(bool p_enable)
{
	if (enable_drag_unfolding == p_enable) {
		return;
	}

	enable_drag_unfolding = p_enable;
	if (!enable_drag_unfolding && !dropping_unfold_timer->is_stopped()) {
		dropping_unfold_timer->stop();
	}
}

bool Tree::is_drag_unfolding_enabled() const { return enable_drag_unfolding; }

int Tree::get_drop_mode_flags() const { return drop_mode_flags; }

void Tree::set_edit_checkbox_cell_only_when_checkbox_is_pressed(bool p_enable)
{
	force_edit_checkbox_only_on_checkbox = p_enable;
}

bool Tree::get_edit_checkbox_cell_only_when_checkbox_is_pressed() const
{
	return force_edit_checkbox_only_on_checkbox;
}

void Tree::set_allow_rmb_select(bool p_allow) { allow_rmb_select = p_allow; }

bool Tree::get_allow_rmb_select() const { return allow_rmb_select; }

void Tree::set_allow_reselect(bool p_allow) { allow_reselect = p_allow; }

bool Tree::get_allow_reselect() const { return allow_reselect; }

void Tree::set_allow_search(bool p_allow) { allow_search = p_allow; }

bool Tree::get_allow_search() const { return allow_search; }

void Tree::set_auto_tooltip(bool p_enable) { enable_auto_tooltip = p_enable; }

bool Tree::is_auto_tooltip_enabled() const { return enable_auto_tooltip; }

void Tree::item_changed(int p_column, TreeItem* p_item) {}

Tree::~Tree()
{
	memdelete(root);
	Renderer::free_rid(drop_indicator_ci);
	Renderer::free_rid(content_ci);
	Renderer::free_rid(custom_ci);
	Renderer::free_rid(header_ci);
	Renderer::free_rid(stylebox_ci);
	Renderer::free_rid(last_sticky_ci);
}

void TreeItem::propagate_check(int p_column, bool p_emit_signal) {}

void Tree::set_scroll_hint_mode(ScrollHintMode p_mode) {}

void Tree::update_item_cell(TreeItem* p_item, int p_col) const {}

void Tree::clear() {}

void Tree::set_column_title(int, String const&) {}

void Tree::item_selected(int, TreeItem*, bool) {}

void TreeItem::_change_tree(Tree*) {}

void Tree::deselect_all() {}

void Tree::item_deselected(int, TreeItem*) {}

void Tree::_apply_multiline_edit(bool) {}

void Tree::update_column(int) {}

void Tree::set_hide_root(bool) {}

void Tree::set_hide_folding(bool) {}

void Tree::set_column_titles_visible(bool) {}

void Tree::set_columns(int) {}

void Tree::select_single_item(TreeItem*, TreeItem*, int, TreeItem*, bool*, bool) {}

void Tree::_line_editor_submit(String) {}

void TreeItem::set_as_cursor(int) {}

void TreeItem::move_before(TreeItem*) {}

void TreeItem::move_after(TreeItem*) {}

TreeItem* TreeItem::create_child(int) {}

void Tree::_determine_hovered_item() {}

// --- tree.compat.inc ---

#ifndef DISABLE_DEPRECATED

void TreeItem::_select_bind_compat_119367(int p_column) { select(p_column, true); }

void TreeItem::_bind_compatibility_methods() {}

#endif // DISABLE_DEPRECATED

#include "servers/display/display_server.h"
#include "servers/display/display_server.h"
#include "servers/display/display_server.h"
#include "servers/display/display_server.h"
#include "servers/display/display_server.h"
#include "servers/display/display_server.h"
#include "servers/display/display_server.h"
#include "servers/display/display_server.h"
#include "servers/display/display_server.h"
#include "servers/display/display_server.h"


#ifdef TOOLS_ENABLED
#include "servers/display/display_server.h"
#endif

TextServer::AutowrapMode Label::get_autowrap_mode() const { return autowrap_mode; }

uint32_t Label::get_autowrap_trim_flags() const { return autowrap_flags_trim; }

uint32_t Label::get_justification_flags() const { return jst_flags; }

bool Label::is_uppercase() const { return uppercase; }

int Label::get_line_height(int p_line) const
{
	Ref<Font> font = (settings.is_valid() && settings->get_font().is_valid()) ? settings->get_font()
																			  : tc_font;
	int font_size = settings.is_valid() ? settings->get_font_size() : tc_font_size;
	int font_h = font->get_height(font_size);
	if (p_line >= 0 && p_line < total_line_count) {
		RID rid = get_line_rid(p_line);
		double asc = TS->shaped_text_get_ascent(rid);
		double dsc = TS->shaped_text_get_descent(rid);
		if (asc + dsc < font_h) {
			double diff = font_h - (asc + dsc);
			asc += diff / 2;
			dsc += diff - (diff / 2);
		}
		return asc + dsc;
	}
	else if (total_line_count > 0) {
		int h = font_h;
		for (const Paragraph& para : paragraphs) {
			for (const RID& line_rid : para.second.second.second) {
				h = MAX(h, TS->shaped_text_get_size(line_rid).y);
			}
		}
		return h;
	}
	else {
		return font->get_height(font_size);
	}
}

void Label::_update_visible() const
{
	int line_spacing =
		settings.is_valid() ? settings->get_line_spacing() : tc_line_spacing;
	int paragraph_spacing =
		settings.is_valid() ? settings->get_paragraph_spacing() : tc_paragraph_spacing;
	Ref<StyleBox> style = tc_normal_style;
	Ref<Font> font = (settings.is_valid() && settings->get_font().is_valid()) ? settings->get_font()
																			  : tc_font;
	int font_size = settings.is_valid() ? settings->get_font_size() : tc_font_size;
	int font_h = font->get_height(font_size);
	int lines_visible = total_line_count;

	if (max_lines_visible >= 0 && lines_visible > max_lines_visible) {
		lines_visible = max_lines_visible;
	}

	minsize.height = 0;
	int last_line = MIN(total_line_count, lines_visible + lines_skipped);

	int line_index = 0;
	for (const Paragraph& para : paragraphs) {
		if (line_index + para.second.second.second.size() <= lines_skipped) {
			line_index += para.second.second.second.size();
		}
		else {
			int start = (line_index < lines_skipped) ? lines_skipped - line_index : 0;
			int end = (line_index + para.second.second.second.size() < last_line) ? para.second.second.second.size()
																	   : last_line - line_index;
			if (end <= 0) {
				break;
			}
			for (int i = start; i < end; i++) {
				double asc = TS->shaped_text_get_ascent(para.second.second.second[i]);
				double dsc = TS->shaped_text_get_descent(para.second.second.second[i]);
				if (asc + dsc < font_h) {
					double diff = font_h - (asc + dsc);
					asc += diff / 2;
					dsc += diff - (diff / 2);
				}
				minsize.height += asc + dsc + line_spacing;
			}
			minsize.height += paragraph_spacing;
			line_index += para.second.second.second.size();
		}
	}

	if (minsize.height > 0) {
		minsize.height -= (line_spacing + paragraph_spacing);
	}
}

inline void draw_glyph(
	const Glyph& p_gl, const RID& p_canvas, const Color& p_font_color, const Vector2& p_ofs)
{
	if (p_gl.font_rid != RID()) {
		TS->font_draw_glyph(p_gl.font_rid, p_canvas, p_gl.font_size,
			p_ofs + Vector2(p_gl.x_off, p_gl.y_off), p_gl.index, p_font_color);
	}
	else if (((p_gl.flags & TextServer::GRAPHEME_IS_VIRTUAL) !=
				   TextServer::GRAPHEME_IS_VIRTUAL) &&
			   ((p_gl.flags & TextServer::GRAPHEME_IS_EMBEDDED_OBJECT) !=
				   TextServer::GRAPHEME_IS_EMBEDDED_OBJECT)) {
		TS->draw_hex_code_box(p_canvas, p_gl.font_size, p_ofs + Vector2(p_gl.x_off, p_gl.y_off),
			p_gl.index, p_font_color);
	}
}

inline void draw_glyph_shadow(const Glyph& p_gl, const RID& p_canvas,
	const Color& p_font_shadow_color, const Vector2& p_ofs, const Vector2& shadow_ofs)
{
	if (p_gl.font_rid != RID()) {
		TS->font_draw_glyph(p_gl.font_rid, p_canvas, p_gl.font_size,
			p_ofs + Vector2(p_gl.x_off, p_gl.y_off) + shadow_ofs, p_gl.index, p_font_shadow_color);
	}
}

inline void draw_glyph_shadow_outline(const Glyph& p_gl, const RID& p_canvas,
	const Color& p_font_shadow_color, const Vector2& p_ofs, int p_shadow_outline_size,
	const Vector2& shadow_ofs)
{
	if (p_gl.font_rid != RID()) {
		TS->font_draw_glyph_outline(p_gl.font_rid, p_canvas, p_gl.font_size, p_shadow_outline_size,
			p_ofs + Vector2(p_gl.x_off, p_gl.y_off) + shadow_ofs, p_gl.index, p_font_shadow_color);
	}
}

inline void draw_glyph_outline(const Glyph& p_gl, const RID& p_canvas,
	const Color& p_font_outline_color, const Vector2& p_ofs, int p_outline_size)
{
	if (p_gl.font_rid != RID()) {
		if (p_font_outline_color.a != 0.0 && p_outline_size > 0) {
			TS->font_draw_glyph_outline(p_gl.font_rid, p_canvas, p_gl.font_size, p_outline_size,
				p_ofs + Vector2(p_gl.x_off, p_gl.y_off), p_gl.index, p_font_outline_color);
		}
	}
}

void Label::_ensure_shaped() const
{
	if (dirty || font_dirty || text_dirty) {
		_shape();
	}
	else {
		for (const Paragraph& para : paragraphs) {
			if (para.first.first.first || para.first.first.second) {
				_shape();
				return;
			}
		}
	}
}

RID Label::get_line_rid(int p_line) const
{
	if (p_line < 0 || p_line >= total_line_count) {
		return RID();
	}

	int line_index = 0;
	for (const Paragraph& para : paragraphs) {
		if (line_index + para.second.second.second.size() <= p_line) {
			line_index += para.second.second.second.size();
		}
		else {
			return para.second.second.second[p_line - line_index];
		}
	}

	return RID();
}

Rect2 Label::get_line_rect(int p_line) const
{
	if (p_line < 0 || p_line >= total_line_count) {
		return Rect2();
	}

	int line_index = 0;
	for (int p = 0; p < paragraphs.size(); p++) {
		const Paragraph& para = paragraphs[p];
		if (line_index + para.second.second.second.size() <= p_line) {
			line_index += para.second.second.second.size();
		}
		else {
			return _get_line_rect(p, p_line - line_index);
		}
	}

	return Rect2();
}

Rect2 Label::_get_line_rect(int p_para, int p_line) const
{
	// Returns a rect providing the line's horizontal offset and total size. To determine the
	// vertical offset, use r_offset and r_line_spacing from get_layout_data.
	bool rtl = TS->shaped_text_get_inferred_direction(paragraphs[p_para].second.second.first) ==
			   TextServer::DIRECTION_RTL;
	bool rtl_layout = is_layout_rtl();
	Ref<StyleBox> style = tc_normal_style;
	Ref<Font> font = (settings.is_valid() && settings->get_font().is_valid()) ? settings->get_font()
																			  : tc_font;
	int font_size = settings.is_valid() ? settings->get_font_size() : tc_font_size;
	int font_h = font->get_height(font_size);
	Size2 size = get_size();
	RID rid = paragraphs[p_para].second.second.second[p_line];
	Size2 line_size = TS->shaped_text_get_size(rid);
	double asc = TS->shaped_text_get_ascent(rid);
	double dsc = TS->shaped_text_get_descent(rid);
	if (asc + dsc < font_h) {
		double diff = font_h - (asc + dsc);
		asc += diff / 2;
		dsc += diff - (diff / 2);
	}
	line_size.y = asc + dsc;
	Vector2 offset;
	switch (horizontal_alignment) {
	case HORIZONTAL_ALIGNMENT_FILL:
		if (rtl && autowrap_mode != TextServer::AUTOWRAP_OFF) {
			offset.x = int(size.width - style->get_margin(SIDE_RIGHT) - line_size.width);
		}
		else {
			offset.x = style->get_offset().x;
		}
		break;
	case HORIZONTAL_ALIGNMENT_LEFT: {
		if (rtl_layout) {
			offset.x = int(size.width - style->get_margin(SIDE_RIGHT) - line_size.width);
		}
		else {
			offset.x = style->get_offset().x;
		}
	} break;
	case HORIZONTAL_ALIGNMENT_CENTER: {
		offset.x = int(size.width - line_size.width) / 2;
	} break;
	case HORIZONTAL_ALIGNMENT_RIGHT: {
		if (rtl_layout) {
			offset.x = style->get_offset().x;
		}
		else {
			offset.x = int(size.width - style->get_margin(SIDE_RIGHT) - line_size.width);
		}
	} break;
	}
	return Rect2(offset, line_size);
}

int Label::get_layout_data(Vector2& r_offset, int& r_last_line, int& r_line_spacing) const
{
	// Computes several common parameters involved in laying out and rendering text set to this
	// label. Only vertical margin is considered in r_offset: use get_line_rect to get the
	// horizontal offset for a given line of text.
	Size2 size = get_size();
	Ref<StyleBox> style = tc_normal_style;
	Ref<Font> font = (settings.is_valid() && settings->get_font().is_valid()) ? settings->get_font()
																			  : tc_font;
	int font_size = settings.is_valid() ? settings->get_font_size() : tc_font_size;
	int font_h = font->get_height(font_size);
	int line_spacing =
		settings.is_valid() ? settings->get_line_spacing() : tc_line_spacing;
	int paragraph_spacing =
		settings.is_valid() ? settings->get_paragraph_spacing() : tc_paragraph_spacing;
	float total_h = 0.0;
	int lines_visible = 0;

	// Get number of lines to fit to the height.
	int line_index = 0;
	for (const Paragraph& para : paragraphs) {
		if (line_index + para.second.second.second.size() <= lines_skipped) {
			line_index += para.second.second.second.size();
		}
		else {
			int start = (line_index < lines_skipped) ? lines_skipped - line_index : 0;
			for (int i = start; i < para.second.second.second.size(); i++) {
				double asc = TS->shaped_text_get_ascent(para.second.second.second[i]);
				double dsc = TS->shaped_text_get_descent(para.second.second.second[i]);
				if (asc + dsc < font_h) {
					double diff = font_h - (asc + dsc);
					asc += diff / 2;
					dsc += diff - (diff / 2);
				}
				total_h += asc + dsc + line_spacing;
				if (total_h > Math::ceil(get_size().height - style->get_minimum_size().height +
										 line_spacing)) {
					break;
				}
				lines_visible++;
			}
			total_h += paragraph_spacing;
			line_index += para.second.second.second.size();
		}
	}

	if (max_lines_visible >= 0 && lines_visible > max_lines_visible) {
		lines_visible = max_lines_visible;
	}

	r_last_line = MIN(total_line_count, lines_visible + lines_skipped);

	// Get real total height.
	int total_glyphs = 0;
	total_h = 0;
	line_index = 0;
	for (const Paragraph& para : paragraphs) {
		if (line_index + para.second.second.second.size() <= lines_skipped) {
			line_index += para.second.second.second.size();
		}
		else {
			int start = (line_index < lines_skipped) ? lines_skipped - line_index : 0;
			int end = (line_index + para.second.second.second.size() < r_last_line) ? para.second.second.second.size()
																		 : r_last_line - line_index;
			if (end <= 0) {
				break;
			}
			for (int i = start; i < end; i++) {
				double asc = TS->shaped_text_get_ascent(para.second.second.second[i]);
				double dsc = TS->shaped_text_get_descent(para.second.second.second[i]);
				if (asc + dsc < font_h) {
					double diff = font_h - (asc + dsc);
					asc += diff / 2;
					dsc += diff - (diff / 2);
				}
				total_h += asc + dsc + line_spacing;
				total_glyphs += TS->shaped_text_get_glyph_count(para.second.second.second[i]) +
								TS->shaped_text_get_ellipsis_glyph_count(para.second.second.second[i]);
			}
			total_h += paragraph_spacing;
			line_index += para.second.second.second.size();
		}
	}
	total_h += style->get_margin(SIDE_TOP) + style->get_margin(SIDE_BOTTOM);
	int vbegin = 0, vsep = 0;
	if (lines_visible > 0) {
		switch (vertical_alignment) {
		case VERTICAL_ALIGNMENT_TOP: {
			// Nothing.
		} break;
		case VERTICAL_ALIGNMENT_CENTER: {
			vbegin = (size.y - (total_h - line_spacing - paragraph_spacing)) / 2;
			vsep = 0;
		} break;
		case VERTICAL_ALIGNMENT_BOTTOM: {
			vbegin = size.y - (total_h - line_spacing - paragraph_spacing);
			vsep = 0;
		} break;
		case VERTICAL_ALIGNMENT_FILL: {
			vbegin = 0;
			if (lines_visible > 1) {
				vsep =
					(size.y - (total_h - line_spacing - paragraph_spacing)) / (lines_visible - 1);
			}
			else {
				vsep = 0;
			}
		} break;
		}
	}
	r_offset = {0, style->get_offset().y + vbegin};
	r_line_spacing = line_spacing + vsep;

	return total_glyphs;
}

PackedStringArray Label::get_configuration_warnings() const
{
	PackedStringArray warnings = Control::get_configuration_warnings();

	// FIXME: This is not ideal and the sizing model should be fixed,
	// but for now we have to warn about this impossible to resolve combination.
	// See GH-83546.
	if (is_inside_tree() && SceneTree::get_edited_scene_root() != this) {
		if (autowrap_mode != TextServer::AUTOWRAP_OFF && get_combined_maximum_size().width <= 0 &&
			get_custom_minimum_size().width <= 0) {
			warnings.push_back(RTR("Labels with autowrapping enabled must have a positive custom "
								   "minimum or maximum width configured to work correctly."));
		}
	}

	// Ensure that the font can render all of the required glyphs.
	Ref<Font> font;
	if (settings.is_valid()) {
		font = settings->get_font();
	}
	if (font.is_null()) {
		font = tc_font;
	}

	if (font.is_valid()) {
		_ensure_shaped();

		for (const Paragraph& para : paragraphs) {
			const Glyph* glyph = TS->shaped_text_get_glyphs(para.second.second.first);
			int64_t glyph_count = TS->shaped_text_get_glyph_count(para.second.second.first);
			for (int64_t i = 0; i < glyph_count; i++) {
				if (glyph[i].font_rid == RID() && glyph[i].index != 0) {
					warnings.push_back(RTR("The current font does not support rendering one or "
										   "more characters used in this Label's text."));
					break;
				}
			}
		}
	}

	Ref<FontFile> ff = font;
	if (ff.is_valid() && ff->is_multichannel_signed_distance_field()) {
		bool has_settings = settings.is_valid();
		int font_size = settings.is_valid() ? settings->get_font_size() : tc_font_size;
		int outline_size =
			has_settings ? settings->get_outline_size() : tc_font_outline_size;
		Vector<LabelSettings::StackedOutlineData> stacked_outline_datas =
			has_settings ? settings->get_stacked_outline_data()
						 : Vector<LabelSettings::StackedOutlineData>();
		Vector<LabelSettings::StackedShadowData> stacked_shadow_datas =
			has_settings ? settings->get_stacked_shadow_data()
						 : Vector<LabelSettings::StackedShadowData>();
		int max_outline_draw_size = outline_size;
		if (stacked_outline_datas.size() != 0) {
			int draw_iterations = stacked_outline_datas.size();
			for (int j = 0; j < draw_iterations; j++) {
				int stacked_outline_size = stacked_outline_datas[j].first;
				if (stacked_outline_size <= 0) {
					continue;
				}
				max_outline_draw_size += stacked_outline_size;
			}
		}
		if (stacked_shadow_datas.size() != 0) {
			int draw_iterations = stacked_shadow_datas.size();
			for (int j = 0; j < draw_iterations; j++) {
				const LabelSettings::StackedShadowData& stacked_shadow_data = stacked_shadow_datas[j];
				if (stacked_shadow_data.second > 0) {
					max_outline_draw_size =
						MAX(max_outline_draw_size, stacked_shadow_data.second);
				}
			}
		}
		float scale = (float)font_size / (float)ff->get_msdf_size();
		float ol = (float)max_outline_draw_size / scale / 4.0;
		float pxr = (float)ff->get_msdf_pixel_range() / 2.0 - 1.0;
		float r_pxr = (ol + 1.0) * 2.0;

		if (ol > pxr) {
			warnings.push_back(vformat(
				RTR("MSDF font pixel range is too small, some outlines/shadows will not render. "
					"Set MSDF pixel range to be at least %d to render all outlines/shadows."),
				Math::ceil(r_pxr)));
		}
	}

	return warnings;
}

Rect2 Label::get_character_bounds(int p_pos) const
{
	_ensure_shaped();

	int paragraph_spacing =
		settings.is_valid() ? settings->get_paragraph_spacing() : tc_paragraph_spacing;
	Ref<Font> font = (settings.is_valid() && settings->get_font().is_valid()) ? settings->get_font()
																			  : tc_font;
	int font_size = settings.is_valid() ? settings->get_font_size() : tc_font_size;
	int font_h = font->get_height(font_size);

	Vector2 ofs;
	int line_spacing;
	int last_line;
	get_layout_data(ofs, last_line, line_spacing);

	int line_index = 0;
	for (int p = 0; p < paragraphs.size(); p++) {
		const Paragraph& para = paragraphs[p];
		if (line_index + para.second.second.second.size() <= lines_skipped) {
			line_index += para.second.second.second.size();
		}
		else {
			int start = (line_index < lines_skipped) ? lines_skipped - line_index : 0;
			int end = (line_index + para.second.second.second.size() < last_line) ? para.second.second.second.size()
																	   : last_line - line_index;
			if (end <= 0) {
				break;
			}
			for (int i = start; i < end; i++) {
				RID line_rid = para.second.second.second[i];
				Rect2 line_rect = _get_line_rect(p, i);
				ofs.x = line_rect.position.x;

				int v_size = TS->shaped_text_get_glyph_count(line_rid);
				const Glyph* glyphs = TS->shaped_text_get_glyphs(line_rid);

				float gl_off = 0.0f;
				for (int j = 0; j < v_size; j++) {
					if ((glyphs[j].count > 0) &&
						((glyphs[j].index != 0) ||
							((glyphs[j].flags & TextServer::GRAPHEME_IS_SPACE) ==
								TextServer::GRAPHEME_IS_SPACE))) {
						if (p_pos >= glyphs[j].start + para.first.second &&
							p_pos < glyphs[j].end + para.first.second) {
							float advance = 0.f;
							for (int k = 0; k < glyphs[j].count; k++) {
								advance += glyphs[j + k].advance;
							}
							Rect2 rect;
							rect.position = ofs + Vector2(gl_off, 0);
							rect.size = Vector2(advance, line_rect.size.y);
							return rect;
						}
					}
					gl_off += glyphs[j].advance * glyphs[j].repeat;
				}
				double asc = TS->shaped_text_get_ascent(line_rid);
				double dsc = TS->shaped_text_get_descent(line_rid);
				if (asc + dsc < font_h) {
					double diff = font_h - (asc + dsc);
					asc += diff / 2;
					dsc += diff - (diff / 2);
				}
				ofs.y += asc + dsc + line_spacing;
			}
			ofs.y += paragraph_spacing;
			line_index += para.second.second.second.size();
		}
	}
	return Rect2();
}

Size2 Label::get_minimum_size() const
{
	_ensure_shaped();

	Size2 min_size = minsize;

	const Ref<Font>& font = (settings.is_valid() && settings->get_font().is_valid())
								? settings->get_font()
								: tc_font;
	int font_size = settings.is_valid() ? settings->get_font_size() : tc_font_size;

	min_size.height = MAX(min_size.height, font->get_height(font_size));

	Size2 min_style = tc_normal_style->get_minimum_size();
	if (autowrap_mode != TextServer::AUTOWRAP_OFF) {
		if (!clip && overrun_behavior != TextServer::OVERRUN_NO_TRIMMING && max_lines_visible > 0) {
			int line_spacing =
				settings.is_valid() ? settings->get_line_spacing() : tc_line_spacing;
			min_size.height = MIN(
				min_size.height, (font->get_height(font_size) + line_spacing) * max_lines_visible);

		}
		else if (clip || overrun_behavior != TextServer::OVERRUN_NO_TRIMMING) {
			min_size.height = 1;
		}
		return Size2(1, min_size.height) + min_style;
	}
	else {
		if (clip || overrun_behavior != TextServer::OVERRUN_NO_TRIMMING) {
			min_size.width = 1;
		}
		return min_size + min_style;
	}
}

Size2 Label::get_desired_size() const
{
	Size2 combined_max = get_combined_maximum_size();
	if (combined_max.width < 0) {
		return Size2();
	}

	_ensure_shaped();
	Size2 min_style = tc_normal_style->get_minimum_size();
	Size2 content_size = minsize + min_style;
	content_size.width = MIN(content_size.width, int(combined_max.width));

	return content_size;
}

int Label::get_line_count() const
{
	if (!is_inside_tree()) {
		return 1;
	}
	_ensure_shaped();

	return total_line_count;
}

int Label::get_visible_line_count() const
{
	Ref<StyleBox> style = tc_normal_style;
	Ref<Font> font = (settings.is_valid() && settings->get_font().is_valid()) ? settings->get_font()
																			  : tc_font;
	int font_size = settings.is_valid() ? settings->get_font_size() : tc_font_size;
	int font_h = font->get_height(font_size);
	int line_spacing =
		settings.is_valid() ? settings->get_line_spacing() : tc_line_spacing;
	int paragraph_spacing =
		settings.is_valid() ? settings->get_paragraph_spacing() : tc_paragraph_spacing;
	int lines_visible = 0;
	float total_h = 0.0;

	int line_index = 0;
	for (const Paragraph& para : paragraphs) {
		if (line_index + para.second.second.second.size() <= lines_skipped) {
			line_index += para.second.second.second.size();
		}
		else {
			int start = (line_index < lines_skipped) ? lines_skipped - line_index : 0;
			for (int i = start; i < para.second.second.second.size(); i++) {
				double asc = TS->shaped_text_get_ascent(para.second.second.second[i]);
				double dsc = TS->shaped_text_get_descent(para.second.second.second[i]);
				if (asc + dsc < font_h) {
					double diff = font_h - (asc + dsc);
					asc += diff / 2;
					dsc += diff - (diff / 2);
				}
				total_h += asc + dsc + line_spacing;
				if (total_h > Math::ceil(get_size().height - style->get_minimum_size().height +
										 line_spacing)) {
					break;
				}
				lines_visible++;
			}
			total_h += paragraph_spacing;
			line_index += para.second.second.second.size();
		}
	}

	if (max_lines_visible >= 0 && lines_visible > max_lines_visible) {
		lines_visible = max_lines_visible;
	}

	return lines_visible;
}

HorizontalAlignment Label::get_horizontal_alignment() const { return horizontal_alignment; }

VerticalAlignment Label::get_vertical_alignment() const { return vertical_alignment; }

Ref<LabelSettings> Label::get_label_settings() const { return settings; }

TextServer::StructuredTextParser Label::get_structured_text_bidi_override() const
{
	return st_parser;
}

Control::TextDirection Label::get_text_direction() const { return text_direction; }

String Label::get_language() const { return language; }

String Label::get_paragraph_separator() const { return paragraph_separator; }

bool Label::is_clipping_text() const { return clip; }

PackedFloat32Array Label::get_tab_stops() const { return tab_stops; }

void Label::set_text_overrun_behavior(TextServer::OverrunBehavior p_behavior) {}

TextServer::OverrunBehavior Label::get_text_overrun_behavior() const { return overrun_behavior; }

String Label::get_ellipsis_char() const { return el_char; }

String Label::get_text() const { return text; }

void Label::set_text(const String& p_string) { text = p_string; }

int Label::get_visible_characters() const { return visible_chars; }

float Label::get_visible_ratio() const { return visible_ratio; }

TextServer::VisibleCharactersBehavior Label::get_visible_characters_behavior() const
{
	return visible_chars_behavior;
}

int Label::get_lines_skipped() const { return lines_skipped; }

int Label::get_max_lines_visible() const { return max_lines_visible; }

int Label::get_total_character_count() const { return xl_text.length(); }

Label::~Label()
{
	for (Paragraph& para : paragraphs) {
		for (const RID& line_rid : para.second.second.second) {
			TS->free_rid(line_rid);
		}
		para.second.second.second.clear();
		TS->free_rid(para.second.second.first);
	}
	paragraphs.clear();
}

void Label::set_horizontal_alignment(HorizontalAlignment p_alignment) {}

void Label::set_autowrap_mode(TextServer::AutowrapMode) {}

void Label::_shape() const {}

void Label::set_vertical_alignment(VerticalAlignment) {}

// --- line_edit.cpp ---

void LineEdit::edit(bool p_hide_focus) { _edit(true, p_hide_focus); }

void LineEdit::unedit()
{
	if (!editing) {
		return;
	}

	editing = false;
	_validate_caret_can_draw();

	apply_ime();
	set_caret_column(caret_column); // Update scroll_offset.

	if (DisplayServer::has_feature(DisplayServerEnums::FEATURE_VIRTUAL_KEYBOARD) &&
		virtual_keyboard_enabled) {
		DisplayServer::virtual_keyboard_hide();
	}

	if (deselect_on_focus_loss_enabled && !sel_drag_attempt) {
		deselect();
	}
}

bool LineEdit::is_editing() const { return editing; }

void LineEdit::set_keep_editing_on_text_submit(bool p_enabled)
{
	keep_editing_on_text_submit = p_enabled;
}

bool LineEdit::is_editing_kept_on_text_submit() const { return keep_editing_on_text_submit; }

void LineEdit::_close_ime_window()
{
	DisplayServerEnums::WindowID wid =
		get_window() ? get_window()->get_window_id() : DisplayServerEnums::INVALID_WINDOW_ID;
	if (wid == DisplayServerEnums::INVALID_WINDOW_ID ||
		!DisplayServer::has_feature(DisplayServerEnums::FEATURE_IME)) {
		return;
	}
	DisplayServer::window_set_ime_position(Point2(), wid);
	DisplayServer::window_set_ime_active(false, wid);
}

void LineEdit::_update_ime_window_position()
{
	DisplayServerEnums::WindowID wid =
		get_window() ? get_window()->get_window_id() : DisplayServerEnums::INVALID_WINDOW_ID;
	if (wid == DisplayServerEnums::INVALID_WINDOW_ID ||
		!DisplayServer::has_feature(DisplayServerEnums::FEATURE_IME)) {
		return;
	}
	DisplayServer::window_set_ime_active(true, wid);
	Point2 pos = Point2(get_caret_pixel_pos().x,
					 (get_size().y + tc_font->get_height(tc_font_size)) / 2) +
				 get_global_position();
	if (get_window()->get_embedder()) {
		pos += get_viewport()->get_popup_base_transform().get_origin();
	}
	// Take into account the window's transform.
	pos = get_window()->get_screen_transform().xform(pos);
	// The window will move to the updated position the next time the IME is updated, not
	// immediately.
	DisplayServer::window_set_ime_position(pos, wid);
}

bool LineEdit::has_ime_text() const { return !ime_text.is_empty(); }

void LineEdit::cancel_ime()
{
	if (!has_ime_text()) {
		_close_ime_window();
		return;
	}
	ime_text = String();
	ime_selection = Vector2i();
	alt_start = false;
	alt_start_no_hold = false;
	_close_ime_window();
	_shape();
}

void LineEdit::apply_ime()
{
	if (!has_ime_text()) {
		_close_ime_window();
		return;
	}

	// Force apply the current IME text.
	if (alt_start || alt_start_no_hold) {
		cancel_ime();
		if ((alt_code > 0x31 && alt_code < 0xd800) || (alt_code > 0xdfff && alt_code <= 0x10ffff)) {
			char32_t ucodestr[2] = {(char32_t)alt_code, 0};
			insert_text_at_caret(ucodestr);
		}
	}
	else {
		String insert_ime_text = ime_text;
		cancel_ime();
		insert_text_at_caret(insert_ime_text);
	}
}

void LineEdit::_swap_current_input_direction()
{
	if (input_direction == TEXT_DIRECTION_LTR) {
		input_direction = TEXT_DIRECTION_RTL;
	}
	else {
		input_direction = TEXT_DIRECTION_LTR;
	}
	set_caret_column(get_caret_column());
}

void LineEdit::_move_caret_left(bool p_select, bool p_move_by_word)
{
	if (sel_enabled && !p_select) {
		set_caret_column(sel_begin);
		deselect();
		return;
	}

	shift_selection_check_pre(p_select);

	if (p_move_by_word) {
		int cc = caret_column;

		PackedInt32Array words = TS->shaped_text_get_word_breaks(text_rid);
		if (words.is_empty() || cc <= words[0]) {
			// Move to the start when there are no more words.
			cc = 0;
		}
		else {
			for (int i = words.size() - 2; i >= 0; i = i - 2) {
				if (words[i] < cc) {
					cc = words[i];
					break;
				}
			}
		}

		set_caret_column(cc);
	}
	else {
		if (caret_mid_grapheme_enabled) {
			set_caret_column(get_caret_column() - 1);
		}
		else {
			set_caret_column(TS->shaped_text_prev_character_pos(text_rid, get_caret_column()));
		}
	}

	shift_selection_check_post(p_select);
	_reset_caret_blink_timer();
}

void LineEdit::_move_caret_right(bool p_select, bool p_move_by_word)
{
	if (sel_enabled && !p_select) {
		set_caret_column(sel_end);
		deselect();
		return;
	}

	shift_selection_check_pre(p_select);

	if (p_move_by_word) {
		int cc = caret_column;

		PackedInt32Array words = TS->shaped_text_get_word_breaks(text_rid);
		if (words.is_empty() || cc >= words[words.size() - 1]) {
			// Move to the end when there are no more words.
			cc = text.length();
		}
		else {
			for (int i = 1; i < words.size(); i = i + 2) {
				if (words[i] > cc) {
					cc = words[i];
					break;
				}
			}
		}

		set_caret_column(cc);
	}
	else {
		if (caret_mid_grapheme_enabled) {
			set_caret_column(get_caret_column() + 1);
		}
		else {
			set_caret_column(TS->shaped_text_next_character_pos(text_rid, get_caret_column()));
		}
	}

	shift_selection_check_post(p_select);
	_reset_caret_blink_timer();
}

void LineEdit::_move_caret_start(bool p_select)
{
	shift_selection_check_pre(p_select);
	set_caret_column(0);
	shift_selection_check_post(p_select);
}

void LineEdit::_move_caret_end(bool p_select)
{
	shift_selection_check_pre(p_select);
	set_caret_column(text.length());
	shift_selection_check_post(p_select);
}

void LineEdit::_backspace(bool p_word, bool p_all_to_left)
{
	if (!editable) {
		return;
	}

	if (sel_enabled) {
		selection_delete();
		return;
	}

	if (caret_column == 0) {
		return; // Nothing to do.
	}

	if (p_all_to_left) {
		text = text.substr(caret_column);
		_shape();
		set_caret_column(0);
		_text_changed();
		return;
	}

	if (p_word) {
		int cc = caret_column;

		PackedInt32Array words = TS->shaped_text_get_word_breaks(text_rid);
		if (words.is_empty() || cc <= words[0]) {
			// Delete to the start when there are no more words.
			cc = 0;
		}
		else {
			for (int i = words.size() - 2; i >= 0; i = i - 2) {
				if (words[i] < cc) {
					cc = words[i];
					break;
				}
			}
		}

		delete_text(cc, caret_column);

		set_caret_column(cc);
	}
	else {
		delete_char();
	}
}

void LineEdit::_delete(bool p_word, bool p_all_to_right)
{
	if (!editable) {
		return;
	}

	if (sel_enabled) {
		selection_delete();
		return;
	}

	if (caret_column == text.length()) {
		return; // Nothing to do.
	}

	if (p_all_to_right) {
		text = text.substr(0, caret_column);
		_shape();
		_text_changed();
		return;
	}

	if (p_word) {
		int cc = caret_column;
		PackedInt32Array words = TS->shaped_text_get_word_breaks(text_rid);
		if (words.is_empty() || cc >= words[words.size() - 1]) {
			// Delete to the end when there are no more words.
			cc = text.length();
		}
		else {
			for (int i = 1; i < words.size(); i = i + 2) {
				if (words[i] > cc) {
					cc = words[i];
					break;
				}
			}
		}

		delete_text(caret_column, cc);
		set_caret_column(caret_column);
	}
	else {
		if (caret_mid_grapheme_enabled) {
			set_caret_column(caret_column + 1);
			delete_char();
		}
		else {
			int cc = caret_column;
			set_caret_column(TS->shaped_text_next_character_pos(text_rid, caret_column));
			delete_text(cc, caret_column);
		}
	}
}

Point2 LineEdit::_get_right_icon_size(Ref<Texture2D> p_right_icon) const
{
	Size2 icon_size;

	if (p_right_icon.is_null()) {
		return icon_size;
	}

	switch (icon_expand_mode) {
	default:
	case LineEdit::EXPAND_MODE_ORIGINAL_SIZE:
		icon_size = p_right_icon->get_size();
		break;
	case LineEdit::EXPAND_MODE_FIT_TO_TEXT: {
		real_t height = tc_font->get_height(tc_font_size);
		icon_size = Size2(height, height);
	} break;
	case LineEdit::EXPAND_MODE_FIT_TO_LINE_EDIT: {
		icon_size = p_right_icon->get_size();
		Point2 size = get_size();
		float icon_width = icon_size.width * size.height / icon_size.height;
		float icon_height = size.height;

		if (icon_width > size.width) {
			icon_width = size.width;
			icon_height = icon_size.height * icon_width / icon_size.width;
		}

		icon_size = Size2(icon_width, icon_height) * right_icon_scale;
	} break;
	}

	return icon_size;
}

void LineEdit::unhandled_key_input(const InputEvent& p_event)
{
	// Return to prevent editing if just focused.
	if (!editing) {
		return;
	}

	if (p_event.type == InputEventType::KEY) {
		if (!p_event.is_pressed()) {
			return;
		}
		// Handle Unicode (with modifiers active, process after shortcuts).
		if (has_focus() && editable && (p_event.key.unicode >= 32)) {
			selection_delete();
			char32_t ucodestr[2] = {p_event.key.unicode, 0};
			int prev_len = text.length();
			insert_text_at_caret(ucodestr);
			if (text.length() != prev_len) {
				_text_changed();
			}
			accept_event();
		}
	}
}

HorizontalAlignment LineEdit::get_horizontal_alignment() const { return alignment; }

Control::CursorShape LineEdit::get_cursor_shape(const Point2& p_pos) const
{
	if ((!text.is_empty() && is_editable() && _is_over_clear_button(p_pos)) ||
		(!is_editable() && (!is_selecting_enabled() || text.is_empty()))) {
		return CURSOR_ARROW;
	}
	return Control::get_cursor_shape(p_pos);
}

bool LineEdit::_is_over_clear_button(const Point2& p_pos) const
{
	if (!clear_button_enabled || !has_point(p_pos)) {
		return false;
	}
	Ref<Texture2D> icon = tc_clear_icon;
	return is_layout_rtl() ? p_pos.x < tc_normal->get_margin(SIDE_LEFT) + icon->get_width()
						   : p_pos.x > get_size().width - icon->get_width() -
										   tc_normal->get_margin(SIDE_RIGHT);
}

void LineEdit::_update_theme_item_cache()
{
	Control::_update_theme_item_cache();

	tc_base_scale = get_theme_default_base_scale();
}

void LineEdit::copy_text()
{
	if (sel_enabled && !pass) {
		DisplayServer::clipboard_set(get_selected_text());
	}
}

void LineEdit::cut_text()
{
	if (editable && sel_enabled && !pass) {
		DisplayServer::clipboard_set(get_selected_text());
		selection_delete();
	}
}

bool LineEdit::has_undo() const
{
	if (undo_stack_pos == nullptr) {
		return undo_stack.size() > 1;
	}
	return undo_stack_pos != undo_stack.front();
}

bool LineEdit::has_redo() const
{
	return undo_stack_pos != nullptr && undo_stack_pos != undo_stack.back();
}

void LineEdit::deselect() {}

void LineEdit::undo()
{
	if (!editable) {
		return;
	}

	if (!has_undo()) {
		return;
	}

	if (undo_stack_pos == nullptr) {
		undo_stack_pos = undo_stack.back();
	}

	deselect();

	undo_stack_pos = undo_stack_pos->prev();
	TextOperation op = undo_stack_pos->get();
	text = op.second;
	scroll_offset = op.first.second;

	_shape();
	set_caret_column(op.first.first);

	_emit_text_change();
}

void LineEdit::redo()
{
	if (!editable) {
		return;
	}

	if (!has_redo()) {
		return;
	}

	deselect();

	undo_stack_pos = undo_stack_pos->next();
	TextOperation op = undo_stack_pos->get();
	text = op.second;
	scroll_offset = op.first.second;

	_shape();
	set_caret_column(op.first.first);

	_emit_text_change();
}

void LineEdit::shift_selection_check_pre(bool p_shift)
{
	if (!sel_enabled && p_shift) {
		sel_start_column = caret_column;
	}
	if (!p_shift) {
		deselect();
	}
}

void LineEdit::shift_selection_check_post(bool p_shift)
{
	if (p_shift) {
		selection_fill_at_caret();
	}
}

void LineEdit::set_caret_at_pixel_pos(int p_x)
{
	Ref<StyleBox> style = tc_normal;
	bool rtl = is_layout_rtl();

	int x_ofs = 0;
	float text_width = TS->shaped_text_get_size(text_rid).x;
	switch (alignment) {
	case HORIZONTAL_ALIGNMENT_FILL:
	case HORIZONTAL_ALIGNMENT_LEFT: {
		if (rtl) {
			x_ofs = MAX(style->get_margin(SIDE_LEFT),
				int(get_size().width - style->get_margin(SIDE_RIGHT) - (text_width)));
		}
		else {
			x_ofs = style->get_margin(SIDE_LEFT);
		}
	} break;
	case HORIZONTAL_ALIGNMENT_CENTER: {
		if (!Math::is_zero_approx(scroll_offset)) {
			x_ofs = style->get_margin(SIDE_LEFT);
		}
		else {
			int total_margin = style->get_margin(SIDE_LEFT) + style->get_margin(SIDE_RIGHT);
			int centered = int((get_size().width - total_margin - text_width)) / 2;
			x_ofs = style->get_margin(SIDE_LEFT) + MAX(0, centered);
		}
	} break;
	case HORIZONTAL_ALIGNMENT_RIGHT: {
		if (rtl) {
			x_ofs = style->get_margin(SIDE_LEFT);
		}
		else {
			x_ofs = MAX(style->get_margin(SIDE_LEFT),
				int(get_size().width - style->get_margin(SIDE_RIGHT) - (text_width)));
		}
	} break;
	}

	bool using_placeholder = text.is_empty() && ime_text.is_empty();
	bool display_clear_icon = !using_placeholder && is_editable() && clear_button_enabled;
	if (right_icon.is_valid() || display_clear_icon) {
		Ref<Texture2D> r_icon = display_clear_icon ? tc_clear_icon : right_icon;
		Point2 right_icon_size = _get_right_icon_size(r_icon);
		if (alignment == HORIZONTAL_ALIGNMENT_CENTER) {
			if (Math::is_zero_approx(scroll_offset)) {
				int total_margin = style->get_margin(SIDE_LEFT) + style->get_margin(SIDE_RIGHT);
				int center =
					int(get_size().width - total_margin - text_width - right_icon_size.width) / 2;
				x_ofs = style->get_margin(SIDE_LEFT) + MAX(0, center);
			}
			if (rtl) {
				x_ofs += right_icon_size.width;
			}
		}
		else {
			if (rtl) {
				x_ofs = MAX(style->get_margin(SIDE_LEFT) + right_icon_size.width, x_ofs);
			}
			else {
				x_ofs = MAX(style->get_margin(SIDE_LEFT),
					x_ofs - right_icon_size.width - style->get_margin(SIDE_RIGHT));
			}
		}
	}

	int ofs = std::ceil(TS->shaped_text_hit_test_position(text_rid, p_x - x_ofs - scroll_offset));
	if (ofs == -1) {
		return;
	}
	if (!caret_mid_grapheme_enabled) {
		ofs = TS->shaped_text_closest_character_pos(text_rid, ofs);
	}
	set_caret_column(ofs);
}

Vector2 LineEdit::get_caret_pixel_pos()
{
	Ref<StyleBox> style = tc_normal;
	bool rtl = is_layout_rtl();

	int x_ofs = 0;
	float text_width = TS->shaped_text_get_size(text_rid).x;
	switch (alignment) {
	case HORIZONTAL_ALIGNMENT_FILL:
	case HORIZONTAL_ALIGNMENT_LEFT: {
		if (rtl) {
			x_ofs = MAX(style->get_margin(SIDE_LEFT),
				int(get_size().width - style->get_margin(SIDE_RIGHT) - (text_width)));
		}
		else {
			x_ofs = style->get_margin(SIDE_LEFT);
		}
	} break;
	case HORIZONTAL_ALIGNMENT_CENTER: {
		if (!Math::is_zero_approx(scroll_offset)) {
			x_ofs = style->get_margin(SIDE_LEFT);
		}
		else {
			int total_margin = style->get_margin(SIDE_LEFT) + style->get_margin(SIDE_RIGHT);
			int centered = int((get_size().width - total_margin - text_width)) / 2;
			x_ofs = style->get_margin(SIDE_LEFT) + MAX(0, centered);
		}
	} break;
	case HORIZONTAL_ALIGNMENT_RIGHT: {
		if (rtl) {
			x_ofs = style->get_margin(SIDE_LEFT);
		}
		else {
			x_ofs = MAX(style->get_margin(SIDE_LEFT),
				int(get_size().width - style->get_margin(SIDE_RIGHT) - (text_width)));
		}
	} break;
	}

	bool using_placeholder = text.is_empty() && ime_text.is_empty();
	bool display_clear_icon = !using_placeholder && is_editable() && clear_button_enabled;
	if (right_icon.is_valid() || display_clear_icon) {
		Ref<Texture2D> r_icon = display_clear_icon ? tc_clear_icon : right_icon;
		Point2 right_icon_size = _get_right_icon_size(r_icon);
		if (alignment == HORIZONTAL_ALIGNMENT_CENTER) {
			if (Math::is_zero_approx(scroll_offset)) {
				int total_margin = style->get_margin(SIDE_LEFT) + style->get_margin(SIDE_RIGHT);
				int center =
					int(get_size().width - total_margin - text_width - right_icon_size.width) / 2;
				x_ofs = style->get_margin(SIDE_LEFT) + MAX(0, center);
			}
			if (rtl) {
				x_ofs += right_icon_size.width;
			}
		}
		else {
			if (rtl) {
				x_ofs = MAX(style->get_margin(SIDE_LEFT) + right_icon_size.width, x_ofs);
			}
			else {
				x_ofs = MAX(style->get_margin(SIDE_LEFT),
					x_ofs - right_icon_size.width - style->get_margin(SIDE_RIGHT));
			}
		}
	}

	Vector2 ret;
	CaretInfo caret;
	// Get position of the start of caret.
	if (!ime_text.is_empty() && ime_selection.x != 0) {
		caret = TS->shaped_text_get_carets(text_rid, caret_column + ime_selection.x);
	}
	else {
		caret = TS->shaped_text_get_carets(text_rid, caret_column);
	}

	if ((caret.first.first != Rect2() && (caret.second.first == TextServer::DIRECTION_AUTO ||
										 caret.second.first == (TextServer::Direction)input_direction)) ||
		(caret.first.second == Rect2())) {
		ret.x = x_ofs + caret.first.first.position.x + scroll_offset;
	}
	else {
		ret.x = x_ofs + caret.first.second.position.x + scroll_offset;
	}

	// Get position of the end of caret.
	if (!ime_text.is_empty()) {
		if (ime_selection.y != 0) {
			caret = TS->shaped_text_get_carets(
				text_rid, caret_column + ime_selection.x + ime_selection.y);
		}
		else {
			caret = TS->shaped_text_get_carets(text_rid, caret_column + ime_text.size());
		}
		if ((caret.first.first != Rect2() &&
				(caret.second.first == TextServer::DIRECTION_AUTO ||
					caret.second.first == (TextServer::Direction)input_direction)) ||
			(caret.first.second == Rect2())) {
			ret.y = x_ofs + caret.first.first.position.x + scroll_offset;
		}
		else {
			ret.y = x_ofs + caret.first.second.position.x + scroll_offset;
		}
	}
	else {
		ret.y = ret.x;
	}

	return ret;
}

void LineEdit::set_caret_mid_grapheme_enabled(const bool p_enabled)
{
	caret_mid_grapheme_enabled = p_enabled;
}

bool LineEdit::is_caret_mid_grapheme_enabled() const { return caret_mid_grapheme_enabled; }

bool LineEdit::is_caret_blink_enabled() const { return caret_blink_enabled; }

bool LineEdit::is_caret_force_displayed() const { return caret_force_displayed; }

float LineEdit::get_caret_blink_interval() const { return caret_blink_interval; }

void LineEdit::set_caret_blink_interval(const float p_interval)
{
	ERR_FAIL_COND(p_interval <= 0);
	caret_blink_interval = p_interval;
}

void LineEdit::_validate_caret_can_draw()
{
	if (caret_blink_enabled) {
		draw_caret = true;
		caret_blink_timer = 0.0;
	}
	caret_can_draw = (caret_force_displayed && !is_part_of_edited_scene()) ||
					 (editing && (window_has_focus || (menu && menu->has_focus())) && has_focus());
}

void LineEdit::delete_char()
{
	if (text.is_empty() || caret_column == 0) {
		return;
	}
	int delete_char_offset = 1;
	if (!caret_mid_grapheme_enabled && backspace_deletes_composite_character_enabled) {
		delete_char_offset = caret_column - get_previous_composite_character_column(caret_column);
	}
	text = text.left(caret_column - delete_char_offset) + text.substr(caret_column);
	_shape();

	set_caret_column(get_caret_column() - delete_char_offset);

	_text_changed();
}

void LineEdit::set_text(String p_text) { _set_text(p_text); }

Control::TextDirection LineEdit::get_text_direction() const { return text_direction; }

String LineEdit::get_language() const { return language; }

bool LineEdit::get_draw_control_chars() const { return draw_control_chars; }

TextServer::StructuredTextParser LineEdit::get_structured_text_bidi_override() const
{
	return st_parser;
}

void LineEdit::clear()
{
	bool was_empty = text.is_empty();
	clear_internal();
	_clear_redo();
	if (!was_empty) {
		_emit_text_change();
	}

	// This should reset virtual keyboard state if needed.
	if (editing) {
		show_virtual_keyboard();
	}
}

void LineEdit::show_virtual_keyboard()
{
	_update_ime_window_position();

	if (DisplayServer::has_feature(DisplayServerEnums::FEATURE_VIRTUAL_KEYBOARD) &&
		virtual_keyboard_enabled) {
		if (sel_enabled) {
			DisplayServer::virtual_keyboard_show(text, get_global_rect(),
				DisplayServerEnums::VirtualKeyboardType(virtual_keyboard_type), max_length,
				sel_begin, sel_end);
		}
		else {
			DisplayServer::virtual_keyboard_show(text, get_global_rect(),
				DisplayServerEnums::VirtualKeyboardType(virtual_keyboard_type), max_length,
				caret_column);
		}
	}
}

String LineEdit::get_text() const { return text; }

String LineEdit::get_placeholder() const { return placeholder; }

int LineEdit::get_caret_column() const { return caret_column; }

int LineEdit::get_next_composite_character_column(int p_column) const
{
	ERR_FAIL_INDEX_V(p_column, text.length() + 1, -1);
	if (p_column == text.length()) {
		return p_column;
	}
	else {
		return TS->shaped_text_next_character_pos(text_rid, p_column);
	}
}

int LineEdit::get_previous_composite_character_column(int p_column) const
{
	ERR_FAIL_INDEX_V(p_column, text.length() + 1, -1);
	if (p_column == 0) {
		return 0;
	}
	else {
		return TS->shaped_text_prev_character_pos(text_rid, p_column);
	}
}

void LineEdit::set_scroll_offset(float p_pos)
{
	scroll_offset = p_pos;
	if (scroll_offset < 0.0) {
		scroll_offset = 0.0;
	}
}

float LineEdit::get_scroll_offset() const { return scroll_offset; }

Size2 LineEdit::get_minimum_size() const
{
	Ref<Font> font = tc_font;
	int font_size = tc_font_size;

	Size2 min_size;

	// Minimum size of text.
	// W is wider than M in most fonts, Using M may result in hiding the last digit when using float
	// values in SpinBox, ie. ColorPicker RAW values.
	float em_space_size = font->get_char_size('W', font_size).x;
	min_size.width = tc_minimum_character_width * em_space_size;

	if (expand_to_text_length) {
		// Ensure some space for the caret when placed at the end.
		min_size.width = MAX(min_size.width, full_width + tc_caret_width);
	}

	min_size.height = MAX(TS->shaped_text_get_size(text_rid).y, font->get_height(font_size));

	// Take icons into account.
	int icon_max_width = 0;
	if (right_icon.is_valid()) {
		Point2 right_icon_size = _get_right_icon_size(right_icon);
		min_size.height = MAX(min_size.height, right_icon_size.height);
		icon_max_width = right_icon_size.width;
	}
	if (clear_button_enabled) {
		Point2 right_icon_size = _get_right_icon_size(tc_clear_icon);
		min_size.height = MAX(min_size.height, right_icon_size.height);
		icon_max_width = MAX(icon_max_width, right_icon_size.width);
	}
	min_size.width += icon_max_width;

	Size2 style_min_size =
		tc_normal->get_minimum_size().max(tc_read_only->get_minimum_size());
	return style_min_size + min_size;
}

bool LineEdit::has_selection() const { return sel_enabled; }

String LineEdit::get_selected_text()
{
	if (sel_enabled) {
		return text.substr(sel_begin, sel_end - sel_begin);
	}
	else {
		return String();
	}
}

int LineEdit::get_selection_from_column() const
{
	ERR_FAIL_COND_V(!sel_enabled, -1);
	return sel_begin;
}

int LineEdit::get_selection_to_column() const
{
	ERR_FAIL_COND_V(!sel_enabled, -1);
	return sel_end;
}

void LineEdit::selection_delete()
{
	if (sel_enabled) {
		delete_text(sel_begin, sel_end);
	}

	deselect();
}

void LineEdit::set_max_length(int p_max_length)
{
	ERR_FAIL_COND(p_max_length < 0);
	max_length = p_max_length;
	set_text(text);
}

int LineEdit::get_max_length() const { return max_length; }

void LineEdit::selection_fill_at_caret()
{
	if (!selecting_enabled) {
		return;
	}

	sel_begin = caret_column;
	sel_end = sel_start_column;

	if (sel_end < sel_begin) {
		int aux = sel_end;
		sel_end = sel_begin;
		sel_begin = aux;
	}

	sel_enabled = (sel_begin != sel_end);
	queue_accessibility_update();
}

bool LineEdit::is_editable() const { return editable; }

bool LineEdit::is_secret() const { return pass; }

String LineEdit::get_secret_character() const { return secret_character; }

bool LineEdit::is_text_field() const { return true; }

void LineEdit::set_context_menu_enabled(bool p_enable) { context_menu_enabled = p_enable; }

bool LineEdit::is_context_menu_enabled() { return context_menu_enabled; }

void LineEdit::show_emoji_and_symbol_picker()
{
	_update_ime_window_position();
	DisplayServer::show_emoji_and_symbol_picker();
}

void LineEdit::set_emoji_menu_enabled(bool p_enabled)
{
	if (emoji_menu_enabled != p_enabled) {
		emoji_menu_enabled = p_enabled;
	}
}

bool LineEdit::is_emoji_menu_enabled() const { return emoji_menu_enabled; }

void LineEdit::set_backspace_deletes_composite_character_enabled(bool p_enabled)
{
	backspace_deletes_composite_character_enabled = p_enabled;
}

bool LineEdit::is_backspace_deletes_composite_character_enabled() const
{
	return backspace_deletes_composite_character_enabled;
}

bool LineEdit::is_menu_visible() const { return menu && menu->is_visible(); }

PopupMenu* LineEdit::get_menu() const
{
	if (!menu) {
		const_cast<LineEdit*>(this)->_generate_context_menu();
	}
	return menu;
}

bool LineEdit::is_expand_to_text_length_enabled() const { return expand_to_text_length; }

bool LineEdit::is_clear_button_enabled() const { return clear_button_enabled; }

void LineEdit::set_shortcut_keys_enabled(bool p_enabled) { shortcut_keys_enabled = p_enabled; }

bool LineEdit::is_shortcut_keys_enabled() const { return shortcut_keys_enabled; }

void LineEdit::set_virtual_keyboard_enabled(bool p_enable) { virtual_keyboard_enabled = p_enable; }

bool LineEdit::is_virtual_keyboard_enabled() const { return virtual_keyboard_enabled; }

void LineEdit::set_virtual_keyboard_show_on_focus(bool p_show_on_focus)
{
	virtual_keyboard_show_on_focus = p_show_on_focus;
}

bool LineEdit::get_virtual_keyboard_show_on_focus() const { return virtual_keyboard_show_on_focus; }

void LineEdit::set_virtual_keyboard_type(VirtualKeyboardType p_type)
{
	virtual_keyboard_type = p_type;
}

LineEdit::VirtualKeyboardType LineEdit::get_virtual_keyboard_type() const
{
	return virtual_keyboard_type;
}

void LineEdit::set_middle_mouse_paste_enabled(bool p_enabled)
{
	middle_mouse_paste_enabled = p_enabled;
}

bool LineEdit::is_middle_mouse_paste_enabled() const { return middle_mouse_paste_enabled; }

void LineEdit::set_selecting_enabled(bool p_enabled)
{
	if (selecting_enabled == p_enabled) {
		return;
	}

	selecting_enabled = p_enabled;

	if (!selecting_enabled) {
		deselect();
	}
}

bool LineEdit::is_selecting_enabled() const { return selecting_enabled; }

void LineEdit::set_deselect_on_focus_loss_enabled(const bool p_enabled)
{
	if (deselect_on_focus_loss_enabled == p_enabled) {
		return;
	}

	deselect_on_focus_loss_enabled = p_enabled;
	if (p_enabled && sel_enabled && !has_focus()) {
		deselect();
	}
}

bool LineEdit::is_deselect_on_focus_loss_enabled() const { return deselect_on_focus_loss_enabled; }

void LineEdit::set_drag_and_drop_selection_enabled(const bool p_enabled)
{
	drag_and_drop_selection_enabled = p_enabled;
}

bool LineEdit::is_drag_and_drop_selection_enabled() const
{
	return drag_and_drop_selection_enabled;
}

Ref<Texture2D> LineEdit::get_right_icon() { return right_icon; }

LineEdit::ExpandMode LineEdit::get_icon_expand_mode() const { return icon_expand_mode; }

float LineEdit::get_right_icon_scale() const { return right_icon_scale; }

bool LineEdit::is_flat() const { return flat; }

void LineEdit::set_select_all_on_focus(bool p_enabled) { select_all_on_focus = p_enabled; }

bool LineEdit::is_select_all_on_focus() const { return select_all_on_focus; }

void LineEdit::clear_pending_select_all_on_focus() { pending_select_all_on_focus = false; }

void LineEdit::_text_changed()
{
	_emit_text_change();
	_clear_redo();
}

PackedStringArray LineEdit::get_configuration_warnings() const
{
	PackedStringArray warnings = Control::get_configuration_warnings();
	if (secret_character.length() > 1) {
		warnings.push_back("Secret Character property supports only one character. Extra "
						   "characters will be ignored.");
	}
	return warnings;
}

void LineEdit::_fit_to_width()
{
	if (alignment == HORIZONTAL_ALIGNMENT_FILL) {
		Ref<StyleBox> style = tc_normal;
		int t_width =
			get_size().width - style->get_margin(SIDE_RIGHT) - style->get_margin(SIDE_LEFT);
		bool using_placeholder = text.is_empty() && ime_text.is_empty();
		bool display_clear_icon = !using_placeholder && is_editable() && clear_button_enabled;
		if (right_icon.is_valid() || display_clear_icon) {
			Ref<Texture2D> r_icon = display_clear_icon ? tc_clear_icon : right_icon;
			Point2 right_icon_size = _get_right_icon_size(r_icon);
			t_width -= right_icon_size.width;
		}
		TS->shaped_text_fit_to_width(text_rid, MAX(t_width, full_width));
	}
}

void LineEdit::_clear_redo()
{
	_create_undo_state();
	if (undo_stack_pos == nullptr) {
		return;
	}

	undo_stack_pos = undo_stack_pos->next();
	while (undo_stack_pos) {
		List<TextOperation>::Element* elem = undo_stack_pos;
		undo_stack_pos = undo_stack_pos->next();
		undo_stack.erase(elem);
	}
	_create_undo_state();
}

void LineEdit::_clear_undo_stack()
{
	undo_stack.clear();
	undo_stack_pos = nullptr;
	_create_undo_state();
}

void LineEdit::_create_undo_state()
{
	TextOperation op(Pair<int, float>(caret_column, scroll_offset), text);
	undo_stack.push_back(op);
}

Key LineEdit::_get_menu_action_accelerator(const String& p_action)
{
	const List<InputEvent>* events = InputMap::action_get_events(p_action);
	if (!events) {
		return Key::NONE;
	}

	// Use first event in the list for the accelerator.
	const List<InputEvent>::Element* first_event = events->front();
	if (!first_event) {
		return Key::NONE;
	}

	const InputEvent& event = first_event->get();
	if (event.type != InputEventType::KEY) {
		return Key::NONE;
	}

	// Use physical keycode if non-zero.
	if (event.key.physical_keycode != Key::NONE) {
		return event.get_physical_keycode_with_modifiers();
	}
	else {
		return event.get_keycode_with_modifiers();
	}
}

void LineEdit::_update_context_menu()
{
	if (!menu) {
		_generate_context_menu();
	}

	int idx = -1;

#define MENU_ITEM_ACTION_DISABLED(m_menu, m_id, m_action, m_disabled)                              \
	idx = m_menu->get_item_index(m_id);                                                            \
	if (idx >= 0) {                                                                                \
		m_menu->set_item_accelerator(                                                              \
			idx, shortcut_keys_enabled ? _get_menu_action_accelerator(m_action) : Key::NONE);      \
		m_menu->set_item_disabled(idx, m_disabled);                                                \
	}

#define MENU_ITEM_ACTION(m_menu, m_id, m_action)                                                   \
	idx = m_menu->get_item_index(m_id);                                                            \
                                                                                                   \
	if (idx >= 0) {                                                                                \
		m_menu->set_item_accelerator(                                                              \
			idx, shortcut_keys_enabled ? _get_menu_action_accelerator(m_action) : Key::NONE);      \
	}

#define MENU_ITEM_DISABLED(m_menu, m_id, m_disabled)                                               \
	idx = m_menu->get_item_index(m_id);                                                            \
	if (idx >= 0) {                                                                                \
		m_menu->set_item_disabled(idx, m_disabled);                                                \
	}

#define MENU_ITEM_CHECKED(m_menu, m_id, m_checked)                                                 \
	idx = m_menu->get_item_index(m_id);                                                            \
	if (idx >= 0) {                                                                                \
		m_menu->set_item_checked(idx, m_checked);                                                  \
	}

	if (DisplayServer::has_feature(
			DisplayServerEnums::FEATURE_EMOJI_AND_SYMBOL_PICKER)) {
		MENU_ITEM_DISABLED(menu, MENU_EMOJI_AND_SYMBOL, !editable || !emoji_menu_enabled)
	}

#undef MENU_ITEM_ACTION_DISABLED
#undef MENU_ITEM_ACTION
#undef MENU_ITEM_DISABLED
#undef MENU_ITEM_CHECKED
}

void LineEdit::set_caret_column(int p_column) {}

LineEdit::LineEdit(const String& p_placeholder)
{
	text_rid = TS->create_shaped_text();
	_create_undo_state();
	deselect();
	set_focus_mode(FOCUS_ALL);
	set_default_cursor_shape(CURSOR_IBEAM);
	set_mouse_filter(MOUSE_FILTER_STOP);
	set_process_unhandled_key_input(true);
	set_caret_blink_enabled(false);
	set_placeholder(p_placeholder);
	set_editable(true); // Initialize to opposite first, so we get past the early-out in set_editable.
}

LineEdit::~LineEdit() { TS->free_rid(text_rid); }

void LineEdit::select_all() {}

void LineEdit::_emit_text_change() {}

void LineEdit::select(int p_from, int p_to) {}

void LineEdit::delete_text(int p_from_column, int p_to_column) {}

void LineEdit::_shape() {}

void LineEdit::set_right_icon(Ref<Texture2D> const&) {}

void LineEdit::set_placeholder(String) {}

void LineEdit::insert_text_at_caret(String) {}

void LineEdit::_set_text(String, bool) {}

void LineEdit::set_editable(bool) {}

void LineEdit::set_caret_blink_enabled(bool) {}

void LineEdit::_reset_caret_blink_timer() {}

void LineEdit::_generate_context_menu() {}

void LineEdit::_edit(bool, bool) {}

void LineEdit::set_secret(bool) {}

void LineEdit::set_horizontal_alignment(HorizontalAlignment) {}

void LineEdit::set_clear_button_enabled(bool) {}

void LineEdit::clear_internal() {}

String LineEdit::_get_accessibility_name() const { return String(); }

// --- line_edit.compat.inc ---

#ifndef DISABLE_DEPRECATED

void LineEdit::_edit_bind_compat_111117() { edit(false); }

void LineEdit::_bind_compatibility_methods() {}

#endif // DISABLE_DEPRECATED

