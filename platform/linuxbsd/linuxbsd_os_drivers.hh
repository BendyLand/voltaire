/**************************************************************************/
/*  linuxbsd_os_drivers.hh                                                */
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
#ifndef PLATFORM_LINUXBSD_OS_DRIVERS_HH
#define PLATFORM_LINUXBSD_OS_DRIVERS_HH

#include "drivers/gles3/gles3_rasterizer.hh"
#include "drivers/vulkan/rendering_context_vulkan.hh"
#include "drivers/unix_and_audio_drivers.hh"

#ifndef VOLTAIRE_GAME_MODULE
#if defined(LINUXBSD_ENABLED)

class JoypadSDL;

#ifdef FONTCONFIG_ENABLED
typedef struct _FcConfig FcConfig;
typedef struct _FcObjectSet FcObjectSet;
#endif

class OS_LinuxBSD final
{
public:
	OS_LinuxBSD() = delete;
	~OS_LinuxBSD() = delete;
	OS_LinuxBSD(const OS_LinuxBSD&) = delete;
	OS_LinuxBSD& operator=(const OS_LinuxBSD&) = delete;

private:
#ifdef FONTCONFIG_ENABLED
	static inline bool font_config_initialized = false;
	static inline FcConfig* config = nullptr;
	static inline FcObjectSet* object_set = nullptr;

	static int _weight_to_fc(int p_weight);
	static int _stretch_to_fc(int p_stretch);
#endif

#ifdef SDL_ENABLED
	static inline JoypadSDL* joypad_sdl = nullptr;
#endif

#ifdef ALSA_ENABLED
	static inline AudioDriverALSA driver_alsa;
#endif

#ifdef PULSEAUDIO_ENABLED
	static inline AudioDriverPulseAudio driver_pulseaudio;
#endif

	static inline CrashHandler crash_handler;

	static String get_systemd_os_release_info_value(const String& key);

	static Vector<String> lspci_device_filter(Vector<String> vendor_device_id_mapping,
		String class_suffix, String check_column, String whitelist);
	static Vector<String> lspci_get_device_value(
		Vector<String> vendor_device_id_mapping, String check_column, String blacklist);

	static inline String system_dir_desktop_cache;

public:
	static void initialize();
	static void initialize_core();
	static void finalize();
	static void finalize_core();

	static void initialize_joypads();

	static void delete_main_loop();

	static String get_identifier();
	static String get_name();
	static String get_distribution_name();
	static String get_version();

	static Vector<String> get_video_adapter_driver_info();

	static uint64_t get_embedded_pck_offset();

	static Vector<String> get_system_fonts();
	static String get_system_font_path(const String& p_font_name, int p_weight = 400,
		int p_stretch = 100, bool p_italic = false);
	static Vector<String> get_system_font_path_for_text(const String& p_font_name,
		const String& p_text, const String& p_locale = String(), const String& p_script = String(),
		int p_weight = 400, int p_stretch = 100, bool p_italic = false);

	static String get_config_path();
	static String get_data_path();
	static String get_cache_path();

	static String get_system_dir(OS::SystemDir p_dir, bool p_shared_storage = true);

	static Error shell_open(const String& p_uri);

	static String get_unique_id();
	static String get_processor_name();

	static bool is_sandboxed();

	static void alert(const String& p_alert, const String& p_title = "ALERT!");

	static bool _check_internal_feature_support(const String& p_feature);

	static void run();

	static void disable_crash_handler();
	static bool is_disable_crash_handler();

	static Error move_to_trash(const String& p_path);

	static String get_system_ca_certificates();

#ifdef TOOLS_ENABLED
	static bool _test_create_rendering_device_and_gl(const String& p_display_driver);
	static bool _test_create_rendering_device(const String& p_display_driver);
#endif
};

#ifdef DBUS_ENABLED


class FreeDesktopAtSPIMonitor {
private:
	Thread thread;

	SafeFlag exit_thread;
	SafeFlag ac_enabled;
	SafeFlag sr_enabled;
	SafeFlag supported;

	static void monitor_thread_func(void *p_userdata);

public:
	FreeDesktopAtSPIMonitor();
	~FreeDesktopAtSPIMonitor();

	bool is_supported() { return supported.is_set(); }
	bool is_active() { return sr_enabled.is_set() && ac_enabled.is_set(); }
};

#endif // DBUS_ENABLED

#ifdef DBUS_ENABLED



struct DBusMessage;
struct DBusConnection;
struct DBusMessageIter;

class FreeDesktopPortalDesktop
{
private:
	bool unsupported = false;

	enum ReadVariantType
	{
		VAR_TYPE_UINT32, // u
		VAR_TYPE_BOOL,	 // b
		VAR_TYPE_COLOR,	 // (ddd)
	};

	static bool try_parse_variant(
		DBusMessage* p_reply_message, ReadVariantType p_type, void* r_value);
	// Read a setting from org.freekdesktop.portal.Settings
	bool read_setting(
		const char* p_namespace, const char* p_key, ReadVariantType p_type, void* r_value);

	static void append_dbus_string(DBusMessageIter* p_iter, const String& p_string);
	static void append_dbus_dict_string(DBusMessageIter* p_iter, const String& p_key,
		const String& p_value, bool p_as_byte_array = false);
	static void append_dbus_dict_bool(DBusMessageIter* p_iter, const String& p_key, bool p_value);

	static Error make_request_token(String& r_token);
	bool send_request(DBusMessage* p_message, const String& r_token, String& r_response_path,
		String& r_response_filter);


	using FileDialogData = FlatTuple<Vector<String>, HashMap<String, String>, DisplayServerEnums::WindowID, String, String, bool>;

	Mutex file_dialog_mutex;
	Vector<FileDialogData> file_dialogs;
	Thread monitor_thread;
	SafeFlag monitor_thread_abort;
	DBusConnection* monitor_connection = nullptr;

	String theme_path;
	void _system_theme_changed_callback();
	bool _is_interface_supported(const char* p_iface, uint32_t p_minimum_version);

	Mutex inhibit_mutex;
	String inhibit_path;
	String inhibit_filter;

	static void _thread_monitor(void* p_ud);

public:
	FreeDesktopPortalDesktop();
	~FreeDesktopPortalDesktop();

	bool is_supported() { return !unsupported; }

	bool is_file_chooser_supported();
	bool is_settings_supported();
	bool is_screenshot_supported();
	bool is_inhibit_supported();

	void process_callbacks();

	// org.freedesktop.portal.Settings methods.

	// Retrieve the system's preferred color scheme.
	// 0: No preference or unknown.
	// 1: Prefer dark appearance.
	// 2: Prefer light appearance.
	uint32_t get_appearance_color_scheme();
	Color get_appearance_accent_color();

	// Retrieve high-contrast setting.
	// -1: Unknown.
	// 0: Disabled.
	// 1: Enabled.
	uint32_t get_high_contrast();

	// org.freedesktop.portal.Inhibit methods.
	bool inhibit(const String& p_xid);
	void uninhibit();
};

#endif // DBUS_ENABLED

#ifdef DBUS_ENABLED

#include <cstdint>


#endif // DBUS_ENABLED


#ifdef SOWRAP_ENABLED
#ifndef DYLIBLOAD_WRAPPER_SPEECHD
#define DYLIBLOAD_WRAPPER_SPEECHD
// This file is generated. Do not edit!
// see https://github.com/hpvb/dynload-wrapper for details
// generated by generate-wrapper.py 0.3 on 2023-01-12 10:07:46
// flags: generate-wrapper.py --include ./thirdparty/linuxbsd_headers/speechd/libspeechd.h --sys-include "thirdparty/linuxbsd_headers/speechd/libspeechd.h" --soname libspeechd.so.2 --init-name speechd --omit-prefix spd_get_client_list --output-header ./platform/linuxbsd/speechd-so_wrap.h --output-implementation ./platform/linuxbsd/speechd-so_wrap.c
//
#include <stdint.h>

#define SPDConnectionAddress__free SPDConnectionAddress__free_dylibloader_orig_speechd
#define spd_get_default_address spd_get_default_address_dylibloader_orig_speechd
#define spd_open spd_open_dylibloader_orig_speechd
#define spd_open2 spd_open2_dylibloader_orig_speechd
#define spd_close spd_close_dylibloader_orig_speechd
#define spd_say spd_say_dylibloader_orig_speechd
#define spd_sayf spd_sayf_dylibloader_orig_speechd
#define spd_stop spd_stop_dylibloader_orig_speechd
#define spd_stop_all spd_stop_all_dylibloader_orig_speechd
#define spd_stop_uid spd_stop_uid_dylibloader_orig_speechd
#define spd_cancel spd_cancel_dylibloader_orig_speechd
#define spd_cancel_all spd_cancel_all_dylibloader_orig_speechd
#define spd_cancel_uid spd_cancel_uid_dylibloader_orig_speechd
#define spd_pause spd_pause_dylibloader_orig_speechd
#define spd_pause_all spd_pause_all_dylibloader_orig_speechd
#define spd_pause_uid spd_pause_uid_dylibloader_orig_speechd
#define spd_resume spd_resume_dylibloader_orig_speechd
#define spd_resume_all spd_resume_all_dylibloader_orig_speechd
#define spd_resume_uid spd_resume_uid_dylibloader_orig_speechd
#define spd_key spd_key_dylibloader_orig_speechd
#define spd_char spd_char_dylibloader_orig_speechd
#define spd_wchar spd_wchar_dylibloader_orig_speechd
#define spd_sound_icon spd_sound_icon_dylibloader_orig_speechd
#define spd_set_voice_type spd_set_voice_type_dylibloader_orig_speechd
#define spd_set_voice_type_all spd_set_voice_type_all_dylibloader_orig_speechd
#define spd_set_voice_type_uid spd_set_voice_type_uid_dylibloader_orig_speechd
#define spd_get_voice_type spd_get_voice_type_dylibloader_orig_speechd
#define spd_set_synthesis_voice spd_set_synthesis_voice_dylibloader_orig_speechd
#define spd_set_synthesis_voice_all spd_set_synthesis_voice_all_dylibloader_orig_speechd
#define spd_set_synthesis_voice_uid spd_set_synthesis_voice_uid_dylibloader_orig_speechd
#define spd_set_data_mode spd_set_data_mode_dylibloader_orig_speechd
#define spd_set_notification_on spd_set_notification_on_dylibloader_orig_speechd
#define spd_set_notification_off spd_set_notification_off_dylibloader_orig_speechd
#define spd_set_notification spd_set_notification_dylibloader_orig_speechd
#define spd_set_voice_rate spd_set_voice_rate_dylibloader_orig_speechd
#define spd_set_voice_rate_all spd_set_voice_rate_all_dylibloader_orig_speechd
#define spd_set_voice_rate_uid spd_set_voice_rate_uid_dylibloader_orig_speechd
#define spd_get_voice_rate spd_get_voice_rate_dylibloader_orig_speechd
#define spd_set_voice_pitch spd_set_voice_pitch_dylibloader_orig_speechd
#define spd_set_voice_pitch_all spd_set_voice_pitch_all_dylibloader_orig_speechd
#define spd_set_voice_pitch_uid spd_set_voice_pitch_uid_dylibloader_orig_speechd
#define spd_get_voice_pitch spd_get_voice_pitch_dylibloader_orig_speechd
#define spd_set_volume spd_set_volume_dylibloader_orig_speechd
#define spd_set_volume_all spd_set_volume_all_dylibloader_orig_speechd
#define spd_set_volume_uid spd_set_volume_uid_dylibloader_orig_speechd
#define spd_get_volume spd_get_volume_dylibloader_orig_speechd
#define spd_set_punctuation spd_set_punctuation_dylibloader_orig_speechd
#define spd_set_punctuation_all spd_set_punctuation_all_dylibloader_orig_speechd
#define spd_set_punctuation_uid spd_set_punctuation_uid_dylibloader_orig_speechd
#define spd_set_capital_letters spd_set_capital_letters_dylibloader_orig_speechd
#define spd_set_capital_letters_all spd_set_capital_letters_all_dylibloader_orig_speechd
#define spd_set_capital_letters_uid spd_set_capital_letters_uid_dylibloader_orig_speechd
#define spd_set_spelling spd_set_spelling_dylibloader_orig_speechd
#define spd_set_spelling_all spd_set_spelling_all_dylibloader_orig_speechd
#define spd_set_spelling_uid spd_set_spelling_uid_dylibloader_orig_speechd
#define spd_set_language spd_set_language_dylibloader_orig_speechd
#define spd_set_language_all spd_set_language_all_dylibloader_orig_speechd
#define spd_set_language_uid spd_set_language_uid_dylibloader_orig_speechd
#define spd_get_language spd_get_language_dylibloader_orig_speechd
#define spd_set_output_module spd_set_output_module_dylibloader_orig_speechd
#define spd_set_output_module_all spd_set_output_module_all_dylibloader_orig_speechd
#define spd_set_output_module_uid spd_set_output_module_uid_dylibloader_orig_speechd
#define spd_get_message_list_fd spd_get_message_list_fd_dylibloader_orig_speechd
#define spd_list_modules spd_list_modules_dylibloader_orig_speechd
#define free_spd_modules free_spd_modules_dylibloader_orig_speechd
#define spd_get_output_module spd_get_output_module_dylibloader_orig_speechd
#define spd_list_voices spd_list_voices_dylibloader_orig_speechd
#define spd_list_synthesis_voices spd_list_synthesis_voices_dylibloader_orig_speechd
#define free_spd_voices free_spd_voices_dylibloader_orig_speechd
#define spd_execute_command_with_list_reply spd_execute_command_with_list_reply_dylibloader_orig_speechd
#define spd_execute_command spd_execute_command_dylibloader_orig_speechd
#define spd_execute_command_with_reply spd_execute_command_with_reply_dylibloader_orig_speechd
#define spd_execute_command_wo_mutex spd_execute_command_wo_mutex_dylibloader_orig_speechd
#define spd_send_data spd_send_data_dylibloader_orig_speechd
#define spd_send_data_wo_mutex spd_send_data_wo_mutex_dylibloader_orig_speechd
#include <thirdparty/linuxbsd_headers/speechd/libspeechd.h> // IWYU pragma: export.
#undef SPDConnectionAddress__free
#undef spd_get_default_address
#undef spd_open
#undef spd_open2
#undef spd_close
#undef spd_say
#undef spd_sayf
#undef spd_stop
#undef spd_stop_all
#undef spd_stop_uid
#undef spd_cancel
#undef spd_cancel_all
#undef spd_cancel_uid
#undef spd_pause
#undef spd_pause_all
#undef spd_pause_uid
#undef spd_resume
#undef spd_resume_all
#undef spd_resume_uid
#undef spd_key
#undef spd_char
#undef spd_wchar
#undef spd_sound_icon
#undef spd_set_voice_type
#undef spd_set_voice_type_all
#undef spd_set_voice_type_uid
#undef spd_get_voice_type
#undef spd_set_synthesis_voice
#undef spd_set_synthesis_voice_all
#undef spd_set_synthesis_voice_uid
#undef spd_set_data_mode
#undef spd_set_notification_on
#undef spd_set_notification_off
#undef spd_set_notification
#undef spd_set_voice_rate
#undef spd_set_voice_rate_all
#undef spd_set_voice_rate_uid
#undef spd_get_voice_rate
#undef spd_set_voice_pitch
#undef spd_set_voice_pitch_all
#undef spd_set_voice_pitch_uid
#undef spd_get_voice_pitch
#undef spd_set_volume
#undef spd_set_volume_all
#undef spd_set_volume_uid
#undef spd_get_volume
#undef spd_set_punctuation
#undef spd_set_punctuation_all
#undef spd_set_punctuation_uid
#undef spd_set_capital_letters
#undef spd_set_capital_letters_all
#undef spd_set_capital_letters_uid
#undef spd_set_spelling
#undef spd_set_spelling_all
#undef spd_set_spelling_uid
#undef spd_set_language
#undef spd_set_language_all
#undef spd_set_language_uid
#undef spd_get_language
#undef spd_set_output_module
#undef spd_set_output_module_all
#undef spd_set_output_module_uid
#undef spd_get_message_list_fd
#undef spd_list_modules
#undef free_spd_modules
#undef spd_get_output_module
#undef spd_list_voices
#undef spd_list_synthesis_voices
#undef free_spd_voices
#undef spd_execute_command_with_list_reply
#undef spd_execute_command
#undef spd_execute_command_with_reply
#undef spd_execute_command_wo_mutex
#undef spd_send_data
#undef spd_send_data_wo_mutex
#ifdef __cplusplus
extern "C" {
#endif
#define SPDConnectionAddress__free SPDConnectionAddress__free_dylibloader_wrapper_speechd
#define spd_get_default_address spd_get_default_address_dylibloader_wrapper_speechd
#define spd_open spd_open_dylibloader_wrapper_speechd
#define spd_open2 spd_open2_dylibloader_wrapper_speechd
#define spd_close spd_close_dylibloader_wrapper_speechd
#define spd_say spd_say_dylibloader_wrapper_speechd
#define spd_sayf spd_sayf_dylibloader_wrapper_speechd
#define spd_stop spd_stop_dylibloader_wrapper_speechd
#define spd_stop_all spd_stop_all_dylibloader_wrapper_speechd
#define spd_stop_uid spd_stop_uid_dylibloader_wrapper_speechd
#define spd_cancel spd_cancel_dylibloader_wrapper_speechd
#define spd_cancel_all spd_cancel_all_dylibloader_wrapper_speechd
#define spd_cancel_uid spd_cancel_uid_dylibloader_wrapper_speechd
#define spd_pause spd_pause_dylibloader_wrapper_speechd
#define spd_pause_all spd_pause_all_dylibloader_wrapper_speechd
#define spd_pause_uid spd_pause_uid_dylibloader_wrapper_speechd
#define spd_resume spd_resume_dylibloader_wrapper_speechd
#define spd_resume_all spd_resume_all_dylibloader_wrapper_speechd
#define spd_resume_uid spd_resume_uid_dylibloader_wrapper_speechd
#define spd_key spd_key_dylibloader_wrapper_speechd
#define spd_char spd_char_dylibloader_wrapper_speechd
#define spd_wchar spd_wchar_dylibloader_wrapper_speechd
#define spd_sound_icon spd_sound_icon_dylibloader_wrapper_speechd
#define spd_set_voice_type spd_set_voice_type_dylibloader_wrapper_speechd
#define spd_set_voice_type_all spd_set_voice_type_all_dylibloader_wrapper_speechd
#define spd_set_voice_type_uid spd_set_voice_type_uid_dylibloader_wrapper_speechd
#define spd_get_voice_type spd_get_voice_type_dylibloader_wrapper_speechd
#define spd_set_synthesis_voice spd_set_synthesis_voice_dylibloader_wrapper_speechd
#define spd_set_synthesis_voice_all spd_set_synthesis_voice_all_dylibloader_wrapper_speechd
#define spd_set_synthesis_voice_uid spd_set_synthesis_voice_uid_dylibloader_wrapper_speechd
#define spd_set_data_mode spd_set_data_mode_dylibloader_wrapper_speechd
#define spd_set_notification_on spd_set_notification_on_dylibloader_wrapper_speechd
#define spd_set_notification_off spd_set_notification_off_dylibloader_wrapper_speechd
#define spd_set_notification spd_set_notification_dylibloader_wrapper_speechd
#define spd_set_voice_rate spd_set_voice_rate_dylibloader_wrapper_speechd
#define spd_set_voice_rate_all spd_set_voice_rate_all_dylibloader_wrapper_speechd
#define spd_set_voice_rate_uid spd_set_voice_rate_uid_dylibloader_wrapper_speechd
#define spd_get_voice_rate spd_get_voice_rate_dylibloader_wrapper_speechd
#define spd_set_voice_pitch spd_set_voice_pitch_dylibloader_wrapper_speechd
#define spd_set_voice_pitch_all spd_set_voice_pitch_all_dylibloader_wrapper_speechd
#define spd_set_voice_pitch_uid spd_set_voice_pitch_uid_dylibloader_wrapper_speechd
#define spd_get_voice_pitch spd_get_voice_pitch_dylibloader_wrapper_speechd
#define spd_set_volume spd_set_volume_dylibloader_wrapper_speechd
#define spd_set_volume_all spd_set_volume_all_dylibloader_wrapper_speechd
#define spd_set_volume_uid spd_set_volume_uid_dylibloader_wrapper_speechd
#define spd_get_volume spd_get_volume_dylibloader_wrapper_speechd
#define spd_set_punctuation spd_set_punctuation_dylibloader_wrapper_speechd
#define spd_set_punctuation_all spd_set_punctuation_all_dylibloader_wrapper_speechd
#define spd_set_punctuation_uid spd_set_punctuation_uid_dylibloader_wrapper_speechd
#define spd_set_capital_letters spd_set_capital_letters_dylibloader_wrapper_speechd
#define spd_set_capital_letters_all spd_set_capital_letters_all_dylibloader_wrapper_speechd
#define spd_set_capital_letters_uid spd_set_capital_letters_uid_dylibloader_wrapper_speechd
#define spd_set_spelling spd_set_spelling_dylibloader_wrapper_speechd
#define spd_set_spelling_all spd_set_spelling_all_dylibloader_wrapper_speechd
#define spd_set_spelling_uid spd_set_spelling_uid_dylibloader_wrapper_speechd
#define spd_set_language spd_set_language_dylibloader_wrapper_speechd
#define spd_set_language_all spd_set_language_all_dylibloader_wrapper_speechd
#define spd_set_language_uid spd_set_language_uid_dylibloader_wrapper_speechd
#define spd_get_language spd_get_language_dylibloader_wrapper_speechd
#define spd_set_output_module spd_set_output_module_dylibloader_wrapper_speechd
#define spd_set_output_module_all spd_set_output_module_all_dylibloader_wrapper_speechd
#define spd_set_output_module_uid spd_set_output_module_uid_dylibloader_wrapper_speechd
#define spd_get_message_list_fd spd_get_message_list_fd_dylibloader_wrapper_speechd
#define spd_list_modules spd_list_modules_dylibloader_wrapper_speechd
#define free_spd_modules free_spd_modules_dylibloader_wrapper_speechd
#define spd_get_output_module spd_get_output_module_dylibloader_wrapper_speechd
#define spd_list_voices spd_list_voices_dylibloader_wrapper_speechd
#define spd_list_synthesis_voices spd_list_synthesis_voices_dylibloader_wrapper_speechd
#define free_spd_voices free_spd_voices_dylibloader_wrapper_speechd
#define spd_execute_command_with_list_reply spd_execute_command_with_list_reply_dylibloader_wrapper_speechd
#define spd_execute_command spd_execute_command_dylibloader_wrapper_speechd
#define spd_execute_command_with_reply spd_execute_command_with_reply_dylibloader_wrapper_speechd
#define spd_execute_command_wo_mutex spd_execute_command_wo_mutex_dylibloader_wrapper_speechd
#define spd_send_data spd_send_data_dylibloader_wrapper_speechd
#define spd_send_data_wo_mutex spd_send_data_wo_mutex_dylibloader_wrapper_speechd
extern void (*SPDConnectionAddress__free_dylibloader_wrapper_speechd)( SPDConnectionAddress*);
extern SPDConnectionAddress* (*spd_get_default_address_dylibloader_wrapper_speechd)( char**);
extern SPDConnection* (*spd_open_dylibloader_wrapper_speechd)(const char*,const char*,const char*, SPDConnectionMode);
extern SPDConnection* (*spd_open2_dylibloader_wrapper_speechd)(const char*,const char*,const char*, SPDConnectionMode, SPDConnectionAddress*, int, char**);
extern void (*spd_close_dylibloader_wrapper_speechd)( SPDConnection*);
extern int (*spd_say_dylibloader_wrapper_speechd)( SPDConnection*, SPDPriority,const char*);
extern int (*spd_sayf_dylibloader_wrapper_speechd)( SPDConnection*, SPDPriority,const char*,...);
extern int (*spd_stop_dylibloader_wrapper_speechd)( SPDConnection*);
extern int (*spd_stop_all_dylibloader_wrapper_speechd)( SPDConnection*);
extern int (*spd_stop_uid_dylibloader_wrapper_speechd)( SPDConnection*, int);
extern int (*spd_cancel_dylibloader_wrapper_speechd)( SPDConnection*);
extern int (*spd_cancel_all_dylibloader_wrapper_speechd)( SPDConnection*);
extern int (*spd_cancel_uid_dylibloader_wrapper_speechd)( SPDConnection*, int);
extern int (*spd_pause_dylibloader_wrapper_speechd)( SPDConnection*);
extern int (*spd_pause_all_dylibloader_wrapper_speechd)( SPDConnection*);
extern int (*spd_pause_uid_dylibloader_wrapper_speechd)( SPDConnection*, int);
extern int (*spd_resume_dylibloader_wrapper_speechd)( SPDConnection*);
extern int (*spd_resume_all_dylibloader_wrapper_speechd)( SPDConnection*);
extern int (*spd_resume_uid_dylibloader_wrapper_speechd)( SPDConnection*, int);
extern int (*spd_key_dylibloader_wrapper_speechd)( SPDConnection*, SPDPriority,const char*);
extern int (*spd_char_dylibloader_wrapper_speechd)( SPDConnection*, SPDPriority,const char*);
extern int (*spd_wchar_dylibloader_wrapper_speechd)( SPDConnection*, SPDPriority, wchar_t);
extern int (*spd_sound_icon_dylibloader_wrapper_speechd)( SPDConnection*, SPDPriority,const char*);
extern int (*spd_set_voice_type_dylibloader_wrapper_speechd)( SPDConnection*, SPDVoiceType);
extern int (*spd_set_voice_type_all_dylibloader_wrapper_speechd)( SPDConnection*, SPDVoiceType);
extern int (*spd_set_voice_type_uid_dylibloader_wrapper_speechd)( SPDConnection*, SPDVoiceType, unsigned int);
extern SPDVoiceType (*spd_get_voice_type_dylibloader_wrapper_speechd)( SPDConnection*);
extern int (*spd_set_synthesis_voice_dylibloader_wrapper_speechd)( SPDConnection*,const char*);
extern int (*spd_set_synthesis_voice_all_dylibloader_wrapper_speechd)( SPDConnection*,const char*);
extern int (*spd_set_synthesis_voice_uid_dylibloader_wrapper_speechd)( SPDConnection*,const char*, unsigned int);
extern int (*spd_set_data_mode_dylibloader_wrapper_speechd)( SPDConnection*, SPDDataMode);
extern int (*spd_set_notification_on_dylibloader_wrapper_speechd)( SPDConnection*, SPDNotification);
extern int (*spd_set_notification_off_dylibloader_wrapper_speechd)( SPDConnection*, SPDNotification);
extern int (*spd_set_notification_dylibloader_wrapper_speechd)( SPDConnection*, SPDNotification,const char*);
extern int (*spd_set_voice_rate_dylibloader_wrapper_speechd)( SPDConnection*, signed int);
extern int (*spd_set_voice_rate_all_dylibloader_wrapper_speechd)( SPDConnection*, signed int);
extern int (*spd_set_voice_rate_uid_dylibloader_wrapper_speechd)( SPDConnection*, signed int, unsigned int);
extern int (*spd_get_voice_rate_dylibloader_wrapper_speechd)( SPDConnection*);
extern int (*spd_set_voice_pitch_dylibloader_wrapper_speechd)( SPDConnection*, signed int);
extern int (*spd_set_voice_pitch_all_dylibloader_wrapper_speechd)( SPDConnection*, signed int);
extern int (*spd_set_voice_pitch_uid_dylibloader_wrapper_speechd)( SPDConnection*, signed int, unsigned int);
extern int (*spd_get_voice_pitch_dylibloader_wrapper_speechd)( SPDConnection*);
extern int (*spd_set_volume_dylibloader_wrapper_speechd)( SPDConnection*, signed int);
extern int (*spd_set_volume_all_dylibloader_wrapper_speechd)( SPDConnection*, signed int);
extern int (*spd_set_volume_uid_dylibloader_wrapper_speechd)( SPDConnection*, signed int, unsigned int);
extern int (*spd_get_volume_dylibloader_wrapper_speechd)( SPDConnection*);
extern int (*spd_set_punctuation_dylibloader_wrapper_speechd)( SPDConnection*, SPDPunctuation);
extern int (*spd_set_punctuation_all_dylibloader_wrapper_speechd)( SPDConnection*, SPDPunctuation);
extern int (*spd_set_punctuation_uid_dylibloader_wrapper_speechd)( SPDConnection*, SPDPunctuation, unsigned int);
extern int (*spd_set_capital_letters_dylibloader_wrapper_speechd)( SPDConnection*, SPDCapitalLetters);
extern int (*spd_set_capital_letters_all_dylibloader_wrapper_speechd)( SPDConnection*, SPDCapitalLetters);
extern int (*spd_set_capital_letters_uid_dylibloader_wrapper_speechd)( SPDConnection*, SPDCapitalLetters, unsigned int);
extern int (*spd_set_spelling_dylibloader_wrapper_speechd)( SPDConnection*, SPDSpelling);
extern int (*spd_set_spelling_all_dylibloader_wrapper_speechd)( SPDConnection*, SPDSpelling);
extern int (*spd_set_spelling_uid_dylibloader_wrapper_speechd)( SPDConnection*, SPDSpelling, unsigned int);
extern int (*spd_set_language_dylibloader_wrapper_speechd)( SPDConnection*,const char*);
extern int (*spd_set_language_all_dylibloader_wrapper_speechd)( SPDConnection*,const char*);
extern int (*spd_set_language_uid_dylibloader_wrapper_speechd)( SPDConnection*,const char*, unsigned int);
extern char* (*spd_get_language_dylibloader_wrapper_speechd)( SPDConnection*);
extern int (*spd_set_output_module_dylibloader_wrapper_speechd)( SPDConnection*,const char*);
extern int (*spd_set_output_module_all_dylibloader_wrapper_speechd)( SPDConnection*,const char*);
extern int (*spd_set_output_module_uid_dylibloader_wrapper_speechd)( SPDConnection*,const char*, unsigned int);
extern int (*spd_get_message_list_fd_dylibloader_wrapper_speechd)( SPDConnection*, int, int*, char**);
extern char** (*spd_list_modules_dylibloader_wrapper_speechd)( SPDConnection*);
extern void (*free_spd_modules_dylibloader_wrapper_speechd)( char**);
extern char* (*spd_get_output_module_dylibloader_wrapper_speechd)( SPDConnection*);
extern char** (*spd_list_voices_dylibloader_wrapper_speechd)( SPDConnection*);
extern SPDVoice** (*spd_list_synthesis_voices_dylibloader_wrapper_speechd)( SPDConnection*);
extern void (*free_spd_voices_dylibloader_wrapper_speechd)( SPDVoice**);
extern char** (*spd_execute_command_with_list_reply_dylibloader_wrapper_speechd)( SPDConnection*, char*);
extern int (*spd_execute_command_dylibloader_wrapper_speechd)( SPDConnection*, char*);
extern int (*spd_execute_command_with_reply_dylibloader_wrapper_speechd)( SPDConnection*, char*, char**);
extern int (*spd_execute_command_wo_mutex_dylibloader_wrapper_speechd)( SPDConnection*, char*);
extern char* (*spd_send_data_dylibloader_wrapper_speechd)( SPDConnection*,const char*, int);
extern char* (*spd_send_data_wo_mutex_dylibloader_wrapper_speechd)( SPDConnection*,const char*, int);
int initialize_speechd(int verbose);
#ifdef __cplusplus
}
#endif
#endif
#else
#include <libspeechd.h>
#endif

#endif // defined(LINUXBSD_ENABLED)

namespace TTS_Linux
{

struct Data
{
	Mutex mutex;
	List<TTSUtterance> queue;
	SPDConnection* synth = nullptr;
	bool speaking = false;
	bool paused = false;
	int last_msg_id = -1;
	HashMap<int, int64_t> ids;
	bool voices_loaded = false;
	HashMap<String, String> voices;
	Thread init_thread;
};

inline Data* data = nullptr;

void speech_init_thread_func(void* p_userdata);
void speech_event_callback(size_t p_msg_id, size_t p_client_id, SPDNotificationType p_type);
void speech_event_index_mark(
	size_t p_msg_id, size_t p_client_id, SPDNotificationType p_type, char* p_index_mark);

void _load_voices();
void _speech_event(int p_msg_id, int p_type);
void _speech_index_mark(int p_msg_id, int p_type, const String& p_index_mark);

void initialize();
void finalize();
inline bool is_initialized() { return data != nullptr; }

bool is_speaking();
bool is_paused();

void speak(const String& p_text, const String& p_voice, int p_volume = 50,
	float p_pitch = 1.f, float p_rate = 1.f, int64_t p_utterance_id = 0,
	bool p_interrupt = false);
void pause();
void resume();
void stop();
} // namespace TTS_Linux

#ifndef DYLIBLOAD_WRAPPER_DBUS
#define DYLIBLOAD_WRAPPER_DBUS
// This file is generated. Do not edit!
// see https://github.com/hpvb/dynload-wrapper for details
// generated by generate-wrapper.py 0.3 on 2023-01-12 10:26:35
// flags: generate-wrapper.py --include ./thirdparty/linuxbsd_headers/dbus/dbus.h --sys-include "thirdparty/linuxbsd_headers/dbus/dbus.h" --soname libdbus-1.so.3 --init-name dbus --output-header ./platform/linuxbsd/dbus-so_wrap.h --output-implementation ./platform/linuxbsd/dbus-so_wrap.c
//
#include <stdint.h>

#define dbus_error_init dbus_error_init_dylibloader_orig_dbus
#define dbus_error_free dbus_error_free_dylibloader_orig_dbus
#define dbus_set_error dbus_set_error_dylibloader_orig_dbus
#define dbus_set_error_const dbus_set_error_const_dylibloader_orig_dbus
#define dbus_move_error dbus_move_error_dylibloader_orig_dbus
#define dbus_error_has_name dbus_error_has_name_dylibloader_orig_dbus
#define dbus_error_is_set dbus_error_is_set_dylibloader_orig_dbus
#define dbus_parse_address dbus_parse_address_dylibloader_orig_dbus
#define dbus_address_entry_get_value dbus_address_entry_get_value_dylibloader_orig_dbus
#define dbus_address_entry_get_method dbus_address_entry_get_method_dylibloader_orig_dbus
#define dbus_address_entries_free dbus_address_entries_free_dylibloader_orig_dbus
#define dbus_address_escape_value dbus_address_escape_value_dylibloader_orig_dbus
#define dbus_address_unescape_value dbus_address_unescape_value_dylibloader_orig_dbus
#define dbus_malloc dbus_malloc_dylibloader_orig_dbus
#define dbus_malloc0 dbus_malloc0_dylibloader_orig_dbus
#define dbus_realloc dbus_realloc_dylibloader_orig_dbus
#define dbus_free dbus_free_dylibloader_orig_dbus
#define dbus_free_string_array dbus_free_string_array_dylibloader_orig_dbus
#define dbus_shutdown dbus_shutdown_dylibloader_orig_dbus
#define dbus_message_new dbus_message_new_dylibloader_orig_dbus
#define dbus_message_new_method_call dbus_message_new_method_call_dylibloader_orig_dbus
#define dbus_message_new_method_return dbus_message_new_method_return_dylibloader_orig_dbus
#define dbus_message_new_signal dbus_message_new_signal_dylibloader_orig_dbus
#define dbus_message_new_error dbus_message_new_error_dylibloader_orig_dbus
#define dbus_message_new_error_printf dbus_message_new_error_printf_dylibloader_orig_dbus
#define dbus_message_copy dbus_message_copy_dylibloader_orig_dbus
#define dbus_message_ref dbus_message_ref_dylibloader_orig_dbus
#define dbus_message_unref dbus_message_unref_dylibloader_orig_dbus
#define dbus_message_get_type dbus_message_get_type_dylibloader_orig_dbus
#define dbus_message_set_path dbus_message_set_path_dylibloader_orig_dbus
#define dbus_message_get_path dbus_message_get_path_dylibloader_orig_dbus
#define dbus_message_has_path dbus_message_has_path_dylibloader_orig_dbus
#define dbus_message_set_interface dbus_message_set_interface_dylibloader_orig_dbus
#define dbus_message_get_interface dbus_message_get_interface_dylibloader_orig_dbus
#define dbus_message_has_interface dbus_message_has_interface_dylibloader_orig_dbus
#define dbus_message_set_member dbus_message_set_member_dylibloader_orig_dbus
#define dbus_message_get_member dbus_message_get_member_dylibloader_orig_dbus
#define dbus_message_has_member dbus_message_has_member_dylibloader_orig_dbus
#define dbus_message_set_error_name dbus_message_set_error_name_dylibloader_orig_dbus
#define dbus_message_get_error_name dbus_message_get_error_name_dylibloader_orig_dbus
#define dbus_message_set_destination dbus_message_set_destination_dylibloader_orig_dbus
#define dbus_message_get_destination dbus_message_get_destination_dylibloader_orig_dbus
#define dbus_message_set_sender dbus_message_set_sender_dylibloader_orig_dbus
#define dbus_message_get_sender dbus_message_get_sender_dylibloader_orig_dbus
#define dbus_message_get_signature dbus_message_get_signature_dylibloader_orig_dbus
#define dbus_message_set_no_reply dbus_message_set_no_reply_dylibloader_orig_dbus
#define dbus_message_get_no_reply dbus_message_get_no_reply_dylibloader_orig_dbus
#define dbus_message_is_method_call dbus_message_is_method_call_dylibloader_orig_dbus
#define dbus_message_is_signal dbus_message_is_signal_dylibloader_orig_dbus
#define dbus_message_is_error dbus_message_is_error_dylibloader_orig_dbus
#define dbus_message_has_destination dbus_message_has_destination_dylibloader_orig_dbus
#define dbus_message_has_sender dbus_message_has_sender_dylibloader_orig_dbus
#define dbus_message_has_signature dbus_message_has_signature_dylibloader_orig_dbus
#define dbus_message_get_serial dbus_message_get_serial_dylibloader_orig_dbus
#define dbus_message_set_serial dbus_message_set_serial_dylibloader_orig_dbus
#define dbus_message_set_reply_serial dbus_message_set_reply_serial_dylibloader_orig_dbus
#define dbus_message_get_reply_serial dbus_message_get_reply_serial_dylibloader_orig_dbus
#define dbus_message_set_auto_start dbus_message_set_auto_start_dylibloader_orig_dbus
#define dbus_message_get_auto_start dbus_message_get_auto_start_dylibloader_orig_dbus
#define dbus_message_get_path_decomposed dbus_message_get_path_decomposed_dylibloader_orig_dbus
#define dbus_message_append_args dbus_message_append_args_dylibloader_orig_dbus
#define dbus_message_append_args_valist dbus_message_append_args_valist_dylibloader_orig_dbus
#define dbus_message_get_args dbus_message_get_args_dylibloader_orig_dbus
#define dbus_message_get_args_valist dbus_message_get_args_valist_dylibloader_orig_dbus
#define dbus_message_contains_unix_fds dbus_message_contains_unix_fds_dylibloader_orig_dbus
#define dbus_message_iter_init_closed dbus_message_iter_init_closed_dylibloader_orig_dbus
#define dbus_message_iter_init dbus_message_iter_init_dylibloader_orig_dbus
#define dbus_message_iter_has_next dbus_message_iter_has_next_dylibloader_orig_dbus
#define dbus_message_iter_next dbus_message_iter_next_dylibloader_orig_dbus
#define dbus_message_iter_get_signature dbus_message_iter_get_signature_dylibloader_orig_dbus
#define dbus_message_iter_get_arg_type dbus_message_iter_get_arg_type_dylibloader_orig_dbus
#define dbus_message_iter_get_element_type dbus_message_iter_get_element_type_dylibloader_orig_dbus
#define dbus_message_iter_recurse dbus_message_iter_recurse_dylibloader_orig_dbus
#define dbus_message_iter_get_basic dbus_message_iter_get_basic_dylibloader_orig_dbus
#define dbus_message_iter_get_element_count dbus_message_iter_get_element_count_dylibloader_orig_dbus
#define dbus_message_iter_get_array_len dbus_message_iter_get_array_len_dylibloader_orig_dbus
#define dbus_message_iter_get_fixed_array dbus_message_iter_get_fixed_array_dylibloader_orig_dbus
#define dbus_message_iter_init_append dbus_message_iter_init_append_dylibloader_orig_dbus
#define dbus_message_iter_append_basic dbus_message_iter_append_basic_dylibloader_orig_dbus
#define dbus_message_iter_append_fixed_array dbus_message_iter_append_fixed_array_dylibloader_orig_dbus
#define dbus_message_iter_open_container dbus_message_iter_open_container_dylibloader_orig_dbus
#define dbus_message_iter_close_container dbus_message_iter_close_container_dylibloader_orig_dbus
#define dbus_message_iter_abandon_container dbus_message_iter_abandon_container_dylibloader_orig_dbus
#define dbus_message_iter_abandon_container_if_open dbus_message_iter_abandon_container_if_open_dylibloader_orig_dbus
#define dbus_message_lock dbus_message_lock_dylibloader_orig_dbus
#define dbus_set_error_from_message dbus_set_error_from_message_dylibloader_orig_dbus
#define dbus_message_allocate_data_slot dbus_message_allocate_data_slot_dylibloader_orig_dbus
#define dbus_message_free_data_slot dbus_message_free_data_slot_dylibloader_orig_dbus
#define dbus_message_set_data dbus_message_set_data_dylibloader_orig_dbus
#define dbus_message_get_data dbus_message_get_data_dylibloader_orig_dbus
#define dbus_message_type_from_string dbus_message_type_from_string_dylibloader_orig_dbus
#define dbus_message_type_to_string dbus_message_type_to_string_dylibloader_orig_dbus
#define dbus_message_marshal dbus_message_marshal_dylibloader_orig_dbus
#define dbus_message_demarshal dbus_message_demarshal_dylibloader_orig_dbus
#define dbus_message_demarshal_bytes_needed dbus_message_demarshal_bytes_needed_dylibloader_orig_dbus
#define dbus_message_set_allow_interactive_authorization dbus_message_set_allow_interactive_authorization_dylibloader_orig_dbus
#define dbus_message_get_allow_interactive_authorization dbus_message_get_allow_interactive_authorization_dylibloader_orig_dbus
#define dbus_connection_open dbus_connection_open_dylibloader_orig_dbus
#define dbus_connection_open_private dbus_connection_open_private_dylibloader_orig_dbus
#define dbus_connection_ref dbus_connection_ref_dylibloader_orig_dbus
#define dbus_connection_unref dbus_connection_unref_dylibloader_orig_dbus
#define dbus_connection_close dbus_connection_close_dylibloader_orig_dbus
#define dbus_connection_get_is_connected dbus_connection_get_is_connected_dylibloader_orig_dbus
#define dbus_connection_get_is_authenticated dbus_connection_get_is_authenticated_dylibloader_orig_dbus
#define dbus_connection_get_is_anonymous dbus_connection_get_is_anonymous_dylibloader_orig_dbus
#define dbus_connection_get_server_id dbus_connection_get_server_id_dylibloader_orig_dbus
#define dbus_connection_can_send_type dbus_connection_can_send_type_dylibloader_orig_dbus
#define dbus_connection_set_exit_on_disconnect dbus_connection_set_exit_on_disconnect_dylibloader_orig_dbus
#define dbus_connection_flush dbus_connection_flush_dylibloader_orig_dbus
#define dbus_connection_read_write_dispatch dbus_connection_read_write_dispatch_dylibloader_orig_dbus
#define dbus_connection_read_write dbus_connection_read_write_dylibloader_orig_dbus
#define dbus_connection_borrow_message dbus_connection_borrow_message_dylibloader_orig_dbus
#define dbus_connection_return_message dbus_connection_return_message_dylibloader_orig_dbus
#define dbus_connection_steal_borrowed_message dbus_connection_steal_borrowed_message_dylibloader_orig_dbus
#define dbus_connection_pop_message dbus_connection_pop_message_dylibloader_orig_dbus
#define dbus_connection_get_dispatch_status dbus_connection_get_dispatch_status_dylibloader_orig_dbus
#define dbus_connection_dispatch dbus_connection_dispatch_dylibloader_orig_dbus
#define dbus_connection_has_messages_to_send dbus_connection_has_messages_to_send_dylibloader_orig_dbus
#define dbus_connection_send dbus_connection_send_dylibloader_orig_dbus
#define dbus_connection_send_with_reply dbus_connection_send_with_reply_dylibloader_orig_dbus
#define dbus_connection_send_with_reply_and_block dbus_connection_send_with_reply_and_block_dylibloader_orig_dbus
#define dbus_connection_set_watch_functions dbus_connection_set_watch_functions_dylibloader_orig_dbus
#define dbus_connection_set_timeout_functions dbus_connection_set_timeout_functions_dylibloader_orig_dbus
#define dbus_connection_set_wakeup_main_function dbus_connection_set_wakeup_main_function_dylibloader_orig_dbus
#define dbus_connection_set_dispatch_status_function dbus_connection_set_dispatch_status_function_dylibloader_orig_dbus
#define dbus_connection_get_unix_user dbus_connection_get_unix_user_dylibloader_orig_dbus
#define dbus_connection_get_unix_process_id dbus_connection_get_unix_process_id_dylibloader_orig_dbus
#define dbus_connection_get_adt_audit_session_data dbus_connection_get_adt_audit_session_data_dylibloader_orig_dbus
#define dbus_connection_set_unix_user_function dbus_connection_set_unix_user_function_dylibloader_orig_dbus
#define dbus_connection_get_windows_user dbus_connection_get_windows_user_dylibloader_orig_dbus
#define dbus_connection_set_windows_user_function dbus_connection_set_windows_user_function_dylibloader_orig_dbus
#define dbus_connection_set_allow_anonymous dbus_connection_set_allow_anonymous_dylibloader_orig_dbus
#define dbus_connection_set_route_peer_messages dbus_connection_set_route_peer_messages_dylibloader_orig_dbus
#define dbus_connection_add_filter dbus_connection_add_filter_dylibloader_orig_dbus
#define dbus_connection_remove_filter dbus_connection_remove_filter_dylibloader_orig_dbus
#define dbus_connection_allocate_data_slot dbus_connection_allocate_data_slot_dylibloader_orig_dbus
#define dbus_connection_free_data_slot dbus_connection_free_data_slot_dylibloader_orig_dbus
#define dbus_connection_set_data dbus_connection_set_data_dylibloader_orig_dbus
#define dbus_connection_get_data dbus_connection_get_data_dylibloader_orig_dbus
#define dbus_connection_set_change_sigpipe dbus_connection_set_change_sigpipe_dylibloader_orig_dbus
#define dbus_connection_set_max_message_size dbus_connection_set_max_message_size_dylibloader_orig_dbus
#define dbus_connection_get_max_message_size dbus_connection_get_max_message_size_dylibloader_orig_dbus
#define dbus_connection_set_max_received_size dbus_connection_set_max_received_size_dylibloader_orig_dbus
#define dbus_connection_get_max_received_size dbus_connection_get_max_received_size_dylibloader_orig_dbus
#define dbus_connection_set_max_message_unix_fds dbus_connection_set_max_message_unix_fds_dylibloader_orig_dbus
#define dbus_connection_get_max_message_unix_fds dbus_connection_get_max_message_unix_fds_dylibloader_orig_dbus
#define dbus_connection_set_max_received_unix_fds dbus_connection_set_max_received_unix_fds_dylibloader_orig_dbus
#define dbus_connection_get_max_received_unix_fds dbus_connection_get_max_received_unix_fds_dylibloader_orig_dbus
#define dbus_connection_get_outgoing_size dbus_connection_get_outgoing_size_dylibloader_orig_dbus
#define dbus_connection_get_outgoing_unix_fds dbus_connection_get_outgoing_unix_fds_dylibloader_orig_dbus
#define dbus_connection_preallocate_send dbus_connection_preallocate_send_dylibloader_orig_dbus
#define dbus_connection_free_preallocated_send dbus_connection_free_preallocated_send_dylibloader_orig_dbus
#define dbus_connection_send_preallocated dbus_connection_send_preallocated_dylibloader_orig_dbus
#define dbus_connection_try_register_object_path dbus_connection_try_register_object_path_dylibloader_orig_dbus
#define dbus_connection_register_object_path dbus_connection_register_object_path_dylibloader_orig_dbus
#define dbus_connection_try_register_fallback dbus_connection_try_register_fallback_dylibloader_orig_dbus
#define dbus_connection_register_fallback dbus_connection_register_fallback_dylibloader_orig_dbus
#define dbus_connection_unregister_object_path dbus_connection_unregister_object_path_dylibloader_orig_dbus
#define dbus_connection_get_object_path_data dbus_connection_get_object_path_data_dylibloader_orig_dbus
#define dbus_connection_list_registered dbus_connection_list_registered_dylibloader_orig_dbus
#define dbus_connection_get_unix_fd dbus_connection_get_unix_fd_dylibloader_orig_dbus
#define dbus_connection_get_socket dbus_connection_get_socket_dylibloader_orig_dbus
#define dbus_watch_get_fd dbus_watch_get_fd_dylibloader_orig_dbus
#define dbus_watch_get_unix_fd dbus_watch_get_unix_fd_dylibloader_orig_dbus
#define dbus_watch_get_socket dbus_watch_get_socket_dylibloader_orig_dbus
#define dbus_watch_get_flags dbus_watch_get_flags_dylibloader_orig_dbus
#define dbus_watch_get_data dbus_watch_get_data_dylibloader_orig_dbus
#define dbus_watch_set_data dbus_watch_set_data_dylibloader_orig_dbus
#define dbus_watch_handle dbus_watch_handle_dylibloader_orig_dbus
#define dbus_watch_get_enabled dbus_watch_get_enabled_dylibloader_orig_dbus
#define dbus_timeout_get_interval dbus_timeout_get_interval_dylibloader_orig_dbus
#define dbus_timeout_get_data dbus_timeout_get_data_dylibloader_orig_dbus
#define dbus_timeout_set_data dbus_timeout_set_data_dylibloader_orig_dbus
#define dbus_timeout_handle dbus_timeout_handle_dylibloader_orig_dbus
#define dbus_timeout_get_enabled dbus_timeout_get_enabled_dylibloader_orig_dbus
#define dbus_bus_get dbus_bus_get_dylibloader_orig_dbus
#define dbus_bus_get_private dbus_bus_get_private_dylibloader_orig_dbus
#define dbus_bus_register dbus_bus_register_dylibloader_orig_dbus
#define dbus_bus_set_unique_name dbus_bus_set_unique_name_dylibloader_orig_dbus
#define dbus_bus_get_unique_name dbus_bus_get_unique_name_dylibloader_orig_dbus
#define dbus_bus_get_unix_user dbus_bus_get_unix_user_dylibloader_orig_dbus
#define dbus_bus_get_id dbus_bus_get_id_dylibloader_orig_dbus
#define dbus_bus_request_name dbus_bus_request_name_dylibloader_orig_dbus
#define dbus_bus_release_name dbus_bus_release_name_dylibloader_orig_dbus
#define dbus_bus_name_has_owner dbus_bus_name_has_owner_dylibloader_orig_dbus
#define dbus_bus_start_service_by_name dbus_bus_start_service_by_name_dylibloader_orig_dbus
#define dbus_bus_add_match dbus_bus_add_match_dylibloader_orig_dbus
#define dbus_bus_remove_match dbus_bus_remove_match_dylibloader_orig_dbus
#define dbus_get_local_machine_id dbus_get_local_machine_id_dylibloader_orig_dbus
#define dbus_get_version dbus_get_version_dylibloader_orig_dbus
#define dbus_setenv dbus_setenv_dylibloader_orig_dbus
#define dbus_try_get_local_machine_id dbus_try_get_local_machine_id_dylibloader_orig_dbus
#define dbus_pending_call_ref dbus_pending_call_ref_dylibloader_orig_dbus
#define dbus_pending_call_unref dbus_pending_call_unref_dylibloader_orig_dbus
#define dbus_pending_call_set_notify dbus_pending_call_set_notify_dylibloader_orig_dbus
#define dbus_pending_call_cancel dbus_pending_call_cancel_dylibloader_orig_dbus
#define dbus_pending_call_get_completed dbus_pending_call_get_completed_dylibloader_orig_dbus
#define dbus_pending_call_steal_reply dbus_pending_call_steal_reply_dylibloader_orig_dbus
#define dbus_pending_call_block dbus_pending_call_block_dylibloader_orig_dbus
#define dbus_pending_call_allocate_data_slot dbus_pending_call_allocate_data_slot_dylibloader_orig_dbus
#define dbus_pending_call_free_data_slot dbus_pending_call_free_data_slot_dylibloader_orig_dbus
#define dbus_pending_call_set_data dbus_pending_call_set_data_dylibloader_orig_dbus
#define dbus_pending_call_get_data dbus_pending_call_get_data_dylibloader_orig_dbus
#define dbus_server_listen dbus_server_listen_dylibloader_orig_dbus
#define dbus_server_ref dbus_server_ref_dylibloader_orig_dbus
#define dbus_server_unref dbus_server_unref_dylibloader_orig_dbus
#define dbus_server_disconnect dbus_server_disconnect_dylibloader_orig_dbus
#define dbus_server_get_is_connected dbus_server_get_is_connected_dylibloader_orig_dbus
#define dbus_server_get_address dbus_server_get_address_dylibloader_orig_dbus
#define dbus_server_get_id dbus_server_get_id_dylibloader_orig_dbus
#define dbus_server_set_new_connection_function dbus_server_set_new_connection_function_dylibloader_orig_dbus
#define dbus_server_set_watch_functions dbus_server_set_watch_functions_dylibloader_orig_dbus
#define dbus_server_set_timeout_functions dbus_server_set_timeout_functions_dylibloader_orig_dbus
#define dbus_server_set_auth_mechanisms dbus_server_set_auth_mechanisms_dylibloader_orig_dbus
#define dbus_server_allocate_data_slot dbus_server_allocate_data_slot_dylibloader_orig_dbus
#define dbus_server_free_data_slot dbus_server_free_data_slot_dylibloader_orig_dbus
#define dbus_server_set_data dbus_server_set_data_dylibloader_orig_dbus
#define dbus_server_get_data dbus_server_get_data_dylibloader_orig_dbus
#define dbus_signature_iter_init dbus_signature_iter_init_dylibloader_orig_dbus
#define dbus_signature_iter_get_current_type dbus_signature_iter_get_current_type_dylibloader_orig_dbus
#define dbus_signature_iter_get_signature dbus_signature_iter_get_signature_dylibloader_orig_dbus
#define dbus_signature_iter_get_element_type dbus_signature_iter_get_element_type_dylibloader_orig_dbus
#define dbus_signature_iter_next dbus_signature_iter_next_dylibloader_orig_dbus
#define dbus_signature_iter_recurse dbus_signature_iter_recurse_dylibloader_orig_dbus
#define dbus_signature_validate dbus_signature_validate_dylibloader_orig_dbus
#define dbus_signature_validate_single dbus_signature_validate_single_dylibloader_orig_dbus
#define dbus_type_is_valid dbus_type_is_valid_dylibloader_orig_dbus
#define dbus_type_is_basic dbus_type_is_basic_dylibloader_orig_dbus
#define dbus_type_is_container dbus_type_is_container_dylibloader_orig_dbus
#define dbus_type_is_fixed dbus_type_is_fixed_dylibloader_orig_dbus
#define dbus_validate_path dbus_validate_path_dylibloader_orig_dbus
#define dbus_validate_interface dbus_validate_interface_dylibloader_orig_dbus
#define dbus_validate_member dbus_validate_member_dylibloader_orig_dbus
#define dbus_validate_error_name dbus_validate_error_name_dylibloader_orig_dbus
#define dbus_validate_bus_name dbus_validate_bus_name_dylibloader_orig_dbus
#define dbus_validate_utf8 dbus_validate_utf8_dylibloader_orig_dbus
#define dbus_threads_init dbus_threads_init_dylibloader_orig_dbus
#define dbus_threads_init_default dbus_threads_init_default_dylibloader_orig_dbus
#include <thirdparty/linuxbsd_headers/dbus/dbus.h> // IWYU pragma: export.
#undef dbus_error_init
#undef dbus_error_free
#undef dbus_set_error
#undef dbus_set_error_const
#undef dbus_move_error
#undef dbus_error_has_name
#undef dbus_error_is_set
#undef dbus_parse_address
#undef dbus_address_entry_get_value
#undef dbus_address_entry_get_method
#undef dbus_address_entries_free
#undef dbus_address_escape_value
#undef dbus_address_unescape_value
#undef dbus_malloc
#undef dbus_malloc0
#undef dbus_realloc
#undef dbus_free
#undef dbus_free_string_array
#undef dbus_shutdown
#undef dbus_message_new
#undef dbus_message_new_method_call
#undef dbus_message_new_method_return
#undef dbus_message_new_signal
#undef dbus_message_new_error
#undef dbus_message_new_error_printf
#undef dbus_message_copy
#undef dbus_message_ref
#undef dbus_message_unref
#undef dbus_message_get_type
#undef dbus_message_set_path
#undef dbus_message_get_path
#undef dbus_message_has_path
#undef dbus_message_set_interface
#undef dbus_message_get_interface
#undef dbus_message_has_interface
#undef dbus_message_set_member
#undef dbus_message_get_member
#undef dbus_message_has_member
#undef dbus_message_set_error_name
#undef dbus_message_get_error_name
#undef dbus_message_set_destination
#undef dbus_message_get_destination
#undef dbus_message_set_sender
#undef dbus_message_get_sender
#undef dbus_message_get_signature
#undef dbus_message_set_no_reply
#undef dbus_message_get_no_reply
#undef dbus_message_is_method_call
#undef dbus_message_is_signal
#undef dbus_message_is_error
#undef dbus_message_has_destination
#undef dbus_message_has_sender
#undef dbus_message_has_signature
#undef dbus_message_get_serial
#undef dbus_message_set_serial
#undef dbus_message_set_reply_serial
#undef dbus_message_get_reply_serial
#undef dbus_message_set_auto_start
#undef dbus_message_get_auto_start
#undef dbus_message_get_path_decomposed
#undef dbus_message_append_args
#undef dbus_message_append_args_valist
#undef dbus_message_get_args
#undef dbus_message_get_args_valist
#undef dbus_message_contains_unix_fds
#undef dbus_message_iter_init_closed
#undef dbus_message_iter_init
#undef dbus_message_iter_has_next
#undef dbus_message_iter_next
#undef dbus_message_iter_get_signature
#undef dbus_message_iter_get_arg_type
#undef dbus_message_iter_get_element_type
#undef dbus_message_iter_recurse
#undef dbus_message_iter_get_basic
#undef dbus_message_iter_get_element_count
#undef dbus_message_iter_get_array_len
#undef dbus_message_iter_get_fixed_array
#undef dbus_message_iter_init_append
#undef dbus_message_iter_append_basic
#undef dbus_message_iter_append_fixed_array
#undef dbus_message_iter_open_container
#undef dbus_message_iter_close_container
#undef dbus_message_iter_abandon_container
#undef dbus_message_iter_abandon_container_if_open
#undef dbus_message_lock
#undef dbus_set_error_from_message
#undef dbus_message_allocate_data_slot
#undef dbus_message_free_data_slot
#undef dbus_message_set_data
#undef dbus_message_get_data
#undef dbus_message_type_from_string
#undef dbus_message_type_to_string
#undef dbus_message_marshal
#undef dbus_message_demarshal
#undef dbus_message_demarshal_bytes_needed
#undef dbus_message_set_allow_interactive_authorization
#undef dbus_message_get_allow_interactive_authorization
#undef dbus_connection_open
#undef dbus_connection_open_private
#undef dbus_connection_ref
#undef dbus_connection_unref
#undef dbus_connection_close
#undef dbus_connection_get_is_connected
#undef dbus_connection_get_is_authenticated
#undef dbus_connection_get_is_anonymous
#undef dbus_connection_get_server_id
#undef dbus_connection_can_send_type
#undef dbus_connection_set_exit_on_disconnect
#undef dbus_connection_flush
#undef dbus_connection_read_write_dispatch
#undef dbus_connection_read_write
#undef dbus_connection_borrow_message
#undef dbus_connection_return_message
#undef dbus_connection_steal_borrowed_message
#undef dbus_connection_pop_message
#undef dbus_connection_get_dispatch_status
#undef dbus_connection_dispatch
#undef dbus_connection_has_messages_to_send
#undef dbus_connection_send
#undef dbus_connection_send_with_reply
#undef dbus_connection_send_with_reply_and_block
#undef dbus_connection_set_watch_functions
#undef dbus_connection_set_timeout_functions
#undef dbus_connection_set_wakeup_main_function
#undef dbus_connection_set_dispatch_status_function
#undef dbus_connection_get_unix_user
#undef dbus_connection_get_unix_process_id
#undef dbus_connection_get_adt_audit_session_data
#undef dbus_connection_set_unix_user_function
#undef dbus_connection_get_windows_user
#undef dbus_connection_set_windows_user_function
#undef dbus_connection_set_allow_anonymous
#undef dbus_connection_set_route_peer_messages
#undef dbus_connection_add_filter
#undef dbus_connection_remove_filter
#undef dbus_connection_allocate_data_slot
#undef dbus_connection_free_data_slot
#undef dbus_connection_set_data
#undef dbus_connection_get_data
#undef dbus_connection_set_change_sigpipe
#undef dbus_connection_set_max_message_size
#undef dbus_connection_get_max_message_size
#undef dbus_connection_set_max_received_size
#undef dbus_connection_get_max_received_size
#undef dbus_connection_set_max_message_unix_fds
#undef dbus_connection_get_max_message_unix_fds
#undef dbus_connection_set_max_received_unix_fds
#undef dbus_connection_get_max_received_unix_fds
#undef dbus_connection_get_outgoing_size
#undef dbus_connection_get_outgoing_unix_fds
#undef dbus_connection_preallocate_send
#undef dbus_connection_free_preallocated_send
#undef dbus_connection_send_preallocated
#undef dbus_connection_try_register_object_path
#undef dbus_connection_register_object_path
#undef dbus_connection_try_register_fallback
#undef dbus_connection_register_fallback
#undef dbus_connection_unregister_object_path
#undef dbus_connection_get_object_path_data
#undef dbus_connection_list_registered
#undef dbus_connection_get_unix_fd
#undef dbus_connection_get_socket
#undef dbus_watch_get_fd
#undef dbus_watch_get_unix_fd
#undef dbus_watch_get_socket
#undef dbus_watch_get_flags
#undef dbus_watch_get_data
#undef dbus_watch_set_data
#undef dbus_watch_handle
#undef dbus_watch_get_enabled
#undef dbus_timeout_get_interval
#undef dbus_timeout_get_data
#undef dbus_timeout_set_data
#undef dbus_timeout_handle
#undef dbus_timeout_get_enabled
#undef dbus_bus_get
#undef dbus_bus_get_private
#undef dbus_bus_register
#undef dbus_bus_set_unique_name
#undef dbus_bus_get_unique_name
#undef dbus_bus_get_unix_user
#undef dbus_bus_get_id
#undef dbus_bus_request_name
#undef dbus_bus_release_name
#undef dbus_bus_name_has_owner
#undef dbus_bus_start_service_by_name
#undef dbus_bus_add_match
#undef dbus_bus_remove_match
#undef dbus_get_local_machine_id
#undef dbus_get_version
#undef dbus_setenv
#undef dbus_try_get_local_machine_id
#undef dbus_pending_call_ref
#undef dbus_pending_call_unref
#undef dbus_pending_call_set_notify
#undef dbus_pending_call_cancel
#undef dbus_pending_call_get_completed
#undef dbus_pending_call_steal_reply
#undef dbus_pending_call_block
#undef dbus_pending_call_allocate_data_slot
#undef dbus_pending_call_free_data_slot
#undef dbus_pending_call_set_data
#undef dbus_pending_call_get_data
#undef dbus_server_listen
#undef dbus_server_ref
#undef dbus_server_unref
#undef dbus_server_disconnect
#undef dbus_server_get_is_connected
#undef dbus_server_get_address
#undef dbus_server_get_id
#undef dbus_server_set_new_connection_function
#undef dbus_server_set_watch_functions
#undef dbus_server_set_timeout_functions
#undef dbus_server_set_auth_mechanisms
#undef dbus_server_allocate_data_slot
#undef dbus_server_free_data_slot
#undef dbus_server_set_data
#undef dbus_server_get_data
#undef dbus_signature_iter_init
#undef dbus_signature_iter_get_current_type
#undef dbus_signature_iter_get_signature
#undef dbus_signature_iter_get_element_type
#undef dbus_signature_iter_next
#undef dbus_signature_iter_recurse
#undef dbus_signature_validate
#undef dbus_signature_validate_single
#undef dbus_type_is_valid
#undef dbus_type_is_basic
#undef dbus_type_is_container
#undef dbus_type_is_fixed
#undef dbus_validate_path
#undef dbus_validate_interface
#undef dbus_validate_member
#undef dbus_validate_error_name
#undef dbus_validate_bus_name
#undef dbus_validate_utf8
#undef dbus_threads_init
#undef dbus_threads_init_default
#ifdef __cplusplus
extern "C" {
#endif
#define dbus_error_init dbus_error_init_dylibloader_wrapper_dbus
#define dbus_error_free dbus_error_free_dylibloader_wrapper_dbus
#define dbus_set_error dbus_set_error_dylibloader_wrapper_dbus
#define dbus_set_error_const dbus_set_error_const_dylibloader_wrapper_dbus
#define dbus_move_error dbus_move_error_dylibloader_wrapper_dbus
#define dbus_error_has_name dbus_error_has_name_dylibloader_wrapper_dbus
#define dbus_error_is_set dbus_error_is_set_dylibloader_wrapper_dbus
#define dbus_parse_address dbus_parse_address_dylibloader_wrapper_dbus
#define dbus_address_entry_get_value dbus_address_entry_get_value_dylibloader_wrapper_dbus
#define dbus_address_entry_get_method dbus_address_entry_get_method_dylibloader_wrapper_dbus
#define dbus_address_entries_free dbus_address_entries_free_dylibloader_wrapper_dbus
#define dbus_address_escape_value dbus_address_escape_value_dylibloader_wrapper_dbus
#define dbus_address_unescape_value dbus_address_unescape_value_dylibloader_wrapper_dbus
#define dbus_malloc dbus_malloc_dylibloader_wrapper_dbus
#define dbus_malloc0 dbus_malloc0_dylibloader_wrapper_dbus
#define dbus_realloc dbus_realloc_dylibloader_wrapper_dbus
#define dbus_free dbus_free_dylibloader_wrapper_dbus
#define dbus_free_string_array dbus_free_string_array_dylibloader_wrapper_dbus
#define dbus_shutdown dbus_shutdown_dylibloader_wrapper_dbus
#define dbus_message_new dbus_message_new_dylibloader_wrapper_dbus
#define dbus_message_new_method_call dbus_message_new_method_call_dylibloader_wrapper_dbus
#define dbus_message_new_method_return dbus_message_new_method_return_dylibloader_wrapper_dbus
#define dbus_message_new_signal dbus_message_new_signal_dylibloader_wrapper_dbus
#define dbus_message_new_error dbus_message_new_error_dylibloader_wrapper_dbus
#define dbus_message_new_error_printf dbus_message_new_error_printf_dylibloader_wrapper_dbus
#define dbus_message_copy dbus_message_copy_dylibloader_wrapper_dbus
#define dbus_message_ref dbus_message_ref_dylibloader_wrapper_dbus
#define dbus_message_unref dbus_message_unref_dylibloader_wrapper_dbus
#define dbus_message_get_type dbus_message_get_type_dylibloader_wrapper_dbus
#define dbus_message_set_path dbus_message_set_path_dylibloader_wrapper_dbus
#define dbus_message_get_path dbus_message_get_path_dylibloader_wrapper_dbus
#define dbus_message_has_path dbus_message_has_path_dylibloader_wrapper_dbus
#define dbus_message_set_interface dbus_message_set_interface_dylibloader_wrapper_dbus
#define dbus_message_get_interface dbus_message_get_interface_dylibloader_wrapper_dbus
#define dbus_message_has_interface dbus_message_has_interface_dylibloader_wrapper_dbus
#define dbus_message_set_member dbus_message_set_member_dylibloader_wrapper_dbus
#define dbus_message_get_member dbus_message_get_member_dylibloader_wrapper_dbus
#define dbus_message_has_member dbus_message_has_member_dylibloader_wrapper_dbus
#define dbus_message_set_error_name dbus_message_set_error_name_dylibloader_wrapper_dbus
#define dbus_message_get_error_name dbus_message_get_error_name_dylibloader_wrapper_dbus
#define dbus_message_set_destination dbus_message_set_destination_dylibloader_wrapper_dbus
#define dbus_message_get_destination dbus_message_get_destination_dylibloader_wrapper_dbus
#define dbus_message_set_sender dbus_message_set_sender_dylibloader_wrapper_dbus
#define dbus_message_get_sender dbus_message_get_sender_dylibloader_wrapper_dbus
#define dbus_message_get_signature dbus_message_get_signature_dylibloader_wrapper_dbus
#define dbus_message_set_no_reply dbus_message_set_no_reply_dylibloader_wrapper_dbus
#define dbus_message_get_no_reply dbus_message_get_no_reply_dylibloader_wrapper_dbus
#define dbus_message_is_method_call dbus_message_is_method_call_dylibloader_wrapper_dbus
#define dbus_message_is_signal dbus_message_is_signal_dylibloader_wrapper_dbus
#define dbus_message_is_error dbus_message_is_error_dylibloader_wrapper_dbus
#define dbus_message_has_destination dbus_message_has_destination_dylibloader_wrapper_dbus
#define dbus_message_has_sender dbus_message_has_sender_dylibloader_wrapper_dbus
#define dbus_message_has_signature dbus_message_has_signature_dylibloader_wrapper_dbus
#define dbus_message_get_serial dbus_message_get_serial_dylibloader_wrapper_dbus
#define dbus_message_set_serial dbus_message_set_serial_dylibloader_wrapper_dbus
#define dbus_message_set_reply_serial dbus_message_set_reply_serial_dylibloader_wrapper_dbus
#define dbus_message_get_reply_serial dbus_message_get_reply_serial_dylibloader_wrapper_dbus
#define dbus_message_set_auto_start dbus_message_set_auto_start_dylibloader_wrapper_dbus
#define dbus_message_get_auto_start dbus_message_get_auto_start_dylibloader_wrapper_dbus
#define dbus_message_get_path_decomposed dbus_message_get_path_decomposed_dylibloader_wrapper_dbus
#define dbus_message_append_args dbus_message_append_args_dylibloader_wrapper_dbus
#define dbus_message_append_args_valist dbus_message_append_args_valist_dylibloader_wrapper_dbus
#define dbus_message_get_args dbus_message_get_args_dylibloader_wrapper_dbus
#define dbus_message_get_args_valist dbus_message_get_args_valist_dylibloader_wrapper_dbus
#define dbus_message_contains_unix_fds dbus_message_contains_unix_fds_dylibloader_wrapper_dbus
#define dbus_message_iter_init_closed dbus_message_iter_init_closed_dylibloader_wrapper_dbus
#define dbus_message_iter_init dbus_message_iter_init_dylibloader_wrapper_dbus
#define dbus_message_iter_has_next dbus_message_iter_has_next_dylibloader_wrapper_dbus
#define dbus_message_iter_next dbus_message_iter_next_dylibloader_wrapper_dbus
#define dbus_message_iter_get_signature dbus_message_iter_get_signature_dylibloader_wrapper_dbus
#define dbus_message_iter_get_arg_type dbus_message_iter_get_arg_type_dylibloader_wrapper_dbus
#define dbus_message_iter_get_element_type dbus_message_iter_get_element_type_dylibloader_wrapper_dbus
#define dbus_message_iter_recurse dbus_message_iter_recurse_dylibloader_wrapper_dbus
#define dbus_message_iter_get_basic dbus_message_iter_get_basic_dylibloader_wrapper_dbus
#define dbus_message_iter_get_element_count dbus_message_iter_get_element_count_dylibloader_wrapper_dbus
#define dbus_message_iter_get_array_len dbus_message_iter_get_array_len_dylibloader_wrapper_dbus
#define dbus_message_iter_get_fixed_array dbus_message_iter_get_fixed_array_dylibloader_wrapper_dbus
#define dbus_message_iter_init_append dbus_message_iter_init_append_dylibloader_wrapper_dbus
#define dbus_message_iter_append_basic dbus_message_iter_append_basic_dylibloader_wrapper_dbus
#define dbus_message_iter_append_fixed_array dbus_message_iter_append_fixed_array_dylibloader_wrapper_dbus
#define dbus_message_iter_open_container dbus_message_iter_open_container_dylibloader_wrapper_dbus
#define dbus_message_iter_close_container dbus_message_iter_close_container_dylibloader_wrapper_dbus
#define dbus_message_iter_abandon_container dbus_message_iter_abandon_container_dylibloader_wrapper_dbus
#define dbus_message_iter_abandon_container_if_open dbus_message_iter_abandon_container_if_open_dylibloader_wrapper_dbus
#define dbus_message_lock dbus_message_lock_dylibloader_wrapper_dbus
#define dbus_set_error_from_message dbus_set_error_from_message_dylibloader_wrapper_dbus
#define dbus_message_allocate_data_slot dbus_message_allocate_data_slot_dylibloader_wrapper_dbus
#define dbus_message_free_data_slot dbus_message_free_data_slot_dylibloader_wrapper_dbus
#define dbus_message_set_data dbus_message_set_data_dylibloader_wrapper_dbus
#define dbus_message_get_data dbus_message_get_data_dylibloader_wrapper_dbus
#define dbus_message_type_from_string dbus_message_type_from_string_dylibloader_wrapper_dbus
#define dbus_message_type_to_string dbus_message_type_to_string_dylibloader_wrapper_dbus
#define dbus_message_marshal dbus_message_marshal_dylibloader_wrapper_dbus
#define dbus_message_demarshal dbus_message_demarshal_dylibloader_wrapper_dbus
#define dbus_message_demarshal_bytes_needed dbus_message_demarshal_bytes_needed_dylibloader_wrapper_dbus
#define dbus_message_set_allow_interactive_authorization dbus_message_set_allow_interactive_authorization_dylibloader_wrapper_dbus
#define dbus_message_get_allow_interactive_authorization dbus_message_get_allow_interactive_authorization_dylibloader_wrapper_dbus
#define dbus_connection_open dbus_connection_open_dylibloader_wrapper_dbus
#define dbus_connection_open_private dbus_connection_open_private_dylibloader_wrapper_dbus
#define dbus_connection_ref dbus_connection_ref_dylibloader_wrapper_dbus
#define dbus_connection_unref dbus_connection_unref_dylibloader_wrapper_dbus
#define dbus_connection_close dbus_connection_close_dylibloader_wrapper_dbus
#define dbus_connection_get_is_connected dbus_connection_get_is_connected_dylibloader_wrapper_dbus
#define dbus_connection_get_is_authenticated dbus_connection_get_is_authenticated_dylibloader_wrapper_dbus
#define dbus_connection_get_is_anonymous dbus_connection_get_is_anonymous_dylibloader_wrapper_dbus
#define dbus_connection_get_server_id dbus_connection_get_server_id_dylibloader_wrapper_dbus
#define dbus_connection_can_send_type dbus_connection_can_send_type_dylibloader_wrapper_dbus
#define dbus_connection_set_exit_on_disconnect dbus_connection_set_exit_on_disconnect_dylibloader_wrapper_dbus
#define dbus_connection_flush dbus_connection_flush_dylibloader_wrapper_dbus
#define dbus_connection_read_write_dispatch dbus_connection_read_write_dispatch_dylibloader_wrapper_dbus
#define dbus_connection_read_write dbus_connection_read_write_dylibloader_wrapper_dbus
#define dbus_connection_borrow_message dbus_connection_borrow_message_dylibloader_wrapper_dbus
#define dbus_connection_return_message dbus_connection_return_message_dylibloader_wrapper_dbus
#define dbus_connection_steal_borrowed_message dbus_connection_steal_borrowed_message_dylibloader_wrapper_dbus
#define dbus_connection_pop_message dbus_connection_pop_message_dylibloader_wrapper_dbus
#define dbus_connection_get_dispatch_status dbus_connection_get_dispatch_status_dylibloader_wrapper_dbus
#define dbus_connection_dispatch dbus_connection_dispatch_dylibloader_wrapper_dbus
#define dbus_connection_has_messages_to_send dbus_connection_has_messages_to_send_dylibloader_wrapper_dbus
#define dbus_connection_send dbus_connection_send_dylibloader_wrapper_dbus
#define dbus_connection_send_with_reply dbus_connection_send_with_reply_dylibloader_wrapper_dbus
#define dbus_connection_send_with_reply_and_block dbus_connection_send_with_reply_and_block_dylibloader_wrapper_dbus
#define dbus_connection_set_watch_functions dbus_connection_set_watch_functions_dylibloader_wrapper_dbus
#define dbus_connection_set_timeout_functions dbus_connection_set_timeout_functions_dylibloader_wrapper_dbus
#define dbus_connection_set_wakeup_main_function dbus_connection_set_wakeup_main_function_dylibloader_wrapper_dbus
#define dbus_connection_set_dispatch_status_function dbus_connection_set_dispatch_status_function_dylibloader_wrapper_dbus
#define dbus_connection_get_unix_user dbus_connection_get_unix_user_dylibloader_wrapper_dbus
#define dbus_connection_get_unix_process_id dbus_connection_get_unix_process_id_dylibloader_wrapper_dbus
#define dbus_connection_get_adt_audit_session_data dbus_connection_get_adt_audit_session_data_dylibloader_wrapper_dbus
#define dbus_connection_set_unix_user_function dbus_connection_set_unix_user_function_dylibloader_wrapper_dbus
#define dbus_connection_get_windows_user dbus_connection_get_windows_user_dylibloader_wrapper_dbus
#define dbus_connection_set_windows_user_function dbus_connection_set_windows_user_function_dylibloader_wrapper_dbus
#define dbus_connection_set_allow_anonymous dbus_connection_set_allow_anonymous_dylibloader_wrapper_dbus
#define dbus_connection_set_route_peer_messages dbus_connection_set_route_peer_messages_dylibloader_wrapper_dbus
#define dbus_connection_add_filter dbus_connection_add_filter_dylibloader_wrapper_dbus
#define dbus_connection_remove_filter dbus_connection_remove_filter_dylibloader_wrapper_dbus
#define dbus_connection_allocate_data_slot dbus_connection_allocate_data_slot_dylibloader_wrapper_dbus
#define dbus_connection_free_data_slot dbus_connection_free_data_slot_dylibloader_wrapper_dbus
#define dbus_connection_set_data dbus_connection_set_data_dylibloader_wrapper_dbus
#define dbus_connection_get_data dbus_connection_get_data_dylibloader_wrapper_dbus
#define dbus_connection_set_change_sigpipe dbus_connection_set_change_sigpipe_dylibloader_wrapper_dbus
#define dbus_connection_set_max_message_size dbus_connection_set_max_message_size_dylibloader_wrapper_dbus
#define dbus_connection_get_max_message_size dbus_connection_get_max_message_size_dylibloader_wrapper_dbus
#define dbus_connection_set_max_received_size dbus_connection_set_max_received_size_dylibloader_wrapper_dbus
#define dbus_connection_get_max_received_size dbus_connection_get_max_received_size_dylibloader_wrapper_dbus
#define dbus_connection_set_max_message_unix_fds dbus_connection_set_max_message_unix_fds_dylibloader_wrapper_dbus
#define dbus_connection_get_max_message_unix_fds dbus_connection_get_max_message_unix_fds_dylibloader_wrapper_dbus
#define dbus_connection_set_max_received_unix_fds dbus_connection_set_max_received_unix_fds_dylibloader_wrapper_dbus
#define dbus_connection_get_max_received_unix_fds dbus_connection_get_max_received_unix_fds_dylibloader_wrapper_dbus
#define dbus_connection_get_outgoing_size dbus_connection_get_outgoing_size_dylibloader_wrapper_dbus
#define dbus_connection_get_outgoing_unix_fds dbus_connection_get_outgoing_unix_fds_dylibloader_wrapper_dbus
#define dbus_connection_preallocate_send dbus_connection_preallocate_send_dylibloader_wrapper_dbus
#define dbus_connection_free_preallocated_send dbus_connection_free_preallocated_send_dylibloader_wrapper_dbus
#define dbus_connection_send_preallocated dbus_connection_send_preallocated_dylibloader_wrapper_dbus
#define dbus_connection_try_register_object_path dbus_connection_try_register_object_path_dylibloader_wrapper_dbus
#define dbus_connection_register_object_path dbus_connection_register_object_path_dylibloader_wrapper_dbus
#define dbus_connection_try_register_fallback dbus_connection_try_register_fallback_dylibloader_wrapper_dbus
#define dbus_connection_register_fallback dbus_connection_register_fallback_dylibloader_wrapper_dbus
#define dbus_connection_unregister_object_path dbus_connection_unregister_object_path_dylibloader_wrapper_dbus
#define dbus_connection_get_object_path_data dbus_connection_get_object_path_data_dylibloader_wrapper_dbus
#define dbus_connection_list_registered dbus_connection_list_registered_dylibloader_wrapper_dbus
#define dbus_connection_get_unix_fd dbus_connection_get_unix_fd_dylibloader_wrapper_dbus
#define dbus_connection_get_socket dbus_connection_get_socket_dylibloader_wrapper_dbus
#define dbus_watch_get_fd dbus_watch_get_fd_dylibloader_wrapper_dbus
#define dbus_watch_get_unix_fd dbus_watch_get_unix_fd_dylibloader_wrapper_dbus
#define dbus_watch_get_socket dbus_watch_get_socket_dylibloader_wrapper_dbus
#define dbus_watch_get_flags dbus_watch_get_flags_dylibloader_wrapper_dbus
#define dbus_watch_get_data dbus_watch_get_data_dylibloader_wrapper_dbus
#define dbus_watch_set_data dbus_watch_set_data_dylibloader_wrapper_dbus
#define dbus_watch_handle dbus_watch_handle_dylibloader_wrapper_dbus
#define dbus_watch_get_enabled dbus_watch_get_enabled_dylibloader_wrapper_dbus
#define dbus_timeout_get_interval dbus_timeout_get_interval_dylibloader_wrapper_dbus
#define dbus_timeout_get_data dbus_timeout_get_data_dylibloader_wrapper_dbus
#define dbus_timeout_set_data dbus_timeout_set_data_dylibloader_wrapper_dbus
#define dbus_timeout_handle dbus_timeout_handle_dylibloader_wrapper_dbus
#define dbus_timeout_get_enabled dbus_timeout_get_enabled_dylibloader_wrapper_dbus
#define dbus_bus_get dbus_bus_get_dylibloader_wrapper_dbus
#define dbus_bus_get_private dbus_bus_get_private_dylibloader_wrapper_dbus
#define dbus_bus_register dbus_bus_register_dylibloader_wrapper_dbus
#define dbus_bus_set_unique_name dbus_bus_set_unique_name_dylibloader_wrapper_dbus
#define dbus_bus_get_unique_name dbus_bus_get_unique_name_dylibloader_wrapper_dbus
#define dbus_bus_get_unix_user dbus_bus_get_unix_user_dylibloader_wrapper_dbus
#define dbus_bus_get_id dbus_bus_get_id_dylibloader_wrapper_dbus
#define dbus_bus_request_name dbus_bus_request_name_dylibloader_wrapper_dbus
#define dbus_bus_release_name dbus_bus_release_name_dylibloader_wrapper_dbus
#define dbus_bus_name_has_owner dbus_bus_name_has_owner_dylibloader_wrapper_dbus
#define dbus_bus_start_service_by_name dbus_bus_start_service_by_name_dylibloader_wrapper_dbus
#define dbus_bus_add_match dbus_bus_add_match_dylibloader_wrapper_dbus
#define dbus_bus_remove_match dbus_bus_remove_match_dylibloader_wrapper_dbus
#define dbus_get_local_machine_id dbus_get_local_machine_id_dylibloader_wrapper_dbus
#define dbus_get_version dbus_get_version_dylibloader_wrapper_dbus
#define dbus_setenv dbus_setenv_dylibloader_wrapper_dbus
#define dbus_try_get_local_machine_id dbus_try_get_local_machine_id_dylibloader_wrapper_dbus
#define dbus_pending_call_ref dbus_pending_call_ref_dylibloader_wrapper_dbus
#define dbus_pending_call_unref dbus_pending_call_unref_dylibloader_wrapper_dbus
#define dbus_pending_call_set_notify dbus_pending_call_set_notify_dylibloader_wrapper_dbus
#define dbus_pending_call_cancel dbus_pending_call_cancel_dylibloader_wrapper_dbus
#define dbus_pending_call_get_completed dbus_pending_call_get_completed_dylibloader_wrapper_dbus
#define dbus_pending_call_steal_reply dbus_pending_call_steal_reply_dylibloader_wrapper_dbus
#define dbus_pending_call_block dbus_pending_call_block_dylibloader_wrapper_dbus
#define dbus_pending_call_allocate_data_slot dbus_pending_call_allocate_data_slot_dylibloader_wrapper_dbus
#define dbus_pending_call_free_data_slot dbus_pending_call_free_data_slot_dylibloader_wrapper_dbus
#define dbus_pending_call_set_data dbus_pending_call_set_data_dylibloader_wrapper_dbus
#define dbus_pending_call_get_data dbus_pending_call_get_data_dylibloader_wrapper_dbus
#define dbus_server_listen dbus_server_listen_dylibloader_wrapper_dbus
#define dbus_server_ref dbus_server_ref_dylibloader_wrapper_dbus
#define dbus_server_unref dbus_server_unref_dylibloader_wrapper_dbus
#define dbus_server_disconnect dbus_server_disconnect_dylibloader_wrapper_dbus
#define dbus_server_get_is_connected dbus_server_get_is_connected_dylibloader_wrapper_dbus
#define dbus_server_get_address dbus_server_get_address_dylibloader_wrapper_dbus
#define dbus_server_get_id dbus_server_get_id_dylibloader_wrapper_dbus
#define dbus_server_set_new_connection_function dbus_server_set_new_connection_function_dylibloader_wrapper_dbus
#define dbus_server_set_watch_functions dbus_server_set_watch_functions_dylibloader_wrapper_dbus
#define dbus_server_set_timeout_functions dbus_server_set_timeout_functions_dylibloader_wrapper_dbus
#define dbus_server_set_auth_mechanisms dbus_server_set_auth_mechanisms_dylibloader_wrapper_dbus
#define dbus_server_allocate_data_slot dbus_server_allocate_data_slot_dylibloader_wrapper_dbus
#define dbus_server_free_data_slot dbus_server_free_data_slot_dylibloader_wrapper_dbus
#define dbus_server_set_data dbus_server_set_data_dylibloader_wrapper_dbus
#define dbus_server_get_data dbus_server_get_data_dylibloader_wrapper_dbus
#define dbus_signature_iter_init dbus_signature_iter_init_dylibloader_wrapper_dbus
#define dbus_signature_iter_get_current_type dbus_signature_iter_get_current_type_dylibloader_wrapper_dbus
#define dbus_signature_iter_get_signature dbus_signature_iter_get_signature_dylibloader_wrapper_dbus
#define dbus_signature_iter_get_element_type dbus_signature_iter_get_element_type_dylibloader_wrapper_dbus
#define dbus_signature_iter_next dbus_signature_iter_next_dylibloader_wrapper_dbus
#define dbus_signature_iter_recurse dbus_signature_iter_recurse_dylibloader_wrapper_dbus
#define dbus_signature_validate dbus_signature_validate_dylibloader_wrapper_dbus
#define dbus_signature_validate_single dbus_signature_validate_single_dylibloader_wrapper_dbus
#define dbus_type_is_valid dbus_type_is_valid_dylibloader_wrapper_dbus
#define dbus_type_is_basic dbus_type_is_basic_dylibloader_wrapper_dbus
#define dbus_type_is_container dbus_type_is_container_dylibloader_wrapper_dbus
#define dbus_type_is_fixed dbus_type_is_fixed_dylibloader_wrapper_dbus
#define dbus_validate_path dbus_validate_path_dylibloader_wrapper_dbus
#define dbus_validate_interface dbus_validate_interface_dylibloader_wrapper_dbus
#define dbus_validate_member dbus_validate_member_dylibloader_wrapper_dbus
#define dbus_validate_error_name dbus_validate_error_name_dylibloader_wrapper_dbus
#define dbus_validate_bus_name dbus_validate_bus_name_dylibloader_wrapper_dbus
#define dbus_validate_utf8 dbus_validate_utf8_dylibloader_wrapper_dbus
#define dbus_threads_init dbus_threads_init_dylibloader_wrapper_dbus
#define dbus_threads_init_default dbus_threads_init_default_dylibloader_wrapper_dbus
extern void (*dbus_error_init_dylibloader_wrapper_dbus)( DBusError*);
extern void (*dbus_error_free_dylibloader_wrapper_dbus)( DBusError*);
extern void (*dbus_set_error_dylibloader_wrapper_dbus)( DBusError*,const char*,const char*,...);
extern void (*dbus_set_error_const_dylibloader_wrapper_dbus)( DBusError*,const char*,const char*);
extern void (*dbus_move_error_dylibloader_wrapper_dbus)( DBusError*, DBusError*);
extern dbus_bool_t (*dbus_error_has_name_dylibloader_wrapper_dbus)(const DBusError*,const char*);
extern dbus_bool_t (*dbus_error_is_set_dylibloader_wrapper_dbus)(const DBusError*);
extern dbus_bool_t (*dbus_parse_address_dylibloader_wrapper_dbus)(const char*, DBusAddressEntry***, int*, DBusError*);
extern const char* (*dbus_address_entry_get_value_dylibloader_wrapper_dbus)( DBusAddressEntry*,const char*);
extern const char* (*dbus_address_entry_get_method_dylibloader_wrapper_dbus)( DBusAddressEntry*);
extern void (*dbus_address_entries_free_dylibloader_wrapper_dbus)( DBusAddressEntry**);
extern char* (*dbus_address_escape_value_dylibloader_wrapper_dbus)(const char*);
extern char* (*dbus_address_unescape_value_dylibloader_wrapper_dbus)(const char*, DBusError*);
extern void* (*dbus_malloc_dylibloader_wrapper_dbus)( size_t);
extern void* (*dbus_malloc0_dylibloader_wrapper_dbus)( size_t);
extern void* (*dbus_realloc_dylibloader_wrapper_dbus)( void*, size_t);
extern void (*dbus_free_dylibloader_wrapper_dbus)( void*);
extern void (*dbus_free_string_array_dylibloader_wrapper_dbus)( char**);
extern void (*dbus_shutdown_dylibloader_wrapper_dbus)( void);
extern DBusMessage* (*dbus_message_new_dylibloader_wrapper_dbus)( int);
extern DBusMessage* (*dbus_message_new_method_call_dylibloader_wrapper_dbus)(const char*,const char*,const char*,const char*);
extern DBusMessage* (*dbus_message_new_method_return_dylibloader_wrapper_dbus)( DBusMessage*);
extern DBusMessage* (*dbus_message_new_signal_dylibloader_wrapper_dbus)(const char*,const char*,const char*);
extern DBusMessage* (*dbus_message_new_error_dylibloader_wrapper_dbus)( DBusMessage*,const char*,const char*);
extern DBusMessage* (*dbus_message_new_error_printf_dylibloader_wrapper_dbus)( DBusMessage*,const char*,const char*,...);
extern DBusMessage* (*dbus_message_copy_dylibloader_wrapper_dbus)(const DBusMessage*);
extern DBusMessage* (*dbus_message_ref_dylibloader_wrapper_dbus)( DBusMessage*);
extern void (*dbus_message_unref_dylibloader_wrapper_dbus)( DBusMessage*);
extern int (*dbus_message_get_type_dylibloader_wrapper_dbus)( DBusMessage*);
extern dbus_bool_t (*dbus_message_set_path_dylibloader_wrapper_dbus)( DBusMessage*,const char*);
extern const char* (*dbus_message_get_path_dylibloader_wrapper_dbus)( DBusMessage*);
extern dbus_bool_t (*dbus_message_has_path_dylibloader_wrapper_dbus)( DBusMessage*,const char*);
extern dbus_bool_t (*dbus_message_set_interface_dylibloader_wrapper_dbus)( DBusMessage*,const char*);
extern const char* (*dbus_message_get_interface_dylibloader_wrapper_dbus)( DBusMessage*);
extern dbus_bool_t (*dbus_message_has_interface_dylibloader_wrapper_dbus)( DBusMessage*,const char*);
extern dbus_bool_t (*dbus_message_set_member_dylibloader_wrapper_dbus)( DBusMessage*,const char*);
extern const char* (*dbus_message_get_member_dylibloader_wrapper_dbus)( DBusMessage*);
extern dbus_bool_t (*dbus_message_has_member_dylibloader_wrapper_dbus)( DBusMessage*,const char*);
extern dbus_bool_t (*dbus_message_set_error_name_dylibloader_wrapper_dbus)( DBusMessage*,const char*);
extern const char* (*dbus_message_get_error_name_dylibloader_wrapper_dbus)( DBusMessage*);
extern dbus_bool_t (*dbus_message_set_destination_dylibloader_wrapper_dbus)( DBusMessage*,const char*);
extern const char* (*dbus_message_get_destination_dylibloader_wrapper_dbus)( DBusMessage*);
extern dbus_bool_t (*dbus_message_set_sender_dylibloader_wrapper_dbus)( DBusMessage*,const char*);
extern const char* (*dbus_message_get_sender_dylibloader_wrapper_dbus)( DBusMessage*);
extern const char* (*dbus_message_get_signature_dylibloader_wrapper_dbus)( DBusMessage*);
extern void (*dbus_message_set_no_reply_dylibloader_wrapper_dbus)( DBusMessage*, dbus_bool_t);
extern dbus_bool_t (*dbus_message_get_no_reply_dylibloader_wrapper_dbus)( DBusMessage*);
extern dbus_bool_t (*dbus_message_is_method_call_dylibloader_wrapper_dbus)( DBusMessage*,const char*,const char*);
extern dbus_bool_t (*dbus_message_is_signal_dylibloader_wrapper_dbus)( DBusMessage*,const char*,const char*);
extern dbus_bool_t (*dbus_message_is_error_dylibloader_wrapper_dbus)( DBusMessage*,const char*);
extern dbus_bool_t (*dbus_message_has_destination_dylibloader_wrapper_dbus)( DBusMessage*,const char*);
extern dbus_bool_t (*dbus_message_has_sender_dylibloader_wrapper_dbus)( DBusMessage*,const char*);
extern dbus_bool_t (*dbus_message_has_signature_dylibloader_wrapper_dbus)( DBusMessage*,const char*);
extern dbus_uint32_t (*dbus_message_get_serial_dylibloader_wrapper_dbus)( DBusMessage*);
extern void (*dbus_message_set_serial_dylibloader_wrapper_dbus)( DBusMessage*, dbus_uint32_t);
extern dbus_bool_t (*dbus_message_set_reply_serial_dylibloader_wrapper_dbus)( DBusMessage*, dbus_uint32_t);
extern dbus_uint32_t (*dbus_message_get_reply_serial_dylibloader_wrapper_dbus)( DBusMessage*);
extern void (*dbus_message_set_auto_start_dylibloader_wrapper_dbus)( DBusMessage*, dbus_bool_t);
extern dbus_bool_t (*dbus_message_get_auto_start_dylibloader_wrapper_dbus)( DBusMessage*);
extern dbus_bool_t (*dbus_message_get_path_decomposed_dylibloader_wrapper_dbus)( DBusMessage*, char***);
extern dbus_bool_t (*dbus_message_append_args_dylibloader_wrapper_dbus)( DBusMessage*, int,...);
extern dbus_bool_t (*dbus_message_append_args_valist_dylibloader_wrapper_dbus)( DBusMessage*, int, va_list);
extern dbus_bool_t (*dbus_message_get_args_dylibloader_wrapper_dbus)( DBusMessage*, DBusError*, int,...);
extern dbus_bool_t (*dbus_message_get_args_valist_dylibloader_wrapper_dbus)( DBusMessage*, DBusError*, int, va_list);
extern dbus_bool_t (*dbus_message_contains_unix_fds_dylibloader_wrapper_dbus)( DBusMessage*);
extern void (*dbus_message_iter_init_closed_dylibloader_wrapper_dbus)( DBusMessageIter*);
extern dbus_bool_t (*dbus_message_iter_init_dylibloader_wrapper_dbus)( DBusMessage*, DBusMessageIter*);
extern dbus_bool_t (*dbus_message_iter_has_next_dylibloader_wrapper_dbus)( DBusMessageIter*);
extern dbus_bool_t (*dbus_message_iter_next_dylibloader_wrapper_dbus)( DBusMessageIter*);
extern char* (*dbus_message_iter_get_signature_dylibloader_wrapper_dbus)( DBusMessageIter*);
extern int (*dbus_message_iter_get_arg_type_dylibloader_wrapper_dbus)( DBusMessageIter*);
extern int (*dbus_message_iter_get_element_type_dylibloader_wrapper_dbus)( DBusMessageIter*);
extern void (*dbus_message_iter_recurse_dylibloader_wrapper_dbus)( DBusMessageIter*, DBusMessageIter*);
extern void (*dbus_message_iter_get_basic_dylibloader_wrapper_dbus)( DBusMessageIter*, void*);
extern int (*dbus_message_iter_get_element_count_dylibloader_wrapper_dbus)( DBusMessageIter*);
extern int (*dbus_message_iter_get_array_len_dylibloader_wrapper_dbus)( DBusMessageIter*);
extern void (*dbus_message_iter_get_fixed_array_dylibloader_wrapper_dbus)( DBusMessageIter*, void*, int*);
extern void (*dbus_message_iter_init_append_dylibloader_wrapper_dbus)( DBusMessage*, DBusMessageIter*);
extern dbus_bool_t (*dbus_message_iter_append_basic_dylibloader_wrapper_dbus)( DBusMessageIter*, int,const void*);
extern dbus_bool_t (*dbus_message_iter_append_fixed_array_dylibloader_wrapper_dbus)( DBusMessageIter*, int,const void*, int);
extern dbus_bool_t (*dbus_message_iter_open_container_dylibloader_wrapper_dbus)( DBusMessageIter*, int,const char*, DBusMessageIter*);
extern dbus_bool_t (*dbus_message_iter_close_container_dylibloader_wrapper_dbus)( DBusMessageIter*, DBusMessageIter*);
extern void (*dbus_message_iter_abandon_container_dylibloader_wrapper_dbus)( DBusMessageIter*, DBusMessageIter*);
extern void (*dbus_message_iter_abandon_container_if_open_dylibloader_wrapper_dbus)( DBusMessageIter*, DBusMessageIter*);
extern void (*dbus_message_lock_dylibloader_wrapper_dbus)( DBusMessage*);
extern dbus_bool_t (*dbus_set_error_from_message_dylibloader_wrapper_dbus)( DBusError*, DBusMessage*);
extern dbus_bool_t (*dbus_message_allocate_data_slot_dylibloader_wrapper_dbus)( dbus_int32_t*);
extern void (*dbus_message_free_data_slot_dylibloader_wrapper_dbus)( dbus_int32_t*);
extern dbus_bool_t (*dbus_message_set_data_dylibloader_wrapper_dbus)( DBusMessage*, dbus_int32_t, void*, DBusFreeFunction);
extern void* (*dbus_message_get_data_dylibloader_wrapper_dbus)( DBusMessage*, dbus_int32_t);
extern int (*dbus_message_type_from_string_dylibloader_wrapper_dbus)(const char*);
extern const char* (*dbus_message_type_to_string_dylibloader_wrapper_dbus)( int);
extern dbus_bool_t (*dbus_message_marshal_dylibloader_wrapper_dbus)( DBusMessage*, char**, int*);
extern DBusMessage* (*dbus_message_demarshal_dylibloader_wrapper_dbus)(const char*, int, DBusError*);
extern int (*dbus_message_demarshal_bytes_needed_dylibloader_wrapper_dbus)(const char*, int);
extern void (*dbus_message_set_allow_interactive_authorization_dylibloader_wrapper_dbus)( DBusMessage*, dbus_bool_t);
extern dbus_bool_t (*dbus_message_get_allow_interactive_authorization_dylibloader_wrapper_dbus)( DBusMessage*);
extern DBusConnection* (*dbus_connection_open_dylibloader_wrapper_dbus)(const char*, DBusError*);
extern DBusConnection* (*dbus_connection_open_private_dylibloader_wrapper_dbus)(const char*, DBusError*);
extern DBusConnection* (*dbus_connection_ref_dylibloader_wrapper_dbus)( DBusConnection*);
extern void (*dbus_connection_unref_dylibloader_wrapper_dbus)( DBusConnection*);
extern void (*dbus_connection_close_dylibloader_wrapper_dbus)( DBusConnection*);
extern dbus_bool_t (*dbus_connection_get_is_connected_dylibloader_wrapper_dbus)( DBusConnection*);
extern dbus_bool_t (*dbus_connection_get_is_authenticated_dylibloader_wrapper_dbus)( DBusConnection*);
extern dbus_bool_t (*dbus_connection_get_is_anonymous_dylibloader_wrapper_dbus)( DBusConnection*);
extern char* (*dbus_connection_get_server_id_dylibloader_wrapper_dbus)( DBusConnection*);
extern dbus_bool_t (*dbus_connection_can_send_type_dylibloader_wrapper_dbus)( DBusConnection*, int);
extern void (*dbus_connection_set_exit_on_disconnect_dylibloader_wrapper_dbus)( DBusConnection*, dbus_bool_t);
extern void (*dbus_connection_flush_dylibloader_wrapper_dbus)( DBusConnection*);
extern dbus_bool_t (*dbus_connection_read_write_dispatch_dylibloader_wrapper_dbus)( DBusConnection*, int);
extern dbus_bool_t (*dbus_connection_read_write_dylibloader_wrapper_dbus)( DBusConnection*, int);
extern DBusMessage* (*dbus_connection_borrow_message_dylibloader_wrapper_dbus)( DBusConnection*);
extern void (*dbus_connection_return_message_dylibloader_wrapper_dbus)( DBusConnection*, DBusMessage*);
extern void (*dbus_connection_steal_borrowed_message_dylibloader_wrapper_dbus)( DBusConnection*, DBusMessage*);
extern DBusMessage* (*dbus_connection_pop_message_dylibloader_wrapper_dbus)( DBusConnection*);
extern DBusDispatchStatus (*dbus_connection_get_dispatch_status_dylibloader_wrapper_dbus)( DBusConnection*);
extern DBusDispatchStatus (*dbus_connection_dispatch_dylibloader_wrapper_dbus)( DBusConnection*);
extern dbus_bool_t (*dbus_connection_has_messages_to_send_dylibloader_wrapper_dbus)( DBusConnection*);
extern dbus_bool_t (*dbus_connection_send_dylibloader_wrapper_dbus)( DBusConnection*, DBusMessage*, dbus_uint32_t*);
extern dbus_bool_t (*dbus_connection_send_with_reply_dylibloader_wrapper_dbus)( DBusConnection*, DBusMessage*, DBusPendingCall**, int);
extern DBusMessage* (*dbus_connection_send_with_reply_and_block_dylibloader_wrapper_dbus)( DBusConnection*, DBusMessage*, int, DBusError*);
extern dbus_bool_t (*dbus_connection_set_watch_functions_dylibloader_wrapper_dbus)( DBusConnection*, DBusAddWatchFunction, DBusRemoveWatchFunction, DBusWatchToggledFunction, void*, DBusFreeFunction);
extern dbus_bool_t (*dbus_connection_set_timeout_functions_dylibloader_wrapper_dbus)( DBusConnection*, DBusAddTimeoutFunction, DBusRemoveTimeoutFunction, DBusTimeoutToggledFunction, void*, DBusFreeFunction);
extern void (*dbus_connection_set_wakeup_main_function_dylibloader_wrapper_dbus)( DBusConnection*, DBusWakeupMainFunction, void*, DBusFreeFunction);
extern void (*dbus_connection_set_dispatch_status_function_dylibloader_wrapper_dbus)( DBusConnection*, DBusDispatchStatusFunction, void*, DBusFreeFunction);
extern dbus_bool_t (*dbus_connection_get_unix_user_dylibloader_wrapper_dbus)( DBusConnection*, unsigned long*);
extern dbus_bool_t (*dbus_connection_get_unix_process_id_dylibloader_wrapper_dbus)( DBusConnection*, unsigned long*);
extern dbus_bool_t (*dbus_connection_get_adt_audit_session_data_dylibloader_wrapper_dbus)( DBusConnection*, void**, dbus_int32_t*);
extern void (*dbus_connection_set_unix_user_function_dylibloader_wrapper_dbus)( DBusConnection*, DBusAllowUnixUserFunction, void*, DBusFreeFunction);
extern dbus_bool_t (*dbus_connection_get_windows_user_dylibloader_wrapper_dbus)( DBusConnection*, char**);
extern void (*dbus_connection_set_windows_user_function_dylibloader_wrapper_dbus)( DBusConnection*, DBusAllowWindowsUserFunction, void*, DBusFreeFunction);
extern void (*dbus_connection_set_allow_anonymous_dylibloader_wrapper_dbus)( DBusConnection*, dbus_bool_t);
extern void (*dbus_connection_set_route_peer_messages_dylibloader_wrapper_dbus)( DBusConnection*, dbus_bool_t);
extern dbus_bool_t (*dbus_connection_add_filter_dylibloader_wrapper_dbus)( DBusConnection*, DBusHandleMessageFunction, void*, DBusFreeFunction);
extern void (*dbus_connection_remove_filter_dylibloader_wrapper_dbus)( DBusConnection*, DBusHandleMessageFunction, void*);
extern dbus_bool_t (*dbus_connection_allocate_data_slot_dylibloader_wrapper_dbus)( dbus_int32_t*);
extern void (*dbus_connection_free_data_slot_dylibloader_wrapper_dbus)( dbus_int32_t*);
extern dbus_bool_t (*dbus_connection_set_data_dylibloader_wrapper_dbus)( DBusConnection*, dbus_int32_t, void*, DBusFreeFunction);
extern void* (*dbus_connection_get_data_dylibloader_wrapper_dbus)( DBusConnection*, dbus_int32_t);
extern void (*dbus_connection_set_change_sigpipe_dylibloader_wrapper_dbus)( dbus_bool_t);
extern void (*dbus_connection_set_max_message_size_dylibloader_wrapper_dbus)( DBusConnection*, long);
extern long (*dbus_connection_get_max_message_size_dylibloader_wrapper_dbus)( DBusConnection*);
extern void (*dbus_connection_set_max_received_size_dylibloader_wrapper_dbus)( DBusConnection*, long);
extern long (*dbus_connection_get_max_received_size_dylibloader_wrapper_dbus)( DBusConnection*);
extern void (*dbus_connection_set_max_message_unix_fds_dylibloader_wrapper_dbus)( DBusConnection*, long);
extern long (*dbus_connection_get_max_message_unix_fds_dylibloader_wrapper_dbus)( DBusConnection*);
extern void (*dbus_connection_set_max_received_unix_fds_dylibloader_wrapper_dbus)( DBusConnection*, long);
extern long (*dbus_connection_get_max_received_unix_fds_dylibloader_wrapper_dbus)( DBusConnection*);
extern long (*dbus_connection_get_outgoing_size_dylibloader_wrapper_dbus)( DBusConnection*);
extern long (*dbus_connection_get_outgoing_unix_fds_dylibloader_wrapper_dbus)( DBusConnection*);
extern DBusPreallocatedSend* (*dbus_connection_preallocate_send_dylibloader_wrapper_dbus)( DBusConnection*);
extern void (*dbus_connection_free_preallocated_send_dylibloader_wrapper_dbus)( DBusConnection*, DBusPreallocatedSend*);
extern void (*dbus_connection_send_preallocated_dylibloader_wrapper_dbus)( DBusConnection*, DBusPreallocatedSend*, DBusMessage*, dbus_uint32_t*);
extern dbus_bool_t (*dbus_connection_try_register_object_path_dylibloader_wrapper_dbus)( DBusConnection*,const char*,const DBusObjectPathVTable*, void*, DBusError*);
extern dbus_bool_t (*dbus_connection_register_object_path_dylibloader_wrapper_dbus)( DBusConnection*,const char*,const DBusObjectPathVTable*, void*);
extern dbus_bool_t (*dbus_connection_try_register_fallback_dylibloader_wrapper_dbus)( DBusConnection*,const char*,const DBusObjectPathVTable*, void*, DBusError*);
extern dbus_bool_t (*dbus_connection_register_fallback_dylibloader_wrapper_dbus)( DBusConnection*,const char*,const DBusObjectPathVTable*, void*);
extern dbus_bool_t (*dbus_connection_unregister_object_path_dylibloader_wrapper_dbus)( DBusConnection*,const char*);
extern dbus_bool_t (*dbus_connection_get_object_path_data_dylibloader_wrapper_dbus)( DBusConnection*,const char*, void**);
extern dbus_bool_t (*dbus_connection_list_registered_dylibloader_wrapper_dbus)( DBusConnection*,const char*, char***);
extern dbus_bool_t (*dbus_connection_get_unix_fd_dylibloader_wrapper_dbus)( DBusConnection*, int*);
extern dbus_bool_t (*dbus_connection_get_socket_dylibloader_wrapper_dbus)( DBusConnection*, int*);
extern int (*dbus_watch_get_fd_dylibloader_wrapper_dbus)( DBusWatch*);
extern int (*dbus_watch_get_unix_fd_dylibloader_wrapper_dbus)( DBusWatch*);
extern int (*dbus_watch_get_socket_dylibloader_wrapper_dbus)( DBusWatch*);
extern unsigned int (*dbus_watch_get_flags_dylibloader_wrapper_dbus)( DBusWatch*);
extern void* (*dbus_watch_get_data_dylibloader_wrapper_dbus)( DBusWatch*);
extern void (*dbus_watch_set_data_dylibloader_wrapper_dbus)( DBusWatch*, void*, DBusFreeFunction);
extern dbus_bool_t (*dbus_watch_handle_dylibloader_wrapper_dbus)( DBusWatch*, unsigned int);
extern dbus_bool_t (*dbus_watch_get_enabled_dylibloader_wrapper_dbus)( DBusWatch*);
extern int (*dbus_timeout_get_interval_dylibloader_wrapper_dbus)( DBusTimeout*);
extern void* (*dbus_timeout_get_data_dylibloader_wrapper_dbus)( DBusTimeout*);
extern void (*dbus_timeout_set_data_dylibloader_wrapper_dbus)( DBusTimeout*, void*, DBusFreeFunction);
extern dbus_bool_t (*dbus_timeout_handle_dylibloader_wrapper_dbus)( DBusTimeout*);
extern dbus_bool_t (*dbus_timeout_get_enabled_dylibloader_wrapper_dbus)( DBusTimeout*);
extern DBusConnection* (*dbus_bus_get_dylibloader_wrapper_dbus)( DBusBusType, DBusError*);
extern DBusConnection* (*dbus_bus_get_private_dylibloader_wrapper_dbus)( DBusBusType, DBusError*);
extern dbus_bool_t (*dbus_bus_register_dylibloader_wrapper_dbus)( DBusConnection*, DBusError*);
extern dbus_bool_t (*dbus_bus_set_unique_name_dylibloader_wrapper_dbus)( DBusConnection*,const char*);
extern const char* (*dbus_bus_get_unique_name_dylibloader_wrapper_dbus)( DBusConnection*);
extern unsigned long (*dbus_bus_get_unix_user_dylibloader_wrapper_dbus)( DBusConnection*,const char*, DBusError*);
extern char* (*dbus_bus_get_id_dylibloader_wrapper_dbus)( DBusConnection*, DBusError*);
extern int (*dbus_bus_request_name_dylibloader_wrapper_dbus)( DBusConnection*,const char*, unsigned int, DBusError*);
extern int (*dbus_bus_release_name_dylibloader_wrapper_dbus)( DBusConnection*,const char*, DBusError*);
extern dbus_bool_t (*dbus_bus_name_has_owner_dylibloader_wrapper_dbus)( DBusConnection*,const char*, DBusError*);
extern dbus_bool_t (*dbus_bus_start_service_by_name_dylibloader_wrapper_dbus)( DBusConnection*,const char*, dbus_uint32_t, dbus_uint32_t*, DBusError*);
extern void (*dbus_bus_add_match_dylibloader_wrapper_dbus)( DBusConnection*,const char*, DBusError*);
extern void (*dbus_bus_remove_match_dylibloader_wrapper_dbus)( DBusConnection*,const char*, DBusError*);
extern char* (*dbus_get_local_machine_id_dylibloader_wrapper_dbus)( void);
extern void (*dbus_get_version_dylibloader_wrapper_dbus)( int*, int*, int*);
extern dbus_bool_t (*dbus_setenv_dylibloader_wrapper_dbus)(const char*,const char*);
extern char* (*dbus_try_get_local_machine_id_dylibloader_wrapper_dbus)( DBusError*);
extern DBusPendingCall* (*dbus_pending_call_ref_dylibloader_wrapper_dbus)( DBusPendingCall*);
extern void (*dbus_pending_call_unref_dylibloader_wrapper_dbus)( DBusPendingCall*);
extern dbus_bool_t (*dbus_pending_call_set_notify_dylibloader_wrapper_dbus)( DBusPendingCall*, DBusPendingCallNotifyFunction, void*, DBusFreeFunction);
extern void (*dbus_pending_call_cancel_dylibloader_wrapper_dbus)( DBusPendingCall*);
extern dbus_bool_t (*dbus_pending_call_get_completed_dylibloader_wrapper_dbus)( DBusPendingCall*);
extern DBusMessage* (*dbus_pending_call_steal_reply_dylibloader_wrapper_dbus)( DBusPendingCall*);
extern void (*dbus_pending_call_block_dylibloader_wrapper_dbus)( DBusPendingCall*);
extern dbus_bool_t (*dbus_pending_call_allocate_data_slot_dylibloader_wrapper_dbus)( dbus_int32_t*);
extern void (*dbus_pending_call_free_data_slot_dylibloader_wrapper_dbus)( dbus_int32_t*);
extern dbus_bool_t (*dbus_pending_call_set_data_dylibloader_wrapper_dbus)( DBusPendingCall*, dbus_int32_t, void*, DBusFreeFunction);
extern void* (*dbus_pending_call_get_data_dylibloader_wrapper_dbus)( DBusPendingCall*, dbus_int32_t);
extern DBusServer* (*dbus_server_listen_dylibloader_wrapper_dbus)(const char*, DBusError*);
extern DBusServer* (*dbus_server_ref_dylibloader_wrapper_dbus)( DBusServer*);
extern void (*dbus_server_unref_dylibloader_wrapper_dbus)( DBusServer*);
extern void (*dbus_server_disconnect_dylibloader_wrapper_dbus)( DBusServer*);
extern dbus_bool_t (*dbus_server_get_is_connected_dylibloader_wrapper_dbus)( DBusServer*);
extern char* (*dbus_server_get_address_dylibloader_wrapper_dbus)( DBusServer*);
extern char* (*dbus_server_get_id_dylibloader_wrapper_dbus)( DBusServer*);
extern void (*dbus_server_set_new_connection_function_dylibloader_wrapper_dbus)( DBusServer*, DBusNewConnectionFunction, void*, DBusFreeFunction);
extern dbus_bool_t (*dbus_server_set_watch_functions_dylibloader_wrapper_dbus)( DBusServer*, DBusAddWatchFunction, DBusRemoveWatchFunction, DBusWatchToggledFunction, void*, DBusFreeFunction);
extern dbus_bool_t (*dbus_server_set_timeout_functions_dylibloader_wrapper_dbus)( DBusServer*, DBusAddTimeoutFunction, DBusRemoveTimeoutFunction, DBusTimeoutToggledFunction, void*, DBusFreeFunction);
extern dbus_bool_t (*dbus_server_set_auth_mechanisms_dylibloader_wrapper_dbus)( DBusServer*,const char**);
extern dbus_bool_t (*dbus_server_allocate_data_slot_dylibloader_wrapper_dbus)( dbus_int32_t*);
extern void (*dbus_server_free_data_slot_dylibloader_wrapper_dbus)( dbus_int32_t*);
extern dbus_bool_t (*dbus_server_set_data_dylibloader_wrapper_dbus)( DBusServer*, int, void*, DBusFreeFunction);
extern void* (*dbus_server_get_data_dylibloader_wrapper_dbus)( DBusServer*, int);
extern void (*dbus_signature_iter_init_dylibloader_wrapper_dbus)( DBusSignatureIter*,const char*);
extern int (*dbus_signature_iter_get_current_type_dylibloader_wrapper_dbus)(const DBusSignatureIter*);
extern char* (*dbus_signature_iter_get_signature_dylibloader_wrapper_dbus)(const DBusSignatureIter*);
extern int (*dbus_signature_iter_get_element_type_dylibloader_wrapper_dbus)(const DBusSignatureIter*);
extern dbus_bool_t (*dbus_signature_iter_next_dylibloader_wrapper_dbus)( DBusSignatureIter*);
extern void (*dbus_signature_iter_recurse_dylibloader_wrapper_dbus)(const DBusSignatureIter*, DBusSignatureIter*);
extern dbus_bool_t (*dbus_signature_validate_dylibloader_wrapper_dbus)(const char*, DBusError*);
extern dbus_bool_t (*dbus_signature_validate_single_dylibloader_wrapper_dbus)(const char*, DBusError*);
extern dbus_bool_t (*dbus_type_is_valid_dylibloader_wrapper_dbus)( int);
extern dbus_bool_t (*dbus_type_is_basic_dylibloader_wrapper_dbus)( int);
extern dbus_bool_t (*dbus_type_is_container_dylibloader_wrapper_dbus)( int);
extern dbus_bool_t (*dbus_type_is_fixed_dylibloader_wrapper_dbus)( int);
extern dbus_bool_t (*dbus_validate_path_dylibloader_wrapper_dbus)(const char*, DBusError*);
extern dbus_bool_t (*dbus_validate_interface_dylibloader_wrapper_dbus)(const char*, DBusError*);
extern dbus_bool_t (*dbus_validate_member_dylibloader_wrapper_dbus)(const char*, DBusError*);
extern dbus_bool_t (*dbus_validate_error_name_dylibloader_wrapper_dbus)(const char*, DBusError*);
extern dbus_bool_t (*dbus_validate_bus_name_dylibloader_wrapper_dbus)(const char*, DBusError*);
extern dbus_bool_t (*dbus_validate_utf8_dylibloader_wrapper_dbus)(const char*, DBusError*);
extern dbus_bool_t (*dbus_threads_init_dylibloader_wrapper_dbus)(const DBusThreadFunctions*);
extern dbus_bool_t (*dbus_threads_init_default_dylibloader_wrapper_dbus)( void);
int initialize_dbus(int verbose);
#ifdef __cplusplus
}
#endif
#endif
#endif // defined(LINUXBSD_ENABLED)

#if defined(ANDROID_ENABLED)

#endif // !VOLTAIRE_GAME_MODULE
#endif // PLATFORM_LINUXBSD_OS_DRIVERS_HH
