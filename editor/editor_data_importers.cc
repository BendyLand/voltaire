/**************************************************************************/
/*  editor_settings_importers.cc                                          */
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
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "core/typedefs.hh"
#include "core/version_generated.gen.h"
#include "core/os/memory.hh"
#include "core/os/mutex.hh"
#include "core/os/condition_variable.hh"
#include "core/os/os.hh"
#include "core/string/ustring.hh"
#include "core/math/vector2.hh"
#include "core/templates/rb_set.hh"
#include "core/io/file_access.hh"
#include "core/io/resource_io.hh"
#include "core/io/net_socket.hh"
#include "core/io/ip.hh"
#include "servers/display/display_server.hh"
#include "scene/main/scene_tree.hh"
#include "editor/editor_data_importers.hh"

// EditorSettings
// ---------------------------------------------------------------------------

#ifdef TOOLS_ENABLED
#define EditorString(m_name) SceneStrings::_get_data()->m_name
#include "main/splash.gen.h"

void EditorSettings::_set_initialized()
{
	if (_data_initialized) {
		initialized = true;
	}
}

static LocalVector<String> _get_skipped_locales()
{
	// Skip locales if Text server lack required features.
	LocalVector<String> locales_to_skip;
	if (!TS->has_feature(TextServer::FEATURE_BIDI_LAYOUT) ||
		!TS->has_feature(TextServer::FEATURE_SHAPING)) {
		locales_to_skip.push_back("ar"); // Arabic.
		locales_to_skip.push_back("fa"); // Persian.
		locales_to_skip.push_back("ur"); // Urdu.
	}
	if (!TS->has_feature(TextServer::FEATURE_BIDI_LAYOUT)) {
		locales_to_skip.push_back("he"); // Hebrew.
	}
	if (!TS->has_feature(TextServer::FEATURE_SHAPING)) {
		locales_to_skip.push_back("bn"); // Bengali.
		locales_to_skip.push_back("hi"); // Hindi.
		locales_to_skip.push_back("ml"); // Malayalam.
		locales_to_skip.push_back("si"); // Sinhala.
		locales_to_skip.push_back("ta"); // Tamil.
		locales_to_skip.push_back("te"); // Telugu.
	}
	return locales_to_skip;
}

String EditorSettings::_get_project_metadata_path()
{
	return EditorPaths::get_project_settings_dir().path_join(
		"project_metadata.cfg");
}

#ifndef DISABLE_DEPRECATED
void EditorSettings::_handle_setting_compatibility()
{
	// Remove deprecated settings.
	erase("interface/theme/preset");
	erase("network/connection/engine_version_update_mode");
	erase("run/output/always_open_output_on_play");
	erase("run/output/always_close_output_on_stop");
	erase("text_editor/theme/line_spacing"); // See GH-106137.
	erase("interface/editors/show_scene_tree_root_selection");
	erase("asset_library/available_urls"); // Workaround bugged settings treating the previous
										   // default as a modified value (see GH-118755).

	// Handle renamed settings.
	_rename_setting(
		"interface/editor/editor_language", "interface/editor/localization/editor_language");
	_rename_setting(
		"interface/editor/localize_settings", "interface/editor/localization/localize_settings");
	_rename_setting("interface/editor/dock_tab_style", "interface/editor/docks/dock_tab_style");
	_rename_setting(
		"interface/editor/bottom_dock_tab_style", "interface/editor/docks/bottom_dock_tab_style");
	_rename_setting("interface/editor/ui_layout_direction",
		"interface/editor/localization/ui_layout_direction");
	_rename_setting("interface/editor/display_scale", "interface/editor/appearance/display_scale");
	_rename_setting("interface/editor/custom_display_scale",
		"interface/editor/appearance/custom_display_scale");
	_rename_setting("interface/editor/editor_screen", "interface/editor/appearance/editor_screen");
	_rename_setting("interface/editor/tablet_driver", "interface/editor/input/tablet_driver");
	_rename_setting("interface/editor/project_manager_screen",
		"interface/editor/appearance/project_manager_screen");
	_rename_setting(
		"interface/editor/use_embedded_menu", "interface/editor/appearance/use_embedded_menu");
	_rename_setting("interface/editor/use_native_file_dialogs",
		"interface/editor/appearance/use_native_file_dialogs");
	_rename_setting(
		"interface/editor/expand_to_title", "interface/editor/appearance/expand_to_title");
	_rename_setting("interface/editor/main_font_size", "interface/editor/fonts/main_font_size");
	_rename_setting("interface/editor/code_font_size", "interface/editor/fonts/code_font_size");
	_rename_setting("interface/editor/main_font_custom_opentype_features",
		"interface/editor/fonts/main_font_custom_opentype_features");
	_rename_setting("interface/editor/code_font_contextual_ligatures",
		"interface/editor/fonts/code_font_contextual_ligatures");
	_rename_setting("interface/editor/code_font_custom_opentype_features",
		"interface/editor/fonts/code_font_custom_opentype_features");
	_rename_setting("interface/editor/code_font_custom_variations",
		"interface/editor/fonts/code_font_custom_variations");
	_rename_setting(
		"interface/editor/font_antialiasing", "interface/editor/fonts/font_antialiasing");
	_rename_setting("interface/editor/font_hinting", "interface/editor/fonts/font_hinting");
	_rename_setting("interface/editor/font_subpixel_positioning",
		"interface/editor/fonts/font_subpixel_positioning");
	_rename_setting("interface/editor/font_disable_embedded_bitmaps",
		"interface/editor/fonts/font_disable_embedded_bitmaps");
	_rename_setting("interface/editor/font_allow_msdf", "interface/editor/fonts/font_allow_msdf");
	_rename_setting("interface/editor/main_font", "interface/editor/fonts/main_font");
	_rename_setting("interface/editor/main_font_bold", "interface/editor/fonts/main_font_bold");
	_rename_setting("interface/editor/code_font", "interface/editor/fonts/code_font");
	_rename_setting("interface/editor/dragging_hover_wait_seconds",
		"interface/editor/timers/dragging_hover_wait_seconds");
	_rename_setting("interface/editor/separate_distraction_mode",
		"interface/editor/behavior/separate_distraction_mode");
	_rename_setting("interface/editor/automatically_open_screenshots",
		"interface/editor/behavior/automatically_open_screenshots");
	_rename_setting(
		"interface/editor/single_window_mode", "interface/editor/display/single_window_mode");
	_rename_setting("interface/editor/mouse_extra_buttons_navigate_history",
		"interface/editor/input/mouse_extra_buttons_navigate_history");
	_rename_setting("interface/editor/save_each_scene_on_quit",
		"interface/editor/behavior/save_each_scene_on_quit");
	_rename_setting(
		"interface/editor/save_on_focus_loss", "interface/editor/behavior/save_on_focus_loss");
	_rename_setting("interface/editor/accept_dialog_cancel_ok_buttons",
		"interface/editor/appearance/accept_dialog_cancel_ok_buttons");
	_rename_setting("interface/editor/show_internal_errors_in_toast_notifications",
		"interface/editor/behavior/show_internal_errors_in_toast_notifications");
	_rename_setting(
		"interface/editor/show_update_spinner", "interface/editor/appearance/show_update_spinner");
	_rename_setting("interface/editor/keep_screen_on", "interface/editor/display/keep_screen_on");
	_rename_setting("interface/editor/low_processor_mode_sleep_usec",
		"interface/editor/timers/low_processor_mode_sleep_usec");
	_rename_setting("interface/editor/unfocused_low_processor_mode_sleep_usec",
		"interface/editor/timers/unfocused_low_processor_mode_sleep_usec");
	_rename_setting("interface/editor/import_resources_when_unfocused",
		"interface/editor/behavior/import_resources_when_unfocused");
	_rename_setting("interface/editor/vsync_mode", "interface/editor/display/vsync_mode");
	_rename_setting(
		"interface/editor/update_continuously", "interface/editor/display/update_continuously");
	_rename_setting(
		"interface/editor/collapse_main_menu", "interface/editor/appearance/collapse_main_menu");
	_rename_setting("asset_library/use_threads", "asset_store/use_threads");
	_rename_setting("interface/editors/derive_script_globals_by_name",
		"docks/scene_tree/derive_script_globals_by_name");

	// Handle renamed shortcuts.
	_rename_shortcut("editor/editor_assetlib", "editor/editor_asset_store");
}

void EditorSettings::_rename_shortcut(const String& p_old_path, const String& p_new_path)
{
	if (!_data_initialized || !shortcuts.has(p_old_path)) {
		return;
	}
	if (!shortcuts.has(p_new_path)) {
		shortcuts[p_new_path] = shortcuts[p_old_path];
	}
	shortcuts.erase(p_old_path);
}
#endif

// PUBLIC METHODS

void EditorSettings::initialize()
{
	if (!_data_initialized) {
		_data_initialized = true;
		project_metadata_dirty = false;
		last_order = 0;
		save_changed_setting = true;
		optimize_save = true;
		project_metadata.instantiate();
		initialized = true;
	}
}

void EditorSettings::finalize()
{
	if (!_data_initialized) {
		return;
	}
	save();
	changed_settings = HashSet<String>();
	auto_language = String();
	project_metadata.unref();
	clipboard.unref();
	shortcuts = HashMap<String, Ref<Shortcut>>();
	builtin_action_overrides = HashMap<String, List<InputEvent>>();
	favorites = Vector<String>();
	favorite_properties = HashMap<String, PackedStringArray>();
	recent_dirs = Vector<String>();
#ifndef DISABLE_DEPRECATED
	compat_map = HashMap<String, String>();
#endif
	initialized = false;
	_data_initialized = false;
}

String EditorSettings::get_existing_settings_path()
{
	const String config_dir = EditorPaths::get_config_dir();
	int minor = VLTR_VERSION_MINOR;
	String filename;

	do {
		if (VLTR_VERSION_MAJOR == 4 && minor < 3) {
			// Minor version is used since 4.3, so special case to load older settings.
			filename = vformat("editor_settings-%d.tres", VLTR_VERSION_MAJOR);
			minor = -1;
		}
		else {
			filename = vformat("editor_settings-%d.%d.tres", VLTR_VERSION_MAJOR, minor);
			minor--;
		}
	} while (minor >= 0 && !FileAccess::exists(config_dir.path_join(filename)));
	return config_dir.path_join(filename);
}

String EditorSettings::get_newest_settings_path()
{
	const String config_file_name =
		vformat("editor_settings-%d.%d.tres", VLTR_VERSION_MAJOR, VLTR_VERSION_MINOR);
	return EditorPaths::get_config_dir().path_join(config_file_name);
}

void EditorSettings::init_shortcuts()
{
	ED_SHORTCUT("editor/open_search", TTRC("Focus Search/Filter Bar"),
		KeyModifierMask::CMD_OR_CTRL | Key::F);
}

void EditorSettings::save()
{
	if (!_data_initialized) {
		return;
	}

	changed_settings.clear();
	print_verbose("EditorSettings: Save OK!");
}

PackedStringArray EditorSettings::get_changed_settings()
{
	PackedStringArray arr;
	if (!_data_initialized) {
		return arr;
	}
	for (const String& setting : changed_settings) {
		arr.push_back(setting);
	}

	return arr;
}

bool EditorSettings::check_changed_settings_in_group(const String& p_setting_prefix)
{
	if (!_data_initialized) {
		return false;
	}
	for (const String& setting : changed_settings) {
		if (setting.begins_with(p_setting_prefix)) {
			return true;
		}
	}

	return false;
}

void EditorSettings::mark_setting_changed(const String& p_setting)
{
	if (!_data_initialized) {
		return;
	}
	changed_settings.insert(p_setting);
}

void EditorSettings::set_optimize_save(bool p_optimize)
{
	if (_data_initialized) {
		optimize_save = p_optimize;
	}
}

// Properties

// Metadata

void EditorSettings::save_project_metadata()
{
	if (!_data_initialized || !project_metadata_dirty) {
		return;
	}
	const String path = _get_project_metadata_path();
	Error err = project_metadata->save(path);
	ERR_FAIL_COND_MSG(err != OK, "Cannot save project metadata to file '" + path + "'.");
	project_metadata_dirty = false;
}

void EditorSettings::set_favorites_bind(const Vector<String>& p_favorites)
{
	if (!_data_initialized) {
		return;
	}
	favorites = p_favorites;
	String favorites_file;
	if (Engine::is_project_manager_hint()) {
		favorites_file = EditorPaths::get_config_dir().path_join("favorite_dirs");
	}
	else {
		favorites_file =
			EditorPaths::get_project_settings_dir().path_join("favorites");
	}
	Ref<FileAccess> f = FileAccess::open(favorites_file, FileAccess::WRITE);
	if (f.is_valid()) {
		for (int i = 0; i < favorites.size(); i++) {
			f->store_line(favorites[i]);
		}
	}
}

Vector<String> EditorSettings::get_favorites()
{
	return _data_initialized ? favorites : Vector<String>();
}

Vector<String> EditorSettings::get_favorite_folders()
{
	Vector<String> folder_favorites;
	if (!_data_initialized) {
		return folder_favorites;
	}
	folder_favorites.resize(favorites.size());
	String* folder_write = folder_favorites.ptrw();

	int i = 0;
	for (const String& fav : favorites) {
		if (fav.ends_with("/")) {
			folder_write[i] = fav;
			i++;
		}
	}
	folder_favorites.resize(i);
	return folder_favorites;
}

HashMap<String, PackedStringArray> EditorSettings::get_favorite_properties()
{
	return _data_initialized ? HashMap<String, PackedStringArray>(favorite_properties)
				: HashMap<String, PackedStringArray>();
}

void EditorSettings::set_recent_dirs(const Vector<String>& p_recent_dirs, bool p_update_file_dialog)
{
	if (p_update_file_dialog) {
		FileDialog::set_recent_list(p_recent_dirs);
	}
	set_recent_dirs_bind(p_recent_dirs);
}

void EditorSettings::set_recent_dirs_bind(const Vector<String>& p_recent_dirs)
{
	if (!_data_initialized) {
		return;
	}
	recent_dirs = p_recent_dirs;
	String recent_dirs_file;
	if (Engine::is_project_manager_hint()) {
		recent_dirs_file = EditorPaths::get_config_dir().path_join("recent_dirs");
	}
	else {
		recent_dirs_file =
			EditorPaths::get_project_settings_dir().path_join("recent_dirs");
	}
	Ref<FileAccess> f = FileAccess::open(recent_dirs_file, FileAccess::WRITE);
	if (f.is_valid()) {
		for (int i = 0; i < recent_dirs.size(); i++) {
			f->store_line(recent_dirs[i]);
		}
	}
}

Vector<String> EditorSettings::get_recent_dirs()
{
	return _data_initialized ? recent_dirs : Vector<String>();
}

HashMap<String, Color> EditorSettings::get_godot2_text_editor_theme()
{
	// Godot 2 is only a dark theme; it doesn't have a light theme counterpart.
	HashMap<String, Color> colors;
	colors["text_editor/theme/highlighting/symbol_color"] = Color(0.73, 0.87, 1.0);
	colors["text_editor/theme/highlighting/keyword_color"] = Color(1.0, 1.0, 0.7);
	colors["text_editor/theme/highlighting/control_flow_keyword_color"] = Color(1.0, 0.85, 0.7);
	colors["text_editor/theme/highlighting/base_type_color"] = Color(0.64, 1.0, 0.83);
	colors["text_editor/theme/highlighting/engine_type_color"] = Color(0.51, 0.83, 1.0);
	colors["text_editor/theme/highlighting/user_type_color"] = Color(0.42, 0.67, 0.93);
	colors["text_editor/theme/highlighting/comment_color"] = Color(0.4, 0.4, 0.4);
	colors["text_editor/theme/highlighting/doc_comment_color"] = Color(0.5, 0.6, 0.7);
	colors["text_editor/theme/highlighting/string_color"] = Color(0.94, 0.43, 0.75);
	colors["text_editor/theme/highlighting/string_placeholder_color"] = Color(1, 0.75, 0.4);
	colors["text_editor/theme/highlighting/background_color"] = Color(0.13, 0.12, 0.15);
	colors["text_editor/theme/highlighting/completion_background_color"] = Color(0.17, 0.16, 0.2);
	colors["text_editor/theme/highlighting/completion_selected_color"] = Color(0.26, 0.26, 0.27);
	colors["text_editor/theme/highlighting/completion_existing_color"] =
		Color(0.87, 0.87, 0.87, 0.13);
	colors["text_editor/theme/highlighting/completion_scroll_color"] = Color(1, 1, 1, 0.29);
	colors["text_editor/theme/highlighting/completion_scroll_hovered_color"] = Color(1, 1, 1, 0.4);
	colors["text_editor/theme/highlighting/completion_font_color"] = Color(0.67, 0.67, 0.67);
	colors["text_editor/theme/highlighting/text_color"] = Color(0.67, 0.67, 0.67);
	colors["text_editor/theme/highlighting/line_number_color"] = Color(0.67, 0.67, 0.67, 0.4);
	colors["text_editor/theme/highlighting/safe_line_number_color"] = Color(0.67, 0.78, 0.67, 0.6);
	colors["text_editor/theme/highlighting/caret_color"] = Color(0.67, 0.67, 0.67);
	colors["text_editor/theme/highlighting/caret_background_color"] = Color(0, 0, 0);
	colors["text_editor/theme/highlighting/text_selected_color"] = Color(0, 0, 0, 0);
	colors["text_editor/theme/highlighting/selection_color"] = Color(0.41, 0.61, 0.91, 0.35);
	colors["text_editor/theme/highlighting/brace_mismatch_color"] = Color(1, 0.2, 0.2);
	colors["text_editor/theme/highlighting/current_line_color"] = Color(0.3, 0.5, 0.8, 0.15);
	colors["text_editor/theme/highlighting/line_length_guideline_color"] =
		Color(0.3, 0.5, 0.8, 0.1);
	colors["text_editor/theme/highlighting/word_highlighted_color"] = Color(0.8, 0.9, 0.9, 0.15);
	colors["text_editor/theme/highlighting/number_color"] = Color(0.92, 0.58, 0.2);
	colors["text_editor/theme/highlighting/function_color"] = Color(0.4, 0.64, 0.81);
	colors["text_editor/theme/highlighting/member_variable_color"] = Color(0.9, 0.31, 0.35);
	colors["text_editor/theme/highlighting/mark_color"] = Color(1.0, 0.4, 0.4, 0.4);
	colors["text_editor/theme/highlighting/warning_color"] = Color(1.0, 0.8, 0.4, 0.1);
	colors["text_editor/theme/highlighting/bookmark_color"] = Color(0.08, 0.49, 0.98);
	colors["text_editor/theme/highlighting/breakpoint_color"] = Color(0.9, 0.29, 0.3);
	colors["text_editor/theme/highlighting/executing_line_color"] = Color(0.98, 0.89, 0.27);
	colors["text_editor/theme/highlighting/code_folding_color"] = Color(0.8, 0.8, 0.8, 0.8);
	colors["text_editor/theme/highlighting/folded_code_region_color"] =
		Color(0.68, 0.46, 0.77, 0.2);
	colors["text_editor/theme/highlighting/search_result_color"] = Color(0.05, 0.25, 0.05, 1);
	colors["text_editor/theme/highlighting/search_result_border_color"] =
		Color(0.41, 0.61, 0.91, 0.38);
	colors["text_editor/theme/highlighting/gdscript/function_definition_color"] =
		Color(0.4, 0.9, 1.0);

	colors["text_editor/theme/highlighting/gdscript/global_function_color"] =
		Color(0.64, 0.64, 0.96);
	colors["text_editor/theme/highlighting/gdscript/node_path_color"] = Color(0.72, 0.77, 0.49);
	colors["text_editor/theme/highlighting/gdscript/node_reference_color"] =
		Color(0.39, 0.76, 0.35);
	colors["text_editor/theme/highlighting/gdscript/annotation_color"] = Color(1.0, 0.7, 0.45);
	colors["text_editor/theme/highlighting/gdscript/string_name_color"] = Color(1.0, 0.76, 0.65);
	colors["text_editor/theme/highlighting/comment_markers/critical_color"] =
		Color(0.77, 0.35, 0.35);
	colors["text_editor/theme/highlighting/comment_markers/warning_color"] =
		Color(0.72, 0.61, 0.48);
	colors["text_editor/theme/highlighting/comment_markers/notice_color"] = Color(0.56, 0.67, 0.51);
	return colors;
}

bool EditorSettings::is_default_text_editor_theme(const String& p_theme_name)
{
	return p_theme_name == "default" || p_theme_name == "godot 2" || p_theme_name == "custom";
}

Vector<String> EditorSettings::get_script_templates(
	const String& p_extension, const String& p_custom_path)
{
	Vector<String> templates;
	String template_dir = EditorPaths::get_script_templates_dir();
	if (!p_custom_path.is_empty()) {
		template_dir = p_custom_path;
	}
	Ref<DirAccess> d = DirAccess::open(template_dir);
	if (d.is_valid()) {
		d->list_dir_begin();
		String file = d->get_next();
		while (!file.is_empty()) {
			if (file.get_extension() == p_extension) {
				templates.push_back(file.get_basename());
			}
			file = d->get_next();
		}
		d->list_dir_end();
	}
	return templates;
}

String EditorSettings::get_editor_layouts_config()
{
	return EditorPaths::get_config_dir().path_join("editor_layouts.cfg");
}

float EditorSettings::get_auto_display_scale()
{
#ifdef LINUXBSD_ENABLED
	if (DisplayServer::get_name() == "Wayland") {
		float main_window_scale = DisplayServer::screen_get_scale(
			DisplayServerEnums::SCREEN_OF_MAIN_WINDOW);

		if (DisplayServer::get_screen_count() == 1 ||
			Math::fract(main_window_scale) != 0) {
			// If we have a single screen or the screen of the window is fractional, all
			// bets are off. At this point, let's just return the current's window scale,
			// which is special-cased to the scale of `DisplayServerEnums::SCREEN_OF_MAIN_WINDOW`.
			return main_window_scale;
		}

		// If the above branch didn't fire, fractional scaling isn't going to work
		// properly anyways (we're need the ability to change the UI scale at runtime).
		// At this point it's more convenient to "supersample" like we do with other
		// platforms, hoping that the user is only using integer-scaled screens.
		return DisplayServer::screen_get_max_scale();
	}
#endif

#if defined(MACOS_ENABLED) || defined(ANDROID_ENABLED)
	return DisplayServer::screen_get_max_scale();
#else
	const int screen = DisplayServer::window_get_current_screen();

	if (DisplayServer::screen_get_size(screen) == Vector2i()) {
		// Invalid screen size, skip.
		return 1.0;
	}

#if defined(WINDOWS_ENABLED)
	return DisplayServer::screen_get_dpi(screen) / 96.0;
#else
	// Use the smallest dimension to use a correct display scale on portrait displays.
	const int smallest_dimension = MIN(DisplayServer::screen_get_size(screen).x,
		DisplayServer::screen_get_size(screen).y);
	if (DisplayServer::screen_get_dpi(screen) >= 192 &&
		smallest_dimension >= 1400) {
		// hiDPI display.
		return 2.0;
	}
	else if (smallest_dimension >= 1700) {
		// Likely a hiDPI display, but we aren't certain due to the returned DPI.
		// Use an intermediate scale to handle this situation.
		return 1.5;
	}
	else if (smallest_dimension <= 800) {
		// Small loDPI display. Use a smaller display scale so that editor elements fit more easily.
		// Icons won't look great, but this is better than having editor elements overflow from its
		// window.
		return 0.75;
	}
	return 1.0;
#endif // defined(WINDOWS_ENABLED)

#endif // defined(MACOS_ENABLED) || defined(ANDROID_ENABLED)
}

// Shortcuts

void EditorSettings::_add_shortcut_default(const String& p_path, const Ref<Shortcut>& p_shortcut)
{
	if (_data_initialized) {
		shortcuts[p_path] = p_shortcut;
	}
}

void EditorSettings::remove_shortcut(const String& p_path)
{
	if (_data_initialized) {
		shortcuts.erase(p_path);
	}
}

bool EditorSettings::is_shortcut(const String& p_path, const InputEvent& p_event)
{
	if (!_data_initialized) {
		return false;
	}
	HashMap<String, Ref<Shortcut>>::ConstIterator E = shortcuts.find(p_path);
	ERR_FAIL_COND_V_MSG(!E, false, "Unknown Shortcut: " + p_path + ".");

	return E->value->matches_event(p_event);
}

bool EditorSettings::has_shortcut(const String& p_path)
{
	return get_shortcut(p_path).is_valid();
}

Ref<Shortcut> EditorSettings::get_shortcut(const String& p_path)
{
	if (!_data_initialized) {
		return Ref<Shortcut>();
	}
	HashMap<String, Ref<Shortcut>>::ConstIterator SC = shortcuts.find(p_path);
	if (SC) {
		return SC->value;
	}

	// If no shortcut with the provided name is found in the list, check the built-in shortcuts.
	// Use the first item in the action list for the shortcut event, since a shortcut can only have
	// 1 linked event.

	Ref<Shortcut> sc;
	HashMap<String, List<InputEvent>>::ConstIterator builtin_override =
		builtin_action_overrides.find(p_path);
	if (builtin_override) {
		sc.instantiate();
		sc->set_events_list(&builtin_override->value);
		sc->set_name(InputMap::get_builtin_display_name(p_path));
	}

	// If there was no override, check the default builtins to see if it has an InputEvent for the
	// provided name.
	if (sc.is_null()) {
		HashMap<String, List<InputEvent>>::ConstIterator builtin_default =
			InputMap::get_builtins_with_feature_overrides_applied().find(p_path);
		if (builtin_default) {
			sc.instantiate();
			sc->set_events_list(&builtin_default->value);
			sc->set_name(InputMap::get_builtin_display_name(p_path));
		}
	}

	if (sc.is_valid()) {
		// Add the shortcut to the list.
		shortcuts[p_path] = sc;
		return sc;
	}

	return Ref<Shortcut>();
}

Vector<String> EditorSettings::_get_shortcut_list()
{
	List<String> shortcut_list;
	get_shortcut_list(&shortcut_list);
	Vector<String> ret;
	for (const String& shortcut : shortcut_list) {
		ret.push_back(shortcut);
	}
	return ret;
}

void EditorSettings::get_shortcut_list(List<String>* r_shortcuts)
{
	if (!_data_initialized) {
		return;
	}
	for (const KeyValue<String, Ref<Shortcut>>& E : shortcuts) {
		r_shortcuts->push_back(E.key);
	}
}

Ref<Shortcut> ED_GET_SHORTCUT(const String& p_path)
{
	ERR_FAIL_COND_V_MSG(
		!EditorSettings::is_initialized(), nullptr, "EditorSettings not instantiated yet.");

	Ref<Shortcut> sc = EditorSettings::get_shortcut(p_path);

	ERR_FAIL_COND_V_MSG(sc.is_null(), sc, "Used ED_GET_SHORTCUT with invalid shortcut: " + p_path);

	return sc;
}

void ED_SHORTCUT_OVERRIDE(
	const String& p_path, const String& p_feature, Key p_keycode, bool p_physical)
{
	if (!EditorSettings::is_initialized()) {
		return;
	}

	Ref<Shortcut> sc = EditorSettings::get_shortcut(p_path);
	ERR_FAIL_COND_MSG(sc.is_null(), "Used ED_SHORTCUT_OVERRIDE with invalid shortcut: " + p_path);

	PackedInt32Array arr;
	arr.push_back((int32_t)p_keycode);

	ED_SHORTCUT_OVERRIDE_ARRAY(p_path, p_feature, arr, p_physical);
}

Ref<Shortcut> ED_SHORTCUT(
	const String& p_path, const String& p_name, Key p_keycode, bool p_physical)
{
	PackedInt32Array arr;
	arr.push_back((int32_t)p_keycode);
	return ED_SHORTCUT_ARRAY(p_path, p_name, arr, p_physical);
}

#ifndef DISABLE_DEPRECATED
void EditorSettings::_rename_setting(const String& p_old_name, const String& p_new_name) {}
#endif

void EditorSettings::erase(const String& p_setting) {}

bool EditorSettings::has_setting(const String& p_setting) { return false; }

String EditorSettings::get_language() { return String(); }

void EditorSettings::set_favorites(const Vector<String>& p_favorites, bool p_update_file_dialog) {}

void EditorSettings::set_favorite_properties(
	const HashMap<String, PackedStringArray>& p_favorite_properties)
{
}

void EditorSettings::notify_changes() {}

void ED_SHORTCUT_OVERRIDE_ARRAY(const String& p_path, const String& p_feature,
	const PackedInt32Array& p_keycodes, bool p_physical)
{
}

Ref<Shortcut> ED_SHORTCUT_ARRAY(
	const String& p_path, const String& p_name, const PackedInt32Array& p_keycodes, bool p_physical)
{
	Ref<Shortcut> s = memnew(Shortcut);
	return s;
}

// ---------------------------------------------------------------------------
// EditorScale & Resource UID Startup Scan
// ---------------------------------------------------------------------------

float EditorScale::_scale = 1.0f;

void EditorScale::set_scale(float p_scale) {
	_scale = p_scale;
}

float EditorScale::get_scale() {
	return _scale;
}

static bool _editor_should_skip_uid_dir(const String& p_path)
{
	const String project_data_path = ProjectSettings::get_project_data_path();
	if (p_path == project_data_path || p_path.begins_with(project_data_path + "/")) {
		return true;
	}
	if (FileAccess::exists(p_path.path_join("project.vltr"))) {
		WARN_PRINT_ONCE(
			vformat("Detected another project.vltr at %s. The folder will be ignored.", p_path));
		return true;
	}
	return FileAccess::exists(p_path.path_join(".gdignore"));
}

static void _editor_scan_uid_dir(const String& p_dir_path, const HashSet<String>& p_import_exts)
{
	Ref<DirAccess> da = DirAccess::open(p_dir_path);
	if (da.is_null()) {
		return;
	}

	List<String> subdirs;
	List<String> files;
	da->list_dir_begin();
	for (String entry = da->get_next(); !entry.is_empty(); entry = da->get_next()) {
		if (da->current_is_hidden()) {
			continue;
		}
		if (da->current_is_dir()) {
			if (!entry.begins_with(".")) {
				const String sub_path = p_dir_path.path_join(entry);
				if (!_editor_should_skip_uid_dir(sub_path)) {
					subdirs.push_back(sub_path);
				}
			}
		} else {
			files.push_back(entry);
		}
	}
	da->list_dir_end();

	for (const String& sub_path : subdirs) {
		_editor_scan_uid_dir(sub_path, p_import_exts);
	}

	for (const String& file : files) {
		const String ext = file.get_extension().to_lower();
		if (ext == "uid" || ext == "import") {
			continue;
		}
		const String path = p_dir_path.path_join(file);
		ResourceUID::ID uid = ResourceUID::INVALID_ID;
		if (p_import_exts.has(ext)) {
			if (FileAccess::exists(path + ".import")) {
				uid = ResourceFormatImporter::get_resource_uid(path);
			}
		} else {
			uid = ResourceLoader::get_resource_uid(path);
		}
		if (uid != ResourceUID::INVALID_ID && !ResourceUID::has_id(uid)) {
			ResourceUID::add_id(uid, path);
		}
	}
}

void editor_scan_for_uid()
{
	List<String> extensions_list;
	HashSet<String> import_extensions;
	ResourceFormatImporter::get_recognized_extensions(&extensions_list);
	for (const String& ext : extensions_list) {
		import_extensions.insert(ext);
	}
	_editor_scan_uid_dir("res://", import_extensions);
	ResourceUID::scan_for_uid_on_startup = nullptr;
}
#endif // TOOLS_ENABLED

// ---------------------------------------------------------------------------
// Editor Exporter Stubs & Generated Registries
// ---------------------------------------------------------------------------

#ifdef TOOLS_ENABLED
inline void register_android_exporter() {}
inline void register_ios_exporter() {}
inline void register_linuxbsd_exporter() {}
inline void register_macos_exporter() {}
inline void register_visionos_exporter() {}
inline void register_web_exporter() {}
inline void register_windows_exporter() {}
inline void register_android_exporter_types() {}
inline void register_ios_exporter_types() {}
inline void register_linuxbsd_exporter_types() {}
inline void register_macos_exporter_types() {}
inline void register_visionos_exporter_types() {}
inline void register_web_exporter_types() {}
inline void register_windows_exporter_types() {}
#define DEFINE_EDITOR_EXPORTERS_AND_TRANSLATIONS
#include "main/splash.gen.h"
#endif

// ---------------------------------------------------------------------------
// Lightmapper (RenderingDevice GPU Lightmapper)
// ---------------------------------------------------------------------------

#if defined(MODULE_LIGHTMAPPER_RD_ENABLED)
class RenderingDevice;
class RDShaderFile;

struct Lightmapper::RDState
{

	/* Single mesh instance and its packed atlas slice/offset in Lightmapper::RDState. */
	struct MeshInstance
	{
		MeshData data;
		int slice = 0;
		Vector2i offset;
	};

	struct Light
	{
		float position[3] = {};
		uint32_t type = LIGHT_TYPE_DIRECTIONAL;
		float direction[3] = {};
		float energy = 0.0;
		float color[3] = {};
		float size = 0.0;
		float range = 0.0;
		float attenuation = 0.0;
		float cos_spot_angle = 0.0;
		float inv_spot_attenuation = 0.0;
		float indirect_energy = 0.0;
		float shadow_blur = 0.0;
		uint32_t static_bake = 0;
		uint32_t pad = 0;
		float area_width[4] = {};
		float area_height[4] = {};
		float area_texture_rect[4] = {};

		bool operator<(const Light& p_light) const { return type < p_light.type; }
	};

	struct Vertex
	{
		float position[3] = {};
		float normal_z = 0.0;
		float uv[2] = {};
		float normal_xy[2] = {};

		bool operator==(const Vertex& p_vtx) const
		{
			return (position[0] == p_vtx.position[0]) && (position[1] == p_vtx.position[1]) &&
				   (position[2] == p_vtx.position[2]) && (uv[0] == p_vtx.uv[0]) &&
				   (uv[1] == p_vtx.uv[1]) && (normal_xy[0] == p_vtx.normal_xy[0]) &&
				   (normal_xy[1] == p_vtx.normal_xy[1]) && (normal_z == p_vtx.normal_z);
		}

		_FORCE_INLINE_ uint32_t hash() const
		{
			uint32_t h = hash_murmur3_one_float(position[0]);
			h = hash_murmur3_one_float(position[1], h);
			h = hash_murmur3_one_float(position[2], h);
			h = hash_murmur3_one_float(uv[0], h);
			h = hash_murmur3_one_float(uv[1], h);
			h = hash_murmur3_one_float(normal_xy[0], h);
			h = hash_murmur3_one_float(normal_xy[1], h);
			h = hash_murmur3_one_float(normal_z, h);
			return hash_fmix32(h);
		}
	};

	struct Edge
	{
		Vector3 a;
		Vector3 b;
		Vector3 na;
		Vector3 nb;

		bool operator==(const Edge& p_seam) const
		{
			return a == p_seam.a && b == p_seam.b && na == p_seam.na && nb == p_seam.nb;
		}

		Edge() {}

		Edge(const Vector3& p_a, const Vector3& p_b, const Vector3& p_na, const Vector3& p_nb)
		{
			a = p_a;
			b = p_b;
			na = p_na;
			nb = p_nb;
		}

		_FORCE_INLINE_ uint32_t hash() const
		{
			uint32_t h = hash_murmur3_one_float(a.x);
			h = hash_murmur3_one_float(a.y, h);
			h = hash_murmur3_one_float(a.z, h);
			h = hash_murmur3_one_float(b.x, h);
			h = hash_murmur3_one_float(b.y, h);
			h = hash_murmur3_one_float(b.z, h);
			return h;
		}
	};

	using Probe = FixedArray<float, 4>;

	Vector<Probe> probe_positions;


	/* Edge UV2 endpoints and seam-blending state during Lightmapper acceleration build. */
	struct EdgeUV2
	{
		Vector2 a;
		Vector2 b;
		Vector2i indices;
		bool seam_found = false;
	};

	using Seam = Pair<Pair<Vector2i, Vector2i>, uint32_t>;


	struct Triangle
	{
		uint32_t indices[3] = {};
		uint32_t slice = 0;
		float min_bounds[3] = {};
		uint32_t cull_mode = 0;
		float max_bounds[3] = {};
		float pad1 = 0.0;

		bool operator<(const Triangle& p_triangle) const { return slice < p_triangle.slice; }
	};

	struct ClusterAABB
	{
		float min_bounds[3];
		float pad0 = 0.0f;
		float max_bounds[3];
		float pad1 = 0.0f;
	};

	Vector<MeshInstance> mesh_instances;

	Vector<Light> lights;

	int area_light_atlas_mipmap_count = 0;
	Vector2i area_light_atlas_size;
	PackedByteArray area_light_atlas_data;

	using TriangleSort = Pair<Pair<uint32_t, uint32_t>, AABB>;

	void _plot_triangle_into_triangle_index_list(int p_size, const Vector3i& p_ofs,
		const AABB& p_bounds, const Vector3 p_points[3], uint32_t p_triangle_index,
		LocalVector<TriangleSort>& triangles, uint32_t p_grid_size);
	void _sort_triangle_clusters(uint32_t p_cluster_size, uint32_t p_cluster_index,
		uint32_t p_index_start, uint32_t p_count, LocalVector<TriangleSort>& p_triangle_sort,
		LocalVector<ClusterAABB>& p_cluster_aabb);



	struct PushConstant
	{
		uint32_t atlas_slice = 0;
		uint32_t ray_count = 0;
		uint32_t ray_from = 0;
		uint32_t ray_to = 0;
		uint32_t region_ofs[2] = {};
		uint32_t probe_count = 0;
		uint32_t denoiser_range = 0;
	};

	Vector<Ref<Image>> lightmap_textures;
	Vector<Ref<Image>> shadowmask_textures;
	Vector<Color> probe_values;



	BakeError _blit_meshes_into_atlas(int p_max_texture_size, int p_denoiser_range,
		Vector<Ref<Image>>& albedo_images, Vector<Ref<Image>>& emission_images, AABB& bounds,
		Size2i& atlas_size, int& atlas_slices, float p_supersampling_factor,
		BakeStepFunc p_step_function, void* p_bake_userdata);
	void _create_acceleration_structures(RenderingDevice* rd, Size2i atlas_size, int atlas_slices,
		AABB& bounds, int grid_size, uint32_t p_cluster_size, Vector<Probe>& probe_positions,
		GenerateProbes p_generate_probes, Vector<int>& slice_triangle_count,
		Vector<int>& slice_seam_count, RID& vertex_buffer, RID& triangle_buffer, RID& lights_buffer,
		RID& r_triangle_indices_buffer, RID& r_cluster_indices_buffer, RID& r_cluster_aabbs_buffer,
		RID& probe_positions_buffer, RID& grid_texture, RID& seams_buffer,
		BakeStepFunc p_step_function, void* p_bake_userdata);
	void _raster_geometry(RenderingDevice* rd, Size2i atlas_size, int atlas_slices, int grid_size,
		AABB bounds, float p_bias, Vector<int> slice_triangle_count, RID position_tex,
		RID unocclude_tex, RID normal_tex, RID raster_depth_buffer, RID rasterize_shader,
		RID raster_base_uniform);

	BakeError _dilate(RenderingDevice* rd, Ref<RDShaderFile>& compute_shader,
		RID& compute_base_uniform_set, PushConstant& push_constant, RID& source_light_tex,
		RID& dest_light_tex, const Size2i& atlas_size, int atlas_slices);
	BakeError _denoise(RenderingDevice* p_rd, Ref<RDShaderFile>& p_compute_shader,
		const RID& p_compute_base_uniform_set, PushConstant& p_push_constant,
		RID p_source_light_tex, RID p_source_normal_tex, RID p_dest_light_tex, RID p_unocclude_tex,
		float p_denoiser_strength, int p_denoiser_range, const Size2i& p_atlas_size,
		int p_atlas_slices, bool p_bake_sh, BakeStepFunc p_step_function, void* p_bake_userdata);
	BakeError _pack_l1(RenderingDevice* rd, Ref<RDShaderFile>& compute_shader,
		RID& compute_base_uniform_set, PushConstant& push_constant, RID& source_light_tex,
		RID& dest_light_tex, const Size2i& atlas_size, int atlas_slices);

	Error _store_pfm(RenderingDevice* p_rd, RID p_atlas_tex, int p_index,
		const Size2i& p_atlas_size, const String& p_name, bool p_shadowmask);
	Ref<Image> _read_pfm(const String& p_name, bool p_shadowmask);
	BakeError _denoise_oidn(RenderingDevice* p_rd, RID p_source_light_tex, RID p_source_normal_tex,
		RID p_dest_light_tex, const Size2i& p_atlas_size, int p_atlas_slices, bool p_bake_sh,
		bool p_shadowmask, const String& p_exe);
};

#define DEFINE_RD_SHADERS_GEN
#include "servers/rendering/rendering_assets.gen.h"

Ref<Lightmapper> Lightmapper::create()
{
	return Ref<Lightmapper>(memnew(Lightmapper));
}

Lightmapper::Lightmapper()
{
	rd_state = memnew(RDState);
}

Lightmapper::~Lightmapper()
{
	memdelete(rd_state);
	rd_state = nullptr;
}

void Lightmapper::add_mesh(const MeshData& p_mesh)
{
	ERR_FAIL_COND(p_mesh.albedo_on_uv2.is_null() || p_mesh.albedo_on_uv2->is_empty());
	ERR_FAIL_COND(p_mesh.emission_on_uv2.is_null() || p_mesh.emission_on_uv2->is_empty());
	ERR_FAIL_COND(p_mesh.albedo_on_uv2->get_width() != p_mesh.emission_on_uv2->get_width());
	ERR_FAIL_COND(p_mesh.albedo_on_uv2->get_height() != p_mesh.emission_on_uv2->get_height());
	ERR_FAIL_COND(p_mesh.points.is_empty());
	RDState::MeshInstance mi;
	mi.data = p_mesh;
	rd_state->mesh_instances.push_back(mi);
}

void Lightmapper::add_directional_light(const String& p_name, bool p_static,
	const Vector3& p_direction, const Color& p_color, float p_energy, float p_indirect_energy,
	float p_angular_distance, float p_shadow_blur)
{
	RDState::Light l;
	l.type = LIGHT_TYPE_DIRECTIONAL;
	l.direction[0] = p_direction.x;
	l.direction[1] = p_direction.y;
	l.direction[2] = p_direction.z;
	l.color[0] = p_color.r;
	l.color[1] = p_color.g;
	l.color[2] = p_color.b;
	l.energy = p_energy;
	l.indirect_energy = p_indirect_energy;
	l.static_bake = p_static;
	l.size = Math::tan(Math::deg_to_rad(p_angular_distance));
	l.shadow_blur = p_shadow_blur;
	rd_state->lights.push_back(l);

}

void Lightmapper::add_omni_light(const String& p_name, bool p_static, const Vector3& p_position,
	const Color& p_color, float p_energy, float p_indirect_energy, float p_range,
	float p_attenuation, float p_size, float p_shadow_blur)
{
	RDState::Light l;
	l.type = LIGHT_TYPE_OMNI;
	l.position[0] = p_position.x;
	l.position[1] = p_position.y;
	l.position[2] = p_position.z;
	l.range = p_range;
	l.attenuation = p_attenuation;
	l.color[0] = p_color.r;
	l.color[1] = p_color.g;
	l.color[2] = p_color.b;
	l.energy = p_energy;
	l.indirect_energy = p_indirect_energy;
	l.static_bake = p_static;
	l.size = p_size;
	l.shadow_blur = p_shadow_blur;
	rd_state->lights.push_back(l);

}

void Lightmapper::add_spot_light(const String& p_name, bool p_static, const Vector3& p_position,
	const Vector3& p_direction, const Color& p_color, float p_energy, float p_indirect_energy,
	float p_range, float p_attenuation, float p_spot_angle, float p_spot_attenuation, float p_size,
	float p_shadow_blur)
{
	RDState::Light l;
	l.type = LIGHT_TYPE_SPOT;
	l.position[0] = p_position.x;
	l.position[1] = p_position.y;
	l.position[2] = p_position.z;
	l.direction[0] = p_direction.x;
	l.direction[1] = p_direction.y;
	l.direction[2] = p_direction.z;
	l.range = p_range;
	l.attenuation = p_attenuation;
	l.cos_spot_angle = Math::cos(Math::deg_to_rad(p_spot_angle));
	l.inv_spot_attenuation = 1.0f / p_spot_attenuation;
	l.color[0] = p_color.r;
	l.color[1] = p_color.g;
	l.color[2] = p_color.b;
	l.energy = p_energy;
	l.indirect_energy = p_indirect_energy;
	l.static_bake = p_static;
	l.size = p_size;
	l.shadow_blur = p_shadow_blur;
	rd_state->lights.push_back(l);

}

void Lightmapper::add_area_light(const String& p_name, bool p_static, const Vector3& p_position,
	const Vector3& p_direction, const Color& p_color, float p_energy, float p_indirect_energy,
	float p_range, float p_attenuation, const Vector3& p_area_width, const Vector3& p_area_height,
	float p_size, float p_shadow_blur, const Rect2& p_texture_rect, float p_max_mipmap)
{
	RDState::Light l;
	l.type = LIGHT_TYPE_AREA;
	l.position[0] = p_position.x;
	l.position[1] = p_position.y;
	l.position[2] = p_position.z;
	l.direction[0] = p_direction.x;
	l.direction[1] = p_direction.y;
	l.direction[2] = p_direction.z;
	l.area_width[0] = p_area_width.x;
	l.area_width[1] = p_area_width.y;
	l.area_width[2] = p_area_width.z;
	l.area_height[0] = p_area_height.x;
	l.area_height[1] = p_area_height.y;
	l.area_height[2] = p_area_height.z;
	l.range = p_range;
	l.attenuation = p_attenuation;
	l.color[0] = p_color.r;
	l.color[1] = p_color.g;
	l.color[2] = p_color.b;
	l.energy = p_energy;
	l.indirect_energy = p_indirect_energy;
	l.static_bake = p_static;
	l.size = p_size;
	l.shadow_blur = p_shadow_blur;

	if (Renderer::get_current_rendering_method() == "gl_compatibility") {
		l.area_texture_rect[0] = 0.0;
		l.area_texture_rect[1] = 0.0;
		l.area_texture_rect[2] = 0.0;
		l.area_texture_rect[3] = 0.0;
	}
	else {
		l.area_texture_rect[0] = p_texture_rect.position.x;
		l.area_texture_rect[1] = p_texture_rect.position.y;
		l.area_texture_rect[2] = p_texture_rect.size.x;
		l.area_texture_rect[3] = p_texture_rect.size.y;
	}
	l.cos_spot_angle = p_max_mipmap;
	rd_state->lights.push_back(l);

}

void Lightmapper::add_area_light_atlas(
	const Vector2i& p_size, int p_mipmap_count, const PackedByteArray& p_atlas_data)
{
	rd_state->area_light_atlas_mipmap_count = p_mipmap_count;
	rd_state->area_light_atlas_size = p_size;
	rd_state->area_light_atlas_data = p_atlas_data;
}

void Lightmapper::add_probe(const Vector3& p_position)
{
	rd_state->probe_positions.push_back({p_position.x, p_position.y, p_position.z, 0.0f});
}

void Lightmapper::RDState::_plot_triangle_into_triangle_index_list(int p_size, const Vector3i& p_ofs,
	const AABB& p_bounds, const Vector3 p_points[3], uint32_t p_triangle_index,
	LocalVector<TriangleSort>& p_triangles_sort, uint32_t p_grid_size)
{
	int half_size = p_size / 2;

	for (int i = 0; i < 8; i++) {
		AABB aabb = p_bounds;
		aabb.size *= 0.5;
		Vector3i n = p_ofs;

		if (i & 1) {
			aabb.position.x += aabb.size.x;
			n.x += half_size;
		}
		if (i & 2) {
			aabb.position.y += aabb.size.y;
			n.y += half_size;
		}
		if (i & 4) {
			aabb.position.z += aabb.size.z;
			n.z += half_size;
		}

		{
			Vector3 qsize = aabb.size * 0.5; // quarter size, for fast aabb test

			if (!Geometry3D::triangle_box_overlap(aabb.position + qsize, qsize, p_points)) {
				// does not fit in child, go on
				continue;
			}
		}

		if (half_size == 1) {
			// got to the end
			TriangleSort ts;
			ts.first.first = n.x + (n.y * p_grid_size) + (n.z * p_grid_size * p_grid_size);
			ts.first.second = p_triangle_index;
			ts.second.position = p_points[0];
			ts.second.size = Vector3();
			ts.second.expand_to(p_points[1]);
			ts.second.expand_to(p_points[2]);
			p_triangles_sort.push_back(ts);
		}
		else {
			_plot_triangle_into_triangle_index_list(
				half_size, n, aabb, p_points, p_triangle_index, p_triangles_sort, p_grid_size);
		}
	}
}

void Lightmapper::RDState::_sort_triangle_clusters(uint32_t p_cluster_size, uint32_t p_cluster_index,
	uint32_t p_index_start, uint32_t p_count, LocalVector<TriangleSort>& p_triangle_sort,
	LocalVector<ClusterAABB>& p_cluster_aabb)
{
	if (p_count == 0) {
		return;
	}

	// Compute AABB for all triangles in the range.
	AABB cluster_aabb = p_triangle_sort[p_index_start].second;
	for (uint32_t i = 1; i < p_count; i++) {
		cluster_aabb.merge_with(p_triangle_sort[p_index_start + i].second);
	}

	if (p_count > p_cluster_size) {
		int longest_axis_index = cluster_aabb.get_longest_axis_index();
		DEV_ASSERT(longest_axis_index >= 0 && longest_axis_index < 3 && "Invalid axis returned by AABB.");
		auto axis_cmp = [longest_axis_index](const TriangleSort& p_a, const TriangleSort& p_b) {
			return p_a.second.get_center()[longest_axis_index] < p_b.second.get_center()[longest_axis_index];
		};
		SortArray<TriangleSort, decltype(axis_cmp)> triangle_sorter{axis_cmp};
		triangle_sorter.sort(&p_triangle_sort[p_index_start], p_count);

		uint32_t left_cluster_count = Math::next_power_of_2(p_count / 2);
		left_cluster_count = MAX(left_cluster_count, p_cluster_size);
		left_cluster_count = MIN(left_cluster_count, p_count);
		_sort_triangle_clusters(p_cluster_size, p_cluster_index, p_index_start, left_cluster_count,
			p_triangle_sort, p_cluster_aabb);

		if (left_cluster_count < p_count) {
			uint32_t cluster_index_right = p_cluster_index + (left_cluster_count / p_cluster_size);
			_sort_triangle_clusters(p_cluster_size, cluster_index_right,
				p_index_start + left_cluster_count, p_count - left_cluster_count, p_triangle_sort,
				p_cluster_aabb);
		}
	}
	else {
		ClusterAABB& aabb = p_cluster_aabb[p_cluster_index];
		Vector3 aabb_end = cluster_aabb.get_end();
		aabb.min_bounds[0] = cluster_aabb.position.x;
		aabb.min_bounds[1] = cluster_aabb.position.y;
		aabb.min_bounds[2] = cluster_aabb.position.z;
		aabb.max_bounds[0] = aabb_end.x;
		aabb.max_bounds[1] = aabb_end.y;
		aabb.max_bounds[2] = aabb_end.z;
	}
}

Lightmapper::BakeError Lightmapper::RDState::_blit_meshes_into_atlas(int p_max_texture_size,
	int p_denoiser_range, Vector<Ref<Image>>& albedo_images, Vector<Ref<Image>>& emission_images,
	AABB& bounds, Size2i& atlas_size, int& atlas_slices, float p_supersampling_factor,
	BakeStepFunc p_step_function, void* p_bake_userdata)
{
	Vector<Size2i> sizes;

	for (int m_i = 0; m_i < mesh_instances.size(); m_i++) {
		MeshInstance& mi = mesh_instances.write[m_i];
		Size2i s = Size2i(mi.data.albedo_on_uv2->get_width(), mi.data.albedo_on_uv2->get_height());
		sizes.push_back(s);
		atlas_size =
			atlas_size.max(s + Size2i(2, 2).maxi(p_denoiser_range) * p_supersampling_factor);
	}

	int max = Math::nearest_power_of_2_templated(atlas_size.width);
	max = MAX(max, Math::nearest_power_of_2_templated(atlas_size.height));

	if (max > p_max_texture_size) {
		return BAKE_ERROR_TEXTURE_EXCEEDS_MAX_SIZE;
	}

	if (p_step_function) {
		if (p_step_function(0.1, RTR("Determining optimal atlas size"), p_bake_userdata, true)) {
			return BAKE_ERROR_USER_ABORTED;
		}
	}

	atlas_size = Size2i(max, max);

	Size2i best_atlas_size;
	int best_atlas_slices = 0;
	int best_atlas_memory = 0x7FFFFFFF;
	Vector<Vector3i> best_atlas_offsets;

	// Determine best texture array atlas size by bruteforce fitting.
	while (atlas_size.x <= p_max_texture_size && atlas_size.y <= p_max_texture_size) {
		Vector<Vector2i> source_sizes;
		Vector<int> source_indices;
		source_sizes.resize(sizes.size());
		source_indices.resize(sizes.size());
		for (int i = 0; i < source_indices.size(); i++) {
			// Add padding between lightmaps.
			// Scale the padding if the lightmap will be downsampled at the end of the baking
			// process Otherwise the padding would be insufficient.
			source_sizes.write[i] =
				sizes[i] + Vector2i(2, 2).maxi(p_denoiser_range) * p_supersampling_factor;
			source_indices.write[i] = i;
		}
		Vector<Vector3i> atlas_offsets;
		atlas_offsets.resize(source_sizes.size());

		// Ensure the sizes can all fit into a single atlas layer.
		// This should always happen, and this check is only in place to prevent an infinite loop.
		for (int i = 0; i < source_sizes.size(); i++) {
			if (source_sizes[i] > atlas_size) {
				return BAKE_ERROR_ATLAS_TOO_SMALL;
			}
		}

		int slices = 0;

		while (source_sizes.size() > 0) {
			Vector<Vector3i> offsets = Geometry2D::partial_pack_rects(source_sizes, atlas_size);
			Vector<int> new_indices;
			Vector<Vector2i> new_sources;
			for (int i = 0; i < offsets.size(); i++) {
				Vector3i ofs = offsets[i];
				int sidx = source_indices[i];
				if (ofs.z > 0) {
					// valid
					ofs.z = slices;
					atlas_offsets.write[sidx] =
						ofs + Vector3i(1, 1, 0); // Center lightmap in the reserved oversized region
				}
				else {
					new_indices.push_back(sidx);
					new_sources.push_back(source_sizes[i]);
				}
			}

			source_sizes = new_sources;
			source_indices = new_indices;
			slices++;
		}

		int mem_used = atlas_size.x * atlas_size.y * slices;
		if (mem_used < best_atlas_memory) {
			best_atlas_size = atlas_size;
			best_atlas_offsets = atlas_offsets;
			best_atlas_slices = slices;
			best_atlas_memory = mem_used;
		}

		if (atlas_size.width == atlas_size.height) {
			atlas_size.width *= 2;
		}
		else {
			atlas_size.height *= 2;
		}
	}
	atlas_size = best_atlas_size;
	atlas_slices = best_atlas_slices;

	// apply the offsets and slice to all images, and also blit albedo and emission
	albedo_images.resize(atlas_slices);
	emission_images.resize(atlas_slices);

	if (p_step_function) {
		if (p_step_function(0.2, RTR("Blitting albedo and emission"), p_bake_userdata, true)) {
			return BAKE_ERROR_USER_ABORTED;
		}
	}

	for (int i = 0; i < atlas_slices; i++) {
		Ref<Image> albedo =
			Image::create_empty(atlas_size.width, atlas_size.height, false, Image::FORMAT_RGBA8);
		albedo->set_as_black();
		albedo_images.write[i] = albedo;

		Ref<Image> emission =
			Image::create_empty(atlas_size.width, atlas_size.height, false, Image::FORMAT_RGBAH);
		emission->set_as_black();
		emission_images.write[i] = emission;
	}

	// assign uv positions

	for (int m_i = 0; m_i < mesh_instances.size(); m_i++) {
		MeshInstance& mi = mesh_instances.write[m_i];
		mi.offset.x = best_atlas_offsets[m_i].x;
		mi.offset.y = best_atlas_offsets[m_i].y;
		mi.slice = best_atlas_offsets[m_i].z;
		albedo_images.write[mi.slice]->blit_rect(mi.data.albedo_on_uv2,
			Rect2i(Vector2i(), mi.data.albedo_on_uv2->get_size()), mi.offset);
		emission_images.write[mi.slice]->blit_rect(mi.data.emission_on_uv2,
			Rect2(Vector2i(), mi.data.emission_on_uv2->get_size()), mi.offset);
	}

	return BAKE_OK;
}

void Lightmapper::RDState::_create_acceleration_structures(RenderingDevice* rd, Size2i atlas_size,
	int atlas_slices, AABB& bounds, int grid_size, uint32_t p_cluster_size,
	Vector<Probe>& p_probe_positions, GenerateProbes p_generate_probes,
	Vector<int>& slice_triangle_count, Vector<int>& slice_seam_count, RID& vertex_buffer,
	RID& triangle_buffer, RID& lights_buffer, RID& r_triangle_indices_buffer,
	RID& r_cluster_indices_buffer, RID& r_cluster_aabbs_buffer, RID& probe_positions_buffer,
	RID& grid_texture, RID& seams_buffer, BakeStepFunc p_step_function, void* p_bake_userdata)
{
	HashMap<Vertex, uint32_t> vertex_map;

	// fill triangles array and vertex array
	LocalVector<Triangle> triangles;
	LocalVector<Vertex> vertex_array;
	LocalVector<Seam> seams;

	slice_triangle_count.resize(atlas_slices);
	slice_seam_count.resize(atlas_slices);

	for (int i = 0; i < atlas_slices; i++) {
		slice_triangle_count.write[i] = 0;
		slice_seam_count.write[i] = 0;
	}

	bounds = AABB();

	for (int m_i = 0; m_i < mesh_instances.size(); m_i++) {
		if (p_step_function) {
			float p = float(m_i + 1) / MAX(1, mesh_instances.size()) * 0.1;
			p_step_function(0.3 + p,
				vformat(RTR("Plotting mesh into acceleration structure %d/%d"), m_i + 1,
					mesh_instances.size()),
				p_bake_userdata, false);
		}

		HashMap<Edge, EdgeUV2> edges;

		MeshInstance& mi = mesh_instances.write[m_i];

		Vector2 uv_scale =
			Vector2(mi.data.albedo_on_uv2->get_width(), mi.data.albedo_on_uv2->get_height()) /
			Vector2(atlas_size);
		Vector2 uv_offset = Vector2(mi.offset) / Vector2(atlas_size);
		if (m_i == 0) {
			bounds.position = mi.data.points[0];
		}

		for (int i = 0; i < mi.data.points.size(); i += 3) {
			Vector3 vtxs[3] = {mi.data.points[i + 0], mi.data.points[i + 1], mi.data.points[i + 2]};
			Vector2 uvs[3] = {mi.data.uv2[i + 0] * uv_scale + uv_offset,
				mi.data.uv2[i + 1] * uv_scale + uv_offset,
				mi.data.uv2[i + 2] * uv_scale + uv_offset};
			Vector3 normal[3] = {
				mi.data.normal[i + 0], mi.data.normal[i + 1], mi.data.normal[i + 2]};

			AABB taabb;
			Triangle t;
			t.slice = mi.slice;
			for (int k = 0; k < 3; k++) {
				bounds.expand_to(vtxs[k]);

				Vertex v;
				v.position[0] = vtxs[k].x;
				v.position[1] = vtxs[k].y;
				v.position[2] = vtxs[k].z;
				v.uv[0] = uvs[k].x;
				v.uv[1] = uvs[k].y;
				v.normal_xy[0] = normal[k].x;
				v.normal_xy[1] = normal[k].y;
				v.normal_z = normal[k].z;

				uint32_t* indexptr = vertex_map.getptr(v);

				if (indexptr) {
					t.indices[k] = *indexptr;
				}
				else {
					uint32_t new_index = vertex_map.size();
					t.indices[k] = new_index;
					vertex_map[v] = new_index;
					vertex_array.push_back(v);
				}

				if (k == 0) {
					taabb.position = vtxs[k];
				}
				else {
					taabb.expand_to(vtxs[k]);
				}
			}

			// compute seams that will need to be blended later
			for (int k = 0; k < 3; k++) {
				int n = (k + 1) % 3;

				Edge edge(vtxs[k], vtxs[n], normal[k], normal[n]);
				Vector2i edge_indices(t.indices[k], t.indices[n]);
				EdgeUV2 uv2 = {uvs[k], uvs[n], edge_indices, false};

				if (edge.b == edge.a) {
					continue; // degenerate, somehow
				}
				if (edge.b < edge.a) {
					SWAP(edge.a, edge.b);
					SWAP(edge.na, edge.nb);
					SWAP(uv2.a, uv2.b);
					SWAP(uv2.indices.x, uv2.indices.y);
					SWAP(edge_indices.x, edge_indices.y);
				}

				EdgeUV2* euv2 = edges.getptr(edge);
				if (!euv2) {
					edges[edge] = uv2;
				}
				else {
					if (euv2->a == uv2.a && euv2->b == uv2.b) {
						continue; // seam shared UV space, no need to blend
					}
					if (euv2->seam_found) {
						continue; // bad geometry
					}

					Seam seam = {{edge_indices, euv2->indices}, uint32_t(mi.slice)};
					seams.push_back(seam);
					slice_seam_count.write[mi.slice]++;
					euv2->seam_found = true;
				}
			}

			t.min_bounds[0] = taabb.position.x;
			t.min_bounds[1] = taabb.position.y;
			t.min_bounds[2] = taabb.position.z;
			t.max_bounds[0] = taabb.position.x + MAX(taabb.size.x, 0.0001);
			t.max_bounds[1] = taabb.position.y + MAX(taabb.size.y, 0.0001);
			t.max_bounds[2] = taabb.position.z + MAX(taabb.size.z, 0.0001);

			t.cull_mode = RSE::CULL_MODE_BACK;

			RID material = mi.data.material[i];
			if (material.is_valid()) {
				t.cull_mode = RendererRD::MaterialStorage::material_get_cull_mode(material);
			}
			t.pad1 = 0; // make valgrind not complain
			triangles.push_back(t);
			slice_triangle_count.write[t.slice]++;
		}
	}

	// also consider probe positions for bounds
	for (int i = 0; i < p_probe_positions.size(); i++) {
		Vector3 pp(p_probe_positions[i][0], p_probe_positions[i][1],
			p_probe_positions[i][2]);
		bounds.expand_to(pp);
	}
	bounds.grow_by(0.1); // grow a bit to avoid numerical error

	triangles.sort(); // sort by slice
	{ auto seam_cmp = [](const Seam& x, const Seam& y) { return x.second < y.second; }; SortArray<Seam, decltype(seam_cmp)>{seam_cmp}.sort(seams.ptr(), seams.size()); }

	if (p_step_function) {
		p_step_function(0.4, RTR("Optimizing acceleration structure"), p_bake_userdata, true);
	}

	// fill list of triangles in grid
	LocalVector<TriangleSort> triangle_sort;
	for (uint32_t i = 0; i < triangles.size(); i++) {
		const Triangle& t = triangles[i];
		Vector3 face[3] = {
			Vector3(vertex_array[t.indices[0]].position[0], vertex_array[t.indices[0]].position[1],
				vertex_array[t.indices[0]].position[2]),
			Vector3(vertex_array[t.indices[1]].position[0], vertex_array[t.indices[1]].position[1],
				vertex_array[t.indices[1]].position[2]),
			Vector3(vertex_array[t.indices[2]].position[0], vertex_array[t.indices[2]].position[1],
				vertex_array[t.indices[2]].position[2])};
		_plot_triangle_into_triangle_index_list(
			grid_size, Vector3i(), bounds, face, i, triangle_sort, grid_size);
	}
	// sort it
	auto cell_cmp = [](const TriangleSort& p_a, const TriangleSort& p_b) { return p_a.first.first < p_b.first.first; };
	SortArray<TriangleSort, decltype(cell_cmp)>{cell_cmp}.sort(triangle_sort.ptr(), triangle_sort.size());

	LocalVector<uint32_t> cluster_indices;
	LocalVector<ClusterAABB> cluster_aabbs;
	Vector<uint32_t> triangle_indices;
	triangle_indices.resize(triangle_sort.size());
	Vector<uint32_t> grid_indices;
	grid_indices.resize(grid_size * grid_size * grid_size * 2);
	memset(grid_indices.ptrw(), 0, grid_indices.size() * sizeof(uint32_t));

	{
		// Fill grid with cell indices.
		uint32_t last_cell = 0xFFFFFFFF;
		uint32_t* giw = grid_indices.ptrw();
		uint32_t cluster_count = 0;
		uint32_t solid_cell_count = 0;
		for (uint32_t i = 0; i < triangle_sort.size(); i++) {
			uint32_t cell = triangle_sort[i].first.first;
			if (cell != last_cell) {
				giw[cell * 2 + 1] = solid_cell_count;
				solid_cell_count++;
			}

			if ((giw[cell * 2] % p_cluster_size) == 0) {
				// Add an extra cluster every time the triangle counter reaches a multiple of the
				// cluster size.
				cluster_count++;
			}

			giw[cell * 2]++;
			last_cell = cell;
		}

		// Build fixed-size triangle clusters for all the cells to speed up the traversal. A cell
		// can hold multiple clusters that each contain a fixed amount of triangles and an AABB. The
		// tracer will check against the AABBs first to know whether it needs to visit the cell's
		// triangles.
		//
		// The building algorithm will divide the triangles recursively contained inside each cell,
		// sorting by the longest axis of the AABB on each step.
		//
		// - If the amount of triangles is less or equal to the cluster size, the AABB will be
		// stored and the algorithm stops.
		//
		// - The division by two is increased to the next power of two of half the amount of
		// triangles (with cluster size as the minimum value) to
		//   ensure the first half always fills the cluster.

		cluster_indices.resize(solid_cell_count * 2);
		cluster_aabbs.resize(cluster_count);

		uint32_t i = 0;
		uint32_t cluster_index = 0;
		uint32_t solid_cell_index = 0;
		uint32_t* tiw = triangle_indices.ptrw();
		while (i < triangle_sort.size()) {
			cluster_indices[solid_cell_index * 2] = cluster_index;
			cluster_indices[solid_cell_index * 2 + 1] = i;

			uint32_t cell = triangle_sort[i].first.first;
			uint32_t triangle_count = giw[cell * 2];
			uint32_t cell_cluster_count = (triangle_count + p_cluster_size - 1) / p_cluster_size;
			_sort_triangle_clusters(
				p_cluster_size, cluster_index, i, triangle_count, triangle_sort, cluster_aabbs);

			for (uint32_t j = 0; j < triangle_count; j++) {
				tiw[i + j] = triangle_sort[i + j].first.second;
			}

			i += triangle_count;
			cluster_index += cell_cluster_count;
			solid_cell_index++;
		}
	}

	/*****************************/
	/*** CREATE GPU STRUCTURES ***/
	/*****************************/

	lights.sort();

	Vector<Vector2i> seam_buffer_vec;
	seam_buffer_vec.resize(seams.size() * 2);
	for (uint32_t i = 0; i < seams.size(); i++) {
		seam_buffer_vec.write[i * 2 + 0] = seams[i].first.first;
		seam_buffer_vec.write[i * 2 + 1] = seams[i].first.second;
	}

	{ // buffers
		vertex_buffer = rd->storage_buffer_create(
			vertex_array.size() * sizeof(Vertex), vertex_array.span().reinterpret<uint8_t>());

		triangle_buffer = rd->storage_buffer_create(
			triangles.size() * sizeof(Triangle), triangles.span().reinterpret<uint8_t>());

		r_triangle_indices_buffer =
			rd->storage_buffer_create(triangle_indices.size() * sizeof(uint32_t),
				triangle_indices.span().reinterpret<uint8_t>());

		r_cluster_indices_buffer =
			rd->storage_buffer_create(cluster_indices.size() * sizeof(uint32_t),
				cluster_indices.span().reinterpret<uint8_t>());

		r_cluster_aabbs_buffer =
			rd->storage_buffer_create(cluster_aabbs.size() * sizeof(ClusterAABB),
				cluster_aabbs.span().reinterpret<uint8_t>());

		// Even when there are no lights, the buffer must exist.
		static const Light empty_lights[1];
		Span<uint8_t> lb =
			(lights.is_empty() ? Span(empty_lights) : lights.span()).reinterpret<uint8_t>();
		lights_buffer = rd->storage_buffer_create(lb.size(), lb);

		// Even when there are no seams, the buffer must exist.
		static const Vector2i empty_seams[2] = {};
		Span<uint8_t> sb = (seam_buffer_vec.is_empty() ? Span(empty_seams) : seam_buffer_vec.span())
							   .reinterpret<uint8_t>();
		seams_buffer = rd->storage_buffer_create(sb.size(), sb);

		// Even when there are no probes, the buffer must exist.
		static const Probe empty_probes[1] = {};
		Span<uint8_t> pb =
			(p_probe_positions.is_empty() ? Span(empty_probes) : p_probe_positions.span())
				.reinterpret<uint8_t>();
		probe_positions_buffer = rd->storage_buffer_create(pb.size(), pb);
	}

	{ // grid

		RDC::TextureFormat tf;
		tf.width = grid_size;
		tf.height = grid_size;
		tf.depth = grid_size;
		tf.texture_type = RDC::TEXTURE_TYPE_3D;
		tf.usage_bits = RDC::TEXTURE_USAGE_SAMPLING_BIT | RDC::TEXTURE_USAGE_CAN_UPDATE_BIT;

		Vector<Vector<uint8_t>> texdata;
		texdata.resize(1);
		// grid and indices
		tf.format = RDC::DATA_FORMAT_R32G32_UINT;
		texdata.write[0] = grid_indices.to_byte_array();
		grid_texture = rd->texture_create(tf, RDD::TextureView(), texdata);
	}
}

static Vector<RD::Uniform> dilate_or_denoise_common_uniforms(
	RID& p_source_light_tex, RID& p_dest_light_tex)
{
	Vector<RD::Uniform> uniforms;
	{
		RD::Uniform u;
		u.uniform_type = RDC::UNIFORM_TYPE_IMAGE;
		u.binding = 0;
		u.append_id(p_dest_light_tex);
		uniforms.push_back(u);
	}

	{
		RD::Uniform u;
		u.uniform_type = RDC::UNIFORM_TYPE_TEXTURE;
		u.binding = 1;
		u.append_id(p_source_light_tex);
		uniforms.push_back(u);
	}

	return uniforms;
}

Error Lightmapper::RDState::_store_pfm(RenderingDevice* p_rd, RID p_atlas_tex, int p_index,
	const Size2i& p_atlas_size, const String& p_name, bool p_shadowmask)
{
	Vector<uint8_t> data = p_rd->texture_get_data(p_atlas_tex, p_index);
	Ref<Image> img = Image::create_from_data(p_atlas_size.width, p_atlas_size.height, false,
		p_shadowmask ? Image::FORMAT_RGBA8 : Image::FORMAT_RGBAH, data);
	img->convert(Image::FORMAT_RGBF);
	Vector<uint8_t> data_float = img->get_data();

	Error err = OK;
	Ref<FileAccess> file = FileAccess::open(p_name, FileAccess::WRITE, &err);
	ERR_FAIL_COND_V_MSG(err, err, vformat("Can't save PFN at path: '%s'.", p_name));
	file->store_line("PF");
	file->store_line(vformat("%d %d", img->get_width(), img->get_height()));
	file->store_line("-1.0");
	file->store_buffer(data_float);
	file->close();

	return OK;
}

Ref<Image> Lightmapper::RDState::_read_pfm(const String& p_name, bool p_shadowmask)
{
	Error err = OK;
	Ref<FileAccess> file = FileAccess::open(p_name, FileAccess::READ, &err);
	ERR_FAIL_COND_V_MSG(err, Ref<Image>(), vformat("Can't load PFM at path: '%s'.", p_name));
	ERR_FAIL_COND_V(file->get_line() != "PF", Ref<Image>());

	Vector<String> new_size = file->get_line().split(" ");
	ERR_FAIL_COND_V(new_size.size() != 2, Ref<Image>());
	int new_width = new_size[0].to_int();
	int new_height = new_size[1].to_int();

	float endian = file->get_line().to_float();
	Vector<uint8_t> new_data = file->get_buffer(file->get_length() - file->get_position());
	file->close();

	if (unlikely(endian > 0.0)) {
		uint32_t count = new_data.size() / 4;
		uint16_t* dst = (uint16_t*)new_data.ptrw();
		for (uint32_t j = 0; j < count; j++) {
			dst[j * 4] = BSWAP32(dst[j * 4]);
		}
	}
	Ref<Image> img =
		Image::create_from_data(new_width, new_height, false, Image::FORMAT_RGBF, new_data);
	img->convert(p_shadowmask ? Image::FORMAT_RGBA8 : Image::FORMAT_RGBAH);
	return img;
}

Lightmapper::BakeError Lightmapper::RDState::_denoise_oidn(RenderingDevice* p_rd,
	RID p_source_light_tex, RID p_source_normal_tex, RID p_dest_light_tex,
	const Size2i& p_atlas_size, int p_atlas_slices, bool p_bake_sh, bool p_shadowmask,
	const String& p_exe)
{
	Ref<DirAccess> da = DirAccess::create(DirAccess::ACCESS_FILESYSTEM);

	for (int i = 0; i < p_atlas_slices; i++) {
		String fname_norm_in =
			EditorPaths::get_cache_dir().path_join(vformat("temp_norm_%d.pfm", i));
		_store_pfm(p_rd, p_source_normal_tex, i, p_atlas_size, fname_norm_in, false);

		for (int j = 0; j < (p_bake_sh ? 4 : 1); j++) {
			int index = i * (p_bake_sh ? 4 : 1) + j;
			String fname_light_in = EditorPaths::get_cache_dir().path_join(
				vformat("temp_light_%d.pfm", index));
			String fname_out = EditorPaths::get_cache_dir().path_join(
				vformat("temp_denoised_%d.pfm", index));

			_store_pfm(p_rd, p_source_light_tex, index, p_atlas_size, fname_light_in, p_shadowmask);

			List<String> args;
			args.push_back("--device");
			args.push_back("default");

			args.push_back("--filter");
			args.push_back("RTLightmap");

			args.push_back(p_shadowmask ? "--ldr" : "--hdr");
			args.push_back(fname_light_in);

			args.push_back("--nrm");
			args.push_back(fname_norm_in);

			args.push_back("--output");
			args.push_back(fname_out);

			String str;
			int exitcode = 0;

			Error err = OS::execute(p_exe, args, &str, &exitcode, true);

			da->remove(fname_light_in);

			if (err != OK || exitcode != 0) {
				da->remove(fname_out);
				print_verbose(str);
				ERR_FAIL_V_MSG(BAKE_ERROR_LIGHTMAP_CANT_PRE_BAKE_MESHES,
					vformat("OIDN denoiser failed, return code: %d", exitcode));
			}

			Ref<Image> img = _read_pfm(fname_out, p_shadowmask);
			da->remove(fname_out);

			ERR_FAIL_COND_V(img.is_null(), BAKE_ERROR_LIGHTMAP_CANT_PRE_BAKE_MESHES);

			Vector<uint8_t> old_data = p_rd->texture_get_data(p_source_light_tex, index);
			Vector<uint8_t> new_data = img->get_data();
			img.unref(); // Avoid copy on write.

			uint32_t count = old_data.size() / 2;
			const uint16_t* src = (const uint16_t*)old_data.ptr();
			uint16_t* dst = (uint16_t*)new_data.ptrw();
			for (uint32_t k = 0; k < count; k += 4) {
				dst[k + 3] = src[k + 3];
			}

			p_rd->texture_update(p_dest_light_tex, index, new_data);
		}
		da->remove(fname_norm_in);
	}
	return BAKE_OK;
}

int Lightmapper::get_bake_texture_count() const { return rd_state->lightmap_textures.size(); }

Ref<Image> Lightmapper::get_bake_texture(int p_index) const
{
	ERR_FAIL_INDEX_V(p_index, rd_state->lightmap_textures.size(), Ref<Image>());
	return rd_state->lightmap_textures[p_index];
}

int Lightmapper::get_shadowmask_texture_count() const
{
	return rd_state->shadowmask_textures.size();
}

Ref<Image> Lightmapper::get_shadowmask_texture(int p_index) const
{
	ERR_FAIL_INDEX_V(p_index, rd_state->shadowmask_textures.size(), Ref<Image>());
	return rd_state->shadowmask_textures[p_index];
}

int Lightmapper::get_bake_mesh_count() const { return rd_state->mesh_instances.size(); }

Rect2 Lightmapper::get_bake_mesh_uv_scale(int p_index) const
{
	ERR_FAIL_COND_V(rd_state->lightmap_textures.is_empty(), Rect2());
	Rect2 uv_ofs;
	Vector2 atlas_size = Vector2(
		rd_state->lightmap_textures[0]->get_width(), rd_state->lightmap_textures[0]->get_height());
	uv_ofs.position = Vector2(rd_state->mesh_instances[p_index].offset) / atlas_size;
	uv_ofs.size = Vector2(rd_state->mesh_instances[p_index].data.albedo_on_uv2->get_width(),
					  rd_state->mesh_instances[p_index].data.albedo_on_uv2->get_height()) /
				  atlas_size;
	return uv_ofs;
}

int Lightmapper::get_bake_probe_count() const { return rd_state->probe_positions.size(); }

Vector<Color> Lightmapper::get_bake_probe_sh(int p_probe) const
{
	ERR_FAIL_INDEX_V(p_probe, rd_state->probe_positions.size(), Vector<Color>());
	Vector<Color> ret;
	ret.resize(9);
	memcpy(ret.ptrw(), &rd_state->probe_values[p_probe * 9], sizeof(Color) * 9);
	return ret;
}

Lightmapper::BakeError Lightmapper::bake(Lightmapper::BakeQuality p_quality, bool p_use_denoiser,
	float p_denoiser_strength, int p_denoiser_range, int p_bounces, float p_bounce_indirect_energy,
	float p_bias, int p_max_texture_size, bool p_bake_sh, bool p_texture_based,
	bool p_generate_atlas, Lightmapper::GenerateProbes p_generate_probes,
	const Ref<Image>& p_environment_panorama, const Basis& p_environment_transform,
	BakeStepFunc p_step_function, void* p_step_userdata, float p_exposure_normalization,
	float p_supersampling_factor)
{
	return Lightmapper::BAKE_OK;
}

int Lightmapper::get_bake_mesh_texture_slice(int p_slice) const { return 0; }

Vector3 Lightmapper::get_bake_probe_point(int p_probe) const { return Vector3(); }

void uninitialize_lightmapper_rd_module(ModuleInitializationLevel p_level)
{
	if (p_level != MODULE_INITIALIZATION_LEVEL_SCENE) {
		return;
	}
}

void initialize_lightmapper_rd_module(ModuleInitializationLevel p_level) {}
#endif // defined(MODULE_LIGHTMAPPER_RD_ENABLED)

// ---------------------------------------------------------------------------
// xatlas Mesh Lightmap Unwrapper
// ---------------------------------------------------------------------------

#if defined(MODULE_XATLAS_UNWRAP_ENABLED)
#include <xatlas.h>

extern bool (*array_mesh_lightmap_unwrap_callback)(float p_texel_size, const float *p_vertices, const float *p_normals, int p_vertex_count, const int *p_indices, int p_index_count, const uint8_t *p_cache_data, bool *r_use_cache, uint8_t **r_mesh_cache, int *r_mesh_cache_size, float **r_uv, int **r_vertex, int *r_vertex_count, int **r_index, int *r_index_count, int *r_size_hint_x, int *r_size_hint_y);

bool xatlas_mesh_lightmap_unwrap_callback(float p_texel_size, const float *p_vertices, const float *p_normals, int p_vertex_count, const int *p_indices, int p_index_count, const uint8_t *p_cache_data, bool *r_use_cache, uint8_t **r_mesh_cache, int *r_mesh_cache_size, float **r_uv, int **r_vertex, int *r_vertex_count, int **r_index, int *r_index_count, int *r_size_hint_x, int *r_size_hint_y) {
	CryptoCore::HashContext ctx = CryptoCore::hash_ctx_create(CryptoCore::HASH_ALG_MD5);
	CryptoCore::hash_ctx_start(ctx);

	CryptoCore::hash_ctx_update(ctx, (unsigned char *)&p_texel_size, sizeof(float));
	CryptoCore::hash_ctx_update(ctx, (unsigned char *)p_indices, sizeof(int) * p_index_count);
	CryptoCore::hash_ctx_update(ctx, (unsigned char *)p_vertices, sizeof(float) * p_vertex_count * 3);
	CryptoCore::hash_ctx_update(ctx, (unsigned char *)p_normals, sizeof(float) * p_vertex_count * 3);

	unsigned char hash[16];
	CryptoCore::hash_ctx_finish(ctx, hash);
	CryptoCore::hash_ctx_free(ctx);

	bool cached = false;
	unsigned int cache_idx = 0;

	*r_mesh_cache = nullptr;
	*r_mesh_cache_size = 0;

	if (p_cache_data) {
		//Check if hash is in cache data
		int *cache_data = (int *)p_cache_data;
		int n_entries = cache_data[0];
		unsigned int read_idx = 1;
		for (int i = 0; i < n_entries; ++i) {
			if (memcmp(&cache_data[read_idx], hash, 16) == 0) {
				cached = true;
				cache_idx = read_idx;
				break;
			}

			read_idx += 4; // hash
			read_idx += 2; // size hint

			int vertex_count = cache_data[read_idx];
			read_idx += 1; // vertex count
			read_idx += vertex_count; // vertex
			read_idx += vertex_count * 2; // uvs

			int index_count = cache_data[read_idx];
			read_idx += 1; // index count
			read_idx += index_count; // indices
		}
	}

	if (cached) {
		int *cache_data = (int *)p_cache_data;

		cache_idx += 4;

		// Load size
		*r_size_hint_x = cache_data[cache_idx];
		*r_size_hint_y = cache_data[cache_idx + 1];
		cache_idx += 2;

		// Load vertices
		*r_vertex_count = cache_data[cache_idx];
		cache_idx++;
		*r_vertex = &cache_data[cache_idx];
		cache_idx += *r_vertex_count;

		// Load UVs
		*r_uv = (float *)&cache_data[cache_idx];
		cache_idx += *r_vertex_count * 2;

		// Load indices
		*r_index_count = cache_data[cache_idx];
		cache_idx++;
		*r_index = &cache_data[cache_idx];
	} else {
		// set up input mesh
		xatlas::MeshDecl input_mesh;
		input_mesh.indexData = p_indices;
		input_mesh.indexCount = p_index_count;
		input_mesh.indexFormat = xatlas::IndexFormat::UInt32;

		input_mesh.vertexCount = p_vertex_count;
		input_mesh.vertexPositionData = p_vertices;
		input_mesh.vertexPositionStride = sizeof(float) * 3;
		input_mesh.vertexNormalData = p_normals;
		input_mesh.vertexNormalStride = sizeof(uint32_t) * 3;
		input_mesh.vertexUvData = nullptr;
		input_mesh.vertexUvStride = 0;

		xatlas::ChartOptions chart_options;
		chart_options.fixWinding = true;

		ERR_FAIL_COND_V_MSG(p_texel_size <= 0.0f, false, "Texel size must be greater than 0.");

		xatlas::PackOptions pack_options;
		pack_options.padding = 1;
		pack_options.maxChartSize = 4094; // Lightmap atlassing needs 2 for padding between meshes, so 4096-2
		pack_options.blockAlign = true;
		pack_options.texelsPerUnit = 1.0 / p_texel_size;

		xatlas::Atlas *atlas = xatlas::Create();

		xatlas::AddMeshError err = xatlas::AddMesh(atlas, input_mesh, 1);
		ERR_FAIL_COND_V_MSG(err != xatlas::AddMeshError::Success, false, xatlas::StringForEnum(err));

		xatlas::Generate(atlas, chart_options, pack_options);

		*r_size_hint_x = atlas->width;
		*r_size_hint_y = atlas->height;

		float w = *r_size_hint_x;
		float h = *r_size_hint_y;

		if (w == 0 || h == 0) {
			xatlas::Destroy(atlas);
			return false; //could not bake because there is no area
		}

		const xatlas::Mesh &output = atlas->meshes[0];

		*r_vertex = (int *)memalloc(sizeof(int) * output.vertexCount);
		ERR_FAIL_NULL_V_MSG(*r_vertex, false, "Out of memory.");
		*r_uv = (float *)memalloc(sizeof(float) * output.vertexCount * 2);
		ERR_FAIL_NULL_V_MSG(*r_uv, false, "Out of memory.");
		*r_index = (int *)memalloc(sizeof(int) * output.indexCount);
		ERR_FAIL_NULL_V_MSG(*r_index, false, "Out of memory.");

		float max_x = 0;
		float max_y = 0;
		for (uint32_t i = 0; i < output.vertexCount; i++) {
			(*r_vertex)[i] = output.vertexArray[i].xref;
			(*r_uv)[i * 2 + 0] = output.vertexArray[i].uv[0] / w;
			(*r_uv)[i * 2 + 1] = output.vertexArray[i].uv[1] / h;
			max_x = MAX(max_x, output.vertexArray[i].uv[0]);
			max_y = MAX(max_y, output.vertexArray[i].uv[1]);
		}

		*r_vertex_count = output.vertexCount;

		for (uint32_t i = 0; i < output.indexCount; i++) {
			(*r_index)[i] = output.indexArray[i];
		}

		*r_index_count = output.indexCount;

		xatlas::Destroy(atlas);
	}

	if (*r_use_cache) {
		// Build cache data for current mesh

		unsigned int new_cache_size = 4 + 2 + 1 + *r_vertex_count + (*r_vertex_count * 2) + 1 + *r_index_count; // hash + size hint + vertex_count + vertices + uvs + index_count + indices
		new_cache_size *= sizeof(int);
		int *new_cache_data = (int *)memalloc(new_cache_size);
		unsigned int new_cache_idx = 0;

		// hash
		memcpy(&new_cache_data[new_cache_idx], hash, 16);
		new_cache_idx += 4;

		// size hint
		new_cache_data[new_cache_idx] = *r_size_hint_x;
		new_cache_data[new_cache_idx + 1] = *r_size_hint_y;
		new_cache_idx += 2;

		// vertex count
		new_cache_data[new_cache_idx] = *r_vertex_count;
		new_cache_idx++;

		// vertices
		memcpy(&new_cache_data[new_cache_idx], *r_vertex, sizeof(int) * (*r_vertex_count));
		new_cache_idx += *r_vertex_count;

		// uvs
		memcpy(&new_cache_data[new_cache_idx], *r_uv, sizeof(float) * (*r_vertex_count) * 2);
		new_cache_idx += *r_vertex_count * 2;

		// index count
		new_cache_data[new_cache_idx] = *r_index_count;
		new_cache_idx++;

		// indices
		memcpy(&new_cache_data[new_cache_idx], *r_index, sizeof(int) * (*r_index_count));

		// Return cache data to the caller
		*r_mesh_cache = (uint8_t *)new_cache_data;
		*r_mesh_cache_size = new_cache_size;
	}

	*r_use_cache = cached; // Return whether cache was used.

	return true;
}

void initialize_xatlas_unwrap_module(ModuleInitializationLevel p_level) {
	if (p_level != MODULE_INITIALIZATION_LEVEL_SCENE) {
		return;
	}

	array_mesh_lightmap_unwrap_callback = xatlas_mesh_lightmap_unwrap_callback;
}

void uninitialize_xatlas_unwrap_module(ModuleInitializationLevel p_level) {
	if (p_level != MODULE_INITIALIZATION_LEVEL_SCENE) {
		return;
	}
}
#endif // defined(MODULE_XATLAS_UNWRAP_ENABLED)

// ---------------------------------------------------------------------------
// Betsy GPU Texture Compressor
// ---------------------------------------------------------------------------

#if defined(MODULE_BETSY_ENABLED)

static unsigned char stb__OMatch5[256][2] = {
	{ 0, 0 },
	{ 0, 0 },
	{ 0, 1 },
	{ 0, 1 },
	{ 1, 0 },
	{ 1, 0 },
	{ 1, 0 },
	{ 1, 1 },
	{ 1, 1 },
	{ 2, 0 },
	{ 2, 0 },
	{ 0, 4 },
	{ 2, 1 },
	{ 2, 1 },
	{ 2, 1 },
	{ 3, 0 },
	{ 3, 0 },
	{ 3, 0 },
	{ 3, 1 },
	{ 1, 5 },
	{ 3, 2 },
	{ 3, 2 },
	{ 4, 0 },
	{ 4, 0 },
	{ 4, 1 },
	{ 4, 1 },
	{ 4, 2 },
	{ 4, 2 },
	{ 4, 2 },
	{ 3, 5 },
	{ 5, 1 },
	{ 5, 1 },
	{ 5, 2 },
	{ 4, 4 },
	{ 5, 3 },
	{ 5, 3 },
	{ 5, 3 },
	{ 6, 2 },
	{ 6, 2 },
	{ 6, 2 },
	{ 6, 3 },
	{ 5, 5 },
	{ 6, 4 },
	{ 6, 4 },
	{ 4, 8 },
	{ 7, 3 },
	{ 7, 3 },
	{ 7, 3 },
	{ 7, 4 },
	{ 7, 4 },
	{ 7, 4 },
	{ 7, 5 },
	{ 5, 9 },
	{ 7, 6 },
	{ 7, 6 },
	{ 8, 4 },
	{ 8, 4 },
	{ 8, 5 },
	{ 8, 5 },
	{ 8, 6 },
	{ 8, 6 },
	{ 8, 6 },
	{ 7, 9 },
	{ 9, 5 },
	{ 9, 5 },
	{ 9, 6 },
	{ 8, 8 },
	{ 9, 7 },
	{ 9, 7 },
	{ 9, 7 },
	{ 10, 6 },
	{ 10, 6 },
	{ 10, 6 },
	{ 10, 7 },
	{ 9, 9 },
	{ 10, 8 },
	{ 10, 8 },
	{ 8, 12 },
	{ 11, 7 },
	{ 11, 7 },
	{ 11, 7 },
	{ 11, 8 },
	{ 11, 8 },
	{ 11, 8 },
	{ 11, 9 },
	{ 9, 13 },
	{ 11, 10 },
	{ 11, 10 },
	{ 12, 8 },
	{ 12, 8 },
	{ 12, 9 },
	{ 12, 9 },
	{ 12, 10 },
	{ 12, 10 },
	{ 12, 10 },
	{ 11, 13 },
	{ 13, 9 },
	{ 13, 9 },
	{ 13, 10 },
	{ 12, 12 },
	{ 13, 11 },
	{ 13, 11 },
	{ 13, 11 },
	{ 14, 10 },
	{ 14, 10 },
	{ 14, 10 },
	{ 14, 11 },
	{ 13, 13 },
	{ 14, 12 },
	{ 14, 12 },
	{ 12, 16 },
	{ 15, 11 },
	{ 15, 11 },
	{ 15, 11 },
	{ 15, 12 },
	{ 15, 12 },
	{ 15, 12 },
	{ 15, 13 },
	{ 13, 17 },
	{ 15, 14 },
	{ 15, 14 },
	{ 16, 12 },
	{ 16, 12 },
	{ 16, 13 },
	{ 16, 13 },
	{ 16, 14 },
	{ 16, 14 },
	{ 16, 14 },
	{ 15, 17 },
	{ 17, 13 },
	{ 17, 13 },
	{ 17, 14 },
	{ 16, 16 },
	{ 17, 15 },
	{ 17, 15 },
	{ 17, 15 },
	{ 18, 14 },
	{ 18, 14 },
	{ 18, 14 },
	{ 18, 15 },
	{ 17, 17 },
	{ 18, 16 },
	{ 18, 16 },
	{ 16, 20 },
	{ 19, 15 },
	{ 19, 15 },
	{ 19, 15 },
	{ 19, 16 },
	{ 19, 16 },
	{ 19, 16 },
	{ 19, 17 },
	{ 17, 21 },
	{ 19, 18 },
	{ 19, 18 },
	{ 20, 16 },
	{ 20, 16 },
	{ 20, 17 },
	{ 20, 17 },
	{ 20, 18 },
	{ 20, 18 },
	{ 20, 18 },
	{ 19, 21 },
	{ 21, 17 },
	{ 21, 17 },
	{ 21, 18 },
	{ 20, 20 },
	{ 21, 19 },
	{ 21, 19 },
	{ 21, 19 },
	{ 22, 18 },
	{ 22, 18 },
	{ 22, 18 },
	{ 22, 19 },
	{ 21, 21 },
	{ 22, 20 },
	{ 22, 20 },
	{ 20, 24 },
	{ 23, 19 },
	{ 23, 19 },
	{ 23, 19 },
	{ 23, 20 },
	{ 23, 20 },
	{ 23, 20 },
	{ 23, 21 },
	{ 21, 25 },
	{ 23, 22 },
	{ 23, 22 },
	{ 24, 20 },
	{ 24, 20 },
	{ 24, 21 },
	{ 24, 21 },
	{ 24, 22 },
	{ 24, 22 },
	{ 24, 22 },
	{ 23, 25 },
	{ 25, 21 },
	{ 25, 21 },
	{ 25, 22 },
	{ 24, 24 },
	{ 25, 23 },
	{ 25, 23 },
	{ 25, 23 },
	{ 26, 22 },
	{ 26, 22 },
	{ 26, 22 },
	{ 26, 23 },
	{ 25, 25 },
	{ 26, 24 },
	{ 26, 24 },
	{ 24, 28 },
	{ 27, 23 },
	{ 27, 23 },
	{ 27, 23 },
	{ 27, 24 },
	{ 27, 24 },
	{ 27, 24 },
	{ 27, 25 },
	{ 25, 29 },
	{ 27, 26 },
	{ 27, 26 },
	{ 28, 24 },
	{ 28, 24 },
	{ 28, 25 },
	{ 28, 25 },
	{ 28, 26 },
	{ 28, 26 },
	{ 28, 26 },
	{ 27, 29 },
	{ 29, 25 },
	{ 29, 25 },
	{ 29, 26 },
	{ 28, 28 },
	{ 29, 27 },
	{ 29, 27 },
	{ 29, 27 },
	{ 30, 26 },
	{ 30, 26 },
	{ 30, 26 },
	{ 30, 27 },
	{ 29, 29 },
	{ 30, 28 },
	{ 30, 28 },
	{ 30, 28 },
	{ 31, 27 },
	{ 31, 27 },
	{ 31, 27 },
	{ 31, 28 },
	{ 31, 28 },
	{ 31, 28 },
	{ 31, 29 },
	{ 31, 29 },
	{ 31, 30 },
	{ 31, 30 },
	{ 31, 30 },
	{ 31, 31 },
	{ 31, 31 },
};

static unsigned char stb__OMatch6[256][2] = {
	{ 0, 0 },
	{ 0, 1 },
	{ 1, 0 },
	{ 1, 0 },
	{ 1, 1 },
	{ 2, 0 },
	{ 2, 1 },
	{ 3, 0 },
	{ 3, 0 },
	{ 3, 1 },
	{ 4, 0 },
	{ 4, 0 },
	{ 4, 1 },
	{ 5, 0 },
	{ 5, 1 },
	{ 6, 0 },
	{ 6, 0 },
	{ 6, 1 },
	{ 7, 0 },
	{ 7, 0 },
	{ 7, 1 },
	{ 8, 0 },
	{ 8, 1 },
	{ 8, 1 },
	{ 8, 2 },
	{ 9, 1 },
	{ 9, 2 },
	{ 9, 2 },
	{ 9, 3 },
	{ 10, 2 },
	{ 10, 3 },
	{ 10, 3 },
	{ 10, 4 },
	{ 11, 3 },
	{ 11, 4 },
	{ 11, 4 },
	{ 11, 5 },
	{ 12, 4 },
	{ 12, 5 },
	{ 12, 5 },
	{ 12, 6 },
	{ 13, 5 },
	{ 13, 6 },
	{ 8, 16 },
	{ 13, 7 },
	{ 14, 6 },
	{ 14, 7 },
	{ 9, 17 },
	{ 14, 8 },
	{ 15, 7 },
	{ 15, 8 },
	{ 11, 16 },
	{ 15, 9 },
	{ 15, 10 },
	{ 16, 8 },
	{ 16, 9 },
	{ 16, 10 },
	{ 15, 13 },
	{ 17, 9 },
	{ 17, 10 },
	{ 17, 11 },
	{ 15, 16 },
	{ 18, 10 },
	{ 18, 11 },
	{ 18, 12 },
	{ 16, 16 },
	{ 19, 11 },
	{ 19, 12 },
	{ 19, 13 },
	{ 17, 17 },
	{ 20, 12 },
	{ 20, 13 },
	{ 20, 14 },
	{ 19, 16 },
	{ 21, 13 },
	{ 21, 14 },
	{ 21, 15 },
	{ 20, 17 },
	{ 22, 14 },
	{ 22, 15 },
	{ 25, 10 },
	{ 22, 16 },
	{ 23, 15 },
	{ 23, 16 },
	{ 26, 11 },
	{ 23, 17 },
	{ 24, 16 },
	{ 24, 17 },
	{ 27, 12 },
	{ 24, 18 },
	{ 25, 17 },
	{ 25, 18 },
	{ 28, 13 },
	{ 25, 19 },
	{ 26, 18 },
	{ 26, 19 },
	{ 29, 14 },
	{ 26, 20 },
	{ 27, 19 },
	{ 27, 20 },
	{ 30, 15 },
	{ 27, 21 },
	{ 28, 20 },
	{ 28, 21 },
	{ 28, 21 },
	{ 28, 22 },
	{ 29, 21 },
	{ 29, 22 },
	{ 24, 32 },
	{ 29, 23 },
	{ 30, 22 },
	{ 30, 23 },
	{ 25, 33 },
	{ 30, 24 },
	{ 31, 23 },
	{ 31, 24 },
	{ 27, 32 },
	{ 31, 25 },
	{ 31, 26 },
	{ 32, 24 },
	{ 32, 25 },
	{ 32, 26 },
	{ 31, 29 },
	{ 33, 25 },
	{ 33, 26 },
	{ 33, 27 },
	{ 31, 32 },
	{ 34, 26 },
	{ 34, 27 },
	{ 34, 28 },
	{ 32, 32 },
	{ 35, 27 },
	{ 35, 28 },
	{ 35, 29 },
	{ 33, 33 },
	{ 36, 28 },
	{ 36, 29 },
	{ 36, 30 },
	{ 35, 32 },
	{ 37, 29 },
	{ 37, 30 },
	{ 37, 31 },
	{ 36, 33 },
	{ 38, 30 },
	{ 38, 31 },
	{ 41, 26 },
	{ 38, 32 },
	{ 39, 31 },
	{ 39, 32 },
	{ 42, 27 },
	{ 39, 33 },
	{ 40, 32 },
	{ 40, 33 },
	{ 43, 28 },
	{ 40, 34 },
	{ 41, 33 },
	{ 41, 34 },
	{ 44, 29 },
	{ 41, 35 },
	{ 42, 34 },
	{ 42, 35 },
	{ 45, 30 },
	{ 42, 36 },
	{ 43, 35 },
	{ 43, 36 },
	{ 46, 31 },
	{ 43, 37 },
	{ 44, 36 },
	{ 44, 37 },
	{ 44, 37 },
	{ 44, 38 },
	{ 45, 37 },
	{ 45, 38 },
	{ 40, 48 },
	{ 45, 39 },
	{ 46, 38 },
	{ 46, 39 },
	{ 41, 49 },
	{ 46, 40 },
	{ 47, 39 },
	{ 47, 40 },
	{ 43, 48 },
	{ 47, 41 },
	{ 47, 42 },
	{ 48, 40 },
	{ 48, 41 },
	{ 48, 42 },
	{ 47, 45 },
	{ 49, 41 },
	{ 49, 42 },
	{ 49, 43 },
	{ 47, 48 },
	{ 50, 42 },
	{ 50, 43 },
	{ 50, 44 },
	{ 48, 48 },
	{ 51, 43 },
	{ 51, 44 },
	{ 51, 45 },
	{ 49, 49 },
	{ 52, 44 },
	{ 52, 45 },
	{ 52, 46 },
	{ 51, 48 },
	{ 53, 45 },
	{ 53, 46 },
	{ 53, 47 },
	{ 52, 49 },
	{ 54, 46 },
	{ 54, 47 },
	{ 57, 42 },
	{ 54, 48 },
	{ 55, 47 },
	{ 55, 48 },
	{ 58, 43 },
	{ 55, 49 },
	{ 56, 48 },
	{ 56, 49 },
	{ 59, 44 },
	{ 56, 50 },
	{ 57, 49 },
	{ 57, 50 },
	{ 60, 45 },
	{ 57, 51 },
	{ 58, 50 },
	{ 58, 51 },
	{ 61, 46 },
	{ 58, 52 },
	{ 59, 51 },
	{ 59, 52 },
	{ 62, 47 },
	{ 59, 53 },
	{ 60, 52 },
	{ 60, 53 },
	{ 60, 53 },
	{ 60, 54 },
	{ 61, 53 },
	{ 61, 54 },
	{ 61, 54 },
	{ 61, 55 },
	{ 62, 54 },
	{ 62, 55 },
	{ 62, 55 },
	{ 62, 56 },
	{ 63, 55 },
	{ 63, 56 },
	{ 63, 56 },
	{ 63, 57 },
	{ 63, 58 },
	{ 63, 59 },
	{ 63, 59 },
	{ 63, 60 },
	{ 63, 61 },
	{ 63, 62 },
	{ 63, 62 },
	{ 63, 63 },
};

class RDShaderFile;
class RenderingDevice;
class RenderingContextDriver;

enum BetsyFormat
{
	BETSY_FORMAT_BC1,
	BETSY_FORMAT_BC1_DITHER,
	BETSY_FORMAT_BC3,
	BETSY_FORMAT_BC4_SIGNED,
	BETSY_FORMAT_BC4_UNSIGNED,
	BETSY_FORMAT_BC5_SIGNED,
	BETSY_FORMAT_BC5_UNSIGNED,
	BETSY_FORMAT_BC6_SIGNED,
	BETSY_FORMAT_BC6_UNSIGNED,
	BETSY_FORMAT_MAX,
};

enum BetsyShaderType
{
	BETSY_SHADER_BC1_STANDARD,
	BETSY_SHADER_BC1_DITHER,
	BETSY_SHADER_BC4_SIGNED,
	BETSY_SHADER_BC4_UNSIGNED,
	BETSY_SHADER_BC6_SIGNED,
	BETSY_SHADER_BC6_UNSIGNED,
	BETSY_SHADER_ALPHA_STITCH,
	BETSY_SHADER_RGB_TO_RGBA_FLOAT,
	BETSY_SHADER_RGB_TO_RGBA_HALF,
	BETSY_SHADER_RGB_TO_RGBA_UNORM8,
	BETSY_SHADER_RGB_TO_RGBA_UNORM16,
	BETSY_SHADER_MAX,
};





void free_device();

Error _betsy_compress_bptc(
	Image* r_img, Image::UsedChannels p_channels, Image::BPTCFormat p_bptc_format);
Error _betsy_compress_s3tc(Image* r_img, Image::UsedChannels p_channels);

Error _betsy_compress_bptc(
	Image* r_img, Image::UsedChannels p_channels, Image::BPTCFormat p_bptc_format)
{
	(void)p_channels;
	(void)p_bptc_format;
	Image::Format format = r_img->get_format();
	return (format >= Image::FORMAT_RF && format <= Image::FORMAT_RGBE9995) ? OK : ERR_UNAVAILABLE;
}

Error _betsy_compress_s3tc(Image* r_img, Image::UsedChannels p_channels)
{
	(void)r_img;
	switch (p_channels) {
	case Image::USED_CHANNELS_RGB:
	case Image::USED_CHANNELS_L:
	case Image::USED_CHANNELS_RGBA:
	case Image::USED_CHANNELS_LA:
	case Image::USED_CHANNELS_R:
	case Image::USED_CHANNELS_RG:
		return OK;
	default:
		return ERR_UNAVAILABLE;
	}
}

void free_device() {}

void initialize_betsy_module(ModuleInitializationLevel p_level) {
	if (p_level != MODULE_INITIALIZATION_LEVEL_SCENE) {
		return;
	}

	Image::_image_compress_bptc_rd_func = _betsy_compress_bptc;
	Image::_image_compress_bc_rd_func = _betsy_compress_s3tc;
}

void uninitialize_betsy_module(ModuleInitializationLevel p_level) {
	if (p_level != MODULE_INITIALIZATION_LEVEL_SCENE) {
		return;
	}

	free_device();
}
#endif // defined(MODULE_BETSY_ENABLED)

#ifndef _3D_DISABLED
#if defined(MODULE_GLTF_ENABLED)
void uninitialize_gltf_module(ModuleInitializationLevel p_level) {}
void initialize_gltf_module(ModuleInitializationLevel p_level) {}
#endif // defined(MODULE_GLTF_ENABLED)

#if defined(MODULE_FBX_ENABLED)
void uninitialize_fbx_module(ModuleInitializationLevel p_level) {}

void initialize_fbx_module(ModuleInitializationLevel p_level) {}
#endif // defined(MODULE_FBX_ENABLED)
#endif // _3D_DISABLED

// ---------------------------------------------------------------------------
// EditorPaths
// ---------------------------------------------------------------------------

#ifdef TOOLS_ENABLED

bool EditorPaths::are_paths_valid() { return _initialized ? paths_valid : false; }

String EditorPaths::get_data_dir() { return _initialized ? data_dir : String(); }

String EditorPaths::get_config_dir() { return _initialized ? config_dir : String(); }

String EditorPaths::get_cache_dir() { return _initialized ? cache_dir : String(); }

String EditorPaths::get_temp_dir() { return _initialized ? temp_dir : String(); }

String EditorPaths::get_project_data_dir() { return _initialized ? project_data_dir : String(); }

bool EditorPaths::is_self_contained() { return _initialized ? self_contained : false; }

String EditorPaths::get_self_contained_file()
{
	return _initialized ? self_contained_file : String();
}

String EditorPaths::get_export_templates_dir()
{
	ERR_FAIL_COND_V(!_initialized, String());
	return get_data_dir().path_join(export_templates_folder);
}

String EditorPaths::get_debug_keystore_path()
{
#ifdef ANDROID_ENABLED
	return "assets://keystores/debug.keystore";
#else
	return get_data_dir().path_join("keystores/debug.keystore");
#endif
}

// This returns paths like "res://.godot/editor".
String EditorPaths::get_project_settings_dir()
{
	return get_project_data_dir().path_join("editor");
}

String EditorPaths::get_text_editor_themes_dir()
{
	ERR_FAIL_COND_V(!_initialized, String());
	return get_config_dir().path_join(text_editor_themes_folder);
}

String EditorPaths::get_script_templates_dir()
{
	ERR_FAIL_COND_V(!_initialized, String());
	return get_config_dir().path_join(script_templates_folder);
}

String EditorPaths::get_feature_profiles_dir()
{
	ERR_FAIL_COND_V(!_initialized, String());
	return get_config_dir().path_join(feature_profiles_folder);
}

void EditorPaths::finalize()
{
	if (!_initialized) {
		return;
	}
	paths_valid = false;
	self_contained = false;
	data_dir = String();
	config_dir = String();
	cache_dir = String();
	temp_dir = String();
	project_data_dir = String();
	self_contained_file = String();
	export_templates_folder = String();
	text_editor_themes_folder = String();
	script_templates_folder = String();
	feature_profiles_folder = String();
	_initialized = false;
}

void EditorPaths::initialize()
{
	ERR_FAIL_COND(_initialized);
	_initialized = true;
	paths_valid = false;
	self_contained = false;
	export_templates_folder = "export_templates";
	text_editor_themes_folder = "text_editor_themes";
	script_templates_folder = "script_templates";
	feature_profiles_folder = "feature_profiles";

	project_data_dir = ProjectSettings::get_project_data_path();

	// Self-contained mode if a `._sc_` or `_sc_` file is present in executable dir.
	String exe_path = OS::get_executable_path().get_base_dir();
	Ref<DirAccess> d = DirAccess::create_for_path(exe_path);
	if (d->file_exists(exe_path + "/._sc_")) {
		self_contained = true;
		self_contained_file = exe_path + "/._sc_";
	}
	else if (d->file_exists(exe_path + "/_sc_")) {
		self_contained = true;
		self_contained_file = exe_path + "/_sc_";
	}

	// On macOS, look outside .app bundle, since .app bundle is read-only.
	// Note: This will not work if Gatekeeper path randomization is active.
	if (OS::has_feature("macos") && exe_path.ends_with("MacOS") &&
		exe_path.path_join("..").simplify_path().ends_with("Contents")) {
		exe_path = exe_path.path_join("../../..").simplify_path();
		d = DirAccess::create_for_path(exe_path);
		if (d->file_exists(exe_path + "/._sc_")) {
			self_contained = true;
			self_contained_file = exe_path + "/._sc_";
		}
		else if (d->file_exists(exe_path + "/_sc_")) {
			self_contained = true;
			self_contained_file = exe_path + "/_sc_";
		}
	}

	String data_path;
	String config_path;
	String cache_path;

	if (self_contained) {
		// editor is self contained, all in same folder
		data_path = exe_path;
		data_dir = data_path.path_join("editor_data");
		config_path = exe_path;
		config_dir = data_dir;
		cache_path = exe_path;
		cache_dir = data_dir.path_join("cache");
		temp_dir = data_dir.path_join("temp");
	}
	else {
		// Typically XDG_DATA_HOME or %APPDATA%.
		data_path = OS::get_data_path();
		data_dir = data_path.path_join(OS::get_godot_dir_name());
		// Can be different from data_path e.g. on Linux or macOS.
		config_path = OS::get_config_path();
		config_dir = config_path.path_join(OS::get_godot_dir_name());
		// Can be different from above paths, otherwise a subfolder of data_dir.
		cache_path = OS::get_cache_path();
		if (cache_path == data_path) {
			cache_dir = data_dir.path_join("cache");
		}
		else {
			cache_dir = cache_path.path_join(OS::get_godot_dir_name());
		}
		temp_dir = OS::get_temp_path();
	}

	paths_valid =
		(!data_path.is_empty() && !config_path.is_empty() && !cache_path.is_empty());
	ERR_FAIL_COND_MSG(!paths_valid, "Editor data, config, or cache paths are invalid.");

	// Validate or create each dir and its relevant subdirectories.

	Ref<DirAccess> dir = DirAccess::create(DirAccess::ACCESS_FILESYSTEM);

	// Data dir.
	{
		if (dir->change_dir(data_dir) != OK) {
			dir->make_dir_recursive(data_dir);
			if (dir->change_dir(data_dir) != OK) {
				ERR_PRINT("Could not create editor data directory: " + data_dir);
				paths_valid = false;
			}
		}

		if (!dir->dir_exists(export_templates_folder)) {
			dir->make_dir(export_templates_folder);
		}
	}

	// Config dir.
	{
		if (dir->change_dir(config_dir) != OK) {
			dir->make_dir_recursive(config_dir);
			if (dir->change_dir(config_dir) != OK) {
				ERR_PRINT("Could not create editor config directory: " + config_dir);
				paths_valid = false;
			}
		}

		if (!dir->dir_exists(text_editor_themes_folder)) {
			dir->make_dir(text_editor_themes_folder);
		}
		if (!dir->dir_exists(script_templates_folder)) {
			dir->make_dir(script_templates_folder);
		}
		if (!dir->dir_exists(feature_profiles_folder)) {
			dir->make_dir(feature_profiles_folder);
		}
	}

	// Cache dir.
	{
		if (dir->change_dir(cache_dir) != OK) {
			dir->make_dir_recursive(cache_dir);
			if (dir->change_dir(cache_dir) != OK) {
				ERR_PRINT("Could not create editor cache directory: " + cache_dir);
				paths_valid = false;
			}
		}
	}

	// Temporary dir.
	{
		if (dir->change_dir(temp_dir) != OK) {
			dir->make_dir_recursive(temp_dir);
			if (dir->change_dir(temp_dir) != OK) {
				ERR_PRINT("Could not create editor temporary directory: " + temp_dir);
				paths_valid = false;
			}
		}
	}

	// Validate or create project-specific editor data dir,
	// including shader cache subdir.
	if (Engine::is_project_manager_hint() ||
		(OS::_cmdline_tool && !ProjectSettings::is_project_loaded())) {
		// Nothing to create, use shared editor data dir for shader cache.
		Engine::set_shader_cache_path(data_dir);
	}
	else {
		Ref<DirAccess> dir_res = DirAccess::create(DirAccess::ACCESS_RESOURCES);
		if (dir_res->change_dir(project_data_dir) != OK) {
			dir_res->make_dir_recursive(project_data_dir);
			if (dir_res->change_dir(project_data_dir) != OK) {
				ERR_PRINT("Could not create project data directory (" + project_data_dir +
						  ") in: " + dir_res->get_current_dir());
				paths_valid = false;
			}
		}

		// Check that the project data directory `.gdignore` file exists.
		String project_data_gdignore_file_path = project_data_dir.path_join(".gdignore");
		if (!FileAccess::exists(project_data_gdignore_file_path)) {
			// Add an empty .gdignore file to avoid scan.
			Ref<FileAccess> f =
				FileAccess::open(project_data_gdignore_file_path, FileAccess::WRITE);
			if (f.is_valid()) {
				f->store_line("");
			}
			else {
				ERR_PRINT("Failed to create file " + project_data_gdignore_file_path.quote() + ".");
			}
		}

		Engine::set_shader_cache_path(project_data_dir);

		// Editor metadata dir.
		if (!dir_res->dir_exists("editor")) {
			dir_res->make_dir("editor");
		}
		// Imported assets dir.
		String imported_files_path = ProjectSettings::get_imported_files_path();
		if (!dir_res->dir_exists(imported_files_path)) {
			dir_res->make_dir(imported_files_path);
		}
	}
}

#endif // TOOLS_ENABLED

