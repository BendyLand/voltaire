/**************************************************************************/
/*  register_core_types.cpp                                               */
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

#include "core/os/os.h"
#include "core/io/net_socket.h"
#include "core/io/packet_peer_dtls.h"
#include "core/io/packet_peer_udp.h"
#include "core/io/file_access.h"
#include "core/io/ip.h"
#include "servers/display/display_server.h"
#include "servers/display/display_server.h"
#include "scene/main/scene_tree.h"
#ifndef DISABLE_DEPRECATED
#endif

static Ref<ResourceFormatSaverBinary> resource_saver_binary;
static Ref<ResourceFormatLoaderBinary> resource_loader_binary;
static Ref<ResourceFormatLoader> resource_format_importer;
static Ref<ResourceFormatSaver> resource_format_importer_saver;
static Ref<ResourceFormatLoader> resource_format_image;
static Ref<ResourceFormatLoader> resource_format_po;
static Ref<ResourceFormatSaver> resource_format_saver_crypto;
static Ref<ResourceFormatLoader> resource_format_loader_crypto;
static Ref<ResourceFormatSaver> resource_saver_json;
static Ref<ResourceFormatLoader> resource_loader_json;

Error _importer_saver_set_uid(const String& p_path, ResourceUID::ID p_uid);
Ref<Resource> _image_res_load(const String& p_path, const String& p_original_path, Error* r_error, bool p_use_sub_threads, float* r_progress, ResourceFormatLoader::CacheMode p_cache_mode);
bool _image_res_handles_type(const String& p_type);
String _image_res_get_type(const String& p_path);
static const char* const _image_res_exts[] = { "image", nullptr };

Ref<Resource> _po_res_load(const String& p_path, const String& p_original_path, Error* r_error, bool p_use_sub_threads, float* r_progress, ResourceFormatLoader::CacheMode p_cache_mode);
bool _po_res_handles_type(const String& p_type);
String _po_res_get_type(const String& p_path);
static const char* const _po_res_exts[] = { "po", "mo", nullptr };

static Ref<Resource> _crypto_res_load(const String& p_path, const String& p_original_path, Error* r_error, bool p_use_sub_threads, float* r_progress, ResourceFormatLoader::CacheMode p_cache_mode);
static bool _crypto_res_handles_type(const String& p_type);
static String _crypto_res_get_type(const String& p_path);
static const char* const _crypto_res_exts[] = { "crt", "key", "pub", nullptr };
static Error _crypto_res_save(const Ref<Resource>& p_resource, const String& p_path, uint32_t p_flags);

static Ref<Resource> _json_res_load(const String& p_path, const String& p_original_path, Error* r_error, bool p_use_sub_threads, float* r_progress, ResourceFormatLoader::CacheMode p_cache_mode);
static bool _json_res_handles_type(const String& p_type);
static String _json_res_get_type(const String& p_path);
static const char* const _json_res_exts[] = { "json", nullptr };
static Error _json_res_save(const Ref<Resource>& p_resource, const String& p_path, uint32_t p_flags);
static void _json_res_save_exts(const Ref<Resource>& p_resource, List<String>* p_extensions);

static CoreBind::ResourceLoader* _resource_loader = nullptr;

static Mutex _global_mutex;

static bool _is_core_extensions_registered = false;

void register_core_types()
{
	OS::benchmark_begin_measure("Core", "Register Types");

	CryptoCore::initialize();

	ResourceLoader::initialize();

	resource_format_po = Ref<ResourceFormatLoader>(memnew(ResourceFormatLoader(_po_res_load, _po_res_exts, _po_res_handles_type, _po_res_get_type, true)));
	ResourceLoader::add_resource_format_loader(resource_format_po);

	resource_saver_binary.instantiate();
	ResourceSaver::add_resource_format_saver(resource_saver_binary);
	resource_loader_binary.instantiate();
	ResourceLoader::add_resource_format_loader(resource_loader_binary);

	ResourceFormatImporter::initialize();
	resource_format_importer.instantiate(true);
	ResourceLoader::add_resource_format_loader(resource_format_importer);

	resource_format_importer_saver = Ref<ResourceFormatSaver>(memnew(ResourceFormatSaver(nullptr, nullptr, nullptr, _importer_saver_set_uid)));
	ResourceSaver::add_resource_format_saver(resource_format_importer_saver);

	resource_format_image = Ref<ResourceFormatLoader>(memnew(ResourceFormatLoader(_image_res_load, _image_res_exts, _image_res_handles_type, _image_res_get_type)));
	ResourceLoader::add_resource_format_loader(resource_format_image);

	resource_format_saver_crypto = Ref<ResourceFormatSaver>(memnew(ResourceFormatSaver(_crypto_res_save)));
	ResourceSaver::add_resource_format_saver(resource_format_saver_crypto);

	resource_format_loader_crypto = Ref<ResourceFormatLoader>(memnew(ResourceFormatLoader(_crypto_res_load, _crypto_res_exts, _crypto_res_handles_type, _crypto_res_get_type, true)));
	ResourceLoader::add_resource_format_loader(resource_format_loader_crypto);

	resource_saver_json = Ref<ResourceFormatSaver>(memnew(ResourceFormatSaver(_json_res_save, nullptr, _json_res_save_exts)));
	ResourceSaver::add_resource_format_saver(resource_saver_json);

	resource_loader_json = Ref<ResourceFormatLoader>(memnew(ResourceFormatLoader(_json_res_load, _json_res_exts, _json_res_handles_type, _json_res_get_type, true)));
	ResourceLoader::add_resource_format_loader(resource_loader_json);

#ifndef DISABLE_DEPRECATED
#endif

	ResourceUID::initialize();

	IP::initialize();

	OS::benchmark_end_measure("Core", "Register Types");
}

void register_core_settings() {}

void register_early_core_singletons() {}

void register_core_singletons() {}

void register_core_extensions()
{
	OS::benchmark_begin_measure("Core", "Register Extensions");

	// Hardcoded for now.
	_is_core_extensions_registered = true;

	OS::benchmark_end_measure("Core", "Register Extensions");
}

void unregister_core_extensions()
{
	OS::benchmark_begin_measure("Core", "Unregister Extensions");
	OS::benchmark_end_measure("Core", "Unregister Extensions");
}

void unregister_core_types()
{
	IP::finalize();
	ResourceFormatImporter::finalize();
	ResourceUID::finalize();
}

#include "core/templates/rb_set.h"
#include "core/typedefs.h"

#ifdef TOOLS_ENABLED
#include "core/version_generated.gen.h" // IWYU pragma: keep. For mono.
#endif									 // TOOLS_ENABLED

String ProjectSettings::get_project_data_dir_name() { return data->project_data_dir_name; }

String ProjectSettings::get_project_data_path() { return "res://" + get_project_data_dir_name(); }

String ProjectSettings::get_resource_path()
{
	if (data) {
		return data->resource_path;
	}
	return "res://";
}

// This returns paths like "res://.godot/imported".
String ProjectSettings::get_imported_files_path()
{
	return get_project_data_path().path_join("imported");
}

#ifdef TOOLS_ENABLED
// Returns the features that a project must have when opened with this build of Godot.
// This is used by the project manager to provide the initial_settings for config/features.
const Vector<String> ProjectSettings::get_required_features()
{
	Vector<String> features;
	features.append(VLTR_VERSION_BRANCH);
#ifdef REAL_T_IS_DOUBLE
	features.append("Double Precision");
#endif
	return features;
}

// Returns the features supported by this build of Godot. Includes all required features.
const Vector<String> ProjectSettings::_get_supported_features()
{
	Vector<String> features = get_required_features();

#ifdef LIBGODOT_ENABLED
	features.append("LibGodot");
#endif

#ifdef MODULE_MONO_ENABLED
	features.append("C#");
#endif
	// Allow pinning to a specific patch number or build type by marking
	// them as supported. They're only used if the user adds them manually.
	features.append(VLTR_VERSION_BRANCH "." _MKSTR(VLTR_VERSION_PATCH));
	features.append(VLTR_VERSION_FULL_CONFIG);
	features.append(VLTR_VERSION_FULL_BUILD);

#ifdef RD_ENABLED
	features.append("Forward Plus");
	features.append("Mobile");
#endif

#ifdef GLES3_ENABLED
	features.append("GL Compatibility");
#endif
	return features;
}

// Returns the features that this project needs but this build of Godot lacks.
const Vector<String> ProjectSettings::get_unsupported_features(
	const Vector<String>& p_project_features)
{
	Vector<String> unsupported_features;
	Vector<String> supported_features = _get_supported_features();
	for (int i = 0; i < p_project_features.size(); i++) {
		if (!supported_features.has(p_project_features[i])) {
			// Temporary compatibility code to ease upgrade to 4.0 beta 2+.
			if (p_project_features[i].begins_with("Vulkan")) {
				continue;
			}
			unsupported_features.append(p_project_features[i]);
		}
	}
	unsupported_features.sort();
	return unsupported_features;
}

// Returns the features that both this project has and this build of Godot has, ensuring required
// features exist.
const Vector<String> ProjectSettings::_trim_to_supported_features(
	const Vector<String>& p_project_features)
{
	// Remove unsupported features if present.
	Vector<String> features = Vector<String>(p_project_features);
	Vector<String> supported_features = _get_supported_features();
	for (int i = p_project_features.size() - 1; i > -1; i--) {
		if (!supported_features.has(p_project_features[i])) {
			features.remove_at(i);
		}
	}
	// Add required features if not present.
	Vector<String> required_features = get_required_features();
	for (int i = 0; i < required_features.size(); i++) {
		if (!features.has(required_features[i])) {
			features.append(required_features[i]);
		}
	}
	features.sort();
	return features;
}
#endif // TOOLS_ENABLED

String ProjectSettings::localize_path(const String& p_path)
{
	String path = p_path.simplify_path();

	if (data->resource_path.is_empty() ||
		(path.is_absolute_path() && !path.begins_with(data->resource_path))) {
		return path;
	}

	// Check if we have a special path (like res://) or a protocol identifier.
	int p = path.find("://");
	bool found = false;
	if (p > 0) {
		found = true;
		for (int i = 0; i < p; i++) {
			if (!is_ascii_alphanumeric_char(path[i])) {
				found = false;
				break;
			}
		}
	}
	if (found) {
		return path;
	}

	Ref<DirAccess> dir = DirAccess::create(DirAccess::ACCESS_FILESYSTEM);

	if (dir->change_dir(path) == OK) {
		String cwd = dir->get_current_dir();
		cwd = cwd.replace_char('\\', '/');

		// Ensure that we end with a '/'.
		// This is important to ensure that we do not wrongly localize the resource path
		// in an absolute path that just happens to contain this string but points to a
		// different folder (e.g. "/my/project" as resource_path would be contained in
		// "/my/project_data", even though the latter is not part of res://.
		// `path_join("")` is an easy way to ensure we have a trailing '/'.
		const String res_path = data->resource_path.path_join("");

		// DirAccess::get_current_dir() is not guaranteed to return a path that with a trailing '/',
		// so we must make sure we have it as well in order to compare with 'res_path'.
		cwd = cwd.path_join("");

		if (!cwd.begins_with(res_path)) {
			return path;
		}

		return cwd.replace_first(res_path, "res://");
	}
	else {
		int sep = path.rfind_char('/');
		if (sep == -1) {
			return "res://" + path;
		}

		String parent = path.substr(0, sep);

		String plocal = localize_path(parent);
		if (plocal.is_empty()) {
			return "";
		}
		// Only strip the starting '/' from 'path' if its parent ('plocal') ends with '/'
		if (plocal[plocal.length() - 1] == '/') {
			sep += 1;
		}
		return plocal + path.substr(sep);
	}
}

void ProjectSettings::add_hidden_prefix(const String& p_prefix)
{
	data->hidden_prefixes.push_back(p_prefix);
}

String ProjectSettings::globalize_path(const String& p_path)
{
	if (p_path.begins_with("res://")) {
		if (!data->resource_path.is_empty()) {
			return p_path.replace("res:/", data->resource_path);
		}
		return p_path.replace("res://", "");
	}
	else if (p_path.begins_with("uid://")) {
		const String path = ResourceUID::uid_to_path(p_path);
		if (!data->resource_path.is_empty()) {
			return path.replace("res:/", data->resource_path);
		}
		return path.replace("res://", "");
	}
	else if (p_path.begins_with("user://")) {
		String data_dir = OS::get_user_data_dir();
		if (!data_dir.is_empty()) {
			return p_path.replace("user:/", data_dir);
		}
		return p_path.replace("user://", "");
	}

	return p_path;
}

void ProjectSettings::_queue_changed(const String& p_name)
{
	data->changed_settings.insert(p_name);
}

void ProjectSettings::_emit_changed()
{
	if (!data->is_changed) {
		return;
	}
	data->is_changed = false;

	// Clear the changed settings after emitting the signal
	data->changed_settings.clear();
}

bool ProjectSettings::load_resource_pack(const String& p_pack, bool p_replace_files, int p_offset)
{
	return ProjectSettings::_load_resource_pack(p_pack, p_replace_files, p_offset, false);
}

bool ProjectSettings::_load_resource_pack(
	const String& p_pack, bool p_replace_files, int p_offset, bool p_main_pack)
{
	if (PackedData::is_disabled()) {
		return false;
	}

	if (p_pack == "res://") {
		// Loading the resource directory as a pack source is reserved for internal use only.
		return false;
	}

	if (!p_main_pack && !data->using_datapack && !OS::get_resource_dir().is_empty()) {
		// Add the project's resource file system to PackedData so directory access keeps working
		// when the game is running without a main pack, like in the editor or on Android.
		PackedData::add_pack_source(PACK_SOURCE_DIRECTORY);
		PackedData::add_pack("res://", false, 0);
		DirAccess::make_default<DirAccessPack>(DirAccess::ACCESS_RESOURCES);
		data->using_datapack = true;
	}

	bool ok = PackedData::add_pack(p_pack, p_replace_files, p_offset) == OK;
	if (!ok) {
		return false;
	}

	if (data->project_loaded) {
		// This pack may have declared new global classes (make sure they are picked up).
		refresh_global_class_list();

		// This pack may have defined new UIDs, make sure they are cached.
		ResourceUID::load_from_cache(false);
	}

	// If the data pack was found, all directory access will be from here.
	if (!data->using_datapack) {
		DirAccess::make_default<DirAccessPack>(DirAccess::ACCESS_RESOURCES);
		data->using_datapack = true;
	}

	return true;
}

/*
 * This method is responsible for loading a project.vltr file and/or data file
 * using the following merit order:
 *  - If using NetworkClient, try to lookup project file or fail.
 *  - If --main-pack was passed by the user (`p_main_pack`), load it or fail.
 *  - Search for project PCKs automatically. For each step we try loading a potential
 *    PCK, and if it doesn't work, we proceed to the next step. If any step succeeds,
 *    we try loading the project settings, and abort if it fails. Steps:
 *    o Bundled PCK in the executable.
 *    o [macOS only] PCK with same basename as the binary in the .app resource dir.
 *    o PCK with same basename as the binary in the binary's directory. We handle both
 *      changing the extension to '.pck' (e.g. 'win_game.exe' -> 'win_game.pck') and
 *      appending '.pck' to the binary name (e.g. 'linux_game' -> 'linux_game.pck').
 *    o PCK with the same basename as the binary in the current working directory.
 *      Same as above for the two possible PCK file names.
 *  - On Android, look for 'assets.sparsepck' and try loading it, if it doesn't work,
 *    proceed to the next step.
 *  - On relevant platforms (Android/iOS), lookup project file in OS resource path.
 *    If found, load it or fail.
 *  - Lookup project file in passed `p_path` (--path passed by the user), i.e. we
 *    are running from source code.
 *    If not found and `p_upwards` is true, look for project files in parent folders
 *    up to the system root (used to run a game from command line while in a subfolder).
 *    If a project file is found, load it or fail.
 *    If nothing was found, error out.
 */
Error ProjectSettings::_setup(
	const String& p_path, const String& p_main_pack, bool p_upwards, bool p_ignore_override)
{
	// Reset any previous resource_path before querying OS::get_resource_dir(), which on
	// desktop delegates back to ProjectSettings::get_resource_path().
	data->resource_path = String();

	if (!OS::get_resource_dir().is_empty()) {
		// OS will call ProjectSettings->get_resource_path which will be empty if not overridden!
		// If the OS would rather use a specific location, then it will not be empty.
		data->resource_path = OS::get_resource_dir().replace_char('\\', '/');
		if (!data->resource_path.is_empty() &&
			data->resource_path[data->resource_path.length() - 1] == '/') {
			data->resource_path =
				data->resource_path.substr(0, data->resource_path.length() - 1); // Chop end.
		}
	}

	// Attempt with a user-defined main pack first

	if (!p_main_pack.is_empty()) {
		bool ok = _load_resource_pack(p_main_pack, false, 0, true);
		Error err = _load_settings_text_or_binary("res://project.vltr", "res://project.binary");
		return err;
	}

	String exec_path = OS::get_executable_path();

	if (!exec_path.is_empty()) {
		// We do several tests sequentially until one succeeds to find a PCK,
		// and if so, we attempt loading it at the end.

		// Attempt with PCK bundled into executable.
		bool found = _load_resource_pack(exec_path, false, 0, true);

		// Attempt with exec_name.pck.
		// (This is the usual case when distributing a Godot game.)
		String exec_dir = exec_path.get_base_dir();
		String exec_filename = exec_path.get_file();
		String exec_basename = exec_filename.get_basename();

		// Based on the OS, it can be the exec path + '.pck' (Linux w/o extension, macOS in .app
		// bundle) or the exec path's basename + '.pck' (Windows). We need to test both
		// possibilities as extensions for Linux binaries are optional (so both 'mygame.bin' and
		// 'mygame' should be able to find 'mygame.pck').

#if defined(MACOS_ENABLED) || defined(APPLE_EMBEDDED_ENABLED)
		if (!found) {
			// Attempt to load PCK from macOS .app bundle resources.
			found =
				_load_resource_pack(OS::get_bundle_resource_dir().path_join(exec_basename + ".pck"),
					false, 0, true) ||
				_load_resource_pack(OS::get_bundle_resource_dir().path_join(exec_filename + ".pck"),
					false, 0, true);
		}
#endif

		if (!found) {
			// Try to load data pack at the location of the executable.
			// As mentioned above, we have two potential names to attempt.
			found =
				_load_resource_pack(exec_dir.path_join(exec_basename + ".pck"), false, 0, true) ||
				_load_resource_pack(exec_dir.path_join(exec_filename + ".pck"), false, 0, true);
		}

		if (!found) {
			// If we couldn't find them next to the executable, we attempt
			// the current working directory. Same story, two tests.
			found = _load_resource_pack(exec_basename + ".pck", false, 0, true) ||
					_load_resource_pack(exec_filename + ".pck", false, 0, true);
		}

		// If we opened our package, try and load our project.
		if (found) {
			Error err = _load_settings_text_or_binary("res://project.vltr", "res://project.binary");
			return err;
		}
	}

#ifdef ANDROID_ENABLED
	// Attempt to load sparse PCK assets.
	_load_resource_pack("res://assets.sparsepck", false, 0, true);
#endif

	// Try to use the filesystem for files, according to OS.
	// (Only Android -when reading from PCK-.)

	if (!OS::get_resource_dir().is_empty()) {
		Error err = _load_settings_text_or_binary("res://project.vltr", "res://project.binary");
		return err;
	}

#if defined(MACOS_ENABLED) || defined(APPLE_EMBEDDED_ENABLED)
	// Attempt to load project file from macOS .app bundle resources.
	resource_path = OS::get_bundle_resource_dir();
	if (!resource_path.is_empty()) {
		if (resource_path[resource_path.length() - 1] == '/') {
			resource_path = resource_path.substr(0, resource_path.length() - 1); // Chop end.
		}
		Ref<DirAccess> d = DirAccess::create(DirAccess::ACCESS_FILESYSTEM);
		ERR_FAIL_COND_V_MSG(d.is_null(), ERR_CANT_CREATE,
			vformat("Cannot create DirAccess for path '%s'.", resource_path));
		d->change_dir(resource_path);

		Error err;

		err = _load_settings_text_or_binary(
			resource_path.path_join("project.vltr"), resource_path.path_join("project.binary"));
		if (err == OK && !p_ignore_override) {
			// Optional, we don't mind if it fails.
#ifdef OVERRIDE_ENABLED
			bool disable_override =
				GLOBAL_GET("application/config/disable_project_settings_override");
			if (!disable_override) {
				_load_settings_text(resource_path.path_join("override.cfg"));
			}
#endif // OVERRIDE_ENABLED
			return err;
		}
	}
#endif // MACOS_ENABLED

	// Nothing was found, try to find a project file in provided path (`p_path`)
	// or, if requested (`p_upwards`) in parent directories.

	Ref<DirAccess> d = DirAccess::create(DirAccess::ACCESS_FILESYSTEM);
	d->change_dir(p_path);

	String current_dir = d->get_current_dir();
	bool found = false;
	Error err;

	while (true) {
		// Set the resource path early so things can be resolved when loading.
		data->resource_path = current_dir;
		data->resource_path =
			data->resource_path.replace_char('\\', '/'); // Windows path to Unix path just in case.
		err = _load_settings_text_or_binary(
			current_dir.path_join("project.vltr"), current_dir.path_join("project.binary"));
		if (err == OK) {
			found = true;
			break;
		}

#if defined(OVERRIDE_PATH_ENABLED)
		if (p_upwards) {
			// Try to load settings ascending through parent directories
			d->change_dir("..");
			if (d->get_current_dir() == current_dir) {
				break; // not doing anything useful
			}
			current_dir = d->get_current_dir();
		}
		else {
#else
		{
#endif
			break;
		}
	}

	if (!found) {
		data->resource_path = String();
		return err;
	}

	if (data->resource_path.length() &&
		data->resource_path[data->resource_path.length() - 1] == '/') {
		data->resource_path =
			data->resource_path.substr(0, data->resource_path.length() - 1); // Chop end.
	}

	return OK;
}

Error ProjectSettings::setup(
	const String& p_path, const String& p_main_pack, bool p_upwards, bool p_ignore_override)
{
	Error err = _setup(p_path, p_main_pack, p_upwards, p_ignore_override);

	// Updating the default value after the project settings have loaded.
	data->project_data_dir_name = PROJECT_DATA_DIR_NAME_SUFFIX;

	// Using GLOBAL_GET on every block for compressing can be slow, so assigning here.
	load_scene_groups_cache();

	data->project_loaded = err == OK;
	return err;
}

Error ProjectSettings::_load_settings_binary(const String& p_path)
{
	Error err;
	Ref<FileAccess> f = FileAccess::open(p_path, FileAccess::READ, &err);
	if (err != OK) {
		return err;
	}

	uint8_t hdr[4];
	f->get_buffer(hdr, 4);
	ERR_FAIL_COND_V_MSG((hdr[0] != 'E' || hdr[1] != 'C' || hdr[2] != 'F' || hdr[3] != 'G'),
		ERR_FILE_CORRUPT, "Corrupted header in binary project.binary (not ECFG).");

	uint32_t count = f->get_32();

	for (uint32_t i = 0; i < count; i++) {
		uint32_t slen = f->get_32();
		CharString cs;
		cs.resize_uninitialized(slen + 1);
		cs[slen] = 0;
		f->get_buffer((uint8_t*)cs.ptr(), slen);
		String key = String::utf8(cs.ptr(), slen);

		uint32_t vlen = f->get_32();
		Vector<uint8_t> d;
		d.resize(vlen);
		f->get_buffer(d.ptrw(), vlen);
	}

	return OK;
}

Error ProjectSettings::save()
{
	Error error = save_custom(get_resource_path().path_join("project.vltr"));
	if (error == OK) {
		data->last_save_time =
			FileAccess::get_modified_time(get_resource_path().path_join("project.vltr"));
	}
	return error;
}

Error ProjectSettings::_save_settings_binary(const String& p_file,
	const RBMap<String, List<String>>& p_props, const StringMap& p_custom,
	const String& p_custom_features)
{
	Error err;
	Ref<FileAccess> file = FileAccess::open(p_file, FileAccess::WRITE, &err);

	uint8_t hdr[4] = {'E', 'C', 'F', 'G'};
	file->store_buffer(hdr, 4);

	int count = 0;

	for (const KeyValue<String, List<String>>& E : p_props) {
		count += E.value.size();
	}

	if (!p_custom_features.is_empty()) {
		// Store how many properties are saved, add one for custom features, which must always go
		// first.
		file->store_32(uint32_t(count + 1));

		int len;
		Vector<uint8_t> buff;
		buff.resize(len);
		file->store_32(uint32_t(len));
		file->store_buffer(buff.ptr(), buff.size());

	}
	else {
		// Store how many properties are saved.
		file->store_32(uint32_t(count));
	}

	for (const KeyValue<String, List<String>>& E : p_props) {
		for (const String& key : E.value) {
			String k = key;
			if (!E.key.is_empty()) {
				k = E.key + "/" + k;
			}
			file->store_pascal_string(k);
			int len;
			Vector<uint8_t> buff;
			buff.resize(len);
			file->store_32(uint32_t(len));
			file->store_buffer(buff.ptr(), buff.size());
		}
	}

	return OK;
}

Error ProjectSettings::_save_settings_text(const String& p_file,
	const RBMap<String, List<String>>& p_props, const StringMap& p_custom,
	const String& p_custom_features)
{
	Error err;
	Ref<FileAccess> file = FileAccess::open(p_file, FileAccess::WRITE, &err);

	file->store_line("; Engine configuration file.");
	file->store_line("; It's best edited using the editor UI and not directly,");
	file->store_line("; since the parameters that go here are not all obvious.");
	file->store_line(";");
	file->store_line("; Format:");
	file->store_line(";   [section] ; section goes between []");
	file->store_line(";   param=value ; assign values to parameters");
	file->store_line("");

	file->store_string("config_version=" + itos(CONFIG_VERSION) + "\n");
	if (!p_custom_features.is_empty()) {
		file->store_string("custom_features=\"" + p_custom_features + "\"\n");
	}
	file->store_string("\n");

	for (const KeyValue<String, List<String>>& E : p_props) {
		if (E.key != p_props.begin()->key) {
			file->store_string("\n");
		}

		if (!E.key.is_empty()) {
			file->store_string("[" + E.key + "]\n\n");
		}
		for (const String& F : E.value) {
			String key = F;
			if (!E.key.is_empty()) {
				key = E.key + "/" + key;
			}
			String vstr;
			file->store_string(F.property_name_encode() + "=" + vstr + "\n");
		}
	}

	return OK;
}

Error ProjectSettings::_save_custom_bnd(const String& p_file) { return save_custom(p_file); }

#ifdef TOOLS_ENABLED
bool _csproj_exists(const String& p_root_dir)
{
	Ref<DirAccess> dir = DirAccess::open(p_root_dir);
	ERR_FAIL_COND_V(dir.is_null(), false);

	dir->list_dir_begin();
	String file_name = dir->_get_next();
	while (file_name != "") {
		if (!dir->current_is_dir() && file_name.get_extension() == "csproj") {
			return true;
		}
		file_name = dir->_get_next();
	}

	return false;
}
#endif // TOOLS_ENABLED

Error ProjectSettings::save_custom(const String& p_path, const StringMap& p_custom,
	const Vector<String>& p_custom_features, bool p_merge_with_current)
{
	ERR_FAIL_COND_V_MSG(
		p_path.is_empty(), ERR_INVALID_PARAMETER, "Project settings save path cannot be empty.");

	RBMap<String, List<String>> save_props;
	String save_features;
	for (int i = 0; i < p_custom_features.size(); i++) {
		if (i > 0) {
			save_features += ",";
		}
		String f = p_custom_features[i].strip_edges().remove_char('\"');
		save_features += f;
	}
	if (p_path.ends_with(".vltr")) {
		Error err = OK;
		Ref<FileAccess> file = FileAccess::open(p_path, FileAccess::WRITE, &err);
		ERR_FAIL_COND_V_MSG(file.is_null(), err != OK ? err : ERR_CANT_OPEN,
			vformat("Failed to open '%s' for writing.", p_path));
		file->store_buffer((const uint8_t*)&data->project, sizeof(VoltaireProjectFile));
		return OK;
	}
	else if (p_path.ends_with("override.cfg")) {
		return _save_settings_text(p_path, save_props, p_custom, save_features);
	}
	else if (p_path.ends_with(".binary")) {
		return _save_settings_binary(p_path, save_props, p_custom, save_features);
	}
	return ERR_FILE_UNRECOGNIZED;
}

bool ProjectSettings::is_using_datapack() { return data->using_datapack; }

bool ProjectSettings::is_project_loaded() { return data->project_loaded; }

Vector<String> ProjectSettings::get_changed_settings()
{
	Vector<String> arr;
	for (const String& setting : data->changed_settings) {
		arr.push_back(setting);
	}
	return arr;
}

bool ProjectSettings::check_changed_settings_in_group(const String& p_setting_prefix)
{
	for (const String& setting : data->changed_settings) {
		if (String(setting).begins_with(p_setting_prefix)) {
			return true;
		}
	}
	return false;
}

String ProjectSettings::get_global_class_list_path()
{
	return get_project_data_path().path_join("global_script_class_cache.cfg");
}

bool ProjectSettings::has_custom_feature(const String& p_feature)
{
	return data->custom_features.has(p_feature);
}

const HashMap<String, ProjectSettings::AutoloadInfo>& ProjectSettings::get_autoload_list()
{
	return data->autoloads;
}

void ProjectSettings::add_autoload(const AutoloadInfo& p_autoload, bool p_front_insert)
{
	ERR_FAIL_COND_MSG(p_autoload.first.first == String(), "Trying to add autoload with no name.");
	if (p_front_insert) {
		if (data->autoloads.has(p_autoload.first.first)) {
			data->autoloads.erase(p_autoload.first.first);
		}
		data->autoloads.insert(p_autoload.first.first, p_autoload, true);
	}
	else {
		data->autoloads[p_autoload.first.first] = p_autoload;
	}
}

void ProjectSettings::remove_autoload(const String& p_autoload)
{
	ERR_FAIL_COND_MSG(!data->autoloads.has(p_autoload), "Trying to remove non-existent autoload.");
	data->autoloads.erase(p_autoload);
}

bool ProjectSettings::has_autoload(const String& p_autoload)
{
	return data->autoloads.has(p_autoload);
}

ProjectSettings::AutoloadInfo ProjectSettings::get_autoload(const String& p_name)
{
	ERR_FAIL_COND_V_MSG(
		!data->autoloads.has(p_name), AutoloadInfo(), "Trying to get non-existent autoload.");
	return data->autoloads[p_name];
}

void ProjectSettings::fix_autoload_paths()
{
	for (KeyValue<String, AutoloadInfo>& kv : data->autoloads) {
		kv.value.first.second = ResourceUID::ensure_path(kv.value.first.second);
	}
}

const HashMap<String, String>& ProjectSettings::get_global_groups_list()
{
	return data->global_groups;
}

void ProjectSettings::add_global_group(const String& p_name, const String& p_description)
{
	ERR_FAIL_COND_MSG(p_name == String(), "Trying to add global group with no name.");
	data->global_groups[p_name] = p_description;
}

void ProjectSettings::remove_global_group(const String& p_name)
{
	ERR_FAIL_COND_MSG(
		!data->global_groups.has(p_name), "Trying to remove non-existent global group.");
	data->global_groups.erase(p_name);
}

bool ProjectSettings::has_global_group(const String& p_name)
{
	return data->global_groups.has(p_name);
}

void ProjectSettings::remove_scene_groups_cache(const String& p_path)
{
	data->scene_groups_cache.erase(p_path);
}

void ProjectSettings::add_scene_groups_cache(const String& p_path, const HashSet<String>& p_cache)
{
	data->scene_groups_cache[p_path] = p_cache;
}

void ProjectSettings::save_scene_groups_cache()
{
	Ref<ConfigFile> cf;
	cf.instantiate();
	for (const KeyValue<String, HashSet<String>>& E : data->scene_groups_cache) {
		if (E.value.is_empty()) {
			continue;
		}
	}
	cf->save(get_scene_groups_cache_path());
}

String ProjectSettings::get_scene_groups_cache_path()
{
	return get_project_data_path().path_join("scene_groups_cache.cfg");
}

const HashMap<String, HashSet<String>>& ProjectSettings::get_scene_groups_cache()
{
	return data->scene_groups_cache;
}

bool ProjectSettings::has_editor_setting_override(const String& p_setting)
{
	return has_setting(EDITOR_SETTING_OVERRIDE_PREFIX + p_setting);
}

bool ProjectSettings::has_setting(const String& p_var) { return true; }

void ProjectSettings::load_scene_groups_cache() {}

void ProjectSettings::_convert_to_last_version(int p_from_version) {}

void ProjectSettings::refresh_global_class_list() {}

void ProjectSettings::get_argument_options(
	const String& p_function, int p_idx, List<String>* r_options)
{
}

bool ProjectSettings::is_initialized() { return data != nullptr; }

void ProjectSettings::initialize()
{
	if (!data) {
		data = memnew(Data);
		vltr_project_init(&data->project, "Voltaire Project", "");
		_add_builtin_input_map();
	}
}

void ProjectSettings::finalize()
{
	memdelete(data);
	data = nullptr;
}

void ProjectSettings::_add_builtin_input_map() {}

static Error _load_settings_vltr(const String& p_path, VoltaireProjectFile& r_out)
{
	Error err = OK;
	Ref<FileAccess> f = FileAccess::open(p_path, FileAccess::READ, &err);
	if (f.is_null()) {
		return err != OK ? err : ERR_FILE_NOT_FOUND;
	}
	if (f->get_length() < (int64_t)
sizeof(VoltaireProjectFile)) {
		return ERR_FILE_CORRUPT;
	}
	VoltaireProjectFile loaded;
	f->get_buffer((uint8_t*)&loaded, sizeof(VoltaireProjectFile));
	if (!vltr_project_valid(&loaded)) {
		return ERR_FILE_CORRUPT;
	}
	r_out = loaded;
	return OK;
}

Error ProjectSettings::_load_settings_text(const String& p_path)
{
	if (p_path.ends_with(".vltr")) {
		Error err = _load_settings_vltr(p_path, data->project);
		if (err == OK) {
			data->last_save_time = FileAccess::get_modified_time(p_path);
		}
		return err;
	}

	Error err;
	Ref<FileAccess> f = FileAccess::open(p_path, FileAccess::READ, &err);
	if (f.is_null()) {
		return ERR_FILE_NOT_FOUND;
	}
	data->last_save_time = FileAccess::get_modified_time(p_path);
	return OK;
}

Error ProjectSettings::_load_settings_text_or_binary(
	const String& p_vltr_path, const String& p_bin_path)
{
	// Attempt first to load the binary project.vltr file.
	Error err = _load_settings_vltr(p_vltr_path, data->project);
	if (err == OK) {
		data->last_save_time = FileAccess::get_modified_time(p_vltr_path);
		return OK;
	}

	// Fallback to legacy project.binary if present.
	return _load_settings_binary(p_bin_path);
}

Error ProjectSettings::load_custom(const String& p_path)
{
	if (p_path.ends_with(".vltr")) {
		return _load_settings_vltr(p_path, data->project);
	}
	if (p_path.ends_with(".binary")) {
		return _load_settings_binary(p_path);
	}
	return _load_settings_text(p_path);
}

#include "main/splash.gen.h"
#include "main/splash.gen.h"
#include "servers/display/display_server.h"

void Engine::_update_time_scale()
{
	_time_scale = _user_time_scale * _game_time_scale;
	user_ips = MAX(1, ips * _user_time_scale);
	max_user_physics_steps_per_frame =
		MAX(max_physics_steps_per_frame, max_physics_steps_per_frame * _user_time_scale);
}

void Engine::set_physics_ticks_per_second(int p_ips)
{
	ERR_FAIL_COND_MSG(p_ips <= 0, "Engine iterations per second must be greater than 0.");
	ips = p_ips;
	_update_time_scale();
}

int Engine::get_physics_ticks_per_second() { return ips; }

int Engine::get_user_physics_ticks_per_second() { return user_ips; }

void Engine::set_max_physics_steps_per_frame(int p_max_physics_steps)
{
	ERR_FAIL_COND_MSG(p_max_physics_steps <= 0,
		"Maximum number of physics steps per frame must be greater than 0.");
	max_physics_steps_per_frame = p_max_physics_steps;
	_update_time_scale();
}

int Engine::get_max_physics_steps_per_frame() { return max_physics_steps_per_frame; }

int Engine::get_user_max_physics_steps_per_frame()
{
	return max_user_physics_steps_per_frame;
}

void Engine::set_physics_jitter_fix(double p_threshold)
{
	if (p_threshold < 0) {
		p_threshold = 0;
	}
	physics_jitter_fix = p_threshold;
}

double Engine::get_physics_jitter_fix() { return physics_jitter_fix; }

void Engine::set_max_fps(int p_fps)
{
	_max_fps = p_fps > 0 ? p_fps : 0;

	if (RD::data) {
		RD::_set_max_fps(_max_fps);
	}
}

int Engine::get_max_fps() { return _max_fps; }

void Engine::set_audio_output_latency(int p_msec)
{
	_audio_output_latency = p_msec > 1 ? p_msec : 1;
}

int Engine::get_audio_output_latency() { return _audio_output_latency; }

void Engine::increment_frames_drawn()
{
	if (frame_server_synced) {
		server_syncs++;
	}
	else {
		server_syncs = 0;
	}
	frame_server_synced = false;

	frames_drawn++;
}

uint64_t Engine::get_frames_drawn() { return frames_drawn; }

void Engine::set_frame_delay(uint32_t p_msec) { _frame_delay = p_msec; }

uint32_t Engine::get_frame_delay() { return _frame_delay; }

void Engine::set_time_scale(double p_scale)
{
	_game_time_scale = p_scale;
	_update_time_scale();
}

double Engine::get_time_scale() { return freeze_time_scale ? 0.0 : _game_time_scale; }

void Engine::set_user_time_scale(double p_scale)
{
	_user_time_scale = p_scale;
	_update_time_scale();
}

double Engine::get_effective_time_scale() { return freeze_time_scale ? 0.0 : _time_scale; }

double Engine::get_unfrozen_time_scale() { return _time_scale; }

String Engine::get_license_text() { return String(GODOT_LICENSE_TEXT); }

String Engine::get_architecture_name()
{
#if defined(__x86_64) || defined(__x86_64__) || defined(__amd64__) || defined(_M_X64)
	return "x86_64";
#elif defined(__i386) || defined(__i386__) || defined(_M_IX86)
	return "x86_32";
#elif defined(__aarch64__) || defined(_M_ARM64) || defined(_M_ARM64EC)
	return "arm64";
#elif defined(__arm__) || defined(_M_ARM)
	return "arm32";
#elif defined(__riscv)
	return "rv64";
#elif defined(__powerpc64__)
	return "ppc64";
#elif defined(__loongarch64)
	return "loongarch64";
#elif defined(__wasm64__)
	return "wasm64";
#elif defined(__wasm32__)
	return "wasm32";
#endif
}

bool Engine::is_abort_on_gpu_errors_enabled() { return abort_on_gpu_errors; }

int32_t Engine::get_gpu_index() { return gpu_idx; }

bool Engine::is_validation_layers_enabled() { return use_validation_layers; }

bool Engine::is_generate_spirv_debug_info_enabled() { return generate_spirv_debug_info; }

bool Engine::is_extra_gpu_memory_tracking_enabled() { return extra_gpu_memory_tracking; }

#if defined(DEBUG_ENABLED) || defined(DEV_ENABLED)
bool Engine::is_accurate_breadcrumbs_enabled() { return accurate_breadcrumbs; }
#endif

void Engine::set_print_to_stdout(bool p_enabled) { CoreGlobals::print_line_enabled = p_enabled; }

bool Engine::is_printing_to_stdout() { return CoreGlobals::print_line_enabled; }

void Engine::set_print_error_messages(bool p_enabled)
{
	CoreGlobals::print_error_enabled = p_enabled;
}

bool Engine::is_printing_error_messages() { return CoreGlobals::print_error_enabled; }

void Engine::print_header(const String& p_string)
{
	if (_print_header) {
		__print_line(p_string);
	}
}

void Engine::print_header_rich(const String& p_string)
{
	if (_print_header) {
		__print_line_rich(p_string);
	}
}

String Engine::get_write_movie_path() { return write_movie_path; }

void Engine::set_write_movie_path(const String& p_path) { write_movie_path = p_path; }

void Engine::set_shader_cache_path(const String& p_path) { shader_cache_path = p_path; }

String Engine::get_shader_cache_path() { return shader_cache_path; }

bool Engine::notify_frame_server_synced()
{
	frame_server_synced = true;
	return server_syncs > SERVER_SYNC_FRAME_COUNT_WARNING;
}

void Engine::set_freeze_time_scale(bool p_frozen) { freeze_time_scale = p_frozen; }

void Engine::set_embedded_in_editor(bool p_enabled) { embedded_in_editor = p_enabled; }

bool Engine::is_embedded_in_editor() { return embedded_in_editor; }

#include "core/string/ustring.h"

#include <cstdio>

// Optional physics interpolation warnings try to include the path to the relevant node.
#if defined(DEBUG_ENABLED) && defined(TOOLS_ENABLED)
#include "servers/display/display_server.h"
#endif

static ErrorHandlerList *error_handler_list = nullptr;
static thread_local bool is_printing_error = false;

static void _err_print_fallback(const char *p_function, const char *p_file, int p_line, const char *p_error_details, ErrorHandlerType p_type, bool p_reentrance) {
	if (p_reentrance) {
		fprintf(stderr, "While attempting to print an error, another error was printed:\n");
	}

	fprintf(stderr, "%s: %s\n", _error_handler_type_string(p_type), p_error_details);

	if (p_function && p_file) {
		fprintf(stderr, "   at: %s (%s:%i)\n", p_function, p_file, p_line);
	}
}

void add_error_handler(ErrorHandlerList *p_handler) {
	// If p_handler is already in error_handler_list
	// we'd better remove it first then we can add it.
	// This prevent cyclic redundancy.
	remove_error_handler(p_handler);

	_global_lock();

	p_handler->next = error_handler_list;
	error_handler_list = p_handler;

	_global_unlock();
}

void remove_error_handler(const ErrorHandlerList *p_handler) {
	_global_lock();

	ErrorHandlerList *prev = nullptr;
	ErrorHandlerList *l = error_handler_list;

	while (l) {
		if (l == p_handler) {
			if (prev) {
				prev->next = l->next;
			} else {
				error_handler_list = l->next;
			}
			break;
		}
		prev = l;
		l = l->next;
	}

	_global_unlock();
}

// Errors without messages.
void _err_print_error(const char *p_function, const char *p_file, int p_line, const char *p_error, bool p_editor_notify, ErrorHandlerType p_type) {
	_err_print_error(p_function, p_file, p_line, p_error, "", p_editor_notify, p_type);
}

void _err_print_error(const char *p_function, const char *p_file, int p_line, const String &p_error, bool p_editor_notify, ErrorHandlerType p_type) {
	_err_print_error(p_function, p_file, p_line, p_error.utf8().get_data(), "", p_editor_notify, p_type);
}

// Main error printing function.
void _err_print_error(const char *p_function, const char *p_file, int p_line, const char *p_error, const char *p_message, bool p_editor_notify, ErrorHandlerType p_type) {
	if (!CoreGlobals::print_ready) {
		const char *err_details = (p_message && *p_message) ? p_message : p_error;
		_err_print_fallback(p_function, p_file, p_line, err_details, p_type, false);
		return;
	}

	if (is_printing_error) {
		// Fallback if we're already printing an error, to prevent infinite recursion.
		const char *err_details = (p_message && *p_message) ? p_message : p_error;
		_err_print_fallback(p_function, p_file, p_line, err_details, p_type, true);
		return;
	}

	is_printing_error = true;

	// Fallback if errors happen before OS init or after it's destroyed.
	const char *err_details = (p_message && *p_message) ? p_message : p_error;
	_err_print_fallback(p_function, p_file, p_line, err_details, p_type, false);

	_global_lock();

	ErrorHandlerList *l = error_handler_list;
	while (l) {
		l->errfunc(l->userdata, p_function, p_file, p_line, p_error, p_message, p_editor_notify, p_type);
		l = l->next;
	}

	_global_unlock();

	is_printing_error = false;
}

// For printing errors when we may crash at any point, so we must flush ASAP a lot of lines
// but we don't want to make it noisy by printing lots of file & line info (because it's already
// been printing by a preceding _err_print_error).
void _err_print_error_asap(const String &p_error, ErrorHandlerType p_type) {
	const CharString err_details_str = p_error.utf8();
	const char *err_details = err_details_str.get_data();

	if (!CoreGlobals::print_ready) {
		_err_print_fallback(nullptr, nullptr, 0, err_details, p_type, false);
		return;
	}

	if (is_printing_error) {
		// Fallback if we're already printing an error, to prevent infinite recursion.
		_err_print_fallback(nullptr, nullptr, 0, err_details, p_type, true);
		return;
	}

	is_printing_error = true;
	if (OS::is_initialized()) {
		OS::printerr("%s: %s\n", _error_handler_type_string(p_type), err_details);
	} else {
		// Fallback if errors happen before OS init or after it's destroyed.
		_err_print_fallback(nullptr, nullptr, 0, err_details, p_type, false);
	}

	_global_lock();

	ErrorHandlerList *l = error_handler_list;
	while (l) {
		l->errfunc(l->userdata, "", "", 0, err_details, "", false, p_type);
		l = l->next;
	}

	_global_unlock();

	is_printing_error = false;
}

// Errors with message. (All combinations of p_error and p_message as String or char*.)
void _err_print_error(const char *p_function, const char *p_file, int p_line, const String &p_error, const char *p_message, bool p_editor_notify, ErrorHandlerType p_type) {
	_err_print_error(p_function, p_file, p_line, p_error.utf8().get_data(), p_message, p_editor_notify, p_type);
}

void _err_print_error(const char *p_function, const char *p_file, int p_line, const char *p_error, const String &p_message, bool p_editor_notify, ErrorHandlerType p_type) {
	_err_print_error(p_function, p_file, p_line, p_error, p_message.utf8().get_data(), p_editor_notify, p_type);
}

void _err_print_error(const char *p_function, const char *p_file, int p_line, const String &p_error, const String &p_message, bool p_editor_notify, ErrorHandlerType p_type) {
	_err_print_error(p_function, p_file, p_line, p_error.utf8().get_data(), p_message.utf8().get_data(), p_editor_notify, p_type);
}

// Index errors. (All combinations of p_message as String or char*.)
void _err_print_index_error(const char *p_function, const char *p_file, int p_line, int64_t p_index, int64_t p_size, const char *p_index_str, const char *p_size_str, const char *p_message, bool p_editor_notify, bool p_fatal) {
	String fstr(p_fatal ? "FATAL: " : "");
	String err(fstr + "Index " + p_index_str + " = " + itos(p_index) + " is out of bounds (" + p_size_str + " = " + itos(p_size) + ").");
	_err_print_error(p_function, p_file, p_line, err.utf8().get_data(), p_message, p_editor_notify, ERR_HANDLER_ERROR);
}

void _err_print_index_error(const char *p_function, const char *p_file, int p_line, int64_t p_index, int64_t p_size, const char *p_index_str, const char *p_size_str, const String &p_message, bool p_editor_notify, bool p_fatal) {
	_err_print_index_error(p_function, p_file, p_line, p_index, p_size, p_index_str, p_size_str, p_message.utf8().get_data(), p_editor_notify, p_fatal);
}

void _err_flush_stdout() {
	fflush(stdout);
}

// Prevent error spam by limiting the warnings to a certain frequency.
void _physics_interpolation_warning(const char *p_function, const char *p_file, int p_line, const char *p_warn_string) {
#if defined(DEBUG_ENABLED) && defined(TOOLS_ENABLED)
	const uint32_t warn_max = 2048;
	const uint32_t warn_timeout_seconds = 15;

	static uint32_t warn_count = warn_max;
	static uint32_t warn_timeout = warn_timeout_seconds;

	uint32_t time_now = UINT32_MAX;

	if (warn_count) {
		warn_count--;
	}

	if (!warn_count) {
		time_now = OS::get_ticks_msec() / 1000;
	}

	if ((warn_count == 0) && (time_now >= warn_timeout)) {
		warn_count = warn_max;
		warn_timeout = time_now + warn_timeout_seconds;
	}
#endif
}

const char *error_names[] = {
	TTRC("OK"), // OK
	TTRC("Failed"), // FAILED
	TTRC("Unavailable"), // ERR_UNAVAILABLE
	TTRC("Unconfigured"), // ERR_UNCONFIGURED
	TTRC("Unauthorized"), // ERR_UNAUTHORIZED
	TTRC("Parameter out of range"), // ERR_PARAMETER_RANGE_ERROR
	TTRC("Out of memory"), // ERR_OUT_OF_MEMORY
	TTRC("File not found"), // ERR_FILE_NOT_FOUND
	TTRC("File: Bad drive"), // ERR_FILE_BAD_DRIVE
	TTRC("File: Bad path"), // ERR_FILE_BAD_PATH
	TTRC("File: Permission denied"), // ERR_FILE_NO_PERMISSION
	TTRC("File already in use"), // ERR_FILE_ALREADY_IN_USE
	TTRC("Can't open file"), // ERR_FILE_CANT_OPEN
	TTRC("Can't write file"), // ERR_FILE_CANT_WRITE
	TTRC("Can't read file"), // ERR_FILE_CANT_READ
	TTRC("File unrecognized"), // ERR_FILE_UNRECOGNIZED
	TTRC("File corrupt"), // ERR_FILE_CORRUPT
	TTRC("Missing dependencies for file"), // ERR_FILE_MISSING_DEPENDENCIES
	TTRC("End of file"), // ERR_FILE_EOF
	TTRC("Can't open"), // ERR_CANT_OPEN
	TTRC("Can't create"), // ERR_CANT_CREATE
	TTRC("Query failed"), // ERR_QUERY_FAILED
	TTRC("Already in use"), // ERR_ALREADY_IN_USE
	TTRC("Locked"), // ERR_LOCKED
	TTRC("Timeout"), // ERR_TIMEOUT
	TTRC("Can't connect"), // ERR_CANT_CONNECT
	TTRC("Can't resolve"), // ERR_CANT_RESOLVE
	TTRC("Connection error"), // ERR_CONNECTION_ERROR
	TTRC("Can't acquire resource"), // ERR_CANT_ACQUIRE_RESOURCE
	TTRC("Can't fork"), // ERR_CANT_FORK
	TTRC("Invalid data"), // ERR_INVALID_DATA
	TTRC("Invalid parameter"), // ERR_INVALID_PARAMETER
	TTRC("Already exists"), // ERR_ALREADY_EXISTS
	TTRC("Does not exist"), // ERR_DOES_NOT_EXIST
	TTRC("Can't read database"), // ERR_DATABASE_CANT_READ
	TTRC("Can't write database"), // ERR_DATABASE_CANT_WRITE
	TTRC("Compilation failed"), // ERR_COMPILATION_FAILED
	TTRC("Method not found"), // ERR_METHOD_NOT_FOUND
	TTRC("Link failed"), // ERR_LINK_FAILED
	TTRC("Script failed"), // ERR_SCRIPT_FAILED
	TTRC("Cyclic link detected"), // ERR_CYCLIC_LINK
	TTRC("Invalid declaration"), // ERR_INVALID_DECLARATION
	TTRC("Duplicate symbol"), // ERR_DUPLICATE_SYMBOL
	TTRC("Parse error"), // ERR_PARSE_ERROR
	TTRC("Busy"), // ERR_BUSY
	TTRC("Skip"), // ERR_SKIP
	TTRC("Help"), // ERR_HELP
	TTRC("Bug"), // ERR_BUG
	TTRC("Printer on fire"), // ERR_PRINTER_ON_FIRE
};

static_assert(std_size(error_names) == ERR_MAX);

#include "core/math/vector2.h"

uint32_t hash_murmur3_one_float(float p_in, uint32_t p_seed) {
	union {
		float f;
		uint32_t i;
	} u;

	// Normalize +/- 0.0 and NaN values so they hash the same.
	if (p_in == 0.0f) {
		u.f = 0.0;
	} else if (Math::is_nan(p_in)) {
		u.f = Math::NaN;
	} else {
		u.f = p_in;
	}

	return hash_murmur3_one_32(u.i, p_seed);
}

uint32_t hash_murmur3_one_double(double p_in, uint32_t p_seed) {
	union {
		double d;
		uint64_t i;
	} u;

	// Normalize +/- 0.0 and NaN values so they hash the same.
	if (p_in == 0.0f) {
		u.d = 0.0;
	} else if (Math::is_nan(p_in)) {
		u.d = Math::NaN;
	} else {
		u.d = p_in;
	}

	return hash_murmur3_one_64(u.i, p_seed);
}

uint32_t hash_murmur3_buffer(const void *p_key, int p_length, const uint32_t p_seed) {
	// Although not required, this is a random prime number.
	const uint8_t *data = (const uint8_t *)p_key;
	const int nblocks = p_length / 4;

	uint32_t h1 = p_seed;

	const uint32_t c1 = 0xcc9e2d51;
	const uint32_t c2 = 0x1b873593;

	const uint32_t *blocks = (const uint32_t *)(data + nblocks * 4);

	for (int i = -nblocks; i; i++) {
		uint32_t k1 = blocks[i];

		k1 *= c1;
		k1 = hash_rotl32(k1, 15);
		k1 *= c2;

		h1 ^= k1;
		h1 = hash_rotl32(h1, 13);
		h1 = h1 * 5 + 0xe6546b64;
	}

	const uint8_t *tail = (const uint8_t *)(data + nblocks * 4);

	uint32_t k1 = 0;

	switch (p_length & 3) {
		case 3:
			k1 ^= tail[2] << 16;
			[[fallthrough]];
		case 2:
			k1 ^= tail[1] << 8;
			[[fallthrough]];
		case 1:
			k1 ^= tail[0];
			k1 *= c1;
			k1 = hash_rotl32(k1, 15);
			k1 *= c2;
			h1 ^= k1;
	};

	// Finalize with additional bit mixing.
	h1 ^= p_length;
	return hash_fmix32(h1);
}

uint32_t hash_djb2_one_float(double p_in, uint32_t p_prev) {
	union {
		double d;
		uint64_t i;
	} u;

	// Normalize +/- 0.0 and NaN values so they hash the same.
	if (p_in == 0.0f) {
		u.d = 0.0;
	} else if (Math::is_nan(p_in)) {
		u.d = Math::NaN;
	} else {
		u.d = p_in;
	}

	return ((p_prev << 5) + p_prev) + hash_one_uint64(u.i);
}

uint64_t hash_djb2_one_float_64(double p_in, uint64_t p_prev) {
	union {
		double d;
		uint64_t i;
	} u;

	// Normalize +/- 0.0 and NaN values so they hash the same.
	if (p_in == 0.0f) {
		u.d = 0.0;
	} else if (Math::is_nan(p_in)) {
		u.d = Math::NaN;
	} else {
		u.d = p_in;
	}

	return ((p_prev << 5) + p_prev) + u.i;
}

// Explicit instantiation.
template class AHashMap<int, int>;
template class AHashMap<String, int>;
template class AHashMap<String, String>;

#include "servers/display/display_server.h"

namespace InterpolatedPropertyFuncs {

float lerp(float p_a, float p_b, float p_fraction) {
	return Math::lerp(p_a, p_b, p_fraction);
}

double lerp(double p_a, double p_b, float p_fraction) {
	return Math::lerp(p_a, p_b, (double)p_fraction);
}

Vector2 lerp(const Vector2 &p_a, const Vector2 &p_b, float p_fraction) {
	return p_a.lerp(p_b, p_fraction);
}

} //namespace InterpolatedPropertyFuncs

// --- input.compat.inc ---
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

#ifndef DISABLE_DEPRECATED

void Input::_vibrate_handheld_bind_compat_91143(int p_duration_ms)
{
	vibrate_handheld(p_duration_ms, -1.0);
}

void Input::_bind_compatibility_methods() {}

#endif // DISABLE_DEPRECATED

#ifdef DEV_ENABLED
#include "core/os/mutex.h"
#endif

#include <thirdparty/gamepadmotionhelpers/GamepadMotion.hpp>

#define STANDARD_GRAVITY 9.80665f

static const char* _joy_buttons[(size_t)JoyButton::SDL_MAX] = {
	"a",
	"b",
	"x",
	"y",
	"back",
	"guide",
	"start",
	"leftstick",
	"rightstick",
	"leftshoulder",
	"rightshoulder",
	"dpup",
	"dpdown",
	"dpleft",
	"dpright",
	"misc1",
	"paddle1",
	"paddle2",
	"paddle3",
	"paddle4",
	"touchpad",
	"misc2",
	"misc3",
	"misc4",
	"misc5",
	"misc6",
};

static const char* _joy_axes[(size_t)JoyAxis::SDL_MAX] = {
	"leftx",
	"lefty",
	"rightx",
	"righty",
	"lefttrigger",
	"righttrigger",
};

void (*Input::set_mouse_mode_func)(Input::MouseMode) = nullptr;
Input::MouseMode (*Input::get_mouse_mode_func)() = nullptr;
void (*Input::set_mouse_mode_override_func)(Input::MouseMode) = nullptr;
Input::MouseMode (*Input::get_mouse_mode_override_func)() = nullptr;
void (*Input::set_mouse_mode_override_enabled_func)(bool) = nullptr;
bool (*Input::is_mouse_mode_override_enabled_func)() = nullptr;
void (*Input::warp_mouse_func)(const Vector2& p_position) = nullptr;
Input::CursorShape (*Input::get_current_cursor_shape_func)() = nullptr;
void (*Input::set_custom_mouse_cursor_func)(
	const Ref<Resource>&, Input::CursorShape, const Vector2&) = nullptr;

void Input::set_mouse_mode(MouseMode p_mode)
{
	ERR_FAIL_INDEX(p_mode, MouseMode::MOUSE_MODE_MAX);
	if (set_mouse_mode_func) {
		set_mouse_mode_func(p_mode);
	}
}

Input::MouseMode Input::get_mouse_mode()
{
	return get_mouse_mode_func ? get_mouse_mode_func() : MouseMode::MOUSE_MODE_VISIBLE;
}

void Input::set_mouse_mode_override(MouseMode p_mode)
{
	ERR_FAIL_INDEX(p_mode, MouseMode::MOUSE_MODE_MAX);
	if (set_mouse_mode_override_func) {
		set_mouse_mode_override_func(p_mode);
	}
}

Input::MouseMode Input::get_mouse_mode_override()
{
	return get_mouse_mode_override_func ? get_mouse_mode_override_func()
										: MouseMode::MOUSE_MODE_VISIBLE;
}

void Input::set_mouse_mode_override_enabled(bool p_override_enabled)
{
	if (set_mouse_mode_override_enabled_func) {
		set_mouse_mode_override_enabled_func(p_override_enabled);
	}
}

bool Input::is_mouse_mode_override_enabled()
{
	return is_mouse_mode_override_enabled_func ? is_mouse_mode_override_enabled_func() : false;
}

void Input::velocity_track_update(VelocityTrack& r_track, const Vector2& p_delta_p, const Vector2& p_screen_delta_p)
{
	uint64_t tick = OS::get_ticks_usec();
	uint32_t tdiff = tick - std::get<0>(r_track);
	float delta_t = tdiff / 1000000.0;
	std::get<0>(r_track) = tick;

	if (delta_t > std::get<7>(r_track)) {
		std::get<1>(r_track) = Vector2();
		std::get<2>(r_track) = Vector2();
		std::get<3>(r_track) = p_delta_p;
		std::get<4>(r_track) = p_screen_delta_p;
		std::get<5>(r_track) = 0;
		return;
	}

	std::get<3>(r_track) += p_delta_p;
	std::get<4>(r_track) += p_screen_delta_p;
	std::get<5>(r_track) += delta_t;

	if (std::get<5>(r_track) < std::get<6>(r_track)) {
		return;
	}

	std::get<1>(r_track) = std::get<3>(r_track) / std::get<5>(r_track);
	std::get<2>(r_track) = std::get<4>(r_track) / std::get<5>(r_track);
	std::get<3>(r_track) = Vector2();
	std::get<4>(r_track) = Vector2();
	std::get<5>(r_track) = 0;
}

void Input::velocity_track_reset(VelocityTrack& r_track)
{
	std::get<0>(r_track) = OS::get_ticks_usec();
	std::get<1>(r_track) = Vector2();
	std::get<2>(r_track) = Vector2();
	std::get<3>(r_track) = Vector2();
	std::get<4>(r_track) = Vector2();
	std::get<5>(r_track) = 0;
}

Input::VelocityTrack Input::make_velocity_track()
{
	VelocityTrack vt{};
	std::get<6>(vt) = 0.1f;
	std::get<7>(vt) = 3.0f;
	velocity_track_reset(vt);
	return vt;
}

bool Input::is_anything_pressed()
{
	if (!data) {
		return false;
	}
	_THREAD_SAFE_METHOD_

	if (data->disable_input) {
		return false;
	}

	if (!data->keys_pressed.is_empty() || !data->joy_buttons_pressed.is_empty()) {
		return true;
	}

	for (const KeyValue<String, Input::ActionState>& E : data->action_states) {
		if (std::get<8>(E.value)) {
			return true;
		}
	}

	return false;
}

bool Input::is_any_key_pressed()
{
	if (!data) {
		return false;
	}
	_THREAD_SAFE_METHOD_

	if (data->disable_input) {
		return false;
	}

	return !data->keys_pressed.is_empty();
}

bool Input::is_key_pressed(Key p_keycode)
{
	if (!data) {
		return false;
	}
	_THREAD_SAFE_METHOD_

	if (data->disable_input) {
		return false;
	}

	return data->keys_pressed.has(p_keycode);
}

bool Input::is_physical_key_pressed(Key p_keycode)
{
	if (!data) {
		return false;
	}
	_THREAD_SAFE_METHOD_

	if (data->disable_input) {
		return false;
	}

	return data->physical_keys_pressed.has(p_keycode);
}

bool Input::is_key_label_pressed(Key p_keycode)
{
	if (!data) {
		return false;
	}
	_THREAD_SAFE_METHOD_

	if (data->disable_input) {
		return false;
	}

	return data->key_label_pressed.has(p_keycode);
}

bool Input::is_mouse_button_pressed(MouseButton p_button)
{
	if (!data) {
		return false;
	}
	_THREAD_SAFE_METHOD_
	if (data->disable_input) {
		return false;
	}

	return (data->mouse_button_mask & (uint32_t)mouse_button_to_mask(p_button)) != 0;
}

bool Input::_should_ignore_joypad_events()
{
	return data->ignore_joypad_on_unfocused_application && !data->application_focused && !data->embedder_focused;
}

static JoyAxis _combine_device(JoyAxis p_value, int p_device)
{
	return JoyAxis((int)p_value | (p_device << 20));
}

static JoyButton _combine_device(JoyButton p_value, int p_device)
{
	return JoyButton((int)p_value | (p_device << 20));
}

bool Input::is_joy_button_pressed(int p_device, JoyButton p_button)
{
	if (!data) {
		return false;
	}
	_THREAD_SAFE_METHOD_

	if (data->disable_input) {
		return false;
	}

	return data->joy_buttons_pressed.has(_combine_device(p_button, p_device));
}

bool Input::is_action_pressed(const String& p_action, bool p_exact)
{
	if (!data) {
		return false;
	}
	ERR_FAIL_COND_V_MSG(!InputMap::has_action(p_action), false, InputMap::suggest_actions(p_action));

	if (data->disable_input) {
		return false;
	}

	HashMap<String, ActionState>::ConstIterator E = data->action_states.find(p_action);
	if (!E) {
		return false;
	}

	return std::get<8>(E->value) && (p_exact ? std::get<4>(E->value) : true);
}

bool Input::is_action_just_pressed(const String& p_action, bool p_exact)
{
	if (!data) {
		return false;
	}
	ERR_FAIL_COND_V_MSG(!InputMap::has_action(p_action), false, InputMap::suggest_actions(p_action));

	if (data->disable_input) {
		return false;
	}

	HashMap<String, ActionState>::ConstIterator E = data->action_states.find(p_action);
	if (!E) {
		return false;
	}

	if (p_exact && std::get<4>(E->value) == false) {
		return false;
	}

	// Backward compatibility for legacy behavior, only return true if currently pressed.
	bool pressed_requirement = data->legacy_just_pressed_behavior ? std::get<8>(E->value) : true;

	if (Engine::is_in_physics_frame()) {
		return pressed_requirement &&
			   std::get<0>(E->value) == Engine::get_physics_frames();
	}
	else {
		return pressed_requirement &&
			   std::get<1>(E->value) == Engine::get_process_frames();
	}
}

bool Input::is_action_just_pressed_by_event(
	const String& p_action, const InputEvent& p_event, bool p_exact)
{
	if (!data) {
		return false;
	}
	ERR_FAIL_COND_V_MSG(!InputMap::has_action(p_action), false, InputMap::suggest_actions(p_action));
	if (data->disable_input) {
		return false;
	}

	HashMap<String, ActionState>::ConstIterator E = data->action_states.find(p_action);
	if (!E) {
		return false;
	}

	if (p_exact && std::get<4>(E->value) == false) {
		return false;
	}

	// Backward compatibility for legacy behavior, only return true if currently pressed.
	bool pressed_requirement = data->legacy_just_pressed_behavior ? std::get<8>(E->value) : true;

	if (Engine::is_in_physics_frame()) {
		return pressed_requirement &&
			   std::get<0>(E->value) == Engine::get_physics_frames();
	}
	else {
		return pressed_requirement &&
			   std::get<1>(E->value) == Engine::get_process_frames();
	}
}

bool Input::is_action_just_released(const String& p_action, bool p_exact)
{
	if (!data) {
		return false;
	}
	ERR_FAIL_COND_V_MSG(!InputMap::has_action(p_action), false, InputMap::suggest_actions(p_action));

	if (data->disable_input) {
		return false;
	}

	HashMap<String, ActionState>::ConstIterator E = data->action_states.find(p_action);
	if (!E) {
		return false;
	}

	if (p_exact && std::get<4>(E->value) == false) {
		return false;
	}

	// Backward compatibility for legacy behavior, only return true if currently released.
	bool released_requirement = data->legacy_just_pressed_behavior ? !std::get<8>(E->value) : true;

	if (Engine::is_in_physics_frame()) {
		return released_requirement &&
			   std::get<2>(E->value) == Engine::get_physics_frames();
	}
	else {
		return released_requirement &&
			   std::get<3>(E->value) == Engine::get_process_frames();
	}
}

bool Input::is_action_just_released_by_event(
	const String& p_action, const InputEvent& p_event, bool p_exact)
{
	if (!data) {
		return false;
	}
	ERR_FAIL_COND_V_MSG(!InputMap::has_action(p_action), false, InputMap::suggest_actions(p_action));
	if (data->disable_input) {
		return false;
	}

	HashMap<String, ActionState>::ConstIterator E = data->action_states.find(p_action);
	if (!E) {
		return false;
	}

	if (p_exact && std::get<4>(E->value) == false) {
		return false;
	}

	// Backward compatibility for legacy behavior, only return true if currently released.
	bool released_requirement = data->legacy_just_pressed_behavior ? !std::get<8>(E->value) : true;

	if (Engine::is_in_physics_frame()) {
		return released_requirement &&
			   std::get<2>(E->value) == Engine::get_physics_frames();
	}
	else {
		return released_requirement &&
			   std::get<3>(E->value) == Engine::get_process_frames();
	}
}

float Input::get_action_strength(const String& p_action, bool p_exact)
{
	if (!data) {
		return 0.0f;
	}
	ERR_FAIL_COND_V_MSG(!InputMap::has_action(p_action), 0.0, InputMap::suggest_actions(p_action));

	if (data->disable_input) {
		return 0.0f;
	}

	HashMap<String, ActionState>::ConstIterator E = data->action_states.find(p_action);
	if (!E) {
		return 0.0f;
	}

	if (p_exact && std::get<4>(E->value) == false) {
		return 0.0f;
	}

	return std::get<9>(E->value);
}

float Input::get_action_raw_strength(const String& p_action, bool p_exact)
{
	if (!data) {
		return 0.0f;
	}
	ERR_FAIL_COND_V_MSG(!InputMap::has_action(p_action), 0.0, InputMap::suggest_actions(p_action));

	if (data->disable_input) {
		return 0.0f;
	}

	HashMap<String, ActionState>::ConstIterator E = data->action_states.find(p_action);
	if (!E) {
		return 0.0f;
	}

	if (p_exact && std::get<4>(E->value) == false) {
		return 0.0f;
	}

	return std::get<10>(E->value);
}

float Input::get_axis(
	const String& p_negative_action, const String& p_positive_action)
{
	return get_action_strength(p_positive_action) - get_action_strength(p_negative_action);
}

Vector2 Input::get_vector(const String& p_negative_x, const String& p_positive_x,
	const String& p_negative_y, const String& p_positive_y, float p_deadzone)
{
	Vector2 vector =
		Vector2(get_action_raw_strength(p_positive_x) - get_action_raw_strength(p_negative_x),
			get_action_raw_strength(p_positive_y) - get_action_raw_strength(p_negative_y));

	if (p_deadzone < 0.0f) {
		// If the deadzone isn't specified, get it from the average of the actions.
		p_deadzone = 0.25 * (InputMap::action_get_deadzone(p_positive_x) +
								InputMap::action_get_deadzone(p_negative_x) +
								InputMap::action_get_deadzone(p_positive_y) +
								InputMap::action_get_deadzone(p_negative_y));
	}

	// Circular length limiting and deadzone.
	float length = vector.length();
	if (length <= p_deadzone) {
		return Vector2();
	}
	else if (length > 1.0f) {
		return vector / length;
	}
	else {
		// Inverse lerp length to map (p_deadzone, 1) to (0, 1).
		return vector * (Math::inverse_lerp(p_deadzone, 1.0f, length) / length);
	}
}

float Input::get_joy_axis(int p_device, JoyAxis p_axis)
{
	if (!data) {
		return 0.0f;
	}
	_THREAD_SAFE_METHOD_

	if (data->disable_input) {
		return 0;
	}

	JoyAxis c = _combine_device(p_axis, p_device);
	if (data->_joy_axis.has(c)) {
		return data->_joy_axis[c];
	}
	else {
		return 0;
	}
}

String Input::get_joy_name(int p_idx)
{
	if (!data) {
		return String();
	}
	_THREAD_SAFE_METHOD_
	return data->joy_names.has(p_idx) ? std::get<0>(data->joy_names[p_idx]) : String();
}

Vector2 Input::get_joy_vibration_strength(int p_device)
{
	if (!data) {
		return Vector2();
	}
	if (data->joy_vibration.has(p_device)) {
		return Vector2(
			data->joy_vibration[p_device].first.first, data->joy_vibration[p_device].first.second);
	}
	else {
		return Vector2(0, 0);
	}
}

uint64_t Input::get_joy_vibration_timestamp(int p_device)
{
	if (!data) {
		return 0;
	}
	if (data->joy_vibration.has(p_device)) {
		return data->joy_vibration[p_device].second.second;
	}
	else {
		return 0;
	}
}

float Input::get_joy_vibration_duration(int p_device)
{
	if (!data) {
		return 0.0f;
	}
	if (data->joy_vibration.has(p_device)) {
		return data->joy_vibration[p_device].second.first;
	}
	else {
		return 0.f;
	}
}

float Input::get_joy_vibration_remaining_duration(int p_device)
{
	if (!data) {
		return 0.0f;
	}
	_THREAD_SAFE_METHOD_
	const Joypad* joypad = data->joy_names.getptr(p_device);
	if (joypad == nullptr || !std::get<10>(*joypad)) {
		return 0.f;
	}
	const VibrationInfo* vibration = data->joy_vibration.getptr(p_device);
	if (vibration == nullptr ||
		(vibration->first.first == 0.f && vibration->first.second == 0.f) ||
		vibration->second.first < 0.f) {
		return 0.f;
	}
	float vibration_duration = vibration->second.first;
	if (vibration_duration > 0xFFFF / 1000.f || vibration_duration == 0.f) {
		vibration_duration = 0xFFFF / 1000.f; // SDL_MAX_RUMBLE_DURATION_MS / 1000.f
	}
	return MAX(
		vibration_duration - (OS::get_ticks_usec() - vibration->second.second) / 1e6,
		0.f);
}

bool Input::is_joy_vibrating(int p_device)
{
	return get_joy_vibration_remaining_duration(p_device) > 0.0f;
}

bool Input::has_joy_vibration(int p_device)
{
	if (!data) {
		return false;
	}
	_THREAD_SAFE_METHOD_
	const Joypad* joypad = data->joy_names.getptr(p_device);
	return joypad != nullptr && std::get<10>(*joypad);
}

static String _hex_str(uint8_t p_byte)
{
	static const char* dict = "0123456789abcdef";
	char ret[3];
	ret[2] = 0;

	ret[0] = dict[p_byte >> 4];
	ret[1] = dict[p_byte & 0xf];

	return ret;
}

Vector3 Input::get_gravity()
{
	if (!data) {
		return Vector3();
	}
	_THREAD_SAFE_METHOD_

#if defined(DEBUG_ENABLED) && defined(ANDROID_ENABLED)
	if (!data->gravity_enabled) {
		WARN_PRINT_ONCE(
			"`input_devices/sensors/enable_gravity` is not enabled in project settings.");
	}
#endif

	return data->gravity;
}

Vector3 Input::get_accelerometer()
{
	if (!data) {
		return Vector3();
	}
	_THREAD_SAFE_METHOD_

#if defined(DEBUG_ENABLED) && defined(ANDROID_ENABLED)
	if (!data->accelerometer_enabled) {
		WARN_PRINT_ONCE(
			"`input_devices/sensors/enable_accelerometer` is not enabled in project settings.");
	}
#endif

	return data->accelerometer;
}

Vector3 Input::get_magnetometer()
{
	if (!data) {
		return Vector3();
	}
	_THREAD_SAFE_METHOD_

#if defined(DEBUG_ENABLED) && defined(ANDROID_ENABLED)
	if (!data->magnetometer_enabled) {
		WARN_PRINT_ONCE(
			"`input_devices/sensors/enable_magnetometer` is not enabled in project settings.");
	}
#endif

	return data->magnetometer;
}

Vector3 Input::get_gyroscope()
{
	if (!data) {
		return Vector3();
	}
	_THREAD_SAFE_METHOD_

#if defined(DEBUG_ENABLED) && defined(ANDROID_ENABLED)
	if (!data->gyroscope_enabled) {
		WARN_PRINT_ONCE(
			"`input_devices/sensors/enable_gyroscope` is not enabled in project settings.");
	}
#endif

	return data->gyroscope;
}

Vector2 Input::get_joy_touchpad_finger_position(int p_device, int p_finger, int p_touchpad)
{
	if (!data) {
		return Vector2();
	}
	_THREAD_SAFE_METHOD_
	const TouchpadInfo* touch = data->joy_touch.getptr(p_device);
	if (touch == nullptr) {
		return Vector2(-1, -1);
	}

	uint16_t index = p_finger | (p_touchpad << 8);
	const TouchpadFingerInfo* finger_info = touch->second.getptr(index);
	if (finger_info == nullptr) {
		return Vector2(-1, -1);
	}

	return finger_info->first;
}

float Input::get_joy_touchpad_finger_pressure(int p_device, int p_finger, int p_touchpad)
{
	if (!data) {
		return 0.0f;
	}
	_THREAD_SAFE_METHOD_
	const TouchpadInfo* touch = data->joy_touch.getptr(p_device);
	if (touch == nullptr) {
		return -1.0f;
	}

	uint16_t index = p_finger | (p_touchpad << 8);
	const TouchpadFingerInfo* finger_info = touch->second.getptr(index);
	if (finger_info == nullptr) {
		return -1.0f;
	}

	return finger_info->second;
}

Vector<uint32_t> Input::get_joy_touchpad_fingers(int p_device, int p_touchpad)
{
	if (!data) {
		return Vector<uint32_t>();
	}
	_THREAD_SAFE_METHOD_
	const TouchpadInfo* touch = data->joy_touch.getptr(p_device);
	if (touch == nullptr) {
		return Vector<uint32_t>();
	}

	Vector<uint32_t> result;
	for (const KeyValue<uint16_t, TouchpadFingerInfo>& index : touch->second) {
		int touchpad = index.key >> 8;
		if (touchpad == p_touchpad) {
			result.append(index.key & 0xFF);
		}
	}
	return result;
}

int Input::get_joy_num_touchpads(int p_device)
{
	if (!data) {
		return 0;
	}
	_THREAD_SAFE_METHOD_
	const TouchpadInfo* touch = data->joy_touch.getptr(p_device);
	if (touch == nullptr) {
		return 0;
	}
	return touch->first;
}

void Input::_parse_input_event_impl(const InputEvent& p_event, bool p_is_emulated)
{
	// This function does the final delivery of the input event to user land.
	// Regardless where the event came from originally, this has to happen on the main thread.
	DEV_ASSERT(Thread::get_caller_id() == Thread::get_main_id());

	InputEvent dispatched_event = p_event;

	switch (dispatched_event.type) {
	case InputEventType::KEY: {
		if (!dispatched_event.key.echo) {
			if (dispatched_event.key.keycode != Key::NONE) {
				if (dispatched_event.is_pressed()) {
					data->keys_pressed.insert(dispatched_event.key.keycode);
				}
				else {
					data->keys_pressed.erase(dispatched_event.key.keycode);
				}
			}
			if (dispatched_event.key.physical_keycode != Key::NONE) {
				if (dispatched_event.is_pressed()) {
					data->physical_keys_pressed.insert(dispatched_event.key.physical_keycode);
				}
				else {
					data->physical_keys_pressed.erase(dispatched_event.key.physical_keycode);
				}
			}
			if (dispatched_event.key.key_label != Key::NONE) {
				if (dispatched_event.is_pressed()) {
					data->key_label_pressed.insert(dispatched_event.key.key_label);
				}
				else {
					data->key_label_pressed.erase(dispatched_event.key.key_label);
				}
			}
		}
	} break;

	case InputEventType::MOUSE_BUTTON: {
		if (dispatched_event.is_pressed()) {
			data->mouse_button_mask |=
				(uint32_t)mouse_button_to_mask(dispatched_event.mouse_button.button_index);
		}
		else {
			data->mouse_button_mask &=
				~(uint32_t)mouse_button_to_mask(dispatched_event.mouse_button.button_index);
		}

		Point2 pos = dispatched_event.mouse_button.global_position;
		if (data->mouse_pos != pos) {
			set_mouse_position(pos);
		}

		if (data->event_dispatch_function && data->emulate_touch_from_mouse && !p_is_emulated &&
			dispatched_event.mouse_button.button_index == MouseButton::LEFT) {
			InputEvent touch_event = InputEvent::make_screen_touch();
			touch_event.pressed = dispatched_event.is_pressed();
			touch_event.canceled = dispatched_event.is_canceled();
			touch_event.touch.first.second = dispatched_event.mouse_button.position;
			touch_event.touch.second = dispatched_event.mouse_button.double_click;
			touch_event.window_id = dispatched_event.window_id;
			touch_event.device = InputEvent::DEVICE_ID_EMULATION;
			_THREAD_SAFE_UNLOCK_
			data->event_dispatch_function(touch_event);
			_THREAD_SAFE_LOCK_
		}
	} break;

	case InputEventType::MOUSE_MOTION: {
		Point2 position = dispatched_event.mouse_motion.global_position;
		if (data->mouse_pos != position) {
			set_mouse_position(position);
		}
		Vector2 relative = dispatched_event.mouse_motion.relative;
		Vector2 screen_relative = dispatched_event.mouse_motion.screen_relative;
		velocity_track_update(data->mouse_velocity_track, relative, screen_relative);

		if (data->event_dispatch_function && data->emulate_touch_from_mouse && !p_is_emulated &&
			(dispatched_event.mouse_motion.button_mask & (uint32_t)MouseButtonMask::LEFT) != 0) {
			InputEvent drag_event = InputEvent::make_screen_drag();
			drag_event.screen_drag.first.first.second = position;
			drag_event.screen_drag.first.second.first = relative;
			drag_event.screen_drag.first.second.second = screen_relative;
			drag_event.screen_drag.second.second.first = dispatched_event.mouse_motion.tilt;
			drag_event.screen_drag.second.second.second.second = dispatched_event.mouse_motion.pen_inverted;
			drag_event.screen_drag.second.second.second.first = dispatched_event.mouse_motion.pressure;
			drag_event.screen_drag.second.first.first = get_last_mouse_velocity();
			drag_event.screen_drag.second.first.second = get_last_mouse_screen_velocity();
			drag_event.device = InputEvent::DEVICE_ID_EMULATION;

			_THREAD_SAFE_UNLOCK_
			data->event_dispatch_function(drag_event);
			_THREAD_SAFE_LOCK_
		}
	} break;

	case InputEventType::SCREEN_TOUCH: {
		if (dispatched_event.is_pressed()) {
			if (!data->touch_velocity_track.has(dispatched_event.touch.first.first)) {
				data->touch_velocity_track.insert(dispatched_event.touch.first.first, make_velocity_track());
			}
			VelocityTrack& track = data->touch_velocity_track[dispatched_event.touch.first.first];
			velocity_track_reset(track);
		}
		else {
			data->touch_velocity_track.erase(dispatched_event.touch.first.first);
		}

		if (data->emulate_mouse_from_touch) {
			bool translate = false;
			if (dispatched_event.is_pressed()) {
				if (data->mouse_from_touch_index == -1) {
					translate = true;
					data->mouse_from_touch_index = dispatched_event.touch.first.first;
				}
			}
			else if (dispatched_event.touch.first.first == data->mouse_from_touch_index) {
				translate = true;
				data->mouse_from_touch_index = -1;
			}

			if (translate) {
				InputEvent button_event = InputEvent::make_mouse_button();
				button_event.device = InputEvent::DEVICE_ID_EMULATION;
				button_event.mouse_button.position = dispatched_event.touch.first.second;
				button_event.mouse_button.global_position = dispatched_event.touch.first.second;
				button_event.pressed = dispatched_event.is_pressed();
				button_event.canceled = dispatched_event.is_canceled();
				button_event.mouse_button.button_index = MouseButton::LEFT;
				button_event.mouse_button.double_click = dispatched_event.touch.second;
				button_event.window_id = dispatched_event.window_id;

				uint32_t ev_bm = data->mouse_button_mask;
				if (dispatched_event.is_pressed()) {
					ev_bm |= (uint32_t)MouseButtonMask::LEFT;
				}
				else {
					ev_bm &= ~(uint32_t)MouseButtonMask::LEFT;
				}
				button_event.mouse_button.button_mask = ev_bm;

				_parse_input_event_impl(button_event, true);
			}
		}
	} break;

	case InputEventType::SCREEN_DRAG: {
		if (!data->touch_velocity_track.has(dispatched_event.screen_drag.first.first.first)) {
			data->touch_velocity_track.insert(dispatched_event.screen_drag.first.first.first, make_velocity_track());
		}
		VelocityTrack& track = data->touch_velocity_track[dispatched_event.screen_drag.first.first.first];
		velocity_track_update(track,
			dispatched_event.screen_drag.first.second.first, dispatched_event.screen_drag.first.second.second);
		dispatched_event.screen_drag.second.first.first = std::get<1>(track);
		dispatched_event.screen_drag.second.first.second = std::get<2>(track);

		if (data->emulate_mouse_from_touch &&
			dispatched_event.screen_drag.first.first.first == data->mouse_from_touch_index) {
			InputEvent motion_event = InputEvent::make_mouse_motion();
			motion_event.device = InputEvent::DEVICE_ID_EMULATION;
			motion_event.mouse_motion.tilt = dispatched_event.screen_drag.second.second.first;
			motion_event.mouse_motion.pen_inverted = dispatched_event.screen_drag.second.second.second.second;
			motion_event.mouse_motion.pressure = dispatched_event.screen_drag.second.second.second.first;
			motion_event.mouse_motion.position = dispatched_event.screen_drag.first.first.second;
			motion_event.mouse_motion.global_position = dispatched_event.screen_drag.first.first.second;
			motion_event.mouse_motion.relative = dispatched_event.screen_drag.first.second.first;
			motion_event.mouse_motion.screen_relative =
				dispatched_event.screen_drag.first.second.second;
			motion_event.mouse_motion.velocity = dispatched_event.screen_drag.second.first.first;
			motion_event.mouse_motion.screen_velocity =
				dispatched_event.screen_drag.second.first.second;
			motion_event.mouse_motion.button_mask = data->mouse_button_mask;
			motion_event.window_id = dispatched_event.window_id;

			_parse_input_event_impl(motion_event, true);
		}
	} break;

	case InputEventType::JOY_BUTTON: {
		JoyButton c =
			_combine_device(dispatched_event.joy_button.first, dispatched_event.device);
		if (dispatched_event.is_pressed()) {
			data->joy_buttons_pressed.insert(c);
		}
		else {
			data->joy_buttons_pressed.erase(c);
		}
	} break;

	case InputEventType::JOY_MOTION: {
		set_joy_axis(dispatched_event.device, dispatched_event.joy_motion.first,
			dispatched_event.joy_motion.second);
	} break;

	case InputEventType::MAGNIFY_GESTURE:
	case InputEventType::PAN_GESTURE: {
		if (data->event_dispatch_function) {
			_THREAD_SAFE_UNLOCK_
			data->event_dispatch_function(dispatched_event);
			_THREAD_SAFE_LOCK_
		}
	} break;

	default:
		break;
	}

	for (const KeyValue<String, InputMap::Action>& E : InputMap::get_action_map()) {
		const int event_index = InputMap::event_get_index(dispatched_event, E.key);
		if (event_index == -1) {
			continue;
		}
		ERR_FAIL_COND_MSG(event_index >= (int)MAX_EVENT,
			vformat("Input singleton does not support more than %d events assigned to an action.",
				MAX_EVENT));

		int device_id = dispatched_event.device;
		bool is_pressed = dispatched_event.is_action_pressed(E.key, true);
		if (!data->action_states.has(E.key)) { data->action_states.insert(E.key, make_action_state()); }
		ActionState& action_state = data->action_states[E.key];

		// Update the action's per-device state.
		ActionDeviceState& device_state = std::get<7>(action_state)[device_id];
		std::get<0>(device_state)[event_index] = is_pressed;
		std::get<1>(device_state)[event_index] = dispatched_event.get_action_strength(E.key);
		std::get<2>(device_state)[event_index] = dispatched_event.get_action_raw_strength(E.key);
		std::get<3>(device_state)[event_index] = dispatched_event.type;

		// Update the action's global state and cache.
		if (!is_pressed) {
			std::get<5>(action_state) =
				false; // Always release the event from action_press() method.
			std::get<6>(action_state) = 0.0;
		}
		std::get<4>(action_state) = InputMap::event_is_action(dispatched_event, E.key, true);

		bool was_pressed = std::get<8>(action_state);
		_update_action_cache(E.key, action_state);
		// As input may come in part way through a physics tick, the earliest we can react to it is
		// the next physics tick.
		if (std::get<8>(action_state) && !was_pressed) {
			std::get<0>(action_state) = Engine::get_physics_frames() + 1;
			std::get<1>(action_state) = Engine::get_process_frames();
		}
		if (!std::get<8>(action_state) && was_pressed) {
			std::get<2>(action_state) = Engine::get_physics_frames() + 1;
			std::get<3>(action_state) = Engine::get_process_frames();
		}
	}

	if (data->event_dispatch_function) {
		_THREAD_SAFE_UNLOCK_
		data->event_dispatch_function(dispatched_event);
		_THREAD_SAFE_LOCK_
	}
}

void Input::set_joy_axis(int p_device, JoyAxis p_axis, float p_value)
{
	if (!data) {
		return;
	}
	_THREAD_SAFE_METHOD_
	JoyAxis c = _combine_device(p_axis, p_device);
	data->_joy_axis[c] = p_value;
}

void Input::set_joy_features(int p_device, void* p_features)
{
	if (!data) {
		return;
	}
	Joypad* joypad = data->joy_names.getptr(p_device);
	if (!joypad) {
		return;
	}
	std::get<11>(*joypad) = p_features;
	_update_joypad_features(p_device);
}

void Input::set_joy_light(int p_device, const Color& p_color)
{
	if (!data) {
		return;
	}
	_THREAD_SAFE_METHOD_

	if (_should_ignore_joypad_events()) {
		return;
	}

	Joypad* joypad = data->joy_names.getptr(p_device);
	if (!joypad || !std::get<9>(*joypad) || std::get<11>(*joypad) == nullptr) {
		return;
	}
#ifdef SDL_ENABLED
	Color linear = p_color.srgb_to_linear();
	JoypadSDL::joypad_set_light(*static_cast<JoypadSDL::Joypad*>(std::get<11>(*joypad)), linear);
#endif
}

bool Input::has_joy_light(int p_device)
{
	if (!data) {
		return false;
	}
	const Joypad* joypad = data->joy_names.getptr(p_device);
	return joypad && std::get<9>(*joypad);
}

Vector3 Input::get_joy_accelerometer(int p_device)
{
	if (!data) {
		return Vector3();
	}
	_THREAD_SAFE_METHOD_

	if (_should_ignore_joypad_events()) {
		return Vector3();
	}

	const MotionInfo* motion = data->joy_motion.getptr(p_device);
	if (motion == nullptr) {
		return Vector3();
	}

	float joy_acceleration_data[3];
	std::get<5>(*motion)->GetProcessedAcceleration(
		joy_acceleration_data[0], joy_acceleration_data[1], joy_acceleration_data[2]);
	Vector3 joy_acceleration(
		joy_acceleration_data[0], joy_acceleration_data[1], joy_acceleration_data[2]);

	float joy_gravity_data[3];
	std::get<5>(*motion)->GetGravity(
		joy_gravity_data[0], joy_gravity_data[1], joy_gravity_data[2]);
	Vector3 joy_gravity(joy_gravity_data[0], joy_gravity_data[1], joy_gravity_data[2]);

	return (-joy_acceleration + joy_gravity) * STANDARD_GRAVITY;
}

Vector3 Input::get_joy_gravity(int p_device)
{
	if (!data) {
		return Vector3();
	}
	_THREAD_SAFE_METHOD_

	if (_should_ignore_joypad_events()) {
		return Vector3();
	}

	const MotionInfo* motion = data->joy_motion.getptr(p_device);
	if (motion == nullptr) {
		return Vector3();
	}

	float joy_gravity_data[3];
	std::get<5>(*motion)->GetGravity(
		joy_gravity_data[0], joy_gravity_data[1], joy_gravity_data[2]);
	Vector3 joy_gravity(joy_gravity_data[0], joy_gravity_data[1], joy_gravity_data[2]);

	return joy_gravity.normalized() * STANDARD_GRAVITY;
}

Vector3 Input::get_joy_gyroscope(int p_device)
{
	if (!data) {
		return Vector3();
	}
	_THREAD_SAFE_METHOD_

	if (_should_ignore_joypad_events()) {
		return Vector3();
	}

	const MotionInfo* motion = data->joy_motion.getptr(p_device);
	if (motion == nullptr) {
		return Vector3();
	}

	float joy_gyro_data[3];
	std::get<5>(*motion)->GetCalibratedGyro(joy_gyro_data[0], joy_gyro_data[1], joy_gyro_data[2]);
	Vector3 joy_gyro(joy_gyro_data[0], joy_gyro_data[1], joy_gyro_data[2]);

	return joy_gyro * M_PI / 180.0;
}

void Input::set_joy_motion_sensors_enabled(int p_device, bool p_enable)
{
	if (!data) {
		return;
	}
	_THREAD_SAFE_METHOD_
	Joypad* joypad = data->joy_names.getptr(p_device);
	if (joypad == nullptr || std::get<11>(*joypad) == nullptr) {
		return;
	}
	MotionInfo* motion = data->joy_motion.getptr(p_device);
	if (motion == nullptr) {
		return;
	}
#ifdef SDL_ENABLED
	JoypadSDL::joypad_set_motion_sensors_enabled(*static_cast<JoypadSDL::Joypad*>(std::get<11>(*joypad)), p_enable);
#endif
	std::get<0>(*motion) = p_enable;
}

bool Input::is_joy_motion_sensors_enabled(int p_device)
{
	if (!data) {
		return false;
	}
	_THREAD_SAFE_METHOD_
	const MotionInfo* motion = data->joy_motion.getptr(p_device);
	return motion != nullptr && std::get<0>(*motion);
}

bool Input::has_joy_motion_sensors(int p_device)
{
	if (!data) {
		return false;
	}
	_THREAD_SAFE_METHOD_
	return data->joy_motion.has(p_device);
}

float Input::get_joy_motion_sensors_rate(int p_device)
{
	if (!data) {
		return 0.0f;
	}
	_THREAD_SAFE_METHOD_
	const MotionInfo* motion = data->joy_motion.getptr(p_device);
	if (motion == nullptr) {
		return 0.0f;
	}
	return std::get<3>(*motion);
}

void Input::start_joy_motion_sensors_calibration(int p_device)
{
	if (!data) {
		return;
	}
	_THREAD_SAFE_METHOD_
	MotionInfo* motion = data->joy_motion.getptr(p_device);
	if (motion == nullptr) {
		return;
	}

	ERR_FAIL_COND_MSG(!std::get<0>(*motion), "Motion sensors are not enabled on the joypad.");
	ERR_FAIL_COND_MSG(std::get<1>(*motion), "Calibration already in progress.");

	std::get<5>(*motion)->ResetContinuousCalibration();
	std::get<5>(*motion)->StartContinuousCalibration();

	std::get<1>(*motion) = true;
	std::get<2>(*motion) = false;
}

void Input::stop_joy_motion_sensors_calibration(int p_device)
{
	if (!data) {
		return;
	}
	_THREAD_SAFE_METHOD_
	MotionInfo* motion = data->joy_motion.getptr(p_device);
	if (motion == nullptr) {
		return;
	}

	ERR_FAIL_COND_MSG(!std::get<0>(*motion), "Motion sensors are not enabled on the joypad.");
	ERR_FAIL_COND_MSG(!std::get<1>(*motion), "Calibration hasn't been started.");

	std::get<5>(*motion)->PauseContinuousCalibration();

	std::get<1>(*motion) = false;
	std::get<2>(*motion) = true;
}

void Input::clear_joy_motion_sensors_calibration(int p_device)
{
	if (!data) {
		return;
	}
	_THREAD_SAFE_METHOD_
	MotionInfo* motion = data->joy_motion.getptr(p_device);
	if (motion == nullptr) {
		return;
	}

	// Calibration might be in progress and the developer or the user might want to reset it,
	// so no need to stop the calibration.

	std::get<5>(*motion)->ResetContinuousCalibration();
}

bool Input::is_joy_motion_sensors_calibrating(int p_device)
{
	if (!data) {
		return false;
	}
	_THREAD_SAFE_METHOD_
	const MotionInfo* motion = data->joy_motion.getptr(p_device);
	if (motion == nullptr) {
		return false;
	}
	return std::get<1>(*motion);
}

bool Input::is_joy_motion_sensors_calibrated(int p_device)
{
	if (!data) {
		return false;
	}
	_THREAD_SAFE_METHOD_
	const MotionInfo* motion = data->joy_motion.getptr(p_device);
	if (motion == nullptr) {
		return false;
	}
	return std::get<2>(*motion);
}

void Input::set_joy_motion_sensors_rate(int p_device, float p_rate)
{
	if (!data) {
		return;
	}
	_THREAD_SAFE_METHOD_
	MotionInfo* motion = data->joy_motion.getptr(p_device);
	if (motion == nullptr) {
		return;
	}

	std::get<3>(*motion) = p_rate;
}

void Input::start_joy_vibration(
	int p_device, float p_weak_magnitude, float p_strong_magnitude, float p_duration)
{
	if (!data) {
		return;
	}
	_THREAD_SAFE_METHOD_

	if (_should_ignore_joypad_events()) {
		return;
	}

	if (p_weak_magnitude < 0.f || p_weak_magnitude > 1.f || p_strong_magnitude < 0.f ||
		p_strong_magnitude > 1.f) {
		return;
	}
	VibrationInfo vibration;
	vibration.first.first = p_weak_magnitude;
	vibration.first.second = p_strong_magnitude;
	vibration.second.first = p_duration;
	vibration.second.second = OS::get_ticks_usec();
	data->joy_vibration[p_device] = vibration;
}

void Input::stop_joy_vibration(int p_device)
{
	if (!data) {
		return;
	}
	_THREAD_SAFE_METHOD_
	VibrationInfo vibration;
	vibration.first.first = 0;
	vibration.first.second = 0;
	vibration.second.first = 0;
	vibration.second.second = OS::get_ticks_usec();
	data->joy_vibration[p_device] = vibration;
}

void Input::vibrate_handheld(int p_duration_ms, float p_amplitude)
{
	OS::vibrate_handheld(p_duration_ms, p_amplitude);
}

void Input::set_ignore_joypad_on_unfocused_application(bool p_ignore)
{
	if (!data) {
		return;
	}
	data->ignore_joypad_on_unfocused_application = p_ignore;
	if (_should_ignore_joypad_events()) {
		release_pressed_events();
	}
}

bool Input::is_ignoring_joypad_on_unfocused_application()
{
	return data ? data->ignore_joypad_on_unfocused_application : false;
}

void Input::set_application_focused(bool p_focused)
{
	if (data) {
		data->application_focused = p_focused;
	}
}

void Input::set_gravity(const Vector3& p_gravity)
{
	if (!data) {
		return;
	}
	_THREAD_SAFE_METHOD_

	data->gravity = p_gravity;
}

void Input::set_accelerometer(const Vector3& p_accel)
{
	if (!data) {
		return;
	}
	_THREAD_SAFE_METHOD_

	data->accelerometer = p_accel;
}

void Input::set_magnetometer(const Vector3& p_magnetometer)
{
	if (!data) {
		return;
	}
	_THREAD_SAFE_METHOD_

	data->magnetometer = p_magnetometer;
}

void Input::set_gyroscope(const Vector3& p_gyroscope)
{
	if (!data) {
		return;
	}
	_THREAD_SAFE_METHOD_

	data->gyroscope = p_gyroscope;
}

void Input::set_mouse_position(const Point2& p_posf)
{
	if (data) {
		data->mouse_pos = p_posf;
	}
}

Point2 Input::get_mouse_position() { return data ? data->mouse_pos : Point2(); }

Point2 Input::get_last_mouse_velocity()
{
	if (!data) {
		return Point2();
	}
	velocity_track_update(data->mouse_velocity_track, Vector2(), Vector2());
	return std::get<1>(data->mouse_velocity_track);
}

Point2 Input::get_last_mouse_screen_velocity()
{
	if (!data) {
		return Point2();
	}
	velocity_track_update(data->mouse_velocity_track, Vector2(), Vector2());
	return std::get<2>(data->mouse_velocity_track);
}

uint32_t Input::get_mouse_button_mask()
{
	if (!data) {
		return 0;
	}
	return data->mouse_button_mask; // do not trust OS implementation, should remove it -
							  // OS::get_mouse_button_state();
}

void Input::warp_mouse(const Vector2& p_position)
{
	if (warp_mouse_func) {
		warp_mouse_func(p_position);
	}
}

Point2 Input::warp_mouse_motion(const InputEvent& p_motion, const Rect2& p_rect)
{
	ERR_FAIL_COND_V(p_motion.type != InputEventType::MOUSE_MOTION, Point2());

	const Point2 rel_sign(p_motion.mouse_motion.relative.x >= 0.0f ? 1 : -1,
		p_motion.mouse_motion.relative.y >= 0.0 ? 1 : -1);
	const Size2 warp_margin = p_rect.size * 0.5f;
	const Point2 rel_warped(
		Math::fmod(p_motion.mouse_motion.relative.x + rel_sign.x * warp_margin.x, p_rect.size.x) -
			rel_sign.x * warp_margin.x,
		Math::fmod(p_motion.mouse_motion.relative.y + rel_sign.y * warp_margin.y, p_rect.size.y) -
			rel_sign.y * warp_margin.y);

	const Point2 pos_local = p_motion.mouse_motion.global_position - p_rect.position;
	const Point2 pos_warped(
		Math::fposmod(pos_local.x, p_rect.size.x), Math::fposmod(pos_local.y, p_rect.size.y));
	if (pos_warped != pos_local) {
		warp_mouse(pos_warped + p_rect.position);
	}

	return rel_warped;
}

void Input::action_press(const String& p_action, float p_strength)
{
	if (!data) {
		return;
	}
	ERR_FAIL_COND_MSG(!InputMap::has_action(p_action), InputMap::suggest_actions(p_action));

	// Create or retrieve existing action.
	if (!data->action_states.has(p_action)) { data->action_states.insert(p_action, make_action_state()); }
	ActionState& action_state = data->action_states[p_action];

	// As input may come in part way through a physics tick, the earliest we can react to it is the
	// next physics tick.
	if (!std::get<8>(action_state)) {
		std::get<0>(action_state) = Engine::get_physics_frames() + 1;
		std::get<1>(action_state) = Engine::get_process_frames();
	}
	std::get<4>(action_state) = true;
	std::get<5>(action_state) = true;
	std::get<6>(action_state) = CLAMP(p_strength, 0.0f, 1.0f);
	_update_action_cache(p_action, action_state);
}

void Input::action_release(const String& p_action)
{
	if (!data) {
		return;
	}
	ERR_FAIL_COND_MSG(!InputMap::has_action(p_action), InputMap::suggest_actions(p_action));

	// Create or retrieve existing action.
	if (!data->action_states.has(p_action)) { data->action_states.insert(p_action, make_action_state()); }
	ActionState& action_state = data->action_states[p_action];
	std::get<8>(action_state) = false;
	std::get<9>(action_state) = 0.0;
	std::get<10>(action_state) = 0.0;
	// As input may come in part way through a physics tick, the earliest we can react to it is the
	// next physics tick.
	std::get<2>(action_state) = Engine::get_physics_frames() + 1;
	std::get<3>(action_state) = Engine::get_process_frames();
	std::get<7>(action_state).clear();
	std::get<4>(action_state) = true;
	std::get<5>(action_state) = false;
	std::get<6>(action_state) = 0.0;
}

void Input::set_emulate_touch_from_mouse(bool p_emulate)
{
	if (data) {
		data->emulate_touch_from_mouse = p_emulate;
	}
}

bool Input::is_emulating_touch_from_mouse() { return data ? data->emulate_touch_from_mouse : false; }

// Calling this whenever the game window is focused helps unsticking the "touch mouse"
// if the OS or its abstraction class hasn't properly reported that touch pointers raised
void Input::ensure_touch_mouse_raised()
{
	if (!data) {
		return;
	}
	_THREAD_SAFE_METHOD_
	if (data->mouse_from_touch_index != -1) {
		data->mouse_from_touch_index = -1;

		InputEvent button_event = InputEvent::make_mouse_button();
		button_event.device = InputEvent::DEVICE_ID_EMULATION;
		button_event.mouse_button.position = data->mouse_pos;
		button_event.mouse_button.global_position = data->mouse_pos;
		button_event.pressed = false;
		button_event.mouse_button.button_index = MouseButton::LEFT;
		uint32_t ev_bm = data->mouse_button_mask;
		ev_bm &= ~(uint32_t)MouseButtonMask::LEFT;
		button_event.mouse_button.button_mask = ev_bm;

		_parse_input_event_impl(button_event, true);
	}
}

void Input::set_emulate_mouse_from_touch(bool p_emulate)
{
	if (data) {
		data->emulate_mouse_from_touch = p_emulate;
	}
}

bool Input::is_emulating_mouse_from_touch() { return data ? data->emulate_mouse_from_touch : false; }

Input::CursorShape Input::get_default_cursor_shape() { return data ? data->default_shape : CursorShape::CURSOR_ARROW; }

void Input::set_default_cursor_shape(CursorShape p_shape)
{
	if (!data) {
		return;
	}
	if (data->default_shape == p_shape) {
		return;
	}

	data->default_shape = p_shape;
	// The default shape is set in Viewport::_gui_input_event. To instantly
	// see the shape in the viewport we need to trigger a mouse motion event.
	InputEvent mm = InputEvent::make_mouse_motion();
	mm.mouse_motion.position = data->mouse_pos;
	mm.mouse_motion.global_position = data->mouse_pos;
	mm.device = InputEvent::DEVICE_ID_INTERNAL;
	parse_input_event(mm);
}

Input::CursorShape Input::get_current_cursor_shape()
{
	return get_current_cursor_shape_func ? get_current_cursor_shape_func()
										 : CursorShape::CURSOR_ARROW;
}

void Input::set_custom_mouse_cursor(
	const Ref<Resource>& p_cursor, CursorShape p_shape, const Vector2& p_hotspot)
{
	if (Engine::is_editor_hint()) {
		return;
	}

	ERR_FAIL_INDEX(p_shape, CursorShape::CURSOR_MAX);

	if (set_custom_mouse_cursor_func) {
		set_custom_mouse_cursor_func(p_cursor, p_shape, p_hotspot);
	}
}

void Input::parse_input_event(const InputEvent& p_event)
{
	if (!data || p_event.is_null()) {
		return;
	}
	_THREAD_SAFE_METHOD_

	if (data->use_accumulated_input) {
		if (data->buffered_events.is_empty() ||
			!data->buffered_events.back()->get().accumulate(p_event)) {
			data->buffered_events.push_back(p_event);
		}
	}
	else if (data->agile_input_event_flushing) {
		data->buffered_events.push_back(p_event);
	}
	else {
		_parse_input_event_impl(p_event, false);
	}
}

void Input::flush_buffered_events()
{
	if (!data) {
		return;
	}
	_THREAD_SAFE_METHOD_

	while (data->buffered_events.front()) {
		List<InputEvent>::Element* E = data->buffered_events.front();
		InputEvent e = E->get();
		data->buffered_events.pop_front();

		_parse_input_event_impl(e, false);
	}
}

bool Input::is_agile_input_event_flushing() { return data ? data->agile_input_event_flushing : false; }

void Input::set_agile_input_event_flushing(bool p_enable)
{
	if (data) {
		data->agile_input_event_flushing = p_enable;
	}
}

void Input::set_use_accumulated_input(bool p_enable)
{
	if (data) {
		data->use_accumulated_input = p_enable;
	}
}

bool Input::is_using_accumulated_input() { return data ? data->use_accumulated_input : false; }

void Input::release_pressed_events()
{
	if (!data) {
		return;
	}
	// Don't release the events if the application (or the window it's embedded in) is still
	// focused.
	if (data->application_focused || data->embedder_focused) {
		return;
	}

	flush_buffered_events(); // this is needed to release actions strengths

	data->keys_pressed.clear();
	data->physical_keys_pressed.clear();
	data->key_label_pressed.clear();
	if (data->ignore_joypad_on_unfocused_application) {
		data->joy_buttons_pressed.clear();
		data->_joy_axis.clear();

		for (KeyValue<String, Input::ActionState>& E : data->action_states) {
			if (std::get<8>(E.value)) {
				action_release(E.key);
			}
		}
	}
	else {
		for (KeyValue<String, Input::ActionState>& E : data->action_states) {
			if (std::get<8>(E.value)) {
				bool is_only_joypad_pressed = true;
				int max_event = InputMap::action_get_events(E.key)->size() +
								1; // +1 comes from InputEventAction.

				for (const KeyValue<int, ActionDeviceState>& kv : std::get<7>(E.value)) {
					const ActionDeviceState& device_state = kv.value;
					for (int i = 0; i < max_event; i++) {
						if (std::get<3>(device_state)[i] != InputEventType::JOY_MOTION &&
							std::get<3>(device_state)[i] != InputEventType::JOY_BUTTON &&
							std::get<1>(device_state)[i] > 0.0f) {
							is_only_joypad_pressed = false;
							action_release(E.key);
							break;
						}
					}
					if (!is_only_joypad_pressed) {
						break;
					}
				}
			}
		}
	}
}

void Input::set_event_dispatch_function(EventDispatchFunc p_function)
{
	if (!data) {
		return;
	}
	data->event_dispatch_function = p_function;
}

void Input::joy_button(int p_device, JoyButton p_button, bool p_pressed)
{
	if (!data) {
		return;
	}
	_THREAD_SAFE_METHOD_;

	if (_should_ignore_joypad_events()) {
		return;
	}

	if (!data->joy_names.has(p_device)) { data->joy_names.insert(p_device, make_joypad()); }
	Joypad& joy = data->joy_names[p_device];
	ERR_FAIL_INDEX((int)p_button, (int)JoyButton::MAX);

	if (std::get<4>(joy)[(size_t)p_button] == p_pressed) {
		return;
	}
	std::get<4>(joy)[(size_t)p_button] = p_pressed;
	if (std::get<7>(joy) == -1) {
		_button_event(p_device, p_button, p_pressed);
		return;
	}

	JoyEvent map = _get_mapped_button_event(data->map_db[std::get<7>(joy)], p_button);

	if (map.first.first == TYPE_BUTTON) {
		_button_event(p_device, (JoyButton)map.first.second, p_pressed);
		return;
	}

	if (map.first.first == TYPE_AXIS) {
		_axis_event(p_device, (JoyAxis)map.first.second, p_pressed ? map.second : 0.0);
	}
	// no event?
}

void Input::joy_axis(int p_device, JoyAxis p_axis, float p_value)
{
	if (!data) {
		return;
	}
	_THREAD_SAFE_METHOD_;

	if (_should_ignore_joypad_events()) {
		return;
	}

	ERR_FAIL_INDEX((int)p_axis, (int)JoyAxis::MAX);

	if (!data->joy_names.has(p_device)) { data->joy_names.insert(p_device, make_joypad()); }
	Joypad& joy = data->joy_names[p_device];

	if (std::get<5>(joy)[(size_t)p_axis] == p_value) {
		return;
	}

	std::get<5>(joy)[(size_t)p_axis] = p_value;

	if (std::get<7>(joy) == -1) {
		_axis_event(p_device, p_axis, p_value);
		return;
	}

	JoyAxisRange range;
	JoyEvent map = _get_mapped_axis_event(data->map_db[std::get<7>(joy)], p_axis, p_value, range);

	if (map.first.first == TYPE_BUTTON) {
		bool pressed = map.second > 0.5;
		if (pressed != data->joy_buttons_pressed.has(_combine_device((JoyButton)map.first.second, p_device))) {
			_button_event(p_device, (JoyButton)map.first.second, pressed);
		}

		// Ensure opposite D-Pad button is also released.
		switch ((JoyButton)map.first.second) {
		case JoyButton::DPAD_UP:
			if (data->joy_buttons_pressed.has(_combine_device(JoyButton::DPAD_DOWN, p_device))) {
				_button_event(p_device, JoyButton::DPAD_DOWN, false);
			}
			break;
		case JoyButton::DPAD_DOWN:
			if (data->joy_buttons_pressed.has(_combine_device(JoyButton::DPAD_UP, p_device))) {
				_button_event(p_device, JoyButton::DPAD_UP, false);
			}
			break;
		case JoyButton::DPAD_LEFT:
			if (data->joy_buttons_pressed.has(_combine_device(JoyButton::DPAD_RIGHT, p_device))) {
				_button_event(p_device, JoyButton::DPAD_RIGHT, false);
			}
			break;
		case JoyButton::DPAD_RIGHT:
			if (data->joy_buttons_pressed.has(_combine_device(JoyButton::DPAD_LEFT, p_device))) {
				_button_event(p_device, JoyButton::DPAD_LEFT, false);
			}
			break;
		default:
			// Nothing to do.
			break;
		}
		return;
	}

	if (map.first.first == TYPE_AXIS) {
		JoyAxis axis = JoyAxis(map.first.second);
		float value = map.second;
#ifndef ANDROID_ENABLED // Android trigger values are already between 0.0f and 1.0f.
		if (range == FULL_AXIS &&
			(axis == JoyAxis::TRIGGER_LEFT || axis == JoyAxis::TRIGGER_RIGHT)) {
			// Convert to a value between 0.0f and 1.0f.
			value = 0.5f + value / 2.0f;
		}
#endif
		_axis_event(p_device, axis, value);
		return;
	}
}

void Input::joy_hat(int p_device, uint32_t p_val)
{
	if (!data) {
		return;
	}
	_THREAD_SAFE_METHOD_;

	if (_should_ignore_joypad_events()) {
		return;
	}

	if (!data->joy_names.has(p_device)) { data->joy_names.insert(p_device, make_joypad()); }
	const Joypad& joy = data->joy_names[p_device];

	JoyEvent map[(size_t)HatDir::MAX];

	map[(size_t)HatDir::UP].first.first = TYPE_BUTTON;
	map[(size_t)HatDir::UP].first.second = (int)JoyButton::DPAD_UP;
	map[(size_t)HatDir::UP].second = 0;

	map[(size_t)HatDir::RIGHT].first.first = TYPE_BUTTON;
	map[(size_t)HatDir::RIGHT].first.second = (int)JoyButton::DPAD_RIGHT;
	map[(size_t)HatDir::RIGHT].second = 0;

	map[(size_t)HatDir::DOWN].first.first = TYPE_BUTTON;
	map[(size_t)HatDir::DOWN].first.second = (int)JoyButton::DPAD_DOWN;
	map[(size_t)HatDir::DOWN].second = 0;

	map[(size_t)HatDir::LEFT].first.first = TYPE_BUTTON;
	map[(size_t)HatDir::LEFT].first.second = (int)JoyButton::DPAD_LEFT;
	map[(size_t)HatDir::LEFT].second = 0;

	if (std::get<7>(joy) != -1) {
		_get_mapped_hat_events(data->map_db[std::get<7>(joy)], (HatDir)0, map);
	}

	int cur_val = std::get<8>(data->joy_names[p_device]);

	for (int hat_direction = 0, hat_mask = 1; hat_direction < (int)HatDir::MAX;
		 hat_direction++, hat_mask <<= 1) {
		if (((int)p_val & hat_mask) != (cur_val & hat_mask)) {
			if (map[hat_direction].first.first == TYPE_BUTTON) {
				_button_event(p_device, (JoyButton)map[hat_direction].first.second, (int)p_val & hat_mask);
			}
			if (map[hat_direction].first.first == TYPE_AXIS) {
				_axis_event(p_device, (JoyAxis)map[hat_direction].first.second,
					((int)p_val & hat_mask) ? map[hat_direction].second : 0.0);
			}
		}
	}

	std::get<8>(data->joy_names[p_device]) = (int)p_val;
}

void Input::joy_motion_sensors(
	int p_device, const Vector3& p_accelerometer, const Vector3& p_gyroscope)
{
	if (!data) {
		return;
	}
	_THREAD_SAFE_METHOD_

	if (_should_ignore_joypad_events()) {
		return;
	}

	// TODO: events
	MotionInfo* motion = data->joy_motion.getptr(p_device);
	if (motion == nullptr) {
		return;
	}

	Vector3 gyro_degrees = p_gyroscope * 180.0 / M_PI;
	Vector3 accel_g = -p_accelerometer / STANDARD_GRAVITY;
	uint64_t new_timestamp = OS::get_ticks_msec();
	float delta_time = (new_timestamp - std::get<4>(*motion)) / 1000.0f;
	std::get<4>(*motion) = new_timestamp;
	std::get<5>(*motion)->ProcessMotion(gyro_degrees.x, gyro_degrees.y, gyro_degrees.z, accel_g.x,
		accel_g.y, accel_g.z, delta_time);
}

void Input::joy_touchpad(int p_device, int p_touchpad, int p_finger, const Vector2& p_position,
	float p_pressure, bool p_pressed)
{
	if (!data) {
		return;
	}
	_THREAD_SAFE_METHOD_

	if (_should_ignore_joypad_events()) {
		return;
	}

	TouchpadInfo& touch = data->joy_touch[p_device];
	uint16_t index = p_finger | (p_touchpad << 8);
	if (p_pressed) {
		touch.second[index] = TouchpadFingerInfo(p_position, p_pressure);
	}
	else {
		touch.second.erase(index);
	}
}

void Input::_button_event(int p_device, JoyButton p_index, bool p_pressed)
{
	InputEvent ievent = InputEvent::make_joypad_button(p_index, p_device);
	ievent.pressed = p_pressed;
	parse_input_event(ievent);
}

void Input::_axis_event(int p_device, JoyAxis p_axis, float p_value)
{
	InputEvent ievent = InputEvent::make_joypad_motion(p_axis, p_value, p_device);
	parse_input_event(ievent);
}

void Input::_update_action_cache(const String& p_action_name, ActionState& r_action_state)
{
	// Update the action cache, computed from the per-device and per-event states.
	std::get<8>(r_action_state) = false;
	std::get<9>(r_action_state) = 0.0;
	std::get<10>(r_action_state) = 0.0;

	int max_event = InputMap::action_get_events(p_action_name)->size() +
					1; // +1 comes from InputEventAction.
	for (const KeyValue<int, ActionDeviceState>& kv : std::get<7>(r_action_state)) {
		const ActionDeviceState& device_state = kv.value;
		for (int i = 0; i < max_event; i++) {
			std::get<8>(r_action_state) = std::get<8>(r_action_state) || std::get<0>(device_state)[i];
			std::get<9>(r_action_state) =
				MAX(std::get<9>(r_action_state), std::get<1>(device_state)[i]);
			std::get<10>(r_action_state) =
				MAX(std::get<10>(r_action_state), std::get<2>(device_state)[i]);
		}
	}

	if (std::get<5>(r_action_state)) {
		std::get<8>(r_action_state) = true;
		std::get<9>(r_action_state) =
			MAX(std::get<9>(r_action_state), std::get<6>(r_action_state));
		std::get<10>(r_action_state) = MAX(std::get<10>(r_action_state),
			std::get<6>(r_action_state)); // Use the strength as raw_strength for API-pressed states.
	}
}

void Input::_update_joypad_features(int p_device)
{
#ifdef SDL_ENABLED
	Joypad* joypad = data->joy_names.getptr(p_device);
	if (!joypad || std::get<11>(*joypad) == nullptr) {
		return;
	}
	JoypadSDL::Joypad* feat = static_cast<JoypadSDL::Joypad*>(std::get<11>(*joypad));
	if (JoypadSDL::joypad_has_vibration(*feat)) {
		std::get<10>(*joypad) = true;
	}
	if (JoypadSDL::joypad_has_light(*feat)) {
		std::get<9>(*joypad) = true;
	}
	if (JoypadSDL::joypad_has_motion_sensors(*feat)) {
		MotionInfo& motion = data->joy_motion[p_device];

		if (!std::get<5>(motion)) {
			std::get<5>(motion) = new GamepadMotion();
		}
		else {
			std::get<5>(motion)->Reset();
		}
		std::get<4>(motion) = OS::get_ticks_msec();
	}
	if (JoypadSDL::joypad_get_num_touchpads(*feat) > 0) {
		data->joy_touch[p_device].first = JoypadSDL::joypad_get_num_touchpads(*feat);
	}
#endif
}

Input::JoyEvent Input::_get_mapped_button_event(
	const JoyDeviceMapping& p_mapping, JoyButton p_button)
{
	JoyEvent event = {{TYPE_MAX, -1}, 0.f};

	for (int i = 0; i < p_mapping.second.size(); i++) {
		const JoyBinding& binding = p_mapping.second[i];
		if (std::get<0>(binding) == TYPE_BUTTON && (JoyButton)std::get<1>(binding) == p_button) {
			event.first.first = std::get<5>(binding);
			switch (std::get<5>(binding)) {
			case TYPE_BUTTON:
				event.first.second = std::get<6>(binding);
				return event;
			case TYPE_AXIS:
				event.first.second = std::get<6>(binding);
				switch (std::get<7>(binding)) {
				case POSITIVE_HALF_AXIS:
					event.second = 1;
					break;
				case NEGATIVE_HALF_AXIS:
					event.second = -1;
					break;
				case FULL_AXIS:
					event.second = 1;
					break;
				}
				return event;
			default:
				ERR_PRINT_ONCE("Joypad button mapping error.");
			}
		}
	}
	return event;
}

Input::JoyEvent Input::_get_mapped_axis_event(
	const JoyDeviceMapping& p_mapping, JoyAxis p_axis, float p_value, JoyAxisRange& r_range)
{
	JoyEvent event = {{TYPE_MAX, -1}, 0.f};

	for (int i = 0; i < p_mapping.second.size(); i++) {
		const JoyBinding& binding = p_mapping.second[i];
		if (std::get<0>(binding) == TYPE_AXIS && (JoyAxis)std::get<1>(binding) == p_axis) {
			float value = p_value;
			if (std::get<3>(binding)) {
				value = -value;
			}
			JoyAxisRange in_range = std::get<2>(binding);
			if (in_range == FULL_AXIS ||
				(in_range == POSITIVE_HALF_AXIS && value >= 0) ||
				(in_range == NEGATIVE_HALF_AXIS && value < 0)) {
				event.first.first = std::get<5>(binding);
				float shifted_positive_value = 0;
				switch (in_range) {
				case POSITIVE_HALF_AXIS:
					shifted_positive_value = value;
					break;
				case NEGATIVE_HALF_AXIS:
					shifted_positive_value = value + 1;
					break;
				case FULL_AXIS:
					shifted_positive_value = (value + 1) / 2;
					break;
				}
				switch (std::get<5>(binding)) {
				case TYPE_BUTTON:
					event.first.second = std::get<6>(binding);
					switch (in_range) {
					case POSITIVE_HALF_AXIS:
						event.second = shifted_positive_value;
						break;
					case NEGATIVE_HALF_AXIS:
						event.second = 1 - shifted_positive_value;
						break;
					case FULL_AXIS:
						event.second = (shifted_positive_value * 2) - 1;
						break;
					}
					return event;
				case TYPE_AXIS:
					event.first.second = std::get<6>(binding);
					event.second = value;
					r_range = std::get<7>(binding);
					if (std::get<7>(binding) != in_range) {
						switch (std::get<7>(binding)) {
						case POSITIVE_HALF_AXIS:
							event.second = shifted_positive_value;
							break;
						case NEGATIVE_HALF_AXIS:
							event.second = shifted_positive_value - 1;
							break;
						case FULL_AXIS:
							event.second = (shifted_positive_value * 2) - 1;
							break;
						}
					}
					return event;
				default:
					ERR_PRINT_ONCE("Joypad axis mapping error.");
				}
			}
		}
	}
	return event;
}

void Input::_get_mapped_hat_events(
	const JoyDeviceMapping& p_mapping, HatDir p_hat, JoyEvent r_events[(size_t)HatDir::MAX])
{
	for (int i = 0; i < p_mapping.second.size(); i++) {
		const JoyBinding& binding = p_mapping.second[i];
		if (std::get<0>(binding) == TYPE_HAT && (HatDir)std::get<1>(binding) == p_hat) {
			HatDir hat_direction;
			switch (std::get<4>(binding)) {
			case HatMask::UP:
				hat_direction = HatDir::UP;
				break;
			case HatMask::RIGHT:
				hat_direction = HatDir::RIGHT;
				break;
			case HatMask::DOWN:
				hat_direction = HatDir::DOWN;
				break;
			case HatMask::LEFT:
				hat_direction = HatDir::LEFT;
				break;
			default:
				ERR_PRINT_ONCE("Joypad button mapping error.");
				continue;
			}

			r_events[(size_t)hat_direction].first.first = std::get<5>(binding);
			switch (std::get<5>(binding)) {
			case TYPE_BUTTON:
				r_events[(size_t)hat_direction].first.second = std::get<6>(binding);
				break;
			case TYPE_AXIS:
				r_events[(size_t)hat_direction].first.second = std::get<6>(binding);
				switch (std::get<7>(binding)) {
				case POSITIVE_HALF_AXIS:
					r_events[(size_t)hat_direction].second = 1;
					break;
				case NEGATIVE_HALF_AXIS:
					r_events[(size_t)hat_direction].second = -1;
					break;
				case FULL_AXIS:
					r_events[(size_t)hat_direction].second = 1;
					break;
				}
				break;
			default:
				ERR_PRINT_ONCE("Joypad button mapping error.");
			}
		}
	}
}

JoyButton Input::_get_output_button(const String& p_output)
{
	for (int i = 0; i < (int)JoyButton::SDL_MAX; i++) {
		if (p_output == _joy_buttons[i]) {
			return JoyButton(i);
		}
	}
	return JoyButton::INVALID;
}

JoyAxis Input::_get_output_axis(const String& p_output)
{
	for (int i = 0; i < (int)JoyAxis::SDL_MAX; i++) {
		if (p_output == _joy_axes[i]) {
			return JoyAxis(i);
		}
	}
	return JoyAxis::INVALID;
}

void Input::parse_mapping(const String& p_mapping)
{
	if (!data) {
		return;
	}
	_THREAD_SAFE_METHOD_;
	JoyDeviceMapping mapping;

	Vector<String> entry = p_mapping.split(",");
	if (entry.size() < 2) {
		return;
	}

	mapping.first.first = entry[0];
	mapping.first.second = entry[1];

	int idx = 1;
	while (++idx < entry.size()) {
		if (entry[idx].is_empty()) {
			continue;
		}

		String output = entry[idx].get_slicec(':', 0).remove_char(' ');
		String input = entry[idx].get_slicec(':', 1).remove_char(' ');
		if (output.length() < 1 || input.length() < 2) {
			continue;
		}

		if (output == "platform" || output == "hint") {
			continue;
		}

		JoyAxisRange output_range = FULL_AXIS;
		if (output[0] == '+' || output[0] == '-') {
			ERR_CONTINUE_MSG(output.length() < 2,
				vformat("Invalid output entry \"%s\" in mapping:\n%s", entry[idx], p_mapping));
			if (output[0] == '+') {
				output_range = POSITIVE_HALF_AXIS;
			}
			else if (output[0] == '-') {
				output_range = NEGATIVE_HALF_AXIS;
			}
			output = output.substr(1);
		}

		JoyAxisRange input_range = FULL_AXIS;
		if (input[0] == '+') {
			input_range = POSITIVE_HALF_AXIS;
			input = input.substr(1);
		}
		else if (input[0] == '-') {
			input_range = NEGATIVE_HALF_AXIS;
			input = input.substr(1);
		}
		bool invert_axis = false;
		if (input[input.length() - 1] == '~') {
			invert_axis = true;
			input = input.left(input.length() - 1);
		}

		JoyButton output_button = _get_output_button(output);
		JoyAxis output_axis = _get_output_axis(output);
		if (output_button == JoyButton::INVALID && output_axis == JoyAxis::INVALID) {
			print_verbose(
				vformat("Unrecognized output string \"%s\" in mapping:\n%s", output, p_mapping));
			continue;
		}
		ERR_CONTINUE_MSG(output_button != JoyButton::INVALID && output_axis != JoyAxis::INVALID,
			vformat("Output string \"%s\" matched both button and axis in mapping:\n%s", output,
				p_mapping));

		JoyBinding binding = {TYPE_MAX, 0, FULL_AXIS, false, HatMask::CENTER, TYPE_MAX, 0, FULL_AXIS};
		if (output_button != JoyButton::INVALID) {
			std::get<5>(binding) = TYPE_BUTTON;
			std::get<6>(binding) = (int)output_button;
		}
		else if (output_axis != JoyAxis::INVALID) {
			std::get<5>(binding) = TYPE_AXIS;
			std::get<6>(binding) = (int)output_axis;
			std::get<7>(binding) = output_range;
		}

		switch (input[0]) {
		case 'b':
			std::get<0>(binding) = TYPE_BUTTON;
			std::get<1>(binding) = input.substr(1).to_int();
			break;
		case 'a':
			std::get<0>(binding) = TYPE_AXIS;
			std::get<1>(binding) = input.substr(1).to_int();
			std::get<2>(binding) = input_range;
			std::get<3>(binding) = invert_axis;
			break;
		case 'h':
			ERR_CONTINUE_MSG(input.length() != 4 || input[2] != '.',
				vformat("Invalid had input \"%s\" in mapping:\n%s", input, p_mapping));
			std::get<0>(binding) = TYPE_HAT;
			std::get<1>(binding) = input.substr(1, 1).to_int();
			std::get<4>(binding) = static_cast<HatMask>(input.substr(3).to_int());
			break;
		default:
			ERR_CONTINUE_MSG(true,
				vformat("Unrecognized input string \"%s\" in mapping:\n%s", input, p_mapping));
		}

		mapping.second.push_back(binding);
	}

	data->map_db.push_back(mapping);
}

void Input::add_joy_mapping(const String& p_mapping, bool p_update_existing)
{
	if (!data) {
		return;
	}
	parse_mapping(p_mapping);
	if (p_update_existing) {
		const String uid = p_mapping.get_slicec(',', 0);
		for (KeyValue<int, Joypad>& E : data->joy_names) {
			Joypad& joy = E.value;
			if (std::get<1>(joy) == uid) {
				_set_joypad_mapping(joy, data->map_db.size() - 1);
			}
		}
	}
}

void Input::remove_joy_mapping(const String& p_guid)
{
	if (!data) {
		return;
	}
	// One GUID can exist multiple times in `map_db`, and
	// `add_joy_mapping` can choose not to update the existing mapping,
	// so the indices can be all over the place. Therefore we need to remember them.
	Vector<int> removed_idx;
	int min_removed_idx = -1;
	int max_removed_idx = -1;
	int fallback_mapping_offset = 0;

	for (int i = data->map_db.size() - 1; i >= 0; i--) {
		if (p_guid == data->map_db[i].first.first) {
			data->map_db.remove_at(i);

			if (max_removed_idx == -1) {
				max_removed_idx = i;
			}
			min_removed_idx = i;
			removed_idx.push_back(i);

			if (i < data->fallback_mapping) {
				fallback_mapping_offset++;
			}
			else if (i == data->fallback_mapping) {
				data->fallback_mapping = -1;
				WARN_PRINT_ONCE(vformat("Removed fallback joypad input mapping \"%s\". This could "
										"lead to joypads not working as intended.",
					p_guid));
			}
		}
	}

	if (min_removed_idx == -1) {
		return; // Nothing removed.
	}

	if (data->fallback_mapping > 0) {
		// Fix the shifted index.
		data->fallback_mapping -= fallback_mapping_offset;
	}

	int removed_idx_size = removed_idx.size();

	// Update joypad mapping references: some
	// * should use the fallback_mapping (if set; if not, they get unmapped), or
	// * need their mapping reference fixed, because the deletion(s) offset them.
	for (KeyValue<int, Joypad>& E : data->joy_names) {
		Joypad& joy = E.value;
		if (std::get<7>(joy) < min_removed_idx) {
			continue; // Not affected.
		}

		if (std::get<7>(joy) > max_removed_idx) {
			_set_joypad_mapping(joy, std::get<7>(joy) - removed_idx_size);
			continue; // Simple offset fix.
		}

		// removed_idx is in reverse order (ie. high to low), because the first loop is in reverse
		// order.
		for (int i = 0; i < removed_idx.size(); i++) {
			if (removed_idx[i] == std::get<7>(joy)) {
				// Set to fallback_mapping, if defined, else unmap the joypad.
				// Currently, the fallback_mapping is only set internally, and only for Android.
				_set_joypad_mapping(joy, data->fallback_mapping);
				break;
			}
			if (removed_idx[i] < std::get<7>(joy)) {
				// Complex offset fix:
				// This mapping was shifted by `(removed_idx_size - i)` deletions.
				_set_joypad_mapping(joy, std::get<7>(joy) - (removed_idx_size - i));
				break;
			}
		}
	}
}

void Input::_set_joypad_mapping(Joypad& p_js, int p_map_index)
{
	if (p_map_index != data->fallback_mapping && p_map_index >= 0 && p_map_index < data->map_db.size() &&
		std::get<1>(p_js) != "__XINPUT_DEVICE__") {
		// Prefer the joypad name defined in the mapping.
		// Exceptions:
		// * On Windows for XInput devices the mapping would change the joypad's name to a
		// collective name.
		// * A fallback mapping is not allowed to override the joypad's name.
		std::get<0>(p_js) = data->map_db[p_map_index].first.second;
	}
	std::get<7>(p_js) = p_map_index;
}

void Input::set_fallback_mapping(const String& p_guid)
{
	if (!data) {
		return;
	}
	for (int i = 0; i < data->map_db.size(); i++) {
		if (data->map_db[i].first.first == p_guid) {
			data->fallback_mapping = i;
			return;
		}
	}
}

// platforms that use the remapping system can override and call to these ones
bool Input::is_joy_known(int p_device)
{
	if (!data) {
		return false;
	}
	return data->joy_names.has(p_device) && std::get<3>(data->joy_names[p_device]);
}

String Input::get_joy_guid(int p_device)
{
	if (!data) {
		return String();
	}
	ERR_FAIL_COND_V(!data->joy_names.has(p_device), "");
	return std::get<1>(data->joy_names[p_device]);
}

bool Input::should_ignore_device(int p_vendor_id, int p_product_id)
{
	if (!data) {
		return false;
	}
	uint32_t full_id = (((uint32_t)p_vendor_id) << 16) | ((uint16_t)p_product_id);
	return data->ignored_device_ids.has(full_id);
}

int Input::get_unused_joy_id()
{
	if (!data) {
		return -1;
	}
	for (int i = 0; i < JOYPADS_MAX; i++) {
		if (!data->joy_names.has(i) || !std::get<2>(data->joy_names[i])) {
			return i;
		}
	}
	return -1;
}

void Input::set_disable_input(bool p_disable)
{
	if (data) {
		data->disable_input = p_disable;
	}
}

bool Input::is_input_disabled() { return data ? data->disable_input : false; }

void Input::initialize()
{
	if (data != nullptr) {
		return;
	}
	data = memnew(Data);

	// Parse default mappings.
	{
		int i = 0;
		while (DefaultControllerMappings::mappings[i]) {
			parse_mapping(DefaultControllerMappings::mappings[i++]);
		}
	}

	// If defined, parse SDL_GAMECONTROLLERCONFIG for possible new mappings/overrides.
	String env_mapping = OS::get_environment("SDL_GAMECONTROLLERCONFIG");
	if (!env_mapping.is_empty()) {
		Vector<String> entries = env_mapping.split("\n");
		for (int i = 0; i < entries.size(); i++) {
			if (entries[i].is_empty()) {
				continue;
			}
			parse_mapping(entries[i]);
		}
	}

	String env_ignore_devices =
		OS::get_environment("SDL_GAMECONTROLLER_IGNORE_DEVICES");
	if (!env_ignore_devices.is_empty()) {
		Vector<String> entries = env_ignore_devices.split(",");
		for (int i = 0; i < entries.size(); i++) {
			Vector<String> vid_pid = entries[i].split("/");

			if (vid_pid.size() < 2) {
				continue;
			}

			print_verbose(
				vformat("Device Ignored -- Vendor: %s Product: %s", vid_pid[0], vid_pid[1]));
			const uint16_t vid_unswapped = vid_pid[0].hex_to_int();
			const uint16_t pid_unswapped = vid_pid[1].hex_to_int();
			const uint16_t vid = BSWAP16(vid_unswapped);
			const uint16_t pid = BSWAP16(pid_unswapped);

			uint32_t full_id = (((uint32_t)vid) << 16) | ((uint16_t)pid);
			data->ignored_device_ids.insert(full_id);
		}
	}

	if (Engine::is_editor_hint()) {
		// Always use standard behavior in the editor.
		data->legacy_just_pressed_behavior = false;
	}
}

void Input::finalize()
{
	if (data == nullptr) {
		return;
	}
	for (KeyValue<int, MotionInfo>& E : data->joy_motion) {
		delete std::get<5>(E.value);
		std::get<5>(E.value) = nullptr;
	}
	memdelete(data);
	data = nullptr;
}
#ifdef STANDARD_GRAVITY
#undef STANDARD_GRAVITY
#endif

// input_map.cpp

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

// --- input_map.compat.inc ---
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

#ifndef DISABLE_DEPRECATED

void InputMap::_add_action_bind_compat_97281(const String& p_action, float p_deadzone)
{
	add_action(p_action, p_deadzone);
}

void InputMap::_bind_compatibility_methods() {}

#endif // DISABLE_DEPRECATED

void InputMap::initialize()
{
	if (data == nullptr) {
		data = memnew(Data(make_data()));
	}
}

void InputMap::finalize()
{
	if (data != nullptr) {
		memdelete(data);
		data = nullptr;
	}
}

/**
 * Returns an nonexistent action error message with a suggestion of the closest
 * matching action name (if possible).
 */
String InputMap::suggest_actions(const String& p_action)
{
	String closest_action;
	float closest_similarity = 0.0;

	if (data != nullptr) {
		// Find the most action with the most similar name.
		for (const KeyValue<String, Action>& kv : std::get<0>(*data)) {
			const float similarity = String(kv.key).similarity(p_action);

			if (similarity > closest_similarity) {
				closest_action = kv.key;
				closest_similarity = similarity;
			}
		}
	}

	String error_message = vformat("The InputMap action \"%s\" doesn't exist.", p_action);

	if (closest_similarity >= 0.4) {
		// Only include a suggestion in the error message if it's similar enough.
		error_message += vformat(" Did you mean \"%s\"?", closest_action);
	}
	return error_message;
}

#ifdef TOOLS_ENABLED
void InputMap::get_argument_options(
	const String& p_function, int p_idx, List<String>* r_options)
{
	(void)r_options;
	const String pf = p_function;
	bool first_argument_is_action = false;
	if (p_idx == 0) {
		first_argument_is_action =
			(pf == "has_action" || pf == "erase_action" || pf == "action_set_deadzone" ||
				pf == "action_get_deadzone" || pf == "action_has_event" ||
				pf == "action_add_event" || pf == "action_get_events" ||
				pf == "action_erase_event" || pf == "action_erase_events");
	}
	(void)first_argument_is_action;
}
#endif

void InputMap::add_action(const String& p_action, float p_deadzone)
{
	ERR_FAIL_NULL(data);
	ERR_FAIL_COND_MSG(std::get<0>(*data).has(p_action),
		vformat("InputMap already has action \"%s\".", String(p_action)));
	std::get<0>(*data)[p_action] = Action({std::get<3>(*data), p_deadzone}, List<InputEvent>());
	std::get<3>(*data)++;
}

void InputMap::erase_action(const String& p_action)
{
	ERR_FAIL_NULL(data);
	ERR_FAIL_COND_MSG(!std::get<0>(*data).has(p_action), suggest_actions(p_action));

	std::get<0>(*data).erase(p_action);
}

List<InputEvent>::Element* InputMap::_find_event(Action& p_action, const InputEvent& p_event,
	bool p_exact_match, bool* r_pressed, float* r_strength, float* r_raw_strength,
	int* r_event_index)
{
	ERR_FAIL_COND_V(p_event.is_null(), nullptr);

	int i = 0;
	for (List<InputEvent>::Element* E = p_action.second.front(); E; E = E->next()) {
		int device = E->get().get_device();
		if (device == ALL_DEVICES || device == p_event.get_device()) {
			if (E->get().action_match(
					p_event, p_exact_match, p_action.first.second, r_pressed, r_strength,
					r_raw_strength)) {
				if (r_event_index) {
					*r_event_index = i;
				}
				return E;
			}
		}
		i++;
	}

	return nullptr;
}

bool InputMap::has_action(const String& p_action)
{
	return data != nullptr && std::get<0>(*data).has(p_action);
}

String InputMap::get_action_description(const String& p_action)
{
	(void)p_action;
	return String();
}

float InputMap::action_get_deadzone(const String& p_action)
{
	ERR_FAIL_NULL_V(data, 0.0f);
	ERR_FAIL_COND_V_MSG(!std::get<0>(*data).has(p_action), 0.0f, suggest_actions(p_action));

	return std::get<0>(*data)[p_action].first.second;
}

void InputMap::action_set_deadzone(const String& p_action, float p_deadzone)
{
	ERR_FAIL_NULL(data);
	ERR_FAIL_COND_MSG(!std::get<0>(*data).has(p_action), suggest_actions(p_action));

	std::get<0>(*data)[p_action].first.second = p_deadzone;
}

void InputMap::action_add_event(const String& p_action, const InputEvent& p_event)
{
	ERR_FAIL_NULL(data);
	ERR_FAIL_COND(p_event.is_null());
	ERR_FAIL_COND_MSG(!std::get<0>(*data).has(p_action), suggest_actions(p_action));
	if (_find_event(std::get<0>(*data)[p_action], p_event, true)) {
		return; // Already added.
	}

	InputEvent ev = p_event;
	// Normalize legacy device IDs: before the device ID change,
	// keyboard and mouse events defaulted to device=0.
	if (ev.device == 0) {
		switch (ev.type) {
		case InputEventType::KEY:
			ev.device = InputEvent::DEVICE_ID_KEYBOARD;
			break;
		case InputEventType::MOUSE_BUTTON:
		case InputEventType::MOUSE_MOTION:
			ev.device = InputEvent::DEVICE_ID_MOUSE;
			break;
		default:
			break;
		}
	}

	std::get<0>(*data)[p_action].second.push_back(ev);
}

bool InputMap::action_has_event(const String& p_action, const InputEvent& p_event)
{
	ERR_FAIL_NULL_V(data, false);
	ERR_FAIL_COND_V_MSG(!std::get<0>(*data).has(p_action), false, suggest_actions(p_action));
	return (_find_event(std::get<0>(*data)[p_action], p_event, true) != nullptr);
}

void InputMap::action_erase_event(const String& p_action, const InputEvent& p_event)
{
	ERR_FAIL_NULL(data);
	ERR_FAIL_COND_MSG(!std::get<0>(*data).has(p_action), suggest_actions(p_action));

	List<InputEvent>::Element* E = _find_event(std::get<0>(*data)[p_action], p_event, true);
	if (E) {
		std::get<0>(*data)[p_action].second.erase(E);

		if (Input::is_action_pressed(p_action)) {
			Input::action_release(p_action);
		}
	}
}

void InputMap::action_erase_events(const String& p_action)
{
	ERR_FAIL_NULL(data);
	ERR_FAIL_COND_MSG(!std::get<0>(*data).has(p_action), suggest_actions(p_action));

	if (Input::is_action_pressed(p_action)) {
		Input::action_release(p_action);
	}

	std::get<0>(*data)[p_action].second.clear();
}

const List<InputEvent>* InputMap::action_get_events(const String& p_action)
{
	ERR_FAIL_NULL_V(data, nullptr);
	HashMap<String, Action>::Iterator E = std::get<0>(*data).find(p_action);
	if (!E) {
		return nullptr;
	}

	return &E->value.second;
}

bool InputMap::event_is_action(
	const InputEvent& p_event, const String& p_action, bool p_exact_match)
{
	return event_get_action_status(p_event, p_action, p_exact_match);
}

int InputMap::event_get_index(
	const InputEvent& p_event, const String& p_action, bool p_exact_match)
{
	int index = -1;
	bool valid = event_get_action_status(
		p_event, p_action, p_exact_match, nullptr, nullptr, nullptr, &index);
	return valid ? index : -1;
}

bool InputMap::event_get_action_status(const InputEvent& p_event, const String& p_action,
	bool p_exact_match, bool* r_pressed, float* r_strength, float* r_raw_strength,
	int* r_event_index)
{
	ERR_FAIL_NULL_V(data, false);
	if (p_event.is_null()) {
		return false;
	}
	HashMap<String, Action>::Iterator E = std::get<0>(*data).find(p_action);
	ERR_FAIL_COND_V_MSG(!E, false, suggest_actions(p_action));

	if (p_event.type == InputEventType::ACTION) {
		if (p_event.action_name == p_action) {
			if (r_pressed) {
				*r_pressed = p_event.is_pressed();
			}
			if (r_strength) {
				*r_strength = p_event.action_strength;
			}
			if (r_raw_strength) {
				*r_raw_strength = p_event.action_strength;
			}
			if (r_event_index) {
				*r_event_index = p_event.action_event_index;
			}
			return true;
		}
	}

	const Action& action = E->value;
	int i = 0;
	for (const InputEvent& e : action.second) {
		if (e.is_null()) {
			i++;
			continue;
		}

		bool pressed = false;
		float strength = 0.0f;
		float raw_strength = 0.0f;

		if (e.action_match(
				p_event, p_exact_match, action.first.second, &pressed, &strength, &raw_strength)) {
			if (r_pressed) {
				*r_pressed = pressed;
			}
			if (r_strength) {
				*r_strength = strength;
			}
			if (r_raw_strength) {
				*r_raw_strength = raw_strength;
			}
			if (r_event_index) {
				*r_event_index = i;
			}
			return true;
		}
		i++;
	}

	return false;
}

const HashMap<String, InputMap::Action>& InputMap::get_action_map()
{
	static const HashMap<String, Action> _empty_action_map;
	ERR_FAIL_NULL_V(data, _empty_action_map);
	return std::get<0>(*data);
}

using _BuiltinActionDisplayName = Pair<const char*, const char*>;

static const _BuiltinActionDisplayName _builtin_action_display_names[] = {
	/* clang-format off */
	{ "ui_accept",                                     TTRC("Accept") },
	{ "ui_select",                                     TTRC("Select") },
	{ "ui_cancel",                                     TTRC("Cancel") },
	{ "ui_close_dialog",                               TTRC("Close Dialog") },
	{ "ui_focus_next",                                 TTRC("Focus Next") },
	{ "ui_focus_prev",                                 TTRC("Focus Prev") },
	{ "ui_left",                                       TTRC("Left") },
	{ "ui_right",                                      TTRC("Right") },
	{ "ui_up",                                         TTRC("Up") },
	{ "ui_down",                                       TTRC("Down") },
	{ "ui_page_up",                                    TTRC("Page Up") },
	{ "ui_page_down",                                  TTRC("Page Down") },
	{ "ui_home",                                       TTRC("Home") },
	{ "ui_end",                                        TTRC("End") },
	{ "ui_cut",                                        TTRC("Cut") },
	{ "ui_copy",                                       TTRC("Copy") },
	{ "ui_paste",                                      TTRC("Paste") },
	{ "ui_focus_mode",                                 TTRC("Toggle Tab Focus Mode") },
	{ "ui_undo",                                       TTRC("Undo") },
	{ "ui_redo",                                       TTRC("Redo") },
	{ "ui_text_completion_query",                      TTRC("Completion Query") },
	{ "ui_text_newline",                               TTRC("New Line") },
	{ "ui_text_newline_blank",                         TTRC("New Blank Line") },
	{ "ui_text_newline_above",                         TTRC("New Line Above") },
	{ "ui_text_indent",                                TTRC("Indent") },
	{ "ui_text_dedent",                                TTRC("Dedent") },
	{ "ui_text_backspace",                             TTRC("Backspace") },
	{ "ui_text_backspace_word",                        TTRC("Backspace Word") },
	{ "ui_text_backspace_all_to_left",                 TTRC("Backspace all to Left") },
	{ "ui_text_delete",                                TTRC("Delete") },
	{ "ui_text_delete_word",                           TTRC("Delete Word") },
	{ "ui_text_delete_all_to_right",                   TTRC("Delete all to Right") },
	{ "ui_text_caret_left",                            TTRC("Caret Left") },
	{ "ui_text_caret_word_left",                       TTRC("Caret Word Left") },
	{ "ui_text_caret_right",                           TTRC("Caret Right") },
	{ "ui_text_caret_word_right",                      TTRC("Caret Word Right") },
	{ "ui_text_caret_up",                              TTRC("Caret Up") },
	{ "ui_text_caret_down",                            TTRC("Caret Down") },
	{ "ui_text_caret_line_start",                      TTRC("Caret Line Start") },
	{ "ui_text_caret_line_end",                        TTRC("Caret Line End") },
	{ "ui_text_caret_page_up",                         TTRC("Caret Page Up") },
	{ "ui_text_caret_page_down",                       TTRC("Caret Page Down") },
	{ "ui_text_caret_document_start",                  TTRC("Caret Document Start") },
	{ "ui_text_caret_document_end",                    TTRC("Caret Document End") },
	{ "ui_text_caret_add_below",                       TTRC("Caret Add Below") },
	{ "ui_text_caret_add_above",                       TTRC("Caret Add Above") },
	{ "ui_text_scroll_up",                             TTRC("Scroll Up") },
	{ "ui_text_scroll_down",                           TTRC("Scroll Down") },
	{ "ui_text_select_all",                            TTRC("Select All") },
	{ "ui_text_select_word_under_caret",               TTRC("Select Word Under Caret") },
	{ "ui_text_add_selection_for_next_occurrence",     TTRC("Add Selection for Next Occurrence") },
	{ "ui_text_skip_selection_for_next_occurrence",    TTRC("Skip Selection for Next Occurrence") },
	{ "ui_text_clear_carets_and_selection",            TTRC("Clear Carets and Selection") },
	{ "ui_text_toggle_insert_mode",                    TTRC("Toggle Insert Mode") },
	{ "ui_text_submit",                                TTRC("Submit Text") },
	{ "ui_graph_duplicate",                            TTRC("Duplicate Nodes") },
	{ "ui_graph_delete",                               TTRC("Delete Nodes") },
	{ "ui_graph_follow_left",                          TTRC("Follow Input Port Connection") },
	{ "ui_graph_follow_right",                         TTRC("Follow Output Port Connection") },
	{ "ui_filedialog_delete",                          TTRC("Delete") },
	{ "ui_filedialog_up_one_level",                    TTRC("Go Up One Level") },
	{ "ui_filedialog_refresh",                         TTRC("Refresh") },
	{ "ui_filedialog_show_hidden",                     TTRC("Show Hidden") },
	{ "ui_filedialog_find",                            TTRC("Find") },
	{ "ui_filedialog_focus_path",                      TTRC("Focus Path") },
	{ "ui_swap_input_direction",                       TTRC("Swap Input Direction") },
	{ "ui_unicode_start",                              TTRC("Start Unicode Character Input") },
	{ "ui_colorpicker_delete_preset",                  TTRC("ColorPicker: Delete Preset") },
	{ "ui_accessibility_drag_and_drop",                TTRC("Accessibility: Keyboard Drag and Drop") },
	{ "ui_toggle_fullscreen",                          TTRC("Toggle Fullscreen") },
	{ "",                                              ""}
	/* clang-format on */
};

String InputMap::get_builtin_display_name(const String& p_name)
{
	const String name = p_name.get_slicec('.', 0);
	constexpr int len = std_size(_builtin_action_display_names);
	for (int i = 0; i < len; i++) {
		if (_builtin_action_display_names[i].first == name) {
			return _builtin_action_display_names[i].second;
		}
	}

	return p_name;
}

const HashMap<String, List<InputEvent>>& InputMap::get_builtins()
{
	static const HashMap<String, List<InputEvent>> _empty_builtin_map;
	ERR_FAIL_NULL_V(data, _empty_builtin_map);

	HashMap<String, List<InputEvent>>& default_builtin_cache = std::get<1>(*data);

	// Return cache if it has already been built.
	if (default_builtin_cache.size()) {
		return default_builtin_cache;
	}

	List<InputEvent> inputs;
	inputs.push_back(InputEvent::make_key(Key::ENTER));
	inputs.push_back(InputEvent::make_key(Key::KP_ENTER));
	inputs.push_back(InputEvent::make_key(Key::SPACE));
	default_builtin_cache.insert("ui_accept", inputs);

	inputs = List<InputEvent>();
	inputs.push_back(InputEvent::make_joypad_button(JoyButton::Y));
	inputs.push_back(InputEvent::make_key(Key::SPACE));
	default_builtin_cache.insert("ui_select", inputs);

	inputs = List<InputEvent>();
	inputs.push_back(InputEvent::make_key(Key::ESCAPE));
	default_builtin_cache.insert("ui_cancel", inputs);

	inputs = List<InputEvent>();
	inputs.push_back(InputEvent::make_key(Key::ESCAPE));
	default_builtin_cache.insert("ui_close_dialog", inputs);

	inputs = List<InputEvent>();
	inputs.push_back(InputEvent::make_key(Key::W | KeyModifierMask::META));
	inputs.push_back(InputEvent::make_key(Key::ESCAPE));
	default_builtin_cache.insert("ui_close_dialog.macos", inputs);

	inputs = List<InputEvent>();
	inputs.push_back(InputEvent::make_key(Key::TAB));
	default_builtin_cache.insert("ui_focus_next", inputs);

	inputs = List<InputEvent>();
	inputs.push_back(InputEvent::make_key(Key::TAB | KeyModifierMask::SHIFT));
	default_builtin_cache.insert("ui_focus_prev", inputs);

	inputs = List<InputEvent>();
	inputs.push_back(InputEvent::make_key(Key::LEFT));
	inputs.push_back(InputEvent::make_joypad_button(JoyButton::DPAD_LEFT));
	inputs.push_back(InputEvent::make_joypad_motion(JoyAxis::LEFT_X, -1.0));
	default_builtin_cache.insert("ui_left", inputs);

	inputs = List<InputEvent>();
	inputs.push_back(InputEvent::make_key(Key::RIGHT));
	inputs.push_back(InputEvent::make_joypad_button(JoyButton::DPAD_RIGHT));
	inputs.push_back(InputEvent::make_joypad_motion(JoyAxis::LEFT_X, 1.0));
	default_builtin_cache.insert("ui_right", inputs);

	inputs = List<InputEvent>();
	inputs.push_back(InputEvent::make_key(Key::UP));
	inputs.push_back(InputEvent::make_joypad_button(JoyButton::DPAD_UP));
	inputs.push_back(InputEvent::make_joypad_motion(JoyAxis::LEFT_Y, -1.0));
	default_builtin_cache.insert("ui_up", inputs);

	inputs = List<InputEvent>();
	inputs.push_back(InputEvent::make_key(Key::DOWN));
	inputs.push_back(InputEvent::make_joypad_button(JoyButton::DPAD_DOWN));
	inputs.push_back(InputEvent::make_joypad_motion(JoyAxis::LEFT_Y, 1.0));
	default_builtin_cache.insert("ui_down", inputs);

	inputs = List<InputEvent>();
	inputs.push_back(InputEvent::make_key(Key::PAGEUP));
	default_builtin_cache.insert("ui_page_up", inputs);

	inputs = List<InputEvent>();
	inputs.push_back(InputEvent::make_key(Key::PAGEDOWN));
	default_builtin_cache.insert("ui_page_down", inputs);

	inputs = List<InputEvent>();
	inputs.push_back(InputEvent::make_key(Key::HOME));
	default_builtin_cache.insert("ui_home", inputs);

	inputs = List<InputEvent>();
	inputs.push_back(InputEvent::make_key(Key::END));
	default_builtin_cache.insert("ui_end", inputs);

	inputs = List<InputEvent>();
	default_builtin_cache.insert("ui_accessibility_drag_and_drop", inputs);

	// ///// UI basic Shortcuts /////

	inputs = List<InputEvent>();
	inputs.push_back(InputEvent::make_key(Key::X | KeyModifierMask::CMD_OR_CTRL));
	inputs.push_back(InputEvent::make_key(Key::KEY_DELETE | KeyModifierMask::SHIFT));
	default_builtin_cache.insert("ui_cut", inputs);

	inputs = List<InputEvent>();
	inputs.push_back(InputEvent::make_key(Key::C | KeyModifierMask::CMD_OR_CTRL));
	inputs.push_back(InputEvent::make_key(Key::INSERT | KeyModifierMask::CMD_OR_CTRL));
	default_builtin_cache.insert("ui_copy", inputs);

	inputs = List<InputEvent>();
	inputs.push_back(InputEvent::make_key(Key::M | KeyModifierMask::CTRL));
	default_builtin_cache.insert("ui_focus_mode", inputs);

	inputs = List<InputEvent>();
	inputs.push_back(InputEvent::make_key(Key::V | KeyModifierMask::CMD_OR_CTRL));
	inputs.push_back(InputEvent::make_key(Key::INSERT | KeyModifierMask::SHIFT));
	default_builtin_cache.insert("ui_paste", inputs);

	inputs = List<InputEvent>();
	inputs.push_back(InputEvent::make_key(Key::Z | KeyModifierMask::CMD_OR_CTRL));
	default_builtin_cache.insert("ui_undo", inputs);

	inputs = List<InputEvent>();
	inputs.push_back(InputEvent::make_key(
		Key::Z | KeyModifierMask::CMD_OR_CTRL | KeyModifierMask::SHIFT));
	inputs.push_back(InputEvent::make_key(Key::Y | KeyModifierMask::CMD_OR_CTRL));
	default_builtin_cache.insert("ui_redo", inputs);

	// ///// UI Text Input Shortcuts /////
	inputs = List<InputEvent>();
	inputs.push_back(InputEvent::make_key(Key::SPACE | KeyModifierMask::CTRL));
	default_builtin_cache.insert("ui_text_completion_query", inputs);

	inputs = List<InputEvent>();
	inputs.push_back(InputEvent::make_key(Key::TAB));
	inputs.push_back(InputEvent::make_key(Key::ENTER));
	inputs.push_back(InputEvent::make_key(Key::KP_ENTER));
	default_builtin_cache.insert("ui_text_completion_accept", inputs);

	inputs = List<InputEvent>();
	inputs.push_back(InputEvent::make_key(KeyModifierMask::SHIFT | Key::TAB));
	inputs.push_back(InputEvent::make_key(KeyModifierMask::SHIFT | Key::ENTER));
	inputs.push_back(InputEvent::make_key(KeyModifierMask::SHIFT | Key::KP_ENTER));
	default_builtin_cache.insert("ui_text_completion_replace", inputs);

	// Newlines
	inputs = List<InputEvent>();
	inputs.push_back(InputEvent::make_key(Key::ENTER));
	inputs.push_back(InputEvent::make_key(Key::KP_ENTER));
	inputs.push_back(InputEvent::make_key(KeyModifierMask::SHIFT | Key::ENTER));
	inputs.push_back(InputEvent::make_key(KeyModifierMask::SHIFT | Key::KP_ENTER));
	default_builtin_cache.insert("ui_text_newline", inputs);

	inputs = List<InputEvent>();
	inputs.push_back(InputEvent::make_key(Key::ENTER | KeyModifierMask::CMD_OR_CTRL));
	inputs.push_back(InputEvent::make_key(Key::KP_ENTER | KeyModifierMask::CMD_OR_CTRL));
	default_builtin_cache.insert("ui_text_newline_blank", inputs);

	inputs = List<InputEvent>();
	inputs.push_back(InputEvent::make_key(
		Key::ENTER | KeyModifierMask::SHIFT | KeyModifierMask::CMD_OR_CTRL));
	inputs.push_back(InputEvent::make_key(
		Key::KP_ENTER | KeyModifierMask::SHIFT | KeyModifierMask::CMD_OR_CTRL));
	default_builtin_cache.insert("ui_text_newline_above", inputs);

	// Indentation
	inputs = List<InputEvent>();
	inputs.push_back(InputEvent::make_key(Key::TAB));
	default_builtin_cache.insert("ui_text_indent", inputs);

	inputs = List<InputEvent>();
	inputs.push_back(InputEvent::make_key(Key::TAB | KeyModifierMask::SHIFT));
	default_builtin_cache.insert("ui_text_dedent", inputs);

	// Text Backspace and Delete
	inputs = List<InputEvent>();
	inputs.push_back(InputEvent::make_key(Key::BACKSPACE));
	inputs.push_back(InputEvent::make_key(Key::BACKSPACE | KeyModifierMask::SHIFT));
	default_builtin_cache.insert("ui_text_backspace", inputs);

	inputs = List<InputEvent>();
	inputs.push_back(
		InputEvent::make_key(Key::BACKSPACE | KeyModifierMask::CMD_OR_CTRL));
	default_builtin_cache.insert("ui_text_backspace_word", inputs);

	inputs = List<InputEvent>();
	inputs.push_back(InputEvent::make_key(Key::BACKSPACE | KeyModifierMask::ALT));
	default_builtin_cache.insert("ui_text_backspace_word.macos", inputs);

	inputs = List<InputEvent>();
	default_builtin_cache.insert("ui_text_backspace_all_to_left", inputs);

	inputs = List<InputEvent>();
	inputs.push_back(
		InputEvent::make_key(Key::BACKSPACE | KeyModifierMask::CMD_OR_CTRL));
	default_builtin_cache.insert("ui_text_backspace_all_to_left.macos", inputs);

	inputs = List<InputEvent>();
	inputs.push_back(InputEvent::make_key(Key::KEY_DELETE));
	default_builtin_cache.insert("ui_text_delete", inputs);

	inputs = List<InputEvent>();
	inputs.push_back(
		InputEvent::make_key(Key::KEY_DELETE | KeyModifierMask::CMD_OR_CTRL));
	default_builtin_cache.insert("ui_text_delete_word", inputs);

	inputs = List<InputEvent>();
	inputs.push_back(InputEvent::make_key(Key::KEY_DELETE | KeyModifierMask::ALT));
	default_builtin_cache.insert("ui_text_delete_word.macos", inputs);

	inputs = List<InputEvent>();
	default_builtin_cache.insert("ui_text_delete_all_to_right", inputs);

	inputs = List<InputEvent>();
	inputs.push_back(
		InputEvent::make_key(Key::KEY_DELETE | KeyModifierMask::CMD_OR_CTRL));
	default_builtin_cache.insert("ui_text_delete_all_to_right.macos", inputs);

	// Text Caret Movement Left/Right

	inputs = List<InputEvent>();
	inputs.push_back(InputEvent::make_key(Key::LEFT));
	default_builtin_cache.insert("ui_text_caret_left", inputs);

	inputs = List<InputEvent>();
	inputs.push_back(InputEvent::make_key(Key::LEFT | KeyModifierMask::CMD_OR_CTRL));
	default_builtin_cache.insert("ui_text_caret_word_left", inputs);

	inputs = List<InputEvent>();
	inputs.push_back(InputEvent::make_key(Key::LEFT | KeyModifierMask::ALT));
	default_builtin_cache.insert("ui_text_caret_word_left.macos", inputs);

	inputs = List<InputEvent>();
	inputs.push_back(InputEvent::make_key(Key::RIGHT));
	default_builtin_cache.insert("ui_text_caret_right", inputs);

	inputs = List<InputEvent>();
	inputs.push_back(InputEvent::make_key(Key::RIGHT | KeyModifierMask::CMD_OR_CTRL));
	default_builtin_cache.insert("ui_text_caret_word_right", inputs);

	inputs = List<InputEvent>();
	inputs.push_back(InputEvent::make_key(Key::RIGHT | KeyModifierMask::ALT));
	default_builtin_cache.insert("ui_text_caret_word_right.macos", inputs);

	// Text Caret Movement Up/Down

	inputs = List<InputEvent>();
	inputs.push_back(InputEvent::make_key(Key::UP));
	default_builtin_cache.insert("ui_text_caret_up", inputs);

	inputs = List<InputEvent>();
	inputs.push_back(InputEvent::make_key(Key::DOWN));
	default_builtin_cache.insert("ui_text_caret_down", inputs);

	// Text Caret Movement Line Start/End

	inputs = List<InputEvent>();
	inputs.push_back(InputEvent::make_key(Key::HOME));
	default_builtin_cache.insert("ui_text_caret_line_start", inputs);

	inputs = List<InputEvent>();
	inputs.push_back(InputEvent::make_key(Key::A | KeyModifierMask::CTRL));
	inputs.push_back(InputEvent::make_key(Key::LEFT | KeyModifierMask::CMD_OR_CTRL));
	inputs.push_back(InputEvent::make_key(Key::HOME));
	default_builtin_cache.insert("ui_text_caret_line_start.macos", inputs);

	inputs = List<InputEvent>();
	inputs.push_back(InputEvent::make_key(Key::END));
	default_builtin_cache.insert("ui_text_caret_line_end", inputs);

	inputs = List<InputEvent>();
	inputs.push_back(InputEvent::make_key(Key::E | KeyModifierMask::CTRL));
	inputs.push_back(InputEvent::make_key(Key::RIGHT | KeyModifierMask::CMD_OR_CTRL));
	inputs.push_back(InputEvent::make_key(Key::END));
	default_builtin_cache.insert("ui_text_caret_line_end.macos", inputs);

	// Text Caret Movement Page Up/Down

	inputs = List<InputEvent>();
	inputs.push_back(InputEvent::make_key(Key::PAGEUP));
	default_builtin_cache.insert("ui_text_caret_page_up", inputs);

	inputs = List<InputEvent>();
	inputs.push_back(InputEvent::make_key(Key::PAGEDOWN));
	default_builtin_cache.insert("ui_text_caret_page_down", inputs);

	// Text Caret Movement Document Start/End

	inputs = List<InputEvent>();
	inputs.push_back(InputEvent::make_key(Key::HOME | KeyModifierMask::CMD_OR_CTRL));
	default_builtin_cache.insert("ui_text_caret_document_start", inputs);

	inputs = List<InputEvent>();
	inputs.push_back(InputEvent::make_key(Key::UP | KeyModifierMask::CMD_OR_CTRL));
	inputs.push_back(InputEvent::make_key(Key::HOME | KeyModifierMask::CMD_OR_CTRL));
	default_builtin_cache.insert("ui_text_caret_document_start.macos", inputs);

	inputs = List<InputEvent>();
	inputs.push_back(InputEvent::make_key(Key::END | KeyModifierMask::CMD_OR_CTRL));
	default_builtin_cache.insert("ui_text_caret_document_end", inputs);

	inputs = List<InputEvent>();
	inputs.push_back(InputEvent::make_key(Key::DOWN | KeyModifierMask::CMD_OR_CTRL));
	inputs.push_back(InputEvent::make_key(Key::END | KeyModifierMask::CMD_OR_CTRL));
	default_builtin_cache.insert("ui_text_caret_document_end.macos", inputs);

	// Text Caret Addition Below/Above

	inputs = List<InputEvent>();
	inputs.push_back(InputEvent::make_key(
		Key::DOWN | KeyModifierMask::SHIFT | KeyModifierMask::CMD_OR_CTRL));
	default_builtin_cache.insert("ui_text_caret_add_below", inputs);

	inputs = List<InputEvent>();
	inputs.push_back(InputEvent::make_key(
		Key::L | KeyModifierMask::SHIFT | KeyModifierMask::CMD_OR_CTRL));
	default_builtin_cache.insert("ui_text_caret_add_below.macos", inputs);

	inputs = List<InputEvent>();
	inputs.push_back(InputEvent::make_key(
		Key::UP | KeyModifierMask::SHIFT | KeyModifierMask::CMD_OR_CTRL));
	default_builtin_cache.insert("ui_text_caret_add_above", inputs);

	inputs = List<InputEvent>();
	inputs.push_back(InputEvent::make_key(
		Key::O | KeyModifierMask::SHIFT | KeyModifierMask::CMD_OR_CTRL));
	default_builtin_cache.insert("ui_text_caret_add_above.macos", inputs);

	// Text Scrolling

	inputs = List<InputEvent>();
	inputs.push_back(InputEvent::make_key(Key::UP | KeyModifierMask::CMD_OR_CTRL));
	default_builtin_cache.insert("ui_text_scroll_up", inputs);

	inputs = List<InputEvent>();
	inputs.push_back(InputEvent::make_key(
		Key::UP | KeyModifierMask::CMD_OR_CTRL | KeyModifierMask::ALT));
	default_builtin_cache.insert("ui_text_scroll_up.macos", inputs);

	inputs = List<InputEvent>();
	inputs.push_back(InputEvent::make_key(Key::DOWN | KeyModifierMask::CMD_OR_CTRL));
	default_builtin_cache.insert("ui_text_scroll_down", inputs);

	inputs = List<InputEvent>();
	inputs.push_back(InputEvent::make_key(
		Key::DOWN | KeyModifierMask::CMD_OR_CTRL | KeyModifierMask::ALT));
	default_builtin_cache.insert("ui_text_scroll_down.macos", inputs);

	// Text Misc

	inputs = List<InputEvent>();
	inputs.push_back(InputEvent::make_key(Key::A | KeyModifierMask::CMD_OR_CTRL));
	default_builtin_cache.insert("ui_text_select_all", inputs);

	inputs = List<InputEvent>();
	inputs.push_back(InputEvent::make_key(Key::G | KeyModifierMask::ALT));
	default_builtin_cache.insert("ui_text_select_word_under_caret", inputs);

	inputs = List<InputEvent>();
	inputs.push_back(
		InputEvent::make_key(Key::G | KeyModifierMask::CTRL | KeyModifierMask::META));
	default_builtin_cache.insert("ui_text_select_word_under_caret.macos", inputs);

	inputs = List<InputEvent>();
	inputs.push_back(InputEvent::make_key(Key::D | KeyModifierMask::CMD_OR_CTRL));
	default_builtin_cache.insert("ui_text_add_selection_for_next_occurrence", inputs);

	inputs = List<InputEvent>();
	inputs.push_back(InputEvent::make_key(
		Key::D | KeyModifierMask::CMD_OR_CTRL | KeyModifierMask::ALT));
	default_builtin_cache.insert("ui_text_skip_selection_for_next_occurrence", inputs);

	inputs = List<InputEvent>();
	inputs.push_back(InputEvent::make_key(Key::ESCAPE));
	default_builtin_cache.insert("ui_text_clear_carets_and_selection", inputs);

	inputs = List<InputEvent>();
	inputs.push_back(InputEvent::make_key(Key::INSERT));
	default_builtin_cache.insert("ui_text_toggle_insert_mode", inputs);

	inputs = List<InputEvent>();
	inputs.push_back(InputEvent::make_key(Key::MENU));
	default_builtin_cache.insert("ui_menu", inputs);

	inputs = List<InputEvent>();
	inputs.push_back(InputEvent::make_key(Key::ENTER));
	inputs.push_back(InputEvent::make_key(Key::KP_ENTER));
	default_builtin_cache.insert("ui_text_submit", inputs);

	inputs = List<InputEvent>();
	inputs.push_back(
		InputEvent::make_key(Key::U | KeyModifierMask::CTRL | KeyModifierMask::SHIFT));
	default_builtin_cache.insert("ui_unicode_start", inputs);

	// ///// UI Graph Shortcuts /////

	inputs = List<InputEvent>();
	inputs.push_back(InputEvent::make_key(Key::D | KeyModifierMask::CMD_OR_CTRL));
	default_builtin_cache.insert("ui_graph_duplicate", inputs);

	inputs = List<InputEvent>();
	inputs.push_back(InputEvent::make_key(Key::KEY_DELETE));
	default_builtin_cache.insert("ui_graph_delete", inputs);

	inputs = List<InputEvent>();
	inputs.push_back(InputEvent::make_key(Key::LEFT | KeyModifierMask::CMD_OR_CTRL));
	default_builtin_cache.insert("ui_graph_follow_left", inputs);

	inputs = List<InputEvent>();
	inputs.push_back(InputEvent::make_key(Key::LEFT | KeyModifierMask::ALT));
	default_builtin_cache.insert("ui_graph_follow_left.macos", inputs);

	inputs = List<InputEvent>();
	inputs.push_back(InputEvent::make_key(Key::RIGHT | KeyModifierMask::CMD_OR_CTRL));
	default_builtin_cache.insert("ui_graph_follow_right", inputs);

	inputs = List<InputEvent>();
	inputs.push_back(InputEvent::make_key(Key::RIGHT | KeyModifierMask::ALT));
	default_builtin_cache.insert("ui_graph_follow_right.macos", inputs);

	// ///// UI File Dialog Shortcuts /////
	inputs = List<InputEvent>();
	inputs.push_back(InputEvent::make_key(Key::KEY_DELETE));
	default_builtin_cache.insert("ui_filedialog_delete", inputs);

	inputs = List<InputEvent>();
	inputs.push_back(InputEvent::make_key(Key::BACKSPACE));
	default_builtin_cache.insert("ui_filedialog_up_one_level", inputs);

	inputs = List<InputEvent>();
	inputs.push_back(InputEvent::make_key(Key::F5));
	default_builtin_cache.insert("ui_filedialog_refresh", inputs);

	inputs = List<InputEvent>();
	inputs.push_back(InputEvent::make_key(Key::H));
	default_builtin_cache.insert("ui_filedialog_show_hidden", inputs);

	inputs = List<InputEvent>();
	inputs.push_back(InputEvent::make_key(Key::F | KeyModifierMask::CMD_OR_CTRL));
	default_builtin_cache.insert("ui_filedialog_find", inputs);

	inputs = List<InputEvent>();
	// Ctrl + L (matches most Windows/Linux file managers' "focus on path bar" shortcut,
	// plus macOS Safari's "focus on address bar" shortcut).
	inputs.push_back(InputEvent::make_key(Key::L | KeyModifierMask::CMD_OR_CTRL));
	default_builtin_cache.insert("ui_filedialog_focus_path", inputs);

	inputs = List<InputEvent>();
	// Cmd + Shift + G (matches Finder's "Go To" shortcut).
	inputs.push_back(InputEvent::make_key(Key::G | KeyModifierMask::CMD_OR_CTRL));
	inputs.push_back(InputEvent::make_key(Key::L | KeyModifierMask::CMD_OR_CTRL));
	default_builtin_cache.insert("ui_filedialog_focus_path.macos", inputs);

	inputs = List<InputEvent>();
	inputs.push_back(
		InputEvent::make_key(Key::QUOTELEFT | KeyModifierMask::CMD_OR_CTRL));
	default_builtin_cache.insert("ui_swap_input_direction", inputs);

	// ///// UI ColorPicker Shortcuts /////
	inputs = List<InputEvent>();
	inputs.push_back(InputEvent::make_joypad_button(JoyButton::X));
	inputs.push_back(InputEvent::make_key(Key::KEY_DELETE));
	default_builtin_cache.insert("ui_colorpicker_delete_preset", inputs);

	// ///// Miscellaneous Shortcuts /////
	inputs = List<InputEvent>();
	inputs.push_back(InputEvent::make_key(Key::ENTER | KeyModifierMask::ALT));
	default_builtin_cache.insert("ui_toggle_fullscreen", inputs);

	inputs = List<InputEvent>();
	inputs.push_back(
		InputEvent::make_key(Key::F | KeyModifierMask::CTRL | KeyModifierMask::META));
	inputs.push_back(InputEvent::make_key(Key::ENTER | KeyModifierMask::ALT));
	default_builtin_cache.insert("ui_toggle_fullscreen.macos", inputs);

	return default_builtin_cache;
}

const HashMap<String, List<InputEvent>>&
InputMap::get_builtins_with_feature_overrides_applied()
{
	static const HashMap<String, List<InputEvent>> _empty_builtin_map;
	ERR_FAIL_NULL_V(data, _empty_builtin_map);

	HashMap<String, List<InputEvent>>& default_builtin_with_overrides_cache =
		std::get<2>(*data);

	if (default_builtin_with_overrides_cache.size() > 0) {
		return default_builtin_with_overrides_cache;
	}

	const HashMap<String, List<InputEvent>>& builtins = get_builtins();

	// Get a list of all built in inputs which are valid overrides for the OS
	// Key = builtin name (e.g. ui_accept)
	// Value = override/feature names (e.g. macos, if it was defined as "ui_accept.macos" and the
	// platform supports that feature)
	HashMap<String, Vector<String>> builtins_with_overrides;
	for (const KeyValue<String, List<InputEvent>>& E : builtins) {
		String fullname = E.key;

		const String& name = fullname.get_slicec('.', 0);
		String override_for =
			fullname.get_slice_count(".") > 1 ? fullname.get_slicec('.', 1) : String();

		if (!override_for.is_empty() && OS::has_feature(override_for)) {
			builtins_with_overrides[name].push_back(override_for);
		}
	}

	for (const KeyValue<String, List<InputEvent>>& E : builtins) {
		String fullname = E.key;

		const String& name = fullname.get_slicec('.', 0);
		String override_for =
			fullname.get_slice_count(".") > 1 ? fullname.get_slicec('.', 1) : String();

		if (builtins_with_overrides.has(name) && override_for.is_empty()) {
			// Builtin has an override but this particular one is not an override, so skip.
			continue;
		}

		if (!override_for.is_empty() && !OS::has_feature(override_for)) {
			// OS does not support this override - skip.
			continue;
		}

		default_builtin_with_overrides_cache.insert(name, E.value);
	}

	return default_builtin_with_overrides_cache;
}

void InputMap::load_default()
{
	HashMap<String, List<InputEvent>> builtins(get_builtins_with_feature_overrides_applied());

	for (const KeyValue<String, List<InputEvent>>& E : builtins) {
		String name = E.key;
		add_action(name);
		for (const InputEvent& event : E.value) {
			action_add_event(name, event);
		}
	}
}

void InputMap::load_from_project_settings() {}

// shortcut.cpp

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

void Shortcut::set_events(const Vector<InputEvent>& p_events)
{
	events = p_events;
	emit_changed();
}

const Vector<InputEvent>& Shortcut::get_events() const { return events; }

void Shortcut::set_events_list(const List<InputEvent>* p_events)
{
	events.clear();
	if (!p_events) {
		return;
	}
	for (const InputEvent& ie : *p_events) {
		events.push_back(ie);
	}
}

bool Shortcut::matches_event(const InputEvent& p_event) const
{
	if (p_event.type == InputEventType::SHORTCUT && p_event.shortcut == this) {
		return true;
	}

	for (int i = 0; i < events.size(); i++) {
		const InputEvent& ie = events[i];
		if (ie.is_valid() && ie.is_match(p_event)) {
			return true;
		}
	}

	return false;
}

String Shortcut::get_as_text() const
{
	for (int i = 0; i < events.size(); i++) {
		const InputEvent& ie = events[i];
		if (ie.is_valid()) {
			return ie.as_text();
		}
	}

	return "None";
}

Ref<Shortcut> Shortcut::make_from_action(const String& p_action)
{
	InputEvent event = InputEvent::make_action(p_action);

	Ref<Shortcut> shortcut;
	shortcut.instantiate();
	shortcut->set_events({event});
	return shortcut;
}

bool Shortcut::has_valid_event() const
{
	for (int i = 0; i < events.size(); i++) {
		if (events[i].is_valid()) {
			return true;
		}
	}

	return false;
}

bool Shortcut::is_event_array_equal(
	const Vector<InputEvent>& p_event_array1, const Vector<InputEvent>& p_event_array2)
{
	if (p_event_array1.size() != p_event_array2.size()) {
		return false;
	}
	for (int i = 0; i < p_event_array1.size(); i++) {
		if (!p_event_array1[i].is_match(p_event_array2[i], true)) {
			return false;
		}
	}
	return true;
}

// input_event_codec.cpp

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

enum class BoolShift : uint8_t
{
	SHIFT = 0,
	CTRL,
	ALT,
	META,
	ECHO,
	PRESSED,
	DOUBLE_CLICK,
	PEN_INVERTED,
};

inline uint8_t operator<<(uint8_t p_left, BoolShift p_right)
{
	return p_left << static_cast<uint8_t>(p_right);
}

static uint8_t encode_key_modifier_state(const InputEvent& p_event)
{
	uint8_t bools = 0;
	bools |= (uint8_t)p_event.is_shift_pressed() << BoolShift::SHIFT;
	bools |= (uint8_t)p_event.is_ctrl_pressed() << BoolShift::CTRL;
	bools |= (uint8_t)p_event.is_alt_pressed() << BoolShift::ALT;
	bools |= (uint8_t)p_event.is_meta_pressed() << BoolShift::META;
	return bools;
}

static void decode_key_modifier_state(uint8_t p_bools, InputEvent& r_event)
{
	r_event.set_shift_pressed(p_bools & (1 << BoolShift::SHIFT));
	r_event.set_ctrl_pressed(p_bools & (1 << BoolShift::CTRL));
	r_event.set_alt_pressed(p_bools & (1 << BoolShift::ALT));
	r_event.set_meta_pressed(p_bools & (1 << BoolShift::META));
}

static int encode_vector2(const Vector2& p_vector, uint8_t* p_data)
{
	p_data += encode_float(p_vector.x, p_data);
	encode_float(p_vector.y, p_data);
	return sizeof(float) * 2;
}

static const uint8_t* decode_vector2(Vector2& r_vector, const uint8_t* p_data)
{
	r_vector.x = decode_float(p_data);
	p_data += sizeof(float);
	r_vector.y = decode_float(p_data);
	p_data += sizeof(float);
	return p_data;
}

void encode_input_event_key(const InputEvent& p_event, Vector<uint8_t>& r_data)
{
	r_data.resize(19);

	uint8_t* data = r_data.ptrw();
	*data = (uint8_t)InputEventType::KEY;
	data++;
	uint8_t bools = encode_key_modifier_state(p_event);
	bools |= (uint8_t)p_event.key.echo << BoolShift::ECHO;
	bools |= (uint8_t)p_event.is_pressed() << BoolShift::PRESSED;
	*data = bools;
	data++;
	data += encode_uint32((uint32_t)p_event.key.keycode, data);
	data += encode_uint32((uint32_t)p_event.key.physical_keycode, data);
	data += encode_uint32((uint32_t)p_event.key.key_label, data);
	data += encode_uint32(p_event.key.unicode, data);
	*data = (uint8_t)p_event.key.location;
	data++;

	DEV_ASSERT(r_data.size() >= (data - r_data.ptrw()));
}

static Error decode_input_event_key(const Vector<uint8_t>& p_data, InputEvent& r_event)
{
	const uint8_t* data = p_data.ptr();
	DEV_ASSERT(static_cast<InputEventType>(*data) == InputEventType::KEY);
	data++;

	r_event = InputEvent::make_key();
	uint8_t bools = *data;
	data++;
	decode_key_modifier_state(bools, r_event);
	r_event.key.echo = (bools & (1 << BoolShift::ECHO)) != 0;
	r_event.pressed = (bools & (1 << BoolShift::PRESSED)) != 0;

	r_event.key.keycode = (Key)decode_uint32(data);
	data += sizeof(uint32_t);
	r_event.key.physical_keycode = (Key)decode_uint32(data);
	data += sizeof(uint32_t);
	r_event.key.key_label = (Key)decode_uint32(data);
	data += sizeof(uint32_t);
	r_event.key.unicode = (char32_t)decode_uint32(data);
	data += sizeof(uint32_t);
	r_event.key.location = (KeyLocation)*data;

	return OK;
}

void encode_input_event_mouse_button(const InputEvent& p_event, Vector<uint8_t>& r_data)
{
	r_data.resize(12);

	uint8_t* data = r_data.ptrw();
	*data = (uint8_t)InputEventType::MOUSE_BUTTON;
	data++;

	uint8_t bools = encode_key_modifier_state(p_event);
	bools |= (uint8_t)p_event.is_pressed() << BoolShift::PRESSED;
	bools |= (uint8_t)p_event.mouse_button.double_click << BoolShift::DOUBLE_CLICK;
	*data = bools;
	data++;

	*data = (uint8_t)p_event.mouse_button.button_index;
	data++;

	data += encode_vector2(p_event.mouse_button.position, data);
	*data = (uint8_t)p_event.mouse_button.button_mask;
	data++;

	DEV_ASSERT(r_data.size() >= (data - r_data.ptrw()));
}

static Error decode_input_event_mouse_button(const Vector<uint8_t>& p_data, InputEvent& r_event)
{
	const uint8_t* data = p_data.ptr();
	DEV_ASSERT(static_cast<InputEventType>(*data) == InputEventType::MOUSE_BUTTON);
	data++;

	r_event = InputEvent::make_mouse_button();
	uint8_t bools = *data;
	data++;
	decode_key_modifier_state(bools, r_event);
	r_event.pressed = (bools & (1 << BoolShift::PRESSED)) != 0;
	r_event.mouse_button.double_click = (bools & (1 << BoolShift::DOUBLE_CLICK)) != 0;

	r_event.mouse_button.button_index = (MouseButton)*data;
	data++;

	Vector2 pos;
	data = decode_vector2(pos, data);
	r_event.mouse_button.position = pos;
	r_event.mouse_button.global_position = pos;
	r_event.mouse_button.button_mask = (uint32_t)*data;

	return OK;
}

void encode_input_event_mouse_motion(const InputEvent& p_event, Vector<uint8_t>& r_data)
{
	r_data.resize(31);

	uint8_t* data = r_data.ptrw();
	*data = (uint8_t)InputEventType::MOUSE_MOTION;
	data++;

	uint8_t bools = encode_key_modifier_state(p_event);
	bools |= (uint8_t)p_event.mouse_motion.pen_inverted << BoolShift::PEN_INVERTED;
	*data = bools;
	data++;

	data += encode_vector2(p_event.mouse_motion.position, data);
	data += encode_float(p_event.mouse_motion.pressure, data);
	data += encode_vector2(p_event.mouse_motion.tilt, data);
	data += encode_vector2(p_event.mouse_motion.relative, data);
	*data = (uint8_t)p_event.mouse_motion.button_mask;
	data++;

	DEV_ASSERT(r_data.size() >= (data - r_data.ptrw()));
}

static void decode_input_event_mouse_motion(const Vector<uint8_t>& p_data, InputEvent& r_event)
{
	const uint8_t* data = p_data.ptr();
	DEV_ASSERT(static_cast<InputEventType>(*data) == InputEventType::MOUSE_MOTION);
	data++;

	r_event = InputEvent::make_mouse_motion();
	uint8_t bools = *data;
	data++;
	decode_key_modifier_state(bools, r_event);
	r_event.mouse_motion.pen_inverted = (bools & (1 << BoolShift::PEN_INVERTED)) != 0;

	{
		Vector2 pos;
		data = decode_vector2(pos, data);
		r_event.mouse_motion.position = pos;
		r_event.mouse_motion.global_position = pos;
	}
	r_event.mouse_motion.pressure = decode_float(data);
	data += sizeof(float);
	data = decode_vector2(r_event.mouse_motion.tilt, data);
	r_event.mouse_motion.velocity = Input::get_last_mouse_velocity();
	r_event.mouse_motion.screen_velocity = Input::get_last_mouse_screen_velocity();
	{
		Vector2 relative;
		data = decode_vector2(relative, data);
		r_event.mouse_motion.relative = relative;
		r_event.mouse_motion.screen_relative = relative;
	}
	r_event.mouse_motion.button_mask = (uint32_t)*data;
	data++;

	DEV_ASSERT(p_data.size() >= (data - p_data.ptr()));
}

void encode_input_event_joypad_button(const InputEvent& p_event, Vector<uint8_t>& r_data)
{
	r_data.resize(11);

	uint8_t* data = r_data.ptrw();
	*data = (uint8_t)InputEventType::JOY_BUTTON;
	data++;

	uint8_t bools = 0;
	bools |= (uint8_t)p_event.is_pressed() << BoolShift::PRESSED;
	*data = bools;
	data++;

	data += encode_uint64(p_event.device, data);
	*data = (uint8_t)p_event.joy_button.first;
	data++;

	DEV_ASSERT(r_data.size() >= (data - r_data.ptrw()));
}

static void decode_input_event_joypad_button(const Vector<uint8_t>& p_data, InputEvent& r_event)
{
	const uint8_t* data = p_data.ptr();
	DEV_ASSERT(static_cast<InputEventType>(*data) == InputEventType::JOY_BUTTON);
	data++;

	r_event = InputEvent::make_joypad_button();
	uint8_t bools = *data;
	data++;
	r_event.pressed = (bools & (1 << BoolShift::PRESSED)) != 0;
	r_event.device = decode_uint64(data);
	data += sizeof(uint64_t);
	r_event.joy_button.first = (JoyButton)*data;
	data++;

	DEV_ASSERT(p_data.size() >= (data - p_data.ptr()));
}

void encode_input_event_joypad_motion(const InputEvent& p_event, Vector<uint8_t>& r_data)
{
	r_data.resize(14);

	uint8_t* data = r_data.ptrw();
	*data = (uint8_t)InputEventType::JOY_MOTION;
	data++;

	data += encode_uint64(p_event.device, data);
	*data = (uint8_t)p_event.joy_motion.first;
	data++;
	data += encode_float(p_event.joy_motion.second, data);

	DEV_ASSERT(r_data.size() >= (data - r_data.ptrw()));
}

static void decode_input_event_joypad_motion(const Vector<uint8_t>& p_data, InputEvent& r_event)
{
	const uint8_t* data = p_data.ptr();
	DEV_ASSERT(static_cast<InputEventType>(*data) == InputEventType::JOY_MOTION);
	data++;

	int dev = decode_uint64(data);
	data += sizeof(uint64_t);
	JoyAxis axis = (JoyAxis)*data;
	data++;
	float val = decode_float(data);
	data += sizeof(float);

	r_event = InputEvent::make_joypad_motion(axis, val, dev);

	DEV_ASSERT(p_data.size() >= (data - p_data.ptr()));
}

void encode_input_event_gesture_pan(const InputEvent& p_event, Vector<uint8_t>& r_data)
{
	r_data.resize(18);

	uint8_t* data = r_data.ptrw();
	*data = (uint8_t)InputEventType::PAN_GESTURE;
	data++;

	*data = encode_key_modifier_state(p_event);
	data++;
	data += encode_vector2(p_event.gesture.first.first, data);
	data += encode_vector2(p_event.gesture.first.second, data);

	DEV_ASSERT(r_data.size() >= (data - r_data.ptrw()));
}

static void decode_input_event_gesture_pan(const Vector<uint8_t>& p_data, InputEvent& r_event)
{
	const uint8_t* data = p_data.ptr();
	DEV_ASSERT(static_cast<InputEventType>(*data) == InputEventType::PAN_GESTURE);
	data++;

	r_event = InputEvent::make_pan_gesture();
	uint8_t bools = *data;
	data++;
	decode_key_modifier_state(bools, r_event);

	data = decode_vector2(r_event.gesture.first.first, data);
	data = decode_vector2(r_event.gesture.first.second, data);

	DEV_ASSERT(p_data.size() >= (data - p_data.ptr()));
}

void encode_input_event_gesture_magnify(const InputEvent& p_event, Vector<uint8_t>& r_data)
{
	r_data.resize(14);

	uint8_t* data = r_data.ptrw();
	*data = (uint8_t)InputEventType::MAGNIFY_GESTURE;
	data++;

	*data = encode_key_modifier_state(p_event);
	data++;
	data += encode_vector2(p_event.gesture.first.first, data);
	data += encode_float(p_event.gesture.second, data);

	DEV_ASSERT(r_data.size() >= (data - r_data.ptrw()));
}

static void decode_input_event_gesture_magnify(const Vector<uint8_t>& p_data, InputEvent& r_event)
{
	const uint8_t* data = p_data.ptr();
	DEV_ASSERT(static_cast<InputEventType>(*data) == InputEventType::MAGNIFY_GESTURE);
	data++;

	r_event = InputEvent::make_magnify_gesture();
	uint8_t bools = *data;
	data++;
	decode_key_modifier_state(bools, r_event);

	data = decode_vector2(r_event.gesture.first.first, data);
	r_event.gesture.second = decode_float(data);
	data += sizeof(float);

	DEV_ASSERT(p_data.size() >= (data - p_data.ptr()));
}

bool encode_input_event(const InputEvent& p_event, Vector<uint8_t>& r_data)
{
	switch (p_event.type) {
	case InputEventType::KEY:
		encode_input_event_key(p_event, r_data);
		break;
	case InputEventType::MOUSE_BUTTON:
		encode_input_event_mouse_button(p_event, r_data);
		break;
	case InputEventType::MOUSE_MOTION:
		encode_input_event_mouse_motion(p_event, r_data);
		break;
	case InputEventType::JOY_MOTION:
		encode_input_event_joypad_motion(p_event, r_data);
		break;
	case InputEventType::JOY_BUTTON:
		encode_input_event_joypad_button(p_event, r_data);
		break;
	case InputEventType::MAGNIFY_GESTURE:
		encode_input_event_gesture_magnify(p_event, r_data);
		break;
	case InputEventType::PAN_GESTURE:
		encode_input_event_gesture_pan(p_event, r_data);
		break;
	default:
		return false;
	}
	return true;
}

void decode_input_event(const Vector<uint8_t>& p_data, InputEvent& r_event)
{
	const uint8_t* data = p_data.ptr();

	switch (static_cast<InputEventType>(*data)) {
	case InputEventType::KEY:
		decode_input_event_key(p_data, r_event);
		break;
	case InputEventType::MOUSE_BUTTON:
		decode_input_event_mouse_button(p_data, r_event);
		break;
	case InputEventType::MOUSE_MOTION:
		decode_input_event_mouse_motion(p_data, r_event);
		break;
	case InputEventType::JOY_BUTTON:
		decode_input_event_joypad_button(p_data, r_event);
		break;
	case InputEventType::JOY_MOTION:
		decode_input_event_joypad_motion(p_data, r_event);
		break;
	case InputEventType::PAN_GESTURE:
		decode_input_event_gesture_pan(p_data, r_event);
		break;
	case InputEventType::MAGNIFY_GESTURE:
		decode_input_event_gesture_magnify(p_data, r_event);
		break;
	default:
		r_event = InputEvent();
		WARN_PRINT(vformat("Unknown event type %d.", static_cast<int>(*data)));
		break;
	}
}

static const char* _mouse_button_descriptions[9] = {
	TTRC("Left Mouse Button"),
	TTRC("Right Mouse Button"),
	TTRC("Middle Mouse Button"),
	TTRC("Mouse Wheel Up"),
	TTRC("Mouse Wheel Down"),
	TTRC("Mouse Wheel Left"),
	TTRC("Mouse Wheel Right"),
	TTRC("Mouse Thumb Button 1"),
	TTRC("Mouse Thumb Button 2"),
};

static const char* _joy_axis_descriptions[(size_t)JoyAxis::MAX] = {
	TTRC("Left Stick X-Axis, Joystick 0 X-Axis"),
	TTRC("Left Stick Y-Axis, Joystick 0 Y-Axis"),
	TTRC("Right Stick X-Axis, Joystick 1 X-Axis"),
	TTRC("Right Stick Y-Axis, Joystick 1 Y-Axis"),
	TTRC("Joystick 2 X-Axis, Left Trigger, Sony L2, Xbox LT"),
	TTRC("Joystick 2 Y-Axis, Right Trigger, Sony R2, Xbox RT"),
	TTRC("Joystick 3 X-Axis"),
	TTRC("Joystick 3 Y-Axis"),
	TTRC("Joystick 4 X-Axis"),
	TTRC("Joystick 4 Y-Axis"),
};

static const char* _joy_button_descriptions[(size_t)JoyButton::SDL_MAX] = {
	TTRC("Bottom Action, Sony Cross, Xbox A, Nintendo B"),
	TTRC("Right Action, Sony Circle, Xbox B, Nintendo A"),
	TTRC("Left Action, Sony Square, Xbox X, Nintendo Y"),
	TTRC("Top Action, Sony Triangle, Xbox Y, Nintendo X"),
	TTRC("Back, Sony Select, Xbox Back, Nintendo -"),
	TTRC("Guide, Sony PS, Xbox Home"),
	TTRC("Start, Xbox Menu, Nintendo +"),
	TTRC("Left Stick, Sony L3, Xbox L/LS"),
	TTRC("Right Stick, Sony R3, Xbox R/RS"),
	TTRC("Left Shoulder, Sony L1, Xbox LB"),
	TTRC("Right Shoulder, Sony R1, Xbox RB"),
	TTRC("D-pad Up"),
	TTRC("D-pad Down"),
	TTRC("D-pad Left"),
	TTRC("D-pad Right"),
	TTRC("Xbox Share, PS5 Microphone, Nintendo Capture"),
	TTRC("Xbox Paddle 1"),
	TTRC("Xbox Paddle 2"),
	TTRC("Xbox Paddle 3"),
	TTRC("Xbox Paddle 4"),
	TTRC("PS4/5 Touchpad"),
};

InputEvent InputEvent::make_key(Key p_keycode, bool p_physical)
{
	InputEvent ie;
	ie.type = InputEventType::KEY;
	ie.device = DEVICE_ID_KEYBOARD;
	ie.key = KeyData{};

	if (p_keycode == Key::NONE) {
		return ie;
	}

	if (p_physical) {
		ie.key.physical_keycode = p_keycode & KeyModifierMask::CODE_MASK;
	}
	else {
		ie.key.keycode = p_keycode & KeyModifierMask::CODE_MASK;
	}

	char32_t ch = char32_t(p_keycode & KeyModifierMask::CODE_MASK);
	if (ch < 0xd800 || (ch > 0xdfff && ch <= 0x10ffff)) {
		ie.key.unicode = ch;
	}

	if ((p_keycode & KeyModifierMask::SHIFT) != Key::NONE) {
		ie.set_shift_pressed(true);
	}
	if ((p_keycode & KeyModifierMask::ALT) != Key::NONE) {
		ie.set_alt_pressed(true);
	}
	if ((p_keycode & KeyModifierMask::CMD_OR_CTRL) != Key::NONE) {
		ie.set_command_or_control_autoremap(true);
		if ((p_keycode & KeyModifierMask::CTRL) != Key::NONE ||
			(p_keycode & KeyModifierMask::META) != Key::NONE) {
			WARN_PRINT("Invalid Key Modifiers: Command or Control autoremapping is enabled, Meta "
					   "and Control values are ignored!");
		}
	}
	else {
		if ((p_keycode & KeyModifierMask::CTRL) != Key::NONE) {
			ie.set_ctrl_pressed(true);
		}
		if ((p_keycode & KeyModifierMask::META) != Key::NONE) {
			ie.set_meta_pressed(true);
		}
	}

	return ie;
}

InputEvent InputEvent::make_mouse_button()
{
	InputEvent ie;
	ie.type = InputEventType::MOUSE_BUTTON;
	ie.device = DEVICE_ID_MOUSE;
	ie.mouse_button = MouseButtonData{};
	return ie;
}

InputEvent InputEvent::make_mouse_motion()
{
	InputEvent ie;
	ie.type = InputEventType::MOUSE_MOTION;
	ie.device = DEVICE_ID_MOUSE;
	ie.mouse_motion = MouseMotionData{};
	return ie;
}

InputEvent InputEvent::make_joypad_button(JoyButton p_btn_index, int p_device)
{
	InputEvent ie;
	ie.type = InputEventType::JOY_BUTTON;
	ie.device = p_device;
	ie.joy_button = JoypadButtonData{};
	ie.joy_button.first = p_btn_index;
	return ie;
}

InputEvent InputEvent::make_joypad_motion(JoyAxis p_axis, float p_value, int p_device)
{
	InputEvent ie;
	ie.type = InputEventType::JOY_MOTION;
	ie.device = p_device;
	ie.joy_motion = JoypadMotionData{};
	ie.set_joy_axis(p_axis);
	ie.set_joy_axis_value(p_value);
	return ie;
}

InputEvent InputEvent::make_screen_touch()
{
	InputEvent ie;
	ie.type = InputEventType::SCREEN_TOUCH;
	ie.touch = TouchData{};
	return ie;
}

InputEvent InputEvent::make_screen_drag()
{
	InputEvent ie;
	ie.type = InputEventType::SCREEN_DRAG;
	ie.screen_drag = ScreenDragData{};
	return ie;
}

InputEvent InputEvent::make_magnify_gesture()
{
	InputEvent ie;
	ie.type = InputEventType::MAGNIFY_GESTURE;
	ie.gesture = {{Vector2(), Vector2()}, (real_t)1.0};
	return ie;
}

InputEvent InputEvent::make_pan_gesture()
{
	InputEvent ie;
	ie.type = InputEventType::PAN_GESTURE;
	ie.gesture = {{Vector2(), Vector2()}, (real_t)1.0};
	return ie;
}

InputEvent InputEvent::make_midi()
{
	InputEvent ie;
	ie.type = InputEventType::MIDI;
	ie.midi = MIDIData{{{0, MIDIMessage::NONE}, {0, 0}}, {{0, 0}, {0, 0}}};
	return ie;
}

InputEvent InputEvent::make_action(const String& p_action, bool p_pressed, float p_strength)
{
	InputEvent ie;
	ie.type = InputEventType::ACTION;
	ie.pressed = p_pressed;
	ie.action_name = p_action;
	ie.action_strength = CLAMP(p_strength, 0.0f, 1.0f);
	ie.action_event_index = -1;
	return ie;
}

InputEvent InputEvent::make_shortcut(const Shortcut* p_shortcut)
{
	InputEvent ie;
	ie.type = InputEventType::SHORTCUT;
	ie.pressed = true;
	ie.shortcut = p_shortcut;
	return ie;
}

Vector2 InputEvent::get_mouse_position() const
{
	if (type == InputEventType::MOUSE_BUTTON) {
		return mouse_button.position;
	}
	if (type == InputEventType::MOUSE_MOTION) {
		return mouse_motion.position;
	}
	return Vector2();
}

void InputEvent::set_mouse_position(const Vector2& p_pos)
{
	if (type == InputEventType::MOUSE_BUTTON) {
		mouse_button.position = p_pos;
	}
	else if (type == InputEventType::MOUSE_MOTION) {
		mouse_motion.position = p_pos;
	}
}

Vector2 InputEvent::get_mouse_global_position() const
{
	if (type == InputEventType::MOUSE_BUTTON) {
		return mouse_button.global_position;
	}
	if (type == InputEventType::MOUSE_MOTION) {
		return mouse_motion.global_position;
	}
	return Vector2();
}

void InputEvent::set_mouse_global_position(const Vector2& p_global_pos)
{
	if (type == InputEventType::MOUSE_BUTTON) {
		mouse_button.global_position = p_global_pos;
	}
	else if (type == InputEventType::MOUSE_MOTION) {
		mouse_motion.global_position = p_global_pos;
	}
}

uint32_t InputEvent::get_mouse_button_mask() const
{
	if (type == InputEventType::MOUSE_BUTTON) {
		return mouse_button.button_mask;
	}
	if (type == InputEventType::MOUSE_MOTION) {
		return mouse_motion.button_mask;
	}
	return 0;
}

void InputEvent::set_mouse_button_mask(uint32_t p_mask)
{
	if (type == InputEventType::MOUSE_BUTTON) {
		mouse_button.button_mask = p_mask;
	}
	else if (type == InputEventType::MOUSE_MOTION) {
		mouse_motion.button_mask = p_mask;
	}
}

void InputEvent::set_joy_axis(JoyAxis p_axis)
{
	ERR_FAIL_COND(p_axis < JoyAxis::INVALID || p_axis > JoyAxis::MAX);
	joy_motion.first = p_axis;
}

void InputEvent::set_joy_axis_value(float p_value)
{
	joy_motion.second = p_value;
	pressed = Math::abs(p_value) >= InputMap::DEFAULT_TOGGLE_DEADZONE;
}

void InputEvent::set_command_or_control_autoremap(bool p_enabled)
{
	if (is_command_or_control_autoremap() == p_enabled) {
		return;
	}
	if (p_enabled) {
		modifiers.set_flag(KeyModifierMask::CMD_OR_CTRL);
		if (OS::prefer_meta_over_ctrl()) {
			modifiers.clear_flag(KeyModifierMask::CTRL);
			modifiers.set_flag(KeyModifierMask::META);
		}
		else {
			modifiers.set_flag(KeyModifierMask::CTRL);
			modifiers.clear_flag(KeyModifierMask::META);
		}
	}
	else {
		modifiers.clear_flag(KeyModifierMask::CMD_OR_CTRL);
		modifiers.clear_flag(KeyModifierMask::CTRL);
		modifiers.clear_flag(KeyModifierMask::META);
	}
}

bool InputEvent::is_command_or_control_pressed() const
{
	return OS::prefer_meta_over_ctrl() ? is_meta_pressed() : is_ctrl_pressed();
}

void InputEvent::set_shift_pressed(bool p_pressed)
{
	if (p_pressed) {
		modifiers.set_flag(KeyModifierMask::SHIFT);
	}
	else {
		modifiers.clear_flag(KeyModifierMask::SHIFT);
	}
}

void InputEvent::set_alt_pressed(bool p_pressed)
{
	if (p_pressed) {
		modifiers.set_flag(KeyModifierMask::ALT);
	}
	else {
		modifiers.clear_flag(KeyModifierMask::ALT);
	}
}

void InputEvent::set_ctrl_pressed(bool p_pressed)
{
	ERR_FAIL_COND_MSG(is_command_or_control_autoremap(),
		"Command or Control autoremapping is enabled, cannot set Control directly!");
	if (p_pressed) {
		modifiers.set_flag(KeyModifierMask::CTRL);
	}
	else {
		modifiers.clear_flag(KeyModifierMask::CTRL);
	}
}

void InputEvent::set_meta_pressed(bool p_pressed)
{
	ERR_FAIL_COND_MSG(is_command_or_control_autoremap(),
		"Command or Control autoremapping is enabled, cannot set Meta directly!");
	if (p_pressed) {
		modifiers.set_flag(KeyModifierMask::META);
	}
	else {
		modifiers.clear_flag(KeyModifierMask::META);
	}
}

void InputEvent::copy_modifiers_from(const InputEvent& p_event)
{
	modifiers = p_event.modifiers;
}

String InputEvent::modifiers_as_text() const
{
	Vector<String> mod_names;
	if (is_ctrl_pressed()) {
		mod_names.push_back(find_keycode_name(Key::CTRL));
	}
	if (is_alt_pressed()) {
		mod_names.push_back(find_keycode_name(Key::ALT));
	}
	if (is_shift_pressed()) {
		mod_names.push_back(find_keycode_name(Key::SHIFT));
	}
	if (is_meta_pressed()) {
		mod_names.push_back(find_keycode_name(Key::META));
	}
	return mod_names.is_empty() ? String() : String("+").join(mod_names);
}

Key InputEvent::get_keycode_with_modifiers() const
{
	return type == InputEventType::KEY ? (key.keycode | get_modifiers_mask()) : Key::NONE;
}

Key InputEvent::get_physical_keycode_with_modifiers() const
{
	return type == InputEventType::KEY ? (key.physical_keycode | get_modifiers_mask()) : Key::NONE;
}

Key InputEvent::get_key_label_with_modifiers() const
{
	return type == InputEventType::KEY ? (key.key_label | get_modifiers_mask()) : Key::NONE;
}

String InputEvent::as_text_physical_keycode() const
{
	if (type != InputEventType::KEY) {
		return String();
	}
	String kc = (key.physical_keycode != Key::NONE) ? keycode_get_string(key.physical_keycode)
													: "(" + RTR("unset") + ")";
	if (kc.is_empty()) {
		return kc;
	}
	String mods_text = modifiers_as_text();
	return mods_text.is_empty() ? kc : mods_text + "+" + kc;
}

String InputEvent::as_text_keycode() const
{
	if (type != InputEventType::KEY) {
		return String();
	}
	String kc =
		(key.keycode != Key::NONE) ? keycode_get_string(key.keycode) : "(" + RTR("unset") + ")";
	if (kc.is_empty()) {
		return kc;
	}
	String mods_text = modifiers_as_text();
	return mods_text.is_empty() ? kc : mods_text + "+" + kc;
}

String InputEvent::as_text_key_label() const
{
	if (type != InputEventType::KEY) {
		return String();
	}
	String kc =
		(key.key_label != Key::NONE) ? keycode_get_string(key.key_label) : "(" + RTR("unset") + ")";
	if (kc.is_empty()) {
		return kc;
	}
	String mods_text = modifiers_as_text();
	return mods_text.is_empty() ? kc : mods_text + "+" + kc;
}

String InputEvent::as_text_location() const
{
	if (type != InputEventType::KEY) {
		return String();
	}
	switch (key.location) {
	case KeyLocation::LEFT:
		return "left";
	case KeyLocation::RIGHT:
		return "right";
	default:
		return String();
	}
}

bool InputEvent::is_action(const String& p_action, bool p_exact_match) const
{
	return InputMap::event_is_action(*this, p_action, p_exact_match);
}

bool InputEvent::is_action_pressed(
	const String& p_action, bool p_allow_echo, bool p_exact_match) const
{
	bool pressed_state = false;
	bool valid = InputMap::event_get_action_status(
		*this, p_action, p_exact_match, &pressed_state, nullptr, nullptr);
	return valid && pressed_state && (p_allow_echo || !is_echo());
}

bool InputEvent::is_action_released(const String& p_action, bool p_exact_match) const
{
	bool pressed_state = false;
	bool valid = InputMap::event_get_action_status(
		*this, p_action, p_exact_match, &pressed_state, nullptr, nullptr);
	return valid && !pressed_state;
}

bool InputEvent::is_action_just_pressed_or_echo(
	const String& p_action, bool p_exact_match) const
{
	return is_action(p_action, p_exact_match) &&
		   (is_echo() || Input::is_action_just_pressed_by_event(p_action, *this, p_exact_match));
}

float InputEvent::get_action_strength(const String& p_action, bool p_exact_match) const
{
	float strength = 0.0f;
	bool valid = InputMap::event_get_action_status(
		*this, p_action, p_exact_match, nullptr, &strength, nullptr);
	return valid ? strength : 0.0f;
}

float InputEvent::get_action_raw_strength(const String& p_action, bool p_exact_match) const
{
	float raw_strength = 0.0f;
	bool valid = InputMap::event_get_action_status(
		*this, p_action, p_exact_match, nullptr, nullptr, &raw_strength);
	return valid ? raw_strength : 0.0f;
}

bool InputEvent::is_action_type() const
{
	switch (type) {
	case InputEventType::KEY:
	case InputEventType::MOUSE_BUTTON:
	case InputEventType::JOY_BUTTON:
	case InputEventType::JOY_MOTION:
	case InputEventType::ACTION:
		return true;
	default:
		return false;
	}
}

bool InputEvent::action_match(const InputEvent& p_event, bool p_exact_match, float p_deadzone,
	bool* r_pressed, float* r_strength, float* r_raw_strength) const
{
	if (type != p_event.type) {
		return false;
	}

	switch (type) {
	case InputEventType::KEY: {
		bool match = false;
		if (key.keycode == Key::NONE && key.physical_keycode == Key::NONE &&
			key.key_label != Key::NONE) {
			match = (key.key_label == p_event.key.key_label);
		}
		else if (key.keycode != Key::NONE) {
			match = (key.keycode == p_event.key.keycode);
		}
		else if (key.physical_keycode != Key::NONE) {
			match = (key.physical_keycode == p_event.key.physical_keycode);
			if (key.location != KeyLocation::UNSPECIFIED) {
				match &= (key.location == p_event.key.location);
			}
		}

		uint32_t action_mask = get_modifiers_mask();
		uint32_t key_mask = p_event.get_modifiers_mask();
		if (p_event.is_pressed()) {
			match &= ((action_mask & key_mask) == action_mask);
		}
		if (p_exact_match) {
			match &= (action_mask == key_mask);
		}
		if (match) {
			bool key_pressed = p_event.is_pressed();
			if (r_pressed) {
				*r_pressed = key_pressed;
			}
			float strength = key_pressed ? 1.0f : 0.0f;
			if (r_strength) {
				*r_strength = strength;
			}
			if (r_raw_strength) {
				*r_raw_strength = strength;
			}
		}
		return match;
	}

	case InputEventType::MOUSE_BUTTON: {
		bool match = (mouse_button.button_index == p_event.mouse_button.button_index);
		uint32_t action_mask = get_modifiers_mask();
		uint32_t btn_mask = p_event.get_modifiers_mask();
		if (p_event.is_pressed()) {
			match &= ((action_mask & btn_mask) == action_mask);
		}
		if (p_exact_match) {
			match &= (action_mask == btn_mask);
		}
		if (match) {
			bool mb_pressed = p_event.is_pressed();
			if (r_pressed) {
				*r_pressed = mb_pressed;
			}
			float strength = mb_pressed ? 1.0f : 0.0f;
			if (r_strength) {
				*r_strength = strength;
			}
			if (r_raw_strength) {
				*r_raw_strength = strength;
			}
		}
		return match;
	}

	case InputEventType::JOY_MOTION: {
		bool match = (joy_motion.first == p_event.joy_motion.first);
		if (p_exact_match) {
			match &= ((joy_motion.second < 0) == (p_event.joy_motion.second < 0));
		}
		if (match) {
			float jm_abs = Math::abs(p_event.joy_motion.second);
			bool same_direction =
				(((joy_motion.second < 0) == (p_event.joy_motion.second < 0)) ||
					p_event.joy_motion.second == 0);
			bool pressed_state = same_direction && jm_abs >= p_deadzone;
			if (r_pressed) {
				*r_pressed = pressed_state;
			}
			if (r_strength) {
				if (pressed_state) {
					*r_strength = (p_deadzone == 1.0f)
									  ? 1.0f
									  : CLAMP(Math::inverse_lerp(p_deadzone, 1.0f, jm_abs), 0.0f,
											1.0f);
				}
				else {
					*r_strength = 0.0f;
				}
			}
			if (r_raw_strength) {
				*r_raw_strength = same_direction ? jm_abs : 0.0f;
			}
		}
		return match;
	}

	case InputEventType::JOY_BUTTON: {
		bool match = (joy_button.first == p_event.joy_button.first);
		if (match) {
			bool jb_pressed = p_event.is_pressed();
			if (r_pressed) {
				*r_pressed = jb_pressed;
			}
			float strength = jb_pressed ? 1.0f : 0.0f;
			if (r_strength) {
				*r_strength = strength;
			}
			if (r_raw_strength) {
				*r_raw_strength = strength;
			}
		}
		return match;
	}

	case InputEventType::ACTION: {
		bool match = (action_name == p_event.action_name);
		if (match) {
			bool act_pressed = p_event.is_pressed();
			if (r_pressed) {
				*r_pressed = act_pressed;
			}
			float act_strength = act_pressed ? 1.0f : 0.0f;
			if (r_strength) {
				*r_strength = act_strength;
			}
			if (r_raw_strength) {
				*r_raw_strength = act_strength;
			}
		}
		return match;
	}

	default:
		return false;
	}
}

bool InputEvent::is_match(const InputEvent& p_event, bool p_exact_match) const
{
	if (type == InputEventType::ACTION) {
		return p_event.is_valid() && p_event.is_action(action_name, p_exact_match);
	}
	if (type != p_event.type) {
		return false;
	}

	switch (type) {
	case InputEventType::KEY:
		if (key.keycode == Key::NONE && key.physical_keycode == Key::NONE &&
			key.key_label != Key::NONE) {
			return (key.key_label == p_event.key.key_label) &&
				   (!p_exact_match || get_modifiers_mask() == p_event.get_modifiers_mask());
		}
		else if (key.keycode != Key::NONE) {
			return (key.keycode == p_event.key.keycode) &&
				   (!p_exact_match || get_modifiers_mask() == p_event.get_modifiers_mask());
		}
		else if (key.physical_keycode != Key::NONE) {
			if (key.location != KeyLocation::UNSPECIFIED && key.location != p_event.key.location) {
				return false;
			}
			return (key.physical_keycode == p_event.key.physical_keycode) &&
				   (!p_exact_match || get_modifiers_mask() == p_event.get_modifiers_mask());
		}
		return false;

	case InputEventType::MOUSE_BUTTON:
		return (mouse_button.button_index == p_event.mouse_button.button_index) &&
			   (!p_exact_match || get_modifiers_mask() == p_event.get_modifiers_mask());

	case InputEventType::JOY_MOTION:
		return (joy_motion.first == p_event.joy_motion.first) &&
			   (!p_exact_match || ((joy_motion.second < 0) == (p_event.joy_motion.second < 0)));

	case InputEventType::JOY_BUTTON:
		return joy_button.first == p_event.joy_button.first;

	default:
		return false;
	}
}

InputEvent InputEvent::xformed_by(const Transform2D& p_xform, const Vector2& p_local_ofs) const
{
	InputEvent ev = *this;
	switch (type) {
	case InputEventType::MOUSE_BUTTON:
		ev.mouse_button.position = p_xform.xform(mouse_button.position + p_local_ofs);
		break;
	case InputEventType::MOUSE_MOTION:
		ev.mouse_motion.position = p_xform.xform(mouse_motion.position + p_local_ofs);
		ev.mouse_motion.relative = p_xform.basis_xform(mouse_motion.relative);
		ev.mouse_motion.velocity = p_xform.basis_xform(mouse_motion.velocity);
		break;
	case InputEventType::SCREEN_TOUCH:
		ev.touch.first.second = p_xform.xform(touch.first.second + p_local_ofs);
		break;
	case InputEventType::SCREEN_DRAG:
		ev.screen_drag.first.first.second = p_xform.xform(screen_drag.first.first.second + p_local_ofs);
		ev.screen_drag.first.second.first = p_xform.basis_xform(screen_drag.first.second.first);
		ev.screen_drag.second.first.first = p_xform.basis_xform(screen_drag.second.first.first);
		break;
	case InputEventType::MAGNIFY_GESTURE:
	case InputEventType::PAN_GESTURE:
		ev.gesture.first.first = p_xform.xform(gesture.first.first + p_local_ofs);
		break;
	default:
		break;
	}
	return ev;
}

bool InputEvent::accumulate(const InputEvent& p_event)
{
	if (type != p_event.type) {
		return false;
	}

	if (type == InputEventType::MOUSE_MOTION) {
		if (window_id != p_event.window_id || is_canceled() != p_event.is_canceled() ||
			is_pressed() != p_event.is_pressed() ||
			mouse_motion.button_mask != p_event.mouse_motion.button_mask ||
			get_modifiers_mask() != p_event.get_modifiers_mask()) {
			return false;
		}
		mouse_motion.position = p_event.mouse_motion.position;
		mouse_motion.global_position = p_event.mouse_motion.global_position;
		mouse_motion.velocity = p_event.mouse_motion.velocity;
		mouse_motion.screen_velocity = p_event.mouse_motion.screen_velocity;
		mouse_motion.relative += p_event.mouse_motion.relative;
		mouse_motion.screen_relative += p_event.mouse_motion.screen_relative;
		return true;
	}

	if (type == InputEventType::SCREEN_DRAG) {
		if (screen_drag.first.first.first != p_event.screen_drag.first.first.first) {
			return false;
		}
		screen_drag.first.first.second = p_event.screen_drag.first.first.second;
		screen_drag.second.first.first = p_event.screen_drag.second.first.first;
		screen_drag.second.first.second = p_event.screen_drag.second.first.second;
		screen_drag.first.second.first += p_event.screen_drag.first.second.first;
		screen_drag.first.second.second += p_event.screen_drag.first.second.second;
		return true;
	}

	return false;
}

String InputEvent::as_text() const
{
	switch (type) {
	case InputEventType::KEY: {
		String kc;
		if (key.keycode == Key::NONE && key.physical_keycode == Key::NONE &&
			key.key_label != Key::NONE) {
			kc = keycode_get_string(key.key_label) + " - Unicode";
		}
		else if (key.keycode != Key::NONE) {
			kc = keycode_get_string(key.keycode);
		}
		else if (key.physical_keycode != Key::NONE) {
			kc = keycode_get_string(key.physical_keycode);
			if ((key.physical_keycode & Key::SPECIAL) != Key::SPECIAL) {
				kc += " - " + RTR("Physical");
			}
		}
		else {
			kc = "(" + RTR("unset") + ")";
		}
		if (kc.is_empty()) {
			return kc;
		}
		String mods_text = modifiers_as_text();
		return mods_text.is_empty() ? kc : mods_text + "+" + kc;
	}

	case InputEventType::MOUSE_BUTTON: {
		String mods_text = modifiers_as_text();
		String full_string = mods_text.is_empty() ? "" : mods_text + "+";
		MouseButton idx = mouse_button.button_index;
		switch (idx) {
		case MouseButton::LEFT:
		case MouseButton::RIGHT:
		case MouseButton::MIDDLE:
		case MouseButton::WHEEL_UP:
		case MouseButton::WHEEL_DOWN:
		case MouseButton::WHEEL_LEFT:
		case MouseButton::WHEEL_RIGHT:
		case MouseButton::MB_XBUTTON1:
		case MouseButton::MB_XBUTTON2:
			full_string += RTR(_mouse_button_descriptions[(size_t)idx - 1]);
			break;
		default:
			full_string += RTR("Button") + " #" + itos((int64_t)idx);
			break;
		}
		if (mouse_button.double_click) {
			full_string += " (" + RTR("Double Click") + ")";
		}
		return full_string;
	}

	case InputEventType::MOUSE_MOTION:
		return vformat(RTR("Mouse motion at position (%s) with velocity (%s)"),
			String(mouse_motion.position), String(mouse_motion.velocity));

	case InputEventType::JOY_MOTION: {
		String desc = joy_motion.first < JoyAxis::MAX
						  ? TTRGET(_joy_axis_descriptions[(size_t)joy_motion.first])
						  : RTR("Unknown Joypad Axis");
		return vformat(RTR("Joypad Motion on Axis %d (%s) with Value %.2f"), joy_motion.first, desc,
			joy_motion.second);
	}

	case InputEventType::JOY_BUTTON: {
		String text = vformat(RTR("Joypad Button %d"), (int64_t)joy_button.first);
		if (joy_button.first > JoyButton::INVALID &&
			joy_button.first < JoyButton::SDL_MAX) {
			text +=
				vformat(" (%s)", TTRGET(_joy_button_descriptions[(size_t)joy_button.first]));
		}
		if (joy_button.second != 0) {
			text += ", " + RTR("Pressure:") + " " + String(joy_button.second);
		}
		return text;
	}

	case InputEventType::SCREEN_TOUCH: {
		String status = canceled ? RTR("canceled") : (pressed ? RTR("touched") : RTR("released"));
		return vformat(RTR("Screen %s at (%s) with %s touch points"), status,
			String(touch.first.second), itos(touch.first.first));
	}

	case InputEventType::SCREEN_DRAG:
		return vformat(
			RTR("Screen dragged with %s touch points at position (%s) with velocity of (%s)"),
			itos(screen_drag.first.first.first), String(screen_drag.first.first.second), String(screen_drag.second.first.first));

	case InputEventType::ACTION: {
		const List<InputEvent>* events = InputMap::action_get_events(action_name);
		if (!events) {
			return String();
		}
		for (const InputEvent& E : *events) {
			if (E.is_valid()) {
				return E.as_text();
			}
		}
		return String();
	}

	case InputEventType::MAGNIFY_GESTURE:
		return vformat(RTR("Magnify Gesture at (%s) with factor %s"), String(gesture.first.first),
			rtos(gesture.second));

	case InputEventType::PAN_GESTURE:
		return vformat(RTR("Pan Gesture at (%s) with delta (%s)"), String(gesture.first.first),
			String(gesture.first.second));

	case InputEventType::MIDI:
		return vformat(RTR("MIDI Input on Channel=%s Message=%s"), itos(midi.first.first.first),
			itos((int64_t)midi.first.first.second));

	case InputEventType::SHORTCUT:
		ERR_FAIL_NULL_V(shortcut, "None");
		return vformat(RTR("Input Event with Shortcut=%s"), shortcut->get_as_text());

	default:
		return String();
	}
}

String InputEvent::to_string() const { return as_text(); }

#include <cstdarg>
#include <cstdio>
#include "core/version_generated.gen.h"

#ifdef MINGW_ENABLED
#define MINGW_STDTHREAD_REDUNDANCY_WARNING
#include <thirdparty/mingw-std-threads/mingw.thread.h>
#define THREADING_NAMESPACE mingw_stdthread
#else
#include <thread>
#define THREADING_NAMESPACE std
#endif

bool OS::prefer_meta_over_ctrl()
{
#if defined(MACOS_ENABLED) || defined(APPLE_EMBEDDED_ENABLED)
	return true;
#elif defined(WEB_ENABLED)
	return has_feature("web_macos") || has_feature("web_ios");
#else
	return false;
#endif
}

void OS::delete_main_loop() { MainLoop::clear(); }

uint64_t OS::get_ticks_msec() { return get_ticks_usec() / 1000ULL; }

double OS::get_unix_time() { return 0; }

void OS::_set_logger(CompositeLogger* p_logger)
{
	if (_logger) {
		memdelete(_logger);
	}
	_logger = p_logger;
}

void OS::add_logger(Logger* p_logger)
{
	if (!_logger) {
		Vector<Logger*> loggers;
		loggers.push_back(p_logger);
		_logger = memnew(CompositeLogger(loggers));
	}
	else {
		_logger->add_logger(p_logger);
	}
}

String OS::get_identifier() { return get_name().to_lower(); }

void OS::print(const char* p_format, ...)
{
	if (!_stdout_enabled) {
		return;
	}

	va_list argp;
	va_start(argp, p_format);

	if (_logger) {
		_logger->logv(p_format, argp, false);
	}

	va_end(argp);
}

void OS::print_rich(const char* p_format, ...)
{
	if (!_stdout_enabled) {
		return;
	}

	va_list argp;
	va_start(argp, p_format);

	if (_logger) {
		_logger->logv(p_format, argp, false);
	}

	va_end(argp);
}

void OS::printerr(const char* p_format, ...)
{
	if (!_stderr_enabled) {
		return;
	}

	va_list argp;
	va_start(argp, p_format);

	if (_logger) {
		_logger->logv(p_format, argp, true);
	}

	va_end(argp);
}

void OS::alert(const String& p_alert, const String& p_title)
{
	fprintf(stderr, "%s: %s\n", p_title.utf8().get_data(), p_alert.utf8().get_data());
}

void OS::set_low_processor_usage_mode(bool p_enabled) { low_processor_usage_mode = p_enabled; }

bool OS::is_in_low_processor_usage_mode() { return low_processor_usage_mode; }

void OS::set_low_processor_usage_mode_sleep_usec(int p_usec)
{
	low_processor_usage_mode_sleep_usec = p_usec;
}

int OS::get_low_processor_usage_mode_sleep_usec()
{
	return low_processor_usage_mode_sleep_usec;
}

void OS::set_delta_smoothing(bool p_enabled) { _delta_smoothing_enabled = p_enabled; }

bool OS::is_delta_smoothing_enabled() { return _delta_smoothing_enabled; }

String OS::get_executable_path() { return _execpath; }

int OS::get_process_id() { return -1; }

bool OS::is_stdout_verbose() { return _verbose_stdout; }

bool OS::is_stdout_debug_enabled() { return _debug_stdout; }

bool OS::is_stdout_enabled() { return _stdout_enabled; }

bool OS::is_stderr_enabled() { return _stderr_enabled; }

void OS::set_stdout_enabled(bool p_enabled) { _stdout_enabled = p_enabled; }

void OS::set_stderr_enabled(bool p_enabled) { _stderr_enabled = p_enabled; }

String OS::multibyte_to_string(const String& p_encoding, const PackedByteArray& p_array)
{
	return String();
}

PackedByteArray OS::string_to_multibyte(const String& p_encoding, const String& p_string)
{
	return PackedByteArray();
}

int OS::get_exit_code() { return _exit_code; }

void OS::set_exit_code(int p_code) { _exit_code = p_code; }

String OS::get_locale() { return "en"; }

// Non-virtual helper to extract the 2 or 3-letter language code from
// `get_locale()` in a way that's consistent for all platforms.
String OS::get_locale_language() { return get_locale().left(3).remove_char('_'); }

// Embedded PCK offset.
uint64_t OS::get_embedded_pck_offset() { return 0; }

// Default boot screen rect scale mode is "Keep Aspect Centered"
Rect2 OS::calculate_boot_screen_rect(const Size2& p_window_size, const Size2& p_imgrect_size)
{
	Rect2 screenrect;
	if (p_window_size.width > p_window_size.height) {
		// Scale horizontally.
		screenrect.size.y = p_window_size.height;
		screenrect.size.x = p_imgrect_size.x * p_window_size.height / p_imgrect_size.y;
		screenrect.position.x = (p_window_size.width - screenrect.size.x) / 2;
	}
	else {
		// Scale vertically.
		screenrect.size.x = p_window_size.width;
		screenrect.size.y = p_imgrect_size.y * p_window_size.width / p_imgrect_size.x;
		screenrect.position.y = (p_window_size.height - screenrect.size.y) / 2;
	}
	return screenrect;
}

// Helper function to ensure that a dir name/path will be valid on the OS
String OS::get_safe_dir_name(const String& p_dir_name, bool p_allow_paths)
{
	String safe_dir_name = p_dir_name;
	Vector<String> invalid_chars = String(": * ? \" < > |").split(" ");
	if (p_allow_paths) {
		// Dir separators are allowed, but disallow ".." to avoid going up the filesystem
		invalid_chars.push_back("..");
		safe_dir_name = safe_dir_name.replace_char('\\', '/').replace("//", "/").strip_edges();
	}
	else {
		invalid_chars.push_back("/");
		invalid_chars.push_back("\\");
		safe_dir_name = safe_dir_name.strip_edges();

		// These directory names are invalid.
		if (safe_dir_name == ".") {
			safe_dir_name = "dot";
		}
		else if (safe_dir_name == "..") {
			safe_dir_name = "twodots";
		}
	}

	for (int i = 0; i < invalid_chars.size(); i++) {
		safe_dir_name = safe_dir_name.replace(invalid_chars[i], "-");
	}

	// Trim trailing periods from the returned value as it's not valid for folder names on Windows.
	// This check is still applied on non-Windows platforms so the returned value is consistent
	// across platforms.
	return safe_dir_name.rstrip(".");
}

// Path to data, config, cache, etc. OS-specific folders

// Get properly capitalized engine name for system paths
String OS::get_godot_dir_name()
{
	// Default to lowercase, so only override when different case is needed
	return String(VLTR_VERSION_SHORT_NAME).to_lower();
}

// OS equivalent of XDG_DATA_HOME
String OS::get_data_path() { return "."; }

// OS equivalent of XDG_CONFIG_HOME
String OS::get_config_path() { return "."; }

// OS equivalent of XDG_CACHE_HOME
String OS::get_cache_path() { return "."; }

String OS::get_temp_path() { return "."; }

// Path to macOS .app bundle resources
String OS::get_bundle_resource_dir() { return "."; }

// Path to macOS .app bundle embedded icon (.icns file).
String OS::get_bundle_icon_path() { return String(); }

// Name of macOS .app bundle embedded icon (Liquid Glass asset name).
String OS::get_bundle_icon_name() { return String(); }

// OS specific path for user://
String OS::get_user_data_dir(const String& p_user_dir) { return "."; }

// Absolute path to res://
String OS::get_resource_dir()
{
	return ProjectSettings::get_resource_path();
}

// Access system-specific dirs like Documents, Downloads, etc.
String OS::get_system_dir(SystemDir p_dir, bool p_shared_storage) { return "."; }

String OS::expand_path(const String& p_path) { return p_path; }

void OS::create_lock_file()
{
	if (Engine::is_recovery_mode_hint()) {
		return;
	}

	String lock_file_path = get_user_data_dir().path_join(".recovery_mode_lock");
	Ref<FileAccess> lock_file = FileAccess::open(lock_file_path, FileAccess::WRITE);
	if (lock_file.is_valid()) {
		lock_file->close();
	}
}

void OS::remove_lock_file()
{
	String lock_file_path = get_user_data_dir().path_join(".recovery_mode_lock");
	DirAccess::remove_absolute(lock_file_path);
}

#if !defined(LINUXBSD_ENABLED)
Error OS::shell_open(const String& p_uri) { return ERR_UNAVAILABLE; }
#endif

Error OS::shell_show_in_file_manager(String p_path, bool p_open_folder)
{
	p_path = p_path.trim_prefix("file://");

	if (!DirAccess::dir_exists_absolute(p_path)) {
		p_path = p_path.get_base_dir();
	}

	p_path = String("file://") + p_path;

	return shell_open(p_path);
}

// implement these with the canvas?

uint64_t OS::get_static_memory_usage() { return Memory::get_mem_usage(); }

uint64_t OS::get_static_memory_peak_usage() { return Memory::get_mem_max_usage(); }

#if !defined(LINUXBSD_ENABLED)
Error OS::set_cwd(const String& p_cwd) { return ERR_CANT_OPEN; }

String OS::get_cwd() { return "."; }
#endif

void OS::yield() {}

void OS::ensure_user_data_dir()
{
	String dd = get_user_data_dir();
	if (DirAccess::exists(dd)) {
		return;
	}

	Ref<DirAccess> da = DirAccess::create(DirAccess::ACCESS_FILESYSTEM);
	Error err = da->make_dir_recursive(dd);
	ERR_FAIL_COND_MSG(err != OK, vformat("Error attempting to create data dir: %s.", dd));
}

String OS::get_model_name() { return "GenericDevice"; }

void OS::set_cmdline(
	const char* p_execpath, const List<String>& p_args, const List<String>& p_user_args)
{
	_execpath = String::utf8(p_execpath);
	_cmdline = p_args;
	_user_args = p_user_args;
}

String OS::get_unique_id() { return ""; }

int OS::get_processor_count() { return THREADING_NAMESPACE::thread::hardware_concurrency(); }

String OS::get_processor_name() { return ""; }

void OS::set_has_server_feature_callback(HasServerFeatureCallback p_callback)
{
	has_server_feature_callback = p_callback;
}

bool OS::has_feature(const String& p_feature)
{
	// Feature tags are always lowercase for consistency.
	if (p_feature == get_identifier()) {
		return true;
	}

	if (p_feature == "movie") {
		return _writing_movie;
	}

#ifdef DEBUG_ENABLED
	if (p_feature == "debug") {
		return true;
	}
#endif // DEBUG_ENABLED

#ifdef TOOLS_ENABLED
	if (p_feature == "editor") {
		return true;
	}
	if (p_feature == "editor_hint") {
		return _in_editor;
	}
	else if (p_feature == "editor_runtime") {
		return !_in_editor;
	}
	else if (p_feature == "embedded_in_editor") {
		return _embedded_in_editor;
	}
#else
	if (p_feature == "template") {
		return true;
	}
#ifdef DEBUG_ENABLED
	if (p_feature == "template_debug") {
		return true;
	}
#else
	if (p_feature == "template_release" || p_feature == "release") {
		return true;
	}
#endif // DEBUG_ENABLED
#endif // TOOLS_ENABLED

#ifdef REAL_T_IS_DOUBLE
	if (p_feature == "double") {
		return true;
	}
#else
	if (p_feature == "single") {
		return true;
	}
#endif // REAL_T_IS_DOUBLE

	if (sizeof(void*) == 8 && p_feature == "64") {
		return true;
	}
	if (sizeof(void*) == 4 && p_feature == "32") {
		return true;
	}
#if defined(__x86_64) || defined(__x86_64__) || defined(__amd64__) || defined(__i386) ||           \
	defined(__i386__) || defined(_M_IX86) || defined(_M_X64)
#if defined(__x86_64) || defined(__x86_64__) || defined(__amd64__) || defined(_M_X64)
#if defined(MACOS_ENABLED)
	if (p_feature == "universal") {
		return true;
	}
#endif
	if (p_feature == "x86_64") {
		return true;
	}
#elif defined(__i386) || defined(__i386__) || defined(_M_IX86)
	if (p_feature == "x86_32") {
		return true;
	}
#endif
	if (p_feature == "x86") {
		return true;
	}
#elif defined(__arm__) || defined(__aarch64__) || defined(_M_ARM) || defined(_M_ARM64)
#if defined(__aarch64__) || defined(_M_ARM64)
#if defined(MACOS_ENABLED)
	if (p_feature == "universal") {
		return true;
	}
#endif
	if (p_feature == "arm64") {
		return true;
	}
#elif defined(__arm__) || defined(_M_ARM)
	if (p_feature == "arm32") {
		return true;
	}
#endif
#if defined(__ARM_ARCH_7A__)
	if (p_feature == "armv7a" || p_feature == "armv7") {
		return true;
	}
#endif
#if defined(__ARM_ARCH_7S__)
	if (p_feature == "armv7s" || p_feature == "armv7") {
		return true;
	}
#endif
	if (p_feature == "arm") {
		return true;
	}
#elif defined(__riscv)
#if __riscv_xlen == 8
	if (p_feature == "rv64") {
		return true;
	}
#endif
	if (p_feature == "riscv") {
		return true;
	}
#elif defined(__powerpc__)
#if defined(__powerpc64__)
	if (p_feature == "ppc64") {
		return true;
	}
#endif
	if (p_feature == "ppc") {
		return true;
	}
#elif defined(__wasm__)
#if defined(__wasm64__)
	if (p_feature == "wasm64") {
		return true;
	}
#elif defined(__wasm32__)
	if (p_feature == "wasm32") {
		return true;
	}
#endif
	if (p_feature == "wasm") {
		return true;
	}
#elif defined(__loongarch64)
	if (p_feature == "loongarch64") {
		return true;
	}
#endif

#if defined(IOS_SIMULATOR) || defined(VISIONOS_SIMULATOR)
	if (p_feature == "simulator") {
		return true;
	}
#endif

	if (p_feature == "threads") {
#ifdef THREADS_ENABLED
		return true;
#else
		return false;
#endif
	}
	if (p_feature == "nothreads") {
#ifdef THREADS_ENABLED
		return false;
#else
		return true;
#endif
	}

	if (_check_internal_feature_support(p_feature)) {
		return true;
	}

	if (has_server_feature_callback && has_server_feature_callback(p_feature)) {
		return true;
	}

	if (ProjectSettings::has_custom_feature(p_feature)) {
		return true;
	}

	return false;
}

bool OS::is_sandboxed() { return false; }

void OS::set_restart_on_exit(bool p_restart, const List<String>& p_restart_arguments)
{
	restart_on_exit = p_restart;
	restart_commandline = p_restart_arguments;
}

bool OS::is_restart_on_exit_set() { return restart_on_exit; }

List<String> OS::get_restart_on_exit_arguments() { return List<String>(restart_commandline); }

PackedStringArray OS::get_connected_midi_inputs()
{
	if (MIDIDriver::is_bound()) {
		return MIDIDriver::get_connected_inputs();
	}

	PackedStringArray list;
	ERR_FAIL_V_MSG(
		list, vformat("MIDI input isn't supported on %s.", OS::get_name()));
}

void OS::open_midi_inputs()
{
	if (MIDIDriver::is_bound()) {
		MIDIDriver::open();
	}
	else {
		ERR_PRINT(vformat("MIDI input isn't supported on %s.", OS::get_name()));
	}
}

void OS::close_midi_inputs()
{
	if (MIDIDriver::is_bound()) {
		MIDIDriver::close();
	}
	else {
		ERR_PRINT(vformat("MIDI input isn't supported on %s.", OS::get_name()));
	}
}

uint64_t OS::get_frame_delay(bool p_can_draw)
{
	const uint32_t frame_delay = Engine::get_frame_delay();

	// Add a dynamic frame delay to decrease CPU/GPU usage. This takes the
	// previous frame time into account for a smoother result.
	uint64_t dynamic_delay = 0;
	if (is_in_low_processor_usage_mode() || !p_can_draw) {
		dynamic_delay = get_low_processor_usage_mode_sleep_usec();
	}
	const int max_fps = Engine::get_max_fps();
	if (max_fps > 0 && !Engine::is_editor_hint()) {
		// Override the low processor usage mode sleep delay if the target FPS is lower.
		dynamic_delay = MAX(dynamic_delay, (uint64_t)(1000000 / max_fps));
	}

	return frame_delay + dynamic_delay;
}

void OS::add_frame_delay(bool p_can_draw, bool p_wake_for_events)
{
	const uint32_t frame_delay = Engine::get_frame_delay();
	if (frame_delay) {
		// Add fixed frame delay to decrease CPU/GPU usage. This doesn't take
		// the actual frame time into account.
		// Due to the high fluctuation of the actual sleep duration, it's not recommended
		// to use this as a FPS limiter.
		delay_usec(frame_delay * 1000);
	}

	// Add a dynamic frame delay to decrease CPU/GPU usage. This takes the
	// previous frame time into account for a smoother result.
	uint64_t dynamic_delay = 0;
	if (is_in_low_processor_usage_mode() || !p_can_draw) {
		dynamic_delay = get_low_processor_usage_mode_sleep_usec();
	}
	const int max_fps = Engine::get_max_fps();
	if (max_fps > 0 && !Engine::is_editor_hint()) {
		// Override the low processor usage mode sleep delay if the target FPS is lower.
		dynamic_delay = MAX(dynamic_delay, (uint64_t)(1000000 / max_fps));
	}

	if (dynamic_delay > 0) {
		target_ticks += dynamic_delay;
		uint64_t current_ticks = get_ticks_usec();

		if (current_ticks < target_ticks) {
			delay_usec(target_ticks - current_ticks);
		}

		current_ticks = get_ticks_usec();
		target_ticks =
			MIN(MAX(target_ticks, current_ticks - dynamic_delay), current_ticks + dynamic_delay);
	}
}

Error OS::setup_remote_filesystem(
	const String& p_server_host, int p_port, const String& p_password, String& r_project_path)
{
	return default_rfs.synchronize_with_server(p_server_host, p_port, p_password, r_project_path);
}

OS::PreferredTextureFormat OS::get_preferred_texture_format()
{
#if defined(__arm__) || defined(__aarch64__) || defined(_M_ARM) || defined(_M_ARM64)
	return PREFERRED_TEXTURE_FORMAT_ETC2_ASTC; // By rule, ARM hardware uses ETC texture
											   // compression.
#elif defined(__x86_64__) || defined(_M_X64) || defined(i386) || defined(__i386__) ||              \
	defined(__i386) || defined(_M_IX86)
	return PREFERRED_TEXTURE_FORMAT_S3TC_BPTC; // By rule, X86 hardware prefers S3TC and
											   // derivatives.
#else
	return PREFERRED_TEXTURE_FORMAT_S3TC_BPTC; // Override in platform if needed.
#endif
}

void OS::set_use_benchmark(bool p_use_benchmark) { use_benchmark = p_use_benchmark; }

bool OS::is_use_benchmark_set() { return use_benchmark; }

void OS::set_benchmark_file(const String& p_benchmark_file) { benchmark_file = p_benchmark_file; }

String OS::get_benchmark_file() { return benchmark_file; }

void OS::benchmark_begin_measure(const String& p_context, const String& p_what)
{
#ifdef TOOLS_ENABLED
	Pair<String, String> mark_key(p_context, p_what);
	ERR_FAIL_COND_MSG(benchmark_marks_from.has(mark_key),
		vformat("Benchmark key '%s:%s' already exists.", p_context, p_what));

	benchmark_marks_from[mark_key] = OS::get_ticks_usec();
#endif
}

void OS::benchmark_end_measure(const String& p_context, const String& p_what)
{
#ifdef TOOLS_ENABLED
	Pair<String, String> mark_key(p_context, p_what);
	ERR_FAIL_COND_MSG(!benchmark_marks_from.has(mark_key),
		vformat("Benchmark key '%s:%s' doesn't exist.", p_context, p_what));

	uint64_t total = OS::get_ticks_usec() - benchmark_marks_from[mark_key];
	double total_f = double(total) / double(1000000);
	benchmark_marks_final[mark_key] = total_f;
#endif
}

void OS::benchmark_dump()
{
#ifdef TOOLS_ENABLED
	if (!use_benchmark) {
		return;
	}

	if (!benchmark_file.is_empty()) {
		Ref<FileAccess> f = FileAccess::open(benchmark_file, FileAccess::WRITE);
		if (f.is_valid()) {
			Ref<JSON> json;
			json.instantiate();
		}
	}
	else {
		HashMap<String, String> results;
		for (const KeyValue<Pair<String, String>, double>& E : benchmark_marks_final) {
			if (E.key.first == "Startup" && !results.has(E.key.first)) {
				results.insert(
					E.key.first, "", true); // Hack to make sure "Startup" always comes first.
			}

			results[E.key.first] +=
				vformat("\t\t- %s: %.3f msec.\n", E.key.second, (E.value * 1000));
		}

		__print_line("BENCHMARK:");
		for (const KeyValue<String, String>& E : results) {
			__print_line(vformat("\t[%s]\n%s", E.key, E.value));
		}
	}
#endif
}

bool OS::is_initialized()
{
	return _initialized;
}

String OS::get_user_data_dir() { return String(); }

#ifdef MINGW_STDTHREAD_REDUNDANCY_WARNING
#undef MINGW_STDTHREAD_REDUNDANCY_WARNING
#endif

using _KeyCodeText = Pair<Key, const char *>;

static const _KeyCodeText _keycodes[] = {
	/* clang-format off */
	{Key::ESCAPE                ,"Escape"},
	{Key::TAB                   ,"Tab"},
	{Key::BACKTAB               ,"Backtab"},
	{Key::BACKSPACE             ,"Backspace"},
	{Key::ENTER                 ,"Enter"},
	{Key::KP_ENTER              ,"Kp Enter"},
	{Key::INSERT                ,"Insert"},
	{Key::KEY_DELETE            ,"Delete"},
	{Key::PAUSE                 ,"Pause"},
	{Key::PRINT                 ,"Print"},
	{Key::SYSREQ                ,"SysReq"},
	{Key::CLEAR                 ,"Clear"},
	{Key::HOME                  ,"Home"},
	{Key::END                   ,"End"},
	{Key::LEFT                  ,"Left"},
	{Key::UP                    ,"Up"},
	{Key::RIGHT                 ,"Right"},
	{Key::DOWN                  ,"Down"},
	{Key::PAGEUP                ,"PageUp"},
	{Key::PAGEDOWN              ,"PageDown"},
	{Key::SHIFT                 ,"Shift"},
	{Key::CTRL                  ,"Ctrl"},
#if defined(MACOS_ENABLED)
	{Key::META                  ,"Command"},
	{Key::CMD_OR_CTRL           ,"Command"},
	{Key::ALT                   ,"Option"},
#elif defined(WINDOWS_ENABLED)
	{Key::META                  ,"Windows"},
	{Key::CMD_OR_CTRL           ,"Ctrl"},
	{Key::ALT                   ,"Alt"},
#else
	{Key::META                  ,"Meta"},
	{Key::CMD_OR_CTRL           ,"Ctrl"},
	{Key::ALT                   ,"Alt"},
#endif
	{Key::CAPSLOCK              ,"CapsLock"},
	{Key::NUMLOCK               ,"NumLock"},
	{Key::SCROLLLOCK            ,"ScrollLock"},
	{Key::F1                    ,"F1"},
	{Key::F2                    ,"F2"},
	{Key::F3                    ,"F3"},
	{Key::F4                    ,"F4"},
	{Key::F5                    ,"F5"},
	{Key::F6                    ,"F6"},
	{Key::F7                    ,"F7"},
	{Key::F8                    ,"F8"},
	{Key::F9                    ,"F9"},
	{Key::F10                   ,"F10"},
	{Key::F11                   ,"F11"},
	{Key::F12                   ,"F12"},
	{Key::F13                   ,"F13"},
	{Key::F14                   ,"F14"},
	{Key::F15                   ,"F15"},
	{Key::F16                   ,"F16"},
	{Key::F17                   ,"F17"},
	{Key::F18                   ,"F18"},
	{Key::F19                   ,"F19"},
	{Key::F20                   ,"F20"},
	{Key::F21                   ,"F21"},
	{Key::F22                   ,"F22"},
	{Key::F23                   ,"F23"},
	{Key::F24                   ,"F24"},
	{Key::F25                   ,"F25"},
	{Key::F26                   ,"F26"},
	{Key::F27                   ,"F27"},
	{Key::F28                   ,"F28"},
	{Key::F29                   ,"F29"},
	{Key::F30                   ,"F30"},
	{Key::F31                   ,"F31"},
	{Key::F32                   ,"F32"},
	{Key::F33                   ,"F33"},
	{Key::F34                   ,"F34"},
	{Key::F35                   ,"F35"},
	{Key::KP_MULTIPLY           ,"Kp Multiply"},
	{Key::KP_DIVIDE             ,"Kp Divide"},
	{Key::KP_SUBTRACT           ,"Kp Subtract"},
	{Key::KP_PERIOD             ,"Kp Period"},
	{Key::KP_ADD                ,"Kp Add"},
	{Key::KP_0                  ,"Kp 0"},
	{Key::KP_1                  ,"Kp 1"},
	{Key::KP_2                  ,"Kp 2"},
	{Key::KP_3                  ,"Kp 3"},
	{Key::KP_4                  ,"Kp 4"},
	{Key::KP_5                  ,"Kp 5"},
	{Key::KP_6                  ,"Kp 6"},
	{Key::KP_7                  ,"Kp 7"},
	{Key::KP_8                  ,"Kp 8"},
	{Key::KP_9                  ,"Kp 9"},
	{Key::MENU                  ,"Menu"},
	{Key::HYPER                 ,"Hyper"},
	{Key::HELP                  ,"Help"},
	{Key::BACK                  ,"Back"},
	{Key::FORWARD               ,"Forward"},
	{Key::STOP                  ,"Stop"},
	{Key::REFRESH               ,"Refresh"},
	{Key::VOLUMEDOWN            ,"VolumeDown"},
	{Key::VOLUMEMUTE            ,"VolumeMute"},
	{Key::VOLUMEUP              ,"VolumeUp"},
	{Key::MEDIAPLAY             ,"MediaPlay"},
	{Key::MEDIASTOP             ,"MediaStop"},
	{Key::MEDIAPREVIOUS         ,"MediaPrevious"},
	{Key::MEDIANEXT             ,"MediaNext"},
	{Key::MEDIARECORD           ,"MediaRecord"},
	{Key::HOMEPAGE              ,"HomePage"},
	{Key::FAVORITES             ,"Favorites"},
	{Key::SEARCH                ,"Search"},
	{Key::STANDBY               ,"StandBy"},
	{Key::OPENURL               ,"OpenURL"},
	{Key::LAUNCHMAIL            ,"LaunchMail"},
	{Key::LAUNCHMEDIA           ,"LaunchMedia"},
	{Key::LAUNCH0               ,"Launch0"},
	{Key::LAUNCH1               ,"Launch1"},
	{Key::LAUNCH2               ,"Launch2"},
	{Key::LAUNCH3               ,"Launch3"},
	{Key::LAUNCH4               ,"Launch4"},
	{Key::LAUNCH5               ,"Launch5"},
	{Key::LAUNCH6               ,"Launch6"},
	{Key::LAUNCH7               ,"Launch7"},
	{Key::LAUNCH8               ,"Launch8"},
	{Key::LAUNCH9               ,"Launch9"},
	{Key::LAUNCHA               ,"LaunchA"},
	{Key::LAUNCHB               ,"LaunchB"},
	{Key::LAUNCHC               ,"LaunchC"},
	{Key::LAUNCHD               ,"LaunchD"},
	{Key::LAUNCHE               ,"LaunchE"},
	{Key::LAUNCHF               ,"LaunchF"},
	{Key::GLOBE                 ,"Globe"},
	{Key::KEYBOARD              ,"On-screen keyboard"},
	{Key::JIS_EISU              ,"JIS Eisu"},
	{Key::JIS_KANA              ,"JIS Kana"},
	{Key::UNKNOWN               ,"Unknown"},
	{Key::SPACE                 ,"Space"},
	{Key::EXCLAM                ,"Exclam"},
	{Key::QUOTEDBL              ,"QuoteDbl"},
	{Key::NUMBERSIGN            ,"NumberSign"},
	{Key::DOLLAR                ,"Dollar"},
	{Key::PERCENT               ,"Percent"},
	{Key::AMPERSAND             ,"Ampersand"},
	{Key::APOSTROPHE            ,"Apostrophe"},
	{Key::PARENLEFT             ,"ParenLeft"},
	{Key::PARENRIGHT            ,"ParenRight"},
	{Key::ASTERISK              ,"Asterisk"},
	{Key::PLUS                  ,"Plus"},
	{Key::COMMA                 ,"Comma"},
	{Key::MINUS                 ,"Minus"},
	{Key::PERIOD                ,"Period"},
	{Key::SLASH                 ,"Slash"},
	{Key::KEY_0                 ,"0"},
	{Key::KEY_1                 ,"1"},
	{Key::KEY_2                 ,"2"},
	{Key::KEY_3                 ,"3"},
	{Key::KEY_4                 ,"4"},
	{Key::KEY_5                 ,"5"},
	{Key::KEY_6                 ,"6"},
	{Key::KEY_7                 ,"7"},
	{Key::KEY_8                 ,"8"},
	{Key::KEY_9                 ,"9"},
	{Key::COLON                 ,"Colon"},
	{Key::SEMICOLON             ,"Semicolon"},
	{Key::LESS                  ,"Less"},
	{Key::EQUAL                 ,"Equal"},
	{Key::GREATER               ,"Greater"},
	{Key::QUESTION              ,"Question"},
	{Key::AT                    ,"At"},
	{Key::A                     ,"A"},
	{Key::B                     ,"B"},
	{Key::C                     ,"C"},
	{Key::D                     ,"D"},
	{Key::E                     ,"E"},
	{Key::F                     ,"F"},
	{Key::G                     ,"G"},
	{Key::H                     ,"H"},
	{Key::I                     ,"I"},
	{Key::J                     ,"J"},
	{Key::K                     ,"K"},
	{Key::L                     ,"L"},
	{Key::M                     ,"M"},
	{Key::N                     ,"N"},
	{Key::O                     ,"O"},
	{Key::P                     ,"P"},
	{Key::Q                     ,"Q"},
	{Key::R                     ,"R"},
	{Key::S                     ,"S"},
	{Key::T                     ,"T"},
	{Key::U                     ,"U"},
	{Key::V                     ,"V"},
	{Key::W                     ,"W"},
	{Key::X                     ,"X"},
	{Key::Y                     ,"Y"},
	{Key::Z                     ,"Z"},
	{Key::BRACKETLEFT           ,"BracketLeft"},
	{Key::BACKSLASH             ,"BackSlash"},
	{Key::BRACKETRIGHT          ,"BracketRight"},
	{Key::ASCIICIRCUM           ,"AsciiCircum"},
	{Key::UNDERSCORE            ,"UnderScore"},
	{Key::QUOTELEFT             ,"QuoteLeft"},
	{Key::BRACELEFT             ,"BraceLeft"},
	{Key::BAR                   ,"Bar"},
	{Key::BRACERIGHT            ,"BraceRight"},
	{Key::ASCIITILDE            ,"AsciiTilde"},
	{Key::YEN                   ,"Yen"},
	{Key::SECTION               ,"Section"},
	{Key::NONE                  ,nullptr}
	/* clang-format on */
};

bool keycode_has_unicode(Key p_keycode) {
	switch (p_keycode) {
		case Key::ESCAPE:
		case Key::TAB:
		case Key::BACKTAB:
		case Key::BACKSPACE:
		case Key::ENTER:
		case Key::KP_ENTER:
		case Key::INSERT:
		case Key::KEY_DELETE:
		case Key::PAUSE:
		case Key::PRINT:
		case Key::SYSREQ:
		case Key::CLEAR:
		case Key::HOME:
		case Key::END:
		case Key::LEFT:
		case Key::UP:
		case Key::RIGHT:
		case Key::DOWN:
		case Key::PAGEUP:
		case Key::PAGEDOWN:
		case Key::SHIFT:
		case Key::CTRL:
		case Key::META:
		case Key::ALT:
		case Key::CAPSLOCK:
		case Key::NUMLOCK:
		case Key::SCROLLLOCK:
		case Key::F1:
		case Key::F2:
		case Key::F3:
		case Key::F4:
		case Key::F5:
		case Key::F6:
		case Key::F7:
		case Key::F8:
		case Key::F9:
		case Key::F10:
		case Key::F11:
		case Key::F12:
		case Key::F13:
		case Key::F14:
		case Key::F15:
		case Key::F16:
		case Key::F17:
		case Key::F18:
		case Key::F19:
		case Key::F20:
		case Key::F21:
		case Key::F22:
		case Key::F23:
		case Key::F24:
		case Key::F25:
		case Key::F26:
		case Key::F27:
		case Key::F28:
		case Key::F29:
		case Key::F30:
		case Key::F31:
		case Key::F32:
		case Key::F33:
		case Key::F34:
		case Key::F35:
		case Key::MENU:
		case Key::HYPER:
		case Key::HELP:
		case Key::BACK:
		case Key::FORWARD:
		case Key::STOP:
		case Key::REFRESH:
		case Key::VOLUMEDOWN:
		case Key::VOLUMEMUTE:
		case Key::VOLUMEUP:
		case Key::MEDIAPLAY:
		case Key::MEDIASTOP:
		case Key::MEDIAPREVIOUS:
		case Key::MEDIANEXT:
		case Key::MEDIARECORD:
		case Key::HOMEPAGE:
		case Key::FAVORITES:
		case Key::SEARCH:
		case Key::STANDBY:
		case Key::OPENURL:
		case Key::LAUNCHMAIL:
		case Key::LAUNCHMEDIA:
		case Key::LAUNCH0:
		case Key::LAUNCH1:
		case Key::LAUNCH2:
		case Key::LAUNCH3:
		case Key::LAUNCH4:
		case Key::LAUNCH5:
		case Key::LAUNCH6:
		case Key::LAUNCH7:
		case Key::LAUNCH8:
		case Key::LAUNCH9:
		case Key::LAUNCHA:
		case Key::LAUNCHB:
		case Key::LAUNCHC:
		case Key::LAUNCHD:
		case Key::LAUNCHE:
		case Key::LAUNCHF:
		case Key::GLOBE:
		case Key::KEYBOARD:
		case Key::JIS_EISU:
		case Key::JIS_KANA:
			return false;
		default: {
		}
	}

	return true;
}

String keycode_get_string(Key p_code) {
	Vector<String> keycode_string;
	if ((p_code & KeyModifierMask::CMD_OR_CTRL) != Key::NONE && !OS::prefer_meta_over_ctrl()) {
		keycode_string.push_back(find_keycode_name(Key::CTRL));
	}
	if ((p_code & KeyModifierMask::CTRL) != Key::NONE) {
		keycode_string.push_back(find_keycode_name(Key::CTRL));
	}
	if ((p_code & KeyModifierMask::ALT) != Key::NONE) {
		keycode_string.push_back(find_keycode_name(Key::ALT));
	}
	if ((p_code & KeyModifierMask::SHIFT) != Key::NONE) {
		keycode_string.push_back(find_keycode_name(Key::SHIFT));
	}
	if ((p_code & KeyModifierMask::CMD_OR_CTRL) != Key::NONE && OS::prefer_meta_over_ctrl()) {
		keycode_string.push_back(find_keycode_name(Key::META));
	}
	if ((p_code & KeyModifierMask::META) != Key::NONE) {
		keycode_string.push_back(find_keycode_name(Key::META));
	}

	p_code &= KeyModifierMask::CODE_MASK;
	if ((char32_t)p_code == 0) {
		// The key was just a modifier without any code.
		return String("+").join(keycode_string);
	}

	// The key is a named keycode.
	const _KeyCodeText *kct = &_keycodes[0];
	while (kct->second) {
		if (kct->first == p_code) {
			keycode_string.push_back(kct->second);
			return String("+").join(keycode_string);
		}
		kct++;
	}

	// The key is a single character.
	keycode_string.push_back(String::chr((char32_t)p_code));
	return String("+").join(keycode_string);
}

Key find_keycode(const String &p_codestr) {
	Key keycode = Key::NONE;
	Vector<String> code_parts = p_codestr.split("+");
	if (code_parts.is_empty()) {
		return keycode;
	}

	const String &last_part = code_parts[code_parts.size() - 1];
	const _KeyCodeText *kct = &_keycodes[0];

	while (kct->second) {
		if (last_part.nocasecmp_to(kct->second) == 0) {
			keycode = kct->first;
			break;
		}
		kct++;
	}

	for (int part = 0; part < code_parts.size() - 1; part++) {
		const String &code_part = code_parts[part];
		if (code_part.nocasecmp_to(find_keycode_name(Key::SHIFT)) == 0) {
			keycode |= KeyModifierMask::SHIFT;
		} else if (code_part.nocasecmp_to(find_keycode_name(Key::CTRL)) == 0) {
			keycode |= KeyModifierMask::CTRL;
		} else if (code_part.nocasecmp_to(find_keycode_name(Key::META)) == 0) {
			keycode |= KeyModifierMask::META;
		} else if (code_part.nocasecmp_to(find_keycode_name(Key::ALT)) == 0) {
			keycode |= KeyModifierMask::ALT;
		}
	}

	return keycode;
}

const char *find_keycode_name(Key p_keycode) {
	const _KeyCodeText *kct = &_keycodes[0];

	while (kct->second) {
		if (kct->first == p_keycode) {
			return kct->second;
		}
		kct++;
	}

	return "";
}

int keycode_get_count() {
	const _KeyCodeText *kct = &_keycodes[0];

	int count = 0;
	while (kct->second) {
		count++;
		kct++;
	}
	return count;
}

int keycode_get_value_by_index(int p_index) {
	return (int)_keycodes[p_index].first;
}

const char *keycode_get_name_by_index(int p_index) {
	return _keycodes[p_index].second;
}

char32_t fix_unicode(char32_t p_char) {
	if (p_char >= 0x20 && p_char != 0x7F) {
		return p_char;
	}
	return 0;
}

Key fix_keycode(char32_t p_char, Key p_key) {
	if (p_char >= 0x20 && p_char <= 0x7E) {
		return (Key)String::char_uppercase(p_char);
	}
	return p_key;
}

Key fix_key_label(char32_t p_char, Key p_key) {
	if (p_char >= 0x20 && p_char != 0x7F) {
		return (Key)String::char_uppercase(p_char);
	}
	return p_key;
}

bool s_quit_requested = false;

void MainLoop::reset_backend()
{
	initialize = &_default_initialize;
	iteration_prepare = &_default_iteration_prepare;
	physics_process = &_default_physics_process;
	iteration_end = &_default_iteration_end;
	process = &_default_process;
	finalize = &_default_finalize;
	notification = &_default_notification;
	destroy = &_default_destroy;
	_active = false;
}

void MainLoop::clear()
{
	void (*destroy_fn)() = destroy;
	reset_backend();
	if (destroy_fn) {
		destroy_fn();
	}
}


void MIDIDriver::initialize()
{
	if (data != nullptr) {
		return;
	}
	data = memnew(Data);
	_initialize_backend();
}

void MIDIDriver::finalize()
{
	if (data == nullptr) {
		return;
	}
	close();
	_finalize_backend();
	memdelete(data);
	data = nullptr;
}

void MIDIDriver::reset_backend()
{
	_initialize_backend = &_default_initialize_backend;
	_finalize_backend = &_default_finalize_backend;
	open = &_default_open;
	close = &_default_close;
	_is_bound = false;
}

MIDIDriver::MessageCategory MIDIDriver::Parser::category(uint8_t p_midi_fragment)
{
	if (p_midi_fragment >= 0xf8) {
		return MessageCategory::RealTime;
	}
	else if (p_midi_fragment >= 0xf0) {
		// System Exclusive begin/end are specified as System Common Category
		// messages, but we separate them here and give them their own categories
		// as their behavior is significantly different.
		if (p_midi_fragment == 0xf0) {
			return MessageCategory::SysExBegin;
		}
		else if (p_midi_fragment == 0xf7) {
			return MessageCategory::SysExEnd;
		}
		return MessageCategory::SystemCommon;
	}
	else if (p_midi_fragment >= 0x80) {
		return MessageCategory::Voice;
	}
	return MessageCategory::Data;
}

MIDIMessage MIDIDriver::Parser::status_to_msg_enum(uint8_t p_status_byte)
{
	if (p_status_byte & 0x80) {
		if (p_status_byte < 0xf0) {
			return MIDIMessage(p_status_byte >> 4);
		}
		else {
			return MIDIMessage(p_status_byte);
		}
	}
	return MIDIMessage::NONE;
}

size_t MIDIDriver::Parser::expected_data(uint8_t p_status_byte)
{
	return expected_data(status_to_msg_enum(p_status_byte));
}

size_t MIDIDriver::Parser::expected_data(MIDIMessage p_msg_type)
{
	switch (p_msg_type) {
	case MIDIMessage::NOTE_OFF:
	case MIDIMessage::NOTE_ON:
	case MIDIMessage::AFTERTOUCH:
	case MIDIMessage::CONTROL_CHANGE:
	case MIDIMessage::PITCH_BEND:
	case MIDIMessage::SONG_POSITION_POINTER:
		return 2;
	case MIDIMessage::PROGRAM_CHANGE:
	case MIDIMessage::CHANNEL_PRESSURE:
	case MIDIMessage::QUARTER_FRAME:
	case MIDIMessage::SONG_SELECT:
		return 1;
	default:
		return 0;
	}
}

uint8_t MIDIDriver::Parser::channel(uint8_t p_status_byte)
{
	if (category(p_status_byte) == MessageCategory::Voice) {
		return p_status_byte & 0x0f;
	}
	return 0;
}

void MIDIDriver::send_event(
	int p_device_index, uint8_t p_status, const uint8_t* p_data, size_t p_data_len)
{
	const MIDIMessage msg = Parser::status_to_msg_enum(p_status);
	ERR_FAIL_COND(p_data_len < Parser::expected_data(msg));

	InputEvent event = InputEvent::make_midi();
	event.device = p_device_index;
	event.midi.first.first.first = Parser::channel(p_status);
	event.midi.first.first.second = msg;
	switch (msg) {
	case MIDIMessage::NOTE_OFF:
	case MIDIMessage::NOTE_ON:
		event.midi.first.second.first = p_data[0];
		event.midi.first.second.second = p_data[1];
		break;
	case MIDIMessage::AFTERTOUCH:
		event.midi.first.second.first = p_data[0];
		event.midi.second.first.second = p_data[1];
		break;
	case MIDIMessage::CONTROL_CHANGE:
		event.midi.second.second.first = p_data[0];
		event.midi.second.second.second = p_data[1];
		break;
	case MIDIMessage::PROGRAM_CHANGE:
		event.midi.second.first.first = p_data[0];
		break;
	case MIDIMessage::CHANNEL_PRESSURE:
		event.midi.second.first.second = p_data[0];
		break;
	case MIDIMessage::PITCH_BEND:
		event.midi.first.second.first = (p_data[1] << 7) | p_data[0];
		break;
	// QUARTER_FRAME, SONG_POSITION_POINTER, and SONG_SELECT not yet implemented.
	default:
		break;
	}
	Input::parse_input_event(event);
}

void MIDIDriver::Parser::parse_fragment(uint8_t p_fragment)
{
	switch (category(p_fragment)) {
	case MessageCategory::RealTime:
		// Real-Time messages are single byte messages that can
		// occur at any point and do not interrupt other messages.
		// We pass them straight through.
		MIDIDriver::send_event(device_index, p_fragment);
		break;

	case MessageCategory::SysExBegin:
		status_byte = p_fragment;
		skipping_sys_ex = true;
		break;

	case MessageCategory::SysExEnd:
		status_byte = 0;
		skipping_sys_ex = false;
		break;

	case MessageCategory::Voice:
	case MessageCategory::SystemCommon:
		skipping_sys_ex = false; // If we were in SysEx, assume it was aborted.
		received_data_len = 0;
		status_byte = 0;
		ERR_FAIL_COND(expected_data(p_fragment) > DATA_BUFFER_SIZE);
		if (expected_data(p_fragment) == 0) {
			// No data bytes needed, post it now.
			MIDIDriver::send_event(device_index, p_fragment);
		}
		else {
			status_byte = p_fragment;
		}
		break;

	case MessageCategory::Data:
		// We don't currently process SysEx messages, so ignore their data.
		if (!skipping_sys_ex) {
			const size_t expected = expected_data(status_byte);
			if (received_data_len < expected) {
				data_buffer[received_data_len] = p_fragment;
				received_data_len++;
				if (received_data_len == expected) {
					MIDIDriver::send_event(device_index, status_byte, data_buffer, expected);
					received_data_len = 0;
					// Voice messages can use 'running status', sending further
					// messages without resending their status byte.
					// For other messages types we clear the cached status byte.
					if (category(status_byte) != MessageCategory::Voice) {
						status_byte = 0;
					}
				}
			}
		}
		break;
	}
}

void MIDIDriver::add_connected_input(const String& p_name)
{
	if (data != nullptr) {
		std::get<0>(*data).push_back(p_name);
	}
}

void MIDIDriver::clear_connected_inputs()
{
	if (data != nullptr) {
		std::get<0>(*data).clear();
	}
}

PackedStringArray MIDIDriver::get_connected_inputs()
{
	return data != nullptr ? std::get<0>(*data) : PackedStringArray();
}

#include "core/os/mutex.h"

void _global_lock() {
	_global_mutex.lock();
}

void _global_unlock() {
	_global_mutex.unlock();
}

#ifdef THREADS_ENABLED

template class MutexImpl<THREADING_NAMESPACE::recursive_mutex>;
template class MutexImpl<THREADING_NAMESPACE::mutex>;
template class MutexLock<MutexImpl<THREADING_NAMESPACE::recursive_mutex>>;
template class MutexLock<MutexImpl<THREADING_NAMESPACE::mutex>>;

#endif

#include "platform_config.h" // IWYU pragma: keep. Can override the implementation.

#ifndef PLATFORM_THREAD_OVERRIDE // See details in thread.h.

#ifdef THREADS_ENABLED

SafeNumeric<uint64_t> Thread::id_counter(
	1); // The first value after .increment() is 2, hence by default the main thread ID should be 1.
thread_local Thread::ID Thread::caller_id = Thread::id_counter.increment();

#endif

void Thread::_set_platform_functions(
	Error (*p_set_name)(const String&), void (*p_init)(), void (*p_term)())
{
	platform_set_name = p_set_name;
	platform_init = p_init;
	platform_term = p_term;
}

#ifdef THREADS_ENABLED
void Thread::callback(
	ID p_caller_id, const Settings& p_settings, Callback p_callback, void* p_userdata)
{
	(void)p_settings;
	Thread::caller_id = p_caller_id;
	if (platform_init) {
		platform_init();
	}
	p_callback(p_userdata);
	if (platform_term) {
		platform_term();
	}
}

Thread::ID Thread::start(Thread::Callback p_callback, void* p_user, const Settings& p_settings)
{
	ERR_FAIL_COND_V_MSG(id != UNASSIGNED_ID, UNASSIGNED_ID,
		"A Thread object has been re-started without wait_to_finish() having been called on it.");
	id = id_counter.increment();
	thread = THREADING_NAMESPACE::thread(&Thread::callback, id, p_settings, p_callback, p_user);
	return id;
}

bool Thread::is_started() const { return id != UNASSIGNED_ID; }

void Thread::wait_to_finish()
{
	ERR_FAIL_COND_MSG(
		id == UNASSIGNED_ID, "Attempt of waiting to finish on a thread that was never started.");
	ERR_FAIL_COND_MSG(id == get_caller_id(),
		"Threads can't wait to finish on themselves, another thread must wait.");
	thread.join();
	thread = THREADING_NAMESPACE::thread();
	id = UNASSIGNED_ID;
}

void Thread::make_main_thread()
{
	if (caller_id == MAIN_ID) {
		return; // We're already the main thread
	}
	CRASH_COND_MSG(!is_main_thread_assigned.set_if_clear(),
		"A second thread attempted to become the main thread.");
	caller_id = MAIN_ID;
}

void Thread::release_main_thread()
{
	CRASH_COND_MSG(
		caller_id != MAIN_ID, "Trying to release main thread from a thread that isn't main.");
	CRASH_COND(!is_main_thread_assigned.clear_if_set());
	caller_id = id_counter.increment();
}

Error Thread::set_name(const String& p_name)
{
	if (platform_set_name) {
		return platform_set_name(p_name);
	}

	return ERR_UNAVAILABLE;
}

Thread::~Thread()
{
	if (id != UNASSIGNED_ID) {
#ifdef DEBUG_ENABLED
		WARN_PRINT(
			"A Thread object is being destroyed without its completion having been realized.\n"
			"Please call wait_to_finish() on it to ensure correct cleanup.");
#endif
		thread.detach();
	}
}

#endif // THREADS_ENABLED

#endif // PLATFORM_THREAD_OVERRIDE

#ifndef THREAD_SAFE_CPP
#define THREAD_SAFE_CPP

static thread_local bool current_thread_safe_for_nodes = false;

bool is_current_thread_safe_for_nodes() {
	return current_thread_safe_for_nodes;
}

void set_current_thread_safe_for_nodes(bool p_safe) {
	current_thread_safe_for_nodes = p_safe;
}

#endif // THREAD_SAFE_CPP

#ifdef THREAD_SAFE_CPP
#undef THREAD_SAFE_CPP
#endif

#include "core/os/os.h" // NOLINT(modernize-deprecated-headers) False positive with C-Header of the same name.

#define UNIX_EPOCH_YEAR_AD 1970		   // 1970
#define SECONDS_PER_DAY (24 * 60 * 60) // 86400
#define IS_LEAP_YEAR(year) (!((year) % 4) && (((year) % 100) || !((year) % 400)))
#define YEAR_SIZE(year) (IS_LEAP_YEAR(year) ? 366 : 365)

static constexpr int64_t total_leap_days(int64_t p_year)
{
	if (p_year > 0) {
		--p_year;
		return 1 + (p_year / 4 - p_year / 100 + p_year / 400);
	}

	return p_year / 4 - p_year / 100 + p_year / 400;
}

static constexpr int64_t year_to_days(int64_t p_year)
{
	return p_year * 365 + total_leap_days(p_year);
}

static constexpr int64_t days_to_year(int64_t p_days)
{
	int64_t year = 400 * p_days / year_to_days(400);
	if (year < 0) {
		--year;
	}
	if (year_to_days(year) > p_days) {
		--year;
	}
	if (year_to_days(year + 1) <= p_days) {
		++year;
	}
	return year;
}

#define YEAR_KEY "year"
#define MONTH_KEY "month"
#define DAY_KEY "day"
#define WEEKDAY_KEY "weekday"
#define HOUR_KEY "hour"
#define MINUTE_KEY "minute"
#define SECOND_KEY "second"
#define DST_KEY "dst"

// Table of number of days in each month (for regular year and leap year).
static const uint8_t MONTH_DAYS_TABLE[2][12] = {{31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31},
	{31, 29, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31}};

#define UNIX_TIME_TO_HMS                                                                           \
	uint8_t hour, minute, second;                                                                  \
	{                                                                                              \
		/* The time of the day (in seconds since start of day). */                                 \
		uint32_t day_clock = Math::posmod(p_unix_time_val, SECONDS_PER_DAY);                       \
		/* On x86 these 4 lines can be optimized to only 2 divisions. */                           \
		second = day_clock % 60;                                                                   \
		day_clock /= 60;                                                                           \
		minute = day_clock % 60;                                                                   \
		hour = day_clock / 60;                                                                     \
	}

#define UNIX_TIME_TO_YMD                                                                           \
	int64_t year;                                                                                  \
	Month month;                                                                                   \
	uint8_t day;                                                                                   \
	/* The day number since Unix epoch (0-index). Days before 1970 are negative. */                \
	int64_t day_number = Math::floor(p_unix_time_val / (double)SECONDS_PER_DAY);                   \
	{                                                                                              \
		int64_t day_number_copy = day_number;                                                      \
		day_number_copy += year_to_days(UNIX_EPOCH_YEAR_AD);                                       \
		year = days_to_year(day_number_copy);                                                      \
		day_number_copy -= year_to_days(year);                                                     \
		uint8_t month_zero_index = 0;                                                              \
		/* After the above, day_number now represents the day of the year (0-index). */            \
		while (day_number_copy >= MONTH_DAYS_TABLE[IS_LEAP_YEAR(year)][month_zero_index]) {        \
			day_number_copy -= MONTH_DAYS_TABLE[IS_LEAP_YEAR(year)][month_zero_index];             \
			month_zero_index++;                                                                    \
		}                                                                                          \
		/* After the above, day_number now represents the day of the month (0-index). */           \
		month = (Month)(month_zero_index + 1);                                                     \
		day = day_number_copy + 1;                                                                 \
	}

#define VALIDATE_YMDHMS(ret)                                                                       \
	ERR_FAIL_COND_V_MSG(month == 0, ret,                                                           \
		"Invalid month value of: " + itos(month) +                                                 \
			", months are 1-indexed and cannot be 0. See the Time.Month enum for valid values.");  \
	ERR_FAIL_COND_V_MSG(month < 0, ret, "Invalid month value of: " + itos(month) + ".");           \
	ERR_FAIL_COND_V_MSG(month > 12, ret,                                                           \
		"Invalid month value of: " + itos(month) + ". See the Time.Month enum for valid values."); \
	ERR_FAIL_COND_V_MSG(hour > 23, ret, "Invalid hour value of: " + itos(hour) + ".");             \
	ERR_FAIL_COND_V_MSG(hour < 0, ret, "Invalid hour value of: " + itos(hour) + ".");              \
	ERR_FAIL_COND_V_MSG(minute > 59, ret, "Invalid minute value of: " + itos(minute) + ".");       \
	ERR_FAIL_COND_V_MSG(minute < 0, ret, "Invalid minute value of: " + itos(minute) + ".");        \
	ERR_FAIL_COND_V_MSG(second > 59, ret,                                                          \
		"Invalid second value of: " + itos(second) + " (leap seconds are not supported).");        \
	ERR_FAIL_COND_V_MSG(second < 0, ret, "Invalid second value of: " + itos(second) + ".");        \
	ERR_FAIL_COND_V_MSG(day == 0, ret,                                                             \
		"Invalid day value of: " + itos(day) + ", days are 1-indexed and cannot be 0.");           \
	ERR_FAIL_COND_V_MSG(day < 0, ret, "Invalid day value of: " + itos(day) + ".");                 \
	/* Do this check after month is tested as valid. */                                            \
	uint8_t days_in_this_month = MONTH_DAYS_TABLE[IS_LEAP_YEAR(year)][month - 1];                  \
	ERR_FAIL_COND_V_MSG(day > days_in_this_month, ret,                                             \
		"Invalid day value of: " + itos(day) +                                                     \
			" which is larger than the maximum for this month, " + itos(days_in_this_month) +      \
			".");

#define YMD_TO_DAY_NUMBER                                                                          \
	/* The day number since Unix epoch (0-index). Days before 1970 are negative. */                \
	int64_t day_number = day - 1;                                                                  \
	/* Add the days in the months to day_number. */                                                \
	for (int i = 0; i < month - 1; i++) {                                                          \
		day_number += MONTH_DAYS_TABLE[IS_LEAP_YEAR(year)][i];                                     \
	}                                                                                              \
	/* Add the days in the years to day_number. */                                                 \
	day_number += year_to_days(year);                                                              \
	day_number -= year_to_days(UNIX_EPOCH_YEAR_AD);

#define PARSE_ISO8601_STRING(ret)                                                                  \
	int64_t year = UNIX_EPOCH_YEAR_AD;                                                             \
	Month month = MONTH_JANUARY;                                                                   \
	int day = 1;                                                                                   \
	int hour = 0;                                                                                  \
	int minute = 0;                                                                                \
	int second = 0;                                                                                \
	{                                                                                              \
		bool has_date = false, has_time = false;                                                   \
		String date, time;                                                                         \
		if (p_datetime.find_char('T') > 0) {                                                       \
			has_date = has_time = true;                                                            \
			PackedStringArray array = p_datetime.split("T");                                       \
			ERR_FAIL_COND_V_MSG(array.size() < 2, ret, "Invalid ISO 8601 date/time string.");      \
			date = array[0];                                                                       \
			time = array[1];                                                                       \
		} \
		else if (p_datetime.find_char(' ') > 0) {                                                \
			has_date = has_time = true;                                                            \
			PackedStringArray array = p_datetime.split(" ");                                       \
			ERR_FAIL_COND_V_MSG(array.size() < 2, ret, "Invalid ISO 8601 date/time string.");      \
			date = array[0];                                                                       \
			time = array[1];                                                                       \
		} \
		else if (p_datetime.find_char('-', 1) > 0) {                                             \
			has_date = true;                                                                       \
			date = p_datetime;                                                                     \
		} \
		else if (p_datetime.find_char(':') > 0) {                                                \
			has_time = true;                                                                       \
			time = p_datetime;                                                                     \
		}                                                                                          \
		/* Set the variables from the contents of the string. */                                   \
		if (has_date) {                                                                            \
			PackedInt32Array array = date.split_ints("-", false);                                  \
			ERR_FAIL_COND_V_MSG(array.size() < 3, ret, "Invalid ISO 8601 date string.");           \
			year = array[0];                                                                       \
			month = (Month)array[1];                                                               \
			day = array[2];                                                                        \
			/* Handle negative years. */                                                           \
			if (p_datetime.find_char('-') == 0) {                                                  \
				year *= -1;                                                                        \
			}                                                                                      \
		}                                                                                          \
		if (has_time) {                                                                            \
			PackedInt32Array array = time.split_ints(":", false);                                  \
			ERR_FAIL_COND_V_MSG(array.size() < 3, ret, "Invalid ISO 8601 time string.");           \
			hour = array[0];                                                                       \
			minute = array[1];                                                                     \
			second = array[2];                                                                     \
		}                                                                                          \
	}

#define EXTRACT_FROM_DICTIONARY                                                                    \
	/* Get all time values from the dictionary. If it doesn't exist, set the */                    \
	/* values to the default values for Unix epoch (1970-01-01 00:00:00). */                       \
	int64_t year = p_datetime.has(YEAR_KEY) ? int64_t(p_datetime[YEAR_KEY]) : UNIX_EPOCH_YEAR_AD;  \
	Month month = Month((p_datetime.has(MONTH_KEY)) ? int(p_datetime[MONTH_KEY]) : 1);             \
	int day = p_datetime.has(DAY_KEY) ? int(p_datetime[DAY_KEY]) : 1;                              \
	int hour = p_datetime.has(HOUR_KEY) ? int(p_datetime[HOUR_KEY]) : 0;                           \
	int minute = p_datetime.has(MINUTE_KEY) ? int(p_datetime[MINUTE_KEY]) : 0;                     \
	int second = p_datetime.has(SECOND_KEY) ? int(p_datetime[SECOND_KEY]) : 0;

String Time::get_datetime_string_from_unix_time(int64_t p_unix_time_val, bool p_use_space)
{
	UNIX_TIME_TO_HMS
	UNIX_TIME_TO_YMD
	const String format_string =
		p_use_space ? "%04d-%02d-%02d %02d:%02d:%02d" : "%04d-%02d-%02dT%02d:%02d:%02d";
	return vformat(format_string, year, (uint8_t)month, day, hour, minute, second);
}

String Time::get_date_string_from_unix_time(int64_t p_unix_time_val)
{
	UNIX_TIME_TO_YMD
	// Android is picky about the types passed to make Variant, so we need a cast.
	return vformat("%04d-%02d-%02d", year, (uint8_t)month, day);
}

String Time::get_time_string_from_unix_time(int64_t p_unix_time_val)
{
	UNIX_TIME_TO_HMS
	return vformat("%02d:%02d:%02d", hour, minute, second);
}

int64_t Time::get_unix_time_from_datetime_string(const String& p_datetime)
{
	PARSE_ISO8601_STRING(-1)
	VALIDATE_YMDHMS(0)
	YMD_TO_DAY_NUMBER
	return day_number * SECONDS_PER_DAY + hour * 3600 + minute * 60 + second;
}

String Time::get_offset_string_from_offset_minutes(int64_t p_offset_minutes)
{
	String sign;
	if (p_offset_minutes < 0) {
		sign = "-";
		p_offset_minutes = -p_offset_minutes;
	}
	else {
		sign = "+";
	}
	// These two lines can be optimized to one instruction on x86 and others.
	// Note that % is acceptable here only because we ensure it's positive.
	int64_t offset_hours = p_offset_minutes / 60;
	int64_t offset_minutes = p_offset_minutes % 60;
	return vformat("%s%02d:%02d", sign, offset_hours, offset_minutes);
}

String Time::get_datetime_string_from_system(bool p_utc, bool p_use_space)
{
	OS::DateTime dt = OS::get_datetime(p_utc);
	const String format_string =
		p_use_space ? "%04d-%02d-%02d %02d:%02d:%02d" : "%04d-%02d-%02dT%02d:%02d:%02d";
	return vformat(
		format_string, std::get<0>(dt), (uint8_t)std::get<1>(dt), std::get<2>(dt), std::get<4>(dt), std::get<5>(dt), std::get<6>(dt));
}

String Time::get_date_string_from_system(bool p_utc)
{
	OS::DateTime dt = OS::get_datetime(p_utc);
	// Android is picky about the types passed to make Variant, so we need a cast.
	return vformat("%04d-%02d-%02d", std::get<0>(dt), (uint8_t)std::get<1>(dt), std::get<2>(dt));
}

String Time::get_time_string_from_system(bool p_utc)
{
	OS::DateTime dt = OS::get_datetime(p_utc);
	return vformat("%02d:%02d:%02d", std::get<4>(dt), std::get<5>(dt), std::get<6>(dt));
}

double Time::get_unix_time_from_system() { return OS::get_unix_time(); }

uint64_t Time::get_ticks_msec() { return OS::get_ticks_msec(); }

uint64_t Time::get_ticks_usec() { return OS::get_ticks_usec(); }

#ifdef UNIX_EPOCH_YEAR_AD
#undef UNIX_EPOCH_YEAR_AD
#endif
#ifdef SECONDS_PER_DAY
#undef SECONDS_PER_DAY
#endif
#ifdef IS_LEAP_YEAR
#undef IS_LEAP_YEAR
#endif
#ifdef YEAR_SIZE
#undef YEAR_SIZE
#endif
#ifdef YEAR_KEY
#undef YEAR_KEY
#endif
#ifdef MONTH_KEY
#undef MONTH_KEY
#endif
#ifdef DAY_KEY
#undef DAY_KEY
#endif
#ifdef WEEKDAY_KEY
#undef WEEKDAY_KEY
#endif
#ifdef HOUR_KEY
#undef HOUR_KEY
#endif
#ifdef MINUTE_KEY
#undef MINUTE_KEY
#endif
#ifdef SECOND_KEY
#undef SECOND_KEY
#endif
#ifdef DST_KEY
#undef DST_KEY
#endif
#ifdef UNIX_TIME_TO_HMS
#undef UNIX_TIME_TO_HMS
#endif
#ifdef UNIX_TIME_TO_YMD
#undef UNIX_TIME_TO_YMD
#endif
#ifdef VALIDATE_YMDHMS
#undef VALIDATE_YMDHMS
#endif
#ifdef YMD_TO_DAY_NUMBER
#undef YMD_TO_DAY_NUMBER
#endif
#ifdef PARSE_ISO8601_STRING
#undef PARSE_ISO8601_STRING
#endif
#ifdef EXTRACT_FROM_DICTIONARY
#undef EXTRACT_FROM_DICTIONARY
#endif

#include "core/os/memory.h"

#ifdef DEV_ENABLED
#endif

#include <cstdlib>

#ifdef DEBUG_ENABLED
static SafeNumeric<uint64_t> _current_mem_usage;
static SafeNumeric<uint64_t> _max_mem_usage;
#endif

void* operator new(size_t p_size, DefaultAllocator p_allocator)
{
	return Memory::alloc_static(p_size);
}

void* operator new(size_t p_size, void* (*p_allocfunc)(size_t p_size))
{
	return p_allocfunc(p_size);
}

void* Memory::alloc_aligned_static(size_t p_bytes, size_t p_alignment)
{
	DEV_ASSERT(Math::is_power_of_2(p_alignment));

	void *p1, *p2;
	if ((p1 = (void*)malloc(p_bytes + p_alignment - 1 + sizeof(uint32_t))) == nullptr) {
		return nullptr;
	}
	p2 = (void*)(((uintptr_t)p1 + sizeof(uint32_t) + p_alignment - 1) & ~((p_alignment)-1));
	*((uint32_t*)p2 - 1) = (uint32_t)((uintptr_t)p2 - (uintptr_t)p1);
	return p2;
}

void* Memory::realloc_aligned_static(
	void* p_memory, size_t p_bytes, size_t p_prev_bytes, size_t p_alignment)
{
	if (p_memory == nullptr) {
		return alloc_aligned_static(p_bytes, p_alignment);
	}

	void* ret = alloc_aligned_static(p_bytes, p_alignment);
	if (ret) {
		memcpy(ret, p_memory, p_prev_bytes);
	}
	free_aligned_static(p_memory);
	return ret;
}

void Memory::free_aligned_static(void* p_memory)
{
	uint32_t offset = *((uint32_t*)p_memory - 1);
	void* p = (void*)((uint8_t*)p_memory - offset);
	free(p);
}

template <bool p_ensure_zero> void* Memory::alloc_static(size_t p_bytes, bool p_pad_align)
{
#ifdef DEBUG_ENABLED
	bool prepad = true;
#else
	bool prepad = p_pad_align;
#endif

	void* mem;
	if constexpr (p_ensure_zero) {
		mem = calloc(1, p_bytes + (prepad ? DATA_OFFSET : 0));
	}
	else {
		mem = malloc(p_bytes + (prepad ? DATA_OFFSET : 0));
	}

	ERR_FAIL_NULL_V(mem, nullptr);

	if (prepad) {
		uint8_t* s8 = (uint8_t*)mem;

		uint64_t* s = (uint64_t*)(s8 + SIZE_OFFSET);
		*s = p_bytes;

#ifdef DEBUG_ENABLED
		uint64_t new_mem_usage = _current_mem_usage.add(p_bytes);
		_max_mem_usage.exchange_if_greater(new_mem_usage);
#endif
		return s8 + DATA_OFFSET;
	}
	else {
		return mem;
	}
}

template void* Memory::alloc_static<true>(size_t p_bytes, bool p_pad_align);
template void* Memory::alloc_static<false>(size_t p_bytes, bool p_pad_align);

void* Memory::realloc_static(void* p_memory, size_t p_bytes, bool p_pad_align)
{
	if (p_memory == nullptr) {
		return alloc_static(p_bytes, p_pad_align);
	}

	uint8_t* mem = (uint8_t*)p_memory;

#ifdef DEBUG_ENABLED
	bool prepad = true;
#else
	bool prepad = p_pad_align;
#endif

	if (prepad) {
		mem -= DATA_OFFSET;
		uint64_t* s = (uint64_t*)(mem + SIZE_OFFSET);

#ifdef DEBUG_ENABLED
		if (p_bytes > *s) {
			uint64_t new_mem_usage = _current_mem_usage.add(p_bytes - *s);
			_max_mem_usage.exchange_if_greater(new_mem_usage);
		}
		else {
			_current_mem_usage.sub(*s - p_bytes);
		}
#endif

		if (p_bytes == 0) {
			free(mem);
			return nullptr;
		}
		else {
			*s = p_bytes;

			mem = (uint8_t*)realloc(mem, p_bytes + DATA_OFFSET);
			ERR_FAIL_NULL_V(mem, nullptr);
			s = (uint64_t*)(mem + SIZE_OFFSET);
			*s = p_bytes;

			return mem + DATA_OFFSET;
		}
	}
	else {
		mem = (uint8_t*)realloc(mem, p_bytes);
		ERR_FAIL_COND_V(mem == nullptr && p_bytes > 0, nullptr);
		return mem;
	}
}

void Memory::free_static(void* p_ptr, bool p_pad_align)
{
	ERR_FAIL_NULL(p_ptr);

	uint8_t* mem = (uint8_t*)p_ptr;

#ifdef DEBUG_ENABLED
	bool prepad = true;
#else
	bool prepad = p_pad_align;
#endif

	if (prepad) {
		mem -= DATA_OFFSET;
#ifdef DEBUG_ENABLED
		uint64_t* s = (uint64_t*)(mem + SIZE_OFFSET);
		_current_mem_usage.sub(*s);
#endif
		free(mem);
	}
	else {
		free(mem);
	}
}

uint64_t Memory::get_mem_available()
{
	return -1; // 0xFFFF...
}

uint64_t Memory::get_mem_usage()
{
#ifdef DEBUG_ENABLED
	return _current_mem_usage.get();
#else
	return 0;
#endif
}

uint64_t Memory::get_mem_max_usage()
{
#ifdef DEBUG_ENABLED
	return _max_mem_usage.get();
#else
	return 0;
#endif
}

_GlobalNil::_GlobalNil()
{
	left = this;
	right = this;
	parent = this;
}

namespace _GlobalNilClass { _GlobalNil _nil; }

#include "core/version_generated.gen.h"

Ref<TLSOptions> TLSOptions::client(
	Ref<X509Certificate> p_trusted_chain, const String& p_common_name_override)
{
	Ref<TLSOptions> opts;
	opts.instantiate();
	opts->mode = MODE_CLIENT;
	opts->trusted_ca_chain = p_trusted_chain;
	opts->common_name = p_common_name_override;
	return opts;
}

Ref<TLSOptions> TLSOptions::client_unsafe(Ref<X509Certificate> p_trusted_chain)
{
	Ref<TLSOptions> opts;
	opts.instantiate();
	opts->mode = MODE_CLIENT_UNSAFE;
	opts->trusted_ca_chain = p_trusted_chain;
	return opts;
}

Ref<TLSOptions> TLSOptions::server(Ref<CryptoKey> p_own_key, Ref<X509Certificate> p_own_certificate)
{
	Ref<TLSOptions> opts;
	opts.instantiate();
	opts->mode = MODE_SERVER;
	opts->own_certificate = p_own_certificate;
	opts->private_key = p_own_key;
	return opts;
}

Vector<uint8_t> Crypto::hmac_digest(HashingContext::HashType p_hash_type,
	const Vector<uint8_t>& p_key, const Vector<uint8_t>& p_msg)
{
	Ref<HMACContext> ctx = Ref<HMACContext>(HMACContext::create());
	ERR_FAIL_COND_V_MSG(
		ctx.is_null(), Vector<uint8_t>(), "HMAC is not available without mbedtls module.");
	Error err = ctx->start(p_hash_type, p_key);
	ERR_FAIL_COND_V(err != OK, Vector<uint8_t>());
	err = ctx->update(p_msg);
	ERR_FAIL_COND_V(err != OK, Vector<uint8_t>());
	return ctx->finish();
}

// Compares two HMACS for equality without leaking timing information in order to prevent timing
// attacks.
// @see:
// https://paragonie.com/blog/2015/11/preventing-timing-attacks-on-string-comparison-with-double-hmac-strategy
bool Crypto::constant_time_compare(
	const Vector<uint8_t>& p_trusted, const Vector<uint8_t>& p_received)
{
	const uint8_t* t = p_trusted.ptr();
	const uint8_t* r = p_received.ptr();
	int tlen = p_trusted.size();
	int rlen = p_received.size();
	// If the lengths are different then nothing else matters.
	if (tlen != rlen) {
		return false;
	}

	uint8_t v = 0;
	for (int i = 0; i < tlen; i++) {
		v |= t[i] ^ r[i];
	}
	return v == 0;
}

#ifndef MODULE_MBEDTLS_ENABLED

CryptoKey* CryptoKey::create(bool p_notify_postinitialize) { return nullptr; }
bool CryptoKey::is_available() { return false; }
Error CryptoKey::load(const String& p_path, bool p_public_only) { return ERR_UNAVAILABLE; }
Error CryptoKey::save(const String& p_path, bool p_public_only) { return ERR_UNAVAILABLE; }
String CryptoKey::save_to_string(bool p_public_only) { return String(); }
Error CryptoKey::load_from_string(const String& p_string_key, bool p_public_only)
{
	return ERR_UNAVAILABLE;
}
bool CryptoKey::is_public_only() const { return true; }
CryptoKey::CryptoKey() {}
CryptoKey::~CryptoKey() {}

X509Certificate* X509Certificate::create(bool p_notify_postinitialize) { return nullptr; }
bool X509Certificate::is_available() { return false; }
Error X509Certificate::load(const String& p_path) { return ERR_UNAVAILABLE; }
Error X509Certificate::load_from_memory(const uint8_t* p_buffer, int p_len)
{
	return ERR_UNAVAILABLE;
}
Error X509Certificate::save(const String& p_path) { return ERR_UNAVAILABLE; }
String X509Certificate::save_to_string() { return String(); }
Error X509Certificate::load_from_string(const String& p_string) { return ERR_UNAVAILABLE; }
X509Certificate::X509Certificate() {}
X509Certificate::~X509Certificate() {}

HMACContext* HMACContext::create(bool p_notify_postinitialize)
{
	ERR_FAIL_V_MSG(nullptr, "HMACContext is not available when the mbedtls module is disabled.");
}
bool HMACContext::is_available() { return false; }
Error HMACContext::start(HashingContext::HashType p_hash_type, const Vector<uint8_t>& p_key)
{
	return ERR_UNAVAILABLE;
}
Error HMACContext::update(const Vector<uint8_t>& p_data) { return ERR_UNAVAILABLE; }
Vector<uint8_t> HMACContext::finish() { return Vector<uint8_t>(); }
HMACContext::HMACContext() {}
HMACContext::~HMACContext() {}

Crypto* Crypto::create(bool p_notify_postinitialize)
{
	ERR_FAIL_V_MSG(nullptr, "Crypto is not available when the mbedtls module is disabled.");
}
bool Crypto::is_available() { return false; }
void Crypto::load_default_certificates(const String& p_path) {}
Vector<uint8_t> Crypto::generate_random_bytes(int p_bytes) { return Vector<uint8_t>(); }
Ref<CryptoKey> Crypto::generate_rsa(int p_bytes) { return nullptr; }
Ref<X509Certificate> Crypto::generate_self_signed_certificate(Ref<CryptoKey> p_key,
	const String& p_issuer_name, const String& p_not_before, const String& p_not_after)
{
	return nullptr;
}
Vector<uint8_t> Crypto::sign(HashingContext::HashType p_hash_type, const Vector<uint8_t>& p_hash,
	Ref<CryptoKey> p_key)
{
	return Vector<uint8_t>();
}
bool Crypto::verify(HashingContext::HashType p_hash_type, const Vector<uint8_t>& p_hash,
	const Vector<uint8_t>& p_signature, Ref<CryptoKey> p_key)
{
	return false;
}
Vector<uint8_t> Crypto::encrypt(Ref<CryptoKey> p_key, const Vector<uint8_t>& p_plaintext)
{
	return Vector<uint8_t>();
}
Vector<uint8_t> Crypto::decrypt(Ref<CryptoKey> p_key, const Vector<uint8_t>& p_ciphertext)
{
	return Vector<uint8_t>();
}
Crypto::Crypto() {}
Crypto::~Crypto() {}

#endif // !MODULE_MBEDTLS_ENABLED

// crypto_core.cpp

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

#include <mbedtls/base64.h>
#include <psa/crypto.h>

CryptoCore::HashContext CryptoCore::hash_ctx_create(HashAlgorithm p_alg) {
	return HashContext(memalloc_zeroed(sizeof(psa_hash_operation_t)), p_alg);
}

void CryptoCore::hash_ctx_free(HashContext &r_ctx) {
	if (r_ctx.first) {
		psa_hash_abort((psa_hash_operation_t *)r_ctx.first);
		memfree((psa_hash_operation_t *)r_ctx.first);
		r_ctx.first = nullptr;
	}
}

Error CryptoCore::hash_ctx_start(HashContext &r_ctx) {
	psa_algorithm_t psa_alg = PSA_ALG_SHA_256;
	switch (r_ctx.second) {
		case HASH_ALG_MD5:
			psa_alg = PSA_ALG_MD5;
			break;
		case HASH_ALG_SHA1:
			psa_alg = PSA_ALG_SHA_1;
			break;
		case HASH_ALG_SHA256:
			psa_alg = PSA_ALG_SHA_256;
			break;
	}
	int ret = psa_hash_setup((psa_hash_operation_t *)r_ctx.first, psa_alg);
	return ret ? FAILED : OK;
}

Error CryptoCore::hash_ctx_update(HashContext &r_ctx, const uint8_t *p_src, size_t p_len) {
	int ret = psa_hash_update((psa_hash_operation_t *)r_ctx.first, p_src, p_len);
	return ret ? FAILED : OK;
}

Error CryptoCore::hash_ctx_finish(HashContext &r_ctx, unsigned char *r_hash) {
	size_t expected = (r_ctx.second == HASH_ALG_MD5) ? 16 : ((r_ctx.second == HASH_ALG_SHA1) ? 20 : 32);
	size_t size = 0;
	int ret = psa_hash_finish((psa_hash_operation_t *)r_ctx.first, r_hash, expected, &size);
	if (ret) {
		psa_hash_abort((psa_hash_operation_t *)r_ctx.first);
		return FAILED;
	}
	ERR_FAIL_COND_V(size != expected, ERR_BUG);
	return OK;
}

// AES256
CryptoCore::AESContext::AESContext() {
	ctx = memalloc_zeroed(sizeof(psa_cipher_operation_t));
}

CryptoCore::AESContext::~AESContext() {
	psa_cipher_abort((psa_cipher_operation_t *)ctx);
	psa_destroy_key(key_id);
	memfree((psa_cipher_operation_t *)ctx);
}

void CryptoCore::AESContext::reset() {
	psa_cipher_abort((psa_cipher_operation_t *)ctx);
	psa_destroy_key(key_id);
	key_id = PSA_KEY_ID_NULL;
	alg = PSA_ALG_NONE;
}

Error CryptoCore::AESContext::setup(Mode p_mode, Cipher p_cipher, const uint8_t *p_key, size_t p_key_length, const uint8_t *p_iv, size_t p_iv_size) {
	reset();
	psa_key_attributes_t attr = PSA_KEY_ATTRIBUTES_INIT;
	switch (p_mode) {
		case Mode::NONE:
			return OK;
		case Mode::ENCRYPT:
		case Mode::DECRYPT:
			break;
		default:
			return ERR_INVALID_PARAMETER;
	}
	switch (p_cipher) {
		case Cipher::CBC:
			alg = PSA_ALG_CBC_NO_PADDING;
			break;
		case Cipher::ECB:
			alg = PSA_ALG_ECB_NO_PADDING;
			break;
		case Cipher::CFB:
			alg = PSA_ALG_CFB;
			break;
		default:
			return ERR_INVALID_PARAMETER;
	}
	psa_set_key_usage_flags(&attr, PSA_KEY_USAGE_ENCRYPT | PSA_KEY_USAGE_DECRYPT);
	psa_set_key_algorithm(&attr, alg);
	psa_set_key_type(&attr, PSA_KEY_TYPE_AES);
	psa_set_key_bits(&attr, p_key_length << 3);
	int ret = psa_import_key(&attr, p_key, p_key_length, &key_id);
	if (ret) {
		return FAILED;
	}
	if (p_mode == Mode::ENCRYPT) {
		ret = psa_cipher_encrypt_setup((psa_cipher_operation_t *)ctx, key_id, alg);
	} else {
		ret = psa_cipher_decrypt_setup((psa_cipher_operation_t *)ctx, key_id, alg);
	}
	if (ret == PSA_SUCCESS && p_iv_size) {
		ret = psa_cipher_set_iv((psa_cipher_operation_t *)ctx, p_iv, p_iv_size);
	}
	if (ret) {
		reset();
		return FAILED;
	}
	return OK;
}

Error CryptoCore::AESContext::update(const uint8_t *p_src, size_t p_src_size, uint8_t *r_dst, size_t p_dst_size) {
	size_t size = 0;
	int ret = psa_cipher_update((psa_cipher_operation_t *)ctx, p_src, p_src_size, r_dst, p_dst_size, &size);
	if (ret) {
		return FAILED;
	}
	ERR_FAIL_COND_V(p_dst_size != size, ERR_BUG);
	return OK;
}

Error CryptoCore::AESContext::finish(uint8_t *r_dst, size_t p_dst_size) {
	size_t size = 0;
	int ret = psa_cipher_finish((psa_cipher_operation_t *)ctx, r_dst, p_dst_size, &size);
	reset();
	if (ret) {
		return FAILED;
	}
	ERR_FAIL_COND_V(p_dst_size != size, ERR_BUG);
	return OK;
}

// CryptoCore
Error CryptoCore::generate_random(uint8_t *r_buffer, size_t p_buffer_len) {
	if (unlikely(!initialized)) {
		// Fall back to raw get_entropy (might affect performance).
		return OS::get_entropy(r_buffer, p_buffer_len);
	}
	int ret = psa_generate_random(r_buffer, p_buffer_len);
	ERR_FAIL_COND_V(ret, FAILED);
	return OK;
}

String CryptoCore::b64_encode_str(const uint8_t *p_src, size_t p_src_len) {
	size_t b64len = p_src_len / 3 * 4 + 4 + 1;
	Vector<uint8_t> b64buff;
	b64buff.resize(b64len);
	uint8_t *w64 = b64buff.ptrw();
	size_t strlen = 0;
	int ret = b64_encode(&w64[0], b64len, &strlen, p_src, p_src_len);
	w64[strlen] = 0;
	return ret ? String() : (const char *)&w64[0];
}

Error CryptoCore::b64_encode(uint8_t *r_dst, size_t p_dst_len, size_t *r_len, const uint8_t *p_src, size_t p_src_len) {
	int ret = mbedtls_base64_encode(r_dst, p_dst_len, r_len, p_src, p_src_len);
	return ret ? FAILED : OK;
}

Error CryptoCore::b64_decode(uint8_t *r_dst, size_t p_dst_len, size_t *r_len, const uint8_t *p_src, size_t p_src_len) {
	int ret = mbedtls_base64_decode(r_dst, p_dst_len, r_len, p_src, p_src_len);
	return ret ? FAILED : OK;
}

Error CryptoCore::md5(const uint8_t *p_src, size_t p_src_len, unsigned char r_hash[16]) {
	ERR_FAIL_COND_V(PSA_HASH_LENGTH(PSA_ALG_MD5) != 16, ERR_BUG);
	size_t size = 0;
	int ret = psa_hash_compute(PSA_ALG_MD5, p_src, p_src_len, r_hash, 16, &size);
	return ret ? FAILED : OK;
}

Error CryptoCore::sha1(const uint8_t *p_src, size_t p_src_len, unsigned char r_hash[20]) {
	ERR_FAIL_COND_V(PSA_HASH_LENGTH(PSA_ALG_SHA_1) != 20, ERR_BUG);
	size_t size = 0;
	int ret = psa_hash_compute(PSA_ALG_SHA_1, p_src, p_src_len, r_hash, 20, &size);
	return ret ? FAILED : OK;
}

Error CryptoCore::sha256(const uint8_t *p_src, size_t p_src_len, unsigned char r_hash[32]) {
	ERR_FAIL_COND_V(PSA_HASH_LENGTH(PSA_ALG_SHA_256) != 32, ERR_BUG);
	size_t size = 0;
	int ret = psa_hash_compute(PSA_ALG_SHA_256, p_src, p_src_len, r_hash, 32, &size);
	return ret ? FAILED : OK;
}

Error CryptoCore::encrypt_cfb(const uint8_t *p_src, uint8_t *r_dst, size_t p_length, const uint8_t *p_key, size_t p_key_length, const uint8_t p_iv[16]) {
	AESContext ctx;
	Error err = ctx.setup(AESContext::Mode::ENCRYPT, AESContext::Cipher::CFB, p_key, p_key_length, p_iv, 16);
	ERR_FAIL_COND_V(err, err);
	err = ctx.update(p_src, p_length, r_dst, p_length);
	ERR_FAIL_COND_V(err, err);
	err = ctx.finish(nullptr, 0);
	ERR_FAIL_COND_V(err, err);
	return OK;
}

Error CryptoCore::decrypt_cfb(const uint8_t *p_src, uint8_t *r_dst, size_t p_length, const uint8_t *p_key, size_t p_key_length, const uint8_t p_iv[16]) {
	AESContext ctx;
	Error err = ctx.setup(AESContext::Mode::DECRYPT, AESContext::Cipher::CFB, p_key, p_key_length, p_iv, 16);
	ERR_FAIL_COND_V(err, err);
	err = ctx.update(p_src, p_length, r_dst, p_length);
	ERR_FAIL_COND_V(err, err);
	err = ctx.finish(nullptr, 0);
	ERR_FAIL_COND_V(err, err);
	return OK;
}

bool CryptoCore::initialized = false;
void CryptoCore::initialize() {
	ERR_FAIL_COND(initialized);
#ifdef GODOT_MBEDTLS_PLATFORM
	godot_mbedtls_platform_init();
#endif

	int status = psa_crypto_init();
	ERR_FAIL_COND_MSG(status != PSA_SUCCESS, "Failed to initialize psa crypto. Cryptographic functions will not work.");
	initialized = true;
}
void CryptoCore::finalize() {
	if (!initialized) {
		return;
	}
	initialized = false;
	mbedtls_psa_crypto_free(); // Not part of PSA for reasons.
#ifdef GODOT_MBEDTLS_PLATFORM
	godot_mbedtls_platform_free();
#endif
}

#ifndef VOLTAIRE_BUILD
extern "C" {
psa_status_t psa_crypto_init(void) { return 0; }
psa_status_t psa_hash_abort(psa_hash_operation_t *operation) { return 0; }
psa_status_t psa_hash_setup(psa_hash_operation_t *operation, psa_algorithm_t alg) { return 0; }
psa_status_t psa_hash_update(psa_hash_operation_t *operation, const uint8_t *input, size_t input_length) { return 0; }
psa_status_t psa_hash_finish(psa_hash_operation_t *operation, uint8_t *hash, size_t hash_size, size_t *hash_length) { return 0; }
psa_status_t psa_hash_compute(psa_algorithm_t alg, const uint8_t *input, size_t input_length, uint8_t *hash, size_t hash_size, size_t *hash_length) { return 0; }
psa_status_t psa_cipher_abort(psa_cipher_operation_t *operation) { return 0; }
psa_status_t psa_destroy_key(psa_key_id_t key) { return 0; }
psa_status_t psa_import_key(const psa_key_attributes_t *attributes, const uint8_t *data, size_t data_length, psa_key_id_t *key) { return 0; }
psa_status_t psa_cipher_decrypt_setup(psa_cipher_operation_t *operation, psa_key_id_t key, psa_algorithm_t alg) { return 0; }
psa_status_t psa_cipher_encrypt_setup(psa_cipher_operation_t *operation, psa_key_id_t key, psa_algorithm_t alg) { return 0; }
psa_status_t psa_cipher_set_iv(psa_cipher_operation_t *operation, const uint8_t *iv, size_t iv_length) { return 0; }
psa_status_t psa_cipher_update(psa_cipher_operation_t *operation, const uint8_t *input, size_t input_length, uint8_t *output, size_t output_size, size_t *output_length) { return 0; }
psa_status_t psa_cipher_finish(psa_cipher_operation_t *operation, uint8_t *output, size_t output_size, size_t *output_length) { return 0; }
psa_status_t psa_generate_random(uint8_t *output, size_t output_size) { return 0; }
void mbedtls_psa_crypto_free(void) {}
int mbedtls_base64_encode(unsigned char *dst, size_t dlen, size_t *olen, const unsigned char *src, size_t slen) { return 0; }
int mbedtls_base64_decode(unsigned char *dst, size_t dlen, size_t *olen, const unsigned char *src, size_t slen) { return 0; }
}
#endif

// hashing_context.cpp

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

Error HashingContext::start(HashType p_type)
{
	ERR_FAIL_COND_V(ctx != nullptr, ERR_ALREADY_IN_USE);
	_create_ctx(p_type);
	ERR_FAIL_NULL_V(ctx, ERR_UNAVAILABLE);
	return CryptoCore::hash_ctx_start(*static_cast<CryptoCore::HashContext*>(ctx));
}

Error HashingContext::update(const Vector<uint8_t>& p_chunk)
{
	ERR_FAIL_NULL_V(ctx, ERR_UNCONFIGURED);
	size_t len = p_chunk.size();
	ERR_FAIL_COND_V(len == 0, FAILED);
	return CryptoCore::hash_ctx_update(*static_cast<CryptoCore::HashContext*>(ctx), p_chunk.ptr(), len);
}

Vector<uint8_t> HashingContext::finish()
{
	ERR_FAIL_NULL_V(ctx, Vector<uint8_t>());
	Vector<uint8_t> out;
	out.resize(type == HASH_MD5 ? 16 : (type == HASH_SHA1 ? 20 : 32));
	Error err = CryptoCore::hash_ctx_finish(*static_cast<CryptoCore::HashContext*>(ctx), out.ptrw());
	_delete_ctx();
	ERR_FAIL_COND_V(err != OK, Vector<uint8_t>());
	return out;
}

void HashingContext::_create_ctx(HashType p_type)
{
	type = p_type;
	switch (type) {
	case HASH_MD5:
		ctx = memnew(CryptoCore::HashContext(CryptoCore::hash_ctx_create(CryptoCore::HASH_ALG_MD5)));
		break;
	case HASH_SHA1:
		ctx = memnew(CryptoCore::HashContext(CryptoCore::hash_ctx_create(CryptoCore::HASH_ALG_SHA1)));
		break;
	case HASH_SHA256:
		ctx = memnew(CryptoCore::HashContext(CryptoCore::hash_ctx_create(CryptoCore::HASH_ALG_SHA256)));
		break;
	default:
		ctx = nullptr;
	}
}

void HashingContext::_delete_ctx()
{
	if (ctx) {
		{ CryptoCore::HashContext* hc = static_cast<CryptoCore::HashContext*>(ctx); CryptoCore::hash_ctx_free(*hc); memdelete(hc); }
		ctx = nullptr;
	}
}

HashingContext::~HashingContext()
{
	_delete_ctx();
}

// aes_context.cpp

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

using AESMode = CryptoCore::AESContext::Mode;
using AESCipher = CryptoCore::AESContext::Cipher;

Error AESContext::start(Mode p_mode, const Vector<uint8_t>& p_key, const Vector<uint8_t>& p_iv)
{
	ERR_FAIL_COND_V_MSG(mode != MODE_MAX, ERR_ALREADY_IN_USE,
		"AESContext already started. Call 'finish' before starting a new one.");
	ERR_FAIL_COND_V_MSG(
		p_mode < 0 || p_mode >= MODE_MAX, ERR_INVALID_PARAMETER, "Invalid mode requested.");
	// Key check.
	int key_bits = p_key.size() << 3;
	ERR_FAIL_COND_V_MSG(key_bits != 128 && key_bits != 256, ERR_INVALID_PARAMETER,
		"AES key must be either 16 or 32 bytes");

	AESMode ctx_mode = AESMode::NONE;
	AESCipher ctx_cipher = AESCipher::NONE;
	switch (p_mode) {
	case MODE_ECB_ENCRYPT:
		ctx_mode = AESMode::ENCRYPT;
		ctx_cipher = AESCipher::ECB;
		break;
	case MODE_ECB_DECRYPT:
		ctx_mode = AESMode::DECRYPT;
		ctx_cipher = AESCipher::ECB;
		break;
	case MODE_CBC_ENCRYPT:
		ctx_mode = AESMode::ENCRYPT;
		ctx_cipher = AESCipher::CBC;
		break;
	case MODE_CBC_DECRYPT:
		ctx_mode = AESMode::DECRYPT;
		ctx_cipher = AESCipher::CBC;
		break;
	default:
		ERR_FAIL_V(ERR_INVALID_PARAMETER);
	}

	// Initialization vector.
	Vector<uint8_t> iv = p_iv;
	ERR_FAIL_COND_V_MSG(ctx_cipher == AESCipher::CBC && iv.size() != 16, ERR_INVALID_PARAMETER,
		"The initialization vector (IV) must be exactly 16 bytes.");
	if (unlikely(ctx_cipher == AESCipher::ECB && iv.size())) {
		WARN_PRINT("ECB mode does not require an initialization vector (IV). Pass an empty IV "
				   "argument when using ECB.");
		iv.clear();
	}
	Error err = ctx.setup(
		ctx_mode, ctx_cipher, p_key.ptr(), p_key.size(), iv.size() ? iv.ptr() : nullptr, iv.size());
	if (err != OK) {
		return err;
	}
	mode = p_mode;
	return OK;
}

Vector<uint8_t> AESContext::update(const Vector<uint8_t>& p_src)

{
	ERR_FAIL_COND_V_MSG(mode < 0 || mode >= MODE_MAX, Vector<uint8_t>(),
		"AESContext not started. Call 'start' before calling 'update'.");
	int len = p_src.size();
	ERR_FAIL_COND_V_MSG(len % 16, Vector<uint8_t>(),
		"The number of bytes to be encrypted must be multiple of 16. Add padding if needed");
	Vector<uint8_t> out;
	out.resize(len);
	Error err = ctx.update(p_src.ptr(), len, out.ptrw(), len);
	ERR_FAIL_COND_V(err != OK, Vector<uint8_t>());
	return out;
}

Vector<uint8_t> AESContext::get_iv_state()
{
	ERR_FAIL_V_MSG(Vector<uint8_t>(), "Calling 'get_iv_state' is no longer supported.");
}

void AESContext::finish()
{
	ctx.finish(nullptr, 0);
	mode = MODE_MAX;
}

// crypto_resource_format.cpp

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

static Ref<Resource> _crypto_res_load(const String& p_path, const String& p_original_path,
	Error* r_error, bool p_use_sub_threads, float* r_progress, ResourceFormatLoader::CacheMode p_cache_mode)
{
	String el = p_path.get_extension().to_lower();
	if (el == "crt") {
		X509Certificate* cert = X509Certificate::create();
		if (cert) {
			cert->load(p_path);
		}
		return cert;
	}
	else if (el == "key") {
		CryptoKey* key = CryptoKey::create();
		if (key) {
			key->load(p_path, false);
		}
		return key;
	}
	else if (el == "pub") {
		CryptoKey* key = CryptoKey::create();
		if (key) {
			key->load(p_path, true);
		}
		return key;
	}
	return nullptr;
}

static bool _crypto_res_handles_type(const String& p_type)
{
	return p_type == "X509Certificate" || p_type == "CryptoKey";
}

static String _crypto_res_get_type(const String& p_path)
{
	String el = p_path.get_extension().to_lower();
	if (el == "crt") {
		return "X509Certificate";
	}
	else if (el == "key" || el == "pub") {
		return "CryptoKey";
	}
	return "";
}

static Error _crypto_res_save(
	const Ref<Resource>& p_resource, const String& p_path, uint32_t p_flags)
{
	Error err;
	Ref<X509Certificate> cert = p_resource;
	Ref<CryptoKey> key = p_resource;
	if (cert.is_valid()) {
		err = cert->save(p_path);
	}
	else if (key.is_valid()) {
		err = key->save(p_path, p_path.has_extension("pub"));
	}
	else {
		ERR_FAIL_V(ERR_INVALID_PARAMETER);
	}
	ERR_FAIL_COND_V_MSG(
		err != OK, err, vformat("Cannot save Crypto resource to file '%s'.", p_path));
	return OK;
}

#define DEFINE_CORE_GENERATED_GLOBALS
#include "main/splash.gen.h"

#ifndef DISABLE_DEPRECATED

Ref<FileAccess> FileAccess::_open_encrypted_bind_compat_98918(
	const String& p_path, ModeFlags p_mode_flags, const Vector<uint8_t>& p_key)
{
	return open_encrypted(p_path, p_mode_flags, p_key, Vector<uint8_t>());
}

Ref<FileAccess> FileAccess::_create_temp_bind_compat_114053(
	int p_mode_flags, const String& p_prefix, const String& p_extension, bool p_keep)
{
	return _create_temp((ModeFlags)p_mode_flags, p_prefix, p_extension, p_keep);
}

void FileAccess::store_8_bind_compat_78289(uint8_t p_dest) { store_8(p_dest); }

void FileAccess::store_16_bind_compat_78289(uint16_t p_dest) { store_16(p_dest); }

void FileAccess::store_32_bind_compat_78289(uint32_t p_dest) { store_32(p_dest); }

void FileAccess::store_64_bind_compat_78289(uint64_t p_dest) { store_64(p_dest); }

void FileAccess::store_buffer_bind_compat_78289(const Vector<uint8_t>& p_buffer)
{
	store_buffer(p_buffer);
}

void FileAccess::store_half_bind_compat_78289(float p_dest) { store_half(p_dest); }

void FileAccess::store_float_bind_compat_78289(float p_dest) { store_float(p_dest); }

void FileAccess::store_double_bind_compat_78289(double p_dest) { store_double(p_dest); }

void FileAccess::store_real_bind_compat_78289(real_t p_real) { store_real(p_real); }

void FileAccess::store_string_bind_compat_78289(const String& p_string) { store_string(p_string); }

void FileAccess::store_line_bind_compat_78289(const String& p_line) { store_line(p_line); }

void FileAccess::store_csv_line_bind_compat_78289(
	const Vector<String>& p_values, const String& p_delim)
{
	store_csv_line(p_values, p_delim);
}

void FileAccess::store_pascal_string_bind_compat_78289(const String& p_string)
{
	store_pascal_string(p_string);
}

String FileAccess::get_as_text_bind_compat_110867(bool p_skip_cr) const
{
	String text = get_as_text();
	if (unlikely(p_skip_cr)) {
		text = text.remove_char('\r');
	}
	return text;
}

void FileAccess::_bind_compatibility_methods() {}

#endif // DISABLE_DEPRECATED

Ref<FileAccess> FileAccess::create(AccessType p_access)
{
	ERR_FAIL_INDEX_V(p_access, ACCESS_MAX, nullptr);
	ERR_FAIL_NULL_V(create_func[p_access], nullptr);

	Ref<FileAccess> ret = create_func[p_access]();
	ret->_set_access_type(p_access);
	return ret;
}

bool FileAccess::exists(const String& p_name)
{
	if (PackedData::is_initialized() && !PackedData::is_disabled() &&
		PackedData::has_path(p_name)) {
		return true;
	}

	// Using file_exists because it's faster than trying to open the file.
	Ref<FileAccess> ret = create_for_path(p_name);
	return ret->file_exists(p_name);
}

void FileAccess::_set_access_type(AccessType p_access) { _access_type = p_access; }

Ref<FileAccess> FileAccess::create_for_path(const String& p_path)
{
	Ref<FileAccess> ret;
	if (p_path.begins_with("res://") || p_path.begins_with("uid://")) {
		ret = create(ACCESS_RESOURCES);
	}
	else if (p_path.begins_with("user://")) {
		ret = create(ACCESS_USERDATA);
	}
	else if (p_path.begins_with("pipe://")) {
		ret = create(ACCESS_PIPE);
	}
	else {
		ret = create(ACCESS_FILESYSTEM);
	}

	return ret;
}

Ref<FileAccess> FileAccess::create_temp(ModeFlags p_mode_flags, const String& p_prefix,
	const String& p_extension, bool p_keep, Error* r_error)
{
	const String ERROR_COMMON_PREFIX = "Error while creating temporary file";

	if (!p_prefix.is_empty() && !p_prefix.is_valid_filename()) {
		*r_error = ERR_FILE_BAD_PATH;
		ERR_FAIL_V_MSG(Ref<FileAccess>(),
			vformat(R"(%s: "%s" is not a valid prefix.)", ERROR_COMMON_PREFIX, p_prefix));
	}

	if (!p_extension.is_empty() && !p_extension.is_valid_filename()) {
		*r_error = ERR_FILE_BAD_PATH;
		ERR_FAIL_V_MSG(Ref<FileAccess>(),
			vformat(R"(%s: "%s" is not a valid extension.)", ERROR_COMMON_PREFIX, p_extension));
	}

	const String TEMP_DIR = OS::get_temp_path();
	String extension = p_extension.trim_prefix(".");

	uint32_t suffix_i = 0;
	String path;
	while (true) {
		String datetime = Time::get_datetime_string_from_system().remove_chars("-T:");
		datetime += itos(Time::get_ticks_usec());
		String suffix = datetime + (suffix_i > 0 ? itos(suffix_i) : "");
		path = TEMP_DIR.path_join((p_prefix.is_empty() ? "" : p_prefix + "-") + suffix +
								  (extension.is_empty() ? "" : "." + extension));
		if (!DirAccess::exists(path)) {
			break;
		}
		suffix_i += 1;
	}

	Error err;
	{
		// Create file first with WRITE mode.
		// Otherwise, it would fail to open with a READ mode.
		Ref<FileAccess> ret = FileAccess::open(path, FileAccess::ModeFlags::WRITE, &err);
		if (err != OK) {
			*r_error = err;
			ERR_FAIL_V_MSG(Ref<FileAccess>(),
				vformat(R"(%s: could not create "%s".)", ERROR_COMMON_PREFIX, path));
		}
		ret->flush();
	}

	// Open then the temp file with the correct mode flag.
	Ref<FileAccess> ret = FileAccess::open(path, p_mode_flags, &err);
	if (err != OK) {
		*r_error = err;
		ERR_FAIL_V_MSG(
			Ref<FileAccess>(), vformat(R"(%s: could not open "%s".)", ERROR_COMMON_PREFIX, path));
	}
	if (ret.is_valid()) {
		ret->_is_temp_file = true;
		ret->_temp_keep_after_use = p_keep;
		ret->_temp_path = ret->get_path_absolute();
	}

	*r_error = OK;
	return ret;
}

Ref<FileAccess> FileAccess::_create_temp(
	ModeFlags p_mode_flags, const String& p_prefix, const String& p_extension, bool p_keep)
{
	return create_temp(p_mode_flags, p_prefix, p_extension, p_keep, &last_file_open_error);
}

void FileAccess::_delete_temp()
{
	if (!_is_temp_file || _temp_keep_after_use) {
		return;
	}

	if (!FileAccess::exists(_temp_path)) {
		return;
	}

	DirAccess::remove_absolute(_temp_path);
}

Error FileAccess::reopen(const String& p_path, int p_mode_flags)
{
	return open_internal(p_path, p_mode_flags);
}

Ref<FileAccess> FileAccess::open(const String& p_path, int p_mode_flags, Error* r_error)
{
	// try packed data first

	Ref<FileAccess> ret;
	if (!(p_mode_flags & WRITE) && !(p_mode_flags & SKIP_PACK) && PackedData::is_initialized() &&
		!PackedData::is_disabled()) {
		ret = PackedData::try_open_path(p_path);
		if (ret.is_valid()) {
			if (r_error) {
				*r_error = OK;
			}
			return ret;
		}
	}

	ret = create_for_path(p_path);
	Error err = ret->open_internal(p_path, p_mode_flags & ~SKIP_PACK);

	if (r_error) {
		*r_error = err;
	}
	if (err != OK) {
		ret.unref();
	}

	return ret;
}

Ref<FileAccess> FileAccess::_open(const String& p_path, ModeFlags p_mode_flags)
{
	Error err = OK;
	Ref<FileAccess> fa = open(p_path, p_mode_flags, &err);
	last_file_open_error = err;
	if (err) {
		return Ref<FileAccess>();
	}
	return fa;
}

Ref<FileAccess> FileAccess::open_encrypted(const String& p_path, ModeFlags p_mode_flags,
	const Vector<uint8_t>& p_key, const Vector<uint8_t>& p_iv)
{
	Ref<FileAccess> fa = _open(p_path, p_mode_flags);
	if (fa.is_null()) {
		return fa;
	}

	Ref<FileAccessEncrypted> fae;
	fae.instantiate();
	Error err = fae->open_and_parse(fa, p_key,
		(p_mode_flags == WRITE) ? FileAccessEncrypted::MODE_WRITE_AES256
								: FileAccessEncrypted::MODE_READ,
		true, p_iv);
	last_file_open_error = err;
	if (err) {
		return Ref<FileAccess>();
	}
	return fae;
}

Ref<FileAccess> FileAccess::open_encrypted_pass(
	const String& p_path, ModeFlags p_mode_flags, const String& p_pass)
{
	Ref<FileAccess> fa = _open(p_path, p_mode_flags);
	if (fa.is_null()) {
		return fa;
	}

	Ref<FileAccessEncrypted> fae;
	fae.instantiate();
	Error err = fae->open_and_parse_password(fa, p_pass,
		(p_mode_flags == WRITE) ? FileAccessEncrypted::MODE_WRITE_AES256
								: FileAccessEncrypted::MODE_READ);
	last_file_open_error = err;
	if (err) {
		return Ref<FileAccess>();
	}
	return fae;
}

Ref<FileAccess> FileAccess::open_compressed(
	const String& p_path, ModeFlags p_mode_flags, CompressionMode p_compress_mode)
{
	Ref<FileAccessCompressed> fac;
	fac.instantiate();
	fac->configure("GCPF", (Compression::Mode)p_compress_mode);
	Error err = fac->open_internal(p_path, p_mode_flags);
	last_file_open_error = err;
	if (err) {
		return Ref<FileAccess>();
	}

	return fac;
}

Error FileAccess::get_open_error() { return last_file_open_error; }

FileAccess::CreateFunc FileAccess::get_create_func(AccessType p_access)
{
	return create_func[p_access];
}

FileAccess::AccessType FileAccess::get_access_type() const { return _access_type; }

String FileAccess::fix_path(const String& p_path) const
{
	// Helper used by file accesses that use a single filesystem.

	String r_path = p_path.replace_char('\\', '/');

	switch (_access_type) {
	case ACCESS_RESOURCES: {
		if (ProjectSettings::is_initialized()) {
			if (r_path.begins_with("uid://")) {
				ResourceUID::ID uid = ResourceUID::text_to_id(r_path);
				if (ResourceUID::has_id(uid)) {
					r_path = ResourceUID::get_id_path(uid);
				}
				else {
					r_path.clear();
				}
			}

			if (r_path.begins_with("res://")) {
				String resource_path = ProjectSettings::get_resource_path();
				if (!resource_path.is_empty()) {
					return r_path.replace("res:/", resource_path);
				}
				return r_path.replace("res://", "");
			}
		}

	} break;
	case ACCESS_USERDATA: {
		if (r_path.begins_with("user://")) {
			String data_dir = OS::get_user_data_dir();
			if (!data_dir.is_empty()) {
				return r_path.replace("user:/", data_dir);
			}
			return r_path.replace("user://", "");
		}

	} break;
	case ACCESS_PIPE: {
		return r_path;
	} break;
	case ACCESS_FILESYSTEM: {
		return r_path;
	} break;
	case ACCESS_MAX:
		break; // Can't happen, but silences warning
	}

	return r_path;
}

/* these are all implemented for ease of porting, then can later be optimized */
uint8_t FileAccess::get_8() const
{
	uint8_t data = 0;
	get_buffer(&data, sizeof(uint8_t));

	return data;
}

uint16_t FileAccess::get_16() const
{
	uint16_t data = 0;
	get_buffer(reinterpret_cast<uint8_t*>(&data), sizeof(uint16_t));

	if (big_endian) {
		data = BSWAP16(data);
	}

	return data;
}

uint32_t FileAccess::get_32() const
{
	uint32_t data = 0;
	get_buffer(reinterpret_cast<uint8_t*>(&data), sizeof(uint32_t));

	if (big_endian) {
		data = BSWAP32(data);
	}

	return data;
}

uint64_t FileAccess::get_64() const
{
	uint64_t data = 0;
	get_buffer(reinterpret_cast<uint8_t*>(&data), sizeof(uint64_t));

	if (big_endian) {
		data = BSWAP64(data);
	}

	return data;
}

float FileAccess::get_half() const { return Math::half_to_float(get_16()); }

float FileAccess::get_float() const
{
	MarshallFloat m;
	m.i = get_32();
	return m.f;
}

real_t FileAccess::get_real() const
{
	if (real_is_double) {
		return get_double();
	}
	else {
		return get_float();
	}
}

double FileAccess::get_double() const
{
	MarshallDouble m;
	m.l = get_64();
	return m.d;
}

String FileAccess::get_token() const
{
	CharString token;

	uint8_t c = get_8();

	while (!eof_reached()) {
		if (c <= ' ') {
			if (token.length()) {
				break;
			}
		}
		else {
			token += char(c);
		}
		c = get_8();
	}

	return String::utf8(token.get_data());
}

String FileAccess::get_line() const
{
	Vector<char> line_vec;
	char stack_buffer[256];
	char* buffer = stack_buffer;
	int64_t capacity = std_size(stack_buffer);
	int64_t written = 0;

	auto push_char = [&](char p_char) {
		if (written >= capacity) {
			ERR_FAIL_COND(line_vec.resize(Math::next_power_of_2((uint64_t)1 + (uint64_t)written)) != OK);
			if (buffer == stack_buffer) {
				for (int64_t i = 0; i < written; i++) {
					line_vec.write[i] = stack_buffer[i];
				}
			}
			buffer = line_vec.ptrw();
			capacity = line_vec.size();
			ERR_FAIL_COND(written >= capacity);
		}
		buffer[written++] = p_char;
	};

	uint8_t c = get_8();

	while (!eof_reached()) {
		if (c == '\r' || c == '\n' || c == '\0' || get_error() != OK) {
			if (c == '\r') {
				const uint64_t prev_pos = get_position() - 1;
				if (unlikely(get_8() != '\n')) {
					const_cast<FileAccess*>(this)->seek(prev_pos);
					get_8();
				}
			}
			push_char(0);
			return String::utf8(buffer);
		}
		else {
			push_char(char(c));
		}

		c = get_8();
	}
	push_char(0);
	return String::utf8(buffer);
}

Vector<String> FileAccess::get_csv_line(const String& p_delim) const
{
	ERR_FAIL_COND_V_MSG(p_delim.length() != 1, Vector<String>(),
		"Only single character delimiters are supported to parse CSV lines.");
	ERR_FAIL_COND_V_MSG(p_delim[0] == '"', Vector<String>(),
		"The double quotation mark character (\") is not supported as a delimiter for CSV lines.");

	String line;

	// CSV can support entries with line breaks as long as they are enclosed
	// in double quotes. So our "line" might be more than a single line in the
	// text file.
	int qc = 0;
	do {
		if (eof_reached()) {
			break;
		}
		line += get_line() + "\n";
		qc = 0;
		for (int i = 0; i < line.length(); i++) {
			if (line[i] == '"') {
				qc++;
			}
		}
	} while (qc % 2);

	// Remove the extraneous newline we've added above.
	line = line.substr(0, line.length() - 1);

	Vector<String> strings;

	bool in_quote = false;
	String current;
	for (int i = 0; i < line.length(); i++) {
		char32_t c = line[i];
		// A delimiter ends the current entry, unless it's in a quoted string.
		if (!in_quote && c == p_delim[0]) {
			strings.push_back(current);
			current = String();
		}
		else if (c == '"') {
			// Doubled quotes are escapes for intentional quotes in the string.
			if (line[i + 1] == '"' && in_quote) {
				current += '"';
				i++;
			}
			else {
				in_quote = !in_quote;
			}
		}
		else {
			current += c;
		}
	}

	if (in_quote) {
		WARN_PRINT(
			vformat("Reached end of file before closing '\"' in CSV file '%s'.", get_path()));
	}

	strings.push_back(current);

	return strings;
}

String FileAccess::get_as_text() const
{
	uint64_t original_pos = get_position();
	const_cast<FileAccess*>(this)->seek(0);

	String text = get_as_utf8_string();

	const_cast<FileAccess*>(this)->seek(original_pos);

	return text;
}

Vector<uint8_t> FileAccess::get_buffer(int64_t p_length) const
{
	Vector<uint8_t> data;

	ERR_FAIL_COND_V_MSG(p_length < 0, data, "Length of buffer cannot be smaller than 0.");
	if (p_length == 0) {
		return data;
	}

	data.reserve_exact(p_length);
	Error err = data.resize(p_length);
	ERR_FAIL_COND_V_MSG(err != OK, data, vformat("Can't resize data to %d elements.", p_length));

	uint8_t* w = data.ptrw();
	int64_t len = get_buffer(w, p_length);

	if (len < p_length) {
		data.resize(len);
	}

	return data;
}

String FileAccess::get_as_utf8_string() const
{
	Vector<uint8_t> sourcef;
	uint64_t len = get_length();
	sourcef.resize(len + 1);

	uint8_t* w = sourcef.ptrw();
	uint64_t r = get_buffer(w, len);
	ERR_FAIL_COND_V(r != len, String());
	w[len] = 0;

	String s;
	s.append_utf8((const char*)w, len);
	return s;
}

bool FileAccess::store_8(uint8_t p_dest) { return store_buffer(&p_dest, sizeof(uint8_t)); }

bool FileAccess::store_16(uint16_t p_dest)
{
	if (big_endian) {
		p_dest = BSWAP16(p_dest);
	}

	return store_buffer(reinterpret_cast<uint8_t*>(&p_dest), sizeof(uint16_t));
}

bool FileAccess::store_32(uint32_t p_dest)
{
	if (big_endian) {
		p_dest = BSWAP32(p_dest);
	}

	return store_buffer(reinterpret_cast<uint8_t*>(&p_dest), sizeof(uint32_t));
}

bool FileAccess::store_64(uint64_t p_dest)
{
	if (big_endian) {
		p_dest = BSWAP64(p_dest);
	}

	return store_buffer(reinterpret_cast<uint8_t*>(&p_dest), sizeof(uint64_t));
}

bool FileAccess::store_real(real_t p_real)
{
	if constexpr (sizeof(real_t) == 4) {
		return store_float(p_real);
	}
	else {
		return store_double(p_real);
	}
}

bool FileAccess::store_half(float p_dest) { return store_16(Math::make_half_float(p_dest)); }

bool FileAccess::store_float(float p_dest)
{
	MarshallFloat m;
	m.f = p_dest;
	return store_32(m.i);
}

bool FileAccess::store_double(double p_dest)
{
	MarshallDouble m;
	m.d = p_dest;
	return store_64(m.l);
}

uint64_t FileAccess::get_modified_time(const String& p_file)
{
	if (PackedData::is_initialized() && !PackedData::is_disabled() &&
		(PackedData::has_path(p_file) || PackedData::has_directory(p_file))) {
		return 0;
	}

	Ref<FileAccess> fa = create_for_path(p_file);
	ERR_FAIL_COND_V_MSG(
		fa.is_null(), 0, vformat("Cannot create FileAccess for path '%s'.", p_file));

	return fa->_get_modified_time(p_file);
}

uint64_t FileAccess::get_access_time(const String& p_file)
{
	if (PackedData::is_initialized() && !PackedData::is_disabled() &&
		(PackedData::has_path(p_file) || PackedData::has_directory(p_file))) {
		return 0;
	}

	Ref<FileAccess> fa = create_for_path(p_file);
	ERR_FAIL_COND_V_MSG(fa.is_null(), 0, "Cannot create FileAccess for path '" + p_file + "'.");

	return fa->_get_access_time(p_file);
}

int64_t FileAccess::get_size(const String& p_file)
{
	if (PackedData::is_initialized() && !PackedData::is_disabled() &&
		(PackedData::has_path(p_file) || PackedData::has_directory(p_file))) {
		return PackedData::get_size(p_file);
	}

	Ref<FileAccess> fa = create_for_path(p_file);
	ERR_FAIL_COND_V_MSG(fa.is_null(), -1, "Cannot create FileAccess for path '" + p_file + "'.");

	return fa->_get_size(p_file);
}

uint32_t FileAccess::get_unix_permissions(const String& p_file)
{
	if (PackedData::is_initialized() && !PackedData::is_disabled() &&
		(PackedData::has_path(p_file) || PackedData::has_directory(p_file))) {
		return 0;
	}

	Ref<FileAccess> fa = create_for_path(p_file);
	ERR_FAIL_COND_V_MSG(
		fa.is_null(), 0, vformat("Cannot create FileAccess for path '%s'.", p_file));

	return fa->_get_unix_permissions(p_file);
}

Error FileAccess::set_unix_permissions(const String& p_file, uint32_t p_permissions)
{
	if (PackedData::is_initialized() && !PackedData::is_disabled() &&
		(PackedData::has_path(p_file) || PackedData::has_directory(p_file))) {
		return ERR_UNAVAILABLE;
	}

	Ref<FileAccess> fa = create_for_path(p_file);
	ERR_FAIL_COND_V_MSG(
		fa.is_null(), ERR_CANT_CREATE, vformat("Cannot create FileAccess for path '%s'.", p_file));

	Error err = fa->_set_unix_permissions(p_file, p_permissions);
	return err;
}

bool FileAccess::get_hidden_attribute(const String& p_file)
{
	if (PackedData::is_initialized() && !PackedData::is_disabled() &&
		(PackedData::has_path(p_file) || PackedData::has_directory(p_file))) {
		return false;
	}

	Ref<FileAccess> fa = create_for_path(p_file);
	ERR_FAIL_COND_V_MSG(
		fa.is_null(), false, vformat("Cannot create FileAccess for path '%s'.", p_file));

	return fa->_get_hidden_attribute(p_file);
}

Error FileAccess::set_hidden_attribute(const String& p_file, bool p_hidden)
{
	if (PackedData::is_initialized() && !PackedData::is_disabled() &&
		(PackedData::has_path(p_file) || PackedData::has_directory(p_file))) {
		return ERR_UNAVAILABLE;
	}

	Ref<FileAccess> fa = create_for_path(p_file);
	ERR_FAIL_COND_V_MSG(
		fa.is_null(), ERR_CANT_CREATE, vformat("Cannot create FileAccess for path '%s'.", p_file));

	Error err = fa->_set_hidden_attribute(p_file, p_hidden);
	return err;
}

bool FileAccess::get_read_only_attribute(const String& p_file)
{
	if (PackedData::is_initialized() && !PackedData::is_disabled() &&
		(PackedData::has_path(p_file) || PackedData::has_directory(p_file))) {
		return false;
	}

	Ref<FileAccess> fa = create_for_path(p_file);
	ERR_FAIL_COND_V_MSG(
		fa.is_null(), false, vformat("Cannot create FileAccess for path '%s'.", p_file));

	return fa->_get_read_only_attribute(p_file);
}

Error FileAccess::set_read_only_attribute(const String& p_file, bool p_ro)
{
	if (PackedData::is_initialized() && !PackedData::is_disabled() &&
		(PackedData::has_path(p_file) || PackedData::has_directory(p_file))) {
		return ERR_UNAVAILABLE;
	}

	Ref<FileAccess> fa = create_for_path(p_file);
	ERR_FAIL_COND_V_MSG(
		fa.is_null(), ERR_CANT_CREATE, vformat("Cannot create FileAccess for path '%s'.", p_file));

	Error err = fa->_set_read_only_attribute(p_file, p_ro);
	return err;
}

Vector<uint8_t> FileAccess::get_extended_attribute(
	const String& p_file, const String& p_attribute_name)
{
	if (PackedData::is_initialized() && !PackedData::is_disabled() &&
		(PackedData::has_path(p_file) || PackedData::has_directory(p_file))) {
		return Vector<uint8_t>();
	}

	Ref<FileAccess> fa = create_for_path(p_file);
	ERR_FAIL_COND_V_MSG(fa.is_null(), Vector<uint8_t>(),
		vformat("Cannot create FileAccess for path '%s'.", p_file));

	return fa->_get_extended_attribute(p_file, p_attribute_name);
}

String FileAccess::get_extended_attribute_string(
	const String& p_file, const String& p_attribute_name)
{
	if (PackedData::is_initialized() && !PackedData::is_disabled() &&
		(PackedData::has_path(p_file) || PackedData::has_directory(p_file))) {
		return String();
	}

	Ref<FileAccess> fa = create_for_path(p_file);
	ERR_FAIL_COND_V_MSG(
		fa.is_null(), String(), vformat("Cannot create FileAccess for path '%s'.", p_file));

	Vector<uint8_t> data = fa->_get_extended_attribute(p_file, p_attribute_name);
	if (data.is_empty()) {
		return String();
	}
	return String::utf8((const char*)data.ptr(), data.size());
}

Error FileAccess::set_extended_attribute(
	const String& p_file, const String& p_attribute_name, const Vector<uint8_t>& p_data)
{
	if (PackedData::is_initialized() && !PackedData::is_disabled() &&
		(PackedData::has_path(p_file) || PackedData::has_directory(p_file))) {
		return ERR_UNAVAILABLE;
	}

	Ref<FileAccess> fa = create_for_path(p_file);
	ERR_FAIL_COND_V_MSG(
		fa.is_null(), ERR_CANT_CREATE, vformat("Cannot create FileAccess for path '%s'.", p_file));

	return fa->_set_extended_attribute(p_file, p_attribute_name, p_data);
}

Error FileAccess::set_extended_attribute_string(
	const String& p_file, const String& p_attribute_name, const String& p_data)
{
	if (PackedData::is_initialized() && !PackedData::is_disabled() &&
		(PackedData::has_path(p_file) || PackedData::has_directory(p_file))) {
		return ERR_UNAVAILABLE;
	}

	Ref<FileAccess> fa = create_for_path(p_file);
	ERR_FAIL_COND_V_MSG(
		fa.is_null(), ERR_CANT_CREATE, vformat("Cannot create FileAccess for path '%s'.", p_file));

	Vector<uint8_t> data;
	CharString cs = p_data.utf8();
	data.resize(cs.size());
	if (cs.size() > 0) {
		memcpy(data.ptrw(), cs.get_data(), cs.size());
	}

	return fa->_set_extended_attribute(p_file, p_attribute_name, data);
}

Error FileAccess::remove_extended_attribute(const String& p_file, const String& p_attribute_name)
{
	if (PackedData::is_initialized() && !PackedData::is_disabled() &&
		(PackedData::has_path(p_file) || PackedData::has_directory(p_file))) {
		return ERR_UNAVAILABLE;
	}

	Ref<FileAccess> fa = create_for_path(p_file);
	ERR_FAIL_COND_V_MSG(
		fa.is_null(), ERR_CANT_CREATE, vformat("Cannot create FileAccess for path '%s'.", p_file));

	return fa->_remove_extended_attribute(p_file, p_attribute_name);
}

Vector<String> FileAccess::get_extended_attributes_list(const String& p_file)
{
	if (PackedData::is_initialized() && !PackedData::is_disabled() &&
		(PackedData::has_path(p_file) || PackedData::has_directory(p_file))) {
		return Vector<String>();
	}

	Ref<FileAccess> fa = create_for_path(p_file);
	ERR_FAIL_COND_V_MSG(
		fa.is_null(), Vector<String>(), vformat("Cannot create FileAccess for path '%s'.", p_file));

	return fa->_get_extended_attributes_list(p_file);
}

bool FileAccess::store_string(const String& p_string)
{
	if (p_string.length() == 0) {
		return true;
	}

	CharString cs = p_string.utf8();
	return store_buffer((uint8_t*)&cs[0], cs.length());
}

bool FileAccess::store_pascal_string(const String& p_string)
{
	CharString cs = p_string.utf8();
	return store_32(cs.length()) && store_buffer((uint8_t*)&cs[0], cs.length());
}

String FileAccess::get_pascal_string()
{
	uint32_t sl = get_32();
	CharString cs;
	cs.resize_uninitialized(sl + 1);
	get_buffer((uint8_t*)cs.ptr(), sl);
	cs[sl] = 0;

	return String::utf8(cs.ptr(), sl);
}

bool FileAccess::store_line(const String& p_line) { return store_string(p_line) && store_8('\n'); }

bool FileAccess::store_csv_line(const Vector<String>& p_values, const String& p_delim)
{
	ERR_FAIL_COND_V(p_delim.length() != 1, false);

	String line = "";
	int size = p_values.size();
	for (int i = 0; i < size; ++i) {
		String value = p_values[i];

		if (value.contains_char('"') || value.contains(p_delim) || value.contains_char('\n')) {
			value = "\"" + value.replace("\"", "\"\"") + "\"";
		}
		if (i < size - 1) {
			value += p_delim;
		}

		line += value;
	}

	return store_line(line);
}

bool FileAccess::store_buffer(const Vector<uint8_t>& p_buffer)
{
	uint64_t len = p_buffer.size();
	if (len == 0) {
		return true;
	}

	const uint8_t* r = p_buffer.ptr();

	return store_buffer(r, len);
}

bool FileAccess::store_buffer(const uint8_t* p_src, uint64_t p_length)
{
	ERR_FAIL_COND_V(!p_src && p_length > 0, false);
	for (uint64_t i = 0; i < p_length; i++) {
		if (unlikely(!store_8(p_src[i]))) {
			return false;
		}
	}
	return true;
}

Vector<uint8_t> FileAccess::get_file_as_bytes(const String& p_path, Error* r_error)
{
	Ref<FileAccess> f = FileAccess::open(p_path, READ, r_error);
	if (f.is_null()) {
		if (r_error) { // if error requested, do not throw error
			return Vector<uint8_t>();
		}
		ERR_FAIL_V_MSG(
			Vector<uint8_t>(), vformat("Can't open file from path '%s'.", String(p_path)));
	}
	Vector<uint8_t> data;
	data.reserve_exact(f->get_length());
	data.resize(f->get_length());
	f->get_buffer(data.ptrw(), data.size());
	return data;
}

String FileAccess::get_file_as_string(const String& p_path, Error* r_error)
{
	Error err;
	Vector<uint8_t> array = get_file_as_bytes(p_path, &err);
	if (r_error) {
		*r_error = err;
	}
	if (err != OK) {
		if (r_error) {
			return String();
		}
		ERR_FAIL_V_MSG(
			String(), vformat("Can't get file as string from path '%s'.", String(p_path)));
	}

	String ret;
	ret.append_utf8((const char*)array.ptr(), array.size());
	return ret;
}

String FileAccess::get_md5(const String& p_file)
{
	Ref<FileAccess> f = FileAccess::open(p_file, READ);
	if (f.is_null()) {
		return String();
	}

	CryptoCore::HashContext ctx = CryptoCore::hash_ctx_create(CryptoCore::HASH_ALG_MD5);
	CryptoCore::hash_ctx_start(ctx);

	unsigned char step[32768];

	while (true) {
		uint64_t br = f->get_buffer(step, 32768);
		if (br > 0) {
			CryptoCore::hash_ctx_update(ctx, step, br);
		}
		if (br < 4096) {
			break;
		}
	}

	unsigned char hash[16];
	CryptoCore::hash_ctx_finish(ctx, hash);
	CryptoCore::hash_ctx_free(ctx);

	return String::md5(hash);
}

String FileAccess::get_multiple_md5(const Vector<String>& p_file)
{
	CryptoCore::HashContext ctx = CryptoCore::hash_ctx_create(CryptoCore::HASH_ALG_MD5);
	CryptoCore::hash_ctx_start(ctx);

	for (int i = 0; i < p_file.size(); i++) {
		Ref<FileAccess> f = FileAccess::open(p_file[i], READ);
		ERR_CONTINUE(f.is_null());

		unsigned char step[32768];

		while (true) {
			uint64_t br = f->get_buffer(step, 32768);
			if (br > 0) {
				CryptoCore::hash_ctx_update(ctx, step, br);
			}
			if (br < 4096) {
				break;
			}
		}
	}

	unsigned char hash[16];
	CryptoCore::hash_ctx_finish(ctx, hash);
	CryptoCore::hash_ctx_free(ctx);

	return String::md5(hash);
}

String FileAccess::get_sha256(const String& p_file)
{
	Ref<FileAccess> f = FileAccess::open(p_file, READ);
	if (f.is_null()) {
		return String();
	}

	CryptoCore::HashContext ctx = CryptoCore::hash_ctx_create(CryptoCore::HASH_ALG_SHA256);
	CryptoCore::hash_ctx_start(ctx);

	unsigned char step[32768];

	while (true) {
		uint64_t br = f->get_buffer(step, 32768);
		if (br > 0) {
			CryptoCore::hash_ctx_update(ctx, step, br);
		}
		if (br < 4096) {
			break;
		}
	}

	unsigned char hash[32];
	CryptoCore::hash_ctx_finish(ctx, hash);
	CryptoCore::hash_ctx_free(ctx);

	return String::hex_encode_buffer(hash, 32);
}

FileAccess::~FileAccess() { _delete_temp(); }

#include <thirdparty/misc/fastlz.h>

#include <zstd.h>

#ifdef BROTLI_ENABLED
#include <brotli/decode.h>
#endif

static ZSTD_DCtx *_get_tls_zstd_dctx(bool p_ldm, int p_win_log) {
	thread_local std::unique_ptr<ZSTD_DCtx, size_t (*)(ZSTD_DCtx *)> tls_dctx(nullptr, &ZSTD_freeDCtx);
	thread_local bool tls_ldm = false;
	thread_local int tls_win_log = 0;
	if (!tls_dctx || tls_ldm != p_ldm || tls_win_log != p_win_log) {
		tls_dctx.reset(ZSTD_createDCtx());
		if (p_ldm) {
			ZSTD_DCtx_setParameter(tls_dctx.get(), ZSTD_d_windowLogMax, p_win_log);
		}
		tls_ldm = p_ldm;
		tls_win_log = p_win_log;
	}
	return tls_dctx.get();
}

int64_t Compression::compress(uint8_t *p_dst, const uint8_t *p_src, int64_t p_src_size, Mode p_mode) {
	switch (p_mode) {
		case MODE_BROTLI: {
			ERR_FAIL_V_MSG(-1, "Only brotli decompression is supported.");
		} break;
		case MODE_FASTLZ: {
			ERR_FAIL_COND_V_MSG(p_src_size > INT32_MAX, -1, "Cannot compress a FastLZ/LZ77 file 2 GiB or larger. LZ77 supports larger files, but FastLZ's implementation uses C++ `int` so is limited to 2 GiB. Consider using Zstd instead.");
			if (p_src_size < 16) {
				uint8_t src[16];
				memset(&src[p_src_size], 0, 16 - p_src_size);
				memcpy(src, p_src, p_src_size);
				return fastlz_compress(src, 16, p_dst);
			} else {
				return fastlz_compress(p_src, p_src_size, p_dst);
			}

		} break;
		case MODE_DEFLATE:
		case MODE_GZIP: {
			ERR_FAIL_COND_V_MSG(p_src_size > INT32_MAX, -1, "Cannot compress a Deflate or GZip file 2 GiB or larger. Deflate and GZip are both limited to 4 GiB, and ZLib's implementation uses C++ `int` so is limited to 2 GiB. Consider using Zstd instead.");
			int window_bits = p_mode == MODE_DEFLATE ? 15 : 15 + 16;

			z_stream strm;
			strm.zalloc = zipio_alloc;
			strm.zfree = zipio_free;
			strm.opaque = Z_NULL;
			int level = p_mode == MODE_DEFLATE ? zlib_level : gzip_level;
			int err = deflateInit2(&strm, level, Z_DEFLATED, window_bits, 8, Z_DEFAULT_STRATEGY);
			if (err != Z_OK) {
				return -1;
			}

			strm.avail_in = p_src_size;
			int aout = deflateBound(&strm, p_src_size);
			strm.avail_out = aout;
			strm.next_in = (Bytef *)p_src;
			strm.next_out = p_dst;
			deflate(&strm, Z_FINISH);
			aout = aout - strm.avail_out;
			deflateEnd(&strm);
			return aout;

		} break;
		case MODE_ZSTD: {
			ZSTD_CCtx *cctx = ZSTD_createCCtx();
			ZSTD_CCtx_setParameter(cctx, ZSTD_c_compressionLevel, zstd_level);
			if (zstd_long_distance_matching) {
				ZSTD_CCtx_setParameter(cctx, ZSTD_c_enableLongDistanceMatching, 1);
				ZSTD_CCtx_setParameter(cctx, ZSTD_c_windowLog, zstd_window_log_size);
			}
			const int64_t max_dst_size = get_max_compressed_buffer_size(p_src_size, MODE_ZSTD);
			const size_t ret = ZSTD_compressCCtx(cctx, p_dst, max_dst_size, p_src, p_src_size, zstd_level);
			ZSTD_freeCCtx(cctx);
			return (int64_t)ret;
		} break;
	}

	ERR_FAIL_V(-1);
}

int64_t Compression::get_max_compressed_buffer_size(int64_t p_src_size, Mode p_mode) {
	switch (p_mode) {
		case MODE_BROTLI: {
			ERR_FAIL_V_MSG(-1, "Only brotli decompression is supported.");
		} break;
		case MODE_FASTLZ: {
			ERR_FAIL_COND_V_MSG(p_src_size > INT32_MAX, -1, "Cannot compress a FastLZ/LZ77 file 2 GiB or larger. LZ77 supports larger files, but FastLZ's implementation uses C++ `int` so is limited to 2 GiB. Consider using Zstd instead.");
			int ss = p_src_size + p_src_size * 6 / 100;
			if (ss < 66) {
				ss = 66;
			}
			return ss;

		} break;
		case MODE_DEFLATE:
		case MODE_GZIP: {
			ERR_FAIL_COND_V_MSG(p_src_size > INT32_MAX, -1, "Cannot compress a Deflate or GZip file 2 GiB or larger. Deflate and GZip are both limited to 4 GiB, and ZLib's implementation uses C++ `int` so is limited to 2 GiB. Consider using Zstd instead.");
			int window_bits = p_mode == MODE_DEFLATE ? 15 : 15 + 16;

			z_stream strm;
			strm.zalloc = zipio_alloc;
			strm.zfree = zipio_free;
			strm.opaque = Z_NULL;
			int err = deflateInit2(&strm, Z_DEFAULT_COMPRESSION, Z_DEFLATED, window_bits, 8, Z_DEFAULT_STRATEGY);
			if (err != Z_OK) {
				return -1;
			}
			int aout = deflateBound(&strm, p_src_size);
			deflateEnd(&strm);
			return aout;
		} break;
		case MODE_ZSTD: {
			return ZSTD_compressBound(p_src_size);
		} break;
	}

	ERR_FAIL_V(-1);
}

int64_t Compression::decompress(uint8_t *p_dst, int64_t p_dst_max_size, const uint8_t *p_src, int64_t p_src_size, Mode p_mode) {
	switch (p_mode) {
		case MODE_BROTLI: {
#ifdef BROTLI_ENABLED
			size_t ret_size = p_dst_max_size;
			BrotliDecoderResult res = BrotliDecoderDecompress(p_src_size, p_src, &ret_size, p_dst);
			ERR_FAIL_COND_V(res != BROTLI_DECODER_RESULT_SUCCESS, -1);
			return ret_size;
#else
			ERR_FAIL_V_MSG(-1, "Godot was compiled without brotli support.");
#endif
		} break;
		case MODE_FASTLZ: {
			ERR_FAIL_COND_V_MSG(p_dst_max_size > INT32_MAX, -1, "Cannot decompress a FastLZ/LZ77 file 2 GiB or larger. LZ77 supports larger files, but FastLZ's implementation uses C++ `int` so is limited to 2 GiB. Consider using Zstd instead.");
			int ret_size = 0;

			if (p_dst_max_size < 16) {
				uint8_t dst[16];
				fastlz_decompress(p_src, p_src_size, dst, 16);
				memcpy(p_dst, dst, p_dst_max_size);
				ret_size = p_dst_max_size;
			} else {
				ret_size = fastlz_decompress(p_src, p_src_size, p_dst, p_dst_max_size);
			}
			return ret_size;
		} break;
		case MODE_DEFLATE:
		case MODE_GZIP: {
			ERR_FAIL_COND_V_MSG(p_dst_max_size > INT32_MAX, -1, "Cannot decompress a Deflate or GZip file 2 GiB or larger. Deflate and GZip are both limited to 4 GiB, and ZLib's implementation uses C++ `int` so is limited to 2 GiB. Consider using Zstd instead.");
			int window_bits = p_mode == MODE_DEFLATE ? 15 : 15 + 16;

			z_stream strm;
			strm.zalloc = zipio_alloc;
			strm.zfree = zipio_free;
			strm.opaque = Z_NULL;
			strm.avail_in = 0;
			strm.next_in = Z_NULL;
			int err = inflateInit2(&strm, window_bits);
			ERR_FAIL_COND_V(err != Z_OK, -1);

			strm.avail_in = p_src_size;
			strm.avail_out = p_dst_max_size;
			strm.next_in = (Bytef *)p_src;
			strm.next_out = p_dst;

			err = inflate(&strm, Z_FINISH);
			int total = strm.total_out;
			inflateEnd(&strm);
			ERR_FAIL_COND_V(err != Z_STREAM_END, -1);
			return total;
		} break;
		case MODE_ZSTD: {
			size_t ret = ZSTD_decompressDCtx(_get_tls_zstd_dctx(zstd_long_distance_matching, zstd_window_log_size), p_dst, p_dst_max_size, p_src, p_src_size);
			return (int64_t)ret;
		} break;
	}

	ERR_FAIL_V(-1);
}

/**
	This will handle both Gzip and Deflate streams. It will automatically allocate the output buffer into the provided p_dst_vect Vector.
	This is required for compressed data whose final uncompressed size is unknown, as is the case for HTTP response bodies.
	This is much slower however than using Compression::decompress because it may result in multiple full copies of the output buffer.
*/
int Compression::decompress_dynamic(Vector<uint8_t> *p_dst_vect, int64_t p_max_dst_size, const uint8_t *p_src, int64_t p_src_size, Mode p_mode) {
	uint8_t *dst = nullptr;
	int out_mark = 0;

	ERR_FAIL_COND_V(p_src_size <= 0, Z_DATA_ERROR);

	if (p_mode == MODE_BROTLI) {
#ifdef BROTLI_ENABLED
		BrotliDecoderResult ret;
		BrotliDecoderState *state = BrotliDecoderCreateInstance(nullptr, nullptr, nullptr);
		ERR_FAIL_NULL_V(state, Z_DATA_ERROR);

		// Setup the stream inputs.
		const uint8_t *next_in = p_src;
		size_t avail_in = p_src_size;
		uint8_t *next_out = nullptr;
		size_t avail_out = 0;
		size_t total_out = 0;

		// Ensure the destination buffer is empty.
		p_dst_vect->clear();

		// Decompress until stream ends or end of file.
		do {
			// Add another chunk size to the output buffer.
			// This forces a copy of the whole buffer.
			p_dst_vect->resize(p_dst_vect->size() + gzip_chunk);
			// Get pointer to the actual output buffer.
			dst = p_dst_vect->ptrw();

			// Set the stream to the new output stream.
			// Since it was copied, we need to reset the stream to the new buffer.
			next_out = &(dst[out_mark]);
			avail_out += gzip_chunk;

			ret = BrotliDecoderDecompressStream(state, &avail_in, &next_in, &avail_out, &next_out, &total_out);
			if (ret == BROTLI_DECODER_RESULT_ERROR) {
				WARN_PRINT(BrotliDecoderErrorString(BrotliDecoderGetErrorCode(state)));
				BrotliDecoderDestroyInstance(state);
				p_dst_vect->clear();
				return Z_DATA_ERROR;
			}

			out_mark += gzip_chunk - avail_out;

			// Enforce max output size.
			if (p_max_dst_size > -1 && total_out > (uint64_t)p_max_dst_size) {
				BrotliDecoderDestroyInstance(state);
				p_dst_vect->clear();
				return Z_BUF_ERROR;
			}
		} while (ret != BROTLI_DECODER_RESULT_SUCCESS);

		// If all done successfully, resize the output if it's larger than the actual output.
		if ((unsigned long)p_dst_vect->size() > total_out) {
			p_dst_vect->resize(total_out);
		}

		// Clean up and return.
		BrotliDecoderDestroyInstance(state);
		return Z_OK;
#else
		ERR_FAIL_V_MSG(Z_ERRNO, "Godot was compiled without brotli support.");
#endif
	} else {
		// This function only supports GZip and Deflate.
		ERR_FAIL_COND_V_MSG(p_mode != MODE_DEFLATE && p_mode != MODE_GZIP, Z_ERRNO, "Dynamic decompression is only supported with gzip, DEFLATE, and Brotli compression methods.");

		int ret;
		z_stream strm;
		int window_bits = p_mode == MODE_DEFLATE ? 15 : 15 + 16;

		// Initialize the stream.
		strm.zalloc = Z_NULL;
		strm.zfree = Z_NULL;
		strm.opaque = Z_NULL;
		strm.avail_in = 0;
		strm.next_in = Z_NULL;

		int err = inflateInit2(&strm, window_bits);
		ERR_FAIL_COND_V(err != Z_OK, -1);

		// Setup the stream inputs.
		strm.next_in = (Bytef *)p_src;
		strm.avail_in = p_src_size;

		// Ensure the destination buffer is empty.
		p_dst_vect->clear();

		// Decompress until deflate stream ends or end of file.
		do {
			// Add another chunk size to the output buffer.
			// This forces a copy of the whole buffer.
			p_dst_vect->resize(p_dst_vect->size() + gzip_chunk);
			// Get pointer to the actual output buffer.
			dst = p_dst_vect->ptrw();

			// Set the stream to the new output stream.
			// Since it was copied, we need to reset the stream to the new buffer.
			strm.next_out = &(dst[out_mark]);
			strm.avail_out = gzip_chunk;

			// Run inflate() on input until output buffer is full and needs to be resized or input runs out.
			do {
				ret = inflate(&strm, Z_SYNC_FLUSH);

				switch (ret) {
					case Z_NEED_DICT:
						ret = Z_DATA_ERROR;
						[[fallthrough]];
					case Z_DATA_ERROR:
					case Z_MEM_ERROR:
					case Z_STREAM_ERROR:
					case Z_BUF_ERROR:
						if (strm.msg) {
							WARN_PRINT(strm.msg);
						}
						(void)inflateEnd(&strm);
						p_dst_vect->clear();
						return ret;
				}
			} while (strm.avail_out > 0 && strm.avail_in > 0);

			out_mark += gzip_chunk;

			// Enforce max output size.
			if (p_max_dst_size > -1 && strm.total_out > (uint64_t)p_max_dst_size) {
				(void)inflateEnd(&strm);
				p_dst_vect->clear();
				return Z_BUF_ERROR;
			}
		} while (ret != Z_STREAM_END);

		// If all done successfully, resize the output if it's larger than the actual output.
		if ((unsigned long)p_dst_vect->size() > strm.total_out) {
			p_dst_vect->resize(strm.total_out);
		}

		// Clean up and return.
		(void)inflateEnd(&strm);
		return Z_OK;
	}
}

// delta_encoding.cpp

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

#include <zstd.h>

#define ERR_FAIL_ZSTD_V_MSG(m_result, m_retval, m_msg)                                             \
	ERR_FAIL_COND_V_MSG(ZSTD_isError(m_result), m_retval,                                          \
		vformat("%s Zstandard reported error code %d: \"%s\".", m_msg,                             \
			ZSTD_getErrorCode(m_result), ZSTD_getErrorString(ZSTD_getErrorCode(m_result))))

static constexpr uint8_t DELTA_MAGIC[4] = {'G', 'D', 'D', 'L'};
static constexpr uint8_t DELTA_VERSION_NUMBER = 1;
static constexpr size_t DELTA_HEADER_SIZE = 5;

Error DeltaEncoding::encode_delta(Span<uint8_t> p_old_data, Span<uint8_t> p_new_data,
	Vector<uint8_t>& r_delta, int p_compression_level)
{
	size_t zstd_result = ZSTD_compressBound(p_new_data.size());
	ERR_FAIL_ZSTD_V_MSG(
		zstd_result, FAILED, "Failed to encode delta. Calculating compression bounds failed.");

	r_delta.reserve_exact(DELTA_HEADER_SIZE + zstd_result);
	r_delta.resize(DELTA_HEADER_SIZE + zstd_result);

	memcpy(r_delta.ptrw(), DELTA_MAGIC, 4);
	r_delta.write[4] = DELTA_VERSION_NUMBER;

	std::unique_ptr<ZSTD_CCtx, size_t (*)(ZSTD_CCtx*)> zstd_context_holder(ZSTD_createCCtx(), &ZSTD_freeCCtx);
	ZSTD_CCtx* zstd_context = zstd_context_holder.get();

	zstd_result =
		ZSTD_CCtx_setParameter(zstd_context, ZSTD_c_compressionLevel, p_compression_level);
	ERR_FAIL_ZSTD_V_MSG(
		zstd_result, FAILED, "Failed to encode delta. Setting compression level failed.");

	zstd_result = ZSTD_CCtx_setPledgedSrcSize(zstd_context, p_new_data.size());
	ERR_FAIL_ZSTD_V_MSG(
		zstd_result, FAILED, "Failed to encode delta. Setting pledged source size failed.");

	zstd_result = ZSTD_CCtx_refPrefix(zstd_context, p_old_data.ptr(), p_old_data.size());
	ERR_FAIL_ZSTD_V_MSG(
		zstd_result, FAILED, "Failed to encode delta. Setting prefix dictionary failed.");

	zstd_result = ZSTD_CCtx_setParameter(zstd_context, ZSTD_c_contentSizeFlag, 1);
	ERR_FAIL_ZSTD_V_MSG(
		zstd_result, FAILED, "Failed to encode delta. Setting content size flag failed.");

	zstd_result = ZSTD_CCtx_setParameter(zstd_context, ZSTD_c_checksumFlag, 1);
	ERR_FAIL_ZSTD_V_MSG(
		zstd_result, FAILED, "Failed to encode delta. Setting checksum flag failed.");

	zstd_result = ZSTD_compress2(zstd_context, r_delta.ptrw() + DELTA_HEADER_SIZE,
		r_delta.size() - DELTA_HEADER_SIZE, p_new_data.ptr(), p_new_data.size());
	ERR_FAIL_ZSTD_V_MSG(zstd_result, FAILED, "Failed to encode delta. Compression failed.");

	r_delta.resize(DELTA_HEADER_SIZE + zstd_result);

	return OK;
}

Error DeltaEncoding::decode_delta(
	Span<uint8_t> p_old_data, Span<uint8_t> p_delta, Vector<uint8_t>& r_new_data)
{
	ERR_FAIL_COND_V_MSG(p_delta.size() < DELTA_HEADER_SIZE, ERR_INVALID_DATA,
		vformat("Failed to decode delta. File size (%d) is too small.", p_delta.size()));

	uint8_t magic[4];
	memcpy(magic, p_delta.ptr(), sizeof(magic));
	uint8_t version = p_delta[4];

	ERR_FAIL_COND_V_MSG(memcmp(magic, DELTA_MAGIC, 4) != 0, ERR_FILE_CORRUPT,
		"Failed to decode delta. Header is invalid.");
	ERR_FAIL_COND_V_MSG(version != DELTA_VERSION_NUMBER, ERR_FILE_UNRECOGNIZED,
		vformat("Failed to decode delta. Expected version %d but found %d.", DELTA_VERSION_NUMBER,
			version));

	size_t zstd_result = ZSTD_getFrameContentSize(
		p_delta.ptr() + DELTA_HEADER_SIZE, p_delta.size() - DELTA_HEADER_SIZE);
	ERR_FAIL_ZSTD_V_MSG(
		zstd_result, FAILED, "Failed to decode delta. Unable to find decompressed size.");

	r_new_data.reserve_exact(zstd_result);
	r_new_data.resize(zstd_result);

	std::unique_ptr<ZSTD_DCtx, size_t (*)(ZSTD_DCtx*)> zstd_context_holder(ZSTD_createDCtx(), &ZSTD_freeDCtx);
	ZSTD_DCtx* zstd_context = zstd_context_holder.get();

	zstd_result = ZSTD_DCtx_refPrefix(zstd_context, p_old_data.ptr(), p_old_data.size());
	ERR_FAIL_ZSTD_V_MSG(
		zstd_result, FAILED, "Failed to decode delta. Setting prefix dictionary failed.");

	zstd_result = ZSTD_decompressDCtx(zstd_context, r_new_data.ptrw(), r_new_data.size(),
		p_delta.ptr() + DELTA_HEADER_SIZE, p_delta.size() - DELTA_HEADER_SIZE);
	ERR_FAIL_ZSTD_V_MSG(zstd_result, FAILED, "Failed to decode delta. Decompression failed.");
	ERR_FAIL_COND_V(zstd_result != (size_t)r_new_data.size(), ERR_FILE_CORRUPT);

	return OK;
}
#ifdef ERR_FAIL_ZSTD_V_MSG
#undef ERR_FAIL_ZSTD_V_MSG
#endif

// zip_io.cpp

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

int godot_unzip_get_current_file_info(unzFile p_zip_file, unz_file_info64 &r_file_info, String &r_filepath) {
	const uLong short_file_path_buffer_size = 16384ul;
	char short_file_path_buffer[short_file_path_buffer_size];

	int err = unzGetCurrentFileInfo64(p_zip_file, &r_file_info, short_file_path_buffer, short_file_path_buffer_size, nullptr, 0, nullptr, 0);
	if (unlikely((err != UNZ_OK) || (r_file_info.size_filename > short_file_path_buffer_size))) {
		LocalVector<char> long_file_path_buffer;
		long_file_path_buffer.resize(r_file_info.size_filename);

		err = unzGetCurrentFileInfo64(p_zip_file, &r_file_info, long_file_path_buffer.ptr(), long_file_path_buffer.size(), nullptr, 0, nullptr, 0);
		if (err != UNZ_OK) {
			return err;
		}
		r_filepath = String::utf8(long_file_path_buffer.ptr(), r_file_info.size_filename);
	} else {
		r_filepath = String::utf8(short_file_path_buffer, r_file_info.size_filename);
	}

	return err;
}

int godot_unzip_locate_file(unzFile p_zip_file, const String &p_filepath, bool p_case_sensitive) {
	int err = unzGoToFirstFile(p_zip_file);
	while (err == UNZ_OK) {
		unz_file_info64 current_file_info;
		String current_filepath;
		err = godot_unzip_get_current_file_info(p_zip_file, current_file_info, current_filepath);
		if (err == UNZ_OK) {
			bool filepaths_are_equal = p_case_sensitive ? (p_filepath == current_filepath) : (p_filepath.nocasecmp_to(current_filepath) == 0);
			if (filepaths_are_equal) {
				return UNZ_OK;
			}
			err = unzGoToNextFile(p_zip_file);
		}
	}
	return err;
}

//

void *zipio_open(voidpf p_opaque, const char *p_fname, int p_mode) {
	Ref<FileAccess> *fa = reinterpret_cast<Ref<FileAccess> *>(p_opaque);
	ERR_FAIL_NULL_V(fa, nullptr);

	String fname = String::utf8(p_fname);

	int file_access_mode = 0;
	if (p_mode & ZLIB_FILEFUNC_MODE_READ) {
		file_access_mode |= FileAccess::READ;
	}
	if (p_mode & ZLIB_FILEFUNC_MODE_WRITE) {
		file_access_mode |= FileAccess::WRITE;
	}
	if (p_mode & ZLIB_FILEFUNC_MODE_CREATE) {
		file_access_mode |= FileAccess::WRITE_READ;
	}

	(*fa) = FileAccess::open(fname, file_access_mode);
	if (fa->is_null()) {
		return nullptr;
	}

	return p_opaque;
}

uLong zipio_read(voidpf p_opaque, voidpf p_stream, void *p_buf, uLong p_size) {
	Ref<FileAccess> *fa = reinterpret_cast<Ref<FileAccess> *>(p_opaque);
	ERR_FAIL_NULL_V(fa, 0);
	ERR_FAIL_COND_V(fa->is_null(), 0);

	return (*fa)->get_buffer((uint8_t *)p_buf, p_size);
}

uLong zipio_write(voidpf p_opaque, voidpf p_stream, const void *p_buf, uLong p_size) {
	Ref<FileAccess> *fa = reinterpret_cast<Ref<FileAccess> *>(p_opaque);
	ERR_FAIL_NULL_V(fa, 0);
	ERR_FAIL_COND_V(fa->is_null(), 0);

	bool fa_success = (*fa)->store_buffer((uint8_t *)p_buf, p_size);

	if (fa_success) {
		return p_size;
	}

	return 0;
}

long zipio_tell(voidpf p_opaque, voidpf p_stream) {
	Ref<FileAccess> *fa = reinterpret_cast<Ref<FileAccess> *>(p_opaque);
	ERR_FAIL_NULL_V(fa, 0);
	ERR_FAIL_COND_V(fa->is_null(), 0);

	return (*fa)->get_position();
}

long zipio_seek(voidpf p_opaque, voidpf p_stream, uLong p_offset, int p_origin) {
	Ref<FileAccess> *fa = reinterpret_cast<Ref<FileAccess> *>(p_opaque);
	ERR_FAIL_NULL_V(fa, 0);
	ERR_FAIL_COND_V(fa->is_null(), 0);

	uint64_t pos = p_offset;
	switch (p_origin) {
		case ZLIB_FILEFUNC_SEEK_CUR:
			pos = (*fa)->get_position() + p_offset;
			break;
		case ZLIB_FILEFUNC_SEEK_END:
			pos = (*fa)->get_length() + p_offset;
			break;
		default:
			break;
	}

	(*fa)->seek(pos);
	return 0;
}

int zipio_close(voidpf p_opaque, voidpf p_stream) {
	Ref<FileAccess> *fa = reinterpret_cast<Ref<FileAccess> *>(p_opaque);
	ERR_FAIL_NULL_V(fa, 0);
	ERR_FAIL_COND_V(fa->is_null(), 0);

	fa->unref();
	return 0;
}

int zipio_testerror(voidpf p_opaque, voidpf p_stream) {
	Ref<FileAccess> *fa = reinterpret_cast<Ref<FileAccess> *>(p_opaque);
	ERR_FAIL_NULL_V(fa, 1);
	ERR_FAIL_COND_V(fa->is_null(), 0);

	return (fa->is_valid() && (*fa)->get_error() != OK) ? 1 : 0;
}

voidpf zipio_alloc(voidpf p_opaque, uInt p_items, uInt p_size) {
	voidpf ptr = memalloc_zeroed((size_t)p_items * p_size);
	return ptr;
}

void zipio_free(voidpf p_opaque, voidpf r_address) {
	memfree(r_address);
}

zlib_filefunc_def zipio_create_io(Ref<FileAccess> *p_data) {
	zlib_filefunc_def io;
	io.opaque = (void *)p_data;
	io.zopen_file = zipio_open;
	io.zread_file = zipio_read;
	io.zwrite_file = zipio_write;
	io.ztell_file = zipio_tell;
	io.zseek_file = zipio_seek;
	io.zclose_file = zipio_close;
	io.zerror_file = zipio_testerror;
	io.alloc_mem = zipio_alloc;
	io.free_mem = zipio_free;
	return io;
}

// pck_packer.cpp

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


// marshalls.cpp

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

#include <climits>
#include <cstdio>

#define ERR_FAIL_ADD_OF(a, b, err)                                                                 \
	ERR_FAIL_COND_V(                                                                               \
		((int32_t)(b)) < 0 || ((int32_t)(a)) < 0 || ((int32_t)(a)) > INT_MAX - ((int32_t)(b)),     \
		err)
#define ERR_FAIL_MUL_OF(a, b, err)                                                                 \
	ERR_FAIL_COND_V(                                                                               \
		((int32_t)(a)) < 0 || ((int32_t)(b)) <= 0 || ((int32_t)(a)) > INT_MAX / ((int32_t)(b)),    \
		err)

// Byte 0: `Variant::Type`, byte 1: unused, bytes 2 and 3: additional data.
#define HEADER_TYPE_MASK 0xFF

// For `Variant::INT`, `Variant::FLOAT` and other math types.
#define HEADER_DATA_FLAG_64 (1 << 16)

// For `Variant::OBJECT`.
#define HEADER_DATA_FLAG_OBJECT_AS_ID (1 << 16)

// For `Variant::ARRAY`.
// Occupies bits 16 and 17.
#define HEADER_DATA_FIELD_TYPED_ARRAY_MASK (0b11 << 16)
#define HEADER_DATA_FIELD_TYPED_ARRAY_SHIFT 16

// For `Variant::DICTIONARY`.
// Occupies bits 16 and 17.
#define HEADER_DATA_FIELD_TYPED_DICTIONARY_KEY_MASK (0b11 << 16)
#define HEADER_DATA_FIELD_TYPED_DICTIONARY_KEY_SHIFT 16
// Occupies bits 18 and 19.
#define HEADER_DATA_FIELD_TYPED_DICTIONARY_VALUE_MASK (0b11 << 18)
#define HEADER_DATA_FIELD_TYPED_DICTIONARY_VALUE_SHIFT 18

enum ContainerTypeKind
{
	CONTAINER_TYPE_KIND_NONE = 0b00,
	CONTAINER_TYPE_KIND_BUILTIN = 0b01,
	CONTAINER_TYPE_KIND_CLASS_NAME = 0b10,
	CONTAINER_TYPE_KIND_SCRIPT = 0b11,
};

#define GET_CONTAINER_TYPE_KIND(m_header, m_field)                                                 \
	((ContainerTypeKind)(((m_header)&HEADER_DATA_FIELD_##m_field##_MASK) >>                        \
						 HEADER_DATA_FIELD_##m_field##_SHIFT))

static Error _decode_string(const uint8_t*& p_buffer, int& r_left, int* r_len, String& r_string)
{
	ERR_FAIL_COND_V(r_left < 4, ERR_INVALID_DATA);

	int32_t strlen = decode_uint32(p_buffer);
	int32_t pad = 0;

	// Handle padding.
	if (strlen % 4) {
		pad = 4 - strlen % 4;
	}

	p_buffer += 4;
	r_left -= 4;

	// Ensure buffer is big enough.
	ERR_FAIL_ADD_OF(strlen, pad, ERR_FILE_EOF);
	ERR_FAIL_COND_V(strlen < 0 || strlen + pad > r_left, ERR_FILE_EOF);

	String str;
	ERR_FAIL_COND_V(str.append_utf8((const char*)p_buffer, strlen) != OK, ERR_INVALID_DATA);
	r_string = str;

	// Add padding.
	strlen += pad;

	// Update buffer pos, left data count, and return size.
	p_buffer += strlen;
	r_left -= strlen;
	if (r_len) {
		(*r_len) += 4 + strlen;
	}

	return OK;
}

static void _encode_string(const String& p_string, uint8_t*& p_buffer, int& r_len)
{
	CharString utf8 = p_string.utf8();

	if (p_buffer) {
		encode_uint32(utf8.length(), p_buffer);
		p_buffer += 4;
		memcpy(p_buffer, utf8.get_data(), utf8.length());
		p_buffer += utf8.length();
	}

	r_len += 4 + utf8.length();
	while (r_len % 4) {
		r_len++; // Pad.
		if (p_buffer) {
			*(p_buffer++) = 0;
		}
	}
}

Vector<float> vector3_to_float32_array(const Vector3* p_vecs, size_t p_count)
{
	// We always allocate a new array, and we don't `memcpy()`.
	// We also don't consider returning a pointer to the passed vectors when `sizeof(real_t) == 4`.
	// One reason is that we could decide to put a 4th component in `Vector3` for SIMD/mobile
	// performance, which would cause trouble with these optimizations.
	Vector<float> floats;
	if (p_count == 0) {
		return floats;
	}
	floats.resize(p_count * 3);
	float* floats_w = floats.ptrw();
	for (size_t i = 0; i < p_count; ++i) {
		const Vector3 v = p_vecs[i];
		floats_w[0] = v.x;
		floats_w[1] = v.y;
		floats_w[2] = v.z;
		floats_w += 3;
	}
	return floats;
}
#ifdef ERR_FAIL_ADD_OF
#undef ERR_FAIL_ADD_OF
#endif
#ifdef ERR_FAIL_MUL_OF
#undef ERR_FAIL_MUL_OF
#endif
#ifdef HEADER_TYPE_MASK
#undef HEADER_TYPE_MASK
#endif
#ifdef HEADER_DATA_FLAG_64
#undef HEADER_DATA_FLAG_64
#endif
#ifdef HEADER_DATA_FLAG_OBJECT_AS_ID
#undef HEADER_DATA_FLAG_OBJECT_AS_ID
#endif
#ifdef HEADER_DATA_FIELD_TYPED_ARRAY_MASK
#undef HEADER_DATA_FIELD_TYPED_ARRAY_MASK
#endif
#ifdef HEADER_DATA_FIELD_TYPED_ARRAY_SHIFT
#undef HEADER_DATA_FIELD_TYPED_ARRAY_SHIFT
#endif
#ifdef HEADER_DATA_FIELD_TYPED_DICTIONARY_KEY_MASK
#undef HEADER_DATA_FIELD_TYPED_DICTIONARY_KEY_MASK
#endif
#ifdef HEADER_DATA_FIELD_TYPED_DICTIONARY_KEY_SHIFT
#undef HEADER_DATA_FIELD_TYPED_DICTIONARY_KEY_SHIFT
#endif
#ifdef HEADER_DATA_FIELD_TYPED_DICTIONARY_VALUE_MASK
#undef HEADER_DATA_FIELD_TYPED_DICTIONARY_VALUE_MASK
#endif
#ifdef HEADER_DATA_FIELD_TYPED_DICTIONARY_VALUE_SHIFT
#undef HEADER_DATA_FIELD_TYPED_DICTIONARY_VALUE_SHIFT
#endif
#ifdef GET_CONTAINER_TYPE_KIND
#undef GET_CONTAINER_TYPE_KIND
#endif

// packed_data_container.cpp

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


void ConfigFile::erase_section_key(const String& p_section, const String& p_key) {}

bool ConfigFile::has_section_key(const String& p_section, const String& p_key) const
{
	return true;
}

Error ConfigFile::save(const String& p_path)
{
	Error err;
	Ref<FileAccess> file = FileAccess::open(p_path, FileAccess::WRITE, &err);

	if (err) {
		return err;
	}

	return _internal_save(file);
}

Error ConfigFile::save_encrypted(const String& p_path, const Vector<uint8_t>& p_key)
{
	Error err;
	Ref<FileAccess> f = FileAccess::open(p_path, FileAccess::WRITE, &err);

	if (err) {
		return err;
	}

	Ref<FileAccessEncrypted> fae;
	fae.instantiate();
	err = fae->open_and_parse(f, p_key, FileAccessEncrypted::MODE_WRITE_AES256);
	if (err) {
		return err;
	}
	return _internal_save(fae);
}

Error ConfigFile::save_encrypted_pass(const String& p_path, const String& p_pass)
{
	Error err;
	Ref<FileAccess> f = FileAccess::open(p_path, FileAccess::WRITE, &err);

	if (err) {
		return err;
	}

	Ref<FileAccessEncrypted> fae;
	fae.instantiate();
	err = fae->open_and_parse_password(f, p_pass, FileAccessEncrypted::MODE_WRITE_AES256);
	if (err) {
		return err;
	}

	return _internal_save(fae);
}

Error ConfigFile::load(const String& p_path)
{
	Error err;
	Ref<FileAccess> f = FileAccess::open(p_path, FileAccess::READ, &err);

	if (f.is_null()) {
		return err;
	}

	return _internal_load(p_path, f);
}

Error ConfigFile::load_encrypted(const String& p_path, const Vector<uint8_t>& p_key)
{
	Error err;
	Ref<FileAccess> f = FileAccess::open(p_path, FileAccess::READ, &err);

	if (err) {
		return err;
	}

	Ref<FileAccessEncrypted> fae;
	fae.instantiate();
	err = fae->open_and_parse(f, p_key, FileAccessEncrypted::MODE_READ);
	if (err) {
		return err;
	}
	return _internal_load(p_path, fae);
}

Error ConfigFile::load_encrypted_pass(const String& p_path, const String& p_pass)
{
	Error err;
	Ref<FileAccess> f = FileAccess::open(p_path, FileAccess::READ, &err);

	if (err) {
		return err;
	}

	Ref<FileAccessEncrypted> fae;
	fae.instantiate();
	err = fae->open_and_parse_password(f, p_pass, FileAccessEncrypted::MODE_READ);
	if (err) {
		return err;
	}

	return _internal_load(p_path, fae);
}

Error ConfigFile::_internal_save(Ref<FileAccess>) {}

Error ConfigFile::_internal_load(String const&, Ref<FileAccess>) {}

void ConfigFile::erase_section(String const&) {}

bool ConfigFile::has_section(String const&) const {}

// json.cpp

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

void JSON::_add_indent(String& r_result, const String& p_indent, int p_size)
{
	for (int i = 0; i < p_size; i++) {
		r_result += p_indent;
	}
}

String JSON::get_parsed_text() const { return text; }

Error JSON::parse(String const&, bool) {}

// json_resource_format.cpp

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

static Ref<Resource> _json_res_load(const String& p_path, const String& p_original_path,
	Error* r_error, bool p_use_sub_threads, float* r_progress, ResourceFormatLoader::CacheMode p_cache_mode)
{
	if (r_error) {
		*r_error = ERR_FILE_CANT_OPEN;
	}

	if (!FileAccess::exists(p_path)) {
		if (r_error) {
			*r_error = ERR_FILE_NOT_FOUND;
		}
		return Ref<Resource>();
	}

	Ref<JSON> json;
	json.instantiate();

	Error err = json->parse(
		FileAccess::get_file_as_string(p_path), Engine::is_editor_hint());
	if (err != OK) {
		String err_text = "Error parsing JSON file at '" + p_path + "', on line " +
						  itos(json->get_error_line()) + ": " + json->get_error_message();

		if (Engine::is_editor_hint()) {
			// If running on editor, still allow opening the JSON so the code editor can edit it.
			WARN_PRINT(err_text);
		}
		else {
			if (r_error) {
				*r_error = err;
			}
			ERR_PRINT(err_text);
			return Ref<Resource>();
		}
	}

	if (r_error) {
		*r_error = OK;
	}

	return json;
}

static bool _json_res_handles_type(const String& p_type)
{
	return (p_type == "JSON");
}

static String _json_res_get_type(const String& p_path)
{
	if (p_path.has_extension("json")) {
		return "JSON";
	}
	return "";
}

static Error _json_res_save(
	const Ref<Resource>& p_resource, const String& p_path, uint32_t p_flags)
{
	Ref<JSON> json = p_resource;
	ERR_FAIL_COND_V(json.is_null(), ERR_INVALID_PARAMETER);

	Error err;
	Ref<FileAccess> file = FileAccess::open(p_path, FileAccess::WRITE, &err);

	ERR_FAIL_COND_V_MSG(err, err, vformat("Cannot save json '%s'.", p_path));

	if (file->get_error() != OK && file->get_error() != ERR_FILE_EOF) {
		return ERR_CANT_CREATE;
	}

	return OK;
}

static void _json_res_save_exts(
	const Ref<Resource>& p_resource, List<String>* p_extensions)
{
	Ref<JSON> json = p_resource;
	if (json.is_valid()) {
		p_extensions->push_back("json");
	}
}

/* -------------------------------------------------------------------------- */
/*              Embedded Editor C/C++ Syntax Highlighting Renderer            */
/* -------------------------------------------------------------------------- */

namespace {

constexpr int CPP_ML_NORMAL = 0;
constexpr int CPP_ML_BLOCK_COMMENT = 1;
constexpr int CPP_ML_RAW_STRING = 2;
constexpr int CPP_ML_PREPROC_CONT = 3;
constexpr int CPP_ML_STRING_CONT = 4;

inline bool _cpp_is_ident_start(char32_t p_ch)
{
	return (p_ch >= 'a' && p_ch <= 'z') || (p_ch >= 'A' && p_ch <= 'Z') || p_ch == '_';
}

inline bool _cpp_is_ident_char(char32_t p_ch)
{
	return _cpp_is_ident_start(p_ch) || (p_ch >= '0' && p_ch <= '9');
}

inline bool _cpp_is_digit(char32_t p_ch)
{
	return p_ch >= '0' && p_ch <= '9';
}

inline bool _cpp_is_hex_digit(char32_t p_ch)
{
	return _cpp_is_digit(p_ch) || (p_ch >= 'a' && p_ch <= 'f') || (p_ch >= 'A' && p_ch <= 'F');
}

bool _is_cpp_syntax_filename(const String& p_name)
{
	if (p_name.is_empty()) {
		return false;
	}
	String lower = p_name.to_lower();
	static const char* const k_exts[] = {
		".c", ".cpp", ".cc", ".cxx", ".c++",
		".h", ".hpp", ".hh", ".hxx", ".inl", ".ipp",
		".m", ".mm", ".glsl", ".gdshader",
		".odin", ".zig", ".rs", ".c3"
	};
	for (size_t i = 0; i < sizeof(k_exts) / sizeof(k_exts[0]); i++) {
		if (lower.ends_with(k_exts[i])) {
			return true;
		}
	}
	return false;
}

constexpr int LUA_ML_NORMAL = 0;
constexpr int LUA_ML_LONG_COMMENT = 1;
constexpr int LUA_ML_LONG_STRING = 2;

bool _is_lua_syntax_filename(const String& p_name)
{
	return !p_name.is_empty() && p_name.to_lower().ends_with(".lua");
}

bool _match_sorted_word(const String& p_word, const char* const* p_table, int p_count)
{
	CharString utf8 = p_word.utf8();
	const char* key = utf8.get_data();
	int lo = 0;
	int hi = p_count - 1;
	while (lo <= hi) {
		int mid = lo + ((hi - lo) >> 1);
		int cmp = strcmp(key, p_table[mid]);
		if (cmp == 0) {
			return true;
		}
		if (cmp < 0) {
			hi = mid - 1;
		} else {
			lo = mid + 1;
		}
	}
	return false;
}

bool _is_cpp_control_keyword(const String& p_word)
{
	static const char* const k_control[] = {
		"break", "case", "catch", "co_await", "co_return", "co_yield",
		"continue", "default", "do", "else", "for", "goto",
		"if", "return", "switch", "throw", "try", "while"
	};
	return _match_sorted_word(p_word, k_control, sizeof(k_control) / sizeof(k_control[0]));
}

bool _is_cpp_constant_keyword(const String& p_word)
{
	static const char* const k_constants[] = {
		"FAILED", "NULL", "OK", "false", "nullptr", "this", "true"
	};
	return _match_sorted_word(p_word, k_constants, sizeof(k_constants) / sizeof(k_constants[0]));
}

bool _is_cpp_builtin_type(const String& p_word)
{
	static const char* const k_types[] = {
		"auto", "bool", "char", "char16_t", "char32_t", "char8_t",
		"double", "float", "int", "int16_t", "int32_t", "int64_t", "int8_t",
		"intptr_t", "long", "ptrdiff_t", "real_t", "short", "signed",
		"size_t", "ssize_t", "uint16_t", "uint32_t", "uint64_t", "uint8_t",
		"uintptr_t", "unsigned", "void", "wchar_t"
	};
	return _match_sorted_word(p_word, k_types, sizeof(k_types) / sizeof(k_types[0]));
}

bool _is_cpp_lang_keyword(const String& p_word)
{
	static const char* const k_keywords[] = {
		"alignas", "alignof", "and", "asm", "class", "concept",
		"const", "const_cast", "consteval", "constexpr", "constinit",
		"decltype", "defined", "delete", "dynamic_cast", "enum",
		"explicit", "export", "extern", "final", "friend", "inline",
		"mutable", "namespace", "new", "noexcept", "not", "operator",
		"or", "override", "private", "protected", "public", "register",
		"reinterpret_cast", "requires", "sizeof", "static", "static_assert",
		"static_cast", "struct", "template", "thread_local", "typedef",
		"typeid", "typename", "union", "using", "virtual", "volatile"
	};
	return _match_sorted_word(p_word, k_keywords, sizeof(k_keywords) / sizeof(k_keywords[0]));
}

bool _is_lua_control_keyword(const String& p_word)
{
	static const char* const k_lua_control[] = {
		"break", "do", "else", "elseif", "end", "for", "goto",
		"if", "in", "repeat", "return", "then", "until", "while"
	};
	return _match_sorted_word(p_word, k_lua_control, sizeof(k_lua_control) / sizeof(k_lua_control[0]));
}

bool _is_lua_lang_keyword(const String& p_word)
{
	static const char* const k_lua_kw[] = {
		"and", "function", "local", "not", "or"
	};
	return _match_sorted_word(p_word, k_lua_kw, sizeof(k_lua_kw) / sizeof(k_lua_kw[0]));
}

bool _is_lua_constant_keyword(const String& p_word)
{
	static const char* const k_lua_const[] = {
		"_ENV", "_G", "_VERSION", "false", "nil", "self", "true"
	};
	return _match_sorted_word(p_word, k_lua_const, sizeof(k_lua_const) / sizeof(k_lua_const[0]));
}

bool _is_lua_builtin_module(const String& p_word)
{
	static const char* const k_lua_mods[] = {
		"coroutine", "debug", "io", "math", "os",
		"package", "string", "table", "utf8", "vltr", "voltaire"
	};
	return _match_sorted_word(p_word, k_lua_mods, sizeof(k_lua_mods) / sizeof(k_lua_mods[0]));
}

bool _try_parse_lua_long_bracket(const String& p_line, int p_pos, int& r_after_open, String& r_eqs)
{
	const int len = p_line.length();
	if (p_pos >= len || p_line[p_pos] != '[') {
		return false;
	}
	int cur = p_pos + 1;
	while (cur < len && p_line[cur] == '=') {
		cur++;
	}
	if (cur < len && p_line[cur] == '[') {
		r_eqs = p_line.substr(p_pos + 1, cur - (p_pos + 1));
		r_after_open = cur + 1;
		return true;
	}
	return false;
}

int _find_lua_long_bracket_close(const String& p_line, int p_from, const String& p_eqs)
{
	String needle = "]" + p_eqs + "]";
	int found = p_line.find(needle, p_from);
	return (found >= 0) ? (found + needle.length()) : -1;
}

bool _try_parse_raw_string_open(const String& p_line, int p_pos, int& r_after_open_paren, String& r_delim)
{
	const int len = p_line.length();
	int r_idx = p_pos;
	if (p_line[r_idx] == 'u' && r_idx + 1 < len && p_line[r_idx + 1] == '8') {
		r_idx += 2;
	} else if (p_line[r_idx] == 'u' || p_line[r_idx] == 'U' || p_line[r_idx] == 'L') {
		r_idx += 1;
	}
	if (r_idx + 2 >= len || p_line[r_idx] != 'R' || p_line[r_idx + 1] != '"') {
		return false;
	}
	int d_start = r_idx + 2;
	int d_cur = d_start;
	while (d_cur < len && (d_cur - d_start) <= 16) {
		char32_t c = p_line[d_cur];
		if (c == '(') {
			r_delim = p_line.substr(d_start, d_cur - d_start);
			r_after_open_paren = d_cur + 1;
			return true;
		}
		if (c == ' ' || c == '\t' || c == ')' || c == '\\') {
			return false;
		}
		d_cur++;
	}
	return false;
}

int _find_raw_string_close(const String& p_line, int p_from, const String& p_delim)
{
	String needle = ")" + p_delim + "\"";
	int found = p_line.find(needle, p_from);
	return (found >= 0) ? (found + needle.length()) : -1;
}

bool _line_has_trailing_backslash(const String& p_line, int p_limit)
{
	int k = p_limit - 1;
	while (k >= 0 && (p_line[k] == ' ' || p_line[k] == '\t' || p_line[k] == '\r')) {
		k--;
	}
	return (k >= 0 && p_line[k] == '\\');
}

void _push_cpp_span(LocalVector<std::pair<std::pair<int, int>, Color>>& r_spans,
	const String& p_line, int p_start, int p_end, const Color& p_color)
{
	if (p_end <= p_start) {
		return;
	}
	if (!r_spans.is_empty()) {
		std::pair<std::pair<int, int>, Color>& prev = r_spans[r_spans.size() - 1];
		if (prev.second == p_color) {
			bool only_spaces = true;
			for (int k = prev.first.second; k < p_start; k++) {
				if (p_line[k] != ' ') {
					only_spaces = false;
					break;
				}
			}
			if (only_spaces) {
				prev.first.second = p_end;
				return;
			}
		}
	}
	r_spans.push_back(std::make_pair(std::make_pair(p_start, p_end), p_color));
}

void _tokenize_cpp_line(const String& p_line, int& r_ml_state, String& r_raw_delim,
	LocalVector<std::pair<std::pair<int, int>, Color>>* r_out_spans, const Color& p_col_text)
{
	const Color col_comment(0.46f, 0.64f, 0.50f, 1.0f);
	const Color col_preproc(0.78f, 0.54f, 0.86f, 1.0f);
	const Color col_string(0.89f, 0.67f, 0.45f, 1.0f);
	const Color col_number(0.71f, 0.86f, 0.66f, 1.0f);
	const Color col_keyword(0.38f, 0.72f, 0.98f, 1.0f);
	const Color col_control(0.83f, 0.57f, 0.89f, 1.0f);
	const Color col_type(0.32f, 0.84f, 0.76f, 1.0f);
	const Color col_func(0.92f, 0.86f, 0.59f, 1.0f);
	const Color col_const(0.94f, 0.59f, 0.44f, 1.0f);
	const Color col_punct(0.68f, 0.75f, 0.83f, 1.0f);

	const int len = p_line.length();
	int i = 0;
	bool in_preproc = false;
	int comment_cut = len;

	if (r_ml_state == CPP_ML_BLOCK_COMMENT) {
		int close_idx = p_line.find("*/", 0);
		if (close_idx < 0) {
			if (r_out_spans && len > 0) {
				_push_cpp_span(*r_out_spans, p_line, 0, len, col_comment);
			}
			return;
		}
		if (r_out_spans) {
			_push_cpp_span(*r_out_spans, p_line, 0, close_idx + 2, col_comment);
		}
		i = close_idx + 2;
		r_ml_state = CPP_ML_NORMAL;
	} else if (r_ml_state == CPP_ML_RAW_STRING) {
		int close_end = _find_raw_string_close(p_line, 0, r_raw_delim);
		if (close_end < 0) {
			if (r_out_spans && len > 0) {
				_push_cpp_span(*r_out_spans, p_line, 0, len, col_string);
			}
			return;
		}
		if (r_out_spans) {
			_push_cpp_span(*r_out_spans, p_line, 0, close_end, col_string);
		}
		i = close_end;
		r_ml_state = CPP_ML_NORMAL;
		r_raw_delim = String();
	} else if (r_ml_state == CPP_ML_STRING_CONT) {
		int start = 0;
		bool closed = false;
		while (i < len) {
			if (p_line[i] == '\\') {
				if (i + 1 >= len) {
					i = len;
					break;
				}
				i += 2;
				continue;
			}
			if (p_line[i] == '"') {
				i++;
				closed = true;
				break;
			}
			i++;
		}
		if (r_out_spans && i > start) {
			_push_cpp_span(*r_out_spans, p_line, start, i, col_string);
		}
		if (!closed && _line_has_trailing_backslash(p_line, len)) {
			r_ml_state = CPP_ML_STRING_CONT;
			return;
		}
		r_ml_state = CPP_ML_NORMAL;
	} else if (r_ml_state == CPP_ML_PREPROC_CONT) {
		in_preproc = true;
		r_ml_state = CPP_ML_NORMAL;
	}

	// Check for leading '#' preprocessor directive on fresh lines.
	if (!in_preproc) {
		int ws = i;
		while (ws < len && (p_line[ws] == ' ' || p_line[ws] == '\t')) {
			ws++;
		}
		if (ws < len && p_line[ws] == '#') {
			in_preproc = true;
			int dir_start = ws;
			ws++;
			while (ws < len && (p_line[ws] == ' ' || p_line[ws] == '\t')) {
				ws++;
			}
			int word_start = ws;
			while (ws < len && _cpp_is_ident_char(p_line[ws])) {
				ws++;
			}
			String directive = p_line.substr(word_start, ws - word_start);
			if (r_out_spans) {
				_push_cpp_span(*r_out_spans, p_line, dir_start, ws, col_preproc);
			}
			i = ws;
			if (directive == "include") {
				while (i < len && (p_line[i] == ' ' || p_line[i] == '\t')) {
					i++;
				}
				if (i < len && p_line[i] == '<') {
					int hdr_start = i;
					i++;
					while (i < len && p_line[i] != '>') {
						i++;
					}
					if (i < len && p_line[i] == '>') {
						i++;
					}
					if (r_out_spans) {
						_push_cpp_span(*r_out_spans, p_line, hdr_start, i, col_string);
					}
				}
			}
		}
	}

	while (i < len) {
		char32_t ch = p_line[i];
		if (ch == ' ' || ch == '\t' || ch == '\r') {
			i++;
			continue;
		}

		// Line comment '//'
		if (ch == '/' && i + 1 < len && p_line[i + 1] == '/') {
			comment_cut = i;
			if (r_out_spans) {
				_push_cpp_span(*r_out_spans, p_line, i, len, col_comment);
			}
			i = len;
			break;
		}

		// Block comment '/* ... */'
		if (ch == '/' && i + 1 < len && p_line[i + 1] == '*') {
			int close_idx = p_line.find("*/", i + 2);
			if (close_idx < 0) {
				if (r_out_spans) {
					_push_cpp_span(*r_out_spans, p_line, i, len, col_comment);
				}
				r_ml_state = CPP_ML_BLOCK_COMMENT;
				return;
			}
			if (r_out_spans) {
				_push_cpp_span(*r_out_spans, p_line, i, close_idx + 2, col_comment);
			}
			i = close_idx + 2;
			continue;
		}

		// Raw string literal R"delim(...)delim" (with optional encoding prefix)
		if (ch == 'R' || ch == 'u' || ch == 'U' || ch == 'L') {
			int after_open = 0;
			String delim;
			if (_try_parse_raw_string_open(p_line, i, after_open, delim)) {
				int close_end = _find_raw_string_close(p_line, after_open, delim);
				if (close_end < 0) {
					if (r_out_spans) {
						_push_cpp_span(*r_out_spans, p_line, i, len, col_string);
					}
					r_ml_state = CPP_ML_RAW_STRING;
					r_raw_delim = delim;
					return;
				}
				if (r_out_spans) {
					_push_cpp_span(*r_out_spans, p_line, i, close_end, col_string);
				}
				i = close_end;
				continue;
			}
		}

		// Prefixed string/char literal (u8"...", u"...", U"...", L"...")
		int quote_pos = -1;
		if (ch == '"' || ch == '\'') {
			quote_pos = i;
		} else if ((ch == 'L' || ch == 'u' || ch == 'U') && i + 1 < len &&
				   (p_line[i + 1] == '"' || p_line[i + 1] == '\'')) {
			quote_pos = i + 1;
		} else if (ch == 'u' && i + 2 < len && p_line[i + 1] == '8' &&
				   (p_line[i + 2] == '"' || p_line[i + 2] == '\'')) {
			quote_pos = i + 2;
		}

		if (quote_pos >= 0) {
			const int lit_start = i;
			const char32_t q = p_line[quote_pos];
			i = quote_pos + 1;
			bool closed = false;
			while (i < len) {
				if (p_line[i] == '\\') {
					if (i + 1 >= len) {
						i = len;
						break;
					}
					i += 2;
					continue;
				}
				if (p_line[i] == q) {
					i++;
					closed = true;
					break;
				}
				i++;
			}
			if (r_out_spans) {
				_push_cpp_span(*r_out_spans, p_line, lit_start, i, col_string);
			}
			if (!closed && q == '"' && _line_has_trailing_backslash(p_line, len)) {
				r_ml_state = CPP_ML_STRING_CONT;
				return;
			}
			continue;
		}

		// Numeric literal
		if (_cpp_is_digit(ch) || (ch == '.' && i + 1 < len && _cpp_is_digit(p_line[i + 1]))) {
			const int num_start = i;
			if (ch == '0' && i + 1 < len && (p_line[i + 1] == 'x' || p_line[i + 1] == 'X')) {
				i += 2;
				while (i < len && (_cpp_is_hex_digit(p_line[i]) || p_line[i] == '\'' || p_line[i] == '.')) {
					i++;
				}
				if (i < len && (p_line[i] == 'p' || p_line[i] == 'P')) {
					i++;
					if (i < len && (p_line[i] == '+' || p_line[i] == '-')) {
						i++;
					}
					while (i < len && _cpp_is_digit(p_line[i])) {
						i++;
					}
				}
			} else {
				while (i < len && (_cpp_is_digit(p_line[i]) || p_line[i] == '\'' || p_line[i] == '.' ||
								   p_line[i] == 'b' || p_line[i] == 'B')) {
					i++;
				}
				if (i < len && (p_line[i] == 'e' || p_line[i] == 'E')) {
					i++;
					if (i < len && (p_line[i] == '+' || p_line[i] == '-')) {
						i++;
					}
					while (i < len && _cpp_is_digit(p_line[i])) {
						i++;
					}
				}
			}
			while (i < len && (p_line[i] == 'u' || p_line[i] == 'U' || p_line[i] == 'l' ||
							   p_line[i] == 'L' || p_line[i] == 'f' || p_line[i] == 'F')) {
				i++;
			}
			if (r_out_spans) {
				_push_cpp_span(*r_out_spans, p_line, num_start, i, col_number);
			}
			continue;
		}

		// Identifier / Keyword / Type / Function / Constant
		if (_cpp_is_ident_start(ch)) {
			const int id_start = i;
			bool has_lower = false;
			bool has_upper = false;
			while (i < len && _cpp_is_ident_char(p_line[i])) {
				char32_t ic = p_line[i];
				if (ic >= 'a' && ic <= 'z') {
					has_lower = true;
				} else if (ic >= 'A' && ic <= 'Z') {
					has_upper = true;
				}
				i++;
			}

			if (r_out_spans) {
				String word = p_line.substr(id_start, i - id_start);
				int look = i;
				while (look < len && (p_line[look] == ' ' || p_line[look] == '\t')) {
					look++;
				}
				const bool followed_by_paren = (look < len && p_line[look] == '(');
				const bool followed_by_scope =
					(look + 1 < len && p_line[look] == ':' && p_line[look + 1] == ':');

				Color tok_col = p_col_text;
				if (_is_cpp_control_keyword(word)) {
					tok_col = col_control;
				} else if (_is_cpp_constant_keyword(word)) {
					tok_col = col_const;
				} else if (_is_cpp_builtin_type(word)) {
					tok_col = col_type;
				} else if (_is_cpp_lang_keyword(word)) {
					tok_col = col_keyword;
				} else if (followed_by_scope) {
					tok_col = col_type;
				} else if (ch >= 'A' && ch <= 'Z' && has_lower) {
					tok_col = col_type;
				} else if (has_upper && !has_lower && (i - id_start) >= 2) {
					tok_col = followed_by_paren ? col_func : col_const;
				} else if (followed_by_paren) {
					tok_col = col_func;
				}

				_push_cpp_span(*r_out_spans, p_line, id_start, i, tok_col);
			}
			continue;
		}

		// Operators & punctuation
		const int punct_start = i;
		i++;
		while (i < len) {
			char32_t pc = p_line[i];
			if (pc == ' ' || pc == '\t' || pc == '\r' || pc == '"' || pc == '\'' ||
				_cpp_is_ident_start(pc) || _cpp_is_digit(pc)) {
				break;
			}
			if (pc == '/' && i + 1 < len && (p_line[i + 1] == '/' || p_line[i + 1] == '*')) {
				break;
			}
			if (pc == '.' && i + 1 < len && _cpp_is_digit(p_line[i + 1])) {
				break;
			}
			i++;
		}
		if (r_out_spans) {
			_push_cpp_span(*r_out_spans, p_line, punct_start, i, col_punct);
		}
	}

	if (in_preproc && _line_has_trailing_backslash(p_line, comment_cut)) {
		r_ml_state = CPP_ML_PREPROC_CONT;
	}
}

} // namespace

namespace EditorUI {

namespace {

using ScriptUndoSnapshot = std::tuple<Vector<String>, int, int, int, int, bool>;

constexpr int SCRIPT_MAX_UNDO_STEPS = 128;
constexpr int SCRIPT_COALESCE_NONE = 0;
constexpr int SCRIPT_COALESCE_INSERT = 1;
constexpr int SCRIPT_COALESCE_BACKSPACE = 2;
constexpr int SCRIPT_COALESCE_DELETE = 3;

String s_script_tracked_path;
int s_caret_col = 0;
int s_anchor_line = 0;
int s_anchor_col = 0;
int s_preferred_col = 0;
float s_scroll_x = 0.0f;
bool s_mouse_selecting = false;
uint64_t s_last_double_click_ms = 0;
int s_last_double_click_line = -1;
String s_internal_clipboard;

LocalVector<ScriptUndoSnapshot> s_undo_stack;
LocalVector<ScriptUndoSnapshot> s_redo_stack;
int s_last_coalesce_kind = SCRIPT_COALESCE_NONE;
int s_last_coalesce_line = -1;
uint64_t s_last_coalesce_ms = 0;

void _clamp_script_pos(const Vector<String>& p_lines, int& r_line, int& r_col)
{
	if (p_lines.is_empty()) {
		r_line = 0;
		r_col = 0;
		return;
	}
	r_line = CLAMP(r_line, 0, (int)p_lines.size() - 1);
	r_col = CLAMP(r_col, 0, p_lines[r_line].length());
}

void _clamp_all_script_positions(const Vector<String>& p_lines, int& r_caret_line)
{
	_clamp_script_pos(p_lines, r_caret_line, s_caret_col);
	_clamp_script_pos(p_lines, s_anchor_line, s_anchor_col);
}

bool _script_has_selection(int p_caret_line)
{
	return (p_caret_line != s_anchor_line) || (s_caret_col != s_anchor_col);
}

void _script_ordered_selection(int p_caret_line, int& r_l0, int& r_c0, int& r_l1, int& r_c1)
{
	if (s_anchor_line < p_caret_line ||
		(s_anchor_line == p_caret_line && s_anchor_col <= s_caret_col)) {
		r_l0 = s_anchor_line;
		r_c0 = s_anchor_col;
		r_l1 = p_caret_line;
		r_c1 = s_caret_col;
	} else {
		r_l0 = p_caret_line;
		r_c0 = s_caret_col;
		r_l1 = s_anchor_line;
		r_c1 = s_anchor_col;
	}
}

void _script_collapse_selection_to_caret(int p_caret_line)
{
	s_anchor_line = p_caret_line;
	s_anchor_col = s_caret_col;
}

void _script_ensure_caret_visible(
	const Vector<String>& p_lines, int p_caret_line, int& r_scroll_line, int p_max_vis)
{
	const int total = MAX(1, (int)p_lines.size());
	const int vis = MAX(1, p_max_vis);
	if (p_caret_line < r_scroll_line) {
		r_scroll_line = p_caret_line;
	} else if (p_caret_line >= r_scroll_line + vis) {
		r_scroll_line = p_caret_line - vis + 1;
	}
	r_scroll_line = CLAMP(r_scroll_line, 0, MAX(0, total - 1));
}

void _script_break_coalesce()
{
	s_last_coalesce_kind = SCRIPT_COALESCE_NONE;
	s_last_coalesce_line = -1;
	s_last_coalesce_ms = 0;
}

void _script_push_undo(const Vector<String>& p_lines, int p_caret_line, int p_caret_col,
	int p_anchor_line, int p_anchor_col, bool p_dirty, int p_coalesce_kind = SCRIPT_COALESCE_NONE)
{
	const uint64_t now_ms = OS::get_ticks_msec();
	if (p_coalesce_kind != SCRIPT_COALESCE_NONE &&
		p_coalesce_kind == s_last_coalesce_kind &&
		p_caret_line == s_last_coalesce_line &&
		!s_undo_stack.is_empty() &&
		(now_ms - s_last_coalesce_ms) <= 600) {
		s_last_coalesce_ms = now_ms;
		s_redo_stack.clear();
		return;
	}

	if ((int)s_undo_stack.size() >= SCRIPT_MAX_UNDO_STEPS) {
		s_undo_stack.remove_at(0);
	}
	s_undo_stack.push_back(ScriptUndoSnapshot(
		p_lines, p_caret_line, p_caret_col, p_anchor_line, p_anchor_col, p_dirty));
	s_redo_stack.clear();

	s_last_coalesce_kind = p_coalesce_kind;
	s_last_coalesce_line = p_caret_line;
	s_last_coalesce_ms = now_ms;
}

String _script_get_selected_text(const Vector<String>& p_lines, int p_caret_line)
{
	if (!_script_has_selection(p_caret_line) || p_lines.is_empty()) {
		return String();
	}
	int l0, c0, l1, c1;
	_script_ordered_selection(p_caret_line, l0, c0, l1, c1);
	_clamp_script_pos(p_lines, l0, c0);
	_clamp_script_pos(p_lines, l1, c1);

	if (l0 == l1) {
		return p_lines[l0].substr(c0, c1 - c0);
	}
	String out = p_lines[l0].substr(c0);
	for (int idx = l0 + 1; idx < l1; idx++) {
		out += "\n";
		out += p_lines[idx];
	}
	out += "\n";
	out += p_lines[l1].substr(0, c1);
	return out;
}

bool _script_delete_selection(Vector<String>& r_lines, int& r_caret_line)
{
	if (!_script_has_selection(r_caret_line) || r_lines.is_empty()) {
		return false;
	}
	int l0, c0, l1, c1;
	_script_ordered_selection(r_caret_line, l0, c0, l1, c1);
	_clamp_script_pos(r_lines, l0, c0);
	_clamp_script_pos(r_lines, l1, c1);

	String merged = r_lines[l0].substr(0, c0) + r_lines[l1].substr(c1);
	r_lines.write[l0] = merged;
	for (int count = l1 - l0; count > 0; count--) {
		r_lines.remove_at(l0 + 1);
	}
	if (r_lines.is_empty()) {
		r_lines.push_back("");
	}
	r_caret_line = l0;
	s_caret_col = c0;
	_script_collapse_selection_to_caret(r_caret_line);
	s_preferred_col = s_caret_col;
	return true;
}

void _script_insert_text(Vector<String>& r_lines, int& r_caret_line, const String& p_text)
{
	if (r_lines.is_empty()) {
		r_lines.push_back("");
	}
	_clamp_script_pos(r_lines, r_caret_line, s_caret_col);

	String clean = p_text.replace("\r\n", "\n").replace("\r", "\n").replace("\t", "    ");
	Vector<String> parts = clean.split("\n", true);
	if (parts.is_empty()) {
		return;
	}

	const String cur = r_lines[r_caret_line];
	const String prefix = cur.substr(0, s_caret_col);
	const String suffix = cur.substr(s_caret_col);

	if (parts.size() == 1) {
		r_lines.write[r_caret_line] = prefix + parts[0] + suffix;
		s_caret_col += parts[0].length();
	} else {
		r_lines.write[r_caret_line] = prefix + parts[0];
		for (int k = 1; k < parts.size() - 1; k++) {
			r_lines.insert(r_caret_line + k, parts[k]);
		}
		const int last_idx = parts.size() - 1;
		r_lines.insert(r_caret_line + last_idx, parts[last_idx] + suffix);
		r_caret_line += last_idx;
		s_caret_col = parts[last_idx].length();
	}
	_script_collapse_selection_to_caret(r_caret_line);
	s_preferred_col = s_caret_col;
}

int _script_char_class(char32_t p_ch)
{
	if (p_ch == ' ' || p_ch == '\t') {
		return 0;
	}
	if (_cpp_is_ident_char(p_ch)) {
		return 1;
	}
	return 2;
}

int _script_prev_word_col(const String& p_line, int p_col)
{
	int c = CLAMP(p_col, 0, p_line.length());
	while (c > 0 && _script_char_class(p_line[c - 1]) == 0) {
		c--;
	}
	if (c > 0) {
		int cls = _script_char_class(p_line[c - 1]);
		while (c > 0 && _script_char_class(p_line[c - 1]) == cls) {
			c--;
		}
	}
	return c;
}

int _script_next_word_col(const String& p_line, int p_col)
{
	const int len = p_line.length();
	int c = CLAMP(p_col, 0, len);
	if (c < len) {
		int cls = _script_char_class(p_line[c]);
		if (cls != 0) {
			while (c < len && _script_char_class(p_line[c]) == cls) {
				c++;
			}
		} else {
			while (c < len && _script_char_class(p_line[c]) == 0) {
				c++;
			}
		}
	}
	return c;
}

float _script_prefix_width(const Ref<Font>& p_font, const String& p_line, int p_col, int p_font_size)
{
	if (p_col <= 0 || p_font.is_null() || p_line.is_empty()) {
		return 0.0f;
	}
	int clamped = MIN(p_col, p_line.length());
	return p_font->get_string_size(p_line.substr(0, clamped), HORIZONTAL_ALIGNMENT_LEFT, -1, p_font_size).x;
}

int _script_hit_test_col(
	const Ref<Font>& p_font, const String& p_line, float p_local_x, int p_font_size)
{
	const int len = p_line.length();
	if (len == 0 || p_font.is_null() || p_local_x <= 0.0f) {
		return 0;
	}
	int lo = 0;
	int hi = len;
	while (lo < hi) {
		int mid = lo + ((hi - lo) >> 1);
		float w = _script_prefix_width(p_font, p_line, mid + 1, p_font_size);
		if (w < p_local_x) {
			lo = mid + 1;
		} else {
			hi = mid;
		}
	}
	if (lo >= len) {
		float w_prev = _script_prefix_width(p_font, p_line, len - 1, p_font_size);
		float w_end = _script_prefix_width(p_font, p_line, len, p_font_size);
		return (p_local_x < (w_prev + w_end) * 0.5f) ? (len - 1) : len;
	}
	float w0 = _script_prefix_width(p_font, p_line, lo, p_font_size);
	float w1 = _script_prefix_width(p_font, p_line, lo + 1, p_font_size);
	return (p_local_x < (w0 + w1) * 0.5f) ? lo : (lo + 1);
}

void _script_set_clipboard(const String& p_text)
{
	s_internal_clipboard = p_text;
	if (DisplayServer::is_initialized()) {
		DisplayServer::clipboard_set(p_text);
	}
}

String _script_get_clipboard()
{
	if (DisplayServer::is_initialized()) {
		String sys = DisplayServer::clipboard_get();
		if (!sys.is_empty()) {
			return sys;
		}
	}
	return s_internal_clipboard;
}

} // namespace

void editor_script_reset_file(const String& p_path, const Vector<String>& p_prev_lines,
	bool p_prev_dirty, int p_prev_caret_line, bool p_preserve_undo_if_same,
	const Vector<String>& p_new_lines)
{
	_script_break_coalesce();
	s_mouse_selecting = false;

	if (p_preserve_undo_if_same && !p_path.is_empty() && p_path == s_script_tracked_path &&
		!p_prev_lines.is_empty()) {
		bool differs = (p_prev_lines.size() != p_new_lines.size());
		if (!differs) {
			for (int i = 0; i < p_prev_lines.size(); i++) {
				if (p_prev_lines[i] != p_new_lines[i]) {
					differs = true;
					break;
				}
			}
		}
		if (differs) {
			int cl = p_prev_caret_line;
			int cc = s_caret_col;
			_clamp_script_pos(p_prev_lines, cl, cc);
			_script_push_undo(p_prev_lines, cl, cc, cl, cc, p_prev_dirty, SCRIPT_COALESCE_NONE);
		}
		int new_cl = CLAMP(p_prev_caret_line, 0, MAX(0, (int)p_new_lines.size() - 1));
		_clamp_script_pos(p_new_lines, new_cl, s_caret_col);
		s_anchor_line = new_cl;
		s_anchor_col = s_caret_col;
		s_preferred_col = s_caret_col;
		return;
	}

	s_script_tracked_path = p_path;
	s_caret_col = 0;
	s_anchor_line = 0;
	s_anchor_col = 0;
	s_preferred_col = 0;
	s_scroll_x = 0.0f;
	s_undo_stack.clear();
	s_redo_stack.clear();
}

void editor_script_set_caret(
	const Vector<String>& p_lines, int& r_caret_line, int p_line, int p_col)
{
	r_caret_line = p_line;
	s_caret_col = p_col;
	_clamp_script_pos(p_lines, r_caret_line, s_caret_col);
	_script_collapse_selection_to_caret(r_caret_line);
	s_preferred_col = s_caret_col;
	s_mouse_selecting = false;
	_script_break_coalesce();
}

bool editor_script_is_dragging()
{
	return s_mouse_selecting;
}

bool editor_script_handle_mouse_button(const InputEvent& p_event, const Ref<Font>& p_font,
	const Rect2& p_vp, float p_gutter_w, float p_line_h, const Vector<String>& p_lines,
	int& r_scroll_line, int& r_caret_line)
{
	if (p_event.type != InputEventType::MOUSE_BUTTON ||
		p_event.mouse_button.button_index != MouseButton::LEFT) {
		return false;
	}
	if (!p_event.is_pressed()) {
		if (s_mouse_selecting) {
			s_mouse_selecting = false;
			return true;
		}
		return false;
	}
	if (p_lines.is_empty()) {
		return false;
	}

	_clamp_all_script_positions(p_lines, r_caret_line);
	_script_break_coalesce();

	const Point2 mpos = p_event.mouse_button.position;
	if (mpos.y < p_vp.position.y + 31.0f) {
		return false;
	}
	const float top_y = p_vp.position.y + 36.0f;
	const float base_x = p_vp.position.x + p_gutter_w + 10.0f;
	const int row_offset = (int)Math::floor((mpos.y - top_y) / MAX(1.0f, p_line_h));
	const int hit_line = CLAMP(r_scroll_line + row_offset, 0, (int)p_lines.size() - 1);
	const float local_x = (mpos.x - base_x) + s_scroll_x;
	const int hit_col = _script_hit_test_col(
		p_font, p_lines[hit_line], local_x, DisplayScale::script_font_size());

	const uint64_t now_ms = OS::get_ticks_msec();

	// Triple-click selects the entire line
	if (!p_event.mouse_button.double_click && hit_line == s_last_double_click_line &&
		(now_ms - s_last_double_click_ms) < 400) {
		s_last_double_click_ms = 0;
		s_last_double_click_line = -1;
		s_anchor_line = hit_line;
		s_anchor_col = 0;
		if (hit_line + 1 < p_lines.size()) {
			r_caret_line = hit_line + 1;
			s_caret_col = 0;
		} else {
			r_caret_line = hit_line;
			s_caret_col = p_lines[hit_line].length();
		}
		s_preferred_col = s_caret_col;
		s_mouse_selecting = false;
		return true;
	}

	// Double-click selects the word / token under the cursor
	if (p_event.mouse_button.double_click) {
		s_last_double_click_ms = now_ms;
		s_last_double_click_line = hit_line;
		const String& ln = p_lines[hit_line];
		const int len = ln.length();
		if (len == 0) {
			r_caret_line = hit_line;
			s_caret_col = 0;
			_script_collapse_selection_to_caret(r_caret_line);
		} else {
			int pivot = CLAMP(hit_col, 0, len - 1);
			if (hit_col == len && len > 0) {
				pivot = len - 1;
			} else if (hit_col > 0 && !_cpp_is_ident_char(ln[pivot]) && _cpp_is_ident_char(ln[hit_col - 1])) {
				pivot = hit_col - 1;
			}
			const int cls = _script_char_class(ln[pivot]);
			int w0 = pivot;
			int w1 = pivot + 1;
			while (w0 > 0 && _script_char_class(ln[w0 - 1]) == cls) {
				w0--;
			}
			while (w1 < len && _script_char_class(ln[w1]) == cls) {
				w1++;
			}
			s_anchor_line = hit_line;
			s_anchor_col = w0;
			r_caret_line = hit_line;
			s_caret_col = w1;
		}
		s_preferred_col = s_caret_col;
		s_mouse_selecting = false;
		return true;
	}

	// Clicking in the line-number gutter selects the whole line (with Shift extending)
	if (mpos.x < p_vp.position.x + p_gutter_w + 2.0f) {
		if (!p_event.is_shift_pressed()) {
			s_anchor_line = hit_line;
			s_anchor_col = 0;
		}
		if (hit_line + 1 < p_lines.size()) {
			r_caret_line = hit_line + 1;
			s_caret_col = 0;
		} else {
			r_caret_line = hit_line;
			s_caret_col = p_lines[hit_line].length();
		}
		s_preferred_col = s_caret_col;
		s_mouse_selecting = true;
		return true;
	}

	r_caret_line = hit_line;
	s_caret_col = hit_col;
	if (!p_event.is_shift_pressed()) {
		_script_collapse_selection_to_caret(r_caret_line);
	}
	s_preferred_col = s_caret_col;
	s_mouse_selecting = true;
	return true;
}

bool editor_script_handle_mouse_motion(const InputEvent& p_event, const Ref<Font>& p_font,
	const Rect2& p_vp, float p_gutter_w, float p_line_h, const Vector<String>& p_lines,
	int& r_scroll_line, int& r_caret_line)
{
	if (!s_mouse_selecting || p_event.type != InputEventType::MOUSE_MOTION || p_lines.is_empty()) {
		return false;
	}
	if ((p_event.mouse_motion.button_mask & (uint32_t)MouseButtonMask::LEFT) == 0) {
		s_mouse_selecting = false;
		return false;
	}

	const Point2 mpos = p_event.mouse_motion.position;
	const float top_y = p_vp.position.y + 36.0f;
	const float bot_y = p_vp.position.y + p_vp.size.y - 6.0f;
	const int max_vis = MAX(1, (int)((p_vp.size.y - 42.0f) / MAX(1.0f, p_line_h)));

	if (mpos.y < top_y && r_scroll_line > 0) {
		r_scroll_line = MAX(0, r_scroll_line - 1);
	} else if (mpos.y > bot_y && r_scroll_line + max_vis < p_lines.size()) {
		r_scroll_line = MIN((int)p_lines.size() - 1, r_scroll_line + 1);
	}

	const float base_x = p_vp.position.x + p_gutter_w + 10.0f;
	const int row_offset = (int)Math::floor((mpos.y - top_y) / MAX(1.0f, p_line_h));
	const int hit_line = CLAMP(r_scroll_line + row_offset, 0, (int)p_lines.size() - 1);
	const float local_x = (mpos.x - base_x) + s_scroll_x;
	const int hit_col = _script_hit_test_col(
		p_font, p_lines[hit_line], local_x, DisplayScale::script_font_size());

	if (hit_line != r_caret_line || hit_col != s_caret_col) {
		r_caret_line = hit_line;
		s_caret_col = hit_col;
		s_preferred_col = s_caret_col;
		return true;
	}
	return false;
}

bool editor_script_handle_key(const InputEvent& p_event, const Rect2& p_vp, float p_line_h,
	Vector<String>& r_lines, int& r_scroll_line, int& r_caret_line, bool& r_dirty)
{
	if (p_event.type != InputEventType::KEY || !p_event.is_pressed()) {
		return false;
	}
	if (r_lines.is_empty()) {
		r_lines.push_back("");
	}
	_clamp_all_script_positions(r_lines, r_caret_line);

	const Key code = (p_event.key.keycode != Key::NONE) ? p_event.key.keycode
														: p_event.key.physical_keycode;
	const bool ctrl = p_event.is_ctrl_pressed() || p_event.is_meta_pressed();
	const bool shift = p_event.is_shift_pressed();
	const int max_vis = MAX(1, (int)((p_vp.size.y - 42.0f) / MAX(1.0f, p_line_h)));

	// Escape clears active selection first before unfocusing editor
	if (code == Key::ESCAPE) {
		if (_script_has_selection(r_caret_line)) {
			_script_collapse_selection_to_caret(r_caret_line);
			_script_break_coalesce();
			return true;
		}
		return false;
	}

	// Undo: Ctrl+Z / Cmd+Z (without Shift)
	if (ctrl && !shift && code == Key::Z) {
		_script_break_coalesce();
		if (s_undo_stack.is_empty()) {
			return true;
		}
		if ((int)s_redo_stack.size() >= SCRIPT_MAX_UNDO_STEPS) {
			s_redo_stack.remove_at(0);
		}
		s_redo_stack.push_back(ScriptUndoSnapshot(
			r_lines, r_caret_line, s_caret_col, s_anchor_line, s_anchor_col, r_dirty));

		const ScriptUndoSnapshot snap = s_undo_stack[s_undo_stack.size() - 1];
		s_undo_stack.remove_at(s_undo_stack.size() - 1);

		r_lines = std::get<0>(snap);
		if (r_lines.is_empty()) {
			r_lines.push_back("");
		}
		r_caret_line = std::get<1>(snap);
		s_caret_col = std::get<2>(snap);
		s_anchor_line = std::get<3>(snap);
		s_anchor_col = std::get<4>(snap);
		r_dirty = std::get<5>(snap);
		_clamp_all_script_positions(r_lines, r_caret_line);
		s_preferred_col = s_caret_col;
		_script_ensure_caret_visible(r_lines, r_caret_line, r_scroll_line, max_vis);
		return true;
	}

	// Redo: Ctrl+Y / Cmd+Y or Ctrl+Shift+Z / Cmd+Shift+Z
	if (ctrl && (code == Key::Y || (shift && code == Key::Z))) {
		_script_break_coalesce();
		if (s_redo_stack.is_empty()) {
			return true;
		}
		if ((int)s_undo_stack.size() >= SCRIPT_MAX_UNDO_STEPS) {
			s_undo_stack.remove_at(0);
		}
		s_undo_stack.push_back(ScriptUndoSnapshot(
			r_lines, r_caret_line, s_caret_col, s_anchor_line, s_anchor_col, r_dirty));

		const ScriptUndoSnapshot snap = s_redo_stack[s_redo_stack.size() - 1];
		s_redo_stack.remove_at(s_redo_stack.size() - 1);

		r_lines = std::get<0>(snap);
		if (r_lines.is_empty()) {
			r_lines.push_back("");
		}
		r_caret_line = std::get<1>(snap);
		s_caret_col = std::get<2>(snap);
		s_anchor_line = std::get<3>(snap);
		s_anchor_col = std::get<4>(snap);
		r_dirty = std::get<5>(snap);
		_clamp_all_script_positions(r_lines, r_caret_line);
		s_preferred_col = s_caret_col;
		_script_ensure_caret_visible(r_lines, r_caret_line, r_scroll_line, max_vis);
		return true;
	}

	// Select All: Ctrl+A / Cmd+A
	if (ctrl && code == Key::A) {
		_script_break_coalesce();
		s_anchor_line = 0;
		s_anchor_col = 0;
		r_caret_line = (int)r_lines.size() - 1;
		s_caret_col = r_lines[r_caret_line].length();
		s_preferred_col = s_caret_col;
		return true;
	}

	// Copy: Ctrl+C / Cmd+C
	if (ctrl && code == Key::C) {
		_script_break_coalesce();
		if (_script_has_selection(r_caret_line)) {
			_script_set_clipboard(_script_get_selected_text(r_lines, r_caret_line));
		} else {
			_script_set_clipboard(r_lines[r_caret_line] + "\n");
		}
		return true;
	}

	// Cut: Ctrl+X / Cmd+X
	if (ctrl && code == Key::X) {
		_script_push_undo(
			r_lines, r_caret_line, s_caret_col, s_anchor_line, s_anchor_col, r_dirty);
		if (_script_has_selection(r_caret_line)) {
			_script_set_clipboard(_script_get_selected_text(r_lines, r_caret_line));
			_script_delete_selection(r_lines, r_caret_line);
		} else {
			_script_set_clipboard(r_lines[r_caret_line] + "\n");
			if (r_lines.size() > 1) {
				r_lines.remove_at(r_caret_line);
				if (r_caret_line >= r_lines.size()) {
					r_caret_line = (int)r_lines.size() - 1;
				}
			} else {
				r_lines.write[0] = "";
			}
			s_caret_col = MIN(s_caret_col, r_lines[r_caret_line].length());
			_script_collapse_selection_to_caret(r_caret_line);
			s_preferred_col = s_caret_col;
		}
		r_dirty = true;
		_script_break_coalesce();
		_script_ensure_caret_visible(r_lines, r_caret_line, r_scroll_line, max_vis);
		return true;
	}

	// Paste: Ctrl+V / Cmd+V
	if (ctrl && code == Key::V) {
		String clip = _script_get_clipboard();
		if (clip.is_empty()) {
			return true;
		}
		_script_push_undo(
			r_lines, r_caret_line, s_caret_col, s_anchor_line, s_anchor_col, r_dirty);
		_script_delete_selection(r_lines, r_caret_line);
		_script_insert_text(r_lines, r_caret_line, clip);
		r_dirty = true;
		_script_break_coalesce();
		_script_ensure_caret_visible(r_lines, r_caret_line, r_scroll_line, max_vis);
		return true;
	}

	// Horizontal & Line-Boundary Navigation: Left, Right, Home, End
	if (code == Key::LEFT || code == Key::RIGHT || code == Key::HOME || code == Key::END) {
		_script_break_coalesce();
		const bool had_sel = _script_has_selection(r_caret_line);
		int l0, c0, l1, c1;
		_script_ordered_selection(r_caret_line, l0, c0, l1, c1);

		if (code == Key::LEFT) {
			if (!shift && had_sel) {
				r_caret_line = l0;
				s_caret_col = c0;
			} else if (ctrl) {
				if (s_caret_col > 0) {
					s_caret_col = _script_prev_word_col(r_lines[r_caret_line], s_caret_col);
				} else if (r_caret_line > 0) {
					r_caret_line--;
					s_caret_col = r_lines[r_caret_line].length();
				}
			} else {
				if (s_caret_col > 0) {
					s_caret_col--;
				} else if (r_caret_line > 0) {
					r_caret_line--;
					s_caret_col = r_lines[r_caret_line].length();
				}
			}
		} else if (code == Key::RIGHT) {
			if (!shift && had_sel) {
				r_caret_line = l1;
				s_caret_col = c1;
			} else if (ctrl) {
				if (s_caret_col < r_lines[r_caret_line].length()) {
					s_caret_col = _script_next_word_col(r_lines[r_caret_line], s_caret_col);
				} else if (r_caret_line + 1 < r_lines.size()) {
					r_caret_line++;
					s_caret_col = 0;
				}
			} else {
				if (s_caret_col < r_lines[r_caret_line].length()) {
					s_caret_col++;
				} else if (r_caret_line + 1 < r_lines.size()) {
					r_caret_line++;
					s_caret_col = 0;
				}
			}
		} else if (code == Key::HOME) {
			if (ctrl) {
				r_caret_line = 0;
				s_caret_col = 0;
			} else {
				const String& ln = r_lines[r_caret_line];
				int first_non_ws = 0;
				while (first_non_ws < ln.length() &&
					   (ln[first_non_ws] == ' ' || ln[first_non_ws] == '\t')) {
					first_non_ws++;
				}
				s_caret_col = (s_caret_col == first_non_ws) ? 0 : first_non_ws;
			}
		} else if (code == Key::END) {
			if (ctrl) {
				r_caret_line = (int)r_lines.size() - 1;
			}
			s_caret_col = r_lines[r_caret_line].length();
		}

		if (!shift) {
			_script_collapse_selection_to_caret(r_caret_line);
		}
		s_preferred_col = s_caret_col;
		_script_ensure_caret_visible(r_lines, r_caret_line, r_scroll_line, max_vis);
		return true;
	}

	// Vertical Navigation: Up, Down, PageUp, PageDown
	if (code == Key::UP || code == Key::DOWN || code == Key::PAGEUP || code == Key::PAGEDOWN) {
		_script_break_coalesce();
		const int step = (code == Key::PAGEUP || code == Key::PAGEDOWN) ? MAX(1, max_vis - 2) : 1;
		const int dir = (code == Key::UP || code == Key::PAGEUP) ? -1 : 1;

		if (!shift && _script_has_selection(r_caret_line) && step == 1) {
			int l0, c0, l1, c1;
			_script_ordered_selection(r_caret_line, l0, c0, l1, c1);
			r_caret_line = (dir < 0) ? l0 : l1;
			s_preferred_col = (dir < 0) ? c0 : c1;
		}

		int next_line = r_caret_line + dir * step;
		if (next_line < 0) {
			r_caret_line = 0;
			if (step == 1 && r_caret_line == 0) {
				s_caret_col = 0;
				s_preferred_col = 0;
			} else {
				s_caret_col = MIN(s_preferred_col, r_lines[0].length());
			}
		} else if (next_line >= r_lines.size()) {
			r_caret_line = (int)r_lines.size() - 1;
			if (step == 1) {
				s_caret_col = r_lines[r_caret_line].length();
			} else {
				s_caret_col = MIN(s_preferred_col, r_lines[r_caret_line].length());
			}
		} else {
			r_caret_line = next_line;
			s_caret_col = MIN(s_preferred_col, r_lines[r_caret_line].length());
		}

		if (!shift) {
			_script_collapse_selection_to_caret(r_caret_line);
		}
		_script_ensure_caret_visible(r_lines, r_caret_line, r_scroll_line, max_vis);
		return true;
	}

	// Tab / Shift+Tab (single-cursor indent or multi-line block indent/unindent)
	if (code == Key::TAB) {
		int l0, c0, l1, c1;
		_script_ordered_selection(r_caret_line, l0, c0, l1, c1);
		const bool multi_line_sel = _script_has_selection(r_caret_line) && (l0 != l1);

		if (shift || multi_line_sel) {
			_script_push_undo(
				r_lines, r_caret_line, s_caret_col, s_anchor_line, s_anchor_col, r_dirty);
			int last_line = l1;
			if (multi_line_sel && c1 == 0 && last_line > l0) {
				last_line--;
			}
			for (int idx = l0; idx <= last_line; idx++) {
				String ln = r_lines[idx];
				if (shift) {
					int rem = 0;
					while (rem < 4 && rem < ln.length() && ln[rem] == ' ') {
						rem++;
					}
					if (rem > 0) {
						r_lines.write[idx] = ln.substr(rem);
						if (idx == s_anchor_line) {
							s_anchor_col = MAX(0, s_anchor_col - rem);
						}
						if (idx == r_caret_line) {
							s_caret_col = MAX(0, s_caret_col - rem);
						}
					}
				} else {
					r_lines.write[idx] = "    " + ln;
					if (idx == s_anchor_line) {
						s_anchor_col += 4;
					}
					if (idx == r_caret_line) {
						s_caret_col += 4;
					}
				}
			}
			s_preferred_col = s_caret_col;
			r_dirty = true;
			_script_break_coalesce();
			return true;
		}

		_script_push_undo(
			r_lines, r_caret_line, s_caret_col, s_anchor_line, s_anchor_col, r_dirty);
		_script_delete_selection(r_lines, r_caret_line);
		const int spaces = 4 - (s_caret_col % 4);
		String pad;
		for (int sp = 0; sp < spaces; sp++) {
			pad += " ";
		}
		_script_insert_text(r_lines, r_caret_line, pad);
		r_dirty = true;
		_script_break_coalesce();
		_script_ensure_caret_visible(r_lines, r_caret_line, r_scroll_line, max_vis);
		return true;
	}

	// Enter / Return with automatic C/C++ block indentation
	if (code == Key::ENTER || code == Key::KP_ENTER) {
		_script_push_undo(
			r_lines, r_caret_line, s_caret_col, s_anchor_line, s_anchor_col, r_dirty);
		_script_delete_selection(r_lines, r_caret_line);

		const String cur = r_lines[r_caret_line];
		const String before = cur.substr(0, s_caret_col);
		const String after = cur.substr(s_caret_col);

		int lead = 0;
		while (lead < before.length() && before[lead] == ' ') {
			lead++;
		}
		String indent = before.substr(0, lead);
		String trimmed_before = before.strip_edges(false, true);
		if (trimmed_before.ends_with("{") || trimmed_before.ends_with(":") ||
			trimmed_before.ends_with(" then") || trimmed_before == "then" ||
			trimmed_before.ends_with(" do") || trimmed_before == "do" ||
			trimmed_before == "else" || trimmed_before == "repeat" ||
			(trimmed_before.contains("function") && trimmed_before.ends_with(")"))) {
			indent += "    ";
		}

		r_lines.write[r_caret_line] = before;
		r_lines.insert(r_caret_line + 1, indent + after.strip_edges(true, false));
		r_caret_line++;
		s_caret_col = indent.length();
		_script_collapse_selection_to_caret(r_caret_line);
		s_preferred_col = s_caret_col;
		r_dirty = true;
		_script_break_coalesce();
		_script_ensure_caret_visible(r_lines, r_caret_line, r_scroll_line, max_vis);
		return true;
	}

	// Backspace
	if (code == Key::BACKSPACE) {
		if (_script_has_selection(r_caret_line)) {
			_script_push_undo(
				r_lines, r_caret_line, s_caret_col, s_anchor_line, s_anchor_col, r_dirty);
			_script_delete_selection(r_lines, r_caret_line);
			r_dirty = true;
			_script_break_coalesce();
			_script_ensure_caret_visible(r_lines, r_caret_line, r_scroll_line, max_vis);
			return true;
		}
		if (s_caret_col == 0 && r_caret_line == 0) {
			return true;
		}
		if (s_caret_col > 0) {
			_script_push_undo(r_lines, r_caret_line, s_caret_col, s_anchor_line, s_anchor_col,
				r_dirty, ctrl ? SCRIPT_COALESCE_NONE : SCRIPT_COALESCE_BACKSPACE);
			const String cur = r_lines[r_caret_line];
			int del_from = s_caret_col - 1;
			if (ctrl) {
				del_from = _script_prev_word_col(cur, s_caret_col);
			} else {
				bool all_lead_spaces = true;
				for (int k = 0; k < s_caret_col; k++) {
					if (cur[k] != ' ') {
						all_lead_spaces = false;
						break;
					}
				}
				if (all_lead_spaces && s_caret_col >= 4 && (s_caret_col % 4) == 0) {
					del_from = s_caret_col - 4;
				}
			}
			r_lines.write[r_caret_line] = cur.substr(0, del_from) + cur.substr(s_caret_col);
			s_caret_col = del_from;
		} else {
			_script_push_undo(
				r_lines, r_caret_line, s_caret_col, s_anchor_line, s_anchor_col, r_dirty);
			const int prev_len = r_lines[r_caret_line - 1].length();
			r_lines.write[r_caret_line - 1] = r_lines[r_caret_line - 1] + r_lines[r_caret_line];
			r_lines.remove_at(r_caret_line);
			r_caret_line--;
			s_caret_col = prev_len;
			_script_break_coalesce();
		}
		_script_collapse_selection_to_caret(r_caret_line);
		s_preferred_col = s_caret_col;
		r_dirty = true;
		_script_ensure_caret_visible(r_lines, r_caret_line, r_scroll_line, max_vis);
		return true;
	}

	// Forward Delete
	if (code == Key::KEY_DELETE) {
		if (_script_has_selection(r_caret_line)) {
			_script_push_undo(
				r_lines, r_caret_line, s_caret_col, s_anchor_line, s_anchor_col, r_dirty);
			_script_delete_selection(r_lines, r_caret_line);
			r_dirty = true;
			_script_break_coalesce();
			_script_ensure_caret_visible(r_lines, r_caret_line, r_scroll_line, max_vis);
			return true;
		}
		const String cur = r_lines[r_caret_line];
		if (s_caret_col < cur.length()) {
			_script_push_undo(r_lines, r_caret_line, s_caret_col, s_anchor_line, s_anchor_col,
				r_dirty, ctrl ? SCRIPT_COALESCE_NONE : SCRIPT_COALESCE_DELETE);
			const int del_to = ctrl ? _script_next_word_col(cur, s_caret_col) : (s_caret_col + 1);
			r_lines.write[r_caret_line] = cur.substr(0, s_caret_col) + cur.substr(del_to);
		} else if (r_caret_line + 1 < r_lines.size()) {
			_script_push_undo(
				r_lines, r_caret_line, s_caret_col, s_anchor_line, s_anchor_col, r_dirty);
			r_lines.write[r_caret_line] = cur + r_lines[r_caret_line + 1];
			r_lines.remove_at(r_caret_line + 1);
			_script_break_coalesce();
		} else {
			return true;
		}
		_script_collapse_selection_to_caret(r_caret_line);
		s_preferred_col = s_caret_col;
		r_dirty = true;
		return true;
	}

	// Printable Unicode character typing
	char32_t ch = p_event.key.unicode;
	if (ch >= 32 && ch != 127 && !ctrl) {
		const bool had_sel = _script_has_selection(r_caret_line);
		const int coalesce_mode =
			(had_sel || ch == ' ') ? SCRIPT_COALESCE_NONE : SCRIPT_COALESCE_INSERT;
		_script_push_undo(r_lines, r_caret_line, s_caret_col, s_anchor_line, s_anchor_col, r_dirty,
			coalesce_mode);
		if (had_sel) {
			_script_delete_selection(r_lines, r_caret_line);
		}
		_script_insert_text(r_lines, r_caret_line, String::chr(ch));
		if (ch == ' ') {
			_script_break_coalesce();
		}
		r_dirty = true;
		_script_ensure_caret_visible(r_lines, r_caret_line, r_scroll_line, max_vis);
		return true;
	}

	return false;
}

void _tokenize_lua_line(const String& p_line, int& r_ml_state, String& r_eq_delim,
	LocalVector<std::pair<std::pair<int, int>, Color>>* r_spans, const Color& p_col_default)
{
	const int len = p_line.length();
	if (len == 0) {
		return;
	}

	const Color col_comment(0.45f, 0.63f, 0.49f, 1.0f);
	const Color col_string(0.91f, 0.67f, 0.45f, 1.0f);
	const Color col_number(0.73f, 0.87f, 0.65f, 1.0f);
	const Color col_keyword(0.38f, 0.69f, 0.96f, 1.0f);
	const Color col_control(0.84f, 0.56f, 0.92f, 1.0f);
	const Color col_module(0.35f, 0.84f, 0.75f, 1.0f);
	const Color col_func(0.93f, 0.86f, 0.57f, 1.0f);
	const Color col_const(0.95f, 0.60f, 0.48f, 1.0f);
	const Color col_punct(0.67f, 0.73f, 0.81f, 1.0f);

	int i = 0;
	if (r_ml_state == LUA_ML_LONG_COMMENT || r_ml_state == LUA_ML_LONG_STRING) {
		const Color ml_col = (r_ml_state == LUA_ML_LONG_COMMENT) ? col_comment : col_string;
		int close_end = _find_lua_long_bracket_close(p_line, 0, r_eq_delim);
		if (close_end < 0) {
			if (r_spans) {
				_push_cpp_span(*r_spans, p_line, 0, len, ml_col);
			}
			return;
		}
		if (r_spans) {
			_push_cpp_span(*r_spans, p_line, 0, close_end, ml_col);
		}
		r_ml_state = LUA_ML_NORMAL;
		r_eq_delim = String();
		i = close_end;
	}

	while (i < len) {
		char32_t ch = p_line[i];
		if (ch == ' ' || ch == '\t') {
			i++;
			continue;
		}

		if (ch == '-' && i + 1 < len && p_line[i + 1] == '-') {
			int after_open = 0;
			String eqs;
			if (_try_parse_lua_long_bracket(p_line, i + 2, after_open, eqs)) {
				int close_end = _find_lua_long_bracket_close(p_line, after_open, eqs);
				if (close_end < 0) {
					if (r_spans) {
						_push_cpp_span(*r_spans, p_line, i, len, col_comment);
					}
					r_ml_state = LUA_ML_LONG_COMMENT;
					r_eq_delim = eqs;
					return;
				}
				if (r_spans) {
					_push_cpp_span(*r_spans, p_line, i, close_end, col_comment);
				}
				i = close_end;
				continue;
			}
			if (r_spans) {
				_push_cpp_span(*r_spans, p_line, i, len, col_comment);
			}
			return;
		}

		if (ch == '[') {
			int after_open = 0;
			String eqs;
			if (_try_parse_lua_long_bracket(p_line, i, after_open, eqs)) {
				int close_end = _find_lua_long_bracket_close(p_line, after_open, eqs);
				if (close_end < 0) {
					if (r_spans) {
						_push_cpp_span(*r_spans, p_line, i, len, col_string);
					}
					r_ml_state = LUA_ML_LONG_STRING;
					r_eq_delim = eqs;
					return;
				}
				if (r_spans) {
					_push_cpp_span(*r_spans, p_line, i, close_end, col_string);
				}
				i = close_end;
				continue;
			}
		}

		if (ch == '"' || ch == '\'') {
			int start = i++;
			while (i < len) {
				if (p_line[i] == '\\') {
					i = MIN(len, i + 2);
					continue;
				}
				if (p_line[i] == ch) {
					i++;
					break;
				}
				i++;
			}
			if (r_spans) {
				_push_cpp_span(*r_spans, p_line, start, i, col_string);
			}
			continue;
		}

		if (_cpp_is_digit(ch) || (ch == '.' && i + 1 < len && _cpp_is_digit(p_line[i + 1]))) {
			int start = i;
			if (ch == '0' && i + 1 < len && (p_line[i + 1] == 'x' || p_line[i + 1] == 'X')) {
				i += 2;
				while (i < len && (_cpp_is_hex_digit(p_line[i]) || p_line[i] == '.')) {
					i++;
				}
			} else {
				i++;
				while (i < len && (_cpp_is_digit(p_line[i]) || p_line[i] == '.')) {
					i++;
				}
				if (i < len && (p_line[i] == 'e' || p_line[i] == 'E')) {
					i++;
					if (i < len && (p_line[i] == '+' || p_line[i] == '-')) {
						i++;
					}
					while (i < len && _cpp_is_digit(p_line[i])) {
						i++;
					}
				}
			}
			if (r_spans) {
				_push_cpp_span(*r_spans, p_line, start, i, col_number);
			}
			continue;
		}

		if (_cpp_is_ident_start(ch)) {
			int start = i++;
			while (i < len && _cpp_is_ident_char(p_line[i])) {
				i++;
			}
			if (r_spans) {
				String word = p_line.substr(start, i - start);
				int look = i;
				while (look < len && (p_line[look] == ' ' || p_line[look] == '\t')) {
					look++;
				}
				const bool next_is_call = (look < len && (p_line[look] == '(' || p_line[look] == '"' || p_line[look] == '\'' || p_line[look] == '{'));
				Color c = p_col_default;
				if (_is_lua_control_keyword(word)) {
					c = col_control;
				} else if (_is_lua_lang_keyword(word)) {
					c = col_keyword;
				} else if (_is_lua_constant_keyword(word)) {
					c = col_const;
				} else if (_is_lua_builtin_module(word)) {
					c = col_module;
				} else if (next_is_call) {
					c = col_func;
				}
				_push_cpp_span(*r_spans, p_line, start, i, c);
			}
			continue;
		}

		int start = i++;
		if (r_spans) {
			_push_cpp_span(*r_spans, p_line, start, i, col_punct);
		}
	}
}

void editor_draw_script_view_lines(RID p_ci, const Ref<Font>& p_font, const Rect2& p_vp,
	float p_gutter_w, float p_line_h, const String& p_open_file_name,
	const Vector<String>& p_lines, int p_scroll_line, int p_max_vis, int p_caret_line,
	bool p_focused, const Color& p_col_text, const Color& p_col_subtext)
{
	const int total_lines = p_lines.size();
	const int start_line = CLAMP(p_scroll_line, 0, MAX(0, total_lines));
	const bool use_cpp_syntax = _is_cpp_syntax_filename(p_open_file_name);
	const bool use_lua_syntax = !use_cpp_syntax && _is_lua_syntax_filename(p_open_file_name);
	const int font_size = DisplayScale::script_font_size();
	const int line_num_font_size = DisplayScale::script_line_num_font_size();

	int clamped_caret_line = p_caret_line;
	_clamp_all_script_positions(p_lines, clamped_caret_line);

	const float max_w = MAX(0.0f, (p_vp.size.x - p_gutter_w - 6.0f) - 16.0f);
	if (p_focused && p_font.is_valid() && total_lines > 0 && max_w > 24.0f) {
		const float caret_px =
			_script_prefix_width(p_font, p_lines[clamped_caret_line], s_caret_col, font_size);
		if (caret_px - s_scroll_x > max_w - 10.0f) {
			s_scroll_x = caret_px - (max_w - 10.0f);
		} else if (caret_px - s_scroll_x < 0.0f) {
			s_scroll_x = MAX(0.0f, caret_px - 24.0f);
		}
	}

	const bool has_sel = _script_has_selection(clamped_caret_line);
	int sel_l0 = 0, sel_c0 = 0, sel_l1 = 0, sel_c1 = 0;
	if (has_sel) {
		_script_ordered_selection(clamped_caret_line, sel_l0, sel_c0, sel_l1, sel_c1);
	}

	int ml_state = CPP_ML_NORMAL;
	String raw_delim;
	if (use_cpp_syntax) {
		for (int idx = 0; idx < start_line; idx++) {
			_tokenize_cpp_line(p_lines[idx], ml_state, raw_delim, nullptr, p_col_text);
		}
	} else if (use_lua_syntax) {
		for (int idx = 0; idx < start_line; idx++) {
			_tokenize_lua_line(p_lines[idx], ml_state, raw_delim, nullptr, p_col_text);
		}
	}

	LocalVector<std::pair<std::pair<int, int>, Color>> spans;
	float ly = p_vp.position.y + 36.0f;

	for (int idx = start_line; idx < total_lines && (idx - start_line) < p_max_vis; idx++) {
		const bool is_caret = (p_focused && idx == clamped_caret_line);
		Rect2 lrect(p_vp.position.x + p_gutter_w + 2.0f, ly, p_vp.size.x - p_gutter_w - 6.0f, p_line_h);
		if (is_caret && !has_sel) {
			Renderer::canvas_item_add_rect(p_ci, lrect, Color(0.13f, 0.18f, 0.25f, 1.0f));
		}

		if (p_font.is_valid()) {
			const float ascent = p_font->get_ascent(font_size);
			const float descent = p_font->get_descent(font_size);
			const float by = (ascent > 0.0f)
				? Math::round(lrect.position.y + (lrect.size.y + ascent - descent) * 0.5f)
				: Math::round(lrect.position.y + lrect.size.y * 0.65f);

			const Color line_num_col = is_caret ? Color(0.76f, 0.85f, 0.96f, 1.0f) : p_col_subtext;
			p_font->draw_string(p_ci, Point2(p_vp.position.x + 6.0f, by), itos(idx + 1),
				HORIZONTAL_ALIGNMENT_RIGHT, p_gutter_w - 12.0f, line_num_font_size, line_num_col);

			const float base_x = lrect.position.x + 8.0f;
			const String& line = p_lines[idx];

			if (max_w > 0.0f) {
				// Draw text selection highlight behind text spans
				if (has_sel && idx >= sel_l0 && idx <= sel_l1) {
					const int c0 = (idx == sel_l0) ? CLAMP(sel_c0, 0, line.length()) : 0;
					const int c1 = (idx == sel_l1) ? CLAMP(sel_c1, 0, line.length()) : line.length();
					float x0 = _script_prefix_width(p_font, line, c0, font_size) - s_scroll_x;
					float x1 = _script_prefix_width(p_font, line, c1, font_size) - s_scroll_x +
							   ((idx < sel_l1) ? 7.0f : 0.0f);
					x0 = CLAMP(x0, 0.0f, max_w);
					x1 = CLAMP(x1, 0.0f, max_w);
					if (x1 > x0) {
						const Color sel_col = p_focused
							? Color(0.22f, 0.56f, 0.92f, 0.36f)
							: Color(0.22f, 0.46f, 0.72f, 0.22f);
						Renderer::canvas_item_add_rect(p_ci,
							Rect2(base_x + x0, lrect.position.y + 1.0f, x1 - x0, p_line_h - 2.0f),
							sel_col);
					}
				}

				int vis_col = 0;
				if (s_scroll_x > 0.5f && !line.is_empty()) {
					int lo = 0;
					int hi = line.length();
					while (lo < hi) {
						int mid = lo + ((hi - lo) >> 1);
						if (_script_prefix_width(p_font, line, mid, font_size) < s_scroll_x) {
							lo = mid + 1;
						} else {
							hi = mid;
						}
					}
					vis_col = lo;
				}

				if (use_cpp_syntax || use_lua_syntax) {
					spans.clear();
					if (use_cpp_syntax) {
						_tokenize_cpp_line(line, ml_state, raw_delim, &spans, p_col_text);
					} else {
						_tokenize_lua_line(line, ml_state, raw_delim, &spans, p_col_text);
					}
					for (uint32_t s = 0; s < spans.size(); s++) {
						const int sp_end = spans[s].first.second;
						if (sp_end <= vis_col) {
							continue;
						}
						const int draw_start = MAX(spans[s].first.first, vis_col);
						const float x_off =
							_script_prefix_width(p_font, line, draw_start, font_size) - s_scroll_x;
						if (x_off >= max_w) {
							break;
						}
						String seg = line.substr(draw_start, sp_end - draw_start);
						p_font->draw_string(p_ci, Point2(base_x + x_off, by), seg,
							HORIZONTAL_ALIGNMENT_LEFT, max_w - x_off, font_size, spans[s].second);
					}
				} else if (vis_col < line.length()) {
					String trimmed = line.strip_edges();
					Color line_col = (trimmed.begins_with("#") || trimmed.begins_with(";"))
						? Color(0.46f, 0.64f, 0.50f, 1.0f)
						: p_col_text;
					const float x_off =
						_script_prefix_width(p_font, line, vis_col, font_size) - s_scroll_x;
					if (x_off < max_w) {
						p_font->draw_string(p_ci, Point2(base_x + x_off, by), line.substr(vis_col),
							HORIZONTAL_ALIGNMENT_LEFT, max_w - x_off, font_size, line_col);
					}
				}

				if (is_caret) {
					const float caret_off =
						_script_prefix_width(p_font, line, s_caret_col, font_size) - s_scroll_x;
					if (caret_off >= -1.0f && caret_off <= max_w + 2.0f) {
						const float bar_h = MIN(p_line_h - 4.0f,
							Math::round(16.0f * DisplayScale::get_script_scale()));
						const float bar_y = Math::round(lrect.position.y + (lrect.size.y - bar_h) * 0.5f);
						Renderer::canvas_item_add_rect(p_ci,
							Rect2(base_x + MAX(0.0f, caret_off), bar_y, 2.0f, bar_h),
							Color(0.38f, 0.80f, 1.0f, 0.95f));
					}
				}
			}
		}

		ly += p_line_h;
	}
}

bool editor_create_lua_prototype_script(const String& p_project_path,
	const String& p_project_name, bool p_use_3d, String& r_created_path, bool& r_is_entry_script)
{
	if (p_project_path.is_empty()) {
		return false;
	}
	const bool has_entry = FileAccess::exists(p_project_path.path_join("game.lua")) ||
						   FileAccess::exists(p_project_path.path_join("main.lua"));
	if (!has_entry) {
		r_created_path = p_project_path.path_join("game.lua");
		r_is_entry_script = true;
		Ref<FileAccess> fa = FileAccess::open(r_created_path, FileAccess::WRITE);
		if (fa.is_null()) {
			return false;
		}
		fa->store_line("-- " + p_project_name + " - Voltaire Rapid-Prototyping Lua Script");
		fa->store_line("-- Edit this file and press Ctrl+S (or F6 during Play) to hot-reload instantly!");
		fa->store_line("-- Note: Lua runs dynamically in Editor/Debug builds for zero-compile prototyping.");
		fa->store_line("");
		if (p_use_3d) {
			fa->store_line("local state = { cube = nil, orbs = {}, vy = 0.0, score = 0 }");
			fa->store_line("");
			fa->store_line("function init(root)");
			fa->store_line("    -- Works standalone OR layered directly on top of an existing C++ scene!");
			fa->store_line("    if root:get_child_count() == 0 then");
			fa->store_line("        voltaire.setup_environment(0.06, 0.09, 0.15, 0.58, 0.68, 0.84, 0.7)");
			fa->store_line("        voltaire.spawn_light3d(\"directional\", \"ProtoSun\", 9.0, 15.0, 11.0, 1.35)");
			fa->store_line("        voltaire.spawn_box3d(\"ProtoFloor\", 0.0, -0.25, 0.0, 18.0, 0.5, 18.0, 0.16, 0.22, 0.30, \"static\")");
			fa->store_line("        voltaire.spawn_camera3d(\"ProtoCam\", 0.0, 6.5, 11.0, 0.0, 0.8, 0.0, 64.0)");
			fa->store_line("    end");
			fa->store_line("");
			fa->store_line("    state.cube = voltaire.spawn_box3d(\"LuaProtoPlayer\", 0.0, 0.65, 2.5, 1.1, 1.1, 1.1, 0.18, 0.85, 0.98)");
			fa->store_line("    state.cube:set_material(0.18, 0.85, 0.98, 0.25, 0.20, 0.05, 0.35, 0.50, 1.2)");
			fa->store_line("    state.orbs = {}");
			fa->store_line("    for i = 1, 5 do");
			fa->store_line("        local ang = (i - 1) * (math.pi * 2.0 / 5.0)");
			fa->store_line("        local orb = voltaire.spawn_sphere3d(\"ProtoOrb_\" .. i, math.cos(ang) * 4.2, 0.8, math.sin(ang) * 4.2, 0.38, 0.98, 0.78, 0.22)");
			fa->store_line("        orb:set_material(0.98, 0.78, 0.22, 0.20, 0.35, 0.65, 0.42, 0.06, 1.5)");
			fa->store_line("        state.orbs[i] = { node = orb, bx = math.cos(ang) * 4.2, bz = math.sin(ang) * 4.2, phase = i * 0.9 }");
			fa->store_line("    end");
			fa->store_line("    print(\"Lua 3D prototype ready! Press F5 to play or F6 to hot-reload.\")");
			fa->store_line("end");
			fa->store_line("");
			fa->store_line("function process(dt)");
			fa->store_line("    if not state.cube or not state.cube:is_valid() then return end");
			fa->store_line("    local speed = 6.5");
			fa->store_line("    local dx, dz = 0.0, 0.0");
			fa->store_line("    if voltaire.key_down(\"A\") or voltaire.key_down(\"LEFT\")  then dx = dx - 1.0 end");
			fa->store_line("    if voltaire.key_down(\"D\") or voltaire.key_down(\"RIGHT\") then dx = dx + 1.0 end");
			fa->store_line("    if voltaire.key_down(\"W\") or voltaire.key_down(\"UP\")    then dz = dz - 1.0 end");
			fa->store_line("    if voltaire.key_down(\"S\") or voltaire.key_down(\"DOWN\")  then dz = dz + 1.0 end");
			fa->store_line("");
			fa->store_line("    local x, y, z = state.cube:get_position()");
			fa->store_line("    if voltaire.key_just_pressed(\"SPACE\") and y <= 0.68 then");
			fa->store_line("        state.vy = 7.8");
			fa->store_line("    end");
			fa->store_line("    state.vy = state.vy - 20.0 * dt");
			fa->store_line("    y = y + state.vy * dt");
			fa->store_line("    if y < 0.65 then y = 0.65; state.vy = 0.0 end");
			fa->store_line("    x = x + dx * speed * dt");
			fa->store_line("    z = z + dz * speed * dt");
			fa->store_line("    state.cube:set_position(x, y, z)");
			fa->store_line("    state.cube:rotate_y(1.4 * dt)");
			fa->store_line("");
			fa->store_line("    local t = voltaire.time()");
			fa->store_line("    for _, item in ipairs(state.orbs) do");
			fa->store_line("        if item.node and item.node:is_valid() and item.node:is_visible() then");
			fa->store_line("            local oy = 0.85 + math.sin(t * 3.2 + item.phase) * 0.22");
			fa->store_line("            item.node:set_position(item.bx, oy, item.bz)");
			fa->store_line("            local dist2 = (x - item.bx) * (x - item.bx) + (z - item.bz) * (z - item.bz)");
			fa->store_line("            if dist2 < 1.15 then");
			fa->store_line("                item.node:set_visible(false)");
			fa->store_line("                state.score = state.score + 1");
			fa->store_line("                print(\"Collected prototype orb! Score:\", state.score)");
			fa->store_line("            end");
			fa->store_line("        end");
			fa->store_line("    end");
			fa->store_line("end");
			fa->store_line("");
			fa->store_line("function draw(hud)");
			fa->store_line("    hud:draw_rect(18, 16, 470, 56, 0.05, 0.08, 0.14, 0.84)");
			fa->store_line("    hud:draw_text(30, 38, string.format(\"LUA PROTOTYPE  |  Orbs: %d / %d\", state.score, #state.orbs), 16, 0.30, 0.90, 1.0)");
			fa->store_line("    hud:draw_text(30, 59, \"WASD/Arrows: Move  |  Space: Hop  |  F6: Live Hot-Reload Lua\", 13, 0.76, 0.86, 0.96)");
			fa->store_line("end");
		} else {
			fa->store_line("local state = { player = nil, speed = 280.0 }");
			fa->store_line("");
			fa->store_line("function init(root)");
			fa->store_line("    state.player = voltaire.spawn_node2d(\"LuaPlayer2D\", 320, 240, 56, 56, 0.18, 0.84, 0.98, 1.0)");
			fa->store_line("    print(\"Lua 2D prototype ready! Press F5 to play or F6 to hot-reload.\")");
			fa->store_line("end");
			fa->store_line("");
			fa->store_line("function process(dt)");
			fa->store_line("    if not state.player or not state.player:is_valid() then return end");
			fa->store_line("    local dx, dy = 0.0, 0.0");
			fa->store_line("    if voltaire.key_down(\"A\") or voltaire.key_down(\"LEFT\")  then dx = dx - 1.0 end");
			fa->store_line("    if voltaire.key_down(\"D\") or voltaire.key_down(\"RIGHT\") then dx = dx + 1.0 end");
			fa->store_line("    if voltaire.key_down(\"W\") or voltaire.key_down(\"UP\")    then dy = dy - 1.0 end");
			fa->store_line("    if voltaire.key_down(\"S\") or voltaire.key_down(\"DOWN\")  then dy = dy + 1.0 end");
			fa->store_line("    state.player:translate(dx * state.speed * dt, dy * state.speed * dt)");
			fa->store_line("end");
			fa->store_line("");
			fa->store_line("function draw(hud)");
			fa->store_line("    hud:draw_rect(18, 16, 460, 52, 0.05, 0.08, 0.14, 0.84)");
			fa->store_line("    hud:draw_text(30, 38, \"LUA 2D PROTOTYPE  --  WASD / Arrows to Move\", 15, 0.30, 0.90, 1.0)");
			fa->store_line("    hud:draw_text(30, 57, \"Edit res://game.lua & press Ctrl+S or F6 to hot-reload!\", 13, 0.76, 0.86, 0.96)");
			fa->store_line("end");
		}
		fa->close();
		return true;
	}

	int idx = 1;
	String candidate = p_project_path.path_join("node_script.lua");
	while (FileAccess::exists(candidate)) {
		candidate = p_project_path.path_join(vformat("script_%d.lua", idx++));
	}
	r_created_path = candidate;
	r_is_entry_script = false;

	Ref<FileAccess> fa = FileAccess::open(r_created_path, FileAccess::WRITE);
	if (fa.is_null()) {
		return false;
	}
	fa->store_line("-- Per-Node Voltaire Lua Script (" + r_created_path.get_file() + ")");
	fa->store_line("-- Attach via `node:attach_script(\"res://" + r_created_path.get_file() + "\")` or .vscn scene.");
	fa->store_line("");
	fa->store_line("function ready(self)");
	fa->store_line("    self.speed = 180.0");
	fa->store_line("    print(\"Node ready:\", self:get_name())");
	fa->store_line("end");
	fa->store_line("");
	fa->store_line("function process(self, dt)");
	fa->store_line("    self:rotate(1.2 * dt)");
	fa->store_line("end");
	fa->close();
	return true;
}

bool editor_find_node_in_project_sources(const String& p_project_path,
	const String& p_open_file_path, const String& p_node_nm, const String& p_type_nm,
	String& r_best_file, int& r_best_line)
{
	r_best_file = String();
	r_best_line = -1;

	Vector<String> src_files;
	if (!p_open_file_path.is_empty()) {
		String low_open = p_open_file_path.to_lower();
		if (low_open.ends_with(".lua") || low_open.ends_with(".cpp") ||
			low_open.ends_with(".h") || low_open.ends_with(".hpp")) {
			src_files.push_back(p_open_file_path);
		}
	}
	const String dirs[3] = {
		p_project_path,
		p_project_path.path_join("scripts"),
		p_project_path.path_join("src")
	};
	for (int d = 0; d < 3; d++) {
		if (!DirAccess::dir_exists_absolute(dirs[d])) {
			continue;
		}
		Ref<DirAccess> da = DirAccess::open(dirs[d]);
		if (da.is_null()) {
			continue;
		}
		da->list_dir_begin();
		String it = da->get_next();
		while (!it.is_empty()) {
			if (!da->current_is_dir()) {
				String low = it.to_lower();
				if (low.ends_with(".lua") || low.ends_with(".c") || low.ends_with(".cpp") ||
					low.ends_with(".h") || low.ends_with(".hpp") || low.ends_with(".odin") ||
					low.ends_with(".zig") || low.ends_with(".rs") || low.ends_with(".nim") ||
					low.ends_with(".c3")) {
					String fp = dirs[d].path_join(it);
					if (!src_files.has(fp)) {
						src_files.push_back(fp);
					}
				}
			}
			it = da->get_next();
		}
		da->list_dir_end();
	}

	String quoted = "\"" + p_node_nm + "\"";
	String base_prefix = p_node_nm;
	int us_pos = p_node_nm.rfind("_");
	if (us_pos > 0) {
		base_prefix = p_node_nm.substr(0, us_pos);
	}

	int best_score = 0;
	for (int f = 0; f < src_files.size(); f++) {
		Error err = OK;
		String txt = FileAccess::get_file_as_string(src_files[f], &err);
		if (err != OK || txt.is_empty()) {
			continue;
		}
		Vector<String> lines = txt.split("\n", true);
		for (int l = 0; l < lines.size(); l++) {
			const String& ln = lines[l];
			int score = 0;
			if (ln.contains(quoted)) {
				score = (ln.contains("set_name") || ln.contains("spawn_")) ? 100 : 90;
			} else if (base_prefix.length() >= 4 && ln.contains("\"" + base_prefix)) {
				score = 70;
			} else if (p_node_nm.length() >= 3 && ln.contains(p_node_nm)) {
				score = 50;
			} else if (p_type_nm.length() >= 4 && ln.contains(p_type_nm)) {
				score = 20;
			}
			if (score > best_score) {
				best_score = score;
				r_best_file = src_files[f];
				r_best_line = l;
				if (score == 100) {
					return true;
				}
			}
		}
	}
	return !r_best_file.is_empty() && r_best_line >= 0;
}

} // namespace EditorUI

/* -------------------------------------------------------------------------- */
/*             Per-Device Display & Engine Layer Scaling Controls             */
/* -------------------------------------------------------------------------- */

namespace DisplayScale
{

static bool s_loaded = false;
static bool s_modal_open = false;
static float s_scales[LAYER_COUNT] = { 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f };
static float s_last_oversampling = 0.0f;

static constexpr float k_min_scales[LAYER_COUNT] = { 0.75f, 0.75f, 0.75f, 0.75f, 0.50f, 0.50f };
static constexpr float k_max_scales[LAYER_COUNT] = { 2.50f, 2.00f, 1.75f, 2.00f, 2.50f, 2.00f };
static constexpr const char* k_cfg_keys[LAYER_COUNT] = {
	"ui_global", "buttons", "docks", "script", "game_2d", "game_3d"
};
static constexpr const char* k_layer_titles[LAYER_COUNT] = {
	"Global UI Scale  (Menus & Workspace)",
	"Buttons & Toolbars Layer",
	"Docks, Inspector & Console Layer",
	"Script / Code Editor Layer",
	"Game 2D / HUD Layer",
	"Game 3D Render Resolution"
};

static constexpr int k_preset_count = 5;
static constexpr float k_presets[k_preset_count] = { 1.00f, 1.25f, 1.50f, 1.75f, 2.00f };

// Modal hit-testing state
static Rect2 s_modal_rect;
static Rect2 s_preset_rects[k_preset_count];
static Rect2 s_dec_rects[LAYER_COUNT];
static Rect2 s_val_rects[LAYER_COUNT];
static Rect2 s_inc_rects[LAYER_COUNT];
static Rect2 s_fit_win_rect;
static Rect2 s_reset_all_rect;
static Rect2 s_done_rect;
static int s_hover_id = -1;
static int s_pressed_id = -1;

static float _quantize_scale(int p_layer, float p_val)
{
	if (p_layer < 0 || p_layer >= LAYER_COUNT) {
		return 1.0f;
	}
	float q = Math::round(p_val * 20.0f) / 20.0f; // 5% increments (supports 100%, 110%, 125%, 150%, 175%, etc.)
	return CLAMP(q, k_min_scales[p_layer], k_max_scales[p_layer]);
}

static float _parse_scale_str(const String& p_raw)
{
	String s = p_raw.strip_edges().trim_suffix("%").strip_edges();
	if (s.is_empty()) {
		return -1.0f;
	}
	float v = s.to_float();
	if (v >= 25.0f) {
		v *= 0.01f;
	}
	return (v >= 0.25f && v <= 4.0f) ? v : -1.0f;
}

static String _resolve_scale_cfg_path()
{
	String dir = EditorPaths::are_paths_valid() ? EditorPaths::get_data_dir() : String();
	if (dir.is_empty()) {
		dir = OS::get_data_path();
	}
	if (dir.is_empty()) {
		String home = OS::get_environment("HOME");
		if (home.is_empty()) {
			home = OS::get_environment("USERPROFILE");
		}
		if (!home.is_empty()) {
			dir = home.simplify_path().path_join(".local/share/voltaire");
		}
	}
	return dir.is_empty() ? String() : dir.path_join("display_scale.cfg");
}

static void _fit_main_window_to_scale(bool p_force)
{
	if (!DisplayServer::is_initialized()) {
		return;
	}
	const DisplayServerEnums::WindowMode wm =
		DisplayServer::window_get_mode(DisplayServerEnums::MAIN_WINDOW_ID);
	if (wm == DisplayServerEnums::WINDOW_MODE_FULLSCREEN ||
		wm == DisplayServerEnums::WINDOW_MODE_EXCLUSIVE_FULLSCREEN ||
		wm == DisplayServerEnums::WINDOW_MODE_MAXIMIZED) {
		return;
	}
	const float us = s_scales[LAYER_UI_GLOBAL];
	Size2i cur = DisplayServer::window_get_size(DisplayServerEnums::MAIN_WINDOW_ID);
	Size2i desired(
		(int)Math::round(1240.0f * us),
		(int)Math::round(700.0f * us));

	int scr = DisplayServer::window_get_current_screen(DisplayServerEnums::MAIN_WINDOW_ID);
	Rect2i usable = DisplayServer::screen_get_usable_rect(scr);
	if (usable.size.x > 320 && usable.size.y > 240) {
		desired.x = MIN(desired.x, (int)Math::round((float)usable.size.x * 0.92f));
		desired.y = MIN(desired.y, (int)Math::round((float)usable.size.y * 0.90f));
	}

	if (!p_force && cur.x >= (int)Math::round(980.0f * us) && cur.y >= (int)Math::round(560.0f * us)) {
		return;
	}
	Size2i target = p_force ? desired : Size2i(MAX(cur.x, desired.x), MAX(cur.y, desired.y));
	if (usable.size.x > 320 && usable.size.y > 240) {
		target.x = MIN(target.x, usable.size.x);
		target.y = MIN(target.y, usable.size.y);
	}
	if (target != cur && target.x > 0 && target.y > 0) {
		DisplayServer::window_set_size(target, DisplayServerEnums::MAIN_WINDOW_ID);
		if (p_force && usable.size.x >= target.x && usable.size.y >= target.y) {
			DisplayServer::window_set_position(
				usable.position + (usable.size - target) / 2,
				DisplayServerEnums::MAIN_WINDOW_ID);
		}
	}
}

void ensure_loaded()
{
	if (s_loaded) {
		return;
	}
	s_loaded = true;

	String cfg_path = _resolve_scale_cfg_path();
	if (!cfg_path.is_empty() && FileAccess::exists(cfg_path)) {
		Ref<FileAccess> fa = FileAccess::open(cfg_path, FileAccess::READ);
		if (fa.is_valid()) {
			while (!fa->eof_reached()) {
				String line = fa->get_line().strip_edges();
				if (line.is_empty() || line.begins_with("#") || line.begins_with(";")) {
					continue;
				}
				int eq = line.find_char('=');
				if (eq <= 0) {
					continue;
				}
				String key = line.substr(0, eq).strip_edges().to_lower();
				float val = _parse_scale_str(line.substr(eq + 1));
				if (val <= 0.0f) {
					continue;
				}
				for (int i = 0; i < LAYER_COUNT; i++) {
					if (key == k_cfg_keys[i]) {
						s_scales[i] = _quantize_scale(i, val);
						break;
					}
				}
			}
		}
	}

	// Environment & CLI session overrides (`VOLTAIRE_UI_SCALE` and `--ui-scale <factor>`)
	String env_s = OS::get_environment("VOLTAIRE_UI_SCALE");
	if (!env_s.is_empty()) {
		float ev = _parse_scale_str(env_s);
		if (ev > 0.0f) {
			s_scales[LAYER_UI_GLOBAL] = _quantize_scale(LAYER_UI_GLOBAL, ev);
		}
	}
	const List<String>& args = OS::get_cmdline_args();
	for (const List<String>::Element* E = args.front(); E; E = E->next()) {
		const String& a = E->get();
		if (a == "--ui-scale" && E->next()) {
			float cv = _parse_scale_str(E->next()->get());
			if (cv > 0.0f) {
				s_scales[LAYER_UI_GLOBAL] = _quantize_scale(LAYER_UI_GLOBAL, cv);
			}
			E = E->next();
		} else if (a.begins_with("--ui-scale=")) {
			float cv = _parse_scale_str(a.substr(11));
			if (cv > 0.0f) {
				s_scales[LAYER_UI_GLOBAL] = _quantize_scale(LAYER_UI_GLOBAL, cv);
			}
		}
	}
}

void save_config()
{
	ensure_loaded();
	String cfg_path = _resolve_scale_cfg_path();
	if (cfg_path.is_empty()) {
		return;
	}
	String base_dir = cfg_path.get_base_dir();
	if (!DirAccess::dir_exists_absolute(base_dir)) {
		DirAccess::make_dir_recursive_absolute(base_dir);
	}
	Ref<FileAccess> fa = FileAccess::open(cfg_path, FileAccess::WRITE);
	if (fa.is_null()) {
		return;
	}
	fa->store_line("# Voltaire Per-Device Display & Engine Layer Scales (1.00 = 100%)");
	for (int i = 0; i < LAYER_COUNT; i++) {
		fa->store_line(vformat("%s=%.2f", k_cfg_keys[i], s_scales[i]));
	}
}

float get_scale(int p_layer)
{
	ensure_loaded();
	if (p_layer < 0 || p_layer >= LAYER_COUNT) {
		return 1.0f;
	}
	return s_scales[p_layer];
}

void set_scale(int p_layer, float p_value, bool p_persist)
{
	ensure_loaded();
	if (p_layer < 0 || p_layer >= LAYER_COUNT) {
		return;
	}
	const float prev = s_scales[p_layer];
	s_scales[p_layer] = _quantize_scale(p_layer, p_value);
	if (p_layer == LAYER_UI_GLOBAL && s_scales[p_layer] > prev + 0.01f) {
		_fit_main_window_to_scale(false);
	}
	if (Window* root = SceneTree::get_root()) {
		if (p_layer == LAYER_GAME_2D || p_layer == LAYER_GAME_3D) {
			apply_to_game_window(root, SceneTree::is_editor_preview());
		}
	}
	if (p_persist) {
		save_config();
	}
}

void step_scale(int p_layer, float p_delta, bool p_persist)
{
	ensure_loaded();
	if (p_layer < 0 || p_layer >= LAYER_COUNT) {
		return;
	}
	set_scale(p_layer, s_scales[p_layer] + p_delta, p_persist);
}

void reset_all(bool p_persist)
{
	ensure_loaded();
	for (int i = 0; i < LAYER_COUNT; i++) {
		s_scales[i] = 1.0f;
	}
	if (Window* root = SceneTree::get_root()) {
		apply_to_game_window(root, SceneTree::is_editor_preview());
	}
	if (p_persist) {
		save_config();
	}
}

int script_font_size()
{
	return CLAMP((int)Math::round(13.0f * get_script_scale()), 9, 32);
}

int script_line_num_font_size()
{
	return CLAMP((int)Math::round(12.0f * get_script_scale()), 8, 28);
}

float script_line_height()
{
	return Math::round(22.0f * get_script_scale());
}

float script_gutter_width()
{
	return Math::round(44.0f * get_script_scale());
}

void apply_font_oversampling(const Ref<Font>& p_font)
{
	ensure_loaded();
	const float target = CLAMP(
		MAX(s_scales[LAYER_UI_GLOBAL], s_scales[LAYER_GAME_2D]), 1.0f, 4.0f);
	if (Math::abs(target - s_last_oversampling) < 0.01f) {
		return;
	}
	s_last_oversampling = target;

	auto apply_one = [&](const Ref<Font>& f) {
		if (f.is_null() || TS.is_null()) {
			return;
		}
		if (FontFile* ff = dynamic_cast<FontFile*>(f.ptr())) {
			ff->set_oversampling(target);
		} else if (SystemFont* sf = dynamic_cast<SystemFont*>(f.ptr())) {
			sf->set_oversampling(target);
		}
		RID rid = f->_get_rid();
		if (rid.is_valid()) {
			TS->font_set_oversampling(rid, target);
		}
	};
	apply_one(p_font);
	if (ThemeDB::is_initialized()) {
		apply_one(ThemeDB::get_fallback_font());
	}
}

void apply_to_game_window(Window* p_window, bool p_is_preview)
{
	if (!p_window) {
		return;
	}
	ensure_loaded();
	p_window->set_scaling_3d_scale(s_scales[LAYER_GAME_3D]);
	if (!p_is_preview) {
		p_window->set_content_scale_factor(s_scales[LAYER_GAME_2D]);
	}
	if (ThemeDB::is_initialized()) {
		apply_font_oversampling(ThemeDB::get_fallback_font());
	}
}

String format_toolbar_label()
{
	return vformat("Scale %d%%", (int)Math::round(get_ui_scale() * 100.0f));
}

bool is_modal_open()
{
	return s_modal_open;
}

void set_modal_open(bool p_open)
{
	s_modal_open = p_open;
	s_hover_id = -1;
	s_pressed_id = -1;
}

bool handle_shortcut_key(const InputEvent& p_event, String* r_feedback)
{
	if (p_event.type != InputEventType::KEY || !p_event.is_pressed()) {
		return false;
	}
	const bool mod = p_event.is_ctrl_pressed() || p_event.is_meta_pressed();
	if (!mod) {
		return false;
	}
	const Key code = (p_event.key.keycode != Key::NONE) ? p_event.key.keycode
														: p_event.key.physical_keycode;
	const char32_t uni = p_event.key.unicode;
	if (code == Key::EQUAL || code == Key::PLUS || code == Key::KP_ADD || uni == '+' || uni == '=') {
		step_scale(LAYER_UI_GLOBAL, 0.10f, true);
		if (r_feedback) {
			*r_feedback = vformat("Global UI Scale: %d%% (Ctrl +/- to adjust, Ctrl+0 to reset)",
				(int)Math::round(get_ui_scale() * 100.0f));
		}
		return true;
	}
	if (code == Key::MINUS || code == Key::KP_SUBTRACT || uni == '-') {
		step_scale(LAYER_UI_GLOBAL, -0.10f, true);
		if (r_feedback) {
			*r_feedback = vformat("Global UI Scale: %d%% (Ctrl +/- to adjust, Ctrl+0 to reset)",
				(int)Math::round(get_ui_scale() * 100.0f));
		}
		return true;
	}
	if (code == Key::KEY_0 || code == Key::KP_0) {
		set_scale(LAYER_UI_GLOBAL, 1.0f, true);
		if (r_feedback) {
			*r_feedback = "Global UI Scale reset to 100%.";
		}
		return true;
	}
	return false;
}

// Button ID encoding for modal:
//   0..4              = Quick presets (100%..200%)
//   10 + layer*3 + 0  = Layer -10%
//   10 + layer*3 + 1  = Layer value pill (click to reset that layer to 100%)
//   10 + layer*3 + 2  = Layer +10%
//   100               = Fit Window
//   101               = Reset All
//   102               = Done
static void _compute_modal_layout(Size2 p_win)
{
	const float mw = CLAMP(p_win.x - 32.0f, 320.0f, 540.0f);
	const float mh = CLAMP(p_win.y - 28.0f, 280.0f, 468.0f);
	const float mx = Math::floor((p_win.x - mw) * 0.5f);
	const float my = Math::floor((p_win.y - mh) * 0.5f);
	s_modal_rect = Rect2(mx, my, mw, mh);

	const float inner_x = mx + 18.0f;
	const float inner_w = MAX(120.0f, mw - 36.0f);
	float cy = my + 60.0f;

	const float gap = 6.0f;
	const float pw = (inner_w - gap * (k_preset_count - 1)) / (float)k_preset_count;
	for (int p = 0; p < k_preset_count; p++) {
		s_preset_rects[p] = Rect2(inner_x + p * (pw + gap), cy, pw, 28.0f);
	}
	cy += 42.0f;

	const float avail_rows_h = MAX(120.0f, (my + mh - 52.0f) - cy);
	const float row_step = MIN(50.0f, avail_rows_h / (float)LAYER_COUNT);
	const float row_bh = CLAMP(row_step - 8.0f, 22.0f, 30.0f);
	const float bw = 48.0f;
	const float vw = 68.0f;
	const float right_edge = inner_x + inner_w;

	for (int i = 0; i < LAYER_COUNT; i++) {
		s_inc_rects[i] = Rect2(right_edge - bw, cy, bw, row_bh);
		s_val_rects[i] = Rect2(right_edge - bw - 6.0f - vw, cy, vw, row_bh);
		s_dec_rects[i] = Rect2(s_val_rects[i].position.x - 6.0f - bw, cy, bw, row_bh);
		cy += row_step;
	}

	const float fy = my + mh - 40.0f;
	s_done_rect = Rect2(right_edge - 82.0f, fy, 82.0f, 28.0f);
	s_reset_all_rect = Rect2(s_done_rect.position.x - 8.0f - 94.0f, fy, 94.0f, 28.0f);
	s_fit_win_rect = Rect2(s_reset_all_rect.position.x - 8.0f - 96.0f, fy, 96.0f, 28.0f);
}

static int _hit_test_modal_id(Point2 p_pt)
{
	for (int p = 0; p < k_preset_count; p++) {
		if (s_preset_rects[p].has_point(p_pt)) {
			return p;
		}
	}
	for (int i = 0; i < LAYER_COUNT; i++) {
		if (s_dec_rects[i].has_point(p_pt)) {
			return 10 + i * 3 + 0;
		}
		if (s_val_rects[i].has_point(p_pt)) {
			return 10 + i * 3 + 1;
		}
		if (s_inc_rects[i].has_point(p_pt)) {
			return 10 + i * 3 + 2;
		}
	}
	if (s_fit_win_rect.has_point(p_pt)) {
		return 100;
	}
	if (s_reset_all_rect.has_point(p_pt)) {
		return 101;
	}
	if (s_done_rect.has_point(p_pt)) {
		return 102;
	}
	return -1;
}

bool handle_modal_input(const InputEvent& p_event, Point2 p_logical_mouse, Size2 p_logical_win,
	bool& r_scales_changed)
{
	r_scales_changed = false;
	if (!s_modal_open) {
		return false;
	}
	_compute_modal_layout(p_logical_win);

	if (p_event.type == InputEventType::KEY && p_event.is_pressed()) {
		const Key code = (p_event.key.keycode != Key::NONE) ? p_event.key.keycode
															: p_event.key.physical_keycode;
		if (code == Key::ESCAPE || code == Key::ENTER || code == Key::KP_ENTER) {
			set_modal_open(false);
			return true;
		}
		if (handle_shortcut_key(p_event)) {
			r_scales_changed = true;
			return true;
		}
		return true;
	}

	if (p_event.type == InputEventType::MOUSE_MOTION) {
		s_hover_id = _hit_test_modal_id(p_logical_mouse);
		return true;
	}

	if (p_event.type == InputEventType::MOUSE_BUTTON) {
		if (p_event.mouse_button.button_index != MouseButton::LEFT) {
			return true;
		}
		const int hit = _hit_test_modal_id(p_logical_mouse);
		if (p_event.is_pressed()) {
			if (hit < 0 && !s_modal_rect.has_point(p_logical_mouse)) {
				set_modal_open(false);
				return true;
			}
			s_pressed_id = hit;
			s_hover_id = hit;
			return true;
		}

		const int activated = (s_pressed_id >= 0 && s_pressed_id == hit) ? hit : -1;
		s_pressed_id = -1;
		s_hover_id = hit;

		if (activated >= 0 && activated < k_preset_count) {
			set_scale(LAYER_UI_GLOBAL, k_presets[activated], true);
			r_scales_changed = true;
		} else if (activated >= 10 && activated < 10 + LAYER_COUNT * 3) {
			const int rel = activated - 10;
			const int layer = rel / 3;
			const int action = rel % 3;
			if (action == 0) {
				step_scale(layer, -0.10f, true);
			} else if (action == 1) {
				set_scale(layer, 1.0f, true);
			} else {
				step_scale(layer, 0.10f, true);
			}
			r_scales_changed = true;
		} else if (activated == 100) {
			_fit_main_window_to_scale(true);
			r_scales_changed = true;
		} else if (activated == 101) {
			reset_all(true);
			r_scales_changed = true;
		} else if (activated == 102) {
			set_modal_open(false);
		}
		return true;
	}

	return false;
}

static void _draw_modal_btn(RID p_ci, const Ref<Font>& p_font, const Rect2& p_rect,
	const String& p_label, int p_id, bool p_primary, bool p_active)
{
	if (p_rect.size.x <= 4.0f || p_rect.size.y <= 4.0f) {
		return;
	}
	const bool hovered = (s_hover_id == p_id);
	const bool pressed = (s_pressed_id == p_id && hovered);

	Color bg(0.19f, 0.23f, 0.29f, 1.0f);
	Color accent(0.0f, 0.75f, 0.95f, 1.0f);
	Color text_col(0.92f, 0.94f, 0.96f, 1.0f);

	if (p_primary) {
		bg = pressed ? Color(0.0f, 0.50f, 0.68f, 1.0f)
					 : (hovered ? Color(0.06f, 0.68f, 0.88f, 1.0f) : Color(0.02f, 0.58f, 0.78f, 1.0f));
		accent = Color(0.45f, 0.92f, 1.0f, 1.0f);
	} else if (p_active) {
		bg = hovered ? Color(0.24f, 0.36f, 0.48f, 1.0f) : Color(0.20f, 0.31f, 0.42f, 1.0f);
		accent = Color(0.0f, 0.88f, 1.0f, 1.0f);
	} else if (pressed) {
		bg = Color(0.15f, 0.20f, 0.27f, 1.0f);
	} else if (hovered) {
		bg = Color(0.27f, 0.34f, 0.44f, 1.0f);
	}

	const float strip_h = p_active ? 3.0f : 2.0f;
	Renderer::canvas_item_add_rect(p_ci, p_rect, bg);
	Renderer::canvas_item_add_rect(p_ci,
		Rect2(p_rect.position.x, p_rect.position.y + p_rect.size.y - strip_h, p_rect.size.x, strip_h),
		accent);

	if (p_font.is_valid() && p_rect.size.x > 12.0f) {
		float asc = p_font->get_ascent(12);
		float dsc = p_font->get_descent(12);
		float by = (asc > 0.0f)
			? Math::round(p_rect.position.y + (p_rect.size.y + asc - dsc) * 0.5f)
			: Math::round(p_rect.position.y + p_rect.size.y * 0.65f);
		p_font->draw_string(p_ci, Point2(p_rect.position.x + 4.0f, by), p_label,
			HORIZONTAL_ALIGNMENT_CENTER, p_rect.size.x - 8.0f, 12, text_col);
	}
}

void draw_modal(RID p_ci, const Ref<Font>& p_font, Size2 p_logical_win)
{
	if (!s_modal_open || !p_ci.is_valid()) {
		return;
	}
	ensure_loaded();
	_compute_modal_layout(p_logical_win);

	const Color col_dock(0.11f, 0.13f, 0.16f, 1.0f);
	const Color col_hdr(0.14f, 0.17f, 0.21f, 1.0f);
	const Color col_vp(0.06f, 0.07f, 0.09f, 1.0f);
	const Color col_accent(0.0f, 0.75f, 0.95f, 1.0f);
	const Color col_text(0.92f, 0.94f, 0.96f, 1.0f);
	const Color col_subtext(0.58f, 0.64f, 0.72f, 1.0f);

	// Dimmed backdrop
	Renderer::canvas_item_add_rect(p_ci,
		Rect2(0.0f, 0.0f, p_logical_win.x, p_logical_win.y),
		Color(0.02f, 0.03f, 0.04f, 0.74f));

	// Bordered modal panel
	Renderer::canvas_item_add_rect(p_ci, s_modal_rect, col_accent);
	Rect2 inner_panel(s_modal_rect.position.x + 2.0f, s_modal_rect.position.y + 2.0f,
		s_modal_rect.size.x - 4.0f, s_modal_rect.size.y - 4.0f);
	Renderer::canvas_item_add_rect(p_ci, inner_panel, col_dock);

	Rect2 hdr(inner_panel.position.x, inner_panel.position.y, inner_panel.size.x, 36.0f);
	Renderer::canvas_item_add_rect(p_ci, hdr, col_hdr);

	const float inner_x = s_modal_rect.position.x + 18.0f;
	const float inner_w = MAX(120.0f, s_modal_rect.size.x - 36.0f);

	if (p_font.is_valid()) {
		float h_asc = p_font->get_ascent(14);
		float h_dsc = p_font->get_descent(14);
		float h_by = Math::round(hdr.position.y + (hdr.size.y + h_asc - h_dsc) * 0.5f);
		p_font->draw_string(p_ci, Point2(inner_x, h_by),
			"DISPLAY & ENGINE LAYER SCALES   (Ctrl +/-  Quick Zoom)",
			HORIZONTAL_ALIGNMENT_LEFT, inner_w, 14, col_text);

		p_font->draw_string(p_ci, Point2(inner_x, s_modal_rect.position.y + 53.0f),
			"Quick Global UI Presets:", HORIZONTAL_ALIGNMENT_LEFT, inner_w, 11, col_subtext);
	}

	for (int p = 0; p < k_preset_count; p++) {
		bool active = Math::abs(s_scales[LAYER_UI_GLOBAL] - k_presets[p]) < 0.03f;
		_draw_modal_btn(p_ci, p_font, s_preset_rects[p],
			vformat("%d%%", (int)Math::round(k_presets[p] * 100.0f)), p, false, active);
	}

	for (int i = 0; i < LAYER_COUNT; i++) {
		const Rect2& vr = s_val_rects[i];
		const Rect2& dr = s_dec_rects[i];
		if (p_font.is_valid()) {
			float l_asc = p_font->get_ascent(13);
			float l_dsc = p_font->get_descent(13);
			float l_by = Math::round(vr.position.y + (vr.size.y + l_asc - l_dsc) * 0.5f);
			float max_lw = MAX(40.0f, dr.position.x - inner_x - 10.0f);
			p_font->draw_string(p_ci, Point2(inner_x, l_by), k_layer_titles[i],
				HORIZONTAL_ALIGNMENT_LEFT, max_lw, 13, (i == 0) ? col_accent : col_text);
		}

		_draw_modal_btn(p_ci, p_font, dr, "-10%", 10 + i * 3 + 0, false, false);

		// Clickable value box (click to reset that layer back to 100%)
		const int val_id = 10 + i * 3 + 1;
		const bool val_hover = (s_hover_id == val_id);
		Renderer::canvas_item_add_rect(p_ci, vr,
			val_hover ? Color(0.14f, 0.20f, 0.27f, 1.0f) : col_vp);
		if (p_font.is_valid()) {
			float v_asc = p_font->get_ascent(13);
			float v_dsc = p_font->get_descent(13);
			float v_by = Math::round(vr.position.y + (vr.size.y + v_asc - v_dsc) * 0.5f);
			const bool non_default = Math::abs(s_scales[i] - 1.0f) >= 0.03f;
			p_font->draw_string(p_ci, Point2(vr.position.x + 2.0f, v_by),
				vformat("%d%%", (int)Math::round(s_scales[i] * 100.0f)),
				HORIZONTAL_ALIGNMENT_CENTER, vr.size.x - 4.0f, 13,
				non_default ? col_accent : col_text);
		}

		_draw_modal_btn(p_ci, p_font, s_inc_rects[i], "+10%", 10 + i * 3 + 2, false, false);
	}

	if (p_font.is_valid()) {
		float f_avail = MAX(0.0f, s_fit_win_rect.position.x - inner_x - 8.0f);
		if (f_avail > 40.0f) {
			p_font->draw_string(p_ci,
				Point2(inner_x, s_done_rect.position.y + 18.0f),
				"Saved per-device  |  Click % to reset layer",
				HORIZONTAL_ALIGNMENT_LEFT, f_avail, 11, col_subtext);
		}
	}
	if (s_fit_win_rect.position.x >= inner_x) {
		_draw_modal_btn(p_ci, p_font, s_fit_win_rect, "Fit Window", 100, false, false);
	}
	_draw_modal_btn(p_ci, p_font, s_reset_all_rect, "Reset All", 101, false, false);
	_draw_modal_btn(p_ci, p_font, s_done_rect, "Done", 102, true, false);
}

} // namespace DisplayScale

#ifdef TOOLS_ENABLED
using UITextField = std::tuple<Rect2, String, String, int, int, float, bool>;

static inline bool _uitf_is_word_char(char32_t c)
{
	return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_';
}

static inline int _uitf_prev_word_boundary(const String& s, int pos)
{
	pos = CLAMP(pos, 0, s.length());
	while (pos > 0 && !_uitf_is_word_char(s[pos - 1])) {
		pos--;
	}
	while (pos > 0 && _uitf_is_word_char(s[pos - 1])) {
		pos--;
	}
	return pos;
}

static inline int _uitf_next_word_boundary(const String& s, int pos)
{
	int len = s.length();
	pos = CLAMP(pos, 0, len);
	while (pos < len && _uitf_is_word_char(s[pos])) {
		pos++;
	}
	while (pos < len && !_uitf_is_word_char(s[pos])) {
		pos++;
	}
	return pos;
}

int ui_tf_hit_test_cursor(const UITextField& p_tf, const Ref<Font>& p_font, int p_font_size, float p_mouse_x)
{
	if (p_font.is_null() || std::get<1>(p_tf).is_empty()) {
		return 0;
	}
	float local_x = p_mouse_x - (std::get<0>(p_tf).position.x + 10.0f) + std::get<5>(p_tf);
	if (local_x <= 0.0f) {
		return 0;
	}
	int len = std::get<1>(p_tf).length();
	float prev_w = 0.0f;
	for (int i = 1; i <= len; i++) {
		float w = p_font->get_string_size(
			std::get<1>(p_tf).substr(0, i), HORIZONTAL_ALIGNMENT_LEFT, -1, p_font_size).x;
		if (local_x < (prev_w + w) * 0.5f) {
			return i - 1;
		}
		prev_w = w;
	}
	return len;
}

bool ui_tf_handle_mouse_button(
	UITextField& r_tf, const InputEvent& p_event, const Ref<Font>& p_font, int p_font_size)
{
	if (p_event.type != InputEventType::MOUSE_BUTTON ||
		p_event.mouse_button.button_index != MouseButton::LEFT) {
		return false;
	}
	if (!p_event.is_pressed()) {
		if (std::get<6>(r_tf)) {
			std::get<6>(r_tf) = false;
			return true;
		}
		return false;
	}
	if (!std::get<0>(r_tf).has_point(p_event.mouse_button.position)) {
		std::get<6>(r_tf) = false;
		return false;
	}

	int len = std::get<1>(r_tf).length();
	std::get<3>(r_tf) = CLAMP(std::get<3>(r_tf), 0, len);
	std::get<4>(r_tf) = CLAMP(std::get<4>(r_tf), 0, len);

	if (p_event.mouse_button.double_click) {
		std::get<4>(r_tf) = 0;
		std::get<3>(r_tf) = std::get<1>(r_tf).length();
		std::get<6>(r_tf) = false;
		return true;
	}

	int idx = ui_tf_hit_test_cursor(r_tf, p_font, p_font_size, p_event.mouse_button.position.x);
	std::get<3>(r_tf) = idx;
	if (!p_event.is_shift_pressed()) {
		std::get<4>(r_tf) = idx;
	}
	std::get<6>(r_tf) = true;
	return true;
}

bool ui_tf_handle_mouse_motion(
	UITextField& r_tf, const InputEvent& p_event, const Ref<Font>& p_font, int p_font_size)
{
	if (!std::get<6>(r_tf) || p_event.type != InputEventType::MOUSE_MOTION) {
		return false;
	}
	int next = ui_tf_hit_test_cursor(r_tf, p_font, p_font_size, p_event.mouse_motion.position.x);
	if (next != std::get<3>(r_tf)) {
		std::get<3>(r_tf) = next;
		return true;
	}
	return false;
}

bool ui_tf_handle_key(UITextField& r_tf, const InputEvent& p_key_event, char32_t p_disallow_char)
{
	if (p_key_event.type != InputEventType::KEY || !p_key_event.is_pressed()) {
		return false;
	}

	int len = std::get<1>(r_tf).length();
	std::get<3>(r_tf) = CLAMP(std::get<3>(r_tf), 0, len);
	std::get<4>(r_tf) = CLAMP(std::get<4>(r_tf), 0, len);

	const Key code = p_key_event.key.keycode;
	const bool ctrl = p_key_event.is_ctrl_pressed() || p_key_event.is_meta_pressed();
	const bool shift = p_key_event.is_shift_pressed();

	auto erase_selection = [&]() -> bool {
		int sel_a = MIN(std::get<3>(r_tf), std::get<4>(r_tf));
		int sel_b = MAX(std::get<3>(r_tf), std::get<4>(r_tf));
		if (sel_a == sel_b) {
			return false;
		}
		std::get<1>(r_tf) = std::get<1>(r_tf).substr(0, sel_a) + std::get<1>(r_tf).substr(sel_b);
		std::get<3>(r_tf) = std::get<4>(r_tf) = sel_a;
		return true;
	};

	if (ctrl && code == Key::A) {
		std::get<4>(r_tf) = 0;
		std::get<3>(r_tf) = std::get<1>(r_tf).length();
		return true;
	}
	if (ctrl && (code == Key::C || code == Key::X)) {
		int sel_a = MIN(std::get<3>(r_tf), std::get<4>(r_tf));
		int sel_b = MAX(std::get<3>(r_tf), std::get<4>(r_tf));
		if (sel_a < sel_b && DisplayServer::is_initialized()) {
			DisplayServer::clipboard_set(std::get<1>(r_tf).substr(sel_a, sel_b - sel_a));
			if (code == Key::X) {
				erase_selection();
			}
			return true;
		}
		return false;
	}
	if (ctrl && code == Key::V && DisplayServer::is_initialized()) {
		String clip = DisplayServer::clipboard_get().replace("\r", "").replace("\n", "");
		if (p_disallow_char != 0) {
			clip = clip.replace(String::chr(p_disallow_char), "_");
		}
		bool changed = erase_selection();
		if (!clip.is_empty()) {
			std::get<1>(r_tf) = std::get<1>(r_tf).substr(0, std::get<3>(r_tf)) + clip +
								std::get<1>(r_tf).substr(std::get<3>(r_tf));
			std::get<3>(r_tf) += clip.length();
			std::get<4>(r_tf) = std::get<3>(r_tf);
			changed = true;
		}
		return changed;
	}
	if (code == Key::LEFT || code == Key::RIGHT || code == Key::HOME || code == Key::END) {
		int next = std::get<3>(r_tf);
		if (code == Key::LEFT) {
			next = (!shift && std::get<3>(r_tf) != std::get<4>(r_tf))
				? MIN(std::get<3>(r_tf), std::get<4>(r_tf))
				: (ctrl ? _uitf_prev_word_boundary(std::get<1>(r_tf), std::get<3>(r_tf))
						: MAX(0, std::get<3>(r_tf) - 1));
		} else if (code == Key::RIGHT) {
			next = (!shift && std::get<3>(r_tf) != std::get<4>(r_tf))
				? MAX(std::get<3>(r_tf), std::get<4>(r_tf))
				: (ctrl ? _uitf_next_word_boundary(std::get<1>(r_tf), std::get<3>(r_tf))
						: MIN(len, std::get<3>(r_tf) + 1));
		} else if (code == Key::HOME) {
			next = 0;
		} else if (code == Key::END) {
			next = len;
		}
		std::get<3>(r_tf) = next;
		if (!shift) {
			std::get<4>(r_tf) = std::get<3>(r_tf);
		}
		return true;
	}
	if (code == Key::BACKSPACE) {
		if (erase_selection()) {
			return true;
		}
		if (std::get<3>(r_tf) > 0) {
			int del_from = ctrl ? _uitf_prev_word_boundary(std::get<1>(r_tf), std::get<3>(r_tf))
								: (std::get<3>(r_tf) - 1);
			std::get<1>(r_tf) = std::get<1>(r_tf).substr(0, del_from) +
								std::get<1>(r_tf).substr(std::get<3>(r_tf));
			std::get<3>(r_tf) = std::get<4>(r_tf) = del_from;
			return true;
		}
		return false;
	}
	if (code == Key::KEY_DELETE) {
		if (erase_selection()) {
			return true;
		}
		if (std::get<3>(r_tf) < len) {
			int del_to = ctrl ? _uitf_next_word_boundary(std::get<1>(r_tf), std::get<3>(r_tf))
							  : (std::get<3>(r_tf) + 1);
			std::get<1>(r_tf) = std::get<1>(r_tf).substr(0, std::get<3>(r_tf)) +
								std::get<1>(r_tf).substr(del_to);
			std::get<4>(r_tf) = std::get<3>(r_tf);
			return true;
		}
		return false;
	}
	char32_t ch = p_key_event.key.unicode;
	if (ch >= 32 && ch != 127 && ch != p_disallow_char && !ctrl) {
		erase_selection();
		std::get<1>(r_tf) = std::get<1>(r_tf).substr(0, std::get<3>(r_tf)) + String::chr(ch) +
							std::get<1>(r_tf).substr(std::get<3>(r_tf));
		std::get<3>(r_tf) += 1;
		std::get<4>(r_tf) = std::get<3>(r_tf);
		return true;
	}
	return false;
}
#endif // TOOLS_ENABLED

// plist.cpp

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
