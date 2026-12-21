/**************************************************************************/
/*  scene_tree.cc                                                         */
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

#include "scene/main/scene_tree.hh"

#include "core/os/os.hh"
#include "core/io/resource_io.hh"
#include "core/io/net_socket.hh"
#include "servers/display/display_server.hh"

#ifndef _3D_DISABLED
#endif // _3D_DISABLED

#ifndef PHYSICS_2D_DISABLED
#endif // PHYSICS_2D_DISABLED

#ifndef PHYSICS_3D_DISABLED
#endif // PHYSICS_3D_DISABLED

// ---------------------------------------------------------------------------
// SceneTreeTimer
// ---------------------------------------------------------------------------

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

void SceneTreeTimer::release_connections() {}

// ---------------------------------------------------------------------------
// SceneTree
// ---------------------------------------------------------------------------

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

#ifndef _3D_DISABLED
	ModelImporter3D::clear_cache();
#endif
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

	Ref<Material> _debug_material = Ref<Material>(memnew(Material(Material::KIND_STANDARD_3D)));
	_debug_material->set_shading_mode(Material::SHADING_MODE_UNSHADED);
	_debug_material->set_transparency(Material::TRANSPARENCY_ALPHA);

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

	Ref<Material> material = Ref<Material>(memnew(Material(Material::KIND_STANDARD_3D)));
	material->set_shading_mode(Material::SHADING_MODE_UNSHADED);
	material->set_transparency(Material::TRANSPARENCY_ALPHA);
	material->set_render_priority(Material::RENDER_PRIORITY_MIN + 1);
	material->set_cull_mode(Material::CULL_BACK);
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

static void (*s_clear_runtime_hook)() = nullptr;
static Node::DestroyObserverFunc s_node_destroy_observer = nullptr;
static Node::ExternalScriptCheckFunc s_node_ext_script_check = nullptr;
static Node::ExternalScriptNotifyFunc s_node_ext_script_notify = nullptr;

void SceneTree::set_clear_runtime_hook(void (*p_hook)())
{
	s_clear_runtime_hook = p_hook;
}

void Node::set_runtime_script_hooks(DestroyObserverFunc p_on_destroy,
	ExternalScriptCheckFunc p_is_external_script, ExternalScriptNotifyFunc p_on_script_notify)
{
	s_node_destroy_observer = p_on_destroy;
	s_node_ext_script_check = p_is_external_script;
	s_node_ext_script_notify = p_on_script_notify;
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
		_flush_ugc();
		process_timers(p_time, true);
		process_tweens(p_time, true);
	}
	flush_transform_notifications();
	_flush_delete_queue();
	_call_idle_callbacks();
	return data->_quit;
}

void SceneTree::begin_process_frame(double p_time)
{
	if (!data) {
		return;
	}
	data->process_time = p_time;
	flush_transform_notifications();
	if (!s_scene_tree_editor_preview) {
		_process(false);
	}
}

bool SceneTree::end_process_frame(double p_time)
{
	if (!data) {
		return true;
	}
	if (!s_scene_tree_editor_preview) {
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

bool SceneTree::process(double p_time)
{
	if (!data) {
		return true;
	}
	begin_process_frame(p_time);
	return end_process_frame(p_time);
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
	data->root->set_global_canvas_transform(Transform2D());
	data->root->set_content_scale_size(Size2i());
	data->root->set_content_scale_mode(Window::CONTENT_SCALE_MODE_DISABLED);
	data->root->set_content_scale_aspect(Window::CONTENT_SCALE_ASPECT_IGNORE);
	data->root->set_content_scale_stretch(Window::CONTENT_SCALE_STRETCH_FRACTIONAL);
	data->root->set_content_scale_factor(1.0f);
	if (s_clear_runtime_hook) {
		s_clear_runtime_hook();
	}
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

static void _draw_vscn_circle_item(CanvasItem* p_item)
{
	if (!p_item) {
		return;
	}
	Size2 sz = p_item->get_custom_draw_size();
	if (sz.x <= 0.0f || sz.y <= 0.0f) {
		return;
	}
	float rx = sz.x * 0.5f;
	float ry = sz.y * 0.5f;
	if (Math::is_equal_approx(rx, ry)) {
		p_item->draw_circle(Point2(), rx, Color(1.0f, 1.0f, 1.0f, 1.0f));
	} else {
		Vector<Point2> pts;
		pts.resize(32);
		for (int i = 0; i < 32; i++) {
			float a = (Math::TAU * (float)i) / 32.0f;
			pts.write[i] = Point2(Math::cos(a) * rx, Math::sin(a) * ry);
		}
		p_item->draw_colored_polygon(pts, Color(1.0f, 1.0f, 1.0f, 1.0f));
	}
}

static void _draw_vscn_triangle_item(CanvasItem* p_item)
{
	if (!p_item) {
		return;
	}
	Size2 sz = p_item->get_custom_draw_size();
	if (sz.x <= 0.0f || sz.y <= 0.0f) {
		return;
	}
	Vector<Point2> pts;
	pts.resize(3);
	pts.write[0] = Point2(0.0f, -sz.y * 0.5f);
	pts.write[1] = Point2(sz.x * 0.5f, sz.y * 0.5f);
	pts.write[2] = Point2(-sz.x * 0.5f, sz.y * 0.5f);
	p_item->draw_colored_polygon(pts, Color(1.0f, 1.0f, 1.0f, 1.0f));
}

static Ref<StandardMaterial3D> _make_vscn_material3d(const Color& p_col, const Ref<ImageTexture>& p_tex, float p_rough = 0.42f, float p_metal = 0.08f)
{
	Ref<StandardMaterial3D> mat = memnew(StandardMaterial3D);
	mat->set_albedo(p_col);
	mat->set_roughness(p_rough);
	mat->set_metallic(p_metal);
	if (p_tex.is_valid()) {
		mat->set_texture(StandardMaterial3D::TEXTURE_ALBEDO, p_tex);
	}
	return mat;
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
	bool any_3d_spawned = false;
	bool has_env_3d = false;
	bool has_light_3d = false;
	bool has_cam_3d = false;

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

		if (row_index == 0 && (type_name == "Node2D" || type_name == "Node" || type_name == "Node3D") && tex_path.is_empty() && script_path.is_empty()) {
			Node* container = nullptr;
			if (type_name == "Node3D") {
				container = memnew(Node3D);
				any_3d_spawned = true;
			} else {
				Node2D* c2 = memnew(Node2D);
				c2->set_position(Point2(x, y));
				container = c2;
			}
			container->set_name(name.is_empty() ? "MainScene" : name);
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

		// Consistent 3D mapping matching EditorUI's 3D wireframe grid:
		const float cx3 = (x - 240.0f) / 80.0f;
		const float cz3 = (y - 200.0f) / 80.0f;
		const float hw3 = MAX(0.25f, w / 180.0f);
		const float hh3 = MAX(0.25f, h / 120.0f);

		if (type_name == "Sprite2D" || type_name == "Rect2D") {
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
		} else if (type_name == "Circle2D" || type_name == "Triangle2D") {
			Node2D* shape2d = memnew(Node2D);
			shape2d->set_position(center_pos);
			shape2d->set_custom_draw_size(Size2(w, h));
			shape2d->set_self_modulate(col);
			shape2d->draw_callback = (type_name == "Circle2D") ? &_draw_vscn_circle_item : &_draw_vscn_triangle_item;
			created = shape2d;
		} else if (type_name == "Camera2D") {
			Camera2D* cam2 = memnew(Camera2D);
			cam2->set_position(center_pos);
			created = cam2;
		} else if (type_name == "StaticBody2D" || type_name == "RigidBody2D" || type_name == "CharacterBody2D" ||
				   type_name == "CircleBody2D" || type_name == "CapsuleBody2D") {
			PhysicsBody2D::BodyMode bmode = PhysicsBody2D::MODE_STATIC;
			if (type_name == "RigidBody2D" || type_name == "CircleBody2D") {
				bmode = PhysicsBody2D::MODE_RIGID;
			} else if (type_name == "CharacterBody2D" || type_name == "CapsuleBody2D") {
				bmode = PhysicsBody2D::MODE_CHARACTER;
			}
			PhysicsBody2D* body = memnew(PhysicsBody2D(bmode));
			body->set_position(center_pos);

			CollisionShape2D* cs = memnew(CollisionShape2D);
			const bool use_circle = (type_name == "CircleBody2D") ||
									(bmode == PhysicsBody2D::MODE_RIGID && Math::is_equal_approx(w, h));
			if (type_name == "CapsuleBody2D") {
				Ref<Shape2D> cap = memnew(Shape2D(Shape2D::SHAPE_CAPSULE));
				cap->set_radius(w * 0.5f);
				cap->set_height(MAX(w, h));
				cs->set_shape(cap);
			} else if (use_circle) {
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
				body->draw_callback = (use_circle || type_name == "CapsuleBody2D")
										 ? &_draw_vscn_circle_item
										 : &_draw_vscn_box_item;
			}
			created = body;
		} else if (type_name == "Model3D" || type_name == "Mesh3D" ||
				   (!tex_path.is_empty() && ModelImporter3D::is_supported_extension(tex_path) &&
					type_name != "StaticBody3D" && type_name != "RigidBody3D" && type_name != "CharacterBody3D")) {
			any_3d_spawned = true;
			if (type_name == "Mesh3D") {
				Ref<ArrayMesh> loaded_m = ModelImporter3D::load_mesh(tex_path);
				MeshInstance3D* mi = memnew(MeshInstance3D);
				if (loaded_m.is_valid()) {
					mi->set_mesh(loaded_m);
				}
				if (tex.is_valid()) {
					mi->set_material_override(_make_vscn_material3d(col, tex));
				}
				mi->set_position(Vector3(cx3, 0.0f, cz3));
				created = mi;
			} else {
				Node3D* model_inst = ModelImporter3D::instantiate_scene(tex_path);
				if (!model_inst) {
					model_inst = memnew(Node3D);
				}
				model_inst->set_position(Vector3(cx3, 0.0f, cz3));
				created = model_inst;
			}
		} else if (type_name == "Box3D" || type_name == "Sphere3D" || type_name == "Capsule3D" ||
				   type_name == "Cylinder3D" || type_name == "Cone3D" || type_name == "Prism3D" ||
				   type_name == "Torus3D" || type_name == "Plane3D" || type_name == "Text3D") {
			any_3d_spawned = true;
			MeshInstance3D* mi = memnew(MeshInstance3D);
			Ref<PrimitiveMesh> pm;
			float pos_y = hh3;
			if (type_name == "Sphere3D") {
				pm = memnew(PrimitiveMesh(PrimitiveMesh::MESH_SPHERE));
				pm->set_radius(hw3);
				pm->set_height(hw3 * 2.0f);
				pos_y = hw3;
			} else if (type_name == "Capsule3D") {
				pm = memnew(PrimitiveMesh(PrimitiveMesh::MESH_CAPSULE));
				pm->set_radius(hw3 * 0.75f);
				pm->set_height(MAX(hw3 * 1.6f, hh3 * 2.0f));
			} else if (type_name == "Cylinder3D" || type_name == "Cone3D") {
				pm = memnew(PrimitiveMesh(PrimitiveMesh::MESH_CYLINDER));
				pm->set_top_radius(type_name == "Cone3D" ? 0.0f : hw3);
				pm->set_bottom_radius(hw3);
				pm->set_height(hh3 * 2.0f);
			} else if (type_name == "Prism3D") {
				pm = memnew(PrimitiveMesh(PrimitiveMesh::MESH_PRISM));
				pm->set_size(Vector3(hw3 * 2.0f, hh3 * 2.0f, hw3 * 2.0f));
			} else if (type_name == "Torus3D") {
				pm = memnew(PrimitiveMesh(PrimitiveMesh::MESH_TORUS));
				pm->set_inner_radius(MAX(0.1f, hw3 * 0.48f));
				pm->set_outer_radius(MAX(0.25f, hw3));
				pos_y = MAX(0.4f, hh3 * 0.5f);
			} else if (type_name == "Plane3D") {
				pm = memnew(PrimitiveMesh(PrimitiveMesh::MESH_PLANE));
				pm->set_size(Size2(MAX(2.0f, hw3 * 6.0f), MAX(2.0f, hh3 * 6.0f)));
				pos_y = 0.0f;
			} else if (type_name == "Text3D") {
				pm = memnew(PrimitiveMesh(PrimitiveMesh::MESH_TEXT));
				pm->set_text(name.is_empty() ? String("Voltaire 3D") : name);
				pm->set_pixel_size(0.025f);
				pm->set_depth(0.14f);
			} else {
				pm = memnew(PrimitiveMesh(PrimitiveMesh::MESH_BOX));
				pm->set_size(Vector3(hw3 * 2.0f, hh3 * 2.0f, hw3 * 2.0f));
			}
			mi->set_mesh(pm);
			mi->set_material_override(_make_vscn_material3d(col, tex));
			mi->set_position(Vector3(cx3, pos_y, cz3));
			created = mi;
		} else if (type_name == "StaticBody3D" || type_name == "RigidBody3D" || type_name == "CharacterBody3D") {
			any_3d_spawned = true;
			PhysicsBody3D::BodyMode m3 = PhysicsBody3D::MODE_STATIC;
			if (type_name == "RigidBody3D") {
				m3 = PhysicsBody3D::MODE_RIGID;
			} else if (type_name == "CharacterBody3D") {
				m3 = PhysicsBody3D::MODE_CHARACTER;
			}
			PhysicsBody3D* b3 = memnew(PhysicsBody3D(m3));
			Ref<ArrayMesh> custom_mesh;
			if (!tex_path.is_empty() && ModelImporter3D::is_supported_extension(tex_path)) {
				custom_mesh = ModelImporter3D::load_mesh(tex_path);
			}
			if (custom_mesh.is_valid()) {
				b3->set_position(Vector3(cx3, (m3 == PhysicsBody3D::MODE_RIGID ? 2.5f : 0.0f), cz3));
				Ref<Shape3D> mshape = (m3 == PhysicsBody3D::MODE_STATIC)
										  ? custom_mesh->create_trimesh_shape()
										  : custom_mesh->create_convex_shape();
				if (mshape.is_valid()) {
					CollisionShape3D* cs3 = memnew(CollisionShape3D);
					cs3->set_shape(mshape);
					b3->add_child(cs3);
				}
				MeshInstance3D* vis3 = memnew(MeshInstance3D);
				vis3->set_name("Mesh");
				vis3->set_mesh(custom_mesh);
				b3->add_child(vis3);
			} else {
				const float sy3 = (m3 == PhysicsBody3D::MODE_STATIC && w >= 240.0f) ? 0.5f : (hh3 * 2.0f);
				const float py3 = (m3 == PhysicsBody3D::MODE_STATIC && w >= 240.0f) ? -0.25f : (hh3 + (m3 == PhysicsBody3D::MODE_RIGID ? 2.5f : 0.0f));
				const Vector3 bsz(hw3 * 2.0f, sy3, hw3 * 2.0f);
				b3->set_position(Vector3(cx3, py3, cz3));
				CollisionShape3D* cs3 = memnew(CollisionShape3D);
				Ref<Shape3D> box3 = memnew(Shape3D(Shape3D::SHAPE_BOX));
				box3->set_size(bsz);
				cs3->set_shape(box3);
				b3->add_child(cs3);

				MeshInstance3D* vis3 = memnew(MeshInstance3D);
				vis3->set_name("Mesh");
				Ref<PrimitiveMesh> pm = memnew(PrimitiveMesh(PrimitiveMesh::MESH_BOX));
				pm->set_size(bsz);
				vis3->set_mesh(pm);
				vis3->set_material_override(_make_vscn_material3d(col, tex));
				b3->add_child(vis3);
			}
			created = b3;
		} else if (type_name == "DirectionalLight3D" || type_name == "OmniLight3D" || type_name == "SpotLight3D") {
			any_3d_spawned = true;
			has_light_3d = true;
			RSE::LightType ltype = RSE::LIGHT_DIRECTIONAL;
			if (type_name == "OmniLight3D") {
				ltype = RSE::LIGHT_OMNI;
			} else if (type_name == "SpotLight3D") {
				ltype = RSE::LIGHT_SPOT;
			}
			Light3D* lt = memnew(Light3D(ltype));
			lt->set_color(col);
			lt->set_param(Light3D::PARAM_ENERGY, ltype == RSE::LIGHT_DIRECTIONAL ? 1.45f : 2.2f);
			if (ltype != RSE::LIGHT_DIRECTIONAL) {
				lt->set_param(Light3D::PARAM_RANGE, 18.0f);
				if (ltype == RSE::LIGHT_SPOT) {
					lt->set_param(Light3D::PARAM_SPOT_ANGLE, 38.0f);
					lt->set_shadow(true);
				}
				lt->set_position(Vector3(cx3, MAX(2.5f, hh3 * 3.0f), cz3));
			} else {
				lt->set_shadow(true);
				lt->set_position(Vector3(8.0f, 14.0f, 10.0f));
				lt->set_rotation_degrees(Vector3(-48.0f, 35.0f, 0.0f));
			}
			created = lt;
		} else if (type_name == "Camera3D") {
			any_3d_spawned = true;
			has_cam_3d = true;
			Camera3D* cam3 = memnew(Camera3D);
			cam3->set_perspective(65.0f, 0.1f, 350.0f);
			cam3->set_position(Vector3(cx3, MAX(4.0f, hh3 * 3.5f), MAX(6.5f, cz3 + 8.0f)));
			cam3->set_rotation_degrees(Vector3(-24.0f, 0.0f, 0.0f));
			created = cam3;
		} else if (type_name == "WorldEnvironment") {
			any_3d_spawned = true;
			has_env_3d = true;
			WorldEnvironment* we = memnew(WorldEnvironment);
			Ref<Environment> env = memnew(Environment);
			env->set_background(Environment::BG_COLOR);
			env->set_bg_color(col);
			env->set_ambient_source(Environment::AMBIENT_SOURCE_COLOR);
			env->set_ambient_light_color(col.lightened(0.35f));
			env->set_ambient_light_energy(0.65f);
			env->set_tonemapper(Environment::TONE_MAPPER_ACES);
			env->set_glow_enabled(true);
			we->set_environment(env);
			created = we;
		} else if (type_name == "ToneSfxPlayer" || type_name == "AudioStreamPlayer") {
			AudioStreamPlayer* ap = memnew(AudioStreamPlayer);
			const int sr = 44100;
			const int frames = (int)(sr * 0.24f);
			Vector<uint8_t> pcm;
			pcm.resize(frames * 2);
			uint8_t* dst = pcm.ptrw();
			double phase = 0.0;
			const float base_hz = 330.0f + CLAMP(col.g, 0.0f, 1.0f) * 330.0f;
			for (int i = 0; i < frames; i++) {
				float t = (float)i / (float)frames;
				float hz = base_hz * (1.0f + 0.5f * t);
				float env_a = (t < 0.06f) ? (t / 0.06f) : (1.0f - (t - 0.06f) / 0.94f);
				float s = (float)Math::sin(phase) * env_a * 0.32f;
				phase += (Math::TAU * (double)hz) / (double)sr;
				int16_t v = (int16_t)CLAMP((int)Math::round(s * 32767.0f), -32767, 32767);
				dst[i * 2 + 0] = (uint8_t)(v & 0xFF);
				dst[i * 2 + 1] = (uint8_t)((v >> 8) & 0xFF);
			}
			Ref<AudioStream> wav = memnew(AudioStream(AudioStream::KIND_WAV));
			wav->set_format(AudioStream::FORMAT_16_BITS);
			wav->set_mix_rate((float)sr);
			wav->set_stereo(false);
			wav->set_data(pcm);
			ap->set_stream(wav);
			if (!is_editor_preview()) {
				ap->set_autoplay(true);
			}
			created = ap;
		} else if (type_name == "Timer") {
			Timer* tmr = memnew(Timer);
			tmr->set_wait_time(MAX(0.1, (double)w / 60.0));
			tmr->set_autostart(!is_editor_preview());
			created = tmr;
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
			if (!is_editor_preview()) {
				if (Camera3D* c3 = node_as_camera_3d(created)) {
					c3->make_current();
				} else if (type_name == "Camera2D") {
					static_cast<Camera2D*>(created)->make_current();
				}
			}
			if (CanvasItem* ci = node_as_canvas_item(created)) {
				ci->queue_redraw();
			}
			spawned++;
		}
		row_index++;
	}

	if (any_3d_spawned) {
		Node* attach_parent = scene_root ? scene_root : target_parent;
		if (!has_env_3d) {
			WorldEnvironment* we = memnew(WorldEnvironment);
			we->set_name("DefaultEnvironment");
			Ref<Environment> env = memnew(Environment);
			env->set_background(Environment::BG_COLOR);
			env->set_bg_color(Color(0.06f, 0.08f, 0.12f, 1.0f));
			env->set_ambient_source(Environment::AMBIENT_SOURCE_COLOR);
			env->set_ambient_light_color(Color(0.32f, 0.38f, 0.48f, 1.0f));
			env->set_ambient_light_energy(0.65f);
			env->set_tonemapper(Environment::TONE_MAPPER_ACES);
			we->set_environment(env);
			attach_parent->add_child(we);
		}
		if (!has_light_3d) {
			Light3D* sun = memnew(Light3D(RSE::LIGHT_DIRECTIONAL));
			sun->set_name("DefaultSunLight");
			sun->set_shadow(true);
			sun->set_param(Light3D::PARAM_ENERGY, 1.4f);
			attach_parent->add_child(sun);
			sun->look_at_from_position(Vector3(8.0f, 14.0f, 10.0f), Vector3(0.0f, 0.0f, 0.0f));
		}
		if (!has_cam_3d && !is_editor_preview()) {
			Camera3D* cam = memnew(Camera3D);
			cam->set_name("DefaultCamera3D");
			cam->set_perspective(65.0f, 0.1f, 350.0f);
			attach_parent->add_child(cam);
			cam->look_at_from_position(Vector3(0.0f, 6.5f, 11.0f), Vector3(0.0f, 0.8f, 0.0f));
			cam->make_current();
		}
	}

	return spawned;
}

#if defined(UNIX_ENABLED) && !defined(WEB_ENABLED)
#include <dlfcn.h>
#endif

// ---------------------------------------------------------------------------

#ifndef _3D_DISABLED


// ---------------------------------------------------------------------------
// SceneTreeFTI
// ---------------------------------------------------------------------------

#ifdef DEV_ENABLED

// Optional DEV_ENABLED list-integrity check macro: GODOT_SCENE_TREE_FTI_EXTRA_CHECKS.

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


#include "core/version_generated.gen.h"

// ---------------------------------------------------------------------------
// MultiplayerAPI
// ---------------------------------------------------------------------------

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

void MultiplayerAPI::set_multiplayer_peer(const Ref<PacketPeer>& p_peer) {}

Ref<PacketPeer> MultiplayerAPI::get_multiplayer_peer() { return Ref<PacketPeer>(); }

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
	Vector<uint8_t> p_data, int p_to, PacketPeer::TransferMode p_mode, int p_channel)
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


#include "core/io/file_access.hh"
#include "core/os/mutex.hh"
#include "core/os/memory.hh"

// ---------------------------------------------------------------------------
// HTTPRequest
// ---------------------------------------------------------------------------

class Thread;
class Timer;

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

	Ref<StreamPeer> decompressor;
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
		decompressor.instantiate(StreamPeer::KIND_GZIP);
		decompressor->start_decompression(false, get_download_chunk_size());
	}
	else if (content_encoding == "deflate") {
		decompressor.instantiate(StreamPeer::KIND_GZIP);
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

#include "core/string/ustring.hh"
#include "core/io/ip.hh"

// ---------------------------------------------------------------------------
// Node
// ---------------------------------------------------------------------------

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
}

void Node::remove_child_notify(Node* p_child)
{
}

void Node::move_child_notify(Node* p_child)
{
}

void Node::owner_changed_notify() {}

void Node::_physics_interpolated_changed()
{
	if ((node_type_flags & NODE_FLAG_CANVAS_ITEM) && canvas_item.is_valid()) {
		Renderer::canvas_item_set_interpolated(canvas_item, is_physics_interpolated());
	}
}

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
	if (s_node_destroy_observer) {
		s_node_destroy_observer(this);
	}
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
	if (ci_state) {
		if (Renderer::data && canvas_item.is_valid()) {
			Renderer::free_rid(canvas_item);
		}
		memdelete(ci_state);
		ci_state = nullptr;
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

	Viewport* self_vp = node_as_viewport(this);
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

	PhysicsBody2D* body_2d = node_as_physics_body_2d(p_node);
	Node2D* node_2d = node_as_node_2d(p_node);
	Node3D* node_3d = node_as_node_3d(p_node);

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
				Node2D* tn = node_as_node_2d(targets[t]);
				if (tn && tn != node_2d && tn->is_inside_tree()) {
					if (my_pos.distance_to(tn->get_global_position()) <= hit_r) {
						if (PhysicsBody2D* pb = node_as_physics_body_2d(tn)) {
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
		if (!data.script_source.is_empty() && s_node_ext_script_check && s_node_ext_script_notify &&
			s_node_ext_script_check(data.script_path, data.script_source)) {
			s_node_ext_script_notify(this, NOTIFICATION_EXIT_TREE, 0.0);
		}
		_exit_tree();
	} break;
	case NOTIFICATION_READY: {
		if (!data.script_source.is_empty() && is_inside_tree() && s_node_ext_script_check &&
			s_node_ext_script_notify && s_node_ext_script_check(data.script_path, data.script_source)) {
			s_node_ext_script_notify(this, NOTIFICATION_READY, 0.0);
		}
	} break;
	case NOTIFICATION_PROCESS: {
		double dt = get_process_delta_time();
		_process(dt);
		if (data.process_callback && is_inside_tree()) {
			data.process_callback(this, dt, data.user_data);
		}
		if (!data.script_source.is_empty() && is_inside_tree()) {
			if (s_node_ext_script_check && s_node_ext_script_notify &&
				s_node_ext_script_check(data.script_path, data.script_source)) {
				s_node_ext_script_notify(this, NOTIFICATION_PROCESS, dt);
			} else {
				Pair<double, Size2>& ex = _node_vscn_extra[this];
				_evaluate_node_script(this, data.script_source, dt, false,
					data.script_velocity, data.script_lifetime, ex.first, data.script_initialized);
			}
		}
	} break;
	case NOTIFICATION_PHYSICS_PROCESS: {
		double dt = get_physics_process_delta_time();
		_physics_process(dt);
		if (data.physics_process_callback && is_inside_tree()) {
			data.physics_process_callback(this, dt, data.user_data);
		}
		if (!data.script_source.is_empty() && is_inside_tree()) {
			if (s_node_ext_script_check && s_node_ext_script_notify &&
				s_node_ext_script_check(data.script_path, data.script_source)) {
				s_node_ext_script_notify(this, NOTIFICATION_PHYSICS_PROCESS, dt);
			} else {
				Pair<double, Size2>& ex = _node_vscn_extra[this];
				_evaluate_node_script(this, data.script_source, dt, true,
					data.script_velocity, data.script_lifetime, ex.first, data.script_initialized);
			}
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


// ---------------------------------------------------------------------------
// InstancePlaceholder
// ---------------------------------------------------------------------------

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


#include "core/templates/rb_set.hh"

// ---------------------------------------------------------------------------
// ResourcePreloader
// ---------------------------------------------------------------------------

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



// ---------------------------------------------------------------------------
// Timer
// ---------------------------------------------------------------------------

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


// ---------------------------------------------------------------------------
// StatusIndicator
// ---------------------------------------------------------------------------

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

// ---------------------------------------------------------------------------
// ViewportTexture Scene Hooks (registered into Texture2D::viewport_ops)
// ---------------------------------------------------------------------------

struct ViewportTextureSceneOps {
static void reset_local(Texture2D* p_tex)
{
	ViewportTextureData* vd = p_tex->_get_viewport_data();
	if (!vd) {
		return;
	}
	if (vd->vp) {
		static_cast<Viewport*>(vd->vp)->vp.viewport_textures.erase(p_tex);
		vd->vp = nullptr;
	}
	if (vd->proxy.is_valid() && vd->proxy_ph.is_null()) {
		vd->proxy_ph = Renderer::texture_2d_placeholder_create();
		Renderer::texture_proxy_update(vd->proxy, vd->proxy_ph);
	}
}

static int get_width(const Texture2D* p_tex)
{
	const ViewportTextureData* vd = p_tex->_get_viewport_data();
	if (!vd || !vd->vp) {
		p_tex->_err_print_viewport_not_set();
		return 0;
	}
	Viewport* v = static_cast<Viewport*>(vd->vp);
	if (v->is_sub_viewport()) {
		return v->vp.size.width;
	}
	return v->vp.size.width * v->get_stretch_transform().get_scale().width;
}

static int get_height(const Texture2D* p_tex)
{
	const ViewportTextureData* vd = p_tex->_get_viewport_data();
	if (!vd || !vd->vp) {
		p_tex->_err_print_viewport_not_set();
		return 0;
	}
	Viewport* v = static_cast<Viewport*>(vd->vp);
	if (v->is_sub_viewport()) {
		return v->vp.size.height;
	}
	return v->vp.size.height * v->get_stretch_transform().get_scale().height;
}

static Size2 get_size(const Texture2D* p_tex)
{
	const ViewportTextureData* vd = p_tex->_get_viewport_data();
	if (!vd || !vd->vp) {
		p_tex->_err_print_viewport_not_set();
		return Size2();
	}
	Viewport* v = static_cast<Viewport*>(vd->vp);
	if (v->is_sub_viewport()) {
		return v->vp.size;
	}
	Size2 scale = v->get_stretch_transform().get_scale();
	return Size2(v->vp.size.width * scale.width, v->vp.size.height * scale.height).ceil();
}

static RID get_rid(const Texture2D* p_tex)
{
	ViewportTextureData* vd = const_cast<Texture2D*>(p_tex)->_ensure_viewport_data();
	if (vd->proxy.is_null()) {
		vd->proxy_ph = Renderer::texture_2d_placeholder_create();
		vd->proxy = Renderer::texture_proxy_create(vd->proxy_ph);
	}
	return vd->proxy;
}

static Ref<Image> get_image(const Texture2D* p_tex)
{
	const ViewportTextureData* vd = p_tex->_get_viewport_data();
	if (!vd || !vd->vp) {
		p_tex->_err_print_viewport_not_set();
		return Ref<Image>();
	}
	return Renderer::texture_2d_get(static_cast<Viewport*>(vd->vp)->vp.texture_rid);
}

static void cleanup(Texture2D* p_tex)
{
	ViewportTextureData* vd = p_tex->_get_viewport_data();
	if (!vd) {
		return;
	}
	if (vd->vp) {
		static_cast<Viewport*>(vd->vp)->vp.viewport_textures.erase(p_tex);
		vd->vp = nullptr;
	}
	if (Renderer::data) {
		if (vd->proxy_ph.is_valid()) {
			Renderer::free_rid(vd->proxy_ph);
			vd->proxy_ph = RID();
		}
		if (vd->proxy.is_valid()) {
			Renderer::free_rid(vd->proxy);
			vd->proxy = RID();
		}
	}
}

ViewportTextureSceneOps() {
	Texture2D::viewport_ops.get_width = &ViewportTextureSceneOps::get_width;
	Texture2D::viewport_ops.get_height = &ViewportTextureSceneOps::get_height;
	Texture2D::viewport_ops.get_size = &ViewportTextureSceneOps::get_size;
	Texture2D::viewport_ops.get_rid = &ViewportTextureSceneOps::get_rid;
	Texture2D::viewport_ops.get_image = &ViewportTextureSceneOps::get_image;
	Texture2D::viewport_ops.reset_local_to_scene = &ViewportTextureSceneOps::reset_local;
	Texture2D::viewport_ops.cleanup = &ViewportTextureSceneOps::cleanup;
}
};
static ViewportTextureSceneOps _s_vp_tex_ops_binder;

// ---------------------------------------------------------------------------
// Viewport
// ---------------------------------------------------------------------------

void Viewport::_sub_window_update_order()
{
	if (vp.gui_sub_windows.size() < 2) {
		return;
	}

	// Reorder 'always on top' windows.
	int last_index = vp.gui_sub_windows.size() - 1;
	for (int index = last_index, insert_index = last_index; index >= 0; index--) {
		SubWindow sw = vp.gui_sub_windows[index];
		Window* parent_window = sw.first.first->get_parent_visible_window();
		bool parent_is_always_on_top =
			(parent_window != nullptr) && parent_window->get_flag(Window::FLAG_ALWAYS_ON_TOP);
		if (sw.first.first->get_flag(Window::FLAG_ALWAYS_ON_TOP) ||
			(parent_is_always_on_top && sw.first.first->is_exclusive())) {
			if (index != insert_index) {
				vp.gui_sub_windows.remove_at(index);
				vp.gui_sub_windows.insert(insert_index, sw);
			}
			insert_index--;
		}
	}

	// Reorder exclusive children.
	for (int parent_index = 0; parent_index < vp.gui_sub_windows.size(); parent_index++) {
		Window* exclusive_child = vp.gui_sub_windows[parent_index].first.first->get_exclusive_child();
		if (exclusive_child != nullptr && exclusive_child->is_visible()) {
			int child_index = _sub_window_find(exclusive_child);
			if (child_index < parent_index) {
				SubWindow sw = vp.gui_sub_windows[child_index];
				vp.gui_sub_windows.remove_at(child_index);
				vp.gui_sub_windows.insert(parent_index, sw);
			}
		}
	}

	for (int i = 0; i < vp.gui_sub_windows.size(); i++) {
		Renderer::canvas_item_set_draw_index(vp.gui_sub_windows[i].first.second, i);
	}
}

void Viewport::_sub_window_register(Window* p_window)
{
	ERR_FAIL_COND(!is_inside_tree());
	for (int i = 0; i < vp.gui_sub_windows.size(); i++) {
		ERR_FAIL_COND(vp.gui_sub_windows[i].first.first == p_window);
	}

	if (vp.gui_sub_windows.is_empty()) {
		vp.subwindow_canvas = Renderer::canvas_create();
		Renderer::viewport_attach_canvas(vp.viewport, vp.subwindow_canvas);
		Renderer::viewport_set_canvas_stacking(vp.viewport, vp.subwindow_canvas, SUBWINDOW_CANVAS_LAYER, 0);
	}
	SubWindow sw;
	sw.first.second = Renderer::canvas_item_create();
	Renderer::canvas_item_set_parent(sw.first.second, vp.subwindow_canvas);
	sw.first.first = p_window;
	vp.gui_sub_windows.push_back(sw);

	if (vp.gui_subwindow_drag == SUB_WINDOW_DRAG_DISABLED) {
		if (p_window->get_flag(Window::FLAG_NO_FOCUS)) {
			_sub_window_update_order();
		}
		else {
			_sub_window_grab_focus(p_window);
		}
	}
	else {
		int index = _sub_window_find(vp.gui_currently_dragged_subwindow);
		sw = vp.gui_sub_windows[index];
		vp.gui_sub_windows.remove_at(index);
		vp.gui_sub_windows.push_back(sw);
		_sub_window_update_order();
	}

	Renderer::viewport_set_parent_viewport(p_window->vp.viewport, vp.viewport);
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

	SubWindow& sw = vp.gui_sub_windows.write[index];
	sw.second.second = false;

	Renderer::canvas_item_clear(sw.first.second);
	const Rect2i r = Rect2i(p_window->get_position(), p_window->get_size());

	if (!p_window->get_flag(Window::FLAG_BORDERLESS)) {
		TextServer::set_current_drawn_item_oversampling(get_oversampling());

		Ref<StyleBox> panel = vp.gui_subwindow_focused == p_window
								  ? p_window->_ensure_window_state()->tc_embedded_border
								  : p_window->_ensure_window_state()->tc_embedded_unfocused_border;
		panel->draw(sw.first.second, r);

		// Draw the title bar text.
		Ref<Font> title_font = p_window->_ensure_window_state()->tc_title_font;
		int font_size = p_window->_ensure_window_state()->tc_title_font_size;
		Color title_color = p_window->_ensure_window_state()->tc_title_color;
		int title_height = p_window->_ensure_window_state()->tc_title_height;
		int close_h_ofs = p_window->_ensure_window_state()->tc_close_h_offset;
		int close_v_ofs = p_window->_ensure_window_state()->tc_close_v_offset;

		const real_t title_space = r.size.width - panel->get_minimum_size().x - close_h_ofs;
		if (title_space > 0) {
			TextLine title_text = TextLine(p_window->get_displayed_title(), title_font, font_size);
			title_text.set_width(title_space);
			title_text.set_direction(
				p_window->is_layout_rtl() ? TextServer::DIRECTION_RTL : TextServer::DIRECTION_LTR);
			int x = (r.size.width - title_text.get_size().x) / 2;
			int y = (-title_height - title_text.get_size().y) / 2;

			Color font_outline_color = p_window->_ensure_window_state()->tc_title_outline_modulate;
			int outline_size = p_window->_ensure_window_state()->tc_title_outline_size;
			if (outline_size > 0 && font_outline_color.a > 0) {
				title_text.draw_outline(
					sw.first.second, r.position + Point2(x, y), outline_size, font_outline_color);
			}
			title_text.draw(sw.first.second, r.position + Point2(x, y), title_color);
		}

		bool pressed = vp.gui_subwindow_focused == sw.first.first &&
					   vp.gui_subwindow_drag == SUB_WINDOW_DRAG_CLOSE &&
					   vp.gui_subwindow_drag_close_inside;
		Ref<Texture2D> close_icon =
			pressed ? p_window->_ensure_window_state()->tc_close_pressed : p_window->_ensure_window_state()->tc_close;
		close_icon->draw(
			sw.first.second, r.position + Vector2(r.size.width - close_h_ofs, -close_v_ofs));

		TextServer::set_current_drawn_item_oversampling(0.0);
	}

	const Transform2D xform = sw.first.first->_ensure_window_state()->window_transform * sw.first.first->vp.stretch_transform;
	Rect2 vr = xform.xform(sw.first.first->get_visible_rect());
	vr.position += p_window->get_position();
	if (vr != r) {
		Renderer::canvas_item_add_rect(sw.first.second, r, Color());
	}
	Renderer::canvas_item_add_texture_rect(sw.first.second, vr, sw.first.first->get_texture()->get_rid());
}

int Viewport::_sub_window_find(Window* p_window) const
{
	for (int i = 0; i < vp.gui_sub_windows.size(); i++) {
		if (vp.gui_sub_windows[i].first.first == p_window) {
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

	for (ViewportTexture* E : vp.viewport_textures) {
		Node* loc_scene = static_cast<Node*>(E->get_local_scene());
		if (loc_scene && loc_scene->is_inside_tree()) {
			E->_ensure_viewport_data()->path = loc_scene->get_path_to(this);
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
	return vp.viewport;
}

void Viewport::set_use_oversampling(bool p_oversampling)
{
	ERR_MAIN_THREAD_GUARD;
	if (vp.use_font_oversampling == p_oversampling) {
		return;
	}
	vp.use_font_oversampling = p_oversampling;
	_set_size(_get_size(), _get_view_count(), _get_size_2d_override(), _is_size_allocated());
}

bool Viewport::is_using_oversampling() const
{
	ERR_READ_THREAD_GUARD_V(false);
	return vp.use_font_oversampling;
}

void Viewport::set_oversampling_override(float p_oversampling)
{
	ERR_MAIN_THREAD_GUARD;
	if (vp.font_oversampling_override == p_oversampling) {
		return;
	}
	vp.font_oversampling_override = p_oversampling;
	_set_size(_get_size(), _get_view_count(), _get_size_2d_override(), _is_size_allocated());
}

float Viewport::get_oversampling_override() const
{
	ERR_READ_THREAD_GUARD_V(0.0);
	return vp.font_oversampling_override;
}

void Viewport::_check_xr_size()
{
#ifndef XR_DISABLED
	// If our viewport has the use_xr flag set, our size and layout is managed by the XRServer.
	if (vp.use_xr && XRServer::is_initialized()) {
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

Size2i Viewport::_get_size() const { return vp.size; }

Size2 Viewport::_get_size_2d_override() const { return vp.size_2d_override; }

int Viewport::_get_view_count() const { return vp.view_count; }

bool Viewport::_is_size_allocated() const { return vp.size_allocated; }

Rect2 Viewport::get_visible_rect() const
{
	ERR_READ_THREAD_GUARD_V(Rect2());
	Rect2 r;

	if (vp.size == Size2()) {
		r = Rect2(Point2(), DisplayServer::window_get_size());
	}
	else {
		r = Rect2(Point2(), vp.size);
	}

	if (vp.size_2d_override != Size2()) {
		r.size = vp.size_2d_override;
	}
	return r;
}

void Viewport::set_canvas_transform(const Transform2D& p_transform)
{
	ERR_MAIN_THREAD_GUARD;
	vp.canvas_transform = p_transform;

	Renderer::viewport_set_canvas_transform(
		vp.viewport, find_world_2d()->get_canvas(), vp.canvas_transform);
}

Transform2D Viewport::get_canvas_transform() const
{
	ERR_READ_THREAD_GUARD_V(Transform2D());
	return vp.canvas_transform;
}

void Viewport::_update_global_transform()
{
	Transform2D sxform = vp.stretch_transform * vp.global_canvas_transform;

	Renderer::viewport_set_global_canvas_transform(vp.viewport, sxform);
}

void Viewport::set_global_canvas_transform(const Transform2D& p_transform)
{
	ERR_MAIN_THREAD_GUARD;
	vp.global_canvas_transform = p_transform;

	_update_global_transform();
}

Transform2D Viewport::get_global_canvas_transform() const
{
	ERR_READ_THREAD_GUARD_V(Transform2D());
	return vp.global_canvas_transform;
}

void Viewport::_canvas_layer_add(CanvasLayer* p_canvas_layer)
{
	vp.canvas_layers.insert(p_canvas_layer);
}

void Viewport::_canvas_layer_remove(CanvasLayer* p_canvas_layer)
{
	vp.canvas_layers.erase(p_canvas_layer);
}

void Viewport::set_transparent_background(bool p_enable)
{
	ERR_MAIN_THREAD_GUARD;
	vp.transparent_bg = p_enable;
	Renderer::viewport_set_transparent_background(vp.viewport, p_enable);
}

bool Viewport::has_transparent_background() const
{
	ERR_READ_THREAD_GUARD_V(false);
	return vp.transparent_bg;
}

void Viewport::set_use_hdr_2d(bool p_enable)
{
	ERR_MAIN_THREAD_GUARD;
	vp.use_hdr_2d = p_enable;
	Renderer::viewport_set_use_hdr_2d(vp.viewport, p_enable);
}

bool Viewport::is_using_hdr_2d() const
{
	ERR_READ_THREAD_GUARD_V(false);
	return vp.use_hdr_2d;
}

void Viewport::set_world_2d(const Ref<World2D>& p_world_2d)
{
	ERR_MAIN_THREAD_GUARD;
	if (vp.world_2d == p_world_2d) {
		return;
	}

	if (is_inside_tree()) {
		Renderer::viewport_remove_canvas(vp.viewport, vp.current_canvas);
	}

	if (vp.world_2d.is_valid()) {
		vp.world_2d->remove_viewport(this);
	}

	if (p_world_2d.is_valid()) {
		bool do_propagate = vp.world_2d.is_valid() && is_inside_tree();
		vp.world_2d = p_world_2d;
		if (do_propagate) {
			_propagate_world_2d_changed(this);
		}
	}
	else {
		WARN_PRINT("Invalid world_2d");
		vp.world_2d.instantiate();
	}

	vp.world_2d->register_viewport(this);
	_update_audio_listener_2d();

	if (is_inside_tree()) {
		vp.current_canvas = find_world_2d()->get_canvas();
		Renderer::viewport_attach_canvas(vp.viewport, vp.current_canvas);
	}
}

Ref<World2D> Viewport::find_world_2d() const
{
	ERR_READ_THREAD_GUARD_V(Ref<World2D>());
	if (vp.world_2d.is_valid()) {
		return vp.world_2d;
	}
	else if (vp.parent) {
		return vp.parent->find_world_2d();
	}
	else {
		return Ref<World2D>();
	}
}

Ref<World2D> Viewport::get_world_2d() const
{
	ERR_READ_THREAD_GUARD_V(Ref<World2D>());
	return vp.world_2d;
}

Transform2D Viewport::get_stretch_transform() const { return vp.stretch_transform; }

Transform2D Viewport::get_final_transform() const
{
	ERR_READ_THREAD_GUARD_V(Transform2D());
	if (vp_kind != VIEWPORT_SUB_VIEWPORT) {
		return _ensure_window_state()->window_transform * vp.stretch_transform * vp.global_canvas_transform;
	}
	return vp.stretch_transform * vp.global_canvas_transform;
}

Ref<ViewportTexture> Viewport::get_texture() const
{
	ERR_READ_THREAD_GUARD_V(Ref<ViewportTexture>());
	return vp.default_texture;
}

void Viewport::set_positional_shadow_atlas_size(int p_size)
{
	ERR_MAIN_THREAD_GUARD;
	vp.positional_shadow_atlas_size = p_size;
	Renderer::viewport_set_positional_shadow_atlas_size(
		vp.viewport, p_size, vp.positional_shadow_atlas_16_bits);
}

int Viewport::get_positional_shadow_atlas_size() const
{
	ERR_READ_THREAD_GUARD_V(0);
	return vp.positional_shadow_atlas_size;
}

void Viewport::set_positional_shadow_atlas_16_bits(bool p_16_bits)
{
	ERR_MAIN_THREAD_GUARD;
	if (vp.positional_shadow_atlas_16_bits == p_16_bits) {
		return;
	}

	vp.positional_shadow_atlas_16_bits = p_16_bits;
	Renderer::viewport_set_positional_shadow_atlas_size(
		vp.viewport, vp.positional_shadow_atlas_size, vp.positional_shadow_atlas_16_bits);
}

bool Viewport::get_positional_shadow_atlas_16_bits() const
{
	ERR_READ_THREAD_GUARD_V(false);
	return vp.positional_shadow_atlas_16_bits;
}

void Viewport::set_positional_shadow_atlas_quadrant_subdiv(
	int p_quadrant, PositionalShadowAtlasQuadrantSubdiv p_subdiv)
{
	ERR_MAIN_THREAD_GUARD;
	ERR_FAIL_INDEX(p_quadrant, 4);
	ERR_FAIL_INDEX(p_subdiv, SHADOW_ATLAS_QUADRANT_SUBDIV_MAX);

	if (vp.positional_shadow_atlas_quadrant_subdiv[p_quadrant] == p_subdiv) {
		return;
	}

	vp.positional_shadow_atlas_quadrant_subdiv[p_quadrant] = p_subdiv;
	static const int subdiv[SHADOW_ATLAS_QUADRANT_SUBDIV_MAX] = {0, 1, 4, 16, 64, 256, 1024};

	Renderer::viewport_set_positional_shadow_atlas_quadrant_subdivision(
		vp.viewport, p_quadrant, subdiv[p_subdiv]);
}

Viewport::PositionalShadowAtlasQuadrantSubdiv Viewport::get_positional_shadow_atlas_quadrant_subdiv(
	int p_quadrant) const
{
	ERR_READ_THREAD_GUARD_V(SHADOW_ATLAS_QUADRANT_SUBDIV_DISABLED);
	ERR_FAIL_INDEX_V(p_quadrant, 4, SHADOW_ATLAS_QUADRANT_SUBDIV_DISABLED);
	return vp.positional_shadow_atlas_quadrant_subdiv[p_quadrant];
}

Vector2 Viewport::get_mouse_position() const
{
	ERR_READ_THREAD_GUARD_V(Vector2());
	if (get_section_root_viewport() != SceneTree::get_root()) {
		// Rely on the most recent mouse coordinate from an InputEventMouse in push_input.
		// In this case get_screen_transform is not applicable, because it is ambiguous.
		return vp.gui_last_mouse_pos;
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
	vp.gui_tooltip_control = nullptr;
	vp.gui_tooltip_text = "";

	if (vp.gui_tooltip_timer.is_valid()) {
		vp.gui_tooltip_timer->release_connections();
		vp.gui_tooltip_timer = Ref<SceneTreeTimer>();
	}
	if (vp.gui_tooltip_popup) {
		vp.gui_tooltip_popup->queue_free();
	}
}

void Viewport::cancel_tooltip() { _gui_cancel_tooltip(); }

void Viewport::show_tooltip(Control* p_control)
{
	if (!p_control) {
		return;
	}

	if (vp.gui_tooltip_timer.is_valid()) {
		vp.gui_tooltip_timer->release_connections();
		vp.gui_tooltip_timer = Ref<SceneTreeTimer>();
	}
	vp.gui_tooltip_control = p_control;
	_gui_show_tooltip_at(p_control->get_size() / 2);
}

void Viewport::_gui_show_tooltip() { _gui_show_tooltip_at(vp.gui_last_mouse_pos); }

// `gui_find_control` doesn't take embedded windows into account. So the caller of this function
// needs to make sure, that there is no embedded window at the specified position.
Control* Viewport::gui_find_control(const Point2& p_global)
{
	ERR_MAIN_THREAD_GUARD_V(nullptr);

	_gui_sort_roots();

	for (List<Control*>::Element* E = vp.gui_roots.back(); E; E = E->prev()) {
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
	vp.gui_roots_order_dirty = true;
	return vp.gui_roots.push_back(p_control);
}

void Viewport::gui_set_root_order_dirty()
{
	ERR_MAIN_THREAD_GUARD;
	vp.gui_roots_order_dirty = true;
}

void Viewport::_gui_force_drag_start()
{
	Viewport* section_root = get_section_root_viewport();
	section_root->vp.gui_global_dragging = true;
}

void Viewport::_gui_force_drag_cancel()
{
	Viewport* section_root = get_section_root_viewport();
	section_root->vp.gui_global_dragging = false;
}

void Viewport::_gui_remove_root_control(List<Control*>::Element* RI) { vp.gui_roots.erase(RI); }

void Viewport::_gui_unfocus_control(Control* p_control)
{
	if (vp.gui_key_focus == p_control) {
		vp.gui_key_focus->release_focus();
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
	return (!p_ignore_hidden_focus || !vp.gui_hide_focus) && vp.gui_key_focus == p_control;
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

	int title_height = p_subwindow->_ensure_window_state()->tc_title_height;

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

	int limit = p_subwindow->_ensure_window_state()->tc_resize_margin;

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
	if (vp.gui_subwindow_drag != SUB_WINDOW_DRAG_DISABLED) {
		ERR_FAIL_NULL_V(vp.gui_currently_dragged_subwindow, false);

		if (p_event.type == InputEventType::MOUSE_BUTTON && !p_event.is_pressed() &&
			p_event.mouse_button.button_index == MouseButton::LEFT) {
			if (vp.gui_subwindow_drag == SUB_WINDOW_DRAG_CLOSE) {
				if (vp.gui_subwindow_drag_close_rect.has_point(p_event.mouse_button.position)) {
					// Close window.
					vp.gui_currently_dragged_subwindow->_event_callback(
						DisplayServerEnums::WINDOW_EVENT_CLOSE_REQUEST);
				}
			}
			vp.gui_subwindow_drag = SUB_WINDOW_DRAG_DISABLED;
			if (vp.gui_currently_dragged_subwindow != nullptr) { // May have been erased.
				_sub_window_update(vp.gui_currently_dragged_subwindow);
				vp.gui_currently_dragged_subwindow = nullptr;
			}
		}

		if (p_event.type == InputEventType::MOUSE_MOTION) {
			const Vector2 mm_pos = p_event.mouse_motion.position;
			if (vp.gui_subwindow_drag == SUB_WINDOW_DRAG_MOVE) {
				Vector2 diff = mm_pos - vp.gui_subwindow_drag_from;
				Rect2i new_rect(
					vp.gui_subwindow_drag_pos + diff, vp.gui_currently_dragged_subwindow->get_size());

				if (vp.gui_currently_dragged_subwindow->is_clamped_to_embedder()) {
					new_rect = vp.gui_currently_dragged_subwindow->fit_rect_in_parent(
						new_rect, get_visible_rect());
				}

				vp.gui_currently_dragged_subwindow->_rect_changed_callback(new_rect);

				if (DisplayServer::has_feature(DisplayServerEnums::FEATURE_CURSOR_SHAPE)) {
					DisplayServer::cursor_set_shape(DisplayServerEnums::CURSOR_MOVE);
				}
			}
			if (vp.gui_subwindow_drag == SUB_WINDOW_DRAG_CLOSE) {
				vp.gui_subwindow_drag_close_inside = vp.gui_subwindow_drag_close_rect.has_point(mm_pos);
			}
			if (vp.gui_subwindow_drag == SUB_WINDOW_DRAG_RESIZE) {
				Vector2i diff = mm_pos - vp.gui_subwindow_drag_from;
				Size2i min_size = vp.gui_currently_dragged_subwindow->get_min_size();
				Size2i min_size_clamped =
					vp.gui_currently_dragged_subwindow->get_clamped_minimum_size();

				min_size_clamped = min_size_clamped.maxi(1);

				Rect2i r = vp.gui_subwindow_resize_from_rect;

				Size2i limit = r.size - min_size_clamped;

				switch (vp.gui_subwindow_resize_mode) {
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

				Size2i max_size = vp.gui_currently_dragged_subwindow->get_max_size();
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

				vp.gui_currently_dragged_subwindow->_rect_changed_callback(r);
			}

			if (vp.gui_currently_dragged_subwindow) { // May have been erased.
				_sub_window_update(vp.gui_currently_dragged_subwindow);
			}
		}

		return true; // Handled.
	}
	// If the event is a mouse button, we need to check whether another window was clicked.
	if (p_event.type == InputEventType::MOUSE_BUTTON && p_event.is_pressed() &&
		p_event.mouse_button.button_index == MouseButton::LEFT) {
		const Vector2 mb_pos = p_event.mouse_button.position;
		Window* click_on_window = nullptr;
		for (int i = vp.gui_sub_windows.size() - 1; i >= 0; i--) {
			SubWindow sw = vp.gui_sub_windows.write[i];

			// Clicked inside window?

			Rect2i r = Rect2i(sw.first.first->get_position(), sw.first.first->get_size());

			if (!sw.first.first->get_flag(Window::FLAG_BORDERLESS)) {
				// Check top bar.
				int title_height = sw.first.first->_ensure_window_state()->tc_title_height;
				Rect2i title_bar = r;
				title_bar.position.y -= title_height;
				title_bar.size.y = title_height;

				if (title_bar.size.y > 0 && title_bar.has_point(mb_pos)) {
					click_on_window = sw.first.first;

					int close_h_ofs = sw.first.first->_ensure_window_state()->tc_close_h_offset;
					int close_v_ofs = sw.first.first->_ensure_window_state()->tc_close_v_offset;
					bool pressed = vp.gui_subwindow_focused == sw.first.first &&
								   vp.gui_subwindow_drag == SUB_WINDOW_DRAG_CLOSE &&
								   vp.gui_subwindow_drag_close_inside;
					Ref<Texture2D> close_icon = pressed ? sw.first.first->_ensure_window_state()->tc_close_pressed
														: sw.first.first->_ensure_window_state()->tc_close;

					Rect2 close_rect;
					close_rect.position =
						Vector2(r.position.x + r.size.x - close_h_ofs, r.position.y - close_v_ofs);
					close_rect.size = close_icon->get_size();

					if (vp.gui_subwindow_focused != sw.first.first) {
						// Refocus.
						_sub_window_grab_focus(sw.first.first);
					}

					if (close_rect.has_point(mb_pos)) {
						vp.gui_subwindow_drag = SUB_WINDOW_DRAG_CLOSE;
						vp.gui_subwindow_drag_close_inside = true; // Starts inside.
						vp.gui_subwindow_drag_close_rect = close_rect;
					}
					else {
						vp.gui_subwindow_drag = SUB_WINDOW_DRAG_MOVE;
					}

					vp.gui_subwindow_drag_from = mb_pos;
					vp.gui_subwindow_drag_pos = sw.first.first->get_position();

					_sub_window_update(sw.first.first);
				}
				else {
					vp.gui_subwindow_resize_mode =
						_sub_window_get_resize_margin(sw.first.first, mb_pos);
					if (vp.gui_subwindow_resize_mode != SUB_WINDOW_RESIZE_DISABLED) {
						if (vp.gui_subwindow_focused != sw.first.first) {
							// Refocus.
							_sub_window_grab_focus(sw.first.first);
						}

						vp.gui_subwindow_resize_from_rect = r;
						vp.gui_subwindow_drag_from = mb_pos;
						vp.gui_subwindow_drag = SUB_WINDOW_DRAG_RESIZE;
						click_on_window = sw.first.first;
					}
				}
			}
			if (!click_on_window && r.has_point(mb_pos)) {
				// Clicked, see if it needs to fetch focus.
				if (vp.gui_subwindow_focused != sw.first.first) {
					// Refocus.
					_sub_window_grab_focus(sw.first.first);
				}

				click_on_window = sw.first.first;
			}

			if (click_on_window) {
				break;
			}
		}

		vp.gui_currently_dragged_subwindow = click_on_window;

		if (!click_on_window && vp.gui_subwindow_focused) {
			// No window found and clicked, remove focus.
			_sub_window_grab_focus(nullptr);
		}
	}

	if (vp.gui_subwindow_focused && p_event.type == InputEventType::MOUSE_MOTION) {
		SubWindowResize resize = _sub_window_get_resize_margin(
			vp.gui_subwindow_focused, p_event.mouse_motion.position);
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

	if (vp.gui_subwindow_drag != SUB_WINDOW_DRAG_DISABLED) {
		return true; // Dragging, don't pass the event.
	}

	if (!vp.gui_subwindow_focused) {
		// No window focus, check for unfocusable windows under the cursor.
		if (p_event.is_mouse()) {
			const Vector2 me_pos = p_event.get_mouse_position();
			for (int i = vp.gui_sub_windows.size() - 1; i >= 0; i--) {
				const SubWindow& sw = vp.gui_sub_windows[i];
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
	window_ofs.set_origin(-vp.gui_subwindow_focused->get_position());

	InputEvent ev = p_event.xformed_by(window_ofs);

	vp.gui_subwindow_focused->_window_input(ev);

	return true;
}

void Viewport::_window_start_drag(Window* p_window)
{
	int index = _sub_window_find(p_window);
	ERR_FAIL_COND(index == -1);

	SubWindow sw = vp.gui_sub_windows.write[index];

	if (vp.gui_subwindow_focused != sw.first.first) {
		// Refocus.
		_sub_window_grab_focus(sw.first.first);
	}

	vp.gui_subwindow_drag = SUB_WINDOW_DRAG_MOVE;
	vp.gui_subwindow_drag_from = get_mouse_position();
	vp.gui_subwindow_drag_pos = sw.first.first->get_position();
	vp.gui_currently_dragged_subwindow = sw.first.first;

	_sub_window_update(sw.first.first);
}

void Viewport::_window_start_resize(SubWindowResize p_edge, Window* p_window)
{
	int index = _sub_window_find(p_window);
	ERR_FAIL_COND(index == -1);

	SubWindow sw = vp.gui_sub_windows.write[index];
	Rect2i r = Rect2i(sw.first.first->get_position(), sw.first.first->get_size());

	if (vp.gui_subwindow_focused != sw.first.first) {
		// Refocus.
		_sub_window_grab_focus(sw.first.first);
	}

	vp.gui_subwindow_drag = SUB_WINDOW_DRAG_RESIZE;
	vp.gui_subwindow_resize_mode = p_edge;
	vp.gui_subwindow_resize_from_rect = r;
	vp.gui_subwindow_drag_from = get_mouse_position();
	vp.gui_subwindow_drag_pos = sw.first.first->get_position();
	vp.gui_currently_dragged_subwindow = sw.first.first;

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
		Window* receiving_window = SceneTree::get_root()->vp.gui_windowmanager_window_over;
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

	vp.local_input_handled = false;

	if (vp.disable_input || vp.disable_input_override || !_can_consume_input_events()) {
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
	if (!vp.gui_mouse_in_viewport) {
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
	vp.physics_object_picking = p_enable;
	if (vp.physics_object_picking) {
		add_to_group("_picking_viewports");
	}
	else {
		vp.physics_picking_events.clear();
		if (is_in_group("_picking_viewports")) {
			remove_from_group("_picking_viewports");
		}
	}
}

bool Viewport::get_physics_object_picking()
{
	ERR_READ_THREAD_GUARD_V(false);
	return vp.physics_object_picking;
}

void Viewport::set_physics_object_picking_sort(bool p_enable)
{
	ERR_MAIN_THREAD_GUARD;
	vp.physics_object_picking_sort = p_enable;
}

bool Viewport::get_physics_object_picking_sort()
{
	ERR_READ_THREAD_GUARD_V(false);
	return vp.physics_object_picking_sort;
}

void Viewport::set_physics_object_picking_first_only(bool p_enable)
{
	vp.physics_object_picking_first_only = p_enable;
}

bool Viewport::get_physics_object_picking_first_only() { return vp.physics_object_picking_first_only; }
#endif // !defined(PHYSICS_2D_DISABLED) || !defined(PHYSICS_3D_DISABLED)

Vector2 Viewport::get_camera_coords(const Vector2& p_viewport_coords) const
{
	ERR_READ_THREAD_GUARD_V(Vector2());
	Transform2D xf = vp.stretch_transform * vp.global_canvas_transform;
	return xf.xform(p_viewport_coords);
}

Vector2 Viewport::get_camera_rect_size() const
{
	ERR_READ_THREAD_GUARD_V(Vector2());
	return vp.size;
}

void Viewport::set_disable_input(bool p_disable)
{
	ERR_MAIN_THREAD_GUARD;
	if (p_disable == vp.disable_input) {
		return;
	}
	if (p_disable && !vp.disable_input_override) {
		_drop_mouse_focus();
		_mouse_leave_viewport();
		_gui_cancel_tooltip();
	}
	vp.disable_input = p_disable;
}

bool Viewport::is_input_disabled() const
{
	ERR_READ_THREAD_GUARD_V(false);
	return vp.disable_input;
}

void Viewport::set_disable_input_override(bool p_disable)
{
	ERR_MAIN_THREAD_GUARD;
	if (p_disable == vp.disable_input_override) {
		return;
	}
	if (p_disable && !vp.disable_input) {
		_drop_mouse_focus();
		_mouse_leave_viewport();
		_gui_cancel_tooltip();
	}
	vp.disable_input_override = p_disable;
}

String Viewport::gui_get_drag_description() const
{
	ERR_READ_THREAD_GUARD_V(String());
	if (get_section_root_viewport()->vp.gui_drag_description.is_empty()) {
		return RTR("Drag-and-drop data");
	}
	else {
		return get_section_root_viewport()->vp.gui_drag_description;
	}
}

void Viewport::gui_set_drag_description(const String& p_description)
{
	vp.gui_drag_description = p_description;
}

void Viewport::gui_reset_canvas_sort_index()
{
	ERR_MAIN_THREAD_GUARD;
	vp.gui_canvas_sort_index = 0;
}

int Viewport::gui_get_canvas_sort_index()
{
	ERR_MAIN_THREAD_GUARD_V(0);
	return vp.gui_canvas_sort_index++;
}

Control* Viewport::gui_get_focus_owner() const
{
	ERR_READ_THREAD_GUARD_V(nullptr);
	return vp.gui_key_focus;
}

void Viewport::set_msaa_2d(MSAA p_msaa)
{
	ERR_MAIN_THREAD_GUARD;
	ERR_FAIL_INDEX(p_msaa, MSAA_MAX);
	if (vp.msaa_2d == p_msaa) {
		return;
	}
	vp.msaa_2d = p_msaa;
	Renderer::viewport_set_msaa_2d(vp.viewport, RSE::ViewportMSAA(p_msaa));
}

Viewport::MSAA Viewport::get_msaa_2d() const
{
	ERR_READ_THREAD_GUARD_V(MSAA_DISABLED);
	return vp.msaa_2d;
}

void Viewport::set_msaa_3d(MSAA p_msaa)
{
	ERR_MAIN_THREAD_GUARD;
	ERR_FAIL_INDEX(p_msaa, MSAA_MAX);
	if (vp.msaa_3d == p_msaa) {
		return;
	}
	vp.msaa_3d = p_msaa;
	Renderer::viewport_set_msaa_3d(vp.viewport, RSE::ViewportMSAA(p_msaa));
}

Viewport::MSAA Viewport::get_msaa_3d() const
{
	ERR_READ_THREAD_GUARD_V(MSAA_DISABLED);
	return vp.msaa_3d;
}

void Viewport::set_screen_space_aa(ScreenSpaceAA p_screen_space_aa)
{
	ERR_MAIN_THREAD_GUARD;
	ERR_FAIL_INDEX(p_screen_space_aa, SCREEN_SPACE_AA_MAX);
	if (vp.screen_space_aa == p_screen_space_aa) {
		return;
	}
	vp.screen_space_aa = p_screen_space_aa;
	Renderer::viewport_set_screen_space_aa(vp.viewport, RSE::ViewportScreenSpaceAA(p_screen_space_aa));
}

Viewport::ScreenSpaceAA Viewport::get_screen_space_aa() const
{
	ERR_READ_THREAD_GUARD_V(SCREEN_SPACE_AA_DISABLED);
	return vp.screen_space_aa;
}

void Viewport::set_use_taa(bool p_use_taa)
{
	ERR_MAIN_THREAD_GUARD;
	if (vp.use_taa == p_use_taa) {
		return;
	}
	vp.use_taa = p_use_taa;
	Renderer::viewport_set_use_taa(vp.viewport, p_use_taa);
}

bool Viewport::is_using_taa() const
{
	ERR_READ_THREAD_GUARD_V(false);
	return vp.use_taa;
}

void Viewport::set_use_debanding(bool p_use_debanding)
{
	ERR_MAIN_THREAD_GUARD;
	if (vp.use_debanding == p_use_debanding) {
		return;
	}
	vp.use_debanding = p_use_debanding;
	Renderer::viewport_set_use_debanding(vp.viewport, p_use_debanding);
}

bool Viewport::is_using_debanding() const
{
	ERR_READ_THREAD_GUARD_V(false);
	return vp.use_debanding;
}

void Viewport::set_mesh_lod_threshold(float p_pixels)
{
	ERR_MAIN_THREAD_GUARD;
	vp.mesh_lod_threshold = p_pixels;
	Renderer::viewport_set_mesh_lod_threshold(vp.viewport, vp.mesh_lod_threshold);
}

float Viewport::get_mesh_lod_threshold() const
{
	ERR_READ_THREAD_GUARD_V(0);
	return vp.mesh_lod_threshold;
}

bool Viewport::is_using_occlusion_culling() const
{
	ERR_READ_THREAD_GUARD_V(false);
	return vp.use_occlusion_culling;
}

void Viewport::set_debug_draw(DebugDraw p_debug_draw)
{
	ERR_MAIN_THREAD_GUARD;
	vp.debug_draw = p_debug_draw;
	Renderer::viewport_set_debug_draw(vp.viewport, RSE::ViewportDebugDraw(p_debug_draw));
}

Viewport::DebugDraw Viewport::get_debug_draw() const
{
	ERR_READ_THREAD_GUARD_V(DEBUG_DRAW_DISABLED);
	return vp.debug_draw;
}

int Viewport::get_render_info(RenderInfoType p_type, RenderInfo p_info)
{
	ERR_READ_THREAD_GUARD_V(0);
	return Renderer::viewport_get_render_info(
		vp.viewport, RSE::ViewportRenderInfoType(p_type), RSE::ViewportRenderInfo(p_info));
}

void Viewport::set_snap_controls_to_pixels(bool p_enable)
{
	ERR_MAIN_THREAD_GUARD;
	vp.snap_controls_to_pixels = p_enable;
}

bool Viewport::is_snap_controls_to_pixels_enabled() const
{
	ERR_READ_THREAD_GUARD_V(false);
	return vp.snap_controls_to_pixels;
}

void Viewport::set_snap_2d_transforms_to_pixel(bool p_enable)
{
	ERR_MAIN_THREAD_GUARD;
	vp.snap_2d_transforms_to_pixel = p_enable;
	Renderer::viewport_set_snap_2d_transforms_to_pixel(vp.viewport, vp.snap_2d_transforms_to_pixel);
}

bool Viewport::is_snap_2d_transforms_to_pixel_enabled() const
{
	ERR_READ_THREAD_GUARD_V(false);
	return vp.snap_2d_transforms_to_pixel;
}

void Viewport::set_snap_2d_vertices_to_pixel(bool p_enable)
{
	ERR_MAIN_THREAD_GUARD;
	vp.snap_2d_vertices_to_pixel = p_enable;
	Renderer::viewport_set_snap_2d_vertices_to_pixel(vp.viewport, vp.snap_2d_vertices_to_pixel);
}

bool Viewport::is_snap_2d_vertices_to_pixel_enabled() const
{
	ERR_READ_THREAD_GUARD_V(false);
	return vp.snap_2d_vertices_to_pixel;
}

bool Viewport::gui_is_dragging() const
{
	ERR_READ_THREAD_GUARD_V(false);
	return get_section_root_viewport()->vp.gui_global_dragging;
}

bool Viewport::gui_is_drag_successful() const
{
	ERR_READ_THREAD_GUARD_V(false);
	return vp.gui_drag_successful;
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
	vp.handle_input_locally = p_enable;
}

bool Viewport::is_handling_input_locally() const
{
	ERR_READ_THREAD_GUARD_V(false);
	return vp.handle_input_locally;
}

void Viewport::set_propagate_shortcuts_to_parent(bool p_enable)
{
	ERR_MAIN_THREAD_GUARD;
	vp.propagate_shortcuts_to_parent = p_enable;
}

bool Viewport::gui_shortcut_use_focus_owner() const
{
	ERR_READ_THREAD_GUARD_V(false);
	return vp.shortcut_use_focus_owner;
}

void Viewport::set_default_canvas_item_texture_filter(DefaultCanvasItemTextureFilter p_filter)
{
	ERR_MAIN_THREAD_GUARD;
	ERR_FAIL_INDEX(p_filter, DEFAULT_CANVAS_ITEM_TEXTURE_FILTER_MAX);

	if (vp.default_canvas_item_texture_filter == p_filter) {
		return;
	}
	vp.default_canvas_item_texture_filter = p_filter;
	_update_texture_filter_changed(true);
}

Viewport::DefaultCanvasItemTextureFilter Viewport::get_default_canvas_item_texture_filter() const
{
	ERR_READ_THREAD_GUARD_V(DEFAULT_CANVAS_ITEM_TEXTURE_FILTER_NEAREST);
	return vp.default_canvas_item_texture_filter;
}

void Viewport::set_default_canvas_item_texture_repeat(DefaultCanvasItemTextureRepeat p_repeat)
{
	ERR_MAIN_THREAD_GUARD;
	ERR_FAIL_INDEX(p_repeat, DEFAULT_CANVAS_ITEM_TEXTURE_REPEAT_MAX);

	if (vp.default_canvas_item_texture_repeat == p_repeat) {
		return;
	}

	vp.default_canvas_item_texture_repeat = p_repeat;
	_update_texture_repeat_changed(true);
}

Viewport::DefaultCanvasItemTextureRepeat Viewport::get_default_canvas_item_texture_repeat() const
{
	ERR_READ_THREAD_GUARD_V(DEFAULT_CANVAS_ITEM_TEXTURE_REPEAT_DISABLED);
	return vp.default_canvas_item_texture_repeat;
}

Viewport::VRSMode Viewport::get_vrs_mode() const
{
	ERR_READ_THREAD_GUARD_V(VRS_DISABLED);
	return vp.vrs_mode;
}

void Viewport::set_vrs_update_mode(VRSUpdateMode p_vrs_update_mode)
{
	ERR_MAIN_THREAD_GUARD;

	vp.vrs_update_mode = p_vrs_update_mode;
	switch (p_vrs_update_mode) {
	case VRS_UPDATE_ONCE: {
		Renderer::viewport_set_vrs_update_mode(vp.viewport, RSE::VIEWPORT_VRS_UPDATE_ONCE);
	} break;
	case VRS_UPDATE_ALWAYS: {
		Renderer::viewport_set_vrs_update_mode(vp.viewport, RSE::VIEWPORT_VRS_UPDATE_ALWAYS);
	} break;
	default: {
		Renderer::viewport_set_vrs_update_mode(vp.viewport, RSE::VIEWPORT_VRS_UPDATE_DISABLED);
	} break;
	}
}

Viewport::VRSUpdateMode Viewport::get_vrs_update_mode() const
{
	ERR_READ_THREAD_GUARD_V(VRS_UPDATE_DISABLED);
	return vp.vrs_update_mode;
}

void Viewport::set_vrs_texture(Ref<Texture2D> p_texture)
{
	ERR_MAIN_THREAD_GUARD;
	vp.vrs_texture = p_texture;

	// TODO need to add something here in case the RID changes
	RID tex = p_texture.is_valid() ? p_texture->get_rid() : RID();
	Renderer::viewport_set_vrs_texture(vp.viewport, tex);
}

Ref<Texture2D> Viewport::get_vrs_texture() const
{
	ERR_READ_THREAD_GUARD_V(Ref<Texture2D>());
	return vp.vrs_texture;
}

Viewport* Viewport::get_parent_viewport() const
{
	ERR_READ_THREAD_GUARD_V(nullptr);
	if (vp_kind == VIEWPORT_SUB_VIEWPORT) {
		ERR_FAIL_COND_V(!is_inside_tree(), nullptr);
	}
	if (!get_parent()) {
		return nullptr; // root viewport
	}

	return get_parent()->get_viewport();
}

void Viewport::set_embedding_subwindows(bool p_embed)
{
	ERR_THREAD_GUARD;
	if (vp.gui_embed_subwindows_hint == p_embed) {
		return;
	}

	bool allow_change = true;

	if (!is_inside_tree()) {
		// Change can happen since no child window is displayed.
	}
	else if (vp.gui_embed_subwindows_hint) {
		if (!vp.gui_sub_windows.is_empty()) {
			// Prevent change when this viewport has embedded windows.
			allow_change = false;
		}
	}
	else {
		Viewport* cur_vp = this;
		while (true) {
			if (!cur_vp->get_parent()) {
				// Root window reached.
				break;
			}
			cur_vp = cur_vp->get_parent()->get_viewport();
			if (cur_vp->is_embedding_subwindows()) {
				for (int i = 0; i < cur_vp->vp.gui_sub_windows.size(); i++) {
					if (is_ancestor_of(cur_vp->vp.gui_sub_windows[i].first.first)) {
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
		vp.gui_embed_subwindows_hint = p_embed;
	}
	else {
		WARN_PRINT("Can't change \"gui_embed_subwindows\" while a child window is displayed. "
				   "Consider hiding all child windows before changing this value.");
	}
}

bool Viewport::is_embedding_subwindows() const
{
	ERR_READ_THREAD_GUARD_V(false);
	return vp.gui_embed_subwindows_hint;
}

void Viewport::set_drag_threshold(int p_threshold)
{
	ERR_MAIN_THREAD_GUARD
	vp.gui_drag_threshold = p_threshold;
}

int Viewport::get_drag_threshold() const
{
	ERR_READ_THREAD_GUARD_V(10);
	return vp.gui_drag_threshold;
}

void Viewport::subwindow_set_popup_safe_rect(Window* p_window, const Rect2i& p_rect)
{
	int index = _sub_window_find(p_window);
	ERR_FAIL_COND(index == -1);

	vp.gui_sub_windows.write[index].second.first = p_rect;
}

Rect2i Viewport::subwindow_get_popup_safe_rect(Window* p_window) const
{
	int index = _sub_window_find(p_window);
	// FIXME: Re-enable ERR_FAIL_COND after rewriting embedded window popup closing.
	// Currently it is expected, that index == -1 can happen.
	if (index == -1) {
		return Rect2i();
	}

	return vp.gui_sub_windows[index].second.first;
}

void Viewport::set_sdf_oversize(SDFOversize p_sdf_oversize)
{
	ERR_MAIN_THREAD_GUARD;
	ERR_FAIL_INDEX(p_sdf_oversize, SDF_OVERSIZE_MAX);
	vp.sdf_oversize = p_sdf_oversize;
	Renderer::viewport_set_sdf_oversize_and_scale(
		vp.viewport, RSE::ViewportSDFOversize(vp.sdf_oversize), RSE::ViewportSDFScale(vp.sdf_scale));
}

Viewport::SDFOversize Viewport::get_sdf_oversize() const
{
	ERR_READ_THREAD_GUARD_V(SDF_OVERSIZE_100_PERCENT);
	return vp.sdf_oversize;
}

void Viewport::set_sdf_scale(SDFScale p_sdf_scale)
{
	ERR_MAIN_THREAD_GUARD;
	ERR_FAIL_INDEX(p_sdf_scale, SDF_SCALE_MAX);
	vp.sdf_scale = p_sdf_scale;
	Renderer::viewport_set_sdf_oversize_and_scale(
		vp.viewport, RSE::ViewportSDFOversize(vp.sdf_oversize), RSE::ViewportSDFScale(vp.sdf_scale));
}

Viewport::SDFScale Viewport::get_sdf_scale() const
{
	ERR_READ_THREAD_GUARD_V(SDF_SCALE_100_PERCENT);
	return vp.sdf_scale;
}

Transform2D Viewport::get_screen_transform() const
{
	ERR_READ_THREAD_GUARD_V(Transform2D());
	return get_screen_transform_internal();
}

void Viewport::set_canvas_cull_mask(uint32_t p_canvas_cull_mask)
{
	ERR_MAIN_THREAD_GUARD;
	vp.canvas_cull_mask = p_canvas_cull_mask;
	Renderer::viewport_set_canvas_cull_mask(vp.viewport, vp.canvas_cull_mask);
}

uint32_t Viewport::get_canvas_cull_mask() const
{
	ERR_READ_THREAD_GUARD_V(0);
	return vp.canvas_cull_mask;
}

void Viewport::set_canvas_cull_mask_bit(uint32_t p_layer, bool p_enable)
{
	ERR_MAIN_THREAD_GUARD;
	ERR_FAIL_UNSIGNED_INDEX(p_layer, 32);
	if (p_enable) {
		set_canvas_cull_mask(vp.canvas_cull_mask | (1 << p_layer));
	}
	else {
		set_canvas_cull_mask(vp.canvas_cull_mask & (~(1 << p_layer)));
	}
}

bool Viewport::get_canvas_cull_mask_bit(uint32_t p_layer) const
{
	ERR_READ_THREAD_GUARD_V(false);
	ERR_FAIL_UNSIGNED_INDEX_V(p_layer, 32, false);
	return (vp.canvas_cull_mask & (1 << p_layer));
}

void Viewport::_update_audio_listener_2d()
{
	if (AudioServer::is_initialized()) {
		AudioServer::notify_listener_changed();
	}
}

void Viewport::_audio_listener_2d_set(Node* p_audio_listener)
{
	if (vp.audio_listener_2d == p_audio_listener) {
		return;
	}
	else if (vp.audio_listener_2d) {
		static_cast<AudioListener2D*>(vp.audio_listener_2d)->clear_current();
	}
	vp.audio_listener_2d = p_audio_listener;
}

void Viewport::_audio_listener_2d_remove(Node* p_audio_listener)
{
	if (vp.audio_listener_2d == p_audio_listener) {
		vp.audio_listener_2d = nullptr;
	}
}

void Viewport::_camera_2d_set(Node* p_camera_2d)
{
	vp.camera_2d = p_camera_2d;
}

Node* Viewport::get_audio_listener_2d() const
{
	ERR_READ_THREAD_GUARD_V(nullptr);
	return vp.audio_listener_2d;
}

void Viewport::set_as_audio_listener_2d(bool p_enable)
{
	ERR_MAIN_THREAD_GUARD;
	if (p_enable == vp.is_audio_listener_2d_enabled) {
		return;
	}

	vp.is_audio_listener_2d_enabled = p_enable;
	_update_audio_listener_2d();
}

bool Viewport::is_audio_listener_2d() const
{
	ERR_READ_THREAD_GUARD_V(false);
	return vp.is_audio_listener_2d_enabled;
}

Node* Viewport::get_camera_2d() const
{
	ERR_READ_THREAD_GUARD_V(nullptr);
	return vp.camera_2d;
}

#if DEBUG_ENABLED
void Viewport::enable_camera_2d_override(bool p_enable) { ERR_MAIN_THREAD_GUARD; }

bool Viewport::is_camera_2d_override_enabled() const
{
	ERR_READ_THREAD_GUARD_V(false);
	return false;
}

Node* Viewport::get_overridden_camera_2d() const
{
	ERR_READ_THREAD_GUARD_V(nullptr);
	ERR_FAIL_V(nullptr);
}

Node* Viewport::get_override_camera_2d() const
{
	ERR_READ_THREAD_GUARD_V(nullptr);
	ERR_FAIL_V(nullptr);
}
#endif // DEBUG_ENABLED

#ifndef _3D_DISABLED
Node* Viewport::get_audio_listener_3d() const
{
	ERR_READ_THREAD_GUARD_V(nullptr);
	return vp.audio_listener_3d;
}

void Viewport::set_as_audio_listener_3d(bool p_enable)
{
	ERR_MAIN_THREAD_GUARD;
	if (p_enable == vp.is_audio_listener_3d_enabled) {
		return;
	}

	vp.is_audio_listener_3d_enabled = p_enable;
	_update_audio_listener_3d();
}

bool Viewport::is_audio_listener_3d() const
{
	ERR_READ_THREAD_GUARD_V(false);
	return vp.is_audio_listener_3d_enabled;
}

void Viewport::_update_audio_listener_3d()
{
	if (AudioServer::is_initialized()) {
		AudioServer::notify_listener_changed();
	}
}

void Viewport::_listener_transform_3d_changed_notify() {}

void Viewport::_audio_listener_3d_set(Node* p_listener)
{
	if (vp.audio_listener_3d == p_listener) {
		return;
	}

	vp.audio_listener_3d = p_listener;

	_update_audio_listener_3d();
	_listener_transform_3d_changed_notify();
}

bool Viewport::_audio_listener_3d_add(Node* p_listener)
{
	vp.audio_listener_3d_set.insert(p_listener);
	return vp.audio_listener_3d_set.size() == 1;
}

void Viewport::_audio_listener_3d_remove(Node* p_listener)
{
	vp.audio_listener_3d_set.erase(p_listener);
	if (vp.audio_listener_3d == p_listener) {
		vp.audio_listener_3d = nullptr;
	}
}

void Viewport::_audio_listener_3d_make_next_current(Node* p_exclude)
{
	if (vp.audio_listener_3d_set.size() > 0) {
		for (Node* _N : vp.audio_listener_3d_set) {
			AudioListener3D* E = static_cast<AudioListener3D*>(_N);
			if (p_exclude == E) {
				continue;
			}
			if (!E->is_inside_tree()) {
				continue;
			}
			if (vp.audio_listener_3d != nullptr) {
				return;
			}

			E->make_current();
		}
	}
	else {
		// Attempt to reset listener to the camera position.
		if (vp.camera_3d != nullptr) {
			_update_audio_listener_3d();
			_camera_3d_transform_changed_notify();
		}
	}
}

Node* Viewport::get_camera_3d() const
{
	ERR_READ_THREAD_GUARD_V(nullptr);
	return vp.camera_3d;
}

void Viewport::_camera_3d_transform_changed_notify() {}

bool Viewport::_camera_3d_add(Node* p_camera)
{
	vp.camera_3d_set.insert(p_camera);
	return vp.camera_3d_set.size() == 1;
}

void Viewport::_camera_3d_remove(Node* p_camera)
{
	vp.camera_3d_set.erase(p_camera);
	if (vp.camera_3d == p_camera) {
		_camera_3d_set(nullptr);
	}
}

void Viewport::_camera_3d_make_next_current(Node* p_exclude)
{
	for (Node* _N : vp.camera_3d_set) {
		Camera3D* E = static_cast<Camera3D*>(_N);
		if (p_exclude == E) {
			continue;
		}
		if (!E->is_inside_tree()) {
			continue;
		}
		if (vp.camera_3d != nullptr) {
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

Node* Viewport::get_overridden_camera_3d() const
{
	ERR_READ_THREAD_GUARD_V(nullptr);
	ERR_FAIL_V(nullptr);
}

Node* Viewport::get_override_camera_3d() const
{
	ERR_READ_THREAD_GUARD_V(nullptr);
	ERR_FAIL_V(nullptr);
}
#endif // DEBUG_ENABLED

void Viewport::set_disable_3d(bool p_disable)
{
	ERR_MAIN_THREAD_GUARD;
	vp.disable_3d = p_disable;
	Renderer::viewport_set_disable_3d(vp.viewport, vp.disable_3d);
}

bool Viewport::is_3d_disabled() const
{
	ERR_READ_THREAD_GUARD_V(false);
	return vp.disable_3d;
}

Ref<World3D> Viewport::get_world_3d() const
{
	ERR_READ_THREAD_GUARD_V(Ref<World3D>());
	return vp.world_3d;
}

Ref<World3D> Viewport::find_world_3d() const
{
	ERR_READ_THREAD_GUARD_V(Ref<World3D>());
	if (vp.own_world_3d.is_valid()) {
		return vp.own_world_3d;
	}
	else if (vp.world_3d.is_valid()) {
		return vp.world_3d;
	}
	else if (vp.parent) {
		return vp.parent->find_world_3d();
	}
	else {
		return Ref<World3D>();
	}
}

void Viewport::_own_world_3d_changed()
{
	ERR_FAIL_COND(vp.world_3d.is_null());
	ERR_FAIL_COND(vp.own_world_3d.is_null());

	if (is_inside_tree()) {
		_propagate_exit_world_3d(this);
	}

	if (is_inside_tree()) {
		_propagate_enter_world_3d(this);
	}

	if (is_inside_tree()) {
		Renderer::viewport_set_scenario(vp.viewport, find_world_3d()->get_scenario());
	}

	_update_audio_listener_3d();
}

bool Viewport::is_using_own_world_3d() const
{
	ERR_READ_THREAD_GUARD_V(false);
	return vp.own_world_3d.is_valid();
}

#ifndef XR_DISABLED

bool Viewport::is_using_xr() const
{
	ERR_READ_THREAD_GUARD_V(false);
	return vp.use_xr;
}
#endif // XR_DISABLED

void Viewport::set_scaling_3d_mode(Scaling3DMode p_scaling_3d_mode)
{
	ERR_MAIN_THREAD_GUARD;
	if (vp.scaling_3d_mode == p_scaling_3d_mode) {
		return;
	}

	vp.scaling_3d_mode = p_scaling_3d_mode;
	Renderer::viewport_set_scaling_3d_mode(vp.viewport, (RSE::ViewportScaling3DMode)(int)p_scaling_3d_mode);
}

Viewport::Scaling3DMode Viewport::get_scaling_3d_mode() const
{
	ERR_READ_THREAD_GUARD_V(SCALING_3D_MODE_BILINEAR);
	return vp.scaling_3d_mode;
}

void Viewport::set_scaling_3d_scale(float p_scaling_3d_scale)
{
	ERR_MAIN_THREAD_GUARD;
	// Clamp to reasonable values that are actually useful.
	// Values above 2.0 don't serve a practical purpose since the viewport
	// isn't displayed with mipmaps.
	vp.scaling_3d_scale = CLAMP(p_scaling_3d_scale, 0.1, 2.0);

	Renderer::viewport_set_scaling_3d_scale(vp.viewport, vp.scaling_3d_scale);
}

float Viewport::get_scaling_3d_scale() const
{
	ERR_READ_THREAD_GUARD_V(0);
	return vp.scaling_3d_scale;
}

void Viewport::set_fsr_sharpness(float p_fsr_sharpness)
{
	ERR_MAIN_THREAD_GUARD;
	if (vp.fsr_sharpness == p_fsr_sharpness) {
		return;
	}

	if (p_fsr_sharpness < 0.0f) {
		p_fsr_sharpness = 0.0f;
	}

	vp.fsr_sharpness = p_fsr_sharpness;
	Renderer::viewport_set_fsr_sharpness(vp.viewport, p_fsr_sharpness);
}

float Viewport::get_fsr_sharpness() const
{
	ERR_READ_THREAD_GUARD_V(0);
	return vp.fsr_sharpness;
}

void Viewport::set_texture_mipmap_bias(float p_texture_mipmap_bias)
{
	ERR_MAIN_THREAD_GUARD;
	if (vp.texture_mipmap_bias == p_texture_mipmap_bias) {
		return;
	}

	vp.texture_mipmap_bias = p_texture_mipmap_bias;
	Renderer::viewport_set_texture_mipmap_bias(vp.viewport, p_texture_mipmap_bias);
}

float Viewport::get_texture_mipmap_bias() const
{
	ERR_READ_THREAD_GUARD_V(0);
	return vp.texture_mipmap_bias;
}

void Viewport::set_anisotropic_filtering_level(AnisotropicFiltering p_anisotropic_filtering_level)
{
	ERR_MAIN_THREAD_GUARD;
	if (vp.anisotropic_filtering_level == p_anisotropic_filtering_level) {
		return;
	}

	vp.anisotropic_filtering_level = p_anisotropic_filtering_level;
	Renderer::viewport_set_anisotropic_filtering_level(
		vp.viewport, (RSE::ViewportAnisotropicFiltering)(int)p_anisotropic_filtering_level);
}

Viewport::AnisotropicFiltering Viewport::get_anisotropic_filtering_level() const
{
	ERR_READ_THREAD_GUARD_V(ANISOTROPY_DISABLED);
	return vp.anisotropic_filtering_level;
}

#endif // _3D_DISABLED

SubViewportState* Viewport::_ensure_sub_vp_state() const
{
	if (!sub_vp_state) {
		sub_vp_state = memnew(SubViewportState);
	}
	return sub_vp_state;
}

WindowState* Viewport::_ensure_window_state() const
{
	if (!win_state) {
		win_state = memnew(WindowState);
	}
	return win_state;
}

PopupState* Viewport::_ensure_popup_state() const
{
	if (!popup_state) {
		popup_state = memnew(PopupState);
	}
	return popup_state;
}

void* Viewport::_ensure_popup_menu_state_raw() const
{
	if (!popup_menu_state) {
		popup_menu_state = memnew(PopupMenuState);
	}
	return popup_menu_state;
}

void* Viewport::_ensure_dialog_state_raw() const
{
	if (!dialog_state) {
		dialog_state = memnew(DialogState);
	}
	return dialog_state;
}

void* Viewport::_ensure_file_dialog_state_raw() const
{
	if (!file_dialog_state) {
		file_dialog_state = memnew(FileDialogState);
	}
	return file_dialog_state;
}

void Viewport::_init_window_kind()
{
	node_type_flags |= NODE_FLAG_WINDOW;
	WindowState* ws = _ensure_window_state();
	if (Renderer::data) {
		ws->max_size = Renderer::get_maximum_viewport_size();
		ws->max_size_used = ws->max_size;
	}
	ws->theme_owner = memnew(ThemeOwner(this));
	Renderer::viewport_set_update_mode(get_viewport_rid(), RSE::VIEWPORT_UPDATE_DISABLED);
}

Viewport::~Viewport()
{
	if (vp_kind == VIEWPORT_FILE_DIALOG && unregister_func) {
		unregister_func(this);
	}
	if (vp_kind == VIEWPORT_POPUP_MENU && popup_menu_state) {
		unbind_global_menu();
	}
	if (file_dialog_state) {
		memdelete(static_cast<FileDialogState*>(file_dialog_state));
		file_dialog_state = nullptr;
	}
	if (dialog_state) {
		memdelete(static_cast<DialogState*>(dialog_state));
		dialog_state = nullptr;
	}
	if (popup_menu_state) {
		memdelete(static_cast<PopupMenuState*>(popup_menu_state));
		popup_menu_state = nullptr;
	}
	if (popup_state) {
		memdelete(popup_state);
		popup_state = nullptr;
	}
	if (sub_vp_state) {
		memdelete(sub_vp_state);
		sub_vp_state = nullptr;
	}
	if (win_state) {
		if (win_state->theme_owner) {
			memdelete(win_state->theme_owner);
			win_state->theme_owner = nullptr;
		}
		memdelete(win_state);
		win_state = nullptr;
	}

	// Erase itself from viewport textures.
	for (ViewportTexture* E : vp.viewport_textures) {
		if (E->viewport_data) {
			E->_get_viewport_data()->vp = nullptr;
		}
	}
	if (vp.world_2d.is_valid()) {
		vp.world_2d->remove_viewport(this);
	}
	ERR_FAIL_NULL(Renderer::data);
	Renderer::free_rid(vp.viewport);
}

void Viewport::_sub_window_grab_focus(Window* p_window) {}

bool Viewport::_set_size(
	const Size2i& p_size, const int p_view_count, const Size2& p_size_2d_override, bool p_allocated)
{
	const bool size_changed = (vp.size != p_size || vp.view_count != p_view_count ||
		vp.size_2d_override != p_size_2d_override || vp.size_allocated != p_allocated);

	vp.size = p_size;
	vp.view_count = p_view_count;
	vp.size_2d_override = p_size_2d_override;
	vp.size_allocated = p_allocated;

	Renderer::viewport_set_size(vp.viewport, p_size.width, p_size.height, p_view_count);

	vp.stretch_transform = Transform2D();
	if (is_size_2d_override_stretch_enabled() && vp.size_2d_override.width > 0.0f &&
		vp.size_2d_override.height > 0.0f) {
		vp.stretch_transform.scale(Vector2(p_size) / vp.size_2d_override);
	}
	_update_global_transform();

	float new_oversampling = 1.0f;
	if (vp.use_font_oversampling) {
		if (vp.font_oversampling_override > 0.0f) {
			new_oversampling = vp.font_oversampling_override;
		}
		else {
			Size2 s = vp.stretch_transform.get_scale();
			new_oversampling = MAX(s.x, s.y);
			if (new_oversampling <= 0.0f) {
				new_oversampling = 1.0f;
			}
		}
	}
	vp.font_oversampling = new_oversampling;

	return size_changed;
}

void Viewport::set_input_as_handled() { vp.local_input_handled = true; }

bool Viewport::is_input_handled() const { return vp.local_input_handled; }

void Viewport::_camera_3d_set(Node* p_camera)
{
	vp.camera_3d = p_camera;
	Renderer::viewport_attach_camera(vp.viewport, p_camera ? static_cast<Camera3D*>(p_camera)->get_camera() : RID());
}

bool Viewport::is_visible_subviewport() const { return false; }

void Viewport::gui_perform_drop_at(Vector2 const&, Control*) {}

Window* Viewport::get_base_window()
{
	Viewport* v = this;
	while (v) {
		if (Window* w = node_as_window(v)) {
			return w;
		}
		v = v->get_parent_viewport();
	}
	return nullptr;
}

Viewport::Viewport(ViewportKind p_kind) : Viewport(p_kind, false) {}

Viewport::Viewport(ViewportKind p_kind, bool p_flag)
{
	vp_kind = p_kind;
	node_type_flags |= NODE_FLAG_VIEWPORT;
	vp.viewport = Renderer::viewport_create();
	vp.world_2d.instantiate();
	vp.world_2d->register_viewport(this);
	vp.current_canvas = vp.world_2d->get_canvas();
	Renderer::viewport_attach_canvas(vp.viewport, vp.current_canvas);
#ifndef _3D_DISABLED
	vp.world_3d.instantiate();
	Renderer::viewport_set_scenario(vp.viewport, vp.world_3d->get_scenario());
#endif
	String vp_id = itos((uint64_t)(uintptr_t)this);
	vp.input_group = "_vp_input" + vp_id;
	vp.shortcut_input_group = "_vp_shortcut_input" + vp_id;
	vp.unhandled_input_group = "_vp_unhandled_input" + vp_id;
	vp.unhandled_key_input_group = "_vp_unhandled_key_input" + vp_id;

	if (p_kind == VIEWPORT_SUB_VIEWPORT) {
		_ensure_sub_vp_state();
		Renderer::viewport_set_size(
			get_viewport_rid(), get_size().width, get_size().height, get_view_count());
	}
	else {
		_init_window_kind();
		switch (p_kind) {
		case VIEWPORT_POPUP: {
			_ensure_popup_state();
			PopupTracker::configure_window(this);
			if (p_flag) {
				set_panel_enabled(true);
			}
		} break;
		case VIEWPORT_POPUP_MENU: {
			_vp_pms(this);
			PopupTracker::configure_window(this);
		} break;
		case VIEWPORT_DIALOG: {
			DialogState* ds = memnew(DialogState(p_flag));
			dialog_state = ds;
			dlg_chrome_init_controls(ds->chrome, this);
		} break;
		case VIEWPORT_FILE_DIALOG: {
			FileDialogState* fds = _vp_fds(this);
			dlg_chrome_init_controls(fds->chrome, this);
		} break;
		default:
			break;
		}
	}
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
			vp.unhandled_key_input_group, SceneTree::CALL_INPUT_TYPE_UNHANDLED_KEY_INPUT, p_event, this);
	}
	if (!is_input_handled()) {
		SceneTree::_call_input_pause(
			vp.unhandled_input_group, SceneTree::CALL_INPUT_TYPE_UNHANDLED_INPUT, p_event, this);
	}
}

void Viewport::push_input(const InputEvent& p_event, bool p_local_coords)
{
	if (vp.disable_input || vp.disable_input_override || !is_inside_tree()) {
		return;
	}
	vp.event_count++;
	vp.local_input_handled = false;
	InputEvent ev = p_local_coords ? p_event : _make_input_local(p_event);

	SceneTree::_call_input_pause(vp.input_group, SceneTree::CALL_INPUT_TYPE_INPUT, ev, this);
	if (is_input_handled()) {
		return;
	}
	SceneTree::_call_input_pause(
		vp.shortcut_input_group, SceneTree::CALL_INPUT_TYPE_SHORTCUT_INPUT, ev, this);
	if (is_input_handled()) {
		return;
	}
	_push_unhandled_input_internal(ev);
}

void Viewport::_propagate_world_2d_changed(Node*) {}

void Viewport::_propagate_exit_world_3d(Node*) {}

void Viewport::_propagate_enter_world_3d(Node*) {}

void Viewport::_update_mouse_over(Vector2 p_pos) {}

InputEvent Viewport::_make_input_local(const InputEvent& p_ev)
{
	Transform2D xform = get_final_transform();
	if (xform == Transform2D()) {
		return p_ev;
	}
	return p_ev.xformed_by(xform.affine_inverse());
}

void Viewport::_gui_sort_roots() {}

void Viewport::_gui_set_drag_preview(Control*, Control*) {}

void Viewport::_gui_grab_click_focus(Control*) {}

Control* Viewport::_gui_find_control_at_pos(CanvasItem*, Vector2 const&, Transform2D const&)
{
	return nullptr;
}

void Viewport::_gui_control_grab_focus(Control*, bool) {}

#ifndef DISABLE_DEPRECATED


#ifndef XR_DISABLED
bool Viewport::_is_using_xr_115799() { return is_using_xr(); }
#endif

#endif // DISABLE_DEPRECATED

// ---------------------------------------------------------------------------
// SubViewport (flattened into Viewport)
// ---------------------------------------------------------------------------

void Viewport::set_size_force(const Size2i& p_size)
{
	ERR_MAIN_THREAD_GUARD;
	_internal_set_size(p_size, _get_view_count(), true);
}

void Viewport::set_view_count(const int p_view_count)
{
	ERR_MAIN_THREAD_GUARD;
	_internal_set_size(_get_size(), p_view_count);
}

int Viewport::get_view_count() const
{
	ERR_READ_THREAD_GUARD_V(1);
	return _get_view_count();
}

void Viewport::set_size_2d_override(const Size2i& p_size)
{
	ERR_MAIN_THREAD_GUARD;
	_set_size(_get_size(), _get_view_count(), p_size, true);
}

Size2i Viewport::get_size_2d_override() const
{
	ERR_READ_THREAD_GUARD_V(Size2i());
	return Size2i((_get_size_2d_override() + Size2(0.5, 0.5)).floor());
}

void Viewport::set_size_2d_override_stretch(bool p_enable)
{
	ERR_MAIN_THREAD_GUARD;
	SubViewportState* svs = _ensure_sub_vp_state();
	if (p_enable == svs->size_2d_override_stretch) {
		return;
	}

	svs->size_2d_override_stretch = p_enable;
	_set_size(_get_size(), _get_view_count(), _get_size_2d_override(), true);
}

bool Viewport::is_size_2d_override_stretch_enabled() const
{
	ERR_READ_THREAD_GUARD_V(false);
	if (vp_kind == VIEWPORT_SUB_VIEWPORT) {
		return _ensure_sub_vp_state()->size_2d_override_stretch;
	}
	return true;
}

void Viewport::set_update_mode(UpdateMode p_mode)
{
	ERR_MAIN_THREAD_GUARD;
	_ensure_sub_vp_state()->update_mode = p_mode;
	Renderer::viewport_set_update_mode(get_viewport_rid(), RSE::ViewportUpdateMode(p_mode));
}

Viewport::UpdateMode Viewport::get_update_mode() const
{
	ERR_READ_THREAD_GUARD_V(UPDATE_DISABLED);
	return _ensure_sub_vp_state()->update_mode;
}

void Viewport::set_clear_mode(ClearMode p_mode)
{
	ERR_MAIN_THREAD_GUARD;
	_ensure_sub_vp_state()->clear_mode = p_mode;
	Renderer::viewport_set_clear_mode(get_viewport_rid(), RSE::ViewportClearMode(p_mode));
}

Viewport::ClearMode Viewport::get_clear_mode() const
{
	ERR_READ_THREAD_GUARD_V(CLEAR_MODE_ALWAYS);
	return _ensure_sub_vp_state()->clear_mode;
}

void Viewport::_internal_set_size(Vector2i const& p_size, int p_view_count, bool p_force)
{
	_set_size(p_size, p_view_count, _get_size_2d_override(), p_force);
}



// ---------------------------------------------------------------------------
// Scene Type Registration
// ---------------------------------------------------------------------------

static Ref<ResourceFormatSaver> resource_saver_text;
static Ref<ResourceFormatLoader> resource_loader_text;

#if !defined(_3D_DISABLED) && defined(MODULE_MESHOPTIMIZER_ENABLED)
void initialize_meshoptimizer_module(ModuleInitializationLevel p_level);
void uninitialize_meshoptimizer_module(ModuleInitializationLevel p_level);
#endif

void unregister_scene_types()
{
#ifndef _3D_DISABLED
	ModelImporter3D::unregister_format_loader();
#if defined(MODULE_MESHOPTIMIZER_ENABLED)
	uninitialize_meshoptimizer_module(MODULE_INITIALIZATION_LEVEL_SCENE);
#endif
#endif
	SceneStrings::finalize();
}

void register_scene_types()
{
	SceneStrings::initialize();
#ifndef _3D_DISABLED
#if defined(MODULE_MESHOPTIMIZER_ENABLED)
	initialize_meshoptimizer_module(MODULE_INITIALIZATION_LEVEL_SCENE);
#endif
	ModelImporter3D::register_format_loader();
#endif
}

void register_scene_singletons() {}


// ---------------------------------------------------------------------------
// PropertyListHelper
// ---------------------------------------------------------------------------

HashMap<String, Vector<PropertyListHelper*>> PropertyListHelper::base_helpers;

void PropertyListHelper::clear_base_helpers()
{
	for (KeyValue<String, Vector<PropertyListHelper*>>& E : base_helpers) {
		for (PropertyListHelper* helper : E.value) {
			helper->clear();
		}
	}
	base_helpers.clear();
}

void PropertyListHelper::register_base_helper(
	const String& p_class_name, PropertyListHelper* p_helper)
{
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

