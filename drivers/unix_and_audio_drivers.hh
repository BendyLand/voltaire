/**************************************************************************/
/*  unix_and_audio_drivers.hh                                             */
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
#ifndef DRIVERS_UNIX_AND_AUDIO_DRIVERS_HH
#define DRIVERS_UNIX_AND_AUDIO_DRIVERS_HH

#include "servers/display/display_server.hh"

#ifndef VOLTAIRE_GAME_MODULE
#ifdef UNIX_ENABLED

#include <sys/types.h>

#if defined(__GLIBC__) || defined(WEB_ENABLED)
#include <iconv.h>
#include <langinfo.h>
#define gd_iconv_t iconv_t
#define gd_iconv_open iconv_open
#define gd_iconv iconv
#define gd_iconv_close iconv_close
#else
typedef void* gd_iconv_t;
typedef gd_iconv_t (*PIConvOpen)(const char*, const char*);
typedef size_t (*PIConv)(gd_iconv_t, char**, size_t*, char**, size_t*);
typedef int (*PIConvClose)(gd_iconv_t);
typedef const char* (*PIConvLocaleCharset)();
#endif

class OS_Unix
{
public:
	OS_Unix() = delete;
	~OS_Unix() = delete;
	OS_Unix(const OS_Unix&) = delete;
	OS_Unix& operator=(const OS_Unix&) = delete;

	using ProcessInfo = Pair<bool, int>;

private:
	static inline HashMap<ProcessID, ProcessInfo>* process_map = nullptr;
	static inline Mutex process_map_mutex;

#if defined(__GLIBC__) || defined(WEB_ENABLED)
	static inline bool _iconv_ok = true;
#else
	static inline bool _iconv_ok = false;
	static inline PIConvOpen gd_iconv_open = nullptr;
	static inline PIConv gd_iconv = nullptr;
	static inline PIConvClose gd_iconv_close = nullptr;
	static inline PIConvLocaleCharset gd_locale_charset = nullptr;

	static void _load_iconv();
#endif

	static int _wait_for_pid_completion(
		const pid_t p_pid, int* r_status, int p_options, pid_t* r_pid = nullptr);
	static bool _check_pid_is_running(const pid_t p_pid, int* r_status);

public:

	static void initialize();
	static void initialize_core();
	static int unix_initialize_audio(int p_audio_driver);
	static void finalize_core();

	static Vector<String> get_video_adapter_driver_info();

	static String get_stdin_string(int64_t p_buffer_size = 1024);
	static PackedByteArray get_stdin_buffer(int64_t p_buffer_size = 1024);
	static OS::StdHandleType get_stdin_type();
	static OS::StdHandleType get_stdout_type();
	static OS::StdHandleType get_stderr_type();

	static Error get_entropy(uint8_t* r_buffer, int p_bytes);

	static Error open_dynamic_library(
		const String& p_path, void*& p_library_handle, OS::GDExtensionData* p_data = nullptr);
	static Error close_dynamic_library(void* p_library_handle);
	static Error get_dynamic_library_symbol_handle(void* p_library_handle, const String& p_name,
		void*& p_symbol_handle, bool p_optional = false);

	static Error set_cwd(const String& p_cwd);
	static String get_cwd();

	static String get_name();
	static String get_distribution_name();
	static String get_version();

	static String get_temp_path();

	static OS::DateTime get_datetime(bool p_utc);
	static OS::TimeZoneInfo get_time_zone_info();

	static double get_unix_time();

	static void delay_usec(uint32_t p_usec);
	static uint64_t get_ticks_usec();

	static String multibyte_to_string(const String& p_encoding, const PackedByteArray& p_array);
	static PackedByteArray string_to_multibyte(const String& p_encoding, const String& p_string);

	static Error execute(const String& p_path, const List<String>& p_arguments,
		String* r_pipe = nullptr, int* r_exitcode = nullptr, bool read_stderr = false,
		Mutex* p_pipe_mutex = nullptr, bool p_open_console = false);
	static Error create_process(const String& p_path, const List<String>& p_arguments,
		ProcessID* r_child_id = nullptr, bool p_open_console = false);
	static Error kill(const ProcessID& p_pid);
	static int get_process_id();
	static bool is_process_running(const ProcessID& p_pid);
	static int get_process_exit_code(const ProcessID& p_pid);

	static bool has_environment(const String& p_var);
	static String get_environment(const String& p_var);
	static void set_environment(const String& p_var, const String& p_value);
	static void unset_environment(const String& p_var);

	static String get_locale();

	static void initialize_debugging();

	static String get_executable_path();
	static String get_user_data_dir(const String& p_user_dir);

	static String expand_path(const String& p_path);
};

#endif // UNIX_ENABLED

#if defined(UNIX_ENABLED)

#include <cstdio>

struct FileAccessUnix
{
	FileAccess* _owner = nullptr;
	FILE* f = nullptr;
	int flags = 0;
	mutable Error last_error = OK;
	String save_path;
	String path;
	String path_src;

	void check_errors(bool p_write = false) const;
	void _close();
	String fix_path(const String& p_path) const;

#if defined(TOOLS_ENABLED)
	String get_real_path() const;
#endif

	typedef void (*CloseNotificationFunc)(const String& p_file, int p_flags);
	static CloseNotificationFunc close_notification_func;

	Error open_internal(const String& p_path, int p_mode_flags);
	bool is_open() const;

	String get_path() const;
	String get_path_absolute() const;

	void seek(uint64_t p_position);
	void seek_end(int64_t p_position = 0);
	uint64_t get_position() const;
	uint64_t get_length() const;

	bool eof_reached() const;
	uint64_t get_buffer(uint8_t* p_dst, uint64_t p_length) const;
	Error get_error() const;

	Error resize(int64_t p_length);
	void flush();
	bool store_buffer(const uint8_t* p_src, uint64_t p_length);

	bool file_exists(const String& p_path);

	uint64_t _get_modified_time(const String& p_file);
	uint64_t _get_access_time(const String& p_file);
	int64_t _get_size(const String& p_file);
	uint32_t _get_unix_permissions(const String& p_file);
	Error _set_unix_permissions(const String& p_file, uint32_t p_permissions);

	bool _get_hidden_attribute(const String& p_file);
	Error _set_hidden_attribute(const String& p_file, bool p_hidden);
	bool _get_read_only_attribute(const String& p_file);
	Error _set_read_only_attribute(const String& p_file, bool p_ro);

	PackedByteArray _get_extended_attribute(
		const String& p_file, const String& p_attribute_name);
	Error _set_extended_attribute(const String& p_file, const String& p_attribute_name,
		const PackedByteArray& p_data);
	Error _remove_extended_attribute(
		const String& p_file, const String& p_attribute_name);
	PackedStringArray _get_extended_attributes_list(const String& p_file);

	void close();

	FileAccessUnix() = default;
	~FileAccessUnix();

	static Ref<FileAccess> create();
};

#endif // UNIX_ENABLED

#if defined(UNIX_ENABLED) && !defined(UNIX_SOCKET_UNAVAILABLE)

#include <sys/socket.h>
#include <sys/un.h>


#endif // UNIX_ENABLED && !UNIX_SOCKET_UNAVAILABLE

#if defined(UNIX_ENABLED)

#include <dirent.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>

struct DirAccessUnix
{
	DirAccess* _owner = nullptr;
	DIR* dir_stream = nullptr;
	bool _cisdir = false;
	bool _cishidden = false;
	String current_dir;

#ifdef MACOS_ENABLED
	String fix_unicode_name(const char* p_name) const;
#else
	String fix_unicode_name(const char* p_name) const { return String::utf8(p_name); }
#endif

	bool is_hidden(const String& p_name);
	String fix_path(const String& p_path) const;

	typedef void (*RemoveNotificationFunc)(const String& p_file);
	static RemoveNotificationFunc remove_notification_func;

	Error list_dir_begin();
	String get_next();
	bool current_is_dir() const;
	bool current_is_hidden() const;
	void list_dir_end();

	int get_drive_count();
	String get_drive(int p_drive);
	int get_current_drive();
	bool drives_are_shortcuts();

	Error change_dir(String p_dir);
	String get_current_dir(bool p_include_drive = true) const;
	Error make_dir(String p_dir);

	bool file_exists(String p_file);
	bool dir_exists(String p_dir);
	bool is_readable(String p_dir);
	bool is_writable(String p_dir);

	uint64_t get_modified_time(String p_file);

	Error rename(String p_path, String p_new_path);
	Error remove(String p_path);

	bool is_link(String p_file);
	String read_link(String p_file);
	Error create_link(String p_source, String p_target);

	bool is_case_sensitive(const String& p_path) const;
	bool is_equivalent(const String& p_path_a, const String& p_path_b) const;

	uint64_t get_space_left();
	String get_filesystem_type() const;
#ifdef MACOS_ENABLED
	bool is_bundle(const String& p_file) const;
#endif

	explicit DirAccessUnix(DirAccess* p_owner = nullptr);
	~DirAccessUnix();

	static Ref<DirAccess> create();
};

#endif // UNIX_ENABLED

#if defined(COREAUDIO_ENABLED)
#ifdef COREAUDIO_ENABLED

#import <AudioUnit/AudioUnit.h>
#ifdef MACOS_ENABLED
#import <CoreAudio/AudioHardware.h>
#else
#import <AVFoundation/AVFoundation.h>
#endif

class AudioDriverCoreAudio : public AudioDriver {
	AudioComponentInstance audio_unit = nullptr;
	AudioComponentInstance input_unit = nullptr;

	bool active = false;
	Mutex mutex;

	String output_device_name = "Default";
	String input_device_name = "Default";

	int mix_rate = 0;
	int capture_mix_rate = 0;
	unsigned int channels = 2;
	unsigned int capture_channels = 2;
	unsigned int buffer_frames = 0;
	unsigned int capture_buffer_frames = 0;

	Vector<int32_t> samples_in;
	unsigned int buffer_size = 0;

#ifdef MACOS_ENABLED
	PackedStringArray _get_device_list(bool capture = false);
	void _set_device(const String &output_device, bool capture = false);

	static OSStatus input_device_address_cb(AudioObjectID inObjectID,
			UInt32 inNumberAddresses, const AudioObjectPropertyAddress *inAddresses,
			void *inClientData);

	static OSStatus output_device_address_cb(AudioObjectID inObjectID,
			UInt32 inNumberAddresses, const AudioObjectPropertyAddress *inAddresses,
			void *inClientData);
#endif

	static OSStatus output_callback(void *inRefCon,
			AudioUnitRenderActionFlags *ioActionFlags,
			const AudioTimeStamp *inTimeStamp,
			UInt32 inBusNumber, UInt32 inNumberFrames,
			AudioBufferList *ioData);

	static OSStatus input_callback(void *inRefCon,
			AudioUnitRenderActionFlags *ioActionFlags,
			const AudioTimeStamp *inTimeStamp,
			UInt32 inBusNumber, UInt32 inNumberFrames,
			AudioBufferList *ioData);

	Error init_input_device();
	void finish_input_device();

public:
	virtual const char *get_name() const override {
		return "CoreAudio";
	}

	virtual Error init() override;
	virtual void start() override;
	virtual int get_mix_rate() const override;
	virtual int get_input_mix_rate() const override;
	virtual SpeakerMode get_speaker_mode() const override;

	virtual void lock() override;
	virtual void unlock() override;
	virtual void finish() override;

#ifdef MACOS_ENABLED
	virtual PackedStringArray get_output_device_list() override;
	virtual String get_output_device() override;
	virtual void set_output_device(const String &p_name) override;

	virtual PackedStringArray get_input_device_list() override;
	virtual String get_input_device() override;
	virtual void set_input_device(const String &p_name) override;
#endif

	virtual Error input_start() override;
	virtual Error input_stop() override;

	bool try_lock();
	void stop();

	AudioDriverCoreAudio();
	~AudioDriverCoreAudio() {}
};

#endif // COREAUDIO_ENABLED

#ifdef __OBJC__
#import <Foundation/NSString.h>
#elif defined(METAL_ENABLED)
#include <Foundation/NSString.hpp>
#endif

class String;
template <typename T>
class CharStringT;

using CharString = CharStringT<char>;

template <typename T>
class Span;

namespace conv {

#ifdef __OBJC__
/**
 * Converts a Godot String to an NSString without allocating an intermediate UTF-8 buffer.
 * */
NSString *to_nsstring(const String &p_str);
/**
 * Converts a Godot String to an NSString without allocating an intermediate UTF-8 buffer.
 * */
NSString *to_nsstring(Span<char> p_str);
/**
 * Converts a Godot CharString to an NSString without allocating an intermediate UTF-8 buffer.
 * */
NSString *to_nsstring(const CharString &p_str);
/**
 * Converts an NSString to a Godot String without allocating intermediate buffers.
 * */
String to_string(NSString *p_str);
#elif defined(METAL_ENABLED)
/**
 * Converts a Godot String to an NSString without allocating an intermediate UTF-8 buffer.
 * */
NS::String *to_nsstring(const String &p_str);
/**
 * Converts a Godot String to an NSString without allocating an intermediate UTF-8 buffer.
 * */
NS::String *to_nsstring(Span<char> p_str);
/**
 * Converts a Godot CharString to an NSString without allocating an intermediate UTF-8 buffer.
 * */
NS::String *to_nsstring(const CharString &p_str);
/**
 * Converts an NSString to a Godot String without allocating intermediate buffers.
 * */
String to_string(NS::String *p_str);

#endif

} //namespace conv
#endif // defined(COREAUDIO_ENABLED)


#if defined(MACOS_ENABLED)
#ifdef COREMIDI_ENABLED

#import <CoreMIDI/CoreMIDI.h>

#include <cstdio>

namespace MIDIDriverCoreMidi
{
void read(const MIDIPacketList* packet_list, void* read_proc_ref_con, void* src_conn_ref_con);
void initialize();
void finalize();
Error open();
void close();
} // namespace MIDIDriverCoreMidi

#endif // COREMIDI_ENABLED

class JoypadSDL;

#endif // defined(MACOS_ENABLED)

#if defined(LINUXBSD_ENABLED)
#ifdef ALSA_ENABLED


typedef struct _snd_pcm snd_pcm_t;
typedef unsigned long snd_pcm_uframes_t;

class AudioDriverALSA : public AudioDriver {
	Thread thread;
	Mutex mutex;

	snd_pcm_t *pcm_handle = nullptr;

	String output_device_name = "Default";
	String new_output_device = "Default";

	Vector<int32_t> samples_in;
	Vector<int16_t> samples_out;

	Error init_output_device();
	void finish_output_device();

	static void thread_func(void *p_udata);

	unsigned int mix_rate = 0;
	SpeakerMode speaker_mode;

	snd_pcm_uframes_t buffer_frames;
	snd_pcm_uframes_t buffer_size;
	snd_pcm_uframes_t period_size;
	int channels = 0;

	SafeFlag active;
	SafeFlag exit_thread;

public:
	virtual const char *get_name() const override {
		return "ALSA";
	}

	virtual Error init() override;
	virtual void start() override;
	virtual int get_mix_rate() const override;
	virtual SpeakerMode get_speaker_mode() const override;

	virtual void lock() override;
	virtual void unlock() override;
	virtual void finish() override;

	virtual PackedStringArray get_output_device_list() override;
	virtual String get_output_device() override;
	virtual void set_output_device(const String &p_name) override;

	AudioDriverALSA() {}
	~AudioDriverALSA() {}
};

#endif // ALSA_ENABLED

#ifdef ALSAMIDI_ENABLED


typedef struct _snd_rawmidi snd_rawmidi_t;

namespace MIDIDriverALSAMidi
{
void initialize();
void finalize();
Error open();
void close();
} // namespace MIDIDriverALSAMidi

#endif // ALSAMIDI_ENABLED

#ifdef PULSEAUDIO_ENABLED


#ifdef SOWRAP_ENABLED
#ifndef DYLIBLOAD_WRAPPER_PULSE
#define DYLIBLOAD_WRAPPER_PULSE
// This file is generated. Do not edit!
// see https://github.com/hpvb/dynload-wrapper for details
// generated by generate-wrapper.py 0.3 on 2023-01-12 10:26:29
// flags: generate-wrapper.py --include ./thirdparty/linuxbsd_headers/pulse/pulseaudio.h --sys-include "thirdparty/linuxbsd_headers/pulse/pulseaudio.h" --soname libpulse.so.0 --omit-prefix _pa_ --init-name pulse --output-header ./drivers/pulseaudio/pulse-so_wrap.h --output-implementation ./drivers/pulseaudio/pulse-so_wrap.c
//
#include <stdint.h>

#define pa_get_library_version pa_get_library_version_dylibloader_orig_pulse
#define pa_bytes_per_second pa_bytes_per_second_dylibloader_orig_pulse
#define pa_frame_size pa_frame_size_dylibloader_orig_pulse
#define pa_sample_size pa_sample_size_dylibloader_orig_pulse
#define pa_sample_size_of_format pa_sample_size_of_format_dylibloader_orig_pulse
#define pa_bytes_to_usec pa_bytes_to_usec_dylibloader_orig_pulse
#define pa_usec_to_bytes pa_usec_to_bytes_dylibloader_orig_pulse
#define pa_sample_spec_init pa_sample_spec_init_dylibloader_orig_pulse
#define pa_sample_format_valid pa_sample_format_valid_dylibloader_orig_pulse
#define pa_sample_rate_valid pa_sample_rate_valid_dylibloader_orig_pulse
#define pa_channels_valid pa_channels_valid_dylibloader_orig_pulse
#define pa_sample_spec_valid pa_sample_spec_valid_dylibloader_orig_pulse
#define pa_sample_spec_equal pa_sample_spec_equal_dylibloader_orig_pulse
#define pa_sample_format_to_string pa_sample_format_to_string_dylibloader_orig_pulse
#define pa_parse_sample_format pa_parse_sample_format_dylibloader_orig_pulse
#define pa_sample_spec_snprint pa_sample_spec_snprint_dylibloader_orig_pulse
#define pa_bytes_snprint pa_bytes_snprint_dylibloader_orig_pulse
#define pa_sample_format_is_le pa_sample_format_is_le_dylibloader_orig_pulse
#define pa_sample_format_is_be pa_sample_format_is_be_dylibloader_orig_pulse
#define pa_direction_valid pa_direction_valid_dylibloader_orig_pulse
#define pa_direction_to_string pa_direction_to_string_dylibloader_orig_pulse
#define pa_mainloop_api_once pa_mainloop_api_once_dylibloader_orig_pulse
#define pa_proplist_new pa_proplist_new_dylibloader_orig_pulse
#define pa_proplist_free pa_proplist_free_dylibloader_orig_pulse
#define pa_proplist_key_valid pa_proplist_key_valid_dylibloader_orig_pulse
#define pa_proplist_sets pa_proplist_sets_dylibloader_orig_pulse
#define pa_proplist_setp pa_proplist_setp_dylibloader_orig_pulse
#define pa_proplist_setf pa_proplist_setf_dylibloader_orig_pulse
#define pa_proplist_set pa_proplist_set_dylibloader_orig_pulse
#define pa_proplist_gets pa_proplist_gets_dylibloader_orig_pulse
#define pa_proplist_get pa_proplist_get_dylibloader_orig_pulse
#define pa_proplist_update pa_proplist_update_dylibloader_orig_pulse
#define pa_proplist_unset pa_proplist_unset_dylibloader_orig_pulse
#define pa_proplist_unset_many pa_proplist_unset_many_dylibloader_orig_pulse
#define pa_proplist_iterate pa_proplist_iterate_dylibloader_orig_pulse
#define pa_proplist_to_string pa_proplist_to_string_dylibloader_orig_pulse
#define pa_proplist_to_string_sep pa_proplist_to_string_sep_dylibloader_orig_pulse
#define pa_proplist_from_string pa_proplist_from_string_dylibloader_orig_pulse
#define pa_proplist_contains pa_proplist_contains_dylibloader_orig_pulse
#define pa_proplist_clear pa_proplist_clear_dylibloader_orig_pulse
#define pa_proplist_copy pa_proplist_copy_dylibloader_orig_pulse
#define pa_proplist_size pa_proplist_size_dylibloader_orig_pulse
#define pa_proplist_isempty pa_proplist_isempty_dylibloader_orig_pulse
#define pa_proplist_equal pa_proplist_equal_dylibloader_orig_pulse
#define pa_channel_map_init pa_channel_map_init_dylibloader_orig_pulse
#define pa_channel_map_init_mono pa_channel_map_init_mono_dylibloader_orig_pulse
#define pa_channel_map_init_stereo pa_channel_map_init_stereo_dylibloader_orig_pulse
#define pa_channel_map_init_auto pa_channel_map_init_auto_dylibloader_orig_pulse
#define pa_channel_map_init_extend pa_channel_map_init_extend_dylibloader_orig_pulse
#define pa_channel_position_to_string pa_channel_position_to_string_dylibloader_orig_pulse
#define pa_channel_position_from_string pa_channel_position_from_string_dylibloader_orig_pulse
#define pa_channel_position_to_pretty_string pa_channel_position_to_pretty_string_dylibloader_orig_pulse
#define pa_channel_map_snprint pa_channel_map_snprint_dylibloader_orig_pulse
#define pa_channel_map_parse pa_channel_map_parse_dylibloader_orig_pulse
#define pa_channel_map_equal pa_channel_map_equal_dylibloader_orig_pulse
#define pa_channel_map_valid pa_channel_map_valid_dylibloader_orig_pulse
#define pa_channel_map_compatible pa_channel_map_compatible_dylibloader_orig_pulse
#define pa_channel_map_superset pa_channel_map_superset_dylibloader_orig_pulse
#define pa_channel_map_can_balance pa_channel_map_can_balance_dylibloader_orig_pulse
#define pa_channel_map_can_fade pa_channel_map_can_fade_dylibloader_orig_pulse
#define pa_channel_map_can_lfe_balance pa_channel_map_can_lfe_balance_dylibloader_orig_pulse
#define pa_channel_map_to_name pa_channel_map_to_name_dylibloader_orig_pulse
#define pa_channel_map_to_pretty_name pa_channel_map_to_pretty_name_dylibloader_orig_pulse
#define pa_channel_map_has_position pa_channel_map_has_position_dylibloader_orig_pulse
#define pa_channel_map_mask pa_channel_map_mask_dylibloader_orig_pulse
#define pa_encoding_to_string pa_encoding_to_string_dylibloader_orig_pulse
#define pa_encoding_from_string pa_encoding_from_string_dylibloader_orig_pulse
#define pa_format_info_new pa_format_info_new_dylibloader_orig_pulse
#define pa_format_info_copy pa_format_info_copy_dylibloader_orig_pulse
#define pa_format_info_free pa_format_info_free_dylibloader_orig_pulse
#define pa_format_info_valid pa_format_info_valid_dylibloader_orig_pulse
#define pa_format_info_is_pcm pa_format_info_is_pcm_dylibloader_orig_pulse
#define pa_format_info_is_compatible pa_format_info_is_compatible_dylibloader_orig_pulse
#define pa_format_info_snprint pa_format_info_snprint_dylibloader_orig_pulse
#define pa_format_info_from_string pa_format_info_from_string_dylibloader_orig_pulse
#define pa_format_info_from_sample_spec pa_format_info_from_sample_spec_dylibloader_orig_pulse
#define pa_format_info_to_sample_spec pa_format_info_to_sample_spec_dylibloader_orig_pulse
#define pa_format_info_get_prop_type pa_format_info_get_prop_type_dylibloader_orig_pulse
#define pa_format_info_get_prop_int pa_format_info_get_prop_int_dylibloader_orig_pulse
#define pa_format_info_get_prop_int_range pa_format_info_get_prop_int_range_dylibloader_orig_pulse
#define pa_format_info_get_prop_int_array pa_format_info_get_prop_int_array_dylibloader_orig_pulse
#define pa_format_info_get_prop_string pa_format_info_get_prop_string_dylibloader_orig_pulse
#define pa_format_info_get_prop_string_array pa_format_info_get_prop_string_array_dylibloader_orig_pulse
#define pa_format_info_free_string_array pa_format_info_free_string_array_dylibloader_orig_pulse
#define pa_format_info_set_prop_int pa_format_info_set_prop_int_dylibloader_orig_pulse
#define pa_format_info_set_prop_int_array pa_format_info_set_prop_int_array_dylibloader_orig_pulse
#define pa_format_info_set_prop_int_range pa_format_info_set_prop_int_range_dylibloader_orig_pulse
#define pa_format_info_set_prop_string pa_format_info_set_prop_string_dylibloader_orig_pulse
#define pa_format_info_set_prop_string_array pa_format_info_set_prop_string_array_dylibloader_orig_pulse
#define pa_format_info_set_sample_format pa_format_info_set_sample_format_dylibloader_orig_pulse
#define pa_format_info_set_rate pa_format_info_set_rate_dylibloader_orig_pulse
#define pa_format_info_set_channels pa_format_info_set_channels_dylibloader_orig_pulse
#define pa_format_info_set_channel_map pa_format_info_set_channel_map_dylibloader_orig_pulse
#define pa_operation_ref pa_operation_ref_dylibloader_orig_pulse
#define pa_operation_unref pa_operation_unref_dylibloader_orig_pulse
#define pa_operation_cancel pa_operation_cancel_dylibloader_orig_pulse
#define pa_operation_get_state pa_operation_get_state_dylibloader_orig_pulse
#define pa_operation_set_state_callback pa_operation_set_state_callback_dylibloader_orig_pulse
#define pa_context_new pa_context_new_dylibloader_orig_pulse
#define pa_context_new_with_proplist pa_context_new_with_proplist_dylibloader_orig_pulse
#define pa_context_unref pa_context_unref_dylibloader_orig_pulse
#define pa_context_ref pa_context_ref_dylibloader_orig_pulse
#define pa_context_set_state_callback pa_context_set_state_callback_dylibloader_orig_pulse
#define pa_context_set_event_callback pa_context_set_event_callback_dylibloader_orig_pulse
#define pa_context_errno pa_context_errno_dylibloader_orig_pulse
#define pa_context_is_pending pa_context_is_pending_dylibloader_orig_pulse
#define pa_context_get_state pa_context_get_state_dylibloader_orig_pulse
#define pa_context_connect pa_context_connect_dylibloader_orig_pulse
#define pa_context_disconnect pa_context_disconnect_dylibloader_orig_pulse
#define pa_context_drain pa_context_drain_dylibloader_orig_pulse
#define pa_context_exit_daemon pa_context_exit_daemon_dylibloader_orig_pulse
#define pa_context_set_default_sink pa_context_set_default_sink_dylibloader_orig_pulse
#define pa_context_set_default_source pa_context_set_default_source_dylibloader_orig_pulse
#define pa_context_is_local pa_context_is_local_dylibloader_orig_pulse
#define pa_context_set_name pa_context_set_name_dylibloader_orig_pulse
#define pa_context_get_server pa_context_get_server_dylibloader_orig_pulse
#define pa_context_get_protocol_version pa_context_get_protocol_version_dylibloader_orig_pulse
#define pa_context_get_server_protocol_version pa_context_get_server_protocol_version_dylibloader_orig_pulse
#define pa_context_proplist_update pa_context_proplist_update_dylibloader_orig_pulse
#define pa_context_proplist_remove pa_context_proplist_remove_dylibloader_orig_pulse
#define pa_context_get_index pa_context_get_index_dylibloader_orig_pulse
#define pa_context_rttime_new pa_context_rttime_new_dylibloader_orig_pulse
#define pa_context_rttime_restart pa_context_rttime_restart_dylibloader_orig_pulse
#define pa_context_get_tile_size pa_context_get_tile_size_dylibloader_orig_pulse
#define pa_context_load_cookie_from_file pa_context_load_cookie_from_file_dylibloader_orig_pulse
#define pa_cvolume_equal pa_cvolume_equal_dylibloader_orig_pulse
#define pa_cvolume_init pa_cvolume_init_dylibloader_orig_pulse
#define pa_cvolume_set pa_cvolume_set_dylibloader_orig_pulse
#define pa_cvolume_snprint pa_cvolume_snprint_dylibloader_orig_pulse
#define pa_sw_cvolume_snprint_dB pa_sw_cvolume_snprint_dB_dylibloader_orig_pulse
#define pa_cvolume_snprint_verbose pa_cvolume_snprint_verbose_dylibloader_orig_pulse
#define pa_volume_snprint pa_volume_snprint_dylibloader_orig_pulse
#define pa_sw_volume_snprint_dB pa_sw_volume_snprint_dB_dylibloader_orig_pulse
#define pa_volume_snprint_verbose pa_volume_snprint_verbose_dylibloader_orig_pulse
#define pa_cvolume_avg pa_cvolume_avg_dylibloader_orig_pulse
#define pa_cvolume_avg_mask pa_cvolume_avg_mask_dylibloader_orig_pulse
#define pa_cvolume_max pa_cvolume_max_dylibloader_orig_pulse
#define pa_cvolume_max_mask pa_cvolume_max_mask_dylibloader_orig_pulse
#define pa_cvolume_min pa_cvolume_min_dylibloader_orig_pulse
#define pa_cvolume_min_mask pa_cvolume_min_mask_dylibloader_orig_pulse
#define pa_cvolume_valid pa_cvolume_valid_dylibloader_orig_pulse
#define pa_cvolume_channels_equal_to pa_cvolume_channels_equal_to_dylibloader_orig_pulse
#define pa_sw_volume_multiply pa_sw_volume_multiply_dylibloader_orig_pulse
#define pa_sw_cvolume_multiply pa_sw_cvolume_multiply_dylibloader_orig_pulse
#define pa_sw_cvolume_multiply_scalar pa_sw_cvolume_multiply_scalar_dylibloader_orig_pulse
#define pa_sw_volume_divide pa_sw_volume_divide_dylibloader_orig_pulse
#define pa_sw_cvolume_divide pa_sw_cvolume_divide_dylibloader_orig_pulse
#define pa_sw_cvolume_divide_scalar pa_sw_cvolume_divide_scalar_dylibloader_orig_pulse
#define pa_sw_volume_from_dB pa_sw_volume_from_dB_dylibloader_orig_pulse
#define pa_sw_volume_to_dB pa_sw_volume_to_dB_dylibloader_orig_pulse
#define pa_sw_volume_from_linear pa_sw_volume_from_linear_dylibloader_orig_pulse
#define pa_sw_volume_to_linear pa_sw_volume_to_linear_dylibloader_orig_pulse
#define pa_cvolume_remap pa_cvolume_remap_dylibloader_orig_pulse
#define pa_cvolume_compatible pa_cvolume_compatible_dylibloader_orig_pulse
#define pa_cvolume_compatible_with_channel_map pa_cvolume_compatible_with_channel_map_dylibloader_orig_pulse
#define pa_cvolume_get_balance pa_cvolume_get_balance_dylibloader_orig_pulse
#define pa_cvolume_set_balance pa_cvolume_set_balance_dylibloader_orig_pulse
#define pa_cvolume_get_fade pa_cvolume_get_fade_dylibloader_orig_pulse
#define pa_cvolume_set_fade pa_cvolume_set_fade_dylibloader_orig_pulse
#define pa_cvolume_get_lfe_balance pa_cvolume_get_lfe_balance_dylibloader_orig_pulse
#define pa_cvolume_set_lfe_balance pa_cvolume_set_lfe_balance_dylibloader_orig_pulse
#define pa_cvolume_scale pa_cvolume_scale_dylibloader_orig_pulse
#define pa_cvolume_scale_mask pa_cvolume_scale_mask_dylibloader_orig_pulse
#define pa_cvolume_set_position pa_cvolume_set_position_dylibloader_orig_pulse
#define pa_cvolume_get_position pa_cvolume_get_position_dylibloader_orig_pulse
#define pa_cvolume_merge pa_cvolume_merge_dylibloader_orig_pulse
#define pa_cvolume_inc_clamp pa_cvolume_inc_clamp_dylibloader_orig_pulse
#define pa_cvolume_inc pa_cvolume_inc_dylibloader_orig_pulse
#define pa_cvolume_dec pa_cvolume_dec_dylibloader_orig_pulse
#define pa_stream_new pa_stream_new_dylibloader_orig_pulse
#define pa_stream_new_with_proplist pa_stream_new_with_proplist_dylibloader_orig_pulse
#define pa_stream_new_extended pa_stream_new_extended_dylibloader_orig_pulse
#define pa_stream_unref pa_stream_unref_dylibloader_orig_pulse
#define pa_stream_ref pa_stream_ref_dylibloader_orig_pulse
#define pa_stream_get_state pa_stream_get_state_dylibloader_orig_pulse
#define pa_stream_get_context pa_stream_get_context_dylibloader_orig_pulse
#define pa_stream_get_index pa_stream_get_index_dylibloader_orig_pulse
#define pa_stream_get_device_index pa_stream_get_device_index_dylibloader_orig_pulse
#define pa_stream_get_device_name pa_stream_get_device_name_dylibloader_orig_pulse
#define pa_stream_is_suspended pa_stream_is_suspended_dylibloader_orig_pulse
#define pa_stream_is_corked pa_stream_is_corked_dylibloader_orig_pulse
#define pa_stream_connect_playback pa_stream_connect_playback_dylibloader_orig_pulse
#define pa_stream_connect_record pa_stream_connect_record_dylibloader_orig_pulse
#define pa_stream_disconnect pa_stream_disconnect_dylibloader_orig_pulse
#define pa_stream_begin_write pa_stream_begin_write_dylibloader_orig_pulse
#define pa_stream_cancel_write pa_stream_cancel_write_dylibloader_orig_pulse
#define pa_stream_write pa_stream_write_dylibloader_orig_pulse
#define pa_stream_write_ext_free pa_stream_write_ext_free_dylibloader_orig_pulse
#define pa_stream_peek pa_stream_peek_dylibloader_orig_pulse
#define pa_stream_drop pa_stream_drop_dylibloader_orig_pulse
#define pa_stream_writable_size pa_stream_writable_size_dylibloader_orig_pulse
#define pa_stream_readable_size pa_stream_readable_size_dylibloader_orig_pulse
#define pa_stream_drain pa_stream_drain_dylibloader_orig_pulse
#define pa_stream_update_timing_info pa_stream_update_timing_info_dylibloader_orig_pulse
#define pa_stream_set_state_callback pa_stream_set_state_callback_dylibloader_orig_pulse
#define pa_stream_set_write_callback pa_stream_set_write_callback_dylibloader_orig_pulse
#define pa_stream_set_read_callback pa_stream_set_read_callback_dylibloader_orig_pulse
#define pa_stream_set_overflow_callback pa_stream_set_overflow_callback_dylibloader_orig_pulse
#define pa_stream_get_underflow_index pa_stream_get_underflow_index_dylibloader_orig_pulse
#define pa_stream_set_underflow_callback pa_stream_set_underflow_callback_dylibloader_orig_pulse
#define pa_stream_set_started_callback pa_stream_set_started_callback_dylibloader_orig_pulse
#define pa_stream_set_latency_update_callback pa_stream_set_latency_update_callback_dylibloader_orig_pulse
#define pa_stream_set_moved_callback pa_stream_set_moved_callback_dylibloader_orig_pulse
#define pa_stream_set_suspended_callback pa_stream_set_suspended_callback_dylibloader_orig_pulse
#define pa_stream_set_event_callback pa_stream_set_event_callback_dylibloader_orig_pulse
#define pa_stream_set_buffer_attr_callback pa_stream_set_buffer_attr_callback_dylibloader_orig_pulse
#define pa_stream_cork pa_stream_cork_dylibloader_orig_pulse
#define pa_stream_flush pa_stream_flush_dylibloader_orig_pulse
#define pa_stream_prebuf pa_stream_prebuf_dylibloader_orig_pulse
#define pa_stream_trigger pa_stream_trigger_dylibloader_orig_pulse
#define pa_stream_set_name pa_stream_set_name_dylibloader_orig_pulse
#define pa_stream_get_time pa_stream_get_time_dylibloader_orig_pulse
#define pa_stream_get_latency pa_stream_get_latency_dylibloader_orig_pulse
#define pa_stream_get_timing_info pa_stream_get_timing_info_dylibloader_orig_pulse
#define pa_stream_get_sample_spec pa_stream_get_sample_spec_dylibloader_orig_pulse
#define pa_stream_get_channel_map pa_stream_get_channel_map_dylibloader_orig_pulse
#define pa_stream_get_format_info pa_stream_get_format_info_dylibloader_orig_pulse
#define pa_stream_get_buffer_attr pa_stream_get_buffer_attr_dylibloader_orig_pulse
#define pa_stream_set_buffer_attr pa_stream_set_buffer_attr_dylibloader_orig_pulse
#define pa_stream_update_sample_rate pa_stream_update_sample_rate_dylibloader_orig_pulse
#define pa_stream_proplist_update pa_stream_proplist_update_dylibloader_orig_pulse
#define pa_stream_proplist_remove pa_stream_proplist_remove_dylibloader_orig_pulse
#define pa_stream_set_monitor_stream pa_stream_set_monitor_stream_dylibloader_orig_pulse
#define pa_stream_get_monitor_stream pa_stream_get_monitor_stream_dylibloader_orig_pulse
#define pa_context_get_sink_info_by_name pa_context_get_sink_info_by_name_dylibloader_orig_pulse
#define pa_context_get_sink_info_by_index pa_context_get_sink_info_by_index_dylibloader_orig_pulse
#define pa_context_get_sink_info_list pa_context_get_sink_info_list_dylibloader_orig_pulse
#define pa_context_set_sink_volume_by_index pa_context_set_sink_volume_by_index_dylibloader_orig_pulse
#define pa_context_set_sink_volume_by_name pa_context_set_sink_volume_by_name_dylibloader_orig_pulse
#define pa_context_set_sink_mute_by_index pa_context_set_sink_mute_by_index_dylibloader_orig_pulse
#define pa_context_set_sink_mute_by_name pa_context_set_sink_mute_by_name_dylibloader_orig_pulse
#define pa_context_suspend_sink_by_name pa_context_suspend_sink_by_name_dylibloader_orig_pulse
#define pa_context_suspend_sink_by_index pa_context_suspend_sink_by_index_dylibloader_orig_pulse
#define pa_context_set_sink_port_by_index pa_context_set_sink_port_by_index_dylibloader_orig_pulse
#define pa_context_set_sink_port_by_name pa_context_set_sink_port_by_name_dylibloader_orig_pulse
#define pa_context_get_source_info_by_name pa_context_get_source_info_by_name_dylibloader_orig_pulse
#define pa_context_get_source_info_by_index pa_context_get_source_info_by_index_dylibloader_orig_pulse
#define pa_context_get_source_info_list pa_context_get_source_info_list_dylibloader_orig_pulse
#define pa_context_set_source_volume_by_index pa_context_set_source_volume_by_index_dylibloader_orig_pulse
#define pa_context_set_source_volume_by_name pa_context_set_source_volume_by_name_dylibloader_orig_pulse
#define pa_context_set_source_mute_by_index pa_context_set_source_mute_by_index_dylibloader_orig_pulse
#define pa_context_set_source_mute_by_name pa_context_set_source_mute_by_name_dylibloader_orig_pulse
#define pa_context_suspend_source_by_name pa_context_suspend_source_by_name_dylibloader_orig_pulse
#define pa_context_suspend_source_by_index pa_context_suspend_source_by_index_dylibloader_orig_pulse
#define pa_context_set_source_port_by_index pa_context_set_source_port_by_index_dylibloader_orig_pulse
#define pa_context_set_source_port_by_name pa_context_set_source_port_by_name_dylibloader_orig_pulse
#define pa_context_get_server_info pa_context_get_server_info_dylibloader_orig_pulse
#define pa_context_get_module_info pa_context_get_module_info_dylibloader_orig_pulse
#define pa_context_get_module_info_list pa_context_get_module_info_list_dylibloader_orig_pulse
#define pa_context_load_module pa_context_load_module_dylibloader_orig_pulse
#define pa_context_unload_module pa_context_unload_module_dylibloader_orig_pulse
#define pa_context_get_client_info pa_context_get_client_info_dylibloader_orig_pulse
#define pa_context_get_client_info_list pa_context_get_client_info_list_dylibloader_orig_pulse
#define pa_context_kill_client pa_context_kill_client_dylibloader_orig_pulse
#define pa_context_get_card_info_by_index pa_context_get_card_info_by_index_dylibloader_orig_pulse
#define pa_context_get_card_info_by_name pa_context_get_card_info_by_name_dylibloader_orig_pulse
#define pa_context_get_card_info_list pa_context_get_card_info_list_dylibloader_orig_pulse
#define pa_context_set_card_profile_by_index pa_context_set_card_profile_by_index_dylibloader_orig_pulse
#define pa_context_set_card_profile_by_name pa_context_set_card_profile_by_name_dylibloader_orig_pulse
#define pa_context_set_port_latency_offset pa_context_set_port_latency_offset_dylibloader_orig_pulse
#define pa_context_get_sink_input_info pa_context_get_sink_input_info_dylibloader_orig_pulse
#define pa_context_get_sink_input_info_list pa_context_get_sink_input_info_list_dylibloader_orig_pulse
#define pa_context_move_sink_input_by_name pa_context_move_sink_input_by_name_dylibloader_orig_pulse
#define pa_context_move_sink_input_by_index pa_context_move_sink_input_by_index_dylibloader_orig_pulse
#define pa_context_set_sink_input_volume pa_context_set_sink_input_volume_dylibloader_orig_pulse
#define pa_context_set_sink_input_mute pa_context_set_sink_input_mute_dylibloader_orig_pulse
#define pa_context_kill_sink_input pa_context_kill_sink_input_dylibloader_orig_pulse
#define pa_context_get_source_output_info pa_context_get_source_output_info_dylibloader_orig_pulse
#define pa_context_get_source_output_info_list pa_context_get_source_output_info_list_dylibloader_orig_pulse
#define pa_context_move_source_output_by_name pa_context_move_source_output_by_name_dylibloader_orig_pulse
#define pa_context_move_source_output_by_index pa_context_move_source_output_by_index_dylibloader_orig_pulse
#define pa_context_set_source_output_volume pa_context_set_source_output_volume_dylibloader_orig_pulse
#define pa_context_set_source_output_mute pa_context_set_source_output_mute_dylibloader_orig_pulse
#define pa_context_kill_source_output pa_context_kill_source_output_dylibloader_orig_pulse
#define pa_context_stat pa_context_stat_dylibloader_orig_pulse
#define pa_context_get_sample_info_by_name pa_context_get_sample_info_by_name_dylibloader_orig_pulse
#define pa_context_get_sample_info_by_index pa_context_get_sample_info_by_index_dylibloader_orig_pulse
#define pa_context_get_sample_info_list pa_context_get_sample_info_list_dylibloader_orig_pulse
#define pa_context_get_autoload_info_by_name pa_context_get_autoload_info_by_name_dylibloader_orig_pulse
#define pa_context_get_autoload_info_by_index pa_context_get_autoload_info_by_index_dylibloader_orig_pulse
#define pa_context_get_autoload_info_list pa_context_get_autoload_info_list_dylibloader_orig_pulse
#define pa_context_add_autoload pa_context_add_autoload_dylibloader_orig_pulse
#define pa_context_remove_autoload_by_name pa_context_remove_autoload_by_name_dylibloader_orig_pulse
#define pa_context_remove_autoload_by_index pa_context_remove_autoload_by_index_dylibloader_orig_pulse
#define pa_context_subscribe pa_context_subscribe_dylibloader_orig_pulse
#define pa_context_set_subscribe_callback pa_context_set_subscribe_callback_dylibloader_orig_pulse
#define pa_stream_connect_upload pa_stream_connect_upload_dylibloader_orig_pulse
#define pa_stream_finish_upload pa_stream_finish_upload_dylibloader_orig_pulse
#define pa_context_remove_sample pa_context_remove_sample_dylibloader_orig_pulse
#define pa_context_play_sample pa_context_play_sample_dylibloader_orig_pulse
#define pa_context_play_sample_with_proplist pa_context_play_sample_with_proplist_dylibloader_orig_pulse
#define pa_strerror pa_strerror_dylibloader_orig_pulse
#define pa_xmalloc pa_xmalloc_dylibloader_orig_pulse
#define pa_xmalloc0 pa_xmalloc0_dylibloader_orig_pulse
#define pa_xrealloc pa_xrealloc_dylibloader_orig_pulse
#define pa_xfree pa_xfree_dylibloader_orig_pulse
#define pa_xstrdup pa_xstrdup_dylibloader_orig_pulse
#define pa_xstrndup pa_xstrndup_dylibloader_orig_pulse
#define pa_xmemdup pa_xmemdup_dylibloader_orig_pulse
#define pa_utf8_valid pa_utf8_valid_dylibloader_orig_pulse
#define pa_ascii_valid pa_ascii_valid_dylibloader_orig_pulse
#define pa_utf8_filter pa_utf8_filter_dylibloader_orig_pulse
#define pa_ascii_filter pa_ascii_filter_dylibloader_orig_pulse
#define pa_utf8_to_locale pa_utf8_to_locale_dylibloader_orig_pulse
#define pa_locale_to_utf8 pa_locale_to_utf8_dylibloader_orig_pulse
#define pa_threaded_mainloop_new pa_threaded_mainloop_new_dylibloader_orig_pulse
#define pa_threaded_mainloop_free pa_threaded_mainloop_free_dylibloader_orig_pulse
#define pa_threaded_mainloop_start pa_threaded_mainloop_start_dylibloader_orig_pulse
#define pa_threaded_mainloop_stop pa_threaded_mainloop_stop_dylibloader_orig_pulse
#define pa_threaded_mainloop_lock pa_threaded_mainloop_lock_dylibloader_orig_pulse
#define pa_threaded_mainloop_unlock pa_threaded_mainloop_unlock_dylibloader_orig_pulse
#define pa_threaded_mainloop_wait pa_threaded_mainloop_wait_dylibloader_orig_pulse
#define pa_threaded_mainloop_signal pa_threaded_mainloop_signal_dylibloader_orig_pulse
#define pa_threaded_mainloop_accept pa_threaded_mainloop_accept_dylibloader_orig_pulse
#define pa_threaded_mainloop_get_retval pa_threaded_mainloop_get_retval_dylibloader_orig_pulse
#define pa_threaded_mainloop_get_api pa_threaded_mainloop_get_api_dylibloader_orig_pulse
#define pa_threaded_mainloop_in_thread pa_threaded_mainloop_in_thread_dylibloader_orig_pulse
#define pa_threaded_mainloop_set_name pa_threaded_mainloop_set_name_dylibloader_orig_pulse
#define pa_mainloop_new pa_mainloop_new_dylibloader_orig_pulse
#define pa_mainloop_free pa_mainloop_free_dylibloader_orig_pulse
#define pa_mainloop_prepare pa_mainloop_prepare_dylibloader_orig_pulse
#define pa_mainloop_poll pa_mainloop_poll_dylibloader_orig_pulse
#define pa_mainloop_dispatch pa_mainloop_dispatch_dylibloader_orig_pulse
#define pa_mainloop_get_retval pa_mainloop_get_retval_dylibloader_orig_pulse
#define pa_mainloop_iterate pa_mainloop_iterate_dylibloader_orig_pulse
#define pa_mainloop_run pa_mainloop_run_dylibloader_orig_pulse
#define pa_mainloop_get_api pa_mainloop_get_api_dylibloader_orig_pulse
#define pa_mainloop_quit pa_mainloop_quit_dylibloader_orig_pulse
#define pa_mainloop_wakeup pa_mainloop_wakeup_dylibloader_orig_pulse
#define pa_mainloop_set_poll_func pa_mainloop_set_poll_func_dylibloader_orig_pulse
#define pa_signal_init pa_signal_init_dylibloader_orig_pulse
#define pa_signal_done pa_signal_done_dylibloader_orig_pulse
#define pa_signal_new pa_signal_new_dylibloader_orig_pulse
#define pa_signal_free pa_signal_free_dylibloader_orig_pulse
#define pa_signal_set_destroy pa_signal_set_destroy_dylibloader_orig_pulse
#define pa_get_user_name pa_get_user_name_dylibloader_orig_pulse
#define pa_get_host_name pa_get_host_name_dylibloader_orig_pulse
#define pa_get_fqdn pa_get_fqdn_dylibloader_orig_pulse
#define pa_get_home_dir pa_get_home_dir_dylibloader_orig_pulse
#define pa_get_binary_name pa_get_binary_name_dylibloader_orig_pulse
#define pa_path_get_filename pa_path_get_filename_dylibloader_orig_pulse
#define pa_msleep pa_msleep_dylibloader_orig_pulse
#define pa_gettimeofday pa_gettimeofday_dylibloader_orig_pulse
#define pa_timeval_diff pa_timeval_diff_dylibloader_orig_pulse
#define pa_timeval_cmp pa_timeval_cmp_dylibloader_orig_pulse
#define pa_timeval_age pa_timeval_age_dylibloader_orig_pulse
#define pa_timeval_add pa_timeval_add_dylibloader_orig_pulse
#define pa_timeval_sub pa_timeval_sub_dylibloader_orig_pulse
#define pa_timeval_store pa_timeval_store_dylibloader_orig_pulse
#define pa_timeval_load pa_timeval_load_dylibloader_orig_pulse
#define pa_rtclock_now pa_rtclock_now_dylibloader_orig_pulse
#include <thirdparty/linuxbsd_headers/pulse/pulseaudio.h> // IWYU pragma: export.
#undef pa_get_library_version
#undef pa_bytes_per_second
#undef pa_frame_size
#undef pa_sample_size
#undef pa_sample_size_of_format
#undef pa_bytes_to_usec
#undef pa_usec_to_bytes
#undef pa_sample_spec_init
#undef pa_sample_format_valid
#undef pa_sample_rate_valid
#undef pa_channels_valid
#undef pa_sample_spec_valid
#undef pa_sample_spec_equal
#undef pa_sample_format_to_string
#undef pa_parse_sample_format
#undef pa_sample_spec_snprint
#undef pa_bytes_snprint
#undef pa_sample_format_is_le
#undef pa_sample_format_is_be
#undef pa_direction_valid
#undef pa_direction_to_string
#undef pa_mainloop_api_once
#undef pa_proplist_new
#undef pa_proplist_free
#undef pa_proplist_key_valid
#undef pa_proplist_sets
#undef pa_proplist_setp
#undef pa_proplist_setf
#undef pa_proplist_set
#undef pa_proplist_gets
#undef pa_proplist_get
#undef pa_proplist_update
#undef pa_proplist_unset
#undef pa_proplist_unset_many
#undef pa_proplist_iterate
#undef pa_proplist_to_string
#undef pa_proplist_to_string_sep
#undef pa_proplist_from_string
#undef pa_proplist_contains
#undef pa_proplist_clear
#undef pa_proplist_copy
#undef pa_proplist_size
#undef pa_proplist_isempty
#undef pa_proplist_equal
#undef pa_channel_map_init
#undef pa_channel_map_init_mono
#undef pa_channel_map_init_stereo
#undef pa_channel_map_init_auto
#undef pa_channel_map_init_extend
#undef pa_channel_position_to_string
#undef pa_channel_position_from_string
#undef pa_channel_position_to_pretty_string
#undef pa_channel_map_snprint
#undef pa_channel_map_parse
#undef pa_channel_map_equal
#undef pa_channel_map_valid
#undef pa_channel_map_compatible
#undef pa_channel_map_superset
#undef pa_channel_map_can_balance
#undef pa_channel_map_can_fade
#undef pa_channel_map_can_lfe_balance
#undef pa_channel_map_to_name
#undef pa_channel_map_to_pretty_name
#undef pa_channel_map_has_position
#undef pa_channel_map_mask
#undef pa_encoding_to_string
#undef pa_encoding_from_string
#undef pa_format_info_new
#undef pa_format_info_copy
#undef pa_format_info_free
#undef pa_format_info_valid
#undef pa_format_info_is_pcm
#undef pa_format_info_is_compatible
#undef pa_format_info_snprint
#undef pa_format_info_from_string
#undef pa_format_info_from_sample_spec
#undef pa_format_info_to_sample_spec
#undef pa_format_info_get_prop_type
#undef pa_format_info_get_prop_int
#undef pa_format_info_get_prop_int_range
#undef pa_format_info_get_prop_int_array
#undef pa_format_info_get_prop_string
#undef pa_format_info_get_prop_string_array
#undef pa_format_info_free_string_array
#undef pa_format_info_set_prop_int
#undef pa_format_info_set_prop_int_array
#undef pa_format_info_set_prop_int_range
#undef pa_format_info_set_prop_string
#undef pa_format_info_set_prop_string_array
#undef pa_format_info_set_sample_format
#undef pa_format_info_set_rate
#undef pa_format_info_set_channels
#undef pa_format_info_set_channel_map
#undef pa_operation_ref
#undef pa_operation_unref
#undef pa_operation_cancel
#undef pa_operation_get_state
#undef pa_operation_set_state_callback
#undef pa_context_new
#undef pa_context_new_with_proplist
#undef pa_context_unref
#undef pa_context_ref
#undef pa_context_set_state_callback
#undef pa_context_set_event_callback
#undef pa_context_errno
#undef pa_context_is_pending
#undef pa_context_get_state
#undef pa_context_connect
#undef pa_context_disconnect
#undef pa_context_drain
#undef pa_context_exit_daemon
#undef pa_context_set_default_sink
#undef pa_context_set_default_source
#undef pa_context_is_local
#undef pa_context_set_name
#undef pa_context_get_server
#undef pa_context_get_protocol_version
#undef pa_context_get_server_protocol_version
#undef pa_context_proplist_update
#undef pa_context_proplist_remove
#undef pa_context_get_index
#undef pa_context_rttime_new
#undef pa_context_rttime_restart
#undef pa_context_get_tile_size
#undef pa_context_load_cookie_from_file
#undef pa_cvolume_equal
#undef pa_cvolume_init
#undef pa_cvolume_set
#undef pa_cvolume_snprint
#undef pa_sw_cvolume_snprint_dB
#undef pa_cvolume_snprint_verbose
#undef pa_volume_snprint
#undef pa_sw_volume_snprint_dB
#undef pa_volume_snprint_verbose
#undef pa_cvolume_avg
#undef pa_cvolume_avg_mask
#undef pa_cvolume_max
#undef pa_cvolume_max_mask
#undef pa_cvolume_min
#undef pa_cvolume_min_mask
#undef pa_cvolume_valid
#undef pa_cvolume_channels_equal_to
#undef pa_sw_volume_multiply
#undef pa_sw_cvolume_multiply
#undef pa_sw_cvolume_multiply_scalar
#undef pa_sw_volume_divide
#undef pa_sw_cvolume_divide
#undef pa_sw_cvolume_divide_scalar
#undef pa_sw_volume_from_dB
#undef pa_sw_volume_to_dB
#undef pa_sw_volume_from_linear
#undef pa_sw_volume_to_linear
#undef pa_cvolume_remap
#undef pa_cvolume_compatible
#undef pa_cvolume_compatible_with_channel_map
#undef pa_cvolume_get_balance
#undef pa_cvolume_set_balance
#undef pa_cvolume_get_fade
#undef pa_cvolume_set_fade
#undef pa_cvolume_get_lfe_balance
#undef pa_cvolume_set_lfe_balance
#undef pa_cvolume_scale
#undef pa_cvolume_scale_mask
#undef pa_cvolume_set_position
#undef pa_cvolume_get_position
#undef pa_cvolume_merge
#undef pa_cvolume_inc_clamp
#undef pa_cvolume_inc
#undef pa_cvolume_dec
#undef pa_stream_new
#undef pa_stream_new_with_proplist
#undef pa_stream_new_extended
#undef pa_stream_unref
#undef pa_stream_ref
#undef pa_stream_get_state
#undef pa_stream_get_context
#undef pa_stream_get_index
#undef pa_stream_get_device_index
#undef pa_stream_get_device_name
#undef pa_stream_is_suspended
#undef pa_stream_is_corked
#undef pa_stream_connect_playback
#undef pa_stream_connect_record
#undef pa_stream_disconnect
#undef pa_stream_begin_write
#undef pa_stream_cancel_write
#undef pa_stream_write
#undef pa_stream_write_ext_free
#undef pa_stream_peek
#undef pa_stream_drop
#undef pa_stream_writable_size
#undef pa_stream_readable_size
#undef pa_stream_drain
#undef pa_stream_update_timing_info
#undef pa_stream_set_state_callback
#undef pa_stream_set_write_callback
#undef pa_stream_set_read_callback
#undef pa_stream_set_overflow_callback
#undef pa_stream_get_underflow_index
#undef pa_stream_set_underflow_callback
#undef pa_stream_set_started_callback
#undef pa_stream_set_latency_update_callback
#undef pa_stream_set_moved_callback
#undef pa_stream_set_suspended_callback
#undef pa_stream_set_event_callback
#undef pa_stream_set_buffer_attr_callback
#undef pa_stream_cork
#undef pa_stream_flush
#undef pa_stream_prebuf
#undef pa_stream_trigger
#undef pa_stream_set_name
#undef pa_stream_get_time
#undef pa_stream_get_latency
#undef pa_stream_get_timing_info
#undef pa_stream_get_sample_spec
#undef pa_stream_get_channel_map
#undef pa_stream_get_format_info
#undef pa_stream_get_buffer_attr
#undef pa_stream_set_buffer_attr
#undef pa_stream_update_sample_rate
#undef pa_stream_proplist_update
#undef pa_stream_proplist_remove
#undef pa_stream_set_monitor_stream
#undef pa_stream_get_monitor_stream
#undef pa_context_get_sink_info_by_name
#undef pa_context_get_sink_info_by_index
#undef pa_context_get_sink_info_list
#undef pa_context_set_sink_volume_by_index
#undef pa_context_set_sink_volume_by_name
#undef pa_context_set_sink_mute_by_index
#undef pa_context_set_sink_mute_by_name
#undef pa_context_suspend_sink_by_name
#undef pa_context_suspend_sink_by_index
#undef pa_context_set_sink_port_by_index
#undef pa_context_set_sink_port_by_name
#undef pa_context_get_source_info_by_name
#undef pa_context_get_source_info_by_index
#undef pa_context_get_source_info_list
#undef pa_context_set_source_volume_by_index
#undef pa_context_set_source_volume_by_name
#undef pa_context_set_source_mute_by_index
#undef pa_context_set_source_mute_by_name
#undef pa_context_suspend_source_by_name
#undef pa_context_suspend_source_by_index
#undef pa_context_set_source_port_by_index
#undef pa_context_set_source_port_by_name
#undef pa_context_get_server_info
#undef pa_context_get_module_info
#undef pa_context_get_module_info_list
#undef pa_context_load_module
#undef pa_context_unload_module
#undef pa_context_get_client_info
#undef pa_context_get_client_info_list
#undef pa_context_kill_client
#undef pa_context_get_card_info_by_index
#undef pa_context_get_card_info_by_name
#undef pa_context_get_card_info_list
#undef pa_context_set_card_profile_by_index
#undef pa_context_set_card_profile_by_name
#undef pa_context_set_port_latency_offset
#undef pa_context_get_sink_input_info
#undef pa_context_get_sink_input_info_list
#undef pa_context_move_sink_input_by_name
#undef pa_context_move_sink_input_by_index
#undef pa_context_set_sink_input_volume
#undef pa_context_set_sink_input_mute
#undef pa_context_kill_sink_input
#undef pa_context_get_source_output_info
#undef pa_context_get_source_output_info_list
#undef pa_context_move_source_output_by_name
#undef pa_context_move_source_output_by_index
#undef pa_context_set_source_output_volume
#undef pa_context_set_source_output_mute
#undef pa_context_kill_source_output
#undef pa_context_stat
#undef pa_context_get_sample_info_by_name
#undef pa_context_get_sample_info_by_index
#undef pa_context_get_sample_info_list
#undef pa_context_get_autoload_info_by_name
#undef pa_context_get_autoload_info_by_index
#undef pa_context_get_autoload_info_list
#undef pa_context_add_autoload
#undef pa_context_remove_autoload_by_name
#undef pa_context_remove_autoload_by_index
#undef pa_context_subscribe
#undef pa_context_set_subscribe_callback
#undef pa_stream_connect_upload
#undef pa_stream_finish_upload
#undef pa_context_remove_sample
#undef pa_context_play_sample
#undef pa_context_play_sample_with_proplist
#undef pa_strerror
#undef pa_xmalloc
#undef pa_xmalloc0
#undef pa_xrealloc
#undef pa_xfree
#undef pa_xstrdup
#undef pa_xstrndup
#undef pa_xmemdup
#undef pa_utf8_valid
#undef pa_ascii_valid
#undef pa_utf8_filter
#undef pa_ascii_filter
#undef pa_utf8_to_locale
#undef pa_locale_to_utf8
#undef pa_threaded_mainloop_new
#undef pa_threaded_mainloop_free
#undef pa_threaded_mainloop_start
#undef pa_threaded_mainloop_stop
#undef pa_threaded_mainloop_lock
#undef pa_threaded_mainloop_unlock
#undef pa_threaded_mainloop_wait
#undef pa_threaded_mainloop_signal
#undef pa_threaded_mainloop_accept
#undef pa_threaded_mainloop_get_retval
#undef pa_threaded_mainloop_get_api
#undef pa_threaded_mainloop_in_thread
#undef pa_threaded_mainloop_set_name
#undef pa_mainloop_new
#undef pa_mainloop_free
#undef pa_mainloop_prepare
#undef pa_mainloop_poll
#undef pa_mainloop_dispatch
#undef pa_mainloop_get_retval
#undef pa_mainloop_iterate
#undef pa_mainloop_run
#undef pa_mainloop_get_api
#undef pa_mainloop_quit
#undef pa_mainloop_wakeup
#undef pa_mainloop_set_poll_func
#undef pa_signal_init
#undef pa_signal_done
#undef pa_signal_new
#undef pa_signal_free
#undef pa_signal_set_destroy
#undef pa_get_user_name
#undef pa_get_host_name
#undef pa_get_fqdn
#undef pa_get_home_dir
#undef pa_get_binary_name
#undef pa_path_get_filename
#undef pa_msleep
#undef pa_gettimeofday
#undef pa_timeval_diff
#undef pa_timeval_cmp
#undef pa_timeval_age
#undef pa_timeval_add
#undef pa_timeval_sub
#undef pa_timeval_store
#undef pa_timeval_load
#undef pa_rtclock_now
#ifdef __cplusplus
extern "C" {
#endif
#define pa_get_library_version pa_get_library_version_dylibloader_wrapper_pulse
#define pa_bytes_per_second pa_bytes_per_second_dylibloader_wrapper_pulse
#define pa_frame_size pa_frame_size_dylibloader_wrapper_pulse
#define pa_sample_size pa_sample_size_dylibloader_wrapper_pulse
#define pa_sample_size_of_format pa_sample_size_of_format_dylibloader_wrapper_pulse
#define pa_bytes_to_usec pa_bytes_to_usec_dylibloader_wrapper_pulse
#define pa_usec_to_bytes pa_usec_to_bytes_dylibloader_wrapper_pulse
#define pa_sample_spec_init pa_sample_spec_init_dylibloader_wrapper_pulse
#define pa_sample_format_valid pa_sample_format_valid_dylibloader_wrapper_pulse
#define pa_sample_rate_valid pa_sample_rate_valid_dylibloader_wrapper_pulse
#define pa_channels_valid pa_channels_valid_dylibloader_wrapper_pulse
#define pa_sample_spec_valid pa_sample_spec_valid_dylibloader_wrapper_pulse
#define pa_sample_spec_equal pa_sample_spec_equal_dylibloader_wrapper_pulse
#define pa_sample_format_to_string pa_sample_format_to_string_dylibloader_wrapper_pulse
#define pa_parse_sample_format pa_parse_sample_format_dylibloader_wrapper_pulse
#define pa_sample_spec_snprint pa_sample_spec_snprint_dylibloader_wrapper_pulse
#define pa_bytes_snprint pa_bytes_snprint_dylibloader_wrapper_pulse
#define pa_sample_format_is_le pa_sample_format_is_le_dylibloader_wrapper_pulse
#define pa_sample_format_is_be pa_sample_format_is_be_dylibloader_wrapper_pulse
#define pa_direction_valid pa_direction_valid_dylibloader_wrapper_pulse
#define pa_direction_to_string pa_direction_to_string_dylibloader_wrapper_pulse
#define pa_mainloop_api_once pa_mainloop_api_once_dylibloader_wrapper_pulse
#define pa_proplist_new pa_proplist_new_dylibloader_wrapper_pulse
#define pa_proplist_free pa_proplist_free_dylibloader_wrapper_pulse
#define pa_proplist_key_valid pa_proplist_key_valid_dylibloader_wrapper_pulse
#define pa_proplist_sets pa_proplist_sets_dylibloader_wrapper_pulse
#define pa_proplist_setp pa_proplist_setp_dylibloader_wrapper_pulse
#define pa_proplist_setf pa_proplist_setf_dylibloader_wrapper_pulse
#define pa_proplist_set pa_proplist_set_dylibloader_wrapper_pulse
#define pa_proplist_gets pa_proplist_gets_dylibloader_wrapper_pulse
#define pa_proplist_get pa_proplist_get_dylibloader_wrapper_pulse
#define pa_proplist_update pa_proplist_update_dylibloader_wrapper_pulse
#define pa_proplist_unset pa_proplist_unset_dylibloader_wrapper_pulse
#define pa_proplist_unset_many pa_proplist_unset_many_dylibloader_wrapper_pulse
#define pa_proplist_iterate pa_proplist_iterate_dylibloader_wrapper_pulse
#define pa_proplist_to_string pa_proplist_to_string_dylibloader_wrapper_pulse
#define pa_proplist_to_string_sep pa_proplist_to_string_sep_dylibloader_wrapper_pulse
#define pa_proplist_from_string pa_proplist_from_string_dylibloader_wrapper_pulse
#define pa_proplist_contains pa_proplist_contains_dylibloader_wrapper_pulse
#define pa_proplist_clear pa_proplist_clear_dylibloader_wrapper_pulse
#define pa_proplist_copy pa_proplist_copy_dylibloader_wrapper_pulse
#define pa_proplist_size pa_proplist_size_dylibloader_wrapper_pulse
#define pa_proplist_isempty pa_proplist_isempty_dylibloader_wrapper_pulse
#define pa_proplist_equal pa_proplist_equal_dylibloader_wrapper_pulse
#define pa_channel_map_init pa_channel_map_init_dylibloader_wrapper_pulse
#define pa_channel_map_init_mono pa_channel_map_init_mono_dylibloader_wrapper_pulse
#define pa_channel_map_init_stereo pa_channel_map_init_stereo_dylibloader_wrapper_pulse
#define pa_channel_map_init_auto pa_channel_map_init_auto_dylibloader_wrapper_pulse
#define pa_channel_map_init_extend pa_channel_map_init_extend_dylibloader_wrapper_pulse
#define pa_channel_position_to_string pa_channel_position_to_string_dylibloader_wrapper_pulse
#define pa_channel_position_from_string pa_channel_position_from_string_dylibloader_wrapper_pulse
#define pa_channel_position_to_pretty_string pa_channel_position_to_pretty_string_dylibloader_wrapper_pulse
#define pa_channel_map_snprint pa_channel_map_snprint_dylibloader_wrapper_pulse
#define pa_channel_map_parse pa_channel_map_parse_dylibloader_wrapper_pulse
#define pa_channel_map_equal pa_channel_map_equal_dylibloader_wrapper_pulse
#define pa_channel_map_valid pa_channel_map_valid_dylibloader_wrapper_pulse
#define pa_channel_map_compatible pa_channel_map_compatible_dylibloader_wrapper_pulse
#define pa_channel_map_superset pa_channel_map_superset_dylibloader_wrapper_pulse
#define pa_channel_map_can_balance pa_channel_map_can_balance_dylibloader_wrapper_pulse
#define pa_channel_map_can_fade pa_channel_map_can_fade_dylibloader_wrapper_pulse
#define pa_channel_map_can_lfe_balance pa_channel_map_can_lfe_balance_dylibloader_wrapper_pulse
#define pa_channel_map_to_name pa_channel_map_to_name_dylibloader_wrapper_pulse
#define pa_channel_map_to_pretty_name pa_channel_map_to_pretty_name_dylibloader_wrapper_pulse
#define pa_channel_map_has_position pa_channel_map_has_position_dylibloader_wrapper_pulse
#define pa_channel_map_mask pa_channel_map_mask_dylibloader_wrapper_pulse
#define pa_encoding_to_string pa_encoding_to_string_dylibloader_wrapper_pulse
#define pa_encoding_from_string pa_encoding_from_string_dylibloader_wrapper_pulse
#define pa_format_info_new pa_format_info_new_dylibloader_wrapper_pulse
#define pa_format_info_copy pa_format_info_copy_dylibloader_wrapper_pulse
#define pa_format_info_free pa_format_info_free_dylibloader_wrapper_pulse
#define pa_format_info_valid pa_format_info_valid_dylibloader_wrapper_pulse
#define pa_format_info_is_pcm pa_format_info_is_pcm_dylibloader_wrapper_pulse
#define pa_format_info_is_compatible pa_format_info_is_compatible_dylibloader_wrapper_pulse
#define pa_format_info_snprint pa_format_info_snprint_dylibloader_wrapper_pulse
#define pa_format_info_from_string pa_format_info_from_string_dylibloader_wrapper_pulse
#define pa_format_info_from_sample_spec pa_format_info_from_sample_spec_dylibloader_wrapper_pulse
#define pa_format_info_to_sample_spec pa_format_info_to_sample_spec_dylibloader_wrapper_pulse
#define pa_format_info_get_prop_type pa_format_info_get_prop_type_dylibloader_wrapper_pulse
#define pa_format_info_get_prop_int pa_format_info_get_prop_int_dylibloader_wrapper_pulse
#define pa_format_info_get_prop_int_range pa_format_info_get_prop_int_range_dylibloader_wrapper_pulse
#define pa_format_info_get_prop_int_array pa_format_info_get_prop_int_array_dylibloader_wrapper_pulse
#define pa_format_info_get_prop_string pa_format_info_get_prop_string_dylibloader_wrapper_pulse
#define pa_format_info_get_prop_string_array pa_format_info_get_prop_string_array_dylibloader_wrapper_pulse
#define pa_format_info_free_string_array pa_format_info_free_string_array_dylibloader_wrapper_pulse
#define pa_format_info_set_prop_int pa_format_info_set_prop_int_dylibloader_wrapper_pulse
#define pa_format_info_set_prop_int_array pa_format_info_set_prop_int_array_dylibloader_wrapper_pulse
#define pa_format_info_set_prop_int_range pa_format_info_set_prop_int_range_dylibloader_wrapper_pulse
#define pa_format_info_set_prop_string pa_format_info_set_prop_string_dylibloader_wrapper_pulse
#define pa_format_info_set_prop_string_array pa_format_info_set_prop_string_array_dylibloader_wrapper_pulse
#define pa_format_info_set_sample_format pa_format_info_set_sample_format_dylibloader_wrapper_pulse
#define pa_format_info_set_rate pa_format_info_set_rate_dylibloader_wrapper_pulse
#define pa_format_info_set_channels pa_format_info_set_channels_dylibloader_wrapper_pulse
#define pa_format_info_set_channel_map pa_format_info_set_channel_map_dylibloader_wrapper_pulse
#define pa_operation_ref pa_operation_ref_dylibloader_wrapper_pulse
#define pa_operation_unref pa_operation_unref_dylibloader_wrapper_pulse
#define pa_operation_cancel pa_operation_cancel_dylibloader_wrapper_pulse
#define pa_operation_get_state pa_operation_get_state_dylibloader_wrapper_pulse
#define pa_operation_set_state_callback pa_operation_set_state_callback_dylibloader_wrapper_pulse
#define pa_context_new pa_context_new_dylibloader_wrapper_pulse
#define pa_context_new_with_proplist pa_context_new_with_proplist_dylibloader_wrapper_pulse
#define pa_context_unref pa_context_unref_dylibloader_wrapper_pulse
#define pa_context_ref pa_context_ref_dylibloader_wrapper_pulse
#define pa_context_set_state_callback pa_context_set_state_callback_dylibloader_wrapper_pulse
#define pa_context_set_event_callback pa_context_set_event_callback_dylibloader_wrapper_pulse
#define pa_context_errno pa_context_errno_dylibloader_wrapper_pulse
#define pa_context_is_pending pa_context_is_pending_dylibloader_wrapper_pulse
#define pa_context_get_state pa_context_get_state_dylibloader_wrapper_pulse
#define pa_context_connect pa_context_connect_dylibloader_wrapper_pulse
#define pa_context_disconnect pa_context_disconnect_dylibloader_wrapper_pulse
#define pa_context_drain pa_context_drain_dylibloader_wrapper_pulse
#define pa_context_exit_daemon pa_context_exit_daemon_dylibloader_wrapper_pulse
#define pa_context_set_default_sink pa_context_set_default_sink_dylibloader_wrapper_pulse
#define pa_context_set_default_source pa_context_set_default_source_dylibloader_wrapper_pulse
#define pa_context_is_local pa_context_is_local_dylibloader_wrapper_pulse
#define pa_context_set_name pa_context_set_name_dylibloader_wrapper_pulse
#define pa_context_get_server pa_context_get_server_dylibloader_wrapper_pulse
#define pa_context_get_protocol_version pa_context_get_protocol_version_dylibloader_wrapper_pulse
#define pa_context_get_server_protocol_version pa_context_get_server_protocol_version_dylibloader_wrapper_pulse
#define pa_context_proplist_update pa_context_proplist_update_dylibloader_wrapper_pulse
#define pa_context_proplist_remove pa_context_proplist_remove_dylibloader_wrapper_pulse
#define pa_context_get_index pa_context_get_index_dylibloader_wrapper_pulse
#define pa_context_rttime_new pa_context_rttime_new_dylibloader_wrapper_pulse
#define pa_context_rttime_restart pa_context_rttime_restart_dylibloader_wrapper_pulse
#define pa_context_get_tile_size pa_context_get_tile_size_dylibloader_wrapper_pulse
#define pa_context_load_cookie_from_file pa_context_load_cookie_from_file_dylibloader_wrapper_pulse
#define pa_cvolume_equal pa_cvolume_equal_dylibloader_wrapper_pulse
#define pa_cvolume_init pa_cvolume_init_dylibloader_wrapper_pulse
#define pa_cvolume_set pa_cvolume_set_dylibloader_wrapper_pulse
#define pa_cvolume_snprint pa_cvolume_snprint_dylibloader_wrapper_pulse
#define pa_sw_cvolume_snprint_dB pa_sw_cvolume_snprint_dB_dylibloader_wrapper_pulse
#define pa_cvolume_snprint_verbose pa_cvolume_snprint_verbose_dylibloader_wrapper_pulse
#define pa_volume_snprint pa_volume_snprint_dylibloader_wrapper_pulse
#define pa_sw_volume_snprint_dB pa_sw_volume_snprint_dB_dylibloader_wrapper_pulse
#define pa_volume_snprint_verbose pa_volume_snprint_verbose_dylibloader_wrapper_pulse
#define pa_cvolume_avg pa_cvolume_avg_dylibloader_wrapper_pulse
#define pa_cvolume_avg_mask pa_cvolume_avg_mask_dylibloader_wrapper_pulse
#define pa_cvolume_max pa_cvolume_max_dylibloader_wrapper_pulse
#define pa_cvolume_max_mask pa_cvolume_max_mask_dylibloader_wrapper_pulse
#define pa_cvolume_min pa_cvolume_min_dylibloader_wrapper_pulse
#define pa_cvolume_min_mask pa_cvolume_min_mask_dylibloader_wrapper_pulse
#define pa_cvolume_valid pa_cvolume_valid_dylibloader_wrapper_pulse
#define pa_cvolume_channels_equal_to pa_cvolume_channels_equal_to_dylibloader_wrapper_pulse
#define pa_sw_volume_multiply pa_sw_volume_multiply_dylibloader_wrapper_pulse
#define pa_sw_cvolume_multiply pa_sw_cvolume_multiply_dylibloader_wrapper_pulse
#define pa_sw_cvolume_multiply_scalar pa_sw_cvolume_multiply_scalar_dylibloader_wrapper_pulse
#define pa_sw_volume_divide pa_sw_volume_divide_dylibloader_wrapper_pulse
#define pa_sw_cvolume_divide pa_sw_cvolume_divide_dylibloader_wrapper_pulse
#define pa_sw_cvolume_divide_scalar pa_sw_cvolume_divide_scalar_dylibloader_wrapper_pulse
#define pa_sw_volume_from_dB pa_sw_volume_from_dB_dylibloader_wrapper_pulse
#define pa_sw_volume_to_dB pa_sw_volume_to_dB_dylibloader_wrapper_pulse
#define pa_sw_volume_from_linear pa_sw_volume_from_linear_dylibloader_wrapper_pulse
#define pa_sw_volume_to_linear pa_sw_volume_to_linear_dylibloader_wrapper_pulse
#define pa_cvolume_remap pa_cvolume_remap_dylibloader_wrapper_pulse
#define pa_cvolume_compatible pa_cvolume_compatible_dylibloader_wrapper_pulse
#define pa_cvolume_compatible_with_channel_map pa_cvolume_compatible_with_channel_map_dylibloader_wrapper_pulse
#define pa_cvolume_get_balance pa_cvolume_get_balance_dylibloader_wrapper_pulse
#define pa_cvolume_set_balance pa_cvolume_set_balance_dylibloader_wrapper_pulse
#define pa_cvolume_get_fade pa_cvolume_get_fade_dylibloader_wrapper_pulse
#define pa_cvolume_set_fade pa_cvolume_set_fade_dylibloader_wrapper_pulse
#define pa_cvolume_get_lfe_balance pa_cvolume_get_lfe_balance_dylibloader_wrapper_pulse
#define pa_cvolume_set_lfe_balance pa_cvolume_set_lfe_balance_dylibloader_wrapper_pulse
#define pa_cvolume_scale pa_cvolume_scale_dylibloader_wrapper_pulse
#define pa_cvolume_scale_mask pa_cvolume_scale_mask_dylibloader_wrapper_pulse
#define pa_cvolume_set_position pa_cvolume_set_position_dylibloader_wrapper_pulse
#define pa_cvolume_get_position pa_cvolume_get_position_dylibloader_wrapper_pulse
#define pa_cvolume_merge pa_cvolume_merge_dylibloader_wrapper_pulse
#define pa_cvolume_inc_clamp pa_cvolume_inc_clamp_dylibloader_wrapper_pulse
#define pa_cvolume_inc pa_cvolume_inc_dylibloader_wrapper_pulse
#define pa_cvolume_dec pa_cvolume_dec_dylibloader_wrapper_pulse
#define pa_stream_new pa_stream_new_dylibloader_wrapper_pulse
#define pa_stream_new_with_proplist pa_stream_new_with_proplist_dylibloader_wrapper_pulse
#define pa_stream_new_extended pa_stream_new_extended_dylibloader_wrapper_pulse
#define pa_stream_unref pa_stream_unref_dylibloader_wrapper_pulse
#define pa_stream_ref pa_stream_ref_dylibloader_wrapper_pulse
#define pa_stream_get_state pa_stream_get_state_dylibloader_wrapper_pulse
#define pa_stream_get_context pa_stream_get_context_dylibloader_wrapper_pulse
#define pa_stream_get_index pa_stream_get_index_dylibloader_wrapper_pulse
#define pa_stream_get_device_index pa_stream_get_device_index_dylibloader_wrapper_pulse
#define pa_stream_get_device_name pa_stream_get_device_name_dylibloader_wrapper_pulse
#define pa_stream_is_suspended pa_stream_is_suspended_dylibloader_wrapper_pulse
#define pa_stream_is_corked pa_stream_is_corked_dylibloader_wrapper_pulse
#define pa_stream_connect_playback pa_stream_connect_playback_dylibloader_wrapper_pulse
#define pa_stream_connect_record pa_stream_connect_record_dylibloader_wrapper_pulse
#define pa_stream_disconnect pa_stream_disconnect_dylibloader_wrapper_pulse
#define pa_stream_begin_write pa_stream_begin_write_dylibloader_wrapper_pulse
#define pa_stream_cancel_write pa_stream_cancel_write_dylibloader_wrapper_pulse
#define pa_stream_write pa_stream_write_dylibloader_wrapper_pulse
#define pa_stream_write_ext_free pa_stream_write_ext_free_dylibloader_wrapper_pulse
#define pa_stream_peek pa_stream_peek_dylibloader_wrapper_pulse
#define pa_stream_drop pa_stream_drop_dylibloader_wrapper_pulse
#define pa_stream_writable_size pa_stream_writable_size_dylibloader_wrapper_pulse
#define pa_stream_readable_size pa_stream_readable_size_dylibloader_wrapper_pulse
#define pa_stream_drain pa_stream_drain_dylibloader_wrapper_pulse
#define pa_stream_update_timing_info pa_stream_update_timing_info_dylibloader_wrapper_pulse
#define pa_stream_set_state_callback pa_stream_set_state_callback_dylibloader_wrapper_pulse
#define pa_stream_set_write_callback pa_stream_set_write_callback_dylibloader_wrapper_pulse
#define pa_stream_set_read_callback pa_stream_set_read_callback_dylibloader_wrapper_pulse
#define pa_stream_set_overflow_callback pa_stream_set_overflow_callback_dylibloader_wrapper_pulse
#define pa_stream_get_underflow_index pa_stream_get_underflow_index_dylibloader_wrapper_pulse
#define pa_stream_set_underflow_callback pa_stream_set_underflow_callback_dylibloader_wrapper_pulse
#define pa_stream_set_started_callback pa_stream_set_started_callback_dylibloader_wrapper_pulse
#define pa_stream_set_latency_update_callback pa_stream_set_latency_update_callback_dylibloader_wrapper_pulse
#define pa_stream_set_moved_callback pa_stream_set_moved_callback_dylibloader_wrapper_pulse
#define pa_stream_set_suspended_callback pa_stream_set_suspended_callback_dylibloader_wrapper_pulse
#define pa_stream_set_event_callback pa_stream_set_event_callback_dylibloader_wrapper_pulse
#define pa_stream_set_buffer_attr_callback pa_stream_set_buffer_attr_callback_dylibloader_wrapper_pulse
#define pa_stream_cork pa_stream_cork_dylibloader_wrapper_pulse
#define pa_stream_flush pa_stream_flush_dylibloader_wrapper_pulse
#define pa_stream_prebuf pa_stream_prebuf_dylibloader_wrapper_pulse
#define pa_stream_trigger pa_stream_trigger_dylibloader_wrapper_pulse
#define pa_stream_set_name pa_stream_set_name_dylibloader_wrapper_pulse
#define pa_stream_get_time pa_stream_get_time_dylibloader_wrapper_pulse
#define pa_stream_get_latency pa_stream_get_latency_dylibloader_wrapper_pulse
#define pa_stream_get_timing_info pa_stream_get_timing_info_dylibloader_wrapper_pulse
#define pa_stream_get_sample_spec pa_stream_get_sample_spec_dylibloader_wrapper_pulse
#define pa_stream_get_channel_map pa_stream_get_channel_map_dylibloader_wrapper_pulse
#define pa_stream_get_format_info pa_stream_get_format_info_dylibloader_wrapper_pulse
#define pa_stream_get_buffer_attr pa_stream_get_buffer_attr_dylibloader_wrapper_pulse
#define pa_stream_set_buffer_attr pa_stream_set_buffer_attr_dylibloader_wrapper_pulse
#define pa_stream_update_sample_rate pa_stream_update_sample_rate_dylibloader_wrapper_pulse
#define pa_stream_proplist_update pa_stream_proplist_update_dylibloader_wrapper_pulse
#define pa_stream_proplist_remove pa_stream_proplist_remove_dylibloader_wrapper_pulse
#define pa_stream_set_monitor_stream pa_stream_set_monitor_stream_dylibloader_wrapper_pulse
#define pa_stream_get_monitor_stream pa_stream_get_monitor_stream_dylibloader_wrapper_pulse
#define pa_context_get_sink_info_by_name pa_context_get_sink_info_by_name_dylibloader_wrapper_pulse
#define pa_context_get_sink_info_by_index pa_context_get_sink_info_by_index_dylibloader_wrapper_pulse
#define pa_context_get_sink_info_list pa_context_get_sink_info_list_dylibloader_wrapper_pulse
#define pa_context_set_sink_volume_by_index pa_context_set_sink_volume_by_index_dylibloader_wrapper_pulse
#define pa_context_set_sink_volume_by_name pa_context_set_sink_volume_by_name_dylibloader_wrapper_pulse
#define pa_context_set_sink_mute_by_index pa_context_set_sink_mute_by_index_dylibloader_wrapper_pulse
#define pa_context_set_sink_mute_by_name pa_context_set_sink_mute_by_name_dylibloader_wrapper_pulse
#define pa_context_suspend_sink_by_name pa_context_suspend_sink_by_name_dylibloader_wrapper_pulse
#define pa_context_suspend_sink_by_index pa_context_suspend_sink_by_index_dylibloader_wrapper_pulse
#define pa_context_set_sink_port_by_index pa_context_set_sink_port_by_index_dylibloader_wrapper_pulse
#define pa_context_set_sink_port_by_name pa_context_set_sink_port_by_name_dylibloader_wrapper_pulse
#define pa_context_get_source_info_by_name pa_context_get_source_info_by_name_dylibloader_wrapper_pulse
#define pa_context_get_source_info_by_index pa_context_get_source_info_by_index_dylibloader_wrapper_pulse
#define pa_context_get_source_info_list pa_context_get_source_info_list_dylibloader_wrapper_pulse
#define pa_context_set_source_volume_by_index pa_context_set_source_volume_by_index_dylibloader_wrapper_pulse
#define pa_context_set_source_volume_by_name pa_context_set_source_volume_by_name_dylibloader_wrapper_pulse
#define pa_context_set_source_mute_by_index pa_context_set_source_mute_by_index_dylibloader_wrapper_pulse
#define pa_context_set_source_mute_by_name pa_context_set_source_mute_by_name_dylibloader_wrapper_pulse
#define pa_context_suspend_source_by_name pa_context_suspend_source_by_name_dylibloader_wrapper_pulse
#define pa_context_suspend_source_by_index pa_context_suspend_source_by_index_dylibloader_wrapper_pulse
#define pa_context_set_source_port_by_index pa_context_set_source_port_by_index_dylibloader_wrapper_pulse
#define pa_context_set_source_port_by_name pa_context_set_source_port_by_name_dylibloader_wrapper_pulse
#define pa_context_get_server_info pa_context_get_server_info_dylibloader_wrapper_pulse
#define pa_context_get_module_info pa_context_get_module_info_dylibloader_wrapper_pulse
#define pa_context_get_module_info_list pa_context_get_module_info_list_dylibloader_wrapper_pulse
#define pa_context_load_module pa_context_load_module_dylibloader_wrapper_pulse
#define pa_context_unload_module pa_context_unload_module_dylibloader_wrapper_pulse
#define pa_context_get_client_info pa_context_get_client_info_dylibloader_wrapper_pulse
#define pa_context_get_client_info_list pa_context_get_client_info_list_dylibloader_wrapper_pulse
#define pa_context_kill_client pa_context_kill_client_dylibloader_wrapper_pulse
#define pa_context_get_card_info_by_index pa_context_get_card_info_by_index_dylibloader_wrapper_pulse
#define pa_context_get_card_info_by_name pa_context_get_card_info_by_name_dylibloader_wrapper_pulse
#define pa_context_get_card_info_list pa_context_get_card_info_list_dylibloader_wrapper_pulse
#define pa_context_set_card_profile_by_index pa_context_set_card_profile_by_index_dylibloader_wrapper_pulse
#define pa_context_set_card_profile_by_name pa_context_set_card_profile_by_name_dylibloader_wrapper_pulse
#define pa_context_set_port_latency_offset pa_context_set_port_latency_offset_dylibloader_wrapper_pulse
#define pa_context_get_sink_input_info pa_context_get_sink_input_info_dylibloader_wrapper_pulse
#define pa_context_get_sink_input_info_list pa_context_get_sink_input_info_list_dylibloader_wrapper_pulse
#define pa_context_move_sink_input_by_name pa_context_move_sink_input_by_name_dylibloader_wrapper_pulse
#define pa_context_move_sink_input_by_index pa_context_move_sink_input_by_index_dylibloader_wrapper_pulse
#define pa_context_set_sink_input_volume pa_context_set_sink_input_volume_dylibloader_wrapper_pulse
#define pa_context_set_sink_input_mute pa_context_set_sink_input_mute_dylibloader_wrapper_pulse
#define pa_context_kill_sink_input pa_context_kill_sink_input_dylibloader_wrapper_pulse
#define pa_context_get_source_output_info pa_context_get_source_output_info_dylibloader_wrapper_pulse
#define pa_context_get_source_output_info_list pa_context_get_source_output_info_list_dylibloader_wrapper_pulse
#define pa_context_move_source_output_by_name pa_context_move_source_output_by_name_dylibloader_wrapper_pulse
#define pa_context_move_source_output_by_index pa_context_move_source_output_by_index_dylibloader_wrapper_pulse
#define pa_context_set_source_output_volume pa_context_set_source_output_volume_dylibloader_wrapper_pulse
#define pa_context_set_source_output_mute pa_context_set_source_output_mute_dylibloader_wrapper_pulse
#define pa_context_kill_source_output pa_context_kill_source_output_dylibloader_wrapper_pulse
#define pa_context_stat pa_context_stat_dylibloader_wrapper_pulse
#define pa_context_get_sample_info_by_name pa_context_get_sample_info_by_name_dylibloader_wrapper_pulse
#define pa_context_get_sample_info_by_index pa_context_get_sample_info_by_index_dylibloader_wrapper_pulse
#define pa_context_get_sample_info_list pa_context_get_sample_info_list_dylibloader_wrapper_pulse
#define pa_context_get_autoload_info_by_name pa_context_get_autoload_info_by_name_dylibloader_wrapper_pulse
#define pa_context_get_autoload_info_by_index pa_context_get_autoload_info_by_index_dylibloader_wrapper_pulse
#define pa_context_get_autoload_info_list pa_context_get_autoload_info_list_dylibloader_wrapper_pulse
#define pa_context_add_autoload pa_context_add_autoload_dylibloader_wrapper_pulse
#define pa_context_remove_autoload_by_name pa_context_remove_autoload_by_name_dylibloader_wrapper_pulse
#define pa_context_remove_autoload_by_index pa_context_remove_autoload_by_index_dylibloader_wrapper_pulse
#define pa_context_subscribe pa_context_subscribe_dylibloader_wrapper_pulse
#define pa_context_set_subscribe_callback pa_context_set_subscribe_callback_dylibloader_wrapper_pulse
#define pa_stream_connect_upload pa_stream_connect_upload_dylibloader_wrapper_pulse
#define pa_stream_finish_upload pa_stream_finish_upload_dylibloader_wrapper_pulse
#define pa_context_remove_sample pa_context_remove_sample_dylibloader_wrapper_pulse
#define pa_context_play_sample pa_context_play_sample_dylibloader_wrapper_pulse
#define pa_context_play_sample_with_proplist pa_context_play_sample_with_proplist_dylibloader_wrapper_pulse
#define pa_strerror pa_strerror_dylibloader_wrapper_pulse
#define pa_xmalloc pa_xmalloc_dylibloader_wrapper_pulse
#define pa_xmalloc0 pa_xmalloc0_dylibloader_wrapper_pulse
#define pa_xrealloc pa_xrealloc_dylibloader_wrapper_pulse
#define pa_xfree pa_xfree_dylibloader_wrapper_pulse
#define pa_xstrdup pa_xstrdup_dylibloader_wrapper_pulse
#define pa_xstrndup pa_xstrndup_dylibloader_wrapper_pulse
#define pa_xmemdup pa_xmemdup_dylibloader_wrapper_pulse
#define pa_utf8_valid pa_utf8_valid_dylibloader_wrapper_pulse
#define pa_ascii_valid pa_ascii_valid_dylibloader_wrapper_pulse
#define pa_utf8_filter pa_utf8_filter_dylibloader_wrapper_pulse
#define pa_ascii_filter pa_ascii_filter_dylibloader_wrapper_pulse
#define pa_utf8_to_locale pa_utf8_to_locale_dylibloader_wrapper_pulse
#define pa_locale_to_utf8 pa_locale_to_utf8_dylibloader_wrapper_pulse
#define pa_threaded_mainloop_new pa_threaded_mainloop_new_dylibloader_wrapper_pulse
#define pa_threaded_mainloop_free pa_threaded_mainloop_free_dylibloader_wrapper_pulse
#define pa_threaded_mainloop_start pa_threaded_mainloop_start_dylibloader_wrapper_pulse
#define pa_threaded_mainloop_stop pa_threaded_mainloop_stop_dylibloader_wrapper_pulse
#define pa_threaded_mainloop_lock pa_threaded_mainloop_lock_dylibloader_wrapper_pulse
#define pa_threaded_mainloop_unlock pa_threaded_mainloop_unlock_dylibloader_wrapper_pulse
#define pa_threaded_mainloop_wait pa_threaded_mainloop_wait_dylibloader_wrapper_pulse
#define pa_threaded_mainloop_signal pa_threaded_mainloop_signal_dylibloader_wrapper_pulse
#define pa_threaded_mainloop_accept pa_threaded_mainloop_accept_dylibloader_wrapper_pulse
#define pa_threaded_mainloop_get_retval pa_threaded_mainloop_get_retval_dylibloader_wrapper_pulse
#define pa_threaded_mainloop_get_api pa_threaded_mainloop_get_api_dylibloader_wrapper_pulse
#define pa_threaded_mainloop_in_thread pa_threaded_mainloop_in_thread_dylibloader_wrapper_pulse
#define pa_threaded_mainloop_set_name pa_threaded_mainloop_set_name_dylibloader_wrapper_pulse
#define pa_mainloop_new pa_mainloop_new_dylibloader_wrapper_pulse
#define pa_mainloop_free pa_mainloop_free_dylibloader_wrapper_pulse
#define pa_mainloop_prepare pa_mainloop_prepare_dylibloader_wrapper_pulse
#define pa_mainloop_poll pa_mainloop_poll_dylibloader_wrapper_pulse
#define pa_mainloop_dispatch pa_mainloop_dispatch_dylibloader_wrapper_pulse
#define pa_mainloop_get_retval pa_mainloop_get_retval_dylibloader_wrapper_pulse
#define pa_mainloop_iterate pa_mainloop_iterate_dylibloader_wrapper_pulse
#define pa_mainloop_run pa_mainloop_run_dylibloader_wrapper_pulse
#define pa_mainloop_get_api pa_mainloop_get_api_dylibloader_wrapper_pulse
#define pa_mainloop_quit pa_mainloop_quit_dylibloader_wrapper_pulse
#define pa_mainloop_wakeup pa_mainloop_wakeup_dylibloader_wrapper_pulse
#define pa_mainloop_set_poll_func pa_mainloop_set_poll_func_dylibloader_wrapper_pulse
#define pa_signal_init pa_signal_init_dylibloader_wrapper_pulse
#define pa_signal_done pa_signal_done_dylibloader_wrapper_pulse
#define pa_signal_new pa_signal_new_dylibloader_wrapper_pulse
#define pa_signal_free pa_signal_free_dylibloader_wrapper_pulse
#define pa_signal_set_destroy pa_signal_set_destroy_dylibloader_wrapper_pulse
#define pa_get_user_name pa_get_user_name_dylibloader_wrapper_pulse
#define pa_get_host_name pa_get_host_name_dylibloader_wrapper_pulse
#define pa_get_fqdn pa_get_fqdn_dylibloader_wrapper_pulse
#define pa_get_home_dir pa_get_home_dir_dylibloader_wrapper_pulse
#define pa_get_binary_name pa_get_binary_name_dylibloader_wrapper_pulse
#define pa_path_get_filename pa_path_get_filename_dylibloader_wrapper_pulse
#define pa_msleep pa_msleep_dylibloader_wrapper_pulse
#define pa_gettimeofday pa_gettimeofday_dylibloader_wrapper_pulse
#define pa_timeval_diff pa_timeval_diff_dylibloader_wrapper_pulse
#define pa_timeval_cmp pa_timeval_cmp_dylibloader_wrapper_pulse
#define pa_timeval_age pa_timeval_age_dylibloader_wrapper_pulse
#define pa_timeval_add pa_timeval_add_dylibloader_wrapper_pulse
#define pa_timeval_sub pa_timeval_sub_dylibloader_wrapper_pulse
#define pa_timeval_store pa_timeval_store_dylibloader_wrapper_pulse
#define pa_timeval_load pa_timeval_load_dylibloader_wrapper_pulse
#define pa_rtclock_now pa_rtclock_now_dylibloader_wrapper_pulse
extern const char* (*pa_get_library_version_dylibloader_wrapper_pulse)( void);
extern size_t (*pa_bytes_per_second_dylibloader_wrapper_pulse)(const pa_sample_spec*);
extern size_t (*pa_frame_size_dylibloader_wrapper_pulse)(const pa_sample_spec*);
extern size_t (*pa_sample_size_dylibloader_wrapper_pulse)(const pa_sample_spec*);
extern size_t (*pa_sample_size_of_format_dylibloader_wrapper_pulse)( pa_sample_format_t);
extern pa_usec_t (*pa_bytes_to_usec_dylibloader_wrapper_pulse)( uint64_t,const pa_sample_spec*);
extern size_t (*pa_usec_to_bytes_dylibloader_wrapper_pulse)( pa_usec_t,const pa_sample_spec*);
extern pa_sample_spec* (*pa_sample_spec_init_dylibloader_wrapper_pulse)( pa_sample_spec*);
extern int (*pa_sample_format_valid_dylibloader_wrapper_pulse)( unsigned);
extern int (*pa_sample_rate_valid_dylibloader_wrapper_pulse)( uint32_t);
extern int (*pa_channels_valid_dylibloader_wrapper_pulse)( uint8_t);
extern int (*pa_sample_spec_valid_dylibloader_wrapper_pulse)(const pa_sample_spec*);
extern int (*pa_sample_spec_equal_dylibloader_wrapper_pulse)(const pa_sample_spec*,const pa_sample_spec*);
extern const char* (*pa_sample_format_to_string_dylibloader_wrapper_pulse)( pa_sample_format_t);
extern pa_sample_format_t (*pa_parse_sample_format_dylibloader_wrapper_pulse)(const char*);
extern char* (*pa_sample_spec_snprint_dylibloader_wrapper_pulse)( char*, size_t,const pa_sample_spec*);
extern char* (*pa_bytes_snprint_dylibloader_wrapper_pulse)( char*, size_t, unsigned);
extern int (*pa_sample_format_is_le_dylibloader_wrapper_pulse)( pa_sample_format_t);
extern int (*pa_sample_format_is_be_dylibloader_wrapper_pulse)( pa_sample_format_t);
extern int (*pa_direction_valid_dylibloader_wrapper_pulse)( pa_direction_t);
extern const char* (*pa_direction_to_string_dylibloader_wrapper_pulse)( pa_direction_t);
extern void (*pa_mainloop_api_once_dylibloader_wrapper_pulse)( pa_mainloop_api*, void*, void*);
extern pa_proplist* (*pa_proplist_new_dylibloader_wrapper_pulse)( void);
extern void (*pa_proplist_free_dylibloader_wrapper_pulse)( pa_proplist*);
extern int (*pa_proplist_key_valid_dylibloader_wrapper_pulse)(const char*);
extern int (*pa_proplist_sets_dylibloader_wrapper_pulse)( pa_proplist*,const char*,const char*);
extern int (*pa_proplist_setp_dylibloader_wrapper_pulse)( pa_proplist*,const char*);
extern int (*pa_proplist_setf_dylibloader_wrapper_pulse)( pa_proplist*,const char*,const char*,...);
extern int (*pa_proplist_set_dylibloader_wrapper_pulse)( pa_proplist*,const char*,const void*, size_t);
extern const char* (*pa_proplist_gets_dylibloader_wrapper_pulse)( pa_proplist*,const char*);
extern int (*pa_proplist_get_dylibloader_wrapper_pulse)( pa_proplist*,const char*,const void**, size_t*);
extern void (*pa_proplist_update_dylibloader_wrapper_pulse)( pa_proplist*, pa_update_mode_t,const pa_proplist*);
extern int (*pa_proplist_unset_dylibloader_wrapper_pulse)( pa_proplist*,const char*);
extern int (*pa_proplist_unset_many_dylibloader_wrapper_pulse)( pa_proplist*,const char* []);
extern const char* (*pa_proplist_iterate_dylibloader_wrapper_pulse)( pa_proplist*, void**);
extern char* (*pa_proplist_to_string_dylibloader_wrapper_pulse)( pa_proplist*);
extern char* (*pa_proplist_to_string_sep_dylibloader_wrapper_pulse)( pa_proplist*,const char*);
extern pa_proplist* (*pa_proplist_from_string_dylibloader_wrapper_pulse)(const char*);
extern int (*pa_proplist_contains_dylibloader_wrapper_pulse)( pa_proplist*,const char*);
extern void (*pa_proplist_clear_dylibloader_wrapper_pulse)( pa_proplist*);
extern pa_proplist* (*pa_proplist_copy_dylibloader_wrapper_pulse)(const pa_proplist*);
extern unsigned (*pa_proplist_size_dylibloader_wrapper_pulse)( pa_proplist*);
extern int (*pa_proplist_isempty_dylibloader_wrapper_pulse)( pa_proplist*);
extern int (*pa_proplist_equal_dylibloader_wrapper_pulse)( pa_proplist*, pa_proplist*);
extern pa_channel_map* (*pa_channel_map_init_dylibloader_wrapper_pulse)( pa_channel_map*);
extern pa_channel_map* (*pa_channel_map_init_mono_dylibloader_wrapper_pulse)( pa_channel_map*);
extern pa_channel_map* (*pa_channel_map_init_stereo_dylibloader_wrapper_pulse)( pa_channel_map*);
extern pa_channel_map* (*pa_channel_map_init_auto_dylibloader_wrapper_pulse)( pa_channel_map*, unsigned, pa_channel_map_def_t);
extern pa_channel_map* (*pa_channel_map_init_extend_dylibloader_wrapper_pulse)( pa_channel_map*, unsigned, pa_channel_map_def_t);
extern const char* (*pa_channel_position_to_string_dylibloader_wrapper_pulse)( pa_channel_position_t);
extern pa_channel_position_t (*pa_channel_position_from_string_dylibloader_wrapper_pulse)(const char*);
extern const char* (*pa_channel_position_to_pretty_string_dylibloader_wrapper_pulse)( pa_channel_position_t);
extern char* (*pa_channel_map_snprint_dylibloader_wrapper_pulse)( char*, size_t,const pa_channel_map*);
extern pa_channel_map* (*pa_channel_map_parse_dylibloader_wrapper_pulse)( pa_channel_map*,const char*);
extern int (*pa_channel_map_equal_dylibloader_wrapper_pulse)(const pa_channel_map*,const pa_channel_map*);
extern int (*pa_channel_map_valid_dylibloader_wrapper_pulse)(const pa_channel_map*);
extern int (*pa_channel_map_compatible_dylibloader_wrapper_pulse)(const pa_channel_map*,const pa_sample_spec*);
extern int (*pa_channel_map_superset_dylibloader_wrapper_pulse)(const pa_channel_map*,const pa_channel_map*);
extern int (*pa_channel_map_can_balance_dylibloader_wrapper_pulse)(const pa_channel_map*);
extern int (*pa_channel_map_can_fade_dylibloader_wrapper_pulse)(const pa_channel_map*);
extern int (*pa_channel_map_can_lfe_balance_dylibloader_wrapper_pulse)(const pa_channel_map*);
extern const char* (*pa_channel_map_to_name_dylibloader_wrapper_pulse)(const pa_channel_map*);
extern const char* (*pa_channel_map_to_pretty_name_dylibloader_wrapper_pulse)(const pa_channel_map*);
extern int (*pa_channel_map_has_position_dylibloader_wrapper_pulse)(const pa_channel_map*, pa_channel_position_t);
extern pa_channel_position_mask_t (*pa_channel_map_mask_dylibloader_wrapper_pulse)(const pa_channel_map*);
extern const char* (*pa_encoding_to_string_dylibloader_wrapper_pulse)( pa_encoding_t);
extern pa_encoding_t (*pa_encoding_from_string_dylibloader_wrapper_pulse)(const char*);
extern pa_format_info* (*pa_format_info_new_dylibloader_wrapper_pulse)( void);
extern pa_format_info* (*pa_format_info_copy_dylibloader_wrapper_pulse)(const pa_format_info*);
extern void (*pa_format_info_free_dylibloader_wrapper_pulse)( pa_format_info*);
extern int (*pa_format_info_valid_dylibloader_wrapper_pulse)(const pa_format_info*);
extern int (*pa_format_info_is_pcm_dylibloader_wrapper_pulse)(const pa_format_info*);
extern int (*pa_format_info_is_compatible_dylibloader_wrapper_pulse)(const pa_format_info*,const pa_format_info*);
extern char* (*pa_format_info_snprint_dylibloader_wrapper_pulse)( char*, size_t,const pa_format_info*);
extern pa_format_info* (*pa_format_info_from_string_dylibloader_wrapper_pulse)(const char*);
extern pa_format_info* (*pa_format_info_from_sample_spec_dylibloader_wrapper_pulse)(const pa_sample_spec*,const pa_channel_map*);
extern int (*pa_format_info_to_sample_spec_dylibloader_wrapper_pulse)(const pa_format_info*, pa_sample_spec*, pa_channel_map*);
extern pa_prop_type_t (*pa_format_info_get_prop_type_dylibloader_wrapper_pulse)(const pa_format_info*,const char*);
extern int (*pa_format_info_get_prop_int_dylibloader_wrapper_pulse)(const pa_format_info*,const char*, int*);
extern int (*pa_format_info_get_prop_int_range_dylibloader_wrapper_pulse)(const pa_format_info*,const char*, int*, int*);
extern int (*pa_format_info_get_prop_int_array_dylibloader_wrapper_pulse)(const pa_format_info*,const char*, int**, int*);
extern int (*pa_format_info_get_prop_string_dylibloader_wrapper_pulse)(const pa_format_info*,const char*, char**);
extern int (*pa_format_info_get_prop_string_array_dylibloader_wrapper_pulse)(const pa_format_info*,const char*, char***, int*);
extern void (*pa_format_info_free_string_array_dylibloader_wrapper_pulse)( char**, int);
extern void (*pa_format_info_set_prop_int_dylibloader_wrapper_pulse)( pa_format_info*,const char*, int);
extern void (*pa_format_info_set_prop_int_array_dylibloader_wrapper_pulse)( pa_format_info*,const char*,const int*, int);
extern void (*pa_format_info_set_prop_int_range_dylibloader_wrapper_pulse)( pa_format_info*,const char*, int, int);
extern void (*pa_format_info_set_prop_string_dylibloader_wrapper_pulse)( pa_format_info*,const char*,const char*);
extern void (*pa_format_info_set_prop_string_array_dylibloader_wrapper_pulse)( pa_format_info*,const char*,const char**, int);
extern void (*pa_format_info_set_sample_format_dylibloader_wrapper_pulse)( pa_format_info*, pa_sample_format_t);
extern void (*pa_format_info_set_rate_dylibloader_wrapper_pulse)( pa_format_info*, int);
extern void (*pa_format_info_set_channels_dylibloader_wrapper_pulse)( pa_format_info*, int);
extern void (*pa_format_info_set_channel_map_dylibloader_wrapper_pulse)( pa_format_info*,const pa_channel_map*);
extern pa_operation* (*pa_operation_ref_dylibloader_wrapper_pulse)( pa_operation*);
extern void (*pa_operation_unref_dylibloader_wrapper_pulse)( pa_operation*);
extern void (*pa_operation_cancel_dylibloader_wrapper_pulse)( pa_operation*);
extern pa_operation_state_t (*pa_operation_get_state_dylibloader_wrapper_pulse)( pa_operation*);
extern void (*pa_operation_set_state_callback_dylibloader_wrapper_pulse)( pa_operation*, pa_operation_notify_cb_t, void*);
extern pa_context* (*pa_context_new_dylibloader_wrapper_pulse)( pa_mainloop_api*,const char*);
extern pa_context* (*pa_context_new_with_proplist_dylibloader_wrapper_pulse)( pa_mainloop_api*,const char*, pa_proplist*);
extern void (*pa_context_unref_dylibloader_wrapper_pulse)( pa_context*);
extern pa_context* (*pa_context_ref_dylibloader_wrapper_pulse)( pa_context*);
extern void (*pa_context_set_state_callback_dylibloader_wrapper_pulse)( pa_context*, pa_context_notify_cb_t, void*);
extern void (*pa_context_set_event_callback_dylibloader_wrapper_pulse)( pa_context*, pa_context_event_cb_t, void*);
extern int (*pa_context_errno_dylibloader_wrapper_pulse)( pa_context*);
extern int (*pa_context_is_pending_dylibloader_wrapper_pulse)( pa_context*);
extern pa_context_state_t (*pa_context_get_state_dylibloader_wrapper_pulse)( pa_context*);
extern int (*pa_context_connect_dylibloader_wrapper_pulse)( pa_context*,const char*, pa_context_flags_t,const pa_spawn_api*);
extern void (*pa_context_disconnect_dylibloader_wrapper_pulse)( pa_context*);
extern pa_operation* (*pa_context_drain_dylibloader_wrapper_pulse)( pa_context*, pa_context_notify_cb_t, void*);
extern pa_operation* (*pa_context_exit_daemon_dylibloader_wrapper_pulse)( pa_context*, pa_context_success_cb_t, void*);
extern pa_operation* (*pa_context_set_default_sink_dylibloader_wrapper_pulse)( pa_context*,const char*, pa_context_success_cb_t, void*);
extern pa_operation* (*pa_context_set_default_source_dylibloader_wrapper_pulse)( pa_context*,const char*, pa_context_success_cb_t, void*);
extern int (*pa_context_is_local_dylibloader_wrapper_pulse)( pa_context*);
extern pa_operation* (*pa_context_set_name_dylibloader_wrapper_pulse)( pa_context*,const char*, pa_context_success_cb_t, void*);
extern const char* (*pa_context_get_server_dylibloader_wrapper_pulse)( pa_context*);
extern uint32_t (*pa_context_get_protocol_version_dylibloader_wrapper_pulse)( pa_context*);
extern uint32_t (*pa_context_get_server_protocol_version_dylibloader_wrapper_pulse)( pa_context*);
extern pa_operation* (*pa_context_proplist_update_dylibloader_wrapper_pulse)( pa_context*, pa_update_mode_t, pa_proplist*, pa_context_success_cb_t, void*);
extern pa_operation* (*pa_context_proplist_remove_dylibloader_wrapper_pulse)( pa_context*,const char* [], pa_context_success_cb_t, void*);
extern uint32_t (*pa_context_get_index_dylibloader_wrapper_pulse)( pa_context*);
extern pa_time_event* (*pa_context_rttime_new_dylibloader_wrapper_pulse)( pa_context*, pa_usec_t, pa_time_event_cb_t, void*);
extern void (*pa_context_rttime_restart_dylibloader_wrapper_pulse)( pa_context*, pa_time_event*, pa_usec_t);
extern size_t (*pa_context_get_tile_size_dylibloader_wrapper_pulse)( pa_context*,const pa_sample_spec*);
extern int (*pa_context_load_cookie_from_file_dylibloader_wrapper_pulse)( pa_context*,const char*);
extern int (*pa_cvolume_equal_dylibloader_wrapper_pulse)(const pa_cvolume*,const pa_cvolume*);
extern pa_cvolume* (*pa_cvolume_init_dylibloader_wrapper_pulse)( pa_cvolume*);
extern pa_cvolume* (*pa_cvolume_set_dylibloader_wrapper_pulse)( pa_cvolume*, unsigned, pa_volume_t);
extern char* (*pa_cvolume_snprint_dylibloader_wrapper_pulse)( char*, size_t,const pa_cvolume*);
extern char* (*pa_sw_cvolume_snprint_dB_dylibloader_wrapper_pulse)( char*, size_t,const pa_cvolume*);
extern char* (*pa_cvolume_snprint_verbose_dylibloader_wrapper_pulse)( char*, size_t,const pa_cvolume*,const pa_channel_map*, int);
extern char* (*pa_volume_snprint_dylibloader_wrapper_pulse)( char*, size_t, pa_volume_t);
extern char* (*pa_sw_volume_snprint_dB_dylibloader_wrapper_pulse)( char*, size_t, pa_volume_t);
extern char* (*pa_volume_snprint_verbose_dylibloader_wrapper_pulse)( char*, size_t, pa_volume_t, int);
extern pa_volume_t (*pa_cvolume_avg_dylibloader_wrapper_pulse)(const pa_cvolume*);
extern pa_volume_t (*pa_cvolume_avg_mask_dylibloader_wrapper_pulse)(const pa_cvolume*,const pa_channel_map*, pa_channel_position_mask_t);
extern pa_volume_t (*pa_cvolume_max_dylibloader_wrapper_pulse)(const pa_cvolume*);
extern pa_volume_t (*pa_cvolume_max_mask_dylibloader_wrapper_pulse)(const pa_cvolume*,const pa_channel_map*, pa_channel_position_mask_t);
extern pa_volume_t (*pa_cvolume_min_dylibloader_wrapper_pulse)(const pa_cvolume*);
extern pa_volume_t (*pa_cvolume_min_mask_dylibloader_wrapper_pulse)(const pa_cvolume*,const pa_channel_map*, pa_channel_position_mask_t);
extern int (*pa_cvolume_valid_dylibloader_wrapper_pulse)(const pa_cvolume*);
extern int (*pa_cvolume_channels_equal_to_dylibloader_wrapper_pulse)(const pa_cvolume*, pa_volume_t);
extern pa_volume_t (*pa_sw_volume_multiply_dylibloader_wrapper_pulse)( pa_volume_t, pa_volume_t);
extern pa_cvolume* (*pa_sw_cvolume_multiply_dylibloader_wrapper_pulse)( pa_cvolume*,const pa_cvolume*,const pa_cvolume*);
extern pa_cvolume* (*pa_sw_cvolume_multiply_scalar_dylibloader_wrapper_pulse)( pa_cvolume*,const pa_cvolume*, pa_volume_t);
extern pa_volume_t (*pa_sw_volume_divide_dylibloader_wrapper_pulse)( pa_volume_t, pa_volume_t);
extern pa_cvolume* (*pa_sw_cvolume_divide_dylibloader_wrapper_pulse)( pa_cvolume*,const pa_cvolume*,const pa_cvolume*);
extern pa_cvolume* (*pa_sw_cvolume_divide_scalar_dylibloader_wrapper_pulse)( pa_cvolume*,const pa_cvolume*, pa_volume_t);
extern pa_volume_t (*pa_sw_volume_from_dB_dylibloader_wrapper_pulse)( double);
extern double (*pa_sw_volume_to_dB_dylibloader_wrapper_pulse)( pa_volume_t);
extern pa_volume_t (*pa_sw_volume_from_linear_dylibloader_wrapper_pulse)( double);
extern double (*pa_sw_volume_to_linear_dylibloader_wrapper_pulse)( pa_volume_t);
extern pa_cvolume* (*pa_cvolume_remap_dylibloader_wrapper_pulse)( pa_cvolume*,const pa_channel_map*,const pa_channel_map*);
extern int (*pa_cvolume_compatible_dylibloader_wrapper_pulse)(const pa_cvolume*,const pa_sample_spec*);
extern int (*pa_cvolume_compatible_with_channel_map_dylibloader_wrapper_pulse)(const pa_cvolume*,const pa_channel_map*);
extern float (*pa_cvolume_get_balance_dylibloader_wrapper_pulse)(const pa_cvolume*,const pa_channel_map*);
extern pa_cvolume* (*pa_cvolume_set_balance_dylibloader_wrapper_pulse)( pa_cvolume*,const pa_channel_map*, float);
extern float (*pa_cvolume_get_fade_dylibloader_wrapper_pulse)(const pa_cvolume*,const pa_channel_map*);
extern pa_cvolume* (*pa_cvolume_set_fade_dylibloader_wrapper_pulse)( pa_cvolume*,const pa_channel_map*, float);
extern float (*pa_cvolume_get_lfe_balance_dylibloader_wrapper_pulse)(const pa_cvolume*,const pa_channel_map*);
extern pa_cvolume* (*pa_cvolume_set_lfe_balance_dylibloader_wrapper_pulse)( pa_cvolume*,const pa_channel_map*, float);
extern pa_cvolume* (*pa_cvolume_scale_dylibloader_wrapper_pulse)( pa_cvolume*, pa_volume_t);
extern pa_cvolume* (*pa_cvolume_scale_mask_dylibloader_wrapper_pulse)( pa_cvolume*, pa_volume_t, pa_channel_map*, pa_channel_position_mask_t);
extern pa_cvolume* (*pa_cvolume_set_position_dylibloader_wrapper_pulse)( pa_cvolume*,const pa_channel_map*, pa_channel_position_t, pa_volume_t);
extern pa_volume_t (*pa_cvolume_get_position_dylibloader_wrapper_pulse)( pa_cvolume*,const pa_channel_map*, pa_channel_position_t);
extern pa_cvolume* (*pa_cvolume_merge_dylibloader_wrapper_pulse)( pa_cvolume*,const pa_cvolume*,const pa_cvolume*);
extern pa_cvolume* (*pa_cvolume_inc_clamp_dylibloader_wrapper_pulse)( pa_cvolume*, pa_volume_t, pa_volume_t);
extern pa_cvolume* (*pa_cvolume_inc_dylibloader_wrapper_pulse)( pa_cvolume*, pa_volume_t);
extern pa_cvolume* (*pa_cvolume_dec_dylibloader_wrapper_pulse)( pa_cvolume*, pa_volume_t);
extern pa_stream* (*pa_stream_new_dylibloader_wrapper_pulse)( pa_context*,const char*,const pa_sample_spec*,const pa_channel_map*);
extern pa_stream* (*pa_stream_new_with_proplist_dylibloader_wrapper_pulse)( pa_context*,const char*,const pa_sample_spec*,const pa_channel_map*, pa_proplist*);
extern pa_stream* (*pa_stream_new_extended_dylibloader_wrapper_pulse)( pa_context*,const char*, pa_format_info**, unsigned int, pa_proplist*);
extern void (*pa_stream_unref_dylibloader_wrapper_pulse)( pa_stream*);
extern pa_stream* (*pa_stream_ref_dylibloader_wrapper_pulse)( pa_stream*);
extern pa_stream_state_t (*pa_stream_get_state_dylibloader_wrapper_pulse)( pa_stream*);
extern pa_context* (*pa_stream_get_context_dylibloader_wrapper_pulse)( pa_stream*);
extern uint32_t (*pa_stream_get_index_dylibloader_wrapper_pulse)( pa_stream*);
extern uint32_t (*pa_stream_get_device_index_dylibloader_wrapper_pulse)( pa_stream*);
extern const char* (*pa_stream_get_device_name_dylibloader_wrapper_pulse)( pa_stream*);
extern int (*pa_stream_is_suspended_dylibloader_wrapper_pulse)( pa_stream*);
extern int (*pa_stream_is_corked_dylibloader_wrapper_pulse)( pa_stream*);
extern int (*pa_stream_connect_playback_dylibloader_wrapper_pulse)( pa_stream*,const char*,const pa_buffer_attr*, pa_stream_flags_t,const pa_cvolume*, pa_stream*);
extern int (*pa_stream_connect_record_dylibloader_wrapper_pulse)( pa_stream*,const char*,const pa_buffer_attr*, pa_stream_flags_t);
extern int (*pa_stream_disconnect_dylibloader_wrapper_pulse)( pa_stream*);
extern int (*pa_stream_begin_write_dylibloader_wrapper_pulse)( pa_stream*, void**, size_t*);
extern int (*pa_stream_cancel_write_dylibloader_wrapper_pulse)( pa_stream*);
extern int (*pa_stream_write_dylibloader_wrapper_pulse)( pa_stream*,const void*, size_t, pa_free_cb_t, int64_t, pa_seek_mode_t);
extern int (*pa_stream_write_ext_free_dylibloader_wrapper_pulse)( pa_stream*,const void*, size_t, pa_free_cb_t, void*, int64_t, pa_seek_mode_t);
extern int (*pa_stream_peek_dylibloader_wrapper_pulse)( pa_stream*,const void**, size_t*);
extern int (*pa_stream_drop_dylibloader_wrapper_pulse)( pa_stream*);
extern size_t (*pa_stream_writable_size_dylibloader_wrapper_pulse)( pa_stream*);
extern size_t (*pa_stream_readable_size_dylibloader_wrapper_pulse)( pa_stream*);
extern pa_operation* (*pa_stream_drain_dylibloader_wrapper_pulse)( pa_stream*, pa_stream_success_cb_t, void*);
extern pa_operation* (*pa_stream_update_timing_info_dylibloader_wrapper_pulse)( pa_stream*, pa_stream_success_cb_t, void*);
extern void (*pa_stream_set_state_callback_dylibloader_wrapper_pulse)( pa_stream*, pa_stream_notify_cb_t, void*);
extern void (*pa_stream_set_write_callback_dylibloader_wrapper_pulse)( pa_stream*, pa_stream_request_cb_t, void*);
extern void (*pa_stream_set_read_callback_dylibloader_wrapper_pulse)( pa_stream*, pa_stream_request_cb_t, void*);
extern void (*pa_stream_set_overflow_callback_dylibloader_wrapper_pulse)( pa_stream*, pa_stream_notify_cb_t, void*);
extern int64_t (*pa_stream_get_underflow_index_dylibloader_wrapper_pulse)( pa_stream*);
extern void (*pa_stream_set_underflow_callback_dylibloader_wrapper_pulse)( pa_stream*, pa_stream_notify_cb_t, void*);
extern void (*pa_stream_set_started_callback_dylibloader_wrapper_pulse)( pa_stream*, pa_stream_notify_cb_t, void*);
extern void (*pa_stream_set_latency_update_callback_dylibloader_wrapper_pulse)( pa_stream*, pa_stream_notify_cb_t, void*);
extern void (*pa_stream_set_moved_callback_dylibloader_wrapper_pulse)( pa_stream*, pa_stream_notify_cb_t, void*);
extern void (*pa_stream_set_suspended_callback_dylibloader_wrapper_pulse)( pa_stream*, pa_stream_notify_cb_t, void*);
extern void (*pa_stream_set_event_callback_dylibloader_wrapper_pulse)( pa_stream*, pa_stream_event_cb_t, void*);
extern void (*pa_stream_set_buffer_attr_callback_dylibloader_wrapper_pulse)( pa_stream*, pa_stream_notify_cb_t, void*);
extern pa_operation* (*pa_stream_cork_dylibloader_wrapper_pulse)( pa_stream*, int, pa_stream_success_cb_t, void*);
extern pa_operation* (*pa_stream_flush_dylibloader_wrapper_pulse)( pa_stream*, pa_stream_success_cb_t, void*);
extern pa_operation* (*pa_stream_prebuf_dylibloader_wrapper_pulse)( pa_stream*, pa_stream_success_cb_t, void*);
extern pa_operation* (*pa_stream_trigger_dylibloader_wrapper_pulse)( pa_stream*, pa_stream_success_cb_t, void*);
extern pa_operation* (*pa_stream_set_name_dylibloader_wrapper_pulse)( pa_stream*,const char*, pa_stream_success_cb_t, void*);
extern int (*pa_stream_get_time_dylibloader_wrapper_pulse)( pa_stream*, pa_usec_t*);
extern int (*pa_stream_get_latency_dylibloader_wrapper_pulse)( pa_stream*, pa_usec_t*, int*);
extern const pa_timing_info* (*pa_stream_get_timing_info_dylibloader_wrapper_pulse)( pa_stream*);
extern const pa_sample_spec* (*pa_stream_get_sample_spec_dylibloader_wrapper_pulse)( pa_stream*);
extern const pa_channel_map* (*pa_stream_get_channel_map_dylibloader_wrapper_pulse)( pa_stream*);
extern const pa_format_info* (*pa_stream_get_format_info_dylibloader_wrapper_pulse)( pa_stream*);
extern const pa_buffer_attr* (*pa_stream_get_buffer_attr_dylibloader_wrapper_pulse)( pa_stream*);
extern pa_operation* (*pa_stream_set_buffer_attr_dylibloader_wrapper_pulse)( pa_stream*,const pa_buffer_attr*, pa_stream_success_cb_t, void*);
extern pa_operation* (*pa_stream_update_sample_rate_dylibloader_wrapper_pulse)( pa_stream*, uint32_t, pa_stream_success_cb_t, void*);
extern pa_operation* (*pa_stream_proplist_update_dylibloader_wrapper_pulse)( pa_stream*, pa_update_mode_t, pa_proplist*, pa_stream_success_cb_t, void*);
extern pa_operation* (*pa_stream_proplist_remove_dylibloader_wrapper_pulse)( pa_stream*,const char* [], pa_stream_success_cb_t, void*);
extern int (*pa_stream_set_monitor_stream_dylibloader_wrapper_pulse)( pa_stream*, uint32_t);
extern uint32_t (*pa_stream_get_monitor_stream_dylibloader_wrapper_pulse)( pa_stream*);
extern pa_operation* (*pa_context_get_sink_info_by_name_dylibloader_wrapper_pulse)( pa_context*,const char*, pa_sink_info_cb_t, void*);
extern pa_operation* (*pa_context_get_sink_info_by_index_dylibloader_wrapper_pulse)( pa_context*, uint32_t, pa_sink_info_cb_t, void*);
extern pa_operation* (*pa_context_get_sink_info_list_dylibloader_wrapper_pulse)( pa_context*, pa_sink_info_cb_t, void*);
extern pa_operation* (*pa_context_set_sink_volume_by_index_dylibloader_wrapper_pulse)( pa_context*, uint32_t,const pa_cvolume*, pa_context_success_cb_t, void*);
extern pa_operation* (*pa_context_set_sink_volume_by_name_dylibloader_wrapper_pulse)( pa_context*,const char*,const pa_cvolume*, pa_context_success_cb_t, void*);
extern pa_operation* (*pa_context_set_sink_mute_by_index_dylibloader_wrapper_pulse)( pa_context*, uint32_t, int, pa_context_success_cb_t, void*);
extern pa_operation* (*pa_context_set_sink_mute_by_name_dylibloader_wrapper_pulse)( pa_context*,const char*, int, pa_context_success_cb_t, void*);
extern pa_operation* (*pa_context_suspend_sink_by_name_dylibloader_wrapper_pulse)( pa_context*,const char*, int, pa_context_success_cb_t, void*);
extern pa_operation* (*pa_context_suspend_sink_by_index_dylibloader_wrapper_pulse)( pa_context*, uint32_t, int, pa_context_success_cb_t, void*);
extern pa_operation* (*pa_context_set_sink_port_by_index_dylibloader_wrapper_pulse)( pa_context*, uint32_t,const char*, pa_context_success_cb_t, void*);
extern pa_operation* (*pa_context_set_sink_port_by_name_dylibloader_wrapper_pulse)( pa_context*,const char*,const char*, pa_context_success_cb_t, void*);
extern pa_operation* (*pa_context_get_source_info_by_name_dylibloader_wrapper_pulse)( pa_context*,const char*, pa_source_info_cb_t, void*);
extern pa_operation* (*pa_context_get_source_info_by_index_dylibloader_wrapper_pulse)( pa_context*, uint32_t, pa_source_info_cb_t, void*);
extern pa_operation* (*pa_context_get_source_info_list_dylibloader_wrapper_pulse)( pa_context*, pa_source_info_cb_t, void*);
extern pa_operation* (*pa_context_set_source_volume_by_index_dylibloader_wrapper_pulse)( pa_context*, uint32_t,const pa_cvolume*, pa_context_success_cb_t, void*);
extern pa_operation* (*pa_context_set_source_volume_by_name_dylibloader_wrapper_pulse)( pa_context*,const char*,const pa_cvolume*, pa_context_success_cb_t, void*);
extern pa_operation* (*pa_context_set_source_mute_by_index_dylibloader_wrapper_pulse)( pa_context*, uint32_t, int, pa_context_success_cb_t, void*);
extern pa_operation* (*pa_context_set_source_mute_by_name_dylibloader_wrapper_pulse)( pa_context*,const char*, int, pa_context_success_cb_t, void*);
extern pa_operation* (*pa_context_suspend_source_by_name_dylibloader_wrapper_pulse)( pa_context*,const char*, int, pa_context_success_cb_t, void*);
extern pa_operation* (*pa_context_suspend_source_by_index_dylibloader_wrapper_pulse)( pa_context*, uint32_t, int, pa_context_success_cb_t, void*);
extern pa_operation* (*pa_context_set_source_port_by_index_dylibloader_wrapper_pulse)( pa_context*, uint32_t,const char*, pa_context_success_cb_t, void*);
extern pa_operation* (*pa_context_set_source_port_by_name_dylibloader_wrapper_pulse)( pa_context*,const char*,const char*, pa_context_success_cb_t, void*);
extern pa_operation* (*pa_context_get_server_info_dylibloader_wrapper_pulse)( pa_context*, pa_server_info_cb_t, void*);
extern pa_operation* (*pa_context_get_module_info_dylibloader_wrapper_pulse)( pa_context*, uint32_t, pa_module_info_cb_t, void*);
extern pa_operation* (*pa_context_get_module_info_list_dylibloader_wrapper_pulse)( pa_context*, pa_module_info_cb_t, void*);
extern pa_operation* (*pa_context_load_module_dylibloader_wrapper_pulse)( pa_context*,const char*,const char*, pa_context_index_cb_t, void*);
extern pa_operation* (*pa_context_unload_module_dylibloader_wrapper_pulse)( pa_context*, uint32_t, pa_context_success_cb_t, void*);
extern pa_operation* (*pa_context_get_client_info_dylibloader_wrapper_pulse)( pa_context*, uint32_t, pa_client_info_cb_t, void*);
extern pa_operation* (*pa_context_get_client_info_list_dylibloader_wrapper_pulse)( pa_context*, pa_client_info_cb_t, void*);
extern pa_operation* (*pa_context_kill_client_dylibloader_wrapper_pulse)( pa_context*, uint32_t, pa_context_success_cb_t, void*);
extern pa_operation* (*pa_context_get_card_info_by_index_dylibloader_wrapper_pulse)( pa_context*, uint32_t, pa_card_info_cb_t, void*);
extern pa_operation* (*pa_context_get_card_info_by_name_dylibloader_wrapper_pulse)( pa_context*,const char*, pa_card_info_cb_t, void*);
extern pa_operation* (*pa_context_get_card_info_list_dylibloader_wrapper_pulse)( pa_context*, pa_card_info_cb_t, void*);
extern pa_operation* (*pa_context_set_card_profile_by_index_dylibloader_wrapper_pulse)( pa_context*, uint32_t,const char*, pa_context_success_cb_t, void*);
extern pa_operation* (*pa_context_set_card_profile_by_name_dylibloader_wrapper_pulse)( pa_context*,const char*,const char*, pa_context_success_cb_t, void*);
extern pa_operation* (*pa_context_set_port_latency_offset_dylibloader_wrapper_pulse)( pa_context*,const char*,const char*, int64_t, pa_context_success_cb_t, void*);
extern pa_operation* (*pa_context_get_sink_input_info_dylibloader_wrapper_pulse)( pa_context*, uint32_t, pa_sink_input_info_cb_t, void*);
extern pa_operation* (*pa_context_get_sink_input_info_list_dylibloader_wrapper_pulse)( pa_context*, pa_sink_input_info_cb_t, void*);
extern pa_operation* (*pa_context_move_sink_input_by_name_dylibloader_wrapper_pulse)( pa_context*, uint32_t,const char*, pa_context_success_cb_t, void*);
extern pa_operation* (*pa_context_move_sink_input_by_index_dylibloader_wrapper_pulse)( pa_context*, uint32_t, uint32_t, pa_context_success_cb_t, void*);
extern pa_operation* (*pa_context_set_sink_input_volume_dylibloader_wrapper_pulse)( pa_context*, uint32_t,const pa_cvolume*, pa_context_success_cb_t, void*);
extern pa_operation* (*pa_context_set_sink_input_mute_dylibloader_wrapper_pulse)( pa_context*, uint32_t, int, pa_context_success_cb_t, void*);
extern pa_operation* (*pa_context_kill_sink_input_dylibloader_wrapper_pulse)( pa_context*, uint32_t, pa_context_success_cb_t, void*);
extern pa_operation* (*pa_context_get_source_output_info_dylibloader_wrapper_pulse)( pa_context*, uint32_t, pa_source_output_info_cb_t, void*);
extern pa_operation* (*pa_context_get_source_output_info_list_dylibloader_wrapper_pulse)( pa_context*, pa_source_output_info_cb_t, void*);
extern pa_operation* (*pa_context_move_source_output_by_name_dylibloader_wrapper_pulse)( pa_context*, uint32_t,const char*, pa_context_success_cb_t, void*);
extern pa_operation* (*pa_context_move_source_output_by_index_dylibloader_wrapper_pulse)( pa_context*, uint32_t, uint32_t, pa_context_success_cb_t, void*);
extern pa_operation* (*pa_context_set_source_output_volume_dylibloader_wrapper_pulse)( pa_context*, uint32_t,const pa_cvolume*, pa_context_success_cb_t, void*);
extern pa_operation* (*pa_context_set_source_output_mute_dylibloader_wrapper_pulse)( pa_context*, uint32_t, int, pa_context_success_cb_t, void*);
extern pa_operation* (*pa_context_kill_source_output_dylibloader_wrapper_pulse)( pa_context*, uint32_t, pa_context_success_cb_t, void*);
extern pa_operation* (*pa_context_stat_dylibloader_wrapper_pulse)( pa_context*, pa_stat_info_cb_t, void*);
extern pa_operation* (*pa_context_get_sample_info_by_name_dylibloader_wrapper_pulse)( pa_context*,const char*, pa_sample_info_cb_t, void*);
extern pa_operation* (*pa_context_get_sample_info_by_index_dylibloader_wrapper_pulse)( pa_context*, uint32_t, pa_sample_info_cb_t, void*);
extern pa_operation* (*pa_context_get_sample_info_list_dylibloader_wrapper_pulse)( pa_context*, pa_sample_info_cb_t, void*);
extern pa_operation* (*pa_context_get_autoload_info_by_name_dylibloader_wrapper_pulse)( pa_context*,const char*, pa_autoload_type_t, pa_autoload_info_cb_t, void*);
extern pa_operation* (*pa_context_get_autoload_info_by_index_dylibloader_wrapper_pulse)( pa_context*, uint32_t, pa_autoload_info_cb_t, void*);
extern pa_operation* (*pa_context_get_autoload_info_list_dylibloader_wrapper_pulse)( pa_context*, pa_autoload_info_cb_t, void*);
extern pa_operation* (*pa_context_add_autoload_dylibloader_wrapper_pulse)( pa_context*,const char*, pa_autoload_type_t,const char*,const char*, pa_context_index_cb_t, void*);
extern pa_operation* (*pa_context_remove_autoload_by_name_dylibloader_wrapper_pulse)( pa_context*,const char*, pa_autoload_type_t, pa_context_success_cb_t, void*);
extern pa_operation* (*pa_context_remove_autoload_by_index_dylibloader_wrapper_pulse)( pa_context*, uint32_t, pa_context_success_cb_t, void*);
extern pa_operation* (*pa_context_subscribe_dylibloader_wrapper_pulse)( pa_context*, pa_subscription_mask_t, pa_context_success_cb_t, void*);
extern void (*pa_context_set_subscribe_callback_dylibloader_wrapper_pulse)( pa_context*, pa_context_subscribe_cb_t, void*);
extern int (*pa_stream_connect_upload_dylibloader_wrapper_pulse)( pa_stream*, size_t);
extern int (*pa_stream_finish_upload_dylibloader_wrapper_pulse)( pa_stream*);
extern pa_operation* (*pa_context_remove_sample_dylibloader_wrapper_pulse)( pa_context*,const char*, pa_context_success_cb_t, void*);
extern pa_operation* (*pa_context_play_sample_dylibloader_wrapper_pulse)( pa_context*,const char*,const char*, pa_volume_t, pa_context_success_cb_t, void*);
extern pa_operation* (*pa_context_play_sample_with_proplist_dylibloader_wrapper_pulse)( pa_context*,const char*,const char*, pa_volume_t, pa_proplist*, pa_context_play_sample_cb_t, void*);
extern const char* (*pa_strerror_dylibloader_wrapper_pulse)( int);
extern void* (*pa_xmalloc_dylibloader_wrapper_pulse)( size_t);
extern void* (*pa_xmalloc0_dylibloader_wrapper_pulse)( size_t);
extern void* (*pa_xrealloc_dylibloader_wrapper_pulse)( void*, size_t);
extern void (*pa_xfree_dylibloader_wrapper_pulse)( void*);
extern char* (*pa_xstrdup_dylibloader_wrapper_pulse)(const char*);
extern char* (*pa_xstrndup_dylibloader_wrapper_pulse)(const char*, size_t);
extern void* (*pa_xmemdup_dylibloader_wrapper_pulse)(const void*, size_t);
extern char* (*pa_utf8_valid_dylibloader_wrapper_pulse)(const char*);
extern char* (*pa_ascii_valid_dylibloader_wrapper_pulse)(const char*);
extern char* (*pa_utf8_filter_dylibloader_wrapper_pulse)(const char*);
extern char* (*pa_ascii_filter_dylibloader_wrapper_pulse)(const char*);
extern char* (*pa_utf8_to_locale_dylibloader_wrapper_pulse)(const char*);
extern char* (*pa_locale_to_utf8_dylibloader_wrapper_pulse)(const char*);
extern pa_threaded_mainloop* (*pa_threaded_mainloop_new_dylibloader_wrapper_pulse)( void);
extern void (*pa_threaded_mainloop_free_dylibloader_wrapper_pulse)( pa_threaded_mainloop*);
extern int (*pa_threaded_mainloop_start_dylibloader_wrapper_pulse)( pa_threaded_mainloop*);
extern void (*pa_threaded_mainloop_stop_dylibloader_wrapper_pulse)( pa_threaded_mainloop*);
extern void (*pa_threaded_mainloop_lock_dylibloader_wrapper_pulse)( pa_threaded_mainloop*);
extern void (*pa_threaded_mainloop_unlock_dylibloader_wrapper_pulse)( pa_threaded_mainloop*);
extern void (*pa_threaded_mainloop_wait_dylibloader_wrapper_pulse)( pa_threaded_mainloop*);
extern void (*pa_threaded_mainloop_signal_dylibloader_wrapper_pulse)( pa_threaded_mainloop*, int);
extern void (*pa_threaded_mainloop_accept_dylibloader_wrapper_pulse)( pa_threaded_mainloop*);
extern int (*pa_threaded_mainloop_get_retval_dylibloader_wrapper_pulse)( pa_threaded_mainloop*);
extern pa_mainloop_api* (*pa_threaded_mainloop_get_api_dylibloader_wrapper_pulse)( pa_threaded_mainloop*);
extern int (*pa_threaded_mainloop_in_thread_dylibloader_wrapper_pulse)( pa_threaded_mainloop*);
extern void (*pa_threaded_mainloop_set_name_dylibloader_wrapper_pulse)( pa_threaded_mainloop*,const char*);
extern pa_mainloop* (*pa_mainloop_new_dylibloader_wrapper_pulse)( void);
extern void (*pa_mainloop_free_dylibloader_wrapper_pulse)( pa_mainloop*);
extern int (*pa_mainloop_prepare_dylibloader_wrapper_pulse)( pa_mainloop*, int);
extern int (*pa_mainloop_poll_dylibloader_wrapper_pulse)( pa_mainloop*);
extern int (*pa_mainloop_dispatch_dylibloader_wrapper_pulse)( pa_mainloop*);
extern int (*pa_mainloop_get_retval_dylibloader_wrapper_pulse)( pa_mainloop*);
extern int (*pa_mainloop_iterate_dylibloader_wrapper_pulse)( pa_mainloop*, int, int*);
extern int (*pa_mainloop_run_dylibloader_wrapper_pulse)( pa_mainloop*, int*);
extern pa_mainloop_api* (*pa_mainloop_get_api_dylibloader_wrapper_pulse)( pa_mainloop*);
extern void (*pa_mainloop_quit_dylibloader_wrapper_pulse)( pa_mainloop*, int);
extern void (*pa_mainloop_wakeup_dylibloader_wrapper_pulse)( pa_mainloop*);
extern void (*pa_mainloop_set_poll_func_dylibloader_wrapper_pulse)( pa_mainloop*, pa_poll_func, void*);
extern int (*pa_signal_init_dylibloader_wrapper_pulse)( pa_mainloop_api*);
extern void (*pa_signal_done_dylibloader_wrapper_pulse)( void);
extern pa_signal_event* (*pa_signal_new_dylibloader_wrapper_pulse)( int, pa_signal_cb_t, void*);
extern void (*pa_signal_free_dylibloader_wrapper_pulse)( pa_signal_event*);
extern void (*pa_signal_set_destroy_dylibloader_wrapper_pulse)( pa_signal_event*, pa_signal_destroy_cb_t);
extern char* (*pa_get_user_name_dylibloader_wrapper_pulse)( char*, size_t);
extern char* (*pa_get_host_name_dylibloader_wrapper_pulse)( char*, size_t);
extern char* (*pa_get_fqdn_dylibloader_wrapper_pulse)( char*, size_t);
extern char* (*pa_get_home_dir_dylibloader_wrapper_pulse)( char*, size_t);
extern char* (*pa_get_binary_name_dylibloader_wrapper_pulse)( char*, size_t);
extern char* (*pa_path_get_filename_dylibloader_wrapper_pulse)(const char*);
extern int (*pa_msleep_dylibloader_wrapper_pulse)( unsigned long);
extern struct timeval* (*pa_gettimeofday_dylibloader_wrapper_pulse)(struct timeval*);
extern pa_usec_t (*pa_timeval_diff_dylibloader_wrapper_pulse)(struct timeval*,struct timeval*);
extern int (*pa_timeval_cmp_dylibloader_wrapper_pulse)(struct timeval*,struct timeval*);
extern pa_usec_t (*pa_timeval_age_dylibloader_wrapper_pulse)(struct timeval*);
extern struct timeval* (*pa_timeval_add_dylibloader_wrapper_pulse)(struct timeval*, pa_usec_t);
extern struct timeval* (*pa_timeval_sub_dylibloader_wrapper_pulse)(struct timeval*, pa_usec_t);
extern struct timeval* (*pa_timeval_store_dylibloader_wrapper_pulse)(struct timeval*, pa_usec_t);
extern pa_usec_t (*pa_timeval_load_dylibloader_wrapper_pulse)(struct timeval*);
extern pa_usec_t (*pa_rtclock_now_dylibloader_wrapper_pulse)( void);
int initialize_pulse(int verbose);
#ifdef __cplusplus
}
#endif
#endif
#else
#include <pulse/pulseaudio.h>
#endif

class AudioDriverPulseAudio : public AudioDriver {
	Thread thread;
	Mutex mutex;

	pa_mainloop *pa_ml = nullptr;
	pa_context *pa_ctx = nullptr;
	pa_stream *pa_str = nullptr;
	pa_stream *pa_rec_str = nullptr;
	pa_channel_map pa_map = {};
	pa_channel_map pa_rec_map = {};

	String output_device_name = "Default";
	String new_output_device = "Default";
	String default_output_device;

	String input_device_name;
	String new_input_device;
	String default_input_device;

	Vector<int32_t> samples_in;
	Vector<int16_t> samples_out;

	unsigned int mix_rate = 0;
	unsigned int buffer_frames = 0;
	unsigned int pa_buffer_size = 0;
	int channels = 0;
	int pa_ready = 0;
	int pa_status = 0;
	PackedStringArray pa_devices;
	PackedStringArray pa_rec_devices;

	SafeFlag active;
	SafeFlag exit_thread;

	float latency = 0;

	static void pa_state_cb(pa_context *c, void *userdata);
	static void pa_sink_info_cb(pa_context *c, const pa_sink_info *l, int eol, void *userdata);
	static void pa_source_info_cb(pa_context *c, const pa_source_info *l, int eol, void *userdata);
	static void pa_server_info_cb(pa_context *c, const pa_server_info *i, void *userdata);
	static void pa_sinklist_cb(pa_context *c, const pa_sink_info *l, int eol, void *userdata);
	static void pa_sourcelist_cb(pa_context *c, const pa_source_info *l, int eol, void *userdata);

	Error init_output_device();
	void finish_output_device();

	Error init_input_device();
	void finish_input_device();

	Error detect_channels(bool capture = false);

	static void thread_func(void *p_udata);

public:
	virtual const char *get_name() const override {
		return "PulseAudio";
	}

	virtual Error init() override;
	virtual void start() override;
	virtual int get_mix_rate() const override;
	virtual SpeakerMode get_speaker_mode() const override;
	virtual float get_latency() override;

	virtual void lock() override;
	virtual void unlock() override;
	virtual void finish() override;

	virtual PackedStringArray get_output_device_list() override;
	virtual String get_output_device() override;
	virtual void set_output_device(const String &p_name) override;

	virtual Error input_start() override;
	virtual Error input_stop() override;

	virtual PackedStringArray get_input_device_list() override;
	virtual String get_input_device() override;
	virtual void set_input_device(const String &p_name) override;

	AudioDriverPulseAudio();
	~AudioDriverPulseAudio() {}
};

#endif // PULSEAUDIO_ENABLED
#endif // defined(LINUXBSD_ENABLED)

#ifdef ANDROID_ENABLED

#include <SLES/OpenSLES.h>
#include <SLES/OpenSLES_Android.h>

class AudioDriverOpenSL : public AudioDriver {
	bool active = false;
	Mutex mutex;

	enum {
		BUFFER_COUNT = 2
	};

	bool pause = false;

	uint32_t buffer_size = 0;
	int16_t *buffers[BUFFER_COUNT] = {};
	int32_t *mixdown_buffer = nullptr;
	int last_free = 0;

	Vector<int16_t> rec_buffer;

	SLPlayItf playItf = nullptr;
	SLRecordItf recordItf = nullptr;
	SLObjectItf sl = nullptr;
	SLEngineItf EngineItf = nullptr;
	SLObjectItf OutputMix = nullptr;
	SLObjectItf player = nullptr;
	SLObjectItf recorder = nullptr;
	SLAndroidSimpleBufferQueueItf bufferQueueItf = nullptr;
	SLAndroidSimpleBufferQueueItf recordBufferQueueItf = nullptr;
	SLDataSource audioSource;
	SLDataFormat_PCM pcm;
	SLDataSink audioSink;
	SLDataLocator_OutputMix locator_outputmix;

	static AudioDriverOpenSL *s_ad;

	void _buffer_callback(
			SLAndroidSimpleBufferQueueItf queueItf);

	static void _buffer_callbacks(
			SLAndroidSimpleBufferQueueItf queueItf,
			void *pContext);

	void _record_buffer_callback(
			SLAndroidSimpleBufferQueueItf queueItf);

	static void _record_buffer_callbacks(
			SLAndroidSimpleBufferQueueItf queueItf,
			void *pContext);

	Error init_input_device();

public:
	virtual const char *get_name() const override {
		return "Android";
	}

	virtual Error init() override;
	virtual void start() override;
	virtual int get_mix_rate() const override;
	virtual SpeakerMode get_speaker_mode() const override;

	virtual void lock() override;
	virtual void unlock() override;
	virtual void finish() override;

	virtual Error input_start() override;
	virtual Error input_stop() override;

	void set_pause(bool p_pause);

	AudioDriverOpenSL();
};


#endif // defined(ANDROID_ENABLED)


#if defined(WINDOWS_ENABLED) || defined(UNIX_ENABLED)
#if defined(WINDOWS_ENABLED)
#include <windows.h>
#endif
struct FileAccessPipe {
#ifdef WINDOWS_ENABLED
	using PipeHandle = HANDLE;
	HANDLE fd[2] = { nullptr, nullptr };
#else
	using PipeHandle = int;
	bool unlink_on_close = false;
	int fd[2] = { -1, -1 };
#endif
	mutable Error last_error = OK;
	String path;
	String path_src;
	void _close();

	Error open_existing(PipeHandle p_rfd, PipeHandle p_wfd, bool p_blocking);
	Error open_internal(const String &p_path, int p_mode_flags);
	bool is_open() const;
	String get_path() const;
	String get_path_absolute() const;
	void seek(uint64_t p_position) {}
	void seek_end(int64_t p_position = 0) {}
	uint64_t get_position() const { return 0; }
	uint64_t get_length() const;
	bool eof_reached() const { return false; }
	uint64_t get_buffer(uint8_t *p_dst, uint64_t p_length) const;
	Error get_error() const;
	Error resize(int64_t p_length) { return ERR_UNAVAILABLE; }
	void flush() {}
	bool store_buffer(const uint8_t *p_src, uint64_t p_length);
	bool file_exists(const String &p_name) { return false; }
	void close();

	FileAccessPipe() = default;
	~FileAccessPipe();

	static const FileAccessOps *_get_ops() {
		static const FileAccessOps s_ops = []() {
			FileAccessOps o;
			o.open_internal = [](void *d, const String &p, int m) { return static_cast<FileAccessPipe *>(d)->open_internal(p, m); };
			o.is_open = [](const void *d) { return static_cast<const FileAccessPipe *>(d)->is_open(); };
			o.get_path = [](const void *d) { return static_cast<const FileAccessPipe *>(d)->get_path(); };
			o.get_path_absolute = [](const void *d) { return static_cast<const FileAccessPipe *>(d)->get_path_absolute(); };
			o.seek = [](void *, uint64_t) {};
			o.seek_end = [](void *, int64_t) {};
			o.get_position = [](const void *) -> uint64_t { return 0; };
			o.get_length = [](const void *d) { return static_cast<const FileAccessPipe *>(d)->get_length(); };
			o.eof_reached = [](const void *) { return false; };
			o.get_buffer = [](const void *d, uint8_t *dst, uint64_t len) { return static_cast<const FileAccessPipe *>(d)->get_buffer(dst, len); };
			o.get_error = [](const void *d) { return static_cast<const FileAccessPipe *>(d)->get_error(); };
			o.store_buffer = [](void *d, const uint8_t *src, uint64_t len) { return static_cast<FileAccessPipe *>(d)->store_buffer(src, len); };
			o.close = [](void *d) { static_cast<FileAccessPipe *>(d)->close(); };
			o.file_exists = [](void *, const String &) { return false; };
			o.destroy_backend = [](void *d) { memdelete(static_cast<FileAccessPipe *>(d)); };
			return o;
		}();
		return &s_ops;
	}

	static Ref<FileAccess> create() {
		return FileAccess::from_backend(_get_ops(), memnew(FileAccessPipe));
	}

	static Ref<FileAccess> create_existing(PipeHandle p_rfd, PipeHandle p_wfd, bool p_blocking) {
		FileAccessPipe *backend = memnew(FileAccessPipe);
		backend->open_existing(p_rfd, p_wfd, p_blocking);
		return FileAccess::from_backend(_get_ops(), backend);
	}
};
#endif // WINDOWS_ENABLED || UNIX_ENABLED

#if defined(_WIN32)
#include <windows.h>

// Crash handler exception only enabled with MSVC
#if defined(DEBUG_ENABLED)
#define CRASH_HANDLER_EXCEPTION 1

#ifdef _MSC_VER
extern DWORD CrashHandlerException(EXCEPTION_POINTERS* ep);
#endif

#endif

#ifdef WASAPI_ENABLED


#include <windows.h>

#include <audioclient.h>
#include <mmdeviceapi.h>

class AudioDriverWASAPI : public AudioDriver {
	class AudioDeviceWASAPI {
	public:
		IAudioClient *audio_client = nullptr;
		IAudioRenderClient *render_client = nullptr; // Output
		IAudioCaptureClient *capture_client = nullptr; // Input
		SafeFlag active;

		WORD format_tag = 0;
		WORD bits_per_sample = 0;
		unsigned int channels = 0;
		unsigned int frame_size = 0;

		String device_name = "Default"; // Output OR Input
		String new_device = "Default"; // Output OR Input

		AudioDeviceWASAPI() {}
	};

	AudioDeviceWASAPI audio_input;
	AudioDeviceWASAPI audio_output;

	Mutex mutex;
	Thread thread;

	Vector<int32_t> samples_in;

	unsigned int channels = 0;
	int mix_rate = 0;
	int buffer_frames = 0;
	int target_latency_ms = 0;
	float real_latency = 0.0;
	bool using_audio_client_3 = false;

	SafeFlag exit_thread;

	static _FORCE_INLINE_ void write_sample(WORD format_tag, int bits_per_sample, BYTE *buffer, int i, int32_t sample);
	static _FORCE_INLINE_ int32_t read_sample(WORD format_tag, int bits_per_sample, BYTE *buffer, int i);
	static void thread_func(void *p_udata);

	Error init_output_device(bool p_reinit = false);
	Error init_input_device(bool p_reinit = false);

	Error finish_output_device();
	Error finish_input_device();

	Error audio_device_init(AudioDeviceWASAPI *p_device, bool p_input, bool p_reinit, bool p_no_audio_client_3 = false);
	Error audio_device_finish(AudioDeviceWASAPI *p_device);
	PackedStringArray audio_device_get_list(bool p_input);

public:
	virtual const char *get_name() const override {
		return "WASAPI";
	}

	virtual Error init() override;
	virtual void start() override;
	virtual int get_mix_rate() const override;
	virtual SpeakerMode get_speaker_mode() const override;
	virtual float get_latency() override;

	virtual void lock() override;
	virtual void unlock() override;
	virtual void finish() override;

	virtual PackedStringArray get_output_device_list() override;
	virtual String get_output_device() override;
	virtual void set_output_device(const String &p_name) override;

	virtual Error input_start() override;
	virtual Error input_stop() override;

	virtual PackedStringArray get_input_device_list() override;
	virtual String get_input_device() override;
	virtual void set_input_device(const String &p_name) override;

	AudioDriverWASAPI();
};

#endif // WASAPI_ENABLED

#ifdef WINMIDI_ENABLED


#include <windows.h>

#include <mmsystem.h>

namespace MIDIDriverWinMidi
{
void CALLBACK read(
	HMIDIIN hMidiIn, UINT wMsg, DWORD_PTR dwInstance, DWORD_PTR dwParam1, DWORD_PTR dwParam2);
void initialize();
void finalize();
Error open();
void close();
} // namespace MIDIDriverWinMidi

#endif // WINMIDI_ENABLED

#ifdef XAUDIO2_ENABLED

#include <windows.h>

#include <wrl/client.h>
#include <xaudio2.h>

class AudioDriverXAudio2 : public AudioDriver {
	enum {
		AUDIO_BUFFERS = 2
	};

	struct XAudio2DriverVoiceCallback : public IXAudio2VoiceCallback {
		HANDLE buffer_end_event;

		XAudio2DriverVoiceCallback() :
				buffer_end_event(CreateEvent(nullptr, FALSE, FALSE, nullptr)) {}

		virtual ~XAudio2DriverVoiceCallback() {
			CloseHandle(buffer_end_event);
		}

		void STDMETHODCALLTYPE OnBufferEnd(void *pBufferContext) {
			SetEvent(buffer_end_event);
		}

		//Unused methods are stubs
		void STDMETHODCALLTYPE OnStreamEnd() {}
		void STDMETHODCALLTYPE OnVoiceProcessingPassEnd() {}
		void STDMETHODCALLTYPE OnVoiceProcessingPassStart(UINT32 SamplesRequired) {}
		void STDMETHODCALLTYPE OnBufferStart(void *pBufferContext) {}
		void STDMETHODCALLTYPE OnLoopEnd(void *pBufferContext) {}
		void STDMETHODCALLTYPE OnVoiceError(void *pBufferContext, HRESULT Error) {}
	};

	Thread thread;
	Mutex mutex;

	int32_t *samples_in = nullptr;
	int16_t *samples_out[AUDIO_BUFFERS];

	static void thread_func(void *p_udata);
	int buffer_size = 0;

	unsigned int mix_rate = 0;
	SpeakerMode speaker_mode = SpeakerMode::SPEAKER_MODE_STEREO;

	int channels = 0;

	SafeFlag active;
	SafeFlag exit_thread;
	bool pcm_open = false;

	WAVEFORMATEX wave_format = {};
	Microsoft::WRL::ComPtr<IXAudio2> xaudio;
	int current_buffer = 0;
	IXAudio2MasteringVoice *mastering_voice = nullptr;
	XAUDIO2_BUFFER xaudio_buffer[AUDIO_BUFFERS];
	IXAudio2SourceVoice *source_voice = nullptr;
	XAudio2DriverVoiceCallback voice_callback;

public:
	virtual const char *get_name() const override {
		return "XAudio2";
	}

	virtual Error init() override;
	virtual void start() override;
	virtual int get_mix_rate() const override;
	virtual SpeakerMode get_speaker_mode() const override;
	virtual float get_latency() override;

	virtual void lock() override;
	virtual void unlock() override;
	virtual void finish() override;

	AudioDriverXAudio2();
	~AudioDriverXAudio2() {}
};

#endif

#include <dwrite.h>
#include <dwrite_2.h>
#include <io.h>
#include <shellapi.h>
#include <windows.h>
#include <windowsx.h>

#ifdef DEBUG_ENABLED
// Forward error messages to OutputDebugString
#define WINDOWS_DEBUG_OUTPUT_ENABLED
#endif

#ifndef ENABLE_VIRTUAL_TERMINAL_PROCESSING
#define ENABLE_VIRTUAL_TERMINAL_PROCESSING 0x4
#endif

#ifndef SAFE_RELEASE
#define SAFE_RELEASE(x)                                                                            \
	if (x != nullptr) {                                                                            \
		x->Release();                                                                              \
		x = nullptr;                                                                               \
	}
#endif

template <typename T> class ComAutoreleaseRef
{
public:
	T* reference = nullptr;

	_FORCE_INLINE_ T* operator->() { return reference; }

	_FORCE_INLINE_ const T* operator->() const { return reference; }

	_FORCE_INLINE_ T* operator*() { return reference; }

	_FORCE_INLINE_ const T* operator*() const { return reference; }

	_FORCE_INLINE_ bool is_valid() const { return reference != nullptr; }

	_FORCE_INLINE_ bool is_null() const { return reference == nullptr; }

	ComAutoreleaseRef() {}

	ComAutoreleaseRef(T* p_ref) { reference = p_ref; }

	~ComAutoreleaseRef()
	{
		if (reference != nullptr) {
			reference->Release();
			reference = nullptr;
		}
	}
};

#endif // defined(_WIN32)

#ifdef WINDOWS_ENABLED


#include <cstdio>

struct FileAccessWindows {
	static constexpr auto READ = FileAccess::READ;
	static constexpr auto WRITE = FileAccess::WRITE;
	static constexpr auto READ_WRITE = FileAccess::READ_WRITE;
	static constexpr auto WRITE_READ = FileAccess::WRITE_READ;
	static constexpr auto ACCESS_RESOURCES = FileAccess::ACCESS_RESOURCES;
	static constexpr auto ACCESS_USERDATA = FileAccess::ACCESS_USERDATA;
	static constexpr auto ACCESS_FILESYSTEM = FileAccess::ACCESS_FILESYSTEM;

	FileAccess *_owner = nullptr;
	FILE *f = nullptr;
	int flags = 0;
	mutable int prev_op = 0;
	mutable Error last_error = OK;
	String path;
	String path_src;
	String save_path;

	static HashSet<String> invalid_files;
	static inline FileAccess::FileCloseFailNotify &close_fail_notify = FileAccess::close_fail_notify;

	FileAccess::AccessType get_access_type() const { return _owner ? _owner->get_access_type() : FileAccess::ACCESS_FILESYSTEM; }
	static bool is_backup_save_enabled() { return FileAccess::is_backup_save_enabled(); }

	void check_errors(bool p_write = false) const;
	void _close();

	static bool is_path_invalid(const String &p_path);

	String fix_path(const String &p_path) const;
	Error open_internal(const String &p_path, int p_mode_flags);
	bool is_open() const;

	String get_path() const;
	String get_path_absolute() const;

	void seek(uint64_t p_position);
	void seek_end(int64_t p_position = 0);
	uint64_t get_position() const;
	uint64_t get_length() const;

	bool eof_reached() const;
	uint64_t get_buffer(uint8_t *p_dst, uint64_t p_length) const;
	Error get_error() const;

	Error resize(int64_t p_length);
	void flush();
	bool store_buffer(const uint8_t *p_src, uint64_t p_length);

	bool file_exists(const String &p_name);

	uint64_t _get_modified_time(const String &p_file);
	uint64_t _get_access_time(const String &p_file);
	int64_t _get_size(const String &p_file);
	uint32_t _get_unix_permissions(const String &p_file);
	Error _set_unix_permissions(const String &p_file, uint32_t p_permissions);

	bool _get_hidden_attribute(const String &p_file);
	Error _set_hidden_attribute(const String &p_file, bool p_hidden);
	bool _get_read_only_attribute(const String &p_file);
	Error _set_read_only_attribute(const String &p_file, bool p_ro);

	PackedByteArray _get_extended_attribute(const String &p_file, const String &p_attribute_name);
	Error _set_extended_attribute(const String &p_file, const String &p_attribute_name, const PackedByteArray &p_data);
	Error _remove_extended_attribute(const String &p_file, const String &p_attribute_name);
	PackedStringArray _get_extended_attributes_list(const String &p_file);

	void close();

	static void initialize();
	static void finalize();

	FileAccessWindows() = default;
	~FileAccessWindows();

	static const FileAccessOps *_get_ops() {
		static const FileAccessOps s_ops = []() {
			FileAccessOps o;
			o.open_internal = [](void *d, const String &p, int m) { return static_cast<FileAccessWindows *>(d)->open_internal(p, m); };
			o.is_open = [](const void *d) { return static_cast<const FileAccessWindows *>(d)->is_open(); };
			o.get_path = [](const void *d) { return static_cast<const FileAccessWindows *>(d)->get_path(); };
			o.get_path_absolute = [](const void *d) { return static_cast<const FileAccessWindows *>(d)->get_path_absolute(); };
			o.seek = [](void *d, uint64_t p) { static_cast<FileAccessWindows *>(d)->seek(p); };
			o.seek_end = [](void *d, int64_t p) { static_cast<FileAccessWindows *>(d)->seek_end(p); };
			o.get_position = [](const void *d) { return static_cast<const FileAccessWindows *>(d)->get_position(); };
			o.get_length = [](const void *d) { return static_cast<const FileAccessWindows *>(d)->get_length(); };
			o.eof_reached = [](const void *d) { return static_cast<const FileAccessWindows *>(d)->eof_reached(); };
			o.get_buffer = [](const void *d, uint8_t *dst, uint64_t len) { return static_cast<const FileAccessWindows *>(d)->get_buffer(dst, len); };
			o.get_error = [](const void *d) { return static_cast<const FileAccessWindows *>(d)->get_error(); };
			o.resize = [](void *d, int64_t len) { return static_cast<FileAccessWindows *>(d)->resize(len); };
			o.flush = [](void *d) { static_cast<FileAccessWindows *>(d)->flush(); };
			o.store_buffer = [](void *d, const uint8_t *src, uint64_t len) { return static_cast<FileAccessWindows *>(d)->store_buffer(src, len); };
			o.close = [](void *d) { static_cast<FileAccessWindows *>(d)->close(); };
			o.file_exists = [](void *d, const String &n) { return static_cast<FileAccessWindows *>(d)->file_exists(n); };
			o.get_modified_time = [](void *d, const String &f) { return static_cast<FileAccessWindows *>(d)->_get_modified_time(f); };
			o.get_access_time = [](void *d, const String &f) { return static_cast<FileAccessWindows *>(d)->_get_access_time(f); };
			o.get_size = [](void *d, const String &f) { return static_cast<FileAccessWindows *>(d)->_get_size(f); };
			o.get_unix_permissions = [](void *d, const String &f) { return static_cast<FileAccessWindows *>(d)->_get_unix_permissions(f); };
			o.set_unix_permissions = [](void *d, const String &f, uint32_t perm) { return static_cast<FileAccessWindows *>(d)->_set_unix_permissions(f, perm); };
			o.get_hidden_attribute = [](void *d, const String &f) { return static_cast<FileAccessWindows *>(d)->_get_hidden_attribute(f); };
			o.set_hidden_attribute = [](void *d, const String &f, bool h) { return static_cast<FileAccessWindows *>(d)->_set_hidden_attribute(f, h); };
			o.get_read_only_attribute = [](void *d, const String &f) { return static_cast<FileAccessWindows *>(d)->_get_read_only_attribute(f); };
			o.set_read_only_attribute = [](void *d, const String &f, bool ro) { return static_cast<FileAccessWindows *>(d)->_set_read_only_attribute(f, ro); };
			o.get_extended_attribute = [](void *d, const String &f, const String &a) { return static_cast<FileAccessWindows *>(d)->_get_extended_attribute(f, a); };
			o.set_extended_attribute = [](void *d, const String &f, const String &a, const Vector<uint8_t> &v) { return static_cast<FileAccessWindows *>(d)->_set_extended_attribute(f, a, v); };
			o.remove_extended_attribute = [](void *d, const String &f, const String &a) { return static_cast<FileAccessWindows *>(d)->_remove_extended_attribute(f, a); };
			o.get_extended_attributes_list = [](void *d, const String &f) { return static_cast<FileAccessWindows *>(d)->_get_extended_attributes_list(f); };
			o.destroy_backend = [](void *d) { memdelete(static_cast<FileAccessWindows *>(d)); };
			return o;
		}();
		return &s_ops;
	}

	static Ref<FileAccess> create() {
		Ref<FileAccess> fa;
		fa.instantiate();
		FileAccessWindows *backend = memnew(FileAccessWindows);
		backend->_owner = fa.ptr();
		fa->_bind_backend(_get_ops(), backend);
		return fa;
	}
};

#endif // WINDOWS_ENABLED

#ifdef WINDOWS_ENABLED


#include <windows.h>

struct DirAccessWindows {
	enum {
		MAX_DRIVES = 26
	};

	DirAccess *_owner = nullptr;
	HANDLE h = INVALID_HANDLE_VALUE;
	WIN32_FIND_DATAW fu = {};

	using DriveInfo = Pair<String, String>;

	LocalVector<DriveInfo> drives;
	void _update_drives();

	String current_dir;
	bool _cisdir = false;
	bool _cishidden = false;

	String _get_root_path() const { return _owner ? _owner->_get_root_path() : String(); }
	String _get_root_string() const { return _owner ? _owner->_get_root_string() : String(); }

	String fix_path(const String &p_path) const;

	Error list_dir_begin();
	String get_next();
	bool current_is_dir() const;
	bool current_is_hidden() const;
	void list_dir_end();

	int get_drive_count();
	String get_drive(int p_drive);
	String get_drive_label(int p_drive);

	Error change_dir(String p_dir);
	String get_current_dir(bool p_include_drive = true) const;

	bool file_exists(String p_file);
	bool dir_exists(String p_dir);

	Error make_dir(String p_dir);

	Error rename(String p_path, String p_new_path);
	Error remove(String p_path);

	bool is_link(String p_file);
	String read_link(String p_file);
	Error create_link(String p_source, String p_target);

	uint64_t get_space_left();

	String get_filesystem_type() const;
	bool is_case_sensitive(const String &p_path) const;
	bool is_equivalent(const String &p_path_a, const String &p_path_b) const;

	DirAccessWindows();
	~DirAccessWindows();

	static const DirAccessOps *_get_ops() {
		static const DirAccessOps s_ops = []() {
			DirAccessOps o;
			o.list_dir_begin = [](void *d) { return static_cast<DirAccessWindows *>(d)->list_dir_begin(); };
			o.get_next = [](void *d) { return static_cast<DirAccessWindows *>(d)->get_next(); };
			o.current_is_dir = [](const void *d) { return static_cast<const DirAccessWindows *>(d)->current_is_dir(); };
			o.current_is_hidden = [](const void *d) { return static_cast<const DirAccessWindows *>(d)->current_is_hidden(); };
			o.list_dir_end = [](void *d) { static_cast<DirAccessWindows *>(d)->list_dir_end(); };
			o.get_drive_count = [](void *d) { return static_cast<DirAccessWindows *>(d)->get_drive_count(); };
			o.get_drive = [](void *d, int idx) { return static_cast<DirAccessWindows *>(d)->get_drive(idx); };
			o.get_drive_label = [](void *d, int idx) { return static_cast<DirAccessWindows *>(d)->get_drive_label(idx); };
			o.change_dir = [](void *d, String p) { return static_cast<DirAccessWindows *>(d)->change_dir(p); };
			o.get_current_dir = [](const void *d, bool inc) { return static_cast<const DirAccessWindows *>(d)->get_current_dir(inc); };
			o.make_dir = [](void *d, String p) { return static_cast<DirAccessWindows *>(d)->make_dir(p); };
			o.file_exists = [](void *d, String p) { return static_cast<DirAccessWindows *>(d)->file_exists(p); };
			o.dir_exists = [](void *d, String p) { return static_cast<DirAccessWindows *>(d)->dir_exists(p); };
			o.get_space_left = [](void *d) { return static_cast<DirAccessWindows *>(d)->get_space_left(); };
			o.rename = [](void *d, String from, String to) { return static_cast<DirAccessWindows *>(d)->rename(from, to); };
			o.remove = [](void *d, String n) { return static_cast<DirAccessWindows *>(d)->remove(n); };
			o.is_link = [](void *d, String f) { return static_cast<DirAccessWindows *>(d)->is_link(f); };
			o.read_link = [](void *d, String f) { return static_cast<DirAccessWindows *>(d)->read_link(f); };
			o.create_link = [](void *d, String s, String t) { return static_cast<DirAccessWindows *>(d)->create_link(s, t); };
			o.get_filesystem_type = [](const void *d) { return static_cast<const DirAccessWindows *>(d)->get_filesystem_type(); };
			o.is_case_sensitive = [](const void *d, const String &p) { return static_cast<const DirAccessWindows *>(d)->is_case_sensitive(p); };
			o.is_equivalent = [](const void *d, const String &a, const String &b) { return static_cast<const DirAccessWindows *>(d)->is_equivalent(a, b); };
			o.destroy_backend = [](void *d) { memdelete(static_cast<DirAccessWindows *>(d)); };
			return o;
		}();
		return &s_ops;
	}

	static Ref<DirAccess> create() {
		Ref<DirAccess> da;
		da.instantiate();
		DirAccessWindows *backend = memnew(DirAccessWindows);
		backend->_owner = da.ptr();
		da->_bind_backend(_get_ops(), backend);
		return da;
	}
};

#endif // WINDOWS_ENABLED

#if defined(WINDOWS_ENABLED)


void _ip_windows_make_default();

#endif // WINDOWS_ENABLED

#ifdef WINDOWS_ENABLED


#include <winsock2.h>
#include <ws2tcpip.h>


#endif // WINDOWS_ENABLED

#ifdef WINDOWS_ENABLED

void init_thread_win();

#ifdef DOUBLE_CLICK
#undef DOUBLE_CLICK
#endif

#endif // WINDOWS_ENABLED


#if defined(MACOS_ENABLED) || defined(LINUXBSD_ENABLED) || defined(WINDOWS_ENABLED)
class CrashHandler {
	bool disabled = false;

public:
	void initialize();
	void disable();
	bool is_disabled() const { return disabled; }

	CrashHandler();
	~CrashHandler();
};
#endif

#endif // !VOLTAIRE_GAME_MODULE

void register_core_driver_types();
void unregister_core_driver_types();
void register_driver_types();
void unregister_driver_types();

#endif // DRIVERS_UNIX_AND_AUDIO_DRIVERS_HH
