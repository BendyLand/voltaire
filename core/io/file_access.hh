/**************************************************************************/
/*  file_access.hh                                                        */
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

#include "core/math/math_3d.hh"
#include "core/os/memory.hh"
#include "core/string/ustring.hh"
#include "core/templates/hash_map.hh"
#include "core/templates/list.hh"
#include "core/typedefs.hh"

#include <cstdint>
#include <zlib.h>

// ---------------------------------------------------------------------------
// Compression
// ---------------------------------------------------------------------------

namespace Compression
{
	inline int zlib_level = Z_DEFAULT_COMPRESSION;
	inline int gzip_level = Z_DEFAULT_COMPRESSION;
	inline int zstd_level = 3;
	inline bool zstd_long_distance_matching = false;
	inline int zstd_window_log_size = 27; // ZSTD_WINDOWLOG_LIMIT_DEFAULT
	inline int gzip_chunk = 16384;

	enum Mode : int32_t {
		MODE_FASTLZ,
		MODE_DEFLATE,
		MODE_ZSTD,
		MODE_GZIP,
		MODE_BROTLI
	};

	int64_t compress(uint8_t *p_dst, const uint8_t *p_src, int64_t p_src_size, Mode p_mode = MODE_ZSTD);
	int64_t get_max_compressed_buffer_size(int64_t p_src_size, Mode p_mode = MODE_ZSTD);
	int64_t decompress(uint8_t *p_dst, int64_t p_dst_max_size, const uint8_t *p_src, int64_t p_src_size, Mode p_mode = MODE_ZSTD);
	int decompress_dynamic(Vector<uint8_t> *p_dst_vect, int64_t p_max_dst_size, const uint8_t *p_src, int64_t p_src_size, Mode p_mode);
} // namespace Compression

// ---------------------------------------------------------------------------
// DeltaEncoding
// ---------------------------------------------------------------------------

namespace DeltaEncoding {
Error encode_delta(Span<uint8_t> p_old_data, Span<uint8_t> p_new_data, Vector<uint8_t> &r_delta, int p_compression_level = 19);
Error decode_delta(Span<uint8_t> p_old_data, Span<uint8_t> p_delta, Vector<uint8_t> &r_new_data);
} // namespace DeltaEncoding

// ---------------------------------------------------------------------------
// FileAccess (Flat C-style Struct + Function-Pointer Ops Table, DEPTH = 0)
// ---------------------------------------------------------------------------

struct FileAccessOps
{
	Error (*open_internal)(void* p_data, const String& p_path, int p_mode_flags) = nullptr;
	bool (*is_open)(const void* p_data) = nullptr;
	String (*get_path)(const void* p_data) = nullptr;
	String (*get_path_absolute)(const void* p_data) = nullptr;
	String (*get_real_path)(const void* p_data) = nullptr;
	void (*seek)(void* p_data, uint64_t p_position) = nullptr;
	void (*seek_end)(void* p_data, int64_t p_position) = nullptr;
	uint64_t (*get_position)(const void* p_data) = nullptr;
	uint64_t (*get_length)(const void* p_data) = nullptr;
	bool (*eof_reached)(const void* p_data) = nullptr;
	uint64_t (*get_buffer)(const void* p_data, uint8_t* p_dst, uint64_t p_length) = nullptr;
	String (*get_line)(const void* p_data) = nullptr;
	void (*set_big_endian)(void* p_data, bool p_big_endian) = nullptr;
	Error (*get_error)(const void* p_data) = nullptr;
	Error (*resize)(void* p_data, int64_t p_length) = nullptr;
	void (*flush)(void* p_data) = nullptr;
	bool (*store_buffer)(void* p_data, const uint8_t* p_src, uint64_t p_length) = nullptr;
	void (*close)(void* p_data) = nullptr;
	bool (*file_exists)(void* p_data, const String& p_name) = nullptr;
	uint64_t (*get_modified_time)(void* p_data, const String& p_file) = nullptr;
	uint64_t (*get_access_time)(void* p_data, const String& p_file) = nullptr;
	int64_t (*get_size)(void* p_data, const String& p_file) = nullptr;
	uint32_t (*get_unix_permissions)(void* p_data, const String& p_file) = nullptr;
	Error (*set_unix_permissions)(void* p_data, const String& p_file, uint32_t p_permissions) = nullptr;
	bool (*get_hidden_attribute)(void* p_data, const String& p_file) = nullptr;
	Error (*set_hidden_attribute)(void* p_data, const String& p_file, bool p_hidden) = nullptr;
	bool (*get_read_only_attribute)(void* p_data, const String& p_file) = nullptr;
	Error (*set_read_only_attribute)(void* p_data, const String& p_file, bool p_ro) = nullptr;
	Vector<uint8_t> (*get_extended_attribute)(
		void* p_data, const String& p_file, const String& p_attribute_name) = nullptr;
	Error (*set_extended_attribute)(void* p_data, const String& p_file,
		const String& p_attribute_name, const Vector<uint8_t>& p_attr_data) = nullptr;
	Error (*remove_extended_attribute)(
		void* p_data, const String& p_file, const String& p_attribute_name) = nullptr;
	Vector<String> (*get_extended_attributes_list)(void* p_data, const String& p_file) = nullptr;
	void (*destroy_backend)(void* p_data) = nullptr;
};

struct FileAccessState
{
	int32_t access_type = 2; // ACCESS_FILESYSTEM
	bool big_endian = false;
	bool real_is_double = false;
	bool is_temp_file = false;
	bool temp_keep_after_use = false;
	String temp_path;
};

/**
 * Multi-Platform abstraction for accessing files (flat value + ops dispatch).
 */
class FileAccess final
{
	VOLTAIRE_REFCOUNT_BODY(FileAccess)

public:
	enum AccessType : int32_t
	{
		ACCESS_RESOURCES,
		ACCESS_USERDATA,
		ACCESS_FILESYSTEM,
		ACCESS_PIPE,
		ACCESS_MAX
	};

	enum ModeFlags : int32_t
	{
		READ = 1,
		WRITE = 2,
		READ_WRITE = 3,
		WRITE_READ = 7,
		SKIP_PACK = 16,
	};

	enum UnixPermissionFlags : int32_t
	{
		UNIX_EXECUTE_OTHER = 0x001,
		UNIX_WRITE_OTHER = 0x002,
		UNIX_READ_OTHER = 0x004,
		UNIX_EXECUTE_GROUP = 0x008,
		UNIX_WRITE_GROUP = 0x010,
		UNIX_READ_GROUP = 0x020,
		UNIX_EXECUTE_OWNER = 0x040,
		UNIX_WRITE_OWNER = 0x080,
		UNIX_READ_OWNER = 0x100,
		UNIX_RESTRICTED_DELETE = 0x200,
		UNIX_SET_GROUP_ID = 0x400,
		UNIX_SET_USER_ID = 0x800,
	};

	enum CompressionMode : int32_t
	{
		COMPRESSION_FASTLZ = Compression::MODE_FASTLZ,
		COMPRESSION_DEFLATE = Compression::MODE_DEFLATE,
		COMPRESSION_ZSTD = Compression::MODE_ZSTD,
		COMPRESSION_GZIP = Compression::MODE_GZIP,
		COMPRESSION_BROTLI = Compression::MODE_BROTLI,
	};

	typedef void (*FileCloseFailNotify)(const String&);
	typedef Ref<FileAccess> (*CreateFunc)();

	FileAccessState state;
	const FileAccessOps* ops = nullptr;
	void* backend_data = nullptr;

	static inline FileCloseFailNotify close_fail_notify = nullptr;

private:
	static inline bool backup_save = false;
	static inline thread_local Error last_file_open_error = OK;
	static inline CreateFunc create_func[ACCESS_MAX] = {};

	static Ref<FileAccess> _open(const String& p_path, ModeFlags p_mode_flags);
	void _delete_temp();
	static Ref<FileAccess> _create_temp(ModeFlags p_mode_flags, const String& p_prefix = "",
		const String& p_extension = "", bool p_keep = false);

#ifndef DISABLE_DEPRECATED
	static Ref<FileAccess> _open_encrypted_bind_compat_98918(
		const String& p_path, ModeFlags p_mode_flags, const Vector<uint8_t>& p_key);
	static Ref<FileAccess> _create_temp_bind_compat_114053(int p_mode_flags,
		const String& p_prefix = "", const String& p_extension = "", bool p_keep = false);

	void store_8_bind_compat_78289(uint8_t p_dest);
	void store_16_bind_compat_78289(uint16_t p_dest);
	void store_32_bind_compat_78289(uint32_t p_dest);
	void store_64_bind_compat_78289(uint64_t p_dest);
	void store_buffer_bind_compat_78289(const Vector<uint8_t>& p_buffer);
	void store_half_bind_compat_78289(float p_dest);
	void store_float_bind_compat_78289(float p_dest);
	void store_double_bind_compat_78289(double p_dest);
	void store_real_bind_compat_78289(real_t p_real);
	void store_string_bind_compat_78289(const String& p_string);
	void store_line_bind_compat_78289(const String& p_line);
	void store_csv_line_bind_compat_78289(
		const Vector<String>& p_values, const String& p_delim = ",");
	void store_pascal_string_bind_compat_78289(const String& p_string);
	String get_as_text_bind_compat_110867(bool p_skip_cr) const;

	static void _bind_compatibility_methods();
#endif

public:
	void _bind_backend(const FileAccessOps* p_ops, void* p_backend_data)
	{
		if (ops && ops->destroy_backend && backend_data) {
			ops->destroy_backend(backend_data);
		}
		ops = p_ops;
		backend_data = p_backend_data;
	}

	static Ref<FileAccess> from_backend(const FileAccessOps* p_ops, void* p_backend_data)
	{
		Ref<FileAccess> fa;
		fa.instantiate();
		fa->_bind_backend(p_ops, p_backend_data);
		return fa;
	}

	AccessType get_access_type() const { return static_cast<AccessType>(state.access_type); }
	void _set_access_type(AccessType p_access);

	static String fix_path(const String& p_path, AccessType p_access);
	static String fix_path(const String& p_path);

	Error open_internal(const String& p_path, int p_mode_flags);
	uint64_t _get_modified_time(const String& p_file);
	uint64_t _get_access_time(const String& p_file);
	int64_t _get_size(const String& p_file);
	uint32_t _get_unix_permissions(const String& p_file);
	Error _set_unix_permissions(const String& p_file, uint32_t p_permissions);
	bool _get_hidden_attribute(const String& p_file);
	Error _set_hidden_attribute(const String& p_file, bool p_hidden);
	bool _get_read_only_attribute(const String& p_file);
	Error _set_read_only_attribute(const String& p_file, bool p_ro);
	Vector<uint8_t> _get_extended_attribute(const String& p_file, const String& p_attribute_name);
	Error _set_extended_attribute(
		const String& p_file, const String& p_attribute_name, const Vector<uint8_t>& p_data);
	Error _remove_extended_attribute(const String& p_file, const String& p_attribute_name);
	Vector<String> _get_extended_attributes_list(const String& p_file);

	// Built-in memory buffer backend API (preserves FileAccessMemory source compatibility)
	static void register_file(const String& p_name, const Vector<uint8_t>& p_data);
	static void cleanup();
	static Ref<FileAccess> create_memory();
	Error open_custom(const uint8_t* p_data, uint64_t p_len);

	static void set_file_close_fail_notify_callback(FileCloseFailNotify p_cbk)
	{
		close_fail_notify = p_cbk;
	}

	bool is_open() const;
	String get_path() const;
	String get_path_absolute() const;
	String get_real_path() const;

	void seek(uint64_t p_position);
	void seek_end(int64_t p_position = 0);
	uint64_t get_position() const;
	uint64_t get_length() const;

	bool eof_reached() const;

	uint8_t get_8() const;
	uint16_t get_16() const;
	uint32_t get_32() const;
	uint64_t get_64() const;

	float get_half() const;
	float get_float() const;
	double get_double() const;
	real_t get_real() const;

	uint64_t get_buffer(uint8_t* p_dst, uint64_t p_length) const;
	Vector<uint8_t> get_buffer(int64_t p_length) const;
	String get_line() const;
	String get_token() const;
	Vector<String> get_csv_line(const String& p_delim = ",") const;
	String get_as_text() const;
	String get_as_utf8_string() const;

	void set_big_endian(bool p_big_endian)
	{
		state.big_endian = p_big_endian;
		if (ops && ops->set_big_endian) {
			ops->set_big_endian(backend_data, p_big_endian);
		}
	}

	inline bool is_big_endian() const { return state.big_endian; }

	Error get_error() const;
	Error resize(int64_t p_length);
	void flush();
	bool store_8(uint8_t p_dest);
	bool store_16(uint16_t p_dest);
	bool store_32(uint32_t p_dest);
	bool store_64(uint64_t p_dest);

	bool store_half(float p_dest);
	bool store_float(float p_dest);
	bool store_double(double p_dest);
	bool store_real(real_t p_real);

	bool store_string(const String& p_string);
	bool store_line(const String& p_line);
	bool store_csv_line(const Vector<String>& p_values, const String& p_delim = ",");

	bool store_pascal_string(const String& p_string);
	String get_pascal_string();

	bool store_buffer(const uint8_t* p_src, uint64_t p_length);
	bool store_buffer(const Vector<uint8_t>& p_buffer);

	void close();
	bool file_exists(const String& p_name);
	Error reopen(const String& p_path, int p_mode_flags);

	static Ref<FileAccess> create(AccessType p_access);
	static Ref<FileAccess> create_for_path(const String& p_path);
	static Ref<FileAccess> open(
		const String& p_path, int p_mode_flags, Error* r_error = nullptr);
	static Ref<FileAccess> create_temp(ModeFlags p_mode_flags, const String& p_prefix = "",
		const String& p_extension = "", bool p_keep = false, Error* r_error = nullptr);

	static Ref<FileAccess> open_encrypted(const String& p_path, ModeFlags p_mode_flags,
		const Vector<uint8_t>& p_key, const Vector<uint8_t>& p_iv = Vector<uint8_t>());
	static Ref<FileAccess> open_encrypted_pass(
		const String& p_path, ModeFlags p_mode_flags, const String& p_pass);
	static Ref<FileAccess> open_compressed(const String& p_path, ModeFlags p_mode_flags,
		CompressionMode p_compress_mode = COMPRESSION_FASTLZ);
	static Error get_open_error();

	static CreateFunc get_create_func(AccessType p_access);
	static bool exists(const String& p_name);
	static uint64_t get_modified_time(const String& p_file);
	static uint64_t get_access_time(const String& p_file);
	static int64_t get_size(const String& p_file);
	static uint32_t get_unix_permissions(const String& p_file);
	static Error set_unix_permissions(const String& p_file, uint32_t p_permissions);

	static bool get_hidden_attribute(const String& p_file);
	static Error set_hidden_attribute(const String& p_file, bool p_hidden);
	static bool get_read_only_attribute(const String& p_file);
	static Error set_read_only_attribute(const String& p_file, bool p_ro);

	static Vector<uint8_t> get_extended_attribute(
		const String& p_file, const String& p_attribute_name);
	static String get_extended_attribute_string(
		const String& p_file, const String& p_attribute_name);
	static Error set_extended_attribute(
		const String& p_file, const String& p_attribute_name, const Vector<uint8_t>& p_data);
	static Error set_extended_attribute_string(
		const String& p_file, const String& p_attribute_name, const String& p_data);
	static Error remove_extended_attribute(const String& p_file, const String& p_attribute_name);
	static Vector<String> get_extended_attributes_list(const String& p_file);

	static void set_backup_save(bool p_enable) { backup_save = p_enable; }
	static bool is_backup_save_enabled() { return backup_save; }

	static String get_md5(const String& p_file);
	static String get_sha256(const String& p_file);
	static String get_multiple_md5(const Vector<String>& p_file);

	static Vector<uint8_t> get_file_as_bytes(const String& p_path, Error* r_error = nullptr);
	static String get_file_as_string(const String& p_path, Error* r_error = nullptr);

	static Vector<uint8_t> _get_file_as_bytes(const String& p_path)
	{
		return get_file_as_bytes(p_path, &last_file_open_error);
	}

	static String _get_file_as_string(const String& p_path)
	{
		return get_file_as_string(p_path, &last_file_open_error);
	}

	static void make_default(AccessType p_access, CreateFunc p_create_func)
	{
		create_func[p_access] = p_create_func;
	}

	template <typename T> static void make_default(AccessType p_access)
	{
		create_func[p_access] = &T::create;
	}

	FileAccess() = default;
	~FileAccess();
};

using FileAccessMemory = FileAccess;

// ---------------------------------------------------------------------------
// Zip I/O (minizip Bridge)
// ---------------------------------------------------------------------------

#include <thirdparty/minizip/unzip.h> // IWYU pragma: export
#include <thirdparty/minizip/zip.h> // IWYU pragma: export

// Get the current file info and safely convert the full filepath to a String.
int godot_unzip_get_current_file_info(unzFile p_zip_file, unz_file_info64 &r_file_info, String &r_filepath);
// Try to locate the file in the archive specified by the filepath (works with large paths and Unicode).
int godot_unzip_locate_file(unzFile p_zip_file, const String &p_filepath, bool p_case_sensitive = true);

void *zipio_open(voidpf p_opaque, const char *p_fname, int p_mode);
uLong zipio_read(voidpf p_opaque, voidpf p_stream, void *p_buf, uLong p_size);
uLong zipio_write(voidpf p_opaque, voidpf p_stream, const void *p_buf, uLong p_size);

long zipio_tell(voidpf p_opaque, voidpf p_stream);
long zipio_seek(voidpf p_opaque, voidpf p_stream, uLong p_offset, int p_origin);

int zipio_close(voidpf p_opaque, voidpf p_stream);

int zipio_testerror(voidpf p_opaque, voidpf p_stream);

voidpf zipio_alloc(voidpf p_opaque, uInt p_items, uInt p_size);
void zipio_free(voidpf p_opaque, voidpf p_address);

zlib_filefunc_def zipio_create_io(Ref<FileAccess> *p_data);
