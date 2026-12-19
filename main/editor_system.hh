/**************************************************************************/
/*  editor_system.hh                                                      */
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
#ifndef MAIN_EDITOR_SYSTEM_HH
#define MAIN_EDITOR_SYSTEM_HH

#include "scene/main/scene_tree.hh"
#include "main/main_runtime.hh"
#include "main/gameplay_runtime.hh"


#ifdef TOOLS_ENABLED
#ifndef VOLTAIRE_GAME_MODULE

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


Vector<String> get_editor_locales();
void load_editor_translations(const String &p_locale);
void load_doc_translations(const String &p_locale);
Vector<Vector<String>> get_extractable_message_list();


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


class FileAccess;

class EditorFileSystemDirectory
{
	String name;
	uint64_t modified_time;
	bool verified = false; // used for checking changes

	EditorFileSystemDirectory* parent = nullptr;
	Vector<EditorFileSystemDirectory*> subdirs;

	/* Cached metadata and dependency state for a single project file in EditorFileSystem. */
	struct FileInfo
	{
		String file;
		String type;
		String resource_script_class;
		ResourceUID::ID uid = ResourceUID::INVALID_ID;
		uint64_t modified_time = 0;
		uint64_t import_modified_time = 0;
		String import_md5;
		Vector<String> import_dest_paths;
		bool import_valid = false;
		String import_group_file;
		Vector<String> deps;
		bool verified = false;
	};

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

#if defined(TOOLS_ENABLED) && !defined(VOLTAIRE_GAME_MODULE)

class ImporterMesh;
class Material;

class EditorSceneFormatImporter final
{
	VOLTAIRE_REFCOUNT_BODY(EditorSceneFormatImporter)
private:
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

/* Non-virtual scene import registry and collision shape helper state. */
struct ResourceImporterScene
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

	String _scene_import_type = "PackedScene";
	static const String material_extension[3];

	void _replace_owner(Node* p_node, Node* p_scene, Node* p_new_owner);
	void _add_shapes(Node* p_node, const Vector<Ref<Shape3D>>& p_shapes);
	void _optimize_track_usage(AnimationPlayer* p_player, AnimationImportTracks* p_track_actions);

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

	String get_importer_name() const;
	String get_visible_name() const;
	void get_recognized_extensions(List<String>* p_extensions) const;
	String get_save_extension() const;
	String get_resource_type() const;
	int get_format_version() const;
	int get_preset_count() const;
	String get_preset_name(int p_idx) const;
	int get_import_order() const { return ResourceImporter::IMPORT_ORDER_SCENE; }

	Ref<Animation> _save_animation_to_file(Ref<Animation> anim, bool p_save_to_file,
		const String& p_save_to_path, bool p_keep_custom_tracks);
	void _optimize_animations(
		AnimationPlayer* anim, float p_max_vel_error, float p_max_ang_error, int p_prc_error);
	void _compress_animations(AnimationPlayer* anim, int p_page_size_kb);

	bool has_advanced_options() const;
	void show_advanced_options(const String& p_path);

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





/* Non-virtual texture import state and ctex serialization utilities. */
struct ResourceImporterTexture
{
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

	enum
	{
		MAKE_3D_FLAG = 1,
		MAKE_ROUGHNESS_FLAG = 2,
		MAKE_NORMAL_FLAG = 4
	};

	static inline ResourceImporterTexture* singleton = nullptr;
	ImportTarget target = TARGET_TEXTURE_2D;
	static inline Mutex mutex;
	static const char* compression_formats[];

	static void _texture_reimport_roughness(const Ref<CompressedTexture2D>& p_tex,
		const String& p_normal_path, RSE::TextureDetectRoughnessChannel p_channel);
	static void _texture_reimport_3d(const Ref<CompressedTexture2D>& p_tex);
	static void _texture_reimport_normal(const Ref<CompressedTexture2D>& p_tex);

	static inline void _remap_channels(Ref<Image>& r_image, ChannelRemap p_options[4]);
	static inline void _clamp_hdr_exposure(Ref<Image>& r_image);
	static inline void _invert_y_channel(Ref<Image>& r_image);

	Mode _get_layered_mode() const;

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

	String get_importer_name() const;
	String get_visible_name() const;
	void get_recognized_extensions(List<String>* p_extensions) const;
	String get_save_extension() const;
	String get_resource_type() const;
	int get_preset_count() const;
	String get_preset_name(int p_idx) const;
	String get_option_group_file() const;
	bool can_import_threaded() const { return true; }
	void update_imports();
	String get_import_settings_string() const;

	ImportTarget get_target() const { return target; }
	void set_target(ImportTarget p_target) { target = p_target; }
	void set_mode(Mode p_mode);

	ResourceImporterTexture(bool p_singleton = false);
	ResourceImporterTexture(ImportTarget p_target, bool p_singleton = false);
	~ResourceImporterTexture();
};

class Animation;
class Node;
class XMLParser;

namespace DocTools
{
	Error erase_classes(const String& p_dir);
	Error load_classes(const String& p_dir);
	Error save_classes(const String& p_default_path, const HashMap<String, String>& p_class_path,
		bool p_use_relative_schema = true);
	Error _load(Ref<XMLParser> parser);
	Error load_compressed(
		const uint8_t* p_data, int64_t p_compressed_size, int64_t p_uncompressed_size);
	Error load_xml(const uint8_t* p_data, int64_t p_size);
} // namespace DocTools

namespace DisplayScale
{
	bool is_modal_open();
	void set_modal_open(bool p_open);
	bool handle_shortcut_key(const InputEvent& p_event, String* r_feedback = nullptr);
	bool handle_modal_input(const InputEvent& p_event, Point2 p_logical_mouse, Size2 p_logical_win,
		bool& r_scales_changed);
	void draw_modal(RID p_ci, const Ref<Font>& p_font, Size2 p_logical_win);
} // namespace DisplayScale

struct UIContext
{
	RID viewport_rid;
	RID canvas_rid;
	RID canvas_item_rid;
	Size2i window_size;
	Point2 mouse_pos;
	Ref<Font> font;
	Input::EventDispatchFunc prev_dispatch_fn = nullptr;
	bool owns_viewport = false;
	bool needs_redraw = true;
};

inline UIContext make_ui_context() { return UIContext{}; }
void ui_ctx_initialize(UIContext& r_ui, RID p_viewport_rid, Size2i p_size, Size2i p_default_size,
	Input::EventDispatchFunc p_handler);
void ui_ctx_teardown(UIContext& r_ui, Input::EventDispatchFunc p_handler);
void ui_ctx_forward_input(const UIContext& p_ui, const InputEvent& p_event, Input::EventDispatchFunc p_handler);
bool ui_ctx_sync_window_size(UIContext& r_ui);
RID ui_ctx_begin_draw(const UIContext& p_ui);
Size2 ui_ctx_logical_size(const UIContext& p_ui);
InputEvent ui_ctx_scale_event(const InputEvent& p_event);

struct UIButton
{
	String label;
	Rect2 rect;
	void (*on_click)() = nullptr;
	bool (*is_enabled)() = nullptr;
	bool hovered = false;
	bool pressed = false;
	bool primary = false;
	bool active_tab = false;
};
using UIButtonGroup = LocalVector<UIButton>;

void ui_buttons_clear_rects(UIButtonGroup& r_group);
void ui_buttons_add(UIButtonGroup& r_group, const String& p_label, void (*p_on_click)(),
	bool (*p_is_enabled)() = nullptr, bool p_primary = false, bool p_active_tab = false);
bool ui_buttons_update_hover(UIButtonGroup& r_group, Point2 p_mouse);
bool ui_buttons_any_enabled_hovered(const UIButtonGroup& p_group);
bool ui_buttons_hit_disabled(const UIButtonGroup& p_group, Point2 p_mouse);
bool ui_buttons_press(UIButtonGroup& r_group, Point2 p_mouse);
void (*ui_buttons_release(UIButtonGroup& r_group, Point2 p_mouse))();

struct UITextField
{
	Rect2 rect;
	String text;
	String placeholder;
	int caret = 0;
	int anchor = 0;
	float scroll_x = 0.0f;
	bool mouse_selecting = false;
	bool hovered = false;
};

inline bool ui_tf_has_point(const UITextField& p_tf, Point2 p_point) { return p_tf.rect.has_point(p_point); }
inline void ui_tf_select_all(UITextField& r_tf)
{
	r_tf.anchor = 0;
	r_tf.caret = r_tf.text.length();
}
inline void ui_tf_set_text(UITextField& r_tf, const String& p_text, bool p_select_all = false)
{
	r_tf.text = p_text;
	r_tf.caret = p_text.length();
	r_tf.anchor = p_select_all ? 0 : r_tf.caret;
	r_tf.scroll_x = 0.0f;
}
int ui_tf_hit_test_cursor(const UITextField& p_tf, const Ref<Font>& p_font, int p_font_size, float p_mouse_x);
bool ui_tf_handle_mouse_button(UITextField& r_tf, const InputEvent& p_event, const Ref<Font>& p_font, int p_font_size);
bool ui_tf_handle_mouse_motion(UITextField& r_tf, const InputEvent& p_event, const Ref<Font>& p_font, int p_font_size);
bool ui_tf_handle_key(UITextField& r_tf, const InputEvent& p_key_event, char32_t p_disallow_char = 0);
void ui_tf_draw(const UITextField& p_tf, RID p_ci, const Ref<Font>& p_font, bool p_focused, int p_font_size,
	const Color& p_bg, const Color& p_accent, const Color& p_border, float p_right_reserve = 0.0f);

struct UIScrollView
{
	Rect2 bounds;
	float offset = 0.0f;
	float max_scroll = 0.0f;
};
void ui_scroll_update_metrics(UIScrollView& r_scroll, float p_content_h, float p_view_h);
bool ui_scroll_handle_wheel(UIScrollView& r_scroll, MouseButton p_btn, float p_step);
void ui_scroll_draw(const UIScrollView& p_scroll, RID p_ci, float p_track_x, float p_top_y,
	float p_view_h, float p_content_h, const Color& p_accent = Color(0.0f, 0.75f, 0.95f, 1.0f));

struct UISplitLayout
{
	Rect2 primary_rect;
	Rect2 sidebar_rect;
	bool show_sidebar = false;
	Rect2 left_rect;
	Rect2 center_rect;
	Rect2 right_rect;
	Rect2 bottom_rect;
	bool show_left = false;
	bool show_right = false;
	bool show_bottom = false;
};
void ui_split_compute_sidebar(UISplitLayout& r_layout, const Rect2& p_area,
	float p_min_width_for_sidebar, float p_max_sidebar_w, float p_sidebar_ratio, float p_gap);
void ui_split_compute_workspace(UISplitLayout& r_layout, const Rect2& p_area, float p_gap);

namespace UIDraw
{
	float centered_baseline_y(const Ref<Font>& p_font, const Rect2& p_rect, int p_font_size);
	void draw_bordered_rect(RID p_ci, const Rect2& p_rect, const Color& p_fill,
		const Color& p_border, float p_border_w = 1.0f);
	void draw_header_banner(RID p_ci, const Rect2& p_rect, const Color& p_bg,
		const Color& p_accent, float p_strip_w = 4.0f);
	void draw_dock_panel(RID p_ci, const Ref<Font>& p_font, const Rect2& p_rect,
		const String& p_title, const Color& p_dock_bg, const Color& p_hdr_bg,
		const Color& p_title_col, float p_hdr_h = 30.0f, float p_right_reserve = 12.0f);
	void draw_button(RID p_ci, const Ref<Font>& p_font, const UIButton& p_btn, int p_font_size = 13);
	bool clip_segment(const Rect2& p_bounds, Point2& r_a, Point2& r_b);
	void draw_clipped_line(RID p_ci, const Rect2& p_clip, Point2 p_a, Point2 p_b,
		const Color& p_col, float p_width = 1.0f);
	bool read_voltaire_project(const String& p_dir, VoltaireProjectFile* r_out);
	String read_project_name(const String& p_dir);
} // namespace UIDraw

namespace ProjectManager
{
	inline constexpr int DEFAULT_WINDOW_WIDTH = 1152;
	inline constexpr int DEFAULT_WINDOW_HEIGHT = 648;
	bool is_initialized();
	void initialize(RID p_viewport_rid, Size2i p_size);
	void poll();
	void finalize();
} // namespace ProjectManager

namespace EditorUI
{
	struct FileEntry
	{
		String name;
		String path;
		bool is_dir = false;
		Rect2 rect;
		bool hovered = false;
	};

	bool is_initialized();
	bool is_playing_live();
	void initialize(RID p_viewport_rid, Size2i p_size, const String& p_project_path,
		const String& p_project_name, bool p_start_playing = false);
	void poll(double p_delta = 0.016);
	void stop_play();
	void finalize();
	void add_log(const String& p_msg);

	void editor_script_reset_file(const String& p_path, const Vector<String>& p_prev_lines,
		bool p_prev_dirty, int p_prev_caret_line, bool p_preserve_undo_if_same,
		const Vector<String>& p_new_lines);
	void editor_script_set_caret(
		const Vector<String>& p_lines, int& r_caret_line, int p_line, int p_col);
	bool editor_script_is_dragging();
	bool editor_script_handle_mouse_button(const InputEvent& p_event, const Ref<Font>& p_font,
		const Rect2& p_vp, float p_gutter_w, float p_line_h, const Vector<String>& p_lines,
		int& r_scroll_line, int& r_caret_line);
	bool editor_script_handle_mouse_motion(const InputEvent& p_event, const Ref<Font>& p_font,
		const Rect2& p_vp, float p_gutter_w, float p_line_h, const Vector<String>& p_lines,
		int& r_scroll_line, int& r_caret_line);
	bool editor_script_handle_key(const InputEvent& p_event, const Rect2& p_vp, float p_line_h,
		Vector<String>& r_lines, int& r_scroll_line, int& r_caret_line, bool& r_dirty);
	void editor_draw_script_view_lines(RID p_ci, const Ref<Font>& p_font, const Rect2& p_vp,
		float p_gutter_w, float p_line_h, const String& p_open_file_name,
		const Vector<String>& p_lines, int p_scroll_line, int p_max_vis, int p_caret_line,
		bool p_focused, const Color& p_col_text, const Color& p_col_subtext);
	bool editor_create_lua_prototype_script(const String& p_project_path,
		const String& p_project_name, bool p_use_3d, String& r_created_path, bool& r_is_entry_script);
	bool editor_find_node_in_project_sources(const String& p_project_path,
		const String& p_open_file_path, const String& p_node_nm, const String& p_type_nm,
		String& r_best_file, int& r_best_line);

	void editor_fs_reset();
	void editor_fs_focus_search();
	String editor_fs_get_current_subdir();
	void editor_fs_scan(const String& p_project_path, LocalVector<FileEntry>& r_files,
		int& r_selected_idx, int& r_scroll_idx);
	void editor_fs_draw_dock(RID p_ci, const Ref<Font>& p_font, const Rect2& p_fs_rect, float p_dock_sc,
		float p_dock_hdr_h, float p_dock_btn_h, int p_dock_font, UIButton& r_new_png_btn,
		UIButton& r_new_lua_btn, UIButton& r_refresh_btn, LocalVector<FileEntry>& r_files,
		int p_selected_idx, int& r_scroll_idx, const String& p_open_file_path,
		const String& p_open_image_path, bool p_search_focused, const Color& p_col_dock,
		const Color& p_col_dock_hdr, const Color& p_col_vp_bg, const Color& p_col_border,
		const Color& p_col_accent, const Color& p_col_text, const Color& p_col_subtext);
	bool editor_fs_handle_mouse_motion(const InputEvent& p_event, Point2 p_mouse,
		const Ref<Font>& p_font, int p_dock_font, LocalVector<FileEntry>& r_files);
	int editor_fs_handle_mouse_press(const InputEvent& p_event, Point2 p_mouse, const Ref<Font>& p_font,
		int p_dock_font, const String& p_project_path, LocalVector<FileEntry>& r_files,
		int& r_selected_idx, int& r_scroll_idx, bool& r_focus_search, String& r_pick_file_path);
	void editor_fs_handle_mouse_release(const InputEvent& p_event, const Ref<Font>& p_font, int p_dock_font);
	int editor_fs_handle_key(const InputEvent& p_event, const String& p_project_path,
		LocalVector<FileEntry>& r_files, int& r_selected_idx, int& r_scroll_idx,
		bool& r_keep_focus, String& r_pick_file_path);

	void editor_img_reset();
	void editor_img_hide_overlays();
	bool editor_img_is_image_file(const String& p_path);
	bool editor_img_is_dirty();
	String editor_img_get_open_path();
	String editor_img_get_open_rel_name();
	void editor_img_ensure_default_canvas(const String& p_project_path);
	bool editor_img_open_file(const String& p_path, const String& p_project_path, String& r_log_msg);
	bool editor_img_create_new(const String& p_project_path, const String& p_subdir, int p_w, int p_h,
		String& r_created_path, String& r_log_msg);
	bool editor_img_save(const String& p_project_path, const String& p_subdir, String& r_saved_path,
		bool& r_created_new_file, String& r_log_msg);
	void editor_img_draw_workspace(RID p_ci, const Ref<Font>& p_font, const Rect2& p_vp,
		const Rect2& p_right_dock, bool p_show_right_dock, float p_ui_sc, float p_dock_sc,
		bool p_can_assign_2d_entity);
	bool editor_img_handle_mouse_button(const InputEvent& p_event, const Rect2& p_vp,
		const Rect2& p_right_dock, bool p_show_right_dock, const String& p_project_path,
		const String& p_subdir, int& r_action_out, String& r_log_msg);
	bool editor_img_handle_mouse_motion(const InputEvent& p_event, Vector2 p_delta, const Rect2& p_vp,
		const Rect2& p_right_dock, bool p_show_right_dock);
	bool editor_img_handle_key(const InputEvent& p_event, const String& p_project_path,
		const String& p_subdir, int& r_action_out, String& r_log_msg);
	bool editor_img_is_name_focused();
	void editor_img_unfocus_name();

	struct PrimSpawnSpec
	{
		String name_prefix;
		String type_name;
		Size2 default_size = Size2(88.0f, 72.0f);
		Color default_color = Color(0.22f, 0.78f, 0.96f, 1.0f);
		bool is_3d = false;
	};

	void editor_prim_reset();
	bool editor_prim_is_open();
	void editor_prim_open(const String& p_project_path, const String& p_open_file_name,
		bool p_prefer_3d, bool p_cpp_preview_active);
	void editor_prim_close();
	void editor_prim_draw_modal(RID p_ci, const Ref<Font>& p_font, Size2 p_win_size,
		bool p_cpp_preview_active, bool p_has_open_script,
		const Color& p_col_dock, const Color& p_col_dock_hdr, const Color& p_col_vp_bg,
		const Color& p_col_border, const Color& p_col_accent,
		const Color& p_col_text, const Color& p_col_subtext);
	bool editor_prim_handle_mouse_motion(Point2 p_mouse);
	int editor_prim_handle_mouse_button(const InputEvent& p_event, const String& p_project_path,
		bool p_cpp_preview_active, bool p_has_open_script,
		PrimSpawnSpec& r_spawn_out, String& r_code_snippet_out, String& r_log_msg);
	bool editor_prim_handle_key(const InputEvent& p_event);
} // namespace EditorUI

#elif !defined(TOOLS_ENABLED)
namespace ProjectManager
{
	inline bool is_initialized() { return false; }
	inline void initialize(RID, Size2i) {}
	inline void poll() {}
	inline void finalize() {}
} // namespace ProjectManager
#endif // defined(TOOLS_ENABLED) && !defined(VOLTAIRE_GAME_MODULE)

#endif // MAIN_EDITOR_SYSTEM_HH
