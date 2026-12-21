/**************************************************************************/
/*  os_file_drivers.hh                                                    */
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

namespace OS_Unix
{

	using ProcessInfo = Pair<bool, int>;

	inline HashMap<ProcessID, ProcessInfo>* process_map = nullptr;
	inline Mutex process_map_mutex;

#if defined(__GLIBC__) || defined(WEB_ENABLED)
	inline bool _iconv_ok = true;
#else
	inline bool _iconv_ok = false;
	inline PIConvOpen gd_iconv_open = nullptr;
	inline PIConv gd_iconv = nullptr;
	inline PIConvClose gd_iconv_close = nullptr;
	inline PIConvLocaleCharset gd_locale_charset = nullptr;

	void _load_iconv();
#endif

	int _wait_for_pid_completion(
		const pid_t p_pid, int* r_status, int p_options, pid_t* r_pid = nullptr);
	bool _check_pid_is_running(const pid_t p_pid, int* r_status);


	void initialize();
	void initialize_core();
	int unix_initialize_audio(int p_audio_driver);
	void finalize_core();

	Vector<String> get_video_adapter_driver_info();

	String get_stdin_string(int64_t p_buffer_size = 1024);
	PackedByteArray get_stdin_buffer(int64_t p_buffer_size = 1024);
	OS::StdHandleType get_stdin_type();
	OS::StdHandleType get_stdout_type();
	OS::StdHandleType get_stderr_type();

	Error get_entropy(uint8_t* r_buffer, int p_bytes);

	Error open_dynamic_library(
		const String& p_path, void*& p_library_handle, OS::GDExtensionData* p_data = nullptr);
	Error close_dynamic_library(void* p_library_handle);
	Error get_dynamic_library_symbol_handle(void* p_library_handle, const String& p_name,
		void*& p_symbol_handle, bool p_optional = false);

	Error set_cwd(const String& p_cwd);
	String get_cwd();

	String get_name();
	String get_distribution_name();
	String get_version();

	String get_temp_path();

	OS::DateTime get_datetime(bool p_utc);
	OS::TimeZoneInfo get_time_zone_info();

	double get_unix_time();

	void delay_usec(uint32_t p_usec);
	uint64_t get_ticks_usec();

	String multibyte_to_string(const String& p_encoding, const PackedByteArray& p_array);
	PackedByteArray string_to_multibyte(const String& p_encoding, const String& p_string);

	Error execute(const String& p_path, const List<String>& p_arguments,
		String* r_pipe = nullptr, int* r_exitcode = nullptr, bool read_stderr = false,
		Mutex* p_pipe_mutex = nullptr, bool p_open_console = false);
	Error create_process(const String& p_path, const List<String>& p_arguments,
		ProcessID* r_child_id = nullptr, bool p_open_console = false);
	Error kill(const ProcessID& p_pid);
	int get_process_id();
	bool is_process_running(const ProcessID& p_pid);
	int get_process_exit_code(const ProcessID& p_pid);

	bool has_environment(const String& p_var);
	String get_environment(const String& p_var);
	void set_environment(const String& p_var, const String& p_value);
	void unset_environment(const String& p_var);

	String get_locale();

	void initialize_debugging();

	String get_executable_path();
	String get_user_data_dir(const String& p_user_dir);

	String expand_path(const String& p_path);
} // namespace OS_Unix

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


#endif // !VOLTAIRE_GAME_MODULE


void register_core_driver_types();
void unregister_core_driver_types();
void register_driver_types();
void unregister_driver_types();

