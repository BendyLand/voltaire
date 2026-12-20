/**************************************************************************/
/*  os.hh                                                                 */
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

#include <cstdarg>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <type_traits>

#include "core/io/file_access.hh"
#include "core/io/ip.hh"
#include "core/io/resource.hh"
#include "core/math/geometry.hh"
#include "core/math/math_3d.hh"
#include "core/math/vector2.hh"
#include "core/os/condition_variable.hh"
#include "core/os/memory.hh"
#include "core/os/mutex.hh"
#include "core/string/ustring.hh"
#include "core/templates/hash_map.hh"
#include "core/templates/list.hh"
#include "core/templates/rb_set.hh"
#include "core/typedefs.hh"

// ---------------------------------------------------------------------------
// Engine
// ---------------------------------------------------------------------------

namespace Engine
{
	inline uint64_t frames_drawn = 0;
	inline uint32_t _frame_delay = 0;
	inline uint64_t _frame_ticks = 0;
	inline double _process_step = 0;
	inline int ips = 60;
	inline int user_ips = 60;
	inline double physics_jitter_fix = 0.5;
	inline double _fps = 1;
	inline int _max_fps = 0;
	inline int _audio_output_latency = 0;
	inline double _time_scale = 1.0;
	inline double _game_time_scale = 1.0;
	inline double _user_time_scale = 1.0;
	inline uint64_t _physics_frames = 0;
	inline int max_physics_steps_per_frame = 8;
	inline int max_user_physics_steps_per_frame = 8;
	inline double _physics_interpolation_fraction = 0.0f;
	inline bool abort_on_gpu_errors = false;
	inline bool use_validation_layers = false;
	inline bool generate_spirv_debug_info = false;
	inline bool extra_gpu_memory_tracking = false;
#if defined(DEBUG_ENABLED) || defined(DEV_ENABLED)
	inline bool accurate_breadcrumbs = false;
#endif
	inline int32_t gpu_idx = -1;
	inline uint64_t _process_frames = 0;
	inline bool _in_physics = false;
	inline bool editor_hint = false;
	inline bool project_manager_hint = false;
	inline bool extension_reloading = false;
	inline bool embedded_in_editor = false;
	inline bool recovery_mode_hint = false;
	inline bool _print_header = true;
	inline String write_movie_path;
	inline String shader_cache_path;
	inline constexpr int SERVER_SYNC_FRAME_COUNT_WARNING = 5;
	inline int server_syncs = 0;
	inline bool frame_server_synced = false;
	inline bool freeze_time_scale = false;
	inline void (*max_fps_changed_callback)(int) = nullptr;
	void _update_time_scale();
	void set_physics_ticks_per_second(int p_ips);
	int get_physics_ticks_per_second();
	int get_user_physics_ticks_per_second();
	void set_max_physics_steps_per_frame(int p_max_physics_steps);
	int get_max_physics_steps_per_frame();
	int get_user_max_physics_steps_per_frame();
	void set_physics_jitter_fix(double p_threshold);
	double get_physics_jitter_fix();
	void set_max_fps(int p_fps);
	int get_max_fps();
	void set_audio_output_latency(int p_msec);
	int get_audio_output_latency();
	uint64_t get_frames_drawn();

	inline double get_frames_per_second() { return _fps; }

	inline uint64_t get_physics_frames() { return _physics_frames; }

	inline uint64_t get_process_frames() { return _process_frames; }

	inline bool is_in_physics_frame() { return _in_physics; }

	inline uint64_t get_frame_ticks() { return _frame_ticks; }

	inline double get_process_step() { return _process_step; }

	inline double get_physics_interpolation_fraction() { return _physics_interpolation_fraction; }

	void set_time_scale(double p_scale);
	double get_time_scale();
	void set_user_time_scale(double p_scale);
	double get_effective_time_scale();
	double get_unfrozen_time_scale();

	void set_print_to_stdout(bool p_enabled);
	bool is_printing_to_stdout();

	void set_print_error_messages(bool p_enabled);
	bool is_printing_error_messages();
	void print_header(const String& p_string);
	void print_header_rich(const String& p_string);

	void set_frame_delay(uint32_t p_msec);
	uint32_t get_frame_delay();

#ifdef TOOLS_ENABLED
	_FORCE_INLINE_ void set_editor_hint(bool p_enabled) { editor_hint = p_enabled; }

	_FORCE_INLINE_ bool is_editor_hint() { return editor_hint; }

	_FORCE_INLINE_ void set_project_manager_hint(bool p_enabled)
	{
		project_manager_hint = p_enabled;
	}

	_FORCE_INLINE_ bool is_project_manager_hint() { return project_manager_hint; }

	_FORCE_INLINE_ void set_extension_reloading_enabled(bool p_enabled)
	{
		extension_reloading = p_enabled;
	}

	_FORCE_INLINE_ bool is_extension_reloading_enabled() { return extension_reloading; }

	_FORCE_INLINE_ void set_recovery_mode_hint(bool p_enabled)
	{
		recovery_mode_hint = p_enabled;
	}

	_FORCE_INLINE_ bool is_recovery_mode_hint() { return recovery_mode_hint; }
#else
	_FORCE_INLINE_ void set_editor_hint(bool p_enabled) {}

	_FORCE_INLINE_ bool is_editor_hint() { return false; }

	_FORCE_INLINE_ void set_project_manager_hint(bool p_enabled) {}

	_FORCE_INLINE_ bool is_project_manager_hint() { return false; }

	_FORCE_INLINE_ void set_extension_reloading_enabled(bool p_enabled) {}

	_FORCE_INLINE_ bool is_extension_reloading_enabled() { return false; }

	_FORCE_INLINE_ void set_recovery_mode_hint(bool p_enabled) {}

	_FORCE_INLINE_ bool is_recovery_mode_hint() { return false; }
#endif

	String get_license_text();

	void set_write_movie_path(const String& p_path);
	String get_write_movie_path();

	String get_architecture_name();

	void set_shader_cache_path(const String& p_path);
	String get_shader_cache_path();

	bool is_abort_on_gpu_errors_enabled();
	bool is_validation_layers_enabled();
	bool is_generate_spirv_debug_info_enabled();
	bool is_extra_gpu_memory_tracking_enabled();
#if defined(DEBUG_ENABLED) || defined(DEV_ENABLED)
	bool is_accurate_breadcrumbs_enabled();
#endif
	int32_t get_gpu_index();

	void increment_frames_drawn();
	bool notify_frame_server_synced();

	void set_freeze_time_scale(bool p_frozen);
	void set_embedded_in_editor(bool p_enabled);
	bool is_embedded_in_editor();
} // namespace Engine

// ---------------------------------------------------------------------------
// Logger & RemoteFilesystemClient
// ---------------------------------------------------------------------------

class RegEx;

/**
 * Tagged logger supporting standard/platform console backends, rotated log files, and composite fan-out.
 */
struct Logger
{
	enum Kind
	{
		KIND_BACKEND = 0,
		KIND_ROTATED_FILE = 1,
		KIND_COMPOSITE = 2,
	};

	enum ErrorType
	{
		ERR_ERROR,
		ERR_WARNING,
		ERR_SCRIPT,
		ERR_SHADER
	};

	enum Backend
	{
		BACKEND_STD,
		BACKEND_WINDOWS_TERMINAL,
		BACKEND_SYSLOG,
		BACKEND_OS_LOG,
		BACKEND_ANDROID,
	};

	// Plain C-style data record for rotated file logging state (active when kind == KIND_ROTATED_FILE).
	struct RotatedFileState
	{
		String base_path;
		int max_files = 10;
		Ref<FileAccess> file;
		Ref<RegEx> strip_ansi_regex;
	};

	static inline bool _flush_stdout_on_print = true;

	Kind kind = KIND_BACKEND;
	Backend backend = BACKEND_STD;
#ifdef __APPLE__
	void* os_log_handle = nullptr;
#endif
	RotatedFileState* file_state = nullptr;
	Vector<Logger*> loggers;

	static constexpr const char* error_type_string(ErrorType p_type)
	{
		switch (p_type) {
		case ERR_ERROR:
			return "ERROR";
		case ERR_WARNING:
			return "WARNING";
		case ERR_SCRIPT:
			return "SCRIPT ERROR";
		case ERR_SHADER:
			return "SHADER ERROR";
		}
		return "UNKNOWN ERROR";
	}

	static constexpr const char* error_type_indent(ErrorType p_type)
	{
		switch (p_type) {
		case ERR_ERROR:
			return "   ";
		case ERR_WARNING:
			return "     ";
		case ERR_SCRIPT:
			return "          ";
		case ERR_SHADER:
			return "          ";
		}
		return "           ";
	}

	bool should_log(bool p_err);
	void clear_old_backups();
	void rotate_file();

	static void set_flush_stdout_on_print(bool p_value);

	void logv(const char* p_format, va_list p_list, bool p_err) _PRINTF_FORMAT_ATTRIBUTE_2_0;
	void logf(const char* p_format, ...) _PRINTF_FORMAT_ATTRIBUTE_2_3;
	void logf_error(const char* p_format, ...) _PRINTF_FORMAT_ATTRIBUTE_2_3;

	void add_logger(Logger* p_logger);

	explicit Logger(Backend p_backend = BACKEND_STD) noexcept : kind(KIND_BACKEND), backend(p_backend) {}
	Logger(const String& p_base_path, int p_max_files = 10);
	explicit Logger(const Vector<Logger*>& p_loggers);
#ifdef __APPLE__
	explicit Logger(const char* p_subsystem);
#endif

	~Logger();
};

class RemoteFilesystemClient
{
	String cache_path;
	HashSet<String> validated_directories;

protected:
	String _get_cache_path() { return cache_path; }

	using FileCache = Pair<String, Pair<uint64_t, uint64_t>>;

	virtual bool _is_configured() { return !cache_path.is_empty(); }

	// Can be re-implemented per platform. If so, feel free to ignore get_cache_path()
	virtual Vector<FileCache> _load_cache_file();
	virtual Error _store_file(
		const String& p_path, const LocalVector<uint8_t>& p_file, uint64_t& r_modified_time);
	virtual Error _remove_file(const String& p_path);
	virtual Error _store_cache_file(const Vector<FileCache>& p_cache);
	virtual Error _synchronize_with_server(
		const String& p_host, int p_port, const String& p_password, String& r_cache_path);

	virtual void _update_cache_path(String& r_cache_path);

public:
	Error synchronize_with_server(
		const String& p_host, int p_port, const String& p_password, String& r_cache_path);

	virtual ~RemoteFilesystemClient() {}
};

// ---------------------------------------------------------------------------
// OS
// ---------------------------------------------------------------------------

typedef int64_t ProcessID;

enum Month
{
	/// Start at 1 to follow Windows SYSTEMTIME structure
	/// https://msdn.microsoft.com/en-us/library/windows/desktop/ms724950(v=vs.85).aspx
	MONTH_JANUARY = 1,
	MONTH_FEBRUARY,
	MONTH_MARCH,
	MONTH_APRIL,
	MONTH_MAY,
	MONTH_JUNE,
	MONTH_JULY,
	MONTH_AUGUST,
	MONTH_SEPTEMBER,
	MONTH_OCTOBER,
	MONTH_NOVEMBER,
	MONTH_DECEMBER,
};

enum Weekday : uint8_t
{
	WEEKDAY_SUNDAY,
	WEEKDAY_MONDAY,
	WEEKDAY_TUESDAY,
	WEEKDAY_WEDNESDAY,
	WEEKDAY_THURSDAY,
	WEEKDAY_FRIDAY,
	WEEKDAY_SATURDAY,
};

class OS final
{
public:
	OS() = delete;
	~OS() = delete;
	OS(const OS&) = delete;
	OS& operator=(const OS&) = delete;

	typedef void (*ImeCallback)(void* p_inp, const String& p_text, Point2 p_selection);
	typedef bool (*HasServerFeatureCallback)(const String& p_feature);

	enum RenderThreadMode
	{
		RENDER_THREAD_UNSAFE,
		RENDER_THREAD_SAFE,
		RENDER_SEPARATE_THREAD,
	};

	enum StdHandleType
	{
		STD_HANDLE_INVALID,
		STD_HANDLE_CONSOLE,
		STD_HANDLE_FILE,
		STD_HANDLE_PIPE,
		STD_HANDLE_UNKNOWN,
	};

	enum RenderingSource
	{
		RENDERING_SOURCE_DEFAULT,
		RENDERING_SOURCE_PROJECT_SETTING,
		RENDERING_SOURCE_COMMANDLINE,
		RENDERING_SOURCE_FALLBACK
	};

	enum PlatformString
	{
		PLATFORM_STRING_FILE_MANAGER_OPEN,
		PLATFORM_STRING_FILE_MANAGER_SHOW,
	};

	enum PreferredTextureFormat
	{
		PREFERRED_TEXTURE_FORMAT_S3TC_BPTC,
		PREFERRED_TEXTURE_FORMAT_ETC2_ASTC
	};

	enum SystemDir
	{
		SYSTEM_DIR_DESKTOP,
		SYSTEM_DIR_DCIM,
		SYSTEM_DIR_DOCUMENTS,
		SYSTEM_DIR_DOWNLOADS,
		SYSTEM_DIR_MOVIES,
		SYSTEM_DIR_MUSIC,
		SYSTEM_DIR_PICTURES,
		SYSTEM_DIR_RINGTONES,
	};

	// Plain C calendar date and time snapshot returned by OS::get_datetime.
	struct DateTime
	{
		int64_t year = 0;
		Month month = (Month)0;
		uint8_t day = 0;
		Weekday weekday = (Weekday)0;
		uint8_t hour = 0;
		uint8_t minute = 0;
		uint8_t second = 0;
		bool dst = false;
	};

	using TimeZoneInfo = Pair<int, String>;

	using GDExtensionData = Pair<Pair<bool, String*>, Pair<bool, Vector<String>*>>;

public:
	static inline uint64_t target_ticks = 0;
	static inline String _execpath;
	static inline List<String> _cmdline;
	static inline List<String> _user_args;
	static inline bool _keep_screen_on = true;
	static inline bool low_processor_usage_mode = false;
	static inline int low_processor_usage_mode_sleep_usec = 10000;
	static inline bool _delta_smoothing_enabled = false;
	static inline bool _verbose_stdout = false;
	static inline bool _debug_stdout = false;
	static inline String _local_clipboard;
	static inline int _exit_code = EXIT_SUCCESS;
	static inline bool _allow_hidpi = false;
	static inline bool _allow_layered = false;
	static inline bool _stdout_enabled = true;
	static inline bool _stderr_enabled = true;
	static inline bool _writing_movie = false;
	static inline bool _in_editor = false;
	static inline bool _embedded_in_editor = false;
	static inline bool _cmdline_tool = false;

	static inline bool restart_on_exit = false;
	static inline String _initial_launch_cwd;

	static inline bool (*_main_loop_iterate_cb)() = nullptr;
	static inline void (*_main_loop_force_redraw_cb)() = nullptr;
	static inline bool (*_main_loop_is_iterating_cb)() = nullptr;

	static void set_main_loop_callbacks(
		bool (*p_iterate)(), void (*p_force_redraw)(), bool (*p_is_iterating)())
	{
		_main_loop_iterate_cb = p_iterate;
		_main_loop_force_redraw_cb = p_force_redraw;
		_main_loop_is_iterating_cb = p_is_iterating;
	}
	static bool iterate_main_loop()
	{
		return _main_loop_iterate_cb ? _main_loop_iterate_cb() : true;
	}
	static void request_main_loop_redraw()
	{
		if (_main_loop_force_redraw_cb) {
			_main_loop_force_redraw_cb();
		}
	}
	static bool is_main_loop_iterating()
	{
		return _main_loop_is_iterating_cb ? _main_loop_is_iterating_cb() : false;
	}
	static inline List<String> restart_commandline;

	static inline String _current_rendering_driver_name = "";
	static inline RenderingSource _current_rendering_driver_name_source = RENDERING_SOURCE_DEFAULT;
	static inline String _current_rendering_method;
	static inline RenderingSource _current_rendering_method_source = RENDERING_SOURCE_DEFAULT;
	static inline bool _is_gles_over_gl = false;

	static inline RemoteFilesystemClient default_rfs;

	// Benchmark data tracking
	static inline bool use_benchmark = false;
	static inline String benchmark_file;
	static inline HashMap<Pair<String, String>, uint64_t> benchmark_marks_from;
	static inline HashMap<Pair<String, String>, double> benchmark_marks_final;

	static inline HasServerFeatureCallback has_server_feature_callback = nullptr;
	static inline bool _separate_thread_render = false;
	static inline bool _silent_crash_handler = false;

	static bool _check_internal_feature_support(const String& p_feature);

	friend int test_main(int p_argc, char* p_argv[]);
	static void _set_logger(Logger* p_logger);
	static inline bool _initialized = false;
	static inline Logger* _logger = nullptr;

	// Lifecycle
	static void initialize();
	static bool is_initialized();
	static void initialize_core();
	static void initialize_joypads();
	static void finalize();
	static void finalize_core();

	static void set_cmdline(
		const char* p_execpath, const List<String>& p_args, const List<String>& p_user_args);
	static void delete_main_loop();

	static bool prefer_meta_over_ctrl();

	// Rendering Driver & Settings
	static void set_current_rendering_driver_name(
		const String& p_driver_name, RenderingSource p_source)
	{
		_current_rendering_driver_name = p_driver_name;
		_current_rendering_driver_name_source = p_source;
	}

	static void set_current_rendering_method(const String& p_name, RenderingSource p_source)
	{
		_current_rendering_method = p_name;
		_current_rendering_method_source = p_source;
	}

	static void set_gles_over_gl(bool p_enabled) { _is_gles_over_gl = p_enabled; }

	static String get_current_rendering_driver_name() { return _current_rendering_driver_name; }

	static String get_current_rendering_method() { return _current_rendering_method; }

	static RenderingSource get_current_rendering_driver_name_source()
	{
		return _current_rendering_driver_name_source;
	}

	static RenderingSource get_current_rendering_method_source()
	{
		return _current_rendering_method_source;
	}

	static bool get_gles_over_gl() { return _is_gles_over_gl; }

	static Vector<String> get_video_adapter_driver_info();
	static bool get_user_prefers_integrated_gpu();

	// Output & Logging
	static void print(const char* p_format, ...);
	static void print_rich(const char* p_format, ...);
	static void printerr(const char* p_format, ...);

	static String get_stdin_string(int64_t p_buffer_size = 1024);
	static Vector<uint8_t> get_stdin_buffer(int64_t p_buffer_size = 1024);

	static StdHandleType get_stdin_type();
	static StdHandleType get_stdout_type();
	static StdHandleType get_stderr_type();

	static Error get_entropy(uint8_t* r_buffer, int p_bytes);
	static String get_system_ca_certificates();

	static Vector<String> get_connected_midi_inputs();
	static void open_midi_inputs();
	static void close_midi_inputs();

	static Rect2 calculate_boot_screen_rect(
		const Size2& p_window_size, const Size2& p_imgrect_size);
	static void alert(const String& p_alert, const String& p_title = "ALERT!");

	// Dynamic Libraries / GDExtension
	static Error open_dynamic_library(
		const String& p_path, void*& p_library_handle, GDExtensionData* p_data = nullptr);
	static Error close_dynamic_library(void* p_library_handle);
	static Error get_dynamic_library_symbol_handle(void* p_library_handle, const String& p_name,
		void*& p_symbol_handle, bool p_optional = false);

	// CPU / Power Management
	static void set_low_processor_usage_mode(bool p_enabled);
	static bool is_in_low_processor_usage_mode();
	static void set_low_processor_usage_mode_sleep_usec(int p_usec);
	static int get_low_processor_usage_mode_sleep_usec();

	static void set_delta_smoothing(bool p_enabled);
	static bool is_delta_smoothing_enabled();

	// System Fonts
	static Vector<String> get_system_fonts();
	static String get_system_font_path(
		const String& p_font_name, int p_weight = 400, int p_stretch = 100, bool p_italic = false);
	static Vector<String> get_system_font_path_for_text(const String& p_font_name,
		const String& p_text, const String& p_locale = String(), const String& p_script = String(),
		int p_weight = 400, int p_stretch = 100, bool p_italic = false);

	// Process & Execution
	static String get_executable_path();
	static Error execute(const String& p_path, const List<String>& p_arguments,
		String* r_pipe = nullptr, int* r_exitcode = nullptr, bool p_read_stderr = false,
		Mutex* p_pipe_mutex = nullptr, bool p_open_console = false);
	static Error create_process(const String& p_path, const List<String>& p_arguments,
		ProcessID* r_child_id = nullptr, bool p_open_console = false);

	static Error create_instance(const List<String>& p_arguments, ProcessID* r_child_id = nullptr)
	{
		return create_process(get_executable_path(), p_arguments, r_child_id);
	}

	static Error open_with_program(const String& p_program_path, const List<String>& p_paths)
	{
		return create_process(p_program_path, p_paths);
	}

	static Error kill(const ProcessID& p_pid);
	static int get_process_id();
	static bool is_process_running(const ProcessID& p_pid);
	static int get_process_exit_code(const ProcessID& p_pid);

	static void vibrate_handheld(int p_duration_ms = 500, float p_amplitude = -1.0);

	static Error shell_open(const String& p_uri);
	static Error shell_show_in_file_manager(String p_path, bool p_open_folder = true);
	static Error set_cwd(const String& p_cwd);
	static String get_cwd();

	// Environment
	static bool has_environment(const String& p_var);
	static String get_environment(const String& p_var);
	static void set_environment(const String& p_var, const String& p_value);
	static void unset_environment(const String& p_var);
	static void load_shell_environment();

	// Platform Metadata
	static String get_name();
	static String get_identifier();
	static String get_distribution_name();
	static String get_version();

	static String get_version_alias() { return get_version(); }

	static List<String> get_cmdline_args() { return List<String>(_cmdline); }

	static List<String> get_cmdline_user_args() { return List<String>(_user_args); }

	static List<String> get_cmdline_platform_args();

	static String get_model_name();

	static bool is_layered_allowed() { return _allow_layered; }

	static bool is_hidpi_allowed() { return _allow_hidpi; }

	static void ensure_user_data_dir();
	static void yield();

	// Time & Timing
	static DateTime get_datetime(bool p_utc = false);
	static TimeZoneInfo get_time_zone_info();
	static double get_unix_time();

	static void delay_usec(uint32_t p_usec);
	static void add_frame_delay(bool p_can_draw, bool p_wake_for_events);
	static uint64_t get_frame_delay(bool p_can_draw);

	static uint64_t get_ticks_usec();
	static uint64_t get_ticks_msec();

	static bool is_userfs_persistent() { return true; }

	// Diagnostics & Capabilities
	static bool is_stdout_verbose();
	static bool is_stdout_debug_enabled();
	static bool is_stdout_enabled();
	static bool is_stderr_enabled();
	static void set_stdout_enabled(bool p_enabled);
	static void set_stderr_enabled(bool p_enabled);

	static void set_crash_handler_silent() { _silent_crash_handler = true; }

	static bool is_crash_handler_silent() { return _silent_crash_handler; }

	static String multibyte_to_string(const String& p_encoding, const Vector<uint8_t>& p_array);
	static Vector<uint8_t> string_to_multibyte(const String& p_encoding, const String& p_string);

	static void disable_crash_handler();
	static bool is_disable_crash_handler();
	static void initialize_debugging();

	static uint64_t get_static_memory_usage();
	static uint64_t get_static_memory_peak_usage();

	static bool is_separate_thread_rendering_enabled() { return _separate_thread_render; }

	// Localization & Paths
	static String get_locale();

	static Vector<String> get_preferred_locales() { return Vector<String>{get_locale()}; }

	static String get_locale_language();

	static uint64_t get_embedded_pck_offset();
	static String get_safe_dir_name(const String& p_dir_name, bool p_allow_paths = false);
	static String get_godot_dir_name();

	static String get_data_path();
	static String get_config_path();
	static String get_cache_path();
	static String get_temp_path();
	static String get_bundle_resource_dir();
	static String get_bundle_icon_path();
	static String get_bundle_icon_name();

	static String get_user_data_dir(const String& p_user_dir);
	static String get_user_data_dir();
	static String get_resource_dir();

	static String get_system_dir(SystemDir p_dir, bool p_shared_storage = true);
	static String expand_path(const String& p_path);

	static Error move_to_trash(const String& p_path);

	static void create_lock_file();
	static void remove_lock_file();

	static int get_exit_code();
	static void set_exit_code(int p_code);
	static void request_quit();
	static bool is_quit_requested();
	static void clear_quit_request();

	static int get_processor_count();
	static String get_processor_name();

	static int get_default_thread_pool_size() { return get_processor_count(); }

	static String get_unique_id();
	static bool has_feature(const String& p_feature);
	static bool is_sandboxed();

	static void set_has_server_feature_callback(HasServerFeatureCallback p_callback);

	static void set_restart_on_exit(bool p_restart, const List<String>& p_restart_arguments);
	static bool is_restart_on_exit_set();
	static List<String> get_restart_on_exit_arguments();

	static bool request_permission(const String& p_name);
	static bool request_permissions();
	static Vector<String> get_granted_permissions();
	static void revoke_granted_permissions();

	// Benchmark
	static void set_use_benchmark(bool p_use_benchmark);
	static bool is_use_benchmark_set();
	static void set_benchmark_file(const String& p_benchmark_file);
	static String get_benchmark_file();
	static void benchmark_begin_measure(const String& p_context, const String& p_what);
	static void benchmark_end_measure(const String& p_context, const String& p_what);
	static void benchmark_dump();

	static Error setup_remote_filesystem(
		const String& p_server_host, int p_port, const String& p_password, String& r_project_path);

	static void add_logger(Logger* p_logger);

	static PreferredTextureFormat get_preferred_texture_format();
	static void load_platform_gdextensions();

	static String get_platform_string(PlatformString p_platform_string)
	{
		switch (p_platform_string) {
		case PlatformString::PLATFORM_STRING_FILE_MANAGER_OPEN:
			return ETR("Open in File Manager");
		case PlatformString::PLATFORM_STRING_FILE_MANAGER_SHOW:
			return ETR("Show in File Manager");
		default:
			return ETR("You shouldn't be here (os.h)");
		}
	}

#ifdef TOOLS_ENABLED
	static bool _test_create_rendering_device_and_gl(const String& p_display_driver);
	static bool _test_create_rendering_device(const String& p_display_driver);
#endif
};

// ---------------------------------------------------------------------------
// Input Enums, Keycodes & BitField
// ---------------------------------------------------------------------------

enum class InputEventType
{
	INVALID = -1,
	KEY,
	MOUSE_BUTTON,
	MOUSE_MOTION,
	JOY_MOTION,
	JOY_BUTTON,
	SCREEN_TOUCH,
	SCREEN_DRAG,
	MAGNIFY_GESTURE,
	PAN_GESTURE,
	MIDI,
	SHORTCUT,
	ACTION,
	MAX,
};

enum class HatDir
{
	UP = 0,
	RIGHT = 1,
	DOWN = 2,
	LEFT = 3,
	MAX = 4,
};

enum class HatMask
{
	CENTER = 0,
	UP = 1,
	RIGHT = 2,
	DOWN = 4,
	LEFT = 8,
};

enum class JoyAxis
{
	INVALID = -1,
	LEFT_X = 0,
	LEFT_Y = 1,
	RIGHT_X = 2,
	RIGHT_Y = 3,
	TRIGGER_LEFT = 4,
	TRIGGER_RIGHT = 5,
	SDL_MAX = 6,
	MAX = 10, // OpenVR supports up to 5 Joysticks making a total of 10 axes.
};

enum class JoyButton
{
	INVALID = -1,
	A = 0,
	B = 1,
	X = 2,
	Y = 3,
	BACK = 4,
	GUIDE = 5,
	START = 6,
	LEFT_STICK = 7,
	RIGHT_STICK = 8,
	LEFT_SHOULDER = 9,
	RIGHT_SHOULDER = 10,
	DPAD_UP = 11,
	DPAD_DOWN = 12,
	DPAD_LEFT = 13,
	DPAD_RIGHT = 14,
	MISC1 = 15,
	PADDLE1 = 16,
	PADDLE2 = 17,
	PADDLE3 = 18,
	PADDLE4 = 19,
	TOUCHPAD = 20,
	MISC2 = 21,
	MISC3 = 22,
	MISC4 = 23,
	MISC5 = 24,
	MISC6 = 25,
	SDL_MAX = 26,
	MAX = 128, // Android supports up to 36 buttons. DirectInput supports up to 128 buttons.
};

enum class MIDIMessage
{
	NONE = 0,
	NOTE_OFF = 0x8,
	NOTE_ON = 0x9,
	AFTERTOUCH = 0xA,
	CONTROL_CHANGE = 0xB,
	PROGRAM_CHANGE = 0xC,
	CHANNEL_PRESSURE = 0xD,
	PITCH_BEND = 0xE,
	SYSTEM_EXCLUSIVE = 0xF0,
	QUARTER_FRAME = 0xF1,
	SONG_POSITION_POINTER = 0xF2,
	SONG_SELECT = 0xF3,
	TUNE_REQUEST = 0xF6,
	TIMING_CLOCK = 0xF8,
	START = 0xFA,
	CONTINUE = 0xFB,
	STOP = 0xFC,
	ACTIVE_SENSING = 0xFE,
	SYSTEM_RESET = 0xFF,
};

enum class MouseButton
{
	NONE = 0,
	LEFT = 1,
	RIGHT = 2,
	MIDDLE = 3,
	WHEEL_UP = 4,
	WHEEL_DOWN = 5,
	WHEEL_LEFT = 6,
	WHEEL_RIGHT = 7,
	MB_XBUTTON1 = 8, // "XBUTTON1" is a reserved word on Windows.
	MB_XBUTTON2 = 9, // "XBUTTON2" is a reserved word on Windows.
};

enum class MouseButtonMask
{
	NONE = 0,
	LEFT = (1 << (int(MouseButton::LEFT) - 1)),
	RIGHT = (1 << (int(MouseButton::RIGHT) - 1)),
	MIDDLE = (1 << (int(MouseButton::MIDDLE) - 1)),
	MB_XBUTTON1 = (1 << (int(MouseButton::MB_XBUTTON1) - 1)),
	MB_XBUTTON2 = (1 << (int(MouseButton::MB_XBUTTON2) - 1)),
};

inline MouseButtonMask mouse_button_to_mask(MouseButton p_button)
{
	ERR_FAIL_COND_V(p_button == MouseButton::NONE, MouseButtonMask::NONE);

	return MouseButtonMask(1 << ((int)p_button - 1));
}

constexpr MouseButtonMask operator|(MouseButtonMask p_a, MouseButtonMask p_b)
{
	return static_cast<MouseButtonMask>(static_cast<int>(p_a) | static_cast<int>(p_b));
}

constexpr MouseButtonMask& operator|=(MouseButtonMask& p_a, MouseButtonMask p_b)
{
	return p_a = p_a | p_b;
}

// Keep the values in this enum in sync with `_keycodes` in `keyboard.cpp`,
// and the bindings in `core_constants.cpp`.
enum class Key
{
	NONE = 0,
	// Special key: The strategy here is similar to the one used by toolkits,
	// which consists in leaving the 21 bits unicode range for printable
	// characters, and use the upper 11 bits for special keys and modifiers.
	// This way everything (char/keycode) can fit nicely in one 32-bit
	// integer (the enum's underlying type is `int` by default).
	SPECIAL = (1 << 22),
	/* CURSOR/FUNCTION/BROWSER/MULTIMEDIA/MISC KEYS */
	ESCAPE = SPECIAL | 0x01,
	TAB = SPECIAL | 0x02,
	BACKTAB = SPECIAL | 0x03,
	BACKSPACE = SPECIAL | 0x04,
	ENTER = SPECIAL | 0x05,
	KP_ENTER = SPECIAL | 0x06,
	INSERT = SPECIAL | 0x07,
	KEY_DELETE = SPECIAL | 0x08, // "DELETE" is a reserved word on Windows.
	PAUSE = SPECIAL | 0x09,
	PRINT = SPECIAL | 0x0A,
	SYSREQ = SPECIAL | 0x0B,
	CLEAR = SPECIAL | 0x0C,
	HOME = SPECIAL | 0x0D,
	END = SPECIAL | 0x0E,
	LEFT = SPECIAL | 0x0F,
	UP = SPECIAL | 0x10,
	RIGHT = SPECIAL | 0x11,
	DOWN = SPECIAL | 0x12,
	PAGEUP = SPECIAL | 0x13,
	PAGEDOWN = SPECIAL | 0x14,
	SHIFT = SPECIAL | 0x15,
	CTRL = SPECIAL | 0x16,
	META = SPECIAL | 0x17,
#if defined(MACOS_ENABLED)
	CMD_OR_CTRL = META,
#else
	CMD_OR_CTRL = CTRL,
#endif
	ALT = SPECIAL | 0x18,
	CAPSLOCK = SPECIAL | 0x19,
	NUMLOCK = SPECIAL | 0x1A,
	SCROLLLOCK = SPECIAL | 0x1B,
	F1 = SPECIAL | 0x1C,
	F2 = SPECIAL | 0x1D,
	F3 = SPECIAL | 0x1E,
	F4 = SPECIAL | 0x1F,
	F5 = SPECIAL | 0x20,
	F6 = SPECIAL | 0x21,
	F7 = SPECIAL | 0x22,
	F8 = SPECIAL | 0x23,
	F9 = SPECIAL | 0x24,
	F10 = SPECIAL | 0x25,
	F11 = SPECIAL | 0x26,
	F12 = SPECIAL | 0x27,
	F13 = SPECIAL | 0x28,
	F14 = SPECIAL | 0x29,
	F15 = SPECIAL | 0x2A,
	F16 = SPECIAL | 0x2B,
	F17 = SPECIAL | 0x2C,
	F18 = SPECIAL | 0x2D,
	F19 = SPECIAL | 0x2E,
	F20 = SPECIAL | 0x2F,
	F21 = SPECIAL | 0x30,
	F22 = SPECIAL | 0x31,
	F23 = SPECIAL | 0x32,
	F24 = SPECIAL | 0x33,
	F25 = SPECIAL | 0x34,
	F26 = SPECIAL | 0x35,
	F27 = SPECIAL | 0x36,
	F28 = SPECIAL | 0x37,
	F29 = SPECIAL | 0x38,
	F30 = SPECIAL | 0x39,
	F31 = SPECIAL | 0x3A,
	F32 = SPECIAL | 0x3B,
	F33 = SPECIAL | 0x3C,
	F34 = SPECIAL | 0x3D,
	F35 = SPECIAL | 0x3E,
	KP_MULTIPLY = SPECIAL | 0x81,
	KP_DIVIDE = SPECIAL | 0x82,
	KP_SUBTRACT = SPECIAL | 0x83,
	KP_PERIOD = SPECIAL | 0x84,
	KP_ADD = SPECIAL | 0x85,
	KP_0 = SPECIAL | 0x86,
	KP_1 = SPECIAL | 0x87,
	KP_2 = SPECIAL | 0x88,
	KP_3 = SPECIAL | 0x89,
	KP_4 = SPECIAL | 0x8A,
	KP_5 = SPECIAL | 0x8B,
	KP_6 = SPECIAL | 0x8C,
	KP_7 = SPECIAL | 0x8D,
	KP_8 = SPECIAL | 0x8E,
	KP_9 = SPECIAL | 0x8F,
	MENU = SPECIAL | 0x42,
	HYPER = SPECIAL | 0x43,
	HELP = SPECIAL | 0x45,
	BACK = SPECIAL | 0x48,
	FORWARD = SPECIAL | 0x49,
	STOP = SPECIAL | 0x4A,
	REFRESH = SPECIAL | 0x4B,
	VOLUMEDOWN = SPECIAL | 0x4C,
	VOLUMEMUTE = SPECIAL | 0x4D,
	VOLUMEUP = SPECIAL | 0x4E,
	MEDIAPLAY = SPECIAL | 0x54,
	MEDIASTOP = SPECIAL | 0x55,
	MEDIAPREVIOUS = SPECIAL | 0x56,
	MEDIANEXT = SPECIAL | 0x57,
	MEDIARECORD = SPECIAL | 0x58,
	HOMEPAGE = SPECIAL | 0x59,
	FAVORITES = SPECIAL | 0x5A,
	SEARCH = SPECIAL | 0x5B,
	STANDBY = SPECIAL | 0x5C,
	OPENURL = SPECIAL | 0x5D,
	LAUNCHMAIL = SPECIAL | 0x5E,
	LAUNCHMEDIA = SPECIAL | 0x5F,
	LAUNCH0 = SPECIAL | 0x60,
	LAUNCH1 = SPECIAL | 0x61,
	LAUNCH2 = SPECIAL | 0x62,
	LAUNCH3 = SPECIAL | 0x63,
	LAUNCH4 = SPECIAL | 0x64,
	LAUNCH5 = SPECIAL | 0x65,
	LAUNCH6 = SPECIAL | 0x66,
	LAUNCH7 = SPECIAL | 0x67,
	LAUNCH8 = SPECIAL | 0x68,
	LAUNCH9 = SPECIAL | 0x69,
	LAUNCHA = SPECIAL | 0x6A,
	LAUNCHB = SPECIAL | 0x6B,
	LAUNCHC = SPECIAL | 0x6C,
	LAUNCHD = SPECIAL | 0x6D,
	LAUNCHE = SPECIAL | 0x6E,
	LAUNCHF = SPECIAL | 0x6F,

	GLOBE = SPECIAL | 0x70,
	KEYBOARD = SPECIAL | 0x71,
	JIS_EISU = SPECIAL | 0x72,
	JIS_KANA = SPECIAL | 0x73,

	UNKNOWN = SPECIAL | 0x7FFFFF,

	/* PRINTABLE LATIN 1 CODES */

	SPACE = 0x0020,
	EXCLAM = 0x0021,
	QUOTEDBL = 0x0022,
	NUMBERSIGN = 0x0023,
	DOLLAR = 0x0024,
	PERCENT = 0x0025,
	AMPERSAND = 0x0026,
	APOSTROPHE = 0x0027,
	PARENLEFT = 0x0028,
	PARENRIGHT = 0x0029,
	ASTERISK = 0x002A,
	PLUS = 0x002B,
	COMMA = 0x002C,
	MINUS = 0x002D,
	PERIOD = 0x002E,
	SLASH = 0x002F,
	KEY_0 = 0x0030,
	KEY_1 = 0x0031,
	KEY_2 = 0x0032,
	KEY_3 = 0x0033,
	KEY_4 = 0x0034,
	KEY_5 = 0x0035,
	KEY_6 = 0x0036,
	KEY_7 = 0x0037,
	KEY_8 = 0x0038,
	KEY_9 = 0x0039,
	COLON = 0x003A,
	SEMICOLON = 0x003B,
	LESS = 0x003C,
	EQUAL = 0x003D,
	GREATER = 0x003E,
	QUESTION = 0x003F,
	AT = 0x0040,
	A = 0x0041,
	B = 0x0042,
	C = 0x0043,
	D = 0x0044,
	E = 0x0045,
	F = 0x0046,
	G = 0x0047,
	H = 0x0048,
	I = 0x0049,
	J = 0x004A,
	K = 0x004B,
	L = 0x004C,
	M = 0x004D,
	N = 0x004E,
	O = 0x004F,
	P = 0x0050,
	Q = 0x0051,
	R = 0x0052,
	S = 0x0053,
	T = 0x0054,
	U = 0x0055,
	V = 0x0056,
	W = 0x0057,
	X = 0x0058,
	Y = 0x0059,
	Z = 0x005A,
	BRACKETLEFT = 0x005B,
	BACKSLASH = 0x005C,
	BRACKETRIGHT = 0x005D,
	ASCIICIRCUM = 0x005E,
	UNDERSCORE = 0x005F,
	QUOTELEFT = 0x0060,
	BRACELEFT = 0x007B,
	BAR = 0x007C,
	BRACERIGHT = 0x007D,
	ASCIITILDE = 0x007E,
	YEN = 0x00A5,
	SECTION = 0x00A7,
};

enum class KeyModifierMask
{
	CODE_MASK = ((1 << 23) - 1),  ///< Apply this mask to any keycode to remove modifiers.
	MODIFIER_MASK = (0x7F << 24), ///< Apply this mask to isolate modifiers.
	// RESERVED = (1 << 23),
	CMD_OR_CTRL = (1 << 24),
	SHIFT = (1 << 25),
	ALT = (1 << 26),
	META = (1 << 27),
	CTRL = (1 << 28),
	KPAD = (1 << 29),
	GROUP_SWITCH = (1 << 30)
};

enum class KeyLocation
{
	UNSPECIFIED,
	LEFT,
	RIGHT
};

// To avoid having unnecessary operators, only define the ones that are needed.

constexpr Key operator-(uint32_t p_left, Key p_right) { return (Key)(p_left - (uint32_t)p_right); }

constexpr Key& operator-=(Key& p_left, int p_right)
{
	p_left = static_cast<Key>(static_cast<int>(p_left) - static_cast<int>(p_right));
	return p_left;
}

constexpr Key operator+(Key p_left, int p_right) { return (Key)((int)p_left + (int)p_right); }

constexpr Key operator+(Key p_left, Key p_right) { return (Key)((int)p_left + (int)p_right); }

constexpr Key operator-(Key p_left, Key p_right) { return (Key)((int)p_left - (int)p_right); }

constexpr Key operator&(Key p_left, Key p_right) { return (Key)((int)p_left & (int)p_right); }

constexpr Key operator|(Key p_left, Key p_right) { return (Key)((int)p_left | (int)p_right); }

constexpr Key& operator|=(Key& p_left, Key p_right)
{
	p_left = static_cast<Key>(static_cast<int>(p_left) | static_cast<int>(p_right));
	return p_left;
}

constexpr Key& operator|=(Key& p_left, KeyModifierMask p_right)
{
	p_left = static_cast<Key>(static_cast<int>(p_left) | static_cast<int>(p_right));
	return p_left;
}

constexpr Key& operator&=(Key& p_left, KeyModifierMask p_right)
{
	p_left = static_cast<Key>(static_cast<int>(p_left) & static_cast<int>(p_right));
	return p_left;
}

constexpr Key operator|(Key p_left, KeyModifierMask p_right)
{
	return (Key)((int)p_left | (int)p_right);
}

constexpr Key operator&(Key p_left, KeyModifierMask p_right)
{
	return (Key)((int)p_left & (int)p_right);
}

constexpr Key operator+(KeyModifierMask p_left, Key p_right)
{
	return (Key)((int)p_left + (int)p_right);
}

constexpr Key operator|(KeyModifierMask p_left, Key p_right)
{
	return (Key)((int)p_left | (int)p_right);
}

constexpr KeyModifierMask operator+(KeyModifierMask p_left, KeyModifierMask p_right)
{
	return (KeyModifierMask)((int)p_left + (int)p_right);
}

constexpr KeyModifierMask operator|(KeyModifierMask p_left, KeyModifierMask p_right)
{
	return (KeyModifierMask)((int)p_left | (int)p_right);
}

constexpr Key operator|(Key p_left, uint32_t p_right)
{
	return static_cast<Key>(static_cast<uint32_t>(p_left) | p_right);
}

constexpr Key operator|(uint32_t p_left, Key p_right)
{
	return static_cast<Key>(p_left | static_cast<uint32_t>(p_right));
}

String keycode_get_string(Key p_code);
bool keycode_has_unicode(Key p_keycode);
Key find_keycode(const String& p_codestr);
const char* find_keycode_name(Key p_keycode);
int keycode_get_count();
int keycode_get_value_by_index(int p_index);
const char* keycode_get_name_by_index(int p_index);

char32_t fix_unicode(char32_t p_char);
Key fix_keycode(char32_t p_char, Key p_key);
Key fix_key_label(char32_t p_char, Key p_key);

// TODO: Replace `typename` with enum concept once C++20 concepts/constraints are allowed.

template <typename T> class BitField
{
	static_assert(std::is_enum_v<T>);
	uint64_t value;

public:
	_ALWAYS_INLINE_ constexpr void set_flag(BitField p_flag) { value |= p_flag.value; }

	_ALWAYS_INLINE_ constexpr bool has_flag(BitField p_flag) const { return value & p_flag.value; }

	_ALWAYS_INLINE_ constexpr bool is_empty() const { return value == 0; }

	_ALWAYS_INLINE_ constexpr void clear_flag(BitField p_flag) { value &= ~p_flag.value; }

	_ALWAYS_INLINE_ constexpr void clear() { value = 0; }

	[[nodiscard]] _ALWAYS_INLINE_ constexpr BitField get_combined(BitField p_other) const
	{
		return BitField(value | p_other.value);
	}

	[[nodiscard]] _ALWAYS_INLINE_ constexpr BitField get_shared(BitField p_other) const
	{
		return BitField(value & p_other.value);
	}

	[[nodiscard]] _ALWAYS_INLINE_ constexpr BitField get_different(BitField p_other) const
	{
		return BitField(value ^ p_other.value);
	}

	_ALWAYS_INLINE_ constexpr BitField() = default;

	_ALWAYS_INLINE_ constexpr BitField(T p_value) : value(static_cast<uint64_t>(p_value)) {}

	_ALWAYS_INLINE_ constexpr operator T() const { return static_cast<T>(value); }

	// TODO: Unify as single constructor once C++20 `explicit` conditionals are allowed.

	template <typename V,
		std::enable_if_t<std::is_arithmetic_v<V> && std::is_convertible_v<T, int>, int> = 0>
	_ALWAYS_INLINE_ constexpr BitField(V p_value) : value(static_cast<uint64_t>(p_value))
	{
	}

	template <typename V,
		std::enable_if_t<std::is_arithmetic_v<V> && !std::is_convertible_v<T, int>, int> = 0>
	_ALWAYS_INLINE_ constexpr explicit BitField(V p_value) : value(static_cast<uint64_t>(p_value))
	{
	}

	template <typename V, std::enable_if_t<std::is_arithmetic_v<V>, int> = 0>
	_ALWAYS_INLINE_ constexpr explicit operator V() const
	{
		return static_cast<V>(value);
	}
};

// Implicitly zero-constructible as a trivially-constructible type.
static_assert(is_zero_constructible_v<BitField<Error>>);

// ---------------------------------------------------------------------------
// InputEvent & Shortcut
// ---------------------------------------------------------------------------

class Shortcut;
struct Transform2D;

/**
 * Value-type input event with composed per-event payload structs.
 */
struct InputEvent
{
	static constexpr int DEVICE_ID_EMULATION = -1;
	static constexpr int DEVICE_ID_INTERNAL = -2;
	static constexpr int DEVICE_ID_KEYBOARD = 16; // IDs 0-15 are reserved for joypads.
	static constexpr int DEVICE_ID_MOUSE = 32;	  // IDs 17-31 are reserved for multiple keyboards.

	struct KeyData
	{
		Key keycode = Key::NONE;
		Key physical_keycode = Key::NONE;
		Key key_label = Key::NONE;
		char32_t unicode = 0;
		KeyLocation location = KeyLocation::UNSPECIFIED;
		bool echo = false;
	};

	struct MouseButtonData
	{
		Vector2 position;
		Vector2 global_position;
		uint32_t button_mask = 0;
		float factor = 1.0f;
		MouseButton button_index = MouseButton::NONE;
		bool double_click = false;
	};

	struct MouseMotionData
	{
		Vector2 position;
		Vector2 global_position;
		uint32_t button_mask = 0;
		Vector2 tilt;
		float pressure = 0.0f;
		Vector2 relative;
		Vector2 screen_relative;
		Vector2 velocity;
		Vector2 screen_velocity;
		bool pen_inverted = false;
	};

	using JoypadButtonData = Pair<JoyButton, float>;
	using JoypadMotionData = Pair<JoyAxis, float>;
	using TouchData = Pair<Pair<int, Vector2>, bool>;

	using ScreenDragData = Pair<Pair<Pair<int, Vector2>, Pair<Vector2, Vector2>>, Pair<Pair<Vector2, Vector2>, Pair<Vector2, Pair<float, bool>>>>;

	using GestureData = Pair<Pair<Vector2, Vector2>, real_t>;

	using MIDIData = Pair<Pair<Pair<int, MIDIMessage>, Pair<int, int>>, Pair<Pair<int, int>, Pair<int, int>>>;





	// Common header fields
	InputEventType type = InputEventType::INVALID;
	int device = 0;
	int64_t window_id = 0;
	BitField<KeyModifierMask> modifiers = KeyModifierMask(0);
	bool pressed = false;
	bool canceled = false;

	// Composed POD union payload + action metadata
	union
	{
		KeyData key;
		MouseButtonData mouse_button;
		MouseMotionData mouse_motion = {};
		JoypadButtonData joy_button;
		JoypadMotionData joy_motion;
		TouchData touch;
		ScreenDragData screen_drag;
		GestureData gesture;
		MIDIData midi;
		const Shortcut* shortcut;
	};

	String action_name;
	float action_strength = 1.0f;
	int action_event_index = -1;

	InputEvent() = default;

	// Factory constructors
	static InputEvent make_key(
		Key p_keycode_with_modifier_masks = Key::NONE, bool p_physical = false);
	static InputEvent make_mouse_button();
	static InputEvent make_mouse_motion();
	static InputEvent make_joypad_button(JoyButton p_btn_index = (JoyButton)0, int p_device = -1);
	static InputEvent make_joypad_motion(
		JoyAxis p_axis = (JoyAxis)0, float p_value = 0.0f, int p_device = -1);
	static InputEvent make_screen_touch();
	static InputEvent make_screen_drag();
	static InputEvent make_magnify_gesture();
	static InputEvent make_pan_gesture();
	static InputEvent make_midi();
	static InputEvent make_action(
		const String& p_action = String(), bool p_pressed = false, float p_strength = 1.0f);
	static InputEvent make_shortcut(const Shortcut* p_shortcut = nullptr);

	// Type & state queries
	bool is_valid() const { return type != InputEventType::INVALID; }

	bool is_null() const { return type == InputEventType::INVALID; }

	InputEventType get_type() const { return type; }

	bool is_mouse() const
	{
		return type == InputEventType::MOUSE_BUTTON || type == InputEventType::MOUSE_MOTION;
	}

	bool is_gesture() const
	{
		return type == InputEventType::MAGNIFY_GESTURE || type == InputEventType::PAN_GESTURE;
	}

	bool is_from_window() const
	{
		return type == InputEventType::KEY || type == InputEventType::MOUSE_BUTTON ||
			   type == InputEventType::MOUSE_MOTION || type == InputEventType::SCREEN_TOUCH ||
			   type == InputEventType::SCREEN_DRAG || type == InputEventType::MAGNIFY_GESTURE ||
			   type == InputEventType::PAN_GESTURE;
	}

	void set_device(int p_device) { device = p_device; }

	int get_device() const { return device; }

	void set_window_id(int64_t p_id) { window_id = p_id; }

	int64_t get_window_id() const { return window_id; }

	void set_pressed(bool p_pressed) { pressed = p_pressed; }

	void set_canceled(bool p_canceled) { canceled = p_canceled; }

	bool is_canceled() const { return canceled; }

	bool is_pressed() const { return pressed && !canceled; }

	bool is_released() const { return !pressed && !canceled; }

	bool is_echo() const { return type == InputEventType::KEY && key.echo; }

	// Shared mouse helpers (MOUSE_BUTTON & MOUSE_MOTION)
	Vector2 get_mouse_position() const;
	void set_mouse_position(const Vector2& p_pos);
	Vector2 get_mouse_global_position() const;
	void set_mouse_global_position(const Vector2& p_global_pos);
	uint32_t get_mouse_button_mask() const;
	void set_mouse_button_mask(uint32_t p_mask);

	// Joypad motion helper (updates `pressed` threshold as well)
	void set_joy_axis(JoyAxis p_axis);
	void set_joy_axis_value(float p_value);

	// Modifier helpers
	uint32_t get_modifiers_mask() const
	{
		return static_cast<uint32_t>(modifiers) & (static_cast<uint32_t>(KeyModifierMask::SHIFT) |
													  static_cast<uint32_t>(KeyModifierMask::ALT) |
													  static_cast<uint32_t>(KeyModifierMask::CTRL) |
													  static_cast<uint32_t>(KeyModifierMask::META));
	}

	void set_command_or_control_autoremap(bool p_enabled);

	bool is_command_or_control_autoremap() const
	{
		return modifiers.has_flag(KeyModifierMask::CMD_OR_CTRL);
	}

	bool is_command_or_control_pressed() const;

	void set_shift_pressed(bool p_pressed);

	bool is_shift_pressed() const { return modifiers.has_flag(KeyModifierMask::SHIFT); }

	void set_alt_pressed(bool p_pressed);

	bool is_alt_pressed() const { return modifiers.has_flag(KeyModifierMask::ALT); }

	void set_ctrl_pressed(bool p_pressed);

	bool is_ctrl_pressed() const { return modifiers.has_flag(KeyModifierMask::CTRL); }

	void set_meta_pressed(bool p_pressed);

	bool is_meta_pressed() const { return modifiers.has_flag(KeyModifierMask::META); }

	void copy_modifiers_from(const InputEvent& p_event);
	String modifiers_as_text() const;

	// Key helpers (InputEventType::KEY)
	Key get_keycode_with_modifiers() const;
	Key get_physical_keycode_with_modifiers() const;
	Key get_key_label_with_modifiers() const;
	String as_text_physical_keycode() const;
	String as_text_keycode() const;
	String as_text_key_label() const;
	String as_text_location() const;

	// Action queries & matching
	bool is_action(const String& p_action, bool p_exact_match = false) const;
	bool is_action_pressed(
		const String& p_action, bool p_allow_echo = false, bool p_exact_match = false) const;
	bool is_action_released(const String& p_action, bool p_exact_match = false) const;
	bool is_action_just_pressed_or_echo(const String& p_action, bool p_exact_match = false) const;
	float get_action_strength(const String& p_action, bool p_exact_match = false) const;
	float get_action_raw_strength(const String& p_action, bool p_exact_match = false) const;

	bool is_action_type() const;
	bool action_match(const InputEvent& p_event, bool p_exact_match, float p_deadzone,
		bool* r_pressed, float* r_strength, float* r_raw_strength) const;
	bool is_match(const InputEvent& p_event, bool p_exact_match = true) const;

	// Transform, accumulation, and formatting
	InputEvent xformed_by(const Transform2D& p_xform, const Vector2& p_local_ofs = Vector2()) const;
	bool accumulate(const InputEvent& p_event);

	String as_text() const;
	String to_string() const;
};

class Shortcut : public Resource
{
	Vector<InputEvent> events;

public:
	void set_events(const Vector<InputEvent>& p_events);
	const Vector<InputEvent>& get_events() const;

	void set_events_list(const List<InputEvent>* p_events);

	bool matches_event(const InputEvent& p_event) const;
	bool has_valid_event() const;

	String get_as_text() const;

	static Ref<Shortcut> make_from_action(const String& p_action);

	static bool is_event_array_equal(
		const Vector<InputEvent>& p_event_array1, const Vector<InputEvent>& p_event_array2);
};

// ---------------------------------------------------------------------------
// MIDIDriver
// ---------------------------------------------------------------------------

/**
 * Multi-Platform abstraction for accessing to MIDI.
 */
namespace MIDIDriver
{
	inline uint8_t last_received_message = 0x00;
	inline bool _is_bound = false;

	inline void _default_initialize_backend() {}

	inline void _default_finalize_backend() {}

	inline Error _default_open() { return ERR_UNAVAILABLE; }

	inline void _default_close() {}

	inline void (*_initialize_backend)() = &_default_initialize_backend;
	inline void (*_finalize_backend)() = &_default_finalize_backend;
	// Categories of message for parser logic.
	enum class MessageCategory
	{
		Data,
		Voice,
		SysExBegin,
		SystemCommon, // excluding System Exclusive Begin/End
		SysExEnd,
		RealTime,
	};

	void send_event(int p_device_index, uint8_t p_status, const uint8_t* p_data = nullptr,
		size_t p_data_len = 0);

	class Parser
	{
	public:
		void* backend_ptr = nullptr;
		uintptr_t backend_ep = 0;

		Parser() = default;

		Parser(int p_device_index, void* p_ptr = nullptr, uintptr_t p_ep = 0)
			: backend_ptr{p_ptr}, backend_ep{p_ep}, device_index{p_device_index}
		{
		}

		~Parser() = default;

		// Push a byte of MIDI stream. Any completed messages will be
		// forwarded to MIDIDriver::send_event.
		void parse_fragment(uint8_t p_fragment);

		static MessageCategory category(uint8_t p_midi_fragment);

		// If the byte is a Voice Message status byte return the contained
		// channel number, otherwise zero.
		static uint8_t channel(uint8_t p_status_byte);

		// If the byte is a status byte for a message with a fixed number of
		// additional data bytes, return the number expected, otherwise zero.
		static size_t expected_data(uint8_t p_status_byte);
		static size_t expected_data(MIDIMessage p_msg_type);

		// If the fragment is a status byte return the message type
		// represented, otherwise MIDIMessage::NONE.
		static MIDIMessage status_to_msg_enum(uint8_t p_status_byte);

	private:
		int device_index = 0;

		static constexpr size_t DATA_BUFFER_SIZE = 2;

		uint8_t status_byte = 0;
		uint8_t data_buffer[DATA_BUFFER_SIZE] = {0};
		size_t received_data_len = 0;
		bool skipping_sys_ex = false;
	};

	// Shared plain C backend state for ALSA, CoreMIDI, WinMM, and WebMIDI input drivers.
	struct Data
	{
		PackedStringArray connected_input_names;
		Thread thread;
		Mutex mutex;
		SafeFlag exit_thread;
		Vector<Parser> alsa_inputs;
		Vector<Parser*> coremidi_sources;
		Vector<void*> winmidi_inputs;
		uint32_t coremidi_client = 0;
		uint32_t coremidi_port_in = 0;
		bool coremidi_closed = false;
	};

	inline Data* data = nullptr;

	void initialize();
	void finalize();

	_FORCE_INLINE_ bool is_initialized() { return data != nullptr; }

	_FORCE_INLINE_ bool is_bound() { return _is_bound; }

	inline Error (*open)() = &_default_open;
	inline void (*close)() = &_default_close;

	inline void bind(
		void (*p_init)(), void (*p_fin)(), Error (*p_open)(), void (*p_close)())
	{
		_initialize_backend = p_init ? p_init : &_default_initialize_backend;
		_finalize_backend = p_fin ? p_fin : &_default_finalize_backend;
		open = p_open ? p_open : &_default_open;
		close = p_close ? p_close : &_default_close;
		_is_bound = true;
	}

	void reset_backend();

	void add_connected_input(const String& p_name);
	void clear_connected_inputs();
	PackedStringArray get_connected_inputs();
} // namespace MIDIDriver

// ---------------------------------------------------------------------------
// MainLoop
// ---------------------------------------------------------------------------

#define _THREAD_SAFE_CLASS_ mutable Mutex _thread_safe_;
#define _THREAD_SAFE_METHOD_ MutexLock _thread_safe_method_(_thread_safe_);
#define _THREAD_SAFE_LOCK_ _thread_safe_.lock();
#define _THREAD_SAFE_UNLOCK_ _thread_safe_.unlock();

bool is_current_thread_safe_for_nodes();
void set_current_thread_safe_for_nodes(bool p_safe);

namespace MainLoop
{
	inline bool _active = false;

	inline void _default_initialize() {}

	inline void _default_iteration_prepare() {}

	inline bool _default_physics_process(double p_time)
	{
		(void)p_time;
		return false;
	}

	inline void _default_iteration_end() {}

	inline bool _default_process(double p_time)
	{
		(void)p_time;
		return false;
	}

	inline void _default_finalize() {}

	inline void _default_notification(int p_notification) { (void)p_notification; }

	inline void _default_quit(int p_exit_code) { (void)p_exit_code; }

	inline void _default_destroy() {}

	enum
	{
		// make sure these are replicated in Node
		NOTIFICATION_OS_MEMORY_WARNING = 2009,
		NOTIFICATION_TRANSLATION_CHANGED = 2010,
		NOTIFICATION_WM_ABOUT = 2011,
		NOTIFICATION_CRASH = 2012,
		NOTIFICATION_OS_IME_UPDATE = 2013,
		NOTIFICATION_APPLICATION_RESUMED = 2014,
		NOTIFICATION_APPLICATION_PAUSED = 2015,
		NOTIFICATION_APPLICATION_FOCUS_IN = 2016,
		NOTIFICATION_APPLICATION_FOCUS_OUT = 2017,
		NOTIFICATION_TEXT_SERVER_CHANGED = 2018,
		NOTIFICATION_APPLICATION_PIP_MODE_ENTERED = 2019,
		NOTIFICATION_APPLICATION_PIP_MODE_EXITED = 2020,
	};

	inline void (*initialize)() = &_default_initialize;
	inline void (*iteration_prepare)() = &_default_iteration_prepare;
	inline bool (*physics_process)(double p_time) = &_default_physics_process;
	inline void (*iteration_end)() = &_default_iteration_end;
	inline bool (*process)(double p_time) = &_default_process;
	inline void (*finalize)() = &_default_finalize;
	inline void (*notification)(int p_notification) = &_default_notification;
	inline void (*quit)(int p_exit_code) = &_default_quit;
	inline void (*destroy)() = &_default_destroy;

	template <typename Impl> inline void bind()
	{
		initialize = &Impl::initialize_tree;
		iteration_prepare = &Impl::iteration_prepare;
		physics_process = &Impl::physics_process;
		iteration_end = &Impl::iteration_end;
		process = &Impl::process;
		finalize = &Impl::finalize_tree;
		notification = &Impl::notification;
		quit = &Impl::quit;
		destroy = &Impl::finalize;
		_active = true;
	}

	void reset_backend();
	void clear();

	_FORCE_INLINE_ bool is_active() { return _active; }
} // namespace MainLoop

// ---------------------------------------------------------------------------
// Input, JoypadSDL & InputMap
// ---------------------------------------------------------------------------

class GamepadMotion;

namespace InputClassEnums
{
// Keep synced with DisplayServerEnums::MouseMode enum.
enum MouseMode : int
{
	MOUSE_MODE_VISIBLE,
	MOUSE_MODE_HIDDEN,
	MOUSE_MODE_CAPTURED,
	MOUSE_MODE_CONFINED,
	MOUSE_MODE_CONFINED_HIDDEN,
	MOUSE_MODE_MAX,
};

// Keep synced with DisplayServerEnums and Control enums.
#undef CursorShape

enum CursorShape : int
{
	CURSOR_ARROW,
	CURSOR_IBEAM,
	CURSOR_POINTING_HAND,
	CURSOR_CROSS,
	CURSOR_WAIT,
	CURSOR_BUSY,
	CURSOR_DRAG,
	CURSOR_CAN_DROP,
	CURSOR_FORBIDDEN,
	CURSOR_VSIZE,
	CURSOR_HSIZE,
	CURSOR_BDIAGSIZE,
	CURSOR_FDIAGSIZE,
	CURSOR_MOVE,
	CURSOR_VSPLIT,
	CURSOR_HSPLIT,
	CURSOR_HELP,
	CURSOR_MAX
};
} // namespace InputClassEnums

class JoypadSDL;

class Input final
{
	static inline Mutex _thread_safe_;

	static constexpr uint64_t MAX_EVENT = 32;

public:
	// TODO: When we migrate to C++20, replace these with "using enum" and skip prefixing MouseMode
	// and CursorShape in other files.
	using MouseMode = InputClassEnums::MouseMode;
	using CursorShape = InputClassEnums::CursorShape;
	static Vector<uint32_t> get_joy_touchpad_fingers(int p_device, int p_touchpad);

	static constexpr int32_t JOYPADS_MAX = 16;

	typedef void (*EventDispatchFunc)(const InputEvent& p_event);

	/* Per-device input event press, strength, and type arrays for a mapped action. */
	struct ActionDeviceState
	{
		FixedArray<bool, MAX_EVENT> pressed = {};
		FixedArray<float, MAX_EVENT> strength = {};
		FixedArray<float, MAX_EVENT> raw_strength = {};
		FixedArray<InputEventType, MAX_EVENT> event_type = {};
	};

	/* Global and per-device press/release frame tracking and strength cache for an InputMap action. */
	struct ActionState
	{
		uint64_t pressed_physics_frame = UINT64_MAX;
		uint64_t pressed_process_frame = UINT64_MAX;
		uint64_t released_physics_frame = UINT64_MAX;
		uint64_t released_process_frame = UINT64_MAX;
		bool exact = true;
		bool api_pressed = false;
		float api_strength = 0.0f;
		HashMap<int, ActionDeviceState> device_states;
		bool cache_pressed = false;
		float cache_strength = 0.0f;
		float cache_raw_strength = 0.0f;
	};
	static inline ActionState make_action_state()
	{
		return ActionState{};
	}

	/* Active joypad rumble magnitude, duration, and start timestamp. */
	struct VibrationInfo
	{
		float weak_magnitude = 0.0f;
		float strong_magnitude = 0.0f;
		float duration = 0.0f;
		uint64_t timestamp = 0;
	};

	/* Joypad motion sensor enablement, calibration state, sample rate, and fusion processor. */
	struct MotionInfo
	{
		bool sensors_enabled = false;
		bool calibrating = false;
		bool calibrated = false;
		float sensor_data_rate = 0.0f;
		uint64_t last_timestamp = 0;
		GamepadMotion* gamepad_motion = nullptr;
	};

	using TouchpadFingerInfo = Pair<Vector2, float>;
	using TouchpadInfo = Pair<int, HashMap<uint16_t, TouchpadFingerInfo>>;

	/* Pointer or touch motion velocity accumulator and reference time window. */
	struct VelocityTrack
	{
		uint64_t last_tick = 0;
		Vector2 velocity;
		Vector2 screen_velocity;
		Vector2 accum;
		Vector2 screen_accum;
		float accum_t = 0.0f;
		float min_ref_frame = 0.1f;
		float max_ref_frame = 3.0f;
	};
	static VelocityTrack make_velocity_track();
	static void velocity_track_update(VelocityTrack& r_track, const Vector2& p_delta_p, const Vector2& p_screen_delta_p);
	static void velocity_track_reset(VelocityTrack& r_track);

	/* Connected joypad device state, button/axis history, mapping index, and driver features handle. */
	struct Joypad
	{
		String name;
		String uid;
		bool connected = false;
		bool is_known = false;
		FixedArray<bool, (size_t)JoyButton::MAX> last_buttons = {};
		FixedArray<float, (size_t)JoyAxis::MAX> last_axis = {};
		HatMask last_hat = HatMask::CENTER;
		int mapping = -1;
		int hat_current = 0;
		bool has_light = false;
		bool has_vibration = false;
		void* features = nullptr;
	};
	static inline Joypad make_joypad()
	{
		return Joypad{};
	}

	enum JoyType
	{
		TYPE_BUTTON,
		TYPE_AXIS,
		TYPE_HAT,
		TYPE_MAX,
	};

	enum JoyAxisRange
	{
		NEGATIVE_HALF_AXIS = -1,
		FULL_AXIS = 0,
		POSITIVE_HALF_AXIS = 1
	};

	/* Remapped joypad button or axis output event produced from a controller mapping. */
	struct JoyEvent
	{
		int type = TYPE_MAX;
		int index = -1;
		float value = 0.0f;
	};

	/* Single SDL-style controller input-to-output button/axis/hat binding rule. */
	struct JoyBinding
	{
		JoyType input_type = TYPE_MAX;
		int input_index = 0;
		JoyAxisRange input_range = FULL_AXIS;
		bool invert_axis = false;
		HatMask input_hat_mask = HatMask::CENTER;
		JoyType output_type = TYPE_MAX;
		int output_index = 0;
		JoyAxisRange output_range = FULL_AXIS;
	};

	/* Parsed controller GUID/name mapping entry and its list of input bindings. */
	struct JoyDeviceMapping
	{
		String uid;
		String name;
		Vector<JoyBinding> bindings;
	};

	struct Data
	{
		uint32_t mouse_button_mask = 0;

		RBSet<Key> key_label_pressed;
		RBSet<Key> physical_keys_pressed;
		RBSet<Key> keys_pressed;
		RBSet<JoyButton> joy_buttons_pressed;
		RBMap<JoyAxis, float> _joy_axis;

		bool gravity_enabled = false;
		Vector3 gravity;
		bool accelerometer_enabled = false;
		Vector3 accelerometer;
		bool magnetometer_enabled = false;
		Vector3 magnetometer;
		bool gyroscope_enabled = false;
		Vector3 gyroscope;
		Vector2 mouse_pos;
		int64_t mouse_window = 0;
		bool legacy_just_pressed_behavior = false;
		bool disable_input = false;
		bool ignore_joypad_on_unfocused_application = false;
		bool application_focused = true;
		bool embedder_focused = false;

		HashMap<String, ActionState> action_states;

		bool emulate_touch_from_mouse = false;
		bool emulate_mouse_from_touch = false;
		bool agile_input_event_flushing = false;
		bool use_accumulated_input = true;

		int mouse_from_touch_index = -1;

		HashMap<int, VibrationInfo> joy_vibration;
		HashMap<int, MotionInfo> joy_motion;
		HashMap<int, TouchpadInfo> joy_touch;

		VelocityTrack mouse_velocity_track = make_velocity_track();
		HashMap<int, VelocityTrack> touch_velocity_track;
		HashMap<int, Joypad> joy_names;

		HashSet<uint32_t> ignored_device_ids;

		int fallback_mapping = -1; // Index of the guid in map_db.

		CursorShape default_shape = CursorShape::CURSOR_ARROW;

		Vector<JoyDeviceMapping> map_db;

		List<InputEvent> buffered_events;

		EventDispatchFunc event_dispatch_function = nullptr;
	};

	static inline Data* data = nullptr;

private:
	static void _set_joypad_mapping(Joypad& p_js, int p_map_index);

	static JoyEvent _get_mapped_button_event(const JoyDeviceMapping& p_mapping, JoyButton p_button);
	static JoyEvent _get_mapped_axis_event(
		const JoyDeviceMapping& p_mapping, JoyAxis p_axis, float p_value, JoyAxisRange& r_range);
	static void _get_mapped_hat_events(
		const JoyDeviceMapping& p_mapping, HatDir p_hat, JoyEvent r_events[(size_t)HatDir::MAX]);
	static JoyButton _get_output_button(const String& p_output);
	static JoyAxis _get_output_axis(const String& p_output);
	static void _button_event(int p_device, JoyButton p_index, bool p_pressed);
	static void _axis_event(int p_device, JoyAxis p_axis, float p_value);
	static void _update_action_cache(const String& p_action_name, ActionState& r_action_state);
	static void _update_joypad_features(int p_device);

	static void _parse_input_event_impl(const InputEvent& p_event, bool p_is_emulated);

	friend class DisplayServer;
	friend class SceneTree;
	friend class SceneDebugger;

	static void (*set_mouse_mode_func)(MouseMode);
	static MouseMode (*get_mouse_mode_func)();
	static void (*set_mouse_mode_override_func)(MouseMode);
	static MouseMode (*get_mouse_mode_override_func)();
	static void (*set_mouse_mode_override_enabled_func)(bool);
	static bool (*is_mouse_mode_override_enabled_func)();
	static void (*warp_mouse_func)(const Vector2& p_position);

	static CursorShape (*get_current_cursor_shape_func)();
	static void (*set_custom_mouse_cursor_func)(const Ref<Resource>&, CursorShape, const Vector2&);

	static bool _should_ignore_joypad_events();

#ifndef DISABLE_DEPRECATED
	static void _vibrate_handheld_bind_compat_91143(int p_duration_ms = 500);
	static void _bind_compatibility_methods();
#endif // DISABLE_DEPRECATED

public:
	static void initialize();
	static void finalize();

	_FORCE_INLINE_ static bool is_initialized() { return data != nullptr; }

	static void set_mouse_mode(MouseMode p_mode);
	static MouseMode get_mouse_mode();
	static void set_mouse_mode_override(MouseMode p_mode);
	static MouseMode get_mouse_mode_override();
	static void set_mouse_mode_override_enabled(bool p_override_enabled);
	static bool is_mouse_mode_override_enabled();

	static bool is_anything_pressed();
	static bool is_any_key_pressed();
	static bool is_key_pressed(Key p_keycode);
	static bool is_physical_key_pressed(Key p_keycode);
	static bool is_key_label_pressed(Key p_keycode);
	static bool is_mouse_button_pressed(MouseButton p_button);
	static bool is_joy_button_pressed(int p_device, JoyButton p_button);
	static bool is_action_pressed(const String& p_action, bool p_exact = false);
	static bool is_action_just_pressed(const String& p_action, bool p_exact = false);
	static bool is_action_just_released(const String& p_action, bool p_exact = false);
	static bool is_action_just_pressed_by_event(
		const String& p_action, const InputEvent& p_event, bool p_exact = false);
	static bool is_action_just_released_by_event(
		const String& p_action, const InputEvent& p_event, bool p_exact = false);
	static float get_action_strength(const String& p_action, bool p_exact = false);
	static float get_action_raw_strength(const String& p_action, bool p_exact = false);

	static float get_axis(const String& p_negative_action, const String& p_positive_action);
	static Vector2 get_vector(const String& p_negative_x, const String& p_positive_x,
		const String& p_negative_y, const String& p_positive_y, float p_deadzone = -1.0f);

	static float get_joy_axis(int p_device, JoyAxis p_axis);
	static String get_joy_name(int p_idx);
	static Vector2 get_joy_vibration_strength(int p_device);
	static float get_joy_vibration_duration(int p_device);
	static float get_joy_vibration_remaining_duration(int p_device);
	static uint64_t get_joy_vibration_timestamp(int p_device);
	static bool is_joy_vibrating(int p_device);
	static bool has_joy_vibration(int p_device);

	static Vector3 get_gravity();
	static Vector3 get_accelerometer();
	static Vector3 get_magnetometer();
	static Vector3 get_gyroscope();

	static int get_joy_num_touchpads(int p_device);

	static Point2 get_mouse_position();
	static Vector2 get_last_mouse_velocity();
	static Vector2 get_last_mouse_screen_velocity();
	static uint32_t get_mouse_button_mask();

	static void warp_mouse(const Vector2& p_position);
	static Point2 warp_mouse_motion(const InputEvent& p_motion, const Rect2& p_rect);

	static void parse_input_event(const InputEvent& p_event);

	static void set_gravity(const Vector3& p_gravity);
	static void set_accelerometer(const Vector3& p_accel);
	static void set_magnetometer(const Vector3& p_magnetometer);
	static void set_gyroscope(const Vector3& p_gyroscope);
	static void set_joy_axis(int p_device, JoyAxis p_axis, float p_value);

	static void set_joy_features(int p_device, void* p_features);

	static void set_joy_light(int p_device, const Color& p_color);
	static bool has_joy_light(int p_device);

	static Vector3 get_joy_accelerometer(int p_device);
	static Vector3 get_joy_gravity(int p_device);
	static Vector3 get_joy_gyroscope(int p_device);

	static void set_joy_motion_sensors_enabled(int p_device, bool p_enable);
	static bool is_joy_motion_sensors_enabled(int p_device);

	static bool has_joy_motion_sensors(int p_device);
	static float get_joy_motion_sensors_rate(int p_device);

	static void start_joy_motion_sensors_calibration(int p_device);
	static void stop_joy_motion_sensors_calibration(int p_device);
	static void clear_joy_motion_sensors_calibration(int p_device);

	static bool is_joy_motion_sensors_calibrating(int p_device);
	static bool is_joy_motion_sensors_calibrated(int p_device);

	static void set_joy_motion_sensors_rate(int p_device, float p_rate);

	static Vector2 get_joy_touchpad_finger_position(int p_device, int p_finger, int p_touchpad = 0);
	static float get_joy_touchpad_finger_pressure(int p_device, int p_finger, int p_touchpad = 0);

	static void start_joy_vibration(
		int p_device, float p_weak_magnitude, float p_strong_magnitude, float p_duration = 0);
	static void stop_joy_vibration(int p_device);
	static void vibrate_handheld(int p_duration_ms = 500, float p_amplitude = -1.0);

	static void set_ignore_joypad_on_unfocused_application(bool p_ignore);
	static bool is_ignoring_joypad_on_unfocused_application();
	static void set_application_focused(bool p_focused);

	static void set_mouse_position(const Point2& p_posf);

	static void action_press(const String& p_action, float p_strength = 1.f);
	static void action_release(const String& p_action);

	static void set_emulate_touch_from_mouse(bool p_emulate);
	static bool is_emulating_touch_from_mouse();
	static void ensure_touch_mouse_raised();

	static void set_emulate_mouse_from_touch(bool p_emulate);
	static bool is_emulating_mouse_from_touch();

	static CursorShape get_default_cursor_shape();
	static void set_default_cursor_shape(CursorShape p_shape);
	static CursorShape get_current_cursor_shape();
	static void set_custom_mouse_cursor(const Ref<Resource>& p_cursor,
		CursorShape p_shape = Input::CursorShape::CURSOR_ARROW,
		const Vector2& p_hotspot = Vector2());

	static void parse_mapping(const String& p_mapping);
	static void joy_button(int p_device, JoyButton p_button, bool p_pressed);
	static void joy_axis(int p_device, JoyAxis p_axis, float p_value);
	static void joy_hat(int p_device, uint32_t p_val);
	static void joy_motion_sensors(
		int p_device, const Vector3& p_accelerometer, const Vector3& p_gyroscope);
	static void joy_touchpad(int p_device, int p_touchpad, int p_finger, const Vector2& p_position,
		float p_pressure, bool p_pressed);

	static void add_joy_mapping(const String& p_mapping, bool p_update_existing = false);
	static void remove_joy_mapping(const String& p_guid);

	static int get_unused_joy_id();

	static bool is_joy_known(int p_device);
	static String get_joy_guid(int p_device);
	static bool should_ignore_device(int p_vendor_id, int p_product_id);
	static void set_fallback_mapping(const String& p_guid);

	static void flush_buffered_events();
	static bool is_agile_input_event_flushing();
	static void set_agile_input_event_flushing(bool p_enable);
	static void set_use_accumulated_input(bool p_enable);
	static bool is_using_accumulated_input();

	static void release_pressed_events();

	static void set_event_dispatch_function(EventDispatchFunc p_function);

	static void set_disable_input(bool p_disable);
	static bool is_input_disabled();

	Input() = delete;
	Input(const Input&) = delete;
	Input& operator=(const Input&) = delete;
	~Input() = delete;
};

namespace DefaultControllerMappings
{
	extern const char* mappings[];
} // namespace DefaultControllerMappings

/**
 * Encodes the input event as a byte array.
 *
 * Returns `true` if the event was successfully encoded, `false` otherwise.
 */
bool encode_input_event(const InputEvent& p_event, Vector<uint8_t>& r_data);
void decode_input_event(const Vector<uint8_t>& p_data, InputEvent& r_event);

void encode_input_event_key(const InputEvent& p_event, Vector<uint8_t>& r_data);
void encode_input_event_mouse_button(const InputEvent& p_event, Vector<uint8_t>& r_data);
void encode_input_event_mouse_motion(const InputEvent& p_event, Vector<uint8_t>& r_data);
void encode_input_event_joypad_button(const InputEvent& p_event, Vector<uint8_t>& r_data);
void encode_input_event_joypad_motion(const InputEvent& p_event, Vector<uint8_t>& r_data);
void encode_input_event_gesture_pan(const InputEvent& p_event, Vector<uint8_t>& r_data);
void encode_input_event_gesture_magnify(const InputEvent& p_event, Vector<uint8_t>& r_data);

#if defined(SDL_ENABLED)

typedef uint32_t SDL_JoystickID;
typedef struct SDL_Joystick SDL_Joystick;
typedef struct SDL_Gamepad SDL_Gamepad;

class JoypadSDL
{
public:
	/* Per-slot SDL joystick/gamepad attachment, capability flags, and rumble timestamp. */
	struct Joypad
	{
		bool attached = false;
		String guid;
		SDL_JoystickID instance_id = 0;
		bool supports_force_feedback = false;
		bool has_sensors = false;
		uint64_t ff_effect_timestamp = 0;
	};
	static bool joypad_has_light(const Joypad& p_joy);
	static void joypad_set_light(const Joypad& p_joy, const Color& p_color);
	static bool joypad_has_motion_sensors(const Joypad& p_joy);
	static void joypad_set_motion_sensors_enabled(const Joypad& p_joy, bool p_enable);
	static bool joypad_has_vibration(const Joypad& p_joy);
	static int joypad_get_num_touchpads(const Joypad& p_joy);
	static SDL_Joystick* joypad_get_sdl_joystick(const Joypad& p_joy);
	static SDL_Gamepad* joypad_get_sdl_gamepad(const Joypad& p_joy);

	~JoypadSDL();

	Error initialize();
	void process_events();

private:

	Joypad joypads[Input::JOYPADS_MAX];
	HashMap<SDL_JoystickID, int> sdl_instance_id_to_joypad_id;

	void close_joypad(int p_pad_idx);
};
#endif // defined(SDL_ENABLED)

namespace InputMap
{
	/**
	 * A special value used to signify that a given Action can be triggered by any device
	 */
	inline constexpr int ALL_DEVICES = -1;
	inline constexpr float DEFAULT_DEADZONE = 0.2f;
	// Keep bigger deadzone for toggle actions (default `ui_*` actions, axis `pressed`) (GH-103360).
	inline constexpr float DEFAULT_TOGGLE_DEADZONE = 0.5f;

	/* Named input action definition holding its sequential ID, deadzone, and bound InputEvents. */
	struct Action
	{
		int id = 0;
		float deadzone = DEFAULT_DEADZONE;
		List<InputEvent> inputs;
	};

	/* Global InputMap registry of user actions and cached built-in action maps. */
	struct Data
	{
		HashMap<String, Action> input_map;
		HashMap<String, List<InputEvent>> default_builtin_cache;
		HashMap<String, List<InputEvent>> default_builtin_with_overrides_cache;
		int next_action_id = 1;
	};
	inline Data make_data() { return Data{}; }

	inline Data* data = nullptr;
	List<InputEvent>::Element* _find_event(Action& p_action, const InputEvent& p_event,
		bool p_exact_match = false, bool* r_pressed = nullptr, float* r_strength = nullptr,
		float* r_raw_strength = nullptr, int* r_event_index = nullptr);

#ifndef DISABLE_DEPRECATED
	void _add_action_bind_compat_97281(const String& p_action, float p_deadzone = 0.5);
	void _bind_compatibility_methods();
#endif // DISABLE_DEPRECATED

	void initialize();
	void finalize();

	_FORCE_INLINE_ bool is_initialized() { return data != nullptr; }

	bool has_action(const String& p_action);
	void add_action(const String& p_action, float p_deadzone = DEFAULT_DEADZONE);
	void erase_action(const String& p_action);

	String get_action_description(const String& p_action);

	float action_get_deadzone(const String& p_action);
	void action_set_deadzone(const String& p_action, float p_deadzone);
	void action_add_event(const String& p_action, const InputEvent& p_event);
	bool action_has_event(const String& p_action, const InputEvent& p_event);
	void action_erase_event(const String& p_action, const InputEvent& p_event);
	void action_erase_events(const String& p_action);

	const List<InputEvent>* action_get_events(const String& p_action);
	bool event_is_action(
		const InputEvent& p_event, const String& p_action, bool p_exact_match = false);
	int event_get_index(
		const InputEvent& p_event, const String& p_action, bool p_exact_match = false);
	bool event_get_action_status(const InputEvent& p_event, const String& p_action,
		bool p_exact_match = false, bool* r_pressed = nullptr, float* r_strength = nullptr,
		float* r_raw_strength = nullptr, int* r_event_index = nullptr);

	const HashMap<String, Action>& get_action_map();
	void load_from_project_settings();
	void load_default();

	String suggest_actions(const String& p_action);

#ifdef TOOLS_ENABLED
	void get_argument_options(const String& p_function, int p_idx, List<String>* r_options);
#endif

	String get_builtin_display_name(const String& p_name);
	const HashMap<String, List<InputEvent>>& get_builtins();
	const HashMap<String, List<InputEvent>>& get_builtins_with_feature_overrides_applied();
} // namespace InputMap

// ---------------------------------------------------------------------------
// VoltaireProjectFile & ProjectSettings
// ---------------------------------------------------------------------------

#define VLTR_PROJECT_MAGIC_0 'V'
#define VLTR_PROJECT_MAGIC_1 'L'
#define VLTR_PROJECT_MAGIC_2 'T'
#define VLTR_PROJECT_MAGIC_3 'R'
#define VLTR_PROJECT_FORMAT_VERSION 1u

enum VoltaireProjectFlags
{
	PROJECT_FLAG_NONE = 0,
	PROJECT_FLAG_USE_3D = 1u << 0,
	PROJECT_FLAG_VSYNC = 1u << 1,
	PROJECT_FLAG_BORDERLESS = 1u << 2,
	PROJECT_FLAG_RESIZABLE = 1u << 3,
};

/* 24 bytes: exact byte-for-byte layout of the start of the file */
typedef struct VoltaireProjectHeader
{
	char magic[4];
	uint32_t format_version;
	uint32_t header_size;
	uint32_t config_size;
	uint32_t flags;
	uint32_t reserved;
} VoltaireProjectHeader;

/* 672 bytes: exact byte-for-byte layout of the project settings payload */
typedef struct VoltaireProjectConfig
{
	char project_name[128];
	char main_scene[256];
	char icon_path[256];

	uint32_t window_width;
	uint32_t window_height;
	uint32_t physics_ticks_per_second;
	uint32_t max_fps;

	float clear_color[4];
} VoltaireProjectConfig;

/* 696 bytes: the entire file on disk is literally just these two structs back-to-back */
typedef struct VoltaireProjectFile
{
	VoltaireProjectHeader header;
	VoltaireProjectConfig config;
} VoltaireProjectFile;

/* Compile-time layout locks so compiler padding never silently shifts offsets */
static_assert(sizeof(VoltaireProjectHeader) == 24, "Header must be 24 bytes");
static_assert(sizeof(VoltaireProjectConfig) == 672, "Config must be 672 bytes");
static_assert(sizeof(VoltaireProjectFile) == 696, "File must be 696 bytes");
static_assert(offsetof(VoltaireProjectFile, config) == 24, "Config must immediately follow header");

static inline void vltr_copy_cstr(char* p_dst, size_t p_dst_cap, const char* p_src)
{
	if (!p_dst || p_dst_cap == 0) {
		return;
	}
	memset(p_dst, 0, p_dst_cap);
	if (!p_src) {
		return;
	}
	size_t len = strlen(p_src);
	size_t copy_len = len < (p_dst_cap - 1) ? len : (p_dst_cap - 1);
	memcpy(p_dst, p_src, copy_len);
}

static inline void vltr_project_init(
	VoltaireProjectFile* p_file, const char* p_name, const char* p_main_scene)
{
	memset(p_file, 0, sizeof(*p_file));

	p_file->header.magic[0] = VLTR_PROJECT_MAGIC_0;
	p_file->header.magic[1] = VLTR_PROJECT_MAGIC_1;
	p_file->header.magic[2] = VLTR_PROJECT_MAGIC_2;
	p_file->header.magic[3] = VLTR_PROJECT_MAGIC_3;
	p_file->header.format_version = VLTR_PROJECT_FORMAT_VERSION;
	p_file->header.header_size = sizeof(VoltaireProjectHeader);
	p_file->header.config_size = sizeof(VoltaireProjectConfig);
	p_file->header.flags = PROJECT_FLAG_VSYNC | PROJECT_FLAG_RESIZABLE;

	vltr_copy_cstr(p_file->config.project_name, sizeof(p_file->config.project_name), p_name);
	vltr_copy_cstr(p_file->config.main_scene, sizeof(p_file->config.main_scene), p_main_scene);

	p_file->config.window_width = 1152;
	p_file->config.window_height = 648;
	p_file->config.physics_ticks_per_second = 60;
	p_file->config.clear_color[0] = 0.12f;
	p_file->config.clear_color[1] = 0.14f;
	p_file->config.clear_color[2] = 0.17f;
	p_file->config.clear_color[3] = 1.00f;
}

static inline bool vltr_header_valid(const VoltaireProjectHeader* p_hdr)
{
	return p_hdr->magic[0] == VLTR_PROJECT_MAGIC_0 && p_hdr->magic[1] == VLTR_PROJECT_MAGIC_1 &&
		   p_hdr->magic[2] == VLTR_PROJECT_MAGIC_2 && p_hdr->magic[3] == VLTR_PROJECT_MAGIC_3 &&
		   p_hdr->format_version == VLTR_PROJECT_FORMAT_VERSION &&
		   p_hdr->header_size == sizeof(VoltaireProjectHeader) &&
		   p_hdr->config_size == sizeof(VoltaireProjectConfig);
}

static inline bool vltr_project_valid(const VoltaireProjectFile* p_file)
{
	return vltr_header_valid(&p_file->header) &&
		   p_file->config.project_name[sizeof(p_file->config.project_name) - 1] == '\0' &&
		   p_file->config.main_scene[sizeof(p_file->config.main_scene) - 1] == '\0' &&
		   p_file->config.icon_path[sizeof(p_file->config.icon_path) - 1] == '\0';
}

template <typename T> class TypedArray;

namespace ProjectSettings
{
	inline BinaryMutex _thread_safe_mutex;
	typedef HashMap<String, String> StringMap;
	// This constant is used to make the ".voltaire" folder and paths like "res://.voltaire/editor".
	inline const String PROJECT_DATA_DIR_NAME_SUFFIX = "voltaire";
	inline const String EDITOR_SETTING_OVERRIDE_PREFIX =
		PNAME("editor_overrides") + String("/");

	// Properties that are not for built in values begin from this value, so builtin ones are
	// displayed first.
	inline constexpr const int32_t NO_BUILTIN_ORDER_BASE = 1 << 16;

#ifdef TOOLS_ENABLED
	const Vector<String> get_required_features();
	const Vector<String> get_unsupported_features(const Vector<String>& p_project_features);
#endif // TOOLS_ENABLED

	using AutoloadInfo = Pair<Pair<String, String>, bool>;
	bool _property_can_revert(const String& p_name);

	void _queue_changed(const String& p_name);
	void _emit_changed();

	Error _load_settings_text(const String& p_path);
	Error _load_settings_binary(const String& p_path);
	Error _load_settings_text_or_binary(const String& p_text_path, const String& p_bin_path);

	Error _save_settings_text(const String& p_file,
		const RBMap<String, List<String>>& p_props, const StringMap& p_custom = StringMap(),
		const String& p_custom_features = String());
	Error _save_settings_binary(const String& p_file,
		const RBMap<String, List<String>>& p_props, const StringMap& p_custom = StringMap(),
		const String& p_custom_features = String());

	Error _save_custom_bnd(const String& p_file);

#ifdef TOOLS_ENABLED
	const Vector<String> _get_supported_features();
	const Vector<String> _trim_to_supported_features(
		const Vector<String>& p_project_features);
#endif // TOOLS_ENABLED

	void _convert_to_last_version(int p_from_version);

	bool load_resource_pack(const String& p_pack, bool p_replace_files, int p_offset);
	bool _load_resource_pack(const String& p_pack, bool p_replace_files = true,
		int p_offset = 0, bool p_main_pack = false);

	Error _setup(const String& p_path, const String& p_main_pack, bool p_upwards = false,
		bool p_ignore_override = false);

	void _add_builtin_input_map();
	struct Data
	{
		VoltaireProjectFile project;

		bool is_changed = false;

		// Starting version from 1 ensures that all callers can reset their tested version to 0,
		// and will always detect the initial project settings as a "change".
		uint32_t _version = 1;

		// Track changed settings for get_changed_settings functionality
		HashSet<String> changed_settings;

		int last_order = NO_BUILTIN_ORDER_BASE;
		int last_builtin_order = 0;
		uint64_t last_save_time = 0;

		String resource_path = "";
		bool using_datapack = false;
		bool project_loaded = false;
		List<String> input_presets;

		HashSet<String> custom_features;
		HashMap<String, LocalVector<Pair<String, String>>> feature_overrides;
		LocalVector<String> hidden_prefixes;
		HashMap<String, AutoloadInfo> autoloads;
		HashMap<String, String> global_groups;
		HashMap<String, HashSet<String>> scene_groups_cache;

		Vector<String> global_class_list;
		bool is_global_class_list_loaded = false;
		String project_data_dir_name;
	};
	inline constexpr int CONFIG_VERSION = 5;
	inline Data* data = nullptr;

	void initialize();
	void finalize();

	inline const VoltaireProjectFile& get_project() { return data->project; }

	inline VoltaireProjectFile& get_project_mut() { return data->project; }

	void refresh_global_class_list();
	void store_global_class_list(const Vector<String>& p_classes);
	String get_global_class_list_path();

	bool is_initialized();
	bool has_setting(const String& p_var);
	String localize_path(const String& p_path);
	String globalize_path(const String& p_path);

	void set_as_basic(const String& p_name, bool p_basic);
	void set_as_internal(const String& p_name, bool p_internal);
	void set_restart_if_changed(const String& p_name, bool p_restart);
	void set_ignore_value_in_docs(const String& p_name, bool p_ignore);
	bool get_ignore_value_in_docs(const String& p_name);
	void add_hidden_prefix(const String& p_prefix);

	String get_project_data_dir_name();
	String get_project_data_path();
	String get_resource_path();
	String get_imported_files_path();

	void clear(const String& p_name);
	int get_order(const String& p_name);
	void set_order(const String& p_name, int p_order);
	void set_builtin_order(const String& p_name);
	bool is_builtin_setting(const String& p_name);

	Error setup(const String& p_path, const String& p_main_pack, bool p_upwards = false,
		bool p_ignore_override = false);

	Error load_custom(const String& p_path);
	Error save_custom(const String& p_path = "", const StringMap& p_custom = StringMap(),
		const Vector<String>& p_custom_features = Vector<String>(),
		bool p_merge_with_current = true);
	Error save();

	inline uint64_t get_last_saved_time() { return data->last_save_time; }

	inline List<String> get_input_presets() { return List<String>(data->input_presets); }

	bool is_using_datapack();
	bool is_project_loaded();

	bool has_custom_feature(const String& p_feature);

	// Change tracking methods
	Vector<String> get_changed_settings();
	bool check_changed_settings_in_group(const String& p_setting_prefix);

	const HashMap<String, AutoloadInfo>& get_autoload_list();
	void add_autoload(const AutoloadInfo& p_autoload, bool p_front_insert = false);
	void remove_autoload(const String& p_autoload);
	bool has_autoload(const String& p_autoload);
	AutoloadInfo get_autoload(const String& p_name);
	void fix_autoload_paths();

	const HashMap<String, String>& get_global_groups_list();
	void add_global_group(const String& p_name, const String& p_description);
	void remove_global_group(const String& p_name);
	bool has_global_group(const String& p_name);

	const HashMap<String, HashSet<String>>& get_scene_groups_cache();
	void add_scene_groups_cache(const String& p_path, const HashSet<String>& p_cache);
	void remove_scene_groups_cache(const String& p_path);
	void save_scene_groups_cache();
	String get_scene_groups_cache_path();
	void load_scene_groups_cache();

	// Testing a version allows fast cached GET_GLOBAL macros.
	inline uint32_t get_version() { return data->_version; }

#ifdef TOOLS_ENABLED
	void get_argument_options(const String& p_function, int p_idx, List<String>* r_options);
#endif

	bool has_editor_setting_override(const String& p_setting);
} // namespace ProjectSettings

// ---------------------------------------------------------------------------
// Cached ProjectSettings Lookup Macro
// ---------------------------------------------------------------------------
// Cached but uses a typed variable for storage, this can be more efficient.
// Variables prefixed with _ggc_ to avoid shadowing warnings.
#define GLOBAL_GET_CACHED(m_type, m_setting_name)                                                  \
	([](const char* p_name) -> m_type {                                                            \
		static_assert(std::is_trivially_destructible<m_type>::value,                               \
			"GLOBAL_GET_CACHED must use a trivial type that allows static lifetime.");             \
		static m_type _ggc_local_var;                                                              \
		static uint32_t _ggc_local_version = 0;                                                    \
		static SpinLock _ggc_spin;                                                                 \
		uint32_t _ggc_new_version = ProjectSettings::get_version();                                \
		if (_ggc_local_version != _ggc_new_version) {                                              \
			_ggc_spin.lock();                                                                      \
			_ggc_local_version = _ggc_new_version;                                                 \
			m_type _ggc_temp = _ggc_local_var;                                                     \
			_ggc_spin.unlock();                                                                    \
			return _ggc_temp;                                                                      \
		}                                                                                          \
		_ggc_spin.lock();                                                                          \
		m_type _ggc_temp2 = _ggc_local_var;                                                        \
		_ggc_spin.unlock();                                                                        \
		return _ggc_temp2;                                                                         \
	})(m_setting_name)

// ---------------------------------------------------------------------------
// Translation, TranslationDomain, TranslationServer & PluralRules
// ---------------------------------------------------------------------------

class PluralRules;

class Translation : public Resource
{
public:
	using MessageKey = Pair<String, String>;

private:
	String locale = "en";

	HashMap<MessageKey, Vector<String>> translation_map;

	// Compressed perfect-hash lookup tables (populated by `generate()`).
	// `hash_table[hash(0, text)]` produces a `bucket_table` index or 0xFFFFFFFF if not found.
	Vector<int> hash_table;

	// Continuous `Bucket`s in a flat layout.
	Vector<int> bucket_table;

	// Data for translated strings, UTF-8 encoded, either compressed or uncompressed.
	Vector<uint8_t> strings;

	struct Bucket
	{
		// Number of `Elem` objects at `elem`.
		int size;

		// Use `hash(func, text)` to generate the unique `Elem::key` in this bucket.
		uint32_t func;

		using Elem = FixedArray<uint32_t, 4>;

		Elem elem[1];
	};

	_FORCE_INLINE_ uint32_t hash(uint32_t p_d, const char* p_str) const
	{
		if (p_d == 0) {
			p_d = 0x1000193;
		}
		while (*p_str) {
			p_d = (p_d * 0x1000193) ^ static_cast<uint8_t>(*p_str);
			p_str++;
		}

		return p_d;
	}

	mutable PluralRules* plural_rules_cache = nullptr;
	String plural_rules_override;

	Vector<String> _get_message_list() const;
	PluralRules* _get_plural_rules() const;

public:
	void set_locale(const String& p_locale);

	_FORCE_INLINE_ String get_locale() const { return locale; }

	void add_message(
		const String& p_src_text, const String& p_xlated_text, const String& p_context = "");
	void add_plural_message(const String& p_src_text, const Vector<String>& p_plural_xlated_texts,
		const String& p_context = "");
	String get_message(const String& p_src_text, const String& p_context = "") const;
	String get_plural_message(const String& p_src_text, const String& p_plural_text, int p_n,
		const String& p_context = "") const;
	void erase_message(const String& p_src_text, const String& p_context = "");
	void get_message_list(List<String>* r_messages) const;
	int get_message_count() const;
	Vector<String> get_translated_message_list() const;

	bool generate(const Ref<Translation>& p_from);

	void set_plural_rules_override(const String& p_rules);
	String get_plural_rules_override() const;

	// This method is not exposed to scripting intentionally. It is only used by TranslationLoaderPO
	// and tests.
	int get_nplurals() const;

	~Translation();
};

class TranslationDomain
{
	VOLTAIRE_REFCOUNT_BODY(TranslationDomain)

	bool enabled = true;

	String locale_override;
	HashSet<Ref<Translation>> translations;
	bool pseudoloc_enabled = false;
	bool pseudoloc_accents_enabled = true;
	bool pseudoloc_double_vowels_enabled = false;
	bool pseudoloc_fake_bidi_enabled = false;
	bool pseudoloc_override_enabled = false;
	bool pseudoloc_skip_placeholders_enabled = true;
	float pseudoloc_expansion_ratio = 0.0f;
	String pseudoloc_prefix = "[";
	String pseudoloc_suffix = "]";

	String _get_override_string(const String& p_message) const;
	String _double_vowels(const String& p_message) const;
	String _replace_with_accented_string(const String& p_message) const;
	String _wrap_with_fakebidi_characters(const String& p_message) const;
	String _add_padding(const String& p_message, int p_length) const;
	const char32_t* _get_accented_version(char32_t p_character) const;
	bool _is_placeholder(const String& p_message, int p_index) const;

protected:
public:
	// Methods in this section are not intended for scripting.
	String get_message_from_translations(
		const String& p_locale, const String& p_message, const String& p_context) const;
	String get_message_from_translations(const String& p_locale, const String& p_message,
		const String& p_message_plural, int p_n, const String& p_context) const;
	PackedStringArray get_loaded_locales() const;

public:
#ifndef DISABLE_DEPRECATED
	Ref<Translation> get_translation_object(const String& p_locale) const;
#endif

	void add_translation(const Ref<Translation>& p_translation);
	void remove_translation(const Ref<Translation>& p_translation);
	void clear();

	bool has_translation(const Ref<Translation>& p_translation) const;
	const HashSet<Ref<Translation>> get_translations() const;
	HashSet<Ref<Translation>> find_translations(const String& p_locale, bool p_exact) const;
	bool has_translation_for_locale(const String& p_locale, bool p_exact) const;

	String translate(const String& p_message, const String& p_context) const;
	String translate_plural(const String& p_message, const String& p_message_plural, int p_n,
		const String& p_context) const;

	String get_locale_override() const;
	void set_locale_override(const String& p_locale);

	bool is_enabled() const;
	void set_enabled(bool p_enabled);

	bool is_pseudolocalization_enabled() const;
	void set_pseudolocalization_enabled(bool p_enabled);
	bool is_pseudolocalization_accents_enabled() const;
	void set_pseudolocalization_accents_enabled(bool p_enabled);
	bool is_pseudolocalization_double_vowels_enabled() const;
	void set_pseudolocalization_double_vowels_enabled(bool p_enabled);
	bool is_pseudolocalization_fake_bidi_enabled() const;
	void set_pseudolocalization_fake_bidi_enabled(bool p_enabled);
	bool is_pseudolocalization_override_enabled() const;
	void set_pseudolocalization_override_enabled(bool p_enabled);
	bool is_pseudolocalization_skip_placeholders_enabled() const;
	void set_pseudolocalization_skip_placeholders_enabled(bool p_enabled);
	float get_pseudolocalization_expansion_ratio() const;
	void set_pseudolocalization_expansion_ratio(float p_ratio);
	String get_pseudolocalization_prefix() const;
	void set_pseudolocalization_prefix(const String& p_prefix);
	String get_pseudolocalization_suffix() const;
	void set_pseudolocalization_suffix(const String& p_suffix);

	String pseudolocalize(const String& p_message) const;
};

namespace TranslationServer
{
	inline bool _initialized = false;
	inline String locale;
	inline bool allow_fallback = true;
	inline String fallback;

	inline Ref<TranslationDomain> main_domain;
#ifdef TOOLS_ENABLED
	inline Ref<TranslationDomain> editor_domain;
	inline Ref<TranslationDomain> property_domain;
	inline Ref<TranslationDomain> doc_domain;
#endif // TOOLS_ENABLED
	inline HashMap<String, Ref<TranslationDomain>> custom_domains;
	inline HashMap<String, int> locale_compare_cache;

#ifndef DISABLE_DEPRECATED
	String _standardize_locale_bind_compat_98972(const String& p_locale);
	void _bind_compatibility_methods();
#endif

	using LocaleScriptInfo = Pair<Pair<String, String>, Pair<String, HashSet<String>>>;

	inline Vector<LocaleScriptInfo> locale_script_info;

	struct Locale
	{
		String language;
		String script;
		String country;
		String variant;

		bool operator==(const Locale& p_locale) const
		{
			return (p_locale.language == language) && (p_locale.script == script) &&
				   (p_locale.country == country) && (p_locale.variant == variant);
		}

		explicit operator String() const;

		Locale(const String& p_locale, bool p_add_defaults);
	};

	inline HashMap<String, String> language_map;
	inline HashMap<String, String> script_map;
	inline HashMap<String, String> locale_rename_map;
	inline HashMap<String, String> country_name_map;
	inline HashMap<String, String> country_rename_map;
	inline HashMap<String, String> variant_map;
	inline HashMap<String, String> plural_rules_map;
	inline HashMap<String, int> num_system_map;
	inline HashMap<String, HashSet<String>> language_script_map;

	void init_locale_info();
	void initialize();
	void finalize();

	_FORCE_INLINE_ bool is_initialized() { return _initialized; }

	// Built-in domain accessors. For engine code only, user code should use `get_or_add_domain()`
	// instead.
	inline Ref<TranslationDomain> get_main_domain()
	{
		return _initialized ? main_domain : Ref<TranslationDomain>();
	}
#ifdef TOOLS_ENABLED
	inline Ref<TranslationDomain> get_editor_domain()
	{
		return _initialized ? editor_domain : Ref<TranslationDomain>();
	}

	inline Ref<TranslationDomain> get_property_domain()
	{
		return _initialized ? property_domain : Ref<TranslationDomain>();
	}

	inline Ref<TranslationDomain> get_doc_domain()
	{
		return _initialized ? doc_domain : Ref<TranslationDomain>();
	}
#endif // TOOLS_ENABLED

	void set_locale(const String& p_locale);
	String get_locale();
	void set_fallback_allowed(const bool& p_allow);
	bool is_fallback_allowed();
	void set_fallback_locale(const String& p_locale);
	String get_fallback_locale();

#ifndef DISABLE_DEPRECATED
	Ref<Translation> get_translation_object(const String& p_locale);
#endif

	bool has_translation(const Ref<Translation>& p_translation);
	bool has_translation_for_locale(const String& p_locale, bool p_exact);

	Vector<String> get_all_languages();
	String get_language_name(const String& p_language);

	Vector<String> get_all_scripts();
	String get_script_name(const String& p_script);

	Vector<String> get_all_countries();
	String get_country_name(const String& p_country);

	String get_locale_name(const String& p_locale);
	String get_plural_rules(const String& p_locale);

	bool is_script_suppored_by_locale(const String& p_locale, const String& p_script);

	PackedStringArray get_loaded_locales();

	void add_translation(const Ref<Translation>& p_translation);
	void remove_translation(const Ref<Translation>& p_translation);

	String translate(const String& p_message, const String& p_context = "");
	String translate_plural(const String& p_message, const String& p_message_plural, int p_n,
		const String& p_context = "");

	String pseudolocalize(const String& p_message);

	bool is_pseudolocalization_enabled();
	void set_pseudolocalization_enabled(bool p_enabled);
	void reload_pseudolocalization();

	String format_number(const String& p_string, const String& p_locale);
	String parse_number(const String& p_string, const String& p_locale);
	String get_percent_sign(const String& p_locale);

	String standardize_locale(const String& p_locale, bool p_add_defaults = false);

	int compare_locales(const String& p_locale_a, const String& p_locale_b);

	String get_tool_locale();

	bool has_domain(const String& p_domain);
	Ref<TranslationDomain> get_or_add_domain(const String& p_domain);
	void remove_domain(const String& p_domain);

	void setup();

	void clear();

	void load_project_translations(Ref<TranslationDomain> p_domain);

#ifdef TOOLS_ENABLED
	void get_argument_options(const String& p_function, int p_idx, List<String>* r_options);
#endif // TOOLS_ENABLED

} // namespace TranslationServer

class Expression;

class PluralRules
{
	mutable LRUCache<int, int> cache;

	// These two fields are initialized in the constructor.
	const int nplurals;
	const String plural;

	PluralRules(int p_nplurals, const String& p_plural);

public:
	int evaluate(int p_n) const;

	int get_nplurals() const { return nplurals; }

	String get_plural() const { return plural; }

	static PluralRules* parse(const String& p_rules);
};

// ---------------------------------------------------------------------------
// FuzzySearch & RegEx
// ---------------------------------------------------------------------------

using FuzzySearchToken = Pair<int, String>;
// Plain C subsequence match state and score for a single fuzzy-search query token.
struct FuzzyTokenMatch
{
	int matched_length = 0;
	int token_length = 0;
	int token_idx = -1;
	Vector2i interval = Vector2i(-1, -1);
	int score = 0;
	Vector<Vector2i> substrings;
};
inline FuzzyTokenMatch make_fuzzy_token_match()
{
	return FuzzyTokenMatch();
}

class FuzzySearchMatch
{
	VOLTAIRE_REFCOUNT_BODY(FuzzySearchMatch)

	friend class FuzzySearch;

	String target;
	int score = 0;
	int original_index = -1;
	int dir_index = -1;
	Vector<FuzzyTokenMatch> token_matches;
	int miss_budget = 0;
	Vector2i match_interval = Vector2i(-1, -1);

	bool _can_add_token_match(const FuzzyTokenMatch& p_match) const;
	void _score_token_match(FuzzyTokenMatch& p_match, bool p_case_insensitive) const;
	void _add_token_match(const FuzzyTokenMatch& p_match);
	void _maybe_apply_token_order_score_bonus();

protected:
public:
	void set_target(const String& p_target) { target = p_target; }

	String get_target() const { return target; }

	void set_score(int p_score) { score = p_score; }

	int get_score() const { return score; }

	void set_original_index(int p_original_index) { original_index = p_original_index; }

	int get_original_index() const { return original_index; }

	void set_dir_index(int p_dir_index) { dir_index = p_dir_index; }

	int get_dir_index() const { return dir_index; }

	Vector<FuzzyTokenMatch> get_token_matches() { return token_matches; }

	Vector<Vector2i> get_matched_substrings() const;
};

class FuzzySearch
{
	VOLTAIRE_REFCOUNT_BODY(FuzzySearch)

	int start_offset = 0;
	int max_results = 100;
	int max_misses = 2;
	bool exact_token_matches = false;
	bool case_sensitive = false;
	bool filter_low_scores = true;
	float filter_factor = 0.1f;
	float filter_cutoff = 30.0f;

	Vector<FuzzySearchToken> _get_tokens(const String& p_query) const;
	void _sort_and_filter(Vector<Ref<FuzzySearchMatch>>& p_results) const;
	bool _search_tokens(const Vector<FuzzySearchToken>& p_tokens, const String& p_target,
		Ref<FuzzySearchMatch>& r_result) const;

protected:
public:
	void set_start_offset(int p_offset)
	{
		ERR_FAIL_COND(p_offset < 0);
		start_offset = p_offset;
	}

	int get_start_offset() const { return start_offset; }

	void set_max_results(int p_max_results)
	{
		ERR_FAIL_COND(p_max_results <= 0);
		max_results = p_max_results;
	}

	int get_max_results() const { return max_results; }

	void set_max_misses(int p_max_misses)
	{
		ERR_FAIL_COND(p_max_misses < 0);
		max_misses = p_max_misses;
	}

	int get_max_misses() const { return max_misses; }

	void set_use_exact_tokens(bool p_use_exact_tokens) { exact_token_matches = p_use_exact_tokens; }

	bool get_use_exact_tokens() const { return exact_token_matches; }

	void set_case_sensitive(bool p_case_sensitive);

	bool get_case_sensitive() const { return case_sensitive; }

	void set_filter_low_scores(bool p_filter_low_scores)
	{
		filter_low_scores = p_filter_low_scores;
	}

	bool get_filter_low_scores() const { return filter_low_scores; }

	void set_filter_factor(float p_filter_factor)
	{
		ERR_FAIL_COND_MSG(p_filter_factor < 0.0f || p_filter_factor > 1.0f,
			"filter_factor should be in the range [0, 1]");
		filter_factor = p_filter_factor;
	}

	float get_filter_factor() const { return filter_factor; }

	void set_filter_cutoff(float p_filter_cutoff) { filter_cutoff = p_filter_cutoff; }

	float get_filter_cutoff() const { return filter_cutoff; }

	Ref<FuzzySearchMatch> search(const String& p_query, const String& p_target) const;
	Vector<Ref<FuzzySearchMatch>> search_all(
		const String& p_query, const PackedStringArray& p_targets) const;
};

class RegExMatch final
{
	VOLTAIRE_REFCOUNT_BODY(RegExMatch)

	using Range = Pair<int, int>;

	String subject;
	Vector<Range> data;
	HashMap<String, int> names;

	friend class RegEx;

protected:
public:
	String get_subject() const;
	int get_group_count() const;

	Vector<String> get_strings() const;
};

class RegEx final
{
	VOLTAIRE_REFCOUNT_BODY(RegEx)

	void* general_ctx = nullptr;
	void* code = nullptr;
	String pattern;

	void _pattern_info(uint32_t p_what, void* p_where) const;

	int _sub(const String& p_subject, const String& p_replacement, int p_offset, int p_end,
		uint32_t p_flags, String& r_output) const;

protected:
#ifndef DISABLE_DEPRECATED
	static Ref<RegEx> _create_from_string_bind_compat_95212(const String& p_pattern);
	Error _compile_bind_compat_95212(const String& p_pattern);
	static void _bind_compatibility_methods();
#endif

public:
	static Ref<RegEx> create_from_string(const String& p_pattern, bool p_show_error = true);
	void clear();
	Error compile(const String& p_pattern, bool p_show_error = true);
	Ref<RegExMatch> search(const String& p_subject, int p_offset = 0, int p_end = -1) const;
	String sub(const String& p_subject, const String& p_replacement, bool p_all = false,
		int p_offset = 0, int p_end = -1) const;
	bool is_valid() const;
	String get_pattern() const;
	int get_group_count() const;
	Vector<String> get_names() const;

	RegEx();
	RegEx(const String& p_pattern);
	~RegEx();
};

#ifndef MODULE_INITIALIZATION_LEVEL_DEFINED
#define MODULE_INITIALIZATION_LEVEL_DEFINED
enum ModuleInitializationLevel {
	MODULE_INITIALIZATION_LEVEL_CORE = 0,
	MODULE_INITIALIZATION_LEVEL_SERVERS = 1,
	MODULE_INITIALIZATION_LEVEL_SCENE = 2,
	MODULE_INITIALIZATION_LEVEL_EDITOR = 3
};

void initialize_modules(ModuleInitializationLevel p_level);
void uninitialize_modules(ModuleInitializationLevel p_level);
#endif // MODULE_INITIALIZATION_LEVEL_DEFINED

// ---------------------------------------------------------------------------
// Core Subsystem Lifecycle Registration
// ---------------------------------------------------------------------------

void register_core_types();
void register_core_settings();
void register_core_extensions();
void register_early_core_singletons();
void register_core_singletons();
void unregister_core_types();
void unregister_core_extensions();



