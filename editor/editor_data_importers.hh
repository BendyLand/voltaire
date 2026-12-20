/**************************************************************************/
/*  editor_data_importers.hh                                              */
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
#ifndef EDITOR_DATA_IMPORTERS_HH
#define EDITOR_DATA_IMPORTERS_HH

#include "scene/main/scene_tree.hh"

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


void editor_scan_for_uid();
#endif // !VOLTAIRE_GAME_MODULE

namespace EditorScale
{
	extern float _scale;
	void set_scale(float p_scale);
	float get_scale();
} // namespace EditorScale

#define EDSCALE (EditorScale::get_scale())
#endif



#endif // EDITOR_DATA_IMPORTERS_HH
