/**************************************************************************/
/*  resource.hh                                                           */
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
#ifndef CORE_IO_RESOURCE_HH
#define CORE_IO_RESOURCE_HH

#include "core/math/math_3d.hh"
#include "core/os/mutex.hh"
#include "core/string/ustring.hh"
#include "core/templates/hash_map.hh"
#include "core/templates/list.hh"
#include "core/typedefs.hh"
#include "core/templates/ref_counted.hh"
#include "core/io/file_access.hh"

// ---------------------------------------------------------------------------
// ResourceUID, Resource & ResourceCache
// ---------------------------------------------------------------------------


typedef void (*ResourceUIDScanForUIDOnStartup)();

namespace ResourceUID
{
	typedef int64_t ID;
	constexpr const inline ID INVALID_ID = -1;

	String get_cache_file();
	using Cache = Pair<CharString, bool>;

	// Plain C registry state mapping 64-bit ResourceUIDs to cached UTF-8 resource paths.
	struct Data {
		Mutex mutex; HashMap<ID, Cache> unique_ids; bool reverse_cache_enabled = false;
		HashMap<CharString, ID> reverse_cache; uint32_t cache_entries = 0;
		bool changed = false; bool initialized = false;
	};

	inline Data* data = nullptr;
	void initialize();
	void finalize();
	_FORCE_INLINE_ bool is_initialized() { return data != nullptr; }

	inline ResourceUIDScanForUIDOnStartup scan_for_uid_on_startup = nullptr;

	String id_to_text(ID p_id);
	ID text_to_id(const String& p_text);

	ID create_id();
	ID create_id_for_path(const String& p_path);
	bool has_id(ID p_id);
	void add_id(ID p_id, const String& p_path);
	void set_id(ID p_id, const String& p_path);
	String get_id_path(ID p_id);
	ID get_path_id(const String& p_path);
	void remove_id(ID p_id);

	String uid_to_path(const String& p_uid);
	String path_to_uid(const String& p_path);
	String ensure_path(const String& p_uid_or_path);

	Error load_from_cache(bool p_reset);
	Error save_to_cache();
	Error update_cache();
	String get_path_from_cache(Ref<FileAccess>& p_cache_file, const String& p_uid_string);
	Vector<uint8_t> encode_binary_cache(const Vector<Pair<ID, String>>& p_entries);

	inline void enable_reverse_cache()
	{
		if (data) {
			data->reverse_cache_enabled = true;
		}
	}

	void clear();
} // namespace ResourceUID


#define RES_BASE_EXTENSION(m_ext)                                                                  \
public:                                                                                            \
	static void register_custom_data_to_otdb()                                                     \
	{                                                                                              \
		Resource::_add_resource_base_extension_to_classdb(m_ext, get_class_static());              \
	}                                                                                              \
                                                                                                   \
	virtual String get_base_extension() const override                                             \
	{                                                                                              \
		return m_ext;                                                                              \
	}                                                                                              \
                                                                                                   \
private:

enum ResourceEmitChangedState
{
	RESOURCE_EMIT_CHANGED_UNBLOCKED,
	RESOURCE_EMIT_CHANGED_BLOCKED,
	RESOURCE_EMIT_CHANGED_BLOCKED_PENDING_EMIT,
};

struct ResourceData
{
	String name;
	String path_cache;
	String scene_unique_id;
#ifdef TOOLS_ENABLED
	uint64_t last_modified_time = 0;
	uint64_t import_last_modified_time = 0;
	String import_path;
#endif
	ResourceEmitChangedState emit_changed_state = RESOURCE_EMIT_CHANGED_UNBLOCKED;
	bool local_to_scene = false;
	void* local_scene = nullptr;
};

class Resource
{
	VOLTAIRE_REFCOUNT_BODY(Resource)

public:
	static void register_custom_data_to_otdb();

	virtual String get_base_extension() const { return "res"; }

protected:
	static void _add_resource_base_extension_to_classdb(
		const String& p_extension, const String& p_class);

private:
	ResourceData res_data;
	friend class SceneState;

	SelfList<Resource> remapped_list = { this };

	using DuplicateRemapCacheT = HashMap<Ref<Resource>, Ref<Resource>>;
	static thread_local inline DuplicateRemapCacheT* thread_duplicate_remap_cache = nullptr;
	static thread_local inline bool thread_duplicate_remap_cache_needs_deallocation = true;

protected:
	virtual void _resource_path_changed();

	void _block_emit_changed();
	void _unblock_emit_changed();

	void _set_path(const String& p_path);
	void _take_over_path(const String& p_path);

	virtual void reset_local_to_scene();

	virtual Ref<Resource> _duplicate(bool p_subresources = false) const;
	virtual String _to_string();

public:
	Ref<Resource> duplicate(bool p_deep = false) const;
	static void* (*_get_local_scene_func)();		// Used by the editor.
	static void (*_update_configuration_warning)(); // Used by the editor.

	void update_configuration_warning();
	virtual bool editor_can_reload_from_file();
	virtual void reset_state(); // For resources that store state in non-exposed properties, such as
								// via _validate_property or _get_property_list, this function must
								// be implemented to clear them.
	virtual Error copy_from(const Ref<Resource>& p_resource);
	virtual void reload_from_file();

	void emit_changed();
	void set_name(const String& p_name);
	String get_name() const;

	virtual void set_path(const String& p_path, bool p_take_over = false);
	String get_path() const;
	virtual void set_path_cache(
		const String& p_path); // Set raw path without involving resource cache.

	_FORCE_INLINE_ bool is_built_in() const
	{
		return res_data.path_cache.is_empty() || res_data.path_cache.contains("::") ||
			   res_data.path_cache.begins_with("local://");
	}

	static void seed_scene_unique_id(uint32_t p_seed);
	static String generate_scene_unique_id();
	void set_scene_unique_id(const String& p_id);
	String get_scene_unique_id() const;

	void configure_for_local_scene(
		void* p_for_scene, HashMap<Ref<Resource>, Ref<Resource>>& p_remap_cache);

	void set_local_to_scene(bool p_enable);
	bool is_local_to_scene() const;
	virtual void setup_local_to_scene();

	void* get_local_scene() const;

	void set_as_translation_remapped(bool p_remapped);

	virtual RID get_rid() const; // Some resources may offer conversion to RID.

	// Helps keep IDs the same when loading/saving scenes. An empty ID clears the entry, and an
	// empty ID is returned when not found.
	static void set_resource_id_for_path(
		const String& p_referrer_path, const String& p_resource_path, const String& p_id);

	void set_id_for_path(const String& p_referrer_path, const String& p_id)
	{
		set_resource_id_for_path(p_referrer_path, get_path(), p_id);
	}

	String get_id_for_path(const String& p_referrer_path) const;

	Resource() = default;
	virtual ~Resource();
};

namespace ResourceCache
{
extern Mutex lock;
extern HashMap<String, Resource*> resources;
#ifdef TOOLS_ENABLED
extern HashMap<String, HashMap<String, String>>
	resource_path_cache; // Each tscn has a set of resource paths and IDs.
extern RWLock path_cache_lock;
#endif // TOOLS_ENABLED
void clear();
bool has(const String& p_path);
Ref<Resource> get_ref(const String& p_path);
void get_cached_resources(List<Ref<Resource>>* p_resources);
int get_cached_resource_count();
} // namespace ResourceCache

class PropertyListHelper
{
	static HashMap<String, Vector<PropertyListHelper*>> base_helpers;

	String prefix;

	bool allow_oob_assign = false;

	int _call_array_length_getter() const;

public:
	static void clear_base_helpers();
	static void register_base_helper(const String& p_class_name, PropertyListHelper* p_helper);

	static Vector<PropertyListHelper*> get_helpers_for_class(const String& p_class_name);

	void set_prefix(const String& p_prefix);

	bool is_initialized() const;
	bool is_property_valid(const String& p_property, int* r_index = nullptr) const;

	bool property_can_revert(const String& p_property) const;

	void enable_out_of_bounds_assign() { allow_oob_assign = true; }

	void clear();
};

// ---------------------------------------------------------------------------

#endif // CORE_IO_RESOURCE_HH
