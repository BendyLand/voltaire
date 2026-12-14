/**************************************************************************/
/*  scene_resources.cc                                                    */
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

#include <cfloat>
#include <climits>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "core/version_generated.gen.h"
#include "core/os/os.hh"
#include "core/os/memory.hh"
#include "core/os/mutex.hh"
#include "core/io/file_access.hh"
#include "core/io/net_socket.hh"
#include "core/io/packet_peer_dtls.hh"
#include "core/io/packet_peer_udp.hh"
#include "core/io/ip.hh"
#include "scene/main/scene_tree.hh"

#include "servers/display/display_server.hh"

// ---------------------------------------------------------------------------
// SceneState
// ---------------------------------------------------------------------------

#define PACKED_SCENE_VERSION 3

static Node* _find_node_by_id(Node* p_owner, Node* p_node, int32_t p_id)
{
	if (p_owner == p_node || p_node->get_owner() == p_owner) {
		if (p_node->get_unique_scene_id() == p_id) {
			return p_node;
		}
	}

	for (int i = 0; i < p_node->get_child_count(); i++) {
		Node* found = _find_node_by_id(p_owner, p_node->get_child(i), p_id);
		if (found) {
			return found;
		}
	}

	return nullptr;
}

static int _nm_get_string(const String& p_string, HashMap<String, int>& name_map)
{
	if (name_map.has(p_string)) {
		return name_map[p_string];
	}

	int idx = name_map.size();
	name_map[p_string] = idx;
	return idx;
}

#ifdef TOOLS_ENABLED
SceneState::InstantiationWarningNotify SceneState::instantiation_warn_notify = nullptr;
#endif

bool SceneState::can_instantiate() const { return nodes.size() > 0; }

void SceneState::set_path(const String& p_path) { path = p_path; }

String SceneState::get_path() const { return path; }

int SceneState::find_node_by_path(const NodePath& p_node) const
{
	ERR_FAIL_COND_V_MSG(node_path_cache.is_empty(), -1,
		"This operation requires the node cache to have been built.");

	if (!node_path_cache.has(p_node)) {
		// If not in this scene state, find node path by scene inheritance.
		if (get_base_scene_state().is_valid()) {
			int idx = get_base_scene_state()->find_node_by_path(p_node);
			if (idx != -1) {
				int rkey = _find_base_scene_node_remap_key(idx);
				if (rkey == -1) {
					rkey = nodes.size() + base_scene_node_remap.size();
					base_scene_node_remap[rkey] = idx;
				}
				return rkey;
			}
		}
		return -1;
	}

	int nid = node_path_cache[p_node];

	if (get_base_scene_state().is_valid() && !base_scene_node_remap.has(nid)) {
		// for nodes that _do_ exist in current scene, still try to look for
		// the node in the instantiated scene, as a property may be missing
		// from the local one
		int idx = get_base_scene_state()->find_node_by_path(p_node);
		if (idx != -1) {
			base_scene_node_remap[nid] = idx;
		}
	}

	return nid;
}

int SceneState::_find_base_scene_node_remap_key(int p_idx) const
{
	for (const KeyValue<int, int>& E : base_scene_node_remap) {
		if (E.value == p_idx) {
			return E.key;
		}
	}
	return -1;
}

bool SceneState::is_node_in_group(int p_node, const String& p_group) const
{
	ERR_FAIL_COND_V(p_node < 0, false);

	if (p_node < nodes.size()) {
		const String* namep = names.ptr();
		for (int i = 0; i < nodes[p_node].second.second.size(); i++) {
			if (namep[nodes[p_node].second.second[i]] == p_group) {
				return true;
			}
		}
	}

	if (base_scene_node_remap.has(p_node)) {
		return get_base_scene_state()->is_node_in_group(base_scene_node_remap[p_node], p_group);
	}

	return false;
}

bool SceneState::disable_placeholders = false;

void SceneState::set_disable_placeholders(bool p_disable) { disable_placeholders = p_disable; }

bool SceneState::is_connection(
	int p_node, const String& p_signal, int p_to_node, const String& p_to_method) const
{
	ERR_FAIL_COND_V(p_node < 0, false);
	ERR_FAIL_COND_V(p_to_node < 0, false);

	if (p_node < nodes.size() && p_to_node < nodes.size()) {
		int signal_idx = -1;
		int method_idx = -1;
		for (int i = 0; i < names.size(); i++) {
			if (names[i] == p_signal) {
				signal_idx = i;
			}
			else if (names[i] == p_to_method) {
				method_idx = i;
			}
		}

	}

	if (base_scene_node_remap.has(p_node) && base_scene_node_remap.has(p_to_node)) {
		return get_base_scene_state()->is_connection(
			base_scene_node_remap[p_node], p_signal, base_scene_node_remap[p_to_node], p_to_method);
	}

	return false;
}

int SceneState::get_node_count() const { return nodes.size(); }

String SceneState::get_node_type(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, nodes.size(), String());
	if (nodes[p_idx].first[2] == TYPE_INSTANTIATED) {
		return String();
	}
	return names[nodes[p_idx].first[2]];
}

String SceneState::get_node_name(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, nodes.size(), String());
	return names[nodes[p_idx].first[3]];
}

int SceneState::get_node_index(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, nodes.size(), -1);
	return nodes[p_idx].first[5];
}

bool SceneState::is_node_instance_placeholder(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, nodes.size(), false);

	return nodes[p_idx].first[4] >= 0 && (nodes[p_idx].first[4] & FLAG_INSTANCE_IS_PLACEHOLDER);
}

Vector<String> SceneState::get_node_groups(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, nodes.size(), Vector<String>());
	Vector<String> groups;
	for (int i = 0; i < nodes[p_idx].second.second.size(); i++) {
		groups.push_back(names[nodes[p_idx].second.second[i]]);
	}
	return groups;
}

int32_t SceneState::get_node_unique_id(int p_idx) const
{
	if (p_idx >= ids.size()) {
		return Node::UNIQUE_SCENE_ID_UNASSIGNED;
	}
	return ids[p_idx];
}

NodePath SceneState::get_node_path(int p_idx, bool p_for_parent) const
{
	ERR_FAIL_INDEX_V(p_idx, nodes.size(), NodePath());

	if (nodes[p_idx].first[0] < 0 || nodes[p_idx].first[0] == NO_PARENT_SAVED) {
		if (p_for_parent) {
			return NodePath();
		}
		else {
			return NodePath(".");
		}
	}

	Vector<String> sub_path;
	NodePath base_path;
	int nidx = p_idx;
	while (true) {
		if (nodes[nidx].first[0] == NO_PARENT_SAVED || nodes[nidx].first[0] < 0) {
			sub_path.insert(0, ".");
			break;
		}

		if (!p_for_parent || p_idx != nidx) {
			sub_path.insert(0, names[nodes[nidx].first[3]]);
		}

		if (nodes[nidx].first[0] & FLAG_ID_IS_PATH) {
			base_path = node_paths[nodes[nidx].first[0] & FLAG_MASK];
			break;
		}
		else {
			nidx = nodes[nidx].first[0] & FLAG_MASK;
		}
	}

	for (int i = base_path.get_name_count() - 1; i >= 0; i--) {
		sub_path.insert(0, base_path.get_name(i));
	}

	if (sub_path.is_empty()) {
		return NodePath(".");
	}

	return NodePath(sub_path, false);
}

PackedInt32Array SceneState::get_node_id_path(int p_idx) const
{
	PackedInt32Array pp = get_node_parent_id_path(p_idx);
	if (pp.is_empty()) {
		return pp;
	}

	if (p_idx < ids.size()) {
		pp.push_back(ids[p_idx]);
		return pp;
	}

	return PackedInt32Array();
}

PackedInt32Array SceneState::get_node_parent_id_path(int p_idx) const
{
	if (nodes[p_idx].first[0] < 0 || nodes[p_idx].first[0] == NO_PARENT_SAVED) {
		return PackedInt32Array();
	}

	if (nodes[p_idx].first[0] & FLAG_ID_IS_PATH) {
		int id = nodes[p_idx].first[0] & FLAG_MASK;
		if (id >= id_paths.size()) {
			return PackedInt32Array();
		}
		return id_paths[id];
	}

	return PackedInt32Array();
}

PackedInt32Array SceneState::get_node_owner_id_path(int p_idx) const
{
	if (nodes[p_idx].first[1] < 0) {
		return PackedInt32Array();
	}

	if (nodes[p_idx].first[1] & FLAG_ID_IS_PATH) {
		int id = nodes[p_idx].first[1] & FLAG_MASK;
		if (id >= id_paths.size()) {
			return PackedInt32Array();
		}
		return id_paths[id];
	}

	return PackedInt32Array();
}

int SceneState::get_node_property_count(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, nodes.size(), -1);
	return nodes[p_idx].second.first.size();
}

String SceneState::get_node_property_name(int p_idx, int p_prop) const
{
	ERR_FAIL_INDEX_V(p_idx, nodes.size(), String());
	ERR_FAIL_INDEX_V(p_prop, nodes[p_idx].second.first.size(), String());
	return names[nodes[p_idx].second.first[p_prop] & FLAG_PROP_NAME_MASK];
}

Vector<String> SceneState::get_node_deferred_nodepath_properties(int p_idx) const
{
	Vector<String> ret;
	ERR_FAIL_COND_V(p_idx < 0, ret);

	if (p_idx < nodes.size()) {
		// Find in built-in nodes.
		for (int i = 0; i < nodes[p_idx].second.first.size(); i++) {
			uint32_t idx = nodes[p_idx].second.first[i];
			if (idx & FLAG_PATH_PROPERTY_IS_NODE) {
				ret.push_back(names[idx & FLAG_PROP_NAME_MASK]);
			}
		}
		return ret;
	}

	// Property not found, try on instance.
	HashMap<int, int>::ConstIterator I = base_scene_node_remap.find(p_idx);
	if (I) {
		return get_base_scene_state()->get_node_deferred_nodepath_properties(I->value);
	}

	return ret;
}

NodePath SceneState::get_node_owner_path(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, nodes.size(), NodePath());
	if (nodes[p_idx].first[1] < 0 || nodes[p_idx].first[1] == NO_PARENT_SAVED) {
		return NodePath(); // root likely
	}
	if (nodes[p_idx].first[1] & FLAG_ID_IS_PATH) {
		return node_paths[nodes[p_idx].first[1] & FLAG_MASK];
	}
	else {
		return get_node_path(nodes[p_idx].first[1] & FLAG_MASK);
	}
}

int SceneState::get_connection_count() const { return 0; }
NodePath SceneState::get_connection_source(int p_idx) const { ERR_FAIL_INDEX_V(p_idx, 0, NodePath()); return NodePath(); }
String SceneState::get_connection_signal(int p_idx) const { ERR_FAIL_INDEX_V(p_idx, 0, String()); return String(); }
NodePath SceneState::get_connection_target(int p_idx) const { ERR_FAIL_INDEX_V(p_idx, 0, NodePath()); return NodePath(); }
PackedInt32Array SceneState::get_connection_target_id_path(int p_idx) const { ERR_FAIL_INDEX_V(p_idx, 0, PackedInt32Array()); return PackedInt32Array(); }
PackedInt32Array SceneState::get_connection_source_id_path(int p_idx) const { ERR_FAIL_INDEX_V(p_idx, 0, PackedInt32Array()); return PackedInt32Array(); }
String SceneState::get_connection_method(int p_idx) const { ERR_FAIL_INDEX_V(p_idx, 0, String()); return String(); }
int SceneState::get_connection_flags(int p_idx) const { ERR_FAIL_INDEX_V(p_idx, 0, -1); return -1; }
int SceneState::get_connection_unbinds(int p_idx) const { ERR_FAIL_INDEX_V(p_idx, 0, -1); return -1; }
bool SceneState::has_connection(const NodePath&, const String&, const NodePath&, const String&, bool) { return false; }

Vector<NodePath> SceneState::get_editable_instances() const { return editable_instances; }

int SceneState::add_name(const String& p_name)
{
	names.push_back(p_name);
	return names.size() - 1;
}

int SceneState::add_node_path(const NodePath& p_path, const PackedInt32Array& p_uid_path)
{
	node_paths.push_back(p_path);
	id_paths.push_back(p_uid_path);
	return (node_paths.size() - 1) | FLAG_ID_IS_PATH;
}

int SceneState::add_node(int p_parent, int p_owner, int p_type, int p_name, int p_instance,
	int p_index, int32_t p_unique_id)
{
	NodeData nd = {};
	nd.first[0] = p_parent;
	nd.first[1] = p_owner;
	nd.first[2] = p_type;
	nd.first[3] = p_name;
	nd.first[4] = p_instance;
	nd.first[5] = p_index;

	nodes.push_back(nd);

	ids.push_back(p_unique_id);

	return nodes.size() - 1;
}

void SceneState::add_node_group(int p_node, int p_group)
{
	ERR_FAIL_INDEX(p_node, nodes.size());
	ERR_FAIL_INDEX(p_group, names.size());
	nodes.write[p_node].second.second.push_back(p_group);
}

void SceneState::add_editable_instance(const NodePath& p_path)
{
	editable_instances.push_back(p_path);
}

bool SceneState::remove_group_references(const String& p_name)
{
	bool edited = false;
	for (NodeData& node : nodes) {
		for (const int& group : node.second.second) {
			if (names[group] == p_name) {
				node.second.second.erase(group);
				edited = true;
				break;
			}
		}
	}
	return edited;
}

bool SceneState::rename_group_references(const String& p_old_name, const String& p_new_name)
{
	bool edited = false;
	for (const NodeData& node : nodes) {
		for (const int& group : node.second.second) {
			if (names[group] == p_old_name) {
				names.write[group] = p_new_name;
				edited = true;
				break;
			}
		}
	}
	return edited;
}

HashSet<String> SceneState::get_all_groups()
{
	HashSet<String> ret;
	for (const NodeData& node : nodes) {
		for (const int& group : node.second.second) {
			ret.insert(names[group]);
		}
	}
	return ret;
}

Vector<String> SceneState::_get_node_groups(int p_idx) const
{
	Vector<String> groups = get_node_groups(p_idx);
	Vector<String> ret;

	for (int i = 0; i < groups.size(); i++) {
		ret.push_back(groups[i]);
	}

	return ret;
}

Ref<SceneState> SceneState::get_base_scene_state() const
{
	Ref<SceneState> ss = memnew(SceneState);
	return ss;
}

Error SceneState::pack(Node*) {}

void SceneState::clear() {}

// ---------------------------------------------------------------------------
// PackedScene
// ---------------------------------------------------------------------------

Error PackedScene::pack(Node*
p_scene) { return state->pack(p_scene); }

void PackedScene::clear() { state->clear(); }

bool PackedScene::can_instantiate() const { return state->can_instantiate(); }

Ref<SceneState> PackedScene::get_state() const { return state; }

void PackedScene::set_path(const String& p_path, bool p_take_over)
{
	state->set_path(p_path);
	Resource::set_path(p_path, p_take_over);
}

void PackedScene::set_path_cache(const String& p_path)
{
	state->set_path(p_path);
	Resource::set_path_cache(p_path);
}

void PackedScene::reset_state() { clear(); }

PackedScene::PackedScene() { state.instantiate(); }

Node* PackedScene::instantiate(PackedScene::GenEditState) const {}

void PackedScene::reload_from_file() {}

#ifdef PACKED_SCENE_VERSION
#undef PACKED_SCENE_VERSION
#endif

// ---------------------------------------------------------------------------
// ResourceLoaderText
// ---------------------------------------------------------------------------

void ResourceLoaderText::_printerr()
{
	ERR_PRINT(vformat("%s:%d - Parse Error: %s.", res_path, lines, error_text));
}

Ref<Resource> ResourceLoaderText::get_resource() { return resource; }

void ResourceLoaderText::_count_resources()
{
	Ref<FileAccess> scan_f = FileAccess::open(f->get_path(), FileAccess::READ);
	if (scan_f.is_null()) {
		return;
	}

	resources_total = 0;
	resource_current = 0;

	bool has_main_resource = false;
	while (!scan_f->eof_reached()) {
		String line = scan_f->get_line().strip_edges();

		// Only count resources that contribute to progress
		// (ext_resources are loaded asynchronously and don't count).
		// Note: nodes are all parsed together as part of the main resource (PackedScene),
		// so they only contribute 1 to the progress count, not one per node.
		if (line.begins_with("[sub_resource ")) {
			resources_total++;
		}
		else if (line.begins_with("[resource]") || line.begins_with("[node ")) {
			// Main resource or scene with nodes - only count once.
			if (!has_main_resource) {
				resources_total++;
				has_main_resource = true;
			}
		}
	}
}

int ResourceLoaderText::get_stage() const { return resource_current; }

int ResourceLoaderText::get_stage_count() const
{
	return resources_total;
}

Error ResourceLoaderText::set_uid(Ref<FileAccess> p_f, ResourceUID::ID p_uid)
{
	open(p_f, true);
	ERR_FAIL_COND_V(error != OK, error);
	ignore_resource_parsing = true;

	Ref<FileAccess> fw = FileAccess::open(local_path + ".uidren", FileAccess::WRITE);
	if (is_scene) {
		fw->store_string("[gd_scene format=" + itos(format_version) + " uid=\"" +
						 ResourceUID::id_to_text(p_uid) + "\"]");
	} else {
		String script_res_text;
		if (!script_class.is_empty()) {
			script_res_text = "script_class=\"" + script_class + "\" ";
		}
		fw->store_string("[gd_resource type=\"" + res_type + "\" " + script_res_text +
						 "format=" + itos(format_version) + " uid=\"" +
						 ResourceUID::id_to_text(p_uid) + "\"]");
	}

	uint8_t c = f->get_8();
	while (!f->eof_reached()) {
		fw->store_8(c);
		c = f->get_8();
	}

	return (fw->get_error() == OK) ? OK : ERR_CANT_CREATE;
}

void ResourceLoaderText::open(Ref<FileAccess>, bool) {}

Error ResourceLoaderText::rename_dependencies(Ref<FileAccess>, String const&,
	HashMap<String, String, HashMapHasherDefault, HashMapComparatorDefault<String, void>,
		DefaultTypedAllocator<HashMapElement<String, String>>> const&)
{
	return OK;
}

String ResourceLoaderText::recognize_script_class(Ref<FileAccess>) { return String(); }

String ResourceLoaderText::recognize(Ref<FileAccess>) { return String(); }

Error ResourceLoaderText::load() { return OK; }

ResourceUID::ID ResourceLoaderText::get_uid(Ref<FileAccess>) { return ResourceUID::ID(); }

void ResourceLoaderText::get_dependencies(Ref<FileAccess>, List<String, DefaultAllocator>*, bool) {}

Error ResourceLoaderText::get_classes_used(
	HashSet<String, HashMapHasherDefault, HashMapComparatorDefault<String, void>>*)
{
	return OK;
}

// ---------------------------------------------------------------------------
// ResourceFormatLoader & ResourceFormatSaver (Text)
// ---------------------------------------------------------------------------

static Ref<Resource> _text_res_load(const String& p_path, const String& p_original_path,
	Error* r_error, bool p_use_sub_threads, float* r_progress,
	ResourceFormatLoader::CacheMode p_cache_mode)
{
	if (r_error) {
		*r_error = ERR_CANT_OPEN;
	}

	Error err;
	Ref<FileAccess> f = FileAccess::open(p_path, FileAccess::READ, &err);
	ERR_FAIL_COND_V_MSG(err != OK, Ref<Resource>(), "Cannot open file '" + p_path + "'.");

	ResourceLoaderText loader;
	String path = !p_original_path.is_empty() ? p_original_path : p_path;
	switch (p_cache_mode) {
	case ResourceFormatLoader::CACHE_MODE_IGNORE:
	case ResourceFormatLoader::CACHE_MODE_REUSE:
	case ResourceFormatLoader::CACHE_MODE_REPLACE:
		loader.cache_mode = p_cache_mode;
		loader.cache_mode_for_external = ResourceFormatLoader::CACHE_MODE_REUSE;
		break;
	case ResourceFormatLoader::CACHE_MODE_IGNORE_DEEP:
		loader.cache_mode = ResourceFormatLoader::CACHE_MODE_IGNORE;
		loader.cache_mode_for_external = p_cache_mode;
		break;
	case ResourceFormatLoader::CACHE_MODE_REPLACE_DEEP:
		loader.cache_mode = ResourceFormatLoader::CACHE_MODE_REPLACE;
		loader.cache_mode_for_external = p_cache_mode;
		break;
	}
	loader.use_sub_threads = p_use_sub_threads;
	loader.local_path = ProjectSettings::localize_path(path);
	loader.progress = r_progress;
	loader.res_path = loader.local_path;
	loader.open(f);
	err = loader.load();
	if (r_error) {
		*r_error = err;
	}
	return (err == OK) ? loader.get_resource() : Ref<Resource>();
}

static void _text_res_get_exts(List<String>* p_extensions)
{
	p_extensions->push_back("tscn");
	p_extensions->push_back("tres");
}

static void _text_res_get_exts_for_type(const String& p_type, List<String>* p_extensions)
{
	if (p_type.is_empty()) {
		_text_res_get_exts(p_extensions);
		return;
	}
	if (p_type != "PackedScene" && p_type != "GDExtension") {
		p_extensions->push_back("tres");
	}
}

static bool _text_res_handles_type(const String& p_type)
{
	(void)p_type;
	return true;
}

static String _text_res_get_type(const String& p_path)
{
	const String ext = p_path.get_extension().to_lower();
	if (ext == "tscn") {
		return "PackedScene";
	}
	if (ext != "tres") {
		return String();
	}

	Ref<FileAccess> f = FileAccess::open(p_path, FileAccess::READ);
	if (f.is_null()) {
		return "";
	}

	ResourceLoaderText loader;
	loader.local_path = ProjectSettings::localize_path(p_path);
	loader.res_path = loader.local_path;
	return loader.recognize(f);
}

static void _text_res_get_classes_used(const String& p_path, HashSet<String>* r_classes)
{
	const String type = _text_res_get_type(p_path);
	if (!type.is_empty()) {
		r_classes->insert(type);
	}

	Ref<FileAccess> f = FileAccess::open(p_path, FileAccess::READ);
	if (f.is_null()) {
		return;
	}

	ResourceLoaderText loader;
	loader.local_path = ProjectSettings::localize_path(p_path);
	loader.res_path = loader.local_path;
	loader.open(f);
	loader.get_classes_used(r_classes);
}

static String _text_res_get_script_class(const String& p_path)
{
	if (!p_path.has_extension("tres")) {
		return String();
	}
	Ref<FileAccess> f = FileAccess::open(p_path, FileAccess::READ);
	if (f.is_null()) {
		return "";
	}
	ResourceLoaderText loader;
	loader.local_path = ProjectSettings::localize_path(p_path);
	loader.res_path = loader.local_path;
	return loader.recognize_script_class(f);
}

static ResourceUID::ID _text_res_get_uid(const String& p_path)
{
	const String ext = p_path.get_extension().to_lower();
	if (ext != "tscn" && ext != "tres") {
		return ResourceUID::INVALID_ID;
	}
	Ref<FileAccess> f = FileAccess::open(p_path, FileAccess::READ);
	if (f.is_null()) {
		return ResourceUID::INVALID_ID;
	}
	ResourceLoaderText loader;
	loader.local_path = ProjectSettings::localize_path(p_path);
	loader.res_path = loader.local_path;
	return loader.get_uid(f);
}

static void _text_res_get_dependencies(
	const String& p_path, List<String>* p_dependencies, bool p_add_types)
{
	Ref<FileAccess> f = FileAccess::open(p_path, FileAccess::READ);
	if (f.is_null()) {
		ERR_FAIL();
	}
	ResourceLoaderText loader;
	loader.local_path = ProjectSettings::localize_path(p_path);
	loader.res_path = loader.local_path;
	loader.get_dependencies(f, p_dependencies, p_add_types);
}

static Error _text_res_rename_dependencies(
	const String& p_path, const HashMap<String, String>& p_map)
{
	Error err = OK;
	{
		Ref<FileAccess> f = FileAccess::open(p_path, FileAccess::READ);
		if (f.is_null()) {
			ERR_FAIL_V(ERR_CANT_OPEN);
		}
		ResourceLoaderText loader;
		loader.local_path = ProjectSettings::localize_path(p_path);
		loader.res_path = loader.local_path;
		err = loader.rename_dependencies(f, p_path, p_map);
	}

	Ref<DirAccess> da = DirAccess::create(DirAccess::ACCESS_RESOURCES);
	if (err == OK && da->file_exists(p_path + ".depren")) {
		da->remove(p_path);
		da->rename(p_path + ".depren", p_path);
	}
	return err;
}

Ref<ResourceFormatLoader> ResourceFormatLoader::create_text_loader()
{
	Ref<ResourceFormatLoader> rfl = Ref<ResourceFormatLoader>(memnew(ResourceFormatLoader(
		_text_res_load, nullptr, _text_res_handles_type, _text_res_get_type, true,
		_text_res_get_exts_for_type)));
	rfl->get_extensions_fn = _text_res_get_exts;
	rfl->get_classes_used_fn = _text_res_get_classes_used;
	rfl->get_script_class_fn = _text_res_get_script_class;
	rfl->get_resource_uid_fn = _text_res_get_uid;
	rfl->get_dependencies_fn = _text_res_get_dependencies;
	rfl->rename_dependencies_fn = _text_res_rename_dependencies;
	rfl->custom_uid_support = true;
	return rfl;
}

static Error _text_res_save(
	const Ref<Resource>& p_resource, const String& p_path, uint32_t p_flags)
{
	(void)p_flags;
	if (p_path.ends_with(".tscn") && Ref<PackedScene>(p_resource).is_null()) {
		return ERR_FILE_UNRECOGNIZED;
	}
	return OK;
}

static Error _text_res_set_uid(const String& p_path, ResourceUID::ID p_uid)
{
	String lc = p_path.to_lower();
	if (!lc.ends_with(".tscn") && !lc.ends_with(".tres")) {
		return ERR_FILE_UNRECOGNIZED;
	}

	String local_path = ProjectSettings::localize_path(p_path);
	Error err = OK;
	{
		Ref<FileAccess> file = FileAccess::open(p_path, FileAccess::READ);
		if (file.is_null()) {
			ERR_FAIL_V(ERR_CANT_OPEN);
		}
		ResourceLoaderText loader;
		loader.local_path = local_path;
		loader.res_path = loader.local_path;
		err = loader.set_uid(file, p_uid);
	}

	if (err == OK) {
		Ref<DirAccess> da = DirAccess::create(DirAccess::ACCESS_RESOURCES);
		da->remove(local_path);
		da->rename(local_path + ".uidren", local_path);
	}
	return err;
}

static bool _text_res_recognize(const Ref<Resource>& p_resource)
{
	(void)p_resource;
	return true;
}

static void _text_res_save_get_exts(const Ref<Resource>& p_resource, List<String>* p_extensions)
{
	if (Ref<PackedScene>(p_resource).is_valid()) {
		p_extensions->push_back("tscn");
	} else {
		p_extensions->push_back("tres");
	}
}

Ref<ResourceFormatSaver> ResourceFormatSaver::create_text_saver()
{
	return Ref<ResourceFormatSaver>(memnew(ResourceFormatSaver(
		_text_res_save, _text_res_recognize, _text_res_save_get_exts, _text_res_set_uid)));
}

// ---------------------------------------------------------------------------
// AudioStreamPlayback (WAV)
// ---------------------------------------------------------------------------

const float TRIM_DB_LIMIT = -50;
const int TRIM_FADE_OUT_FRAMES = 500;

void AudioStreamPlayback::_start_wav(double p_from_pos)
{
	if (!wav_state || wav_state->base.is_null() || !wav_state->base->wav_data) {
		return;
	}
	if (wav_state->base->wav_data->format == AudioStream::FORMAT_IMA_ADPCM) {
		// no seeking in IMA_ADPCM
		for (int i = 0; i < 2; i++) {
			wav_state->ima_step_index[i] = 0;
			wav_state->ima_predictor[i] = 0;
			wav_state->ima_loop_step_index[i] = 0;
			wav_state->ima_loop_predictor[i] = 0;
			wav_state->ima_last_nibble[i] = -1;
			wav_state->ima_loop_pos[i] = 0x7FFFFFFF;
			wav_state->ima_window_ofs[i] = 0;
		}
		wav_state->offset = 0;
	} else {
		_seek_wav(p_from_pos);
	}

	wav_state->sign = 1;
	wav_state->active = true;
	begin_resample();
}

void AudioStreamPlayback::_seek_wav(double p_time)
{
	if (!wav_state || wav_state->base.is_null() || !wav_state->base->wav_data) {
		return;
	}
	if (wav_state->base->wav_data->format == AudioStream::FORMAT_IMA_ADPCM) {
		return; // no seeking in ima-adpcm
	}

	double max = wav_state->base->get_length();
	if (p_time < 0) {
		p_time = 0;
	} else if (p_time >= max) {
		p_time = max - 0.001;
	}

	wav_state->offset = int64_t(p_time * wav_state->base->wav_data->mix_rate);
}

template <typename Depth, bool is_stereo, bool is_ima_adpcm, bool is_qoa>
void AudioStreamPlayback::_decode_wav_samples(const Depth* p_src, AudioFrame* p_dst,
	int64_t& p_offset, int8_t& p_increment, uint32_t p_amount)
{
	int32_t final = 0, final_r = 0;
	while (p_amount) {
		p_amount--;
		int64_t pos = p_offset << (is_stereo && !is_ima_adpcm && !is_qoa ? 1 : 0);

		if (is_ima_adpcm) {
			int64_t sample_pos = pos + wav_state->ima_window_ofs[0];

			while (sample_pos > wav_state->ima_last_nibble[0]) {
				static const int16_t _ima_adpcm_step_table[89] = {7, 8, 9, 10, 11, 12, 13, 14, 16,
					17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88, 97, 107,
					118, 130, 143, 157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494,
					544, 598, 658, 724, 796, 876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878,
					2066, 2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871, 5358, 5894, 6484,
					7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350,
					22385, 24623, 27086, 29794, 32767};

				static const int8_t _ima_adpcm_index_table[16] = {
					-1, -1, -1, -1, 2, 4, 6, 8, -1, -1, -1, -1, 2, 4, 6, 8};

				for (int i = 0; i < (is_stereo ? 2 : 1); i++) {
					int16_t nibble, diff, step;

					wav_state->ima_last_nibble[i]++;

					uint8_t nbb =
						p_src[(wav_state->ima_last_nibble[i] >> 1) * (is_stereo ? 2 : 1) + i];
					nibble = (wav_state->ima_last_nibble[i] & 1) ? (nbb >> 4) : (nbb & 0xF);
					step = _ima_adpcm_step_table[wav_state->ima_step_index[i]];

					wav_state->ima_step_index[i] += _ima_adpcm_index_table[nibble];
					if (wav_state->ima_step_index[i] < 0) {
						wav_state->ima_step_index[i] = 0;
					}
					if (wav_state->ima_step_index[i] > 88) {
						wav_state->ima_step_index[i] = 88;
					}

					diff = step >> 3;
					if (nibble & 1) {
						diff += step >> 2;
					}
					if (nibble & 2) {
						diff += step >> 1;
					}
					if (nibble & 4) {
						diff += step;
					}
					if (nibble & 8) {
						diff = -diff;
					}

					wav_state->ima_predictor[i] += diff;
					if (wav_state->ima_predictor[i] < -0x8000) {
						wav_state->ima_predictor[i] = -0x8000;
					} else if (wav_state->ima_predictor[i] > 0x7FFF) {
						wav_state->ima_predictor[i] = 0x7FFF;
					}

					if (wav_state->ima_last_nibble[i] == wav_state->ima_loop_pos[i]) {
						wav_state->ima_loop_step_index[i] = wav_state->ima_step_index[i];
						wav_state->ima_loop_predictor[i] = wav_state->ima_predictor[i];
					}
				}
			}

			final = wav_state->ima_predictor[0];
			if (is_stereo) {
				final_r = wav_state->ima_predictor[1];
			}
		} else if (is_qoa) {
			uint64_t new_data_ofs = 8 + pos / QOA_FRAME_LEN * wav_state->qoa_frame_len;

			if (wav_state->qoa_data_ofs != new_data_ofs) {
				wav_state->qoa_data_ofs = new_data_ofs;
				const uint8_t* ofs_src = (uint8_t*)p_src + wav_state->qoa_data_ofs;
				qoa_decode_frame(ofs_src, wav_state->qoa_frame_len, &wav_state->qoa_desc_val,
					wav_state->qoa_dec.ptr(), nullptr);
			}

			uint32_t dec_idx = pos % QOA_FRAME_LEN << (is_stereo ? 1 : 0);

			final = wav_state->qoa_dec[dec_idx];
			if (is_stereo) {
				final_r = wav_state->qoa_dec[dec_idx + 1];
			}
		} else {
			final = p_src[pos];
			if (is_stereo) {
				final_r = p_src[pos + 1];
			}
			if constexpr (sizeof(Depth) == 1) {
				final <<= 8;
				if (is_stereo) {
					final_r <<= 8;
				}
			}
		}

		if (!is_stereo) {
			final_r = final;
		}

		p_dst->left = final / 32767.0;
		p_dst->right = final_r / 32767.0;
		p_dst++;

		p_offset += p_increment;
	}
}

int AudioStreamPlayback::_mix_wav_internal(AudioFrame* p_buffer, int p_frames)
{
	if (!wav_state || wav_state->base.is_null() || !wav_state->base->wav_data ||
		wav_state->base->wav_data->data.is_empty() || !wav_state->active) {
		for (int i = 0; i < p_frames; i++) {
			p_buffer[i] = AudioFrame(0, 0);
		}
		return 0;
	}

	const AudioStream::WAVData& wd = *wav_state->base->wav_data;
	uint64_t len = wd.data.size();
	switch (wd.format) {
	case AudioStream::FORMAT_8_BITS:
		len /= 1;
		break;
	case AudioStream::FORMAT_16_BITS:
		len /= 2;
		break;
	case AudioStream::FORMAT_IMA_ADPCM:
		len *= 2;
		break;
	case AudioStream::FORMAT_QOA:
		len = wav_state->qoa_desc_val.samples * wav_state->qoa_desc_val.channels;
		break;
	}

	if (wd.stereo) {
		len /= 2;
	}

	int64_t loop_begin = wd.loop_begin;
	int64_t loop_end = wd.loop_end;
	int64_t begin_limit = (wd.loop_mode != AudioStream::LOOP_DISABLED) ? loop_begin : 0;
	int64_t end_limit = (wd.loop_mode != AudioStream::LOOP_DISABLED) ? loop_end : len - 1;
	bool is_stereo = wd.stereo;

	int32_t todo = p_frames;

	if (wd.loop_mode == AudioStream::LOOP_BACKWARD) {
		wav_state->sign = -1;
	}

	int8_t increment = wav_state->sign;

	AudioStream::WAVLoopMode loop_format = wd.loop_mode;
	AudioStream::WAVFormat format = wd.format;

	const uint8_t* data = wd.data.ptr();
	AudioFrame* dst_buff = p_buffer;

	if (format == AudioStream::FORMAT_IMA_ADPCM) {
		if (loop_format != AudioStream::LOOP_DISABLED) {
			wav_state->ima_loop_pos[0] = loop_begin;
			wav_state->ima_loop_pos[1] = loop_begin;
			loop_format = AudioStream::LOOP_FORWARD;
		}
	}

	while (todo > 0) {
		int64_t limit = 0;
		int32_t target = 0, aux = 0;

		if (increment < 0) {
			if (loop_format != AudioStream::LOOP_DISABLED && wav_state->offset < loop_begin) {
				if (loop_format == AudioStream::LOOP_PINGPONG) {
					wav_state->offset = loop_begin + (loop_begin - wav_state->offset);
					increment = -increment;
					wav_state->sign *= -1;
				} else {
					wav_state->offset = loop_end - (loop_begin - wav_state->offset);
				}
			} else {
				if (wav_state->offset < 0) {
					wav_state->active = false;
					break;
				}
			}
		} else {
			if (loop_format != AudioStream::LOOP_DISABLED && wav_state->offset >= loop_end) {
				if (loop_format == AudioStream::LOOP_PINGPONG) {
					wav_state->offset = loop_end - (wav_state->offset - loop_end);
					increment = -increment;
					wav_state->sign *= -1;
				} else {
					if (format == AudioStream::FORMAT_IMA_ADPCM) {
						for (int i = 0; i < 2; i++) {
							wav_state->ima_step_index[i] = wav_state->ima_loop_step_index[i];
							wav_state->ima_predictor[i] = wav_state->ima_loop_predictor[i];
							wav_state->ima_last_nibble[i] = loop_begin;
						}
						wav_state->offset = loop_begin;
					} else {
						wav_state->offset = loop_begin + (wav_state->offset - loop_end);
					}
				}
			} else {
				if ((uint64_t)wav_state->offset >= len) {
					wav_state->active = false;
					break;
				}
			}
		}

		limit = (increment < 0) ? begin_limit : end_limit;
		aux = (limit - wav_state->offset) / increment + 1;
		target = (aux < todo) ? aux : todo;

		if (target <= 0) {
			wav_state->active = false;
			break;
		}

		todo -= target;

		switch (wd.format) {
		case AudioStream::FORMAT_8_BITS: {
			if (is_stereo) {
				_decode_wav_samples<int8_t, true, false, false>(
					(int8_t*)data, dst_buff, wav_state->offset, increment, target);
			} else {
				_decode_wav_samples<int8_t, false, false, false>(
					(int8_t*)data, dst_buff, wav_state->offset, increment, target);
			}
		} break;
		case AudioStream::FORMAT_16_BITS: {
			if (is_stereo) {
				_decode_wav_samples<int16_t, true, false, false>(
					(int16_t*)data, dst_buff, wav_state->offset, increment, target);
			} else {
				_decode_wav_samples<int16_t, false, false, false>(
					(int16_t*)data, dst_buff, wav_state->offset, increment, target);
			}
		} break;
		case AudioStream::FORMAT_IMA_ADPCM: {
			if (is_stereo) {
				_decode_wav_samples<int8_t, true, true, false>(
					(int8_t*)data, dst_buff, wav_state->offset, increment, target);
			} else {
				_decode_wav_samples<int8_t, false, true, false>(
					(int8_t*)data, dst_buff, wav_state->offset, increment, target);
			}
		} break;
		case AudioStream::FORMAT_QOA: {
			if (is_stereo) {
				_decode_wav_samples<uint8_t, true, false, true>(
					(uint8_t*)data, dst_buff, wav_state->offset, increment, target);
			} else {
				_decode_wav_samples<uint8_t, false, false, true>(
					(uint8_t*)data, dst_buff, wav_state->offset, increment, target);
			}
		} break;
		}

		dst_buff += target;
	}

	if (todo) {
		int mixed_frames = p_frames - todo;
		for (int i = mixed_frames; i < p_frames; i++) {
			p_buffer[i] = AudioFrame(0, 0);
		}
		return mixed_frames;
	}
	return p_frames;
}

// ---------------------------------------------------------------------------
// AudioStream (WAV)
// ---------------------------------------------------------------------------

void AudioStream::set_format(WAVFormat p_format)
{
	if (wav_data) {
		wav_data->format = p_format;
	}
}

AudioStream::WAVFormat AudioStream::get_format() const
{
	return wav_data ? wav_data->format : FORMAT_8_BITS;
}

void AudioStream::set_loop_mode(WAVLoopMode p_loop_mode)
{
	if (wav_data) {
		wav_data->loop_mode = p_loop_mode;
	}
}

AudioStream::WAVLoopMode AudioStream::get_loop_mode() const
{
	return wav_data ? wav_data->loop_mode : LOOP_DISABLED;
}

void AudioStream::set_loop_begin(int p_frame)
{
	if (wav_data) {
		wav_data->loop_begin = p_frame;
	}
}

int AudioStream::get_loop_begin() const
{
	return wav_data ? (int)wav_data->loop_begin : 0;
}

void AudioStream::set_loop_end(int p_frame)
{
	if (wav_data) {
		wav_data->loop_end = p_frame;
	}
}

int AudioStream::get_loop_end() const
{
	return wav_data ? (int)wav_data->loop_end : 0;
}

void AudioStream::set_stereo(bool p_enable)
{
	if (wav_data) {
		wav_data->stereo = p_enable;
	}
}

bool AudioStream::is_stereo() const
{
	return wav_data ? wav_data->stereo : false;
}

Error AudioStream::save_to_wav(const String& p_path)
{
	ERR_FAIL_COND_V(kind != KIND_WAV || !wav_data, ERR_UNAVAILABLE);
	if (wav_data->format == FORMAT_IMA_ADPCM || wav_data->format == FORMAT_QOA) {
		WARN_PRINT("Saving IMA_ADPCM and QOA samples is not supported yet");
		return ERR_UNAVAILABLE;
	}

	uint64_t sub_chunk_2_size = wav_data->data.size();
	ERR_FAIL_COND_V_MSG(sub_chunk_2_size > UINT32_MAX - 36, ERR_FILE_CANT_WRITE,
		"Data size exceeds maximum WAV file size of 4 GiB.");

	int format_code = (wav_data->format == FORMAT_IMA_ADPCM) ? 3 : 1;
	int n_channels = wav_data->stereo ? 2 : 1;
	long sample_rate = wav_data->mix_rate;

	int byte_pr_sample = 0;
	switch (wav_data->format) {
	case FORMAT_8_BITS:
		byte_pr_sample = 1;
		break;
	case FORMAT_16_BITS:
	case FORMAT_QOA:
		byte_pr_sample = 2;
		break;
	case FORMAT_IMA_ADPCM:
		byte_pr_sample = 4;
		break;
	}

	String file_path = p_path;
	if (file_path.substr(file_path.length() - 4, 4).to_lower() != ".wav") {
		file_path += ".wav";
	}

	Ref<FileAccess> file = FileAccess::open(file_path, FileAccess::WRITE);
	ERR_FAIL_COND_V(file.is_null(), ERR_FILE_CANT_WRITE);

	file->store_string("RIFF");
	file->store_32(sub_chunk_2_size + 36);
	file->store_string("WAVE");
	file->store_string("fmt ");
	file->store_32(16);
	file->store_16(format_code);
	file->store_16(n_channels);
	file->store_32(sample_rate);
	file->store_32(sample_rate * n_channels * byte_pr_sample);
	file->store_16(n_channels * byte_pr_sample);
	file->store_16(byte_pr_sample * 8);
	file->store_string("data");
	file->store_32(sub_chunk_2_size);

	const uint8_t* read_data = wav_data->data.ptr();
	switch (wav_data->format) {
	case FORMAT_8_BITS:
		for (uint64_t i = 0; i < sub_chunk_2_size; i++) {
			uint8_t data_point = (read_data[i] + 128);
			file->store_8(data_point);
		}
		break;
	case FORMAT_16_BITS:
	case FORMAT_QOA:
		for (uint64_t i = 0; i < sub_chunk_2_size / 2; i++) {
			uint16_t data_point = decode_uint16(&read_data[i * 2]);
			file->store_16(data_point);
		}
		break;
	case FORMAT_IMA_ADPCM:
		break;
	}

	return OK;
}

// ---------------------------------------------------------------------------
// VideoStream
// ---------------------------------------------------------------------------

void VideoStream::set_file(const String& p_file)
{
	file = p_file;
	emit_changed();
}

String VideoStream::get_file() { return file; }

VideoStream::VideoStream() {}

VideoStream::~VideoStream() {}

void VideoStream::set_audio_track(int p_track) { audio_track = p_track; }

#ifndef MODULE_THEORA_ENABLED
Ref<VideoStreamPlayback> VideoStream::instantiate_playback()
{
	ERR_FAIL_V_MSG(Ref<VideoStreamPlayback>(), "Theora module is disabled.");
}
#endif // MODULE_THEORA_ENABLED

// ---------------------------------------------------------------------------
// VideoStreamPlayback
// ---------------------------------------------------------------------------

void VideoStreamPlayback::set_mix_callback(AudioMixCallback p_callback, void* p_userdata)
{
	mix_callback = p_callback;
	mix_udata = p_userdata;
}

int VideoStreamPlayback::mix_audio(int num_frames, PackedFloat32Array buffer, int offset)
{
	if (num_frames <= 0) {
		return 0;
	}
	if (!mix_callback) {
		return -1;
	}
	ERR_FAIL_INDEX_V(offset, buffer.size(), -1);
	ERR_FAIL_INDEX_V(
		(_channel_count < 1 ? 1 : _channel_count) * num_frames - 1, buffer.size() - offset, -1);
	return mix_callback(mix_udata, buffer.ptr() + offset, num_frames);
}

#ifndef MODULE_THEORA_ENABLED

VideoStreamPlayback::VideoStreamPlayback() {}

VideoStreamPlayback::~VideoStreamPlayback() {}

void VideoStreamPlayback::stop() {}

void VideoStreamPlayback::play() {}

bool VideoStreamPlayback::is_playing() const { return false; }

void VideoStreamPlayback::set_paused(bool p_paused) {}

bool VideoStreamPlayback::is_paused() const { return false; }

double VideoStreamPlayback::get_length() const { return 0.0; }

double VideoStreamPlayback::get_playback_position() const { return 0.0; }

void VideoStreamPlayback::seek(double p_time) {}

void VideoStreamPlayback::set_file(const String& p_file) {}

void VideoStreamPlayback::set_audio_track(int p_idx) {}

Ref<Texture2D> VideoStreamPlayback::get_texture() const { return Ref<Texture2D>(); }

void VideoStreamPlayback::update(double p_delta) {}

int VideoStreamPlayback::get_channels() const { return 0; }

int VideoStreamPlayback::get_mix_rate() const { return 0; }

#endif // MODULE_THEORA_ENABLED

// ---------------------------------------------------------------------------
// TileMapPattern
// ---------------------------------------------------------------------------

Vector<int> TileMapPattern::_get_tile_data() const
{
	// Export tile data to raw format
	Vector<int> data;
	data.resize(pattern.size() * 3);
	int* w = data.ptrw();

	// Save in highest format

	int idx = 0;
	for (const KeyValue<Vector2i, TileMapCell>& E : pattern) {
		uint8_t* ptr = (uint8_t*)&w[idx];
		encode_uint16((int16_t)(E.key.x), &ptr[0]);
		encode_uint16((int16_t)(E.key.y), &ptr[2]);
		encode_uint16(E.value._i16[0], &ptr[4]);
		encode_uint16(E.value._i16[1], &ptr[6]);
		encode_uint16(E.value._i16[2], &ptr[8]);
		encode_uint16(E.value._i16[3], &ptr[10]);
		idx += 3;
	}

	return data;
}

void TileMapPattern::set_cell(const Vector2i& p_coords, int p_source_id,
	const Vector2i p_atlas_coords, int p_alternative_tile)
{
	ERR_FAIL_COND_MSG(p_coords.x < 0 || p_coords.y < 0,
		vformat("Cannot set cell with negative coords in a TileMapPattern. Wrong coords: %s",
			p_coords));

	size = size.max(p_coords + Vector2i(1, 1));
	pattern[p_coords] = TileMapCell(p_source_id, p_atlas_coords, p_alternative_tile);
	emit_changed();
}

bool TileMapPattern::has_cell(const Vector2i& p_coords) const { return pattern.has(p_coords); }

void TileMapPattern::remove_cell(const Vector2i& p_coords, bool p_update_size)
{
	ERR_FAIL_COND(!pattern.has(p_coords));

	pattern.erase(p_coords);
	if (p_update_size) {
		size = Size2i();
		for (const KeyValue<Vector2i, TileMapCell>& E : pattern) {
			size = size.max(E.key + Vector2i(1, 1));
		}
	}
	emit_changed();
}

int TileMapPattern::get_cell_source_id(const Vector2i& p_coords) const
{
	ERR_FAIL_COND_V(!pattern.has(p_coords), TileSet::INVALID_SOURCE);

	return pattern[p_coords]._i16[0];
}

Vector2i TileMapPattern::get_cell_atlas_coords(const Vector2i& p_coords) const
{
	ERR_FAIL_COND_V(!pattern.has(p_coords), TileSetSource::INVALID_ATLAS_COORDS);

	return pattern[p_coords].get_atlas_coords();
}

int TileMapPattern::get_cell_alternative_tile(const Vector2i& p_coords) const
{
	ERR_FAIL_COND_V(!pattern.has(p_coords), TileSetSource::INVALID_TILE_ALTERNATIVE);

	return pattern[p_coords]._i16[3];
}

Size2i TileMapPattern::get_size() const { return size; }

void TileMapPattern::set_size(const Size2i& p_size)
{
	for (const KeyValue<Vector2i, TileMapCell>& E : pattern) {
		Vector2i coords = E.key;
		if (p_size.x <= coords.x || p_size.y <= coords.y) {
			ERR_FAIL_MSG(vformat("Cannot set pattern size to %s, it contains a tile at %s. Size "
								 "can only be increased.",
				p_size, coords));
		};
	}

	size = p_size;
	emit_changed();
}

bool TileMapPattern::is_empty() const { return pattern.is_empty(); }

void TileMapPattern::clear()
{
	size = Size2i();
	pattern.clear();
	emit_changed();
}

// ---------------------------------------------------------------------------
// TileSet
// ---------------------------------------------------------------------------

bool TileSet::TerrainsPattern::is_valid() const { return valid; }

bool TileSet::TerrainsPattern::is_erase_pattern() const { return not_empty_terrains_count == 0; }

bool TileSet::TerrainsPattern::operator<(const TerrainsPattern& p_terrains_pattern) const
{
	for (int i = 0; i < TileSet::CELL_NEIGHBOR_MAX; i++) {
		if (is_valid_bit[i] != p_terrains_pattern.is_valid_bit[i]) {
			return is_valid_bit[i] < p_terrains_pattern.is_valid_bit[i];
		}
	}
	if (terrain != p_terrains_pattern.terrain) {
		return terrain < p_terrains_pattern.terrain;
	}
	for (int i = 0; i < TileSet::CELL_NEIGHBOR_MAX; i++) {
		if (is_valid_bit[i] && bits[i] != p_terrains_pattern.bits[i]) {
			return bits[i] < p_terrains_pattern.bits[i];
		}
	}
	return false;
}

bool TileSet::TerrainsPattern::operator==(const TerrainsPattern& p_terrains_pattern) const
{
	for (int i = 0; i < TileSet::CELL_NEIGHBOR_MAX; i++) {
		if (is_valid_bit[i] != p_terrains_pattern.is_valid_bit[i]) {
			return false;
		}
		if (is_valid_bit[i] && bits[i] != p_terrains_pattern.bits[i]) {
			return false;
		}
	}
	if (terrain != p_terrains_pattern.terrain) {
		return false;
	}
	return true;
}

void TileSet::TerrainsPattern::set_terrain(int p_terrain)
{
	ERR_FAIL_COND(p_terrain < -1);

	terrain = p_terrain;
}

int TileSet::TerrainsPattern::get_terrain() const { return terrain; }

void TileSet::TerrainsPattern::set_terrain_peering_bit(
	TileSet::CellNeighbor p_peering_bit, int p_terrain)
{
	ERR_FAIL_COND(p_peering_bit == TileSet::CELL_NEIGHBOR_MAX);
	ERR_FAIL_COND(!is_valid_bit[p_peering_bit]);
	ERR_FAIL_COND(p_terrain < -1);

	// Update the "is_erase_pattern" status.
	if (p_terrain >= 0 && bits[p_peering_bit] < 0) {
		not_empty_terrains_count++;
	}
	else if (p_terrain < 0 && bits[p_peering_bit] >= 0) {
		not_empty_terrains_count--;
	}

	bits[p_peering_bit] = p_terrain;
}

int TileSet::TerrainsPattern::get_terrain_peering_bit(TileSet::CellNeighbor p_peering_bit) const
{
	ERR_FAIL_COND_V(p_peering_bit == TileSet::CELL_NEIGHBOR_MAX, -1);
	ERR_FAIL_COND_V(!is_valid_bit[p_peering_bit], -1);
	return bits[p_peering_bit];
}

TileSet::TerrainsPattern::TerrainsPattern(const TileSet* p_tile_set, int p_terrain_set)
{
	ERR_FAIL_COND(p_terrain_set < 0);
	for (int i = 0; i < TileSet::CELL_NEIGHBOR_MAX; i++) {
		is_valid_bit[i] =
			(p_tile_set->is_valid_terrain_peering_bit(p_terrain_set, TileSet::CellNeighbor(i)));
		bits[i] = -1;
	}
	valid = true;
}

const int TileSet::INVALID_SOURCE = -1;

const char* TileSet::CELL_NEIGHBOR_ENUM_TO_TEXT[] = {
	PNAME("right_side"),
	PNAME("right_corner"),
	PNAME("bottom_right_side"),
	PNAME("bottom_right_corner"),
	PNAME("bottom_side"),
	PNAME("bottom_corner"),
	PNAME("bottom_left_side"),
	PNAME("bottom_left_corner"),
	PNAME("left_side"),
	PNAME("left_corner"),
	PNAME("top_left_side"),
	PNAME("top_left_corner"),
	PNAME("top_side"),
	PNAME("top_corner"),
	PNAME("top_right_side"),
	PNAME("top_right_corner"),
};

TileSet::TileShape TileSet::get_tile_shape() const { return tile_shape; }

void TileSet::set_tile_layout(TileSet::TileLayout p_layout)
{
	tile_layout = p_layout;
	emit_changed();
}

TileSet::TileLayout TileSet::get_tile_layout() const { return tile_layout; }

void TileSet::set_tile_offset_axis(TileSet::TileOffsetAxis p_alignment)
{
	tile_offset_axis = p_alignment;

	for (KeyValue<int, Ref<TileSetSource>>& E_source : sources) {
		E_source.value->notify_tile_data_properties_should_change();
	}

	terrain_bits_meshes_dirty = true;
	tile_meshes_dirty = true;
	emit_changed();
}

TileSet::TileOffsetAxis TileSet::get_tile_offset_axis() const { return tile_offset_axis; }

void TileSet::set_tile_size(Size2i p_size)
{
	ERR_FAIL_COND(p_size.x < 1 || p_size.y < 1);
	tile_size = p_size;
	terrain_bits_meshes_dirty = true;
	tile_meshes_dirty = true;
	emit_changed();
}

Size2i TileSet::get_tile_size() const { return tile_size; }

int TileSet::get_next_source_id() const { return next_source_id; }

void TileSet::_update_terrains_cache()
{
	if (terrains_cache_dirty) {
		// Organizes tiles into structures.
		per_terrain_pattern_tiles.resize(terrain_sets.size());
		for (RBMap<TileSet::TerrainsPattern, RBSet<TileMapCell>>& tiles :
			per_terrain_pattern_tiles) {
			tiles.clear();
		}

		for (const KeyValue<int, Ref<TileSetSource>>& kv : sources) {
			Ref<TileSetSource> source = kv.value;
			if (source.is_valid() && source->get_source_kind() == TileSetSource::KIND_ATLAS) {
				for (int tile_index = 0; tile_index < source->get_tiles_count(); tile_index++) {
					Vector2i tile_id = source->get_tile_id(tile_index);
					for (int alternative_index = 0;
						 alternative_index < source->get_alternative_tiles_count(tile_id);
						 alternative_index++) {
						int alternative_id =
							source->get_alternative_tile_id(tile_id, alternative_index);

						// Executed for each tile_data.
						TileData* tile_data = source->get_tile_data(tile_id, alternative_id);
						int terrain_set = tile_data->get_terrain_set();
						if (terrain_set >= 0) {
							TileMapCell cell;
							cell._i16[0] = kv.key;
							cell.set_atlas_coords(tile_id);
							cell._i16[3] = alternative_id;

							TileSet::TerrainsPattern terrains_pattern =
								tile_data->get_terrains_pattern();

							// Main terrain.
							if (terrains_pattern.get_terrain() >= 0) {
								per_terrain_pattern_tiles[terrain_set][terrains_pattern].insert(
									cell);
							}

							// Terrain bits.
							for (int i = 0; i < TileSet::CELL_NEIGHBOR_MAX; i++) {
								CellNeighbor bit = CellNeighbor(i);
								if (is_valid_terrain_peering_bit(terrain_set, bit)) {
									int terrain = terrains_pattern.get_terrain_peering_bit(bit);
									if (terrain >= 0) {
										per_terrain_pattern_tiles[terrain_set][terrains_pattern]
											.insert(cell);
									}
								}
							}
						}
					}
				}
			}
		}

		// Add the empty cell in the possible patterns and cells.
		for (int i = 0; i < terrain_sets.size(); i++) {
			TileSet::TerrainsPattern empty_pattern(this, i);

			TileMapCell empty_cell;
			empty_cell._i16[0] = TileSet::INVALID_SOURCE;
			empty_cell.set_atlas_coords(TileSetSource::INVALID_ATLAS_COORDS);
			empty_cell._i16[3] = TileSetSource::INVALID_TILE_ALTERNATIVE;
			per_terrain_pattern_tiles[i][empty_pattern].insert(empty_cell);
		}
		terrains_cache_dirty = false;
	}
}

void TileSet::_compute_next_source_id()
{
	while (sources.has(next_source_id)) {
		next_source_id = (next_source_id + 1) % 1073741824; // 2 ** 30
	};
}

void TileSet::remove_source_ptr(TileSetSource* p_tile_set_source)
{
	for (const KeyValue<int, Ref<TileSetSource>>& kv : sources) {
		if (kv.value.ptr() == p_tile_set_source) {
			remove_source(kv.key);
			return;
		}
	}
	ERR_FAIL_MSG(
		vformat("Attempting to remove source from a tileset, but the tileset doesn't have it: %s",
			p_tile_set_source));
}

void TileSet::set_source_id(int p_source_id, int p_new_source_id)
{
	ERR_FAIL_COND(p_new_source_id < 0);
	ERR_FAIL_COND_MSG(!sources.has(p_source_id),
		vformat("Cannot change TileSet atlas source ID. No tileset atlas source with id %d.",
			p_source_id));
	if (p_source_id == p_new_source_id) {
		return;
	}

	ERR_FAIL_COND_MSG(sources.has(p_new_source_id),
		vformat("Cannot change TileSet atlas source ID. Another atlas source exists with id %d.",
			p_new_source_id));

	sources[p_new_source_id] = sources[p_source_id];
	sources.erase(p_source_id);

	source_ids.erase(p_source_id);
	source_ids.push_back(p_new_source_id);
	source_ids.sort();

	_compute_next_source_id();

	terrains_cache_dirty = true;
	emit_changed();
}

bool TileSet::has_source(int p_source_id) const { return sources.has(p_source_id); }

Ref<TileSetSource> TileSet::get_source(int p_source_id) const
{
	ERR_FAIL_COND_V_MSG(!sources.has(p_source_id), nullptr,
		vformat("No TileSet atlas source with id %d.", p_source_id));

	return sources[p_source_id];
}

int TileSet::get_source_count() const { return source_ids.size(); }

int TileSet::get_source_id(int p_index) const
{
	ERR_FAIL_INDEX_V(p_index, source_ids.size(), TileSet::INVALID_SOURCE);
	return source_ids[p_index];
}

void TileSet::set_uv_clipping(bool p_uv_clipping)
{
	if (uv_clipping == p_uv_clipping) {
		return;
	}
	uv_clipping = p_uv_clipping;
	emit_changed();
}

bool TileSet::is_uv_clipping() const { return uv_clipping; }

int TileSet::get_occlusion_layers_count() const { return occlusion_layers.size(); }

void TileSet::set_occlusion_layer_light_mask(int p_layer_index, int p_light_mask)
{
	ERR_FAIL_INDEX(p_layer_index, occlusion_layers.size());
	occlusion_layers.write[p_layer_index].first = p_light_mask;
	emit_changed();
}

int TileSet::get_occlusion_layer_light_mask(int p_layer_index) const
{
	ERR_FAIL_INDEX_V(p_layer_index, occlusion_layers.size(), 0);
	return occlusion_layers[p_layer_index].first;
}

void TileSet::set_occlusion_layer_sdf_collision(int p_layer_index, bool p_sdf_collision)
{
	ERR_FAIL_INDEX(p_layer_index, occlusion_layers.size());
	occlusion_layers.write[p_layer_index].second = p_sdf_collision;
	emit_changed();
}

bool TileSet::get_occlusion_layer_sdf_collision(int p_layer_index) const
{
	ERR_FAIL_INDEX_V(p_layer_index, occlusion_layers.size(), false);
	return occlusion_layers[p_layer_index].second;
}

#ifndef PHYSICS_2D_DISABLED
int TileSet::get_physics_layers_count() const { return 0; }
void TileSet::set_physics_layer_collision_layer(int p_layer_index, uint32_t) { ERR_FAIL_INDEX(p_layer_index, 0); }
uint32_t TileSet::get_physics_layer_collision_layer(int p_layer_index) const { ERR_FAIL_INDEX_V(p_layer_index, 0, 0); return 0; }
void TileSet::set_physics_layer_collision_mask(int p_layer_index, uint32_t) { ERR_FAIL_INDEX(p_layer_index, 0); }
uint32_t TileSet::get_physics_layer_collision_mask(int p_layer_index) const { ERR_FAIL_INDEX_V(p_layer_index, 0, 0); return 0; }
void TileSet::set_physics_layer_collision_priority(int p_layer_index, real_t) { ERR_FAIL_INDEX(p_layer_index, 0); }
real_t TileSet::get_physics_layer_collision_priority(int p_layer_index) const { ERR_FAIL_INDEX_V(p_layer_index, 0, 0); return 0; }
void TileSet::set_physics_layer_physics_material(int p_layer_index, Ref<PhysicsMaterial>) { ERR_FAIL_INDEX(p_layer_index, 0); }
Ref<PhysicsMaterial> TileSet::get_physics_layer_physics_material(int p_layer_index) const { ERR_FAIL_INDEX_V(p_layer_index, 0, Ref<PhysicsMaterial>()); return Ref<PhysicsMaterial>(); }
#endif // PHYSICS_2D_DISABLED

int TileSet::get_terrain_sets_count() const { return terrain_sets.size(); }

TileSet::TerrainMode TileSet::get_terrain_set_mode(int p_terrain_set) const
{
	ERR_FAIL_INDEX_V(
		p_terrain_set, terrain_sets.size(), TileSet::TERRAIN_MODE_MATCH_CORNERS_AND_SIDES);
	return terrain_sets[p_terrain_set].first;
}

int TileSet::get_terrains_count(int p_terrain_set) const
{
	ERR_FAIL_INDEX_V(p_terrain_set, terrain_sets.size(), -1);
	return terrain_sets[p_terrain_set].second.size();
}

void TileSet::set_terrain_name(int p_terrain_set, int p_terrain_index, String p_name)
{
	ERR_FAIL_INDEX(p_terrain_set, terrain_sets.size());
	ERR_FAIL_INDEX(p_terrain_index, terrain_sets[p_terrain_set].second.size());
	terrain_sets.write[p_terrain_set].second.write[p_terrain_index].first = p_name;
	emit_changed();
}

String TileSet::get_terrain_name(int p_terrain_set, int p_terrain_index) const
{
	ERR_FAIL_INDEX_V(p_terrain_set, terrain_sets.size(), String());
	ERR_FAIL_INDEX_V(p_terrain_index, terrain_sets[p_terrain_set].second.size(), String());
	return terrain_sets[p_terrain_set].second[p_terrain_index].first;
}

void TileSet::set_terrain_color(int p_terrain_set, int p_terrain_index, Color p_color)
{
	ERR_FAIL_INDEX(p_terrain_set, terrain_sets.size());
	ERR_FAIL_INDEX(p_terrain_index, terrain_sets[p_terrain_set].second.size());
	if (p_color.a != 1.0) {
		WARN_PRINT("Terrain color should have alpha == 1.0");
		p_color.a = 1.0;
	}
	terrain_sets.write[p_terrain_set].second.write[p_terrain_index].second = p_color;
	emit_changed();
}

Color TileSet::get_terrain_color(int p_terrain_set, int p_terrain_index) const
{
	ERR_FAIL_INDEX_V(p_terrain_set, terrain_sets.size(), Color());
	ERR_FAIL_INDEX_V(p_terrain_index, terrain_sets[p_terrain_set].second.size(), Color());
	return terrain_sets[p_terrain_set].second[p_terrain_index].second;
}

bool TileSet::is_valid_terrain_peering_bit_for_mode(
	TileSet::TerrainMode p_terrain_mode, TileSet::CellNeighbor p_peering_bit) const
{
	if (tile_shape == TileSet::TILE_SHAPE_SQUARE) {
		if (p_terrain_mode == TileSet::TERRAIN_MODE_MATCH_CORNERS_AND_SIDES ||
			p_terrain_mode == TileSet::TERRAIN_MODE_MATCH_SIDES) {
			if (p_peering_bit == TileSet::CELL_NEIGHBOR_RIGHT_SIDE ||
				p_peering_bit == TileSet::CELL_NEIGHBOR_BOTTOM_SIDE ||
				p_peering_bit == TileSet::CELL_NEIGHBOR_LEFT_SIDE ||
				p_peering_bit == TileSet::CELL_NEIGHBOR_TOP_SIDE) {
				return true;
			}
		}
		if (p_terrain_mode == TileSet::TERRAIN_MODE_MATCH_CORNERS_AND_SIDES ||
			p_terrain_mode == TileSet::TERRAIN_MODE_MATCH_CORNERS) {
			if (p_peering_bit == TileSet::CELL_NEIGHBOR_BOTTOM_RIGHT_CORNER ||
				p_peering_bit == TileSet::CELL_NEIGHBOR_BOTTOM_LEFT_CORNER ||
				p_peering_bit == TileSet::CELL_NEIGHBOR_TOP_LEFT_CORNER ||
				p_peering_bit == TileSet::CELL_NEIGHBOR_TOP_RIGHT_CORNER) {
				return true;
			}
		}
	}
	else if (tile_shape == TileSet::TILE_SHAPE_ISOMETRIC) {
		if (p_terrain_mode == TileSet::TERRAIN_MODE_MATCH_CORNERS_AND_SIDES ||
			p_terrain_mode == TileSet::TERRAIN_MODE_MATCH_SIDES) {
			if (p_peering_bit == TileSet::CELL_NEIGHBOR_BOTTOM_RIGHT_SIDE ||
				p_peering_bit == TileSet::CELL_NEIGHBOR_BOTTOM_LEFT_SIDE ||
				p_peering_bit == TileSet::CELL_NEIGHBOR_TOP_LEFT_SIDE ||
				p_peering_bit == TileSet::CELL_NEIGHBOR_TOP_RIGHT_SIDE) {
				return true;
			}
		}
		if (p_terrain_mode == TileSet::TERRAIN_MODE_MATCH_CORNERS_AND_SIDES ||
			p_terrain_mode == TileSet::TERRAIN_MODE_MATCH_CORNERS) {
			if (p_peering_bit == TileSet::CELL_NEIGHBOR_RIGHT_CORNER ||
				p_peering_bit == TileSet::CELL_NEIGHBOR_BOTTOM_CORNER ||
				p_peering_bit == TileSet::CELL_NEIGHBOR_LEFT_CORNER ||
				p_peering_bit == TileSet::CELL_NEIGHBOR_TOP_CORNER) {
				return true;
			}
		}
	}
	else {
		if (get_tile_offset_axis() == TileSet::TILE_OFFSET_AXIS_HORIZONTAL) {
			if (p_terrain_mode == TileSet::TERRAIN_MODE_MATCH_CORNERS_AND_SIDES ||
				p_terrain_mode == TileSet::TERRAIN_MODE_MATCH_SIDES) {
				if (p_peering_bit == TileSet::CELL_NEIGHBOR_RIGHT_SIDE ||
					p_peering_bit == TileSet::CELL_NEIGHBOR_BOTTOM_RIGHT_SIDE ||
					p_peering_bit == TileSet::CELL_NEIGHBOR_BOTTOM_LEFT_SIDE ||
					p_peering_bit == TileSet::CELL_NEIGHBOR_LEFT_SIDE ||
					p_peering_bit == TileSet::CELL_NEIGHBOR_TOP_LEFT_SIDE ||
					p_peering_bit == TileSet::CELL_NEIGHBOR_TOP_RIGHT_SIDE) {
					return true;
				}
			}
			if (p_terrain_mode == TileSet::TERRAIN_MODE_MATCH_CORNERS_AND_SIDES ||
				p_terrain_mode == TileSet::TERRAIN_MODE_MATCH_CORNERS) {
				if (p_peering_bit == TileSet::CELL_NEIGHBOR_BOTTOM_RIGHT_CORNER ||
					p_peering_bit == TileSet::CELL_NEIGHBOR_BOTTOM_CORNER ||
					p_peering_bit == TileSet::CELL_NEIGHBOR_BOTTOM_LEFT_CORNER ||
					p_peering_bit == TileSet::CELL_NEIGHBOR_TOP_LEFT_CORNER ||
					p_peering_bit == TileSet::CELL_NEIGHBOR_TOP_CORNER ||
					p_peering_bit == TileSet::CELL_NEIGHBOR_TOP_RIGHT_CORNER) {
					return true;
				}
			}
		}
		else {
			if (p_terrain_mode == TileSet::TERRAIN_MODE_MATCH_CORNERS_AND_SIDES ||
				p_terrain_mode == TileSet::TERRAIN_MODE_MATCH_SIDES) {
				if (p_peering_bit == TileSet::CELL_NEIGHBOR_BOTTOM_RIGHT_SIDE ||
					p_peering_bit == TileSet::CELL_NEIGHBOR_BOTTOM_SIDE ||
					p_peering_bit == TileSet::CELL_NEIGHBOR_BOTTOM_LEFT_SIDE ||
					p_peering_bit == TileSet::CELL_NEIGHBOR_TOP_LEFT_SIDE ||
					p_peering_bit == TileSet::CELL_NEIGHBOR_TOP_SIDE ||
					p_peering_bit == TileSet::CELL_NEIGHBOR_TOP_RIGHT_SIDE) {
					return true;
				}
			}
			if (p_terrain_mode == TileSet::TERRAIN_MODE_MATCH_CORNERS_AND_SIDES ||
				p_terrain_mode == TileSet::TERRAIN_MODE_MATCH_CORNERS) {
				if (p_peering_bit == TileSet::CELL_NEIGHBOR_RIGHT_CORNER ||
					p_peering_bit == TileSet::CELL_NEIGHBOR_BOTTOM_RIGHT_CORNER ||
					p_peering_bit == TileSet::CELL_NEIGHBOR_BOTTOM_LEFT_CORNER ||
					p_peering_bit == TileSet::CELL_NEIGHBOR_LEFT_CORNER ||
					p_peering_bit == TileSet::CELL_NEIGHBOR_TOP_LEFT_CORNER ||
					p_peering_bit == TileSet::CELL_NEIGHBOR_TOP_RIGHT_CORNER) {
					return true;
				}
			}
		}
	}
	return false;
}

bool TileSet::is_valid_terrain_peering_bit(
	int p_terrain_set, TileSet::CellNeighbor p_peering_bit) const
{
	if (p_terrain_set < 0 || p_terrain_set >= get_terrain_sets_count()) {
		return false;
	}

	TileSet::TerrainMode terrain_mode = get_terrain_set_mode(p_terrain_set);
	return is_valid_terrain_peering_bit_for_mode(terrain_mode, p_peering_bit);
}

#ifndef NAVIGATION_2D_DISABLED
int TileSet::get_navigation_layers_count() const { return navigation_layers.size(); }

void TileSet::set_navigation_layer_layers(int p_layer_index, uint32_t p_layers)
{
	ERR_FAIL_INDEX(p_layer_index, navigation_layers.size());
	navigation_layers.write[p_layer_index] = p_layers;
	emit_changed();
}

uint32_t TileSet::get_navigation_layer_layers(int p_layer_index) const
{
	ERR_FAIL_INDEX_V(p_layer_index, navigation_layers.size(), 0);
	return navigation_layers[p_layer_index];
}

void TileSet::set_navigation_layer_layer_value(int p_layer_index, int p_layer_number, bool p_value)
{
	ERR_FAIL_COND_MSG(
		p_layer_number < 1, "Navigation layer number must be between 1 and 32 inclusive.");
	ERR_FAIL_COND_MSG(
		p_layer_number > 32, "Navigation layer number must be between 1 and 32 inclusive.");

	uint32_t _navigation_layers = get_navigation_layer_layers(p_layer_index);

	if (p_value) {
		_navigation_layers |= 1 << (p_layer_number - 1);
	}
	else {
		_navigation_layers &= ~(1 << (p_layer_number - 1));
	}

	set_navigation_layer_layers(p_layer_index, _navigation_layers);
}

bool TileSet::get_navigation_layer_layer_value(int p_layer_index, int p_layer_number) const
{
	ERR_FAIL_COND_V_MSG(
		p_layer_number < 1, false, "Navigation layer number must be between 1 and 32 inclusive.");
	ERR_FAIL_COND_V_MSG(
		p_layer_number > 32, false, "Navigation layer number must be between 1 and 32 inclusive.");

	return get_navigation_layer_layers(p_layer_index) & (1 << (p_layer_number - 1));
}
#endif // NAVIGATION_2D_DISABLED

int TileSet::get_custom_data_layer_by_name(String p_value) const
{
	if (custom_data_layers_by_name.has(p_value)) {
		return custom_data_layers_by_name[p_value];
	}
	else {
		return -1;
	}
}

bool TileSet::has_custom_data_layer_by_name(const String& p_value) const
{
	return custom_data_layers_by_name.has(p_value);
}

void TileSet::set_source_level_tile_proxy(int p_source_from, int p_source_to)
{
	ERR_FAIL_COND(
		p_source_from == TileSet::INVALID_SOURCE || p_source_to == TileSet::INVALID_SOURCE);

	source_level_proxies[p_source_from] = p_source_to;

	emit_changed();
}

int TileSet::get_source_level_tile_proxy(int p_source_from)
{
	ERR_FAIL_COND_V(!source_level_proxies.has(p_source_from), TileSet::INVALID_SOURCE);

	return source_level_proxies[p_source_from];
}

bool TileSet::has_source_level_tile_proxy(int p_source_from)
{
	return source_level_proxies.has(p_source_from);
}

void TileSet::remove_source_level_tile_proxy(int p_source_from)
{
	ERR_FAIL_COND(!source_level_proxies.has(p_source_from));

	source_level_proxies.erase(p_source_from);

	emit_changed();
}

int TileSet::add_pattern(Ref<TileMapPattern> p_pattern, int p_index)
{
	ERR_FAIL_COND_V(p_pattern.is_null(), -1);
	ERR_FAIL_COND_V_MSG(p_pattern->is_empty(), -1, "Cannot add an empty pattern to the TileSet.");
	for (const Ref<TileMapPattern>& pattern : patterns) {
		ERR_FAIL_COND_V_MSG(pattern == p_pattern, -1, "TileSet has already this pattern.");
	}
	ERR_FAIL_COND_V(p_index > (int)patterns.size(), -1);
	if (p_index < 0) {
		p_index = patterns.size();
	}
	patterns.insert(p_index, p_pattern);
	emit_changed();
	return p_index;
}

Ref<TileMapPattern> TileSet::get_pattern(int p_index)
{
	ERR_FAIL_INDEX_V(p_index, (int)patterns.size(), Ref<TileMapPattern>());
	return patterns[p_index];
}

void TileSet::remove_pattern(int p_index)
{
	ERR_FAIL_INDEX(p_index, (int)patterns.size());
	patterns.remove_at(p_index);
	emit_changed();
}

int TileSet::get_patterns_count() { return patterns.size(); }

RBSet<TileSet::TerrainsPattern> TileSet::get_terrains_pattern_set(int p_terrain_set)
{
	ERR_FAIL_INDEX_V(p_terrain_set, terrain_sets.size(), RBSet<TileSet::TerrainsPattern>());
	_update_terrains_cache();

	RBSet<TileSet::TerrainsPattern> output;
	for (KeyValue<TileSet::TerrainsPattern, RBSet<TileMapCell>> kv :
		per_terrain_pattern_tiles[p_terrain_set]) {
		output.insert(kv.key);
	}
	return output;
}

RBSet<TileMapCell> TileSet::get_tiles_for_terrains_pattern(
	int p_terrain_set, TerrainsPattern p_terrain_tile_pattern)
{
	ERR_FAIL_INDEX_V(p_terrain_set, terrain_sets.size(), RBSet<TileMapCell>());
	_update_terrains_cache();
	return RBSet<TileMapCell>(per_terrain_pattern_tiles[p_terrain_set][p_terrain_tile_pattern]);
}

TileMapCell TileSet::get_random_tile_from_terrains_pattern(
	int p_terrain_set, TileSet::TerrainsPattern p_terrain_tile_pattern)
{
	ERR_FAIL_INDEX_V(p_terrain_set, terrain_sets.size(), TileMapCell());
	_update_terrains_cache();

	// Count the sum of probabilities.
	double sum = 0.0;
	RBSet<TileMapCell> set(per_terrain_pattern_tiles[p_terrain_set][p_terrain_tile_pattern]);
	for (const TileMapCell& E : set) {
		if (E._i16[0] >= 0) {
			Ref<TileSetSource> source = sources[E._i16[0]];
			if (source.is_valid() && source->get_source_kind() == TileSetSource::KIND_ATLAS) {
				TileData* tile_data =
					source->get_tile_data(E.get_atlas_coords(), E._i16[3]);
				sum += tile_data->get_probability();
			}
			else {
				sum += 1.0;
			}
		}
		else {
			sum += 1.0;
		}
	}

	// Generate a random number.
	double count = 0.0;
	double picked = Math::random(0.0, sum);

	// Pick the tile.
	for (const TileMapCell& E : set) {
		if (E._i16[0] >= 0) {
			Ref<TileSetSource> source = sources[E._i16[0]];
			if (source.is_valid() && source->get_source_kind() == TileSetSource::KIND_ATLAS) {
				TileData* tile_data =
					source->get_tile_data(E.get_atlas_coords(), E._i16[3]);
				count += tile_data->get_probability();
			}
			else {
				count += 1.0;
			}
		}
		else {
			count += 1.0;
		}

		if (count >= picked) {
			return E;
		}
	}

	ERR_FAIL_V(TileMapCell());
}

Vector<Vector2> TileSet::get_tile_shape_polygon() const
{
	Vector<Vector2> points;
	if (tile_shape == TileSet::TILE_SHAPE_SQUARE) {
		points.push_back(Vector2(-0.5, -0.5));
		points.push_back(Vector2(0.5, -0.5));
		points.push_back(Vector2(0.5, 0.5));
		points.push_back(Vector2(-0.5, 0.5));
	}
	else if (tile_shape == TileSet::TILE_SHAPE_ISOMETRIC) {
		points.push_back(Vector2(0.0, -0.5));
		points.push_back(Vector2(-0.5, 0.0));
		points.push_back(Vector2(0.0, 0.5));
		points.push_back(Vector2(0.5, 0.0));
	}
	else {
		float overlap = 0.0;
		switch (tile_shape) {
		case TileSet::TILE_SHAPE_HEXAGON:
			overlap = 0.25;
			break;
		case TileSet::TILE_SHAPE_HALF_OFFSET_SQUARE:
			overlap = 0.0;
			break;
		default:
			break;
		}

		points.push_back(Vector2(0.0, -0.5));
		points.push_back(Vector2(-0.5, overlap - 0.5));
		points.push_back(Vector2(-0.5, 0.5 - overlap));
		points.push_back(Vector2(0.0, 0.5));
		points.push_back(Vector2(0.5, 0.5 - overlap));
		points.push_back(Vector2(0.5, overlap - 0.5));

		if (get_tile_offset_axis() == TileSet::TILE_OFFSET_AXIS_VERTICAL) {
			for (int i = 0; i < points.size(); i++) {
				points.write[i] = Vector2(points[i].y, points[i].x);
			}
		}
	}
	return points;
}

Vector2 TileSet::map_to_local(const Vector2i& p_pos) const
{
	// SHOULD RETURN THE CENTER OF THE CELL.
	Vector2 ret = p_pos;

	if (tile_shape == TileSet::TILE_SHAPE_HALF_OFFSET_SQUARE ||
		tile_shape == TileSet::TILE_SHAPE_HEXAGON || tile_shape == TileSet::TILE_SHAPE_ISOMETRIC) {
		// Technically, those 3 shapes are equivalent, as they are basically half-offset, but with
		// different levels or overlap. square = no overlap, hexagon = 0.25 overlap, isometric = 0.5
		// overlap.
		if (tile_offset_axis == TileSet::TILE_OFFSET_AXIS_HORIZONTAL) {
			switch (tile_layout) {
			case TileSet::TILE_LAYOUT_STACKED:
				ret = Vector2(ret.x + (Math::posmod(ret.y, 2) == 0 ? 0.0 : 0.5), ret.y);
				break;
			case TileSet::TILE_LAYOUT_STACKED_OFFSET:
				ret = Vector2(ret.x + (Math::posmod(ret.y, 2) == 1 ? 0.0 : 0.5), ret.y);
				break;
			case TileSet::TILE_LAYOUT_STAIRS_RIGHT:
				ret = Vector2(ret.x + ret.y / 2, ret.y);
				break;
			case TileSet::TILE_LAYOUT_STAIRS_DOWN:
				ret = Vector2(ret.x / 2, ret.y * 2 + ret.x);
				break;
			case TileSet::TILE_LAYOUT_DIAMOND_RIGHT:
				ret = Vector2((ret.x + ret.y) / 2, ret.y - ret.x);
				break;
			case TileSet::TILE_LAYOUT_DIAMOND_DOWN:
				ret = Vector2((ret.x - ret.y) / 2, ret.y + ret.x);
				break;
			}
		}
		else { // TILE_OFFSET_AXIS_VERTICAL.
			switch (tile_layout) {
			case TileSet::TILE_LAYOUT_STACKED:
				ret = Vector2(ret.x, ret.y + (Math::posmod(ret.x, 2) == 0 ? 0.0 : 0.5));
				break;
			case TileSet::TILE_LAYOUT_STACKED_OFFSET:
				ret = Vector2(ret.x, ret.y + (Math::posmod(ret.x, 2) == 1 ? 0.0 : 0.5));
				break;
			case TileSet::TILE_LAYOUT_STAIRS_RIGHT:
				ret = Vector2(ret.x * 2 + ret.y, ret.y / 2);
				break;
			case TileSet::TILE_LAYOUT_STAIRS_DOWN:
				ret = Vector2(ret.x, ret.y + ret.x / 2);
				break;
			case TileSet::TILE_LAYOUT_DIAMOND_RIGHT:
				ret = Vector2(ret.x + ret.y, (ret.y - ret.x) / 2);
				break;
			case TileSet::TILE_LAYOUT_DIAMOND_DOWN:
				ret = Vector2(ret.x - ret.y, (ret.y + ret.x) / 2);
				break;
			}
		}
	}

	// Multiply by the overlapping ratio.
	double overlapping_ratio = 1.0;
	if (tile_offset_axis == TileSet::TILE_OFFSET_AXIS_HORIZONTAL) {
		if (tile_shape == TileSet::TILE_SHAPE_ISOMETRIC) {
			overlapping_ratio = 0.5;
		}
		else if (tile_shape == TileSet::TILE_SHAPE_HEXAGON) {
			overlapping_ratio = 0.75;
		}
		ret.y *= overlapping_ratio;
	}
	else { // TILE_OFFSET_AXIS_VERTICAL.
		if (tile_shape == TileSet::TILE_SHAPE_ISOMETRIC) {
			overlapping_ratio = 0.5;
		}
		else if (tile_shape == TileSet::TILE_SHAPE_HEXAGON) {
			overlapping_ratio = 0.75;
		}
		ret.x *= overlapping_ratio;
	}

	return (ret + Vector2(0.5, 0.5)) * tile_size;
}

Vector2i TileSet::local_to_map(const Vector2& p_local_position) const
{
	Vector2 ret = p_local_position;
	ret /= tile_size;

	// Divide by the overlapping ratio.
	double overlapping_ratio = 1.0;
	if (tile_offset_axis == TileSet::TILE_OFFSET_AXIS_HORIZONTAL) {
		if (tile_shape == TileSet::TILE_SHAPE_ISOMETRIC) {
			overlapping_ratio = 0.5;
		}
		else if (tile_shape == TileSet::TILE_SHAPE_HEXAGON) {
			overlapping_ratio = 0.75;
		}
		ret.y /= overlapping_ratio;
	}
	else { // TILE_OFFSET_AXIS_VERTICAL.
		if (tile_shape == TileSet::TILE_SHAPE_ISOMETRIC) {
			overlapping_ratio = 0.5;
		}
		else if (tile_shape == TileSet::TILE_SHAPE_HEXAGON) {
			overlapping_ratio = 0.75;
		}
		ret.x /= overlapping_ratio;
	}

	// For each half-offset shape, we check if we are in the corner of the tile, and thus should
	// correct the local position accordingly.
	if (tile_shape == TileSet::TILE_SHAPE_HALF_OFFSET_SQUARE ||
		tile_shape == TileSet::TILE_SHAPE_HEXAGON || tile_shape == TileSet::TILE_SHAPE_ISOMETRIC) {
		// Technically, those 3 shapes are equivalent, as they are basically half-offset, but with
		// different levels or overlap. square = no overlap, hexagon = 0.25 overlap, isometric = 0.5
		// overlap.
		if (tile_offset_axis == TileSet::TILE_OFFSET_AXIS_HORIZONTAL) {
			// Smart floor of the position
			Vector2 raw_pos = ret;
			if (Math::posmod(Math::floor(ret.y), 2) ^
				(tile_layout == TileSet::TILE_LAYOUT_STACKED_OFFSET)) {
				ret = Vector2(Math::floor(ret.x + 0.5) - 0.5, Math::floor(ret.y));
			}
			else {
				ret = ret.floor();
			}

			// Compute the tile offset, and if we might the output for a neighbor top tile.
			Vector2 in_tile_pos = raw_pos - ret;
			bool in_top_left_triangle = (in_tile_pos - Vector2(0.5, 0.0))
											.cross(Vector2(-0.5, 1.0 / overlapping_ratio - 1)) <= 0;
			bool in_top_right_triangle =
				(in_tile_pos - Vector2(0.5, 0.0)).cross(Vector2(0.5, 1.0 / overlapping_ratio - 1)) >
				0;

			switch (tile_layout) {
			case TileSet::TILE_LAYOUT_STACKED:
				ret = ret.floor();
				if (in_top_left_triangle) {
					ret += Vector2i(Math::posmod(Math::floor(ret.y), 2) ? 0 : -1, -1);
				}
				else if (in_top_right_triangle) {
					ret += Vector2i(Math::posmod(Math::floor(ret.y), 2) ? 1 : 0, -1);
				}
				break;
			case TileSet::TILE_LAYOUT_STACKED_OFFSET:
				ret = ret.floor();
				if (in_top_left_triangle) {
					ret += Vector2i(Math::posmod(Math::floor(ret.y), 2) ? -1 : 0, -1);
				}
				else if (in_top_right_triangle) {
					ret += Vector2i(Math::posmod(Math::floor(ret.y), 2) ? 0 : 1, -1);
				}
				break;
			case TileSet::TILE_LAYOUT_STAIRS_RIGHT:
				ret = Vector2(ret.x - ret.y / 2, ret.y).floor();
				if (in_top_left_triangle) {
					ret += Vector2i(0, -1);
				}
				else if (in_top_right_triangle) {
					ret += Vector2i(1, -1);
				}
				break;
			case TileSet::TILE_LAYOUT_STAIRS_DOWN:
				ret = Vector2(ret.x * 2, ret.y / 2 - ret.x).floor();
				if (in_top_left_triangle) {
					ret += Vector2i(-1, 0);
				}
				else if (in_top_right_triangle) {
					ret += Vector2i(1, -1);
				}
				break;
			case TileSet::TILE_LAYOUT_DIAMOND_RIGHT:
				ret = Vector2(ret.x - ret.y / 2, ret.y / 2 + ret.x).floor();
				if (in_top_left_triangle) {
					ret += Vector2i(0, -1);
				}
				else if (in_top_right_triangle) {
					ret += Vector2i(1, 0);
				}
				break;
			case TileSet::TILE_LAYOUT_DIAMOND_DOWN:
				ret = Vector2(ret.x + ret.y / 2, ret.y / 2 - ret.x).floor();
				if (in_top_left_triangle) {
					ret += Vector2i(-1, 0);
				}
				else if (in_top_right_triangle) {
					ret += Vector2i(0, -1);
				}
				break;
			}
		}
		else { // TILE_OFFSET_AXIS_VERTICAL.
			// Smart floor of the position.
			Vector2 raw_pos = ret;
			if (Math::posmod(Math::floor(ret.x), 2) ^
				(tile_layout == TileSet::TILE_LAYOUT_STACKED_OFFSET)) {
				ret = Vector2(Math::floor(ret.x), Math::floor(ret.y + 0.5) - 0.5);
			}
			else {
				ret = ret.floor();
			}

			// Compute the tile offset, and if we might the output for a neighbor top tile.
			Vector2 in_tile_pos = raw_pos - ret;
			bool in_top_left_triangle = (in_tile_pos - Vector2(0.0, 0.5))
											.cross(Vector2(1.0 / overlapping_ratio - 1, -0.5)) > 0;
			bool in_bottom_left_triangle =
				(in_tile_pos - Vector2(0.0, 0.5))
					.cross(Vector2(1.0 / overlapping_ratio - 1, 0.5)) <= 0;

			switch (tile_layout) {
			case TileSet::TILE_LAYOUT_STACKED:
				ret = ret.floor();
				if (in_top_left_triangle) {
					ret += Vector2i(-1, Math::posmod(Math::floor(ret.x), 2) ? 0 : -1);
				}
				else if (in_bottom_left_triangle) {
					ret += Vector2i(-1, Math::posmod(Math::floor(ret.x), 2) ? 1 : 0);
				}
				break;
			case TileSet::TILE_LAYOUT_STACKED_OFFSET:
				ret = ret.floor();
				if (in_top_left_triangle) {
					ret += Vector2i(-1, Math::posmod(Math::floor(ret.x), 2) ? -1 : 0);
				}
				else if (in_bottom_left_triangle) {
					ret += Vector2i(-1, Math::posmod(Math::floor(ret.x), 2) ? 0 : 1);
				}
				break;
			case TileSet::TILE_LAYOUT_STAIRS_RIGHT:
				ret = Vector2(ret.x / 2 - ret.y, ret.y * 2).floor();
				if (in_top_left_triangle) {
					ret += Vector2i(0, -1);
				}
				else if (in_bottom_left_triangle) {
					ret += Vector2i(-1, 1);
				}
				break;
			case TileSet::TILE_LAYOUT_STAIRS_DOWN:
				ret = Vector2(ret.x, ret.y - ret.x / 2).floor();
				if (in_top_left_triangle) {
					ret += Vector2i(-1, 0);
				}
				else if (in_bottom_left_triangle) {
					ret += Vector2i(-1, 1);
				}
				break;
			case TileSet::TILE_LAYOUT_DIAMOND_RIGHT:
				ret = Vector2(ret.x / 2 - ret.y, ret.y + ret.x / 2).floor();
				if (in_top_left_triangle) {
					ret += Vector2i(0, -1);
				}
				else if (in_bottom_left_triangle) {
					ret += Vector2i(-1, 0);
				}
				break;
			case TileSet::TILE_LAYOUT_DIAMOND_DOWN:
				ret = Vector2(ret.x / 2 + ret.y, ret.y - ret.x / 2).floor();
				if (in_top_left_triangle) {
					ret += Vector2i(-1, 0);
				}
				else if (in_bottom_left_triangle) {
					ret += Vector2i(0, 1);
				}
				break;
			}
		}
	}
	else {
		ret = (ret + Vector2(0.00005, 0.00005)).floor();
	}
	return Vector2i(ret);
}

bool TileSet::is_existing_neighbor(TileSet::CellNeighbor p_cell_neighbor) const
{
	if (tile_shape == TileSet::TILE_SHAPE_SQUARE) {
		return p_cell_neighbor == TileSet::CELL_NEIGHBOR_RIGHT_SIDE ||
			   p_cell_neighbor == TileSet::CELL_NEIGHBOR_BOTTOM_RIGHT_CORNER ||
			   p_cell_neighbor == TileSet::CELL_NEIGHBOR_BOTTOM_SIDE ||
			   p_cell_neighbor == TileSet::CELL_NEIGHBOR_BOTTOM_LEFT_CORNER ||
			   p_cell_neighbor == TileSet::CELL_NEIGHBOR_LEFT_SIDE ||
			   p_cell_neighbor == TileSet::CELL_NEIGHBOR_TOP_LEFT_CORNER ||
			   p_cell_neighbor == TileSet::CELL_NEIGHBOR_TOP_SIDE ||
			   p_cell_neighbor == TileSet::CELL_NEIGHBOR_TOP_RIGHT_CORNER;

	}
	else if (tile_shape == TileSet::TILE_SHAPE_ISOMETRIC) {
		return p_cell_neighbor == TileSet::CELL_NEIGHBOR_RIGHT_CORNER ||
			   p_cell_neighbor == TileSet::CELL_NEIGHBOR_BOTTOM_RIGHT_SIDE ||
			   p_cell_neighbor == TileSet::CELL_NEIGHBOR_BOTTOM_CORNER ||
			   p_cell_neighbor == TileSet::CELL_NEIGHBOR_BOTTOM_LEFT_SIDE ||
			   p_cell_neighbor == TileSet::CELL_NEIGHBOR_LEFT_CORNER ||
			   p_cell_neighbor == TileSet::CELL_NEIGHBOR_TOP_LEFT_SIDE ||
			   p_cell_neighbor == TileSet::CELL_NEIGHBOR_TOP_CORNER ||
			   p_cell_neighbor == TileSet::CELL_NEIGHBOR_TOP_RIGHT_SIDE;
	}
	else {
		if (tile_offset_axis == TileSet::TILE_OFFSET_AXIS_HORIZONTAL) {
			return p_cell_neighbor == TileSet::CELL_NEIGHBOR_RIGHT_SIDE ||
				   p_cell_neighbor == TileSet::CELL_NEIGHBOR_BOTTOM_RIGHT_SIDE ||
				   p_cell_neighbor == TileSet::CELL_NEIGHBOR_BOTTOM_LEFT_SIDE ||
				   p_cell_neighbor == TileSet::CELL_NEIGHBOR_LEFT_SIDE ||
				   p_cell_neighbor == TileSet::CELL_NEIGHBOR_TOP_LEFT_SIDE ||
				   p_cell_neighbor == TileSet::CELL_NEIGHBOR_TOP_RIGHT_SIDE;
		}
		else {
			return p_cell_neighbor == TileSet::CELL_NEIGHBOR_BOTTOM_RIGHT_SIDE ||
				   p_cell_neighbor == TileSet::CELL_NEIGHBOR_BOTTOM_SIDE ||
				   p_cell_neighbor == TileSet::CELL_NEIGHBOR_BOTTOM_LEFT_SIDE ||
				   p_cell_neighbor == TileSet::CELL_NEIGHBOR_TOP_LEFT_SIDE ||
				   p_cell_neighbor == TileSet::CELL_NEIGHBOR_TOP_SIDE ||
				   p_cell_neighbor == TileSet::CELL_NEIGHBOR_TOP_RIGHT_SIDE;
		}
	}
}

Vector2i TileSet::get_neighbor_cell(
	const Vector2i& p_coords, TileSet::CellNeighbor p_cell_neighbor) const
{
	if (tile_shape == TileSet::TILE_SHAPE_SQUARE) {
		switch (p_cell_neighbor) {
		case TileSet::CELL_NEIGHBOR_RIGHT_SIDE:
			return p_coords + Vector2i(1, 0);
		case TileSet::CELL_NEIGHBOR_BOTTOM_RIGHT_CORNER:
			return p_coords + Vector2i(1, 1);
		case TileSet::CELL_NEIGHBOR_BOTTOM_SIDE:
			return p_coords + Vector2i(0, 1);
		case TileSet::CELL_NEIGHBOR_BOTTOM_LEFT_CORNER:
			return p_coords + Vector2i(-1, 1);
		case TileSet::CELL_NEIGHBOR_LEFT_SIDE:
			return p_coords + Vector2i(-1, 0);
		case TileSet::CELL_NEIGHBOR_TOP_LEFT_CORNER:
			return p_coords + Vector2i(-1, -1);
		case TileSet::CELL_NEIGHBOR_TOP_SIDE:
			return p_coords + Vector2i(0, -1);
		case TileSet::CELL_NEIGHBOR_TOP_RIGHT_CORNER:
			return p_coords + Vector2i(1, -1);
		default:
			ERR_FAIL_V(p_coords);
		}
	}
	else { // Half-offset shapes (square and hexagon).
		switch (tile_layout) {
		case TileSet::TILE_LAYOUT_STACKED: {
			if (tile_offset_axis == TileSet::TILE_OFFSET_AXIS_HORIZONTAL) {
				bool is_offset = p_coords.y % 2;
				if ((tile_shape == TileSet::TILE_SHAPE_ISOMETRIC &&
						p_cell_neighbor == TileSet::CELL_NEIGHBOR_RIGHT_CORNER) ||
					(tile_shape != TileSet::TILE_SHAPE_ISOMETRIC &&
						p_cell_neighbor == TileSet::CELL_NEIGHBOR_RIGHT_SIDE)) {
					return p_coords + Vector2i(1, 0);
				}
				else if (p_cell_neighbor == TileSet::CELL_NEIGHBOR_BOTTOM_RIGHT_SIDE) {
					return p_coords + Vector2i(is_offset ? 1 : 0, 1);
				}
				else if (tile_shape == TileSet::TILE_SHAPE_ISOMETRIC &&
						   p_cell_neighbor == TileSet::CELL_NEIGHBOR_BOTTOM_CORNER) {
					return p_coords + Vector2i(0, 2);
				}
				else if (p_cell_neighbor == TileSet::CELL_NEIGHBOR_BOTTOM_LEFT_SIDE) {
					return p_coords + Vector2i(is_offset ? 0 : -1, 1);
				}
				else if ((tile_shape == TileSet::TILE_SHAPE_ISOMETRIC &&
							   p_cell_neighbor == TileSet::CELL_NEIGHBOR_LEFT_CORNER) ||
						   (tile_shape != TileSet::TILE_SHAPE_ISOMETRIC &&
							   p_cell_neighbor == TileSet::CELL_NEIGHBOR_LEFT_SIDE)) {
					return p_coords + Vector2i(-1, 0);
				}
				else if (p_cell_neighbor == TileSet::CELL_NEIGHBOR_TOP_LEFT_SIDE) {
					return p_coords + Vector2i(is_offset ? 0 : -1, -1);
				}
				else if (tile_shape == TileSet::TILE_SHAPE_ISOMETRIC &&
						   p_cell_neighbor == TileSet::CELL_NEIGHBOR_TOP_CORNER) {
					return p_coords + Vector2i(0, -2);
				}
				else if (p_cell_neighbor == TileSet::CELL_NEIGHBOR_TOP_RIGHT_SIDE) {
					return p_coords + Vector2i(is_offset ? 1 : 0, -1);
				}
				else {
					ERR_FAIL_V(p_coords);
				}
			}
			else {
				bool is_offset = p_coords.x % 2;

				if ((tile_shape == TileSet::TILE_SHAPE_ISOMETRIC &&
						p_cell_neighbor == TileSet::CELL_NEIGHBOR_BOTTOM_CORNER) ||
					(tile_shape != TileSet::TILE_SHAPE_ISOMETRIC &&
						p_cell_neighbor == TileSet::CELL_NEIGHBOR_BOTTOM_SIDE)) {
					return p_coords + Vector2i(0, 1);
				}
				else if (p_cell_neighbor == TileSet::CELL_NEIGHBOR_BOTTOM_RIGHT_SIDE) {
					return p_coords + Vector2i(1, is_offset ? 1 : 0);
				}
				else if (tile_shape == TileSet::TILE_SHAPE_ISOMETRIC &&
						   p_cell_neighbor == TileSet::CELL_NEIGHBOR_RIGHT_CORNER) {
					return p_coords + Vector2i(2, 0);
				}
				else if (p_cell_neighbor == TileSet::CELL_NEIGHBOR_TOP_RIGHT_SIDE) {
					return p_coords + Vector2i(1, is_offset ? 0 : -1);
				}
				else if ((tile_shape == TileSet::TILE_SHAPE_ISOMETRIC &&
							   p_cell_neighbor == TileSet::CELL_NEIGHBOR_TOP_CORNER) ||
						   (tile_shape != TileSet::TILE_SHAPE_ISOMETRIC &&
							   p_cell_neighbor == TileSet::CELL_NEIGHBOR_TOP_SIDE)) {
					return p_coords + Vector2i(0, -1);
				}
				else if (p_cell_neighbor == TileSet::CELL_NEIGHBOR_TOP_LEFT_SIDE) {
					return p_coords + Vector2i(-1, is_offset ? 0 : -1);
				}
				else if (tile_shape == TileSet::TILE_SHAPE_ISOMETRIC &&
						   p_cell_neighbor == TileSet::CELL_NEIGHBOR_LEFT_CORNER) {
					return p_coords + Vector2i(-2, 0);
				}
				else if (p_cell_neighbor == TileSet::CELL_NEIGHBOR_BOTTOM_LEFT_SIDE) {
					return p_coords + Vector2i(-1, is_offset ? 1 : 0);
				}
				else {
					ERR_FAIL_V(p_coords);
				}
			}
		} break;
		case TileSet::TILE_LAYOUT_STACKED_OFFSET: {
			if (tile_offset_axis == TileSet::TILE_OFFSET_AXIS_HORIZONTAL) {
				bool is_offset = p_coords.y % 2;

				if ((tile_shape == TileSet::TILE_SHAPE_ISOMETRIC &&
						p_cell_neighbor == TileSet::CELL_NEIGHBOR_RIGHT_CORNER) ||
					(tile_shape != TileSet::TILE_SHAPE_ISOMETRIC &&
						p_cell_neighbor == TileSet::CELL_NEIGHBOR_RIGHT_SIDE)) {
					return p_coords + Vector2i(1, 0);
				}
				else if (p_cell_neighbor == TileSet::CELL_NEIGHBOR_BOTTOM_RIGHT_SIDE) {
					return p_coords + Vector2i(is_offset ? 0 : 1, 1);
				}
				else if (tile_shape == TileSet::TILE_SHAPE_ISOMETRIC &&
						   p_cell_neighbor == TileSet::CELL_NEIGHBOR_BOTTOM_CORNER) {
					return p_coords + Vector2i(0, 2);
				}
				else if (p_cell_neighbor == TileSet::CELL_NEIGHBOR_BOTTOM_LEFT_SIDE) {
					return p_coords + Vector2i(is_offset ? -1 : 0, 1);
				}
				else if ((tile_shape == TileSet::TILE_SHAPE_ISOMETRIC &&
							   p_cell_neighbor == TileSet::CELL_NEIGHBOR_LEFT_CORNER) ||
						   (tile_shape != TileSet::TILE_SHAPE_ISOMETRIC &&
							   p_cell_neighbor == TileSet::CELL_NEIGHBOR_LEFT_SIDE)) {
					return p_coords + Vector2i(-1, 0);
				}
				else if (p_cell_neighbor == TileSet::CELL_NEIGHBOR_TOP_LEFT_SIDE) {
					return p_coords + Vector2i(is_offset ? -1 : 0, -1);
				}
				else if (tile_shape == TileSet::TILE_SHAPE_ISOMETRIC &&
						   p_cell_neighbor == TileSet::CELL_NEIGHBOR_TOP_CORNER) {
					return p_coords + Vector2i(0, -2);
				}
				else if (p_cell_neighbor == TileSet::CELL_NEIGHBOR_TOP_RIGHT_SIDE) {
					return p_coords + Vector2i(is_offset ? 0 : 1, -1);
				}
				else {
					ERR_FAIL_V(p_coords);
				}
			}
			else {
				bool is_offset = p_coords.x % 2;

				if ((tile_shape == TileSet::TILE_SHAPE_ISOMETRIC &&
						p_cell_neighbor == TileSet::CELL_NEIGHBOR_BOTTOM_CORNER) ||
					(tile_shape != TileSet::TILE_SHAPE_ISOMETRIC &&
						p_cell_neighbor == TileSet::CELL_NEIGHBOR_BOTTOM_SIDE)) {
					return p_coords + Vector2i(0, 1);
				}
				else if (p_cell_neighbor == TileSet::CELL_NEIGHBOR_BOTTOM_RIGHT_SIDE) {
					return p_coords + Vector2i(1, is_offset ? 0 : 1);
				}
				else if (tile_shape == TileSet::TILE_SHAPE_ISOMETRIC &&
						   p_cell_neighbor == TileSet::CELL_NEIGHBOR_RIGHT_CORNER) {
					return p_coords + Vector2i(2, 0);
				}
				else if (p_cell_neighbor == TileSet::CELL_NEIGHBOR_TOP_RIGHT_SIDE) {
					return p_coords + Vector2i(1, is_offset ? -1 : 0);
				}
				else if ((tile_shape == TileSet::TILE_SHAPE_ISOMETRIC &&
							   p_cell_neighbor == TileSet::CELL_NEIGHBOR_TOP_CORNER) ||
						   (tile_shape != TileSet::TILE_SHAPE_ISOMETRIC &&
							   p_cell_neighbor == TileSet::CELL_NEIGHBOR_TOP_SIDE)) {
					return p_coords + Vector2i(0, -1);
				}
				else if (p_cell_neighbor == TileSet::CELL_NEIGHBOR_TOP_LEFT_SIDE) {
					return p_coords + Vector2i(-1, is_offset ? -1 : 0);
				}
				else if (tile_shape == TileSet::TILE_SHAPE_ISOMETRIC &&
						   p_cell_neighbor == TileSet::CELL_NEIGHBOR_LEFT_CORNER) {
					return p_coords + Vector2i(-2, 0);
				}
				else if (p_cell_neighbor == TileSet::CELL_NEIGHBOR_BOTTOM_LEFT_SIDE) {
					return p_coords + Vector2i(-1, is_offset ? 0 : 1);
				}
				else {
					ERR_FAIL_V(p_coords);
				}
			}
		} break;
		case TileSet::TILE_LAYOUT_STAIRS_RIGHT:
		case TileSet::TILE_LAYOUT_STAIRS_DOWN: {
			if ((tile_layout == TileSet::TILE_LAYOUT_STAIRS_RIGHT) ^
				(tile_offset_axis == TileSet::TILE_OFFSET_AXIS_VERTICAL)) {
				if (tile_offset_axis == TileSet::TILE_OFFSET_AXIS_HORIZONTAL) {
					if ((tile_shape == TileSet::TILE_SHAPE_ISOMETRIC &&
							p_cell_neighbor == TileSet::CELL_NEIGHBOR_RIGHT_CORNER) ||
						(tile_shape != TileSet::TILE_SHAPE_ISOMETRIC &&
							p_cell_neighbor == TileSet::CELL_NEIGHBOR_RIGHT_SIDE)) {
						return p_coords + Vector2i(1, 0);
					}
					else if (p_cell_neighbor == TileSet::CELL_NEIGHBOR_BOTTOM_RIGHT_SIDE) {
						return p_coords + Vector2i(0, 1);
					}
					else if (tile_shape == TileSet::TILE_SHAPE_ISOMETRIC &&
							   p_cell_neighbor == TileSet::CELL_NEIGHBOR_BOTTOM_CORNER) {
						return p_coords + Vector2i(-1, 2);
					}
					else if (p_cell_neighbor == TileSet::CELL_NEIGHBOR_BOTTOM_LEFT_SIDE) {
						return p_coords + Vector2i(-1, 1);
					}
					else if ((tile_shape == TileSet::TILE_SHAPE_ISOMETRIC &&
								   p_cell_neighbor == TileSet::CELL_NEIGHBOR_LEFT_CORNER) ||
							   (tile_shape != TileSet::TILE_SHAPE_ISOMETRIC &&
								   p_cell_neighbor == TileSet::CELL_NEIGHBOR_LEFT_SIDE)) {
						return p_coords + Vector2i(-1, 0);
					}
					else if (p_cell_neighbor == TileSet::CELL_NEIGHBOR_TOP_LEFT_SIDE) {
						return p_coords + Vector2i(0, -1);
					}
					else if (tile_shape == TileSet::TILE_SHAPE_ISOMETRIC &&
							   p_cell_neighbor == TileSet::CELL_NEIGHBOR_TOP_CORNER) {
						return p_coords + Vector2i(1, -2);
					}
					else if (p_cell_neighbor == TileSet::CELL_NEIGHBOR_TOP_RIGHT_SIDE) {
						return p_coords + Vector2i(1, -1);
					}
					else {
						ERR_FAIL_V(p_coords);
					}

				}
				else {
					if ((tile_shape == TileSet::TILE_SHAPE_ISOMETRIC &&
							p_cell_neighbor == TileSet::CELL_NEIGHBOR_BOTTOM_CORNER) ||
						(tile_shape != TileSet::TILE_SHAPE_ISOMETRIC &&
							p_cell_neighbor == TileSet::CELL_NEIGHBOR_BOTTOM_SIDE)) {
						return p_coords + Vector2i(0, 1);
					}
					else if (p_cell_neighbor == TileSet::CELL_NEIGHBOR_BOTTOM_RIGHT_SIDE) {
						return p_coords + Vector2i(1, 0);
					}
					else if (tile_shape == TileSet::TILE_SHAPE_ISOMETRIC &&
							   p_cell_neighbor == TileSet::CELL_NEIGHBOR_RIGHT_CORNER) {
						return p_coords + Vector2i(2, -1);
					}
					else if (p_cell_neighbor == TileSet::CELL_NEIGHBOR_TOP_RIGHT_SIDE) {
						return p_coords + Vector2i(1, -1);
					}
					else if ((tile_shape == TileSet::TILE_SHAPE_ISOMETRIC &&
								   p_cell_neighbor == TileSet::CELL_NEIGHBOR_TOP_CORNER) ||
							   (tile_shape != TileSet::TILE_SHAPE_ISOMETRIC &&
								   p_cell_neighbor == TileSet::CELL_NEIGHBOR_TOP_SIDE)) {
						return p_coords + Vector2i(0, -1);
					}
					else if (p_cell_neighbor == TileSet::CELL_NEIGHBOR_TOP_LEFT_SIDE) {
						return p_coords + Vector2i(-1, 0);
					}
					else if (tile_shape == TileSet::TILE_SHAPE_ISOMETRIC &&
							   p_cell_neighbor == TileSet::CELL_NEIGHBOR_LEFT_CORNER) {
						return p_coords + Vector2i(-2, 1);
					}
					else if (p_cell_neighbor == TileSet::CELL_NEIGHBOR_BOTTOM_LEFT_SIDE) {
						return p_coords + Vector2i(-1, 1);
					}
					else {
						ERR_FAIL_V(p_coords);
					}
				}
			}
			else {
				if (tile_offset_axis == TileSet::TILE_OFFSET_AXIS_HORIZONTAL) {
					if ((tile_shape == TileSet::TILE_SHAPE_ISOMETRIC &&
							p_cell_neighbor == TileSet::CELL_NEIGHBOR_RIGHT_CORNER) ||
						(tile_shape != TileSet::TILE_SHAPE_ISOMETRIC &&
							p_cell_neighbor == TileSet::CELL_NEIGHBOR_RIGHT_SIDE)) {
						return p_coords + Vector2i(2, -1);
					}
					else if (p_cell_neighbor == TileSet::CELL_NEIGHBOR_BOTTOM_RIGHT_SIDE) {
						return p_coords + Vector2i(1, 0);
					}
					else if (tile_shape == TileSet::TILE_SHAPE_ISOMETRIC &&
							   p_cell_neighbor == TileSet::CELL_NEIGHBOR_BOTTOM_CORNER) {
						return p_coords + Vector2i(0, 1);
					}
					else if (p_cell_neighbor == TileSet::CELL_NEIGHBOR_BOTTOM_LEFT_SIDE) {
						return p_coords + Vector2i(-1, 1);
					}
					else if ((tile_shape == TileSet::TILE_SHAPE_ISOMETRIC &&
								   p_cell_neighbor == TileSet::CELL_NEIGHBOR_LEFT_CORNER) ||
							   (tile_shape != TileSet::TILE_SHAPE_ISOMETRIC &&
								   p_cell_neighbor == TileSet::CELL_NEIGHBOR_LEFT_SIDE)) {
						return p_coords + Vector2i(-2, 1);
					}
					else if (p_cell_neighbor == TileSet::CELL_NEIGHBOR_TOP_LEFT_SIDE) {
						return p_coords + Vector2i(-1, 0);
					}
					else if (tile_shape == TileSet::TILE_SHAPE_ISOMETRIC &&
							   p_cell_neighbor == TileSet::CELL_NEIGHBOR_TOP_CORNER) {
						return p_coords + Vector2i(0, -1);
					}
					else if (p_cell_neighbor == TileSet::CELL_NEIGHBOR_TOP_RIGHT_SIDE) {
						return p_coords + Vector2i(1, -1);
					}
					else {
						ERR_FAIL_V(p_coords);
					}

				}
				else {
					if ((tile_shape == TileSet::TILE_SHAPE_ISOMETRIC &&
							p_cell_neighbor == TileSet::CELL_NEIGHBOR_BOTTOM_CORNER) ||
						(tile_shape != TileSet::TILE_SHAPE_ISOMETRIC &&
							p_cell_neighbor == TileSet::CELL_NEIGHBOR_BOTTOM_SIDE)) {
						return p_coords + Vector2i(-1, 2);
					}
					else if (p_cell_neighbor == TileSet::CELL_NEIGHBOR_BOTTOM_RIGHT_SIDE) {
						return p_coords + Vector2i(0, 1);
					}
					else if (tile_shape == TileSet::TILE_SHAPE_ISOMETRIC &&
							   p_cell_neighbor == TileSet::CELL_NEIGHBOR_RIGHT_CORNER) {
						return p_coords + Vector2i(1, 0);
					}
					else if (p_cell_neighbor == TileSet::CELL_NEIGHBOR_TOP_RIGHT_SIDE) {
						return p_coords + Vector2i(1, -1);
					}
					else if ((tile_shape == TileSet::TILE_SHAPE_ISOMETRIC &&
								   p_cell_neighbor == TileSet::CELL_NEIGHBOR_TOP_CORNER) ||
							   (tile_shape != TileSet::TILE_SHAPE_ISOMETRIC &&
								   p_cell_neighbor == TileSet::CELL_NEIGHBOR_TOP_SIDE)) {
						return p_coords + Vector2i(1, -2);
					}
					else if (p_cell_neighbor == TileSet::CELL_NEIGHBOR_TOP_LEFT_SIDE) {
						return p_coords + Vector2i(0, -1);
					}
					else if (tile_shape == TileSet::TILE_SHAPE_ISOMETRIC &&
							   p_cell_neighbor == TileSet::CELL_NEIGHBOR_LEFT_CORNER) {
						return p_coords + Vector2i(-1, 0);

					}
					else if (p_cell_neighbor == TileSet::CELL_NEIGHBOR_BOTTOM_LEFT_SIDE) {
						return p_coords + Vector2i(-1, 1);
					}
					else {
						ERR_FAIL_V(p_coords);
					}
				}
			}
		} break;
		case TileSet::TILE_LAYOUT_DIAMOND_RIGHT:
		case TileSet::TILE_LAYOUT_DIAMOND_DOWN: {
			if ((tile_layout == TileSet::TILE_LAYOUT_DIAMOND_RIGHT) ^
				(tile_offset_axis == TileSet::TILE_OFFSET_AXIS_VERTICAL)) {
				if (tile_offset_axis == TileSet::TILE_OFFSET_AXIS_HORIZONTAL) {
					if ((tile_shape == TileSet::TILE_SHAPE_ISOMETRIC &&
							p_cell_neighbor == TileSet::CELL_NEIGHBOR_RIGHT_CORNER) ||
						(tile_shape != TileSet::TILE_SHAPE_ISOMETRIC &&
							p_cell_neighbor == TileSet::CELL_NEIGHBOR_RIGHT_SIDE)) {
						return p_coords + Vector2i(1, 1);
					}
					else if (p_cell_neighbor == TileSet::CELL_NEIGHBOR_BOTTOM_RIGHT_SIDE) {
						return p_coords + Vector2i(0, 1);
					}
					else if (tile_shape == TileSet::TILE_SHAPE_ISOMETRIC &&
							   p_cell_neighbor == TileSet::CELL_NEIGHBOR_BOTTOM_CORNER) {
						return p_coords + Vector2i(-1, 1);
					}
					else if (p_cell_neighbor == TileSet::CELL_NEIGHBOR_BOTTOM_LEFT_SIDE) {
						return p_coords + Vector2i(-1, 0);
					}
					else if ((tile_shape == TileSet::TILE_SHAPE_ISOMETRIC &&
								   p_cell_neighbor == TileSet::CELL_NEIGHBOR_LEFT_CORNER) ||
							   (tile_shape != TileSet::TILE_SHAPE_ISOMETRIC &&
								   p_cell_neighbor == TileSet::CELL_NEIGHBOR_LEFT_SIDE)) {
						return p_coords + Vector2i(-1, -1);
					}
					else if (p_cell_neighbor == TileSet::CELL_NEIGHBOR_TOP_LEFT_SIDE) {
						return p_coords + Vector2i(0, -1);
					}
					else if (tile_shape == TileSet::TILE_SHAPE_ISOMETRIC &&
							   p_cell_neighbor == TileSet::CELL_NEIGHBOR_TOP_CORNER) {
						return p_coords + Vector2i(1, -1);
					}
					else if (p_cell_neighbor == TileSet::CELL_NEIGHBOR_TOP_RIGHT_SIDE) {
						return p_coords + Vector2i(1, 0);
					}
					else {
						ERR_FAIL_V(p_coords);
					}

				}
				else {
					if ((tile_shape == TileSet::TILE_SHAPE_ISOMETRIC &&
							p_cell_neighbor == TileSet::CELL_NEIGHBOR_BOTTOM_CORNER) ||
						(tile_shape != TileSet::TILE_SHAPE_ISOMETRIC &&
							p_cell_neighbor == TileSet::CELL_NEIGHBOR_BOTTOM_SIDE)) {
						return p_coords + Vector2i(1, 1);
					}
					else if (p_cell_neighbor == TileSet::CELL_NEIGHBOR_BOTTOM_RIGHT_SIDE) {
						return p_coords + Vector2i(1, 0);
					}
					else if (tile_shape == TileSet::TILE_SHAPE_ISOMETRIC &&
							   p_cell_neighbor == TileSet::CELL_NEIGHBOR_RIGHT_CORNER) {
						return p_coords + Vector2i(1, -1);
					}
					else if (p_cell_neighbor == TileSet::CELL_NEIGHBOR_TOP_RIGHT_SIDE) {
						return p_coords + Vector2i(0, -1);
					}
					else if ((tile_shape == TileSet::TILE_SHAPE_ISOMETRIC &&
								   p_cell_neighbor == TileSet::CELL_NEIGHBOR_TOP_CORNER) ||
							   (tile_shape != TileSet::TILE_SHAPE_ISOMETRIC &&
								   p_cell_neighbor == TileSet::CELL_NEIGHBOR_TOP_SIDE)) {
						return p_coords + Vector2i(-1, -1);
					}
					else if (p_cell_neighbor == TileSet::CELL_NEIGHBOR_TOP_LEFT_SIDE) {
						return p_coords + Vector2i(-1, 0);
					}
					else if (tile_shape == TileSet::TILE_SHAPE_ISOMETRIC &&
							   p_cell_neighbor == TileSet::CELL_NEIGHBOR_LEFT_CORNER) {
						return p_coords + Vector2i(-1, 1);
					}
					else if (p_cell_neighbor == TileSet::CELL_NEIGHBOR_BOTTOM_LEFT_SIDE) {
						return p_coords + Vector2i(0, 1);
					}
					else {
						ERR_FAIL_V(p_coords);
					}
				}
			}
			else {
				if (tile_offset_axis == TileSet::TILE_OFFSET_AXIS_HORIZONTAL) {
					if ((tile_shape == TileSet::TILE_SHAPE_ISOMETRIC &&
							p_cell_neighbor == TileSet::CELL_NEIGHBOR_RIGHT_CORNER) ||
						(tile_shape != TileSet::TILE_SHAPE_ISOMETRIC &&
							p_cell_neighbor == TileSet::CELL_NEIGHBOR_RIGHT_SIDE)) {
						return p_coords + Vector2i(1, -1);
					}
					else if (p_cell_neighbor == TileSet::CELL_NEIGHBOR_BOTTOM_RIGHT_SIDE) {
						return p_coords + Vector2i(1, 0);
					}
					else if (tile_shape == TileSet::TILE_SHAPE_ISOMETRIC &&
							   p_cell_neighbor == TileSet::CELL_NEIGHBOR_BOTTOM_CORNER) {
						return p_coords + Vector2i(1, 1);
					}
					else if (p_cell_neighbor == TileSet::CELL_NEIGHBOR_BOTTOM_LEFT_SIDE) {
						return p_coords + Vector2i(0, 1);
					}
					else if ((tile_shape == TileSet::TILE_SHAPE_ISOMETRIC &&
								   p_cell_neighbor == TileSet::CELL_NEIGHBOR_LEFT_CORNER) ||
							   (tile_shape != TileSet::TILE_SHAPE_ISOMETRIC &&
								   p_cell_neighbor == TileSet::CELL_NEIGHBOR_LEFT_SIDE)) {
						return p_coords + Vector2i(-1, 1);
					}
					else if (p_cell_neighbor == TileSet::CELL_NEIGHBOR_TOP_LEFT_SIDE) {
						return p_coords + Vector2i(-1, 0);
					}
					else if (tile_shape == TileSet::TILE_SHAPE_ISOMETRIC &&
							   p_cell_neighbor == TileSet::CELL_NEIGHBOR_TOP_CORNER) {
						return p_coords + Vector2i(-1, -1);
					}
					else if (p_cell_neighbor == TileSet::CELL_NEIGHBOR_TOP_RIGHT_SIDE) {
						return p_coords + Vector2i(0, -1);
					}
					else {
						ERR_FAIL_V(p_coords);
					}

				}
				else {
					if ((tile_shape == TileSet::TILE_SHAPE_ISOMETRIC &&
							p_cell_neighbor == TileSet::CELL_NEIGHBOR_BOTTOM_CORNER) ||
						(tile_shape != TileSet::TILE_SHAPE_ISOMETRIC &&
							p_cell_neighbor == TileSet::CELL_NEIGHBOR_BOTTOM_SIDE)) {
						return p_coords + Vector2i(-1, 1);
					}
					else if (p_cell_neighbor == TileSet::CELL_NEIGHBOR_BOTTOM_RIGHT_SIDE) {
						return p_coords + Vector2i(0, 1);
					}
					else if (tile_shape == TileSet::TILE_SHAPE_ISOMETRIC &&
							   p_cell_neighbor == TileSet::CELL_NEIGHBOR_RIGHT_CORNER) {
						return p_coords + Vector2i(1, 1);
					}
					else if (p_cell_neighbor == TileSet::CELL_NEIGHBOR_TOP_RIGHT_SIDE) {
						return p_coords + Vector2i(1, 0);
					}
					else if ((tile_shape == TileSet::TILE_SHAPE_ISOMETRIC &&
								   p_cell_neighbor == TileSet::CELL_NEIGHBOR_TOP_CORNER) ||
							   (tile_shape != TileSet::TILE_SHAPE_ISOMETRIC &&
								   p_cell_neighbor == TileSet::CELL_NEIGHBOR_TOP_SIDE)) {
						return p_coords + Vector2i(1, -1);
					}
					else if (p_cell_neighbor == TileSet::CELL_NEIGHBOR_TOP_LEFT_SIDE) {
						return p_coords + Vector2i(0, -1);
					}
					else if (tile_shape == TileSet::TILE_SHAPE_ISOMETRIC &&
							   p_cell_neighbor == TileSet::CELL_NEIGHBOR_LEFT_CORNER) {
						return p_coords + Vector2i(-1, -1);

					}
					else if (p_cell_neighbor == TileSet::CELL_NEIGHBOR_BOTTOM_LEFT_SIDE) {
						return p_coords + Vector2i(-1, 0);
					}
					else {
						ERR_FAIL_V(p_coords);
					}
				}
			}
		} break;
		default:
			ERR_FAIL_V(p_coords);
		}
	}
}

Vector2i TileSet::map_pattern(const Vector2i& p_position_in_tilemap,
	const Vector2i& p_coords_in_pattern, Ref<TileMapPattern> p_pattern) const
{
	ERR_FAIL_COND_V(p_pattern.is_null(), Vector2i());
	ERR_FAIL_COND_V(!p_pattern->has_cell(p_coords_in_pattern), Vector2i());

	Vector2i output = p_position_in_tilemap + p_coords_in_pattern;
	if (tile_shape != TileSet::TILE_SHAPE_SQUARE) {
		if (tile_layout == TileSet::TILE_LAYOUT_STACKED) {
			if (tile_offset_axis == TileSet::TILE_OFFSET_AXIS_HORIZONTAL &&
				bool(p_position_in_tilemap.y % 2) && bool(p_coords_in_pattern.y % 2)) {
				output.x += 1;
			}
			else if (tile_offset_axis == TileSet::TILE_OFFSET_AXIS_VERTICAL &&
					   bool(p_position_in_tilemap.x % 2) && bool(p_coords_in_pattern.x % 2)) {
				output.y += 1;
			}
		}
		else if (tile_layout == TileSet::TILE_LAYOUT_STACKED_OFFSET) {
			if (tile_offset_axis == TileSet::TILE_OFFSET_AXIS_HORIZONTAL &&
				bool(p_position_in_tilemap.y % 2) && bool(p_coords_in_pattern.y % 2)) {
				output.x -= 1;
			}
			else if (tile_offset_axis == TileSet::TILE_OFFSET_AXIS_VERTICAL &&
					   bool(p_position_in_tilemap.x % 2) && bool(p_coords_in_pattern.x % 2)) {
				output.y -= 1;
			}
		}
	}

	return output;
}

void TileSet::draw_cells_outline(CanvasItem* p_canvas_item, const RBSet<Vector2i>& p_cells,
	Color p_color, Transform2D p_transform) const
{
	Vector<Vector2> polygon = get_tile_shape_polygon();
	for (const Vector2i& E : p_cells) {
		Vector2 center = map_to_local(E);

#define DRAW_SIDE_IF_NEEDED(side, polygon_index_from, polygon_index_to)                            \
	if (!p_cells.has(get_neighbor_cell(E, side))) {                                                \
		Vector2 from = p_transform.xform(center + polygon[polygon_index_from] * tile_size);        \
		Vector2 to = p_transform.xform(center + polygon[polygon_index_to] * tile_size);            \
		p_canvas_item->draw_line(from, to, p_color);                                               \
	}

		if (tile_shape == TileSet::TILE_SHAPE_SQUARE) {
			DRAW_SIDE_IF_NEEDED(TileSet::CELL_NEIGHBOR_RIGHT_SIDE, 1, 2);
			DRAW_SIDE_IF_NEEDED(TileSet::CELL_NEIGHBOR_BOTTOM_SIDE, 2, 3);
			DRAW_SIDE_IF_NEEDED(TileSet::CELL_NEIGHBOR_LEFT_SIDE, 3, 0);
			DRAW_SIDE_IF_NEEDED(TileSet::CELL_NEIGHBOR_TOP_SIDE, 0, 1);
		}
		else if (tile_shape == TileSet::TILE_SHAPE_ISOMETRIC) {
			DRAW_SIDE_IF_NEEDED(TileSet::CELL_NEIGHBOR_BOTTOM_RIGHT_SIDE, 2, 3);
			DRAW_SIDE_IF_NEEDED(TileSet::CELL_NEIGHBOR_BOTTOM_LEFT_SIDE, 1, 2);
			DRAW_SIDE_IF_NEEDED(TileSet::CELL_NEIGHBOR_TOP_LEFT_SIDE, 0, 1);
			DRAW_SIDE_IF_NEEDED(TileSet::CELL_NEIGHBOR_TOP_RIGHT_SIDE, 3, 0);
		}
		else {
			if (tile_offset_axis == TileSet::TILE_OFFSET_AXIS_HORIZONTAL) {
				DRAW_SIDE_IF_NEEDED(TileSet::CELL_NEIGHBOR_BOTTOM_RIGHT_SIDE, 3, 4);
				DRAW_SIDE_IF_NEEDED(TileSet::CELL_NEIGHBOR_BOTTOM_LEFT_SIDE, 2, 3);
				DRAW_SIDE_IF_NEEDED(TileSet::CELL_NEIGHBOR_LEFT_SIDE, 1, 2);
				DRAW_SIDE_IF_NEEDED(TileSet::CELL_NEIGHBOR_TOP_LEFT_SIDE, 0, 1);
				DRAW_SIDE_IF_NEEDED(TileSet::CELL_NEIGHBOR_TOP_RIGHT_SIDE, 5, 0);
				DRAW_SIDE_IF_NEEDED(TileSet::CELL_NEIGHBOR_RIGHT_SIDE, 4, 5);
			}
			else {
				DRAW_SIDE_IF_NEEDED(TileSet::CELL_NEIGHBOR_BOTTOM_RIGHT_SIDE, 3, 4);
				DRAW_SIDE_IF_NEEDED(TileSet::CELL_NEIGHBOR_BOTTOM_SIDE, 4, 5);
				DRAW_SIDE_IF_NEEDED(TileSet::CELL_NEIGHBOR_BOTTOM_LEFT_SIDE, 5, 0);
				DRAW_SIDE_IF_NEEDED(TileSet::CELL_NEIGHBOR_TOP_LEFT_SIDE, 0, 1);
				DRAW_SIDE_IF_NEEDED(TileSet::CELL_NEIGHBOR_TOP_SIDE, 1, 2);
				DRAW_SIDE_IF_NEEDED(TileSet::CELL_NEIGHBOR_TOP_RIGHT_SIDE, 2, 3);
			}
		}
	}
#undef DRAW_SIDE_IF_NEEDED
}

Vector<Point2> TileSet::get_terrain_polygon(int p_terrain_set)
{
	if (tile_shape == TileSet::TILE_SHAPE_SQUARE) {
		return _get_square_terrain_polygon(tile_size);
	}
	else if (tile_shape == TileSet::TILE_SHAPE_ISOMETRIC) {
		return _get_isometric_terrain_polygon(tile_size);
	}
	else {
		float overlap = 0.0;
		switch (tile_shape) {
		case TileSet::TILE_SHAPE_HEXAGON:
			overlap = 0.25;
			break;
		case TileSet::TILE_SHAPE_HALF_OFFSET_SQUARE:
			overlap = 0.0;
			break;
		default:
			break;
		}
		return _get_half_offset_terrain_polygon(tile_size, overlap, tile_offset_axis);
	}
}

Vector<Point2> TileSet::get_terrain_peering_bit_polygon(
	int p_terrain_set, TileSet::CellNeighbor p_bit)
{
	ERR_FAIL_COND_V(
		p_terrain_set < 0 || p_terrain_set >= get_terrain_sets_count(), Vector<Point2>());

	TileSet::TerrainMode terrain_mode = get_terrain_set_mode(p_terrain_set);

	if (tile_shape == TileSet::TILE_SHAPE_SQUARE) {
		if (terrain_mode == TileSet::TERRAIN_MODE_MATCH_CORNERS_AND_SIDES) {
			return _get_square_corner_or_side_terrain_peering_bit_polygon(tile_size, p_bit);
		}
		else if (terrain_mode == TileSet::TERRAIN_MODE_MATCH_CORNERS) {
			return _get_square_corner_terrain_peering_bit_polygon(tile_size, p_bit);
		}
		else { // TileData::TERRAIN_MODE_MATCH_SIDES
			return _get_square_side_terrain_peering_bit_polygon(tile_size, p_bit);
		}
	}
	else if (tile_shape == TileSet::TILE_SHAPE_ISOMETRIC) {
		if (terrain_mode == TileSet::TERRAIN_MODE_MATCH_CORNERS_AND_SIDES) {
			return _get_isometric_corner_or_side_terrain_peering_bit_polygon(tile_size, p_bit);
		}
		else if (terrain_mode == TileSet::TERRAIN_MODE_MATCH_CORNERS) {
			return _get_isometric_corner_terrain_peering_bit_polygon(tile_size, p_bit);
		}
		else { // TileData::TERRAIN_MODE_MATCH_SIDES
			return _get_isometric_side_terrain_peering_bit_polygon(tile_size, p_bit);
		}
	}
	else {
		float overlap = 0.0;
		switch (tile_shape) {
		case TileSet::TILE_SHAPE_HEXAGON:
			overlap = 0.25;
			break;
		case TileSet::TILE_SHAPE_HALF_OFFSET_SQUARE:
			overlap = 0.0;
			break;
		default:
			break;
		}
		if (terrain_mode == TileSet::TERRAIN_MODE_MATCH_CORNERS_AND_SIDES) {
			return _get_half_offset_corner_or_side_terrain_peering_bit_polygon(
				tile_size, overlap, tile_offset_axis, p_bit);
		}
		else if (terrain_mode == TileSet::TERRAIN_MODE_MATCH_CORNERS) {
			return _get_half_offset_corner_terrain_peering_bit_polygon(
				tile_size, overlap, tile_offset_axis, p_bit);
		}
		else { // TileData::TERRAIN_MODE_MATCH_SIDES
			return _get_half_offset_side_terrain_peering_bit_polygon(
				tile_size, overlap, tile_offset_axis, p_bit);
		}
	}
}

#define TERRAIN_ALPHA 0.6

Vector<Vector<Ref<Texture2D>>> TileSet::generate_terrains_icons(Size2i p_size)
{
	// Counts the number of matching terrain tiles and find the best matching icon.
	using Count = Pair<Pair<int, float>, Pair<Ref<Texture2D>, Rect2i>>;

	Vector<Vector<Ref<Texture2D>>> output;
	LocalVector<LocalVector<Count>> counts;
	output.resize(get_terrain_sets_count());
	counts.resize(get_terrain_sets_count());
	for (int terrain_set = 0; terrain_set < get_terrain_sets_count(); terrain_set++) {
		output.write[terrain_set].resize(get_terrains_count(terrain_set));
		counts[terrain_set].resize(get_terrains_count(terrain_set));
	}

	for (int source_index = 0; source_index < get_source_count(); source_index++) {
		int source_id = get_source_id(source_index);
		Ref<TileSetSource> source = get_source(source_id);

		if (source.is_valid() && source->get_source_kind() == TileSetSource::KIND_ATLAS) {
			for (int tile_index = 0; tile_index < source->get_tiles_count(); tile_index++) {
				Vector2i tile_id = source->get_tile_id(tile_index);
				for (int alternative_index = 0;
					 alternative_index < source->get_alternative_tiles_count(tile_id);
					 alternative_index++) {
					int alternative_id =
						source->get_alternative_tile_id(tile_id, alternative_index);

					TileData* tile_data = source->get_tile_data(tile_id, alternative_id);
					int terrain_set = tile_data->get_terrain_set();
					if (terrain_set >= 0) {
						ERR_FAIL_INDEX_V(terrain_set, get_terrain_sets_count(),
							Vector<Vector<Ref<Texture2D>>>());

						LocalVector<int> bit_counts;
						bit_counts.resize(get_terrains_count(terrain_set));
						for (int terrain = 0; terrain < get_terrains_count(terrain_set);
							 terrain++) {
							bit_counts[terrain] = 0;
						}
						if (tile_data->get_terrain() >= 0) {
							bit_counts[tile_data->get_terrain()] += 10;
						}
						for (int terrain_bit = 0; terrain_bit < TileSet::CELL_NEIGHBOR_MAX;
							 terrain_bit++) {
							TileSet::CellNeighbor cell_neighbor =
								TileSet::CellNeighbor(terrain_bit);
							if (is_valid_terrain_peering_bit(terrain_set, cell_neighbor)) {
								int terrain = tile_data->get_terrain_peering_bit(cell_neighbor);
								if (terrain >= 0) {
									if (terrain >= (int)bit_counts.size()) {
										WARN_PRINT(
											vformat("Invalid terrain peering bit: %d", terrain));
									}
									else {
										bit_counts[terrain] += 1;
									}
								}
							}
						}

						for (int terrain = 0; terrain < get_terrains_count(terrain_set);
							 terrain++) {
							if ((bit_counts[terrain] > counts[terrain_set][terrain].first.first) ||
								(bit_counts[terrain] == counts[terrain_set][terrain].first.first &&
									tile_data->get_probability() >
										counts[terrain_set][terrain].first.second)) {
								counts[terrain_set][terrain].first.first = bit_counts[terrain];
								counts[terrain_set][terrain].first.second =
									tile_data->get_probability();
								counts[terrain_set][terrain].second.first = source->get_texture();
								counts[terrain_set][terrain].second.second =
									source->get_tile_texture_region(tile_id);
							}
						}
					}
				}
			}
		}
	}

	// Generate the icons.
	for (int terrain_set = 0; terrain_set < get_terrain_sets_count(); terrain_set++) {
		for (int terrain = 0; terrain < get_terrains_count(terrain_set); terrain++) {
			Ref<Image> dst_image;
			dst_image.instantiate();
			if (counts[terrain_set][terrain].first.first > 0) {
				// Get the best tile.
				Ref<Texture2D> src_texture = counts[terrain_set][terrain].second.first;
				ERR_FAIL_COND_V(src_texture.is_null(), output);
				Ref<Image> src_image = src_texture->get_image();
				ERR_FAIL_COND_V(src_image.is_null(), output);
				Rect2i region = counts[terrain_set][terrain].second.second;

				dst_image->initialize_data(
					region.size.x, region.size.y, false, src_image->get_format());
				dst_image->blit_rect(src_image, region, Point2i());
				dst_image->convert(Image::FORMAT_RGBA8);
				dst_image->resize(p_size.x, p_size.y, Image::INTERPOLATE_NEAREST);
			}
			else {
				dst_image->initialize_data(1, 1, false, Image::FORMAT_RGBA8);
				dst_image->set_pixel(0, 0, get_terrain_color(terrain_set, terrain));
			}
			Ref<ImageTexture> icon = ImageTexture::create_from_image(dst_image);
			icon->set_size_override(p_size);
			output.write[terrain_set].write[terrain] = icon;
		}
	}
	return output;
}

void TileSet::_source_changed()
{
	terrains_cache_dirty = true;
	emit_changed();
}

Vector<Point2> TileSet::_get_square_terrain_polygon(Vector2i p_size)
{
	Rect2 rect(-Vector2(p_size) / 6.0, Vector2(p_size) / 3.0);
	return {rect.position, Vector2(rect.get_end().x, rect.position.y), rect.get_end(),
		Vector2(rect.position.x, rect.get_end().y)};
}

Vector<Point2> TileSet::_get_square_corner_or_side_terrain_peering_bit_polygon(
	Vector2i p_size, TileSet::CellNeighbor p_bit)
{
	Rect2 bit_rect;
	bit_rect.size = Vector2(p_size) / 3;
	switch (p_bit) {
	case TileSet::CELL_NEIGHBOR_RIGHT_SIDE:
		bit_rect.position = Vector2(1, -1);
		break;
	case TileSet::CELL_NEIGHBOR_BOTTOM_RIGHT_CORNER:
		bit_rect.position = Vector2(1, 1);
		break;
	case TileSet::CELL_NEIGHBOR_BOTTOM_SIDE:
		bit_rect.position = Vector2(-1, 1);
		break;
	case TileSet::CELL_NEIGHBOR_BOTTOM_LEFT_CORNER:
		bit_rect.position = Vector2(-3, 1);
		break;
	case TileSet::CELL_NEIGHBOR_LEFT_SIDE:
		bit_rect.position = Vector2(-3, -1);
		break;
	case TileSet::CELL_NEIGHBOR_TOP_LEFT_CORNER:
		bit_rect.position = Vector2(-3, -3);
		break;
	case TileSet::CELL_NEIGHBOR_TOP_SIDE:
		bit_rect.position = Vector2(-1, -3);
		break;
	case TileSet::CELL_NEIGHBOR_TOP_RIGHT_CORNER:
		bit_rect.position = Vector2(1, -3);
		break;
	default:
		break;
	}
	bit_rect.position *= Vector2(p_size) / 6.0;

	Vector<Vector2> polygon = {bit_rect.position,
		Vector2(bit_rect.get_end().x, bit_rect.position.y), bit_rect.get_end(),
		Vector2(bit_rect.position.x, bit_rect.get_end().y)};

	return polygon;
}

Vector<Point2> TileSet::_get_square_corner_terrain_peering_bit_polygon(
	Vector2i p_size, TileSet::CellNeighbor p_bit)
{
	Vector2 unit = Vector2(p_size) / 6.0;
	Vector<Vector2> polygon;
	switch (p_bit) {
	case TileSet::CELL_NEIGHBOR_BOTTOM_RIGHT_CORNER:
		polygon.push_back(Vector2(0, 3) * unit);
		polygon.push_back(Vector2(3, 3) * unit);
		polygon.push_back(Vector2(3, 0) * unit);
		polygon.push_back(Vector2(1, 0) * unit);
		polygon.push_back(Vector2(1, 1) * unit);
		polygon.push_back(Vector2(0, 1) * unit);
		break;
	case TileSet::CELL_NEIGHBOR_BOTTOM_LEFT_CORNER:
		polygon.push_back(Vector2(0, 3) * unit);
		polygon.push_back(Vector2(-3, 3) * unit);
		polygon.push_back(Vector2(-3, 0) * unit);
		polygon.push_back(Vector2(-1, 0) * unit);
		polygon.push_back(Vector2(-1, 1) * unit);
		polygon.push_back(Vector2(0, 1) * unit);
		break;
	case TileSet::CELL_NEIGHBOR_TOP_LEFT_CORNER:
		polygon.push_back(Vector2(0, -3) * unit);
		polygon.push_back(Vector2(-3, -3) * unit);
		polygon.push_back(Vector2(-3, 0) * unit);
		polygon.push_back(Vector2(-1, 0) * unit);
		polygon.push_back(Vector2(-1, -1) * unit);
		polygon.push_back(Vector2(0, -1) * unit);
		break;
	case TileSet::CELL_NEIGHBOR_TOP_RIGHT_CORNER:
		polygon.push_back(Vector2(0, -3) * unit);
		polygon.push_back(Vector2(3, -3) * unit);
		polygon.push_back(Vector2(3, 0) * unit);
		polygon.push_back(Vector2(1, 0) * unit);
		polygon.push_back(Vector2(1, -1) * unit);
		polygon.push_back(Vector2(0, -1) * unit);
		break;
	default:
		break;
	}
	return polygon;
}

Vector<Point2> TileSet::_get_square_side_terrain_peering_bit_polygon(
	Vector2i p_size, TileSet::CellNeighbor p_bit)
{
	Vector2 unit = Vector2(p_size) / 6.0;
	Vector<Vector2> polygon;
	switch (p_bit) {
	case TileSet::CELL_NEIGHBOR_RIGHT_SIDE:
		polygon.push_back(Vector2(1, -1) * unit);
		polygon.push_back(Vector2(3, -3) * unit);
		polygon.push_back(Vector2(3, 3) * unit);
		polygon.push_back(Vector2(1, 1) * unit);
		break;
	case TileSet::CELL_NEIGHBOR_BOTTOM_SIDE:
		polygon.push_back(Vector2(-1, 1) * unit);
		polygon.push_back(Vector2(-3, 3) * unit);
		polygon.push_back(Vector2(3, 3) * unit);
		polygon.push_back(Vector2(1, 1) * unit);
		break;
	case TileSet::CELL_NEIGHBOR_LEFT_SIDE:
		polygon.push_back(Vector2(-1, -1) * unit);
		polygon.push_back(Vector2(-3, -3) * unit);
		polygon.push_back(Vector2(-3, 3) * unit);
		polygon.push_back(Vector2(-1, 1) * unit);
		break;
	case TileSet::CELL_NEIGHBOR_TOP_SIDE:
		polygon.push_back(Vector2(-1, -1) * unit);
		polygon.push_back(Vector2(-3, -3) * unit);
		polygon.push_back(Vector2(3, -3) * unit);
		polygon.push_back(Vector2(1, -1) * unit);
		break;
	default:
		break;
	}
	return polygon;
}

Vector<Point2> TileSet::_get_isometric_terrain_polygon(Vector2i p_size)
{
	Vector2 unit = Vector2(p_size) / 6.0;
	return {
		Vector2(1, 0) * unit,
		Vector2(0, 1) * unit,
		Vector2(-1, 0) * unit,
		Vector2(0, -1) * unit,
	};
}

Vector<Point2> TileSet::_get_isometric_corner_or_side_terrain_peering_bit_polygon(
	Vector2i p_size, TileSet::CellNeighbor p_bit)
{
	Vector2 unit = Vector2(p_size) / 6.0;
	Vector<Vector2> polygon;
	switch (p_bit) {
	case TileSet::CELL_NEIGHBOR_RIGHT_CORNER:
		polygon.push_back(Vector2(1, 0) * unit);
		polygon.push_back(Vector2(2, -1) * unit);
		polygon.push_back(Vector2(3, 0) * unit);
		polygon.push_back(Vector2(2, 1) * unit);
		break;
	case TileSet::CELL_NEIGHBOR_BOTTOM_RIGHT_SIDE:
		polygon.push_back(Vector2(0, 1) * unit);
		polygon.push_back(Vector2(1, 2) * unit);
		polygon.push_back(Vector2(2, 1) * unit);
		polygon.push_back(Vector2(1, 0) * unit);
		break;
	case TileSet::CELL_NEIGHBOR_BOTTOM_CORNER:
		polygon.push_back(Vector2(0, 1) * unit);
		polygon.push_back(Vector2(-1, 2) * unit);
		polygon.push_back(Vector2(0, 3) * unit);
		polygon.push_back(Vector2(1, 2) * unit);
		break;
	case TileSet::CELL_NEIGHBOR_BOTTOM_LEFT_SIDE:
		polygon.push_back(Vector2(0, 1) * unit);
		polygon.push_back(Vector2(-1, 2) * unit);
		polygon.push_back(Vector2(-2, 1) * unit);
		polygon.push_back(Vector2(-1, 0) * unit);
		break;
	case TileSet::CELL_NEIGHBOR_LEFT_CORNER:
		polygon.push_back(Vector2(-1, 0) * unit);
		polygon.push_back(Vector2(-2, -1) * unit);
		polygon.push_back(Vector2(-3, 0) * unit);
		polygon.push_back(Vector2(-2, 1) * unit);
		break;
	case TileSet::CELL_NEIGHBOR_TOP_LEFT_SIDE:
		polygon.push_back(Vector2(0, -1) * unit);
		polygon.push_back(Vector2(-1, -2) * unit);
		polygon.push_back(Vector2(-2, -1) * unit);
		polygon.push_back(Vector2(-1, 0) * unit);
		break;
	case TileSet::CELL_NEIGHBOR_TOP_CORNER:
		polygon.push_back(Vector2(0, -1) * unit);
		polygon.push_back(Vector2(-1, -2) * unit);
		polygon.push_back(Vector2(0, -3) * unit);
		polygon.push_back(Vector2(1, -2) * unit);
		break;
	case TileSet::CELL_NEIGHBOR_TOP_RIGHT_SIDE:
		polygon.push_back(Vector2(0, -1) * unit);
		polygon.push_back(Vector2(1, -2) * unit);
		polygon.push_back(Vector2(2, -1) * unit);
		polygon.push_back(Vector2(1, 0) * unit);
		break;
	default:
		break;
	}
	return polygon;
}

Vector<Point2> TileSet::_get_isometric_corner_terrain_peering_bit_polygon(
	Vector2i p_size, TileSet::CellNeighbor p_bit)
{
	Vector2 unit = Vector2(p_size) / 6.0;
	Vector<Vector2> polygon;
	switch (p_bit) {
	case TileSet::CELL_NEIGHBOR_RIGHT_CORNER:
		polygon.push_back(Vector2(0.5, -0.5) * unit);
		polygon.push_back(Vector2(1.5, -1.5) * unit);
		polygon.push_back(Vector2(3, 0) * unit);
		polygon.push_back(Vector2(1.5, 1.5) * unit);
		polygon.push_back(Vector2(0.5, 0.5) * unit);
		polygon.push_back(Vector2(1, 0) * unit);
		break;
	case TileSet::CELL_NEIGHBOR_BOTTOM_CORNER:
		polygon.push_back(Vector2(-0.5, 0.5) * unit);
		polygon.push_back(Vector2(-1.5, 1.5) * unit);
		polygon.push_back(Vector2(0, 3) * unit);
		polygon.push_back(Vector2(1.5, 1.5) * unit);
		polygon.push_back(Vector2(0.5, 0.5) * unit);
		polygon.push_back(Vector2(0, 1) * unit);
		break;
	case TileSet::CELL_NEIGHBOR_LEFT_CORNER:
		polygon.push_back(Vector2(-0.5, -0.5) * unit);
		polygon.push_back(Vector2(-1.5, -1.5) * unit);
		polygon.push_back(Vector2(-3, 0) * unit);
		polygon.push_back(Vector2(-1.5, 1.5) * unit);
		polygon.push_back(Vector2(-0.5, 0.5) * unit);
		polygon.push_back(Vector2(-1, 0) * unit);
		break;
	case TileSet::CELL_NEIGHBOR_TOP_CORNER:
		polygon.push_back(Vector2(-0.5, -0.5) * unit);
		polygon.push_back(Vector2(-1.5, -1.5) * unit);
		polygon.push_back(Vector2(0, -3) * unit);
		polygon.push_back(Vector2(1.5, -1.5) * unit);
		polygon.push_back(Vector2(0.5, -0.5) * unit);
		polygon.push_back(Vector2(0, -1) * unit);
		break;
	default:
		break;
	}
	return polygon;
}

Vector<Point2> TileSet::_get_isometric_side_terrain_peering_bit_polygon(
	Vector2i p_size, TileSet::CellNeighbor p_bit)
{
	Vector2 unit = Vector2(p_size) / 6.0;
	Vector<Vector2> polygon;
	switch (p_bit) {
	case TileSet::CELL_NEIGHBOR_BOTTOM_RIGHT_SIDE:
		polygon.push_back(Vector2(1, 0) * unit);
		polygon.push_back(Vector2(3, 0) * unit);
		polygon.push_back(Vector2(0, 3) * unit);
		polygon.push_back(Vector2(0, 1) * unit);
		break;
	case TileSet::CELL_NEIGHBOR_BOTTOM_LEFT_SIDE:
		polygon.push_back(Vector2(-1, 0) * unit);
		polygon.push_back(Vector2(-3, 0) * unit);
		polygon.push_back(Vector2(0, 3) * unit);
		polygon.push_back(Vector2(0, 1) * unit);
		break;
	case TileSet::CELL_NEIGHBOR_TOP_LEFT_SIDE:
		polygon.push_back(Vector2(-1, 0) * unit);
		polygon.push_back(Vector2(-3, 0) * unit);
		polygon.push_back(Vector2(0, -3) * unit);
		polygon.push_back(Vector2(0, -1) * unit);
		break;
	case TileSet::CELL_NEIGHBOR_TOP_RIGHT_SIDE:
		polygon.push_back(Vector2(1, 0) * unit);
		polygon.push_back(Vector2(3, 0) * unit);
		polygon.push_back(Vector2(0, -3) * unit);
		polygon.push_back(Vector2(0, -1) * unit);
		break;
	default:
		break;
	}
	return polygon;
}

Vector<Point2> TileSet::_get_half_offset_terrain_polygon(
	Vector2i p_size, float p_overlap, TileSet::TileOffsetAxis p_offset_axis)
{
	Vector2 unit = Vector2(p_size) / 6.0;
	if (p_offset_axis == TileSet::TILE_OFFSET_AXIS_HORIZONTAL) {
		return {
			Vector2(1, 1.0 - p_overlap * 2.0) * unit,
			Vector2(0, 1) * unit,
			Vector2(-1, 1.0 - p_overlap * 2.0) * unit,
			Vector2(-1, -1.0 + p_overlap * 2.0) * unit,
			Vector2(0, -1) * unit,
			Vector2(1, -1.0 + p_overlap * 2.0) * unit,
		};
	}
	else {
		return {
			Vector2(1, 0) * unit,
			Vector2(1.0 - p_overlap * 2.0, -1) * unit,
			Vector2(-1.0 + p_overlap * 2.0, -1) * unit,
			Vector2(-1, 0) * unit,
			Vector2(-1.0 + p_overlap * 2.0, 1) * unit,
			Vector2(1.0 - p_overlap * 2.0, 1) * unit,
		};
	}
}

Vector<Point2> TileSet::_get_half_offset_corner_or_side_terrain_peering_bit_polygon(Vector2i p_size,
	float p_overlap, TileSet::TileOffsetAxis p_offset_axis, TileSet::CellNeighbor p_bit)
{
	Vector<Vector2> point_list = {Vector2(3, (3.0 * (1.0 - p_overlap * 2.0)) / 2.0),
		Vector2(3, 3.0 * (1.0 - p_overlap * 2.0)),
		Vector2(2, 3.0 * (1.0 - (p_overlap * 2.0) * 2.0 / 3.0)), Vector2(1, 3.0 - p_overlap * 2.0),
		Vector2(0, 3), Vector2(-1, 3.0 - p_overlap * 2.0),
		Vector2(-2, 3.0 * (1.0 - (p_overlap * 2.0) * 2.0 / 3.0)),
		Vector2(-3, 3.0 * (1.0 - p_overlap * 2.0)),
		Vector2(-3, (3.0 * (1.0 - p_overlap * 2.0)) / 2.0),
		Vector2(-3, -(3.0 * (1.0 - p_overlap * 2.0)) / 2.0),
		Vector2(-3, -3.0 * (1.0 - p_overlap * 2.0)),
		Vector2(-2, -3.0 * (1.0 - (p_overlap * 2.0) * 2.0 / 3.0)),
		Vector2(-1, -(3.0 - p_overlap * 2.0)), Vector2(0, -3), Vector2(1, -(3.0 - p_overlap * 2.0)),
		Vector2(2, -3.0 * (1.0 - (p_overlap * 2.0) * 2.0 / 3.0)),
		Vector2(3, -3.0 * (1.0 - p_overlap * 2.0)),
		Vector2(3, -(3.0 * (1.0 - p_overlap * 2.0)) / 2.0)};

	Vector2 unit = Vector2(p_size) / 6.0;
	Vector<Vector2> polygon;
	if (p_offset_axis == TileSet::TILE_OFFSET_AXIS_HORIZONTAL) {
		for (int i = 0; i < point_list.size(); i++) {
			point_list.write[i] = point_list[i] * unit;
		}
		switch (p_bit) {
		case TileSet::CELL_NEIGHBOR_RIGHT_SIDE:
			polygon.push_back(point_list[17]);
			polygon.push_back(point_list[0]);
			break;
		case TileSet::CELL_NEIGHBOR_BOTTOM_RIGHT_CORNER:
			polygon.push_back(point_list[0]);
			polygon.push_back(point_list[1]);
			polygon.push_back(point_list[2]);
			break;
		case TileSet::CELL_NEIGHBOR_BOTTOM_RIGHT_SIDE:
			polygon.push_back(point_list[2]);
			polygon.push_back(point_list[3]);
			break;
		case TileSet::CELL_NEIGHBOR_BOTTOM_CORNER:
			polygon.push_back(point_list[3]);
			polygon.push_back(point_list[4]);
			polygon.push_back(point_list[5]);
			break;
		case TileSet::CELL_NEIGHBOR_BOTTOM_LEFT_SIDE:
			polygon.push_back(point_list[5]);
			polygon.push_back(point_list[6]);
			break;
		case TileSet::CELL_NEIGHBOR_BOTTOM_LEFT_CORNER:
			polygon.push_back(point_list[6]);
			polygon.push_back(point_list[7]);
			polygon.push_back(point_list[8]);
			break;
		case TileSet::CELL_NEIGHBOR_LEFT_SIDE:
			polygon.push_back(point_list[8]);
			polygon.push_back(point_list[9]);
			break;
		case TileSet::CELL_NEIGHBOR_TOP_LEFT_CORNER:
			polygon.push_back(point_list[9]);
			polygon.push_back(point_list[10]);
			polygon.push_back(point_list[11]);
			break;
		case TileSet::CELL_NEIGHBOR_TOP_LEFT_SIDE:
			polygon.push_back(point_list[11]);
			polygon.push_back(point_list[12]);
			break;
		case TileSet::CELL_NEIGHBOR_TOP_CORNER:
			polygon.push_back(point_list[12]);
			polygon.push_back(point_list[13]);
			polygon.push_back(point_list[14]);
			break;
		case TileSet::CELL_NEIGHBOR_TOP_RIGHT_SIDE:
			polygon.push_back(point_list[14]);
			polygon.push_back(point_list[15]);
			break;
		case TileSet::CELL_NEIGHBOR_TOP_RIGHT_CORNER:
			polygon.push_back(point_list[15]);
			polygon.push_back(point_list[16]);
			polygon.push_back(point_list[17]);
			break;
		default:
			break;
		}
	}
	else {
		for (int i = 0; i < point_list.size(); i++) {
			point_list.write[i] = Vector2(point_list[i].y, point_list[i].x) * unit;
		}
		switch (p_bit) {
		case TileSet::CELL_NEIGHBOR_RIGHT_CORNER:
			polygon.push_back(point_list[3]);
			polygon.push_back(point_list[4]);
			polygon.push_back(point_list[5]);
			break;
		case TileSet::CELL_NEIGHBOR_BOTTOM_RIGHT_SIDE:
			polygon.push_back(point_list[2]);
			polygon.push_back(point_list[3]);
			break;
		case TileSet::CELL_NEIGHBOR_BOTTOM_RIGHT_CORNER:
			polygon.push_back(point_list[0]);
			polygon.push_back(point_list[1]);
			polygon.push_back(point_list[2]);
			break;
		case TileSet::CELL_NEIGHBOR_BOTTOM_SIDE:
			polygon.push_back(point_list[17]);
			polygon.push_back(point_list[0]);
			break;
		case TileSet::CELL_NEIGHBOR_BOTTOM_LEFT_CORNER:
			polygon.push_back(point_list[15]);
			polygon.push_back(point_list[16]);
			polygon.push_back(point_list[17]);
			break;
		case TileSet::CELL_NEIGHBOR_BOTTOM_LEFT_SIDE:
			polygon.push_back(point_list[14]);
			polygon.push_back(point_list[15]);
			break;
		case TileSet::CELL_NEIGHBOR_LEFT_CORNER:
			polygon.push_back(point_list[12]);
			polygon.push_back(point_list[13]);
			polygon.push_back(point_list[14]);
			break;
		case TileSet::CELL_NEIGHBOR_TOP_LEFT_SIDE:
			polygon.push_back(point_list[11]);
			polygon.push_back(point_list[12]);
			break;
		case TileSet::CELL_NEIGHBOR_TOP_LEFT_CORNER:
			polygon.push_back(point_list[9]);
			polygon.push_back(point_list[10]);
			polygon.push_back(point_list[11]);
			break;
		case TileSet::CELL_NEIGHBOR_TOP_SIDE:
			polygon.push_back(point_list[8]);
			polygon.push_back(point_list[9]);
			break;
		case TileSet::CELL_NEIGHBOR_TOP_RIGHT_CORNER:
			polygon.push_back(point_list[6]);
			polygon.push_back(point_list[7]);
			polygon.push_back(point_list[8]);
			break;
		case TileSet::CELL_NEIGHBOR_TOP_RIGHT_SIDE:
			polygon.push_back(point_list[5]);
			polygon.push_back(point_list[6]);
			break;
		default:
			break;
		}
	}

	int half_polygon_size = polygon.size();
	for (int i = 0; i < half_polygon_size; i++) {
		polygon.push_back(polygon[half_polygon_size - 1 - i] / 3.0);
	}

	return polygon;
}

Vector<Point2> TileSet::_get_half_offset_corner_terrain_peering_bit_polygon(Vector2i p_size,
	float p_overlap, TileSet::TileOffsetAxis p_offset_axis, TileSet::CellNeighbor p_bit)
{
	Vector<Vector2> point_list = {Vector2(3, 0), Vector2(3, 3.0 * (1.0 - p_overlap * 2.0)),
		Vector2(1.5, (3.0 * (1.0 - p_overlap * 2.0) + 3.0) / 2.0), Vector2(0, 3),
		Vector2(-1.5, (3.0 * (1.0 - p_overlap * 2.0) + 3.0) / 2.0),
		Vector2(-3, 3.0 * (1.0 - p_overlap * 2.0)), Vector2(-3, 0),
		Vector2(-3, -3.0 * (1.0 - p_overlap * 2.0)),
		Vector2(-1.5, -(3.0 * (1.0 - p_overlap * 2.0) + 3.0) / 2.0), Vector2(0, -3),
		Vector2(1.5, -(3.0 * (1.0 - p_overlap * 2.0) + 3.0) / 2.0),
		Vector2(3, -3.0 * (1.0 - p_overlap * 2.0))};

	Vector2 unit = Vector2(p_size) / 6.0;
	Vector<Vector2> polygon;
	if (p_offset_axis == TileSet::TILE_OFFSET_AXIS_HORIZONTAL) {
		for (int i = 0; i < point_list.size(); i++) {
			point_list.write[i] = point_list[i] * unit;
		}
		switch (p_bit) {
		case TileSet::CELL_NEIGHBOR_BOTTOM_RIGHT_CORNER:
			polygon.push_back(point_list[0]);
			polygon.push_back(point_list[1]);
			polygon.push_back(point_list[2]);
			break;
		case TileSet::CELL_NEIGHBOR_BOTTOM_CORNER:
			polygon.push_back(point_list[2]);
			polygon.push_back(point_list[3]);
			polygon.push_back(point_list[4]);
			break;
		case TileSet::CELL_NEIGHBOR_BOTTOM_LEFT_CORNER:
			polygon.push_back(point_list[4]);
			polygon.push_back(point_list[5]);
			polygon.push_back(point_list[6]);
			break;
		case TileSet::CELL_NEIGHBOR_TOP_LEFT_CORNER:
			polygon.push_back(point_list[6]);
			polygon.push_back(point_list[7]);
			polygon.push_back(point_list[8]);
			break;
		case TileSet::CELL_NEIGHBOR_TOP_CORNER:
			polygon.push_back(point_list[8]);
			polygon.push_back(point_list[9]);
			polygon.push_back(point_list[10]);
			break;
		case TileSet::CELL_NEIGHBOR_TOP_RIGHT_CORNER:
			polygon.push_back(point_list[10]);
			polygon.push_back(point_list[11]);
			polygon.push_back(point_list[0]);
			break;
		default:
			break;
		}
	}
	else {
		for (int i = 0; i < point_list.size(); i++) {
			point_list.write[i] = Vector2(point_list[i].y, point_list[i].x) * unit;
		}
		switch (p_bit) {
		case TileSet::CELL_NEIGHBOR_RIGHT_CORNER:
			polygon.push_back(point_list[2]);
			polygon.push_back(point_list[3]);
			polygon.push_back(point_list[4]);
			break;
		case TileSet::CELL_NEIGHBOR_BOTTOM_RIGHT_CORNER:
			polygon.push_back(point_list[0]);
			polygon.push_back(point_list[1]);
			polygon.push_back(point_list[2]);
			break;
		case TileSet::CELL_NEIGHBOR_BOTTOM_LEFT_CORNER:
			polygon.push_back(point_list[10]);
			polygon.push_back(point_list[11]);
			polygon.push_back(point_list[0]);
			break;
		case TileSet::CELL_NEIGHBOR_LEFT_CORNER:
			polygon.push_back(point_list[8]);
			polygon.push_back(point_list[9]);
			polygon.push_back(point_list[10]);
			break;
		case TileSet::CELL_NEIGHBOR_TOP_LEFT_CORNER:
			polygon.push_back(point_list[6]);
			polygon.push_back(point_list[7]);
			polygon.push_back(point_list[8]);
			break;
		case TileSet::CELL_NEIGHBOR_TOP_RIGHT_CORNER:
			polygon.push_back(point_list[4]);
			polygon.push_back(point_list[5]);
			polygon.push_back(point_list[6]);
			break;
		default:
			break;
		}
	}

	int half_polygon_size = polygon.size();
	for (int i = 0; i < half_polygon_size; i++) {
		polygon.push_back(polygon[half_polygon_size - 1 - i] / 3.0);
	}

	return polygon;
}

Vector<Point2> TileSet::_get_half_offset_side_terrain_peering_bit_polygon(Vector2i p_size,
	float p_overlap, TileSet::TileOffsetAxis p_offset_axis, TileSet::CellNeighbor p_bit)
{
	Vector<Vector2> point_list = {Vector2(3, 3.0 * (1.0 - p_overlap * 2.0)), Vector2(0, 3),
		Vector2(-3, 3.0 * (1.0 - p_overlap * 2.0)), Vector2(-3, -3.0 * (1.0 - p_overlap * 2.0)),
		Vector2(0, -3), Vector2(3, -3.0 * (1.0 - p_overlap * 2.0))};

	Vector2 unit = Vector2(p_size) / 6.0;
	Vector<Vector2> polygon;
	if (p_offset_axis == TileSet::TILE_OFFSET_AXIS_HORIZONTAL) {
		for (int i = 0; i < point_list.size(); i++) {
			point_list.write[i] = point_list[i] * unit;
		}
		switch (p_bit) {
		case TileSet::CELL_NEIGHBOR_RIGHT_SIDE:
			polygon.push_back(point_list[5]);
			polygon.push_back(point_list[0]);
			break;
		case TileSet::CELL_NEIGHBOR_BOTTOM_RIGHT_SIDE:
			polygon.push_back(point_list[0]);
			polygon.push_back(point_list[1]);
			break;
		case TileSet::CELL_NEIGHBOR_BOTTOM_LEFT_SIDE:
			polygon.push_back(point_list[1]);
			polygon.push_back(point_list[2]);
			break;
		case TileSet::CELL_NEIGHBOR_LEFT_SIDE:
			polygon.push_back(point_list[2]);
			polygon.push_back(point_list[3]);
			break;
		case TileSet::CELL_NEIGHBOR_TOP_LEFT_SIDE:
			polygon.push_back(point_list[3]);
			polygon.push_back(point_list[4]);
			break;
		case TileSet::CELL_NEIGHBOR_TOP_RIGHT_SIDE:
			polygon.push_back(point_list[4]);
			polygon.push_back(point_list[5]);
			break;
		default:
			break;
		}
	}
	else {
		for (int i = 0; i < point_list.size(); i++) {
			point_list.write[i] = Vector2(point_list[i].y, point_list[i].x) * unit;
		}
		switch (p_bit) {
		case TileSet::CELL_NEIGHBOR_BOTTOM_RIGHT_SIDE:
			polygon.push_back(point_list[0]);
			polygon.push_back(point_list[1]);
			break;
		case TileSet::CELL_NEIGHBOR_BOTTOM_SIDE:
			polygon.push_back(point_list[5]);
			polygon.push_back(point_list[0]);
			break;
		case TileSet::CELL_NEIGHBOR_BOTTOM_LEFT_SIDE:
			polygon.push_back(point_list[4]);
			polygon.push_back(point_list[5]);
			break;
		case TileSet::CELL_NEIGHBOR_TOP_LEFT_SIDE:
			polygon.push_back(point_list[3]);
			polygon.push_back(point_list[4]);
			break;
		case TileSet::CELL_NEIGHBOR_TOP_SIDE:
			polygon.push_back(point_list[2]);
			polygon.push_back(point_list[3]);
			break;
		case TileSet::CELL_NEIGHBOR_TOP_RIGHT_SIDE:
			polygon.push_back(point_list[1]);
			polygon.push_back(point_list[2]);
			break;
		default:
			break;
		}
	}

	int half_polygon_size = polygon.size();
	for (int i = 0; i < half_polygon_size; i++) {
		polygon.push_back(polygon[half_polygon_size - 1 - i] / 3.0);
	}

	return polygon;
}

Vector2i TileSet::transform_coords_layout(const Vector2i& p_coords,
	TileSet::TileOffsetAxis p_offset_axis, TileSet::TileLayout p_from_layout,
	TileSet::TileLayout p_to_layout)
{
	// Transform to stacked layout.
	Vector2i output = p_coords;
	if (p_offset_axis == TileSet::TILE_OFFSET_AXIS_VERTICAL) {
		SWAP(output.x, output.y);
	}
	switch (p_from_layout) {
	case TileSet::TILE_LAYOUT_STACKED:
		break;
	case TileSet::TILE_LAYOUT_STACKED_OFFSET:
		if (output.y % 2) {
			output.x -= 1;
		}
		break;
	case TileSet::TILE_LAYOUT_STAIRS_RIGHT:
	case TileSet::TILE_LAYOUT_STAIRS_DOWN:
		if ((p_from_layout == TileSet::TILE_LAYOUT_STAIRS_RIGHT) ^
			(p_offset_axis == TileSet::TILE_OFFSET_AXIS_VERTICAL)) {
			if (output.y < 0 && bool(output.y % 2)) {
				output = Vector2i(output.x + output.y / 2 - 1, output.y);
			}
			else {
				output = Vector2i(output.x + output.y / 2, output.y);
			}
		}
		else {
			if (output.x < 0 && bool(output.x % 2)) {
				output = Vector2i(output.x / 2 - 1, output.x + output.y * 2);
			}
			else {
				output = Vector2i(output.x / 2, output.x + output.y * 2);
			}
		}
		break;
	case TileSet::TILE_LAYOUT_DIAMOND_RIGHT:
	case TileSet::TILE_LAYOUT_DIAMOND_DOWN:
		if ((p_from_layout == TileSet::TILE_LAYOUT_DIAMOND_RIGHT) ^
			(p_offset_axis == TileSet::TILE_OFFSET_AXIS_VERTICAL)) {
			if ((output.x + output.y) < 0 && (output.x - output.y) % 2) {
				output = Vector2i((output.x + output.y) / 2 - 1, output.y - output.x);
			}
			else {
				output = Vector2i((output.x + output.y) / 2, -output.x + output.y);
			}
		}
		else {
			if ((output.x - output.y) < 0 && (output.x + output.y) % 2) {
				output = Vector2i((output.x - output.y) / 2 - 1, output.x + output.y);
			}
			else {
				output = Vector2i((output.x - output.y) / 2, output.x + output.y);
			}
		}
		break;
	}

	switch (p_to_layout) {
	case TileSet::TILE_LAYOUT_STACKED:
		break;
	case TileSet::TILE_LAYOUT_STACKED_OFFSET:
		if (output.y % 2) {
			output.x += 1;
		}
		break;
	case TileSet::TILE_LAYOUT_STAIRS_RIGHT:
	case TileSet::TILE_LAYOUT_STAIRS_DOWN:
		if ((p_to_layout == TileSet::TILE_LAYOUT_STAIRS_RIGHT) ^
			(p_offset_axis == TileSet::TILE_OFFSET_AXIS_VERTICAL)) {
			if (output.y < 0 && (output.y % 2)) {
				output = Vector2i(output.x - output.y / 2 + 1, output.y);
			}
			else {
				output = Vector2i(output.x - output.y / 2, output.y);
			}
		}
		else {
			if (output.y % 2) {
				if (output.y < 0) {
					output = Vector2i(2 * output.x + 1, -output.x + output.y / 2 - 1);
				}
				else {
					output = Vector2i(2 * output.x + 1, -output.x + output.y / 2);
				}
			}
			else {
				output = Vector2i(2 * output.x, -output.x + output.y / 2);
			}
		}
		break;
	case TileSet::TILE_LAYOUT_DIAMOND_RIGHT:
	case TileSet::TILE_LAYOUT_DIAMOND_DOWN:
		if ((p_to_layout == TileSet::TILE_LAYOUT_DIAMOND_RIGHT) ^
			(p_offset_axis == TileSet::TILE_OFFSET_AXIS_VERTICAL)) {
			if (output.y % 2) {
				if (output.y > 0) {
					output = Vector2i(output.x - output.y / 2, output.x + output.y / 2 + 1);
				}
				else {
					output = Vector2i(output.x - output.y / 2 + 1, output.x + output.y / 2);
				}
			}
			else {
				output = Vector2i(output.x - output.y / 2, output.x + output.y / 2);
			}
		}
		else {
			if (output.y % 2) {
				if (output.y < 0) {
					output = Vector2i(output.x + output.y / 2, -output.x + output.y / 2 - 1);
				}
				else {
					output = Vector2i(output.x + output.y / 2 + 1, -output.x + output.y / 2);
				}
			}
			else {
				output = Vector2i(output.x + output.y / 2, -output.x + output.y / 2);
			}
		}
		break;
	}

	if (p_offset_axis == TileSet::TILE_OFFSET_AXIS_VERTICAL) {
		SWAP(output.x, output.y);
	}

	return output;
}

void TileSet::reset_state() {}

TileSet::TileSet()
{
	// Instantiate the tile meshes.
	tile_lines_mesh.instantiate();
	tile_filled_mesh.instantiate();
}

TileSet::~TileSet()
{
	while (!source_ids.is_empty()) {
		remove_source(source_ids[0]);
	}
}

void TileSet::remove_source(int p_source_id) {}

// ---------------------------------------------------------------------------
// TileSetSource
// ---------------------------------------------------------------------------

const Vector2i TileSetSource::INVALID_ATLAS_COORDS = Vector2i(-1, -1);
const int TileSetSource::INVALID_TILE_ALTERNATIVE = -1;

TileSetSource::TileSetSource(Kind p_kind) : kind(p_kind)
{
	if (kind == KIND_ATLAS) {
		atlas_data = memnew(AtlasData);
	}
	else {
		scenes_data = memnew(ScenesCollectionData);
	}
}

TileSetSource::~TileSetSource()
{
	if (atlas_data) {
		for (KeyValue<Vector2i, TileAlternativesData>& E_alternatives : atlas_data->tiles) {
			for (KeyValue<int, TileData*>& E_tile_data : E_alternatives.value.alternatives) {
				memdelete(E_tile_data.value);
			}
		}
		memdelete(atlas_data);
		atlas_data = nullptr;
	}
	if (scenes_data) {
		memdelete(scenes_data);
		scenes_data = nullptr;
	}
}

void TileSetSource::set_tile_set(const TileSet* p_tile_set)
{
	tile_set = p_tile_set;

	if (kind == KIND_ATLAS && atlas_data) {
		for (KeyValue<Vector2i, TileAlternativesData>& E_tile : atlas_data->tiles) {
			for (KeyValue<int, TileData*>& E_alternative : E_tile.value.alternatives) {
				E_alternative.value->set_tile_set(tile_set);
			}
		}
	}
}

TileSet* TileSetSource::get_tile_set() const { return const_cast<TileSet*>(tile_set); }

void TileSetSource::notify_tile_data_properties_should_change()
{
	if (kind == KIND_ATLAS && atlas_data) {
		for (KeyValue<Vector2i, TileAlternativesData>& E_tile : atlas_data->tiles) {
			for (KeyValue<int, TileData*>& E_alternative : E_tile.value.alternatives) {
				E_alternative.value->notify_tile_data_properties_should_change();
			}
		}
	}
}

void TileSetSource::add_occlusion_layer(int p_to_pos)
{
	if (kind == KIND_ATLAS && atlas_data) {
		for (KeyValue<Vector2i, TileAlternativesData>& E_tile : atlas_data->tiles) {
			for (KeyValue<int, TileData*>& E_alternative : E_tile.value.alternatives) {
				E_alternative.value->add_occlusion_layer(p_to_pos);
			}
		}
	}
}

void TileSetSource::move_occlusion_layer(int p_from_index, int p_to_pos)
{
	if (kind == KIND_ATLAS && atlas_data) {
		for (KeyValue<Vector2i, TileAlternativesData>& E_tile : atlas_data->tiles) {
			for (KeyValue<int, TileData*>& E_alternative : E_tile.value.alternatives) {
				E_alternative.value->move_occlusion_layer(p_from_index, p_to_pos);
			}
		}
	}
}

void TileSetSource::remove_occlusion_layer(int p_index)
{
	if (kind == KIND_ATLAS && atlas_data) {
		for (KeyValue<Vector2i, TileAlternativesData>& E_tile : atlas_data->tiles) {
			for (KeyValue<int, TileData*>& E_alternative : E_tile.value.alternatives) {
				E_alternative.value->remove_occlusion_layer(p_index);
			}
		}
	}
}

void TileSetSource::add_physics_layer(int p_to_pos)
{
#ifndef PHYSICS_2D_DISABLED
	if (kind == KIND_ATLAS && atlas_data) {
		for (KeyValue<Vector2i, TileAlternativesData>& E_tile : atlas_data->tiles) {
			for (KeyValue<int, TileData*>& E_alternative : E_tile.value.alternatives) {
				E_alternative.value->add_physics_layer(p_to_pos);
			}
		}
	}
#endif // PHYSICS_2D_DISABLED
}

void TileSetSource::move_physics_layer(int p_from_index, int p_to_pos)
{
#ifndef PHYSICS_2D_DISABLED
	if (kind == KIND_ATLAS && atlas_data) {
		for (KeyValue<Vector2i, TileAlternativesData>& E_tile : atlas_data->tiles) {
			for (KeyValue<int, TileData*>& E_alternative : E_tile.value.alternatives) {
				E_alternative.value->move_physics_layer(p_from_index, p_to_pos);
			}
		}
	}
#endif // PHYSICS_2D_DISABLED
}

void TileSetSource::remove_physics_layer(int p_index)
{
#ifndef PHYSICS_2D_DISABLED
	if (kind == KIND_ATLAS && atlas_data) {
		for (KeyValue<Vector2i, TileAlternativesData>& E_tile : atlas_data->tiles) {
			for (KeyValue<int, TileData*>& E_alternative : E_tile.value.alternatives) {
				E_alternative.value->remove_physics_layer(p_index);
			}
		}
	}
#endif // PHYSICS_2D_DISABLED
}

void TileSetSource::add_terrain_set(int p_to_pos)
{
	if (kind == KIND_ATLAS && atlas_data) {
		for (KeyValue<Vector2i, TileAlternativesData>& E_tile : atlas_data->tiles) {
			for (KeyValue<int, TileData*>& E_alternative : E_tile.value.alternatives) {
				E_alternative.value->add_terrain_set(p_to_pos);
			}
		}
	}
}

void TileSetSource::move_terrain_set(int p_from_index, int p_to_pos)
{
	if (kind == KIND_ATLAS && atlas_data) {
		for (KeyValue<Vector2i, TileAlternativesData>& E_tile : atlas_data->tiles) {
			for (KeyValue<int, TileData*>& E_alternative : E_tile.value.alternatives) {
				E_alternative.value->move_terrain_set(p_from_index, p_to_pos);
			}
		}
	}
}

void TileSetSource::remove_terrain_set(int p_index)
{
	if (kind == KIND_ATLAS && atlas_data) {
		for (KeyValue<Vector2i, TileAlternativesData>& E_tile : atlas_data->tiles) {
			for (KeyValue<int, TileData*>& E_alternative : E_tile.value.alternatives) {
				E_alternative.value->remove_terrain_set(p_index);
			}
		}
	}
}

void TileSetSource::add_terrain(int p_terrain_set, int p_to_pos)
{
	if (kind == KIND_ATLAS && atlas_data) {
		for (KeyValue<Vector2i, TileAlternativesData>& E_tile : atlas_data->tiles) {
			for (KeyValue<int, TileData*>& E_alternative : E_tile.value.alternatives) {
				E_alternative.value->add_terrain(p_terrain_set, p_to_pos);
			}
		}
	}
}

void TileSetSource::move_terrain(int p_terrain_set, int p_from_index, int p_to_pos)
{
	if (kind == KIND_ATLAS && atlas_data) {
		for (KeyValue<Vector2i, TileAlternativesData>& E_tile : atlas_data->tiles) {
			for (KeyValue<int, TileData*>& E_alternative : E_tile.value.alternatives) {
				E_alternative.value->move_terrain(p_terrain_set, p_from_index, p_to_pos);
			}
		}
	}
}

void TileSetSource::remove_terrain(int p_terrain_set, int p_index)
{
	if (kind == KIND_ATLAS && atlas_data) {
		for (KeyValue<Vector2i, TileAlternativesData>& E_tile : atlas_data->tiles) {
			for (KeyValue<int, TileData*>& E_alternative : E_tile.value.alternatives) {
				E_alternative.value->remove_terrain(p_terrain_set, p_index);
			}
		}
	}
}

void TileSetSource::add_navigation_layer(int p_to_pos)
{
#ifndef NAVIGATION_2D_DISABLED
	if (kind == KIND_ATLAS && atlas_data) {
		for (KeyValue<Vector2i, TileAlternativesData>& E_tile : atlas_data->tiles) {
			for (KeyValue<int, TileData*>& E_alternative : E_tile.value.alternatives) {
				E_alternative.value->add_navigation_layer(p_to_pos);
			}
		}
	}
#endif // NAVIGATION_2D_DISABLED
}

void TileSetSource::move_navigation_layer(int p_from_index, int p_to_pos)
{
#ifndef NAVIGATION_2D_DISABLED
	if (kind == KIND_ATLAS && atlas_data) {
		for (KeyValue<Vector2i, TileAlternativesData>& E_tile : atlas_data->tiles) {
			for (KeyValue<int, TileData*>& E_alternative : E_tile.value.alternatives) {
				E_alternative.value->move_navigation_layer(p_from_index, p_to_pos);
			}
		}
	}
#endif // NAVIGATION_2D_DISABLED
}

void TileSetSource::remove_navigation_layer(int p_index)
{
#ifndef NAVIGATION_2D_DISABLED
	if (kind == KIND_ATLAS && atlas_data) {
		for (KeyValue<Vector2i, TileAlternativesData>& E_tile : atlas_data->tiles) {
			for (KeyValue<int, TileData*>& E_alternative : E_tile.value.alternatives) {
				E_alternative.value->remove_navigation_layer(p_index);
			}
		}
	}
#endif // NAVIGATION_2D_DISABLED
}

void TileSetSource::add_custom_data_layer(int p_to_pos)
{
	if (kind == KIND_ATLAS && atlas_data) {
		for (KeyValue<Vector2i, TileAlternativesData>& E_tile : atlas_data->tiles) {
			for (KeyValue<int, TileData*>& E_alternative : E_tile.value.alternatives) {
				E_alternative.value->add_custom_data_layer(p_to_pos);
			}
		}
	}
}

void TileSetSource::move_custom_data_layer(int p_from_index, int p_to_pos)
{
	if (kind == KIND_ATLAS && atlas_data) {
		for (KeyValue<Vector2i, TileAlternativesData>& E_tile : atlas_data->tiles) {
			for (KeyValue<int, TileData*>& E_alternative : E_tile.value.alternatives) {
				E_alternative.value->move_custom_data_layer(p_from_index, p_to_pos);
			}
		}
	}
}

void TileSetSource::remove_custom_data_layer(int p_index)
{
	if (kind == KIND_ATLAS && atlas_data) {
		for (KeyValue<Vector2i, TileAlternativesData>& E_tile : atlas_data->tiles) {
			for (KeyValue<int, TileData*>& E_alternative : E_tile.value.alternatives) {
				E_alternative.value->remove_custom_data_layer(p_index);
			}
		}
	}
}

void TileSetSource::reset_state()
{
	tile_set = nullptr;

	if (kind == KIND_ATLAS && atlas_data) {
		for (KeyValue<Vector2i, TileAlternativesData>& E_tile : atlas_data->tiles) {
			for (const KeyValue<int, TileData*>& E_tile_data : E_tile.value.alternatives) {
				memdelete(E_tile_data.value);
			}
		}
		atlas_data->coords_mapping_cache.clear();
		atlas_data->tiles.clear();
		atlas_data->tiles_ids.clear();
		_queue_update_padded_texture();
	}
}

Ref<Texture2D> TileSetSource::get_texture() const
{
	return atlas_data ? atlas_data->texture : Ref<Texture2D>();
}

void TileSetSource::set_margins(Vector2i p_margins)
{
	ERR_FAIL_NULL(atlas_data);
	if (p_margins.x < 0 || p_margins.y < 0) {
		WARN_PRINT("Atlas source margins should be positive.");
		atlas_data->margins = p_margins.maxi(0);
	}
	else {
		atlas_data->margins = p_margins;
	}

	_queue_update_padded_texture();
	emit_changed();
}

Vector2i TileSetSource::get_margins() const
{
	return atlas_data ? atlas_data->margins : Vector2i();
}

void TileSetSource::set_separation(Vector2i p_separation)
{
	ERR_FAIL_NULL(atlas_data);
	if (p_separation.x < 0 || p_separation.y < 0) {
		WARN_PRINT("Atlas source separation should be positive.");
		atlas_data->separation = p_separation.maxi(0);
	}
	else {
		atlas_data->separation = p_separation;
	}

	_queue_update_padded_texture();
	emit_changed();
}

Vector2i TileSetSource::get_separation() const
{
	return atlas_data ? atlas_data->separation : Vector2i();
}

void TileSetSource::set_texture_region_size(Vector2i p_tile_size)
{
	ERR_FAIL_NULL(atlas_data);
	if (p_tile_size.x <= 0 || p_tile_size.y <= 0) {
		WARN_PRINT("Atlas source tile_size should be strictly positive.");
		atlas_data->texture_region_size = p_tile_size.maxi(1);
	}
	else {
		atlas_data->texture_region_size = p_tile_size;
	}

	_queue_update_padded_texture();
	emit_changed();
}

Vector2i TileSetSource::get_texture_region_size() const
{
	return atlas_data ? atlas_data->texture_region_size : Size2i(16, 16);
}

void TileSetSource::set_use_texture_padding(bool p_use_padding)
{
	ERR_FAIL_NULL(atlas_data);
	if (atlas_data->use_texture_padding == p_use_padding) {
		return;
	}
	atlas_data->use_texture_padding = p_use_padding;
	_queue_update_padded_texture();
	emit_changed();
}

bool TileSetSource::get_use_texture_padding() const
{
	return atlas_data ? atlas_data->use_texture_padding : true;
}

Vector2i TileSetSource::get_atlas_grid_size() const
{
	ERR_FAIL_NULL_V(atlas_data, Vector2i());
	Ref<Texture2D> txt = get_texture();
	if (txt.is_null()) {
		return Vector2i();
	}

	ERR_FAIL_COND_V(
		atlas_data->texture_region_size.x <= 0 || atlas_data->texture_region_size.y <= 0,
		Vector2i());

	Size2i valid_area = txt->get_size() - atlas_data->margins;

	Size2i grid_size;
	if (valid_area.x >= atlas_data->texture_region_size.x &&
		valid_area.y >= atlas_data->texture_region_size.y) {
		valid_area -= atlas_data->texture_region_size;
		grid_size = Size2i(1, 1) +
					valid_area / (atlas_data->texture_region_size + atlas_data->separation);
	}
	return grid_size;
}

void TileSetSource::remove_tile(Vector2i p_atlas_coords)
{
	ERR_FAIL_NULL(atlas_data);
	ERR_FAIL_COND_MSG(!atlas_data->tiles.has(p_atlas_coords),
		vformat("TileSetAtlasSource has no tile at %s.", String(p_atlas_coords)));

	_clear_coords_mapping_cache(p_atlas_coords);

	for (const KeyValue<int, TileData*>& E_tile_data :
		atlas_data->tiles[p_atlas_coords].alternatives) {
		memdelete(E_tile_data.value);
	}

	atlas_data->tiles.erase(p_atlas_coords);
	atlas_data->tiles_ids.erase(p_atlas_coords);
	atlas_data->tiles_ids.sort();

	_queue_update_padded_texture();
	_try_emit_changed();
}

bool TileSetSource::has_tile(Vector2i p_atlas_coords) const
{
	if (kind == KIND_SCENES_COLLECTION) {
		return p_atlas_coords == Vector2i();
	}
	return atlas_data && atlas_data->tiles.has(p_atlas_coords);
}

Vector2i TileSetSource::get_tile_at_coords(Vector2i p_atlas_coords) const
{
	if (!atlas_data || !atlas_data->coords_mapping_cache.has(p_atlas_coords)) {
		return INVALID_ATLAS_COORDS;
	}
	return atlas_data->coords_mapping_cache[p_atlas_coords];
}

void TileSetSource::set_tile_animation_columns(
	const Vector2i p_atlas_coords, int p_frame_columns)
{
	ERR_FAIL_NULL(atlas_data);
	ERR_FAIL_COND_MSG(!atlas_data->tiles.has(p_atlas_coords),
		vformat("TileSetAtlasSource has no tile at %s.", Vector2i(p_atlas_coords)));
	ERR_FAIL_COND(p_frame_columns < 0);

	TileAlternativesData& tad = atlas_data->tiles[p_atlas_coords];
	bool room_for_tile = has_room_for_tile(p_atlas_coords, tad.size_in_atlas, p_frame_columns,
		tad.animation_separation, tad.animation_frames_durations.size(), p_atlas_coords);
	ERR_FAIL_COND_MSG(!room_for_tile, "Cannot set animation columns count, tiles are already "
									  "present in the space the tile would cover.");

	_clear_coords_mapping_cache(p_atlas_coords);
	atlas_data->tiles[p_atlas_coords].animation_columns = p_frame_columns;
	_create_coords_mapping_cache(p_atlas_coords);
	_queue_update_padded_texture();
	_try_emit_changed();
}

int TileSetSource::get_tile_animation_columns(const Vector2i p_atlas_coords) const
{
	ERR_FAIL_NULL_V(atlas_data, 1);
	ERR_FAIL_COND_V_MSG(!atlas_data->tiles.has(p_atlas_coords), 1,
		vformat("TileSetAtlasSource has no tile at %s.", Vector2i(p_atlas_coords)));
	return atlas_data->tiles[p_atlas_coords].animation_columns;
}

void TileSetSource::set_tile_animation_separation(
	const Vector2i p_atlas_coords, const Vector2i p_separation)
{
	ERR_FAIL_NULL(atlas_data);
	ERR_FAIL_COND_MSG(!atlas_data->tiles.has(p_atlas_coords),
		vformat("TileSetAtlasSource has no tile at %s.", Vector2i(p_atlas_coords)));
	ERR_FAIL_COND(p_separation.x < 0 || p_separation.y < 0);

	TileAlternativesData& tad = atlas_data->tiles[p_atlas_coords];
	bool room_for_tile = has_room_for_tile(p_atlas_coords, tad.size_in_atlas,
		tad.animation_columns, p_separation, tad.animation_frames_durations.size(), p_atlas_coords);
	ERR_FAIL_COND_MSG(!room_for_tile, "Cannot set animation columns count, tiles are already "
									  "present in the space the tile would cover.");

	_clear_coords_mapping_cache(p_atlas_coords);
	atlas_data->tiles[p_atlas_coords].animation_separation = p_separation;
	_create_coords_mapping_cache(p_atlas_coords);
	_queue_update_padded_texture();
	_try_emit_changed();
}

Vector2i TileSetSource::get_tile_animation_separation(const Vector2i p_atlas_coords) const
{
	ERR_FAIL_NULL_V(atlas_data, Vector2i());
	ERR_FAIL_COND_V_MSG(!atlas_data->tiles.has(p_atlas_coords), Vector2i(),
		vformat("TileSetAtlasSource has no tile at %s.", Vector2i(p_atlas_coords)));
	return atlas_data->tiles[p_atlas_coords].animation_separation;
}

void TileSetSource::set_tile_animation_speed(const Vector2i p_atlas_coords, real_t p_speed)
{
	ERR_FAIL_NULL(atlas_data);
	ERR_FAIL_COND_MSG(!atlas_data->tiles.has(p_atlas_coords),
		vformat("TileSetAtlasSource has no tile at %s.", Vector2i(p_atlas_coords)));
	ERR_FAIL_COND(p_speed <= 0);

	atlas_data->tiles[p_atlas_coords].animation_speed = p_speed;
	_try_emit_changed();
}

real_t TileSetSource::get_tile_animation_speed(const Vector2i p_atlas_coords) const
{
	ERR_FAIL_NULL_V(atlas_data, 1.0);
	ERR_FAIL_COND_V_MSG(!atlas_data->tiles.has(p_atlas_coords), 1.0,
		vformat("TileSetAtlasSource has no tile at %s.", Vector2i(p_atlas_coords)));
	return atlas_data->tiles[p_atlas_coords].animation_speed;
}

void TileSetSource::set_tile_animation_mode(
	const Vector2i p_atlas_coords, TileAnimationMode p_mode)
{
	ERR_FAIL_NULL(atlas_data);
	ERR_FAIL_COND_MSG(!atlas_data->tiles.has(p_atlas_coords),
		vformat("TileSetAtlasSource has no tile at %s.", Vector2i(p_atlas_coords)));

	atlas_data->tiles[p_atlas_coords].animation_mode = p_mode;
	_try_emit_changed();
}

TileSetSource::TileAnimationMode TileSetSource::get_tile_animation_mode(
	const Vector2i p_atlas_coords) const
{
	ERR_FAIL_NULL_V(atlas_data, TILE_ANIMATION_MODE_DEFAULT);
	ERR_FAIL_COND_V_MSG(!atlas_data->tiles.has(p_atlas_coords), TILE_ANIMATION_MODE_DEFAULT,
		vformat("TileSetAtlasSource has no tile at %s.", Vector2i(p_atlas_coords)));
	return atlas_data->tiles[p_atlas_coords].animation_mode;
}

int TileSetSource::get_tile_animation_frames_count(const Vector2i p_atlas_coords) const
{
	ERR_FAIL_NULL_V(atlas_data, 1);
	ERR_FAIL_COND_V_MSG(!atlas_data->tiles.has(p_atlas_coords), 1,
		vformat("TileSetAtlasSource has no tile at %s.", Vector2i(p_atlas_coords)));
	return atlas_data->tiles[p_atlas_coords].animation_frames_durations.size();
}

void TileSetSource::set_tile_animation_frame_duration(
	const Vector2i p_atlas_coords, int p_frame_index, real_t p_duration)
{
	ERR_FAIL_NULL(atlas_data);
	ERR_FAIL_COND_MSG(!atlas_data->tiles.has(p_atlas_coords),
		vformat("TileSetAtlasSource has no tile at %s.", Vector2i(p_atlas_coords)));
	ERR_FAIL_INDEX(
		p_frame_index, (int)atlas_data->tiles[p_atlas_coords].animation_frames_durations.size());
	ERR_FAIL_COND(p_duration <= 0.0);

	atlas_data->tiles[p_atlas_coords].animation_frames_durations[p_frame_index] = p_duration;
	_try_emit_changed();
}

real_t TileSetSource::get_tile_animation_frame_duration(
	const Vector2i p_atlas_coords, int p_frame_index) const
{
	ERR_FAIL_NULL_V(atlas_data, 1);
	ERR_FAIL_COND_V_MSG(!atlas_data->tiles.has(p_atlas_coords), 1,
		vformat("TileSetAtlasSource has no tile at %s.", Vector2i(p_atlas_coords)));
	ERR_FAIL_INDEX_V(p_frame_index,
		(int)atlas_data->tiles[p_atlas_coords].animation_frames_durations.size(), 0.0);
	return atlas_data->tiles[p_atlas_coords].animation_frames_durations[p_frame_index];
}

real_t TileSetSource::get_tile_animation_total_duration(const Vector2i p_atlas_coords) const
{
	ERR_FAIL_NULL_V(atlas_data, 1);
	ERR_FAIL_COND_V_MSG(!atlas_data->tiles.has(p_atlas_coords), 1,
		vformat("TileSetAtlasSource has no tile at %s.", Vector2i(p_atlas_coords)));

	real_t sum = 0.0;
	for (const real_t& duration : atlas_data->tiles[p_atlas_coords].animation_frames_durations) {
		sum += duration;
	}
	return sum;
}

Vector2i TileSetSource::get_tile_size_in_atlas(Vector2i p_atlas_coords) const
{
	ERR_FAIL_NULL_V(atlas_data, Vector2i(-1, -1));
	ERR_FAIL_COND_V_MSG(!atlas_data->tiles.has(p_atlas_coords), Vector2i(-1, -1),
		vformat("TileSetAtlasSource has no tile at %s.", String(p_atlas_coords)));
	return atlas_data->tiles[p_atlas_coords].size_in_atlas;
}

int TileSetSource::get_tiles_count() const
{
	if (kind == KIND_SCENES_COLLECTION) {
		return 1;
	}
	return atlas_data ? atlas_data->tiles_ids.size() : 0;
}

Vector2i TileSetSource::get_tile_id(int p_index) const
{
	if (kind == KIND_SCENES_COLLECTION) {
		ERR_FAIL_COND_V(p_index != 0, INVALID_ATLAS_COORDS);
		return Vector2i();
	}
	ERR_FAIL_NULL_V(atlas_data, INVALID_ATLAS_COORDS);
	ERR_FAIL_INDEX_V(p_index, atlas_data->tiles_ids.size(), INVALID_ATLAS_COORDS);
	return atlas_data->tiles_ids[p_index];
}

bool TileSetSource::has_room_for_tile(Vector2i p_atlas_coords, Vector2i p_size,
	int p_animation_columns, Vector2i p_animation_separation, int p_frames_count,
	Vector2i p_ignored_tile) const
{
	if (!atlas_data || p_atlas_coords.x < 0 || p_atlas_coords.y < 0 || p_size.x <= 0 ||
		p_size.y <= 0 || p_frames_count <= 0) {
		return false;
	}
	Size2i atlas_grid_size = get_atlas_grid_size();
	for (int frame = 0; frame < p_frames_count; frame++) {
		Vector2i frame_coords =
			p_atlas_coords + (p_size + p_animation_separation) *
								 ((p_animation_columns > 0) ? Vector2i(frame % p_animation_columns,
																  frame / p_animation_columns)
															: Vector2i(frame, 0));
		for (int x = 0; x < p_size.x; x++) {
			for (int y = 0; y < p_size.y; y++) {
				Vector2i coords = frame_coords + Vector2i(x, y);
				if (atlas_data->coords_mapping_cache.has(coords) &&
					atlas_data->coords_mapping_cache[coords] != p_ignored_tile) {
					return false;
				}
				if (coords.x >= atlas_grid_size.x || coords.y >= atlas_grid_size.y) {
					return false;
				}
			}
		}
	}
	return true;
}

bool TileSetSource::has_tiles_outside_texture() const
{
	if (!atlas_data) {
		return false;
	}
	for (const KeyValue<Vector2i, TileAlternativesData>& E : atlas_data->tiles) {
		if (!has_room_for_tile(E.key, E.value.size_in_atlas, E.value.animation_columns,
				E.value.animation_separation, E.value.animation_frames_durations.size(), E.key)) {
			return true;
		}
	}
	return false;
}

Vector<Vector2i> TileSetSource::get_tiles_outside_texture() const
{
	Vector<Vector2i> to_return;
	if (!atlas_data) {
		return to_return;
	}
	for (const KeyValue<Vector2i, TileAlternativesData>& E : atlas_data->tiles) {
		if (!has_room_for_tile(E.key, E.value.size_in_atlas, E.value.animation_columns,
				E.value.animation_separation, E.value.animation_frames_durations.size(), E.key)) {
			to_return.push_back(E.key);
		}
	}
	return to_return;
}

void TileSetSource::clear_tiles_outside_texture()
{
	if (!atlas_data) {
		return;
	}
	LocalVector<Vector2i> to_remove;
	for (const KeyValue<Vector2i, TileAlternativesData>& E : atlas_data->tiles) {
		if (!has_room_for_tile(E.key, E.value.size_in_atlas, E.value.animation_columns,
				E.value.animation_separation, E.value.animation_frames_durations.size(), E.key)) {
			to_remove.push_back(E.key);
		}
	}
	for (const Vector2i& v : to_remove) {
		remove_tile(v);
	}
}

PackedVector2Array TileSetSource::get_tiles_to_be_removed_on_change(Ref<Texture2D> p_texture,
	Vector2i p_margins, Vector2i p_separation, Vector2i p_texture_region_size)
{
	ERR_FAIL_NULL_V(atlas_data, PackedVector2Array());
	ERR_FAIL_COND_V(p_margins.x < 0 || p_margins.y < 0, PackedVector2Array());
	ERR_FAIL_COND_V(p_separation.x < 0 || p_separation.y < 0, PackedVector2Array());
	ERR_FAIL_COND_V(
		p_texture_region_size.x <= 0 || p_texture_region_size.y <= 0, PackedVector2Array());

	Size2 new_grid_size;
	if (p_texture.is_valid()) {
		Size2i valid_area = p_texture->get_size() - p_margins;
		if (valid_area.x >= p_texture_region_size.x && valid_area.y >= p_texture_region_size.y) {
			valid_area -= p_texture_region_size;
			new_grid_size = Size2i(1, 1) + valid_area / (p_texture_region_size + p_separation);
		}
	}

	Vector<Vector2> output;
	for (KeyValue<Vector2i, TileAlternativesData>& E : atlas_data->tiles) {
		for (unsigned int frame = 0; frame < E.value.animation_frames_durations.size(); frame++) {
			Vector2i frame_coords =
				E.key + (E.value.size_in_atlas + E.value.animation_separation) *
							((E.value.animation_columns > 0)
									? Vector2i(frame % E.value.animation_columns,
										  frame / E.value.animation_columns)
									: Vector2i(frame, 0));
			frame_coords += E.value.size_in_atlas;
			if (frame_coords.x > new_grid_size.x || frame_coords.y > new_grid_size.y) {
				output.push_back(E.key);
				break;
			}
		}
	}
	return output;
}

Rect2i TileSetSource::get_tile_texture_region(Vector2i p_atlas_coords, int p_frame) const
{
	ERR_FAIL_NULL_V(atlas_data, Rect2i());
	ERR_FAIL_COND_V_MSG(!atlas_data->tiles.has(p_atlas_coords), Rect2i(),
		vformat("TileSetAtlasSource has no tile at %s.", String(p_atlas_coords)));
	ERR_FAIL_INDEX_V(
		p_frame, (int)atlas_data->tiles[p_atlas_coords].animation_frames_durations.size(), Rect2i());

	const TileAlternativesData& tad = atlas_data->tiles[p_atlas_coords];

	Vector2i size_in_atlas = tad.size_in_atlas;
	Vector2 region_size = atlas_data->texture_region_size * size_in_atlas +
						  atlas_data->separation * (size_in_atlas - Vector2i(1, 1));

	Vector2i frame_coords = p_atlas_coords + (size_in_atlas + tad.animation_separation) *
												 ((tad.animation_columns > 0)
														 ? Vector2i(p_frame % tad.animation_columns,
															   p_frame / tad.animation_columns)
														 : Vector2i(p_frame, 0));
	Vector2 origin =
		atlas_data->margins +
		(frame_coords * (atlas_data->texture_region_size + atlas_data->separation));

	return Rect2(origin, region_size);
}

bool TileSetSource::is_position_in_tile_texture_region(
	const Vector2i p_atlas_coords, int p_alternative_tile, Vector2 p_position) const
{
	Size2 size = get_tile_texture_region(p_atlas_coords).size;
	TileData* tile_data = get_tile_data(p_atlas_coords, p_alternative_tile);
	if (tile_data->get_transpose()) {
		size = Size2(size.y, size.x);
	}
	Rect2 rect = Rect2(-size / 2 - tile_data->get_texture_origin(), size);
	return rect.has_point(p_position);
}

bool TileSetSource::is_rect_in_tile_texture_region(
	const Vector2i p_atlas_coords, int p_alternative_tile, Rect2 p_rect) const
{
	Size2 size = get_tile_texture_region(p_atlas_coords).size;
	TileData* tile_data = get_tile_data(p_atlas_coords, p_alternative_tile);
	if (tile_data->get_transpose()) {
		size = Size2(size.y, size.x);
	}
	Rect2 rect = Rect2(-size / 2 - tile_data->get_texture_origin(), size);
	return p_rect.intersection(rect) == p_rect;
}

int TileSetSource::alternative_no_transform(int p_alternative_id)
{
	return p_alternative_id & ~(TRANSFORM_FLIP_H | TRANSFORM_FLIP_V | TRANSFORM_TRANSPOSE);
}

Ref<Texture2D> TileSetSource::get_runtime_texture() const
{
	if (!atlas_data) {
		return Ref<Texture2D>();
	}
	return atlas_data->use_texture_padding ? Ref<Texture2D>(atlas_data->padded_texture)
										   : atlas_data->texture;
}

Rect2i TileSetSource::get_runtime_tile_texture_region(Vector2i p_atlas_coords, int p_frame) const
{
	ERR_FAIL_NULL_V(atlas_data, Rect2i());
	ERR_FAIL_COND_V_MSG(!atlas_data->tiles.has(p_atlas_coords), Rect2i(),
		vformat("TileSetAtlasSource has no tile at %s.", String(p_atlas_coords)));
	ERR_FAIL_INDEX_V(
		p_frame, (int)atlas_data->tiles[p_atlas_coords].animation_frames_durations.size(), Rect2i());

	Rect2i src_rect = get_tile_texture_region(p_atlas_coords, p_frame);
	if (atlas_data->use_texture_padding) {
		const TileAlternativesData& tad = atlas_data->tiles[p_atlas_coords];
		Vector2i frame_coords =
			p_atlas_coords +
			(tad.size_in_atlas + tad.animation_separation) *
				((tad.animation_columns > 0)
						? Vector2i(p_frame % tad.animation_columns, p_frame / tad.animation_columns)
						: Vector2i(p_frame, 0));
		Vector2i base_pos =
			frame_coords * (atlas_data->texture_region_size + Vector2i(2, 2)) + Vector2i(1, 1);
		return Rect2i(base_pos, src_rect.size);
	}
	return src_rect;
}

void TileSetSource::move_tile_in_atlas(
	Vector2i p_atlas_coords, Vector2i p_new_atlas_coords, Vector2i p_new_size)
{
	ERR_FAIL_NULL(atlas_data);
	ERR_FAIL_COND_MSG(!atlas_data->tiles.has(p_atlas_coords),
		vformat("TileSetAtlasSource has no tile at %s.", String(p_atlas_coords)));

	TileAlternativesData& tad = atlas_data->tiles[p_atlas_coords];

	Vector2i new_atlas_coords =
		(p_new_atlas_coords != INVALID_ATLAS_COORDS) ? p_new_atlas_coords : p_atlas_coords;
	Vector2i new_size = (p_new_size != Vector2i(-1, -1)) ? p_new_size : tad.size_in_atlas;

	if (new_atlas_coords == p_atlas_coords && new_size == tad.size_in_atlas) {
		return;
	}

	bool room_for_tile = has_room_for_tile(new_atlas_coords, new_size, tad.animation_columns,
		tad.animation_separation, tad.animation_frames_durations.size(), p_atlas_coords);
	ERR_FAIL_COND_MSG(!room_for_tile,
		vformat("Cannot move tile at position %s with size %s. Tile already present.",
			new_atlas_coords, new_size));

	_clear_coords_mapping_cache(p_atlas_coords);

	if (new_atlas_coords != p_atlas_coords) {
		atlas_data->tiles[new_atlas_coords] = atlas_data->tiles[p_atlas_coords];
		atlas_data->tiles.erase(p_atlas_coords);

		atlas_data->tiles_ids.erase(p_atlas_coords);
		atlas_data->tiles_ids.push_back(new_atlas_coords);
		atlas_data->tiles_ids.sort();
	}
	atlas_data->tiles[new_atlas_coords].size_in_atlas = new_size;

	_create_coords_mapping_cache(new_atlas_coords);
	_queue_update_padded_texture();
	_try_emit_changed();
}

void TileSetSource::remove_alternative_tile(const Vector2i p_atlas_coords, int p_alternative_tile)
{
	ERR_FAIL_NULL(atlas_data);
	ERR_FAIL_COND_MSG(!atlas_data->tiles.has(p_atlas_coords),
		vformat("TileSetAtlasSource has no tile at %s.", String(p_atlas_coords)));
	ERR_FAIL_COND_MSG(!atlas_data->tiles[p_atlas_coords].alternatives.has(p_alternative_tile),
		vformat("TileSetAtlasSource has no alternative with id %d for tile coords %s.",
			p_alternative_tile, String(p_atlas_coords)));
	p_alternative_tile = alternative_no_transform(p_alternative_tile);
	ERR_FAIL_COND_MSG(p_alternative_tile == 0,
		"Cannot remove the alternative with id 0, the base tile alternative cannot be removed.");

	memdelete(atlas_data->tiles[p_atlas_coords].alternatives[p_alternative_tile]);
	atlas_data->tiles[p_atlas_coords].alternatives.erase(p_alternative_tile);
	atlas_data->tiles[p_atlas_coords].alternatives_ids.erase(p_alternative_tile);
	atlas_data->tiles[p_atlas_coords].alternatives_ids.sort();

	_try_emit_changed();
}

void TileSetSource::set_alternative_tile_id(
	const Vector2i p_atlas_coords, int p_alternative_tile, int p_new_id)
{
	ERR_FAIL_NULL(atlas_data);
	ERR_FAIL_COND_MSG(!atlas_data->tiles.has(p_atlas_coords),
		vformat("TileSetAtlasSource has no tile at %s.", String(p_atlas_coords)));
	ERR_FAIL_COND_MSG(!atlas_data->tiles[p_atlas_coords].alternatives.has(p_alternative_tile),
		vformat("TileSetAtlasSource has no alternative with id %d for tile coords %s.",
			p_alternative_tile, String(p_atlas_coords)));
	p_alternative_tile = alternative_no_transform(p_alternative_tile);
	ERR_FAIL_COND_MSG(p_alternative_tile == 0,
		"Cannot change the alternative with id 0, the base tile alternative cannot be modified.");

	ERR_FAIL_COND_MSG(atlas_data->tiles[p_atlas_coords].alternatives.has(p_new_id),
		vformat("TileSetAtlasSource has already an alternative with id %d at %s.", p_new_id,
			String(p_atlas_coords)));

	atlas_data->tiles[p_atlas_coords].alternatives[p_new_id] =
		atlas_data->tiles[p_atlas_coords].alternatives[p_alternative_tile];
	atlas_data->tiles[p_atlas_coords].alternatives_ids.push_back(p_new_id);

	atlas_data->tiles[p_atlas_coords].alternatives.erase(p_alternative_tile);
	atlas_data->tiles[p_atlas_coords].alternatives_ids.erase(p_alternative_tile);
	atlas_data->tiles[p_atlas_coords].alternatives_ids.sort();

	_try_emit_changed();
}

bool TileSetSource::has_alternative_tile(
	const Vector2i p_atlas_coords, int p_alternative_tile) const
{
	if (kind == KIND_SCENES_COLLECTION) {
		ERR_FAIL_NULL_V(scenes_data, false);
		ERR_FAIL_COND_V(p_atlas_coords != Vector2i(), false);
		return scenes_data->scenes.has(alternative_no_transform(p_alternative_tile));
	}
	ERR_FAIL_NULL_V(atlas_data, false);
	ERR_FAIL_COND_V_MSG(!atlas_data->tiles.has(p_atlas_coords), false,
		vformat("The TileSetAtlasSource atlas has no tile at %s.", String(p_atlas_coords)));
	return atlas_data->tiles[p_atlas_coords].alternatives.has(
		alternative_no_transform(p_alternative_tile));
}

int TileSetSource::get_next_alternative_tile_id(const Vector2i p_atlas_coords) const
{
	ERR_FAIL_NULL_V(atlas_data, INVALID_TILE_ALTERNATIVE);
	ERR_FAIL_COND_V_MSG(!atlas_data->tiles.has(p_atlas_coords), INVALID_TILE_ALTERNATIVE,
		vformat("The TileSetAtlasSource atlas has no tile at %s.", String(p_atlas_coords)));
	return atlas_data->tiles[p_atlas_coords].next_alternative_id;
}

int TileSetSource::get_alternative_tiles_count(const Vector2i p_atlas_coords) const
{
	if (kind == KIND_SCENES_COLLECTION) {
		return scenes_data ? scenes_data->scenes_ids.size() : 0;
	}
	ERR_FAIL_NULL_V(atlas_data, -1);
	ERR_FAIL_COND_V_MSG(!atlas_data->tiles.has(p_atlas_coords), -1,
		vformat("The TileSetAtlasSource atlas has no tile at %s.", String(p_atlas_coords)));
	return atlas_data->tiles[p_atlas_coords].alternatives_ids.size();
}

int TileSetSource::get_alternative_tile_id(const Vector2i p_atlas_coords, int p_index) const
{
	if (kind == KIND_SCENES_COLLECTION) {
		ERR_FAIL_NULL_V(scenes_data, INVALID_TILE_ALTERNATIVE);
		ERR_FAIL_COND_V(p_atlas_coords != Vector2i(), INVALID_TILE_ALTERNATIVE);
		ERR_FAIL_INDEX_V(p_index, scenes_data->scenes_ids.size(), INVALID_TILE_ALTERNATIVE);
		return scenes_data->scenes_ids[p_index];
	}
	ERR_FAIL_NULL_V(atlas_data, INVALID_TILE_ALTERNATIVE);
	ERR_FAIL_COND_V_MSG(!atlas_data->tiles.has(p_atlas_coords), INVALID_TILE_ALTERNATIVE,
		vformat("The TileSetAtlasSource atlas has no tile at %s.", String(p_atlas_coords)));
	p_index = alternative_no_transform(p_index);
	ERR_FAIL_INDEX_V(p_index, atlas_data->tiles[p_atlas_coords].alternatives_ids.size(),
		INVALID_TILE_ALTERNATIVE);
	return atlas_data->tiles[p_atlas_coords].alternatives_ids[p_index];
}

TileData* TileSetSource::get_tile_data(
	const Vector2i p_atlas_coords, int p_alternative_tile) const
{
	ERR_FAIL_NULL_V(atlas_data, nullptr);
	ERR_FAIL_COND_V_MSG(!atlas_data->tiles.has(p_atlas_coords), nullptr,
		vformat("The TileSetAtlasSource atlas has no tile at %s.", String(p_atlas_coords)));
	p_alternative_tile = alternative_no_transform(p_alternative_tile);
	ERR_FAIL_COND_V_MSG(
		!atlas_data->tiles[p_atlas_coords].alternatives.has(p_alternative_tile), nullptr,
		vformat("TileSetAtlasSource has no alternative with id %d for tile coords %s.",
			p_alternative_tile, String(p_atlas_coords)));
	return atlas_data->tiles[p_atlas_coords].alternatives[p_alternative_tile];
}

TileData* TileSetSource::_get_atlas_tile_data(Vector2i p_atlas_coords, int p_alternative_tile)
{
	ERR_FAIL_NULL_V(atlas_data, nullptr);
	ERR_FAIL_COND_V_MSG(!atlas_data->tiles.has(p_atlas_coords), nullptr,
		vformat("TileSetAtlasSource has no tile at %s.", String(p_atlas_coords)));
	p_alternative_tile = alternative_no_transform(p_alternative_tile);
	ERR_FAIL_COND_V_MSG(
		!atlas_data->tiles[p_atlas_coords].alternatives.has(p_alternative_tile), nullptr,
		vformat("TileSetAtlasSource has no alternative with id %d for tile coords %s.",
			p_alternative_tile, String(p_atlas_coords)));
	return atlas_data->tiles[p_atlas_coords].alternatives[p_alternative_tile];
}

const TileData* TileSetSource::_get_atlas_tile_data(
	Vector2i p_atlas_coords, int p_alternative_tile) const
{
	ERR_FAIL_NULL_V(atlas_data, nullptr);
	ERR_FAIL_COND_V_MSG(!atlas_data->tiles.has(p_atlas_coords), nullptr,
		vformat("TileSetAtlasSource has no tile at %s.", String(p_atlas_coords)));
	ERR_FAIL_COND_V_MSG(
		!atlas_data->tiles[p_atlas_coords].alternatives.has(p_alternative_tile), nullptr,
		vformat("TileSetAtlasSource has no alternative with id %d for tile coords %s.",
			p_alternative_tile, String(p_atlas_coords)));
	return atlas_data->tiles[p_atlas_coords].alternatives[p_alternative_tile];
}

void TileSetSource::_compute_next_alternative_id(const Vector2i p_atlas_coords)
{
	ERR_FAIL_NULL(atlas_data);
	ERR_FAIL_COND_MSG(!atlas_data->tiles.has(p_atlas_coords),
		vformat("TileSetAtlasSource has no tile at %s.", String(p_atlas_coords)));

	TileAlternativesData& tad = atlas_data->tiles[p_atlas_coords];
	while (tad.alternatives.has(tad.next_alternative_id)) {
		tad.next_alternative_id = (tad.next_alternative_id % 1073741823) + 1; // 2 ** 30
	}
}

void TileSetSource::_clear_coords_mapping_cache(Vector2i p_atlas_coords)
{
	ERR_FAIL_NULL(atlas_data);
	ERR_FAIL_COND_MSG(!atlas_data->tiles.has(p_atlas_coords),
		vformat("TileSetAtlasSource has no tile at %s.", Vector2i(p_atlas_coords)));
	TileAlternativesData& tad = atlas_data->tiles[p_atlas_coords];
	for (int frame = 0; frame < (int)tad.animation_frames_durations.size(); frame++) {
		Vector2i frame_coords =
			p_atlas_coords +
			(tad.size_in_atlas + tad.animation_separation) *
				((tad.animation_columns > 0)
						? Vector2i(frame % tad.animation_columns, frame / tad.animation_columns)
						: Vector2i(frame, 0));
		for (int x = 0; x < tad.size_in_atlas.x; x++) {
			for (int y = 0; y < tad.size_in_atlas.y; y++) {
				Vector2i coords = frame_coords + Vector2i(x, y);
				if (!atlas_data->coords_mapping_cache.has(coords)) {
					WARN_PRINT(vformat("TileSetAtlasSource has no cached tile at position %s, the "
									   "position cache might be corrupted.",
						coords));
				}
				else {
					if (atlas_data->coords_mapping_cache[coords] != p_atlas_coords) {
						WARN_PRINT(vformat("The position cache at position %s is pointing to a "
										   "wrong tile, the position cache might be corrupted.",
							coords));
					}
					atlas_data->coords_mapping_cache.erase(coords);
				}
			}
		}
	}
}

void TileSetSource::_create_coords_mapping_cache(Vector2i p_atlas_coords)
{
	ERR_FAIL_NULL(atlas_data);
	ERR_FAIL_COND_MSG(!atlas_data->tiles.has(p_atlas_coords),
		vformat("TileSetAtlasSource has no tile at %s.", Vector2i(p_atlas_coords)));

	TileAlternativesData& tad = atlas_data->tiles[p_atlas_coords];
	for (int frame = 0; frame < (int)tad.animation_frames_durations.size(); frame++) {
		Vector2i frame_coords =
			p_atlas_coords +
			(tad.size_in_atlas + tad.animation_separation) *
				((tad.animation_columns > 0)
						? Vector2i(frame % tad.animation_columns, frame / tad.animation_columns)
						: Vector2i(frame, 0));
		for (int x = 0; x < tad.size_in_atlas.x; x++) {
			for (int y = 0; y < tad.size_in_atlas.y; y++) {
				Vector2i coords = frame_coords + Vector2i(x, y);
				if (atlas_data->coords_mapping_cache.has(coords)) {
					WARN_PRINT(vformat("The cache already has a tile for position %s, the position "
									   "cache might be corrupted.",
						coords));
				}
				atlas_data->coords_mapping_cache[coords] = p_atlas_coords;
			}
		}
	}
}

void TileSetSource::_try_emit_changed()
{
	if (!initializing) {
		emit_changed();
	}
}

void TileSetSource::_compute_next_scene_alternative_id()
{
	ERR_FAIL_NULL(scenes_data);
	while (scenes_data->scenes.has(scenes_data->next_scene_id)) {
		scenes_data->next_scene_id = (scenes_data->next_scene_id % 1073741823) + 1; // 2 ** 30
	}
}

int TileSetSource::create_scene_tile(Ref<PackedScene> p_packed_scene, int p_id_override)
{
	ERR_FAIL_NULL_V(scenes_data, INVALID_TILE_ALTERNATIVE);
	ERR_FAIL_COND_V_MSG(
		p_id_override >= 0 && scenes_data->scenes.has(p_id_override), INVALID_TILE_ALTERNATIVE,
		vformat("Cannot create scene tile. Another scene tile exists with id %d.", p_id_override));

	int new_scene_id = p_id_override >= 0 ? p_id_override : scenes_data->next_scene_id;

	scenes_data->scenes[new_scene_id] = ScenesCollectionData::SceneData();
	scenes_data->scenes_ids.push_back(new_scene_id);
	scenes_data->scenes_ids.sort();
	set_scene_tile_scene(new_scene_id, p_packed_scene);
	_compute_next_scene_alternative_id();

	_try_emit_changed();
	return new_scene_id;
}

void TileSetSource::set_scene_tile_id(int p_id, int p_new_id)
{
	ERR_FAIL_NULL(scenes_data);
	ERR_FAIL_COND(p_new_id < 0);
	ERR_FAIL_COND(!has_scene_tile_id(p_id));
	ERR_FAIL_COND(has_scene_tile_id(p_new_id));

	scenes_data->scenes[p_new_id] = scenes_data->scenes[p_id];
	scenes_data->scenes_ids.push_back(p_new_id);
	scenes_data->scenes_ids.sort();

	_compute_next_scene_alternative_id();

	scenes_data->scenes.erase(p_id);
	scenes_data->scenes_ids.erase(p_id);

	_try_emit_changed();
}

void TileSetSource::set_scene_tile_scene(int p_id, Ref<PackedScene> p_packed_scene)
{
	ERR_FAIL_NULL(scenes_data);
	ERR_FAIL_COND(!scenes_data->scenes.has(p_id));
	if (p_packed_scene.is_valid()) {
		Ref<SceneState> scene_state = p_packed_scene->get_state();
		String type;
		while (scene_state.is_valid() && type.is_empty()) {
			ERR_FAIL_COND(scene_state->get_node_count() < 1);
			type = scene_state->get_node_type(0);
			scene_state = scene_state->get_base_scene_state();
		}
		ERR_FAIL_COND_EDMSG(
			type.is_empty(), vformat("Invalid PackedScene for TileSetScenesCollectionSource: %s. "
									 "Could not get the type of the root node.",
								 p_packed_scene->get_path()));
		scenes_data->scenes[p_id].scene = p_packed_scene;
	}
	else {
		scenes_data->scenes[p_id].scene = Ref<PackedScene>();
	}
	_try_emit_changed();
}

Ref<PackedScene> TileSetSource::get_scene_tile_scene(int p_id) const
{
	ERR_FAIL_NULL_V(scenes_data, Ref<PackedScene>());
	int scene_tile = alternative_no_transform(p_id);
	ERR_FAIL_COND_V(!scenes_data->scenes.has(scene_tile), Ref<PackedScene>());
	return scenes_data->scenes[scene_tile].scene;
}

void TileSetSource::set_scene_tile_display_placeholder(int p_id, bool p_display_placeholder)
{
	ERR_FAIL_NULL(scenes_data);
	ERR_FAIL_COND(!scenes_data->scenes.has(p_id));
	scenes_data->scenes[p_id].display_placeholder = p_display_placeholder;
	_try_emit_changed();
}

bool TileSetSource::get_scene_tile_display_placeholder(int p_id) const
{
	ERR_FAIL_NULL_V(scenes_data, false);
	p_id = alternative_no_transform(p_id);
	ERR_FAIL_COND_V(!scenes_data->scenes.has(p_id), false);
	return scenes_data->scenes[p_id].display_placeholder;
}

void TileSetSource::remove_scene_tile(int p_id)
{
	ERR_FAIL_NULL(scenes_data);
	ERR_FAIL_COND(!scenes_data->scenes.has(p_id));
	scenes_data->scenes.erase(p_id);
	scenes_data->scenes_ids.erase(p_id);
	_try_emit_changed();
}

int TileSetSource::get_next_scene_tile_id() const
{
	return scenes_data ? scenes_data->next_scene_id : 1;
}

void TileSetSource::_queue_update_padded_texture() {}

// ---------------------------------------------------------------------------
// TileData
// ---------------------------------------------------------------------------

void TileData::set_tile_set(const TileSet* p_tile_set)
{
	tile_set = p_tile_set;
	notify_tile_data_properties_should_change();
}

void TileData::add_occlusion_layer(int p_to_pos)
{
	if (p_to_pos < 0) {
		p_to_pos = occluders.size();
	}
	ERR_FAIL_INDEX(p_to_pos, occluders.size() + 1);
	occluders.insert(p_to_pos, Vector<PolygonOccluderTileData>());
}

void TileData::move_occlusion_layer(int p_from_index, int p_to_pos)
{
	ERR_FAIL_INDEX(p_from_index, occluders.size());
	ERR_FAIL_INDEX(p_to_pos, occluders.size() + 1);
	occluders.insert(p_to_pos, occluders[p_from_index]);
	occluders.remove_at(p_to_pos < p_from_index ? p_from_index + 1 : p_from_index);
}

void TileData::remove_occlusion_layer(int p_index)
{
	ERR_FAIL_INDEX(p_index, occluders.size());
	occluders.remove_at(p_index);
}

#ifndef PHYSICS_2D_DISABLED
void TileData::add_physics_layer(int p_to_pos)
{
	if (p_to_pos < 0) {
		p_to_pos = physics_layers_count;
	}
	ERR_FAIL_INDEX(p_to_pos, physics_layers_count + 1);
	physics_layers_count++;
}

void TileData::move_physics_layer(int p_from_index, int p_to_pos)
{
	ERR_FAIL_INDEX(p_from_index, physics_layers_count);
	ERR_FAIL_INDEX(p_to_pos, physics_layers_count + 1);
}

void TileData::remove_physics_layer(int p_index)
{
	ERR_FAIL_INDEX(p_index, physics_layers_count);
	physics_layers_count--;
}
#endif // PHYSICS_2D_DISABLED

void TileData::add_terrain_set(int p_to_pos)
{
	if (p_to_pos >= 0 && p_to_pos <= terrain_set) {
		terrain_set += 1;
	}
}

void TileData::move_terrain_set(int p_from_index, int p_to_pos)
{
	if (p_from_index == terrain_set) {
		terrain_set = (p_from_index < p_to_pos) ? p_to_pos - 1 : p_to_pos;
	}
	else {
		if (p_from_index < terrain_set) {
			terrain_set -= 1;
		}
		if (p_to_pos <= terrain_set) {
			terrain_set += 1;
		}
	}
}

void TileData::remove_terrain_set(int p_index)
{
	if (p_index == terrain_set) {
		terrain_set = -1;
		for (int i = 0; i < 16; i++) {
			terrain_peering_bits[i] = -1;
		}
	}
	else if (terrain_set > p_index) {
		terrain_set -= 1;
	}
}

void TileData::add_terrain(int p_terrain_set, int p_to_pos)
{
	if (terrain_set == p_terrain_set) {
		for (int i = 0; i < 16; i++) {
			if (p_to_pos >= 0 && p_to_pos <= terrain_peering_bits[i]) {
				terrain_peering_bits[i] += 1;
			}
		}
	}
}

void TileData::move_terrain(int p_terrain_set, int p_from_index, int p_to_pos)
{
	if (terrain_set == p_terrain_set) {
		for (int i = 0; i < 16; i++) {
			if (p_from_index == terrain_peering_bits[i]) {
				terrain_peering_bits[i] = (p_from_index < p_to_pos) ? p_to_pos - 1 : p_to_pos;
			}
			else {
				if (p_from_index < terrain_peering_bits[i]) {
					terrain_peering_bits[i] -= 1;
				}
				if (p_to_pos <= terrain_peering_bits[i]) {
					terrain_peering_bits[i] += 1;
				}
			}
		}
	}
}

void TileData::remove_terrain(int p_terrain_set, int p_index)
{
	if (terrain_set == p_terrain_set) {
		if (terrain == p_index) {
			terrain = -1;
		}
		else if (terrain > p_index) {
			terrain -= 1;
		}

		for (int i = 0; i < 16; i++) {
			if (terrain_peering_bits[i] == p_index) {
				terrain_peering_bits[i] = -1;
			}
			else if (terrain_peering_bits[i] > p_index) {
				terrain_peering_bits[i] -= 1;
			}
		}
	}
}

#ifndef NAVIGATION_2D_DISABLED
void TileData::add_navigation_layer(int p_to_pos)
{
	if (p_to_pos < 0) {
		p_to_pos = navigation.size();
	}
	ERR_FAIL_INDEX(p_to_pos, navigation.size() + 1);
	navigation.insert(p_to_pos, NavigationLayerTileData());
}

void TileData::move_navigation_layer(int p_from_index, int p_to_pos)
{
	ERR_FAIL_INDEX(p_from_index, navigation.size());
	ERR_FAIL_INDEX(p_to_pos, navigation.size() + 1);
	navigation.insert(p_to_pos, navigation[p_from_index]);
	navigation.remove_at(p_to_pos < p_from_index ? p_from_index + 1 : p_from_index);
}

void TileData::remove_navigation_layer(int p_index)
{
	ERR_FAIL_INDEX(p_index, navigation.size());
	navigation.remove_at(p_index);
}
#endif // NAVIGATION_2D_DISABLED

void TileData::set_allow_transform(bool p_allow_transform) { allow_transform = p_allow_transform; }

bool TileData::is_allowing_transform() const { return allow_transform; }

bool TileData::get_flip_h() const { return flip_h; }

bool TileData::get_flip_v() const { return flip_v; }

bool TileData::get_transpose() const { return transpose; }

Vector2i TileData::get_texture_origin() const { return texture_origin; }

Ref<Material> TileData::get_material() const { return material; }

Color TileData::get_modulate() const { return modulate; }

int TileData::get_z_index() const { return z_index; }

int TileData::get_y_sort_origin() const { return y_sort_origin; }

#ifndef DISABLE_DEPRECATED

Ref<OccluderPolygon2D> TileData::get_occluder(
	int p_layer_id, bool p_flip_h, bool p_flip_v, bool p_transpose) const
{
	ERR_FAIL_INDEX_V(p_layer_id, occluders.size(), Ref<OccluderPolygon2D>());
	if (get_occluder_polygons_count(p_layer_id) == 0) {
		return Ref<OccluderPolygon2D>();
	}
	return get_occluder_polygon(p_layer_id, 0, p_flip_h, p_flip_v, p_transpose);
}
#endif // DISABLE_DEPRECATED

int TileData::get_occluder_polygons_count(int p_layer_id) const
{
	ERR_FAIL_INDEX_V(p_layer_id, occluders.size(), 0);
	return occluders[p_layer_id].size();
}

Ref<OccluderPolygon2D> TileData::get_occluder_polygon(
	int p_layer_id, int p_polygon_index, bool p_flip_h, bool p_flip_v, bool p_transpose) const
{
	ERR_FAIL_INDEX_V(p_layer_id, occluders.size(), Ref<OccluderPolygon2D>());
	ERR_FAIL_INDEX_V(
		p_polygon_index, occluders[p_layer_id].size(), Ref<OccluderPolygon2D>());

	Vector<PolygonOccluderTileData>& layer_polygons = occluders.write[p_layer_id];
	const Ref<OccluderPolygon2D>& occluder_polygon = layer_polygons[p_polygon_index].first;

	int key = int(p_flip_h) | int(p_flip_v) << 1 | int(p_transpose) << 2;
	if (key == 0) {
		return occluder_polygon;
	}

	if (occluder_polygon.is_null()) {
		return Ref<OccluderPolygon2D>();
	}

	HashMap<int, Ref<OccluderPolygon2D>>::Iterator I =
		layer_polygons.write[p_polygon_index].second.find(key);
	if (!I) {
		Ref<OccluderPolygon2D> transformed_polygon;
		transformed_polygon.instantiate();
		transformed_polygon->set_polygon(get_transformed_vertices(
			occluder_polygon->get_polygon(), p_flip_h, p_flip_v, p_transpose));
		layer_polygons.write[p_polygon_index].second[key] = transformed_polygon;
		return transformed_polygon;
	}
	else {
		return I->value;
	}
}

#ifndef PHYSICS_2D_DISABLED

Vector2 TileData::get_constant_linear_velocity(int p_layer_id) const
{
	ERR_FAIL_INDEX_V(p_layer_id, physics_layers_count, Vector2());
	return Vector2();
}

real_t TileData::get_constant_angular_velocity(int p_layer_id) const
{
	ERR_FAIL_INDEX_V(p_layer_id, physics_layers_count, 0.0);
	return 0.0;
}

int TileData::get_collision_polygons_count(int p_layer_id) const
{
	ERR_FAIL_INDEX_V(p_layer_id, physics_layers_count, 0);
	return 0;
}

Vector<Vector2> TileData::get_collision_polygon_points(int p_layer_id, int p_polygon_index) const
{
	ERR_FAIL_INDEX_V(p_layer_id, physics_layers_count, Vector<Vector2>());
	ERR_FAIL_INDEX_V(p_polygon_index, 0, Vector<Vector2>());
	return Vector<Vector2>();
}

bool TileData::is_collision_polygon_one_way(int p_layer_id, int p_polygon_index) const
{
	ERR_FAIL_INDEX_V(p_layer_id, physics_layers_count, false);
	ERR_FAIL_INDEX_V(p_polygon_index, 0, false);
	return false;
}

float TileData::get_collision_polygon_one_way_margin(int p_layer_id, int p_polygon_index) const
{
	ERR_FAIL_INDEX_V(p_layer_id, physics_layers_count, 0.0);
	ERR_FAIL_INDEX_V(p_polygon_index, 0, 0.0);
	return 0.0;
}

int TileData::get_collision_polygon_shapes_count(int p_layer_id, int p_polygon_index) const
{
	ERR_FAIL_INDEX_V(p_layer_id, physics_layers_count, 0);
	ERR_FAIL_INDEX_V(p_polygon_index, 0, 0);
	return 0;
}

Ref<Shape2D> TileData::get_collision_polygon_shape(int p_layer_id, int p_polygon_index,
	int shape_index, bool p_flip_h, bool p_flip_v, bool p_transpose) const
{
	ERR_FAIL_INDEX_V(p_layer_id, physics_layers_count, Ref<Shape2D>());
	ERR_FAIL_INDEX_V(p_polygon_index, 0, Ref<Shape2D>());
	ERR_FAIL_INDEX_V(shape_index, 0, Ref<Shape2D>());
	return Ref<Shape2D>();
}
#endif // PHYSICS_2D_DISABLED

int TileData::get_terrain_set() const { return terrain_set; }

int TileData::get_terrain() const { return terrain; }

int TileData::get_terrain_peering_bit(TileSet::CellNeighbor p_peering_bit) const
{
	ERR_FAIL_COND_V(!is_valid_terrain_peering_bit(p_peering_bit), -1);
	return terrain_peering_bits[p_peering_bit];
}

bool TileData::is_valid_terrain_peering_bit(TileSet::CellNeighbor p_peering_bit) const
{
	ERR_FAIL_NULL_V(tile_set, false);

	return tile_set->is_valid_terrain_peering_bit(terrain_set, p_peering_bit);
}

TileSet::TerrainsPattern TileData::get_terrains_pattern() const
{
	ERR_FAIL_NULL_V(tile_set, TileSet::TerrainsPattern());

	TileSet::TerrainsPattern output(tile_set, terrain_set);
	output.set_terrain(terrain);
	for (int i = 0; i < TileSet::CELL_NEIGHBOR_MAX; i++) {
		if (tile_set->is_valid_terrain_peering_bit(terrain_set, TileSet::CellNeighbor(i))) {
			output.set_terrain_peering_bit(
				TileSet::CellNeighbor(i), get_terrain_peering_bit(TileSet::CellNeighbor(i)));
		}
	}
	return output;
}

#ifndef NAVIGATION_2D_DISABLED

Ref<NavigationPolygon> TileData::get_navigation_polygon(
	int p_layer_id, bool p_flip_h, bool p_flip_v, bool p_transpose) const
{
	ERR_FAIL_INDEX_V(p_layer_id, navigation.size(), Ref<NavigationPolygon>());

	NavigationLayerTileData& layer_tile_data = navigation.write[p_layer_id];

	int key = int(p_flip_h) | int(p_flip_v) << 1 | int(p_transpose) << 2;
	if (key == 0) {
		return layer_tile_data.first;
	}

	if (layer_tile_data.first.is_null()) {
		return Ref<NavigationPolygon>();
	}

	HashMap<int, Ref<NavigationPolygon>>::Iterator I =
		layer_tile_data.second.find(key);
	if (!I) {
		Ref<NavigationPolygon> transformed_polygon;
		transformed_polygon.instantiate();

		// Winding order:
		// - Preserve for outlines.
		// - If there are no polygons provided, preserve for vertices.
		// - If there are polygons provided, preserve for polygons, don't preserve for vertices (so
		// the vertex order is unchanged and polygons don't need reindexing).

		Vector<Vector<int>> new_polygons = layer_tile_data.first->get_polygons();
		if ((p_flip_h != p_flip_v) != p_transpose) {
			for (Vector<int>& polygon : new_polygons) {
				polygon.reverse();
			}
		}

		PackedVector2Array new_points =
			get_transformed_vertices(layer_tile_data.first->get_vertices(), p_flip_h,
				p_flip_v, p_transpose, new_polygons.is_empty());

		const Vector<Vector<Vector2>> outlines = layer_tile_data.first->get_outlines();
		int outline_count = outlines.size();

		Vector<Vector<Vector2>> new_outlines;
		new_outlines.resize(outline_count);

		for (int i = 0; i < outline_count; i++) {
			new_outlines.write[i] =
				get_transformed_vertices(outlines[i], p_flip_h, p_flip_v, p_transpose, true);
		}

		transformed_polygon->set_data(new_points, new_polygons, new_outlines);

		layer_tile_data.second[key] = transformed_polygon;
		return transformed_polygon;
	}
	else {
		return I->value;
	}
}
#endif // NAVIGATION_2D_DISABLED

float TileData::get_probability() const { return probability; }

bool TileData::has_custom_data(const String& p_layer_name) const
{
	ERR_FAIL_NULL_V(tile_set, false);
	return tile_set->has_custom_data_layer_by_name(p_layer_name);
}

PackedVector2Array TileData::get_transformed_vertices(const PackedVector2Array& p_vertices,
	bool p_flip_h, bool p_flip_v, bool p_transpose, bool p_preserve_winding_order)
{
	const Vector2* r = p_vertices.ptr();
	int size = p_vertices.size();

	PackedVector2Array new_points;
	new_points.resize_uninitialized(size);
	Vector2* w = new_points.ptrw();

	bool reverse_vertex_order = p_preserve_winding_order && ((p_flip_h != p_flip_v) != p_transpose);
	for (int i = 0; i < size; i++) {
		Vector2 v;
		if (p_transpose) {
			v = Vector2(r[i].y, r[i].x);
		}
		else {
			v = r[i];
		}

		if (p_flip_h) {
			v.x *= -1;
		}
		if (p_flip_v) {
			v.y *= -1;
		}
		w[reverse_vertex_order ? (size - 1 - i) : i] = v;
	}
	return new_points;
}

void TileData::notify_tile_data_properties_should_change() {}

void TileData::remove_custom_data_layer(int) {}

void TileData::move_custom_data_layer(int p_from_index, int p_to_pos) {}

void TileData::add_custom_data_layer(int p_index) {}

#ifndef DISABLE_DEPRECATED
#ifndef NAVIGATION_2D_DISABLED
Ref<NavigationPolygon> TileData::_get_navigation_polygon_bind_compat_84660(int p_layer_id) const
{
	return get_navigation_polygon(p_layer_id, false, false, false);
}
#endif // NAVIGATION_2D_DISABLED

Ref<OccluderPolygon2D> TileData::_get_occluder_bind_compat_84660(int p_layer_id) const
{
	return get_occluder_polygon(p_layer_id, 0, false, false, false);
}

void TileData::_bind_compatibility_methods() {}

#endif // DISABLE_DEPRECATED

// ---------------------------------------------------------------------------
// SkeletonModification2D
// ---------------------------------------------------------------------------

SkeletonModification2D::SkeletonModification2D(Type p_type) {
	stack = nullptr;
	is_setup = false;
	_alloc_mode_data(p_type);
}

SkeletonModification2D::~SkeletonModification2D() {
	_free_mode_data();
}

void SkeletonModification2D::_alloc_mode_data(Type p_type) {
	modification_type = p_type;
	editor_draw_gizmo = (p_type == MODIFICATION_LOOKAT || p_type == MODIFICATION_CCDIK || p_type == MODIFICATION_TWOBONEIK);
}

void SkeletonModification2D::_free_mode_data() {
	bone_idx = -1;
	bone2d_node = NodePath();
	additional_rotation = 0.0f;
	enable_constraint = false;
	constraint_angle_min = 0.0f;
	constraint_angle_max = float(Math::TAU);
	constraint_angle_invert = false;
	constraint_in_localspace = true;
	chain.clear();
	tip_node = NodePath();
	transform_chain.clear();
	chain_tolerance = 0.01f;
	chain_max_iterations = 10;
	target_global_pose = Transform2D();
	origin_global_pose = Transform2D();
	stiffness = 3.0f;
	mass = 0.75f;
	damping = 0.75f;
	use_gravity = false;
	gravity = Vector2(0, 6.0f);
	use_colliders = false;
	collision_mask = 1;
	target_minimum_distance = 0.0f;
	target_maximum_distance = 0.0f;
	flip_bend_direction = false;
	joint_one_bone2d_node = NodePath();
	joint_one_bone_idx = -1;
	joint_two_bone2d_node = NodePath();
	joint_two_bone_idx = -1;
#ifdef TOOLS_ENABLED
	editor_draw_min_max = false;
#endif // TOOLS_ENABLED
	simulation_active = false;
	held_modification_stack.unref();
	modification_type = MODIFICATION_NONE;
}

void SkeletonModification2D::set_modification_type(Type p_type) {
	if (modification_type == p_type) {
		return;
	}
	_free_mode_data();
	_alloc_mode_data(p_type);
	if (stack) {
		_setup_modification(stack);
	}
}

void SkeletonModification2D::_ensure_mode(Type p_expected) {
	if (modification_type == MODIFICATION_NONE) {
		set_modification_type(p_expected);
	}
}

// Common base helpers.

Node2D *SkeletonModification2D::_resolve_node_2d(const NodePath &p_path) const {
	if (!stack || !stack->skeleton || !stack->skeleton->is_inside_tree() || p_path.is_empty()) {
		return nullptr;
	}
	return node_as_node_2d(stack->skeleton->get_node_or_null(p_path));
}

Bone2D *SkeletonModification2D::_resolve_bone_2d(const NodePath &p_path, int &r_bone_idx) const {
	Bone2D *bone_node = node_as_bone_2d(_resolve_node_2d(p_path));
	if (bone_node) {
		r_bone_idx = bone_node->get_index_in_skeleton();
		return bone_node;
	}
	if (stack && stack->skeleton && r_bone_idx >= 0 && r_bone_idx < stack->skeleton->get_bone_count()) {
		return stack->skeleton->get_bone(r_bone_idx);
	}
	return nullptr;
}

bool SkeletonModification2D::_print_execution_error(bool p_condition, const String &p_message) {
	if (p_condition) {
		ERR_PRINT_ONCE(p_message);
	}
	return p_condition;
}

void SkeletonModification2D::reset_state() {
	stack = nullptr;
	is_setup = false;
}

void SkeletonModification2D::set_enabled(bool p_enabled) {
	enabled = p_enabled;
#ifdef TOOLS_ENABLED
	if (editor_draw_gizmo && stack) {
		stack->set_editor_gizmos_dirty(true);
	}
#endif // TOOLS_ENABLED
}

bool SkeletonModification2D::get_enabled() const {
	return enabled;
}

Ref<SkeletonModificationStack2D> SkeletonModification2D::get_modification_stack() {
	return stack;
}

void SkeletonModification2D::set_is_setup(bool p_setup) {
	is_setup = p_setup;
}

bool SkeletonModification2D::get_is_setup() const {
	return is_setup;
}

void SkeletonModification2D::set_execution_mode(int p_mode) {
	execution_mode = p_mode;
}

int SkeletonModification2D::get_execution_mode() const {
	return execution_mode;
}

void SkeletonModification2D::set_editor_draw_gizmo(bool p_draw_gizmo) {
	editor_draw_gizmo = p_draw_gizmo;
#ifdef TOOLS_ENABLED
	if (is_setup && stack) {
		stack->set_editor_gizmos_dirty(true);
	}
#endif // TOOLS_ENABLED
}

bool SkeletonModification2D::get_editor_draw_gizmo() const {
	return editor_draw_gizmo;
}

float SkeletonModification2D::clamp_angle(float p_angle, float p_min_bound, float p_max_bound, bool p_invert) {
	if (p_angle < 0) {
		p_angle = Math::TAU + p_angle;
	}
	if (p_min_bound < 0) {
		p_min_bound = Math::TAU + p_min_bound;
	}
	if (p_max_bound < 0) {
		p_max_bound = Math::TAU + p_max_bound;
	}
	if (p_min_bound > p_max_bound) {
		SWAP(p_min_bound, p_max_bound);
	}

	bool is_beyond_bounds = (p_angle < p_min_bound || p_angle > p_max_bound);
	bool is_within_bounds = (p_angle > p_min_bound && p_angle < p_max_bound);

	if ((!p_invert && is_beyond_bounds) || (p_invert && is_within_bounds)) {
		Vector2 min_bound_vec = Vector2(Math::cos(p_min_bound), Math::sin(p_min_bound));
		Vector2 max_bound_vec = Vector2(Math::cos(p_max_bound), Math::sin(p_max_bound));
		Vector2 angle_vec = Vector2(Math::cos(p_angle), Math::sin(p_angle));

		if (angle_vec.distance_squared_to(min_bound_vec) <= angle_vec.distance_squared_to(max_bound_vec)) {
			p_angle = p_min_bound;
		} else {
			p_angle = p_max_bound;
		}
	}

	return p_angle;
}

void SkeletonModification2D::editor_draw_angle_constraints(Bone2D *p_operation_bone, float p_min_bound, float p_max_bound, bool p_constraint_enabled, bool p_constraint_in_localspace, bool p_constraint_inverted) {
	if (!p_operation_bone || !p_constraint_enabled || !stack || !stack->skeleton) {
		return;
	}
	const Color bone_ik_color = Color(1.0, 0.65, 0.0, 0.4);

	float arc_angle_min = p_min_bound;
	float arc_angle_max = p_max_bound;
	if (arc_angle_min < 0) {
		arc_angle_min = Math::TAU + arc_angle_min;
	}
	if (arc_angle_max < 0) {
		arc_angle_max = Math::TAU + arc_angle_max;
	}
	if (arc_angle_min > arc_angle_max) {
		SWAP(arc_angle_min, arc_angle_max);
	}
	arc_angle_min += p_operation_bone->get_bone_angle();
	arc_angle_max += p_operation_bone->get_bone_angle();

	if (p_constraint_in_localspace) {
		Node2D *parent_node = node_as_node_2d(p_operation_bone->get_parent());
		if (parent_node) {
			stack->skeleton->draw_set_transform(stack->skeleton->to_local(p_operation_bone->get_global_position()), parent_node->get_global_rotation() - stack->skeleton->get_global_rotation());
		} else {
			stack->skeleton->draw_set_transform(stack->skeleton->to_local(p_operation_bone->get_global_position()));
		}
	} else {
		stack->skeleton->draw_set_transform(stack->skeleton->to_local(p_operation_bone->get_global_position()));
	}

	float radius = p_operation_bone->get_length() * 0.6f;
	if (p_constraint_inverted) {
		stack->skeleton->draw_arc(Vector2(0, 0), radius, arc_angle_min + float(Math::TAU), arc_angle_max, 32, bone_ik_color, 1.5f);
	} else {
		stack->skeleton->draw_arc(Vector2(0, 0), radius, arc_angle_min, arc_angle_max, 32, bone_ik_color, 1.5f);
	}
	stack->skeleton->draw_line(Vector2(0, 0), Vector2(Math::cos(arc_angle_min), Math::sin(arc_angle_min)) * radius, bone_ik_color, 1.5f);
	stack->skeleton->draw_line(Vector2(0, 0), Vector2(Math::cos(arc_angle_max), Math::sin(arc_angle_max)) * radius, bone_ik_color, 1.5f);
}

// Non-virtual dispatch: setup, gizmos, execute.

void SkeletonModification2D::_setup_modification(SkeletonModificationStack2D *p_stack) {
	stack = p_stack;
	if (!stack) {
		is_setup = false;
		WARN_PRINT("Could not setup modification with name " + get_name());
		return;
	}
	is_setup = true;

	switch (modification_type) {
		case MODIFICATION_NONE:
			break;
		case MODIFICATION_LOOKAT: {
			SkeletonModification2D *d = _get_lookat();
			if (d && stack->skeleton && stack->skeleton->is_inside_tree()) {
				_resolve_bone_2d(d->bone2d_node, d->bone_idx);
			}
		} break;
		case MODIFICATION_CCDIK: {
			SkeletonModification2D *d = _get_ccdik();
			if (d && stack->skeleton && stack->skeleton->is_inside_tree()) {
				for (int i = 0; i < d->chain.size(); i++) {
					_resolve_bone_2d(tuple_get<1>(d->chain[i]), tuple_get<0>(d->chain.write[i]));
				}
			}
		} break;
		case MODIFICATION_FABRIK: {
			SkeletonModification2D *d = _get_fabrik();
			if (d && stack->skeleton && stack->skeleton->is_inside_tree()) {
				for (int i = 0; i < d->chain.size(); i++) {
					_resolve_bone_2d(tuple_get<1>(d->chain[i]), tuple_get<0>(d->chain.write[i]));
				}
			}
		} break;
		case MODIFICATION_JIGGLE: {
			SkeletonModification2D *d = _get_jiggle();
			if (d && stack->skeleton && stack->skeleton->is_inside_tree()) {
				for (int i = 0; i < d->chain.size(); i++) {
					Bone2D *bone_node = _resolve_bone_2d(tuple_get<1>(d->chain[i]), tuple_get<0>(d->chain.write[i]));
					if (bone_node) {
						Vector2 pos = bone_node->get_global_position();
						tuple_get<22>(d->chain.write[i]) = pos;
						tuple_get<21>(d->chain.write[i]) = pos;
						tuple_get<23>(d->chain.write[i]) = pos;
					}
				}
			}
		} break;
		case MODIFICATION_TWOBONEIK: {
			SkeletonModification2D *d = _get_twoboneik();
			if (d && stack->skeleton && stack->skeleton->is_inside_tree()) {
				_resolve_bone_2d(d->joint_one_bone2d_node, d->joint_one_bone_idx);
				_resolve_bone_2d(d->joint_two_bone2d_node, d->joint_two_bone_idx);
			}
		} break;
		case MODIFICATION_PHYSICALBONES: {
			SkeletonModification2D *d = _get_physicalbones();
			if (d && stack->skeleton && stack->skeleton->is_inside_tree()) {
				for (int i = 0; i < d->chain.size(); i++) {
					_resolve_bone_2d(tuple_get<2>(d->chain[i]), tuple_get<0>(d->chain.write[i]));
				}
			}
		} break;
		case MODIFICATION_STACKHOLDER: {
			SkeletonModification2D *d = _get_stackholder();
			if (d && d->held_modification_stack.is_valid()) {
				d->held_modification_stack->set_skeleton(stack->get_skeleton());
				d->held_modification_stack->setup();
			}
		} break;
	}
}

void SkeletonModification2D::_draw_editor_gizmo() {
	if (!enabled || !is_setup || !stack || !stack->skeleton) {
		return;
	}

	switch (modification_type) {
		case MODIFICATION_NONE:
		case MODIFICATION_FABRIK:
		case MODIFICATION_JIGGLE:
		case MODIFICATION_PHYSICALBONES:
			break;
		case MODIFICATION_LOOKAT: {
			const SkeletonModification2D *d = _get_lookat();
			if (d && d->bone_idx >= 0 && d->bone_idx < stack->skeleton->get_bone_count()) {
				Bone2D *operation_bone = stack->skeleton->get_bone(d->bone_idx);
				editor_draw_angle_constraints(operation_bone, d->constraint_angle_min, d->constraint_angle_max, d->enable_constraint, d->constraint_in_localspace, d->constraint_angle_invert);
			}
		} break;
		case MODIFICATION_CCDIK: {
			const SkeletonModification2D *d = _get_ccdik();
			if (d) {
				for (int i = 0; i < d->chain.size(); i++) {
					if (!tuple_get<9>(d->chain[i]) || tuple_get<0>(d->chain[i]) < 0 || tuple_get<0>(d->chain[i]) >= stack->skeleton->get_bone_count()) {
						continue;
					}
					Bone2D *operation_bone = stack->skeleton->get_bone(tuple_get<0>(d->chain[i]));
					editor_draw_angle_constraints(operation_bone, tuple_get<5>(d->chain[i]), tuple_get<6>(d->chain[i]), tuple_get<4>(d->chain[i]), tuple_get<8>(d->chain[i]), tuple_get<7>(d->chain[i]));
				}
			}
		} break;
		case MODIFICATION_TWOBONEIK: {
#ifdef TOOLS_ENABLED
			const SkeletonModification2D *d = _get_twoboneik();
			if (d && d->editor_draw_min_max && d->joint_one_bone_idx >= 0 && d->joint_one_bone_idx < stack->skeleton->get_bone_count()) {
				Bone2D *bone_one = stack->skeleton->get_bone(d->joint_one_bone_idx);
				if (bone_one) {
					const Color bone_ik_color = Color(1.0, 0.65, 0.0, 0.4);
					Vector2 origin = stack->skeleton->to_local(bone_one->get_global_position());
					stack->skeleton->draw_set_transform(origin);
					if (d->target_minimum_distance > 0.0f) {
						stack->skeleton->draw_arc(Vector2(0, 0), d->target_minimum_distance, 0.0f, float(Math::TAU), 32, bone_ik_color, 1.5f);
					}
					if (d->target_maximum_distance > 0.0f) {
						stack->skeleton->draw_arc(Vector2(0, 0), d->target_maximum_distance, 0.0f, float(Math::TAU), 32, bone_ik_color, 1.5f);
					}
				}
			}
#endif // TOOLS_ENABLED
		} break;
		case MODIFICATION_STACKHOLDER: {
			const SkeletonModification2D *d = _get_stackholder();
			if (d && d->held_modification_stack.is_valid()) {
				d->held_modification_stack->draw_editor_gizmos();
			}
		} break;
	}
}

void SkeletonModification2D::_execute(float p_delta) {
	if (!enabled || !is_setup || !stack || !stack->skeleton) {
		return;
	}

	switch (modification_type) {
		case MODIFICATION_NONE:
			break;
		case MODIFICATION_LOOKAT:
			_execute_lookat(p_delta);
			break;
		case MODIFICATION_CCDIK:
			_execute_ccdik(p_delta);
			break;
		case MODIFICATION_FABRIK:
			_execute_fabrik(p_delta);
			break;
		case MODIFICATION_JIGGLE:
			_execute_jiggle(p_delta);
			break;
		case MODIFICATION_TWOBONEIK:
			_execute_twoboneik(p_delta);
			break;
		case MODIFICATION_PHYSICALBONES:
			_execute_physicalbones(p_delta);
			break;
		case MODIFICATION_STACKHOLDER:
			_execute_stackholder(p_delta);
			break;
	}
}

// Solver implementations.

void SkeletonModification2D::_execute_lookat(float p_delta) {
	SkeletonModification2D *d = _get_lookat();
	if (!d) {
		return;
	}
	Bone2D *operation_bone = _resolve_bone_2d(d->bone2d_node, d->bone_idx);
	Node2D *target = _resolve_node_2d(target_node);
	if (!operation_bone || !target) {
		return;
	}

	Transform2D operation_transform = operation_bone->get_global_transform();
	operation_bone->look_at(target->get_global_position());
	operation_bone->set_rotation(operation_bone->get_rotation() - operation_bone->get_bone_angle() + d->additional_rotation);

	if (d->enable_constraint) {
		if (d->constraint_in_localspace) {
			operation_bone->set_rotation(clamp_angle(operation_bone->get_rotation(), d->constraint_angle_min, d->constraint_angle_max, d->constraint_angle_invert));
		} else {
			operation_bone->set_global_rotation(clamp_angle(operation_bone->get_global_rotation(), d->constraint_angle_min, d->constraint_angle_max, d->constraint_angle_invert));
		}
	}

	Transform2D solved_local = operation_bone->get_transform();
	operation_bone->set_global_transform(operation_transform.interpolate_with(operation_bone->get_global_transform(), stack->strength));
	stack->skeleton->set_bone_local_pose_override(d->bone_idx, solved_local, stack->strength, false);
}

void SkeletonModification2D::_execute_ccdik(float p_delta) {
	SkeletonModification2D *d = _get_ccdik();
	if (!d || d->chain.is_empty()) {
		return;
	}
	Node2D *target = _resolve_node_2d(target_node);
	Node2D *tip = _resolve_node_2d(d->tip_node);
	if (!target || !tip) {
		return;
	}

	for (int i = 0; i < d->chain.size(); i++) {
		_execute_ccdik_joint(i, target, tip);
	}
}

void SkeletonModification2D::_execute_ccdik_joint(int p_joint_idx, Node2D *p_target, Node2D *p_tip) {
	SkeletonModification2D *d = _get_ccdik();
	if (!d || p_joint_idx < 0 || p_joint_idx >= d->chain.size()) {
		return;
	}
	JointData &j = d->chain.write[p_joint_idx];
	Bone2D *operation_bone = _resolve_bone_2d(tuple_get<1>(j), tuple_get<0>(j));
	if (!operation_bone) {
		return;
	}

	Transform2D prev_global = operation_bone->get_global_transform();
	if (tuple_get<3>(j)) {
		operation_bone->look_at(p_target->get_global_position());
		operation_bone->set_rotation(operation_bone->get_rotation() - operation_bone->get_bone_angle());
	} else {
		Vector2 joint_pos = operation_bone->get_global_position();
		float tip_angle = joint_pos.angle_to_point(p_tip->get_global_position());
		float target_angle = joint_pos.angle_to_point(p_target->get_global_position());
		operation_bone->set_global_rotation(operation_bone->get_global_rotation() + (target_angle - tip_angle));
	}

	if (tuple_get<4>(j)) {
		if (tuple_get<8>(j)) {
			operation_bone->set_rotation(clamp_angle(operation_bone->get_rotation(), tuple_get<5>(j), tuple_get<6>(j), tuple_get<7>(j)));
		} else {
			operation_bone->set_global_rotation(clamp_angle(operation_bone->get_global_rotation(), tuple_get<5>(j), tuple_get<6>(j), tuple_get<7>(j)));
		}
	}

	Transform2D solved_local = operation_bone->get_transform();
	operation_bone->set_global_transform(prev_global.interpolate_with(operation_bone->get_global_transform(), stack->strength));
	stack->skeleton->set_bone_local_pose_override(tuple_get<0>(j), solved_local, stack->strength, false);
}

void SkeletonModification2D::_execute_fabrik(float p_delta) {
	SkeletonModification2D *d = _get_fabrik();
	if (!d || d->chain.size() < 2) {
		return;
	}
	Node2D *target = _resolve_node_2d(target_node);
	if (!target) {
		return;
	}

	const int chain_len = d->chain.size();
	d->transform_chain.resize(chain_len);
	for (int i = 0; i < chain_len; i++) {
		Bone2D *b = _resolve_bone_2d(tuple_get<1>(d->chain[i]), tuple_get<0>(d->chain.write[i]));
		if (!b) {
			return;
		}
		d->transform_chain.write[i] = b->get_global_transform();
	}

	d->origin_global_pose = d->transform_chain[0];
	d->target_global_pose = target->get_global_transform();

	Bone2D *final_bone = stack->skeleton->get_bone(tuple_get<0>(d->chain[chain_len - 1]));
	float final_length = final_bone->get_length();
	float final_angle = d->transform_chain[chain_len - 1].get_rotation() + final_bone->get_bone_angle();
	Vector2 final_tip = d->transform_chain[chain_len - 1].get_origin() + Vector2(Math::cos(final_angle), Math::sin(final_angle)) * final_length;

	int iterations = 0;
	while (final_tip.distance_to(d->target_global_pose.get_origin()) > d->chain_tolerance && iterations < d->chain_max_iterations) {
		_fabrik_chain_backwards();
		_fabrik_chain_forwards();
		final_angle = d->transform_chain[chain_len - 1].get_rotation() + final_bone->get_bone_angle();
		final_tip = d->transform_chain[chain_len - 1].get_origin() + Vector2(Math::cos(final_angle), Math::sin(final_angle)) * final_length;
		iterations++;
	}

	for (int i = 0; i < chain_len; i++) {
		Bone2D *b = stack->skeleton->get_bone(tuple_get<0>(d->chain[i]));
		Transform2D prev_global = b->get_global_transform();
		Transform2D next_global = d->transform_chain[i];
		if (i == chain_len - 1 && tuple_get<11>(d->chain[i])) {
			next_global.set_rotation(d->target_global_pose.get_rotation());
		}
		b->set_global_transform(prev_global.interpolate_with(next_global, stack->strength));
		stack->skeleton->set_bone_local_pose_override(tuple_get<0>(d->chain[i]), b->get_transform(), stack->strength, false);
	}
}

void SkeletonModification2D::_fabrik_chain_backwards() {
	SkeletonModification2D *d = _get_fabrik();
	const int last_idx = d->chain.size() - 1;
	Bone2D *last_bone = stack->skeleton->get_bone(tuple_get<0>(d->chain[last_idx]));
	float last_angle = d->transform_chain[last_idx].get_rotation() + last_bone->get_bone_angle();
	Vector2 dir = Vector2(Math::cos(last_angle), Math::sin(last_angle));
	d->transform_chain.write[last_idx].set_origin(d->target_global_pose.get_origin() - dir * last_bone->get_length());

	for (int i = last_idx; i >= 1; i--) {
		Vector2 next_origin = d->transform_chain[i].get_origin();
		Vector2 curr_origin = d->transform_chain[i - 1].get_origin() + tuple_get<10>(d->chain[i - 1]);
		Bone2D *prev_bone = stack->skeleton->get_bone(tuple_get<0>(d->chain[i - 1]));
		Vector2 to_prev = (curr_origin - next_origin).normalized();
		d->transform_chain.write[i - 1].set_origin(next_origin + to_prev * prev_bone->get_length());
	}
}

void SkeletonModification2D::_fabrik_chain_forwards() {
	SkeletonModification2D *d = _get_fabrik();
	d->transform_chain.write[0].set_origin(d->origin_global_pose.get_origin());
	const int chain_len = d->chain.size();

	for (int i = 0; i < chain_len - 1; i++) {
		Bone2D *curr_bone = stack->skeleton->get_bone(tuple_get<0>(d->chain[i]));
		Vector2 curr_origin = d->transform_chain[i].get_origin();
		Vector2 next_origin = d->transform_chain[i + 1].get_origin();
		float angle = curr_origin.angle_to_point(next_origin);
		d->transform_chain.write[i].set_rotation(angle - curr_bone->get_bone_angle());
		d->transform_chain.write[i + 1].set_origin(curr_origin + Vector2(Math::cos(angle), Math::sin(angle)) * curr_bone->get_length());
	}

	Bone2D *last_bone = stack->skeleton->get_bone(tuple_get<0>(d->chain[chain_len - 1]));
	Vector2 last_origin = d->transform_chain[chain_len - 1].get_origin();
	float target_angle = last_origin.angle_to_point(d->target_global_pose.get_origin());
	d->transform_chain.write[chain_len - 1].set_rotation(target_angle - last_bone->get_bone_angle());
}

void SkeletonModification2D::_execute_jiggle(float p_delta) {
	SkeletonModification2D *d = _get_jiggle();
	if (!d || d->chain.is_empty()) {
		return;
	}
	Node2D *target = _resolve_node_2d(target_node);
	if (!target) {
		return;
	}
	for (int i = 0; i < d->chain.size(); i++) {
		_execute_jiggle_joint(i, target, p_delta);
	}
}

void SkeletonModification2D::_execute_jiggle_joint(int p_joint_idx, Node2D *p_target, float p_delta) {
	SkeletonModification2D *d = _get_jiggle();
	if (!d || p_joint_idx < 0 || p_joint_idx >= d->chain.size()) {
		return;
	}
	JointData &j = d->chain.write[p_joint_idx];
	Bone2D *operation_bone = _resolve_bone_2d(tuple_get<1>(j), tuple_get<0>(j));
	if (!operation_bone) {
		return;
	}

	Vector2 target_pos = p_target->get_global_position();
	float eff_mass = MAX(tuple_get<14>(j), CMP_EPSILON);
	tuple_get<18>(j) = (target_pos - tuple_get<22>(j)) * tuple_get<13>(j) * p_delta;
	if (tuple_get<16>(j)) {
		tuple_get<18>(j) += tuple_get<17>(j) * p_delta;
	}
	tuple_get<19>(j) = tuple_get<18>(j) / eff_mass;
	tuple_get<20>(j) += tuple_get<19>(j) * (1.0f - tuple_get<15>(j));
	tuple_get<22>(j) += tuple_get<20>(j) + tuple_get<18>(j);
	tuple_get<22>(j) = tuple_get<22>(j) - tuple_get<21>(j) + operation_bone->get_global_position();
	tuple_get<21>(j) = operation_bone->get_global_position();

	Transform2D prev_global = operation_bone->get_global_transform();
	operation_bone->look_at(tuple_get<22>(j));
	operation_bone->set_rotation(operation_bone->get_rotation() - operation_bone->get_bone_angle());
	Transform2D solved_local = operation_bone->get_transform();
	operation_bone->set_global_transform(prev_global.interpolate_with(operation_bone->get_global_transform(), stack->strength));
	stack->skeleton->set_bone_local_pose_override(tuple_get<0>(j), solved_local, stack->strength, false);
}

void SkeletonModification2D::_execute_twoboneik(float p_delta) {
	SkeletonModification2D *d = _get_twoboneik();
	if (!d) {
		return;
	}
	Node2D *target = _resolve_node_2d(target_node);
	Bone2D *bone_one = _resolve_bone_2d(d->joint_one_bone2d_node, d->joint_one_bone_idx);
	Bone2D *bone_two = _resolve_bone_2d(d->joint_two_bone2d_node, d->joint_two_bone_idx);
	if (!target || !bone_one || !bone_two) {
		return;
	}

	Transform2D prev_one = bone_one->get_global_transform();
	Transform2D prev_two = bone_two->get_global_transform();

	Vector2 origin = bone_one->get_global_position();
	Vector2 target_diff = target->get_global_position() - origin;
	float target_dist = target_diff.length();
	if (d->target_minimum_distance > 0.0f && target_dist < d->target_minimum_distance) {
		target_dist = d->target_minimum_distance;
	}
	if (d->target_maximum_distance > 0.0f && target_dist > d->target_maximum_distance) {
		target_dist = d->target_maximum_distance;
	}

	float len_one = bone_one->get_length();
	float len_two = bone_two->get_length();
	float total_len = len_one + len_two;

	float base_angle = target_diff.angle();
	if (target_dist >= total_len || Math::is_zero_approx(len_one) || Math::is_zero_approx(len_two)) {
		bone_one->set_global_rotation(base_angle - bone_one->get_bone_angle());
		bone_two->set_global_rotation(base_angle - bone_two->get_bone_angle());
	} else {
		float clamped_dist = MAX(target_dist, Math::abs(len_one - len_two) + CMP_EPSILON);
		float cos_a = CLAMP((clamped_dist * clamped_dist + len_one * len_one - len_two * len_two) / (2.0f * clamped_dist * len_one), -1.0f, 1.0f);
		float cos_b = CLAMP((len_one * len_one + len_two * len_two - clamped_dist * clamped_dist) / (2.0f * len_one * len_two), -1.0f, 1.0f);
		float angle_a = Math::acos(cos_a);
		float angle_b = Math::acos(cos_b);
		if (d->flip_bend_direction) {
			angle_a = -angle_a;
			angle_b = -angle_b;
		}
		float rot_one = base_angle - angle_a;
		float rot_two = rot_one + float(Math::PI) - angle_b;
		bone_one->set_global_rotation(rot_one - bone_one->get_bone_angle());
		bone_two->set_global_rotation(rot_two - bone_two->get_bone_angle());
	}

	Transform2D solved_one = bone_one->get_transform();
	Transform2D solved_two = bone_two->get_transform();
	bone_one->set_global_transform(prev_one.interpolate_with(bone_one->get_global_transform(), stack->strength));
	bone_two->set_global_transform(prev_two.interpolate_with(bone_two->get_global_transform(), stack->strength));
	stack->skeleton->set_bone_local_pose_override(d->joint_one_bone_idx, solved_one, stack->strength, false);
	stack->skeleton->set_bone_local_pose_override(d->joint_two_bone_idx, solved_two, stack->strength, false);
}

void SkeletonModification2D::_execute_physicalbones(float p_delta) {
	SkeletonModification2D *d = _get_physicalbones();
	if (!d || !d->simulation_active) {
		return;
	}
	for (int i = 0; i < d->chain.size(); i++) {
		JointData &j = d->chain.write[i];
		if (!tuple_get<24>(j)) {
			continue;
		}
		Node2D *phys_node = _resolve_node_2d(tuple_get<2>(j));
		if (!phys_node || tuple_get<0>(j) < 0 || tuple_get<0>(j) >= stack->skeleton->get_bone_count()) {
			continue;
		}
		Bone2D *bone_node = stack->skeleton->get_bone(tuple_get<0>(j));
		if (!bone_node) {
			continue;
		}
		Transform2D prev_global = bone_node->get_global_transform();
		bone_node->set_global_transform(prev_global.interpolate_with(phys_node->get_global_transform(), stack->strength));
		stack->skeleton->set_bone_local_pose_override(tuple_get<0>(j), bone_node->get_transform(), stack->strength, false);
	}
}

void SkeletonModification2D::_execute_stackholder(float p_delta) {
	SkeletonModification2D *d = _get_stackholder();
	if (d && d->held_modification_stack.is_valid()) {
		d->held_modification_stack->execute(p_delta, execution_mode);
	}
}

// Shared target node.

void SkeletonModification2D::set_target_node(const NodePath &p_target_node) {
	target_node = p_target_node;
}

NodePath SkeletonModification2D::get_target_node() const {
	return target_node;
}

// LookAt accessors.

void SkeletonModification2D::set_bone2d_node(const NodePath &p_target_node) {
	_ensure_mode(MODIFICATION_LOOKAT);
	SkeletonModification2D *d = _get_lookat();
	ERR_FAIL_NULL(d);
	d->bone2d_node = p_target_node;
	if (is_setup) {
		_resolve_bone_2d(d->bone2d_node, d->bone_idx);
	}
}

NodePath SkeletonModification2D::get_bone2d_node() const {
	const SkeletonModification2D *d = _get_lookat();
	return d ? d->bone2d_node : NodePath();
}

void SkeletonModification2D::set_bone_index(int p_idx) {
	_ensure_mode(MODIFICATION_LOOKAT);
	SkeletonModification2D *d = _get_lookat();
	ERR_FAIL_NULL(d);
	d->bone_idx = p_idx;
	if (is_setup && stack && stack->skeleton && p_idx >= 0 && p_idx < stack->skeleton->get_bone_count()) {
		Bone2D *b = stack->skeleton->get_bone(p_idx);
		if (b) {
			d->bone2d_node = stack->skeleton->get_path_to(b);
		}
	}
}

int SkeletonModification2D::get_bone_index() const {
	const SkeletonModification2D *d = _get_lookat();
	return d ? d->bone_idx : -1;
}

void SkeletonModification2D::set_additional_rotation(float p_rotation) {
	_ensure_mode(MODIFICATION_LOOKAT);
	SkeletonModification2D *d = _get_lookat();
	ERR_FAIL_NULL(d);
	d->additional_rotation = p_rotation;
}

float SkeletonModification2D::get_additional_rotation() const {
	const SkeletonModification2D *d = _get_lookat();
	return d ? d->additional_rotation : 0.0f;
}

void SkeletonModification2D::set_enable_constraint(bool p_constraint) {
	_ensure_mode(MODIFICATION_LOOKAT);
	SkeletonModification2D *d = _get_lookat();
	ERR_FAIL_NULL(d);
	d->enable_constraint = p_constraint;
#ifdef TOOLS_ENABLED
	if (stack && is_setup) {
		stack->set_editor_gizmos_dirty(true);
	}
#endif // TOOLS_ENABLED
}

bool SkeletonModification2D::get_enable_constraint() const {
	const SkeletonModification2D *d = _get_lookat();
	return d ? d->enable_constraint : false;
}

void SkeletonModification2D::set_constraint_angle_min(float p_angle_min) {
	_ensure_mode(MODIFICATION_LOOKAT);
	SkeletonModification2D *d = _get_lookat();
	ERR_FAIL_NULL(d);
	d->constraint_angle_min = p_angle_min;
#ifdef TOOLS_ENABLED
	if (stack && is_setup) {
		stack->set_editor_gizmos_dirty(true);
	}
#endif // TOOLS_ENABLED
}

float SkeletonModification2D::get_constraint_angle_min() const {
	const SkeletonModification2D *d = _get_lookat();
	return d ? d->constraint_angle_min : 0.0f;
}

void SkeletonModification2D::set_constraint_angle_max(float p_angle_max) {
	_ensure_mode(MODIFICATION_LOOKAT);
	SkeletonModification2D *d = _get_lookat();
	ERR_FAIL_NULL(d);
	d->constraint_angle_max = p_angle_max;
#ifdef TOOLS_ENABLED
	if (stack && is_setup) {
		stack->set_editor_gizmos_dirty(true);
	}
#endif // TOOLS_ENABLED
}

float SkeletonModification2D::get_constraint_angle_max() const {
	const SkeletonModification2D *d = _get_lookat();
	return d ? d->constraint_angle_max : float(Math::TAU);
}

void SkeletonModification2D::set_constraint_angle_invert(bool p_invert) {
	_ensure_mode(MODIFICATION_LOOKAT);
	SkeletonModification2D *d = _get_lookat();
	ERR_FAIL_NULL(d);
	d->constraint_angle_invert = p_invert;
#ifdef TOOLS_ENABLED
	if (stack && is_setup) {
		stack->set_editor_gizmos_dirty(true);
	}
#endif // TOOLS_ENABLED
}

bool SkeletonModification2D::get_constraint_angle_invert() const {
	const SkeletonModification2D *d = _get_lookat();
	return d ? d->constraint_angle_invert : false;
}

void SkeletonModification2D::set_constraint_in_localspace(bool p_constraint_in_localspace) {
	_ensure_mode(MODIFICATION_LOOKAT);
	SkeletonModification2D *d = _get_lookat();
	ERR_FAIL_NULL(d);
	d->constraint_in_localspace = p_constraint_in_localspace;
#ifdef TOOLS_ENABLED
	if (stack && is_setup) {
		stack->set_editor_gizmos_dirty(true);
	}
#endif // TOOLS_ENABLED
}

bool SkeletonModification2D::get_constraint_in_localspace() const {
	const SkeletonModification2D *d = _get_lookat();
	return d ? d->constraint_in_localspace : true;
}

// CCDIK accessors.

void SkeletonModification2D::set_tip_node(const NodePath &p_tip_node) {
	_ensure_mode(MODIFICATION_CCDIK);
	SkeletonModification2D *d = _get_ccdik();
	ERR_FAIL_NULL(d);
	d->tip_node = p_tip_node;
}

NodePath SkeletonModification2D::get_tip_node() const {
	const SkeletonModification2D *d = _get_ccdik();
	return d ? d->tip_node : NodePath();
}

int SkeletonModification2D::get_ccdik_data_chain_length() const {
	const SkeletonModification2D *d = _get_ccdik();
	return d ? d->chain.size() : 0;
}

void SkeletonModification2D::set_ccdik_data_chain_length(int p_new_length) {
	ERR_FAIL_COND(p_new_length < 0);
	_ensure_mode(MODIFICATION_CCDIK);
	SkeletonModification2D *d = _get_ccdik();
	ERR_FAIL_NULL(d);
	int old_len = d->chain.size();
	d->chain.resize(p_new_length);
	for (int i = old_len; i < p_new_length; i++) {
		d->chain.write[i] = make_joint_data();
	}
}

void SkeletonModification2D::set_ccdik_joint_bone2d_node(int p_joint_idx, const NodePath &p_target_node) {
	SkeletonModification2D *d = _get_ccdik();
	ERR_FAIL_NULL(d);
	ERR_FAIL_INDEX_MSG(p_joint_idx, d->chain.size(), "CCDIK joint out of range!");
	tuple_get<1>(d->chain.write[p_joint_idx]) = p_target_node;
	if (is_setup) {
		_resolve_bone_2d(p_target_node, tuple_get<0>(d->chain.write[p_joint_idx]));
	}
}

NodePath SkeletonModification2D::get_ccdik_joint_bone2d_node(int p_joint_idx) const {
	const SkeletonModification2D *d = _get_ccdik();
	ERR_FAIL_NULL_V(d, NodePath());
	ERR_FAIL_INDEX_V_MSG(p_joint_idx, d->chain.size(), NodePath(), "CCDIK joint out of range!");
	return tuple_get<1>(d->chain[p_joint_idx]);
}

void SkeletonModification2D::set_ccdik_joint_bone_index(int p_joint_idx, int p_bone_idx) {
	SkeletonModification2D *d = _get_ccdik();
	ERR_FAIL_NULL(d);
	ERR_FAIL_INDEX_MSG(p_joint_idx, d->chain.size(), "CCDIK joint out of range!");
	tuple_get<0>(d->chain.write[p_joint_idx]) = p_bone_idx;
	if (is_setup && stack && stack->skeleton && p_bone_idx >= 0 && p_bone_idx < stack->skeleton->get_bone_count()) {
		Bone2D *b = stack->skeleton->get_bone(p_bone_idx);
		if (b) {
			tuple_get<1>(d->chain.write[p_joint_idx]) = stack->skeleton->get_path_to(b);
		}
	}
}

int SkeletonModification2D::get_ccdik_joint_bone_index(int p_joint_idx) const {
	const SkeletonModification2D *d = _get_ccdik();
	ERR_FAIL_NULL_V(d, -1);
	ERR_FAIL_INDEX_V_MSG(p_joint_idx, d->chain.size(), -1, "CCDIK joint out of range!");
	return tuple_get<0>(d->chain[p_joint_idx]);
}

void SkeletonModification2D::set_ccdik_joint_rotate_from_joint(int p_joint_idx, bool p_rotate_from_joint) {
	SkeletonModification2D *d = _get_ccdik();
	ERR_FAIL_NULL(d);
	ERR_FAIL_INDEX_MSG(p_joint_idx, d->chain.size(), "CCDIK joint out of range!");
	tuple_get<3>(d->chain.write[p_joint_idx]) = p_rotate_from_joint;
}

bool SkeletonModification2D::get_ccdik_joint_rotate_from_joint(int p_joint_idx) const {
	const SkeletonModification2D *d = _get_ccdik();
	ERR_FAIL_NULL_V(d, false);
	ERR_FAIL_INDEX_V_MSG(p_joint_idx, d->chain.size(), false, "CCDIK joint out of range!");
	return tuple_get<3>(d->chain[p_joint_idx]);
}

void SkeletonModification2D::set_ccdik_joint_enable_constraint(int p_joint_idx, bool p_constraint) {
	SkeletonModification2D *d = _get_ccdik();
	ERR_FAIL_NULL(d);
	ERR_FAIL_INDEX_MSG(p_joint_idx, d->chain.size(), "CCDIK joint out of range!");
	tuple_get<4>(d->chain.write[p_joint_idx]) = p_constraint;
#ifdef TOOLS_ENABLED
	if (stack && is_setup) {
		stack->set_editor_gizmos_dirty(true);
	}
#endif // TOOLS_ENABLED
}

bool SkeletonModification2D::get_ccdik_joint_enable_constraint(int p_joint_idx) const {
	const SkeletonModification2D *d = _get_ccdik();
	ERR_FAIL_NULL_V(d, false);
	ERR_FAIL_INDEX_V_MSG(p_joint_idx, d->chain.size(), false, "CCDIK joint out of range!");
	return tuple_get<4>(d->chain[p_joint_idx]);
}

void SkeletonModification2D::set_ccdik_joint_constraint_angle_min(int p_joint_idx, float p_angle_min) {
	SkeletonModification2D *d = _get_ccdik();
	ERR_FAIL_NULL(d);
	ERR_FAIL_INDEX_MSG(p_joint_idx, d->chain.size(), "CCDIK joint out of range!");
	tuple_get<5>(d->chain.write[p_joint_idx]) = p_angle_min;
#ifdef TOOLS_ENABLED
	if (stack && is_setup) {
		stack->set_editor_gizmos_dirty(true);
	}
#endif // TOOLS_ENABLED
}

float SkeletonModification2D::get_ccdik_joint_constraint_angle_min(int p_joint_idx) const {
	const SkeletonModification2D *d = _get_ccdik();
	ERR_FAIL_NULL_V(d, 0.0f);
	ERR_FAIL_INDEX_V_MSG(p_joint_idx, d->chain.size(), 0.0f, "CCDIK joint out of range!");
	return tuple_get<5>(d->chain[p_joint_idx]);
}

void SkeletonModification2D::set_ccdik_joint_constraint_angle_max(int p_joint_idx, float p_angle_max) {
	SkeletonModification2D *d = _get_ccdik();
	ERR_FAIL_NULL(d);
	ERR_FAIL_INDEX_MSG(p_joint_idx, d->chain.size(), "CCDIK joint out of range!");
	tuple_get<6>(d->chain.write[p_joint_idx]) = p_angle_max;
#ifdef TOOLS_ENABLED
	if (stack && is_setup) {
		stack->set_editor_gizmos_dirty(true);
	}
#endif // TOOLS_ENABLED
}

float SkeletonModification2D::get_ccdik_joint_constraint_angle_max(int p_joint_idx) const {
	const SkeletonModification2D *d = _get_ccdik();
	ERR_FAIL_NULL_V(d, 0.0f);
	ERR_FAIL_INDEX_V_MSG(p_joint_idx, d->chain.size(), 0.0f, "CCDIK joint out of range!");
	return tuple_get<6>(d->chain[p_joint_idx]);
}

void SkeletonModification2D::set_ccdik_joint_constraint_angle_invert(int p_joint_idx, bool p_invert) {
	SkeletonModification2D *d = _get_ccdik();
	ERR_FAIL_NULL(d);
	ERR_FAIL_INDEX_MSG(p_joint_idx, d->chain.size(), "CCDIK joint out of range!");
	tuple_get<7>(d->chain.write[p_joint_idx]) = p_invert;
#ifdef TOOLS_ENABLED
	if (stack && is_setup) {
		stack->set_editor_gizmos_dirty(true);
	}
#endif // TOOLS_ENABLED
}

bool SkeletonModification2D::get_ccdik_joint_constraint_angle_invert(int p_joint_idx) const {
	const SkeletonModification2D *d = _get_ccdik();
	ERR_FAIL_NULL_V(d, false);
	ERR_FAIL_INDEX_V_MSG(p_joint_idx, d->chain.size(), false, "CCDIK joint out of range!");
	return tuple_get<7>(d->chain[p_joint_idx]);
}

void SkeletonModification2D::set_ccdik_joint_constraint_in_localspace(int p_joint_idx, bool p_constraint_in_localspace) {
	SkeletonModification2D *d = _get_ccdik();
	ERR_FAIL_NULL(d);
	ERR_FAIL_INDEX_MSG(p_joint_idx, d->chain.size(), "CCDIK joint out of range!");
	tuple_get<8>(d->chain.write[p_joint_idx]) = p_constraint_in_localspace;
#ifdef TOOLS_ENABLED
	if (stack && is_setup) {
		stack->set_editor_gizmos_dirty(true);
	}
#endif // TOOLS_ENABLED
}

bool SkeletonModification2D::get_ccdik_joint_constraint_in_localspace(int p_joint_idx) const {
	const SkeletonModification2D *d = _get_ccdik();
	ERR_FAIL_NULL_V(d, false);
	ERR_FAIL_INDEX_V_MSG(p_joint_idx, d->chain.size(), false, "CCDIK joint out of range!");
	return tuple_get<8>(d->chain[p_joint_idx]);
}

void SkeletonModification2D::set_ccdik_joint_editor_draw_gizmo(int p_joint_idx, bool p_draw_gizmo) {
	SkeletonModification2D *d = _get_ccdik();
	ERR_FAIL_NULL(d);
	ERR_FAIL_INDEX_MSG(p_joint_idx, d->chain.size(), "CCDIK joint out of range!");
	tuple_get<9>(d->chain.write[p_joint_idx]) = p_draw_gizmo;
#ifdef TOOLS_ENABLED
	if (stack && is_setup) {
		stack->set_editor_gizmos_dirty(true);
	}
#endif // TOOLS_ENABLED
}

bool SkeletonModification2D::get_ccdik_joint_editor_draw_gizmo(int p_joint_idx) const {
	const SkeletonModification2D *d = _get_ccdik();
	ERR_FAIL_NULL_V(d, false);
	ERR_FAIL_INDEX_V_MSG(p_joint_idx, d->chain.size(), false, "CCDIK joint out of range!");
	return tuple_get<9>(d->chain[p_joint_idx]);
}

// FABRIK accessors.

int SkeletonModification2D::get_fabrik_data_chain_length() const {
	const SkeletonModification2D *d = _get_fabrik();
	return d ? d->chain.size() : 0;
}

void SkeletonModification2D::set_fabrik_data_chain_length(int p_new_length) {
	ERR_FAIL_COND(p_new_length < 0);
	_ensure_mode(MODIFICATION_FABRIK);
	SkeletonModification2D *d = _get_fabrik();
	ERR_FAIL_NULL(d);
	int old_len = d->chain.size();
	d->chain.resize(p_new_length);
	for (int i = old_len; i < p_new_length; i++) {
		d->chain.write[i] = make_joint_data();
	}
}

void SkeletonModification2D::set_fabrik_joint_bone2d_node(int p_joint_idx, const NodePath &p_target_node) {
	SkeletonModification2D *d = _get_fabrik();
	ERR_FAIL_NULL(d);
	ERR_FAIL_INDEX_MSG(p_joint_idx, d->chain.size(), "FABRIK joint out of range!");
	tuple_get<1>(d->chain.write[p_joint_idx]) = p_target_node;
	if (is_setup) {
		_resolve_bone_2d(p_target_node, tuple_get<0>(d->chain.write[p_joint_idx]));
	}
}

NodePath SkeletonModification2D::get_fabrik_joint_bone2d_node(int p_joint_idx) const {
	const SkeletonModification2D *d = _get_fabrik();
	ERR_FAIL_NULL_V(d, NodePath());
	ERR_FAIL_INDEX_V_MSG(p_joint_idx, d->chain.size(), NodePath(), "FABRIK joint out of range!");
	return tuple_get<1>(d->chain[p_joint_idx]);
}

void SkeletonModification2D::set_fabrik_joint_bone_index(int p_joint_idx, int p_bone_idx) {
	SkeletonModification2D *d = _get_fabrik();
	ERR_FAIL_NULL(d);
	ERR_FAIL_INDEX_MSG(p_joint_idx, d->chain.size(), "FABRIK joint out of range!");
	tuple_get<0>(d->chain.write[p_joint_idx]) = p_bone_idx;
	if (is_setup && stack && stack->skeleton && p_bone_idx >= 0 && p_bone_idx < stack->skeleton->get_bone_count()) {
		Bone2D *b = stack->skeleton->get_bone(p_bone_idx);
		if (b) {
			tuple_get<1>(d->chain.write[p_joint_idx]) = stack->skeleton->get_path_to(b);
		}
	}
}

int SkeletonModification2D::get_fabrik_joint_bone_index(int p_joint_idx) const {
	const SkeletonModification2D *d = _get_fabrik();
	ERR_FAIL_NULL_V(d, -1);
	ERR_FAIL_INDEX_V_MSG(p_joint_idx, d->chain.size(), -1, "FABRIK joint out of range!");
	return tuple_get<0>(d->chain[p_joint_idx]);
}

void SkeletonModification2D::set_fabrik_joint_magnet_position(int p_joint_idx, Vector2 p_magnet_position) {
	SkeletonModification2D *d = _get_fabrik();
	ERR_FAIL_NULL(d);
	ERR_FAIL_INDEX_MSG(p_joint_idx, d->chain.size(), "FABRIK joint out of range!");
	tuple_get<10>(d->chain.write[p_joint_idx]) = p_magnet_position;
}

Vector2 SkeletonModification2D::get_fabrik_joint_magnet_position(int p_joint_idx) const {
	const SkeletonModification2D *d = _get_fabrik();
	ERR_FAIL_NULL_V(d, Vector2());
	ERR_FAIL_INDEX_V_MSG(p_joint_idx, d->chain.size(), Vector2(), "FABRIK joint out of range!");
	return tuple_get<10>(d->chain[p_joint_idx]);
}

void SkeletonModification2D::set_fabrik_joint_use_target_rotation(int p_joint_idx, bool p_use_target_rotation) {
	SkeletonModification2D *d = _get_fabrik();
	ERR_FAIL_NULL(d);
	ERR_FAIL_INDEX_MSG(p_joint_idx, d->chain.size(), "FABRIK joint out of range!");
	tuple_get<11>(d->chain.write[p_joint_idx]) = p_use_target_rotation;
}

bool SkeletonModification2D::get_fabrik_joint_use_target_rotation(int p_joint_idx) const {
	const SkeletonModification2D *d = _get_fabrik();
	ERR_FAIL_NULL_V(d, false);
	ERR_FAIL_INDEX_V_MSG(p_joint_idx, d->chain.size(), false, "FABRIK joint out of range!");
	return tuple_get<11>(d->chain[p_joint_idx]);
}

void SkeletonModification2D::set_chain_tolerance(float p_tolerance) {
	_ensure_mode(MODIFICATION_FABRIK);
	SkeletonModification2D *d = _get_fabrik();
	ERR_FAIL_NULL(d);
	ERR_FAIL_COND(p_tolerance <= 0.0f);
	d->chain_tolerance = p_tolerance;
}

float SkeletonModification2D::get_chain_tolerance() const {
	const SkeletonModification2D *d = _get_fabrik();
	return d ? d->chain_tolerance : 0.01f;
}

void SkeletonModification2D::set_chain_max_iterations(int p_iterations) {
	_ensure_mode(MODIFICATION_FABRIK);
	SkeletonModification2D *d = _get_fabrik();
	ERR_FAIL_NULL(d);
	ERR_FAIL_COND(p_iterations < 1);
	d->chain_max_iterations = p_iterations;
}

int SkeletonModification2D::get_chain_max_iterations() const {
	const SkeletonModification2D *d = _get_fabrik();
	return d ? d->chain_max_iterations : 10;
}

// Jiggle accessors.

void SkeletonModification2D::_update_jiggle_joint_data() {
	SkeletonModification2D *d = _get_jiggle();
	if (!d) {
		return;
	}
	for (int i = 0; i < d->chain.size(); i++) {
		if (!tuple_get<12>(d->chain[i])) {
			tuple_get<13>(d->chain.write[i]) = d->stiffness;
			tuple_get<14>(d->chain.write[i]) = d->mass;
			tuple_get<15>(d->chain.write[i]) = d->damping;
			tuple_get<16>(d->chain.write[i]) = d->use_gravity;
			tuple_get<17>(d->chain.write[i]) = d->gravity;
		}
	}
}

void SkeletonModification2D::reset() {
	SkeletonModification2D *d = _get_jiggle();
	if (!d || !is_setup || !stack || !stack->skeleton) {
		return;
	}
	for (int i = 0; i < d->chain.size(); i++) {
		const int b_idx = tuple_get<0>(d->chain[i]);
		if (b_idx < 0 || b_idx >= stack->skeleton->get_bone_count()) {
			continue;
		}
		Bone2D *b = stack->skeleton->get_bone(b_idx);
		if (b) {
			Vector2 bone_pos = b->get_global_position();
			tuple_get<22>(d->chain.write[i]) = bone_pos;
			tuple_get<21>(d->chain.write[i]) = bone_pos;
			tuple_get<23>(d->chain.write[i]) = bone_pos;
			tuple_get<20>(d->chain.write[i]) = Vector2(0, 0);
			tuple_get<19>(d->chain.write[i]) = Vector2(0, 0);
			tuple_get<18>(d->chain.write[i]) = Vector2(0, 0);
		}
	}
}

void SkeletonModification2D::set_stiffness(float p_stiffness) {
	ERR_FAIL_COND_MSG(p_stiffness < 0, "Stiffness cannot be set to a negative value!");
	_ensure_mode(MODIFICATION_JIGGLE);
	SkeletonModification2D *d = _get_jiggle();
	ERR_FAIL_NULL(d);
	d->stiffness = p_stiffness;
	_update_jiggle_joint_data();
}

float SkeletonModification2D::get_stiffness() const {
	const SkeletonModification2D *d = _get_jiggle();
	return d ? d->stiffness : 3.0f;
}

void SkeletonModification2D::set_mass(float p_mass) {
	ERR_FAIL_COND_MSG(p_mass < 0, "Mass cannot be set to a negative value!");
	_ensure_mode(MODIFICATION_JIGGLE);
	SkeletonModification2D *d = _get_jiggle();
	ERR_FAIL_NULL(d);
	d->mass = p_mass;
	_update_jiggle_joint_data();
}

float SkeletonModification2D::get_mass() const {
	const SkeletonModification2D *d = _get_jiggle();
	return d ? d->mass : 0.75f;
}

void SkeletonModification2D::set_damping(float p_damping) {
	ERR_FAIL_COND_MSG(p_damping < 0, "Damping cannot be set to a negative value!");
	ERR_FAIL_COND_MSG(p_damping > 1, "Damping cannot be more than one!");
	_ensure_mode(MODIFICATION_JIGGLE);
	SkeletonModification2D *d = _get_jiggle();
	ERR_FAIL_NULL(d);
	d->damping = p_damping;
	_update_jiggle_joint_data();
}

float SkeletonModification2D::get_damping() const {
	const SkeletonModification2D *d = _get_jiggle();
	return d ? d->damping : 0.75f;
}

void SkeletonModification2D::set_use_gravity(bool p_use_gravity) {
	_ensure_mode(MODIFICATION_JIGGLE);
	SkeletonModification2D *d = _get_jiggle();
	ERR_FAIL_NULL(d);
	d->use_gravity = p_use_gravity;
	_update_jiggle_joint_data();
}

bool SkeletonModification2D::get_use_gravity() const {
	const SkeletonModification2D *d = _get_jiggle();
	return d ? d->use_gravity : false;
}

void SkeletonModification2D::set_gravity(Vector2 p_gravity) {
	_ensure_mode(MODIFICATION_JIGGLE);
	SkeletonModification2D *d = _get_jiggle();
	ERR_FAIL_NULL(d);
	d->gravity = p_gravity;
	_update_jiggle_joint_data();
}

Vector2 SkeletonModification2D::get_gravity() const {
	const SkeletonModification2D *d = _get_jiggle();
	return d ? d->gravity : Vector2(0, 6.0f);
}

void SkeletonModification2D::set_use_colliders(bool p_use_colliders) {
	_ensure_mode(MODIFICATION_JIGGLE);
	SkeletonModification2D *d = _get_jiggle();
	ERR_FAIL_NULL(d);
	d->use_colliders = p_use_colliders;
}

bool SkeletonModification2D::get_use_colliders() const {
	const SkeletonModification2D *d = _get_jiggle();
	return d ? d->use_colliders : false;
}

void SkeletonModification2D::set_collision_mask(int p_mask) {
	_ensure_mode(MODIFICATION_JIGGLE);
	SkeletonModification2D *d = _get_jiggle();
	ERR_FAIL_NULL(d);
	d->collision_mask = uint32_t(p_mask);
}

int SkeletonModification2D::get_collision_mask() const {
	const SkeletonModification2D *d = _get_jiggle();
	return d ? int(d->collision_mask) : 1;
}

int SkeletonModification2D::get_jiggle_data_chain_length() const {
	const SkeletonModification2D *d = _get_jiggle();
	return d ? d->chain.size() : 0;
}

void SkeletonModification2D::set_jiggle_data_chain_length(int p_new_length) {
	ERR_FAIL_COND(p_new_length < 0);
	_ensure_mode(MODIFICATION_JIGGLE);
	SkeletonModification2D *d = _get_jiggle();
	ERR_FAIL_NULL(d);
	int old_len = d->chain.size();
	d->chain.resize(p_new_length);
	for (int i = old_len; i < p_new_length; i++) {
		d->chain.write[i] = make_joint_data();
	}
	_update_jiggle_joint_data();
}

void SkeletonModification2D::set_jiggle_joint_bone2d_node(int p_joint_idx, const NodePath &p_target_node) {
	SkeletonModification2D *d = _get_jiggle();
	ERR_FAIL_NULL(d);
	ERR_FAIL_INDEX_MSG(p_joint_idx, d->chain.size(), "Jiggle joint out of range!");
	tuple_get<1>(d->chain.write[p_joint_idx]) = p_target_node;
	if (is_setup) {
		_resolve_bone_2d(p_target_node, tuple_get<0>(d->chain.write[p_joint_idx]));
	}
}

NodePath SkeletonModification2D::get_jiggle_joint_bone2d_node(int p_joint_idx) const {
	const SkeletonModification2D *d = _get_jiggle();
	ERR_FAIL_NULL_V(d, NodePath());
	ERR_FAIL_INDEX_V_MSG(p_joint_idx, d->chain.size(), NodePath(), "Jiggle joint out of range!");
	return tuple_get<1>(d->chain[p_joint_idx]);
}

void SkeletonModification2D::set_jiggle_joint_bone_index(int p_joint_idx, int p_bone_idx) {
	SkeletonModification2D *d = _get_jiggle();
	ERR_FAIL_NULL(d);
	ERR_FAIL_INDEX_MSG(p_joint_idx, d->chain.size(), "Jiggle joint out of range!");
	tuple_get<0>(d->chain.write[p_joint_idx]) = p_bone_idx;
	if (is_setup && stack && stack->skeleton && p_bone_idx >= 0 && p_bone_idx < stack->skeleton->get_bone_count()) {
		Bone2D *b = stack->skeleton->get_bone(p_bone_idx);
		if (b) {
			tuple_get<1>(d->chain.write[p_joint_idx]) = stack->skeleton->get_path_to(b);
		}
	}
}

int SkeletonModification2D::get_jiggle_joint_bone_index(int p_joint_idx) const {
	const SkeletonModification2D *d = _get_jiggle();
	ERR_FAIL_NULL_V(d, -1);
	ERR_FAIL_INDEX_V_MSG(p_joint_idx, d->chain.size(), -1, "Jiggle joint out of range!");
	return tuple_get<0>(d->chain[p_joint_idx]);
}

void SkeletonModification2D::set_jiggle_joint_override(int p_joint_idx, bool p_override) {
	SkeletonModification2D *d = _get_jiggle();
	ERR_FAIL_NULL(d);
	ERR_FAIL_INDEX(p_joint_idx, d->chain.size());
	tuple_get<12>(d->chain.write[p_joint_idx]) = p_override;
	_update_jiggle_joint_data();
}

bool SkeletonModification2D::get_jiggle_joint_override(int p_joint_idx) const {
	const SkeletonModification2D *d = _get_jiggle();
	ERR_FAIL_NULL_V(d, false);
	ERR_FAIL_INDEX_V(p_joint_idx, d->chain.size(), false);
	return tuple_get<12>(d->chain[p_joint_idx]);
}

void SkeletonModification2D::set_jiggle_joint_stiffness(int p_joint_idx, float p_stiffness) {
	ERR_FAIL_COND_MSG(p_stiffness < 0, "Stiffness cannot be set to a negative value!");
	SkeletonModification2D *d = _get_jiggle();
	ERR_FAIL_NULL(d);
	ERR_FAIL_INDEX(p_joint_idx, d->chain.size());
	tuple_get<13>(d->chain.write[p_joint_idx]) = p_stiffness;
}

float SkeletonModification2D::get_jiggle_joint_stiffness(int p_joint_idx) const {
	const SkeletonModification2D *d = _get_jiggle();
	ERR_FAIL_NULL_V(d, -1.0f);
	ERR_FAIL_INDEX_V(p_joint_idx, d->chain.size(), -1.0f);
	return tuple_get<13>(d->chain[p_joint_idx]);
}

void SkeletonModification2D::set_jiggle_joint_mass(int p_joint_idx, float p_mass) {
	ERR_FAIL_COND_MSG(p_mass < 0, "Mass cannot be set to a negative value!");
	SkeletonModification2D *d = _get_jiggle();
	ERR_FAIL_NULL(d);
	ERR_FAIL_INDEX(p_joint_idx, d->chain.size());
	tuple_get<14>(d->chain.write[p_joint_idx]) = p_mass;
}

float SkeletonModification2D::get_jiggle_joint_mass(int p_joint_idx) const {
	const SkeletonModification2D *d = _get_jiggle();
	ERR_FAIL_NULL_V(d, -1.0f);
	ERR_FAIL_INDEX_V(p_joint_idx, d->chain.size(), -1.0f);
	return tuple_get<14>(d->chain[p_joint_idx]);
}

void SkeletonModification2D::set_jiggle_joint_damping(int p_joint_idx, float p_damping) {
	ERR_FAIL_COND_MSG(p_damping < 0, "Damping cannot be set to a negative value!");
	ERR_FAIL_COND_MSG(p_damping > 1, "Damping cannot be more than one!");
	SkeletonModification2D *d = _get_jiggle();
	ERR_FAIL_NULL(d);
	ERR_FAIL_INDEX(p_joint_idx, d->chain.size());
	tuple_get<15>(d->chain.write[p_joint_idx]) = p_damping;
}

float SkeletonModification2D::get_jiggle_joint_damping(int p_joint_idx) const {
	const SkeletonModification2D *d = _get_jiggle();
	ERR_FAIL_NULL_V(d, -1.0f);
	ERR_FAIL_INDEX_V(p_joint_idx, d->chain.size(), -1.0f);
	return tuple_get<15>(d->chain[p_joint_idx]);
}

void SkeletonModification2D::set_jiggle_joint_use_gravity(int p_joint_idx, bool p_use_gravity) {
	SkeletonModification2D *d = _get_jiggle();
	ERR_FAIL_NULL(d);
	ERR_FAIL_INDEX(p_joint_idx, d->chain.size());
	tuple_get<16>(d->chain.write[p_joint_idx]) = p_use_gravity;
}

bool SkeletonModification2D::get_jiggle_joint_use_gravity(int p_joint_idx) const {
	const SkeletonModification2D *d = _get_jiggle();
	ERR_FAIL_NULL_V(d, false);
	ERR_FAIL_INDEX_V(p_joint_idx, d->chain.size(), false);
	return tuple_get<16>(d->chain[p_joint_idx]);
}

void SkeletonModification2D::set_jiggle_joint_gravity(int p_joint_idx, Vector2 p_gravity) {
	SkeletonModification2D *d = _get_jiggle();
	ERR_FAIL_NULL(d);
	ERR_FAIL_INDEX(p_joint_idx, d->chain.size());
	tuple_get<17>(d->chain.write[p_joint_idx]) = p_gravity;
}

Vector2 SkeletonModification2D::get_jiggle_joint_gravity(int p_joint_idx) const {
	const SkeletonModification2D *d = _get_jiggle();
	ERR_FAIL_NULL_V(d, Vector2(0, 0));
	ERR_FAIL_INDEX_V(p_joint_idx, d->chain.size(), Vector2(0, 0));
	return tuple_get<17>(d->chain[p_joint_idx]);
}

// TwoBoneIK accessors.

void SkeletonModification2D::set_target_minimum_distance(float p_distance) {
	ERR_FAIL_COND_MSG(p_distance < 0, "Target minimum distance cannot be less than zero!");
	_ensure_mode(MODIFICATION_TWOBONEIK);
	SkeletonModification2D *d = _get_twoboneik();
	ERR_FAIL_NULL(d);
	d->target_minimum_distance = p_distance;
}

float SkeletonModification2D::get_target_minimum_distance() const {
	const SkeletonModification2D *d = _get_twoboneik();
	return d ? d->target_minimum_distance : 0.0f;
}

void SkeletonModification2D::set_target_maximum_distance(float p_distance) {
	ERR_FAIL_COND_MSG(p_distance < 0, "Target maximum distance cannot be less than zero!");
	_ensure_mode(MODIFICATION_TWOBONEIK);
	SkeletonModification2D *d = _get_twoboneik();
	ERR_FAIL_NULL(d);
	d->target_maximum_distance = p_distance;
}

float SkeletonModification2D::get_target_maximum_distance() const {
	const SkeletonModification2D *d = _get_twoboneik();
	return d ? d->target_maximum_distance : 0.0f;
}

void SkeletonModification2D::set_flip_bend_direction(bool p_flip_direction) {
	_ensure_mode(MODIFICATION_TWOBONEIK);
	SkeletonModification2D *d = _get_twoboneik();
	ERR_FAIL_NULL(d);
	d->flip_bend_direction = p_flip_direction;
#ifdef TOOLS_ENABLED
	if (stack && is_setup) {
		stack->set_editor_gizmos_dirty(true);
	}
#endif // TOOLS_ENABLED
}

bool SkeletonModification2D::get_flip_bend_direction() const {
	const SkeletonModification2D *d = _get_twoboneik();
	return d ? d->flip_bend_direction : false;
}

void SkeletonModification2D::set_joint_one_bone2d_node(const NodePath &p_node) {
	_ensure_mode(MODIFICATION_TWOBONEIK);
	SkeletonModification2D *d = _get_twoboneik();
	ERR_FAIL_NULL(d);
	d->joint_one_bone2d_node = p_node;
	if (is_setup) {
		_resolve_bone_2d(p_node, d->joint_one_bone_idx);
	}
}

NodePath SkeletonModification2D::get_joint_one_bone2d_node() const {
	const SkeletonModification2D *d = _get_twoboneik();
	return d ? d->joint_one_bone2d_node : NodePath();
}

void SkeletonModification2D::set_joint_one_bone_idx(int p_bone_idx) {
	_ensure_mode(MODIFICATION_TWOBONEIK);
	SkeletonModification2D *d = _get_twoboneik();
	ERR_FAIL_NULL(d);
	d->joint_one_bone_idx = p_bone_idx;
	if (is_setup && stack && stack->skeleton && p_bone_idx >= 0 && p_bone_idx < stack->skeleton->get_bone_count()) {
		Bone2D *b = stack->skeleton->get_bone(p_bone_idx);
		if (b) {
			d->joint_one_bone2d_node = stack->skeleton->get_path_to(b);
		}
	}
}

int SkeletonModification2D::get_joint_one_bone_idx() const {
	const SkeletonModification2D *d = _get_twoboneik();
	return d ? d->joint_one_bone_idx : -1;
}

void SkeletonModification2D::set_joint_two_bone2d_node(const NodePath &p_node) {
	_ensure_mode(MODIFICATION_TWOBONEIK);
	SkeletonModification2D *d = _get_twoboneik();
	ERR_FAIL_NULL(d);
	d->joint_two_bone2d_node = p_node;
	if (is_setup) {
		_resolve_bone_2d(p_node, d->joint_two_bone_idx);
	}
}

NodePath SkeletonModification2D::get_joint_two_bone2d_node() const {
	const SkeletonModification2D *d = _get_twoboneik();
	return d ? d->joint_two_bone2d_node : NodePath();
}

void SkeletonModification2D::set_joint_two_bone_idx(int p_bone_idx) {
	_ensure_mode(MODIFICATION_TWOBONEIK);
	SkeletonModification2D *d = _get_twoboneik();
	ERR_FAIL_NULL(d);
	d->joint_two_bone_idx = p_bone_idx;
	if (is_setup && stack && stack->skeleton && p_bone_idx >= 0 && p_bone_idx < stack->skeleton->get_bone_count()) {
		Bone2D *b = stack->skeleton->get_bone(p_bone_idx);
		if (b) {
			d->joint_two_bone2d_node = stack->skeleton->get_path_to(b);
		}
	}
}

int SkeletonModification2D::get_joint_two_bone_idx() const {
	const SkeletonModification2D *d = _get_twoboneik();
	return d ? d->joint_two_bone_idx : -1;
}

#ifdef TOOLS_ENABLED
void SkeletonModification2D::set_editor_draw_min_max(bool p_draw) {
	_ensure_mode(MODIFICATION_TWOBONEIK);
	SkeletonModification2D *d = _get_twoboneik();
	ERR_FAIL_NULL(d);
	d->editor_draw_min_max = p_draw;
	if (stack && is_setup) {
		stack->set_editor_gizmos_dirty(true);
	}
}

bool SkeletonModification2D::get_editor_draw_min_max() const {
	const SkeletonModification2D *d = _get_twoboneik();
	return d ? d->editor_draw_min_max : false;
}
#endif // TOOLS_ENABLED

// PhysicalBones accessors.

int SkeletonModification2D::get_physical_bone_chain_length() const {
	const SkeletonModification2D *d = _get_physicalbones();
	return d ? d->chain.size() : 0;
}

void SkeletonModification2D::set_physical_bone_chain_length(int p_new_length) {
	ERR_FAIL_COND(p_new_length < 0);
	_ensure_mode(MODIFICATION_PHYSICALBONES);
	SkeletonModification2D *d = _get_physicalbones();
	ERR_FAIL_NULL(d);
	int old_len = d->chain.size();
	d->chain.resize(p_new_length);
	for (int i = old_len; i < p_new_length; i++) {
		d->chain.write[i] = make_joint_data();
	}
}

void SkeletonModification2D::set_physical_bone_node(int p_joint_idx, const NodePath &p_nodepath) {
	SkeletonModification2D *d = _get_physicalbones();
	ERR_FAIL_NULL(d);
	ERR_FAIL_INDEX_MSG(p_joint_idx, d->chain.size(), "Joint index out of range!");
	tuple_get<2>(d->chain.write[p_joint_idx]) = p_nodepath;
	if (is_setup) {
		_resolve_bone_2d(p_nodepath, tuple_get<0>(d->chain.write[p_joint_idx]));
	}
}

NodePath SkeletonModification2D::get_physical_bone_node(int p_joint_idx) const {
	const SkeletonModification2D *d = _get_physicalbones();
	ERR_FAIL_NULL_V(d, NodePath());
	ERR_FAIL_INDEX_V_MSG(p_joint_idx, d->chain.size(), NodePath(), "Joint index out of range!");
	return tuple_get<2>(d->chain[p_joint_idx]);
}

void SkeletonModification2D::fetch_physical_bones() {
	_ensure_mode(MODIFICATION_PHYSICALBONES);
	SkeletonModification2D *d = _get_physicalbones();
	if (!d || !stack || !stack->skeleton) {
		return;
	}
	d->chain.clear();
	for (int i = 0; i < stack->skeleton->get_bone_count(); i++) {
		Bone2D *b = stack->skeleton->get_bone(i);
		if (!b) {
			continue;
		}
		JointData jd = make_joint_data();
		tuple_get<2>(jd) = stack->skeleton->get_path_to(b);
		tuple_get<0>(jd) = i;
		d->chain.push_back(jd);
	}
}

void SkeletonModification2D::start_simulation(const Vector<String> &p_bones) {
	_ensure_mode(MODIFICATION_PHYSICALBONES);
	SkeletonModification2D *d = _get_physicalbones();
	ERR_FAIL_NULL(d);
	d->simulation_active = true;
	for (int i = 0; i < d->chain.size(); i++) {
		if (p_bones.is_empty()) {
			tuple_get<24>(d->chain.write[i]) = true;
		} else {
			Node2D *n = _resolve_node_2d(tuple_get<2>(d->chain[i]));
			tuple_get<24>(d->chain.write[i]) = (n && p_bones.has(n->get_name()));
		}
	}
}

void SkeletonModification2D::stop_simulation(const Vector<String> &p_bones) {
	SkeletonModification2D *d = _get_physicalbones();
	if (!d) {
		return;
	}
	if (p_bones.is_empty()) {
		d->simulation_active = false;
		for (int i = 0; i < d->chain.size(); i++) {
			tuple_get<24>(d->chain.write[i]) = false;
		}
		return;
	}
	bool any_active = false;
	for (int i = 0; i < d->chain.size(); i++) {
		Node2D *n = _resolve_node_2d(tuple_get<2>(d->chain[i]));
		if (n && p_bones.has(n->get_name())) {
			tuple_get<24>(d->chain.write[i]) = false;
		}
		if (tuple_get<24>(d->chain[i])) {
			any_active = true;
		}
	}
	d->simulation_active = any_active;
}

// StackHolder accessors.

void SkeletonModification2D::set_held_modification_stack(Ref<SkeletonModificationStack2D> p_held_stack) {
	_ensure_mode(MODIFICATION_STACKHOLDER);
	SkeletonModification2D *d = _get_stackholder();
	ERR_FAIL_NULL(d);
	d->held_modification_stack = p_held_stack;
	if (is_setup && stack && d->held_modification_stack.is_valid()) {
		d->held_modification_stack->set_skeleton(stack->get_skeleton());
		d->held_modification_stack->setup();
	}
}

Ref<SkeletonModificationStack2D> SkeletonModification2D::get_held_modification_stack() const {
	const SkeletonModification2D *d = _get_stackholder();
	return d ? d->held_modification_stack : Ref<SkeletonModificationStack2D>();
}

// ---------------------------------------------------------------------------
// SkeletonModificationStack2D
// ---------------------------------------------------------------------------

void SkeletonModificationStack2D::setup() {
	if (is_setup) {
		return;
	}

	if (skeleton != nullptr) {
		is_setup = true;
		for (int i = 0; i < modifications.size(); i++) {
			if (modifications[i].is_null()) {
				continue;
			}
			modifications.get(i)->_setup_modification(this);
		}

#ifdef TOOLS_ENABLED
		set_editor_gizmos_dirty(true);
#endif // TOOLS_ENABLED
	} else {
		WARN_PRINT("Cannot setup SkeletonModificationStack2D: no Skeleton2D set!");
	}
}

void SkeletonModificationStack2D::execute(float p_delta, int p_execution_mode) {
	if (!is_setup || !enabled || skeleton == nullptr) {
		return;
	}

	for (int i = 0; i < modifications.size(); i++) {
		if (modifications[i].is_null()) {
			continue;
		}
		if (modifications[i]->get_enabled() && modifications[i]->get_execution_mode() == p_execution_mode) {
			modifications.get(i)->_execute(p_delta);
		}
	}
}

void SkeletonModificationStack2D::draw_editor_gizmos() {
	if (!is_setup || !skeleton) {
		return;
	}

	if (editor_gizmo_dirty) {
		for (int i = 0; i < modifications.size(); i++) {
			if (modifications[i].is_null()) {
				continue;
			}
			if (modifications[i]->editor_draw_gizmo) {
				modifications.get(i)->_draw_editor_gizmo();
			}
		}
		skeleton->draw_set_transform(Vector2(0, 0));
		editor_gizmo_dirty = false;
	}
}

void SkeletonModificationStack2D::enable_all_modifications(bool p_enabled) {
	for (int i = 0; i < modifications.size(); i++) {
		if (modifications[i].is_null()) {
			continue;
		}
		modifications.get(i)->set_enabled(p_enabled);
	}
}

Ref<SkeletonModification2D> SkeletonModificationStack2D::get_modification(int p_mod_idx) const {
	ERR_FAIL_INDEX_V(p_mod_idx, modifications.size(), nullptr);
	return modifications[p_mod_idx];
}

void SkeletonModificationStack2D::add_modification(Ref<SkeletonModification2D> p_mod) {
	ERR_FAIL_COND(p_mod.is_null());

	p_mod->_setup_modification(this);
	modifications.push_back(p_mod);

#ifdef TOOLS_ENABLED
	set_editor_gizmos_dirty(true);
#endif // TOOLS_ENABLED
}

void SkeletonModificationStack2D::delete_modification(int p_mod_idx) {
	ERR_FAIL_INDEX(p_mod_idx, modifications.size());
	modifications.remove_at(p_mod_idx);

#ifdef TOOLS_ENABLED
	set_editor_gizmos_dirty(true);
#endif // TOOLS_ENABLED
}

void SkeletonModificationStack2D::set_modification(int p_mod_idx, Ref<SkeletonModification2D> p_mod) {
	ERR_FAIL_INDEX(p_mod_idx, modifications.size());

	if (p_mod.is_null()) {
		modifications.write[p_mod_idx] = Ref<SkeletonModification2D>();
	} else {
		modifications.write[p_mod_idx] = p_mod;
		p_mod->_setup_modification(this);
	}

#ifdef TOOLS_ENABLED
	set_editor_gizmos_dirty(true);
#endif // TOOLS_ENABLED
}

void SkeletonModificationStack2D::set_modification_count(int p_count) {
	ERR_FAIL_COND_MSG(p_count < 0, "SkeletonModificationStack2D modification count cannot be less than zero.");
	modifications.resize(p_count);
#ifdef TOOLS_ENABLED
	set_editor_gizmos_dirty(true);
#endif // TOOLS_ENABLED
}

int SkeletonModificationStack2D::get_modification_count() const {
	return modifications.size();
}

void SkeletonModificationStack2D::set_skeleton(Skeleton2D *p_skeleton) {
	skeleton = p_skeleton;
}

Skeleton2D *SkeletonModificationStack2D::get_skeleton() const {
	return skeleton;
}

bool SkeletonModificationStack2D::get_is_setup() const {
	return is_setup;
}

void SkeletonModificationStack2D::set_enabled(bool p_enabled) {
	enabled = p_enabled;
}

bool SkeletonModificationStack2D::get_enabled() const {
	return enabled;
}

void SkeletonModificationStack2D::set_editor_gizmos_dirty(bool p_dirty) {
	if (!is_setup) {
		return;
	}
	editor_gizmo_dirty = p_dirty;
	if (skeleton && editor_gizmo_dirty) {
		skeleton->queue_redraw();
	}
}

void SkeletonModificationStack2D::set_strength(float p_strength) {
	ERR_FAIL_COND_MSG(p_strength < 0, "Strength cannot be less than zero!");
	ERR_FAIL_COND_MSG(p_strength > 1, "Strength cannot be more than one!");
	strength = p_strength;
}

float SkeletonModificationStack2D::get_strength() const {
	return strength;
}

SkeletonModificationStack2D::SkeletonModificationStack2D() {}

// ---------------------------------------------------------------------------
// Skeleton2D
// ---------------------------------------------------------------------------

void Skeleton2D::execute_modifications(real_t p_delta, int p_execution_mode) {
	if (modification_stack.is_null()) {
		return;
	}
	if (bone_setup_dirty) {
		_update_bone_setup();
	}
	modification_stack->execute(p_delta, p_execution_mode);
}

// ---------------------------------------------------------------------------
// Texture2D
// ---------------------------------------------------------------------------

Size2 Texture2D::get_size() const { return Size2(get_width(), get_height()); }

RID Texture2D::get_rid() const
{
	if (is_placeholder) {
		if (placeholder_rid.is_null() && Renderer::is_initialized()) {
			placeholder_rid = Renderer::texture_2d_placeholder_create();
		}
		return placeholder_rid;
	}
	return RID();
}

void Texture2D::draw(
	RID p_canvas_item, const Point2& p_pos, const Color& p_modulate, bool p_transpose) const
{
	Renderer::canvas_item_add_texture_rect(
		p_canvas_item, Rect2(p_pos, get_size()), get_rid(), false, p_modulate, p_transpose);
}

void Texture2D::draw_rect(RID p_canvas_item, const Rect2& p_rect, bool p_tile,
	const Color& p_modulate, bool p_transpose) const
{
	Renderer::canvas_item_add_texture_rect(
		p_canvas_item, p_rect, get_rid(), p_tile, p_modulate, p_transpose);
}

void Texture2D::draw_rect_region(RID p_canvas_item, const Rect2& p_rect, const Rect2& p_src_rect,
	const Color& p_modulate, bool p_transpose, bool p_clip_uv) const
{
	Renderer::canvas_item_add_texture_rect_region(
		p_canvas_item, p_rect, get_rid(), p_src_rect, p_modulate, p_transpose, p_clip_uv);
}

bool Texture2D::get_rect_region(
	const Rect2& p_rect, const Rect2& p_src_rect, Rect2& r_rect, Rect2& r_src_rect) const
{
	r_rect = p_rect;
	r_src_rect = p_src_rect;
	return true;
}

Ref<Texture2D> Texture2D::create_placeholder_2d(Size2 p_size)
{
	Ref<Texture2D> placeholder;
	placeholder.instantiate();
	placeholder->is_placeholder = true;
	placeholder->placeholder_size = p_size;
	return placeholder;
}

Ref<Resource> Texture2D::create_placeholder() const
{
	return create_placeholder_2d(get_size());
}

Texture2D::Texture2D() {}

Texture2D::~Texture2D()
{
	if (placeholder_rid.is_valid()) {
		ERR_FAIL_NULL(Renderer::data);
		Renderer::free_rid(placeholder_rid);
	}
}

Image::Format Texture2D::get_format() const { return Image::FORMAT_L8; }

int Texture2D::get_mipmap_count() const { return 0; }

bool Texture2D::has_mipmaps() const { return false; }

bool Texture2D::is_pixel_opaque(int p_x, int p_y) const { return true; }

bool Texture2D::has_alpha() const { return false; }

Ref<Image> Texture2D::get_image() const { return Ref<Image>(); }

int Texture2D::get_width() const { return is_placeholder ? int(placeholder_size.width) : 0; }

int Texture2D::get_height() const { return is_placeholder ? int(placeholder_size.height) : 0; }

// ---------------------------------------------------------------------------
// CanvasTexture
// ---------------------------------------------------------------------------

void CanvasTexture::set_diffuse_texture(const Ref<Texture2D>& p_diffuse)
{
	ERR_FAIL_COND(p_diffuse == this);
	if (diffuse_texture == p_diffuse) {
		return;
	}
	diffuse_texture = p_diffuse;
	RID tex_rid = diffuse_texture.is_valid() ? diffuse_texture->get_rid() : RID();
	Renderer::canvas_texture_set_channel(
		canvas_texture, RSE::CANVAS_TEXTURE_CHANNEL_DIFFUSE, tex_rid);
	emit_changed();
}

Ref<Texture2D> CanvasTexture::get_diffuse_texture() const { return diffuse_texture; }

void CanvasTexture::set_normal_texture(const Ref<Texture2D>& p_normal)
{
	ERR_FAIL_COND(p_normal == this);
	if (normal_texture == p_normal) {
		return;
	}
	normal_texture = p_normal;
	RID tex_rid = normal_texture.is_valid() ? normal_texture->get_rid() : RID();
	Renderer::canvas_texture_set_channel(
		canvas_texture, RSE::CANVAS_TEXTURE_CHANNEL_NORMAL, tex_rid);
	emit_changed();
}

Ref<Texture2D> CanvasTexture::get_normal_texture() const { return normal_texture; }

void CanvasTexture::set_specular_texture(const Ref<Texture2D>& p_specular)
{
	ERR_FAIL_COND(p_specular == this);
	if (specular_texture == p_specular) {
		return;
	}
	specular_texture = p_specular;
	RID tex_rid = specular_texture.is_valid() ? specular_texture->get_rid() : RID();
	Renderer::canvas_texture_set_channel(
		canvas_texture, RSE::CANVAS_TEXTURE_CHANNEL_SPECULAR, tex_rid);
	emit_changed();
}

Ref<Texture2D> CanvasTexture::get_specular_texture() const { return specular_texture; }

void CanvasTexture::set_specular_color(const Color& p_color)
{
	if (specular == p_color) {
		return;
	}
	specular = p_color;
	Renderer::canvas_texture_set_shading_parameters(canvas_texture, specular, shininess);
	emit_changed();
}

Color CanvasTexture::get_specular_color() const { return specular; }

void CanvasTexture::set_specular_shininess(real_t p_shininess)
{
	if (shininess == p_shininess) {
		return;
	}
	shininess = p_shininess;
	Renderer::canvas_texture_set_shading_parameters(canvas_texture, specular, shininess);
	emit_changed();
}

real_t CanvasTexture::get_specular_shininess() const { return shininess; }

void CanvasTexture::set_texture_filter(TextureFilter p_filter)
{
	if (texture_filter == p_filter) {
		return;
	}
	texture_filter = p_filter;
	Renderer::canvas_texture_set_texture_filter(
		canvas_texture, RSE::CanvasItemTextureFilter(p_filter));
	emit_changed();
}

CanvasTexture::TextureFilter CanvasTexture::get_texture_filter() const { return texture_filter; }

void CanvasTexture::set_texture_repeat(TextureRepeat p_repeat)
{
	if (texture_repeat == p_repeat) {
		return;
	}
	texture_repeat = p_repeat;
	Renderer::canvas_texture_set_texture_repeat(
		canvas_texture, RSE::CanvasItemTextureRepeat(p_repeat));
	emit_changed();
}

CanvasTexture::TextureRepeat CanvasTexture::get_texture_repeat() const { return texture_repeat; }

void CanvasTexture::set_mesh(const Ref<Mesh>& p_mesh)
{
	if (mesh == p_mesh) {
		return;
	}
	mesh = p_mesh;
	emit_changed();
}

Ref<Mesh> CanvasTexture::get_mesh() const { return mesh; }

void CanvasTexture::set_image_size(const Size2& p_size)
{
	Size2i new_size = p_size;
	if (image_size == new_size) {
		return;
	}
	image_size = new_size;
	emit_changed();
}

Size2 CanvasTexture::get_image_size() const { return image_size; }

void CanvasTexture::set_base_texture(const Ref<Texture2D>& p_texture)
{
	ERR_FAIL_COND(p_texture == this);
	if (base_texture == p_texture) {
		return;
	}
	base_texture = p_texture;
	emit_changed();
}

Ref<Texture2D> CanvasTexture::get_base_texture() const { return base_texture; }

int CanvasTexture::get_width() const
{
	if (mesh.is_valid()) {
		return image_size.width;
	}
	if (diffuse_texture.is_valid()) {
		return diffuse_texture->get_width();
	}
	return image_size.width > 0 ? image_size.width : 1;
}

int CanvasTexture::get_height() const
{
	if (mesh.is_valid()) {
		return image_size.height;
	}
	if (diffuse_texture.is_valid()) {
		return diffuse_texture->get_height();
	}
	return image_size.height > 0 ? image_size.height : 1;
}

bool CanvasTexture::is_pixel_opaque(int p_x, int p_y) const
{
	if (mesh.is_valid()) {
		return true;
	}
	if (diffuse_texture.is_valid()) {
		return diffuse_texture->is_pixel_opaque(p_x, p_y);
	}
	return false;
}

bool CanvasTexture::has_alpha() const
{
	if (mesh.is_valid()) {
		return false;
	}
	if (diffuse_texture.is_valid()) {
		return diffuse_texture->has_alpha();
	}
	return false;
}

Ref<Image> CanvasTexture::get_image() const
{
	if (diffuse_texture.is_valid()) {
		return diffuse_texture->get_image();
	}
	if (base_texture.is_valid()) {
		return base_texture->get_image();
	}
	return Ref<Image>();
}

RID CanvasTexture::get_rid() const
{
	if (mesh.is_valid()) {
		return RID();
	}
	return canvas_texture;
}

void CanvasTexture::draw(
	RID p_canvas_item, const Point2& p_pos, const Color& p_modulate, bool p_transpose) const
{
	if (mesh.is_valid()) {
		const Ref<Texture2D>& tex = base_texture.is_valid() ? base_texture : diffuse_texture;
		if (tex.is_null()) {
			return;
		}
		Transform2D xform;
		xform.set_origin(p_pos);
		if (p_transpose) {
			SWAP(xform.columns[0][1], xform.columns[1][0]);
			SWAP(xform.columns[0][0], xform.columns[1][1]);
		}
		Renderer::canvas_item_add_mesh(
			p_canvas_item, mesh->get_rid(), xform, p_modulate, tex->get_rid());
		return;
	}
	Texture2D::draw(p_canvas_item, p_pos, p_modulate, p_transpose);
}

void CanvasTexture::draw_rect(RID p_canvas_item, const Rect2& p_rect, bool p_tile,
	const Color& p_modulate, bool p_transpose) const
{
	if (mesh.is_valid()) {
		const Ref<Texture2D>& tex = base_texture.is_valid() ? base_texture : diffuse_texture;
		if (tex.is_null()) {
			return;
		}
		Transform2D xform;
		Vector2 origin = p_rect.position;
		if (p_rect.size.x < 0) {
			origin.x += image_size.x;
		}
		if (p_rect.size.y < 0) {
			origin.y += image_size.y;
		}
		xform.set_origin(origin);
		xform.set_scale(p_rect.size / Size2(image_size));

		if (p_transpose) {
			SWAP(xform.columns[0][1], xform.columns[1][0]);
			SWAP(xform.columns[0][0], xform.columns[1][1]);
		}
		Renderer::canvas_item_add_mesh(
			p_canvas_item, mesh->get_rid(), xform, p_modulate, tex->get_rid());
		return;
	}
	Texture2D::draw_rect(p_canvas_item, p_rect, p_tile, p_modulate, p_transpose);
}

void CanvasTexture::draw_rect_region(RID p_canvas_item, const Rect2& p_rect,
	const Rect2& p_src_rect, const Color& p_modulate, bool p_transpose, bool p_clip_uv) const
{
	if (mesh.is_valid()) {
		const Ref<Texture2D>& tex = base_texture.is_valid() ? base_texture : diffuse_texture;
		if (tex.is_null()) {
			return;
		}
		Transform2D xform;
		Vector2 origin = p_rect.position;
		if (p_rect.size.x < 0) {
			origin.x += image_size.x;
		}
		if (p_rect.size.y < 0) {
			origin.y += image_size.y;
		}
		xform.set_origin(origin);
		xform.set_scale(p_rect.size / Size2(image_size));

		if (p_transpose) {
			SWAP(xform.columns[0][1], xform.columns[1][0]);
			SWAP(xform.columns[0][0], xform.columns[1][1]);
		}
		Renderer::canvas_item_add_mesh(
			p_canvas_item, mesh->get_rid(), xform, p_modulate, tex->get_rid());
		return;
	}
	Texture2D::draw_rect_region(p_canvas_item, p_rect, p_src_rect, p_modulate, p_transpose, p_clip_uv);
}

bool CanvasTexture::get_rect_region(
	const Rect2& p_rect, const Rect2& p_src_rect, Rect2& r_rect, Rect2& r_src_rect) const
{
	r_rect = p_rect;
	r_src_rect = p_src_rect;
	return true;
}

CanvasTexture::CanvasTexture()
{
	if (Renderer::is_initialized()) {
		canvas_texture = Renderer::canvas_texture_create();
	}
}

CanvasTexture::~CanvasTexture()
{
	if (canvas_texture.is_valid()) {
		ERR_FAIL_NULL(Renderer::data);
		Renderer::free_rid(canvas_texture);
	}
}

